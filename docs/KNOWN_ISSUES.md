# Known issues and next steps
Most important first.

| # | Issue | Effect | Suggested action |
|---|---|---|---|
| 1 | Windows Defender flagged the second-round build as `Trojan:Win32/Bearfoos.A!ml`, a machine learning guess. The program is new and not signed. | A copy or a download may be blocked on any PC | Sign releases; report the file to Microsoft as a false positive |
| 2 | Local wireless, internet play and the DS camera do nothing. | Games that need them | The core calls `MP_*`, `Net_*` and `Camera_*` in `Platform.cpp`, which are empty |
| 2b | The GBA slot takes a GBA game, the Memory Expansion Pak or the Rumble Pak. Not offered: solar sensor control, Guitar Grip, Motion Pak. Tested with a homebrew program and own GBA files only, never with a DS game that uses a real GBA game, and rumble only up to a software controller. | Rare accessories; retail extras unconfirmed | Try a retail pair such as a DS Pokemon game with its GBA game |
| 3 | Full screen was tested on a pretend monitor only (`f/E17_a..d`): the last step, Windows covering a real monitor with its taskbar and returning to a really maximized window, was not seen. | Unconfirmed | Try it by hand, or run `tests/e2e/manual/E17real_*` while the PC is free (they cover a monitor) |
| 4 | At 2560x1440 with 8x resolution and 8x smoothing the picture reached about 180 fps standing and 177 walking on a GeForce RTX 4070, in a hidden test window. A real maximized window was not measured, and one run gave 171. | Less smooth on slower cards | Set the 3D resolution to Auto |
| 5 | A strong perspective setting still draws the leaves at the top of the nearest tree as spikes. | Wrong look with that setting | Discard edge-on leaf pixels in the scene shader |
| 6 | Replacement trees at night are lit like the reference trailer, not like the original sprites. Large peaches look dull at night, and a violet patch can show beside a trunk. | Small colour flaws | Tune `TreeGen.cpp` |
| 7 | Joining both screens is off by default and was tested with a clear night sky only. The sky's extra width is a mirrored continuation. | Day, clouds and rain unseen | Test with other save states |
| 10 | The microphone was tested with generated noise and a WAV file only, never with a real microphone or a commercial game. | Unconfirmed | Try a game that uses it |
| 11 | Only a simulated controller was tested, and nobody has listened to the sound. | Unconfirmed | Test by hand |
| 12 | Compatibility was tested with Wild World (USA) and small homebrew programs only. | Other games may show problems | Test 10 more games |
| 14 | Ray tracing is experimental and off by default. It uses compute shaders, not the ray tracing cores of the card. Water reflections are weak, and things outside the recorded scene cannot appear in them. | Slower, subtle effect | Vulkan or DirectX ray tracing would need a second renderer |
| 15 | Villagers in Wild World are created and removed by the game about 16 units left or right of the player. | A villager could appear near a 16:9 edge | None: game logic |
| 16 | Stock melonDS states omit the divider registers and key state. | States made elsewhere can differ by a few bytes after loading | Report upstream |
| 17 | Ambient occlusion is stronger than before (it darkens the town by about 7 %) and can make indoor scenes such as the taxi dark. | Dark interiors | Scale with room size |
| 18 | Remastered video export is slower than real time (6 to 14 fps at 720p on a busy PC). | Slow export | Profile on a quiet PC |
| 21 | With high-resolution icons on, icons without larger artwork (tyre, shirt, bottle, cap) look blockier than with the option off. | Worse icons | Keep the 2D filter for icons without a redrawn version |
| 23 | Flex font: tested in the app up to 1075 lines and at an odd size (P09). At 1440 lines it was only simulated offline. The game uses one and the same pixel shape for the double quotes and the small tilde, so both show two slanted strokes. The signs on the round 1/A, Ã and star buttons and the arrow keys of the on-screen keyboard are redrawn; the round buttons themselves keep the edge filter. | Rare signs; unconfirmed at 1440p | Look at it on a 1440p display |
| 24 | 2D sprites, speech bubbles and the cursor move at the 60 steps per second of the game, also on faster screens. | Less smooth than the 3D scene | Interpolate 2D layers as well |
| 25 | The horizon can show a broken white line, a summer house a bright strip, and grass at noon is greener than in the trailer. | Small picture flaws | Tune the light profile |
| 26 | "Clean edges" for 2D pictures damages strokes one or two pixels wide: the SELECT sign of the chat keyboard, dashed lines and some inventory outlines. | Small signs look melted | Choose "Pixels" or "Soft" under 2D layers; fall back to a simpler filter for thin strokes in `fitted()` |
| 27 | Fine lines and dots can show on the face of the taxi driver, and dotted remains of fences seen edge-on. | Small picture flaws | Close the seams between subdivided parts |
| 28 | A short message at the bottom can cover the last line of a dialogue or the warning on the GBA slot page. | Text hidden for a moment | Move the message to the top |
| 29 | After a jump in a replay the edges of long shadows can lie a little differently than in straight playback (about 4 % of the picture), because the sun direction is estimated from earlier frames. The state of the game is identical. | Test R02 fails | Reset the estimate at every jump |
