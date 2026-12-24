// LINK: core shared
// Layer formula and wide BOX_TEST on real gameplay. usage: test_town <rom copy> <state.mln...>
#include <cstdio>
#include <fstream>
#include <iterator>
#include "core/EmuSession.h"
using namespace duo;
int main(int c, char** v) {
    int bad = 0; if (c < 3) return 2;
    for (int a = 2; a < c; a++) { double polys[2]{}, un = 0; int n3 = 0; double ms = 0;
        for (int wide = 0; wide < 2; wide++) {
            EmuSession e; e.setPersistSaves(false); e.setRtc(2006, 6, 15, 10, 0, 0); e.setWideCull(wide); std::string err; if (!e.load(v[1], "", nullptr, &err)) return 1;
            std::ifstream f(v[a], std::ios::binary); std::vector<char> b((std::istreambuf_iterator<char>(f)), {}); if (!e.loadState((uint8_t*)b.data(), b.size(), &err)) { printf("%s: %s\n", v[a], err.c_str()); return 1; }
            int k = 0; for (int i = 0; i < 400; i++) { InputFrame in; if ((i / 50) % 2) in.keys &= ~(1u << (4 + (i / 100) % 4)); auto p = e.runFrame(in); ms += p->emuMs; for (auto* s : {&p->top, &p->bottom}) if (s->has3D && p->scene) {
                n3++; k++; polys[wide] += p->scene->polygons.size(); int u = 0; for (int q = 0; q < 49152; q++) { double w = (s->above[q] >> 24) / 255.0; bool ok = true; for (int h = 0; h < 24; h += 8) { double A = (s->above[q] >> h) & 255, F = (s->final[q] >> h) & 255; if (F < A - 6 || F > A + w * 255 + 6) ok = false; } u += !ok; } un = std::max(un, u / 49152.0); } }
            if (k) polys[wide] /= k; }
        printf("%s: 3D frames %d, mean polygons normal %.0f wide %.0f, layer formula misses %.5f, %.2f ms/frame\n", v[a], n3, polys[0], polys[1], un, ms / 800); bad += un > 0.002; }
    printf("%s\n", bad ? "FAILED" : "PASS"); return bad;
}
