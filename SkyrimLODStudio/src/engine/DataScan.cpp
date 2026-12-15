#include "DataScan.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

namespace lod {
namespace {
std::string lowerExt(const fs::path& p) {
    std::string e = p.extension().string();
    std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return e;
}
std::string lowerName(const fs::path& p) {
    std::string e = p.filename().string();
    std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return e;
}
bool isCancelled(const std::atomic<bool>* c) { return c && c->load(); }

// Counts files with the given extension below `root`, tolerating unreadable folders.
std::size_t countRecursive(const fs::path& root, const std::string& ext, const std::atomic<bool>* cancel, bool& cancelled) {
    std::size_t n = 0;
    std::error_code ec;
    fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
    while (!ec && it != end) {
        if (isCancelled(cancel)) { cancelled = true; break; }
        std::error_code fe;
        if (it->is_regular_file(fe) && !fe && lowerExt(it->path()) == ext) ++n;
        it.increment(ec);
    }
    return n;
}
}

DataScanResult scanDataFolder(const std::string& dataPath, const std::atomic<bool>* cancel) {
    DataScanResult r;
    std::error_code ec;
    const fs::path data(dataPath);
    if (dataPath.empty() || !fs::is_directory(data, ec)) {
        r.error = "Data folder does not exist: " + dataPath;
        return r;
    }
    for (fs::directory_iterator it(data, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code fe;
        if (!it->is_regular_file(fe)) continue;
        const auto ext = lowerExt(it->path());
        if (ext == ".esp" || ext == ".esm" || ext == ".esl") {
            ++r.plugins; r.pluginNames.push_back(it->path().filename().string());
        } else if (ext == ".bsa") ++r.archives;
    }
    std::sort(r.pluginNames.begin(), r.pluginNames.end(), [](const std::string& a, const std::string& b) {
        return lowerName(a) < lowerName(b);
    });
    // Folder names are matched case-insensitively (Windows paths already are; Linux test trees may not be).
    for (fs::directory_iterator it(data, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code fe;
        if (!it->is_directory(fe)) continue;
        const auto name = lowerName(it->path());
        if (name == "meshes") r.looseMeshes += countRecursive(it->path(), ".nif", cancel, r.cancelled);
        else if (name == "textures") r.looseTextures += countRecursive(it->path(), ".dds", cancel, r.cancelled);
        if (r.cancelled) break;
    }
    return r;
}
}
