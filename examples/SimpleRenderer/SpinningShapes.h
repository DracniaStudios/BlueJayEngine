#pragma once

#include <Application/Application.h>
#include <Rendering/Camera/Camera.h>
#include <Rendering/Camera/CameraController.h>

#include <entt/entity/registry.hpp>

// The demo scene: a row of spinning cubes and a row of spinning pyramids.
class SpinningShapes : public Game {
public:
	SpinningShapes(int width, int height);

	void Load(BlueJay::Render::MeshLibrary& meshes) override;
	bool Update(float deltaTime) override;
	void ApplyCommand(uint32_t tick) override;
	void FixedUpdate(float deltaTime) override;
	void Extract(BlueJay::Render::FramePacket& packet, BlueJay::Memory::Arena& frameArena,
		float fixedAlpha) override;
	void EnableFlyThrough() override;
	uint64_t SimulationHash() const override;

private:

	entt::registry world;

	const Matrix4x4 projection;
	const Vector3 lightWorld = Normalize({ 0.4f, 0.8f, 0.6f });  // toward the light, world space
	Camera camera;  // starts at +Z looking down -Z
	CameraController controller;
	bool paused = false;              // simulated state, changed only by ApplyCommand
	bool pauseTogglePending = false;  // set by Update, applied at the next fixed tick
	bool flyThrough = false;  // camera follows a fixed path, move/look input is ignored
	float flyTime = 0.0f;
};
