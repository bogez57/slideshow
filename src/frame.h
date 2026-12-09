#pragma once

////////////////////////////////
//~ bgz: frame
//
// One frame's work, for both screens: the presentation (present\present.c) and the edit
// screen (edit_screen\edit_screen.c). What the two share is declared here.

#define FR_FADE_SECONDS 0.25f
#define FR_PLAY_SECONDS 4.0f

// How long a notice stays up.
#define FR_NOTICE_SECONDS 4.0f

// The main window: made, kept and closed by main.c, as the presenter's is.
// Not app state: what the OS and the renderer hand back for it, and the UI
// layer's state for it.
typedef struct FR_Window FR_Window;
struct FR_Window {
   WM_Window os_window;
   R_Handle  eqp;
   UI_State* ui_state;
};

// Everything between the renderer's begin and end of a frame (main.c): this
// frame's input, then the screen that is up. It runs the queue of state ops
// (_FR_UpdateAppState). window, events and presenter_window are main.c's:
// the main window, this frame's events, the presenter's window.
void FrameWork(App_State* rw_app_state, const FR_Window* window, WM_EventList* events, const Presenter_Window* presenter_window);

// The main window and this frame's events, as main.c last handed them to
// FrameWork: for the layers' input and UI builds. A key or a click that is
// read is taken off the list.
const FR_Window* FR_MainWindow(void);
WM_EventList*    FR_Events(void);

// Opens the deck at path - a folder, an image or a text file - in place of
// the one that is open, and remembers it as the deck opened last. Refused,
// with a notice, when the open deck has unsaved changes, or when path has
// nothing to show and a deck is open: 0 then. It changes app state: called
// from ops (App_OpenPath, Open_NewDeck, Open_Resolve), and by main.c at the
// start - nothing else.
B32 FR_OpenPath(App_State* app_state, String8 path);

// path as a whole path, from the drive, with \ between its parts: one that
// is not whole already is taken from the folder the program was started in.
String8 FR_WholePath(Arena* arena, String8 path);

// The program's own folder for what it keeps from run to run - the log, the
// decks opened lately: local\ beside the program. Made if it is not there.
String8 FR_LocalFolder(Arena* arena);

// The log's file for this run, local\logs\slideshow_log.txt in the local
// folder (the run before's kept beside it as slideshow_log_previous.txt):
// started and ended (main.c).
void FR_OpenLogFile(void);
void FR_CloseLogFile(void);

// What a log scope gathered, to the log's file and the console: what went
// wrong marked !!!, warnings ???, the rest >>>.
void FR_WriteLogs(LogResult logs);


// Makes the deck again from the editor's text if that has changed, and reads
// the file again if something else has written it. Nothing for a folder of
// images. It changes app state: _FR_UpdateAppState calls it after the ops,
// and an op that needs the deck of the text as it has left it - nothing else.
void FR_SyncDeck(App_State* app_state);

// The notice (App_Notice), if one is up now, else an empty string.
String8 FR_CurrentNotice(const App_State* app_state);
