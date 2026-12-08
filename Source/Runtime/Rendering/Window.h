#pragma once
#ifndef WINDOW_H
#define WINDOW_H

#include <cstdint>
#include <string>

// SDL types stay out of this header; every SDL call lives in Window.cpp.
struct SDL_Window;
struct SDL_GPUDevice;
struct SDL_GPUTexture;
struct SDL_GPUTransferBuffer;

namespace {
	constexpr int SCREEN_WIDTH = 640;
	constexpr int SCREEN_HEIGHT = 320;
}

class Window {

public:
	std::string title = "BlueJay - Window (Version)";

public:
	Window() = default;
	~Window() { Shutdown(); }
	Window(const Window&) = delete;
	Window& operator=(const Window&) = delete;

	// Call in this order. Each returns false on failure.
	bool Init();
	bool InitRenderer();
	bool InitTexture();
	void Shutdown(); // safe to call more than once

	// Shows a SCREEN_WIDTH x SCREEN_HEIGHT ARGB8888 framebuffer.
	void Present(const uint32_t* pixels, uint64_t frameIndex);
	void SetTitle(const char* text);
	void SetMouseCaptured(bool captured);

	void UseBenchmarkPresentMode(); // Use SDL_RENDER_PRESENTVSYNC to limit framerate to monitor refresh rate. This is the default.
	const char* PresentModeName() const { return presentModeName; }

	const char* DriverName() const;

private:
	SDL_Window* sdlWindow = nullptr;
	SDL_GPUDevice* device = nullptr;
	SDL_GPUTexture* frameBuffer = nullptr; // GPU texture for the framebuffer (Copy of CPU pixels)
	SDL_GPUTransferBuffer* upload = nullptr; // GPU transfer buffer for uploading CPU pixels to GPU texture 
	const char* presentModeName = "vsync";
	bool initialized = false;
};

#endif // WINDOW_H
