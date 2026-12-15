#include "../src/formats/BsVertexLayout.h"
#include <cassert>
#include <iostream>

int main() {
    // Descriptor encodes a four-byte-slot stride and position + UV + normal.
    const std::uint64_t attrs = (1ULL << 0) | (1ULL << 1) | (1ULL << 3); // vertex|uv|normal
    const std::uint64_t descriptor = (attrs << 44) | 6ULL;
    const auto layout = BsVertexLayoutDecoder::decode(descriptor);
    assert(layout.vertexDataSize == 6);
    assert(layout.position);
    assert(layout.uv);
    assert(layout.normals);
    assert(!layout.tangents);
    assert(layout.enabledAttributes().size() == 3);
    assert(layout.expectedStrideBytes() == 24);
    {   // skinned layout: 16 pos + 4 uv + 4 normal + 12 skin = 36 bytes
        const auto sk = BsVertexLayoutDecoder::decode((((1ULL<<0)|(1ULL<<1)|(1ULL<<3)|(1ULL<<6))<<44)|9ULL);
        assert(sk.skinned && sk.expectedStrideBytes() == 36);
        const auto uv2 = BsVertexLayoutDecoder::decode((((1ULL<<0)|(1ULL<<2))<<44)|5ULL);
        assert(uv2.uv2 && !uv2.uv && !uv2.normals && uv2.expectedStrideBytes() == 20);
    }
    std::cout << "BSVertexDesc layout fixture passed\n";
}
