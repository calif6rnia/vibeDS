// Files that include <SDL.h> must define SDL_MAIN_HANDLED first (SDL renames the identifier `main`, also LayoutResult::main).
// Screen placement and touch mapping. computeLayout() is a pure function; `Layout` is its QML wrapper.
#pragma once
#include "../shared/Settings.h"
#include <QObject>
#include <QPointF>
#include <QRectF>
#include <QVariantMap>
namespace duo {
struct LayoutInput {
    double width = 0, height = 0;              // window px (logical)
    bool has3DTop = false, has3DBottom = false;
    bool secondExpanded = false;
    bool standard = false;                     // hold-to-compare shows the original picture: same shapes as Standard mode
    bool skyAbove = false;                     // the other screen shows the sky right above the main one (profile), see disp_join
    bool plainSky = false;                     // the upper screen shows nothing but the sky, see disp_pip_auto
    double insetLeft = 0, insetTop = 0, insetRight = 0, insetBottom = 0;
};
struct ScreenPlacement {
    QRectF rect;                               // visual bounds in the window, AFTER rotation
    int    rotation = 0;                       // clockwise degrees applied to the picture (same sign as QML Item.rotation)
    double aspect = 4.0 / 3.0;                 // width/height of the UNROTATED picture to render (>4/3 = widened 3D)
    double opacity = 1;
    int    z = 0;
    bool   visible = false;
    int    above = 0;                          // DS lines of the other screen joined on top: the picture is 192 + above lines high
    bool   bottom = false;                     // which physical DS screen this is (true = touch screen)
};
struct LayoutResult {
    ScreenPlacement main, second;
    bool   portrait = false, dual = false, expanded = false, joined = false;
    QRectF pipRect;                            // resting PiP place (kept while `second` is enlarged)
    QRectF padRect;                            // area for the on-screen controls (empty when disabled)
    bool   padReserved = false;                // true: padRect does not overlap the screens; false: overlay
};
struct TouchHit { bool hit = false;            // a visible screen is under the point
    bool touch = false;                        // that screen is the DS touch screen => x,y valid
    bool inside = false;                       // the point is within the original 256x192 area (false = clamped from a wide edge)
    int x = 0, y = 0; };
LayoutResult computeLayout(const Settings& s, const LayoutInput& in);
TouchHit     hitTest(const LayoutResult& l, double px, double py);                  // topmost screen wins
TouchHit     mapToTouchScreen(const LayoutResult& l, double px, double py);         // always the touch screen, clamped (for drags leaving it)
QPointF      touchToWindow(const LayoutResult& l, double dsx, double dsy, bool* ok = nullptr); // DS touch px -> window px

class Layout : public QObject {
    Q_OBJECT
    Q_PROPERTY(QRectF mainRect READ mainRect NOTIFY changed)
    Q_PROPERTY(QRectF secondRect READ secondRect NOTIFY changed)
    Q_PROPERTY(QRectF pipRect READ pipRect NOTIFY changed)
    Q_PROPERTY(QRectF padRect READ padRect NOTIFY changed)
    Q_PROPERTY(bool padReserved READ padReserved NOTIFY changed)
    Q_PROPERTY(bool hasSecond READ hasSecond NOTIFY changed)
    Q_PROPERTY(bool dual READ dual NOTIFY changed)
    Q_PROPERTY(bool portrait READ portrait NOTIFY changed)
    Q_PROPERTY(bool mainIsBottom READ mainIsBottom NOTIFY changed)
    Q_PROPERTY(bool joined READ joined NOTIFY changed)
    Q_PROPERTY(int joinedLines READ joinedLines NOTIFY changed)
    Q_PROPERTY(bool skyAbove READ skyAbove NOTIFY inputChanged)
    Q_PROPERTY(bool plainSky READ plainSky NOTIFY inputChanged)
    Q_PROPERTY(int rotation READ rotation NOTIFY changed)
    Q_PROPERTY(double mainAspect READ mainAspect NOTIFY changed)
    Q_PROPERTY(double secondAspect READ secondAspect NOTIFY changed)
    Q_PROPERTY(double secondOpacity READ secondOpacity NOTIFY changed)
    Q_PROPERTY(bool secondExpanded READ secondExpanded WRITE setSecondExpanded NOTIFY secondExpandedChanged)
    Q_PROPERTY(double windowWidth READ windowWidth WRITE setWindowWidth NOTIFY inputChanged)
    Q_PROPERTY(double windowHeight READ windowHeight WRITE setWindowHeight NOTIFY inputChanged)
    Q_PROPERTY(bool has3DTop READ has3DTop WRITE setHas3DTop NOTIFY inputChanged)
    Q_PROPERTY(bool has3DBottom READ has3DBottom WRITE setHas3DBottom NOTIFY inputChanged)
public:
    explicit Layout(QObject* parent = nullptr);
    const LayoutResult& result() const { return r_; }
    QRectF mainRect() const { return r_.main.rect; }   QRectF secondRect() const { return r_.second.rect; }
    QRectF pipRect() const { return r_.pipRect; }      QRectF padRect() const { return r_.padRect; }
    bool padReserved() const { return r_.padReserved; } bool hasSecond() const { return r_.second.visible; }
    bool dual() const { return r_.dual; }              bool portrait() const { return r_.portrait; }
    bool mainIsBottom() const { return r_.main.bottom; } int rotation() const { return r_.main.rotation; }
    bool joined() const { return r_.joined; } int joinedLines() const { return r_.main.above; }
    bool skyAbove() const { return in_.skyAbove; } void setSkyAbove(bool);
    bool plainSky() const { return in_.plainSky; } void setPlainSky(bool);
    double mainAspect() const { return r_.main.aspect; } double secondAspect() const { return r_.second.aspect; }
    double secondOpacity() const { return r_.second.opacity; }
    bool secondExpanded() const { return in_.secondExpanded; } void setSecondExpanded(bool);
    double windowWidth() const { return in_.width; }   void setWindowWidth(double);
    double windowHeight() const { return in_.height; } void setWindowHeight(double);
    bool has3DTop() const { return in_.has3DTop; }     void setHas3DTop(bool);
    bool has3DBottom() const { return in_.has3DBottom; } void setHas3DBottom(bool);
    Q_INVOKABLE void toggleSecond() { setSecondExpanded(!secondExpanded()); }
    void setStandard(bool v) { if (v == in_.standard) return; in_.standard = v; update(); }
    Q_INVOKABLE void setInsets(double l, double t, double r, double b);
    Q_INVOKABLE QVariantMap touchAt(double x, double y) const;        // {hit,touch,inside,x,y}
    Q_INVOKABLE QVariantMap touchDrag(double x, double y) const;      // same, clamped to the touch screen: use while a press is held
    Q_INVOKABLE QPointF touchToWindow(double dsx, double dsy) const;  // where to draw the stylus cursor
public slots:
    void setSettings(const duo::Settings& s);                         // call whenever effective settings change
signals:
    void changed();
    void inputChanged();
    void secondExpandedChanged();
private:
    void update();
    Settings s_; LayoutInput in_; LayoutResult r_;
};
}
