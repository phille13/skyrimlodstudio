#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct BsVertexLayout {
    std::uint64_t rawDescriptor = 0;
    std::uint8_t vertexDataSize = 0;
    bool position = false;
    bool uv = false;
    bool uv2 = false;
    bool normals = false;
    bool tangents = false;
    bool vertexColors = false;
    bool skinned = false;
    bool landData = false;
    bool eyeData = false;
    bool instance = false;
    bool fullPrecision = false;
    bool vertex = false;

    std::uint32_t expectedStrideBytes() const;
    std::vector<std::string> enabledAttributes() const;
};

class BsVertexLayoutDecoder {
public:
    // Skyrim SE's BSVertexDesc stores the stream stride in its low nibble
    // and vertex attribute flags in the upper descriptor bits.
    static BsVertexLayout decode(std::uint64_t descriptor);
};
