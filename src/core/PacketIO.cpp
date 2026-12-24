#include "PacketIO.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <type_traits>
#include <zlib.h>
namespace duo {
namespace {
struct Out { std::vector<uint8_t> b; void raw(const void* p, size_t n) { auto c = (const uint8_t*)p; b.insert(b.end(), c, c + n); }
    template<class T> void v(const T& x) { static_assert(std::is_trivially_copyable_v<T>); raw(&x, sizeof x); }
    template<class T> void vec(const std::vector<T>& x) { v((uint32_t)x.size()); if (!x.empty()) raw(x.data(), x.size() * sizeof(T)); } };
struct In { const std::vector<uint8_t>& b; size_t p = 0; bool ok = true;
    void raw(void* d, size_t n) { if (!ok || n > b.size() - p) { ok = false; return; } memcpy(d, b.data() + p, n); p += n; }
    template<class T> void v(T& x) { raw(&x, sizeof x); }
    template<class T> void vec(std::vector<T>& x) { uint32_t n = 0; v(n); if (!ok || (uint64_t)n * sizeof(T) > b.size() - p) { ok = false; return; } x.resize(n); if (n) raw(x.data(), n * sizeof(T)); } };
constexpr uint32_t kMagic = 0x31504B44; // DKP1
template<class IO, class S> void screen(IO& io, S& s) {
    io.v(s.has3D); io.v(s.enabled); io.v(s.bitmapDisplay); io.v(s.scrollX); io.v(s.final); io.v(s.above); io.v(s.below);
}
template<class IO, class C> void sceneRegs(IO& io, C& c) {
    io.v(c.sceneId); io.v(c.dispCnt); io.v(c.swapFlags); io.v(c.alphaRef); io.v(c.toon); io.v(c.edge); io.v(c.fogColor); io.v(c.fogOffset);
    io.v(c.fogDensity); io.v(c.clearAttr1); io.v(c.clearAttr2); io.v(c.lightCount); io.v(c.lightDir);
}
}
bool savePacket(const FramePacket& p, const std::string& path) {
    Out o; o.v(p.frame); o.v(p.generation); o.v(p.keys); o.v(p.touching); o.v(p.touchX); o.v(p.touchY); o.v(p.emuMs);
    screen(o, p.top); screen(o, p.bottom); o.vec(p.audio);
    bool has = !!p.scene; o.v(has);
    if (has) { const CapScene& c = *p.scene; sceneRegs(o, c); o.vec(c.matrices); o.vec(c.vertices); o.vec(c.polygons);
        o.v((uint32_t)c.textures.size());
        for (auto& t : c.textures) { o.v(t->hash); o.v(t->w); o.v(t->h); o.v(t->hasAlpha); o.v(t->translucent); o.vec(t->rgba); } }
    uLongf n = compressBound((uLong)o.b.size()); std::vector<uint8_t> z(n);
    if (compress2(z.data(), &n, o.b.data(), (uLong)o.b.size(), 3) != Z_OK) return false;
    FILE* f = _wfopen(std::filesystem::path((const char8_t*)path.c_str()).c_str(), L"wb"); if (!f) return false;
    uint32_t h[2] = {kMagic, (uint32_t)o.b.size()}; bool ok = fwrite(h, 1, 8, f) == 8 && fwrite(z.data(), 1, n, f) == n;
    return fclose(f) == 0 && ok;
}
PacketPtr loadPacket(const std::string& path) {
    FILE* f = _wfopen(std::filesystem::path((const char8_t*)path.c_str()).c_str(), L"rb"); if (!f) return nullptr;
    uint32_t h[2]{}; std::vector<uint8_t> z, b; if (fread(h, 1, 8, f) != 8 || h[0] != kMagic || h[1] > (256u << 20)) { fclose(f); return nullptr; }
    fseek(f, 0, SEEK_END); long n = ftell(f) - 8; fseek(f, 8, SEEK_SET); z.resize(n > 0 ? n : 0); size_t got = fread(z.data(), 1, z.size(), f); fclose(f);
    if (got != z.size()) return nullptr;
    b.resize(h[1]); uLongf bn = h[1]; if (uncompress(b.data(), &bn, z.data(), (uLong)z.size()) != Z_OK || bn != h[1]) return nullptr;
    In i{b}; auto p = std::make_shared<FramePacket>();
    i.v(p->frame); i.v(p->generation); i.v(p->keys); i.v(p->touching); i.v(p->touchX); i.v(p->touchY); i.v(p->emuMs);
    screen(i, p->top); screen(i, p->bottom); i.vec(p->audio);
    bool has = false; i.v(has);
    if (has && i.ok) { auto c = std::make_shared<CapScene>(); sceneRegs(i, *c); i.vec(c->matrices); i.vec(c->vertices); i.vec(c->polygons);
        uint32_t nt = 0; i.v(nt);
        for (uint32_t k = 0; k < nt && i.ok; k++) { auto t = std::make_shared<CapTexture>(); i.v(t->hash); i.v(t->w); i.v(t->h); i.v(t->hasAlpha); i.v(t->translucent); i.vec(t->rgba); c->textures.push_back(t); }
        p->scene = c; }
    return i.ok ? p : nullptr;
}
}
