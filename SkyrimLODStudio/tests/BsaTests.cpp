#include "engine/VirtualFileSystem.h"
#include "TestVectors.h"
#include <algorithm>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace fs = std::filesystem;
using Bytes = std::vector<std::uint8_t>;

namespace {
struct F { std::string folder, name; Bytes stored; bool toggleCompression; };
void p32(Bytes& b, std::uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>(v >> (8 * i))); }
void p64(Bytes& b, std::uint64_t v) { p32(b, static_cast<std::uint32_t>(v)); p32(b, static_cast<std::uint32_t>(v >> 32)); }
void pstr(Bytes& b, const std::string& s) { b.insert(b.end(), s.begin(), s.end()); }

// Builds a BSA the way the Skyrim tools lay it out. `stored` is the exact on-disk file body.
Bytes buildBsa(std::uint32_t version, std::uint32_t flags, const std::vector<F>& files) {
    std::vector<std::string> folders;
    for (const auto& f : files) if (std::find(folders.begin(), folders.end(), f.folder) == folders.end()) folders.push_back(f.folder);
    const std::size_t recSize = version == 105 ? 24 : 16;
    std::uint32_t totalFolderNames = 0, totalFileNames = 0;
    std::size_t blocks = 0;
    for (const auto& d : folders) {
        totalFolderNames += static_cast<std::uint32_t>(d.size() + 1);
        blocks += 1 + d.size() + 1;
        for (const auto& f : files) if (f.folder == d) { blocks += 16; totalFileNames += static_cast<std::uint32_t>(f.name.size() + 1); }
    }
    std::size_t dataPos = 36 + folders.size() * recSize + blocks + totalFileNames;
    Bytes out; pstr(out, std::string("BSA\0", 4));
    p32(out, version); p32(out, 36); p32(out, flags); p32(out, static_cast<std::uint32_t>(folders.size()));
    p32(out, static_cast<std::uint32_t>(files.size())); p32(out, totalFolderNames); p32(out, totalFileNames); p32(out, 0);
    std::size_t blockPos = 36 + folders.size() * recSize;
    for (const auto& d : folders) {
        std::uint32_t count = 0; for (const auto& f : files) if (f.folder == d) ++count;
        p64(out, 0); p32(out, count);
        if (version == 105) { p32(out, 0); p32(out, static_cast<std::uint32_t>(blockPos + totalFileNames)); p32(out, 0); }
        else p32(out, static_cast<std::uint32_t>(blockPos + totalFileNames));
        blockPos += 1 + d.size() + 1 + count * 16;
    }
    std::size_t pos = dataPos; Bytes data;
    for (const auto& d : folders) {
        out.push_back(static_cast<std::uint8_t>(d.size() + 1)); pstr(out, d); out.push_back(0);
        for (const auto& f : files) if (f.folder == d) {
            Bytes body = f.stored;
            if (flags & 0x100) { const std::string full = f.folder + "\\" + f.name; Bytes pre; pre.push_back(static_cast<std::uint8_t>(full.size())); pstr(pre, full); body.insert(body.begin(), pre.begin(), pre.end()); }
            p64(out, 0); p32(out, static_cast<std::uint32_t>(body.size()) | (f.toggleCompression ? 0x40000000u : 0u));
            p32(out, static_cast<std::uint32_t>(pos));
            pos += body.size(); data.insert(data.end(), body.begin(), body.end());
        }
    }
    for (const auto& f : files) { pstr(out, f.name); out.push_back(0); }
    out.insert(out.end(), data.begin(), data.end());
    return out;
}
Bytes packed(const Vec& v) { Bytes b; p32(b, static_cast<std::uint32_t>(v.plainSize)); b.insert(b.end(), v.data, v.data + v.size); return b; }
void write(const fs::path& p, const Bytes& b) { fs::create_directories(p.parent_path()); std::ofstream f(p, std::ios::binary); f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size())); }
std::uint64_t fnv(const Bytes& b) { std::uint64_t h = 0xcbf29ce484222325ULL; for (auto x : b) { h ^= x; h *= 0x100000001b3ULL; } return h; }
Bytes text(const std::string& s) { return Bytes(s.begin(), s.end()); }
template <class Fn> bool throws(Fn f) { try { f(); } catch (const std::exception&) { return true; } return false; }
}

int main() {
    const auto dir = fs::temp_directory_path() / "lodstudio_bsa_test";
    fs::remove_all(dir); fs::create_directories(dir);
    constexpr std::uint32_t names = 0x3;  // dir + file names

    // --- SSE (v105): uncompressed default, one file toggled to compressed (LZ4 frame)
    write(dir / "sse.bsa", buildBsa(105, names, {
        {"meshes\\arch", "plain.nif", text("PLAINDATA"), false},
        {"meshes\\arch", "packed.nif", packed(v_l_small), true},
        {"textures", "t.dds", text("DDSDATA"), false}}));
    auto sse = lod::BsaArchive::open((dir / "sse.bsa").string());
    assert(sse.version() == 105 && sse.entries().size() == 3);
    assert(sse.entries()[0].path == "meshes/arch/plain.nif" && !sse.entries()[0].compressed);
    assert(sse.entries()[1].compressed && sse.entries()[2].path == "textures/t.dds");
    assert(sse.extract(sse.entries()[0]) == text("PLAINDATA"));
    assert(fnv(sse.extract(sse.entries()[1])) == v_l_small.fnv);
    assert(sse.extract(sse.entries()[2]) == text("DDSDATA"));

    // --- LE (v104): compressed by default (zlib), embedded names, one file toggled to stored
    write(dir / "le.bsa", buildBsa(104, names | 0x4 | 0x100, {
        {"scripts", "a.pex", packed(v_z_dyn), false},
        {"scripts", "b.pex", text("STORED"), true}}));
    auto le = lod::BsaArchive::open((dir / "le.bsa").string());
    assert(le.version() == 104 && le.entries()[0].compressed && !le.entries()[1].compressed);
    assert(fnv(le.extract(le.entries()[0])) == v_z_dyn.fnv);
    assert(le.extract(le.entries()[1]) == text("STORED"));

    // --- malformed archives fail cleanly
    { auto b = buildBsa(105, names, {{"a", "b.nif", text("x"), false}}); b[0] = 'X'; write(dir / "badmagic.bsa", b);
      assert(throws([&] { lod::BsaArchive::open((dir / "badmagic.bsa").string()); })); }
    { auto b = buildBsa(103, names, {{"a", "b.nif", text("x"), false}}); write(dir / "v103.bsa", b);
      assert(throws([&] { lod::BsaArchive::open((dir / "v103.bsa").string()); })); }
    { auto b = buildBsa(105, names, {{"a", "b.nif", text("hello"), false}}); b.resize(b.size() - 3); write(dir / "trunc.bsa", b);
      assert(throws([&] { lod::BsaArchive::open((dir / "trunc.bsa").string()); })); }
    { auto b = buildBsa(105, names, {{"a", "b.nif", text("hello"), false}}); b.resize(40); write(dir / "cut.bsa", b);
      assert(throws([&] { lod::BsaArchive::open((dir / "cut.bsa").string()); })); }

    // --- virtual file system: later mounts win, loose files beat archives
    write(dir / "first.bsa", buildBsa(105, names, {{"meshes", "x.nif", text("FIRST"), false}, {"meshes", "only_first.nif", text("OF"), false}}));
    write(dir / "second.bsa", buildBsa(105, names, {{"meshes", "x.nif", text("SECOND"), false}}));
    write(dir / "Data" / "Meshes" / "x.nif", text("LOOSE"));
    write(dir / "Data" / "Meshes" / "loose_only.nif", text("LO"));
    lod::VirtualFileSystem vfs;
    vfs.mountArchive((dir / "first.bsa").string());
    vfs.mountArchive((dir / "second.bsa").string());
    assert(vfs.read("Meshes\\X.NIF") == text("SECOND"));
    vfs.mountLooseRoot((dir / "Data").string());
    assert(vfs.read("meshes/x.nif") == text("LOOSE"));
    assert(vfs.read("meshes/only_first.nif") == text("OF"));
    assert(vfs.exists("MESHES/loose_only.nif") && !vfs.exists("meshes/missing.nif"));
    assert(vfs.sourceOf("meshes/only_first.nif").find("first.bsa") != std::string::npos);
    assert(vfs.list("meshes", ".nif").size() == 3);
    assert(throws([&] { vfs.read("nope.nif"); }));

    // --- load order helpers
    auto ordered = lod::orderArchives({"Dawnguard - Textures.bsa", "Skyrim - Meshes0.bsa", "Mod.bsa", "Dawnguard.bsa", "Extra.bsa"},
                                      {"Skyrim.esm", "Dawnguard.esm", "Mod.esp"});
    assert(ordered.size() == 5 && ordered[0] == "Extra.bsa");
    assert(ordered[1] == "Dawnguard - Textures.bsa" || ordered[1] == "Skyrim - Meshes0.bsa");  // Skyrim - * is unowned (plugin is Skyrim.esm)
    assert(ordered.back() == "Mod.bsa");
    auto plugins = lod::parsePluginsTxt("# comment\r\n*Mod.esp\r\nDisabled.esp\r\n*Skyrim.esm\r\n*Other.esl\r\n");
    assert(plugins.size() == 7 && plugins[5] == "Mod.esp" && plugins[6] == "Other.esl");

    fs::remove_all(dir);
    std::cout << "BSA/VFS fixture passed\n";
}
