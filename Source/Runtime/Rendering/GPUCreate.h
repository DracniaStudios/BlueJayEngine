#pragma once
#ifndef GPU_CREATE_H
#define GPU_CREATE_H

// SDL GPU objects are created through these wrappers so that every one carries a debug
// name (readable RenderDoc / Nsight / RGP captures) and the BlueJay::Stats counters
// cannot be skipped. Names only show up on a device created with debug mode on.
//
// SDL types stay out of this header; every SDL call lives in GPUCreate.cpp.
struct SDL_GPUDevice;
struct SDL_GPUCommandBuffer;
struct SDL_GPUGraphicsPipeline;
struct SDL_GPUTexture;
struct SDL_GPUBuffer;
struct SDL_GPUGraphicsPipelineCreateInfo;
struct SDL_GPUTextureCreateInfo;
struct SDL_GPUBufferCreateInfo;

namespace BlueJay::GPU {
	// Bumps BlueJay::Stats::shaderCompiles.
	SDL_GPUGraphicsPipeline* CreateGraphicsPipeline(
		SDL_GPUDevice* device,
		const SDL_GPUGraphicsPipelineCreateInfo& info,
		const char* name);
	// Bumps BlueJay::Stats::bufferReallocs. Run() zeroes the counters when warmup ends, so a
	// buffer created after that is one that had to be allocated or grown during gameplay.
	SDL_GPUBuffer* CreateBuffer(
		SDL_GPUDevice* device,
		const SDL_GPUBufferCreateInfo& info,
		const char* name);
	// Not counted: render targets are legitimately recreated when the window resizes.
	SDL_GPUTexture* CreateTexture(
		SDL_GPUDevice* device,
		const SDL_GPUTextureCreateInfo& info,
		const char* name);
} // namespace BlueJay::GPU


// Names everything recorded on a command buffer while in scope, so a capture lists the
// frame by pass:
//   { GPUDebugGroup group(commandBuffer, "Depth prepass"); ...record the pass... }
class GPUDebugGroup {
public:
	GPUDebugGroup(SDL_GPUCommandBuffer* commandBuffer, const char* name);
	~GPUDebugGroup();
	GPUDebugGroup(const GPUDebugGroup&) = delete;
	GPUDebugGroup& operator=(const GPUDebugGroup&) = delete;

private:
	SDL_GPUCommandBuffer* commandBuffer;
};

#endif // GPU_CREATE_H
