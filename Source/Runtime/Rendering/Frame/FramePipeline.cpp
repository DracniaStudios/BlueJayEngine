#include "FramePipeline.h"

#include <Core/Jobs/Jobs.h>
#include <Rendering/Renderer.h>

#include <tracy/Tracy.hpp>
#include <algorithm>

namespace BlueJay::Render {

	std::span<PreparedDraw> PrepareFrame(const FramePacket& packet, Memory::Arena& frameArena) {

		ZoneScoped;
		std::span<PreparedDraw> order = Memory::AllocateArray<PreparedDraw>(frameArena, packet.draws.size());

		// Each chunk write only its own slots, so chucks can run on any worker.
		Jobs::ParallelFor( uint32_t(order.size()), 64, 
			[&](uint32_t begin, uint32_t end) {
				for (uint32_t i = begin; i < end; ++i) {
					const Matrix4x4 modelView = packet.view.view * packet.draws[i].model;

					// The camera looks down -Z, so the origin's depth id front of it, is -z.
					order[i] = { i, -modelView.matrix[2][3] };

				}
			});

		// Front to Back letsn the depth test reject hidden pixels early.
		// Keep packet order, so the result is the same on every run & worker count.
		std::ranges::sort(order, [](const PreparedDraw& a, const PreparedDraw& b) {
			return a.viewDepth != b.viewDepth ? a.viewDepth < b.viewDepth : a.drawIndex < b.drawIndex;
			});

		return order;

	}

	void RecordFrame(const FramePacket& packet, std::span<const PreparedDraw> order, const MeshLibrary& meshes, Renderer& renderer) {

		ZoneScoped;
		renderer.Clear(packet.view.clearColor);
		for (const PreparedDraw& prepared : order) {
			const DrawItem& draw = packet.draws[prepared.drawIndex];
			renderer.DrawMesh(
				meshes.Get(draw.mesh), 
				draw.model, 
				packet.view.view, 
				packet.view.projection, 
				packet.view.lightDirection);
		};

	}


} // Namespace BlueJay::Render