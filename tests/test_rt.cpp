// LINK: scene core shared profile
// Ray tracing on the CPU: BVH and bounded traversal against brute force on recorded scenes. args: <rom> <profile work dir or -> <file.pkt ...>
#include "fx/RayTracerBvh.h"
#include "scene/SceneProcessor.h"
#include "core/PacketIO.h"
#include "profile/ProfileManager.h"
#include "profile/ProfileRuntime.h"
#include <QCoreApplication>
#include <QString>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <random>
using namespace duo; using namespace duo::rt;
static int fails=0; static void check(bool ok,const char* n,double v,double lim){ printf("%s %-46s %.6f (limit %.6f)\n",ok?"PASS":"FAIL",n,v,lim); fails+=!ok; }
static double now(){ return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
int main(int c,char** v){ QCoreApplication app(c,v); setvbuf(stdout,nullptr,_IONBF,0); if(c<4)return 2; ProfilePtr prof; std::unique_ptr<ProfileManager> pm; if(std::string(v[2])!="-"){ pm=std::make_unique<ProfileManager>(QString(v[2])); pm->identify(v[1]); pm->prepare(v[1],nullptr); prof=pm->runtime(); printf("INFO profile %d\n",prof!=nullptr); }
    Settings S; SceneProcessor proc; Geometry G; PacketPtr prev; std::mt19937 rng(7); std::uniform_real_distribution<float> U(0,1); long rays=0,badT=0,badAny=0,over=0,anyOver=0; double steps=0; int mostSteps=0,maxDepth=0; double tb=0,tr=0; int nb=0,nr=0;
    for(int a=3;a<c;a++){ PacketPtr p=loadPacket(v[a]); if(!p||!p->scene){ printf("INFO %s: no scene\n",v[a]); continue; }
        for(int ph=0;ph<3;ph++){ const RenderScene& r=proc.build(prev,p,ph==0?.4f:ph==1?.7f:1.f,S,prof.get()); std::vector<float> z; for(auto&d:r.draws)if(Geometry::wanted(d))for(uint32_t i=0;i<d.indexCount;i+=7)z.push_back(-r.vertices[r.indices[d.firstIndex+i]].pos[2]); if(z.size()<8)break; std::nth_element(z.begin(),z.begin()+z.size()/2,z.end()); const float unit=std::max(.01f,z[z.size()/2]/9);
            double t0=now(); G.update(r,unit); double ms=now()-t0; if(G.rebuilt){tb+=ms;nb++;}else{tr+=ms;nr++;} maxDepth=std::max(maxDepth,G.bvh.depth); const auto& T=G.placed; if(T.empty())break;
            if(ph==0)printf("INFO %s: %d draws, %zu triangles drawn -> %zu traced (%d from simplified models), %zu nodes, depth %d, %zu textures %zu texels, %.2f ms, unit %.2f\n",std::filesystem::path(v[a]).filename().string().c_str(),int(r.draws.size()),G.source,T.size(),G.simplified,G.bvh.nodes.size(),G.bvh.depth,G.mats.size(),G.texels.size(),ms,unit);
            // every triangle is in exactly one leaf
            std::vector<int> seen(T.size(),0); for(auto&N:G.bvh.nodes)for(int q:{N.c0,N.c1})if(q<0)for(int i=(~q)>>3;i<((~q)>>3)+((~q)&7);i++)seen[i]++; long wrong=0; for(int s:seen)wrong+=s!=1; if(wrong)check(false,"triangle in one leaf",double(wrong),0);
            for(int k=0;k<6000;k++){ Vec3 o,d; const auto rd=[&]{ float x=U(rng)*2-1,f=U(rng)*6.2831853f,q=std::sqrt(1-x*x); return Vec3{q*std::cos(f),x,q*std::sin(f)}; }; if(k%3==0){ o={0,0,0}; const Tri& X=T[rng()%T.size()]; d=vadd(X.v0,vadd(vmul(X.e1,U(rng)*.5f),vmul(X.e2,U(rng)*.5f))); const float l=std::sqrt(vdot(d,d)); if(l<1e-6f)continue; d=vmul(d,1/l); }
                else { const Tri& X=T[rng()%T.size()]; float x=U(rng),y=U(rng); if(x+y>1){x=1-x;y=1-y;} o=vadd(X.v0,vadd(vmul(X.e1,x),vmul(X.e2,y))); d=rd(); Vec3 n=vcross(X.e1,X.e2); if(vdot(n,o)>0)n=vmul(n,-1); const float l=std::sqrt(vdot(n,n)); if(l<1e-12f)continue; n=vmul(n,1/l); if(vdot(n,d)<0)d=vmul(d,-1); o=vadd(o,vmul(n,unit*.01f)); if(k%3==1)d=vmul(vadd(vmul(d,.02f),{.35f,.5f,.6f}),1); }
                const float far=unit*60; float bt=far; int bi=-1; for(size_t i=0;i<T.size();i++){ float t,u,w; if(triHit(T[i],o,d,bt,t,u,w)){bt=t;bi=int(i);} } Hit h=G.bvh.trace(T,o,d,far,false),y=G.bvh.trace(T,o,d,far,true); rays++; steps+=std::min(h.steps,kMaxSteps); mostSteps=std::max(mostSteps,h.steps);
                if(h.steps>kMaxSteps){over++;} else if(h.t!=bt||(h.tri<0)!=(bi<0))badT++; if(y.steps>kMaxSteps)anyOver++; else if((y.tri<0)!=(bi<0))badAny++; } }
        prev=p; }
    check(rays>10000,"rays compared",double(rays),10000); check(badT==0,"nearest hit differs from brute force",double(badT),0); check(badAny==0,"any hit differs from brute force",double(badAny),0); check(over<rays*.01,"share of rays stopped at 128 steps, nearest",double(over)/std::max(1l,rays),.01); check(anyOver<rays*.01,"share of rays stopped at 128 steps, any",double(anyOver)/std::max(1l,rays),.01); check(maxDepth<kStack-1,"tree depth",maxDepth,kStack-1);
    printf("INFO mean steps %.1f, most %d, rebuild %.2f ms (%d), refit %.2f ms (%d)\n",steps/std::max(1l,rays),mostSteps,nb?tb/nb:0,nb,nr?tr/nr:0,nr); printf("%s\n",fails?"FAILED":"PASS"); return fails?1:0; }
