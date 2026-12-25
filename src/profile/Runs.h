#pragma once
#include <algorithm>
#include <cstddef>
#include <vector>
namespace duo {
// Connected pieces (also over corners), built from horizontal runs: many times faster than walking from pixel to pixel
struct Runs {
    struct Box { int x0,y0,x1,y1,n; }; std::vector<int> y,a,b,up,next,last,first; std::vector<Box> box; // per run; `first`: the topmost run of every piece, `next`: the next run of the same piece or -1
    int root(int i){ while(up[i]!=i) i=up[i]=up[up[i]]; return i; }
    template<class In,class Same> void build(int W,int H,In in,Same same){
        y.clear();a.clear();b.clear();up.clear(); size_t p0=0; for(int Y=0;Y<H;Y++){ const size_t p1=y.size(); size_t p=p0; const int o=Y*W; for(int x=0;x<W;){ if(!in(o+x)){ x++; continue; } int e=x+1; while(e<W&&in(o+e)&&same(o+x,o+e)) e++; const int me=(int)y.size(); y.push_back(Y);a.push_back(x);b.push_back(e);up.push_back(me);
                while(p<p1&&b[p]<x) p++; for(size_t k=p;k<p1&&a[k]<=e;k++) if(same(o+x,o-W+a[k])){ const int r=root((int)k),s=root(me); if(r!=s) up[std::max(r,s)]=std::min(r,s); } x=e; } p0=p1; }
        const int n=(int)y.size(); next.assign(n,-1); last.resize(n); box.resize(n); first.clear(); for(int i=0;i<n;i++){ const int r=root(i); if(r==i){ first.push_back(i); last[i]=i; box[i]={a[i],y[i],b[i],y[i]+1,b[i]-a[i]}; } else { next[last[r]]=i; last[r]=i; auto& B=box[r]; B.x0=std::min(B.x0,a[i]);B.x1=std::max(B.x1,b[i]);B.y1=y[i]+1;B.n+=b[i]-a[i]; } } }
};
}
