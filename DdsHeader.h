#pragma once
#include <cstdint>
#include <string>

struct DdsHeader {
    std::uint32_t size = 0;
    std::uint32_t flags = 0;
    std::uint32_t height = 0;
    std::uint32_t width = 0;
    std::uint32_t pitchOrLinearSize = 0;
    std::uint32_t depth = 0;
    std::uint32_t mipMapCount = 0;
    std::uint32_t pixelFormatFlags = 0;
    std::string fourCC;
    std::uint32_t rgbBitCount = 0;
    std::uint32_t caps = 0;
    bool dx10Header = false;
};

class DdsHeaderReader {
public:
    static DdsHeader read(const std::string& path);
};
