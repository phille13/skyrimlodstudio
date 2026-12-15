#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct NifHeader {
    std::string headerLine;
    std::uint32_t version = 0;
    std::uint8_t endian = 0;
    std::uint32_t userVersion = 0;
    std::uint32_t blockCount = 0;
    std::uint32_t userVersion2 = 0;   // Bethesda stream version (83 = LE, 100 = SE)
    std::string author;
    std::string processScript;
    std::string exportScript;
    std::uint16_t blockTypeCount = 0;
    std::vector<std::string> blockTypes;
    std::vector<std::uint16_t> blockTypeIndices;
    std::vector<std::uint32_t> blockSizes;
    std::uint32_t stringCount = 0;
    std::uint32_t maxStringLength = 0;
    std::vector<std::string> strings;
    std::uint32_t groupCount = 0;
    std::vector<std::uint32_t> groups;
    std::uint64_t headerBytes = 0;
};

class NifHeaderReader {
public:
    static NifHeader read(const std::string& path);
};
