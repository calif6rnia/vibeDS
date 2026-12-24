19:58 headers done: LayoutEngine.h, InputManager.h, RomInfo.h, LibraryModel.h
20:10 duo_input, duo_library compile; tests linking
20:16 DONE duo_input, duo_library; test_input, test_library pass. Homebrew ROMs in build_logs/homebrew. Interpreter: 5/5 run. JIT (emu_jit=true): most homebrew crashes at boot (undefined instruction / prefetch abort) with every JITArgs option -> core should use the interpreter when the header is homebrew.
Integration: Pad.start() after setDataDir/setSettings; core input provider = Pad.current() once per frame; handleKey() returns the action to perform, controller hotkeys arrive as signal hotkey(action,down,slot,save); Layout.touchAt() on press, touchDrag() while held; include SDL.h only with SDL_MAIN_HANDLED.
