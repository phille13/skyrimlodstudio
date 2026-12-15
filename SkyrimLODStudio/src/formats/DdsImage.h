#pragma once
#include "DdsHeader.h"
#include <cstdint>
#include <string>
#include <vector>

struct RgbaImage {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<std::uint8_t> pixels; // RGBA8, row-major
};

class DdsImageDecoder {
public:
    // First-mip decoder for BC1/DXT1 and BC3/DXT5.
    // Other DDS formats are rejected explicitly rather than misread.
    static RgbaImage decodeFirstMip(const std::string& path);
};
