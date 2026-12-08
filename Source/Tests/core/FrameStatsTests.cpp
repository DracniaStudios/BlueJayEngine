#include <Core/FrameStats.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++g_failures;
    }
}

std::vector<std::string> ReadLines(const std::filesystem::path& path) {
    std::vector<std::string> lines;
    std::ifstream in(path);
    for (std::string line; std::getline(in, line);) { lines.push_back(line); }
    return lines;
}

void HitchTests() {
    FrameStats stats;
    Check(!stats.Record(FrameStats::BudgetMs), "a frame on budget is not a hitch");
    Check(!stats.Record(FrameStats::HitchMs), "a frame at exactly 2x budget is not a hitch");
    Check(stats.Record(FrameStats::HitchMs + 0.1), "a frame over 2x budget is a hitch");
}

void MeasuredRunTests() {
    namespace Stats = BlueJay::Stats;

    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "bluejay_frame_stats_test.csv";
    std::filesystem::remove(path);

    FrameStats stats;
    const RunInfo info{ "Debug", "abc1234", "vulkan", "640x320", "vsync" };

    // Load and warmup: a long frame, pipelines compiled, buffers allocated.
    stats.Record(500.0);
    Stats::shaderCompiles = 7;
    Stats::bufferReallocs = 3;

    stats.BeginMeasure();
    Check(Stats::shaderCompiles == 0 && Stats::bufferReallocs == 0, "BeginMeasure zeroes the counters");
    Check(!stats.AppendCSV(path.string(), "empty", info), "BeginMeasure drops the frames recorded before it");
    Check(!std::filesystem::exists(path), "no file is written when there are no frames");

    // Gameplay: three frames (two over budget, one of them a hitch) and two buffer reallocs.
    stats.Record(10.0);
    stats.Record(20.0);
    stats.Record(40.0);
    Stats::bufferReallocs = 2;

    Check(stats.AppendCSV(path.string(), "first", info), "AppendCSV writes a row");
    Check(stats.AppendCSV(path.string(), "second", info), "AppendCSV appends to an existing file");

    const std::vector<std::string> lines = ReadLines(path);
    Check(lines.size() == 3, "one header, then one row per call");
    if (lines.size() == 3) {
        Check(lines[0].starts_with("run,frames,avg_ms,"), "the header comes first");
        Check(lines[0].ends_with(",over_16_67,over_33_3,shader_compiles,buffer_reallocs,build,commit,driver,resolution,present_mode"),
              "the header ends with the over-budget, counter and run info columns");
        Check(lines[1].starts_with("first,3,"), "the row holds the run name and the measured frame count");
        Check(lines[1].ends_with(",2,1,0,2,Debug,abc1234,vulkan,640x320,vsync"),
              "over 16.67, over 33.3, shader compiles, buffer reallocs, run info");
        Check(lines[2].starts_with("second,3,"), "the second row is not preceded by another header");
    }

    std::filesystem::remove(path);
    Stats::bufferReallocs = 0;
}

}  // namespace

int main() {
    HitchTests();
    MeasuredRunTests();
    return g_failures == 0 ? 0 : 1;
}
