#include "fx/TexturePipeline.h"
#include "frontend/glad/glad.h"
#if __has_include("profile/ProfileRuntime.h")
#include "profile/ProfileRuntime.h"
#define DUO_HAS_PROFILE 1
#endif
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>
#include <unordered_map>
#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif
namespace duo {
namespace {
typedef float v4 __attribute__((vector_size(16)));
inline v4 splat(float f){ return v4{f,f,f,f}; }
inline v4 vmin(v4 a,v4 b){ return a<b?a:b; }
inline v4 vmax(v4 a,v4 b){ return a>b?a:b; }
inline float sum3(v4 a){ return a[0]+a[1]+a[2]; }
constexpr int P=8;                                       // wrap-aware border, in source texels
struct Img { int w=0,h=0; std::vector<v4> p; Img(){} Img(int W,int H):w(W),h(H),p(size_t(W)*H,splat(0)){}
    v4& at(int x,int y){return p[size_t(y)*w+x];} const v4& at(int x,int y)const{return p[size_t(y)*w+x];}
    const v4& cl(int x,int y)const{ return at(std::clamp(x,0,w-1),std::clamp(y,0,h-1)); } };
int wrapIdx(int i,int n,bool rep,bool flip){
    if(!rep) return std::clamp(i,0,n-1);
    if(!flip){ i%=n; return i<0?i+n:i; }
    int m=2*n; i%=m; if(i<0)i+=m; return i<n?i:m-1-i;
}
struct Tensor { Img t; float a(float x,float y,float& dx,float& dy) const { // returns anisotropy, dx/dy = edge direction
        x=std::clamp(x,0.f,t.w-1.001f); y=std::clamp(y,0.f,t.h-1.001f); int ix=int(x),iy=int(y); float fx=x-ix,fy=y-iy;
        v4 v=(t.at(ix,iy)*splat(1-fx)+t.at(ix+1,iy)*splat(fx))*splat(1-fy)+(t.at(ix,iy+1)*splat(1-fx)+t.at(ix+1,iy+1)*splat(fx))*splat(fy);
        float E=v[0],G=v[1],F=v[2]; float d=std::sqrt((E-G)*(E-G)+4*F*F); float l1=(E+G+d)*.5f,l2=(E+G-d)*.5f;
        float ang=.5f*std::atan2(2*F,E-G); dx=-std::sin(ang); dy=std::cos(ang);
        float s=l1+l2; if(s<1e-5f) return 0; return (l1-l2)/(s+2e-4f)*std::min(1.f,s*400.f); } };
Tensor makeTensor(const Img& s,float sigma){
    Img g(s.w,s.h);
    for(int y=0;y<s.h;y++)for(int x=0;x<s.w;x++){
        v4 a=s.cl(x-1,y-1),b=s.cl(x,y-1),c=s.cl(x+1,y-1),d=s.cl(x-1,y),e=s.cl(x+1,y),f=s.cl(x-1,y+1),h=s.cl(x,y+1),i=s.cl(x+1,y+1);
        v4 gx=(c+splat(2)*e+i-a-splat(2)*d-f)*splat(.125f), gy=(f+splat(2)*h+i-a-splat(2)*b-c)*splat(.125f);
        v4 xx=gx*gx,yy=gy*gy,xy=gx*gy; g.at(x,y)=v4{sum3(xx)+xx[3],sum3(yy)+yy[3],sum3(xy)+xy[3],0}; }
    int r=int(std::ceil(sigma*2)); std::vector<float> k(r+1); float t=0; for(int i=0;i<=r;i++){k[i]=std::exp(-.5f*i*i/(sigma*sigma)); t+=i?2*k[i]:k[i];} for(auto&q:k)q/=t;
    Img u(s.w,s.h),v(s.w,s.h);
    for(int y=0;y<s.h;y++)for(int x=0;x<s.w;x++){ v4 a=splat(0); for(int i=-r;i<=r;i++)a+=g.cl(x+i,y)*splat(k[std::abs(i)]); u.at(x,y)=a; }
    for(int y=0;y<s.h;y++)for(int x=0;x<s.w;x++){ v4 a=splat(0); for(int i=-r;i<=r;i++)a+=u.cl(x,y+i)*splat(k[std::abs(i)]); v.at(x,y)=a; }
    return Tensor{std::move(v)};
}
inline float cubic(float x,float B,float C){ x=std::fabs(x); if(x<1) return ((12-9*B-6*C)*x*x*x+(-18+12*B+6*C)*x*x+(6-2*B))/6;
    if(x<2) return ((-B-6*C)*x*x*x+(6*B+30*C)*x*x+(-12*B-48*C)*x+(8*B+24*C))/6;
    return 0; }
// Edge-direction-adaptive bicubic. The kernel is stretched along the local edge and stays sharp across it.
Img directionalCubic(const Img& s,const Tensor& T,int scale,int margin){   // margin = output border kept, in source texels
    int W=(s.w-2*P+2*margin)*scale,H=(s.h-2*P+2*margin)*scale; Img o(W,H);
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){
        float sx=(x+.5f)/scale-.5f+P-margin, sy=(y+.5f)/scale-.5f+P-margin; int ix=int(std::floor(sx)),iy=int(std::floor(sy));
        v4 a=s.cl(ix,iy),b=s.cl(ix+1,iy),c=s.cl(ix,iy+1),d=s.cl(ix+1,iy+1); v4 lo=vmin(vmin(a,b),vmin(c,d)),hi=vmax(vmax(a,b),vmax(c,d));
        float dx,dy,A=T.a(sx,sy,dx,dy); float st=1.f/(1.f+.9f*A), B=.33f*A+.05f; v4 acc=splat(0); float ws=0; int R=A>.05f?3:1;
        for(int j=-R;j<=R+1;j++)for(int i=-R;i<=R+1;i++){ float px=ix+i-sx,py=iy+j-sy; float u=(px*dx+py*dy)*st,v=(-px*dy+py*dx);
            float w=cubic(u,1.f/3+.3f*A,1.f/3-.15f*A)*cubic(v,B,.5f-.2f*B); if(w==0)continue; ws+=w; acc+=s.cl(ix+i,iy+j)*splat(w); }
        v4 r=acc/splat(ws); v4 pad=(hi-lo)*splat(.08f); r=vmin(vmax(r,lo-pad),hi+pad); o.at(x,y)=vmin(vmax(r,splat(0)),splat(1)); }
    return o;
}
Img resize(const Img& s,int scale,int margin,bool nearest){
    int W=(s.w-2*P+2*margin)*scale,H=(s.h-2*P+2*margin)*scale; Img o(W,H);
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){ if(nearest){o.at(x,y)=s.cl(x/scale+P-margin,y/scale+P-margin);continue;}
        float sx=(x+.5f)/scale-.5f+P-margin, sy=(y+.5f)/scale-.5f+P-margin; int ix=int(std::floor(sx)),iy=int(std::floor(sy)); float fx=sx-ix,fy=sy-iy;
        o.at(x,y)=(s.cl(ix,iy)*splat(1-fx)+s.cl(ix+1,iy)*splat(fx))*splat(1-fy)+(s.cl(ix,iy+1)*splat(1-fx)+s.cl(ix+1,iy+1)*splat(fx))*splat(fy); }
    return o;
}
// Anisotropic generalised Kuwahara, 8 soft sectors: every pixel takes the mean of its calmest neighbourhoods.
struct KTap{ int16_t dx,dy; uint8_t s0,s1; float w0,w1; };
struct KTable{ std::vector<KTap> k[16][3]; int radius=0; };
KTable makeK(float radius){
    KTable T; for(int o=0;o<16;o++)for(int a=0;a<3;a++){ float A=a*.5f, st=1+A*.8f, sq=1/(1+A*.45f); float ang=o*3.14159265f/16, c=std::cos(ang),s=std::sin(ang); int R=int(std::ceil(radius*st)); T.radius=std::max(T.radius,R);
        for(int y=-R;y<=R;y++)for(int x=-R;x<=R;x++){ float u=(x*c+y*s)/(radius*st),v=(-x*s+y*c)/(radius*sq); float r2=u*u+v*v; if(r2>1.f)continue; KTap t; t.dx=x;t.dy=y; float g=std::exp(-r2*1.6f);
            if(x==0&&y==0){ for(int q=0;q<8;q++){ t.s0=t.s1=q; t.w0=g*.125f; t.w1=0; T.k[o][a].push_back(t);} continue; }
            float th=std::atan2(v,u)/(3.14159265f/4); if(th<0)th+=8; int q=int(th); float f=th-q; f=f*f*(3-2*f); t.s0=q&7;t.s1=(q+1)&7;t.w0=g*(1-f);t.w1=g*f; T.k[o][a].push_back(t); } }
    return T;
}
Img kuwahara(const Img& s,const Tensor& T,int scale,int margin,int outMargin){
    static std::mutex m; static std::unordered_map<int,KTable> cache; const KTable* K; { std::lock_guard l(m); auto it=cache.find(scale); if(it==cache.end())it=cache.emplace(scale,makeK(scale==1?2.0f:scale*1.35f)).first; K=&it->second; }
    int off=(margin-outMargin)*scale; Img o(s.w-2*off,s.h-2*off);
    for(int y=0;y<o.h;y++)for(int x=0;x<o.w;x++){ int X=x+off,Y=y+off;
        // flat fast path
        v4 c=s.at(X,Y); { int r=K->radius; v4 mn=c,mx=c; for(int j=-r;j<=r;j+=r)for(int i=-r;i<=r;i+=r){v4 q=s.cl(X+i,Y+j);mn=vmin(mn,q);mx=vmax(mx,q);} int h=std::max(1,r/2); for(int j=-h;j<=h;j+=h)for(int i=-h;i<=h;i+=h){v4 q=s.cl(X+i,Y+j);mn=vmin(mn,q);mx=vmax(mx,q);} v4 d=mx-mn; if(sum3(d)+d[3]<.02f){o.at(x,y)=c;continue;} }
        float dx,dy,A=T.a((X+.5f)/scale-.5f+P-margin,(Y+.5f)/scale-.5f+P-margin,dx,dy); float ang=std::atan2(dy,dx); if(ang<0)ang+=3.14159265f; int oi=int(ang/3.14159265f*16+.5f)&15; int ai=std::clamp(int(A*2+.5f),0,2);
        v4 mu[8],sq[8]; float w[8]; for(int i=0;i<8;i++){mu[i]=sq[i]=splat(0);w[i]=0;}
        for(const KTap& t:K->k[oi][ai]){ v4 q=s.cl(X+t.dx,Y+t.dy),q2=q*q; mu[t.s0]+=q*splat(t.w0);sq[t.s0]+=q2*splat(t.w0);w[t.s0]+=t.w0; mu[t.s1]+=q*splat(t.w1);sq[t.s1]+=q2*splat(t.w1);w[t.s1]+=t.w1; }
        v4 acc=splat(0); float ws=0; for(int i=0;i<8;i++){ if(w[i]<=0)continue; v4 a=mu[i]/splat(w[i]),v=sq[i]/splat(w[i])-a*a; float sd=std::max(0.f,sum3(v)+v[3]); float q=1+sd*220.f; q*=q; q*=q; float g=1/q; acc+=a*splat(g); ws+=g; }
        o.at(x,y)=acc/splat(ws); }
    return o;
}
// Fitted colour boundaries: label colour regions, give antialiased texels a fractional membership, evaluate a smooth
// direction-aware membership field at output resolution and cut it at the zero crossing with an analytic 1-texel edge.
Img fittedBoundaries(const Img& s,const Tensor& T,int scale){
    const int n=s.w*s.h; struct Cl{v4 c;float n;v4 sum;}; std::vector<Cl> cl; std::vector<int16_t> lab(n);
    auto dist=[](v4 a,v4 b){ v4 d=a-b; float rm=(a[0]+b[0])*.5f; return std::sqrt((2+rm)*d[0]*d[0]+4*d[1]*d[1]+(3-rm)*d[2]*d[2]+3*d[3]*d[3])/3.f; };
    { std::unordered_map<uint32_t,std::pair<int,v4>> hist; std::vector<uint32_t> key(n); for(int i=0;i<n;i++){ v4 q=s.p[i]*splat(255)+splat(.5f); uint32_t k=uint32_t(q[0])|uint32_t(q[1])<<8|uint32_t(q[2])<<16|uint32_t(q[3])<<24; key[i]=k; auto&h=hist[k]; h.first++; h.second=s.p[i]; }
      std::vector<std::pair<uint32_t,std::pair<int,v4>>> hv(hist.begin(),hist.end()); std::sort(hv.begin(),hv.end(),[](auto&a,auto&b){return a.second.first!=b.second.first?a.second.first>b.second.first:a.first<b.first;});
      std::unordered_map<uint32_t,int> m; for(auto&[k,h]:hv){ int best=-1;float bd=1e9; for(size_t c=0;c<cl.size();c++){float d=dist(cl[c].c,h.second);if(d<bd){bd=d;best=int(c);}} if(best<0||(bd>.085f&&cl.size()<96)){best=int(cl.size());cl.push_back({h.second,0,splat(0)});} auto&c=cl[best]; c.sum+=h.second*splat(float(h.first));c.n+=h.first; c.c=c.sum/splat(c.n); m[k]=best; }
      for(int i=0;i<n;i++)lab[i]=int16_t(m[key[i]]); }
    struct Mem{int16_t a,b;float t;float inner;}; std::vector<Mem> mem(n);   // membership (1-t) in a, t in b
    for(int y=0;y<s.h;y++)for(int x=0;x<s.w;x++){ int i=y*s.w+x; int l=lab[i]; auto L=[&](int X,int Y){return lab[std::clamp(Y,0,s.h-1)*s.w+std::clamp(X,0,s.w-1)];};
        int same=0; for(int j=-1;j<=1;j++)for(int k=-1;k<=1;k++)if((j||k)&&L(x+k,y+j)==l)same++;
        int n4=(L(x-1,y)==l)+(L(x+1,y)==l)+(L(x,y-1)==l)+(L(x,y+1)==l); mem[i]={int16_t(l),int16_t(l),0,n4==4?1.f:n4>=2?.35f:.12f};
        if(same<=2){ float best=.05f; const int D[4][2]={{1,0},{0,1},{1,1},{1,-1}}; for(auto&d:D){ int a=L(x-d[0],y-d[1]),b=L(x+d[0],y+d[1]); if(a==b||a==l||b==l)continue; if(cl[a].c[3]<.1f||cl[b].c[3]<.1f)continue; v4 A=cl[a].c,B=cl[b].c,ab=B-A,ap=s.p[i]-A; v4 q=ab*ab,r=ab*ap; float ll=sum3(q)+q[3]; if(ll<.02f)continue; float t=(sum3(r)+r[3])/ll; if(t<.08f||t>.92f)continue; float e=dist(A+ab*splat(t),s.p[i]); if(e<best){best=e;mem[i]={int16_t(a),int16_t(b),t,.0f};} } } }
    int W=(s.w-2*P)*scale,H=(s.h-2*P)*scale; Img o(W,H); const int R=4;
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){ float sx=(x+.5f)/scale-.5f+P, sy=(y+.5f)/scale-.5f+P; int ix=int(std::floor(sx)),iy=int(std::floor(sy));
        { int l=lab[iy*s.w+ix]; bool flat=true; for(int j=-1;j<=2&&flat;j++)for(int i=-1;i<=2;i++)if(lab[(iy+j)*s.w+ix+i]!=l){flat=false;break;}
          if(flat){ v4 a=splat(0);float ws=0; for(int j=-1;j<=2;j++)for(int i=-1;i<=2;i++){ float w=cubic(ix+i-sx,.6f,.2f)*cubic(iy+j-sy,.6f,.2f); a+=s.at(ix+i,iy+j)*splat(w);ws+=w;} o.at(x,y)=a/splat(ws); continue; } }
        float dx,dy,A=T.a(sx,sy,dx,dy); float su=.72f+1.5f*A*A, sv=.60f; float iu=.5f/(su*su),iv=.5f/(sv*sv);
        int ids[24]; float f[24],cw[24]; v4 c[24]; int m=0; float tot=0; v4 soft=splat(0); float softw=0;
        auto add=[&](int id,float w,float in,v4 col){ int k=0; for(;k<m;k++)if(ids[k]==id)break; if(k==m){ if(m==24)return; ids[m]=id;f[m]=cw[m]=0;c[m]=splat(0);m++; } f[k]+=w; float q=(w+.002f)*in; cw[k]+=q; c[k]+=col*splat(q); };
        for(int j=-R+1;j<=R;j++)for(int i=-R+1;i<=R;i++){ int X=ix+i,Y=iy+j; if(X<0||Y<0||X>=s.w||Y>=s.h)continue; float px=X-sx,py=Y-sy,u=px*dx+py*dy,v=-px*dy+py*dx; float e=u*u*iu+v*v*iv; if(e>7)continue; float w=std::exp(-e); const Mem&q=mem[Y*s.w+X]; const v4&col=s.at(X,Y); tot+=w; soft+=col*splat(w);softw+=w;
            if(q.t>0){ add(q.a,w*(1-q.t),.0005f,cl[q.a].c); add(q.b,w*q.t,.0005f,cl[q.b].c); } else add(q.a,w,q.inner,col); }
        int b1=0,b2=-1; for(int k=1;k<m;k++)if(f[k]>f[b1])b1=k; for(int k=0;k<m;k++)if(k!=b1&&(b2<0||f[k]>f[b2]))b2=k;
        v4 C1=c[b1]/splat(std::max(cw[b1],1e-9f)); if(b2<0){o.at(x,y)=C1;continue;} v4 C2=c[b2]/splat(std::max(cw[b2],1e-9f));
        float d=(f[b1]-f[b2])/(f[b1]+f[b2]); float slope=1.33f/scale; float cov=std::min(1.f,.5f+.5f*d/slope*1.0f); v4 crisp=C1*splat(cov)+C2*splat(1-cov);
        float con=dist(C1,C2); float g=std::clamp((con-.05f)/.09f,0.f,1.f); g=g*g*(3-2*g); o.at(x,y)=crisp*splat(g)+(soft/splat(softw))*splat(1-g); }
    return o;
}
}
// The outline of a cut-out as a smooth line: the mean of the solid texels nearby, taken along the outline. Fills m with 0..1 and how sure the direction is; dots and corners stay as they were.
static void smoothOutline(const Img& s,int scale,std::vector<v4>& m){
    Img a(s.w,s.h); for(size_t i=0;i<a.p.size();i++) a.p[i]=splat(s.p[i][3]>=.5f?1.f:0.f); const Tensor T=makeTensor(a,1.5f); const int W=(s.w-2*P)*scale,H=(s.h-2*P)*scale; m.assign(size_t(W)*H,splat(0));
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){ const float sx=(x+.5f)/scale-.5f+P,sy=(y+.5f)/scale-.5f+P; const int ix=int(std::floor(sx)),iy=int(std::floor(sy)); const float c=a.cl(ix,iy)[0]; bool flat=true; for(int j=-1;j<=2&&flat;j++)for(int i=-1;i<=2;i++) if(a.cl(ix+i,iy+j)[0]!=c){ flat=false; break; } if(flat) continue;
        float dx,dy; const float A=T.a(sx,sy,dx,dy),k=std::clamp((A-.45f)/.3f,0.f,1.f); if(k<=0) continue; const float su=.55f+1.5f*A*A,iu=.5f/(su*su); float t=0,w=0; for(int j=-3;j<=4;j++)for(int i=-3;i<=4;i++){ const float px=ix+i-sx,py=iy+j-sy,u=px*dx+py*dy,v=-px*dy+py*dx,g=std::exp(-u*u*iu-v*v*2.f); w+=g; t+=g*a.cl(ix+i,iy+j)[0]; }
        m[size_t(y)*W+x]=v4{t/w,k*k*(3-2*k),0,0}; } }
void TexturePipeline::process(const CapTexture& in,uint32_t tp,int filter,int scale,std::vector<uint32_t>& out,int& w,int& h){
    w=in.w;h=in.h; if(w<=0||h<=0||in.rgba.size()<size_t(w)*h){out.clear();w=h=0;return;}
    scale=scale>=4?4:scale>=2?2:1; while(scale>1&&std::max(w,h)*scale>2048)scale/=2; if(filter<=1)scale=1; if(filter==4&&in.translucent)filter=3; // soft alpha has no colour boundaries to fit
    bool rs=tp>>16&1,rt=tp>>17&1,fs=tp>>18&1,ft=tp>>19&1;
    Img src(w+2*P,h+2*P),dil(w+2*P,h+2*P);
    for(int y=0;y<src.h;y++)for(int x=0;x<src.w;x++){ uint32_t c=in.rgba[size_t(wrapIdx(y-P,h,rt,ft))*w+wrapIdx(x-P,w,rs,fs)]; v4 q=v4{float(c&255),float(c>>8&255),float(c>>16&255),float(c>>24)}/splat(255); float a=q[3]; dil.at(x,y)=a>0?v4{q[0],q[1],q[2],1}:splat(0); q*=splat(a); q[3]=a; src.at(x,y)=q; }
    if(in.hasAlpha){ // grow colours into transparent texels (push-pull over a pyramid: complete and smooth)
        std::vector<Img> pyr{dil}; while(pyr.back().w>1||pyr.back().h>1){ Img&u=pyr.back(); Img d((u.w+1)/2,(u.h+1)/2); for(int y=0;y<d.h;y++)for(int x=0;x<d.w;x++){ v4 a=splat(0);float ws=0; for(int j=0;j<2;j++)for(int i=0;i<2;i++){ int X=2*x+i,Y=2*y+j; if(X>=u.w||Y>=u.h)continue; if(u.at(X,Y)[3]>0){a+=u.at(X,Y);ws+=1;} } if(ws>0)d.at(x,y)=a/splat(ws); } pyr.push_back(std::move(d)); }
        for(int l=int(pyr.size())-2;l>=0;l--){ Img&u=pyr[l];const Img&d=pyr[l+1]; for(int y=0;y<u.h;y++)for(int x=0;x<u.w;x++)if(u.at(x,y)[3]<=0)u.at(x,y)=d.at(x/2,y/2); }
        for(int y=0;y<dil.h;y++)for(int x=0;x<dil.w;x++)if(dil.at(x,y)[3]<=0||src.at(x,y)[3]<=0){ v4 a=splat(0);float ws=0; for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){int X=std::clamp(x+i,0,dil.w-1),Y=std::clamp(y+j,0,dil.h-1);if(src.at(X,Y)[3]>0){a+=dil.at(X,Y);ws+=1;}} dil.at(x,y)=ws>0?a/splat(ws):pyr[0].at(x,y); } }
    Img o; if(filter<=1||filter==5) o=resize(src,scale,0,true);
    else { Tensor T=makeTensor(src,filter==4?1.5f:1.1f);
        if(filter==2)o=directionalCubic(src,T,scale,0); else if(filter==3){ Img up=directionalCubic(src,T,scale,4); o=kuwahara(up,T,scale,4,0); } else o=fittedBoundaries(src,T,scale); }
    w=o.w;h=o.h; Img dl=in.hasAlpha?resize(dil,scale,0,filter<=1||filter==5):Img(); bool cut=in.hasAlpha&&!in.translucent; float k=filter==4?1.f:scale*.75f; out.resize(size_t(w)*h); std::vector<v4> line; if(cut&&filter>=3&&filter<5&&scale>1) smoothOutline(src,scale,line);
    for(size_t i=0;i<out.size();i++){ v4 c=o.p[i]; float a=in.hasAlpha?c[3]:1.f; if(in.hasAlpha){ v4 s=a>1e-3f?c/splat(a):dl.p[i]; float t=std::clamp(a*5.f,0.f,1.f); c=s*splat(t)+dl.p[i]*splat(1-t); if(cut&&filter>=2)a=std::clamp((a-.5f)*std::max(1.f,k)+.5f,0.f,1.f); if(!line.empty()&&line[i][1]>0){ const float b=std::clamp((line[i][0]-.5f)*scale*.75f+.5f,0.f,1.f); a+=(b-a)*line[i][1]; } }
        v4 q=vmin(vmax(c,splat(0)),splat(1))*splat(255)+splat(.5f); out[i]=uint32_t(q[0])|uint32_t(q[1])<<8|uint32_t(q[2])<<16|uint32_t(std::clamp(a,0.f,1.f)*255+.5f)<<24; }
}
// ---------------------------------------------------------------------------------------------------------------- cache
struct TexturePipeline::Impl {
    struct Key{ uint64_t h; uint32_t c; bool operator==(const Key&o)const{return h==o.h&&c==o.c;} };
    struct KH{ size_t operator()(const Key&k)const{ return size_t(k.h^(uint64_t(k.c)*0x9E3779B97F4A7C15ull)); } };
    struct Entry{ GLuint tex=0; size_t bytes=0; uint64_t used=0; bool ready=false; int w=0,h=0; };
    struct Job{ Key k; TexPtr t; uint32_t tp; int filter,scale; };
    struct Res{ Key k; std::vector<uint32_t> px; int w,h; double ms; };
    std::unordered_map<Key,Entry,KH> map; std::vector<std::thread> th; std::mutex m; std::condition_variable cv,done; std::deque<Job> q; std::deque<Res> r; bool quit=false; int inflight=0; bool batch=false,many=false;
    size_t bytes=0; uint64_t frame=1,processed=0; double lastMs=0; size_t uploaded=0; float aniso=0;
    void start(){ if(!th.empty())return; const int hc=int(std::thread::hardware_concurrency()), n=many?std::clamp(hc*2/3,2,12):std::clamp(hc/3,1,5); for(int i=0;i<n;i++)th.emplace_back([this]{ for(;;){ Job j; { std::unique_lock l(m); cv.wait(l,[&]{return quit||!q.empty();}); if(quit)return; j=std::move(q.front());q.pop_front();inflight++; }
            Res x; x.k=j.k; auto a=std::chrono::steady_clock::now(); try{ process(*j.t,j.tp,j.filter,j.scale,x.px,x.w,x.h); }catch(const std::bad_alloc&){ x.px=std::vector<uint32_t>(); x.w=x.h=0; } /* out of memory: keep the plain texture */ x.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-a).count(); { std::lock_guard l(m); r.push_back(std::move(x)); inflight--; } done.notify_all(); } }); }
    void stop(){ { std::lock_guard l(m); quit=true; q.clear(); } cv.notify_all(); for(auto&t:th)t.join(); th.clear(); quit=false; r.clear(); }
    void upload(Entry&e,const uint32_t* px,int w,int h,uint32_t tp,int filter){
        GLint old=0,au=0,pbo=0; glGetIntegerv(GL_TEXTURE_BINDING_2D,&old); glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&pbo); (void)au; if(pbo)glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        glPixelStorei(GL_UNPACK_ALIGNMENT,4); glPixelStorei(GL_UNPACK_ROW_LENGTH,0); glPixelStorei(GL_UNPACK_SKIP_PIXELS,0); glPixelStorei(GL_UNPACK_SKIP_ROWS,0);
        if(!e.tex)glGenTextures(1,&e.tex); glBindTexture(GL_TEXTURE_2D,e.tex); glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,px); glGenerateMipmap(GL_TEXTURE_2D);
        auto wr=[&](int b){ return !(tp>>(16+b)&1)?GL_CLAMP_TO_EDGE:(tp>>(18+b)&1)?GL_MIRRORED_REPEAT:GL_REPEAT; };
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,wr(0)); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,wr(1));
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,filter==0?GL_NEAREST_MIPMAP_LINEAR:GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,filter==0?GL_NEAREST:GL_LINEAR);
        if(aniso==0){ glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT,&aniso); while(glGetError()){} aniso=std::clamp(aniso,1.f,8.f); } if(filter)glTexParameterf(GL_TEXTURE_2D,GL_TEXTURE_MAX_ANISOTROPY_EXT,aniso);
        glBindTexture(GL_TEXTURE_2D,old); if(pbo)glBindBuffer(GL_PIXEL_UNPACK_BUFFER,pbo);
        bytes-=e.bytes; e.bytes=size_t(w)*h*16/3; bytes+=e.bytes; e.w=w;e.h=h; uploaded+=e.bytes; }
    void finish(Res& x){ auto it=map.find(x.k); processed++; lastMs=x.ms; if(it==map.end()||x.w<=0)return; upload(it->second,x.px.data(),x.w,x.h,x.k.c<<16,int(x.k.c>>8&15)); it->second.ready=true; }
    void poll(bool all){ while(all||uploaded<(12u<<20)){ Res x; { std::lock_guard l(m); if(r.empty())return; x=std::move(r.front()); r.pop_front(); } finish(x); } }
};
TexturePipeline::TexturePipeline():d(new Impl){} TexturePipeline::~TexturePipeline(){ shutdown(); }
unsigned TexturePipeline::get(const TexPtr& t0,uint32_t tp,const Settings& s,const ProfileRuntime* prof,bool sprite){
    TexPtr t=t0; if(!t)return 0; int f=std::clamp(s.gfx_texfilter,0,4),sc=s.gfx_texscale>=4?4:s.gfx_texscale>=2?2:1; (void)prof; bool raw=false;
#ifdef DUO_HAS_PROFILE
    if(prof&&s.profile_enabled)if(const TextureRule* r=prof->texture(t->hash)){
        if(r->replacement){ t=r->replacement; f=std::min(f,1); } else if(r->exclude){ f=0; raw=true; } else { if(r->filter>=0&&f==3)f=std::min(r->filter,4); /* the profile refines the default filter; any other choice of the player wins */ if(r->scale>0)sc=r->scale>=4?4:r->scale>=2?2:1; } }
#endif
    if(t->w<=0||t->h<=0||t->rgba.size()<size_t(t->w)*t->h)return 0; if(f>1&&t->tag=="finished") f=1; // a picture that was made large already (TreeGen): the filters would only soften it
    if(sprite&&!raw&&t==t0&&(s.gfx_sprites==1||(s.gfx_sprites==0&&f>0))){ f=s.gfx_sprites?4:5; sc=4; }
    if(f<=1)sc=1; uint32_t wrap=tp>>16&15; Impl::Key k{t->hash,wrap|uint32_t(f)<<8|uint32_t(sc)<<12}; auto it=d->map.find(k);
    if(it!=d->map.end()&&(it->second.ready||!synchronous||d->batch)){ it->second.used=d->frame; return it->second.tex; }
    if(d->batch){ if(f>1){ d->map[k].used=d->frame; std::lock_guard l(d->m); d->q.push_back({k,t,tp,f,sc}); } return 0; }
    if(synchronous||f<=1){ Impl::Res x; x.k=k; auto a=std::chrono::steady_clock::now(); try{ process(*t,tp,f,sc,x.px,x.w,x.h); }catch(const std::bad_alloc&){ process(*t,tp,1,1,x.px,x.w,x.h); } x.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-a).count(); auto&e=d->map[k]; e.used=d->frame; d->finish(x); return e.tex; }
    auto&e=d->map[k]; e.used=d->frame; std::vector<uint32_t> px;int w,h; process(*t,tp,1,1,px,w,h); d->upload(e,px.data(),w,h,tp,1);
    { std::lock_guard l(d->m); d->q.push_back({k,t,tp,f,sc}); } d->start(); d->cv.notify_one(); return e.tex;
}
void TexturePipeline::prepare(const RenderScene& S,const Settings& s,const ProfileRuntime* prof){
    if(!synchronous)return; d->batch=true; for(auto& i:S.draws)if(i.texture)get(i.texture,i.texParam,s,prof,i.flags&RD_Sprite); d->batch=false;
    { std::lock_guard l(d->m); if(d->q.empty()&&!d->inflight&&d->r.empty())return; } d->many=true; d->start(); d->cv.notify_all();
    for(;;){ Impl::Res x; { std::unique_lock l(d->m); d->done.wait(l,[&]{ return !d->r.empty()||(d->q.empty()&&!d->inflight); }); if(d->r.empty())return; x=std::move(d->r.front()); d->r.pop_front(); } d->finish(x); } // uploaded one by one: the memory stays small
}
void TexturePipeline::trim(){ d->uploaded=0; d->poll(false); d->frame++; if(d->bytes<=budgetBytes)return;
    std::vector<std::pair<uint64_t,Impl::Key>> v; for(auto&[k,e]:d->map)if(e.used+2<d->frame)v.push_back({e.used,k}); std::sort(v.begin(),v.end(),[](auto&a,auto&b){return a.first<b.first;});
    for(auto&[u,k]:v){ if(d->bytes<=budgetBytes*3/4)break; auto it=d->map.find(k); glDeleteTextures(1,&it->second.tex); d->bytes-=it->second.bytes; d->map.erase(it); } }
void TexturePipeline::clear(){ { std::lock_guard l(d->m); d->q.clear(); } for(auto&[k,e]:d->map)if(e.tex)glDeleteTextures(1,&e.tex); d->map.clear(); d->bytes=0; }
void TexturePipeline::shutdown(){ d->stop(); if(!d->map.empty())clear(); }
TexturePipeline::Stats TexturePipeline::stats() const { Stats s; s.textures=d->map.size(); s.bytes=d->bytes; s.processed=d->processed; s.lastMs=d->lastMs; std::lock_guard l(d->m); s.pending=int(d->q.size()+d->r.size())+d->inflight; return s; }
}
