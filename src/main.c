////////////////////////////////
//~ bgz: slideshow
//
// The program's one unit: bgz's headers, then each layer's header, then each
// layer's .c. bgz itself is not compiled here - it is bgz.dll
// (src\bgz\build.bat), linked through bin\bgz.lib.
//
//    bin\slideshow.exe            opens the deck that was open last. The
//                                 first time, the open screen, to pick one
//    bin\slideshow.exe <folder>   shows the images in that folder - or its
//                                 slides.md, if it has one
//    bin\slideshow.exe <image>    shows the images in that image's folder,
//                                 starting at it
//    bin\slideshow.exe <file>     opens a text file that describes slides (.md
//                                 or .txt - the format is in deck\deck.h) for
//                                 editing, beside a preview. The file need
//                                 not exist yet
//
// Nothing has to be given: Ctrl+O is the open screen (open\open.c), where a
// deck is picked or a new one started.
//
// Keys are in present\present.c (presenting), edit_screen\edit_screen.c and
// editor\editor.c (editing).

#define _CRT_SECURE_NO_WARNINGS

// 1 for bin\slideshow_tests.exe (build tests): test\tests.c in place of the
// frame and the entry point below.
#ifndef BUILD_TESTS
# define BUILD_TESTS 0
#endif

#include "build_config.h"

// bgz lib
#include "bgz_inc.h"

// The UI library - the editor project's own (src\editor\ui there), copied in
// as app code and built on bgz's draw and font cache.
#include "ui/ui_inc.h"

////////////////////////////////
//~ bgz: headers / public types

#include "state_ops/state_ops.h"
#include "ui_build/ui_build.h"
#include "image/image.h"
#include "audio/audio.h"
#include "audio/audio_device.h"
#include "video/video.h"
#include "video/video_decoder.h"
#include "text/text.h"
#include "deck/deck.h"
#include "view/view.h"
#include "editor/editor.h"
#include "caret/caret.h"
#include "complete/complete.h"
#include "file_copy/file_copy.h"
#include "edit_screen/edit_screen.h"
#include "text_style/text_style.h"
#include "open/open.h"
#include "place/place.h"
#include "present/present.h"
#include "presenter/presenter.h"
#include "recovery/recovery.h"
#include "slide_video/slide_video.h"
#include "vim/vim.h"
#include "app.h" // after the layers' headers: it holds their types
#include "frame.h"

////////////////////////////////
//~ bgz: layers
//
// Every layer, alphabetically - the UI library among them. A layer uses
// another only through its header, so the order never matters. A layer in
// more than one .c includes the others from its own (audio.c, video.c). A new
// layer: a folder, its .c here, and its .h above if other layers call it.
// app.c, the state ops that are no layer's, is first.

#include "app.c"
#include "audio/audio.c"
#include "caret/caret.c"
#include "complete/complete.c"
#include "file_copy/file_copy.c"
#include "deck/deck.c"
#include "edit_screen/edit_screen.c"
#include "editor/editor.c"
#include "image/image.c"
#include "text_style/text_style.c"
#include "open/open.c"
#include "place/place.c"
#include "present/present.c"
#include "presenter/presenter.c"
#include "recovery/recovery.c"
#include "slide_video/slide_video.c"
#include "state_ops/state_ops.c"
#include "text/text.c"

// The UI times its passes with raddebugger's ProfScope. With no profiler
// built in - the slideshow has none - that is DeferLoop((0), ProfEnd()), and
// the (0) is an unused value. The editor builds with Spall, so it never sees
// this. Only that warning, and only for the UI.
#if defined(__clang__)
# pragma clang diagnostic push
# pragma clang diagnostic ignored "-Wunused-value"
#endif
#include "ui/ui_inc.c"
#if defined(__clang__)
# pragma clang diagnostic pop
#endif
#include "ui_build/ui_build.c"

#include "video/video.c"
#include "view/view.c"
#include "vim/vim.c"

// The top: both screens' frame, which uses all of the above.
#include "frame.c"

// What main returns: 0 unless the tests failed.
PRIVATE S32 _main_exit_code = 0;

#if !BUILD_TESTS

////////////////////////////////
//~ bgz: one frame
//
// The main loop's frame, also run by Windows while the window is being
// resized. A drag of the window's edge runs Windows' own message loop, which
// does not return to ours until the drag ends - so without this the window
// shows a stale, stretched frame the whole time. raddebugger's window manager
// calls update() on every WM_SIZE and WM_PAINT instead, and update() calls
// frame() - which bgz.dll hands on to _Main_RepaintFrame (see
// CoreMainThreadEntry in src\bgz\bgz\base\base_entry_point.h).

// What _Main_RepaintFrame draws: it is called by bgz with no arguments. 0
// until the window is ready to be drawn into.
PRIVATE App_State* _repaint_app_state = 0;

// Set while a frame is being drawn, so a repaint asked for from inside one
// does nothing - see _Main_RepaintFrame.
PRIVATE B32 _frame_running = 0;

// The actual windows that app state only says there should be, made to
// match it by the main loop between frames: the presenter's window
// (presenter.open), and the main window's fullscreen as it was last set.
PRIVATE Presenter_Window _presenter_window;
PRIVATE B32              _fullscreen_set;

// The main window, open from the start to the end: the OS window, its
// renderer handle and its UI state. Not app state, as the presenter's is not.
PRIVATE FR_Window _main_window;

PRIVATE void
_Main_RunFrame(App_State* app_state, WM_EventList* events) {
   _frame_running = 1;

   Core_R_BeginFrame();
   Core_R_WindowBeginFrame(_main_window.os_window, _main_window.eqp);

   FrameWork(app_state, &_main_window, events, &_presenter_window);

   Core_R_WindowEndFrame(_main_window.os_window, _main_window.eqp);

   // The presenter's window, if it is open: a frame of its own, with what
   // FrameWork left showing.
   if (_presenter_window.os_window.u64[0] != 0) {
      Core_R_WindowBeginFrame(_presenter_window.os_window, _presenter_window.eqp);
      Presenter_Draw(app_state, &_presenter_window);
      Core_R_WindowEndFrame(_presenter_window.os_window, _presenter_window.eqp);
   }
   Core_R_EndFrame();

   _frame_running = 0;
}

// A frame with no input, at the window's new size. Called from inside
// Core_WM_GetEvents, part way through gathering this frame's events onto the
// frame arena, so:
//
//  - Everything it puts on the frame arena is given back before it returns
//    (a temp, not ArenaClear), leaving the events gathered so far intact.
//  - It sees no events: it is handed an empty list. The main loop's is
//    still the last frame's at this point, which lived on the frame arena
//    the main loop has since cleared.
//
// Returns what raddebugger's frame() returns - whether to quit - which only
// raddebugger's own main loops read. Ours is below, so: never.
PRIVATE B32
_Main_RepaintFrame(void) {
   App_State* app_state = _repaint_app_state;

   if (app_state != 0 && !_frame_running) {
      // The swap chain takes no frame it was not waited for.
      Core_R_WaitForFrame(_main_window.eqp);

      Temp         temp = TempBegin(app_state->frame_arena);
      WM_EventList none = {0};
      _Main_RunFrame(app_state, &none);
      TempEnd(temp);
   }

   return 0;
}

////////////////////////////////
//~ bgz: entry point

PRIVATE void
_EntryPoint(CmdLine* cmdline) {
   SetThreadName(Str8Lit("MainThread"));

   App_State app_state = {0};
   app_state.frame_arena = ArenaAlloc();

   // The queue of state ops: what changes app_state, run by the frame
   // (_FR_UpdateAppState, frame.c).
   StateOp_List state_ops;
   StateOp_Init(&state_ops);
   app_state.op_list = &state_ops;

   // This frame's events, handed to the frame.
   WM_EventList events = {0};

   // The log, before anything that can have something to say. What is
   // logged before the first frame is written just ahead of it, and after
   // that each frame writes its own (FrameWork).
   app_state.log = LogAlloc();
   LogSelect(app_state.log);
   LogScopeBegin();
   FR_OpenLogFile();

   app_state.fonts = Text_OpenFonts();

   // The UI layer's state, selected for the rest of the run: there is only
   // the one. The icon font is found beside the program, not from the
   // folder it was started in.
   _main_window.ui_state = UI_StateAlloc();
   UI_SelectState(_main_window.ui_state);
   {
      Temp    scratch = ScratchBegin(0, 0);
      String8 icon_font_path = PushStr8F(scratch.arena, "%S\\..\\data\\fonts\\lucide.ttf", GetProcessInfo()->binary_path);
      app_state.ui_icon_font = FilePathExists(icon_font_path) ? Core_FNT_TagFromPath(icon_font_path) : Core_FNT_TagZero();
      ScratchEnd(scratch);
   }

   // What to show: the first thing on the command line that is not an
   // option - a folder, an image or a text deck. With nothing there, the
   // deck that was open last. And with no such deck - the first run - an
   // empty one, under the open screen.
   // Sound, before any deck: a deck's videos take a voice each as they open.
   Audio_Init();

   Open_LoadRecents(&app_state);
   if (cmdline->inputs.first != 0) {
      FR_OpenPath(&app_state, cmdline->inputs.first->string);
   } else if (app_state.open.recents.count != 0) {
      Temp    scratch = ScratchBegin(0, 0);
      String8 last = PushStr8Copy(scratch.arena, app_state.open.recents.v[0]); // opening it makes the list again
      FR_OpenPath(&app_state, last);
      ScratchEnd(scratch);
   } else {
      app_state.deck = Deck_OpenFolder(Str8Zero());
      StateOp_Open_Show(app_state.op_list); // run by the first frame
   }

   // Unsaved text a crash left behind, put back by the first frame.
   Recovery_RestoreAtStartup(app_state.op_list);

   // UseDefaultPosition: where Windows puts a new window - only the rect's
   // size is used.
   _main_window.os_window = Core_WM_WindowOpen(R2F32P(0, 0, 1280, 720), WM_WindowFlag_UseDefaultPosition, Str8Lit("Slideshow"));
   _main_window.eqp = Core_R_WindowEquip(_main_window.os_window);

   // The first frame, drawn and presented while the window is still hidden,
   // so it shows with its contents rather than blank. Without this, nothing
   // draws until the loop handles the WM_PAINT that showing it sends.
   {
      Temp temp = TempBegin(app_state.frame_arena);
      FR_WriteLogs(LogScopeEnd(app_state.frame_arena));
      TempEnd(temp);
   }

   _repaint_app_state = &app_state;
   _Main_RunFrame(&app_state, &events);

   Core_WM_WindowFirstPaint(_main_window.os_window);
   Core_WM_WindowFocus(_main_window.os_window);

   while (!app_state.quit) {
      Core_R_WaitForFrame(_main_window.eqp); // vsync

      events = Core_WM_GetEvents(app_state.frame_arena, 0);
      _Main_RunFrame(&app_state, &events);

      // The windows made to match what the frame's ops left in app state.
      //
      // Between frames, not from inside one: the change of size makes Windows
      // ask for a repaint before the call returns, and _Main_RepaintFrame
      // does nothing while a frame is running - the window would show the
      // frame drawn for its old size, stretched, until the next one.
      if (app_state.fullscreen != _fullscreen_set) {
         _fullscreen_set = app_state.fullscreen;
         Core_WM_WindowSetMaximized(_main_window.os_window, _fullscreen_set);
      }

      // Also between frames: a window is not opened or closed while one of
      // its frames is being drawn.
      B32 presenter_is_open = (_presenter_window.os_window.u64[0] != 0);
      if (app_state.presenter.open && !presenter_is_open) {
         Presenter_OpenWindow(&_presenter_window);
      } else if (!app_state.presenter.open && presenter_is_open) {
         Presenter_CloseWindow(&_presenter_window);
      }

      ArenaClear(app_state.frame_arena);
   }

   _repaint_app_state = 0;

   if (_presenter_window.os_window.u64[0] != 0) {
      Presenter_CloseWindow(&_presenter_window);
   }
   FileCopy_CancelAll(&app_state);
   Recovery_Shutdown();
   Audio_Shutdown();
   if (app_state.deck_watch != 0) {
      FileWatchClose(app_state.deck_watch);
   }
   FR_CloseLogFile();

   Core_R_Shutdown();
}

#else
# include "../test/tests.c"
#endif

int main(int argc, char** argv) {
   UnusedVariable(argc);
   UnusedVariable(argv);

#if !BUILD_TESTS
   // So the log reaches the console it was started from.
   ConsoleAttachToParent();
#endif

   CoreMainThreadEntry(_EntryPoint, _Main_RepaintFrame);
   return _main_exit_code;
}
