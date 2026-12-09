#pragma once

////////////////////////////////
//~ bgz: file_copy
//
// Files copied into the deck's folder, in the background. What it is and how
// it works is at the top of file_copy.c; here is what the rest of the program
// calls.

typedef struct App_State App_State;

// One file on its way, in app_state->file_copy's list. Its fields are file_copy.c's
// own.
typedef struct FileCopy_Job FileCopy_Job;

// In App_State.
typedef struct FileCopy_State FileCopy_State;
struct FileCopy_State {
   FileCopy_Job* first;       // the copies under way
   B32       quit_warned; // told once that closing now loses one
};

B32  FileCopy_IsCopyingTo(const App_State* app_state, String8 dst);
void FileCopy_Start(App_State* app_state, String8 src, String8 dst);
B32  FileCopy_IsBusy(const App_State* app_state);
void FileCopy_Update(App_State* app_state);
void FileCopy_CancelAll(App_State* app_state);
