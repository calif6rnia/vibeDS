# Known issues and next steps
Most important first.

| # | Issue | Effect | Suggested action |
|---|---|---|---|
| 1 | Windows Defender flagged the second-round build as `Trojan:Win32/Bearfoos.A!ml`, a machine learning guess. The program is new and not signed. | A copy or a download may be blocked on any PC | Sign releases; report the file to Microsoft as a false positive |
| 2 | The GBA slot does nothing. Local wireless, internet play and the DS camera do nothing. | Games that need them | `GBACart::ParseROM` and `LoadAddon` exist in the core; the frontend part is missing |
| 3 | Real full screen was not tried after the fix for returning to a maximized window. | Unconfirmed | Press full screen from a maximized window and back |
| 4 | With the PC at 100 % CPU the 1080p picture fell to 58 fps in town and 50 walking, with hitches. On a quieter PC it reached 151 and 122. | Less smooth under load | Reduce loading work on the interface thread |
| 5 | A strong perspective setting still draws the leaves at the top of the nearest tree as spikes. | Wrong look with that setting | Discard edge-on leaf pixels in the scene shader |
| 6 | Replacement trees in winter are up to 28 % brighter than the originals; summer colours miss the test limit slightly. Palms were never seen in game. | Trees look a little different | Tune `TreeGen.cpp` |
| 7 | Joining both screens is off by default and was tested with a clear night sky only. The sky's extra width is a mirrored continuation. | Day, clouds and rain unseen | Test with other save states |
| 8 | Wild World hides the second screen by default. | Upper screen not visible in the taxi and menus | Turn on the second screen or the joined view on the Display page |
| 9 | Damaged game files are refused on import, but starting one directly shows the message and still opens a blank game. | Confusing | Refuse it in `launch()` too |
| 10 | The microphone was tested with generated noise and a WAV file only, never with a real microphone or a commercial game. | Unconfirmed | Try a game that uses it |
| 11 | Only a simulated controller was tested, and nobody has listened to the sound. | Unconfirmed | Test by hand |
| 12 | Compatibility was tested with Wild World (USA) and small homebrew programs only. | Other games may show problems | Test 10 more games |
| 13 | The Resume slot on the States page shows "No picture". | Cosmetic | `StatesModel` lacks `resumeThumb` |
| 14 | On a very busy PC, short injected button presses were sometimes missed in tests. | A very short press could be lost under full load | Read the controller on its own thread |
| 15 | Villagers in Wild World are created and removed by the game about 16 units left or right of the player. | A villager could appear near a 16:9 edge | None: game logic |
| 16 | Stock melonDS states omit the divider registers and key state. | States made elsewhere can differ by a few bytes after loading | Report upstream |
| 17 | Ambient occlusion darkens indoor scenes strongly (taxi). | Dark interiors | Scale with room size |
| 18 | Remastered video export is slower than real time (6 to 14 fps at 720p on a busy PC). | Slow export | Profile on a quiet PC |
| 19 | `tests/test_render_profile.cpp` does not compile and `tests/build_stock_compat.sh` probably no longer links. The app uses neither. | Module tests missing | Repair |
| 20 | Opening the menu while the touch screen is still pressed does not lift the pen. | The press can continue until release | Clear the pointer when the menu opens |
| 21 | With high-resolution icons on, icons without larger artwork (tyre, shirt, bottle, cap) look blockier than with the option off. | Worse icons | Keep the 2D filter for icons without a redrawn version |
| 22 | In its default place the inset covers the start of the name bubble in the game menu. In the clip player the camera panel covers part of the game. | Overlaps | Move them |
| 23 | The test of odd window sizes for text (P09) used a wrong size command, so fractional scaling of the redrawn text was not tested. | Unconfirmed | Correct the script |
