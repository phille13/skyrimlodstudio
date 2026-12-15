#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace lod {
struct BsaEntry {
    std::string path;        // normalised: lower-case, '/' separators, e.g. "meshes/a/b.nif"
    std::uint32_t size = 0;  // stored size in the archive (flag bits removed)
    std::uint32_t offset = 0;
    bool compressed = false;
};

// Skyrim BSA reader: version 104 (Skyrim LE, zlib) and 105 (Skyrim SE/AE, LZ4 frame).
class BsaArchive {
public:
    static BsaArchive open(const std::string& path);   // throws std::runtime_error
    std::uint32_t version() const { return version_; }
    const std::string& path() const { return path_; }
    const std::vector<BsaEntry>& entries() const { return entries_; }
    std::vector<std::uint8_t> extract(const BsaEntry& entry) const;  // throws on corrupt data
private:
    std::string path_;
    std::uint32_t version_ = 0;
    std::uint32_t archiveFlags_ = 0;
    std::uint64_t fileSize_ = 0;
    std::vector<BsaEntry> entries_;
};

std::string normaliseVirtualPath(const std::string& p);
}
