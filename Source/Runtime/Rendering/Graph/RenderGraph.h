// Source/Runtime/Rendering/Graph/RenderGraph.h
#pragma once
#ifndef RENDER_GRAPH_H
#define RENDER_GRAPH_H

// A minimal frame graph (Frostbite-style setup / compile / execute), rebuilt every frame.
//   Setup:   each pass declares the textures it creates, reads and writes.
//   Compile: culls passes whose results never reach an output, finds each texture's
//            first and last use, gets transient textures from the pool, and records the
//            state transition (barrier) each pass needs.
//   Execute: runs the live passes in the order they were added.
// Not yet (Roadmap S3, with Vulkan): memory aliasing, async compute, pass reordering.

#include <Core/ArenaAllocator.h>
#include <Rendering/Graph/TexturePool.h>
#include <Rendering/RHI/CommandList.h>
#include <Rendering/RHI/RHITypes.h>

#include <array>
#include <cstdint>
#include <new>
#include <string>
#include <type_traits>
#include <utility>

namespace BlueJay::Render {

	// A Texture inside one frame's graph thats only valid for the frame.
	struct GraphTexture {
		uint32_t id = UINT32_MAX;
		bool IsValid() const { return id != UINT32_MAX; }
	};

	class RenderGraph;

	// Handed to a pass's setup function.
	/// Declares a transient texture
	class PassBuilder {
	public:
		// A texture that lives only this frame; the graph gets it from the texture pool.
		GraphTexture Create(const char* name, const RHI::TextureDesc& desc);
		void Read(GraphTexture texture, RHI::Access access);
		void Write(GraphTexture texture, RHI::Access access);
		void HasSideEffects();  // never culled (readbacks, debug output)

	private:
		friend class RenderGraph;
		PassBuilder(RenderGraph& graph, uint32_t pass) : graph(graph), pass(pass) {}
		RenderGraph& graph;
		uint32_t pass;
	};

	/// <summary>
	///  Given to a pass's execute function.
	/// </summary>
	class PassContext {
	public:
		RHI::CommandList& commands;
		RHI::TextureHandle Texture(GraphTexture texture) const;
		const RHI::TextureDesc& Desc(GraphTexture texture) const;

	private:
		friend class RenderGraph;
		PassContext(RHI::CommandList& commands, const RenderGraph& graph) : commands(commands), graph(graph) {}
		const RenderGraph& graph;
	};

	/// <summary>
	/// The Render Graph Itself for Rendering Textures and Passes
	/// </summary>
	class RenderGraph {
	public:
		/// <summary>
		///  Raaise Limits on Step 6
		/// </summary>
		static constexpr uint32_t MaxPasses = 64;
		static constexpr uint32_t MaxTextures = 64;
		static constexpr uint32_t MaxUsesPerPass = 16;

		// All per-frame pass data and lambdas live in frameArena, so building a graph doesn't touch the heap.
		RenderGraph(Memory::Arena& frameArena, TexturePool& pool, uint64_t frameIndex)
			: arena(frameArena), pool(pool), frameIndex(frameIndex) {}

		// Brings an existing texture (the swapchain image, a loaded texture) into the graph.
		GraphTexture Import(const char* name, RHI::TextureHandle texture, const RHI::TextureDesc& desc, RHI::Access current);

		// The graph keeps every pass that contributes to an output and culls the rest.
		// finalAccess is the state the texture must end in (Present for the swapchain).
		void MarkOutput(GraphTexture texture, RHI::Access finalAccess);

		// setup(PassBuilder&, Data&) runs now; execute(const Data&, PassContext&) runs in Execute.
		// Lambdas are copied into the frame arena, so they must be trivially destructible:
		// capture pointers, handles and numbers, not std::vector or std::string.
		template <class Data, class SetupFn, class ExecuteFn>
		const Data& AddPass(const char* name, SetupFn&& setup, ExecuteFn&& execute);

		void Compile();
		void Execute(RHI::CommandList& commands);

		// Hs.
		std::string Dump() const;uman-readable graph: passes (live or culled), their uses, barriers and texture lifetime

		// Read-only views for tests and debug UI.
		uint32_t PassCount() const { return passCount; }
		bool IsCulled(uint32_t pass) const { return passes[pass].culled; }
		uint32_t BarrierCount(uint32_t pass) const { return passes[pass].barrierCount; }
		uint32_t FirstUse(GraphTexture texture) const { return textures[texture.id].firstPass; }
		uint32_t LastUse(GraphTexture texture) const { return textures[texture.id].lastPass; }

	private:
		friend class PassBuilder;
		friend class PassContext;

		using PassFunction = void (*)(const void* data, const void* lambda, PassContext& context);

		struct Use {
			uint32_t texture = 0;
			RHI::Access access = RHI::Access::None;
			bool write = false;
		};

		struct Pass {
			const char* name = "";
			std::array<Use, MaxUsesPerPass> uses{};
			uint32_t useCount = 0;
			bool sideEffects = false;
			bool culled = false;
			uint32_t firstBarrier = 0;
			uint32_t barrierCount = 0;
			const void* data = nullptr;
			const void* lambda = nullptr;
			PassFunction execute = nullptr;
		};

		struct Texture {
			const char* name = "";
			RHI::TextureDesc desc;
			RHI::TextureHandle handle;
			bool imported = false;
			bool output = false;
			RHI::Access access = RHI::Access::None;      // state before the first pass
			RHI::Access finalAccess = RHI::Access::None; // outputs only
			uint32_t firstPass = UINT32_MAX;
			uint32_t lastPass = 0;
		};

		uint32_t BeginPass(const char* name);
		void AddUse(uint32_t pass, GraphTexture texture, RHI::Access access, bool write);
		GraphTexture AddTexture(const char* name, const RHI::TextureDesc& desc);

		Memory::Arena& arena;
		TexturePool& pool;
		uint64_t frameIndex;

		std::array<Pass, MaxPasses> passes{};
		uint32_t passCount = 0;
		std::array<Texture, MaxTextures> textures{};
		uint32_t textureCount = 0;
		std::array<RHI::TextureBarrier, MaxPasses* MaxUsesPerPass + MaxTextures> barriers{};
		uint32_t barrierCount = 0;
		uint32_t finalBarrierFirst = 0;
		bool compiled = false;
	};

	template <class Data, class SetupFn, class ExecuteFn>
	const Data& RenderGraph::AddPass(const char* name, SetupFn&& setup, ExectureFn&& execute) {
		using Lambda = stD::remove_cvref_t<ExecuteFn>;

		// Items In the Frame arena doesn't use Deconstructors
		static_assert(std::is_trivially_destructible_v<Data>, "Pass data lives in the frame arena, which never runs destructors");
		static_assert(std::is_trivially_destructible_v<Lambda>, "Capture pointers and handles only: the lambda lives in the frame arena");

		const uint32_t pass = BeginPass(name);
		Data* data = new (arena.allocate(sizeof(Data), alignof(Data))) Data{};
		PassBuilder builder(*this, pass);
		setup(builder, *data);

		passes[pass].data = data;
		passes[pass].lambda = new (arena.allocate(sizeof(Lambda), alignof(Lambda))) Lambda(std::forward<ExecuteFn>(execute));
		passes[pass].execute = [](const void* d, const void* l, PassContext& context) {
			(*static_cast<const Lambda*>(l))(*static_cast<const Data*>(d), context);
			};
		return *data;
	}

}

#endif