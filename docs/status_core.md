19:57:54 headers EmuSession.h, PacketIO.h, CaptureHooks.h published; impl in progress
20:03:06 test_core builds; EmuSession+capture link OK. SessionController.h/StatesModel.h published. Packets coming to build_logs/packets
20:05:14 PACKETS READY: build_logs/packets/title{00..11}_{a,b}.pkt (consecutive distinct 3D scenes, 2500 polys/40 textures, loadPacket() in core/PacketIO.h). Core tests pass (state roundtrip, fast seek exact). 3D is on packet.bottom at the title.
20:06:47 SessionController.h updated: setInputProvider, setOnFrame(EmuSession&,InputFrame,PacketPtr) AFTER frame, beforeBoot, savePathProvider (old onFrame/onPacket members removed). .cpp next
20:08:20 SessionController.cpp + StatesModel.cpp compile; both onFrame (before, emu thread) and setOnFrame (after) exist. Pull and link.
20:18:25 Session/States/audio pass test_session (59.83 fps pacing). Stock melonDS cross-check byte-identical both ways (build_logs/core_compat.log). saveState/stateHash now canonical (stable across processes).
20:19:46 CORE DONE. Homebrew uses the interpreter automatically. Layer formula exact on the 4 town states. Wild World never uses BOX_TEST: emu_wide_cull has no effect there.
20:36:24 REPLAY FIX in EmuSession.cpp: divider/sqrt registers + key state were missing from melonDS states; now stored in an extra 'DUOX' section (stock skips it). load is history independent. Clips recorded before this change: re-record, their stored hashes no longer match.
21:20:04 E02: Session.audioStats() (QML map: underruns, dropped, level, soundMs, pictureMs, soundAfterPictureMs); C++ counters renamed audioCounters(). Ring: cubic resampling, blended joins, adaptive target, MMCSS emu thread, stall backlog limited to the sound buffer.
