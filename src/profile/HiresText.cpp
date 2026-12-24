#include "HiresText.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
namespace duo {
static inline float sq(float x){return x*x;}
std::vector<uint32_t> smoothUpscale(const uint32_t* s,int w,int h,int sc,bool wrap)
{
    std::vector<uint32_t> out((size_t)w*sc*h*sc); const int SS=2; const float R=1.6f,S=1.f/(2*0.50f*0.50f);
    auto at=[&](int x,int y)->uint32_t{ if(wrap){x=(x+w)%w;y=(y+h)%h;} else if(x<0||y<0||x>=w||y>=h){ x=std::clamp(x,0,w-1);y=std::clamp(y,0,h-1);} uint32_t c=s[y*w+x]; return c>>24?c:0; };
    auto dist=[](uint32_t a,uint32_t b){ if((a>>24==0)!=(b>>24==0)) return 1000; int d=0; for(int k=0;k<24;k+=8) d+=std::abs(int(a>>k&255)-int(b>>k&255)); return d; };
    for(int oy=0;oy<h*sc;oy++)for(int ox=0;ox<w*sc;ox++){
        // flat area: copy
        const int px=ox/sc,py=oy/sc; uint32_t c0=at(px,py); bool flat=true; for(int j=-1;j<=1&&flat;j++)for(int i=-1;i<=1;i++) if(at(px+i,py+j)!=c0){flat=false;break;}
        if(flat){ out[(size_t)oy*w*sc+ox]=c0; continue; }
        float A=0,C[3]={0,0,0};
        for(int sy=0;sy<SS;sy++)for(int sx=0;sx<SS;sx++){
            float fx=(ox+(sx+.5f)/SS)/sc-.5f, fy=(oy+(sy+.5f)/SS)/sc-.5f; int bx=(int)std::floor(fx),by=(int)std::floor(fy);
            uint32_t col[16]; float wt[16]; int n=0;
            for(int j=-1;j<=2;j++)for(int i=-1;i<=2;i++){ float d=sq(bx+i-fx)+sq(by+j-fy); if(d>R*R) continue; float g=std::exp(-d*S); uint32_t c=at(bx+i,by+j); int k=0; while(k<n&&col[k]!=c)k++; if(k==n){col[n]=c;wt[n++]=0;} wt[k]+=g; }
            // regions: colours close to each other support one another, so shading does not break an outline apart
            int best=0; float bw=-1; for(int a=0;a<n;a++){ float t=0; for(int b=0;b<n;b++){ int d=dist(col[a],col[b]); if(d<72) t+=wt[b]*(1-d/72.f); } if(t>bw){bw=t;best=a;} }
            float cw=0,c3[3]={0,0,0}; for(int b=0;b<n;b++){ int d=dist(col[best],col[b]); if(d<72){ float q=wt[b]*(1-d/72.f); cw+=q; for(int k=0;k<3;k++) c3[k]+=q*(col[b]>>(8*k)&255); } }
            float a=(col[best]>>24)/255.f; A+=a; for(int k=0;k<3;k++) C[k]+=a*c3[k]/cw; }
        uint32_t o=0; if(A>0){ for(int k=0;k<3;k++) o|=(uint32_t)std::clamp(C[k]/A+.5f,0.f,255.f)<<(8*k); } o|=(uint32_t)(A/(SS*SS)*255+.5f)<<24; out[(size_t)oy*w*sc+ox]=o; }
    return out;
}
std::vector<float> renderGlyph(const uint16_t* rows,int w,int h,int sc,int pad)
{
    const int W=(w+2*pad)*sc,H=(h+2*pad)*sc; std::vector<float> out((size_t)W*H,0.f);
    auto on=[&](int x,int y){return x>=0&&y>=0&&x<w&&y<h&&(rows[y]>>x&1);};
    auto blk=[&](int x,int y){return on(x,y)&&on(x+1,y)&&on(x,y+1)&&on(x+1,y+1);};
    int px=0,solid=0; for(int y=0;y<h;y++)for(int x=0;x<w;x++) if(on(x,y)){px++; if(blk(x,y)||blk(x-1,y)||blk(x,y-1)||blk(x-1,y-1))solid++;}
    if(solid*100>px*45){ // bold or pictographic glyph: area-preserving smooth contour
        const float S=1/(2*0.55f*0.55f);
        for(int oy=0;oy<H;oy++)for(int ox=0;ox<W;ox++){ float fx=(ox+.5f)/sc-pad-.5f,fy=(oy+.5f)/sc-pad-.5f; int bx=(int)std::floor(fx),by=(int)std::floor(fy); float a=0,t=0; for(int j=-1;j<=2;j++)for(int i=-1;i<=2;i++){ float g=std::exp(-(sq(bx+i-fx)+sq(by+j-fy))*S); t+=g; if(on(bx+i,by+j))a+=g; }
            out[(size_t)oy*W+ox]=std::clamp((a/t-.47f)*sc*0.75f+.5f,0.f,1.f); }
        return out; }
    // stroke font: rebuild the pen path through the pixel centres, relax staircases, keep true corners and ends, draw round strokes
    struct N{float x,y,ox,oy; std::vector<int> e; bool fix=false;}; std::vector<N> n; std::vector<int> id((size_t)w*h,-1);
    for(int y=0;y<h;y++)for(int x=0;x<w;x++) if(on(x,y)){ id[y*w+x]=(int)n.size(); n.push_back({float(x),float(y),float(x),float(y),{},false}); }
    auto link=[&](int a,int b){n[a].e.push_back(b);n[b].e.push_back(a);};
    for(int y=0;y<h;y++)for(int x=0;x<w;x++) if(on(x,y)){ int a=id[y*w+x]; if(on(x+1,y))link(a,id[y*w+x+1]); if(on(x,y+1))link(a,id[(y+1)*w+x]);
        if(on(x+1,y+1)&&!on(x+1,y)&&!on(x,y+1))link(a,id[(y+1)*w+x+1]); if(on(x-1,y+1)&&!on(x-1,y)&&!on(x,y+1))link(a,id[(y+1)*w+x-1]); }
    for(auto& p:n){ if(p.e.size()!=2){p.fix=true;continue;} auto&a=n[p.e[0]];auto&b=n[p.e[1]]; float ax=a.ox-p.ox,ay=a.oy-p.oy,bx=b.ox-p.ox,by=b.oy-p.oy; if(ax*bx+ay*by==0&&(ax==0||ay==0)) p.fix=true; }  // right angle
    // junctions may still slide a little: only ends and corners are pinned hard
    for(int it=0;it<24;it++){ const float l=it&1?-0.53f:0.5f; std::vector<std::pair<float,float>> d(n.size()); for(size_t i=0;i<n.size();i++){ auto&p=n[i]; if(p.fix)continue; auto&a=n[p.e[0]];auto&b=n[p.e[1]]; d[i]={((a.x+b.x)/2-p.x)*l,((a.y+b.y)/2-p.y)*l}; }
        for(size_t i=0;i<n.size();i++){ auto&p=n[i]; if(p.fix)continue; p.x=std::clamp(p.x+d[i].first,p.ox-.5f,p.ox+.5f); p.y=std::clamp(p.y+d[i].second,p.oy-.5f,p.oy+.5f);} }
    struct Seg{float ax,ay,bx,by;}; std::vector<Seg> segs;
    auto other=[&](int p,int from){ return n[p].fix||n[p].e.size()!=2?-1:(n[p].e[0]==from?n[p].e[1]:n[p].e[0]); };
    for(int i=0;i<(int)n.size();i++){ if(n[i].e.empty()) segs.push_back({n[i].x,n[i].y,n[i].x,n[i].y});
        for(int j:n[i].e) if(j>i){ int p0=other(i,j),p3=other(j,i); auto P=[&](int k,int alt,int alt2,bool xx){ return k>=0?(xx?n[k].x:n[k].y):(xx?2*n[alt].x-n[alt2].x:2*n[alt].y-n[alt2].y); };
            float x0=P(p0,i,j,true),y0=P(p0,i,j,false),x3=P(p3,j,i,true),y3=P(p3,j,i,false),x1=n[i].x,y1=n[i].y,x2=n[j].x,y2=n[j].y; float lx=x1,ly=y1;
            for(int k=1;k<=5;k++){ float t=k/5.f,t2=t*t,t3=t2*t; auto cr=[&](float a,float b,float c,float d){return .5f*((2*b)+(-a+c)*t+(2*a-5*b+4*c-d)*t2+(-a+3*b-3*c+d)*t3);}; float x=cr(x0,x1,x2,x3),y=cr(y0,y1,y2,y3); segs.push_back({lx,ly,x,y}); lx=x;ly=y; } } }
    const float r=0.56f; std::vector<float> D((size_t)W*H,9.f);
    auto splat=[&](const Seg& s){ int x0=std::max(0,int((std::min(s.ax,s.bx)+pad-1)*sc)),x1=std::min(W-1,int((std::max(s.ax,s.bx)+pad+2)*sc)),y0=std::max(0,int((std::min(s.ay,s.by)+pad-1)*sc)),y1=std::min(H-1,int((std::max(s.ay,s.by)+pad+2)*sc));
        float dx=s.bx-s.ax,dy=s.by-s.ay,L=dx*dx+dy*dy; for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){ float fx=(x+.5f)/sc-pad-.5f-s.ax,fy=(y+.5f)/sc-pad-.5f-s.ay; float t=L>0?std::clamp((fx*dx+fy*dy)/L,0.f,1.f):0; float d=std::sqrt(sq(fx-t*dx)+sq(fy-t*dy)); float& q=D[(size_t)y*W+x]; if(d<q)q=d; } };
    for(auto&s:segs) splat(s);
    for(int y=0;y<h;y++)for(int x=0;x<w;x++) if(blk(x,y)) for(int k=0;k<=4;k++) splat({x+0.f,y+k/4.f,x+1.f,y+k/4.f});
    for(size_t i=0;i<out.size();i++) out[i]=std::clamp((r-D[i])*sc+.5f,0.f,1.f);
    return out;
}
static inline uint16_t c15(uint32_t c){ return (c>>3&31)|((c>>11&31)<<5)|((c>>19&31)<<10); }
void HiresText::finish()
{
    for(auto&b:buckets)b.clear();
    for(size_t i=0;i<glyphs.size();i++){ auto&g=glyphs[i]; if(!g.pixels) continue; uint32_t r0=g.rows[g.anchor],r1=g.anchor+1<g.h?g.rows[g.anchor+1]:0; bool k1=g.anchor+1<g.h;
        for(int k=0;k<64;k++){ int a=k&7,b=k>>3,known=(1<<std::min(3,g.w+1))-1; if((a&known)!=(int)(r0&known)) continue; if(k1&&(b&known)!=(int)(r1&known)) continue; buckets[k].push_back((uint16_t)i); } }
    iconKeys.clear();
    for(size_t i=0;i<icons.size();i++){ auto&ic=icons[i]; // most varied run of 6 opaque pixels
        int bs=0,bx=0,by=0; for(int y=0;y<ic.h;y++)for(int x=0;x+6<=ic.w;x++){ int v=1; bool ok=true; for(int k=0;k<6;k++){ int c=ic.idx[y*ic.w+x+k]; if(!c){ok=false;break;} if(k&&c!=ic.idx[y*ic.w+x+k-1])v+=2; } if(ok&&v>bs){bs=v;bx=x;by=y;} }
        if(bs<5) continue;
        for(size_t p=0;p<palettes.size();p++){ uint64_t key=0; for(int k=0;k<6;k++) key=key*0x100000001b3ull^c15(palettes[p][ic.idx[by*ic.w+bx+k]]); auto&v=iconKeys[key]; bool dup=false; for(auto&e:v) if(e.icon==i) dup=true; if(!dup) v.push_back({(uint16_t)i,(uint8_t)p,(uint8_t)bx,(uint8_t)by}); } }
}
std::vector<HiresText::Found> HiresText::findText(const uint32_t* img,int w,int h) const
{
    std::vector<Found> res; if(glyphs.empty()||w<4||h<6||w>1024) return res;
    std::unordered_map<uint32_t,int> cnt; for(int i=0,n=w*h;i<n;){ uint32_t c=img[i]; int j=i+1; while(j<n&&img[j]==c)j++; cnt[c]+=j-i; i=j; if(cnt.size()>1500) return res; }
    struct Cand{int g,x,y; bool dead=false;}; const int stride=(w+63+64)/64+1; std::vector<uint64_t> bits; std::vector<uint8_t> used;
    for(auto&[c,n]:cnt){ if(n<10||n>w*h*2/5) continue;
        bits.assign((size_t)stride*(h+34),0); auto row=[&](int y){return &bits[(size_t)(y+17)*stride];}; // 32 columns / 17 rows of margin
        for(int y=0;y<h;y++){ auto*r=row(y); for(int x=0;x<w;x++) if(img[y*w+x]==c) r[(x+32)>>6]|=1ull<<((x+32)&63); }
        auto get=[&](int x,int y)->uint32_t{ x+=32; const uint64_t* r=row(y)+(x>>6); int s=x&63; uint64_t v=r[0]>>s; if(s>40) v|=r[1]<<(64-s); return (uint32_t)v; };
        std::vector<Cand> cand;
        for(int y=0;y<h;y++) for(int x=0;x<w;x++){ uint32_t r0; if(img[y*w+x]!=c) continue; if(x&&img[y*w+x-1]==c) continue; r0=get(x,y); uint32_t r1=y+1<h?get(x,y+1):0;
            for(int gi:buckets[(r0&7)|(r1&7)<<3]){ auto&g=glyphs[gi]; int ty=y-g.anchor; if(ty<-1||ty+g.h>h+1||x+g.w>w) continue; const uint32_t m=(1u<<(g.w+1))-1; bool ok=true; for(int r=0;r<g.h;r++) if((get(x,ty+r)&m)!=g.rows[r]||(get(x-1,ty+r)&1)){ok=false;break;} if(!ok) continue;
                uint32_t im=(1u<<g.w)-1; if((get(x,ty-1)&im)||(get(x,ty+g.h)&im)){ if(g.pixels<9) continue; }
                cand.push_back({gi,x,ty}); } }
        if(cand.empty()) continue;
        // marks such as comma and accent share a shape: prefer the reading that sits on a line of clear letters
        std::unordered_map<int,int> line; for(auto&k:cand) if(glyphs[k.g].pixels>=9) line[(k.y-glyphs[k.g].oy+64)*16+glyphs[k.g].font]+=glyphs[k.g].pixels; auto lw=[&](const Cand&k){ auto i=line.find((k.y-glyphs[k.g].oy+64)*16+glyphs[k.g].font); return i==line.end()?0:i->second; };
        std::stable_sort(cand.begin(),cand.end(),[&](auto&a,auto&b){ int pa=glyphs[a.g].pixels,pb=glyphs[b.g].pixels; return pa!=pb?pa>pb:lw(a)>lw(b); });
        used.assign((size_t)w*h,0); std::vector<Cand> acc;
        for(auto&k:cand){ auto&g=glyphs[k.g]; bool ov=false; for(int r=0;r<g.h&&!ov;r++)for(int q=0;q<g.w;q++) if(g.rows[r]>>q&1){ int yy=k.y+r; if(yy<0||yy>=h)continue; if(used[yy*w+k.x+q]){ov=true;break;} } if(ov) continue;
            // text sits on a plain background
            uint32_t bg[4]; int nb=0; bool noisy=false; if(g.pixels<40) for(int r=0;r<g.h&&!noisy;r++)for(int q=0;q<g.w;q++) if(!(g.rows[r]>>q&1)){ int yy=k.y+r; if(yy<0||yy>=h)continue; uint32_t v=img[yy*w+k.x+q]; int z=0; while(z<nb&&bg[z]!=v)z++; if(z==nb){ if(nb==4){noisy=true;break;} bg[nb++]=v; } } if(noisy) continue;
            for(int r=0;r<g.h;r++)for(int q=0;q<g.w;q++) if(g.rows[r]>>q&1){ int yy=k.y+r; if(yy>=0&&yy<h) used[yy*w+k.x+q]=1; } acc.push_back(k); }
        // a glyph counts when it belongs to a line: same font and cell top, close neighbours
        for(size_t i=0;i<acc.size();i++){ auto&g=glyphs[acc[i].g]; int top=acc[i].y-g.oy,sum=0,mates=0; for(auto&o:acc){ auto&q=glyphs[o.g]; if(q.font!=g.font||o.y-q.oy!=top) continue; if(std::abs(o.x-acc[i].x)>40) continue; sum+=q.pixels; mates++; }
            int big=0; for(auto&o:acc){ auto&q=glyphs[o.g]; if(q.font==g.font&&o.y-q.oy==top&&std::abs(o.x-acc[i].x)<=40&&q.pixels>=9&&q.code>32&&q.code<127&&std::isalnum(q.code)) big++; }
            if(big&&((mates>=2&&sum>=22)||(mates==1&&g.pixels>=13&&g.w>=4&&g.h>=8))) res.push_back({acc[i].g,acc[i].x,acc[i].y,c}); } }
    std::sort(res.begin(),res.end(),[&](auto&a,auto&b){ int ta=a.y-glyphs[a.glyph].oy,tb=b.y-glyphs[b.glyph].oy; return ta!=tb?ta<tb:a.x<b.x; });
    return res;
}
std::vector<HiresText::FoundIcon> HiresText::findIcons(const uint32_t* img,int w,int h) const
{
    std::vector<FoundIcon> r; if(iconKeys.empty()) return r; std::vector<uint8_t> used((size_t)w*h,0);
    for(int y=0;y<h;y++){ const uint32_t* s=img+(size_t)y*w; for(int x=0;x+6<=w;x++){ if(s[x]==s[x+1]&&s[x+1]==s[x+2]&&s[x+2]==s[x+3]) continue; uint64_t key=0; for(int k=0;k<6;k++) key=key*0x100000001b3ull^c15(s[x+k]); auto it=iconKeys.find(key); if(it==iconKeys.end()) continue;
        int best=-1,bn=0; for(size_t e=0;e<it->second.size();e++){ auto&k=it->second[e]; auto&ic=icons[k.icon]; int X=x-k.x,Y=y-k.y; if(X<-2||Y<-2||X+ic.w>w+2||Y+ic.h>h+2) continue; auto&pal=palettes[k.pal]; int n=0,bad=0; for(int j=0;j<ic.h&&bad<=6;j++)for(int i=0;i<ic.w;i++){ int c=ic.idx[j*ic.w+i]; if(!c) continue; int xx=X+i,yy=Y+j; if(xx<0||yy<0||xx>=w||yy>=h) continue; n++; if(c15(img[yy*w+xx])!=c15(pal[c])) bad++; }
            if(bad<=std::min(6,n/24)&&n-bad>bn&&n>30){bn=n-bad;best=(int)e;} }
        if(best<0) continue; auto&k=it->second[best]; int X=x-k.x,Y=y-k.y; int cx=std::clamp(X+8,0,w-1),cy=std::clamp(Y+8,0,h-1); if(used[cy*w+cx]) continue; for(int j=0;j<16;j++)for(int i=0;i<16;i++) if(X+i>=0&&X+i<w&&Y+j>=0&&Y+j<h) used[(Y+j)*w+X+i]=1; r.push_back({k.icon,k.pal,X,Y}); } }
    return r;
}
void HiresText::erase(std::vector<uint32_t>& img,int w,int h,const std::vector<uint8_t>& mask)
{
    std::vector<uint8_t> m=mask; for(int pass=0;pass<24;pass++){ std::vector<std::pair<int,uint32_t>> set; bool left=false;
        for(int y=0;y<h;y++)for(int x=0;x<w;x++) if(m[y*w+x]){ uint32_t c[25]; int n[25],k=0; for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){ int X=x+i,Y=y+j; if(X<0||Y<0||X>=w||Y>=h||m[Y*w+X]) continue; uint32_t v=img[Y*w+X]; int z=0; while(z<k&&c[z]!=v)z++; if(z==k){c[k]=v;n[k++]=0;} n[z]+=(i&&j)?2:3; } if(!k){left=true;continue;} int b=0; for(int z=1;z<k;z++) if(n[z]>n[b])b=z; set.push_back({y*w+x,c[b]}); }
        for(auto&s:set){img[s.first]=s.second;m[s.first]=0;} if(!left) break; }
}
TexPtr HiresText::iconImage(int i,int p) const
{
    auto&ic=icons[i]; if(ic.hires) return ic.hires; std::lock_guard l(mx); auto&slot=iconCache[(uint32_t)i<<8|p]; if(slot) return slot;
    const int P=2; int w=ic.w+2*P,h=ic.h+2*P; std::vector<uint32_t> s((size_t)w*h,0); for(int y=0;y<ic.h;y++)for(int x=0;x<ic.w;x++){ int c=ic.idx[y*ic.w+x]; if(c) s[(y+P)*w+x+P]=palettes[p][c]|0xFF000000u; }
    auto t=std::make_shared<CapTexture>(); const int S=8; t->rgba=smoothUpscale(s.data(),w,h,S); t->w=w*S; t->h=h*S; t->hasAlpha=t->translucent=true; t->tag="icon:"+ic.name;
    // soft dark contour so the redrawn icon separates from the background like the original pixel outline does
    { int W=t->w,H=t->h; std::vector<uint8_t> a((size_t)W*H); for(size_t k=0;k<a.size();k++)a[k]=t->rgba[k]>>24; const int R=4; for(int y=0;y<H;y++)for(int x=0;x<W;x++){ uint32_t&c=t->rgba[(size_t)y*W+x]; int al=c>>24; if(al==255) continue; float best=0; for(int j=-R;j<=R;j++)for(int q=-R;q<=R;q++){ int X=x+q,Y=y+j; if(X<0||Y<0||X>=W||Y>=H) continue; float d=std::sqrt(float(q*q+j*j)); if(d>R) continue; best=std::max(best,a[(size_t)Y*W+X]/255.f*std::clamp(R-d,0.f,1.f)); }
            float oa=best*0.55f,ca=al/255.f,na=ca+oa*(1-ca); if(na<=0) continue; uint32_t o=0; const float dk[3]={52,38,30}; for(int k=0;k<3;k++) o|=(uint32_t)(((c>>(8*k)&255)*ca+dk[k]*oa*(1-ca))/na+.5f)<<(8*k); c=o|(uint32_t)(na*255+.5f)<<24; } }
    t->hash=texHash(t->w,t->h,t->rgba.data()); slot=t; return slot;
}
static void col4(uint32_t c,float* o){ for(int k=0;k<3;k++) o[k]=(c>>(8*k)&255)/255.f; o[3]=1; }
std::shared_ptr<const Overlay2D> HiresText::process(const CapScreen& s,bool text,bool icn) const
{
    const auto& src=s.has3D?s.above:s.final; uint64_t key=0x9E3779B97F4A7C15ull*(1+text+2*icn+4*s.has3D); { const uint64_t* q=(const uint64_t*)src.data(); for(size_t i=0;i<src.size()/2;i++){ key=(key^q[i])*0x9FB21C651E98DF25ull; key^=key>>32; } }
    { std::lock_guard l(mx); for(auto&c:cache) if(c.first==key) return c.second; }
    auto o=std::make_shared<Overlay2D>(); std::vector<uint8_t> mask; const int W=256,H=192;
    std::vector<Found> f; std::vector<FoundIcon> fi; if(text) f=findText(src.data(),W,H); if(icn) fi=findIcons(src.data(),W,H);
    if(!f.empty()||!fi.empty()){ mask.assign(W*H,0); o->changed=true;
        for(auto&k:fi){ auto&ic=icons[k.icon]; for(int y=0;y<ic.h;y++)for(int x=0;x<ic.w;x++) if(ic.idx[y*ic.w+x]&&k.x+x>=0&&k.x+x<W&&k.y+y>=0&&k.y+y<H) mask[(k.y+y)*W+k.x+x]=1; HiSprite sp; sp.tex=iconImage(k.icon,k.palette); const float P=ic.hires?0:2; sp.x=k.x-P;sp.y=k.y-P;sp.w=ic.w+2*P;sp.h=ic.h+2*P;sp.u1=sp.v1=1; o->sprites.push_back(sp); o->icons++; }
        for(auto&k:f){ auto&g=glyphs[k.glyph]; bool covered=false; for(int y=0;y<g.h;y++)for(int x=0;x<g.w;x++) if(g.rows[y]>>x&1){ int Y=k.y+y; if(Y<0||Y>=H) continue; mask[Y*W+k.x+x]=1; } (void)covered; HiSprite sp; sp.glyph=true; sp.x=k.x-kPad;sp.y=k.y-kPad;sp.w=g.w+2*kPad;sp.h=g.h+2*kPad;sp.u0=g.u0;sp.v0=g.v0;sp.u1=g.u1;sp.v1=g.v1; col4(k.color,sp.color); o->sprites.push_back(sp); o->glyphs++; }
        o->above.assign(src.begin(),src.end()); erase(o->above,W,H,mask); }
    std::lock_guard l(mx); if(cache.size()>=6) cache.erase(cache.begin()); cache.push_back({key,o}); return o;
}
TexPtr HiresText::replaceTexture(const CapTexture& t) const
{
    { std::lock_guard l(mx); auto i=texCache.find(t.hash); if(i!=texCache.end()) return i->second; }
    TexPtr r; if(t.w>=16&&t.h>=8){ auto f=findText(t.rgba.data(),t.w,t.h); int px=0; for(auto&k:f) px+=glyphs[k.glyph].pixels; if(f.size()>=2&&px>=40){ const int S=4; std::vector<uint32_t> b=t.rgba; std::vector<uint8_t> m((size_t)t.w*t.h,0); for(auto&k:f){auto&g=glyphs[k.glyph]; for(int y=0;y<g.h;y++)for(int x=0;x<g.w;x++) if((g.rows[y]>>x&1)&&k.y+y>=0&&k.y+y<t.h) m[(k.y+y)*t.w+k.x+x]=1;} erase(b,t.w,t.h,m);
            auto o=std::make_shared<CapTexture>(); o->w=t.w*S;o->h=t.h*S;o->rgba=smoothUpscale(b.data(),t.w,t.h,S);o->hasAlpha=true;o->translucent=true;o->tag="text";
            for(auto&k:f){auto&g=glyphs[k.glyph]; auto cv=renderGlyph(g.rows,g.w,g.h,S,1); int gw=(g.w+2)*S,gh=(g.h+2)*S; for(int y=0;y<gh;y++)for(int x=0;x<gw;x++){ float a=cv[y*gw+x]; int X=(k.x-1)*S+x,Y=(k.y-1)*S+y; if(a<=0||X<0||Y<0||X>=o->w||Y>=o->h) continue; uint32_t&d=o->rgba[(size_t)Y*o->w+X]; float da=(d>>24)/255.f,na=a+da*(1-a); uint32_t q=0; for(int c=0;c<3;c++) q|=(uint32_t)(((k.color>>(8*c)&255)*a+(d>>(8*c)&255)*da*(1-a))/na+.5f)<<(8*c); d=q|(uint32_t)(na*255+.5f)<<24; } }
            o->hash=texHash(o->w,o->h,o->rgba.data()); r=o; } }
    std::lock_guard l(mx); if(texCache.size()>4096) texCache.clear(); texCache[t.hash]=r; return r;
}
std::string HiresText::textOf(const std::vector<Found>& f) const
{
    std::string s; int top=-99,ex=0; for(auto&k:f){ auto&g=glyphs[k.glyph]; int t=k.y-g.oy; if(top!=-99&&t!=top) s+='\n'; else if(!s.empty()&&k.x-ex>4) s+=' '; top=t; ex=k.x+g.w; if(g.code<128) s+=(char)g.code; else { s+=(char)(0xC0|g.code>>6&31); s+=(char)(0x80|(g.code&63)); } } return s;
}
}
