// Duolume shared contract: immutable per-frame data handed from the emulation thread to everything else.
// OWNER: Lead. Do not edit without telling the lead (append-only changes are fine if you announce them).
#pragma once
#include <cstdint>
#include <memory>
#include <vector>
#include <array>
#include <string>
namespace duo {
// ---- Textures -------------------------------------------------------------------------------------------------
struct CapTexture {            // decoded DS texture, immutable once published, shared between packets
    uint64_t hash = 0;         // content hash of decoded texels + size (stable across runs => usable in profiles)
    int w = 0, h = 0;
    std::vector<uint32_t> rgba;// R in low byte, A in high byte (8-bit per channel), straight alpha
    bool hasAlpha = false;     // any texel a<255
    bool translucent = false;  // any texel 0<a<255 (A3I5/A5I3)
    std::string tag;           // optional
};
using TexPtr = std::shared_ptr<const CapTexture>;
// ---- 3D scene (captured BEFORE hardware culling/clipping, in model space) ------------------------------------
struct CapMatrix { int32_t pos[16]; int32_t proj[16]; int32_t vec[16]; }; // 20.12 fixed, DS row-vector order: v' = v * M, M[12..14]=translation
struct CapVertex {
    int16_t pos[3];            // 4.12 model space
    int16_t normal[3];         // last NORMAL command (1.9 fixed: 512==1.0), valid if CapPolygon.lit
    uint8_t color[3];          // 5-bit per channel, after DS lighting
    int16_t uv[2];             // 12.4 texel units, final (after texture matrix)
    uint16_t matrix;           // index in CapScene::matrices (PER VERTEX: strips can switch matrices)
};
struct CapPolygon {
    uint32_t firstVertex;      // index in CapScene::vertices; vertices of a polygon are consecutive, perimeter order
    uint8_t  count;            // 3 or 4
    uint8_t  mode;             // DS primitive type 0 tri,1 quad,2 tristrip,3 quadstrip
    bool     lit;              // a NORMAL command was used within this BEGIN_VTXS
    bool     hwAccepted;       // hardware kept it (not culled/clipped away in the original 4:3 view)
    uint32_t group;            // BEGIN_VTXS ordinal within the scene
    uint32_t attr;             // POLYGON_ATTR (alpha 16-20, id 24-29, mode 4-5, cull 6-7, fog 15, depth-equal 14, ztrans 11)
    uint32_t texParam, texPalette;
    int32_t  texture;          // index in CapScene::textures or -1
    int16_t  viewport[4];      // x0,y0(top-origin),w,h in DS pixels
};
struct CapScene {
    uint64_t sceneId = 0;      // increments for every new geometry flush (SWAP_BUFFERS); same id => identical 3D
    std::vector<CapMatrix>  matrices;
    std::vector<CapVertex>  vertices;
    std::vector<CapPolygon> polygons;    // submission order
    std::vector<TexPtr>     textures;
    uint32_t dispCnt = 0;      // DISP3DCNT (bit1 highlight, 2 alphatest,3 blend,4 AA,5 edge,6 fog alpha only,7 fog,8-11 shift,14 clear bitmap)
    uint32_t swapFlags = 0;    // bit0 manual translucent sort, bit1 W-buffer
    uint8_t  alphaRef = 0;
    uint16_t toon[32]{}, edge[8]{};
    uint32_t fogColor = 0, fogOffset = 0; uint8_t fogDensity[32]{};
    uint32_t clearAttr1 = 0, clearAttr2 = 0; // clear color/alpha/id/fog, clear depth
    std::vector<uint32_t> rearColor;         // rear bitmap (dispCnt bit14), else empty: 256x256 RGBA8, unscrolled; offset = clearAttr2 bits 16-23 x, 24-31 y
    std::vector<uint16_t> rearDepth;         // 256x256: bits 0-14 depth, 15 fog
    int      lightCount = 0;  float lightDir[4][3]{}; // DS light dirs, view space, normalised
};
// ---- 2D engines ------------------------------------------------------------------------------------------------
// Physical screen output. When has3D, hi-res composite per pixel is:
//   rgb = above.rgb + (above.a/255) * ( scene.rgb*scene.a + below.rgb*(1-scene.a) )
// above.rgb is PREMULTIPLIED; above.a is the REMAINING WEIGHT of the 3D+below stack (255 = nothing on top).
struct CapScreen {
    bool has3D = false;                       // this screen shows the live 3D layer
    bool enabled = true;
    bool bitmapDisplay = false;               // VRAM/FIFO display (dual-3D games use this for the captured screen)
    int  scrollX = 0;                         // 3D layer X scroll in DS px
    std::array<uint32_t, 256*192> final{};    // pixel-accurate standard picture, RGBA8 (R low byte), a=255
    std::array<uint32_t, 256*192> above{};
    std::array<uint32_t, 256*192> below{};
};
struct FramePacket {
    uint64_t frame = 0;                       // emulated frame index since boot / since replay start
    uint64_t generation = 0;                  // bumps on reset/state load/seek => drop temporal history
    std::shared_ptr<const CapScene> scene;    // latest 3D scene (may repeat with same sceneId on 30 fps games)
    CapScreen top, bottom;                    // physical screens
    std::vector<int16_t> audio;               // interleaved stereo produced during this frame (native rate, see SessionInfo)
    uint32_t keys = 0xFFF; bool touching=false; uint8_t touchX=0,touchY=0; // input used for this frame
    double   emuMs = 0;                       // time spent emulating
    std::shared_ptr<const CapScene> next;     // already finished scene that the console shows one frame later (live play only, not stored); null = none yet
};
using PacketPtr = std::shared_ptr<const FramePacket>;
}
