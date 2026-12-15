#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace lod {
struct Vec2 { float x=0, y=0; };
struct Vec3 { float x=0, y=0, z=0; };
struct MeshVertex { Vec3 position; Vec3 normal; Vec2 uv; };
struct Mesh { std::vector<MeshVertex> vertices; std::vector<std::uint32_t> indices; };
struct SimplifyOptions {
    float cellSize=1.0f;
    bool preserveUvSeams=true;
    float uvSeamTolerance=0.0001f;
};
struct MeshValidation { bool valid=false; std::vector<std::string> errors; std::size_t degenerateTriangles=0; };

MeshValidation validateMesh(const Mesh& mesh);
// Deterministic spatial vertex clustering. This is a conservative first-stage
// LOD reducer, not a substitute for boundary-aware quadric edge collapse.
Mesh simplifyByClustering(const Mesh& input, const SimplifyOptions& options);
std::vector<Mesh> buildLodChain(const Mesh& input, const std::vector<float>& cellSizes);
}
