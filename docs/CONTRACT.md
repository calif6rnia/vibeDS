# Duolume team contract  (skidDS/duolume)
Product name: **Duolume** (two screens, one light). Exe `Duolume.exe`. GPLv3 (derives from melonDS). Never use the reDS name/logo or Nintendo logos.
Toolchain: MSYS2 UCRT64 (`export PATH=/c/msys64/ucrt64/bin:$PATH`), GCC 16, CMake+Ninja, Qt 6.12 (Quick, ShaderTools; no QtMultimedia), SDL2 (sdl2-compat), OpenGL 4.3 core. C++20. namespace `duo`.
Never modify `../melonDS-master` or the ROM. Never write next to the ROM. Tests use copies in the build dir. No focus stealing, no global mouse/keyboard automation: use the automation script.
Reference frames: `../build_logs/video_frames/s01..s10.jpg` (4x5 sheets, 1 fps, 20 s per sheet).

## Modules, owners, files (edit ONLY your own dirs)
| dir | owner | role |
|---|---|---|
| src/shared, src/app, CMakeLists.txt, cmake | lead | contracts, main, SettingsStore (`Cfg`), GameView (QQuickFramebufferObject), Automation, packaging |
| src/core | core | EmuSession, patched core sources, capture hooks, platform, audio, saves, states |
| src/render, shaders/render | render | SceneRenderer (GL) |
| src/scene | scene | SceneProcessor (CPU) tracking, interpolation, subdivision, smoothing, billboards |
| src/fx, shaders/fx | fx | TexturePipeline, AO, shadows, rim, temporal, post |
| src/replay | replay | recording, playback, seek, camera keys, export |
| src/profile, profiles/ | profile | ProfileManager, pack builder, Wild World |
| src/input, src/library | input | gamepad, mapping, LayoutEngine, Library |
| qml, src/ui, assets, shaders/ui | ui (shell/components/library/settings), ui2 (qml/pages/ClipsPage.qml, ReplayEditor.qml, StatesPage.qml, GameOverlay.qml) | |
CMake globs `src/<dir>/*.cpp` and `qml/**`, `shaders/ui/*.frag|vert` (qsb), `assets/**`; GL shaders are embedded as C++ raw strings or via assets qrc `:/shaders/...`.
Tests: put `tests/test_<module>*.cpp` (own main); each becomes its own executable linked to `duolume_lib`.
Build in YOUR OWN dir: `cmake -S duolume -B build-<you> -G Ninja -DCMAKE_BUILD_TYPE=Release` then `ninja -C build-<you> -j4 <target>`. Before finishing, your module must compile and your test must run.

## C++ interfaces (exact names)
```cpp
// core/EmuSession.h  -- thread-safe facade, usable headless (tests, export use a second instance; no QObject)
struct SessionInfo{ std::string title, gameCode; int revision; double fps; int sampleRate; bool running, paused; };
struct InputFrame{ uint32_t keys=0xFFF; /*DS order active-low: A B Sel Start R L U D Rt? use melonDS bit order*/ bool touching=false; uint8_t x=0,y=0; bool lid=false; };
class EmuSession { public:
  bool load(const std::string& romPath, const std::string& savePath, std::function<void(float,const char*)> progress, std::string* err);  // creates NDS, direct boot
  void setSettings(const Settings&);
  PacketPtr runFrame(const InputFrame&, bool wantPicture=true);  // synchronous; caller owns the thread. wantPicture=false => fast seek (state still bit exact)
  bool saveState(std::vector<uint8_t>& out);  bool loadState(const uint8_t*, size_t, std::string* err);  // melonDS .ml* format
  uint64_t stateHash();                       // deterministic hash of RAM+VRAM+regs for replay checks
  bool flushSave();  bool importSave(const std::string& path, std::string* err);
  void reset(); SessionInfo info() const; melonDS::NDS* nds(); void setPatches(const std::vector<std::array<uint32_t,2>>& arCodes); void unload(); };
// core/SessionController.h : QObject, QML name `Session`; owns the emulation thread, audio, pacing, packet queue
//   latestPackets(PacketPtr& prev, PacketPtr& cur, double& phase)  called by GameView on the render thread
// render/SceneRenderer.h   -- needs a current GL 4.3 core context
class SceneRenderer { public: bool init(std::string* err);
  struct Request{ PacketPtr prev, cur; float t=1; const Settings* s; CameraParams cam; int width,height; float aspect; bool bottomIsMain=true; bool hideUi=false; const ProfileRuntime* profile; };
  struct Output{ GLuint main=0, second=0; int mainW,mainH,secondW,secondH; float mainAspect; int drawCalls; double gpuMs; };
  Output render(const Request&);  std::vector<uint8_t> readback(GLuint tex,int w,int h); void resetHistory(); };
// scene/SceneProcessor.h
class SceneProcessor { public: const RenderScene& build(const PacketPtr& prev,const PacketPtr& cur,float t,const Settings&,const ProfileRuntime*); };
// fx/TexturePipeline.h : GLuint get(const TexPtr&, uint32_t texParam, const Settings&, const ProfileRuntime*); void trim();
// fx/PostPipeline.h : struct GBuffer{GLuint color,depth,normal,motion,attr;int w,h;}; GLuint apply(const GBuffer&,const RenderScene&,const Settings&,const Mat4& proj); GLuint shadowMap(...) used by render's main pass; void resetHistory();
// profile/ProfileRuntime.h (immutable snapshot shared_ptr, usable from any thread)
//   texture rules by hash (filter override, exclude, tag foliage/terrain/ui/sky), replacement meshes by texture hash, billboard rules, font glyph map, item icons, compose rules (2D injection), camera defaults, AR patches, control map
// replay/ReplayController.h : QObject, QML name `Replay`.  replay/ReplayFile.h : .duoclip (header JSON + state + inputs + camera keys + thumbnail)
// input/InputManager.h QML `Pad`; input/LayoutEngine.h (pure function: Settings+window size+has3D -> rects + inverse touch map); library/LibraryModel.h QML `Library`
```
## QML context objects (properties / Q_INVOKABLE) – UI codes against these names
- `Cfg`: every key of Settings.h as a live property (read/write). `CfgStore.reset(key)`, `.scope` ("global"|"game"), `.overrideCount`, `.clearOverrides()`, `.isOverridden(key)`, signal changed(key).
- `Library`: ListModel roles `path,title,subtitle,publisher,gameCode,region,revision,sizeMB,icon(url),lastPlayed,hasProfile,playMinutes`; `importRom(url)`, `addFolder(url)`, `rescan()`, `remove(index)`, `info(index)`, `scanning,scanProgress`.
- `Session`: `state` ("idle"|"loading"|"running"|"paused"|"error"), `loadProgress`(0..1), `loadStage`, `error`, `title`,`gameCode`,`subtitle`,`icon`,`fps`,`emuFps`,`speed`; `launch(path)`, `stop()`, `togglePause()`, `setPaused(b)`, `reset()`, `stepFrame()`, `fastForward`(rw), `importSave(url)`, `screenshot()`->path.
- `States`: ListModel roles `slot,name,time,thumb,path,compatible`; `save(name)`, `saveSlot(n)`, `loadSlot(n)`, `load(index)`, `remove(index)`, `importState(url)`, `exportState(index,url)`, signal notice(text).
- `Replay`: ListModel roles `name,duration,frames,thumb,path,gameCode,gameTitle,date,keyCount`; `recording`,`recordSeconds`,`startRecording()`,`stopRecording(name)`; editor: `open(index)`,`close()`,`active`,`playing`,`frame`,`frameCount`,`position`,`play()`,`pause()`,`seek(frame)`,`step(n)`,`seeking`; camera: `cam` (object: zoom,perspective,yaw,pitch,roll,panX,panY,dolly rw), `freeCamera`, `keys` (list {frame,...}), `addKey()`,`removeKey(i)`,`moveKey(i,frame)`,`goToKey(i)`,`clearKeys()`,`resetCamera()`; `verify()` -> determinism result text; export: `exportVideo(url, {width,height,fps,ui,picture})`,`exporting`,`exportProgress`,`exportStage`,`cancelExport()`,`exportResult`; `rename(index,name)`,`remove(index)`.
- `GbaSlot` (src/app/GbaSlot.h, stored in `gba.json`, saves in `saves/gba/`): `card(rom)`→{kind,id,name,title,code,file,missing,warning,save,hasSave,saveText,running,inserted,pending}, `choose(rom,kind,id)` kinds 0 empty 1 GBA game 2 Memory Expansion Pak 3 Rumble Pak, `addGame(rom,url)`, `importSave(rom,url)`, `games`, `error`. The card is inserted at the next launch. States carry it in section `DUOG`; clips bring their own card.
- `Profiles`: `current`(object id,name,author,summary,features list,packStatus,packProgress), `enabled`(rw), `list`, `buildPack()`, `packs` list, `openFolder()`.
- `Pad`: `connected`,`name`,`bindings` list {action,label,key,pad}, `beginCapture(action,device)`,`cancelCapture()`,`capturing`,`resetBindings()`, signals `navigate(string dir)`,`accept()`,`back()`,`menu()`,`tab(int delta)`; when the menu is open the gamepad drives navigation, else the game.
- `Layout`: `mainRect`,`secondRect`,`hasSecond`,`secondExpanded`(rw), `toggleSecond()`, `touchAt(x,y)`.
- `App`: `menuOpen`(rw), `version`, `toast(text)` + signal toastRequested(text), `openUrl`, `quit()`, `dataDir`, `gpuName`, `testMode`.
Data dir: `<exe dir>/user` when it contains `portable.txt` next to the exe (default in the package), else %APPDATA%/Duolume.

## Build notes (lead, 19:55)
- Per-module static libs: `src/<dir>/*.cpp` -> target `duo_<dir>`; broken code in another module cannot break yours. A test links the modules named on its first line: `// LINK: core profile`. Default is the word after `test_`.
- melonDS is shadow-copied to `<build>/melon/src` with `src/core/patched/**` overlaid (headers too). Include core headers as `#include "NDS.h"`; glad as `#include "frontend/glad/glad.h"`.
- `shaders/<module>/**` => `:/shaders/<module>/...` (QFile). `qml/**` => `qrc:/qml/...`, `assets/**` => `qrc:/assets/...`, `shaders/ui/x.frag` => `qrc:/shaders/ui/x.frag.qsb`.
- Configure: `export PATH=/c/msys64/ucrt64/bin:$PATH; cmake -S duolume -B build-<you> -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_MAKE_PROGRAM=/c/msys64/ucrt64/bin/ninja.exe`
- (lead, 20:00) New QML object `Cheats` (reference video has a Cheats tab): roles `name,code,enabled,valid`; `count,activeCount,available`; `add(name,code)`→"" or error text, `edit(i,name,code)`, `remove(i)`, `setEnabled(i,on)`. UI: add a Cheats tab. New `App` members: `openPath(path)`, `reveal(path)`, `shaderFiles()`, `readText("LICENSE.txt")`, `backdropActive`, `systemDark`. `Stats` object: `gpuMs, sceneW, sceneH, draws, tracked, presentFps`.
- GameView (import Duolume 1.0): properties `compareStandard` (hold-to-compare), `hideUi`, `preview` (fits main screen only; for Display/Graphics page previews), `running`. It draws both screens itself at the Layout rects.
- Automation scripts can drive the packaged app: give important controls an `objectName` (tab_games, tab_states, ..., btn_play, btn_record, ...). The root item id for JS evaluation is Main.qml's root.
- **MEMORY WARNING (lead, 20:09): the PC has only ~2-4 GB of commit left (user's other programs, do not touch them). Everyone: build with `-j2` at most, run ONE test process at a time, no 4x-everything test loops, free big buffers. std::bad_alloc or cc1plus "out of memory" = this, retry; not a code bug.**
20:16 lead: WW TOWN STATES READY in build_logs/wwstate: ww.nds (ROM copy), ww.sav, town.mln (beside a tree, stars), t5.mln, t7.mln (walking area), menu.mln (inventory+map open), a.mln (taxi dialogue), G_walk0.pkt. Load with EmuSession::loadState; build-app/bin/tool_play.exe scripts inputs and shots.
