// CapScene pair -> RenderScene: tracking, interpolation, smoothing, subdivision, billboard models. Pure CPU. OWNER: scene.
// Not thread-safe: use one instance per render context. The returned reference is valid until the next build()/reset().
//
// Conventions of the output
//  - vertices are VIEW space, floats, 1.0 == DS 1.0. projections are column-major GL style, for v'=M*v. DS clip z is -w..w like GL.
//  - triangles have consistent DS winding, culling is left to the GPU through RDraw::attr bits 6-7
//    (bit6 = render back faces, bit7 = render front faces). DS front faces are COUNTER-CLOCKWISE in y-up clip space (GL_CCW).
//    Flat quads replaced by solid models have both bits set.
//  - draws are ordered: sky, opaque, then translucent in DS order. Ortho draws keep their DS place (depth tested by the hardware).
#pragma once
#include "shared/FramePacket.h"
#include "shared/RenderScene.h"
#include "shared/Settings.h"
#include <memory>
namespace duo {
struct ProfileRuntime;
struct SceneStats { int objects=0, matched=0, interpolated=0, billboards=0, replaced=0, polys=0, trisOut=0; double ms=0;
                    float polyTracked=0; /* share of perspective polygons whose object was matched, 0..1 */
                    float polySteady=0; /* share that was matched to the same model and sits where the camera motion puts it, i.e. not swapped with a neighbour */
                    bool paired=false, cut=false; /* paired: there was a previous scene to compare with */ };
class SceneProcessor {
public:
    SceneProcessor(); ~SceneProcessor();
    SceneProcessor(const SceneProcessor&)=delete; SceneProcessor& operator=(const SceneProcessor&)=delete;
    // t in (0,1.5]: 1 = exactly cur, above 1 the motion from prev to cur goes on (cur's successor is late). prev may be null or equal to cur.
    const RenderScene& build(const PacketPtr& prev, const PacketPtr& cur, float t, const Settings&, const ProfileRuntime* = nullptr);
    void reset();                       // drop tracking and motion history (model caches stay)
    const SceneStats& stats() const;
private:
    struct Impl; std::unique_ptr<Impl> d;
};
}
