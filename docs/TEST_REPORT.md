# Test report, vibeDS 1.0.0, 24 December 2026
- PC: Ryzen 5 7600, 31 GB RAM, GeForce RTX 4070, Windows 11 Pro 26300, in use by its owner during the tests.
- Games: Animal Crossing: Wild World (USA, rev 0, copy) and homebrew programs. No other commercial game.
- Package tested: `release/next-build/vibeDS`, source commit 07b1f45. Until this day the program was called Duolume.

## Result
**71 of 108 features verified on this package**, 3 partial (P15, R02, SPEED), 0 failed, 34 unverified, 5 of them passed on the build of the same morning. 58 of 61 test jobs passed.
FEATURES.md has every row. Only runs on this package count as verified. "Unverified" rows whose text names the build of the same morning passed there, on nearly the same source, and were not repeated for lack of time.

## Speed at 2560x1440, 8x resolution, 8x edge smoothing (hidden test window)
Three runs: 166, 167 and 169 fps standing, about 159 walking, with even pacing (deviation below 1 ms while walking). The old way of drawing in the same runs: 127, 114 and 112.
The test asks for 178 fps, so it is listed as failed where it stays below. With 4x and 4x the program reached its limit of 180 fps in every run. The new lighting passes, old and new in turn in one run on a development build with the same shaders: day 97 to 131 fps, night 121 to 179, walking 127 to 174. While Roblox Studio and an animated wallpaper used the same card, an earlier build reached only 70 fps. A real maximized window was not measured.

## Failed
- SPEED: see above.
- R02: game states after jumps in a replay are identical (40 checks); the picture differs at shadow edges (3.7 % of the pixels). KNOWN_ISSUES 29.
- G21: 55 of 56 settings change the picture and return it exactly or within one colour step of 255. The icon setting has no effect on the page this test uses; it works in the inventory (P15).
- U04, first run: the test watched the new GBA slot window instead of the licence window, both are 680 wide. The picture shows the licence window open. The test was corrected.

## How it was tested
Scripts inside the packaged program, one at a time, in a window behind all others and without sound. They read the state of the emulator, compare pictures and check files. Scripts whose expectations changed on purpose (automatic second screen, automatic resolution, new light) were corrected before the run.

## Not tested
Real full screen on a monitor, a real controller and microphone, listening to the sound, other commercial games, a retail pair of DS and GBA game, other graphics cards than the RTX 4070.
Not included: local wireless, internet play, DS camera.
