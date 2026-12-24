// LINK: core shared
// Where do captured polygons lie relative to the 4:3 frustum? usage: tool_cull <rom copy> <state.mln> [frames] [ar patch pairs hex...]
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include "core/EmuSession.h"
using namespace duo;
int main(int c, char** v) {
    if (c < 3) return 2;
    EmuSession e; e.setPersistSaves(false); e.setRtc(2006, 6, 15, 10, 0, 0); std::string err; if (!e.load(v[1], "", nullptr, &err)) return 1;
    std::ifstream f(v[2], std::ios::binary); std::vector<char> b((std::istreambuf_iterator<char>(f)), {}); if (!e.loadState((uint8_t*)b.data(), b.size(), &err)) return 1;
    int N = c > 3 ? atoi(v[3]) : 400; std::vector<std::array<uint32_t, 2>> pt; for (int i = 4; i + 1 < c; i += 2) pt.push_back({(uint32_t)strtoul(v[i], 0, 16), (uint32_t)strtoul(v[i + 1], 0, 16)}); e.setPatches(pt);
    uint64_t last = 0; long scenes = 0, tot = 0, in = 0, l1 = 0, l133 = 0, l2 = 0, far = 0, behind = 0, vert = 0; double maxx = 0; long hist[12]{};
    for (int i = 0; i < N; i++) {
        InputFrame k; if ((i / 40) % 2) k.keys &= ~(1u << (4 + (i / 80) % 4)); auto p = e.runFrame(k); if (!p->scene || p->scene->sceneId == last) continue; last = p->scene->sceneId; scenes++;
        auto& s = *p->scene; std::vector<std::array<double, 16>> clip(s.matrices.size());
        for (size_t m = 0; m < clip.size(); m++) for (int r = 0; r < 4; r++) for (int q = 0; q < 4; q++) { double a = 0; for (int t = 0; t < 4; t++) a += s.matrices[m].pos[r * 4 + t] / 4096.0 * (s.matrices[m].proj[t * 4 + q] / 4096.0); clip[m][r * 4 + q] = a; }
        for (auto& g : s.polygons) { double mn = 1e9, mny = 1e9; bool beh = false; double sg = 0;
            for (int n = 0; n < g.count; n++) { auto& vx = s.vertices[g.firstVertex + n]; auto& M = clip[vx.matrix]; double P[4]; for (int q = 0; q < 4; q++) P[q] = vx.pos[0] / 4096.0 * M[q] + vx.pos[1] / 4096.0 * M[4 + q] + vx.pos[2] / 4096.0 * M[8 + q] + M[12 + q];
                if (P[3] <= 0.001) { beh = true; continue; } double x = P[0] / P[3], y = P[1] / P[3]; mn = std::min(mn, std::abs(x)); mny = std::min(mny, std::abs(y)); }
            tot++; if (beh) { behind++; continue; } if (mny > 1) vert++; maxx = std::max(maxx, mn); hist[std::min(11, int(mn * 4))]++; if (mn <= 1) in++; else if (mn <= 1.334) l133++; else if (mn <= 2) l2++; else far++; }
    }
    printf("%s scenes %ld polys/scene %.0f | inside |x|<=w %.1f, 1..1.33 (16:9 band) %.1f, 1.33..2 %.1f, >2 %.1f, crossing w<=0 %.1f, all |y|>w %.1f, max |x|/w %.2f\n histogram of min|x|/w in 0.25 steps:", v[2], scenes, (double)tot / scenes, (double)in / scenes, (double)l133 / scenes, (double)l2 / scenes, (double)far / scenes, (double)behind / scenes, (double)vert / scenes, maxx);
    for (long h : hist) printf(" %.0f", (double)h / scenes); printf("\n");
}
