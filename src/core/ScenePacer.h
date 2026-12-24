// Which moment of the game a picture shows: plain arithmetic on times in seconds, used by SessionController and, with a made-up clock, by the motion test. OWNER: core.
// A game draws a new 3D scene every few emulated frames. Wild World keeps a grid of 3 frames, but now and then a scene comes one frame late and the next ones
// catch up (4,3,2), while everything in the game still moves one equal step per scene. Timing the pictures by the arrivals gives pauses and jumps, so:
//  - emulated frames, not arrival times, are the clock (how long a frame took to emulate does not matter);
//  - the scenes lie on an even grid that follows the median lateness of the last ones;
//  - the shown moment runs evenly along that grid. When a scene is one frame late the motion goes on instead of stopping.
// Delay: the scene before the newest one is shown when the newest one is due, the least that needs no guessing.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include "shared/FramePacket.h"
namespace duo {
class ScenePacer {
public:
    static constexpr double kFrame = 1 / 59.8260982880808, kOver = 0.5;
    void reset() { q.clear(); iv.clear(); have = false; run = 0; }
    bool ready() const { return q.size() >= 2; }
    double interval() const { return N * kFrame; }                  // s between two scenes
    const PacketPtr& newest() const { return q.back().p; }
    void frame(double now) {                                        // an emulated frame is ready
        ++n; const double o = now - double(n) * kFrame; if (!clock || std::fabs(o - base) > 0.06) base = o; else base += 0.06 * (o - base); clock = true;
    }
    void scene(const PacketPtr& p) {                                // and it brought a new scene; call after frame()
        if (!q.empty()) {
            const int d = int(n - q.back().at); iv.push_back(d); if (iv.size() > 8) iv.pop_front(); const size_t m = iv.size();
            if (m >= 3 && iv[m - 1] == iv[m - 2] && iv[m - 2] == iv[m - 3]) { if (std::fabs(d - N) > 0.3) { iv.erase(iv.begin(), iv.end() - 3); run = 2; } N = std::clamp(double(d), 1.0, 12.0); } // an even rate, perhaps a new one
            else if (d > 2.2 * N + 1) { run = 0; have = false; }    // a pause in the 3D, not a rate: start again from here
            else { double s = 0; int c = 0; for (int x : iv) if (x <= 2.2 * N + 1) { s += x; c++; } s /= c; const double r = std::max(1.0, std::round(s)); N = std::fabs(s - r) < 0.26 ? r : s; }
            s = shown;                                              // go on from what was seen last, also after a long wait
        }
        q.push_back({p, n}); if (q.size() > 6) q.pop_front();
        ++run; double late[5]; int c = 0; for (size_t i = q.size(); i-- > 0 && c < std::min(run, 5);) { late[c] = double(q[i].at) + double(q.size() - 1 - i) * N - double(n); c++; }
        std::sort(late, late + c); due = double(n) + late[c / 2]; ++count;
    }
    // The pair of scenes and the place t between them: 0 < t <= 1, up to 1 + kOver while a scene is late
    void at(double now, PacketPtr& a, PacketPtr& b, double& t) {
        const double f = (now - base) / kFrame, top = double(count), goal = std::min(top - 1 + (f - due) / N, top + 2);
        if (!have || std::fabs(goal - s) > 1.2 || f - asked > 15 || f < asked - 1) s = goal;
        else { const double go = (f - asked) / N; s = std::min(s + go * (1 + std::clamp((goal - s - go) * 1.5, -0.08, 0.08)), top + 2); }
        s = std::max(s, top - double(q.size()) + 1 + 1e-6); have = true; asked = f;
        const double over = std::min(kOver, 1.1 / N); double x = s; /* one frame late */ if (const double o = s - top; o > 0) x = top + (N > 6 || q.size() < 4 ? 0 : o < over ? o : std::max(0.0, over - 0.4 * (o - over))); // nothing comes any more: back to the last scene
        const double k = std::clamp(std::ceil(x) - 1, top - double(q.size()) + 1, top - 1); t = std::max(1e-3, x - k);
        const size_t i = q.size() - 1 - size_t(top - k); a = q[i].p; b = q[i + 1].p; shown = x;
    }
    double age(double now) const { return std::max(0.0, ((now - base) / kFrame - due - (shown - double(count)) * N) * kFrame); } // s since the console had the shown moment ready
    double sinceScene(double now) const { return ((now - base) / kFrame - due) * kFrame; }
private:
    struct Item { PacketPtr p; uint64_t at; }; std::deque<Item> q; std::deque<int> iv;
    uint64_t n = 0, count = 0; double base = 0, N = 3, due = 0, s = 0, asked = 0, shown = 0; bool clock = false, have = false; int run = 0; // scenes since the last pause
};
}
