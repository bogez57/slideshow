////////////////////////////////
//~ bgz: bgz's unit
//
// raddebugger's layers (exact copies in rad/) and bgz's on top (bgz/). raddebugger's
// functions are `internal`, so core.c compiles all of this as one unit.
//
// raddebugger's .c files come before the render, font provider and font cache
// headers so its entry point doesn't start them - entry_point does
// (bgz/base/base_entry_point.c). raddebugger's socket and http are in rad/ but
// not built; bgz has its own http (bgz/http/http.h).

#define _CRT_SECURE_NO_WARNINGS

#include "../build_config.h"

// raddebugger's code is held to raddebugger's warnings (its build.bat), not
// to bgz's -Werror -Wconversion -Wshadow (bgz's build.bat).
COMPILER_WARNINGS_OFF

//- raddebugger: headers
#include "rad/base/base_inc.h"
#include "rad/window_manager/window_manager_inc.h"
#include "rad/shell/shell_inc.h"

//- raddebugger: implementations
// On Linux raddebugger's base has main(); in core it is called by
// CoreMainThreadEntry (bgz/linux/base/linux_base.c), and the app has main().
#if OS_LINUX
# define main rad_linux_main
#endif
#include "rad/base/base_inc.c"
#if OS_LINUX
# undef main
#endif
#include "rad/window_manager/window_manager_inc.c"
#include "rad/shell/shell_inc.c"

COMPILER_WARNINGS_ON

//- bgz: headers
#include "bgz/base/base_inc.h"
#include "bgz/window_manager/window_manager.h"
#include "bgz/shell/shell.h"
#include "bgz/http/http.h"

#include "bgz/render/render_core.h"

// raddebugger's, after bgz's render header and held to its warnings like the rest of rad.
COMPILER_WARNINGS_OFF
#include "rad/font_provider/font_provider_inc.h"
COMPILER_WARNINGS_ON

#include "bgz/font_provider/font_provider.h"
#include "bgz/font_cache/font_cache.h"
#include "bgz/draw/draw.h"
#include "bgz/c_lex/c_lex.h"

//- bgz: implementations
#include "bgz/base/base_inc.c"
#include "bgz/window_manager/window_manager.c"
#include "bgz/shell/shell.c"
#include "bgz/http/http.c"
#include "bgz/render/render_core.c"
#if OS_WINDOWS
# include "bgz/render/sokol/render_sokol.c"
#elif OS_LINUX
# include "bgz/render/sokol_gl/render_sokol_gl.c"
#else
# include "bgz/render/stub/render_stub.c"
#endif

COMPILER_WARNINGS_OFF
#include "rad/font_provider/font_provider_inc.c"
COMPILER_WARNINGS_ON

#include "bgz/font_provider/font_provider.c"
#include "bgz/font_cache/font_cache.c"
#include "bgz/draw/draw.c"
#include "bgz/c_lex/c_lex.c"
