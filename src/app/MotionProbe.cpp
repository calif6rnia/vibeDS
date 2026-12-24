#include "MotionProbe.h"
#include "../core/ScenePacer.h"
#include "../scene/SceneProcessor.h"
#include <QFile>
#include <map>
#include <random>
namespace duo {
QVariantMap motionProbe(EmuSession& e, const QString& file, const QVariantList& keys, int part, double hz, const Settings& s, const ProfileRuntime* prof) {
    QFile f(file); if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return {{"error", "cannot write"}};
    std::vector<uint8_t> start; if (!e.saveState(start)) return {{"error", "no state"}};
    SceneProcessor sp; ScenePacer pace; std::mt19937 rng(7); uint64_t last = 0, told = 0; double show = 0; int pics = 0, scenes = 0; QByteArray out;
    struct Sum { double x = 0, y = 0, z = 0; int n = 0; uint32_t flags = 0; uint64_t tex = 0; };
    for (int i = 0; i < part * int(keys.size()); i++) {
        InputFrame in; in.keys = keys[i / part].toUInt(); const auto p = e.runFrame(in, true); if (!p || !p->scene) continue;
        const double now = i * ScenePacer::kFrame + 0.006 + double(rng() % 2000) * 1e-6; // emulating takes 6 to 8 ms
        for (; show < now; show += 1 / hz) {
            if (!pace.ready()) continue;
            PacketPtr a, b; double t = 1; pace.at(show, a, b, t); const RenderScene& R = sp.build(a, b, s.gfx_interp ? float(t) : 1.f, s, prof); pics++;
            if (b->scene->sceneId != told) { told = b->scene->sceneId; const auto& q = sp.stats(); out += "S " + QByteArray::number(qulonglong(told)) + ',' + QByteArray::number(q.objects) + ',' + QByteArray::number(q.matched) + ',' + QByteArray::number(q.polyTracked) + '\n'; }
            out += "P " + QByteArray::number(pics) + ',' + QByteArray::number(show, 'f', 6) + ',' + QByteArray::number(qulonglong(told)) + ',' + QByteArray::number(t, 'f', 5) + ',' + QByteArray::number(pace.age(show) * 1000, 'f', 2) + '\n';
            std::map<uint32_t, Sum> m;
            for (const auto& d : R.draws) {
                const float* P = R.projections[size_t(d.proj)].m; auto& o = m[d.objectId]; o.flags |= d.flags; if (d.texture) o.tex = d.texture->hash;
                for (uint32_t k = 0; k < d.indexCount; k++) { const float* w = R.vertices[R.indices[d.firstIndex + k]].pos; const double W = w[0] * P[3] + w[1] * P[7] + w[2] * P[11] + P[15]; if (W < 1e-3) continue;
                    o.x += (w[0] * P[0] + w[1] * P[4] + w[2] * P[8] + P[12]) / W; o.y += (w[0] * P[1] + w[1] * P[5] + w[2] * P[9] + P[13]) / W; o.z += W; o.n++; }
            }
            char b2[160]; for (const auto& [id, o] : m) if (o.n) { snprintf(b2, sizeof b2, "O %u,%x,%016llx,%d,%.4f,%.4f,%.3f\n", id, o.flags, (unsigned long long)o.tex, o.n, 960 + 720 * o.x / o.n, 540 - 540 * o.y / o.n, o.z / o.n); out += b2; }
            if (out.size() > 1 << 20) { f.write(out); out.clear(); }
        }
        pace.frame(now); const auto& sc = p->next ? p->next : p->scene;
        if (sc->sceneId != last) { last = sc->sceneId; scenes++; auto q = std::make_shared<FramePacket>(); q->frame = p->frame; q->generation = p->generation; q->scene = sc; pace.scene(q); }
    }
    f.write(out); std::string err; e.loadState(start.data(), start.size(), &err); return {{"pictures", pics}, {"scenes", scenes}, {"error", QString::fromStdString(err)}};
}
}
