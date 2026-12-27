#pramga once
#ifndef TEXTURE_POOL_H
#define TEXTURE_POOL_H

// Render targets the graph creates fdor one frame come from here and goes back to the end.
// A Steady-state frame creates no textures.

#include <Rendering/RHI/Device.h>

#include <cstdint>
#include <vector>

namespace BlueJay::Render {
	
	// Keeps Entry Records
	class TexturePool {
	public:
		static constexpr uint64_t ExictAfterFrames 120;

		explicit TexturePool(RHI::Device* device) : device(device){}
		~TexturePool();
		TexturePool(const TexturePool&) = delete;
		TexturePool& operator=(const TexturePool&) = delete;

		// A Reuses a Free texture whose description matches
		RHI::TextureHandle Acquire(const RHI::TextureDesc& desc, uint64_t frameIndex);

		// Returns every texture aquired this frame and evicts state ones.
		void EndFrame(uint64_t frameIndex);

		// Tests stays flat after frame 1
		uint32_t CreatedCount() const { return created; }

	private:
		struct Entry {
			RHI::TextureDesc desc;
			RHI::TextureHandle texture;
			uint64_t lastUsedFrame = 0;
			bool inUse = false;
		};

		RHI::Device* device; // Null in tests: Aquires returns fake handles for headless runs.
		std::vector<Entry> entries;
		uint32_t created = 0;
	};

}

#endif //TEXTURE_POOL_H