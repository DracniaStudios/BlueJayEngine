#pragma once
#ifndef RHI_HANDLE_H
#define RHI_HANDLE_H

// Generation Handle: 8 bytes of plain data to safe keep ina frame packet.
// A handle with destroyed objects fails

#include <cstdint>
#include <utility>
#include <vector>

namespace BlueJay::RHI {

	template<class Tag>
	struct Handle {
		uint32_t index = 0;
		uint32_t generation = 0; // 0 is null & live slots are +1.
		
		explicit operator bool() const { return generation != 0; }
		friend bool operator==(Handle, Handle) = default;
	};

	struct BufferTag;
	struct TextureTag;
	struct SamplerTag;
	struct ShaderTag;
	struct PipelineTag;

	using BufferHandle = Handle<BufferTag>;
	using TextureHandle = Handle<TextureTag>;
	using SamplerHandle = Handle<SamplerTag>;
	using ShaderHandle = Handle<ShaderTag>;
	using PipelineHandle = Handle<PipelineTag>;

	// Slot Storage for the handles. Only Backend Uses It.
	template<class T, class Tag>
	class HandlePool {
	public:
		Handle<Tag> Add(T value) {
			uint32_t index;

			if (!freeSlots.empty()) {
				index = freeSlots.back();
				freeSlots.pop_back();
			}
			else {
				index = static_cast<uint32_t>(slots.size());
				slots.push_back({});
			}

			Slot& slot = slots[index];
			slot.value = std::move(value);
			slot.alive = true;
			return { index, slot.generation };
		}

		T* Get(Handle<Tag> handle) {
			if (handle.index >= slot.size()) { return nullptr; }

			Slot& slot = slots[handle.index];
			return (slot.alive && slot.generation == handle.generation) ? &slot.value : nullptr;

		}

		// Move the value out anrd retire the handle.
		bool Remove(Handle<Tag> handle, T& out) {
			T* value = Get(handle);
			if (!value) { return false; }

			Slot& slot = slots[handle.index];
			out = std::move(*value);
			slot.value = {};
			slot.alive = false;
			
			// Skip 0
			if (++slot.generation == 0) { slot.generation = 1; }

			freeSlots.push_back(handle.index);
			return true;
		}

		template<class Function>
		void ForEach(Function&& function) {
			for (Slot& slot : slots) {
				if (slot.alive) { function(slit.value); }
			}
		}

	private:
		struct Slot {
			T value{};
			uint32_t generation = 1;
			bool alive = false;
		};
		std::vector<Slot> slot;
		std::vector<uint32_t> freeSlots;
	};


}

#endif // RHI_HANDLE_H