#include "BsaArchive.h"
#include "../core/BinaryReader.h"
#include "../core/Compression.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <stdexcept>

namespace lod {

std::string normaliseVirtualPath(const std::string& p) {
    std::string s = p;
    for (auto& c : s) {
        if (c == '\\') c = '/';
        else c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    while (!s.empty() && s.front() == '/') s.erase(s.begin());
    return s;
}

namespace {
constexpr std::uint32_t kFlagDirNames = 0x1, kFlagFileNames = 0x2, kFlagCompressed = 0x4, kFlagEmbedNames = 0x100;
constexpr std::uint32_t kMaxFolders = 1'000'000, kMaxFiles = 5'000'000;
constexpr std::size_t kMaxFileBytes = std::size_t(1) << 30;
}

BsaArchive BsaArchive::open(const std::string& path) {
    BinaryReader r{std::filesystem::path(path)};
    BsaArchive a; a.path_ = path; a.fileSize_ = r.size();
    if (r.readFixedString(4) != std::string("BSA\0", 4)) throw std::runtime_error("Not a BSA archive");
    a.version_ = r.readLE<std::uint32_t>();
    if (a.version_ != 104 && a.version_ != 105)
        throw std::runtime_error("Unsupported BSA version " + std::to_string(a.version_) + " (supported: 104, 105)");
    const auto folderOffset = r.readLE<std::uint32_t>();
    if (folderOffset != 36) throw std::runtime_error("Unexpected BSA folder record offset");
    a.archiveFlags_ = r.readLE<std::uint32_t>();
    const auto folderCount = r.readLE<std::uint32_t>();
    const auto fileCount = r.readLE<std::uint32_t>();
    const auto totalFolderNames = r.readLE<std::uint32_t>();
    const auto totalFileNames = r.readLE<std::uint32_t>();
    r.readLE<std::uint16_t>(); r.readLE<std::uint16_t>(); // file flags, padding
    if (folderCount > kMaxFolders || fileCount > kMaxFiles) throw std::runtime_error("Implausible BSA counts");
    if (!(a.archiveFlags_ & kFlagDirNames) || !(a.archiveFlags_ & kFlagFileNames))
        throw std::runtime_error("BSA without stored folder/file names is not supported");
    (void)totalFolderNames;
    if (totalFileNames > a.fileSize_) throw std::runtime_error("BSA file-name block exceeds archive size");

    struct Folder { std::uint32_t count; };
    std::vector<Folder> folders; folders.reserve(folderCount);
    const bool wide = a.version_ == 105;
    for (std::uint32_t i = 0; i < folderCount; ++i) {
        r.readLE<std::uint64_t>();                           // hash
        const auto count = r.readLE<std::uint32_t>();
        if (wide) { r.readLE<std::uint32_t>(); r.readLE<std::uint32_t>(); r.readLE<std::uint32_t>(); }  // pad, offset, pad
        else r.readLE<std::uint32_t>();                       // offset
        folders.push_back({count});
    }
    std::uint64_t total = 0;
    for (const auto& f : folders) total += f.count;
    if (total != fileCount) throw std::runtime_error("BSA folder file counts do not match header");

    const bool defaultCompressed = a.archiveFlags_ & kFlagCompressed;
    a.entries_.reserve(fileCount);
    std::vector<std::string> folderOfEntry;
    folderOfEntry.reserve(fileCount);
    for (const auto& f : folders) {
        const auto len = r.readLE<std::uint8_t>();
        std::string name = r.readFixedString(len);
        if (!name.empty() && name.back() == '\0') name.pop_back();
        for (std::uint32_t k = 0; k < f.count; ++k) {
            r.readLE<std::uint64_t>(); // hash
            const auto rawSize = r.readLE<std::uint32_t>();
            const auto offset = r.readLE<std::uint32_t>();
            BsaEntry e;
            e.size = rawSize & 0x3fffffffu;
            e.offset = offset;
            e.compressed = defaultCompressed != ((rawSize & 0x40000000u) != 0);
            if (static_cast<std::uint64_t>(e.offset) + e.size > a.fileSize_)
                throw std::runtime_error("BSA file record points outside the archive");
            a.entries_.push_back(e);
            folderOfEntry.push_back(name);
        }
    }
    const auto names = r.readBytes(totalFileNames);
    std::size_t pos = 0;
    for (std::size_t i = 0; i < a.entries_.size(); ++i) {
        const auto end = std::find(names.begin() + static_cast<std::ptrdiff_t>(pos), names.end(), std::uint8_t(0));
        if (end == names.end()) throw std::runtime_error("BSA file-name block is truncated");
        const std::string file(names.begin() + static_cast<std::ptrdiff_t>(pos), end);
        pos = static_cast<std::size_t>(end - names.begin()) + 1;
        a.entries_[i].path = normaliseVirtualPath(folderOfEntry[i] + "/" + file);
    }
    return a;
}

std::vector<std::uint8_t> BsaArchive::extract(const BsaEntry& e) const {
    BinaryReader r{std::filesystem::path(path_)};
    r.seek(e.offset);
    std::uint64_t remaining = e.size;
    if (archiveFlags_ & kFlagEmbedNames) {
        if (remaining < 1) throw std::runtime_error("BSA entry too small");
        const auto len = r.readLE<std::uint8_t>();
        if (remaining < 1u + len) throw std::runtime_error("BSA embedded name exceeds entry");
        r.readBytes(len); remaining -= 1u + len;
    }
    if (!e.compressed) return r.readBytes(static_cast<std::size_t>(remaining));
    if (remaining < 4) throw std::runtime_error("BSA compressed entry too small");
    const auto original = r.readLE<std::uint32_t>(); remaining -= 4;
    if (original > kMaxFileBytes) throw std::runtime_error("BSA entry too large");
    const auto packed = r.readBytes(static_cast<std::size_t>(remaining));
    auto out = version_ == 104 ? zlibInflate(packed.data(), packed.size(), original)
                               : lz4FrameDecode(packed.data(), packed.size(), original);
    if (out.size() != original) throw std::runtime_error("BSA entry decompressed to an unexpected size");
    return out;
}
}
