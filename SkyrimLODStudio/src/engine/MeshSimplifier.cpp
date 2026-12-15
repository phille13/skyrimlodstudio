#include "MeshSimplifier.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

namespace lod {
namespace {
struct Key { long long x,y,z; std::uint32_t seam; bool operator==(const Key&) const = default; };
struct KeyHash { std::size_t operator()(const Key& k) const noexcept {
    auto h=[](long long v){ return std::hash<long long>{}(v); };
    std::size_t a=h(k.x), b=h(k.y), c=h(k.z);
    return a ^ (b + 0x9e3779b97f4a7c15ULL + (a<<6) + (a>>2)) ^ (c<<1) ^ k.seam;
}};
struct Acc { double px=0,py=0,pz=0,nx=0,ny=0,nz=0,u=0,v=0; std::size_t count=0; };
float dot(Vec3 a, Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
Vec3 normalized(Vec3 v){float l=std::sqrt(dot(v,v)); if(l<1e-20f)return {0,0,1}; return {v.x/l,v.y/l,v.z/l};}
bool finite(const MeshVertex& v){return std::isfinite(v.position.x)&&std::isfinite(v.position.y)&&std::isfinite(v.position.z)&&std::isfinite(v.normal.x)&&std::isfinite(v.normal.y)&&std::isfinite(v.normal.z)&&std::isfinite(v.uv.x)&&std::isfinite(v.uv.y);}
}
MeshValidation validateMesh(const Mesh& m){
 MeshValidation r; r.valid=true;
 if(m.indices.size()%3){r.valid=false;r.errors.emplace_back("Index count is not divisible by three.");}
 for(std::size_t i=0;i<m.vertices.size();++i) if(!finite(m.vertices[i])){r.valid=false;r.errors.emplace_back("Vertex contains a non-finite attribute at index "+std::to_string(i)+".");break;}
 for(auto i:m.indices) if(i>=m.vertices.size()){r.valid=false;r.errors.emplace_back("Index references a vertex outside the vertex buffer.");break;}
 if(r.valid) for(std::size_t i=0;i+2<m.indices.size();i+=3){auto a=m.indices[i],b=m.indices[i+1],c=m.indices[i+2]; if(a==b||b==c||a==c){++r.degenerateTriangles;continue;} auto p=m.vertices[a].position,q=m.vertices[b].position,s=m.vertices[c].position; Vec3 u{q.x-p.x,q.y-p.y,q.z-p.z},v{s.x-p.x,s.y-p.y,s.z-p.z}; Vec3 cr{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x}; if(dot(cr,cr)<1e-20f)++r.degenerateTriangles; }
 return r;
}
Mesh simplifyByClustering(const Mesh& in,const SimplifyOptions& o){
 Mesh out; if(!(o.cellSize>0)||!std::isfinite(o.cellSize)||!validateMesh(in).valid)return out;
 std::unordered_map<Key,std::uint32_t,KeyHash> map; std::vector<Acc> sums; std::vector<std::uint32_t> remap(in.vertices.size());
 map.reserve(in.vertices.size()); sums.reserve(in.vertices.size());
 for(std::size_t i=0;i<in.vertices.size();++i){const auto& v=in.vertices[i];
   auto quant=[&](float x){return static_cast<long long>(std::floor(static_cast<double>(x)/o.cellSize));};
   // UV quantization keeps discontinuities apart when seam preservation is enabled.
   std::uint32_t seam=0; if(o.preserveUvSeams){float scale=1.0f/std::max(o.uvSeamTolerance,1e-7f); std::uint32_t uh=static_cast<std::uint32_t>(std::llround(v.uv.x*scale)); std::uint32_t vh=static_cast<std::uint32_t>(std::llround(v.uv.y*scale)); seam=(uh*16777619u)^vh;}
   Key k{quant(v.position.x),quant(v.position.y),quant(v.position.z),seam}; auto [it,added]=map.emplace(k,static_cast<std::uint32_t>(sums.size()));
   if(added){sums.emplace_back();} auto& a=sums[it->second]; a.px+=v.position.x;a.py+=v.position.y;a.pz+=v.position.z;a.nx+=v.normal.x;a.ny+=v.normal.y;a.nz+=v.normal.z;a.u+=v.uv.x;a.v+=v.uv.y;++a.count; remap[i]=it->second;
 }
 out.vertices.reserve(sums.size()); for(const auto& a:sums){double n=static_cast<double>(a.count);out.vertices.push_back({{float(a.px/n),float(a.py/n),float(a.pz/n)},normalized({float(a.nx),float(a.ny),float(a.nz)}),{float(a.u/n),float(a.v/n)}});}
 out.indices.reserve(in.indices.size()); for(std::size_t i=0;i+2<in.indices.size();i+=3){auto a=remap[in.indices[i]],b=remap[in.indices[i+1]],c=remap[in.indices[i+2]]; if(a==b||b==c||a==c)continue; auto p=out.vertices[a].position,q=out.vertices[b].position,s=out.vertices[c].position; Vec3 u{q.x-p.x,q.y-p.y,q.z-p.z},v{s.x-p.x,s.y-p.y,s.z-p.z};Vec3 cr{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};if(dot(cr,cr)<1e-20f)continue;out.indices.insert(out.indices.end(),{a,b,c});}
 // Compact vertices left unused after degenerate-triangle removal.
 std::vector<std::uint32_t> compact(out.vertices.size(),std::numeric_limits<std::uint32_t>::max()); std::vector<MeshVertex> vertices; vertices.reserve(out.vertices.size());
 for(auto& idx:out.indices){if(compact[idx]==std::numeric_limits<std::uint32_t>::max()){compact[idx]=static_cast<std::uint32_t>(vertices.size());vertices.push_back(out.vertices[idx]);}idx=compact[idx];} out.vertices=std::move(vertices); return out;
}
std::vector<Mesh> buildLodChain(const Mesh& input,const std::vector<float>& sizes){std::vector<Mesh> result;result.reserve(sizes.size());for(float s:sizes){auto next=simplifyByClustering(input,{s,true,0.0001f});if(!next.indices.empty())result.push_back(std::move(next));}return result;}
}
