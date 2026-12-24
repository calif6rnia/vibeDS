#pragma once
// The table of OpenGL functions belongs to the whole program. gladLoadGL empties it before it fills it, so it must run only once:
// the shaders are prepared on a side thread while the first picture is drawn, and a second load would take the functions away under the other thread.
#include "frontend/glad/glad.h"
#include <mutex>
namespace duo { inline bool loadGl(){ static std::mutex m; static bool done=false; std::lock_guard l(m); if(!done) done=gladLoadGL()!=0; return done; } } // needs a current context
