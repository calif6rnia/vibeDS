// OWNER: render. See SceneRenderer.h.
#include "frontend/glad/glad.h"
#include "render/SceneRenderer.h"
#include "render/Shaders.h"
#include "scene/SceneProcessor.h"
#include "fx/TexturePipeline.h"
#include "fx/PostPipeline.h"
#include "profile/ProfileRuntime.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_map>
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

struct SceneRenderer::Impl {
    bool ok=false; std::string error;
    SceneProcessor proc; TexturePipeline tex; PostPipeline post;
    Prog pScene, pResolve, pComp, pSpr, pRear; GLuint rearTex[2]{}; uint64_t rearScene=~0ull,rearGen=~0ull; int resolveSamples=-1;
    GLuint vao=0,vbo=0,ibo=0,evao=0,svao=0,svbo=0;
    // targets
    int w=0,h=0,ms=0; GLuint fMs=0, tMs[7]{}, fRes=0, tRes[5]{};
    struct Screen { GLuint above=0,below=0,side=0; uint64_t frame=~0ull,gen=~0ull; const void* pkt=nullptr; const void* ov=nullptr; int kind=-1; std::shared_ptr<const Overlay2D> overlay;
                    GLuint out=0,fbo=0; int ow=0,oh=0; float aspect=4.f/3; bool hiresValid=false; std::vector<uint32_t> lastFinal; uint64_t hiresFrame=0; } scr[2];
    GLuint compTex=0; int compW=0,compH=0; ComposeLayer comp; const void* compPkt=nullptr; uint64_t compFrame=~0ull; GLuint skyTex=0; const void* skyPkt=nullptr; uint64_t skyFrame=~0ull; // joined upper screen
    GLuint queries[8]{}; int qi=0; bool qUsed[4]{}; double gpuMs=0;
    std::vector<Mat4> prevVP; uint64_t prevGen=0; bool havePrev=false; float pivot=0; Vec3 up{0,1,0}; bool upSet=false; int maxSamples=4, maxTex=8192;
    GLint savedFbo=0, savedVp[4]{};
    int draws=0; double buildMs=0,subMs=0,postMs=0; // CPU times of the last frame

    GLuint compile(GLenum t,const std::string& src){ GLuint s=glCreateShader(t); const char* p=src.c_str(); glShaderSource(s,1,&p,nullptr); glCompileShader(s); GLint k=0; glGetShaderiv(s,GL_COMPILE_STATUS,&k);
        if(!k){ char b[4096]; glGetShaderInfoLog(s,sizeof b,nullptr,b); error+=b; fprintf(stderr,"[render] shader error: %s\n",b); } return s; }
    void link(Prog& p,const std::string& vs,const std::string& fs){ if(p.id) glDeleteProgram(p.id); p.u.clear(); GLuint a=compile(GL_VERTEX_SHADER,rsh::kHead+vs),b=compile(GL_FRAGMENT_SHADER,rsh::kHead+fs); p.id=glCreateProgram(); glAttachShader(p.id,a); glAttachShader(p.id,b); glLinkProgram(p.id);
        GLint k=0; glGetProgramiv(p.id,GL_LINK_STATUS,&k); if(!k){ char l[4096]; glGetProgramInfoLog(p.id,sizeof l,nullptr,l); error+=l; fprintf(stderr,"[render] link error: %s\n",l); } glDeleteShader(a); glDeleteShader(b); }
    bool init(){
        if(ok) return true; if(!gladLoadGL()){ error="OpenGL functions could not be loaded"; return false; }
        if(!GLAD_GL_VERSION_4_3){ error="OpenGL 4.3 is required"; return false; }
        std::string fs=rsh::kSceneFS; const char* mark="//FLATTEN//"; fs.replace(fs.find(mark),strlen(mark),PostPipeline::glslFlattenVertexColour());
        link(pScene,rsh::kSceneVS,fs); link(pComp,rsh::kFullVS,rsh::kCompFS); link(pSpr,rsh::kSprVS,rsh::kSprFS); link(pRear,rsh::kFullVS,rsh::kRearFS); gOverlaySpriteTextures=true; // HiSprite::tex is drawn below
        if(!error.empty()) return false;
        glGetIntegerv(GL_MAX_SAMPLES,&maxSamples); GLint m2=4; glGetIntegerv(GL_MAX_INTEGER_SAMPLES,&m2); maxSamples=std::min(maxSamples,m2); glGetIntegerv(GL_MAX_COLOR_TEXTURE_SAMPLES,&m2); maxSamples=std::min(maxSamples,m2); glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxTex);
        glGenVertexArrays(1,&vao); glGenVertexArrays(1,&evao); glGenVertexArrays(1,&svao); glGenBuffers(1,&vbo); glGenBuffers(1,&ibo); glGenBuffers(1,&svbo);
        glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER,vbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);
        int n[5]={3,3,3,2,4}; size_t off[5]={offsetof(RVertex,pos),offsetof(RVertex,prev),offsetof(RVertex,normal),offsetof(RVertex,uv),offsetof(RVertex,color)};
        for(int i=0;i<5;i++){ glEnableVertexAttribArray(i); glVertexAttribPointer(i,n[i],GL_FLOAT,GL_FALSE,sizeof(RVertex),(void*)off[i]); }
        glBindVertexArray(svao); glBindBuffer(GL_ARRAY_BUFFER,svbo); for(int i=0;i<3;i++){ glEnableVertexAttribArray(i); glVertexAttribPointer(i,4,GL_FLOAT,GL_FALSE,48,(void*)(size_t)(16*i)); glVertexAttribDivisor(i,1); }
        glBindVertexArray(0); glGenQueries(8,queries);
        auto mk=[&](GLuint& t,int w,int h,GLenum f){ glGenTextures(1,&t); glBindTexture(GL_TEXTURE_2D,t); glTexStorage2D(GL_TEXTURE_2D,1,f,w,h); flt(GL_LINEAR); };
        for(auto& s:scr){ mk(s.above,256,192,GL_RGBA8); mk(s.below,256,192,GL_RGBA8); mk(s.side,1,192,GL_RGBA8); }
        std::string pe; post.init(&pe); if(!pe.empty()) fprintf(stderr,"[render] post: %s\n",pe.c_str());
        ok=error.empty(); return ok;
    }
    static void flt(GLenum f){ glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,f); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,f); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE); }
    ~Impl(){ if(!ok) return; glDeleteTextures(2,rearTex); if(heldMot) glDeleteTextures(1,&heldMot); if(atlasTex) glDeleteTextures(1,&atlasTex); for(auto& e:icons) glDeleteTextures(1,&e.second); for(Prog* p:{&pScene,&pResolve,&pComp,&pSpr,&pRear}) if(p->id) glDeleteProgram(p->id); GLuint va[3]={vao,evao,svao},b[3]={vbo,ibo,svbo}; glDeleteVertexArrays(3,va); glDeleteBuffers(3,b); glDeleteQueries(8,queries); freeTargets();
        for(auto& s:scr){ GLuint t[4]={s.above,s.below,s.side,s.out}; glDeleteTextures(4,t); if(s.fbo) glDeleteFramebuffers(1,&s.fbo); } if(compTex) glDeleteTextures(1,&compTex); if(skyTex) glDeleteTextures(1,&skyTex); }
    void freeTargets(){ glDeleteTextures(7,tMs); glDeleteTextures(5,tRes); if(fMs) glDeleteFramebuffers(1,&fMs); if(fRes) glDeleteFramebuffers(1,&fRes); memset(tMs,0,sizeof tMs); memset(tRes,0,sizeof tRes); fMs=fRes=0; w=h=0; }
    void targets(int W,int H,int samples){
        if(W==w&&H==h&&samples==ms) return; freeTargets(); w=W;h=H;ms=samples; havePrev=false;
        const GLenum f[7]={GL_RGBA8,GL_RGBA16F,GL_RG16F,GL_R32UI,GL_R32F,GL_RG8,GL_DEPTH32F_STENCIL8}; bool M=ms>1; GLenum tg=M?GL_TEXTURE_2D_MULTISAMPLE:GL_TEXTURE_2D;
        glGenFramebuffers(1,&fMs); glBindFramebuffer(GL_FRAMEBUFFER,fMs); glGenTextures(7,tMs); GLenum bufs[6];
        for(int i=0;i<7;i++){ glBindTexture(tg,tMs[i]); if(M) glTexStorage2DMultisample(tg,ms,f[i],W,H,GL_TRUE); else { glTexStorage2D(tg,1,f[i],W,H); flt(GL_NEAREST); }
            glFramebufferTexture2D(GL_FRAMEBUFFER,i<6?GL_COLOR_ATTACHMENT0+i:GL_DEPTH_STENCIL_ATTACHMENT,tg,tMs[i],0); if(i<6) bufs[i]=GL_COLOR_ATTACHMENT0+i; }
        glDrawBuffers(6,bufs); if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) fprintf(stderr,"[render] scene framebuffer incomplete %dx%d x%d\n",W,H,ms);
        const GLenum g[5]={GL_RGBA8,GL_RGBA16F,GL_RG16F,GL_R32UI,GL_DEPTH_COMPONENT32F}; glGenFramebuffers(1,&fRes); glBindFramebuffer(GL_FRAMEBUFFER,fRes); glGenTextures(5,tRes);
        for(int i=0;i<5;i++){ glBindTexture(GL_TEXTURE_2D,tRes[i]); glTexStorage2D(GL_TEXTURE_2D,1,g[i],W,H); flt(i==0||i==2?GL_LINEAR:GL_NEAREST); glFramebufferTexture2D(GL_FRAMEBUFFER,i<4?GL_COLOR_ATTACHMENT0+i:GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,tRes[i],0); }
        glDrawBuffers(4,bufs); if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) fprintf(stderr,"[render] resolve framebuffer incomplete\n");
        if(resolveSamples!=ms){ resolveSamples=ms; char d[64]; snprintf(d,sizeof d,"#define SAMPLES %d\n",std::max(1,ms)); link(pResolve,rsh::kFullVS,std::string(d)+rsh::kResolveFS); }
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
        const Settings& s=*r.s; auto t0=std::chrono::steady_clock::now(); const RenderScene& S=proc.build(prev,cur,r.t,s,r.profile); rs=&S; buildMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count(); glQueryCounter(queries[(qi&3)*2],GL_TIMESTAMP); if(!S.src) return 0; const CapScene& cs=*S.src;
        int scale=std::clamp(s.gfx_scale,1,8); int H=192*scale, W=(int)std::lround(H*aspect); if(W&1)W++; int lim=std::min(maxTex,8192); if(W>lim){ H=(int)(H*(double)lim/W)&~1; W=lim; }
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
        float widen=(4.f/3)/aspect; auto raise=[&](Mat4& K){ if(H!=H0) for(int j=0;j<4;j++) K.m[j*4+1]=K.m[j*4+1]*yk+K.m[j*4+3]*(yk-1); }; // the same view with more picture at the top
        for(size_t i=0;i<np;i++){ if(!fr.persp[i]){ fr.view[i]=Mat4(); fr.VP[i]=fr.K[i]=S.projections[i]; continue; }
            fr.view[i]=mul(C,fr.V[i]); for(int j=0;j<4;j++){ fr.K[i].m[j*4]*=zoom*k; fr.K[i].m[j*4+1]*=zoom*k; } }
        // ---- upload
        glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER,vbo); glBufferData(GL_ARRAY_BUFFER,std::max<size_t>(1,S.vertices.size())*sizeof(RVertex),S.vertices.empty()?nullptr:S.vertices.data(),GL_STREAM_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo); glBufferData(GL_ELEMENT_ARRAY_BUFFER,std::max<size_t>(1,S.indices.size())*4,S.indices.empty()?nullptr:S.indices.data(),GL_STREAM_DRAW);
        glActiveTexture(GL_TEXTURE0); if(cs.dispCnt&1) tex.prepare(S,s,r.profile); fr.texIds.resize(S.draws.size()); fr.white.assign(S.draws.size(),1.f); fr.wide.assign(S.draws.size(),0);
        for(size_t i=0;i<S.draws.size();i++){ auto& d=S.draws[i]; fr.texIds[i]=d.texture&&(cs.dispCnt&1)?tex.get(d.texture,d.texParam,s,r.profile):0; if(s.gfx_vertex_ao&&!(d.flags&(RD_Lit|RD_Ortho))) fr.white[i]=white(S,d);
            bool full=d.viewport[2]>=256&&d.viewport[0]<=0; bool ps=d.proj>=0&&d.proj<(int)np&&fr.persp[d.proj]&&!(d.flags&RD_Ortho); fr.wide[i]=ps&&full;
            if(!ps&&full&&(d.flags&RD_Sky||!d.texture)&&d.indexCount<=600&&d.proj<(int)np){ // full-width plain quads (fades, skies) cover the sides too
                const float* m=S.projections[d.proj].m; float lo=9,hi=-9; for(uint32_t q=d.firstIndex;q<d.firstIndex+d.indexCount;q++){ const float* p=S.vertices[S.indices[q]].pos; float w=m[3]*p[0]+m[7]*p[1]+m[11]*p[2]+m[15]; float x=(m[0]*p[0]+m[4]*p[1]+m[8]*p[2]+m[12])/(w!=0?w:1); lo=std::min(lo,x);hi=std::max(hi,x);} if(lo<=-0.985f&&hi>=0.985f) fr.wide[i]=1; } }
        // ---- clear
        glBindFramebuffer(GL_FRAMEBUFFER,fMs); glViewport(0,0,W,H); glDisable(GL_SCISSOR_TEST); glDisable(GL_CULL_FACE); if(smp) glEnable(GL_MULTISAMPLE); for(int i=0;i<6;i++) glColorMaski(i,1,1,1,1); glDepthMask(1); glStencilMask(0xFF);
        glDisable(GL_BLEND); glPolygonMode(GL_FRONT_AND_BACK,GL_FILL); glDepthRange(0,1);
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
        bool hl=cs.dispCnt&2, atest=cs.dispCnt&4, blend=cs.dispCnt&8, fog=cs.dispCnt&0x80, edge=cs.dispCnt&0x20;
        glUniform1i(P.loc("uHighlight"),hl); glUniform1i(P.loc("uWBuf"),wb); glUniform1f(P.loc("uAlphaRef"),atest?cs.alphaRef+0.01f:0.f);
        const GLint lV=P.loc("uView"),lP=P.loc("uProj"),lPV=P.loc("uPrevVP"),lO=P.loc("uOrigVP"),lZ=P.loc("uZBias"),lPass=P.loc("uPass"),lMode=P.loc("uMode"),lHas=P.loc("uHasTex"),lCut=P.loc("uCut"),lA2=P.loc("uA2C"),lW=P.loc("uWhite"),lF=P.loc("uFlat"),lAt=P.loc("uAttr"),lId=P.loc("uIdFog"),lSt=P.loc("uStatic"),lNear=P.loc("uNear");
        bool samePrev=!cut&&prevVP.size()==np; curVP.assign(np*2,Mat4()); prevVP.resize(np);
        int lastProj=-1,lastWide=-1,lastVp[4]={-1,-1,-1,-1}; GLuint lastTex=~0u; float hs=H0/192.f; int x43=(int)std::lround((W-H0*4.f/3)/2); bool maskOpen=false; draws=0;
        auto setProj=[&](int pi,bool wide,const int* vp){
            bool ps=pi<(int)np&&fr.persp[pi]; if(pi!=lastProj||wide!=(bool)lastWide){ Mat4 K=fr.K[pi]; if(ps&&wide) for(int j=0;j<4;j++) K.m[j*4]*=widen; if(ps&&wide) raise(K); Mat4 vpm=mul(K,fr.view[pi]);
                glUniformMatrix4fv(lV,1,0,fr.view[pi].m); glUniformMatrix4fv(lP,1,0,K.m); glUniformMatrix4fv(lPV,1,0,(samePrev&&wide?prevVP[pi]:vpm).m); glUniformMatrix4fv(lO,1,0,S.projections[pi].m); if(wide) curVP[pi]=vpm; lastProj=pi; }
            if(wide!=(bool)lastWide||memcmp(vp,lastVp,16)){ float h=(vp[3]<=0||vp[3]>192?192:vp[3])*hs, y=H0-(vp[1]*hs+h); if(wide) glViewportIndexedf(0,0,y,(float)W,h+(H-H0)); else glViewportIndexedf(0,x43+vp[0]*hs,y,(vp[2]<=0?256:vp[2])*hs,h); lastWide=wide; memcpy(lastVp,vp,16); } };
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
            glUniform1ui(lAt,gAttr(d,rule&&(rule->tags&TT_Terrain))); glUniform2f(lId,pid/63.f,pf?1.f:0.f); glUniform1i(lSt,(d.flags&RD_Ortho)?1:0); glUniform1f(lNear,d.flags&RD_Replaced?nearCut:0.f);
            const void* off=(const void*)(size_t)(d.firstIndex*4); auto go=[&]{ glDrawElements(GL_TRIANGLES,n,GL_UNSIGNED_INT,off); draws++; };
            if(d.flags&RD_Wireframe||(pa==0&&!mask&&!shadow)) glPolygonMode(GL_FRONT_AND_BACK,GL_LINE);
            if(mask){ if(!maskOpen){ glStencilMask(0x80); GLint z=0; glClearBufferiv(GL_STENCIL,0,&z); maskOpen=true; }
                glDisablei(GL_BLEND,0); cmask(0,0,0,0); glDepthMask(0); glUniform1i(lPass,3); glStencilMask(0x80); glStencilFunc(GL_ALWAYS,0x80,0x80); glStencilOp(GL_KEEP,GL_REPLACE,GL_KEEP); go(); }
            else if(!trans&&!shadow){ maskOpen=false; bool cut1=t&&d.texture->hasAlpha&&((d.attr>>4)&1)==0; bool a2=cut1&&smp>0;
                glDisablei(GL_BLEND,0); cmask(1,1,1,1); glDepthMask(1); glUniform1i(lPass,0); glUniform1i(lCut,cut1); glUniform1i(lA2,a2); if(a2){ glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE); glEnable(GL_SAMPLE_ALPHA_TO_ONE); }
                glStencilMask(0xFF); glStencilFunc(GL_ALWAYS,pid,0xFF); glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE); go(); if(a2){ glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE); glDisable(GL_SAMPLE_ALPHA_TO_ONE); } }
            else { bool geo=d.flags&(RD_Ortho|RD_Sky), zw=d.flags&RD_TransDepthWrite||(d.attr&(1u<<11)); bool two=pa==31&&!shadow; glUniform1i(lCut,0); glUniform1i(lA2,0);
                if(two){ maskOpen=false; glDisablei(GL_BLEND,0); cmask(1,1,1,1); glDepthMask(1); glUniform1i(lPass,1); glStencilMask(0xFF); glStencilFunc(GL_ALWAYS,pid,0xFF); glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE); go(); glUniform1i(lCut,2); }
                if(shadow){ glDisablei(GL_BLEND,0); cmask(0,0,0,0); glDepthMask(0); glUniform1i(lPass,3); glStencilMask(0x80); glStencilFunc(GL_EQUAL,pid,0x3F); glStencilOp(GL_KEEP,GL_KEEP,GL_ZERO); go();
                    glStencilMask(0x7F); glStencilFunc(GL_EQUAL,0xC0|pid,0x80); glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE); maskOpen=false; }
                else { maskOpen=false; glStencilMask(0x7F); glStencilFunc(GL_NOTEQUAL,0x40|pid,0x7F); glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE); }
                if(blend){ glEnablei(GL_BLEND,0); glBlendEquation(GL_FUNC_ADD); glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA); } else glDisablei(GL_BLEND,0);
                cmask(1,geo,zw,!pf); if(!geo) glColorMaski(5,0,!pf,0,0); glDepthMask(zw); glUniform1i(lPass,2); go(); }
            glPolygonMode(GL_FRONT_AND_BACK,GL_FILL); i=j; }
        if(s.gfx_wireframe){ glPolygonMode(GL_FRONT_AND_BACK,GL_LINE); glEnable(GL_LINE_SMOOTH); glLineWidth(std::max(1.f,hs*0.3f)); glStencilFunc(GL_ALWAYS,0,0); glStencilMask(0); glEnablei(GL_BLEND,0); glBlendEquation(GL_FUNC_ADD); glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA); cmask(1,0,0,0); glDepthMask(0); glDepthFunc(GL_LEQUAL); glUniform1i(lPass,4); glUniform1f(lZ,1.5e-4f);
            for(size_t i=0;i<S.draws.size();i++){ auto& d=S.draws[i]; int cull=(d.attr>>6)&3; if(!cull||!d.indexCount||d.proj<0||d.proj>=(int)np||(d.flags&(RD_Ortho|RD_ShadowMask|RD_Shadow))) continue; setProj(d.proj,fr.wide[i],d.viewport); glUniform1f(lNear,d.flags&RD_Replaced?nearCut:0.f); if(cull==3) glDisable(GL_CULL_FACE); else { glEnable(GL_CULL_FACE); glCullFace(cull==2?GL_BACK:GL_FRONT); } glDrawElements(GL_TRIANGLES,d.indexCount,GL_UNSIGNED_INT,(void*)(size_t)(d.firstIndex*4)); draws++; }
            glPolygonMode(GL_FRONT_AND_BACK,GL_FILL); glDisable(GL_LINE_SMOOTH); glLineWidth(1); }
        // The display can repeat an instant (or the game is paused): that has no motion of its own, so the motion view keeps showing the last real one.
        bool fresh=S.sceneId!=viewId||S.t!=viewT||S.generation!=prevGen; for(size_t i=0;i<np&&!fresh;i++) fresh=memcmp(&prevVP[i],&curVP[i],sizeof(Mat4))!=0; viewId=S.sceneId; viewT=S.t;
        for(size_t i=0;i<np;i++) prevVP[i]=curVP[i]; prevGen=S.generation; havePrev=true;
        // ---- resolve
        for(int i=0;i<8;i++) glColorMaski(i,1,1,1,1); glDisable(GL_STENCIL_TEST); glStencilMask(0xFF); glDisable(GL_CLIP_DISTANCE0); glDisable(GL_DEPTH_CLAMP); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glDepthMask(1); glDepthFunc(GL_ALWAYS);
        glBindFramebuffer(GL_FRAMEBUFFER,fRes); glViewport(0,0,W,H); Prog& R=pResolve; glUseProgram(R.id); const int un[7]={0,1,2,3,5-1,5,6}; for(int i=0;i<7;i++){ glActiveTexture(GL_TEXTURE0+un[i]); glBindTexture(smp?GL_TEXTURE_2D_MULTISAMPLE:GL_TEXTURE_2D,tMs[i]); }
        glUniform1i(R.loc("uFog"),fog); glUniform1i(R.loc("uFogAlphaOnly"),(cs.dispCnt>>6)&1); glUniform1i(R.loc("uFogOffset"),(int)((cs.fogOffset&0x7FFF)*0x200)); glUniform1i(R.loc("uFogShift"),(cs.dispCnt>>8)&15);
        float fc[4]; rgb5(cs.fogColor,fc); fc[3]=((cs.fogColor>>16)&31)/31.f; glUniform4fv(R.loc("uFogCol"),1,fc); float den[34]; for(int i=0;i<34;i++){ int v=cs.fogDensity[std::clamp(i-1,0,31)]&127; den[i]=v>=127?1.f:v/128.f; } glUniform1fv(R.loc("uDens[0]"),34,den);
        float ec[24]; for(int i=0;i<8;i++) rgb5(cs.edge[i],ec+i*3); glUniform3fv(R.loc("uEdgeCol[0]"),8,ec); glUniform1i(R.loc("uEdge"),edge); glUniform1i(R.loc("uEdgeR"),std::max(1,(int)std::lround(hs*0.6f))); glUniform1f(R.loc("uEdgeA"),(cs.dispCnt&16)?0.6f:1.f);
        glBindVertexArray(evao); glDrawArrays(GL_TRIANGLES,0,3); glDisable(GL_DEPTH_TEST); glDepthFunc(GL_LESS);
        for(int i=0;i<7;i++){ glActiveTexture(GL_TEXTURE0+i); glBindTexture(smp?GL_TEXTURE_2D_MULTISAMPLE:GL_TEXTURE_2D,0); } glActiveTexture(GL_TEXTURE0);
        // ---- effects
        GBuffer g; g.color=tRes[0]; g.normal=tRes[1]; g.motion=tRes[2]; g.attr=tRes[3]; g.depth=tRes[4]; g.w=W; g.h=H; if(!np) return tRes[0];
        if(s.gfx_view==1){ if(!heldMot||heldW!=W||heldH!=H){ if(heldMot) glDeleteTextures(1,&heldMot); glGenTextures(1,&heldMot); glBindTexture(GL_TEXTURE_2D,heldMot); glTexStorage2D(GL_TEXTURE_2D,1,GL_RG16F,W,H); flt(GL_NEAREST); glBindTexture(GL_TEXTURE_2D,0); heldW=W; heldH=H; held=false; }
            if(fresh||!held){ glCopyImageSubData(tRes[2],GL_TEXTURE_2D,0,0,0,0,heldMot,GL_TEXTURE_2D,0,0,0,0,W,H,1); held=true; } g.motion=heldMot; } else held=false;
        Mat4 K=fr.K[mainProj]; if(fr.persp[mainProj]) { for(int j=0;j<4;j++) K.m[j*4]*=widen; raise(K); }
        const Settings* ps=&s; const ProfileRuntime* pr=r.profile; post.casterTexture=[this,ps,pr](const RDraw& d){ return d.texture?tex.get(d.texture,d.texParam,*ps,pr):0u; };
        auto t1=std::chrono::steady_clock::now(); subMs=std::chrono::duration<double,std::milli>(t1-t0).count()-buildMs; 
        // Dense replacement models (about 130k of 158k triangles in Wild World) tell the scene analysis in fx little about ground, up
        // vector or scale but dominate its CPU time. "Translucent with depth write" makes it skip them while they still cast shadows.
        // The scene belongs to `proc` and is not a const object; the flags are put back right after the call.
        auto& dr=const_cast<std::vector<RDraw>&>(S.draws); keep.clear(); static const bool fullAnalysis=getenv("DUO_FX_FULL");
        if(!fullAnalysis) for(size_t i=0;i<dr.size();i++) if((dr[i].flags&RD_Replaced)&&!(dr[i].flags&RD_Translucent)){ keep.push_back({i,dr[i].flags}); dr[i].flags|=RD_Translucent|RD_TransDepthWrite; }
        post.sceneVbo=vbo; post.sceneIbo=ibo; GLuint o=post.apply(g,S,PostPipeline::lightingOnly(s),K,fr.view[mainProj]); for(auto& k:keep) dr[k.first].flags=k.second; postMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t1).count(); post.casterTexture=nullptr; return o?o:tRes[0];
    }
    // A replacement model is always the same mesh with one tint, so a few of its corner colours identify the result.
    std::unordered_map<uint64_t,float> whites;
    float white(const RenderScene& S,const RDraw& d){ if(!(d.flags&RD_Replaced)||d.indexCount<600) return PostPipeline::drawWhite(S,d);
        uint64_t h=((uint64_t)(size_t)d.texture.get()*0x9E3779B97F4A7C15ull)^d.indexCount; for(uint32_t k=0;k<24;k++){ uint32_t c[3]; memcpy(c,S.vertices[S.indices[d.firstIndex+(uint64_t)k*(d.indexCount-1)/23]].color,12); for(uint32_t v:c){ h=(h^v)*0x100000001B3ull; h^=h>>29; } }
        if(whites.size()>8192) whites.clear(); auto [i,isNew]=whites.try_emplace(h,0.f); if(isNew) i->second=PostPipeline::drawWhite(S,d); return i->second; }
    uint64_t viewId=0; float viewT=-1; GLuint heldMot=0; int heldW=0,heldH=0; bool held=false; // motion view
    std::vector<std::pair<size_t,uint32_t>> keep; std::vector<uint32_t> projCount; std::vector<Mat4> curVP;

    // Uploads the 2D layers of a physical screen. kind: 0 = final, 1 = above/below
    void upload(int idx,const PacketPtr& pk,int kind,const Request& r,bool overlays){
        Screen& s=scr[idx]; const CapScreen& c=idx==0?pk->top:pk->bottom; std::shared_ptr<const Overlay2D> ov;
        if(overlays&&r.profile&&r.profile->enabled&&r.profile->text&&(r.s->gfx_hires_font||r.s->gfx_hires_icons)){ ov=r.profile->overlay(c,r.s->gfx_hires_font,r.s->gfx_hires_icons); if(ov&&(!ov->changed||ov->above.size()<256*192)) ov=nullptr; }
        if(s.pkt==pk.get()&&s.frame==pk->frame&&s.gen==pk->generation&&s.kind==kind&&s.overlay==ov) return;
        s.pkt=pk.get(); s.frame=pk->frame; s.gen=pk->generation; s.kind=kind; s.overlay=ov; const uint32_t* a=ov?ov->above.data():kind?c.above.data():c.final.data();
        glActiveTexture(GL_TEXTURE0); glPixelStorei(GL_UNPACK_ALIGNMENT,4); glPixelStorei(GL_UNPACK_ROW_LENGTH,0); glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        glBindTexture(GL_TEXTURE_2D,s.above); glTexSubImage2D(GL_TEXTURE_2D,0,0,0,256,192,GL_RGBA,GL_UNSIGNED_BYTE,a); if(!kind) return;
        glBindTexture(GL_TEXTURE_2D,s.below); glTexSubImage2D(GL_TEXTURE_2D,0,0,0,256,192,GL_RGBA,GL_UNSIGNED_BYTE,c.below.data());
        uint32_t side[192]; for(int y=0;y<192;y++){ const uint32_t* q=a+y*256; uint32_t v=q[0]; bool u=true; for(int x=1;x<6&&u;x++) u=q[x]==v; for(int x=250;x<256&&u;x++) u=q[x]==v; side[y]=u?v:0xFF000000u; }
        glBindTexture(GL_TEXTURE_2D,s.side); glTexSubImage2D(GL_TEXTURE_2D,0,0,0,1,192,GL_RGBA,GL_UNSIGNED_BYTE,side);
    }
    void composite(int idx,const PacketPtr& pk,const Request& r,int W,int H,float aspect,GLuint scene,bool has3D,int above=0){
        Screen& s=scr[idx]; const CapScreen& c=idx==0?pk->top:pk->bottom; const Settings& st=*r.s;
        if(s.ow!=W||s.oh!=H||!s.out){ if(s.out) glDeleteTextures(1,&s.out); glGenTextures(1,&s.out); glBindTexture(GL_TEXTURE_2D,s.out); glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,W,H); flt(GL_LINEAR); if(!s.fbo) glGenFramebuffers(1,&s.fbo); glBindFramebuffer(GL_FRAMEBUFFER,s.fbo); glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,s.out,0); s.ow=W; s.oh=H; }
        s.aspect=aspect; glBindFramebuffer(GL_FRAMEBUFFER,s.fbo); glViewport(0,0,W,H); glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_SCISSOR_TEST); Prog& P=pComp; glUseProgram(P.id);
        // Joined screens: the upper screen on the lines above; its stars are then not copied into the lower sky as well.
        const int top=above>0?(int)std::lround(H*above/(192.0+above)):0; if(above>0){ const CapScreen& u=idx==0?pk->bottom:pk->top; if(!skyTex){ glGenTextures(1,&skyTex); glBindTexture(GL_TEXTURE_2D,skyTex); glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,768,192); flt(GL_LINEAR); }
            if(skyPkt!=pk.get()||skyFrame!=pk->frame){ skyPkt=pk.get(); skyFrame=pk->frame; auto px=ProfileRuntime::wideSky(u); glBindTexture(GL_TEXTURE_2D,skyTex); glPixelStorei(GL_UNPACK_ALIGNMENT,4); glPixelStorei(GL_UNPACK_ROW_LENGTH,0); glTexSubImage2D(GL_TEXTURE_2D,0,0,0,768,192,GL_RGBA,GL_UNSIGNED_BYTE,px.data()); } }
        bool doComp=false; if(has3D&&!above&&st.disp_compose&&r.profile&&r.profile->enabled&&!r.profile->compose.empty()){ if(compPkt!=pk.get()||compFrame!=pk->frame){ compPkt=pk.get(); compFrame=pk->frame; comp=r.profile->composeLayer(idx==0?pk->bottom:pk->top); if(comp.any&&comp.w>0&&comp.h>0){ if(compTex&&(compW!=comp.w||compH!=comp.h)){ glDeleteTextures(1,&compTex); compTex=0; } if(!compTex){ glGenTextures(1,&compTex); glBindTexture(GL_TEXTURE_2D,compTex); compW=comp.w; compH=comp.h; glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,compW,compH); flt(GL_LINEAR); } glBindTexture(GL_TEXTURE_2D,compTex); glTexSubImage2D(GL_TEXTURE_2D,0,0,0,compW,compH,GL_RGBA,GL_UNSIGNED_BYTE,comp.rgba.data()); } } doComp=comp.any; }
        GLuint b[6]={s.above,s.below,scene,s.side,above>0?skyTex:doComp?compTex:0,scene?tRes[3]:0}; for(int i=0;i<6;i++){ glActiveTexture(GL_TEXTURE0+i); glBindTexture(GL_TEXTURE_2D,b[i]); }
        float wide=aspect/(4.f/3)*H/float(H-top); glUniform1f(P.loc("uTop"),float(top)/H); int f=st.gfx_uifilter; if(!st.gfx_remaster) f=f==1?1:0;
        glUniform1i(P.loc("uHas3D"),has3D); glUniform1i(P.loc("uFilter"),f); glUniform1i(P.loc("uHideUi"),r.hideUi); glUniform1i(P.loc("uHaveScene"),scene!=0); glUniform1f(P.loc("uWide"),wide); glUniform1f(P.loc("uScale"),(H-top)/192.f); glUniform1f(P.loc("uScroll"),(float)c.scrollX); glUniform1i(P.loc("uComp"),doComp); glUniform1i(P.loc("uCompSky"),comp.skyOnly); glUniform4fv(P.loc("uCompRect"),1,comp.dstRect); glUniform2f(P.loc("uOut"),(float)W,(float)H);
        glBindVertexArray(evao); glDrawArrays(GL_TRIANGLES,0,3); for(int i=5;i>=0;i--){ glActiveTexture(GL_TEXTURE0+i); glBindTexture(GL_TEXTURE_2D,0); }
        if(s.overlay&&!s.overlay->sprites.empty()&&!(r.hideUi&&has3D)&&st.gfx_remaster){ const auto& sp=s.overlay->sprites; spr.clear();
            for(auto& q:sp){ float v[12]={q.x,q.y,q.w,q.h,q.u0,q.v0,q.u1,q.v1,q.color[0],q.color[1],q.color[2],q.color[3]}; spr.insert(spr.end(),v,v+12); }
            GLuint at=atlas(*r.profile); if(icons.size()>512){ for(auto& e:icons) glDeleteTextures(1,&e.second); icons.clear(); }
            glBindVertexArray(svao); glBindBuffer(GL_ARRAY_BUFFER,svbo); glBufferData(GL_ARRAY_BUFFER,spr.size()*4,spr.data(),GL_STREAM_DRAW); glUseProgram(pSpr.id); glUniform1f(pSpr.loc("uWide"),wide);
            if(top) glViewport(0,top,W,H-top);
            for(size_t i=0;i<sp.size();){ size_t j=i+1; while(j<sp.size()&&sp[j].tex==sp[i].tex) j++; GLuint t=sp[i].tex?icon(*sp[i].tex):at; // one draw per run of equal texture, order kept
                if(t){ glBindTexture(GL_TEXTURE_2D,t); glEnable(GL_BLEND); glBlendEquation(GL_FUNC_ADD); glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE); glDrawArraysInstancedBaseInstance(GL_TRIANGLE_STRIP,0,4,(GLsizei)(j-i),(GLuint)i); draws++; } i=j; }
            if(top) glViewport(0,0,W,H);
            glDisable(GL_BLEND); glBindTexture(GL_TEXTURE_2D,0); }
        if(st.gfx_remaster&&!(st.gfx_view&&scene)) { Settings pic=st; pic.gfx_bloom=0; post.applyPicture(s.out,s.fbo,W,H,pic,idx,true); } // colour grading, sharpen and user shader on the finished picture; bloom is already in the 3D scene
        draws++;
    }
    std::unordered_map<uint64_t,GLuint> icons;
    static GLuint image(int w,int h,const uint32_t* px){ GLuint t; glGenTextures(1,&t); glBindTexture(GL_TEXTURE_2D,t); int lv=1; while(lv<4&&(std::min(w,h)>>lv)>0) lv++; glPixelStorei(GL_UNPACK_ALIGNMENT,4); glTexStorage2D(GL_TEXTURE_2D,lv,GL_RGBA8,w,h); glTexSubImage2D(GL_TEXTURE_2D,0,0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,px); flt(GL_LINEAR); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR); glGenerateMipmap(GL_TEXTURE_2D); return t; }
    GLuint icon(const CapTexture& t){ if(t.w<=0||t.h<=0||t.rgba.size()<(size_t)t.w*t.h) return 0; auto [i,isNew]=icons.try_emplace(t.hash,0); if(isNew) i->second=image(t.w,t.h,t.rgba.data()); return i->second; }
    std::vector<float> spr; GLuint atlasTex=0; std::shared_ptr<const AtlasImage> atlasImg;
    GLuint atlas(const ProfileRuntime& p){ if(!p.atlas||p.atlas->rgba.empty()) return 0; if(p.atlas!=atlasImg){ atlasImg=p.atlas; if(atlasTex) glDeleteTextures(1,&atlasTex); glGenTextures(1,&atlasTex); glBindTexture(GL_TEXTURE_2D,atlasTex); int lv=1; while(lv<4&&(std::min(p.atlas->w,p.atlas->h)>>lv)>0) lv++; glTexStorage2D(GL_TEXTURE_2D,lv,GL_RGBA8,p.atlas->w,p.atlas->h); glTexSubImage2D(GL_TEXTURE_2D,0,0,0,p.atlas->w,p.atlas->h,GL_RGBA,GL_UNSIGNED_BYTE,p.atlas->rgba.data()); flt(GL_LINEAR); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR); glGenerateMipmap(GL_TEXTURE_2D); } return atlasTex; }
    static bool similar(const std::vector<uint32_t>& a,const uint32_t* b){ if(a.size()!=256*192) return false; uint64_t sum=0; int n=0; for(int i=0;i<256*192;i+=7,n++) for(int k=0;k<24;k+=8) sum+=std::abs(int(a[i]>>k&255)-int(b[i]>>k&255)); return sum<(uint64_t)n*3*5; }
};

SceneRenderer::SceneRenderer():d(std::make_unique<Impl>()){} SceneRenderer::~SceneRenderer()=default;
bool SceneRenderer::init(std::string* err){ bool k=d->init(); if(!k&&err) *err=d->error; return k; }
void SceneRenderer::resetHistory(){ d->havePrev=false; d->pivot=0; d->upSet=false; d->proc.reset(); d->post.resetHistory(); for(auto& s:d->scr) s.hiresValid=false; }
void SceneRenderer::setSynchronous(bool on){ d->tex.synchronous=on; }
SceneRenderer::Output SceneRenderer::render(const Request& r){
    Output o; if(!r.cur||!r.s||!d->init()) return o; Impl& I=*d; const Settings& s=*r.s;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&I.savedFbo); glGetIntegerv(GL_VIEWPORT,I.savedVp); for(int i=0;i<16;i++) glBindSampler(i,0); glDisable(GL_FRAMEBUFFER_SRGB); glDisable(GL_PRIMITIVE_RESTART); glDisable(GL_RASTERIZER_DISCARD);
    int q=I.qi&3; if(I.qUsed[q]){ GLint av=0; glGetQueryObjectiv(I.queries[q*2+1],GL_QUERY_RESULT_AVAILABLE,&av); if(av){ GLuint64 a,b; glGetQueryObjectui64v(I.queries[q*2],GL_QUERY_RESULT,&a); glGetQueryObjectui64v(I.queries[q*2+1],GL_QUERY_RESULT,&b); I.gpuMs=(b-a)*1e-6; } }
    glQueryCounter(I.queries[q*2],GL_TIMESTAMP); I.draws=0; I.buildMs=I.subMs=I.postMs=0;
    int mi=r.bottomIsMain?1:0; auto scrOf=[&](int i)->const CapScreen&{ return i==0?r.cur->top:r.cur->bottom; };
    int rw=std::clamp(r.width>0?r.width:1024,16,7680), rh=std::clamp(r.height>0?r.height:768,16,4320);
    auto fit=[](int w,int h,float a,int& ow,int& oh){ ow=w; oh=(int)std::lround(w/a); if(oh>h){ oh=h; ow=(int)std::lround(h*a); } ow=std::max(ow,1); oh=std::max(oh,1); };
    GLuint scene=0; bool sceneDone=false;
    auto one=[&](int idx,int bw,int bh,bool main)->float{
        const CapScreen& c=scrOf(idx); Impl::Screen& sc=I.scr[idx]; float want=main&&r.aspect>0?std::clamp(r.aspect,1.f,32.f/9):4.f/3; int W,H;
        if(s.gfx_remaster&&c.bitmapDisplay&&!c.has3D&&sc.hiresValid&&r.cur->frame-sc.hiresFrame<12&&std::fabs(sc.aspect-want)<0.01f&&Impl::similar(sc.lastFinal,c.final.data())) return sc.aspect;
        sc.hiresValid=false; bool live=s.gfx_remaster&&c.has3D&&c.enabled&&r.cur->scene; float a=live?std::max(want,4.f/3):4.f/3; fit(bw,bh,a,W,H);
        const int above=main&&live&&idx==1?std::clamp(r.linesAbove,0,192):0; const int low=H-(above?(int)std::lround(H*above/(192.0+above)):0); // rows of the DS picture itself
        if(live&&!sceneDone){ sceneDone=true; scene=I.renderScene(r,r.prev,r.cur,above?float(W)/low:a,low,above); o.sceneW=I.w; o.sceneH=I.h; if(I.rs){ o.vertices=(int)I.rs->vertices.size(); o.triangles=(int)I.rs->indices.size()/3; const SceneStats& t=I.proc.stats(); o.objects=t.objects; o.tracked=t.matched; o.interpolated=t.interpolated; o.trackedShare=t.polyTracked; o.steadyShare=t.polySteady; o.paired=t.paired; o.cut=t.cut; } }
        I.upload(idx,r.cur,live?1:0,r,s.gfx_remaster); I.composite(idx,r.cur,r,W,H,a,live?scene:0,live,above);
        if(live){ sc.hiresValid=true; sc.hiresFrame=r.cur->frame; sc.lastFinal.assign(c.final.begin(),c.final.end()); } return a; };
    o.mainAspect=one(mi,rw,rh,true); auto& m=I.scr[mi]; o.main=m.out; o.mainW=m.ow; o.mainH=m.oh;
    if(r.wantSecond){ int sh=r.secondH>0?r.secondH:std::min(rh,768), sw=r.secondW>0?r.secondW:sh*4/3; o.secondAspect=one(1-mi,sw,sh,false); auto& t=I.scr[1-mi]; o.second=t.out; o.secondW=t.ow; o.secondH=t.oh; }
    I.tex.trim(); glQueryCounter(I.queries[q*2+1],GL_TIMESTAMP); I.qUsed[q]=true; I.qi++;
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
