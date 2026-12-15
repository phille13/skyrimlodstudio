#include "BsVertexStream.h"
#include <cstring>
#include <limits>
#include <stdexcept>

namespace {
std::uint16_t u16(const std::vector<std::uint8_t>& b, std::size_t p) {
    return static_cast<std::uint16_t>(b[p]) |
           (static_cast<std::uint16_t>(b[p + 1]) << 8);
}
float f32(const std::vector<std::uint8_t>& b, std::size_t p) {
    std::uint32_t bits = static_cast<std::uint32_t>(b[p]) |
        (static_cast<std::uint32_t>(b[p + 1]) << 8) |
        (static_cast<std::uint32_t>(b[p + 2]) << 16) |
        (static_cast<std::uint32_t>(b[p + 3]) << 24);
    float out;
    std::memcpy(&out, &bits, sizeof(out));
    return out;
}
}

float BsVertexStreamDecoder::halfToFloat(std::uint16_t h) {
    const std::uint32_t sign = static_cast<std::uint32_t>(h & 0x8000) << 16;
    std::uint32_t exponent = (h >> 10) & 0x1f;
    std::uint32_t mantissa = h & 0x3ff;
    std::uint32_t bits;
    if (exponent == 0) {
        if (mantissa == 0) bits = sign;
        else {
            int e = -14;
            while ((mantissa & 0x400) == 0) { mantissa <<= 1; --e; }
            mantissa &= 0x3ff;
            bits = sign | (static_cast<std::uint32_t>(e + 127) << 23) | (mantissa << 13);
        }
    } else if (exponent == 31) {
        bits = sign | 0x7f800000u | (mantissa << 13);
    } else {
        bits = sign | ((exponent + 112) << 23) | (mantissa << 13);
    }
    float out;
    std::memcpy(&out, &bits, sizeof(out));
    return out;
}

BsVertexStreamResult BsVertexStreamDecoder::decode(const BsVertexLayout& layout,
        const std::vector<std::uint8_t>& bytes, std::uint32_t count) {
    BsVertexStreamResult result;
    result.strideBytes = static_cast<std::uint32_t>(layout.vertexDataSize) * 4;
    result.vertexCount = count;
    if (result.strideBytes == 0 && count != 0)
        throw std::runtime_error("BSVertexDesc declares a zero-byte vertex stride");
    if (count && result.strideBytes > std::numeric_limits<std::size_t>::max() / count)
        throw std::runtime_error("Vertex stream size overflows this platform");
    const std::size_t required = static_cast<std::size_t>(result.strideBytes) * count;
    if (bytes.size() < required)
        throw std::runtime_error("Vertex stream is truncated: expected " + std::to_string(required) + " bytes, got " + std::to_string(bytes.size()));

    std::uint32_t offset = 0;
    auto add = [&](const char* name, std::uint32_t size) {
        if (size == 0) return;
        if (offset > result.strideBytes || size > result.strideBytes - offset)
            throw std::runtime_error(std::string("BSVertexDesc stride is too small for ") + name);
        result.attributes.push_back({name, offset, size});
        offset += size;
    };
    if (layout.position || layout.vertex) add("Position", 16);
    if (layout.uv) add("UV", 4);
    if (layout.uv2) add("UV2", 4);
    if (layout.normals) add("Normal", 4);
    if (layout.tangents) add("Tangent", 4);
    if (layout.vertexColors) add("VertexColor", 4);
    if (layout.skinned) { add("SkinWeights", 8); add("SkinIndices", 4); }
    if (layout.landData) add("LandData", 4);
    if (layout.eyeData) add("EyeData", 4);
    if (offset > result.strideBytes)
        throw std::runtime_error("Decoded attribute layout exceeds declared vertex stride");

    result.vertices.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::size_t base = static_cast<std::size_t>(i) * result.strideBytes;
        BsDecodedVertex v;
        if (layout.position || layout.vertex) {
            v.x = f32(bytes, base); v.y = f32(bytes, base + 4); v.z = f32(bytes, base + 8);
            v.hasPosition = true;
        }
        if (layout.uv) {
            const std::size_t p = base + ((layout.position || layout.vertex) ? 16 : 0);
            v.u = halfToFloat(u16(bytes, p)); v.v = halfToFloat(u16(bytes, p + 2));
            v.hasUv = true;
        }
        result.vertices.push_back(v);
    }
    return result;
}
