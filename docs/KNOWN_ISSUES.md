# Known issues and next steps
Most important first.

| # | Issue | Effect | Suggested action |
|---|---|---|---|
| 1 | Windows Defender flagged the second-round build as `Trojan:Win32/Bearfoos.A!ml`, a machine learning guess. The program is new and not signed. | A copy or a download may be blocked on any PC | Sign releases; report the file to Microsoft as a false positive |
| 2 | Local wireless, internet play and the DS camera do nothing. | Games that need them | The core calls `MP_*`, `Net_*` and `Camera_*` in `Platform.cpp`, which are empty |
| 2b | The GBA slot takes a GBA game, the Memory Expansion Pak or the Rumble Pak. Not offered: solar sensor control, Guitar Grip, Motion Pak. Tested with a homebrew program and own GBA files only, never with a DS game that uses a real GBA game, and rumble only up to a software controller. | Rare accessories; retail extras unconfirmed | Try a retail pair such as a DS Pokemon game with its GBA game |
| 3 | Full screen was tested on a pretend monitor only (`f/E17_a..d`): the last step, Windows covering a real monitor with its taskbar and returning to a really maximized window, was not seen. | Unconfirmed | Try it by hand, or run `tests/e2e/manual/E17real_*` while the PC is free (they cover a monitor) |
| 4 | With the PC at 100 % CPU the 1080p picture fell to 58 fps in town and 50 walking, with hitches. On a quieter PC it reached 151 and 122. | Less smooth under load | Reduce loading work on the interface thread |
| 5 | A strong perspective setting still draws the leaves at the top of the nearest tree as spikes. | Wrong look with that setting | Discard edge-on leaf pixels in the scene shader |
| 6 | Replacement trees in winter are up to 28 % brighter than the originals; summer colours miss the test limit slightly. Palms were never seen in game. | Trees look a little different | Tune `TreeGen.cpp` |
| 7 | Joining both screens is off by default and was tested with a clear night sky only. The sky's extra width is a mirrored continuation. | Day, clouds and rain unseen | Test with other save states |
| 10 | The microphone was tested with generated noise and a WAV file only, never with a real microphone or a commercial game. | Unconfirmed | Try a game that uses it |
| 11 | Only a simulated controller was tested, and nobody has listened to the sound. | Unconfirmed | Test by hand |
| 12 | Compatibility was tested with Wild World (USA) and small homebrew programs only. | Other games may show problems | Test 10 more games |
| 14 | On a very busy PC, short injected button presses were sometimes missed in tests. | A very short press could be lost under full load | Read the controller on its own thread |
| 15 | Villagers in Wild World are created and removed by the game about 16 units left or right of the player. | A villager could appear near a 16:9 edge | None: game logic |
| 16 | Stock melonDS states omit the divider registers and key state. | States made elsewhere can differ by a few bytes after loading | Report upstream |
| 17 | Ambient occlusion darkens indoor scenes strongly (taxi). | Dark interiors | Scale with room size |
| 18 | Remastered video export is slower than real time (6 to 14 fps at 720p on a busy PC). | Slow export | Profile on a quiet PC |
| 21 | With high-resolution icons on, icons without larger artwork (tyre, shirt, bottle, cap) look blockier than with the option off. | Worse icons | Keep the 2D filter for icons without a redrawn version |
| 23 | Flex font: tested in the app up to 1075 lines and at an odd size (P09). At 1440 lines it was only simulated offline. The game uses one and the same pixel shape for the double quotes and the small tilde, so both show two slanted strokes. The signs on the round 1/A, Ã and star buttons and the arrow keys of the on-screen keyboard are redrawn; the round buttons themselves keep the edge filter. | Rare signs; unconfirmed at 1440p | Look at it on a 1440p display |
