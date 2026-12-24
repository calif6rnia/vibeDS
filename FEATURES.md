# vibeDS feature checklist

Times refer to the reference video; "brief" is the written requirement.
**71 of 108 verified** · 🟡 3 · 🔵 34 · ❌ 0


| ID | Source | Expected behaviour | Owner | Acceptance test | Status | Evidence / remaining work |
|---|---|---|---|---|---|---|
| E01 | brief | Nintendo DS emulation at correct speed | core | Run WW 60 s in the package; speed 100% ±1 | 🔵 Implemented but unverified | Final package: E01 not run |
| E02 | brief | Synchronised audio and video | core | Audio buffer stays bounded over 60 s, no underruns | 🔵 Implemented but unverified | Final package: E02 not run |
| E03 | brief | Touch input reaches the game | input | Scripted touch changes game state | ✅ Implemented and tested | Final package: `touch` 25/0 |
| E04 | brief | Reliable save persistence | core | Save in game, quit, relaunch, save bytes intact and loaded | ✅ Implemented and tested | Final package: `save` 10/0 |
| E05 | brief | ROM import and file validation | input | Import valid ROM, reject invalid file | ✅ Implemented and tested | Final package: `library` 15/0 |
| E06 | brief | Folder discovery | input | Scan folder, count of games | ✅ Implemented and tested | Final package: `library` 15/0 |
| E07 | brief | Cartridge icons and metadata | input | Icon and header fields shown for WW | ✅ Implemented and tested | Final package: `library` 15/0 |
| E08 | brief | Game launch with real loading progress | core | Stages reported from real work | 🔵 Implemented but unverified | Final package: E08 not run |
| E09 | brief/3:01 | Reads melonDS .sav saves | core | melonDS-format save loads | 🔵 Implemented but unverified | Final package: E09 not run |
| E10 | brief/3:01 | melonDS save states load here and ours load in melonDS | core | Cross-load both directions with a stock melonDS 1.1 core | ✅ Implemented and tested | Final package: `E10` 6/0 + 11 measurements |
| E11 | 0:11 | States: quick slots, named states, thumbnails, preview, restore | core/ui2 | Save slot + named state, screenshot, restore, compare hash | ✅ Implemented and tested | Final package: `states` 12/0 |
| E12 | 0:11 | Resume state saved on exit | core | Exit, relaunch, Resume restores | ✅ Implemented and tested | Final package: `gate` 20/0 |
| E13 | brief | Configurable keyboard and mouse input | input | Rebind key, persists, works | ✅ Implemented and tested | Final package: `E13` 33/0 |
| E14 | brief | Configurable controller input | input | Injected SDL pad drives the game; rebinding works | ✅ Implemented and tested | Final package: `pad` 27/0 |
| E15 | brief | Persistent global settings | lead | Change, relaunch, unchanged | ✅ Implemented and tested | Final package: `keys` 18/0 |
| E16 | brief | Per-game overrides | lead | Override for one game only; other game unaffected | ✅ Implemented and tested | Final package: `keys` 18/0 |
| E17 | brief | Fullscreen and windowed modes | lead | Toggle in the packaged app | 🔵 Implemented but unverified | The steps to full screen and back passed on a pretend monitor; Windows really covering a monitor was not tried |
| D01 | 0:05 | Unified single-screen gameplay | render/input | Single layout screenshot | 🔵 Implemented but unverified | Final package: D01 not run |
| D02 | 0:17 | Genuine widescreen rendering | render | Sides contain geometry not in the 4:3 image; centre matches | 🔵 Implemented but unverified | Final package: D02 not run |
| D03 | 0:29 | Traditional dual screens, stacked | input | Screenshot + touch round trip | ✅ Implemented and tested | Final package: `touch` 25/0 |
| D04 | 0:27 | Dual screens side by side | input | Screenshot + touch round trip | ✅ Implemented and tested | Final package: `touch` 25/0 |
| D05 | 0:17 | Picture-in-picture second screen | input/ui | Screenshot | 🔵 Implemented but unverified | Final package: D05 not run |
| D06 | 0:22 | Enlarge the second screen as an overlay (left-stick click) | input/ui | Injected L3 toggles | 🔵 Implemented but unverified | Final package: D06 not run |
| D07 | brief | Independent size and position of screens | input/ui | Move/resize PiP, split; screenshot | ✅ Implemented and tested | Final package: `pip` 10/0 |
| D08 | brief | Secondary screen is interactive | input | Touch through PiP reaches the game | ✅ Implemented and tested | Final package: `touch` 25/0 |
| D09 | 0:32 | Portrait windows, original layout with on-screen controls | ui/input | Portrait screenshot, pad button works | 🔵 Implemented but unverified | Final package: D09 not run |
| D10 | 0:24 | Landscape on-screen controls | ui | Screenshot | 🔵 Implemented but unverified | Final package: D10 not run |
| D11 | brief | Touch coordinates accurate in every layout | input | Numeric round trip for all modes/rotations | ✅ Implemented and tested | Final package: `touch` 25/0 |
| D12 | 0:14 | Rotation, gap, touch-screen-first, aspect options | input | Each option changes the layout | ✅ Implemented and tested | Final package: `layouts` 22/0 |
| D13 | 0:12 | Shoulder buttons switch tabs | input/ui | Injected LB/RB changes tab | ✅ Implemented and tested | Final package: `pad` 27/0 |
| D14 | 0:14 | D-pad navigation of the whole interface | input/ui | Injected D-pad moves visible focus, A activates | 🔵 Implemented but unverified | Final package: D14 not run |
| D15 | 0:18 | Left stick steers through simulated touches | input | Injected stick produces touches in the game | ✅ Implemented and tested | Final package: `pad` 27/0 |
| D16 | 0:20 | Right stick aims the stylus with a visible cursor | input/ui2 | Screenshot of cursor; coordinates | ✅ Implemented and tested | Final package: `pad` 27/0 |
| D17 | 0:21 | Triggers hold the stylus down | input | Injected RT produces touch at the cursor | ✅ Implemented and tested | Final package: `pad` 27/0 |
| D18 | 0:14 | Overlay mode: change settings while watching the game | ui | Screenshot | 🔵 Implemented but unverified | Final package: D18 not run |
| D19 | 0:06 | Remaster/standard sweep comparison | ui/render | Compare toggle works live | 🔵 Implemented but unverified | Final package: D19 not run |
| G01 | 0:36 | Higher internal resolution | render | 1x vs 4x+ matched frame | ✅ Implemented and tested | Final package: `gfx_scale` on/off mean 3.1505, back 0.0000/0 |
| G02 | 0:37 | 30 to 60 fps interpolation with new motion | scene/render | Step phases; intermediate frame differs from both and lies between | 🔵 Implemented but unverified | Final package: G02 not run |
| G03 | 0:40 | Object tracking across frames | scene | Tracked object ratio on real scenes | 🔵 Implemented but unverified | Final package: G03 not run |
| G04 | 0:41 | Motion vectors | scene/render | Motion buffer non-zero and correct for moving objects | 🔵 Implemented but unverified | Final package: G04 not run |
| G05 | 0:44 | Temporal stabilisation, reduced ghosting | fx | On/off comparison, ghosting metric | 🔵 Implemented but unverified | Final package: G05 not run |
| G06 | brief | Game speed and input timing unaffected by interpolation | core | Same state hash with it on and off | 🔵 Implemented but unverified | Not repeated on the final package. Passed on the build of the same morning, before the last changes: `IBIT` 3/0 |
| G07 | 0:50 | Ambient occlusion SSAO | fx | Matched on/off | ✅ Implemented and tested | Final package: `gfx_ao_ssao` on/off mean 2.9339, back 0.0000/0 |
| G08 | 0:51 | Ambient occlusion MXAO + distance | fx | Matched on/off, slider has effect | ✅ Implemented and tested | Final package: `G08` 9/0 + 19 measurements |
| G09 | 0:52 | Dynamic sun shadows | fx/render | Matched on/off | ✅ Implemented and tested | Final package: `gfx_shadows` on/off mean 5.8790, back 0.0000/0 |
| G10 | 0:54 | Rim lighting | fx | Matched on/off | ✅ Implemented and tested | Final package: `gfx_rim` on/off mean 0.3099, back 0.0000/0 |
| G11 | 0:57 | Camera zoom out without moving the camera | render | Matched zoom frames | ✅ Implemented and tested | Final package: `cam_zoom` on/off mean 22.9109, back 0.0000/0 |
| G12 | 1:01 | Adjustable perspective | render | Matched frames | ✅ Implemented and tested | Final package: `cam_perspective` on/off mean 21.7250, back 0.0000/0 |
| G13 | 1:15 | Mesh subdivision (each triangle into 16) | scene | Triangle count x16, wireframe screenshot | ✅ Implemented and tested | Final package: `gfx_subdiv` on/off mean 1.5306, back 0.0000/0 |
| G14 | 1:18 | Model smoothing | scene | Matched on/off | ✅ Implemented and tested | Final package: `gfx_smooth` on/off mean 0.8697, back 0.0000/0 |
| G15 | 1:06 | High-resolution font, original spacing | profile/render | Dialogue screenshot on/off; same advances | ✅ Implemented and tested | Final package: `gfx_hires_font` on/off mean 0.3893, back 0.0000/0 |
| G16 | 1:25 | Texture upscaling | fx | Matched on/off | ✅ Implemented and tested | Final package: `G16` 25/0 + 6 measurements |
| G17 | 1:27 | Directional cubic filter | fx | Matched | ✅ Implemented and tested | Final package: `G17` 31/0 + 10 measurements |
| G18 | 1:29 | Kuwahara filter | fx | Matched | ✅ Implemented and tested | Final package: `G18` 25/0 + 10 measurements |
| G19 | 1:30 | Fitted colour boundaries | fx | Matched | ✅ Implemented and tested | Final package: `G19` 25/0 |
| G20 | brief | Configurable shaders and post-processing | fx | Each changes the picture; user shader loads; error reported | ✅ Implemented and tested | Final package: `G20` 8/0 + 4 measurements |
| G21 | brief | Every enhancement independent and reversible | render/fx | Toggle each on then off returns the identical frame | ✅ Implemented and tested | 55 of 56 settings change the picture and return it exactly or within one colour step of 255 (4 of them); the icon setting is shown in the inventory instead (`P15`) |
| G22 | brief | Standard rendering mode | render | Pixel-equal to the core's own picture | ✅ Implemented and tested | Final package: `G22` 32/0 + 14 measurements |
| P01 | 2:00 | Automatic game identification | profile | WW gets its profile; another game does not | ✅ Implemented and tested | Final package: `P01` 31/0 |
| P02 | 1:36 | Profile: control mappings | profile | Mapping applied | ✅ Implemented and tested | Final package: `P02` 11/0 |
| P03 | 1:36 | Profile: camera settings | profile | Camera values applied | ✅ Implemented and tested | Final package: `P03` 2/0 + 3 measurements |
| P04 | 1:37 | Profile: graphics presets | profile | Effective settings come from the profile | 🔵 Implemented but unverified | Final package: P04 not run |
| P05 | 1:37 | Profile: code patches | profile/core | Patch changes memory in game | ✅ Implemented and tested | Final package: `P05` 3/0 + 7 measurements |
| P06 | 1:38 | Profile: texture filter rules | profile/fx | Rule applied to a matching texture | ✅ Implemented and tested | Final package: `P06` 4/0 + 3 measurements |
| P07 | 1:38 | Profile: model smoothing rules | profile/scene | Rule applied | ✅ Implemented and tested | Final package: `P07` 2/0 + 2 measurements |
| P08 | 1:39 | Profile: replacement models | profile/scene | Replacement visible | ✅ Implemented and tested | Final package: `gfx_replacements` on/off mean 10.3529, back 0.0000/0 |
| P09 | 1:39 | Profile: fonts | profile/render | Font from the user's ROM visible | ✅ Implemented and tested | Final package: `gfx_hires_font` on/off mean 0.3893, back 0.0000/0 |
| P10 | 1:44 | Packs built locally from the user's ROM | profile | Pack built with progress, ROM hash unchanged | ✅ Implemented and tested | Final package: `P10` 5/0 + 4 measurements |
| P11 | 2:03 | Loading stages: models, textures, booting | profile/core | Screenshot while loading | 🔵 Implemented but unverified | Final package: E08 not run |
| P12 | 2:08 | Texture injection: sky detail of the upper screen in the main view | profile/render | Night scene on/off | ✅ Implemented and tested | Final package: `disp_compose` on/off mean 0.0380, back 0.0000/0 |
| P13 | 2:13 | Distance-based ambient occlusion replaces baked vertex shading | fx | Matched on/off | ✅ Implemented and tested | Final package: `gfx_vertex_ao` on/off mean 0.8528, back 0.0000/0 |
| P14 | 2:21 | Connected screens joined in one widescreen scene | profile/render | Composition visible | ✅ Implemented and tested | Final package: `P14` 20/0 + 11 measurements |
| P15 | 2:22 | Enhanced inventory and item icons | profile | Matched on/off | 🟡 Partially implemented | Icons with artwork in the ROM are redrawn and switching back is exact; icons without it look blockier than with the option off |
| P16 | 2:28 | Tree replacement with original artwork | profile/scene | Matched on/off in game | 🔵 Implemented but unverified | Not repeated on the final package. Passed on the build of the same morning, before the last changes: `P16` 15/0 |
| P17 | 2:33 | Billboards replaced by solid models | scene | Matched on/off in game | ✅ Implemented and tested | Final package: `gfx_billboards` on/off mean 0.9997, back 0.0000/0 |
| P18 | brief | Profiles reusable; switching games; disabling restores standard | profile | Switch WW, homebrew, WW; disable | ✅ Implemented and tested | Final package: `gate` 20/0; `P02` 11/0 |
| P19 | brief | Original ROM untouched | all | SHA-256 before and after | ✅ Implemented and tested | SHA-256 of the ROM unchanged; melonDS source identical to the copy made in the first round |
| R01 | 2:43 | Clip = starting state + every input | replay | Clip file content; replays exactly | ✅ Implemented and tested | Final package: `R01` 31/0 |
| R02 | brief | Same game state after straight play, backward and forward seek | replay | Hashes equal at the same frames | 🟡 Partially implemented | Straight play, backward and forward jumps and single steps give identical game states (40 checks). The picture differs at shadow edges after a jump (3.7 % of the pixels) |
| R03 | 2:44 | Replay library with thumbnails | replay/ui2 | Screenshot | ✅ Implemented and tested | Final package: `replay` 26/0 |
| R04 | 2:46 | Timeline, scrubbing, pause, resume, seek, step | replay/ui2 | Driven in the packaged app | ✅ Implemented and tested | Final package: `replay` 26/0 |
| R05 | 2:49 | Free replay camera while paused | replay/render | Matched frames, state unchanged | ✅ Implemented and tested | Final package: `export` 9/0 |
| R06 | 2:51 | Camera keyframes with smooth movement | replay | Key added, playback moves the camera | ✅ Implemented and tested | Final package: `R06` 15/0 + 6 measurements |
| R07 | 2:53 | Export a playable video with camera movement | replay | File plays in another decoder; camera matches | ✅ Implemented and tested | Final package: `R07` 19/0 + 14 measurements |
| R08 | brief | Export timing and audio sync | replay | Audio and video lengths within one frame; constant fps | ✅ Implemented and tested | Final package: `R08` 12/0 + 11 measurements |
| R09 | 2:44 | Export options: picture, size, 60 fps, include game UI | replay/ui2 | Options change the output | ✅ Implemented and tested | Final package: `R09` 35/0 + 14 measurements |
| U01 | brief | Real translucency (system backdrop) | lead/ui | Packaged app on Windows 11 | ✅ Implemented and tested | Final package: `U01` 12/0 + 5 measurements |
| U02 | brief | Background blur, refraction, highlights, reflections | ui | Screenshot | ✅ Implemented and tested | Final package: `U02` 5/0 + 9 measurements |
| U03 | brief | Soft shadows, depth, rounded panels, floating toolbars | ui | Screenshot | ✅ Implemented and tested | Final package: `U03` 5/0 + 16 measurements |
| U04 | brief | Spring motion, animated switches, sliders, segments | ui | Frame sequence | ✅ Implemented and tested | Final package: `U04` 82/0 + 4 measurements |
| U05 | brief | Loading screen | ui | Screenshot | ✅ Implemented and tested | Final package: `gate` 20/0 |
| U06 | brief | Hover, focus, pressed, selected states | ui | Screenshots | ✅ Implemented and tested | Final package: `U06` 2/0 + 7 measurements |
| U07 | brief | Light and dark themes | ui | Screenshots | ✅ Implemented and tested | Final package: `U07` 94/0 + 40 measurements |
| U08 | brief | Responsive resizing | ui | 480x640 to 2560x1440 screenshots | 🔵 Implemented but unverified | Final package: U08 not run |
| U09 | 0:12 | Tabs: games, states, clips, display, graphics, sound, controls, profile, system | ui | All open, all controls bound | 🔵 Implemented but unverified | Final package: U09A not run; U09B not run; U09C not run |
| U10 | 0:12 | Cheats (from the reference tab bar) | core/ui | Action Replay code toggles in game | 🔵 Implemented but unverified | Final package: U10 not run |
| U11 | 0:12 | Packs and assets (from the reference tab bar) | profile/ui | Pack list and rebuild | 🔵 Implemented but unverified | Final package: U11 not run |
| U12 | 0:14 | ROM info, reset, stop, import save | ui/core | Each action works | 🔵 Implemented but unverified | Final package: U12 not run |
| U13 | brief | Original name, logo and icon | ui | Assets, exe icon | 🔵 Implemented but unverified | Final package: U13 not run |
| X01 | brief | Portable package runs from a fresh folder | lead | Launch outside the build tree with a clean PATH | ✅ Implemented and tested | Final package: `gate` 20/0 |
| X02 | brief | Licences, source, build instructions | lead | Files present; rebuild documented | 🔵 Implemented but unverified | Final package: X02 not run |
| X03 | brief | Performance measured | lead | Frame rate, frame time, hardware table | 🔵 Implemented but unverified | Final package: X03 not run |
| X05 | owner | GBA slot: GBA game, Memory Expansion Pak, Rumble Pak | core/ui | Homebrew program reads each accessory; save written back; bad files refused | 🔵 Implemented but unverified | Not repeated on the final package. Passed on the build of the same morning, before the last changes: `X05` 90/0 + 15 measurements |
| LIGHT | trailer | Low sun with long shadows, shading per pixel, day and night light | fx | Each part off and on again on one frozen frame | ✅ Implemented and tested | Final package: `LIGHT` 20/0 + 45 measurements |
| EDGES | trailer | Smooth outlines on every surface, automatic 3D resolution | render | Share of smooth crossings measured; no blank picture on a change | 🔵 Implemented but unverified | Not repeated on the final package. Passed on the build of the same morning, before the last changes: `EDGES` 27/0 + 16 measurements |
| MOTION | owner | Even motion at the refresh rate of the screen | scene/app | Steps of ground, trees and player measured during a walk | 🔵 Implemented but unverified | Not repeated on the final package. Passed on the build of the same morning, before the last changes: `MOTION` 10/0 |
| SPEED | owner | Speed at 2560x1440 with the owner's settings | render | Frame rate and evenness, old and new way in one run | 🟡 Partially implemented | 2560x1440 with 8x resolution and 8x smoothing: 166 to 169 fps standing, 159 walking (before: 112 to 127); below the target of 178. 180 fps with 4x and 4x. Hidden test window |
| RT | owner | Ray tracing (experimental, off by default) | fx | Each mode changes the picture, stands still, off returns the same picture | 🔵 Implemented but unverified | Final package: RT not run; RTV not run |
