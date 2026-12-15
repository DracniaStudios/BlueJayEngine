#include "Application.h"

#include <Application/FrameLimiter.h>

#include <Core/Clock.h>
#include <Core/FrameStats.h>
#include <Core/Version.h>

#include <InputSystem/BindingHotkeys.h>
#include <InputSystem/InputSystem.h>

#include <Rendering/Frame/FramePipeline.h>
#include <Rendering/Renderer.h>
#include <Rendering/Window.h>

#include <SDL3/SDL.h>
#include <tracy/Tracy.hpp>

#include <array>
#include <cstdio>

namespace {

#ifdef BLUEJAY_HEADLESS
	constexpr bool HeadlessBuild = true;
#else
	constexpr bool HeadlessBuild = false;
#endif

	// Fixed-rate simulation shared by both loops, so headless and windowed runs tick identically.
	class Simulation {
	public:
		Simulation(const AppConfig& config, Game& g)
			: game(g), fixedStep(config.fixedUpdateRate), maxTicks(config.maxFixedTicks) {}

		// Runs the fixed ticks deltaTime pays for and returns false once maxFixedTicks have run.
		bool Advance(float deltaTime) {
			fixedStep.Accumulate(deltaTime);
			while (fixedStep.Step()) {
				game.ApplyCommand(ticks);  // inputs stamped for this tick, then simulate it
				game.FixedUpdate(fixedStep.StepSeconds());
				++ticks;
				if (maxTicks > 0 && ticks >= maxTicks) { return false; }
			}
			return true;
		}

		// How far (0..1) this frame is between the last two ticks; read it after Advance.
		float Alpha() const { return fixedStep.Alpha(); }

		// With a tick limit set, prints the hash in one format so runs compare line for line.
		void PrintHash(const char* mode) const {
			if (maxTicks == 0) { return; }
			std::printf("SimulationHash: %016llx after %u ticks (%s)\n",
				(unsigned long long)game.SimulationHash(), ticks, mode);
		}

	private:
		Game& game;
		FixedTimestep fixedStep;
		uint32_t maxTicks;
		uint32_t ticks = 0;
	};

	int RunHeadless(const AppConfig& config, Game& game) {
		BlueJay::Render::MeshLibrary meshes;
		game.Load(meshes);

		FrameLimiter tickPacer(float(config.fixedUpdateRate));  // wake once per fixed tick
		Clock clock;
		Simulation simulation(config, game);
		bool running = true;

		while (running) {
			tickPacer.Wait();
			running = simulation.Advance(clock.Tick());
			FrameMark;
		}

		simulation.PrintHash("headless");
		return 0;
	}

}

int Run(const AppConfig& config, Game& game) {
	if (HeadlessBuild || config.headless) { return RunHeadless(config, game); }

	// Window Data
	Window window;
	window.title = config.title;
	if (!window.Init() || !window.InitRenderer() || !window.InitTexture()) { return 1; }

	if (config.uncapped) {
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
	BlueJay::Render::MeshLibrary meshes;
	game.Load(meshes);
	Renderer renderer(SCREEN_WIDTH, SCREEN_HEIGHT); // CPU Rasterizer

	// One arena per frame in flight
	std::array<BlueJay::Memory::Arena, BlueJay::Render::FramesInFlight> frameArenas{
		BlueJay::Memory::Arena(config.frameArenaBytes),
		BlueJay::Memory::Arena(config.frameArenaBytes) 
	};
	
	FrameLimiter limiter(config.uncapped ? 0.0f : config.frameRateLimit);
	Clock clock;
	Simulation simulation(config, game);
	bool running = true;

	// Frame Profiler
	FrameStats stats;
	double elapsed = 0.0;
	uint64_t frameIndex = 0;
	bool measuring = false;  // false during warmup

	while (running) {
		limiter.Wait();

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
			if (!simulation.Advance(deltaTime)) { running = false; }
		}

		// This arena last held the packet from FramesInFlight frames ago, which nothing reads now.
		BlueJay::Memory::Arena& frameArena = frameArenas[frameIndex % BlueJay::Render::FramesInFlight];
		frameArena.reset();

		BlueJay::Render::FramePacket packet;
		packet.frameIndex = frameIndex;
		{
			ZoneScopedN("Extract");
			game.Extract(packet, frameArena, simulation.Alpha());
		}

		// Both open their own Tracy zones.
		const auto order = BlueJay::Render::PrepareFrame(packet, frameArena);
		BlueJay::Render::RecordFrame(packet, order, meshes, renderer);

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

	simulation.PrintHash("windowed");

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
