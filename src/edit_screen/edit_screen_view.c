// The edit screen's drawing: the panels, the preview, the menu, the notes,
// crop mode, the opacity slider and the Animations pane. Included by
// edit_screen.c, never by main.c. It reads state and pushes ops.

////////////////////////////////
//~ bgz: the Format panel and the status line, in the UI layer
//
//    column      under the text, the left side's width, to the window's bottom
//       header   "Format: ...": a click opens and closes the panel (as F1)
//       rows     the format's lines - or, in their place, the list of
//                pictures (UI_ScrollRows), while it is open
//       status   a / being typed (vim), a notice if one is up, else the
//                file's name and the keys

// A line of text across a box, at the left, with optional text at the right.
PRIVATE void
_EditScreen_BuildBarText(F32 pad, String8 left_tag, String8 left, FNT_Tag left_font, String8 right) {
   UI_PrefHeight(UI_Pct(1, 1)) {
      UI_Spacer(UI_Px(pad, 1));
      UI_SetNextPrefWidth(UI_Pct(1, 0));
      UI_SetNextColorTag(left_tag);
      UI_SetNextFont(left_font);
      UI_Label(left);
      if (right.size != 0) {
         UI_SetNextPrefWidth(UI_TextDim(1, 1));
         UI_SetNextColorTag(Str8Lit("dim"));
         UI_Label(right);
      }
      UI_Spacer(UI_Px(pad, 1));
   }
}

// A word to click, in a row of the Format panel: as tall as the row leaves
// it, with a little room around it, and a white edge when it is what there
// is now, as a colour's square has. 1 when it is clicked.
PRIVATE B32
_EditScreen_BuildRowButton(String8 name, B32 is_now, F32 row_h, F32 ui, B32 interactive, char* fmt, ...) {
   Temp    scratch = ScratchBegin(0, 0);
   va_list args;
   va_start(args, fmt);
   String8 key = PushStr8FV(scratch.arena, fmt, args);
   va_end(args);

   B32 result = 0;
   F32 inset = Max((F32)(S32)(row_h * 0.14f), 1.0f);
   UI_SetNextPrefWidth(UI_ChildrenSum(1));
   UI_SetNextPrefHeight(UI_Px(row_h, 1));
   UI_SetNextChildLayoutAxis(Axis2_Y);
   UI_Box* cell = UI_BuildBoxFromStringf(0, "%S cell", key);
   UI_Parent(cell) {
      // No width: the cell is as wide as what is in it, and a spacer is
      // otherwise as wide as the default.
      UI_SetNextPrefWidth(UI_Px(0, 1));
      UI_Spacer(UI_Px(inset, 1));
      UI_SetNextPrefWidth(UI_TextDim(14.0f * ui, 1));
      UI_SetNextPrefHeight(UI_Px(row_h - inset * 2.0f, 1));
      UI_SetNextTextAlignment(UI_TextAlign_Center);
      UI_SetNextBackgroundColor(V4F32(1, 1, 1, 0.07f));
      UI_SetNextCornerRadius00(3.0f * ui);
      UI_SetNextCornerRadius01(3.0f * ui);
      UI_SetNextCornerRadius10(3.0f * ui);
      UI_SetNextCornerRadius11(3.0f * ui);
      // Keyed by key, but showing only the name: the screen is built with
      // UI_BoxFlag_DisableIDString (frame.c), so a "###" in what is shown
      // would be shown too.
      UI_Box* button = UI_BuildBoxFromStringf(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawText |
                                                  (is_now ? UI_BoxFlag_DrawBorder : 0) |
                                                  (interactive ? UI_BoxFlag_Clickable : 0),
                                              "%S", key);
      UI_BoxEquipDisplayString(button, name);
      button->border_color = V4F32(1, 1, 1, 1);
      if (interactive) {
         UI_Signal signal = UI_SignalFromBox(button);
         if (UI_Hovering(signal)) {
            button->background_color = V4F32(1, 1, 1, 0.18f);
         }
         result = !!UI_Clicked(signal);
      }
   }
   UI_Spacer(UI_Px(6.0f * ui, 1));

   ScratchEnd(scratch);
   return result;
}

// A square of a colour to click, side wide and gap before the next, in a
// row of the Format panel, with a white edge when it is the colour there is
// now. 1 when it is clicked.
PRIVATE B32
_EditScreen_BuildSwatch(Vec4F32 color, B32 is_now, F32 side, F32 gap, F32 row_h, F32 ui, B32 interactive, char* fmt, ...) {
   Temp    scratch = ScratchBegin(0, 0);
   va_list args;
   va_start(args, fmt);
   String8 key = PushStr8FV(scratch.arena, fmt, args);
   va_end(args);

   B32 result = 0;
   F32 inset = (F32)(S32)((row_h - side) * 0.5f);
   UI_SetNextPrefWidth(UI_Px(side, 1));
   UI_SetNextPrefHeight(UI_Px(row_h, 1));
   UI_SetNextChildLayoutAxis(Axis2_Y);
   UI_Box* cell = UI_BuildBoxFromStringf(0, "%S cell", key);
   UI_Parent(cell) {
      UI_Spacer(UI_Px(inset, 1));
      UI_SetNextPrefWidth(UI_Px(side, 1));
      UI_SetNextPrefHeight(UI_Px(side, 1));
      UI_SetNextBackgroundColor(color);
      UI_SetNextCornerRadius00(3.0f * ui);
      UI_SetNextCornerRadius01(3.0f * ui);
      UI_SetNextCornerRadius10(3.0f * ui);
      UI_SetNextCornerRadius11(3.0f * ui);
      UI_Box* swatch = UI_BuildBoxFromStringf(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder |
                                                  (interactive ? UI_BoxFlag_Clickable : 0),
                                              "%S", key);
      // An edge always, faint: white and black are near a theme's panel.
      swatch->border_color = is_now ? V4F32(1, 1, 1, 1) : V4F32(1, 1, 1, 0.22f);
      if (interactive) {
         UI_Signal signal = UI_SignalFromBox(swatch);
         if (UI_Hovering(signal)) {
            swatch->border_color = V4F32(1, 1, 1, 0.75f);
         }
         result = !!UI_Clicked(signal);
      }
   }
   UI_Spacer(UI_Px(gap, 1));

   ScratchEnd(scratch);
   return result;
}

////////////////////////////////
//~ bgz: the preview, in the UI layer
//
// The slide is laid out first, for this frame - into a draw bucket that is
// never drawn - and its pieces are kept: where its words, pictures, title
// and blocks are (g_edit_screen_view.hits, _runs, _boxes). The boxes over
// it are built from those, so they are where the pieces are this frame, and
// a signal is of where the box is now (UIBuild_RectBox):
//
//    1. what the mouse holds goes with it: a piece dragged (place\place.c),
//       a scroll bar (caret\caret.c)
//    2. the slide laid out
//    3. the boxes that are clicked, which are not drawn - first built, first
//       asked: the blocks' scroll bars, the corners' handles, the videos'
//       strips, the words and pictures, the pieces' boxes, the rooms of the
//       words, the small slides and the +
//    4. the slide laid out again, if a click or the wheel moved a block's
//       words. A click that changes the text or the cursor pushes a state
//       op, and shows the frame after
//    5. the boxes that are drawn - first built, drawn on top: the outline
//       of what the mouse is over, the videos' strips, the wash under the
//       mouse, the box of the piece the cursor is in, the selection, the
//       caret, the caption under the slide, the small slides and the +,
//       the slide itself, and the preview's background
//
// So nothing over the slide is a frame behind it: not the caret after
// typing at the bottom of a full block (the keys' ops have run before the
// build), not the outline of a box dragged, not a scroll bar dragged.

//- bgz: what the boxes draw that the UI cannot: slides

typedef struct _EditScreen_Slide _EditScreen_Slide;
struct _EditScreen_Slide {
   const App_State* app_state;
   Rng2F32          page;
   Rng2F32          board;    // what it is drawn in: the page, or more for a board
   B32              is_board;
   F32              edge;     // how thick the line around a board's page is
};

// The preview's slide, as it was laid out in the build: the same scroll,
// and its scroll bars are the UI's (caret\caret.c).
PRIVATE void
_EditScreen_DrawSlide(UI_Box* box, void* user_data) {
   UnusedVariable(box);
   _EditScreen_Slide*     slide = (_EditScreen_Slide*)user_data;
   const App_State* app_state = slide->app_state;
   Deck_Deck*       deck = app_state->deck;
   View_Colors colors = View_ColorsFromTheme(deck->theme);
   Core_D_Rect(slide->board, R2F32P(0, 0, 1, 1), colors.background);
   if (slide->is_board) {
      // Where a slide's page would be, as a faint line: how much of the
      // board one slide holds.
      Vec4F32 line = colors.body;
      line.w = 0.16f;
      Rng2F32 page = slide->page;
      F32     edge = slide->edge;
      Rng2F32 sides[4] = {
          R2F32P(page.min.x, page.min.y, page.max.x, page.min.y + edge),
          R2F32P(page.min.x, page.max.y - edge, page.max.x, page.max.y),
          R2F32P(page.min.x, page.min.y, page.min.x + edge, page.max.y),
          R2F32P(page.max.x - edge, page.min.y, page.max.x, page.max.y),
      };
      for (U64 i = 0; i < ArrayCount(sides); i += 1) {
         Rng2F32 side = Intersect2F32(sides[i], slide->board);
         if (side.max.x > side.min.x && side.max.y > side.min.y) {
            Core_D_Rect(side, R2F32P(0, 0, 1, 1), line);
         }
      }
   }
   if (app_state->slide_idx < deck->slide_count) {
      View_HitList hits = {0};
      hits.bars_by_caller = 1;
      Deck_Slide* drawn = Deck_CopySlide(app_state->frame_arena, &deck->slides[app_state->slide_idx]);
      Caret_BeforeDraw(app_state, drawn);
      Place_PutDrag(app_state, app_state->slide_idx, drawn);
      _EditScreen_PutOpacity(app_state, app_state->slide_idx, drawn);
      _EditScreen_PutCrop(app_state->slide_idx, drawn);
      // A piece playing an animation from the Animations pane, as far through it as it is.
      View_Motions* motions = (g_edit_screen_view.anim_playing && g_edit_screen_view.anim_play_slide_idx == app_state->slide_idx) ? &g_edit_screen_view.anim_motions : 0;
      View_DrawSlideOn(app_state->frame_arena, &app_state->fonts, deck->theme, drawn, slide->page, slide->board, 1.0f, motions, &hits);
   }
}

typedef struct _EditScreen_Thumb _EditScreen_Thumb;
struct _EditScreen_Thumb {
   const App_State* app_state;
   U64              slide_idx;
   Rng2F32          rect;      // exactly: the box's is on whole pixels, and the row is not
   B32              has_frame; // in the box's border colour, frame pixels wide
   F32              frame;
};

// A small slide. Only a picture that is loaded already is drawn: the slide
// showing and the ones next to it. Loading every picture of a long deck for
// its small slides would take the memory Deck_LoadSlide saves.
PRIVATE void
_EditScreen_DrawThumb(UI_Box* box, void* user_data) {
   _EditScreen_Thumb*     thumb = (_EditScreen_Thumb*)user_data;
   const App_State* app_state = thumb->app_state;
   Deck_Deck*       deck = app_state->deck;
   Rng2F32          rect = thumb->rect;
   if (thumb->slide_idx >= deck->slide_count) {
      return;
   }
   if (thumb->has_frame) {
      Core_D_Rect(Pad2F32(rect, thumb->frame), R2F32P(0, 0, 1, 1), box->border_color);
   }
   Core_D_Rect(rect, R2F32P(0, 0, 1, 1), View_ColorsFromTheme(deck->theme).background);
   B32         is_showing = (thumb->slide_idx == app_state->slide_idx);
   Deck_Slide* drawn = Deck_CopySlide(app_state->frame_arena, &deck->slides[thumb->slide_idx]);
   Place_PutDrag(app_state, thumb->slide_idx, drawn);
   _EditScreen_PutOpacity(app_state, thumb->slide_idx, drawn);
   _EditScreen_PutCrop(thumb->slide_idx, drawn);
   View_DrawSlide(app_state->frame_arena, &app_state->fonts, deck->theme, drawn, rect, is_showing ? 1.0f : 0.8f, VIEW_ALL_STEPS, 0, 0);
}

typedef struct _EditScreen_Plus _EditScreen_Plus;
struct _EditScreen_Plus {
   Rng2F32 rect; // exactly, as the small slides'
   F32     half; // how thick a bar is, either side of its middle
};

// The + that adds a slide: its background, and a + of two bars in the
// middle, in the box's text colour - drawn, not written, to be in the
// middle whatever the font.
PRIVATE void
_EditScreen_DrawPlus(UI_Box* box, void* user_data) {
   _EditScreen_Plus* plus = (_EditScreen_Plus*)user_data;
   F32         half = plus->half;
   Rng2F32     rect = plus->rect;
   Vec2F32     dim = Dim2F32(rect);
   Core_D_Rect(rect, R2F32P(0, 0, 1, 1), box->background_color);
   F32     middle_x = (F32)(S32)(rect.min.x + dim.x * 0.5f);
   F32     middle_y = (F32)(S32)(rect.min.y + dim.y * 0.5f);
   F32     arm = (F32)(S32)(Min(dim.x, dim.y) * 0.22f);
   Core_D_Rect(R2F32P(middle_x - arm, middle_y - half, middle_x + arm, middle_y + half), R2F32P(0, 0, 1, 1), box->text_color);
   Core_D_Rect(R2F32P(middle_x - half, middle_y - arm, middle_x + half, middle_y + arm), R2F32P(0, 0, 1, 1), box->text_color);
}

// The preview's slide laid out at page, and its pieces kept. The caret's
// scroll follows the caret (Caret_Follow), and the slide is laid out again
// if it moved.
PRIVATE void
_EditScreen_LayoutPreview(const App_State* app_state, Rng2F32 page, F32 ui) {
   Deck_Deck* deck = app_state->deck;
   g_edit_screen_view.hit_count = 0;
   g_edit_screen_view.run_count = 0;
   g_edit_screen_view.box_count = 0;
   g_edit_screen_view.link_count = 0;
   if (Dim2F32(page).x <= 0 || app_state->slide_idx >= deck->slide_count) {
      return;
   }

   // Asking for the slide is what loads its pictures, and what releases the
   // pictures of slides far from this one.
   Deck_LoadSlide(deck, app_state->slide_idx);
   Deck_Slide*  slide = Deck_CopySlide(app_state->frame_arena, &deck->slides[app_state->slide_idx]);
   View_HitList hits = {0};
   hits.bars_by_caller = 1;
   D_Bucket* bucket = Core_D_BucketMake();
   // With a piece being dragged where the mouse has it (place\place.c).
   Place_PutDrag(app_state, app_state->slide_idx, slide);
   _EditScreen_PutCrop(app_state->slide_idx, slide);
   Core_D_BucketScope(bucket) {
      Caret_BeforeDraw(app_state, slide);
      View_DrawSlideOn(app_state->frame_arena, &app_state->fonts, deck->theme, slide, page, g_edit_screen_view.board, 1.0f, 0, &hits);
      if (Caret_Follow(app_state, slide, &hits)) {
         // A block's words moved to follow the caret, or back to where they
         // end: the slide again, as it now is - or for a frame the caret's
         // line would be cut off, or the wheel would show room past the
         // words.
         MemoryZeroStruct(&hits);
         hits.bars_by_caller = 1;
         Caret_BeforeDraw(app_state, slide);
         View_DrawSlideOn(app_state->frame_arena, &app_state->fonts, deck->theme, slide, page, g_edit_screen_view.board, 1.0f, 0, &hits);
      }
   }

   if (g_edit_screen_view.hits_arena == 0) {
      g_edit_screen_view.hits_arena = ArenaAlloc();
   }
   ArenaClear(g_edit_screen_view.hits_arena);
   g_edit_screen_view.hits = PushArray(g_edit_screen_view.hits_arena, View_Hit, Max(hits.count, 1));
   // The deck laid out is of the text at parsed_edit_count.
   g_edit_screen_view.hits_edit_count = app_state->parsed_edit_count;
   MemoryCopyArray(g_edit_screen_view.boxes, hits.boxes);
   g_edit_screen_view.box_count = hits.box_count;
   g_edit_screen_view.page = hits.page;
   for (U64 i = 0; i < hits.link_count; i += 1) {
      Rng2F32 link_rect = Intersect2F32(hits.links[i].rect, g_edit_screen_view.board);
      if (link_rect.max.x > link_rect.min.x && link_rect.max.y > link_rect.min.y) {
         g_edit_screen_view.links[g_edit_screen_view.link_count] = hits.links[i];
         g_edit_screen_view.links[g_edit_screen_view.link_count].rect = link_rect;
         g_edit_screen_view.link_count += 1;
      }
   }

   F32 grow = 4.0f * ui;
   for (View_Hit* hit = hits.first; hit != 0; hit = hit->next) {
      // A little larger than what was drawn, to be easy to click, and no
      // larger than the slide.
      Rng2F32 rect = Intersect2F32(R2F32P(hit->rect.min.x - grow, hit->rect.min.y - grow * 0.5f, hit->rect.max.x + grow,
                                          hit->rect.max.y + grow * 0.5f),
                                   g_edit_screen_view.board);
      if (rect.max.x <= rect.min.x || rect.max.y <= rect.min.y) {
         continue;
      }
      View_Hit* kept = &g_edit_screen_view.hits[g_edit_screen_view.hit_count];
      g_edit_screen_view.hit_count += 1;
      kept->next = 0;
      kept->rect = rect;
      kept->text_range = hit->text_range;
   }
   Caret_KeepRuns(&hits);
}

////////////////////////////////
//~ bgz: the right-click menu
//
// A right-click on the preview's slide opens a menu where the mouse is, of
// what can be done there, each line with its key beside it - so the keys do
// not have to be remembered, and are learned from it. On a piece: the piece
// is picked first, alone, unless it is one of those picked already, and the
// lines are about all that are picked. On open space: what is not about a
// piece. On words that are selected - a drag across them, right at the
// words - it is about those words and their lines, and nothing is picked:
// bold and code around the words, and a size, a colour and a side for the
// lines the selection is in, each its own (text_style\text_style.c). A click on a line
// does it and closes the menu; a click anywhere else, or Esc, closes it.
// Larger and smaller words leave it open, to be clicked again.
//
// A colour is a row of squares to click, and a side a row of words, with
// "usual" for none of its own; what there is now has a white edge.
//
// It is built first of the preview's boxes (_EditScreen_BuildPreview), so it is
// over everything there and asked before it, with a box the size of the
// window under its lines that takes the click anywhere else. What a line
// does is the op its key pushes.

typedef enum _EditScreen_MenuItemKind {
   _EditScreen_MenuItem_Separator,
   _EditScreen_MenuItem_Copy,
   _EditScreen_MenuItem_Cut,
   _EditScreen_MenuItem_Paste,
   _EditScreen_MenuItem_Duplicate,
   _EditScreen_MenuItem_Delete,
   _EditScreen_MenuItem_Front,
   _EditScreen_MenuItem_Back,
   _EditScreen_MenuItem_Larger,
   _EditScreen_MenuItem_Smaller,
   _EditScreen_MenuItem_UsualSize,
   _EditScreen_MenuItem_Colors, // a row: the colours with names, and usual
   _EditScreen_MenuItem_Aligns, // a row: left, centre, right, and usual
   _EditScreen_MenuItem_Bold,   // around the words selected
   _EditScreen_MenuItem_Code,
   _EditScreen_MenuItem_LineKind,    // with value: an EditScreen_LineKind for the lines selected
   _EditScreen_MenuItem_WordsClip,   // with value: an EditScreen_WordsClip of the words selected
   _EditScreen_MenuItem_AddPicture,  // a file picked, and put where the menu was opened
   _EditScreen_MenuItem_ReplacePicture, // a file picked, in the place of the picture the menu is on
   _EditScreen_MenuItem_VideoWord,   // with value: an EditScreen_VideoWord of the slide's @video line
   _EditScreen_MenuItem_NewSlide,    // after the one showing
   _EditScreen_MenuItem_SlideChange, // with value: an EditScreen_SlideChange
   _EditScreen_MenuItem_Layout,      // with value: a Deck_Layout for the slide
   _EditScreen_MenuItem_Arrange, // with arrange: lined up, or spaced
   _EditScreen_MenuItem_PutBack,
   _EditScreen_MenuItem_PickAll,
   _EditScreen_MenuItem_Lift,      // the pieces picked, to a slide of their own
   _EditScreen_MenuItem_BoardHome, // a board moved back to its page
   _EditScreen_MenuItem_AddShape,  // with value: a Deck_ShapeKind, where the menu was opened
   _EditScreen_MenuItem_ShapeChange, // with value: an EditScreen_ShapeChange of the shape picked
   _EditScreen_MenuItem_Opacity,     // the opacity slider, for the piece the menu is on
   _EditScreen_MenuItem_Link,        // the words selected made a link
   _EditScreen_MenuItem_Rotate,      // with value: quarter turns clockwise to add, to the picture the menu is on
   _EditScreen_MenuItem_Flip,        // with value: 4 mirrored left to right, 8 top to bottom, the picture the menu is on
   _EditScreen_MenuItem_Crop,        // crop mode, for the picture the menu is on
   _EditScreen_MenuItem_RemoveCrop,
   _EditScreen_MenuItem_Background,  // with value: 1 the picture the menu is on made the slide's background, 0 the slide's taken off
   _EditScreen_MenuItem_Step,        // with value: the press presenting the piece the menu is on comes in on, 0 at once
   _EditScreen_MenuItem_StepBullets, // the slide's @step bullets, on or off
   _EditScreen_MenuItem_Animate,     // the Animations pane, opened on the piece the menu is on
} _EditScreen_MenuItemKind;

typedef struct _EditScreen_MenuItem _EditScreen_MenuItem;
struct _EditScreen_MenuItem {
   _EditScreen_MenuItemKind kind;
   String8            name;
   String8            keys;
   Place_ArrangeKind  arrange;
   U64                value;
   UIBuild_Icon       icon;
};

#define _EDIT_SCREEN_MENU_MAX_ITEMS 32

// How large a picture added from the menu is, in parts of the page: the
// room it is fitted in, from where the menu was opened.
#define _EDIT_SCREEN_MENU_PICTURE_W 0.36f
#define _EDIT_SCREEN_MENU_PICTURE_H 0.36f

void
EditScreen_OpenMenu(const App_State* app_state, Vec2F32 pos, B32 has_piece, Deck_PlaceKind kind, U64 idx) {
   g_edit_screen_view.menu_open = 1;
   g_edit_screen_view.menu_pos = pos;
   g_edit_screen_view.opacity_open = 0;
   if (g_edit_screen_view.crop_open) {
      _EditScreen_CropDone(app_state);
   }
   g_edit_screen_view.menu_has_piece = has_piece;
   g_edit_screen_view.menu_has_text = 0;
   g_edit_screen_view.menu_on_thumb = 0;
   g_edit_screen_view.menu_kind = kind;
   g_edit_screen_view.menu_idx = idx;
   // On words selected in this piece: about them, and they stay selected.
   // Not a text box just made, whose line is selected only to be typed
   // over, and not a piece picked whole.
   Editor_Editor* editor = app_state->editor;
   // has_new_box stays up after the box is typed in, until a click looks
   // at it (_EditScreen_TakeOutNewBox): only one still as it was made counts.
   B32 is_new_box = (g_edit_screen_view.has_new_box && editor != 0 && editor->edit_count == g_edit_screen_view.new_box_edit_count);
   if (has_piece && kind != Deck_PlaceKind_Picture && editor != 0 && editor->cursor != editor->mark &&
       !is_new_box && !EditScreen_PickedIsGood(app_state) && app_state->parsed_edit_count == editor->edit_count) {
      U64            target_slide = 0;
      Deck_PlaceKind target_kind = Deck_PlaceKind_Title;
      U64            target_idx = 0;
      if (TextStyle_Target(app_state, &target_slide, &target_kind, &target_idx) && target_slide == app_state->slide_idx &&
          target_kind == kind && target_idx == idx) {
         g_edit_screen_view.menu_has_piece = 0;
         g_edit_screen_view.menu_has_text = 1;
         return;
      }
   }
   // Not one of those picked: it is picked alone, as a click on it would.
   if (has_piece && !EditScreen_PieceIsPicked(app_state, kind, idx)) {
      EditScreen_PreviewClickOpParams* click = StateOp_EditScreen_PreviewClick(app_state->op_list);
      click->pos = pos;
      click->picks = 1;
      click->picks_only = 1;
      click->kind = kind;
      click->idx = idx;
   }
}

// One of the words to click in a row of the menu - a side, or usual: at x,
// with a white edge when it is what there is now. How wide it is to
// width_out, for the next; 1 when it is pressed.
PRIVATE B32
_EditScreen_BuildMenuWord(FNT_Tag font, F32 px, F32 x, F32 row_y, F32 row_h, F32 ui, String8 name, B32 is_now, U64 row_idx, U64 idx,
                    F32* width_out) {
   F32     line_h = Text_LineHeight(font, px);
   F32     inset = Max((F32)(S32)(row_h * 0.14f), 1.0f);
   F32     side_pad = (F32)(S32)(8.0f * ui);
   F32     width = (F32)(S32)(Text_Width(font, px, name) + side_pad * 2.0f);
   Rng2F32 rect = R2F32P(x, row_y + inset, x + width, row_y + row_h - inset);
   UI_Signal signal = UI_SignalFromBox(UIBuild_RectBox(UI_BoxFlag_MouseClickable, rect, "###edit menu word %llu %llu",
                                                       (unsigned long long)row_idx, (unsigned long long)idx));
   UIBuild_Words(font, px, V2F32(x + side_pad, (F32)(S32)(row_y + (row_h - line_h) * 0.5f)), V4F32(0.93f, 0.93f, 0.93f, 1.0f), name,
                 "###edit menu word name %llu %llu", (unsigned long long)row_idx, (unsigned long long)idx);
   if (is_now) {
      UIBuild_Edge(rect, 1.0f, V4F32(1, 1, 1, 1), "###edit menu word now %llu %llu", (unsigned long long)row_idx,
                   (unsigned long long)idx);
   }
   UI_SetNextBackgroundColor(UI_Hovering(signal) ? V4F32(0.30f, 0.50f, 0.95f, 0.55f) : V4F32(1, 1, 1, 0.07f));
   UIBuild_RectBox(UI_BoxFlag_DrawBackground, rect, "###edit menu word ground %llu %llu", (unsigned long long)row_idx,
                   (unsigned long long)idx);
   *width_out = width;
   return !!(signal.f & UI_SignalFlag_LeftPressed);
}

// The words of the menu's rows of things to click, and what each is.
PRIVATE String8 _edit_screen_menu_align_names[] = {Str8LitComp("Left"), Str8LitComp("Centre"), Str8LitComp("Right"), Str8LitComp("Usual")};
PRIVATE U64     _edit_screen_menu_aligns[] = {Deck_Align_Left, Deck_Align_Center, Deck_Align_Right, Deck_Align_COUNT};

// A line's icon at x, in the column before its words: nothing for one with
// no letter in the icon font, or with no icon font.
PRIVATE void
_EditScreen_BuildMenuIcon(UIBuild_Icon icon, F32 px, F32 x, F32 y, Vec4F32 color, U64 row_idx) {
   String8 text = UIBuild_IconText(icon);
   if (text.size != 0 && !Core_FNT_TagMatch(UI_IconFont(), Core_FNT_TagZero())) {
      UIBuild_Words(UI_IconFont(), px, V2F32(x, y), color, text, "###edit menu icon %llu", (unsigned long long)row_idx);
   }
}

// A line's icon, by what it does: its kind, and for some its value.
PRIVATE UIBuild_Icon
_EditScreen_MenuIcon(_EditScreen_MenuItemKind kind, U64 value) {
   UIBuild_Icon icon = UIBuild_Icon_None;
   switch (kind) {
   case _EditScreen_MenuItem_Copy: icon = UIBuild_Icon_Copy; break;
   case _EditScreen_MenuItem_Cut: icon = UIBuild_Icon_Cut; break;
   case _EditScreen_MenuItem_Paste: icon = UIBuild_Icon_Paste; break;
   case _EditScreen_MenuItem_Delete: icon = UIBuild_Icon_Delete; break;
   case _EditScreen_MenuItem_Duplicate: icon = UIBuild_Icon_Duplicate; break;
   case _EditScreen_MenuItem_Front: icon = UIBuild_Icon_Front; break;
   case _EditScreen_MenuItem_Back: icon = UIBuild_Icon_Back; break;
   case _EditScreen_MenuItem_Arrange: icon = UIBuild_Icon_Arrange; break;
   case _EditScreen_MenuItem_Larger: icon = UIBuild_Icon_Larger; break;
   case _EditScreen_MenuItem_Smaller: icon = UIBuild_Icon_Smaller; break;
   case _EditScreen_MenuItem_UsualSize: icon = UIBuild_Icon_UsualSize; break;
   case _EditScreen_MenuItem_Bold: icon = UIBuild_Icon_Bold; break;
   case _EditScreen_MenuItem_Code: icon = UIBuild_Icon_Code; break;
   case _EditScreen_MenuItem_Link: icon = UIBuild_Icon_Link; break;
   case _EditScreen_MenuItem_Colors: icon = UIBuild_Icon_Color; break;
   case _EditScreen_MenuItem_Aligns: icon = UIBuild_Icon_Align; break;
   case _EditScreen_MenuItem_Crop: icon = UIBuild_Icon_Crop; break;
   case _EditScreen_MenuItem_RemoveCrop: icon = UIBuild_Icon_Crop; break;
   case _EditScreen_MenuItem_Opacity: icon = UIBuild_Icon_Opacity; break;
   case _EditScreen_MenuItem_Background: icon = UIBuild_Icon_Background; break;
   case _EditScreen_MenuItem_AddPicture: icon = UIBuild_Icon_Picture; break;
   case _EditScreen_MenuItem_ReplacePicture: icon = UIBuild_Icon_Replace; break;
   case _EditScreen_MenuItem_VideoWord: icon = UIBuild_Icon_Video; break;
   case _EditScreen_MenuItem_Flip: icon = UIBuild_Icon_Flip; break;
   case _EditScreen_MenuItem_Rotate: icon = (value == 1) ? UIBuild_Icon_RotateRight : UIBuild_Icon_RotateLeft; break;
   case _EditScreen_MenuItem_NewSlide: icon = UIBuild_Icon_NewSlide; break;
   case _EditScreen_MenuItem_Lift: icon = UIBuild_Icon_Lift; break;
   case _EditScreen_MenuItem_PickAll: icon = UIBuild_Icon_PickAll; break;
   case _EditScreen_MenuItem_PutBack: icon = UIBuild_Icon_PutBack; break;
   case _EditScreen_MenuItem_BoardHome: icon = UIBuild_Icon_Home; break;
   case _EditScreen_MenuItem_Layout: icon = UIBuild_Icon_Layout; break;
   case _EditScreen_MenuItem_Animate: icon = UIBuild_Icon_Animate; break;
   case _EditScreen_MenuItem_StepBullets: icon = UIBuild_Icon_Steps; break;
   case _EditScreen_MenuItem_WordsClip: {
      icon = (value == EditScreen_WordsClip_Copy) ? UIBuild_Icon_Copy : (value == EditScreen_WordsClip_Cut) ? UIBuild_Icon_Cut : UIBuild_Icon_Paste;
   } break;
   case _EditScreen_MenuItem_LineKind: {
      icon = (value == EditScreen_LineKind_Heading)     ? UIBuild_Icon_Heading
             : (value == EditScreen_LineKind_Paragraph) ? UIBuild_Icon_Paragraph
                                                        : UIBuild_Icon_Bullets;
   } break;
   case _EditScreen_MenuItem_AddShape: {
      icon = (value == Deck_ShapeKind_Oval)    ? UIBuild_Icon_Oval
             : (value == Deck_ShapeKind_Line)  ? UIBuild_Icon_Line
             : (value == Deck_ShapeKind_Arrow) ? UIBuild_Icon_Arrow
                                               : UIBuild_Icon_Rect;
   } break;
   case _EditScreen_MenuItem_ShapeChange: icon = (value == EditScreen_ShapeChange_Turn) ? UIBuild_Icon_RotateRight : UIBuild_Icon_Outline; break;
   case _EditScreen_MenuItem_SlideChange: {
      icon = (value == EditScreen_SlideChange_Duplicate) ? UIBuild_Icon_Duplicate
             : (value == EditScreen_SlideChange_Delete)  ? UIBuild_Icon_Delete
                                                         : UIBuild_Icon_Board;
   } break;
   default: break;
   }
   return icon;
}

PRIVATE void
_EditScreen_BuildMenu(const App_State* app_state, _EditScreen_Layout* layout, B32 interactive) {
   if (!g_edit_screen_view.menu_open) {
      return;
   }
   // Gone with what it was about: the slide, the pieces picked, or the
   // words selected.
   B32 text_gone = g_edit_screen_view.menu_has_text && (app_state->editor == 0 || app_state->editor->cursor == app_state->editor->mark);
   if (!interactive || !Place_BoxesAreGood(app_state) || (g_edit_screen_view.menu_has_piece && !EditScreen_PickedIsGood(app_state)) || text_gone) {
      g_edit_screen_view.menu_open = 0;
      return;
   }
   B32 has_text = g_edit_screen_view.menu_has_text;
   StateOp_List* ops = app_state->op_list;
   F32           ui = layout->ui;

   //- bgz: its lines
   _EditScreen_MenuItem items[_EDIT_SCREEN_MENU_MAX_ITEMS] = {0};
   U64            count = 0;
#define _EditScreen_MenuAdd(kind_, name_, keys_) \
   (items[count].kind = (kind_), items[count].name = Str8Lit(name_), items[count].keys = Str8Lit(keys_), \
    items[count].icon = _EditScreen_MenuIcon((kind_), items[count].value), count += 1)
#define _EditScreen_MenuAddArrange(arrange_, name_, keys_) \
   (items[count].arrange = (arrange_), _EditScreen_MenuAdd(_EditScreen_MenuItem_Arrange, name_, keys_))
#define _EditScreen_MenuAddValue(kind_, value_, name_, keys_) (items[count].value = (U64)(value_), _EditScreen_MenuAdd(kind_, name_, keys_))
   U64 picked = g_edit_screen_view.picked_count;
   B32 has_words = 0;
   for (U64 i = 0; i < picked; i += 1) {
      has_words |= (g_edit_screen_view.picked_kinds[i] != Deck_PlaceKind_Picture);
   }
   if (has_text) {
      _EditScreen_MenuAddValue(_EditScreen_MenuItem_WordsClip, EditScreen_WordsClip_Copy, "Copy", "");
      _EditScreen_MenuAddValue(_EditScreen_MenuItem_WordsClip, EditScreen_WordsClip_Cut, "Cut", "");
      _EditScreen_MenuAddValue(_EditScreen_MenuItem_WordsClip, EditScreen_WordsClip_Paste, "Paste over them", "");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Separator, "", "");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Bold, "Bold", "Ctrl+B");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Code, "Code", "Ctrl+E");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Link, "Make a link", "Ctrl+K");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Separator, "", "");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Larger, "Larger", "Ctrl+]");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Smaller, "Smaller", "Ctrl+[");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_UsualSize, "Usual size", "");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Separator, "", "");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Colors, "", "");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Aligns, "", "");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Separator, "", "");
      _EditScreen_MenuAddValue(_EditScreen_MenuItem_LineKind, EditScreen_LineKind_Bullet, "Bullets", "- ");
      _EditScreen_MenuAddValue(_EditScreen_MenuItem_LineKind, EditScreen_LineKind_InnerBullet, "Inner bullets", "  - ");
      _EditScreen_MenuAddValue(_EditScreen_MenuItem_LineKind, EditScreen_LineKind_Heading, "Heading", "## ");
      _EditScreen_MenuAddValue(_EditScreen_MenuItem_LineKind, EditScreen_LineKind_Paragraph, "Plain lines", "");
   } else if (g_edit_screen_view.menu_has_piece) {
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Copy, "Copy", "Ctrl+C");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Cut, "Cut", "Ctrl+X");
      if (g_edit_screen_view.clip_count != 0) {
         _EditScreen_MenuAdd(_EditScreen_MenuItem_Paste, "Paste", "Ctrl+V");
      }
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Duplicate, "Duplicate", "Ctrl+D");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Delete, "Delete", "Del");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Separator, "", "");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Lift, "Move to a new slide", "Ctrl+Shift+N");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Separator, "", "");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Front, "Bring to front", "Ctrl+Shift+]");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Back, "Send to back", "Ctrl+Shift+[");
      // How much of it shows, beside it: a click opens the slider.
      if (picked == 1) {
         U32 now = _EditScreen_OpacityPercent(app_state, g_edit_screen_view.menu_kind, g_edit_screen_view.menu_idx);
         _EditScreen_MenuAdd(_EditScreen_MenuItem_Opacity, "Opacity...", "");
         items[count - 1].keys = PushStr8F(UI_BuildArena(), "%u%%", now);
      }
      // Which press it comes in on, presenting (@step), with the one it is
      // now beside it. A board is not presented.
      if (picked == 1 && !g_edit_screen_view.is_board) {
         B32     has_step = 0;
         Rng1U64 step_line = {0};
         U32     now_step = _EditScreen_StepOf(app_state, g_edit_screen_view.menu_kind, g_edit_screen_view.menu_idx, &has_step, &step_line);
         if (now_step < DECK_STEP_MAX) {
            _EditScreen_MenuAddValue(_EditScreen_MenuItem_Step, now_step + 1, "Comes in a press later", "");
            items[count - 1].icon = UIBuild_Icon_Later;
            items[count - 1].keys = (now_step == 0) ? Str8Lit("at once") : PushStr8F(UI_BuildArena(), "press %u", now_step);
         }
         if (now_step > 0) {
            _EditScreen_MenuAddValue(_EditScreen_MenuItem_Step, now_step - 1, "Comes in a press sooner", "");
            items[count - 1].icon = UIBuild_Icon_Sooner;
         }
         // How it comes in (@animate), with how many animations it has beside it:
         // the Animations pane, opened on it.
         U64 anim_count = 0;
         _EditScreen_AnimOf(app_state, g_edit_screen_view.menu_kind, g_edit_screen_view.menu_idx, 0, &anim_count);
         _EditScreen_MenuAdd(_EditScreen_MenuItem_Animate, "Animations...", "");
         items[count - 1].keys = (anim_count == 0) ? Str8Lit("none") : PushStr8F(UI_BuildArena(), "%llu", (unsigned long long)anim_count);
      }
      if (has_words && g_edit_screen_view.is_board) {
         // On a board Ctrl and the wheel zoom.
         _EditScreen_MenuAdd(_EditScreen_MenuItem_Separator, "", "");
         _EditScreen_MenuAdd(_EditScreen_MenuItem_Larger, "Larger words", "Ctrl+]");
         _EditScreen_MenuAdd(_EditScreen_MenuItem_Smaller, "Smaller words", "Ctrl+[");
      } else if (has_words) {
         _EditScreen_MenuAdd(_EditScreen_MenuItem_Separator, "", "");
         _EditScreen_MenuAdd(_EditScreen_MenuItem_Larger, "Larger words", "Ctrl+Wheel up");
         _EditScreen_MenuAdd(_EditScreen_MenuItem_Smaller, "Smaller words", "Ctrl+Wheel down");
      }
      if (has_words) {
         _EditScreen_MenuAdd(_EditScreen_MenuItem_UsualSize, "Usual size", "");
         _EditScreen_MenuAdd(_EditScreen_MenuItem_Colors, "", "");
         _EditScreen_MenuAdd(_EditScreen_MenuItem_Aligns, "", "");
      }
      if (picked >= 2) {
         _EditScreen_MenuAdd(_EditScreen_MenuItem_Separator, "", "");
         _EditScreen_MenuAddArrange(Place_ArrangeKind_Left, "Line up left edges", "Ctrl+Shift+Left");
         _EditScreen_MenuAddArrange(Place_ArrangeKind_Right, "Line up right edges", "Ctrl+Shift+Right");
         _EditScreen_MenuAddArrange(Place_ArrangeKind_Top, "Line up tops", "Ctrl+Shift+Up");
         _EditScreen_MenuAddArrange(Place_ArrangeKind_Bottom, "Line up bottoms", "Ctrl+Shift+Down");
         _EditScreen_MenuAddArrange(Place_ArrangeKind_CenterX, "Centre on one line down", "Ctrl+Shift+C");
         _EditScreen_MenuAddArrange(Place_ArrangeKind_CenterY, "Centre on one line across", "Ctrl+Shift+M");
      }
      if (picked >= 3) {
         _EditScreen_MenuAddArrange(Place_ArrangeKind_SpaceX, "Space evenly across", "Ctrl+Shift+H");
         _EditScreen_MenuAddArrange(Place_ArrangeKind_SpaceY, "Space evenly down", "Ctrl+Shift+V");
      }
      // A picture alone: another in its place. A video: how it plays, said
      // with what it is now beside it.
      if (picked == 1 && g_edit_screen_view.menu_kind == Deck_PlaceKind_Picture && app_state->slide_idx < app_state->deck->slide_count &&
          g_edit_screen_view.menu_idx < app_state->deck->slides[app_state->slide_idx].picture_count) {
         Deck_Slide*   menu_slide = &app_state->deck->slides[app_state->slide_idx];
         Deck_Picture* menu_picture = &menu_slide->pictures[g_edit_screen_view.menu_idx];
         String8       path = menu_picture->path;
         _EditScreen_MenuAdd(_EditScreen_MenuItem_Separator, "", "");
         if (menu_picture->is_shape) {
            // A shape: its colour, and filled or not - or which way it goes.
            _EditScreen_MenuAdd(_EditScreen_MenuItem_Colors, "", "");
            if (menu_picture->shape == Deck_ShapeKind_Rect || menu_picture->shape == Deck_ShapeKind_Oval) {
               _EditScreen_MenuAddValue(_EditScreen_MenuItem_ShapeChange, EditScreen_ShapeChange_Outline, "Outline only", "");
               items[count - 1].keys = menu_picture->shape_outline ? Str8Lit("on") : Str8Lit("off");
            } else {
               _EditScreen_MenuAddValue(_EditScreen_MenuItem_ShapeChange, EditScreen_ShapeChange_Turn, "Turn", "");
               items[count - 1].keys = Deck_ShapeWayName(menu_picture->shape_way);
            }
         } else {
            _EditScreen_MenuAdd(_EditScreen_MenuItem_ReplacePicture, "Replace with another...", "");
         }
         if (!menu_picture->is_shape && !menu_picture->is_sound) {
            // Turned and cropped (a picture's @rotate and @crop), with how far
            // it is turned now beside it. Only a still picture turns: a
            // video's or a gif's frames are drawn as they come (deck's
            // Deck_PictureTurns).
            if (!Video_NameIsVideo(path) && !Video_NameIsMovingPicture(path)) {
               U32 turns = Deck_PictureTurns(menu_picture);
               _EditScreen_MenuAddValue(_EditScreen_MenuItem_Rotate, 1, "Rotate right", "");
               items[count - 1].keys = PushStr8F(UI_BuildArena(), "now %u", turns * 90);
               _EditScreen_MenuAddValue(_EditScreen_MenuItem_Rotate, 3, "Rotate left", "");
            }
            _EditScreen_MenuAddValue(_EditScreen_MenuItem_Flip, 4, "Flip left to right", "");
            items[count - 1].keys = (menu_picture->has_flip && menu_picture->flip_x) ? Str8Lit("on") : Str8Lit("off");
            _EditScreen_MenuAddValue(_EditScreen_MenuItem_Flip, 8, "Flip top to bottom", "");
            items[count - 1].keys = (menu_picture->has_flip && menu_picture->flip_y) ? Str8Lit("on") : Str8Lit("off");
            _EditScreen_MenuAdd(_EditScreen_MenuItem_Crop, "Crop...", "");
            if (menu_picture->has_crop) {
               _EditScreen_MenuAdd(_EditScreen_MenuItem_RemoveCrop, "Remove crop", "");
            }
            if (!g_edit_screen_view.is_board) {
               _EditScreen_MenuAddValue(_EditScreen_MenuItem_Background, 1, "Set as background", "");
            }
         }
         if (Video_NameIsVideo(path) && !Video_NameIsMovingPicture(path)) {
            items[count].keys = menu_slide->video_loop ? Str8Lit("on") : Str8Lit("off");
            items[count].value = EditScreen_VideoWord_Loop;
            items[count].kind = _EditScreen_MenuItem_VideoWord;
            // The slide's @video line: for its sounds as well.
            items[count].name = menu_picture->is_sound ? Str8Lit("Sound: play again at its end") : Str8Lit("Video: play again at its end");
            count += 1;
            items[count].keys = menu_slide->video_mute ? Str8Lit("on") : Str8Lit("off");
            items[count].value = EditScreen_VideoWord_Mute;
            items[count].kind = _EditScreen_MenuItem_VideoWord;
            items[count].name = menu_picture->is_sound ? Str8Lit("Sound: silent") : Str8Lit("Video: no sound");
            count += 1;
            items[count].keys = menu_slide->video_manual ? Str8Lit("on") : Str8Lit("off");
            items[count].value = EditScreen_VideoWord_Manual;
            items[count].kind = _EditScreen_MenuItem_VideoWord;
            items[count].name = menu_picture->is_sound ? Str8Lit("Sound: wait to be started") : Str8Lit("Video: wait to be started");
            count += 1;
         }
      }
      _EditScreen_MenuAdd(_EditScreen_MenuItem_Separator, "", "");
      _EditScreen_MenuAdd(_EditScreen_MenuItem_PutBack, "Put back where the layout has it", "");
   } else {
      // On a small slide, only the slide itself: the slide showing is that
      // one, EditScreen_GoToSlide having run first.
      if (!g_edit_screen_view.menu_on_thumb) {
         if (g_edit_screen_view.clip_count != 0) {
            _EditScreen_MenuAdd(_EditScreen_MenuItem_Paste, "Paste", "Ctrl+V");
         }
         _EditScreen_MenuAdd(_EditScreen_MenuItem_AddPicture, "Add a picture, video or sound...", "");
         _EditScreen_MenuAddValue(_EditScreen_MenuItem_AddShape, Deck_ShapeKind_Rect, "Add a rectangle", "");
         _EditScreen_MenuAddValue(_EditScreen_MenuItem_AddShape, Deck_ShapeKind_Oval, "Add an oval", "");
         _EditScreen_MenuAddValue(_EditScreen_MenuItem_AddShape, Deck_ShapeKind_Line, "Add a line", "");
         _EditScreen_MenuAddValue(_EditScreen_MenuItem_AddShape, Deck_ShapeKind_Arrow, "Add an arrow", "");
         // A background has no box of its own to right-click: it is taken
         // off from here.
         if (!g_edit_screen_view.is_board && app_state->slide_idx < app_state->deck->slide_count &&
             Deck_BackgroundOf(&app_state->deck->slides[app_state->slide_idx]) != max_U64) {
            _EditScreen_MenuAddValue(_EditScreen_MenuItem_Background, 0, "Remove background", "");
         }
         if (!g_edit_screen_view.is_board && app_state->slide_idx < app_state->deck->slide_count) {
            _EditScreen_MenuAdd(_EditScreen_MenuItem_StepBullets, "Bullets one press at a time", "");
            items[count - 1].keys = app_state->deck->slides[app_state->slide_idx].step_bullets ? Str8Lit("on") : Str8Lit("off");
         }
         if (g_edit_screen_view.is_board) {
            _EditScreen_MenuAdd(_EditScreen_MenuItem_PickAll, "Select everything on the board", "");
            _EditScreen_MenuAdd(_EditScreen_MenuItem_BoardHome, "Back to the page, at its size", "");
         } else {
            _EditScreen_MenuAdd(_EditScreen_MenuItem_PickAll, "Select everything on the slide", "");
         }
         _EditScreen_MenuAdd(_EditScreen_MenuItem_Separator, "", "");
      }
      // The slide itself.
      _EditScreen_MenuAdd(_EditScreen_MenuItem_NewSlide, "New slide after this one", "");
      _EditScreen_MenuAddValue(_EditScreen_MenuItem_SlideChange, EditScreen_SlideChange_Duplicate, "Duplicate slide", "");
      _EditScreen_MenuAddValue(_EditScreen_MenuItem_SlideChange, EditScreen_SlideChange_Delete, "Delete slide", "");
      if (layout->is_board) {
         _EditScreen_MenuAddValue(_EditScreen_MenuItem_SlideChange, EditScreen_SlideChange_Board, "Make this board a slide", "---");
      } else {
         _EditScreen_MenuAddValue(_EditScreen_MenuItem_SlideChange, EditScreen_SlideChange_Board, "Make this slide a board", "@canvas");
         // Its layout: each by its name, as written after @layout, and
         // "now" beside the one it has.
         _EditScreen_MenuAdd(_EditScreen_MenuItem_Separator, "", "");
         Deck_Layout now = (app_state->slide_idx < app_state->deck->slide_count) ? app_state->deck->slides[app_state->slide_idx].layout
                                                                                 : Deck_Layout_COUNT;
         for (U64 k = 0; k < Deck_Layout_COUNT; k += 1) {
            items[count].kind = _EditScreen_MenuItem_Layout;
            items[count].value = k;
            // Said by what it does: its name in the text (@layout) is by
            // where the picture goes, which reads as being about a picture.
            items[count].name = ((Deck_Layout)k == Deck_Layout_PictureRight)    ? Str8Lit("Slide layout: words left, picture right")
                                : ((Deck_Layout)k == Deck_Layout_PictureLeft)   ? Str8Lit("Slide layout: picture left, words right")
                                : ((Deck_Layout)k == Deck_Layout_PictureBehind) ? Str8Lit("Slide layout: picture behind the words")
                                : ((Deck_Layout)k == Deck_Layout_Center)        ? Str8Lit("Slide layout: everything centred")
                                                                                : Deck_LayoutName((Deck_Layout)k);
            items[count].keys = ((Deck_Layout)k == now) ? Str8Lit("now") : Str8Lit("");
            count += 1;
         }
      }
   }
#undef _EditScreen_MenuAdd
#undef _EditScreen_MenuAddArrange
#undef _EditScreen_MenuAddValue

   //- bgz: how large it is, and where: all of it in the preview
   FNT_Tag font = app_state->fonts.regular;
   F32     px = layout->ui_px;
   F32     line_h = Text_LineHeight(font, px);
   F32     row_h = (F32)(S32)(line_h * 1.5f);
   F32     sep_h = (F32)(S32)(row_h * 0.4f);
   F32     pad = (F32)(S32)(12.0f * ui);
   F32     name_w = 0;
   F32     keys_w = 0;
   F32     height = pad;
   for (U64 i = 0; i < count; i += 1) {
      name_w = Max(name_w, Text_Width(font, px, items[i].name));
      keys_w = Max(keys_w, Text_Width(font, px, items[i].keys));
      height += (items[i].kind == _EditScreen_MenuItem_Separator) ? sep_h : row_h;
   }
   // The icons' column, as wide whether a line has one or not.
   F32     icon_w = (F32)(S32)(px * 1.7f);
   F32     width = (F32)(S32)(pad + icon_w + name_w + pad * 2.0f + keys_w + pad);

   // The rows of things to click: a square a colour, and a gap; a word a
   // side. The menu is as wide as the widest of them, too.
   F32     swatch = (F32)(S32)(row_h * 0.62f);
   F32     swatch_gap = (F32)(S32)(6.0f * ui);
   F32     word_gap = (F32)(S32)(4.0f * ui);
   F32     word_pad = (F32)(S32)(8.0f * ui) * 2.0f;
   String8 usual_name = Str8Lit("Usual");
   String8 color_label = Str8Lit("Colour");
   String8 align_label = Str8Lit("Side");
   F32     label_w = (F32)(S32)(icon_w + Max(Text_Width(font, px, color_label), Text_Width(font, px, align_label)) + pad);
   F32     colors_w = label_w + (F32)DECK_NAMED_COLOR_COUNT * (swatch + swatch_gap) + Text_Width(font, px, usual_name) + word_pad;
   F32     aligns_w = label_w;
   for (U64 i = 0; i < ArrayCount(_edit_screen_menu_align_names); i += 1) {
      aligns_w += (F32)(S32)(Text_Width(font, px, _edit_screen_menu_align_names[i]) + word_pad) + word_gap;
   }
   for (U64 i = 0; i < count; i += 1) {
      if (items[i].kind == _EditScreen_MenuItem_Colors) {
         width = Max(width, (F32)(S32)(pad + colors_w + pad));
      } else if (items[i].kind == _EditScreen_MenuItem_Aligns) {
         width = Max(width, (F32)(S32)(pad + aligns_w + pad));
      }
   }

   // What the words the menu is about have now: the lines selected, or the
   // piece it was opened on.
   Deck_Look* piece_look = 0;
   if (!has_text && g_edit_screen_view.menu_has_piece && g_edit_screen_view.menu_kind != Deck_PlaceKind_Picture &&
       app_state->slide_idx < app_state->deck->slide_count) {
      piece_look = TextStyle_Of(&app_state->deck->slides[app_state->slide_idx], g_edit_screen_view.menu_kind, g_edit_screen_view.menu_idx);
   }
   // Or the shape it was opened on: the row of colours is its colour.
   Deck_Picture* menu_shape = 0;
   if (!has_text && g_edit_screen_view.menu_has_piece && g_edit_screen_view.menu_kind == Deck_PlaceKind_Picture &&
       app_state->slide_idx < app_state->deck->slide_count &&
       g_edit_screen_view.menu_idx < app_state->deck->slides[app_state->slide_idx].picture_count &&
       app_state->deck->slides[app_state->slide_idx].pictures[g_edit_screen_view.menu_idx].is_shape) {
      menu_shape = &app_state->deck->slides[app_state->slide_idx].pictures[g_edit_screen_view.menu_idx];
   }

   Rng2F32 within = layout->preview;
   F32     x = Clamp(within.min.x, g_edit_screen_view.menu_pos.x, Max(within.max.x - width, within.min.x));
   F32     y = Clamp(within.min.y, g_edit_screen_view.menu_pos.y, Max(within.max.y - height, within.min.y));
   x = (F32)(S32)x;
   y = (F32)(S32)y;
   Rng2F32 menu = R2F32P(x, y, x + width, y + height);

   Vec4F32 name_color = V4F32(0.93f, 0.93f, 0.93f, 1.0f);
   Vec4F32 keys_color = V4F32(0.60f, 0.62f, 0.66f, 1.0f);
   Vec4F32 icon_color = V4F32(0.93f, 0.93f, 0.93f, 0.75f);

   //- bgz: the lines, each over its wash when the mouse is on it
   B32 closes = 0;
   F32 row_y = y + (F32)(S32)(pad * 0.5f);
   for (U64 i = 0; i < count; i += 1) {
      _EditScreen_MenuItem* item = &items[i];
      if (item->kind == _EditScreen_MenuItem_Separator) {
         F32 line_y = (F32)(S32)(row_y + sep_h * 0.5f);
         UI_SetNextBackgroundColor(V4F32(1, 1, 1, 0.14f));
         UIBuild_RectBox(UI_BoxFlag_DrawBackground, R2F32P(x + pad * 0.5f, line_y, x + width - pad * 0.5f, line_y + 1.0f),
                         "###edit menu sep %llu", (unsigned long long)i);
         row_y += sep_h;
         continue;
      }
      Rng2F32   row = R2F32P(x, row_y, x + width, row_y + row_h);
      F32       text_y = (F32)(S32)(row_y + (row_h - line_h) * 0.5f);

      //- bgz: a row of things to click: the colours, or the sides
      if (item->kind == _EditScreen_MenuItem_Colors || item->kind == _EditScreen_MenuItem_Aligns) {
         B32 is_colors = (item->kind == _EditScreen_MenuItem_Colors);
         S64 picked_value = -1;
         F32 at_x = x + pad + label_w;
         F32 word_w = 0;
         _EditScreen_BuildMenuIcon(item->icon, px, x + pad, text_y, icon_color, i);
         UIBuild_Words(font, px, V2F32(x + pad + icon_w, text_y), keys_color, is_colors ? color_label : align_label, "###edit menu label %llu",
                       (unsigned long long)i);
         if (is_colors) {
            for (U64 k = 0; k < DECK_NAMED_COLOR_COUNT; k += 1) {
               Vec4F32 color = Deck_NamedColorFromIdx(k).color;
               B32     is_now = has_text     ? TextStyle_ColorIsNow(app_state, k)
                                : menu_shape ? (menu_shape->shape_has_color && menu_shape->shape_color.x == color.x &&
                                                menu_shape->shape_color.y == color.y && menu_shape->shape_color.z == color.z)
                                             : (piece_look != 0 && piece_look->has_color && piece_look->color.x == color.x &&
                                                piece_look->color.y == color.y && piece_look->color.z == color.z);
               F32     top = (F32)(S32)(row_y + (row_h - swatch) * 0.5f);
               Rng2F32 rect = R2F32P(at_x, top, at_x + swatch, top + swatch);
               UI_SetNextBackgroundColor(color);
               UI_Signal square = UI_SignalFromBox(UIBuild_RectBox(UI_BoxFlag_DrawBackground | UI_BoxFlag_MouseClickable, rect,
                                                                   "###edit menu color %llu", (unsigned long long)k));
               // An edge always, faint: white and black are near the menu's
               // ground.
               UIBuild_Edge(Pad2F32(rect, 2.0f), 1.0f,
                            is_now ? V4F32(1, 1, 1, 1) : UI_Hovering(square) ? V4F32(1, 1, 1, 0.75f) : V4F32(1, 1, 1, 0.22f),
                            "###edit menu color edge %llu", (unsigned long long)k);
               if (square.f & UI_SignalFlag_LeftPressed) {
                  picked_value = (S64)k;
               }
               at_x += swatch + swatch_gap;
            }
            B32 is_usual = has_text     ? TextStyle_ColorIsNow(app_state, DECK_NAMED_COLOR_COUNT)
                           : menu_shape ? !menu_shape->shape_has_color
                                        : (piece_look != 0 && !piece_look->has_color);
            if (_EditScreen_BuildMenuWord(font, px, at_x, row_y, row_h, ui, usual_name, is_usual, i, 0, &word_w)) {
               picked_value = DECK_NAMED_COLOR_COUNT;
            }
         } else {
            for (U64 k = 0; k < ArrayCount(_edit_screen_menu_aligns); k += 1) {
               U64 align = _edit_screen_menu_aligns[k];
               B32 is_now = has_text ? TextStyle_AlignIsNow(app_state, align)
                                     : (piece_look != 0 &&
                                        ((align >= Deck_Align_COUNT) ? !piece_look->has_align
                                                                     : (piece_look->has_align && (U64)piece_look->align == align)));
               if (_EditScreen_BuildMenuWord(font, px, at_x, row_y, row_h, ui, _edit_screen_menu_align_names[k], is_now, i, k, &word_w)) {
                  picked_value = (S64)align;
               }
               at_x += word_w + word_gap;
            }
         }
         if (picked_value >= 0 && is_colors && menu_shape != 0) {
            EditScreen_ChangeShapeOpParams* change = StateOp_EditScreen_ChangeShape(ops);
            change->idx = g_edit_screen_view.menu_idx;
            change->change = EditScreen_ShapeChange_Color;
            change->named_idx = (U64)picked_value;
            closes = 1;
         } else if (picked_value >= 0 && is_colors) {
            TextStyle_SetColorOpParams* set = StateOp_TextStyle_SetColor(ops);
            set->named_idx = (U64)picked_value;
            set->has_piece = !has_text;
            set->kind = g_edit_screen_view.menu_kind;
            set->idx = g_edit_screen_view.menu_idx;
            set->with_picked = !has_text;
            closes = 1;
         } else if (picked_value >= 0) {
            TextStyle_SetAlignOpParams* set = StateOp_TextStyle_SetAlign(ops);
            set->align = (U64)picked_value;
            set->has_piece = !has_text;
            set->kind = g_edit_screen_view.menu_kind;
            set->idx = g_edit_screen_view.menu_idx;
            set->with_picked = !has_text;
            closes = 1;
         }
         row_y += row_h;
         continue;
      }

      UI_Signal signal = UI_SignalFromBox(UIBuild_RectBox(UI_BoxFlag_MouseClickable, row, "###edit menu row %llu", (unsigned long long)i));
      _EditScreen_BuildMenuIcon(item->icon, px, x + pad, text_y, icon_color, i);
      UIBuild_Words(font, px, V2F32(x + pad + icon_w, text_y), name_color, item->name, "###edit menu name %llu", (unsigned long long)i);
      if (item->keys.size != 0) {
         UIBuild_Words(font, px, V2F32(x + width - pad - Text_Width(font, px, item->keys), text_y), keys_color, item->keys,
                       "###edit menu keys %llu", (unsigned long long)i);
      }
      if (UI_Hovering(signal)) {
         UI_SetNextBackgroundColor(V4F32(0.30f, 0.50f, 0.95f, 0.55f));
         UIBuild_RectBox(UI_BoxFlag_DrawBackground, row, "###edit menu hot");
      }
      if (signal.f & UI_SignalFlag_LeftPressed) {
         closes = 1;
         switch (item->kind) {
         case _EditScreen_MenuItem_Copy: StateOp_EditScreen_CopyPieces(ops)->is_cut = 0; break;
         case _EditScreen_MenuItem_Cut: StateOp_EditScreen_CopyPieces(ops)->is_cut = 1; break;
         case _EditScreen_MenuItem_Paste: StateOp_EditScreen_PastePieces(ops); break;
         case _EditScreen_MenuItem_Duplicate: StateOp_EditScreen_DuplicatePieces(ops); break;
         case _EditScreen_MenuItem_Delete: StateOp_EditScreen_DeletePiece(ops); break;
         case _EditScreen_MenuItem_Front: StateOp_EditScreen_OrderPieces(ops)->to_back = 0; break;
         case _EditScreen_MenuItem_Back: StateOp_EditScreen_OrderPieces(ops)->to_back = 1; break;
         case _EditScreen_MenuItem_Arrange: StateOp_Place_Arrange(ops)->kind = item->arrange; break;
         case _EditScreen_MenuItem_WordsClip: StateOp_EditScreen_ClipWords(ops)->clip = (EditScreen_WordsClip)item->value; break;
         case _EditScreen_MenuItem_LineKind: StateOp_EditScreen_SetLineKind(ops)->kind = (EditScreen_LineKind)item->value; break;
         case _EditScreen_MenuItem_AddPicture: {
            // bgz's shell: the system's window, which does not return until
            // it is answered. It lists every file: a picture, a video or a
            // sound is what can be taken. Put as one dropped on the window
            // is - into the deck's folder too - with its top left where the
            // menu was opened. A sound's box is low: a line of its name and
            // its controls.
            Temp    pick_scratch = ScratchBegin(0, 0);
            String8 folder = (app_state->deck != 0) ? FR_WholePath(pick_scratch.arena, app_state->deck->folder) : Str8Zero();
            String8 picked_file = ShPickFile(ops->arena, Str8Lit("Add a picture, video or sound"), folder, Str8Zero());
            if (picked_file.size != 0 && (Image_NameIsImage(picked_file) || Video_NameIsVideo(picked_file))) {
               EditScreen_DropPictureOpParams* drop = StateOp_EditScreen_DropPicture(ops);
               Vec2F32                   page_dim = Dim2F32(g_edit_screen_view.page);
               F32                       place_w = Video_NameIsSound(picked_file) ? 0.32f : _EDIT_SCREEN_MENU_PICTURE_W;
               F32                       place_h = Video_NameIsSound(picked_file) ? 0.12f : _EDIT_SCREEN_MENU_PICTURE_H;
               drop->path = picked_file;
               if (page_dim.x > 0 && page_dim.y > 0) {
                  F32 place_x = (g_edit_screen_view.menu_pos.x - g_edit_screen_view.page.min.x) / page_dim.x;
                  F32 place_y = (g_edit_screen_view.menu_pos.y - g_edit_screen_view.page.min.y) / page_dim.y;
                  if (!g_edit_screen_view.is_board) {
                     // All of it on the page.
                     place_x = Clamp(0.0f, place_x, 1.0f - place_w);
                     place_y = Clamp(0.0f, place_y, 1.0f - place_h);
                  }
                  drop->has_place = 1;
                  drop->place = R2F32P(place_x, place_y, place_x + place_w, place_y + place_h);
               }
            } else if (picked_file.size != 0) {
               StateOp_App_Notice(ops)->notice = Str8Lit("That file is not a picture, video or sound the program can play");
            }
            ScratchEnd(pick_scratch);
         } break;
         case _EditScreen_MenuItem_ReplacePicture: {
            Temp    pick_scratch = ScratchBegin(0, 0);
            String8 folder = (app_state->deck != 0) ? FR_WholePath(pick_scratch.arena, app_state->deck->folder) : Str8Zero();
            String8 picked_file = ShPickFile(ops->arena, Str8Lit("Replace with a picture, video or sound"), folder, Str8Zero());
            if (picked_file.size != 0 && (Image_NameIsImage(picked_file) || Video_NameIsVideo(picked_file))) {
               EditScreen_ReplacePictureOpParams* replace = StateOp_EditScreen_ReplacePicture(ops);
               replace->idx = g_edit_screen_view.menu_idx;
               replace->path = picked_file;
            } else if (picked_file.size != 0) {
               StateOp_App_Notice(ops)->notice = Str8Lit("That file is not a picture, video or sound the program can play");
            }
            ScratchEnd(pick_scratch);
         } break;
         case _EditScreen_MenuItem_Opacity: {
            // The slider, where the menu was: the screen's own, with no op.
            g_edit_screen_view.opacity_open = 1;
            g_edit_screen_view.opacity_pos = V2F32(x, y);
            g_edit_screen_view.opacity_kind = g_edit_screen_view.menu_kind;
            g_edit_screen_view.opacity_idx = g_edit_screen_view.menu_idx;
            g_edit_screen_view.opacity_held = 0;
         } break;
         case _EditScreen_MenuItem_Animate: {
            g_edit_screen_view.anims_open = 1;
            g_edit_screen_view.anims_has_sel = 1;
            g_edit_screen_view.anims_sel_kind = g_edit_screen_view.menu_kind;
            g_edit_screen_view.anims_sel_idx = g_edit_screen_view.menu_idx;
            g_edit_screen_view.anims_sel_nth = 0;
         } break;
         case _EditScreen_MenuItem_VideoWord: {
            // Left open: what it is now is beside it.
            StateOp_EditScreen_ToggleVideo(ops)->word = (EditScreen_VideoWord)item->value;
            closes = 0;
         } break;
         case _EditScreen_MenuItem_NewSlide: StateOp_EditScreen_AddSlide(ops); break;
         case _EditScreen_MenuItem_SlideChange: StateOp_EditScreen_ChangeSlide(ops)->change = (EditScreen_SlideChange)item->value; break;
         case _EditScreen_MenuItem_Layout: StateOp_EditScreen_SetLayout(ops)->layout = (Deck_Layout)item->value; break;
         case _EditScreen_MenuItem_Bold: StateOp_EditScreen_Wrap(ops)->is_code = 0; break;
         case _EditScreen_MenuItem_Code: StateOp_EditScreen_Wrap(ops)->is_code = 1; break;
         case _EditScreen_MenuItem_Link: StateOp_EditScreen_MakeLink(ops); break;
         case _EditScreen_MenuItem_Background: {
            EditScreen_SetBackgroundOpParams* set = StateOp_EditScreen_SetBackground(ops);
            set->removes = (item->value == 0);
            set->idx = g_edit_screen_view.menu_idx;
         } break;
         case _EditScreen_MenuItem_Step: {
            // Left open: the press it is on now is beside it.
            EditScreen_SetStepOpParams* set = StateOp_EditScreen_SetStep(ops);
            set->kind = g_edit_screen_view.menu_kind;
            set->idx = g_edit_screen_view.menu_idx;
            set->step = (U32)item->value;
            closes = 0;
         } break;
         case _EditScreen_MenuItem_StepBullets: {
            StateOp_EditScreen_ToggleStepBullets(ops);
            closes = 0;
         } break;
         case _EditScreen_MenuItem_Rotate:
         case _EditScreen_MenuItem_Flip:
         case _EditScreen_MenuItem_Crop:
         case _EditScreen_MenuItem_RemoveCrop: {
            Deck_Slide*   menu_slide = &app_state->deck->slides[app_state->slide_idx];
            U64           idx = g_edit_screen_view.menu_idx;
            Rng2F32       drawn = {0};
            if (idx >= menu_slide->picture_count || !_EditScreen_PictureDrawn(idx, &drawn)) {
               break;
            }
            Deck_Picture* picture = &menu_slide->pictures[idx];
            U32           code = _EditScreen_TurnCode(picture);
            U32           turns = code & 3;
            // The part it shows now, as it is shown.
            Rng2F32 keep = picture->has_crop ? _EditScreen_RectThroughTurns(picture->crop, code, 0) : R2F32P(0, 0, 1, 1);
            if (item->kind == _EditScreen_MenuItem_Flip) {
               // Its shape and place are as they were.
               EditScreen_SetFlipOpParams* set = StateOp_EditScreen_SetFlip(ops);
               set->idx = idx;
               set->flip_x = !!(code & 4) ^ !!(item->value & 4);
               set->flip_y = !!(code & 8) ^ !!(item->value & 8);
            } else if (item->kind == _EditScreen_MenuItem_Rotate) {
               // Placed, it is as large as it was, the other way round,
               // about its middle. Mirrored one way, the turns that look
               // right are the turns back: the mirror is after them.
               U32 step = (U32)item->value;
               if (!!(code & 4) != !!(code & 8)) {
                  step = (4 - step) & 3;
               }
               EditScreen_SetTurnsOpParams* set = StateOp_EditScreen_SetTurns(ops);
               set->idx = idx;
               set->turns = (turns + step) & 3;
               if (picture->place.is_set) {
                  Vec2F32 middle = V2F32((drawn.min.x + drawn.max.x) * 0.5f, (drawn.min.y + drawn.max.y) * 0.5f);
                  Vec2F32 half = V2F32(Dim2F32(drawn).y * 0.5f, Dim2F32(drawn).x * 0.5f);
                  set->has_place = 1;
                  set->place = _EditScreen_PageParts(R2F32P(middle.x - half.x, middle.y - half.y, middle.x + half.x, middle.y + half.y));
               }
            } else if (item->kind == _EditScreen_MenuItem_RemoveCrop) {
               // Placed, all of it, with the part it showed where it was.
               EditScreen_SetCropOpParams* set = StateOp_EditScreen_SetCrop(ops);
               set->idx = idx;
               set->has_crop = 0;
               if (picture->place.is_set) {
                  set->has_place = 1;
                  set->place = _EditScreen_PageParts(_EditScreen_WholeFromKept(drawn, keep));
               }
            } else {
               // The screen's own, with no op, until it is done.
               g_edit_screen_view.crop_open = 1;
               g_edit_screen_view.crop_idx = idx;
               g_edit_screen_view.crop_slide_idx = app_state->slide_idx;
               g_edit_screen_view.crop_edit_count = app_state->editor->edit_count;
               g_edit_screen_view.crop_full = _EditScreen_PageParts(_EditScreen_WholeFromKept(drawn, keep));
               g_edit_screen_view.crop_keep = keep;
               g_edit_screen_view.crop_held = 0;
            }
         } break;
         case _EditScreen_MenuItem_Larger:
         case _EditScreen_MenuItem_Smaller:
         case _EditScreen_MenuItem_UsualSize: {
            S32 direction = (item->kind == _EditScreen_MenuItem_Larger) ? 1 : (item->kind == _EditScreen_MenuItem_Smaller) ? -1 : 0;
            if (has_text) {
               // The lines selected (text_style\text_style.c).
               StateOp_TextStyle_StepSize(ops)->direction = direction;
            }
            // The words of all picked.
            for (U64 k = 0; k < picked && !has_text; k += 1) {
               if (g_edit_screen_view.picked_kinds[k] != Deck_PlaceKind_Picture) {
                  TextStyle_StepSizeOpParams* step = StateOp_TextStyle_StepSize(ops);
                  step->direction = direction;
                  step->has_piece = 1;
                  step->kind = g_edit_screen_view.picked_kinds[k];
                  step->idx = g_edit_screen_view.picked_idxs[k];
                  step->with_picked = 1;
                  break;
               }
            }
            // Larger and smaller: left open, to be clicked again.
            closes = (direction == 0);
         } break;
         case _EditScreen_MenuItem_PutBack: {
            Place_RemoveLineOpParams* remove = StateOp_Place_RemoveLine(ops);
            remove->kind = g_edit_screen_view.menu_kind;
            remove->idx = g_edit_screen_view.menu_idx;
         } break;
         case _EditScreen_MenuItem_PickAll: {
            // A board's are past the page too, and past the window.
            StateOp_EditScreen_PickRect(ops)->rect = g_edit_screen_view.is_board ? R2F32P(-1.0e9f, -1.0e9f, 1.0e9f, 1.0e9f) : g_edit_screen_view.page;
         } break;
         case _EditScreen_MenuItem_Lift: StateOp_EditScreen_LiftPieces(ops); break;
         case _EditScreen_MenuItem_BoardHome: {
            // The screen's own, with no op: back over the page, at its size.
            g_edit_screen_view.board_zoom = 0;
         } break;
         case _EditScreen_MenuItem_AddShape: {
            // Its top left where the menu was opened: a line or an arrow
            // flat, the others square on the page.
            Vec2F32 page_dim = Dim2F32(g_edit_screen_view.page);
            if (page_dim.x > 0 && page_dim.y > 0) {
               B32 is_line = (item->value == Deck_ShapeKind_Line || item->value == Deck_ShapeKind_Arrow);
               F32 w = 0.25f;
               F32 h = is_line ? DECK_PLACE_MIN : w * page_dim.x / page_dim.y;
               F32 x = (g_edit_screen_view.menu_pos.x - g_edit_screen_view.page.min.x) / page_dim.x;
               F32 y = (g_edit_screen_view.menu_pos.y - g_edit_screen_view.page.min.y) / page_dim.y;
               if (!g_edit_screen_view.is_board) {
                  x = Clamp(0.0f, x, 1.0f - w);
                  y = Clamp(0.0f, y, 1.0f - h);
               }
               EditScreen_AddShapeOpParams* add = StateOp_EditScreen_AddShape(ops);
               add->kind = (Deck_ShapeKind)item->value;
               add->place = R2F32P(x, y, x + w, y + h);
            }
         } break;
         case _EditScreen_MenuItem_ShapeChange: {
            EditScreen_ChangeShapeOpParams* change = StateOp_EditScreen_ChangeShape(ops);
            change->idx = g_edit_screen_view.menu_idx;
            change->change = (EditScreen_ShapeChange)item->value;
            // Left open: what it is now is beside it.
            closes = 0;
         } break;
         default: break;
         }
      }
      row_y += row_h;
   }

   //- bgz: its edge and its ground, under its lines
   UIBuild_Edge(menu, 1.0f, V4F32(1, 1, 1, 0.22f), "###edit menu edge");
   UI_SetNextBackgroundColor(V4F32(0.13f, 0.14f, 0.17f, 1.0f));
   UI_Signal ground = UI_SignalFromBox(UIBuild_RectBox(UI_BoxFlag_DrawBackground | UI_BoxFlag_MouseClickable, menu, "###edit menu ground"));
   UnusedVariable(ground); // a click between its lines does nothing

   //- bgz: anywhere else: a click closes it, and is not a click on what is
   // there
   UI_Signal away = UI_SignalFromBox(UIBuild_RectBox(UI_BoxFlag_MouseClickable, R2F32P(0, 0, 100000.0f, 100000.0f), "###edit menu away"));
   if (away.f & (UI_SignalFlag_LeftPressed | UI_SignalFlag_RightPressed)) {
      closes = 1;
   }
   if (closes) {
      g_edit_screen_view.menu_open = 0;
   }
}

////////////////////////////////
//~ bgz: the notes strip
//
// Under the slide, over the small slides: the slide's @note lines, one to a
// row, read from the text as it is - so what is typed shows at once. A
// click on one puts the cursor at its end, and what is typed goes on it,
// with a caret here; "+ Add" starts a new one. A note longer than the row
// shows the part the cursor is in. The notes are the presenter's (deck.h):
// not on the slide.

PRIVATE void
_EditScreen_BuildNotes(const App_State* app_state, _EditScreen_Layout* layout, B32 interactive) {
   Editor_Editor* editor = app_state->editor;
   Deck_Deck*     deck = app_state->deck;
   Rng2F32        strip = layout->notes;
   if (editor == 0 || deck == 0 || Dim2F32(strip).x <= 0 || Dim2F32(strip).y <= 0 || app_state->slide_idx >= deck->slide_count ||
       app_state->parsed_edit_count != editor->edit_count) {
      return;
   }
   StateOp_List* ops = app_state->op_list;
   F32           ui = layout->ui;
   FNT_Tag       font = app_state->fonts.regular;
   F32           px = layout->ui_px;
   F32           line_h = Text_LineHeight(font, px);
   F32           pad = (F32)(S32)(8.0f * ui);
   Vec4F32       dim_color = V4F32(0.60f, 0.62f, 0.66f, 1.0f);
   Vec4F32       text_color = V4F32(0.90f, 0.91f, 0.93f, 1.0f);

   //- bgz: its label, and "+ Add" under it
   String8 label = Str8Lit("Notes");
   String8 add_name = Str8Lit("+ Add");
   F32     label_w = (F32)(S32)(Max(Text_Width(font, px, label), Text_Width(font, px, add_name)) + pad * 2.0f);
   UIBuild_Words(font, px, V2F32(strip.min.x + pad, strip.min.y + pad), dim_color, label, "###edit notes label");
   Rng2F32   add_rect = R2F32P(strip.min.x, strip.min.y + pad + line_h, strip.min.x + label_w, Min(strip.min.y + pad + line_h * 2.2f, strip.max.y));
   UI_Signal add_signal = {0};
   if (interactive) {
      add_signal = UI_SignalFromBox(UIBuild_RectBox(UI_BoxFlag_MouseClickable, add_rect, "###edit notes add"));
      if (add_signal.f & UI_SignalFlag_LeftPressed) {
         StateOp_EditScreen_GoToNote(ops)->adds = 1;
      }
   }
   UIBuild_Words(font, px, V2F32(strip.min.x + pad, (F32)(S32)(add_rect.min.y + (Dim2F32(add_rect).y - line_h) * 0.5f)),
                 UI_Hovering(add_signal) ? text_color : V4F32(0.45f, 0.72f, 1.00f, 1.0f), add_name, "###edit notes add name");

   //- bgz: the slide's @note lines, from the text
   String8 text = Editor_Text(editor);
   U64     slide_start = Min(deck->slides[app_state->slide_idx].text_pos, text.size);
   U64     slide_end = (app_state->slide_idx + 1 < deck->slide_count) ? Min(deck->slides[app_state->slide_idx + 1].text_pos, text.size)
                                                                     : text.size;
   Rng1U64 notes[16];
   U64     note_count = 0;
   S64     cursor_note = -1;
   for (U64 pos = slide_start; pos < slide_end;) {
      U64 line_start = pos;
      while (pos < slide_end && text.str[pos] != '\n') pos += 1;
      U64 first = line_start;
      while (first < pos && (text.str[first] == ' ' || text.str[first] == '\t')) first += 1;
      if (pos - first >= 5 && Str8Match(Str8Substr(text, R1U64(first, first + 5)), Str8Lit("@note"), StringMatchFlag_CaseInsensitive) &&
          (first + 5 == pos || text.str[first + 5] == ' ') && note_count < ArrayCount(notes)) {
         U64 words = first + 5;
         if (words < pos && text.str[words] == ' ') {
            words += 1;
         }
         if (editor->cursor >= words && editor->cursor <= pos && editor->cursor == editor->mark) {
            cursor_note = (S64)note_count;
         }
         notes[note_count] = R1U64(words, pos);
         note_count += 1;
      }
      pos += 1;
   }

   //- bgz: as many rows as fit - with the cursor's among them
   F32 rows_x = strip.min.x + label_w + pad;
   F32 rows_w = strip.max.x - pad - rows_x;
   U64 rows = (U64)Max((Dim2F32(strip).y - pad) / line_h, 1.0f);
   U64 first_row = 0;
   if (cursor_note >= 0 && (U64)cursor_note >= rows) {
      first_row = (U64)cursor_note + 1 - rows;
   }
   if (note_count == 0 && rows_w > 0) {
      UIBuild_Words(font, px, V2F32(rows_x, strip.min.y + pad), dim_color,
                    Str8Lit("None on this slide. Notes are for whoever presents: N shows them while presenting."), "###edit notes none");
   }
   for (U64 row = 0; row < rows && first_row + row < note_count && rows_w > 0; row += 1) {
      U64     note_idx = first_row + row;
      Rng1U64 range = notes[note_idx];
      F32     y = (F32)(S32)(strip.min.y + pad * 0.5f + (F32)row * line_h);
      Rng2F32 row_rect = R2F32P(rows_x - pad * 0.5f, y, strip.max.x, y + line_h);
      UI_Signal signal = {0};
      if (interactive) {
         signal = UI_SignalFromBox(UIBuild_RectBox(UI_BoxFlag_MouseClickable, row_rect, "###edit note row %llu", (unsigned long long)note_idx));
         if (signal.f & UI_SignalFlag_LeftPressed) {
            EditScreen_GoToNoteOpParams* go = StateOp_EditScreen_GoToNote(ops);
            go->pos = range.max;
            go->edit_count = editor->edit_count;
         }
      }

      // The part of it that fits: from its start, or with the cursor in
      // it, from far enough on that the cursor shows.
      B32 has_cursor = ((S64)note_idx == cursor_note);
      U64 from = range.min;
      if (has_cursor) {
         while (from < editor->cursor && Text_Width(font, px, Str8Substr(text, R1U64(from, editor->cursor))) > rows_w * 0.92f) from += 1;
      }
      U64 to = range.max;
      while (to > from && Text_Width(font, px, Str8Substr(text, R1U64(from, to))) > rows_w) to -= 1;
      UIBuild_Words(font, px, V2F32(rows_x, y), text_color, Str8Substr(text, R1U64(from, to)), "###edit note %llu",
                    (unsigned long long)note_idx);
      if (has_cursor) {
         // Solid just after a key, then blinking, as the text's is.
         U64 since_input_us = NowTimeUS() - editor->last_input_us;
         if (since_input_us < 500000 || (since_input_us / 500000) % 2 == 0) {
            F32 caret_x = (F32)(S32)(rows_x + Text_Width(font, px, Str8Substr(text, R1U64(from, Min(editor->cursor, to)))));
            UI_SetNextBackgroundColor(V4F32(1, 1, 1, 0.95f));
            UIBuild_RectBox(UI_BoxFlag_DrawBackground, R2F32P(caret_x, y, caret_x + Max(2.0f * ui, 1.5f), y + line_h), "###edit note caret");
         }
      }
      if (UI_Hovering(signal) || has_cursor) {
         UI_SetNextBackgroundColor(V4F32(1, 1, 1, has_cursor ? 0.08f : 0.05f));
         UIBuild_RectBox(UI_BoxFlag_DrawBackground, row_rect, "###edit note wash %llu", (unsigned long long)note_idx);
      }
   }

   //- bgz: its ground, under all of it
   UI_SetNextBackgroundColor(V4F32(1, 1, 1, 0.04f));
   UIBuild_RectBox(UI_BoxFlag_DrawBackground, strip, "###edit notes ground");
}

////////////////////////////////
//~ bgz: crop mode
//
// What the menu's Crop... starts, for a picture: it is drawn whole, its
// @crop off (_EditScreen_PutCrop), with the part it shows now where it was, and
// what is cut off under a dark wash. Eight handles on the part to keep - its
// corners and the middles of its sides - trim it from that side, and a drag
// inside it moves it over the picture. Done, Return or a click anywhere
// else writes its @crop line and its @place line - the part kept where it
// is, at the size it is (EditScreen_SetCrop): one step to undo. Cancel or Esc
// leaves it as it was. The text changing, or another slide, ends it with
// nothing written.

// The handles, round from the top left, and the sides each moves: -1 the
// left or the top, 1 the right or the bottom.
PRIVATE S32 _edit_screen_crop_side_x[8] = {-1, 0, 1, 1, 1, 0, -1, -1};
PRIVATE S32 _edit_screen_crop_side_y[8] = {-1, -1, -1, 0, 1, 1, 1, 0};

PRIVATE void
_EditScreen_BuildCrop(const App_State* app_state, _EditScreen_Layout* layout, B32 interactive) {
   if (!g_edit_screen_view.crop_open) {
      return;
   }
   Editor_Editor* editor = app_state->editor;
   Deck_Deck*     deck = app_state->deck;
   if (!interactive || editor == 0 || editor->edit_count != g_edit_screen_view.crop_edit_count || app_state->slide_idx != g_edit_screen_view.crop_slide_idx ||
       g_edit_screen_view.crop_slide_idx >= deck->slide_count || g_edit_screen_view.crop_idx >= deck->slides[g_edit_screen_view.crop_slide_idx].picture_count) {
      g_edit_screen_view.crop_open = 0;
      g_edit_screen_view.crop_held = 0;
      return;
   }
   F32     ui = layout->ui;
   Rng2F32 page = g_edit_screen_view.page;
   Vec2F32 page_dim = Dim2F32(page);
   Rng2F32 full = g_edit_screen_view.crop_full;
   Rng2F32 full_px = R2F32P(page.min.x + full.min.x * page_dim.x, page.min.y + full.min.y * page_dim.y, page.min.x + full.max.x * page_dim.x,
                            page.min.y + full.max.y * page_dim.y);
   Vec2F32 full_dim = Dim2F32(full_px);
   if (full_dim.x <= 0 || full_dim.y <= 0) {
      return;
   }

   //- bgz: what the mouse holds, moved with it
   if (g_edit_screen_view.crop_held != 0) {
      if (!Core_WM_KeyIsDown(WM_Key_LeftMouseButton)) {
         g_edit_screen_view.crop_held = 0;
      } else {
         Vec2F32 mouse = UI_Mouse();
         F32     dx = (mouse.x - g_edit_screen_view.crop_held_mouse.x) / full_dim.x;
         F32     dy = (mouse.y - g_edit_screen_view.crop_held_mouse.y) / full_dim.y;
         Rng2F32 from = g_edit_screen_view.crop_held_keep;
         Rng2F32 keep = from;
         if (g_edit_screen_view.crop_held == 9) {
            // All of it, as far as the picture goes.
            dx = Clamp(-from.min.x, dx, 1.0f - from.max.x);
            dy = Clamp(-from.min.y, dy, 1.0f - from.max.y);
            keep = R2F32P(from.min.x + dx, from.min.y + dy, from.max.x + dx, from.max.y + dy);
         } else {
            S32 side_x = _edit_screen_crop_side_x[g_edit_screen_view.crop_held - 1];
            S32 side_y = _edit_screen_crop_side_y[g_edit_screen_view.crop_held - 1];
            if (side_x < 0) keep.min.x = Clamp(0.0f, from.min.x + dx, from.max.x - DECK_CROP_MIN);
            if (side_x > 0) keep.max.x = Clamp(from.min.x + DECK_CROP_MIN, from.max.x + dx, 1.0f);
            if (side_y < 0) keep.min.y = Clamp(0.0f, from.min.y + dy, from.max.y - DECK_CROP_MIN);
            if (side_y > 0) keep.max.y = Clamp(from.min.y + DECK_CROP_MIN, from.max.y + dy, 1.0f);
         }
         g_edit_screen_view.crop_keep = keep;
      }
   }
   Rng2F32 keep = g_edit_screen_view.crop_keep;
   Rng2F32 keep_px = R2F32P(full_px.min.x + keep.min.x * full_dim.x, full_px.min.y + keep.min.y * full_dim.y,
                            full_px.min.x + keep.max.x * full_dim.x, full_px.min.y + keep.max.y * full_dim.y);

   //- bgz: Done and Cancel, under the picture - or over its bottom, at the
   // preview's
   FNT_Tag font = app_state->fonts.regular;
   F32     px = layout->ui_px;
   F32     row_h = (F32)(S32)(Text_LineHeight(font, px) * 1.8f);
   F32     gap = (F32)(S32)(8.0f * ui);
   F32     row_y = (F32)(S32)Min(full_px.max.y + gap, layout->preview.max.y - row_h - gap);
   F32     row_x = (F32)(S32)Clamp(layout->preview.min.x + gap, full_px.min.x, Max(layout->preview.max.x - 220.0f * ui, layout->preview.min.x));
   F32     word_w = 0;
   B32     is_done = 0;
   B32     is_cancel = 0;
   is_done |= _EditScreen_BuildMenuWord(font, px, row_x, row_y, row_h, ui, Str8Lit("Done"), 1, 901, 0, &word_w);
   is_cancel |= _EditScreen_BuildMenuWord(font, px, row_x + word_w + gap, row_y, row_h, ui, Str8Lit("Cancel"), 0, 901, 1, &word_w);

   //- bgz: the handles, then the part kept, then its edge
   F32 handle = (F32)(S32)Max(9.0f * ui, 6.0f);
   F32 xs[3] = {keep_px.min.x, (keep_px.min.x + keep_px.max.x) * 0.5f, keep_px.max.x};
   F32 ys[3] = {keep_px.min.y, (keep_px.min.y + keep_px.max.y) * 0.5f, keep_px.max.y};
   for (U32 i = 0; i < 8; i += 1) {
      S32       side_x = _edit_screen_crop_side_x[i];
      S32       side_y = _edit_screen_crop_side_y[i];
      Vec2F32   at = V2F32(xs[side_x + 1], ys[side_y + 1]);
      Rng2F32   rect = R2F32P(at.x - handle * 0.5f, at.y - handle * 0.5f, at.x + handle * 0.5f, at.y + handle * 0.5f);
      UI_SetNextBackgroundColor(V4F32(1, 1, 1, 1));
      UI_Box*   box = UIBuild_RectBox(UI_BoxFlag_DrawBackground | UI_BoxFlag_MouseClickable, rect, "###edit crop handle %u", i);
      box->hover_cursor = (side_x == 0) ? WM_Cursor_UpDown : (side_y == 0) ? WM_Cursor_LeftRight
                          : (side_x == side_y)                              ? WM_Cursor_DownRight
                                                                            : WM_Cursor_UpRight;
      UIBuild_Edge(Pad2F32(rect, 1.0f), 1.0f, V4F32(0, 0, 0, 0.7f), "###edit crop handle edge %u", i);
      if (UI_SignalFromBox(box).f & UI_SignalFlag_LeftPressed) {
         g_edit_screen_view.crop_held = i + 1;
         g_edit_screen_view.crop_held_keep = keep;
         g_edit_screen_view.crop_held_mouse = UI_Mouse();
      }
   }
   UI_Box* kept_box = UIBuild_RectBox(UI_BoxFlag_MouseClickable, keep_px, "###edit crop kept");
   kept_box->hover_cursor = WM_Cursor_Pointer;
   if (UI_SignalFromBox(kept_box).f & UI_SignalFlag_LeftPressed) {
      g_edit_screen_view.crop_held = 9;
      g_edit_screen_view.crop_held_keep = keep;
      g_edit_screen_view.crop_held_mouse = UI_Mouse();
   }
   UIBuild_Edge(Pad2F32(keep_px, 1.0f), 2.0f, V4F32(1, 1, 1, 0.95f), "###edit crop edge");

   //- bgz: what is cut off, under a wash: the four sides around the part kept
   Rng2F32 washes[4] = {
       R2F32P(full_px.min.x, full_px.min.y, full_px.max.x, keep_px.min.y),
       R2F32P(full_px.min.x, keep_px.max.y, full_px.max.x, full_px.max.y),
       R2F32P(full_px.min.x, keep_px.min.y, keep_px.min.x, keep_px.max.y),
       R2F32P(keep_px.max.x, keep_px.min.y, full_px.max.x, keep_px.max.y),
   };
   for (U32 i = 0; i < ArrayCount(washes); i += 1) {
      if (washes[i].max.x > washes[i].min.x && washes[i].max.y > washes[i].min.y) {
         UI_SetNextBackgroundColor(V4F32(0.0f, 0.0f, 0.0f, 0.6f));
         UIBuild_RectBox(UI_BoxFlag_DrawBackground, washes[i], "###edit crop wash %u", i);
      }
   }
   UIBuild_Edge(full_px, 1.0f, V4F32(1, 1, 1, 0.35f), "###edit crop whole");

   //- bgz: anywhere else: a click is done, and is not a click on what is there
   UI_Signal away = UI_SignalFromBox(UIBuild_RectBox(UI_BoxFlag_MouseClickable, R2F32P(0, 0, 100000.0f, 100000.0f), "###edit crop away"));
   if (g_edit_screen_view.crop_held == 0 && (away.f & (UI_SignalFlag_LeftPressed | UI_SignalFlag_RightPressed))) {
      is_done = 1;
   }
   if (is_cancel) {
      g_edit_screen_view.crop_open = 0;
      g_edit_screen_view.crop_held = 0;
   } else if (is_done) {
      _EditScreen_CropDone(app_state);
   }
}

////////////////////////////////
//~ bgz: the opacity slider
//
// What the menu's Opacity opens, where the menu was, for the piece it was on:
//
//    Opacity  ======O------------  60%  Usual
//
// A press on the bar, and a drag along it, draw the piece at that much
// (_EditScreen_PutOpacity) without writing anything; letting go writes its
// @opacity line (EditScreen_SetOpacity), so a whole drag is one step to undo.
// Usual takes the line out. Esc, a click anywhere else, or the piece no
// longer picked closes it.

PRIVATE void
_EditScreen_BuildOpacity(const App_State* app_state, _EditScreen_Layout* layout, B32 interactive) {
   if (!g_edit_screen_view.opacity_open) {
      return;
   }
   Deck_PlaceKind kind = g_edit_screen_view.opacity_kind;
   U64            idx = g_edit_screen_view.opacity_idx;
   if (!g_edit_screen_view.opacity_held && (!interactive || !EditScreen_PieceIsPicked(app_state, kind, idx))) {
      g_edit_screen_view.opacity_open = 0;
      return;
   }
   StateOp_List* ops = app_state->op_list;
   F32           ui = layout->ui;
   FNT_Tag       font = app_state->fonts.regular;
   F32           px = layout->ui_px;
   F32           line_h = Text_LineHeight(font, px);
   F32           row_h = (F32)(S32)(line_h * 1.8f);
   F32           pad = (F32)(S32)(12.0f * ui);
   String8       label = Str8Lit("Opacity");
   F32           label_w = (F32)(S32)Text_Width(font, px, label);
   F32           bar_w = (F32)(S32)(220.0f * ui);
   F32           value_w = (F32)(S32)Text_Width(font, px, Str8Lit("100%"));
   F32           usual_w = (F32)(S32)(Text_Width(font, px, Str8Lit("Usual")) + 16.0f * ui);
   F32           width = pad + label_w + pad + bar_w + pad + value_w + pad + usual_w + pad;
   F32           height = row_h + pad;

   Rng2F32 within = layout->preview;
   F32     x = (F32)(S32)Clamp(within.min.x, g_edit_screen_view.opacity_pos.x, Max(within.max.x - width, within.min.x));
   F32     y = (F32)(S32)Clamp(within.min.y, g_edit_screen_view.opacity_pos.y, Max(within.max.y - height, within.min.y));
   Rng2F32 panel = R2F32P(x, y, x + width, y + height);
   F32     row_y = y + (F32)(S32)(pad * 0.5f);
   F32     text_y = (F32)(S32)(row_y + (row_h - line_h) * 0.5f);
   F32     bar_x = x + pad + label_w + pad;
   Rng2F32 bar = R2F32P(bar_x, row_y, bar_x + bar_w, row_y + row_h);
   B32     closes = 0;

   //- bgz: the bar, held: what the mouse has, drawn; let go of: written
   UI_Signal signal = UI_SignalFromBox(UIBuild_RectBox(UI_BoxFlag_MouseClickable, bar, "###edit opacity bar"));
   if (signal.f & (UI_SignalFlag_LeftPressed | UI_SignalFlag_LeftDragging)) {
      F32 part = Clamp(0.0f, (UI_Mouse().x - bar.min.x) / bar_w, 1.0f);
      g_edit_screen_view.opacity_held = 1;
      g_edit_screen_view.opacity_written = 0;
      g_edit_screen_view.opacity_held_percent = (U32)(part * 100.0f + 0.5f);
   }
   if ((signal.f & UI_SignalFlag_LeftReleased) && g_edit_screen_view.opacity_held) {
      EditScreen_SetOpacityOpParams* set = StateOp_EditScreen_SetOpacity(ops);
      set->kind = kind;
      set->idx = idx;
      set->percent = g_edit_screen_view.opacity_held_percent;
      g_edit_screen_view.opacity_held = 0;
      // Drawn as let go of until the op has written it: not back as it was for a frame.
      g_edit_screen_view.opacity_written = (app_state->editor != 0);
      g_edit_screen_view.opacity_written_edit_count = (app_state->editor != 0) ? app_state->editor->edit_count : 0;
   }
   B32 is_written = (g_edit_screen_view.opacity_written && app_state->editor != 0 &&
                     app_state->editor->edit_count == g_edit_screen_view.opacity_written_edit_count);
   U32 now = (g_edit_screen_view.opacity_held || is_written) ? g_edit_screen_view.opacity_held_percent : _EditScreen_OpacityPercent(app_state, kind, idx);

   //- bgz: the words, and Usual
   Vec4F32 name_color = V4F32(0.93f, 0.93f, 0.93f, 1.0f);
   UIBuild_Words(font, px, V2F32(x + pad, text_y), name_color, label, "###edit opacity label");
   String8 value = PushStr8F(UI_BuildArena(), "%u%%", now);
   UIBuild_Words(font, px, V2F32(bar.max.x + pad + value_w - Text_Width(font, px, value), text_y), name_color, value, "###edit opacity value");
   F32 usual_got_w = 0;
   if (_EditScreen_BuildMenuWord(font, px, bar.max.x + pad + value_w + pad, row_y, row_h, ui, Str8Lit("Usual"), now == 100, 900, 0, &usual_got_w)) {
      EditScreen_SetOpacityOpParams* set = StateOp_EditScreen_SetOpacity(ops);
      set->kind = kind;
      set->idx = idx;
      set->percent = 100;
      g_edit_screen_view.opacity_written = 0;
   }

   //- bgz: the knob, the part that shows, the track: over each other in that order
   F32 knob = (F32)(S32)Max(12.0f * ui, 8.0f);
   F32 track_h = (F32)(S32)Max(3.0f * ui, 2.0f);
   F32 track_y = (F32)(S32)(row_y + (row_h - track_h) * 0.5f);
   F32 fill_x = (F32)(S32)(bar.min.x + bar_w * (F32)now / 100.0f);
   F32 knob_y = (F32)(S32)(row_y + (row_h - knob) * 0.5f);
   UI_SetNextBackgroundColor(V4F32(1, 1, 1, 1));
   UIBuild_RectBox(UI_BoxFlag_DrawBackground, R2F32P(fill_x - knob * 0.5f, knob_y, fill_x + knob * 0.5f, knob_y + knob), "###edit opacity knob");
   UI_SetNextBackgroundColor(V4F32(0.30f, 0.50f, 0.95f, 1.0f));
   UIBuild_RectBox(UI_BoxFlag_DrawBackground, R2F32P(bar.min.x, track_y, fill_x, track_y + track_h), "###edit opacity fill");
   UI_SetNextBackgroundColor(V4F32(1, 1, 1, 0.25f));
   UIBuild_RectBox(UI_BoxFlag_DrawBackground, R2F32P(bar.min.x, track_y, bar.max.x, track_y + track_h), "###edit opacity track");

   //- bgz: its edge and its ground, as the menu's
   UIBuild_Edge(panel, 1.0f, V4F32(1, 1, 1, 0.22f), "###edit opacity edge");
   UI_SetNextBackgroundColor(V4F32(0.13f, 0.14f, 0.17f, 1.0f));
   UIBuild_RectBox(UI_BoxFlag_DrawBackground | UI_BoxFlag_MouseClickable, panel, "###edit opacity ground");

   //- bgz: anywhere else: a click closes it, and is not a click on what is there
   UI_Signal away = UI_SignalFromBox(UIBuild_RectBox(UI_BoxFlag_MouseClickable, R2F32P(0, 0, 100000.0f, 100000.0f), "###edit opacity away"));
   if (!g_edit_screen_view.opacity_held && (away.f & (UI_SignalFlag_LeftPressed | UI_SignalFlag_RightPressed))) {
      closes = 1;
   }
   if (closes) {
      g_edit_screen_view.opacity_open = 0;
   }
}

////////////////////////////////
//~ bgz: the Animations pane
//
// Alt+A, or the menu's Animations... on a piece, opens it at the preview's
// right, over the small slides; its left edge drags it wider. At its top, the
// card of the piece picked alone, its animations as tabs and + for a new
// one; under that every animation of the slide in words, under the moment
// each plays at:
//
//    Animations                               Play slide  x
//    Animate: hills.png                             1  2  +
//    How does it appear?
//       None  Fade  Fly in  Zoom  Wipe
//       From:  Left  Right  Top  Bottom
//    When?
//       When the slide appears
//       On click 1, with Title
//       On a new click
//          At the same time as those   After they finish
//    How fast?
//       Slow  Normal  Fast
//    Zooms in on your 1st click, at the same time as the others then.
//    ---------------------------------------------------------------
//    When the slide appears                    Play from here
//       Title flies in from the left
//    Click 1                                   Play from here
//       hills.png zooms in
//       then the caption wipes in from the left
//
// Each answer clicked writes the animation (EditScreen_SetAnim), one step to undo,
// and plays it; the mouse on an effect plays that, not written. None takes
// it out. An effect picked for a piece with none, or on +, is a new one on a
// new click. When? lists the moments the slide has: when it appears, each
// click that has something coming in, with what, and a new click; at a
// moment with other animations it plays at the same time as the first of
// them, or after they have all finished. A line of the list clicked puts the
// card on its piece and plays it; dragged, it changes when it plays: onto
// another line, with it; between two, after the one above; onto a moment's
// heading, first then; past the last, on a new click. Play slide plays them
// all as presenting, and Play from here from that moment on. While it is
// open, each animated piece on the slide has a tag with the clicks it plays
// on, 0 when the slide appears.

PRIVATE String8 _edit_screen_anim_effect_names[] = {Str8LitComp("Fade"), Str8LitComp("Fly in"), Str8LitComp("Zoom"), Str8LitComp("Wipe")};
PRIVATE String8 _edit_screen_anim_verbs[] = {Str8LitComp("fades in"), Str8LitComp("flies in"), Str8LitComp("zooms in"), Str8LitComp("wipes in")};
PRIVATE String8 _edit_screen_anim_side_names[] = {Str8LitComp("Left"), Str8LitComp("Right"), Str8LitComp("Top"), Str8LitComp("Bottom")};
PRIVATE String8 _edit_screen_anim_speed_names[] = {Str8LitComp("Normal"), Str8LitComp("Slow"), Str8LitComp("Fast")};

// Where a line of the list dragged goes.
#define _EDIT_SCREEN_ANIMS_DROP_NONE  0
#define _EDIT_SCREEN_ANIMS_DROP_WITH  1 // with the line it is on
#define _EDIT_SCREEN_ANIMS_DROP_AFTER 2 // after the line over the gap it is at
#define _EDIT_SCREEN_ANIMS_DROP_FIRST 3 // first of the moment whose heading it is at
#define _EDIT_SCREEN_ANIMS_DROP_NEW   4 // on a click of its own, past the last

// The press an animation plays on, written: with a click word when the
// piece has an @step line, so that with the slide is not its @step's press.
PRIVATE void
_EditScreen_AnimSetPress(const App_State* app_state, Deck_PlaceKind kind, U64 idx, U32 press, Deck_Anim* anim) {
   B32     has_step = 0;
   Rng1U64 step_line = {0};
   _EditScreen_StepOf(app_state, kind, idx, &has_step, &step_line);
   anim->has_click = (press != 0 || has_step);
   anim->click = Min(press, DECK_STEP_MAX);
}

// The last press anything of the slide showing comes in on but subject: the
// other animations, the bullets one at a time, the other pieces' @step lines.
PRIVATE U32
_EditScreen_AnimLastPress(const App_State* app_state, Deck_Slide* slide, Deck_Anim* subject) {
   U32 result = 0;
   for (U64 i = 0; i < slide->anim_count; i += 1) {
      if (&slide->anims[i] != subject) {
         result = Max(result, slide->anims[i].step);
      }
   }
   for (U64 i = 0; i < slide->box_count; i += 1) {
      Deck_Item* item = slide->boxes[i].first_item;
      for (U64 k = 0; k < slide->boxes[i].item_count && item != 0; k += 1, item = item->next) {
         result = Max(result, item->step);
      }
   }
   for (U64 q = 0; q < 1 + slide->box_count + slide->picture_count; q += 1) {
      Deck_PlaceKind kind = (q == 0) ? Deck_PlaceKind_Title : (q <= slide->box_count) ? Deck_PlaceKind_Text : Deck_PlaceKind_Picture;
      U64            idx = (q == 0) ? 0 : (q <= slide->box_count) ? q - 1 : q - 1 - slide->box_count;
      B32            has_step = 0;
      Rng1U64        step_line = {0};
      U32            step = _EditScreen_StepOf(app_state, kind, idx, &has_step, &step_line);
      if (has_step && !(subject != 0 && subject->kind == kind && subject->idx == idx)) {
         result = Max(result, step);
      }
   }
   return result;
}
// How many of the others of a press, as they play, start together at its
// start: where one goes to play at the same time as the first of them.
PRIVATE U64
_EditScreen_AnimTogether(Deck_Slide* slide, Deck_Anim* subject, U32 press) {
   U64 result = 0;
   U64 count = 0;
   for (U64 i = 0; i < slide->anim_count; i += 1) {
      Deck_Anim* other = &slide->anims[i];
      if (other == subject || other->step != press) {
         continue;
      }
      if (result == count && (count == 0 || !other->after)) {
         result += 1;
      }
      count += 1;
   }
   return result;
}

// What an animation does, in words: "flies in from the left", "fades in
// slowly".
PRIVATE String8
_EditScreen_AnimSays(Arena* arena, Deck_Anim* anim) {
   B32 has_side = (anim->effect == Deck_AnimEffect_Fly || anim->effect == Deck_AnimEffect_Wipe);
   return PushStr8F(arena, "%S%s%S%s", _edit_screen_anim_verbs[(anim->effect < Deck_AnimEffect_COUNT) ? anim->effect : 0],
                    has_side ? " from the " : "", has_side ? Deck_SideName(anim->side) : Str8Zero(),
                    (anim->speed == Deck_AnimSpeed_Slow) ? " slowly" : (anim->speed == Deck_AnimSpeed_Fast) ? " quickly" : "");
}

// Words cut to room pixels wide, with ... where they are cut.
PRIVATE String8
_EditScreen_AnimFit(Arena* arena, FNT_Tag font, F32 px, String8 words, F32 room) {
   if (Text_Width(font, px, words) > room) {
      F32 dots_w = Text_Width(font, px, Str8Lit("..."));
      while (words.size > 0 && Text_Width(font, px, words) + dots_w > room) words.size -= 1;
      while (words.size > 0 && (words.str[words.size - 1] & 0x80)) words.size -= 1;
      words = PushStr8F(arena, "%S...", words);
   }
   return words;
}

// The nth of a piece's animations played in the preview, as override with
// one: what the mouse is on, not written, or a new one.
PRIVATE void
_EditScreen_AnimStartPlay(const App_State* app_state, Deck_PlaceKind kind, U64 idx, U64 nth, Deck_Anim* override) {
   g_edit_screen_view.anim_playing = 1;
   g_edit_screen_view.anim_play_slide_idx = app_state->slide_idx;
   g_edit_screen_view.anim_play_kind = kind;
   g_edit_screen_view.anim_play_idx = idx;
   g_edit_screen_view.anim_play_nth = nth;
   g_edit_screen_view.anim_play_all = 0;
   g_edit_screen_view.anim_play_has_override = (override != 0);
   if (override != 0) {
      g_edit_screen_view.anim_play_override = *override;
   }
   g_edit_screen_view.anim_play_count += 1;
}

// All of the slide's animations from press from on played in the preview,
// as presenting: each press's after the one before it has ended.
PRIVATE void
_EditScreen_AnimStartPlaySlide(const App_State* app_state, U32 from) {
   g_edit_screen_view.anim_playing = 1;
   g_edit_screen_view.anim_play_slide_idx = app_state->slide_idx;
   g_edit_screen_view.anim_play_all = 1;
   g_edit_screen_view.anim_play_from = from;
   g_edit_screen_view.anim_play_has_override = 0;
   g_edit_screen_view.anim_play_count += 1;
}

// What is played (g_edit_screen_view.anim_play_*): a value of the UI's from 0 to 1
// for each animation, the pieces' motions from them, into
// g_edit_screen_view.anim_motions, for the preview's draw. Done when they are.
PRIVATE void
_EditScreen_AnimatePlay(const App_State* app_state) {
   Deck_Deck* deck = app_state->deck;
   if (!g_edit_screen_view.anim_playing) {
      return;
   }
   if (g_edit_screen_view.anim_play_slide_idx != app_state->slide_idx || app_state->slide_idx >= deck->slide_count) {
      g_edit_screen_view.anim_playing = 0;
      return;
   }
   View_MotionsNone(&g_edit_screen_view.anim_motions);
   if (g_edit_screen_view.anim_play_all) {
      // As the presentation plays them (present\present_view.c), a press's own after the last press's have
      // all ended. A piece whose first animation has not started is hidden.
      Deck_Slide* slide = &deck->slides[app_state->slide_idx];
      B32         has_entrance[1 + DECK_MAX_BOXES + DECK_MAX_PICTURES] = {0};
      B32         entered[1 + DECK_MAX_BOXES + DECK_MAX_PICTURES] = {0};
      B32         any = 0;
      B32         prev_started = 0;
      U32         press = 0;
      B32         press_done = 1;
      for (U64 i = 0; i < slide->anim_count; i += 1) {
         Deck_Anim*   anim = &slide->anims[i];
         View_Motion* motion = View_MotionOf(&g_edit_screen_view.anim_motions, anim->kind, anim->idx);
         if (anim->step < g_edit_screen_view.anim_play_from || motion == 0) {
            continue;
         }
         U32 piece_step = slide->title_look.step;
         U64 piece = 0;
         if (anim->kind == Deck_PlaceKind_Picture && anim->idx < slide->picture_count) {
            piece_step = slide->pictures[anim->idx].step;
            piece = 1 + DECK_MAX_BOXES + anim->idx;
         } else if (anim->kind == Deck_PlaceKind_Text && anim->idx < slide->box_count) {
            piece_step = slide->boxes[anim->idx].look.step;
            piece = 1 + anim->idx;
         }
         B32 started = 1;
         if (any && anim->step != press) {
            started = press_done;
            press_done = 1;
         } else if (any) {
            started = anim->after ? press_done : prev_started;
         }
         UI_AnimParams params = {0};
         params.target = started ? 1.0f : 0.0f;
         params.rate = View_AnimRate(anim->speed, UI_Dt());
         F32 t = UI_Anim_(UI_KeyFromStringf(UI_KeyZero(), "edit anim %llu %llu", (unsigned long long)g_edit_screen_view.anim_play_count,
                                            (unsigned long long)i),
                          &params);
         if (started) {
            View_MotionAdd(motion, anim, t);
         }
         if (anim->step == piece_step) {
            has_entrance[piece] = 1;
            entered[piece] |= started;
         }
         press_done = press_done && started && t >= VIEW_ANIM_DONE;
         prev_started = started;
         press = anim->step;
         any = 1;
      }
      g_edit_screen_view.anim_motions.title.hidden = (has_entrance[0] && !entered[0]);
      for (U64 i = 0; i < DECK_MAX_BOXES; i += 1) {
         g_edit_screen_view.anim_motions.boxes[i].hidden = (has_entrance[1 + i] && !entered[1 + i]);
      }
      for (U64 i = 0; i < DECK_MAX_PICTURES; i += 1) {
         g_edit_screen_view.anim_motions.pictures[i].hidden = (has_entrance[1 + DECK_MAX_BOXES + i] && !entered[1 + DECK_MAX_BOXES + i]);
      }
      if (!any || press_done) {
         g_edit_screen_view.anim_playing = 0;
      }
      return;
   }
   U64          count = 0;
   Deck_Anim*   anim = _EditScreen_AnimOf(app_state, g_edit_screen_view.anim_play_kind, g_edit_screen_view.anim_play_idx, g_edit_screen_view.anim_play_nth, &count);
   View_Motion* motion = View_MotionOf(&g_edit_screen_view.anim_motions, g_edit_screen_view.anim_play_kind, g_edit_screen_view.anim_play_idx);
   if (motion == 0 || (anim == 0 && !g_edit_screen_view.anim_play_has_override)) {
      // None yet, as the deck is not made again until after the change
      // that plays it: next frame.
      B32 is_stale = (app_state->editor != 0 && app_state->editor->edit_count != app_state->parsed_edit_count);
      g_edit_screen_view.anim_playing = is_stale;
      return;
   }
   Deck_Anim     played = g_edit_screen_view.anim_play_has_override ? g_edit_screen_view.anim_play_override : *anim;
   UI_AnimParams params = {0};
   params.target = 1.0f;
   params.rate = View_AnimRate(played.speed, UI_Dt());
   F32 t = UI_Anim_(UI_KeyFromStringf(UI_KeyZero(), "edit anim %llu", (unsigned long long)g_edit_screen_view.anim_play_count), &params);
   View_MotionAdd(motion, &played, t);
   if (t >= VIEW_ANIM_DONE) {
      g_edit_screen_view.anim_playing = 0;
   }
}

// What the pane calls a piece: Title, a block's first words, a picture's
// file name, a shape's kind.
PRIVATE String8
_EditScreen_AnimPieceName(Arena* arena, Deck_Slide* slide, Deck_PlaceKind kind, U64 idx) {
   String8 result = Str8Lit("Title");
   if (kind == Deck_PlaceKind_Picture && idx < slide->picture_count) {
      Deck_Picture* picture = &slide->pictures[idx];
      if (picture->is_shape) {
         result = PushStr8F(arena, "Shape: %S", Deck_ShapeName(picture->shape));
      } else {
         U64 start = picture->path.size;
         while (start > 0 && picture->path.str[start - 1] != '/' && picture->path.str[start - 1] != '\\') start -= 1;
         result = Str8Skip(picture->path, start);
      }
   } else if (kind == Deck_PlaceKind_Text && idx < slide->box_count) {
      Deck_Item* item = slide->boxes[idx].first_item;
      result = (item != 0 && item->text.size != 0) ? item->text : Str8Lit("Text");
   }
   return result;
}

PRIVATE void
_EditScreen_BuildAnims(const App_State* app_state, _EditScreen_Layout* layout, B32 interactive) {
   Rng2F32 pane = layout->anims;
   if (!g_edit_screen_view.anims_open || pane.max.x <= pane.min.x) {
      g_edit_screen_view.anim_playing = 0;
      return;
   }
   _EditScreen_AnimatePlay(app_state);
   Deck_Deck*    deck = app_state->deck;
   StateOp_List* ops = app_state->op_list;
   Arena*        arena = UI_BuildArena();
   F32           ui = layout->ui;
   FNT_Tag       font = app_state->fonts.regular;
   F32           px = layout->ui_px;
   F32           line_h = Text_LineHeight(font, px);
   F32           row_h = (F32)(S32)(line_h * 1.7f);
   F32           pad = (F32)(S32)(12.0f * ui);
   F32           gap = (F32)(S32)(4.0f * ui);
   F32           word_pad = (F32)(S32)(8.0f * ui) * 2.0f;
   F32           text_dy = (F32)(S32)((row_h - line_h) * 0.5f);
   Vec4F32       text_color = V4F32(0.93f, 0.93f, 0.93f, 1.0f);
   Vec4F32       dim_color = V4F32(0.93f, 0.93f, 0.93f, 0.50f);
   Vec2F32       mouse = UI_Mouse();
   F32           word_w = 0;
   F32           y = pane.min.y + (F32)(S32)(pad * 0.5f);
   F32           x1 = pane.min.x + pad;
   F32           x2 = pane.min.x + pad * 2.0f;

   //- bgz: its left edge, dragged: how wide it is
   Rng2F32   grip = R2F32P(pane.min.x - 3.0f * ui, pane.min.y, pane.min.x + 3.0f * ui, pane.max.y);
   UI_Signal grip_signal = UI_SignalFromBox(UIBuild_RectBox(UI_BoxFlag_MouseClickable, grip, "###edit anims grip"));
   if (interactive && (grip_signal.f & (UI_SignalFlag_LeftPressed | UI_SignalFlag_LeftDragging))) {
      g_edit_screen_view.anims_w = Max((pane.max.x - mouse.x) / ui, _EDIT_SCREEN_ANIMS_LEAST_W);
   }

   //- bgz: the top: its name, x to close it
   UIBuild_Words(font, px, V2F32(x1, y + text_dy), text_color, Str8Lit("Animations"), "###edit anims title");
   F32 close_x = pane.max.x - pad - (F32)(S32)(Text_Width(font, px, Str8Lit("x")) + word_pad);
   if (_EditScreen_BuildMenuWord(font, px, close_x, y, row_h, ui, Str8Lit("x"), 0, 2000, 0, &word_w) && interactive) {
      g_edit_screen_view.anims_open = 0;
   }
   Deck_Slide* slide = (app_state->slide_idx < deck->slide_count) ? &deck->slides[app_state->slide_idx] : 0;
   if (slide != 0 && slide->anim_count != 0) {
      F32 play_x = close_x - gap - (F32)(S32)(Text_Width(font, px, Str8Lit("Play slide")) + word_pad);
      if (_EditScreen_BuildMenuWord(font, px, play_x, y, row_h, ui, Str8Lit("Play slide"), 0, 2000, 1, &word_w) && interactive) {
         _EditScreen_AnimStartPlaySlide(app_state, 0);
      }
   }
   y += row_h;

   if (slide != 0) {
      //- bgz: the piece the card is on: the one picked alone, else one of
      // those picked
      B32            one_picked = (EditScreen_PickedIsGood(app_state) && g_edit_screen_view.picked_count == 1);
      Deck_PlaceKind picked_kind = one_picked ? g_edit_screen_view.picked_kinds[0] : Deck_PlaceKind_Title;
      U64            picked_idx = one_picked ? g_edit_screen_view.picked_idxs[0] : 0;
      if (!g_edit_screen_view.anims_has_sel || !EditScreen_PieceIsPicked(app_state, g_edit_screen_view.anims_sel_kind, g_edit_screen_view.anims_sel_idx)) {
         g_edit_screen_view.anims_has_sel = one_picked;
         g_edit_screen_view.anims_sel_kind = picked_kind;
         g_edit_screen_view.anims_sel_idx = picked_idx;
         g_edit_screen_view.anims_sel_nth = 0;
      }
      Deck_PlaceKind sel_kind = g_edit_screen_view.anims_sel_kind;
      U64            sel_idx = g_edit_screen_view.anims_sel_idx;
      U64            sel_count = 0;
      _EditScreen_AnimOf(app_state, sel_kind, sel_idx, 0, &sel_count);
      // Not while the deck is not made again yet: one just added is not in it.
      B32 is_stale = (app_state->editor != 0 && app_state->editor->edit_count != app_state->parsed_edit_count);
      if (!is_stale && g_edit_screen_view.anims_sel_nth > sel_count) {
         g_edit_screen_view.anims_sel_nth = sel_count;
      }
      U64        sel_nth = g_edit_screen_view.anims_sel_nth;
      Deck_Anim* sel = g_edit_screen_view.anims_has_sel ? _EditScreen_AnimOf(app_state, sel_kind, sel_idx, sel_nth, &sel_count) : 0;
      B32        can_add = (slide->anim_count < DECK_MAX_ANIMS);
      U32        last_press = _EditScreen_AnimLastPress(app_state, slide, sel);
      U32        new_press = Min(last_press + 1, DECK_STEP_MAX);
      B32                  changed = 0;
      EditScreen_SetAnimOpParams change = {0};
      change.kind = sel_kind;
      change.idx = sel_idx;
      change.nth = sel_nth;
      change.anim = (sel != 0) ? *sel : change.anim;

      if (!g_edit_screen_view.anims_has_sel) {
         UIBuild_Words(font, px, V2F32(x1, y + text_dy), text_color, Str8Lit("Animate"), "###edit anims card title");
         y += row_h;
         String8 say = can_add ? Str8Lit("Pick something on the slide to animate it") : Str8Lit("The slide has all the animations it can have");
         UIBuild_Words(font, px, V2F32(x1, y + text_dy), dim_color, say, "###edit anims card none");
         y += row_h;
         g_edit_screen_view.anims_hover = 0;
      } else {
         // A new one comes in on a new click, as it plays as it is added.
         Deck_Anim fresh = {0};
         fresh.kind = sel_kind;
         fresh.idx = sel_idx;
         fresh.side = Deck_Side_Bottom;
         _EditScreen_AnimSetPress(app_state, sel_kind, sel_idx, new_press, &fresh);
         fresh.step = new_press;

         //- bgz: its name, and its animations as tabs, + for a new one
         U64 tab_count = sel_count + ((sel_count != 0 && can_add) ? 1 : 0);
         F32 tabs_w = 0;
         for (U64 n = 0; n < tab_count; n += 1) {
            String8 tab = (n < sel_count) ? PushStr8F(arena, "%llu", (unsigned long long)(n + 1)) : Str8Lit("+");
            tabs_w += (F32)(S32)(Text_Width(font, px, tab) + word_pad) + gap;
         }
         F32 x = pane.max.x - pad - tabs_w + gap;
         for (U64 n = 0; n < tab_count; n += 1) {
            String8 tab = (n < sel_count) ? PushStr8F(arena, "%llu", (unsigned long long)(n + 1)) : Str8Lit("+");
            if (_EditScreen_BuildMenuWord(font, px, x, y, row_h, ui, tab, n == sel_nth, 2001, n, &word_w) && interactive) {
               g_edit_screen_view.anims_sel_nth = n;
               if (n < sel_count) {
                  _EditScreen_AnimStartPlay(app_state, sel_kind, sel_idx, n, 0);
               }
            }
            x += word_w + gap;
         }
         String8 name = _EditScreen_AnimPieceName(arena, slide, sel_kind, sel_idx);
         String8 head = _EditScreen_AnimFit(arena, font, px, PushStr8F(arena, "Animate: %S", name), pane.max.x - pad - tabs_w - pad - x1);
         UIBuild_Words(font, px, V2F32(x1, y + text_dy), text_color, head, "###edit anims card title");
         y += row_h;

         //- bgz: how it appears: None takes it out; the mouse on one plays it
         UIBuild_Words(font, px, V2F32(x1, y + text_dy), dim_color, Str8Lit("How does it appear?"), "###edit anims how");
         y += row_h;
         x = x2;
         if (_EditScreen_BuildMenuWord(font, px, x, y, row_h, ui, Str8Lit("None"), sel == 0, 2002, 0, &word_w) && interactive && sel != 0) {
            changed = 1;
            change.remove = 1;
         }
         x += word_w + gap;
         U64 hover = 0;
         for (U64 e = 0; e < Deck_AnimEffect_COUNT; e += 1) {
            B32 is_now = (sel != 0 && (U64)sel->effect == e);
            if (_EditScreen_BuildMenuWord(font, px, x, y, row_h, ui, _edit_screen_anim_effect_names[e], is_now, 2002, e + 1, &word_w) && interactive && !is_now) {
               if (sel != 0) {
                  changed = 1;
                  change.anim.effect = (Deck_AnimEffect)e;
               } else if (can_add) {
                  changed = 1;
                  change.anim = fresh;
                  change.anim.effect = (Deck_AnimEffect)e;
                  change.anim.side = (e == Deck_AnimEffect_Wipe) ? Deck_Side_Left : Deck_Side_Bottom;
                  change.has_at = 1;
                  change.at = 0;
               }
            }
            if (Contains2F32(R2F32P(x, y, x + word_w, y + row_h), mouse)) {
               hover = e + 1;
            }
            x += word_w + gap;
         }
         if (interactive && hover != 0 && hover != g_edit_screen_view.anims_hover && (sel == 0 || hover - 1 != (U64)sel->effect) && (sel != 0 || can_add)) {
            Deck_Anim tried = (sel != 0) ? *sel : fresh;
            tried.effect = (Deck_AnimEffect)(hover - 1);
            if (sel == 0) {
               tried.side = (tried.effect == Deck_AnimEffect_Wipe) ? Deck_Side_Left : Deck_Side_Bottom;
            }
            _EditScreen_AnimStartPlay(app_state, sel_kind, sel_idx, sel_nth, &tried);
         }
         g_edit_screen_view.anims_hover = hover;
         y += row_h;

         //- bgz: the side it comes from: fly and wipe
         if (sel != 0 && (sel->effect == Deck_AnimEffect_Fly || sel->effect == Deck_AnimEffect_Wipe)) {
            UIBuild_Words(font, px, V2F32(x2, y + text_dy), dim_color, Str8Lit("From:"), "###edit anims from");
            x = x2 + (F32)(S32)Text_Width(font, px, Str8Lit("From:")) + gap * 2.0f;
            for (U64 s = 0; s < Deck_Side_COUNT; s += 1) {
               if (_EditScreen_BuildMenuWord(font, px, x, y, row_h, ui, _edit_screen_anim_side_names[s], (U64)sel->side == s, 2003, s, &word_w) && interactive &&
                   (U64)sel->side != s) {
                  changed = 1;
                  change.anim.side = (Deck_Side)s;
               }
               x += word_w + gap;
            }
            y += row_h;
         }

         if (sel != 0) {
            //- bgz: when: the moments the slide has, as it would be without
            // this one; a moment with nothing coming in is not one
            UIBuild_Words(font, px, V2F32(x1, y + text_dy), dim_color, Str8Lit("When?"), "###edit anims when");
            y += row_h;
            F32 room = pane.max.x - pad - x2 - word_pad;
            for (U32 p = 0; p <= last_press; p += 1) {
               String8List with = {0};
               U64         more = 0;
               Deck_Anim*  last_named = 0;
               for (U64 i = 0; i < slide->anim_count; i += 1) {
                  Deck_Anim* other = &slide->anims[i];
                  if (other == sel || other->step != p) {
                     continue;
                  }
                  if (last_named != 0 && last_named->kind == other->kind && last_named->idx == other->idx) {
                     continue;
                  }
                  if (with.node_count < 2) {
                     Str8ListPush(arena, &with, _EditScreen_AnimPieceName(arena, slide, other->kind, other->idx));
                  } else {
                     more += 1;
                  }
                  last_named = other;
               }
               for (U64 q = 0; q < 1 + slide->box_count + slide->picture_count; q += 1) {
                  Deck_PlaceKind kind = (q == 0) ? Deck_PlaceKind_Title : (q <= slide->box_count) ? Deck_PlaceKind_Text : Deck_PlaceKind_Picture;
                  U64            idx = (q == 0) ? 0 : (q <= slide->box_count) ? q - 1 : q - 1 - slide->box_count;
                  B32            has_step = 0;
                  Rng1U64        step_line = {0};
                  U32            step = _EditScreen_StepOf(app_state, kind, idx, &has_step, &step_line);
                  B32            is_named = (kind == sel_kind && idx == sel_idx);
                  for (U64 i = 0; i < slide->anim_count; i += 1) {
                     Deck_Anim* other = &slide->anims[i];
                     is_named |= (other != sel && other->step == p && other->kind == kind && other->idx == idx);
                  }
                  if (has_step && step == p && !is_named && with.node_count < 2) {
                     Str8ListPush(arena, &with, _EditScreen_AnimPieceName(arena, slide, kind, idx));
                  } else if (has_step && step == p && !is_named) {
                     more += 1;
                  }
               }
               B32 has_bullet = 0;
               for (U64 b = 0; b < slide->box_count; b += 1) {
                  Deck_Item* item = slide->boxes[b].first_item;
                  for (U64 k = 0; k < slide->boxes[b].item_count && item != 0; k += 1, item = item->next) {
                     has_bullet |= (slide->step_bullets && item->kind == Deck_ItemKind_Bullet && item->step == p);
                  }
               }
               if (has_bullet && with.node_count < 2) {
                  Str8ListPush(arena, &with, Str8Lit("a bullet"));
               } else if (has_bullet) {
                  more += 1;
               }
               if (p != 0 && with.node_count == 0 && sel->step != p) {
                  continue;
               }
               String8 says = Str8Lit("When the slide appears");
               if (p != 0 && with.node_count == 0) {
                  says = PushStr8F(arena, "On click %u", p);
               } else if (p != 0) {
                  StringJoin join = {0};
                  join.sep = Str8Lit(", ");
                  says = PushStr8F(arena, "On click %u, with %S", p, Str8ListJoin(arena, &with, &join));
                  if (more != 0) {
                     says = PushStr8F(arena, "%S and %llu more", says, (unsigned long long)more);
                  }
               }
               says = _EditScreen_AnimFit(arena, font, px, says, room);
               if (_EditScreen_BuildMenuWord(font, px, x2, y, row_h, ui, says, sel->step == p, 2004, p, &word_w) && interactive && sel->step != p) {
                  changed = 1;
                  _EditScreen_AnimSetPress(app_state, sel_kind, sel_idx, p, &change.anim);
                  change.anim.after = 0;
                  change.has_at = 1;
                  change.at = _EditScreen_AnimTogether(slide, sel, p);
               }
               y += row_h;
            }
            B32 is_new_press = (sel->step == new_press && sel->step > last_press);
            if (_EditScreen_BuildMenuWord(font, px, x2, y, row_h, ui, Str8Lit("On a new click"), is_new_press, 2004, DECK_STEP_MAX + 1, &word_w) && interactive &&
                !is_new_press) {
               changed = 1;
               _EditScreen_AnimSetPress(app_state, sel_kind, sel_idx, new_press, &change.anim);
               change.anim.after = 0;
               change.has_at = 1;
               change.at = 0;
            }
            y += row_h;

            //- bgz: with others at its moment: together with the first of
            // them, or after them all
            U64 others = 0;
            for (U64 i = 0; i < slide->anim_count; i += 1) {
               others += (&slide->anims[i] != sel && slide->anims[i].step == sel->step);
            }
            if (others != 0) {
               x = x2 + pad;
               if (_EditScreen_BuildMenuWord(font, px, x, y, row_h, ui, Str8Lit("At the same time as those"), !sel->after, 2005, 0, &word_w) && interactive &&
                   sel->after) {
                  changed = 1;
                  change.anim.after = 0;
                  change.has_at = 1;
                  change.at = _EditScreen_AnimTogether(slide, sel, sel->step);
               }
               x += word_w + gap;
               if (_EditScreen_BuildMenuWord(font, px, x, y, row_h, ui, Str8Lit("After they finish"), sel->after, 2005, 1, &word_w) && interactive &&
                   !sel->after) {
                  changed = 1;
                  change.anim.after = 1;
                  change.has_at = 1;
                  change.at = others;
               }
               y += row_h;
            }

            //- bgz: how fast, slow to fast
            UIBuild_Words(font, px, V2F32(x1, y + text_dy), dim_color, Str8Lit("How fast?"), "###edit anims fast");
            y += row_h;
            Deck_AnimSpeed speeds[] = {Deck_AnimSpeed_Slow, Deck_AnimSpeed_Normal, Deck_AnimSpeed_Fast};
            x = x2;
            for (U64 s = 0; s < ArrayCount(speeds); s += 1) {
               if (_EditScreen_BuildMenuWord(font, px, x, y, row_h, ui, _edit_screen_anim_speed_names[speeds[s]], sel->speed == speeds[s], 2006, s, &word_w) &&
                   interactive && sel->speed != speeds[s]) {
                  changed = 1;
                  change.anim.speed = speeds[s];
               }
               x += word_w + gap;
            }
            y += row_h;

            //- bgz: all of it in one sentence: on two lines when it is long
            String8 when = (sel->step == 0) ? Str8Lit("when the slide appears")
                                            : PushStr8F(arena, "on your %u%s click", sel->step,
                                                        (sel->step % 100 >= 11 && sel->step % 100 <= 13) ? "th"
                                                        : (sel->step % 10 == 1)                          ? "st"
                                                        : (sel->step % 10 == 2)                          ? "nd"
                                                        : (sel->step % 10 == 3)                          ? "rd"
                                                                                                         : "th");
            String8 first = PushStr8F(arena, "%S %S", _EditScreen_AnimSays(arena, sel), when);
            if (first.str[0] >= 'a' && first.str[0] <= 'z') {
               first.str[0] -= 'a' - 'A';
            }
            String8 rest = (others == 0) ? Str8Lit(".") : sel->after ? Str8Lit(", once everything before it then has finished.")
                                                                     : Str8Lit(", at the same time as the others then.");
            String8 all = PushStr8F(arena, "%S%S", first, rest);
            if (Text_Width(font, px, all) <= pane.max.x - pad - x1) {
               UIBuild_Words(font, px, V2F32(x1, y + text_dy), text_color, all, "###edit anims says 0");
            } else {
               UIBuild_Words(font, px, V2F32(x1, y + text_dy), text_color, _EditScreen_AnimFit(arena, font, px, PushStr8F(arena, "%S%s", first, (others == 0) ? "." : ","), pane.max.x - pad - x1),
                             "###edit anims says 0");
               y += line_h;
               UIBuild_Words(font, px, V2F32(x1, y + text_dy), text_color, _EditScreen_AnimFit(arena, font, px, Str8Skip(rest, 2), pane.max.x - pad - x1),
                             "###edit anims says 1");
            }
            y += row_h;
         } else {
            String8 say = can_add ? Str8Lit("Pick how it appears: it comes in on a new click.") : Str8Lit("The slide has all the animations it can have");
            UIBuild_Words(font, px, V2F32(x1, y + text_dy), dim_color, say, "###edit anims says new");
            y += row_h;
         }
      }
      y += gap;
      UI_SetNextBackgroundColor(V4F32(1, 1, 1, 0.15f));
      UIBuild_RectBox(UI_BoxFlag_DrawBackground, R2F32P(x1, y, pane.max.x - pad, y + 1.0f), "###edit anims line");
      y += gap;

      //- bgz: the list: each animation in words, under the moment it plays
      // at, scrolled
      U64     count = slide->anim_count;
      Rng2F32 rows = R2F32P(pane.min.x, y, pane.max.x, Max(pane.max.y - (F32)(S32)(pad * 0.5f), y));
      B32     is_dragging = (g_edit_screen_view.anims_drag && g_edit_screen_view.anims_drag_moved);
      // Dragged, there is a place past the last line: a click of its own.
      F32     content_h = is_dragging ? row_h : 0;
      for (U64 i = 0; i < count; i += 1) {
         content_h += row_h * ((i == 0 || slide->anims[i].step != slide->anims[i - 1].step) ? 2.0f : 1.0f);
      }
      F32 most = Max(content_h - Dim2F32(rows).y, 0.0f);
      g_edit_screen_view.anims_scroll = Clamp(0.0f, g_edit_screen_view.anims_scroll, most);

      // Where each line and each moment's heading is, the line held, and
      // which of the piece's each line is.
      F32 row_top[DECK_MAX_ANIMS];
      F32 head_top[DECK_MAX_ANIMS];
      U64 nth_of[DECK_MAX_ANIMS];
      F32 end_y = rows.min.y - g_edit_screen_view.anims_scroll;
      U64 drag_at = count;
      for (U64 i = 0; i < count; i += 1) {
         Deck_Anim* anim = &slide->anims[i];
         nth_of[i] = 0;
         for (U64 k = 0; k < i; k += 1) {
            nth_of[i] += (slide->anims[k].kind == anim->kind && slide->anims[k].idx == anim->idx);
         }
         if (g_edit_screen_view.anims_drag && anim->kind == g_edit_screen_view.anims_drag_kind && anim->idx == g_edit_screen_view.anims_drag_idx &&
             nth_of[i] == g_edit_screen_view.anims_drag_nth) {
            drag_at = i;
         }
         head_top[i] = -1.0f;
         if (i == 0 || anim->step != slide->anims[i - 1].step) {
            head_top[i] = end_y;
            end_y += row_h;
         }
         row_top[i] = end_y;
         end_y += row_h;
      }

      // Where the line dragged goes: with the line it is on, after the line
      // over the gap it is at, first of a moment at its heading, or past the
      // last on a click of its own. Not with, after or before itself.
      U32 drop = _EDIT_SCREEN_ANIMS_DROP_NONE;
      U64 drop_at = 0;
      F32 drop_line = -1.0f;
      if (is_dragging && drag_at < count && mouse.y >= rows.min.y) {
         for (U64 i = 0; i < count; i += 1) {
            if (head_top[i] >= 0 && mouse.y >= head_top[i] && mouse.y < head_top[i] + row_h) {
               drop = _EDIT_SCREEN_ANIMS_DROP_FIRST;
               drop_at = i;
               drop_line = head_top[i] + row_h;
            }
            if (mouse.y >= row_top[i] && mouse.y < row_top[i] + row_h) {
               F32 part = (mouse.y - row_top[i]) / row_h;
               drop_at = i;
               if (part < 0.25f && head_top[i] >= 0) {
                  drop = _EDIT_SCREEN_ANIMS_DROP_FIRST;
                  drop_line = row_top[i];
               } else if (part < 0.25f) {
                  drop = _EDIT_SCREEN_ANIMS_DROP_AFTER;
                  drop_at = i - 1;
                  drop_line = row_top[i];
               } else if (part > 0.75f) {
                  drop = _EDIT_SCREEN_ANIMS_DROP_AFTER;
                  drop_line = row_top[i] + row_h;
               } else {
                  drop = _EDIT_SCREEN_ANIMS_DROP_WITH;
               }
            }
         }
         if (mouse.y >= end_y) {
            drop = _EDIT_SCREEN_ANIMS_DROP_NEW;
            drop_line = end_y;
         }
         if (((drop == _EDIT_SCREEN_ANIMS_DROP_WITH || drop == _EDIT_SCREEN_ANIMS_DROP_AFTER || drop == _EDIT_SCREEN_ANIMS_DROP_FIRST) && drop_at == drag_at) ||
             (drop == _EDIT_SCREEN_ANIMS_DROP_AFTER && drop_at + 1 == drag_at && slide->anims[drag_at].after)) {
            drop = _EDIT_SCREEN_ANIMS_DROP_NONE;
            drop_line = -1.0f;
         }
      }
      Rng2F32 row_x = R2F32P(pane.min.x + (F32)(S32)(pad * 0.5f), 0, pane.max.x - (F32)(S32)(pad * 0.5f), 0);
      if (drop_line >= rows.min.y - 1.0f && drop_line <= rows.max.y + 1.0f) {
         F32 thick = Max((F32)(S32)(2.0f * ui), 2.0f);
         UI_SetNextBackgroundColor(V4F32(0.45f, 0.72f, 1.00f, 1.0f));
         UIBuild_RectBox(UI_BoxFlag_DrawBackground, R2F32P(row_x.min.x, drop_line - thick * 0.5f, row_x.max.x, drop_line + thick * 0.5f),
                         "###edit anims drop line");
      }
      Deck_Anim* dragged = (drag_at < count) ? &slide->anims[drag_at] : 0;
      U32        drag_new_press = Min(_EditScreen_AnimLastPress(app_state, slide, dragged) + 1, DECK_STEP_MAX);
      if (is_dragging && end_y >= rows.min.y && end_y + row_h <= rows.max.y) {
         UIBuild_Words(font, px, V2F32(x1, end_y + text_dy), dim_color, PushStr8F(arena, "Click %u: a new click", drag_new_press), "###edit anims new click");
      }

      S32 wheel = 0;
      B32 drag_seen = 0;
      B32 drag_pressed = 0;
      B32 drag_released = 0;
      for (U64 i = 0; i < count; i += 1) {
         Deck_Anim* anim = &slide->anims[i];
         F32        ry = head_top[i];
         if (head_top[i] >= 0 && ry >= rows.min.y && ry + row_h <= rows.max.y) {
            String8 head = (anim->step == 0) ? Str8Lit("When the slide appears") : PushStr8F(arena, "Click %u", anim->step);
            UIBuild_Words(font, px, V2F32(x1, ry + text_dy), dim_color, head, "###edit anims head %llu", (unsigned long long)i);
            // Played from this moment on, as presenting.
            F32 play_x = pane.max.x - pad - (F32)(S32)(Text_Width(font, px, Str8Lit("Play from here")) + word_pad);
            if (_EditScreen_BuildMenuWord(font, px, play_x, ry, row_h, ui, Str8Lit("Play from here"), 0, 2020, i, &word_w) && interactive) {
               _EditScreen_AnimStartPlaySlide(app_state, anim->step);
            }
         }
         ry = row_top[i];
         if (ry >= rows.min.y && ry + row_h <= rows.max.y) {
            U64       nth = nth_of[i];
            Rng2F32   rect = R2F32P(row_x.min.x, ry, row_x.max.x, ry + row_h);
            UI_Signal signal = UI_SignalFromBox(UIBuild_RectBox(UI_BoxFlag_MouseClickable | UI_BoxFlag_Scroll, rect, "###edit anims row %llu", (unsigned long long)i));
            wheel += signal.scroll.y;
            if (interactive && (signal.f & UI_SignalFlag_LeftPressed)) {
               g_edit_screen_view.anims_has_sel = 1;
               g_edit_screen_view.anims_sel_kind = anim->kind;
               g_edit_screen_view.anims_sel_idx = anim->idx;
               g_edit_screen_view.anims_sel_nth = nth;
               if (!(one_picked && picked_kind == anim->kind && picked_idx == anim->idx)) {
                  EditScreen_PickPieceOpParams* pick = StateOp_EditScreen_PickPiece(ops);
                  pick->kind = anim->kind;
                  pick->idx = anim->idx;
               }
               _EditScreen_AnimStartPlay(app_state, anim->kind, anim->idx, nth, 0);
               g_edit_screen_view.anims_drag = 1;
               g_edit_screen_view.anims_drag_kind = anim->kind;
               g_edit_screen_view.anims_drag_idx = anim->idx;
               g_edit_screen_view.anims_drag_nth = nth;
               g_edit_screen_view.anims_drag_y0 = mouse.y;
               g_edit_screen_view.anims_drag_moved = 0;
               drag_pressed = 1;
            }
            if (g_edit_screen_view.anims_drag && i == drag_at) {
               drag_seen = 1;
               if ((signal.f & UI_SignalFlag_LeftDragging) && AbsF32(mouse.y - g_edit_screen_view.anims_drag_y0) > 4.0f * ui) {
                  g_edit_screen_view.anims_drag_moved = 1;
               }
               drag_released = !!(signal.f & UI_SignalFlag_LeftReleased);
            }

            // "then hills.png fades in": the name cut to what is left.
            B32     is_then = (anim->after && head_top[i] < 0);
            String8 says = PushStr8F(arena, " %S", _EditScreen_AnimSays(arena, anim));
            F32     line_x = x2;
            F32     name_room = rect.max.x - pad * 0.5f - line_x - Text_Width(font, px, says) - (is_then ? Text_Width(font, px, Str8Lit("then ")) : 0);
            String8 name = _EditScreen_AnimFit(arena, font, px, _EditScreen_AnimPieceName(arena, slide, anim->kind, anim->idx), Max(name_room, 0.0f));
            String8 line = PushStr8F(arena, "%s%S%S", is_then ? "then " : "", name, says);
            Vec4F32 color = (is_dragging && i == drag_at) ? dim_color : text_color;
            UIBuild_Words(font, px, V2F32(line_x, ry + text_dy), color, _EditScreen_AnimFit(arena, font, px, line, rect.max.x - pad * 0.5f - line_x),
                          "###edit anims says %llu", (unsigned long long)(i + 2));

            if (drop == _EDIT_SCREEN_ANIMS_DROP_WITH && i == drop_at) {
               UIBuild_Edge(rect, Max((F32)(S32)(2.0f * ui), 2.0f), V4F32(0.45f, 0.72f, 1.00f, 1.0f), "###edit anims drop with");
            }
            B32 is_sel = (anim == sel);
            B32 is_picked = EditScreen_PieceIsPicked(app_state, anim->kind, anim->idx);
            UI_SetNextBackgroundColor(is_sel ? V4F32(0.30f, 0.50f, 0.95f, 0.55f) : is_picked ? V4F32(0.30f, 0.50f, 0.95f, 0.22f)
                                      : UI_Hovering(signal) ? V4F32(1, 1, 1, 0.07f) : V4F32(0, 0, 0, 0));
            UIBuild_RectBox(UI_BoxFlag_DrawBackground, rect, "###edit anims row ground %llu", (unsigned long long)i);
         }
      }

      //- bgz: the line dragged, let go of: written where it went
      if (drag_released && g_edit_screen_view.anims_drag_moved && drop != _EDIT_SCREEN_ANIMS_DROP_NONE && dragged != 0 && interactive) {
         U32 press = (drop == _EDIT_SCREEN_ANIMS_DROP_NEW) ? drag_new_press : slide->anims[drop_at].step;
         U64 at = 0;
         if (drop == _EDIT_SCREEN_ANIMS_DROP_WITH || drop == _EDIT_SCREEN_ANIMS_DROP_AFTER) {
            // Just after the one it went with or after, of the others then.
            for (U64 i = 0; i <= drop_at; i += 1) {
               at += (&slide->anims[i] != dragged && slide->anims[i].step == press);
            }
         }
         changed = 1;
         change.kind = dragged->kind;
         change.idx = dragged->idx;
         change.nth = g_edit_screen_view.anims_drag_nth;
         change.remove = 0;
         change.anim = *dragged;
         change.anim.after = (drop == _EDIT_SCREEN_ANIMS_DROP_AFTER);
         _EditScreen_AnimSetPress(app_state, dragged->kind, dragged->idx, press, &change.anim);
         change.has_at = 1;
         change.at = at;
      }
      if (drag_released || (g_edit_screen_view.anims_drag && !drag_seen && !drag_pressed)) {
         g_edit_screen_view.anims_drag = 0;
         g_edit_screen_view.anims_drag_moved = 0;
      }
      if (count == 0) {
         UIBuild_Words(font, px, V2F32(x1, rows.min.y + text_dy), dim_color, Str8Lit("No animations on this slide"), "###edit anims none");
      }
      UI_Signal rows_signal = UI_SignalFromBox(UIBuild_RectBox(UI_BoxFlag_MouseClickable | UI_BoxFlag_Scroll, rows, "###edit anims rows"));
      wheel += rows_signal.scroll.y;
      g_edit_screen_view.anims_scroll -= (F32)wheel / UIBUILD_SCROLL_PER_NOTCH * row_h * 2.0f;

      //- bgz: on the slide, each animated piece's clicks, at its top left:
      // 0 when the slide appears
      if (Place_BoxesAreGood(app_state)) {
         F32 tag_px = (F32)(S32)(px * 0.85f);
         F32 tag_h = (F32)(S32)(Text_LineHeight(font, tag_px) + 4.0f * ui);
         for (U64 b = 0; b < g_edit_screen_view.box_count; b += 1) {
            View_Box*   box = &g_edit_screen_view.boxes[b];
            String8List presses = {0};
            U32         last = max_U32;
            for (U64 i = 0; i < count; i += 1) {
               Deck_Anim* anim = &slide->anims[i];
               if (anim->kind == box->kind && anim->idx == box->idx && anim->step != last) {
                  Str8ListPushF(arena, &presses, "%u", anim->step);
                  last = anim->step;
               }
            }
            if (presses.node_count == 0) {
               continue;
            }
            StringJoin join = {0};
            join.sep = Str8Lit(",");
            String8 tag = Str8ListJoin(arena, &presses, &join);
            F32     tag_w = (F32)(S32)(Text_Width(font, tag_px, tag) + 8.0f * ui);
            Rng2F32 rect = R2F32P(box->rect.min.x, box->rect.min.y - tag_h, box->rect.min.x + tag_w, box->rect.min.y);
            if (rect.min.y < layout->page.min.y) {
               rect = R2F32P(box->rect.min.x, box->rect.min.y, box->rect.min.x + tag_w, box->rect.min.y + tag_h);
            }
            UIBuild_Words(font, tag_px, V2F32(rect.min.x + 4.0f * ui, rect.min.y + 2.0f * ui), V4F32(1, 1, 1, 1), tag, "###edit anims tag %llu",
                          (unsigned long long)b);
            UI_SetNextBackgroundColor(EditScreen_PieceIsPicked(app_state, box->kind, box->idx) ? V4F32(0.30f, 0.50f, 0.95f, 1.0f)
                                                                                          : V4F32(0.30f, 0.50f, 0.95f, 0.75f));
            UIBuild_RectBox(UI_BoxFlag_DrawBackground, rect, "###edit anims tag ground %llu", (unsigned long long)b);
         }
      }

      if (changed) {
         *StateOp_EditScreen_SetAnim(ops) = change;
         if (!change.remove) {
            _EditScreen_AnimStartPlay(app_state, change.kind, change.idx, change.nth, 0);
         }
      }
   }

   //- bgz: its edge and its ground
   UI_SetNextBackgroundColor(V4F32(1, 1, 1, 0.12f));
   UIBuild_RectBox(UI_BoxFlag_DrawBackground, R2F32P(pane.min.x, pane.min.y, pane.min.x + 1.0f, pane.max.y), "###edit anims edge");
   UI_SetNextBackgroundColor(V4F32(0.13f, 0.14f, 0.17f, 1.0f));
   UIBuild_RectBox(UI_BoxFlag_DrawBackground | UI_BoxFlag_MouseClickable, pane, "###edit anims ground");
}

PRIVATE void
_EditScreen_BuildPreview(const App_State* app_state, _EditScreen_Layout* layout, B32 interactive) {
   Editor_Editor* editor = app_state->editor;
   Deck_Deck*     deck = app_state->deck;
   StateOp_List*  ops = app_state->op_list;
   F32            ui = layout->ui;

   //- bgz: the mouse on a link: its address, over everything
   B32 links_are_good = interactive && !g_edit_screen_view.menu_open && !g_edit_screen_view.opacity_open && !g_edit_screen_view.crop_open &&
                        !g_edit_screen_view.is_drawing && g_place_view.drag.state == Place_DragState_None &&
                        g_edit_screen_view.hits_edit_count == app_state->parsed_edit_count;
   if (links_are_good) {
      Vec2F32 mouse = UI_Mouse();
      for (U64 i = 0; i < g_edit_screen_view.link_count; i += 1) {
         View_Link* link = &g_edit_screen_view.links[i];
         if (Contains2F32(link->rect, mouse)) {
            String8 address = Str8(link->address, link->address_size);
            String8 tip = (address.size == 0) ? Str8Lit("No address yet: it goes between ( and )")
                                              : PushStr8F(app_state->frame_arena, "%S    Ctrl+click to open", address);
            UIBuild_Tip(app_state->fonts.regular, layout->ui_px, ui, link->rect, layout->preview, tip);
            break;
         }
      }
   }

   //- bgz: crop mode, the opacity slider and the right-click menu, over
   // everything else here, then the Animations pane
   _EditScreen_BuildCrop(app_state, layout, interactive);
   _EditScreen_BuildOpacity(app_state, layout, interactive);
   _EditScreen_BuildMenu(app_state, layout, interactive);
   _EditScreen_BuildAnims(app_state, layout, interactive);

   //- bgz: with Ctrl down, the slide's links, over its pieces: a click on one
   // opens it, where Ctrl+click would otherwise pick the piece. Without Ctrl
   // a click on a link's words is a click on words.
   if (links_are_good && (Core_WM_GetModifiers() & WM_Modifier_Ctrl)) {
      for (U64 i = 0; i < g_edit_screen_view.link_count; i += 1) {
         View_Link* link = &g_edit_screen_view.links[i];
         UI_Box*    link_box = UIBuild_RectBox(UI_BoxFlag_MouseClickable, link->rect, "###edit link %llu", (unsigned long long)i);
         link_box->hover_cursor = WM_Cursor_HandPoint;
         if (UI_SignalFromBox(link_box).f & UI_SignalFlag_LeftPressed) {
            StateOp_App_OpenLink(ops)->address = PushStr8Copy(ops->arena, Str8(link->address, link->address_size));
         }
      }
   }

   //- bgz: the slide's notes, under it
   _EditScreen_BuildNotes(app_state, layout, interactive);

   //- bgz: 1, 2: what the mouse holds, then the slide laid out. The deck is
   // of the text as it is, and the slide is the one the cursor is on:
   // _FR_UpdateAppState saw to both.
   g_edit_screen_view.is_board = layout->is_board;
   g_edit_screen_view.board = layout->board;
   g_edit_screen_view.board_base = layout->board_base;
   Place_BeforeLayout(app_state, ui);
   Caret_BeforeLayout(app_state);
   _EditScreen_LayoutPreview(app_state, layout->page, ui);
   // A board goes to where the cursor is, and is laid out again there.
   if (layout->is_board && _EditScreen_BoardFollow(app_state, ui)) {
      layout->page = _EditScreen_BoardPage(layout->board_base);
      _EditScreen_LayoutPreview(app_state, layout->page, ui);
   }

   //- bgz: 3: the boxes that are clicked. What a click does to the text or
   // the cursor is an op, run at the start of the next frame; changed is for
   // what is the preview's own - a block's scroll.
   // A board's pieces can be anywhere: their boxes are kept to what of
   // the board shows, off the text and the small slides.
   if (layout->is_board) {
      UIBuild_BeginClip(layout->board);
   }
   B32         changed = 0;
   Place_Hover hover = {0};
   hover.hit_idx = -1;
   changed |= Caret_BuildBars(app_state, ui, interactive);
   changed |= Place_BuildCorners(app_state, ui, interactive, &hover);
   for (U64 picture_idx = 0; picture_idx < DECK_MAX_PICTURES && interactive; picture_idx += 1) {
      Rng2F32    video_rect = {0};
      Video_Video* video = _EditScreen_PreviewVideo(app_state, layout->page, picture_idx, &video_rect);
      // Over its strip is over its picture, for its outline.
      if (video != 0 && SlideVideo_BuildStripHits(app_state, video, video_rect, ui, picture_idx) && !hover.is_over) {
         hover.is_over = 1;
         hover.has_piece = 1;
         hover.kind = Deck_PlaceKind_Picture;
         hover.idx = picture_idx;
      }
   }
   changed |= Place_BuildHits(app_state, ui, interactive, &hover);
   changed |= Caret_BuildRooms(app_state, ui, interactive);

   //- bgz: the slide's open space, under all of those: a press there and a
   // drag draw a box that picks every piece it touches (EditScreen_PickRect) -
   // or, with Ctrl, a text box as large as the mouse makes it
   // (EditScreen_AddTextBox) - and a click with no drag lets go of what is selected. Built after
   // them, so it is asked last: only where nothing else is. Built while a
   // box is drawn whatever else goes on, or the UI lets go of it.
   B32 open_space_hot = 0;
   if (interactive && ((Place_BoxesAreGood(app_state) && g_place_view.drag.state == Place_DragState_None) ||
                       g_edit_screen_view.is_drawing)) {
      Rng2F32   page = g_edit_screen_view.page;
      // A board's is all that shows of it: past the page too.
      Rng2F32   open_rect = g_edit_screen_view.board;
      UI_Box*   space = UIBuild_RectBox(UI_BoxFlag_MouseClickable, open_rect, "###edit open space");
      space->hover_cursor = WM_Cursor_Pointer;
      UI_Signal signal = UI_SignalFromBox(space);
      open_space_hot = UI_Hovering(signal) && !hover.is_over;
      Vec2F32 mouse = Core_WM_MouseFromWindow(FR_MainWindow()->os_window);
      if ((signal.f & UI_SignalFlag_RightPressed) && !g_edit_screen_view.is_drawing) {
         EditScreen_OpenMenu(app_state, mouse, 0, Deck_PlaceKind_Title, 0);
      }
      if (signal.f & UI_SignalFlag_LeftPressed) {
         g_edit_screen_view.is_drawing = 1;
         g_edit_screen_view.draw_from = UI_DragStartMouse();
         g_edit_screen_view.draw_is_box = 0;
         // The box drawn picks what it touches, and makes nothing. With
         // Ctrl it is a text box.
         g_edit_screen_view.draw_picks = !(signal.event_flags & WM_Modifier_Ctrl);
         g_edit_screen_view.draw_is_double = !!(signal.f & UI_SignalFlag_LeftDoubleClicked);
      }
      if (g_edit_screen_view.is_drawing) {
         F32 gone_x = mouse.x - g_edit_screen_view.draw_from.x;
         F32 gone_y = mouse.y - g_edit_screen_view.draw_from.y;
         F32 reach = _EDIT_SCREEN_DRAW_START * ui;
         if (gone_x > reach || gone_x < -reach || gone_y > reach || gone_y < -reach) {
            g_edit_screen_view.draw_is_box = 1;
         }
         g_edit_screen_view.draw_to = V2F32(Clamp(open_rect.min.x, mouse.x, open_rect.max.x), Clamp(open_rect.min.y, mouse.y, open_rect.max.y));
      }
      if (g_edit_screen_view.is_drawing && (signal.f & UI_SignalFlag_LeftReleased)) {
         g_edit_screen_view.is_drawing = 0;
         Vec2F32 page_dim = Dim2F32(page);
         if (!g_edit_screen_view.draw_is_box && g_edit_screen_view.draw_is_double && page_dim.x > 0 && page_dim.y > 0) {
            // A double click: a text box there, its first line at the click.
            F32 x = (g_edit_screen_view.draw_from.x - page.min.x) / page_dim.x;
            F32 y = (g_edit_screen_view.draw_from.y - page.min.y) / page_dim.y - 0.02f;
            StateOp_EditScreen_AddTextBox(ops)->rect = R2F32P(x, y, x + _EDIT_SCREEN_CLICK_BOX_W, y + _EDIT_SCREEN_CLICK_BOX_H);
         } else if (!g_edit_screen_view.draw_is_box) {
            // A click: nothing selected. Not with Ctrl, which adds to what
            // is picked and so takes nothing away.
            if (g_edit_screen_view.draw_picks) {
               StateOp_EditScreen_Deselect(ops);
            }
         } else if (g_edit_screen_view.draw_picks) {
            Vec2F32 a = g_edit_screen_view.draw_from;
            Vec2F32 b = g_edit_screen_view.draw_to;
            EditScreen_PickRectOpParams* pick = StateOp_EditScreen_PickRect(ops);
            pick->rect = R2F32P(Min(a.x, b.x), Min(a.y, b.y), Max(a.x, b.x), Max(a.y, b.y));
            pick->adds = Core_WM_KeyIsDown(WM_Key_Shift);
         } else if (page_dim.x > 0 && page_dim.y > 0) {
            Vec2F32 a = g_edit_screen_view.draw_from;
            Vec2F32 b = g_edit_screen_view.draw_to;
            StateOp_EditScreen_AddTextBox(ops)->rect = R2F32P((Min(a.x, b.x) - page.min.x) / page_dim.x, (Min(a.y, b.y) - page.min.y) / page_dim.y,
                                                        (Max(a.x, b.x) - page.min.x) / page_dim.x, (Max(a.y, b.y) - page.min.y) / page_dim.y);
         }
      }
   } else {
      g_edit_screen_view.is_drawing = 0;
   }
   UIBuild_EndClip();

   //- bgz: the row of small slides - a press goes to the slide - and the +
   // that adds one after the slide showing
   S64 thumb_hot = -1;
   B32 add_hot = 0;
   if (interactive) {
      for (U64 i = 0; i < deck->slide_count; i += 1) {
         Rng2F32 rect = _EditScreen_ThumbRect(layout, deck->slide_count, app_state->slide_idx, i);
         if (rect.max.x > rect.min.x) {
            UI_Signal signal = UI_SignalFromBox(UIBuild_RectBox(UI_BoxFlag_MouseClickable, rect, "###edit thumb %llu", (unsigned long long)i));
            if (UI_Hovering(signal)) {
               thumb_hot = (S64)i;
            }
            if (signal.f & UI_SignalFlag_LeftPressed) {
               StateOp_EditScreen_GoToSlide(ops)->slide_idx = i;
            }
            // A right-click goes to it too, and opens the menu of the slide
            // itself there: new after it, duplicate, delete, board.
            if (signal.f & UI_SignalFlag_RightPressed) {
               StateOp_EditScreen_GoToSlide(ops)->slide_idx = i;
               g_edit_screen_view.menu_open = 1;
               g_edit_screen_view.menu_pos = Core_WM_MouseFromWindow(FR_MainWindow()->os_window);
               g_edit_screen_view.menu_has_piece = 0;
               g_edit_screen_view.menu_has_text = 0;
               g_edit_screen_view.menu_on_thumb = 1;
            }
         }
      }
      if (layout->add_slide.max.x > layout->add_slide.min.x) {
         UI_Signal signal = UI_SignalFromBox(UIBuild_RectBox(UI_BoxFlag_MouseClickable, layout->add_slide, "###edit add slide"));
         add_hot = UI_Hovering(signal);
         if (signal.f & UI_SignalFlag_LeftPressed) {
            StateOp_EditScreen_AddSlide(ops);
         }
      }

      //- bgz: the preview around the slide, under all of the above: a click
      // there lets go of what is selected, as one on the slide's open space
      UI_Signal around = UI_SignalFromBox(UIBuild_RectBox(UI_BoxFlag_MouseClickable, layout->preview, "###edit preview around"));
      if ((around.f & UI_SignalFlag_LeftPressed) && !g_edit_screen_view.is_drawing) {
         StateOp_EditScreen_Deselect(ops);
      }
   }

   //- bgz: 4: laid out again, for what they did
   if (changed) {
      _EditScreen_LayoutPreview(app_state, layout->page, ui);
   }

   //- bgz: 5: the boxes that are drawn
   String8 caption = {0};
   if (layout->is_board) {
      UIBuild_BeginClip(layout->board);
   }
   if (app_state->slide_idx < deck->slide_count && Dim2F32(layout->page).x > 0) {
      // The box the mouse is over - a picture's, the title's, a block's -
      // with its corners, and what can be done with it said under the slide.
      B32 can_move = Place_BuildLook(app_state, ui, &hover);

      // The slide's videos: each its strip of controls, over the bottom of it.
      for (U64 picture_idx = 0; picture_idx < DECK_MAX_PICTURES; picture_idx += 1) {
         Rng2F32    video_rect = {0};
         Video_Video* video = _EditScreen_PreviewVideo(app_state, layout->page, picture_idx, &video_rect);
         if (video != 0) {
            SlideVideo_BuildStripLook(app_state, video, video_rect, ui, picture_idx, interactive);
         }
      }

      // Lit under the mouse - a wash of the theme's body colour, which shows
      // on a light theme as on a dark one: the one piece a click there would
      // go to.
      if (interactive && hover.hit_idx >= 0 && (U64)hover.hit_idx < g_edit_screen_view.hit_count) {
         Vec4F32 lit = View_ColorsFromTheme(deck->theme).body;
         lit.w = 0.12f;
         UI_SetNextBackgroundColor(lit);
         UIBuild_RectBox(UI_BoxFlag_DrawBackground, g_edit_screen_view.hits[hover.hit_idx].rect, "###edit preview lit");
      }

      // The words: the caret, and the box of the piece it is in
      // (caret\caret.c). The box built below is then a picture's.
      B32 words_have_box = Caret_BuildLook(app_state, ui);

      // A box around the picture the cursor is on the line of. Not after
      // Esc, until the cursor goes somewhere or a piece is clicked. In the
      // words' box's blue (frame.c's "focus").
      //
      // Anywhere on the line, not only in the file's name: a picture just
      // dropped or picked has the cursor at its line's end, past the ")".
      String8 text = Editor_Text(editor);
      U64     line_start = Min(editor->cursor, text.size);
      while (line_start > 0 && text.str[line_start - 1] != '\n') line_start -= 1;
      U64 line_end = Min(editor->cursor, text.size);
      while (line_end < text.size && text.str[line_end] != '\n') line_end += 1;
      for (U64 i = 0; i < g_edit_screen_view.hit_count && !words_have_box && !g_caret_view.focus_hidden; i += 1) {
         View_Hit* hit = &g_edit_screen_view.hits[i];
         B32       is_on_line = (hit->text_range.min >= line_start && hit->text_range.min <= line_end);
         if (is_on_line || (editor->cursor >= hit->text_range.min && editor->cursor <= hit->text_range.max)) {
            UI_ColorTag(Str8Lit("focus")) {
               UIBuild_Edge(hit->rect, Max(1.0f, (F32)(S32)(1.5f * ui)), UI_ColorFromSlot(UI_ColorSlot_Border), "###edit preview focus %llu",
                            (unsigned long long)i);
            }
         }
      }

      // A text box being drawn: its outline, where the mouse has it. One
      // that picks what it touches (Ctrl) is washed as well.
      if (g_edit_screen_view.is_drawing && g_edit_screen_view.draw_is_box) {
         Vec2F32 a = g_edit_screen_view.draw_from;
         Vec2F32 b = g_edit_screen_view.draw_to;
         UI_ColorTag(Str8Lit("focus")) {
            if (g_edit_screen_view.draw_picks) {
               Vec4F32 wash = UI_ColorFromSlot(UI_ColorSlot_Border);
               wash.w = 0.15f;
               UI_SetNextBackgroundColor(wash);
               UIBuild_RectBox(UI_BoxFlag_DrawBackground, R2F32P(Min(a.x, b.x), Min(a.y, b.y), Max(a.x, b.x), Max(a.y, b.y)),
                               "###edit drawn wash");
            }
            UIBuild_Edge(R2F32P(Min(a.x, b.x), Min(a.y, b.y), Max(a.x, b.x), Max(a.y, b.y)), Max(1.0f, (F32)(S32)(1.5f * ui)),
                         UI_ColorFromSlot(UI_ColorSlot_Border), "###edit drawn box");
         }
      }

      // A piece picked whole: its corners, in the same blue, as a
      // presentation program shows a box picked - and what Delete does is
      // said under the slide.
      B32 has_picked = 0;
      for (U64 i = 0; i < g_edit_screen_view.box_count; i += 1) {
         View_Box* box = &g_edit_screen_view.boxes[i];
         if (EditScreen_PieceIsPicked(app_state, box->kind, box->idx) && Place_BoxesAreGood(app_state)) {
            has_picked = 1;
            F32 half = (F32)(S32)(4.0f * ui);
            F32 edge = Max(1.0f, (F32)(S32)(1.5f * ui));
            Vec2F32 corners[4] = {box->rect.min, V2F32(box->rect.max.x, box->rect.min.y), V2F32(box->rect.min.x, box->rect.max.y),
                                  box->rect.max};
            UI_ColorTag(Str8Lit("focus")) {
               UIBuild_Edge(box->rect, edge, UI_ColorFromSlot(UI_ColorSlot_Border), "###edit picked edge %llu", (unsigned long long)i);
               for (U64 k = 0; k < ArrayCount(corners); k += 1) {
                  UI_SetNextBackgroundColor(UI_ColorFromSlot(UI_ColorSlot_Border));
                  UIBuild_RectBox(UI_BoxFlag_DrawBackground,
                                  R2F32P(corners[k].x - half, corners[k].y - half, corners[k].x + half, corners[k].y + half),
                                  "###edit picked corner %llu %llu", (unsigned long long)i, (unsigned long long)k);
               }
            }
         }
      }

      // Right at the words a drag selects them (place\place.c): said there,
      // and while it does, instead of how the box is moved.
      B32 is_at_words = (g_place_view.drag.state == Place_DragState_Selecting ||
                         (can_move && hover.has_piece && hover.corner == 0 &&
                          Place_IsAtWords(hover.kind, hover.idx, Core_WM_MouseFromWindow(FR_MainWindow()->os_window))));
      if (g_edit_screen_view.is_drawing && g_edit_screen_view.draw_is_box) {
         caption = g_edit_screen_view.draw_picks ? Str8Lit("Let go to select what the box touches") : Str8Lit("Let go to make the text box");
      } else if (is_at_words) {
         caption = Str8Lit("Drag across the words to select them      Right-click what is selected to colour or size it");
      } else if (has_picked && !can_move) {
         caption = layout->is_board ? Str8Lit("Ctrl+Shift+N moves it to a slide of its own      Delete takes it out      Esc lets go of it")
                                    : Str8Lit("Delete takes it out      Click its words to type in them      Esc lets go of it");
      } else if (can_move && has_picked && hover.has_piece && EditScreen_PieceIsPicked(app_state, hover.kind, hover.idx)) {
         caption = Str8Lit("Drag to move it      A handle resizes it      Delete takes it out      Right-click for more");
      } else if (open_space_hot && layout->is_board) {
         caption = Str8Lit("A board      Double-click for a text box      Drag selects      Wheel moves it, Ctrl+wheel or Ctrl +/- zooms, the middle button drags it");
      } else if (open_space_hot) {
         caption = Str8Lit("Double-click for a text box      Drag selects what the box touches      Ctrl+drag draws a text box");
      } else if (can_move) {
         caption = Str8Lit("Drag to move it      Shift lines it up      A handle resizes it      Right-click for more");
      } else if (layout->is_board && !open_space_hot && !can_move) {
         caption = Str8Lit("A board: not shown when presenting      Select pieces, then Ctrl+Shift+N makes a slide of them");
      } else if (deck->slides[app_state->slide_idx].pictures_passed_over != 0) {
         // A picture line typed past the most a slide can have: not on the
         // slide, which should not go unsaid.
         caption = PushStr8F(UI_BuildArena(), "Slide %llu of %llu      Only the first %d pictures are shown",
                             (unsigned long long)(app_state->slide_idx + 1), (unsigned long long)deck->slide_count, DECK_MAX_PICTURES);
      } else {
         caption = PushStr8F(UI_BuildArena(), "Slide %llu of %llu      Alt+Left / Alt+Right moves it",
                             (unsigned long long)(app_state->slide_idx + 1), (unsigned long long)deck->slide_count);
      }
   }

   UIBuild_EndClip();

   //- bgz: the caption, under the slide
   if (caption.size != 0) {
      UI_SetNextColorTag(Str8Lit("dim"));
      UI_SetNextTextAlignment(UI_TextAlign_Center);
      UI_SetNextFontSize(UIBuild_FontSize(layout->ui_px));
      UI_Box* box = UIBuild_RectBox(UI_BoxFlag_DrawText, layout->caption, "###edit caption");
      UI_BoxEquipDisplayString(box, caption);
   }

   //- bgz: the row of small slides, the one showing with a frame around it,
   // and one under the mouse with a fainter one
   UI_ColorTag(Str8Lit("thumb")) for (U64 i = 0; i < deck->slide_count; i += 1) {
      Rng2F32 rect = _EditScreen_ThumbRect(layout, deck->slide_count, app_state->slide_idx, i);
      if (rect.max.x > rect.min.x) {
         _EditScreen_Thumb* thumb = PushArray(UI_BuildArena(), _EditScreen_Thumb, 1);
         thumb->app_state = app_state;
         thumb->slide_idx = i;
         thumb->rect = rect;
         thumb->frame = (F32)(S32)(2.0f * ui);
         thumb->has_frame = (i == app_state->slide_idx || (S64)i == thumb_hot);
         UI_Box* box = UIBuild_RectBox(0, rect, "###edit thumb look %llu", (unsigned long long)i);
         box->border_color = (i == app_state->slide_idx) ? UI_ColorFromSlot(UI_ColorSlot_Border) : UI_ThemeColor(Str8Lit("hot"), UI_ColorSlot_Border);
         UI_BoxEquipCustomDraw(box, _EditScreen_DrawThumb, thumb);
      }
   }

   //- bgz: the + that adds a slide
   if (layout->add_slide.max.x > layout->add_slide.min.x) {
      _EditScreen_Plus* plus = PushArray(UI_BuildArena(), _EditScreen_Plus, 1);
      plus->rect = layout->add_slide;
      plus->half = Max(1.0f, (F32)(S32)(1.5f * ui));
      UI_Box* box = UIBuild_RectBox(0, layout->add_slide, "###edit add slide look");
      box->background_color = UI_ThemeColor(add_hot ? Str8Lit("add hot") : Str8Lit("add"), UI_ColorSlot_Background);
      box->text_color = UI_ThemeColor(add_hot ? Str8Lit("add hot") : Str8Lit("add"), UI_ColorSlot_Text);
      UI_BoxEquipCustomDraw(box, _EditScreen_DrawPlus, plus);
   }

   //- bgz: the slide, under all that is over it
   if (Dim2F32(layout->page).x > 0) {
      if (deck->slide_count == 0) {
         // No slides yet: how to make the first.
         String8 lines[] = {
             Str8Lit("No slides yet"),
             Str8Lit("Type  # Title  to start one, or click a line under Format"),
         };
         F32     scale = View_ScaleFromDim(Dim2F32(layout->page));
         F32     sizes[] = {44.0f * scale, 24.0f * scale};
         Vec2F32 page_dim = Dim2F32(layout->page);
         F32     y = layout->page.min.y + page_dim.y * 0.5f - Text_LineHeight(app_state->fonts.bold, sizes[0]);
         for (U64 i = 0; i < ArrayCount(lines); i += 1) {
            FNT_Tag font = (i == 0) ? app_state->fonts.bold : app_state->fonts.regular;
            F32     line_h = Text_LineHeight(font, sizes[i]);
            UI_SetNextFont(font);
            UI_SetNextFontSize(UIBuild_FontSize(sizes[i]));
            UI_SetNextTextAlignment(UI_TextAlign_Center);
            UI_SetNextColorTag((i == 0) ? Str8Lit("") : Str8Lit("dim"));
            UI_Box* box = UIBuild_RectBox(UI_BoxFlag_DrawText, R2F32P(layout->page.min.x, y, layout->page.max.x, y + line_h),
                                          "###edit no slides %llu", (unsigned long long)i);
            UI_BoxEquipDisplayString(box, lines[i]);
            y += line_h * 1.3f;
         }
      }

      _EditScreen_Slide* slide = PushArray(UI_BuildArena(), _EditScreen_Slide, 1);
      slide->app_state = app_state;
      slide->page = layout->page;
      slide->board = layout->board;
      slide->is_board = layout->is_board;
      slide->edge = Max(1.0f, (F32)(S32)(1.0f * ui));
      UI_Box* box = UIBuild_RectBox(0, layout->board, "###edit slide");
      UI_BoxEquipCustomDraw(box, _EditScreen_DrawSlide, slide);
   }

   //- bgz: the preview's background, with a line where the text ends and
   // the preview begins
   UI_SetNextColorTag(Str8Lit("divider"));
   UIBuild_RectBox(UI_BoxFlag_DrawBackground, R2F32P(layout->preview.min.x, 0, layout->preview.min.x + 1.0f, layout->preview.max.y),
                   "###edit preview divider");
   UI_SetNextColorTag(Str8Lit("preview"));
   UIBuild_RectBox(UI_BoxFlag_DrawBackground, layout->preview, "###edit preview");
}

typedef struct _EditScreen_Pane _EditScreen_Pane;
struct _EditScreen_Pane {
   Editor_Editor* editor;
   Arena*     arena; // the frame's, for the rows it lays out
   Editor_Box     box;
};

// The part of the text that is the block of words the cursor is in - a
// slide's body, or what an @box line begins, to the next - for the editor
// to draw a line around: what is typed there is in that block, and an @size
// or @color line there is that block's. Its lines with something in them,
// and the cursor's. Zero when the cursor is in no block: on a title, or in
// a deck with no slide.
PRIVATE Rng1U64
_EditScreen_BlockRange(const App_State* app_state) {
   Rng1U64        result = {0};
   Editor_Editor* editor = app_state->editor;
   Deck_Deck*     deck = app_state->deck;
   if (editor == 0 || deck == 0 || deck->slide_count == 0 || app_state->parsed_edit_count != editor->edit_count) {
      return result;
   }
   String8     text = Editor_Text(editor);
   U64         cursor = editor->cursor;
   U64         slide_idx = Deck_SlideFromTextPos(deck, cursor);
   Deck_Slide* slide = &deck->slides[slide_idx];
   U64         slide_end = (slide_idx + 1 < deck->slide_count) ? Min(deck->slides[slide_idx + 1].text_pos, text.size) : text.size;

   for (U64 i = 0; i < slide->box_count; i += 1) {
      U64 start = Min(slide->boxes[i].text_pos, text.size);
      U64 end = (i + 1 < slide->box_count) ? Min(slide->boxes[i + 1].text_pos, text.size) : slide_end;
      if (i == 0) {
         // The slide's first line - its title, or --- or @slide - is not the
         // body's, nor is anything down to the title's line.
         if (slide->title_range.max != 0) {
            start = Clamp(start, slide->title_range.max, end);
         }
         while (start < end && text.str[start] != '\n') start += 1;
         if (start < end) start += 1;
      }
      if (cursor < start || cursor >= end + (end == text.size ? 1 : 0)) {
         continue;
      }

      // Without the empty lines at its ends - but with the cursor's line,
      // empty or not: a line begun under an @box is in the block already.
      U64 min = start;
      U64 max = end;
      while (min < max && (text.str[min] == '\n' || text.str[min] == ' ')) min += 1;
      while (max > min && (text.str[max - 1] == '\n' || text.str[max - 1] == ' ')) max -= 1;
      U64 line_start = Editor_LineStart(editor, cursor);
      U64 line_end = Editor_LineEnd(editor, cursor);
      if (min >= max) {
         min = line_start;
         max = line_end;
      }
      min = Editor_LineStart(editor, Min(min, line_start));
      max = Max(max, line_end);
      // Something to be a row, for a line with nothing in it yet.
      result = R1U64(min, Max(max, min + 1));
      break;
   }
   return result;
}

// The text, as the editor draws it.
PRIVATE void
_EditScreen_DrawPane(UI_Box* box, void* user_data) {
   UnusedVariable(box);
   _EditScreen_Pane* pane = (_EditScreen_Pane*)user_data;
   Editor_Draw(pane->editor, pane->arena, pane->box);
}

void
EditScreen_Build(const App_State* app_state, StateOp_List* ops, Vec2F32 window_dim, B32 interactive) {
   Editor_Editor*    editor = app_state->editor;
   const Text_Fonts* fonts = &app_state->fonts;
   _EditScreen_Layout layout = _EditScreen_LayoutFromWindowDim(app_state, window_dim);
   F32          ui = layout.ui;
   F32          pad = 12.0f * ui;
   F32          left_w = Dim2F32(layout.status).x;
   B32          shows_pictures = (app_state->edit_screen.show_format && app_state->edit_screen.show_pictures);
   Temp         scratch = ScratchBegin(0, 0);

   // What a click asked for, pushed as ops once everything is built.
   B32 toggle_format = 0;
   S64 format_picked = -1;
   S64 picture_picked = -1;
   B32 size_picked = 0;
   S32 size_direction = 0; // as TextStyle_StepSize's
   S64 color_picked = -1;  // as TextStyle_SetColor's named_idx
   S64 align_picked = -1;  // as TextStyle_SetAlign's align

   UI_BoxFlags click_flags = interactive ? UI_BoxFlag_Clickable : 0;

   B32 shows_text = !app_state->edit_screen.hide_text;

   //- bgz: the list under an @ line being typed (complete\complete.c).
   // Built first: over everything.
   Complete_Build(app_state, layout.editor_box, window_dim, ui, layout.ui_px);

   //- bgz: the dividers: a strip over the edge between the left side and
   // the preview, and one over the Format panel's top edge, each dragged to
   // give one side more room and the other less. Built first: over what is
   // under them, and asked first. A double click puts one back where the
   // layout has it itself. They are the screen's own, written with no op.
   if (shows_text && interactive) {
      F32     grip = _EDIT_SCREEN_SPLIT_GRIP * ui;
      Vec2F32 mouse = Core_WM_MouseFromWindow(FR_MainWindow()->os_window);

      {
         F32     x = layout.preview.min.x;
         UI_Box* box = UIBuild_RectBox(UI_BoxFlag_MouseClickable, R2F32P(x - grip * 0.5f, 0, x + grip * 0.5f, window_dim.y), "###edit split x");
         box->hover_cursor = WM_Cursor_LeftRight;
         UI_Signal signal = UI_SignalFromBox(box);
         B32       is_held = UI_Dragging(signal);
         if (UI_DoubleClicked(signal)) {
            g_edit_screen_view.split_x = 0;
         } else if (is_held && window_dim.x > 0) {
            g_edit_screen_view.split_x = Clamp(0.01f, mouse.x / window_dim.x, 0.99f);
         }
         if (is_held || UI_Hovering(signal)) {
            // A line down the edge, to show what is held.
            UI_Box* line = UIBuild_RectBox(UI_BoxFlag_DrawBackground, R2F32P(x - 1.0f, 0, x + 1.0f, window_dim.y), "###edit split x line");
            line->background_color = V4F32(0.35f, 0.60f, 1.0f, is_held ? 0.9f : 0.5f);
         }
      }

      if (app_state->edit_screen.show_format) {
         F32     y = layout.format_header.min.y;
         F32     right = layout.preview.min.x - grip * 0.5f;
         UI_Box* box = UIBuild_RectBox(UI_BoxFlag_MouseClickable, R2F32P(0, y - grip * 0.5f, right, y + grip * 0.5f), "###edit split format");
         box->hover_cursor = WM_Cursor_UpDown;
         UI_Signal signal = UI_SignalFromBox(box);
         B32       is_held = UI_Dragging(signal);
         if (UI_DoubleClicked(signal)) {
            g_edit_screen_view.split_format = 0;
         } else if (is_held && window_dim.y > 0) {
            // The mouse is at the header's top: the lines have what is
            // from under the header to the status line.
            F32 rows_h = layout.status.min.y - Dim2F32(layout.format_header).y - mouse.y;
            g_edit_screen_view.split_format = Clamp(0.01f, rows_h / window_dim.y, 0.99f);
         }
         if (is_held || UI_Hovering(signal)) {
            UI_Box* line = UIBuild_RectBox(UI_BoxFlag_DrawBackground, R2F32P(0, y - 1.0f, right, y + 1.0f), "###edit split format line");
            line->background_color = V4F32(0.35f, 0.60f, 1.0f, is_held ? 0.9f : 0.5f);
         }
      }
   }

   //- bgz: the text: a box the editor draws in, whose mouse is the editor's
   // - a press, a drag, the wheel. Its keys are EditScreen_Input's.
   if (shows_text) {
      _EditScreen_Pane* pane = PushArray(UI_BuildArena(), _EditScreen_Pane, 1);
      pane->editor = editor;
      pane->arena = app_state->frame_arena;
      pane->box = layout.editor_box;
      pane->box.frame = _EditScreen_BlockRange(app_state);
      UI_Box* box = UIBuild_RectBox(interactive ? (UI_BoxFlag_MouseClickable | UI_BoxFlag_Scroll) : 0, layout.editor_box.rect, "###edit text");
      UI_BoxEquipCustomDraw(box, _EditScreen_DrawPane, pane);
      box->hover_cursor = WM_Cursor_IBar; // the bar that text is typed at
      if (interactive) {
         UI_Signal signal = UI_SignalFromBox(box);
         if (signal.f & UI_SignalFlag_LeftPressed) {
            EditScreen_TextPressOpParams* press = StateOp_EditScreen_TextPress(ops);
            press->box = layout.editor_box;
            press->pos = UI_DragStartMouse();
            press->keeps_mark = !!(signal.event_flags & WM_Modifier_Shift);
         } else if (UI_Dragging(signal)) {
            // Over the box or not, until the button comes up. The window's
            // mouse: the UI's is off the window when the window is not in
            // front and the mouse has not moved for a moment.
            EditScreen_TextDragOpParams* drag = StateOp_EditScreen_TextDrag(ops);
            drag->box = layout.editor_box;
            drag->pos = Core_WM_MouseFromWindow(FR_MainWindow()->os_window);
         }
         if (signal.scroll.y != 0) {
            EditScreen_TextWheelOpParams* wheel = StateOp_EditScreen_TextWheel(ops);
            wheel->box = layout.editor_box;
            wheel->notches = (F32)signal.scroll.y / UIBUILD_SCROLL_PER_NOTCH;
         }
      }
   }

   UI_Box* column = 0;
   if (shows_text) {
      UI_SetNextRect(R2F32P(0, layout.format_header.min.y, left_w, layout.status.max.y));
      UI_SetNextChildLayoutAxis(Axis2_Y);
      UI_SetNextColorTag(Str8Lit("panel"));
      column = UI_BuildBoxFromStringf(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clip, "###edit format column");
   }

   //- bgz: with the left side away, a notice is over the top of the
   // preview, where there is room above the slide
   if (!shows_text) {
      String8 notice = FR_CurrentNotice(app_state);
      if (notice.size != 0) {
         F32 notice_w = Text_Width(fonts->regular, layout.ui_px, notice);
         UIBuild_Words(fonts->regular, layout.ui_px, V2F32((window_dim.x - notice_w) * 0.5f, 6.0f * ui),
                       UI_ThemeColor(Str8Lit("notice"), UI_ColorSlot_Text), notice, "###edit notice");
      }
   }

   if (shows_text) UI_Parent(column) UI_FontSize(UIBuild_FontSize(layout.ui_px)) {
      //- bgz: the header
      {
         String8 left = Str8Lit("Format: what can be written (click or F1 to open)");
         String8 right = Str8Lit("F1");
         if (shows_pictures) {
            left = Str8Lit("Pictures: click one to put it on this slide");
            right = Str8Lit("Esc closes");
         } else if (app_state->edit_screen.show_format) {
            left = Str8Lit("Format: click a line to write it into the text");
            right = Str8Lit("F1 closes");
         }

         UI_SetNextPrefWidth(UI_Px(left_w, 1));
         UI_SetNextPrefHeight(UI_Px(Dim2F32(layout.format_header).y, 1));
         UI_SetNextChildLayoutAxis(Axis2_X);
         UI_SetNextColorTag(Str8Lit("header"));
         UI_Box* header = UI_BuildBoxFromStringf(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clip | click_flags,
                                                 "###edit format header");
         UI_Parent(header) {
            _EditScreen_BuildBarText(pad, Str8Lit(""), left, fonts->bold, right);
         }
         if (interactive) {
            UI_Signal signal = UI_SignalFromBox(header);
            if (UI_Hovering(signal)) {
               // Asked by its own tag: the tags pushed here are the column's.
               header->background_color = UI_ThemeColor(Str8Lit("header hot"), UI_ColorSlot_Background);
            }
            toggle_format = UI_Clicked(signal);
         }
      }

      //- bgz: the rows: the format's lines, or the list of pictures
      if (app_state->edit_screen.show_format) {
         F32 rows_h = Dim2F32(layout.format_rows).y;
         F32 row_h = layout.format_row_h;
         F32 edge = 4.0f * ui; // above the first row and below the last

         UI_SetNextPrefWidth(UI_Px(left_w, 1));
         UI_SetNextPrefHeight(UI_Px(rows_h, 1));
         UI_SetNextChildLayoutAxis(Axis2_Y);
         UI_Box* rows_box = UI_BuildBoxFromStringf(UI_BoxFlag_Clip, "###edit format rows");

         UI_Parent(rows_box) UI_ColorTag(Str8Lit("row")) {
            UI_Spacer(UI_Px(edge, 1));

            if (shows_pictures && g_edit_screen_view.pictures.count == 0) {
               UI_SetNextPrefWidth(UI_Px(left_w, 1));
               UI_SetNextPrefHeight(UI_Px(row_h, 1));
               UI_Row {
                  _EditScreen_BuildBarText(pad, Str8Lit("dim"),
                                     Str8Lit("No pictures in the deck's folder yet. Drop one on the window to add it."),
                                     UI_TopFont(), Str8Zero());
               }
            } else if (shows_pictures) {
               //- bgz: the names of the folder's pictures, however many there are
               UI_ScrollRowsFlags scroll_flags = UI_ScrollRowsFlag_RowClicks;
               UI_ScrollRowsFrame frame = UI_ScrollRowsBegin(&g_edit_screen_view.pictures_scroll,
                                                             V2F32(left_w, Max(rows_h - edge * 2.0f, row_h)),
                                                             (S64)g_edit_screen_view.pictures.count, row_h, 0, scroll_flags,
                                                             "###edit pictures");
               UI_ScrollRowsEnd(&g_edit_screen_view.pictures_scroll, &frame, 0, scroll_flags);
               UI_Parent(frame.rows_box) {
                  for (S64 i = frame.first_row; i < frame.last_row; i += 1) {
                     UI_Box* row = UI_ListRow(row_h, 0, UI_BoxFlag_DrawBackground | click_flags, "###edit picture %lld", i);
                     UI_Parent(row) {
                        _EditScreen_BuildBarText(pad, Str8Lit("picture"), g_edit_screen_view.pictures.v[i], fonts->mono, Str8Zero());
                     }
                     if (interactive) {
                        UI_Signal signal = UI_SignalFromBox(row);
                        if (UI_Hovering(signal)) {
                           row->background_color = UI_ThemeColor(Str8Lit("hot"), UI_ColorSlot_Background);
                        }
                        if (UI_Clicked(signal)) {
                           picture_picked = i;
                        }
                     }
                  }
               }
            } else {
               //- bgz: the format's lines. What each does starts where the
               // longest way of writing one ends.
               F32 syntax_w = 0;
               for (U64 i = 0; i < ArrayCount(_edit_screen_format_rows); i += 1) {
                  syntax_w = Max(syntax_w, Text_Width(fonts->mono, layout.ui_px, _edit_screen_format_rows[i].syntax));
               }

               // A list that scrolls, for a short window, where they do not
               // all fit (_EditScreen_LayoutFromWindowDim). With room for all, it
               // has no bar and does not move.
               UI_ScrollRowsFlags scroll_flags = UI_ScrollRowsFlag_RowClicks;
               UI_ScrollRowsFrame frame = UI_ScrollRowsBegin(&g_edit_screen_view.format_scroll,
                                                             V2F32(left_w, Max(rows_h - edge * 2.0f, row_h)),
                                                             (S64)ArrayCount(_edit_screen_format_rows), row_h, 0, scroll_flags,
                                                             "###edit format lines");
               UI_ScrollRowsEnd(&g_edit_screen_view.format_scroll, &frame, 0, scroll_flags);

               UI_Parent(frame.rows_box) for (S64 i = frame.first_row; i < frame.last_row; i += 1) {
                  _EditScreen_FormatRow* format_row = &_edit_screen_format_rows[i];

                  // The theme's and the layout's rows say what there is now.
                  // On the frame arena: a label's words are needed until the
                  // frame is drawn.
                  String8 what = format_row->what;
                  if (format_row->action == _EditScreen_FormatAction_Theme) {
                     what = PushStr8F(app_state->frame_arena, "the deck's colours: %S. Click for the next",
                                      Deck_ThemeName(app_state->deck->theme));
                  } else if (format_row->action == _EditScreen_FormatAction_Layout) {
                     Deck_Deck* deck = app_state->deck;
                     String8    now = (app_state->slide_idx < deck->slide_count)
                                          ? Deck_LayoutName(deck->slides[app_state->slide_idx].layout)
                                          : Deck_LayoutName(Deck_Layout_PictureRight);
                     what = PushStr8F(app_state->frame_arena, "this slide's layout: %S. Click for the next", now);
                  } else if (format_row->action == _EditScreen_FormatAction_Size) {
                     what = TextStyle_Describe(app_state->frame_arena, app_state, 0);
                  } else if (format_row->action == _EditScreen_FormatAction_Color) {
                     what = TextStyle_Describe(app_state->frame_arena, app_state, 1);
                  } else if (format_row->action == _EditScreen_FormatAction_Align) {
                     what = TextStyle_DescribeAlign(app_state->frame_arena, app_state);
                  }
                  UI_Box* row = UI_ListRow(row_h, 0, UI_BoxFlag_DrawBackground | click_flags, "###edit format row %lld", i);
                  UI_Parent(row) UI_PrefHeight(UI_Pct(1, 1)) {
                     UI_Spacer(UI_Px(pad, 1));
                     UI_SetNextPrefWidth(UI_Px(syntax_w, 1));
                     UI_SetNextFont(fonts->mono);
                     UI_SetNextColorTag(Str8Lit("syntax"));
                     UI_Label(format_row->syntax);
                     UI_Spacer(UI_Px(18.0f * ui, 1));
                     UI_SetNextPrefWidth(UI_Pct(1, 0));
                     UI_SetNextColorTag(Str8Lit("dim"));
                     UI_Label(what);

                     //- bgz: the size's and the colour's rows: what there is
                     // to click, at the row's right end. Their clicks are
                     // taken here, before the row's own, which is under them.
                     if (format_row->action == _EditScreen_FormatAction_Size) {
                        String8 names[] = {Str8Lit("smaller"), Str8Lit("larger"), Str8Lit("usual")};
                        S32     directions[] = {-1, +1, 0};
                        B32     is_usual = TextStyle_SizeIsUsual(app_state);
                        UI_Spacer(UI_Px(6.0f * ui, 1));
                        for (U64 k = 0; k < ArrayCount(names); k += 1) {
                           if (_EditScreen_BuildRowButton(names[k], is_usual && directions[k] == 0, row_h, ui, interactive,
                                                    "###edit size %llu", (unsigned long long)k)) {
                              size_picked = 1;
                              size_direction = directions[k];
                           }
                        }
                        UI_Spacer(UI_Px(pad - 6.0f * ui, 1));
                     } else if (format_row->action == _EditScreen_FormatAction_Color) {
                        // The squares as large as the row leaves room for,
                        // so that all of them and the theme's fit in a narrow
                        // window too: the row's width less what is before
                        // them, the theme's word and the room at the end.
                        F32 theme_w = Text_Width(fonts->regular, layout.ui_px, Str8Lit("theme's")) + 14.0f * ui + 6.0f * ui;
                        F32 room = left_w - pad - syntax_w - 18.0f * ui - 6.0f * ui - theme_w - pad;
                        F32 each = room / (F32)DECK_NAMED_COLOR_COUNT; // a square and the gap after it
                        F32 gap = Clamp(2.0f * ui, (F32)(S32)(each * 0.25f), 6.0f * ui);
                        F32 side = (F32)(S32)Clamp(6.0f * ui, each - gap, row_h * 0.62f);
                        UI_Spacer(UI_Px(6.0f * ui, 1));
                        for (U64 k = 0; k < DECK_NAMED_COLOR_COUNT; k += 1) {
                           if (_EditScreen_BuildSwatch(Deck_NamedColorFromIdx(k).color, TextStyle_ColorIsNow(app_state, k), side, gap, row_h,
                                                 ui, interactive, "###edit color %llu", (unsigned long long)k)) {
                              color_picked = (S64)k;
                           }
                        }
                        if (_EditScreen_BuildRowButton(Str8Lit("theme's"), TextStyle_ColorIsNow(app_state, DECK_NAMED_COLOR_COUNT), row_h,
                                                 ui, interactive, "###edit color theme")) {
                           color_picked = DECK_NAMED_COLOR_COUNT;
                        }
                        UI_Spacer(UI_Px(pad - 6.0f * ui, 1));
                     } else if (format_row->action == _EditScreen_FormatAction_Align) {
                        String8 names[] = {Str8Lit("left"), Str8Lit("center"), Str8Lit("right"), Str8Lit("usual")};
                        U64     aligns[] = {Deck_Align_Left, Deck_Align_Center, Deck_Align_Right, Deck_Align_COUNT};
                        UI_Spacer(UI_Px(6.0f * ui, 1));
                        for (U64 k = 0; k < ArrayCount(names); k += 1) {
                           if (_EditScreen_BuildRowButton(names[k], TextStyle_AlignIsNow(app_state, aligns[k]), row_h, ui, interactive,
                                                    "###edit align %llu", (unsigned long long)k)) {
                              align_picked = (S64)aligns[k];
                           }
                        }
                        UI_Spacer(UI_Px(pad - 6.0f * ui, 1));
                     }
                  }
                  if (interactive) {
                     UI_Signal signal = UI_SignalFromBox(row);
                     if (UI_Hovering(signal)) {
                        row->background_color = UI_ThemeColor(Str8Lit("hot"), UI_ColorSlot_Background);
                     }
                     if (UI_Clicked(signal)) {
                        format_picked = i;
                     }
                  }
               }
            }
         }
      }

      //- bgz: the status line: a notice if one is up, else the file and keys
      {
         UI_SetNextPrefWidth(UI_Px(left_w, 1));
         UI_SetNextPrefHeight(UI_Px(Dim2F32(layout.status).y, 1));
         UI_SetNextChildLayoutAxis(Axis2_X);
         UI_SetNextColorTag(Str8Lit("panel_bar"));
         UI_Box* status = UI_BuildBoxFromStringf(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clip, "###edit status");
         UI_Parent(status) {
            String8 notice = FR_CurrentNotice(app_state);
            String8 find_line = Vim_FindLine(scratch.arena, app_state);
            if (find_line.size != 0) {
               // A / being typed (vim\vim.c), over a notice too.
               _EditScreen_BuildBarText(pad, Str8Lit(""), find_line, UI_TopFont(), Str8Lit("Return keeps it    Esc goes back"));
            } else if (notice.size != 0) {
               _EditScreen_BuildBarText(pad, Str8Lit("notice"), notice, UI_TopFont(), Str8Zero());
            } else {
               String8 name = Str8SkipLastSlash(Str8(editor->file.str, editor->file.size));
               String8 left = PushStr8F(scratch.arena, "%S%s", name, Editor_HasUnsavedChanges(editor) ? "  (not saved)" : "");
               // The mode the text's keys are in (vim\vim.c), before the name.
               UI_PrefHeight(UI_Pct(1, 1)) {
                  UI_Spacer(UI_Px(pad, 1));
                  UI_SetNextPrefWidth(UI_TextDim(1, 1));
                  UI_SetNextColorTag(Vim_ModeTag(app_state));
                  UI_SetNextFont(fonts->bold);
                  UI_Label(Vim_ModeName(app_state));
               }
               _EditScreen_BuildBarText(pad, Str8Lit(""), left, UI_TopFont(), Str8Lit("Ctrl+O open    Ctrl+S save    F5 present"));
            }
         }
      }
   }

   //- bgz: what was clicked: its op, run at the start of the next frame
   if (toggle_format) {
      StateOp_EditScreen_ToggleFormat(ops);
   }
   if (picture_picked >= 0 && (U64)picture_picked < g_edit_screen_view.pictures.count) {
      StateOp_EditScreen_PutPicture(ops)->name = PushStr8Copy(ops->arena, g_edit_screen_view.pictures.v[picture_picked]);
   }
   if (format_picked >= 0) {
      StateOp_EditScreen_FormatRow(ops)->row_idx = (U64)format_picked;
   }
   // The words the cursor is in, sized and coloured (text_style\text_style.c).
   if (size_picked) {
      StateOp_TextStyle_StepSize(ops)->direction = size_direction;
   }
   if (color_picked >= 0) {
      StateOp_TextStyle_SetColor(ops)->named_idx = (U64)color_picked;
   }
   if (align_picked >= 0) {
      StateOp_TextStyle_SetAlign(ops)->align = (U64)align_picked;
   }
   //- bgz: the preview: its slide, and what is over it
   _EditScreen_BuildPreview(app_state, &layout, interactive);

   ScratchEnd(scratch);
}
