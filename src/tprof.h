// tprof.h - a drop-in profiler for any C or C++ project, writing spall
// captures (.spall) that the Theseus editor's Profiler view opens, with a
// zone's file and line for "Jump to file location". spall-web
// (gravitymoth.com/spall) opens them too.
//
// One file, plain C99 (also C11 and C++): Win32 and the C runtime on Windows,
// pthreads and clock_gettime elsewhere, or your own clock, thread id and lock
// (see the end of this comment). spall.h is inside it (MIT, notice kept
// below), so a project copies just this file.
//
// The editor itself does not use this file: it keeps bgz's base_profile.h,
// which is the same idea on bgz's own threads, arenas and clock.
//
// Usage
//
//    Build the whole project with TPROF_ENABLED=1 (-DTPROF_ENABLED=1, or
//    /DTPROF_ENABLED=1). Without it every macro below is nothing.
//
//    In exactly one .c or .cpp file, best a small one of its own:
//
//       #define TPROF_IMPL
//       #include "tprof.h"
//
//    Everywhere else, just include it:
//
//       #include "tprof.h"
//
//       int main(int argc, char** argv) {
//          TProfInit(argc, argv);            // captures when run with -profile
//          while (running) {
//             TProfTick();                   // lets the editor start and stop captures
//             TProfScope("frame") {
//                Update();
//                Draw();
//             }
//          }
//          TProfShutdown();
//       }
//
//       void Update(void) {
//          TProfBeginFunction();
//          for (int i = 0; i < count; i += 1) {
//             TProfBegin("entity %d", i);
//             ...
//             TProfEnd();
//          }
//          TProfEnd();
//       }
//
//    Run with -profile (to tprof_capture.spall in the current folder) or
//    -profile:<path>, or set the environment variable TPROF_CAPTURE
//    to a path. TProfBeginCapture(path) / TProfEndCapture() record any stretch
//    of the run instead.
//
// Macros
//
//    TProfBegin(fmt, ...)    a zone starts; its name is printf'd from fmt
//    TProfEnd()              the zone last begun on this thread ends
//    TProfScope(fmt, ...)    a zone around the statement or block after it.
//                            A break, return or goto out of it skips its end.
//    TProfBeginFunction()    TProfBegin with the function's name
//    TProfThreadName(name)   this thread's row in the view; "worker_0",
//                            "worker_1"... (alike but for a number at the end)
//                            are kept together as a group. The thread that
//                            starts a capture is "MainThread" unless named:
//                            the view's frame numbers come from its outermost
//                            zones.
//    TProfFlushThread()      writes this thread's buffered events to the file.
//                            The thread that ends the capture is written then;
//                            any other thread only when its buffer fills, so a
//                            worker should call this now and then (after each
//                            job) or its last events are lost.
//    TProfThreadEnd()        flush, and free this thread's buffer: call it
//                            before a profiled thread exits
//    TProfIsCapturing()      1 while a capture runs
//    TProfBeginCapture(path) starts a capture; 1 if it did
//    TProfEndCapture()       ends it and closes the file
//    TProfInit(argc, argv)   starts a capture if asked to (see above); 1 if it did.
//                            Also starts the remote control listener (below)
//    TProfTick()             once a frame, on the main thread: does a start or
//                            stop asked for remotely, and keeps the size the
//                            remote status reports current. Nearly free when
//                            neither is needed
//    TProfShutdown()         ends the capture, if one runs; remote start and
//                            stop are refused from then on
//
//    Define TPROF_SHORT_NAMES as well to also get them without the T:
//    ProfBegin, ProfEnd, ProfScope... Not in a project that has other Prof*
//    macros, such as raddebugger's or bgz's base_profile.h.
//
// Each zone's Begin carries "file:line" (__FILE__ and __LINE__) as its spall
// args; that is what the Profiler view shows and jumps to. A relative
// __FILE__ is looked for under the editor's open project, then the folder the
// capture is in and those above it.
//
// Your own clock, thread id, lock and memory
//
//    The TPROF_IMPL file needs the OS for three things, the TPROF_OS_*
//    macros, and the C runtime for its buffers. Define any of these before
//    TPROF_IMPL to use your own instead; the rest stay built in. With all
//    the TPROF_OS_* defined, tprof.h includes no OS header (no windows.h).
//
//       #define TPROF_OS_NOW_US()     MyNowMicroseconds()   // a monotonic clock, in microseconds
//       #define TPROF_OS_THREAD_ID()  MyThreadId()          // differs per thread (uint32)
//       #define TPROF_OS_LOCK()       MyMutexTake(&g_lock)  // one lock, around the capture file;
//       #define TPROF_OS_UNLOCK()     MyMutexDrop(&g_lock)  // ready before TProfInit or any zone
//       #define TPROF_ALLOC(size)     MyAlloc(size)         // the per-thread buffers: 16 MB for
//       #define TPROF_FREE(ptr)       MyFree(ptr)           // the capturing thread, 1 MB others
//       #define TPROF_IMPL
//       #include "tprof.h"
//
//    LOCK and UNLOCK go together, and so do ALLOC and FREE. Built in: Win32
//    (QueryPerformanceCounter, GetCurrentThreadId, SRWLOCK) on Windows,
//    clock_gettime, a counter and a pthread mutex elsewhere; malloc and free.
//
// On Linux with -std=c99, define _POSIX_C_SOURCE 200809L before any include
// for clock_gettime; link with -pthread.
//
// Remote control (Windows)
//
//    TProfInit starts a thread that listens on a named pipe, so another
//    program - the Theseus editor's Profiler view, or any tool - can start and
//    stop a capture while the program runs. The pipe is
//    \\.\pipe\tprof_<exe file name, lower case>, like tprof_game.exe. Only the
//    first copy of a program gets it, and only programs on this machine run
//    by the same user can send a request. The start or stop itself is done by
//    TProfTick, on the thread that calls it, which is then the capture's
//    MainThread: a program that never calls TProfTick cannot be controlled.
//
//    One request per connection, in message mode: a line of ASCII text. Every
//    reply starts with "tprof 1 " (the protocol's version). A path is last on
//    its line, so it can have spaces.
//
//       start <path>   tprof 1 ok <path>
//                      tprof 1 error <why>: already capturing, bad path (it
//                      must end in .spall), file exists, cannot open, no
//                      tick, shut down
//       stop           tprof 1 ok <bytes> <path>
//                      tprof 1 error <why>: not capturing, no tick, shut down
//       status         tprof 1 capturing <0|1> bytes <n> path <path>
//                      bytes: written so far plus what the ticking thread
//                      holds; path is empty when not capturing
//       anything else  tprof 1 error unknown request
//
//    A start or stop waits up to a second for TProfTick, then is withdrawn
//    and answered "no tick". One still in the pipe when its client has gone
//    (the program was stopped in a debugger) is dropped, never done late.
//
//    Define TPROF_NO_REMOTE to leave it out. With all of the TPROF_OS_* given
//    it is out too, so there is no windows.h, unless TPROF_REMOTE is defined
//    to 1, which brings it and windows.h back. Elsewhere than Windows there
//    is none, and TProfTick does nothing.

#ifndef TPROF_H
#define TPROF_H

#if !defined(TPROF_ENABLED)
#define TPROF_ENABLED 0
#endif

#if TPROF_ENABLED

// spall's own warnings (its fopen, an unused parameter) are not the project's.
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(push)
#pragma warning(disable : 4996 4100)
#elif defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#endif

// ---- spall.h, unchanged (from src/core/bgz/bgz/third_party/spall.h) ----

// SPDX-FileCopyrightText: © 2023 Phillip Trudeau-Tavara <pmttavara@protonmail.com>
// SPDX-License-Identifier: MIT

/*

TODO: Optional Helper APIs:

  - Compression API: would require a mutexed lockable context (yuck...)
      - Either using a ZIP library, a name cache + TIDPID cache, or both (but ZIP is likely more than enough!!!)
      - begin()/end() writes compressed chunks to a caller-determined destination
          - The destination can be the buffered-writing API or a custom user destination
      - Ultimately need to take a lock with some granularity... can that be the caller's responsibility?

  - Counter Event: should allow tracking arbitrary named values with a single event, for memory and frame profiling

  - Ring-buffer API
        spall_ring_init
        spall_ring_emit_begin
        spall_ring_emit_end
        spall_ring_flush
*/

#ifndef SPALL_H
#define SPALL_H

#if !defined(_MSC_VER) || defined(__clang__)
#define SPALL_NOINSTRUMENT __attribute__((no_instrument_function))
#define SPALL_FORCEINLINE __attribute__((always_inline))
#else
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#define SPALL_NOINSTRUMENT // Can't noinstrument on MSVC!
#define SPALL_FORCEINLINE __forceinline
#endif

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>

#define SPALL_FN static inline SPALL_NOINSTRUMENT
#define SPALL_MIN(a, b) (((a) < (b)) ? (a) : (b))
#define SPALL_MAX(a, b) (((a) > (b)) ? (a) : (b))

#pragma pack(push, 1)

typedef struct SpallHeader {
    uint64_t magic_header; // = 0x0BADF00D
    uint64_t version; // = 3
    double   timestamp_unit;
    uint64_t must_be_0;
} SpallHeader;

typedef enum {
    SpallEventType_Invalid             = 0,
    SpallEventType_Custom_Data         = 1, // Basic readers can skip this.
    SpallEventType_StreamOver          = 2,

    SpallEventType_Begin               = 3,
    SpallEventType_End                 = 4,
    SpallEventType_Instant             = 5,

    SpallEventType_Overwrite_Timestamp = 6, // Retroactively change timestamp units - useful for incrementally improving RDTSC frequency.
    SpallEventType_Pad_Skip            = 7,

	SpallEventType_NameProcess         = 8,
	SpallEventType_NameThread          = 9,
} SpallEventType;

typedef struct SpallBufferHeader {
	uint32_t size;
	uint32_t tid;
	uint32_t pid;
	uint64_t first_ts;
} SpallBufferHeader;

typedef struct SpallBeginEvent {
    uint8_t type; // = SpallEventType_Begin
    uint64_t when;

    uint8_t name_length;
    uint8_t args_length;
} SpallBeginEvent;

typedef struct SpallBeginEventMax {
    SpallBeginEvent event;
    char name_bytes[255];
    char args_bytes[255];
} SpallBeginEventMax;

typedef struct SpallEndEvent {
    uint8_t  type; // = SpallEventType_End
    uint64_t when;
} SpallEndEvent;

typedef struct SpallPadSkipEvent {
    uint8_t  type; // = SpallEventType_Pad_Skip
    uint32_t size;
} SpallPadSkipEvent;

typedef struct SpallNameContainerEvent {
	uint8_t type; // = SpallEventType_NameThread/Process
	uint8_t name_length;
} SpallNameContainerEvent;

typedef struct SpallNameContainerEventMax {
    SpallNameContainerEvent event;
    char name_bytes[255];
} SpallNameContainerEventMax;

#pragma pack(pop)

typedef struct SpallProfile SpallProfile;

// Important!: If you define your own callbacks, mark them SPALL_NOINSTRUMENT!
typedef bool (*SpallWriteCallback)(SpallProfile *self, const void *data, size_t length);
typedef bool (*SpallFlushCallback)(SpallProfile *self);
typedef void (*SpallCloseCallback)(SpallProfile *self);

struct SpallProfile {
    double timestamp_unit;
    SpallWriteCallback write;
    SpallFlushCallback flush;
    SpallCloseCallback close;
    void *data;
};

// Important!: If you are writing Begin/End events, then do NOT write
//             events for the same PID + TID pair on different buffers!!!
typedef struct SpallBuffer {
    void *data;
    size_t length;
	uint32_t tid;
	uint32_t pid;

    // Internal data - don't assign this
    size_t head;
	uint64_t first_ts;
} SpallBuffer;

#ifdef __cplusplus
extern "C" {
#endif

SPALL_FN SPALL_FORCEINLINE bool spall__file_write(SpallProfile *ctx, const void *p, size_t n) {
    if (fwrite(p, n, 1, (FILE *)ctx->data) != 1) return false;
    return true;
}
SPALL_FN bool spall__file_flush(SpallProfile *ctx) {
    if (fflush((FILE *)ctx->data)) return false;
    return true;
}
SPALL_FN void spall__file_close(SpallProfile *ctx) {
    fclose((FILE *)ctx->data);
    ctx->data = NULL;
}

SPALL_FN SPALL_FORCEINLINE bool spall__buffer_flush(SpallProfile *ctx, SpallBuffer *wb, uint64_t ts) {
	wb->first_ts = SPALL_MAX(wb->first_ts, ts);

	SpallBufferHeader hdr;
	hdr.size = wb->head - sizeof(SpallBufferHeader);
	hdr.pid = wb->pid;
	hdr.tid = wb->tid;
	hdr.first_ts = wb->first_ts;

	memcpy(wb->data, &hdr, sizeof(hdr));

	if (!ctx->write(ctx, wb->data, wb->head)) return false;
	if (!ctx->flush(ctx)) return false;
    wb->head = sizeof(SpallBufferHeader);
    return true;
}

SPALL_FN bool spall_buffer_flush(SpallProfile *ctx, SpallBuffer *wb) {
    if (!spall__buffer_flush(ctx, wb, 0)) return false;
    return true;
}

SPALL_FN bool spall_buffer_quit(SpallProfile *ctx, SpallBuffer *wb) {
    if (!spall_buffer_flush(ctx, wb)) return false;
    return true;
}

SPALL_FN size_t spall_build_header(void *buffer, size_t rem_size, double timestamp_unit) {
    size_t header_size = sizeof(SpallHeader);
    if (header_size > rem_size) {
        return 0;
    }

    SpallHeader *header = (SpallHeader *)buffer;
    header->magic_header = 0x0BADF00D;
    header->version = 3;
    header->timestamp_unit = timestamp_unit;
    header->must_be_0 = 0;
    return header_size;
}
SPALL_FN SPALL_FORCEINLINE size_t spall_build_begin(void *buffer, size_t rem_size, const char *name, int32_t name_len, const char *args, int32_t args_len, uint64_t when) {
    SpallBeginEventMax *ev = (SpallBeginEventMax *)buffer;
    uint8_t trunc_name_len = (uint8_t)SPALL_MIN(name_len, 255); // will be interpreted as truncated in the app (?)
    uint8_t trunc_args_len = (uint8_t)SPALL_MIN(args_len, 255); // will be interpreted as truncated in the app (?)

    size_t ev_size = sizeof(SpallBeginEvent) + trunc_name_len + trunc_args_len;
    if (ev_size > rem_size) {
        return 0;
    }

    ev->event.type = SpallEventType_Begin;
    ev->event.when = when;
    ev->event.name_length = trunc_name_len;
    ev->event.args_length = trunc_args_len;
    memcpy(ev->name_bytes,                  name, trunc_name_len);
    memcpy(ev->name_bytes + trunc_name_len, args, trunc_args_len);

    return ev_size;
}
SPALL_FN SPALL_FORCEINLINE size_t spall_build_end(void *buffer, size_t rem_size, uint64_t when) {
    size_t ev_size = sizeof(SpallEndEvent);
    if (ev_size > rem_size) {
        return 0;
    }

    SpallEndEvent *ev = (SpallEndEvent *)buffer;
    ev->type = SpallEventType_End;
    ev->when = when;

    return ev_size;
}
SPALL_FN SPALL_FORCEINLINE size_t spall_build_name(void *buffer, size_t rem_size, const char *name, int32_t name_len, SpallEventType type) {
    SpallNameContainerEventMax *ev = (SpallNameContainerEventMax *)buffer;
    uint8_t trunc_name_len = (uint8_t)SPALL_MIN(name_len, 255); // will be interpreted as truncated in the app (?)

    size_t ev_size = sizeof(SpallNameContainerEvent) + trunc_name_len;
    if (ev_size > rem_size) {
        return 0;
    }

    ev->event.type = type;
    ev->event.name_length = trunc_name_len;
    memcpy(ev->name_bytes, name, trunc_name_len);

    return ev_size;
}

SPALL_FN void spall_quit(SpallProfile *ctx) {
    if (!ctx) return;
    if (ctx->close) ctx->close(ctx);

    memset(ctx, 0, sizeof(*ctx));
}

SPALL_FN bool spall_init_callbacks(double timestamp_unit,
								   SpallWriteCallback write,
								   SpallFlushCallback flush,
								   SpallCloseCallback close,
								   void *userdata,
								   SpallProfile *ctx) {

    if (timestamp_unit < 0) return false;

    memset(ctx, 0, sizeof(*ctx));
    ctx->timestamp_unit = timestamp_unit;
    ctx->data = userdata;
    ctx->write = write;
    ctx->flush = flush;
    ctx->close = close;

	SpallHeader header;
	size_t len = spall_build_header(&header, sizeof(header), timestamp_unit);
	if (!ctx->write(ctx, &header, len)) {
		spall_quit(ctx);
		return false;
	}

    return true;
}

SPALL_FN bool spall_init_file(const char* filename, double timestamp_unit, SpallProfile *ctx) {
    if (!filename) return false;

    FILE *f = fopen(filename, "wb"); // TODO: handle utf8 and long paths on windows
    if (f) { // basically freopen() but we don't want to force users to lug along another macro define
        fclose(f);
        f = fopen(filename, "ab");
    }
	if (!f) { return false; }

    return spall_init_callbacks(timestamp_unit, spall__file_write, spall__file_flush, spall__file_close, (void *)f, ctx);
}

SPALL_FN bool spall_flush(SpallProfile *ctx) {
    if (!ctx->flush(ctx)) return false;
    return true;
}

SPALL_FN bool spall_buffer_init(SpallProfile *ctx, SpallBuffer *wb) {
	// Fails if buffer is not big enough to contain at least one event!
	if (wb->length < sizeof(SpallBufferHeader) + sizeof(SpallBeginEventMax)) {
		return false;
	}

	wb->head = sizeof(SpallBufferHeader);
	return true;
}


SPALL_FN SPALL_FORCEINLINE bool spall_buffer_begin_args(SpallProfile *ctx, SpallBuffer *wb, const char *name, int32_t name_len, const char *args, int32_t args_len, uint64_t when) {
	if ((wb->head + sizeof(SpallBeginEventMax)) > wb->length) {
		if (!spall__buffer_flush(ctx, wb, when)) {
			return false;
		}
	}

	wb->head += spall_build_begin((char *)wb->data + wb->head, wb->length - wb->head, name, name_len, args, args_len, when);

    return true;
}

SPALL_FN bool spall_buffer_begin(SpallProfile *ctx, SpallBuffer *wb, const char *name, int32_t name_len, uint64_t when) {
    return spall_buffer_begin_args(ctx, wb, name, name_len, "", 0, when);
}

SPALL_FN bool spall_buffer_end(SpallProfile *ctx, SpallBuffer *wb, uint64_t when) {
	if ((wb->head + sizeof(SpallEndEvent)) > wb->length) {
		if (!spall__buffer_flush(ctx, wb, when)) {
			return false;
		}
	}

	wb->head += spall_build_end((char *)wb->data + wb->head, wb->length - wb->head, when);
	return true;
}

SPALL_FN bool spall_buffer_name_thread(SpallProfile *ctx, SpallBuffer *wb, const char *name, int32_t name_len) {
	if ((wb->head + sizeof(SpallNameContainerEvent)) > wb->length) {
		if (!spall__buffer_flush(ctx, wb, 0)) {
			return false;
		}
	}

	wb->head += spall_build_name((char *)wb->data + wb->head, wb->length - wb->head, name, name_len, SpallEventType_NameThread);
	return true;
}

SPALL_FN bool spall_buffer_name_process(SpallProfile *ctx, SpallBuffer *wb, const char *name, int32_t name_len) {
	if ((wb->head + sizeof(SpallNameContainerEvent)) > wb->length) {
		if (!spall__buffer_flush(ctx, wb, 0)) {
			return false;
		}
	}

	wb->head += spall_build_name((char *)wb->data + wb->head, wb->length - wb->head, name, name_len, SpallEventType_NameProcess);
	return true;
}

#ifdef __cplusplus
}
#endif

#endif // SPALL_H

// ---- end of spall.h ----

#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(pop)
#elif defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

#if defined(__GNUC__) || defined(__clang__)
#define TPROF__PRINTF(fmt_at, args_at) __attribute__((format(printf, fmt_at, args_at)))
#else
#define TPROF__PRINTF(fmt_at, args_at)
#endif

#ifdef __cplusplus
extern "C" {
#endif

extern volatile int tprof_capturing;
extern volatile int tprof_remote_pending;

void tprof_begin(const char* file, int line, const char* fmt, ...) TPROF__PRINTF(3, 4);
void tprof_end(void);
void tprof_thread_name(const char* name);
void tprof_flush_thread(void);
void tprof_thread_end(void);
int  tprof_begin_capture(const char* path);
void tprof_end_capture(void);
int  tprof_init(int argc, char** argv);
void tprof_tick(void);
void tprof_shutdown(void);

#ifdef __cplusplus
}
#endif

#define TProfBegin(...) ((void)(tprof_capturing ? (tprof_begin(__FILE__, __LINE__, __VA_ARGS__), 0) : 0))
#define TProfEnd() ((void)(tprof_capturing ? (tprof_end(), 0) : 0))
#define TProfThreadName(name) tprof_thread_name(name)
#define TProfFlushThread() ((void)(tprof_capturing ? (tprof_flush_thread(), 0) : 0))
#define TProfThreadEnd() tprof_thread_end()
#define TProfIsCapturing() (tprof_capturing != 0)
#define TProfBeginCapture(path) tprof_begin_capture(path)
#define TProfEndCapture() tprof_end_capture()
#define TProfInit(argc, argv) tprof_init((argc), (argv))
#define TProfTick() ((void)((tprof_capturing || tprof_remote_pending) ? (tprof_tick(), 0) : 0))
#define TProfShutdown() tprof_shutdown()

#else

#define TProfBegin(...) ((void)0)
#define TProfEnd() ((void)0)
#define TProfThreadName(name) ((void)0)
#define TProfFlushThread() ((void)0)
#define TProfThreadEnd() ((void)0)
#define TProfIsCapturing() (0)
#define TProfBeginCapture(path) (0)
#define TProfEndCapture() ((void)0)
#define TProfInit(argc, argv) ((void)(argc), (void)(argv), 0)
#define TProfTick() ((void)0)
#define TProfShutdown() ((void)0)

#endif // TPROF_ENABLED

#define TProfBeginFunction() TProfBegin("%s", __func__)

// Still a loop when profiling is off, so a break inside means the same either way.
#define TPROF__CAT2(a, b) a##b
#define TPROF__CAT(a, b) TPROF__CAT2(a, b)
#define TPROF__SCOPE_VAR TPROF__CAT(tprof_scope_, __LINE__)
#define TProfScope(...) for (int TPROF__SCOPE_VAR = (TProfBegin(__VA_ARGS__), 0); TPROF__SCOPE_VAR == 0; TPROF__SCOPE_VAR = (TProfEnd(), 1))

#if defined(TPROF_SHORT_NAMES)
#define ProfBegin(...) TProfBegin(__VA_ARGS__)
#define ProfEnd() TProfEnd()
#define ProfScope(...) TProfScope(__VA_ARGS__)
#define ProfBeginFunction() TProfBeginFunction()
#define ProfThreadName(name) TProfThreadName(name)
#define ProfFlushThread() TProfFlushThread()
#define ProfThreadEnd() TProfThreadEnd()
#define ProfIsCapturing() TProfIsCapturing()
#define ProfBeginCapture(path) TProfBeginCapture(path)
#define ProfEndCapture() TProfEndCapture()
#define ProfInit(argc, argv) TProfInit(argc, argv)
#define ProfTick() TProfTick()
#define ProfShutdown() TProfShutdown()
#endif

#endif // TPROF_H

////////////////////////////////
// Implementation

#if defined(TPROF_IMPL) && TPROF_ENABLED && !defined(TPROF_IMPL_INCLUDED)
#define TPROF_IMPL_INCLUDED

#include <stdarg.h>
#include <stdlib.h>

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996) // fopen, getenv
#endif

// Compiler features, not OS calls: these never need an OS header.
#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#define TPROF__STORE(p, v) _InterlockedExchange((volatile long*)(p), (long)(v))
#define TPROF__INCREMENT(p) _InterlockedIncrement((volatile long*)(p))
#define TPROF__CAS(p, from, to) (_InterlockedCompareExchange((volatile long*)(p), (long)(to), (long)(from)) == (long)(from))
#define TPROF__LOAD(p) _InterlockedOr((volatile long*)(p), 0)
#else
#define TPROF__STORE(p, v) __atomic_store_n((p), (v), __ATOMIC_SEQ_CST)
#define TPROF__INCREMENT(p) __atomic_add_fetch((p), 1, __ATOMIC_SEQ_CST)
#define TPROF__CAS(p, from, to) __sync_bool_compare_and_swap((p), (from), (to))
#define TPROF__LOAD(p) __atomic_load_n((p), __ATOMIC_SEQ_CST)
#endif

#if defined(__cplusplus)
#define TPROF__THREAD_LOCAL thread_local
#elif defined(_MSC_VER)
#define TPROF__THREAD_LOCAL __declspec(thread)
#else
#define TPROF__THREAD_LOCAL __thread
#endif

#if defined(TPROF_OS_LOCK) != defined(TPROF_OS_UNLOCK)
#error "tprof.h: define TPROF_OS_LOCK and TPROF_OS_UNLOCK together"
#endif
#if defined(TPROF_ALLOC) != defined(TPROF_FREE)
#error "tprof.h: define TPROF_ALLOC and TPROF_FREE together"
#endif

#ifndef TPROF_ALLOC
#define TPROF_ALLOC(size) malloc(size)
#define TPROF_FREE(ptr) free(ptr)
#endif

// Remote control: Windows, not TPROF_NO_REMOTE, and not when every TPROF_OS_*
// is given (no windows.h then) unless TPROF_REMOTE asks for it. Decided before
// the built-in TPROF_OS_* below are defined.
#if defined(_WIN32) && !defined(TPROF_NO_REMOTE) && \
    (!(defined(TPROF_OS_NOW_US) && defined(TPROF_OS_THREAD_ID) && defined(TPROF_OS_LOCK)) || (defined(TPROF_REMOTE) && TPROF_REMOTE))
#define TPROF__REMOTE 1
#else
#define TPROF__REMOTE 0
#endif

// The OS's clock, thread id and lock, for whichever of them the project has
// not given its own. With all three given, no OS header is included.
#if !defined(TPROF_OS_NOW_US) || !defined(TPROF_OS_THREAD_ID) || !defined(TPROF_OS_LOCK)
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#ifndef TPROF_OS_LOCK
static SRWLOCK tprof__os_lock = SRWLOCK_INIT;
#define TPROF_OS_LOCK() AcquireSRWLockExclusive(&tprof__os_lock)
#define TPROF_OS_UNLOCK() ReleaseSRWLockExclusive(&tprof__os_lock)
#endif

#ifndef TPROF_OS_THREAD_ID
#define TPROF_OS_THREAD_ID() GetCurrentThreadId()
#endif

#ifndef TPROF_OS_NOW_US
static uint64_t tprof__os_now_us(void) {
   static LARGE_INTEGER frequency; // racing first calls write the same value
   LARGE_INTEGER        now;
   if (frequency.QuadPart == 0) {
      QueryPerformanceFrequency(&frequency);
   }
   QueryPerformanceCounter(&now);
   uint64_t f = (uint64_t)frequency.QuadPart;
   uint64_t c = (uint64_t)now.QuadPart;
   return (c / f) * 1000000 + (c % f) * 1000000 / f;
}
#define TPROF_OS_NOW_US() tprof__os_now_us()
#endif

#else
#include <pthread.h>
#include <time.h>

#ifndef TPROF_OS_LOCK
static pthread_mutex_t tprof__os_lock = PTHREAD_MUTEX_INITIALIZER;
#define TPROF_OS_LOCK() pthread_mutex_lock(&tprof__os_lock)
#define TPROF_OS_UNLOCK() pthread_mutex_unlock(&tprof__os_lock)
#endif

// Spall only needs the ids to differ, so each thread takes the next number.
#ifndef TPROF_OS_THREAD_ID
static volatile uint32_t tprof__os_next_tid = 0;
static uint32_t tprof__os_thread_id(void) {
   static TPROF__THREAD_LOCAL uint32_t tid = 0;
   if (tid == 0) {
      tid = TPROF__INCREMENT(&tprof__os_next_tid);
   }
   return tid;
}
#define TPROF_OS_THREAD_ID() tprof__os_thread_id()
#endif

#ifndef TPROF_OS_NOW_US
static uint64_t tprof__os_now_us(void) {
   struct timespec ts;
   clock_gettime(CLOCK_MONOTONIC, &ts);
   return (uint64_t)ts.tv_sec * 1000000 + (uint64_t)ts.tv_nsec / 1000;
}
#define TPROF_OS_NOW_US() tprof__os_now_us()
#endif

#endif
#endif

#if TPROF__REMOTE
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

volatile int tprof_capturing = 0;

// Set while a remote start or stop waits for TProfTick.
volatile int tprof_remote_pending = 0;

// Counts captures. A thread's buffer belongs to one, and is started again on
// the thread's first zone of the next: what it still held of the last capture
// (a worker's events since its last flush) is dropped, not written into the
// new file.
static volatile int tprof__capture_id = 0;

// The capture file, shared by every thread's buffer. Each thread writes its
// buffer on its own schedule and the capture's end closes the file, so all
// three go through TPROF_OS_LOCK: otherwise a worker flushing at the moment
// of the close writes to a closed FILE.
static FILE*        tprof__file = 0;
static SpallProfile tprof__spall;

// For the remote status, both under TPROF_OS_LOCK: the capture's file and
// what has been written to it. The main thread's buffered bytes are added,
// as TProfTick last saw them.
static char            tprof__path[1024];
static uint64_t        tprof__bytes_written = 0;
static volatile size_t tprof__main_buffered = 0;

// The thread that started the capture: given the big buffer, and named
// MainThread unless it has a name.
static uint32_t tprof__main_tid = 0;

typedef struct TProfThread {
   SpallBuffer buffer;
   int         capture_id;
   int         open_zones; // Begins written in this capture, less Ends
   char        name[64];
   int         name_size;
} TProfThread;

static TPROF__THREAD_LOCAL TProfThread tprof__thread;

// Microseconds, for the spall header's timestamp unit of 1000 (ns per tick),
// as the editor's own captures write them.
static uint64_t tprof__now(void) {
   return (uint64_t)TPROF_OS_NOW_US();
}

static uint32_t tprof__tid(void) {
   return (uint32_t)TPROF_OS_THREAD_ID();
}

static SPALL_NOINSTRUMENT bool tprof__write(SpallProfile* self, const void* data, size_t length) {
   (void)self;
   TPROF_OS_LOCK();
   bool ok = tprof__file != 0 && fwrite(data, length, 1, tprof__file) == 1;
   if (ok) {
      tprof__bytes_written += length;
   }
   TPROF_OS_UNLOCK();
   return ok;
}

static SPALL_NOINSTRUMENT bool tprof__flush(SpallProfile* self) {
   (void)self;
   TPROF_OS_LOCK();
   bool ok = tprof__file != 0 && fflush(tprof__file) == 0;
   TPROF_OS_UNLOCK();
   return ok;
}

static SPALL_NOINSTRUMENT void tprof__close(SpallProfile* self) {
   (void)self;
}

static int tprof__current(TProfThread* t) {
   return t->buffer.data != 0 && t->capture_id == tprof__capture_id;
}

// This thread's buffer, made on its first zone and started again on its first
// zone of each capture. 0 when there is no memory for it.
static int tprof__thread_ready(void) {
   TProfThread* t = &tprof__thread;

   if (t->buffer.data == 0) {
      // A full buffer is written on the thread that filled it, in the middle
      // of whatever zone is open, and a slow write stalls it. The capturing
      // thread fills its buffer most, so it gets 16 MB; others 1 MB.
      uint32_t tid    = tprof__tid();
      size_t   length = tid == tprof__main_tid ? ((size_t)16 << 20) : ((size_t)1 << 20);
      t->buffer.data  = TPROF_ALLOC(length);
      if (t->buffer.data == 0) {
         return 0;
      }
      t->buffer.length = length;
      // Spall files each thread's events under the tid in its buffer. Without
      // it every thread is tid 0, and zones from different threads nest.
      t->buffer.tid = tid;
      t->capture_id = 0;
   }

   int capture_id = tprof__capture_id;
   if (t->capture_id != capture_id) {
      t->capture_id = capture_id;
      t->open_zones = 0;
      spall_buffer_init(&tprof__spall, &t->buffer);

      if (t->name_size != 0) {
         spall_buffer_name_thread(&tprof__spall, &t->buffer, t->name, t->name_size);
      }
      else if (t->buffer.tid == tprof__main_tid) {
         spall_buffer_name_thread(&tprof__spall, &t->buffer, "MainThread", 10);
      }
   }
   return 1;
}

void tprof_begin(const char* file, int line, const char* fmt, ...) {
   TProfThread* t = &tprof__thread;
   if (!tprof__thread_ready()) {
      return;
   }

   char    name[256];
   char    where[256];
   va_list args;
   va_start(args, fmt);
   int name_size = vsnprintf(name, sizeof(name), fmt, args);
   va_end(args);
   int where_size = snprintf(where, sizeof(where), "%s:%d", file, line);

   name_size  = name_size < 0 ? 0 : name_size >= (int)sizeof(name) ? (int)sizeof(name) - 1 : name_size;
   where_size = where_size < 0 ? 0 : where_size >= (int)sizeof(where) ? (int)sizeof(where) - 1 : where_size;

   if (spall_buffer_begin_args(&tprof__spall, &t->buffer, name, name_size, where, where_size, tprof__now())) {
      t->open_zones += 1;
   }
}

// Only the End of a zone begun in this capture. A capture started part way
// through a run starts inside zones begun before it, whose Ends would be Ends
// with no Begin.
void tprof_end(void) {
   TProfThread* t = &tprof__thread;
   if (tprof__current(t) && t->open_zones > 0) {
      spall_buffer_end(&tprof__spall, &t->buffer, tprof__now());
      t->open_zones -= 1;
   }
}

void tprof_thread_name(const char* name) {
   TProfThread* t = &tprof__thread;
   size_t         size = strlen(name);
   size              = size < sizeof(t->name) ? size : sizeof(t->name);
   memcpy(t->name, name, size);
   t->name_size = (int)size;

   if (tprof_capturing && tprof__current(t)) {
      spall_buffer_name_thread(&tprof__spall, &t->buffer, t->name, t->name_size);
   }
}

void tprof_flush_thread(void) {
   TProfThread* t = &tprof__thread;
   if (tprof__current(t)) {
      spall_buffer_flush(&tprof__spall, &t->buffer);
   }
}

void tprof_thread_end(void) {
   TProfThread* t = &tprof__thread;
   if (tprof_capturing && tprof__current(t)) {
      spall_buffer_flush(&tprof__spall, &t->buffer);
   }
   if (t->buffer.data != 0) {
      TPROF_FREE(t->buffer.data);
   }
   memset(t, 0, sizeof(*t));
}

int tprof_begin_capture(const char* path) {
   if (tprof_capturing) {
      return 0;
   }

   FILE* file = fopen(path, "wb");
   if (file == 0) {
      return 0;
   }

   tprof__main_tid = tprof__tid();

   // Our callbacks instead of spall_init_file's plain FILE ones (see
   // tprof__file), and set once rather than through spall_init_callbacks,
   // which zeroes them while a straggling worker may be about to call one.
   if (tprof__spall.write == 0) {
      tprof__spall.timestamp_unit = 1000.0;
      tprof__spall.write          = tprof__write;
      tprof__spall.flush          = tprof__flush;
      tprof__spall.close          = tprof__close;
   }

   size_t path_size = strlen(path);
   path_size        = path_size < sizeof(tprof__path) ? path_size : sizeof(tprof__path) - 1;

   TPROF_OS_LOCK();
   tprof__file          = file;
   tprof__bytes_written = 0;
   memcpy(tprof__path, path, path_size);
   tprof__path[path_size] = 0;
   TPROF_OS_UNLOCK();
   tprof__main_buffered = 0;

   SpallHeader header;
   spall_build_header(&header, sizeof(header), tprof__spall.timestamp_unit);
   if (!tprof__write(&tprof__spall, &header, sizeof(header))) {
      TPROF_OS_LOCK();
      fclose(tprof__file);
      tprof__file = 0;
      TPROF_OS_UNLOCK();
      return 0;
   }

   // A new capture before capturing is seen, so no thread writes into it
   // from a buffer of the last one.
   TPROF__INCREMENT(&tprof__capture_id);
   TPROF__STORE(&tprof_capturing, 1);
   return 1;
}

// The calling thread's events are written; any other thread's since its last
// TProfFlushThread are lost. Each thread keeps its buffer for the next capture.
void tprof_end_capture(void) {
   if (!tprof_capturing) {
      return;
   }
   TPROF__STORE(&tprof_capturing, 0);

   TProfThread* t = &tprof__thread;
   if (tprof__current(t)) {
      spall_buffer_flush(&tprof__spall, &t->buffer);
   }

   TPROF_OS_LOCK();
   if (tprof__file != 0) {
      fclose(tprof__file);
      tprof__file = 0;
   }
   tprof__path[0] = 0;
   TPROF_OS_UNLOCK();
   tprof__main_buffered = 0;
}

////////////////////////////////
// Remote control: see the top comment

// A start or stop handed from the listener to TProfTick. The listener puts
// it Ready; the tick takes it (Taken) and leaves the reply (Done); the
// listener sends the reply and frees the slot (Idle). A request the tick does
// not take in time the listener withdraws, Ready to Idle, so a late tick
// cannot act on it.
enum { TPROF__REQUEST_IDLE, TPROF__REQUEST_READY, TPROF__REQUEST_TAKEN, TPROF__REQUEST_DONE };

static volatile long tprof__request_state = TPROF__REQUEST_IDLE;
static int           tprof__request_stop  = 0;
static char          tprof__request_path[1024];
static char          tprof__request_reply[1200];
static volatile int  tprof__shut_down = 0;

void tprof_tick(void) {
   if (tprof_remote_pending && TPROF__CAS(&tprof__request_state, TPROF__REQUEST_READY, TPROF__REQUEST_TAKEN)) {
      char* reply = tprof__request_reply;
      int   size  = (int)sizeof(tprof__request_reply);

      if (tprof__shut_down) {
         snprintf(reply, size, "tprof 1 error shut down");
      }
      else if (tprof__request_stop) {
         if (!tprof_capturing) {
            snprintf(reply, size, "tprof 1 error not capturing");
         }
         else {
            char path[sizeof(tprof__path)];
            TPROF_OS_LOCK();
            memcpy(path, tprof__path, sizeof(path));
            TPROF_OS_UNLOCK();

            tprof_end_capture();
            snprintf(reply, size, "tprof 1 ok %llu %s", (unsigned long long)tprof__bytes_written, path);
         }
      }
      else if (tprof_capturing) {
         snprintf(reply, size, "tprof 1 error already capturing");
      }
      else if (!tprof_begin_capture(tprof__request_path)) {
         snprintf(reply, size, "tprof 1 error cannot open");
      }
      else {
         snprintf(reply, size, "tprof 1 ok %s", tprof__request_path);
      }

      TPROF__STORE(&tprof_remote_pending, 0);
      TPROF__STORE(&tprof__request_state, TPROF__REQUEST_DONE);
   }

   // What the main thread holds and has not written yet, for status.
   TProfThread* t = &tprof__thread;
   if (tprof_capturing && tprof__current(t) && t->buffer.tid == tprof__main_tid) {
      tprof__main_buffered = t->buffer.head;
   }
}

void tprof_shutdown(void) {
   TPROF__STORE(&tprof__shut_down, 1);
   tprof_end_capture();
}

#if TPROF__REMOTE

static int tprof__ends_with_spall(const char* path, size_t size) {
   const char* end = ".spall";
   if (size < 6) {
      return 0;
   }
   for (size_t i = 0; i < 6; i += 1) {
      char c = path[size - 6 + i];
      c      = (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
      if (c != end[i]) {
         return 0;
      }
   }
   return 1;
}

// The reply to one request. A start or stop is handed to TProfTick and
// waited for, up to a second.
static void tprof__answer(const char* request, size_t size, char* reply, int reply_size) {
   while (size > 0 && (request[size - 1] == '\n' || request[size - 1] == '\r')) {
      size -= 1;
   }

   int is_start = size > 6 && memcmp(request, "start ", 6) == 0;
   int is_stop  = size == 4 && memcmp(request, "stop", 4) == 0;

   if (size == 6 && memcmp(request, "status", 6) == 0) {
      TPROF_OS_LOCK();
      unsigned long long bytes = (unsigned long long)(tprof__bytes_written + (tprof_capturing ? tprof__main_buffered : 0));
      snprintf(reply, reply_size, "tprof 1 capturing %d bytes %llu path %s", tprof_capturing ? 1 : 0, bytes, tprof_capturing ? tprof__path : "");
      TPROF_OS_UNLOCK();
      return;
   }

   if (!is_start && !is_stop) {
      snprintf(reply, reply_size, "tprof 1 error unknown request");
      return;
   }

   if (tprof__shut_down) {
      snprintf(reply, reply_size, "tprof 1 error shut down");
      return;
   }

   if (is_start) {
      const char* path      = request + 6;
      size_t      path_size = size - 6;

      if (path_size >= sizeof(tprof__request_path) || !tprof__ends_with_spall(path, path_size)) {
         snprintf(reply, reply_size, "tprof 1 error bad path");
         return;
      }
      memcpy(tprof__request_path, path, path_size);
      tprof__request_path[path_size] = 0;

      if (GetFileAttributesA(tprof__request_path) != INVALID_FILE_ATTRIBUTES) {
         snprintf(reply, reply_size, "tprof 1 error file exists");
         return;
      }
   }

   tprof__request_stop = is_stop;
   TPROF__STORE(&tprof__request_state, TPROF__REQUEST_READY);
   TPROF__STORE(&tprof_remote_pending, 1);

   // Sleep(1) can take a whole timer tick, so the time is read, not counted.
   ULONGLONG give_up = GetTickCount64() + 1000;
   while (TPROF__LOAD(&tprof__request_state) != TPROF__REQUEST_DONE && GetTickCount64() < give_up) {
      Sleep(1);
   }

   if (TPROF__CAS(&tprof__request_state, TPROF__REQUEST_READY, TPROF__REQUEST_IDLE)) {
      TPROF__STORE(&tprof_remote_pending, 0);
      snprintf(reply, reply_size, "tprof 1 error no tick");
      return;
   }

   // Taken by the tick just now: it is short, so wait for it to finish.
   while (TPROF__LOAD(&tprof__request_state) != TPROF__REQUEST_DONE) {
      Sleep(1);
   }
   snprintf(reply, reply_size, "%s", tprof__request_reply);
   TPROF__STORE(&tprof__request_state, TPROF__REQUEST_IDLE);
}

// One client at a time, for as long as the program runs. Blocking calls: the
// thread ends with the process.
static DWORD WINAPI tprof__listen(LPVOID unused) {
   (void)unused;
   char   exe[MAX_PATH];
   char   name[MAX_PATH + 32];
   DWORD  exe_size = GetModuleFileNameA(0, exe, MAX_PATH);
   DWORD  start    = exe_size;

   while (start > 0 && exe[start - 1] != '\\' && exe[start - 1] != '/') {
      start -= 1;
   }
   for (DWORD i = start; i < exe_size; i += 1) {
      exe[i] = (exe[i] >= 'A' && exe[i] <= 'Z') ? (char)(exe[i] - 'A' + 'a') : exe[i];
   }
   snprintf(name, sizeof(name), "\\\\.\\pipe\\tprof_%.*s", (int)(exe_size - start), exe + start);

   // The first copy of the program only. The default security lets other
   // users connect only to read, so only this user can send a request.
   HANDLE pipe = CreateNamedPipeA(name, PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                  PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 4096, 4096, 0, 0);
   if (pipe == INVALID_HANDLE_VALUE) {
      return 0;
   }

   for (;;) {
      if (ConnectNamedPipe(pipe, 0) || GetLastError() == ERROR_PIPE_CONNECTED) {
         char  request[1200];
         char  reply[1400];
         DWORD got  = 0;
         BOOL  read = ReadFile(pipe, request, sizeof(request), &got, 0);

         if (!read && GetLastError() == ERROR_MORE_DATA) {
            snprintf(reply, sizeof(reply), "tprof 1 error unknown request");
         }
         else if (!read || PeekNamedPipe(pipe, 0, 0, 0, 0, 0) == 0) {
            // The client has gone: a request left in the pipe while the
            // program was stopped is not done late.
            reply[0] = 0;
         }
         else {
            tprof__answer(request, got, reply, (int)sizeof(reply));
         }

         if (reply[0] != 0) {
            DWORD wrote = 0;
            if (WriteFile(pipe, reply, (DWORD)strlen(reply), &wrote, 0)) {
               FlushFileBuffers(pipe);
            }
         }
      }
      DisconnectNamedPipe(pipe);
   }
}

#endif // TPROF__REMOTE

int tprof_init(int argc, char** argv) {
   const char* path = 0;

   for (int i = 1; i < argc; i += 1) {
      if (strcmp(argv[i], "-profile") == 0) {
         path = "tprof_capture.spall";
      }
      else if (strncmp(argv[i], "-profile:", 9) == 0) {
         path = argv[i][9] != 0 ? argv[i] + 9 : "tprof_capture.spall";
      }
   }

   if (path == 0) {
      const char* env = getenv("TPROF_CAPTURE");
      if (env != 0 && env[0] != 0) {
         path = env;
      }
   }

#if TPROF__REMOTE
   static volatile long listening = 0;
   if (TPROF__CAS(&listening, 0, 1)) {
      HANDLE thread = CreateThread(0, 64 * 1024, tprof__listen, 0, 0, 0);
      if (thread != 0) {
         CloseHandle(thread);
      }
   }
#endif

   return path != 0 ? tprof_begin_capture(path) : 0;
}

#ifdef __cplusplus
}
#endif

#if defined(_MSC_VER)
#pragma warning(pop)
#endif

#endif // TPROF_IMPL
