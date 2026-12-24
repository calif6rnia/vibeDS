// The "Flex font" outline maker: turns one pixel glyph into coverage at any scale. Used by HiresText.cpp only.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>
#include "FlexHints.h"
namespace duo {
static inline float gsq(float x){return x*x;}
// "Flex font": outlines designed on the pixel grid. The pixels are read as strokes: runs (stems and bars), dots, and the
// diagonal steps between them. Runs become straight strokes of exactly one source pixel, a step between a bar and a stem a
// quarter ellipse, a staircase of equal steps one straight line. Ends are cut flat; all corners get a small radius at the end.
namespace {
struct Pt{ float c[2]; };                                    // x, y in source pixels
struct GlyphCanvas{
    int W,H,S; float pad; float light=.08f; std::vector<uint8_t> m;
    GlyphCanvas(int w,int h,int s,int p):W((w+2*p)*s),H((h+2*p)*s),S(s),pad((float)p),m((size_t)W*H,0){}
    template<class F> void fill(float x0,float y0,float x1,float y1,F in){ int a=std::max(0,(int)std::floor((x0+pad)*S)),b=std::min(W-1,(int)std::ceil((x1+pad)*S)),c=std::max(0,(int)std::floor((y0+pad)*S)),d=std::min(H-1,(int)std::ceil((y1+pad)*S));
        for(int y=c;y<=d;y++)for(int x=a;x<=b;x++) if(!m[(size_t)y*W+x]&&in((x+.5f)/S-pad,(y+.5f)/S-pad)) m[(size_t)y*W+x]=1; }
    void rect(float x0,float y0,float x1,float y1){ fill(x0,y0,x1,y1,[&](float x,float y){return x>=x0&&x<=x1&&y>=y0&&y<=y1;}); }
    // one straight piece; cut: axis and limit of a flat end (the piece is lengthened up to it), dot: rounded joint at a
    void seg(Pt a,Pt b,float w0,float w1,float lap=.03f){ float dx=b.c[0]-a.c[0],dy=b.c[1]-a.c[1],L=std::sqrt(dx*dx+dy*dy); if(L<1e-5f) return; dx/=L;dy/=L; float r=std::max(w0,w1)*.5f; fill(std::min(a.c[0],b.c[0])-r,std::min(a.c[1],b.c[1])-r,std::max(a.c[0],b.c[0])+r,std::max(a.c[1],b.c[1])+r,[&](float x,float y){ float u=(x-a.c[0])*dx+(y-a.c[1])*dy,v=(x-a.c[0])*dy-(y-a.c[1])*dx; return u>=-lap&&u<=L+lap&&std::fabs(v)<=(w0+(w1-w0)*u/L)*.5f; }); }
    void disc(Pt a,float w){ float r=w*.5f; fill(a.c[0]-r,a.c[1]-r,a.c[0]+r,a.c[1]+r,[&](float x,float y){return gsq(x-a.c[0])+gsq(y-a.c[1])<=r*r;}); }
    void line(Pt a,Pt b,float w,int cutA,int cutB){ // cut: -1 none, else the axis whose coordinate limits the end
        float dx=b.c[0]-a.c[0],dy=b.c[1]-a.c[1],L=std::sqrt(dx*dx+dy*dy); if(L<1e-5f) return; dx/=L;dy/=L; float e0=cutA>=0?1.2f:0,e1=cutB>=0?1.2f:0; Pt p{{a.c[0]-dx*e0,a.c[1]-dy*e0}},q{{b.c[0]+dx*e1,b.c[1]+dy*e1}}; float T=L+e0+e1;
        float sa=cutA>=0?((b.c[cutA]>a.c[cutA])?1.f:-1.f):0,sb=cutB>=0?((a.c[cutB]>b.c[cutB])?1.f:-1.f):0;
        fill(std::min(p.c[0],q.c[0])-w,std::min(p.c[1],q.c[1])-w,std::max(p.c[0],q.c[0])+w,std::max(p.c[1],q.c[1])+w,[&](float x,float y){ float c[2]={x,y}; if(cutA>=0&&(c[cutA]-a.c[cutA])*sa<0) return false; if(cutB>=0&&(c[cutB]-b.c[cutB])*sb<0) return false; float u=(x-p.c[0])*dx+(y-p.c[1])*dy,v=(x-p.c[0])*dy-(y-p.c[1])*dx; return u>=0&&u<=T&&std::fabs(v)<=w*.5f; }); }
    // quarter ellipse from a (moving along axis ax) to b (arriving along the other axis), a little lighter in the middle
    void arc(Pt a,Pt b,int ax,bool fullA,bool fullB){ Pt o=a; const int N=24; float lw=fullA?1:1-light; for(int k=1;k<=N;k++){ float t=k*1.5707963f/N; Pt p; p.c[ax]=a.c[ax]+(b.c[ax]-a.c[ax])*std::sin(t); p.c[1-ax]=b.c[1-ax]+(a.c[1-ax]-b.c[1-ax])*std::cos(t); float w=1-light*((t<.7853982f?fullA:fullB)?std::min(1.f,1.6f*std::sin(2*t)):1.f); seg(o,p,lw,w); o=p; lw=w; } }
    void bezier(Pt a,Pt c,Pt b,float w0,float w1){ Pt o=a; const int N=20; float lw=w0; for(int k=1;k<=N;k++){ float t=(float)k/N; Pt p; for(int i=0;i<2;i++) p.c[i]=(1-t)*(1-t)*a.c[i]+2*t*(1-t)*c.c[i]+t*t*b.c[i]; float w=w0+(w1-w0)*t; seg(o,p,lw,w); o=p; lw=w; } }
    // squared distance of every sample to the nearest one whose value is v
    std::vector<float> dist(const std::vector<uint8_t>& s,uint8_t v) const { const float I=1e9f; std::vector<float> d((size_t)W*H); for(size_t i=0;i<d.size();i++) d[i]=s[i]==v?0:I; const int M=std::max(W,H); std::vector<float> f(M),z(M+1); std::vector<int> q(M);
        auto pass=[&](float* p,int n,int st){ int k=-1; for(int i=0;i<n;i++) f[i]=p[(size_t)i*st]; for(int i=0;i<n;i++){ if(f[i]>=I) continue; float t=-I; while(k>=0){ t=((f[i]+float(i)*i)-(f[q[k]]+float(q[k])*q[k]))/(2.f*(i-q[k])); if(t<=z[k]) k--; else break; } if(k<0) t=-I; q[++k]=i; z[k]=t; z[k+1]=I; } if(k<0) return; for(int i=0,j=0;i<n;i++){ while(j<k&&z[j+1]<i) j++; p[(size_t)i*st]=float(i-q[j])*(i-q[j])+f[q[j]]; } };
        for(int x=0;x<W;x++) pass(&d[x],H,W); for(int y=0;y<H;y++) pass(&d[(size_t)y*W],W,1); return d; }
    std::vector<float> finish(int sc,float inner,float outer){ // round inner corners, then outer ones, then average down
        auto grow=[&](float r){ auto d=dist(m,1); for(size_t i=0;i<m.size();i++) m[i]=d[i]<=gsq(r*S); }; auto shrink=[&](float r){ auto d=dist(m,0); for(size_t i=0;i<m.size();i++) m[i]=d[i]>gsq(r*S); };
        if(inner>0){ grow(inner); shrink(inner); } const float R=std::max(1.f,std::round(outer*S)); shrink((R-.5f)/S); auto d=dist(m,1); const int K=S/sc,w=W/K,h=H/K; std::vector<float> o((size_t)w*h);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){ float a=0; for(int j=0;j<K;j++)for(int i=0;i<K;i++) a+=std::clamp(R-std::sqrt(d[(size_t)(y*K+j)*W+x*K+i]),0.f,1.f); o[(size_t)y*w+x]=a/(K*K); } return o; }
};
struct Stroke{ int ax,cr,lo,hi; int px,py; bool gone=false; int abut=-1,side=0; std::vector<int> ln; float t0=0,t1=0; bool dead=false; // ax: 1 stem, 0 bar, -1 dot; cr fixed coordinate; lo..hi along ax
    int len()const{return hi-lo+1;} int cross(int a)const{return ax<0?(a==1?px:py):cr;} int from(int a)const{return ax<0?(a==1?py:px):lo;} int to(int a)const{return ax<0?(a==1?py:px):hi;} };
struct Step{ int e[2]; int p[2][2]; int sx; bool mid[2]; int kind=0; int next=-1,prev=-1; }; // p[0] is the upper pixel; kind 1 curve, 2 line, 3 curve over one dot, 4 shoulder
}
static std::vector<float> flexGlyph(const uint16_t* rows,int w,int h,int sc,int pad,float light)
{
    auto on=[&](int x,int y){return x>=0&&y>=0&&x<w&&y<h&&(rows[y]>>x&1);}; auto at=[&](int ax,int cr,int k){return ax==1?on(cr,k):on(k,cr);};
    GlyphCanvas C(w,h,sc*std::max(1,(24+sc-1)/sc),pad); C.light=light; const float thin=std::clamp(1.08f-light,.7f,1.f); std::vector<Stroke> E;
    for(int ax=1;ax>=0;ax--) for(int cr=0;cr<(ax?w:h);cr++) for(int k=0,n=ax?h:w;k<n;k++) if(at(ax,cr,k)){ int j=k; while(at(ax,cr,j+1)) j++; if(j>k){ Stroke s{ax,cr,k,j,0,0}; E.push_back(s); } k=j; }
    std::vector<int> run[2]; auto runAt=[&](int ax,int x,int y){ for(int i=0;i<(int)E.size();i++) if(E[i].ax==ax&&!E[i].gone){ int c=ax?x:y,k=ax?y:x; if(E[i].cr==c&&k>=E[i].lo&&k<=E[i].hi) return i; } return -1; };
    // short pieces that lie flat against a longer stroke belong to a diagonal or a shoulder that grows out of it (W, M, N, k, n, u)
    std::vector<Stroke> add; const int nRuns=(int)E.size();
    for(int pass=0;pass<2;pass++){ const int ax=1-pass; for(int cr=0;cr<(ax?w:h);cr++) for(int k=0,n=ax?h:w;k<n;k++) if(at(ax,cr,k)){ int j=k; while(at(ax,cr,j+1)) j++; const int lo=k,hi=j; k=j; if(hi-lo>2) continue;
        for(int d=-1;d<=1;d+=2){ bool all=true; for(int q=lo;q<=hi;q++) if(!at(ax,cr+d,q)||at(ax,cr-d,q)) all=false; if(!all) continue; int u=-1; for(int i=0;i<nRuns;i++) if(!E[i].gone&&E[i].ax==ax&&E[i].cr==cr+d&&E[i].lo<=lo&&E[i].hi>=hi) u=i; if(u<0||E[u].len()<std::max(3,hi-lo+3)) continue;
            bool diag=(at(ax,cr-d,lo-1)&&!at(ax,cr,lo-1))||(at(ax,cr-d,hi+1)&&!at(ax,cr,hi+1)); if(!diag) continue; if(lo==hi){ bool lead=false; for(int e=-1;e<=1;e+=2) if(at(ax,cr-d,lo+e)&&!at(ax,cr,lo+e)){ int q=lo+e; if(!at(ax,cr-d,q+e)) { if(ax||!at(ax,cr,q+e)) lead=true; continue; } /* not the round top of a small e */ while(at(ax,cr-d,q+e)) q+=e; if(at(ax,cr-2*d,q+e)||(at(ax,cr,q)&&E[u].lo<lo&&E[u].hi>hi)||(at(ax,cr-2*d,lo)&&std::abs(q-lo)<=3)) lead=true; } if(!lead) continue; } bool dup=false; for(auto&a:add) if(a.ax==-1&&lo==hi&&a.px==(ax?cr:lo)&&a.py==(ax?lo:cr)) dup=true; if(dup) continue;
            bool cut=false; for(int q=lo;q<=hi;q++) for(auto&e:E) if(!e.gone&&e.ax==1-ax&&e.cr==q&&e.lo<=std::min(cr,cr+d)&&e.hi>=std::max(cr,cr+d)&&e.len()>2) cut=true; if(cut) continue;
            for(int q=lo;q<=hi;q++) for(auto&e:E) if(e.ax==1-ax&&e.cr==q&&e.lo==std::min(cr,cr+d)&&e.len()==2) e.gone=true;
            if(lo==hi){ Stroke s{-1,0,0,0,ax?cr:lo,ax?lo:cr}; s.abut=u; s.side=d; add.push_back(s); } else for(auto&e:E) if(!e.gone&&e.ax==ax&&e.cr==cr&&e.lo==lo){ e.abut=u; e.side=d; } break; } } }
    for(auto&a:add) E.push_back(a);
    { std::vector<uint8_t> has((size_t)w*h,0); for(auto&e:E) if(!e.gone){ if(e.ax<0) has[e.py*w+e.px]=1; else for(int k=e.lo;k<=e.hi;k++) has[e.ax?k*w+e.cr:e.cr*w+k]=1; } for(int y=0;y<h;y++)for(int x=0;x<w;x++) if(on(x,y)&&!has[y*w+x]) E.push_back({-1,0,0,0,x,y}); }
    // a staircase whose runs overlap by one pixel (Z of the small font) is one diagonal as well
    std::vector<std::array<int,4>> dbl; for(auto&e:E) if(!e.gone&&e.ax>=0&&e.len()==2&&e.abut<0){ const int ax=1-e.ax; int a=ax?runAt(ax,e.lo,e.cr):runAt(ax,e.cr,e.lo),b=ax?runAt(ax,e.hi,e.cr):runAt(ax,e.cr,e.hi); if(a<0||b<0||E[a].len()>3||E[b].len()>3||E[a].abut>=0||E[b].abut>=0) continue; if(E[a].hi==e.cr&&E[b].lo==e.cr) dbl.push_back({a,b,&e==&E[0]?0:int(&e-&E[0]),1}); else if(E[a].lo==e.cr&&E[b].hi==e.cr) dbl.push_back({b,a,int(&e-&E[0]),-1}); }
    // diagonal steps between strokes
    std::vector<Step> S; auto owner=[&](int x,int y,int dx,int dy,int wantNot,bool& mid){ int best=-1,bs=-1; mid=false; for(int i=0;i<(int)E.size();i++){ auto&e=E[i]; if(e.gone) continue; int sc=0; bool m=false; if(e.ax<0){ if(e.px!=x||e.py!=y) continue; sc=50; } else { int c=e.ax?x:y,k=e.ax?y:x,s=e.ax?dy:dx; if(e.cr!=c||k<e.lo||k>e.hi) continue; bool end=s>0?k==e.hi:k==e.lo; m=!end; sc=(end?20:0)+(wantNot>=10?(e.ax==wantNot-10?5:0):e.ax!=wantNot?5:0)+std::min(4,e.len()/2); } if(sc>bs){bs=sc;best=i;mid=m;} } return best; };
    auto axisAt=[&](int x,int y,int dx,int dy){ bool m; int i=owner(x,y,dx,dy,-2,m); if(i<0||E[i].ax<0) return -1; int v=runAt(1,x,y),b=runAt(0,x,y); if(v>=0&&b>=0) return -1; const int a=E[i].ax; auto&e=E[i]; if(e.len()<=3){ const int s=a?dy:dx,fx=a?x:(s>0?e.lo:e.hi),fy=a?(s>0?e.lo:e.hi):y; if(on(fx-dx,fy-dy)&&!on(fx-dx,fy)&&!on(fx,fy-dy)) return a+10; } return a; };
    for(int y=0;y<h;y++)for(int x=0;x<w;x++) if(on(x,y)) for(int d=-1;d<=1;d+=2) if(on(x+d,y+1)&&!on(x+d,y)&&!on(x,y+1)){ Step s; s.sx=d; s.p[0][0]=x;s.p[0][1]=y;s.p[1][0]=x+d;s.p[1][1]=y+1; s.e[0]=owner(x,y,d,1,axisAt(x+d,y+1,-d,-1),s.mid[0]); s.e[1]=owner(x+d,y+1,-d,-1,axisAt(x,y,d,1),s.mid[1]); if(s.e[0]<0||s.e[1]<0) continue; int id=(int)S.size(); E[s.e[0]].ln.push_back(id); E[s.e[1]].ln.push_back(id); S.push_back(s); }
    for(auto&d:dbl){ auto&a=E[d[0]],&b=E[d[1]]; if(E[d[2]].gone||a.ax!=1) continue; E[d[2]].gone=true; Step s; s.sx=d[3]; s.e[0]=d[0];s.e[1]=d[1]; s.mid[0]=s.mid[1]=false; s.p[0][0]=a.cr;s.p[0][1]=a.hi;s.p[1][0]=b.cr;s.p[1][1]=b.lo; int id=(int)S.size(); a.ln.push_back(id); b.ln.push_back(id); S.push_back(s); }
    auto drop=[&](int id){ for(int q=0;q<2;q++){ auto&v=E[S[id].e[q]].ln; v.erase(std::remove(v.begin(),v.end(),id),v.end()); } S[id].kind=-1; };
    // four dots around a hole: a small ring
    std::vector<std::array<int,2>> rings; std::vector<std::array<int,6>> cand; for(int y=1;y+1<h;y++)for(int x=1;x+1<w;x++) if(!on(x,y)&&!on(x-1,y-1)&&!on(x+1,y-1)&&!on(x-1,y+1)&&!on(x+1,y+1)){ int d[4]={-1,-1,-1,-1}; for(int i=0;i<(int)E.size();i++) if(!E[i].gone&&E[i].ax<0&&E[i].abut<0) for(int q=0;q<4;q++) if(E[i].px==x+(q==0)-(q==1)&&E[i].py==y+(q==2)-(q==3)) d[q]=i; if(d[0]<0||d[1]<0||d[2]<0||d[3]<0) continue; cand.push_back({x,y,d[0],d[1],d[2],d[3]}); }
    std::stable_sort(cand.begin(),cand.end(),[&](auto&a,auto&b){ auto f=[&](auto&c){ return std::abs(2*c[0]+1-w)+std::abs(2*c[1]+1-h); }; return f(a)>f(b); });
    if(cand.size()==1&&cand[0][1]>1) cand.clear();
    for(auto&c:cand){ const int* d=&c[2]; if(E[d[0]].dead||E[d[1]].dead||E[d[2]].dead||E[d[3]].dead) continue; rings.push_back({c[0],c[1]}); for(int q=0;q<4;q++){ E[d[q]].dead=true; auto v=E[d[q]].ln; for(int l:v) drop(l); } }
    // an accent of dots above the letter stays apart from it
    if(h>=8) for(int m=2;m>=1;m--){ bool dots=true; int n=0; for(auto&e:E) if(!e.gone){ int t=e.ax==1?e.lo:e.ax==0?e.cr:e.py; if(t<=m){ n++; if(e.ax>=0) dots=false; } } if(!dots||n<2) continue; for(int i=0;i<(int)S.size();i++) if(S[i].kind>=0&&S[i].p[0][1]==m&&S[i].p[1][1]==m+1){ const int x=S[i].p[0][0],sx=S[i].sx; const bool up=on(x-1,m-1)||on(x+1,m-1),through=on(x-sx,m-1); if(up&&!through) drop(i); } break; }
    for(int i=0;i<(int)S.size();i++) if(S[i].kind>=0) for(int j=0;j<(int)S.size();j++) if(S[j].kind>=0&&i!=j&&S[i].e[1]==S[j].e[0]&&S[i].sx==S[j].sx&&!S[i].mid[1]&&!S[j].mid[0]&&S[i].next<0&&S[j].prev<0){ auto&e=E[S[i].e[1]]; if(e.ax<0||(e.ax==0&&e.len()>1)||(e.ax==1)) { S[i].next=j; S[j].prev=i; } }
    for(int i0=0;i0<(int)S.size();i0++) if(S[i0].kind>=0&&S[i0].prev<0){ std::vector<int> L; for(int i=i0;i>=0;i=S[i].next) L.push_back(i); const int n=(int)L.size(); std::vector<int> el{S[L[0]].e[0]}; for(int i:L) el.push_back(S[i].e[1]);
        std::vector<int> k(n,0); for(int i=0;i<n;i++){ auto&a=E[el[i]],&b=E[el[i+1]]; if(a.ax>=0&&b.ax>=0) k[i]=a.ax==b.ax?2:1; if(S[L[i]].mid[0]||S[L[i]].mid[1]) k[i]=2; if((a.ax<0&&a.abut>=0)||(b.ax<0&&b.abut>=0)) k[i]=2; }
        for(int i=0;i<=n;i++) if(E[el[i]].ax<0){ int j=i; while(j<n&&E[el[j+1]].ax<0) j++; int a=i-1,b=j+1; const int c=j-i+1; if(a>=0&&b<=n){ int q=E[el[a]].ax==E[el[b]].ax||c>=2?2:3; for(int z=a;z<b;z++) if(!k[z]||q==3) k[z]=q; } else if(c>=2) for(int z=std::max(0,a);z<std::min(n,b);z++) k[z]=2; i=j; }
        for(int i=0;i<n;i++) if(!k[i]){ int nb=E[el[i]].ax<0?i+1:i-1; bool ln=nb>=0&&nb<n&&(std::abs(k[nb])==2||(!k[nb]&&E[el[std::max(i,nb)]].len()<=3)); k[i]=ln?-2:-1; } if(n==1&&k[0]==-1) for(int q=0;q<2;q++){ auto&v=E[el[q]]; if(v.ax!=1||E[el[1-q]].ax>=0||v.len()>5) continue; int y=q?v.hi:v.lo,dy=q?1:-1,x=v.cr+(q?S[i0].sx:-S[i0].sx); int b=runAt(0,v.cr,y),st=runAt(1,x,y); if(b>=0&&st>=0&&(E[b].lo==x||E[b].hi==x)&&(dy>0?E[st].lo:E[st].hi)==y&&E[st].len()>=3) k[0]=2; }
        for(int i=0;i<n;i++) S[L[i]].kind=std::abs(k[i]); }
    // a dot between two steps on its upper or lower side is the turn of a hook (r, j, t)
    std::vector<uint8_t> turn(E.size(),0); for(int i=0;i<(int)E.size();i++){ auto&e=E[i]; if(e.gone||e.ax>=0||e.abut>=0||e.ln.size()!=2) continue; auto&a=S[e.ln[0]],&b=S[e.ln[1]]; int qa=a.e[0]==i?0:1,qb=b.e[0]==i?0:1; if(qa!=qb||a.mid[1-qa]||b.mid[1-qb]||(E[a.e[1-qa]].ax==1&&E[b.e[1-qb]].ax==1)) continue; auto&x=E[a.e[1-qa]],&y=E[b.e[1-qb]]; auto stem=[](const Stroke&z){return z.ax==1||(z.ax<0&&z.abut>=0);}; auto free=[](const Stroke&z){return z.ax==1||z.ln.size()==1;}; if(!((stem(x)&&free(y))||(stem(y)&&free(x)))) continue; auto lone=[&](const Step&z,const Stroke&o){ return z.next<0&&z.prev<0&&o.abut<0; }; if(lone(a,x)){ a.kind=1; turn[i]=1; } if(lone(b,y)){ b.kind=1; turn[i]=1; } }
    // arms of an asterisk run to the crossing instead of curling
    std::vector<std::array<int,2>> arms; for(int i=0;i<(int)E.size();i++){ auto&e=E[i]; if(e.gone||e.ax!=0||e.len()!=3||e.ln.size()!=2) continue; int c=runAt(1,e.lo+1,e.cr); if(c<0) continue; auto&a=S[e.ln[0]],&b=S[e.ln[1]]; int qa=a.e[0]==i?0:1,qb=b.e[0]==i?0:1; if(qa!=qb||E[a.e[1-qa]].ax>=0||E[b.e[1-qb]].ax>=0||E[a.e[1-qa]].ln.size()!=1||E[b.e[1-qb]].ln.size()!=1) continue; int x=a.e[1-qa],y=b.e[1-qb]; arms.push_back({x,i}); arms.push_back({y,i}); E[x].dead=E[y].dead=e.dead=true; a.kind=b.kind=-1; }
    // a single step out of a stroke into a bar end: shoulder of n, h, r, m, u
    for(auto&s:S) if(s.kind==2) for(int q=0;q<2;q++){ auto&d=E[s.e[q]],&x=E[s.e[1-q]]; if(d.ax>=0||d.abut<0||d.ln.size()!=1||s.mid[1-q]) continue; const int ax=E[d.abut].ax; bool flip=x.ax==1-ax; if(x.ax<0&&x.abut<0){ flip=x.ln.size()==1; for(int l:x.ln) if(&S[l]!=&s&&S[l].kind==1) flip=true; if(x.ln.size()==1&&E[d.abut].len()<4) flip=true; } for(int l:{s.next,s.prev}) if(l>=0&&S[l].kind==2) flip=false; if(flip) s.kind=4; }
    // room each curve may take from the strokes it joins
    auto endOf=[&](const Stroke& e,const Step& s,int q,int ax){ return (ax?(q==0?1:-1):(q==0?s.sx:-s.sx)); }; // direction along ax in which the step leaves stroke q
    auto curved=[&](int i,int ax,int dir){ for(int l:E[i].ln){ auto&s=S[l]; if(s.kind==2||s.kind<0) continue; int q=s.e[0]==i?0:1; if(!s.mid[q]&&endOf(E[i],s,q,ax)==dir) return true; } return false; };
    auto room=[&](int i,int ax,int dir,float want){ float L=(float)E[i].len(); if(E[i].ax<0) L=1; else for(int d=-1;d<=1;d+=2){ int k=d<0?E[i].lo:E[i].hi; int o=ax?runAt(0,E[i].cr,k):runAt(1,k,E[i].cr); if(d==-dir&&o>=0&&!curved(i,ax,d)) L-=.5f; } return std::min(want,curved(i,ax,-dir)?L*.5f:L); };
    auto edge=[&](int i,int ax,int dir){ return dir>0?E[i].to(ax)+1.f:(float)E[i].from(ax); };
    for(auto&e:E) if(e.ax>=0){ e.t0=(float)e.lo; e.t1=e.hi+1.f; }
    auto trim=[&](int i,int dir,float v){ if(E[i].ax<0) return; if(dir>0) E[i].t1=std::min(E[i].t1,v); else E[i].t0=std::max(E[i].t0,v); };
    std::vector<uint8_t> done(E.size(),0);
    for(size_t l=0;l<S.size();l++){ auto&s=S[l]; if(s.kind==1||(s.kind==3&&E[s.e[1]].ax<0)){ int a=s.e[0],b=s.e[1]; const Step* t=&s; if(s.kind==3){ t=&S[s.next]; done[b]=1; b=t->e[1]; } int ax=E[a].ax>=0?E[a].ax:1-E[b].ax; if(E[a].ax<0&&E[b].ax<0) ax=turn[a]?0:1; const float want=s.kind==3?1.5f:1.f;
            int da=endOf(E[a],s,0,ax),db=endOf(E[b],*t,1,1-ax); float ra=room(a,ax,da,want),rb=room(b,1-ax,db,want); Pt p,q; p.c[ax]=edge(a,ax,da)-da*ra; p.c[1-ax]=E[a].cross(ax)+.5f; q.c[1-ax]=edge(b,1-ax,db)-db*rb; q.c[ax]=E[b].cross(1-ax)+.5f; trim(a,da,p.c[ax]); trim(b,db,q.c[1-ax]); done[a]|=E[a].ax<0; done[b]|=E[b].ax<0; auto rest=[&](int i,int x,int dir,float r){ return E[i].ax<0?true:E[i].len()-r*(curved(i,x,-dir)?2:1)>.3f; }; C.arc(p,q,ax,rest(a,ax,da,ra)&&E[a].ax>=0,rest(b,1-ax,db,rb)&&E[b].ax>=0);
        } else if(s.kind==4){ int q=E[s.e[0]].ax<0&&E[s.e[0]].abut>=0&&E[s.e[0]].ln.size()==1?0:1; auto&d=E[s.e[q]]; int x=s.e[1-q]; const int st=E[d.abut].ax,ax=1-st; int dx=endOf(E[x],s,1-q,ax); // dx points back to the stroke
            float r=room(x,ax,dx,1.f); if(E[x].ax<0&&E[x].ln.size()==1) r=1; int back=endOf(d,s,q,st); Pt a,c,b; a.c[ax]=E[d.abut].cr+.5f; a.c[st]=(st?d.py:d.px)+.5f-back*.5f; b.c[ax]=edge(x,ax,dx)-dx*r; b.c[st]=E[x].cross(ax)+.5f; c.c[ax]=b.c[ax]+dx*(r+.55f); c.c[st]=b.c[st]; trim(x,dx,b.c[ax]); done[s.e[q]]=1; if(E[x].ax<0) done[x]=1; C.bezier(a,c,b,.9f,1.f); } }
    for(auto&g:rings){ const float x=g[0]+.5f,y=g[1]+.5f; C.fill(x-1.5f,y-1.5f,x+1.5f,y+1.5f,[&](float X,float Y){ float d=gsq(X-x)+gsq(Y-y); return d<=gsq(1.30f)&&d>=gsq(.62f); }); }
    for(auto&a:arms){ auto&d=E[a[0]],&b=E[a[1]]; const float sx=d.px<b.lo+1?-1.f:1.f; C.line({{b.lo+1.5f,b.cr+.5f}},{{d.px+.5f+sx*.5f,d.py+.5f}},.86f*thin,-1,0); }
    // straight diagonals
    for(int l0=0;l0<(int)S.size();l0++) if(S[l0].kind==2&&(S[l0].prev<0||S[S[l0].prev].kind!=2)){ std::vector<int> el{S[l0].e[0]}; int last=l0; for(int i=l0;i>=0&&S[i].kind==2;i=S[i].next){ el.push_back(S[i].e[1]); last=i; } const int n=(int)el.size(),sx=S[l0].sx; int ax=1,nh=0,nv=0; for(int i:el){ nh+=E[i].ax==0?E[i].len():0; nv+=E[i].ax==1?E[i].len():0; } if(nh>nv) ax=0;
        float mean=0; int cnt=0; for(int i=0;i<n;i++) if((i&&i<n-1)||n==2){ mean+=E[el[i]].to(ax)-E[el[i]].from(ax)+1; cnt++; } mean/=std::max(1,cnt); if(n==2) mean=(float)std::min(E[el[0]].to(ax)-E[el[0]].from(ax)+1,E[el[1]].to(ax)-E[el[1]].from(ax)+1);
        if(n==2) for(int q=0;q<2;q++) if(E[el[q]].abut>=0) mean=std::max(mean,(float)(E[el[1-q]].to(ax)-E[el[1-q]].from(ax)+1)); // the step into a stem is as long as its other half
        auto centre=[&](int i){ auto&e=E[i]; Pt p; if(e.ax<0) p={{e.px+.5f,e.py+.5f}}; else { p.c[1-e.ax]=e.cr+.5f; p.c[e.ax]=(e.lo+e.hi+1)*.5f; } return p; }; Pt P[2]; int cut[2]={-1,-1}; bool joint[2]={false,false}; int stem[2]={-1,-1};
        for(int q=0;q<2;q++){ const Step& s=S[q?last:l0]; const int i=q?el[n-1]:el[0]; auto&e=E[i]; const int dir=ax?(q?1:-1):(q?sx:-sx),dc=ax?(q?sx:-sx):(q?1:-1); // outward direction along and across
            if(s.mid[q]){ P[q]={{s.p[q][0]+.5f,s.p[q][1]+.5f}}; continue; }
            if(e.abut>=0){ auto&u=E[e.abut]; Pt c=centre(i),o=centre(q?el[0]:el[n-1]); const int A=u.ax; float t=std::fabs(c.c[1-A]-o.c[1-A])>.01f?(u.cr+.5f-c.c[1-A])/(c.c[1-A]-o.c[1-A]):0; float v=c.c[A]+(c.c[A]-o.c[A])*t; P[q].c[1-A]=u.cr+.5f; const float lo=u.lo+.0f,hi=u.hi+1.f; if(v<=lo+.6f){ v=lo; } else if(v>=hi-.6f){ v=hi; }
                if(v==lo||v==hi){ if(A==ax){ cut[q]=A; P[q].c[1-A]=u.cr+.5f+(e.side<0?.25f:-.25f); } else v+=v==lo?.5f:-.5f; } P[q].c[A]=v; if(e.ax>=0) e.dead=true; else done[i]=1; continue; }
            if(e.ax==1-ax){ int d=ax?(q?sx:-sx):(q?1:-1); (void)d; P[q]={{s.p[q][0]+.5f,s.p[q][1]+.5f}}; if(E[i].len()<=2&&e.ln.size()==1&&curved(i,1-ax,1)==false&&curved(i,1-ax,-1)==false){ /* short foot */ } continue; }
            const float L=e.to(ax)-e.from(ax)+1.f; int fx=ax?e.cross(1):(dir>0?e.to(0):e.from(0)),fy=ax?(dir>0?e.to(1):e.from(1)):e.cross(0); int other=e.ax<0?-1:runAt(1-ax,fx,fy); bool more=false,apex=false,turn=false; for(int l:e.ln){ auto&z=S[l]; int zq=z.e[0]==i?0:1; if(&z==&s) continue; int zd=endOf(e,z,zq,ax); if(zd==dir&&!z.mid[zq]) { more=true; } else if(z.kind==2) apex=true; else turn=true; } (void)turn;
            if(e.ax<0&&more){ P[q]=centre(i); joint[q]=true; continue; }
            if(other>=0){ auto&b=E[other]; const int cc=e.cr+dc,k=dir>0?e.hi:e.lo; int st=(cc==b.lo||cc==b.hi)?(ax?runAt(1,cc,k):runAt(0,k,cc)):-1; if(st>=0&&(dir>0?E[st].lo:E[st].hi)==k&&E[st].len()>=3){ P[q].c[1-ax]=cc+.5f; P[q].c[ax]=k+.5f+dir*.4f; joint[q]=true; stem[q]=st; e.dead=true; continue; } }
            if(other>=0&&L<=mean+1.6f){ P[q].c[1-ax]=e.cr+.5f; P[q].c[ax]=(dir>0?e.hi:e.lo)+.5f; e.dead=true; continue; }
            if(more||L>mean+(apex?.6f:1.01f)){ P[q].c[1-ax]=e.cross(ax)+.5f; float nearE=dir>0?(float)e.from(ax):e.to(ax)+1.f; float in=std::min(L*.5f,std::max(.5f,mean*.35f)); P[q].c[ax]=nearE+dir*in; joint[q]=true; if(e.ax>=0) stem[q]=i; continue; }
            P[q].c[1-ax]=e.cross(ax)+.5f+(apex?0:dc*.12f); P[q].c[ax]=dir>0?e.to(ax)+1.f:(float)e.from(ax); cut[q]=ax; if(e.ax>=0) e.dead=true; else done[i]=1; }
        for(int i=1;i<n-1;i++){ if(E[el[i]].ax>=0) E[el[i]].dead=true; else done[el[i]]=1; } for(int q=0;q<2;q++){ int i=q?el[n-1]:el[0]; if(E[i].ax<0) done[i]=1; }
        std::vector<Pt> pl{P[0],P[1]}; std::vector<int> at2{0,n-1}; for(size_t k=0;k+1<pl.size();){ float bd=.62f; int bi=-1; for(int i=at2[k]+1;i<at2[k+1];i++){ Pt c=centre(el[i]); float t=(c.c[ax]-pl[k].c[ax])/(pl[k+1].c[ax]-pl[k].c[ax]+1e-6f); float d=std::fabs(pl[k].c[1-ax]+(pl[k+1].c[1-ax]-pl[k].c[1-ax])*t-c.c[1-ax]); if(d>bd){bd=d;bi=i;} } if(bi>=0){ pl.insert(pl.begin()+k+1,centre(el[bi])); at2.insert(at2.begin()+k+1,bi); } else k++; }
        for(int q=0;q<2;q++) if(stem[q]>=0){ auto&e=E[stem[q]]; const int dir=ax?(q?1:-1):(q?sx:-sx); Pt&K=q?pl.back():pl.front(),&N=q?pl[pl.size()-2]:pl[1]; int arms=0; for(int l:e.ln) if(S[l].kind==2&&!S[l].mid[S[l].e[0]==stem[q]?0:1]&&endOf(e,S[l],S[l].e[0]==stem[q]?0:1,ax)==-dir) arms++;
            if(arms>1){ trim(stem[q],-dir,K.c[ax]); C.disc(K,1.f); continue; } float vx=N.c[0]-K.c[0],vy=N.c[1]-K.c[1],L=std::sqrt(vx*vx+vy*vy),room=dir>0?e.t1-K.c[ax]:K.c[ax]-e.t0; if(curved(stem[q],ax,dir)) room-=.5f; float d1=std::min(2.2f,L*.6f),d2=std::clamp(room*.5f,.1f,1.6f); Pt F{{K.c[0]+vx/L*d1,K.c[1]+vy/L*d1}},T=K; T.c[ax]+=dir*d2; C.bezier(F,K,T,std::max(.86f,std::max(std::fabs(vx),std::fabs(vy))/L),1.f); trim(stem[q],-dir,T.c[ax]); K=F; }
        auto lineAt=[&](float v){ for(size_t k=0;k+1<pl.size();k++){ float a=pl[k].c[ax],b=pl[k+1].c[ax]; if((v>=std::min(a,b)&&v<=std::max(a,b))||k+2==pl.size()) return pl[k].c[1-ax]+(pl[k+1].c[1-ax]-pl[k].c[1-ax])*(v-a)/(b-a+1e-6f); } return 0.f; };
        for(int i:el) if(E[i].ax==ax&&E[i].dead) for(auto&b:E) if(!b.gone&&b.ax==1-ax&&b.cr>=E[i].lo&&b.cr<=E[i].hi&&b.len()>2&&(b.lo==E[i].cr||b.hi==E[i].cr)&&b.cr>std::min(pl[0].c[ax],pl.back().c[ax])&&b.cr+1<std::max(pl[0].c[ax],pl.back().c[ax])){ float v=lineAt(b.cr+.5f); if(b.lo==E[i].cr) b.t0=std::max(b.t0,v); else b.t1=std::min(b.t1,v); }
        for(int q=0;q<2;q++) if(stem[q]>=0) for(auto&b:E) if(!b.gone&&b.ax==1-ax&&(b.lo==E[stem[q]].cr||b.hi==E[stem[q]].cr)&&b.cr>=E[stem[q]].lo&&b.cr<=E[stem[q]].hi&&!E[stem[q]].dead){ if(b.lo==E[stem[q]].cr) b.t0=std::max(b.t0,b.lo+.5f); else b.t1=std::min(b.t1,b.hi+.5f); }
        for(size_t k=0;k+1<pl.size();k++){ float dx=std::fabs(pl[k+1].c[0]-pl[k].c[0]),dy=std::fabs(pl[k+1].c[1]-pl[k].c[1]),L=std::sqrt(dx*dx+dy*dy)+1e-6f; float wd=std::max(.86f,std::max(dx,dy)/L)*thin; C.line(pl[k],pl[k+1],wd,k==0?cut[0]:-1,k+2==pl.size()?cut[1]:-1); if(k) C.disc(pl[k],wd); if(k==0&&cut[0]<0) C.disc(pl[0],wd); if(k+2==pl.size()&&cut[1]<0) C.disc(pl[k+1],wd); } }
    for(size_t i=0;i<E.size();i++){ auto&e=E[i]; if(e.gone||e.dead||e.ax!=0||e.len()!=2||e.ln.size()) continue; for(int q=0;q<2;q++){ int st=runAt(1,q?e.hi:e.lo,e.cr); if(st<0||E[st].len()<4||E[st].lo!=e.cr-1||runAt(1,q?e.lo:e.hi,e.cr)>=0) continue; const float d=q?-1.f:1.f; { const float x0=E[st].cr+(q?1.f:0.f),x1=x0+d*2,yt=e.cr-1.f; C.fill(std::min(x0,x1),yt,std::max(x0,x1),yt+2,[&](float X,float Y){ const float u=std::fabs(X-x0); const float t=yt+std::max(0.f,u-1); return u<=2&&Y>=t&&Y<=t+(u<1?1.2f:1.2f-.2f*(u-1)); }); } e.dead=true; break; } } // flag of the 1
    for(size_t i=0;i<E.size();i++){ auto&e=E[i]; if(e.gone||e.dead) continue; if(e.ax<0){ if(!done[i]) C.rect((float)e.px,(float)e.py,e.px+1.f,e.py+1.f); } else if(e.t1>e.t0){ if(e.ax) C.rect((float)e.cr,e.t0,e.cr+1.f,e.t1); else C.rect(e.t0,(float)e.cr,e.t1,e.cr+1.f); } }
    return C.finish(sc,.12f,.2f);
}

// solid shapes (bold digits, hearts, badges): the pixel outline with its steps drawn as chords; holes that are drawn with strokes are lettering
static std::vector<float> solidGlyph(const uint16_t* rows,int w,int h,int sc,int pad)
{
    auto on=[&](int x,int y){return x>=0&&y>=0&&x<w&&y<h&&(rows[y]>>x&1);}; const int K=std::max(1,(24+sc-1)/sc); std::vector<int> comp((size_t)(w+2)*(h+2),0); auto id=[&](int x,int y)->int&{return comp[(size_t)(y+1)*(w+2)+x+1];}; int nc=0; std::vector<uint8_t> letter{0},thickish{0};
    for(int y=-1;y<=h;y++)for(int x=-1;x<=w;x++) if(!on(x,y)&&!id(x,y)){ nc++; std::vector<std::pair<int,int>> st{{x,y}}; id(x,y)=nc; int px=0,solid=0; while(!st.empty()){ auto [a,b]=st.back(); st.pop_back(); px++; bool thick=false; for(int q=0;q<4;q++){ int sx=q&1?1:-1,sy=q&2?1:-1; if(!on(a+sx,b)&&!on(a,b+sy)&&!on(a+sx,b+sy)) thick=true; } solid+=thick; for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){ int X=a+i,Y=b+j; if(X<-1||Y<-1||X>w||Y>h||on(X,Y)||id(X,Y)) continue; if(i&&j&&nc==1) continue; if(w>=15&&(X<0||X>=w)!=(a<0||a>=w)) continue; id(X,Y)=nc; st.push_back({X,Y}); } } letter.push_back(nc>1&&px>=3&&solid*100<px*45); thickish.push_back(solid*100>=px*20); }
    if(nc==2&&thickish[2]) letter[2]=0; // a single thick hole is a picture (arrow), several thin ones are a word
    std::vector<uint16_t> body(h,0),ink(h,0); bool any=false; for(int y=0;y<h;y++)for(int x=0;x<w;x++){ if(on(x,y)) body[y]|=1<<x; else if(letter[id(x,y)]){ body[y]|=1<<x; ink[y]|=1<<x; any=true; } }
    auto bo=[&](int x,int y){return x>=0&&y>=0&&x<w&&y<h&&(body[y]>>x&1);}; GlyphCanvas C(w,h,sc*K,pad); std::vector<std::vector<Pt>> poly;
    // walk the outline: every pixel edge once, solid side on the right
    std::vector<uint8_t> seen((size_t)(w+1)*(h+1)*4,0); const int DX[4]={1,0,-1,0},DY[4]={0,1,0,-1}; auto wall=[&](int x,int y,int d){ switch(d){case 0:return bo(x,y)&&!bo(x,y-1);case 1:return bo(x-1,y)&&!bo(x,y);case 2:return bo(x-1,y-1)&&!bo(x-1,y);default:return bo(x,y-1)&&!bo(x-1,y-1);} };
    for(int y=0;y<=h;y++)for(int x=0;x<=w;x++)for(int d=0;d<4;d++) if(wall(x,y,d)&&!seen[((size_t)y*(w+1)+x)*4+d]){ struct Ed{int x,y,d,n;}; std::vector<Ed> e; int X=x,Y=y,D=d; while(!seen[((size_t)Y*(w+1)+X)*4+D]){ seen[((size_t)Y*(w+1)+X)*4+D]=1; if(!e.empty()&&e.back().d==D) e.back().n++; else e.push_back({X,Y,D,1}); X+=DX[D];Y+=DY[D]; for(int t:{3,0,1}) if(wall(X,Y,(D+t)&3)){ D=(D+t)&3; break; } } if(e.size()>1&&e.back().d==e[0].d){ e[0].x=e.back().x;e[0].y=e.back().y;e[0].n+=e.back().n; e.pop_back(); }
        std::vector<Pt> p; const int n=(int)e.size(); auto turnAt=[&](int i){ return (e[(i+1)%n].d-e[i].d+4)&3; }; std::vector<uint8_t> step(n,0),rnd; // steps of a slope or a round corner, not serifs and jogs
        auto alt=[&](int i){ i=(i+2*n)%n; return e[i].n<=2&&turnAt((i+n-1)%n)!=turnAt(i); }; for(int i=0;i<n&&n>4;i++) if(alt(i)&&alt(i+1)&&((e[i].n==1&&e[(i+1)%n].n==1)||alt(i-1)||alt(i+2))) step[i]=step[(i+1)%n]=1;
        for(int i=0;i<n;i++){ auto&a=e[i],&b=e[(i+1)%n]; const Pt c{{(float)b.x,(float)b.y}}; const bool pinch=bo(b.x,b.y)==bo(b.x-1,b.y-1)&&bo(b.x-1,b.y)==bo(b.x,b.y-1); if(!step[i]&&!step[(i+1)%n]&&!pinch){ p.push_back(c); rnd.push_back(0); continue; }
            float da=std::min(a.n*.5f,1.f),db=std::min(b.n*.5f,1.f); p.push_back({{c.c[0]-DX[a.d]*da,c.c[1]-DY[a.d]*da}}); p.push_back({{c.c[0]+DX[b.d]*db,c.c[1]+DY[b.d]*db}}); rnd.push_back(1); rnd.push_back(1); }
        for(int it=0;it<2;it++){ std::vector<Pt> q; std::vector<uint8_t> u; const int m=(int)p.size(); for(int i=0;i<m;i++){ if(!rnd[i]){ q.push_back(p[i]); u.push_back(0); continue; } for(int s=-1;s<=1;s+=2){ auto&o=p[(i+m+s)%m]; q.push_back({{p[i].c[0]*.75f+o.c[0]*.25f,p[i].c[1]*.75f+o.c[1]*.25f}}); u.push_back(1); } } p=q; rnd=u; }
        poly.push_back(p); }
    for(int y=0;y<C.H;y++){ const float fy=(y+.5f)/C.S-pad; std::vector<std::pair<float,int>> xs; for(auto&p:poly) for(size_t i=0;i<p.size();i++){ auto&a=p[i],&b=p[(i+1)%p.size()]; if((a.c[1]<=fy)==(b.c[1]<=fy)) continue; xs.push_back({a.c[0]+(b.c[0]-a.c[0])*(fy-a.c[1])/(b.c[1]-a.c[1]),b.c[1]>a.c[1]?1:-1}); } std::sort(xs.begin(),xs.end()); int wn=0; for(size_t i=0;i+1<xs.size();i++){ wn+=xs[i].second; if(wn) for(int x=std::max(0,(int)std::ceil((xs[i].first+pad)*C.S-.5f));x<C.W&&(x+.5f)/C.S-pad<xs[i+1].first;x++) C.m[(size_t)y*C.W+x]=1; } }
    auto o=C.finish(sc,.25f,.35f); if(any){ auto t=flexGlyph(ink.data(),w,h,sc,pad,.08f); for(size_t i=0;i<o.size();i++) o[i]*=1-t[i]; } return o;
}
// draws a hand-made outline of FlexHints.h; the shape never leaves its pixel box
static std::vector<float> hintGlyph(const char* c,int w,int h,int sc,int pad)
{
    const int K=std::max(1,(24+sc-1)/sc); GlyphCanvas A(w,h,sc*K,pad),B(w,h,sc*K,pad); GlyphCanvas* C=&A; bool cut=false; float wd=1; Pt o{{0,0}}; bool fresh=true; auto num=[&]{ char* e=nullptr; const float v=std::strtof(c,&e); c=e; return v; };
    while(*c){ const char op=*c++; if(op==' ') continue; if(op=='X'){ C=&B; cut=true; continue; } if(op=='w'){ wd=num(); continue; }
        if(op=='P'){ std::vector<Pt> p((size_t)num()); float x0=99,x1=-99,y0=99,y1=-99; for(auto&q:p){ q.c[0]=num(); q.c[1]=num(); x0=std::min(x0,q.c[0]);x1=std::max(x1,q.c[0]);y0=std::min(y0,q.c[1]);y1=std::max(y1,q.c[1]); } C->fill(x0,y0,x1,y1,[&](float x,float y){ bool in=false; for(size_t i=0;i<p.size();i++){ auto&a=p[i],&b=p[(i+1)%p.size()]; if((a.c[1]<=y)!=(b.c[1]<=y)&&x<a.c[0]+(b.c[0]-a.c[0])*(y-a.c[1])/(b.c[1]-a.c[1])) in=!in; } return in; }); continue; }
        float a[5]={0,0,0,0,0}; const int n=op=='U'?5:op=='M'||op=='L'||op=='H'||op=='V'?2:4; for(int i=0;i<n;i++) a[i]=num(); const Pt e{{a[n==4&&op=='Q'?2:0],a[n==4&&op=='Q'?3:1]}};
        if(op=='M'){ o=e; fresh=true; continue; }
        if(op=='L'||op=='H'||op=='V'||op=='Q'){ if(!fresh) C->disc(o,wd); Pt q=o; if(op=='L') C->seg(o,e,wd,wd); else { const int ax=op=='H'?0:1,N=28; for(int k=1;k<=N;k++){ const float t=(float)k/N; Pt p; if(op=='Q') for(int i=0;i<2;i++) p.c[i]=(1-t)*(1-t)*o.c[i]+2*t*(1-t)*a[i]+t*t*e.c[i]; else { p.c[ax]=o.c[ax]+(e.c[ax]-o.c[ax])*std::sin(t*1.5707963f); p.c[1-ax]=e.c[1-ax]+(o.c[1-ax]-e.c[1-ax])*std::cos(t*1.5707963f); } C->seg(q,p,wd,wd); q=p; } } o=e; fresh=false; continue; }
        if(op=='S'||op=='T'){ C->line({{a[0],a[1]}},{{a[2],a[3]}},wd,op=='S',op=='S'); continue; }
        if(op=='R'){ C->rect(a[0],a[1],a[2],a[3]); continue; }
        if(op=='U'){ const float r=a[4]; C->fill(a[0],a[1],a[2],a[3],[&](float x,float y){ if(x<a[0]||x>a[2]||y<a[1]||y>a[3]) return false; const float dx=std::max({a[0]+r-x,x-a[2]+r,0.f}),dy=std::max({a[1]+r-y,y-a[3]+r,0.f}); return dx*dx+dy*dy<=r*r; }); continue; }
        if(op=='B'){ C->fill(a[0]-a[2],a[1]-a[3],a[0]+a[2],a[1]+a[3],[&](float x,float y){ return gsq((x-a[0])/a[2])+gsq((y-a[1])/a[3])<=1; }); continue; }
        if(op=='O'||op=='N'){ const int N=op=='O'?96:48; Pt q{{0,0}}; for(int k=0;k<=N;k++){ const float t=(float)k/N*6.2831853f; const Pt p=op=='O'?Pt{{a[0]+a[2]*std::cos(t),a[1]+a[3]*std::sin(t)}}:Pt{{a[0]+(a[1]-a[0])*k/N,a[2]-a[3]*std::sin(t)}}; if(k) C->seg(q,p,wd,wd); q=p; } } }
    auto clip=[&](GlyphCanvas& G){ for(int y=0;y<G.H;y++)for(int x=0;x<G.W;x++){ const float X=(x+.5f)/G.S-pad,Y=(y+.5f)/G.S-pad; if(X<0||Y<0||X>w||Y>h) G.m[(size_t)y*G.W+x]=0; } }; clip(A);
    auto out=A.finish(sc,cut?.25f:.12f,cut?.3f:.2f); if(cut){ clip(B); auto t=B.finish(sc,.1f,.18f); for(size_t i=0;i<out.size();i++) out[i]*=1-t[i]; } return out;
}
static std::vector<float> flexPart(const uint16_t* rows,int w,int h,int sc,int pad)
{
    { const uint64_t k=flexKey(rows,w,h); for(auto&t:kFlexHints) if(t.w==w&&t.h==h&&t.key==k) return hintGlyph(t.draw,w,h,sc,pad); }
    auto on=[&](int x,int y){return x>=0&&y>=0&&x<w&&y<h&&(rows[y]>>x&1);}; auto blk=[&](int x,int y){return on(x,y)&&on(x+1,y)&&on(x,y+1)&&on(x+1,y+1);};
    int px=0,solid=0; for(int y=0;y<h;y++)for(int x=0;x<w;x++) if(on(x,y)){px++; if(blk(x,y)||blk(x-1,y)||blk(x,y-1)||blk(x-1,y-1))solid++;}
    if(solid*100>px*45) return solidGlyph(rows,w,h,sc,pad);
    // curves and diagonals get lighter until the letter weighs what its pixels weigh
    std::vector<float> o; float dev=0; for(float l=.08f;l<.33f;l+=.06f){ o=flexGlyph(rows,w,h,sc,pad,l); double a=0; for(float v:o) a+=v; dev=(float)(a/(sc*sc)/std::max(1,px)-1); if(dev<=.11f) break; }
    if(std::fabs(dev)>.25f){ auto q=solidGlyph(rows,w,h,sc,pad); double a=0; for(float v:q) a+=v; if(std::fabs(a/(sc*sc)/std::max(1,px)-1)<std::fabs(dev)*.6) return q; }
    return o;
}
// an accent (grave, acute, circumflex, tilde, caron, ring) is drawn apart from its letter, also where the pixels of the two touch
static std::vector<float> flexDraw(const uint16_t* rows,int w,int h,int sc,int pad)
{
    { const uint64_t k=flexKey(rows,w,h); for(auto&t:kFlexHints) if(t.w==w&&t.h==h&&t.key==k) return hintGlyph(t.draw,w,h,sc,pad); }
    int cut=0; const char* own=nullptr; int lo=0; if(h>=8&&rows[0]&&!rows[1]&&rows[2]){ const unsigned a=rows[0]/(rows[0]&(0u-rows[0])); if(a==5) cut=1; } // two dots
    if(h>=8&&rows[0]&&rows[1]){ const unsigned a=rows[0],b=rows[1],c=rows[2]; lo=0; while(!((a|b)>>lo&1)) lo++; const unsigned A=a>>lo,B=b>>lo,P=A<<4|B; auto one=[](unsigned v){return v&&!(v&(v-1));};
        const bool ring=A==2&&B==5&&(c>>lo)==2&&rows[3]&&rows[3]!=(c<<1|c>>1); const bool peak=one(c)&&rows[3]==(c<<1|c>>1); if(ring) cut=3; else if((P==0x12||P==0x21||P==0x25||P==0x52||P==0xA5)&&(!c||!one(c)||peak)&&c!=b) cut=2; const bool touch=c!=0; if(A==10&&B==5) own="w .9 N .05 3.95 1 .52"; else if(cut==2&&touch) own=P==0x12?"w .95 S .5 0 1.4 1.65":P==0x21?"w .95 S 1.5 0 .6 1.65":P==0x25?"w .85 M .35 1.45 L 1.5 .45 L 2.65 1.45":"w .85 M .35 .3 L 1.5 1.3 L 2.65 .3"; } // a little shorter where it would run into the letter
    if(!cut) return flexPart(rows,w,h,sc,pad);
    std::vector<float> o((size_t)(w+2*pad)*sc*(h+2*pad)*sc,0); auto put=[&](const std::vector<float>& a,int x0,int y0,int aw,int ah){ const int W=(w+2*pad)*sc,V=(aw+2*pad)*sc; for(int y=0;y<(ah+2*pad)*sc;y++)for(int x=0;x<V;x++){ const int X=x+x0*sc,Y=y+y0*sc; if(X>=W||Y>=(h+2*pad)*sc) continue; float& d=o[(size_t)Y*W+X]; d=std::max(d,a[(size_t)y*V+x]); } };
    auto box=[&](int y0,int y1,const char* draw){ while(y0<y1&&!rows[y0]) y0++; unsigned m=0; for(int y=y0;y<y1;y++) m|=rows[y]; int x0=0,x1=w; while(!(m>>x0&1)) x0++; while(!(m>>(x1-1)&1)) x1--; uint16_t r[16]={0}; for(int y=y0;y<y1;y++) r[y-y0]=rows[y]>>x0; put(draw?hintGlyph(draw,x1-x0,y1-y0,sc,pad):flexPart(r,x1-x0,y1-y0,sc,pad),x0,y0,x1-x0,y1-y0); };
    box(0,cut,own); box(cut,h,nullptr); return o;
}
}
