#include "CameraTrack.h"
#include <algorithm>
#include <cmath>
namespace duo {
namespace {
// Values at keys -> monotone cubic Hermite, clamped (flat) ends.
double pchip(const std::vector<double>& x, const std::vector<double>& y, double t) {
    size_t n = x.size();
    if (n == 1 || t <= x[0]) return y[0];
    if (t >= x[n - 1]) return y[n - 1];
    size_t i = size_t(std::upper_bound(x.begin(), x.end(), t) - x.begin()) - 1;
    auto d = [&](size_t k) { return (y[k + 1] - y[k]) / (x[k + 1] - x[k]); };
    auto slope = [&](size_t k) -> double {
        if (k == 0 || k == n - 1) return 0;                                   // ease in and out
        double a = d(k - 1), b = d(k); if (a * b <= 0) return 0;
        double h0 = x[k] - x[k - 1], h1 = x[k + 1] - x[k], w1 = 2 * h1 + h0, w2 = h1 + 2 * h0;
        return (w1 + w2) / (w1 / a + w2 / b);
    };
    double h = x[i + 1] - x[i], s = (t - x[i]) / h, s2 = s * s, s3 = s2 * s;
    return (2 * s3 - 3 * s2 + 1) * y[i] + (s3 - 2 * s2 + s) * h * slope(i) + (3 * s2 - 2 * s3) * y[i + 1] + (s3 - s2) * h * slope(i + 1);
}
}
void CameraTrack::sort(std::vector<CameraKey>& k) { std::stable_sort(k.begin(), k.end(), [](auto& a, auto& b) { return a.frame < b.frame; }); }
int CameraTrack::insert(std::vector<CameraKey>& keys, const CameraKey& k) {
    auto it = std::lower_bound(keys.begin(), keys.end(), k.frame, [](const CameraKey& a, int f) { return a.frame < f; });
    if (it != keys.end() && it->frame == k.frame) *it = k; else it = keys.insert(it, k);
    return int(it - keys.begin());
}
CameraParams CameraTrack::eval(const std::vector<CameraKey>& keys, double frame) {
    if (keys.empty()) return {};
    if (keys.size() == 1 || frame <= keys.front().frame) return keys.front().cam;
    if (frame >= keys.back().frame) return keys.back().cam;
    // Only the two keys around the frame and their neighbours matter
    size_t i = size_t(std::upper_bound(keys.begin(), keys.end(), frame, [](double f, const CameraKey& k) { return f < k.frame; }) - keys.begin()) - 1;
    if (keys[i].frame == frame) return keys[i].cam;
    std::vector<double> x(keys.size()), y(keys.size());
    for (size_t k = 0; k < keys.size(); k++) x[k] = keys[k].frame;
    auto run = [&](float CameraParams::*m, int kind) {                        // kind 0 linear, 1 log, 2 angle
        for (size_t k = 0; k < keys.size(); k++) {
            double v = keys[k].cam.*m;
            if (kind == 1) v = std::log(std::max(0.01, v));
            if (kind == 2 && k) v = y[k - 1] + std::remainder(v - y[k - 1], 360.0);
            y[k] = v;
        }
        double r = pchip(x, y, frame); return float(kind == 1 ? std::exp(r) : r);
    };
    CameraParams c;
    c.zoom = run(&CameraParams::zoom, 1); c.perspective = run(&CameraParams::perspective, 0);
    c.yaw = run(&CameraParams::yaw, 2); c.pitch = run(&CameraParams::pitch, 2); c.roll = run(&CameraParams::roll, 2);
    c.panX = run(&CameraParams::panX, 0); c.panY = run(&CameraParams::panY, 0); c.dolly = run(&CameraParams::dolly, 0);
    c.pivotDistance = keys[i].cam.pivotDistance && keys[i + 1].cam.pivotDistance ? run(&CameraParams::pivotDistance, 0) : 0;
    return c;
}
}
