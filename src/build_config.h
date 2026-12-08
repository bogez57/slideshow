////////////////////////////////
//~ bgz: build config
//
// What raddebugger's base and bgz read to know what they are being built
// into: bgz.dll (bgz/build.c) and the slideshow (main.c) both include this
// first, so the headers they share agree. As the editor project's
// build_config.h. Anything left out takes raddebugger's default - see the end
// of bgz/rad/base/base_context_cracking.h.

#ifndef BUILD_CONFIG_H
#define BUILD_CONFIG_H

#define BUILD_TITLE "Slideshow"

// A program with a window: raddebugger's update() calls frame() only when
// this is set - see CoreMainThreadEntry in bgz/bgz/base/base_entry_point.c.
#define OS_FEATURE_GRAPHICAL 1

// raddebugger's own async thread group (rad/base/base_entry_point.c) stays off:
// bgz runs its own - see bgz/base/base_async.h.
#define NEED_ASYNC 0

// The D3D11 debug layer and sokol's validation of every call
// (render_sokol.c). On in every build, as before bgz had the switch.
#define BGZ_RENDER_DEBUG 1

// Around code that is not ours (raddebugger's, stb, spall): no warnings at
// all inside, whatever the compiler.
#if defined(__clang__)
# define COMPILER_WARNINGS_OFF _Pragma("clang diagnostic push") _Pragma("clang diagnostic ignored \"-Weverything\"")
# define COMPILER_WARNINGS_ON  _Pragma("clang diagnostic pop")
#elif defined(_MSC_VER)
# define COMPILER_WARNINGS_OFF __pragma(warning(push, 0))
# define COMPILER_WARNINGS_ON  __pragma(warning(pop))
#else
# define COMPILER_WARNINGS_OFF
# define COMPILER_WARNINGS_ON
#endif

#endif // BUILD_CONFIG_H
