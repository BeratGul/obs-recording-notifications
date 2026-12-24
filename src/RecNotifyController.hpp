#pragma once

#include "OverlayCommon.hpp"
#include "RecNotifyConfig.hpp"

#include <QColor>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>

#include <atomic>
#include <memory>
#include <optional>

class NotifyBannerWidget;
class SettingsDialog;
class StatusIndicatorWidget;
class QWidget;
struct calldata;
struct obs_weak_output;

enum class ToastGroup {
	Recording,
	Replay,
	Stream,
};

struct ToastRequest {
	ToastGroup group = ToastGroup::Recording;
	QString title;
	QString subtitle;
	QColor color;
	NotifyIconKind icon{};
	int holdMs = 2500; // 0 = stay until closed
	std::optional<RecNotifyConfig> layout; // set for settings previews
	bool keepFullTime = false; // other groups wait instead of cutting it short
};

class RecNotifyController : public QObject {
	Q_OBJECT

public:
	explicit RecNotifyController(QObject *parent = nullptr);
	~RecNotifyController() override;

	void SetConfigPath(const QString &path);
	void OpenSettingsDialog(QWidget *parent);

public slots:
	void OnRecordingStarting();
	void OnRecordingStarted();
	void OnRecordingPaused();
	void OnRecordingUnpaused();
	void OnRecordingStopped();
	void OnReplayBufferStarted();
	void OnReplayBufferStopping();
	void OnReplayBufferStopped();
	void OnReplayBufferSaved();
	void OnStreamingStarted();
	void OnStreamingStopped();

private:
	struct ActivityState {
		bool recording = false;
		bool paused = false;
		bool replay = false;
		bool streaming = false;

		bool operator==(const ActivityState &o) const
		{
			return recording == o.recording && paused == o.paused && replay == o.replay &&
			       streaming == o.streaming;
		}
	};

	friend struct RecNotifyTests;

	ActivityState CurrentActivity() const;
	void UpdateStatusIndicator();
	void PollActivity();

	void PreviewToast();
	void PreviewPausedToast();
	void OnSettingsFinished(int result);

	void ShowToast(const ToastRequest &request);
	void PresentToast(const ToastRequest &request);
	void PresentPausedToast(const ToastRequest &request);
	void ShowNextToast();
	void MakeRoomFor(ToastGroup group);
	void DropPendingToasts(ToastGroup group);
	bool ShouldKeepPausedVisible() const;
	bool IsPausedToastVisible() const;
	void ClosePausedToast();
	void RefreshPausedToast();

	static void RecordingOutputStopped(void *data, calldata *params);
	void ConnectRecordingOutput();
	void DisconnectRecordingOutput();
	void ReportRecordingFailure();
	void OnReplayRestartTimeout();

	QString configPath;
	RecNotifyConfig config;
	QPointer<SettingsDialog> settingsDialog;
	ActivityState lastActivity;

	ToastRequest currentToast;
	QList<ToastRequest> pendingToasts;

	obs_weak_output *recordingOutput = nullptr;
	std::atomic<int> recordingStopCode{0};
	bool recordingFailureReported = false;

	bool restartingReplay = false;
	bool replayStopping = false;

	QTimer activityTimer;
	QTimer replayRestartTimer;
	QTimer statusPreviewTimer;
	QTimer pausedPreviewTimer;

	std::unique_ptr<NotifyBannerWidget> toastBanner;
	std::unique_ptr<NotifyBannerWidget> outgoingBanner; // closes underneath a new paused banner
	std::unique_ptr<StatusIndicatorWidget> statusIndicator;
};
