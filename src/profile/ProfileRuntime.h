// Immutable per-game profile snapshot. Built by ProfileManager, consumed on any thread by core, scene, fx, render, replay, layout.
// Hold it as std::shared_ptr<const ProfileRuntime>; a null pointer (or enabled==false) means "standard behaviour".
#pragma once
#include "../shared/RenderScene.h"
#include "TexHash.h"
#include <atomic>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
namespace duo {
struct LetterLine;

enum TexTag : uint32_t { TT_None=0, TT_Foliage=1, TT_Terrain=2, TT_UI=4, TT_Sky=8, TT_Character=16, TT_Water=32, TT_Shadow=64 /*blob shadow quad*/,
                         TT_Font=128, TT_Icon=256, TT_Star=512, TT_Building=1024, TT_Item=2048 };

struct TextureRule {
    int      filter = -1;            // -1 = use gfx_texfilter, else 0..4 (same meaning)
    int      scale = -1;             // -1 = use gfx_texscale
    bool     exclude = false;        // leave this texture completely untouched
    uint32_t tags = 0;               // TexTag
    bool     noShadowCast = false, noRim = false, noAO = false;
    TexPtr   replacement;            // when set: use these (hi-res) texels instead of upscaling. UVs stay 0..1, size may be any multiple
    std::string name;                // source texture name when known (from the ROM's NSBTX/NSBMD), for debugging
};

struct ModelRule { int smoothing = -1; /* -1 = Settings, 0 = never smooth, 1 = normal, 2 = strong */ float amount = -1; /* -1 = gfx_smooth_amount */ int subdiv = -1; };

enum class BillboardMode { Auto, Off /*keep the flat original*/, Solid /*inflate artwork to a solid model*/, Revolve /*round objects*/, Cross /*several crossed cards*/ };
// (scene/Replacement.h owns `enum class BillboardRule`: Auto->Auto, Off->Never, Solid->Relief, Revolve->Revolve)
struct BillboardPref { BillboardMode mode = BillboardMode::Auto; float depth = 0.35f; /* thickness relative to width */ };

// Replacement mesh. LOCAL SPACE: x,z in about [-0.5,0.5], y in [0,1] up, ground contact centre = origin.
// Placement: take the bounding box of the object's polygons that use one of `sourceTextures` (tree: the foliage):
//   origin = the model's own origin in x,z (box centre when that is not under the box) at the box bottom, y axis = object's up axis, scale = (box width, box height, box width) * `scale`. Parts may leave the unit
//   box (a trunk reaches below y=0). Drop polygons of the same object that use `alsoHide` textures (the original trunk).
// `parts` share the vertex/index arrays; each has its own texture (hi-res artwork from the user's ROM).
struct MeshVertex { float pos[3], normal[3], uv[2], color[4], dusk[3]={1,1,1}; }; // dusk: further factor on the colour in a dark scene (see SceneProcessor)
struct ReplacementMesh {
    struct Part { uint32_t firstIndex=0, indexCount=0; TexPtr texture; uint32_t texParam=0; bool doubleSided=true; };
    std::string id;
    std::vector<MeshVertex> vertices; std::vector<uint32_t> indices; std::vector<Part> parts;
    std::vector<uint64_t> sourceTextures;     // any of them triggers the replacement
    std::vector<uint64_t> alsoHide;           // other textures of the same object to drop (trunk, flat shadow...)
    float scale[3] = {1,1,1};
    bool  keepTrunk = false;                  // true: only the canopy is replaced, polygons with other textures stay
};
using MeshPtr = std::shared_ptr<const ReplacementMesh>;

// ---- Hi-res 2D (fonts, icons) -----------------------------------------------------------------------------------
struct HiSprite { float x=0,y=0,w=0,h=0;      // DS pixels on the screen that was processed (sub-pixel allowed)
    float u0=0,v0=0,u1=0,v1=0;                // normalised atlas coordinates
    float color[4]={1,1,1,1};                 // multiply (glyphs: atlas is white + coverage alpha, straight alpha)
    bool  glyph=false;
    TexPtr tex;                               // null = ProfileRuntime::atlas; otherwise sample this image (icons), uv relative to it
};
// The renderer sets this once it draws HiSprite::tex. Until then overlay() reports no icons, so they are never erased without a replacement.
inline std::atomic<bool> gOverlaySpriteTextures{false};
struct Overlay2D {
    bool changed=false;                       // false => nothing found, use the screen's own images
    std::vector<uint32_t> above;              // 256*192 cleaned `above` (or cleaned `final` when !has3D) with the low-res glyphs/icons removed
    std::vector<HiSprite> sprites;            // draw over the (filtered) cleaned layer, in order
    int glyphs=0, icons=0;
};
struct AtlasImage { int w=0,h=0; std::vector<uint32_t> rgba; }; // straight alpha, R low byte, linear filtering is expected

class MeshLibrary; // PackBuilder.cpp
class HiresText;   // glyph/icon matcher (HiresText.h)

// ---- Unified display: detail of the other screen composed into the main one ------------------------------------
struct ComposeRule {
    std::string id;                           // "stars"
    std::string source = "other2d";           // "other2d": taken from the other screen's 2D image, "texture": from textures by hash
    float srcRect[4] = {0,0,256,192};         // region of the other screen (DS px)
    float dstRect[4] = {0,0,1,0.45f};         // region of the main picture (0..1), drawn only where the 3D scene shows sky/background
    float threshold = 0.10f;                  // how much brighter than the local background a detail must be
    float gain = 1.0f;
    bool  nightOnly = true;
    std::vector<uint64_t> textures;
};
struct ComposeLayer { bool any=false; int w=0,h=0; std::vector<uint32_t> rgba; // straight alpha detail image (background removed)
    float dstRect[4]={0,0,1,1}; bool skyOnly=true; };

struct ControlBinding { std::string pad, action, label; };  // pad: "a","b","leftstick",...  action: DS key "A","B",..., "dpad","stylus"

struct ProfileRuntime {
    std::string id, name, author, summary, gameCode; int revision=0;
    bool enabled=true; bool specific=false;    // specific=false: the generic default profile
    std::vector<std::string> features;
    std::map<std::string,std::string> settings; // Settings.h key -> value (text, bools "true"/"false")
    std::vector<ControlBinding> controls;
    CameraParams camera; float camZoomMin=0.6f, camZoomMax=2.0f, camPitchMin=-40, camPitchMax=40, camYawMin=-60, camYawMax=60; // limits that do not reveal void
    std::vector<std::array<uint32_t,2>> arCodes;
    float widescreenMax = 21.f/9.f;

    std::unordered_map<uint64_t,TextureRule> textures;
    std::unordered_map<uint64_t,ModelRule>   modelsByTexture;   // model rules resolved to the textures the model uses
    ModelRule defaultModel;
    std::unordered_map<uint64_t,BillboardPref> billboards; BillboardPref defaultBillboard;
    std::shared_ptr<const MeshLibrary> meshes;                  // source texture hash -> replacement, use mesh()
    std::vector<ComposeRule> compose;
    bool skyAbove = false;                                      // compose source "sky": the upper screen can show the sky right above the 3D scene of the lower one
    std::shared_ptr<const HiresText> text; bool autoText=false; /* text holds fonts found in the game, not ones a profile lists: only for gfx_auto_font */ std::shared_ptr<const AtlasImage> atlas; // atlas is null when the pack has no font/icons

    // Lookups; all are safe on any thread and cheap. nullptr / default when there is no rule.
    const TextureRule*  texture(uint64_t hash) const { if(!enabled) return nullptr; auto i=textures.find(hash); return i==textures.end()?nullptr:&i->second; }
    uint32_t            tags(uint64_t hash) const { auto r=texture(hash); return r?r->tags:0; }
    // Models are generated on first use on a helper thread (nullptr until ready, typically 1-3 frames); pointers stay valid for the runtime's life.
    const ReplacementMesh* mesh(uint64_t hash) const;
    ModelRule           model(uint64_t texHash) const { if(!enabled) return {}; auto i=modelsByTexture.find(texHash); return i==modelsByTexture.end()?defaultModel:i->second; }
    BillboardPref       billboard(uint64_t texHash) const { if(!enabled) return {}; auto i=billboards.find(texHash); return i==billboards.end()?defaultBillboard:i->second; }
    // Hi-res replacement texels for a texture (font pages in 3D textures, icons). nullptr = none. Glyph re-rendering is cached per hash.
    TexPtr replaceTexture(const CapTexture&) const;
    // Finds text and icons on a 2D screen. ~0.3 ms when nothing changed (cached by content).
    std::shared_ptr<const Overlay2D> overlay(const CapScreen&, bool text, bool icons, std::vector<LetterLine>* writing=nullptr) const; // writing: see HiresText::process
    // Detail of the other screen to blend in the sky of the main one (disp_compose).
    ComposeLayer composeLayer(const CapScreen& other) const;
    // Joined screens (disp_join): is the upper screen the sky above the lower one in this frame? A map, a menu or a title says no.
    bool showsSkyAbove(const FramePacket&) const;
    // Automatic second screen (disp_pip_auto): 1 = the upper screen is that plain sky, 0 = it has something else to show, -1 = it says nothing (off, or one colour during a fade).
    int plainSky(const FramePacket&) const;
    // The upper screen continued to both sides: 768x192, the original in the middle 256 columns. Small stars repeat, large things (moon, clouds) do not.
    static std::vector<uint32_t> wideSky(const CapScreen& upper);
};
using ProfilePtr = std::shared_ptr<const ProfileRuntime>;
}
