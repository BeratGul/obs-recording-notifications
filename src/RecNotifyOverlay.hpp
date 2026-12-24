#pragma once

#include <QObject>
#include <QString>
#include <memory>

class NotifyBannerWidget;
class StatusIndicatorWidget;
class QWidget;

struct RecNotifyConfig {
	QString screenName; // empty = primary monitor
	int corner = 0;     // 0=TopRight, 1=TopLeft, 2=BottomRight, 3=BottomLeft
	int durationMs = 2500;
	bool keepPausedVisible = true;
	bool minimizePaused = false;
	int pauseOpacityPct = 50;
	bool instantReplayFix = false;

	bool showStatusIndicator = true;
	int indicatorCorner = 2; // 0=TopRight, 1=TopLeft, 2=BottomRight, 3=BottomLeft
	int indicatorOpacityPct = 55;

	bool showRecStarted = true;
	bool showRecPaused = true;
	bool showRecSaved = true;
	bool showReplayStarted = true;
	bool showReplayStopped = true;
	bool showReplaySaved = true;
	bool showStreamStarted = true;
	bool showStreamEnded = true;
};

class RecNotifyController : public QObject {
	Q_OBJECT

public:
	explicit RecNotifyController(QObject *parent = nullptr);
	~RecNotifyController() override;

	void SetConfigPath(const QString &path);
	void OpenSettingsDialog(QWidget *parent);

public slots:
	void OnRecordingStarted();
	void OnRecordingPaused();
	void OnRecordingUnpaused();
	void OnRecordingStopped();
	void OnReplayBufferStarted();
	void OnReplayBufferStopped();
	void OnReplayBufferSaved();
	void OnStreamingStarted();
	void OnStreamingStopped();

private:
	void LoadConfig();
	void SaveConfig() const;
	void UpdateStatusIndicator();
	int ToastStackOffset() const;

	QString configPath;
	RecNotifyConfig config;
	bool restartingReplay = false;
	std::unique_ptr<NotifyBannerWidget> toastBanner;
	std::unique_ptr<NotifyBannerWidget> pausedBanner;
	std::unique_ptr<StatusIndicatorWidget> statusIndicator;
};
