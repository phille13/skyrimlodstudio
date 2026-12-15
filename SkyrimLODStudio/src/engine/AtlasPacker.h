#pragma once
#include <cstdint>
#include <vector>
#include <string>

struct AtlasItem { std::string id; std::uint32_t width=0, height=0; };
struct AtlasPlacement { std::string id; std::uint32_t x=0, y=0, width=0, height=0; };
struct AtlasResult {
    std::uint32_t width=0, height=0;
    std::vector<AtlasPlacement> placements;
    std::vector<std::string> rejected;
};

// Deterministic MaxRects-style best-short-side-fit packer. Coordinates include
// the requested gutter around each image; placements identify the inner image.
class AtlasPacker {
public:
    static AtlasResult pack(const std::vector<AtlasItem>& items,
                            std::uint32_t maxWidth, std::uint32_t maxHeight,
                            std::uint32_t padding=2, bool powerOfTwo=true);
};
