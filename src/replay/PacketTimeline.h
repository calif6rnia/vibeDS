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
        if (!m_cur || n != m_n + 1 || p->generation != m_cur->generation) { m_prev = p; m_start = n; m_due = n; m_interval = 1; m_even = m_off = 0; }
        else if (id != m_id) {
            m_prev = m_cur;
            const int gap = n - m_start; m_start = n;
            // An even rate with a scene that comes one frame late now and then (Wild World: 3,3,4,3,2): the scenes stay on their grid, see ScenePacer.h
            const double err = n - (m_due + m_interval); const bool stay = m_even >= 2 && m_interval >= 2 && err > -0.6 && err < 1.1;
            if (stay) { m_due += m_interval; m_off = err > 0.2 ? m_off + 1 : 0; if (m_off > 3) m_due += std::min(err, 0.25); }
            else { const int i = gap <= 4 ? std::max(1, gap) : 1; m_even = i == m_interval && i > 1 ? m_even + 1 : 0; m_interval = i; m_due = n; m_off = 0; }     // a long gap is a pause in the 3D, not a frame rate
        }
        m_cur = p; m_id = id; m_n = n;
    }
    bool valid() const { return m_cur != nullptr; }
    int  n() const { return m_n; }
    void at(double t, PacketPtr& prev, PacketPtr& cur, double& phase) const {
        prev = m_prev; cur = m_cur; phase = std::clamp((t - (m_due - 1)) / m_interval, 0.0, m_even >= 2 && m_interval > 1 && t - m_start < m_interval + 1 ? 1.5 : 1.0); // above 1: the next scene is late, the motion goes on
        if (prev == cur) phase = 1;
    }
private:
    PacketPtr m_prev, m_cur; uint64_t m_id = 0; int m_n = -10, m_start = 0, m_interval = 1, m_even = 0, m_off = 0; double m_due = 0;
};
}
