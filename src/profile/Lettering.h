// Finds lines of pixel lettering on a 2D picture without knowing the font: small shapes of exactly one colour that stand side by side in a narrow band and
// contrast with what is around them. Works for every script, because it never asks which letter it is.
#pragma once
#include <cstdint>
#include <vector>
namespace duo {
struct LetterShape { int x=0,y=0,w=0,h=0,n=0; uint32_t color=0; uint32_t rows[16]{}; int line=0; };   // one connected piece of ink, at most 32 x 16 pixels
struct SoftShape { int x=0,y=0,w=0,h=0; uint32_t color=0,back=0; std::vector<uint8_t> cov; };  // a letter with soft edges on a plain ground: w x h, how much ink 0..255
struct LetterLine { uint32_t color=0; int x0=0,y0=0,x1=0,y1=0; int shadowX=0,shadowY=0; bool shadowBoth=false; uint32_t shadow=0; int unseen=0; /* pictures since it was last there */ }; // band with ends excluded; drop shadow: direction and colour, shadowX = shadowY = 0: none
struct Lettering {
    std::vector<LetterShape> shapes; std::vector<LetterLine> lines; std::vector<SoftShape> soft;
    // `img`: w x h pixels, compared exactly. `skip` (may be null): pixels that are already dealt with. `known`: lines seen before; there one or two letters are enough,
    // so that a text that appears letter by letter does not start with raw pixels.
    // `none`: the value of an empty pixel. Layers above the 3D picture: 0xFF000000, with alpha = how much of the scene shows through. 0: an opaque picture.
    void find(const uint32_t* img,int w,int h,const uint8_t* skip,const std::vector<LetterLine>& known,uint32_t none=0);
private:
    void hard(const uint32_t* img,int w,int h,const uint8_t* skip,const std::vector<LetterLine>& known,uint32_t none);
};
}
