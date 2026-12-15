#include "core/Compression.h"
#include "TestVectors.h"
#include <cassert>
#include <iostream>
#include <stdexcept>
#include <string>

static std::uint64_t fnv(const std::vector<std::uint8_t>& b) {
    std::uint64_t h = 0xcbf29ce484222325ULL;
    for (auto x : b) { h ^= x; h *= 0x100000001b3ULL; }
    return h;
}

int main() {
    for (const Vec* v : {&v_z_fixed, &v_z_dyn, &v_z_big, &v_z_stored}) {
        auto out = lod::zlibInflate(v->data, v->size, v->plainSize);
        assert(out.size() == v->plainSize && fnv(out) == v->fnv);
    }
    for (const Vec* v : {&v_l_small, &v_l_multi, &v_l_dep, &v_l_rand}) {
        auto out = lod::lz4FrameDecode(v->data, v->size, v->plainSize);
        assert(out.size() == v->plainSize && fnv(out) == v->fnv);
    }
    // Hand-assembled reference blocks (independent of the generator script):
    // literals "abcd", match offset 4 len 8, then literals "xy"
    const std::uint8_t b1[] = {0x44, 'a','b','c','d', 0x04,0x00, 0x20, 'x','y'};
    auto o1 = lod::lz4BlockDecode(b1, sizeof b1, 100);
    assert(std::string(o1.begin(), o1.end()) == "abcdabcdabcdxy");
    // overlapping match: literal "a", offset 1, length 4+6=10  -> 11 x 'a' then literal 'z'
    const std::uint8_t b2[] = {0x16, 'a', 0x01,0x00, 0x10, 'z'};
    auto o2 = lod::lz4BlockDecode(b2, sizeof b2, 100);
    assert(std::string(o2.begin(), o2.end()) == "aaaaaaaaaaaz");
    // output cap
    bool capped = false; try { lod::lz4BlockDecode(b1, sizeof b1, 5); } catch (const std::runtime_error&) { capped = true; }
    assert(capped);
    // corrupted input must throw, never crash
    for (std::size_t cut : {std::size_t(1), std::size_t(5), v_z_dyn.size / 2}) {
        bool t = false; try { lod::zlibInflate(v_z_dyn.data, cut, 100000); } catch (const std::runtime_error&) { t = true; }
        assert(t);
    }
    for (std::size_t cut : {std::size_t(3), std::size_t(12), v_l_multi.size / 2}) {
        bool t = false; try { lod::lz4FrameDecode(v_l_multi.data, cut, 100000); } catch (const std::runtime_error&) { t = true; }
        assert(t);
    }
    std::cout << "Compression fixture passed\n";
}
