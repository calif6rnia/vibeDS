// Output of scene/ (CPU SceneProcessor), input of render/ and fx/. OWNER: Lead.
#pragma once
#include "FramePacket.h"
#include "Settings.h"
namespace duo {
struct Vec3{float x=0,y=0,z=0;}; struct Mat4{ float m[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1}; }; // column-major, GL convention, v'=M*v
struct RVertex {               // tightly packed, uploaded as-is
    float pos[3];              // VIEW space (after DS position matrix; DS merges model+view), 1.0 == DS 1.0
    float prev[3];             // same point in the previous rendered instant (for motion vectors)
    float normal[3];           // view space, normalised (reconstructed if the game gives none)
    float uv[2];               // normalised 0..1 of the texture (may exceed for repeat)
    float color[4];            // 0..1, a = polygon alpha
};
enum RDrawFlags : uint32_t {
    RD_Ortho=1,                // orthographic / screen-space geometry (HUD): not affected by camera, AO, shadows; centred in 4:3
    RD_Translucent=2, RD_ShadowMask=4, RD_Shadow=8, RD_Billboard=16, RD_Replaced=32, RD_NoShadowCast=64, RD_DepthEqual=128,
    RD_TransDepthWrite=256, RD_Fog=512, RD_Sky=1024, RD_Lit=2048, RD_Wireframe=4096,
    RD_Sprite=8192               // a flat cut-out that faces the camera (figures drawn as pictures): gfx_sprites chooses its filter
};
struct RDraw {
    uint32_t firstIndex=0, indexCount=0;
    TexPtr   texture;          // null = untextured
    uint32_t texParam=0;       // repeat/flip bits 16..19
    uint32_t attr=0;           // DS POLYGON_ATTR (mode bits 4-5: 0 modulate 1 decal 2 toon 3 shadow; cull 6-7; id 24-29)
    uint32_t flags=0;
    uint32_t objectId=0;       // tracked object identity, stable across frames
    int      proj=0;           // index in RenderScene::projections
    int      viewport[4]={0,0,256,192};
};
struct RenderScene {
    std::vector<RVertex> vertices; std::vector<uint32_t> indices; std::vector<RDraw> draws; // draws in DS render order (opaque then translucent)
    std::vector<Mat4> projections;        // original DS projection, column-major float
    std::shared_ptr<const CapScene> src;  // state: fog, toon, edge, clear...
    uint64_t sceneId=0, generation=0; float t=1; // t in (0,1]: interpolation phase; 1 = exact emulated scene
    int trackedObjects=0, interpolatedObjects=0; bool cut=false;
};
struct CameraParams {          // identity by default. Applied in view space around a pivot at pivotDistance in front of the camera
    float zoom=1;              // <1 widens the view without moving the camera
    float perspective=0;       // 0..1 dolly-zoom: nearby objects larger, subject size kept
    float yaw=0,pitch=0,roll=0;// degrees, orbit
    float panX=0,panY=0,dolly=0; // DS units
    float pivotDistance=0;     // 0 = auto (depth at screen centre)
    bool isIdentity() const { return zoom==1&&perspective==0&&yaw==0&&pitch==0&&roll==0&&panX==0&&panY==0&&dolly==0; }
};
}
