19:56 headers published (src/fx/TexturePipeline.h, PostPipeline.h); attr encoding = GAttrFlags in PostPipeline.h; implementing
20:01 TexturePipeline compiles; cut-out textures: alpha is antialiased => discard at a<0.5 (or alpha-to-coverage). Writing PostPipeline
20:06 PostPipeline compiles; writing test_fx
20:12 fx integrated and testable; AO horizon + sun side fixes under test. WARNING: machine is at the commit limit (2.5 GB virtual left): random bad_alloc
20:16 DONE: duo_fx builds, test_fx all passed (standalone build). Default lighting 1.6 ms GPU @1080p. PACKAGING: copy shaders/fx/user/*.glsl to <exe>/shaders/
20:30 fx (assigned by lead): small fixes in render (msaa 0 lost the whole 3D scene: resolve shader; picture effects now on the finished picture) and scene (smooth_amount missing in tessellation cache key, SceneProcessor.cpp topo)
20:39 graphics comparison done; no fx source edits after 20:33 build
2026-12-24 fx: optional ray tracing `gfx_rt` (0 off, 1 sun shadows, 2 + occlusion and one bounce, 3 + reflections on water and room floors). `RayTracerBvh.h` (CPU: picks 1 or 4 triangles per patch of the added detail, low-detail copies of dense models, BVH built or refitted once per drawn instant on its own thread), `RayTracerShaders.h`, `RayTracer.*` (timers, size of the pass 1/4..1/2, steps down above 6 ms), joined in `PostPipeline::apply`. CPU test against brute force: `tests/test_rt.cpp`; app test: `tests/e2e/f/RT_a.txt`, `RT_b.txt`, `RT.check.py`; numbers in QML: `Stats.rayTracing()`. Compute shaders on the shader cores, not RTX.
