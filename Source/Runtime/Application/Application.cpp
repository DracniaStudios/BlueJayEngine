#include "Application.h"

#include <Application/FrameLimiter.h>
#include <Application/Simulation.h>

#include <Core/Clock.h>
#include <tracy/Tracy.hpp>

int RunServer(const AppConfig& config, Game& game) {
	// Load still runs for meshes
	BlueJay::Render::MeshLibrary meshes;
	game.Load(meshes);

	FrameLimiter tickPacer(static_cast<float>(config.fixedUpdateRate));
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