#pragma once
#ifndef FRAME_PACKET_H
#define FRAME_PACKET_H

// Frame Packets is the only thing the Renderer reads about the Game World.
// Game::Extract will fill it once per frame.

#include <Core/Core.h>

#include <cstdint>
#include <span>

namespace BlueJay::Render {


	// Anti-DLSS
	// CPU Frame that can be in flight at once: (GPU works on Frame N while the CPU build Frame N+1).
	inline constexpr uint32_t FramesInFlight = 2;


	// Index into MeshLibrary. Plain Data that sits on the packet.
	using MeshId = uint32_t;

	struct ViewData {
		Matrix4x4 view; // World -> View Space
		Matrix4x4 projection; // View -> Clip Space
		Vector3 lightDirection; // Toward the Light, ViewSpace, Normalized
		uint32_t clearColor = 0xFF000000; // ARGB8888
	};

	struct DrawItem {
		MeshId mesh = 0;
		Matrix4x4 model; // object -> World, alreadty interpolated for this frame;
	};

	struct FramePacket {
		uint64_t frameIndex = 0;
		ViewData view;
		std::span<DrawItem> draws; // Lines in Frame's Arena
	};

} // namespace BlueJay::Render


#endif //FRAME_PACKET_H