#pragma once

////////////////////////////////
//~ bgz: view
//
// Draws one slide into a rect - the whole window when presenting, the preview
// when editing: lays out its title, body and picture, and issues the draw
// calls. Nothing is kept between frames - a slide is laid out again every
// time it is drawn.
//
// A slide is designed on a page of VIEW_PAGE_W by VIEW_PAGE_H units, which is
// scaled to the largest size that fits the rect with its shape kept, in the
// middle. Every size in view.c is in those units. The page has no edge of its
// own: what is behind the rect shows around it.
//
// A slide that is only a picture is not put on the page: the picture fills
// the rect.
//
// The deck's theme gives the colours, and each slide's layout says where its
// pictures go - beside the words on either side, or the first behind them -
// or puts every line in the middle. Several pictures share the room the
// layout has for them, as a grid. An @place line puts one picture, the
// title or a block of the body where it says instead. The body's blocks
// (@box) that are not placed are one under another, where the body is.
// Words are never made smaller to fit: a block's that do not fit its room
// are not shown, Deck_Box's scroll says how far down them it shows, and a
// scroll bar beside the room says there are more.
// @size and @color lines (Deck_Look) give the title's words, or a block's,
// a size and a colour of their own.

#define VIEW_PAGE_W 1280.0f
#define VIEW_PAGE_H 720.0f

// The page's margins, in its units: what is inside them is where a slide's
// words go, unless an @place line puts them elsewhere.
#define VIEW_MARGIN_X      90.0f
#define VIEW_MARGIN_TOP    64.0f
#define VIEW_MARGIN_BOTTOM 56.0f

// A theme's colours. The background is the caller's to draw, behind the
// slide and around it: a slide is drawn over it, at any alpha.
typedef struct View_Colors View_Colors;
struct View_Colors {
   Vec4F32 background;
   Vec4F32 title;
   Vec4F32 body;
   Vec4F32 accent; // the bar under the title, headings, bullets' dots
};

View_Colors View_ColorsFromTheme(Deck_Theme theme);

// How many pixels a page unit is in a rect of this size.
F32 View_ScaleFromDim(Vec2F32 dim);

// The largest rect of the page's shape that fits in rect, in the middle.
Rng2F32 View_PageRectFromRect(Rng2F32 rect);

// The image as large as fits in rect with its shape kept, in the middle of
// it. alpha is how much of it shows over what is already drawn.
void View_DrawImageFit(Image_Image* image, Rng2F32 rect, F32 alpha);

// Where a piece of a slide was drawn, and where in the deck's text it is
// from: what a click on the slide is a click on.
typedef struct View_Hit View_Hit;
struct View_Hit {
   View_Hit* next;
   Rng2F32   rect;
   Rng1U64   text_range;
};

// Where something an @place line can move was put. In pixels. A picture's
// is the picture as drawn, a block of the body's as tall as its words, the
// title's as wide as its words. As many as a slide can have: each picture,
// each block and the title.
#define VIEW_MAX_BOXES (DECK_MAX_PICTURES + DECK_MAX_BOXES + 1)
typedef struct View_Box View_Box;
struct View_Box {
   Deck_PlaceKind kind;
   U64            idx; // which of the slide's pictures, or blocks of its body (Deck_Box). 0 for the title
   Rng2F32        rect;
   // The part of their usual size its words were drawn at: an @size line's,
   // or 1. 0 for a picture.
   F32 text_size;
   // The room its words have: they wrap at its width, and those under its
   // bottom are not shown. A placed block's or title's is its place. A
   // block's that is not placed is the body's width, down to where the
   // next block starts - or, for the last of them, the body's bottom. A
   // picture's is rect.
   Rng2F32 room;
   // The y under its last word, as drawn: under room's bottom when there
   // are more words than room. 0 for a picture.
   F32 words_max_y;
   // A block with more words than its room has a scroll bar beside the
   // room: where it runs (bar_track), the part of it that stands for what
   // the room shows (bar_thumb), and how tall all the words are, in pixels
   // (words_height) - more than the track. All zero when the words fit. Of
   // the blocks that share the body's room, the last has the one bar there
   // is for them all.
   Rng2F32 bar_track;
   Rng2F32 bar_thumb;
   F32     words_height;
};

// A run of letters as drawn: one line of a wrapped title or heading, or
// one piece of a line of the body (a word, or a part of one drawn alike).
// With these, a letter of the deck's text can be found on the slide, and a
// point on the slide in the text (caret\caret.c). Runs of words that are
// not shown - under the bottom of their block's room - are here too.
typedef struct View_Run View_Run;
struct View_Run {
   View_Run*      next;
   Rng2F32        rect;       // the letters across, the line they are on down
   Rng1U64        text_range; // where they are in the deck's text. Empty for a line with no words yet
   FNT_Tag        font;       // what they were drawn with: Text_Width with these
   F32            px;         // measures them as drawn
   Deck_PlaceKind kind;       // whose they are: the title's, or a block's
   U64            idx;        // which block
};

// Where a link's words (deck.h's Deck_Link) were drawn - a piece for each
// line they are on - and what it opens: a copy of its address, so it can be
// opened when the text it is from has changed or gone. One with a longer
// address than fits here has none, and opens nothing.
#define VIEW_MAX_LINKS        24
#define VIEW_LINK_ADDRESS_MAX 512
typedef struct View_Link View_Link;
struct View_Link {
   Rng2F32 rect;
   Rng1U64 address_range; // where the address is in the deck's text
   U8      address[VIEW_LINK_ADDRESS_MAX];
   U64     address_size;
};

// Which of links pos is on, or -1.
S64 View_LinkAt(View_Link* links, U64 link_count, Vec2F32 pos);

typedef struct View_HitList View_HitList;
struct View_HitList {
   View_Hit* first;
   View_Hit* last;
   U64       count;

   View_Run* first_run;
   View_Run* last_run;
   U64       run_count;

   // Where the slide's title, each block of its body and each of its
   // pictures were put: what an @place line would move. None for a picture
   // behind the words.
   View_Box boxes[VIEW_MAX_BOXES];
   U64      box_count;
   Rng2F32  page; // the page the slide was drawn on

   // The slide's links, as far as they show: a block's words under its
   // room have none. Past VIEW_MAX_LINKS, the rest are drawn and not here.
   View_Link links[VIEW_MAX_LINKS];
   U64       link_count;

   // Set by the caller before the call: the scroll bars are only put on the
   // boxes, not drawn - the caller has bars of its own there (the edit
   // screen's, UI scroll bars).
   B32 bars_by_caller;
};

// How a piece is drawn part of the way through its @animate lines (deck's
// Deck_Anim): each one's effect, View_MotionAdd'ed at how far through it is,
// t from 0 to 1. A piece with none is drawn as it is (View_MotionNone).
// hidden: not come in yet - not drawn, and no hits, runs or links.
typedef struct View_Motion View_Motion;
struct View_Motion {
   B32     hidden;
   F32     alpha; // times the piece's
   Vec2F32 fly;   // how far it is moved, in page widths and heights
   F32     zoom;  // how large, about its middle: 1 as it is
   Rng2F32 wipe;  // the part of it that shows, in parts of it: 0,0 to 1,1 all of it
};
// One for each piece of a slide, as Deck_Anim's kind and idx say.
typedef struct View_Motions View_Motions;
struct View_Motions {
   View_Motion title;
   View_Motion boxes[DECK_MAX_BOXES];
   View_Motion pictures[DECK_MAX_PICTURES];
};

View_Motion  View_MotionNone(void);
void         View_MotionsNone(View_Motions* motions);
// The piece's motion, by Deck_Anim's kind and idx. 0 for none such.
View_Motion* View_MotionOf(View_Motions* motions, Deck_PlaceKind kind, U64 idx);
void         View_MotionAdd(View_Motion* motion, Deck_Anim* anim, F32 t);

// How far an animation is part of the way to its end in a frame dt seconds
// long, as the UI layer's animations take it (UI_AnimParams' rate): it
// slows to its end, and is VIEW_ANIM_DONE of the way in about 0.4 seconds,
// twice that slow and half that fast.
#define VIEW_ANIM_DONE 0.98f
F32 View_AnimRate(Deck_AnimSpeed speed, F32 dt);

// The slide is drawn with whichever of its pictures are loaded: loading is
// the caller's business (Deck_LoadSlide). alpha is as for
// View_DrawImageFit, for the whole slide. Line lists for wrapped text go on
// arena, and are not needed after the call. Nothing is drawn outside rect.
//
// A picture that could not be loaded (slide->load_failed) is drawn as a box
// with its file's name in it.
//
// hits, if not 0, is given a hit for the title, for each line of the body
// and for each picture, on arena, the boxes of what can be moved, the runs
// of letters, and the links.
//
// theme is the deck's, for the colours. The slide's own layout
// (slide->layout) says where its picture and words go, and its @place lines
// (slide->places, and the pictures' and blocks' own) put any of them
// somewhere else.
//
// step is how many of the slide's steps (deck's @step, Deck_Slide's
// step_count) have come in: what comes in later keeps its room and is not
// seen. VIEW_ALL_STEPS for the slide with all of them.
//
// motions, if not 0, are its pieces part of the way through their
// animations: a piece moved, made larger or smaller, or cut, is so only as it
// is drawn, and its hits are where it was drawn. A piece moved is cut to the
// page.
#define VIEW_ALL_STEPS max_U32
void View_DrawSlide(Arena* arena, const Text_Fonts* fonts, Deck_Theme theme, Deck_Slide* slide, Rng2F32 rect, F32 alpha, U32 step,
                    View_Motions* motions, View_HitList* hits);

// The same with the page anywhere: not fitted to rect, which is only what
// is drawn in - the page can be larger than it, or partly off it. For a
// board (Deck_Slide's is_canvas), which is moved about under the window
// and has pieces off its page: the edit screen's. With all its steps.
void View_DrawSlideOn(Arena* arena, const Text_Fonts* fonts, Deck_Theme theme, Deck_Slide* slide, Rng2F32 page, Rng2F32 rect, F32 alpha,
                      View_Motions* motions, View_HitList* hits);
