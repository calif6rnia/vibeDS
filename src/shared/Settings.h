// Every user setting. Keys are the QML property names on the `Cfg` object (QQmlPropertyMap) and the JSON keys in profiles/overrides.
// Effective value = per-game override > game profile (if enabled) > global > default. OWNER: Lead.
#pragma once
#include <string>
namespace duo {
// X(type,key,default)
#define DUO_SETTINGS(X) \
 /* graphics */ \
 X(bool,  gfx_remaster, true)      /* false = Standard mode: pixel-accurate original picture */ \
 X(int,   gfx_scale, 0)            /* internal 3D resolution multiplier 1..8; 0 = automatic: the smallest one that reaches the height of the picture, lower when the graphics card cannot keep up */ \
 X(int,   gfx_msaa, 4)             /* 0,2,4,8 */ \
 X(bool,  gfx_interp, true)        /* motion follows the refresh rate of the monitor (game scenes come 20 or 30 times a second) */ \
 X(bool,  gfx_temporal, true)      /* temporal stabilisation using motion vectors */ \
 X(int,   gfx_ao, 2)               /* 0 off 1 SSAO 2 MXAO */ \
 X(double,gfx_ao_distance, 1.8) \
 X(double,gfx_ao_strength, 0.6) \
 X(bool,  gfx_vertex_ao, false)    /* distance-based AO replaces baked vertex shading */ \
 X(bool,  gfx_shadows, true) \
 X(double,gfx_shadow_strength, 0.85) \
 X(bool,  gfx_shading, true)      /* directional light per pixel from smoothed normals */ \
 X(double,gfx_shading_strength, 0.9) \
 X(double,gfx_sun_azimuth, 35.0) \
 X(double,gfx_sun_elevation, 25.0) \
 X(bool,  gfx_sun_auto, true)      /* the light follows the time of day (sky colour of the game): higher and softer by day; off = always as set */ \
 X(int,   gfx_rt, 0)               /* ray tracing in compute shaders: 0 off 1 sun shadows 2 + occlusion and one bounce of light 3 + reflections */ \
 X(bool,  gfx_rim, true) \
 X(double,gfx_rim_strength, 0.5) \
 X(int,   gfx_subdiv, 2)           /* 0 off, 1 = 4x, 2 = 16x triangles */ \
 X(bool,  gfx_smooth, false)       /* move new points to a smooth surface */ \
 X(double,gfx_smooth_amount, 0.75) \
 X(bool,  gfx_wireframe, false) \
 X(int,   gfx_view, 0)             /* what the remastered 3D shows: 0 picture 1 motion vectors 2 depth 3 normals */ \
 X(bool,  gfx_billboards, false)   /* billboard -> 3D model replacement */ \
 X(bool,  gfx_replacements, true)  /* profile replacement models */ \
 X(int,   gfx_texfilter, 3)        /* 0 nearest 1 bilinear 2 directional cubic 3 directional cubic+Kuwahara 4 fitted colour boundaries */ \
 X(int,   gfx_texscale, 4)         /* 1,2,4 texture upscaling */ \
 X(int,   gfx_sprites, 0)          /* figures drawn as flat pictures: 0 sharp pixels 1 clean edges 2 like all textures */ \
 X(int,   gfx_uifilter, 2)         /* 2D layers: 0 nearest 1 smooth 2 edge-directed */ \
 X(bool,  gfx_hires_font, true) \
 X(bool,  gfx_auto_font, true)     /* also redraw letters in fonts that no profile describes */ \
 X(bool,  gfx_hires_icons, true) \
 X(double,gfx_exposure, 1.0) X(double,gfx_contrast, 1.0) X(double,gfx_saturation, 1.0) X(double,gfx_bloom, 0.0) X(double,gfx_vignette, 0.0) \
 X(double,gfx_sharpen, 0.0) \
 X(double,gfx_dof, 0.0)           /* blur in front of and behind the middle of the 3D scene, like a photo of a miniature */ \
 X(double,gfx_dof_range, 0.35)    /* share of the depth on both sides that stays sharp */ \
 X(double,gfx_warmth, 0.0)        /* -1 cold .. 1 warm light: bright parts take the colour, dark parts the opposite one a little */ \
 X(QString,gfx_style, "")         /* the style (Styles.h) picked last; its values are ordinary settings */ \
 X(QString,gfx_shader, "")         /* user post shader file name in shaders/ or empty */ \
 X(double,cam_zoom, 1.0) X(double,cam_perspective, 0.0) \
 /* display */ \
 X(int,   disp_layout, 0)          /* 0 single 1 dual */ \
 X(int,   disp_main, 0)            /* main screen in single: 0 touch(bottom) 1 top */ \
 X(int,   disp_dual, 0)            /* 0 stacked 1 side by side */ \
 X(bool,  disp_touch_first, false) \
 X(int,   disp_gap, 0) \
 X(int,   disp_rotation, 0)        /* 0,90,180,270 */ \
 X(int,   disp_aspect, 1)          /* 0 4:3, 1 16:9, 2 21:9, 3 fill window; widened 3D only where the screen has live 3D */ \
 X(bool,  disp_pip, true)          /* show the other screen as picture-in-picture in single layout */ \
 X(bool,  disp_pip_auto, false)    /* profile: hide it while it shows the plain sky, and give it its own place beside a 2D picture. Only as long as the user has not chosen disp_pip */ \
 X(double,disp_pip_x, 0.015) X(double,disp_pip_y, 0.02) X(double,disp_pip_size, 0.24) X(double,disp_pip_opacity, 0.95) /* x,y: 0..1 placement of the free space */ \
 X(double,disp_split, 0.5)         /* dual: share of the first screen */ \
 X(bool,  disp_integer, false) \
 X(bool,  disp_compose, true)      /* unified display: blend other-screen detail (stars/HUD) into the main screen when profile provides it */ \
 X(int,   disp_join, 0)            /* both screens as one scene when the profile knows the other one shows the sky above: 0 off 1 part of the sky 2 whole screen */ \
 X(bool,  disp_onscreen_pad, false) \
 X(bool,  disp_fullscreen, false) \
 X(bool,  disp_show_fps, false) \
 X(bool,  disp_lowdelay, false)    /* newest game frame at once: no smoothing between game frames */ \
 /* sound */ \
 X(int,   snd_volume, 80) X(bool, snd_mute, false) X(int, snd_interp, 2) X(int, snd_latency, 64) \
 X(int,   snd_mic, 0) X(QString,snd_mic_file, "") X(double,snd_mic_gain, 1.0) /* DS microphone: 0 off 1 sound file 2 PC microphone; the blow key always works */ \
 /* input */ \
 X(bool,  in_leftstick_touch, false) X(bool, in_rightstick_stylus, true) X(double, in_deadzone, 0.18) X(double, in_stylus_speed, 1.0) X(bool,in_rumble,true) \
 /* emulation */ \
 X(bool,  emu_jit, true) X(bool, emu_wide_cull, true) /* widen BOX_TEST so games keep objects at the wide edges */ X(int, emu_ff_speed, 4) X(bool, emu_pause_unfocused, false) \
 X(bool,  emu_autoresume, false) \
 /* interface */ \
 X(int,   ui_theme, 0)             /* 0 light 1 dark 2 system */ \
 X(bool,  ui_backdrop, true) X(bool, ui_reduce_motion, false) X(double, ui_glass, 1.0) \
 X(bool,  profile_enabled, true)
}
#include <QString>
namespace duo {
struct Settings {
#define X(t,k,d) t k = d;
 DUO_SETTINGS(X)
#undef X
};
}
