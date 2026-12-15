#include "RecNotifyOverlay.hpp"

#include <obs-frontend-api.h>
#include <obs-module.h>

#include <QMetaObject>
#include <QPointer>
#include <QWidget>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("obs-recording-notifications", "en-US")

static QPointer<RecNotifyController> g_controller;

static void on_frontend_event(enum obs_frontend_event event, void *)
{
	if (!g_controller)
		return;

	switch (event) {
	case OBS_FRONTEND_EVENT_RECORDING_STARTED:
		QMetaObject::invokeMethod(g_controller, &RecNotifyController::OnRecordingStarted,
					  Qt::QueuedConnection);
		break;
	case OBS_FRONTEND_EVENT_RECORDING_PAUSED:
		QMetaObject::invokeMethod(g_controller, &RecNotifyController::OnRecordingPaused,
					  Qt::QueuedConnection);
		break;
	case OBS_FRONTEND_EVENT_RECORDING_UNPAUSED:
		QMetaObject::invokeMethod(g_controller, &RecNotifyController::OnRecordingUnpaused,
					  Qt::QueuedConnection);
		break;
	case OBS_FRONTEND_EVENT_RECORDING_STOPPED:
		QMetaObject::invokeMethod(g_controller, &RecNotifyController::OnRecordingStopped,
					  Qt::QueuedConnection);
		break;
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED:
		QMetaObject::invokeMethod(g_controller, &RecNotifyController::OnReplayBufferStarted,
					  Qt::QueuedConnection);
		break;
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED:
		QMetaObject::invokeMethod(g_controller, &RecNotifyController::OnReplayBufferStopped,
					  Qt::QueuedConnection);
		break;
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED:
		QMetaObject::invokeMethod(g_controller, &RecNotifyController::OnReplayBufferSaved,
					  Qt::QueuedConnection);
		break;
	case OBS_FRONTEND_EVENT_STREAMING_STARTED:
		QMetaObject::invokeMethod(g_controller, &RecNotifyController::OnStreamingStarted,
					  Qt::QueuedConnection);
		break;
	case OBS_FRONTEND_EVENT_STREAMING_STOPPED:
		QMetaObject::invokeMethod(g_controller, &RecNotifyController::OnStreamingStopped,
					  Qt::QueuedConnection);
		break;
	case OBS_FRONTEND_EVENT_EXIT:
		delete g_controller;
		g_controller = nullptr;
		break;
	default:
		break;
	}
}

static void on_tools_menu_click(void *)
{
	if (!g_controller)
		return;
	QWidget *mainWindow = static_cast<QWidget *>(obs_frontend_get_main_window());
	g_controller->OpenSettingsDialog(mainWindow);
}

bool obs_module_load(void)
{
	QWidget *mainWindow = static_cast<QWidget *>(obs_frontend_get_main_window());
	g_controller = new RecNotifyController(mainWindow);
	if (char *cfgPath = obs_module_get_config_path(obs_current_module(), "config.json")) {
		g_controller->SetConfigPath(QString::fromUtf8(cfgPath));
		bfree(cfgPath);
	}
	obs_frontend_add_event_callback(on_frontend_event, nullptr);
	obs_frontend_add_tools_menu_item("Recording Notifications...", on_tools_menu_click, nullptr);
	blog(LOG_INFO, "[obs-recording-notifications] plugin loaded (version 1.0.0)");
	return true;
}

void obs_module_unload(void)
{
	obs_frontend_remove_event_callback(on_frontend_event, nullptr);
	if (g_controller) {
		delete g_controller;
		g_controller = nullptr;
	}
}

const char *obs_module_name(void)
{
	return "OBS Recording Notifications";
}

const char *obs_module_description(void)
{
	return "On-screen recording/replay notifications and persistent Recording Paused banner for OBS Studio.";
}
