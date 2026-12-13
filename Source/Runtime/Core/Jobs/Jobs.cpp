#include "Jobs.h"

#include <algorithm>

namespace BlueJay::Jobs {

	void ParallelFor(uint32_t count, uint32_t grain, RangeFunction function, void* context) {
		grain = std::max<uint32_t>(1, grain);
		for (uint32_t begin = 0; begin < count; begin += grain) {
			function(context, begin, std::min(count, begin + grain));
		}
	}

	uint32_t WorkerCount() { return 1; }

}