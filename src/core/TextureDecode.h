// Decodes DS textures referenced by a captured scene from the flattened texture VRAM the native renderer used.
#pragma once
#include <memory>
#include <unordered_map>
#include "shared/FramePacket.h"
namespace melonDS { class GPU; }
namespace duo {
class TextureDecoder {
public:
    void decodeScene(CapScene& scene, melonDS::GPU& gpu);
    size_t cacheSize() const { return cache_.size(); }
    void clear() { cache_.clear(); }
private:
    struct Entry { TexPtr tex; uint64_t used = 0; };
    std::unordered_map<uint64_t, Entry> cache_; // keyed on VRAM content + format + size, so identical data is shared
    uint64_t tick_ = 0;
};
uint64_t hashBytes(const void* data, size_t n, uint64_t seed = 0);
}
