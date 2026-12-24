// Observation hooks used by the patched melonDS sources. They never write emulated state (wideCull excepted, by request).
#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>
#include "shared/FramePacket.h"
namespace duo {
struct CaptureSink {
    // --- geometry (GPU3D) ---
    CapVertex tmp[4]{};                 // mirrors GPU3D::TempVertexBuffer, including strip swaps
    std::shared_ptr<CapScene> work;     // scene being submitted
    std::shared_ptr<CapScene> flushed;  // finished at the last flush; textures may still be undecoded
    bool texturesPending = false;
    bool lit = false;
    bool synced = true;                 // false after a state load, until the next complete flush
    uint32_t group = 0, accepted = 0, lightMask = 0;
    uint64_t nextSceneId = 1;
    bool wideCull = false;              // changes emulated BOX_TEST results
    int32_t lastPos[16]{}, lastProj[16]{}, lastVec[16]{};
    // --- 2D (GPU_Soft / GPU2D_Soft) ---
    CapScreen* top = nullptr;           // null => layered capture off for this frame
    CapScreen* bottom = nullptr;
    bool line3D = false;                // DrawBG_3D ran on this line
    uint32_t under[512]{};              // stack below the 3D layer
    float aboveC[256][4]{};             // premultiplied 0..63 + weight 0..1
    float belowC[256][3]{};
    void restart() {
        work = std::make_shared<CapScene>(); group = 0; accepted = 0; lightMask = 0; lit = false;
    }
};
void registerSink(const void* nds, CaptureSink*);
void unregisterSink(const void* nds);
struct SinkSlot { std::atomic<const void*> key{nullptr}; std::atomic<CaptureSink*> sink{nullptr}; };
extern SinkSlot g_sinks[8];
extern std::atomic<int> g_sinkCount;
inline CaptureSink* findSink(const void* nds) {
    if (g_sinkCount.load(std::memory_order_relaxed) == 0) return nullptr;
    for (auto& s : g_sinks) if (s.key.load(std::memory_order_acquire) == nds) return s.sink.load(std::memory_order_relaxed);
    return nullptr;
}
}
