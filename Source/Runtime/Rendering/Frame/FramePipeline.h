#pragma once
#ifndef FRAME_PIPELINE_H
#define FRAME_PIPELINE_H

// Prepare and Records the two renderer stages after Game::Extract.
// Extract -> PrepareFrame -> RecordFrame
// Neither see ECS or the Game

#include <Core/ArenaAllocator.h>
#include <Rendering/Frame/FramePacket.h>
#include <Rendering/MeshLibrary.h>

#include <cstdint>
#include <span>

class Renderer;
namespace BlueJay::Render {

	struct PreparedDraw {
		uint32_t drawIndex = 0;   // into FramePacket::draws
		float viewDepth = 0.0f;   // distance in front of the camera (the sort key)
	};

	// Returns the packet's draws sorted front to back, allocated from frameArena.
	std::span<PreparedDraw> PrepareFrame(const FramePacket& packet, Memory::Arena& frameArena);

	// Draw the prepared list into Renderer in order.
	void RecordFrame(const FramePacket& packet, std::span<const PreparedDraw> order, const MeshLibrary& meshes, Renderer& renderer);


} // Namespace Bluejay::Render

#endif // FRAME_PIPELINE_H