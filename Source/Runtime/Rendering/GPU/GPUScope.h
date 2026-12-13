#pragma once 

#ifndef GPU_SCOPE_H
#define GPU_SCOPE_H

#include <SDL3/SDL_gpu.h>
#include <tracy/Tracy.hpp>

struct GPUScope {

	SDL_GPUCommandBuffer* commandBuffer;

	GPUScope(SDL_GPUCommandBuffer* cmd, const char* name) : commandBuffer(cmd) {

#if BLUEJAY_GPU_DEBUG
		SDL_PushGPUDebugGroup(cmd, name);
#else
		(void)name;
#endif

	}

	~GPUScope() {
#if BLUEJAY_GPU_DEBUG
		SDL_PopGPUDebugGroup(commandBuffer);
#endif
	}

};

// For each "{}" block, like ZoneScopedN itself, the name must be a literal string.
#define BLUEJAY_GPU_SCOPE(commandBuffer, name) ZoneScopedN(name); GPUScope bluejayGPUScope_(commandBuffer, name)


#endif // GPU_SCOPE_H