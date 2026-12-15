#include "DdsHeader.h"
#include "../core/BinaryReader.h"
#include <filesystem>
#include <stdexcept>

DdsHeader DdsHeaderReader::read(const std::string& path) {
    BinaryReader r{std::filesystem::path(path)};
    if (r.readFixedString(4) != "DDS ")
        throw std::runtime_error("Not a DDS file");

    DdsHeader h;
    h.size = r.readLE<std::uint32_t>();
    if (h.size != 124) throw std::runtime_error("Invalid DDS header size");

    h.flags = r.readLE<std::uint32_t>();
    h.height = r.readLE<std::uint32_t>();
    h.width = r.readLE<std::uint32_t>();
    h.pitchOrLinearSize = r.readLE<std::uint32_t>();
    h.depth = r.readLE<std::uint32_t>();
    h.mipMapCount = r.readLE<std::uint32_t>();

    // Reserved1[11]
    for (int i = 0; i < 11; ++i) r.readLE<std::uint32_t>();

    // DDS_PIXELFORMAT (32 bytes)
    const auto pixelFormatSize = r.readLE<std::uint32_t>();
    if (pixelFormatSize != 32) throw std::runtime_error("Invalid DDS pixel format size");
    h.pixelFormatFlags = r.readLE<std::uint32_t>();
    h.fourCC = r.readFixedString(4);
    h.rgbBitCount = r.readLE<std::uint32_t>();
    r.readLE<std::uint32_t>(); // R mask
    r.readLE<std::uint32_t>(); // G mask
    r.readLE<std::uint32_t>(); // B mask
    r.readLE<std::uint32_t>(); // A mask

    h.caps = r.readLE<std::uint32_t>();
    r.readLE<std::uint32_t>(); // caps2
    r.readLE<std::uint32_t>(); // caps3
    r.readLE<std::uint32_t>(); // caps4
    r.readLE<std::uint32_t>(); // reserved2

    h.dx10Header = (h.fourCC == "DX10");
    if (h.width == 0 || h.height == 0)
        throw std::runtime_error("DDS has zero dimensions");
    if (h.width > 65536 || h.height > 65536)
        throw std::runtime_error("DDS dimensions exceed safety limit");
    return h;
}
