#include "AppController.h"
#include <QDesktopServices>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QStyleHints>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QQuickWindow>
#include <windows.h>
#include <dwmapi.h>
namespace duo {
AppController::AppController(const QString& d,bool t,QObject* p):QObject(p),dir(d),test(t){ connect(QGuiApplication::styleHints(),&QStyleHints::colorSchemeChanged,this,&AppController::backdropChanged); }
QString AppController::version() const { return QStringLiteral(DUOLUME_VERSION); }
void AppController::setMenuOpen(bool b){ if(b==menu) return; menu=b; emit menuOpenChanged(); }
// glVersion is what the driver says, for example "4.3.0 NVIDIA 610.88"
QString AppController::glProblem(const QString& v,const QString& g){ const auto p=v.section(' ',0,0).split('.'); const int have=p.value(0).toInt()*10+p.value(1).toInt(); if(have>=43) return {};
    return QStringLiteral("Duolume needs a graphics card with OpenGL 4.3. %1 offers %2. Install the newest driver from the maker of the card, or choose the faster card for Duolume in the Windows graphics settings.").arg(g.isEmpty()?QStringLiteral("This PC"):g,have?QStringLiteral("only OpenGL ")+p.value(0)+'.'+p.value(1):QStringLiteral("no OpenGL")); }
void AppController::setGpu(const QString& g,const QString& v){ gpu=g; gpu.remove("/PCIe").remove("/SSE2"); driver=v.section(' ',1).trimmed(); if(driver.isEmpty()) driver=v; problem=glProblem(v,gpu); emit gpuNameChanged(); }
bool AppController::systemDark() const { return QGuiApplication::styleHints()->colorScheme()==Qt::ColorScheme::Dark; }
void AppController::openUrl(const QUrl& u){ if(!test) QDesktopServices::openUrl(u); }
void AppController::openPath(const QString& p){ if(!test) QDesktopServices::openUrl(QUrl::fromLocalFile(p)); }
void AppController::reveal(const QString& p){ if(!test) QProcess::startDetached("explorer.exe",{"/select,"+QDir::toNativeSeparators(p)}); }
void AppController::quit(){ emit aboutToQuit(); QCoreApplication::quit(); }
QStringList AppController::shaderFiles() const { QStringList v; for(const QString& d:{QCoreApplication::applicationDirPath(),dir}) v+=QDir(d+"/shaders").entryList({"*.glsl","*.frag"},QDir::Files); v.removeDuplicates(); v.sort(Qt::CaseInsensitive); return v; }   /* the ones that came with the app and the user's own */
QString AppController::readText(const QString& r) const { if(r.contains("..")) return {}; QFile f(QCoreApplication::applicationDirPath()+"/"+r); return f.open(QIODevice::ReadOnly)?QString::fromUtf8(f.readAll()):QString(); }
void AppController::applyBackdrop(QQuickWindow* w,bool on,bool dark){
    // Windows 11 22H2+: type 3 = blurred desktop (Acrylic), 1 = none. The glass sheet has to cover the client area for the alpha of the GL surface to show it.
    HWND h=reinterpret_cast<HWND>(w->winId()); BOOL d=dark; DwmSetWindowAttribute(h,20,&d,sizeof d);
    const int type=on?3:1; const HRESULT r=DwmSetWindowAttribute(h,38,&type,sizeof type); const int e=on&&SUCCEEDED(r)?-1:0; const MARGINS m{e,e,e,e}; const HRESULT x=DwmExtendFrameIntoClientArea(h,&m);
    const int corner=2; DwmSetWindowAttribute(h,33,&corner,sizeof corner); dwm={{"requested",type},{"typeResult",int(r)},{"extendResult",int(x)}};
    const bool ok=on&&SUCCEEDED(r)&&SUCCEEDED(x); if(ok!=backdrop){ backdrop=ok; emit backdropChanged(); } }
QVariantMap AppController::backdropInfo(QQuickWindow* w) const { QVariantMap m=dwm; if(!w) return m; HWND h=reinterpret_cast<HWND>(w->winId()); int t=-1; BOOL c=FALSE,d=FALSE; m["readResult"]=int(DwmGetWindowAttribute(h,38,&t,sizeof t)); m["type"]=t; DwmGetWindowAttribute(h,20,&d,sizeof d); m["dark"]=d!=0; DwmIsCompositionEnabled(&c); m["composition"]=c!=0; m["alphaBits"]=w->format().alphaBufferSize(); m["windowAlpha"]=w->color().alpha(); m["noActivate"]=(GetWindowLongPtrW(h,GWL_EXSTYLE)&WS_EX_NOACTIVATE)!=0; m["hasFocus"]=GetForegroundWindow()==h||GetFocus()==h; return m; }
}
