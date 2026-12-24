// CPU side of the optional ray tracing: picks the ray geometry out of a RenderScene and keeps a BVH over it. No GL, no Qt. OWNER: fx.
#pragma once
#include "shared/RenderScene.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <vector>
namespace duo::rt {
inline Vec3 vadd(Vec3 a,Vec3 b){return{a.x+b.x,a.y+b.y,a.z+b.z};} inline Vec3 vsub(Vec3 a,Vec3 b){return{a.x-b.x,a.y-b.y,a.z-b.z};} inline Vec3 vmul(Vec3 a,float s){return{a.x*s,a.y*s,a.z*s};}
inline float vdot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;} inline Vec3 vcross(Vec3 a,Vec3 b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline uint64_t hmix(uint64_t h,uint64_t v){h^=v+0x9e3779b97f4a7c15ull+(h<<6)+(h>>2);h*=0xff51afd7ed558ccdull;return h^(h>>32);}
constexpr int kMaxSteps=128, kStack=32, kLeaf=4; constexpr size_t kMaxTris=60000;
// GPU layouts (std430, vec4 aligned)
struct Tri { Vec3 v0; uint32_t mat; Vec3 e1; uint32_t obj; Vec3 e2; uint32_t pad=0; };          // mat: bits 0..15 material, 16..19 repeat/flip, 20 cut-out, 21 simplified model
struct Att { float uv[6]; uint32_t col[3]; uint32_t pad[3]{}; };
struct Node { float lo0[3]; int c0; float hi0[3]; int c1; float lo1[3]; int p0=0; float hi1[3]; int p1=0; }; // child >=0: node, <0: ~(first<<3|count)
struct Mat { uint32_t offset=0,size=0,avg=0xFFFFFFFFu,pad=0; };                                 // size = w | h<<16, 0 = only the average colour
static_assert(sizeof(Tri)==48&&sizeof(Att)==48&&sizeof(Node)==64&&sizeof(Mat)==16);
struct Hit { float t; int tri; float u,v; int steps; };

// Moller-Trumbore, both sides
inline bool triHit(const Tri& T,Vec3 o,Vec3 d,float tmax,float& t,float& u,float& v){ Vec3 p=vcross(d,T.e2); float det=vdot(T.e1,p); if(std::fabs(det)<1e-12f)return false; float i=1/det; Vec3 s=vsub(o,T.v0); u=vdot(s,p)*i; if(u<0||u>1)return false; Vec3 q=vcross(s,T.e1); v=vdot(d,q)*i; if(v<0||u+v>1)return false; t=vdot(T.e2,q)*i; return t>0&&t<tmax; }

class Bvh {
public:
    std::vector<Node> nodes; std::vector<uint32_t> order; int depth=0;       // order[i] = source triangle at place i of the leaves
    // Splits by position (binned SAH); the boxes themselves come from refit().
    void build(const std::vector<Tri>& T){ const int n=int(T.size()); order.resize(n); nodes.clear(); depth=0; cen.resize(n); lo.resize(n); hi.resize(n);
        for(int i=0;i<n;i++){ order[i]=i; box(T[i],lo[i],hi[i]); cen[i]=vmul(vadd(lo[i],hi[i]),.5f); }
        nodes.reserve(n/2+2); if(n<=kLeaf){ Node N; N.c0=leaf(0,n); N.c1=leaf(0,0); nodes.push_back(N); return; } split(0,n,0); }
    void refit(const std::vector<Tri>& placed){ for(int i=int(nodes.size())-1;i>=0;i--){ Node& N=nodes[i]; bounds(placed,N.c0,N.lo0,N.hi0); bounds(placed,N.c1,N.lo1,N.hi1); } }
    Hit trace(const std::vector<Tri>& placed,Vec3 o,Vec3 d,float tmax,bool any) const { Hit h{tmax,-1,0,0,0}; if(nodes.empty())return h; auto inv=[](float x){return 1.f/(std::fabs(x)>1e-9f?x:(x<0?-1e-9f:1e-9f));}; const float I[3]={inv(d.x),inv(d.y),inv(d.z)},O[3]={o.x,o.y,o.z};
        auto slab=[&](const float*a,const float*b){ float t0=0,t1=h.t; for(int k=0;k<3;k++){ float x=(a[k]-O[k])*I[k],y=(b[k]-O[k])*I[k]; t0=std::max(t0,std::min(x,y)); t1=std::min(t1,std::max(x,y)); } return t0<=t1?t0:-1.f; };
        int st[kStack],sp=0,cur=0; for(int s=0;s<kMaxSteps;s++){ h.steps=s+1; if(cur<0){ const int r=~cur,f=r>>3,c=r&7; for(int i=f;i<f+c;i++){ float t,u,v; if(triHit(placed[i],o,d,h.t,t,u,v)){ h.t=t;h.tri=i;h.u=u;h.v=v; if(any)return h; } } if(!sp)return h; cur=st[--sp]; continue; }
            const Node& N=nodes[cur]; float a=slab(N.lo0,N.hi0),b=slab(N.lo1,N.hi1); if(a>=0&&b>=0){ const bool sw=b<a; st[sp++]=sw?N.c0:N.c1; cur=sw?N.c1:N.c0; } else if(a>=0)cur=N.c0; else if(b>=0)cur=N.c1; else { if(!sp)return h; cur=st[--sp]; } }
        h.steps=kMaxSteps+1; return h; }
private:
    std::vector<Vec3> cen,lo,hi;
    static int leaf(int f,int c){ return ~(f<<3|c); }
    static void box(const Tri& T,Vec3& a,Vec3& b){ Vec3 p=vadd(T.v0,T.e1),q=vadd(T.v0,T.e2); a={std::min({T.v0.x,p.x,q.x}),std::min({T.v0.y,p.y,q.y}),std::min({T.v0.z,p.z,q.z})}; b={std::max({T.v0.x,p.x,q.x}),std::max({T.v0.y,p.y,q.y}),std::max({T.v0.z,p.z,q.z})}; }
    void bounds(const std::vector<Tri>& P,int c,float* a,float* b) const { for(int k=0;k<3;k++){a[k]=1e30f;b[k]=-1e30f;} if(c>=0){ const Node& N=nodes[c]; for(int k=0;k<3;k++){a[k]=std::min(N.lo0[k],N.lo1[k]);b[k]=std::max(N.hi0[k],N.hi1[k]);} return; }
        const int r=~c,f=r>>3,n=r&7; for(int i=f;i<f+n;i++){ Vec3 x,y; box(P[i],x,y); const float l[3]={x.x,x.y,x.z},h[3]={y.x,y.y,y.z}; for(int k=0;k<3;k++){ const float e=2e-6f*std::max(std::fabs(l[k]),std::fabs(h[k]))+1e-6f; a[k]=std::min(a[k],l[k]-e);b[k]=std::max(b[k],h[k]+e);} } }
    static float area(Vec3 a,Vec3 b){ Vec3 d=vsub(b,a); return d.x<0?0:d.x*d.y+d.y*d.z+d.z*d.x; }
    static Vec3 mn(Vec3 a,Vec3 b){return{std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)};} static Vec3 mx(Vec3 a,Vec3 b){return{std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)};}
    static float ax(Vec3 v,int k){ return k==0?v.x:k==1?v.y:v.z; }
    int split(int f,int n,int d){ depth=std::max(depth,d); if(n<=kLeaf)return leaf(f,n); const int me=int(nodes.size()); nodes.emplace_back(); Vec3 a{1e30f,1e30f,1e30f},b{-1e30f,-1e30f,-1e30f}; for(int i=f;i<f+n;i++){a=mn(a,cen[order[i]]);b=mx(b,cen[order[i]]);}
        int m=0; constexpr int B=10; if(d<14){ float best=1e38f; int bk=-1,bs=0; for(int k=0;k<3;k++){ const float l=ax(a,k),w=ax(b,k)-l; if(w<1e-9f)continue; const float sc=B*.9999f/w; int c[B]{}; Vec3 L[B],H[B]; for(int q=0;q<B;q++){L[q]={1e30f,1e30f,1e30f};H[q]={-1e30f,-1e30f,-1e30f};}
                for(int i=f;i<f+n;i++){ const uint32_t p=order[i]; const int q=std::clamp(int((ax(cen[p],k)-l)*sc),0,B-1); c[q]++; L[q]=mn(L[q],lo[p]); H[q]=mx(H[q],hi[p]); }
                float R[B]; { Vec3 x{1e30f,1e30f,1e30f},y{-1e30f,-1e30f,-1e30f}; int s=0; for(int q=B-1;q>0;q--){ x=mn(x,L[q]);y=mx(y,H[q]);s+=c[q];R[q]=area(x,y)*s; } } Vec3 x{1e30f,1e30f,1e30f},y{-1e30f,-1e30f,-1e30f}; int s=0; for(int q=0;q<B-1;q++){ x=mn(x,L[q]);y=mx(y,H[q]);s+=c[q]; if(!s||s==n)continue; const float v=area(x,y)*s+R[q+1]; if(v<best){best=v;bk=k;bs=q;} } }
            if(bk>=0){ const float l=ax(a,bk),sc=B*.9999f/(ax(b,bk)-l); auto it=std::partition(order.begin()+f,order.begin()+f+n,[&](uint32_t p){return std::clamp(int((ax(cen[p],bk)-l)*sc),0,B-1)<=bs;}); m=int(it-order.begin())-f; } }
        if(m<=0||m>=n){ Vec3 e=vsub(b,a); const int k=e.x>=e.y&&e.x>=e.z?0:e.y>=e.z?1:2; m=n/2; std::nth_element(order.begin()+f,order.begin()+f+m,order.begin()+f+n,[&](uint32_t p,uint32_t q){return ax(cen[p],k)<ax(cen[q],k);}); } // deep or equal: halves, so the depth stays below kStack
        const int l=split(f,m,d+1),r=split(f+m,n-m,d+1); nodes[me].c0=l; nodes[me].c1=r; return me; }
};

class Geometry {
public:
    std::vector<Tri> tris,placed; std::vector<Att> atts,placedAtt; std::vector<Mat> mats; std::vector<uint32_t> texels; Bvh bvh; // placed = in leaf order, what the shader reads
    size_t texUploaded=0,source=0; bool rebuilt=false; int age=0,simplified=0;
    static bool wanted(const RDraw& d){ return d.indexCount>=3&&!(d.flags&(RD_Ortho|RD_Sky|RD_ShadowMask|RD_Shadow|RD_Wireframe))&&(!(d.flags&RD_Translucent)||(d.flags&RD_TransDepthWrite)||(d.attr>>16&31)>=28); }
    // Everything for one rendered instant. `unit` = about the size of a character.
    // The tree is only built again when draws come or go (or after a while); otherwise the same triangles have moved and the boxes follow them.
    void update(const RenderScene& s,float unit){ uint64_t k=1; for(auto& d:s.draws)if(wanted(d))k=hmix(k,uint64_t(d.indexCount)<<32|(d.flags&(RD_Replaced|RD_NoShadowCast))<<2|lod(s,d,unit)); const bool same=k==key&&age<90; age++; if((texels.size()>(7u<<19)||mats.size()>=60000||models.size()>4000)&&++full>600){ forget(); full=0; } /* a long session has filled the store: only what is on screen comes back */ extract(s,unit,same&&key); if(!same||!key||bvh.order.size()!=tris.size()){ bvh.build(tris); key=k; age=0; rebuilt=true; } else rebuilt=false;
        placed.resize(tris.size()); placedAtt.resize(tris.size()); for(size_t i=0;i<tris.size();i++){ placed[i]=tris[bvh.order[i]]; placedAtt[i]=atts[bvh.order[i]]; } bvh.refit(placed); }
    void forget(){ known.clear(); models.clear(); mats.clear(); texels.clear(); texels.shrink_to_fit(); texUploaded=0; key=0; }
    static uint32_t lod(const RenderScene& s,const RDraw& d,float unit){ return !(d.flags&RD_Replaced)||d.indexCount<=900?0u:-s.vertices[s.indices[d.firstIndex]].pos[2]>unit*13?2u:1u; }
    void extract(const RenderScene& s,float unit,bool same=false){ size_t patch=0; if(!same)curved.clear(); tris.clear(); atts.clear(); source=0; simplified=0; if(mats.empty())mats.push_back({}); const float big=unit*unit*3.f;
        for(auto& d:s.draws){ if(!wanted(d)||tris.size()>=kMaxTris)continue; const uint32_t*I=&s.indices[d.firstIndex]; const uint32_t n=d.indexCount/3*3; source+=n/3; const int cull=d.attr>>6&3; const bool rep=d.flags&RD_Replaced;
            uint32_t mat=material(d.texture); const bool cut=d.texture&&d.texture->hasAlpha; uint32_t w=mat|(d.texParam>>16&15)<<16|(cut?1u<<20:0u); if(d.flags&RD_NoShadowCast)w|=1u<<22; const uint32_t obj=d.objectId&0xFFFFFFu;
            auto put=[&](uint32_t a,uint32_t b,uint32_t c,uint32_t m){ const RVertex&A=s.vertices[a],&B=s.vertices[b],&C=s.vertices[c]; Vec3 p{A.pos[0],A.pos[1],A.pos[2]},q{B.pos[0],B.pos[1],B.pos[2]},r{C.pos[0],C.pos[1],C.pos[2]}; Vec3 e=vsub(q,p),f=vsub(r,p),N=vcross(e,f); const float ar=vdot(N,N);
                if(!rep&&(cull==1||cull==2)&&ar>big*big&&(vdot(N,p)<0)!=(cull==2))e=f={0,0,0}; // stays in the list, hits nothing: // a big wall the game hides from this side (the front of a room) does not block light either
                Att t; const RVertex* v[3]={&A,&B,&C}; for(int k=0;k<3;k++){ t.uv[k*2]=v[k]->uv[0]; t.uv[k*2+1]=v[k]->uv[1]; t.col[k]=pack(v[k]->color); } tris.push_back({p,m,e,obj,f}); atts.push_back(t); };
            if(rep&&n>900){ const Model& M=model(s,I,n,lod(s,d,unit)==2?5.f:8.f); for(size_t i=0;i+2<M.keep.size();i+=3)put(I[M.keep[i]],I[M.keep[i+1]],I[M.keep[i+2]],(w&~(1u<<20))|1u<<21); simplified+=int(M.keep.size()/3); continue; }
            if(rep){ for(uint32_t i=0;i<n;i+=3)put(I[i],I[i+1],I[i+2],w); continue; }
            // The added detail comes in fixed patterns (Tessellator::run): take the original triangle back, or four when it is curved.
            for(uint32_t i=0;i<n;){ const uint32_t b=I[i]; const uint32_t g=I[i+1]==b+1?I[i+2]-b:0; const int k=g==5&&i+48<=n&&I[i+47]==b+14?4:g==3&&i+12<=n&&I[i+11]==b+5?2:0;
                if(k){ const uint32_t row1=k==4?9u:3u; /* point (0, k/2) */ const uint32_t c0=b,c1=b+k,c2=b+(k==4?14:5),m01=b+k/2,m02=b+row1,m12=b+(k==4?11:4); if(patch>=curved.size())curved.push_back(!(flat(s,c0,c1,m01)&&flat(s,c0,c2,m02)&&flat(s,c1,c2,m12))); if(!curved[patch++])put(c0,c1,c2,w); else { put(c0,m01,m02,w);put(m01,c1,m12,w);put(m02,m12,c2,w);put(m01,m12,m02,w); } i+=k==4?48:12; }
                else { put(b,I[i+1],I[i+2],w); i+=3; } } } }
private:
    struct Model{ std::vector<uint32_t> keep; }; std::unordered_map<uint64_t,Model> models; std::unordered_map<uint64_t,uint32_t> known; uint64_t key=0; int full=0; std::vector<uint8_t> curved; // per patch: four triangles instead of one
    static uint32_t pack(const float* c){ uint32_t r=0; for(int k=0;k<3;k++)r|=uint32_t(std::clamp(c[k],0.f,1.f)*255.f+.5f)<<(8*k); return r|0xFF000000u; }
    static bool flat(const RenderScene& s,uint32_t a,uint32_t b,uint32_t m){ const float*A=s.vertices[a].pos,*B=s.vertices[b].pos,*M=s.vertices[m].pos; float e=0,l=0; for(int k=0;k<3;k++){ float x=(A[k]+B[k])*.5f-M[k],y=A[k]-B[k]; e+=x*x;l+=y*y; } return e<l*.0004f; }
    // Small copy of a texture (at most 128 texels wide) for cut-outs and bounced colour
    uint32_t material(const TexPtr& t){ if(!t||t->rgba.empty())return 0; auto [it,isNew]=known.try_emplace(t->hash,0u); if(!isNew)return it->second; if(mats.size()>=65535)return 0; int w=t->w,h=t->h,q=1; while(w/q>128||h/q>128)q*=2; w=std::max(1,w/q);h=std::max(1,h/q); Mat m; double c[4]={0,0,0,0};
        const bool room=texels.size()+size_t(w)*h<=(4u<<20); if(room){ m.offset=uint32_t(texels.size()); m.size=uint32_t(w)|uint32_t(h)<<16; } for(int y=0;y<h;y++)for(int x=0;x<w;x++){ const uint32_t p=t->rgba[size_t(std::min(y*q,t->h-1))*t->w+std::min(x*q,t->w-1)]; const double a=(p>>24)/255.; for(int k=0;k<3;k++)c[k]+=(p>>(8*k)&255)*a; c[3]+=a; if(room)texels.push_back(p); }
        m.avg=0xFF000000u; for(int k=0;k<3;k++)m.avg|=uint32_t(std::clamp(c[3]>0?c[k]/c[3]:0.,0.,255.))<<(8*k); mats.push_back(m); return it->second=uint32_t(mats.size()-1); }
    // Low-detail version of a dense replacement model: corners in the same cell become one real corner of the model, so the result is made of
    // places in its index list and moves exactly with it.
    const Model& model(const RenderScene& s,const uint32_t* I,uint32_t n,float grid){ uint64_t h=hmix(n,uint64_t(grid)); const uint32_t st=std::max(1u,n/24); for(uint32_t i=0;i<n;i+=st){ h=hmix(h,I[i]-I[0]); uint32_t u; std::memcpy(&u,s.vertices[I[i]].uv,4); h=hmix(h,u); } auto [it,isNew]=models.try_emplace(h); Model& M=it->second; if(!isNew)return M;
        Vec3 a{1e30f,1e30f,1e30f},b{-1e30f,-1e30f,-1e30f}; auto P=[&](uint32_t k){const float*p=s.vertices[I[k]].pos;return Vec3{p[0],p[1],p[2]};}; for(uint32_t k=0;k<n;k++){ Vec3 p=P(k); a={std::min(a.x,p.x),std::min(a.y,p.y),std::min(a.z,p.z)};b={std::max(b.x,p.x),std::max(b.y,p.y),std::max(b.z,p.z)}; } const Vec3 e=vsub(b,a); const float c=std::max({e.x,e.y,e.z,1e-6f})/grid;
        struct Cell{ Vec3 sum{0,0,0}; int n=0; uint32_t best=0; float bd=1e30f; }; std::unordered_map<uint32_t,Cell> cells; auto id=[&](Vec3 p){ return uint32_t((p.x-a.x)/c)|uint32_t((p.y-a.y)/c)<<8|uint32_t((p.z-a.z)/c)<<16; }; for(uint32_t k=0;k<n;k++){ Vec3 p=P(k); auto& q=cells[id(p)]; q.sum=vadd(q.sum,p); q.n++; } for(uint32_t k=0;k<n;k++){ Vec3 p=P(k); auto& q=cells[id(p)]; Vec3 v=vsub(p,vmul(q.sum,1.f/q.n)); const float l=vdot(v,v); if(l<q.bd){q.bd=l;q.best=k;} }
        std::unordered_map<uint64_t,bool> seen; for(uint32_t k=0;k<n;k+=3){ uint32_t v[3]={cells[id(P(k))].best,cells[id(P(k+1))].best,cells[id(P(k+2))].best}; if(v[0]==v[1]||v[1]==v[2]||v[0]==v[2])continue; uint32_t o[3]={v[0],v[1],v[2]}; std::sort(o,o+3); if(!seen.try_emplace(hmix(hmix(o[0],o[1]),o[2]),true).second)continue; M.keep.insert(M.keep.end(),v,v+3); } return M; }
};
}
