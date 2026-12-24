#include "RecNotifyConfig.hpp"

#include <util/base.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

RecNotifyConfig LoadRecNotifyConfig(const QString &path)
{
	RecNotifyConfig config;
	QFile f(path);
	if (path.isEmpty() || !f.open(QIODevice::ReadOnly))
		return config;
	const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
	if (obj.contains("screenName"))
		config.screenName = obj["screenName"].toString();
	if (obj.contains("corner"))
		config.corner = qBound(0, obj["corner"].toInt(0), 3);
	if (obj.contains("durationMs"))
		config.durationMs = qBound(1000, obj["durationMs"].toInt(2500), 10000);
	if (obj.contains("keepPausedVisible"))
		config.keepPausedVisible = obj["keepPausedVisible"].toBool(true);
	if (obj.contains("minimizePaused"))
		config.minimizePaused = obj["minimizePaused"].toBool(false);
	if (obj.contains("pauseOpacityPct"))
		config.pauseOpacityPct = qBound(10, obj["pauseOpacityPct"].toInt(50), 100);
	if (obj.contains("instantReplayFix"))
		config.instantReplayFix = obj["instantReplayFix"].toBool(false);
	if (obj.contains("showStatusIndicator"))
		config.showStatusIndicator = obj["showStatusIndicator"].toBool(true);
	if (obj.contains("indicatorCorner"))
		config.indicatorCorner = qBound(0, obj["indicatorCorner"].toInt(2), 3);
	if (obj.contains("indicatorOpacityPct"))
		config.indicatorOpacityPct = qBound(15, obj["indicatorOpacityPct"].toInt(55), 100);

	config.showRecStarted = obj["showRecStarted"].toBool(true);
	config.showRecPaused = obj["showRecPaused"].toBool(true);
	config.showRecSaved = obj["showRecSaved"].toBool(true);
	config.showReplayStarted = obj["showReplayStarted"].toBool(true);
	config.showReplayStopped = obj["showReplayStopped"].toBool(true);
	config.showReplaySaved = obj["showReplaySaved"].toBool(true);
	config.showStreamStarted = obj["showStreamStarted"].toBool(true);
	config.showStreamEnded = obj["showStreamEnded"].toBool(true);
	return config;
}

void SaveRecNotifyConfig(const QString &path, const RecNotifyConfig &config)
{
	if (path.isEmpty())
		return;
	QDir().mkpath(QFileInfo(path).absolutePath());
	QJsonObject obj;
	obj["screenName"] = config.screenName;
	obj["corner"] = config.corner;
	obj["durationMs"] = config.durationMs;
	obj["keepPausedVisible"] = config.keepPausedVisible;
	obj["minimizePaused"] = config.minimizePaused;
	obj["pauseOpacityPct"] = config.pauseOpacityPct;
	obj["instantReplayFix"] = config.instantReplayFix;
	obj["showStatusIndicator"] = config.showStatusIndicator;
	obj["indicatorCorner"] = config.indicatorCorner;
	obj["indicatorOpacityPct"] = config.indicatorOpacityPct;
	obj["showRecStarted"] = config.showRecStarted;
	obj["showRecPaused"] = config.showRecPaused;
	obj["showRecSaved"] = config.showRecSaved;
	obj["showReplayStarted"] = config.showReplayStarted;
	obj["showReplayStopped"] = config.showReplayStopped;
	obj["showReplaySaved"] = config.showReplaySaved;
	obj["showStreamStarted"] = config.showStreamStarted;
	obj["showStreamEnded"] = config.showStreamEnded;

	// QSaveFile replaces the old file only after a complete write, so a crash cannot wipe settings.
	QSaveFile f(path);
	const QByteArray json = QJsonDocument(obj).toJson(QJsonDocument::Indented);
	if (!f.open(QIODevice::WriteOnly) || f.write(json) != json.size() || !f.commit()) {
		blog(LOG_WARNING, "[obs-recording-notifications] could not save settings to '%s': %s",
		     path.toUtf8().constData(), f.errorString().toUtf8().constData());
	}
}
