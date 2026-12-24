#include "HiresText.h"
#include "MeshLibrary.h"
#include <algorithm>
#include <cmath>
namespace duo {
const ReplacementMesh* ProfileRuntime::mesh(uint64_t h) const { return enabled&&meshes?meshes->get(h):nullptr; }
TexPtr ProfileRuntime::replaceTexture(const CapTexture& t) const
{
    if(!enabled) return nullptr; if(auto r=texture(t.hash)){ if(r->replacement) return r->replacement; if(r->exclude||(r->tags&~(TT_UI|TT_Font|TT_Icon))) return nullptr; }
    return text?text->replaceTexture(t):nullptr;
}
std::shared_ptr<const Overlay2D> ProfileRuntime::overlay(const CapScreen& s,bool t,bool i) const { i=i&&gOverlaySpriteTextures; return enabled&&text&&(t||i)?text->process(s,t,i):nullptr; }
ComposeLayer ProfileRuntime::composeLayer(const CapScreen& o) const
{
    ComposeLayer L; if(!enabled||!o.enabled) return L;
    for(auto&r:compose){ if(r.source!="other2d") continue;
        int x0=std::clamp((int)r.srcRect[0],0,255),y0=std::clamp((int)r.srcRect[1],0,191),w=std::clamp((int)r.srcRect[2],1,256-x0),h=std::clamp((int)r.srcRect[3],1,192-y0); const size_t n=(size_t)w*h;
        std::vector<uint8_t> lum(n),a(n),b(n); double mean=0; for(int y=0;y<h;y++)for(int x=0;x<w;x++){ uint32_t c=o.final[(size_t)(y+y0)*256+x+x0]; int v=((c&255)*77+(c>>8&255)*150+(c>>16&255)*29)>>8; lum[(size_t)y*w+x]=(uint8_t)v; mean+=v; } mean/=n; if(r.nightOnly&&mean>96) continue;
        // stars: small isolated spots brighter than their row's typical sky colour. Anything larger (clouds, moon, signs) is left out.
        std::vector<uint8_t> skip(n,1); for(int y=0;y<h;y++){ int hist[256]={0}; for(int x=0;x<w;x++)hist[lum[(size_t)y*w+x]]++; int c=0,med=0; while((c+=hist[med])<w/2)med++; for(int x=0;x<w;x++)b[(size_t)y*w+x]=(uint8_t)med; }
        const int lim=(int)(r.threshold*255); std::vector<int> st,comp; for(size_t i0=0;i0<n;i0++){ if(!skip[i0]||a[i0]||lum[i0]-b[i0]<lim) continue; comp.clear(); st={(int)i0}; a[i0]=1; int lx=w,hx=0,ly=h,hy=0; while(!st.empty()){ int i=st.back();st.pop_back(); comp.push_back(i); int x=i%w,y=i/w; lx=std::min(lx,x);hx=std::max(hx,x);ly=std::min(ly,y);hy=std::max(hy,y); for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){ int X=x+dx,Y=y+dy; if(X<0||Y<0||X>=w||Y>=h) continue; int j=Y*w+X; if(a[j]||lum[j]-b[j]<lim) continue; a[j]=1; st.push_back(j); } }
            if(hx-lx<13&&hy-ly<13&&std::abs((hx-lx)-(hy-ly))<=3&&lx>0&&hx<w-1) for(int i:comp) skip[i]=0; }
        if(text) for(auto&f:text->findText(o.final.data(),256,192)){ auto&g=text->glyphs[f.glyph]; for(int y=-1;y<=g.h;y++)for(int x=-1;x<=g.w;x++){ int X=f.x+x-x0,Y=f.y+y-y0; if(X>=0&&Y>=0&&X<w&&Y<h) skip[(size_t)Y*w+X]=1; } }
        std::vector<uint32_t> px(n,0); int cnt=0; const float th=r.threshold*255; for(size_t i=0;i<n;i++){ float dlt=float(lum[i])-b[i]; if(dlt<th||skip[i]) continue; cnt++; uint32_t c=o.final[(size_t)(i/w+y0)*256+i%w+x0]; float al=std::clamp((dlt-th*.5f)/90.f*r.gain,0.f,1.f); px[i]=(c&0xffffff)|(uint32_t)(al*255)<<24; }
        if(!cnt||cnt>(int)n*5/100) continue; L.any=true;L.w=w;L.h=h;L.rgba=std::move(px); std::copy(r.dstRect,r.dstRect+4,L.dstRect); break; }
    return L;
}
}
