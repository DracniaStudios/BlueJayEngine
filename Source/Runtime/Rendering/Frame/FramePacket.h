#pragma once
#ifndef FRAME_PACKET_H
#define FRAME_PACKET_H

// The frame packet, filled by Game::Extract each frame, is the only thing the renderer reads about the game world.

#include <Core/Core.h>
#include <Rendering/MeshLibrary.h>

#include <cstdint>
#include <span>

namespace BlueJay::Render {

	// Frames that can be in flight at once (the GPU works on frame N while the CPU builds N+1).
	inline constexpr uint32_t FramesInFlight = 2;

	struct ViewData {
		Matrix4x4 view; // World -> View Space
		Matrix4x4 projection; // View -> Clip Space
		Vector3 lightDirection; // Toward the Light, ViewSpace, Normalized
		uint32_t clearColor = 0xFF000000; // ARGB8888
	};

	struct DrawItem {
		MeshId mesh = 0;
		Matrix4x4 model; // Object -> World, already interpolated for this frame
	};

	struct FramePacket {
		uint64_t frameIndex = 0;
		ViewData view;
		std::span<DrawItem> draws; // Lives in the frame's arena
	};

} // namespace BlueJay::Render


#endif //FRAME_PACKET_H