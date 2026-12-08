#pragma once

////////////////////////////////
//~ bgz: vim
//
// The edit screen's keys in the text, as the editor project's vim has them
// (src\vim there): not all of vim, the keys that are used. The keys are
// listed at the top of vim.c.
//
// Three modes. Command: the keys move the cursor and act on the text, and
// nothing is typed. Insert: the editor's own keys and typing (editor.h).
// Visual: the keys move the cursor, and what is between it and where it was
// when the mode began is selected.

typedef enum Vim_Mode {
   Vim_Mode_Command, // 0: what a deck opens in
   Vim_Mode_Insert,
   Vim_Mode_Visual,
} Vim_Mode;

// The longest text / looks for, in bytes.
#define VIM_FIND_MAX 128

// In App_State. Changed by ops only.
typedef struct Vim_State Vim_State;
struct Vim_State {
   Vim_Mode mode;

   // Visual: whole lines are selected (V), not what is between the mark and
   // the cursor (v).
   B32 selects_lines;

   // The start of a command of more than one key, as typed so far: d, y, g.
   U8  pending[8];
   U64 pending_size;

   // /: what is typed after it so far, and where the cursor was when it was
   // pressed, for Esc to go back to. The cursor is on the first match as it
   // is typed.
   B32 finding;
   U8  find_typed[VIM_FIND_MAX];
   U64 find_typed_size;
   U64 find_from;

   // What the last / looked for, for n and N.
   U8  last_find[VIM_FIND_MAX];
   U64 last_find_size;
};

// The mode's name, for the status line, and the tag of the colour it is
// shown in: one of the theme's (FR_BeginUIBuild, frame.c).
String8 Vim_ModeName(const App_State* app_state);
String8 Vim_ModeTag(const App_State* app_state);

// Esc has something of vim's to leave: insert or visual mode, the start of
// a command, or a / being typed. Then Esc is vim's (Vim_Escape) and nothing
// else's.
B32 Vim_WantsEsc(const App_State* app_state);

// A / being typed: the line to show in the status line ("/words"), on arena.
// Empty when there is none.
String8 Vim_FindLine(Arena* arena, const App_State* app_state);

// For ops only.
//
// Vim_EditorOpened: a deck's text was opened. It starts in command mode.
// Vim_StartTyping: something was put in the text to be typed into or over -
// a click on the preview's slide, a line from the Format panel. Insert mode.
// Vim_AfterTextMouse: the mouse put the cursor in the text, or dragged it.
// A drag in command mode is visual mode, a click in visual mode leaves it.
void Vim_EditorOpened(App_State* app_state);
void Vim_StartTyping(App_State* app_state);
void Vim_AfterTextMouse(App_State* app_state);

// The keys and typing in the text: what is left of the frame's events after
// the edit screen's own keys. Vim's keys first, by the mode, and the rest
// are the editor's. Nothing is changed here: each key pushes an op of
// vim.c's - typing, taking out, moving the cursor, undo, or a command of
// vim's - and the events it takes are eaten. box: the text's, for the rows
// it is wrapped into. escaped: Vim_Escape was pushed this frame, before
// this, so the keys after it are read in command mode.
void Vim_Input(const App_State* app_state, StateOp_List* ops, Editor_Box box, B32 escaped);

////////////////////////////////
//~ bgz: state ops (vim.c)
//
// Every way vim changes app state: Esc said here, the rest above their
// functions in vim.c.

// Esc: insert and visual mode back to command mode, and the start of a
// command dropped. A / being typed is given up, the cursor back where it was.
void StateOp_Vim_Escape(StateOp_List* ops);

typedef enum Vim_InsertKind {
   Vim_InsertKind_Typed,   // text, typed: joins the typing before it, to undo
   Vim_InsertKind_Pasted,  // text, from the clipboard: a step of its own
   Vim_InsertKind_Newline, // Return (Editor_Newline)
   Vim_InsertKind_Indent,  // Tab (Editor_Indent)
   Vim_InsertKind_Outdent, // Shift+Tab
} Vim_InsertKind;
typedef struct Vim_InsertTextOpParams Vim_InsertTextOpParams;
struct Vim_InsertTextOpParams {
   Vim_InsertKind kind;
   String8        text; // typed and pasted: on the queue's arena
};
Vim_InsertTextOpParams* StateOp_Vim_InsertText(StateOp_List* ops);

typedef struct Vim_DeleteTextOpParams Vim_DeleteTextOpParams;
struct Vim_DeleteTextOpParams {
   Editor_Move move;           // a character or a word, either way
   B32         selection_only; // Ctrl+X: what is selected, and nothing with nothing selected
};
Vim_DeleteTextOpParams* StateOp_Vim_DeleteText(StateOp_List* ops);

// Vim's moves, as the keys at the top of this file have them. None: the
// editor's own, editor_move.
typedef enum Vim_Motion {
   Vim_Motion_None,
   Vim_Motion_CharLeft,  // h: within the line
   Vim_Motion_CharRight, // l
   Vim_Motion_Lines,     // j k: count lines, down or up
   Vim_Motion_WordNext,  // w: count words on
   Vim_Motion_WordPrev,  // b
   Vim_Motion_LineStart, // 0
   Vim_Motion_LineLast,  // End: the line's last character - in visual mode, its end
   Vim_Motion_FirstLine, // gg
   Vim_Motion_LastLine,  // G
} Vim_Motion;
typedef struct Vim_MoveCursorOpParams Vim_MoveCursorOpParams;
struct Vim_MoveCursorOpParams {
   Vim_Motion  motion;
   S64         count;
   Editor_Move editor_move;  // with Vim_Motion_None
   B32         is_selecting; // with Vim_Motion_None: Shift, the mark left where it is
   Editor_Box  box;          // with Vim_Motion_None: for the rows the text is wrapped into
};
Vim_MoveCursorOpParams* StateOp_Vim_MoveCursor(StateOp_List* ops);

typedef struct Vim_UndoOpParams Vim_UndoOpParams;
struct Vim_UndoOpParams {
   B32 is_redo;
};
Vim_UndoOpParams* StateOp_Vim_Undo(StateOp_List* ops);

typedef enum Vim_CommandKind {
   Vim_CommandKind_Visual,          // v
   Vim_CommandKind_VisualLines,     // V
   Vim_CommandKind_LeaveVisual,     // v in visual mode
   Vim_CommandKind_InsertHere,      // i
   Vim_CommandKind_InsertAfter,     // a
   Vim_CommandKind_InsertLineEnd,   // A
   Vim_CommandKind_OpenLine,        // o
   Vim_CommandKind_CutSelection,    // d x, in visual mode
   Vim_CommandKind_ChangeSelection, // c, in visual mode
   Vim_CommandKind_CopySelection,   // y, in visual mode
   Vim_CommandKind_DeleteChar,      // x
   Vim_CommandKind_CutToLineEnd,    // D
   Vim_CommandKind_CopyToLineEnd,   // Y
   Vim_CommandKind_Paste,           // p
   Vim_CommandKind_PasteInLine,     // P
} Vim_CommandKind;
typedef struct Vim_CommandOpParams Vim_CommandOpParams;
struct Vim_CommandOpParams {
   Vim_CommandKind kind;
};
Vim_CommandOpParams* StateOp_Vim_Command(StateOp_List* ops);

typedef struct Vim_TypeCommandOpParams Vim_TypeCommandOpParams;
struct Vim_TypeCommandOpParams {
   U32 character; // 0: the start of a command typed so far is dropped
};
Vim_TypeCommandOpParams* StateOp_Vim_TypeCommand(StateOp_List* ops);

typedef struct Vim_FindNextOpParams Vim_FindNextOpParams;
struct Vim_FindNextOpParams {
   B32 backward; // N
};
Vim_FindNextOpParams* StateOp_Vim_FindNext(StateOp_List* ops);

typedef enum Vim_FindKeyKind {
   Vim_FindKeyKind_Open,   // /: begins, with nothing typed
   Vim_FindKeyKind_Type,   // text, after what is typed
   Vim_FindKeyKind_Erase,  // Backspace: the last character - with none, given up
   Vim_FindKeyKind_Accept, // Return: done, the cursor where it is
} Vim_FindKeyKind;
typedef struct Vim_FindKeyOpParams Vim_FindKeyOpParams;
struct Vim_FindKeyOpParams {
   Vim_FindKeyKind kind;
   String8         text; // Type: on the queue's arena
};
Vim_FindKeyOpParams* StateOp_Vim_FindKey(StateOp_List* ops);
