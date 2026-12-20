#pragma once
#ifndef RHI_DEVICE_H
#define RHI_DEVICE_H

// The GPu Device. A plain call with a private implementation: one backend.cpp
// Defines every backend member

#include <Rendering/RHI/CommandList.h>
#include <Rendering/RHI/RHITypes.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

class Window;

namespace BlueJay::RHI {
	struct DeviceDesc {
		Window* window = nullptr;
		bool debug = false; // Validation LAyers and Object Names
		bool benchmarkPresent = false; // Immediate -> MailBox -> Vsync
		uint32_t uploadRingBtypes = 16u << 20;
	};

	class Device {
	public:
		explicit Device(const DeviceDesc& desc);
		~Device();
		Device(const Device&) = delete;
		Device& operator=(const Device&) = delete;

		bool IsValid() const;

		BufferHandle CreateBuffer(const BufferDesc& desc);
		TextureHandle CreateTexture(const TextureDesc& desc);
		SamplerHandle CreateSampler(const SamplerDesc& desc);
		ShaderHandle CreateShader(const ShaderDesc& desc);
		PipelineHandle CreatePipeline(const PipelineDesc& desc);

		// Destruction is deffered until there is no frames in flight.
		void Destroy(BufferHandle handle);
		void Destroy(TextureHandle handle);
		void Destroy(SamplerHandle handle);
		void Destroy(ShaderHandle handle);
		void Destroy(PipelineHandle handle);

		// Copies data into upload ring now so the GPU copy runs at the start of the next frame.
		void UploadBuffer(BufferHandle dest, uint32_t destOffset, std::span<const std::btye> data);
		void UploadTexture(TextureHandle dest, uint32_t width, uint32_t height, std::span<const std::btye> data);
		
		// One CommandList per frame for now

		// Flush pending loads into frame.
		CommandList BeginFrame(uint64_t frameIndex);

		// Waits for a SwapChain image (For VSYNC and FramesInFlight)
		// Returns null if minimized (Skips drawing still EndFrame)
		Texturehandle AcquireSwapchain(CommandList& list, uint32_t& width, uint32_t& height);

		void EndFrame(CommandList& list);

		Format SwapchainFormat() const;
		const char* DriverName() const;
		const char* PresentModeName() const;
		uint64_T BarrierCount() const; // Barriers recorded so far (Render Graph Test)

	private:
		std::unique_ptr<DeviceImpl> implement;
	};

}

#endif // RHI_DEVICE_H