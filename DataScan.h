#pragma once
#include <atomic>
#include <cstddef>
#include <string>
#include <vector>

namespace lod {
struct DataScanResult {
    std::size_t plugins = 0;        // .esp/.esm/.esl directly in Data
    std::size_t archives = 0;       // .bsa directly in Data
    std::size_t looseMeshes = 0;    // .nif under Data/meshes
    std::size_t looseTextures = 0;  // .dds under Data/textures
    std::vector<std::string> pluginNames;
    bool cancelled = false;
    std::string error;              // non-empty when the folder cannot be scanned
};
// Read-only survey of a Skyrim Data folder. Never modifies anything.
DataScanResult scanDataFolder(const std::string& dataPath, const std::atomic<bool>* cancel = nullptr);
}
