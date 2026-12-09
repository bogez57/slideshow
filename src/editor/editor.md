# editor

A plain text editor for one file: the text, the cursor and selection, undo, and the box it is typed into and drawn in. What the text means is not its business. Its line endings, wrapping and memory are described at the top of editor.h; its keys are in editor.c.

## State

- An `Editor_Editor` is the caller's: `App_State`'s `editor`, for a deck from a text file. It has two arenas of its own, the text's and the undo history's, released by `Editor_Close`.

## Functions

- The file: `Editor_Open`, `Editor_Close`, `Editor_Save`, `Editor_Reload`, `Editor_HasUnsavedChanges`, `Editor_FileHasChanged`.
- The text: `Editor_Text`, `Editor_ReplaceRange`, `Editor_Insert`, `Editor_InsertLine`, `Editor_WrapSelection`, `Editor_SetCursor`, `Editor_JoinUndoSince` (several changes undone as one: a move of several pieces, a size for several).
- Positions: `Editor_LineStart`, `Editor_LineEnd`, `Editor_PrevChar`, `Editor_NextChar`, `Editor_SelectionMin`, `Editor_SelectionMax`. `Editor_CleanText`: text from the clipboard, as the editor keeps text.
- `block_cursor`, `selects_lines`: how the cursor is drawn and what a selection takes in, set by vim.
- `Editor_Box`'s `frame`: a part of the text drawn with a line around its rows. The edit screen's: the block the cursor is in.
- Its keys, one change each, for whatever reads the keys (it reads none itself): `Editor_MoveCursor` (an `Editor_Move`: a character, a word, a row, a box of rows, a row's or the text's start or end, or select all), `Editor_Delete`, `Editor_Newline` (Return, and bullets: the next line starts with the same bullet, or the next number), `Editor_Indent` (Tab and Shift+Tab), `Editor_Undo`, `Editor_Redo`.
- Its box: `Editor_Press`, `Editor_Drag`, `Editor_Wheel`, `Editor_Scroll` (to the cursor if it moved, and kept to the text there is: before drawing), `Editor_Draw` (reads only), `Editor_RectFromPos` (where a character is drawn). `Editor_Draw` colours a line by what it starts with (a new slide, a heading, a picture, an @ line), and inside a line the deck's marks: a look's `{red:` and `}` dim with its words in its colour, a link's `[` and `](address)` dim with its words in the link colour.

## Used by

- edit_screen: the text pane - drawn in its box, given its keys and mouse - and every change the screen makes to the text.
- frame.c: opens and closes it with a text deck, reads its text into the deck, and reads the file again when something else writes it.
- caret, text_style, place: the text, the cursor, and lines written for a piece of a slide.
- vim: reads every key in the text and pushes an op for it; its ops move the cursor and change the text through the functions above - its own keys' in command and visual mode, and the editor's keys' for the rest.
- complete: the line the cursor is in, where its word is drawn, and the name written over it.
- open: unsaved changes, before another deck is opened.
