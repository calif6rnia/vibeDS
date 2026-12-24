// Fuller trees made from the game's own trunk picture and foliage colours.
#include "Pack.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <random>
namespace duo {
namespace {
struct V{float x,y,z;}; V operator+(V a,V b){return{a.x+b.x,a.y+b.y,a.z+b.z};} V operator-(V a,V b){return{a.x-b.x,a.y-b.y,a.z-b.z};} V operator*(V a,float s){return{a.x*s,a.y*s,a.z*s};}
float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;} V cross(V a,V b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};} V norm(V a){float l=std::sqrt(dot(a,a));return l>1e-9f?a*(1/l):V{0,1,0};}
void put(ReplacementMesh& m,V p,V n,float u,float v,float s=1){ MeshVertex q{{p.x,p.y,p.z},{n.x,n.y,n.z},{u,v},{s,s,s,1}}; m.vertices.push_back(q); }
struct Ramp{ float lo[3],mid[3],hi[3]; float weight; };
std::vector<Ramp> ramps(const nitro::Texture& t,bool snow,Ramp* snowRamp)
{
    struct C{float r,g,b,l,h,s;}; std::vector<C> c; for(uint32_t v:t.rgba) if(v>>24){ C q{float(v&255),float(v>>8&255),float(v>>16&255),0,0,0}; float mx=std::max({q.r,q.g,q.b}),mn=std::min({q.r,q.g,q.b}); q.l=.3f*q.r+.59f*q.g+.11f*q.b; q.s=mx>0?(mx-mn)/mx:0; float d=mx-mn+1e-3f; q.h=mx==q.r?std::fmod((q.g-q.b)/d+6,6.f):mx==q.g?(q.b-q.r)/d+2:(q.r-q.g)/d+4; c.push_back(q); }
    auto make=[](std::vector<C>& k,float w){ std::sort(k.begin(),k.end(),[](auto&a,auto&b){return a.l<b.l;}); Ramp r; auto at=[&](float f,float* o){ size_t i0=(size_t)(f*(k.size()-1)); size_t a=i0>k.size()/12?i0-k.size()/12:0,b=std::min(k.size(),i0+k.size()/12+1); float s[3]={0,0,0}; for(size_t i=a;i<b;i++){s[0]+=k[i].r;s[1]+=k[i].g;s[2]+=k[i].b;} for(int j=0;j<3;j++)o[j]=s[j]/(b-a); }; at(.14f,r.lo);at(.55f,r.mid);at(.93f,r.hi); r.weight=w; return r; };
    std::vector<Ramp> out; if(c.empty()) return out; const size_t all=c.size();
    if(snow){ std::vector<C> w,o; for(auto&q:c) (q.l>165&&q.s<.32f?w:o).push_back(q); if(snowRamp&&!w.empty()) *snowRamp=make(w,1); if(o.size()>20) c=o; }
    // three hue groups by quantiles of the sorted hue: follows the leaves of this very palette
    std::vector<C> usable; for(auto&q:c) if(q.l>18) usable.push_back(q); if(usable.size()<20) usable=c; float base=0; { float sx=0,sy=0; for(auto&q:usable){sx+=std::cos(q.h*1.0472f)*q.s;sy+=std::sin(q.h*1.0472f)*q.s;} base=std::atan2(sy,sx)/1.0472f; }
    for(auto&q:usable){ q.h=std::fmod(q.h-base+9,6.f)-3; } std::sort(usable.begin(),usable.end(),[](auto&a,auto&b){return a.h<b.h;});
    for(int i=0;i<3;i++){ size_t a=usable.size()*i/3,b=usable.size()*(i+1)/3; std::vector<C> k(usable.begin()+a,usable.begin()+b); if(k.size()>4) out.push_back(make(k,float(k.size())/all)); }
    return out;
}
constexpr int LW=96, LH=128; constexpr float kSoft=7; // texels of the alpha ramp at an outline
float dither(int x,int y,int k){ float f=std::sin(x*12.9898f+y*78.233f+k*37.719f)*43758.5453f; return f-std::floor(f); } // 0..1 before cutting to whole steps
// One painted leaf per ramp (four tonal bands and a mid rib, like the original pixel leaves)
TexPtr leafSheet(const std::vector<Ramp>& rs,const std::string& name,bool needle)
{
    auto t=std::make_shared<CapTexture>(); const int n=std::max<int>(1,(int)rs.size()); t->w=LW*4; t->h=LH; t->rgba.assign((size_t)t->w*t->h,0); t->hasAlpha=t->translucent=true; t->tag=name;
    for(int i=0;i<4;i++){ const Ramp& r=rs[i%n]; const float gain=i==3?1.08f:1.f; for(int y=0;y<LH;y++)for(int x=0;x<LW;x++){
        float v=(y+.5f)/LH,u=(x+.5f)/LW*2-1; // v=0 tip .. 1 base
        float hw=needle? .92f*std::pow(std::sin(3.1416f*std::pow(std::clamp(v,0.f,1.f),1.25f)),.95f)*(.84f+.16f*std::fabs(std::sin(v*20))) : .95f*std::pow(std::sin(3.1416f*std::pow(std::clamp(v,.001f,.999f),1.05f)),.82f);
        float e=(hw-std::fabs(u))*LW/2; float a=std::clamp(e/kSoft+.5f,0.f,1.f); // a wide ramp: the scene shader cuts it at one half, one screen pixel wide
        // side facing the light is brighter; darker towards the base, banded like the artwork
        float tone=needle?.98f-.80f*v+(u<0?.20f:-.16f)-.28f*std::fabs(u)*(u>0?1:.3f):1.f-.92f*v+(u<0?.06f:-.08f)-.10f*u*u; tone=std::clamp(tone,0.f,1.f);
        if(std::fabs(u)<.045f&&v<.9f) tone=std::max(0.f,tone-.16f); uint32_t c=(uint32_t)(a*255+.5f)<<24; for(int k=0;k<3;k++){ float z=tone<.5f?r.lo[k]+(r.mid[k]-r.lo[k])*tone*2:r.mid[k]+(r.hi[k]-r.mid[k])*(tone*2-1); c|=(uint32_t)std::clamp(z*gain+dither(x,y,k),0.f,255.f)<<(8*k); }
        t->rgba[(size_t)y*t->w+i*LW+x]=c; } }
    // bleed colour into transparent texels
    for(int pass=0;pass<4;pass++){ auto s=t->rgba; for(int y=1;y<t->h-1;y++)for(int x=1;x<t->w-1;x++) if(!(s[(size_t)y*t->w+x]>>24)&&!(s[(size_t)y*t->w+x])){ for(int d:{-1,1,-t->w,t->w}){ uint32_t c=s[(size_t)y*t->w+x+d]; if(c&0xffffff){t->rgba[(size_t)y*t->w+x]=c&0xffffff;break;} } } }
    t->hash=texHash(t->w,t->h,t->rgba.data()); return t;
}
// Leaf: folded and curved blade, 3 rows. dir = where the tip points, up = blade normal
void leaf(ReplacementMesh& m,V p,V dir,V up,float len,float wid,int variant,float shade,const V* crown=nullptr)
{
    dir=norm(dir); V side=norm(cross(dir,up)); up=norm(cross(side,dir)); const uint32_t b=(uint32_t)m.vertices.size(); const float u0=variant/4.f;
    const float ts[4]={0,.34f,.7f,1};
    for(int i=0;i<4;i++){ float t=ts[i]; V c=p+dir*(len*t)+up*(len*(.22f*t-.42f*t*t)); V n=norm(up+dir*(.84f*t-.22f)); for(int s=-1;s<=1;s++){ V q=c+side*(wid*.5f*s)+up*(s?-wid*(crown?.10f:.16f):0); V nn=crown?norm(*crown*3.f+n+side*(.3f*s)):norm(n+side*(.55f*s)); put(m,q,nn,u0+(.5f+.5f*s)/4.f*.98f+.0025f,1-t,shade*(.86f+.16f*t)); } }
    for(uint32_t i=0;i<3;i++)for(uint32_t s=0;s<2;s++){ uint32_t a=b+i*3+s; for(uint32_t k:{a,a+1,a+4,a,a+4,a+3}) m.indices.push_back(k); }
}
// Inflated solid from the trunk picture; the picture is projected on both sides.
void trunkSolid(ReplacementMesh& m,const nitro::Texture& t,float cx,float y0,float w,float h,float depth,float flare=0)
{
    const int G=32; const int gw=G,gh=G; std::vector<float> d((size_t)(gw+1)*(gh+1),0); auto a=[&](float x,float y){ int X=std::clamp(int(x*t.w),0,t.w-1),Y=std::clamp(int(y*t.h),0,t.h-1); return t.rgba[Y*t.w+X]>>24?1.f:0.f; };
    // distance to the silhouette, brute force on texels
    std::vector<std::pair<int,int>> edge; for(int y=-1;y<=t.h;y++)for(int x=-1;x<=t.w;x++){ bool in=x>=0&&y>=0&&x<t.w&&y<t.h&&t.rgba[y*t.w+x]>>24; if(!in) edge.push_back({x,y}); }
    for(int j=0;j<=gh;j++)for(int i=0;i<=gw;i++){ float x=i/float(gw)*t.w-.5f,y=j/float(gh)*t.h-.5f,b=1e9f; for(auto&e:edge){ float q=(e.first-x)*(e.first-x)+(e.second-y)*(e.second-y); if(q<b)b=q; } d[j*(gw+1)+i]=std::max(0.f,(std::sqrt(b)-.75f)/t.w); }
    float R=0; for(float v:d)R=std::max(R,v); if(R<=0) return; const uint32_t base=(uint32_t)m.vertices.size(); auto D=[&](int i,int j){return d[std::clamp(j,0,gh)*(gw+1)+std::clamp(i,0,gw)];};
    // bottom of the trunk is cut open by the ground: keep roots spread in depth as well
    auto ss=[](float x){ x=std::clamp(x,0.f,1.f); return x*x*(3-2*x); }; auto Z=[&](int i,int j){ float q=D(i,j); float r=std::min(1.f,q/R); return std::sqrt(r*(2-r))*std::sqrt(std::max(q,0.f)*R)*w*depth; };
    for(int s=1;s>=-1;s-=2) for(int j=0;j<=gh;j++)for(int i=0;i<=gw;i++){ float u=i/float(gw),v=j/float(gh),z=Z(i,j); float dx=(Z(i+1,j)-Z(i-1,j))*gw/(2*w),dy=(Z(i,j-1)-Z(i,j+1))*gh/(2*h); V n=norm({-dx,-dy,1.f}); if(v>.76f){ const float k=std::min(1.f,(v-.76f)/.12f); n=norm({n.x*(1-.45f*k),n.y+(std::max(n.y,0.f)-n.y)*k,n.z+.6f*k}); } /* the arch between the roots gets no bright rim */ const float du=u-.5f,ad=std::fabs(du),out=flare*w*(ss((ad-.24f)/.20f)*ss((v-.62f)/.18f)+.55f*ss(ad/.22f)*ss((v-.82f)/.16f)); /* the roots run out long and pointed */ put(m,{cx+du*w+(du<0?-out:out),y0+(1-v)*h,z*s},{n.x,n.y,n.z*s},u,v,1.18f+.22f*std::min(1.f,D(i,j)/R*2));
        if(flare>0&&v>.15f){ const float e=std::max(0.f,1-D(i,j)/.030f); float* k=m.vertices.back().dusk; k[0]=1+.25f*e; k[1]=1+1.8f*e; k[2]=1+1.7f*e; } /* night: a thin light edge */ }
    for(int s=0;s<2;s++)for(int j=0;j<gh;j++)for(int i=0;i<gw;i++){ uint32_t o=base+s*(gw+1)*(gh+1); bool any=D(i,j)>0||D(i+1,j)>0||D(i,j+1)>0||D(i+1,j+1)>0; if(!any) continue; uint32_t p=o+j*(gw+1)+i,q=p+1,r=p+gw+1,z=r+1; if(s) for(uint32_t k:{p,z,r,p,q,z}) m.indices.push_back(k); else for(uint32_t k:{p,r,z,p,z,q}) m.indices.push_back(k); }
}
void sphere(ReplacementMesh& m,V c,float r,float squash,float u,float v,int A=10,int B=7){ uint32_t b=(uint32_t)m.vertices.size(); for(int j=0;j<=B;j++)for(int i=0;i<=A;i++){ float th=3.1416f*j/B,ph=6.2832f*i/A; V n{std::sin(th)*std::cos(ph),std::cos(th),std::sin(th)*std::sin(ph)}; put(m,{c.x+n.x*r,c.y+n.y*r*squash,c.z+n.z*r},n,u,v,.80f+.2f*std::max(0.f,n.y*.5f+.5f)); } for(int j=0;j<B;j++)for(int i=0;i<A;i++){ uint32_t p=b+j*(A+1)+i; for(uint32_t k:{p,p+1,p+A+2,p,p+A+2,p+A+1}) m.indices.push_back(k); } }
TexPtr upscaled(const nitro::Texture& t,int s,const char* tag){ auto c=std::make_shared<CapTexture>(); c->w=t.w*s;c->h=t.h*s; std::vector<uint32_t> src=t.rgba; c->rgba=smoothUpscale(src.data(),t.w,t.h,s);
    for(int pass=0;pass<s*3;pass++){ auto q=c->rgba; bool ch=false; for(int y=1;y<c->h-1;y++)for(int x=1;x<c->w-1;x++){ size_t i=(size_t)y*c->w+x; if(q[i]>>24||q[i]) continue; for(int d:{-1,1,-c->w,c->w}) if(q[i+d]&0xffffff){c->rgba[i]=q[i+d]&0xffffff;ch=true;break;} } if(!ch)break; }
    c->hasAlpha=c->translucent=true;c->tag=tag;c->hash=texHash(c->w,c->h,c->rgba.data());return c; }
// The trunk picture traced to smooth outlines and drawn 8 times larger. The bark tones run into each other, and alpha is a wide ramp that crosses one half on the
// outline: the scene shader cuts it there, one screen pixel wide, at any size. One picture for all trees that share the trunk.
TexPtr trunkSheet(const nitro::Texture& t)
{
    static std::mutex mx; static std::map<uint64_t,std::weak_ptr<const CapTexture>> made; const uint64_t key=texHash(t.w,t.h,t.rgba.data()); { std::lock_guard l(mx); auto i=made.find(key); if(i!=made.end()) if(auto p=i->second.lock()) return p; }
    const int S=8,W=t.w*S,H=t.h*S; auto c=std::make_shared<CapTexture>(); c->w=W;c->h=H; auto v=vectorUpscale(t.rgba.data(),t.w,t.h,S); std::vector<float> A((size_t)W*H),C((size_t)W*H*3); for(size_t i=0;i<v.size();i++){ A[i]=(v[i]>>24)/255.f; for(int k=0;k<3;k++) C[i*3+k]=float(v[i]>>(8*k)&255)*A[i]; }
    // mean over a square, twice: a soft bell. Outside of the picture alpha goes on (the trunk ends at the upper border), colour is weighted with alpha.
    auto blur=[&](std::vector<float>& a,int n,int R){ std::vector<float> b(a.size()); for(int pass=0;pass<2;pass++) for(int dir=0;dir<2;dir++){ const int L=dir?H:W,M=dir?W:H; for(int m=0;m<M;m++) for(int k=0;k<n;k++){ auto at=[&](int q)->size_t{ q=std::clamp(q,0,L-1); return (dir?(size_t)q*W+m:(size_t)m*W+q)*n+k; }; float s=0; for(int q=-R;q<=R;q++) s+=a[at(q)]; for(int q=0;q<L;q++){ b[at(q)]=s/(2*R+1); s+=a[at(q+R+1)]-a[at(q-R)]; } } a.swap(b); } };
    std::vector<float> a2=A; blur(C,3,3); blur(a2,1,3); std::vector<float> a3=A; blur(a3,1,4); c->rgba.resize(v.size());
    for(size_t i=0;i<v.size();i++){ const float a=std::clamp((a3[i]-.44f)*1.1f+.5f,0.f,1.f); uint32_t o=(uint32_t)(a*255+.5f)<<24; if(a2[i]>.002f) for(int k=0;k<3;k++) o|=(uint32_t)std::clamp(C[i*3+k]/a2[i]+dither(int(i%W),int(i/W),k),1.f,255.f)<<(8*k); c->rgba[i]=o; }
    for(int pass=0;pass<S;pass++){ auto q=c->rgba; for(int y=1;y<H-1;y++)for(int x=1;x<W-1;x++){ const size_t i=(size_t)y*W+x; if(q[i]&0xffffff) continue; for(int d:{-1,1,-W,W}) if(q[i+d]&0xffffff){ c->rgba[i]|=q[i+d]&0xffffff; break; } } }
    c->hasAlpha=c->translucent=true; c->tag="finished"; /* TexturePipeline draws it as it is */ c->hash=texHash(W,H,c->rgba.data()); std::lock_guard l(mx); made[key]=c; return c;
}
// ---- crowns laid out like the painted ones: every painted leaf of a foliage card becomes one cupped leaf at the same place ----
struct Card{ V p[4]; V at(float u,float v)const{ return (p[0]*(1-u)+p[1]*u)*(1-v)+(p[2]*(1-u)+p[3]*u)*v; } }; // corners uv 00 10 01 11
std::vector<Card> leafCards(const nitro::Model* mdl,const float* lb)
{
    std::vector<Card> r; if(mdl) for(auto&p:mdl->parts) if(p.texture.find("trunk")==std::string::npos) for(size_t i=0;i+6<=p.v.size();i+=6){ Card c; int got=0; for(size_t k=i;k<i+6;k++){ auto&v=p.v[k]; int j=(v.uv[0]>.5f)+2*(v.uv[1]>.5f); c.p[j]={v.pos[0],v.pos[1],v.pos[2]}; got|=1<<j; } if(got==15) r.push_back(c); }
    if(r.empty()){ const float x0=lb[0],x1=lb[3],y0=lb[1],y1=lb[4],m=(x0+x1)/2,q=(x1-x0)/4,h=(y1-y0)*.62f; auto quad=[&](float a,float b,float y){ r.push_back({{{a,y+h,-.8f},{b,y+h,-.8f},{a,y,.1f},{b,y,.1f}}}); }; quad(m-.2f*q,x1,y0);quad(x0,m+.2f*q,y0);quad(m-q,m+q,y1-h); }
    return r;
}
struct Spot{ float tx,ty,bx,by,w; int top; }; // tip, base, width in 1/64 of the card; top = lies above the outer ring
const Spot kLeaves[]={{24.5f,1,28.5f,15,8.5f,0},{49,4.5f,41,16,8.5f,0},{3.5f,17.5f,13,25,8.5f,0},{2.5f,41.5f,13.5f,39.5f,8,0},{9.5f,56.5f,14.5f,46,8,0},{19.5f,60.5f,26.5f,51,8.5f,0},{45.5f,59.5f,38,51,8.5f,0},{61.5f,41,50,38,8,0},
    {15.5f,5,22.5f,18,10,0},{36.5f,4,35.5f,17,10,0},{55.5f,12.5f,47,22.5f,9,0},{2.5f,30.5f,16,31,9.5f,0},{14.5f,53,24,44,9.5f,0},{33,61.5f,33.5f,50,9.5f,0},{54.5f,51.5f,45.5f,42,9,0},{61.5f,33.5f,49,34,9,0},
    {26.8f,13,29.5f,25.5f,9.5f,1},{11.5f,14,21,24.5f,10.5f,1},{17,29.5f,29,29,9,1},{12.5f,41.5f,24.5f,37,9.5f,1},{28.5f,47,31,35,9.5f,1},{48,39,37.5f,32.5f,9.5f,1},{44.5f,53,36,43,10.5f,1},{45,17.5f,36,27.5f,10,1},{56.5f,28.5f,44,29.5f,9.5f,1}};
const Spot kPetals[]={{26,1.5f,28,15,10.5f,0},{49,5,42.5f,15,10,0},{3.5f,19,12.5f,22.5f,10,0},{3.5f,42,14,39.5f,9.5f,0},{9.5f,53.5f,15.5f,46,9.5f,0},{21,60,27,51,10.5f,0},{43,60,39,51.5f,9,0},{61,42.5f,51,38.5f,9,0},
    {14.5f,5.5f,22.5f,16.5f,12,0},{38,3.5f,35.5f,17.5f,11.5f,0},{55.5f,13.5f,46.5f,21.5f,11,0},{2.5f,30.5f,15,31,10.5f,0},{16.5f,53.5f,24,44.5f,10.5f,0},{33,61.5f,33.5f,50.5f,11.5f,0},{52.5f,51.5f,46,43,10.5f,0},{61,34,50,34.5f,10.5f,0},
    {27.5f,13,28.5f,26.5f,10.5f,1},{11.5f,16,21,24,12.5f,1},{17,30,29.5f,29.5f,10.5f,1},{13.5f,41,24.5f,38,11,1},{28,45.5f,31,34,10,1},{46.5f,38.5f,37,31.5f,10.5f,1},{41.5f,53.5f,37,42,10.5f,1},{43.5f,18.5f,36.5f,27,10.5f,1},{56.5f,29,44,30,10.5f,1}};
const Spot kSnowLeaves[]={{25,1,28,13,6,0},{49,3,43,15,6,0},{2,18,11,24,7,0},{1.5f,43,13,38,8.5f,0},{9.5f,56.5f,16,44,8.5f,0},{20,61.5f,27,48,9,0},{33,62.8f,33.5f,51,8,0},{45,60.5f,38,49,9,0},{54,51.5f,50,41,8,0},{61.5f,42.5f,51,37,8,0},{61,17,52,24,7,0},{15.5f,53.5f,22,43,9,1},{43.5f,53.5f,38,43,8.5f,1},{26,49,30,40,8,1},{49,49,45,39,8,1}};
struct SnowBall{ float x,y,r; }; const SnowBall kBalls[]={{36,13.3f,12.7f},{16,12.5f,8.7f},{54,14.5f,5.8f},{10,29,9},{23,33.5f,10.3f},{39.5f,34,7.8f},{55,30,8.6f},{34,50,6.8f},{53,44,4.4f}};
float leafHalf(float v,bool petal){ v=std::clamp(v,.001f,.999f); // half width at v (0 tip .. 1 base)
    return petal?std::min(1.f,.50f+1.9f*v)*std::pow(std::max(0.f,1-std::pow(v,3.2f)),.55f):v<.56f?std::pow(std::sin(1.5708f*v/.56f),1.12f):std::pow(std::cos(1.5708f*(v-.56f)/.44f),.55f); }
constexpr float kFill=.84f; /* share of the cell a leaf fills in width: its outline never reaches the border of the mesh */ constexpr int CW=64,CH=96,CN=8; // one cell per painted leaf
TexPtr crownSheet(const nitro::Texture& t,const Spot* S,int n,bool petal,bool snow,float* dark)
{
    auto o=std::make_shared<CapTexture>(); const int rows=(n+CN-1)/CN; o->w=CW*CN;o->h=CH*rows;o->rgba.assign((size_t)o->w*o->h,0);o->hasAlpha=o->translucent=true;o->tag=petal?"petals":"leaves";
    auto px=[&](float x,float y)->uint32_t{ int X=int(x/64*t.w),Y=int(y/64*t.h); return X<0||Y<0||X>=t.w||Y>=t.h?0:t.rgba[(size_t)Y*t.w+X]; };
    auto local=[&](const Spot&s,float x,float y,float&v,float&u){ float dx=s.bx-s.tx,dy=s.by-s.ty,L=std::sqrt(dx*dx+dy*dy); dx/=L;dy/=L; v=((x-s.tx)*dx+(y-s.ty)*dy)/L; u=(-(x-s.tx)*dy+(y-s.ty)*dx)/(s.w*.5f); };
    auto lum=[](const float*c){return .3f*c[0]+.59f*c[1]+.11f*c[2];}; { std::vector<std::pair<float,uint32_t>> all; for(uint32_t c:t.rgba) if(c>>24){ float q[3]={float(c&255),float(c>>8&255),float(c>>16&255)}; all.push_back({lum(q),c}); } std::sort(all.begin(),all.end()); for(int k=0;k<3;k++){ float a=0;size_t m=std::max<size_t>(1,all.size()/12); for(size_t i=0;i<m&&i<all.size();i++)a+=all[i].second>>(8*k)&255; dark[k]=a/m; } }
    for(int i=0;i<n;i++){ constexpr int B=7; float c[B][3]={},w[B]={}; for(float y=.5f;y<64;y++)for(float x=.5f;x<64;x++){ float v,u; local(S[i],x,y,v,u); if(v<0||v>=1||std::fabs(u)>.72f*leafHalf(v,petal)) continue; bool hid=false; for(int j=i+1;j<n&&!hid;j++) if(S[j].top>S[i].top){ float v2,u2; local(S[j],x,y,v2,u2); hid=v2>0&&v2<1&&std::fabs(u2)<leafHalf(v2,petal)*1.1f; } if(snow) for(auto&b:kBalls) hid|=(x-b.x)*(x-b.x)+(y-b.y)*(y-b.y)<(b.r+1.5f)*(b.r+1.5f); if(hid) continue; uint32_t q=px(x,y); if(!(q>>24)) continue; int b=std::min(B-1,int(v*B)); for(int k=0;k<3;k++)c[b][k]+=q>>(8*k)&255; w[b]++; }
        int first=-1,last=-1; for(int b=0;b<B;b++) if(w[b]>0){ for(float&k:c[b])k/=w[b]; if(first<0)first=b; last=b; } if(first<0){ for(int b=0;b<B;b++){ for(int k=0;k<3;k++)c[b][k]=std::min(255.f,dark[k]*(3.2f-2.2f*b/B)); w[b]=1; } first=0;last=B-1; }
        for(int b=0;b<first;b++) for(int k=0;k<3;k++) c[b][k]=c[first][k]; for(int b=last+1;b<B;b++) for(int k=0;k<3;k++) c[b][k]=c[b-1][k]*.72f+dark[k]*.18f; for(int b=first+1;b<last;b++) if(!w[b]) for(int k=0;k<3;k++) c[b][k]=c[b-1][k];
        { float s[B][3]; memcpy(s,c,sizeof c); for(int b=0;b<B;b++)for(int k=0;k<3;k++) c[b][k]=(s[std::max(0,b-1)][k]+2*s[b][k]+s[std::min(B-1,b+1)][k])/4; }
        const int X0=i%CN*CW,Y0=i/CN*CH; for(int y=0;y<CH;y++)for(int x=0;x<CW;x++){ float v=(y+.5f)/CH,u=((x+.5f)/CW*2-1)/kFill; float hw=leafHalf(v,petal),top=0; if(petal){ top=.045f+.21f*std::exp(-u*u*30)+.10f*u*u+.028f*std::fabs(std::sin(u*9.5f)); }
            float e=(hw-std::fabs(u))*CW/2*kFill; if(petal) e=std::min(e,(v-top)*CH*.7f); float a=std::clamp(e/kSoft+.5f,0.f,1.f);
            // the painted tones bend around the tip, as one smooth gradient
            float q=std::clamp(v+.10f*(u*u-.35f)+(petal?-.02f:.03f)*(u>0?1:-1),0.f,.999f)*B-.5f; float f=std::floor(q),r=q-f; r=r*.5f+r*r*(3-2*r)*.5f; int b0=std::clamp((int)f,0,B-1),b1=std::clamp((int)f+1,0,B-1);
            float g=1.f-.10f*std::max(0.f,1-e/7.f); g*=petal?1.f-.07f*std::exp(-u*u*260)*(v>.25f):1.f-.15f*std::exp(-u*u*900)*(v>.10f); g*=u<0?1.03f:.96f;
            uint32_t p=(uint32_t)(a*255+.5f)<<24; for(int k=0;k<3;k++) p|=(uint32_t)std::clamp((c[b0][k]+(c[b1][k]-c[b0][k])*r)*g+dither(x,y,k),1.f,255.f)<<(8*k); o->rgba[(size_t)(Y0+y)*o->w+X0+x]=p; } }
    o->hash=texHash(o->w,o->h,o->rgba.data()); return o;
}
// Colour factor of one leaf in a dark scene: a few leaves stay bright, the others are dimmer and lean to brown, orange or olive (green trees: to olive, deep green or blue-green).
struct Dusk{ float c[3]={1,1,1}; }; float frac(float x){ return x-std::floor(x); }
Dusk duskOf(int id,bool warm,float gain=1){
    const float a=frac(id*.61803f+.21f),b=frac(id*.38197f*1.7f+.47f),h=frac(id*.7548777f+.13f); const bool bright=a<.22f; float v=(bright?1.08f:.83f+.27f*b*b)*gain;
    static const float W[5][3]={{1.10f,.72f,.80f},{1.02f,.84f,.85f},{.86f,.94f,.80f},{1.12f,.66f,.74f},{.98f,.90f,.9f}},G[5][3]={{1.16f,.92f,.75f},{.90f,.98f,1.f},{.80f,.96f,1.15f},{1.05f,.95f,.85f},{.92f,.92f,.8f}};
    Dusk d; const float* t=(warm?W:G)[int(h*4.999f)]; v/=warm?.39f*t[0]+.58f*t[1]+.03f*t[2]:.21f*t[0]+.75f*t[1]+.04f*t[2]; /* the tint moves the hue, v alone the brightness */ for(int k=0;k<3;k++) d.c[k]=v*t[k]; return d; }
// Night: the bright leaves of the artwork roll off softly and pale ones lean to red-brown, so a crown does not outshine the characters. tone = mean colour of the outer half of the painted leaf.
void calm(Dusk& d,const V& tone,bool warm,int id,float mid){ float q[3]={tone.x*d.c[0],tone.y*d.c[1],tone.z*d.c[2]}; const float mx=std::max({q[0],q[1],q[2],1.f}),pale=std::clamp((std::min({q[0],q[1],q[2]})/mx-.10f)/.25f,0.f,1.f); if(warm){ const float g=1.f-.11f*pale,b=1.f-.25f*pale; d.c[1]*=g;d.c[2]*=b; q[1]*=g;q[2]*=b; } const float l=.2126f*q[0]+.7152f*q[1]+.0722f*q[2],K=warm?98:112,M=warm?146:165; if(l>K){ const float s=(K+(M-K)*(1-std::exp(-(l-K)/(M-K))))/l; for(float&k:d.c) k*=s; }
    // moonlight takes colour and the middle tones away: less saturated, the middle darker (mid), the few brightest leaves stay; about a third of the orange leaves turn red-brown
    const float t[3]={std::max(tone.x,6.f),std::max(tone.y,6.f),std::max(tone.z,6.f)}; for(int k=0;k<3;k++) q[k]=t[k]*d.c[k]; float L=std::max(1.f,.2126f*q[0]+.7152f*q[1]+.0722f*q[2]); float s=std::clamp((L-108)/32,0.f,1.f); s=mid+(1-mid)*s*s*(3-2*s);
    for(float&k:q) k=std::max(L+(k-L)*.87f,L*.48f); if(warm){ q[0]*=1.06f; q[1]*=.94f; q[2]*=1.08f; } /* the whole crown leans a little to red-brown, like the trailer's mean of 92,51,23 */ if(warm&&q[1]>q[0]*.355f&&q[1]<q[0]*.674f&&frac(id*.41421f+.07f)<.42f){ const float R[3]={1.68f,.85f,.50f}; for(int k=0;k<3;k++) q[k]=q[k]*.2f+R[k]*L*.8f; s*=std::min(.93f,.93f-.20f*std::clamp((L-80)/50,0.f,1.f)); }
    const float n=L*s/std::max(1.f,.2126f*q[0]+.7152f*q[1]+.0722f*q[2]); for(int k=0;k<3;k++) d.c[k]=q[k]*n/t[k]; }
V cellTone(const CapTexture& t,const float* cell){ float s[3]={0,0,0},n=0; for(int j=1;j<=6;j++)for(int i=-2;i<=2;i++){ const int x=std::clamp(int((cell[0]+cell[2]*(.5f+i*.07f))*t.w),0,t.w-1),y=std::clamp(int((cell[1]+cell[3]*(j*.09f))*t.h),0,t.h-1); const uint32_t c=t.rgba[(size_t)y*t.w+x]; if((c>>24)<128) continue; for(int k=0;k<3;k++) s[k]+=c>>(8*k)&255; n++; } n=std::max(n,1.f); return{s[0]/n,s[1]/n,s[2]/n}; }
bool warmPicture(const nitro::Texture& t){ double r=0,g=0; for(uint32_t c:t.rgba) if(c>>24){ r+=c&255; g+=c>>8&255; } return r>g*.98; }
// stem .. tip factor for the vertices added since `from`; uv v runs from tip to stem inside the cell
void setDusk(ReplacementMesh& m,size_t from,const Dusk& d,float v0,float vh,float stem=.82f,float tip=1.12f){ for(size_t i=from;i<m.vertices.size();i++){ auto&q=m.vertices[i]; const float t=std::clamp(1-(q.uv[1]-v0)/vh,0.f,1.f),s=stem+(tip-stem)*t; for(int k=0;k<3;k++) q.dusk[k]=d.c[k]*s; } }
// 3 x 5 vertices: a cup that opens to the inside of the crown. b base, t tip, up outward, sag = how far the tip bends back
void cupLeaf(ReplacementMesh& m,V b,V t,V up,float wid,const float* cell,V crown,float s0,float s1,float cup=.30f,float arch=.17f)
{
    V d=t-b; const float L=std::sqrt(dot(d,d)); d=norm(d); V sd=norm(cross(d,up)); up=norm(cross(sd,d)); const uint32_t o=(uint32_t)m.vertices.size(); const float ts[5]={0,.24f,.5f,.76f,1};
    for(int i=0;i<5;i++){ const float q=ts[i],lift=L*arch*4*q*(1-q),slope=arch*4*(1-2*q); for(int s=-1;s<=1;s++){ V p=b+d*(L*q)+up*(lift-(s?wid*.5f*cup:0))+sd*(wid*.5f*s); V n=norm(norm(up-d*slope+sd*(s*cup*1.9f))*1.15f+crown*.75f); put(m,p,n,cell[0]+(s+1)*.5f*cell[2],cell[1]+(1-q)*cell[3],s0+(s1-s0)*std::min(1.f,q*1.5f)); } }
    for(uint32_t i=0;i<4;i++)for(uint32_t s=0;s<2;s++){ uint32_t a=o+i*3+s; for(uint32_t k:{a,a+1,a+4,a,a+4,a+3}) m.indices.push_back(k); }
}
TexPtr plain(const float* c,const char* tag){ auto t=std::make_shared<CapTexture>(); t->w=t->h=8; t->rgba.assign(64,0xFF000000u|(uint32_t)std::clamp(c[0],0.f,255.f)|(uint32_t)std::clamp(c[1],0.f,255.f)<<8|(uint32_t)std::clamp(c[2],0.f,255.f)<<16); t->tag=tag; t->hash=texHash(8,8,t->rgba.data()); return t; }
// Ellipsoid with half axes a, b, c. shade: colour towards the lower side of the card (b axis)
void blob(ReplacementMesh& m,V o,V a,V b,V c,V mix,float k,const float* hi,const float* lo,int A=12,int B=8)
{
    const uint32_t f=(uint32_t)m.vertices.size(); V x=norm(a),y=norm(b),z=norm(c); for(int j=0;j<=B;j++)for(int i=0;i<=A;i++){ const float th=3.1416f*j/B,ph=6.2832f*i/A,p=std::sin(th)*std::cos(ph),q=std::cos(th),r=std::sin(th)*std::sin(ph); V n=norm(x*p+y*q+z*r); put(m,o+a*p+b*q+c*r,norm(n+mix*k),.5f,.5f); auto&v=m.vertices.back(); float s=std::clamp((-q*.80f-r*.25f-.30f)*2.1f,0.f,1.f); s=s*s*(3-2*s); for(int e=0;e<3;e++) v.color[e]=(hi[e]+(lo[e]-hi[e])*s); }
    const bool flip=dot(cross(x,y),z)<0; for(int j=0;j<B;j++)for(int i=0;i<A;i++){ uint32_t p=f+j*(A+1)+i; if(flip) for(uint32_t q:{p,p+A+2,p+1,p,p+A+1,p+A+2}) m.indices.push_back(q); else for(uint32_t q:{p,p+1,p+A+2,p,p+A+2,p+A+1}) m.indices.push_back(q); }
}
}
MeshPtr makeTree(const nitro::Model* mdl,const nitro::Texture& lt,const nitro::Texture& tt,const std::string& style,const QJsonObject& P)
{
    auto m=std::make_shared<ReplacementMesh>(); m->id=style;
    // real proportions come from the original model: canopy box and trunk box
    float lb[6]={-1,1.2f,-.5f,1,4,.5f},tb[6]={-.8f,0,-.3f,.8f,2,.3f}; bool haveL=false,haveT=false;
    if(mdl) for(auto&p:mdl->parts){ bool isT=p.texture.find("trunk")!=std::string::npos; float* b=isT?tb:lb; bool& f=isT?haveT:haveL; for(auto&v:p.v){ if(!f){for(int j=0;j<3;j++)b[j]=b[j+3]=v.pos[j];f=true;} for(int j=0;j<3;j++){b[j]=std::min(b[j],v.pos[j]);b[j+3]=std::max(b[j+3],v.pos[j]);} } }
    const float cw=lb[3]-lb[0],cx=(lb[0]+lb[3])/2,tcx=(tb[0]+tb[3])/2; float tw=tb[3]-tb[0],th=tb[4]-tb[1];
    std::mt19937 rng(7+(unsigned)(lt.rgba.size())); auto rnd=[&](float a,float b){return a+(b-a)*(rng()%10000)/10000.f;};
    const bool snow=P["snow"].toBool(); Ramp sr{{190,205,230},{225,235,250},{255,255,255},1}; auto rs=ramps(lt,snow,&sr);
    uint32_t start=0; auto part=[&](TexPtr t,bool dbl){ ReplacementMesh::Part p; p.firstIndex=start;p.indexCount=(uint32_t)m->indices.size()-start;p.texture=t;p.doubleSided=dbl; if(p.indexCount) m->parts.push_back(p); start=(uint32_t)m->indices.size(); };
    const bool palm=style=="palm"; nitro::Texture cut=tt; if(palm){ // the picture holds two trunks side by side: keep the one this model shows
        float um=0; if(mdl) for(auto&p:mdl->parts) if(p.texture.find("trunk")!=std::string::npos) for(auto&v:p.v) um=std::max(um,v.uv[0]); if(um<.2f||um>1) um=.6f; int k=std::clamp(int(tt.w*um+.5f),1,tt.w); if(um<.99f){ cut.w=k; cut.rgba.resize((size_t)k*tt.h); for(int y=0;y<tt.h;y++)for(int x=0;x<k;x++) cut.rgba[(size_t)y*k+x]=tt.rgba[(size_t)y*tt.w+x]; } }
    trunkSolid(*m,palm?cut:tt,tcx,tb[1]-(palm?0:th*.10f),tw*(palm?.88f:1.f),th*(palm?1.f:1.10f),palm?.8f:.8f,palm?0.f:.13f); part(palm?upscaled(cut,4,"trunk"):trunkSheet(tt),false);
    float bz=0,tz=0; if(mdl) for(auto&p:mdl->parts) if(p.texture.find("trunk")!=std::string::npos) for(auto&v:p.v) if(v.pos[0]>tb[3]-.12f*tw){ if(v.pos[1]<tb[1]+.05f*th) bz=v.pos[2]; if(v.pos[1]>tb[4]-.05f*th) tz=v.pos[2]; }
    const float lean=(tz-bz)/std::max(th,.01f), boxz=(lb[2]+lb[5])/2; const size_t trunkEnd=m->vertices.size();
    if(style=="palm"){
        // Fronds: the longest painted half frond on both sides of an arched spine. Low ring, high ring and one that stands up, like the cards of the original.
        auto tex=upscaled(lt,6,"frond"); const float cy=tb[4]-.01f*th,cx0=tcx+.06f*tw,R=cw*.50f,half=R*.36f; struct Fr{float a,e,l,d;}; std::vector<Fr> fs; // direction, rise, length, droop
        for(int k=0;k<7;k++) fs.push_back({k*.8976f+.25f,.42f+.12f*(k%2),1.f-.06f*(k%3),.58f}); for(int k=0;k<5;k++) fs.push_back({k*1.2566f+.80f,.95f+.08f*(k%2),.92f,.50f}); fs.push_back({1.9f,1.75f,.86f,.45f});
        for(auto&q:fs){ const V d{std::cos(q.a),0,std::sin(q.a)},sd{-d.z,0,d.x}; const int S=9; const float L=R*q.l*1.06f; V o{cx0,cy,0},prev=o; const uint32_t b=(uint32_t)m->vertices.size(); float ang=std::atan(q.e*1.25f); const float step=L*1.12f/S;
            for(int i=0;i<=S;i++){ const float t=i/float(S); V dir{d.x*std::cos(ang),std::sin(ang),d.z*std::cos(ang)}; if(i) prev=prev+dir*step; ang-=q.d*2.6f/S*(.35f+1.1f*t); const V up=norm(cross(sd,dir))*(cross(sd,dir).y<0&&std::cos(ang)>0?-1.f:1.f);
                for(int j=-2;j<=2;j++){ const float w=std::abs(j)*.5f; V p=prev+sd*(half*.86f*w*(j<0?-1.f:1.f))-up*(half*(.10f+.42f*w)*w); V n=norm(up*(1.1f-.25f*w)+sd*((j<0?-1.f:j>0?1.f:0.f)*(.35f+.35f*w))+V{0,.25f,0}); put(*m,p,n,.015f+.97f*t,.625f+.365f*w,(.62f+.38f*std::min(1.f,t*2.2f))*(j?1.f:.94f)); const float dv=(&q-fs.data())%4==0?1.10f:.96f+.05f*float((&q-fs.data())%3); auto& w2=m->vertices.back(); w2.dusk[0]=dv*(.80f+.20f*t);w2.dusk[1]=dv*(.80f+.20f*t);w2.dusk[2]=dv*(.84f+.16f*t); } }
            for(uint32_t i=0;i<(uint32_t)S;i++)for(uint32_t j=0;j<4;j++){ uint32_t p=b+i*5+j; for(uint32_t q2:{p,p+1,p+6,p,p+6,p+5}) m->indices.push_back(q2); } }
        part(tex,true);
    } else if(style=="cedar"&&snow){
        // like the painted one: three tiers, each a smooth drape of snow with a wavy rim over a fringe of hanging needles
        const float h0=lb[4]-lb[1],R=cw*.47f,by[3]={.13f,.40f,.66f},hr[3]={.44f,.42f,.40f},rr[3]={1.f,.78f,.54f}; 
        for(int l=0;l<3;l++){ const float r=R*rr[l],yb=lb[1]+h0*by[l],H1=h0*hr[l]; for(int row=0;row<3;row++){ const int n=int((row==2?22:28)*(.35f+.65f*rr[l])); for(int k=0;k<n;k++){ const float a=(k+.5f*(row&1))*6.2832f/n+rnd(-.07f,.07f),q=row==0?.52f:row==1?.60f:.40f; V o{std::cos(a),0,std::sin(a)}; const float len=H1*.62f*rnd(.86f,1.12f); V dir=norm(o*(r*(row==2?.30f:.42f))+V{0,-H1*(row==2?.62f:.42f),0}); leaf(*m,{cx+o.x*r*q,yb+H1*(row==2?.50f:.46f),o.z*r*q},dir,norm(o*.7f+V{0,1,0}),len,6.2832f*r/n*(row==2?1.1f:1.35f),int(rng()%3),row==2?.72f:row?1.12f:.95f); } } }
        part(leafSheet(rs,"needles",true),true);
        const float lo[3]={sr.lo[0]/sr.hi[0],sr.lo[1]/sr.hi[1],sr.lo[2]/sr.hi[2]}; const int A=40,B=9;
        for(int l=0;l<3;l++){ const float r=R*rr[l]*.84f,yb=lb[1]+h0*by[l],H1=h0*hr[l]*1.04f; const uint32_t b0=(uint32_t)m->vertices.size();
            auto P=[&](int j2,int i2){ const float a=6.2832f*i2/A,wave=1+.13f*std::sin(5*a+l*2.1f)+.08f*std::sin(8*a+1.3f+l); const float t=std::min(1.f,j2/float(B-2)); float q=r*std::pow(t,.86f)*(1+.07f*(wave-1)*4*t),y=yb+H1*(1-.70f*t*(1+(wave-1)*.55f*t)); if(j2==B-1){ y-=H1*.055f; q*=1.005f; } if(j2==B){ y-=H1*.075f; q*=.90f; } return V{cx+q*std::cos(a),y,q*std::sin(a)}; };
            for(int j2=0;j2<=B;j2++)for(int i2=0;i2<=A;i2++){ V p=P(j2,i2),e=P(j2,i2+1)-P(j2,i2-1),d=P(std::min(B,j2+1),i2)-P(std::max(0,j2-1),i2); V n=j2?norm(cross(e,d)):V{0,1,0}; const float a=6.2832f*i2/A; if(n.x*std::cos(a)+n.z*std::sin(a)<0&&j2<B-1) n=n*-1; const float t=j2/float(B); const float up=std::clamp(j2>=B?0.f:j2==B-1?.35f:1.f-.45f*t*t+(std::sin(3*a+l)>.4f?-.12f*t:0.f),0.f,1.f); put(*m,p,n,.5f,.5f); auto&v=m->vertices.back(); for(int c2=0;c2<3;c2++){ const float d2=std::min(lo[c2],.92f)*(.66f+.05f*c2); v.color[c2]=d2+(1.05f-d2)*up; } }
            for(int j2=0;j2<B;j2++)for(int i2=0;i2<A;i2++){ const uint32_t p=b0+j2*(A+1)+i2; for(uint32_t k:{p,p+1,p+A+2,p,p+A+2,p+A+1}) m->indices.push_back(k); }
            for(int k=0;k<3;k++){ const float a=l*1.1f+k*2.0944f+.7f; size_t v0=m->vertices.size(); sphere(*m,{cx+std::cos(a)*r*.93f,yb+H1*.30f,std::sin(a)*r*.93f},R*(.10f+.03f*k)*(.5f+.5f*rr[l]),.9f,.5f,.5f,12,8); for(size_t q=v0;q<m->vertices.size();q++){ auto&v=m->vertices[q]; const float up=std::clamp(v.normal[1]*.6f+.62f,0.f,1.f); for(int c2=0;c2<3;c2++){ const float d2=std::min(lo[c2],.92f)*(.66f+.05f*c2); v.color[c2]=d2+(1.05f-d2)*up; } } } }
    } else if(style=="cedar"){
        // Three skirts on the original's own tiers (apex and rim of its card pyramids): rows of long needles that hang outward over the shaded top of the skirt below.
        struct Tier{ V apex,rim; float r,f,fy; }; std::vector<Tier> ts; if(mdl) for(auto&p:mdl->parts) if(p.texture.find("trunk")==std::string::npos){ std::vector<V> w; for(auto&v:p.v) w.push_back({v.pos[0],v.pos[1],v.pos[2]}); std::sort(w.begin(),w.end(),[](V a,V b){return a.y>b.y;}); // apexes are the points on the axis above the side points
                std::vector<V> sides,axis; for(V q:w){ auto&l=std::fabs(q.x-cx)>.10f*cw?sides:axis; bool dup=false; for(V e:l) dup|=std::fabs(e.y-q.y)<.02f&&std::fabs(std::fabs(e.x)-std::fabs(q.x))<.05f&&std::fabs(e.z-q.z)<.05f; if(!dup) l.push_back(q); }
                for(V q:sides){ Tier t{}; t.rim=q; t.r=std::fabs(q.x-cx); float bz2=-9; for(V e:axis) if(e.z>q.z&&e.y>q.y&&e.y<q.y+1.0f*t.r&&e.z>bz2){ bz2=e.z; t.f=e.z-q.z; t.fy=e.y-q.y; } t.apex.y=-1; for(V e:axis) if(e.y>q.y+.5f*t.r&&e.z<q.z&&(t.apex.y<0||e.y<t.apex.y)) t.apex=e; if(t.apex.y>0) ts.push_back(t); } }
        const float h0=lb[4]-lb[1]; if(ts.size()<2){ ts.clear(); for(int l=0;l<3;l++) ts.push_back({{cx,lb[1]+h0*(.77f+.115f*l),-.3f*l*.5f},{cx+cw*.5f,lb[1]+h0*(.10f+.28f*l),-.1f-.3f*l*.5f},cw*.5f*(1-.24f*l),cw*.4f*(1-.24f*l),.08f*cw}); } std::sort(ts.begin(),ts.end(),[](auto&a,auto&b){return a.rim.y<b.rim.y;});
        float dk[3]={rs[0].lo[0]*.8f,rs[0].lo[1]*.8f,rs[0].lo[2]*.8f}; const int nt=(int)ts.size();
        for(int l=0;l<nt;l++){ const Tier& t=ts[l]; const V c{cx,t.rim.y,t.rim.z}; const float rz=std::min(t.f*1.05f,t.r); const float sl=std::sqrt(t.r*t.r+(t.apex.y-c.y)*(t.apex.y-c.y)); const int rows=l+1==nt?3:4;
            for(int row=0;row<rows;row++){ const float f0=l+1==nt?.05f+.29f*row:.16f+.20f*row,f1=std::min(.99f,f0+(l+1==nt?.44f:.38f)); const int cnt=std::max(7,int(6.2832f*t.r*f1/(sl*(.150f+.02f*(l==0))))); 
                for(int k=0;k<cnt;k++){ const float a=(k+.5f*(row&1))*6.2832f/cnt+rnd(-.05f,.05f),jl=rnd(-.05f,.05f); V o{std::cos(a),0,std::sin(a)}; auto at=[&](float f,float lift){ V q=t.apex+(c-t.apex)*f; return V{q.x+o.x*t.r*f,q.y+(o.z>0?o.z*t.fy*f*1.1f:-o.z*t.fy*f*.3f)+lift,q.z+o.z*rz*f}; };
                    V n=norm(V{o.x*(t.apex.y-c.y)/t.r,1.f,o.z*(t.apex.y-c.y)/t.r}); const float up=sl*(.012f+.022f*(rows-row)); V p0=at(f0,up*.6f),p1=at(f1+jl,up+sl*.035f); const int var=int(rng()%3); const float cell[4]={var/4.f+.003f,.004f,.244f,.992f}; const size_t v0=m->vertices.size(); const float g=(.66f+.44f*row/float(rows-1))*(1.f-.05f*(nt-1-l)); const float wid=6.2832f*t.r*f1/cnt*1.45f; cupLeaf(*m,p0,p1,n,wid,cell,n,g*.80f,g*1.10f,.34f,.10f); setDusk(*m,v0,duskOf(l*97+row*31+k,false,1.05f),cell[1],cell[3]); } }
            // needles that hang under the skirt in its shade: from below the tier shows a fringe, not the plain core
            for(int row=0;row<3;row++){ const float q=row==0?.66f:row==1?.47f:.30f,H2=t.apex.y-c.y; const int cnt=std::max(7,int(6.2832f*q/(.21f+.03f*row))); for(int k=0;k<cnt;k++){ const float a=(k+.5f*(row&1))*6.2832f/cnt+rnd(-.06f,.06f); const V o{std::cos(a),0,std::sin(a)}; auto at=[&](float f,float y){ return V{cx+o.x*t.r*f+(t.apex.x-c.x)*y,c.y+(o.z>0?o.z*t.fy*f*1.1f:-o.z*t.fy*f*.3f)+H2*y,c.z+(t.apex.z-c.z)*y+o.z*rz*f}; };
                    const V p0=at(q*.62f,.44f-.04f*row),p1=at(q*1.12f,.05f+.03f*row+rnd(-.02f,.02f)),n=norm(o+V{0,.35f,0}); const int var=int(rng()%3); const float cell[4]={var/4.f+.003f,.004f,.244f,.992f}; const size_t v0=m->vertices.size(); const float g=.50f-.09f*row; cupLeaf(*m,p0,p1,n,6.2832f*t.r*q/cnt*1.5f,cell,n,g*.55f,g*1.15f,.30f,.12f); setDusk(*m,v0,duskOf(l*61+row*23+k,false,1.f),cell[1],cell[3]); } } }
        { auto lp=rs; auto lum=[](const float* c){ return c[0]*.3f+c[1]*.6f+c[2]*.1f; }; float lo[3],hi[3],mi[3]={0,0,0}; for(int c2=0;c2<3;c2++){lo[c2]=rs[0].lo[c2];hi[c2]=rs[0].hi[c2];} for(auto&q:rs){ if(lum(q.lo)<lum(lo)) std::copy(q.lo,q.lo+3,lo); if(lum(q.hi)>lum(hi)) std::copy(q.hi,q.hi+3,hi); for(int c2=0;c2<3;c2++) mi[c2]+=q.mid[c2]/rs.size(); }
          for(auto&q:lp) for(int c2=0;c2<3;c2++){ q.lo[c2]=q.lo[c2]*.2f+lo[c2]*.8f; q.mid[c2]=q.mid[c2]*.3f+mi[c2]*.7f; q.hi[c2]=q.hi[c2]*.35f+hi[c2]*.65f; } part(leafSheet(lp,"needles",true),true); }
        const float one[3]={.62f,.62f,.62f},lo2[3]={.16f,.17f,.20f}; for(auto&t:ts){ const V c{cx,t.rim.y,t.rim.z}; blob(*m,c+(t.apex-c)*.50f,{t.r*.46f,0,0},(t.apex-c)*.36f,{0,0,std::min(t.f*1.05f,t.r)*.46f},{0,1,0},0,one,lo2); } /* it ends well inside the skirt */ part(plain(dk,"crown"),false);
    } else {
        // broadleaf: the original crown is three painted cards. Every painted leaf is rebuilt at its own place on its card, the cards swell into three cushions,
        // so the outline from the game's camera stays the original one and the crown has a body from every other side.
        bool petal=false; if(mdl) for(auto&p:mdl->parts) if(p.texture.find("trunk")==std::string::npos&&!p.texture.empty()&&p.texture.back()=='f'&&!p.texture.ends_with("leaf")) petal=true;
        const Spot* S=snow?kSnowLeaves:petal?kPetals:kLeaves; const int n=snow?(int)std::size(kSnowLeaves):petal?(int)std::size(kPetals):(int)std::size(kLeaves); const float bulge=(float)P["bulge"].toDouble(.42),lsz=(float)P["leafSize"].toDouble(1.0),nightMid=(float)P["nightMid"].toDouble(.96);
        float dark[3]; auto sheet=crownSheet(lt,S,n,petal,snow,dark); const float th=float(sheet->h); const auto cards=leafCards(mdl,lb); struct Frame{V o,u,v,n;float a,b;}; std::vector<Frame> fr;
        for(auto&c:cards){ Frame f; f.o=c.at(.5f,.5f); V du=(c.at(1,.5f)-c.at(0,.5f)),dv=(c.at(.5f,1)-c.at(.5f,0)); f.a=std::sqrt(dot(du,du))/2;f.b=std::sqrt(dot(dv,dv))/2; f.u=norm(du);f.v=norm(dv);f.n=norm(cross(f.v,f.u)); if(f.n.z<0) f.n=f.n*-1; fr.push_back(f); }
        const bool warm=warmPicture(lt); auto night=[&](int id,const float* cell){ Dusk d=duskOf(id,warm,petal?1.12f:1.f); if(!petal) calm(d,cellTone(*sheet,cell),warm,id,nightMid); return d; }; Dusk snowLeaf; for(float&k:snowLeaf.c) k=1.f;
        for(size_t ci=0;ci<cards.size();ci++){ const Card& c=cards[ci]; const Frame& f=fr[ci]; const float D=f.a*bulge*1.0f; for(int side=0;side<2;side++) for(int i=0;i<n;i++){ // side 1 = back of the cushion: mirrored, seen only from behind and by the light
                auto at=[&](float x,float y,float lift,V& out){ x/=64;y/=64; if(side){ x=.5f-(x-.5f)*.88f; y=.5f+(y-.5f)*.90f; } /* inside the outline of the front */ const float a=(x-.5f)*2,b=(y-.5f)*2,r2=std::min(1.f,(a*a+b*b)*.92f),h=std::sqrt(1-r2); out=norm(f.n*((side?-1.f:1.f)*(h*.9f+.15f))+f.u*a+f.v*b); return c.at(x,y)+f.n*((side?-1.f:1.f)*(D*(side?1.5f:1.f)*h+lift)); };
                const size_t v0=m->vertices.size(); V n0,n1; const float k=S[i].top?1.f:0.f,j=(snow?-.10f:.03f*float((i*7)%5))*f.a; /* under the snow no tip may come through a cap */ V p0=at(S[i].bx,S[i].by,f.a*(-.05f+.10f*k),n0),p1=at(S[i].tx,S[i].ty,f.a*(.06f+.10f*k)+j,n1); const float cell[4]={(i%CN+.03f)/CN,(i/CN+.004f)*CH/th,.94f/CN,.992f*CH/th};
                const float low=std::clamp(.5f-n1.y*.5f,0.f,1.f); cupLeaf(*m,p0+(p0-p1)*.06f,p1,norm(n0+n1),S[i].w/64*2*f.a*1.18f*lsz*.94f/kFill,cell,n1,(k?.98f:.86f)-.10f*low,1.25f-.10f*low); setDusk(*m,v0,snow?snowLeaf:night(int(ci)*n+i+side*13,cell),cell[1],cell[3],petal||snow?.82f:.76f,petal||snow?1.12f:1.05f); } }
        // The belt: far trees on the rolling world are seen from below, where the cards would show only their edge. Leaves hang around the lower rim of every cushion.
        if(!snow) for(size_t ci=0;ci<cards.size();ci++){ const Frame& f=fr[ci]; const float D=f.a*bulge; for(int row=0;row<3;row++){ const int cnt=row==1?10:11; for(int k=0;k<cnt;k++){ const float a=(k+(row==1?.5f:0.f))/(cnt-1)*3.9f-.38f+.05f*float(k*5%3); const V o=norm(f.u*(std::cos(a)*f.a)+f.v*(std::sin(a)*f.b)); const float rr=row==0?.75f:row==1?.71f:.56f; const V c0=f.o+f.u*(std::cos(a)*f.a*rr)+f.v*(std::sin(a)*f.b*rr);
                const V p0=c0+f.n*(D*(row==0?.62f:row==1?-.05f:-.70f)),p1=p0-f.n*(f.a*.40f)+o*(f.a*(row==2?.02f:.10f)); const int pick=int((ci*7+row*5+k*3)%16); const float cell[4]={(pick%CN+.03f)/CN,(pick/CN+.004f)*CH/th,.94f/CN,.992f*CH/th}; const size_t v0=m->vertices.size(); cupLeaf(*m,p0,p1,o,f.a*.34f*lsz/kFill,cell,o,.80f,1.12f); setDusk(*m,v0,night(int(ci)*41+row*17+k,cell),cell[1],cell[3],.82f,1.02f); } } }
        // Snow lies in flat caps that run into each other, one layer per tier; the tips of the leaves they rest on hang out below.
        struct Cap{ V o; float rx,ry,sg; }; auto capAt=[&](size_t ci,int side,size_t i){ auto&b=kBalls[i]; const Card& c=cards[ci]; const Frame& f=fr[ci]; float x=b.x/64,y=b.y/64; if(side)x=1-x; const float a=(x-.5f)*2,b2=(y-.5f)*2,h=std::sqrt(1-std::min(1.f,(a*a+b2*b2)*.95f)),r=b.r/32*f.a*1.17f,sg=side?-1.f:1.f; const float fl=b.r>12?.94f:.93f; return Cap{c.at(x,y)+f.n*(sg*(f.a*bulge*(side?1.4f:1.f)*h+r*(.25f-.45f*h)))+f.v*(-r*.16f*f.b/f.a),r*(b.r>12?1.21f:1.45f),r*f.b/f.a*fl,sg}; };
        if(snow) for(size_t ci=0;ci<cards.size();ci++) for(int side=0;side<2;side++) for(size_t i=0;i<std::size(kBalls);i++){ if(side&&i%2&&i!=3) continue; const Cap q=capAt(ci,side,i); const Frame& f=fr[ci]; const int cnt=kBalls[i].r>8?3:2;
                for(int k=0;k<cnt;k++){ const float s=std::clamp((k+.5f)/cnt*2-1+.34f*(frac(float(i*7+k*3+ci*5)*.618f)-.5f),-.9f,.9f),z=std::sqrt(1-s*s*.8f); const int pick=int((ci*5+i*3+k)%std::size(kSnowLeaves)); const float cell[4]={(pick%CN+.03f)/CN,(pick/CN+.004f)*CH/th,.94f/CN,.992f*CH/th}; const size_t v0=m->vertices.size();
                    const V p0=q.o+f.u*(q.rx*s*.80f)+f.v*(q.ry*.10f)+f.n*(q.sg*q.rx*.30f*z),p1=q.o+f.u*(q.rx*s*1.06f)+f.v*(q.ry*(1.08f+.28f*frac(float(i*5+k*11+ci*3)*.7549f)-.30f*s*s))+f.n*(q.sg*q.rx*.50f*z); const V up=norm(f.n*q.sg+f.v*-.35f); cupLeaf(*m,p0,p1,up,q.rx*(cnt==3?.80f:.95f)*(.85f+.3f*frac(float(i*3+k*7+ci)*.618f))/kFill,cell,up,.55f,1.18f); setDusk(*m,v0,snowLeaf,cell[1],cell[3]); } }
        part(sheet,true);
        // the shaded inside of every cushion: seen between the leaves, keeps the light from shining through
        const float one[3]={1,1,1},half[3]={.55f,.55f,.6f}; const size_t coreFrom=m->vertices.size(); for(auto&f:fr) blob(*m,f.o-f.n*(f.a*.12f),f.u*(f.a*(snow?.60f:.72f)),f.v*(-f.b*(snow?.60f:.78f)),f.n*(f.a*bulge*(snow?.62f:.80f)),f.n,0,one,half); float dk[3]={0,0,0},cnt=0; for(uint32_t c:lt.rgba) if(c>>24){ cnt++; for(int k=0;k<3;k++)dk[k]+=c>>(8*k)&255; } for(int k=0;k<3;k++) dk[k]=dark[k]*.75f+dk[k]/std::max(1.f,cnt)*.33f; if(snow){ float w=0,q[3]={0,0,0}; for(auto&b:kBalls){ int X=std::clamp(int(b.x/64*lt.w),0,lt.w-1),Y=std::clamp(int((b.y+b.r*.9f)/64*lt.h),0,lt.h-1); uint32_t c=lt.rgba[(size_t)Y*lt.w+X]; if(c>>24){ w++; for(int k=0;k<3;k++)q[k]+=c>>(8*k)&255; } } if(w>0) for(int k=0;k<3;k++) dk[k]=q[k]/w*(.42f+.04f*k); } // deep shade between the caps
        if(!snow){ const float ld=.2126f*dk[0]+.7152f*dk[1]+.0722f*dk[2]; for(int k=0;k<3;k++) dk[k]=std::max(dk[k],ld*.45f); const float want[3]={warm?40.f:35.f,warm?26.f:32.f,warm?9.f:12.f}; for(size_t e=coreFrom;e<m->vertices.size();e++) for(int k=0;k<3;k++) m->vertices[e].dusk[k]=std::clamp(want[k]/31.5f*ld/dk[k]*1.15f,.3f,1.9f); } // at night the inside takes the dark brown of the leaves, not a bluish black
        part(plain(dk,"crown"),false);
        if(snow){ // the painted snowballs, each one on its place, plus the same ones on the back
            auto pix=[&](float x,float y,float* o){ int X=std::clamp(int(x/64*lt.w),0,lt.w-1),Y=std::clamp(int(y/64*lt.h),0,lt.h-1); uint32_t q=lt.rgba[(size_t)Y*lt.w+X]; for(int k=0;k<3;k++)o[k]=(q>>(8*k)&255)/255.f; };
            float snowC[3]={0,0,0},snowL=0; for(auto&b:kBalls){ float q[3]; pix(b.x,b.y,q); const float l=.3f*q[0]+.59f*q[1]+.11f*q[2]; if(l>snowL){ snowL=l; std::copy(q,q+3,snowC); } }
            for(size_t ci=0;ci<cards.size();ci++) for(int side=0;side<2;side++) for(size_t i=0;i<std::size(kBalls);i++){ if(side&&i%2&&i!=3) continue; auto&b=kBalls[i]; float hi[3],lo[3]; pix(b.x,b.y,hi); pix(b.x,b.y+b.r*.88f,lo); if(lo[0]+lo[1]+lo[2]>hi[0]+hi[1]+hi[2]) for(int k=0;k<3;k++)lo[k]=hi[k]*.8f; if(.3f*hi[0]+.59f*hi[1]+.11f*hi[2]<snowL*.72f) for(int k=0;k<3;k++){ hi[k]=snowC[k]; lo[k]=snowC[k]*.7f; } /* the picture of a young tree has its snow in other places */ const float cool[3]={.90f,.94f,1.f}; for(int k=0;k<3;k++) lo[k]=(lo[k]*.28f+hi[k]*.72f)*cool[k];
                    const Cap q=capAt(ci,side,i); const Frame& f=fr[ci]; const size_t v0=m->vertices.size(); const bool big=!side&&b.r>8; const float gr=big?1.015f:1.055f; /* few corners cut the outline: made up for */ const V a=f.u*(q.rx*gr),bb=f.v*(-q.ry*gr),cc=f.n*(q.rx*.78f*gr); blob(*m,q.o,a,bb,cc,norm(f.n*q.sg*.5f+V{0,1,0}),.75f,hi,lo,big?14:10,big?7:5); /* the painted caps are white almost to their rim: the normals lean up */
                    for(size_t e=v0;e<m->vertices.size();e++){ auto&v=m->vertices[e]; const V p=V{v.pos[0],v.pos[1],v.pos[2]}-q.o; const float up=dot(p,f.v)*-1/q.ry; float t=std::clamp((-up-.15f)/.85f,0.f,1.f); t=1-.34f*t*t*t; // contact shade towards the rim that rests on the leaves
                        const float n2[3]={1.05f,1.04f,1.03f}; for(int k=0;k<3;k++){ v.color[k]*=t; v.dusk[k]=n2[k]; } } }
            // seen from below (far trees on the rolling world) the lower rim of every cushion carries snow too
            for(size_t ci=0;ci<cards.size();ci++){ const Frame& f=fr[ci]; const float D=f.a*bulge,lo[3]={snowC[0]*.78f,snowC[1]*.82f,snowC[2]*.88f}; for(int row=0;row<2;row++) for(int k=0;k<6;k++){ const float a=(k+(row?.5f:.1f))/5.5f*3.3f-.08f,r=f.a*(k%2?.27f:.33f)*(row?.9f:1.f); const V o=norm(f.u*(std::cos(a)*f.a)+f.v*(std::sin(a)*f.b)); const V c0=f.o+f.u*(std::cos(a)*f.a*.60f)+f.v*(std::sin(a)*f.b*.60f)+f.n*(D*(row?-.62f:.12f)); const size_t v0=m->vertices.size();
                    const V up=norm(V{0,1,0}-o*o.y+V{0,.02f,0}),sd=norm(cross(up,o)); blob(*m,c0,sd*(r*1.09f),up*(r*1.01f),o*(r*.98f),V{0,1,0},.75f,snowC,lo,9,6); for(size_t e=v0;e<m->vertices.size();e++) for(int q=0;q<3;q++) m->vertices[e].dusk[q]=1.08f; } }
            const float w[3]={255,255,255}; part(plain(w,"snow"),false); }
    }
    if(snow&&style!="broadleaf"){ auto t=std::make_shared<CapTexture>(); t->w=t->h=8; t->rgba.resize(64); for(auto&v:t->rgba) v=0xFF000000u|(uint32_t)sr.hi[0]|(uint32_t)sr.hi[1]<<8|(uint32_t)sr.hi[2]<<16; t->tag="snow"; t->hash=texHash(8,8,t->rgba.data()); part(t,false); }
    // local space = unit box of the ORIGINAL foliage polygons (see ProfileRuntime.h); x,z are relative to the model's own origin, the trunk reaches below y=0
    const float W=std::max(lb[3]-lb[0],lb[5]-lb[2]),H=lb[4]-lb[1];
    for(size_t i=0;i<m->vertices.size();i++){ auto&v=m->vertices[i]; const bool crown=i>=trunkEnd&&(style=="broadleaf"||(style=="cedar"&&!snow)); const float z=v.pos[2]+(crown?0:(style=="broadleaf"?bz+.12f*th+(lean-.12f)*(v.pos[1]-tb[1]):bz+.6f*lean*std::max(0.f,v.pos[1]-tb[1]))); v.pos[0]/=W; v.pos[1]=(v.pos[1]-lb[1])/H; v.pos[2]=z/W; V n=norm({v.normal[0]*W,v.normal[1]*H,v.normal[2]*W}); v.normal[0]=n.x;v.normal[1]=n.y;v.normal[2]=n.z; }
    return m;
}
MeshPtr meshFromModel(const nitro::Model& M,const nitro::TexSet& ts,const nitro::TexSet* ps,int up)
{
    auto m=std::make_shared<ReplacementMesh>(); m->id=M.name; const nitro::TexSet& P=ps?*ps:ts; std::map<std::string,TexPtr> cache;
    for(auto&p:M.parts){ if(p.v.empty()) continue; ReplacementMesh::Part q; q.firstIndex=(uint32_t)m->indices.size(); q.texParam=p.texParam; for(auto&v:p.v){ MeshVertex o{}; for(int j=0;j<3;j++){o.pos[j]=v.pos[j];o.normal[j]=v.normal[j];} o.uv[0]=v.uv[0];o.uv[1]=v.uv[1]; o.color[0]=o.color[1]=o.color[2]=o.color[3]=1; m->indices.push_back((uint32_t)m->vertices.size()); m->vertices.push_back(o); } q.indexCount=(uint32_t)m->indices.size()-q.firstIndex;
        auto&t=cache[p.texture+"/"+p.palette]; if(!t) for(auto&x:ts.tex) if(x.name==p.texture){ const nitro::RawPal* pal=nullptr; for(auto&y:P.pal) if(y.name==p.palette) pal=&y; if(!pal&&!P.pal.empty()) pal=&P.pal[0]; nitro::Texture d; if(decode(x,pal,d)){ auto c=std::make_shared<CapTexture>(); c->w=d.w*up;c->h=d.h*up;c->rgba=smoothUpscale(d.rgba.data(),d.w,d.h,up);c->hash=texHash(d.w,d.h,d.rgba.data()); t=c; } }
        q.texture=t; m->parts.push_back(q); }
    return m;
}
std::vector<uint32_t> softRender(const ReplacementMesh& m,const SoftView& vw)
{
    const int S=2,W=vw.w*S,H=vw.h*S; std::vector<uint32_t> c((size_t)W*H,0); std::vector<float> z((size_t)W*H,-1e9f); const float ya=vw.yaw*.0174533f,pa=vw.pitch*.0174533f,cy=std::cos(ya),sy=std::sin(ya),cp=std::cos(pa),sp=std::sin(pa); const float sc=std::min(W,H)/vw.extent;
    auto rot=[&](V p){ V q{p.x*cy+p.z*sy,p.y,-p.x*sy+p.z*cy}; return V{q.x,q.y*cp-q.z*sp,q.y*sp+q.z*cp}; }; const V L=norm({-.45f,.75f,.6f});
    for(auto&p:m.parts) for(uint32_t i=p.firstIndex;i+2<p.firstIndex+p.indexCount+0u;i+=3){ V s[3],n[3]; const MeshVertex* v[3]; for(int k=0;k<3;k++){ v[k]=&m.vertices[m.indices[i+k]]; s[k]=rot(V{v[k]->pos[0]-vw.cx,v[k]->pos[1]-vw.cy,v[k]->pos[2]-vw.cz}); s[k].x=W/2+s[k].x*sc; s[k].y=H/2-s[k].y*sc; n[k]=rot({v[k]->normal[0],v[k]->normal[1],v[k]->normal[2]}); }
        float A=(s[1].x-s[0].x)*(s[2].y-s[0].y)-(s[2].x-s[0].x)*(s[1].y-s[0].y); if(std::fabs(A)<1e-6f) continue; V fn=norm(cross({s[1].x-s[0].x,s[0].y-s[1].y,(s[1].z-s[0].z)*sc},{s[2].x-s[0].x,s[0].y-s[2].y,(s[2].z-s[0].z)*sc})); if(fn.z<0) fn=fn*-1; bool noN=dot(n[0],n[0])<.01f;
        int x0=std::max(0,(int)std::floor(std::min({s[0].x,s[1].x,s[2].x}))),x1=std::min(W-1,(int)std::ceil(std::max({s[0].x,s[1].x,s[2].x}))),y0=std::max(0,(int)std::floor(std::min({s[0].y,s[1].y,s[2].y}))),y1=std::min(H-1,(int)std::ceil(std::max({s[0].y,s[1].y,s[2].y})));
        for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){ float px=x+.5f,py=y+.5f; float b1=((px-s[0].x)*(s[2].y-s[0].y)-(s[2].x-s[0].x)*(py-s[0].y))/A,b2=((s[1].x-s[0].x)*(py-s[0].y)-(px-s[0].x)*(s[1].y-s[0].y))/A,b0=1-b1-b2; if(b0<0||b1<0||b2<0) continue; float zz=b0*s[0].z+b1*s[1].z+b2*s[2].z; float& Z=z[(size_t)y*W+x]; if(zz<=Z) continue;
            float col[3]={255,255,255}; if(p.texture){ auto&t=*p.texture; float u=b0*v[0]->uv[0]+b1*v[1]->uv[0]+b2*v[2]->uv[0],w=b0*v[0]->uv[1]+b1*v[1]->uv[1]+b2*v[2]->uv[1]; auto wrap=[](float f,bool rep,bool flip){ if(!rep) return std::clamp(f,0.f,.9999f); float k=std::floor(f); f-=k; if(flip&&((int)k&1)) f=.9999f-f; return f; }; u=wrap(u,p.texParam>>16&1,p.texParam>>18&1);w=wrap(w,p.texParam>>17&1,p.texParam>>19&1); uint32_t q=t.rgba[(size_t)int(w*t.h)*t.w+int(u*t.w)]; if((q>>24)<128) continue; for(int k=0;k<3;k++)col[k]=q>>(8*k)&255; }
            V nn=noN?fn:norm(n[0]*b0+n[1]*b1+n[2]*b2); if(nn.z<-.2f) nn=nn*-1; float li=.62f+.48f*std::max(0.f,dot(nn,L)); Z=zz; uint32_t o=0xFF000000u; for(int k=0;k<3;k++) o|=(uint32_t)std::clamp(col[k]*li*(b0*v[0]->color[k]+b1*v[1]->color[k]+b2*v[2]->color[k]),0.f,255.f)<<(8*k); c[(size_t)y*W+x]=o; } }
    std::vector<uint32_t> o((size_t)vw.w*vw.h); for(int y=0;y<vw.h;y++)for(int x=0;x<vw.w;x++){ float a=0,s[3]={0,0,0}; for(int j=0;j<S;j++)for(int i=0;i<S;i++){ uint32_t q=c[(size_t)(y*S+j)*W+x*S+i]; if(q>>24){a++;for(int k=0;k<3;k++)s[k]+=q>>(8*k)&255;} } if(a>0) o[(size_t)y*vw.w+x]=(uint32_t)(s[0]/a)|(uint32_t)(s[1]/a)<<8|(uint32_t)(s[2]/a)<<16|(uint32_t)(a*255/(S*S))<<24; }
    return o;
}
}
