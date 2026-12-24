19:56 header posted; writing renderer
20:02 shaders done, writing SceneRenderer.cpp
20:04 SceneRenderer compiles; writing test_render
20:13 render works on real packets: standard exact, 16:9 centre == 4:3, camera/persp/wire ok (build_logs/render). GL output textures are ROW 0 = TOP
20:15 test: 6.5 ms/frame total at 1080p. NOTE ReplayExporter: r.cam.zoom must stay 1 (renderer already multiplies s.cam_zoom/cam_perspective) and call sr.setSynchronous(true)
20:17 done: test_render PASS (build_logs/render/test_render.log). Untested: fog, edge marking, toon, shadow polygons, W-buffer, wide fades, hi-res sprites, compose. Rear bitmap not implemented (data not captured)
20:30 round 2: icon sprites drawn, profile camera limits, rear bitmap via CapScene, ao 0.42 / shadow 0.28 defaults
