#include "RecNotifyController.hpp"

#include "NotifyBannerWidget.hpp"
#include "SettingsDialog.hpp"
#include "StatusIndicatorWidget.hpp"

#include <obs-frontend-api.h>
#include <obs.hpp>

#include <utility>

// Only one notification is on screen at a time. One that is still opening when the next arrives stays
// readable for this long before it closes and the next opens in the same spot.
static constexpr int kQueuedToastHoldMs = 700;

// "Recording Failed" ignores the display duration setting so it is harder to miss.
static constexpr int kFailureToastHoldMs = 4000;

RecNotifyController::RecNotifyController(QObject *parent) : QObject(parent)
{
	toastBanner = std::make_unique<NotifyBannerWidget>("OBS Rec Notify Toast");
	outgoingBanner = std::make_unique<NotifyBannerWidget>("OBS Rec Notify Toast");
	statusIndicator = std::make_unique<StatusIndicatorWidget>("OBS Rec Notify Status");

	for (NotifyBannerWidget *banner : {toastBanner.get(), outgoingBanner.get()}) {
		banner->SetHiddenCallback(
			[this]() { QTimer::singleShot(0, this, &RecNotifyController::ShowNextToast); });
	}

	replayRestartTimer.setSingleShot(true);
	connect(&replayRestartTimer, &QTimer::timeout, this, &RecNotifyController::OnReplayRestartTimeout);

	statusPreviewTimer.setSingleShot(true);
	connect(&statusPreviewTimer, &QTimer::timeout, this, &RecNotifyController::UpdateStatusIndicator);

	pausedPreviewTimer.setSingleShot(true);
	connect(&pausedPreviewTimer, &QTimer::timeout, this, &RecNotifyController::ClosePausedToast);

	// OBS delays its "stopped" events while an error dialog is open, so also watch the real state.
	connect(&activityTimer, &QTimer::timeout, this, &RecNotifyController::PollActivity);
	activityTimer.start(1000);
}

RecNotifyController::~RecNotifyController()
{
	DisconnectRecordingOutput();
	delete settingsDialog;
}

void RecNotifyController::SetConfigPath(const QString &path)
{
	configPath = path;
	config = LoadRecNotifyConfig(path);
	UpdateStatusIndicator();
}

RecNotifyController::ActivityState RecNotifyController::CurrentActivity() const
{
	ActivityState state;
	state.recording = obs_frontend_recording_active();
	state.paused = state.recording && obs_frontend_recording_paused();
	state.replay = obs_frontend_replay_buffer_active() || restartingReplay;
	state.streaming = obs_frontend_streaming_active();
	return state;
}

void RecNotifyController::UpdateStatusIndicator()
{
	lastActivity = CurrentActivity();
	statusIndicator->UpdateState(config, lastActivity.recording, lastActivity.paused, lastActivity.replay,
				     lastActivity.streaming);
}

void RecNotifyController::PollActivity()
{
	const ActivityState now = CurrentActivity();
	if (now == lastActivity)
		return;
	UpdateStatusIndicator();
	if (!now.paused && !pausedPreviewTimer.isActive())
		ClosePausedToast();
}

void RecNotifyController::OpenSettingsDialog(QWidget *parent)
{
	if (settingsDialog) {
		settingsDialog->raise();
		settingsDialog->activateWindow();
		return;
	}
	// Not exec(): OBS can exit while the dialog is open, which deletes this controller. Nothing may
	// be waiting further up the call stack when that happens.
	settingsDialog = new SettingsDialog(config, parent);
	settingsDialog->setAttribute(Qt::WA_DeleteOnClose);
	settingsDialog->setModal(true);
	connect(settingsDialog, &SettingsDialog::TestRequested, this, &RecNotifyController::PreviewToast);
	connect(settingsDialog, &SettingsDialog::TestPausedRequested, this, &RecNotifyController::PreviewPausedToast);
	connect(settingsDialog, &QDialog::finished, this, &RecNotifyController::OnSettingsFinished);
	settingsDialog->show();
}

void RecNotifyController::PreviewToast()
{
	const RecNotifyConfig preview = settingsDialog->Config();
	ShowToast({ToastGroup::Recording, "Recording Started", "", QColor("#E53935"), NotifyIconKind::RecordStart,
		   preview.durationMs, preview});
	statusIndicator->UpdateState(preview, true, false, true, false);
	statusPreviewTimer.start(preview.durationMs + 500);
}

void RecNotifyController::PreviewPausedToast()
{
	const RecNotifyConfig preview = settingsDialog->Config();
	PresentPausedToast({ToastGroup::Recording, "Recording Paused", "", QColor("#FFB300"), NotifyIconKind::Pause,
			    preview.keepPausedVisible ? 0 : preview.durationMs, preview});
	if (preview.keepPausedVisible)
		pausedPreviewTimer.start(5000); // long enough to show the standby state
}

void RecNotifyController::OnSettingsFinished(int result)
{
	const bool accepted = result == QDialog::Accepted;
	if (accepted) {
		config = settingsDialog->Config();
		SaveRecNotifyConfig(configPath, config);
	}
	if (accepted || statusPreviewTimer.isActive()) {
		statusPreviewTimer.stop();
		UpdateStatusIndicator();
	}
	pendingToasts.removeIf([](const ToastRequest &r) { return r.layout.has_value(); });
	if (accepted || pausedPreviewTimer.isActive()) {
		pausedPreviewTimer.stop();
		RefreshPausedToast();
	}
}

static QString GetLastSavedPath(char *(*getter)())
{
	char *raw = getter();
	if (!raw)
		return {};
	QString path = QString::fromUtf8(raw);
	bfree(raw);
	return path;
}

static QString DescribeStopCode(int code)
{
	switch (code) {
	case OBS_OUTPUT_NO_SPACE:
		return "Not enough disk space";
	case OBS_OUTPUT_ENCODE_ERROR:
		return "Encoder error";
	case OBS_OUTPUT_BAD_PATH:
		return "Invalid recording path";
	case OBS_OUTPUT_UNSUPPORTED:
		return "Unsupported format or settings";
	default:
		return "Check OBS for details";
	}
}

void RecNotifyController::PresentToast(const ToastRequest &request)
{
	currentToast = request;
	toastBanner->ApplyLayout(request.layout.value_or(config));
	toastBanner->ShowBanner(request.title, request.subtitle, request.color, request.icon, request.holdMs);
	if (!pendingToasts.isEmpty())
		MakeRoomFor(pendingToasts.first().group);
}

// Pausing is shown at once: the paused banner opens on top while the old notification closes under it.
void RecNotifyController::PresentPausedToast(const ToastRequest &request)
{
	DropPendingToasts(ToastGroup::Recording);
	if (toastBanner->isVisible()) {
		std::swap(toastBanner, outgoingBanner);
		outgoingBanner->AnimateOut(true);
	}
	PresentToast(request);
}

void RecNotifyController::ShowToast(const ToastRequest &request)
{
	// A newer event replaces a waiting one of the same group.
	DropPendingToasts(request.group);
	if (!toastBanner->isVisible()) {
		PresentToast(request);
		return;
	}
	pendingToasts.append(request);
	MakeRoomFor(request.group);
}

// Closes the visible notification. Once it is gone, ShowNextToast() opens the next in the same spot.
void RecNotifyController::MakeRoomFor(ToastGroup group)
{
	if (currentToast.group == group)
		toastBanner->AnimateOut(true); // outdated by the newer event
	else if (currentToast.keepFullTime)
		toastBanner->CloseFastWhenDone();
	else
		toastBanner->CloseSoon(kQueuedToastHoldMs);
}

void RecNotifyController::ShowNextToast()
{
	if (toastBanner->isVisible())
		return;
	if (!pendingToasts.isEmpty()) {
		const ToastRequest next = pendingToasts.takeFirst();
		PresentToast(next);
	} else if (ShouldKeepPausedVisible()) {
		// Also brings the paused banner back after another notification took its place.
		PresentToast({ToastGroup::Recording, "Recording Paused", "", QColor("#FFB300"), NotifyIconKind::Pause,
			      0, std::nullopt});
	}
}

void RecNotifyController::DropPendingToasts(ToastGroup group)
{
	pendingToasts.removeIf([group](const ToastRequest &r) { return r.group == group; });
}

bool RecNotifyController::ShouldKeepPausedVisible() const
{
	return config.showRecPaused && config.keepPausedVisible && obs_frontend_recording_active() &&
	       obs_frontend_recording_paused();
}

bool RecNotifyController::IsPausedToastVisible() const
{
	return toastBanner->isVisible() && currentToast.icon == NotifyIconKind::Pause;
}

void RecNotifyController::ClosePausedToast()
{
	if (IsPausedToastVisible())
		toastBanner->AnimateOut();
}

void RecNotifyController::RefreshPausedToast()
{
	// Closing is enough when it is visible: it reopens with the new settings if still wanted.
	if (IsPausedToastVisible())
		toastBanner->AnimateOut(ShouldKeepPausedVisible());
	else
		ShowNextToast();
}

void RecNotifyController::RecordingOutputStopped(void *data, calldata_t *params)
{
	// Called on an OBS output thread. DisconnectRecordingOutput() waits for this to return.
	auto *self = static_cast<RecNotifyController *>(data);
	const int code = static_cast<int>(calldata_int(params, "code"));
	self->recordingStopCode = code;
	if (code != OBS_OUTPUT_SUCCESS)
		QMetaObject::invokeMethod(self, &RecNotifyController::ReportRecordingFailure, Qt::QueuedConnection);
}

void RecNotifyController::ConnectRecordingOutput()
{
	OBSOutputAutoRelease output = obs_frontend_get_recording_output();
	if (!output || (recordingOutput && obs_weak_output_references_output(recordingOutput, output)))
		return;
	DisconnectRecordingOutput();
	recordingOutput = obs_output_get_weak_output(output);
	signal_handler_connect(obs_output_get_signal_handler(output), "stop", RecordingOutputStopped, this);
}

void RecNotifyController::DisconnectRecordingOutput()
{
	if (!recordingOutput)
		return;
	OBSOutputAutoRelease output = obs_weak_output_get_output(recordingOutput);
	if (output)
		signal_handler_disconnect(obs_output_get_signal_handler(output), "stop", RecordingOutputStopped,
					  this);
	obs_weak_output_release(recordingOutput);
	recordingOutput = nullptr;
}

void RecNotifyController::ReportRecordingFailure()
{
	if (recordingFailureReported)
		return;
	recordingFailureReported = true;
	UpdateStatusIndicator();
	// Always shown, even with "Recording Saved" turned off, and ahead of any waiting notification.
	DropPendingToasts(ToastGroup::Recording);
	const ToastRequest request{ToastGroup::Recording,
				   "Recording Failed",
				   DescribeStopCode(recordingStopCode),
				   QColor("#E53935"),
				   NotifyIconKind::Warning,
				   kFailureToastHoldMs,
				   std::nullopt,
				   true};
	if (!toastBanner->isVisible()) {
		PresentToast(request);
		return;
	}
	pendingToasts.prepend(request);
	toastBanner->AnimateOut(true);
}

void RecNotifyController::OnRecordingStarting()
{
	recordingStopCode = OBS_OUTPUT_SUCCESS;
	recordingFailureReported = false;
	ConnectRecordingOutput();
}

void RecNotifyController::OnRecordingStarted()
{
	ConnectRecordingOutput();
	ClosePausedToast();
	UpdateStatusIndicator();
	if (!config.showRecStarted || recordingFailureReported)
		return;
	ShowToast({ToastGroup::Recording, "Recording Started", "", QColor("#E53935"), NotifyIconKind::RecordStart,
		   config.durationMs, std::nullopt});
}

void RecNotifyController::OnRecordingPaused()
{
	pausedPreviewTimer.stop();
	UpdateStatusIndicator();
	if (config.showRecPaused) {
		PresentPausedToast({ToastGroup::Recording, "Recording Paused", "", QColor("#FFB300"),
				    NotifyIconKind::Pause, config.keepPausedVisible ? 0 : config.durationMs,
				    std::nullopt});
		return;
	}
	DropPendingToasts(ToastGroup::Recording);
	if (currentToast.group == ToastGroup::Recording)
		toastBanner->AnimateOut();
}

void RecNotifyController::OnRecordingUnpaused()
{
	DropPendingToasts(ToastGroup::Recording);
	ClosePausedToast();
	UpdateStatusIndicator();
}

void RecNotifyController::OnRecordingStopped()
{
	// Disconnecting waits for a running "stop" callback, so the stop code is final after this.
	DisconnectRecordingOutput();
	ClosePausedToast();
	UpdateStatusIndicator();
	if (recordingStopCode != OBS_OUTPUT_SUCCESS) {
		ReportRecordingFailure();
		return;
	}
	if (!config.showRecSaved)
		return;
	ShowToast({ToastGroup::Recording, "Recording Saved", GetLastSavedPath(obs_frontend_get_last_recording),
		   QColor("#76B900"), NotifyIconKind::Clapperboard, config.durationMs, std::nullopt});
}

void RecNotifyController::OnReplayBufferStarted()
{
	replayStopping = false;
	const bool wasRestarting = restartingReplay;
	restartingReplay = false;
	replayRestartTimer.stop();
	UpdateStatusIndicator();
	if (wasRestarting || !config.showReplayStarted)
		return;
	ShowToast({ToastGroup::Replay, "Replay Buffer Started", "", QColor("#0096FF"), NotifyIconKind::Replay,
		   config.durationMs, std::nullopt});
}

void RecNotifyController::OnReplayBufferStopping()
{
	replayStopping = true;
}

void RecNotifyController::OnReplayBufferStopped()
{
	replayStopping = false;
	if (restartingReplay) {
		QTimer::singleShot(100, this, [this]() {
			if (!restartingReplay)
				return;
			// Only the start is timed: stopping may take as long as it needs.
			replayRestartTimer.start(5000);
			obs_frontend_replay_buffer_start();
		});
		return;
	}
	UpdateStatusIndicator();
	if (!config.showReplayStopped)
		return;
	ShowToast({ToastGroup::Replay, "Replay Buffer Stopped", "", QColor("#A3B8C2"), NotifyIconKind::Replay,
		   config.durationMs, std::nullopt});
}

void RecNotifyController::OnReplayRestartTimeout()
{
	restartingReplay = false;
	UpdateStatusIndicator();
	if (obs_frontend_replay_buffer_active())
		return;
	// Always shown: the user did not ask for the replay buffer to be off.
	ShowToast({ToastGroup::Replay, "Replay Buffer Stopped", "Could not restart after saving", QColor("#E53935"),
		   NotifyIconKind::Replay, config.durationMs, std::nullopt});
}

void RecNotifyController::OnReplayBufferSaved()
{
	if (config.showReplaySaved) {
		ShowToast({ToastGroup::Replay, "Replay Saved", GetLastSavedPath(obs_frontend_get_last_replay),
			   QColor("#76B900"), NotifyIconKind::Replay, config.durationMs, std::nullopt});
	}
	// Do not restart a buffer that is already being stopped by the user.
	if (config.instantReplayFix && !restartingReplay && !replayStopping && obs_frontend_replay_buffer_active()) {
		restartingReplay = true;
		obs_frontend_replay_buffer_stop();
	}
}

void RecNotifyController::OnStreamingStarted()
{
	UpdateStatusIndicator();
	if (!config.showStreamStarted)
		return;
	ShowToast({ToastGroup::Stream, "Stream Started", "", QColor("#9146FF"), NotifyIconKind::Broadcast,
		   config.durationMs, std::nullopt});
}

void RecNotifyController::OnStreamingStopped()
{
	UpdateStatusIndicator();
	if (!config.showStreamEnded)
		return;
	ShowToast({ToastGroup::Stream, "Stream Ended", "", QColor("#A3B8C2"), NotifyIconKind::Broadcast,
		   config.durationMs, std::nullopt});
}
