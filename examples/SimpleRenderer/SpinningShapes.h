#pragma once

#include <Application/Application.h>
#include <Rendering/Camera/Camera.h>
#include <Rendering/Camera/CameraController.h>

#include <entt/entity/registry.hpp>

// The demo scene: a spinning cube and pyramid with a row of cubes behind them.
class SpinningShapes : public Game {
public:
	SpinningShapes(int width, int height);

	void Load(BlueJay::Render::MeshLibrary& meshes) override;
	bool Update(float deltaTime) override;
	void FixedUpdate(float deltaTime) override;
	void Extract(BlueJay::Render::FramePacket& packet, BlueJay::Memory::Arena& frameArena) override;
	void EnableFlyThrough() override;
	uint64_t SimulationHash() const override;

private:

	entt::registry world;

	const Matrix4x4 projection;
	const Vector3 lightWorld = Normalize({ 0.4f, 0.8f, 0.6f });  // toward the light, world space
	Camera camera;  // starts at +Z looking down -Z
	CameraController controller;
	bool paused = false;
	bool flyThrough = false;  // camera follows a fixed path, move/look input is ignored
	float flyTime = 0.0f;
};
