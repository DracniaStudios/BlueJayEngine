#include "Window.h"

#include <SDL3/SDL.h>
#include <Rendering/GPUCreate.h>
#include <Rendering/GPUScope.h>
#include <tracy/Tracy.hpp>

#include <cstring>
#include <cstdio>
#include <algorithm>

namespace {
	SDL_GPUBlitRegion LetterboxRect(SDL_GPUTexture* texture, Uint32 screenWidth, Uint32 screenHeight) {
		
		const Uint32 scale = std::max<Uint32>(1, std::min(screenWidth / SCREEN_WIDTH, screenHeight / SCREEN_HEIGHT));
		const Uint32 deltaWidth = std::min<Uint32>(screenWidth, SCREEN_WIDTH * scale);
		const Uint32 deltaHeight = std::min<Uint32>(screenHeight, SCREEN_HEIGHT * scale);

		SDL_GPUBlitRegion region{};
		region.texture = texture;
		region.x = (screenWidth - deltaWidth) / 2;
		region.y = (screenHeight - deltaHeight) / 2;
		region.w = deltaWidth;
		region.h = deltaHeight;

		return region;
	}
}

bool Window::Init() {

	if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
		std::fprintf(stderr, "SDL_INIT Failed: %s\n", SDL_GetError());
		return false;
	}
	initialized = true;
	return true;
}

bool Window::InitRenderer() 
{
	sdlWindow = SDL_CreateWindow(title.c_str(), SCREEN_WIDTH * 2, SCREEN_HEIGHT * 2, SDL_WINDOW_RESIZABLE);

	if (!sdlWindow) {
		std::fprintf(stderr, "Window creation failed: %s\n", SDL_GetError());
		return false;
	}

	SDL_SetHint(SDL_HINT_GPU_DRIVER, "vulkan");

	device = SDL_CreateGPUDevice(
		SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL,
		BLUEJAY_GPU_DEBUG != 0,
		nullptr
	);

	if (!device || !SDL_ClaimWindowForGPUDevice(device, sdlWindow)) {
		std::fprintf(stderr, "GPU device creation failed: %s\n", SDL_GetError());
		return false;
	}

	// SDL_SetRenderLogicalPresentation(sdlRenderer, SCREEN_WIDTH, SCREEN_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX);
	return true;
}

bool Window::InitTexture() {
	
	SDL_GPUTextureCreateInfo textureInfo{};

	textureInfo.type = SDL_GPU_TEXTURETYPE_2D;
	textureInfo.format = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
	textureInfo.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER; // blit source
	textureInfo.width = SCREEN_WIDTH;
	textureInfo.height = SCREEN_HEIGHT;
	textureInfo.layer_count_or_depth = 1;
	textureInfo.num_levels = 1;

	frameBuffer = BlueJay::GPU::CreateTexture(device, textureInfo, "CPU Framebuffer");

	SDL_GPUTransferBufferCreateInfo transferBufferInfo{};
	
	transferBufferInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
	transferBufferInfo.size = SCREEN_WIDTH * SCREEN_HEIGHT * sizeof(uint32_t);
	upload = BlueJay::GPU::CreateTransferBuffer(device, transferBufferInfo, "Framebuffer Upload");

	return frameBuffer && upload;
}

void Window::UseBenchmarkPresentMode() {
	SDL_GPUPresentMode mode = SDL_GPU_PRESENTMODE_VSYNC;

	if (SDL_WindowSupportsGPUPresentMode(device, sdlWindow, SDL_GPU_PRESENTMODE_IMMEDIATE)) {
		mode = SDL_GPU_PRESENTMODE_IMMEDIATE; presentModeName = "immediate";
	}
	else if (SDL_WindowSupportsGPUPresentMode(device, sdlWindow, SDL_GPU_PRESENTMODE_MAILBOX)) {
		mode = SDL_GPU_PRESENTMODE_MAILBOX;   presentModeName = "mailbox";
	}
	SDL_SetGPUSwapchainParameters(device, sdlWindow, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode);
}


void Window::Present(const uint32_t* pixels, uint64_t frameIndex) {
	SDL_GPUCommandBuffer* cmdBuffer = SDL_AcquireGPUCommandBuffer(device);
	
	// Profiler Scope
	{
		BLUEJAY_GPU_SCOPE(cmdBuffer, "Frame");
#if BLUEJAY_GPU_DEBUG

		char label[32];
		std::snprintf(label, sizeof label, "Frame %llu", (unsigned long long)frameIndex);

		//Match the Frame Column
		SDL_InsertGPUDebugLabel(cmdBuffer, label);

#else
		(void)frameIndex;
#endif

		BlueJay::GPU::CreateTexture(device, info, "Fail");

		{
			// the map / memcpy / unmap and copy pass from Step 4, unchanged
			BLUEJAY_GPU_SCOPE(cmdBuffer, "Upload CPU Framebuffer");
			// Copy the CPU framebuffer to the GPU transfer buffer, then unmap it.
			void* dst = SDL_MapGPUTransferBuffer(device, upload, /*cycle*/ true);
			std::memcpy(dst, pixels, SCREEN_WIDTH * SCREEN_HEIGHT * sizeof(uint32_t));
			SDL_UnmapGPUTransferBuffer(device, upload);

			// Send GPU commands to copy the CPU framebuffer to the GPU texture, then blit the GPU texture to the window.
			SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmdBuffer);
			SDL_GPUTextureTransferInfo src{ upload, 0, SCREEN_WIDTH, SCREEN_HEIGHT };
			SDL_GPUTextureRegion region{ frameBuffer, 0, 0, 0, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 1 };

			SDL_UploadToGPUTexture(copy, &src, &region, /*cycle*/ true);
			SDL_EndGPUCopyPass(copy);
		}

		{
			// the swapchain acquire and blit from Step 4, unchanged
			BLUEJAY_GPU_SCOPE(cmdBuffer, "Blit To Swapchain");

			SDL_GPUTexture* swap = nullptr;
			Uint32 swapWidth = 0, swapHeight = 0;
			SDL_WaitAndAcquireGPUSwapchainTexture(cmdBuffer, sdlWindow, &swap, &swapWidth, &swapHeight);

			if (swap) {
				SDL_GPUBlitInfo blitInfo{};
				blitInfo.source = { frameBuffer, 0, 0, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT };
				blitInfo.destination = LetterboxRect(swap, swapWidth, swapHeight);
				blitInfo.load_op = SDL_GPU_LOADOP_CLEAR;
				blitInfo.filter = SDL_GPU_FILTER_NEAREST;
				SDL_BlitGPUTexture(cmdBuffer, &blitInfo);
			}
		}
	}

	SDL_SubmitGPUCommandBuffer(cmdBuffer);

}

void Window::SetTitle(const char* text) {
	SDL_SetWindowTitle(sdlWindow, text);
}

void Window::SetMouseCaptured(bool captured) {
	SDL_SetWindowRelativeMouseMode(sdlWindow, captured);
}

const char* Window::DriverName() const {
	return device ? SDL_GetGPUDeviceDriver(device) : "none";
}

void Window::Shutdown() {

	if (!initialized) { return; }
	
	if (device) {
		SDL_WaitForGPUIdle(device);
		
		if (upload) { SDL_ReleaseGPUTransferBuffer(device, upload); upload = nullptr; }
		if (frameBuffer) { SDL_ReleaseGPUTexture(device, frameBuffer); frameBuffer = nullptr; }
		if (sdlWindow) { SDL_ReleaseWindowFromGPUDevice(device, sdlWindow); }

	}
	
	SDL_DestroyGPUDevice(device);
	device = nullptr;

	if (sdlWindow) { SDL_DestroyWindow(sdlWindow); sdlWindow = nullptr; }
	SDL_Quit();
	initialized = false;
}
