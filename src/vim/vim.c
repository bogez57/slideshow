////////////////////////////////
//~ bgz: vim
//
// The keys, as the editor project has them. A count before a key (3j) is
// not one of them: Shift and Ctrl with a key are the larger steps.
//
//    command and visual mode
//    h l              a character left and right, within the line (the
//                     arrows too)
//    j k              a line down and up. Shift: 10. Ctrl: 45 (Page Down
//                     and Page Up too)
//    w b              a word on and back, within the line. Shift: 5. Ctrl: 20
//    0                the line's start (Home too). End: its last character
//    gg  G            the first line, and the last
//    v  V             visual mode, and visual mode by whole lines. v again
//                     leaves it
//    i  a  A  o       insert mode: at the cursor, after it, at the line's
//                     end, on a new line under this one
//    Esc              back to command mode
//    /                find: type what to look for, and the cursor is on the
//                     first of it after where it was, the slide too. Return
//                     keeps it there, Esc goes back. Lower case finds either
//                     case; a capital letter makes it exact
//    n  N             the next one, and the one before. Past the end it goes
//                     on from the top
//
//    command mode
//    x                takes out the character under the cursor
//    D  Y             cuts and copies from the cursor to the line's end
//    dd dj dk         cuts the line, and with it the one under or over
//    yy yj yk         copies them
//    p                pastes: whole lines on a new line under this one, anything
//                     else after the cursor
//    P                pastes into the line at the cursor, whatever was copied
//
//    visual mode
//    d x              cuts what is selected
//    c                cuts it, and insert mode
//    y                copies it
//
// What is cut or copied is on the system's clipboard. Whole lines there end
// with a \n, which is how p knows them.
//
// In command mode the cursor is on a character, drawn as a block over it:
// never past a line's last one, but at the start of a line with nothing in
// it. In insert and visual mode it is between characters, as the editor has
// it. What is selected in visual mode is the editor's own selection, mark to
// cursor, so nothing is selected until the cursor moves.
//
// Keys with Ctrl that are not vim's stay the editor's in every mode: undo
// and redo, select all, copy, cut and paste.

#define _VIM_LINES_SHIFT 10
#define _VIM_LINES_CTRL  45
#define _VIM_WORDS_SHIFT 5
#define _VIM_WORDS_CTRL  20

////////////////////////////////
//~ bgz: positions

// The line's last character, where the command mode's cursor stops: the
// line's start, for a line with nothing in it.
PRIVATE U64
_Vim_LineLastChar(Editor_Editor* editor, U64 pos) {
   U64 line_start = Editor_LineStart(editor, pos);
   U64 line_end = Editor_LineEnd(editor, pos);
   U64 result = line_start;
   if (line_end > line_start) {
      result = Editor_PrevChar(editor, line_end);
   }
   return result;
}

// What words are made of, what is between them, and everything else, which
// is a word of its own: in "a->b", w stops at -> and then at b.
typedef enum _Vim_CharClass {
   _Vim_CharClass_Space,
   _Vim_CharClass_Word,
   _Vim_CharClass_Other,
} _Vim_CharClass;

PRIVATE _Vim_CharClass
_Vim_CharClassFromByte(U8 c) {
   _Vim_CharClass result = _Vim_CharClass_Other;
   if (c == ' ' || c == '\n') {
      result = _Vim_CharClass_Space;
   } else if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c >= 0x80) {
      result = _Vim_CharClass_Word;
   }
   return result;
}

// The start of the next word in pos's line. With none, the line's last
// character.
PRIVATE U64
_Vim_NextWordStart(Editor_Editor* editor, U64 pos) {
   U64 line_end = Editor_LineEnd(editor, pos);
   U64 scan = pos;

   if (scan < line_end) {
      _Vim_CharClass start_class = _Vim_CharClassFromByte(editor->text[scan]);
      if (start_class != _Vim_CharClass_Space) {
         while (scan < line_end && _Vim_CharClassFromByte(editor->text[scan]) == start_class) scan += 1;
      }
   }
   while (scan < line_end && _Vim_CharClassFromByte(editor->text[scan]) == _Vim_CharClass_Space) scan += 1;

   if (scan >= line_end) {
      scan = _Vim_LineLastChar(editor, pos);
   }
   return scan;
}

// The start of the word before pos in its line - the word pos is in, from
// anywhere but its first letter. With none, the line's start.
PRIVATE U64
_Vim_PrevWordStart(Editor_Editor* editor, U64 pos) {
   U64 line_start = Editor_LineStart(editor, pos);
   U64 scan = pos;

   while (scan > line_start && _Vim_CharClassFromByte(editor->text[scan - 1]) == _Vim_CharClass_Space) scan -= 1;
   if (scan > line_start) {
      _Vim_CharClass class_here = _Vim_CharClassFromByte(editor->text[scan - 1]);
      while (scan > line_start && _Vim_CharClassFromByte(editor->text[scan - 1]) == class_here) scan -= 1;
   }
   return scan;
}

// Whether needle is in text at pos. ignore_case: its capitals are found as
// lower case letters (needle then has none).
PRIVATE B32
_Vim_MatchesAt(String8 text, U64 pos, String8 needle, B32 ignore_case) {
   B32 result = (needle.size != 0 && pos + needle.size <= text.size);
   for (U64 i = 0; i < needle.size && result; i += 1) {
      U8 c = text.str[pos + i];
      if (ignore_case && c >= 'A' && c <= 'Z') {
         c += 'a' - 'A';
      }
      result = (c == needle.str[i]);
   }
   return result;
}

// The first place needle is at from from on - backward: from from back - and
// past the text's end round from its start. A capital in needle makes it
// exact, as the editor project's find has it. -1: nowhere. wrapped_out: it
// was found only by going round.
PRIVATE S64
_Vim_Find(Editor_Editor* editor, String8 needle, S64 from, B32 backward, B32* wrapped_out) {
   String8 text = Editor_Text(editor);
   S64     result = -1;
   *wrapped_out = 0;
   if (needle.size == 0 || needle.size > text.size) {
      return result;
   }

   B32 ignore_case = 1;
   for (U64 i = 0; i < needle.size; i += 1) {
      ignore_case &= !(needle.str[i] >= 'A' && needle.str[i] <= 'Z');
   }

   S64 last = (S64)(text.size - needle.size);
   if (!backward) {
      S64 start = Clamp(0, from, last + 1);
      for (S64 pos = start; pos <= last && result < 0; pos += 1) {
         if (_Vim_MatchesAt(text, (U64)pos, needle, ignore_case)) result = pos;
      }
      for (S64 pos = 0; pos < start && result < 0; pos += 1) {
         if (_Vim_MatchesAt(text, (U64)pos, needle, ignore_case)) {
            result = pos;
            *wrapped_out = 1;
         }
      }
   } else {
      S64 start = Clamp(-1, from, last);
      for (S64 pos = start; pos >= 0 && result < 0; pos -= 1) {
         if (_Vim_MatchesAt(text, (U64)pos, needle, ignore_case)) result = pos;
      }
      for (S64 pos = last; pos > start && result < 0; pos -= 1) {
         if (_Vim_MatchesAt(text, (U64)pos, needle, ignore_case)) {
            result = pos;
            *wrapped_out = 1;
         }
      }
   }
   return result;
}

// How many characters there are from the line's start to pos.
PRIVATE U64
_Vim_Column(Editor_Editor* editor, U64 pos) {
   U64 result = 0;
   for (U64 at = Editor_LineStart(editor, pos); at < pos; at = Editor_NextChar(editor, at)) {
      result += 1;
   }
   return result;
}

////////////////////////////////
//~ bgz: the mode and the cursor

// The mode, and how the editor shows it: a block for the cursor in command
// mode, whole lines selected in visual mode by lines.
PRIVATE void
_Vim_SetMode(App_State* app_state, Vim_Mode mode, B32 selects_lines) {
   Vim_State* vim = &app_state->vim;
   vim->mode = mode;
   vim->selects_lines = (mode == Vim_Mode_Visual && selects_lines);
   vim->pending_size = 0;

   Editor_Editor* editor = app_state->editor;
   if (editor != 0) {
      editor->block_cursor = (mode == Vim_Mode_Command);
      editor->selects_lines = vim->selects_lines;
      editor->last_input_us = NowTimeUS();
   }
}

// The cursor to pos. The mark comes along, unless in visual mode, where it
// is the other end of what is selected.
PRIVATE void
_Vim_MoveTo(App_State* app_state, U64 pos) {
   Editor_Editor* editor = app_state->editor;
   U64            mark = editor->mark;
   Editor_SetCursor(editor, pos);
   if (app_state->vim.mode == Vim_Mode_Visual) {
      editor->mark = Min(mark, editor->size);
   }
}

// Command mode's cursor, back onto a character if it is past its line's
// last one. Nothing while something is selected.
PRIVATE void
_Vim_KeepOnChar(App_State* app_state) {
   Editor_Editor* editor = app_state->editor;
   if (app_state->vim.mode == Vim_Mode_Command && editor->cursor == editor->mark) {
      U64 last = _Vim_LineLastChar(editor, editor->cursor);
      if (editor->cursor > last) {
         S64 want_column = editor->want_column;
         Editor_SetCursor(editor, last);
         editor->want_column = want_column;
      }
   }
}

// Down by line_delta lines, or up, keeping to the column the cursor was in
// before the first such move - through lines too short to have it.
PRIVATE void
_Vim_MoveLines(App_State* app_state, S64 line_delta) {
   Editor_Editor* editor = app_state->editor;
   if (editor->want_column < 0) {
      editor->want_column = (S64)_Vim_Column(editor, editor->cursor);
   }
   S64 want_column = editor->want_column;

   U64 line_start = Editor_LineStart(editor, editor->cursor);
   for (S64 i = 0; i < line_delta; i += 1) {
      U64 line_end = Editor_LineEnd(editor, line_start);
      if (line_end >= editor->size) break;
      line_start = line_end + 1;
   }
   for (S64 i = 0; i > line_delta; i -= 1) {
      if (line_start == 0) break;
      line_start = Editor_LineStart(editor, line_start - 1);
   }

   // Visual mode's cursor may be past the last character, at the line's end.
   U64 stop = (app_state->vim.mode == Vim_Mode_Visual) ? Editor_LineEnd(editor, line_start) : _Vim_LineLastChar(editor, line_start);
   U64 pos = line_start;
   for (S64 column = 0; column < want_column && pos < stop; column += 1) {
      pos = Editor_NextChar(editor, pos);
   }

   _Vim_MoveTo(app_state, pos);
   editor->want_column = want_column;
}

String8
Vim_ModeName(const App_State* app_state) {
   String8 result = Str8Lit("COMMAND");
   if (app_state->vim.mode == Vim_Mode_Insert) {
      result = Str8Lit("INSERT");
   } else if (app_state->vim.mode == Vim_Mode_Visual) {
      result = app_state->vim.selects_lines ? Str8Lit("VISUAL LINE") : Str8Lit("VISUAL");
   }
   return result;
}

String8
Vim_ModeTag(const App_State* app_state) {
   String8 result = Str8Lit("vim command");
   if (app_state->vim.mode == Vim_Mode_Insert) {
      result = Str8Lit("vim insert");
   } else if (app_state->vim.mode == Vim_Mode_Visual) {
      result = Str8Lit("vim visual");
   }
   return result;
}

B32
Vim_WantsEsc(const App_State* app_state) {
   const Vim_State* vim = &app_state->vim;
   B32 result = (app_state->editor != 0 && (vim->mode != Vim_Mode_Command || vim->pending_size != 0 || vim->finding));
   return result;
}

String8
Vim_FindLine(Arena* arena, const App_State* app_state) {
   String8 result = {0};
   if (app_state->editor != 0 && app_state->vim.finding) {
      result = PushStr8F(arena, "/%S", Str8((U8*)app_state->vim.find_typed, app_state->vim.find_typed_size));
   }
   return result;
}

void
Vim_EditorOpened(App_State* app_state) {
   app_state->vim.finding = 0;
   _Vim_SetMode(app_state, Vim_Mode_Command, 0);
}

void
Vim_StartTyping(App_State* app_state) {
   app_state->vim.finding = 0;
   if (app_state->vim.mode != Vim_Mode_Insert) {
      _Vim_SetMode(app_state, Vim_Mode_Insert, 0);
   }
}

void
Vim_AfterTextMouse(App_State* app_state) {
   Editor_Editor* editor = app_state->editor;
   // A / being typed is done with, the cursor where the mouse put it.
   app_state->vim.finding = 0;
   if (editor != 0) {
      B32 has_selection = (editor->cursor != editor->mark);
      if (app_state->vim.mode == Vim_Mode_Command && has_selection) {
         _Vim_SetMode(app_state, Vim_Mode_Visual, 0);
      } else if (app_state->vim.mode == Vim_Mode_Visual && !has_selection) {
         _Vim_SetMode(app_state, Vim_Mode_Command, 0);
      }
      _Vim_KeepOnChar(app_state);
   }
}

////////////////////////////////
//~ bgz: cut, copy and paste

// The text from start to end onto the clipboard - as whole lines, with a \n
// after it, which is how a paste knows them: so a line with nothing in it
// is still something to copy.
PRIVATE void
_Vim_CopyRange(App_State* app_state, U64 start, U64 end, B32 is_lines) {
   Editor_Editor* editor = app_state->editor;
   if (end > start || (end == start && is_lines)) {
      U64 size = end - start;
      U8* text = PushArrayNoZero(app_state->frame_arena, U8, size + 1);
      MemoryCopy(text, editor->text + start, size);
      if (is_lines) {
         text[size] = '\n';
         size += 1;
      }
      Core_WM_SetClipboardText(Str8(text, size));
   }
}

// dd, dj, dk and yy, yj, yk: the cursor's line, and with line_offset the one
// under it (+1) or over it (-1), copied - and with is_cut, taken out.
PRIVATE void
_Vim_Lines(App_State* app_state, S64 line_offset, B32 is_cut) {
   Editor_Editor* editor = app_state->editor;
   if (editor->size == 0) {
      return;
   }

   U64 start = Editor_LineStart(editor, editor->cursor);
   U64 end = Editor_LineEnd(editor, editor->cursor);
   // On the last line dj is dd, and on the first so is dk.
   if (line_offset > 0 && end < editor->size) {
      end = Editor_LineEnd(editor, end + 1);
   }
   if (line_offset < 0 && start > 0) {
      start = Editor_LineStart(editor, start - 1);
   }

   _Vim_CopyRange(app_state, start, end, 1);

   if (is_cut) {
      U64 cursor_after = start;
      if (end < editor->size) {
         // The \n after them too, so the lines go and are not left empty.
         end += 1;
      } else if (start > 0) {
         // The text's last lines have none after them: the one before goes.
         start -= 1;
         cursor_after = Editor_LineStart(editor, start);
      }
      Editor_ReplaceRange(editor, start, end, Str8Zero());
      Editor_SetCursor(editor, cursor_after);
   }
}

// D and Y: from the cursor to the end of its line.
PRIVATE void
_Vim_ToLineEnd(App_State* app_state, B32 is_cut) {
   Editor_Editor* editor = app_state->editor;
   U64            start = editor->cursor;
   U64            end = Editor_LineEnd(editor, start);
   if (start < end) {
      _Vim_CopyRange(app_state, start, end, 0);
      if (is_cut) {
         Editor_ReplaceRange(editor, start, end, Str8Zero());
         // Back onto what is now the line's last character.
         Editor_SetCursor(editor, _Vim_LineLastChar(editor, start));
      }
   }
}

// What is selected in visual mode, copied - and with is_cut, taken out.
// Whole lines are copied as dd copies them. Returns where the cursor goes.
PRIVATE U64
_Vim_Selection(App_State* app_state, B32 is_cut) {
   Editor_Editor* editor = app_state->editor;
   U64            start = Editor_SelectionMin(editor);
   U64            end = Editor_SelectionMax(editor);
   U64            result = start;

   if (editor->selects_lines) {
      // The selection has the \n after its last line, for taking the lines
      // out. The copy has the lines, and one \n after them.
      U64 last_line_end = Editor_LineEnd(editor, Max(editor->cursor, editor->mark));
      _Vim_CopyRange(app_state, start, last_line_end, 1);
      if (is_cut && end == last_line_end && start > 0) {
         // The text's last lines have none after them: the one before goes.
         start -= 1;
         result = Editor_LineStart(editor, start);
      }
   } else {
      _Vim_CopyRange(app_state, start, end, 0);
   }

   if (is_cut && end > start) {
      Editor_ReplaceRange(editor, start, end, Str8Zero());
   }
   return result;
}

// p and P. What the clipboard has that ends in a \n is whole lines, and p
// puts them on a new line under the cursor's; anything else goes in after
// the character the cursor is on. P (in_line) puts either into the line at
// the cursor, without the \n.
PRIVATE void
_Vim_Paste(App_State* app_state, B32 in_line) {
   Editor_Editor* editor = app_state->editor;
   String8        text = Editor_CleanText(app_state->frame_arena, Core_WM_GetClipboardText(app_state->frame_arena));

   if (in_line && text.size != 0 && text.str[text.size - 1] == '\n') {
      text.size -= 1;
   }
   if (text.size == 0) {
      return;
   }

   U64 line_end = Editor_LineEnd(editor, editor->cursor);
   B32 is_lines = (!in_line && text.str[text.size - 1] == '\n');
   if (is_lines) {
      U64 at = line_end;
      if (line_end < editor->size) {
         at = line_end + 1;
      } else {
         // The text's last line has no \n to go after: the one at the end
         // of what is pasted is put at its start instead.
         MemoryCopy(text.str + 1, text.str, text.size - 1);
         text.str[0] = '\n';
      }
      Editor_ReplaceRange(editor, at, at, text);
      Editor_SetCursor(editor, (at == line_end) ? at + 1 : at);
   } else {
      U64 at = editor->cursor;
      if (!in_line && at < line_end) {
         at = Editor_NextChar(editor, at);
      }
      Editor_ReplaceRange(editor, at, at, text);
      // On the last character pasted.
      Editor_SetCursor(editor, Editor_PrevChar(editor, at + text.size));
   }
}

////////////////////////////////
//~ bgz: state ops
//
// Each key in the text is an op of its own, pushed by Vim_Input: typing,
// taking out, moving the cursor, undo and redo - the editor's keys, and
// vim's moves among them - and vim's own commands and modes. Each says what
// to do, not where: where the cursor goes is worked out when it runs, from
// the text as the ops before it have left it.

// What follows every key: in command mode, something selected with the
// editor's keys (Ctrl+A) is visual mode, and the cursor is kept on a
// character. The cursor does not blink for a moment after.
PRIVATE void
_Vim_AfterKey(App_State* app_state) {
   Editor_Editor* editor = app_state->editor;
   if (app_state->vim.mode == Vim_Mode_Command && editor->cursor != editor->mark) {
      _Vim_SetMode(app_state, Vim_Mode_Visual, 0);
   }
   _Vim_KeepOnChar(app_state);
   editor->last_input_us = NowTimeUS();
}

//- bgz: typing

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

// Put where the selection is, or at the cursor.
void
Vim_InsertText(App_State* app_state, StateOp_List* ops, Vim_InsertTextOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }

   switch (params->kind) {
   case Vim_InsertKind_Typed: {
      Editor_Insert(editor, params->text, Editor_EditKind_Type);
   } break;
   case Vim_InsertKind_Pasted: {
      Editor_Insert(editor, params->text, Editor_EditKind_Other);
   } break;
   case Vim_InsertKind_Newline: {
      Editor_Newline(editor);
   } break;
   case Vim_InsertKind_Indent: {
      Editor_Indent(editor, 0);
   } break;
   case Vim_InsertKind_Outdent: {
      Editor_Indent(editor, 1);
   } break;
   }
   _Vim_AfterKey(app_state);
}
STATE_OP(Vim_InsertText)

//- bgz: taking out

typedef struct Vim_DeleteTextOpParams Vim_DeleteTextOpParams;
struct Vim_DeleteTextOpParams {
   Editor_Move move;           // a character or a word, either way
   B32         selection_only; // Ctrl+X: what is selected, and nothing with nothing selected
};

// What is selected - or with nothing selected, from the cursor to where move
// goes (Editor_Delete).
void
Vim_DeleteText(App_State* app_state, StateOp_List* ops, Vim_DeleteTextOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }

   if (params->selection_only) {
      // A step of its own to undo, as typing over a selection is.
      if (editor->cursor != editor->mark) {
         Editor_Insert(editor, Str8Zero(), Editor_EditKind_Other);
      }
   } else {
      Editor_Delete(editor, params->move);
   }
   _Vim_AfterKey(app_state);
}
STATE_OP(Vim_DeleteText)

//- bgz: moving the cursor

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

void
Vim_MoveCursor(App_State* app_state, StateOp_List* ops, Vim_MoveCursorOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }

   B32 is_visual = (app_state->vim.mode == Vim_Mode_Visual);
   U64 line_start = Editor_LineStart(editor, editor->cursor);
   U64 line_end = Editor_LineEnd(editor, editor->cursor);

   switch (params->motion) {
   case Vim_Motion_None: {
      Editor_MoveCursor(editor, app_state->frame_arena, params->box, params->editor_move, params->is_selecting);
   } break;

   case Vim_Motion_CharLeft: {
      if (editor->cursor > line_start) {
         _Vim_MoveTo(app_state, Editor_PrevChar(editor, editor->cursor));
      }
   } break;

   case Vim_Motion_CharRight: {
      U64 stop = is_visual ? line_end : _Vim_LineLastChar(editor, editor->cursor);
      if (editor->cursor < stop) {
         _Vim_MoveTo(app_state, Editor_NextChar(editor, editor->cursor));
      }
   } break;

   case Vim_Motion_Lines: {
      _Vim_MoveLines(app_state, params->count);
   } break;

   case Vim_Motion_WordNext: {
      U64 pos = editor->cursor;
      for (S64 i = 0; i < params->count; i += 1) pos = _Vim_NextWordStart(editor, pos);
      _Vim_MoveTo(app_state, pos);
   } break;

   case Vim_Motion_WordPrev: {
      U64 pos = editor->cursor;
      for (S64 i = 0; i < params->count; i += 1) pos = _Vim_PrevWordStart(editor, pos);
      _Vim_MoveTo(app_state, pos);
   } break;

   case Vim_Motion_LineStart: {
      _Vim_MoveTo(app_state, line_start);
   } break;

   case Vim_Motion_LineLast: {
      _Vim_MoveTo(app_state, is_visual ? line_end : _Vim_LineLastChar(editor, editor->cursor));
   } break;

   case Vim_Motion_FirstLine: {
      _Vim_MoveTo(app_state, 0);
   } break;

   case Vim_Motion_LastLine: {
      _Vim_MoveTo(app_state, Editor_LineStart(editor, editor->size));
   } break;
   }
   _Vim_AfterKey(app_state);
}
STATE_OP(Vim_MoveCursor)

//- bgz: undo and redo

typedef struct Vim_UndoOpParams Vim_UndoOpParams;
struct Vim_UndoOpParams {
   B32 is_redo;
};

void
Vim_Undo(App_State* app_state, StateOp_List* ops, Vim_UndoOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }

   if (params->is_redo) {
      Editor_Redo(editor);
   } else {
      Editor_Undo(editor);
   }
   _Vim_AfterKey(app_state);
}
STATE_OP(Vim_Undo)

//- bgz: vim's commands and modes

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

void
Vim_Command(App_State* app_state, StateOp_List* ops, Vim_CommandOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }

   B32 is_visual = (app_state->vim.mode == Vim_Mode_Visual);
   U64 line_end = Editor_LineEnd(editor, editor->cursor);

   switch (params->kind) {
   case Vim_CommandKind_Visual: {
      _Vim_SetMode(app_state, Vim_Mode_Visual, 0);
   } break;

   case Vim_CommandKind_VisualLines: {
      _Vim_SetMode(app_state, Vim_Mode_Visual, 1);
   } break;

   case Vim_CommandKind_LeaveVisual: {
      Editor_SetCursor(editor, editor->cursor);
      _Vim_SetMode(app_state, Vim_Mode_Command, 0);
   } break;

   case Vim_CommandKind_InsertHere: {
      Editor_SetCursor(editor, editor->cursor);
      _Vim_SetMode(app_state, Vim_Mode_Insert, 0);
   } break;

   case Vim_CommandKind_InsertAfter: {
      // After the character the cursor is on.
      U64 pos = editor->cursor;
      if (!is_visual && pos < line_end) {
         pos = Editor_NextChar(editor, pos);
      }
      Editor_SetCursor(editor, pos);
      _Vim_SetMode(app_state, Vim_Mode_Insert, 0);
   } break;

   case Vim_CommandKind_InsertLineEnd: {
      Editor_SetCursor(editor, line_end);
      _Vim_SetMode(app_state, Vim_Mode_Insert, 0);
   } break;

   case Vim_CommandKind_OpenLine: {
      Editor_ReplaceRange(editor, line_end, line_end, Str8Lit("\n"));
      _Vim_SetMode(app_state, Vim_Mode_Insert, 0);
   } break;

   case Vim_CommandKind_CutSelection:
   case Vim_CommandKind_ChangeSelection: {
      U64 pos = _Vim_Selection(app_state, 1);
      Editor_SetCursor(editor, pos);
      _Vim_SetMode(app_state, (params->kind == Vim_CommandKind_ChangeSelection) ? Vim_Mode_Insert : Vim_Mode_Command, 0);
   } break;

   case Vim_CommandKind_CopySelection: {
      U64 pos = _Vim_Selection(app_state, 0);
      Editor_SetCursor(editor, pos);
      _Vim_SetMode(app_state, Vim_Mode_Command, 0);
   } break;

   case Vim_CommandKind_DeleteChar: {
      // Not the \n: x on a line with nothing in it does not join lines.
      if (editor->cursor < line_end) {
         U64 at = editor->cursor;
         Editor_ReplaceRange(editor, at, Editor_NextChar(editor, at), Str8Zero());
         // What came after it is under the cursor now - or it was the
         // line's last, and the cursor steps back.
         Editor_SetCursor(editor, Min(at, _Vim_LineLastChar(editor, at)));
      }
   } break;

   case Vim_CommandKind_CutToLineEnd: {
      _Vim_ToLineEnd(app_state, 1);
   } break;

   case Vim_CommandKind_CopyToLineEnd: {
      _Vim_ToLineEnd(app_state, 0);
   } break;

   case Vim_CommandKind_Paste: {
      _Vim_Paste(app_state, 0);
   } break;

   case Vim_CommandKind_PasteInLine: {
      _Vim_Paste(app_state, 1);
   } break;
   }
   _Vim_AfterKey(app_state);
}
STATE_OP(Vim_Command)

//- bgz: commands of more than one key

typedef struct Vim_TypeCommandOpParams Vim_TypeCommandOpParams;
struct Vim_TypeCommandOpParams {
   U32 character; // 0: the start of a command typed so far is dropped
};

// Something typed in command mode: the start of a command of more than one
// key, or the rest of one, which then runs: gg, dd, dj, dk, yy, yj, yk.
void
Vim_TypeCommand(App_State* app_state, StateOp_List* ops, Vim_TypeCommandOpParams* params) {
   UnusedVariable(ops);
   Vim_State* vim = &app_state->vim;
   if (app_state->editor == 0) {
      return;
   }
   if (params->character == 0) {
      vim->pending_size = 0;
      return;
   }
   if (vim->pending_size == ArrayCount(vim->pending) || params->character > 127) {
      vim->pending_size = 0;
      return;
   }

   vim->pending[vim->pending_size] = (U8)params->character;
   vim->pending_size += 1;
   String8 command = Str8(vim->pending, vim->pending_size);
   if (command.size >= 2) {
      // Run if it is one, and dropped whole if it is not: its last key is
      // not tried again by itself.
      vim->pending_size = 0;
      if (Str8Match(command, Str8Lit("gg"), 0)) {
         _Vim_MoveTo(app_state, 0);
      } else if (Str8Match(command, Str8Lit("dd"), 0)) {
         _Vim_Lines(app_state, 0, 1);
      } else if (Str8Match(command, Str8Lit("dj"), 0)) {
         _Vim_Lines(app_state, +1, 1);
      } else if (Str8Match(command, Str8Lit("dk"), 0)) {
         _Vim_Lines(app_state, -1, 1);
      } else if (Str8Match(command, Str8Lit("yy"), 0)) {
         _Vim_Lines(app_state, 0, 0);
      } else if (Str8Match(command, Str8Lit("yj"), 0)) {
         _Vim_Lines(app_state, +1, 0);
      } else if (Str8Match(command, Str8Lit("yk"), 0)) {
         _Vim_Lines(app_state, -1, 0);
      }
   }
   _Vim_AfterKey(app_state);
}
STATE_OP(Vim_TypeCommand)

//- bgz: find

typedef struct Vim_FindNextOpParams Vim_FindNextOpParams;
struct Vim_FindNextOpParams {
   B32 backward; // N
};

// n and N: what the last / looked for, after the cursor or before it.
void
Vim_FindNext(App_State* app_state, StateOp_List* ops, Vim_FindNextOpParams* params) {
   Editor_Editor* editor = app_state->editor;
   Vim_State*     vim = &app_state->vim;
   if (editor == 0) {
      return;
   }

   if (vim->last_find_size == 0) {
      StateOp_App_Notice(ops)->notice = Str8Lit("Nothing to find again: / and what to look for first");
   } else {
      B32 wrapped = 0;
      S64 from = params->backward ? (S64)editor->cursor - 1 : (S64)editor->cursor + 1;
      S64 found = _Vim_Find(editor, Str8(vim->last_find, vim->last_find_size), from, params->backward, &wrapped);
      if (found < 0) {
         StateOp_App_Notice(ops)->notice = Str8Lit("Not found");
      } else {
         _Vim_MoveTo(app_state, (U64)found);
         if (wrapped) {
            StateOp_App_Notice(ops)->notice = params->backward ? Str8Lit("Found from the bottom") : Str8Lit("Found from the top");
         }
      }
   }
   _Vim_AfterKey(app_state);
}
STATE_OP(Vim_FindNext)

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

// A key of a / being typed. As it changes, the cursor goes to the first
// match after where it was when / was pressed, or back there with none.
void
Vim_FindKey(App_State* app_state, StateOp_List* ops, Vim_FindKeyOpParams* params) {
   Editor_Editor* editor = app_state->editor;
   Vim_State*     vim = &app_state->vim;
   if (editor == 0 || (params->kind != Vim_FindKeyKind_Open && !vim->finding)) {
      return;
   }

   B32 looks = 0;
   switch (params->kind) {
   case Vim_FindKeyKind_Open: {
      vim->finding = 1;
      vim->find_typed_size = 0;
      vim->find_from = editor->cursor;
      vim->pending_size = 0;
   } break;

   case Vim_FindKeyKind_Type: {
      U64 size = Min(params->text.size, ArrayCount(vim->find_typed) - vim->find_typed_size);
      MemoryCopy(vim->find_typed + vim->find_typed_size, params->text.str, size);
      vim->find_typed_size += size;
      looks = 1;
   } break;

   case Vim_FindKeyKind_Erase: {
      if (vim->find_typed_size == 0) {
         vim->finding = 0;
      } else {
         // The whole of a character of more than one byte.
         U64 size = vim->find_typed_size - 1;
         while (size > 0 && (vim->find_typed[size] & 0xC0) == 0x80) size -= 1;
         vim->find_typed_size = size;
         looks = 1;
      }
   } break;

   case Vim_FindKeyKind_Accept: {
      vim->finding = 0;
      String8 typed = Str8(vim->find_typed, vim->find_typed_size);
      if (typed.size != 0) {
         MemoryCopy(vim->last_find, typed.str, typed.size);
         vim->last_find_size = typed.size;
         B32 wrapped = 0;
         if (_Vim_Find(editor, typed, (S64)vim->find_from + 1, 0, &wrapped) < 0) {
            StateOp_App_Notice(ops)->notice = Str8Lit("Not found");
         } else if (wrapped) {
            StateOp_App_Notice(ops)->notice = Str8Lit("Found from the top");
         }
      } else if (vim->last_find_size != 0) {
         // Nothing typed: the last one, again, as n.
         StateOp_Vim_FindNext(ops)->backward = 0;
      }
   } break;
   }

   if (looks) {
      B32 wrapped = 0;
      S64 found = _Vim_Find(editor, Str8(vim->find_typed, vim->find_typed_size), (S64)vim->find_from + 1, 0, &wrapped);
      _Vim_MoveTo(app_state, (found >= 0) ? (U64)found : Min(vim->find_from, editor->size));
   } else if (!vim->finding && params->kind == Vim_FindKeyKind_Erase) {
      _Vim_MoveTo(app_state, Min(vim->find_from, editor->size));
   }
   _Vim_AfterKey(app_state);
}
STATE_OP(Vim_FindKey)

void
Vim_Escape(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   Vim_State*     vim = &app_state->vim;
   if (editor == 0) {
      return;
   }

   if (vim->finding) {
      // Only the / given up, back where it began: the mode stays.
      vim->finding = 0;
      _Vim_MoveTo(app_state, Min(vim->find_from, editor->size));
      _Vim_AfterKey(app_state);
   } else if (vim->mode == Vim_Mode_Insert) {
      // Back onto the character just typed, but not off the line.
      U64 pos = Min(editor->cursor, editor->mark);
      if (pos > Editor_LineStart(editor, pos)) {
         pos = Editor_PrevChar(editor, pos);
      }
      Editor_SetCursor(editor, pos);
      _Vim_SetMode(app_state, Vim_Mode_Command, 0);
      _Vim_KeepOnChar(app_state);
   } else if (vim->mode == Vim_Mode_Visual) {
      Editor_SetCursor(editor, editor->cursor);
      _Vim_SetMode(app_state, Vim_Mode_Command, 0);
      _Vim_KeepOnChar(app_state);
   }
   vim->pending_size = 0;
}
STATE_OP_NO_PARAMS(Vim_Escape)

////////////////////////////////
//~ bgz: input
//
// The keys read, and an op pushed for each. Nothing is changed here. The
// mode and the start of a command are followed along as the ops pushed so
// far will leave them, so that each key in a frame is read as the one
// before it leaves things: the letter of the i that began insert mode is not
// typed, the second d of dd finishes it.

// A character typed, as UTF-8, into utf8. Returns how many bytes: 0 for one
// outside the first 65536 (an emoji), half of a pair that makes it - the
// font here would not draw it.
PRIVATE U64
_Vim_Utf8FromChar(U32 c, U8 utf8[4]) {
   U64 size = 0;
   if (c < 0x80) {
      utf8[0] = (U8)c;
      size = 1;
   } else if (c < 0x800) {
      utf8[0] = (U8)(0xC0 | (c >> 6));
      utf8[1] = (U8)(0x80 | (c & 0x3F));
      size = 2;
   } else if (c < 0xD800 || (c >= 0xE000 && c < 0x10000)) {
      utf8[0] = (U8)(0xE0 | (c >> 12));
      utf8[1] = (U8)(0x80 | ((c >> 6) & 0x3F));
      utf8[2] = (U8)(0x80 | (c & 0x3F));
      size = 3;
   }
   return size;
}

PRIVATE S64
_Vim_Step(B32 is_shift, B32 is_ctrl, S64 bare, S64 with_shift, S64 with_ctrl) {
   // Ctrl first: with both held it is the larger step.
   S64 result = is_ctrl ? with_ctrl : is_shift ? with_shift : bare;
   return result;
}

PRIVATE void
_Vim_PushMotion(StateOp_List* ops, Vim_Motion motion, S64 count) {
   Vim_MoveCursorOpParams* move = StateOp_Vim_MoveCursor(ops);
   move->motion = motion;
   move->count = count;
}

PRIVATE void
_Vim_PushEditorMove(StateOp_List* ops, Editor_Box box, Editor_Move editor_move, B32 is_selecting) {
   Vim_MoveCursorOpParams* move = StateOp_Vim_MoveCursor(ops);
   move->motion = Vim_Motion_None;
   move->editor_move = editor_move;
   move->is_selecting = is_selecting;
   move->box = box;
}

PRIVATE void
_Vim_PushCommand(StateOp_List* ops, Vim_CommandKind kind) {
   StateOp_Vim_Command(ops)->kind = kind;
}

// A key press in command or visual mode, mode as the ops pushed so far will
// leave it - and as this key's will. Returns whether it was vim's.
PRIVATE B32
_Vim_InputPress(StateOp_List* ops, WM_Event* event, Vim_Mode* mode) {
   B32 is_ctrl = !!(event->modifiers & WM_Modifier_Ctrl);
   B32 is_shift = !!(event->modifiers & WM_Modifier_Shift);
   B32 is_visual = (*mode == Vim_Mode_Visual);
   B32 used = 1;

   // A key that Ctrl makes the editor's, or the edit screen's, and no step
   // of vim's.
   B32 is_step_key = (event->key == WM_Key_J || event->key == WM_Key_K || event->key == WM_Key_W || event->key == WM_Key_B);
   if (is_ctrl && !is_step_key) {
      // But not its keys that change the text.
      B32 changes_text = (event->key == WM_Key_Backspace || event->key == WM_Key_Delete || event->key == WM_Key_Return ||
                          event->key == WM_Key_Tab);
      return changes_text;
   }

   switch (event->key) {
   case WM_Key_H:
   case WM_Key_Left: {
      _Vim_PushMotion(ops, Vim_Motion_CharLeft, 1);
   } break;

   case WM_Key_L:
   case WM_Key_Right: {
      _Vim_PushMotion(ops, Vim_Motion_CharRight, 1);
   } break;

   case WM_Key_J:
   case WM_Key_Down: {
      _Vim_PushMotion(ops, Vim_Motion_Lines, +_Vim_Step(is_shift, is_ctrl, 1, _VIM_LINES_SHIFT, _VIM_LINES_CTRL));
   } break;

   case WM_Key_K:
   case WM_Key_Up: {
      _Vim_PushMotion(ops, Vim_Motion_Lines, -_Vim_Step(is_shift, is_ctrl, 1, _VIM_LINES_SHIFT, _VIM_LINES_CTRL));
   } break;

   case WM_Key_PageDown: {
      _Vim_PushMotion(ops, Vim_Motion_Lines, +_VIM_LINES_CTRL);
   } break;

   case WM_Key_PageUp: {
      _Vim_PushMotion(ops, Vim_Motion_Lines, -_VIM_LINES_CTRL);
   } break;

   case WM_Key_W: {
      _Vim_PushMotion(ops, Vim_Motion_WordNext, _Vim_Step(is_shift, is_ctrl, 1, _VIM_WORDS_SHIFT, _VIM_WORDS_CTRL));
   } break;

   case WM_Key_B: {
      _Vim_PushMotion(ops, Vim_Motion_WordPrev, _Vim_Step(is_shift, is_ctrl, 1, _VIM_WORDS_SHIFT, _VIM_WORDS_CTRL));
   } break;

   case WM_Key_0:
   case WM_Key_Home: {
      // Shift+0 is a ), which is no key of vim's.
      if (!is_shift || event->key == WM_Key_Home) {
         _Vim_PushMotion(ops, Vim_Motion_LineStart, 1);
      }
   } break;

   case WM_Key_End: {
      _Vim_PushMotion(ops, Vim_Motion_LineLast, 1);
   } break;

   case WM_Key_G: {
      // G is the last line. A g alone is the start of gg: typed (Vim_TypeCommand).
      if (is_shift) {
         _Vim_PushMotion(ops, Vim_Motion_LastLine, 1);
      }
   } break;

   case WM_Key_V: {
      if (is_shift) {
         _Vim_PushCommand(ops, Vim_CommandKind_VisualLines);
         *mode = Vim_Mode_Visual;
      } else if (is_visual) {
         _Vim_PushCommand(ops, Vim_CommandKind_LeaveVisual);
         *mode = Vim_Mode_Command;
      } else {
         _Vim_PushCommand(ops, Vim_CommandKind_Visual);
         *mode = Vim_Mode_Visual;
      }
   } break;

   case WM_Key_I: {
      _Vim_PushCommand(ops, Vim_CommandKind_InsertHere);
      *mode = Vim_Mode_Insert;
   } break;

   case WM_Key_A: {
      _Vim_PushCommand(ops, is_shift ? Vim_CommandKind_InsertLineEnd : Vim_CommandKind_InsertAfter);
      *mode = Vim_Mode_Insert;
   } break;

   case WM_Key_O: {
      _Vim_PushCommand(ops, Vim_CommandKind_OpenLine);
      *mode = Vim_Mode_Insert;
   } break;

   case WM_Key_X:
   case WM_Key_D:
   case WM_Key_C: {
      if (is_visual) {
         B32 is_change = (event->key == WM_Key_C);
         _Vim_PushCommand(ops, is_change ? Vim_CommandKind_ChangeSelection : Vim_CommandKind_CutSelection);
         *mode = is_change ? Vim_Mode_Insert : Vim_Mode_Command;
      } else if (event->key == WM_Key_X) {
         _Vim_PushCommand(ops, Vim_CommandKind_DeleteChar);
      } else if (event->key == WM_Key_D && is_shift) {
         _Vim_PushCommand(ops, Vim_CommandKind_CutToLineEnd);
      }
      // A d alone is the start of dd, dj, dk: typed (Vim_TypeCommand). A c
      // alone is nothing.
   } break;

   case WM_Key_Y: {
      if (is_visual) {
         _Vim_PushCommand(ops, Vim_CommandKind_CopySelection);
         *mode = Vim_Mode_Command;
      } else if (is_shift) {
         _Vim_PushCommand(ops, Vim_CommandKind_CopyToLineEnd);
      }
      // A y alone is the start of yy, yj, yk.
   } break;

   case WM_Key_P: {
      if (!is_visual) {
         _Vim_PushCommand(ops, is_shift ? Vim_CommandKind_PasteInLine : Vim_CommandKind_Paste);
      }
   } break;

   case WM_Key_N: {
      StateOp_Vim_FindNext(ops)->backward = is_shift;
   } break;

   // The editor's keys that change the text: not in these modes.
   case WM_Key_Backspace:
   case WM_Key_Delete:
   case WM_Key_Return:
   case WM_Key_Tab: {
   } break;

   default: {
      used = 0;
   } break;
   }

   return used;
}

// The editor's keys: what vim has left - all of it in insert mode, and in the
// others what vim has no use for (undo, copy, paste).
PRIVATE void
_Vim_InputEditorKeys(const App_State* app_state, StateOp_List* ops, Editor_Box box) {
   WM_EventList*  events = app_state->events;
   Editor_Editor* editor = app_state->editor;

   WM_Event* next_event = 0;
   for (WM_Event* event = events->first; event != 0; event = next_event) {
      next_event = event->next;
      B32 used = 0;

      B32 is_ctrl = !!(event->modifiers & WM_Modifier_Ctrl);
      B32 is_shift = !!(event->modifiers & WM_Modifier_Shift);
      B32 is_alt = !!(event->modifiers & WM_Modifier_Alt);

      if (event->kind == WM_EventKind_Text) {
         // Return comes as text too, and is handled as a key below. Ctrl with
         // Alt is AltGr, which types characters on some keyboards.
         U32 c = event->character;
         if (c >= 32 && c != 127 && (!is_ctrl || is_alt)) {
            U8  utf8[4];
            U64 size = _Vim_Utf8FromChar(c, utf8);
            if (size != 0) {
               Vim_InsertTextOpParams* insert = StateOp_Vim_InsertText(ops);
               insert->kind = Vim_InsertKind_Typed;
               insert->text = PushStr8Copy(ops->arena, Str8(utf8, size));
            }
         }
         used = 1;
      } else if (event->kind == WM_EventKind_Press) {
         used = 1;
         switch (event->key) {
         case WM_Key_Left: {
            _Vim_PushEditorMove(ops, box, is_ctrl ? Editor_Move_WordLeft : Editor_Move_CharLeft, is_shift);
         } break;

         case WM_Key_Right: {
            _Vim_PushEditorMove(ops, box, is_ctrl ? Editor_Move_WordRight : Editor_Move_CharRight, is_shift);
         } break;

         case WM_Key_Up: {
            _Vim_PushEditorMove(ops, box, Editor_Move_RowUp, is_shift);
         } break;

         case WM_Key_Down: {
            _Vim_PushEditorMove(ops, box, Editor_Move_RowDown, is_shift);
         } break;

         case WM_Key_PageUp: {
            _Vim_PushEditorMove(ops, box, Editor_Move_PageUp, is_shift);
         } break;

         case WM_Key_PageDown: {
            _Vim_PushEditorMove(ops, box, Editor_Move_PageDown, is_shift);
         } break;

         case WM_Key_Home: {
            _Vim_PushEditorMove(ops, box, is_ctrl ? Editor_Move_TextStart : Editor_Move_RowStart, is_shift);
         } break;

         case WM_Key_End: {
            _Vim_PushEditorMove(ops, box, is_ctrl ? Editor_Move_TextEnd : Editor_Move_RowEnd, is_shift);
         } break;

         case WM_Key_Backspace: {
            StateOp_Vim_DeleteText(ops)->move = is_ctrl ? Editor_Move_WordLeft : Editor_Move_CharLeft;
         } break;

         case WM_Key_Delete: {
            StateOp_Vim_DeleteText(ops)->move = is_ctrl ? Editor_Move_WordRight : Editor_Move_CharRight;
         } break;

         case WM_Key_Return: {
            StateOp_Vim_InsertText(ops)->kind = Vim_InsertKind_Newline;
         } break;

         case WM_Key_Tab: {
            StateOp_Vim_InsertText(ops)->kind = is_shift ? Vim_InsertKind_Outdent : Vim_InsertKind_Indent;
         } break;

         default: {
            used = 0;
            if (is_ctrl && !is_alt) {
               used = 1;
               switch (event->key) {
               case WM_Key_A: {
                  _Vim_PushEditorMove(ops, box, Editor_Move_SelectAll, 0);
               } break;

               // The copy is no change to the text, and is made now. A cut
               // takes the selection out by an op.
               case WM_Key_C:
               case WM_Key_X: {
                  U64 start = Editor_SelectionMin(editor);
                  U64 end = Editor_SelectionMax(editor);
                  if (start != end) {
                     Core_WM_SetClipboardText(Str8(editor->text + start, end - start));
                     if (event->key == WM_Key_X) {
                        StateOp_Vim_DeleteText(ops)->selection_only = 1;
                     }
                  }
               } break;

               case WM_Key_V: {
                  Temp    scratch = ScratchBegin(0, 0);
                  String8 text = Editor_CleanText(ops->arena, Core_WM_GetClipboardText(scratch.arena));
                  if (text.size != 0) {
                     Vim_InsertTextOpParams* insert = StateOp_Vim_InsertText(ops);
                     insert->kind = Vim_InsertKind_Pasted;
                     insert->text = text;
                  }
                  ScratchEnd(scratch);
               } break;

               case WM_Key_Z: {
                  StateOp_Vim_Undo(ops)->is_redo = is_shift;
               } break;

               case WM_Key_Y: {
                  StateOp_Vim_Undo(ops)->is_redo = 1;
               } break;

               default: {
                  used = 0;
               } break;
               }
            }
         } break;
         }
      }

      if (used) {
         Core_WM_EatEvent(events, event);
      }
   }
}

void
Vim_Input(const App_State* app_state, StateOp_List* ops, Editor_Box box, B32 escaped) {
   if (app_state->editor == 0) {
      return;
   }
   WM_EventList* events = app_state->events;

   // As the ops pushed so far will leave them (see above). Esc's op, pushed
   // before this, leaves command mode and no command started.
   Vim_Mode mode = escaped ? Vim_Mode_Command : app_state->vim.mode;
   U64      pending_size = escaped ? 0 : app_state->vim.pending_size;

   // The key that began insert mode types its letter after it, in the same
   // frame: that letter is not for the text.
   B32 drops_text = 0;

   // A / being typed takes every key, and how many characters it has says
   // whether Backspace gives it up.
   B32 finding = (app_state->vim.finding && !escaped);
   U64 find_chars = 0;
   for (U64 i = 0; i < app_state->vim.find_typed_size; i += 1) {
      find_chars += ((app_state->vim.find_typed[i] & 0xC0) != 0x80);
   }

   WM_Event* next_event = 0;
   for (WM_Event* event = events->first; event != 0; event = next_event) {
      next_event = event->next;
      B32 used = 0;
      B32 is_ctrl = !!(event->modifiers & WM_Modifier_Ctrl);
      B32 is_alt = !!(event->modifiers & WM_Modifier_Alt);

      if (event->kind == WM_EventKind_WindowLoseFocus && pending_size != 0) {
         StateOp_Vim_TypeCommand(ops)->character = 0;
         pending_size = 0;
      }

      if (finding) {
         if (event->kind == WM_EventKind_Text) {
            U32 c = event->character;
            U8  utf8[4];
            U64 size = (c >= 32 && c != 127 && (!is_ctrl || is_alt)) ? _Vim_Utf8FromChar(c, utf8) : 0;
            if (size != 0) {
               Vim_FindKeyOpParams* key = StateOp_Vim_FindKey(ops);
               key->kind = Vim_FindKeyKind_Type;
               key->text = PushStr8Copy(ops->arena, Str8(utf8, size));
               find_chars += 1;
            }
            used = 1;
         } else if (event->kind == WM_EventKind_Press && event->key < WM_Key_LeftMouseButton) {
            if (event->key == WM_Key_Backspace) {
               StateOp_Vim_FindKey(ops)->kind = Vim_FindKeyKind_Erase;
               finding = (find_chars != 0);
               find_chars -= (find_chars != 0);
            } else if (event->key == WM_Key_Return) {
               StateOp_Vim_FindKey(ops)->kind = Vim_FindKeyKind_Accept;
               finding = 0;
            }
            used = 1;
         }
      } else if (mode == Vim_Mode_Insert) {
         used = (drops_text && event->kind == WM_EventKind_Text);
      } else if (event->kind == WM_EventKind_Text) {
         // Nothing is typed into the text in these modes: only the keys of
         // a command of more than one, which start with d, y or g, and /.
         used = 1;
         U32 c = event->character;
         B32 starts_command = (c == 'd' || c == 'y' || c == 'g');
         if (c == '/' && !is_ctrl && !is_alt && pending_size == 0) {
            StateOp_Vim_FindKey(ops)->kind = Vim_FindKeyKind_Open;
            finding = 1;
            find_chars = 0;
         } else if (mode == Vim_Mode_Command && !is_ctrl && !is_alt && (pending_size != 0 || starts_command)) {
            StateOp_Vim_TypeCommand(ops)->character = c;
            pending_size = (c > 127 || pending_size + 1 >= 2) ? 0 : pending_size + 1;
         }
      } else if (event->kind == WM_EventKind_Press && !is_alt && event->key < WM_Key_LeftMouseButton) {
         if (pending_size != 0 && !is_ctrl) {
            // The rest of a command is read as it is typed, and its key
            // does nothing of its own: the j of dj does not move the cursor.
            used = 1;
         } else {
            if (pending_size != 0) {
               StateOp_Vim_TypeCommand(ops)->character = 0;
               pending_size = 0;
            }
            used = _Vim_InputPress(ops, event, &mode);
            drops_text |= (used && mode == Vim_Mode_Insert);
         }
      }

      if (used) {
         Core_WM_EatEvent(events, event);
      }
   }

   _Vim_InputEditorKeys(app_state, ops, box);
}
