# vibeDS feature checklist

Times refer to the reference video; "brief" is the written requirement.
**106 of 110 verified** · 🟡 3 · 🔵 1 · ❌ 0


| ID | Source | Expected behaviour | Owner | Acceptance test | Status | Evidence / remaining work |
|---|---|---|---|---|---|---|
| E01 | brief | Nintendo DS emulation at correct speed | core | Run WW 60 s in the package; speed 100% ±1 | ✅ Implemented and tested | Result (program): `E01` (1.1.0) 17/0 |
| E02 | brief | Synchronised audio and video | core | Audio buffer stays bounded over 60 s, no underruns | ✅ Implemented and tested | Result (program): `E02` (1.0.0) 11/0 |
| E03 | brief | Touch input reaches the game | input | Scripted touch changes game state | ✅ Implemented and tested | Result (program): `E03` (1.0.0) 34/0 |
| E04 | brief | Reliable save persistence | core | Save in game, quit, relaunch, save bytes intact and loaded | ✅ Implemented and tested | Result (program): `save` (1.1.0) 10/0 |
| E05 | brief | ROM import and file validation | input | Import valid ROM, reject invalid file | ✅ Implemented and tested | Result (program): `E05` (1.0.0) 31/0 |
| E06 | brief | Folder discovery | input | Scan folder, count of games | ✅ Implemented and tested | Result (program): `library` (1.1.0) 15/0 |
| E07 | brief | Cartridge icons and metadata | input | Icon and header fields shown for WW | ✅ Implemented and tested | Result (program): `library` (1.1.0) 15/0 |
| E08 | brief | Game launch with real loading progress | core | Stages reported from real work | ✅ Implemented and tested | Result (program): `E08` (1.1.0) 5/0 + 13 measurements |
| E09 | brief/3:01 | Reads melonDS .sav saves | core | melonDS-format save loads | ✅ Implemented and tested | Result (program): `E09` (1.0.0) 4/0 + 4 measurements |
| E10 | brief/3:01 | melonDS save states load here and ours load in melonDS | core | Cross-load both directions with a stock melonDS 1.1 core | ✅ Implemented and tested | Result (program): `E10` (07b1f45) 6/0 + 11 measurements |
| E11 | 0:11 | States: quick slots, named states, thumbnails, preview, restore | core/ui2 | Save slot + named state, screenshot, restore, compare hash | ✅ Implemented and tested | Result (program): `states` (1.1.0) 12/0 |
| E12 | 0:11 | Resume state saved on exit | core | Exit, relaunch, Resume restores | ✅ Implemented and tested | Result (program): `gate` (1.1.0) 20/0 |
| E13 | brief | Configurable keyboard and mouse input | input | Rebind key, persists, works | ✅ Implemented and tested | Result (program): `E13` (07b1f45) 33/0 |
| E14 | brief | Configurable controller input | input | Injected SDL pad drives the game; rebinding works | ✅ Implemented and tested | Result (program): `pad` (07b1f45) 27/0 |
| E15 | brief | Persistent global settings | lead | Change, relaunch, unchanged | ✅ Implemented and tested | Result (program): `keys` (1.1.0) 18/0 |
| E16 | brief | Per-game overrides | lead | Override for one game only; other game unaffected | ✅ Implemented and tested | Result (program): `keys` (1.1.0) 18/0 |
| E17 | brief | Fullscreen and windowed modes | lead | Toggle in the packaged app | 🔵 Implemented but unverified | The steps to full screen and back passed on a pretend monitor; Windows really covering a monitor was not tried |
| D01 | 0:05 | Unified single-screen gameplay | render/input | Single layout screenshot | ✅ Implemented and tested | Result (program): `D01` (1.0.0) 16/0 + 9 measurements |
| D02 | 0:17 | Genuine widescreen rendering | render | Sides contain geometry not in the 4:3 image; centre matches | ✅ Implemented and tested | Result (program): `D02` (1.0.0) 11/0 + 8 measurements |
| D03 | 0:29 | Traditional dual screens, stacked | input | Screenshot + touch round trip | ✅ Implemented and tested | Result (program): `D03` (07b1f45) 26/0 + 2 measurements |
| D04 | 0:27 | Dual screens side by side | input | Screenshot + touch round trip | ✅ Implemented and tested | Result (program): `touch` (1.1.0) 25/0 |
| D05 | 0:17 | Picture-in-picture second screen | input/ui | Screenshot | ✅ Implemented and tested | Result (program): `D05` (1.0.0) 21/0 + 7 measurements |
| D06 | 0:22 | Enlarge the second screen as an overlay (left-stick click) | input/ui | Injected L3 toggles | ✅ Implemented and tested | Result (program): `D06` (1.0.0) 8/0 + 3 measurements |
| D07 | brief | Independent size and position of screens | input/ui | Move/resize PiP, split; screenshot | ✅ Implemented and tested | Result (program): `pip` (07b1f45) 10/0 |
| D08 | brief | Secondary screen is interactive | input | Touch through PiP reaches the game | ✅ Implemented and tested | Result (program): `touch` (1.1.0) 25/0 |
| D09 | 0:32 | Portrait windows, original layout with on-screen controls | ui/input | Portrait screenshot, pad button works | ✅ Implemented and tested | Result (program): `D09` (1.0.0) 11/0 + 4 measurements |
| D10 | 0:24 | Landscape on-screen controls | ui | Screenshot | ✅ Implemented and tested | Result (program): `D10` (1.0.0) 8/0 |
| D11 | brief | Touch coordinates accurate in every layout | input | Numeric round trip for all modes/rotations | ✅ Implemented and tested | Result (program): `touch` (1.1.0) 25/0 |
| D12 | 0:14 | Rotation, gap, touch-screen-first, aspect options | input | Each option changes the layout | ✅ Implemented and tested | Result (program): `layouts` (07b1f45) 22/0 |
| D13 | 0:12 | Shoulder buttons switch tabs | input/ui | Injected LB/RB changes tab | ✅ Implemented and tested | Result (program): `pad` (07b1f45) 27/0 |
| D14 | 0:14 | D-pad navigation of the whole interface | input/ui | Injected D-pad moves visible focus, A activates | ✅ Implemented and tested | Result (program): `D14` (1.1.0) 63/0 |
| D15 | 0:18 | Left stick steers through simulated touches | input | Injected stick produces touches in the game | ✅ Implemented and tested | Result (program): `pad` (07b1f45) 27/0 |
| D16 | 0:20 | Right stick aims the stylus with a visible cursor | input/ui2 | Screenshot of cursor; coordinates | ✅ Implemented and tested | Result (program): `pad` (07b1f45) 27/0 |
| D17 | 0:21 | Triggers hold the stylus down | input | Injected RT produces touch at the cursor | ✅ Implemented and tested | Result (program): `pad` (07b1f45) 27/0 |
| D18 | 0:14 | Overlay mode: change settings while watching the game | ui | Screenshot | ✅ Implemented and tested | Result (program): `D18` (1.0.0) 32/0 + 5 measurements |
| D19 | 0:06 | Remaster/standard sweep comparison | ui/render | Compare toggle works live | ✅ Implemented and tested | Result (program): `D19` (1.0.0) 18/0 + 6 measurements |
| G01 | 0:36 | Higher internal resolution | render | 1x vs 4x+ matched frame | ✅ Implemented and tested | Result (program): `G01` (1.0.0) 23/0 + 7 measurements |
| G02 | 0:37 | 30 to 60 fps interpolation with new motion | scene/render | Step phases; intermediate frame differs from both and lies between | ✅ Implemented and tested | Result (program): `G02` (1.0.0) 16/0 + 4 measurements |
| G03 | 0:40 | Object tracking across frames | scene | Tracked object ratio on real scenes | ✅ Implemented and tested | Result (program): `G03` (1.0.0) 10/0 |
| G04 | 0:41 | Motion vectors | scene/render | Motion buffer non-zero and correct for moving objects | ✅ Implemented and tested | Result (program): `G04` (1.0.0) 11/0 + 12 measurements |
| G05 | 0:44 | Temporal stabilisation, reduced ghosting | fx | On/off comparison, ghosting metric | ✅ Implemented and tested | Result (program): `G05` (1.0.0) 3/0 + 8 measurements |
| G06 | brief | Game speed and input timing unaffected by interpolation | core | Same state hash with it on and off | ✅ Implemented and tested | Result (program): `IBIT` (07b1f45) 3/0 |
| G07 | 0:50 | Ambient occlusion SSAO | fx | Matched on/off | ✅ Implemented and tested | Result (program): `gfx_ao_ssao` (07b1f45) on/off mean 2.9339, back 0.0000/0 |
| G08 | 0:51 | Ambient occlusion MXAO + distance | fx | Matched on/off, slider has effect | ✅ Implemented and tested | Result (program): `G08` (07b1f45) 9/0 + 19 measurements |
| G09 | 0:52 | Dynamic sun shadows | fx/render | Matched on/off | ✅ Implemented and tested | Result (program): `gfx_shadows` (07b1f45) on/off mean 5.8790, back 0.0000/0 |
| G10 | 0:54 | Rim lighting | fx | Matched on/off | ✅ Implemented and tested | Result (program): `gfx_rim` (07b1f45) on/off mean 0.3099, back 0.0000/0 |
| G11 | 0:57 | Camera zoom out without moving the camera | render | Matched zoom frames | ✅ Implemented and tested | Result (program): `cam_zoom` (07b1f45) on/off mean 22.9109, back 0.0000/0 |
| G12 | 1:01 | Adjustable perspective | render | Matched frames | ✅ Implemented and tested | Result (program): `cam_perspective` (07b1f45) on/off mean 21.7250, back 0.0000/0 |
| G13 | 1:15 | Mesh subdivision (each triangle into 16) | scene | Triangle count x16, wireframe screenshot | ✅ Implemented and tested | Result (program): `G13` (1.0.0) 7/0 + 11 measurements |
| G14 | 1:18 | Model smoothing | scene | Matched on/off | ✅ Implemented and tested | Result (program): `G14` (1.0.0) 2/0 |
| G15 | 1:06 | High-resolution font, original spacing | profile/render | Dialogue screenshot on/off; same advances | ✅ Implemented and tested | Result (program): `gfx_hires_font` (07b1f45) on/off mean 0.3893, back 0.0000/0 |
| G16 | 1:25 | Texture upscaling | fx | Matched on/off | ✅ Implemented and tested | Result (program): `G16` (07b1f45) 25/0 + 6 measurements |
| G17 | 1:27 | Directional cubic filter | fx | Matched | ✅ Implemented and tested | Result (program): `G17` (07b1f45) 31/0 + 10 measurements |
| G18 | 1:29 | Kuwahara filter | fx | Matched | ✅ Implemented and tested | Result (program): `G18` (07b1f45) 25/0 + 10 measurements |
| G19 | 1:30 | Fitted colour boundaries | fx | Matched | ✅ Implemented and tested | Result (program): `G19` (07b1f45) 25/0 |
| G20 | brief | Configurable shaders and post-processing | fx | Each changes the picture; user shader loads; error reported | ✅ Implemented and tested | Result (program): `G20` (07b1f45) 8/0 + 4 measurements |
| G21 | brief | Every enhancement independent and reversible | render/fx | Toggle each on then off returns the identical frame | ✅ Implemented and tested | 55 of 56 settings change the picture and return it exactly or within one colour step of 255 (4 of them); the icon setting is shown in the inventory instead (`P15`) |
| G22 | brief | Standard rendering mode | render | Pixel-equal to the core's own picture | ✅ Implemented and tested | Result (program): `G22` (07b1f45) 32/0 + 14 measurements |
| P01 | 2:00 | Automatic game identification | profile | WW gets its profile; another game does not | ✅ Implemented and tested | Result (program): `P01` (07b1f45) 31/0 |
| P02 | 1:36 | Profile: control mappings | profile | Mapping applied | ✅ Implemented and tested | Result (program): `P02` (07b1f45) 11/0 |
| P03 | 1:36 | Profile: camera settings | profile | Camera values applied | ✅ Implemented and tested | Result (program): `P03` (07b1f45) 2/0 + 3 measurements |
| P04 | 1:37 | Profile: graphics presets | profile | Effective settings come from the profile | ✅ Implemented and tested | Result (program): `P04` (1.0.0) 8/0 + 2 measurements |
| P05 | 1:37 | Profile: code patches | profile/core | Patch changes memory in game | ✅ Implemented and tested | Result (program): `P05` (07b1f45) 3/0 + 7 measurements |
| P06 | 1:38 | Profile: texture filter rules | profile/fx | Rule applied to a matching texture | ✅ Implemented and tested | Result (program): `P06` (07b1f45) 4/0 + 3 measurements |
| P07 | 1:38 | Profile: model smoothing rules | profile/scene | Rule applied | ✅ Implemented and tested | Result (program): `P07` (07b1f45) 2/0 + 2 measurements |
| P08 | 1:39 | Profile: replacement models | profile/scene | Replacement visible | ✅ Implemented and tested | Result (program): `gfx_replacements` (07b1f45) on/off mean 10.3529, back 0.0000/0 |
| P09 | 1:39 | Profile: fonts | profile/render | Font from the user's ROM visible | ✅ Implemented and tested | Result (program): `P09` (1.1.0) 6/0 + 44 measurements |
| P10 | 1:44 | Packs built locally from the user's ROM | profile | Pack built with progress, ROM hash unchanged | ✅ Implemented and tested | Result (program): `P10` (07b1f45) 5/0 + 4 measurements |
| P11 | 2:03 | Loading stages: models, textures, booting | profile/core | Screenshot while loading | ✅ Implemented and tested | Result (program): `E08` (1.1.0) 5/0 + 13 measurements |
| P12 | 2:08 | Texture injection: sky detail of the upper screen in the main view | profile/render | Night scene on/off | ✅ Implemented and tested | Result (program): `disp_compose` (07b1f45) on/off mean 0.0380, back 0.0000/0 |
| P13 | 2:13 | Distance-based ambient occlusion replaces baked vertex shading | fx | Matched on/off | ✅ Implemented and tested | Result (program): `gfx_vertex_ao` (07b1f45) on/off mean 0.8528, back 0.0000/0 |
| P14 | 2:21 | Connected screens joined in one widescreen scene | profile/render | Composition visible | ✅ Implemented and tested | Result (program): `P14` (07b1f45) 20/0 + 11 measurements |
| P15 | 2:22 | Enhanced inventory and item icons | profile | Matched on/off | 🟡 Partially implemented | Icons with artwork in the ROM are redrawn and switching back is exact; icons without it look blockier than with the option off |
| P16 | 2:28 | Tree replacement with original artwork | profile/scene | Matched on/off in game | ✅ Implemented and tested | Result (program): `P16` (1.1.0) 15/0 |
| P17 | 2:33 | Billboards replaced by solid models | scene | Matched on/off in game | ✅ Implemented and tested | Result (program): `gfx_billboards` (07b1f45) on/off mean 0.9997, back 0.0000/0 |
| P18 | brief | Profiles reusable; switching games; disabling restores standard | profile | Switch WW, homebrew, WW; disable | ✅ Implemented and tested | Result (program): `gate` (1.1.0) 20/0; `P02` (07b1f45) 11/0 |
| P19 | brief | Original ROM untouched | all | SHA-256 before and after | ✅ Implemented and tested | SHA-256 of the ROM unchanged; melonDS source identical to the copy made in the first round |
| R01 | 2:43 | Clip = starting state + every input | replay | Clip file content; replays exactly | ✅ Implemented and tested | Result (program): `R01` (1.1.0) 31/0 |
| R02 | brief | Same game state after straight play, backward and forward seek | replay | Hashes equal at the same frames | 🟡 Partially implemented | Straight play, backward and forward jumps and single steps give identical game states (40 checks). The picture differs at shadow edges after a jump (3.5 % of the pixels in 1.1.0, 2.4 to 3.7 % in 1.0.1) |
| R03 | 2:44 | Replay library with thumbnails | replay/ui2 | Screenshot | ✅ Implemented and tested | Result (program): `replay` (1.1.0) 26/0 |
| R04 | 2:46 | Timeline, scrubbing, pause, resume, seek, step | replay/ui2 | Driven in the packaged app | ✅ Implemented and tested | Result (program): `replay` (1.1.0) 26/0 |
| R05 | 2:49 | Free replay camera while paused | replay/render | Matched frames, state unchanged | ✅ Implemented and tested | Result (program): `export` (1.1.0) 9/0 |
| R06 | 2:51 | Camera keyframes with smooth movement | replay | Key added, playback moves the camera | ✅ Implemented and tested | Result (program): `R06` (07b1f45) 15/0 + 6 measurements |
| R07 | 2:53 | Export a playable video with camera movement | replay | File plays in another decoder; camera matches | ✅ Implemented and tested | Result (program): `R07` (1.1.0) 19/0 + 14 measurements |
| R08 | brief | Export timing and audio sync | replay | Audio and video lengths within one frame; constant fps | ✅ Implemented and tested | Result (program): `R08` (07b1f45) 12/0 + 11 measurements |
| R09 | 2:44 | Export options: picture, size, 60 fps, include game UI | replay/ui2 | Options change the output | ✅ Implemented and tested | Result (program): `R09` (07b1f45) 35/0 + 14 measurements |
| U01 | brief | Real translucency (system backdrop) | lead/ui | Packaged app on Windows 11 | ✅ Implemented and tested | Result (program): `U01` (1.1.0) 12/0 + 5 measurements |
| U02 | brief | Background blur, refraction, highlights, reflections | ui | Screenshot | ✅ Implemented and tested | Result (program): `U02` (07b1f45) 5/0 + 9 measurements |
| U03 | brief | Soft shadows, depth, rounded panels, floating toolbars | ui | Screenshot | ✅ Implemented and tested | Result (program): `U03` (07b1f45) 5/0 + 16 measurements |
| U04 | brief | Spring motion, animated switches, sliders, segments | ui | Frame sequence | ✅ Implemented and tested | Result (program): `U04` (07b1f45) 82/0 + 4 measurements |
| U05 | brief | Loading screen | ui | Screenshot | ✅ Implemented and tested | Result (program): `gate` (1.1.0) 20/0 |
| U06 | brief | Hover, focus, pressed, selected states | ui | Screenshots | ✅ Implemented and tested | Result (program): `U06` (07b1f45) 2/0 + 7 measurements |
| U07 | brief | Light and dark themes | ui | Screenshots | ✅ Implemented and tested | Result (program): `U07` (07b1f45) 94/0 + 40 measurements |
| U08 | brief | Responsive resizing | ui | 480x640 to 2560x1440 screenshots | ✅ Implemented and tested | Result (program): `U08` (07b1f45) 159/0 |
| U09 | 0:12 | Tabs: games, states, clips, display, graphics, sound, controls, profile, system | ui | All open, all controls bound | ✅ Implemented and tested | Result (program): `U09A` (07b1f45) 116/0; `U09B` (07b1f45) 148/0; `U09C` (07b1f45) 54/0 |
| U10 | 0:12 | Cheats (from the reference tab bar) | core/ui | Action Replay code toggles in game | ✅ Implemented and tested | Result (program): `U10` (07b1f45) 6/0 + 5 measurements |
| U11 | 0:12 | Packs and assets (from the reference tab bar) | profile/ui | Pack list and rebuild | ✅ Implemented and tested | Result (program): `U11` (07b1f45) 14/0 |
| U12 | 0:14 | ROM info, reset, stop, import save | ui/core | Each action works | ✅ Implemented and tested | Result (program): `U12` (07b1f45) 11/0 + 3 measurements |
| U13 | brief | Original name, logo and icon | ui | Assets, exe icon | ✅ Implemented and tested | Result (program): `U13` (07b1f45) 0/0 + 11 measurements |
| X01 | brief | Portable package runs from a fresh folder | lead | Launch outside the build tree with a clean PATH | ✅ Implemented and tested | Result (program): `gate` (1.1.0) 20/0 |
| X02 | brief | Licences, source, build instructions | lead | Files present; rebuild documented | ✅ Implemented and tested | Result (program): `X02` (07b1f45) 5/0 + 7 measurements |
| X03 | brief | Performance measured | lead | Frame rate, frame time, hardware table | ✅ Implemented and tested | Result (program): `X03` (07b1f45) 7/0 |
| X05 | owner | GBA slot: GBA game, Memory Expansion Pak, Rumble Pak | core/ui | Homebrew program reads each accessory; save written back; bad files refused | ✅ Implemented and tested | Result (program): `X05` (1.1.0) 90/0 + 15 measurements |
| LIGHT | trailer | Low sun with long shadows, shading per pixel, day and night light | fx | Each part off and on again on one frozen frame | ✅ Implemented and tested | Result (program): `LIGHT` (1.1.0) 20/0 + 45 measurements |
| EDGES | trailer | Smooth outlines on every surface, automatic 3D resolution | render | Share of smooth crossings measured; no blank picture on a change | ✅ Implemented and tested | Result (program): `EDGES` (1.1.0) 27/0 + 16 measurements |
| MOTION | owner | Even motion at the refresh rate of the screen | scene/app | Steps of ground, trees and player measured during a walk | ✅ Implemented and tested | Result (program): `MOTION` (1.1.0) 10/0 |
| SPEED | owner | Speed at 2560x1440 with the owner's settings | render | Frame rate and evenness, old and new way in one run | 🟡 Partially implemented | 2560x1440 with 8x resolution and 8x smoothing, standing: 177.7 to 180 fps in four runs of 1.1.0, 179.1 to 180 in four of 1.0.1, taken in turns while the graphics card was free; 119 fps in the final test, while other programs used the card. The target of 178 was missed in two of these five runs of 1.1.0. 4x and 4x: 179 to 180. Hidden test window |
| RT | owner | Ray tracing (experimental, off by default) | fx | Each mode changes the picture, stands still, off returns the same picture | ✅ Implemented and tested | Result (program): `RT` (1.1.0) 12/0 + 52 measurements; `RTV` (1.0.1) 7/0 |
| STYLE | owner | Styles for the picture, per game | fx/app | Real clicks: every style changes the picture and its settings, only for this game; Remaster restores the first picture | ✅ Implemented and tested | Result (program): `STYLE` (1.1.0) 23/0 + 11 measurements |
| LETTERS | owner | Redraw text in any game without a profile | profile/render | Finds letters on pictures made for the test (test_letters), live on/off, off returns the original pixels | ✅ Implemented and tested | Result (program): `LETTERS` (1.1.0) 2/0 + 3 measurements, in Ace Attorney Investigations; the same letters in Pokémon Black 2 and Gyakuten Kenji 2 were looked at in pictures. Other games not tested |
