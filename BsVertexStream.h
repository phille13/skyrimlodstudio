#pragma once
#include "BsVertexLayout.h"
#include <cstdint>
#include <string>
#include <vector>

struct BsVertexAttributeRange {
    std::string name;
    std::uint32_t offset = 0;
    std::uint32_t size = 0;
};

struct BsDecodedVertex {
    float x = 0, y = 0, z = 0;
    float u = 0, v = 0;
    bool hasPosition = false;
    bool hasUv = false;
};

struct BsVertexStreamResult {
    std::uint32_t strideBytes = 0;
    std::uint32_t vertexCount = 0;
    std::vector<BsVertexAttributeRange> attributes;
    std::vector<BsDecodedVertex> vertices;
};

class BsVertexStreamDecoder {
public:
    // Decodes the common Skyrim SE interleaved layout: float3 position in
    // the 16-byte vertex slot and half-float2 UV in the following 4-byte slot.
    // Other channels are exposed as byte ranges, not misinterpreted.
    static BsVertexStreamResult decode(const BsVertexLayout& layout,
                                       const std::vector<std::uint8_t>& bytes,
                                       std::uint32_t vertexCount);
    static float halfToFloat(std::uint16_t value);
};
