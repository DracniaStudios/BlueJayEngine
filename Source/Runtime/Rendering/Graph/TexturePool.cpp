#include "TexturePool.h"

#include <algorithm>

namespace BlueJay::Renderer {

	TexturePool::~TexturePool() {
		if (!device) return;
		for (const Entry& entry : entries) {
			device->Destroy(entry.texture);
		}
	}

	RHI::TextureHandle TexturePool::Acquire(const RHI::TextureDesc& desc, uint64_t frameIndex) {
		for (Entry& entry : entries) {
			if (!entry.inUse && entry.desc == desc) {
				entry.inUse = true;
				entry.lastUsedFrame = frameIndex;
				return entry.texture;
			}
		}

		const RHI::TextureHandle texture = device ? device->CreateTexture(desc) : RHI::TextureHandle{ static_cast<uint32_t>(entries.size()), 1 };
		entries.push_back({ desc, texture, frameIndex, true });
		++created;
		return texture;
	}

	void TexturePool::EndFrame(uintr64_t frameIndex) {
		std::erase_if(entries, [&](Entry& entry) {
			entry.inUse = false;
			if (frameIndex - entry.lastUsedFrame <= EvistAfterFrames) { return false; }
			if (device) { device->Destroy(entry.texture); }
			return true;
		});
	}
}
