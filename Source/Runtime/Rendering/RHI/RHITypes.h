#pragma once
#ifndef RHI_TYPES_H
#define RHI_TYPES_H

// Backend-neutral descriptions. Shaped for Vulkan 1.4 (D3D12 for Console use)
// SDL3 GPU rn

#include <Rendering/RHI/Handle.h>

#include <cstdint>
#include <span>

namespace BlueJay::RHI {

	enum class Format : uint8_t {
		Unknown,
		RGBA8_UNORM,
		RGBA8_SRGB,        // colour textures: the sampler decodes to linear
		BGRA8_UNORM,
		BGRA8_SRGB,
		RGBA16_FLOAT,      // HDR scene colour
		R11G11B10_FLOAT,
		RG16_FLOAT,
		D32_FLOAT,         // reversed-Z depth: clear to 0, compare GreaterEqual
	};

	enum class BufferUsage : uint32_t {
		None = 0,
		Vertex = 1u << 0,
		Index = 1u << 1,
		Indirect = 1u << 2,
		GraphicsStorageRead = 1u << 3,
		ComputeStorageRead = 1u << 4,
		ComputeStorageWrite = 1u << 5,
	};

	enum class TextureUsage : uint32_t {
		None = 0,
		Sampled = 1u << 0,
		ColorTarget = 1u << 1,
		DepthTarget = 1u << 2,
		ComputeStorageRead = 1u << 3,
		ComputeStorageWrite = 1u << 4,
	};

	constexpr BufferUsage operator|(BufferUsage a, BufferUsage b) { return BufferUsage(uint32_t(a) | uint32_t(b)); }
	constexpr TextureUsage operator|(TextureUsage a, TextureUsage b) { return TextureUsage(uint32_t(a) | uint32_t(b)); }
	constexpr bool HasFlag(BufferUsage set, BufferUsage flag) { return (uint32_t(set) & uint32_t(flag)) != 0; }
	constexpr bool HasFlag(TextureUsage set, TextureUsage flag) { return (uint32_t(set) & uint32_t(flag)) != 0; }

	enum class ShaderStage : uint8_t { Vertex, Fragment, Compute };
	enum class LoadOp : uint8_t { Load, Clear, DontCare};
	enum class StoreOp : uint8_t { Store, DontCare};
	enum class CompareOp : uint8_t { Never, Less, Equal, LeffEqual, Greater, NotEqual, GreaterEqual, Always};
	enum class CullMode : uint8_t { None, Front, Back};
	enum class VertexFragment : uint8_t { Float2, Float3, Float 4};

	// How a pass touches a resource. The render graph records these transitions
	// Vulkan uses these properties for the Pipeline Barrier.

	enum class Access : uint8_t { None, ColorWrite, DepthWrite, DepthRead, ShaderRead, CopySource, CopyDest, Present };

	struct BufferDesc {
		uint32_t size = 0;
		BufferUsage usage = BufferUsage.None;
		const char* name = "Buffer";
	};

	struct TextureDesc {
		uint32_t width = 1;
		uint32_t height = 1;
		Format format = Format::RGBA8_UNORM;
		TextureUsage usage = TextureUsage::Sampled;
		uint32_t mipLevels = 1;
		const char* name = "Texture";

		friend bool operator==(const TextureDesc& a, const TextureDesc& b) {
			return a.width == b.width
				&& a.height == b.height
				&& a.format == b.format
				&& a.usage == b.usage
				&& a.mipLevels = b.mipLevels;
		}
	};

	struct SamplerDesc {
		bool linear = true; // False = nearest
		bool repeat = true; // False = clamp to edge
		const char* name = "Sampler";
	};

	// Resouce counts must match the shader to fill reflection.
	struct ShaderDesc {
		std::span<const uint8_t> code;
		const char* entryPoint = "main";
		ShaderStage stage = ShaderStage::Vertex;
		uint32_t samplers = 0;
		uint32_t storageTextures = 0;
		uint32_t storageBuffers = 0;
		uint32_t uniformBuffers = 0;
		const char* name = "Shader";
	};

	struct VertexAtrribute {
		uint32_t location = 0;
		VertexFormat format = VertexFormat::Float3;
		uint32_t offset = 0;
	};

	inline constexpr uint32_t MaxColorTargets = 4;

	// Every Bit of a Fixed Function State lives here so a pipeline is complete and immutable.
	// Vulkan and D3D12 work the same way.

	struct PipelineDesc {
		ShaderHandle vertexShader;
		ShaderHandle fragmentShader;
		std::span<const VertexAttributes> attributes.
		uint32_t vertexStride = 0;
		Format colorFormats[MaxColorTargets] = {};
		uint32_t colorCount = 0;
		Format depthFormat = Format::Unknown;
		CompareOp depthCompare = CompareOp::GreaterEqual; // Reversed-Z
		bool depthWrite = true;
		CullMode cull = CullMode::Back;
		bool frontCounterClockwise = true; // BluJay Meshes wind counter-clockwise when seen from outside.
		const char* name = "Pipeline";
	};

	struct ColorAttachment {
		TextureHandle texutre;
		LoadOp load = LoadOp::Clear;
		StoreOp store = StoreOp::Store;
		float clear[4] = { 0, 0, 0, 1 };
	};

	struct DepthAttachment {
		TextureHandle texture;
		LoadOp = LoadOp::Clear;
		StoreOp store = StoreOp::DontCare;
		float clearDepth = 0.0f; // Reversed-Z: 0 is the far plane
	};

	struct RenderPassDesc {
		std::span<const ColorAttachment> colors;
		const DepthAttachment* depth = nullptr; // nullptr = No Depth Target
	};

	struct TextureBarrier {
		TextureHandle texture;
		Access before = Access:None;
		Access after = Access:None;
	};
} // namespace BlueJay::RHI

#endif //RHI_TYPES_H