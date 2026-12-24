// Finds the game's own pixel glyphs and item icons on a picture and supplies high-resolution versions made from the original artwork.
#pragma once
#include "ProfileRuntime.h"
#include <mutex>
namespace duo {
struct Glyph {
    uint16_t code=0; uint8_t font=0, advance=0; int w=0,h=0,ox=0,oy=0; // ink box and its offset in the cell
    uint16_t rows[16]{};           // ink rows, bit 0 = leftmost
    int anchor=0, pixels=0;        // row of the topmost ink pixel of the first column
    float u0=0,v0=0,u1=0,v1=0;     // atlas rect of the ink box plus kPad on every side
};
struct Icon { std::string name; int w=16,h=16; std::vector<uint8_t> idx; TexPtr hires; };
// Vector-style redraw helpers (also used by the pack builder and the replacement models)
std::vector<uint32_t> smoothUpscale(const uint32_t* src,int w,int h,int scale,bool wrap=false); // fitted colour regions, straight alpha
std::vector<uint32_t> vectorUpscale(const uint32_t* src,int w,int h,int scale); // traced outlines, straight alpha (icons)
std::vector<float> renderGlyph(const uint16_t* rows,int w,int h,int scale,int padPx);            // coverage, (w+2pad)*scale x (h+2pad)*scale
class HiresText {
public:
    static constexpr int kPad=1;
    std::vector<Glyph> glyphs; std::vector<Icon> icons; std::vector<std::array<uint32_t,16>> palettes;
    std::vector<std::string> fontNames; std::shared_ptr<const AtlasImage> atlas;
    void finish();                 // builds the search tables; call once before sharing
    struct Found { int glyph, x, y; uint32_t color; };
    struct FoundIcon { int icon, palette, x, y; };
    std::vector<Found> findText(const uint32_t* img,int w,int h) const;      // x,y = ink box position
    std::vector<FoundIcon> findIcons(const uint32_t* img,int w,int h) const;
    std::shared_ptr<const Overlay2D> process(const CapScreen&,bool text,bool icons) const;
    TexPtr replaceTexture(const CapTexture&) const;
    TexPtr iconImage(int icon,int palette) const;   // hi-res icon, 8x, cached
    static void erase(std::vector<uint32_t>& img,int w,int h,const std::vector<uint8_t>& mask);
    std::string textOf(const std::vector<Found>&) const; // reading order, for tests and accessibility
private:
    std::vector<uint16_t> buckets[64];
    struct IconKey { uint16_t icon; uint8_t pal, x, y; }; std::unordered_map<uint64_t,std::vector<IconKey>> iconKeys;
    mutable std::mutex mx; mutable std::vector<std::pair<uint64_t,std::shared_ptr<const Overlay2D>>> cache;
    mutable std::unordered_map<uint32_t,TexPtr> iconCache; mutable std::unordered_map<uint64_t,TexPtr> texCache; mutable std::unordered_map<std::string,TexPtr> shapeCache; TexPtr shapeImage(const uint32_t* rows,int w,int h) const; // letters that are no font glyph: key caps, slash and colon of the clock
};
}
