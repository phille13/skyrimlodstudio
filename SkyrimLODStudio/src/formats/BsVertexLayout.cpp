#include "BsVertexLayout.h"

std::uint32_t BsVertexLayout::expectedStrideBytes() const {
    // Bethesda's packed stream counts 4-byte component slots. Position
    // occupies three slots plus a fourth packed/unused slot.
    std::uint32_t slots = 0;
    if (position || vertex) slots += 4;
    if (uv) slots += 1;
    if (uv2) slots += 1;
    if (normals) slots += 1;
    if (tangents) slots += 1;
    if (vertexColors) slots += 1;
    if (skinned) slots += 3; // 4 half-float weights + 4 byte bone indices
    if (landData) slots += 1;
    if (eyeData) slots += 1;
    return slots * 4;
}

std::vector<std::string> BsVertexLayout::enabledAttributes() const {
    std::vector<std::string> result;
    if (position || vertex) result.emplace_back("Position");
    if (uv) result.emplace_back("UV");
    if (uv2) result.emplace_back("UV2");
    if (normals) result.emplace_back("Normal");
    if (tangents) result.emplace_back("Tangent");
    if (vertexColors) result.emplace_back("Vertex colours");
    if (skinned) result.emplace_back("Skin weights/indices");
    if (landData) result.emplace_back("Land data");
    if (eyeData) result.emplace_back("Eye data");
    if (fullPrecision) result.emplace_back("Full-precision UV");
    return result;
}

BsVertexLayout BsVertexLayoutDecoder::decode(std::uint64_t descriptor) {
    BsVertexLayout out;
    out.rawDescriptor = descriptor;
    out.vertexDataSize = static_cast<std::uint8_t>(descriptor & 0x0f);

    // BSVertexDesc attribute bits as used by Skyrim SE stream layouts.
    // These are retained as explicit masks so later game-version profiles
    // can vary without changing the geometry representation.
    // nifly/Bethesda VertexFlags (descriptor bits 44..54).
    const std::uint64_t attributes = (descriptor >> 44) & 0x7ffULL;
    out.vertex       = (attributes & (1ULL << 0)) != 0;
    out.uv           = (attributes & (1ULL << 1)) != 0;
    out.uv2          = (attributes & (1ULL << 2)) != 0;
    out.normals      = (attributes & (1ULL << 3)) != 0;
    out.tangents     = (attributes & (1ULL << 4)) != 0;
    out.vertexColors = (attributes & (1ULL << 5)) != 0;
    out.skinned      = (attributes & (1ULL << 6)) != 0;
    out.landData     = (attributes & (1ULL << 7)) != 0;
    out.eyeData      = (attributes & (1ULL << 8)) != 0;
    out.instance     = (attributes & (1ULL << 9)) != 0;
    out.fullPrecision= (attributes & (1ULL << 10)) != 0;
    out.position = out.vertex;
    return out;
}
