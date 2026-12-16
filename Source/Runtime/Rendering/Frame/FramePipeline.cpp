#include "FramePipeline.h"

#include <Core/Jobs/Jobs.h>
#include <Rendering/Renderer.h>

#include <tracy/Tracy.hpp>
#include <algorithm>

namespace BlueJay::Render {

	std::span<PreparedDraw> PrepareFrame(const FramePacket& packet, Memory::Arena& frameArena) {

		ZoneScoped;
		std::span<PreparedDraw> order = Memory::AllocateArray<PreparedDraw>(frameArena, packet.draws.size());

		// Each chunk writes only its own slots, so chunks can run on any worker.
		Jobs::ParallelFor(uint32_t(order.size()), 64, [&](uint32_t begin, uint32_t end) {
			for (uint32_t i = begin; i < end; ++i) {
				// Sort key is the origin's view-space depth, which is -z because the camera looks down -Z.
				const Matrix4x4& model = packet.draws[i].model;
				const Vector3 origin{ model.matrix[0][3], model.matrix[1][3], model.matrix[2][3] };
				order[i] = { i, -TransformPoint(packet.view.view, origin).z };
			}
		});

		// Front to back for early depth rejection, with ties in packet order so every run sorts the same.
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
		}

	}


} // Namespace BlueJay::Render