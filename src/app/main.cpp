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
#include "GameView.h"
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
using namespace duo;
class StatsObject : public QObject {
Q_OBJECT
    Q_PROPERTY(double gpuMs READ gpu NOTIFY tick) Q_PROPERTY(double cpuMs READ cpu NOTIFY tick) Q_PROPERTY(double presentFps READ fps NOTIFY tick) Q_PROPERTY(int sceneW READ w NOTIFY tick) Q_PROPERTY(int sceneH READ h NOTIFY tick) Q_PROPERTY(int draws READ draws NOTIFY tick) Q_PROPERTY(int texPending READ texPending NOTIFY tick) Q_PROPERTY(double presented READ presented NOTIFY tick) Q_PROPERTY(double newScenes READ scenes NOTIFY tick)
    Q_PROPERTY(QString shaderError READ shaderError NOTIFY tick)   // why the chosen user shader is not used
    // Object tracking between game frames. Ratios are shares of the 3D polygons, 0..1; avg/min/steady cover the scenes since resetTracking(), camera cuts not included.
    Q_PROPERTY(int objects READ objects NOTIFY tick) Q_PROPERTY(int tracked READ tracked NOTIFY tick) Q_PROPERTY(int interpolated READ interpolated NOTIFY tick) Q_PROPERTY(double trackedRatio READ ratio NOTIFY tick) Q_PROPERTY(double trackedAvg READ avg NOTIFY tick) Q_PROPERTY(double trackedMin READ tmin NOTIFY tick) Q_PROPERTY(double trackedSteady READ steady NOTIFY tick) Q_PROPERTY(double trackedScenes READ tscenes NOTIFY tick) Q_PROPERTY(double cuts READ cuts NOTIFY tick) Q_PROPERTY(double cutLerps READ cutLerps NOTIFY tick)
public: StatsObject(QObject* p):QObject(p){ auto* t=new QTimer(this); connect(t,&QTimer::timeout,this,&StatsObject::tick); t->start(500); }
    QString shaderError(){ auto& v=ViewStats::get(); std::lock_guard l(v.textMx); return QString::fromStdString(v.shaderError); }
    double gpu(){return ViewStats::get().gpuMs;} double cpu(){return ViewStats::get().cpuMs;} double fps(){return ViewStats::get().presentFps;} int w(){return ViewStats::get().sceneW;} int h(){return ViewStats::get().sceneH;} int draws(){return ViewStats::get().draws;} Q_INVOKABLE int texturesPending(){return ViewStats::get().texPending;} int texPending(){return ViewStats::get().texPending;} double presented(){return double(ViewStats::get().presented);} double scenes(){return double(ViewStats::get().newScenes);}
    int objects(){return ViewStats::get().objects;} int tracked(){return ViewStats::get().tracked;} int interpolated(){return ViewStats::get().interpolated;} double ratio(){return ViewStats::get().trackShare;} double tmin(){return ViewStats::get().trackMin;} double tscenes(){return double(ViewStats::get().trackScenes);} double cuts(){return double(ViewStats::get().cuts);} double cutLerps(){return double(ViewStats::get().cutLerps);}
    double avg(){auto& v=ViewStats::get(); return v.trackScenes?v.trackSum/double(v.trackScenes):0;} double steady(){auto& v=ViewStats::get(); return v.trackScenes?v.steadySum/double(v.trackScenes):0;}
    Q_INVOKABLE void resetTracking(){auto& v=ViewStats::get(); v.trackScenes=0; v.trackSum=0; v.steadySum=0; v.trackMin=1; v.cuts=0; v.cutLerps=0;}
    Q_INVOKABLE void restart(){ ViewStats::get().frames=0; }
    // Every shown frame between startTrace() and stopTrace(): [ms, phase between the two game frames, game frame, camera yaw, pitch, zoom, panX, panY]
    Q_INVOKABLE void startTrace(){ auto& v=ViewStats::get(); std::lock_guard l(v.traceLock); v.trace.clear(); v.tracing=true; }
    Q_INVOKABLE QVariantList stopTrace(){ auto& v=ViewStats::get(); v.tracing=false; std::lock_guard l(v.traceLock); QVariantList r; for(auto& t:v.trace) r.append(QVariant(QVariantList{t.ms,double(t.phase),double(t.frame),double(t.cam.yaw),double(t.cam.pitch),double(t.cam.zoom),double(t.cam.panX),double(t.cam.panY)})); return r; }
    // Shown frames since restart(): count, average ms, fps, mean of the slowest 1 % (as fps), share above 1/60 s, and CPU parts.
    Q_INVOKABLE QVariantMap summary(){ auto& v=ViewStats::get(); const int n=int(std::min<uint32_t>(v.frames,ViewStats::kFrames)); if(n<2) return {{"frames",n}}; std::vector<float> t(n); double sum=0; int slow=0; for(int i=0;i<n;i++){ t[i]=v.frameMs[i]; sum+=t[i]; slow+=t[i]>1000.f/60; } std::sort(t.begin(),t.end(),std::greater<float>()); const int w=std::max(1,n/100); double worst=0; for(int i=0;i<w;i++) worst+=t[i];
        return {{"frames",n},{"avgMs",sum/n},{"fps",1000*n/sum},{"low1Fps",1000*w/worst},{"over16",double(slow)/n},{"cpuMs",double(v.cpuMs)},{"buildMs",double(v.buildMs)},{"submitMs",double(v.submitMs)},{"postMs",double(v.postMs)},{"gpuMs",double(v.gpuMs)}}; }
signals: void tick(); };
class TestPad : public QObject {
Q_OBJECT   // exposed as `TestPad` only with --test: feeds the real controller pipeline
public: InputManager* in; SessionController* game=nullptr; TestPad(InputManager* i,QObject* p):QObject(p),in(i){}
    // 32 bit words that follow a marker text (4 byte aligned) in the emulated main memory; empty when it is not there
    Q_INVOKABLE QVariantList ram(const QString& marker,int words){ QVariantList r; const QByteArray k=marker.toLatin1(); if(game&&!k.isEmpty()) game->invokeOnEmuSync([&](EmuSession& e){ auto* n=e.nds(); if(!n) return; const uint32_t z=n->MainRAMMask+1,len=uint32_t(k.size()); for(uint32_t a=0;a+len+uint32_t(words)*4<=z;a+=4) if(!memcmp(n->MainRAM+a,k.constData(),len)){ for(int i=0;i<words;i++){ qint32 v; memcpy(&v,n->MainRAM+a+len+uint32_t(i)*4,4); r<<v; } return; } }); return r; }
    // restarts the running game with this clock, for pictures of other seasons
    Q_INVOKABLE bool clock(int y,int mo,int d,int h,int mi){ if(!game||!game->invokeOnEmuSync([=](EmuSession& e){ e.setRtc(y,mo,d,h,mi,0); })) return false; game->reset(); return true; }
    Q_INVOKABLE void set(const QVariantMap& m){ PadState s; s.buttons=m.value("buttons").toUInt(); s.lx=m.value("lx").toFloat(); s.ly=m.value("ly").toFloat(); s.rx=m.value("rx").toFloat(); s.ry=m.value("ry").toFloat(); s.lt=m.value("lt").toFloat(); s.rt=m.value("rt").toFloat(); in->injectPad(s); }
    Q_INVOKABLE void clear(){ in->clearInjectedPad(); }
    Q_INVOKABLE QVariantMap input(){ auto f=in->peek(); return {{"keys",f.keys},{"touching",f.touching},{"x",f.x},{"y",f.y}}; } };
static QString pickDataDir(const QString& arg){ if(!arg.isEmpty()) return QDir(arg).absolutePath(); const QString exe=QCoreApplication::applicationDirPath(); if(QFile::exists(exe+"/portable.txt")){ const QString u=exe+"/user"; if(QDir().mkpath(u)&&QFileInfo(u).isWritable()) return u; } return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation).replace("Local","Roaming")+"/Duolume"; }
static QFile* g_log=nullptr; static std::mutex g_logMx;
static void logHandler(QtMsgType t,const QMessageLogContext&,const QString& m){ std::lock_guard l(g_logMx); const char* n[]={"debug","warn","error","fatal","info"}; const QByteArray b=QString("[%1] %2\n").arg(n[t],m).toUtf8(); if(g_log){ g_log->write(b); g_log->flush(); } fputs(b.constData(),stderr); fflush(stderr); }
// Start timing in duolume.log: milliseconds since Windows created the process, so loading the program itself is included.
static qint64 sinceStart(){ FILETIME c,e,k,u,n; GetProcessTimes(GetCurrentProcess(),&c,&e,&k,&u); GetSystemTimePreciseAsFileTime(&n); auto v=[](FILETIME f){ return (qint64(f.dwHighDateTime)<<32)|f.dwLowDateTime; }; return (v(n)-v(c))/10000; }
static void mark(const char* what){ qInfo("start %lld ms %s",(long long)sinceStart(),what); }
int main(int argc,char** argv){ const qint64 tMain=sinceStart();
    qputenv("QSG_RENDER_LOOP","threaded"); qputenv("SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS","1");
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    const bool lowRate=qEnvironmentVariableIsSet("DUOLUME_HIDE")&&!qEnvironmentVariableIsSet("DUOLUME_FULLRATE"); if(lowRate) qputenv("QSG_USE_SIMPLE_ANIMATION_DRIVER","1"); QSurfaceFormat f; f.setVersion(4,3); f.setProfile(QSurfaceFormat::CoreProfile); f.setAlphaBufferSize(8); f.setDepthBufferSize(24); f.setStencilBufferSize(8); f.setSwapInterval(lowRate?3:1); f.setSwapBehavior(QSurfaceFormat::DoubleBuffer); QSurfaceFormat::setDefaultFormat(f);
    QGuiApplication::setAttribute(Qt::AA_ShareOpenGLContexts); QGuiApplication app(argc,argv); app.setApplicationName("Duolume"); app.setOrganizationName("Duolume"); app.setApplicationVersion(DUOLUME_VERSION); const qint64 tApp=sinceStart(); app.setWindowIcon(QIcon(":/assets/brand/duolume.ico")); duoUiResAnchor();
    QQuickStyle::setStyle("Basic");
    QCommandLineParser cl; cl.addHelpOption(); cl.addVersionOption(); cl.addOptions({{"data","Data folder","dir"},{"script","Run an automation script","file"},{"script-log","Automation log","file"},{"test","Never take the focus; expose test objects"},{"size","Window size WxH","size"}}); cl.addPositionalArgument("rom","Game to start"); cl.process(app);
    const bool test=cl.isSet("test")||cl.isSet("script"); const QString data=pickDataDir(cl.value("data")); QDir().mkpath(data); g_log=new QFile(data+"/duolume.log"); g_log->open(QIODevice::WriteOnly|QIODevice::Text); qInstallMessageHandler(logHandler); qInfo("start %lld ms main entered",(long long)tMain); qInfo("start %lld ms Qt ready",(long long)tApp); mark("log open");
    QDir().mkpath(data+"/shaders"); PostPipeline::userShaderDir=(data+"/shaders").toStdString();
    qmlRegisterType<GameView>("Duolume",1,0,"GameView");
    SettingsStore store(data); AppController ctl(data,test); LibraryModel library; library.setDataDir(data);
    mark("settings and library"); ProfileManager profiles(data); mark("profiles"); InputManager pad; pad.setDataDir(data); MicInput mic; Layout layout; GameView::defaultLayout=&layout;
    SessionController session(data); StatesModel states(&session); ReplayController replay(&session,data); CheatsModel cheats(data); StatsObject stats(&app);
#include "wiring.inc"
    mark("session, states, clips, cheats"); QQmlApplicationEngine engine; auto* c=engine.rootContext();
    c->setContextProperty("Cfg",store.map()); c->setContextProperty("CfgStore",&store); c->setContextProperty("App",&ctl); c->setContextProperty("Library",&library); c->setContextProperty("Session",&session); c->setContextProperty("States",&states); c->setContextProperty("Replay",&replay); c->setContextProperty("Profiles",&profiles); c->setContextProperty("Pad",&pad); c->setContextProperty("Mic",&mic); c->setContextProperty("Layout",&layout); c->setContextProperty("Cheats",&cheats); c->setContextProperty("Stats",&stats);
    TestPad tp(&pad,&app); tp.game=&session; c->setContextProperty("TestPad",test?&tp:nullptr);
    // A script with the line "# window real" gets real full screen and the remembered window, behind all other windows and never in focus.
    bool realWindow=!test; if(test&&cl.isSet("script")){ QFile s(cl.value("script")); if(s.open(QIODevice::ReadOnly|QIODevice::Text)) realWindow=("\n"+s.readAll()).contains("\n# window real"); }
    // automated runs stay in the upper half of the second monitor (off the screen when there is none), whatever their size
    const bool parkTests=test&&qEnvironmentVariableIsSet("DUOLUME_HIDE");
    auto parkAt=[&](QSize z){ const QScreen* o=nullptr; for(auto* c:app.screens()) if(c!=app.primaryScreen()) o=c; if(!o) return QPoint(-12000,100);
        const QRect g=o->geometry(), m=app.primaryScreen()->geometry(); const int x=g.x()<m.x()?std::min(g.x(),g.x()+g.width()-z.width()-10):g.x(); return QPoint(x,std::min(g.y()+32,g.y()+g.height()/2-z.height()-10)); };
    QVariantMap init; if(test){ Qt::WindowFlags wf=Qt::Window|Qt::WindowDoesNotAcceptFocus; if(realWindow) wf|=Qt::WindowStaysOnBottomHint|Qt::WindowTitleHint|Qt::WindowSystemMenuHint|Qt::WindowMinMaxButtonsHint|Qt::WindowCloseButtonHint; if(parkTests){ const auto z=cl.value("size").split('x'); const QPoint a=parkAt(QSize(z.value(0).toInt(),z.value(1).toInt())); init["x"]=a.x(); init["y"]=a.y(); if(!realWindow) wf|=Qt::Tool; } init["flags"]=QVariant::fromValue(wf); } init["realWindow"]=realWindow;
    const QString geoFile=data+"/window.json"; QRect winRect; bool winMax=false;   // the normal (not maximized, not full screen) place of the window
    if(realWindow){ QFile g(geoFile); if(g.open(QIODevice::ReadOnly)){ const auto o=QJsonDocument::fromJson(g.readAll()).object(); QRect r(o["x"].toInt(),o["y"].toInt(),o["w"].toInt(),o["h"].toInt());
        for(auto* s:app.screens()){ const QRect a=s->availableGeometry(), v=a&r; if(r.width()<480||r.height()<480||v.width()<200||v.height()<200) continue;   // a monitor that is gone must not hide the window
            r.setSize(r.size().boundedTo(a.size())); if(r.y()<a.y()+30) r.moveTop(a.y()+30);   /* room for the title bar */ winRect=r; winMax=o["max"].toBool(); init["x"]=r.x(); init["y"]=r.y(); init["width"]=r.width(); init["height"]=r.height(); init["startMaximized"]=winMax; break; } } }
    // The start window is shown first; the interface is then read and compiled on the loader thread of Qt, with this thread free.
    if(!test&&!winRect.isValid()){ const QRect a=app.primaryScreen()->availableGeometry(); QRect q(QPoint(),QSize(1280,800).boundedTo(a.size()-QSize(0,32))); q.moveCenter(a.center()+QPoint(0,16)); init["x"]=q.x(); init["y"]=q.y(); init["width"]=q.width(); init["height"]=q.height(); }
    auto first=std::make_unique<StartWindow>(); { const int th=store.snapshot().ui_theme; first->dark=th==1||(th==2&&ctl.systemDark()); const auto z=cl.value("size").split('x');
        QRect q(init.value("x").toInt(),init.value("y").toInt(),init.value("width",z.value(0).toInt()).toInt(),init.value("height",z.value(1).toInt()).toInt()); if(q.width()<1||q.height()<1) q.setSize({1280,800});
        if(realWindow){ const QScreen* on=app.screenAt(q.center()); if(!on) on=app.primaryScreen(); if(store.snapshot().disp_fullscreen) q=on->geometry(); else if(winMax) q=on->availableGeometry(); }
        first->setTitle("Duolume"); first->setFlags(Qt::FramelessWindowHint|(test?Qt::Tool|Qt::WindowDoesNotAcceptFocus|(realWindow?Qt::WindowStaysOnBottomHint:Qt::Widget):Qt::SplashScreen)); first->setGeometry(q);
        QEventLoop up; first->painted=[&up]{ mark("start window painted"); QMetaObject::invokeMethod(&up,&QEventLoop::quit,Qt::QueuedConnection); }; QTimer::singleShot(500,&up,&QEventLoop::quit); first->show(); up.exec(); first->painted=nullptr;
        if(test) first->picture(q.size()).save(data+"/start_window.png"); }
    mark("engine");
    const QString qmlDir=qEnvironmentVariable("DUOLUME_QML_DIR"); QQmlComponent mainQml(&engine); std::unique_ptr<QObject> rootObject;
    { QEventLoop wait; QObject::connect(&mainQml,&QQmlComponent::statusChanged,&wait,[&](QQmlComponent::Status s){ if(s!=QQmlComponent::Loading) wait.quit(); });
      mainQml.loadUrl(qmlDir.isEmpty()?QUrl("qrc:/qml/Main.qml"):QUrl::fromLocalFile(qmlDir+"/Main.qml"),QQmlComponent::Asynchronous); if(mainQml.isLoading()) wait.exec(); }
    if(mainQml.isLoading()) return 0;   // closed while it was starting
    mark("interface compiled"); if(mainQml.isReady()) rootObject.reset(mainQml.createWithInitialProperties(init)); for(const auto& e:mainQml.errors()) qCritical("%s",qPrintable(e.toString()));
    mark("interface loaded");
    if(!rootObject){ qCritical("Main.qml failed to load"); return 2; }
    auto* win=qobject_cast<QQuickWindow*>(rootObject.get()); if(!win){ qCritical("no window"); return 2; }
    if(cl.isSet("size")&&!(realWindow&&winRect.isValid())){ const auto z=cl.value("size").split('x'); const QSize ws(z.value(0).toInt(),z.value(1).toInt()); if(win->visibility()!=QWindow::FullScreen) win->resize(ws); }
    if(parkTests&&!realWindow){ auto park=[&]{ if(win->visibility()==QWindow::Windowed) win->setPosition(parkAt(win->size())); }; park(); QObject::connect(win,&QWindow::widthChanged,win,park); QObject::connect(win,&QWindow::heightChanged,win,park); }
    // remembered only once it has settled: while the state changes, sizes of the old and new state mix
    auto noteWindow=[&]{ const auto v=win->visibility(); if(v==QWindow::Windowed){ winRect=win->geometry(); winMax=false; } else if(v==QWindow::Maximized) winMax=true; else if(v==QWindow::FullScreen) winMax=win->property("restoreVisibility").toInt()==QWindow::Maximized; };
    auto saveWindow=[&]{ if(!realWindow||!winRect.isValid()) return; QFile g(geoFile); if(g.open(QIODevice::WriteOnly)) g.write(QJsonDocument(QJsonObject{{"x",winRect.x()},{"y",winRect.y()},{"w",winRect.width()},{"h",winRect.height()},{"max",winMax}}).toJson()); };
    QTimer winTimer; winTimer.setSingleShot(true); winTimer.setInterval(400); QObject::connect(&winTimer,&QTimer::timeout,win,[&]{ noteWindow(); saveWindow(); });
    auto winMoved=[&]{ winTimer.start(); }; QObject::connect(win,&QWindow::xChanged,&winTimer,winMoved); QObject::connect(win,&QWindow::yChanged,&winTimer,winMoved); QObject::connect(win,&QWindow::widthChanged,&winTimer,winMoved); QObject::connect(win,&QWindow::heightChanged,&winTimer,winMoved); QObject::connect(win,&QWindow::visibilityChanged,&winTimer,winMoved);
    auto backdrop=[&]{ const int th=store.snapshot().ui_theme; const bool dark=th==1||(th==2&&ctl.systemDark()); ctl.applyBackdrop(win,store.snapshot().ui_backdrop,dark); };
    backdrop(); QObject::connect(&store,&SettingsStore::changed,win,[&,backdrop](const QString& k){ if(k=="ui_theme"||k=="ui_backdrop") backdrop(); });
    QObject::connect(app.styleHints(),&QStyleHints::colorSchemeChanged,win,[backdrop]{ backdrop(); });
    QObject::connect(win,&QQuickWindow::sceneGraphInitialized,&ctl,[&]{ if(auto* x=QOpenGLContext::currentContext()){ const QString n=QString::fromLatin1(reinterpret_cast<const char*>(x->functions()->glGetString(GL_RENDERER))); QMetaObject::invokeMethod(&ctl,[&,n]{ ctl.setGpuName(n); }); } },Qt::DirectConnection);
    { auto seen=std::make_shared<std::atomic<int>>(0); QObject::connect(win,&QQuickWindow::sceneGraphInitialized,win,[]{ mark("OpenGL ready"); },Qt::DirectConnection); QObject::connect(win,&QQuickWindow::frameSwapped,win,[seen,win,&first]{ if(seen->load()<2&&seen->fetch_add(1)==0){ mark("first picture on screen"); QMetaObject::invokeMethod(win,[&first]{ first.reset(); },Qt::QueuedConnection); } },Qt::DirectConnection); }
    { auto* beat=new QTimer(win); auto last=std::make_shared<qint64>(sinceStart()); QObject::connect(beat,&QTimer::timeout,win,[beat,last]{ const qint64 n=sinceStart(); if(n-*last>300) qInfo("start %lld ms the interface was blocked for %lld ms",(long long)n,(long long)(n-*last)); *last=n; if(n>20000) beat->deleteLater(); }); beat->start(50); }
    if(!win->isVisible()) win->show();   /* show() on a visible window would leave full screen again */ if(test) win->contentItem()->setSize(QSizeF(win->size()));   /* an off-screen window of the default size gets no resize event: its contents stayed 0x0 (blank) */ backdrop(); if(!test) first->raise();   /* stays in front of the still empty window */ mark("window shown"); pad.start(); mark("controllers started"); std::unique_ptr<Automation> autom; if(cl.isSet("script")){ autom=std::make_unique<Automation>(win,&engine,cl.value("script"),cl.isSet("script-log")?cl.value("script-log"):data+"/automation.log"); autom->start(); }
    if(!cl.positionalArguments().isEmpty()) QTimer::singleShot(200,&session,[&]{ library.importRom(QUrl::fromLocalFile(QFileInfo(cl.positionalArguments().first()).absoluteFilePath())); session.launch(QFileInfo(cl.positionalArguments().first()).absoluteFilePath()); ctl.setMenuOpen(false); });
    const int rc=app.exec(); first.reset(); autom.reset(); shutdown(); return rc;
}
#include "main.moc"
