# vim

The edit screen's keys in the text, as the editor project's vim has them: command, insert and visual mode, the keys that move the cursor, and the ones that cut, copy and paste. Not all of vim: the keys that are used. They are listed at the top of vim.c.

In insert mode the keys and typing are the editor's own. In command and visual mode vim's keys come first, and the editor has what is left: undo and redo, select all, copy, cut and paste, with Ctrl.

Every key in the text is a state op of its own. `Vim_Input` reads the keys and pushes them, changing nothing; the op works out where the cursor goes when it runs, from the text as the ops before it left it. So the op history shows each key: what was typed, taken out, moved or undone.

A click on the preview's slide, or on a line of the Format panel, is insert mode: what it puts the cursor in, or selects, is there to be typed.

## State

In `App_State`, changed by ops only:

- `vim` (`Vim_State`, vim.h): `mode`, `selects_lines` (visual mode by whole lines), and `pending`, `pending_size`: the start of a command of more than one key (d, y, g).
- `finding`, `find_typed`, `find_typed_size`, `find_from`: a / being typed, and where the cursor was when / was pressed. `last_find`, `last_find_size`: what the last / looked for, for n and N.

On the editor, set whenever the mode is: `block_cursor` and `selects_lines` (editor.h), which is how the mode is drawn, and how a selection of whole lines is taken.

## Functions and ops

- `Vim_ModeName`, `Vim_ModeTag`: the mode's name and its colour's tag, for the status line.
- `Vim_WantsEsc`: whether Esc is vim's this press.
- `Vim_FindLine`: a / being typed, as the status line shows it.
- `Vim_Input`: the text's keys, from what is left of the frame's events: vim's by the mode, then the editor's. An op for each, the events taken eaten. It follows the mode and the start of a command along as the ops it has pushed will leave them, so that the letter of the i that began insert mode is not typed and dd done in one frame is still dd.
- For ops only: `Vim_EditorOpened` (a deck's text opened: command mode), `Vim_StartTyping` (insert mode), `Vim_AfterTextMouse` (the mouse in the text: a drag in command mode is visual mode, a click in visual mode leaves it).
- Ops, pushed by `Vim_Input`: `Vim_InsertText` (typed text, a paste, Return, Tab and Shift+Tab), `Vim_DeleteText` (Backspace, Delete, a word of either with Ctrl, Ctrl+X), `Vim_MoveCursor` (the editor's moves, an `Editor_Move`, and vim's: h l j k w b 0 End gg G), `Vim_Undo` (Ctrl+Z, and redo: Ctrl+Shift+Z, Ctrl+Y), `Vim_Command` (vim's modes and commands: i a A o v V, x D Y p P, and d x c y on a selection), `Vim_TypeCommand` (a key of gg, dd, dj, dk, yy, yj, yk, which runs when it is whole), `Vim_FindKey` (a key of a / being typed: / itself, a character, Backspace, Return; the cursor is on the first match after where / was pressed as it is typed, the slide with it), `Vim_FindNext` (n and N: the last find again, after the cursor or before it, round past the end). A capital letter makes a find exact; without one either case is found, as in the editor project. Each ends the same way: something selected in command mode is visual mode, and the cursor is kept on a character.
- An op other layers push: `Vim_Escape` (back to command mode; a / being typed is given up instead, the cursor back where it was).

## Used by

- edit_screen: its keys in the text (`Vim_Input`), Esc, the mouse in the text, the status line (and the / being typed in it), and insert mode for what a click puts in the text.
- caret: insert mode for a click in the slide's words.
- frame.c: command mode when a deck's text opens.
