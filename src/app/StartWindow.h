#pragma once
#include <QRasterWindow>
#include <QPainter>
#include <QIcon>
#include <QImage>
#include <functional>
namespace duo {
// Painted without OpenGL or QML, so it is on the screen at once. It covers the place of the main window until that has drawn its first picture.
class StartWindow : public QRasterWindow {
public:
    bool dark=false; std::function<void()> painted;
    void draw(QPainter& p,QSize z) const {
        p.setRenderHints(QPainter::Antialiasing|QPainter::TextAntialiasing|QPainter::SmoothPixmapTransform); p.fillRect(QRect(QPoint(),z),dark?QColor(0x0f,0x14,0x13):QColor(0xe9,0xed,0xeb));
        QFont f("Segoe UI Variable Display"); f.setPixelSize(46); f.setWeight(QFont::DemiBold); f.setLetterSpacing(QFont::AbsoluteSpacing,-1.2); p.setFont(f);
        const QString t="Duolume"; const int logo=76, gap=18, w=QFontMetrics(f).horizontalAdvance(t), x=(z.width()-logo-gap-w)/2, y=(z.height()-logo)/2;
        icon.paint(&p,QRect(x,y,logo,logo)); p.setPen(dark?QColor(0xee,0xf4,0xf2):QColor(0x14,0x20,0x1e)); p.drawText(QRect(x+logo+gap,y,w+8,logo),Qt::AlignVCenter|Qt::AlignLeft,t); }
    QImage picture(QSize z) const { QImage i(z,QImage::Format_RGB32); QPainter p(&i); draw(p,z); return i; }
protected:
    void paintEvent(QPaintEvent*) override { { QPainter p(this); draw(p,size()); } if(painted){ auto f=std::move(painted); painted=nullptr; f(); } }
private: QIcon icon{":/assets/brand/duolume-256.png"};
};
}
