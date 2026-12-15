#include "engine/MeshSimplifier.h"
#include <cassert>
#include <cmath>
int main(){
 using namespace lod;
 Mesh m; m.vertices={{{0,0,0},{0,0,1},{0,0}},{{0.1f,0,0},{0,0,1},{0,0}},{{1,0,0},{0,0,1},{1,0}},{{1,1,0},{0,0,1},{1,1}},{{0,1,0},{0,0,1},{0,1}}};
 m.indices={0,2,4,2,3,4}; assert(validateMesh(m).valid);
 auto coarse=simplifyByClustering(m,{0.5f,true,0.0001f}); assert(coarse.vertices.size()<=m.vertices.size()); assert(coarse.indices.size()<=m.indices.size()); assert(validateMesh(coarse).valid); assert(coarse.indices.size()%3==0);
 auto chain=buildLodChain(m,{0.1f,0.5f,1.0f}); assert(chain.size()<=3); for(const auto& x:chain)assert(validateMesh(x).valid);
 Mesh bad=m;bad.indices[0]=999;assert(!validateMesh(bad).valid);
 Mesh nonfinite=m;nonfinite.vertices[0].position.x=std::nanf("");assert(!validateMesh(nonfinite).valid);
 return 0;
}
