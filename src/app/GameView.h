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
    std::function<void(PacketPtr&,PacketPtr&,double&)> packets;
    std::function<Settings()> settings;
    std::function<std::shared_ptr<const ProfileRuntime>()> profile;
    std::function<CameraParams()> camera;
    static ViewSources& get();
};
struct ViewStats { struct ViewSample{ double ms; float phase; uint64_t frame; CameraParams cam; }; std::mutex traceLock; std::vector<ViewSample> trace; std::atomic<bool> tracing{false}; // tests: what each shown frame was drawn with
    static constexpr int kFrames=2048; std::atomic<float> frameMs[kFrames]{}; std::atomic<uint32_t> frames{0}; // interval between shown frames, ring
    std::atomic<double> buildMs{0},submitMs{0},postMs{0}; std::mutex textMx; std::string shaderError; // guarded by textMx
    std::atomic<double> gpuMs{0}, cpuMs{0}, presentFps{0}, phase{0}; std::atomic<int> draws{0}, texPending{0}, sceneW{0}, sceneH{0}, tracked{0}, interpolated{0}, objects{0}; std::atomic<double> trackShare{0}, steadyShare{0}, trackMin{1}, trackSum{0}, steadySum{0}; std::atomic<uint64_t> trackScenes{0}, cuts{0}, cutLerps{0}; std::atomic<uint64_t> presented{0}, newScenes{0}; static ViewStats& get(); };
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
    static Layout* defaultLayout; Layout* lay=nullptr; bool compareStandard=false,hideUi=false,preview=false,running=true; double splitCompare=0;
signals: void layoutObjectChanged(); void optionsChanged();
};
}
