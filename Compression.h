#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace lod {
// All decoders are bounds-checked and throw std::runtime_error on malformed input.
// `maxOutput` caps the decoded size to protect against decompression bombs.
std::vector<std::uint8_t> zlibInflate(const std::uint8_t* data, std::size_t size, std::size_t maxOutput);
std::vector<std::uint8_t> lz4BlockDecode(const std::uint8_t* data, std::size_t size, std::size_t maxOutput);
// LZ4 frame format (what Skyrim SE BSA v105 uses). Checksums are not verified.
std::vector<std::uint8_t> lz4FrameDecode(const std::uint8_t* data, std::size_t size, std::size_t maxOutput);
}
