# Test report, vibeDS 1.0.1, 24 December 2026
- PC: Ryzen 5 7600, 31 GB RAM, GeForce RTX 4070, Windows 11 Pro 26300, in use by its owner during the tests.
- Games: Animal Crossing: Wild World (USA, rev 0, copy) and homebrew programs. No other commercial game.
- Programs tested, all from the same day: the package from commit 07b1f45 (most tests), the 1.0.0 download (part of them) and the 1.0.1 download from commit 0ade325 (launches and key tests). Where a test ran on more than one, the newest result counts. The changes from 07b1f45 to 1.0.1: no build folder inside the program, the two crash fixes below, the version number. Until this day the program was called Duolume.

## Result
**104 of 108 features verified**, 3 partial (P15, R02, SPEED), 0 failed, 1 unverified (E17). 115 of 119 test jobs passed.
FEATURES.md has every row and names the program each result comes from: 1.0.1, 1.0.0 or 07b1f45. Only runs on these three count as verified. Not every test was repeated on 1.0.1. E17 is real full screen, tried only on a pretend monitor.

## Speed at 2560x1440, 8x resolution, 8x edge smoothing (hidden test window)
Version 1.0.1: 177.7 fps standing, 171 walking. Version 1.0.0: 177.3 and 173. Three runs of the package from commit 07b1f45: 166, 167 and 169 standing, about 159 walking. The pacing is even (deviation below 1 ms while walking). The old way of drawing gave 112 to 127 fps.
The test asks for 178 fps, so it is listed as failed where it stays below. With 4x and 4x the program reached its limit of 180 fps in every run. The new lighting passes, old and new in turn in one run on a development build with the same shaders: day 97 to 131 fps, night 121 to 179, walking 127 to 174. While Roblox Studio and an animated wallpaper used the same card, an earlier build reached only 70 fps. A real maximized window was not measured.

## Crash in 1.0.0, fixed in 1.0.1
Version 1.0.0 could close by itself when a game started within the first second after launch. The cause: two threads loaded the table of OpenGL functions at the same time, and each load empties it for a moment. A second fault in the crash handler of the emulator core hid this one. In a launch test 1 of 9 crashed. With only the second fault fixed it was 4 of 44. With both fixed, all 100 of 100 launches ran without a crash.

## Failed
- SPEED: see above.
- R02: game states after jumps in a replay are identical (40 checks); the picture differs at shadow edges (3.7 % of the pixels). KNOWN_ISSUES 29.
- P15: icons without larger artwork in the ROM look blockier with the option on than with it off.
- G21: 55 of 56 settings change the picture and return it exactly or within one colour step of 255. The icon setting has no effect on the page this test uses; it works in the inventory (P15).
- E05CMD on 1.0.0: the crash above.
- D14, one of two runs on 1.0.0: no control had the focus. Passed when repeated, cause not found.
- U04, first run: the test watched the new GBA slot window instead of the licence window, both are 680 wide. The picture shows the licence window open. The test was corrected.

## How it was tested
Scripts inside the packaged program, one at a time, in a window behind all others and without sound. They read the state of the emulator, compare pictures and check files. Scripts whose expectations changed on purpose (automatic second screen, automatic resolution, new light) were corrected before the run.

## Not tested
Real full screen on a monitor, a real controller and microphone, listening to the sound, other commercial games, a retail pair of DS and GBA game, other graphics cards than the RTX 4070.
Not included: local wireless, internet play, DS camera.
