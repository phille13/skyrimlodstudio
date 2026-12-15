#include "AtlasPacker.h"
#include <algorithm>
#include <limits>
#include <stdexcept>

namespace {
struct Rect { std::uint32_t x,y,w,h; };
std::uint32_t nextPow2(std::uint32_t n) {
    if (!n) return 1;
    if (n > (1u<<30)) throw std::runtime_error("Atlas dimension is too large");
    --n; n |= n>>1; n |= n>>2; n |= n>>4; n |= n>>8; n |= n>>16; return n+1;
}
bool intersects(const Rect&a,const Rect&b) {
    return a.x < b.x+b.w && a.x+a.w > b.x && a.y < b.y+b.h && a.y+a.h > b.y;
}
}
AtlasResult AtlasPacker::pack(const std::vector<AtlasItem>& input, std::uint32_t mw,
                              std::uint32_t mh, std::uint32_t pad, bool pot) {
    if (!mw || !mh) throw std::invalid_argument("Atlas bounds must be non-zero");
    struct Item { AtlasItem item; std::uint32_t w,h; std::size_t order; };
    std::vector<Item> items; items.reserve(input.size());
    AtlasResult out;
    for (std::size_t i=0;i<input.size();++i) {
        const auto &v=input[i];
        if (!v.width || !v.height || v.width > mw || v.height > mh ||
            pad > (mw-v.width)/2 || pad > (mh-v.height)/2) { out.rejected.push_back(v.id); continue; }
        items.push_back({v, v.width+2*pad, v.height+2*pad, i});
    }
    std::stable_sort(items.begin(),items.end(),[](const Item&a,const Item&b){
        if (a.w*a.h != b.w*b.h) return a.w*a.h > b.w*b.h;
        if (a.h != b.h) return a.h > b.h;
        return a.order < b.order;
    });
    std::vector<Rect> freeRects{{0,0,mw,mh}};
    std::vector<Rect> used;
    for (const auto &it:items) {
        std::size_t best=freeRects.size(); std::uint32_t bestShort=UINT32_MAX,bestLong=UINT32_MAX;
        for (std::size_t i=0;i<freeRects.size();++i) {
            const auto &r=freeRects[i]; if(it.w>r.w||it.h>r.h) continue;
            auto dw=r.w-it.w, dh=r.h-it.h; auto s=std::min(dw,dh), l=std::max(dw,dh);
            if(s<bestShort||(s==bestShort&&l<bestLong)){best=i;bestShort=s;bestLong=l;}
        }
        if(best==freeRects.size()){out.rejected.push_back(it.item.id);continue;}
        Rect placed{freeRects[best].x,freeRects[best].y,it.w,it.h}; used.push_back(placed);
        out.placements.push_back({it.item.id,placed.x+pad,placed.y+pad,it.item.width,it.item.height});
        std::vector<Rect> next;
        for(const auto&r:freeRects){
            if(!intersects(r,placed)){next.push_back(r);continue;}
            if(placed.x>r.x) next.push_back({r.x,r.y,placed.x-r.x,r.h});
            if(placed.x+placed.w<r.x+r.w) next.push_back({placed.x+placed.w,r.y,r.x+r.w-(placed.x+placed.w),r.h});
            if(placed.y>r.y) next.push_back({r.x,r.y,r.w,placed.y-r.y});
            if(placed.y+placed.h<r.y+r.h) next.push_back({r.x,placed.y+placed.h,r.w,r.y+r.h-(placed.y+placed.h)});
        }
        for(std::size_t i=0;i<next.size();++i) for(std::size_t j=i+1;j<next.size();) {
            const auto&a=next[i];const auto&b=next[j];
            auto contained=[](const Rect&x,const Rect&y){return x.x>=y.x&&x.y>=y.y&&x.x+x.w<=y.x+y.w&&x.y+x.h<=y.y+y.h;};
            if(contained(a,b)){next.erase(next.begin()+i);--i;break;}
            if(contained(b,a)){next.erase(next.begin()+j);continue;} ++j;
        }
        freeRects=std::move(next);
    }
    std::uint32_t usedW=0,usedH=0;
    for(const auto&r:used){usedW=std::max(usedW,r.x+r.w);usedH=std::max(usedH,r.y+r.h);}
    out.width=pot?nextPow2(std::max(1u,usedW)):std::max(1u,usedW);
    out.height=pot?nextPow2(std::max(1u,usedH)):std::max(1u,usedH);
    return out;
}
