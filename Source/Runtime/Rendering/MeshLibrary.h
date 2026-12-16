#pragma once
#ifndef MESH_LIBRARY_H
#define MESH_LIBRARY_H

// Meshes are added once at load and referred to by a 4-byte MeshId from then on.

#include <Core/Core.h>

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace BlueJay::Render {

	// Index into MeshLibrary, plain data so it can sit in a frame packet.
	using MeshId = uint32_t;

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