// The place layer's drawing: the handles, the boxes clicked and what is drawn over the pieces. Included by place.c, never by
// main.c. It reads state and pushes ops.

// The mouse over one of the boxes of a piece of the slide - kind and idx,
// has_piece 0 for one that is of none; corner: of a handle, else 0:
//
//    a handle               the arrow that resizes the way it does
//    the piece dragged      the four-way arrow that moves it
//    the title's or a       the bar that text is typed at: a click puts the
//    block's words          caret at the letter (caret\caret.c)
//    (Place_IsAtWords)
//    the rest of their box, the four-way arrow: it moves
//    and a picture

PRIVATE WM_Cursor
_Place_HoverCursor(const App_State* app_state, B32 has_piece, Deck_PlaceKind kind, U64 idx, U32 corner) {
   Place_Drag* drag = &g_place_view.drag;
   WM_Cursor       result = WM_Cursor_Pointer;
   if (drag->state == Place_DragState_Selecting) {
      // Words are being selected: the bar they are typed at, whatever the
      // mouse is taken across on its way.
      result = WM_Cursor_IBar;
   } else if (corner >= 5) {
      result = (_Place_HandleSideX(corner) != 0) ? WM_Cursor_LeftRight : WM_Cursor_UpDown;
   } else if (corner != 0) {
      result = (corner == 1 || corner == 4) ? WM_Cursor_DownRight : WM_Cursor_UpRight;
   } else if (has_piece && drag->state == Place_DragState_Dragging && drag->kind == kind && drag->idx == idx) {
      result = WM_Cursor_UpDownLeftRight;
   } else if (has_piece && Place_IsAtWords(kind, idx, Core_WM_MouseFromWindow(app_state->window))) {
      result = WM_Cursor_IBar;
   } else if (has_piece) {
      // Where it is taken hold of to be moved: the arrow that says so.
      result = WM_Cursor_UpDownLeftRight;
   }
   return result;
}

B32
Place_PressWords(const App_State* app_state, UI_Signal signal, Deck_PlaceKind kind, U64 idx, F32 ui) {
   Vec2F32 pos = UI_DragStartMouse();
   if (!(signal.f & UI_SignalFlag_LeftPressed) || _Place_BoxOf(kind, idx) == 0 || !Place_IsAtWords(kind, idx, pos)) {
      return 0;
   }
   // Which press of a double or a triple click this is. The UI says when a
   // press follows the last on the same box in a moment - but a box here is
   // a whole line of words, or the room beside them, and a drag that ends
   // with a quick click further along the line was taken for a double
   // click: the word there selected, not the cursor put down. A press counts
   // as the next only near the last one, as Windows has it.
   F32 reach = _PLACE_DRAG_START * ui;
   F32 gone_x = pos.x - g_place_view.click_mouse.x;
   F32 gone_y = pos.y - g_place_view.click_mouse.y;
   B32 is_next = ((signal.f & UI_SignalFlag_LeftDoubleClicked) && g_place_view.click_count != 0 && gone_x <= reach &&
                  gone_x >= -reach && gone_y <= reach && gone_y >= -reach);
   g_place_view.click_count = is_next ? Min(g_place_view.click_count + 1, 3) : 1;
   g_place_view.click_mouse = pos;

   // The cursor to the letter, then: a second press selects the word, a
   // third the line, and the first is held to select by dragging - as in
   // any editor. Nothing is moved. Ops, run in this order.
   StateOp_List*              ops = app_state->op_list;
   EditScreen_PreviewClickOpParams* click = StateOp_EditScreen_PreviewClick(ops);
   click->pos = pos;
   click->keeps_mark = !!(signal.event_flags & WM_Modifier_Shift);
   if (g_place_view.click_count == 3) {
      Caret_SelectLineOpParams* line = StateOp_Caret_SelectLine(ops);
      line->kind = kind;
      line->idx = idx;
   } else if (g_place_view.click_count == 2) {
      StateOp_Caret_SelectWord(ops);
   } else {
      _Place_Begin(app_state, _Place_BoxOf(kind, idx), 0, pos, Place_DragState_Selecting);
      g_place_view.drag.select_hit = -1;
   }
   return 1;
}

B32
Place_SelectHeld(const App_State* app_state, UI_Signal signal) {
   // Asked of every box the press can have been on. The box pressed is the
   // UI's active one until the button comes up, wherever the mouse goes, and
   // signals a drag every frame - also when the mouse is still, which past
   // the end of a block keeps its words moving.
   B32             result = 0;
   Place_Drag* drag = &g_place_view.drag;
   if (drag->state == Place_DragState_Selecting && !(signal.f & UI_SignalFlag_LeftPressed)) {
      if (signal.f & UI_SignalFlag_LeftReleased) {
         drag->state = Place_DragState_None;
      } else if (signal.f & UI_SignalFlag_LeftDragging) {
         result = Caret_DragTo(app_state, drag->kind, drag->idx, UI_Mouse());
      }
   }
   return result;
}

// One of the boxes of a piece of the slide - kind and idx, has_piece 0 for
// one that is of none - asked for its signal. corner: of a handle, else 0.
// hit_idx: of a hit of the preview, else -1. 1 if what was done to it changed
// the text, the cursor or a block's scroll.
PRIVATE B32
_Place_Signal(const App_State* app_state, UI_Box* box, B32 has_piece, Deck_PlaceKind kind, U64 idx, U32 corner, S64 hit_idx,
              Place_Hover* hover, F32 ui) {
   B32       result = 0;
   UI_Signal signal = UI_SignalFromBox(box);
   View_Box* piece = has_piece ? _Place_BoxOf(kind, idx) : 0;

   if (UI_Hovering(signal) && !hover->is_over) {
      hover->is_over = 1;
      hover->has_piece = (piece != 0);
      hover->kind = kind;
      hover->idx = idx;
      hover->corner = corner;
      hover->hit_idx = hit_idx;
   }

   B32 ctrl = !!(signal.event_flags & WM_Modifier_Ctrl);
   B32 shift = !!(signal.event_flags & WM_Modifier_Shift);
   if ((signal.f & UI_SignalFlag_LeftPressed) && corner == 0 && piece != 0 && ctrl) {
      // Ctrl: the piece added to those picked whole, or taken out of them
      // (edit_screen\edit_screen.c). Nothing moves, and the cursor stays.
      EditScreen_PreviewClickOpParams* click = StateOp_EditScreen_PreviewClick(app_state->op_list);
      click->pos = UI_DragStartMouse();
      click->picks = 1;
      click->adds = 1;
      click->kind = kind;
      click->idx = idx;
      g_place_view.click_count = 0;
      result = 1;
   } else if ((signal.f & UI_SignalFlag_LeftPressed) && corner == 0 && piece != 0 && shift && EditScreen_PickedIsGood(app_state)) {
      // Shift, with pieces picked: watched for a drag, which Shift lines up
      // - it was no drag at all, with Shift down before the press, and the
      // key had to be found after the button. Let go of with no drag, every
      // piece of the kind of the first is picked (Place_BeforeLayout).
      _Place_Begin(app_state, piece, 0, UI_DragStartMouse(), Place_DragState_Pressed);
      g_place_view.drag.is_shift_click = 1;
      g_place_view.click_count = 0;
      result = 1;
   } else if (signal.f & UI_SignalFlag_LeftPressed) {
      Vec2F32 pos = UI_DragStartMouse();
      if (corner != 0 && piece != 0) {
         _Place_Begin(app_state, piece, corner, pos, Place_DragState_Dragging);
      } else {
         // A press is a click until the mouse goes somewhere: to the words,
         // or the picture (edit_screen\edit_screen.c) - and watched, for a drag. Right at
         // the words the drag selects them instead (Place_PressWords).
         if (piece == 0 || !Place_PressWords(app_state, signal, kind, idx, ui)) {
            g_place_view.click_count = 0;
            EditScreen_PreviewClickOpParams* click = StateOp_EditScreen_PreviewClick(app_state->op_list);
            click->pos = pos;
            click->keeps_mark = !!(signal.event_flags & WM_Modifier_Shift);
            // Away from the words, the piece is picked whole: Delete takes
            // it out (edit_screen\edit_screen.c).
            click->picks = (piece != 0);
            click->kind = kind;
            click->idx = idx;
            if (piece != 0) {
               _Place_Begin(app_state, piece, 0, pos, Place_DragState_Pressed);
            }
         } else if (g_place_view.drag.state == Place_DragState_Selecting) {
            g_place_view.drag.select_hit = hit_idx;
         }
      }
      result = 1;
   }
   result |= Place_SelectHeld(app_state, signal);

   // A right-click opens the edit screen's menu on the piece (edit_screen\edit_screen.c):
   // putting it back where the layout has it is a line of that.
   if ((signal.f & UI_SignalFlag_RightPressed) && piece != 0) {
      EditScreen_OpenMenu(app_state, Core_WM_MouseFromWindow(app_state->window), 1, kind, idx);
   }

   // The wheel over a block's words moves them (caret\caret.c). Over
   // anything else of the slide it does nothing - not the block under a
   // picture.
   // With Ctrl down the wheel sizes words, and does not come here: the UI
   // gives a box no wheel that has Ctrl with it (Place_CtrlWheel).
   if (signal.scroll.y != 0 && has_piece && kind == Deck_PlaceKind_Text) {
      Caret_ScrollBlock(app_state, idx, (F32)signal.scroll.y / UIBUILD_SCROLL_PER_NOTCH);
      result = 1;
   }

   return result;
}

B32
Place_BuildCorners(const App_State* app_state, F32 ui, B32 interactive, Place_Hover* hover) {
   B32 result = 0;
   if (!interactive || !Place_BoxesAreGood(app_state)) {
      return 0;
   }
   UI_BoxFlags flags = UI_BoxFlag_MouseClickable | UI_BoxFlag_Scroll;

   // Their handles reach past their boxes, over whatever else is there -
   // a video's strip too. The last drawn, which is on top, first.
   for (U64 i = g_edit_screen_view.box_count; i > 0; i -= 1) {
      View_Box* box = &g_edit_screen_view.boxes[i - 1];
      for (U32 corner = 1; corner <= _PLACE_HANDLE_COUNT; corner += 1) {
         if (!_Place_HasHandle(box->rect, corner, ui)) {
            continue;
         }
         UI_Box* handle = UIBuild_RectBox(flags, _Place_HandleRect(box->rect, corner, ui), "###place corner %d %llu %u",
                                          (int)box->kind, (unsigned long long)box->idx, corner);
         handle->hover_cursor = _Place_HoverCursor(app_state, 1, box->kind, box->idx, corner);
         result |= _Place_Signal(app_state, handle, 1, box->kind, box->idx, corner, -1, hover, ui);
      }
   }
   return result;
}

// How many of the slide's hits are kept track of while its boxes are built.
#define VIEW_MAX_HITS_BUILT 1024

B32
Place_BuildHits(const App_State* app_state, F32 ui, B32 interactive, Place_Hover* hover) {
   B32 result = 0;
   // Not built at all under the open screen: they are only to be clicked.
   if (!interactive || !Place_BoxesAreGood(app_state)) {
      return 0;
   }
   Deck_Slide* slide = &app_state->deck->slides[app_state->slide_idx];
   UI_BoxFlags flags = UI_BoxFlag_MouseClickable | UI_BoxFlag_Scroll;

   //- bgz: the line words are being selected from, when the drag has moved
   // it out of its block's room: it has no hit now, and its box would be
   // gone - and the UI lets go of a box that is not built, which left the
   // selection stuck where it was, with the button still down. Built
   // anyway, the same box by the same key, with no room to be pressed in:
   // only held, until the button comes up.
   Place_Drag* drag = &g_place_view.drag;
   if (drag->state == Place_DragState_Selecting && drag->select_hit >= (S64)g_edit_screen_view.hit_count) {
      UI_Box* held = UIBuild_RectBox(flags, R2F32P(0, 0, 0, 0), "###place hit %llu", (unsigned long long)drag->select_hit);
      held->hover_cursor = WM_Cursor_IBar;
      result |= Place_SelectHeld(app_state, UI_SignalFromBox(held));
   }

   //- bgz: the slide's pieces as they are stacked, the one on top first: the
   // last drawn (view.c draws them in the order of their lines, the title
   // last). Each has its hits - its lines of words, or the picture - and
   // then its own box, where it has no words. So what is pressed is what is
   // seen there: a text box lying on a picture is the text box all over,
   // and a picture lying on words is the picture.
   B32 hit_built[VIEW_MAX_HITS_BUILT] = {0};
   for (U64 b = g_edit_screen_view.box_count; b > 0; b -= 1) {
      View_Box* box = &g_edit_screen_view.boxes[b - 1];
      if (box->kind == Deck_PlaceKind_Picture && box->idx >= slide->picture_count) {
         continue;
      }
      for (U64 i = g_edit_screen_view.hit_count; i > 0; i -= 1) {
         View_Hit*      hit = &g_edit_screen_view.hits[i - 1];
         Deck_PlaceKind kind = Deck_PlaceKind_Title;
         U64            idx = 0;
         if (i - 1 >= VIEW_MAX_HITS_BUILT || hit_built[i - 1] || !_Place_PieceOfHit(slide, hit, &kind, &idx) || kind != box->kind ||
             idx != box->idx) {
            continue;
         }
         hit_built[i - 1] = 1;
         UI_Box* ui_hit = UIBuild_RectBox(flags, hit->rect, "###place hit %llu", (unsigned long long)(i - 1));
         ui_hit->hover_cursor = _Place_HoverCursor(app_state, 1, kind, idx, 0);
         result |= _Place_Signal(app_state, ui_hit, 1, kind, idx, 0, (S64)(i - 1), hover, ui);
      }
      UI_Box* ui_box = UIBuild_RectBox(flags, box->rect, "###place box %d %llu", (int)box->kind, (unsigned long long)box->idx);
      ui_box->hover_cursor = _Place_HoverCursor(app_state, 1, box->kind, box->idx, 0);
      result |= _Place_Signal(app_state, ui_box, 1, box->kind, box->idx, 0, -1, hover, ui);
   }

   //- bgz: the hits that are no box's, under those: the text can be ahead
   // of the slide drawn
   for (U64 i = g_edit_screen_view.hit_count; i > 0; i -= 1) {
      if (i - 1 < VIEW_MAX_HITS_BUILT && hit_built[i - 1]) {
         continue;
      }
      View_Hit*      hit = &g_edit_screen_view.hits[i - 1];
      Deck_PlaceKind kind = Deck_PlaceKind_Title;
      U64            idx = 0;
      B32            has_piece = _Place_PieceOfHit(slide, hit, &kind, &idx);
      UI_Box*        box = UIBuild_RectBox(flags, hit->rect, "###place hit %llu", (unsigned long long)(i - 1));
      box->hover_cursor = _Place_HoverCursor(app_state, has_piece, kind, idx, 0);
      result |= _Place_Signal(app_state, box, has_piece, kind, idx, 0, (S64)(i - 1), hover, ui);
   }

   return result;
}

B32
Place_BuildLook(const App_State* app_state, F32 ui, Place_Hover* hover) {
   B32             result = 0;
   Place_Drag* drag = &g_place_view.drag;
   if (app_state->open.show || app_state->slide_idx >= app_state->deck->slide_count) {
      return 0;
   }

   B32       is_dragging = (drag->state == Place_DragState_Dragging || drag->state == Place_DragState_Dropped);
   View_Box* over = 0;
   if (is_dragging) {
      over = _Place_BoxOf(drag->kind, drag->idx);
   } else if (Place_BoxesAreGood(app_state) && hover->is_over && hover->has_piece) {
      over = _Place_BoxOf(hover->kind, hover->idx);
   }

   //- bgz: what a drag with Shift down is lined up with: a line the whole
   // way across the page, or down it, and the box each line came from
   if (is_dragging) {
      Rng2F32 page = g_edit_screen_view.page;
      Vec2F32 page_dim = Dim2F32(page);
      F32     guide_thick = Max(1.0f, (F32)(S32)ui);
      UI_ColorTag(Str8Lit("guide")) {
         if (drag->has_guide_x) {
            F32 x = (F32)(S32)(page.min.x + drag->guide_x * page_dim.x - guide_thick * 0.5f);
            // Across all of a board that shows, where its page is not all there is.
            Rng2F32 span = g_edit_screen_view.is_board ? g_edit_screen_view.board : page;
            x = g_edit_screen_view.is_board ? x : Clamp(page.min.x, x, page.max.x - guide_thick);
            UIBuild_RectBox(UI_BoxFlag_DrawBackground, R2F32P(x, span.min.y, x + guide_thick, span.max.y), "###place guide x");
         }
         if (drag->has_guide_y) {
            F32 y = (F32)(S32)(page.min.y + drag->guide_y * page_dim.y - guide_thick * 0.5f);
            Rng2F32 span = g_edit_screen_view.is_board ? g_edit_screen_view.board : page;
            y = g_edit_screen_view.is_board ? y : Clamp(page.min.y, y, page.max.y - guide_thick);
            UIBuild_RectBox(UI_BoxFlag_DrawBackground, R2F32P(span.min.x, y, span.max.x, y + guide_thick), "###place guide y");
         }
         Vec4F32 box_color = UI_ColorFromSlot(UI_ColorSlot_Border);
         for (U32 axis = 0; axis < 2; axis += 1) {
            B32     has_box = (axis == 0) ? (drag->has_guide_x && drag->has_guide_box_x) : (drag->has_guide_y && drag->has_guide_box_y);
            Rng2F32 from = (axis == 0) ? drag->guide_box_x : drag->guide_box_y;
            if (!has_box || (axis == 1 && drag->has_guide_x && drag->has_guide_box_x && MemoryMatchStruct(&from, &drag->guide_box_x))) {
               continue;
            }
            Rng2F32 box = R2F32P((F32)(S32)(page.min.x + from.min.x * page_dim.x), (F32)(S32)(page.min.y + from.min.y * page_dim.y),
                                 (F32)(S32)(page.min.x + from.max.x * page_dim.x), (F32)(S32)(page.min.y + from.max.y * page_dim.y));
            UIBuild_Edge(box, guide_thick, box_color, "###place guide box %u", axis);
         }
      }
   }

   //- bgz: the box the mouse is over, or that is dragged, with its corners.
   // In the theme's accent: it is about the slide's own piece
   if (over != 0) {
      Rng2F32 box = over->rect;
      Vec4F32 accent = View_ColorsFromTheme(app_state->deck->theme).accent;
      F32     thick = Max(1.0f, (F32)(S32)(1.5f * ui));

      for (U32 corner = 1; corner <= _PLACE_HANDLE_COUNT; corner += 1) {
         if (!_Place_HasHandle(box, corner, ui)) {
            continue;
         }
         Rng2F32 handle = _Place_HandleRect(box, corner, ui);
         B32     is_hot = is_dragging ? (drag->corner == corner) : (hover->corner == corner);
         UI_SetNextBackgroundColor(accent);
         UI_Box* outer = UIBuild_RectBox(UI_BoxFlag_DrawBackground, handle, "###place look corner %u", corner);
         UI_Parent(outer) UI_ColorTag(Str8Lit("handle")) {
            Rng2F32 inner = R2F32P(thick, thick, Dim2F32(handle).x - thick, Dim2F32(handle).y - thick);
            if (is_hot) {
               UI_SetNextBackgroundColor(accent);
            }
            UI_SetNextRect(inner);
            UI_BuildBoxFromStringf(UI_BoxFlag_DrawBackground, "###place look corner inner %u", corner);
         }
      }

      Vec4F32 line_color = accent;
      line_color.w = is_dragging ? 1.0f : 0.7f;
      UIBuild_Edge(box, thick, line_color, "###place look outline");
      result = 1;
   }

   return result;
}
