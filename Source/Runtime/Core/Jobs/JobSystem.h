#pragma once
#ifndef JOB_SYSTEM_H
#define JOB_SYSTEM_H

#include <cstdint>

namespace BlueJay::Jobs {
	
	// Called with a half-open range [begin, end) of items indices.
	// Doesn't Allocate Memory when compared to std::function
	using RangeFunction = void (*)(void* context, uint32_t begin, uint32_t end);

	// Enkits: Fixed Priroties. High = this frame's critical Path
	enum class Priority : uint8_t {High, Normal, Low};

	// Counter come form a fixed pool made at startup.
	// Submiting a job never allocated in a steady-state frame.
	struct Counter { uint32_t index = UINT32_MAX; };

	struct JobDesc {
		const char* name = "Job"; // Tracy
		RangeFunction function = nullptr;
		void* context = nullptr;
		uint32_t count = 1; // Number of Items from ParallelFor.
		uint32_t grain = 64;
		Priority priority = Priority::Normal;

	};


	// Start a Job and Return once.
	Counter Submit(const JobDesc& job);
	
	// Block until it's done and runs the other jobs of the same/higher priority while it waits. (Doesn't pick up lower priority threads)
	void Wait(Counter counter);

	// The function run only on the thread. (Main = Window/SwapChain | Io = Io)
	enum class Thread : uint8_t{ Main, Io};
	void RunOn(Thread thread, RangeFunction function, void* context);


	// A static task graph thats built once at load, then runs every frame or tick with no rebuilding and no allocation.
	// A Frame's stages and order
	using NodeId = uint16_t;
	class Graph {
	public:
		NodeId Add(const JobDesc& job);
		void Precede(NodeId before, NodeId after);
	};
	Counter Run(const Graph& graph);

	// An Areana caps how mayn workers a bodyu of work may use. So a server's zone ticks can't starve another's
	class Arena {
	public:
		explicit Arena(uint32_t maxWorkers);
		Counter Run(const Graph& graph);
	};

	// The Step 2 call, kept as a thin wrapper over Submit + Wait.
	void ParallelFor(uint32_t count, uint32_t grain, RangeFunction function, void* context);

	// 1 = Serial Mode: Every job runs on inline, in submission order.
	void SetWorkerCount(uint32_t workers);

}

#endif // JOB_SYSTEM_H