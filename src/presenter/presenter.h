#pragma once

////////////////////////////////
//~ bgz: presenter
//
// The presenter's window.
// What it is and how it works is at the top of presenter.c; here is what the
// rest of the program calls.

typedef struct App_State App_State;

// In App_State. Changed by ops only. open says there should be the window:
// the window itself is main.c's, which opens and closes it to match, between
// frames.
typedef struct Presenter_State Presenter_State;
struct Presenter_State {
   B32 open;
   U64 started_us; // what its clock counts from
   U64 paused_us;  // when its clock was stopped. 0: it runs
};

// The actual window, main.c's: app state only says whether there should be
// one (presenter.open), and main.c opens and closes this to match, between
// frames. os_window zero: not open.
typedef struct Presenter_Window Presenter_Window;
struct Presenter_Window {
   WM_Window os_window;
   R_Handle  eqp;

   // Its UI layer, a UI_State of its own: built in Presenter_Draw, after the
   // main window's frame, with its own events. Made the first time it opens,
   // and kept when it closes.
   UI_State* ui_state;
};

// Opens it and shows it, drawn, and closes it. Between frames only (main.c).
void Presenter_OpenWindow(Presenter_Window* window);
void Presenter_CloseWindow(Presenter_Window* window);

// Takes the window's events off this frame's (events, which only FrameWork
// can give): its close, and its keys, which become the main window's so that
// either window drives the slides. Its mouse is left for its own UI
// (Presenter_Draw). Nothing when it is not open.
void Presenter_Input(const App_State* app_state, WM_EventList* events, const Presenter_Window* window);

// Builds the window's UI, with its own UI_State, and draws it. Inside its own
// Core_R_WindowBeginFrame and Core_R_WindowEndFrame, after FrameWork.
void Presenter_Draw(const App_State* app_state, const Presenter_Window* window);

//- bgz: state ops, pushed with StateOp_<Name>(ops): the clock
//
// Each is said above its function in presenter.c.
void StateOp_Presenter_ToggleClock(StateOp_List* ops);
void StateOp_Presenter_ResetClock(StateOp_List* ops);
