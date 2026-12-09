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
// the + - are built with the UI layer (EditScreen_Build, called from FrameWork's UI
// build), and take their own clicks and wheel there: see "the preview, in
// the UI layer" below. The slides are drawn by the boxes they are in (the
// view, as a box's custom draw), and so is the text (the editor, editor.h,
// which is also given the text box's press, drag and wheel). The keys are
// EditScreen_Input's, before the build: the screen's own, then the editor's.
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
//                     the middle, against the right (text_style\text_style.c)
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
//    paste a picture  Ctrl+V with a picture on the clipboard and no text (a
//                     screenshot): it goes into the deck's folder and on the
//                     slide the cursor is on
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
//                     one of them (text_style\text_style.c). Ctrl with + and
//                     -, for a touchpad, size the words the cursor is in
//    a board          an @canvas slide: no edge, pieces anywhere, a block as
//                     tall as its words, not presented. The wheel moves the
//                     preview over it, sideways with Shift; Ctrl and the
//                     wheel zoom, about the mouse, and Ctrl with + and -;
//                     the middle button held drags it. The right-click menu
//                     on open space puts it back over its page ("the
//                     board", below)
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
//                     @color lines have the rest to click (text_style\text_style.c)
//    open             Ctrl+O: the open screen (open\open.c). Or drop a folder
//                     or a text deck on the window
//
// The editor's own keys are in editor.c.

////////////////////////////////
//~ bgz: the format panel's lines

typedef struct _EditScreen_FormatRow _EditScreen_FormatRow;
struct _EditScreen_FormatRow {
   String8 syntax;       // as shown
   String8 what;         // what it does
   String8 insert;       // what a click writes
   U64     select_start; // the part of insert left selected, to type over
   U64     select_end;
   U32     action;       // an _EditScreen_FormatAction: what a click does, if not write insert
};

enum {
   _EditScreen_FormatAction_Insert,
   _EditScreen_FormatAction_Pictures, // opens the list of pictures
   _EditScreen_FormatAction_Theme,    // gives the deck the next theme
   _EditScreen_FormatAction_Layout,   // gives the slide the next layout
   _EditScreen_FormatAction_Wrap,     // puts insert before and after the selection (Editor_WrapSelection)
   _EditScreen_FormatAction_Size,     // nothing by itself: the row has smaller, larger and usual to click (text_style\text_style.c)
   _EditScreen_FormatAction_Color,    // nothing by itself: the row has the colours to click
   _EditScreen_FormatAction_Align,    // nothing by itself: the row has the sides to click
   _EditScreen_FormatAction_Link,     // the selection made a link (_EditScreen_MakeLink)
};

PRIVATE _EditScreen_FormatRow _edit_screen_format_rows[] = {
    {Str8LitComp("# Title"), Str8LitComp("starts a new slide, with a title"), Str8LitComp("# Title"), 2, 7},
    {Str8LitComp("---"), Str8LitComp("starts a new slide with no title. @slide is the same"), Str8LitComp("---\n"), 4, 4},
    {Str8LitComp("@canvas"), Str8LitComp("starts a board: no edge, anything anywhere, not presented"), Str8LitComp("@canvas\n"), 8, 8},
    {Str8LitComp("## Heading"), Str8LitComp("a heading inside the slide"), Str8LitComp("## Heading"), 3, 10},
    {Str8LitComp("- point"), Str8LitComp("a bullet. Tab moves it in"), Str8LitComp("- point"), 2, 7},
    {Str8LitComp("  - point"), Str8LitComp("an inner bullet. Shift+Tab moves it out"), Str8LitComp("  - point"), 4, 9},
    {Str8LitComp("1. point"), Str8LitComp("a numbered bullet. The numbers count on by themselves"), Str8LitComp("1. point"), 3, 8},
    {Str8LitComp("![](picture.png)"), Str8LitComp("a picture or video on the slide. Click to pick one"), Str8LitComp("![](picture.png)"), 4, 15, _EditScreen_FormatAction_Pictures},
    {Str8LitComp("Any other line"), Str8LitComp("a paragraph. An empty line adds room"), Str8LitComp("Text"), 0, 4},
    {Str8LitComp("**bold**"), Str8LitComp("bold words. Select some first, or Ctrl+B"), Str8LitComp("**"), 0, 0, _EditScreen_FormatAction_Wrap},
    {Str8LitComp("`code`"), Str8LitComp("words as code. Select some first, or Ctrl+E"), Str8LitComp("`"), 0, 0, _EditScreen_FormatAction_Wrap},
    {Str8LitComp("[words](address)"), Str8LitComp("a link: a web address or a file. Select words first, or Ctrl+K"), Str8LitComp(""), 0, 0, _EditScreen_FormatAction_Link},
    {Str8LitComp("@note Say this"), Str8LitComp("a note to yourself. N shows notes while presenting"), Str8LitComp("@note Say this"), 6, 14},
    {Str8LitComp("@box"), Str8LitComp("another block of words on the slide, to drag on its own"), Str8LitComp("@box\nText"), 5, 9},
    {Str8LitComp("@video loop"), Str8LitComp("how the slide's video plays: loop, mute, manual"), Str8LitComp("@video loop"), 7, 11},
    {Str8LitComp("@step bullets"), Str8LitComp("presenting, the slide's bullets come in one press at a time"), Str8LitComp("@step bullets"), 6, 13},
    // What these five do is said in EditScreen_Build, with what the deck, the slide and the words have now.
    {Str8LitComp("@size"), Str8LitComp(""), Str8LitComp(""), 0, 0, _EditScreen_FormatAction_Size},
    {Str8LitComp("@color"), Str8LitComp(""), Str8LitComp(""), 0, 0, _EditScreen_FormatAction_Color},
    {Str8LitComp("@align"), Str8LitComp(""), Str8LitComp(""), 0, 0, _EditScreen_FormatAction_Align},
    {Str8LitComp("@theme"), Str8LitComp(""), Str8LitComp(""), 0, 0, _EditScreen_FormatAction_Theme},
    {Str8LitComp("@layout"), Str8LitComp(""), Str8LitComp(""), 0, 0, _EditScreen_FormatAction_Layout},
};

////////////////////////////////
//~ bgz: layout

// The least width, in units, a divider leaves the side it is dragged
// toward, and how wide the strip is that takes hold of one.
#define _EDIT_SCREEN_SPLIT_LEAST 240.0f
#define _EDIT_SCREEN_SPLIT_GRIP  7.0f

// Where everything on the screen is, for a window of a size. Input and
// drawing both ask, and get the same answer.
typedef struct _EditScreen_Layout _EditScreen_Layout;
struct _EditScreen_Layout {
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
_EditScreen_BoardPage(Rng2F32 base) {
   B32     is_moved = (g_edit_screen_view.board_zoom > 0);
   F32     zoom = is_moved ? g_edit_screen_view.board_zoom : 1.0f;
   Vec2F32 at = is_moved ? g_edit_screen_view.board_at : V2F32(0.5f, 0.5f);
   Vec2F32 dim = Dim2F32(base);
   Vec2F32 middle = V2F32(base.min.x + dim.x * 0.5f, base.min.y + dim.y * 0.5f);
   F32     x = (F32)(S32)(middle.x - at.x * dim.x * zoom);
   F32     y = (F32)(S32)(middle.y - at.y * dim.y * zoom);
   return R2F32P(x, y, x + dim.x * zoom, y + dim.y * zoom);
}

// How tall the strip of the slide's notes is, under the slide. In UI units.
#define _EDIT_SCREEN_NOTES_H 74.0f

// How wide the Animations pane is, as it opens and at the least. In UI units.
#define _EDIT_SCREEN_ANIMS_W       400.0f
#define _EDIT_SCREEN_ANIMS_LEAST_W 300.0f

PRIVATE _EditScreen_Layout
_EditScreen_LayoutFromWindowDim(const App_State* app_state, Vec2F32 window_dim) {
   _EditScreen_Layout result = {0};

   F32 ui = UIBuild_Scale(window_dim);
   result.ui = ui;
   result.ui_px = (F32)(S32)(15.0f * ui);
   result.mono_px = (F32)(S32)(17.0f * ui);

   // The text has a little under half the window, within reason at the ends
   // - or what the divider was dragged to, with room left on both sides.
   F32 left_w = window_dim.x * 0.44f;
   left_w = Clamp(Min(380.0f * ui, window_dim.x), left_w, 900.0f * ui);
   if (g_edit_screen_view.split_x > 0) {
      F32 least = Min(_EDIT_SCREEN_SPLIT_LEAST * ui, window_dim.x * 0.5f);
      left_w = Clamp(least, window_dim.x * g_edit_screen_view.split_x, window_dim.x - least);
   }
   left_w = (F32)(S32)left_w;
   // Alt+[ puts the whole left side away, and the preview has the window.
   if (app_state->edit_screen.hide_text) {
      left_w = 0;
   }

   F32 status_h = (F32)(S32)(30.0f * ui);
   F32 header_h = (F32)(S32)(30.0f * ui);
   F32 row_h = (F32)(S32)(26.0f * ui);
   // All the format's lines if they fit, but the text keeps at least half
   // the window: in a short one the lines give way, two at the least, and
   // scroll (EditScreen_Build).
   F32 rows_h = 0;
   if (app_state->edit_screen.show_format) {
      F32 all_rows_h = row_h * (F32)ArrayCount(_edit_screen_format_rows) + 8.0f * ui;
      F32 room_h = window_dim.y * 0.5f - header_h - status_h;
      rows_h = Min(all_rows_h, Max(room_h, row_h * 2.0f + 8.0f * ui));
      // Or what the divider over the panel was dragged to: a line at the
      // least, all of them at the most, and a few rows left for the text.
      if (g_edit_screen_view.split_format > 0) {
         F32 most = Max(window_dim.y - header_h - status_h - result.mono_px * 4.0f, row_h + 8.0f * ui);
         rows_h = Clamp(row_h + 8.0f * ui, window_dim.y * g_edit_screen_view.split_format, Min(all_rows_h, most));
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
   if (app_state->edit_screen.show_format) {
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
      F32        anims_w = (F32)(S32)Clamp(_EDIT_SCREEN_ANIMS_LEAST_W * ui, ((g_edit_screen_view.anims_w > 0) ? g_edit_screen_view.anims_w : _EDIT_SCREEN_ANIMS_W) * ui,
                                           Max((window_dim.x - left_w) * 0.5f, _EDIT_SCREEN_ANIMS_LEAST_W * ui));
      if (g_edit_screen_view.anims_open && !on_board && thumbs_y > 0 && window_dim.x - left_w - anims_w > 200.0f * ui) {
         result.anims = R2F32P(window_dim.x - anims_w, 0, window_dim.x, thumbs_y - pad * 0.4f);
         page_room.max.x = result.anims.min.x - pad;
      }
      F32        notes_h = (F32)(S32)(_EDIT_SCREEN_NOTES_H * ui);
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
      // where the window was moved to over it (_EditScreen_BoardInput).
      Deck_Deck* deck = app_state->deck;
      if (deck != 0 && app_state->slide_idx < deck->slide_count && deck->slides[app_state->slide_idx].is_canvas) {
         result.is_board = 1;
         result.page = _EditScreen_BoardPage(result.board_base);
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
_EditScreen_ThumbRect(_EditScreen_Layout* layout, U64 slide_count, U64 slide_showing, U64 slide_idx) {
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


////////////////////////////////
//~ bgz: slides, as pieces of the text
//
// A slide's piece of the text is from its text_pos to the next slide's: its
// # Title or --- line and everything under it. What is above the first
// slide - @theme and other lines that are about the deck, empty lines - is
// no slide's, and stays where it is when slides move. The deck has to be of
// the text as it is: FR_SyncDeck first.

PRIVATE Rng1U64
_EditScreen_TextRangeFromSlide(Editor_Editor* editor, Deck_Deck* deck, U64 slide_idx) {
   Rng1U64 result = R1U64(0, editor->size);
   if (slide_idx < deck->slide_count) {
      result.min = Min(deck->slides[slide_idx].text_pos, editor->size);
      if (slide_idx + 1 < deck->slide_count) {
         result.max = Clamp(result.min, deck->slides[slide_idx + 1].text_pos, editor->size);
      }
   }
   return result;
}

// Starts a slide after slide_idx - or the deck's first, if it has none -
// with its title selected, to be typed over.
PRIVATE void
_EditScreen_AddSlideAfter(Editor_Editor* editor, Deck_Deck* deck, U64 slide_idx) {
   U64     at = _EditScreen_TextRangeFromSlide(editor, deck, slide_idx).max;
   String8 text = Editor_Text(editor);
   Temp    scratch = ScratchBegin(0, 0);

   // On a line of its own: the slide before may end without a line ending,
   // and the slide after has to start on its own line too. And with an
   // empty line between it and each of its neighbours, as slides are
   // written: the one before, at the end of the text, often ends with no
   // empty line after it, and the one after starts right at the end of
   // what is added - "# Title" and "# Next" on lines one under the other
   // read as one block.
   B32         needs_line_before = (at > 0 && text.str[at - 1] != '\n');
   B32         needs_empty_before = (at > 0 && !(at > 1 && text.str[at - 1] == '\n' && text.str[at - 2] == '\n'));
   B32         needs_empty_after = (at < text.size);
   String8     before = needs_line_before ? Str8Lit("\n\n") : needs_empty_before ? Str8Lit("\n") : Str8Lit("");
   String8     added = PushStr8F(scratch.arena, "%S# Title\n%s", before, needs_empty_after ? "\n" : "");
   Editor_ReplaceRange(editor, at, at, added);

   U64 title_start = at + before.size + 2;
   Editor_SetCursor(editor, title_start + 5);
   editor->mark = title_start;

   ScratchEnd(scratch);
}

// Moves slide_idx a place later in the deck, or earlier: its piece of the
// text and its neighbour's change places, as one step to undo. The cursor
// stays where it was in the slide. 0 if there is no place to move it to.
PRIVATE B32
_EditScreen_MoveSlide(Editor_Editor* editor, Deck_Deck* deck, U64 slide_idx, B32 to_later) {
   B32 result = 0;

   // Either way two slides next to each other change places: first, second.
   U64 first_idx = to_later ? slide_idx : slide_idx - 1;
   if (slide_idx < deck->slide_count && (to_later ? slide_idx + 1 < deck->slide_count : slide_idx > 0)) {
      Temp    scratch = ScratchBegin(0, 0);
      String8 text = Editor_Text(editor);
      Rng1U64 first_range = _EditScreen_TextRangeFromSlide(editor, deck, first_idx);
      Rng1U64 second_range = _EditScreen_TextRangeFromSlide(editor, deck, first_idx + 1);
      String8 first = Str8Substr(text, first_range);
      String8 second = Str8Substr(text, second_range);

      // The deck's first slide can start without a # Title or a --- : there
      // is nothing before it to be told from. Anywhere else it would be read
      // as more of the slide before, so it is given a --- to start with.
      B32 first_starts_itself = 0;
      for (U64 i = 0; i < first.size; i += 1) {
         if (first.str[i] != ' ' && first.str[i] != '\t' && first.str[i] != '\n') {
            first_starts_itself = (first.str[i] == '#' || first.str[i] == '-');
            if (first.str[i] == '@') {
               first_starts_itself = (Str8Match(Str8Prefix(Str8Skip(first, i), 6), Str8Lit("@slide"), StringMatchFlag_CaseInsensitive) ||
                                      Str8Match(Str8Prefix(Str8Skip(first, i), 7), Str8Lit("@canvas"), StringMatchFlag_CaseInsensitive) ||
                                      // Lines about the slide above its # Title: the deck reads them as its start.
                                      deck->slides[first_idx].title_range.max != 0);
            }
            if (first.str[i] == '-') {
               // A --- line, and not a bullet.
               U64 dash_count = 0;
               while (i + dash_count < first.size && first.str[i + dash_count] == '-') dash_count += 1;
               U64 after = i + dash_count;
               while (after < first.size && (first.str[after] == ' ' || first.str[after] == '\t')) after += 1;
               first_starts_itself = (dash_count >= 3 && (after == first.size || first.str[after] == '\n'));
            } else if (first.str[i] == '#') {
               // A # Title, and not a ## Heading.
               first_starts_itself = !(i + 1 < first.size && first.str[i + 1] == '#');
            }
            break;
         }
      }
      if (first.size == 0) {
         first_starts_itself = 1;
      }

      // What the two say change places, and the empty lines after each stay
      // where they were: the room between the slides is the text's, not
      // either slide's. Moved whole, the last slide - which usually ends
      // with no empty line, at the end of the text - would come up hard
      // under the one it moves above, and take that one's empty lines down
      // to the end of the text with it.
      U64 first_words = first.size;
      while (first_words > 0 && (first.str[first_words - 1] == '\n' || first.str[first_words - 1] == '\r' ||
                                 first.str[first_words - 1] == ' ' || first.str[first_words - 1] == '\t')) {
         first_words -= 1;
      }
      U64 second_words = second.size;
      while (second_words > 0 && (second.str[second_words - 1] == '\n' || second.str[second_words - 1] == '\r' ||
                                  second.str[second_words - 1] == ' ' || second.str[second_words - 1] == '\t')) {
         second_words -= 1;
      }
      String8 first_gap = Str8Skip(first, first_words);
      String8 second_gap = Str8Skip(second, second_words);
      // A slide that had nothing after it - the last, with no line ending -
      // is followed by one now.
      if (first_gap.size == 0 || first_gap.str[0] != '\n') {
         first_gap = PushStr8F(scratch.arena, "\n%S", first_gap);
      }
      String8 middle = PushStr8F(scratch.arena, "%S%s", first_gap, first_starts_itself ? "" : "---\n");
      String8 swapped = PushStr8F(scratch.arena, "%S%S%S%S", Str8Prefix(second, second_words), middle, Str8Prefix(first, first_words),
                                  second_gap);

      // Where the cursor was in the slide that was asked to be moved: in
      // what it says, at most at the end of that.
      Rng1U64 moved_range = to_later ? first_range : second_range;
      U64     moved_words = to_later ? first_words : second_words;
      U64     in_slide = Min(Clamp(moved_range.min, editor->cursor, moved_range.max) - moved_range.min, moved_words);
      U64     moved_start = to_later ? first_range.min + second_words + middle.size : first_range.min;

      Editor_ReplaceRange(editor, first_range.min, second_range.max, swapped);
      Editor_SetCursor(editor, moved_start + in_slide);

      ScratchEnd(scratch);
      result = 1;
   }

   return result;
}

////////////////////////////////
//~ bgz: themes and layouts
//
// The deck has to be of the text as it is: FR_SyncDeck first.

// Puts string where [start, end) of the text was, and leaves the cursor in
// the words it was in - not at the change, which may be on another slide.
PRIVATE void
_EditScreen_ReplaceKeepingCursor(Editor_Editor* editor, U64 start, U64 end, String8 string) {
   U64 cursor = editor->cursor;
   if (cursor >= end) {
      cursor = cursor - (end - start) + string.size;
   } else if (cursor > start) {
      cursor = start + string.size;
   }
   Editor_ReplaceRange(editor, start, end, string);
   Editor_SetCursor(editor, cursor);
}

// Writes a line that is about one piece of a slide - an @place, @size or
// @color line, for the idx-th picture or block of the body, or the title:
// over the one there is (old_line, with has_line), or as a new line above
// what it is about: the picture's line, the title's, or the block's first.
// One there is that is under its picture's or its title's line, as they
// were written before, is taken out and written above.
void
EditScreen_PutLineFor(Editor_Editor* editor, Deck_Slide* slide, Deck_PlaceKind kind, U64 idx, B32 has_line, Rng1U64 old_line,
                String8 line) {
   Temp    scratch = ScratchBegin(0, 0);
   String8 text = Editor_Text(editor);

   // The line of the text the thing is on: the picture's, the title's,
   // or the first of the block's - which, for any block but the first,
   // is under its @box line, so the new line goes between the two.
   U64 on = slide->text_pos;
   B32 goes_above = 0;
   if (kind == Deck_PlaceKind_Picture && idx < slide->picture_count) {
      on = slide->pictures[idx].range.min;
      goes_above = 1;
   } else if (kind == Deck_PlaceKind_Title && slide->title_range.max != 0) {
      on = slide->title_range.min;
      goes_above = 1;
   } else if (kind == Deck_PlaceKind_Text && idx < slide->box_count && slide->boxes[idx].first_item != 0) {
      on = slide->boxes[idx].first_item->text_range.min;
   }
   on = Min(on, text.size);

   B32 is_under = (has_line && old_line.max <= text.size && goes_above && old_line.min > on);
   if (is_under) {
      // Out from under, which is after where it goes: that stays where it is.
      EditScreen_TakeOutLine(editor, old_line);
      text = Editor_Text(editor);
      has_line = 0;
   }

   if (has_line && old_line.max <= text.size) {
      _EditScreen_ReplaceKeepingCursor(editor, old_line.min, old_line.max, line);
   } else {
      U64 line_start = on;
      while (line_start > 0 && text.str[line_start - 1] != '\n') line_start -= 1;
      U64 line_end = on;
      while (line_end < text.size && text.str[line_end] != '\n') line_end += 1;

      // Above the line it is about: a picture's above the picture's line,
      // the title's above the title's - the deck reads both as that
      // picture's and that slide's (deck.h) - and a block's above its
      // first line: under that it would be the next line's own, and not
      // the block's.
      if (goes_above || kind == Deck_PlaceKind_Text) {
         _EditScreen_ReplaceKeepingCursor(editor, line_start, line_start, PushStr8F(scratch.arena, "%S\n", line));
      } else {
         _EditScreen_ReplaceKeepingCursor(editor, line_end, line_end, PushStr8F(scratch.arena, "\n%S", line));
      }
   }

   ScratchEnd(scratch);
}

// Takes such a line out of the text, with its line ending.
void
EditScreen_TakeOutLine(Editor_Editor* editor, Rng1U64 line) {
   String8 text = Editor_Text(editor);
   if (line.max <= text.size) {
      U64 start = line.min;
      U64 end = line.max;
      // All of the line: what is in front of the @ too.
      while (start > 0 && text.str[start - 1] != '\n') start -= 1;
      while (end < text.size && text.str[end] != '\n') end += 1;
      if (end < text.size) {
         end += 1;
      } else if (start > 0) {
         start -= 1;
      }
      _EditScreen_ReplaceKeepingCursor(editor, start, end, Str8Lit(""));
   }
}

////////////////////////////////
//~ bgz: text boxes made and pieces taken out, from the preview
//
// A press on the slide where nothing is - no words, no picture, no box -
// and a drag draws a text box there, as large as the mouse makes it, as
// presentation programs do: a block of its own,
//
//    @box
//    @place text 0.300 0.400 0.400 0.150
//    Text
//
// written at the end of the slide's lines, with "Text" selected to be typed
// over. A click there with no drag makes nothing: it lets go of what is
// selected, as Esc does. Left as it is - clicked away from, Esc, another slide - it is taken
// out again (_EditScreen_TakeOutNewBox). Anything done to it keeps it: a key, a
// drag.
//
// A piece picked whole (g_edit_screen_view.picked_count) - a picture clicked, or the
// title or a block clicked in its box away from the words - is taken out by
// Delete or Backspace, all of its lines in one step to undo: a picture's
// line and its @place line; a block's lines, its @box line and its @place,
// @size and @color lines; the title's words, with its own lines, the slide
// kept by a --- in the title's place.

// The least a text box drawn is made, in parts of the page: a drag that
// barely moved still gives a box a word fits in.
#define _EDIT_SCREEN_NEW_BOX_MIN_W 0.08f
#define _EDIT_SCREEN_NEW_BOX_MIN_H 0.06f

// How large the text box a double click makes is, in parts of the page:
// from the click across and down, its first line where the click was.
#define _EDIT_SCREEN_CLICK_BOX_W 0.30f
#define _EDIT_SCREEN_CLICK_BOX_H 0.20f

// How far the mouse goes with the button down on open space before it is
// drawing a box and not a click. In UI units.
#define _EDIT_SCREEN_DRAW_START 4.0f

// What a click makes the new box's words: selected, to be typed over.
#define _EDIT_SCREEN_NEW_BOX_WORDS "Text"

// Takes out the text box a click made, if nothing has been done to it
// since - unless the cursor is in it: clicked again, it is being typed in.
// 1 if it was taken out.
PRIVATE B32
_EditScreen_TakeOutNewBox(App_State* app_state) {
   B32            result = 0;
   Editor_Editor* editor = app_state->editor;
   if (g_edit_screen_view.has_new_box && editor != 0) {
      Rng1U64 range = g_edit_screen_view.new_box_range;
      B32     is_untouched = (editor->edit_count == g_edit_screen_view.new_box_edit_count && range.max <= editor->size);
      B32     is_in_it = (editor->cursor > range.min && editor->cursor <= range.max);
      if (!is_untouched) {
         g_edit_screen_view.has_new_box = 0;
      } else if (!is_in_it) {
         _EditScreen_ReplaceKeepingCursor(editor, range.min, range.max, Str8Lit(""));
         editor->mark = editor->cursor;
         g_edit_screen_view.has_new_box = 0;
         result = 1;
      }
   }
   return result;
}

// A text box on slide_idx where rect is, in parts of the page: see above.
// The deck has to be of the text as it is.
PRIVATE void
_EditScreen_AddTextBox(App_State* app_state, StateOp_List* ops, U64 slide_idx, Rng2F32 rect) {
   Editor_Editor* editor = app_state->editor;
   Deck_Deck*     deck = app_state->deck;
   if (slide_idx >= deck->slide_count) {
      return;
   }
   Deck_Slide* slide = &deck->slides[slide_idx];
   if (slide->box_count >= DECK_MAX_BOXES && slide->boxes[slide->box_count - 1].item_count != 0) {
      StateOp_App_Notice(ops)->notice = PushStr8F(ops->arena, "A slide can have %d text boxes at most", DECK_MAX_BOXES);
      return;
   }

   // Under the slide's last line that has anything on it: the empty lines
   // between it and the next slide stay where they are.
   String8 text = Editor_Text(editor);
   Rng1U64 range = _EditScreen_TextRangeFromSlide(editor, deck, slide_idx);
   U64     end = range.max;
   while (end > range.min && (text.str[end - 1] == '\n' || text.str[end - 1] == ' ' || text.str[end - 1] == '\t')) {
      end -= 1;
   }

   // All of it on the page, and no smaller than a word needs.
   F32 w = Clamp(_EDIT_SCREEN_NEW_BOX_MIN_W, rect.max.x - rect.min.x, 1.0f);
   F32 h = Clamp(_EDIT_SCREEN_NEW_BOX_MIN_H, rect.max.y - rect.min.y, 1.0f);
   F32 x = Clamp(0.0f, rect.min.x, 1.0f - w);
   F32 y = Clamp(0.0f, rect.min.y, 1.0f - h);
   if (slide->is_canvas) {
      // Anywhere, on a board.
      x = rect.min.x;
      y = rect.min.y;
   }

   Temp    scratch = ScratchBegin(0, 0);
   String8 added = PushStr8F(scratch.arena, "\n\n@box\n@place text %.3f %.3f %.3f %.3f\n%s", x, y, w, h,
                             _EDIT_SCREEN_NEW_BOX_WORDS);
   Editor_ReplaceRange(editor, end, end, added);
   U64 words_end = end + added.size;
   editor->mark = words_end - (sizeof(_EDIT_SCREEN_NEW_BOX_WORDS) - 1);
   editor->cursor = words_end;
   editor->last_input_us = NowTimeUS();
   g_caret_view.focus_hidden = 0;
   // To be typed over.
   Vim_StartTyping(app_state);
   ScratchEnd(scratch);

   g_edit_screen_view.has_new_box = 1;
   g_edit_screen_view.new_box_edit_count = editor->edit_count;
   g_edit_screen_view.new_box_range = R1U64(end, words_end);
}

// The line of the text pos is on, from its start to past its ending - or,
// for the text's last line with none, from the ending before it.
PRIVATE Rng1U64
_EditScreen_WholeLineAt(String8 text, U64 pos) {
   U64 start = Min(pos, text.size);
   U64 end = start;
   while (start > 0 && text.str[start - 1] != '\n') start -= 1;
   while (end < text.size && text.str[end] != '\n') end += 1;
   if (end < text.size) {
      end += 1;
   } else if (start > 0) {
      start -= 1;
   }
   return R1U64(start, end);
}

// Lines of the text to take out of it, or to write over: what a piece taken
// out is written in.
#define _EDIT_SCREEN_MAX_PIECE_LINES 256
typedef struct _EditScreen_PieceLines _EditScreen_PieceLines;
struct _EditScreen_PieceLines {
   Rng1U64 lines[_EDIT_SCREEN_MAX_PIECE_LINES]; // whole lines, as _EditScreen_WholeLineAt
   String8 put[_EDIT_SCREEN_MAX_PIECE_LINES];   // what goes in the line's place: empty to take it out
   U64     count;
};

PRIVATE void
_EditScreen_PieceLinesAdd(_EditScreen_PieceLines* lines, String8 text, U64 pos, String8 put) {
   if (lines->count < _EDIT_SCREEN_MAX_PIECE_LINES && pos <= text.size) {
      Rng1U64 line = _EditScreen_WholeLineAt(text, pos);
      for (U64 i = 0; i < lines->count; i += 1) {
         if (lines->lines[i].min == line.min) {
            return;
         }
      }
      lines->lines[lines->count] = line;
      lines->put[lines->count] = put;
      lines->count += 1;
   }
}

// What the piece of kind and idx on slide_idx is a name for, in the notice
// that says it was taken out.
PRIVATE String8
_EditScreen_PieceName(Deck_PlaceKind kind) {
   String8 result = Str8Lit("The text box");
   if (kind == Deck_PlaceKind_Picture) {
      result = Str8Lit("The picture");
   } else if (kind == Deck_PlaceKind_Title) {
      result = Str8Lit("The title");
   }
   return result;
}

// Takes count pieces out of slide_idx, by kind and idx: see above. All in
// one change. The deck has to be of the text as it is. 1 if anything was.
PRIVATE B32
_EditScreen_DeletePieces(App_State* app_state, U64 slide_idx, Deck_PlaceKind* kinds, U64* idxs, U64 count) {
   Editor_Editor* editor = app_state->editor;
   Deck_Deck*     deck = app_state->deck;
   if (slide_idx >= deck->slide_count) {
      return 0;
   }
   Deck_Slide* slide = &deck->slides[slide_idx];
   String8     text = Editor_Text(editor);
   Temp        scratch = ScratchBegin(0, 0);
   _EditScreen_PieceLines* lines = PushArray(scratch.arena, _EditScreen_PieceLines, 1);
   String8           none = Str8Lit("");

   for (U64 piece = 0; piece < count; piece += 1) {
      Deck_PlaceKind kind = kinds[piece];
      U64            idx = idxs[piece];
      if (kind == Deck_PlaceKind_Picture && idx < slide->picture_count) {
         Deck_Picture* picture = &slide->pictures[idx];
         _EditScreen_PieceLinesAdd(lines, text, picture->range.min, none);
         if (picture->place.has_line) {
            _EditScreen_PieceLinesAdd(lines, text, picture->place.line.min, none);
         }
         if (picture->has_opacity) {
            _EditScreen_PieceLinesAdd(lines, text, picture->opacity_line.min, none);
         }
         if (picture->has_crop) {
            _EditScreen_PieceLinesAdd(lines, text, picture->crop_line.min, none);
         }
         if (picture->has_turns) {
            _EditScreen_PieceLinesAdd(lines, text, picture->turns_line.min, none);
         }
         if (picture->has_flip) {
            _EditScreen_PieceLinesAdd(lines, text, picture->flip_line.min, none);
         }
         if (picture->has_step) {
            _EditScreen_PieceLinesAdd(lines, text, picture->step_line.min, none);
         }
      } else if (kind == Deck_PlaceKind_Text && idx < slide->box_count) {
         Deck_Box* block = &slide->boxes[idx];
         Deck_Item* item = block->first_item;
         for (U64 i = 0; i < block->item_count && item != 0; i += 1, item = item->next) {
            _EditScreen_PieceLinesAdd(lines, text, item->text_range.min, none);
            // And the lines above it that are its own.
            if (item->look.has_size) {
               _EditScreen_PieceLinesAdd(lines, text, item->look.size_line.min, none);
            }
            if (item->look.has_color) {
               _EditScreen_PieceLinesAdd(lines, text, item->look.color_line.min, none);
            }
            if (item->look.has_align) {
               _EditScreen_PieceLinesAdd(lines, text, item->look.align_line.min, none);
            }
         }
         // Its @box line, which starts it: the slide's first block has none.
         if (block->text_pos != slide->text_pos) {
            _EditScreen_PieceLinesAdd(lines, text, block->text_pos, none);
         }
         if (block->place.has_line) {
            _EditScreen_PieceLinesAdd(lines, text, block->place.line.min, none);
         }
         if (block->look.has_size) {
            _EditScreen_PieceLinesAdd(lines, text, block->look.size_line.min, none);
         }
         if (block->look.has_color) {
            _EditScreen_PieceLinesAdd(lines, text, block->look.color_line.min, none);
         }
         if (block->look.has_align) {
            _EditScreen_PieceLinesAdd(lines, text, block->look.align_line.min, none);
         }
         if (block->look.has_opacity) {
            _EditScreen_PieceLinesAdd(lines, text, block->look.opacity_line.min, none);
         }
         if (block->look.has_step) {
            _EditScreen_PieceLinesAdd(lines, text, block->look.step_line.min, none);
         }
      } else if (kind == Deck_PlaceKind_Title && slide->title.size != 0) {
         // The title's line starts the slide: a --- in its place goes on doing
         // that, with no title.
         _EditScreen_PieceLinesAdd(lines, text, slide->title_range.min, Str8Lit("---\n"));
         Deck_Place* place = &slide->places[Deck_PlaceKind_Title];
         if (place->has_line) {
            _EditScreen_PieceLinesAdd(lines, text, place->line.min, none);
         }
         if (slide->title_look.has_size) {
            _EditScreen_PieceLinesAdd(lines, text, slide->title_look.size_line.min, none);
         }
         if (slide->title_look.has_color) {
            _EditScreen_PieceLinesAdd(lines, text, slide->title_look.color_line.min, none);
         }
         if (slide->title_look.has_align) {
            _EditScreen_PieceLinesAdd(lines, text, slide->title_look.align_line.min, none);
         }
         if (slide->title_look.has_opacity) {
            _EditScreen_PieceLinesAdd(lines, text, slide->title_look.opacity_line.min, none);
         }
         if (slide->title_look.has_step) {
            _EditScreen_PieceLinesAdd(lines, text, slide->title_look.step_line.min, none);
         }
      } else {
         continue;
      }
      for (U64 i = 0; i < slide->anim_count; i += 1) {
         if (slide->anims[i].kind == kind && slide->anims[i].idx == idx) {
            _EditScreen_PieceLinesAdd(lines, text, slide->anims[i].line.min, none);
         }
      }
   }

   B32 result = (lines->count != 0);
   if (result) {
      // In the order they are in the text.
      for (U64 i = 1; i < lines->count; i += 1) {
         for (U64 k = i; k > 0 && lines->lines[k - 1].min > lines->lines[k].min; k -= 1) {
            Rng1U64 line = lines->lines[k - 1];
            String8 put = lines->put[k - 1];
            lines->lines[k - 1] = lines->lines[k];
            lines->put[k - 1] = lines->put[k];
            lines->lines[k] = line;
            lines->put[k] = put;
         }
      }

      // All of it as one change, from the first line to the last: one Ctrl+Z
      // brings it all back.
      U64 span_min = lines->lines[0].min;
      U64 span_max = lines->lines[lines->count - 1].max;
      String8List kept = {0};
      U64         at = span_min;
      for (U64 i = 0; i < lines->count; i += 1) {
         Rng1U64 line = lines->lines[i];
         if (line.min > at) {
            Str8ListPush(scratch.arena, &kept, Str8Substr(text, R1U64(at, line.min)));
         }
         if (lines->put[i].size != 0) {
            // The last line, with no ending, was taken from the one before.
            B32 has_ending = (line.max > line.min && text.str[line.max - 1] == '\n');
            String8 put = has_ending ? lines->put[i] : PushStr8F(scratch.arena, "\n%S", Str8Prefix(lines->put[i], lines->put[i].size - 1));
            Str8ListPush(scratch.arena, &kept, put);
         }
         at = Max(at, line.max);
      }
      String8 replaced = Str8ListJoin(scratch.arena, &kept, 0);

      // An empty line left on either side of where the lines were: one of
      // them goes too, as the slide's lines were written apart.
      B32 empty_above = (span_min >= 2 && text.str[span_min - 1] == '\n' && text.str[span_min - 2] == '\n');
      B32 empty_below = (span_max >= text.size || text.str[span_max] == '\n');
      if (replaced.size == 0 && empty_above && empty_below) {
         span_min -= 1;
      }

      // The cursor at the end of a line that is still the slide's: the last
      // kept between the lines taken out, or the one above them - the
      // title's or --- line at least is never taken out. Not on the slide
      // before, for lines above the slide's first that were about it.
      U64 slide_pos = slide->text_pos;
      Editor_ReplaceRange(editor, span_min, span_max, replaced);
      U64 cursor = (span_min > 0) ? span_min - 1 : 0;
      if (replaced.size != 0) {
         cursor = span_min + replaced.size - (replaced.str[replaced.size - 1] == '\n' ? 1 : 0);
      } else if (slide_pos >= span_min) {
         cursor = span_min;
      }
      Editor_SetCursor(editor, Min(cursor, editor->size));
      editor->mark = editor->cursor;
      editor->last_input_us = NowTimeUS();
      g_caret_view.focus_hidden = 1;
      g_caret_view.focus_hidden_cursor = editor->cursor;
   }

   ScratchEnd(scratch);
   return result;
}

B32
EditScreen_PickedIsGood(const App_State* app_state) {
   Editor_Editor* editor = app_state->editor;
   return (g_edit_screen_view.picked_count != 0 && editor != 0 && editor->edit_count == g_edit_screen_view.picked_edit_count &&
           editor->cursor == g_edit_screen_view.picked_cursor && editor->mark == g_edit_screen_view.picked_mark &&
           app_state->slide_idx == g_edit_screen_view.picked_slide_idx && !g_caret_view.focus_hidden);
}

// Where the piece of kind and idx is in those picked, or -1.
PRIVATE S64
_EditScreen_PickedIndexOf(Deck_PlaceKind kind, U64 idx) {
   S64 result = -1;
   for (U64 i = 0; i < g_edit_screen_view.picked_count && result < 0; i += 1) {
      if (g_edit_screen_view.picked_kinds[i] == kind && g_edit_screen_view.picked_idxs[i] == idx) {
         result = (S64)i;
      }
   }
   return result;
}

B32
EditScreen_PieceIsPicked(const App_State* app_state, Deck_PlaceKind kind, U64 idx) {
   return (EditScreen_PickedIsGood(app_state) && _EditScreen_PickedIndexOf(kind, idx) >= 0);
}

// What is picked is good for the text, the cursor and the slide as they are
// now.
PRIVATE void
_EditScreen_PickedSnapshot(App_State* app_state) {
   Editor_Editor* editor = app_state->editor;
   g_edit_screen_view.picked_slide_idx = app_state->slide_idx;
   g_edit_screen_view.picked_edit_count = editor->edit_count;
   g_edit_screen_view.picked_cursor = editor->cursor;
   g_edit_screen_view.picked_mark = editor->mark;
}

void
EditScreen_KeepPicked(App_State* app_state, B32 was_good) {
   if (was_good && app_state->editor != 0) {
      _EditScreen_PickedSnapshot(app_state);
   }
}

////////////////////////////////
//~ bgz: pieces copied, pasted and duplicated
//
// With pieces picked whole, Ctrl+C copies them, Ctrl+X copies them and takes
// them out, and Ctrl+D puts a copy of them a little down and right of where
// they are. Ctrl+V pastes what was copied on the slide showing - with or
// without anything picked - while the system's clipboard still has what
// copying put there (their lines, as the text has them): copied from
// anywhere else, it is text, the editor's. What is pasted or duplicated is
// picked after, to be moved or sized together.
//
// Each piece goes on the slide as one of its own, at the end of the slide's
// lines, as a text box drawn does (_EditScreen_AddTextBox), with an @place line
// where it was copied from: a block - or the title, as a block of a
// heading - is an @box block with its words' lines and its @size and
// @color lines, a picture is its line. All of a paste is one step to undo.

// How far an arrow key moves the pieces picked, and with Shift. In page
// units (VIEW_PAGE_W by VIEW_PAGE_H).
#define _EDIT_SCREEN_NUDGE_SMALL 4.0f
#define _EDIT_SCREEN_NUDGE_LARGE 20.0f

// How far down and right a paste on the slide copied from, or a duplicate,
// is from what it is of. In parts of the page.
#define _EDIT_SCREEN_PASTE_STEP 0.03f

// The whole line at pos, without its ending, then \n.
PRIVATE String8
_EditScreen_LineAt(Arena* arena, String8 text, U64 pos) {
   U64 start = Min(pos, text.size);
   U64 end = start;
   while (start > 0 && text.str[start - 1] != '\n') start -= 1;
   while (end < text.size && text.str[end] != '\n') end += 1;
   return PushStr8F(arena, "%S\n", Str8Substr(text, R1U64(start, end)));
}

// An @color line of the title's or a block's, as a block's: the colour,
// which is what follows "@color" - and the "title" or "text" after that, if
// the line says whose.
PRIVATE String8
_EditScreen_ColorLineAsText(Arena* arena, String8 text, Rng1U64 line, B32 for_line) {
   String8 whole = Str8Substr(text, R1U64(Min(line.min, text.size), Min(line.max, text.size)));
   U64     at = 0;
   for (U32 word = 0; word < 2; word += 1) {
      while (at < whole.size && (whole.str[at] == ' ' || whole.str[at] == '\t')) at += 1;
      U64 word_start = at;
      while (at < whole.size && whole.str[at] != ' ' && whole.str[at] != '\t') at += 1;
      String8 name = Str8Substr(whole, R1U64(word_start, at));
      if (word == 1 && !Str8Match(name, Str8Lit("title"), StringMatchFlag_CaseInsensitive) &&
          !Str8Match(name, Str8Lit("line"), StringMatchFlag_CaseInsensitive) &&
          !Str8Match(name, Str8Lit("text"), StringMatchFlag_CaseInsensitive)) {
         // The colour itself.
         at = word_start;
      }
   }
   while (at < whole.size && (whole.str[at] == ' ' || whole.str[at] == '\t')) at += 1;
   // for_line: one line's own, said so - it may be written at a block's top.
   return PushStr8F(arena, "@color %s%S\n", for_line ? "line " : "", Str8Skip(whole, at));
}

// The press an @step line says, its last number: the deck's step of a piece
// is the sooner of that and its animations' (deck.h).
PRIVATE U32
_EditScreen_StepWritten(String8 text, Rng1U64 line) {
   U32 result = 0;
   U64 end = Min(line.max, text.size);
   while (end > line.min && !CharIsDigit(text.str[end - 1], 10)) end -= 1;
   U64 start = end;
   while (start > line.min && CharIsDigit(text.str[start - 1], 10)) start -= 1;
   for (U64 i = start; i < end && result < DECK_STEP_MAX; i += 1) {
      result = result * 10 + (U32)(text.str[i] - '0');
   }
   return Min(result, DECK_STEP_MAX);
}

// The pieces picked, as they are written (EditScreen_ClipPiece), into pieces, on
// arena: how many. The deck, the text and the preview's boxes have to be of
// the text as it is.
PRIVATE U64
_EditScreen_ClipFromPicked(Arena* arena, const App_State* app_state, EditScreen_ClipPiece* pieces) {
   U64 count = 0;
   if (!Place_BoxesAreGood(app_state)) {
      return 0;
   }
   Deck_Slide* slide = &app_state->deck->slides[app_state->slide_idx];
   String8     text = Editor_Text(app_state->editor);
   Rng2F32     page = g_edit_screen_view.page;
   Vec2F32     page_dim = Dim2F32(page);
   for (U64 i = 0; i < g_edit_screen_view.picked_count; i += 1) {
      Deck_PlaceKind kind = g_edit_screen_view.picked_kinds[i];
      U64            idx = g_edit_screen_view.picked_idxs[i];
      View_Box*      box = 0;
      for (U64 k = 0; k < g_edit_screen_view.box_count; k += 1) {
         if (g_edit_screen_view.boxes[k].kind == kind && g_edit_screen_view.boxes[k].idx == idx) {
            box = &g_edit_screen_view.boxes[k];
         }
      }
      if (box == 0) {
         continue;
      }
      EditScreen_ClipPiece piece = {0};
      piece.rect = R2F32P((box->rect.min.x - page.min.x) / page_dim.x, (box->rect.min.y - page.min.y) / page_dim.y,
                          (box->rect.max.x - page.min.x) / page_dim.x, (box->rect.max.y - page.min.y) / page_dim.y);
      String8List lines = {0};
      String8List looks = {0};
      Deck_Look*  look = 0;
      B32         ok = 1;
      if (kind == Deck_PlaceKind_Picture && idx < slide->picture_count) {
         piece.is_picture = 1;
         if (slide->pictures[idx].has_opacity) {
            Str8ListPush(arena, &lines, PushStr8F(arena, "@opacity picture %.0f\n", slide->pictures[idx].opacity * 100.0f));
         }
         if (slide->pictures[idx].has_crop) {
            Rng2F32 crop = slide->pictures[idx].crop;
            Str8ListPush(arena, &lines, PushStr8F(arena, "@crop picture %.3f %.3f %.3f %.3f\n", crop.min.x, crop.min.y,
                                                  crop.max.x - crop.min.x, crop.max.y - crop.min.y));
         }
         if (slide->pictures[idx].has_turns && slide->pictures[idx].turns != 0) {
            Str8ListPush(arena, &lines, PushStr8F(arena, "@rotate picture %u\n", slide->pictures[idx].turns * 90));
         }
         if (slide->pictures[idx].has_flip) {
            Str8ListPush(arena, &lines, PushStr8F(arena, "@flip picture%s%s\n", slide->pictures[idx].flip_x ? " across" : "",
                                                  slide->pictures[idx].flip_y ? " down" : ""));
         }
         if (slide->pictures[idx].has_step) {
            Str8ListPush(arena, &lines, PushStr8F(arena, "@step picture %u\n", _EditScreen_StepWritten(text, slide->pictures[idx].step_line)));
         }
         for (U64 n = 0; n < slide->anim_count; n += 1) {
            if (slide->anims[n].kind == kind && slide->anims[n].idx == idx) {
               Str8ListPush(arena, &lines, PushStr8F(arena, "@animate picture %S\n", Deck_AnimWords(arena, &slide->anims[n])));
            }
         }
         Str8ListPush(arena, &lines, _EditScreen_LineAt(arena, text, slide->pictures[idx].range.min));
      } else if (kind == Deck_PlaceKind_Text && idx < slide->box_count) {
         Deck_Box*  block = &slide->boxes[idx];
         Deck_Item* item = block->first_item;
         for (U64 n = 0; n < block->item_count && item != 0; n += 1, item = item->next) {
            // A line's own @size, @color and @align lines, above it.
            if (item->look.has_size) {
               Str8ListPush(arena, &lines, PushStr8F(arena, "@size line %.2f\n", item->look.size));
            }
            if (item->look.has_color) {
               Str8ListPush(arena, &lines, _EditScreen_ColorLineAsText(arena, text, item->look.color_line, 1));
            }
            if (item->look.has_align) {
               Str8ListPush(arena, &lines, PushStr8F(arena, "@align line %S\n", Deck_AlignName(item->look.align)));
            }
            Str8ListPush(arena, &lines, _EditScreen_LineAt(arena, text, item->text_range.min));
         }
         look = &block->look;
      } else if (kind == Deck_PlaceKind_Title && slide->title.size != 0) {
         Str8ListPush(arena, &lines, PushStr8F(arena, "## %S\n", slide->title));
         look = &slide->title_look;
      } else {
         ok = 0;
      }
      if (!ok || lines.node_count == 0) {
         continue;
      }
      if (look != 0 && look->has_size) {
         Str8ListPush(arena, &looks, PushStr8F(arena, "@size %.2f\n", look->size));
      }
      if (look != 0 && look->has_color) {
         Str8ListPush(arena, &looks, _EditScreen_ColorLineAsText(arena, text, look->color_line, 0));
      }
      if (look != 0 && look->has_align) {
         Str8ListPush(arena, &looks, PushStr8F(arena, "@align %S\n", Deck_AlignName(look->align)));
      }
      if (look != 0 && look->has_opacity) {
         Str8ListPush(arena, &looks, PushStr8F(arena, "@opacity %.0f\n", look->opacity * 100.0f));
      }
      if (look != 0 && look->has_step) {
         Str8ListPush(arena, &looks, PushStr8F(arena, "@step %u\n", _EditScreen_StepWritten(text, look->step_line)));
      }
      for (U64 n = 0; n < slide->anim_count && look != 0; n += 1) {
         if (slide->anims[n].kind == kind && slide->anims[n].idx == idx) {
            Str8ListPush(arena, &looks, PushStr8F(arena, "@animate %S\n", Deck_AnimWords(arena, &slide->anims[n])));
         }
      }
      piece.lines = Str8ListJoin(arena, &lines, 0);
      piece.looks = Str8ListJoin(arena, &looks, 0);
      pieces[count] = piece;
      count += 1;
   }
   return count;
}

// Writes pieces on slide_idx, offset down and right by offset, and picks
// them. At the end of the slide's lines, where they are drawn last, over the
// slide's other pictures or blocks - or with at_back at its start, right
// under the line that starts it, where they are drawn first, under them:
// there an @box line after them starts the block that was the slide's first.
// The deck has to be of the text as it is. 1 if any were.
PRIVATE B32
_EditScreen_PastePieces(App_State* app_state, StateOp_List* ops, U64 slide_idx, EditScreen_ClipPiece* pieces, U64 count, F32 offset, B32 at_back) {
   Editor_Editor* editor = app_state->editor;
   Deck_Deck*     deck = app_state->deck;
   if (slide_idx >= deck->slide_count || count == 0) {
      return 0;
   }
   Temp        scratch = ScratchBegin(0, 0);
   Deck_Slide* slide = &deck->slides[slide_idx];
   String8     text = Editor_Text(editor);

   // Each piece's lines, with no line ending after the last.
   String8List added = {0};
   B32         has_block = 0;
   for (U64 i = 0; i < count; i += 1) {
      EditScreen_ClipPiece* piece = &pieces[i];
      F32 w = piece->rect.max.x - piece->rect.min.x;
      F32 h = piece->rect.max.y - piece->rect.min.y;
      F32 x = Clamp(0.0f, piece->rect.min.x + offset, Max(1.0f - w, 0.0f));
      F32 y = Clamp(0.0f, piece->rect.min.y + offset, Max(1.0f - h, 0.0f));
      if (slide->is_canvas) {
         x = piece->rect.min.x + offset;
         y = piece->rect.min.y + offset;
      }
      if (i != 0) {
         Str8ListPush(scratch.arena, &added, at_back ? Str8Lit("\n") : Str8Lit("\n\n"));
      }
      if (piece->is_picture) {
         Str8ListPush(scratch.arena, &added, PushStr8F(scratch.arena, "@place picture %.3f %.3f %.3f %.3f\n%S", x, y, w, h, Str8Prefix(piece->lines, piece->lines.size - 1)));
      } else {
         has_block = 1;
         Str8ListPush(scratch.arena, &added, PushStr8F(scratch.arena, "@box\n@place text %.3f %.3f %.3f %.3f\n%S%S", x, y, w, h,
                                                       piece->looks, Str8Prefix(piece->lines, piece->lines.size - 1)));
      }
   }
   String8 body = Str8ListJoin(scratch.arena, &added, 0);

   U64     at = 0;
   String8 joined = {0};
   if (!at_back) {
      // Under the slide's last line with anything on it, as a box drawn.
      Rng1U64 range = _EditScreen_TextRangeFromSlide(editor, deck, slide_idx);
      at = range.max;
      while (at > range.min && (text.str[at - 1] == '\n' || text.str[at - 1] == ' ' || text.str[at - 1] == '\t')) {
         at -= 1;
      }
      joined = PushStr8F(scratch.arena, "\n\n%S", body);
   } else {
      // Under the line that starts the slide, its title's or its ---. A
      // slide that starts with neither - the deck's first, straight into
      // its words - has them above its first line.
      U64 line_start = Min(slide->text_pos, text.size);
      U64 line_end = line_start;
      while (line_end < text.size && text.str[line_end] != '\n') line_end += 1;
      String8 first_line = Str8Substr(text, R1U64(line_start, line_end));
      B32     starts_slide = (slide->title_range.max != 0 || (first_line.size >= 3 && MemoryMatch(first_line.str, "---", 3)) ||
                              Str8Match(Str8Prefix(first_line, 6), Str8Lit("@slide"), StringMatchFlag_CaseInsensitive) || slide->is_canvas);
      String8 after = has_block ? Str8Lit("\n@box") : Str8Lit("");
      // Under the title's line, when the title is not the first: a slide
      // begun by a --- or an @slide, with its title under that.
      if (slide->title_range.max != 0 && slide->title_range.max <= text.size) {
         line_end = slide->title_range.max;
         while (line_end < text.size && text.str[line_end] != '\n') line_end += 1;
      }
      if (starts_slide) {
         at = line_end;
         joined = PushStr8F(scratch.arena, "\n%S%S", body, after);
      } else {
         at = line_start;
         joined = PushStr8F(scratch.arena, "%S%S\n", body, after);
      }
   }
   Editor_ReplaceRange(editor, at, at, joined);
   U64 added_end = at + joined.size;
   Editor_SetCursor(editor, added_end);
   editor->mark = added_end;
   editor->last_input_us = NowTimeUS();
   g_caret_view.focus_hidden = 0;
   Vim_StartTyping(app_state);
   ScratchEnd(scratch);

   //- bgz: what was pasted, picked: the slide's pieces in what went in.
   // The deck made again is a new one: deck is gone.
   FR_SyncDeck(app_state);
   deck = app_state->deck;
   g_edit_screen_view.picked_count = 0;
   if (slide_idx < deck->slide_count) {
      slide = &deck->slides[slide_idx];
      for (U64 i = 0; i < slide->picture_count && g_edit_screen_view.picked_count < VIEW_MAX_BOXES; i += 1) {
         if (slide->pictures[i].range.min >= at && slide->pictures[i].range.min < added_end) {
            g_edit_screen_view.picked_kinds[g_edit_screen_view.picked_count] = Deck_PlaceKind_Picture;
            g_edit_screen_view.picked_idxs[g_edit_screen_view.picked_count] = i;
            g_edit_screen_view.picked_count += 1;
         }
      }
      for (U64 i = 0; i < slide->box_count && g_edit_screen_view.picked_count < VIEW_MAX_BOXES; i += 1) {
         Deck_Box* block = &slide->boxes[i];
         if (block->item_count != 0 && block->first_item != 0 && block->first_item->text_range.min >= at &&
             block->first_item->text_range.min <= added_end) {
            g_edit_screen_view.picked_kinds[g_edit_screen_view.picked_count] = Deck_PlaceKind_Text;
            g_edit_screen_view.picked_idxs[g_edit_screen_view.picked_count] = i;
            g_edit_screen_view.picked_count += 1;
         }
      }
   }
   _EditScreen_PickedSnapshot(app_state);
   g_edit_screen_view.picked_slide_idx = slide_idx;
   if (g_edit_screen_view.picked_count < count) {
      StateOp_App_Notice(ops)->notice = PushStr8F(ops->arena, "Not all of it fits: a slide has at most %d pictures and %d text boxes", DECK_MAX_PICTURES, DECK_MAX_BOXES);
   }
   return 1;
}

// Gives the deck the theme after the one it has: its @theme line is
// written again, or a new one is put at the top of the text.
PRIVATE void
_EditScreen_NextTheme(Editor_Editor* editor, Deck_Deck* deck) {
   Temp       scratch = ScratchBegin(0, 0);
   Deck_Theme theme = (Deck_Theme)((deck->theme + 1) % Deck_Theme_COUNT);
   String8    line = PushStr8F(scratch.arena, "@theme %S", Deck_ThemeName(theme));

   if (deck->has_theme_line && deck->theme_line.max <= editor->size) {
      _EditScreen_ReplaceKeepingCursor(editor, deck->theme_line.min, deck->theme_line.max, line);
   } else {
      _EditScreen_ReplaceKeepingCursor(editor, 0, 0, PushStr8F(scratch.arena, "%S\n", line));
   }

   ScratchEnd(scratch);
}

// Gives slide_idx the layout after the one it has: its @layout line is
// written again, or a new one is put above the slide's # Title - or under
// the --- or @slide line it starts with.
PRIVATE void _EditScreen_WriteLayout(Editor_Editor* editor, Deck_Deck* deck, U64 slide_idx, Deck_Layout layout);
PRIVATE void _EditScreen_PutSlideLine(Editor_Editor* editor, Deck_Slide* slide, String8 line);

PRIVATE void
_EditScreen_NextLayout(Editor_Editor* editor, Deck_Deck* deck, U64 slide_idx) {
   if (slide_idx < deck->slide_count) {
      _EditScreen_WriteLayout(editor, deck, slide_idx, (Deck_Layout)((deck->slides[slide_idx].layout + 1) % Deck_Layout_COUNT));
   }
}

// The slide's @layout line, written: over the one it has, or as a new one.
PRIVATE void
_EditScreen_WriteLayout(Editor_Editor* editor, Deck_Deck* deck, U64 slide_idx, Deck_Layout layout) {
   if (slide_idx >= deck->slide_count) {
      return;
   }
   Temp        scratch = ScratchBegin(0, 0);
   Deck_Slide* slide = &deck->slides[slide_idx];
   String8     line = PushStr8F(scratch.arena, "@layout %S", Deck_LayoutName(layout));
   String8     text = Editor_Text(editor);

   if (slide->has_layout_line && slide->layout_line.max <= text.size) {
      _EditScreen_ReplaceKeepingCursor(editor, slide->layout_line.min, slide->layout_line.max, line);
   } else {
      _EditScreen_PutSlideLine(editor, slide, line);
   }

   ScratchEnd(scratch);
}

// A new line that is about the slide as a whole (@layout, @video).
PRIVATE void
_EditScreen_PutSlideLine(Editor_Editor* editor, Deck_Slide* slide, String8 line) {
   Temp    scratch = ScratchBegin(0, 0);
   String8 text = Editor_Text(editor);
   // Under the slide's first line when that is its --- or @slide: the
   // line belongs to the slide from there. Else above it - the # Title,
   // or the lines about the slide that are above that already: what a
   // line is about is under it, and the deck reads those as the
   // slide's (deck.h).
   U64 line_start = Min(slide->text_pos, text.size);
   U64 line_end = line_start;
   while (line_end < text.size && text.str[line_end] != '\n') line_end += 1;
   U64 first = line_start;
   while (first < line_end && (text.str[first] == ' ' || text.str[first] == '\t')) first += 1;

   B32 starts_slide = (first < line_end && (text.str[first] == '-' ||
                                            Str8Match(Str8Prefix(Str8Substr(text, R1U64(first, line_end)), 6), Str8Lit("@slide"),
                                                      StringMatchFlag_CaseInsensitive) ||
                                            slide->is_canvas));
   if (starts_slide) {
      _EditScreen_ReplaceKeepingCursor(editor, line_end, line_end, PushStr8F(scratch.arena, "\n%S", line));
   } else {
      _EditScreen_ReplaceKeepingCursor(editor, line_start, line_start, PushStr8F(scratch.arena, "%S\n", line));
   }
   ScratchEnd(scratch);
}

////////////////////////////////
//~ bgz: pictures

// How often the folder is looked in again while the list is open.
#define _EDIT_SCREEN_PICTURES_SCAN_SECONDS 1.0f

PRIVATE void
_EditScreen_ScanPictures(const App_State* app_state) {
   if (g_edit_screen_view.pictures_arena == 0) {
      g_edit_screen_view.pictures_arena = ArenaAlloc();
   }
   ArenaClear(g_edit_screen_view.pictures_arena);
   g_edit_screen_view.pictures = Deck_PictureNamesFromFolder(g_edit_screen_view.pictures_arena, app_state->deck->folder);
   g_edit_screen_view.pictures_scanned_us = NowTimeUS();
}

// Puts name on the slide the cursor is on, as a picture: one more, under
// the pictures the slide has - or on a new line at the cursor, if it has
// none. With a picture's line selected - a click on the picture selects
// it - that picture is changed for this one instead.
//
// A slide that has DECK_MAX_PICTURES already, and none selected, gets
// nothing but a notice, and 0 is returned. With only_ask, nothing else is
// done either way: whether there is room is all that is found out - for a
// file not to be copied into the deck's folder for a slide that cannot
// have it.
PRIVATE B32
_EditScreen_PutPicture(App_State* app_state, String8 name, B32 only_ask) {
   Editor_Editor* editor = app_state->editor;
   Deck_Deck* deck = app_state->deck;
   String8    text = Editor_Text(editor);
   Temp       scratch = ScratchBegin(0, 0);
   String8    line = PushStr8F(scratch.arena, "![](%S)", name);

   // The slide's part of the text. The deck is from the text as it was at
   // the last FR_SyncDeck, which is this frame's or the last's: positions
   // are kept inside the text as it is now.
   U64 slide_start = 0;
   U64 slide_end = text.size;
   if (deck->slide_count != 0) {
      U64 slide_idx = Deck_SlideFromTextPos(deck, editor->cursor);
      slide_start = Min(deck->slides[slide_idx].text_pos, text.size);
      if (slide_idx + 1 < deck->slide_count) {
         slide_end = Min(deck->slides[slide_idx + 1].text_pos, text.size);
      }
   }

   // The slide's lines that start with ![ - spaces before them aside: the
   // one the cursor is on, if it is on one, is written over - that picture
   // is changed for this one. Else the new line goes under the last of
   // them, and under that one's @place line: one more picture on the slide.
   B32 found = 0;
   B32 has_last = 0;
   U64 last_end = 0; // the end of the last picture's line, or of its @place line
   U64 picture_count = 0;
   U64 pos = slide_start;
   while (pos < slide_end && !found) {
      U64 line_start = pos;
      while (pos < slide_end && text.str[pos] != '\n') pos += 1;
      U64 line_end = pos;
      pos += 1;

      U64 first = line_start;
      while (first < line_end && text.str[first] == ' ') first += 1;
      if (first < line_end && Deck_PictureLineAt(text, first)) {
         picture_count += 1;
         // Selected, as a click on the picture leaves it: not only the
         // cursor on the line, which is where a picture just put leaves
         // it - the next would take its place, not go under it.
         B32 is_selected = (editor->mark != editor->cursor && editor->cursor >= line_start && editor->cursor <= line_end &&
                            editor->mark >= line_start && editor->mark <= line_end);
         if (is_selected) {
            if (!only_ask) {
               Editor_ReplaceRange(editor, line_start, line_end, line);
            }
            found = 1;
         }
         has_last = 1;
         last_end = line_end;
      } else if (has_last && last_end + 1 == line_start &&
                 Str8Match(Str8Prefix(Str8Substr(text, R1U64(first, line_end)), 6), Str8Lit("@place"), StringMatchFlag_CaseInsensitive)) {
         last_end = line_end;
      }
   }
   B32 result = (found || picture_count < DECK_MAX_PICTURES);
   if (!result) {
      StateOp_App_Notice(app_state->op_list)->notice = Str8Lit("The slide has as many pictures as a slide can. Click one to change it for this one");
   } else if (only_ask) {
      // Nothing written.
   } else if (!found && has_last) {
      String8 added = PushStr8F(scratch.arena, "\n%S", line);
      Editor_ReplaceRange(editor, last_end, last_end, added);
      // On the new line, at its end: the next one put goes under it, and
      // the preview marks it.
      Editor_SetCursor(editor, last_end + added.size);
   } else if (!found) {
      Editor_InsertLine(editor, line, line.size, line.size);
   }
   if (!only_ask) {
      editor->last_input_us = NowTimeUS();
   }

   ScratchEnd(scratch);
   return result;
}

// An image or video file dropped on the window: it becomes the slide's
// picture. A file from somewhere else is copied into the deck's folder, so
// the deck and its pictures stay together - unless a file of that name is
// there already, and then that one is used. An image is copied first. A
// video, which can be very large, is copied while it already shows.
PRIVATE void
_EditScreen_DropPicture(App_State* app_state, String8 path) {
   Temp    scratch = ScratchBegin(0, 0);
   String8 name = Str8SkipLastSlash(path);
   String8 in_folder = PushStr8F(scratch.arena, "%S\\%S", app_state->deck->folder, name);

   // Not copied at all for a slide with no room for it: the notice says so.
   if (!_EditScreen_PutPicture(app_state, name, 1)) {
      ScratchEnd(scratch);
      return;
   }

   B32 is_there = FilePathExists(in_folder);
   if (!is_there && Video_NameIsVideo(name)) {
      // A video is not waited for: it is copied in the background and
      // plays from where it is meanwhile (file_copy\file_copy.c).
      if (!FileCopy_IsCopyingTo(app_state, in_folder)) {
         FileCopy_Start(app_state, path, in_folder);
         app_state->file_copy.quit_warned = 0;
         StateOp_App_Notice(app_state->op_list)->notice = Video_NameIsSound(name) ? Str8Lit("Copying the sound into the deck's folder. It plays from where it is meanwhile.")
                                                                                  : Str8Lit("Copying the video into the deck's folder. It plays from where it is meanwhile.");
      }
      _EditScreen_PutPicture(app_state, name, 0);
      ScratchEnd(scratch);
      return;
   }
   if (!is_there) {
      is_there = CopyFilePath(in_folder, path);
      if (is_there) {
         StateOp_App_Notice(app_state->op_list)->notice = Str8Lit("Picture copied into the deck's folder");
      } else {
         StateOp_App_Notice(app_state->op_list)->notice = Str8Lit("Could not copy the picture into the deck's folder");
      }
   }
   if (is_there) {
      _EditScreen_PutPicture(app_state, name, 0);
      g_edit_screen_view.pictures_scanned_us = 0; // the list, if open, is out of date
   }

   ScratchEnd(scratch);
}


////////////////////////////////
//~ bgz: input

// Which of the preview's pieces (g_edit_screen_view.hits) a point is on, or -1.
// Asked by a click, which is already known to be on the slide's boxes: of
// several hits there, the one it goes to.
// Where pieces are over each other, the one drawn last: the slide's
// pictures and blocks are drawn in the order of their lines, then the
// title - so the one on top is the one seen.
S64
EditScreen_PreviewHitAt(Vec2F32 pos) {
   S64 result = -1;
   for (U64 i = g_edit_screen_view.hit_count; i > 0; i -= 1) {
      if (Contains2F32(g_edit_screen_view.hits[i - 1].rect, pos)) {
         result = (S64)(i - 1);
         break;
      }
   }
   return result;
}

// Bold, code and links are for words: 0, with a notice, when the cursor is on a
// picture's line or an @ line, where the marks would be part of a file's
// name or of a setting - a picture that can no longer be found.
PRIVATE B32
_EditScreen_CanWrap(const App_State* app_state) {
   Editor_Editor* editor = app_state->editor;
   String8    text = Editor_Text(editor);
   U64        line_start = Min(editor->cursor, text.size);
   while (line_start > 0 && text.str[line_start - 1] != '\n') line_start -= 1;
   while (line_start < text.size && (text.str[line_start] == ' ' || text.str[line_start] == '\t')) line_start += 1;

   B32 is_picture = (line_start + 1 < text.size && text.str[line_start] == '!' && text.str[line_start + 1] == '[');
   B32 is_setting = (line_start < text.size && text.str[line_start] == '@');
   B32 result = !(is_picture || is_setting);
   if (!result) {
      StateOp_App_Notice(app_state->op_list)->notice = Str8Lit("Bold, code and links are for words, not for a picture's line or an @ line");
   }
   return result;
}

// Where a video of the slide showing is drawn in the preview: the place the
// preview last drew the picture_idx-th of the slide's pictures, if that is
// a video that is open. 0 if not, or if the text has changed since the
// preview was drawn. A picture behind the words has no place of its own to
// click (view.c): it is all of page, as the presentation has it.
PRIVATE Video_Video*
_EditScreen_PreviewVideo(const App_State* app_state, Rng2F32 page, U64 picture_idx, Rng2F32* rect_out) {
   Video_Video* result = 0;
   Deck_Deck* deck = app_state->deck;

   if (app_state->slide_idx < deck->slide_count && app_state->editor != 0 &&
       app_state->editor->edit_count == g_edit_screen_view.hits_edit_count &&
       picture_idx < deck->slides[app_state->slide_idx].picture_count) {
      Deck_Slide*   slide = &deck->slides[app_state->slide_idx];
      Deck_Picture* picture = &slide->pictures[picture_idx];
      // A gif plays by itself, with no strip.
      if (picture->video == 0 || Video_NameIsMovingPicture(picture->path)) {
         return 0;
      }
      if (picture_idx == Deck_BackgroundOf(slide)) {
         *rect_out = page;
         return picture->video;
      }
      for (U64 i = 0; i < g_edit_screen_view.hit_count; i += 1) {
         View_Hit* hit = &g_edit_screen_view.hits[i];
         if (hit->text_range.min == picture->range.min && hit->text_range.max == picture->range.max) {
            *rect_out = hit->rect;
            result = picture->video;
            break;
         }
      }
   }

   return result;
}

// A slide added after the one the cursor is on (add), or that one moved a
// place later or earlier, and the deck made again from the text.
PRIVATE void
_EditScreen_ChangeSlides(App_State* app_state, B32 add, B32 to_later) {
   Editor_Editor* editor = app_state->editor;
   // The deck as the text is now: something this frame may have changed it.
   FR_SyncDeck(app_state);
   U64 slide_idx = Deck_SlideFromTextPos(app_state->deck, editor->cursor);
   if (add) {
      _EditScreen_AddSlideAfter(editor, app_state->deck, slide_idx);
   } else if (!_EditScreen_MoveSlide(editor, app_state->deck, slide_idx, to_later)) {
      StateOp_App_Notice(app_state->op_list)->notice = to_later ? Str8Lit("This is the last slide already") : Str8Lit("This is the first slide already");
   }
   editor->last_input_us = NowTimeUS();
   FR_SyncDeck(app_state);
   app_state->slide_idx = Deck_SlideFromTextPos(app_state->deck, editor->cursor);
}

////////////////////////////////
//~ bgz: state ops
//
// Everything the edit screen does to the text, the cursor and what is open.
// EditScreen_Input and EditScreen_Build push them; _FR_UpdateAppState runs them, and
// then makes the deck again from the text and finds the slide the cursor is
// on. An op that needs the deck of the text as an op before it left it makes
// it again itself (FR_SyncDeck).

// The mouse in the text: a press at pos, the button held and the mouse now
// at pos, and the wheel.
void
EditScreen_TextPress(App_State* app_state, StateOp_List* ops, EditScreen_TextPressOpParams* params) {
   UnusedVariable(ops);
   if (app_state->editor != 0) {
      Editor_Press(app_state->editor, app_state->frame_arena, params->box, params->pos, params->keeps_mark);
      Vim_AfterTextMouse(app_state);
   }
}
STATE_OP(EditScreen_TextPress)

void
EditScreen_TextDrag(App_State* app_state, StateOp_List* ops, EditScreen_TextDragOpParams* params) {
   UnusedVariable(ops);
   if (app_state->editor != 0) {
      Editor_Drag(app_state->editor, app_state->frame_arena, params->box, params->pos);
      Vim_AfterTextMouse(app_state);
   }
}
STATE_OP(EditScreen_TextDrag)

void
EditScreen_TextWheel(App_State* app_state, StateOp_List* ops, EditScreen_TextWheelOpParams* params) {
   UnusedVariable(ops);
   if (app_state->editor != 0) {
      Editor_Wheel(app_state->editor, params->box, params->notches);
   }
}
STATE_OP(EditScreen_TextWheel)

// F1, or a click on the Format panel's header: closes the list of pictures
// if that is what is open, else opens and closes the panel.
void
EditScreen_ToggleFormat(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   if (app_state->edit_screen.hide_text) {
      // The panel is on the left side, which is away: both come back.
      app_state->edit_screen.hide_text = 0;
      app_state->edit_screen.show_format = 1;
   } else if (app_state->edit_screen.show_pictures) {
      app_state->edit_screen.show_pictures = 0;
   } else {
      app_state->edit_screen.show_format = !app_state->edit_screen.show_format;
   }
}
STATE_OP_NO_PARAMS(EditScreen_ToggleFormat)

// Alt+[: the left side - the text, the Format panel and the status line -
// put away, so the preview has the whole window, and brought back.
void
EditScreen_ToggleText(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   app_state->edit_screen.hide_text = !app_state->edit_screen.hide_text;
   if (app_state->editor != 0) {
      app_state->editor->scroll_to_cursor = 1;
   }
}
STATE_OP_NO_PARAMS(EditScreen_ToggleText)

void
EditScreen_ClosePictures(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   app_state->edit_screen.show_pictures = 0;
}
STATE_OP_NO_PARAMS(EditScreen_ClosePictures)

// Esc: nothing selected, and no box in the preview around the piece the
// cursor is in.
void
EditScreen_Deselect(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor != 0) {
      // A text box a click made and left as it was goes.
      if (g_edit_screen_view.has_new_box) {
         editor->cursor = g_edit_screen_view.new_box_range.min;
         _EditScreen_TakeOutNewBox(app_state);
      }
      g_edit_screen_view.picked_count = 0;
      editor->mark = editor->cursor;
      g_caret_view.focus_hidden = 1;
      g_caret_view.focus_hidden_cursor = editor->cursor;
   }
}
STATE_OP_NO_PARAMS(EditScreen_Deselect)

// Bold, or code: the marks around what is selected.
void
EditScreen_Wrap(App_State* app_state, StateOp_List* ops, EditScreen_WrapOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor != 0 && _EditScreen_CanWrap(app_state)) {
      Editor_WrapSelection(editor, params->is_code ? Str8Lit("`") : Str8Lit("**"), params->is_code ? Str8Lit("code") : Str8Lit("bold"));
      Vim_StartTyping(app_state);
      editor->last_input_us = NowTimeUS();
   }
}
STATE_OP(EditScreen_Wrap)

// The words selected made a link, "[words]()", with the cursor between the
// ( and ) for its address to be typed. With none selected, "[link]()". One
// step to undo. For ops only.
PRIVATE void
_EditScreen_MakeLink(App_State* app_state) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || !_EditScreen_CanWrap(app_state)) {
      return;
   }
   String8 text = Editor_Text(editor);
   U64     start = Min(Min(editor->cursor, editor->mark), text.size);
   U64     end = Min(Max(editor->cursor, editor->mark), text.size);
   for (U64 i = start; i < end; i += 1) {
      if (text.str[i] == '\n' || text.str[i] == '[' || text.str[i] == ']') {
         StateOp_App_Notice(app_state->op_list)->notice = Str8Lit("A link is some words on one line, with no [ or ] in them");
         return;
      }
   }
   Temp    scratch = ScratchBegin(0, 0);
   String8 words = (start != end) ? Str8Substr(text, R1U64(start, end)) : Str8Lit("link");
   String8 link = PushStr8F(scratch.arena, "[%S]()", words);
   Editor_ReplaceRange(editor, start, end, link);
   Editor_SetCursor(editor, start + link.size - 1);
   Vim_StartTyping(app_state);
   editor->last_input_us = NowTimeUS();
   ScratchEnd(scratch);
}

void
EditScreen_MakeLink(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   _EditScreen_MakeLink(app_state);
}
STATE_OP_NO_PARAMS(EditScreen_MakeLink)

void
EditScreen_Save(App_State* app_state, StateOp_List* ops) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }
   if (Editor_Save(editor)) {
      StateOp_App_Notice(ops)->notice = Str8Lit("Saved");
      app_state->quit_warned = 0;

      // A picture that was not found is looked for again: saving is when
      // the file is likely to have been put in place.
      FR_SyncDeck(app_state);
      for (U64 i = 0; i < app_state->deck->slide_count; i += 1) {
         for (U64 k = 0; k < app_state->deck->slides[i].picture_count; k += 1) {
            app_state->deck->slides[i].pictures[k].load_failed = 0;
         }
      }
   } else {
      StateOp_App_Notice(ops)->notice = Str8Lit("Could not save: the file could not be written");
   }
}
STATE_OP_NO_PARAMS(EditScreen_Save)

// F5: from the edit screen to the presentation, at the slide the cursor is
// on.
void
EditScreen_Present(App_State* app_state, StateOp_List* ops) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }
   FR_SyncDeck(app_state);
   app_state->slide_idx = Deck_SlideFromTextPos(app_state->deck, editor->cursor);
   // A board is not shown: from one, the slide after it - or, with none,
   // the one before.
   U64 shown_idx = Deck_SlideToShow(app_state->deck, app_state->slide_idx, 1);
   if (shown_idx >= app_state->deck->slide_count) {
      shown_idx = Deck_SlideToShow(app_state->deck, app_state->slide_idx, -1);
   }
   if (shown_idx < app_state->deck->slide_count) {
      app_state->slide_idx = shown_idx;
      app_state->step_idx = 0;
      app_state->is_editing = 0;
      // Presenting shows every block from its top (caret\caret.c).
      Caret_ScrollToTop();
      g_edit_screen_view.hit_count = 0; // not drawn while presenting, and the window can change
      g_edit_screen_view.box_count = 0;
      Place_GiveUp(); // a drag under way: the piece back where it was
      app_state->present.fade_active = 0;
      app_state->slide_changed_us = 0;
   } else {
      StateOp_App_Notice(ops)->notice = Str8Lit("Nothing to present yet: start a slide with  # Title  or  @slide");
   }
}
STATE_OP_NO_PARAMS(EditScreen_Present)

// The slide the cursor is on moved a place later or earlier, and a slide
// added after it.
void
EditScreen_MoveSlide(App_State* app_state, StateOp_List* ops, EditScreen_MoveSlideOpParams* params) {
   UnusedVariable(ops);
   if (app_state->editor != 0) {
      _EditScreen_ChangeSlides(app_state, 0, params->to_later);
   }
}
STATE_OP(EditScreen_MoveSlide)

void
EditScreen_AddSlide(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   if (app_state->editor != 0) {
      _EditScreen_ChangeSlides(app_state, 1, 0);
   }
}
STATE_OP_NO_PARAMS(EditScreen_AddSlide)

// The idx-th picture of the preview's slide changed for the file at path
// (on ops->arena): its line's name written over, as a picture clicked and
// another dropped is, and its @place line kept.
void
EditScreen_ReplacePicture(App_State* app_state, StateOp_List* ops, EditScreen_ReplacePictureOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }
   FR_SyncDeck(app_state);
   Deck_Deck* deck = app_state->deck;
   if (app_state->slide_idx < deck->slide_count && params->idx < deck->slides[app_state->slide_idx].picture_count) {
      Rng1U64 range = deck->slides[app_state->slide_idx].pictures[params->idx].range;
      if (range.max <= editor->size && range.max > range.min) {
         // Selected, which is what says: this one, not one more.
         Editor_SetCursor(editor, range.max);
         editor->mark = range.min;
         _EditScreen_DropPicture(app_state, params->path);
      }
   }
}
STATE_OP(EditScreen_ReplacePicture)

void
EditScreen_ToggleVideo(App_State* app_state, StateOp_List* ops, EditScreen_ToggleVideoOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }
   FR_SyncDeck(app_state);
   Deck_Deck* deck = app_state->deck;
   if (app_state->slide_idx >= deck->slide_count) {
      return;
   }
   Temp        scratch = ScratchBegin(0, 0);
   U64         slide_idx = app_state->slide_idx;
   Deck_Slide* slide = &deck->slides[slide_idx];
   B32         loop = slide->video_loop;
   B32         mute = slide->video_mute;
   B32         manual = slide->video_manual;
   if (params->word == EditScreen_VideoWord_Loop) {
      loop = !loop;
   } else if (params->word == EditScreen_VideoWord_Mute) {
      mute = !mute;
   } else {
      manual = !manual;
   }
   String8 line = Str8Lit("");
   if (loop || mute || manual) {
      line = PushStr8F(scratch.arena, "@video%s%s%s", loop ? " loop" : "", mute ? " mute" : "", manual ? " manual" : "");
   }

   // The slide's @video lines, the last first: the first is written over,
   // the others go. What is picked stays picked: the menu is on it.
   B32     was_picked = EditScreen_PickedIsGood(app_state);
   U64     undo_before = editor->undo_count;
   Rng1U64 range = _EditScreen_TextRangeFromSlide(editor, deck, slide_idx);
   B32     is_written = 0;
   U64     first_video_start = 0;
   B32     has_video_line = 0;
   {
      String8 text = Editor_Text(editor);
      for (U64 pos = range.min; pos < range.max;) {
         U64 line_start = pos;
         while (pos < range.max && text.str[pos] != '\n') pos += 1;
         U64 first = line_start;
         while (first < pos && (text.str[first] == ' ' || text.str[first] == '\t')) first += 1;
         if (!has_video_line && Str8Match(Str8Prefix(Str8Substr(text, R1U64(first, pos)), 6), Str8Lit("@video"), StringMatchFlag_CaseInsensitive)) {
            has_video_line = 1;
            first_video_start = line_start;
         }
         pos += 1;
      }
   }
   U64 line_end = Min(range.max, editor->size);
   while (line_end > range.min) {
      String8 text = Editor_Text(editor);
      // The line that ends at or before line_end.
      U64 end = line_end;
      if (end > range.min && end <= text.size && end > 0 && text.str[end - 1] == '\n') {
         end -= 1;
      }
      U64 line_start = end;
      while (line_start > range.min && text.str[line_start - 1] != '\n') line_start -= 1;
      U64 first = line_start;
      while (first < end && (text.str[first] == ' ' || text.str[first] == '\t')) first += 1;
      if (Str8Match(Str8Prefix(Str8Substr(text, R1U64(first, end)), 6), Str8Lit("@video"), StringMatchFlag_CaseInsensitive)) {
         if (line_start == first_video_start && line.size != 0) {
            _EditScreen_ReplaceKeepingCursor(editor, line_start, end, line);
            is_written = 1;
         } else {
            // With its line ending.
            _EditScreen_ReplaceKeepingCursor(editor, line_start, Min(end + 1, text.size), Str8Lit(""));
         }
      }
      if (line_start <= range.min) {
         break;
      }
      line_end = line_start;
   }
   if (!is_written && line.size != 0) {
      FR_SyncDeck(app_state);
      if (slide_idx < app_state->deck->slide_count) {
         _EditScreen_PutSlideLine(editor, &app_state->deck->slides[slide_idx], line);
      }
   }
   Editor_JoinUndoSince(editor, undo_before);
   FR_SyncDeck(app_state);
   EditScreen_KeepPicked(app_state, was_picked);
   editor->last_input_us = NowTimeUS();
   ScratchEnd(scratch);
}
STATE_OP(EditScreen_ToggleVideo)

// The shape's @shape line written again with the change, as one step to
// undo. What is picked stays picked: the menu is on it.
void
EditScreen_ChangeShape(App_State* app_state, StateOp_List* ops, EditScreen_ChangeShapeOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }
   FR_SyncDeck(app_state);
   Deck_Deck* deck = app_state->deck;
   if (app_state->slide_idx >= deck->slide_count || params->idx >= deck->slides[app_state->slide_idx].picture_count ||
       !deck->slides[app_state->slide_idx].pictures[params->idx].is_shape) {
      return;
   }
   Temp          scratch = ScratchBegin(0, 0);
   Deck_Picture* shape = &deck->slides[app_state->slide_idx].pictures[params->idx];
   B32           is_line = (shape->shape == Deck_ShapeKind_Line || shape->shape == Deck_ShapeKind_Arrow);
   B32           outline = shape->shape_outline;
   U32           way = shape->shape_way;
   String8       color_name = shape->shape_has_color ? PushStr8Copy(scratch.arena, shape->shape_color_name) : Str8Zero();
   if (params->change == EditScreen_ShapeChange_Color) {
      color_name = (params->named_idx < DECK_NAMED_COLOR_COUNT) ? Deck_NamedColorFromIdx(params->named_idx).name : Str8Zero();
   } else if (params->change == EditScreen_ShapeChange_Outline) {
      outline = !outline;
   } else if (params->change == EditScreen_ShapeChange_Turn) {
      way = (way + 1) % DECK_SHAPE_WAY_COUNT;
   }
   String8 line = PushStr8F(scratch.arena, "@shape %S%s%S%s%s%S", Deck_ShapeName(shape->shape), is_line ? " " : "",
                            is_line ? Deck_ShapeWayName(way) : Str8Zero(), (!is_line && outline) ? " outline" : "",
                            color_name.size != 0 ? " " : "", color_name);

   // The words of the line, from its first to its end.
   String8 text = Editor_Text(editor);
   U64     start = Min(shape->range.min, text.size);
   while (start > 0 && text.str[start - 1] != '\n') start -= 1;
   while (start < text.size && (text.str[start] == ' ' || text.str[start] == '\t')) start += 1;
   U64 end = start;
   while (end < text.size && text.str[end] != '\n') end += 1;

   B32 was_picked = EditScreen_PickedIsGood(app_state);
   _EditScreen_ReplaceKeepingCursor(editor, start, end, line);
   EditScreen_KeepPicked(app_state, was_picked);
   editor->last_input_us = NowTimeUS();
   ScratchEnd(scratch);
}
STATE_OP(EditScreen_ChangeShape)

// A shape from the menu on the slide showing: its @place line and its
// @shape line at the end of the slide's lines, after an empty line - an
// @place right under a picture with none would be that one's.
void
EditScreen_AddShape(App_State* app_state, StateOp_List* ops, EditScreen_AddShapeOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }
   FR_SyncDeck(app_state);
   Deck_Deck* deck = app_state->deck;
   if (app_state->slide_idx >= deck->slide_count) {
      return;
   }
   Temp    scratch = ScratchBegin(0, 0);
   Rng1U64 range = _EditScreen_TextRangeFromSlide(editor, deck, app_state->slide_idx);
   String8 text = Editor_Text(editor);
   String8 piece = Str8Substr(text, range);
   B32     ends_line = (piece.size == 0 || piece.str[piece.size - 1] == '\n');
   B32     ends_empty = (piece.size >= 2 && piece.str[piece.size - 1] == '\n' && piece.str[piece.size - 2] == '\n');
   String8 before = !ends_line ? Str8Lit("\n\n") : !ends_empty ? Str8Lit("\n") : Str8Lit("");
   String8 after = (range.max < text.size) ? Str8Lit("\n") : Str8Lit("");
   Rng2F32 place = params->place;
   String8 place_line = PushStr8F(scratch.arena, "@place picture %.3f %.3f %.3f %.3f\n", place.min.x, place.min.y,
                                  place.max.x - place.min.x, place.max.y - place.min.y);
   String8 shape_line = PushStr8F(scratch.arena, "@shape %S", Deck_ShapeName(params->kind));
   String8 added = PushStr8F(scratch.arena, "%S%S%S\n%S", before, place_line, shape_line, after);
   Editor_ReplaceRange(editor, range.max, range.max, added);
   // At the end of its @shape line, where more of its words would go.
   Editor_SetCursor(editor, range.max + before.size + place_line.size + shape_line.size);
   editor->last_input_us = NowTimeUS();
   ScratchEnd(scratch);
}
STATE_OP(EditScreen_AddShape)

// How much of a piece of the slide showing shows, in percent: its @opacity
// line's, or 100.
PRIVATE U32
_EditScreen_OpacityPercent(const App_State* app_state, Deck_PlaceKind kind, U64 idx) {
   F32        opacity = 1.0f;
   Deck_Deck* deck = app_state->deck;
   if (app_state->slide_idx < deck->slide_count) {
      Deck_Slide* slide = &deck->slides[app_state->slide_idx];
      if (kind == Deck_PlaceKind_Picture && idx < slide->picture_count) {
         opacity = slide->pictures[idx].has_opacity ? slide->pictures[idx].opacity : 1.0f;
      } else if (kind == Deck_PlaceKind_Text && idx < slide->box_count) {
         opacity = slide->boxes[idx].look.has_opacity ? slide->boxes[idx].look.opacity : 1.0f;
      } else if (kind == Deck_PlaceKind_Title) {
         opacity = slide->title_look.has_opacity ? slide->title_look.opacity : 1.0f;
      }
   }
   return (U32)(opacity * 100.0f + 0.5f);
}

// The piece's @opacity line (deck.h) written over the one it has, or as a
// new line above its own, or at 100 taken out: one step to undo. What is
// picked stays picked: the menu is on it.
void
EditScreen_SetOpacity(App_State* app_state, StateOp_List* ops, EditScreen_SetOpacityOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }
   FR_SyncDeck(app_state);
   Deck_Deck* deck = app_state->deck;
   if (app_state->slide_idx >= deck->slide_count) {
      return;
   }
   Deck_Slide* slide = &deck->slides[app_state->slide_idx];
   B32         has_line = 0;
   Rng1U64     old_line = {0};
   char*       whose = "";
   if (params->kind == Deck_PlaceKind_Picture && params->idx < slide->picture_count) {
      has_line = slide->pictures[params->idx].has_opacity;
      old_line = slide->pictures[params->idx].opacity_line;
      whose = "picture ";
   } else if (params->kind == Deck_PlaceKind_Text && params->idx < slide->box_count) {
      has_line = slide->boxes[params->idx].look.has_opacity;
      old_line = slide->boxes[params->idx].look.opacity_line;
   } else if (params->kind == Deck_PlaceKind_Title && slide->title.size != 0) {
      has_line = slide->title_look.has_opacity;
      old_line = slide->title_look.opacity_line;
      whose = "title ";
   } else {
      return;
   }

   B32 was_picked = EditScreen_PickedIsGood(app_state);
   if (params->percent >= 100) {
      if (has_line) {
         EditScreen_TakeOutLine(editor, old_line);
      }
   } else {
      Temp    scratch = ScratchBegin(0, 0);
      String8 line = PushStr8F(scratch.arena, "@opacity %s%u", whose, params->percent);
      EditScreen_PutLineFor(editor, slide, params->kind, params->idx, has_line, old_line, line);
      ScratchEnd(scratch);
   }
   EditScreen_KeepPicked(app_state, was_picked);
   editor->last_input_us = NowTimeUS();
}
STATE_OP(EditScreen_SetOpacity)

// Which press, presenting, a piece of the slide showing comes in on: its
// @step line's, or 0 (at once) - not its animations'. Into has_out and
// line_out, its line.
PRIVATE U32
_EditScreen_StepOf(const App_State* app_state, Deck_PlaceKind kind, U64 idx, B32* has_out, Rng1U64* line_out) {
   Deck_Deck* deck = app_state->deck;
   Deck_Look* look = 0;
   U32        result = 0;
   *has_out = 0;
   if (app_state->slide_idx < deck->slide_count) {
      Deck_Slide* slide = &deck->slides[app_state->slide_idx];
      if (kind == Deck_PlaceKind_Picture && idx < slide->picture_count) {
         *has_out = slide->pictures[idx].has_step;
         *line_out = slide->pictures[idx].step_line;
      } else if (kind == Deck_PlaceKind_Text && idx < slide->box_count) {
         look = &slide->boxes[idx].look;
      } else if (kind == Deck_PlaceKind_Title && slide->title.size != 0) {
         look = &slide->title_look;
      }
   }
   if (look != 0) {
      *has_out = look->has_step;
      *line_out = look->step_line;
   }
   if (*has_out && app_state->editor != 0) {
      result = _EditScreen_StepWritten(Editor_Text(app_state->editor), *line_out);
   }
   return result;
}

// The piece's @step line (deck.h) written over the one it has, or as a new
// line above its own, or at 0 taken out: one step to undo.
void
EditScreen_SetStep(App_State* app_state, StateOp_List* ops, EditScreen_SetStepOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }
   FR_SyncDeck(app_state);
   Deck_Deck* deck = app_state->deck;
   if (app_state->slide_idx >= deck->slide_count) {
      return;
   }
   Deck_Slide* slide = &deck->slides[app_state->slide_idx];
   B32         has_line = 0;
   Rng1U64     old_line = {0};
   _EditScreen_StepOf(app_state, params->kind, params->idx, &has_line, &old_line);
   char* whose = (params->kind == Deck_PlaceKind_Picture) ? "picture " : (params->kind == Deck_PlaceKind_Title) ? "title " : "";

   B32 was_picked = EditScreen_PickedIsGood(app_state);
   if (params->step == 0) {
      if (has_line) {
         EditScreen_TakeOutLine(editor, old_line);
      }
   } else {
      Temp    scratch = ScratchBegin(0, 0);
      String8 line = PushStr8F(scratch.arena, "@step %s%u", whose, Min(params->step, DECK_STEP_MAX));
      EditScreen_PutLineFor(editor, slide, params->kind, params->idx, has_line, old_line, line);
      ScratchEnd(scratch);
   }
   EditScreen_KeepPicked(app_state, was_picked);
   editor->last_input_us = NowTimeUS();
}
STATE_OP(EditScreen_SetStep)

// The nth of a piece of the slide showing's @animate lines, in the order they
// play (Deck_Slide's anims), or 0 when it has fewer. How many it has to
// count_out.
PRIVATE Deck_Anim*
_EditScreen_AnimOf(const App_State* app_state, Deck_PlaceKind kind, U64 idx, U64 nth, U64* count_out) {
   Deck_Deck* deck = app_state->deck;
   Deck_Anim* result = 0;
   U64        count = 0;
   if (app_state->slide_idx < deck->slide_count) {
      Deck_Slide* slide = &deck->slides[app_state->slide_idx];
      for (U64 i = 0; i < slide->anim_count; i += 1) {
         if (slide->anims[i].kind == kind && slide->anims[i].idx == idx) {
            if (count == nth) {
               result = &slide->anims[i];
            }
            count += 1;
         }
      }
   }
   *count_out = count;
   return result;
}

// The nth of the piece's @animate lines (deck.h) written over, or as a new
// line under the piece's others, or taken out: one step to undo. With at,
// when the lines' order is not the order wanted, each of the press's gets an
// order word, 1 on; when it is, none has one. What is picked stays picked:
// the Animations pane is on it, and on the animation where it now is.
void
EditScreen_SetAnim(App_State* app_state, StateOp_List* ops, EditScreen_SetAnimOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }
   FR_SyncDeck(app_state);
   Deck_Deck* deck = app_state->deck;
   if (app_state->slide_idx >= deck->slide_count) {
      return;
   }
   Deck_Slide* slide = &deck->slides[app_state->slide_idx];
   B32         is_there = ((params->kind == Deck_PlaceKind_Picture && params->idx < slide->picture_count) ||
                   (params->kind == Deck_PlaceKind_Text && params->idx < slide->box_count) ||
                   (params->kind == Deck_PlaceKind_Title && slide->title.size != 0));
   U64         count = 0;
   Deck_Anim*  old = _EditScreen_AnimOf(app_state, params->kind, params->idx, params->nth, &count);
   if (!is_there || params->nth > count || (old == 0 && params->remove)) {
      return;
   }

   B32   was_picked = EditScreen_PickedIsGood(app_state);
   Temp  scratch = ScratchBegin(0, 0);
   char* whose_words[Deck_PlaceKind_COUNT] = {"picture ", "", "title "};
   U64   nth = params->nth;
   if (params->remove) {
      EditScreen_TakeOutLine(editor, old->line);
      nth = (nth > 0) ? nth - 1 : 0;
   } else if (!params->has_at) {
      String8 line = PushStr8F(scratch.arena, "@animate %s%S", whose_words[params->kind], Deck_AnimWords(scratch.arena, &params->anim));
      EditScreen_PutLineFor(editor, slide, params->kind, params->idx, old != 0, (old != 0) ? old->line : R1U64(0, 0), line);
   } else {
      //- bgz: the others of its press, as they play, and where its line is
      // or goes
      Deck_Anim anim = params->anim;
      B32       has_step = 0;
      Rng1U64   step_line = {0};
      U32       press = anim.has_click ? anim.click : _EditScreen_StepOf(app_state, params->kind, params->idx, &has_step, &step_line);
      U64       pos = slide->text_pos;
      if (old != 0) {
         pos = old->line.min;
      } else if (params->kind == Deck_PlaceKind_Picture) {
         pos = slide->pictures[params->idx].range.min;
      } else if (params->kind == Deck_PlaceKind_Title) {
         pos = slide->title_range.min;
      } else if (slide->boxes[params->idx].first_item != 0) {
         pos = slide->boxes[params->idx].first_item->text_range.min;
      }
      Deck_Anim* others[DECK_MAX_ANIMS];
      U64        other_count = 0;
      U64        nth_before = 0;
      for (U64 i = 0; i < slide->anim_count; i += 1) {
         Deck_Anim* other = &slide->anims[i];
         B32        is_its = (other->kind == params->kind && other->idx == params->idx);
         if (other == old) {
            continue;
         }
         if (other->step == press) {
            others[other_count] = other;
            other_count += 1;
         } else if (is_its && other->step < press) {
            nth_before += 1;
         }
      }
      U64 at = Min(params->at, other_count);

      //- bgz: whether the lines give that order: the others' lines in the
      // order they play, and its own as many down as it is
      B32 needs_order = 0;
      U64 lines_above = 0;
      for (U64 i = 0; i < other_count; i += 1) {
         lines_above += (others[i]->line.min < pos);
         needs_order |= (i > 0 && others[i - 1]->line.min > others[i]->line.min);
         nth_before += (i < at && others[i]->kind == params->kind && others[i]->idx == params->idx);
      }
      needs_order |= (lines_above != at);
      anim.has_order = needs_order;
      anim.order = needs_order ? (U32)at + 1 : 0;
      nth = nth_before;

      //- bgz: the lines to write, last in the text first, so that each
      // one's place is still as the deck has it
      Deck_Anim* writes[DECK_MAX_ANIMS + 1];
      U64        write_pos[DECK_MAX_ANIMS + 1];
      U32        write_order[DECK_MAX_ANIMS + 1];
      U64        write_count = 0;
      for (U64 i = 0; i <= other_count; i += 1) {
         Deck_Anim* other = (i < other_count) ? others[i] : 0;
         U32        order = (U32)((other == 0) ? at : (i < at) ? i : i + 1) + 1;
         if (other != 0 && other->has_order == needs_order && (!needs_order || other->order == order)) {
            continue;
         }
         U64 k = write_count;
         U64 at_pos = (other != 0) ? other->line.min : pos;
         while (k > 0 && write_pos[k - 1] < at_pos) {
            writes[k] = writes[k - 1];
            write_pos[k] = write_pos[k - 1];
            write_order[k] = write_order[k - 1];
            k -= 1;
         }
         writes[k] = other;
         write_pos[k] = at_pos;
         write_order[k] = order;
         write_count += 1;
      }
      for (U64 i = 0; i < write_count; i += 1) {
         Deck_Anim* other = writes[i];
         if (other == 0) {
            String8 line = PushStr8F(scratch.arena, "@animate %s%S", whose_words[params->kind], Deck_AnimWords(scratch.arena, &anim));
            EditScreen_PutLineFor(editor, slide, params->kind, params->idx, old != 0, (old != 0) ? old->line : R1U64(0, 0), line);
         } else {
            Deck_Anim written = *other;
            written.has_order = needs_order;
            written.order = needs_order ? write_order[i] : 0;
            String8 line = PushStr8F(scratch.arena, "@animate %s%S", whose_words[(other->kind < Deck_PlaceKind_COUNT) ? other->kind : 1],
                                     Deck_AnimWords(scratch.arena, &written));
            _EditScreen_ReplaceKeepingCursor(editor, other->line.min, other->line.max, line);
         }
      }
   }
   ScratchEnd(scratch);

   if (g_edit_screen_view.anims_has_sel && g_edit_screen_view.anims_sel_kind == params->kind && g_edit_screen_view.anims_sel_idx == params->idx) {
      g_edit_screen_view.anims_sel_nth = nth;
   }
   if (g_edit_screen_view.anim_playing && !g_edit_screen_view.anim_play_all && g_edit_screen_view.anim_play_kind == params->kind && g_edit_screen_view.anim_play_idx == params->idx) {
      g_edit_screen_view.anim_play_nth = nth;
   }
   EditScreen_KeepPicked(app_state, was_picked);
   editor->last_input_us = NowTimeUS();
}
STATE_OP(EditScreen_SetAnim)

// The slide showing's @step bullets line (deck.h) written, or taken out when
// it has one: one step to undo.
void
EditScreen_ToggleStepBullets(App_State* app_state, StateOp_List* ops) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }
   FR_SyncDeck(app_state);
   Deck_Deck* deck = app_state->deck;
   if (app_state->slide_idx >= deck->slide_count) {
      return;
   }
   Deck_Slide* slide = &deck->slides[app_state->slide_idx];
   if (slide->step_bullets) {
      EditScreen_TakeOutLine(editor, slide->step_bullets_line);
   } else {
      _EditScreen_PutSlideLine(editor, slide, Str8Lit("@step bullets"));
      StateOp_App_Notice(ops)->notice = Str8Lit("Presenting, this slide's bullets come in one press at a time");
   }
   editor->last_input_us = NowTimeUS();
}
STATE_OP_NO_PARAMS(EditScreen_ToggleStepBullets)

// A piece's opacity fields, into has_out and opacity_out: 0 if there is no
// such piece.
PRIVATE B32
_EditScreen_OpacityFields(Deck_Slide* slide, Deck_PlaceKind kind, U64 idx, B32** has_out, F32** opacity_out) {
   B32 result = 1;
   if (kind == Deck_PlaceKind_Picture && idx < slide->picture_count) {
      *has_out = &slide->pictures[idx].has_opacity;
      *opacity_out = &slide->pictures[idx].opacity;
   } else if (kind == Deck_PlaceKind_Text && idx < slide->box_count) {
      *has_out = &slide->boxes[idx].look.has_opacity;
      *opacity_out = &slide->boxes[idx].look.opacity;
   } else if (kind == Deck_PlaceKind_Title) {
      *has_out = &slide->title_look.has_opacity;
      *opacity_out = &slide->title_look.opacity;
   } else {
      result = 0;
   }
   return result;
}

// While the slider's bar is held: the slide is drawn with the opacity the
// mouse has, as a piece being dragged is drawn where the mouse has it
// (place\place.c): put on drawn, a copy of slide_idx made to be drawn. The
// deck's text is not changed until the button comes up.
PRIVATE void
_EditScreen_PutOpacity(const App_State* app_state, U64 slide_idx, Deck_Slide* drawn) {
   B32* has = 0;
   F32* opacity = 0;
   B32  is_written = (g_edit_screen_view.opacity_written && app_state->editor != 0 &&
                     app_state->editor->edit_count == g_edit_screen_view.opacity_written_edit_count);
   if (g_edit_screen_view.opacity_open && (g_edit_screen_view.opacity_held || is_written) && slide_idx == app_state->slide_idx &&
       _EditScreen_OpacityFields(drawn, g_edit_screen_view.opacity_kind, g_edit_screen_view.opacity_idx, &has, &opacity)) {
      *has = 1;
      *opacity = (F32)g_edit_screen_view.opacity_held_percent / 100.0f;
   }
}

// The notes strip under the slide. A click on a note: the cursor to pos,
// the end of its line, to go on typing it. With adds, a new "@note " line
// at the end of the slide the cursor is on first, and the cursor after it.
// What is typed is the note's, and shows in the strip: Esc when it is done.
void
EditScreen_GoToNote(App_State* app_state, StateOp_List* ops, EditScreen_GoToNoteOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }
   if (params->adds) {
      FR_SyncDeck(app_state);
      Deck_Deck* deck = app_state->deck;
      if (deck->slide_count == 0) {
         return;
      }
      // Under the slide's last line that has anything on it.
      Rng1U64 range = _EditScreen_TextRangeFromSlide(editor, deck, Deck_SlideFromTextPos(deck, editor->cursor));
      String8 text = Editor_Text(editor);
      U64     at = Min(range.max, text.size);
      while (at > range.min && (text.str[at - 1] == '\n' || text.str[at - 1] == ' ' || text.str[at - 1] == '\t')) at -= 1;
      String8 added = (at == 0) ? Str8Lit("@note ") : Str8Lit("\n@note ");
      // An empty line is kept before the next slide.
      B32 needs_end = (at < text.size && !(at + 1 < text.size && text.str[at] == '\n' && text.str[at + 1] == '\n'));
      U64 undo_before = editor->undo_count;
      if (needs_end && at < text.size && text.str[at] != '\n') {
         Editor_ReplaceRange(editor, at, at, Str8Lit("\n"));
      }
      Editor_ReplaceRange(editor, at, at, added);
      Editor_JoinUndoSince(editor, undo_before);
      Editor_SetCursor(editor, at + added.size);
   } else if (params->edit_count == editor->edit_count) {
      Editor_SetCursor(editor, Min(params->pos, editor->size));
   } else {
      return;
   }
   g_edit_screen_view.picked_count = 0;
   Vim_StartTyping(app_state);
   editor->last_input_us = NowTimeUS();
}
STATE_OP(EditScreen_GoToNote)

void
EditScreen_ClipWords(App_State* app_state, StateOp_List* ops, EditScreen_ClipWordsOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }
   U64 start = Min(editor->cursor, editor->mark);
   U64 end = Max(editor->cursor, editor->mark);
   if (params->clip == EditScreen_WordsClip_Paste) {
      String8 text = Editor_CleanText(app_state->frame_arena, Core_WM_GetClipboardText(app_state->frame_arena));
      if (text.size != 0) {
         Editor_Insert(editor, text, Editor_EditKind_Other);
      }
   } else if (end > start && end <= editor->size) {
      Core_WM_SetClipboardText(Str8(editor->text + start, end - start));
      if (params->clip == EditScreen_WordsClip_Cut) {
         Editor_Insert(editor, Str8Zero(), Editor_EditKind_Other);
      }
   }
   editor->last_input_us = NowTimeUS();
}
STATE_OP(EditScreen_ClipWords)

// The slide the cursor is on given a layout: its @layout line.
void
EditScreen_SetLayout(App_State* app_state, StateOp_List* ops, EditScreen_SetLayoutOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor != 0 && params->layout < Deck_Layout_COUNT) {
      FR_SyncDeck(app_state);
      _EditScreen_WriteLayout(editor, app_state->deck, Deck_SlideFromTextPos(app_state->deck, editor->cursor), params->layout);
      editor->last_input_us = NowTimeUS();
   }
}
STATE_OP(EditScreen_SetLayout)

// 1 if a slide's piece of the text starts it wherever it is put: with a
// # Title, a ---, an @slide or an @canvas - or lines about it above its
// title. The deck's first slide can start with none of those.
PRIVATE B32
_EditScreen_SlideStartsItself(String8 piece, Deck_Slide* slide) {
   B32 result = 0;
   U64 i = 0;
   while (i < piece.size && (piece.str[i] == ' ' || piece.str[i] == '\t' || piece.str[i] == '\n')) i += 1;
   if (i < piece.size) {
      String8 rest = Str8Skip(piece, i);
      if (rest.str[0] == '#') {
         result = slide->is_canvas ? 0 : !(rest.size > 1 && rest.str[1] == '#');
      } else if (rest.str[0] == '-') {
         result = (rest.size >= 3 && rest.str[1] == '-' && rest.str[2] == '-');
      } else if (rest.str[0] == '@') {
         result = (Str8Match(Str8Prefix(rest, 6), Str8Lit("@slide"), StringMatchFlag_CaseInsensitive) ||
                   Str8Match(Str8Prefix(rest, 7), Str8Lit("@canvas"), StringMatchFlag_CaseInsensitive) || slide->title_range.max != 0);
      }
   }
   return result;
}

void
EditScreen_ChangeSlide(App_State* app_state, StateOp_List* ops, EditScreen_ChangeSlideOpParams* params) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }
   FR_SyncDeck(app_state);
   Deck_Deck* deck = app_state->deck;
   if (deck->slide_count == 0) {
      return;
   }
   Temp        scratch = ScratchBegin(0, 0);
   U64         slide_idx = Deck_SlideFromTextPos(deck, editor->cursor);
   Deck_Slide* slide = &deck->slides[slide_idx];
   Rng1U64     range = _EditScreen_TextRangeFromSlide(editor, deck, slide_idx);
   String8     text = Editor_Text(editor);
   String8     piece = Str8Substr(text, range);
   U64         undo_before = editor->undo_count;

   if (params->change == EditScreen_SlideChange_Duplicate) {
      // On lines of its own, an empty line before it, and starting a slide
      // by itself - which the deck's first may not.
      B32     ends_line = (piece.size == 0 || piece.str[piece.size - 1] == '\n');
      B32     ends_empty = (piece.size >= 2 && piece.str[piece.size - 1] == '\n' && piece.str[piece.size - 2] == '\n');
      String8 before = !ends_line ? Str8Lit("\n\n") : !ends_empty ? Str8Lit("\n") : Str8Lit("");
      String8 start = _EditScreen_SlideStartsItself(piece, slide) ? Str8Lit("") : Str8Lit("---\n");
      String8 after = (range.max < text.size && !ends_line) ? Str8Lit("\n\n") : Str8Lit("");
      String8 added = PushStr8F(scratch.arena, "%S%S%S%S", before, start, piece, after);
      Editor_ReplaceRange(editor, range.max, range.max, added);
      Editor_SetCursor(editor, range.max + before.size);
   } else if (params->change == EditScreen_SlideChange_Delete) {
      // The slide after a first that did not start itself is the first now,
      // and still starts itself.
      Editor_ReplaceRange(editor, range.min, range.max, Str8Lit(""));
      Editor_SetCursor(editor, Min(range.min, editor->size));
      StateOp_App_Notice(ops)->notice = Str8Lit("Slide deleted      Ctrl+Z brings it back");
   } else {
      // The line the slide starts with.
      U64 first = 0;
      while (first < piece.size && (piece.str[first] == ' ' || piece.str[first] == '\t' || piece.str[first] == '\n')) first += 1;
      U64 line_end = first;
      while (line_end < piece.size && piece.str[line_end] != '\n') line_end += 1;
      String8 line = Str8Substr(piece, R1U64(first, line_end));
      B32     is_rule = (line.size >= 3 && line.str[0] == '-' && line.str[1] == '-' && line.str[2] == '-') ||
                    Str8Match(Str8Prefix(line, 6), Str8Lit("@slide"), StringMatchFlag_CaseInsensitive);
      B32     is_canvas_line = Str8Match(Str8Prefix(line, 7), Str8Lit("@canvas"), StringMatchFlag_CaseInsensitive);
      if (slide->is_canvas && is_canvas_line) {
         // With a # line next, that is the slide's title and starts it:
         // the @canvas line goes. Else a --- starts it.
         U64 next = line_end;
         while (next < piece.size && (piece.str[next] == ' ' || piece.str[next] == '\t' || piece.str[next] == '\n')) next += 1;
         B32 title_is_next = (next < piece.size && piece.str[next] == '#' && !(next + 1 < piece.size && piece.str[next + 1] == '#'));
         if (title_is_next) {
            _EditScreen_ReplaceKeepingCursor(editor, range.min + first, range.min + next, Str8Lit(""));
         } else {
            _EditScreen_ReplaceKeepingCursor(editor, range.min + first, range.min + line_end, Str8Lit("---"));
         }
      } else if (!slide->is_canvas && is_rule) {
         _EditScreen_ReplaceKeepingCursor(editor, range.min + first, range.min + line_end, Str8Lit("@canvas"));
      } else if (!slide->is_canvas) {
         // A # Title, or words: the board starts above them, and the title
         // is a heading on it.
         _EditScreen_ReplaceKeepingCursor(editor, range.min + first, range.min + first, Str8Lit("@canvas\n"));
      }
   }
   Editor_JoinUndoSince(editor, undo_before);
   editor->last_input_us = NowTimeUS();
   FR_SyncDeck(app_state);
   app_state->slide_idx = Deck_SlideFromTextPos(app_state->deck, editor->cursor);
   ScratchEnd(scratch);
}
STATE_OP(EditScreen_ChangeSlide)

// Every line the selection is in - or the cursor's - made a line of that
// kind: what it starts with taken off, and the kind's put on. Not a
// picture's line, an @ line, an empty one, or a slide's # Title. One step
// to undo, and the lines left selected.
void
EditScreen_SetLineKind(App_State* app_state, StateOp_List* ops, EditScreen_SetLineKindOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }
   FR_SyncDeck(app_state);
   Deck_Deck* deck = app_state->deck;
   B32        on_board = (deck->slide_count != 0 && deck->slides[Deck_SlideFromTextPos(deck, editor->cursor)].is_canvas);
   String8    prefix = (params->kind == EditScreen_LineKind_Bullet)        ? Str8Lit("- ")
                       : (params->kind == EditScreen_LineKind_InnerBullet) ? Str8Lit("  - ")
                       : (params->kind == EditScreen_LineKind_Heading)     ? Str8Lit("## ")
                                                                     : Str8Lit("");
   U64 sel_min = Min(editor->cursor, editor->mark);
   U64 sel_max = Max(editor->cursor, editor->mark);
   U64 first_start = sel_min;
   {
      String8 text = Editor_Text(editor);
      while (first_start > 0 && text.str[first_start - 1] != '\n') first_start -= 1;
   }
   // A selection that ends at the start of a line is not in that line.
   U64 last_pos = (sel_max > sel_min && sel_max > first_start) ? sel_max - 1 : sel_max;
   U64 end = last_pos;
   {
      String8 text = Editor_Text(editor);
      while (end < text.size && text.str[end] != '\n') end += 1;
   }

   // The last line first: the ones before it stay where they are.
   U64 undo_before = editor->undo_count;
   U64 line_end = end;
   for (;;) {
      String8 text = Editor_Text(editor);
      U64     line_start = line_end;
      while (line_start > 0 && text.str[line_start - 1] != '\n') line_start -= 1;
      U64 first = line_start;
      while (first < line_end && (text.str[first] == ' ' || text.str[first] == '\t')) first += 1;
      U64 hashes = 0;
      while (first + hashes < line_end && text.str[first + hashes] == '#') hashes += 1;
      B32 is_title = (hashes == 1 && !on_board);
      B32 is_rule = (first + 2 < line_end && text.str[first] == '-' && text.str[first + 1] == '-' && text.str[first + 2] == '-');
      B32 is_other = (first == line_end || text.str[first] == '@' || text.str[first] == '!' || is_rule);
      if (!is_title && !is_other) {
         // What it starts with now: a bullet's "- " or "1. ", or a heading's #s.
         U64 words = first;
         U64 digits = 0;
         while (first + digits < line_end && text.str[first + digits] >= '0' && text.str[first + digits] <= '9') digits += 1;
         if (hashes != 0) {
            words = first + hashes;
         } else if (first + 1 < line_end && text.str[first] == '-' && text.str[first + 1] == ' ') {
            words = first + 1;
         } else if (digits != 0 && first + digits + 1 < line_end && text.str[first + digits] == '.' && text.str[first + digits + 1] == ' ') {
            words = first + digits + 1;
         }
         while (words < line_end && text.str[words] == ' ') words += 1;
         Editor_ReplaceRange(editor, line_start, words, prefix);
         end = end - (words - line_start) + prefix.size;
      }
      if (line_start <= first_start || line_start == 0) {
         break;
      }
      line_end = line_start - 1;
   }
   Editor_JoinUndoSince(editor, undo_before);
   editor->mark = Min(first_start, editor->size);
   editor->cursor = Min(end, editor->size);
   editor->last_input_us = NowTimeUS();
}
STATE_OP(EditScreen_SetLineKind)

// A click on a small slide: the cursor to that slide's first line.
void
EditScreen_GoToSlide(App_State* app_state, StateOp_List* ops, EditScreen_GoToSlideOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor != 0) {
      // Not with a text box a click made and left as it was, which would
      // move the slides after it.
      if (g_edit_screen_view.has_new_box) {
         editor->cursor = editor->mark = g_edit_screen_view.new_box_range.min;
         _EditScreen_TakeOutNewBox(app_state);
      }
      FR_SyncDeck(app_state);
      if (params->slide_idx < app_state->deck->slide_count) {
         Editor_SetCursor(editor, Min(app_state->deck->slides[params->slide_idx].text_pos, editor->size));
         editor->last_input_us = NowTimeUS();
      }
   }
}
STATE_OP(EditScreen_GoToSlide)

// An image or video file dropped on the window: on the slide the cursor is
// on, and into the deck's folder (_EditScreen_DropPicture). path: on ops->arena.
// (Its params are in edit_screen.h: complete pushes it too.)
void
EditScreen_DropPicture(App_State* app_state, StateOp_List* ops, EditScreen_DropPictureOpParams* params) {
   UnusedVariable(ops);
   if (app_state->editor != 0) {
      FR_SyncDeck(app_state);
      Editor_Editor* editor = app_state->editor;
      U64            edit_count_before = editor->edit_count;
      U64            undo_before = editor->undo_count;
      _EditScreen_DropPicture(app_state, params->path);

      // Where it was asked for: an @place line above its own, which the
      // cursor is at the end of. Not when it took the place of a picture
      // that has one already.
      if (params->has_place && editor->edit_count != edit_count_before) {
         Temp    scratch = ScratchBegin(0, 0);
         String8 text = Editor_Text(editor);
         U64     line_start = Min(editor->cursor, text.size);
         while (line_start > 0 && text.str[line_start - 1] != '\n') line_start -= 1;
         U64 first = line_start;
         while (first < text.size && text.str[first] == ' ') first += 1;
         B32 is_picture = (first + 1 < text.size && text.str[first] == '!' && text.str[first + 1] == '[');
         U64 above = (line_start > 0) ? line_start - 1 : 0;
         while (above > 0 && text.str[above - 1] != '\n') above -= 1;
         B32 has_place_above = (line_start > 0 && Str8Match(Str8Prefix(Str8Substr(text, R1U64(above, line_start)), 6), Str8Lit("@place"),
                                                            StringMatchFlag_CaseInsensitive));
         if (is_picture && !has_place_above) {
            Rng2F32 place = params->place;
            // Under another picture's line an empty line first: an
            // @place right under a picture that has none is read as that
            // one's (deck.h).
            U64 above_first = above;
            while (above_first < line_start && text.str[above_first] == ' ') above_first += 1;
            B32 picture_above = (line_start > 0 && above_first < line_start && Deck_PictureLineAt(text, above_first));
            String8 line = PushStr8F(scratch.arena, "%s@place picture %.3f %.3f %.3f %.3f\n", picture_above ? "\n" : "", place.min.x,
                                     place.min.y, place.max.x - place.min.x, place.max.y - place.min.y);
            _EditScreen_ReplaceKeepingCursor(editor, line_start, line_start, line);
            Editor_JoinUndoSince(editor, undo_before);
         }
         ScratchEnd(scratch);
      }
   }
}
STATE_OP(EditScreen_DropPicture)

// Ctrl+V with a picture on the clipboard and no text (a screenshot): written
// into the deck's folder as pasted_<n>.png, the first n not taken, and put
// on the slide the cursor is on as a dropped picture is.
void
EditScreen_PastePicture(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   if (app_state->editor == 0) {
      return;
   }
   Temp    scratch = ScratchBegin(0, 0);
   String8 png = Core_WM_GetClipboardImagePNG(scratch.arena);
   if (png.size == 0) {
      ScratchEnd(scratch);
      return;
   }

   String8 path = {0};
   for (U32 n = 1; n < 10000 && path.size == 0; n += 1) {
      String8 candidate = PushStr8F(scratch.arena, "%S\\pasted_%u.png", app_state->deck->folder, n);
      if (!FilePathExists(candidate)) {
         path = candidate;
      }
   }

   B32 written = 0;
   if (path.size != 0) {
      File file = FileOpen(AccessFlag_Write, path);
      if (!FileMatch(file, FileZero())) {
         written = (FileWrite(file, R1U64(0, png.size), png.str) == png.size);
         FileClose(file);
         if (!written) {
            DeleteFileAtPath(path);
         }
      }
   }
   if (written) {
      FR_SyncDeck(app_state);
      _EditScreen_DropPicture(app_state, path);
   } else {
      StateOp_App_Notice(app_state->op_list)->notice = Str8Lit("Could not write the pasted picture into the deck's folder");
   }
   ScratchEnd(scratch);
}
STATE_OP_NO_PARAMS(EditScreen_PastePicture)

// A click on a name in the list of pictures: on the slide the cursor is on,
// and the list closed. name: on ops->arena.
void
EditScreen_PutPicture(App_State* app_state, StateOp_List* ops, EditScreen_PutPictureOpParams* params) {
   UnusedVariable(ops);
   if (app_state->editor != 0) {
      FR_SyncDeck(app_state);
      _EditScreen_PutPicture(app_state, params->name, 0);
      app_state->edit_screen.show_pictures = 0;
   }
}
STATE_OP(EditScreen_PutPicture)

// A click on a line of the Format panel: what the line does.
void
EditScreen_FormatRow(App_State* app_state, StateOp_List* ops, EditScreen_FormatRowOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || params->row_idx >= ArrayCount(_edit_screen_format_rows)) {
      return;
   }
   _EditScreen_FormatRow* row = &_edit_screen_format_rows[params->row_idx];
   if (row->action == _EditScreen_FormatAction_Pictures) {
      app_state->edit_screen.show_pictures = 1;
      MemoryZeroStruct(&g_edit_screen_view.pictures_scroll); // the list starts at its top
      _EditScreen_ScanPictures(app_state);
   } else if (row->action == _EditScreen_FormatAction_Theme || row->action == _EditScreen_FormatAction_Layout) {
      // The deck as the text is now, to know what there is to change.
      FR_SyncDeck(app_state);
      if (row->action == _EditScreen_FormatAction_Theme) {
         _EditScreen_NextTheme(editor, app_state->deck);
      } else {
         _EditScreen_NextLayout(editor, app_state->deck, Deck_SlideFromTextPos(app_state->deck, editor->cursor));
      }
      editor->last_input_us = NowTimeUS();
   } else if (row->action == _EditScreen_FormatAction_Size || row->action == _EditScreen_FormatAction_Color ||
              row->action == _EditScreen_FormatAction_Align) {
      // The row's own click does nothing: what is in it is what is clicked.
   } else if (row->action == _EditScreen_FormatAction_Link) {
      _EditScreen_MakeLink(app_state);
   } else if (row->action == _EditScreen_FormatAction_Wrap && !_EditScreen_CanWrap(app_state)) {
      // Said by the notice.
   } else if (row->action == _EditScreen_FormatAction_Wrap) {
      B32 is_bold = Str8Match(row->insert, Str8Lit("**"), 0);
      Editor_WrapSelection(editor, row->insert, is_bold ? Str8Lit("bold") : Str8Lit("code"));
      Vim_StartTyping(app_state);
      editor->last_input_us = NowTimeUS();
   } else {
      Editor_InsertLine(editor, row->insert, row->select_start, row->select_end);
      // What is selected in it is to be typed over.
      Vim_StartTyping(app_state);
      editor->last_input_us = NowTimeUS();
   }
}
STATE_OP(EditScreen_FormatRow)

// The preview: a press on the slide at pos, as a click - on words, the
// cursor to the letter (caret\caret.c); on a picture, its file's name
// selected, to be typed over. From the slide as it was last laid out:
// nothing if the text has changed since.
void
EditScreen_PreviewClick(App_State* app_state, StateOp_List* ops, EditScreen_PreviewClickOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || editor->edit_count != g_edit_screen_view.hits_edit_count) {
      return;
   }
   //- bgz: Ctrl: the piece added to those picked, or taken out of them. Shift
   // with pieces picked: every piece of the kind of the first. The cursor
   // stays where it is.
   B32 was_good = EditScreen_PickedIsGood(app_state);
   if (params->picks && (params->adds || params->picks_all)) {
      if (!was_good) {
         // Typing in a piece, and Ctrl+click on another: both are picked,
         // as in other editors.
         g_edit_screen_view.picked_count = 0;
         U64            target_slide = 0;
         Deck_PlaceKind target_kind = Deck_PlaceKind_Title;
         U64            target_idx = 0;
         if (params->adds && !g_caret_view.focus_hidden && TextStyle_Target(app_state, &target_slide, &target_kind, &target_idx) &&
             target_slide == app_state->slide_idx && !(target_kind == params->kind && target_idx == params->idx)) {
            g_edit_screen_view.picked_kinds[0] = target_kind;
            g_edit_screen_view.picked_idxs[0] = target_idx;
            g_edit_screen_view.picked_count = 1;
         }
      }
      if (params->adds) {
         S64 at = _EditScreen_PickedIndexOf(params->kind, params->idx);
         if (at >= 0) {
            g_edit_screen_view.picked_count -= 1;
            for (U64 i = (U64)at; i < g_edit_screen_view.picked_count; i += 1) {
               g_edit_screen_view.picked_kinds[i] = g_edit_screen_view.picked_kinds[i + 1];
               g_edit_screen_view.picked_idxs[i] = g_edit_screen_view.picked_idxs[i + 1];
            }
         } else if (g_edit_screen_view.picked_count < VIEW_MAX_BOXES) {
            g_edit_screen_view.picked_kinds[g_edit_screen_view.picked_count] = params->kind;
            g_edit_screen_view.picked_idxs[g_edit_screen_view.picked_count] = params->idx;
            g_edit_screen_view.picked_count += 1;
         }
      } else {
         Deck_PlaceKind kind = (g_edit_screen_view.picked_count != 0) ? g_edit_screen_view.picked_kinds[0] : params->kind;
         Deck_Slide*    slide = &app_state->deck->slides[app_state->slide_idx];
         g_edit_screen_view.picked_count = 0;
         for (U64 i = 0; i < g_edit_screen_view.box_count && g_edit_screen_view.picked_count < VIEW_MAX_BOXES; i += 1) {
            View_Box* box = &g_edit_screen_view.boxes[i];
            if (box->kind == kind && !(kind == Deck_PlaceKind_Picture && box->idx >= slide->picture_count)) {
               g_edit_screen_view.picked_kinds[g_edit_screen_view.picked_count] = box->kind;
               g_edit_screen_view.picked_idxs[g_edit_screen_view.picked_count] = box->idx;
               g_edit_screen_view.picked_count += 1;
            }
         }
      }
      g_caret_view.focus_hidden = 0;
      _EditScreen_PickedSnapshot(app_state);
      return;
   }

   //- bgz: a plain press on one of several picked: they stay picked, to be
   // dragged together (place\place.c). Let go of with no drag, it alone is
   // (picks_only).
   if (params->picks && !params->picks_only && was_good && g_edit_screen_view.picked_count > 1 && _EditScreen_PickedIndexOf(params->kind, params->idx) >= 0) {
      return;
   }

   g_edit_screen_view.picked_count = 0;
   if (!Caret_Click(app_state, params->pos, params->keeps_mark)) {
      S64 hit_idx = EditScreen_PreviewHitAt(params->pos);
      // Not a picture under a text box pressed where it has no words: the
      // press was the text box's.
      if (hit_idx >= 0 && g_edit_screen_view.hits[hit_idx].text_range.max <= editor->size &&
          !(params->picks && params->kind != Deck_PlaceKind_Picture)) {
         View_Hit* hit = &g_edit_screen_view.hits[hit_idx];
         Editor_SetCursor(editor, hit->text_range.max);
         editor->mark = hit->text_range.min;
         g_caret_view.focus_hidden = 0;
         // The picture's name, to be typed over.
         Vim_StartTyping(app_state);
         editor->last_input_us = NowTimeUS();
      }
   }

   // A text box a click made and left as it was goes, now that the cursor
   // is somewhere else - which it stays in.
   _EditScreen_TakeOutNewBox(app_state);

   if (params->picks && !params->keeps_mark) {
      g_edit_screen_view.picked_kinds[0] = params->kind;
      g_edit_screen_view.picked_idxs[0] = params->idx;
      g_edit_screen_view.picked_count = 1;
      _EditScreen_PickedSnapshot(app_state);
   }
}
STATE_OP(EditScreen_PreviewClick)

// A piece of the preview's slide picked alone, the cursor left where it is:
// a row of the Animations pane clicked. From the slide as it was last laid
// out: nothing if the text has changed since.
void
EditScreen_PickPiece(App_State* app_state, StateOp_List* ops, EditScreen_PickPieceOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || editor->edit_count != g_edit_screen_view.hits_edit_count) {
      return;
   }
   _EditScreen_TakeOutNewBox(app_state);
   g_edit_screen_view.picked_kinds[0] = params->kind;
   g_edit_screen_view.picked_idxs[0] = params->idx;
   g_edit_screen_view.picked_count = 1;
   _EditScreen_PickedSnapshot(app_state);
}
STATE_OP(EditScreen_PickPiece)

// A box drawn on the preview's slide where nothing is: a text box there
// (_EditScreen_AddTextBox), at rect, in parts of the page. From the slide as it
// was last laid out: nothing if the text has changed since.
void
EditScreen_AddTextBox(App_State* app_state, StateOp_List* ops, EditScreen_AddTextBoxOpParams* params) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || editor->edit_count != g_edit_screen_view.hits_edit_count) {
      return;
   }
   g_edit_screen_view.picked_count = 0;
   U64 slide_idx = app_state->slide_idx;
   // One made before and left as it was: this one is in its place.
   if (g_edit_screen_view.has_new_box) {
      editor->cursor = editor->mark = g_edit_screen_view.new_box_range.min;
      _EditScreen_TakeOutNewBox(app_state);
   }
   FR_SyncDeck(app_state);
   _EditScreen_AddTextBox(app_state, ops, slide_idx, params->rect);
}
STATE_OP(EditScreen_AddTextBox)

// Delete or Backspace with pieces picked whole: all of them taken out
// (_EditScreen_DeletePieces).
void
EditScreen_DeletePiece(App_State* app_state, StateOp_List* ops) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || !EditScreen_PickedIsGood(app_state)) {
      return;
   }
   U64 count = g_edit_screen_view.picked_count;
   g_edit_screen_view.picked_count = 0;
   FR_SyncDeck(app_state);
   if (_EditScreen_DeletePieces(app_state, g_edit_screen_view.picked_slide_idx, g_edit_screen_view.picked_kinds, g_edit_screen_view.picked_idxs, count)) {
      String8 what = (count == 1) ? _EditScreen_PieceName(g_edit_screen_view.picked_kinds[0])
                                  : PushStr8F(ops->arena, "%llu pieces", (unsigned long long)count);
      StateOp_App_Notice(ops)->notice = PushStr8F(ops->arena, "%S taken out. Ctrl+Z brings %s back", what, (count == 1) ? "it" : "them");
   }
}
STATE_OP_NO_PARAMS(EditScreen_DeletePiece)

// Ctrl+C, or Ctrl+X with is_cut, with pieces picked whole: copied, as
// pieces (g_edit_screen_view.clip) and as their lines on the system's clipboard -
// and with is_cut taken out.
void
EditScreen_CopyPieces(App_State* app_state, StateOp_List* ops, EditScreen_CopyPiecesOpParams* params) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || !EditScreen_PickedIsGood(app_state)) {
      return;
   }
   FR_SyncDeck(app_state);
   if (g_edit_screen_view.clip_arena == 0) {
      g_edit_screen_view.clip_arena = ArenaAlloc();
   }
   ArenaClear(g_edit_screen_view.clip_arena);
   g_edit_screen_view.clip_count = _EditScreen_ClipFromPicked(g_edit_screen_view.clip_arena, app_state, g_edit_screen_view.clip);
   g_edit_screen_view.clip_slide_idx = app_state->slide_idx;
   g_edit_screen_view.clip_paste_count = 0;
   if (g_edit_screen_view.clip_count == 0) {
      return;
   }

   // Their lines, as text: pasted anywhere else, they are what was copied.
   String8List lines = {0};
   for (U64 i = 0; i < g_edit_screen_view.clip_count; i += 1) {
      Str8ListPush(g_edit_screen_view.clip_arena, &lines, g_edit_screen_view.clip[i].lines);
   }
   g_edit_screen_view.clip_text = Str8ListJoin(g_edit_screen_view.clip_arena, &lines, 0);
   Core_WM_SetClipboardText(g_edit_screen_view.clip_text);

   U64 count = g_edit_screen_view.clip_count;
   if (params->is_cut) {
      U64 picked = g_edit_screen_view.picked_count;
      g_edit_screen_view.picked_count = 0;
      _EditScreen_DeletePieces(app_state, app_state->slide_idx, g_edit_screen_view.picked_kinds, g_edit_screen_view.picked_idxs, picked);
      // Pasted back on this slide, it goes where it was.
      g_edit_screen_view.clip_paste_count = (U64)-1;
   }
   StateOp_App_Notice(ops)->notice = PushStr8F(ops->arena, "%s %llu piece%s. Ctrl+V pastes %s", params->is_cut ? "Cut" : "Copied",
                                               (unsigned long long)count, (count == 1) ? "" : "s", (count == 1) ? "it" : "them");
}
STATE_OP(EditScreen_CopyPieces)

// Ctrl+V, with the clipboard as copying the pieces left it: they go on the
// slide showing, and are picked.
void
EditScreen_PastePieces(App_State* app_state, StateOp_List* ops) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || g_edit_screen_view.clip_count == 0) {
      return;
   }
   FR_SyncDeck(app_state);
   U64 slide_idx = app_state->slide_idx;
   F32 offset = 0;
   if (slide_idx == g_edit_screen_view.clip_slide_idx) {
      g_edit_screen_view.clip_paste_count += 1; // from -1 after a cut: 0, where it was
      offset = _EDIT_SCREEN_PASTE_STEP * (F32)g_edit_screen_view.clip_paste_count;
   }
   _EditScreen_PastePieces(app_state, ops, slide_idx, g_edit_screen_view.clip, g_edit_screen_view.clip_count, offset, 0);
}
STATE_OP_NO_PARAMS(EditScreen_PastePieces)

// Ctrl+D with pieces picked whole: a copy of them a little down and right,
// picked in their place. The clipboard is left as it is.
void
EditScreen_DuplicatePieces(App_State* app_state, StateOp_List* ops) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || !EditScreen_PickedIsGood(app_state)) {
      return;
   }
   FR_SyncDeck(app_state);
   Temp            scratch = ScratchBegin(0, 0);
   EditScreen_ClipPiece* pieces = PushArray(scratch.arena, EditScreen_ClipPiece, VIEW_MAX_BOXES);
   U64             count = _EditScreen_ClipFromPicked(scratch.arena, app_state, pieces);
   _EditScreen_PastePieces(app_state, ops, app_state->slide_idx, pieces, count, _EDIT_SCREEN_PASTE_STEP, 0);
   ScratchEnd(scratch);
}
STATE_OP_NO_PARAMS(EditScreen_DuplicatePieces)

// Ctrl+Shift+] and Ctrl+Shift+[ with pieces picked whole: in front of the
// slide's other pieces, or with to_back behind them.
//
// What is over what is the order of the lines (view.c): the slide's
// pictures and blocks are one stack, each drawn over those whose lines
// are before its own, and the title over them all. So a piece is brought
// to the front by moving its lines to the end of the slide's, and sent to
// the back by moving them to its start (_EditScreen_PastePieces) - a picture
// over a text box as well as a text box over a picture. The title's place
// is its own. A block with no @place line gets one, where it is.
void
EditScreen_OrderPieces(App_State* app_state, StateOp_List* ops, EditScreen_OrderPiecesOpParams* params) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || !EditScreen_PickedIsGood(app_state) || !Place_BoxesAreGood(app_state)) {
      return;
   }
   FR_SyncDeck(app_state);

   // Not the title. And in the order they are in now, which they keep
   // among themselves.
   U64 count = 0;
   for (U64 i = 0; i < g_edit_screen_view.picked_count; i += 1) {
      if (g_edit_screen_view.picked_kinds[i] != Deck_PlaceKind_Title) {
         g_edit_screen_view.picked_kinds[count] = g_edit_screen_view.picked_kinds[i];
         g_edit_screen_view.picked_idxs[count] = g_edit_screen_view.picked_idxs[i];
         count += 1;
      }
   }
   g_edit_screen_view.picked_count = count;
   if (count == 0) {
      StateOp_App_Notice(ops)->notice = Str8Lit("The title is always on top: its line starts the slide");
      return;
   }
   for (U64 i = 1; i < count; i += 1) {
      for (U64 k = i; k > 0; k -= 1) {
         B32 is_after = (g_edit_screen_view.picked_kinds[k - 1] > g_edit_screen_view.picked_kinds[k] ||
                         (g_edit_screen_view.picked_kinds[k - 1] == g_edit_screen_view.picked_kinds[k] &&
                          g_edit_screen_view.picked_idxs[k - 1] > g_edit_screen_view.picked_idxs[k]));
         if (!is_after) {
            break;
         }
         Deck_PlaceKind kind = g_edit_screen_view.picked_kinds[k - 1];
         U64            idx = g_edit_screen_view.picked_idxs[k - 1];
         g_edit_screen_view.picked_kinds[k - 1] = g_edit_screen_view.picked_kinds[k];
         g_edit_screen_view.picked_idxs[k - 1] = g_edit_screen_view.picked_idxs[k];
         g_edit_screen_view.picked_kinds[k] = kind;
         g_edit_screen_view.picked_idxs[k] = idx;
      }
   }

   Temp            scratch = ScratchBegin(0, 0);
   EditScreen_ClipPiece* pieces = PushArray(scratch.arena, EditScreen_ClipPiece, VIEW_MAX_BOXES);
   U64             clip_count = _EditScreen_ClipFromPicked(scratch.arena, app_state, pieces);
   if (clip_count == count) {
      Deck_PlaceKind kinds[VIEW_MAX_BOXES];
      U64            idxs[VIEW_MAX_BOXES];
      MemoryCopy(kinds, g_edit_screen_view.picked_kinds, sizeof(kinds));
      MemoryCopy(idxs, g_edit_screen_view.picked_idxs, sizeof(idxs));
      U64 slide_idx = app_state->slide_idx;
      U64 undo_before = editor->undo_count;
      g_edit_screen_view.picked_count = 0;
      if (_EditScreen_DeletePieces(app_state, slide_idx, kinds, idxs, count)) {
         FR_SyncDeck(app_state);
         _EditScreen_PastePieces(app_state, ops, slide_idx, pieces, clip_count, 0, params->to_back);
         Editor_JoinUndoSince(editor, undo_before);
         StateOp_App_Notice(ops)->notice = params->to_back ? Str8Lit("Sent to the back") : Str8Lit("Brought to the front");
      }
   }
   ScratchEnd(scratch);
}
STATE_OP(EditScreen_OrderPieces)

// The right-click menu's "Set as background" and "Remove background". A
// slide's background is the picture-behind layout's picture (deck's
// Deck_BackgroundOf): the slide's first picture. So the picture picked is
// sent to the back - its lines first of the slide's, as Ctrl+Shift+[ does -
// and the slide's @layout line made picture-behind; one that was the
// background before is an ordinary picture again, where its lines are.
// removes: the @layout line taken out, and the picture is an ordinary one
// where it is. Either is one step to undo.
void
EditScreen_SetBackground(App_State* app_state, StateOp_List* ops, EditScreen_SetBackgroundOpParams* params) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }
   FR_SyncDeck(app_state);
   Deck_Deck* deck = app_state->deck;
   U64        slide_idx = app_state->slide_idx;
   if (slide_idx >= deck->slide_count) {
      return;
   }
   U64 undo_before = editor->undo_count;
   if (params->removes) {
      Deck_Slide* slide = &deck->slides[slide_idx];
      if (Deck_BackgroundOf(slide) != max_U64 && slide->has_layout_line) {
         EditScreen_TakeOutLine(editor, slide->layout_line);
         StateOp_App_Notice(ops)->notice = Str8Lit("The background is an ordinary picture again");
      }
   } else {
      B32 is_picked = (g_edit_screen_view.picked_count == 1 && g_edit_screen_view.picked_kinds[0] == Deck_PlaceKind_Picture &&
                       g_edit_screen_view.picked_idxs[0] == params->idx && params->idx < deck->slides[slide_idx].picture_count);
      if (!is_picked) {
         return;
      }
      if (params->idx != 0) {
         EditScreen_OrderPiecesOpParams to_back = {1};
         EditScreen_OrderPieces(app_state, ops, &to_back);
         FR_SyncDeck(app_state);
      }
      _EditScreen_WriteLayout(editor, app_state->deck, slide_idx, Deck_Layout_PictureBehind);
      Editor_JoinUndoSince(editor, undo_before);
      g_edit_screen_view.picked_count = 0;
      StateOp_App_Notice(ops)->notice = Str8Lit("Set as the slide's background: right-click the slide's open space to remove it");
   }
   editor->last_input_us = NowTimeUS();
}
STATE_OP(EditScreen_SetBackground)

// Ctrl+Shift+N with pieces picked whole: they are taken off the slide - a
// board, most often - and written as a slide of their own at the deck's
// end, so slides made this way are in the order they were made. The first
// block's first line is the new slide's title, if it is a heading or plain
// words; its other lines are the slide's body, and each other block is an
// @box of it. They keep their sizes and colours, and not their places:
// the new slide's layout puts them. One step to undo.
void
EditScreen_LiftPieces(App_State* app_state, StateOp_List* ops) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || !EditScreen_PickedIsGood(app_state) || !Place_BoxesAreGood(app_state)) {
      return;
   }
   FR_SyncDeck(app_state);
   Temp            scratch = ScratchBegin(0, 0);
   EditScreen_ClipPiece* pieces = PushArray(scratch.arena, EditScreen_ClipPiece, VIEW_MAX_BOXES);
   U64             count = _EditScreen_ClipFromPicked(scratch.arena, app_state, pieces);

   // The new slide's lines: the blocks, then the pictures.
   String8List added = {0};
   Str8ListPush(scratch.arena, &added, Str8Lit("@slide\n"));
   B32 has_block = 0;
   for (U64 i = 0; i < count; i += 1) {
      EditScreen_ClipPiece* piece = &pieces[i];
      if (piece->is_picture) {
         continue;
      }
      String8 lines = piece->lines;
      if (has_block) {
         Str8ListPush(scratch.arena, &added, Str8Lit("@box\n"));
      } else {
         // Its first line as the title: a heading without its #s, or plain
         // words. Not a bullet, nor a line that is about something.
         U64 first_end = 0;
         while (first_end < lines.size && lines.str[first_end] != '\n') first_end += 1;
         String8 first = Str8Prefix(lines, first_end);
         U64     at = 0;
         while (at < first.size && (first.str[at] == ' ' || first.str[at] == '\t')) at += 1;
         U64 hash_count = 0;
         while (at + hash_count < first.size && first.str[at + hash_count] == '#') hash_count += 1;
         U8  c0 = (at < first.size) ? first.str[at] : 0;
         B32 is_plain = (c0 != 0 && c0 != '-' && c0 != '*' && c0 != '!' && c0 != '@' && c0 != '#');
         if (hash_count != 0 || is_plain) {
            String8 words = Str8Skip(first, at + hash_count);
            while (words.size != 0 && (words.str[0] == ' ' || words.str[0] == '\t')) words = Str8Skip(words, 1);
            Str8ListPush(scratch.arena, &added, PushStr8F(scratch.arena, "# %S\n", words));
            lines = Str8Skip(lines, Min(first_end + 1, lines.size));
         }
      }
      has_block = 1;
      Str8ListPush(scratch.arena, &added, piece->looks);
      Str8ListPush(scratch.arena, &added, lines);
   }
   for (U64 i = 0; i < count; i += 1) {
      if (pieces[i].is_picture) {
         Str8ListPush(scratch.arena, &added, pieces[i].lines);
      }
   }
   String8 body = Str8ListJoin(scratch.arena, &added, 0);

   Deck_PlaceKind kinds[VIEW_MAX_BOXES];
   U64            idxs[VIEW_MAX_BOXES];
   MemoryCopy(kinds, g_edit_screen_view.picked_kinds, sizeof(kinds));
   MemoryCopy(idxs, g_edit_screen_view.picked_idxs, sizeof(idxs));
   U64 picked = g_edit_screen_view.picked_count;
   U64 undo_before = editor->undo_count;
   g_edit_screen_view.picked_count = 0;
   if (count != 0 && count == picked && _EditScreen_DeletePieces(app_state, app_state->slide_idx, kinds, idxs, picked)) {
      // Under the text's last line with anything on it, an empty line
      // between. The cursor stays where taking the pieces out left it: on
      // the board, for the next.
      String8 text = Editor_Text(editor);
      U64     end = text.size;
      while (end > 0 && (text.str[end - 1] == '\n' || text.str[end - 1] == ' ' || text.str[end - 1] == '\t')) {
         end -= 1;
      }
      String8 joined = PushStr8F(scratch.arena, "%s%S", (end != 0) ? "\n\n" : "", body);
      _EditScreen_ReplaceKeepingCursor(editor, end, text.size, joined);
      Editor_JoinUndoSince(editor, undo_before);
      FR_SyncDeck(app_state);
      StateOp_App_Notice(ops)->notice = PushStr8F(ops->arena, "Moved to a new slide, the deck's last: slide %llu",
                                                  (unsigned long long)app_state->deck->slide_count);
   }
   ScratchEnd(scratch);
}
STATE_OP_NO_PARAMS(EditScreen_LiftPieces)

// A drag on the slide's open space: every piece the box drawn touches is
// picked whole - in place of those picked already, or with adds (Shift)
// with them. rect: in pixels, of the slide as it was last laid out -
// nothing if the text has changed since.
void
EditScreen_PickRect(App_State* app_state, StateOp_List* ops, EditScreen_PickRectOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || editor->edit_count != g_edit_screen_view.hits_edit_count || app_state->slide_idx >= app_state->deck->slide_count) {
      return;
   }
   if (!EditScreen_PickedIsGood(app_state) || !params->adds) {
      g_edit_screen_view.picked_count = 0;
   }
   Deck_Slide* slide = &app_state->deck->slides[app_state->slide_idx];
   Rng2F32     rect = params->rect;
   for (U64 i = 0; i < g_edit_screen_view.box_count && g_edit_screen_view.picked_count < VIEW_MAX_BOXES; i += 1) {
      View_Box* box = &g_edit_screen_view.boxes[i];
      B32 touches = (box->rect.min.x < rect.max.x && box->rect.max.x > rect.min.x && box->rect.min.y < rect.max.y &&
                     box->rect.max.y > rect.min.y);
      if (!touches || (box->kind == Deck_PlaceKind_Picture && box->idx >= slide->picture_count) ||
          _EditScreen_PickedIndexOf(box->kind, box->idx) >= 0) {
         continue;
      }
      g_edit_screen_view.picked_kinds[g_edit_screen_view.picked_count] = box->kind;
      g_edit_screen_view.picked_idxs[g_edit_screen_view.picked_count] = box->idx;
      g_edit_screen_view.picked_count += 1;
   }
   g_caret_view.focus_hidden = 0;
   _EditScreen_PickedSnapshot(app_state);
}
STATE_OP(EditScreen_PickRect)


////////////////////////////////
//~ bgz: a picture's @crop and @rotate (deck.h)
//
// From the menu of a picture picked alone: Rotate right and Rotate left
// write its @rotate line, a quarter turn on or back; Crop... starts crop
// mode (below); Remove crop takes its @crop line out. A placed picture keeps
// its size as it is turned or cropped: its @place line is written again
// with the same step to undo, as the picture's new shape at the size it
// was drawn.

// How a picture is turned and mirrored, as one number: its quarter turns,
// +4 mirrored left to right, +8 top to bottom (its @rotate, its @flip).
PRIVATE U32
_EditScreen_TurnCode(Deck_Picture* picture) {
   U32 code = Deck_PictureTurns(picture);
   if (picture->has_flip) {
      code |= (picture->flip_x ? 4u : 0u) | (picture->flip_y ? 8u : 0u);
   }
   return code;
}

// A point of a picture as it is shown, turned then mirrored (code), in
// parts of it - 0,0 its top left - as the same point of the picture as the
// file has it, and back.
PRIVATE Vec2F32
_EditScreen_FileFromShown(Vec2F32 p, U32 code) {
   if (code & 4) p.x = 1.0f - p.x;
   if (code & 8) p.y = 1.0f - p.y;
   return Deck_FileFromTurned(p, code & 3);
}
PRIVATE Vec2F32
_EditScreen_ShownFromFile(Vec2F32 p, U32 code) {
   Vec2F32 result = Deck_TurnedFromFile(p, code & 3);
   if (code & 4) result.x = 1.0f - result.x;
   if (code & 8) result.y = 1.0f - result.y;
   return result;
}

// A rect of parts, the same way: its corners through, then which is which.
PRIVATE Rng2F32
_EditScreen_RectThroughTurns(Rng2F32 rect, U32 turns, B32 to_file) {
   Vec2F32 a = to_file ? _EditScreen_FileFromShown(rect.min, turns) : _EditScreen_ShownFromFile(rect.min, turns);
   Vec2F32 b = to_file ? _EditScreen_FileFromShown(rect.max, turns) : _EditScreen_ShownFromFile(rect.max, turns);
   return R2F32P(Min(a.x, b.x), Min(a.y, b.y), Max(a.x, b.x), Max(a.y, b.y));
}

// Where the preview last drew the slide's idx-th picture, in pixels: 0 if
// it did not.
PRIVATE B32
_EditScreen_PictureDrawn(U64 idx, Rng2F32* rect_out) {
   B32 result = 0;
   for (U64 k = 0; k < g_edit_screen_view.box_count && !result; k += 1) {
      if (g_edit_screen_view.boxes[k].kind == Deck_PlaceKind_Picture && g_edit_screen_view.boxes[k].idx == idx) {
         *rect_out = g_edit_screen_view.boxes[k].rect;
         result = 1;
      }
   }
   return result;
}

// A rect in pixels on the preview's page, in parts of the page.
PRIVATE Rng2F32
_EditScreen_PageParts(Rng2F32 rect) {
   Rng2F32 page = g_edit_screen_view.page;
   Vec2F32 dim = Dim2F32(page);
   Rng2F32 result = {0};
   if (dim.x > 0 && dim.y > 0) {
      result = R2F32P((rect.min.x - page.min.x) / dim.x, (rect.min.y - page.min.y) / dim.y, (rect.max.x - page.min.x) / dim.x,
                      (rect.max.y - page.min.y) / dim.y);
   }
   return result;
}

// Where all of the picture would be, in pixels, with the part it shows now
// where it was drawn (drawn): crop is that part, in parts of it as shown.
PRIVATE Rng2F32
_EditScreen_WholeFromKept(Rng2F32 drawn, Rng2F32 keep) {
   Vec2F32 keep_dim = Dim2F32(keep);
   F32     w = Dim2F32(drawn).x / Max(keep_dim.x, DECK_CROP_MIN);
   F32     h = Dim2F32(drawn).y / Max(keep_dim.y, DECK_CROP_MIN);
   F32     x = drawn.min.x - keep.min.x * w;
   F32     y = drawn.min.y - keep.min.y * h;
   return R2F32P(x, y, x + w, y + h);
}

// The picture's @place line written as place, for an op that has written
// another of its lines already: the deck read again first.
PRIVATE void
_EditScreen_WritePicturePlace(App_State* app_state, U64 idx, Rng2F32 place) {
   FR_SyncDeck(app_state);
   Deck_Deck* deck = app_state->deck;
   if (app_state->slide_idx >= deck->slide_count || idx >= deck->slides[app_state->slide_idx].picture_count) {
      return;
   }
   Deck_Slide*   slide = &deck->slides[app_state->slide_idx];
   Deck_Picture* picture = &slide->pictures[idx];
   Temp          scratch = ScratchBegin(0, 0);
   String8 line = PushStr8F(scratch.arena, "@place picture %.3f %.3f %.3f %.3f", place.min.x, place.min.y, place.max.x - place.min.x,
                            place.max.y - place.min.y);
   EditScreen_PutLineFor(app_state->editor, slide, Deck_PlaceKind_Picture, idx, picture->place.has_line, picture->place.line, line);
   ScratchEnd(scratch);
}

// The idx-th picture of the slide showing, if it is one that can be turned
// and cropped - a file's, not a shape or a sound - after the deck is read
// again.
PRIVATE Deck_Picture*
_EditScreen_CroppablePicture(App_State* app_state, U64 idx) {
   Deck_Picture* result = 0;
   FR_SyncDeck(app_state);
   Deck_Deck* deck = app_state->deck;
   if (app_state->editor != 0 && app_state->slide_idx < deck->slide_count && idx < deck->slides[app_state->slide_idx].picture_count) {
      Deck_Picture* picture = &deck->slides[app_state->slide_idx].pictures[idx];
      if (!picture->is_shape && !picture->is_sound) {
         result = picture;
      }
   }
   return result;
}

// The picture's @rotate line written, over the one it has, or at 0 taken
// out, and its @place line with has_place: one step to undo.
void
EditScreen_SetTurns(App_State* app_state, StateOp_List* ops, EditScreen_SetTurnsOpParams* params) {
   UnusedVariable(ops);
   Deck_Picture* picture = _EditScreen_CroppablePicture(app_state, params->idx);
   if (picture == 0 || Video_NameIsVideo(picture->path) || Video_NameIsMovingPicture(picture->path)) {
      return;
   }
   Editor_Editor* editor = app_state->editor;
   Deck_Slide*    slide = &app_state->deck->slides[app_state->slide_idx];
   B32            was_picked = EditScreen_PickedIsGood(app_state);
   U64            undo_before = editor->undo_count;
   if ((params->turns & 3) == 0) {
      if (picture->has_turns) {
         EditScreen_TakeOutLine(editor, picture->turns_line);
      }
   } else {
      Temp    scratch = ScratchBegin(0, 0);
      String8 line = PushStr8F(scratch.arena, "@rotate picture %u", (params->turns & 3) * 90);
      EditScreen_PutLineFor(editor, slide, Deck_PlaceKind_Picture, params->idx, picture->has_turns, picture->turns_line, line);
      ScratchEnd(scratch);
   }
   if (params->has_place) {
      _EditScreen_WritePicturePlace(app_state, params->idx, params->place);
   }
   Editor_JoinUndoSince(editor, undo_before);
   EditScreen_KeepPicked(app_state, was_picked);
   editor->last_input_us = NowTimeUS();
}
STATE_OP(EditScreen_SetTurns)

// The picture's @flip line written, over the one it has, or taken out: one
// step to undo. Its shape is as it was, so its @place too.
void
EditScreen_SetFlip(App_State* app_state, StateOp_List* ops, EditScreen_SetFlipOpParams* params) {
   UnusedVariable(ops);
   Deck_Picture* picture = _EditScreen_CroppablePicture(app_state, params->idx);
   if (picture == 0) {
      return;
   }
   Editor_Editor* editor = app_state->editor;
   Deck_Slide*    slide = &app_state->deck->slides[app_state->slide_idx];
   B32            was_picked = EditScreen_PickedIsGood(app_state);
   if (!params->flip_x && !params->flip_y) {
      if (picture->has_flip) {
         EditScreen_TakeOutLine(editor, picture->flip_line);
      }
   } else {
      String8 line = (params->flip_x && params->flip_y) ? Str8Lit("@flip picture across down")
                     : params->flip_x                   ? Str8Lit("@flip picture across")
                                                        : Str8Lit("@flip picture down");
      EditScreen_PutLineFor(editor, slide, Deck_PlaceKind_Picture, params->idx, picture->has_flip, picture->flip_line, line);
   }
   EditScreen_KeepPicked(app_state, was_picked);
   editor->last_input_us = NowTimeUS();
}
STATE_OP(EditScreen_SetFlip)

// The picture's @crop line written, over the one it has, or taken out, and
// its @place line with has_place: one step to undo.
void
EditScreen_SetCrop(App_State* app_state, StateOp_List* ops, EditScreen_SetCropOpParams* params) {
   UnusedVariable(ops);
   Deck_Picture* picture = _EditScreen_CroppablePicture(app_state, params->idx);
   if (picture == 0) {
      return;
   }
   Editor_Editor* editor = app_state->editor;
   Deck_Slide*    slide = &app_state->deck->slides[app_state->slide_idx];
   B32            was_picked = EditScreen_PickedIsGood(app_state);
   U64            undo_before = editor->undo_count;
   if (!params->has_crop) {
      if (picture->has_crop) {
         EditScreen_TakeOutLine(editor, picture->crop_line);
      }
   } else {
      Rng2F32 crop = params->crop;
      Temp    scratch = ScratchBegin(0, 0);
      String8 line = PushStr8F(scratch.arena, "@crop picture %.3f %.3f %.3f %.3f", crop.min.x, crop.min.y, crop.max.x - crop.min.x,
                               crop.max.y - crop.min.y);
      EditScreen_PutLineFor(editor, slide, Deck_PlaceKind_Picture, params->idx, picture->has_crop, picture->crop_line, line);
      ScratchEnd(scratch);
   }
   if (params->has_place) {
      _EditScreen_WritePicturePlace(app_state, params->idx, params->place);
   }
   Editor_JoinUndoSince(editor, undo_before);
   EditScreen_KeepPicked(app_state, was_picked);
   editor->last_input_us = NowTimeUS();
}
STATE_OP(EditScreen_SetCrop)

// Crop mode: the picture drawn whole at crop_full, its @crop off, on every
// drawing of the slide - drawn, a copy of slide_idx made to be drawn - as a
// piece being dragged is (place\place.c). Nothing is written until crop mode
// is done.
PRIVATE void
_EditScreen_PutCrop(U64 slide_idx, Deck_Slide* drawn) {
   if (g_edit_screen_view.crop_open && slide_idx == g_edit_screen_view.crop_slide_idx && g_edit_screen_view.crop_idx < drawn->picture_count) {
      Deck_Picture* picture = &drawn->pictures[g_edit_screen_view.crop_idx];
      picture->place.is_set = 1;
      picture->place.rect = g_edit_screen_view.crop_full;
      picture->has_crop = 0;
   }
}

// Crop mode done: what it keeps written.
PRIVATE void
_EditScreen_CropDone(const App_State* app_state) {
   Deck_Deck* deck = app_state->deck;
   if (g_edit_screen_view.crop_slide_idx < deck->slide_count && g_edit_screen_view.crop_idx < deck->slides[g_edit_screen_view.crop_slide_idx].picture_count) {
      Deck_Picture* picture = &deck->slides[g_edit_screen_view.crop_slide_idx].pictures[g_edit_screen_view.crop_idx];
      U32           turns = _EditScreen_TurnCode(picture);
      Rng2F32       keep = g_edit_screen_view.crop_keep;
      Rng2F32       full = g_edit_screen_view.crop_full;
      Vec2F32       full_dim = Dim2F32(full);
      F32           edge = 0.002f;
      EditScreen_SetCropOpParams* set = StateOp_EditScreen_SetCrop(app_state->op_list);
      set->idx = g_edit_screen_view.crop_idx;
      set->has_crop = !(keep.min.x < edge && keep.min.y < edge && keep.max.x > 1.0f - edge && keep.max.y > 1.0f - edge);
      set->crop = _EditScreen_RectThroughTurns(keep, turns, 1);
      set->has_place = 1;
      set->place = R2F32P(full.min.x + keep.min.x * full_dim.x, full.min.y + keep.min.y * full_dim.y, full.min.x + keep.max.x * full_dim.x,
                          full.min.y + keep.max.y * full_dim.y);
   }
   g_edit_screen_view.crop_open = 0;
   g_edit_screen_view.crop_held = 0;
}

////////////////////////////////
//~ bgz: the board
//
// An @canvas slide has no edge: its page is only where things are measured
// from, and the preview is a window over it that is moved about. The wheel
// moves it up and down, and sideways with Shift; Ctrl and the wheel make
// it larger and smaller, about where the mouse is, and so do Ctrl with +
// and -; the middle button held drags it. Where it is is the screen's own (g_edit_screen_view.board_at,
// board_zoom), not in the text and not app state: written here, with no op.

#define _EDIT_SCREEN_BOARD_ZOOM_MIN  0.15f
#define _EDIT_SCREEN_BOARD_ZOOM_MAX  4.0f
#define _EDIT_SCREEN_BOARD_ZOOM_STEP 1.15f  // a notch of the wheel
#define _EDIT_SCREEN_BOARD_WHEEL     0.12f  // how far a notch moves it, in parts of the page as shown

// Where the board was is kept in the program's own folder, in board.txt,
// for the deck worked on last: three whole numbers - across, down and zoom,
// each times _EDIT_SCREEN_BOARD_FILE_UNIT - and under them the deck's file.
#define _EDIT_SCREEN_BOARD_FILE_UNIT 10000.0f

PRIVATE String8
_EditScreen_BoardFilePath(Arena* arena) {
   Temp    scratch = ScratchBegin(&arena, 1);
   String8 result = PushStr8F(arena, "%S\\board.txt", FR_LocalFolder(scratch.arena));
   ScratchEnd(scratch);
   return result;
}

// Not being able to write it loses only where the board was.
PRIVATE void
_EditScreen_BoardSave(void) {
   Temp    scratch = ScratchBegin(0, 0);
   String8 data = PushStr8F(scratch.arena, "%d %d %d\n%S\n", (int)(g_edit_screen_view.board_at.x * _EDIT_SCREEN_BOARD_FILE_UNIT),
                            (int)(g_edit_screen_view.board_at.y * _EDIT_SCREEN_BOARD_FILE_UNIT), (int)(g_edit_screen_view.board_zoom * _EDIT_SCREEN_BOARD_FILE_UNIT),
                            Str8(g_edit_screen_view.board_file, g_edit_screen_view.board_file_size));
   WriteDataToFilePath(_EditScreen_BoardFilePath(scratch.arena), data);
   g_edit_screen_view.board_saved_at = g_edit_screen_view.board_at;
   g_edit_screen_view.board_saved_zoom = g_edit_screen_view.board_zoom;
   ScratchEnd(scratch);
}

// The board as it was left, if what is written is of this deck's file: else
// not moved.
PRIVATE void
_EditScreen_BoardLoad(void) {
   g_edit_screen_view.board_zoom = 0;
   g_edit_screen_view.board_at = V2F32(0.5f, 0.5f);
   Temp    scratch = ScratchBegin(0, 0);
   String8 data = DataFromFilePath(scratch.arena, _EditScreen_BoardFilePath(scratch.arena));
   S64     numbers[3] = {0};
   U64     pos = 0;
   B32     ok = 1;
   for (U64 i = 0; i < ArrayCount(numbers) && ok; i += 1) {
      while (pos < data.size && data.str[pos] == ' ') pos += 1;
      B32 is_negative = (pos < data.size && data.str[pos] == '-');
      pos += is_negative ? 1 : 0;
      U64 digit_count = 0;
      for (; pos < data.size && data.str[pos] >= '0' && data.str[pos] <= '9' && digit_count < 9; pos += 1, digit_count += 1) {
         numbers[i] = numbers[i] * 10 + (S64)(data.str[pos] - '0');
      }
      numbers[i] = is_negative ? -numbers[i] : numbers[i];
      ok = (digit_count != 0);
   }
   while (pos < data.size && data.str[pos] != '\n') pos += 1;
   String8 file = Str8SkipChopWhitespace(Str8Skip(data, Min(pos, data.size)));
   if (ok && Str8Match(file, Str8(g_edit_screen_view.board_file, g_edit_screen_view.board_file_size), StringMatchFlag_CaseInsensitive)) {
      F32 zoom = (F32)numbers[2] / _EDIT_SCREEN_BOARD_FILE_UNIT;
      if (zoom >= _EDIT_SCREEN_BOARD_ZOOM_MIN && zoom <= _EDIT_SCREEN_BOARD_ZOOM_MAX) {
         g_edit_screen_view.board_zoom = zoom;
         g_edit_screen_view.board_at = V2F32(Clamp(-DECK_CANVAS_REACH, (F32)numbers[0] / _EDIT_SCREEN_BOARD_FILE_UNIT, DECK_CANVAS_REACH),
                                      Clamp(-DECK_CANVAS_REACH, (F32)numbers[1] / _EDIT_SCREEN_BOARD_FILE_UNIT, DECK_CANVAS_REACH));
      }
   }
   g_edit_screen_view.board_saved_at = g_edit_screen_view.board_at;
   g_edit_screen_view.board_saved_zoom = g_edit_screen_view.board_zoom;
   ScratchEnd(scratch);
}

// The cursor has gone somewhere, or the text has changed, and where the
// cursor is on the board does not show: the board is moved until it does.
// Only for what is done in the text - the mouse not over the board - or
// typed: a click or a drag on the board leaves it where it is. 1 if it
// moved, and the slide is to be laid out again. After the slide is laid out.
PRIVATE B32
_EditScreen_BoardFollow(const App_State* app_state, F32 ui) {
   Editor_Editor* editor = app_state->editor;
   Vec2F32        base_dim = Dim2F32(g_edit_screen_view.board_base);
   if (editor == 0 || base_dim.x <= 0 || base_dim.y <= 0) {
      return 0;
   }
   B32 has_moved = (editor->cursor != g_edit_screen_view.board_seen_cursor || editor->edit_count != g_edit_screen_view.board_seen_edit_count ||
                    app_state->slide_idx != g_edit_screen_view.board_seen_slide_idx);
   g_edit_screen_view.board_seen_cursor = editor->cursor;
   g_edit_screen_view.board_seen_edit_count = editor->edit_count;
   g_edit_screen_view.board_seen_slide_idx = app_state->slide_idx;

   Rng2F32 board = g_edit_screen_view.board;
   Vec2F32 mouse = Core_WM_MouseFromWindow(FR_MainWindow()->os_window);
   B32     is_typing = (app_state->vim.mode == Vim_Mode_Insert && g_place_view.drag.state == Place_DragState_None);
   Rng2F32 rect = {0};
   if (!has_moved || g_edit_screen_view.board_panning || Core_WM_KeyIsDown(WM_Key_LeftMouseButton) ||
       (Contains2F32(board, mouse) && !is_typing) || !Caret_RectOfCursor(app_state, &rect)) {
      return 0;
   }

   // With some room around it, where the board is large enough for that.
   Vec2F32 board_dim = Dim2F32(board);
   F32     pad_x = Min(40.0f * ui, board_dim.x * 0.25f);
   F32     pad_y = Min(40.0f * ui, board_dim.y * 0.25f);
   F32     dx = 0;
   F32     dy = 0;
   if (rect.min.x < board.min.x + pad_x) {
      dx = rect.min.x - (board.min.x + pad_x);
   } else if (rect.max.x > board.max.x - pad_x) {
      dx = Min(rect.max.x - (board.max.x - pad_x), rect.min.x - (board.min.x + pad_x));
   }
   if (rect.min.y < board.min.y + pad_y) {
      dy = rect.min.y - (board.min.y + pad_y);
   } else if (rect.max.y > board.max.y - pad_y) {
      dy = Min(rect.max.y - (board.max.y - pad_y), rect.min.y - (board.min.y + pad_y));
   }
   if (dx == 0 && dy == 0) {
      return 0;
   }
   if (g_edit_screen_view.board_zoom <= 0) {
      g_edit_screen_view.board_zoom = 1.0f;
      g_edit_screen_view.board_at = V2F32(0.5f, 0.5f);
   }
   g_edit_screen_view.board_at.x += dx / (base_dim.x * g_edit_screen_view.board_zoom);
   g_edit_screen_view.board_at.y += dy / (base_dim.y * g_edit_screen_view.board_zoom);
   return 1;
}

PRIVATE void
_EditScreen_BoardInput(const App_State* app_state) {
   // Another deck: its board where it was left, if it is the one written.
   String8 file = (app_state->editor != 0) ? app_state->editor->file : Str8Lit("");
   if (!Str8Match(file, Str8(g_edit_screen_view.board_file, g_edit_screen_view.board_file_size), 0)) {
      g_edit_screen_view.board_file_size = Min(file.size, sizeof(g_edit_screen_view.board_file));
      MemoryCopy(g_edit_screen_view.board_file, file.str, g_edit_screen_view.board_file_size);
      _EditScreen_BoardLoad();
   }

   Vec2F32 base_dim = Dim2F32(g_edit_screen_view.board_base);
   if (!g_edit_screen_view.is_board || base_dim.x <= 0 || base_dim.y <= 0) {
      g_edit_screen_view.board_panning = 0;
      return;
   }
   if (g_edit_screen_view.board_zoom <= 0) {
      g_edit_screen_view.board_zoom = 1.0f;
      g_edit_screen_view.board_at = V2F32(0.5f, 0.5f);
      g_edit_screen_view.board_saved_at = g_edit_screen_view.board_at;
      g_edit_screen_view.board_saved_zoom = g_edit_screen_view.board_zoom;
   }
   Vec2F32 at_before = g_edit_screen_view.board_at;
   F32     zoom_before = g_edit_screen_view.board_zoom;
   Vec2F32 mouse = Core_WM_MouseFromWindow(FR_MainWindow()->os_window);
   Vec2F32 middle = V2F32(g_edit_screen_view.board_base.min.x + base_dim.x * 0.5f, g_edit_screen_view.board_base.min.y + base_dim.y * 0.5f);
   B32     is_over = Contains2F32(g_edit_screen_view.board, mouse) && !g_edit_screen_view.menu_open;
   F32     zoom = g_edit_screen_view.board_zoom;
   Vec2F32 at = g_edit_screen_view.board_at;

   for (WM_Event* event = FR_Events()->first; event != 0; event = event->next) {
      if (event->kind == WM_EventKind_Press && event->key == WM_Key_MiddleMouseButton && is_over) {
         g_edit_screen_view.board_panning = 1;
         g_edit_screen_view.board_pan_mouse = mouse;
      }
      if (event->kind != WM_EventKind_Scroll || event->delta.y == 0 || !is_over) {
         continue;
      }
      // A notch is 120, down is over 0.
      F32 notches = Clamp(-4.0f, event->delta.y / 120.0f, 4.0f);
      if (event->modifiers == WM_Modifier_Ctrl) {
         // The point of the page under the mouse stays under it.
         F32 zoom_new = Clamp(_EDIT_SCREEN_BOARD_ZOOM_MIN, zoom * PowF32(_EDIT_SCREEN_BOARD_ZOOM_STEP, -notches), _EDIT_SCREEN_BOARD_ZOOM_MAX);
         Vec2F32 under = V2F32(at.x + (mouse.x - middle.x) / (base_dim.x * zoom), at.y + (mouse.y - middle.y) / (base_dim.y * zoom));
         at = V2F32(under.x - (mouse.x - middle.x) / (base_dim.x * zoom_new), under.y - (mouse.y - middle.y) / (base_dim.y * zoom_new));
         zoom = zoom_new;
      } else if (event->modifiers == WM_Modifier_Shift) {
         at.x += notches * _EDIT_SCREEN_BOARD_WHEEL / zoom;
      } else if (event->modifiers == 0) {
         at.y += notches * _EDIT_SCREEN_BOARD_WHEEL / zoom;
      }
   }

   // Ctrl with + and -, a notch of the wheel each, for a touchpad: about the
   // mouse when it is over the board, else about the board's middle.
   WM_EventList* events = FR_Events();
   WM_Window     window = FR_MainWindow()->os_window;
   WM_Modifiers  ctrl_shift = WM_Modifier_Ctrl | WM_Modifier_Shift;
   F32           key_notches = 0;
   if (Core_WM_KeyPress(events, window, WM_Modifier_Ctrl, WM_Key_Equal) || Core_WM_KeyPress(events, window, ctrl_shift, WM_Key_Equal) ||
       Core_WM_KeyPress(events, window, WM_Modifier_Ctrl, WM_Key_NumPlus)) {
      key_notches += 1.0f;
   }
   if (Core_WM_KeyPress(events, window, WM_Modifier_Ctrl, WM_Key_Minus) || Core_WM_KeyPress(events, window, WM_Modifier_Ctrl, WM_Key_NumMinus)) {
      key_notches -= 1.0f;
   }
   if (key_notches != 0) {
      Vec2F32 about = is_over ? mouse
                              : V2F32((g_edit_screen_view.board.min.x + g_edit_screen_view.board.max.x) * 0.5f,
                                      (g_edit_screen_view.board.min.y + g_edit_screen_view.board.max.y) * 0.5f);
      F32     zoom_new = Clamp(_EDIT_SCREEN_BOARD_ZOOM_MIN, zoom * PowF32(_EDIT_SCREEN_BOARD_ZOOM_STEP, key_notches), _EDIT_SCREEN_BOARD_ZOOM_MAX);
      Vec2F32 under = V2F32(at.x + (about.x - middle.x) / (base_dim.x * zoom), at.y + (about.y - middle.y) / (base_dim.y * zoom));
      at = V2F32(under.x - (about.x - middle.x) / (base_dim.x * zoom_new), under.y - (about.y - middle.y) / (base_dim.y * zoom_new));
      zoom = zoom_new;
   }

   if (g_edit_screen_view.board_panning) {
      if (!Core_WM_KeyIsDown(WM_Key_MiddleMouseButton)) {
         g_edit_screen_view.board_panning = 0;
      } else {
         // The board goes with the mouse.
         at.x -= (mouse.x - g_edit_screen_view.board_pan_mouse.x) / (base_dim.x * zoom);
         at.y -= (mouse.y - g_edit_screen_view.board_pan_mouse.y) / (base_dim.y * zoom);
         g_edit_screen_view.board_pan_mouse = mouse;
      }
   }

   g_edit_screen_view.board_zoom = zoom;
   g_edit_screen_view.board_at = V2F32(Clamp(-DECK_CANVAS_REACH, at.x, DECK_CANVAS_REACH), Clamp(-DECK_CANVAS_REACH, at.y, DECK_CANVAS_REACH));

   // Written once it has come to rest somewhere new, not at every notch.
   B32 is_at_rest = (!g_edit_screen_view.board_panning && g_edit_screen_view.board_zoom == zoom_before && g_edit_screen_view.board_at.x == at_before.x &&
                     g_edit_screen_view.board_at.y == at_before.y);
   B32 is_new = (g_edit_screen_view.board_zoom != g_edit_screen_view.board_saved_zoom || g_edit_screen_view.board_at.x != g_edit_screen_view.board_saved_at.x ||
                 g_edit_screen_view.board_at.y != g_edit_screen_view.board_saved_at.y);
   if (is_at_rest && is_new && g_edit_screen_view.board_file_size != 0) {
      _EditScreen_BoardSave();
   }
}

////////////////////////////////
//~ bgz: input
//
// The keys. Nothing is changed here: each key pushes its op, in the order
// the keys are taken - the screen's own first, then the text's, from what
// is left of the frame's events (Vim_Input).

void
EditScreen_Input(const App_State* app_state, StateOp_List* ops, Vec2F32 window_dim) {
   WM_EventList* events = FR_Events();
   WM_Window     window = FR_MainWindow()->os_window;

   for (WM_Event* event = events->first; event != 0; event = event->next) {
      if (event->kind == WM_EventKind_WindowClose) {
         StateOp_App_RequestQuit(ops);
      }
      // Of several things dropped at once, the first is used. An image or a
      // video is a picture for the slide. Anything else is a deck to open.
      if (event->kind == WM_EventKind_FileDrop && event->strings.first != 0) {
         String8 path = PushStr8Copy(ops->arena, event->strings.first->string);
         B32     is_folder = !!(PropertiesFromFilePath(path).flags & FilePropertyFlag_IsFolder);
         if (!is_folder && (Image_NameIsImage(path) || Video_NameIsVideo(path))) {
            StateOp_EditScreen_DropPicture(ops)->path = path;
         } else {
            // The rest of this frame's input was for the deck that is going.
            StateOp_App_OpenPath(ops)->path = path;
            return;
         }
      }
   }

   Editor_Editor* editor = app_state->editor;
   _EditScreen_Layout   layout = _EditScreen_LayoutFromWindowDim(app_state, window_dim);

   //- bgz: the right-click menu: Esc closes it, before Esc does anything else
   if (g_edit_screen_view.menu_open && Core_WM_KeyPress(events, window, 0, WM_Key_Esc)) {
      g_edit_screen_view.menu_open = 0;
   }
   // And the opacity slider: what a held bar had is not written.
   if (g_edit_screen_view.opacity_open && Core_WM_KeyPress(events, window, 0, WM_Key_Esc)) {
      g_edit_screen_view.opacity_open = 0;
      g_edit_screen_view.opacity_held = 0;
   }
   // And crop mode: Esc leaves the picture as it was, Return writes the crop.
   if (g_edit_screen_view.crop_open) {
      if (Core_WM_KeyPress(events, window, 0, WM_Key_Esc)) {
         g_edit_screen_view.crop_open = 0;
         g_edit_screen_view.crop_held = 0;
      } else if (Core_WM_KeyPress(events, window, 0, WM_Key_Return)) {
         _EditScreen_CropDone(app_state);
      }
   }

   //- bgz: a piece of the slide dragged by the mouse (place\place.c): Esc
   // gives it up, before Esc does anything else
   Place_Keys();

   //- bgz: the list under an @ line being typed (complete\complete.c): its
   // keys - Up, Down, Tab, Return, Esc - while it shows, before they are
   // anything else's
   Complete_Input(app_state, ops);

   //- bgz: the screen's own keys, taken before the editor sees them
   B32 is_fullscreen = app_state->fullscreen;
   if (Core_WM_KeyPress(events, window, 0, WM_Key_F11) ||
       Core_WM_KeyPress(events, window, WM_Modifier_Alt, WM_Key_Return)) {
      StateOp_App_ToggleFullscreen(ops);
   }
   // Esc closes what is open, one thing a press: the list of pictures, then
   // vim's insert or visual mode, back to command mode (vim\vim.c), then
   // what is selected - the words, and the box in the preview around the
   // piece the cursor is in - then fullscreen.
   B32 vim_escaped = 0;
   if (Core_WM_KeyPress(events, window, 0, WM_Key_Esc)) {
      B32 has_selection = (editor->mark != editor->cursor);
      if (app_state->edit_screen.show_pictures) {
         StateOp_EditScreen_ClosePictures(ops);
      } else if (Vim_WantsEsc(app_state)) {
         StateOp_Vim_Escape(ops);
         vim_escaped = 1;
      } else if (has_selection || !g_caret_view.focus_hidden) {
         StateOp_EditScreen_Deselect(ops);
      } else if (is_fullscreen) {
         StateOp_App_ToggleFullscreen(ops);
      }
   }

   // As a click on the Format panel's header does (EditScreen_Build).
   if (Core_WM_KeyPress(events, window, 0, WM_Key_F1)) {
      StateOp_EditScreen_ToggleFormat(ops);
   }

   // The Animations pane, opened and closed.
   if (Core_WM_KeyPress(events, window, WM_Modifier_Alt, WM_Key_A)) {
      g_edit_screen_view.anims_open = !g_edit_screen_view.anims_open;
   }
   // The left side put away, and brought back.
   if (Core_WM_KeyPress(events, window, WM_Modifier_Alt, WM_Key_LeftBracket)) {
      StateOp_EditScreen_ToggleText(ops);
   }

   // Bold and code, around what is selected (the Format panel's two lines
   // for them do the same).
   // Ctrl+B while typing only: in vim's other modes it is words back.
   if (app_state->vim.mode == Vim_Mode_Insert && Core_WM_KeyPress(events, window, WM_Modifier_Ctrl, WM_Key_B)) {
      StateOp_EditScreen_Wrap(ops)->is_code = 0;
   }
   if (Core_WM_KeyPress(events, window, WM_Modifier_Ctrl, WM_Key_E)) {
      StateOp_EditScreen_Wrap(ops)->is_code = 1;
   }
   // A link of what is selected: while typing only too, Ctrl+K being a
   // step of vim's in its other modes.
   if (app_state->vim.mode == Vim_Mode_Insert && Core_WM_KeyPress(events, window, WM_Modifier_Ctrl, WM_Key_K)) {
      StateOp_EditScreen_MakeLink(ops);
   }

   // The words the cursor is in, larger and smaller (text_style\text_style.c) - and
   // with Ctrl and the wheel, those the mouse is over, or those picked.
   TextStyle_Input(app_state, ops);
   Place_CtrlWheel(app_state);
   _EditScreen_BoardInput(app_state);

   if (Core_WM_KeyPress(events, window, WM_Modifier_Ctrl, WM_Key_S)) {
      StateOp_EditScreen_Save(ops);
   }

   B32 present_pressed = Core_WM_KeyPress(events, window, 0, WM_Key_F5);

   //- bgz: the list of pictures, kept up with the folder while it is open
   //
   // Its clicks and wheel, and the Format lines', are taken where they are
   // built (EditScreen_Build).
   if (app_state->edit_screen.show_format && app_state->edit_screen.show_pictures) {
      U64 scan_us = (U64)(_EDIT_SCREEN_PICTURES_SCAN_SECONDS * 1000000.0f);
      if (NowTimeUS() - g_edit_screen_view.pictures_scanned_us >= scan_us) {
         _EditScreen_ScanPictures(app_state);
      }
   }

   //- bgz: slides moved (the + that adds one is a UI box: EditScreen_Build)
   {
      B32 move_earlier = Core_WM_KeyPress(events, window, WM_Modifier_Alt, WM_Key_Left);
      B32 move_later = Core_WM_KeyPress(events, window, WM_Modifier_Alt, WM_Key_Right);
      if (move_earlier || move_later) {
         StateOp_EditScreen_MoveSlide(ops)->to_later = move_later;
      }
   }

   //- bgz: a piece of the slide picked whole - a picture clicked, or a box
   // clicked away from its words: Delete or Backspace takes it out, instead
   // of a letter. Not while a / is typed: its keys are its own.
   if (EditScreen_PickedIsGood(app_state) && g_place_view.drag.state != Place_DragState_Dragging && !app_state->vim.finding) {
      B32 is_delete = Core_WM_KeyPress(events, window, 0, WM_Key_Delete);
      B32 is_backspace = Core_WM_KeyPress(events, window, 0, WM_Key_Backspace);
      if (is_delete || is_backspace) {
         StateOp_EditScreen_DeletePiece(ops);
      }
      // Copied, cut and duplicated as pieces, not as the editor's text.
      if (Core_WM_KeyPress(events, window, WM_Modifier_Ctrl, WM_Key_C)) {
         StateOp_EditScreen_CopyPieces(ops)->is_cut = 0;
      }
      if (Core_WM_KeyPress(events, window, WM_Modifier_Ctrl, WM_Key_X)) {
         StateOp_EditScreen_CopyPieces(ops)->is_cut = 1;
      }
      if (Core_WM_KeyPress(events, window, WM_Modifier_Ctrl, WM_Key_D)) {
         StateOp_EditScreen_DuplicatePieces(ops);
      }
      // In front of the others, and behind them.
      WM_Modifiers ctrl_shift = WM_Modifier_Ctrl | WM_Modifier_Shift;
      if (Core_WM_KeyPress(events, window, ctrl_shift, WM_Key_RightBracket)) {
         StateOp_EditScreen_OrderPieces(ops)->to_back = 0;
      }
      if (Core_WM_KeyPress(events, window, ctrl_shift, WM_Key_LeftBracket)) {
         StateOp_EditScreen_OrderPieces(ops)->to_back = 1;
      }
      // To a slide of their own, at the deck's end.
      if (Core_WM_KeyPress(events, window, ctrl_shift, WM_Key_N)) {
         StateOp_EditScreen_LiftPieces(ops);
      }
      // Lined up, and spaced evenly (place\place.c).
      struct {
         WM_Key            key;
         Place_ArrangeKind kind;
      } arranges[] = {
          {WM_Key_Left, Place_ArrangeKind_Left},  {WM_Key_Right, Place_ArrangeKind_Right}, {WM_Key_Up, Place_ArrangeKind_Top},
          {WM_Key_Down, Place_ArrangeKind_Bottom}, {WM_Key_C, Place_ArrangeKind_CenterX},   {WM_Key_M, Place_ArrangeKind_CenterY},
          {WM_Key_H, Place_ArrangeKind_SpaceX},    {WM_Key_V, Place_ArrangeKind_SpaceY},
      };
      for (U64 i = 0; i < ArrayCount(arranges); i += 1) {
         if (Core_WM_KeyPress(events, window, ctrl_shift, arranges[i].key)) {
            StateOp_Place_Arrange(ops)->kind = arranges[i].kind;
         }
      }
      // The arrows move them, not the cursor: a small step, a larger one
      // with Shift (place\place.c). In page units, the same across and down.
      WM_Key arrows[4] = {WM_Key_Left, WM_Key_Right, WM_Key_Up, WM_Key_Down};
      for (U64 i = 0; i < ArrayCount(arrows); i += 1) {
         B32 is_small = Core_WM_KeyPress(events, window, 0, arrows[i]);
         B32 is_large = !is_small && Core_WM_KeyPress(events, window, WM_Modifier_Shift, arrows[i]);
         if (is_small || is_large) {
            F32 units = is_small ? _EDIT_SCREEN_NUDGE_SMALL : _EDIT_SCREEN_NUDGE_LARGE;
            F32 sign = (i == 0 || i == 2) ? -1.0f : 1.0f;
            Place_NudgeOpParams* nudge = StateOp_Place_Nudge(ops);
            nudge->dx = (i < 2) ? sign * units / VIEW_PAGE_W : 0.0f;
            nudge->dy = (i < 2) ? 0.0f : sign * units / VIEW_PAGE_H;
         }
      }
   }

   //- bgz: pieces copied, pasted as pieces - while the clipboard has what
   // copying them put there (the \r Windows may give it aside). Looked at
   // before the key is taken: else it is the editor's, as text.
   B32 has_paste = 0;
   for (WM_Event* event = events->first; event != 0 && g_edit_screen_view.clip_count != 0; event = event->next) {
      has_paste |= (event->kind == WM_EventKind_Press && event->key == WM_Key_V && event->modifiers == WM_Modifier_Ctrl);
   }
   if (has_paste && Place_BoxesAreGood(app_state)) {
      Temp    scratch = ScratchBegin(0, 0);
      String8 got = Core_WM_GetClipboardText(scratch.arena);
      U8*     clean = PushArray(scratch.arena, U8, got.size + 1);
      U64     clean_size = 0;
      for (U64 i = 0; i < got.size; i += 1) {
         if (got.str[i] != '\r') {
            clean[clean_size] = got.str[i];
            clean_size += 1;
         }
      }
      if (Str8Match(Str8(clean, clean_size), g_edit_screen_view.clip_text, 0) &&
          Core_WM_KeyPress(events, window, WM_Modifier_Ctrl, WM_Key_V)) {
         StateOp_EditScreen_PastePieces(ops);
      }
      ScratchEnd(scratch);
   }

   //- bgz: a picture pasted (a screenshot): when the clipboard has no text.
   // With text too (copied from a web page), the text is pasted.
   B32 has_picture_paste = 0;
   for (WM_Event* event = events->first; event != 0 && app_state->editor != 0; event = event->next) {
      has_picture_paste |= (event->kind == WM_EventKind_Press && event->key == WM_Key_V && event->modifiers == WM_Modifier_Ctrl);
   }
   if (has_picture_paste) {
      Temp scratch = ScratchBegin(0, 0);
      if (Core_WM_GetClipboardText(scratch.arena).size == 0 && Core_WM_KeyPress(events, window, WM_Modifier_Ctrl, WM_Key_V)) {
         StateOp_EditScreen_PastePicture(ops);
      }
      ScratchEnd(scratch);
   }

   //- bgz: everything else is the text's: vim's keys by the mode it is in,
   // then the editor's, an op each (vim\vim.c)
   Vim_Input(app_state, ops, layout.editor_box, vim_escaped);

   if (present_pressed) {
      StateOp_EditScreen_Present(ops);
   }
}

void
EditScreen_ScrollText(App_State* app_state, Vec2F32 window_dim) {
   if (app_state->is_editing && app_state->editor != 0 && !app_state->edit_screen.hide_text) {
      Editor_Scroll(app_state->editor, app_state->frame_arena, _EditScreen_LayoutFromWindowDim(app_state, window_dim).editor_box);
   }
}

#include "edit_screen_view.c"
