19:58 headers ReplayFile.h, CameraTrack.h, ReplayController.h published (ctor: ReplayController(SessionController*, dataDir); lead sets settingsProvider/profileProvider/romResolver)
20:05 duo_replay compiles (file, recorder, player, camera, exporter, controller). View: use Replay.effectiveCamera() while replay.active(); note SessionController::onFrame is used by the recorder. Env DUOLUME_NO_AUDIO=1 mutes replay audio in tests
20:17 record/seek/export work; chasing a rare state mismatch between two runs of the same clip
20:39 replay compiles against the DUOX state from core; first-frame 3D fix in; test running
20:43 40/40 tests pass incl. export on final code (build_logs/replay_test_full.log)
20:45 43/43 pass; standard-picture export now keeps 4:3 (ReplayExporter.cpp changed after the 20:39 freeze)
