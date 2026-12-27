// SDL3 GPU backend for BlueJay::RHI. With BLUEJAY_RENDER_BACKEND=SDLGPU 
// Fun Fact: This is the only file (with GPUCreate.cpp) that includes <SDL3/SDL_gpu.h>.
// Fun Fact 2: I had a pain in my brain writing this for for 6 hours (3 nights).
#include <Rendering/RHI/Device.h>
#include <Rendering/Backend/SDLGPU/GPUCreate.h>

#include <Core/FrameStats.h>
#include <Platform/Window.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

namespace BlueJay::RHI {

	namespace {
		// Frames the CPU may run ahead of the GPU

		// Defaults to 2
		constexptr uint32_t FrameInFlight = 2;

		//Transfer offsets are aligned to this (D3D12 needs 512 for Textures)
		constexpr uint32_t UploadAlignment = 512;

#pragma region SDL Conversions
		SDL_GPUTextureFormat ToSDL(Format format) {
			switch (format) {
				case Format::RGBA8_UNORM:     return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
				case Format::RGBA8_SRGB:      return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB;
				case Format::BGRA8_UNORM:     return SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
				case Format::BGRA8_SRGB:      return SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB;
				case Format::RGBA16_FLOAT:    return SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
				case Format::R11G11B10_FLOAT: return SDL_GPU_TEXTUREFORMAT_R11G11B10_UFLOAT;
				case Format::RG16_FLOAT:      return SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT;
				case Format::D32_FLOAT:       return SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
				case Format::Unknown:         break;
			}
			return SDL_GPU_TEXTUREFORMAT_INVALID;
		}

		Format FromSDL(SDL_GPUTextureFormat format) {
			switch (format) {
			case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM:      return Format::RGBA8_UNORM;
			case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB: return Format::RGBA8_SRGB;
			case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM:      return Format::BGRA8_UNORM;
			case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB: return Format::BGRA8_SRGB;
			default:                                        return Format::Unknown;
			}
		}

		SDL_GPUCompareOp ToSDL(CompareOp op) {
			switch (op) {
			case CompareOp::Never:        return SDL_GPU_COMPAREOP_NEVER;
			case CompareOp::Less:         return SDL_GPU_COMPAREOP_LESS;
			case CompareOp::Equal:        return SDL_GPU_COMPAREOP_EQUAL;
			case CompareOp::LessEqual:    return SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
			case CompareOp::Greater:      return SDL_GPU_COMPAREOP_GREATER;
			case CompareOp::NotEqual:     return SDL_GPU_COMPAREOP_NOT_EQUAL;
			case CompareOp::GreaterEqual: return SDL_GPU_COMPAREOP_GREATER_OR_EQUAL;
			case CompareOp::Always:       return SDL_GPU_COMPAREOP_ALWAYS;
			}
			return SDL_GPU_COMPAREOP_ALWAYS;
		}

		SDL_GPULoadOp ToSdl(LoadOp op) {
			return op == LoadOp::Load ? SDL_GPU_LOADOP_LOAD : op == LoadOp::Clear ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_DONTCARE;
		}

		SDL_GPUStoreOp ToSDL(StoreOp op) {
			return op == StoreOp::Store ? SDL_GPU_STOREOP_STORE : SDL_GPU_STOREOP_DONT_CARE;
		}

		SDL_GPUVertexElementFormat ToSDL(VertexFormat format) {
			switch (format) {
			case VertexFormat::Float2: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
			case VertexFormat::Float3: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
			case VertexFormat::Float4: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
			}
			return SDL_GPU_VERTEXELEMENTFORMAT_INVALID;
		}

		SDL_GPUBufferUsageFlags ToSDL(BufferUsage usage) {
			SDL_GPUBufferUsageFlags flags = 0;
			if (HasFlag(usage, BufferUsage::Vertex)) { flags |= SDL_GPU_BUFFERUSAGE_VERTEX; }
			if (HasFlag(usage, BufferUsage::Index)) { flags |= SDL_GPU_BUFFERUSAGE_INDEX; }
			if (HasFlag(usage, BufferUsage::Indirect)) { flags |= SDL_GPU_BUFFERUSAGE_INDIRECT; }
			if (HasFlag(usage, BufferUsage::GraphicsStorageRead)) { flags |= SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ; }
			if (HasFlag(usage, BufferUsage::ComputeStorageRead)) { flags |= SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ; }
			if (HasFlag(usage, BufferUsage::ComputeStorageWrite)) { flags |= SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE; }
			return flags;
		}

		SDL_GPUTextureUsageFlags ToSDL(TextureUsage usage) {
			SDL_GPUTextureUsageFlags flags = 0;
			if (HasFlag(usage, TextureUsage::Sampled)) { flags |= SDL_GPU_TEXTUREUSAGE_SAMPLER; }
			if (HasFlag(usage, TextureUsage::ColorTarget)) { flags |= SDL_GPU_TEXTUREUSAGE_COLOR_TARGET; }
			if (HasFlag(usage, TextureUsage::DepthTarget)) { flags |= SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET; }
			if (HasFlag(usage, TextureUsage::ComputeStorageRead)) { flags |= SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ; }
			if (HasFlag(usage, TextureUsage::ComputeStorageWrite)) { flags |= SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE; }
			return flags;
		}
#pragma endregion

		enum class ReleaseKind : uint8_t { Buffer, Texture, Sampler, Shader, Pipeline };

		struct TextureEntry {
			SDL_GPUTexture* texture = nullptr;
			TextureDesc description;
		};

		struct PendingUpload {
			SDL_GPUTranderBuffer* source = nullptr;
			uintr32_t sourceOffset = 0;
			bool ownsSource = false;
			SDL_GPUBuffer* buffer = nullptr;
			uint32_t bufferOffet = 0;
			uint32_t size = 0;
			SDL_GPUTexture* texture = nullpre;
			uint32_t width = 0;
			uint32_t height = 0;
		};

		struct PendingRelease {
			uint64_t afterFrame = 0; // Released once BeginFrame reaches this frame.
			ReleaseKind kind = ReleaseKine::Buffer;
			void* object = nullptr;
		};

	} // namespace

	struct DeviceImpl {
		SDL_GPUDevice* device == nullptr;
		SDL_Window* window = nullptr;
		bool debug = false;
		const char* presetModeName = "vsync";

		HandlePool<SDL_GPUBuffer*, BufferTag> buffers;
		HandlePool<TextureEntry, TextureTag> textures;
		HandlePool<SDL_GPUSampler*, SamplerTag> samplers;
		HandlePool<SDL_GPUShader*, ShaderTag> shaders;
		HandlePool<SDL_GPUGraphicsPipeline*, PipelineTag> pipelines;

		// One Slot repointed towards each frame's spawnchain image
		TextureHandle swapchain; 

		SDL_GPUTransferBuffer* uploadRing = nullptr;
		uint32_t uploadRingBytes = 0;
		uint32_t uploadRingUsed = 0;
		// Non-null between the first upload of a frame and flush
		uint8_t* uploadRingMapped = nullptr;

		std::vector<PendingUpload> uploads;
		std::vector<PendingRelease> release;

		uint64_t frameIndex = 0;
		uint64_t barrierCount = 0;

		SDL_GPUTexture* Texture(TextureHandle handle) {
			TextureEntry* entry = textures.Get(handle);
			return entry ? entry->texture : nullptr;
		}

		// A space in the upload ring or a trasfer buffer for a ring that is full.
		PendingUpload Reserve(std::span<const std::btye> data) {
			PendingUpload upload;
			upload.size = uint32_t(data.size());
			const uint32_t offset = (uploadRingUsed + UploadAlignment - 1) / UploadAlignment * UploadAlignment;

			if (static_cast<uint64_t>(offset) + data.size() <= uploadRingBytes) {
				if (!uploadRingMapped) {
					uploadRingMapped = static_cast<uint8_t*>(SDL_MapGPUTransferBuffer(device, uploadRing, true));
				}

				std::memcpy(uploadRingMapped + offset, data.data(), data.size());
				uploadRingUsed = offset + static_cast<uint32_t>(data.size());
				upload.source = uploadingRing;
				upload.sourceOffset = offset;
				return upload;
			}

			SDL_GPUTransferBufferCreateInfo info{};
			info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
			info.size = static_cast<uint32_T>(data.size());
			upload.source = GPU::CreateTransferBuffer(device, info, "Large Upload");
			std::memcpy(mapped, data.data(), data.size());
			SDL_UnmapGPUTransferBuffer(device, upload.source);
			return upload;
		}

		void FlushUploads(SDL_GPUCommandBuffer* commandBuffer) {
			if (uploadRingMapped) {
				SDL_UnmapGPUTransferBuffer(device, uploadRing);
				uploadRingMapped = nullptr;
			}
			uploadRingUsed = 0;
			if (uploads.empty()) { return; }

			SDL_PushGPUDebugGroup(commandBuffer, "Uploads");
			SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commandBuffer);
			for (const PendingUpload& upload : uploads) {
				if (upload.buffer) {
					const SDL_GPUTransferBufferLocation source{ upload.source, upload.sourceOffset };
					const SDL_GPUBufferRegion destination{ upload.buffer, upload.bufferOffset, upload.size };
					SDL_UploadToGPUBuffer(copy, &source, &destination, false);
				}
				else if (upload.texture) {
					SDL_GPUTextureTransferInfo source{};
					source.transfer_buffer = upload.source;
					source.offset = upload.sourceOffset;
					SDL_GPUTextureRegion destination{};
					destination.texture = upload.texture;
					destination.w = upload.width;
					destination.h = upload.height;
					destination.d = 1;
					SDL_UploadToGPUTexture(copy, &source, &destination, false);
				}
			}
			SDL_EndGPUCopyPass(copy);
			SDL_PopGPUDebugGroup(commandBuffer);

			for (const PendingUpload& upload : uploads) {
				// SDL keeps a released transfer buffer alive until the GPU is done with it.
				if (upload.ownsSource) { SDL_ReleaseGPUTransferBuffer(device, upload.source); }
			}
			uploads.clear();
		}

		void Release(ReleaseKind kind, void* object) {
			switch (kind) {
			case ReleaseKind::Buffer:   SDL_ReleaseGPUBuffer(device, static_cast<SDL_GPUBuffer*>(object)); break;
			case ReleaseKind::Texture:  SDL_ReleaseGPUTexture(device, static_cast<SDL_GPUTexture*>(object)); break;
			case ReleaseKind::Sampler:  SDL_ReleaseGPUSampler(device, static_cast<SDL_GPUSampler*>(object)); break;
			case ReleaseKind::Shader:   SDL_ReleaseGPUShader(device, static_cast<SDL_GPUShader*>(object)); break;
			case ReleaseKind::Pipeline: SDL_ReleaseGPUGraphicsPipeline(device, static_cast<SDL_GPUGraphicsPipeline*>(object)); break;
			}
		}

		void ReleaseDue(uint64_t frame) {
			std::erase_if(releases, [&](const PendingRelease& release) {
				if (release.afterFrame > frame) { return false; }
				Release(release.kind, release.object);
				return true;
				});
		}

		void Defer(ReleaseKind kind, void* object) {
			if (object) { releases.push_back({ frameIndex + FramesInFlight, kind, object }); }
		}
	};

	// -------------------------------------- Device

	Device::Device(const DeviceDesc& desc) : impl(std::make_unique<DeviceImpl>()) {
		impl->debug = desc.debug;
		impl->window = desc.window ? desc.window->NativeHandle() : nullptr;
		if (!impl->window) { return; }

		SDL_SetHint(SDL_HINT_GPU_DRIVER, "vulkan");
		impl->device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, desc.debug, nullptr);
		if (!impl->device || !SDL_ClaimWindowForGPUDevice(impl->device, impl->window)) {
			std::fprintf(stderr, "GPU device creation failed: %s\n", SDL_GetError());
			if (impl->device) { SDL_DestroyGPUDevice(impl->device); impl->device = nullptr; }
			return;
		}

		// SDR_LINEAR gives an sRGB swapchain: shaders write linear values and the hardware encodes them.
		SDL_GPUSwapchainComposition composition = SDL_GPU_SWAPCHAINCOMPOSITION_SDR;
		if (SDL_WindowSupportsGPUSwapchainComposition(impl->device, impl->window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR_LINEAR)) {
			composition = SDL_GPU_SWAPCHAINCOMPOSITION_SDR_LINEAR;
		}

		SDL_GPUPresentMode mode = SDL_GPU_PRESENTMODE_VSYNC;
		if (desc.benchmarkPresent) {
			if (SDL_WindowSupportsGPUPresentMode(impl->device, impl->window, SDL_GPU_PRESENTMODE_IMMEDIATE)) {
				mode = SDL_GPU_PRESENTMODE_IMMEDIATE; impl->presentModeName = "immediate";
			}
			else if (SDL_WindowSupportsGPUPresentMode(impl->device, impl->window, SDL_GPU_PRESENTMODE_MAILBOX)) {
				mode = SDL_GPU_PRESENTMODE_MAILBOX; impl->presentModeName = "mailbox";
			}
		}
		SDL_SetGPUSwapchainParameters(impl->device, impl->window, composition, mode);
		SDL_SetGPUAllowedFramesInFlight(impl->device, FramesInFlight);

		impl->swapchain = impl->textures.Add({});

		SDL_GPUTransferBufferCreateInfo ringInfo{};
		ringInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
		ringInfo.size = desc.uploadRingBytes;
		impl->uploadRing = GPU::CreateTransferBuffer(impl->device, ringInfo, "Upload ring");
		impl->uploadRingBytes = desc.uploadRingBytes;
	}

	Device::~Device() {
		if (!impl->device) { return; }
		SDL_WaitForGPUIdle(impl->device);
		if (impl->uploadRingMapped) { SDL_UnmapGPUTransferBuffer(impl->device, impl->uploadRing); }
		for (const PendingUpload& upload : impl->uploads) {
			if (upload.ownsSource) { SDL_ReleaseGPUTransferBuffer(impl->device, upload.source); }
		}
		impl->ReleaseDue(UINT64_MAX);
		impl->buffers.ForEach([&](SDL_GPUBuffer* buffer) { SDL_ReleaseGPUBuffer(impl->device, buffer); });
		impl->textures.ForEach([&](TextureEntry& entry) {
			// The swapchain slot is null here (EndFrame clears it): SDL owns that image.
			if (entry.texture) { SDL_ReleaseGPUTexture(impl->device, entry.texture); }
			});
		impl->samplers.ForEach([&](SDL_GPUSampler* sampler) { SDL_ReleaseGPUSampler(impl->device, sampler); });
		impl->shaders.ForEach([&](SDL_GPUShader* shader) { SDL_ReleaseGPUShader(impl->device, shader); });
		impl->pipelines.ForEach([&](SDL_GPUGraphicsPipeline* pipeline) { SDL_ReleaseGPUGraphicsPipeline(impl->device, pipeline); });
		SDL_ReleaseGPUTransferBuffer(impl->device, impl->uploadRing);
		SDL_ReleaseWindowFromGPUDevice(impl->device, impl->window);
		SDL_DestroyGPUDevice(impl->device);
	}

	bool Device::IsValid() const { return impl->device != nullptr; }

	BufferHandle Device::CreateBuffer(const BufferDesc& desc) {
		SDL_GPUBufferCreateInfo info{};
		info.usage = ToSDL(desc.usage);
		info.size = desc.size;
		SDL_GPUBuffer* buffer = GPU::CreateBuffer(impl->device, info, desc.name);
		return buffer ? impl->buffers.Add(buffer) : BufferHandle{};
	}

	TextureHandle Device::CreateTexture(const TextureDesc& desc) {
		SDL_GPUTextureCreateInfo info{};
		info.type = SDL_GPU_TEXTURETYPE_2D;
		info.format = ToSDL(desc.format);
		info.usage = ToSDL(desc.usage);
		info.width = desc.width;
		info.height = desc.height;
		info.layer_count_or_depth = 1;
		info.num_levels = desc.mipLevels;
		info.sample_count = SDL_GPU_SAMPLECOUNT_1;
		SDL_GPUTexture* texture = GPU::CreateTexture(impl->device, info, desc.name);
		return texture ? impl->textures.Add({ texture, desc }) : TextureHandle{};
	}

	SamplerHandle Device::CreateSampler(const SamplerDesc& desc) {
		SDL_GPUSamplerCreateInfo info{};
		info.min_filter = info.mag_filter = desc.linear ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
		info.mipmap_mode = desc.linear ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
		const SDL_GPUSamplerAddressMode address = desc.repeat ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
		info.address_mode_u = info.address_mode_v = info.address_mode_w = address;
		info.max_lod = 1000.0f;
		SDL_GPUSampler* sampler = SDL_CreateGPUSampler(impl->device, &info);
		return sampler ? impl->samplers.Add(sampler) : SamplerHandle{};
	}

	ShaderHandle Device::CreateShader(const ShaderDesc& desc) {
		SDL_GPUShaderCreateInfo info{};
		info.code_size = desc.code.size();
		info.code = desc.code.data();
		info.entrypoint = desc.entryPoint;
		info.format = SDL_GPU_SHADERFORMAT_SPIRV;
		info.stage = desc.stage == ShaderStage::Vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
		info.num_samplers = desc.samplers;
		info.num_storage_textures = desc.storageTextures;
		info.num_storage_buffers = desc.storageBuffers;
		info.num_uniform_buffers = desc.uniformBuffers;
		SDL_GPUShader* shader = GPU::CreateShader(impl->device, info, desc.name);
		if (!shader) { std::fprintf(stderr, "Shader '%s' failed: %s\n", desc.name, SDL_GetError()); }
		return shader ? impl->shaders.Add(shader) : ShaderHandle{};
	}

	PipelineHandle Device::CreatePipeline(const PipelineDesc& desc) {
		SDL_GPUShader** vertexShader = impl->shaders.Get(desc.vertexShader);
		SDL_GPUShader** fragmentShader = impl->shaders.Get(desc.fragmentShader);
		if (!vertexShader || !fragmentShader) { return {}; }

		SDL_GPUVertexBufferDescription vertexBuffer{};
		vertexBuffer.slot = 0;
		vertexBuffer.pitch = desc.vertexStride;
		vertexBuffer.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;

		std::vector<SDL_GPUVertexAttribute> attributes;
		for (const VertexAttribute& attribute : desc.attributes) {
			attributes.push_back({ attribute.location, 0, ToSDL(attribute.format), attribute.offset });
		}

		SDL_GPUColorTargetDescription colorTargets[MaxColorTargets]{};
		for (uint32_t i = 0; i < desc.colorCount; ++i) { colorTargets[i].format = ToSDL(desc.colorFormats[i]); }

		SDL_GPUGraphicsPipelineCreateInfo info{};
		info.vertex_shader = *vertexShader;
		info.fragment_shader = *fragmentShader;
		info.vertex_input_state.vertex_buffer_descriptions = &vertexBuffer;
		info.vertex_input_state.num_vertex_buffers = desc.vertexStride > 0 ? 1 : 0;
		info.vertex_input_state.vertex_attributes = attributes.data();
		info.vertex_input_state.num_vertex_attributes = uint32_t(attributes.size());
		info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
		info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
		info.rasterizer_state.cull_mode = desc.cull == CullMode::None ? SDL_GPU_CULLMODE_NONE
			: desc.cull == CullMode::Front ? SDL_GPU_CULLMODE_FRONT : SDL_GPU_CULLMODE_BACK;
		info.rasterizer_state.front_face = desc.frontCounterClockwise ? SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE : SDL_GPU_FRONTFACE_CLOCKWISE;
		info.rasterizer_state.enable_depth_clip = true;
		info.depth_stencil_state.enable_depth_test = desc.depthFormat != Format::Unknown;
		info.depth_stencil_state.enable_depth_write = desc.depthFormat != Format::Unknown && desc.depthWrite;
		info.depth_stencil_state.compare_op = ToSDL(desc.depthCompare);
		info.target_info.color_target_descriptions = colorTargets;
		info.target_info.num_color_targets = desc.colorCount;
		info.target_info.has_depth_stencil_target = desc.depthFormat != Format::Unknown;
		info.target_info.depth_stencil_format = ToSDL(desc.depthFormat);

		SDL_GPUGraphicsPipeline* pipeline = GPU::CreateGraphicsPipeline(impl->device, info, desc.name);
		if (!pipeline) { std::fprintf(stderr, "Pipeline '%s' failed: %s\n", desc.name, SDL_GetError()); }
		return pipeline ? impl->pipelines.Add(pipeline) : PipelineHandle{};
	}

	void Device::Destroy(BufferHandle handle) {
		SDL_GPUBuffer* buffer = nullptr;
		if (impl->buffers.Remove(handle, buffer)) { impl->Defer(ReleaseKind::Buffer, buffer); }
	}

	void Device::Destroy(TextureHandle handle) {
		TextureEntry entry;
		if (handle != impl->swapchain && impl->textures.Remove(handle, entry)) { impl->Defer(ReleaseKind::Texture, entry.texture); }
	}

	void Device::Destroy(SamplerHandle handle) {
		SDL_GPUSampler* sampler = nullptr;
		if (impl->samplers.Remove(handle, sampler)) { impl->Defer(ReleaseKind::Sampler, sampler); }
	}

	void Device::Destroy(ShaderHandle handle) {
		SDL_GPUShader* shader = nullptr;
		if (impl->shaders.Remove(handle, shader)) { impl->Defer(ReleaseKind::Shader, shader); }
	}

	void Device::Destroy(PipelineHandle handle) {
		SDL_GPUGraphicsPipeline* pipeline = nullptr;
		if (impl->pipelines.Remove(handle, pipeline)) { impl->Defer(ReleaseKind::Pipeline, pipeline); }
	}

	void Device::UploadBuffer(BufferHandle dst, uint32_t dstOffset, std::span<const std::byte> data) {
		SDL_GPUBuffer** buffer = impl->buffers.Get(dst);
		if (!buffer || data.empty()) { return; }
		PendingUpload upload = impl->Reserve(data);
		upload.buffer = *buffer;
		upload.bufferOffset = dstOffset;
		impl->uploads.push_back(upload);
	}

	void Device::UploadTexture(TextureHandle dst, uint32_t width, uint32_t height, std::span<const std::byte> data) {
		SDL_GPUTexture* texture = impl->Texture(dst);
		if (!texture || data.empty()) { return; }
		PendingUpload upload = impl->Reserve(data);
		upload.texture = texture;
		upload.width = width;
		upload.height = height;
		impl->uploads.push_back(upload);
	}

	CommandList Device::BeginFrame(uint64_t frameIndex) {
		impl->frameIndex = frameIndex;
		impl->ReleaseDue(frameIndex);

		CommandList list;
		list.device = impl.get();
		list.native = SDL_AcquireGPUCommandBuffer(impl->device);
		if (list.native) { impl->FlushUploads(static_cast<SDL_GPUCommandBuffer*>(list.native)); }
		return list;
	}

	TextureHandle Device::AcquireSwapchain(CommandList& list, uint32_t& width, uint32_t& height) {
		SDL_GPUTexture* image = nullptr;
		Uint32 w = 0, h = 0;
		if (!SDL_WaitAndAcquireGPUSwapchainTexture(static_cast<SDL_GPUCommandBuffer*>(list.native), impl->window, &image, &w, &h) || !image) {
			return {};
		}
		impl->textures.Get(impl->swapchain)->texture = image;
		width = w;
		height = h;
		return impl->swapchain;
	}

	void Device::EndFrame(CommandList& list) {
		if (list.native) { SDL_SubmitGPUCommandBuffer(static_cast<SDL_GPUCommandBuffer*>(list.native)); }
		list.native = nullptr;
		if (TextureEntry* entry = impl->textures.Get(impl->swapchain)) { entry->texture = nullptr; }
	}

	Format Device::SwapchainFormat() const {
		return FromSDL(SDL_GetGPUSwapchainTextureFormat(impl->device, impl->window));
	}

	const char* Device::DriverName() const { return impl->device ? SDL_GetGPUDeviceDriver(impl->device) : "none"; }
	const char* Device::PresentModeName() const { return impl->presentModeName; }
	uint64_t Device::BarrierCount() const { return impl->barrierCount; }

	void CommandList::BeginRenderPass(const RenderPassDesc& desc) {
		SDL_GPUColorTargetInfo colors[MaxColorTargets]{};
		const uint32_t colorCount = std::min<uint32_t>(uint32_t(desc.colors.size()), MaxColorTargets);
		for (uint32_t i = 0; i < colorCount; ++i) {
			const ColorAttachment& attachment = desc.colors[i];
			colors[i].texture = device->Texture(attachment.texture);
			colors[i].clear_color = { attachment.clear[0], attachment.clear[1], attachment.clear[2], attachment.clear[3] };
			colors[i].load_op = ToSDL(attachment.load);
			colors[i].store_op = ToSDL(attachment.store);
		}

		SDL_GPUDepthStencilTargetInfo depth{};
		if (desc.depth) {
			depth.texture = device->Texture(desc.depth->texture);
			depth.clear_depth = desc.depth->clearDepth;
			depth.load_op = ToSDL(desc.depth->load);
			depth.store_op = ToSDL(desc.depth->store);
			depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
			depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
		}

		renderPass = SDL_BeginGPURenderPass(static_cast<SDL_GPUCommandBuffer*>(native), colors, colorCount, desc.depth ? &depth : nullptr);
	}

	void CommandList::EndRenderPass() {
		if (renderPass) { SDL_EndGPURenderPass(static_cast<SDL_GPURenderPass*>(renderPass)); }
		renderPass = nullptr;
	}

	void CommandList::SetPipeline(PipelineHandle pipeline) {
		if (SDL_GPUGraphicsPipeline** p = device->pipelines.Get(pipeline)) {
			SDL_BindGPUGraphicsPipeline(static_cast<SDL_GPURenderPass*>(renderPass), *p);
		}
	}

	void CommandList::SetViewport(uint32_t width, uint32_t height) {
		const SDL_GPUViewport viewport{ 0.0f, 0.0f, float(width), float(height), 0.0f, 1.0f };
		SDL_SetGPUViewport(static_cast<SDL_GPURenderPass*>(renderPass), &viewport);
	}

	void CommandList::SetVertexBuffer(BufferHandle buffer, uint32_t offset) {
		if (SDL_GPUBuffer** b = device->buffers.Get(buffer)) {
			const SDL_GPUBufferBinding binding{ *b, offset };
			SDL_BindGPUVertexBuffers(static_cast<SDL_GPURenderPass*>(renderPass), 0, &binding, 1);
		}
	}

	void CommandList::SetFragmentTexture(uint32_t slot, TextureHandle texture, SamplerHandle sampler) {
		SDL_GPUSampler** s = device->samplers.Get(sampler);
		SDL_GPUTexture* t = device->Texture(texture);
		if (!s || !t) { return; }
		const SDL_GPUTextureSamplerBinding binding{ t, *s };
		SDL_BindGPUFragmentSamplers(static_cast<SDL_GPURenderPass*>(renderPass), slot, &binding, 1);
	}

	void CommandList::PushUniforms(ShaderStage stage, uint32_t slot, const void* data, uint32_t size) {
		auto* commandBuffer = static_cast<SDL_GPUCommandBuffer*>(native);
		switch (stage) {
		case ShaderStage::Vertex:   SDL_PushGPUVertexUniformData(commandBuffer, slot, data, size); break;
		case ShaderStage::Fragment: SDL_PushGPUFragmentUniformData(commandBuffer, slot, data, size); break;
		case ShaderStage::Compute:  SDL_PushGPUComputeUniformData(commandBuffer, slot, data, size); break;
		}
	}

	void CommandList::Draw(uint32_t vertexCount, uint32_t instanceCount, uint32_t firstVertex, uint32_t firstInstance) {
		SDL_DrawGPUPrimitives(static_cast<SDL_GPURenderPass*>(renderPass), vertexCount, instanceCount, firstVertex, firstInstance);
	}

	void CommandList::BlitLetterboxed(TextureHandle src, uint32_t srcWidth, uint32_t srcHeight,
		TextureHandle dst, uint32_t dstWidth, uint32_t dstHeight) {
		// Largest whole-number scale that fits, centred, so pixels stay square.
		const uint32_t scale = std::max<uint32_t>(1, std::min(dstWidth / srcWidth, dstHeight / srcHeight));
		const uint32_t width = std::min(dstWidth, srcWidth * scale);
		const uint32_t height = std::min(dstHeight, srcHeight * scale);

		SDL_GPUBlitInfo info{};
		info.source.texture = device->Texture(src);
		info.source.w = srcWidth;
		info.source.h = srcHeight;
		info.destination.texture = device->Texture(dst);
		info.destination.x = (dstWidth - width) / 2;
		info.destination.y = (dstHeight - height) / 2;
		info.destination.w = width;
		info.destination.h = height;
		info.load_op = SDL_GPU_LOADOP_CLEAR;  // the bars
		info.filter = SDL_GPU_FILTER_NEAREST;
		SDL_BlitGPUTexture(static_cast<SDL_GPUCommandBuffer*>(native), &info);
	}

	void CommandList::Barrier(std::span<const TextureBarrier> barriers) {
		device->barrierCount += barriers.size();
	}

	void CommandList::PushMarker(const char* name) {
		if (device->debug) { SDL_PushGPUDebugGroup(static_cast<SDL_GPUCommandBuffer*>(native), name); }
	}

	void CommandList::PopMarker() {
		if (device->debug) { SDL_PopGPUDebugGroup(static_cast<SDL_GPUCommandBuffer*>(native)); }
	}

}