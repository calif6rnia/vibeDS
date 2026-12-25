// Ready-made looks. A style is nothing but a set of values for the ordinary graphics settings, so every slider can still be changed afterwards.
#pragma once
#include <QVariant>
#include <vector>
namespace duo {
struct Style { const char *id, *name, *text; QVariantMap values; };
inline const std::vector<Style>& styles()
{
    static const std::vector<Style> v={
        {"","Remaster","The look made for this game",{}},
        {"diorama","Diorama","Pixel characters in a warm, traced miniature world, like modern HD-2D games",{{"gfx_sprites",0},{"gfx_texfilter",0},{"gfx_billboards",false},{"gfx_smooth",false},{"gfx_rt",3},{"gfx_shadows",true},{"gfx_shadow_strength",.95},{"gfx_shading",true},{"gfx_shading_strength",.5},
            {"gfx_ao",2},{"gfx_ao_strength",.8},{"gfx_rim",true},{"gfx_rim_strength",.4},{"gfx_bloom",.3},{"gfx_dof",.65},{"gfx_dof_range",.5},{"gfx_warmth",.35},{"gfx_exposure",.92},{"gfx_contrast",1.12},{"gfx_saturation",1.05},{"gfx_vignette",.45}}},
        {"painted","Painted","Brushed textures, round shapes and soft light, like an illustration",{{"gfx_sprites",2},{"gfx_texfilter",3},{"gfx_texscale",4},{"gfx_rt",0},{"gfx_shadows",true},{"gfx_shadow_strength",.6},{"gfx_shading",true},{"gfx_shading_strength",.4},
            {"gfx_ao",2},{"gfx_ao_strength",.4},{"gfx_uifilter",2},{"gfx_bloom",.25},{"gfx_dof",0.},{"gfx_warmth",.12},{"gfx_exposure",1.},{"gfx_contrast",1.},{"gfx_saturation",1.2},{"gfx_vignette",0.}}},
        {"moonlight","Moonlight","Cool, dark and glowing, with traced light and reflections",{{"gfx_rt",3},{"gfx_shadows",true},{"gfx_shadow_strength",.9},{"gfx_shading",true},{"gfx_shading_strength",.6},{"gfx_ao",2},{"gfx_ao_strength",.8},{"gfx_rim",true},{"gfx_rim_strength",.7},
            {"gfx_bloom",.45},{"gfx_dof",.35},{"gfx_dof_range",.5},{"gfx_warmth",-.8},{"gfx_exposure",.78},{"gfx_contrast",1.08},{"gfx_saturation",.95},{"gfx_vignette",.5}}},
        {"pixels","Pixels","The game's own pixels and light at a high resolution, no effects",{{"gfx_sprites",0},{"gfx_texfilter",0},{"gfx_uifilter",0},{"gfx_billboards",false},{"gfx_replacements",false},{"gfx_smooth",false},{"gfx_subdiv",0},{"gfx_hires_font",false},{"gfx_auto_font",false},{"gfx_hires_icons",false},{"gfx_rt",0},
            {"gfx_shadows",false},{"gfx_shading",false},{"gfx_ao",0},{"gfx_rim",false},{"gfx_bloom",0.},{"gfx_dof",0.},{"gfx_warmth",0.},{"gfx_exposure",1.},{"gfx_contrast",1.},{"gfx_saturation",1.},{"gfx_vignette",0.},{"gfx_sharpen",0.}}},
    };
    return v;
}
}
