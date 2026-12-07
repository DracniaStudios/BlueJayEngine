#include "GPUCreate.h"

#include <Core/FrameStats.h>

#include <SDL3/SDL.h>

namespace {

	// A temporary property set: the caller's own properties (if any) plus the debug name.
	// The caller's set is copied, not modified.
	struct NamedProps {
		NamedProps(SDL_PropertiesID callerProps, const char* key, const char* name)
			: id(SDL_CreateProperties()) {
			if (callerProps) { SDL_CopyProperties(callerProps, id); }
			if (name) { SDL_SetStringProperty(id, key, name); }
		}
		~NamedProps() { SDL_DestroyProperties(id); }
		NamedProps(const NamedProps&) = delete;
		NamedProps& operator=(const NamedProps&) = delete;

		SDL_PropertiesID id;
	};

} // namespace

namespace BlueJay::GPU {

	SDL_GPUGraphicsPipeline* CreateGraphicsPipeline(
		SDL_GPUDevice* device,
		const SDL_GPUGraphicsPipelineCreateInfo& info,
		const char* name) {

		BlueJay::Stats::shaderCompiles.fetch_add(1, std::memory_order_relaxed);

		const NamedProps props(info.props, SDL_PROP_GPU_GRAPHICSPIPELINE_CREATE_NAME_STRING, name);
		SDL_GPUGraphicsPipelineCreateInfo named = info;
		named.props = props.id;
		return SDL_CreateGPUGraphicsPipeline(device, &named);
	}

	SDL_GPUBuffer* CreateBuffer(
		SDL_GPUDevice* device,
		const SDL_GPUBufferCreateInfo& info,
		const char* name) {

		BlueJay::Stats::bufferReallocs.fetch_add(1, std::memory_order_relaxed);

		const NamedProps props(info.props, SDL_PROP_GPU_BUFFER_CREATE_NAME_STRING, name);
		SDL_GPUBufferCreateInfo named = info;
		named.props = props.id;
		return SDL_CreateGPUBuffer(device, &named);
	}

	SDL_GPUTexture* CreateTexture(
		SDL_GPUDevice* device,
		const SDL_GPUTextureCreateInfo& info,
		const char* name) {

		const NamedProps props(info.props, SDL_PROP_GPU_TEXTURE_CREATE_NAME_STRING, name);
		SDL_GPUTextureCreateInfo named = info;
		named.props = props.id;
		return SDL_CreateGPUTexture(device, &named);
	}
}

GPUDebugGroup::GPUDebugGroup(SDL_GPUCommandBuffer* commandBuffer, const char* name)
	: commandBuffer(commandBuffer) {
	SDL_PushGPUDebugGroup(commandBuffer, name);
}

GPUDebugGroup::~GPUDebugGroup() {
	SDL_PopGPUDebugGroup(commandBuffer);
}
