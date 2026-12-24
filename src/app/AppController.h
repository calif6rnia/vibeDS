#pragma once
#include <QObject>
#include <QUrl>
#include <QStringList>
#include <QVariantMap>
class QQuickWindow;
namespace duo {
class AppController : public QObject {
Q_OBJECT
    Q_PROPERTY(bool menuOpen READ menuOpen WRITE setMenuOpen NOTIFY menuOpenChanged)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString dataDir READ dataDir CONSTANT)
    Q_PROPERTY(QString gpuName READ gpuName NOTIFY gpuNameChanged)
    Q_PROPERTY(QString gpuDriver READ gpuDriver NOTIFY gpuNameChanged) Q_PROPERTY(QString gpuProblem READ gpuProblem NOTIFY gpuNameChanged)   // problem: why no game can be drawn, empty = fine
    Q_PROPERTY(bool testMode READ testMode CONSTANT)
    Q_PROPERTY(bool backdropActive READ backdropActive NOTIFY backdropChanged)
    Q_PROPERTY(bool systemDark READ systemDark NOTIFY backdropChanged)
public:
    AppController(const QString& dataDir,bool test,QObject* p=nullptr);
    bool menuOpen() const { return menu; } void setMenuOpen(bool);
    QString version() const; QString dataDir() const { return dir; } QString gpuName() const { return gpu; } QString gpuDriver() const { return driver; } QString gpuProblem() const { return problem; } void setGpu(const QString& name,const QString& glVersion);
    static QString glProblem(const QString& glVersion,const QString& name); Q_INVOKABLE QString explainGl(const QString& glVersion,const QString& name) const { return glProblem(glVersion,name); }
    bool testMode() const { return test; } bool backdropActive() const { return backdrop; } bool systemDark() const;
    Q_INVOKABLE void toast(const QString& t) { emit toastRequested(t); }
    Q_INVOKABLE void openUrl(const QUrl& u); Q_INVOKABLE void openPath(const QString& p); Q_INVOKABLE void reveal(const QString& p);
    Q_INVOKABLE void quit(); Q_INVOKABLE QStringList shaderFiles() const; Q_INVOKABLE QString readText(const QString& relative) const;
    void applyBackdrop(QQuickWindow*,bool on,bool dark); Q_INVOKABLE QVariantMap backdropInfo(QQuickWindow*) const;
signals: void menuOpenChanged(); void toastRequested(const QString& text); void gpuNameChanged(); void backdropChanged(); void aboutToQuit();
private: QString dir,gpu,driver,problem; bool menu=true,test=false,backdrop=false; QVariantMap dwm; };
}
