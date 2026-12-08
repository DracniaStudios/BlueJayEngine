#include "Application.h"

#include <Core/Clock.h>
#include <Core/FrameStats.h>
#include <Core/Version.h>

#include <InputSystem/BindingHotkeys.h>
#include <InputSystem/InputSystem.h>

#include <Rendering/Window.h>

#include <SDL3/SDL.h>

#include <tracy/Tracy.hpp>

int Run(const AppConfig& config, Game& game) {
	
	// Window Data
	Window window;
	window.title = config.title;
	if (!window.Init() || !window.InitRenderer() || !window.InitTexture()) { return 1; }

	if (config.benchmarkSeconds > 0.0f) {
		window.UseBenchmarkPresentMode();
		SDL_Log("Benchmark Present Mode: %s", window.PresentModeName());
	}

	window.SetMouseCaptured(config.captureMouse);

	// Input Capture
	InputSystem::InputSystem& inputSystem = InputSystem::InputSystem::getInstance();
	inputSystem.Init();
	inputSystem.LoadBindings(config.bindingsFile.c_str());
	InputSystem::BindingHotkeys hotkeys(config.rebindable, config.bindingsFile);

	// Renderer Data
	Renderer renderer(SCREEN_WIDTH, SCREEN_HEIGHT);
	Clock clock;
	FixedTimestep fixedStep(config.fixedUpdateRate);
	bool running = true;

	// Frame Profiler
	FrameStats stats;
	float elapsed = 0.0f;
	uint64_t frameIndex = 0;
	bool measuring = false;  // false during warmup

	if (!measuring && elapsed > config.warmupSeconds) {
		stats.BeginMeasure();
		measuring = true;
	}

	while (running) {
	
		const auto frameStart = std::chrono::steady_clock::now();
		{
			ZoneScopedN("Tracy");
			TracyMessageL("Frame Start");
		}

		// Event 
		{
			ZoneScopedN("Events");
			SDL_Event event;
			while (SDL_PollEvent(&event)) {
				if (event.type == SDL_EVENT_QUIT) { running = false; }
				hotkeys.ProcessEvent(event, window);
			}
		}

		const float deltaTime = clock.Tick();
		elapsed += deltaTime;
		const double frameMs = double(deltaTime) * 1000.00;

		// Warmup is over: start the measured run, so the CSV and the counters cover
		// gameplay only and not load.
		if (!measuring && elapsed > config.warmupSeconds) {
			stats.BeginMeasure();
			measuring = true;
		}

		TracyPlot("Frame ms", frameMs);
		TracyPlot("Shader compiles", double(BlueJay::Stats::shaderCompiles.load(std::memory_order_relaxed)));
		TracyPlot("Buffer reallocs", double(BlueJay::Stats::bufferReallocs.load(std::memory_order_relaxed)));
		
		if (measuring && stats.Record(frameMs, frameIndex, elapsed)) {
			SDL_Log("Hitch: %.2f ms at %.2f s (Budget: %.2f)", frameMs, elapsed, FrameStats::BudgetMs);

			char msg[64];
			const int n = std::snprintf(msg, sizeof msg, "Hitch: %.2f ms (Frame: %llu)", frameMs, (unsigned long long)frameIndex);

			TracyMessageC(msg, n, 0xFF4040);
		}
		
		++frameIndex;
		FrameMark;

		{
			ZoneScopedN("Update");
			inputSystem.Update();
			if (!game.Update(deltaTime)) { running = false; }
		}
		{
			ZoneScopedN("FixedUpdate");
			fixedStep.Accumulate(deltaTime);
			while (fixedStep.Step()) { game.FixedUpdate(fixedStep.StepSeconds()); }
			game.fixedAlpha_ = fixedStep.Alpha();
		}
		{
			ZoneScopedN("Render");
			game.Render(renderer);
		}
		{
			ZoneScopedN("Present");
			window.Present(renderer.Pixels(), frameIndex);
		}
		
		// Benchmark runs end after warmup + benchmarkSeconds; manual runs (0) go until quit.
		if (config.benchmarkSeconds > 0.0f && elapsed >= config.warmupSeconds + config.benchmarkSeconds) {
			running = false;
		}


	}

	const RunInfo info{
		BLUEJAY_BUILD_CONFIG,
		BLUEJAY_GIT_COMMIT,
		window.DriverName(),
		std::to_string(SCREEN_WIDTH) + "x" + std::to_string(SCREEN_HEIGHT),
		window.PresentModeName()
	};

	stats.AppendCSV(config.statsFile, config.runName, info);
	stats.WriteHitchesCSV(config.hitchFile, config.runName);

	// Benchmark Check
	int exitCode = 0;
	if (stats.InGameCompiles() > 0 || stats.InGameReallocs() > 0) {
		SDL_Log("FAIL: %u shader compiles, %u buffer reallocs after warmup",
			stats.InGameCompiles(), stats.InGameReallocs());
		exitCode = 2;
	}

	inputSystem.Shutdown();  // the singleton outlives SDL, so release the gamepad first
	return exitCode;          // ~Window shuts SDL down
}
