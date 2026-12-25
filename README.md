# vibeDS
Two screens, one light. A Nintendo DS emulator for Windows x64 with a remastered picture, game profiles and a replay editor. Built on [melonDS](https://melonds.kuribo64.net) 1.1; licensed GPLv3.

You need your own game dumps. vibeDS contains no games, BIOS files or game artwork. Enhancement packs are built on your PC from your own ROM.

**Status: work in progress.** See [FEATURES.md](FEATURES.md) for what is verified, partial and untested, and [docs/KNOWN_ISSUES.md](docs/KNOWN_ISSUES.md) for open problems. Tested with Animal Crossing: Wild World, parts of Pokémon Black 2, short scenes of Ace Attorney Investigations and Gyakuten Kenji 2 and small homebrew programs only.

The repository and the download contain no games, no BIOS files, no game artwork and no pictures of commercial games. Not affiliated with Nintendo or the melonDS project.

## Run
[Download vibeDS for Windows](https://github.com/calif6rnia/vibeDS/releases/latest) (`vibeDS-win64.zip`) and unzip it, or build it (below). Start `vibeDS.exe`, drop a `.nds` file on the window. Settings, saves, states, clips and packs go to `user/` next to the program (delete `portable.txt` to use `%APPDATA%/vibeDS`).
Requirements: Windows 10 1903 or later (Windows 11 for the translucent backdrop), x64, a GPU with OpenGL 4.3 (GeForce, Radeon or Intel; tested on a GeForce RTX 4070 only). On a PC with two graphics chips the faster one is requested. Ray tracing is experimental and off by default; it uses OpenGL compute shaders, so it does not need an RTX card.

## Styles
Graphics > Style changes the whole look with one click, and every game keeps its own: **Remaster** (made for the game), **Diorama** (pixel characters in a warm, ray-traced miniature with depth blur, like modern HD-2D games), **Painted**, **Moonlight** and **Pixels**. All sliders can still be changed afterwards.

## Letters
Text is redrawn sharply, also in games without a profile: from the font of a profile, from Nintendo font files found in the game, or from the letters on the screen in any script. Seen working in four commercial games so far. Graphics > Find letters by itself turns this off for a game. What stays pixelated is listed in the known issues (34).

## Build
0. Folder layout: this repository as `vibeDS/`, with the melonDS 1.1 source beside it as `melonDS-master/`: `git clone --branch 1.1 --depth 1 https://github.com/melonDS-emu/melonDS melonDS-master`.
1. Install [MSYS2](https://www.msys2.org), open the UCRT64 shell and run
   `pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,qt6-base,qt6-declarative,qt6-svg,qt6-shadertools,sdl2-compat,sdl3,libarchive,zlib}`
2. Put the melonDS 1.1 source in `../melonDS-master` (or pass `-DMELONDS_DIR=...`). It is never modified: the build makes a shadow copy and overlays `src/core/patched`.
3. `cmake -S . -B ../build-app -G Ninja -DCMAKE_BUILD_TYPE=Release` then `ninja -C ../build-app vibeDS`
4. `bash tools/package.sh ../build-app ../release` (Git Bash or an MSYS2 shell, MSYS2 in `C:\msys64`) makes the portable folder `../release/vibeDS` with every DLL and its licence text. Set `VIBEDS_FFMPEG` to an `ffmpeg.exe` with libx264 and aac first; it is needed for video export.
5. When you give the folder to others, add the source: this repository and `melonDS-master` (GPLv3).

## How it works
The core emulates the DS exactly. While it does, vibeDS records each frame's 3D polygons in model space, before the DS clips them, and the 2D layers around the 3D picture (`src/shared/FramePacket.h`). A separate renderer draws those at high resolution with a wider view, another camera, smoother models, shadows and in-between frames. None of this touches the emulated machine, so saves, states and replays stay compatible with melonDS.

| Folder | Content |
|---|---|
| `src/core` | emulator session, audio, saves, states, capture hooks (`patched/`) |
| `src/scene` | object tracking, interpolation, subdivision, smoothing, solid billboards |
| `src/render`, `src/fx` | OpenGL renderer, texture filters, shadows, AO, temporal, post |
| `src/profile`, `profiles/` | game profiles and the local pack builder |
| `src/replay` | clips, seeking, camera keys, video export |
| `src/input`, `src/library` | controllers, layouts, game library |
| `qml`, `assets`, `shaders/ui` | interface |
| `src/app` | program, settings, automation |
| `tests` | module tests; `docs/CONTRACT.md` explains the module interfaces |

`vibeDS.exe --help` lists options. `--script file` runs an automation script inside the program (used for the release tests in `tests/e2e`).
