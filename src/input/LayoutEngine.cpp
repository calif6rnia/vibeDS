#include "LayoutEngine.h"
#include <algorithm>
#include <cmath>
namespace duo {
namespace {
constexpr double kDs = 4.0 / 3.0;
double clampd(double v, double a, double b) { return v < a ? a : (v > b ? b : v); }   // tolerates a > b
int normRot(int r) { r = ((r % 360) + 360) % 360; return ((r + 45) / 90 % 4) * 90; }
bool side(int r) { return r == 90 || r == 270; }
// Rect in the unrotated canvas (cw x ch) -> rect in the rotated canvas.
QRectF rotRect(const QRectF& r, int rot, double cw, double ch) {
    switch (rot) {
    case 90:  return { ch - r.y() - r.height(), r.x(), r.height(), r.width() };
    case 180: return { cw - r.x() - r.width(), ch - r.y() - r.height(), r.width(), r.height() };
    case 270: return { r.y(), cw - r.x() - r.width(), r.height(), r.width() };
    default:  return r;
    }
}
double wantedAspect(int mode, double cell) {
    switch (mode) { case 1: return 16.0 / 9.0; case 2: return 21.0 / 9.0; case 3: return clampd(cell, kDs, 32.0 / 9.0); default: return kDs; }
}
QRectF snap(const QRectF& r) {
    double x = std::round(r.x()), y = std::round(r.y());
    return { x, y, std::max(1.0, std::round(r.right()) - x), std::max(1.0, std::round(r.bottom()) - y) };
}
}
LayoutResult computeLayout(const Settings& s, const LayoutInput& in) {
    LayoutResult L;
    const double W = std::max(1.0, in.width), H = std::max(1.0, in.height);
    QRectF area(in.insetLeft, in.insetTop, std::max(1.0, W - in.insetLeft - in.insetRight), std::max(1.0, H - in.insetTop - in.insetBottom));
    const int rot = normRot(s.disp_rotation);
    L.portrait = area.height() > area.width() * 1.15;
    L.dual = s.disp_layout == 1;
    L.main.bottom = s.disp_main == 0; L.second.bottom = !L.main.bottom;
    L.main.rotation = L.second.rotation = rot;
    L.expanded = in.secondExpanded;
    const bool main3D = (L.main.bottom ? in.has3DBottom : in.has3DTop) && s.gfx_remaster && !in.standard;   // only the remaster has more picture at the sides
    const double gap = std::max(0, s.disp_gap);

    if (s.disp_onscreen_pad) {
        if (L.portrait) {                      // screens to the top, controls below
            const double w = area.width(), h = area.height();
            const double ideal = L.dual ? (s.disp_dual == 0 && !side(rot) ? w * 1.5 + gap : w * 0.75) : w / wantedAspect(main3D ? s.disp_aspect : 0, kDs);
            const double pad = clampd(h - ideal, std::min(0.62 * w, 0.42 * h), 0.95 * w);
            L.padRect = QRectF(area.x(), area.bottom() - pad, w, pad);
            area.setHeight(h - pad); L.padReserved = true;
        } else L.padRect = area;               // overlay over both sides of the picture
    }
    // Compose in an unrotated canvas, then turn the whole arrangement (like holding the console sideways).
    const double cw = side(rot) ? area.height() : area.width(), ch = side(rot) ? area.width() : area.height();
    QRectF m, o;
    if (!L.dual) {
        double a = wantedAspect(main3D ? s.disp_aspect : 0, cw / ch);
        double h = std::min(ch, cw / a);
        // Joined screens: the lines of the sky go on top and the picture is as much wider, so the whole keeps the wanted shape.
        if (s.disp_join > 0 && in.skyAbove && main3D && L.main.bottom && rot == 0 && !in.secondExpanded) {
            const double most = 192 * (32.0 / 9.0) / a - 192;           // widest 3D view the renderer draws
            const double part = clampd(192 * (21.0 / 9.0) / a - 192, 48, 144);
            L.main.above = (int)clampd(std::floor(s.disp_join >= 2 ? 192.0 : part), 0, std::floor(most)); L.joined = L.main.above > 0;
        }
        const double lines = 192.0 + L.main.above;
        if (s.disp_integer) { double n = std::floor(std::min(ch / lines, cw / std::round(lines * a))); if (n >= 1) h = n * lines; }
        const double w = h * a;
        L.main.aspect = a;
        m = QRectF((cw - w) / 2, (ch - h) / 2, w, h);
    } else {
        const bool stacked = s.disp_dual == 0;
        const bool canvasTall = ch > cw * 1.15;
        const double share1 = clampd(s.disp_split, 0.15, 0.85);
        const bool mainFirst = s.disp_touch_first ? L.main.bottom : !L.main.bottom;   // default: physical order, top screen first
        const double mainShare = mainFirst ? share1 : 1 - share1, otherShare = 1 - mainShare;
        const double g = std::min(gap, (stacked ? ch : cw) * 0.5);
        double a = kDs;                        // tall canvases keep the original shape: a wider picture would only be smaller
        if (main3D && !(stacked && canvasTall)) {
            const double cell = stacked ? cw / ((ch - g) * mainShare) : ((cw - g) * mainShare) / ch;
            a = wantedAspect(s.disp_aspect, cell);
        }
        L.main.aspect = a;
        // Heights are proportional to the shares; the scale u is the largest that fits.
        double u;
        if (stacked) u = std::min({ ch - g, cw / (mainShare * a), cw / (otherShare * kDs) });
        else         u = std::min({ (cw - g) / (mainShare * a + otherShare * kDs), ch / mainShare, ch / otherShare });
        double hm = u * mainShare, ho = u * otherShare;
        if (s.disp_integer) {
            double nm = std::floor(hm / 192), no = std::floor(ho / 192);
            if (nm >= 1) hm = nm * 192;
            if (no >= 1) ho = no * 192;
        }
        const double wm = hm * a, wo = ho * kDs;
        if (stacked) {
            const double y0 = (ch - (hm + ho + g)) / 2;
            m = QRectF((cw - wm) / 2, mainFirst ? y0 : y0 + ho + g, wm, hm);
            o = QRectF((cw - wo) / 2, mainFirst ? y0 + hm + g : y0, wo, ho);
        } else {
            const double x0 = (cw - (wm + wo + g)) / 2;
            m = QRectF(mainFirst ? x0 : x0 + wo + g, (ch - hm) / 2, wm, hm);
            o = QRectF(mainFirst ? x0 + wm + g : x0, (ch - ho) / 2, wo, ho);
        }
    }
    auto place = [&](const QRectF& r) { return rotRect(r, rot, cw, ch).translated(area.topLeft()); };
    QRectF mw = place(m), ow = L.dual ? place(o) : QRectF();
    if (L.padReserved) {                       // hug the top edge
        const double top = L.dual ? std::min(mw.y(), ow.y()) : mw.y(), dy = area.y() - top;
        mw.translate(0, dy); if (L.dual) ow.translate(0, dy);
    }
    // Automatic second screen beside a 2D picture (a menu): the bars left and right are put together, so that nothing is covered. A place chosen by the user stays.
    bool beside = false; const Settings std_;
    if (s.disp_pip && s.disp_pip_auto && !L.dual && !main3D && rot == 0 && !L.portrait && !L.padReserved && !s.disp_onscreen_pad && !(L.main.bottom && in.plainSky) && s.disp_pip_x == std_.disp_pip_x && s.disp_pip_y == std_.disp_pip_y) {
        const double g = std::round(area.width() * 0.01), least = s.disp_integer ? mw.width() : mw.width() * 0.9, want = area.width() * clampd(s.disp_pip_size, 0.08, 0.9);
        const double w = std::min(want, area.width() - least - 3 * g);
        if (w >= area.width() * 0.14) {
            const double m2 = std::min(mw.width(), area.width() - w - 3 * g), h2 = m2 * mw.height() / mw.width(), x0 = area.x() + (area.width() - w - g - m2) / 2;
            mw = QRectF(x0 + w + g, area.y() + (area.height() - h2) / 2, m2, h2); L.pipRect = snap(QRectF(x0, std::max(mw.y(), area.y() + g), w, w / kDs)); beside = true;
        }
    }
    L.main.rect = snap(mw); L.main.visible = true; L.main.z = 0; L.main.opacity = 1;

    const double pa = side(rot) ? 1 / kDs : kDs;   // on-window aspect of the second screen
    if (L.dual) { L.second.rect = snap(ow); L.second.visible = true; L.second.z = 0; }
    else {
        const QRectF base = L.portrait ? mw : area;
        const double sz = clampd(s.disp_pip_size, 0.08, 0.9);
        double w = (side(rot) ? base.height() * sz * pa : base.width() * sz);
        if (w > base.width()) w = base.width();
        if (w / pa > base.height()) w = base.height() * pa;
        const double h = w / pa;
        if (!beside) L.pipRect = snap(QRectF(base.x() + (base.width() - w) * clampd(s.disp_pip_x, 0, 1), base.y() + (base.height() - h) * clampd(s.disp_pip_y, 0, 1), w, h));
        L.second.rect = L.pipRect; L.second.visible = s.disp_pip && !L.joined && !(s.disp_pip_auto && L.main.bottom && in.plainSky); L.second.z = 1; L.second.opacity = clampd(s.disp_pip_opacity, 0.05, 1);
    }
    if (in.secondExpanded) {
        const QRectF base = L.portrait && !L.dual ? area : area;
        double h = std::min(base.height() * 0.76, base.width() * 0.94 / pa);
        L.second.rect = snap(QRectF(base.center().x() - h * pa / 2, base.center().y() - h / 2, h * pa, h));
        L.second.visible = true; L.second.z = 2; L.second.opacity = 1;
    }
    return L;
}
static TouchHit mapInto(const ScreenPlacement& p, double px, double py) {
    TouchHit t; if (!p.visible) return t;
    t.hit = true; if (!p.bottom) return t;
    const double nx = (px - p.rect.x()) / p.rect.width(), ny = (py - p.rect.y()) / p.rect.height();
    double u = nx, v = ny;
    switch (p.rotation) { case 90: u = ny; v = 1 - nx; break; case 180: u = 1 - nx; v = 1 - ny; break; case 270: u = 1 - ny; v = nx; break; default: break; }
    const double lines = 192.0 + p.above, dx = (u - 0.5) * lines * p.aspect + 128.0, dy = v * lines - p.above;   // the DS picture is the centre 256 columns (and the last 192 lines)
    t.touch = true; t.inside = dx >= 0 && dx < 256 && dy >= 0 && dy < 192;
    t.x = (int)clampd(std::floor(dx), 0, 255); t.y = (int)clampd(std::floor(dy), 0, 191);
    return t;
}
TouchHit hitTest(const LayoutResult& l, double px, double py) {
    const ScreenPlacement* order[2] = { &l.second, &l.main };
    if (l.main.z > l.second.z) std::swap(order[0], order[1]);
    for (auto* p : order) {
        const QRectF& r = p->rect;
        if (p->visible && px >= r.left() && px < r.right() && py >= r.top() && py < r.bottom()) {
            if (p->above && (py - r.top()) * (192 + p->above) < p->above * r.height()) { TouchHit t; t.hit = true; return t; }   // the joined sky is no touch area (joined only unrotated)
            return mapInto(*p, px, py);
        }
    }
    return {};
}
TouchHit mapToTouchScreen(const LayoutResult& l, double px, double py) { return mapInto(l.main.bottom ? l.main : l.second, px, py); }
QPointF touchToWindow(const LayoutResult& l, double dsx, double dsy, bool* ok) {
    const ScreenPlacement& p = l.main.bottom ? l.main : l.second;
    if (ok) *ok = p.visible;
    const double lines = 192.0 + p.above, u = (dsx - 128.0) / (lines * p.aspect) + 0.5, v = (dsy + p.above) / lines;
    double nx = u, ny = v;
    switch (p.rotation) { case 90: nx = 1 - v; ny = u; break; case 180: nx = 1 - u; ny = 1 - v; break; case 270: nx = v; ny = 1 - u; break; default: break; }
    return { p.rect.x() + nx * p.rect.width(), p.rect.y() + ny * p.rect.height() };
}

Layout::Layout(QObject* parent) : QObject(parent) { in_.width = 1280; in_.height = 720; r_ = computeLayout(s_, in_); }
void Layout::update() { r_ = computeLayout(s_, in_); emit changed(); }
void Layout::setSettings(const Settings& s) { s_ = s; update(); }
void Layout::setSecondExpanded(bool v) { if (v == in_.secondExpanded) return; in_.secondExpanded = v; update(); emit secondExpandedChanged(); }
#define DUO_LAYOUT_SET(fn, field, T) void Layout::fn(T v) { if (in_.field == v) return; in_.field = v; update(); emit inputChanged(); }
DUO_LAYOUT_SET(setWindowWidth, width, double)
DUO_LAYOUT_SET(setWindowHeight, height, double)
DUO_LAYOUT_SET(setHas3DTop, has3DTop, bool)
DUO_LAYOUT_SET(setHas3DBottom, has3DBottom, bool)
DUO_LAYOUT_SET(setSkyAbove, skyAbove, bool)
DUO_LAYOUT_SET(setPlainSky, plainSky, bool)
#undef DUO_LAYOUT_SET
void Layout::setInsets(double l, double t, double r, double b) { in_.insetLeft = l; in_.insetTop = t; in_.insetRight = r; in_.insetBottom = b; update(); }
static QVariantMap toMap(const TouchHit& t) { return { {"hit", t.hit}, {"touch", t.touch}, {"inside", t.inside}, {"x", t.x}, {"y", t.y} }; }
QVariantMap Layout::touchAt(double x, double y) const { return toMap(hitTest(r_, x, y)); }
QVariantMap Layout::touchDrag(double x, double y) const { return toMap(mapToTouchScreen(r_, x, y)); }
QPointF Layout::touchToWindow(double x, double y) const { return duo::touchToWindow(r_, x, y); }
}
