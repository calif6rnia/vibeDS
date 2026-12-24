#include "ReplayRecorder.h"
#include <QBuffer>
#include "NDS.h"
namespace duo {
QImage ReplayRecorder::picture(const PacketPtr& p, bool* bottom) {
    if (!p) return {};
    bool b = p->bottom.has3D || !p->top.has3D; if (bottom) *bottom = b;
    const CapScreen& s = b ? p->bottom : p->top;
    return QImage(reinterpret_cast<const uchar*>(s.final.data()), 256, 192, 256 * 4, QImage::Format_RGBA8888).convertToFormat(QImage::Format_RGB888);
}
QByteArray ReplayRecorder::png(const QImage& i) { QByteArray b; QBuffer f(&b); f.open(QIODevice::WriteOnly); if (!i.isNull()) i.save(&f, "PNG"); return b; }

void replaySync(EmuSession& emu, int n) { if (n > 0 && n % ReplayClip::kSyncInterval == 0 && emu.nds() && emu.nds()->IsJITEnabled()) emu.nds()->JIT.Reset(); }
bool replaySave(EmuSession& emu, std::vector<uint8_t>& out) { return emu.saveState(out) && !out.empty(); }
bool replayLoad(EmuSession& emu, const std::vector<uint8_t>& s, int n, std::string* err) { if (!emu.loadState(s.data(), s.size(), err)) return false; emu.setFrameIndex(uint64_t(n)); return true; }
static std::vector<std::array<uint32_t, 2>> activeCodes(EmuSession& emu) {      // everything the Action Replay engine applies each frame
    std::vector<std::array<uint32_t, 2>> r; if (auto* n = emu.nds()) for (auto& c : n->AREngine.Cheats) if (c.Enabled) for (size_t i = 0; i + 1 < c.Code.size(); i += 2) r.push_back({c.Code[i], c.Code[i + 1]});
    return r;
}
void ReplayRecorder::beforeFrame(EmuSession& emu, const InputFrame& in) {
    std::lock_guard l(m_mutex);
    if (m_done || m_stop) return;
    if (!m_begun) {
        if (!replaySave(emu, m_clip.state) || m_clip.state.empty()) { m_error = "The starting state could not be saved."; m_stop = true; return; }
        m_clip.save = emu.saveMemory(); auto r = emu.rtcStart(); auto z = [&](int i, int w) { return QString::number(r[size_t(i)]).rightJustified(w, '0'); };
        m_clip.rtcStart = z(0, 4) + '-' + z(1, 2) + '-' + z(2, 2) + 'T' + z(3, 2) + ':' + z(4, 2) + ':' + z(5, 2);
        auto i = emu.info(); m_clip.gameCode = QString::fromStdString(i.gameCode); m_clip.gameTitle = QString::fromStdString(i.title); m_clip.fps = ReplayClip::kDsFps;
        m_clip.flags.patches = activeCodes(emu); m_clip.flags.wideCull = emu.wideCull(); if (emu.nds()) m_clip.flags.jit = emu.nds()->IsJITEnabled();   // what is really running
        m_generation = emu.generation(); m_firstFrame = emu.frameIndex(); m_begun = true;
    } else {
        // Reset, state load, changed cheats: what follows is not a continuation of the recording
        if (emu.generation() != m_generation || emu.frameIndex() != m_firstFrame + m_clip.inputs.size() || activeCodes(emu) != m_clip.flags.patches || emu.wideCull() != m_clip.flags.wideCull) { m_stop = true; return; }
        completed(emu); replaySync(emu, int(m_clip.inputs.size()));
    }
    m_clip.inputs.push_back(in); m_frames = int(m_clip.inputs.size());
}
void ReplayRecorder::completed(EmuSession& emu) {          // all frames in m_clip.inputs have been emulated
    size_t n = m_clip.inputs.size(); if (n == 0) return;
    if (n % ReplayClip::kHashInterval == 0 && m_clip.hashes.size() < n / ReplayClip::kHashInterval) m_clip.hashes.push_back(emu.stateHash());
    PacketPtr p; if ((n == 1 || n % size_t(m_thumbEvery) == 0) && (p = emu.lastPacket())) {
        m_thumbs.push_back(picture(p, &m_clip.bottomIsMain));
        if (m_thumbs.size() >= 64) { std::vector<QImage> k; for (size_t i = 0; i < m_thumbs.size(); i += 2) k.push_back(m_thumbs[i]); m_thumbs.swap(k); m_thumbEvery *= 2; }
    }
}
void ReplayRecorder::endOnEmu(EmuSession& emu) {
    std::lock_guard l(m_mutex);
    if (m_begun && !m_done && !m_stop && emu.generation() == m_generation && emu.frameIndex() == m_firstFrame + m_clip.inputs.size()) completed(emu);
    m_done = true;
}
bool ReplayRecorder::finish(ReplayClip& out, QString* err) {
    std::lock_guard l(m_mutex); m_done = true;
    m_clip.frameCount = int(m_clip.inputs.size());
    if (m_clip.frameCount == 0) { if (err) *err = m_error.isEmpty() ? QString("Nothing was recorded.") : m_error; return false; }
    if (!m_thumbs.empty()) m_clip.thumbnail = png(m_thumbs[m_thumbs.size() / 2]);
    out = std::move(m_clip); return true;
}
}
