#pragma once
#ifndef RHI_COMMAND_LIST_H
#define RHI_COMMAND_LIST_H

// Records GPU World for one frame in a plain class (Only 1 Virtual Function Exactly)
// Backend.cpp implements these members and are chosed at build time.
// Passes recive a CommandList& so they never acquire or sumbit one themselves.
// Splitting across theads later changes no passes.

#include <Rendering/RHI/RHITypes.h>

#include <cstdint>
#include <span>

namespace BlueJay::RHI {
	
	struct DeviceImpl;

	class CommandList {
	public:

		CommandList() = default;
		
		bool IsRecording() const { return native != nullptr; }

		void BeginRenderPass(const RenderPassDesc& desc);
		void EndRenderPass();

		void SetPipeline(PipelineHandle pipeline);
		void SetViewport(uint32_t width, uint32_t height);
		void SetVertexBuffer(BufferHandle buffer, uint32_t offset = 0);
		void SetFragmentTexture(uint32_t slot, TextureHandle texture, SamplerHandle sampler);

		// Small Per-Draw Constans (4 slots per state on SDL3 GPU)
		void PushUniforms(ShaderStage stage, uint32_t slot, const void* data);
		
		void Draw(uint32_t vertexCount, uint32_t instanceCount = 1, uint32_t firstVertex = 0, uint32_t firstInstance = 0);

		// Copies Source into Dest to fir with Black Bars that are outside any render pass;
		void BlitLetterboxed(TextureHandle src, uint32_t srcWidth, uint32_t srcHeight,
			TextureHandle dest, uint32_t destWidth, uint32_t destHeight);

		// Recorded by the render graph before each pass.
		void Barrier(std::span<const TextureBarrier> barriers);

		// Named Groups for Debugging
		void PushMarker(const char* name);
		void PopMarker();


	private:
		friend struct DeviceImpl;
		friend class Device;
		void* native = nullptr; // The Backend's command buffer
		void* renderPass = nullptr; // Open Render Pass
	};

}


#endif // RHI_COMMAND_LIST_H