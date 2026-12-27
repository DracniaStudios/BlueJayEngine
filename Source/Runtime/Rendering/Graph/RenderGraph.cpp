#include "RenderGraph.h"

#include <tracy/Tracy.hpp>

#include <cassert>
#include <cstdio>

namespace BlueJay::Render {

	namespace {
		const char* AccessName(RHI::Access access) {
			switch (access) {
				case RHI::Access::None:       return "None";
				case RHI::Access::ColorWrite: return "ColorWrite";
				case RHI::Access::DepthWrite: return "DepthWrite";
				case RHI::Access::DepthRead:  return "DepthRead";
				case RHI::Access::ShaderRead: return "ShaderRead";
				case RHI::Access::CopySource: return "CopySource";
				case RHI::Access::CopyDest:   return "CopyDest";
				case RHI::Access::Present:    return "Present";
			}
			return "?";
		}
	} // Namespace

	/// Pass Builder

	GraphTexture PassBuilder::Create(const char* name, const RHU::TextureDesc& desc) {
		return graph.AddTexture(name, desc);
	}

	void PassBuilder::Read(GraphTexture texture, RHI::Acess access) {
		graph.AddUse(pass, texture, access, false);
	}

	void PassBuilder::Write(GraphTexture texture, RHI::Access access) { 
		graph.AddUse(pass, texture, access, true);
	}
	void PassBuilder::HasSideEffects() { 
		graph.passes[pass].sideEffects = true;
	}

	/// Pass Context

	RHI::TextureHandle PassContext::Texture(GraphTexture texture) const {
		return graph.textures[texture.id].handle;
	}

	const RHI::TextureDesc& PassContext::Desc(GraphTexture texture) const {
		return graph.textures[texture.id].desc;
	}

	/// Render Graph

	uint32_t RenderGraph::BeginPass(const char* name) {
		assert(passCount < MaxPasses && "Raise RenderGraph::MaxPasses");
		passes[passCount] = Pass{};
		passes[passCount].name = name;
		return passCount++;
	}

	GraphTexture RenderGraph::AddTexture(const char* name, const RHI::TextureDesc& desc) {
		assert(textureCount < MaxTextures && "Raise RenderGraph::MaxTextures");
		textures[textureCount] = Texture{};
		textures[textureCount].name = name;
		textures[textureCount].desc = desc;
		return { textureCount++ };
	}

	void RenderGraph::AddUse(uint32_t pass, GraphTexture texture, RHI::Access access, bool write) {
		assert(texture.IsValid() && texture.id < textureCount);
		Pass& p = passes[pass];
		assert(p.useCount < MaxUsesPerPass && "Raise RenderGraph::MaxUsesPerPass");
		p.uses[p.useCount++] = { texture.id, access, write };
	}

	GraphTexture RenderGraph::Import(const char* name, RHI::TextureHandle handle, const RHI::TextureDesc& desc, RHI::Access current) {
		const GraphTexture texture = AddTexture(name, desc);
		textures[texture.id].handle = handle;
		textures[texture.id].imported = true;
		textures[texture.id].access = current;
		return texture;
	}

	void RenderGraph::MarkOutput(GraphTexture texture, RHI::Access finalAccess) {
		textures[texture.id].output = true;
		textures[texture.id].finalAccess = finalAccess;
	}

	void RenderGraph::Compile() {
		ZoneScoped;

		// 1. Cull, walking backwards. A texture is "needed" if it's an output or a live pass reads it.
		//    A pass is live if it has side effects or writes a needed texture; its reads become needed.
		std::array<bool, MaxTextures> needed{};
		for (uint32_t t = 0; t < textureCount; ++t) { needed[t] = textures[t].output; }

		for (uint32_t i = passCount; i-- > 0;) {
			Pass& pass = passes[i];
			bool live = pass.sideEffects;
			for (uint32_t u = 0; u < pass.useCount; ++u) {
				if (pass.uses[u].write && needed[pass.uses[u].texture]) { live = true; }
			}
			pass.culled = !live;
			if (!live) { continue; }
			for (uint32_t u = 0; u < pass.useCount; ++u) {
				if (!pass.uses[u].write) { needed[pass.uses[u].texture] = true; }
			}
		}

		// 2. Lifetimes over live passes only.
		for (uint32_t i = 0; i < passCount; ++i) {
			if (passes[i].culled) { continue; }
			for (uint32_t u = 0; u < passes[i].useCount; ++u) {
				Texture& texture = textures[passes[i].uses[u].texture];
				if (texture.firstPass == UINT32_MAX) { texture.firstPass = i; }
				texture.lastPass = i;
			}
		}

		// 3. Transient textures from the pool (only those a live pass touches).
		for (uint32_t t = 0; t < textureCount; ++t) {
			Texture& texture = textures[t];
			if (!texture.imported && texture.firstPass != UINT32_MAX) {
				texture.handle = pool.Acquire(texture.desc, frameIndex);
			}
		}

		// 4. Barriers: a transition wherever a texture's state changes, plus each output's final state.
		std::array<RHI::Access, MaxTextures> state{};
		for (uint32_t t = 0; t < textureCount; ++t) { state[t] = textures[t].access; }

		barrierCount = 0;
		for (uint32_t i = 0; i < passCount; ++i) {
			Pass& pass = passes[i];
			pass.firstBarrier = barrierCount;
			if (pass.culled) { continue; }
			for (uint32_t u = 0; u < pass.useCount; ++u) {
				const Use& use = pass.uses[u];
				if (state[use.texture] != use.access) {
					barriers[barrierCount++] = { textures[use.texture].handle, state[use.texture], use.access };
					state[use.texture] = use.access;
				}
			}
			pass.barrierCount = barrierCount - pass.firstBarrier;
		}

		finalBarrierFirst = barrierCount;
		for (uint32_t t = 0; t < textureCount; ++t) {
			if (textures[t].output && state[t] != textures[t].finalAccess) {
				barriers[barrierCount++] = { textures[t].handle, state[t], textures[t].finalAccess };
			}
		}

		compiled = true;
	}

	void RenderGraph::Execute(RHI::CommandList& commands) {
		ZoneScoped;
		assert(compiled && "Call Compile() before Execute()");

		PassContext context(commands, *this);
		for (uint32_t i = 0; i < passCount; ++i) {
			const Pass& pass = passes[i];
			if (pass.culled) { continue; }

			ZoneTransientN(passZone, pass.name, true);
			commands.PushMarker(pass.name);
			commands.Barrier({ barriers.data() + pass.firstBarrier, pass.barrierCount });
			pass.execute(pass.data, pass.lambda, context);
			commands.PopMarker();
		}
		commands.Barrier({ barriers.data() + finalBarrierFirst, barrierCount - finalBarrierFirst });
	}

	std::string RenderGraph::Dump() const {
		std::string out;
		char line[256];

		for (uint32_t i = 0; i < passCount; ++i) {
			const Pass& pass = passes[i];
			std::snprintf(line, sizeof line, "pass %u \"%s\"%s\n", i, pass.name, pass.culled ? " (culled)" : "");
			out += line;
			for (uint32_t u = 0; u < pass.useCount; ++u) {
				const Use& use = pass.uses[u];
				std::snprintf(line, sizeof line, "  %s %s as %s\n", use.write ? "writes" : "reads ",
					textures[use.texture].name, AccessName(use.access));
				out += line;
			}
			for (uint32_t b = 0; b < pass.barrierCount; ++b) {
				const RHI::TextureBarrier& barrier = barriers[pass.firstBarrier + b];
				std::snprintf(line, sizeof line, "  barrier %s -> %s\n", AccessName(barrier.before), AccessName(barrier.after));
				out += line;
			}
		}

		for (uint32_t t = 0; t < textureCount; ++t) {
			const Texture& texture = textures[t];
			if (texture.firstPass == UINT32_MAX) {
				std::snprintf(line, sizeof line, "texture \"%s\" unused\n", texture.name);
			}
			else {
				std::snprintf(line, sizeof line, "texture \"%s\" %ux%u %s, passes %u..%u%s\n", texture.name,
					texture.desc.width, texture.desc.height, texture.imported ? "imported" : "transient",
					texture.firstPass, texture.lastPass, texture.output ? ", output" : "");
			}
			out += line;
		}
		return out;
	}

}