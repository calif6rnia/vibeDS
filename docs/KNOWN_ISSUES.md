# Known issues and next steps
Most important first.

| # | Issue | Effect | Suggested action |
|---|---|---|---|
| 1 | **Windows Defender quarantined the new `Duolume.exe` at 21:47:59 on 23 December 2026 as `Trojan:Win32/Bearfoos.A!ml`, a machine learning guess. The program is built from this source and is not signed; no exclusion was added and the file was not restored.** | The new package cannot start on this PC; about 30 tests never ran on it | Report it to Microsoft as a false positive, or sign the program; the owner of the PC decides |
| 2 | The last 12 control checks of the settings pages (old expectations) were corrected but not run again. | Settings pages counted as partial | Run `70_ui_ctlA`, `70_ui_ctlB`, `70_ui_btn` |
| 3 | Real full screen: returning to a maximized window came back as a normal window at 21:07. Changed in Main.qml at 22:00 (normal first, then maximized); not tried on a real screen yet. | Window not maximized after full screen | Run E17 without the full screen block in `dev.sh` |
| 4 | With the PC at 100 % CPU the 1080p picture reached 58 fps in town and 50 while walking, with hitches. Emulation speed stayed at 0.998. | Less smooth under load | `SceneProcessor::build` is the largest CPU part; measure on a quiet PC |
| 5 | Villagers in Wild World are created and removed by the game itself about 16 units left or right of the player. The profile leaves this alone because it is game logic, not drawing. Trees, items and buildings are drawn to 34 units and beyond. | A villager could appear near a 16:9 edge | Check whether the spawn window at 0x022261CE and 0x022262C8 can be widened safely |
| 6 | Clips recorded before the divider-register fix fail the exactness check. | Old clips can differ by a few bytes | Record again |
| 7 | The 252 item limit of the Wild World draw loop is removed. An artificial town with a tree on every free tile runs at 15 instead of 20 game pictures per second. | None in a town with a flower on every free tile (still 20) | None needed |
| 8 | Only a simulated controller was tested. | Real pads and rumble unconfirmed | Test with an Xbox and a PlayStation controller |
| 9 | Nobody has listened to the sound. Sample counts, gaps and drift were measured only. | Unknown audible faults | Listen for 10 minutes on speakers |
| 10 | Compatibility was tested with Wild World (USA) and small homebrew programs only. | Other games may show unexercised paths: fog, toon, shadow polygons, dual 3D | Test 10 more games |
| 11 | Ambient occlusion darkens indoor scenes strongly (taxi interior). | Dark interiors | Scale the effect with room size |
| 12 | Wireless, DS camera and the GBA slot do nothing. (The microphone works: blow key, WAV file, PC microphone.) | Games that need them | Add the melonDS frontends for them |
| 13 | Stock melonDS states omit the divider registers and key state. | States made elsewhere can differ by a few bytes after loading | Report upstream |
| 14 | Two launches took 22-30 s while the PC was busy; cause unknown. | Slow start | Time relaunches on a quiet PC |
| 15 | `tests/test_render_profile.cpp` does not compile. The app does not use it. | One module test missing | Repair the last edit |
| 16 | The fix for edge smoothing "Off" at launch is in the build but was not tested. | 3D scene could be missing with that setting | Launch with it saved as Off |
| 17 | Item icons without a larger picture in the ROM are still enlarged from 16x16. | Some icons look stepped | Render them from the 3D item models |
| 18 | Remastered video export ran at 1 to 7 fps while the PC was busy. | Slow export | Profile on a quiet PC |
| 19 | Snow-covered trees were brightened; winter was tested on a development build only, daytime, palms and blossom trees never in game. | Unseen variants | Test at other dates |
| 20 | Eight settings return to the earlier picture within one colour step of 255 instead of exactly. | Not visible | None needed |
| 21 | Found by the picture review: the "Paused" pill sits over the character, messages can cover the on-screen Start and Select buttons, the inset covers the game's top right button in its default place, and the floating toolbar covers the top edge of the game picture. | Overlaps | Move the pill, messages, inset and toolbar |
| 22 | Found by the picture review: with solid billboards off, the fruit on one tree disappears instead of turning flat. | Wrong picture with that setting | Check the billboard path together with replacement trees |
| 23 | Found by the picture review: bloom also brightens the clock panel. A camera perspective change stretches a few leaves near the top edge. | Cosmetic | Exclude 2D layers from bloom; clip leaf cards near the camera |
| 24 | Found by the picture review: the library card says "Not played yet" after a session, imported states have no thumbnail, and selected but disabled buttons on the Clips page are hard to read. | Cosmetic | Fix in the library, states and clips pages |
