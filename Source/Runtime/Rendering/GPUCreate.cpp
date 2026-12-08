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

	SDL_GPUShader* CreateShader(SDL_GPUDevice* device, SDL_GPUShaderCreateInfo info, const char* name) {

		const NamedProps props(info.props, SDL_PROP_GPU_SHADER_CREATE_NAME_STRING, name);
		SDL_GPUShaderCreateInfo named = info;
		named.props = props.id;

		return SDL_CreateGPUShader(device, &named);
	}


	SDL_GPUGraphicsPipeline* CreateGraphicsPipeline(SDL_GPUDevice* device, SDL_GPUGraphicsPipelineCreateInfo info,const char* name) {
		BlueJay::Stats::shaderCompiles.fetch_add(1, std::memory_order_relaxed);

		const NamedProps props(info.props, SDL_PROP_GPU_GRAPHICSPIPELINE_CREATE_NAME_STRING, name);
		SDL_GPUGraphicsPipelineCreateInfo named = info;
		named.props = props.id;
		
		return SDL_CreateGPUGraphicsPipeline(device, &named);
	}

	SDL_GPUComputePipeline* CreateComputePipeline(SDL_GPUDevice* device, SDL_GPUComputePipelineCreateInfo info, const char* name) {

		const NamedProps props(info.props, SDL_PROP_GPU_COMPUTEPIPELINE_CREATE_NAME_STRING, name);
		SDL_GPUComputePipelineCreateInfo named = info;
		named.props = props.id;

		return SDL_CreateGPUComputePipeline(device, &named);
	}


	SDL_GPUBuffer* CreateBuffer(SDL_GPUDevice* device, SDL_GPUBufferCreateInfo info,const char* name) {

		BlueJay::Stats::bufferReallocs.fetch_add(1, std::memory_order_relaxed);

		const NamedProps props(info.props, SDL_PROP_GPU_BUFFER_CREATE_NAME_STRING, name);
		SDL_GPUBufferCreateInfo named = info;
		named.props = props.id;
		return SDL_CreateGPUBuffer(device, &named);
	}

	SDL_GPUTexture* CreateTexture(SDL_GPUDevice* device, SDL_GPUTextureCreateInfo info,const char* name) {

		const NamedProps props(info.props, SDL_PROP_GPU_TEXTURE_CREATE_NAME_STRING, name);
		SDL_GPUTextureCreateInfo named = info;
		named.props = props.id;
		return SDL_CreateGPUTexture(device, &named);
	}

	SDL_GPUTransferBuffer* CreateTransferBuffer(SDL_GPUDevice* device, SDL_GPUTransferBufferCreateInfo info, const char* name) {

		const NamedProps props(info.props, SDL_PROP_GPU_TRANSFERBUFFER_CREATE_NAME_STRING, name);
		SDL_GPUTransferBufferCreateInfo named = info;
		named.props = props.id;

		return SDL_CreateGPUTransferBuffer(device, &named);

	}

}

GPUDebugGroup::GPUDebugGroup(SDL_GPUCommandBuffer* commandBuffer, const char* name)
	: commandBuffer(commandBuffer) {
	SDL_PushGPUDebugGroup(commandBuffer, name);
}

GPUDebugGroup::~GPUDebugGroup() {
	SDL_PopGPUDebugGroup(commandBuffer);
}
