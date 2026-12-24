// Turns the sequence of emulated packets into (prev, cur, phase) for any instant, including 30/20/15 fps games. OWNER: replay.
// Time is in emulated frames: packet n covers (n-1, n]. Interpolation runs one scene interval behind, like the live view.
#pragma once
#include <algorithm>
#include "shared/FramePacket.h"
namespace duo {
// A savestate holds no finished 3D picture, so the first one or two frames after it have none. They borrow the picture of the first complete frame.
class ReplayStart {
public:
    template <class Emu, class Inputs> void prepare(Emu& emu, const Inputs& in) {      // runs a few frames: reload the state afterwards
        m_pic.reset(); m_count = 0;
        for (int i = 0; i < 8 && i < int(in.size()); i++) { PacketPtr p = emu.runFrame(in[size_t(i)], true); if (p && p->scene && (p->top.has3D || p->bottom.has3D)) { m_pic = p; m_count = i; return; } }
    }
    PacketPtr fix(const PacketPtr& p, int index) const {                                  // index = 0-based frame of the clip
        if (!p || !m_pic || index >= m_count) return p;
        auto q = std::make_shared<FramePacket>(*m_pic); q->frame = p->frame; q->generation = p->generation; q->audio = p->audio; q->keys = p->keys; q->touching = p->touching; q->touchX = p->touchX; q->touchY = p->touchY; return q;
    }
private:
    PacketPtr m_pic; int m_count = 0;
};
class PacketTimeline {
public:
    void clear() { *this = {}; }
    void push(const PacketPtr& p, int n) {
        if (!p) return;
        uint64_t id = p->scene ? p->scene->sceneId : 0;
        if (!m_cur || n != m_n + 1 || p->generation != m_cur->generation) { m_prev = p; m_start = n; m_interval = 1; }
        else if (id != m_id) {
            m_prev = m_cur;
            int gap = n - m_start; m_interval = gap <= 4 ? std::max(1, gap) : 1; m_start = n;     // a long gap is a pause in the 3D, not a frame rate
        }
        m_cur = p; m_id = id; m_n = n;
    }
    bool valid() const { return m_cur != nullptr; }
    int  n() const { return m_n; }
    void at(double t, PacketPtr& prev, PacketPtr& cur, double& phase) const {
        prev = m_prev; cur = m_cur; phase = std::clamp((t - (m_start - 1)) / m_interval, 0.0, 1.0);
        if (prev == cur) phase = 1;
    }
private:
    PacketPtr m_prev, m_cur; uint64_t m_id = 0; int m_n = -10, m_start = 0, m_interval = 1;
};
}
