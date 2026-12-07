# edit

The edit screen, what a text deck opens on: its text on the left, in the editor, the Format panel and the status line under it, and on the right a preview of the slide the cursor is on, made again from the text at every change, with every slide small under it. Its picture of the screen and its keys are at the top of edit.c.

The preview is typed into (caret), its pieces moved and resized with the mouse (place), and its words given a size and a colour (look): edit lays out the slide and builds those layers' boxes around it.

## State

In `App_State`, changed by ops only:

- `is_editing`: the edit screen is up, not the presentation.
- `hide_text`: the left side - the text, the Format panel, the status line - is put away, and the preview has the whole window. A notice is then over the top of the preview.
- `show_format`, `show_pictures`: the Format panel is open, and the list of pictures in its place.
- `editor`, `deck`, `slide_idx`: the text, the deck made from it and the slide the cursor is on. `_FR_UpdateAppState` (frame.c) makes the deck again and finds the slide after the ops have run, so the screen is always built from a deck that is of the text as it is.

The screen's own, `g_edit_view` (`Edit_View`, edit.h), written with no op:

- `hits`, `hit_count`, `hits_arena`, `hits_edit_count`, `runs`, `run_count`, `boxes`, `box_count`, `page`: where the preview's pieces were laid out this frame, and for which text. caret, place and look read them.
- `links`, `link_count`: the preview's links as last laid out (view's `View_Link`), cut to what of the window the slide is drawn in. With Ctrl down, the next build puts a box over each, over the pieces, with a hand for the mouse: a click opens it (`App_OpenLink`, app_state.c). Without Ctrl a click there is a click on words, as ever.
- `is_board`, `board`, `board_base`, `board_at`, `board_zoom`, `board_panning`, `board_pan_mouse`, `board_seen_cursor`, `board_seen_edit_count`, `board_seen_slide_idx`, `board_file`, `board_file_size`, `board_saved_at`, `board_saved_zoom`: a board showing (an @canvas slide): the part of the window it is drawn in, and where the window is over it - the wheel moves it, Ctrl and the wheel zoom, the middle button drags it (`_Edit_BoardInput`), it goes to the cursor when what is done in the text is somewhere that does not show (`_Edit_BoardFollow`), and where it was left is written to board.txt in the program's own folder, for the deck worked on last. For a slide that is no board, `board` is its page. caret and place read `is_board` and `board`.
- `split_x`, `split_format`: where the two dividers were dragged to - the edge between the left side and the preview, and the Format panel's top edge. 0: where the layout puts it itself.
- `format_scroll`: where the Format panel's lines are scrolled to.
- `pictures`, `pictures_arena`, `pictures_scanned_us`, `pictures_scroll`: the names in the list of pictures, and where it is scrolled to.
- `is_drawing`, `draw_is_box`, `draw_picks`, `draw_from`, `draw_to`: a box being drawn with the mouse on the slide's open space: it picks the pieces it touches, or with Ctrl is a text box.
- `opacity_open`, `opacity_pos`, `opacity_kind`, `opacity_idx`, `opacity_held`, `opacity_held_percent`, `opacity_written`, `opacity_written_edit_count`, `opacity_put`, `opacity_had`, `opacity_was`: the opacity slider, the piece it is for, the value its held bar has (drawn on the piece, until the op that writes it has run), and the piece's own while the slide is drawn with that.
- `menu_open`, `menu_pos`, `menu_has_piece`, `menu_has_text`, `menu_on_thumb`, `menu_kind`, `menu_idx`: the right-click menu on the preview's slide, and what it was opened on: a piece, words that are selected, open space, or one of the small slides.
- `clip_arena`, `clip`, `clip_count`, `clip_text`, `clip_slide_idx`, `clip_paste_count`: the pieces copied whole (`Edit_ClipPiece`), and the text put on the system's clipboard for them. Ctrl+V pastes them as pieces while the clipboard still has that text.
- `has_new_box`, `new_box_edit_count`, `new_box_range`: a text box just drawn on the slide's open space, while nothing has been done to it. Left so, it is taken out again.
- `picked_count`, `picked_kinds`, `picked_idxs`, `picked_slide_idx`, `picked_edit_count`, `picked_cursor`, `picked_mark`: the pieces of the slide picked whole - a picture clicked, or the title or a block clicked away from its words; Ctrl+click adds one or takes it out, Shift+click picks all of the kind of the first - for as long as the text, the cursor and the slide are as the click left them. Delete takes them out, a drag of one moves them all, Ctrl and the wheel sizes their words.

## Functions and ops

- `Edit_Input`: the keys of the list under an @ line (complete), then the screen's keys, then the text's (`Vim_Input`, vim: vim's keys by its mode, then the editor's, an op each; a / being typed takes them all, and the keys of the pieces picked wait for it). Pushes ops. The status line shows the / being typed, over a notice.
- `Edit_Build`: the whole screen, in FrameWork's UI build. Lays the preview's slide out into `g_edit_view`, and pushes ops for clicks.
- `Edit_OpenMenu`: a right-click on the preview's slide opens its menu there - copy, delete, front and back, lining up - each line pushing the op its key does. On a piece with words it has their size, a row of colours and a row of sides too. On words that are selected it is about them instead, and picks nothing: bold, code, "Make a link" (`Edit_MakeLink`), and a size, a colour and a side for the lines the selection is in (look). place and caret call it for a right-click on a piece. On words selected it also has their lines made bullets, inner bullets, a heading or plain (`Edit_SetLineKind`). On one of the small slides it goes to that slide and has only the slide's own lines: a new slide after it, a copy, it deleted, it made a board or a slide. On a video or a sound: the slide's @video words, named for which it is. On one piece picked alone, "Opacity..." with how much of it shows now, which opens the opacity slider where the menu was: the piece fades as its bar is dragged, drawn so and not written (`_Edit_PutOpacity` and `_Edit_TakeOpacity` around each drawing of the slide, as place's drag is), and letting go writes it with `Edit_SetOpacity` - its `@opacity` line written above its own, over the one it has, or at 100 taken out - so a whole drag is one step to undo. Usual takes the line out. Esc, a click anywhere else or the piece no longer picked closes it. Deleting, copying and pasting a piece take its @opacity line with it. On a shape picked alone: its colour, and outline only (a rect or an oval) or Turn (a line or an arrow, the next way round), by `Edit_ChangeShape`, which writes its `@shape` line again. On open space it has "Add a rectangle", "an oval", "a line", "an arrow" (`Edit_AddShape`: its `@place picture` and `@shape` lines at the end of the slide's, where the menu was opened), "Add a picture, video or sound" - the system's file window, and the file put where the menu was opened (`Edit_DropPicture` with a place; a sound's box low, a line of its name over its controls) - and the slide's own: a new slide, a copy of this one, this one deleted or made a board (`Edit_ChangeSlide`), and each layout by name (`Edit_SetLayout`).
- `Edit_PreviewHitAt`: which piece of the preview a point is on.
- `Edit_PieceIsPicked`, `Edit_PickedIsGood`: whether a piece of the preview's slide is picked whole, or any is. caret leaves out the caret in one that is.
- `Edit_KeepPicked`: after an op moved or sized the pieces picked, they stay picked. For ops only (place, look).
- `Edit_PutLineFor`, `Edit_TakeOutLine`: write or take out a line about one piece of a slide (@place, @size, @color). They change the text: called from ops only.
- Ops, edit.c's own: `Edit_TextPress`, `Edit_TextDrag`, `Edit_TextWheel` (the mouse in the text), `Edit_ToggleFormat`, `Edit_ToggleText` (Alt+[), `Edit_ClosePictures`, `Edit_Deselect`, `Edit_Wrap` (bold, code), `Edit_MakeLink` (Ctrl+K while typing, the text menu's "Make a link", the Format panel's `[words](address)` line: the words selected become `[words]()`, or `[link]()` with none, with the cursor between ( and ) for the address; one step to undo; refused across lines, over a [ or ], and on a picture's or an @ line), `Edit_Save`, `Edit_Present`, `Edit_LiftPieces` (Ctrl+Shift+N: the pieces picked to a slide of their own at the deck's end), `Edit_MoveSlide`, `Edit_AddSlide`, `Edit_GoToSlide`, `Edit_PutPicture`, `Edit_FormatRow`, `Edit_AddTextBox` (a box drawn on the slide where nothing is: a block of its own there, as large as drawn, `@box` and `@place text`, with "Text" selected), `Edit_CopyPieces` (Ctrl+C, Ctrl+X with pieces picked), `Edit_PastePieces` (Ctrl+V: each a block or a picture of its own, with its @place line, at the end of the slide, as one step to undo, and picked after), `Edit_DuplicatePieces` (Ctrl+D), `Edit_OrderPieces` (Ctrl+Shift+] and [: the pieces picked moved to the end of the slide's lines, or its start, which is what is over what), `Edit_PickRect` (Ctrl and a box drawn on open space: what it touches picked), `Edit_DeletePiece` (Delete with a piece picked: all of its lines out, as one step to undo; a title leaves `---` in its place).
- Ops other layers push too: `Edit_DropPicture` (complete: a file picked from the list under an @ line), `Edit_PreviewClick` (a press on the preview's slide: the cursor to the letter, or the picture's name selected; with `picks`, the piece picked whole as well; with `adds` (Ctrl) or `picks_all` (Shift), the pieces picked changed and the cursor left where it is).

## Used by

- frame.c: its input and build, while the edit screen is up.
- place, look: the lines their ops write, the preview's layout, and the click on a piece. place keeps a piece picked when it moves it.
- caret: the preview's layout, and whether a piece is picked.
- copy: marks the list of pictures out of date.
- complete: `Edit_DropPicture`, for a picture, video or sound picked.

## Added from the right-click menu and under the slide

- The notes strip (`_Edit_BuildNotes`): the slide's `@note` lines under the slide, read from the text; a click goes to a note's end and `+ Add` starts one (`Edit_GoToNote`). Not under a board.
- A picture's menu: `Edit_ReplacePicture` (another file in its place, its @place kept) and, for a video, `Edit_ToggleVideo` (loop, mute, manual: the slide's one `@video` line).
- The text menu: `Edit_ClipWords` (copy, cut, paste of the words selected).
