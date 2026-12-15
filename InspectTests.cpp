#include "engine/Inspect.h"
#include "formats/DdsImage.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>

static void u32(std::ofstream& f, std::uint32_t v) { for (int i = 0; i < 4; ++i) f.put(static_cast<char>((v >> (8 * i)) & 255)); }

static void makeBc1(const std::filesystem::path& p) {
    std::ofstream f(p, std::ios::binary);
    f << "DDS "; u32(f, 124); u32(f, 0x1007); u32(f, 4); u32(f, 4); u32(f, 8); u32(f, 0); u32(f, 1);
    for (int i = 0; i < 11; ++i) u32(f, 0);
    u32(f, 32); u32(f, 4); f << "DXT1"; u32(f, 0); u32(f, 0); u32(f, 0); u32(f, 0); u32(f, 0);
    u32(f, 0x1000); u32(f, 0); u32(f, 0); u32(f, 0); u32(f, 0);
    // one block: c0 = pure red (0xF800), c1 = 0, all indices 0 -> every pixel red
    f.put(0x00); f.put(static_cast<char>(0xF8)); f.put(0); f.put(0); u32(f, 0);
}

int main() {
    const auto dir = std::filesystem::temp_directory_path();
    const auto dds = dir / "lodstudio_test.dds";
    makeBc1(dds);
    const auto img = DdsImageDecoder::decodeFirstMip(dds.string());
    assert(img.width == 4 && img.height == 4 && img.pixels.size() == 64);
    assert(img.pixels[0] == 255 && img.pixels[1] == 0 && img.pixels[2] == 0 && img.pixels[3] == 255);

    auto r = lod::inspectFile(dds.string());
    assert(r.ok && r.kind == "DDS" && r.text.find("4 x 4") != std::string::npos);
    std::filesystem::remove(dds);

    auto bad = lod::inspectFile((dir / "does_not_exist.nif").string());
    assert(!bad.ok && !bad.text.empty());
    auto unsupported = lod::inspectFile("readme.txt");
    assert(!unsupported.ok);

    // Truncated / garbage NIF must fail cleanly, not crash.
    const auto junk = dir / "lodstudio_junk.nif";
    { std::ofstream f(junk, std::ios::binary); f << "Gamebryo File Format, Version 20.2.0.7\n\x07"; }
    assert(!lod::inspectFile(junk.string()).ok);
    std::filesystem::remove(junk);
    // BSA: minimal valid v105 archive with one stored file
    {
        std::ofstream f(dir / "lodstudio_test.bsa", std::ios::binary);
        auto w32 = [&](std::uint32_t v) { u32(f, v); };
        f.write("BSA\0", 4); w32(105); w32(36); w32(3); w32(1); w32(1); w32(2); w32(6); w32(0);
        w32(0); w32(0); w32(1); w32(0); w32(36 + 24 + 6 + 2 + 16 + 6 - 6 + 6); w32(0);  // folder record (hash, count, pad, offset, pad)
        f.put(2); f.put('a'); f.put('\0');
        w32(0); w32(0); w32(4); w32(36 + 24 + 3 + 16 + 6);                              // file record
        f.write("b.x\0", 4); f.write("\0\0", 2);                                          // names (6 bytes declared)
        f.write("DATA", 4);
    }
    auto bsa = lod::inspectFile((dir / "lodstudio_test.bsa").string());
    assert(bsa.ok && bsa.kind == "BSA" && bsa.text.find("a/b.x") != std::string::npos);
    std::filesystem::remove(dir / "lodstudio_test.bsa");
    std::cout << "Inspect/DDS fixture passed\n";
}
