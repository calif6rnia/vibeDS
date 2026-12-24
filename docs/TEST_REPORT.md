# Test report, second round
- PC: Ryzen 5 7600, 31 GB RAM, GeForce RTX 4070, Windows 11 Pro 26300. In use by its owner during the tests, CPU often at 100 %.
- Games: Animal Crossing: Wild World (USA, rev 0, copy) and homebrew test programs built here. No other commercial game.
- Package tested: built 21:41:33, program SHA-256 starts 3740e348a6fc0b00, run from a fresh folder with a dummy sound device.
- **Windows Defender quarantined that program at 21:47:59 (Trojan:Win32/Bearfoos.A!ml). Testing stopped there. The file was not restored and no exclusion was added.**

## Result
68 of 102 features verified on this package, 22 partial, 12 unverified. FEATURES.md has every row.
Before the review 80 counted as verified. Four independent reviewers compared the pictures with each claim: 13 were lowered to partial and one (U03) was raised.

## Passed on this package
Failures are 0 in every run listed.
- Game start and relaunch 20, controller 27, key settings 18, touch 25, library 15, save 10, states 12
- Recording 5, replay 21, camera 13, picture in picture 10
- D01 D02 D10 D19 G03 G04 G22 P02 P03 P04 P05 P06 P07 P15 U06 U10 U11 U12
- Interpolation on, off and switched: byte-identical states
- Graphics table: 53 settings. 44 return with every pixel equal, 8 within one colour step of 255, 1 (icons) has no effect on the map page and was shown in the inventory instead (P15)
- ROM and melonDS source hashes equal before and after

## Failed or incomplete on this package
- Settings controls: 104 of 112, 128 of 131 and 53 of 54 checks. The 12 failures were judged to be outdated test expectations; they were corrected but not run again.
- Picture tours: the light one took every picture but hit its time limit; the dark one stopped before four pages at 1920.

## Never ran on this package (blocked)
Speed and sound over time (E01, E02), full screen (E17), D18, interpolation in export (G02), rewind (R01), export (R07, R08, R09), start screen, layered glass and motion (U01, U02, U04). Some passed on development builds; those runs do not count here.

## Not reached
Microphone, GBA slot, local wireless, other commercial games.

## Crash fixed in this round
Opening Wild World crashed at random (about 5 of 14 launches in the 21:38 package). Several threads read one shared table in a way that modified it. After the fix 8 of 8 launches passed and no crash was seen in the package above.
