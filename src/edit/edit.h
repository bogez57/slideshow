#pragma once

////////////////////////////////
//~ bgz: edit
//
// The edit screen. What it is and how it works is at the top of edit.c; here
// is what the rest of the program calls.

typedef struct App_State App_State;

// A piece of a slide copied (Ctrl+C, Ctrl+X, Ctrl+D): what it takes to
// write it on a slide again. A block of words or a title is pasted as a
// block of its own, a picture as a picture.
typedef struct Edit_ClipPiece Edit_ClipPiece;
struct Edit_ClipPiece {
   B32     is_picture;
   Rng2F32 rect;  // where it was, in parts of the page: its @place line's
   String8 lines; // its own lines, as the text had them: a block's words, or the picture's line. Each ends with \n
   String8 looks; // a block's @size text, @color text and @animate lines, each ending with \n, or none
};

// The edit screen's own, which is not app state, written with no state op:
// the preview's slide as it was last laid out, and its panel's lists.
typedef struct Edit_View Edit_View;
struct Edit_View {
   // Where the pieces of the slide in the preview are, as it was laid out
   // this frame in the UI build, and where in the text each is from - what
   // the boxes over it are built from. Good for the text as it was then:
   // hits_edit_count is the editor's edit_count they were made at.
   Arena*    hits_arena;
   View_Hit* hits;
   U64       hit_count;
   U64       hits_edit_count;

   // The runs of letters of the preview's slide, as laid out this frame
   // (View_HitList's runs), on hits_arena: what a click on a word is a click
   // on the letter of, and where the caret goes (caret\caret.c). Good for
   // the same text as hits.
   View_Run* runs;
   U64       run_count;

   // Where the preview's slide has its pictures, its title and its body
   // this frame (View_HitList's boxes), and its page: what the mouse moves
   // and resizes. Good for the same text as hits.
   View_Box boxes[VIEW_MAX_BOXES];
   U64      box_count;
   Rng2F32  page;

   // The preview's links, as far as the window shows them (View_HitList's
   // links): Ctrl+click on one opens it.
   View_Link links[VIEW_MAX_LINKS];
   U64       link_count;

   // A board showing (an @canvas slide, deck.h): the slide in the preview
   // has no edge, and the window is moved about over it. is_board and
   // board are this frame's, as page is: board is the part of the window
   // the slide is drawn in - for a slide that is no board, its page - and
   // board_base the page as it is with nothing moved. board_at is the
   // point of the page in the middle of where a slide's page would be, in
   // parts of the page, and board_zoom how many times its usual size the
   // page is: 0 for not moved yet, the page where a slide's is. The wheel
   // moves it, Ctrl and the wheel zoom, the middle button drags it
   // (edit.c, "the board").
   B32     is_board;
   Rng2F32 board;
   Rng2F32 board_base;
   Vec2F32 board_at;
   F32     board_zoom;
   B32     board_panning;
   Vec2F32 board_pan_mouse;
   // The cursor and the text as the board last saw them: when they change
   // it goes to where the cursor is, if that does not show.
   U64 board_seen_cursor;
   U64 board_seen_edit_count;
   U64 board_seen_slide_idx;
   // The deck's file board_at and board_zoom are of, and what of them is
   // written in the program's own folder (board.txt), to be where it was
   // the next time that deck is opened.
   U8      board_file[1024];
   U64     board_file_size;
   Vec2F32 board_saved_at;
   F32     board_saved_zoom;

   // Where the two dividers were dragged to: the one between the left side
   // and the preview, as the part of the window's width the left side has,
   // and the one over the Format panel, as the part of the window's height
   // its lines have. 0: not dragged, where the layout puts it itself.
   F32 split_x;
   F32 split_format;

   // Where the Format panel's lines are scrolled to, in a window too short
   // for all of them.
   UI_ScrollRows format_scroll;

   // The list of pictures to pick from: the names of the files in the
   // deck's folder, looked up again every so often while the list is open,
   // and where the list is scrolled to.
   Arena*        pictures_arena;
   String8Array  pictures;
   U64           pictures_scanned_us; // 0: look now
   UI_ScrollRows pictures_scroll;

   // A box being drawn with the mouse on the slide's open space - to pick
   // what it touches, or with Ctrl a text box: from
   // where the button went down to where the mouse is, in pixels.
   // draw_is_box: the mouse has gone far enough for it to be a box, not a
   // click.
   B32     is_drawing;
   B32     draw_is_box;
   B32     draw_is_double; // the press was the second of a double click: let go of with no drag, a text box is made there
   B32     draw_picks; // the box picks the pieces it touches, and makes none: Ctrl was not down at the press
   Vec2F32 draw_from;
   Vec2F32 draw_to;

   // A text box just drawn on the slide's open space
   // (Edit_AddTextBox), while nothing has been done to it: where its lines
   // are in the text, and the editor's edit_count once they were written.
   // Left like that - clicked away from, or Esc - it is taken out again, as
   // presentation programs do, so clicks that only miss things do not leave
   // boxes of "Text" all over the slide.
   B32     has_new_box;
   U64     new_box_edit_count;
   Rng1U64 new_box_range;

   // The pieces picked whole: a picture clicked, or the title or a block of
   // words clicked in its box away from the words - where it is taken hold
   // of to be moved. Ctrl+click adds a piece to them, or takes it out, and
   // Shift+click picks every piece of the kind of the first. Delete or
   // Backspace takes all of them out (Edit_DeletePiece), a drag of one moves
   // them all (place\place.c), and Ctrl and the wheel over one sizes the
   // words of them all (look\look.c). Picked for as long as the text, the
   // cursor and the slide are as the click left them: typing, or the cursor
   // going anywhere, and they are not (Edit_PieceIsPicked) - but what is
   // done to them keeps them picked (Edit_KeepPicked).
   U64            picked_count; // 0: none
   Deck_PlaceKind picked_kinds[VIEW_MAX_BOXES];
   U64            picked_idxs[VIEW_MAX_BOXES];
   U64            picked_slide_idx;
   U64            picked_edit_count;
   U64            picked_cursor;
   U64            picked_mark;

   // The menu a right-click on the preview's slide opens (edit.c, "the
   // right-click menu"): where its top left is, in pixels, and whether it
   // was opened on a piece - menu_kind, menu_idx - or on open space.
   B32            menu_open;
   Vec2F32        menu_pos;
   B32            menu_has_piece;
   B32            menu_has_text; // opened on words selected: about them, and their lines
   B32            menu_on_thumb; // opened on a small slide: that slide's lines only
   Deck_PlaceKind menu_kind;
   U64            menu_idx;

   // The opacity slider the menu's Opacity opens, for the piece the menu was
   // on: where its top left is. While its bar is held, held_percent is drawn
   // on the piece (_Edit_PutOpacity) and nothing is written; when the button
   // comes up, Edit_SetOpacity writes it, one step to undo. put, had, was:
   // the piece's own while the slide is drawn with the held one.
   B32            opacity_open;
   Vec2F32        opacity_pos;
   Deck_PlaceKind opacity_kind;
   U64            opacity_idx;
   B32            opacity_held;
   U32            opacity_held_percent;
   // Let go of, and the op that writes it not run yet: still drawn, until
   // the editor's edit_count is past written_edit_count.
   B32            opacity_written;
   U64            opacity_written_edit_count;
   B32            opacity_put;
   B32            opacity_had;
   F32            opacity_was;

   // The Animations pane, docked at the preview's right (edit.c, "the
   // Animations pane"): open, and how wide in UI units (0: the usual). The
   // piece its card is on, picked on the slide too, and which of the
   // piece's animations - as many as it has: a new one, not written yet -
   // the effect the mouse is on (+1, 0 none), and how far its list is
   // scrolled, in pixels.
   B32            anims_open;
   F32            anims_w;
   B32            anims_has_sel;
   Deck_PlaceKind anims_sel_kind;
   U64            anims_sel_idx;
   U64            anims_sel_nth;
   U64            anims_hover;
   F32            anims_scroll;
   // A row held - the anims_drag_nth-th animation of a piece - where the
   // mouse was pressed on it, and whether it has moved far enough to be
   // dragged.
   B32            anims_drag;
   Deck_PlaceKind anims_drag_kind;
   U64            anims_drag_idx;
   U64            anims_drag_nth;
   F32            anims_drag_y0;
   B32            anims_drag_moved;
   // Animations played in the preview, from the pane: the anim_play_nth-th
   // of a piece's - as anim_play_override with anim_play_has_override, an
   // effect the mouse is on - or with anim_play_all all of the slide's from
   // press anim_play_from on, as presenting; on slide anim_play_slide_idx;
   // each a value of the UI layer's keyed by anim_play_count, a new one for
   // each play; and the pieces as far through them as they are, for the
   // preview's draw.
   B32            anim_playing;
   U64            anim_play_slide_idx;
   Deck_PlaceKind anim_play_kind;
   U64            anim_play_idx;
   U64            anim_play_nth;
   B32            anim_play_all;
   U32            anim_play_from;
   B32            anim_play_has_override;
   Deck_Anim      anim_play_override;
   U64            anim_play_count;
   View_Motions   anim_motions;

   // Crop mode, which the menu's "Crop..." starts (edit.c, "crop mode"),
   // for the crop_idx-th picture of slide crop_slide_idx, while the text is
   // as it was then (crop_edit_count). The picture is drawn whole, its
   // @crop off, at crop_full - in parts of the page: where all of it is
   // with the part it shows now where that is - and crop_keep is the part
   // of it to keep, in parts of it as shown (turned). crop_held: what the
   // mouse holds - 1 to 8 a side or a corner, 9 the part kept, 0 nothing -
   // with crop_keep and the mouse as they were when it took hold.
   // crop_put, crop_was: the picture's own place and crop, while it is
   // drawn whole (_Edit_PutCrop).
   B32          crop_open;
   U64          crop_idx;
   U64          crop_slide_idx;
   U64          crop_edit_count;
   Rng2F32      crop_full;
   Rng2F32      crop_keep;
   U32          crop_held;
   Rng2F32      crop_held_keep;
   Vec2F32      crop_held_mouse;
   B32          crop_put;
   Deck_Picture crop_was;

   // The pieces copied whole, on clip_arena, and the text put on the
   // system's clipboard for them: Ctrl+V pastes them as pieces while the
   // clipboard still has that text, else it is text again, the editor's.
   // Pasted on the slide they were copied from, each paste is a little
   // further down and right, so they are not over each other.
   Arena*         clip_arena;
   Edit_ClipPiece clip[VIEW_MAX_BOXES];
   U64            clip_count;
   String8        clip_text;
   U64            clip_slide_idx;
   U64            clip_paste_count;
};
global Edit_View g_edit_view;

// Edit_Input: the keys, the editor's among them. Edit_Build builds the whole
// screen in FrameWork's UI build: the text (the editor draws it, and has its
// mouse), the Format panel, the list of pictures, the status line, and the
// preview. Not interactive: drawn, but taking no clicks or wheel, as when the
// open screen is over it. Neither changes app state: what a key or a click
// does is pushed as a state op (edit.c's own, and look's, caret's, place's).
void Edit_Input(const App_State* app_state, StateOp_List* ops, Vec2F32 window_dim);
void Edit_Build(const App_State* app_state, StateOp_List* ops, Vec2F32 window_dim, B32 interactive);

// Which of the preview's pieces (g_edit_view.hits) a point is on, or -1:
// where pieces are over each other, the one drawn last.
S64 Edit_PreviewHitAt(Vec2F32 pos);

// Whether the piece of the preview's slide of kind and idx is picked whole
// (g_edit_view.picked_idxs) and still is: Delete takes it out. The caret is
// not drawn in a block or a title picked so.
B32 Edit_PieceIsPicked(const App_State* app_state, Deck_PlaceKind kind, U64 idx);
// A right-click on the preview's slide at pos, in pixels: its menu opens
// there. has_piece: on the piece of kind and idx, which is picked - alone,
// if it was not picked already. Not an op: the menu is the screen's own.
void Edit_OpenMenu(const App_State* app_state, Vec2F32 pos, B32 has_piece, Deck_PlaceKind kind, U64 idx);
// Whether any piece is picked, and still is.
B32 Edit_PickedIsGood(const App_State* app_state);
// After an op that changed the text for the pieces picked - moved or sized
// them - with was_good what Edit_PickedIsGood said before: they stay picked.
// For ops only.
void Edit_KeepPicked(App_State* app_state, B32 was_good);

// Writes a line that is about one piece of a slide - an @place, @size or
// @color line, for the idx-th picture or block of the body, or the title:
// over the one there is (old_line, with has_line), or as a new line next to
// the piece's own. Edit_TakeOutLine takes such a line out of the text, with
// its line ending. Both change the text: for ops only.
void Edit_PutLineFor(Editor_Editor* editor, Deck_Slide* slide, Deck_PlaceKind kind, U64 idx, B32 has_line, Rng1U64 old_line,
                     String8 line);
void Edit_TakeOutLine(Editor_Editor* editor, Rng1U64 line);

//- bgz: state ops, pushed with StateOp_<Name>(ops)
//
// Every way the edit screen changes app state. The first two, which other
// layers push, are said here; the rest above their functions in edit.c.

// An image or video file to put on the slide the cursor is on, copied into
// the deck's folder if it is not there: one dropped on the window, or
// picked from the list under an @ line (complete\complete.c). path: on
// ops->arena.
typedef struct Edit_DropPictureOpParams Edit_DropPictureOpParams;
struct Edit_DropPictureOpParams {
   String8 path;
   // With has_place, the picture is put there: place is in parts of the
   // page, and written as its @place line (the right-click menu's "Add a
   // picture or video", where the click was).
   B32     has_place;
   Rng2F32 place;
};
Edit_DropPictureOpParams* StateOp_Edit_DropPicture(StateOp_List* ops);

// The preview: a press on the slide at pos, as a click - to the letter of the
// words there, or the picture's name (keeps_mark: selecting from where the
// cursor was). picks: the press was on the piece of kind and idx away from
// its words - a picture, or the box of the title or a block - so the piece
// is picked whole as well (g_edit_view.picked_count). adds: Ctrl was down -
// the piece is added to those picked, or taken out of them, and the cursor
// does not move. picks_all: Shift was down with pieces picked - every piece
// of the kind of the first is picked.
typedef struct Edit_PreviewClickOpParams Edit_PreviewClickOpParams;
struct Edit_PreviewClickOpParams {
   Vec2F32        pos;
   B32            keeps_mark;
   B32            picks;
   B32            adds;
   B32            picks_all;
   // A click let go of with no drag, on one of several picked: it alone is
   // picked, as a click on it with none picked would.
   B32            picks_only;
   Deck_PlaceKind kind;
   U64            idx;
};
Edit_PreviewClickOpParams* StateOp_Edit_PreviewClick(StateOp_List* ops);

typedef struct Edit_TextPressOpParams Edit_TextPressOpParams;
struct Edit_TextPressOpParams {
   Editor_Box box;
   Vec2F32    pos;
   B32        keeps_mark;
};
Edit_TextPressOpParams* StateOp_Edit_TextPress(StateOp_List* ops);

typedef struct Edit_TextDragOpParams Edit_TextDragOpParams;
struct Edit_TextDragOpParams {
   Editor_Box box;
   Vec2F32    pos;
};
Edit_TextDragOpParams* StateOp_Edit_TextDrag(StateOp_List* ops);

typedef struct Edit_TextWheelOpParams Edit_TextWheelOpParams;
struct Edit_TextWheelOpParams {
   Editor_Box box;
   F32        notches;
};
Edit_TextWheelOpParams* StateOp_Edit_TextWheel(StateOp_List* ops);

void StateOp_Edit_ToggleFormat(StateOp_List* ops);

void StateOp_Edit_ToggleText(StateOp_List* ops);

void StateOp_Edit_ClosePictures(StateOp_List* ops);

void StateOp_Edit_Deselect(StateOp_List* ops);

typedef struct Edit_WrapOpParams Edit_WrapOpParams;
struct Edit_WrapOpParams {
   B32 is_code;
};
Edit_WrapOpParams* StateOp_Edit_Wrap(StateOp_List* ops);

void StateOp_Edit_MakeLink(StateOp_List* ops);

void StateOp_Edit_Save(StateOp_List* ops);

void StateOp_Edit_Present(StateOp_List* ops);

typedef struct Edit_MoveSlideOpParams Edit_MoveSlideOpParams;
struct Edit_MoveSlideOpParams {
   B32 to_later;
};
Edit_MoveSlideOpParams* StateOp_Edit_MoveSlide(StateOp_List* ops);

void StateOp_Edit_AddSlide(StateOp_List* ops);

typedef struct Edit_ReplacePictureOpParams Edit_ReplacePictureOpParams;
struct Edit_ReplacePictureOpParams {
   U64     idx;
   String8 path;
};
Edit_ReplacePictureOpParams* StateOp_Edit_ReplacePicture(StateOp_List* ops);

// One of the words of the slide's @video line put on or taken off: how its
// video plays. The slide's @video lines are written as one, under the line
// the slide starts with or above its # Title, or taken out when no word is
// left.
typedef enum Edit_VideoWord {
   Edit_VideoWord_Loop,
   Edit_VideoWord_Mute,
   Edit_VideoWord_Manual,
} Edit_VideoWord;
typedef struct Edit_ToggleVideoOpParams Edit_ToggleVideoOpParams;
struct Edit_ToggleVideoOpParams {
   Edit_VideoWord word;
};
Edit_ToggleVideoOpParams* StateOp_Edit_ToggleVideo(StateOp_List* ops);

// What the menu changes of a shape (an @shape line, deck.h).
typedef enum Edit_ShapeChange {
   Edit_ShapeChange_Color,   // to named_idx: a colour with a name, or DECK_NAMED_COLOR_COUNT for none - the theme's
   Edit_ShapeChange_Outline, // filled, or an outline only
   Edit_ShapeChange_Turn,    // a line's or an arrow's way, the next round
} Edit_ShapeChange;
typedef struct Edit_ChangeShapeOpParams Edit_ChangeShapeOpParams;
struct Edit_ChangeShapeOpParams {
   U64              idx; // of the slide showing's pictures
   Edit_ShapeChange change;
   U64              named_idx;
};
Edit_ChangeShapeOpParams* StateOp_Edit_ChangeShape(StateOp_List* ops);

typedef struct Edit_AddShapeOpParams Edit_AddShapeOpParams;
struct Edit_AddShapeOpParams {
   Deck_ShapeKind kind;
   Rng2F32        place; // in parts of the page
};
Edit_AddShapeOpParams* StateOp_Edit_AddShape(StateOp_List* ops);

typedef struct Edit_SetOpacityOpParams Edit_SetOpacityOpParams;
struct Edit_SetOpacityOpParams {
   Deck_PlaceKind kind;    // a picture (a video, a shape), a block of the body, or the title
   U64            idx;     // of the slide showing's pictures or blocks
   U32            percent; // 100: the line taken out
};
Edit_SetOpacityOpParams* StateOp_Edit_SetOpacity(StateOp_List* ops);

typedef struct Edit_SetStepOpParams Edit_SetStepOpParams;
struct Edit_SetStepOpParams {
   Deck_PlaceKind kind; // a picture (a video, a shape), a block of the body, or the title
   U64            idx;  // of the slide showing's pictures or blocks
   U32            step; // 0: the line taken out
};
Edit_SetStepOpParams* StateOp_Edit_SetStep(StateOp_List* ops);

typedef struct Edit_SetAnimOpParams Edit_SetAnimOpParams;
struct Edit_SetAnimOpParams {
   Deck_PlaceKind kind;   // a picture (a video, a shape), a block of the body, or the title
   U64            idx;    // of the slide showing's pictures or blocks
   U64            nth;    // which of the piece's animations; as many as it has: a new one
   B32            remove; // the nth taken out
   Deck_Anim      anim;   // its effect, side, click, after and speed
   // With has_at: where it plays among the others of its press, 0 first.
   // Without, it stays where it is.
   B32            has_at;
   U64            at;
};
Edit_SetAnimOpParams* StateOp_Edit_SetAnim(StateOp_List* ops);

void StateOp_Edit_ToggleStepBullets(StateOp_List* ops);

typedef struct Edit_SetTurnsOpParams Edit_SetTurnsOpParams;
struct Edit_SetTurnsOpParams {
   U64     idx;
   U32     turns; // quarter turns clockwise, 0 to 3. 0: the line taken out
   B32     has_place;
   Rng2F32 place; // its @place, in parts of the page, with has_place
};
Edit_SetTurnsOpParams* StateOp_Edit_SetTurns(StateOp_List* ops);

typedef struct Edit_SetFlipOpParams Edit_SetFlipOpParams;
struct Edit_SetFlipOpParams {
   U64 idx;
   B32 flip_x; // mirrored left to right
   B32 flip_y; // top to bottom. Neither: the line taken out
};
Edit_SetFlipOpParams* StateOp_Edit_SetFlip(StateOp_List* ops);

typedef struct Edit_SetCropOpParams Edit_SetCropOpParams;
struct Edit_SetCropOpParams {
   U64     idx;
   B32     has_crop; // 0: the line taken out
   Rng2F32 crop;     // in parts of the picture as the file has it
   B32     has_place;
   Rng2F32 place; // its @place, in parts of the page, with has_place
};
Edit_SetCropOpParams* StateOp_Edit_SetCrop(StateOp_List* ops);

typedef struct Edit_GoToNoteOpParams Edit_GoToNoteOpParams;
struct Edit_GoToNoteOpParams {
   B32 adds;
   U64 pos;
   U64 edit_count; // the editor's when pos was found
};
Edit_GoToNoteOpParams* StateOp_Edit_GoToNote(StateOp_List* ops);

// The words selected copied, cut, or what is on the clipboard put in their
// place: the text menu's, as Ctrl+C, Ctrl+X and Ctrl+V in the text are.
typedef enum Edit_WordsClip {
   Edit_WordsClip_Copy,
   Edit_WordsClip_Cut,
   Edit_WordsClip_Paste,
} Edit_WordsClip;
typedef struct Edit_ClipWordsOpParams Edit_ClipWordsOpParams;
struct Edit_ClipWordsOpParams {
   Edit_WordsClip clip;
};
Edit_ClipWordsOpParams* StateOp_Edit_ClipWords(StateOp_List* ops);

typedef struct Edit_SetLayoutOpParams Edit_SetLayoutOpParams;
struct Edit_SetLayoutOpParams {
   Deck_Layout layout;
};
Edit_SetLayoutOpParams* StateOp_Edit_SetLayout(StateOp_List* ops);

// What the slide menu does to the slide the cursor is on.
typedef enum Edit_SlideChange {
   Edit_SlideChange_Duplicate, // a copy of it after it, and the cursor in the copy
   Edit_SlideChange_Delete,    // its piece of the text taken out
   Edit_SlideChange_Board,     // a slide made a board (@canvas), or a board a slide
} Edit_SlideChange;
typedef struct Edit_ChangeSlideOpParams Edit_ChangeSlideOpParams;
struct Edit_ChangeSlideOpParams {
   Edit_SlideChange change;
};
Edit_ChangeSlideOpParams* StateOp_Edit_ChangeSlide(StateOp_List* ops);

// What a line of a block is, set from the menu: how it starts.
typedef enum Edit_LineKind {
   Edit_LineKind_Paragraph,
   Edit_LineKind_Bullet,      // "- "
   Edit_LineKind_InnerBullet, // "  - "
   Edit_LineKind_Heading,     // "## "
} Edit_LineKind;
typedef struct Edit_SetLineKindOpParams Edit_SetLineKindOpParams;
struct Edit_SetLineKindOpParams {
   Edit_LineKind kind;
};
Edit_SetLineKindOpParams* StateOp_Edit_SetLineKind(StateOp_List* ops);

typedef struct Edit_GoToSlideOpParams Edit_GoToSlideOpParams;
struct Edit_GoToSlideOpParams {
   U64 slide_idx;
};
Edit_GoToSlideOpParams* StateOp_Edit_GoToSlide(StateOp_List* ops);

typedef struct Edit_PutPictureOpParams Edit_PutPictureOpParams;
struct Edit_PutPictureOpParams {
   String8 name;
};
Edit_PutPictureOpParams* StateOp_Edit_PutPicture(StateOp_List* ops);

typedef struct Edit_FormatRowOpParams Edit_FormatRowOpParams;
struct Edit_FormatRowOpParams {
   U64 row_idx;
};
Edit_FormatRowOpParams* StateOp_Edit_FormatRow(StateOp_List* ops);

typedef struct Edit_PickPieceOpParams Edit_PickPieceOpParams;
struct Edit_PickPieceOpParams {
   Deck_PlaceKind kind;
   U64            idx;
};
Edit_PickPieceOpParams* StateOp_Edit_PickPiece(StateOp_List* ops);

typedef struct Edit_AddTextBoxOpParams Edit_AddTextBoxOpParams;
struct Edit_AddTextBoxOpParams {
   Rng2F32 rect;
};
Edit_AddTextBoxOpParams* StateOp_Edit_AddTextBox(StateOp_List* ops);

void StateOp_Edit_DeletePiece(StateOp_List* ops);

typedef struct Edit_CopyPiecesOpParams Edit_CopyPiecesOpParams;
struct Edit_CopyPiecesOpParams {
   B32 is_cut;
};
Edit_CopyPiecesOpParams* StateOp_Edit_CopyPieces(StateOp_List* ops);

void StateOp_Edit_PastePieces(StateOp_List* ops);

void StateOp_Edit_DuplicatePieces(StateOp_List* ops);

typedef struct Edit_OrderPiecesOpParams Edit_OrderPiecesOpParams;
struct Edit_OrderPiecesOpParams {
   B32 to_back;
};
Edit_OrderPiecesOpParams* StateOp_Edit_OrderPieces(StateOp_List* ops);

typedef struct Edit_SetBackgroundOpParams Edit_SetBackgroundOpParams;
struct Edit_SetBackgroundOpParams {
   B32 removes;
   U64 idx; // the picture made the background
};
Edit_SetBackgroundOpParams* StateOp_Edit_SetBackground(StateOp_List* ops);

void StateOp_Edit_LiftPieces(StateOp_List* ops);

typedef struct Edit_PickRectOpParams Edit_PickRectOpParams;
struct Edit_PickRectOpParams {
   Rng2F32 rect;
   B32     adds;
};
Edit_PickRectOpParams* StateOp_Edit_PickRect(StateOp_List* ops);
