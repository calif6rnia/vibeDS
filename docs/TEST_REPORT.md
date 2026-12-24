# Test report, third round, 23 December 2026
- PC: Ryzen 5 7600, 31 GB RAM, GeForce RTX 4070, Windows 11 Pro 26300. In use by its owner during the tests, CPU often at 100 %.
- Games: Animal Crossing: Wild World (USA, rev 0, copy) and homebrew programs. No other commercial game.
- Package tested: `release/next-build/Duolume`, linked 22:13, program SHA-256 starts 676c4b3ae7db7308.
- Windows Defender flagged the second-round build (Trojan:Win32/Bearfoos.A!ml, a machine learning guess). The owner approved an exception for this one program file, and the tests ran with it.

## Result
**97 of 102 features verified, 4 partial (E03, E05, P15, P16), 1 not tested (E17, full screen).** FEATURES.md has every row. The microphone (not one of the 102) also works with generated noise and a WAV file.

## How it was tested
Every feature script ran on the package (about 95 jobs). Three independent reviewers then compared scripts, logs and pictures with the claims of the 31 features that were open or most changed.
- E01 speed: replay 1.006, 40 s of play within 1 %. E02 sound: passed with the real sound device, muted. Both ran late, when the PC was less busy.
- X03: 1920x1080, 151 fps in town, 122 walking; the slowest 1 % at 69 and 23 fps. Earlier runs at 100 % CPU: 58 and 50.
- Graphics table: 53 settings; 46 return with every pixel equal, 6 within one colour step of 255, and the icon setting was shown in the inventory instead.
- Interpolation on, off and switched gives byte-identical states. The ROM and the melonDS source are unchanged.

## Tests that failed first and were changed or repeated
- The second screen, the Paused label and the toolbar moved on purpose in this round. `touch`, `layouts`, E03, D02, D03, G22, R09 and U03 expected the old places and were corrected.
- R01 read the button bits the wrong way round. G01 clicked a control that is now a slider; the value is now set by script. G08 looked at a scene on the hidden second screen. U04 looked for the dialog in a second copy of the interface.
- `touch`, `pip`, D14, D19 and P14 failed at least once under full CPU load and passed when repeated. Short controller presses can be lost while the interface is blocked.
- R08 still reports a failure at 60 fps because it counts the sound encoder's padding; a reviewer read equal track lengths from the file, so the feature counts as verified.
- G21 still reports a failure for the icon setting, which cannot change the map page it uses.

## Not done
GBA slot, local wireless, internet play, DS camera. Real microphone, real controller, real full screen, listening to the sound, other commercial games.
