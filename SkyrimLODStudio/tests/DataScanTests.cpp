#include "engine/DataScan.h"
#include <atomic>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
static void touch(const fs::path& p) { fs::create_directories(p.parent_path()); std::ofstream(p) << "x"; }
int main() {
    const auto root = fs::temp_directory_path() / "lodstudio_scan_test" / "Data";
    fs::remove_all(root.parent_path());
    touch(root / "Skyrim.esm"); touch(root / "Mod.ESP"); touch(root / "Light.esl");
    touch(root / "Skyrim - Meshes0.bsa"); touch(root / "readme.txt");
    touch(root / "meshes" / "a" / "one.nif"); touch(root / "Meshes" / "b" / "two.NIF");
    touch(root / "textures" / "t" / "x.dds"); touch(root / "textures" / "t" / "y.png");
    auto r = lod::scanDataFolder(root.string());
    assert(r.error.empty() && r.plugins == 3 && r.archives == 1);
    assert(r.looseMeshes >= 1 && r.looseTextures == 1);
    assert(r.pluginNames.size() == 3);
    assert(!lod::scanDataFolder((root / "nope").string()).error.empty());
    assert(!lod::scanDataFolder("").error.empty());
    std::atomic<bool> stop{true};
    assert(lod::scanDataFolder(root.string(), &stop).cancelled);
    fs::remove_all(root.parent_path());
    std::cout << "DataScan fixture passed\n";
}
