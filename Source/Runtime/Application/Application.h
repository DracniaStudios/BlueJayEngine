#pragma once
#ifndef APPLICATION_H
#define APPLICATION_H

// Owns the window, input and main loop. A game implements Game and calls Run().

#include <Core/ArenaAllocator.h>
#include <Rendering/Frame/FramePacket.h>
#include <Rendering/MeshLibrary.h>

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

	// Frame Cap; 0 is no cap;
	float frameRateLimit = 60.0f;

	// Benchmark: No cap and No VSYNC to measure raw frame cost.
	bool uncapped = false;

	// Server Mode: No Window, GPU, or Local Input. Only ApplyCommands and FixedUpdate run once per tick
	/// Forced on in a Headless Build
	bool headless = false;

	// >0 quit after this meny fixed ticks and log Game::SimulationHash()
	// Used to check that runs have the same state.
	uint32_t maxFixedTicks = 0;

	// Bytes per frame arena (One arena per frame in flight
	size_t frameArenaBytes = 1u << 20;

};

// Per frame, Run() calls: FixedUpdate 0..n times, then Update once, then Render once.
class Game {
public:
	virtual ~Game() = default;

	virtual bool Update(float deltaTime) = 0;       
	
	virtual void FixedUpdate(float /*deltaTime*/) = 0;

	// Once before the first frame, add meshes and keep their ids.
	virtual void Load(BlueJay::Render::MeshLibrary& /*meshes*/) {}

	/// The Headless Server will only read these commands in FixedUpdate when a Client Calls them.
	// Before Fixed Update, apply input commands atamped for "tick".
	// Simulations must go through here
	virtual void ApplyCommand(uint32_t /*ticks*/) {}

	// Each frame after Update, skipped when headless.
	// Only palce to Render the Game State. Allocated Packet Arrays from the arena and live in the next slot [FrameInFlight]s later.
	virtual void Extract(BlueJay::Render::FramePacket& packet, BlueJay::Memory::Arena& frameArena) = 0;
		
	virtual void EnableFlyThrough() {} // Scripted Camera for Benchmark Runs; optional

	// Create a Deterministic Simulation Hack. What "FixedUpdate" runs.
	virtual uint64_t SimulationHash() const { return 0; }

	// How far the Current Frame is between the last two fixed Updated.
	/// Blend previous and current simulated State with it in Extract for smooth motion
	float FixedAlpha() const { return fixedAlpha; }

private:
	friend int Run(const AppConfig& config, Game& game);  // sets fixedAlpha_
	float fixedAlpha = 0.0f;
};

// Returns the process exit code.
int Run(const AppConfig& config, Game& game);

#endif // APPLICATION_H
