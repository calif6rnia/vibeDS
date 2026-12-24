#include "HiresText.h"
#include "FlexGlyph.h"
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
// Pixel picture -> outlines -> picture. Pixels of like colour are joined (diagonals too), the borders between unlike ones become closed curves that are relaxed
// and drawn at the new size. Unlike a filter this has no memory of the pixel grid: lines keep their width and curves stay curves.
std::vector<uint32_t> vectorUpscale(const uint32_t* s,int w,int h,int sc)
{
    auto at=[&](int x,int y)->uint32_t{ if(x<0||y<0||x>=w||y>=h) return 0; uint32_t c=s[y*w+x]; return c>>24?c:0; };
    auto dist=[](uint32_t a,uint32_t b){ if((a>>24==0)!=(b>>24==0)) return 1000; int d=0; for(int k=0;k<24;k+=8) d+=std::abs(int(a>>k&255)-int(b>>k&255)); return d; }; const int T=60;
    auto rim=[&](int x,int y){ const uint32_t c=at(x,y); return c&&(c&255)+(c>>8&255)+(c>>16&255)<345&&(!at(x-1,y)||!at(x+1,y)||!at(x,y-1)||!at(x,y+1)); }; // dark pixels of the drawn outline are one line, also where the artist mixed two tones
    auto sim=[&](int x,int y,int X,int Y){ const int d=dist(at(x,y),at(X,Y)); return d<=T||(d<=190&&rim(x,y)&&rim(X,Y)); };
    const int cw=w+1,ch=h+1; std::vector<uint8_t> L((size_t)cw*ch,0); // corner links: 1 = top left with bottom right, 2 = top right with bottom left
    auto valence=[&](int x,int y){ int n=0; for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++) if((i||j)&&sim(x,y,x+i,y+j)) n++; return n; };
    auto curve=[&](int x,int y,int X,int Y){ int len=1; for(int e=0;e<2;e++){ int px=e?X:x,py=e?Y:y,cx=e?x:X,cy=e?y:Y; for(int k=0;k<12;k++){ if(valence(cx,cy)!=2) break; int nx=0,ny=0; bool f=false; for(int j=-1;j<=1&&!f;j++)for(int i=-1;i<=1;i++) if((i||j)&&!(cx+i==px&&cy+j==py)&&sim(cx,cy,cx+i,cy+j)){nx=cx+i;ny=cy+j;f=true;break;} if(!f) break; px=cx;py=cy;cx=nx;cy=ny;len++; } } return len; };
    auto area=[&](int x,int y){ std::vector<uint8_t> v(64,0); std::vector<std::pair<int,int>> q{{x,y}}; v[3*8+3]=1; const int ox=x-3,oy=y-3; for(size_t i=0;i<q.size();i++) for(int j=-1;j<=1;j++)for(int k=-1;k<=1;k++){ int X=q[i].first+k,Y=q[i].second+j; if(X<ox||Y<oy||X>=ox+8||Y>=oy+8||v[(Y-oy)*8+X-ox]||!sim(q[i].first,q[i].second,X,Y)) continue; v[(Y-oy)*8+X-ox]=1; q.push_back({X,Y}); } return (int)q.size(); };
    for(int y=0;y<ch;y++)for(int x=0;x<cw;x++){ const bool a=sim(x-1,y-1,x,y),b=sim(x,y-1,x-1,y); if(a!=b){ auto dot1=[&](int X,int Y){ if(!at(X,Y)) return false; int m=0; for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++) if((i||j)&&at(X+i,Y+j)&&dist(at(X,Y),at(X+i,Y+j))>=220) m++; return m>=6; }; if(a?dot1(x,y-1)||dot1(x-1,y):dot1(x-1,y-1)||dot1(x,y)) continue; /* a single dot keeps its size */ L[y*cw+x]=a?1:2; continue; } if(!a||sim(x-1,y-1,x,y-1)) continue; // two crossing lines: keep the longer, thinner one together
        int wa=curve(x-1,y-1,x,y)-curve(x,y-1,x-1,y)+area(x,y-1)-area(x-1,y-1); if(valence(x-1,y-1)==1||valence(x,y)==1) wa+=5; if(valence(x,y-1)==1||valence(x-1,y)==1) wa-=5; if(!(at(x,y)>>24)) wa-=20; if(!(at(x-1,y)>>24)) wa+=20; L[y*cw+x]=wa>=0?1:2; }
    struct N{ float x,y,ox,oy; int e[4]={-1,-1,-1,-1},n=0; }; std::vector<N> n((size_t)cw*ch*2+(size_t)cw*ch*2); const int V0=cw*ch*2,H0=V0+cw*ch; // corner nodes, middles of vertical and of horizontal borders
    for(int y=0;y<ch;y++)for(int x=0;x<cw;x++){ const int l=L[y*cw+x]; const float q=l?.25f:0; for(int k=0;k<2;k++){ N& p=n[(y*cw+x)*2+k]; p.ox=x+(l==1?q:-q)*(k?-1:1); p.oy=y-q*(k?-1:1); p.x=p.ox;p.y=p.oy; } }
    auto node=[&](int x,int y,int k){ return (y*cw+x)*2+(L[y*cw+x]?k:0); }; std::vector<uint8_t> vis(n.size(),0);
    auto join=[&](int m,int a,int b){ N& p=n[m]; p.ox=p.x=(n[a].ox+n[b].ox)/2; p.oy=p.y=(n[a].oy+n[b].oy)/2; vis[m]=1; for(int q:{a,b}){ if(n[q].n<4) n[q].e[n[q].n++]=m; p.e[p.n++]=q; } };
    for(int y=0;y<h;y++)for(int x=0;x<=w;x++) if(!sim(x-1,y,x,y)) join(V0+y*cw+x,node(x,y,1),node(x,y+1,0)); // left/right neighbours: k of the lower pair at the upper corner, of the upper pair at the lower one
    for(int y=0;y<=h;y++)for(int x=0;x<w;x++) if(!sim(x,y-1,x,y)) join(H0+y*cw+x,node(x,y,L[y*cw+x]==1?0:1),node(x+1,y,L[y*cw+x+1]==1?1:0));
    std::vector<int> con(n.size(),0); for(int y=0;y<=h;y++)for(int x=0;x<=w;x++){ con[V0+y*cw+x]=dist(at(x-1,y),at(x,y)); con[H0+y*cw+x]=dist(at(x,y-1),at(x,y)); } // where three colours meet the strongest border runs on, the weak one ends there
    std::vector<float> lim(n.size(),.52f); for(size_t i=0;i<n.size();i++) if(n[i].n==2){ int run[2]={0,0}; float dx[2],dy[2]; for(int k=0;k<2;k++){ int a=(int)i,b=n[i].e[k]; dx[k]=n[b].ox-n[a].ox;dy[k]=n[b].oy-n[a].oy; for(;run[k]<5;){ run[k]++; if(n[b].n!=2) break; const int c=n[b].e[0]==a?n[b].e[1]:n[b].e[0]; if(std::fabs((n[c].ox-n[b].ox)*dy[k]-(n[c].oy-n[b].oy)*dx[k])>1e-4f) break; a=b;b=c; } } if(run[0]>=4&&run[1]>=4&&std::fabs(dx[0]*dx[1]+dy[0]*dy[1])<1e-4f) lim[i]=.07f; } for(int y=0;y<h;y++)for(int x=0;x<w;x++) if(at(x,y)&&valence(x,y)<=1) for(int k=0;k<8;k++){ float& l=lim[((y+(k>>1&1))*cw+x+(k&1))*2+(k>>2)]; l=std::min(l,.17f); if(k<2) lim[V0+y*cw+x+k]=std::min(lim[V0+y*cw+x+k],.17f); else if(k<4) lim[H0+(y+k-2)*cw+x]=std::min(lim[H0+(y+k-2)*cw+x],.17f); } // single dots and line ends do not shrink away; true corners of boxes and digits stay
    for(int it=0;it<140;it++){ const float l=it&1?-.505f:.5f; std::vector<std::pair<float,float>> d(n.size(),{0.f,0.f}); for(size_t i=0;i<n.size();i++){ N& p=n[i]; if(p.n<2||p.n>4) continue; int a=p.e[0],b=p.e[1]; if(p.n>2){ int u=0,v=1,z=-1; for(int k=2;k<p.n;k++){ if(con[p.e[k]]>con[p.e[u]]){z=std::max(z,con[p.e[v]]);v=u;u=k;} else if(con[p.e[k]]>con[p.e[v]]){z=std::max(z,con[p.e[v]]);v=k;} else z=std::max(z,con[p.e[k]]); } if(con[p.e[v]]<con[p.e[u]]) std::swap(u,v); a=p.e[u];b=p.e[v]; z=0; const int lo=std::min(con[a],con[b]); for(int k=0;k<p.n;k++) if(k!=u&&k!=v) z=std::max(z,con[p.e[k]]); if(p.n==4&&lo<z*3/2) continue; if(p.n==3&&lo<z*3/2){ float best=2; for(int u=0;u<3;u++)for(int v=u+1;v<3;v++){ float ax=n[p.e[u]].x-p.x,ay=n[p.e[u]].y-p.y,bx=n[p.e[v]].x-p.x,by=n[p.e[v]].y-p.y,c=(ax*bx+ay*by)/std::sqrt((ax*ax+ay*ay)*(bx*bx+by*by)+1e-9f); if(c<best){best=c;a=p.e[u];b=p.e[v];} } } } d[i]={((n[a].x+n[b].x)/2-p.x)*l,((n[a].y+n[b].y)/2-p.y)*l}; }
        for(size_t i=0;i<n.size();i++){ N& p=n[i]; p.x=std::clamp(p.x+d[i].first,p.ox-lim[i],p.ox+lim[i]); p.y=std::clamp(p.y+d[i].second,p.oy-lim[i],p.oy+lim[i]); } }
    const int SS=4,W=w*sc,H=h*sc; std::vector<float> A((size_t)W*H,0),C((size_t)W*H*3,0); std::vector<std::pair<float,float>> P; std::vector<float> xs;
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){ const uint32_t c=at(x,y); if(!(c>>24)) continue; P.clear(); auto add=[&](int i){ P.push_back({n[i].x,n[i].y}); };
        // clockwise; a cell that takes part in the diagonal link of a corner owns both split points, the others one
        { int l=L[y*cw+x],b=(y*cw+x)*2; if(!l)add(b); else if(l==1){add(b+1);add(b);} else add(b+1); } if(vis[H0+y*cw+x]) add(H0+y*cw+x);
        { int l=L[y*cw+x+1],b=(y*cw+x+1)*2; if(!l)add(b); else if(l==2){add(b);add(b+1);} else add(b+1); } if(vis[V0+y*cw+x+1]) add(V0+y*cw+x+1);
        { int l=L[(y+1)*cw+x+1],b=((y+1)*cw+x+1)*2; if(!l)add(b); else if(l==1){add(b);add(b+1);} else add(b); } if(vis[H0+(y+1)*cw+x]) add(H0+(y+1)*cw+x);
        { int l=L[(y+1)*cw+x],b=((y+1)*cw+x)*2; if(!l)add(b); else if(l==2){add(b+1);add(b);} else add(b); } if(vis[V0+y*cw+x]) add(V0+y*cw+x);
        float y0=1e9f,y1=-1e9f; for(auto&p:P){y0=std::min(y0,p.second);y1=std::max(y1,p.second);} const int F=sc*SS; const int r0=std::max(0,(int)std::ceil(y0*F-.5f)),r1=std::min(H*SS-1,(int)std::floor(y1*F-.5f));
        for(int r=r0;r<=r1;r++){ const float fy=(r+.5f)/F; xs.clear(); for(size_t i=0;i<P.size();i++){ auto&a=P[i];auto&b=P[(i+1)%P.size()]; if((a.second<=fy)!=(b.second<=fy)) xs.push_back(a.first+(fy-a.second)*(b.first-a.first)/(b.second-a.second)); } std::sort(xs.begin(),xs.end());
            for(size_t i=0;i+1<xs.size();i+=2) for(int q=std::max(0,(int)std::ceil(xs[i]*F-.5f));q<=std::min(W*SS-1,(int)std::ceil(xs[i+1]*F-.5f)-1);q++){ const float fx=(q+.5f)/F; float cw2=0,c3[3]={0,0,0}; for(int j=-1;j<=1;j++)for(int k=-1;k<=1;k++){ const uint32_t e=at(x+k,y+j); if(!e||!sim(x,y,x+k,y+j)) continue; float g=std::exp(-(sq(x+k+.5f-fx)+sq(y+j+.5f-fy))*1.9f); if(dist(c,e)>T) g*=(e&255)+(e>>8&255)+(e>>16&255)<(c&255)+(c>>8&255)+(c>>16&255)?6.f:.12f; /* the darker tone carries the outline */ cw2+=g; const float ink=rim(x+k,y+j)?g*.75f:g; for(int z=0;z<3;z++) c3[z]+=ink*(e>>(8*z)&255); } // the outline is drawn a little darker: it is thin and loses contrast when the picture is made smaller
                    const size_t o=(size_t)(r/SS)*W+q/SS; A[o]++; for(int z=0;z<3;z++) C[o*3+z]+=c3[z]/cw2; } } }
    std::vector<uint32_t> out((size_t)W*H,0); for(size_t i=0;i<out.size();i++) if(A[i]>0){ uint32_t o=(uint32_t)(std::min(1.f,A[i]/(SS*SS))*255+.5f)<<24; for(int z=0;z<3;z++) o|=(uint32_t)std::clamp(C[i*3+z]/A[i]+.5f,0.f,255.f)<<(8*z); out[i]=o; }
    for(int pass=0;pass<sc;pass++){ auto q=out; for(int y=0;y<H;y++)for(int x=0;x<W;x++){ if(q[(size_t)y*W+x]) continue; int m=0,c3[3]={0,0,0}; for(int j=-1;j<=1;j++)for(int k=-1;k<=1;k++){ const int X=x+k,Y=y+j; if(X<0||Y<0||X>=W||Y>=H) continue; const uint32_t e=q[(size_t)Y*W+X]; if(e){ m++; for(int z=0;z<3;z++)c3[z]+=e>>(8*z)&255; } } if(m) out[(size_t)y*W+x]=(uint32_t)(c3[0]/m)|(uint32_t)(c3[1]/m)<<8|(uint32_t)(c3[2]/m)<<16; } } // colour under the transparent border: no dark seam when the picture is made smaller
    { auto q=out; const int R=std::max(1,sc/4); for(int y=0;y<H;y++)for(int x=0;x<W;x++){ const uint32_t c=q[(size_t)y*W+x]; if(!(c>>24)) continue; int m=0,b[3]={0,0,0}; for(int j=-R;j<=R;j++)for(int k=-R;k<=R;k++){ const int X=std::clamp(x+k,0,W-1),Y=std::clamp(y+j,0,H-1); const uint32_t e=q[(size_t)Y*W+X]; m++; for(int z=0;z<3;z++)b[z]+=e>>(8*z)&255; } uint32_t o=c&0xFF000000u; for(int z=0;z<3;z++){ const float v=float(c>>(8*z)&255); o|=(uint32_t)std::clamp(v+(v-b[z]/float(m))*.6f+.5f,0.f,255.f)<<(8*z); } out[(size_t)y*W+x]=o; } } // makes up for the softness of drawing it smaller
    return out;
}
std::vector<float> renderGlyph(const uint16_t* rows,int w,int h,int sc,int pad){ return flexDraw(rows,w,h,sc,pad); }
static inline uint16_t c15(uint32_t c){ return (c>>3&31)|((c>>11&31)<<5)|((c>>19&31)<<10); }
void HiresText::finish()
{
    for(auto&b:buckets)b.clear();
    for(size_t i=0;i<glyphs.size();i++){ auto&g=glyphs[i]; if(!g.pixels) continue; uint32_t r0=g.rows[g.anchor],r1=g.anchor+1<g.h?g.rows[g.anchor+1]:0; bool k1=g.anchor+1<g.h;
        for(int k=0;k<64;k++){ int a=k&7,b=k>>3,known=(1<<std::min(3,g.w+1))-1; if((a&known)!=(int)(r0&known)) continue; if(k1&&(b&known)!=(int)(r1&known)) continue; buckets[k].push_back((uint16_t)i); } }
    iconKeys.clear();
    for(size_t i=0;i<icons.size();i++){ auto&ic=icons[i]; // most varied run of 6 opaque pixels
        int bs=0,bx=0,by=0; for(int y=0;y<ic.h;y++)for(int x=0;x+6<=ic.w;x++){ int v=1; bool ok=true; for(int k=0;k<6;k++){ int c=ic.idx[y*ic.w+x+k]; if(!c){ok=false;break;} if(k&&c!=ic.idx[y*ic.w+x+k-1])v+=2; } if(ok&&ic.idx[y*ic.w+x]==ic.idx[y*ic.w+x+1]&&ic.idx[y*ic.w+x]==ic.idx[y*ic.w+x+2]&&ic.idx[y*ic.w+x]==ic.idx[y*ic.w+x+3]) ok=false; /* findIcons skips plain runs */ if(ok&&v>bs){bs=v;bx=x;by=y;} }
        if(bs<5) continue;
        for(size_t p=0;p<palettes.size();p++){ uint64_t key=0; for(int k=0;k<6;k++) key=key*0x100000001b3ull^c15(palettes[p][ic.idx[by*ic.w+bx+k]]); auto&v=iconKeys[key]; bool dup=false; for(auto&e:v) if(e.icon==i&&palettes[e.pal]==palettes[p]) dup=true; /* other palettes can share the colours of this run */ if(!dup) v.push_back({(uint16_t)i,(uint8_t)p,(uint8_t)bx,(uint8_t)by}); } }
}
std::vector<HiresText::Found> HiresText::findText(const uint32_t* img,int w,int h) const
{
    std::vector<Found> res; if(glyphs.empty()||w<4||h<6||w>1024) return res;
    std::unordered_map<uint32_t,int> cnt; for(int i=0,n=w*h;i<n;){ uint32_t c=img[i]; int j=i+1; while(j<n&&img[j]==c)j++; cnt[c]+=j-i; i=j; if(cnt.size()>1500) return res; }
    struct Cand{int g,x,y; bool dead=false;}; const int stride=(w+63+64)/64+1; std::vector<uint8_t> used;
    // Every colour only visits its own runs of pixels: a night sky with snow has a hundred colours and changes in every frame.
    struct Run{ int x,y,n; }; std::unordered_map<uint32_t,std::vector<Run>> runs; for(auto&[c,n]:cnt) if(n>=10&&n<=w*h*2/5) runs[c].reserve(n/2+1); { std::vector<Run>* to=nullptr; uint32_t last=0; bool any=false; for(int y=0;y<h;y++) for(int x=0;x<w;){ const uint32_t c=img[y*w+x]; int j=x+1; while(j<w&&img[y*w+j]==c)j++; if(!any||c!=last){ auto i=runs.find(c); to=i==runs.end()?nullptr:&i->second; last=c; any=true; } if(to) to->push_back({x,y,j-x}); x=j; } }
    std::vector<uint64_t> bits((size_t)stride*(h+34),0); const std::vector<Run>* before=nullptr;
    for(auto&[c,n]:cnt){ if(n<10||n>w*h*2/5) continue; const auto& own=runs[c];
        auto row=[&](int y){return &bits[(size_t)(y+17)*stride];}; // 32 columns / 17 rows of margin
        if(before) for(auto&u:*before) std::fill_n(row(u.y),stride,0ull); before=&own; for(auto&u:own){ auto*r=row(u.y); for(int x=u.x;x<u.x+u.n;x++) r[(x+32)>>6]|=1ull<<((x+32)&63); }
        auto get=[&](int x,int y)->uint32_t{ x+=32; const uint64_t* r=row(y)+(x>>6); int s=x&63; uint64_t v=r[0]>>s; if(s>40) v|=r[1]<<(64-s); return (uint32_t)v; };
        std::vector<Cand> cand;
        for(auto&u:own){ const int x=u.x,y=u.y; uint32_t r0=get(x,y); uint32_t r1=y+1<h?get(x,y+1):0;
            for(int gi:buckets[(r0&7)|(r1&7)<<3]){ auto&g=glyphs[gi]; int ty=y-g.anchor; if(ty<-1||ty+g.h>h+1||x+g.w>w) continue; const uint32_t m=(1u<<(g.w+1))-1; bool ok=true; for(int r=0;r<g.h;r++) if((get(x,ty+r)&m)!=g.rows[r]||(get(x-1,ty+r)&1)){ok=false;break;} if(!ok) continue;
                uint32_t im=(1u<<g.w)-1; if((get(x,ty-1)&im)||(get(x,ty+g.h)&im)){ if(g.pixels<9) continue; } else if(g.pixels<9){ const uint32_t cm=1u|1u<<(g.w+1); if((get(x-1,ty-1)&cm)||(get(x-1,ty+g.h)&cm)) continue; } // a dot or bar that touches ink at a corner is a part of that shape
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
    auto t=std::make_shared<CapTexture>(); const int S=8; t->rgba=vectorUpscale(s.data(),w,h,S); t->w=w*S; t->h=h*S; t->hasAlpha=t->translucent=true; t->tag="icon:"+ic.name;
    t->hash=texHash(t->w,t->h,t->rgba.data()); slot=t; return slot;
}
// lettering that belongs to no font: one-coloured shapes on the flat faces of an on-screen keyboard, and shapes of the text colour between two letters of a line (slash, colon)
struct Shape{ int x,y,w,h; uint32_t color; uint32_t rows[16]; int n; };
static std::vector<Shape> findShapes(const uint32_t* img,int W,int H,const std::vector<HiresText::Found>& f,const std::vector<Glyph>& glyphs)
{
    std::vector<Shape> all,res; std::vector<uint32_t> back; std::vector<uint8_t> tint; std::vector<uint8_t> seen((size_t)W*H,0); std::vector<int> q;
    for(auto&k:f){ auto&g=glyphs[k.glyph]; for(int y=0;y<g.h;y++)for(int x=0;x<g.w;x++) if((g.rows[y]>>x&1)&&k.y+y>=0&&k.y+y<H&&k.x+x<W) seen[(size_t)(k.y+y)*W+k.x+x]=1; }
    for(int i=0;i<W*H;i++){ if(seen[i]) continue; const uint32_t c=img[i]; q.assign(1,i); seen[i]=1; int x0=W,x1=0,y0=H,y1=0; for(size_t n=0;n<q.size();n++){ const int X=q[n]%W,Y=q[n]/W; x0=std::min(x0,X);x1=std::max(x1,X);y0=std::min(y0,Y);y1=std::max(y1,Y); for(int b=-1;b<=1;b++)for(int a=-1;a<=1;a++){ const int U=X+a,V=Y+b; if(U<0||V<0||U>=W||V>=H||seen[V*W+U]||img[V*W+U]!=c) continue; seen[V*W+U]=1; q.push_back(V*W+U); } }
        if(x1-x0>=20||y1-y0>=14||q.size()>90||x0<1||y0<1||x1>=W-1||y1>=H-1) continue; Shape s{x0,y0,x1-x0+1,y1-y0+1,c,{0},(int)q.size()}; for(int p:q) s.rows[p/W-y0]|=1u<<(p%W-x0);
        uint32_t bg=0; bool plain=true; std::unordered_map<uint32_t,int> near; int around=0,most=0; for(int y=-1;y<=s.h;y++)for(int x=-1;x<=s.w;x++){ if(x>=0&&y>=0&&x<s.w&&y<s.h&&(s.rows[y]>>x&1)) continue; const uint32_t v=img[(y0+y)*W+x0+x]; around++; if(v!=c) most=std::max(most,++near[v]); if(v==c) continue; if(!bg) bg=v; else if(v!=bg) plain=false; } all.push_back(s); back.push_back(plain?bg:0); tint.push_back(most*10>=around*7); }
    std::vector<uint8_t> take(all.size(),0); bool keys=false; uint32_t ink=0; int top=H; // a keyboard: many letters of one colour on one face colour
    for(size_t i=0;i<all.size();i++) if(back[i]&&!take[i]){ int n=0; for(size_t j=0;j<all.size();j++) if(back[j]==back[i]&&all[j].color==all[i].color&&all[j].h>=6&&all[j].h<=11&&all[j].w<=9) n++; if(n<18) continue; keys=true; ink=all[i].color; for(size_t j=0;j<all.size();j++) if(back[j]&&all[j].color==ink){ take[j]=1; if(all[j].h>=6) top=std::min(top,all[j].y); } } // also the arrow on the key of another colour
    if(keys) for(size_t i=0;i<all.size();i++) if(back[i]&&all[i].h==5&&all[i].w>=3&&all[i].w<=4&&(all[i].x<20||all[i].x+all[i].w>W-20)) take[i]=1; // L and R beside it
    if(keys) for(size_t i=0;i<all.size();i++){ auto&s=all[i]; if(tint[i]&&s.w>=5&&s.w<=12&&s.h>=7&&s.h<=11&&s.n>=12&&s.n<=50&&s.y+s.h<=top&&s.y>top-26) take[i]=1; } // signs on the shaded round tabs above it
    for(size_t i=0;i<all.size();i++) if(!take[i]&&all[i].w<=12&&all[i].n<=60){ auto&s=all[i]; bool l=false,r=false; for(auto&k:f){ auto&g=glyphs[k.glyph]; if(k.color!=s.color||g.h<6||s.y+s.h<=k.y||s.y>=k.y+g.h||s.y<k.y-3||s.y+s.h>k.y+g.h+3) continue; if(k.x+g.w<=s.x+1&&s.x-k.x-g.w<=14) l=true; if(k.x>=s.x+s.w-1&&k.x-s.x-s.w<=14) r=true; } take[i]=l&&r; }
    for(size_t i=0;i<all.size();i++) if(take[i]) res.push_back(all[i]); return res;
}
TexPtr HiresText::shapeImage(const uint32_t* rows,int w,int h) const
{
    std::string key((const char*)rows,(size_t)h*4); key+=(char)w; std::lock_guard l(mx); if(shapeCache.size()>2048) shapeCache.clear(); auto&slot=shapeCache[key]; if(slot) return slot;
    const int S=8; const int half=w>16?w-5:w; std::vector<float> cv; // renderGlyph takes 16 columns: a wider shape is drawn as two overlapping parts that meet in its middle
    for(int x0:{0,w-half}){ if(x0==0&&!cv.empty()) break; uint16_t r16[16]={0}; for(int y=0;y<h;y++) r16[y]=(uint16_t)(rows[y]>>x0&((1u<<half)-1)); auto part=renderGlyph(r16,half,h,S,kPad); if(cv.empty()&&half==w){ cv=std::move(part); break; } const int W=(w+2*kPad)*S,V=(half+2*kPad)*S; if(cv.empty()) cv.assign((size_t)W*(h+2*kPad)*S,0); for(int y=0;y<(h+2*kPad)*S;y++)for(int x=0;x<V;x++){ const int X=x+x0*S; if((X<W/2)==(x0==0)) cv[(size_t)y*W+X]=part[(size_t)y*V+x]; } }
    auto t=std::make_shared<CapTexture>(); t->w=(w+2*kPad)*S; t->h=(h+2*kPad)*S; t->rgba.resize(cv.size()); for(size_t i=0;i<cv.size();i++) t->rgba[i]=0x00FFFFFFu|(uint32_t)(cv[i]*255+.5f)<<24; t->hasAlpha=t->translucent=true; t->tag="letter"; t->hash=texHash(t->w,t->h,t->rgba.data()); slot=t; return slot;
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
        if(!f.empty()) for(auto&k:findShapes(src.data(),W,H,f,glyphs)){ for(int y=0;y<k.h;y++)for(int x=0;x<k.w;x++) if(k.rows[y]>>x&1) mask[(k.y+y)*W+k.x+x]=1; HiSprite sp; sp.glyph=true; sp.tex=shapeImage(k.rows,k.w,k.h); sp.x=k.x-kPad;sp.y=k.y-kPad;sp.w=k.w+2*kPad;sp.h=k.h+2*kPad;sp.u1=sp.v1=1; col4(k.color,sp.color); o->sprites.push_back(sp); }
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
