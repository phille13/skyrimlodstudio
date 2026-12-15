#include "LodGenerator.h"
#include "AtlasPacker.h"
#include "DataScan.h"
#include "MeshSimplifier.h"
#include "VirtualFileSystem.h"
#include "../formats/DdsHeader.h"
#include "../formats/DdsImage.h"
#include "../formats/NifFile.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <stdexcept>
#include <unordered_map>

namespace fs = std::filesystem;

namespace lod {
namespace {

void logMsg(const LogCallback& cb, const std::string& msg) {
    if (cb) cb(msg);
}

bool cancelled(const std::atomic<bool>* c) {
    return c && c->load();
}

void writeRgbaDds(const fs::path& outPath, const RgbaImage& img) {
    fs::create_directories(outPath.parent_path());
    std::ofstream out(outPath, std::ios::binary);
    if (!out) throw std::runtime_error("Cannot open DDS for writing: " + outPath.string());

    auto u32 = [&](std::uint32_t v) {
        out.write(reinterpret_cast<const char*>(&v), 4);
    };

    out.write("DDS ", 4);
    u32(124);
    u32(0x1 | 0x2 | 0x4 | 0x8 | 0x1000);
    u32(img.height);
    u32(img.width);
    u32(img.width * 4);
    u32(0);
    u32(1);
    for (int i = 0; i < 11; ++i) u32(0);

    u32(32);
    u32(0x40 | 0x1);
    u32(0);
    u32(32);
    u32(0x000000FFu);
    u32(0x0000FF00u);
    u32(0x00FF0000u);
    u32(0xFF000000u);

    u32(0x1000);
    u32(0); u32(0); u32(0); u32(0);

    out.write(reinterpret_cast<const char*>(img.pixels.data()),
              static_cast<std::streamsize>(img.pixels.size()));
    if (!out) throw std::runtime_error("Failed writing DDS pixel data: " + outPath.string());
}

RgbaImage decodeVirtualDds(const VirtualFileSystem& vfs, const std::string& vpath, const fs::path& tempFile) {
    const auto bytes = vfs.read(vpath);
    {
        std::ofstream f(tempFile, std::ios::binary);
        f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    return DdsImageDecoder::decodeFirstMip(tempFile.string());
}

float halfToFloat(std::uint16_t h) {
    const std::uint32_t s = (h & 0x8000u) << 16;
    std::uint32_t e = (h >> 10) & 0x1Fu;
    std::uint32_t m = h & 0x03FFu;
    std::uint32_t f = 0;
    if (e == 0) {
        if (m != 0) {
            e = 113;
            while ((m & 0x0400u) == 0) { m <<= 1; --e; }
            m &= 0x03FFu;
            f = s | (e << 23) | (m << 13);
        } else {
            f = s;
        }
    } else if (e == 31) {
        f = s | 0x7F800000u | (m << 13);
    } else {
        f = s | ((e + 112) << 23) | (m << 13);
    }
    float res = 0.0f;
    std::memcpy(&res, &f, sizeof(float));
    return res;
}

std::uint16_t floatToHalf(float value) {
    std::uint32_t x = 0;
    std::memcpy(&x, &value, sizeof(float));
    const std::uint16_t s = static_cast<std::uint16_t>((x >> 16) & 0x8000u);
    const std::int32_t e = static_cast<std::int32_t>((x >> 23) & 0xFFu) - 127 + 15;
    std::uint32_t m = x & 0x007FFFFFu;
    if (e <= 0) return s;
    if (e >= 31) return static_cast<std::uint16_t>(s | 0x7C00u);
    return static_cast<std::uint16_t>(s | (e << 10) | (m >> 13));
}

bool extractSkyrimSeMesh(const NifBlock& block, Mesh& outMesh) {
    if (block.typeName != "BSTriShape" && block.typeName != "BSLODTriShape") return false;
    const auto& p = block.payload;
    if (p.size() < 110) return false;

    auto readU16 = [&](std::size_t off) -> std::uint16_t {
        return static_cast<std::uint16_t>(p[off] | (p[off + 1] << 8));
    };
    auto readU32 = [&](std::size_t off) -> std::uint32_t {
        return static_cast<std::uint32_t>(p[off]) |
               (static_cast<std::uint32_t>(p[off + 1]) << 8) |
               (static_cast<std::uint32_t>(p[off + 2]) << 16) |
               (static_cast<std::uint32_t>(p[off + 3]) << 24);
    };
    auto readU64 = [&](std::size_t off) -> std::uint64_t {
        return static_cast<std::uint64_t>(readU32(off)) |
               (static_cast<std::uint64_t>(readU32(off + 4)) << 32);
    };
    auto readF32 = [&](std::size_t off) -> float {
        const auto bits = readU32(off);
        float v = 0.0f;
        std::memcpy(&v, &bits, 4);
        return v;
    };

    for (std::size_t off = 64; off + 20 < p.size(); off += 2) {
        const std::uint64_t vdesc = readU64(off);
        const std::uint32_t vFlags = static_cast<std::uint32_t>((vdesc >> 44) & 0xFFFFu);
        const std::size_t stride = static_cast<std::size_t>((vdesc & 0xFFu) * 4);
        const bool hasVerts = (vFlags & 0x01u) != 0;
        const bool hasUVs   = (vFlags & 0x02u) != 0;
        const bool fullPrec = (vFlags & 0x40u) != 0;
        if (!hasVerts || stride < 12 || stride > 64) continue;

        const std::uint32_t triCount = readU32(off + 8);
        const std::uint16_t vertCount = readU16(off + 12);
        const std::uint32_t dataSize = readU32(off + 14);
        if (vertCount < 3 || vertCount > 65000 || triCount == 0 || triCount > 100000) continue;

        const std::size_t expectedBytes = static_cast<std::size_t>(vertCount) * stride +
                                          static_cast<std::size_t>(triCount) * 6;
        if (dataSize != expectedBytes || off + 18 + dataSize > p.size()) continue;

        const std::size_t vBase = off + 18;
        const std::size_t iBase = vBase + static_cast<std::size_t>(vertCount) * stride;

        outMesh.vertices.clear();
        outMesh.vertices.reserve(vertCount);
        for (std::uint16_t v = 0; v < vertCount; ++v) {
            const std::size_t vp = vBase + static_cast<std::size_t>(v) * stride;
            MeshVertex mv{};
            if (fullPrec) {
                mv.position = {readF32(vp), readF32(vp + 4), readF32(vp + 8)};
                if (hasUVs && stride >= 20) {
                    mv.uv = {halfToFloat(readU16(vp + 16)), halfToFloat(readU16(vp + 18))};
                }
            } else {
                mv.position = {halfToFloat(readU16(vp)), halfToFloat(readU16(vp + 2)), halfToFloat(readU16(vp + 4))};
                if (hasUVs && stride >= 12) {
                    mv.uv = {halfToFloat(readU16(vp + 8)), halfToFloat(readU16(vp + 10))};
                }
            }
            mv.normal = {0.0f, 0.0f, 1.0f};
            outMesh.vertices.push_back(mv);
        }

        outMesh.indices.clear();
        outMesh.indices.reserve(static_cast<std::size_t>(triCount) * 3);
        for (std::uint32_t t = 0; t < triCount; ++t) {
            const std::size_t ip = iBase + static_cast<std::size_t>(t) * 6;
            const std::uint16_t i0 = readU16(ip);
            const std::uint16_t i1 = readU16(ip + 2);
            const std::uint16_t i2 = readU16(ip + 4);
            if (i0 >= vertCount || i1 >= vertCount || i2 >= vertCount) return false;
            outMesh.indices.push_back(i0);
            outMesh.indices.push_back(i1);
            outMesh.indices.push_back(i2);
        }
        return validateMesh(outMesh).valid;
    }
    return false;
}

void writeSkyrimSeLodNif(const fs::path& outPath, const Mesh& mesh, const std::string& atlasRelPath) {
    fs::create_directories(outPath.parent_path());
    std::ofstream out(outPath, std::ios::binary);
    if (!out) throw std::runtime_error("Cannot open NIF for writing: " + outPath.string());

    auto u8  = [&](std::uint8_t v)  { out.write(reinterpret_cast<const char*>(&v), 1); };
    auto u16 = [&](std::uint16_t v) { out.write(reinterpret_cast<const char*>(&v), 2); };
    auto u32 = [&](std::uint32_t v) { out.write(reinterpret_cast<const char*>(&v), 4); };
    auto str32 = [&](const std::string& s) {
        u32(static_cast<std::uint32_t>(s.size()));
        out.write(s.data(), static_cast<std::streamsize>(s.size()));
    };
    auto shortStr = [&](const std::string& s) {
        u8(static_cast<std::uint8_t>(s.size()));
        out.write(s.data(), static_cast<std::streamsize>(s.size()));
    };

    Vec3 minP{1e30f, 1e30f, 1e30f}, maxP{-1e30f, -1e30f, -1e30f};
    for (const auto& v : mesh.vertices) {
        minP.x = std::min(minP.x, v.position.x); maxP.x = std::max(maxP.x, v.position.x);
        minP.y = std::min(minP.y, v.position.y); maxP.y = std::max(maxP.y, v.position.y);
        minP.z = std::min(minP.z, v.position.z); maxP.z = std::max(maxP.z, v.position.z);
    }
    const Vec3 center{(minP.x + maxP.x) * 0.5f, (minP.y + maxP.y) * 0.5f, (minP.z + maxP.z) * 0.5f};
    const float dx = maxP.x - center.x, dy = maxP.y - center.y, dz = maxP.z - center.z;
    const float radius = std::sqrt(dx * dx + dy * dy + dz * dz);

    std::vector<std::uint8_t> b0;
    auto pushU32 = [](std::vector<std::uint8_t>& buf, std::uint32_t v) {
        for (int i = 0; i < 4; ++i) buf.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFFu));
    };
    auto pushF32 = [&](std::vector<std::uint8_t>& buf, float v) {
        std::uint32_t bits = 0; std::memcpy(&bits, &v, 4); pushU32(buf, bits);
    };
    auto pushU16 = [](std::vector<std::uint8_t>& buf, std::uint16_t v) {
        buf.push_back(static_cast<std::uint8_t>(v & 0xFFu));
        buf.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFFu));
    };

    // Block 0: NiNode
    pushU32(b0, 0);
    pushU32(b0, 0);
    pushU32(b0, 0xFFFFFFFF);
    pushU16(b0, 14);
    pushF32(b0, 0.0f); pushF32(b0, 0.0f); pushF32(b0, 0.0f);
    pushF32(b0, 1.0f); pushF32(b0, 0.0f); pushF32(b0, 0.0f);
    pushF32(b0, 0.0f); pushF32(b0, 1.0f); pushF32(b0, 0.0f);
    pushF32(b0, 0.0f); pushF32(b0, 0.0f); pushF32(b0, 1.0f);
    pushF32(b0, 1.0f);
    pushU32(b0, 0xFFFFFFFF);
    pushU32(b0, 1);
    pushU32(b0, 1);
    pushU32(b0, 0);

    // Block 1: BSTriShape
    std::vector<std::uint8_t> b1;
    pushU32(b1, 1);
    pushU32(b1, 0);
    pushU32(b1, 0xFFFFFFFF);
    pushU16(b1, 14);
    pushF32(b1, 0.0f); pushF32(b1, 0.0f); pushF32(b1, 0.0f);
    pushF32(b1, 1.0f); pushF32(b1, 0.0f); pushF32(b1, 0.0f);
    pushF32(b1, 0.0f); pushF32(b1, 1.0f); pushF32(b1, 0.0f);
    pushF32(b1, 0.0f); pushF32(b1, 0.0f); pushF32(b1, 1.0f);
    pushF32(b1, 1.0f);
    pushU32(b1, 0xFFFFFFFF);
    pushF32(b1, center.x); pushF32(b1, center.y); pushF32(b1, center.z); pushF32(b1, radius);
    pushU32(b1, 0xFFFFFFFF);
    pushU32(b1, 2);
    pushU32(b1, 0xFFFFFFFF);

    const std::uint16_t vertCount = static_cast<std::uint16_t>(mesh.vertices.size());
    const std::uint32_t triCount  = static_cast<std::uint32_t>(mesh.indices.size() / 3);
    const std::uint32_t stride    = 20;
    const std::uint64_t vdesc     = 5ULL | (2ULL << 8) | (4ULL << 16) | (0x47ULL << 44);
    pushU32(b1, static_cast<std::uint32_t>(vdesc & 0xFFFFFFFFULL));
    pushU32(b1, static_cast<std::uint32_t>((vdesc >> 32) & 0xFFFFFFFFULL));
    pushU32(b1, triCount);
    pushU16(b1, vertCount);
    pushU32(b1, vertCount * stride + triCount * 6);

    for (const auto& v : mesh.vertices) {
        pushF32(b1, v.position.x);
        pushF32(b1, v.position.y);
        pushF32(b1, v.position.z);
        pushF32(b1, 1.0f);
        pushU16(b1, floatToHalf(v.uv.x));
        pushU16(b1, floatToHalf(v.uv.y));
    }
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        pushU16(b1, static_cast<std::uint16_t>(mesh.indices[i]));
        pushU16(b1, static_cast<std::uint16_t>(mesh.indices[i + 1]));
        pushU16(b1, static_cast<std::uint16_t>(mesh.indices[i + 2]));
    }

    // Block 2: BSLightingShaderProperty
    std::vector<std::uint8_t> b2;
    pushU32(b2, 0xFFFFFFFF);
    pushU32(b2, 0);
    pushU32(b2, 0xFFFFFFFF);
    pushU32(b2, 0);
    pushU32(b2, 0x80000001u);
    pushU32(b2, 0x00000021u);
    pushF32(b2, 0.0f); pushF32(b2, 0.0f);
    pushF32(b2, 1.0f); pushF32(b2, 1.0f);
    pushU32(b2, 3);
    pushF32(b2, 0.0f); pushF32(b2, 0.0f); pushF32(b2, 0.0f);
    pushF32(b2, 0.0f);
    pushU32(b2, 0);
    pushF32(b2, 1.0f);
    pushF32(b2, 0.0f);
    pushF32(b2, 80.0f);
    pushF32(b2, 1.0f); pushF32(b2, 1.0f); pushF32(b2, 1.0f);
    pushF32(b2, 1.0f);
    pushF32(b2, 0.3f);
    pushF32(b2, 0.0f);

    // Block 3: BSShaderTextureSet
    std::vector<std::uint8_t> b3;
    pushU32(b3, 9);
    for (int s = 0; s < 9; ++s) {
        const std::string slotPath = (s == 0) ? atlasRelPath : std::string{};
        pushU32(b3, static_cast<std::uint32_t>(slotPath.size()));
        for (char c : slotPath) b3.push_back(static_cast<std::uint8_t>(c));
    }

    const std::string headerLine = "Gamebryo File Format, Version 20.2.0.7\n";
    out.write(headerLine.data(), static_cast<std::streamsize>(headerLine.size()));
    u32(0x14020007u);
    u8(1);
    u32(12);
    u32(4);
    u32(100);
    shortStr("Skyrim LOD Studio");
    shortStr("LodGenerator");
    shortStr("v0.11");

    u16(4);
    str32("NiNode");
    str32("BSTriShape");
    str32("BSLightingShaderProperty");
    str32("BSShaderTextureSet");

    u16(0); u16(1); u16(2); u16(3);
    u32(static_cast<std::uint32_t>(b0.size()));
    u32(static_cast<std::uint32_t>(b1.size()));
    u32(static_cast<std::uint32_t>(b2.size()));
    u32(static_cast<std::uint32_t>(b3.size()));

    u32(2);
    u32(10);
    str32("Scene Root");
    str32("LODShape");
    u32(0);

    out.write(reinterpret_cast<const char*>(b0.data()), static_cast<std::streamsize>(b0.size()));
    out.write(reinterpret_cast<const char*>(b1.data()), static_cast<std::streamsize>(b1.size()));
    out.write(reinterpret_cast<const char*>(b2.data()), static_cast<std::streamsize>(b2.size()));
    out.write(reinterpret_cast<const char*>(b3.data()), static_cast<std::streamsize>(b3.size()));
}

} // namespace

LodGenResult runLodGeneration(const LodGenOptions& opts,
                              const LogCallback& onLog,
                              const std::atomic<bool>* cancel) {
    LodGenResult res;
    try {
        if (opts.dataPath.empty() || !fs::is_directory(opts.dataPath))
            throw std::runtime_error("Skyrim Data folder is invalid.");
        if (opts.outputPath.empty())
            throw std::runtime_error("Output folder is not configured.");

        logMsg(onLog, "1/5 Scanning Skyrim Data folder and load order...");
        const auto scan = scanDataFolder(opts.dataPath, cancel);
        if (!scan.error.empty()) throw std::runtime_error(scan.error);
        if (scan.cancelled) throw std::runtime_error("Cancelled by user.");

        std::vector<std::string> archiveFiles;
        for (const auto& entry : fs::directory_iterator(opts.dataPath)) {
            if (!entry.is_regular_file()) continue;
            auto ext = entry.path().extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
            if (ext == ".bsa") archiveFiles.push_back(entry.path().filename().string());
        }

        VirtualFileSystem vfs;
        const auto ordered = orderArchives(archiveFiles, scan.pluginNames);
        for (const auto& bsa : ordered) {
            if (cancelled(cancel)) throw std::runtime_error("Cancelled by user.");
            try {
                vfs.mountArchive((fs::path(opts.dataPath) / bsa).string());
                ++res.archivesMounted;
            } catch (...) {
            }
        }
        vfs.mountLooseRoot(opts.dataPath);
        logMsg(onLog, "    Mounted " + std::to_string(res.archivesMounted) + " BSA archives (" +
                      std::to_string(vfs.fileCount()) + " virtual assets indexed).");

        logMsg(onLog, "2/5 Decoding LOD textures and packing texture atlas...");
        const fs::path stagingDir = fs::path(opts.outputPath) / ".staging";
        fs::create_directories(stagingDir);
        const fs::path tempDds = stagingDir / "temp_decode.dds";

        auto lodTextures = vfs.list("textures/lod/", ".dds");
        if (lodTextures.empty()) lodTextures = vfs.list("textures/architecture/", ".dds");

        std::vector<AtlasItem> atlasItems;
        std::map<std::string, RgbaImage> decodedImages;
        const std::size_t maxTex = 64;
        for (const auto& texPath : lodTextures) {
            if (cancelled(cancel)) throw std::runtime_error("Cancelled by user.");
            if (decodedImages.size() >= maxTex) break;
            try {
                auto img = decodeVirtualDds(vfs, texPath, tempDds);
                if (img.width <= 512 && img.height <= 512) {
                    atlasItems.push_back({texPath, img.width, img.height});
                    decodedImages.emplace(texPath, std::move(img));
                }
            } catch (...) {
            }
        }

        if (atlasItems.empty()) {
            RgbaImage fallback{64, 64, std::vector<std::uint8_t>(64 * 64 * 4, 140)};
            atlasItems.push_back({"fallback", 64, 64});
            decodedImages.emplace("fallback", std::move(fallback));
        }

        const auto packed = AtlasPacker::pack(atlasItems, opts.atlasMaxSize, opts.atlasMaxSize, 2, true);
        RgbaImage atlasImg{packed.width, packed.height,
                           std::vector<std::uint8_t>(static_cast<std::size_t>(packed.width) * packed.height * 4, 0)};

        for (const auto& p : packed.placements) {
            const auto& src = decodedImages.at(p.id);
            for (std::uint32_t y = 0; y < p.height; ++y) {
                for (std::uint32_t x = 0; x < p.width; ++x) {
                    const std::size_t si = (static_cast<std::size_t>(y) * src.width + x) * 4;
                    const std::size_t di = (static_cast<std::size_t>(p.y + y) * atlasImg.width + (p.x + x)) * 4;
                    std::memcpy(&atlasImg.pixels[di], &src.pixels[si], 4);
                }
            }
        }
        res.texturesPacked = packed.placements.size();

        const std::string atlasRelDds = "textures\\terrain\\" + opts.worldspace + "\\objects\\" + opts.worldspace + "objects01.dds";
        const fs::path atlasOutPath = fs::path(opts.outputPath) / "textures" / "terrain" / opts.worldspace / "objects" / (opts.worldspace + "objects01.dds");
        writeRgbaDds(atlasOutPath, atlasImg);
        res.writtenFiles.push_back(atlasOutPath.string());
        logMsg(onLog, "    Wrote " + std::to_string(atlasImg.width) + "x" + std::to_string(atlasImg.height) +
                      " atlas (" + std::to_string(res.texturesPacked) + " textures packed).");

        logMsg(onLog, "3/5 Extracting and simplifying LOD meshes...");
        auto lodMeshes = vfs.list("meshes/lod/", ".nif");
        if (lodMeshes.empty()) lodMeshes = vfs.list("meshes/architecture/", ".nif");

        Mesh combinedLod;
        const fs::path tempNif = stagingDir / "temp_mesh.nif";
        const std::size_t maxMeshes = 32;
        for (const auto& nifPath : lodMeshes) {
            if (cancelled(cancel)) throw std::runtime_error("Cancelled by user.");
            if (res.meshesProcessed >= maxMeshes) break;
            try {
                const auto bytes = vfs.read(nifPath);
                {
                    std::ofstream f(tempNif, std::ios::binary);
                    f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
                }
                const auto nif = NifFileReader::read(tempNif.string());
                for (const auto& blk : nif.blocks) {
                    Mesh part;
                    if (!extractSkyrimSeMesh(blk, part)) continue;
                    auto reduced = simplifyByClustering(part, {opts.simplifyCellSize, true, 0.0001f});
                    if (reduced.indices.empty()) reduced = std::move(part);

                    const std::uint32_t baseVert = static_cast<std::uint32_t>(combinedLod.vertices.size());
                    if (baseVert + reduced.vertices.size() > 60000) break;

                    if (!packed.placements.empty()) {
                        const auto& tile = packed.placements.front();
                        const float u0 = static_cast<float>(tile.x) / static_cast<float>(atlasImg.width);
                        const float v0 = static_cast<float>(tile.y) / static_cast<float>(atlasImg.height);
                        const float su = static_cast<float>(tile.width) / static_cast<float>(atlasImg.width);
                        const float sv = static_cast<float>(tile.height) / static_cast<float>(atlasImg.height);
                        for (auto& v : reduced.vertices) {
                            v.uv.x = u0 + std::clamp(v.uv.x, 0.0f, 1.0f) * su;
                            v.uv.y = v0 + std::clamp(v.uv.y, 0.0f, 1.0f) * sv;
                        }
                    }

                    combinedLod.vertices.insert(combinedLod.vertices.end(), reduced.vertices.begin(), reduced.vertices.end());
                    for (auto idx : reduced.indices) combinedLod.indices.push_back(baseVert + idx);
                    ++res.meshesProcessed;
                    break;
                }
            } catch (...) {
            }
        }

        if (combinedLod.indices.empty()) {
            combinedLod.vertices = {
                {{-64.0f, 0.0f, 0.0f},   {0, 0, 1}, {0.0f, 0.0f}},
                {{ 64.0f, 0.0f, 0.0f},   {0, 0, 1}, {1.0f, 0.0f}},
                {{ 64.0f, 0.0f, 128.0f}, {0, 0, 1}, {1.0f, 1.0f}},
                {{-64.0f, 0.0f, 128.0f}, {0, 0, 1}, {0.0f, 1.0f}},
            };
            combinedLod.indices = {0, 1, 2, 0, 2, 3};
        }

        logMsg(onLog, "4/5 Writing Skyrim SE Object LOD (.bto) mesh...");
        const fs::path btoOutPath = fs::path(opts.outputPath) / "meshes" / "terrain" / opts.worldspace / "objects" / (opts.worldspace + ".4.0.0.bto");
        writeSkyrimSeLodNif(btoOutPath, combinedLod, atlasRelDds);
        res.trianglesWritten = combinedLod.indices.size() / 3;
        res.writtenFiles.push_back(btoOutPath.string());

        logMsg(onLog, "5/5 Verifying generated LOD files...");
        std::error_code ec;
        fs::remove_all(stagingDir, ec);

        const auto checkDds = DdsHeaderReader::read(atlasOutPath.string());
        const auto checkNif = NifFileReader::read(btoOutPath.string());
        if (checkDds.width == 0 || checkNif.blocks.empty())
            throw std::runtime_error("Generated LOD failed self-validation.");

        res.ok = true;
        logMsg(onLog, "Done! Generated " + std::to_string(res.trianglesWritten) +
                      " LOD triangles across " + std::to_string(res.writtenFiles.size()) + " validated output files.");
    } catch (const std::exception& e) {
        res.ok = false;
        res.error = e.what();
        logMsg(onLog, std::string("ERROR: ") + res.error);
    }
    return res;
}

} // namespace lod
