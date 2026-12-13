#pragma once
#ifndef FRAME_LIMITER_H
#define FRAME_LIMITER_H

#include <cstdint>


// Caps the frame reate by waiting at the top of the frame before input is enabled.

class FrameLimiter {

public:
	explicit FrameLimiter(float framesPerSecond = 60.0f) { SetRate(framesPerSecond); }

	void SetRate(float framesPerSecond);
	void Wait();

private:
	uint64_t periodNs = 0; // 0 = off
	uint64_t nextFrameNs = 0; // 0 until the first Wait()
};

#endif // FRAME_LIMITER_H