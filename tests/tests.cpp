#include "NotifyBannerWidget.hpp"
#include "RecNotifyController.hpp"
#include "SettingsDialog.hpp"
#include "StatusIndicatorWidget.hpp"
#include "obs-stubs.hpp"

#include <obs-defs.h>

#include <QApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QPushButton>
#include <QSet>
#include <QTemporaryDir>

#include <cstdio>
#include <map>
#include <string>

static int failures = 0;

#define CHECK(condition)                                                              \
	do {                                                                          \
		if (!(condition)) {                                                   \
			printf("FAIL line %d: %s\n", __LINE__, #condition);           \
			failures++;                                                   \
		}                                                                     \
	} while (0)

static void Wait(int ms)
{
	QEventLoop loop;
	QTimer::singleShot(ms, &loop, &QEventLoop::quit);
	loop.exec();
}

// A friend of the plugin's classes, so scenarios can look at their private state.
struct RecNotifyTests {
	using Phase = NotifyBannerWidget::Phase;

	RecNotifyController *k = new RecNotifyController;
	RecNotifyConfig &config = k->config;

	// Log of every notification shown, sampled while a scenario runs.
	QTimer recorder;
	QStringList shown;
	QSet<QString> spots;
	int abruptChanges = 0;

	RecNotifyTests()
	{
		recorder.setInterval(5);
		QObject::connect(&recorder, &QTimer::timeout, [this, lastTitle = QString(),
							       lastPhase = Phase::Hidden]() mutable {
			const NotifyBannerWidget &b = Banner();
			if (b.isVisible()) {
				if (lastPhase == Phase::Hidden || lastTitle != b.title) {
					if (lastPhase != Phase::Hidden && lastPhase != Phase::Closing &&
					    !Outgoing().isVisible())
						abruptChanges++;
					shown << b.title;
				}
				spots << QString("%1,%2").arg(b.x()).arg(b.y());
			}
			lastTitle = b.title;
			lastPhase = b.phase;
		});
		recorder.start();
	}
	~RecNotifyTests()
	{
		recorder.stop();
		delete k;
	}

	NotifyBannerWidget &Banner() const { return *k->toastBanner; }
	NotifyBannerWidget &Outgoing() const { return *k->outgoingBanner; }
	StatusIndicatorWidget &Indicator() const { return *k->statusIndicator; }
	bool Showing(const char *title) const { return Banner().isVisible() && Banner().title == title; }

	bool WaitForShown(const char *title, int timeoutMs = 5000)
	{
		QElapsedTimer t;
		t.start();
		while (!(Showing(title) && Banner().phase == Phase::Shown)) {
			if (t.elapsed() > timeoutMs)
				return false;
			Wait(2);
		}
		return true;
	}

	int TimeInPhase(Phase phase, int timeoutMs = 8000)
	{
		QElapsedTimer t;
		t.start();
		while (Banner().phase == phase && t.elapsed() < timeoutMs)
			Wait(2);
		return static_cast<int>(t.elapsed());
	}

	void StartRecording()
	{
		k->OnRecordingStarting();
		obs.recording = true;
		k->OnRecordingStarted();
	}
	void Pause()
	{
		obs.paused = true;
		k->OnRecordingPaused();
	}
	void Resume()
	{
		obs.paused = false;
		k->OnRecordingUnpaused();
	}

	void ClickSettings(const char *text)
	{
		for (QPushButton *b : k->settingsDialog->findChildren<QPushButton *>()) {
			if (b->text() == text)
				return b->click();
		}
		CHECK(!"button not found");
	}

	// Everything was shown in order, in one spot, and each closed before the next opened.
	void CheckShown(const QStringList &expected)
	{
		if (shown != expected)
			printf("shown: %s\n", qPrintable(shown.join(" > ")));
		CHECK(shown == expected);
		CHECK(spots.size() == 1);
		CHECK(abruptChanges == 0);
	}

	template<typename Name> void Run();
};

using Scenario = void (RecNotifyTests::*)();

static std::map<std::string, Scenario> &Scenarios()
{
	static std::map<std::string, Scenario> scenarios;
	return scenarios;
}

struct Registrar {
	Registrar(const char *name, Scenario scenario) { Scenarios()[name] = scenario; }
};

// tests/CMakeLists.txt finds scenarios by looking for lines that start with SCENARIO(.
#define SCENARIO(name)                                                                \
	struct name##Tag;                                                             \
	template<> void RecNotifyTests::Run<name##Tag>();                             \
	static Registrar name##Registrar(#name, &RecNotifyTests::Run<name##Tag>);     \
	template<> void RecNotifyTests::Run<name##Tag>()

// ---- Recording failures

// OBS shows an error dialog before its "stopped" event, so the event comes late.
SCENARIO(FailureBeforeStoppedEvent)
{
	config.showRecSaved = false; // failures are shown anyway
	StartRecording();
	Wait(900);
	CHECK(Indicator().isVisible());
	obs.StopRecordingOutput(OBS_OUTPUT_NO_SPACE);
	Wait(600);
	CHECK(Showing("Recording Failed"));
	CHECK(Banner().subtitle == "Not enough disk space");
	CHECK(Banner().iconKind == NotifyIconKind::Warning);
	CHECK(!Indicator().isVisible());
	k->OnRecordingStopped();
	Wait(100);
	CheckShown({"Recording Started", "Recording Failed"});
}

SCENARIO(FailureWithStoppedEventFirst)
{
	StartRecording();
	obs.StopRecordingOutput(OBS_OUTPUT_ENCODE_ERROR);
	k->OnRecordingStopped();
	Wait(700);
	CHECK(Showing("Recording Failed"));
	CHECK(Banner().subtitle == "Encoder error");
	k->OnRecordingStarting();
	CHECK(!k->recordingFailureReported);
}

SCENARIO(FailureWhilePaused)
{
	StartRecording();
	Pause();
	Wait(800);
	obs.StopRecordingOutput(OBS_OUTPUT_NO_SPACE);
	k->OnRecordingStopped();
	Wait(6000);
	CHECK(!Banner().isVisible());
	CHECK(shown.last() == "Recording Failed");
	CHECK(shown.count("Recording Failed") == 1);
}

SCENARIO(FailureIgnoresDurationSetting)
{
	config.durationMs = 1000;
	k->OnRecordingStarting();
	obs.recording = true;
	obs.StopRecordingOutput(OBS_OUTPUT_ERROR);
	CHECK(WaitForShown("Recording Failed"));
	CHECK(qAbs(TimeInPhase(Phase::Shown) - 4000) < 150);
}

// One encoder error can stop everything at once. The warning must still get its full time.
SCENARIO(FailureNotCutShortByOthers)
{
	obs.replay = obs.streaming = true;
	k->OnRecordingStarting();
	obs.recording = true;
	obs.StopRecordingOutput(OBS_OUTPUT_ENCODE_ERROR);
	obs.replay = false;
	k->OnReplayBufferStopped();
	obs.streaming = false;
	k->OnStreamingStopped();
	CHECK(WaitForShown("Recording Failed"));
	CHECK(qAbs(TimeInPhase(Phase::Shown) - 4000) < 150);
	Wait(5500);
	CHECK(!Banner().isVisible());
	CHECK(shown.contains("Replay Buffer Stopped"));
	CHECK(shown.contains("Stream Ended"));
	CHECK(abruptChanges == 0);
}

SCENARIO(FailureThenLateEvent)
{
	k->OnRecordingStarting();
	obs.recording = true;
	obs.StopRecordingOutput(OBS_OUTPUT_ENCODE_ERROR);
	CHECK(WaitForShown("Recording Failed"));
	QElapsedTimer t;
	t.start();
	Wait(1000);
	k->OnStreamingStopped();
	TimeInPhase(Phase::Shown);
	CHECK(qAbs(t.elapsed() - 4000) < 150);
	Wait(500);
	CheckShown({"Recording Failed", "Stream Ended"});
}

SCENARIO(NewRecordingReplacesFailure)
{
	StartRecording();
	obs.StopRecordingOutput(OBS_OUTPUT_ERROR);
	k->OnRecordingStopped();
	CHECK(WaitForShown("Recording Failed"));
	StartRecording();
	Wait(500);
	CHECK(Showing("Recording Started"));
}

SCENARIO(CleanStop)
{
	StartRecording();
	Wait(800);
	obs.StopRecordingOutput(OBS_OUTPUT_SUCCESS);
	k->OnRecordingStopped();
	Wait(700);
	CheckShown({"Recording Started", "Recording Saved"});
}

SCENARIO(IndicatorUpdatesWithoutEvent)
{
	obs.streaming = true;
	k->OnStreamingStarted();
	CHECK(Indicator().isVisible());
	obs.streaming = false;
	Wait(1300);
	CHECK(!Indicator().isVisible());
}

// ---- One notification at a time

SCENARIO(EventsAtOnceAreAllShown)
{
	obs.replay = true;
	k->OnReplayBufferStarted();
	StartRecording();
	obs.streaming = true;
	k->OnStreamingStarted();
	Wait(7500);
	CHECK(!Banner().isVisible());
	CheckShown({"Replay Buffer Started", "Recording Started", "Stream Started"});
}

SCENARIO(ShownNotificationMakesRoomAtOnce)
{
	obs.replay = true;
	k->OnReplayBufferStarted();
	Wait(900);
	StartRecording();
	CHECK(Banner().phase == Phase::Closing);
	Wait(700);
	CheckShown({"Replay Buffer Started", "Recording Started"});
}

SCENARIO(SameNotificationTwice)
{
	obs.replay = true;
	k->OnReplayBufferSaved();
	Wait(800);
	k->OnReplayBufferSaved();
	CHECK(Banner().phase == Phase::Closing);
	Wait(500);
	CHECK(Showing("Replay Saved") && Banner().phase == Phase::Opening);
	CHECK(WaitForShown("Replay Saved"));
}

SCENARIO(BackToBackClosesFaster)
{
	obs.replay = true;
	k->OnReplayBufferStarted();
	CHECK(WaitForShown("Replay Buffer Started"));
	Banner().AnimateOut();
	const int normalMs = TimeInPhase(Phase::Closing);
	k->OnReplayBufferStarted();
	CHECK(WaitForShown("Replay Buffer Started"));
	k->OnStreamingStarted();
	const int fastMs = TimeInPhase(Phase::Closing);
	printf("normal close %d ms, back-to-back %d ms\n", normalMs, fastMs);
	CHECK(fastMs > 150 && fastMs < normalMs * 0.65);
}

SCENARIO(RunningCloseSpeedsUp)
{
	obs.replay = true;
	k->OnReplayBufferStarted();
	CHECK(WaitForShown("Replay Buffer Started"));
	Banner().AnimateOut();
	Wait(60);
	const qreal width = Banner().bodyWidth;
	k->OnStreamingStarted();
	CHECK(Banner().makingRoom && Banner().bodyWidth <= width + 1);
	Wait(400);
	CHECK(Showing("Stream Started"));
}

// ---- Paused banner

SCENARIO(PauseIsShownInstantly)
{
	StartRecording();
	Wait(900);
	const QPoint pos = Banner().pos();
	Pause();
	CHECK(Showing("Recording Paused") && Banner().phase == Phase::Opening);
	CHECK(Outgoing().isVisible() && Outgoing().phase == Phase::Closing);
	CHECK(Outgoing().pos() == pos && Banner().pos() == pos);
	Wait(450);
	CHECK(!Outgoing().isVisible());
	Wait(3000);
	CHECK(Banner().phase == Phase::Shown && Banner().bannerOpacity < 0.6);
}

SCENARIO(PauseWhileAnotherIsOpening)
{
	obs.replay = true;
	k->OnReplayBufferStarted();
	Wait(100);
	obs.recording = true;
	Pause();
	CHECK(Showing("Recording Paused") && Outgoing().phase == Phase::Closing);
	Wait(700);
	Resume();
	Wait(800);
	CHECK(!Banner().isVisible() && !Outgoing().isVisible());
}

SCENARIO(PausedBannerReturns)
{
	obs.recording = obs.replay = true;
	Pause();
	Wait(900);
	k->OnReplayBufferSaved();
	Wait(5000);
	CHECK(Showing("Recording Paused"));
	Resume();
	Wait(700);
	CHECK(!Banner().isVisible());
	CheckShown({"Recording Paused", "Replay Saved", "Recording Paused"});
}

SCENARIO(ResumeDuringAnotherNotification)
{
	obs.recording = obs.replay = true;
	Pause();
	Wait(900);
	k->OnReplayBufferSaved();
	Wait(1000);
	Resume();
	Wait(3500);
	CHECK(!Banner().isVisible());
	CheckShown({"Recording Paused", "Replay Saved"});
}

SCENARIO(QuickResumeAndPause)
{
	obs.recording = true;
	Pause();
	Wait(800);
	Resume();
	Wait(100);
	Pause();
	Wait(4000);
	CHECK(Showing("Recording Paused") && Banner().bannerOpacity < 0.6);
}

SCENARIO(PausedPopupClosesOnResume)
{
	config.keepPausedVisible = false;
	obs.recording = true;
	Pause();
	Wait(700);
	CHECK(Showing("Recording Paused"));
	Resume();
	Wait(700);
	CHECK(!Banner().isVisible());
}

// ---- Instant Replay Fix

SCENARIO(ReplayRestartSurvivesSlowStop)
{
	config.instantReplayFix = true;
	obs.replay = true;
	k->OnReplayBufferSaved();
	CHECK(obs.replayStops == 1);
	k->OnReplayBufferStopping();
	Wait(4000);
	obs.replay = false;
	k->OnReplayBufferStopped();
	Wait(200);
	CHECK(obs.replayStarts == 1);
	obs.replay = true;
	k->OnReplayBufferStarted();

	// Saving again straight away restarts it again.
	k->OnReplayBufferSaved();
	k->OnReplayBufferStopping();
	obs.replay = false;
	k->OnReplayBufferStopped();
	Wait(200);
	CHECK(obs.replayStarts == 2);
}

SCENARIO(ReplayStoppedByUserStaysStopped)
{
	config.instantReplayFix = true;
	obs.replay = true;
	k->OnReplayBufferStopping();
	k->OnReplayBufferSaved();
	obs.replay = false;
	k->OnReplayBufferStopped();
	Wait(200);
	CHECK(obs.replayStops == 0 && obs.replayStarts == 0);
}

SCENARIO(ReplayRestartFailureIsReported)
{
	config.instantReplayFix = true;
	obs.replay = true;
	k->OnReplayBufferSaved();
	obs.replay = false;
	k->OnReplayBufferStopped();
	Wait(5900);
	CHECK(!k->restartingReplay);
	CHECK(Showing("Replay Buffer Stopped") && Banner().subtitle.startsWith("Could not restart"));
}

// ---- Settings

SCENARIO(SettingsSaveAndLoad)
{
	QTemporaryDir dir;
	const QString path = dir.path() + "/new-folder/config.json";
	k->SetConfigPath(path);
	config.screenName = "Unplugged";
	config.corner = 3;
	config.durationMs = 4200;
	config.pauseOpacityPct = 80;
	config.showStreamEnded = false;
	config.indicatorCorner = 1;
	k->OpenSettingsDialog(nullptr);
	QTimer::singleShot(0, [this]() { ClickSettings("OK"); });
	Wait(100);
	CHECK(!k->settingsDialog);
	k->OpenSettingsDialog(nullptr);
	CHECK(k->settingsDialog && k->settingsDialog->isVisible());

	const RecNotifyConfig saved = LoadRecNotifyConfig(path);
	CHECK(saved.screenName == "Unplugged");
	CHECK(saved.corner == 3 && saved.durationMs == 4200 && saved.pauseOpacityPct == 80);
	CHECK(!saved.showStreamEnded && saved.showRecStarted && saved.indicatorCorner == 1);
}

SCENARIO(SettingsCancelAndReset)
{
	config.corner = 2;
	config.showRecPaused = false;
	k->OpenSettingsDialog(nullptr);
	ClickSettings("Reset Defaults");
	const RecNotifyConfig reset = k->settingsDialog->Config();
	CHECK(reset.corner == 0 && reset.showRecPaused && reset.durationMs == 2500);
	CHECK(reset.pauseOpacityPct == 50 && reset.indicatorCorner == 2 && reset.indicatorOpacityPct == 55);
	ClickSettings("Cancel");
	Wait(50);
	CHECK(config.corner == 2 && !config.showRecPaused);
}

SCENARIO(SettingsInvalidFile)
{
	QTemporaryDir dir;
	const QString path = dir.path() + "/config.json";
	QFile f(path);
	CHECK(f.open(QIODevice::WriteOnly));
	f.write("{\"corner\": 99, \"durationMs\": -5, \"pauseOpacityPct\": \"x\"}");
	f.close();
	RecNotifyConfig loaded = LoadRecNotifyConfig(path);
	CHECK(loaded.corner == 3 && loaded.durationMs == 1000 && loaded.pauseOpacityPct == 50);
	CHECK(f.open(QIODevice::WriteOnly));
	f.write("not json");
	f.close();
	loaded = LoadRecNotifyConfig(path);
	CHECK(loaded.corner == 0 && loaded.durationMs == 2500 && loaded.showRecStarted);
}

SCENARIO(SettingsPreviews)
{
	k->OpenSettingsDialog(nullptr);
	ClickSettings("Test");
	Wait(1000);
	ClickSettings("Test Paused");
	Wait(1400);
	CHECK(Showing("Recording Paused"));
	ClickSettings("Test"); // still waiting when the dialog closes
	ClickSettings("Cancel");
	Wait(900);
	CHECK(!Banner().isVisible() && !Indicator().isVisible());
	CHECK(k->pendingToasts.isEmpty());
	CheckShown({"Recording Started", "Recording Paused"});
}

SCENARIO(SettingsApplyToPausedBanner)
{
	obs.recording = true;
	Pause();
	Wait(800);
	k->OpenSettingsDialog(nullptr);
	RecNotifyConfig changed = k->settingsDialog->Config();
	changed.corner = 3;
	k->settingsDialog->SetControls(changed);
	ClickSettings("OK");
	Wait(1300);
	CHECK(Showing("Recording Paused") && Banner().corner == 3);

	k->OpenSettingsDialog(nullptr);
	changed.showRecPaused = false;
	k->settingsDialog->SetControls(changed);
	ClickSettings("OK");
	Wait(800);
	CHECK(!Banner().isVisible());
}

// OBS can exit with the dialog open, for example from its tray icon.
SCENARIO(ExitWithSettingsOpen)
{
	recorder.stop();
	QWidget mainWindow;
	QTimer::singleShot(0, [this, &mainWindow]() { k->OpenSettingsDialog(&mainWindow); });
	Wait(300);
	QPointer<SettingsDialog> dialog = k->settingsDialog;
	CHECK(dialog && dialog->isVisible());
	ClickSettings("Test Paused");
	delete k;
	k = nullptr;
	CHECK(!dialog);
	Wait(300);
}

SCENARIO(MainWindowClosesWithSettingsOpen)
{
	auto *mainWindow = new QWidget;
	k->OpenSettingsDialog(mainWindow);
	delete mainWindow;
	CHECK(!k->settingsDialog);
	k->OpenSettingsDialog(nullptr);
	CHECK(k->settingsDialog);
}

int main(int argc, char **argv)
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	QApplication app(argc, argv);
	app.setQuitOnLastWindowClosed(false); // closing the settings must not end Wait() early
	const auto it = argc > 1 ? Scenarios().find(argv[1]) : Scenarios().end();
	if (it == Scenarios().end()) {
		printf("usage: recnotify-tests <scenario>\n");
		for (const auto &scenario : Scenarios())
			printf("  %s\n", scenario.first.c_str());
		return 2;
	}
	{
		RecNotifyTests tests;
		(tests.*(it->second))();
	}
	return failures ? 1 : 0;
}
