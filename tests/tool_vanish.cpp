// LINK: core shared
// Logs where matrix-sized objects appear/disappear between consecutive scenes while walking: reveals game-side culling.
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include "core/EmuSession.h"
using namespace duo;
struct U { uint64_t key; double x, y, z, x0, x1, y0, y1; int n; bool hw; uint64_t tex; double p0 = 1; };
int main(int c, char** v) {
    if (c < 4) return 2;
    EmuSession e; e.setPersistSaves(false); e.setRtc(2006, 6, 15, 10, 0, 0); std::string err; if (!e.load(v[1], "", nullptr, &err)) return 1;
    std::ifstream f(v[2], std::ios::binary); std::vector<char> b((std::istreambuf_iterator<char>(f)), {}); if (!e.loadState((uint8_t*)b.data(), b.size(), &err)) return 1;
    std::vector<std::array<uint32_t, 2>> pt; for (int i = 5; i + 1 < c; i += 2) pt.push_back({(uint32_t)strtoul(v[i], 0, 16), (uint32_t)strtoul(v[i + 1], 0, 16)}); e.setPatches(pt);
    int N = atoi(v[3]); bool verbose = c > 4 && atoi(v[4]); uint64_t last = 0; std::vector<U> prev; std::map<int, int> vx, vy; int ev = 0; double units = 0, side = 0; int sc = 0;
    for (int i = 0; i < N; i++) {
        InputFrame k; int d = (i / 240) % 4; k.keys &= ~(1u << (d == 0 ? 4 : d == 1 ? 7 : d == 2 ? 5 : 6)); auto p = e.runFrame(k); if (!p->scene || p->scene->sceneId == last) continue; last = p->scene->sceneId;
        auto& s = *p->scene; std::map<int, U> m;
        for (auto& g : s.polygons) { int mi = s.vertices[g.firstVertex].matrix; auto& M = s.matrices[mi]; auto it = m.find(mi); if (it == m.end()) it = m.emplace(mi, U{1469598103934665603ull, 0, 0, 0, 1e9, -1e9, 1e9, -1e9, 0, false, 0}).first; auto& u = it->second;
            uint64_t h = g.texture >= 0 ? s.textures[g.texture]->hash : 1; u.key += h * 0x9E3779B97F4A7C15ull; u.tex = h; u.n++; u.hw |= g.hwAccepted;
            for (int n = 0; n < g.count; n++) { auto& q = s.vertices[g.firstVertex + n]; auto& R = s.matrices[q.matrix]; double V[4], P[4]; for (int a = 0; a < 4; a++) V[a] = (q.pos[0] * (double)R.pos[a] + q.pos[1] * (double)R.pos[4 + a] + q.pos[2] * (double)R.pos[8 + a]) / 16777216. + R.pos[12 + a] / 4096.; for (int a = 0; a < 4; a++) { P[a] = 0; for (int t = 0; t < 4; t++) P[a] += V[t] * R.proj[t * 4 + a] / 4096.; }
                if (P[3] > 0.01) { double x = P[0] / P[3], y = P[1] / P[3]; u.x0 = std::min(u.x0, x); u.x1 = std::max(u.x1, x); u.y0 = std::min(u.y0, y); u.y1 = std::max(u.y1, y); u.z = P[3]; u.p0 = R.proj[0] / 4096.; } } }
        std::vector<U> cur; for (auto& [a, u] : m) if (u.n >= 2 && u.x1 >= u.x0) { u.x = (u.x0 + u.x1) / 2; u.y = (u.y0 + u.y1) / 2; cur.push_back(u); units++; if (u.x0 > 1 || u.x1 < -1) side++; }
        sc++;
        auto gone = [&](const std::vector<U>& A, const std::vector<U>& B, const char* w) { for (auto& a : A) { bool ok = false; for (auto& q : B) if ((q.key == a.key && std::abs(q.x - a.x) < 0.5 && std::abs(q.y - a.y) < 0.5) || (q.n == a.n && std::abs(q.x0 - a.x0) + std::abs(q.x1 - a.x1) + std::abs(q.y0 - a.y0) + std::abs(q.y1 - a.y1) < 0.25 + 0.1 * (a.x1 - a.x0)) /* texture animation */) { ok = true; break; } if (!ok) { ev++; double edge = a.x > 0 ? a.x0 : -a.x1, ey = a.y > 0 ? a.y0 : -a.y1; if (ey < 0.9) vx[int(std::floor(edge * 8))]++; else vy[int(std::floor(ey * 8))]++;
            if (verbose && ey < 0.9) printf("%s scene %d n %d edge|x| %.2f x[%.2f %.2f] y[%.2f %.2f] w %.1f VIEWX %.1f..%.1f tex %016llx\n", w, sc, a.n, edge, a.x0, a.x1, a.y0, a.y1, a.z, a.x0 * a.z / a.p0, a.x1 * a.z / a.p0, (unsigned long long)a.tex); } } };
        if (!prev.empty()) { gone(prev, cur, "vanish"); gone(cur, prev, "appear"); } prev = cur;
    }
    int band = 0; for (auto& [a, n] : vx) if (a >= 7 && a <= 10) band += n;
    printf("EVENTS IN 0.875..1.375: %d\nscenes %d objects/scene %.1f, fully beyond the 4:3 sides %.1f, events %d\n side events by inner edge |x|/w (0.125 bins):", band, sc, units / sc, side / sc, ev); for (auto& [a, n] : vx) printf(" %.2f:%d", a / 8., n); printf("\n vertical events by inner edge |y|/w:"); for (auto& [a, n] : vy) printf(" %.2f:%d", a / 8., n); printf("\n");
}
