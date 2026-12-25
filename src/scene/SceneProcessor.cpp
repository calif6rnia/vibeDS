#include "scene/SceneProcessor.h"
#include "scene/Replacement.h"
#include "scene/SceneMath.h"
#include "scene/Tessellate.h"
#include "profile/ProfileRuntime.h"
#include "profile/MeshLibrary.h"
#include <chrono>
#include <map>
#include <numeric>
#include <unordered_map>
namespace duo {
using namespace sm;
namespace {
struct Obj {
    uint32_t firstPoly=0, polyCount=0, vtx0=0, vtxCount=0;   // vtx0: offset in the analysis-wide vertex list
    int tex=-1; bool ortho=false, rigid=true; uint64_t matHash=0;
    uint64_t kModel=0,kTopo=0,kLoose=0; std::vector<int> mats; // local matrix places -> scene matrix index
    V3 lo,hi,c,mc; float radius=0,minDist=1e30f; uint32_t id=0; V3 vel; bool hasVel=false;
};
struct Analysis {
    std::shared_ptr<const CapScene> scene; uint64_t gen=0; bool ids=false;
    std::vector<M4> pos; std::vector<int> projOf; std::vector<M4> proj; std::vector<bool> ortho; // per CapMatrix, view part folded in
    std::vector<V3> view; std::vector<uint8_t> slot;          // per scene vertex: view position, local matrix slot
    std::vector<Obj> objs; float span=1; V3 up{0,1,0};
};
using AnPtr=std::shared_ptr<Analysis>;
bool isTranslucent(const CapPolygon& p){ int a=(p.attr>>16)&31, f=(p.texParam>>26)&7, m=(p.attr>>4)&3; return (a>0&&a<31)||((f==1||f==6)&&p.texture>=0&&m!=1)||m==3; }
AnPtr analyze(const std::shared_ptr<const CapScene>& s,uint64_t gen){
    auto A=std::make_shared<Analysis>(); A->scene=s; A->gen=gen; auto& S=*s; size_t nm=S.matrices.size();
    A->pos.resize(nm); A->projOf.resize(nm); std::vector<uint64_t> mh(nm); std::unordered_map<uint64_t,int> pm; std::vector<M4> camOf; std::vector<bool> hasCam;
    for(size_t i=0;i<nm;i++){ auto& M=S.matrices[i]; uint64_t h=hashBytes(M.proj,64); auto it=pm.find(h);
        if(it==pm.end()){ M4 P=fromFixed(M.proj),V; bool cam=false; auto p=P.m; bool ort=std::fabs(p[3])<1e-3&&std::fabs(p[7])<1e-3&&std::fabs(p[11])<1e-3;
            if(!ort&&(std::fabs(p[3])>1e-3||std::fabs(p[7])>1e-3||std::fabs(p[15])>1e-3)){ // a camera is folded in the projection: take it out
                double w=std::sqrt(p[3]*p[3]+p[7]*p[7]+p[11]*p[11]); double z[3]={-p[3]/w,-p[7]/w,-p[11]/w},x[3]={p[0],p[4],p[8]};
                double d=x[0]*z[0]+x[1]*z[1]+x[2]*z[2]; for(int k=0;k<3;k++)x[k]-=d*z[k]; double l=std::sqrt(x[0]*x[0]+x[1]*x[1]+x[2]*x[2]);
                if(l>1e-6){ for(double&k:x)k/=l; double y[3]={z[1]*x[2]-z[2]*x[1],z[2]*x[0]-z[0]*x[2],z[0]*x[1]-z[1]*x[0]};
                    // eye: x=y=w=0 in clip space
                    M4 E; for(int r=0;r<3;r++){E.m[r*4]=p[r*4];E.m[r*4+1]=p[r*4+1];E.m[r*4+2]=p[r*4+3];} E.m[12]=p[12];E.m[13]=p[13];E.m[14]=p[15]; M4 I;
                    if(affInv(E,I)){ double e[3]={I.m[12],I.m[13],I.m[14]}; for(int r=0;r<3;r++){V.m[r*4]=x[r];V.m[r*4+1]=y[r];V.m[r*4+2]=z[r];}
                        for(int c=0;c<3;c++)V.m[12+c]=-(e[0]*V.m[c]+e[1]*V.m[4+c]+e[2]*V.m[8+c]); M4 iV; if(affInv(V,iV)){P=mul(iV,P);cam=true;} else V=M4{}; } } }
            it=pm.emplace(h,(int)A->proj.size()).first; A->proj.push_back(P); A->ortho.push_back(ort); camOf.push_back(V); hasCam.push_back(cam); }
        A->projOf[i]=it->second; A->pos[i]=fromFixed(M.pos); if(hasCam[it->second])A->pos[i]=mul(A->pos[i],camOf[it->second]); mh[i]=hashBytes(M.pos,64,h); }
    A->view.resize(S.vertices.size()); A->slot.assign(S.vertices.size(),0);
    for(size_t i=0;i<S.vertices.size();i++){auto&v=S.vertices[i]; if(v.matrix<nm)A->view[i]=xf(A->pos[v.matrix],{v.pos[0]/4096.f,v.pos[1]/4096.f,v.pos[2]/4096.f});}
    // objects: consecutive polygons with the same material and matrix (or the same BEGIN group / overlapping matrices for skinned strips)
    uint64_t lastState=0; std::vector<uint64_t> cur; uint32_t lastGroup=~0u;
    for(uint32_t i=0;i<S.polygons.size();i++){ auto& p=S.polygons[i]; if(p.count<3||p.firstVertex+p.count>S.vertices.size())continue;
        int m0=S.vertices[p.firstVertex].matrix; if(m0>=(int)nm)continue; uint64_t tex=p.texture>=0?S.textures[p.texture]->hash:0;
        uint64_t st=mix(mix(mix(p.attr,p.texParam),mix(tex,p.texture)),mix(hashBytes(p.viewport,8),A->projOf[m0]));
        bool join=!A->objs.empty()&&st==lastState&&A->objs.back().firstPoly+A->objs.back().polyCount==i;
        if(join&&p.group!=lastGroup){ bool sh=false; for(int k=0;k<p.count&&!sh;k++){uint64_t h=mh[S.vertices[p.firstVertex+k].matrix];for(uint64_t c:cur)sh|=c==h;} join=sh; }
        if(!join){ A->objs.emplace_back(); auto&o=A->objs.back(); o.firstPoly=i; o.tex=p.texture; o.ortho=A->ortho[A->projOf[m0]]; o.vtx0=p.firstVertex; o.matHash=mh[m0]; cur.clear(); }
        lastState=st; lastGroup=p.group; auto& o=A->objs.back(); o.polyCount++; o.vtxCount=p.firstVertex+p.count-o.vtx0;
        for(int k=0;k<p.count;k++){uint64_t h=mh[S.vertices[p.firstVertex+k].matrix]; size_t c=0; while(c<cur.size()&&cur[c]!=h)c++; if(c==cur.size()&&c<255){cur.push_back(h);o.mats.push_back(S.vertices[p.firstVertex+k].matrix);} A->slot[p.firstVertex+k]=(uint8_t)std::min<size_t>(c,254);} }
    std::vector<float> rs;
    for(auto& o:A->objs){ auto& p0=S.polygons[o.firstPoly]; uint64_t t=mix(o.vtxCount,o.polyCount); for(uint32_t i=0;i<o.polyCount;i++)t=mix(t,S.polygons[o.firstPoly+i].count|S.polygons[o.firstPoly+i].mode<<4);
        t=mix(t,o.mats.size()*2+o.ortho); o.kLoose=mix(t,p0.attr&0x3f0000f0); o.kTopo=mix(o.kLoose,o.tex>=0?S.textures[o.tex]->hash:1); uint64_t h=o.kTopo;
        o.lo={1e30f,1e30f,1e30f};o.hi={-1e30f,-1e30f,-1e30f}; V3 mc;
        for(uint32_t i=0;i<o.vtxCount;i++){auto&v=S.vertices[o.vtx0+i]; h=mix(h,uint64_t(uint16_t(v.pos[0]))|uint64_t(uint16_t(v.pos[1]))<<16|uint64_t(uint16_t(v.pos[2]))<<32|uint64_t(A->slot[o.vtx0+i])<<48);
            V3 q=A->view[o.vtx0+i]; o.lo={std::min(o.lo.x,q.x),std::min(o.lo.y,q.y),std::min(o.lo.z,q.z)};o.hi={std::max(o.hi.x,q.x),std::max(o.hi.y,q.y),std::max(o.hi.z,q.z)}; o.c+=q; mc+=V3{v.pos[0]/4096.f,v.pos[1]/4096.f,v.pos[2]/4096.f}; o.minDist=std::min(o.minDist,len(q));}
        o.kModel=h; o.c=o.c*(1.f/o.vtxCount); o.mc=mc*(1.f/o.vtxCount); o.radius=len(o.hi-o.lo)*0.5f; if(!o.ortho)rs.push_back(len(o.c)); }
    if(!rs.empty()){std::nth_element(rs.begin(),rs.begin()+rs.size()/2,rs.end());A->span=std::max(1e-3f,rs[rs.size()/2]);}
    return A;
}
struct Track { AnPtr P,C; std::vector<int> match; std::vector<uint8_t> lerpable; std::vector<int> gone; M4 D; bool cut=false; int matched=0; float share=0,steady=0; bool world=false; };
}
struct SceneProcessor::Impl {
    RenderScene out; SceneStats st; Tessellator tess; uint32_t nextId=1; std::vector<AnPtr> cache; std::shared_ptr<Track> track;
    struct Hist{ std::vector<V3> p; uint64_t stamp; }; std::unordered_map<uint32_t,Hist> hist; uint64_t stamp=0,lastPrevId=0,lastCurId=0,lastGen=~0ull; float lastT=1; M4 lastG; // lastG: cur camera frame -> camera frame at lastT
    struct Inst{const SolidMesh* solid;const ReplacementMesh* mesh;uint32_t item;V3 o,x,y,z;V3 dprev;float uv0[2],duvx[2],duvy[2];float col[4],dusk=0,fruit=0;uint32_t poly=0;}; struct Slot{size_t v,i;};
    std::vector<Inst> insts,oldInsts; std::vector<Slot> places,oldPlaces; bool oldStill=false; // models written last time: what did not change stays in the buffers
    void forgetModels(){oldInsts.clear();oldPlaces.clear();} bool fullTrees=false;
    std::unordered_map<uint64_t,SolidMeshPtr> solids; std::vector<V3> canon;
    std::shared_ptr<const CapScene> repPrev,repCur; const void* repProf=nullptr; float repT=-1; uint64_t repSet=0; bool repStill=false; int pending=0;
    // How far a scene is into the night, from the colour the game clears its sky with (the same rule as PostPipeline's time of day): 0 day and rooms, 1 night, a little in the evening.
    static float duskAmount(uint32_t c){ const float r=(c&31)/31.f,g=(c>>5&31)/31.f,b=(c>>10&31)/31.f,l=.299f*r+.587f*g+.114f*b; auto st=[](float a,float e,float x){x=std::clamp((x-a)/(e-a),0.f,1.f);return x*x*(3-2*x);}; const float bright=st(.24f,.42f,l),warm=st(.02f,.30f,r-b),room=1-st(.0f,.05f,std::max({r,g,b})); return std::clamp(1-bright*(1-warm)-bright*warm*.7f-room,0.f,1.f); }
    // Fruit in a dark crown: the painted colour steps run into each other over some texels and the highlight is held back, so the picture takes the light of the scene. level 1..4
    std::unordered_map<uint64_t,TexPtr> softTex;
    TexPtr softFruit(const TexPtr& t,int level){ if(!t||level<=0||t->w<8||t->h<8||t->w>128||t->h>128||(int)t->rgba.size()<t->w*t->h)return t; auto&r=softTex[mix(t->hash,0x5f17+level)]; if(r)return r; const int S=4,w=t->w,h=t->h; const float k=level/4.f; auto o=std::make_shared<CapTexture>(); o->w=w*S;o->h=h*S;o->hasAlpha=t->hasAlpha;o->tag="fruit";o->rgba.resize(size_t(w*h)*S*S);
        float body[3]={1,1,1}; const auto pale=[](uint32_t q){ const float r=q&255,g=q>>8&255,b=q>>16&255,hi=std::max({r,g,b,1.f}); return std::clamp((std::min({r,g,b})/hi-.50f)/.15f,0.f,1.f)*std::clamp((hi-150)/40,0.f,1.f); }; { std::unordered_map<uint32_t,int> n; int m=0; for(uint32_t q:t->rgba)if((q>>24)>127&&pale(q)<.5f){ const int c=++n[q]; if(c>m){m=c;for(int e=0;e<3;e++)body[e]=std::max(1.f,float(q>>(8*e)&255));} } } /* the colour most of the fruit has */ /* a white painted highlight would turn grey in the shade: it takes the colour of the fruit */
        const float sc=.45f+.75f*k,sa=.55f; auto rf=[](int i,int n){return i<0?-1-i:i>=n?2*n-1-i:i;};
        for(int y=0;y<h*S;y++)for(int x=0;x<w*S;x++){ const float fx=(x+.5f)/S,fy=(y+.5f)/S; float c[3]={0,0,0},wc=1e-6f,a=0,wa=1e-6f; for(int j=-4;j<=4;j++)for(int i=-4;i<=4;i++){ const int X=int(fx)+i,Y=int(fy)+j; const float dx=X+.5f-fx,dy=Y+.5f-fy,d2=dx*dx+dy*dy; const uint32_t q=t->rgba[size_t(rf(Y,h))*w+rf(X,w)]; const float al=(q>>24)/255.f,g=std::exp(-d2/(2*sa*sa)),b=std::exp(-d2/(2*sc*sc))*al; a+=al*g;wa+=g; const float R=std::max<float>(q&255,1),df=std::max(std::fabs((q>>8&255)/R-body[1]/body[0]),std::fabs((q>>16&255)/R-body[2]/body[0])),pq=pale(q),pl=std::max(pq,.42f*std::clamp(2.2f-df/.12f,0.f,1.f))*k; /* most of the painted shade goes: the light of the scene shapes the fruit */ for(int e=0;e<3;e++){const float v=float(q>>(8*e)&255);c[e]+=b*(v+(body[e]+(255-body[e])*.32f*pq-v)*pl);}wc+=b; }
            for(float&e:c)e/=wc; { const float gr=c[1]/std::max(c[0],1.f); c[1]*=1-.24f*k*std::clamp((gr-.45f)/.1f,0.f,1.f)*std::clamp((.98f-gr)/.2f,0.f,1.f); } /* at night oranges lean to red like the leaves, dark yellow would look olive */ const float l=.2126f*c[0]+.7152f*c[1]+.0722f*c[2],lim=135; if(l>lim){const float s=1+((lim+(l-lim)*.35f)/l-1)*k;for(float&e:c)e*=s;} uint32_t p=a/wa>=.5f?0xFF000000u:0; for(int e=0;e<3;e++)p|=uint32_t(std::clamp(c[e]+.5f,0.f,255.f))<<(8*e); o->rgba[size_t(y)*w*S+x]=p; }
        o->hash=mix(hashBytes(o->rgba.data(),o->rgba.size()*4,1),2); return r=o; }
    std::unique_ptr<WorkPool> pool; struct Fit{float x=1,y=1,z=1;MeshPtr lod[3];}; std::unordered_map<const ReplacementMesh*,Fit> fits; const void* fitProf=nullptr;
    // Fewer, larger leaves for small and off-screen trees. Every leaf is one connected patch of a double-sided part.
    static MeshPtr thin(const ReplacementMesh& m,int keep,float cell){ auto o=std::make_shared<ReplacementMesh>(); o->id=m.id; for(int k=0;k<3;k++)o->scale[k]=m.scale[k]; std::vector<int> par(m.vertices.size()),map(m.vertices.size(),-1); std::iota(par.begin(),par.end(),0); auto root=[&](int i){while(par[i]!=i)i=par[i]=par[par[i]];return i;};
        for(size_t i=0;i+2<m.indices.size();i+=3)for(int k=1;k<3;k++)par[root(m.indices[i+k])]=root(m.indices[i]);
        struct Leaf{V3 c;int n=0,ord=-1;}; std::vector<Leaf> cs(m.vertices.size()); for(size_t i=0;i<m.vertices.size();i++){auto&c=cs[root(i)];c.c+=V3{m.vertices[i].pos[0],m.vertices[i].pos[1],m.vertices[i].pos[2]};c.n++;} const float grow=keep>1?std::sqrt((float)keep)*0.95f:1.f; std::map<std::array<int,5>,int> grid;
        for(auto&p:m.parts){ auto q=p; q.firstIndex=o->indices.size(); int ord=0; for(uint32_t i=0;i<p.indexCount;i+=3){int rt=root(m.indices[p.firstIndex+i]);auto&c=cs[rt];if(c.ord<0)c.ord=ord++; const bool leaf=p.doubleSided&&c.n<=16; if(leaf&&c.ord%keep)continue; if(!p.doubleSided){ // closed trunk: join vertices of one small cell
                int id[3];for(int k=0;k<3;k++){auto&w=m.vertices[m.indices[p.firstIndex+i+k]];std::array<int,5> g{(int)std::floor(w.pos[0]/cell),(int)std::floor(w.pos[1]/cell),(int)std::floor(w.pos[2]/cell),(int)std::floor(w.uv[0]*4),(int)std::floor(w.uv[1]*4)};auto it=grid.find(g);if(it==grid.end()){it=grid.emplace(g,(int)o->vertices.size()).first;o->vertices.push_back(w);}id[k]=it->second;}
                if(id[0]!=id[1]&&id[1]!=id[2]&&id[0]!=id[2])for(int k:id)o->indices.push_back(k); continue; }
            for(int k=0;k<3;k++){int v=m.indices[p.firstIndex+i+k];if(map[v]<0){map[v]=o->vertices.size();auto w=m.vertices[v];if(leaf){V3 ce=c.c*(1.f/c.n);float*x=w.pos;x[0]=ce.x+(x[0]-ce.x)*grow;x[1]=ce.y+(x[1]-ce.y)*grow;x[2]=ce.z+(x[2]-ce.z)*grow;}o->vertices.push_back(w);}o->indices.push_back(map[v]);}} q.indexCount=o->indices.size()-q.firstIndex; if(q.indexCount)o->parts.push_back(q); }
        return o; }
    const ReplacementMesh* lod(const ReplacementMesh* m,int l){ if(l<=0||fullTrees)return m; /* 0 = full detail, for tests */ auto&f=fits[m]; auto&p=f.lod[l-1]; if(!p)p=thin(*m,l==1?1:l==2?2:4,l==1?0.03f:l==2?0.05f:0.09f); return p.get(); }
    // The canopy (double-sided parts) of a generated model fills the box of the original foliage and not more.
    Fit fit(const ReplacementMesh* m){ auto i=fits.find(m); if(i!=fits.end())return i->second; Fit f; float mx=0,my=0,mz=0; for(auto&p:m->parts)if(p.doubleSided)for(uint32_t k=0;k<p.indexCount;k++){auto&v=m->vertices[m->indices[p.firstIndex+k]].pos;mx=std::max(mx,std::fabs(v[0]));my=std::max(my,v[1]);mz=std::max(mz,std::fabs(v[2]));} if(mx>0.5f)f.x=0.5f/mx; if(my>1)f.y=1/my; if(mz>0.5f)f.z=0.5f/mz; return fits[m]=f; }
    struct Tmp{V3 pos,prev;float uv[2],col[4];}; std::vector<Tmp> tmp;

    AnPtr get(const std::shared_ptr<const CapScene>& s,uint64_t gen){ if(!s)return nullptr; for(auto&a:cache)if(a->scene==s||(a->scene->sceneId==s->sceneId&&a->gen==gen&&s->sceneId&&a->scene->vertices.size()==s->vertices.size()))return a; auto a=analyze(s,gen); cache.push_back(a); if(cache.size()>4)cache.erase(cache.begin()); return a; }
    std::shared_ptr<Track> match(const AnPtr& P,const AnPtr& C){
        if(track&&track->P==P&&track->C==C)return track;
        auto T=std::make_shared<Track>(); T->P=P;T->C=C; size_t n=C->objs.size(); T->match.assign(n,-1); T->lerpable.assign(n,0);
        if(P&&P!=C){ if(!P->ids){for(auto&o:P->objs)o.id=nextId++;P->ids=true;}
            std::vector<uint8_t> used(P->objs.size(),0); auto& M=T->match;
            auto buckets=[&](uint64_t Obj::*key){ std::unordered_map<uint64_t,std::pair<std::vector<int>,std::vector<int>>> b; for(size_t i=0;i<P->objs.size();i++)if(!used[i])b[P->objs[i].*key].first.push_back(i); for(size_t i=0;i<n;i++)if(M[i]<0)b[C->objs[i].*key].second.push_back(i); return b; };
            auto rel=[&](int i,int j,M4& D){ auto&a=P->objs[i];auto&b=C->objs[j]; M4 iv; if(a.mats.empty()||!affInv(P->pos[a.mats[0]],iv))return false; D=mul(iv,C->pos[b.mats[0]]); for(double v:D.m)if(!std::isfinite(v))return false; return true; };
            auto b=buckets(&Obj::kModel);
            // camera motion: the relative transform most of the uniquely identified geometry agrees on
            struct Cand{M4 D;float w;V3 c0,c1;float r;}; std::vector<Cand> cs;
            for(auto&[k,v]:b)if(v.first.size()==v.second.size()&&v.first.size()<=8)for(size_t k2=0;k2<v.first.size();k2++){int i=v.first[k2],j=v.second[k2];Cand c;if(!C->objs[j].ortho&&rel(i,j,c.D)){auto&o=C->objs[j];c.w=std::sqrt(float(o.vtxCount))*(0.2f+std::min(5.f,o.radius/C->span*4));c.c0=P->objs[i].c;c.c1=o.c;c.r=o.radius;cs.push_back(c);}}
            std::sort(cs.begin(),cs.end(),[](auto&a,auto&b){return a.w>b.w;}); float tot=0,best=0; for(auto&c:cs)tot+=c.w; int bi=-1;
            for(size_t i=0;i<cs.size()&&i<48;i++){ double fr[9]; double dt=det3(cs[i].D); if(!frame(cs[i].D,fr)||dt<0.97||dt>1.03)continue; float s=0; int sn=0; for(auto&c:cs){float e=len(xf(cs[i].D,c.c0)-c.c1);if(e<0.004f*(len(c.c1)+C->span*0.2f))s+=c.w,sn++;} if(s>best&&(sn>=3||(sn>=2&&cs.size()<6))){best=s;bi=i;} }
            if(bi>=0&&best>0.25f*tot)T->D=cs[bi].D;
            double fr[9]; float ang=0,mv=0; if(frame(T->D,fr))ang=angle(quat(fr),Q{}); mv=len(xf(T->D,{0,0,0}));
            auto cost=[&](int i,int j){ auto&a=P->objs[i];auto&o=C->objs[j]; V3 e=(o.ortho?a.c:xf(T->D,a.c)); float c0=len(e-o.c); if(a.hasVel)c0=std::min(c0*1.0f+0.25f*len(a.vel),len(e+a.vel-o.c)); return c0+0.3f*std::fabs(a.radius-o.radius)+1e-5f*std::fabs(float(i)-float(j)); };
            uint64_t Obj::* keys[3]={&Obj::kModel,&Obj::kTopo,&Obj::kLoose};
            for(int pass=0;pass<3;pass++){ if(pass)b=buckets(keys[pass]);
                for(auto&[k,v]:b){ auto&a=v.first;auto&c=v.second; if(a.empty()||c.empty())continue; bool od=C->objs[c[0]].ortho;
                    auto ok=[&](int i,int j){ float lim=pass==2?0.6f*C->objs[j].radius+0.02f*C->span:pass==1?2.5f*C->objs[j].radius+0.15f*C->span:4*C->objs[j].radius+0.35f*C->span; return od?cost(i,j)<(pass==2?0.05f:4*C->objs[j].radius+20):cost(i,j)<lim; };
                    struct E{float c;int i,j;}; std::vector<E> es; if(a.size()*c.size()>40000){ for(size_t q=0;q<std::min(a.size(),c.size());q++)es.push_back({cost(a[q],c[q]),a[q],c[q]}); }
                    else for(int i:a)for(int j:c)es.push_back({cost(i,j),i,j});
                    std::sort(es.begin(),es.end(),[](auto&x,auto&y){return x.c<y.c;}); std::vector<std::pair<int,int>> pr; for(auto&e:es)if(!used[e.i]&&M[e.j]<0&&ok(e.i,e.j)){used[e.i]=1;M[e.j]=e.i;pr.push_back({e.i,e.j});}
                    if(pr.size()>1&&pr.size()<=128)for(int it=0;it<4;it++){bool ch=false;for(size_t x=0;x<pr.size();x++)for(size_t y=x+1;y<pr.size();y++){float o0=cost(pr[x].first,pr[x].second)+cost(pr[y].first,pr[y].second),n0=cost(pr[y].first,pr[x].second)+cost(pr[x].first,pr[y].second);if(n0<o0*0.999f&&ok(pr[y].first,pr[x].second)&&ok(pr[x].first,pr[y].second)){std::swap(pr[x].first,pr[y].first);M[pr[x].second]=pr[x].first;M[pr[y].second]=pr[y].first;ch=true;}}if(!ch)break;}
                } }
            float tp=0,mp=0,sp=0; for(size_t j=0;j<n;j++){ auto&o=C->objs[j]; if(!o.ortho)tp+=o.polyCount; if(M[j]<0)continue; auto&a=P->objs[M[j]]; if(!o.ortho)mp+=o.polyCount; T->matched++; T->lerpable[j]=a.vtxCount==o.vtxCount&&a.mats.size()==o.mats.size();
                V3 e=o.ortho?a.c:xf(T->D,a.c); if(!o.ortho&&a.kModel==o.kModel&&len(o.c-e)<0.25f*o.radius+0.01f*C->span)sp+=o.polyCount; o.vel=o.c-e; o.hasVel=true; if(!C->ids)o.id=a.id; }
            T->share=tp>0?mp/tp:1; T->steady=tp>0?sp/tp:1; T->world=tp>0; T->cut=tp>0&&(T->share<0.3f||ang>0.7f||mv>1.2f*C->span+0.5f);
            if(T->cut){std::fill(T->lerpable.begin(),T->lerpable.end(),0);}
            for(size_t i=0;i<P->objs.size();i++)if(!used[i])T->gone.push_back(i);
        }
        if(!C->ids){for(auto&o:C->objs)if(!o.id)o.id=nextId++;C->ids=true;}
        // world up: the model Y axis most of the scene agrees on
        std::vector<std::pair<V3,float>> ups; for(auto&o:C->objs)if(!o.ortho&&!o.mats.empty()){auto&m=C->pos[o.mats[0]].m;V3 u=norm({(float)m[4],(float)m[5],(float)m[6]});if(u.y>0.1f)ups.push_back({u,std::min(o.radius,C->span)*o.polyCount});}
        float bw=0;V3 bu{0,1,0}; for(size_t i=0;i<ups.size()&&i<64;i++){float w=0;for(auto&u:ups)if(dot(u.first,ups[i].first)>0.9995f)w+=u.second;if(w>bw){bw=w;bu=ups[i].first;}} C->up=bu;
        return track=T;
    }
    const RenderScene& build(const PacketPtr&,const PacketPtr&,float,const Settings&,const ProfileRuntime*);
};
SceneProcessor::SceneProcessor():d(new Impl){} SceneProcessor::~SceneProcessor()=default;
void SceneProcessor::reset(){d->hist.clear();d->cache.clear();d->track.reset();d->repCur=nullptr;d->lastGen=~0ull;d->lastG=M4{};}
const SceneStats& SceneProcessor::stats() const{return d->st;}
const RenderScene& SceneProcessor::build(const PacketPtr& a,const PacketPtr& b,float t,const Settings& s,const ProfileRuntime* p){return d->build(a,b,t,s,p);}

const RenderScene& SceneProcessor::Impl::build(const PacketPtr& prev,const PacketPtr& cur,float t,const Settings& S,const ProfileRuntime* prof){
    auto T0=std::chrono::steady_clock::now();
    { // the display runs faster than the game: the same instant again costs nothing and has no motion
        float k[]={(float)S.gfx_smooth_amount,(float)S.gfx_subdiv,(float)S.gfx_smooth,(float)S.gfx_interp,(float)S.gfx_billboards,(float)S.gfx_replacements,prof?(float)prof->enabled:-1.f}; uint64_t h=hashBytes(k,sizeof k); h=mix(h,cur?cur->generation:0);
        auto ps=prev?prev->scene:nullptr,cs=cur?cur->scene:nullptr;
        if(cs&&cs==repCur&&(ps==repPrev||t==1)&&t==repT&&prof==repProf&&h==repSet&&!pending){ if(!repStill){for(auto&v:out.vertices)std::memcpy(v.prev,v.pos,12);repStill=true;oldStill=true;} st.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-T0).count(); return out; }
        repPrev=ps;repCur=cs;repT=t;repProf=prof;repSet=h;repStill=false;pending=0; }
    if(solids.size()>2000){solids.clear();forgetModels();}
    if(fitProf!=prof){fits.clear();fitProf=prof;forgetModels();} { const char* e=getenv("DUO_TREE_LOD"); fullTrees=e&&*e=='0'; }
    st={}; out.draws.clear();out.projections.clear();out.src.reset();out.trackedObjects=out.interpolatedObjects=0;out.cut=false;out.sceneId=0;
    if(!cur||!cur->scene){forgetModels();out.vertices.clear();out.indices.clear();return out;} if(prof&&!prof->enabled)prof=nullptr;
    if(cur->generation!=lastGen){ if(lastGen!=~0ull){hist.clear();cache.clear();track.reset();} lastGen=cur->generation; lastCurId=0; }
    AnPtr C=get(cur->scene,cur->generation),P=prev&&prev->generation==cur->generation&&prev->scene&&prev->scene!=cur->scene&&prev->scene->sceneId!=cur->scene->sceneId?get(prev->scene,prev->generation):nullptr;
    t=std::clamp(t,0.f,1.5f); /* above 1: the next scene is late, the motion goes on a little */ auto Tk=match(P,C); if(!P||!S.gfx_interp)t=1;
    st.paired=P&&Tk->world; st.cut=Tk->cut; st.objects=C->objs.size(); st.matched=Tk->matched; st.polyTracked=Tk->share; st.polySteady=Tk->steady; // before a cut replaces the pair
    out.cut=Tk->cut; if(Tk->cut){ if(t<0.5f){ auto keep=Tk; C=P; P=nullptr; Tk=std::make_shared<Track>(); Tk->C=C; Tk->match.assign(C->objs.size(),-1); Tk->lerpable.assign(C->objs.size(),0); Tk->cut=true; track=keep; } t=1; }
    const CapScene& Sc=*C->scene; out.src=C->scene; out.sceneId=Sc.sceneId; out.generation=cur->generation; out.t=t; stamp++;
    out.trackedObjects=Tk->matched; st.polys=Sc.polygons.size();
    // camera part of the motion: cam maps cur camera space -> camera space at t
    M4 cam; bool lerping=t!=1&&P; const float tc=std::min(t,1.f); if(lerping){M4 iD;if(affInv(Tk->D,iD))cam=mul(iD,interp(M4{},Tk->D,t,{}));}
    // from the space at t back to the space of the previously rendered instant, for things without history
    M4 back; { M4 ic; if(affInv(cam,ic)){ if(lastCurId==Sc.sceneId&&lastCurId)back=mul(ic,lastG); else if(P&&lastCurId==P->scene->sceneId){M4 iD;if(affInv(Tk->D,iD))back=mul(mul(ic,iD),lastG);} } if(Tk->cut)back=M4{}; }
    std::map<std::pair<int,int>,int> projIdx;
    struct Item{const Analysis* A;const Obj* o;const Obj* po;uint32_t base;int proj;}; std::vector<Item> items; size_t nv=0;
    for(size_t j=0;j<C->objs.size();j++){auto&o=C->objs[j];const Obj*po=Tk->match[j]>=0&&P?&P->objs[Tk->match[j]]:nullptr; if(t<0.5f&&!po&&P)continue; items.push_back({C.get(),&o,po&&Tk->lerpable[j]?po:nullptr,(uint32_t)nv,0});nv+=o.vtxCount;}
    if(lerping&&t<0.5f)for(int i:Tk->gone){auto&o=P->objs[i];items.push_back({P.get(),&o,nullptr,(uint32_t)nv,0});nv+=o.vtxCount;}
    if(tmp.size()<nv)tmp.resize(nv);
    std::vector<M4> ms; M4 goneCam; if(lerping)goneCam=interp(M4{},Tk->D,t,{});
    for(auto& it:items){ auto&o=*it.o; auto&A=*it.A; auto&Q=*A.scene; int pi=A.projOf[o.mats[0]]; bool gone=it.A!=C.get(); bool lp=lerping&&it.po;
        int pj=lp?P->projOf[it.po->mats[0]]:-1; auto key=std::make_pair(gone?~pi:pi,pj); auto f=projIdx.find(key);
        if(f==projIdx.end()){ Mat4 m; for(int k=0;k<16;k++)m.m[k]=float(lp&&P->ortho[pj]==A.ortho[pi]?P->proj[pj].m[k]+(A.proj[pi].m[k]-P->proj[pj].m[k])*t:A.proj[pi].m[k]); f=projIdx.emplace(key,(int)out.projections.size()).first; out.projections.push_back(m);} it.proj=f->second;
        ms.resize(o.mats.size()); bool snap=false;
        for(size_t k=0;k<ms.size();k++){ const M4& B=A.pos[o.mats[k]]; if(!lp){ms[k]=lerping&&!o.ortho?mul(B,gone?goneCam:cam):B;continue;}
            M4 A1=P->pos[it.po->mats[k]]; if(!o.ortho)A1=mul(A1,Tk->D); double e=0; for(int c=0;c<3;c++)e=std::max(e,std::fabs(A1.m[12+c]-B.m[12+c])); for(int r=0;r<3;r++)for(int c=0;c<3;c++)e=std::max(e,std::fabs(A1.m[r*4+c]-B.m[r*4+c])*std::max(0.25f,o.radius));
            M4 m=B; if(e>2e-5)/* also the slowest motion: a threshold here showed breathing and swaying at the game's own rate */m=interp(A1,B,t,len(o.mc)<3*o.radius+0.01f?V3{}:o.mc,&snap); ms[k]=o.ortho?m:mul(m,cam); }
        if(lp)st.interpolated++;
        int pa1=(Q.polygons[o.firstPoly].attr>>16)&31; float alpha=pa1?pa1/31.f:1.f; if(lp){int pa0=(P->scene->polygons[it.po->firstPoly].attr>>16)&31; if(pa0&&pa1)alpha=(pa0+(pa1-pa0)*tc)/31.f;}
        float tw=1,th=1; uint32_t tp=Q.polygons[o.firstPoly].texParam; if(o.tex>=0){tw=Q.textures[o.tex]->w;th=Q.textures[o.tex]->h;} float dim[2]={tw,th},shift[2]={0,0}; bool uvSnap[2]={false,false}; const bool newPic=lp&&o.tex>=0&&it.po->tex>=0&&Q.textures[o.tex]->hash!=P->scene->textures[it.po->tex]->hash;
        const CapVertex* v0=lp?&P->scene->vertices[it.po->vtx0]:nullptr; const CapVertex* v1=&Q.vertices[o.vtx0];
        if(lp)for(int k=0;k<2;k++){ double sum=0;for(uint32_t i=0;i<o.vtxCount;i++)sum+=v1[i].uv[k]-v0[i].uv[k]; sum/=16.0*o.vtxCount; bool rep=tp>>(16+k)&1,flip=tp>>(18+k)&1; double per=dim[k]*(flip?2:1); if(rep)shift[k]=float(std::round(sum/per)*per); double d=std::fabs(sum-shift[k]); if(d>dim[k]*0.26)uvSnap[k]=true;
            // The next picture of an animation, from the same sheet or mirrored: a jump by a good part of the shown piece. It is switched, not slid through the sheet.
            float a=1e9f,b=-1e9f,mx=0; for(uint32_t i=0;i<o.vtxCount;i++){const float u=v1[i].uv[k]/16.f;a=std::min(a,u);b=std::max(b,u);mx=std::max(mx,std::fabs(u-v0[i].uv[k]/16.f-shift[k]));} if(mx>0.2f*(b-a)+0.5f)uvSnap[k]=true; }
        if(uvSnap[0]||uvSnap[1]||newPic)uvSnap[0]=uvSnap[1]=true;
        auto h=hist.find(o.id); bool hh=h!=hist.end()&&h->second.stamp+1==stamp&&h->second.p.size()==o.vtxCount;
        for(uint32_t i=0;i<o.vtxCount;i++){ auto&q=tmp[it.base+i]; auto&v=v1[i]; int sl=A.slot[o.vtx0+i]; V3 mp{v.pos[0]/4096.f,v.pos[1]/4096.f,v.pos[2]/4096.f};
            if(lp&&!snap&&(v0[i].pos[0]!=v.pos[0]||v0[i].pos[1]!=v.pos[1]||v0[i].pos[2]!=v.pos[2]))mp=lerp({v0[i].pos[0]/4096.f,v0[i].pos[1]/4096.f,v0[i].pos[2]/4096.f},mp,t);
            q.pos=sl<(int)ms.size()?(lerping?xf(ms[sl],mp):A.view[o.vtx0+i]):A.view[o.vtx0+i];
            for(int k=0;k<2;k++){float u=v.uv[k]/16.f;if(lp){float u0=v0[i].uv[k]/16.f+shift[k];u=uvSnap[k]?(t<0.5f&&!newPic?u0-shift[k]:u):u0+(u-u0)*t;}q.uv[k]=u/dim[k];}
            for(int k=0;k<3;k++)q.col[k]=(lp?v0[i].color[k]+(v.color[k]-v0[i].color[k])*tc:v.color[k])/31.f; q.col[3]=alpha;
            q.prev=hh?h->second.p[i]:o.ortho?q.pos:xf(back,q.pos); }
        auto&H=h!=hist.end()?h->second:hist[o.id]; H.stamp=stamp; H.p.resize(o.vtxCount); for(uint32_t i=0;i<o.vtxCount;i++)H.p[i]=tmp[it.base+i].pos;
    }
    if((stamp&63)==0)for(auto i=hist.begin();i!=hist.end();)i=i->second.stamp+30<stamp?hist.erase(i):std::next(i);
    lastG=cam; lastCurId=Sc.sceneId; lastT=t; out.interpolatedObjects=st.interpolated;
    const V3 worldUp=C->up; V3 up=norm(xf(cam,worldUp)-xf(cam,{0,0,0}));

    // polygons in DS order. Replaced objects are taken out here.
    struct PRef{uint32_t item,poly;uint32_t sort;bool trans;}; std::vector<PRef> refs; refs.reserve(Sc.polygons.size());
    insts.clear();
    std::vector<uint32_t> oflags(items.size()); std::vector<uint8_t> noDisp(items.size(),0),drop(items.size(),0),merged(items.size(),0); std::vector<float> amt(items.size(),1); std::vector<uint8_t> open(items.size(),0);
    float amount=S.gfx_smooth?std::clamp((float)S.gfx_smooth_amount,0.f,1.5f):0.f; int level=std::clamp(S.gfx_subdiv,0,2);
    for(size_t ii=0;ii<items.size();ii++){ auto&it=items[ii]; auto&o=*it.o; auto&Q=*it.A->scene; auto&p=Q.polygons[o.firstPoly]; uint32_t f=0; int mode=p.attr>>4&3; const CapTexture* tx=o.tex>=0?Q.textures[o.tex].get():nullptr; const TextureRule* tr=prof&&tx?prof->texture(tx->hash):nullptr; uint32_t tags=tr?tr->tags:0;
        if(o.ortho)f|=RD_Ortho|RD_NoShadowCast; if(isTranslucent(p))f|=RD_Translucent|RD_NoShadowCast; if(mode==3)f|=((p.attr>>24&63)?RD_Shadow:RD_ShadowMask)|RD_NoShadowCast; if(tags&TT_Shadow)f|=RD_NoShadowCast; if(tr&&tr->noShadowCast)f|=RD_NoShadowCast;
        if(p.attr&(1<<14))f|=RD_DepthEqual; if(p.attr&(1<<11))f|=RD_TransDepthWrite; if(p.attr&(1<<15))f|=RD_Fog; if(p.lit)f|=RD_Lit; if(!(p.attr>>16&31))f|=RD_Wireframe;
        if(!o.ortho&&!(f&RD_Translucent)&&((tags&TT_Sky)||(o.lo.z<0&&o.hi.z>0&&o.lo.x<0&&o.hi.x>0&&o.minDist>4*it.A->span)))f|=RD_Sky|RD_NoShadowCast;
        ModelRule mr=prof&&tx?prof->model(tx->hash):ModelRule{}; if(mr.smoothing==0||(tr&&tr->exclude)||(tags&TT_UI))noDisp[ii]=1; if(mr.smoothing==2)amt[ii]=amount<0.7f?1.43f:std::max(1.f,1/amount); /* characters: the full curve from the default setting on */ if(mr.amount>=0&&S.gfx_smooth_amount>0)amt[ii]=mr.amount/(float)S.gfx_smooth_amount;
        if(mr.smoothing<1&&!o.ortho&&(o.radius>0.6f*it.A->span||(tags&TT_Terrain)))amt[ii]*=0.3f; // ground: things stand on it, so keep it near its original height
        open[ii]=mr.smoothing==2?2:mr.amount<0&&(mr.smoothing==1||!(tags&TT_Terrain))&&o.radius<0.25f*it.A->span?1:0; // outlines of open shapes (the back of a boulder is missing); furniture and ground keep theirs
        if(f&(RD_Ortho|RD_Sky|RD_Shadow|RD_ShadowMask))noDisp[ii]=2; else if(f&(RD_Translucent|RD_Wireframe))noDisp[ii]=1;
        // profile meshes: bounding box of touching source polygons
        const ReplacementMesh* rm=prof&&tx&&!o.ortho&&S.gfx_replacements?prof->mesh(tx->hash):nullptr; if(!rm&&prof&&tx&&!o.ortho&&S.gfx_replacements&&prof->meshes&&prof->meshes->byHash.count(tx->hash))pending=1; // still being generated
        if(rm&&merged[ii]){oflags[ii]=f|RD_Replaced;drop[ii]=1;continue;}
        if(rm){ std::vector<std::pair<uint32_t,uint32_t>> src; // a crown can be drawn in several objects under one matrix (while a tree is shaken)
            for(size_t k=ii;k<items.size()&&k<ii+8&&items[k].o->matHash==o.matHash&&items[k].A==it.A;k++){auto&o2=*items[k].o;if(k!=ii&&(o2.tex<0||prof->mesh(Q.textures[o2.tex]->hash)!=rm))continue;for(uint32_t i=0;i<o2.polyCount;i++)src.push_back({(uint32_t)k,o2.firstPoly+i});merged[k]=1;}
            const uint32_t nsrc=src.size(); std::vector<int> par(nsrc); std::iota(par.begin(),par.end(),0); std::vector<std::pair<V3,V3>> bb(nsrc); M4 fr; V3 Y=up; V3 X=norm(cross(Y,V3{0,0,1}-Y*Y.z)); if(len(X)<0.5f)X={1,0,0}; V3 Z=cross(X,Y);
            // the object's own axes when it has them
            {M4 m=it.A->pos[o.mats[0]]; V3 my=norm({(float)m.m[4],(float)m.m[5],(float)m.m[6]}),mx=norm({(float)m.m[0],(float)m.m[1],(float)m.m[2]}); if((dot(my,worldUp)>0.5f||(my.y>0.1f&&std::fabs(mx.y)<0.2f))&&std::fabs(dot(mx,my))<0.1f) /* the scene's voted up can be wrong (title screen) or differ far away on the rolling world: a tree's own upright axes win */ {X=norm(xf(cam,mx)-xf(cam,{}));Y=norm(xf(cam,my)-xf(cam,{}));Z=cross(X,Y);}}
            for(uint32_t i=0;i<nsrc;i++){auto&q=Q.polygons[src[i].second];auto&sit=items[src[i].first];V3 l{1e30f,1e30f,1e30f},h{-1e30f,-1e30f,-1e30f};for(int k=0;k<q.count;k++){V3 w=tmp[sit.base+q.firstVertex-sit.o->vtx0+k].pos;w={dot(w,X),dot(w,Y),dot(w,Z)};l={std::min(l.x,w.x),std::min(l.y,w.y),std::min(l.z,w.z)};h={std::max(h.x,w.x),std::max(h.y,w.y),std::max(h.z,w.z)};}bb[i]={l,h};}
            auto root=[&](int i){while(par[i]!=i)i=par[i]=par[par[i]];return i;}; float ep=0.002f*it.A->span;
            if(nsrc<=600)for(uint32_t i=0;i<nsrc;i++)for(uint32_t j=i+1;j<nsrc;j++){auto&a=bb[i];auto&b=bb[j];if(a.first.x<=b.second.x+ep&&b.first.x<=a.second.x+ep&&a.first.y<=b.second.y+ep&&b.first.y<=a.second.y+ep&&a.first.z<=b.second.z+ep&&b.first.z<=a.second.z+ep)par[root(i)]=root(j);}
            std::map<int,std::pair<V3,V3>> cl; for(uint32_t i=0;i<nsrc;i++){int r=root(i);auto f2=cl.find(r);if(f2==cl.end())cl[r]=bb[i];else{auto&l=f2->second.first;auto&h=f2->second.second;l={std::min(l.x,bb[i].first.x),std::min(l.y,bb[i].first.y),std::min(l.z,bb[i].first.z)};h={std::max(h.x,bb[i].second.x),std::max(h.y,bb[i].second.y),std::max(h.z,bb[i].second.z)};}}
            V3 dp;for(uint32_t i=0;i<o.vtxCount;i++)dp+=tmp[it.base+i].prev-tmp[it.base+i].pos;dp=dp*(1.f/o.vtxCount);
            for(auto&[r,c]:cl){V3 l=c.first,h=c.second;float w=std::max(h.x-l.x,h.z-l.z),ht=h.y-l.y;if(w<1e-4f)continue;V3 q=xf(cam,xf(it.A->pos[o.mats[0]],{0,0,0})),mid{(l.x+h.x)/2,l.y,(l.z+h.z)/2}; q={dot(q,X),dot(q,Y),dot(q,Z)};
                // foliage cards lean, so their middle is not above the foot: stand on the model's own origin when it is under the box
                if(q.y<h.y&&q.y>l.y-1.5f*ht&&std::fabs(q.x-mid.x)<0.3f*w&&std::fabs(q.z-mid.z)<0.35f*w){mid.x=q.x;mid.z=q.z;} V3 org=X*mid.x+Y*mid.y+Z*mid.z;Inst in{};in.mesh=rm;in.item=ii;in.o=org;Fit ft=fit(rm);in.x=X*(w*rm->scale[0]*ft.x);in.y=Y*(ht*rm->scale[1]);in.z=Z*(w*rm->scale[2]*ft.z);in.dprev=dp;in.poly=o.firstPoly;
                {auto&pm=out.projections[it.proj].m; V3 c=org+Y*(ht*0.5f); float d=c.x*pm[3]+c.y*pm[7]+c.z*pm[11]+pm[15],R=std::max(w,ht)*0.6f; int lv=3; // far outside every aspect and zoom: only its shadow can matter
                 if(d>-R){d=std::max(d,0.2f);float px=2*R*std::fabs(pm[5])/d*96,ex=(std::fabs(c.x*pm[0]+c.z*pm[8]+pm[12])-R*std::fabs(pm[0]))/d,ey=(std::fabs(c.y*pm[5]+c.z*pm[9]+pm[13])-R*std::fabs(pm[5]))/d;if(ex<2.9f&&ey<1.8f)lv=px>110?0:px>48?1:px>22?2:3;} in.mesh=lod(rm,lv);}
                for(int k=0;k<4;k++){float a=0;for(uint32_t i=0;i<o.vtxCount;i++)a+=tmp[it.base+i].col[k];in.col[k]=a/o.vtxCount;}in.dusk=duskAmount(Sc.clearAttr1);insts.push_back(in);st.replaced++;}
            f|=RD_Replaced; oflags[ii]=f; drop[ii]=1;
            // hide companions drawn with the same matrix
            for(size_t k=ii;k-->0&&items[k].o->matHash==o.matHash;){int tt=items[k].o->tex;if(tt>=0&&items[k].A==it.A&&std::count(rm->alsoHide.begin(),rm->alsoHide.end(),Q.textures[tt]->hash))drop[k]=1;} continue; }
        if(tags&&prof&&tx){ for(size_t k=ii;k-->0&&items[k].o->matHash==o.matHash;)if(drop[k]&&items[k].o->tex>=0&&items[k].A==it.A){auto r=prof->mesh(Q.textures[items[k].o->tex]->hash);if(r&&std::count(r->alsoHide.begin(),r->alsoHide.end(),tx->hash))drop[ii]=1;} }
        // flat pictures facing the camera
        BillboardPref br=prof&&tx?prof->billboard(tx->hash):BillboardPref{}; bool canB=!o.ortho&&tx&&tx->hasAlpha&&!tx->translucent&&!(f&RD_Translucent)&&!(f&RD_DepthEqual)&&br.mode!=BillboardMode::Off&&tx->w>=16&&tx->h>=16&&!(tags&(TT_UI|TT_Shadow|TT_Sky));
        if(canB&&((o.polyCount==1&&p.count==4)||(o.polyCount==2&&p.count==3)||((br.mode==BillboardMode::Solid||br.mode==BillboardMode::Revolve||br.mode==BillboardMode::Cross)&&o.polyCount<=64))){ uint32_t done=0,used=0; for(uint32_t pp=0;pp<o.polyCount;pp+=used){ auto&pg=Q.polygons[o.firstPoly+pp]; Tmp q[4]; const Tmp* f0=&tmp[it.base+pg.firstVertex-o.vtx0];
            if(pg.count==4){ used=1; for(int k=0;k<4;k++)q[k]=f0[k]; }
            else { used=2; if(pp+1>=o.polyCount||Q.polygons[o.firstPoly+pp+1].count!=3)break; const Tmp* f1=&tmp[it.base+Q.polygons[o.firstPoly+pp+1].firstVertex-o.vtx0]; int un=-1,um=-1,ns=0; // two triangles sharing the diagonal
                for(int k=0;k<3;k++){bool h=false,g=false;for(int j=0;j<3;j++){h|=len(f0[k].pos-f1[j].pos)<1e-3f;g|=len(f1[k].pos-f0[j].pos)<1e-3f;}if(!h)un=k;else ns++;if(!g)um=k;}
                if(ns!=2||un<0||um<0)break; q[0]=f0[un];q[1]=f0[(un+1)%3];q[2]=f1[um];q[3]=f0[(un+2)%3]; }
            V3 e1=q[1].pos-q[0].pos,e2=q[3].pos-q[0].pos; float l1=len(e1),l2=len(e2); if(l1<1e-4f||l2<1e-4f||len(q[2].pos-q[1].pos-e2)>0.05f*l2||std::fabs(dot(e1,e2))>0.05f*l1*l2)break;
            V3 nn=norm(cross(e1,e2)); if(nn.z<0)nn=nn*-1; V3 he=std::fabs(e1.x)*l2>std::fabs(e2.x)*l1?e1:e2; V3 ve=he.x==e1.x&&he.y==e1.y?e2:e1; V3 hn=norm(he),vn=norm(ve); if(vn.y<0)vn=vn*-1; bool flat=std::fabs(hn.y)<0.02f&&std::fabs(hn.z)<0.02f;
            auto&mm=it.A->pos[o.mats[0]].m; V3 my=norm(xf(cam,norm({(float)mm[4],(float)mm[5],(float)mm[6]}))-xf(cam,{})); // the model's own up axis
            bool forced=br.mode==BillboardMode::Solid||br.mode==BillboardMode::Revolve||br.mode==BillboardMode::Cross, sph=nn.z>0.9995f&&up.y<0.9995f, card=flat&&((dot(vn,my)>0.995f&&nn.z>0.3f)||(dot(vn,my)>0.5f&&dot(vn,my)<0.97f&&nn.z>0.7f))&&l1<0.3f*it.A->span&&l2<0.3f*it.A->span; if(!forced&&!(flat&&(sph||card))){ if(flat&&nn.z>0.5f&&o.polyCount==used&&!S.gfx_billboards)f|=RD_Billboard; break; }
            /* big pictures (creatures in a battle) are fine artwork and are often drawn as a 2D layer a moment later: they get the look of that */ { float u0=9,u1=-9,v0=9,v1=-9; for(auto&w:q){u0=std::min(u0,w.uv[0]);u1=std::max(u1,w.uv[0]);v0=std::min(v0,w.uv[1]);v1=std::max(v1,w.uv[1]);} if(!forced&&std::max((u1-u0)*tx->w,(v1-v0)*tx->h)<72)f|=RD_Sprite; } if(!S.gfx_billboards){if(o.polyCount==used)f|=RD_Billboard;break;}
            // corner with the smallest x and largest y, axis aligned uv
            if(he.x<0)he=he*-1; if(ve.y<0)ve=ve*-1; V3 ctr=(q[0].pos+q[2].pos)*0.5f; int bl=0,brc=0,tl=0; float b0=1e30f,b1=1e30f,b2=1e30f; for(int k=0;k<4;k++){V3 w=q[k].pos-ctr;float x=dot(w,norm(he)),y=dot(w,norm(ve));if(x+y<b0){b0=x+y;bl=k;}if(-x+y<b1){b1=-x+y;brc=k;}if(x-y<b2){b2=x-y;tl=k;}}
            float du[2]={q[brc].uv[0]-q[bl].uv[0],q[brc].uv[1]-q[bl].uv[1]},dv[2]={q[tl].uv[0]-q[bl].uv[0],q[tl].uv[1]-q[bl].uv[1]}; if(std::fabs(du[1])>0.02f||std::fabs(dv[0])>0.02f||std::fabs(du[0])<0.05f||std::fabs(dv[1])<0.05f)break;
            // picture as seen on the quad (sub-rectangles, mirrored halves)
            float r0[4]={std::round(q[tl].uv[0]*32)/32,std::round(q[tl].uv[1]*32)/32,std::round(du[0]*32)/32,std::round(-dv[1]*32)/32}; int style=br.mode==BillboardMode::Solid?1:br.mode==BillboardMode::Revolve?2:br.mode==BillboardMode::Cross?3:0; uint64_t key=mix(hashBytes(r0,16,tx->hash),style*1024+((p.texParam>>16)&15)*8); auto sit=solids.find(key);
            if(sit==solids.end()){ CapTexture pic; pic.w=std::clamp(int(tx->w*std::fabs(r0[2])+0.5f),1,256); pic.h=std::clamp(int(tx->h*std::fabs(r0[3])+0.5f),1,256); pic.rgba.resize(pic.w*pic.h);
                auto wrap=[&](float u,int n,int ax){int x=(int)std::floor(u*n);if(p.texParam>>(16+ax)&1){int per=n*2,y=((x%per)+per)%per;if(y>=n)y=(p.texParam>>(18+ax)&1)?per-1-y:y-n;return y;}return std::clamp(x,0,n-1);};
                for(int y=0;y<pic.h;y++)for(int x=0;x<pic.w;x++){uint32_t c=tx->rgba[wrap(r0[1]+r0[3]*(y+.5f)/pic.h,tx->h,1)*tx->w+wrap(r0[0]+r0[2]*(x+.5f)/pic.w,tx->w,0)];pic.rgba[y*pic.w+x]=c;if((c>>24)<255)pic.hasAlpha=true;}
                auto m=style==3?buildCrossedCards():buildSolidFromPicture(pic,style==2?SolidStyle::Revolve:SolidStyle::Auto); if(!m&&style)m=buildSolidFromPicture(pic,SolidStyle::Relief); sit=solids.emplace(key,m).first;  }
            if(!sit->second)break; Inst in{}; in.solid=sit->second.get(); in.item=ii; float W=len(he),H=len(ve); bool own=card||dot(vn,my)>0.98f; V3 Y=own?vn:up; { const V3 ez=norm(ctr*-1); const float b=dot(ez,Y); /* never from below: the picture has no underside (fruit of far trees on the rolling world) */ if(b<0.02f&&len(Y-ez*b)>0.2f)Y=norm(Y-ez*b)*0.9998f+ez*0.02f; } V3 zc=own?nn:ctr*-1; // cards keep their lean: from the game's camera the picture is unchanged
            V3 Z=norm(zc-Y*dot(zc,Y)); if(len(Z)<0.5f)break; V3 X=cross(Y,Z); in.o=ctr-ve*0.5f; in.x=X*W; in.y=Y*H; in.z=Z*(style==3?W:W*std::clamp(br.depth/0.35f,0.2f,2.5f)); in.dprev=q[bl].prev-q[bl].pos;
            in.uv0[0]=q[tl].uv[0];in.uv0[1]=q[tl].uv[1];in.duvx[0]=du[0];in.duvy[1]=-dv[1]; for(int k=0;k<4;k++)in.col[k]=(q[0].col[k]+q[1].col[k]+q[2].col[k]+q[3].col[k])/4; in.poly=o.firstPoly; insts.push_back(in); done++; if(pp+used>=o.polyCount)used=o.polyCount-pp,drop[ii]=1; }
            if(drop[ii]){st.billboards+=done;f|=RD_Billboard|RD_Replaced;}else{insts.resize(insts.size()-done);if(noDisp[ii]==0)noDisp[ii]=1;} }
        oflags[ii]=f; }
    // Small cut-out pictures that stay flat (fruit with solid billboards off) would hang inside a new, thicker crown: slide them out along the
    // line of sight too. Scaling about the eye keeps their place and size on the screen.
    const float night=duskAmount(Sc.clearAttr1);
    if(std::any_of(insts.begin(),insts.end(),[](auto&i){return i.mesh!=nullptr;}))for(size_t ii=0;ii<items.size();ii++){ auto&it=items[ii];auto&o=*it.o;auto&Q=*it.A->scene; if(drop[ii]||o.tex<0||o.polyCount>64||(oflags[ii]&(RD_Ortho|RD_Sky|RD_Translucent|RD_Shadow|RD_ShadowMask|RD_DepthEqual)))continue;
        const CapTexture&tx=*Q.textures[o.tex]; if(!tx.hasAlpha||tx.translucent)continue; const TextureRule*tr=prof?prof->texture(tx.hash):nullptr; if(tr&&(tr->tags&(TT_UI|TT_Shadow|TT_Sky)))continue;
        for(uint32_t pp=0;pp<o.polyCount;){ auto&p=Q.polygons[o.firstPoly+pp]; uint32_t n=p.count; pp++; if(n==3&&pp<o.polyCount&&Q.polygons[o.firstPoly+pp].count==3&&Q.polygons[o.firstPoly+pp].firstVertex==p.firstVertex+3){n=6;pp++;} Tmp*q=&tmp[it.base+p.firstVertex-o.vtx0]; // a quad or a pair of triangles moves as one
            V3 lo=q[0].pos,hi=lo; for(uint32_t k=1;k<n;k++){V3 v=q[k].pos;lo={std::min(lo.x,v.x),std::min(lo.y,v.y),std::min(lo.z,v.z)};hi={std::max(hi.x,v.x),std::max(hi.y,v.y),std::max(hi.z,v.z)};} const V3 c=(lo+hi)*0.5f; const float size=len(hi-lo);
            for(auto&m:insts)if(m.mesh&&size<0.7f*len(m.x)){ V3 e=m.o+m.y*0.5f,ax[3]={m.x*0.64f,m.y*0.60f,m.z*0.64f}; double A=0,B=0,K=-1; for(auto&x:ax){double l=dot(x,x);if(l<1e-9)continue;double u=dot(c,x)/l,w=dot(e,x)/l;A+=u*u;B-=2*u*w;K+=w*w;} double d=B*B-4*A*K; if(A+B+K<0&&d>0&&A>0){float s=float((-B-std::sqrt(d))/(2*A))-0.25f*size/std::max(1e-3f,len(c)); if(s>0.3f&&s<1)for(uint32_t k=0;k<n;k++){q[k].pos=q[k].pos*s;q[k].prev=q[k].prev*s;} for(uint32_t k=0;k<n;k++)for(int e=0;e<3;e++)q[k].col[e]*=1-.32f*night; break;} } } }
    for(size_t ii=0;ii<items.size();ii++){ if(drop[ii])continue; auto&it=items[ii];auto&o=*it.o;auto&Q=*it.A->scene; bool tr=oflags[ii]&(RD_Translucent); auto&pm=out.projections[it.proj].m;
        for(uint32_t i=0;i<o.polyCount;i++){auto&p=Q.polygons[o.firstPoly+i]; uint32_t key=0; const Tmp*q=&tmp[it.base+p.firstVertex-o.vtx0]; V3 a=q[0].pos; bool deg=true; for(int k=1;k<p.count;k++)deg&=q[k].pos.x==a.x&&q[k].pos.y==a.y&&q[k].pos.z==a.z; if(deg)continue;
            if(tr&&!(Sc.swapFlags&1)){float y0=1e9f,y1=-1e9f;for(int k=0;k<p.count;k++){V3 v=q[k].pos;float y=v.x*pm[1]+v.y*pm[5]+v.z*pm[9]+pm[13],w=v.x*pm[3]+v.y*pm[7]+v.z*pm[11]+pm[15];float sy=w>1e-4f?std::clamp((1-y/w)*0.5f,0.f,1.f)*p.viewport[3]+p.viewport[1]:192;y0=std::min(y0,sy);y1=std::max(y1,sy);}key=uint32_t(std::clamp(y1,0.f,255.f))<<8|uint32_t(std::clamp(y0,0.f,255.f));}
            refs.push_back({(uint32_t)ii,o.firstPoly+i,key,tr});}}
    auto rank=[&](const PRef&r){return r.trans?2:(oflags[r.item]&RD_Sky)?0:1;};
    std::stable_sort(refs.begin(),refs.end(),[&](auto&a,auto&b){int x=rank(a),y=rank(b);return x!=y?x<y:a.sort<b.sort;});
    // triangles. Connectivity is kept while the same scene is shown at other phases.
    uint64_t topo=mix(mix(cur->generation+1,uint64_t((size_t)Sc.sceneId)),mix(uint64_t(amount*4096)*8+level*2+(amount>0),refs.size())); for(auto&r:refs)topo=mix(topo,uint64_t(r.item)<<32|r.poly); for(float a:amt)topo=mix(topo,(uint64_t)(a*1000)); for(uint8_t n:noDisp)topo=mix(topo,n);
    tess.begin(refs.size()*2); std::vector<uint32_t> refTri(refs.size()+1);
    for(size_t r=0;r<refs.size();r++){ refTri[r]=tess.tris.size(); auto&it=items[refs[r].item];auto&p=it.A->scene->polygons[refs[r].poly]; uint32_t b=it.base+p.firstVertex-it.o->vtx0; uint32_t w0=p.attr>>6&3; Tessellator::Tri t0; t0.noDisp=noDisp[refs[r].item]; t0.flip=w0==1; t0.amount=amt[refs[r].item]*amount; t0.open=open[refs[r].item]; t0.v[0]=b;t0.v[1]=b+1;t0.v[2]=b+2; tess.tris.push_back(t0); if(p.count==4){t0.v[1]=b+2;t0.v[2]=b+3;tess.tris.push_back(t0);} }
    refTri[refs.size()]=tess.tris.size();
    if(!tess.reusable(topo,nv)){ canon.resize(nv); for(auto&it:items){bool gone=it.A!=C.get();for(uint32_t i=0;i<it.o->vtxCount;i++){V3 q=it.A->view[it.o->vtx0+i];canon[it.base+i]=gone&&!it.o->ortho?xf(Tk->D,q):q;}} }
    tess.run([&](uint32_t v)->const Tessellator::In&{return reinterpret_cast<const Tessellator::In&>(tmp[v]);},nv,level,amount>0,out.vertices,out.indices,topo,&canon);
    static_assert(sizeof(Tmp)==sizeof(Tessellator::In));
    auto mk=[&](uint32_t ii,uint32_t poly){auto&it=items[ii];auto&p=it.A->scene->polygons[poly];RDraw d;d.texture=p.texture>=0?it.A->scene->textures[p.texture]:nullptr;d.texParam=p.texParam;d.attr=p.attr;d.flags=oflags[ii];d.objectId=it.o->id;d.proj=it.proj;for(int k=0;k<4;k++)d.viewport[k]=p.viewport[k];return d;};
    size_t firstTrans=0; uint32_t li=~0u; std::vector<RDraw> trans;
    for(size_t r=0;r<refs.size();r++){ uint32_t f0=tess.firstIndex[refTri[r]],f1=tess.firstIndex[refTri[r+1]]; auto& L=refs[r].trans?trans:out.draws; if(li==refs[r].item&&!L.empty()&&L.back().firstIndex+L.back().indexCount==f0){L.back().indexCount+=f1-f0;continue;} RDraw d=mk(refs[r].item,refs[r].poly);d.firstIndex=f0;d.indexCount=f1-f0;L.push_back(d);li=refs[r].item; }
    // solid models: after the opaque pass, before translucent
    // Fruit hangs on the outside of a new crown: slide it along the line of sight, so it stays where the game shows it.
    for(auto&in:insts)if(in.solid)for(auto&m:insts)if(m.mesh){ V3 c=in.o+in.y*0.5f,e=m.o+m.y*0.5f,ax[3]={m.x*0.64f,m.y*0.60f,m.z*0.64f}; double A=0,B=0,K=-1; for(auto&x:ax){double l=dot(x,x);if(l<1e-9)continue;double u=dot(c,x)/l,w=dot(e,x)/l;A+=u*u;B-=2*u*w;K+=w*w;} double q=B*B-4*A*K; in.fruit=std::max(in.fruit,night*std::clamp(1-float(A+B+K),0.f,1.f)); /* fades out while a fruit falls */ if(A+B+K<0&&q>0&&A>0){float s=float((-B-std::sqrt(q))/(2*A)); if(s>0.3f&&s<1){in.o=in.o*s;in.x=in.x*s;in.y=in.y*s;in.z=in.z*s;in.dprev=in.dprev*s;} in.dusk=-1; break;} } /* dusk -1 = fruit on a crown: softer normals and no shadow of its own, else its rounded edge shades itself in dark dots */
    V3 moon{-.6f,.6f,.55f}; { V3 l=norm(xf(cam,{-1,0,0})-xf(cam,{0,0,0})); l=norm(l-up*dot(l,up)); const V3 b=cross(up,l); const float az=float(S.gfx_sun_azimuth)*.0174533f,el=std::clamp(float(S.gfx_sun_elevation)+6,8.f,75.f)*.0174533f; moon=norm((l*std::cos(az)+b*std::sin(az))*std::cos(el)+up*std::sin(el)); } // as in PostPipeline
    places.clear(); size_t nV=tess.outVerts,nI=tess.outIndices; for(auto&in:insts){places.push_back({nV,nI});nV+=in.solid?in.solid->vertices.size():in.mesh->vertices.size();nI+=in.solid?in.solid->indices.size():in.mesh->indices.size();} const bool many=nV-tess.outVerts>8000; out.vertices.resize(nV);out.indices.resize(nI);
    auto one=[&](int n){ auto&in=insts[n]; RVertex* o=&out.vertices[places[n].v]; uint32_t* x=&out.indices[places[n].i]; const uint32_t base=places[n].v; bool sameI=false,sameV=false; // a model in the same place of the buffers as last time keeps its indices, one that did not move also its vertices
        if(n<(int)oldInsts.size()&&oldPlaces[n].v==places[n].v&&oldPlaces[n].i==places[n].i){auto&p=oldInsts[n];sameI=p.solid==in.solid&&p.mesh==in.mesh;sameV=sameI&&!std::memcmp(&p.o,&in.o,sizeof(V3)*5)&&!std::memcmp(p.uv0,in.uv0,sizeof(float)*12)&&(!oldStill||(in.dprev.x==0&&in.dprev.y==0&&in.dprev.z==0));}
        if(sameV)return; V3 nx=in.x*(1/std::max(1e-9f,dot(in.x,in.x))),ny=in.y*(1/std::max(1e-9f,dot(in.y,in.y))),nz=in.z*(1/std::max(1e-9f,dot(in.z,in.z)));
        const float dk=in.dusk; auto put=[&](const float*p,const float*n,float u,float v,const float*c){V3 w=in.o+in.x*p[0]+in.y*p[1]+in.z*p[2],q=w+in.dprev,m=norm(nx*n[0]+ny*n[1]+nz*n[2]);*o++={{w.x,w.y,w.z},{q.x,q.y,q.z},{m.x,m.y,m.z},{u,v},{c[0]*in.col[0],c[1]*in.col[1],c[2]*in.col[2],c[3]*in.col[3]}};};
        if(in.solid){if(const float bend=dk<0?.6f:0;dk<0||in.fruit>0)for(auto&v:in.solid->vertices){const V3 e=norm(in.o*-1)*(1/std::max(1e-6f,len(in.x))),l={dot(e,in.x),dot(e,in.y),dot(e,in.z)};const float n[3]={v.normal[0]+l.x*bend,v.normal[1]+l.y*bend,v.normal[2]+l.z*bend}; float g=1; if(in.fruit>0){ auto st=[](float a,float e,float x){x=std::clamp((x-a)/(e-a),0.f,1.f);return x*x*(3-2*x);}; const V3 m=norm(nx*v.normal[0]+ny*v.normal[1]+nz*v.normal[2]); g=1+((.45f+.55f*st(.0f,.75f,dot(m,moon)))*(1-.3f*st(.55f,.92f,v.pos[1]))*.77f-1)*in.fruit; } const float c[4]={v.color[0]*g,v.color[1]*g,v.color[2]*g,v.color[3]}; put(v.pos,n,in.uv0[0]+in.duvx[0]*v.uv[0],in.uv0[1]+in.duvy[1]*v.uv[1],c);}else for(auto&v:in.solid->vertices)put(v.pos,v.normal,in.uv0[0]+in.duvx[0]*v.uv[0],in.uv0[1]+in.duvy[1]*v.uv[1],v.color);if(!sameI)for(uint32_t i:in.solid->indices)*x++=base+i;}
        else{for(auto&v:in.mesh->vertices){const float c[4]={v.color[0]*(1+(v.dusk[0]-1)*dk),v.color[1]*(1+(v.dusk[1]-1)*dk),v.color[2]*(1+(v.dusk[2]-1)*dk),v.color[3]};put(v.pos,v.normal,v.uv[0],v.uv[1],c);}if(!sameI)for(uint32_t i:in.mesh->indices)*x++=base+i;} };
    if(many){if(!pool)pool=std::make_unique<WorkPool>();pool->run((int)insts.size(),one);}else for(int n=0;n<(int)insts.size();n++)one(n);
    oldPlaces=places;oldStill=false;
    for(size_t n=0;n<insts.size();n++){ auto&in=insts[n]; const uint32_t i0=places[n].i; RDraw d=mk(in.item,in.poly); d.attr|=0xC0; d.flags|=RD_Replaced; d.flags&=~(RD_NoShadowCast|RD_Translucent);
        if(in.solid){if(in.dusk<0)d.flags|=RD_NoShadowCast;if(in.fruit>.1f)d.texture=softFruit(d.texture,(int)std::lround(in.fruit*4));d.firstIndex=i0;d.indexCount=in.solid->indices.size();out.draws.push_back(d);continue;}
        d.attr=(d.attr&~0x1f0030u)|0x1f0000; if(in.mesh->parts.empty()){d.firstIndex=i0;d.indexCount=in.mesh->indices.size();out.draws.push_back(d);}
        for(auto&p:in.mesh->parts){RDraw e=d;e.firstIndex=i0+p.firstIndex;e.indexCount=p.indexCount;if(p.texture){e.texture=p.texture;e.texParam=p.texParam;}if(!p.doubleSided)e.attr=(e.attr&~0xC0u)|0x80;out.draws.push_back(e);} }
    oldInsts=insts; (void)firstTrans; out.draws.insert(out.draws.end(),trans.begin(),trans.end());
    st.trisOut=out.indices.size()/3; st.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-T0).count(); return out;
}
}
