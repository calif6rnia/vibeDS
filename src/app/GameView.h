#pragma once
#include <QQuickFramebufferObject>
#include <functional>
#include <memory>
#include <mutex>
#include "../shared/FramePacket.h"
#include "../shared/RenderScene.h"
#include "../shared/Settings.h"
#include "../input/LayoutEngine.h"
namespace duo {
struct ProfileRuntime;
// Everything the render thread needs; filled in by main.cpp. All callbacks are thread-safe.
struct ViewSources {
    std::function<void(PacketPtr& prev,PacketPtr& cur,double& phase,PacketPtr& ahead)> packets; // see SessionController::latestPackets
    std::function<Settings()> settings;
    std::function<std::shared_ptr<const ProfileRuntime>()> profile;
    std::function<CameraParams()> camera;
    static ViewSources& get();
};
struct ViewStats { struct Shown{ double drawn,swapped; uint64_t frame,scene,own; float phase; uint32_t keys; }; std::vector<Shown> shown; std::atomic<bool> watching{false}; // tests: which scene every picture showed and when it was handed to Windows; guarded by traceLock
    std::atomic<double> worstMs{0}, worstPart[9]{}; // the slowest frame since restart(): parts as below, then the time before them
    struct ViewSample{ double ms; float phase; uint64_t frame; CameraParams cam; }; std::mutex traceLock; std::vector<ViewSample> trace; std::atomic<bool> tracing{false}; // tests: what each shown frame was drawn with
    static constexpr int kFrames=2048; std::atomic<float> frameMs[kFrames]{}; std::atomic<uint32_t> frames{0}; // interval between shown frames, ring
    std::atomic<float> swapMs[kFrames]{}; std::atomic<uint32_t> swaps{0}; std::atomic<double> cpuPart[8]{}, gpuPart[8]{}, packMs{0}; // time between two finished buffer swaps, ring; parts as in SceneRenderer::Output
    std::atomic<double> buildMs{0},submitMs{0},postMs{0}; std::mutex textMx; std::string shaderError; // guarded by textMx
    std::atomic<double> gpuMs{0}, cpuMs{0}, presentFps{0}, phase{0}; std::atomic<int> draws{0}, triangles{0} /* of the 3D scene, with the added detail */, texPending{0}, sceneW{0}, sceneH{0}, fullW{0}, fullH{0}, fullAuto{0} /* the same of the big view only, not of the small preview in the menu; fullAuto: its size was chosen automatically */, tracked{0}, interpolated{0}, objects{0}; std::atomic<double> trackShare{0}, steadyShare{0}, trackMin{1}, trackSum{0}, steadySum{0}; std::atomic<uint64_t> trackScenes{0}, cuts{0}, cutLerps{0}; std::atomic<uint64_t> presented{0}, newScenes{0}; static ViewStats& get(); };
class GameView : public QQuickFramebufferObject {
Q_OBJECT
    Q_PROPERTY(duo::Layout* layoutObject READ layoutObject WRITE setLayoutObject NOTIFY layoutObjectChanged)
    Q_PROPERTY(bool compareStandard MEMBER compareStandard NOTIFY optionsChanged)   // hold-to-compare
    Q_PROPERTY(bool hideUi MEMBER hideUi NOTIFY optionsChanged)
    Q_PROPERTY(double splitCompare MEMBER splitCompare NOTIFY optionsChanged)   // 0 = off; else the share of the main screen, from the left, that shows the original picture
    Q_PROPERTY(bool preview MEMBER preview NOTIFY optionsChanged)
    Q_PROPERTY(bool running MEMBER running WRITE setRunning NOTIFY optionsChanged)
public:
    explicit GameView(QQuickItem* p=nullptr);
    Renderer* createRenderer() const override;
    Layout* layoutObject() const { return lay; } void setLayoutObject(Layout*);
    void setRunning(bool r);
    static void prepareShaders(); // interface thread, once after the first picture: compiles beside everything else, so that the first game picture does not have to
    static void swapped();   // render thread, after every buffer swap: keeps the queue of finished pictures short
    static Layout* defaultLayout; Layout* lay=nullptr; bool compareStandard=false,hideUi=false,preview=false,running=true; double splitCompare=0;
signals: void layoutObjectChanged(); void optionsChanged();
};
}
