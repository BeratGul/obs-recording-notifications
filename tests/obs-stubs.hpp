#pragma once

// The state of the simulated OBS, set by the tests.
struct FakeObs {
	bool recording = false;
	bool paused = false;
	bool replay = false;
	bool streaming = false;

	int replayStarts = 0;
	int replayStops = 0;

	// Stops the recording and emits its "stop" signal from another thread, like OBS does.
	void StopRecordingOutput(int code);
};

extern FakeObs obs;
