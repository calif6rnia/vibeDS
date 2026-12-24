// Optional ray tracing (Settings::gfx_rt): the triangles of the game traced in compute shaders on the shader cores of the graphics card.
// 1 sun shadows, 2 + occlusion with one bounce of light, 3 + reflections on water and room floors. Not hardware ray tracing. OWNER: fx.
#pragma once
#include "shared/RenderScene.h"
#include <atomic>
#include <memory>
#include <string>
namespace duo {
class RayTracer {
public:
    RayTracer(); ~RayTracer(); RayTracer(const RayTracer&)=delete; RayTracer& operator=(const RayTracer&)=delete; // context current
    struct View { unsigned lin=0,nrm=0,color=0,motion=0,attr=0; int w=0,h=0; Mat4 proj,iproj,toScene; Vec3 sun,up,sky,gain; float unit=1,radius=1,inside=0; int level=0; }; // sun and up in the space of proj; textures of PostPipeline
    bool begin(const RenderScene&,float unit,int level);              // starts building the tree on another thread; the scene must stay as it is until light() or end()
    bool light(const View&,unsigned ao,unsigned sh,int w,int h);      // writes sh (R16F, w x h) and from level 2 ao (RGBA16F); false = nothing written
    unsigned reflect(const View&,unsigned lit);                       // lit picture with reflections, or lit itself
    void end(); void reset(); void idle();                            // reset: forget the history; idle: switched off, give the video memory back
    std::string error() const;
    struct Stats { std::atomic<double> ms,traceMs,buildMs,waitMs,memMB; std::atomic<int> level,div,triangles,source,frames,stepDowns,rebuilds,dispatches; }; static inline Stats stats; static inline std::atomic<int> minDiv{2}; // 2 = at most half resolution, 4 = stay at a quarter (measuring)
private:
    struct Impl; std::unique_ptr<Impl> d;
};
}
