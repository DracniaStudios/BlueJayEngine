#pragma once
#ifndef WINDOW_H
#define WINDOW_H

#include <cstdint>
#include <string>

// SDL types stay out of this header; every SDL call lives in Window.cpp.
struct SDL_Window;

inline constexpr int SCREEN_WIDTH = 640;
inline constexpr int SCREEN_HEIGHT = 320;

class Window {

public:
	std::string title = "BlueJay - Window (Version)";

public:
	Window() = default;
	~Window() { Shutdown(); }
	Window(const Window&) = delete;
	Window& operator=(const Window&) = delete;

	// Call in this order. Each returns false on failure.
	bool Init(); // SDL Video + Gamepad

	bool Open(); // OS Window, ScreenSize scaled by 2

	void Shutdown(); // safe to call more than once
	
	void SetTitle(const char* text);

	void SetMouseCaptured(bool captured);

	SDL_Window* NativeHandle() const { return sdlWindow; }

private:
	SDL_Window* sdlWindow = nullptr;
	bool initialized = false;
};

#endif // WINDOW_H
