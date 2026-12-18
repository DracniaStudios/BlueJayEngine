#include "Window.h"

#include <SDL3/SDL.h>

#include <cstdio>


bool Window::Init() {

	if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
		std::fprintf(stderr, "SDL_INIT Failed: %s\n", SDL_GetError());
		return false;
	}
	initialized = true;
	return true;
}

bool Window::Open() {
	sdlWindow = SDL_CreateWindow(title.c_str(), SCREEN_WIDTH * 2, SCREEN_HEIGHT * 2, SDL_WINDOW_RESIZABLE);

	if (!sdlWindow) {
		std::fprintf(stderr, "Window creation failed: %s\n", SDL_GetError());
		return false;
	}
	return true;
}

void Window::SetTitle(const char* text) {
	SDL_SetWindowTitle(sdlWindow, text);
}

void Window::SetMouseCaptured(bool captured) {
	SDL_SetWindowRelativeMouseMode(sdlWindow, captured);
}


void Window::Shutdown() {

	if (!initialized) { return; }
	
	if (sdlWindow) { SDL_DestroyWindow(sdlWindow); sdlWindow = nullptr; }
	SDL_Quit();
	initialized = false;
}
