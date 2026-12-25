// Texture upscaling and filtering. OWNER: fx. Every method except process() needs the GL context current.
#pragma once
#include "shared/FramePacket.h"
#include "shared/RenderScene.h"
#include "shared/Settings.h"
#include <memory>
#include <vector>
namespace duo {
struct ProfileRuntime;
class TexturePipeline {
public:
    TexturePipeline(); ~TexturePipeline();              // destroy with the GL context current (or call shutdown() first)
    TexturePipeline(const TexturePipeline&)=delete; TexturePipeline& operator=(const TexturePipeline&)=delete;
    // Ready-to-bind GL_TEXTURE_2D (RGBA8, STRAIGHT alpha with colours dilated under transparent texels => no dark halos).
    // Wrap (texParam bits 16 repeatS,17 repeatT,18 flipS,19 flipT), min/mag filter, mipmaps and anisotropy are already
    // set on the texture object: do not bind a sampler object. Use the normalised RVertex::uv unchanged.
    // Returns 0 for a null/empty texture. Shows a plain version until the worker finishes, unless `synchronous`.
    unsigned int get(const TexPtr&, uint32_t texParam, const Settings&, const ProfileRuntime* = nullptr, bool sprite = false); // sprite: filter from gfx_sprites
    // synchronous only: finishes every texture of the scene on all worker threads at once instead of one after another in get(). Same result.
    void prepare(const RenderScene&, const Settings&, const ProfileRuntime* = nullptr);
    void trim();                                        // call once per rendered frame: LRU eviction + frame counter
    void clear();                                       // drop everything
    void shutdown();                                    // stop workers and free GL objects
    bool synchronous=false;                             // export / tests: block until the final texture is ready
    size_t budgetBytes=512u<<20;                        // GPU cache budget
    struct Stats{ size_t textures=0, bytes=0; int pending=0; uint64_t processed=0; double lastMs=0; };
    Stats stats() const;
    bool idle() const { return stats().pending==0; }
    // Pure CPU filter, usable from any thread (pack builder, tests). filter = gfx_texfilter 0..4 or 5 (hard pixels, enlarged so that only their edges are smoothed), scale 1,2,4.
    // Output is straight alpha RGBA8 (R low byte). Deterministic.
    static void process(const CapTexture& in, uint32_t texParam, int filter, int scale, std::vector<uint32_t>& out, int& w, int& h);
private:
    struct Impl; std::unique_ptr<Impl> d;
};
}
