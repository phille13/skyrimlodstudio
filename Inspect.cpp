#include "Inspect.h"
#include "../formats/BsaArchive.h"
#include "../formats/DdsHeader.h"
#include "../formats/NifFile.h"
#include <algorithm>
#include <cctype>
#include <exception>
#include <filesystem>
#include <map>
#include <sstream>

namespace lod {

std::string nifVersionString(unsigned v) {
    std::ostringstream o;
    o << ((v >> 24) & 255) << '.' << ((v >> 16) & 255) << '.' << ((v >> 8) & 255) << '.' << (v & 255);
    return o.str();
}

namespace {
const char* gameFor(unsigned bsVersion) {
    if (bsVersion == 100) return "Skyrim Special Edition";
    if (bsVersion == 83) return "Skyrim (LE) / Fallout 3 era";
    if (bsVersion >= 130) return "Fallout 4 / newer";
    if (bsVersion == 0) return "not a Bethesda stream";
    return "other Bethesda title";
}

InspectReport inspectNif(const std::string& path) {
    const auto nif = NifFileReader::read(path);
    const auto& h = nif.header;
    std::ostringstream o;
    o << "NIF file\n";
    o << "  Header          : " << h.headerLine << "\n";
    o << "  Version         : " << nifVersionString(h.version) << "\n";
    o << "  Stream version  : " << h.userVersion2 << "  (" << gameFor(h.userVersion2) << ")\n";
    o << "  User version    : " << h.userVersion << "\n";
    if (!h.author.empty())       o << "  Author          : " << h.author << "\n";
    if (!h.exportScript.empty()) o << "  Export script   : " << h.exportScript << "\n";
    o << "  File size       : " << nif.fileSize << " bytes\n";
    o << "  Header size     : " << h.headerBytes << " bytes\n";
    o << "  Blocks          : " << nif.blocks.size() << "\n";
    o << "  String table    : " << h.strings.size() << " entries\n\n";

    std::map<std::string, std::pair<unsigned, std::uint64_t>> hist;
    for (const auto& b : nif.blocks) {
        auto& e = hist[b.typeName]; ++e.first; e.second += b.payload.size();
    }
    o << "Block types\n";
    std::vector<std::pair<std::string, std::pair<unsigned, std::uint64_t>>> rows(hist.begin(), hist.end());
    std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.second.second > b.second.second; });
    for (const auto& [name, e] : rows)
        o << "  " << name << "  x" << e.first << "  (" << e.second << " bytes)\n";

    o << "\nStrings\n";
    const std::size_t maxStrings = 60;
    for (std::size_t i = 0; i < std::min(h.strings.size(), maxStrings); ++i)
        o << "  [" << i << "] " << h.strings[i] << "\n";
    if (h.strings.size() > maxStrings) o << "  ... " << (h.strings.size() - maxStrings) << " more\n";

    o << "\nBlock directory\n";
    const std::size_t maxBlocks = 200;
    for (std::size_t i = 0; i < std::min(nif.blocks.size(), maxBlocks); ++i)
        o << "  #" << nif.blocks[i].index << "  " << nif.blocks[i].typeName << "  @" << nif.blocks[i].fileOffset
          << "  " << nif.blocks[i].payload.size() << " bytes\n";
    if (nif.blocks.size() > maxBlocks) o << "  ... " << (nif.blocks.size() - maxBlocks) << " more\n";

    o << "\nNote: this is a structural reader. Block contents are preserved but not yet interpreted.\n";
    return {true, "NIF", o.str()};
}

InspectReport inspectBsa(const std::string& path) {
    const auto a = BsaArchive::open(path);
    std::ostringstream o;
    std::uint64_t bytes = 0; std::size_t packed = 0;
    std::map<std::string, std::size_t> top;
    for (const auto& e : a.entries()) {
        bytes += e.size; if (e.compressed) ++packed;
        top[e.path.substr(0, e.path.find('/'))]++;
    }
    o << "BSA archive\n";
    o << "  Version         : " << a.version() << (a.version() == 105 ? "  (Skyrim SE/AE, LZ4)" : "  (Skyrim LE, zlib)") << "\n";
    o << "  Files           : " << a.entries().size() << "  (" << packed << " compressed)\n";
    o << "  Stored size     : " << bytes << " bytes\n\nTop-level folders\n";
    for (const auto& [name, n] : top) o << "  " << name << "  x" << n << "\n";
    o << "\nFiles\n";
    const std::size_t maxFiles = 300;
    for (std::size_t i = 0; i < std::min(a.entries().size(), maxFiles); ++i)
        o << "  " << a.entries()[i].path << "  " << a.entries()[i].size << " bytes" << (a.entries()[i].compressed ? "  [packed]" : "") << "\n";
    if (a.entries().size() > maxFiles) o << "  ... " << (a.entries().size() - maxFiles) << " more\n";
    return {true, "BSA", o.str()};
}

InspectReport inspectDds(const std::string& path) {
    const auto h = DdsHeaderReader::read(path);
    std::ostringstream o;
    o << "DDS texture\n";
    o << "  Size            : " << h.width << " x " << h.height << "\n";
    o << "  Mip levels      : " << (h.mipMapCount ? h.mipMapCount : 1) << "\n";
    o << "  Pixel format    : " << (h.fourCC.empty() || h.fourCC[0] == '\0' ? std::string("uncompressed/legacy") : h.fourCC) << "\n";
    o << "  DX10 header     : " << (h.dx10Header ? "yes" : "no") << "\n";
    const bool supported = (h.fourCC == "DXT1" || h.fourCC == "DXT5" || h.dx10Header);
    o << "  Preview         : " << (supported ? "available for BC1/BC3" : "not available for this format yet") << "\n";
    return {true, "DDS", o.str()};
}
}

InspectReport inspectFile(const std::string& path) {
    try {
        std::string ext = std::filesystem::path(path).extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (ext == ".nif") return inspectNif(path);
        if (ext == ".dds") return inspectDds(path);
        if (ext == ".bsa") return inspectBsa(path);
        return {false, "", "Unsupported file type '" + ext + "'. Choose a .nif, .dds or .bsa file."};
    } catch (const std::exception& e) {
        return {false, "", std::string("Could not read file: ") + e.what()};
    }
}
}
