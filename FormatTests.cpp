#include "../src/formats/NifFile.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {
void u16(std::ofstream& f, std::uint16_t v) {
    f.put(static_cast<char>(v & 255)); f.put(static_cast<char>((v >> 8) & 255));
}
void u32(std::ofstream& f, std::uint32_t v) {
    for (int i=0;i<4;++i) f.put(static_cast<char>((v >> (8*i)) & 255));
}
void str(std::ofstream& f, const std::string& s) {
    u32(f, static_cast<std::uint32_t>(s.size()));
    f.write(s.data(), static_cast<std::streamsize>(s.size()));
}
void sstr(std::ofstream& f, const std::string& s) {
    f.put(static_cast<char>(s.size())); f.write(s.data(), static_cast<std::streamsize>(s.size()));
}
void makeFixture(const std::filesystem::path& path) {
    std::ofstream f(path, std::ios::binary);
    f << "Gamebryo File Format, Version 20.2.0.7\n";
    u32(f, 0x14020007); // version
    f.put(1); u32(f, 12); u32(f, 2); u32(f, 100);
    sstr(f, "tester"); sstr(f, ""); sstr(f, "export");
    u16(f, 1); str(f, "NiNode");
    u16(f, 0); u16(f, 0);
    u32(f, 3); u32(f, 2);
    u32(f, 1); u32(f, 16); str(f, "fixture"); u32(f, 0); // strings, groups=0
    f.put(1); f.put(2); f.put(3); f.put(4); f.put(5);
}
}
int main() {
    const auto path = std::filesystem::temp_directory_path() / "skyrim_lodstudio_nif_fixture.nif";
    makeFixture(path);
    const auto nif = NifFileReader::read(path.string());
    assert(nif.header.userVersion2 == 100 && nif.header.author == "tester" && nif.header.exportScript == "export");
    assert(nif.header.strings.size() == 1 && nif.header.groupCount == 0);
    assert(nif.blocks.size() == 2);
    assert(nif.blocks[0].typeName == "NiNode");
    assert(nif.blocks[0].payload.size() == 3 && nif.blocks[0].payload[2] == 3);
    assert(nif.blocks[1].payload.size() == 2 && nif.blocks[1].payload[0] == 4);
    std::filesystem::remove(path);
    std::cout << "NIF block directory fixture passed\n";
}
