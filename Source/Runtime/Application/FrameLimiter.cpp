#include "FrameLimiter.h"

#include <SDL3/SDL_timer.h>
#include <tracy/Tracy.hpp>

void FrameLimiter::SetRate(float framesPerSecond) {

	periodNs = framesPerSecond > 0.0f ? uint64_t(1'000'000'000.0 / double(framesPerSecond)) : 0;
	nextFrameNs = 0;

}

void FrameLimiter::Wait() {
	if (periodNs == 0) return;
	ZoneScopedN("Frame Limiter");

	const uint64_t now = SDL_GetTicksNS();
	if (nextFrameNs == 0 || now > nextFrameNs + periodNs) {
		// First Frame or more than a frame late : Restart
		nextFrameNs = now + periodNs;
		return;
	}

	if (now < nextFrameNs) {
		// Sleeps then spins for the last stretch
		SDL_DelayPrecise(nextFrameNs - now);
	}

	nextFrameNs += periodNs;


}