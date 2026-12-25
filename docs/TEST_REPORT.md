# Test report, vibeDS 1.1.0, 24 December 2026
- PC: Ryzen 5 7600, 31 GB RAM, GeForce RTX 4070, Windows 11 Pro 26300, in use by its owner during the tests.
- Games, all as copies: Animal Crossing: Wild World (USA, rev 0) and homebrew programs for the feature tests; Pokémon Black 2 (towns, a route, Castelia City, a battle, menus); short scenes of Ace Attorney Investigations and Gyakuten Kenji 2. No game was played through.
- Program tested: the 1.1.0 download, unzipped. 30 test jobs and 40 launches ran on it. Features that were not tested again keep their result from 1.0.1, 1.0.0 or the package from commit 07b1f45; FEATURES.md names the program for every row.

## Result
**106 of 110 features verified**, 3 partial (P15, R02, SPEED), 0 failed, 1 unverified (E17). On the 1.1.0 download 27 of 30 test jobs passed. The three that failed also failed in 1.0.1. All 40 launches ran without a crash.
New rows: STYLE (five styles, remembered for each game) and LETTERS (sharp letters in games without a font profile, with a switch per game). E17 is real full screen, tried only on a pretend monitor.

## New in 1.1.0 and how it was checked
- Sharp letters: in Ace Attorney Investigations 2819 pixels of the test picture are redrawn. With the switch off the picture is identical to one without sharp letters, and switching it on again gives the first picture back. Letters in Pokémon Black 2 and Gyakuten Kenji 2 were looked at in pictures.
- The faster letter search gives the same result as the one before it on 794 test screens.
- Pokémon Black 2 (blur, flicker, flat characters, mesh faults, font) was compared in pictures and picture series of the scenes above, mostly on development builds with the same source. Open faults: KNOWN_ISSUES 30 to 33.
- Unit tests: letters, scene, effects, profiles and renderer pass. `test_render_profile` has 8 failures about camera limits, the same as in 1.0.1. Not fixed.

## Speed at 2560x1440 (hidden test window, limit 180 fps)
| Animal Crossing, 8x resolution, 8x smoothing | 1.1.0 | 1.0.1 |
|---|---|---|
| Standing, four runs each in turns, graphics card mostly free | 177.7 to 180 | 179.1 to 180 |
| Walking, same runs | 172 to 175 | 174 to 175 |
| Standing, final test, card also used by other programs | 119 | not measured |

The test asks for 178 fps standing. Version 1.1.0 missed it in two of these five runs, so it is listed as failed. With 4x and 4x it reached 179 fps in the final test.

| Pokémon Black 2, 8x smoothing, ray tracing on high | 1.1.0 | 1.0.1 |
|---|---|---|
| Battle | 179 to 180 | 180 |
| Town and Route 20 | 177 to 180 | 180 |
| Start menu | 172 to 179 | 177 to 180 |
| Castelia City (1.1.0 shows a picture a third wider) | 160 to 178 | 167 to 180 |

A real maximized window was not measured.

## Failed on 1.1.0
- SPEED: see above.
- R02: game states after jumps in a replay are identical (40 checks); the picture differs at shadow edges (2.4 to 3.5 % of the pixels). KNOWN_ISSUES 29.
- P15: icons without larger artwork in the ROM look blockier with the option on than with it off. KNOWN_ISSUES 21.

Failed in 1.0.1 and not tested again: G21, where 55 of 56 settings change the picture and return it, and the icon setting has no effect on the page this test uses.

## How it was tested
Scripts inside the packaged program, one at a time, in a window behind all others and without sound. They read the state of the emulator, compare pictures and check files.

## Not tested
Real full screen on a monitor, a real controller and microphone, listening to the sound, other commercial games (also Pokémon Black, White and White 2), a retail pair of DS and GBA game, other graphics cards than the RTX 4070.
Not included: local wireless, internet play, DS camera.
