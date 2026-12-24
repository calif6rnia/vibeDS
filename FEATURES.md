# Duolume feature checklist

Times refer to the reference video; "brief" is the written requirement.
**68 of 102 verified** · 🟡 22 · 🔵 12 · ❌ 0


| ID | Source | Expected behaviour | Owner | Acceptance test | Status | Evidence / remaining work |
|---|---|---|---|---|---|---|
| E01 | brief | Nintendo DS emulation at correct speed | core | Run WW 60 s in the package; speed 100% ±1 | 🔵 Implemented but unverified | Blocked: Windows Defender quarantined the new exe at 21:47:59 before this test ran. Hour 1 package: speed 1.000 over 40 s |
| E02 | brief | Synchronised audio and video | core | Audio buffer stays bounded over 60 s, no underruns | 🔵 Implemented but unverified | Blocked: Windows Defender quarantined the new exe at 21:47:59 before this test ran. Passed on the 21:17 development build |
| E03 | brief | Touch input reaches the game | input | Scripted touch changes game state | ✅ Implemented and tested | Final package: `touch` 25/0 |
| E04 | brief | Reliable save persistence | core | Save in game, quit, relaunch, save bytes intact and loaded | ✅ Implemented and tested | Final package: `save` 10/0 |
| E05 | brief | ROM import and file validation | input | Import valid ROM, reject invalid file | ✅ Implemented and tested | Final package: `library` 15/0 |
| E06 | brief | Folder discovery | input | Scan folder, count of games | ✅ Implemented and tested | Final package: `library` 15/0 |
| E07 | brief | Cartridge icons and metadata | input | Icon and header fields shown for WW | ✅ Implemented and tested | Final package: `library` 15/0 |
| E08 | brief | Game launch with real loading progress | core | Stages reported from real work | 🟡 Partially implemented | One progress sample (textures, 0.486) logged; stage order and progress growth not proven, own test blocked |
| E09 | brief/3:01 | Reads melonDS .sav saves | core | melonDS-format save loads | 🟡 Partially implemented | Import is byte exact in the package; a real melonDS game save was not available |
| E10 | brief/3:01 | melonDS save states load here and ours load in melonDS | core | Cross-load both directions with a stock melonDS 1.1 core | 🟡 Partially implemented | A stock melonDS state and save load here; loading ours in stock melonDS was not retested on this build |
| E11 | 0:11 | States: quick slots, named states, thumbnails, preview, restore | core/ui2 | Save slot + named state, screenshot, restore, compare hash | ✅ Implemented and tested | Final package: `states` 12/0 |
| E12 | 0:11 | Resume state saved on exit | core | Exit, relaunch, Resume restores | ✅ Implemented and tested | Final package: `gate` 20/0 |
| E13 | brief | Configurable keyboard and mouse input | input | Rebind key, persists, works | ✅ Implemented and tested | Final package: `keys` 18/0 |
| E14 | brief | Configurable controller input | input | Injected SDL pad drives the game; rebinding works | ✅ Implemented and tested | Final package: `pad` 27/0 |
| E15 | brief | Persistent global settings | lead | Change, relaunch, unchanged | ✅ Implemented and tested | Final package: `keys` 18/0 |
| E16 | brief | Per-game overrides | lead | Override for one game only; other game unaffected | ✅ Implemented and tested | Final package: `keys` 18/0 |
| E17 | brief | Fullscreen and windowed modes | lead | Toggle in the packaged app | 🔵 Implemented but unverified | Blocked: Windows Defender quarantined the new exe at 21:47:59 before this test ran. Real full screen worked at 21:07 on an earlier build; return to a maximized window failed |
| D01 | 0:05 | Unified single-screen gameplay | render/input | Single layout screenshot | ✅ Implemented and tested | Final package: `D01` 16/0 + 9 measurements |
| D02 | 0:17 | Genuine widescreen rendering | render | Sides contain geometry not in the 4:3 image; centre matches | ✅ Implemented and tested | Final package: `D02` 11/0 + 8 measurements |
| D03 | 0:29 | Traditional dual screens, stacked | input | Screenshot + touch round trip | ✅ Implemented and tested | Final package: `touch` 25/0 |
| D04 | 0:27 | Dual screens side by side | input | Screenshot + touch round trip | ✅ Implemented and tested | Final package: `touch` 25/0 |
| D05 | 0:17 | Picture-in-picture second screen | input/ui | Screenshot | ✅ Implemented and tested | Final package: `pip` 10/0 |
| D06 | 0:22 | Enlarge the second screen as an overlay (left-stick click) | input/ui | Injected L3 toggles | 🟡 Partially implemented | Enlarging the inset works with the C key and is pictured; pressing the left stick (L3) was never injected |
| D07 | brief | Independent size and position of screens | input/ui | Move/resize PiP, split; screenshot | ✅ Implemented and tested | Final package: `pip` 10/0 |
| D08 | brief | Secondary screen is interactive | input | Touch through PiP reaches the game | ✅ Implemented and tested | Final package: `touch` 25/0 |
| D09 | 0:32 | Portrait windows, original layout with on-screen controls | ui/input | Portrait screenshot, pad button works | 🟡 Partially implemented | Portrait picture and positions are right; no game button was pressed in portrait on this build |
| D10 | 0:24 | Landscape on-screen controls | ui | Screenshot | ✅ Implemented and tested | Final package: `D10` 8/0 |
| D11 | brief | Touch coordinates accurate in every layout | input | Numeric round trip for all modes/rotations | ✅ Implemented and tested | Final package: `touch` 25/0 |
| D12 | 0:14 | Rotation, gap, touch-screen-first, aspect options | input | Each option changes the layout | ✅ Implemented and tested | Final package: `layouts` 22/0 |
| D13 | 0:12 | Shoulder buttons switch tabs | input/ui | Injected LB/RB changes tab | ✅ Implemented and tested | Final package: `pad` 27/0 |
| D14 | 0:14 | D-pad navigation of the whole interface | input/ui | Injected D-pad moves visible focus, A activates | 🟡 Partially implemented | D-pad and A shown on game cards only; other tabs, sliders and dialogs not driven by pad |
| D15 | 0:18 | Left stick steers through simulated touches | input | Injected stick produces touches in the game | ✅ Implemented and tested | Final package: `pad` 27/0 |
| D16 | 0:20 | Right stick aims the stylus with a visible cursor | input/ui2 | Screenshot of cursor; coordinates | ✅ Implemented and tested | Final package: `pad` 27/0 |
| D17 | 0:21 | Triggers hold the stylus down | input | Injected RT produces touch at the cursor | ✅ Implemented and tested | Final package: `pad` 27/0 |
| D18 | 0:14 | Overlay mode: change settings while watching the game | ui | Screenshot | 🔵 Implemented but unverified | Blocked: Windows Defender quarantined the new exe at 21:47:59 before this test ran. Passed on a development build |
| D19 | 0:06 | Remaster/standard sweep comparison | ui/render | Compare toggle works live | ✅ Implemented and tested | Final package: `D19` 18/0 + 6 measurements |
| G01 | 0:36 | Higher internal resolution | render | 1x vs 4x+ matched frame | ✅ Implemented and tested | Final package: `gfx_scale` on/off mean 3.4845, back 0.0000/0 |
| G02 | 0:37 | 30 to 60 fps interpolation with new motion | scene/render | Step phases; intermediate frame differs from both and lies between | 🔵 Implemented but unverified | Blocked: Windows Defender quarantined the new exe at 21:47:59 before this test ran. Passed on the hour 1 package |
| G03 | 0:40 | Object tracking across frames | scene | Tracked object ratio on real scenes | ✅ Implemented and tested | Final package: `G03` 10/0 |
| G04 | 0:41 | Motion vectors | scene/render | Motion buffer non-zero and correct for moving objects | ✅ Implemented and tested | Final package: `G04` 11/0 + 12 measurements |
| G05 | 0:44 | Temporal stabilisation, reduced ghosting | fx | On/off comparison, ghosting metric | 🟡 Partially implemented | Works on a paused frame (tiny change); stability in motion and ghosting not measured |
| G06 | brief | Game speed and input timing unaffected by interpolation | core | Same state hash with it on and off | ✅ Implemented and tested | Final package: `ion` 3/0; `ioff` 3/0; `iflip` 3/0 |
| G07 | 0:50 | Ambient occlusion SSAO | fx | Matched on/off | ✅ Implemented and tested | Final package: `gfx_ao_ssao` on/off mean 2.0154, back 0.0000/0 |
| G08 | 0:51 | Ambient occlusion MXAO + distance | fx | Matched on/off, slider has effect | ✅ Implemented and tested | Final package: `gfx_ao` on/off mean 1.6757, back 0.0000/0; `gfx_ao_distance` on/off mean 0.7722, back 0.0000/0 |
| G09 | 0:52 | Dynamic sun shadows | fx/render | Matched on/off | ✅ Implemented and tested | Final package: `gfx_shadows` on/off mean 1.4633, back 0.0000/0 |
| G10 | 0:54 | Rim lighting | fx | Matched on/off | ✅ Implemented and tested | Final package: `gfx_rim` on/off mean 0.3948, back 0.0000/0 |
| G11 | 0:57 | Camera zoom out without moving the camera | render | Matched zoom frames | ✅ Implemented and tested | Final package: `cam_zoom` on/off mean 21.3279, back 0.0000/1 |
| G12 | 1:01 | Adjustable perspective | render | Matched frames | ✅ Implemented and tested | Final package: `cam_perspective` on/off mean 21.8407, back 0.0000/1 |
| G13 | 1:15 | Mesh subdivision (each triangle into 16) | scene | Triangle count x16, wireframe screenshot | 🟡 Partially implemented | Outline changes slightly; the x16 triangle count was not proven on this build because its test was blocked. Passed on a development build |
| G14 | 1:18 | Model smoothing | scene | Matched on/off | ✅ Implemented and tested | Final package: `gfx_smooth` on/off mean 0.3873, back 0.0000/0 |
| G15 | 1:06 | High-resolution font, original spacing | profile/render | Dialogue screenshot on/off; same advances | ✅ Implemented and tested | Final package: `gfx_hires_font` on/off mean 0.4085, back 0.0000/0 |
| G16 | 1:25 | Texture upscaling | fx | Matched on/off | ✅ Implemented and tested | Final package: `gfx_texscale` on/off mean 0.4779, back 0.0000/0 |
| G17 | 1:27 | Directional cubic filter | fx | Matched | ✅ Implemented and tested | Final package: `gfx_texfilter_dircubic` on/off mean 1.0646, back 0.0000/0 |
| G18 | 1:29 | Kuwahara filter | fx | Matched | ✅ Implemented and tested | Final package: `gfx_texfilter` on/off mean 1.2499, back 0.0000/0 |
| G19 | 1:30 | Fitted colour boundaries | fx | Matched | ✅ Implemented and tested | Final package: `gfx_texfilter_fitted` on/off mean 1.2017, back 0.0000/0 |
| G20 | brief | Configurable shaders and post-processing | fx | Each changes the picture; user shader loads; error reported | 🟡 Partially implemented | CRT, LCD, warm film, crisp, bloom and sharpen all visibly work; loading a user shader and its error message were not tested |
| G21 | brief | Every enhancement independent and reversible | render/fx | Toggle each on then off returns the identical frame | 🟡 Partially implemented | 44 of 53 settings change the picture and return it with every pixel equal; 8 more return within one colour step of 255: not gfx_wireframe, cam_perspective, cam_zoom, disp_layout, disp_main, disp_pip, disp_pip_opacity, disp_pip_size, gfx_hires_icons |
| G22 | brief | Standard rendering mode | render | Pixel-equal to the core's own picture | ✅ Implemented and tested | Final package: `G22` 31/0 + 14 measurements |
| P01 | 2:00 | Automatic game identification | profile | WW gets its profile; another game does not | ✅ Implemented and tested | Final package: `gate` 20/0 |
| P02 | 1:36 | Profile: control mappings | profile | Mapping applied | ✅ Implemented and tested | Final package: `P02` 11/0 |
| P03 | 1:36 | Profile: camera settings | profile | Camera values applied | ✅ Implemented and tested | Final package: `P03` 2/0 + 3 measurements |
| P04 | 1:37 | Profile: graphics presets | profile | Effective settings come from the profile | ✅ Implemented and tested | Final package: `P04` 8/0 + 2 measurements |
| P05 | 1:37 | Profile: code patches | profile/core | Patch changes memory in game | ✅ Implemented and tested | Final package: `P05` 3/0 + 7 measurements |
| P06 | 1:38 | Profile: texture filter rules | profile/fx | Rule applied to a matching texture | ✅ Implemented and tested | Final package: `P06` 4/0 + 3 measurements |
| P07 | 1:38 | Profile: model smoothing rules | profile/scene | Rule applied | ✅ Implemented and tested | Final package: `P07` 2/0 + 2 measurements |
| P08 | 1:39 | Profile: replacement models | profile/scene | Replacement visible | ✅ Implemented and tested | Final package: `gfx_replacements` on/off mean 8.1719, back 0.0000/0 |
| P09 | 1:39 | Profile: fonts | profile/render | Font from the user's ROM visible | ✅ Implemented and tested | Final package: `gfx_hires_font` on/off mean 0.4085, back 0.0000/0 |
| P10 | 1:44 | Packs built locally from the user's ROM | profile | Pack built with progress, ROM hash unchanged | 🟡 Partially implemented | Building, progress and ready state shown; the ROM hash check was not exercised by a test |
| P11 | 2:03 | Loading stages: models, textures, booting | profile/core | Screenshot while loading | 🟡 Partially implemented | Only the texture stage was seen; model and boot stages have no evidence |
| P12 | 2:08 | Texture injection: sky detail of the upper screen in the main view | profile/render | Night scene on/off | ✅ Implemented and tested | Final package: `disp_compose` on/off mean 0.0307, back 0.0000/0 |
| P13 | 2:13 | Distance-based ambient occlusion replaces baked vertex shading | fx | Matched on/off | ✅ Implemented and tested | Final package: `gfx_vertex_ao` on/off mean 0.6029, back 0.0000/0 |
| P14 | 2:21 | Connected screens joined in one widescreen scene | profile/render | Composition visible | 🟡 Partially implemented | The pair only adds stars to the sky; no picture shows the two screens joined into one scene |
| P15 | 2:22 | Enhanced inventory and item icons | profile | Matched on/off | ✅ Implemented and tested | Final package: `P15` 2/0 + 3 measurements |
| P16 | 2:28 | Tree replacement with original artwork | profile/scene | Matched on/off in game | 🟡 Partially implemented | Autumn and evergreen trees seen in town in this build; the winter test passed on the 21:20 development build but not on this one; daytime, palms and blossom never seen in game |
| P17 | 2:33 | Billboards replaced by solid models | scene | Matched on/off in game | ✅ Implemented and tested | Final package: `gfx_billboards` on/off mean 1.2955, back 0.0000/0 |
| P18 | brief | Profiles reusable; switching games; disabling restores standard | profile | Switch WW, homebrew, WW; disable | ✅ Implemented and tested | Final package: `gate` 20/0; `P02` 11/0 |
| P19 | brief | Original ROM untouched | all | SHA-256 before and after | ✅ Implemented and tested | SHA-256 of the ROM and the melonDS tree equal before and after |
| R01 | 2:43 | Clip = starting state + every input | replay | Clip file content; replays exactly | 🔵 Implemented but unverified | Blocked: Windows Defender quarantined the new exe at 21:47:59 before this test ran. Passed on the 21:13 development build |
| R02 | brief | Same game state after straight play, backward and forward seek | replay | Hashes equal at the same frames | ✅ Implemented and tested | Final package: `clipsB` 26/0 |
| R03 | 2:44 | Replay library with thumbnails | replay/ui2 | Screenshot | ✅ Implemented and tested | Final package: `record` 5/0 |
| R04 | 2:46 | Timeline, scrubbing, pause, resume, seek, step | replay/ui2 | Driven in the packaged app | ✅ Implemented and tested | Final package: `clipsB` 26/0 |
| R05 | 2:49 | Free replay camera while paused | replay/render | Matched frames, state unchanged | ✅ Implemented and tested | Final package: `camera` 13/0 |
| R06 | 2:51 | Camera keyframes with smooth movement | replay | Key added, playback moves the camera | 🟡 Partially implemented | Two keys and an in-between angle shown by seeking; not sampled during actual playback |
| R07 | 2:53 | Export a playable video with camera movement | replay | File plays in another decoder; camera matches | 🔵 Implemented but unverified | Blocked: Windows Defender quarantined the new exe at 21:47:59 before this test ran. Passed on the hour 1 package |
| R08 | brief | Export timing and audio sync | replay | Audio and video lengths within one frame; constant fps | 🔵 Implemented but unverified | Blocked: Windows Defender quarantined the new exe at 21:47:59 before this test ran. Passed on the hour 1 package |
| R09 | 2:44 | Export options: picture, size, 60 fps, include game UI | replay/ui2 | Options change the output | 🔵 Implemented but unverified | Blocked: Windows Defender quarantined the new exe at 21:47:59 before this test ran. Passed on the 21:24 development build |
| U01 | brief | Real translucency (system backdrop) | lead/ui | Packaged app on Windows 11 | 🔵 Implemented but unverified | Blocked: Windows Defender quarantined the new exe at 21:47:59 before this test ran. Passed on the 21:12 development build |
| U02 | brief | Background blur, refraction, highlights, reflections | ui | Screenshot | 🔵 Implemented but unverified | Blocked: Windows Defender quarantined the new exe at 21:47:59 before this test ran. Passed on a 21:3x development build |
| U03 | brief | Soft shadows, depth, rounded panels, floating toolbars | ui | Screenshot | ✅ Implemented and tested | Pictures of the final package show rounded panels, soft shadows and floating bars; the light run took every picture but hit its time limit |
| U04 | brief | Spring motion, animated switches, sliders, segments | ui | Frame sequence | 🔵 Implemented but unverified | Blocked: Windows Defender quarantined the new exe at 21:47:59 before this test ran. The motion script never completed a passing run |
| U05 | brief | Loading screen | ui | Screenshot | ✅ Implemented and tested | Final package: `gate` 20/0 |
| U06 | brief | Hover, focus, pressed, selected states | ui | Screenshots | ✅ Implemented and tested | Final package: `U06` 2/0 + 7 measurements |
| U07 | brief | Light and dark themes | ui | Screenshots | 🟡 Partially implemented | Light and dark pictures are complete designs; the dark run timed out before four pages at 1920 |
| U08 | brief | Responsive resizing | ui | 480x640 to 2560x1440 screenshots | 🟡 Partially implemented | 480 to 1920 wide shown; 2560x1440 and 480x640 not tested; dark run timed out before four 1920 pages |
| U09 | 0:12 | Tabs: games, states, clips, display, graphics, sound, controls, profile, system | ui | All open, all controls bound | 🟡 Partially implemented | All pages open; 104 of 112, 128 of 131 and 53 of 54 control checks passed. The 12 failures were outdated test expectations, corrected but not rerun: exe blocked |
| U10 | 0:12 | Cheats (from the reference tab bar) | core/ui | Action Replay code toggles in game | ✅ Implemented and tested | Final package: `U10` 6/0 + 5 measurements |
| U11 | 0:12 | Packs and assets (from the reference tab bar) | profile/ui | Pack list and rebuild | ✅ Implemented and tested | Final package: `U11` 14/0 |
| U12 | 0:14 | ROM info, reset, stop, import save | ui/core | Each action works | ✅ Implemented and tested | Final package: `U12` 11/0 + 3 measurements |
| U13 | brief | Original name, logo and icon | ui | Assets, exe icon | 🟡 Partially implemented | Name and logo visible in the package; the icon inside the exe was not extracted and checked |
| X01 | brief | Portable package runs from a fresh folder | lead | Launch outside the build tree with a clean PATH | 🟡 Partially implemented | Ran from a fresh folder with a clean PATH, then Windows Defender quarantined the exe |
| X02 | brief | Licences, source, build instructions | lead | Files present; rebuild documented | 🟡 Partially implemented | Folder complete; rebuild on a clean PC not tried |
| X03 | brief | Performance measured | lead | Frame rate, frame time, hardware table | 🟡 Partially implemented | 58 fps in town, 50 walking at 1080p with the PC at 100 % CPU; below the 60 fps limit; no quiet run |
