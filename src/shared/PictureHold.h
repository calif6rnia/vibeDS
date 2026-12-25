// When a game freezes its 3D picture and shows it as a flat image (doors, battle starts), that image is the last 3D picture, often dimmed, zoomed in slowly and
// finally faded over the next scene. This recognises it, so that the sharp picture can stay on screen and do the same, instead of jumping to the original one and back.
// OWNER: render.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include "FramePacket.h"
namespace duo {
class PictureHold {
public:
    float gain[3] = {1, 1, 1}, offset[3] = {0, 0, 0}; // per colour: shown = last * gain + offset (0..1)
    float zoom = 1, x = 0, y = 0;                     // shown at p (DS pixels from the middle) = last at p * zoom + (x, y)
    float over = 0;                                   // live 3D again, and the frozen picture lies over it with this weight
    void drop() { last_.clear(); frozen_ = false; over = 0; }
    // Call for every shown frame. True: the 3D is live, or this is the last 3D picture again.
    bool follow(const CapScreen& c) {
        over = 0;
        if (c.has3D) {
            if (frozen_) {
                uint32_t lo = 255, hi = 0; for (size_t i = 0; i < c.above.size(); i += 5) { const uint32_t a = c.above[i] >> 24; lo = std::min(lo, a); hi = std::max(hi, a); }
                if (hi - lo <= 4 && hi < 252 && match(c.above.data(), 1 - hi / 255.f) && !plain_) { over = 1 - hi / 255.f; return true; }
                frozen_ = false;
            }
            last_.assign(c.final.begin(), c.final.end()); ready_ = false; reset(); return true;
        }
        if (last_.empty()) return false;
        if (!frozen_) reset();
        frozen_ = match(c.final.data(), 1); if (!frozen_) last_.clear();
        return frozen_;
    }
    // Is this 256x192 image (a texture of the scene) the last 3D picture? Battle starts hang a photo of the scene on a mesh and warp it.
    bool photo(const uint32_t* pic) {
        if (last_.empty()) return false;
        const float z = zoom, px = x, py = y; float g[3], o[3]; std::copy(gain, gain + 3, g); std::copy(offset, offset + 3, o); const bool p = plain_; reset();
        const bool ok = match(pic, 1) && !plain_ && std::fabs(zoom - 1) < 0.02f && std::fabs(gain[1] - 1) < 0.2f;
        zoom = z; x = px; y = py; std::copy(g, g + 3, gain); std::copy(o, o + 3, offset); plain_ = p; return ok;
    }
private:
    static constexpr int W = 128, H = 96;             // compared at half size: the frozen picture is redrawn with coarse pixels when it is zoomed
    using Half = std::array<std::vector<float>, 4>;   // red, green, blue, mean
    void reset() { for (int k = 0; k < 3; k++) { gain[k] = 1; offset[k] = 0; } zoom = 1; x = y = 0; }
    static void half(const uint32_t* p, float weight, Half& o) {
        for (auto& v : o) v.resize(W * H);
        for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) { const uint32_t* q = p + j * 512 + i * 2; float s = 0;
            for (int k = 0; k < 3; k++) { const int sh = k * 8; const float v = float((q[0] >> sh & 255) + (q[1] >> sh & 255) + (q[256] >> sh & 255) + (q[257] >> sh & 255)) / (4 * weight); o[k][j * W + i] = v; s += v; }
            o[3][j * W + i] = s / 3; }
    }
    static float at(const std::vector<float>& v, float px, float py) {
        const int i = std::clamp(int(px), 0, W - 2), j = std::clamp(int(py), 0, H - 2); const float a = px - i, b = py - j; const float* q = &v[j * W + i];
        return (q[0] * (1 - a) + q[1] * a) * (1 - b) + (q[W] * (1 - a) + q[W + 1] * a) * b;
    }
    bool match(const uint32_t* pic, float weight) {
        half(pic, weight, now_); double m[3], v[3]; int flat = 0;
        for (int k = 0; k < 3; k++) { double s = 0, q = 0; for (float f : now_[k]) { s += f; q += f * f; } m[k] = s / (W * H); v[k] = std::max(0.0, q / (W * H) - m[k] * m[k]); flat += v[k] * weight * weight < 4; }
        plain_ = flat == 3; if (plain_) { for (int k = 0; k < 3; k++) { gain[k] = 0; offset[k] = float(m[k] / 255); } return true; } // one plain colour: the end of the fade
        if (!ready_) { half(last_.data(), 1, was_); ready_ = true; }
        // Where the picture lies now: a few Gauss-Newton steps from the place it had in the frame before (zoom, shift, brightness).
        float z = zoom, tx = x / 2, ty = y / 2, g = 1, o = 0; const float cx = W / 2 - 0.5f, cy = H / 2 - 0.5f;
        { double sx = 0, sxx = 0, sy = 0, syy = 0; for (int i = 0; i < W * H; i++) { const double a = was_[3][i], b = now_[3][i]; sx += a; sxx += a * a; sy += b; syy += b * b; } const double n = W * H, va = sxx / n - sx * sx / n / n, vb = syy / n - sy * sy / n / n; if (va < 4) return false; g = float(std::sqrt(vb / va)); o = float(sy / n - g * sx / n); }
        for (int it = 0; it < 12; it++) {
            double A[5][6] = {};
            for (int j = 1; j < H - 1; j += 2) for (int i = 1 + (j >> 1 & 1); i < W - 1; i += 2) {
                const float dx = i - cx, dy = j - cy, px = cx + dx * z + tx, py = cy + dy * z + ty; if (px < 1 || py < 1 || px > W - 2 || py > H - 2) continue;
                const float a = at(was_[3], px, py), gx = (at(was_[3], px + 1, py) - at(was_[3], px - 1, py)) / 2, gy = (at(was_[3], px, py + 1) - at(was_[3], px, py - 1)) / 2;
                const float r = now_[3][j * W + i] - (g * a + o), w = 1 / (1 + std::fabs(r) / 12), J[5] = {g * (gx * dx + gy * dy), g * gx, g * gy, a, 1};
                for (int p = 0; p < 5; p++) { for (int q = 0; q < 5; q++) A[p][q] += w * J[p] * J[q]; A[p][5] += w * J[p] * r; }
            }
            for (int p = 0; p < 5; p++) A[p][p] = A[p][p] * 1.0001 + 1e-6;
            for (int p = 0; p < 5; p++) for (int q = 0; q < 5; q++) if (q != p) { const double f = A[q][p] / A[p][p]; for (int e = p; e < 6; e++) A[q][e] -= f * A[p][e]; }
            const float d[5] = {float(A[0][5] / A[0][0]), float(A[1][5] / A[1][1]), float(A[2][5] / A[2][2]), float(A[3][5] / A[3][3]), float(A[4][5] / A[4][4])};
            z += std::clamp(d[0], -0.05f, 0.05f); tx += std::clamp(d[1], -4.f, 4.f); ty += std::clamp(d[2], -4.f, 4.f); g += d[3]; o += d[4];
            if (!(z > 0.05f && z < 1.5f) || !std::isfinite(tx + ty + g + o)) return false;
            if (std::fabs(d[0]) < 1e-4f && std::fabs(d[1]) < 0.01f && std::fabs(d[2]) < 0.01f) break;
        }
        if (std::fabs(z - 1) < 0.002f && std::fabs(tx) + std::fabs(ty) < 0.1f) { z = 1; tx = ty = 0; }
        // and its colours: a straight line per channel, games often tint the picture as well
        double rest = 0, spread = 0; float gg[3], oo[3];
        for (int k = 0; k < 3; k++) {
            double sx = 0, sy = 0, sxx = 0, sxy = 0; int n = 0;
            auto each = [&](auto&& f) { for (int j = 1; j < H - 1; j += 2) for (int i = 1 + (j >> 1 & 1); i < W - 1; i += 2) { const float px = cx + (i - cx) * z + tx, py = cy + (j - cy) * z + ty; if (px >= 0 && py >= 0 && px <= W - 1 && py <= H - 1) f(double(at(was_[k], px, py)), double(now_[k][j * W + i])); } };
            each([&](double a, double b) { sx += a; sy += b; sxx += a * a; sxy += a * b; n++; }); if (n < 1000) return false;
            const double mx = sx / n, my = sy / n, vx = sxx / n - mx * mx; double a = vx < 4 ? 0 : (sxy / n - mx * my) / vx; const double b = my - a * mx; if (vx >= 4 && v[k] >= 4 && (a < 0.02 || a > 4)) return false;
            each([&](double p, double q) { rest += std::fabs(q - a * p - b) / n; }); spread += std::sqrt(v[k]); gg[k] = float(a); oo[k] = float(b / 255);
        }
        lastRest = float(rest / std::max(1.0, spread)); if (rest > 6 + 0.24 * spread) return false; // another picture leaves about 0.8; a zoomed one up to 0.18, its pixels are coarser
        for (int k = 0; k < 3; k++) { gain[k] = gg[k]; offset[k] = oo[k]; } zoom = z; x = tx * 2; y = ty * 2; return true;
    }
    std::vector<uint32_t> last_; Half was_, now_; bool ready_ = false, frozen_ = false, plain_ = false;
public:
    float lastRest = 0;                               // tests: how much of the picture was not explained
};
}
