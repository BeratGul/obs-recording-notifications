#include "RecNotifyController.hpp"

#include <obs-frontend-api.h>
#include <obs-module.h>

#include <QMetaObject>
#include <QPointer>
#include <QWidget>

static obs_module_t *obs_module_pointer;

MODULE_EXPORT void obs_module_set_pointer(obs_module_t *module)
{
	obs_module_pointer = module;
}

obs_module_t *obs_current_module(void)
{
	return obs_module_pointer;
}

MODULE_EXPORT uint32_t obs_module_ver(void)
{
	// Only uses OBS 30+ frontend APIs so one binary loads on OBS 30, 31, 32, and 33+.
	return MAKE_SEMANTIC_VERSION(30, 0, 0);
}

static QPointer<RecNotifyController> g_controller;

static void on_frontend_event(enum obs_frontend_event event, void *)
{
	if (!g_controller)
		return;

	switch (event) {
	case OBS_FRONTEND_EVENT_RECORDING_STARTING:
		// Runs directly so the output is being watched before the recording starts.
		g_controller->OnRecordingStarting();
		break;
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
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPING:
		QMetaObject::invokeMethod(g_controller, &RecNotifyController::OnReplayBufferStopping,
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
	blog(LOG_INFO, "[obs-recording-notifications] plugin loaded (version " PLUGIN_VERSION ")");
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
