#pragma once
#ifndef FRAME_STATS_H
#define FRAME_STATS_H

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

// Counters must read zero during gameplay.
namespace BlueJay::Stats {

	// Bump whenever a shader/pipeline is created.
	inline std::atomic<uint32_t> shaderCompiles{ 0 };

	// Bump whenever a frame/GPU buffer grows.
	inline std::atomic<uint32_t> bufferReallocs{ 0 };

}

struct Hitch {
	uint64_t frame;
	double atSeconds;
	double ms;
};

struct RunInfo {
	std::string build, commit, driver, resolution, presentMode;
};


class FrameStats {

public:
	static constexpr double BudgetMs = 1000.0 / 60.0;  // 16.67 (60 FPS)
	static constexpr double HitchMs = 2.0 * BudgetMs;  // 33.3 (30 FPS)

	// Room for 10 minutes at 60 fps; longer runs still work, they just reallocate once.
	FrameStats() { frames.reserve(60 * 60 * 10); }

	// Returns true if the frame was a hitch.
	bool Record(double frameMs) { frames.push_back(frameMs); return frameMs > HitchMs; }

	bool Record(double frameMs, uint64_t frameIndex, double elapsedSeconds);

	void Reset();

	// Appends a row to path, writing the header first for new files.
	bool AppendCSV(const std::string& path, const std::string& runName, const RunInfo& info) const;

	bool WriteHitchesCSV(const std::string& path, const std::string& runName) const;

	uint32_t InGameCompiles() const { return BlueJay::Stats::shaderCompiles.load() - compilesAtStart; }
	uint32_t InGameReallocs() const { return BlueJay::Stats::bufferReallocs.load() - reallocsAtStart; }

	// Starts the measured run: drops the frames recorded so far and zeroes the
	// BlueJay::Stats counters, so the CSV row covers gameplay only (not load or warmup).
	void BeginMeasure();

private:
	std::vector<double> frames;
	std::vector<Hitch> hitches;
	uint32_t compilesAtStart = 0;
	uint32_t reallocsAtStart = 0;
};

#endif // FRAME_STATS_H