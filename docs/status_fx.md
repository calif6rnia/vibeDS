19:56 headers published (src/fx/TexturePipeline.h, PostPipeline.h); attr encoding = GAttrFlags in PostPipeline.h; implementing
20:01 TexturePipeline compiles; cut-out textures: alpha is antialiased => discard at a<0.5 (or alpha-to-coverage). Writing PostPipeline
20:06 PostPipeline compiles; writing test_fx
20:12 fx integrated and testable; AO horizon + sun side fixes under test. WARNING: machine is at the commit limit (2.5 GB virtual left): random bad_alloc
20:16 DONE: duo_fx builds, test_fx all passed (standalone build). Default lighting 1.6 ms GPU @1080p. PACKAGING: copy shaders/fx/user/*.glsl to <exe>/shaders/
20:30 fx (assigned by lead): small fixes in render (msaa 0 lost the whole 3D scene: resolve shader; picture effects now on the finished picture) and scene (smooth_amount missing in tessellation cache key, SceneProcessor.cpp topo)
20:39 graphics comparison done; no fx source edits after 20:33 build
