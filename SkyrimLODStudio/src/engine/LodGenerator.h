#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace lod {

struct LodGenOptions {
    std::string gamePath;
    std::string dataPath;
    std::string outputPath;
    std::string worldspace = "tamriel";
    std::uint32_t atlasMaxSize = 2048;
    float simplifyCellSize = 16.0f;
    bool generateObjectLod = true;
    bool generateBillboards = true;
};

struct LodGenResult {
    bool ok = false;
    std::size_t archivesMounted = 0;
    std::size_t texturesPacked = 0;
    std::size_t meshesProcessed = 0;
    std::size_t trianglesWritten = 0;
    std::vector<std::string> writtenFiles;
    std::string error;
};

using LogCallback = std::function<void(const std::string&)>;

// Runs the independent LOD generation pipeline and writes isolated output files.
LodGenResult runLodGeneration(const LodGenOptions& opts,
                              const LogCallback& onLog = nullptr,
                              const std::atomic<bool>* cancel = nullptr);

} // namespace lod
