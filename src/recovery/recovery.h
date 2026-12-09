#pragma once

////////////////////////////////
//~ bgz: recovery
//
// The deck's unsaved text, kept on disk so a crash does not lose it, and put
// back at the next start. How, and what a copy is, is at the top of
// recovery.c.

typedef struct App_State App_State;

// At startup, after the last deck is opened and before the first frame:
// pushes Recovery_RestoreCopy for the copy a crash left behind, if there is
// one, and sets aside any others.
void Recovery_RestoreAtStartup(StateOp_List* ops);

// Once a frame: writes a copy of the deck's text while it has unsaved
// changes, and deletes it once it has none. Reads app state only.
void Recovery_FrameStep(const App_State* app_state);

// Deletes this run's copy. Only a quit gets here, so a crash leaves it.
void Recovery_Shutdown(void);

// Puts the text of a copy a crash left behind back into its deck, as unsaved
// text one undo step from what the file holds. Pushed only by
// Recovery_RestoreAtStartup. copy_path must last until the op has run: a
// copy on ops->arena does.
typedef struct Recovery_RestoreCopyOpParams Recovery_RestoreCopyOpParams;
struct Recovery_RestoreCopyOpParams {
   String8 copy_path; // the copy's file, under the name it was claimed with
};
Recovery_RestoreCopyOpParams* StateOp_Recovery_RestoreCopy(StateOp_List* ops);
