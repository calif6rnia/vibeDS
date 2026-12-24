// Solid models that stand in for camera-facing pictures, and what scene/ needs from a profile. OWNER: scene.
#pragma once
#include "shared/FramePacket.h"
#include <cstdint>
#include <memory>
#include <vector>
namespace duo {
struct SolidVertex { float pos[3]; float normal[3]; float uv[2]; float color[4]={1,1,1,1}; };
// Unit model: x in -0.5..0.5 (picture width), y in 0..1 (picture bottom to top), z depth in the same scale as x. y is up, +z faces the viewer.
struct SolidMesh {
    std::vector<SolidVertex> vertices; std::vector<uint32_t> indices; // CCW outside
    TexPtr texture;                    // null = keep the texture of the replaced polygon
    bool valid() const { return !indices.empty(); }
};
using SolidMeshPtr = std::shared_ptr<const SolidMesh>;
enum class SolidStyle { Auto=0, Never=1, Revolve=2, Relief=3 };
// Builds a model from a cut-out picture. Returns null when the picture has no usable silhouette (no alpha, too small, fragmented).
SolidMeshPtr buildSolidFromPicture(const CapTexture&, SolidStyle rule=SolidStyle::Auto);
// Three upright copies of the picture turned by 60 degrees, for grass and other plants without a closed outline.
SolidMeshPtr buildCrossedCards();
}
