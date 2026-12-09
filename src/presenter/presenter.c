////////////////////////////////
//~ bgz: the presenter's window
//
// A second window for whoever presents, on the screen only they see, while
// the main window shows the audience the slide and nothing else:
//
//    +--------------------------------+------------------+
//    |                                |  Next            |
//    |   the slide showing            |  +------------+  |
//    |                                |  | the slide  |  |
//    |                                |  | after it   |  |
//    +--------------------------------+  +------------+  |
//    |  the slide's notes             |  [Previous][Next]|
//    |  (@note lines)                 |  Slide 3 of 12   |
//    |                                |  04:31           |
//    |                                |  [Pause] [Reset] |
//    +--------------------------------+------------------+
//    |  [1] [2] [3] [4] ...  every slide, small          |
//    +---------------------------------------------------+
//
// V, while presenting, opens it and closes it. Closing the window itself
// closes it too, and it goes when the presentation ends. The clock counts
// from when it was opened.
//
// The show can be run from it. Its keys are the presentation's: every key
// pressed in it is handed to the main window, and so is its wheel. Its mouse
// is its own: a click on a link of the slide showing opens it (App_OpenLink),
// on the next slide or on Next goes on, on Previous back - a step at a time
// on a slide with steps (@step), which "Next" shows as the next press will,
// and the count says how many are in -
// on a small slide along the bottom to that slide, and on the clock or the
// two buttons under it stops the clock, starts it again, or sets it to 00:00.
//
// It is built with the UI layer, as the main window's screens are, with a
// UI_State of its own (Presenter_Window's ui_state) and its own events:
// Presenter_Draw builds it, lays it out and draws it, in its own frame after the
// main window's. What a click asks for is a state op, run at the start of the
// next frame: a slide gone to (App_GoToSlide) fades as the others do.
//
// Whether it is open is app state (presenter.open), set by ops
// (App_TogglePresenter, App_ClosePresenter). The window itself is main.c's,
// which opens and closes it to match, between frames.

// When the window's last UI build began, for its animations. 0: none yet.
PRIVATE U64 _presenter_ui_last_frame_us;

// The links of the slide showing, as it was last drawn here, and which
// slide that was: boxes over them open them (_Presenter_Build).
PRIVATE View_Link _presenter_links[VIEW_MAX_LINKS];
PRIVATE U64       _presenter_link_count;
PRIVATE U64       _presenter_links_slide_idx;

void
Presenter_OpenWindow(Presenter_Window* window) {
   if (window->ui_state == 0) {
      window->ui_state = UI_StateAlloc();
   }
   window->os_window = Core_WM_WindowOpen(R2F32P(0, 0, 1100, 620), WM_WindowFlag_UseDefaultPosition, Str8Lit("Slideshow - presenter"));
   window->eqp = Core_R_WindowEquip(window->os_window);
   _presenter_ui_last_frame_us = 0;
   // Filled in before it is shown, so that the repaint showing it asks for
   // draws it too.
   Core_WM_WindowFirstPaint(window->os_window);
}

void
Presenter_CloseWindow(Presenter_Window* window) {
   Core_R_WindowUnequip(window->os_window, window->eqp);
   Core_WM_WindowClose(window->os_window);
   MemoryZeroStruct(&window->os_window);
   MemoryZeroStruct(&window->eqp);
}

void
Presenter_Input(const App_State* app_state, WM_EventList* events, const Presenter_Window* window) {
   if (window->os_window.u64[0] == 0) {
      return;
   }

   WM_Event* next_event = 0;
   for (WM_Event* event = events->first; event != 0; event = next_event) {
      next_event = event->next;
      if (event->window.u64[0] != window->os_window.u64[0]) {
         continue;
      }

      B32 is_mouse_button = (event->key == WM_Key_LeftMouseButton || event->key == WM_Key_MiddleMouseButton ||
                             event->key == WM_Key_RightMouseButton);
      B32 is_mouse = (event->kind == WM_EventKind_MouseMove ||
                      ((event->kind == WM_EventKind_Press || event->kind == WM_EventKind_Release) && is_mouse_button));
      if (event->kind == WM_EventKind_WindowClose) {
         // Only this window: the program goes on.
         StateOp_App_ClosePresenter(app_state->op_list);
         Core_WM_EatEvent(events, event);
      } else if (event->kind == WM_EventKind_Press && !is_mouse_button) {
         // A key: as if pressed in the main window.
         event->window = FR_MainWindow()->os_window;
      } else if (event->kind == WM_EventKind_Scroll) {
         // The wheel: left for the presentation, which turns the slides by
         // it whichever window it was over.
      } else if (is_mouse) {
         // Left for this window's UI (Presenter_Draw), which asks for its own
         // window's events only. Nothing of the main window's reads another
         // window's mouse.
      } else {
         Core_WM_EatEvent(events, event);
      }
   }
}

//- bgz: state ops: the clock

// The clock stopped, or let run on from where it stopped: the time it stood
// still is not counted.
void
Presenter_ToggleClock(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   U64 now_us = NowTimeUS();
   if (app_state->presenter.paused_us != 0) {
      app_state->presenter.started_us += now_us - app_state->presenter.paused_us;
      app_state->presenter.paused_us = 0;
   } else {
      app_state->presenter.paused_us = now_us;
   }
}
STATE_OP_NO_PARAMS(Presenter_ToggleClock)

// To 00:00, running or stopped as it was.
void
Presenter_ResetClock(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   U64 now_us = NowTimeUS();
   app_state->presenter.started_us = now_us;
   if (app_state->presenter.paused_us != 0) {
      app_state->presenter.paused_us = now_us;
   }
}
STATE_OP_NO_PARAMS(Presenter_ResetClock)

#include "presenter_view.c"
