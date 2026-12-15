#include "../src/formats/BsVertexStream.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <cstring>
#include <stdexcept>
#include <vector>

static void putFloat(std::vector<std::uint8_t>& b, float f) {
    std::uint32_t x; std::memcpy(&x, &f, 4);
    for (int i=0;i<4;++i) b.push_back(static_cast<std::uint8_t>(x >> (i*8)));
}
int main() {
    BsVertexLayout l; l.vertexDataSize=6; l.position=true; l.vertex=true; l.uv=true; l.normals=true;
    std::vector<std::uint8_t> b;
    putFloat(b, 1.0f); putFloat(b, 2.0f); putFloat(b, 3.0f); putFloat(b, 0.0f);
    // half-float UV = (0.5, 1.0)
    b.insert(b.end(), {0x00,0x38,0x00,0x3c});
    b.insert(b.end(), {0,0,0,0}); // packed normal
    auto r=BsVertexStreamDecoder::decode(l,b,1);
    assert(r.strideBytes==24 && r.vertices.size()==1);
    assert(r.vertices[0].hasPosition && r.vertices[0].hasUv);
    assert(std::fabs(r.vertices[0].x-1.0f)<0.0001f);
    assert(std::fabs(r.vertices[0].v-1.0f)<0.0001f);
    bool threw=false; try { BsVertexStreamDecoder::decode(l,{0,1},1); } catch(const std::runtime_error&) { threw=true; }
    assert(threw);
    std::cout << "BSVertexStream fixture passed\n";
}
