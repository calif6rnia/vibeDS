// Screen-space lighting + post effects on a G-buffer. OWNER: fx. Needs a current GL 4.3 core context.
#pragma once
#include "shared/RenderScene.h"
#include "shared/Settings.h"
#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <functional>
#include <string>
#include <vector>
namespace duo {
// ---- G-buffer (all textures GL_TEXTURE_2D, single-sample/resolved, same size, bottom-left origin) --------------
//  color  RGBA8 or RGBA16F, display-referred (gamma) DS colour, alpha = 3D layer coverage (passed through untouched)
//  depth  DEPTH_COMPONENT32F (or 24): GL window depth 0..1 (glDepthRange 0,1), 1.0 = nothing drawn. No W-buffer values here:
//         it must unproject with inverse(proj).
//  normal RGBA16F: xyz = VIEW-space normal in the space of `proj` (after camera), camera looks down -Z; need not be normalised
//  motion RG16F: currentUV - previousUV (0..1 units, UV = ndc*0.5+0.5); 0 for static/HUD
//  attr   R32UI: flags below. With MSAA take sample 0, never average. Draw translucents with attr writes off, unless they
//         are HUD/ORTHO/SKY (then write it, so that they get no lighting).
// Any of normal/motion/attr may be 0: normal is then derived from depth, motion = 0, attr = AF_Geometry where depth<1.
enum GAttrFlags : uint32_t {
    AF_Geometry   = 1,     // ordinary 3D pixel: receives AO + shadows
    AF_Ortho      = 2,     // HUD / RD_Ortho: no lighting effects, no temporal history
    AF_Sky        = 4,     // RD_Sky / clear plane: no lighting effects
    AF_Terrain    = 8,     // ground/walls: no rim light (render: big static draws or profile tag "terrain"; else leave 0)
    AF_Billboard  = 16,    // flat picture: no rim, reduced AO
    AF_Translucent= 32,    // topmost translucent surface: no rim
    AF_Emissive   = 64,    // optional: no AO/shadow, feeds bloom more
    AF_Snow       = 128,   // snow cap of a redrawn tree: softer at night
    AF_ObjectShift= 8      // bits 8..31 = objectId & 0xFFFFFF (temporal disocclusion test, rim edges)
};
//  nearColor/farColor/farDist (optional): outlines, see kResolveFS: colour of the surface that depth, normal and attr belong to; colour of the rest of the
//         pixel with its share in alpha; view distance of that rest (0 = sky)
struct GBuffer { unsigned int color=0, depth=0, normal=0, motion=0, attr=0; int w=0, h=0; unsigned int nearColor=0, farColor=0, farDist=0; };
inline uint32_t gAttr(const RDraw& d, bool terrain=false) {      // value render writes to the attr target for a draw
    uint32_t a = (d.flags&RD_Ortho)?AF_Ortho : (d.flags&RD_Sky)?AF_Sky : AF_Geometry;
    if (terrain) a|=AF_Terrain; if (d.flags&RD_Billboard) a|=AF_Billboard; if (d.flags&RD_Translucent) a|=AF_Translucent;
    if ((d.flags&RD_Replaced)&&d.texture&&d.texture->tag=="snow") a|=AF_Snow;
    return a | ((d.objectId&0xFFFFFFu)<<AF_ObjectShift);
}
class PostPipeline {
public:
    PostPipeline(); ~PostPipeline();                     // destroy with the context current
    PostPipeline(const PostPipeline&)=delete; PostPipeline& operator=(const PostPipeline&)=delete;
    bool init(std::string* err);                         // called lazily by apply()
    // proj = projection used to rasterise the G-buffer (incl. aspect/zoom); view = CameraParams transform that takes
    // RenderScene view-space positions to the space of `proj` (identity without a custom camera).
    // Returns a texture g.w x g.h RGBA16F owned by the pipeline, valid until the next apply(), or g.color itself when
    // every effect is off (bit-exact identity). Changes GL state: program, VAO, FBO (restored), viewport (restored),
    // texture units 0..9, image units 0..3; leaves blend/depth/cull/scissor DISABLED.
    unsigned int apply(const GBuffer& g, const RenderScene& scene, const Settings& s, const Mat4& proj, const Mat4& view=Mat4());
    // Optional, before apply() of the same picture (size w x h): returns the look at the scene (up vector, scale, sun) as a job without GL calls for another
    // thread, or nothing. It must be finished before apply(); `scene` must not change meanwhile.
    std::function<void()> prepare(const RenderScene& scene, const Settings& s, const Mat4& proj, const Mat4& view, int w, int h, bool skipReplaced);
    // Picture effects (bloom, exposure, contrast, saturation, vignette, sharpen, user shader) on a finished opaque picture.
    // `tex` is the colour attachment of `fbo` and receives the result; slot 0/1 = screen; topDown = row 0 is the top.
    // Use apply(..., lightingOnly(s), ...) for the scene then. Nothing happens when all of them are off.
    void applyPicture(unsigned int tex, unsigned int fbo, int w, int h, const Settings& s, int slot=0, bool topDown=true);
    static Settings lightingOnly(Settings s);            // copy with the picture effects switched off
    // Depth map rendered from the sun (GL_DEPTH_COMPONENT32F, compare mode off) + matrix from proj-space view position to
    // shadow uv/depth 0..1. Shadows are already applied by apply(); this is for debugging or custom shading only.
    // `casterTexture` lets cut-out casters use their alpha: render sets it once (e.g. to its TexturePipeline lookup).
    unsigned int shadowMap(const RenderScene& scene, const Settings& s, const Mat4& proj, const Mat4& view, Mat4* viewToShadow);
    unsigned int sceneVbo=0, sceneIbo=0;                 // set by render: buffers that already hold scene.vertices / scene.indices (saves a second upload)
    unsigned int edgeMask=0;                             // set by apply(): R8, 1 beside an outline (0 = none was made)
    std::function<unsigned int(const RDraw&)> casterTexture;
    void resetHistory();                                 // also automatic on generation change, scene.cut and resize
    static inline std::string userShaderDir;             // the user's own shader folder, looked in first (set once at start)
    void setShaderDir(const std::string& dir);           // folder with user .glsl files (default "<cwd>/shaders")
    std::string shaderError() const;                     // compile/IO error of the current user shader, empty = fine
    static std::vector<std::string> listShaders(const std::string& dir);
    enum Debug { DbgNone, DbgAO, DbgShadow, DbgRim, DbgDistance, DbgNormal, DbgMotion };
    Debug debugView=DbgNone;
    struct PassTime{ std::string name; double ms; };
    bool profile=false;                                  // per-pass GL timer queries (read back with glFinish, tests only)
    std::vector<PassTime> passTimes() const;
    struct LiveTime{ double gpu=0,cpu=0; int n=0; };     // sums per pass while `timing` is on, without waiting for the graphics card
    static inline std::atomic<bool> timing{false}; static inline std::mutex liveLock; static inline std::map<std::string,LiveTime> liveSum;
    static inline std::atomic<bool> reference{false};    // tests: the passes as they were before they were made cheaper, to compare the pictures
    Vec3 worldUp() const;  Vec3 sunDirection() const;    // view space (RenderScene space), sunDirection points TO the sun

    // --- gfx_vertex_ao: removing the baked low-frequency vertex shading (use it for unlit, non-ortho draws) ---
    // Vertex or fragment shader: paste glslFlattenVertexColour(), then
    //   color.rgb = duoFlattenVertexColour(color.rgb, uDrawWhite, s.gfx_vertex_ao && !(flags&(RD_Lit|RD_Ortho)) ? 1.0 : 0.0);
    // with uDrawWhite = drawWhite(scene, draw) (95th percentile vertex brightness of the draw; cache it per draw).
    static const char* glslFlattenVertexColour();
    static float drawWhite(const RenderScene&, const RDraw&);
private:
    void newView(const RenderScene& scene, int w, int h);
    struct Impl; std::unique_ptr<Impl> d;
};
}
