#pragma once

#include <QString>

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

// Missing or invalid values fall back to the defaults above.
RecNotifyConfig LoadRecNotifyConfig(const QString &path);
void SaveRecNotifyConfig(const QString &path, const RecNotifyConfig &config);
