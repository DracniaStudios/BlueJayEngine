#pragma once
#ifndef MESH_LIBRARY_H
#define MESH_LIBRARY_H

// Meshed are added ocne at load and referred to by MeshId from then on,
// Frame Packets carry the 4-byte index intead of a poitner into game memory;

#include <Core/Core.h>
#include <Rendering/Frame/FramePacket.h>

#include <cassert>
#include <utility>
#include <vector>

namespace BlueJay::Render {

	class MeshLibrary {

	public:
		MeshId Add(Mesh mesh) {
			meshes.push_back(std::move(mesh));
			return MeshId(meshes.size() - 1);
		}

		const Mesh& Get(MeshId id) const {
			assert(id < meshes.size());
			return meshes[id];
		}

		size_t Count() const { return meshes.size(); }



	private:
		std::vector<Mesh> meshes;
	};
}


#endif // MESH_LIBRARY_H