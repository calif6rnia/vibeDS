#include "fx/RayTracer.h"
#include "fx/RayTracerBvh.h"
#include "fx/RayTracerShaders.h"
#include "fx/PostShaders.h"
#include "frontend/glad/glad.h"
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <map>
#include <mutex>
#include <thread>
namespace duo {
namespace { struct Tex{ GLuint id=0; GLenum f=0; int w=0,h=0; }; double nowMs(){ return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); } }
struct RayTracer::Impl {
    static constexpr double kLimit=6.0; static constexpr int kTile=256; // ms a frame may cost; pixels per side of one dispatch
    bool ok=false,failed=false; std::string err; std::map<std::string,GLuint> prog; GLuint P=0,sN=0,sL=0,buf[5]{}; size_t texCap=0; Tex raw[2],hist[2][2],fil[2][2],rRaw[2],rHist[2][2],out; int cur=0,rcur=0; bool valid=false,rvalid=false; uint32_t seed=0;
    // tree builder
    rt::Geometry G; std::thread th; std::mutex m; std::condition_variable cv; const RenderScene* job=nullptr; float jobUnit=1; bool busy=false,quit=false,uploaded=false; double buildMs=0; uint64_t id=~0ull,gen=~0ull; float t=-1; bool still=false,frozen=false; int stillN=0; uint64_t stillKey=0; int lastLevel=0; bool mirrored=false,freed=true; int nodeCount=0;
    // cost
    GLuint q[20]{}; int qDiv[4]{}; bool qUsed[4]{}; int qi=0; bool timing=false; int div=4,blocked=0,maxLevel=3,level=0; double cost=0; int samples=0,skip=0;
    void loop(){ std::unique_lock l(m); for(;;){ cv.wait(l,[&]{return quit||job;}); if(quit)return; const RenderScene* s=job; job=nullptr; const float u=jobUnit; l.unlock(); const double a=nowMs(); G.update(*s,u); const double b=nowMs()-a; l.lock(); buildMs=b; busy=false; cv.notify_all(); } }
    void wait(){ if(!th.joinable())return; { std::unique_lock l(m); cv.wait(l,[&]{return !busy;}); } }
    bool init(){ if(ok||failed)return ok; const char* none=""; struct S{const char* n; const char* a,*b,*c;}; using namespace fxsh; const S src[]={{"light",kRtScene,none,kRtLight},{"acc",none,none,kRtAcc},{"blur",none,none,kRtBlur},{"up",none,none,kRtUp},{"reflect",kRtScene,kRtMirror,kRtReflect},{"mix","uniform vec3 uUp;\n",kRtMirror,kRtMix}};
        for(auto& s:src){ const char* v[5]={kCommon,kRtTile,s.a,s.b,s.c};
            GLuint c=glCreateShader(GL_COMPUTE_SHADER); glShaderSource(c,5,v,nullptr); glCompileShader(c); GLint k=0; glGetShaderiv(c,GL_COMPILE_STATUS,&k); char b[2048]={0}; if(!k)glGetShaderInfoLog(c,sizeof b,nullptr,b); GLuint p=glCreateProgram(); if(k){ glAttachShader(p,c); glLinkProgram(p); glGetProgramiv(p,GL_LINK_STATUS,&k); if(!k)glGetProgramInfoLog(p,sizeof b,nullptr,b); } glDeleteShader(c); prog[s.n]=p; if(!k){ err=std::string("ray tracing shader ")+s.n+": "+b; fprintf(stderr,"[error] %s\n",err.c_str()); failed=true; return false; } }
        glGenSamplers(1,&sN); glGenSamplers(1,&sL); for(GLuint s:{sN,sL}){ glSamplerParameteri(s,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE); glSamplerParameteri(s,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE); glSamplerParameteri(s,GL_TEXTURE_MIN_FILTER,s==sN?GL_NEAREST_MIPMAP_NEAREST:GL_LINEAR); glSamplerParameteri(s,GL_TEXTURE_MAG_FILTER,s==sN?GL_NEAREST:GL_LINEAR); }
        glGenBuffers(5,buf); glGenQueries(20,q); th=std::thread([this]{loop();}); return ok=true; }
    void tex(Tex& x,GLenum f,int w,int h){ if(x.id&&x.f==f&&x.w==w&&x.h==h)return; if(x.id)glDeleteTextures(1,&x.id); glGenTextures(1,&x.id); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,x.id); glTexStorage2D(GL_TEXTURE_2D,1,f,w,h); for(GLenum e:{GL_TEXTURE_MIN_FILTER,GL_TEXTURE_MAG_FILTER})glTexParameteri(GL_TEXTURE_2D,e,GL_LINEAR); /* what comes after may show the picture scaled */ x.f=f;x.w=w;x.h=h; }
    void drop(Tex& x){ if(x.id)glDeleteTextures(1,&x.id); x=Tex(); }
    GLint U(const char* n){ return glGetUniformLocation(P,n); } void i1(const char* n,int v){glUniform1i(U(n),v);} void f1(const char* n,float v){glUniform1f(U(n),v);} void f3(const char* n,Vec3 v){glUniform3f(U(n),v.x,v.y,v.z);} void m4(const char* n,const Mat4& v){glUniformMatrix4fv(U(n),1,0,v.m);}
    void in(int u,GLuint x,bool lin=false){ glActiveTexture(GL_TEXTURE0+u); glBindTexture(GL_TEXTURE_2D,x); glBindSampler(u,lin?sL:sN); } void img(int u,GLuint x,GLenum f){ glBindImageTexture(u,x,0,GL_FALSE,0,GL_WRITE_ONLY,f); }
    void use(const char* n,const View& v,int w,int h){ P=prog[n]; glUseProgram(P); glUniform2i(U("uSize"),w,h); glUniform2f(U("uPx"),1.f/w,1.f/h); m4("uProj",v.proj); m4("uInvProj",v.iproj); }
    void rays(const View& v){ m4("uToScene",v.toScene); i1("uNodes",nodeCount); f3("uSun",v.sun); f3("uUp",v.up); f1("uUnit",v.unit); f1("uSoft",.022f); glUniform1ui(U("uSeed"),seed); for(int i=0;i<5;i++)glBindBufferBase(GL_SHADER_STORAGE_BUFFER,4+i,buf[i]); }
    // In tiles, so that no single dispatch is long
    void go(int w,int h){ const GLint l=U("uTile"); for(int y=0;y<h;y+=kTile)for(int x=0;x<w;x+=kTile){ glUniform2i(l,x,y); glDispatchCompute((std::min(kTile,w-x)+7)/8,(std::min(kTile,h-y)+7)/8,1); stats.dispatches++; } glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT|GL_FRAMEBUFFER_BARRIER_BIT); }
    void put(int i,const void* p,size_t n){ glBindBuffer(GL_SHADER_STORAGE_BUFFER,buf[i]); glBufferData(GL_SHADER_STORAGE_BUFFER,GLsizeiptr(std::max<size_t>(n,64)),nullptr,GL_STREAM_DRAW); if(n)glBufferSubData(GL_SHADER_STORAGE_BUFFER,0,GLsizeiptr(n),p); }
    void upload(){ put(0,G.bvh.nodes.data(),G.bvh.nodes.size()*sizeof(rt::Node)); put(1,G.placed.data(),G.placed.size()*sizeof(rt::Tri)); put(2,G.placedAtt.data(),G.placedAtt.size()*sizeof(rt::Att)); nodeCount=G.placed.empty()?0:int(G.bvh.nodes.size());
        if(G.texUploaded!=G.texels.size()+G.mats.size()){ put(3,G.mats.data(),G.mats.size()*sizeof(rt::Mat)); put(4,G.texels.data(),G.texels.size()*4); G.texUploaded=G.texels.size()+G.mats.size(); } glBindBuffer(GL_SHADER_STORAGE_BUFFER,0); uploaded=true; }
    // Reads finished timers and picks the size of the pass: starts at a quarter, goes up only with room to spare, down as soon as the limit is passed.
    void judge(){ const int k=qi&3; if(qUsed[k]){ GLint av=0; glGetQueryObjectiv(q[(qDiv[k]&7)==3?16+k:k*2+1],GL_QUERY_RESULT_AVAILABLE,&av); if(!av)return; GLuint64 a=0,b=0; glGetQueryObjectui64v(q[k*2],GL_QUERY_RESULT,&a); glGetQueryObjectui64v(q[k*2+1],GL_QUERY_RESULT,&b); qUsed[k]=false; if(qDiv[k]==div*8+level){ double ms=(b-a)/1e6; if(level>2){ GLuint64 e=0,f=0; glGetQueryObjectui64v(q[12+k],GL_QUERY_RESULT,&e); glGetQueryObjectui64v(q[16+k],GL_QUERY_RESULT,&f); ms+=(f-e)/1e6; } cost=samples?cost+(ms-cost)*.2:ms; samples++; stats.ms=cost; GLuint64 c=0; glGetQueryObjectui64v(q[8+k],GL_QUERY_RESULT,&c); stats.traceMs=(c-a)/1e6; } }
        if(blocked)blocked--;
        if(!maxLevel){ if(!blocked){ maxLevel=1; samples=0; } return; }
        if(samples<8)return;
        auto change=[&]{ samples=0; valid=rvalid=false; stillN=0; };
        if(div<minDiv){ div=minDiv; change(); return; }
        if(cost>kLimit){ stats.stepDowns++; blocked=3600; if(div<4)div++; else maxLevel=level-1; /* 0: too slow even so, off for a minute */ change(); } else if(!blocked&&div>minDiv){ const double up=cost*double(div*div)/double((div-1)*(div-1)); if(up<kLimit*.6){ div--; change(); } } else if(!blocked&&div<=minDiv&&maxLevel<3&&cost<kLimit*.3)maxLevel++; }
    size_t bytes() const { size_t n=0; for(const Tex* x:{&raw[0],&raw[1],&hist[0][0],&hist[0][1],&hist[1][0],&hist[1][1],&fil[0][0],&fil[0][1],&fil[1][0],&fil[1][1],&rRaw[0],&rRaw[1],&rHist[0][0],&rHist[0][1],&rHist[1][0],&rHist[1][1],&out})if(x->id)n+=size_t(x->w)*x->h*8; return n+G.bvh.nodes.size()*64+G.placed.size()*96+G.texels.size()*4+G.mats.size()*16; }
    void accumulate(const View& v,Tex* r,Tex h[2][2],int& c,bool& ok2,int w,int hh,float mx){ const int n=c^1; use("acc",v,w,hh); i1("uReset",!ok2); i1("uStill",frozen); i1("uHasMotion",v.motion!=0); f1("uMax",frozen?64.f:still?4.f:mx); in(0,v.lin); in(1,v.motion); in(2,r[0].id); in(3,r[1].id); in(4,h[c][0].id); in(5,h[c][1].id); img(0,h[n][0].id,GL_RGBA16F); img(1,h[n][1].id,GL_RGBA16F); go(w,hh); c=n; ok2=true; }
};
RayTracer::RayTracer():d(new Impl){} 
RayTracer::~RayTracer(){ Impl& I=*d; if(I.th.joinable()){ { std::lock_guard l(I.m); I.quit=true; } I.cv.notify_all(); I.th.join(); } if(!I.ok)return; for(auto& p:I.prog)glDeleteProgram(p.second); for(Tex* x:{&I.raw[0],&I.raw[1],&I.hist[0][0],&I.hist[0][1],&I.hist[1][0],&I.hist[1][1],&I.fil[0][0],&I.fil[0][1],&I.fil[1][0],&I.fil[1][1],&I.rRaw[0],&I.rRaw[1],&I.rHist[0][0],&I.rHist[0][1],&I.rHist[1][0],&I.rHist[1][1],&I.out})I.drop(*x); glDeleteBuffers(5,I.buf); glDeleteQueries(20,I.q); glDeleteSamplers(1,&I.sN); glDeleteSamplers(1,&I.sL); }
std::string RayTracer::error() const { return d->err; }
void RayTracer::reset(){ d->valid=d->rvalid=false; d->stillN=0; d->id=~0ull; }
void RayTracer::idle(){ Impl& I=*d; if(!I.ok||I.freed)return; I.wait(); reset(); I.freed=true; I.uploaded=false; I.nodeCount=0; I.G.forget(); for(Tex* x:{&I.raw[0],&I.raw[1],&I.hist[0][0],&I.hist[0][1],&I.hist[1][0],&I.hist[1][1],&I.fil[0][0],&I.fil[0][1],&I.fil[1][0],&I.fil[1][1],&I.rRaw[0],&I.rRaw[1],&I.rHist[0][0],&I.rHist[0][1],&I.rHist[1][0],&I.rHist[1][1],&I.out})I.drop(*x); for(int i=0;i<5;i++)I.put(i,nullptr,0); glBindBuffer(GL_SHADER_STORAGE_BUFFER,0); stats.memMB=0; }
bool RayTracer::begin(const RenderScene& s,float unit,int level){ Impl& I=*d; if(!I.init()||s.vertices.empty())return false; I.timing=false; I.judge(); I.level=std::min(level,I.maxLevel); stats.level=I.level; if(!I.level)return false; I.mirrored=false; I.freed=false; I.still=I.id==s.sceneId&&I.t==s.t&&I.gen==s.generation&&I.uploaded; I.id=s.sceneId; I.t=s.t; I.gen=s.generation;
    if(!I.still){ I.stillN=0; I.uploaded=false; { std::lock_guard l(I.m); I.job=&s; I.jobUnit=unit; I.busy=true; } I.cv.notify_all(); } return true; }
bool RayTracer::light(const View& v,unsigned ao,unsigned sh,int aw,int ah){ Impl& I=*d; const double t0=nowMs(); I.wait(); stats.waitMs=nowMs()-t0; if(!I.uploaded)I.upload(); if(!I.nodeCount)return false; const int w=(v.w+I.div-1)/I.div,h=(v.h+I.div-1)/I.div; const int k=I.qi&3; I.timing=!I.qUsed[k]; if(I.timing)glQueryCounter(I.q[k*2],GL_TIMESTAMP);
    for(Tex* x:{&I.raw[0],&I.raw[1],&I.hist[0][0],&I.hist[0][1],&I.hist[1][0],&I.hist[1][1],&I.fil[0][0],&I.fil[0][1],&I.fil[1][0],&I.fil[1][1]}){ if(x->w!=w||x->h!=h){ I.valid=false; I.stillN=0; } I.tex(*x,GL_RGBA16F,w,h); }
    if(I.level!=I.lastLevel)I.valid=I.rvalid=false; I.lastLevel=I.level; uint64_t key=uint64_t(I.level)*31+w; auto add=[&](const float* f,int n){ for(int i=0;i<n;i++)key=rt::hmix(key,uint64_t(int64_t(std::lround(f[i]*2000)))); }; add(v.proj.m,16); add(v.toScene.m,16); add(&v.sun.x,3); I.frozen=I.still&&key==I.stillKey&&I.valid; if(!I.frozen)I.stillN=0; I.stillKey=key;
    // A picture that stands still is finished after 64 frames; after that nothing is traced any more.
    if(I.stillN<64){ I.seed++; I.use("light",v,w,h); I.rays(v); I.i1("uLevel",I.level); I.f1("uRadius",v.radius); I.in(0,v.lin); I.in(1,v.nrm); I.in(2,v.attr); I.img(0,I.raw[0].id,GL_RGBA16F); I.img(1,I.raw[1].id,GL_RGBA16F); I.go(w,h); if(I.timing)glQueryCounter(I.q[8+k],GL_TIMESTAMP); I.accumulate(v,I.raw,I.hist,I.cur,I.valid,w,h,20);
        const int n=I.level>1?4:2; Tex* a=I.hist[I.cur]; for(int i=0;i<n;i++){ Tex* o=I.fil[i&1]; I.use("blur",v,w,h); I.i1("uStep",1<<(i<3?i:0)); I.i1("uKeepS",i>1); I.in(0,v.lin); I.in(1,v.nrm); I.in(2,a[0].id); I.in(3,a[1].id); I.img(0,o[0].id,GL_RGBA16F); I.img(1,o[1].id,GL_RGBA16F); I.go(w,h); a=o; } if(I.frozen)I.stillN++; }
    I.use("up",v,aw,ah); I.i1("uDoA",I.level>1); I.f1("uBounce",2.4f); I.in(0,v.lin); I.in(1,v.nrm); I.in(2,I.fil[1][0].id); I.in(3,I.fil[1][1].id); I.img(0,ao,GL_RGBA16F); I.img(1,sh,GL_R16F); I.go(aw,ah); if(I.timing)glQueryCounter(I.q[k*2+1],GL_TIMESTAMP); return true; }
unsigned RayTracer::reflect(const View& v,unsigned lit){ Impl& I=*d; if(I.level<3||!I.nodeCount||!I.uploaded)return lit; I.mirrored=true; if(I.timing)glQueryCounter(I.q[12+(I.qi&3)],GL_TIMESTAMP); const int w=(v.w+I.div-1)/I.div,h=(v.h+I.div-1)/I.div; for(Tex* x:{&I.rRaw[0],&I.rRaw[1],&I.rHist[0][0],&I.rHist[0][1],&I.rHist[1][0],&I.rHist[1][1]}){ if(x->w!=w||x->h!=h)I.rvalid=false; I.tex(*x,GL_RGBA16F,w,h); } I.tex(I.out,GL_RGBA16F,v.w,v.h);
    if(I.stillN<64){ I.use("reflect",v,w,h); I.rays(v); I.f1("uInside",v.inside); I.f3("uSky",v.sky); I.f3("uGain",v.gain); I.in(0,v.lin); I.in(1,v.nrm); I.in(2,v.color,true); I.in(3,lit,true); I.in(4,v.attr); I.img(0,I.rRaw[0].id,GL_RGBA16F); I.img(1,I.rRaw[1].id,GL_RGBA16F); I.go(w,h); I.accumulate(v,I.rRaw,I.rHist,I.rcur,I.rvalid,w,h,10); }
    I.use("mix",v,v.w,v.h); I.f1("uInside",v.inside); I.f3("uUp",v.up); I.in(0,v.lin); I.in(1,v.nrm); I.in(2,v.color,true); I.in(3,lit); I.in(4,I.rHist[I.rcur][0].id); I.img(0,I.out.id,GL_RGBA16F); I.go(v.w,v.h); if(I.timing)glQueryCounter(I.q[16+(I.qi&3)],GL_TIMESTAMP); return I.out.id; }
void RayTracer::end(){ Impl& I=*d; I.wait(); if(!I.ok)return; if(I.timing){ const int k=I.qi&3; I.qUsed[k]=I.stillN<64&&(I.level<3||I.mirrored); I.qDiv[k]=I.div*8+I.level; I.qi++; I.timing=false; } for(int i=0;i<5;i++)glBindBufferBase(GL_SHADER_STORAGE_BUFFER,4+i,0);
    stats.level=I.level; stats.div=I.div; stats.triangles=int(I.G.placed.size()); stats.source=int(I.G.source); stats.buildMs=I.buildMs; stats.memMB=I.bytes()/1048576.0; stats.frames++; if(I.G.rebuilt&&!I.still)stats.rebuilds++; }
}
