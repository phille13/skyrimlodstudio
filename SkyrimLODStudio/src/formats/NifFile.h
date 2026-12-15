#pragma once
#include "NifHeader.h"
#include <cstdint>
#include <string>
#include <vector>

struct NifBlock {
    std::uint32_t index = 0;
    std::uint16_t typeIndex = 0;
    std::string typeName;
    std::uint64_t fileOffset = 0;
    std::vector<std::uint8_t> payload;
};

struct NifFile {
    NifHeader header;
    std::vector<NifBlock> blocks;
    std::uint64_t fileSize = 0;
};

class NifFileReader {
public:
    // Structural reader: preserves every modern NIF block payload byte-for-byte.
    static NifFile read(const std::string& path);
};
