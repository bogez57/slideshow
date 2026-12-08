////////////////////////////////
//~ bgz: the edit screen
//
// What a text deck opens on: its text on the left, in an editor, and on the
// right the slide the cursor is on, drawn as it will be presented and made
// again from the text at every change.
//
//    +---------------------------+------------------------------+
//    |                           |                              |
//    |  the text (editor.h)      |     +------------------+     |
//    |                           |     |  the slide the   |     |
//    |                           |     |  cursor is on    |     |
//    +---------------------------+     +------------------+     |
//    |  Format: what can be      |        Slide 3 of 9          |
//    |  written, a line each     |                              |
//    +---------------------------+   [1] [2] [3] [4] [5] ...    |
//    |  status                   |   every slide, small         |
//    +---------------------------+------------------------------+
//
// The Format panel is how the format is learned without leaving the program:
// every kind of line there is, as it is written, with what it does. Clicking
// one writes it into the text at the cursor, ready to be typed over. Its
// last two lines change something instead: the deck's theme and the layout
// of the slide the cursor is on, each to the next there is, by writing the
// @theme or @layout line.
//
// Clicking the picture line there opens, in the panel's place, the list of
// the pictures in the deck's folder, which scrolls: clicking one puts it on
// the slide. Dropping an image file on the window does the same, copying the
// file into the deck's folder first if it is not there.
//
// The Format panel, the list of pictures, the status line and the whole
// preview - the slide, everything over it, the caption, the small slides and
// the + - are built with the UI layer (Edit_Build, called from FrameWork's UI
// build), and take their own clicks and wheel there: see "the preview, in
// the UI layer" below. The slides are drawn by the boxes they are in (the
// view, as a box's custom draw), and so is the text (the editor, editor.h,
// which is also given the text box's press, drag and wheel). The keys are
// Edit_Input's, before the build: the screen's own, then the editor's.
//
// The slide in the preview is typed into: a click on its title or on a
// block of its words puts the cursor at the letter clicked, with a caret
// there on the slide, and a thin blue box around the room the words have
// (caret\caret.c). A click on a picture puts the cursor on its line, with
// the file's name selected, to be typed over, and a box around the picture.
// What the mouse is over is lit.
//
// The row of small slides under the preview is the whole deck: clicking one
// moves the cursor to that slide's first line, and the + at its end starts a
// new slide after the one showing. Alt+Left and Alt+Right move the slide
// showing a place earlier or later in the deck.
//
//    present          F5 (and F5 or Esc comes back)
//    save             Ctrl+S
//    format panel     F1 opens and closes it
//    more room        drag the edge between the text and the preview, or
//                     the top edge of the Format panel. A double click
//                     puts it back
//    the left side    Alt+[ puts the text, the Format panel and the status
//                     line away, and the preview has the window. Again, or
//                     F1, brings them back
//    animations       Alt+A opens and closes the Animations pane, at the
//                     preview's right
//    fullscreen      F11 or Alt+Return. Esc leaves it
//    the block        a line around the lines of the text that are the
//                     block of words the cursor is in: an @box begins the
//                     next
//    @ lines          type @ in the text: a list of what can be written,
//                     Tab or Return to take one (complete\complete.c)
//    the text's keys  as vim has them, in three modes (vim\vim.c). Esc is
//                     back to command mode
//    deselect         Esc: nothing selected, and no box in the preview
//    pictures         click the picture line under Format. Esc closes the list,
//                     the wheel or the scroll bar moves through it
//    edit a piece     click it in the preview, and type: the caret is on
//                     the slide, at the letter clicked (caret\caret.c)
//    move a piece     drag the picture or the body in the preview, or a
//                     corner of it to resize it (place\place.c)
//    the menu         right-click a piece, or the slide where nothing is:
//                     what can be done there, each with its key beside it.
//                     On words selected: bold and code, a size and a
//                     colour for them, a side for their lines, and their
//                     lines made bullets, a heading or plain. Where
//                     nothing is: the slide's own - a new one, a copy,
//                     deleted, made a board, and its layout
//    notes            the strip under the slide: click a note to go on
//                     typing it, "+ Add" for a new one. Esc when done
//    which side       Ctrl+Shift+L, E, R: the words against the left, in
//                     the middle, against the right (look\look.c)
//    add a text box   double-click the slide where nothing is: a box there.
//                     Or Ctrl and a drag, for one as large as the mouse
//                     makes it. Its words are selected, to be typed over. Left as it is, it goes again when something
//                     else is clicked
//    take a piece out click a picture, or the title or a block away from its
//                     words - where it is taken hold of - and press Delete
//                     or Backspace. Ctrl+Z brings it back
//    pick several     Ctrl+click adds a piece to those picked, or takes it
//                     out. Shift+click, with one picked, picks every piece
//                     of its kind - all the pictures, or all the blocks.
//                     Delete takes them all out, and a drag of one moves
//                     them all
//    copy pieces      with pieces picked, Ctrl+C copies them and Ctrl+X cuts
//                     them; Ctrl+V pastes them on the slide showing, picked.
//                     Ctrl+D puts a copy a little down and right
//    pick by a box    a drag on the slide where nothing is: every piece the
//                     box touches is picked, in place of those that were -
//                     or with them, with Shift held
//    front and back   Ctrl+Shift+] brings the pieces picked in front of the
//                     slide's other pictures, or other blocks, and
//                     Ctrl+Shift+[ sends them behind
//    line up, space   Ctrl+Shift and an arrow, C, M, H or V with several
//                     picked (place\place.c)
//    nudge pieces     the arrow keys with pieces picked move them a small
//                     step, Shift+arrow a larger one
//    size by wheel    Ctrl and the wheel over the title or a block: its
//                     words larger or smaller - those of all picked, over
//                     one of them (look\look.c)
//    a board          an @canvas slide: no edge, pieces anywhere, a block as
//                     tall as its words, not presented. The wheel moves the
//                     preview over it, sideways with Shift; Ctrl and the
//                     wheel zoom, about the mouse; the middle button held
//                     drags it. The right-click menu on open space puts it
//                     back over its page ("the board", below)
//    make a slide     Ctrl+Shift+N with pieces picked: they are taken off
//                     the slide - a board's ideas, most often - and written
//                     as a slide of their own at the deck's end
//    add a picture    drop an image or a video on the window: one more on the
//                     slide. With a picture selected - click it - that one
//                     is changed for it
//    add a shape      right-click the slide where nothing is: a rectangle, an
//                     oval, a line or an arrow there (@shape, deck.h). It
//                     moves and sizes as a picture does; its menu has its
//                     colour, outline only, and Turn for a line or an arrow
//    add a slide      click the + at the end of the row of small slides
//    move a slide     Alt+Left earlier, Alt+Right later
//    a slide's menu   right-click a small slide: a new one after it, a copy
//                     of it, it deleted, it made a board
//    bold, code       Ctrl+B and Ctrl+E: ** or ` around what is selected.
//                     Ctrl+B in insert mode only: else it is vim's
//    a link           Ctrl+K in insert mode, or "Make a link" on the menu of
//                     words selected: [words]() with the cursor in the (),
//                     for the address. Ctrl+click on a link's words on the
//                     slide opens it
//    size, colour    Ctrl+] and Ctrl+[ make the words the cursor is in
//                     larger and smaller, and the Format panel's @size and
//                     @color lines have the rest to click (look\look.c)
//    open             Ctrl+O: the open screen (open\open.c). Or drop a folder
//                     or a text deck on the window
//
// The editor's own keys are in editor.c.

////////////////////////////////
//~ bgz: the format panel's lines

typedef struct _Edit_FormatRow _Edit_FormatRow;
struct _Edit_FormatRow {
   String8 syntax;       // as shown
   String8 what;         // what it does
   String8 insert;       // what a click writes
   U64     select_start; // the part of insert left selected, to type over
   U64     select_end;
   U32     action;       // an _Edit_FormatAction: what a click does, if not write insert
};

enum {
   _Edit_FormatAction_Insert,
   _Edit_FormatAction_Pictures, // opens the list of pictures
   _Edit_FormatAction_Theme,    // gives the deck the next theme
   _Edit_FormatAction_Layout,   // gives the slide the next layout
   _Edit_FormatAction_Wrap,     // puts insert before and after the selection (Editor_WrapSelection)
   _Edit_FormatAction_Size,     // nothing by itself: the row has smaller, larger and usual to click (look\look.c)
   _Edit_FormatAction_Color,    // nothing by itself: the row has the colours to click
   _Edit_FormatAction_Align,    // nothing by itself: the row has the sides to click
   _Edit_FormatAction_Link,     // the selection made a link (_Edit_MakeLink)
};

PRIVATE _Edit_FormatRow _edit_format_rows[] = {
    {Str8LitComp("# Title"), Str8LitComp("starts a new slide, with a title"), Str8LitComp("# Title"), 2, 7},
    {Str8LitComp("---"), Str8LitComp("starts a new slide with no title. @slide is the same"), Str8LitComp("---\n"), 4, 4},
    {Str8LitComp("@canvas"), Str8LitComp("starts a board: no edge, anything anywhere, not presented"), Str8LitComp("@canvas\n"), 8, 8},
    {Str8LitComp("## Heading"), Str8LitComp("a heading inside the slide"), Str8LitComp("## Heading"), 3, 10},
    {Str8LitComp("- point"), Str8LitComp("a bullet. Tab moves it in"), Str8LitComp("- point"), 2, 7},
    {Str8LitComp("  - point"), Str8LitComp("an inner bullet. Shift+Tab moves it out"), Str8LitComp("  - point"), 4, 9},
    {Str8LitComp("![](picture.png)"), Str8LitComp("a picture or video on the slide. Click to pick one"), Str8LitComp("![](picture.png)"), 4, 15, _Edit_FormatAction_Pictures},
    {Str8LitComp("Any other line"), Str8LitComp("a paragraph. An empty line adds room"), Str8LitComp("Text"), 0, 4},
    {Str8LitComp("**bold**"), Str8LitComp("bold words. Select some first, or Ctrl+B"), Str8LitComp("**"), 0, 0, _Edit_FormatAction_Wrap},
    {Str8LitComp("`code`"), Str8LitComp("words as code. Select some first, or Ctrl+E"), Str8LitComp("`"), 0, 0, _Edit_FormatAction_Wrap},
    {Str8LitComp("[words](address)"), Str8LitComp("a link: a web address or a file. Select words first, or Ctrl+K"), Str8LitComp(""), 0, 0, _Edit_FormatAction_Link},
    {Str8LitComp("@note Say this"), Str8LitComp("a note to yourself. N shows notes while presenting"), Str8LitComp("@note Say this"), 6, 14},
    {Str8LitComp("@box"), Str8LitComp("another block of words on the slide, to drag on its own"), Str8LitComp("@box\nText"), 5, 9},
    {Str8LitComp("@video loop"), Str8LitComp("how the slide's video plays: loop, mute, manual"), Str8LitComp("@video loop"), 7, 11},
    {Str8LitComp("@step bullets"), Str8LitComp("presenting, the slide's bullets come in one press at a time"), Str8LitComp("@step bullets"), 6, 13},
    // What these five do is said in Edit_Build, with what the deck, the slide and the words have now.
    {Str8LitComp("@size"), Str8LitComp(""), Str8LitComp(""), 0, 0, _Edit_FormatAction_Size},
    {Str8LitComp("@color"), Str8LitComp(""), Str8LitComp(""), 0, 0, _Edit_FormatAction_Color},
    {Str8LitComp("@align"), Str8LitComp(""), Str8LitComp(""), 0, 0, _Edit_FormatAction_Align},
    {Str8LitComp("@theme"), Str8LitComp(""), Str8LitComp(""), 0, 0, _Edit_FormatAction_Theme},
    {Str8LitComp("@layout"), Str8LitComp(""), Str8LitComp(""), 0, 0, _Edit_FormatAction_Layout},
};

////////////////////////////////
//~ bgz: layout

// The least width, in units, a divider leaves the side it is dragged
// toward, and how wide the strip is that takes hold of one.
#define _EDIT_SPLIT_LEAST 240.0f
#define _EDIT_SPLIT_GRIP  7.0f

// Where everything on the screen is, for a window of a size. Input and
// drawing both ask, and get the same answer.
typedef struct _Edit_Layout _Edit_Layout;
struct _Edit_Layout {
   F32 ui; // how many pixels a unit of the sizes below is

   Editor_Box  editor_box;
   Rng2F32 format_header; // always there: clicking it opens and closes the panel
   Rng2F32 format_rows;   // zero when the panel is closed
   F32     format_row_h;
   Rng2F32 status;
   Rng2F32 preview;       // the right side, all of it
   Rng2F32 anims;         // the Animations pane, at the preview's right over the small slides. Zero when closed, and for a board
   Rng2F32 page;          // the slide, in the preview
   B32     is_board;      // the slide is a board: its page is wherever it was moved to, any size
   Rng2F32 board;         // what the slide is drawn in: its page - or, for a board, the preview down to the caption
   Rng2F32 board_base;    // a board's page with nothing moved: where a slide's is
   Rng2F32 caption;       // under the slide
   Rng2F32 notes;         // the slide's notes, over the small slides. Zero for a board, and in a window too short for it
   Rng2F32 thumbs;        // the row of small slides, along the bottom
   Rng2F32 add_slide;     // the + at the row's right end
   Vec2F32 thumb_dim;     // the size of one
   F32     thumb_gap;     // between two

   F32 ui_px;   // the size of text that is not the editor's
   F32 mono_px; // the editor's
};

// A board's page, where the window was moved to over it: base is the page
// with nothing moved, where a slide's is.
PRIVATE Rng2F32
_Edit_BoardPage(Rng2F32 base) {
   B32     is_moved = (g_edit_view.board_zoom > 0);
   F32     zoom = is_moved ? g_edit_view.board_zoom : 1.0f;
   Vec2F32 at = is_moved ? g_edit_view.board_at : V2F32(0.5f, 0.5f);
   Vec2F32 dim = Dim2F32(base);
   Vec2F32 middle = V2F32(base.min.x + dim.x * 0.5f, base.min.y + dim.y * 0.5f);
   F32     x = (F32)(S32)(middle.x - at.x * dim.x * zoom);
   F32     y = (F32)(S32)(middle.y - at.y * dim.y * zoom);
   return R2F32P(x, y, x + dim.x * zoom, y + dim.y * zoom);
}

// How tall the strip of the slide's notes is, under the slide. In UI units.
#define _EDIT_NOTES_H 74.0f

// How wide the Animations pane is, as it opens and at the least. In UI units.
#define _EDIT_ANIMS_W       400.0f
#define _EDIT_ANIMS_LEAST_W 300.0f

PRIVATE _Edit_Layout
_Edit_LayoutFromWindowDim(const App_State* app_state, Vec2F32 window_dim) {
   _Edit_Layout result = {0};

   F32 ui = UIBuild_Scale(window_dim);
   result.ui = ui;
   result.ui_px = (F32)(S32)(15.0f * ui);
   result.mono_px = (F32)(S32)(17.0f * ui);

   // The text has a little under half the window, within reason at the ends
   // - or what the divider was dragged to, with room left on both sides.
   F32 left_w = window_dim.x * 0.44f;
   left_w = Clamp(Min(380.0f * ui, window_dim.x), left_w, 900.0f * ui);
   if (g_edit_view.split_x > 0) {
      F32 least = Min(_EDIT_SPLIT_LEAST * ui, window_dim.x * 0.5f);
      left_w = Clamp(least, window_dim.x * g_edit_view.split_x, window_dim.x - least);
   }
   left_w = (F32)(S32)left_w;
   // Alt+[ puts the whole left side away, and the preview has the window.
   if (app_state->hide_text) {
      left_w = 0;
   }

   F32 status_h = (F32)(S32)(30.0f * ui);
   F32 header_h = (F32)(S32)(30.0f * ui);
   F32 row_h = (F32)(S32)(26.0f * ui);
   // All the format's lines if they fit, but the text keeps at least half
   // the window: in a short one the lines give way, two at the least, and
   // scroll (Edit_Build).
   F32 rows_h = 0;
   if (app_state->show_format) {
      F32 all_rows_h = row_h * (F32)ArrayCount(_edit_format_rows) + 8.0f * ui;
      F32 room_h = window_dim.y * 0.5f - header_h - status_h;
      rows_h = Min(all_rows_h, Max(room_h, row_h * 2.0f + 8.0f * ui));
      // Or what the divider over the panel was dragged to: a line at the
      // least, all of them at the most, and a few rows left for the text.
      if (g_edit_view.split_format > 0) {
         F32 most = Max(window_dim.y - header_h - status_h - result.mono_px * 4.0f, row_h + 8.0f * ui);
         rows_h = Clamp(row_h + 8.0f * ui, window_dim.y * g_edit_view.split_format, Min(all_rows_h, most));
         rows_h = (F32)(S32)rows_h;
      }
   }

   F32 status_y = window_dim.y - status_h;
   F32 rows_y = status_y - rows_h;
   F32 header_y = rows_y - header_h;

   result.editor_box.rect = R2F32P(0, 0, left_w, Max(header_y, 0));
   result.editor_box.font = app_state->fonts.mono;
   result.editor_box.px = result.mono_px;
   result.format_header = R2F32P(0, header_y, left_w, rows_y);
   if (app_state->show_format) {
      result.format_rows = R2F32P(0, rows_y, left_w, status_y);
   }
   result.format_row_h = row_h;
   result.status = R2F32P(0, status_y, left_w, window_dim.y);

   result.preview = R2F32P(left_w, 0, window_dim.x, window_dim.y);
   F32 pad = 28.0f * ui;
   F32 caption_h = 40.0f * ui;

   result.thumb_dim.y = (F32)(S32)(76.0f * ui);
   result.thumb_dim.x = (F32)(S32)(result.thumb_dim.y * VIEW_PAGE_W / VIEW_PAGE_H);
   result.thumb_gap = (F32)(S32)(10.0f * ui);
   F32 thumbs_y = window_dim.y - pad * 0.6f - result.thumb_dim.y;
   if (window_dim.x - pad > left_w + pad && thumbs_y > 0) {
      // The + has the right end, and the small slides what is left of it.
      F32 add_w = (F32)(S32)(result.thumb_dim.y * 0.6f);
      F32 add_x = Max(window_dim.x - pad - add_w, left_w + pad);
      result.add_slide = R2F32P(add_x, thumbs_y, window_dim.x - pad, thumbs_y + result.thumb_dim.y);
      result.thumbs = R2F32P(left_w + pad, thumbs_y, Max(add_x - result.thumb_gap, left_w + pad),
                             thumbs_y + result.thumb_dim.y);
   }

   Rng2F32 page_room = R2F32P(left_w + pad, pad, window_dim.x - pad, thumbs_y - caption_h);
   // The slide's notes have a strip over the small slides, out of the
   // page's room - where there is enough of it, and not under a board,
   // which is not presented and has all the room. So has the Animations
   // pane, at the right, out of the page's room and the notes'.
   {
      Deck_Deck* deck = app_state->deck;
      B32        on_board = (deck != 0 && app_state->slide_idx < deck->slide_count && deck->slides[app_state->slide_idx].is_canvas);
      F32        anims_w = (F32)(S32)Clamp(_EDIT_ANIMS_LEAST_W * ui, ((g_edit_view.anims_w > 0) ? g_edit_view.anims_w : _EDIT_ANIMS_W) * ui,
                                           Max((window_dim.x - left_w) * 0.5f, _EDIT_ANIMS_LEAST_W * ui));
      if (g_edit_view.anims_open && !on_board && thumbs_y > 0 && window_dim.x - left_w - anims_w > 200.0f * ui) {
         result.anims = R2F32P(window_dim.x - anims_w, 0, window_dim.x, thumbs_y - pad * 0.4f);
         page_room.max.x = result.anims.min.x - pad;
      }
      F32        notes_h = (F32)(S32)(_EDIT_NOTES_H * ui);
      F32        notes_gap = (F32)(S32)(8.0f * ui);
      if (!on_board && page_room.max.x > page_room.min.x && Dim2F32(page_room).y - notes_h - notes_gap > 240.0f * ui) {
         result.notes = R2F32P(page_room.min.x, thumbs_y - notes_gap - notes_h, page_room.max.x, thumbs_y - notes_gap);
         page_room.max.y -= notes_h + notes_gap;
      }
   }
   if (page_room.max.x > page_room.min.x && page_room.max.y > page_room.min.y) {
      result.page = View_PageRectFromRect(page_room);
      result.board = result.page;
      result.board_base = result.page;
      result.caption = R2F32P(result.page.min.x, result.page.max.y, result.page.max.x, result.page.max.y + caption_h);

      // A board has all of the preview over the caption, and its page is
      // where the window was moved to over it (_Edit_BoardInput).
      Deck_Deck* deck = app_state->deck;
      if (deck != 0 && app_state->slide_idx < deck->slide_count && deck->slides[app_state->slide_idx].is_canvas) {
         result.is_board = 1;
         result.page = _Edit_BoardPage(result.board_base);
         result.board = R2F32P(left_w + 1.0f, 0, window_dim.x, thumbs_y - caption_h);
         result.caption = R2F32P(result.board.min.x, result.board.max.y, result.board.max.x, result.board.max.y + caption_h);
      }
   }

   return result;
}

// Where a slide's small picture is in the row. With more slides than fit, the
// row shows the ones around the slide showing - as far as the ends of the
// deck allow - and always whole ones. A slide that is not in the row gets a
// zero rect.
PRIVATE Rng2F32
_Edit_ThumbRect(_Edit_Layout* layout, U64 slide_count, U64 slide_showing, U64 slide_idx) {
   Rng2F32 result = {0};

   F32 step = layout->thumb_dim.x + layout->thumb_gap;
   F32 row_w = Dim2F32(layout->thumbs).x;
   if (row_w >= layout->thumb_dim.x && step > 0) {
      U64 fit_count = (U64)((row_w + layout->thumb_gap) / step);
      U64 first = 0;
      if (slide_count > fit_count) {
         first = (slide_showing > fit_count / 2) ? slide_showing - fit_count / 2 : 0;
         first = Min(first, slide_count - fit_count);
      }

      if (slide_idx >= first && slide_idx < first + fit_count) {
         F32 x = (F32)(S32)(layout->thumbs.min.x + step * (F32)(slide_idx - first));
         result = R2F32P(x, layout->thumbs.min.y, x + layout->thumb_dim.x, layout->thumbs.max.y);
      }
   }

   return result;
}

// The rest of the edit screen, in the order it was written: each part uses
// only what is above it.
#include "edit_pieces.c"
#include "edit_ops.c"
#include "edit_crop.c"
#include "edit_view.c"
