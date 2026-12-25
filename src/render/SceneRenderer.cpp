// OWNER: render. See SceneRenderer.h.
#include "shared/LoadGl.h"
#include "frontend/glad/glad.h"
#include "render/SceneRenderer.h"
#include "render/Shaders.h"
#include "shared/PictureHold.h"
#include "scene/SceneProcessor.h"
#include "fx/TexturePipeline.h"
#include "fx/PostPipeline.h"
#include "profile/ProfileRuntime.h"
#include "profile/HiresText.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <unordered_map>
#include "scene/Tessellate.h"
#ifdef _WIN32
typedef int (__stdcall *WinProc)(); struct HINSTANCE__;
extern "C" { __declspec(dllimport) HINSTANCE__* __stdcall GetModuleHandleA(const char*); __declspec(dllimport) WinProc __stdcall GetProcAddress(HINSTANCE__*,const char*); }
static WinProc glProc(const char* n){ auto m=GetModuleHandleA("opengl32.dll"); auto f=m?reinterpret_cast<WinProc (__stdcall*)(const char*)>(reinterpret_cast<void*>(GetProcAddress(m,"wglGetProcAddress"))):nullptr; return f?f(n):nullptr; }
#endif
namespace duo {
namespace {
constexpr float kPi = 3.14159265358979f;
Mat4 mul(const Mat4& a, const Mat4& b){ Mat4 r; for(int c=0;c<4;c++)for(int i=0;i<4;i++){ float s=0; for(int k=0;k<4;k++)s+=a.m[k*4+i]*b.m[c*4+k]; r.m[c*4+i]=s; } return r; }
Mat4 trans(float x,float y,float z){ Mat4 r; r.m[12]=x; r.m[13]=y; r.m[14]=z; return r; }
Mat4 rot(Vec3 a, float deg){ float l=std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z); Mat4 r; if(l<1e-6f||deg==0) return r; a.x/=l;a.y/=l;a.z/=l;
    float c=std::cos(deg*kPi/180),s=std::sin(deg*kPi/180),t=1-c;
    r.m[0]=t*a.x*a.x+c; r.m[4]=t*a.x*a.y-s*a.z; r.m[8]=t*a.x*a.z+s*a.y; r.m[1]=t*a.x*a.y+s*a.z; r.m[5]=t*a.y*a.y+c; r.m[9]=t*a.y*a.z-s*a.x; r.m[2]=t*a.x*a.z-s*a.y; r.m[6]=t*a.y*a.z+s*a.x; r.m[10]=t*a.z*a.z+c; return r; }
float dot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;} Vec3 cross(Vec3 a,Vec3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
Vec3 sub(Vec3 a,Vec3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};} Vec3 scl(Vec3 a,float s){return {a.x*s,a.y*s,a.z*s};} float len(Vec3 a){return std::sqrt(dot(a,a));}
// P = K * V with K a canonical projection (camera at the origin, looking down -Z). Games that keep the camera in the
// projection matrix get a non-identity V. Returns false for orthographic matrices.
bool splitProjection(const Mat4& P, Mat4& K, Mat4& V){
    const float* m=P.m; Vec3 w{m[3],m[7],m[11]}; float lw=len(w); if(lw<1e-5f) return false;
    K=P; V=Mat4();
    Vec3 f=scl(w,1/lw); Vec3 X{m[0],m[4],m[8]}, Y{m[1],m[5],m[9]};
    Vec3 r=sub(X,scl(f,dot(X,f))); float lr=len(r); if(lr<1e-7f) return true; r=scl(r,1/lr);
    if(f.z<-0.99999f && std::fabs(r.x)>0.99999f && std::fabs(m[15])<1e-3f*lw && std::fabs(m[12])<1e-3f*lr && std::fabs(m[13])<1e-3f) return true;
    Vec3 u=sub(Y,scl(f,dot(Y,f))); u=sub(u,scl(r,dot(u,r))); float lu=len(u); if(lu<1e-7f) return true; u=scl(u,1/lu);
    if(dot(cross(r,u),scl(f,-1))<0) r=scl(r,-1);
    float det=dot(X,cross(Y,w)); if(std::fabs(det)<1e-9f) return true;
    float bx=-m[12],by=-m[13],bw=-m[15]; Vec3 c1=cross(Y,w),c2=cross(w,X),c3=cross(X,Y);
    Vec3 e{(bx*c1.x+by*c2.x+bw*c3.x)/det,(bx*c1.y+by*c2.y+bw*c3.y)/det,(bx*c1.z+by*c2.z+bw*c3.z)/det};
    V.m[0]=r.x;V.m[4]=r.y;V.m[8]=r.z; V.m[1]=u.x;V.m[5]=u.y;V.m[9]=u.z; V.m[2]=-f.x;V.m[6]=-f.y;V.m[10]=-f.z;
    V.m[12]=-dot(r,e);V.m[13]=-dot(u,e);V.m[14]=dot(f,e);
    Mat4 I; I.m[0]=r.x;I.m[1]=r.y;I.m[2]=r.z; I.m[4]=u.x;I.m[5]=u.y;I.m[6]=u.z; I.m[8]=-f.x;I.m[9]=-f.y;I.m[10]=-f.z; I.m[12]=e.x;I.m[13]=e.y;I.m[14]=e.z;
    K=mul(P,I); return true;
}
void rgb5(uint32_t c,float* o){ o[0]=(c&31)/31.f; o[1]=((c>>5)&31)/31.f; o[2]=((c>>10)&31)/31.f; }
}
struct Prog { GLuint id=0; std::unordered_map<std::string,GLint> u; GLint loc(const char* n){ auto i=u.find(n); if(i!=u.end()) return i->second; return u[n]=glGetUniformLocation(id,n); } };

// One job at a time beside the render thread: start() returns at once, wait() when the job is done.
struct SideJob { std::thread th; std::mutex m; std::condition_variable cv; std::function<void()> f; bool busy=false,quit=false;
    void start(std::function<void()> g){ wait(); { std::lock_guard l(m); f=std::move(g); busy=true; } if(!th.joinable()) th=std::thread([this]{ raiseThreadPriority(); std::unique_lock l(m); for(;;){ cv.wait(l,[&]{return quit||(busy&&f);}); if(quit) return; auto g=std::move(f); f=nullptr; l.unlock(); g(); l.lock(); busy=false; cv.notify_all(); } }); cv.notify_all(); }
    void wait(){ std::unique_lock l(m); cv.wait(l,[&]{return !busy;}); }
    bool waitUntil(std::chrono::steady_clock::time_point t){ std::unique_lock l(m); return cv.wait_until(l,t,[&]{return !busy;}); }
    ~SideJob(){ { std::lock_guard l(m); quit=true; } cv.notify_all(); if(th.joinable()) th.join(); } };
// Vertices and indices: written into permanently mapped memory by several threads, then copied by the graphics card into its own memory,
// where the picture, the geometry and the shadow pass read them. Three areas in turn, so nothing waits.
struct GeometryUpload {
    GLuint stage=0,vb=0,ib=0; char* map=nullptr; size_t area=0,vcap=0,icap=0; int k=0; GLsync used[3]{}; std::unique_ptr<WorkPool> pool; bool tried=false; typedef void (__stdcall *Storage)(GLenum,ptrdiff_t,const void*,GLbitfield); Storage storage=nullptr;
    void drop(){ for(auto& f:used) if(f){ glDeleteSync(f); f=nullptr; } if(stage){ glBindBuffer(GL_COPY_READ_BUFFER,stage); glUnmapBuffer(GL_COPY_READ_BUFFER); glBindBuffer(GL_COPY_READ_BUFFER,0); GLuint b[3]={stage,vb,ib}; glDeleteBuffers(3,b); } stage=vb=ib=0; map=nullptr; area=vcap=icap=0; }
    bool put(const std::vector<RVertex>& V,const std::vector<uint32_t>& I){
#ifdef _WIN32
        if(!tried){ tried=true; auto p=glProc("glBufferStorage"); if(!p) p=glProc("glBufferStorageARB"); storage=reinterpret_cast<Storage>(reinterpret_cast<void*>(p)); }
#endif
        if(!storage||V.empty()||I.empty()) return false; const size_t vn=V.size()*sizeof(RVertex), in=I.size()*4, need=((vn+255)&~size_t(255))+in;
        if(vn>vcap||in>icap||need>area){ if(vn>(96u<<20)||in>(48u<<20)) return false; drop(); vcap=(vn+vn/3+65535)&~size_t(65535); icap=(in+in/3+65535)&~size_t(65535); area=vcap+icap; GLuint b[3]; glGenBuffers(3,b); stage=b[0];vb=b[1];ib=b[2]; const GLbitfield fl=GL_MAP_WRITE_BIT|0x40|0x80; /* persistent, coherent */
            glBindBuffer(GL_COPY_READ_BUFFER,stage); storage(GL_COPY_READ_BUFFER,ptrdiff_t(area*3),nullptr,fl); map=(char*)glMapBufferRange(GL_COPY_READ_BUFFER,0,ptrdiff_t(area*3),fl); glBindBuffer(GL_COPY_WRITE_BUFFER,vb); storage(GL_COPY_WRITE_BUFFER,ptrdiff_t(vcap),nullptr,0); glBindBuffer(GL_COPY_WRITE_BUFFER,ib); storage(GL_COPY_WRITE_BUFFER,ptrdiff_t(icap),nullptr,0); if(!map){ drop(); storage=nullptr; return false; } }
        k=(k+1)%3; if(used[k]){ glClientWaitSync(used[k],GL_SYNC_FLUSH_COMMANDS_BIT,1000000000ull); glDeleteSync(used[k]); used[k]=nullptr; }
        char* to=map+area*k; const char* v=(const char*)V.data(); const char* i=(const char*)I.data(); const size_t io=(vn+255)&~size_t(255), part=512u<<10; const int nv=int((vn+part-1)/part), ni=int((in+part-1)/part); if(!pool) pool=std::make_unique<WorkPool>();
        pool->run(nv+ni,[&](int n){ if(n<nv) memcpy(to+n*part,v+n*part,std::min(part,vn-n*part)); else { n-=nv; memcpy(to+io+n*part,i+n*part,std::min(part,in-n*part)); } });
        glBindBuffer(GL_COPY_READ_BUFFER,stage); glBindBuffer(GL_COPY_WRITE_BUFFER,vb); glCopyBufferSubData(GL_COPY_READ_BUFFER,GL_COPY_WRITE_BUFFER,ptrdiff_t(area*k),0,ptrdiff_t(vn)); glBindBuffer(GL_COPY_WRITE_BUFFER,ib); glCopyBufferSubData(GL_COPY_READ_BUFFER,GL_COPY_WRITE_BUFFER,ptrdiff_t(area*k+io),0,ptrdiff_t(in)); glBindBuffer(GL_COPY_READ_BUFFER,0); glBindBuffer(GL_COPY_WRITE_BUFFER,0);
        used[k]=glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0); return true; } };

struct SceneRenderer::Impl {
    SideJob side,look; bool compBusy=false; GeometryUpload geo; bool split=false; GLuint fGeo=0; float shiftX=0,shiftY=0;
    bool ok=false; std::string error;
    SceneProcessor proc; TexturePipeline tex; PostPipeline post;
    Prog pScene, pResolve, pComp, pLayer, pJoin, pSpr, pRear, pLine, pHold; GLuint rearTex[2]{}; uint64_t rearScene=~0ull,rearGen=~0ull; int resolveSamples=-1;
    GLuint vao=0,vbo=0,ibo=0,evao=0,svao=0,svbo=0;
    // targets
    int w=0,h=0,ms=0; GLuint fMs=0, tMs[7]{}, fRes=0, tRes[5]{}, tOut[3]{}; // tOut: outlines, colour of the first surface, colour and distance of the rest
    // Automatic 3D resolution: the smallest whole multiple that reaches the height of the picture. When the graphics card needs most of the time between
    // two pictures for more than a second it goes one step down, and up again only with plenty to spare. Two changes are at least 4 seconds apart.
    // The time of the card only counts when it really fills the time between two pictures: an idle card lowers its clock and then looks slow.
    int aNow=0,aCap=8,aBad=99; double aWait=30,aPrev=0,aGap=0,aLast=0,aMs=-1,aSlow=0,aFast=0,aBadAt=0;
    int autoScale(int outH,double budget){ const int want=std::clamp((int)std::ceil(outH/192.0-0.02),1,8); if(budget<=0) return want; // same picture every time
        const double t=std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); if(!aNow){ aLast=aPrev=t; return aNow=want; }
        const double gap=std::min((t-aPrev)*1000,100.0); aPrev=t; aGap=aGap>0?aGap+(gap-aGap)*0.04:gap;
        if(t-aLast>1){ const double g=std::max(0.0,gpuMs-gpuPart[1])+testGpuMs; /* without the upload: it does not depend on the resolution, and the time the card waits for the processor is counted there */ aMs=aMs<0?g:aMs+(g-aMs)*0.04; const double k=double(aNow+1)/aNow, next=aMs*(0.4+0.6*k*k); // more than half of the time grows with the area
            if(aMs<std::max(budget*0.8,aGap*0.75)) aSlow=t; if(aNow>=want||next>std::max(budget*0.6,aGap*0.65)||(aNow+1>=aBad&&t-aBadAt<aWait)) aFast=t;
            if(t-aLast>4){ if(aNow>2&&t-aSlow>1.2){ if(aNow==aBad) aWait=std::min(aWait*2,900.0); /* tried again in vain: longer pauses, no swinging to and fro */ aCap=aNow-1; aBad=aNow; aBadAt=t; } else if(aCap<want&&t-aFast>4) aCap=aNow+1; } } else aSlow=aFast=t;
        const int to=std::min(want,std::max(aCap,2)); if(to!=aNow&&t-aLast>4){ aNow=to; aLast=t; aMs=-1; } return aNow; }
    struct Screen { GLuint above=0,below=0,side=0; uint64_t frame=~0ull,gen=~0ull; const void* pkt=nullptr; const void* ov=nullptr; int kind=-1; std::shared_ptr<const Overlay2D> overlay; std::vector<float> lines; std::vector<uint32_t> hadA,hadB; int hadKind=-1; uint32_t version=0; /* the uploaded layers, counted up when they change */ int dx0=0,dx1=256,dy0=0,dy1=192; /* DS pixels that changed since lay was drawn */ GLuint lay[2]{},layFbo=0; int lw=0,lh=0; struct LayKey{ uint32_t v=0; float wide=0,top=0; int f=-1,has3D=-1; bool operator==(const LayKey&) const=default; } layKey; /* the layers in output size */
                    GLuint out=0,fbo=0; int ow=0,oh=0; float aspect=4.f/3; bool hiresValid=false; std::vector<uint32_t> lastFinal; uint64_t hiresFrame=0; PictureHold hold; GLuint holdTex=0,photoTex=0,rawTex=0; int hw=0,hh=0,rw=0,rh=0; bool raw=false; /* rawTex: the last live picture before the colour grading */ uint64_t photoHash=0; bool kept=false; /* the last live picture is in holdTex */ std::vector<LetterLine> writing; /* lines of text on it */ } scr[2];
    GLuint compTex=0; int compW=0,compH=0; ComposeLayer comp; const void* compPkt=nullptr; uint64_t compFrame=~0ull; GLuint skyTex=0; const void* skyPkt=nullptr; uint64_t skyFrame=~0ull; // joined upper screen
    static constexpr int kP=Output::kParts,kQ=kP+1; GLuint queries[4*kQ]{}; int qi=0; bool qUsed[4]{}; double gpuMs=0, cpuPart[kP]{}, gpuPart[kP]{}; std::chrono::steady_clock::time_point tMark; int lastMark=0; uint32_t qMask[4]{};
    // Ends part i (they run in this order) on both clocks. Timestamps are read four frames later, so nothing waits for them.
    void mark(int i){ auto n=std::chrono::steady_clock::now(); cpuPart[i]+=std::chrono::duration<double,std::milli>(n-tMark).count(); tMark=n; if(i+1<=lastMark) return; glQueryCounter(queries[(qi&3)*kQ+i+1],GL_TIMESTAMP); qMask[qi&3]|=2u<<i; lastMark=i+1; }
    std::vector<Mat4> prevVP; uint64_t prevGen=0; bool havePrev=false; float pivot=0; Vec3 up{0,1,0}; bool upSet=false; int maxSamples=4, maxTex=8192;
    GLint savedFbo=0, savedVp[4]{};
    int draws=0; double buildMs=0,subMs=0,postMs=0; // CPU times of the last frame

    GLuint compile(GLenum t,const std::string& src){ GLuint s=glCreateShader(t); const char* p=src.c_str(); glShaderSource(s,1,&p,nullptr); glCompileShader(s); GLint k=0; glGetShaderiv(s,GL_COMPILE_STATUS,&k);
        if(!k){ char b[4096]; glGetShaderInfoLog(s,sizeof b,nullptr,b); error+=b; fprintf(stderr,"[render] shader error: %s\n",b); } return s; }
    void link(Prog& p,const std::string& vs,const std::string& fs){ if(p.id) glDeleteProgram(p.id); p.u.clear(); GLuint a=compile(GL_VERTEX_SHADER,rsh::kHead+vs),b=compile(GL_FRAGMENT_SHADER,rsh::kHead+fs); p.id=glCreateProgram(); glAttachShader(p.id,a); glAttachShader(p.id,b); glLinkProgram(p.id);
        GLint k=0; glGetProgramiv(p.id,GL_LINK_STATUS,&k); if(!k){ char l[4096]; glGetProgramInfoLog(p.id,sizeof l,nullptr,l); error+=l; fprintf(stderr,"[render] link error: %s\n",l); } glDeleteShader(a); glDeleteShader(b); }
    bool init(){
        if(ok) return true; if(!loadGl()){ error="OpenGL functions could not be loaded"; return false; }
        if(!GLAD_GL_VERSION_4_3){ error="OpenGL 4.3 is required"; return false; }
        std::string fs=rsh::kSceneFS; const char* mark="//FLATTEN//"; fs.replace(fs.find(mark),strlen(mark),PostPipeline::glslFlattenVertexColour());
        link(pScene,rsh::kSceneVS,fs); for(auto [p,v]:{std::pair{&pComp,"#define LAYERS 0\n"},std::pair{&pLayer,"#define LAYERS 1\n"},std::pair{&pJoin,"#define LAYERS 2\n"}}) link(*p,rsh::kFullVS,std::string(v)+rsh::kCompFS); link(pSpr,rsh::kSprVS,rsh::kSprFS); link(pRear,rsh::kFullVS,rsh::kRearFS); link(pLine,rsh::kLineVS,rsh::kLineFS); link(pHold,rsh::kFullVS,rsh::kHoldFS); gOverlaySpriteTextures=true; // HiSprite::tex is drawn below
        if(!error.empty()) return false;
        glGetIntegerv(GL_MAX_SAMPLES,&maxSamples); GLint m2=4; glGetIntegerv(GL_MAX_INTEGER_SAMPLES,&m2); maxSamples=std::min(maxSamples,m2); glGetIntegerv(GL_MAX_COLOR_TEXTURE_SAMPLES,&m2); maxSamples=std::min(maxSamples,m2); glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxTex);
        glGenVertexArrays(1,&vao); glGenVertexArrays(1,&evao); glGenVertexArrays(1,&svao); glGenBuffers(1,&vbo); glGenBuffers(1,&ibo); glGenBuffers(1,&svbo);
        glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER,vbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);
        for(int i=0;i<5;i++) glEnableVertexAttribArray(i); attribs(vbo);
        glBindVertexArray(svao); glBindBuffer(GL_ARRAY_BUFFER,svbo); for(int i=0;i<3;i++){ glEnableVertexAttribArray(i); glVertexAttribPointer(i,4,GL_FLOAT,GL_FALSE,48,(void*)(size_t)(16*i)); glVertexAttribDivisor(i,1); }
        glBindVertexArray(0); glGenQueries(4*kQ,queries);
        auto mk=[&](GLuint& t,int w,int h,GLenum f){ glGenTextures(1,&t); glBindTexture(GL_TEXTURE_2D,t); glTexStorage2D(GL_TEXTURE_2D,1,f,w,h); flt(GL_LINEAR); };
        for(auto& s:scr){ mk(s.above,256,192,GL_RGBA8); mk(s.below,256,192,GL_RGBA8); mk(s.side,2,192,GL_RGBA8); }
        std::string pe; post.init(&pe); if(!pe.empty()) fprintf(stderr,"[render] post: %s\n",pe.c_str());
        { GLint fl=0; glGetIntegerv(GL_CONTEXT_FLAGS,&fl); thickLines=!(fl&GL_CONTEXT_FLAG_FORWARD_COMPATIBLE_BIT); }
        ok=error.empty(); return ok;
    }
    static void attribs(GLuint b){ glBindBuffer(GL_ARRAY_BUFFER,b); const int n[5]={3,3,3,2,4}; const size_t off[5]={offsetof(RVertex,pos),offsetof(RVertex,prev),offsetof(RVertex,normal),offsetof(RVertex,uv),offsetof(RVertex,color)}; for(int i=0;i<5;i++) glVertexAttribPointer(i,n[i],GL_FLOAT,GL_FALSE,sizeof(RVertex),(void*)off[i]); }
    static void flt(GLenum f){ glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,f); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,f); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE); }
    ~Impl(){ side.wait(); look.wait(); if(!ok) return; geo.drop(); glDeleteTextures(2,rearTex); if(heldMot) glDeleteTextures(1,&heldMot); if(atlasTex) glDeleteTextures(1,&atlasTex); for(auto& e:icons) glDeleteTextures(1,&e.second); for(Prog* p:{&pScene,&pResolve,&pComp,&pLayer,&pJoin,&pSpr,&pRear,&pLine,&pHold}) if(p->id) glDeleteProgram(p->id); GLuint va[3]={vao,evao,svao},b[3]={vbo,ibo,svbo}; glDeleteVertexArrays(3,va); glDeleteBuffers(3,b); glDeleteQueries(4*kQ,queries); freeTargets();
        for(auto& s:scr){ GLuint t[9]={s.above,s.below,s.side,s.out,s.lay[0],s.lay[1],s.holdTex,s.photoTex,s.rawTex}; glDeleteTextures(9,t); if(s.fbo) glDeleteFramebuffers(1,&s.fbo); if(s.layFbo) glDeleteFramebuffers(1,&s.layFbo); } if(compTex) glDeleteTextures(1,&compTex); if(skyTex) glDeleteTextures(1,&skyTex); }
    void freeTargets(){ glDeleteTextures(7,tMs); glDeleteTextures(5,tRes); glDeleteTextures(3,tOut); memset(tOut,0,sizeof tOut); if(fMs) glDeleteFramebuffers(1,&fMs); if(fRes) glDeleteFramebuffers(1,&fRes); if(fGeo) glDeleteFramebuffers(1,&fGeo); fGeo=0; memset(tMs,0,sizeof tMs); memset(tRes,0,sizeof tRes); fMs=fRes=0; w=h=0; }
    // With many samples only colour, fog depth and edge id are drawn multisampled. Normals, motion, attributes and depth, of which the effects read
    // one sample, get their own pass with one sample per pixel at the place of sample 0. That saves half the memory and most of the write work.
    void targets(int W,int H,int samples){
        const bool sp=samples>=4&&(double)W*H*samples>16e6&&!(oldWay&2);
        if(W==w&&H==h&&samples==ms&&sp==split) return; const bool sameView=havePrev&&w>0&&h>0&&std::fabs(float(W)/H-float(w)/h)<0.01f; freeTargets(); w=W;h=H;ms=samples; split=sp; havePrev=sameView; /* only another resolution: the camera goes on smoothly */
        const GLenum f[7]={GL_RGBA8,GL_RGBA16F,GL_RG16F,GL_R32UI,GL_R32F,GL_RG8,GL_DEPTH32F_STENCIL8}; bool M=ms>1; GLenum tg=M?GL_TEXTURE_2D_MULTISAMPLE:GL_TEXTURE_2D;
        glGenFramebuffers(1,&fMs); glBindFramebuffer(GL_FRAMEBUFFER,fMs); glGenTextures(7,tMs); GLenum bufs[7];
        for(int i=0;i<7;i++){ if(split&&i>=1&&i<=3){ glDeleteTextures(1,&tMs[i]); tMs[i]=0; bufs[i]=GL_NONE; continue; } glBindTexture(tg,tMs[i]); if(M) glTexStorage2DMultisample(tg,ms,f[i],W,H,GL_TRUE); else { glTexStorage2D(tg,1,f[i],W,H); flt(GL_NEAREST); }
            glFramebufferTexture2D(GL_FRAMEBUFFER,i<6?GL_COLOR_ATTACHMENT0+i:GL_DEPTH_STENCIL_ATTACHMENT,tg,tMs[i],0); if(i<6) bufs[i]=GL_COLOR_ATTACHMENT0+i; }
        glDrawBuffers(6,bufs); if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) fprintf(stderr,"[render] scene framebuffer incomplete %dx%d x%d\n",W,H,ms); if(split){ GLfloat p[2]={.5f,.5f}; glGetMultisamplefv(GL_SAMPLE_POSITION,0,p); shiftX=.5f-p[0]; shiftY=.5f-p[1]; }
        const GLenum g[5]={GL_RGBA8,GL_RGBA16F,GL_RG16F,GL_R32UI,GLenum(split?GL_DEPTH32F_STENCIL8:GL_DEPTH_COMPONENT32F)}; glGenFramebuffers(1,&fRes); glBindFramebuffer(GL_FRAMEBUFFER,fRes); glGenTextures(5,tRes);
        for(int i=0;i<5;i++){ glBindTexture(GL_TEXTURE_2D,tRes[i]); glTexStorage2D(GL_TEXTURE_2D,1,g[i],W,H); flt(i==0||i==2?GL_LINEAR:GL_NEAREST); if(!split||!i) glFramebufferTexture2D(GL_FRAMEBUFFER,i<4?GL_COLOR_ATTACHMENT0+i:GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,tRes[i],0); }
        glGenTextures(3,tOut); for(int i=0;i<3;i++){ glBindTexture(GL_TEXTURE_2D,tOut[i]); glTexStorage2D(GL_TEXTURE_2D,1,i<2?GL_RGBA8:GL_R32F,W,H); flt(GL_NEAREST); glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT4+i,GL_TEXTURE_2D,tOut[i],0); }
        for(int i=0;i<7;i++) bufs[i]=split&&i>=1&&i<=3?GL_NONE:GL_COLOR_ATTACHMENT0+i; glDrawBuffers(7,bufs); if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) fprintf(stderr,"[render] resolve framebuffer incomplete\n");
        if(split){ glGenFramebuffers(1,&fGeo); glBindFramebuffer(GL_FRAMEBUFFER,fGeo); const GLenum b[6]={GL_NONE,GL_COLOR_ATTACHMENT1,GL_COLOR_ATTACHMENT2,GL_COLOR_ATTACHMENT3,GL_NONE,GL_NONE}; for(int i=1;i<5;i++) glFramebufferTexture2D(GL_FRAMEBUFFER,i<4?GL_COLOR_ATTACHMENT0+i:GL_DEPTH_STENCIL_ATTACHMENT,GL_TEXTURE_2D,tRes[i],0); glDrawBuffers(6,b); if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) fprintf(stderr,"[render] geometry framebuffer incomplete\n"); }
        const int rk=ms*2+split; if(resolveSamples!=rk){ resolveSamples=rk; char d[64]; snprintf(d,sizeof d,"#define SAMPLES %d\n#define SPLIT %d\n",std::max(1,ms),int(split)); link(pResolve,rsh::kFullVS,std::string(d)+rsh::kResolveFS); }
    }
    // Depth of the surface under the centre of the picture, used as the orbit / dolly-zoom subject.
    float pickPivot(const RenderScene& s,const std::vector<Mat4>& V,const std::vector<Mat4>& K,const std::vector<char>& persp){
        float best=1e30f;
        for(auto& d:s.draws){ if(d.flags&(RD_Ortho|RD_Translucent|RD_Sky|RD_ShadowMask|RD_Shadow)) continue; if(d.proj>=(int)V.size()||!persp[d.proj]) continue;
            const float* v=V[d.proj].m; const float* k=K[d.proj].m; bool id=v[0]==1&&v[5]==1&&v[10]==1&&v[12]==0&&v[13]==0&&v[14]==0;
            for(uint32_t i=d.firstIndex;i+2<d.firstIndex+d.indexCount;i+=3){ float x[3],y[3],z[3]; bool skip=false;
                for(int c=0;c<3;c++){ const float* p=s.vertices[s.indices[i+c]].pos; float X=p[0],Y=p[1],Z=p[2]; if(!id){ float a=v[0]*X+v[4]*Y+v[8]*Z+v[12],b=v[1]*X+v[5]*Y+v[9]*Z+v[13]; Z=v[2]*X+v[6]*Y+v[10]*Z+v[14]; X=a;Y=b; }
                    float w=k[11]*Z+k[15]; if(w<=1e-4f){skip=true;break;} x[c]=(k[0]*X+k[8]*Z)/w; y[c]=(k[5]*Y+k[9]*Z)/w; z[c]=-Z; }
                if(skip) continue; float a=x[1]*y[2]-x[2]*y[1],b=x[2]*y[0]-x[0]*y[2],c=x[0]*y[1]-x[1]*y[0]; if(!((a>=0&&b>=0&&c>=0)||(a<=0&&b<=0&&c<=0))) continue; float t=a+b+c; if(t==0) continue;
                float iz=(a/z[0]+b/z[1]+c/z[2])/t; if(iz>0) best=std::min(best,1/iz); } }
        return best<1e29f?best:0;
    }
    struct Frame { std::vector<Mat4> V,K,VP,view; std::vector<char> persp; std::vector<GLuint> texIds; std::vector<float> white; std::vector<char> wide; } fr;
    int mainProj=0;
    const RenderScene* rs=nullptr;

    // Renders the 3D layer. Returns the final scene texture (straight alpha, bottom-left origin).
    GLuint renderScene(const Request& r,const PacketPtr& prev,const PacketPtr& cur,float aspect,int outH,int above=0){ // aspect: of the 192 lines without `above`
        const Settings& s=*r.s; auto t0=std::chrono::steady_clock::now(); const RenderScene& S=proc.build(prev,cur,r.t,s,r.profile); rs=&S; buildMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count(); mark(0); if(!S.src) return 0; const CapScene& cs=*S.src;
        int scale=s.gfx_scale>0?std::min(s.gfx_scale,8):autoScale(outH,r.budgetMs); int H=192*scale, W=(int)std::lround(H*aspect); if(W&1)W++; int lim=std::min(maxTex,8192); if(W>lim){ H=(int)(H*(double)lim/W)&~1; W=lim; }
        const int H0=H; if(above>0) H+=(int)std::lround(H*above/192.0); const float yk=float(H0)/H; // H0: height of the DS picture, H: with the lines above it
        int smp=s.gfx_msaa>=8?8:s.gfx_msaa>=4?4:s.gfx_msaa>=2?2:0; smp=std::min(smp,maxSamples); while(smp>2&&(double)W*H*smp>36e6) smp/=2; if((double)W*H*std::max(smp,1)>50e6) smp=0; if(smp<2) smp=0;
        targets(W,H,smp);
        // ---- camera
        size_t np=S.projections.size(); fr.V.assign(np,Mat4());fr.K=fr.V;fr.VP=fr.V;fr.view=fr.V;fr.persp.assign(np,0); std::vector<uint32_t>& cnt=projCount; cnt.assign(np,0);
        for(size_t i=0;i<np;i++) fr.persp[i]=splitProjection(S.projections[i],fr.K[i],fr.V[i]);
        for(auto& d:S.draws) if(d.proj>=0&&d.proj<(int)np&&!(d.flags&RD_Ortho)) cnt[d.proj]+=d.indexCount;
        mainProj=0; for(size_t i=0;i<np;i++) if(cnt[i]>cnt[mainProj]||(!fr.persp[mainProj]&&fr.persp[i])) mainProj=(int)i;
        CameraParams c=r.cam; float zoom=(float)(c.zoom*s.cam_zoom);
        if(r.profile&&r.profile->enabled){ const auto& p=*r.profile; const CameraParams& q=p.camera; // defaults add to the request; limits keep the edge of the built world out of view
            zoom=std::clamp(zoom*q.zoom,std::min(p.camZoomMin,p.camZoomMax),std::max(p.camZoomMin,p.camZoomMax)); c.perspective+=q.perspective; c.roll+=q.roll; c.panX+=q.panX; c.panY+=q.panY; c.dolly+=q.dolly; if(c.pivotDistance<=0) c.pivotDistance=q.pivotDistance;
            c.yaw=std::clamp(c.yaw+q.yaw,std::min(p.camYawMin,p.camYawMax),std::max(p.camYawMin,p.camYawMax)); c.pitch=std::clamp(c.pitch+q.pitch,std::min(p.camPitchMin,p.camPitchMax),std::max(p.camPitchMin,p.camPitchMax)); }
        zoom=std::clamp(zoom,0.1f,10.f); float per=std::clamp((float)(c.perspective+s.cam_perspective),-1.f,1.f);
        bool moved=per!=0||c.yaw!=0||c.pitch!=0||c.roll!=0||c.panX!=0||c.panY!=0||c.dolly!=0; bool cut=S.cut||S.generation!=prevGen||!havePrev;
        Mat4 C; float k=1,nearCut=0;
        if(moved){ float D=c.pivotDistance; if(D<=0){ float q=pickPivot(S,fr.V,fr.K,fr.persp); if(q>0) pivot=(pivot<=0||cut)?q:pivot+(q-pivot)*0.12f; D=pivot>0?pivot:10.f; }
            k=per>=0?1-0.72f*per:1-1.5f*per; Vec3 wu=post.worldUp(); if(!(len(wu)>0.5f&&wu.y>0.25f)) wu={0,1,0}; if(!upSet||cut){ up=wu; upSet=true; } else up={up.x+(wu.x-up.x)*.1f,up.y+(wu.y-up.y)*.1f,up.z+(wu.z-up.z)*.1f};
            Mat4 R=mul(rot({0,0,1},-c.roll),mul(rot({1,0,0},c.pitch),rot(up,-c.yaw)));
            if(k<1) nearCut=(1-k)/(2.2f-k)*k*D; // a camera moved towards the subject: new models closer than this would be drawn more than 2.2 times larger
            C=mul(trans(-c.panX,-c.panY,c.dolly-k*D),mul(R,trans(0,0,D))); }
        uint64_t photo=photoOf?photoOf->photoHash:0; if(photo){ bool in=false; for(auto& d:S.draws) in|=d.texture&&d.texture->hash==photo; if(!in) photo=0; } float widen=photo?1.f:(4.f/3)/aspect; auto raise=[&](Mat4& K){ if(H!=H0) for(int j=0;j<4;j++) K.m[j*4+1]=K.m[j*4+1]*yk+K.m[j*4+3]*(yk-1); }; // the same view with more picture at the top
        for(size_t i=0;i<np;i++){ if(!fr.persp[i]){ fr.view[i]=Mat4(); fr.VP[i]=fr.K[i]=S.projections[i]; continue; }
            fr.view[i]=mul(C,fr.V[i]); for(int j=0;j<4;j++){ fr.K[i].m[j*4]*=zoom*k; fr.K[i].m[j*4+1]*=zoom*k; } }
        // ---- upload
        glBindVertexArray(vao); GLuint useV=vbo,useI=ibo; if(!(oldWay&1)&&geo.put(S.vertices,S.indices)){ useV=geo.vb; useI=geo.ib; attribs(useV); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,useI); } else {
        attribs(vbo); glBufferData(GL_ARRAY_BUFFER,std::max<size_t>(1,S.vertices.size())*sizeof(RVertex),S.vertices.empty()?nullptr:S.vertices.data(),GL_STREAM_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo); glBufferData(GL_ELEMENT_ARRAY_BUFFER,std::max<size_t>(1,S.indices.size())*4,S.indices.empty()?nullptr:S.indices.data(),GL_STREAM_DRAW); }
        // A cut-out picture (fence, plant) that is shown once only must not repeat: its lowest row would come back as a thin line above its upper edge.
        if(s.gfx_remaster&&s.gfx_texfilter>0) for(auto& q:const_cast<std::vector<RDraw>&>(S.draws)){ if(!q.texture||!q.texture->hasAlpha||!(q.texParam&0x30000)||q.indexCount>3000) continue; bool one[2]={true,true}; for(uint32_t k=q.firstIndex;k<q.firstIndex+q.indexCount&&(one[0]||one[1]);k++){ const float* uv=S.vertices[S.indices[k]].uv; for(int a=0;a<2;a++) one[a]&=uv[a]>=-.004f&&uv[a]<=1.004f; } for(int a=0;a<2;a++) if(one[a]) q.texParam&=~((1u<<(16+a))|(1u<<(18+a))); }
        glActiveTexture(GL_TEXTURE0); if(cs.dispCnt&1) tex.prepare(S,s,r.profile); fr.texIds.resize(S.draws.size()); fr.white.assign(S.draws.size(),1.f); fr.wide.assign(S.draws.size(),0);
        for(size_t i=0;i<S.draws.size();i++){ auto& d=S.draws[i]; fr.texIds[i]=d.texture&&(cs.dispCnt&1)?tex.get(d.texture,d.texParam,s,r.profile,d.flags&RD_Sprite):0; if(s.gfx_vertex_ao&&!(d.flags&(RD_Lit|RD_Ortho))) fr.white[i]=white(S,d);
            bool full=d.viewport[2]>=256&&d.viewport[0]<=0; bool ps=d.proj>=0&&d.proj<(int)np&&fr.persp[d.proj]&&!(d.flags&RD_Ortho); fr.wide[i]=ps&&full;
            if(!ps&&full&&(d.flags&RD_Sky||!d.texture)&&d.indexCount<=600&&d.proj<(int)np){ // full-width plain quads (fades, skies) cover the sides too
                const float* m=S.projections[d.proj].m; float lo=9,hi=-9; for(uint32_t q=d.firstIndex;q<d.firstIndex+d.indexCount;q++){ const float* p=S.vertices[S.indices[q]].pos; float w=m[3]*p[0]+m[7]*p[1]+m[11]*p[2]+m[15]; float x=(m[0]*p[0]+m[4]*p[1]+m[8]*p[2]+m[12])/(w!=0?w:1); lo=std::min(lo,x);hi=std::max(hi,x);} if(lo<=-0.985f&&hi>=0.985f) fr.wide[i]=1; }
            if(photo&&d.texture&&d.texture->hash==photo){ fr.texIds[i]=photoOf->photoTex; fr.wide[i]=full; const_cast<RDraw&>(d).flags|=RD_Sky; } } // the light is already in the photo
        // The look at the scene for the lighting (ground, scale, sun) runs beside the drawing.
        static const bool fullAnalysis=getenv("DUO_FX_FULL"); Mat4 lightK; if(np){ lightK=fr.K[mainProj]; if(fr.persp[mainProj]) { for(int j=0;j<4;j++) lightK.m[j*4]*=widen; raise(lightK); } if(auto job=post.prepare(S,s,lightK,fr.view[mainProj],W,H,!fullAnalysis)) look.start(std::move(job)); }
        mark(1);
        const bool hl=cs.dispCnt&2, atest=cs.dispCnt&4, blend=cs.dispCnt&8, fog=cs.dispCnt&0x80, edge=cs.dispCnt&0x20; const float hs=H0/192.f; bool samePrev=!cut&&prevVP.size()==np; curVP.assign(np*2,Mat4()); prevVP.resize(np);
        for(int pass=split?0:1;pass<2;pass++){ const bool geoPass=pass==0; const float sx=geoPass?shiftX:0,sy=geoPass?shiftY:0;
        // ---- clear
        glBindFramebuffer(GL_FRAMEBUFFER,geoPass?fGeo:fMs); glViewport(0,0,W,H); glDisable(GL_SCISSOR_TEST); glDisable(GL_CULL_FACE); if(smp) glEnable(GL_MULTISAMPLE); for(int i=0;i<6;i++) glColorMaski(i,1,1,1,1); glDepthMask(1); glStencilMask(0xFF);
        glDisable(GL_BLEND); glPolygonMode(GL_FRONT_AND_BACK,GL_FILL); glDepthRange(0,1); if(geoPass) glDisable(GL_MULTISAMPLE);
        uint32_t ca=cs.clearAttr1; float cc[4]; rgb5(ca,cc); cc[3]=((ca>>16)&31)/31.f; for(int i=0;i<3;i++) cc[i]*=cc[3]; uint32_t cid=(ca>>24)&63; uint32_t cz=cs.clearAttr2&0x7FFF; bool wb=cs.swapFlags&2;
        float zc=(cz>=0x7FFF||wb)?1.f:((cz*0x200)+0x1FF)/16777216.f, zero[4]{}, dsc[4]={((cz*0x200)+0x1FF)/16777216.f,0,0,0}, aux[4]={cid/63.f,(ca>>15&1)?1.f:0.f,0,0}; GLuint at[4]={AF_Sky,0,0,0};
        glClearBufferfv(GL_COLOR,0,cc); glClearBufferfv(GL_COLOR,1,zero); glClearBufferfv(GL_COLOR,2,zero); glClearBufferuiv(GL_COLOR,3,at); glClearBufferfv(GL_COLOR,4,dsc); glClearBufferfv(GL_COLOR,5,aux); glClearBufferfi(GL_DEPTH_STENCIL,0,zc,(GLint)cid);
        if((cs.dispCnt&(1<<14))&&cs.rearColor.size()==65536&&cs.rearDepth.size()==65536){
            glActiveTexture(GL_TEXTURE0); if(!rearTex[0]){ glGenTextures(2,rearTex); for(int i=0;i<2;i++){ glBindTexture(GL_TEXTURE_2D,rearTex[i]); glTexStorage2D(GL_TEXTURE_2D,1,i?GL_R16UI:GL_RGBA8,256,256); flt(i?GL_NEAREST:GL_LINEAR); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT); } }
            if(rearScene!=cs.sceneId||rearGen!=S.generation){ rearScene=cs.sceneId; rearGen=S.generation; glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0); glPixelStorei(GL_UNPACK_ROW_LENGTH,0); glPixelStorei(GL_UNPACK_ALIGNMENT,2); glBindTexture(GL_TEXTURE_2D,rearTex[0]); glTexSubImage2D(GL_TEXTURE_2D,0,0,0,256,256,GL_RGBA,GL_UNSIGNED_BYTE,cs.rearColor.data()); glBindTexture(GL_TEXTURE_2D,rearTex[1]); glTexSubImage2D(GL_TEXTURE_2D,0,0,0,256,256,GL_RED_INTEGER,GL_UNSIGNED_SHORT,cs.rearDepth.data()); glPixelStorei(GL_UNPACK_ALIGNMENT,4); }
            glUseProgram(pRear.id); glUniform1f(pRear.loc("uWide"),aspect/(4.f/3)); glUniform1f(pRear.loc("uId"),cid/63.f); glUniform2f(pRear.loc("uOff"),(float)((cs.clearAttr2>>16)&255),(float)(cs.clearAttr2>>24)); glUniform1i(pRear.loc("uW"),wb);
            glBindTexture(GL_TEXTURE_2D,rearTex[0]); glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D,rearTex[1]); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_ALWAYS); glDisable(GL_STENCIL_TEST); glViewport(0,0,W,H0); glBindVertexArray(evao); glDrawArrays(GL_TRIANGLES,0,3); glBindTexture(GL_TEXTURE_2D,0); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,0); glBindVertexArray(vao); draws=0; }
        // ---- draws
        Prog& P=pScene; glUseProgram(P.id); glEnable(GL_DEPTH_TEST); glEnable(GL_STENCIL_TEST); glEnable(GL_DEPTH_CLAMP); glEnable(GL_CLIP_DISTANCE0); glFrontFace(GL_CCW);
        float toon[96]; for(int i=0;i<32;i++) rgb5(cs.toon[i],toon+i*3); glUniform3fv(P.loc("uToon[0]"),32,toon);
        glUniform1i(P.loc("uHighlight"),hl); glUniform1i(P.loc("uWBuf"),wb); glUniform1f(P.loc("uAlphaRef"),atest?cs.alphaRef+0.01f:0.f);
        const GLint lV=P.loc("uView"),lP=P.loc("uProj"),lPV=P.loc("uPrevVP"),lO=P.loc("uOrigVP"),lZ=P.loc("uZBias"),lPass=P.loc("uPass"),lMode=P.loc("uMode"),lHas=P.loc("uHasTex"),lCut=P.loc("uCut"),lA2=P.loc("uA2C"),lW=P.loc("uWhite"),lF=P.loc("uFlat"),lAt=P.loc("uAttr"),lId=P.loc("uIdFog"),lSt=P.loc("uStatic"),lNear=P.loc("uNear"),lBlob=P.loc("uBlob"),lDs=P.loc("uTexDs"),lLid=P.loc("uLid"),lLS=P.loc("uLidS"),lLL=P.loc("uLidL");
        int lastProj=-1,lastWide=-1,lastVp[4]={-1,-1,-1,-1}; GLuint lastTex=~0u; int x43=(int)std::lround((W-H0*4.f/3)/2); bool maskOpen=false; draws=0;
        auto setProj=[&](int pi,bool wide,const int* vp){
            bool ps=pi<(int)np&&fr.persp[pi]; if(pi!=lastProj||wide!=(bool)lastWide){ Mat4 K=fr.K[pi]; if(ps&&wide) for(int j=0;j<4;j++) K.m[j*4]*=widen; if(ps&&wide) raise(K); Mat4 vpm=mul(K,fr.view[pi]);
                glUniformMatrix4fv(lV,1,0,fr.view[pi].m); glUniformMatrix4fv(lP,1,0,K.m); glUniformMatrix4fv(lPV,1,0,(samePrev&&wide?prevVP[pi]:vpm).m); glUniformMatrix4fv(lO,1,0,S.projections[pi].m); if(wide) curVP[pi]=vpm; lastProj=pi; }
            if(wide!=(bool)lastWide||memcmp(vp,lastVp,16)){ float h=(vp[3]<=0||vp[3]>192?192:vp[3])*hs, y=H0-(vp[1]*hs+h); if(wide) glViewportIndexedf(0,sx,y+sy,(float)W,h+(H-H0)); else glViewportIndexedf(0,x43+vp[0]*hs+sx,y+sy,(vp[2]<=0?256:vp[2])*hs,h); lastWide=wide; memcpy(lastVp,vp,16); } };
        auto cmask=[&](bool col,bool geo,bool ds,bool fg){ glColorMaski(0,col,col,col,col); for(int i=1;i<4;i++) glColorMaski(i,geo,geo,geo,geo); glColorMaski(4,ds,ds,ds,ds); glColorMaski(5,geo,fg,0,0); };
        for(size_t i=0;i<S.draws.size();){
            const RDraw& d=S.draws[i]; size_t j=i+1; uint32_t n=d.indexCount;
            if(!n||d.proj<0||d.proj>=(int)np||(r.hideUi&&(d.flags&RD_Ortho)&&!(d.flags&RD_Sky)&&!fr.wide[i])){ i++; continue; }
            bool trans=d.flags&RD_Translucent, mask=d.flags&RD_ShadowMask, shadow=d.flags&RD_Shadow; int cull=(d.attr>>6)&3; if(cull==0){ i++; continue; }
            if(!mask&&!shadow) while(j<S.draws.size()){ const RDraw& e=S.draws[j]; if(e.firstIndex!=d.firstIndex+n||e.attr!=d.attr||e.flags!=d.flags||e.proj!=d.proj||e.objectId!=d.objectId||fr.texIds[j]!=fr.texIds[i]||fr.wide[j]!=fr.wide[i]||fr.white[j]!=fr.white[i]||memcmp(e.viewport,d.viewport,16)) break; n+=e.indexCount; j++; }
            setProj(d.proj,fr.wide[i],d.viewport);
            if(cull==3) glDisable(GL_CULL_FACE); else { glEnable(GL_CULL_FACE); glCullFace(cull==2?GL_BACK:GL_FRONT); }
            GLuint t=fr.texIds[i]; if(t!=lastTex){ glBindTexture(GL_TEXTURE_2D,t); lastTex=t; }
            uint32_t pid=(d.attr>>24)&63; int pa=(d.attr>>16)&31; bool pf=d.attr&(1u<<15); const auto* rule=r.profile&&d.texture?r.profile->texture(d.texture->hash):nullptr;
            bool deq=d.flags&RD_DepthEqual||(d.attr&(1u<<14)); glDepthFunc(deq?GL_LEQUAL:GL_LESS); glUniform1f(lZ,deq?6.2e-5f:0.f);
            glUniform1i(lMode,(d.attr>>4)&3); glUniform1i(lHas,t!=0); glUniform1f(lW,fr.white[i]); glUniform1f(lF,s.gfx_vertex_ao&&!(d.flags&(RD_Lit|RD_Ortho))?1.f:0.f);
            glUniform1ui(lAt,photo&&photoOf&&t==photoOf->photoTex?(uint32_t)AF_Ortho:gAttr(d,rule&&(rule->tags&TT_Terrain))); /* a photo is a finished picture: no blur, no second bloom */ glUniform2f(lId,pid/63.f,pf?1.f:0.f); glUniform1i(lSt,(d.flags&RD_Ortho)?1:0); glUniform1f(lNear,d.flags&RD_Replaced?nearCut:0.f); glUniform1f(lBlob,s.gfx_shadows&&(shadow||(rule&&(rule->tags&TT_Shadow)))&&!(d.flags&RD_Ortho)?0.5f:1.f); if(d.texture) glUniform2f(lDs,(float)d.texture->w,(float)d.texture->h);
            { const Lid* q=s.gfx_shading&&rule&&rule->filter==4&&(rule->tags&TT_Character)?&lid(*d.texture):nullptr; glUniform1i(lLid,q&&q->on); if(q&&q->on){ glUniform3fv(lLS,1,q->s); glUniform3fv(lLL,1,q->l); } }
            const void* off=(const void*)(size_t)(d.firstIndex*4); auto go=[&]{ glDrawElements(GL_TRIANGLES,n,GL_UNSIGNED_INT,off); draws++; };
            if(d.flags&RD_Wireframe||(pa==0&&!mask&&!shadow)) glPolygonMode(GL_FRONT_AND_BACK,GL_LINE);
            if(mask){ if(!maskOpen){ glStencilMask(0x80); GLint z=0; glClearBufferiv(GL_STENCIL,0,&z); maskOpen=true; }
                glDisablei(GL_BLEND,0); cmask(0,0,0,0); glDepthMask(0); glUniform1i(lPass,3); glStencilMask(0x80); glStencilFunc(GL_ALWAYS,0x80,0x80); glStencilOp(GL_KEEP,GL_REPLACE,GL_KEEP); go(); }
            else if(!trans&&!shadow){ maskOpen=false; bool cut1=t&&d.texture->hasAlpha&&((d.attr>>4)&1)==0; bool a2=cut1&&smp>0;
                glDisablei(GL_BLEND,0); cmask(1,1,1,1); glDepthMask(1); glUniform1i(lPass,0); glUniform1i(lCut,cut1); glUniform1i(lA2,a2&&geoPass?2:a2); if(a2){ glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE); glEnable(GL_SAMPLE_ALPHA_TO_ONE); }
                glStencilMask(0xFF); glStencilFunc(GL_ALWAYS,pid,0xFF); glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE); go(); if(a2){ glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE); glDisable(GL_SAMPLE_ALPHA_TO_ONE); } }
            else { bool geo=d.flags&(RD_Ortho|RD_Sky), zw=d.flags&RD_TransDepthWrite||(d.attr&(1u<<11)); bool two=pa==31&&!shadow; glUniform1i(lCut,0); glUniform1i(lA2,0);
                if(two){ maskOpen=false; glDisablei(GL_BLEND,0); cmask(1,1,1,1); glDepthMask(1); glUniform1i(lPass,1); glStencilMask(0xFF); glStencilFunc(GL_ALWAYS,pid,0xFF); glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE); go(); glUniform1i(lCut,2); }
                if(shadow){ glDisablei(GL_BLEND,0); cmask(0,0,0,0); glDepthMask(0); glUniform1i(lPass,3); glStencilMask(0x80); glStencilFunc(GL_EQUAL,pid,0x3F); glStencilOp(GL_KEEP,GL_KEEP,GL_ZERO); go();
                    glStencilMask(0x7F); glStencilFunc(GL_EQUAL,0xC0|pid,0x80); glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE); maskOpen=false; }
                else { maskOpen=false; glStencilMask(0x7F); glStencilFunc(GL_NOTEQUAL,0x40|pid,0x7F); glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE); }
                if(blend){ glEnablei(GL_BLEND,0); glBlendEquation(GL_FUNC_ADD); glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA); } else glDisablei(GL_BLEND,0);
                cmask(1,geo,zw,!pf); if(!geo) glColorMaski(5,0,!pf,0,0); glDepthMask(zw); glUniform1i(lPass,2); go(); }
            glPolygonMode(GL_FRONT_AND_BACK,GL_FILL); i=j; }
        if(s.gfx_wireframe&&!geoPass){ glPolygonMode(GL_FRONT_AND_BACK,GL_LINE); glEnable(GL_LINE_SMOOTH); if(thickLines) glLineWidth(std::max(1.f,hs*0.3f)); glStencilFunc(GL_ALWAYS,0,0); glStencilMask(0); glEnablei(GL_BLEND,0); glBlendEquation(GL_FUNC_ADD); glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA); cmask(1,0,0,0); glDepthMask(0); glDepthFunc(GL_LEQUAL); glUniform1i(lPass,4); glUniform1f(lZ,1.5e-4f);
            for(size_t i=0;i<S.draws.size();i++){ auto& d=S.draws[i]; int cull=(d.attr>>6)&3; if(!cull||!d.indexCount||d.proj<0||d.proj>=(int)np||(d.flags&(RD_Ortho|RD_ShadowMask|RD_Shadow))) continue; setProj(d.proj,fr.wide[i],d.viewport); glUniform1f(lNear,d.flags&RD_Replaced?nearCut:0.f); if(cull==3) glDisable(GL_CULL_FACE); else { glEnable(GL_CULL_FACE); glCullFace(cull==2?GL_BACK:GL_FRONT); } glDrawElements(GL_TRIANGLES,d.indexCount,GL_UNSIGNED_INT,(void*)(size_t)(d.firstIndex*4)); draws++; }
            glPolygonMode(GL_FRONT_AND_BACK,GL_FILL); glDisable(GL_LINE_SMOOTH); if(thickLines) glLineWidth(1); }
        }
        // The display can repeat an instant (or the game is paused): that has no motion of its own, so the motion view keeps showing the last real one.
        bool fresh=S.sceneId!=viewId||S.t!=viewT||S.generation!=prevGen; for(size_t i=0;i<np&&!fresh;i++) fresh=memcmp(&prevVP[i],&curVP[i],sizeof(Mat4))!=0; viewId=S.sceneId; viewT=S.t;
        for(size_t i=0;i<np;i++) prevVP[i]=curVP[i]; prevGen=S.generation; havePrev=true;
        mark(2);
        // ---- resolve
        for(int i=0;i<8;i++) glColorMaski(i,1,1,1,1); glDisable(GL_STENCIL_TEST); glStencilMask(0xFF); glDisable(GL_CLIP_DISTANCE0); glDisable(GL_DEPTH_CLAMP); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glDepthMask(1); glDepthFunc(GL_ALWAYS);
        glBindFramebuffer(GL_FRAMEBUFFER,fRes); glViewport(0,0,W,H); if(split) glDisable(GL_DEPTH_TEST); Prog& R=pResolve; glUseProgram(R.id); const int un[7]={0,1,2,3,5-1,5,6}; for(int i=0;i<7;i++){ glActiveTexture(GL_TEXTURE0+un[i]); glBindTexture(smp?GL_TEXTURE_2D_MULTISAMPLE:GL_TEXTURE_2D,tMs[i]); } if(split){ glActiveTexture(GL_TEXTURE0+7); glBindTexture(GL_TEXTURE_2D_MULTISAMPLE,tMs[6]); glActiveTexture(GL_TEXTURE0+un[6]); glBindTexture(GL_TEXTURE_2D_MULTISAMPLE,0); glBindTexture(GL_TEXTURE_2D,tRes[4]); }
        { const float* k=fr.K.empty()?Mat4().m:fr.K[mainProj].m; glUniform4f(R.loc("uZK"),k[10],k[14],k[11],k[15]); }
        glUniform1i(R.loc("uFog"),fog); glUniform1i(R.loc("uFogAlphaOnly"),(cs.dispCnt>>6)&1); glUniform1i(R.loc("uFogOffset"),(int)((cs.fogOffset&0x7FFF)*0x200)); glUniform1i(R.loc("uFogShift"),(cs.dispCnt>>8)&15);
        float fc[4]; rgb5(cs.fogColor,fc); fc[3]=((cs.fogColor>>16)&31)/31.f; glUniform4fv(R.loc("uFogCol"),1,fc); float den[34]; for(int i=0;i<34;i++){ int v=cs.fogDensity[std::clamp(i-1,0,31)]&127; den[i]=v>=127?1.f:v/128.f; } glUniform1fv(R.loc("uDens[0]"),34,den);
        float ec[24]; for(int i=0;i<8;i++) rgb5(cs.edge[i],ec+i*3); glUniform3fv(R.loc("uEdgeCol[0]"),8,ec); glUniform1i(R.loc("uEdge"),edge); glUniform1i(R.loc("uEdgeR"),std::max(1,(int)std::lround(hs*0.6f))); glUniform1f(R.loc("uEdgeA"),(cs.dispCnt&16)?0.6f:1.f);
        glBindVertexArray(evao); glDrawArrays(GL_TRIANGLES,0,3); glDisable(GL_DEPTH_TEST); glDepthFunc(GL_LESS);
        for(int i=0;i<8;i++){ glActiveTexture(GL_TEXTURE0+i); glBindTexture(smp?GL_TEXTURE_2D_MULTISAMPLE:GL_TEXTURE_2D,0); if(split) glBindTexture(GL_TEXTURE_2D,0); } glActiveTexture(GL_TEXTURE0);
        mark(3);
        // ---- effects
        GBuffer g; g.color=tRes[0]; g.normal=tRes[1]; g.motion=tRes[2]; g.attr=tRes[3]; g.depth=tRes[4]; g.w=W; g.h=H; g.nearColor=tOut[0]; g.farColor=tOut[1]; g.farDist=tOut[2]; edgeMask=0; if(!np) return tRes[0];
        if(s.gfx_view==1){ if(!heldMot||heldW!=W||heldH!=H){ if(heldMot) glDeleteTextures(1,&heldMot); glGenTextures(1,&heldMot); glBindTexture(GL_TEXTURE_2D,heldMot); glTexStorage2D(GL_TEXTURE_2D,1,GL_RG16F,W,H); flt(GL_NEAREST); glBindTexture(GL_TEXTURE_2D,0); heldW=W; heldH=H; held=false; }
            if(fresh||!held){ glCopyImageSubData(tRes[2],GL_TEXTURE_2D,0,0,0,0,heldMot,GL_TEXTURE_2D,0,0,0,0,W,H,1); held=true; } g.motion=heldMot; } else held=false;
        const Mat4 K=lightK;
        const Settings* ps=&s; const ProfileRuntime* pr=r.profile; post.casterTexture=[this,ps,pr](const RDraw& d){ return d.texture?tex.get(d.texture,d.texParam,*ps,pr):0u; };
        auto t1=std::chrono::steady_clock::now(); subMs=std::chrono::duration<double,std::milli>(t1-t0).count()-buildMs; 
        // Dense replacement models (about 130k of 158k triangles in Wild World) tell the scene analysis in fx little about ground, up
        // vector or scale but dominate its CPU time. "Translucent with depth write" makes it skip them while they still cast shadows.
        // The scene belongs to `proc` and is not a const object; the flags are put back right after the call.
        look.wait(); auto& dr=const_cast<std::vector<RDraw>&>(S.draws); keep.clear();
        if(!fullAnalysis) for(size_t i=0;i<dr.size();i++) if((dr[i].flags&RD_Replaced)&&!(dr[i].flags&RD_Translucent)){ keep.push_back({i,dr[i].flags}); dr[i].flags|=RD_Translucent|RD_TransDepthWrite; }
        post.sceneVbo=useV; post.sceneIbo=useI; GLuint o=post.apply(g,S,PostPipeline::lightingOnly(s),K,fr.view[mainProj]); for(auto& k:keep) dr[k.first].flags=k.second; postMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t1).count(); post.casterTexture=nullptr; if(smp) edgeMask=post.edgeMask; mark(4); return o?o:tRes[0];
    }
    // A replacement model is always the same mesh with one tint, so a few of its corner colours identify the result.
    std::unordered_map<uint64_t,float> whites;
    float white(const RenderScene& S,const RDraw& d){ if(!(d.flags&RD_Replaced)||d.indexCount<600) return PostPipeline::drawWhite(S,d);
        uint64_t h=((uint64_t)(size_t)d.texture.get()*0x9E3779B97F4A7C15ull)^d.indexCount; for(uint32_t k=0;k<24;k++){ uint32_t c[3]; memcpy(c,S.vertices[S.indices[d.firstIndex+(uint64_t)k*(d.indexCount-1)/23]].color,12); for(uint32_t v:c){ h=(h^v)*0x100000001B3ull; h^=h>>29; } }
        if(whites.size()>8192) whites.clear(); auto [i,isNew]=whites.try_emplace(h,0.f); if(isNew) i->second=PostPipeline::drawWhite(S,d); return i->second; }
    // The skin of a face texture (its most frequent colour) and a second, slightly paler tone of the same hue: the closed eyelid.
    struct Lid{ float s[3]{},l[3]{}; bool on=false; }; std::unordered_map<uint64_t,Lid> lids;
    const Lid& lid(const CapTexture& t){ if(lids.size()>4096) lids.clear(); auto [i,isNew]=lids.try_emplace(t.hash); if(!isNew) return i->second; std::unordered_map<uint32_t,int> n; for(uint32_t c:t.rgba) if(c>>24==255) n[c]++; uint32_t a=0,b=0; int na=0,nb=0; for(auto& k:n) if(k.second>na||(k.second==na&&k.first>a)){ na=k.second; a=k.first; }
        auto ch=[](uint32_t c,int k){ return float(c>>(8*k)&255)/255.f; }; const float sr=ch(a,0),sg=ch(a,1),sb=ch(a,2); if(sr<.2f||sr<sb*1.1f) return i->second; for(auto& k:n){ const float r=ch(k.first,0)/sr,g=ch(k.first,1)/sg,l=ch(k.first,2)/std::max(sb,.01f); if(k.second>=60&&k.second>nb&&r>.97f&&r<1.15f&&g>1.04f&&g<1.25f&&l>1.04f&&l<1.30f&&ch(k.first,0)>ch(k.first,2)*1.1f){ nb=k.second; b=k.first; } }
        if(nb){ i->second.on=true; for(int k=0;k<3;k++){ i->second.s[k]=ch(a,k); i->second.l[k]=ch(b,k); } } return i->second; }
    uint64_t viewId=0; float viewT=-1; GLuint heldMot=0; int heldW=0,heldH=0; bool held=false; // motion view
    GLuint edgeMask=0; std::vector<std::pair<size_t,uint32_t>> keep; std::vector<uint32_t> projCount; std::vector<Mat4> curVP;

    // Wild World frames indoor pictures with black pixels at the rim of the screen (rounded corners, last column). In a picture wider than 4:3 that rim lies inside
    // the picture as a black line: open it, so the 3D scene goes on behind it. Only when a thin black rim runs along at least half of the left or right side.
    static bool openRim(const uint32_t* a,std::vector<uint32_t>& o){
        const int W=256,H=192,R=16; auto ink=[](uint32_t v){ return v>>24==0&&(v&255)<=12&&(v>>8&255)<=12&&(v>>16&255)<=12; }; int l=0,r=0;
        o.assign(a,a+W*H); for(int y=0;y<H;y++){ uint32_t* q=o.data()+y*W; int n=0,m=0; while(n<=R&&ink(q[n])) n++; while(m<=R&&ink(q[W-1-m])) m++; if(n>R||m>R) continue; l+=n>0; r+=m>0; for(int x=0;x<n;x++) q[x]=0xFF000000u; for(int x=0;x<m;x++) q[W-1-x]=0xFF000000u; }
        return l>=H/2||r>=H/2; }
    // Rain in front of the 3D scene is made of sprites with lines one pixel wide, which climb in steps. Every such line (8 or more rows, one colour, nothing beside it, always
    // leaning to the same side and never more than 0.9 pixels off the straight connection of its ends) is taken out here and drawn as a real line. 12 floats per line.
    static bool takeLines(const uint32_t* a,std::vector<uint32_t>& o,std::vector<float>& out){
        const int W=256,H=192; const uint32_t none=0xFF000000u; out.clear(); std::vector<uint8_t> used; struct R{ int x,n; };
        auto run=[&](int x,int y,R& r){ const uint32_t* q=a+y*W; const uint32_t c=q[x]; int l=x,e=x; while(l>0&&q[l-1]!=none) if(--l<x-2) return false; while(e<W-1&&q[e+1]!=none) if(++e>x+2) return false; r={l,e-l+1}; if(r.n>2) return false; for(int i=l;i<=e;i++) if(q[i]!=c) return false; return true; };
        for(int y=0;y+8<=H;y++) for(int x=0;x<W;x++){ const uint32_t c=a[y*W+x]; if(c==none||(x&&a[y*W+x-1]!=none)||(!used.empty()&&used[y*W+x])) continue; R r; if(!run(x,y,r)) continue; R p[192]; int n=0,dir=0; p[n++]=r;
            for(int Y=y+1;Y<H;Y++){ const R t=p[n-1]; int f=-1; for(int i=std::max(0,t.x-1);i<=std::min(W-1,t.x+t.n);i++) if(a[Y*W+i]!=none){ f=i; break; } if(f<0||a[Y*W+f]!=c||!run(f,Y,r)) break; const int s=(2*r.x+r.n)-(2*t.x+t.n); if(s&&dir&&(s>0)!=(dir>0)) break; if(s) dir=s; p[n++]=r; }
            if(n<8) continue; auto mid=[&](int i){ return p[i].x+p[i].n*.5f; }; const float x0=mid(0),x1=mid(n-1); if(std::fabs(x1-x0)<1.5f) continue; bool ok=true; for(int i=0;i<n&&ok;i++) ok=std::fabs(mid(i)-(x0+(x1-x0)*i/(n-1)))<=.9f; if(!ok) continue;
            if(used.empty()){ used.assign(W*H,0); o.assign(a,a+W*H); } for(int i=0;i<n;i++) for(int k=0;k<p[i].n;k++){ const size_t q=(size_t)(y+i)*W+p[i].x+k; used[q]=1; o[q]=none; }
            for(float v:{x0,float(y),x1,float(y+n),.62f,0.f,0.f,0.f,(c&255)/255.f,(c>>8&255)/255.f,(c>>16&255)/255.f,(1-(c>>24)/255.f)*.72f}) out.push_back(v); }
        return !out.empty(); }
    // What lies beside the 2D layer in a wide picture, left and right for every line. Bars that reach both edges go on: message boxes, black bars, also slanted ones
    // (they begin at one edge a few lines earlier) and ones drawn with a dot pattern (its average). Everything else ends at the edge.
    static void sides(const uint32_t* a,uint32_t* out){
        constexpr uint32_t none=0xFF000000u; uint32_t v[2][192],w[2][192]; bool ok[2][192],on[2][192]={};
        for(int k=0;k<2;k++) for(int y=0;y<192;y++){ const uint32_t* q=a+y*256+(k?248:0); uint32_t p0=q[0],p1=p0; bool u=true; for(int x=1;x<8&&u;x++) if(q[x]!=p0){ if(p1==p0) p1=q[x]; else u=q[x]==p1; } // at most two values: plain or dotted
            int n0=0; for(int x=0;x<8;x++) n0+=q[x]==p0; const bool first=(p0>>24)<=(p1>>24); v[k][y]=first?p0:p1; const int n=first?n0:8-n0; ok[k][y]=u&&v[k][y]!=none&&(p0==p1||n>=2); w[k][y]=0; for(int c=0;c<32;c+=8) w[k][y]|=uint32_t(((p0>>c&255)*n0+(p1>>c&255)*(8-n0)+4)/8)<<c;
            if(!ok[k][y]){ const uint32_t* e=a+y*256+(k?254:0); const uint32_t m=(e[0]>>24)<=(e[1]>>24)?e[0]:e[1]; if((m>>24)<8){ ok[k][y]=true; v[k][y]=m; w[k][y]=((e[0]>>1)&0x7F7F7F7F)+((e[1]>>1)&0x7F7F7F7F); } } } // a picture stands on the bar close to the edge
        for(int y=0;y<192;y++) if(ok[0][y]&&ok[1][y]&&v[0][y]==v[1][y]) on[0][y]=on[1][y]=true;
        // a slanted black bar that is almost out touches only one side: it hangs on the upper or lower edge of the screen and reaches far in
        for(int k=0;k<2;k++) for(int e=0;e<2;e++) for(int n=0;n<96;n++){ const int y=e?191-n:n; const uint32_t c=v[k][y]; if(!ok[k][y]||(c>>24)>8||(c&0xF0F0F0)) break; const uint32_t* q=a+y*256; int dark=0; for(int x=0;x<64;x++){ const uint32_t p=q[k?255-x:x]; dark+=(p>>24)<=8&&!(p&0xF0F0F0); } if(dark<14) break; /* dotted bars */ on[k][y]=true; }
        for(int k=0;k<2;k++){ for(int y=1;y<192;y++) on[k][y]|=on[k][y-1]&&ok[k][y]&&v[k][y]==v[k][y-1]; for(int y=190;y>=0;y--) on[k][y]|=on[k][y+1]&&ok[k][y]&&v[k][y]==v[k][y+1]; }
        for(int k=0;k<2;k++) for(int y=0;y<192;y++){ uint32_t r=none; if(on[k][y]){ r=0; const bool up=y>0&&on[k][y-1]&&v[k][y-1]==v[k][y],dn=y<191&&on[k][y+1]&&v[k][y+1]==v[k][y]; const uint32_t p=w[k][up?y-1:y],q=w[k][y],s=w[k][dn?y+1:y]; for(int c=0;c<32;c+=8) r|=((p>>c&255)+2*(q>>c&255)+(s>>c&255)+2)/4<<c; } out[y*2+k]=r; }
    }
    std::vector<uint32_t> rim,noLines; std::shared_ptr<const HiresText> plain=[]{ auto t=std::make_shared<HiresText>(); t->finish(); return t; }(); uint64_t holdGen=~0ull; bool thickLines=false; // forward compatible contexts refuse lines wider than one pixel
    // Redrawn letters and icons. Looking for them takes some milliseconds whenever a 2D picture changes, more than a frame of a fast monitor has left. While the game runs it is
    // therefore done beside the render thread, and the 2D layers stay as they were until it is ready; the 3D scene moves on.
    struct LetterJob { std::shared_ptr<const HiresText> text; bool font=false,icons=false,automatic=false; bool operator==(const LetterJob&) const=default; };
    struct LetterResult { LetterJob job; const void* pkt=nullptr; uint64_t frame=0,gen=0; std::shared_ptr<const Overlay2D> ov; bool of(const PacketPtr& p) const { return pkt==p.get()&&frame==p->frame&&gen==p->generation; } };
    struct LetterSide { LetterResult now,next; SideJob run; } side2[2]; // now: the picture on the screen, shown several times. `run` last: it ends before the rest goes
    Request before; /* packets of the last live request */ PacketPtr shown,coming; bool comingTwo=false; std::chrono::steady_clock::time_point asked; double every=1/60.; // seconds from picture to picture
    LetterJob letterJob(const Request& r) const { const bool automatic=r.s->gfx_hires_font&&r.s->gfx_auto_font; const auto* p=r.profile; if(p&&p->enabled&&p->text&&(automatic||!p->autoText)&&(r.s->gfx_hires_font||r.s->gfx_hires_icons)) return {p->text,r.s->gfx_hires_font,r.s->gfx_hires_icons&&gOverlaySpriteTextures,automatic};
        return automatic?LetterJob{plain,true,false,true}:LetterJob{}; } // without known fonts
    std::shared_ptr<const Overlay2D> look2D(int idx,const LetterJob& j,const FramePacket& p){ return j.text->process(idx==0?p.top:p.bottom,j.font,j.icons,j.automatic?&scr[idx].writing:nullptr); }
    std::shared_ptr<const Overlay2D> letters(int idx,const PacketPtr& pk,const Request& r){
        const LetterJob j=letterJob(r); if(!j.text||(!j.font&&!j.icons)) return nullptr; auto& a=side2[idx]; if(a.now.of(pk)&&a.now.job==j) return a.now.ov;
        a.run.wait(); a.now={j,pk.get(),pk->frame,pk->generation,look2D(idx,j,*pk)}; return a.now.ov; }
    // The packet whose 2D layers are shown now: r.cur, or for a moment still the one before
    PacketPtr settled(const Request& r,int mainIdx){
        const auto t=std::chrono::steady_clock::now(); const double g=std::chrono::duration<double>(t-asked).count(); asked=t; if(g>.001&&g<.05) every+=(g-every)*.1;
        const LetterJob j=letterJob(r); auto flat=[](const PacketPtr& p){ return !p->top.has3D&&!p->bottom.has3D; }; auto lagging=[&](const PacketPtr& p){ return p->generation==r.cur->generation&&(r.ahead?p->top.has3D==r.cur->top.has3D&&p->bottom.has3D==r.cur->bottom.has3D:flat(p)&&flat(r.cur)); };
        auto mine=[&](int i){ return i==mainIdx||r.wantSecond; }; auto current=[&](const PacketPtr& p){ for(int i=0;i<2;i++) if(mine(i)&&!(side2[i].now.of(p)&&side2[i].now.job==j)) return false; return true; };
        if(!r.mayLag||!r.s->gfx_remaster||!j.text||(!j.font&&!j.icons)||!shown||g>.1||r.cur->frame-shown->frame>30/* a break, or another recording */||!lagging(shown)||(shown!=r.cur&&!current(shown))||(coming&&(!lagging(coming)||comingTwo!=r.wantSecond||!(side2[mainIdx].next.job==j)))){ for(auto& a:side2){ a.run.wait(); if(a.next.ov&&a.next.of(r.cur)) a.now=a.next; } coming=nullptr; return shown=r.cur; } // at once
        auto begin=[&]{ if(shown==r.cur) return; coming=r.cur; comingTwo=r.wantSecond; for(int i=0;i<2;i++) if(mine(i)){ auto& a=side2[i]; a.next={j,coming.get(),coming->frame,coming->generation,nullptr}; a.run.start([this,&a,i,p=coming]{ a.next.ov=look2D(i,a.next.job,*p); }); } };
        if(!coming) begin(); if(coming){ const auto until=every<.012?t:t+std::chrono::microseconds((int)std::min(every*3e5,6000.)); /* timed waits can take some ms longer than asked for */ bool ready=true; for(int i=0;i<2;i++) if(mine(i)) ready&=side2[i].run.waitUntil(until); // a slow monitor has the time: mostly no delay at all
            if(ready){ shown=coming; coming=nullptr; for(int i=0;i<2;i++) if(mine(i)) side2[i].now=side2[i].next; begin(); } }
        return shown; }
    // Uploads the 2D layers of a physical screen. kind: 0 = final, 1 = above/below, 2 = the same for a picture wider than 4:3
    void upload(int idx,const PacketPtr& pk,int kind,const Request& r,bool overlays){
        Screen& s=scr[idx]; const CapScreen& c=idx==0?pk->top:pk->bottom; std::shared_ptr<const Overlay2D> ov; if(overlays) ov=letters(idx,pk,r);
        if(ov){ if(!ov->changed||ov->above.size()<256*192) ov=nullptr; }
        if(s.pkt==pk.get()&&s.frame==pk->frame&&s.gen==pk->generation&&s.kind==kind&&s.overlay==ov) return;
        s.pkt=pk.get(); s.frame=pk->frame; s.gen=pk->generation; s.kind=kind; s.overlay=ov; const uint32_t* a=ov?ov->above.data():kind?c.above.data():c.final.data(); if(kind==2&&openRim(a,rim)) a=rim.data(); s.lines.clear(); if(kind&&r.s->gfx_uifilter==2&&takeLines(a,noLines,s.lines)) a=noLines.data();
        // Most frames of a game bring the same 2D picture again.
        const size_t n=256*192; auto same=[&](const std::vector<uint32_t>& v,const uint32_t* p){ return v.size()==n&&!memcmp(v.data(),p,n*4); }; if(s.version&&s.hadKind==kind&&same(s.hadA,a)&&(!kind||same(s.hadB,c.below.data()))) return;
        if(!s.version||s.hadKind!=kind){ s.dx0=s.dy0=0; s.dx1=256; s.dy1=192; }
        else for(int y=0;y<192;y++){ const size_t o=y*256; const uint32_t *p=a+o,*h=s.hadA.data()+o; const bool b=kind&&memcmp(s.hadB.data()+o,c.below.data()+o,1024); if(!b&&!memcmp(p,h,1024)) continue; s.dy0=std::min(s.dy0,y); s.dy1=std::max(s.dy1,y+1);
            int l=0,e=256; if(!b){ while(p[l]==h[l]) l++; while(p[e-1]==h[e-1]) e--; } /* the lower layer is mirrored at the sides: the whole width */ s.dx0=std::min(s.dx0,l); s.dx1=std::max(s.dx1,e); }
        s.version++; s.hadKind=kind; s.hadA.assign(a,a+n); if(kind) s.hadB.assign(c.below.data(),c.below.data()+n);
        glActiveTexture(GL_TEXTURE0); glPixelStorei(GL_UNPACK_ALIGNMENT,4); glPixelStorei(GL_UNPACK_ROW_LENGTH,0); glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        glBindTexture(GL_TEXTURE_2D,s.above); glTexSubImage2D(GL_TEXTURE_2D,0,0,0,256,192,GL_RGBA,GL_UNSIGNED_BYTE,a); if(!kind) return;
        glBindTexture(GL_TEXTURE_2D,s.below); glTexSubImage2D(GL_TEXTURE_2D,0,0,0,256,192,GL_RGBA,GL_UNSIGNED_BYTE,c.below.data());
        uint32_t side[384]; sides(a,side);
        glBindTexture(GL_TEXTURE_2D,s.side); glTexSubImage2D(GL_TEXTURE_2D,0,0,0,2,192,GL_RGBA,GL_UNSIGNED_BYTE,side);
    }
    void composite(int idx,const PacketPtr& pk,const Request& r,int W,int H,float aspect,GLuint scene,bool has3D,int above=0){
        Screen& s=scr[idx]; const CapScreen& c=idx==0?pk->top:pk->bottom; const Settings& st=*r.s;
        if(s.ow!=W||s.oh!=H||!s.out){ if(s.out) glDeleteTextures(1,&s.out); glGenTextures(1,&s.out); glBindTexture(GL_TEXTURE_2D,s.out); glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,W,H); flt(GL_LINEAR); if(!s.fbo) glGenFramebuffers(1,&s.fbo); glBindFramebuffer(GL_FRAMEBUFFER,s.fbo); glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,s.out,0); s.ow=W; s.oh=H; }
        s.aspect=aspect; glViewport(0,0,W,H); glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_SCISSOR_TEST);
        // Joined screens: the upper screen on the lines above; its stars are then not copied into the lower sky as well.
        const int top=above>0?(int)std::lround(H*above/(192.0+above)):0; if(above>0){ const CapScreen& u=idx==0?pk->bottom:pk->top; if(!skyTex){ glGenTextures(1,&skyTex); glBindTexture(GL_TEXTURE_2D,skyTex); glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,768,192); flt(GL_LINEAR); }
            if(skyPkt!=pk.get()||skyFrame!=pk->frame){ skyPkt=pk.get(); skyFrame=pk->frame; auto px=ProfileRuntime::wideSky(u); glBindTexture(GL_TEXTURE_2D,skyTex); glPixelStorei(GL_UNPACK_ALIGNMENT,4); glPixelStorei(GL_UNPACK_ROW_LENGTH,0); glTexSubImage2D(GL_TEXTURE_2D,0,0,0,768,192,GL_RGBA,GL_UNSIGNED_BYTE,px.data()); } }
        bool doComp=false; if(has3D&&!above&&st.disp_compose&&r.profile&&r.profile->enabled&&!r.profile->compose.empty()){ if(compPkt!=pk.get()||compFrame!=pk->frame||compBusy){ if(compBusy){ side.wait(); compBusy=false; } else comp=r.profile->composeLayer(idx==0?pk->bottom:pk->top); compPkt=pk.get(); compFrame=pk->frame; if(comp.any&&comp.w>0&&comp.h>0){ if(compTex&&(compW!=comp.w||compH!=comp.h)){ glDeleteTextures(1,&compTex); compTex=0; } if(!compTex){ glGenTextures(1,&compTex); glBindTexture(GL_TEXTURE_2D,compTex); compW=comp.w; compH=comp.h; glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,compW,compH); flt(GL_LINEAR); } glBindTexture(GL_TEXTURE_2D,compTex); glTexSubImage2D(GL_TEXTURE_2D,0,0,0,compW,compH,GL_RGBA,GL_UNSIGNED_BYTE,comp.rgba.data()); } } doComp=comp.any; }
        const float wide=aspect/(4.f/3)*H/float(H-top); int f=st.gfx_uifilter; if(!st.gfx_remaster) f=f==1?1:0;
        // The costly filter of the 2D layers runs only when they change; every picture then reads the result.
        const bool kept=f==2&&!(oldWay&8); if(kept){ if(s.lw!=W||s.lh!=H||!s.layFbo){ if(s.lay[0]) glDeleteTextures(2,s.lay); if(!s.layFbo) glGenFramebuffers(1,&s.layFbo); glGenTextures(2,s.lay); glBindFramebuffer(GL_FRAMEBUFFER,s.layFbo); glActiveTexture(GL_TEXTURE0); for(int i=0;i<2;i++){ glBindTexture(GL_TEXTURE_2D,s.lay[i]); glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,W,H); flt(GL_NEAREST); glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0+i,GL_TEXTURE_2D,s.lay[i],0); } const GLenum b[2]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1}; glDrawBuffers(2,b); s.lw=W; s.lh=H; s.layKey={}; }
            const Screen::LayKey key{s.version,wide,float(top)/H,f,has3D}; if(!(s.layKey==key)){ // only the part that changed; a pixel looks 3 DS pixels around itself
                auto old=s.layKey; old.v=key.v; const bool some=s.layKey.v&&old==key; s.layKey=key; if(some&&(s.dx0>0||s.dx1<256||s.dy0>0||s.dy1<192)){ const bool all=s.dx0<=3||s.dx1>=253; auto X=[&](int x){ return ((x/256.f-.5f)/wide+.5f)*W; }; const float k=(H-top)/192.f; const int x0=all?0:std::max(0,int(X(s.dx0-4))-1),x1=all?W:std::min(W,int(X(s.dx1+4))+2),y0=std::max(0,int(top+(s.dy0-4)*k)-1),y1=std::min(H,int(top+(s.dy1+4)*k)+2); glEnable(GL_SCISSOR_TEST); glScissor(x0,y0,std::max(0,x1-x0),std::max(0,y1-y0)); }
                s.dx0=256; s.dx1=0; s.dy0=192; s.dy1=0; glBindFramebuffer(GL_FRAMEBUFFER,s.layFbo); glUseProgram(pLayer.id); glUniform1f(pLayer.loc("uTop"),key.top); glUniform1i(pLayer.loc("uHas3D"),has3D); glUniform1i(pLayer.loc("uFilter"),f); glUniform1f(pLayer.loc("uWide"),wide); glUniform1f(pLayer.loc("uScale"),(H-top)/192.f);
                glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D,s.below); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,s.above); glBindVertexArray(evao); glDrawArrays(GL_TRIANGLES,0,3); glDisable(GL_SCISSOR_TEST); } }
        glBindFramebuffer(GL_FRAMEBUFFER,s.fbo); Prog& P=kept?pJoin:pComp; glUseProgram(P.id);
        const GLuint soft=scene?edgeMask:0; glUniform1f(P.loc("uSoft"),soft?1.f:0.f);
        GLuint b[7]={kept?s.lay[0]:s.above,kept?s.lay[1]:s.below,scene,s.side,above>0?skyTex:doComp?compTex:0,scene?tRes[3]:0,soft}; for(int i=0;i<7;i++){ glActiveTexture(GL_TEXTURE0+i); glBindTexture(GL_TEXTURE_2D,b[i]); }
        glUniform1f(P.loc("uTop"),float(top)/H);
        glUniform1i(P.loc("uHas3D"),has3D); glUniform1i(P.loc("uFilter"),f); glUniform1i(P.loc("uHideUi"),r.hideUi); glUniform1i(P.loc("uHaveScene"),scene!=0); glUniform1f(P.loc("uWide"),wide); glUniform1f(P.loc("uScale"),(H-top)/192.f); glUniform1f(P.loc("uScroll"),(float)c.scrollX); glUniform1i(P.loc("uComp"),doComp); glUniform1i(P.loc("uCompSky"),comp.skyOnly); glUniform4fv(P.loc("uCompRect"),1,comp.dstRect); glUniform2f(P.loc("uOut"),(float)W,(float)H);
        glBindVertexArray(evao); glDrawArrays(GL_TRIANGLES,0,3); for(int i=6;i>=0;i--){ glActiveTexture(GL_TEXTURE0+i); glBindTexture(GL_TEXTURE_2D,0); }
        if(!s.lines.empty()&&has3D&&!r.hideUi&&st.gfx_remaster){ glBindVertexArray(svao); glBindBuffer(GL_ARRAY_BUFFER,svbo); glBufferData(GL_ARRAY_BUFFER,s.lines.size()*4,s.lines.data(),GL_STREAM_DRAW); glUseProgram(pLine.id); glUniform1f(pLine.loc("uWide"),wide); glUniform2f(pLine.loc("uOut"),(float)W,(float)(H-top)); if(top) glViewport(0,top,W,H-top);
            glEnable(GL_BLEND); glBlendEquation(GL_FUNC_ADD); glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE); glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,(GLsizei)(s.lines.size()/12)); draws++; glDisable(GL_BLEND); if(top) glViewport(0,0,W,H); }
        if(s.overlay&&!s.overlay->sprites.empty()&&!(r.hideUi&&has3D)&&st.gfx_remaster){ const auto& sp=s.overlay->sprites; spr.clear();
            for(auto& q:sp){ float v[12]={q.x,q.y,q.w,q.h,q.u0,q.v0,q.u1,q.v1,q.color[0],q.color[1],q.color[2],q.color[3]}; spr.insert(spr.end(),v,v+12); }
            GLuint at=r.profile?atlas(*r.profile):0; if(icons.size()>512){ for(auto& e:icons) glDeleteTextures(1,&e.second); icons.clear(); }
            glBindVertexArray(svao); glBindBuffer(GL_ARRAY_BUFFER,svbo); glBufferData(GL_ARRAY_BUFFER,spr.size()*4,spr.data(),GL_STREAM_DRAW); glUseProgram(pSpr.id); glUniform1f(pSpr.loc("uWide"),wide);
            if(top) glViewport(0,top,W,H-top);
            for(size_t i=0;i<sp.size();){ size_t j=i+1; while(j<sp.size()&&sp[j].tex==sp[i].tex) j++; GLuint t=sp[i].tex?icon(*sp[i].tex):at; // one draw per run of equal texture, order kept
                if(t){ glUniform1i(pSpr.loc("uGlyph"),sp[i].glyph); glBindTexture(GL_TEXTURE_2D,t); glEnable(GL_BLEND); glBlendEquation(GL_FUNC_ADD); glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE); glDrawArraysInstancedBaseInstance(GL_TRIANGLE_STRIP,0,4,(GLsizei)(j-i),(GLuint)i); draws++; } i=j; }
            if(top) glViewport(0,0,W,H);
            glDisable(GL_BLEND); glBindTexture(GL_TEXTURE_2D,0); }
        if(!s.kept){ const bool graded=st.gfx_exposure!=1||st.gfx_contrast!=1||st.gfx_saturation!=1||st.gfx_vignette>0||st.gfx_sharpen>0||st.gfx_warmth!=0||!st.gfx_shader.isEmpty(); s.raw=has3D&&wide>1.01f&&graded&&st.gfx_remaster; // see findPhoto
            if(s.raw){ if(!s.rawTex||s.rw!=W||s.rh!=H){ if(s.rawTex) glDeleteTextures(1,&s.rawTex); glGenTextures(1,&s.rawTex); glBindTexture(GL_TEXTURE_2D,s.rawTex); glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,W,H); flt(GL_LINEAR); glBindTexture(GL_TEXTURE_2D,0); s.rw=W; s.rh=H; } glCopyImageSubData(s.out,GL_TEXTURE_2D,0,0,0,0,s.rawTex,GL_TEXTURE_2D,0,0,0,0,W,H,1); } }
        if(st.gfx_remaster&&!(st.gfx_view&&scene)) { Settings pic=st; pic.gfx_bloom=0; if(!has3D) pic.gfx_vignette=pic.gfx_warmth=0; /* light effects belong to the scene, not to a menu */ post.applyPicture(s.out,s.fbo,W,H,pic,idx,true); } // colour grading, sharpen and user shader on the finished picture; bloom is already in the 3D scene
        draws++;
    }
    // The frozen last picture of a screen, dimmed like the game does it (PictureHold.h). false: it cannot be used
    // A texture of the scene that is a photo of the picture shown before (battle starts warp it): the sharp and wide picture takes its place, see renderScene
    void findPhoto(Screen& s,const CapScene* c,int W,int H){
        uint64_t h=0; const CapTexture* t=nullptr; if(c) for(auto& x:c->textures) if(x&&x->w==256&&x->h>=192&&x->rgba.size()>=256*192){ bool solid=true; for(size_t i=0;i<256*192&&solid;i+=97) solid=(x->rgba[i]>>24)==255; if(!solid) continue; h=x->hash; t=x.get(); if(h==s.photoHash) return; }
        s.photoHash=0; if(!h||!s.out||!s.fbo||s.ow!=W||s.oh!=H||!s.hold.photo(t->rgba.data())) return;
        const int ph=(int)std::lround(s.oh*(double)t->h/192); GLint a=0,b=0; if(s.photoTex){ glBindTexture(GL_TEXTURE_2D,s.photoTex); glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&a); glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&b); }
        if(a!=s.ow||b!=ph){ if(s.photoTex) glDeleteTextures(1,&s.photoTex); glGenTextures(1,&s.photoTex); glBindTexture(GL_TEXTURE_2D,s.photoTex); glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,s.ow,ph); flt(GL_LINEAR); }
        const GLuint src=s.raw&&s.rw==s.ow&&s.rh==s.oh?s.rawTex:s.kept&&s.hw==s.ow&&s.hh==s.oh?s.holdTex:s.out; glCopyImageSubData(src,GL_TEXTURE_2D,0,0,0,0,s.photoTex,GL_TEXTURE_2D,0,0,0,0,s.ow,s.oh,1); // the new frame is graded as a whole
        if(const int more=std::min(ph-s.oh,s.oh);more>0){ glCopyImageSubData(src,GL_TEXTURE_2D,0,0,s.oh-more,0,s.photoTex,GL_TEXTURE_2D,0,0,s.oh,0,s.ow,more,1); glCopyImageSubData(src,GL_TEXTURE_2D,0,0,s.oh-1,0,s.photoTex,GL_TEXTURE_2D,0,0,s.oh,0,s.ow,1,1); } glBindTexture(GL_TEXTURE_2D,0); s.photoHash=h;
    }
    const Screen* photoOf=nullptr; // the screen being drawn when it has a photo
    bool drawHeld(Screen& s,bool above=false){
        if(!s.out||!s.fbo) return false; if(above&&!(s.kept&&s.hw==s.ow&&s.hh==s.oh)) return false;
        if(!s.kept){ if(!s.holdTex||s.hw!=s.ow||s.hh!=s.oh){ if(s.holdTex) glDeleteTextures(1,&s.holdTex); glGenTextures(1,&s.holdTex); glBindTexture(GL_TEXTURE_2D,s.holdTex); glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,s.ow,s.oh); flt(GL_LINEAR); s.hw=s.ow; s.hh=s.oh; }
            glCopyImageSubData(s.out,GL_TEXTURE_2D,0,0,0,0,s.holdTex,GL_TEXTURE_2D,0,0,0,0,s.ow,s.oh,1); s.kept=true; }
        glBindFramebuffer(GL_FRAMEBUFFER,s.fbo); glViewport(0,0,s.ow,s.oh); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_SCISSOR_TEST); glBindVertexArray(svao); glUseProgram(pHold.id);
        if(above){ glEnable(GL_BLEND); glBlendEquation(GL_FUNC_ADD); glBlendColor(0,0,0,s.hold.over); glBlendFunc(GL_CONSTANT_ALPHA,GL_ONE_MINUS_CONSTANT_ALPHA); } else glDisable(GL_BLEND);
        glUniform3fv(pHold.loc("uGain"),1,s.hold.gain); glUniform3fv(pHold.loc("uOffset"),1,s.hold.offset); const float px=s.oh/192.f; glUniform4f(pHold.loc("uPlace"),s.hold.zoom,s.hold.x*px/s.ow,s.hold.y*px/s.oh,0); glUniform2f(pHold.loc("uSize"),(float)s.ow,(float)s.oh); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,s.holdTex); glDrawArrays(GL_TRIANGLES,0,3); glBindTexture(GL_TEXTURE_2D,0); glDisable(GL_BLEND); draws++; return true;
    }
    // Pictures without the 2D layers keep the fades: when no place shows the 3D fully, the layer is a curtain and not a part of the interface
    static bool curtain(const CapScreen& c){ for(size_t i=0;i<c.above.size();i+=3) if((c.above[i]>>24)>=250) return false; return true; }
    std::unordered_map<uint64_t,GLuint> icons;
    static GLuint image(int w,int h,const uint32_t* px){ GLuint t; glGenTextures(1,&t); glBindTexture(GL_TEXTURE_2D,t); int lv=1; while(lv<4&&(std::min(w,h)>>lv)>0) lv++; glPixelStorei(GL_UNPACK_ALIGNMENT,4); glTexStorage2D(GL_TEXTURE_2D,lv,GL_RGBA8,w,h); glTexSubImage2D(GL_TEXTURE_2D,0,0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,px); flt(GL_LINEAR); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR); glGenerateMipmap(GL_TEXTURE_2D); return t; }
    GLuint icon(const CapTexture& t){ if(t.w<=0||t.h<=0||t.rgba.size()<(size_t)t.w*t.h) return 0; auto [i,isNew]=icons.try_emplace(t.hash,0); if(isNew) i->second=image(t.w,t.h,t.rgba.data()); return i->second; }
    std::vector<float> spr; GLuint atlasTex=0; std::shared_ptr<const AtlasImage> atlasImg;
    GLuint atlas(const ProfileRuntime& p){ if(!p.atlas||p.atlas->rgba.empty()) return 0; if(p.atlas!=atlasImg){ atlasImg=p.atlas; if(atlasTex) glDeleteTextures(1,&atlasTex); glGenTextures(1,&atlasTex); glBindTexture(GL_TEXTURE_2D,atlasTex); int lv=1; while(lv<4&&(std::min(p.atlas->w,p.atlas->h)>>lv)>0) lv++; glTexStorage2D(GL_TEXTURE_2D,lv,GL_RGBA8,p.atlas->w,p.atlas->h); glTexSubImage2D(GL_TEXTURE_2D,0,0,0,p.atlas->w,p.atlas->h,GL_RGBA,GL_UNSIGNED_BYTE,p.atlas->rgba.data()); flt(GL_LINEAR); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR); glGenerateMipmap(GL_TEXTURE_2D); } return atlasTex; }
    static bool similar(const std::vector<uint32_t>& a,const uint32_t* b){ if(a.size()!=256*192) return false; uint64_t sum=0; int n=0; for(int i=0;i<256*192;i+=7,n++) for(int k=0;k<24;k+=8) sum+=std::abs(int(a[i]>>k&255)-int(b[i]>>k&255)); return sum<(uint64_t)n*3*5; }
};

SceneRenderer::SceneRenderer():d(std::make_unique<Impl>()){} SceneRenderer::~SceneRenderer()=default;
bool SceneRenderer::init(std::string* err){ bool k=d->init(); if(!k&&err) *err=d->error; return k; }
void SceneRenderer::resetHistory(){ d->havePrev=false; d->pivot=0; d->upSet=false; d->proc.reset(); d->post.resetHistory(); for(auto& s:d->scr){ s.hiresValid=false; s.hold.drop(); } for(auto& a:d->side2) a.run.wait(); d->shown=d->coming=nullptr; d->before={}; }
void SceneRenderer::setSynchronous(bool on){ d->tex.synchronous=on; }
SceneRenderer::Output SceneRenderer::render(const Request& asked){
    Output o; if(!asked.cur||!asked.s||!d->init()) return o; Impl& I=*d; Request r=asked; const Settings& s=*r.s;
    if(asked.mayLag){ // The game freezes its last 3D picture (doors, battles): what is kept of it has to be complete, also when its 2D layers were still being prepared
        const Request b=I.before; I.before.prev=asked.prev; I.before.cur=asked.cur; I.before.ahead=asked.ahead; I.before.t=asked.t;
        if(b.cur&&b.cur!=I.shown&&b.cur->generation==asked.cur->generation&&asked.cur->frame-b.cur->frame<=4&&((b.cur->top.has3D&&!asked.cur->top.has3D)||(b.cur->bottom.has3D&&!asked.cur->bottom.has3D))){ Request p=asked; p.prev=b.prev; p.cur=b.cur; p.ahead=b.ahead; p.t=b.t; p.mayLag=false; render(p); } }
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&I.savedFbo); glGetIntegerv(GL_VIEWPORT,I.savedVp); for(int i=0;i<16;i++) glBindSampler(i,0); glDisable(GL_FRAMEBUFFER_SRGB); glDisable(GL_PRIMITIVE_RESTART); glDisable(GL_RASTERIZER_DISCARD);
    constexpr int kP=Impl::kP,kQ=Impl::kQ; int q=I.qi&3; if(I.qUsed[q]){ GLint av=0; glGetQueryObjectiv(I.queries[q*kQ+kP],GL_QUERY_RESULT_AVAILABLE,&av); if(av){ GLuint64 a,b,p; glGetQueryObjectui64v(I.queries[q*kQ],GL_QUERY_RESULT,&a); p=a; for(int i=0;i<kP;i++){ I.gpuPart[i]=0; if(I.qMask[q]&(2u<<i)){ glGetQueryObjectui64v(I.queries[q*kQ+i+1],GL_QUERY_RESULT,&b); I.gpuPart[i]=(b-p)*1e-6; p=b; } } I.gpuMs=(p-a)*1e-6; } }
    I.qMask[q]=0; I.lastMark=0; for(double& v:I.cpuPart) v=0; I.tMark=std::chrono::steady_clock::now(); glQueryCounter(I.queries[q*kQ],GL_TIMESTAMP); I.draws=0; I.buildMs=I.subMs=I.postMs=0;
    int mi=r.bottomIsMain?1:0; r.cur=I.settled(asked,mi); auto scrOf=[&](int i)->const CapScreen&{ return i==0?r.cur->top:r.cur->bottom; };
    int rw=std::clamp(r.width>0?r.width:1024,16,7680), rh=std::clamp(r.height>0?r.height:768,16,4320);
    auto fit=[](int w,int h,float a,int& ow,int& oh){ ow=w; oh=(int)std::lround(w/a); if(oh>h){ oh=h; ow=(int)std::lround(h*a); } ow=std::max(ow,1); oh=std::max(oh,1); };
    GLuint scene=0; bool sceneDone=false; if(r.cur->generation!=I.holdGen){ I.holdGen=r.cur->generation; for(auto& t:I.scr){ t.hold.drop(); t.hiresValid=t.kept=t.raw=false; t.photoHash=0; } } // another game or a loaded state: the old picture is no longer the last one
    auto one=[&](int idx,int bw,int bh,bool main)->float{
        const CapScreen& c=scrOf(idx); Impl::Screen& sc=I.scr[idx]; float want=main&&r.aspect>0?std::clamp(r.aspect,1.f,32.f/9):4.f/3; int W,H;
        if(s.gfx_remaster&&c.bitmapDisplay&&!c.has3D&&sc.hiresValid&&r.cur->frame-sc.hiresFrame<12&&std::fabs(sc.aspect-want)<0.01f&&Impl::similar(sc.lastFinal,c.final.data())) return sc.aspect;
        if(s.gfx_remaster&&c.has3D&&c.enabled&&want>1.35f){ int w,h; fit(bw,bh,want,w,h); I.findPhoto(sc,(r.ahead?r.ahead:r.cur)->scene.get(),w,h); } else sc.photoHash=0; I.photoOf=sc.photoHash?&sc:nullptr;
        if(s.gfx_remaster){ if(sc.hold.follow(c)&&!c.has3D&&sc.hiresValid&&std::fabs(sc.aspect-want)<0.01f&&I.drawHeld(sc)) return sc.aspect; if(c.has3D&&sc.hold.over<=0) sc.kept=false; }
        const bool live=s.gfx_remaster&&c.has3D&&c.enabled&&r.cur->scene; const float a=live?std::max(want,4.f/3):4.f/3; fit(bw,bh,a,W,H);
        const bool cross=s.gfx_remaster&&c.has3D&&sc.hold.over>0&&sc.kept&&sc.hw==W&&sc.hh==H; Request r2; if(cross||(r.hideUi&&s.gfx_remaster&&c.has3D&&Impl::curtain(c))){ r2=r; r2.hideUi=cross; } const Request& rq=r2.cur?r2:r;
        sc.hiresValid=false;
        const int above=main&&live&&idx==1?std::clamp(r.linesAbove,0,192):0; const int low=H-(above?(int)std::lround(H*above/(192.0+above)):0); // rows of the DS picture itself
        // Finding the stars of the other screen takes milliseconds: it runs beside the 3D work and is ready when both pictures are put together.
        if(live&&!above&&s.disp_compose&&r.profile&&r.profile->enabled&&!r.profile->compose.empty()&&(I.compPkt!=r.cur.get()||I.compFrame!=r.cur->frame)&&!(oldWay&4)){ I.compBusy=true; const PacketPtr pk=r.cur; I.side.start([&I,pk,idx,p=r.profile]{ I.comp=p->composeLayer(idx==0?pk->bottom:pk->top); }); }
        if(live&&!sceneDone){ sceneDone=true; scene=I.renderScene(r,r.prev,r.ahead?r.ahead:r.cur,above?float(W)/low:a,low,above); o.sceneW=I.w; o.sceneH=I.h; if(I.rs){ o.vertices=(int)I.rs->vertices.size(); o.triangles=(int)I.rs->indices.size()/3; const SceneStats& t=I.proc.stats(); o.objects=t.objects; o.tracked=t.matched; o.interpolated=t.interpolated; o.trackedShare=t.polyTracked; o.steadyShare=t.polySteady; o.paired=t.paired; o.cut=t.cut; } }
        I.upload(idx,r.cur,live?(a>1.35f?2:1):0,rq,s.gfx_remaster); if(main) I.mark(5); I.composite(idx,r.cur,rq,W,H,a,live?scene:0,live,above); if(cross) I.drawHeld(sc,true); if(main) I.mark(6);
        if(live){ sc.hiresValid=true; sc.hiresFrame=r.cur->frame; sc.lastFinal.assign(c.final.begin(),c.final.end()); } return a; };
    o.mainAspect=one(mi,rw,rh,true); auto& m=I.scr[mi]; o.main=m.out; o.mainW=m.ow; o.mainH=m.oh;
    if(r.wantSecond){ int sh=r.secondH>0?r.secondH:std::min(rh,768), sw=r.secondW>0?r.secondW:sh*4/3; o.secondAspect=one(1-mi,sw,sh,false); auto& t=I.scr[1-mi]; o.second=t.out; o.secondW=t.ow; o.secondH=t.oh; }
    I.tex.trim(); I.mark(kP-1); I.qUsed[q]=true; I.qi++; for(int i=0;i<kP;i++){ o.cpuPart[i]=I.cpuPart[i]; o.gpuPart[i]=I.gpuPart[i]; }
    // leave a clean state for Qt Quick
    glUseProgram(0); glBindVertexArray(0); glBindBuffer(GL_ARRAY_BUFFER,0); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,0); glDisable(GL_BLEND); glBlendFunc(GL_ONE,GL_ZERO); glDisable(GL_DEPTH_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_CULL_FACE); glDisable(GL_SCISSOR_TEST); glDepthMask(1); glDepthFunc(GL_LESS); glStencilMask(0xFF); glColorMask(1,1,1,1); glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
    glBindFramebuffer(GL_FRAMEBUFFER,I.savedFbo); glViewport(I.savedVp[0],I.savedVp[1],I.savedVp[2],I.savedVp[3]);
    o.drawCalls=I.draws; o.texPending=I.tex.stats().pending; o.gpuMs=I.gpuMs; o.buildMs=I.buildMs; o.submitMs=I.subMs; o.postMs=I.postMs; o.shaderError=I.post.shaderError(); return o;
}
std::vector<uint8_t> SceneRenderer::readback(unsigned t,int w,int h){
    std::vector<uint8_t> v((size_t)w*h*4); if(!t||w<=0||h<=0) return v; GLint tw=0,th=0,old=0; glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&old); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,t); glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&tw); glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&th); glBindTexture(GL_TEXTURE_2D,0);
    GLuint f; glGenFramebuffers(1,&f); glBindFramebuffer(GL_READ_FRAMEBUFFER,f); glFramebufferTexture2D(GL_READ_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t,0); glBindBuffer(GL_PIXEL_PACK_BUFFER,0); glPixelStorei(GL_PACK_ALIGNMENT,4); glPixelStorei(GL_PACK_ROW_LENGTH,0);
    glReadPixels(0,0,std::min(w,tw),std::min(h,th),GL_RGBA,GL_UNSIGNED_BYTE,v.data()); glBindFramebuffer(GL_READ_FRAMEBUFFER,old); glDeleteFramebuffers(1,&f); return v;
}
}
