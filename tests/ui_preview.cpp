// LINK: uires
// Renders the interface with mock context objects to a PNG. Never activates, never appears on the desktop.
// ui_preview <duolume dir> <compiled shader dir> <out.png> <w> <h> [Obj.prop=value | wait=ms | js=code on root | pic=path | pic2=path] ...
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlComponent>
#include <QQmlExpression>
#include <QQmlPropertyMap>
#include <QQmlAbstractUrlInterceptor>
#include <QQuickWindow>
#include <QMetaProperty>
#include <QTimer>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QKeySequence>
#include <QImage>
#include <QFileInfo>
#include <QSurfaceFormat>
#include <cstdio>
#include "../src/shared/Settings.h"
struct Remap : QQmlAbstractUrlInterceptor { QString root, sh;
  QUrl intercept(const QUrl& u, DataType) override { if (u.scheme() != "qrc") return u; const QString p = u.path();
    if (p.startsWith("/shaders/ui/")) return QUrl::fromLocalFile(sh + p.mid(11)); if (p.startsWith("/qml/") || p.startsWith("/assets/")) return QUrl::fromLocalFile(root + p); return u; } };
int main(int c, char** v) {
  if (c < 6) return 2;
  QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL); QSurfaceFormat f; f.setVersion(4, 3); f.setProfile(QSurfaceFormat::CoreProfile); QSurfaceFormat::setDefaultFormat(f);
  QGuiApplication app(c, v); QQmlApplicationEngine e; Remap r; r.root = QFileInfo(v[1]).absoluteFilePath(); r.sh = QFileInfo(v[2]).absoluteFilePath(); e.addUrlInterceptor(&r);
  int warn = 0; e.setOutputWarningsToStandardError(false);
  QObject::connect(&e, &QQmlEngine::warnings, [&](const QList<QQmlError>& l) { for (auto& x : l) { fprintf(stderr, "QML: %s\n", qPrintable(x.toString())); ++warn; } });
  auto* cx = e.rootContext(); QQmlPropertyMap cfg;
#define X(t, k, d) cfg.insert(#k, QVariant::fromValue(t(d)));
  DUO_SETTINGS(X)
#undef X
  cx->setContextProperty("Cfg", &cfg); cx->setContextProperty("mockPicture", ""); cx->setContextProperty("mockSecond", "");
  qmlRegisterType(QUrl::fromLocalFile(r.root + "/tests/ui_mock/GameViewMock.qml"), "Duolume", 1, 0, "GameView");
  QQmlComponent mc(&e, QUrl::fromLocalFile(r.root + "/tests/ui_mock/Mock.qml")); QObject* mock = mc.create(); if (!mock) { fprintf(stderr, "%s\n", qPrintable(mc.errorString())); return 1; }
  const auto* mo = mock->metaObject(); for (int i = mo->propertyOffset(); i < mo->propertyCount(); ++i) { auto p = mo->property(i); if (auto* o = p.read(mock).value<QObject*>()) cx->setContextProperty(QString(p.name()).mid(1), o); }
  int wait = 900; QStringList js;
  for (int i = 6; i < c; ++i) { QString a = QString::fromLocal8Bit(v[i]); int q = a.indexOf('='); QString k = a.left(q), x = a.mid(q + 1);
    if (k == "wait") wait = x.toInt(); else if (k == "js") js << x; else if (k == "key" || k == "click") js << "@" + k + x; else if (k == "pic") cx->setContextProperty("mockPicture", QUrl::fromLocalFile(QFileInfo(x).absoluteFilePath())); else if (k == "pic2") cx->setContextProperty("mockSecond", QUrl::fromLocalFile(QFileInfo(x).absoluteFilePath()));
    else { QQmlExpression ex(cx, nullptr, k + "=" + x); ex.evaluate(); if (ex.hasError()) fprintf(stderr, "%s\n", qPrintable(ex.error().toString())); } }
  e.setInitialProperties({{"flags", QVariant::fromValue(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput)}, {"x", -20000}, {"y", -20000}, {"width", atoi(v[4])}, {"height", atoi(v[5])}});
  e.load(QUrl::fromLocalFile(r.root + "/qml/Main.qml")); if (e.rootObjects().isEmpty()) return 1;
  auto* w = qobject_cast<QQuickWindow*>(e.rootObjects().first()); w->setGeometry(-20000, -20000, atoi(v[4]), atoi(v[5]));
  bool go = false; QObject::connect(w, &QQuickWindow::frameSwapped, w, [&] { if (go) return; go = true;
  for (int n = 0; n < js.size(); ++n) QTimer::singleShot(250 + n * 350, [&, n] { { const QString s = js[n];
    if (s.startsWith("@key")) { const int key = QKeySequence(s.mid(4))[0].key(); QKeyEvent d(QEvent::KeyPress, key, Qt::NoModifier), u(QEvent::KeyRelease, key, Qt::NoModifier); app.sendEvent(w, &d); app.sendEvent(w, &u); return; }
    if (s.startsWith("@click")) { const auto xy = s.mid(6).split(','); const QPointF p(xy[0].toDouble(), xy[1].toDouble());
      QMouseEvent d(QEvent::MouseButtonPress, p, p, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier), u(QEvent::MouseButtonRelease, p, p, Qt::LeftButton, Qt::NoButton, Qt::NoModifier); app.sendEvent(w, &d); app.sendEvent(w, &u); return; } QQmlExpression ex(qmlContext(w), w, s); ex.evaluate(); if (ex.hasError()) fprintf(stderr, "%s\n", qPrintable(ex.error().toString())); } });
  QTimer::singleShot(250 + int(js.size()) * 350 + wait, [&] { QImage im = w->grabWindow(); im.setDevicePixelRatio(1); im.save(v[3]); printf("%s %dx%d warnings=%d\n", v[3], im.width(), im.height(), warn); app.quit(); }); });
  const int rc = app.exec(); delete w; return rc;
}
