#include "../src/engine/AtlasPacker.h"
#include <cassert>
#include <set>
int main(){
 auto r=AtlasPacker::pack({{"a",64,32},{"b",32,32},{"c",16,16}},256,256,2,true);
 assert(r.placements.size()==3 && r.rejected.empty());
 assert((r.width&(r.width-1))==0 && (r.height&(r.height-1))==0);
 for(std::size_t i=0;i<r.placements.size();++i) for(std::size_t j=i+1;j<r.placements.size();++j){
  auto&a=r.placements[i];auto&b=r.placements[j];
  assert(a.x+a.width+4<=b.x || b.x+b.width+4<=a.x || a.y+a.height+4<=b.y || b.y+b.height+4<=a.y);
 }
 auto fail=AtlasPacker::pack({{"too-big",300,300}},256,256,2);
 assert(fail.placements.empty()&&fail.rejected.size()==1);
 auto empty=AtlasPacker::pack({},256,256); assert(empty.width==1&&empty.height==1);
}
