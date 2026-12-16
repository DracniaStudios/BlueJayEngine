#include "SpinningShapes.h"

#include <Core/FrameStats.h>
#include <InputSystem/InputSystem.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <bit>

namespace {
	constexpr float PI = 3.14159265358979f;

	// Fly-through: a loop around the scene. Yaw is kept continuous (no wrap) so each leg
	// turns the short way. The last waypoint repeats the first one.
	struct Waypoint { Vector3 position; float yaw, pitch; };
	constexpr Waypoint kPath[] = {
		{ {   0.0f, 0.0f,  7.0f },  0.0f,        0.0f  },
		{ {  -8.0f, 1.5f,  4.0f }, -0.6f,       -0.15f },
		{ { -12.0f, 1.0f, -1.0f }, -1.2f,        0.0f  },
		{ {   0.0f, 4.0f, -9.0f }, -PI,        -0.4f  },
		{ {  12.0f, 1.0f, -1.0f }, -4.9f,        0.0f  },
		{ {   8.0f, 1.5f,  4.0f }, -5.68f,      -0.15f },
		{ {   0.0f, 0.0f,  7.0f }, -2.0f * PI,  0.0f  },
	};
	constexpr int kLegs = int(std::size(kPath)) - 1;
	constexpr float kLegSeconds = 5.0f;  // 6 legs = one 30 s loop

	void FollowPath(Camera& camera, float time) {
		const float t = std::fmod(time, kLegs * kLegSeconds) / kLegSeconds;
		const int leg = std::min(int(t), kLegs - 1);
		float s = t - float(leg);
		s = s * s * (3.0f - 2.0f * s);  // smoothstep: ease in and out at each waypoint

		const Waypoint& a = kPath[leg];
		const Waypoint& b = kPath[leg + 1];
		camera.position = a.position + (b.position - a.position) * s;
		camera.yaw = a.yaw + (b.yaw - a.yaw) * s;
		camera.pitch = a.pitch + (b.pitch - a.pitch) * s;
	}

	// Components

	struct Position { Vector3 value; };
	struct MeshRef { BlueJay::Render::MeshId mesh; };

	struct Spin {
		float yawRate = 0.0f;    // radians per second
		float pitchRate = 0.0f;
		float yaw = 0.0f;        // at the latest fixed tick, kept in [0, 2pi)
		float pitch = 0.0f;
		float prevYaw = 0.0f;    // at the tick before, for interpolation
		float prevPitch = 0.0f;
	};

	constexpr float TWO_PI = 2.0f * PI;

	// Floats are more precise near 0
	// Advance the Angle and clamp it within [0, 2pi).
	void Advance(float& angle, float& prev, float delta) {
		prev = angle;
		angle += delta;
		if (angle >= TWO_PI) { angle -= TWO_PI; prev -= TWO_PI; }
		else if (angle < 0.0f) { angle += TWO_PI; prev += TWO_PI; }
	}


}

SpinningShapes::SpinningShapes(int width, int height)
	: projection(Perspective(60.0f * PI / 180.0f, float(width) / float(height), 0.1f, 100.0f)) {}

void SpinningShapes::Load(BlueJay::Render::MeshLibrary& meshes) {
	const BlueJay::Render::MeshId cube = meshes.Add(MakeCube());
	const BlueJay::Render::MeshId pyramid = meshes.Add(MakePyramid());

	auto spawn = [&](BlueJay::Render::MeshId mesh, Vector3 position, float yawRate, float pitchRate) {
		
		const entt::entity entity = world.create();
		world.emplace<Position>(entity, position);
		world.emplace<MeshRef>(entity, mesh);
		world.emplace<Spin>(entity, yawRate, pitchRate);
		};

	for (int i = 0; i < 10; i++) {
		spawn(cube, { i * 2.0f - 10, 0, -5 }, -1.3f, 0.1f);
		spawn(pyramid, { i * 2.0f - 10, 0, 5 }, 2.3f, -0.3f);
	}


}

void SpinningShapes::FixedUpdate(float deltaTime) {
	const float step = paused ? 0.0f : deltaTime;

	for (auto [entity, spin] : world.view<Spin>().each()) {
		Advance(spin.yaw, spin.prevYaw, spin.yawRate * step);
		Advance(spin.pitch, spin.prevPitch, spin.pitchRate * step);
	}

}

bool SpinningShapes::Update(float deltaTime) {
	namespace Inp = InputSystem;
	Inp::InputSystem& input = Inp::InputSystem::getInstance();

	// Two presses before the next tick cancel out, as two toggles would.
	if (input.IsActionPressed(Inp::ACTION_MOVE_INTERACT)) { pauseTogglePending = !pauseTogglePending; }
	if (flyThrough) {
		flyTime = std::fmod(flyTime + deltaTime, kLegs * kLegSeconds);
		FollowPath(camera, flyTime);
	}
	else {
		controller.Update(camera, input, deltaTime);
	}

	return !input.IsActionPressed(Inp::ACTION_UI_PAUSE);
}

void SpinningShapes::ApplyCommand(uint32_t /*tick*/) {
	if (pauseTogglePending) { paused = !paused; }
	pauseTogglePending = false;
}

void SpinningShapes::Extract(BlueJay::Render::FramePacket& packet, BlueJay::Memory::Arena& frameArena,
	float fixedAlpha) {

	packet.view.view = camera.View();
	packet.view.projection = projection;
	packet.view.lightDirection = camera.ToViewSpace(lightWorld);
	packet.view.clearColor = 0xFF14181F;

	// List Of Drawable Meshes
	auto drawable = world.view<const Position, const MeshRef, const Spin>();
	packet.draws = BlueJay::Memory::AllocateArray<BlueJay::Render::DrawItem>(frameArena, drawable.size_hint());

	// Blend the last two fixed ticks so the spin stays smooth at any frame rate.
	size_t count = 0;
	for (auto [entity, position, meshRef, spin] : drawable.each()) {

		const float yaw = spin.prevYaw + (spin.yaw - spin.prevYaw) * fixedAlpha;
		const float pitch = spin.prevPitch + (spin.pitch - spin.prevPitch) * fixedAlpha;

		packet.draws[count++] = { meshRef.mesh, Translation(position.value) * RotationY(yaw) * RotationX(pitch) };
	}

	// size_hint can overcount for multi-component views.
	packet.draws = packet.draws.first(count);

}

uint64_t SpinningShapes::SimulationHash() const {

	// FNV-1a Style : Flod in the bits of every simulated value, in stored order.
	uint64_t hash = 0xcbf29ce484222325ull;
	auto mix = [&](float value) {
		hash ^= std::bit_cast<uint32_t>(value);
		hash *= 0x100000001b3ull;
	};

	for (auto [entity, spin] : world.view<const Spin>().each()) {
		mix(spin.yaw);
		mix(spin.pitch);
		mix(spin.prevYaw);
		mix(spin.prevPitch);
	}
	return hash;
}


void SpinningShapes::EnableFlyThrough() {
	flyThrough = true;
	flyTime = 0.0f;
}
