// Scripted, in-process test driver (`--script file`). Works on the packaged app, never touches the real mouse/keyboard/focus.
// wait MS | waitfor TIMEOUTMS JS | eval JS | log JS | expect JS | key NAME [down|up] | click X Y | move X Y | press X Y | release X Y | wheel X Y D | clickitem OBJECTNAME | shot PATH | deskshot PATH [active] (what the screen shows, with a red/blue card behind the window) | size W H | quit
#pragma once
#include <QObject>
#include <QStringList>
#include <QElapsedTimer>
#include <QTimer>
class QQuickWindow; class QQmlEngine; class QFile;
namespace duo {
class Automation : public QObject {
Q_OBJECT
public: Automation(QQuickWindow* w,QQmlEngine* e,const QString& file,const QString& logPath,QObject* p=nullptr); void start();
    int failures() const { return fails; }
private: void step(); void next(int ms=0); QVariant eval(const QString& js,bool* ok=nullptr); void say(const QString&); bool deskShot(const QString& path,bool active); void mouse(int type,QPointF p,Qt::MouseButton b=Qt::LeftButton);
    QQuickWindow* win; QQmlEngine* eng; QStringList lines; int ip=0,fails=0,passes=0; QElapsedTimer waitClock,total; bool waiting=false,down=false; QFile* out; };
}
