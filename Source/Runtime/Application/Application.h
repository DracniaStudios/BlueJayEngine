#pragma once
#ifndef APPLICATION_H
#define APPLICATION_H

// Owns the window, input and main loop. A game implements Game and calls Run().

#include <Core/ArenaAllocator.h>
#include <Rendering/Frame/FramePacket.h>
#include <Rendering/MeshLibrary.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct AppConfig {
	std::string title = "BlueJay";
	
	std::string bindingsFile = "bindings.cfg";
	std::string statsFile = "frametimes_v2.csv";
	std::string hitchFile = "hitches.csv";
	std::string runName = "manual";

	// > 0: quit after warmup + this many seconds. The CSV row is written either way.
	float benchmarkSeconds = 0.0f;
	
	// Skip Startup Frames
	float warmupSeconds = 1.0f;

	// Game::FixedUpdate calls per second, independent of the frame rate.
	int fixedUpdateRate = 60;

	std::vector<int> rebindable;   // F1, F2, ... rebind these in order
	bool captureMouse = true;

	// Frames per second cap; 0 is no cap.
	float frameRateLimit = 60.0f;

	// Benchmark: no frame cap and no VSYNC, to measure raw frame cost.
	bool uncapped = false;

	// Server mode (forced on in a BLUEJAY_HEADLESS build): no window, GPU or local input, only fixed ticks.
	bool headless = false;

	// Print the First Frame's Render Graph
	bool dumpRenderGraph = false;
	
	// > 0: quit after this many fixed ticks and print Game::SimulationHash() to compare runs.
	uint32_t maxFixedTicks = 0;

	// Bytes per frame arena (one arena per frame in flight).
	size_t frameArenaBytes = 1u << 20;
};

// Per frame, Run() calls Update once, ApplyCommand + FixedUpdate 0..n times, then Extract once.
class Game {
public:
	virtual ~Game() = default;

	// Once before the first frame, add meshes and keep their ids.
	virtual void Load(BlueJay::Render::MeshLibrary& /*meshes*/) {}

	// Per frame input and camera work; return false to quit.
	virtual bool Update(float deltaTime) = 0;

	// Before each FixedUpdate, apply the input commands stamped for this tick (simulated state only changes here).
	virtual void ApplyCommand(uint32_t /*tick*/) {}

	// Fixed-rate simulation that runs 0..n times per frame, so don't read "pressed this frame" input here.
	virtual void FixedUpdate(float fixedDeltaTime) = 0;

	// Fills the packet from frameArena, blending the last two ticks by fixedAlpha (0..1) for smooth motion.
	virtual void Extract(BlueJay::Render::FramePacket& packet, BlueJay::Memory::Arena& frameArena,
		float fixedAlpha) = 0;

	virtual void EnableFlyThrough() {}  // scripted camera for benchmark runs; optional

	// Hash of the simulated state (what FixedUpdate advances), for determinism checks.
	virtual uint64_t SimulationHash() const { return 0; }
};

// Returns the Server loop in headless.
int RunServer(const AppConfig& config, Game& game);

#endif // APPLICATION_H
