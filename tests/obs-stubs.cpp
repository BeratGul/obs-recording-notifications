#include "obs-stubs.hpp"

#include <obs-frontend-api.h>
#include <obs.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <thread>

FakeObs obs;

static signal_callback_t stopCallback;
static void *stopCallbackData;
static long long stopCode;

static obs_output_t *const kOutput = reinterpret_cast<obs_output_t *>(1);
static obs_weak_output_t *const kWeakOutput = reinterpret_cast<obs_weak_output_t *>(2);
static signal_handler_t *const kSignals = reinterpret_cast<signal_handler_t *>(3);

void FakeObs::StopRecordingOutput(int code)
{
	recording = paused = false;
	stopCode = code;
	std::thread([]() {
		if (stopCallback)
			stopCallback(stopCallbackData, nullptr);
	}).join();
}

extern "C" {

bool obs_frontend_recording_active(void) { return obs.recording; }
bool obs_frontend_recording_paused(void) { return obs.paused; }
bool obs_frontend_replay_buffer_active(void) { return obs.replay; }
bool obs_frontend_streaming_active(void) { return obs.streaming; }
void obs_frontend_replay_buffer_start(void) { obs.replayStarts++; }
void obs_frontend_replay_buffer_stop(void) { obs.replayStops++; }
char *obs_frontend_get_last_recording(void) { return nullptr; }
char *obs_frontend_get_last_replay(void) { return nullptr; }

obs_output_t *obs_frontend_get_recording_output(void) { return kOutput; }
void obs_output_release(obs_output_t *) {}
obs_weak_output_t *obs_output_get_weak_output(obs_output_t *) { return kWeakOutput; }
void obs_weak_output_release(obs_weak_output_t *) {}
obs_output_t *obs_weak_output_get_output(obs_weak_output_t *) { return kOutput; }
bool obs_weak_output_references_output(obs_weak_output_t *, obs_output_t *) { return true; }
signal_handler_t *obs_output_get_signal_handler(const obs_output_t *) { return kSignals; }

void signal_handler_connect(signal_handler_t *, const char *, signal_callback_t callback, void *data)
{
	stopCallback = callback;
	stopCallbackData = data;
}

void signal_handler_disconnect(signal_handler_t *, const char *, signal_callback_t, void *)
{
	stopCallback = nullptr;
}

bool calldata_get_data(const calldata_t *, const char *, void *out, size_t size)
{
	memcpy(out, &stopCode, size);
	return true;
}

void bfree(void *) {}

void blog(int, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	vprintf(format, args);
	va_end(args);
	putchar('\n');
}
}
