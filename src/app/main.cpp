#include <chrono>
#include <thread>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QQuickStyle>
#include <QSurfaceFormat>
#include <QCommandLineParser>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QJsonDocument>
#include <QJsonObject>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <qpa/qwindowsysteminterface.h>
#include <QTimer>
#include <QScreen>
#include <QStyleHints>
#include <atomic>
#include <mutex>
#include <windows.h>
#include "SettingsStore.h"
#include "AppController.h"
#include "Automation.h"
#include "StartWindow.h"
#include <QEventLoop>
#include <QQmlComponent>
#include "CheatsModel.h"
#include "GbaSlot.h"
#include "../replay/ReplayPlayer.h"
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "shared/PictureHold.h"
#include "GameView.h"
#include "MotionProbe.h"
#include "../render/SceneRenderer.h"
#include "../fx/RayTracer.h"
#include "../core/SessionController.h"
#include "../core/StatesModel.h"
#include "../input/InputManager.h"
#include "../input/MicInput.h"
#include "NDS.h"
#include "../input/LayoutEngine.h"
#include "../library/LibraryModel.h"
#include "../profile/ProfileManager.h"
#include "../replay/ReplayController.h"
#include "../fx/PostPipeline.h"
int duoUiResAnchor();
// Laptops and PCs with two graphics cards: both drivers read these from the program and then use the fast card.
extern "C" { __declspec(dllexport) unsigned long NvOptimusEnablement=1; __declspec(dllexport) int AmdPowerXpressRequestHighPerformance=1; }
using namespace duo;
class StatsObject : public QObject {
Q_OBJECT
    Q_PROPERTY(double gpuMs READ gpu NOTIFY tick) Q_PROPERTY(double cpuMs READ cpu NOTIFY tick) Q_PROPERTY(double presentFps READ fps NOTIFY tick) Q_PROPERTY(int sceneW READ w NOTIFY tick) Q_PROPERTY(int sceneH READ h NOTIFY tick) Q_PROPERTY(int draws READ draws NOTIFY tick) Q_PROPERTY(int triangles READ triangles NOTIFY tick) Q_PROPERTY(int texPending READ texPending NOTIFY tick) Q_PROPERTY(double presented READ presented NOTIFY tick) Q_PROPERTY(double newScenes READ scenes NOTIFY tick)
    Q_PROPERTY(int fullW READ fullW NOTIFY tick) Q_PROPERTY(int fullH READ fullH NOTIFY tick) Q_PROPERTY(bool fullAuto READ fullAuto NOTIFY tick) // 3D size of the big view, also while the menu shows its small preview
    Q_PROPERTY(QString shaderError READ shaderError NOTIFY tick)   // why the chosen user shader is not used
    // Object tracking between game frames. Ratios are shares of the 3D polygons, 0..1; avg/min/steady cover the scenes since resetTracking(), camera cuts not included.
    Q_PROPERTY(int objects READ objects NOTIFY tick) Q_PROPERTY(int tracked READ tracked NOTIFY tick) Q_PROPERTY(int interpolated READ interpolated NOTIFY tick) Q_PROPERTY(double trackedRatio READ ratio NOTIFY tick) Q_PROPERTY(double trackedAvg READ avg NOTIFY tick) Q_PROPERTY(double trackedMin READ tmin NOTIFY tick) Q_PROPERTY(double trackedSteady READ steady NOTIFY tick) Q_PROPERTY(double trackedScenes READ tscenes NOTIFY tick) Q_PROPERTY(double cuts READ cuts NOTIFY tick) Q_PROPERTY(double cutLerps READ cutLerps NOTIFY tick)
public: StatsObject(QObject* p):QObject(p){ auto* t=new QTimer(this); connect(t,&QTimer::timeout,this,&StatsObject::tick); t->start(500); }
    QString shaderError(){ auto& v=ViewStats::get(); std::lock_guard l(v.textMx); return QString::fromStdString(v.shaderError); }
    double gpu(){return ViewStats::get().gpuMs;} double cpu(){return ViewStats::get().cpuMs;} double fps(){return ViewStats::get().presentFps;} int w(){return ViewStats::get().sceneW;} int h(){return ViewStats::get().sceneH;} int draws(){return ViewStats::get().draws;} int triangles(){return ViewStats::get().triangles;} Q_INVOKABLE int texturesPending(){return ViewStats::get().texPending;} int texPending(){return ViewStats::get().texPending;} double presented(){return double(ViewStats::get().presented);} double scenes(){return double(ViewStats::get().newScenes);}
    int objects(){return ViewStats::get().objects;} int tracked(){return ViewStats::get().tracked;} int interpolated(){return ViewStats::get().interpolated;} double ratio(){return ViewStats::get().trackShare;} double tmin(){return ViewStats::get().trackMin;} double tscenes(){return double(ViewStats::get().trackScenes);} double cuts(){return double(ViewStats::get().cuts);} double cutLerps(){return double(ViewStats::get().cutLerps);}
    double avg(){auto& v=ViewStats::get(); return v.trackScenes?v.trackSum/double(v.trackScenes):0;} double steady(){auto& v=ViewStats::get(); return v.trackScenes?v.steadySum/double(v.trackScenes):0;}
    Q_INVOKABLE void resetTracking(){auto& v=ViewStats::get(); v.trackScenes=0; v.trackSum=0; v.steadySum=0; v.trackMin=1; v.cuts=0; v.cutLerps=0;}
    Q_INVOKABLE void restart(){ auto& v=ViewStats::get(); v.frames=0; v.swaps=0; v.worstMs=0; }
    // Measuring: draws (bits of SceneRenderer::oldWay) and paces (8) like the version before, 16 = lighting passes and 32 = 2D filter as they were, to compare both ways under the same load
    Q_INVOKABLE void oldWay(int bits){ SceneRenderer::oldWay=(bits&7)|(bits&32?8:0); SessionController::oldPacing=(bits&8)!=0; PostPipeline::reference=(bits&16)!=0; }
    // Average ms per lighting pass (graphics card, processor) since the last call with true; false only reads and stops
    Q_INVOKABLE QVariantMap passes(bool restart){ std::lock_guard l(PostPipeline::liveLock); QVariantMap m; double g=0,c=0; for(auto&[n,t]:PostPipeline::liveSum) if(t.n){ m[QString::fromStdString(n)]=QVariantList{std::round(t.gpu/t.n*1000)/1000,std::round(t.cpu/t.n*1000)/1000}; g+=t.gpu/t.n; c+=t.cpu/t.n; } if(!m.isEmpty()) m["sum"]=QVariantList{std::round(g*1000)/1000,std::round(c*1000)/1000}; PostPipeline::liveSum.clear(); PostPipeline::timing=restart; return m; }
    int fullW(){return ViewStats::get().fullW;} int fullH(){return ViewStats::get().fullH;} bool fullAuto(){return ViewStats::get().fullAuto!=0;}
    Q_INVOKABLE void slowCard(double ms){ SceneRenderer::testGpuMs=float(ms); } // tests: as if the graphics card needed this much longer
    Q_INVOKABLE QVariantMap worst(){ auto& v=ViewStats::get(); QVariantMap m; static const char* k[]={"build","upload","draws","resolve","effects","2d","composite","rest","before"}; for(int i=0;i<9;i++) m[k[i]]=std::round(v.worstPart[i]*100)/100; m["cpuMs"]=std::round(v.worstMs*100)/100; return m; }
    // Evenness of the picture: time between finished buffer swaps since restart(), and where the time of a frame goes.
    Q_INVOKABLE QVariantMap pacing(){ auto& v=ViewStats::get(); const int n=int(std::min<uint32_t>(v.swaps,ViewStats::kFrames)); if(n<3) return {{"frames",n}}; std::vector<float> t(n); double sum=0,sq=0; for(int i=0;i<n;i++){ t[i]=v.swapMs[i]; sum+=t[i]; } const double m=sum/n; for(float x:t) sq+=(x-m)*(x-m); std::sort(t.begin(),t.end()); const double med=t[n/2]; int late=0; for(float x:t) late+=x>med*1.6; auto r=[](double x){ return std::round(x*100)/100; };
        return {{"frames",n},{"fps",r(1000/m)},{"medianMs",r(med)},{"deviationMs",r(std::sqrt(sq/n))},{"p99Ms",r(t[std::min(n-1,n*99/100)])},{"maxMs",r(t[n-1])},{"late",late}}; }
    Q_INVOKABLE QVariantMap parts(){ auto& v=ViewStats::get(); static const char* k[]={"build","upload","draws","resolve","effects","2d","composite","rest"}; QVariantMap c,g; for(int i=0;i<8;i++){ c[k[i]]=std::round(v.cpuPart[i]*100)/100; g[k[i]]=std::round(v.gpuPart[i]*100)/100; } c["before"]=std::round(v.packMs*100)/100; return {{"cpu",c},{"gpu",g}}; }
    Q_INVOKABLE QVariantMap rayTracing(int minDiv=0){ if(minDiv>=2&&minDiv<=4) RayTracer::minDiv=minDiv; auto& r=RayTracer::stats; auto f=[](double x){ return std::round(x*100)/100; }; return {{"ms",f(r.ms)},{"traceMs",f(r.traceMs)},{"buildMs",f(r.buildMs)},{"waitMs",f(r.waitMs)},{"memMB",f(r.memMB)},{"level",r.level.load()},{"div",r.div.load()},{"triangles",r.triangles.load()},{"source",r.source.load()},{"frames",r.frames.load()},{"stepDowns",r.stepDowns.load()},{"rebuilds",r.rebuilds.load()},{"dispatches",r.dispatches.load()}}; }
    // Every shown frame between startTrace() and stopTrace(): [ms, phase between the two game frames, game frame, camera yaw, pitch, zoom, panX, panY]
    Q_INVOKABLE void startTrace(){ auto& v=ViewStats::get(); std::lock_guard l(v.traceLock); v.trace.clear(); v.tracing=true; }
    Q_INVOKABLE QVariantList stopTrace(){ auto& v=ViewStats::get(); v.tracing=false; std::lock_guard l(v.traceLock); QVariantList r; for(auto& t:v.trace) r.append(QVariant(QVariantList{t.ms,double(t.phase),double(t.frame),double(t.cam.yaw),double(t.cam.pitch),double(t.cam.zoom),double(t.cam.panX),double(t.cam.panY)})); return r; }
    // Shown frames since restart(): count, average ms, fps, mean of the slowest 1 % (as fps), share above 1/60 s, and CPU parts.
    Q_INVOKABLE QVariantMap summary(){ auto& v=ViewStats::get(); const int n=int(std::min<uint32_t>(v.frames,ViewStats::kFrames)); if(n<2) return {{"frames",n}}; std::vector<float> t(n); double sum=0; int slow=0; for(int i=0;i<n;i++){ t[i]=v.frameMs[i]; sum+=t[i]; slow+=t[i]>1000.f/60; } std::sort(t.begin(),t.end(),std::greater<float>()); const int w=std::max(1,n/100); double worst=0; for(int i=0;i<w;i++) worst+=t[i];
        return {{"frames",n},{"avgMs",sum/n},{"fps",1000*n/sum},{"low1Fps",1000*w/worst},{"over16",double(slow)/n},{"cpuMs",double(v.cpuMs)},{"buildMs",double(v.buildMs)},{"submitMs",double(v.submitMs)},{"postMs",double(v.postMs)},{"gpuMs",double(v.gpuMs)}}; }
signals: void tick(); };
class TestPad : public QObject {
Q_OBJECT   // exposed as `TestPad` only with --test: feeds the real controller pipeline
public: InputManager* in; SessionController* game=nullptr; std::vector<double> gameMs; TestPad(InputManager* i,QObject* p):QObject(p),in(i){}
    // 32 bit words that follow a marker text (4 byte aligned) in the emulated main memory; empty when it is not there
    Q_INVOKABLE QVariantList ram(const QString& marker,int words){ QVariantList r; const QByteArray k=marker.toLatin1(); if(game&&!k.isEmpty()) game->invokeOnEmuSync([&](EmuSession& e){ auto* n=e.nds(); if(!n) return; const uint32_t z=n->MainRAMMask+1,len=uint32_t(k.size()); for(uint32_t a=0;a+len+uint32_t(words)*4<=z;a+=4) if(!memcmp(n->MainRAM+a,k.constData(),len)){ for(int i=0;i<words;i++){ qint32 v; memcpy(&v,n->MainRAM+a+len+uint32_t(i)*4,4); r<<v; } return; } }); return r; }
    // restarts the running game with this clock, for pictures of other seasons
    Q_INVOKABLE bool clock(int y,int mo,int d,int h,int mi){ if(!game||!game->invokeOnEmuSync([=](EmuSession& e){ e.setRtc(y,mo,d,h,mi,0); })) return false; game->reset(); return true; }
    Q_INVOKABLE void set(const QVariantMap& m){ PadState s; s.buttons=m.value("buttons").toUInt(); s.lx=m.value("lx").toFloat(); s.ly=m.value("ly").toFloat(); s.rx=m.value("rx").toFloat(); s.ry=m.value("ry").toFloat(); s.lt=m.value("lt").toFloat(); s.rt=m.value("rt").toFloat(); in->injectPad(s); }
    Q_INVOKABLE void clear(){ in->clearInjectedPad(); }
    // Button to picture. From the state the game is in now: first counts, inside the emulator, after how many frames the 3D scene differs because of D-pad right
    // (the delay of the game itself, for both halves of a 30 fps step); then presses it n times at uneven moments and looks at the pictures that were shown.
    std::vector<uint8_t> start; int react[2]={-1,-1}; std::vector<double> first,half,full,add[3]; /* add: without the frames the game itself needs */ int early=0,pics=0; int left=0; bool delayDone=true;
    Q_INVOKABLE void delayRun(int n){ delayDone=false; first.clear(); half.clear(); full.clear(); gameMs.clear(); for(auto& v:add) v.clear(); early=pics=0; left=n; if(!game_()){ delayDone=true; return; }
        game->invokeOnEmuSync([&](EmuSession& e){ e.saveState(start); std::string er; for(int par=0;par<2;par++){ react[par]=-1; e.loadState(start.data(),start.size(),&er); uint64_t a=0,b=0; const InputFrame none; for(int i=0;i<30||(i<34&&(a!=b)!=(par==1));i++){ auto p=e.runFrame(none,true); a=b; b=p&&p->scene?p->scene->sceneId:0; }
                if((a!=b)!=(par==1)) continue; std::vector<uint8_t> mid; e.saveState(mid); std::vector<uint64_t> h[2]; for(int k=0;k<2;k++){ e.loadState(mid.data(),mid.size(),&er); InputFrame in; if(k) in.keys&=~16u; for(int i=0;i<24;i++){ auto p=e.runFrame(in,true); uint64_t v=1469598103934665603ull; if(p&&p->scene){ auto add=[&](const void* d,size_t z){ auto* c=static_cast<const uint32_t*>(d); for(size_t q=0;q<z/4;q++) v=(v^c[q])*1099511628211ull; }; add(p->scene->matrices.data(),p->scene->matrices.size()*sizeof(CapMatrix)); } h[k].push_back(v); } }
                for(int i=0;i<24;i++) if(h[0][i]!=h[1][i]){ react[par]=i; break; } }
            e.loadState(start.data(),start.size(),&er); });
        QTimer::singleShot(700,this,[this]{ trial(); }); }
    SessionController* game_(){ return game&&game->running()?game:nullptr; }
    static double nowMs(){ return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
    void trial(){ if(!left||!game_()){ delayDone=true; return; } --left; game->invokeOnEmu([this](EmuSession& e){ std::string er; e.loadState(start.data(),start.size(),&er); });
        QTimer::singleShot(650+(left*37)%50,Qt::PreciseTimer,this,[this]{ auto& v=ViewStats::get(); { std::lock_guard l(v.traceLock); v.shown.clear(); } v.watching=true; QTimer::singleShot(80,Qt::PreciseTimer,this,[this]{ PadState s; s.buttons=1u<<14; const double t=nowMs(); in->injectPad(s); QTimer::singleShot(330,this,[this,t]{ ViewStats::get().watching=false; in->injectPad({}); judge(t); trial(); }); }); }); }
    void judge(double t){ std::vector<ViewStats::Shown> s; { std::lock_guard l(ViewStats::get().traceLock); s=ViewStats::get().shown; } size_t k=0; while(k<s.size()&&(s[k].keys&16)) k++; if(k==s.size()) return; const uint64_t f0=s[k].frame; uint64_t a=0,b=0; for(auto& x:s){ if(x.frame<=f0-1) b=x.own; if(x.frame<=f0-2) a=x.own; }
        const int g=react[a!=b]; if(g<0) return; size_t j=k; while(j<s.size()&&s[j].frame<f0+g) j++; if(j==s.size()) return; const uint64_t want=s[j].own; double r[3]={0,0,0}; const float lim[3]={0.02f,0.5f,0.97f}; for(auto& x:s) for(int q=0;q<3;q++) if(!r[q]&&x.swapped>t&&(x.scene>want||(x.scene==want&&x.phase>=lim[q]))) r[q]=x.swapped-t; if(!r[2]) return; for(auto& x:s){ pics++; early+=x.scene>x.own; } for(int q=0;q<3;q++) add[q].push_back(r[q]-(g+1)*1000/59.8261); first.push_back(r[0]); half.push_back(r[1]); full.push_back(r[2]); gameMs.push_back((g+1)*1000/59.8261); }
    // Exact motion measurement, see MotionProbe.h
    Q_INVOKABLE QVariantMap motion(const QString& file,const QVariantList& keys,int framesPerPart,double hz){ QVariantMap r{{"error","no game"}}; auto& v=ViewSources::get(); if(!game_()||!v.settings) return r; const Settings s=v.settings(); const auto pr=v.profile?v.profile():nullptr; game->invokeOnEmuSync([&](EmuSession& e){ r=motionProbe(e,file,keys,framesPerPart,hz,s,pr.get()); }); return r; }
    // The pictures really shown between shownStart() and shownStop(): [ms drawn, ms handed to Windows, scene number + place between two scenes]
    Q_INVOKABLE void shownStart(){ auto& v=ViewStats::get(); std::lock_guard l(v.traceLock); v.shown.clear(); v.watching=true; }
    Q_INVOKABLE QVariantList shownStop(){ auto& v=ViewStats::get(); v.watching=false; std::lock_guard l(v.traceLock); QVariantList r; for(auto& x:v.shown) r.append(QVariant(QVariantList{x.drawn,x.swapped,double(x.scene)-1+x.phase})); return r; }
    Q_INVOKABLE QVariantMap delayResult(){ auto med=[](std::vector<double> v){ if(v.empty()) return 0.0; std::sort(v.begin(),v.end()); return std::round(v[v.size()/2]*10)/10; }; auto mx=[](const std::vector<double>& v){ return v.empty()?0.0:std::round(*std::max_element(v.begin(),v.end())*10)/10; };
        return {{"done",delayDone},{"presses",int(first.size())},{"reactEven",react[0]},{"reactOdd",react[1]},{"gameMs",med(gameMs)},{"firstMs",med(first)},{"firstMaxMs",mx(first)},{"halfMs",med(half)},{"fullMs",med(full)},{"addFirstMs",med(add[0])},{"addHalfMs",med(add[1])},{"addFullMs",med(add[2])},{"earlyShare",pics?std::round(100.0*early/pics)/100:0}}; }
    // a software controller in SDL itself, so that rumble takes the whole way to a device; rumbles() = {starts, stops, low, high} it received
    std::atomic<int> starts{0},stops{0},low{0},high{0};
    Q_INVOKABLE bool plug(){ SDL_VirtualJoystickDesc d{}; d.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION; d.type=SDL_JOYSTICK_TYPE_GAMECONTROLLER; d.naxes=SDL_CONTROLLER_AXIS_MAX; d.nbuttons=SDL_CONTROLLER_BUTTON_MAX; d.vendor_id=0x1209; d.product_id=0xD005; d.name="vibeDS test pad"; d.userdata=this;
        d.Rumble=[](void* u,Uint16 l,Uint16 h){ auto* t=static_cast<TestPad*>(u); if(l||h){ t->starts++; t->low=l; t->high=h; } else t->stops++; return 1; };   /* this SDL2 sits on SDL3, which gets the value unchanged: there 1 means it worked */ return SDL_JoystickAttachVirtualEx(&d)>=0; }
    // presses A of that software controller n times for ms milliseconds while the interface thread does nothing else: every press must reach the game and drawing must go on
    Q_INVOKABLE QVariantMap taps(int n,int ms){ SDL_Joystick* j=nullptr; for(int i=0;i<SDL_NumJoysticks()&&!j;i++) if(SDL_JoystickIsVirtual(i)) j=SDL_JoystickOpen(i); if(!j) return {{"sent",0}}; const uint32_t a=in->pressesOfA(); const quint64 s=ViewStats::get().swaps;
        for(int i=0;i<n;i++){ SDL_JoystickSetVirtualButton(j,SDL_CONTROLLER_BUTTON_B,1); Sleep(ms); SDL_JoystickSetVirtualButton(j,SDL_CONTROLLER_BUTTON_B,0); Sleep(83+i%7*5); } const quint64 e=ViewStats::get().swaps; SDL_JoystickClose(j); return {{"sent",n},{"seen",int(in->pressesOfA()-a)},{"pictures",qint64(e-s)}}; }
    Q_INVOKABLE QVariantMap rumbles(){ return {{"starts",starts.load()},{"stops",stops.load()},{"low",low.load()},{"high",high.load()}}; }
    Q_INVOKABLE QVariantMap input(){ auto f=in->peek(); return {{"keys",f.keys},{"touching",f.touching},{"x",f.x},{"y",f.y}}; } };
static QString pickDataDir(const QString& arg){ if(!arg.isEmpty()) return QDir(arg).absolutePath(); const QString exe=QCoreApplication::applicationDirPath(); if(QFile::exists(exe+"/portable.txt")){ const QString u=exe+"/user"; if(QDir().mkpath(u)&&QFileInfo(u).isWritable()) return u; } return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation).replace("Local","Roaming")+"/vibeDS"; }
static QFile* g_log=nullptr; static std::mutex g_logMx;
static void logHandler(QtMsgType t,const QMessageLogContext&,const QString& m){ std::lock_guard l(g_logMx); const char* n[]={"debug","warn","error","fatal","info"}; const QByteArray b=QString("[%1] %2\n").arg(n[t],m).toUtf8(); if(g_log){ g_log->write(b); g_log->flush(); } fputs(b.constData(),stderr); fflush(stderr); }
// Start timing in vibeds.log: milliseconds since Windows created the process, so loading the program itself is included.
static qint64 sinceStart(){ FILETIME c,e,k,u,n; GetProcessTimes(GetCurrentProcess(),&c,&e,&k,&u); GetSystemTimePreciseAsFileTime(&n); auto v=[](FILETIME f){ return (qint64(f.dwHighDateTime)<<32)|f.dwLowDateTime; }; return (v(n)-v(c))/10000; }
static void mark(const char* what){ qInfo("start %lld ms %s",(long long)sinceStart(),what); }
int main(int argc,char** argv){ const qint64 tMain=sinceStart();
    qputenv("QSG_RENDER_LOOP","threaded"); qputenv("SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS","1"); if(qEnvironmentVariableIsSet("VIBEDS_HIDE")) qputenv("SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT","0x1209/0xD005");   /* hidden tests leave the real controllers alone */
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    const bool lowRate=qEnvironmentVariableIsSet("VIBEDS_HIDE")&&!qEnvironmentVariableIsSet("VIBEDS_FULLRATE"); if(lowRate) qputenv("QSG_USE_SIMPLE_ANIMATION_DRIVER","1"); QSurfaceFormat f; f.setVersion(4,3); f.setProfile(QSurfaceFormat::CoreProfile); f.setAlphaBufferSize(8); f.setDepthBufferSize(24); f.setStencilBufferSize(8); f.setSwapInterval(lowRate?3:1); f.setSwapBehavior(QSurfaceFormat::DoubleBuffer); QSurfaceFormat::setDefaultFormat(f);
    QGuiApplication::setAttribute(Qt::AA_ShareOpenGLContexts); QGuiApplication app(argc,argv); app.setApplicationName("vibeDS"); app.setOrganizationName("vibeDS"); app.setApplicationVersion(VIBEDS_VERSION); const qint64 tApp=sinceStart(); app.setWindowIcon(QIcon(":/assets/brand/vibeds.ico")); duoUiResAnchor();
    QQuickStyle::setStyle("Basic");
    QCommandLineParser cl; cl.addHelpOption(); cl.addVersionOption(); cl.addOptions({{"data","Data folder","dir"},{"script","Run an automation script","file"},{"script-log","Automation log","file"},{"test","Never take the focus; expose test objects"},{"size","Window size WxH","size"}}); cl.addPositionalArgument("rom","Game to start"); cl.process(app);
    const bool test=cl.isSet("test")||cl.isSet("script"); const QString data=pickDataDir(cl.value("data")); QDir().mkpath(data); g_log=new QFile(data+"/vibeds.log"); g_log->open(QIODevice::WriteOnly|QIODevice::Text); qInstallMessageHandler(logHandler); qInfo("start %lld ms main entered",(long long)tMain); qInfo("start %lld ms Qt ready",(long long)tApp); mark("log open");
    QDir().mkpath(data+"/shaders"); PostPipeline::userShaderDir=(data+"/shaders").toStdString();
    qmlRegisterType<GameView>("VibeDS",1,0,"GameView");
    SettingsStore store(data); AppController ctl(data,test); LibraryModel library; library.setDataDir(data);
    mark("settings and library"); ProfileManager profiles(data); mark("profiles"); InputManager pad; pad.setDataDir(data); MicInput mic; Layout layout; GameView::defaultLayout=&layout;
    SessionController session(data); StatesModel states(&session); ReplayController replay(&session,data); CheatsModel cheats(data); GbaSlot gba(data,&session); StatsObject stats(&app);
#include "wiring.inc"
    mark("session, states, clips, cheats"); QQmlApplicationEngine engine; auto* c=engine.rootContext();
    c->setContextProperty("Cfg",store.map()); c->setContextProperty("CfgStore",&store); c->setContextProperty("App",&ctl); c->setContextProperty("Library",&library); c->setContextProperty("Session",&session); c->setContextProperty("States",&states); c->setContextProperty("Replay",&replay); c->setContextProperty("Profiles",&profiles); c->setContextProperty("Pad",&pad); c->setContextProperty("Mic",&mic); c->setContextProperty("Layout",&layout); c->setContextProperty("Cheats",&cheats); c->setContextProperty("GbaSlot",&gba); c->setContextProperty("Stats",&stats);
    TestPad tp(&pad,&app); tp.game=&session; c->setContextProperty("TestPad",test?&tp:nullptr);
    // A script with the line "# window real" gets real full screen and the remembered window, behind all other windows and never in focus.
    bool realWindow=!test; if(test&&cl.isSet("script")){ QFile s(cl.value("script")); if(s.open(QIODevice::ReadOnly|QIODevice::Text)) realWindow=("\n"+s.readAll()).contains("\n# window real"); }
    // "# window area 900x560": a rectangle of that size on the parking place plays the monitor (Main.qml: testScreen), so full screen can be tested without covering anything
    QRect area; QString startRom=cl.positionalArguments().value(0); if(test&&cl.isSet("script")&&!realWindow){ QFile s(cl.value("script")); if(s.open(QIODevice::ReadOnly|QIODevice::Text)) for(const QString& l:QString::fromUtf8(s.readAll()).split('\n')) if(l.startsWith("# window area ")){ const auto z=l.mid(14).trimmed().split('x'); area=QRect(0,0,z.value(0).toInt(),z.value(1).toInt()); } else if(l.startsWith("# rom ")) startRom=l.mid(6).trimmed(); }   // "# rom FILE": as if FILE were on the command line
    // automated runs stay in the upper half of the second monitor (off the screen when there is none), whatever their size
    const bool parkTests=test&&qEnvironmentVariableIsSet("VIBEDS_HIDE");
    auto parkAt=[&](QSize z){ const QScreen* o=nullptr; for(auto* c:app.screens()) if(c!=app.primaryScreen()) o=c; if(!o) return app.primaryScreen()->geometry().topLeft();   // one screen only: at the very back of it (see below), because a window beside the desktop is never drawn
        const QRect g=o->geometry(), m=app.primaryScreen()->geometry(); const int x=g.x()<m.x()?std::min(g.x(),g.x()+g.width()-z.width()-10):g.x(); return QPoint(x,std::min(g.y()+32,g.y()+g.height()/2-z.height()-10)); };
    QVariantMap init; if(test){ Qt::WindowFlags wf=Qt::Window|Qt::WindowDoesNotAcceptFocus; if(realWindow) wf|=Qt::WindowStaysOnBottomHint|Qt::WindowTitleHint|Qt::WindowSystemMenuHint|Qt::WindowMinMaxButtonsHint|Qt::WindowCloseButtonHint; if(parkTests){ const auto z=cl.value("size").split('x'); const QPoint a=parkAt(QSize(z.value(0).toInt(),z.value(1).toInt())); init["x"]=a.x(); init["y"]=a.y(); if(!realWindow) wf|=Qt::Tool; if(app.screens().size()<2) wf|=Qt::WindowStaysOnBottomHint; if(area.isValid()){ area.moveTopLeft(parkAt(area.size())+QPoint(40,60));   /* room for the title bar: Qt moves a new window whose title bar would lie above the screen */ init["x"]=area.x()+40; init["y"]=area.y()+40; init["testScreen"]=QRectF(area); } } init["flags"]=QVariant::fromValue(wf); } init["realWindow"]=realWindow;
    const QString geoFile=data+"/window.json"; QRect winRect; bool winMax=false;   // the normal (not maximized, not full screen) place of the window
    const bool keepsPlace=realWindow||init.contains("testScreen"); QList<QRect> monitors; if(realWindow) for(auto* s:app.screens()) monitors<<s->availableGeometry(); else monitors<<area;
    if(keepsPlace){ QFile g(geoFile); if(g.open(QIODevice::ReadOnly)){ const auto o=QJsonDocument::fromJson(g.readAll()).object(); QRect r(o["x"].toInt(),o["y"].toInt(),o["w"].toInt(),o["h"].toInt());
        for(const QRect& a:monitors){ const QRect v=a&r; if(r.width()<480||r.height()<480||v.width()<200||v.height()<200) continue;   // a monitor that is gone must not hide the window
            r.setSize(r.size().boundedTo(a.size())); if(r.y()<a.y()+30) r.moveTop(a.y()+30);   /* room for the title bar */ winRect=r; winMax=o["max"].toBool(); init["x"]=r.x(); init["y"]=r.y(); init["width"]=r.width(); init["height"]=r.height(); init["startMaximized"]=winMax; break; } } }
    // The start window is shown first; the interface is then read and compiled on the loader thread of Qt, with this thread free.
    if(!test&&!winRect.isValid()){ const QRect a=app.primaryScreen()->availableGeometry(); QRect q(QPoint(),QSize(1280,800).boundedTo(a.size()-QSize(0,32))); q.moveCenter(a.center()+QPoint(0,16)); init["x"]=q.x(); init["y"]=q.y(); init["width"]=q.width(); init["height"]=q.height(); }
    auto first=std::make_unique<StartWindow>(); { const int th=store.snapshot().ui_theme; first->dark=th==1||(th==2&&ctl.systemDark()); const auto z=cl.value("size").split('x');
        QRect q(init.value("x").toInt(),init.value("y").toInt(),init.value("width",z.value(0).toInt()).toInt(),init.value("height",z.value(1).toInt()).toInt()); if(q.width()<1||q.height()<1) q.setSize({1280,800});
        if(realWindow){ const QScreen* on=app.screenAt(q.center()); if(!on) on=app.primaryScreen(); if(store.snapshot().disp_fullscreen) q=on->geometry(); else if(winMax) q=on->availableGeometry(); }
        first->setTitle("vibeDS"); first->setFlags(Qt::FramelessWindowHint|(test?Qt::Tool|Qt::WindowDoesNotAcceptFocus|(realWindow||app.screens().size()<2?Qt::WindowStaysOnBottomHint:Qt::Widget):Qt::SplashScreen)); first->setGeometry(q);
        QEventLoop up; first->painted=[&up]{ mark("start window painted"); QMetaObject::invokeMethod(&up,&QEventLoop::quit,Qt::QueuedConnection); }; QTimer::singleShot(500,&up,&QEventLoop::quit); first->show(); up.exec(); first->painted=nullptr;
        if(test) first->picture(q.size()).save(data+"/start_window.png"); }
    mark("engine");
    const QString qmlDir=qEnvironmentVariable("VIBEDS_QML_DIR"); QQmlComponent mainQml(&engine); std::unique_ptr<QObject> rootObject;
    { QEventLoop wait; QObject::connect(&mainQml,&QQmlComponent::statusChanged,&wait,[&](QQmlComponent::Status s){ if(s!=QQmlComponent::Loading) wait.quit(); });
      mainQml.loadUrl(qmlDir.isEmpty()?QUrl("qrc:/qml/Main.qml"):QUrl::fromLocalFile(qmlDir+"/Main.qml"),QQmlComponent::Asynchronous); if(mainQml.isLoading()) wait.exec(); }
    if(mainQml.isLoading()) return 0;   // closed while it was starting
    mark("interface compiled"); if(mainQml.isReady()) rootObject.reset(mainQml.createWithInitialProperties(init)); for(const auto& e:mainQml.errors()) qCritical("%s",qPrintable(e.toString()));
    mark("interface loaded");
    if(!rootObject){ qCritical("Main.qml failed to load"); return 2; }
    auto* win=qobject_cast<QQuickWindow*>(rootObject.get()); if(!win){ qCritical("no window"); return 2; }
    // connected before the frame limit below, so that the times are those of the swaps and not of the end of its waiting
    { auto last=std::make_shared<std::chrono::steady_clock::time_point>(); QObject::connect(win,&QQuickWindow::frameSwapped,win,[last]{ GameView::swapped(); const auto n=std::chrono::steady_clock::now(); auto& v=ViewStats::get(); if(*last!=std::chrono::steady_clock::time_point{}){ const uint32_t k=v.swaps.load(); v.swapMs[k%ViewStats::kFrames]=std::chrono::duration<float,std::milli>(n-*last).count(); v.swaps=k+1; } *last=n; },Qt::DirectConnection); }
    // Hard frame limit. The driver stops waiting for the screen when the window is covered or the screen is off, and the app would then draw thousands of
    // pictures a second for nobody. Runs on the render thread after each picture; with working vertical sync it never waits.
    auto screenHz=std::make_shared<std::atomic<double>>(60.0); auto noteHz=[screenHz,win]{ if(auto* s=win->screen()) if(s->refreshRate()>20) *screenHz=s->refreshRate(); }; noteHz(); QObject::connect(win,&QWindow::screenChanged,win,noteHz);
    struct FrameLimit { HANDLE t=CreateWaitableTimerExW(nullptr,nullptr,0x2 /* high resolution */,TIMER_ALL_ACCESS); std::chrono::steady_clock::time_point next{}; ~FrameLimit(){ if(t) CloseHandle(t); } }; auto frameLimit=std::make_shared<FrameLimit>();
    QObject::connect(win,&QQuickWindow::frameSwapped,win,[frameLimit,screenHz,lowRate]{ using namespace std::chrono; const auto now=steady_clock::now(); const auto step=duration_cast<steady_clock::duration>(duration<double>(1.0/(lowRate?std::min(60.0,screenHz->load()):screenHz->load()*1.03)));
        frameLimit->next=std::max(frameLimit->next+step,now-step); const auto wait=duration_cast<nanoseconds>(frameLimit->next-now).count(); if(wait<200000) return;
        if(frameLimit->t){ LARGE_INTEGER d; d.QuadPart=-std::min<long long>(wait,50000000)/100; if(SetWaitableTimer(frameLimit->t,&d,0,nullptr,nullptr,FALSE)){ WaitForSingleObject(frameLimit->t,60); return; } } std::this_thread::sleep_for(nanoseconds(std::min<long long>(wait,50000000))); },Qt::DirectConnection);
    if(cl.isSet("size")&&!(keepsPlace&&winRect.isValid())){ const auto z=cl.value("size").split('x'); const QSize ws(z.value(0).toInt(),z.value(1).toInt()); if(win->visibility()!=QWindow::FullScreen) win->resize(ws); }
    if(parkTests&&!keepsPlace){ auto park=[&]{ if(win->visibility()==QWindow::Windowed) win->setPosition(parkAt(win->size())); }; park(); QObject::connect(win,&QWindow::widthChanged,win,park); QObject::connect(win,&QWindow::heightChanged,win,park); }
    // remembered only once it has settled: while the state changes, sizes of the old and new state mix
    auto noteWindow=[&]{ const int v=win->property("shownMode").toInt(); if(v==QWindow::Windowed){ winRect=win->geometry(); winMax=false; } else if(v==QWindow::Maximized) winMax=true; else if(v==QWindow::FullScreen) winMax=win->property("restoreVisibility").toInt()==QWindow::Maximized; };
    auto saveWindow=[&]{ if(!keepsPlace||!winRect.isValid()) return; QFile g(geoFile); if(g.open(QIODevice::WriteOnly)) g.write(QJsonDocument(QJsonObject{{"x",winRect.x()},{"y",winRect.y()},{"w",winRect.width()},{"h",winRect.height()},{"max",winMax}}).toJson()); };
    QTimer winTimer; winTimer.setSingleShot(true); winTimer.setInterval(400); QObject::connect(&winTimer,&QTimer::timeout,win,[&]{ noteWindow(); saveWindow(); });
    auto winMoved=[&]{ winTimer.start(); }; QObject::connect(win,&QWindow::xChanged,&winTimer,winMoved); QObject::connect(win,&QWindow::yChanged,&winTimer,winMoved); QObject::connect(win,&QWindow::widthChanged,&winTimer,winMoved); QObject::connect(win,&QWindow::heightChanged,&winTimer,winMoved); QObject::connect(win,&QWindow::visibilityChanged,&winTimer,winMoved);
    auto backdrop=[&]{ const int th=store.snapshot().ui_theme; const bool dark=th==1||(th==2&&ctl.systemDark()); ctl.applyBackdrop(win,store.snapshot().ui_backdrop,dark); };
    backdrop(); QObject::connect(&store,&SettingsStore::changed,win,[&,backdrop](const QString& k){ if(k=="ui_theme"||k=="ui_backdrop") backdrop(); });
    QObject::connect(app.styleHints(),&QStyleHints::colorSchemeChanged,win,[backdrop]{ backdrop(); });
    QObject::connect(win,&QQuickWindow::sceneGraphInitialized,&ctl,[&]{ if(auto* x=QOpenGLContext::currentContext()){ auto str=[&](GLenum e){ return QString::fromLatin1(reinterpret_cast<const char*>(x->functions()->glGetString(e))); }; const QString n=str(GL_RENDERER), v=str(GL_VERSION); qInfo("graphics: %s, %s",qPrintable(n),qPrintable(v)); QMetaObject::invokeMethod(&ctl,[&,n,v]{ ctl.setGpu(n,v); if(!ctl.gpuProblem().isEmpty()) QTimer::singleShot(1200,&ctl,[&]{ ctl.toast(ctl.gpuProblem()); }); }); } },Qt::DirectConnection);
    QObject::connect(win,&QQuickWindow::sceneGraphError,win,[&](QQuickWindow::SceneGraphError,const QString& m){ qCritical("graphics: %s",qPrintable(m)); if(!test) MessageBoxW(nullptr,reinterpret_cast<const wchar_t*>(AppController::glProblem({},{}).utf16()),L"vibeDS",MB_ICONERROR|MB_OK); app.exit(3); });
    { auto seen=std::make_shared<std::atomic<int>>(0); QObject::connect(win,&QQuickWindow::sceneGraphInitialized,win,[]{ mark("OpenGL ready"); },Qt::DirectConnection); QObject::connect(win,&QQuickWindow::frameSwapped,win,[seen,win,&first]{ if(seen->load()<2&&seen->fetch_add(1)==0){ mark("first picture on screen"); QMetaObject::invokeMethod(win,[&first]{ first.reset(); GameView::prepareShaders(); },Qt::QueuedConnection); } },Qt::DirectConnection); }
    { auto* beat=new QTimer(win); auto last=std::make_shared<qint64>(sinceStart()); QObject::connect(beat,&QTimer::timeout,win,[beat,last]{ const qint64 n=sinceStart(); if(n-*last>300) qInfo("start %lld ms the interface was blocked for %lld ms",(long long)n,(long long)(n-*last)); *last=n; if(n>20000) beat->deleteLater(); }); beat->start(50); }
    // Off every monitor Windows never asks a window to paint, so Qt would draw no frames and freeze all animations: say so ourselves. Nothing limits such a window either: hold it to 20 (60) pictures a second.
    if(parkTests){ auto off=std::make_shared<std::atomic<bool>>(false); auto* wake=new QTimer(win); auto look=[win,off,&app]{ bool on=false; for(auto* s:app.screens()) on|=s->geometry().intersects(win->geometry()); *off=!on; if(!on&&win->isVisible()&&win->visibility()!=QWindow::Minimized&&!win->isExposed()) QWindowSystemInterface::handleExposeEvent(win,QRect(QPoint(),win->size())); };
        QObject::connect(wake,&QTimer::timeout,win,look); wake->start(100); auto due=std::make_shared<std::chrono::steady_clock::time_point>(std::chrono::steady_clock::now()); const auto step=std::chrono::milliseconds(lowRate?50:16);
        QObject::connect(win,&QQuickWindow::afterFrameEnd,win,[off,due,step]{ if(!*off) return; const auto n=std::chrono::steady_clock::now(); if(*due>n) std::this_thread::sleep_until(*due); *due=std::max(*due,n)+step; },Qt::DirectConnection); }
    if(!win->isVisible()) win->show();   /* show() on a visible window would leave full screen again */ if(test) win->contentItem()->setSize(QSizeF(win->size()));   /* an off-screen window of the default size gets no resize event: its contents stayed 0x0 (blank) */ backdrop(); if(!test) first->raise();   /* stays in front of the still empty window */ mark("window shown"); pad.start(); mark("controllers started"); std::unique_ptr<Automation> autom; if(cl.isSet("script")){ autom=std::make_unique<Automation>(win,&engine,cl.value("script"),cl.isSet("script-log")?cl.value("script-log"):data+"/automation.log"); autom->start(); }
    // A game on the command line: the library checks it (and unpacks an archive); a damaged file only gets its message.
    if(!startRom.isEmpty()) QTimer::singleShot(200,win,[&]{ QString game; const auto c=QObject::connect(&library,&LibraryModel::imported,win,[&game](const QString& p,const QString&){ if(game.isEmpty()) game=p; });
        library.importRom(QUrl::fromLocalFile(QFileInfo(startRom).absoluteFilePath())); QObject::disconnect(c); if(!game.isEmpty()) QMetaObject::invokeMethod(win,"launch",Q_ARG(QVariant,game)); });
    const int rc=app.exec(); first.reset(); autom.reset(); shutdown(); return rc;
}
#include "main.moc"
