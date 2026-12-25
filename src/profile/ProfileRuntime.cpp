#include "HiresText.h"
#include "MeshLibrary.h"
#include "../shared/FramePacket.h"
#include <algorithm>
#include <cmath>
namespace duo {
const ReplacementMesh* ProfileRuntime::mesh(uint64_t h) const { return enabled&&meshes?meshes->get(h):nullptr; }
TexPtr ProfileRuntime::replaceTexture(const CapTexture& t) const
{
    if(!enabled) return nullptr; if(auto r=texture(t.hash)){ if(r->replacement) return r->replacement; if(r->exclude||(r->tags&~(TT_UI|TT_Font|TT_Icon))) return nullptr; }
    return text&&!autoText?text->replaceTexture(t):nullptr;
}
std::shared_ptr<const Overlay2D> ProfileRuntime::overlay(const CapScreen& s,bool t,bool i,std::vector<LetterLine>* writing) const { i=i&&gOverlaySpriteTextures; return enabled&&text&&(t||i)?text->process(s,t,i,writing):nullptr; }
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
namespace {
int lumOf(uint32_t c){ return ((c&255)*77+(c>>8&255)*150+(c>>16&255)*29)>>8; }
int farOf(uint32_t a,uint32_t b){ int m=0; for(int k=0;k<24;k+=8) m=std::max(m,std::abs(int(a>>k&255)-int(b>>k&255))); return m; }
// The most common colour of a line (15-bit bins) and how much of the line is close to it.
uint32_t lineColour(const uint32_t* p,int& near){ static thread_local std::vector<uint16_t> hist(32768,0); int best=0; uint32_t c=p[0]; auto key=[](uint32_t v){ return (v>>3&31)|(v>>11&31)<<5|(v>>19&31)<<10; };
    for(int x=0;x<256;x++){ int n=++hist[key(p[x])]; if(n>best){ best=n; c=p[x]; } } for(int x=0;x<256;x++) hist[key(p[x])]=0; near=0; for(int x=0;x<256;x++) near+=farOf(p[x],c)<=20; return c; }
}
bool ProfileRuntime::showsSkyAbove(const FramePacket& p) const
{
    const CapScreen &u=p.top,&l=p.bottom; if(!enabled||!skyAbove||!u.enabled||!l.enabled||u.has3D||!l.has3D||u.bitmapDisplay||!p.scene) return false;
    // A sky is one colour per line, slowly changing from line to line, with only small or few things in front.
    int calm=0,jumps=0; uint32_t prev=0; for(int y=0;y<192;y+=2){ int near; uint32_t c=lineColour(u.final.data()+y*256,near); calm+=near>=140; if(y&&farOf(c,prev)>28) jumps++; prev=c; }
    if(calm<76||jumps>3) return false;
    // It goes on below: the lower screen has the same colour behind its 3D scene, or as the visible sky at its top.
    int near; const uint32_t end=lineColour(u.final.data()+191*256,near); uint32_t a=p.scene->clearAttr1,back=0; for(int i=0;i<3;i++){ uint32_t v=a>>(5*i)&31; back|=(v<<3|v>>2)<<(8*i); }
    if((a>>16&31)==31&&farOf(end,back)<=32) return true;
    int same=0; for(int y=0;y<24;y+=2) for(int x=0;x<256;x++) same+=farOf(l.final[(size_t)y*256+x],end)<=32; return same>=60;
}
int ProfileRuntime::plainSky(const FramePacket& p) const
{
    const auto& u=p.top.final; if(!p.top.enabled) return -1; bool flat=true; for(size_t i=1;i<u.size()&&flat;i++) flat=farOf(u[i],u[0])<=8; if(flat) return -1;
    return showsSkyAbove(p);
}
std::vector<uint32_t> ProfileRuntime::wideSky(const CapScreen& u)
{
    const int W=256,H=192; std::vector<uint32_t> o((size_t)W*3*H); uint32_t sky[192]; for(int y=0;y<H;y++){ int n; sky[y]=lineColour(u.final.data()+y*W,n); }
    // parts that differ from the sky, as connected areas. keep: 1 = small (star) or touching that side (continues there as its mirror image)
    std::vector<uint8_t> seen(W*H,0),left(W*H,0),right(W*H,0); std::vector<int> st,part; auto diff=[&](int i){ return farOf(u.final[i],sky[i/W])>12; };
    for(int i0=0;i0<W*H;i0++){ if(seen[i0]||!diff(i0)) continue; part.clear(); st.assign(1,i0); seen[i0]=1; int lx=W,hx=0,ly=H,hy=0;
        while(!st.empty()){ int i=st.back(); st.pop_back(); part.push_back(i); int x=i%W,y=i/W; lx=std::min(lx,x);hx=std::max(hx,x);ly=std::min(ly,y);hy=std::max(hy,y);
            for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){ int X=x+dx,Y=y+dy; if(X<0||Y<0||X>=W||Y>=H) continue; int j=Y*W+X; if(!seen[j]&&diff(j)){ seen[j]=1; st.push_back(j); } } }
        const bool star=hx-lx<13&&hy-ly<13; for(int i:part){ left[i]=star?lx>9:lx==0; right[i]=star?hx<W-10:hx==W-1; } }
    for(int y=0;y<H;y++) for(int x=0;x<W;x++){ const int i=y*W+x; const uint32_t c=u.final[i]|0xFF000000u,s=sky[y]|0xFF000000u; const bool d=diff(i); uint32_t* q=o.data()+(size_t)y*W*3; q[W+x]=c; q[W-1-x]=!d||left[i]?c:s; q[W*3-1-x]=!d||right[i]?c:s; }
    return o;
}
}
