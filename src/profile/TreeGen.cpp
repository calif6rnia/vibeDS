// Fuller trees made from the game's own trunk picture and foliage colours.
#include "Pack.h"
#include <algorithm>
#include <cmath>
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
constexpr int LW=96, LH=128;
// One painted leaf per ramp (four tonal bands and a mid rib, like the original pixel leaves)
TexPtr leafSheet(const std::vector<Ramp>& rs,const std::string& name,bool needle)
{
    auto t=std::make_shared<CapTexture>(); const int n=std::max<int>(1,(int)rs.size()); t->w=LW*4; t->h=LH; t->rgba.assign((size_t)t->w*t->h,0); t->hasAlpha=t->translucent=true; t->tag=name;
    for(int i=0;i<4;i++){ const Ramp& r=rs[i%n]; const float gain=i==3?1.08f:1.f; for(int y=0;y<LH;y++)for(int x=0;x<LW;x++){
        float v=(y+.5f)/LH,u=(x+.5f)/LW*2-1; // v=0 tip .. 1 base
        float hw=needle? .92f*std::pow(std::sin(3.1416f*std::pow(std::clamp(v,0.f,1.f),1.25f)),.95f)*(.84f+.16f*std::fabs(std::sin(v*20))) : .95f*std::pow(std::sin(3.1416f*std::pow(std::clamp(v,.001f,.999f),1.05f)),.82f);
        float e=(hw-std::fabs(u))*LW/2; float a=std::clamp(e+.5f,0.f,1.f);
        // side facing the light is brighter; darker towards the base, banded like the artwork
        float tone=needle?.98f-.80f*v+(u<0?.20f:-.16f)-.28f*std::fabs(u)*(u>0?1:.3f):1.f-.92f*v+(u<0?.06f:-.08f)-.10f*u*u; tone=std::clamp(tone,0.f,1.f); float q=tone*4; float fl=std::floor(q),fr=q-fl; fr=std::clamp((fr-.5f)*5+.5f,0.f,1.f); tone=(fl+fr)/4;
        if(std::fabs(u)<.045f&&v<.9f) tone=std::max(0.f,tone-.16f); uint32_t c=(uint32_t)(a*255+.5f)<<24; for(int k=0;k<3;k++){ float z=tone<.5f?r.lo[k]+(r.mid[k]-r.lo[k])*tone*2:r.mid[k]+(r.hi[k]-r.mid[k])*(tone*2-1); c|=(uint32_t)std::clamp(z*gain,0.f,255.f)<<(8*k); }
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
void trunkSolid(ReplacementMesh& m,const nitro::Texture& t,float cx,float y0,float w,float h,float depth)
{
    const int G=44; const int gw=G,gh=G; std::vector<float> d((size_t)(gw+1)*(gh+1),0); auto a=[&](float x,float y){ int X=std::clamp(int(x*t.w),0,t.w-1),Y=std::clamp(int(y*t.h),0,t.h-1); return t.rgba[Y*t.w+X]>>24?1.f:0.f; };
    // distance to the silhouette, brute force on texels
    std::vector<std::pair<int,int>> edge; for(int y=-1;y<=t.h;y++)for(int x=-1;x<=t.w;x++){ bool in=x>=0&&y>=0&&x<t.w&&y<t.h&&t.rgba[y*t.w+x]>>24; if(!in) edge.push_back({x,y}); }
    for(int j=0;j<=gh;j++)for(int i=0;i<=gw;i++){ float x=i/float(gw)*t.w-.5f,y=j/float(gh)*t.h-.5f,b=1e9f; for(auto&e:edge){ float q=(e.first-x)*(e.first-x)+(e.second-y)*(e.second-y); if(q<b)b=q; } d[j*(gw+1)+i]=std::max(0.f,(std::sqrt(b)-.75f)/t.w); }
    float R=0; for(float v:d)R=std::max(R,v); if(R<=0) return; const uint32_t base=(uint32_t)m.vertices.size(); auto D=[&](int i,int j){return d[std::clamp(j,0,gh)*(gw+1)+std::clamp(i,0,gw)];};
    // bottom of the trunk is cut open by the ground: keep roots spread in depth as well
    auto Z=[&](int i,int j){ float q=D(i,j); float r=std::min(1.f,q/R); return std::sqrt(r*(2-r))*std::sqrt(std::max(q,0.f)*R)*w*depth; };
    for(int s=1;s>=-1;s-=2) for(int j=0;j<=gh;j++)for(int i=0;i<=gw;i++){ float u=i/float(gw),v=j/float(gh),z=Z(i,j); float dx=(Z(i+1,j)-Z(i-1,j))*gw/(2*w),dy=(Z(i,j-1)-Z(i,j+1))*gh/(2*h); V n=norm({-dx,-dy,1.f}); put(m,{cx+(u-.5f)*w,y0+(1-v)*h,z*s},{n.x,n.y,n.z*s},u,v,1.18f+.22f*std::min(1.f,D(i,j)/R*2)); }
    for(int s=0;s<2;s++)for(int j=0;j<gh;j++)for(int i=0;i<gw;i++){ uint32_t o=base+s*(gw+1)*(gh+1); bool any=D(i,j)>0||D(i+1,j)>0||D(i,j+1)>0||D(i+1,j+1)>0; if(!any) continue; uint32_t p=o+j*(gw+1)+i,q=p+1,r=p+gw+1,z=r+1; if(s) for(uint32_t k:{p,z,r,p,q,z}) m.indices.push_back(k); else for(uint32_t k:{p,r,z,p,z,q}) m.indices.push_back(k); }
}
void sphere(ReplacementMesh& m,V c,float r,float squash,float u,float v,int A=10,int B=7){ uint32_t b=(uint32_t)m.vertices.size(); for(int j=0;j<=B;j++)for(int i=0;i<=A;i++){ float th=3.1416f*j/B,ph=6.2832f*i/A; V n{std::sin(th)*std::cos(ph),std::cos(th),std::sin(th)*std::sin(ph)}; put(m,{c.x+n.x*r,c.y+n.y*r*squash,c.z+n.z*r},n,u,v,.80f+.2f*std::max(0.f,n.y*.5f+.5f)); } for(int j=0;j<B;j++)for(int i=0;i<A;i++){ uint32_t p=b+j*(A+1)+i; for(uint32_t k:{p,p+1,p+A+2,p,p+A+2,p+A+1}) m.indices.push_back(k); } }
TexPtr upscaled(const nitro::Texture& t,int s,const char* tag){ auto c=std::make_shared<CapTexture>(); c->w=t.w*s;c->h=t.h*s; std::vector<uint32_t> src=t.rgba; c->rgba=smoothUpscale(src.data(),t.w,t.h,s);
    for(int pass=0;pass<s*3;pass++){ auto q=c->rgba; bool ch=false; for(int y=1;y<c->h-1;y++)for(int x=1;x<c->w-1;x++){ size_t i=(size_t)y*c->w+x; if(q[i]>>24||q[i]) continue; for(int d:{-1,1,-c->w,c->w}) if(q[i+d]&0xffffff){c->rgba[i]=q[i+d]&0xffffff;ch=true;break;} } if(!ch)break; }
    c->hasAlpha=c->translucent=true;c->tag=tag;c->hash=texHash(c->w,c->h,c->rgba.data());return c; }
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
    const bool palm=style=="palm"; trunkSolid(*m,tt,tcx,tb[1]-(palm?0:th*.10f),tw,th*(palm?1.f:1.10f),palm?.8f:.8f); part(upscaled(tt,4,"trunk"),false);
    float bz=0,tz=0; if(mdl) for(auto&p:mdl->parts) if(p.texture.find("trunk")!=std::string::npos) for(auto&v:p.v) if(v.pos[0]>tb[3]-.12f*tw){ if(v.pos[1]<tb[1]+.05f*th) bz=v.pos[2]; if(v.pos[1]>tb[4]-.05f*th) tz=v.pos[2]; }
    const float lean=(tz-bz)/std::max(th,.01f), boxz=(lb[2]+lb[5])/2; const size_t trunkEnd=m->vertices.size();
    if(style=="palm"){
        // crown of curved fronds cut from the frond picture (lowest one in the artwork)
        const int N=11; const float cy=tb[4]-.06f*th; auto tex=upscaled(lt,4,"frond"); float R=cw*.56f;
        for(int k=0;k<N;k++){ float a=k*2.39996f+.3f,ly=k%2?.30f:.05f; V d{std::cos(a),0,std::sin(a)},s{-d.z,0,d.x}; uint32_t b=(uint32_t)m->vertices.size(); const int S=9; float half=R*.27f; for(int i=0;i<=S;i++){ float t=i/float(S); float r=R*(.98f*t),y=cy+R*(ly+.95f*t*(1-1.45f*t)*(1.1f-ly)); V n=norm(V{0,1,0}+d*(-.9f+2.4f*t*.9f)); for(int j=-1;j<=1;j++) put(*m,V{tcx+d.x*r+s.x*half*j,y-half*.55f*std::abs(j),d.z*r+s.z*half*j},norm(n+s*(.5f*j)),.02f+.96f*t,j==0?.665f:.985f,.8f+.2f*t); }
            for(uint32_t i=0;i<(uint32_t)S;i++)for(uint32_t j=0;j<2;j++){ uint32_t p=b+i*3+j; for(uint32_t q:{p,p+1,p+4,p,p+4,p+3}) m->indices.push_back(q); } }
        part(tex,true);
        if(snow){ for(int i=0;i<9;i++){ float a=rnd(0,6.28f),r=rnd(0,.30f)*R; sphere(*m,{tcx+r*std::cos(a),cy+R*.30f-r*.2f,r*std::sin(a)},R*rnd(.10f,.17f),.8f,.5f,.5f);} }
    } else if(style=="cedar"&&snow){
        // like the painted one: three tiers, each a smooth drape of snow with a wavy rim over a fringe of hanging needles
        const float h0=lb[4]-lb[1],R=cw*.47f,by[3]={.02f,.33f,.63f},hr[3]={.50f,.47f,.42f},rr[3]={1.f,.80f,.55f}; 
        for(int l=0;l<3;l++){ const float r=R*rr[l],yb=lb[1]+h0*by[l],H1=h0*hr[l]; for(int row=0;row<3;row++){ const int n=int((row==2?22:28)*(.35f+.65f*rr[l])); for(int k=0;k<n;k++){ const float a=(k+.5f*(row&1))*6.2832f/n+rnd(-.07f,.07f),q=row==0?.52f:row==1?.60f:.40f; V o{std::cos(a),0,std::sin(a)}; const float len=H1*.62f*rnd(.86f,1.12f); V dir=norm(o*(r*(row==2?.30f:.42f))+V{0,-H1*(row==2?.62f:.42f),0}); leaf(*m,{cx+o.x*r*q,yb+H1*(row==2?.50f:.46f),o.z*r*q},dir,norm(o*.7f+V{0,1,0}),len,6.2832f*r/n*(row==2?1.1f:1.35f),int(rng()%3),row==2?.72f:row?1.12f:.95f); } } }
        part(leafSheet(rs,"needles",true),true);
        const float lo[3]={sr.lo[0]/sr.hi[0],sr.lo[1]/sr.hi[1],sr.lo[2]/sr.hi[2]}; const int A=40,B=9;
        for(int l=0;l<3;l++){ const float r=R*rr[l]*.84f,yb=lb[1]+h0*by[l],H1=h0*hr[l]*1.04f; const uint32_t b0=(uint32_t)m->vertices.size();
            auto P=[&](int j2,int i2){ const float a=6.2832f*i2/A,wave=1+.13f*std::sin(5*a+l*2.1f)+.08f*std::sin(8*a+1.3f+l); const float t=std::min(1.f,j2/float(B-2)); float q=r*std::pow(t,.86f)*(1+.07f*(wave-1)*4*t),y=yb+H1*(1-.70f*t*(1+(wave-1)*.55f*t)); if(j2==B-1){ y-=H1*.055f; q*=1.005f; } if(j2==B){ y-=H1*.075f; q*=.90f; } return V{cx+q*std::cos(a),y,q*std::sin(a)}; };
            for(int j2=0;j2<=B;j2++)for(int i2=0;i2<=A;i2++){ V p=P(j2,i2),e=P(j2,i2+1)-P(j2,i2-1),d=P(std::min(B,j2+1),i2)-P(std::max(0,j2-1),i2); V n=j2?norm(cross(e,d)):V{0,1,0}; const float a=6.2832f*i2/A; if(n.x*std::cos(a)+n.z*std::sin(a)<0&&j2<B-1) n=n*-1; const float t=j2/float(B); const float up=std::clamp(j2>=B?0.f:j2==B-1?.35f:1.f-.45f*t*t+(std::sin(3*a+l)>.4f?-.12f*t:0.f),0.f,1.f); put(*m,p,n,.5f,.5f); auto&v=m->vertices.back(); for(int c2=0;c2<3;c2++){ const float d2=std::min(lo[c2],.92f)*(.66f+.05f*c2); v.color[c2]=d2+(1.05f-d2)*up; } }
            for(int j2=0;j2<B;j2++)for(int i2=0;i2<A;i2++){ const uint32_t p=b0+j2*(A+1)+i2; for(uint32_t k:{p,p+1,p+A+2,p,p+A+2,p+A+1}) m->indices.push_back(k); }
            for(int k=0;k<3;k++){ const float a=l*1.1f+k*2.0944f+.7f; size_t v0=m->vertices.size(); sphere(*m,{cx+std::cos(a)*r*.93f,yb+H1*.30f,std::sin(a)*r*.93f},R*(.10f+.03f*k)*(.5f+.5f*rr[l]),.9f,.5f,.5f,12,8); for(size_t q=v0;q<m->vertices.size();q++){ auto&v=m->vertices[q]; const float up=std::clamp(v.normal[1]*.6f+.62f,0.f,1.f); for(int c2=0;c2<3;c2++){ const float d2=std::min(lo[c2],.92f)*(.66f+.05f*c2); v.color[c2]=d2+(1.05f-d2)*up; } } } }
    } else if(style=="cedar"){
        // stacked skirts of hanging needles on a cone
        const int L=P["layers"].toInt(6); const float ch=(lb[4]-lb[1])*1.05f,R=cw*.46f; for(int l=0;l<L;l++){ float f=l/float(L-1); float yb=lb[1]+ch*(.36f+.62f*f),r=R*(1.f-.82f*f); int n=std::max(9,int(30*(1-.62f*f))); for(int row=0;row<2;row++) for(int k=0;k<n;k++){ float a=(k+.5f*(row+l%2))*6.2832f/n+rnd(-.06f,.06f); V o{std::cos(a),0,std::sin(a)}; float len=ch*(.27f-.09f*f)*rnd(.9f,1.12f); float rr=r*(row?.30f:.55f); V p{cx+o.x*rr,yb+ch*(row?.15f:.08f),o.z*rr}; V dir=norm(o*(r-rr*.55f)+V{0,-len*(row?.62f:.85f),0}); leaf(*m,p,dir,norm(o*.6f+V{0,1,0}),len*1.15f,6.2832f*r/n*1.75f,rng()%5?1:int(rng()%3),(.80f+.2f*f)*(row?1.05f:.88f)); } }
        for(int k=0;k<7;k++){ float a=k*6.2832f/7; V o{std::cos(a),0,std::sin(a)}; leaf(*m,{cx,lb[4]+ch*.14f,0},norm(o*.5f+V{0,-1,0}),norm(o+V{0,.5f,0}),ch*.26f,R*.34f,int(rng()%3),1.05f); }
        part(leafSheet(rs,"needles",true),true);
    } else {
        // broadleaf: the crown sits where the original foliage cards are (box centre) and has the outline they show from the game's view angle
        const float h0=lb[4]-lb[1],R=cw*.5f,B=h0*.62f,A=R*.95f,Dz=R*.82f,density=(float)P["density"].toDouble(1.0),len0=(float)P["leafSize"].toDouble(.135)*cw; const V c{cx,lb[1]+h0*.57f,0};
        auto taper=[](float ny){ return ny>0?1-.52f*ny*ny:1+.10f*ny; };
        auto shell=[&](V n,float k){ float t=taper(n.y); return c+V{n.x*A*k*t,n.y*B*k,n.z*Dz*k*t}; };
        // opaque heart in the darker foliage tone: no see-through gaps
        { const int a=18,b=12; uint32_t b0=(uint32_t)m->vertices.size(); for(int j=0;j<=b;j++)for(int i=0;i<=a;i++){ float th2=3.1416f*j/b,ph=6.2832f*i/a; V n{std::sin(th2)*std::cos(ph),std::cos(th2),std::sin(th2)*std::sin(ph)}; put(*m,shell(n,.80f),n,.125f,snow?.35f:.50f,snow?1.05f:.90f); } for(int j=0;j<b;j++)for(int i=0;i<a;i++){ uint32_t p=b0+j*(a+1)+i; for(uint32_t k:{p,p+1,p+a+2,p,p+a+2,p+a+1}) m->indices.push_back(k); } }
        for(int layer=0;layer<2;layer++){ const float k=layer?.97f:.86f; const int N=int((layer?250:170)*density); for(int i=0;i<N;i++){ float y=1-2*(i+.5f)/N,r=std::sqrt(1-y*y),a=i*2.39996f+layer*1.3f; V n{r*std::cos(a),y,r*std::sin(a)};  V p=shell(n,k*(1+.045f*std::sin(a*4+y*5)));
                V out=norm(V{n.x,n.y*.8f+.10f,n.z}+V{rnd(-.20f,.20f),rnd(-.16f,.16f),rnd(-.20f,.20f)}); // tips fan outwards from the crown centre like the painted leaves, hanging a little
                V tip=norm(V{n.x*.55f+rnd(-.6f,.6f),n.y*.55f-.28f+rnd(-.5f,.5f),n.z*.55f+rnd(-.6f,.6f)}); int var=int(rng()%3); if(n.y>.25f&&rng()%4==0)var=3; float sh=(layer?1.24f:.88f)*(.88f+.16f*(n.y*.5f+.5f)); float L=len0*rnd(.88f,1.12f); leaf(*m,p-tip*(L*.40f),tip,out,L,L*.70f,var,sh,&n); } }
        part(leafSheet(rs,"leaves",false),true);
        if(snow){ // snowballs like the painted ones: one big cap, then rings of overlapping balls that get smaller downwards; leaf tips stay visible under the lowest ring
            const float lo[3]={sr.lo[0]/sr.hi[0],sr.lo[1]/sr.hi[1],sr.lo[2]/sr.hi[2]}; auto ball=[&](V n,float k,float s){ V p=shell(n,k); size_t v0=m->vertices.size(); sphere(*m,p,s,.86f,.5f,.5f,14,9); // soft blue shade under each ball
                for(size_t q=v0;q<m->vertices.size();q++){ auto&v=m->vertices[q]; const float up=std::clamp((v.normal[1]*.62f+v.normal[2]*.38f)*.85f+.55f,0.f,1.f); V nn=norm(V{v.normal[0],v.normal[1],v.normal[2]}+n*.5f+V{0,.25f,0}); v.normal[0]=nn.x;v.normal[1]=nn.y;v.normal[2]=nn.z; for(int c2=0;c2<3;c2++){ const float d=std::min(lo[c2],.92f)*(.66f+.05f*c2); v.color[c2]=d+(1.06f-d)*up; } } };
            ball({0,1,0},.78f,R*.39f); struct Ring{float y;int n;float s,k;}; const Ring rg[]={{.80f,6,.310f,.83f},{.44f,9,.290f,.85f},{.06f,11,.255f,.89f},{-.30f,12,.205f,.92f},{-.57f,9,.145f,.94f}};
            for(int l=0;l<5;l++) for(int i=0;i<rg[l].n;i++){ if(l==4&&rng()%100<22) continue; const float a=(i+.5f*(l&1)+rnd(-.16f,.16f))*6.2832f/rg[l].n+.35f*l,y=std::clamp(rg[l].y+rnd(-.07f,.07f),-1.f,1.f),q=std::sqrt(1-y*y); ball({q*std::cos(a),y,q*std::sin(a)},rg[l].k,R*rg[l].s*rnd(.88f,1.14f)); } }
    }
    if(snow){ auto t=std::make_shared<CapTexture>(); t->w=t->h=8; t->rgba.resize(64); for(auto&v:t->rgba) v=0xFF000000u|(uint32_t)sr.hi[0]|(uint32_t)sr.hi[1]<<8|(uint32_t)sr.hi[2]<<16; t->tag="snow"; t->hash=texHash(8,8,t->rgba.data()); part(t,false); }
    // local space = unit box of the ORIGINAL foliage polygons (see ProfileRuntime.h); x,z are relative to the model's own origin, the trunk reaches below y=0
    const float W=std::max(lb[3]-lb[0],lb[5]-lb[2]),H=lb[4]-lb[1];
    for(size_t i=0;i<m->vertices.size();i++){ auto&v=m->vertices[i]; const bool crown=i>=trunkEnd&&style=="broadleaf"; const float z=v.pos[2]+(crown?boxz:(style=="broadleaf"?bz+.12f*th+(lean-.12f)*(v.pos[1]-tb[1]):bz+.6f*lean*std::max(0.f,v.pos[1]-tb[1]))); v.pos[0]/=W; v.pos[1]=(v.pos[1]-lb[1])/H; v.pos[2]=z/W; V n=norm({v.normal[0]*W,v.normal[1]*H,v.normal[2]*W}); v.normal[0]=n.x;v.normal[1]=n.y;v.normal[2]=n.z; }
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
