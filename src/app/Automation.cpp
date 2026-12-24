#include "Automation.h"
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QQuickWindow>
#include <QQuickItem>
#include <QQmlEngine>
#include <QQmlExpression>
#include <QQmlContext>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QWheelEvent>
#include <QKeySequence>
#include <QJsonDocument>
#include <QJsonValue>
#include <QJsonArray>
#include <QJsonObject>
#include <QJSValue>
#include <QCoreApplication>
#include <QEventLoop>
#include <QImage>
#include <windows.h>
namespace duo {
Automation::Automation(QQuickWindow* w,QQmlEngine* e,const QString& f,const QString& lp,QObject* p):QObject(p),win(w),eng(e),out(new QFile(lp,this)){ QFile s(f); if(s.open(QIODevice::ReadOnly|QIODevice::Text)) lines=QString::fromUtf8(s.readAll()).split('\n'); out->open(QIODevice::WriteOnly|QIODevice::Text); }
void Automation::start(){ total.start(); say(QString("script with %1 lines").arg(lines.size())); next(300); }
void Automation::say(const QString& s){ const QString l=QString("[%1] %2\n").arg(total.elapsed()/1000.0,8,'f',3).arg(s); out->write(l.toUtf8()); out->flush(); fprintf(stderr,"%s",l.toUtf8().constData()); fflush(stderr); }
void Automation::next(int ms){ QTimer::singleShot(ms,this,&Automation::step); }
QVariant Automation::eval(const QString& js,bool* ok){ QQmlExpression x(qmlContext(win->contentItem()->childItems().value(0))?qmlContext(win->contentItem()->childItems().value(0)):eng->rootContext(),win,js); bool undef=false; QVariant v=x.evaluate(&undef); if(ok) *ok=!x.hasError(); if(x.hasError()) say("ERROR "+x.error().toString()); if(v.metaType()==QMetaType::fromType<QJSValue>()) v=v.value<QJSValue>().toVariant(); return v; }
static QString str(const QVariant& v){ if(v.typeId()==QMetaType::QString) return v.toString(); QJsonValue j=QJsonValue::fromVariant(v); if(j.isArray()) return QJsonDocument(j.toArray()).toJson(QJsonDocument::Compact); if(j.isObject()) return QJsonDocument(j.toObject()).toJson(QJsonDocument::Compact); return v.toString(); }
void Automation::mouse(int t,QPointF p,Qt::MouseButton b){ auto ty=QEvent::Type(t); Qt::MouseButtons bs=(ty==QEvent::MouseButtonRelease)?Qt::NoButton:((down||ty==QEvent::MouseButtonPress)?Qt::MouseButtons(b):Qt::NoButton); QMouseEvent e(ty,p,p,win->mapToGlobal(p),ty==QEvent::MouseMove?Qt::NoButton:b,bs,Qt::NoModifier); QCoreApplication::sendEvent(win,&e); if(ty==QEvent::MouseButtonPress) down=true; if(ty==QEvent::MouseButtonRelease) down=false; }
// The picture Windows really shows for this window: a red | blue card is put directly behind it, then the screen area is copied. Nothing gets activated.
static LRESULT CALLBACK cardProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if(m==WM_PAINT){ PAINTSTRUCT p; HDC d=BeginPaint(h,&p); RECT r; GetClientRect(h,&r); const LONG c=r.right/2; HBRUSH a=CreateSolidBrush(RGB(255,30,30)),b=CreateSolidBrush(RGB(30,60,255)); RECT q=r; q.right=c; FillRect(d,&q,a); q=r; q.left=c; FillRect(d,&q,b); DeleteObject(a); DeleteObject(b); EndPaint(h,&p); return 0; }
    return DefWindowProcW(h,m,w,l); }
static void settle(int ms){ QEventLoop l; QTimer::singleShot(ms,&l,&QEventLoop::quit); l.exec(QEventLoop::ExcludeUserInputEvents); }
bool Automation::deskShot(const QString& path,bool active){
    HWND h=reinterpret_cast<HWND>(win->winId()); const HWND front=GetForegroundWindow(); HINSTANCE inst=GetModuleHandleW(nullptr);
    WNDCLASSW k{}; k.lpfnWndProc=cardProc; k.hInstance=inst; k.lpszClassName=L"DuolumeTestCard"; RegisterClassW(&k);
    RECT r,work,was; GetWindowRect(h,&was); SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0); GetClientRect(h,&r);
    // In the corner and on top for under a second, so that no other program is in the picture; then back where it was, behind the window in front.
    SetWindowPos(h,HWND_TOPMOST,work.right-(was.right-was.left)-12,work.bottom-(was.bottom-was.top)-12,0,0,SWP_NOSIZE|SWP_NOACTIVATE); POINT o{0,0}; ClientToScreen(h,&o); const int W=r.right,H=r.bottom; const UINT keep=SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE;
    HWND card=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,k.lpszClassName,L"",WS_POPUP,o.x,o.y,W,H,nullptr,nullptr,inst,nullptr); if(!card){ say("FAIL deskshot card"); return false; }
    SetWindowPos(card,h,0,0,0,0,keep|SWP_SHOWWINDOW); UpdateWindow(card);
    SendMessageW(h,WM_NCACTIVATE,active,0); settle(600);      // draws the frame as active or inactive; the focus does not move
    int seen=0; for(int y=0;y<5;++y) for(int x=0;x<5;++x){ POINT p{o.x+W*(2*x+1)/10,o.y+H*(2*y+1)/10}; const HWND at=WindowFromPoint(p); if(at&&GetAncestor(at,GA_ROOT)==h) ++seen; }
    QImage im(W,H,QImage::Format_RGB32); HDC sd=GetDC(nullptr),md=CreateCompatibleDC(sd); HBITMAP bm=CreateCompatibleBitmap(sd,W,H); HGDIOBJ old=SelectObject(md,bm); const bool copied=BitBlt(md,0,0,W,H,sd,o.x,o.y,SRCCOPY); SelectObject(md,old);
    BITMAPINFO bi{}; bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth=W; bi.bmiHeader.biHeight=-H; bi.bmiHeader.biPlanes=1; bi.bmiHeader.biBitCount=32; GetDIBits(md,bm,0,H,im.bits(),&bi,DIB_RGB_COLORS); DeleteObject(bm); DeleteDC(md); ReleaseDC(nullptr,sd);
    DestroyWindow(card); SetWindowPos(h,HWND_NOTOPMOST,was.left,was.top,0,0,SWP_NOSIZE|SWP_NOACTIVATE); if(front&&front!=h&&!(GetWindowLongPtrW(front,GWL_EXSTYLE)&WS_EX_TOPMOST)) SetWindowPos(h,front,0,0,0,0,keep); SendMessageW(h,WM_NCACTIVATE,GetForegroundWindow()==h,0);
    const bool mine=GetForegroundWindow()==h&&front!=h, ok=copied&&seen==25&&!mine; const bool saved=ok&&im.save(path);       // never keeps a picture with other programs in it
    say(QString("%1 %2 %3x%4 uncovered=%5/25 tookFocus=%6").arg(ok&&saved?"deskshot":"FAIL deskshot",path).arg(W).arg(H).arg(seen).arg(int(mine))); return ok&&saved; }
static QQuickItem* findItem(QQuickItem* i,const QString& n){ if(i->objectName()==n&&i->isVisible()) return i; for(auto* c:i->childItems()) if(auto* r=findItem(c,n)) return r; return nullptr; }
void Automation::step(){
    if(ip>=lines.size()){ say(QString("DONE pass=%1 fail=%2").arg(passes).arg(fails)); QCoreApplication::exit(fails?1:0); return; }
    const QString l=lines[ip].trimmed(); if(l.isEmpty()||l.startsWith('#')){ ++ip; next(); return; }
    const QString c=l.section(' ',0,0), a=l.section(' ',1);
    if(c=="wait"){ ++ip; next(a.toInt()); return; }
    if(c=="waitfor"){ if(!waiting){ waiting=true; waitClock.start(); } const int to=a.section(' ',0,0).toInt(); const QString js=a.section(' ',1); if(eval(js).toBool()){ waiting=false; ++passes; say("ok waitfor "+js); ++ip; next(); } else if(waitClock.elapsed()>to){ waiting=false; ++fails; say("FAIL timeout "+js); ++ip; next(); } else next(50); return; }
    ++ip; int delay=0;
    if(c=="eval"){ bool ok; eval(a,&ok); if(!ok) ++fails; }
    else if(c=="log"){ say(a+" = "+str(eval(a))); }
    else if(c=="expect"){ if(eval(a).toBool()){ ++passes; say("PASS "+a); } else { ++fails; say("FAIL "+a); } }
    else if(c=="key"){ const QString mode=a.section(' ',1,1); const QKeySequence ks(a.section(' ',0,0)); if(ks.count()){ auto kc=ks[0]; const QString tx=(kc.key()<128)?QString(QChar(int(kc.key()))).toLower():QString(); if(mode!="up"){ QKeyEvent e(QEvent::KeyPress,kc.key(),kc.keyboardModifiers(),tx); QCoreApplication::sendEvent(win,&e);} if(mode!="down"){ QKeyEvent e(QEvent::KeyRelease,kc.key(),kc.keyboardModifiers(),tx); QCoreApplication::sendEvent(win,&e);} } }
    else if(c=="click"||c=="move"||c=="press"||c=="release"){ const QPointF p(a.section(' ',0,0).toDouble(),a.section(' ',1,1).toDouble()); const QString bn=a.section(' ',2,2); const Qt::MouseButton mb=bn=="right"?Qt::RightButton:bn=="middle"?Qt::MiddleButton:bn=="back"?Qt::BackButton:bn=="forward"?Qt::ForwardButton:Qt::LeftButton; mouse(QEvent::MouseMove,p); if(c=="click"||c=="press") mouse(QEvent::MouseButtonPress,p,mb); if(c=="click"||c=="release") mouse(QEvent::MouseButtonRelease,p,mb); }
    else if(c=="clickitem"||c=="hoveritem"||c=="pressitem"||c=="releaseitem"){ if(auto* i=findItem(win->contentItem(),a)){ const QPointF p=i->mapToScene(QPointF(i->width()/2,i->height()/2)); mouse(QEvent::MouseMove,p); if(c=="clickitem"||c=="pressitem") mouse(QEvent::MouseButtonPress,p); if(c=="clickitem"||c=="releaseitem") mouse(QEvent::MouseButtonRelease,p);} else { ++fails; say("FAIL no item "+a);} }
    else if(c=="wheel"){ const QPointF p(a.section(' ',0,0).toDouble(),a.section(' ',1,1).toDouble()); QWheelEvent e(p,win->mapToGlobal(p),QPoint(),QPoint(0,a.section(' ',2,2).toInt()),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false); QCoreApplication::sendEvent(win,&e); }
    else if(c=="shot"){ QDir().mkpath(QFileInfo(a).absolutePath()); const QImage im=win->grabWindow(); const bool ok=im.save(a); say(QString(ok?"shot %1 %2x%3":"FAIL shot %1").arg(a).arg(im.width()).arg(im.height())); if(!ok) ++fails; delay=30; }
    else if(c=="deskshot"){ const bool ok=deskShot(a.section(' ',0,0),a.section(' ',1,1)=="active"); if(!ok) ++fails; delay=30; }
    else if(c=="copy"){ const QString to=a.section(' ',1,1); QDir().mkpath(QFileInfo(to).absolutePath()); QFile::remove(to); const bool ok=QFile::copy(a.section(' ',0,0),to); say(QString(ok?"copied %1":"FAIL copy %1").arg(to)); if(!ok) ++fails; }
    else if(c=="size"){ win->resize(a.section(' ',0,0).toInt(),a.section(' ',1,1).toInt()); delay=250; }
    else if(c=="quit"){ ip=lines.size(); }
    else { ++fails; say("FAIL unknown command "+l); }
    next(delay); }
}
