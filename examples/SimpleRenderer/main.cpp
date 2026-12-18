// SimpleRenderer - a minimal 3D renderer example for BlueJay.
//
// A CPU rasterizer draws a spinning cube and pyramid (flat shaded, z-buffered,
// back-face culled) into a framebuffer that SDL3 presents in a window.
//
// main() only configures the app. The window, input and loop live in
// Application/, and the scene lives in SpinningShapes.
//
// Controls (defaults): WASD move, Space/Alt up/down, Shift sprints, mouse looks, F toggles the
// spin, Esc quits. Gamepad (SDL standard layout): left stick moves, right stick looks,
// shoulders go up/down, left stick click sprints, West button toggles the spin, Start quits.
// Rebind keys with F1..F8 (Forward, Backward, Left, Right, Up, Down, Spin, Quit), then press
// the new key; Esc cancels. Bindings are saved to bindings.cfg.

#include <Application/Application.h>
#include <Core/Version.h>
#include <InputSystem/InputSystem.h>
#include <Rendering/Window.h>

#if !defined(BLUEJAY_HEADLESS)
#include <Client/ClientLoop.h>
#endif

#include "SpinningShapes.h"

#include <iostream>
#include <string>
#include <string_view>

int main(int argc, char* argv[]) {
	namespace Inp = InputSystem;

	AppConfig config;
	config.title = std::string("BlueJay SimpleRenderer (engine ") + BlueJay::VersionString() + ")";
	config.rebindable = {
		Inp::ACTION_MOVE_FORWARD,
		Inp::ACTION_MOVE_BACKWARD,
		Inp::ACTION_MOVE_LEFT,
		Inp::ACTION_MOVE_RIGHT,
		Inp::ACTION_EDITOR_UP,
		Inp::ACTION_EDITOR_DOWN,
		Inp::ACTION_MOVE_INTERACT,
		Inp::ACTION_UI_PAUSE };

	SpinningShapes game(SCREEN_WIDTH, SCREEN_HEIGHT);
	bool paced = false;  // benchmark at the normal frame cap and present mode

	// Command-line arguments, where settings that depend on several flags are set after the loop so order doesn't matter.
	for (int i = 1; i < argc; ++i) {
		const std::string_view arg = argv[i];

		if (arg == "--flythrough") {
			// Benchmark: follow the scripted camera path for 30 s, then write frametimes.csv.
			config.benchmarkSeconds = 30.0f;
			config.runName = "flythrough";
			game.EnableFlyThrough();
		}
		else if (arg == "--paced") { paced = true; }
		else if (arg == "--headless") { config.headless = true; }
		else if (arg == "--ticks" && i + 1 < argc) { config.maxFixedTicks = std::stoul(argv[++i]); }
		else if (arg == "--seconds" && i + 1 < argc) { config.benchmarkSeconds = std::stof(argv[++i]); }
		else if (arg == "--run" && i + 1 < argc) { config.runName = argv[++i]; }
		else if (arg == "--csv" && i + 1 < argc) { config.statsFile = argv[++i]; }
		else if (arg == "--dump-graph") { config.dumpRenderGraph = true; }
		else {
			std::cerr << "Unknown argument: " << arg << "\nUsage: SimpleRenderer [--flythrough] [--paced]"
				" [--seconds <n>] [--run <name>] [--csv <path>] [--headless] [--ticks <n>]\n";
			return 1;
		}
	}

	// Benchmark runs measure raw frame cost (no cap, no VSYNC) unless --paced.
	config.uncapped = config.benchmarkSeconds > 0.0f && !paced;
	if (paced && config.runName == "flythrough") { config.runName = "flythrough_paced"; }

#if defined(BLUEJAY_HEADLESS)
	return RunServer(config, game);
#else
	return RunClient(config, game);
#endif[
}
