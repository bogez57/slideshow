// The caret layer's drawing: the scroll bars, the rooms to click in and the caret. Included by caret.c, never by
// main.c. It reads state and pushes ops.

// A bar's thumb, as the UI draws its own scroll bars' (_UI_DrawScrollThumb,
// ui_basic_widgets.c, which is private to the UI): a rounded bar against the
// right edge, thin, and the bar's whole width under the mouse or held. In the
// box's background colour.
PRIVATE void
_Caret_DrawThumb(UI_Box* box, void* user_data) {
   UnusedVariable(user_data);
   Rng2F32 rect = box->rect;
   F32     full_w = rect.x1 - rect.x0;
   F32     w = Max(2.0f, (4.0f + (full_w - 4.0f) * Max(box->hot_t, box->active_t)) - 2.0f);
   F32     x1 = rect.x1 - 1.0f;

   R_Rect2DInst* inst = Core_D_Rect(R2F32P(x1 - w, rect.y0 + 2.0f, x1, rect.y1 - 2.0f), R2F32(V2F32(0, 0), V2F32(1, 1)), box->background_color);

   for EachEnumVal(Corner, corner) {
      inst->corner_radii[corner] = w * 0.5f;
   }
}

B32
Caret_BuildBars(const App_State* app_state, F32 ui, B32 interactive) {
   B32 result = 0;
   if (!_Caret_RunsAreGood(app_state)) {
      return 0;
   }
   UI_BoxFlags flags = interactive ? (UI_BoxFlag_MouseClickable | UI_BoxFlag_Scroll) : 0;
   // The UI's own scroll bar's look (_Caret_DrawThumb): a thin thumb
   // with no track, the bar's whole width under the mouse or held. In the
   // colour of the slide's words, the one colour sure to show on its theme.
   Vec4F32 color = View_ColorsFromTheme(app_state->deck->theme).body;
   color.w = 0.55f;
   F32 bar_w = 10.0f * ui;

   for (U64 i = 0; i < g_edit_screen_view.box_count; i += 1) {
      View_Box* box = &g_edit_screen_view.boxes[i];
      if (box->kind != Deck_PlaceKind_Text || box->words_height <= 0) {
         continue;
      }
      // The thumb is drawn against the bar's right edge: there, where the
      // view puts it, a gap from the block's room.
      Rng2F32 bar = R2F32P(box->bar_track.max.x + 1.0f - bar_w, box->bar_track.min.y, box->bar_track.max.x + 1.0f,
                           box->bar_track.max.y);
      Rng2F32 thumb_rect = R2F32P(bar.min.x, box->bar_thumb.min.y, bar.max.x, box->bar_thumb.max.y);

      // The thumb first, over the track and asked first.
      UI_Box* thumb = UIBuild_RectBox(flags, thumb_rect, "###caret thumb %llu", (unsigned long long)box->idx);
      thumb->background_color = color;
      UI_BoxEquipCustomDraw(thumb, _Caret_DrawThumb, 0);
      UI_Box* track = UIBuild_RectBox(flags, bar, "###caret bar %llu", (unsigned long long)box->idx);
      if (!interactive) {
         continue;
      }

      //- bgz: a press takes hold of the bar: of its thumb where the mouse
      // is, or, on the track beside the thumb, of the thumb's middle - which
      // then comes to the mouse
      UI_Signal thumb_signal = UI_SignalFromBox(thumb);
      UI_Signal track_signal = UI_SignalFromBox(track);
      UI_Box*   pressed = (thumb_signal.f & UI_SignalFlag_LeftPressed) ? thumb : (track_signal.f & UI_SignalFlag_LeftPressed) ? track : 0;
      if (pressed != 0) {
         Vec2F32 pos = UI_DragStartMouse();
         g_caret_view.bar_drag = 1;
         g_caret_view.bar_block = box->idx;
         g_caret_view.bar_key = pressed->key;
         g_caret_view.bar_grab = (pressed == thumb) ? pos.y - box->bar_thumb.min.y : (box->bar_thumb.max.y - box->bar_thumb.min.y) * 0.5f;
         _Caret_DragBar(app_state, box, pos.y);
         result = 1;
      }
      S16 scroll = thumb_signal.scroll.y + track_signal.scroll.y;
      if (scroll != 0) {
         Caret_ScrollBlock(app_state, box->idx, (F32)scroll / UIBUILD_SCROLL_PER_NOTCH);
         result = 1;
      }
   }
   return result;
}

B32
Caret_BuildRooms(const App_State* app_state, F32 ui, B32 interactive) {
   B32 result = 0;
   if (!interactive || !_Caret_RunsAreGood(app_state)) {
      return 0;
   }
   // Under the pieces' own boxes, which are built before: the room under a
   // block's words, and beside the title's.
   for (U64 i = 0; i < g_edit_screen_view.box_count; i += 1) {
      View_Box* box = &g_edit_screen_view.boxes[i];
      if (box->kind == Deck_PlaceKind_Picture) {
         continue;
      }
      // A block's, no further down than its words: a block with no @place
      // line shares the body's room, and the last of them has all of it
      // down to the bottom margin - where a click then went into the block,
      // far under its words, when it was meant for the slide's open space,
      // to let go of what is picked. As the box drawn around it
      // (Caret_BuildLook). A placed block's box is its room.
      Rng2F32 room_rect = box->room;
      if (box->kind == Deck_PlaceKind_Text) {
         room_rect.max.y = Min(box->room.max.y, Max(box->rect.max.y, room_rect.min.y));
      }
      UI_Box*   room = UIBuild_RectBox(UI_BoxFlag_MouseClickable | UI_BoxFlag_Scroll, Intersect2F32(room_rect, g_edit_screen_view.board),
                                       "###caret room %d %llu", (int)box->kind, (unsigned long long)box->idx);
      // A click here goes to the nearest letter, but the mouse is the bar
      // that text is typed at only right at the words (place\place.c) - and
      // while words are selected by a drag from there, wherever it goes.
      B32 is_selecting = (g_place_view.drag.state == Place_DragState_Selecting);
      room->hover_cursor = (is_selecting || Place_IsAtWords(box->kind, box->idx, Core_WM_MouseFromWindow(FR_MainWindow()->os_window)))
                               ? WM_Cursor_IBar
                               : WM_Cursor_Pointer;
      UI_Signal signal = UI_SignalFromBox(room);
      // The room reaches past the words' own boxes: beside the title's
      // words, and a little to the left of a block's first letters. A press
      // there that is still at the words selects, as one on them does.
      if ((signal.f & UI_SignalFlag_LeftPressed) && !Place_PressWords(app_state, signal, box->kind, box->idx, ui)) {
         g_place_view.click_count = 0;
         Caret_PressRoomOpParams* press = StateOp_Caret_PressRoom(app_state->op_list);
         press->pos = UI_DragStartMouse();
         press->keeps_mark = !!(signal.event_flags & WM_Modifier_Shift);
      }
      result |= !!(signal.f & UI_SignalFlag_LeftPressed);
      result |= Place_SelectHeld(app_state, signal);
      // The menu, as on the piece's words (place\place.c).
      if (signal.f & UI_SignalFlag_RightPressed) {
         EditScreen_OpenMenu(app_state, Core_WM_MouseFromWindow(FR_MainWindow()->os_window), 1, box->kind, box->idx);
      }
      if (signal.scroll.y != 0 && box->kind == Deck_PlaceKind_Text) {
         Caret_ScrollBlock(app_state, box->idx, (F32)signal.scroll.y / UIBUILD_SCROLL_PER_NOTCH);
         result = 1;
      }
   }
   return result;
}

B32
Caret_BuildLook(const App_State* app_state, F32 ui) {
   Deck_Deck*  deck = app_state->deck;
   Editor_Editor*  editor = app_state->editor;
   if (!_Caret_RunsAreGood(app_state) || editor->edit_count != app_state->parsed_edit_count) {
      return 0;
   }
   Deck_Slide*    slide = &deck->slides[app_state->slide_idx];
   _Caret_Place   caret = {0};
   View_Box*      box = _Caret_BoxOfCursor(app_state, g_edit_screen_view.boxes, g_edit_screen_view.box_count, g_edit_screen_view.runs,
                                           g_edit_screen_view.run_count, &caret);
   Deck_PlaceKind kind = caret.kind;
   U64            idx = caret.idx;
   if (box != 0) {
      kind = box->kind;
      idx = box->idx;
   }

   //- bgz: the box and the caret. Not after Esc, until the cursor goes
   // somewhere or a piece is clicked.
   if (g_caret_view.focus_hidden && editor->cursor != g_caret_view.focus_hidden_cursor) {
      g_caret_view.focus_hidden = 0;
   }
   B32 result = 0;
   if (box != 0 && kind != Deck_PlaceKind_Picture && !g_caret_view.focus_hidden) {
      result = 1;

      //- bgz: the caret, on top: solid just after input, then blinking, as
      // the editor's is. In the colour of the words, which shows on the theme.
      // Not in a box picked whole (edit_screen\edit_screen.c): Delete takes all of it out,
      // not a letter at the caret.
      if (caret.is_found && caret.rect.min.y >= box->room.min.y - 1.0f && caret.rect.max.y <= box->room.max.y + 1.0f &&
          !EditScreen_PieceIsPicked(app_state, kind, idx)) {
         U64 since_input_us = NowTimeUS() - editor->last_input_us;
         B32 is_on = (since_input_us < 500000) || ((since_input_us / 500000) % 2 == 0);
         if (is_on) {
            View_Colors colors = View_ColorsFromTheme(deck->theme);
            Vec4F32     color = (kind == Deck_PlaceKind_Title) ? colors.title : colors.body;
            Deck_Look*  look = TextStyle_Of(slide, kind, idx);
            if (look->has_color) {
               color = look->color;
            }
            F32 width = Max((F32)(S32)(1.5f * ui), 1.0f);
            F32 x = (F32)(S32)caret.rect.min.x;
            UI_SetNextBackgroundColor(color);
            UIBuild_RectBox(UI_BoxFlag_DrawBackground, R2F32P(x, caret.rect.min.y, x + width, caret.rect.max.y), "###caret caret");
         }
      }

      UI_ColorTag(Str8Lit("focus")) {
         //- bgz: what is selected, washed in the blue of the box: the part of
         // each run that is in the selection, where the run shows
         String8 text = Editor_Text(editor);
         U64     select_min = Min(editor->cursor, editor->mark);
         U64     select_max = Max(editor->cursor, editor->mark);
         for (U64 i = 0; i < g_edit_screen_view.run_count && select_min != select_max; i += 1) {
            View_Run* run = &g_edit_screen_view.runs[i];
            U64       from = Max(run->text_range.min, select_min);
            U64       to = Min(run->text_range.max, select_max);
            if (from < to) {
               Rng2F32 washed = R2F32P(_Caret_XInRun(text, run, from), run->rect.min.y, _Caret_XInRun(text, run, to), run->rect.max.y);
               // On to the next word of the line, if that is selected too:
               // the space between them, so the wash is not in pieces.
               View_Run* next = (i + 1 < g_edit_screen_view.run_count) ? &g_edit_screen_view.runs[i + 1] : 0;
               if (next != 0 && to == run->text_range.max && select_max > next->text_range.min && next->rect.min.y == run->rect.min.y &&
                   next->kind == run->kind && next->idx == run->idx && next->rect.min.x > washed.max.x) {
                  washed.max.x = next->rect.min.x;
               }
               for (U64 k = 0; k < g_edit_screen_view.box_count; k += 1) {
                  if (g_edit_screen_view.boxes[k].kind == run->kind && g_edit_screen_view.boxes[k].idx == run->idx) {
                     washed = Intersect2F32(washed, g_edit_screen_view.boxes[k].room);
                  }
               }
               if (washed.max.x > washed.min.x && washed.max.y > washed.min.y) {
                  UIBuild_RectBox(UI_BoxFlag_DrawBackground, washed, "###caret wash %llu", (unsigned long long)i);
               }
            }
         }

         //- bgz: a thin box around the room its words have, in a blue that
         // is the same on every theme: it is the editor's mark, not part of
         // the slide. Just outside the room, where the words wrap - and so
         // beside, not a little way off, the outline the mouse's box has
         // (place\place.c), which is just inside it: one line, not two side
         // by side.
         F32     thick = Max(1.0f, (F32)(S32)(1.5f * ui));
         //
         // A block with no @place line shares the body's room, and the last
         // of them has all of it down to the bottom margin: around that the
         // box ran to the bottom of the slide under a line or two of words.
         // So as tall as the words (the block's own box) - and the caret's
         // line, on a new line under them - and no taller than the room. A
         // placed block's box is its room: nothing changes for it.
         Rng2F32 around = box->room;
         if (kind == Deck_PlaceKind_Text) {
            around.max.y = Min(box->room.max.y, Max(box->rect.max.y, caret.is_found ? caret.rect.max.y : 0.0f));
         }
         Rng2F32 rect = Intersect2F32(Pad2F32(around, thick), g_edit_screen_view.board);
         if (rect.max.x > rect.min.x && rect.max.y > rect.min.y) {
            UIBuild_Edge(rect, thick, UI_ColorFromSlot(UI_ColorSlot_Border), "###caret focus");
         }
      }
   }
   return result;
}
