#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <stdexcept>
#include <span>
#include <type_traits>

namespace BlueJay::Memory {

class Arena
{
public:
	explicit Arena(size_t bytes) : size(bytes), offset(0)
	{
		buffer = std::make_unique<std::byte[]>(size);
	}

	// Disable copying to prevent accidental double-allocations or pointer desync
	Arena(const Arena&) = delete;
	Arena& operator=(const Arena&) = delete;

	void* allocate(size_t bytes, size_t alignment = alignof(std::max_align_t))
	{
		void* current_ptr = buffer.get() + offset;
		size_t space_left = size - offset;

		// Ensure returned memory matches hardware alignment requirements
		if (std::align(alignment, bytes, current_ptr, space_left))
		{
			// Recalculate offset based on the aligned pointer location
			offset = static_cast<std::byte*>(current_ptr) - buffer.get() + bytes;
			return current_ptr;
		}

		throw std::bad_alloc(); // Out of arena memory
	}

	void reset() noexcept
	{
		offset = 0; // Instant teardown of all allocated memory
	}

private:
	std::unique_ptr<std::byte[]> buffer;
	size_t size;
	size_t offset;
};

template <class T>
std::span<T> AllocateArray(Arena& arena, size_t count) {
	static_assert(std::is_trivially_destructible_v<T>, "Arena memory is reset, never destroyed");

	if (count == 0) { return {}; }
	T* first = static_cast<T*>(arena.allocate(sizeof(T) * count, alignof(T)));
	for (size_t i = 0; i < count; i++) { ::new (static_cast<void*>(first + i)) T{}; }
	return { first, count };

}

}  // namespace BlueJay::Memory
