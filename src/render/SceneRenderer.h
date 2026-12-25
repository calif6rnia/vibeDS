// High-resolution OpenGL 4.3 renderer for captured DS scenes. OWNER: render.
// No GL headers here on purpose (Qt's GL headers conflict with glad). GLuint == unsigned int.
#pragma once
#include <atomic>
#include <memory>
#include <string>
#include <vector>
#include <cstdint>
#include "../shared/FramePacket.h"
#include "../shared/RenderScene.h"
#include "../shared/Settings.h"
namespace duo {
struct ProfileRuntime;
class SceneRenderer {
public:
    SceneRenderer(); ~SceneRenderer();              // destroy with the same context current
    SceneRenderer(const SceneRenderer&) = delete; SceneRenderer& operator=(const SceneRenderer&) = delete;
    bool init(std::string* err);                    // loads GL, compiles shaders; idempotent
    struct Request {
        PacketPtr prev, cur; float t = 1; const Settings* s = nullptr; CameraParams cam;
        int width = 0, height = 0;                  // available output size (px) for the main screen; second screen uses secondW/H
        float aspect = 0;                           // wanted main aspect for screens with live 3D (0 = 4:3); 2D-only screens stay 4:3
        int linesAbove = 0;                         // joined screens: DS lines of the upper screen drawn above the lower one; aspect is the shape of the whole
        bool bottomIsMain = true; bool hideUi = false;
        bool mayLag=false;                          // live picture: a changed 2D layer may come a few ms late instead of holding up the picture while its letters are looked for
        PacketPtr ahead;                            // when set: its 3D scene is shown instead of the one in cur (prev -> ahead); the screens still come from cur
        const ProfileRuntime* profile = nullptr;
        int secondW = 0, secondH = 0;               // 0 = automatic (same height as main, capped)
        bool wantSecond = true;                     // false skips the second screen
        double budgetMs = 0;                        // automatic 3D resolution: time between two pictures, the scale goes down when the graphics card needs most of it. 0 = no limit (export)
    };
    struct Output {
        unsigned main = 0, second = 0;              // GL_RGBA8 textures owned by the renderer, ROW 0 = TOP of the picture (see topDown)
        int mainW = 0, mainH = 0, secondW = 0, secondH = 0;
        float mainAspect = 4.f/3.f, secondAspect = 4.f/3.f;
        int drawCalls = 0; double gpuMs = 0; int texPending = 0; // textures still shown plain while the workers upscale them
        std::string shaderError;                    // why the chosen user shader is not used, empty = fine
        bool topDown = true;                        // texture v=0 is the top edge: flip v relative to a GL framebuffer texture
        double buildMs = 0, submitMs = 0, postMs = 0; // CPU: scene build, draw submission, effects submission
        static constexpr int kParts = 8;            // build, vertex upload, draws, resolve, effects, 2D upload, composite, second screen and rest
        double cpuPart[kParts]{}, gpuPart[kParts]{}; // ms of the last frame / of the last measured frame
        int vertices = 0, triangles = 0;
        int sceneW = 0, sceneH = 0;                 // internal 3D resolution
        int objects = 0, tracked = 0, interpolated = 0; float trackedShare = 0, steadyShare = 0; bool paired = false, cut = false; // object tracking of the 3D scene (see SceneStats)
    };
    Output render(const Request&);                  // binds its own FBOs, resets the GL state it touched, restores FBO + viewport
    std::vector<uint8_t> readback(unsigned tex, int w, int h); // RGBA8, top row first
    void resetHistory();
    void setSynchronous(bool on);                   // export / tests: wait for the final upscaled textures (no pop-in)
    // Measuring only: the way it was done before, to compare in one run. 1 plain vertex upload, 2 every target multisampled, 4 unified display on this thread, 8 filter the 2D layers for every picture.
    static inline std::atomic<int> oldWay{0};
    static inline std::atomic<float> testGpuMs{0};  // tests only: added to the measured time of the graphics card, to see the automatic resolution react to a slow one
private:
    struct Impl; std::unique_ptr<Impl> d;
};
}
