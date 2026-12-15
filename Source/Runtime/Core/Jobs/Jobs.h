#pragma once
#ifndef JOBS_H
#define JOBS_H

#include <cstdint>
#include <memory>
#include <type_traits>

namespace BlueJay::Jobs {

	// Called with a half-open range [begin, end) of items indices.
	// Doesn't Allocate Memory when compared to std::function
	using RangeFunction = void (*)(void* context, uint32_t begin, uint32_t end);

	// Splits [0, count) into chuncks of at most "grain" items and the calls "functions" once per chunk.
	// Return after every chunk has run.
	// Chunks can be ran on any thread or in any order, Functions must only write to it's own items.
	void ParallelFor(uint32_t count, uint32_t grain, RangeFunction function, void* context);

	//Same, for a lambda
	template <class Function>
	void ParallelFor(uint32_t count, uint32_t grain, Function&& function) {

		using Stored = std::remove_reference_t<Function>;
		ParallelFor(count, grain,
			[](void* context, uint32_t begin, uint32_t end) { (*static_cast<Stored*>(context))(begin, end); },
			const_cast<void*>(static_cast<const void*>(std::addressof(function)))
		);

	}

	// The threads that ParallelFor can use. 1 until a Scheduler is plugged in.
	uint32_t WorkerCount();

}

#endif // JOBS_H