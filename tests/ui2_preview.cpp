// Renders UI pages with mock context objects into PNGs. The window never activates and stays off the desktop.
// ui2_preview <mock.qml> <scene.qml> <out.png> <w> <h> [key=value ...]   (key=value is set on the mock object; wait=ms, act=js)
#include <QGuiApplication>
#include <QQuickView>
#include <QQmlEngine>
#include <QQmlContext>
#include <QQmlComponent>
#include <QQmlExpression>
#include <QQuickItem>
#include <QMetaProperty>
#include <QTimer>
#include <QElapsedTimer>
#include <QResource>
#include <QFileInfo>
#include <QImage>
#include <cstdio>
int main(int argc,char**argv){
  qputenv("QT_QUICK_CONTROLS_STYLE","Basic");
  QGuiApplication app(argc,argv);
  if(argc<6){fprintf(stderr,"usage\n");return 2;}
  if(qEnvironmentVariableIsSet("UI2_RCC"))QResource::registerResource(qEnvironmentVariable("UI2_RCC")); QQuickView view; QQmlEngine*e=view.engine();
  int warnings=0;
  QObject::connect(e,&QQmlEngine::warnings,[&](const QList<QQmlError>&l){for(auto&x:l){fprintf(stderr,"QML: %s\n",qPrintable(x.toString()));warnings++;}});
  QQmlComponent mc(e,QUrl::fromLocalFile(QFileInfo(argv[1]).absoluteFilePath()));
  QObject*mock=mc.create(); if(!mock){fprintf(stderr,"%s\n",qPrintable(mc.errorString()));return 1;}
  int wait=900; QStringList acts;
  for(int i=6;i<argc;i++){QString a=argv[i];int p=a.indexOf('=');QString k=a.left(p),v=a.mid(p+1);
    if(k=="wait")wait=v.toInt(); else if(k=="act")acts<<v; }
  const QMetaObject*mo=mock->metaObject();
  for(int i=mo->propertyOffset();i<mo->propertyCount();i++){auto p=mo->property(i);QObject*o=p.read(mock).value<QObject*>();
    if(o)e->rootContext()->setContextProperty(QString::fromLatin1(p.name()).mid(1),o);}
  for(auto&a:acts){QQmlExpression x(e->rootContext(),mock,a);x.evaluate();if(x.hasError())fprintf(stderr,"%s\n",qPrintable(x.error().toString()));}
  view.setFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowDoesNotAcceptFocus|Qt::WindowTransparentForInput);
  view.setResizeMode(QQuickView::SizeRootObjectToView); view.setGeometry(-20000,-20000,atoi(argv[4]),atoi(argv[5]));
  view.setSource(QUrl::fromLocalFile(QFileInfo(argv[2]).absoluteFilePath()));
  if(view.status()==QQuickView::Error){for(auto&x:view.errors())fprintf(stderr,"%s\n",qPrintable(x.toString()));return 1;}
  view.setGeometry(-20000,-20000,atoi(argv[4]),atoi(argv[5])); view.show();
  int frames=0; QObject::connect(&view,&QQuickWindow::frameSwapped,&view,[&]{frames++;view.update();});
  QTimer poll; poll.start(50); QElapsedTimer clock; clock.start();
  QObject::connect(&poll,&QTimer::timeout,[&]{ if((clock.elapsed()<wait||frames<90)&&clock.elapsed()<15000)return; poll.stop();
    view.grabWindow().save(argv[3]);printf("%s warnings=%d\n",argv[3],warnings);app.quit();});
  return app.exec();
}
