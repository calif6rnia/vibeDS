#undef QT_NEEDS_QMAIN
#define SDL_MAIN_HANDLED
#include "frontend/glad/glad.h"
#include "../render/SceneRenderer.h"
#include "GameView.h"
#include "../scene/Tessellate.h"
#include <QElapsedTimer>
#include <QOpenGLFramebufferObject>
#include <QOpenGLContext>
#include <QQuickWindow>
#include <QScreen>
#include <QOffscreenSurface>
#include <QThread>
#include <QCoreApplication>
#include <QDebug>
#include <chrono>
#include <cmath>
#include <deque>
#undef main   // Qt headers rename main() on Windows, which would also rename Output::main
namespace duo {
ViewSources& ViewSources::get(){ static ViewSources s; return s; }
ViewStats& ViewStats::get(){ static ViewStats s; return s; }
Layout* GameView::defaultLayout=nullptr;
namespace {
const char* VS=R"(#version 430 core
layout(location=0) uniform vec4 uRect; layout(location=1) uniform vec2 uSize; layout(location=2) uniform float uRot; layout(location=3) uniform vec2 uPic; out vec2 vUv; out vec2 vLocal;
void main(){ vec2 c=vec2(gl_VertexID&1,gl_VertexID>>1); vec2 l=(c-0.5)*uPic; float a=radians(uRot); vec2 r=vec2(cos(a)*l.x-sin(a)*l.y,sin(a)*l.x+cos(a)*l.y); vec2 p=uRect.xy+uRect.zw*0.5+r; vUv=c; vLocal=l; gl_Position=vec4(p.x/uSize.x*2-1,p.y/uSize.y*2-1,0,1); }
)";
const char* FS=R"(#version 430 core
in vec2 vUv; in vec2 vLocal; layout(location=3) uniform vec2 uPic; layout(location=4) uniform float uOpacity; layout(location=5) uniform float uRadius; layout(location=6) uniform bool uTopDown; layout(binding=0) uniform sampler2D uTex; out vec4 o;
void main(){ vec2 uv=uTopDown?vUv:vec2(vUv.x,1-vUv.y); vec4 c=texture(uTex,uv); vec2 q=abs(vLocal)-uPic*0.5+uRadius; float d=length(max(q,0.0))+min(max(q.x,q.y),0.0)-uRadius; float a=uRadius>0?clamp(0.5-d,0.0,1.0):1.0; a*=uOpacity; o=vec4(c.rgb*a,a); }
)";
GLuint mk(GLenum t,const char* s){ GLuint h=glCreateShader(t); glShaderSource(h,1,&s,nullptr); glCompileShader(h); GLint ok; glGetShaderiv(h,GL_COMPILE_STATUS,&ok); if(!ok){ char b[2048]; glGetShaderInfoLog(h,2048,nullptr,b); qWarning("GameView shader: %s",b);} return h; }
// Pictures handed to Windows that the graphics card has not finished. The driver would queue several: every one is a full picture of delay.
std::deque<GLsync> g_queue; // render thread only
void waitQueue(){ while(g_queue.size()>1){ glClientWaitSync(g_queue.front(),GL_SYNC_FLUSH_COMMANDS_BIT,100000000ull); glDeleteSync(g_queue.front()); g_queue.pop_front(); } }
}
void GameView::swapped(){ if(!glad_glFenceSync||!QOpenGLContext::currentContext()) return; g_queue.push_back(glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0)); if(g_queue.size()>8){ glDeleteSync(g_queue.front()); g_queue.pop_front(); }
    if(auto& vs=ViewStats::get(); vs.watching){ const double n=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); std::lock_guard l(vs.traceLock); for(size_t i=vs.shown.size();i-->0&&vs.shown[i].swapped==0;) vs.shown[i].swapped=n; } }
namespace {
class R : public QQuickFramebufferObject::Renderer {
public:
    std::unique_ptr<SceneRenderer> sr, orig; double split=0; bool failed=false,glReady=false; GLuint prog=0,vao=0; LayoutResult l; QSizeF item; qreal dpr=1; bool cmp=false,hide=false,run=true,preview=false; bool haveLayout=false; QElapsedTimer clk; qint64 lastNs=0; double fps=0; uint64_t lastScene=~0ull; bool newPair=false; QQuickWindow* win=nullptr; double budget=0; // ms between two pictures of the screen; more than 120 a second is no reason to draw coarser
    ~R() override { sr.reset(); orig.reset(); if(prog) glDeleteProgram(prog); if(vao) glDeleteVertexArrays(1,&vao); }
    QOpenGLFramebufferObject* createFramebufferObject(const QSize& s) override { QOpenGLFramebufferObjectFormat f; f.setAttachment(QOpenGLFramebufferObject::NoAttachment); return new QOpenGLFramebufferObject(s.expandedTo({1,1}),f); }
    void synchronize(QQuickFramebufferObject* i) override { auto* v=static_cast<GameView*>(i); win=v->window(); dpr=win?win->effectiveDevicePixelRatio():1; budget=std::max(1000.0/120,1000.0/std::max(30.0,win&&win->screen()?win->screen()->refreshRate():60.0)); item=v->size(); cmp=v->compareStandard; split=v->splitCompare; hide=v->hideUi; run=v->running; preview=v->preview; if(auto* L=v->layoutObject()){ l=L->result(); haveLayout=true; } }
    void quad(GLuint tex,const ScreenPlacement& p,double sx,double sy,bool top,float radius){ if(!tex) return; const float x=p.rect.x()*sx,y=p.rect.y()*sy,w=p.rect.width()*sx,h=p.rect.height()*sy; const bool sw=(p.rotation%180)!=0; glUniform4f(0,x,y,w,h); glUniform1f(2,p.rotation); glUniform2f(3,sw?h:w,sw?w:h); glUniform1f(4,p.opacity); glUniform1f(5,radius); glUniform1i(6,top); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,tex); glDrawArrays(GL_TRIANGLE_STRIP,0,4); }
    void render() override {
        QElapsedTimer cpu; cpu.start();
        if(!glReady && !failed){ glReady=true; raiseThreadPriority(); if(!gladLoadGLLoader([](const char* n)->void*{ return (void*)QOpenGLContext::currentContext()->getProcAddress(n); })) failed=true; }
        GLint fbo=0; glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&fbo); const QSize fs=framebufferObject()->size();
        auto clear=[&]{ glBindFramebuffer(GL_FRAMEBUFFER,fbo); glViewport(0,0,fs.width(),fs.height()); glDisable(GL_SCISSOR_TEST); glDisable(GL_DEPTH_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_CULL_FACE); glColorMask(1,1,1,1); glClearColor(0,0,0,0); glClear(GL_COLOR_BUFFER_BIT); };
        waitQueue(); PacketPtr a,b,ahead; double ph=1; auto& src=ViewSources::get(); if(!failed&&src.packets) src.packets(a,b,ph,ahead);
        if(failed||!b||(!haveLayout&&!preview)){ clear(); if(run) update(); return; }
        if(!sr){ // only with the first picture of a game: its shaders take most of a second the first time, and the start window must not wait for them (prepareShaders does that beside it)
            sr=std::make_unique<SceneRenderer>(); std::string e; QElapsedTimer ti; ti.start(); if(!sr->init(&e)){ failed=true; qWarning("SceneRenderer: %s",e.c_str()); clear(); return; }
            prog=glCreateProgram(); glAttachShader(prog,mk(GL_VERTEX_SHADER,VS)); glAttachShader(prog,mk(GL_FRAGMENT_SHADER,FS)); glLinkProgram(prog); glGenVertexArrays(1,&vao); qInfo("renderer ready in %lld ms",(long long)ti.elapsed()); }
        Settings s=src.settings?src.settings():Settings{}; if(cmp) s.gfx_remaster=false; if(s.disp_lowdelay) s.gfx_interp=false; if(!s.gfx_remaster) ahead=nullptr; auto pr=src.profile?src.profile():nullptr;
        LayoutResult L=l; if(preview){ // fit the main screen in the item, second not drawn
            LayoutInput in; in.width=item.width(); in.height=item.height(); in.has3DTop=b->top.has3D; in.has3DBottom=b->bottom.has3D; Settings one=s; one.disp_layout=0; one.disp_pip=false; L=computeLayout(one,in); L.second.visible=false; }
        const double sx=fs.width()/std::max(1.0,item.width()), sy=fs.height()/std::max(1.0,item.height());
        auto dims=[&](const ScreenPlacement& p,int& w,int& h){ const bool sw=(p.rotation%180)!=0; w=std::lround((sw?p.rect.height():p.rect.width())*sx); h=std::lround((sw?p.rect.width():p.rect.height())*sy); };
        SceneRenderer::Request q; q.prev=a; q.cur=b; q.ahead=ahead; q.t=float(ph); q.s=&s; q.cam=src.camera?src.camera():CameraParams{}; dims(L.main,q.width,q.height); q.aspect=float(L.main.aspect); q.linesAbove=L.main.above; q.bottomIsMain=L.main.bottom; q.hideUi=hide; q.profile=pr.get(); q.wantSecond=L.second.visible; dims(L.second,q.secondW,q.secondH);
        q.budgetMs=budget; q.width=std::max(1,q.width); q.height=std::max(1,q.height);
        if(auto& vs=ViewStats::get(); vs.tracing&&!preview&&!cmp){ std::lock_guard l(vs.traceLock); if(vs.trace.size()<4096) vs.trace.push_back({std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(),float(ph),b->frame,q.cam}); }
        if(auto& vs=ViewStats::get(); vs.watching&&!preview&&!cmp){ const auto& c=ahead?ahead:b; std::lock_guard l(vs.traceLock); if(vs.shown.size()<8192) vs.shown.push_back({std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(),0,b->frame,c->scene?c->scene->sceneId:0,b->scene?b->scene->sceneId:0,s.gfx_interp?float(ph):1.f,b->keys}); }
        const double tPack=cpu.nsecsElapsed()/1e6; auto o=sr->render(q);
        // Side by side: the same frame once more as the original. Its own renderer keeps the history and buffers of the remaster untouched.
        const bool sweep=split>0&&!cmp&&!preview&&s.gfx_remaster; SceneRenderer::Output os; if(sweep){ if(!orig) orig=std::make_unique<SceneRenderer>(); Settings t=s; t.gfx_remaster=false; auto p=q; p.s=&t; os=orig->render(p); }
        clear(); glEnable(GL_BLEND); glBlendEquation(GL_FUNC_ADD); glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA); glUseProgram(prog); glBindVertexArray(vao); glBindSampler(0,0); glUniform2f(1,fs.width(),fs.height());
        // The renderer decides the real shape (the original picture is always 4:3): never stretch it, and draw it texel for pixel when it has the size of its place.
        auto quadFit=[&](GLuint tex,ScreenPlacement p,int tw,int th,float asp,float radius){ int w,h; dims(p,w,h); if(asp<=0||w<=0||h<=0||tw<=0||th<=0) return; double fw=std::min(double(w),double(h)*asp), fh=fw/asp; if(std::fabs(fw-tw)<=1.5&&std::fabs(fh-th)<=1.5){ fw=tw; fh=th; } if(p.rotation%180) std::swap(fw,fh);
            const double x=std::round(p.rect.x()*sx+(p.rect.width()*sx-fw)/2), y=std::round(p.rect.y()*sy+(p.rect.height()*sy-fh)/2); p.rect=QRectF(x,y,fw,fh); quad(tex,p,1,1,o.topDown,radius); };
        const float rad=L.dual?0.f:float(10*sy);
        if(L.main.visible) quadFit(o.main,L.main,o.mainW,o.mainH,o.mainAspect,0); if(L.second.visible) quadFit(o.second,L.second,o.secondW,o.secondH,o.secondAspect,rad);
        if(sweep&&os.main){ const int x=std::clamp(int(std::lround((L.main.rect.x()+L.main.rect.width()*std::min(split,1.0))*sx)),0,fs.width()); o.topDown=os.topDown;
            glEnable(GL_SCISSOR_TEST); glScissor(0,0,x,fs.height()); glClearColor(0,0,0,0); glClear(GL_COLOR_BUFFER_BIT);
            if(L.main.above){ const double y=L.main.rect.height()*L.main.above/(192.0+L.main.above); L.main.rect.setTop(L.main.rect.top()+y); } // joined: the original lies on its own lines
            if(L.main.visible) quadFit(os.main,L.main,os.mainW,os.mainH,os.mainAspect,0); if(L.second.visible) quadFit(os.second,L.second,os.secondW,os.secondH,os.secondAspect,rad); glDisable(GL_SCISSOR_TEST); }
        glUseProgram(0); glBindVertexArray(0); glDisable(GL_BLEND);
        auto& st=ViewStats::get(); { std::lock_guard l(st.textMx); if(st.shaderError!=o.shaderError) st.shaderError=o.shaderError; } st.gpuMs=o.gpuMs; st.draws=o.drawCalls; st.texPending=o.texPending; st.sceneW=o.sceneW; st.sceneH=o.sceneH; if(!preview&&o.sceneH){ st.fullW=o.sceneW; st.fullH=o.sceneH; st.fullAuto=s.gfx_scale<1; } st.cpuMs=cpu.nsecsElapsed()/1e6; for(auto& e:{std::pair{&st.buildMs,o.buildMs},std::pair{&st.submitMs,o.submitMs},std::pair{&st.postMs,o.postMs}}) *e.first=e.first->load()*0.95+e.second*0.05; for(int i=0;i<8;i++){ st.cpuPart[i]=st.cpuPart[i]*0.95+o.cpuPart[i]*0.05; st.gpuPart[i]=st.gpuPart[i]*0.95+o.gpuPart[i]*0.05; } st.packMs=st.packMs*0.95+tPack*0.05; if(const double all=st.cpuMs; all>st.worstMs){ st.worstMs=all; for(int i=0;i<8;i++) st.worstPart[i]=o.cpuPart[i]; st.worstPart[8]=tPack; } st.phase=ph; ++st.presented; if(const auto& c=ahead?ahead:b;c->scene&&c->scene->sceneId!=lastScene){ lastScene=c->scene->sceneId; ++st.newScenes; newPair=true; }
        if(o.sceneW){ st.triangles=o.triangles; st.objects=o.objects; st.interpolated=o.interpolated; if(o.paired&&o.cut&&o.interpolated) ++st.cutLerps; // nothing may be blended across a cut
            if(newPair&&o.paired){ newPair=false; st.tracked=o.tracked; st.trackShare=o.trackedShare; st.steadyShare=o.steadyShare; if(o.cut) ++st.cuts; else { ++st.trackScenes; st.trackSum=st.trackSum+o.trackedShare; st.steadySum=st.steadySum+o.steadyShare; if(o.trackedShare<st.trackMin) st.trackMin=double(o.trackedShare); } } }
        if(!clk.isValid()) clk.start(); const qint64 n=clk.nsecsElapsed(); if(lastNs&&n>lastNs){ const double f=1e9/double(n-lastNs); fps=fps?fps*0.95+f*0.05:f; st.presentFps=fps; const uint32_t k=st.frames.load(); st.frameMs[k%ViewStats::kFrames]=float(double(n-lastNs)/1e6); st.frames=k+1; } lastNs=n;
        if(run) update();
    }
};
}
GameView::GameView(QQuickItem* p):QQuickFramebufferObject(p){ setTextureFollowsItemSize(true); if(defaultLayout) setLayoutObject(defaultLayout); connect(this,&GameView::optionsChanged,this,[this]{ if(lay&&!preview) lay->setStandard(compareStandard); update(); }); }
void GameView::setLayoutObject(Layout* l){ if(l==lay) return; if(lay) lay->disconnect(this); lay=l; if(l) connect(l,&Layout::changed,this,&QQuickItem::update); emit layoutObjectChanged(); update(); }
// The driver keeps what it compiled; the real renderer then gets its shaders in a moment instead of holding up the first picture of a game.
void GameView::prepareShaders(){ auto* sur=new QOffscreenSurface; auto* share=QOpenGLContext::globalShareContext(); if(!share){ delete sur; return; } sur->setFormat(share->format()); sur->create(); auto* cx=new QOpenGLContext; cx->setFormat(share->format()); cx->setShareContext(share); if(!cx->create()||!sur->isValid()){ delete cx; delete sur; return; }
    auto* th=QThread::create([cx,sur]{ QElapsedTimer t; t.start(); if(cx->makeCurrent(sur)){ if(gladLoadGLLoader([](const char* n)->void*{ return (void*)QOpenGLContext::currentContext()->getProcAddress(n); })){ SceneRenderer w; std::string e; const bool ok=w.init(&e); glFinish(); qInfo("shaders prepared in %lld ms%s",(long long)t.elapsed(),ok?"":" (failed)"); } cx->doneCurrent(); } cx->moveToThread(qApp->thread()); });
    cx->moveToThread(th); QObject::connect(th,&QThread::finished,qApp,[cx,sur,th]{ delete cx; delete sur; th->deleteLater(); }); QObject::connect(qApp,&QCoreApplication::aboutToQuit,th,[th]{ th->wait(5000); },Qt::DirectConnection); th->start(QThread::LowPriority); }
void GameView::setRunning(bool r){ if(r==running) return; running=r; emit optionsChanged(); update(); }
QQuickFramebufferObject::Renderer* GameView::createRenderer() const { return new R; }
}
