// The edit screen's state ops, and what they share with its input. Part of
// edit.c, which includes it.

////////////////////////////////
//~ bgz: input

// Which of the preview's pieces (g_edit_view.hits) a point is on, or -1.
// Asked by a click, which is already known to be on the slide's boxes: of
// several hits there, the one it goes to.
// Where pieces are over each other, the one drawn last: the slide's
// pictures and blocks are drawn in the order of their lines, then the
// title - so the one on top is the one seen.
S64
Edit_PreviewHitAt(Vec2F32 pos) {
   S64 result = -1;
   for (U64 i = g_edit_view.hit_count; i > 0; i -= 1) {
      if (Contains2F32(g_edit_view.hits[i - 1].rect, pos)) {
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
_Edit_CanWrap(const App_State* app_state) {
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
_Edit_PreviewVideo(const App_State* app_state, Rng2F32 page, U64 picture_idx, Rng2F32* rect_out) {
   Video_Video* result = 0;
   Deck_Deck* deck = app_state->deck;

   if (app_state->slide_idx < deck->slide_count && app_state->editor != 0 &&
       app_state->editor->edit_count == g_edit_view.hits_edit_count &&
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
      for (U64 i = 0; i < g_edit_view.hit_count; i += 1) {
         View_Hit* hit = &g_edit_view.hits[i];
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
_Edit_ChangeSlides(App_State* app_state, B32 add, B32 to_later) {
   Editor_Editor* editor = app_state->editor;
   // The deck as the text is now: something this frame may have changed it.
   FR_SyncDeck(app_state);
   U64 slide_idx = Deck_SlideFromTextPos(app_state->deck, editor->cursor);
   if (add) {
      _Edit_AddSlideAfter(editor, app_state->deck, slide_idx);
   } else if (!_Edit_MoveSlide(editor, app_state->deck, slide_idx, to_later)) {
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
// Edit_Input and Edit_Build push them; _FR_UpdateAppState runs them, and
// then makes the deck again from the text and finds the slide the cursor is
// on. An op that needs the deck of the text as an op before it left it makes
// it again itself (FR_SyncDeck).

// The mouse in the text: a press at pos, the button held and the mouse now
// at pos, and the wheel.
void
Edit_TextPress(App_State* app_state, StateOp_List* ops, Edit_TextPressOpParams* params) {
   UnusedVariable(ops);
   if (app_state->editor != 0) {
      Editor_Press(app_state->editor, app_state->frame_arena, params->box, params->pos, params->keeps_mark);
      Vim_AfterTextMouse(app_state);
   }
}
STATE_OP(Edit_TextPress)

void
Edit_TextDrag(App_State* app_state, StateOp_List* ops, Edit_TextDragOpParams* params) {
   UnusedVariable(ops);
   if (app_state->editor != 0) {
      Editor_Drag(app_state->editor, app_state->frame_arena, params->box, params->pos);
      Vim_AfterTextMouse(app_state);
   }
}
STATE_OP(Edit_TextDrag)

void
Edit_TextWheel(App_State* app_state, StateOp_List* ops, Edit_TextWheelOpParams* params) {
   UnusedVariable(ops);
   if (app_state->editor != 0) {
      Editor_Wheel(app_state->editor, params->box, params->notches);
   }
}
STATE_OP(Edit_TextWheel)

// F1, or a click on the Format panel's header: closes the list of pictures
// if that is what is open, else opens and closes the panel.
void
Edit_ToggleFormat(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   if (app_state->hide_text) {
      // The panel is on the left side, which is away: both come back.
      app_state->hide_text = 0;
      app_state->show_format = 1;
   } else if (app_state->show_pictures) {
      app_state->show_pictures = 0;
   } else {
      app_state->show_format = !app_state->show_format;
   }
}
STATE_OP_NO_PARAMS(Edit_ToggleFormat)

// Alt+[: the left side - the text, the Format panel and the status line -
// put away, so the preview has the whole window, and brought back.
void
Edit_ToggleText(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   app_state->hide_text = !app_state->hide_text;
   if (app_state->editor != 0) {
      app_state->editor->scroll_to_cursor = 1;
   }
}
STATE_OP_NO_PARAMS(Edit_ToggleText)

void
Edit_ClosePictures(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   app_state->show_pictures = 0;
}
STATE_OP_NO_PARAMS(Edit_ClosePictures)

// Esc: nothing selected, and no box in the preview around the piece the
// cursor is in.
void
Edit_Deselect(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor != 0) {
      // A text box a click made and left as it was goes.
      if (g_edit_view.has_new_box) {
         editor->cursor = g_edit_view.new_box_range.min;
         _Edit_TakeOutNewBox(app_state);
      }
      g_edit_view.picked_count = 0;
      editor->mark = editor->cursor;
      g_caret_view.focus_hidden = 1;
      g_caret_view.focus_hidden_cursor = editor->cursor;
   }
}
STATE_OP_NO_PARAMS(Edit_Deselect)

// Bold, or code: the marks around what is selected.
void
Edit_Wrap(App_State* app_state, StateOp_List* ops, Edit_WrapOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor != 0 && _Edit_CanWrap(app_state)) {
      Editor_WrapSelection(editor, params->is_code ? Str8Lit("`") : Str8Lit("**"), params->is_code ? Str8Lit("code") : Str8Lit("bold"));
      Vim_StartTyping(app_state);
      editor->last_input_us = NowTimeUS();
   }
}
STATE_OP(Edit_Wrap)

// The words selected made a link, "[words]()", with the cursor between the
// ( and ) for its address to be typed. With none selected, "[link]()". One
// step to undo. For ops only.
PRIVATE void
_Edit_MakeLink(App_State* app_state) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || !_Edit_CanWrap(app_state)) {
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
Edit_MakeLink(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   _Edit_MakeLink(app_state);
}
STATE_OP_NO_PARAMS(Edit_MakeLink)

void
Edit_Save(App_State* app_state, StateOp_List* ops) {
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
STATE_OP_NO_PARAMS(Edit_Save)

// F5: from the edit screen to the presentation, at the slide the cursor is
// on.
void
Edit_Present(App_State* app_state, StateOp_List* ops) {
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
      g_edit_view.hit_count = 0; // not drawn while presenting, and the window can change
      g_edit_view.box_count = 0;
      Place_GiveUp(); // a drag under way: the piece back where it was
      app_state->fade_active = 0;
      app_state->slide_changed_us = 0;
   } else {
      StateOp_App_Notice(ops)->notice = Str8Lit("Nothing to present yet: start a slide with  # Title  or  @slide");
   }
}
STATE_OP_NO_PARAMS(Edit_Present)

// The slide the cursor is on moved a place later or earlier, and a slide
// added after it.
void
Edit_MoveSlide(App_State* app_state, StateOp_List* ops, Edit_MoveSlideOpParams* params) {
   UnusedVariable(ops);
   if (app_state->editor != 0) {
      _Edit_ChangeSlides(app_state, 0, params->to_later);
   }
}
STATE_OP(Edit_MoveSlide)

void
Edit_AddSlide(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   if (app_state->editor != 0) {
      _Edit_ChangeSlides(app_state, 1, 0);
   }
}
STATE_OP_NO_PARAMS(Edit_AddSlide)

// The idx-th picture of the preview's slide changed for the file at path
// (on ops->arena): its line's name written over, as a picture clicked and
// another dropped is, and its @place line kept.
void
Edit_ReplacePicture(App_State* app_state, StateOp_List* ops, Edit_ReplacePictureOpParams* params) {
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
         _Edit_DropPicture(app_state, params->path);
      }
   }
}
STATE_OP(Edit_ReplacePicture)

void
Edit_ToggleVideo(App_State* app_state, StateOp_List* ops, Edit_ToggleVideoOpParams* params) {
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
   if (params->word == Edit_VideoWord_Loop) {
      loop = !loop;
   } else if (params->word == Edit_VideoWord_Mute) {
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
   B32     was_picked = Edit_PickedIsGood(app_state);
   U64     undo_before = editor->undo_count;
   Rng1U64 range = _Edit_TextRangeFromSlide(editor, deck, slide_idx);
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
            _Edit_ReplaceKeepingCursor(editor, line_start, end, line);
            is_written = 1;
         } else {
            // With its line ending.
            _Edit_ReplaceKeepingCursor(editor, line_start, Min(end + 1, text.size), Str8Lit(""));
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
         _Edit_PutSlideLine(editor, &app_state->deck->slides[slide_idx], line);
      }
   }
   Editor_JoinUndoSince(editor, undo_before);
   FR_SyncDeck(app_state);
   Edit_KeepPicked(app_state, was_picked);
   editor->last_input_us = NowTimeUS();
   ScratchEnd(scratch);
}
STATE_OP(Edit_ToggleVideo)

// The shape's @shape line written again with the change, as one step to
// undo. What is picked stays picked: the menu is on it.
void
Edit_ChangeShape(App_State* app_state, StateOp_List* ops, Edit_ChangeShapeOpParams* params) {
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
   if (params->change == Edit_ShapeChange_Color) {
      color_name = (params->named_idx < DECK_NAMED_COLOR_COUNT) ? Deck_NamedColorFromIdx(params->named_idx).name : Str8Zero();
   } else if (params->change == Edit_ShapeChange_Outline) {
      outline = !outline;
   } else if (params->change == Edit_ShapeChange_Turn) {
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

   B32 was_picked = Edit_PickedIsGood(app_state);
   _Edit_ReplaceKeepingCursor(editor, start, end, line);
   Edit_KeepPicked(app_state, was_picked);
   editor->last_input_us = NowTimeUS();
   ScratchEnd(scratch);
}
STATE_OP(Edit_ChangeShape)

// A shape from the menu on the slide showing: its @place line and its
// @shape line at the end of the slide's lines, after an empty line - an
// @place right under a picture with none would be that one's.
void
Edit_AddShape(App_State* app_state, StateOp_List* ops, Edit_AddShapeOpParams* params) {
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
   Rng1U64 range = _Edit_TextRangeFromSlide(editor, deck, app_state->slide_idx);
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
STATE_OP(Edit_AddShape)

// How much of a piece of the slide showing shows, in percent: its @opacity
// line's, or 100.
PRIVATE U32
_Edit_OpacityPercent(const App_State* app_state, Deck_PlaceKind kind, U64 idx) {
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
Edit_SetOpacity(App_State* app_state, StateOp_List* ops, Edit_SetOpacityOpParams* params) {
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

   B32 was_picked = Edit_PickedIsGood(app_state);
   if (params->percent >= 100) {
      if (has_line) {
         Edit_TakeOutLine(editor, old_line);
      }
   } else {
      Temp    scratch = ScratchBegin(0, 0);
      String8 line = PushStr8F(scratch.arena, "@opacity %s%u", whose, params->percent);
      Edit_PutLineFor(editor, slide, params->kind, params->idx, has_line, old_line, line);
      ScratchEnd(scratch);
   }
   Edit_KeepPicked(app_state, was_picked);
   editor->last_input_us = NowTimeUS();
}
STATE_OP(Edit_SetOpacity)

// Which press, presenting, a piece of the slide showing comes in on: its
// @step line's, or 0 (at once) - not its animations'. Into has_out and
// line_out, its line.
PRIVATE U32
_Edit_StepOf(const App_State* app_state, Deck_PlaceKind kind, U64 idx, B32* has_out, Rng1U64* line_out) {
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
      result = _Edit_StepWritten(Editor_Text(app_state->editor), *line_out);
   }
   return result;
}

// The piece's @step line (deck.h) written over the one it has, or as a new
// line above its own, or at 0 taken out: one step to undo.
void
Edit_SetStep(App_State* app_state, StateOp_List* ops, Edit_SetStepOpParams* params) {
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
   _Edit_StepOf(app_state, params->kind, params->idx, &has_line, &old_line);
   char* whose = (params->kind == Deck_PlaceKind_Picture) ? "picture " : (params->kind == Deck_PlaceKind_Title) ? "title " : "";

   B32 was_picked = Edit_PickedIsGood(app_state);
   if (params->step == 0) {
      if (has_line) {
         Edit_TakeOutLine(editor, old_line);
      }
   } else {
      Temp    scratch = ScratchBegin(0, 0);
      String8 line = PushStr8F(scratch.arena, "@step %s%u", whose, Min(params->step, DECK_STEP_MAX));
      Edit_PutLineFor(editor, slide, params->kind, params->idx, has_line, old_line, line);
      ScratchEnd(scratch);
   }
   Edit_KeepPicked(app_state, was_picked);
   editor->last_input_us = NowTimeUS();
}
STATE_OP(Edit_SetStep)

// The nth of a piece of the slide showing's @animate lines, in the order they
// play (Deck_Slide's anims), or 0 when it has fewer. How many it has to
// count_out.
PRIVATE Deck_Anim*
_Edit_AnimOf(const App_State* app_state, Deck_PlaceKind kind, U64 idx, U64 nth, U64* count_out) {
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
Edit_SetAnim(App_State* app_state, StateOp_List* ops, Edit_SetAnimOpParams* params) {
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
   Deck_Anim*  old = _Edit_AnimOf(app_state, params->kind, params->idx, params->nth, &count);
   if (!is_there || params->nth > count || (old == 0 && params->remove)) {
      return;
   }

   B32   was_picked = Edit_PickedIsGood(app_state);
   Temp  scratch = ScratchBegin(0, 0);
   char* whose_words[Deck_PlaceKind_COUNT] = {"picture ", "", "title "};
   U64   nth = params->nth;
   if (params->remove) {
      Edit_TakeOutLine(editor, old->line);
      nth = (nth > 0) ? nth - 1 : 0;
   } else if (!params->has_at) {
      String8 line = PushStr8F(scratch.arena, "@animate %s%S", whose_words[params->kind], Deck_AnimWords(scratch.arena, &params->anim));
      Edit_PutLineFor(editor, slide, params->kind, params->idx, old != 0, (old != 0) ? old->line : R1U64(0, 0), line);
   } else {
      //- bgz: the others of its press, as they play, and where its line is
      // or goes
      Deck_Anim anim = params->anim;
      B32       has_step = 0;
      Rng1U64   step_line = {0};
      U32       press = anim.has_click ? anim.click : _Edit_StepOf(app_state, params->kind, params->idx, &has_step, &step_line);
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
            Edit_PutLineFor(editor, slide, params->kind, params->idx, old != 0, (old != 0) ? old->line : R1U64(0, 0), line);
         } else {
            Deck_Anim written = *other;
            written.has_order = needs_order;
            written.order = needs_order ? write_order[i] : 0;
            String8 line = PushStr8F(scratch.arena, "@animate %s%S", whose_words[(other->kind < Deck_PlaceKind_COUNT) ? other->kind : 1],
                                     Deck_AnimWords(scratch.arena, &written));
            _Edit_ReplaceKeepingCursor(editor, other->line.min, other->line.max, line);
         }
      }
   }
   ScratchEnd(scratch);

   if (g_edit_view.anims_has_sel && g_edit_view.anims_sel_kind == params->kind && g_edit_view.anims_sel_idx == params->idx) {
      g_edit_view.anims_sel_nth = nth;
   }
   if (g_edit_view.anim_playing && !g_edit_view.anim_play_all && g_edit_view.anim_play_kind == params->kind && g_edit_view.anim_play_idx == params->idx) {
      g_edit_view.anim_play_nth = nth;
   }
   Edit_KeepPicked(app_state, was_picked);
   editor->last_input_us = NowTimeUS();
}
STATE_OP(Edit_SetAnim)

// The slide showing's @step bullets line (deck.h) written, or taken out when
// it has one: one step to undo.
void
Edit_ToggleStepBullets(App_State* app_state, StateOp_List* ops) {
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
      Edit_TakeOutLine(editor, slide->step_bullets_line);
   } else {
      _Edit_PutSlideLine(editor, slide, Str8Lit("@step bullets"));
      StateOp_App_Notice(ops)->notice = Str8Lit("Presenting, this slide's bullets come in one press at a time");
   }
   editor->last_input_us = NowTimeUS();
}
STATE_OP_NO_PARAMS(Edit_ToggleStepBullets)

// A piece's opacity fields, into has_out and opacity_out: 0 if there is no
// such piece.
PRIVATE B32
_Edit_OpacityFields(Deck_Slide* slide, Deck_PlaceKind kind, U64 idx, B32** has_out, F32** opacity_out) {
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
_Edit_PutOpacity(const App_State* app_state, U64 slide_idx, Deck_Slide* drawn) {
   B32* has = 0;
   F32* opacity = 0;
   B32  is_written = (g_edit_view.opacity_written && app_state->editor != 0 &&
                     app_state->editor->edit_count == g_edit_view.opacity_written_edit_count);
   if (g_edit_view.opacity_open && (g_edit_view.opacity_held || is_written) && slide_idx == app_state->slide_idx &&
       _Edit_OpacityFields(drawn, g_edit_view.opacity_kind, g_edit_view.opacity_idx, &has, &opacity)) {
      *has = 1;
      *opacity = (F32)g_edit_view.opacity_held_percent / 100.0f;
   }
}

// The notes strip under the slide. A click on a note: the cursor to pos,
// the end of its line, to go on typing it. With adds, a new "@note " line
// at the end of the slide the cursor is on first, and the cursor after it.
// What is typed is the note's, and shows in the strip: Esc when it is done.
void
Edit_GoToNote(App_State* app_state, StateOp_List* ops, Edit_GoToNoteOpParams* params) {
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
      Rng1U64 range = _Edit_TextRangeFromSlide(editor, deck, Deck_SlideFromTextPos(deck, editor->cursor));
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
   g_edit_view.picked_count = 0;
   Vim_StartTyping(app_state);
   editor->last_input_us = NowTimeUS();
}
STATE_OP(Edit_GoToNote)

void
Edit_ClipWords(App_State* app_state, StateOp_List* ops, Edit_ClipWordsOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }
   U64 start = Min(editor->cursor, editor->mark);
   U64 end = Max(editor->cursor, editor->mark);
   if (params->clip == Edit_WordsClip_Paste) {
      String8 text = Editor_CleanText(app_state->frame_arena, Core_WM_GetClipboardText(app_state->frame_arena));
      if (text.size != 0) {
         Editor_Insert(editor, text, Editor_EditKind_Other);
      }
   } else if (end > start && end <= editor->size) {
      Core_WM_SetClipboardText(Str8(editor->text + start, end - start));
      if (params->clip == Edit_WordsClip_Cut) {
         Editor_Insert(editor, Str8Zero(), Editor_EditKind_Other);
      }
   }
   editor->last_input_us = NowTimeUS();
}
STATE_OP(Edit_ClipWords)

// The slide the cursor is on given a layout: its @layout line.
void
Edit_SetLayout(App_State* app_state, StateOp_List* ops, Edit_SetLayoutOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor != 0 && params->layout < Deck_Layout_COUNT) {
      FR_SyncDeck(app_state);
      _Edit_WriteLayout(editor, app_state->deck, Deck_SlideFromTextPos(app_state->deck, editor->cursor), params->layout);
      editor->last_input_us = NowTimeUS();
   }
}
STATE_OP(Edit_SetLayout)

// 1 if a slide's piece of the text starts it wherever it is put: with a
// # Title, a ---, an @slide or an @canvas - or lines about it above its
// title. The deck's first slide can start with none of those.
PRIVATE B32
_Edit_SlideStartsItself(String8 piece, Deck_Slide* slide) {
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
Edit_ChangeSlide(App_State* app_state, StateOp_List* ops, Edit_ChangeSlideOpParams* params) {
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
   Rng1U64     range = _Edit_TextRangeFromSlide(editor, deck, slide_idx);
   String8     text = Editor_Text(editor);
   String8     piece = Str8Substr(text, range);
   U64         undo_before = editor->undo_count;

   if (params->change == Edit_SlideChange_Duplicate) {
      // On lines of its own, an empty line before it, and starting a slide
      // by itself - which the deck's first may not.
      B32     ends_line = (piece.size == 0 || piece.str[piece.size - 1] == '\n');
      B32     ends_empty = (piece.size >= 2 && piece.str[piece.size - 1] == '\n' && piece.str[piece.size - 2] == '\n');
      String8 before = !ends_line ? Str8Lit("\n\n") : !ends_empty ? Str8Lit("\n") : Str8Lit("");
      String8 start = _Edit_SlideStartsItself(piece, slide) ? Str8Lit("") : Str8Lit("---\n");
      String8 after = (range.max < text.size && !ends_line) ? Str8Lit("\n\n") : Str8Lit("");
      String8 added = PushStr8F(scratch.arena, "%S%S%S%S", before, start, piece, after);
      Editor_ReplaceRange(editor, range.max, range.max, added);
      Editor_SetCursor(editor, range.max + before.size);
   } else if (params->change == Edit_SlideChange_Delete) {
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
            _Edit_ReplaceKeepingCursor(editor, range.min + first, range.min + next, Str8Lit(""));
         } else {
            _Edit_ReplaceKeepingCursor(editor, range.min + first, range.min + line_end, Str8Lit("---"));
         }
      } else if (!slide->is_canvas && is_rule) {
         _Edit_ReplaceKeepingCursor(editor, range.min + first, range.min + line_end, Str8Lit("@canvas"));
      } else if (!slide->is_canvas) {
         // A # Title, or words: the board starts above them, and the title
         // is a heading on it.
         _Edit_ReplaceKeepingCursor(editor, range.min + first, range.min + first, Str8Lit("@canvas\n"));
      }
   }
   Editor_JoinUndoSince(editor, undo_before);
   editor->last_input_us = NowTimeUS();
   FR_SyncDeck(app_state);
   app_state->slide_idx = Deck_SlideFromTextPos(app_state->deck, editor->cursor);
   ScratchEnd(scratch);
}
STATE_OP(Edit_ChangeSlide)

// Every line the selection is in - or the cursor's - made a line of that
// kind: what it starts with taken off, and the kind's put on. Not a
// picture's line, an @ line, an empty one, or a slide's # Title. One step
// to undo, and the lines left selected.
void
Edit_SetLineKind(App_State* app_state, StateOp_List* ops, Edit_SetLineKindOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }
   FR_SyncDeck(app_state);
   Deck_Deck* deck = app_state->deck;
   B32        on_board = (deck->slide_count != 0 && deck->slides[Deck_SlideFromTextPos(deck, editor->cursor)].is_canvas);
   String8    prefix = (params->kind == Edit_LineKind_Bullet)        ? Str8Lit("- ")
                       : (params->kind == Edit_LineKind_InnerBullet) ? Str8Lit("  - ")
                       : (params->kind == Edit_LineKind_Heading)     ? Str8Lit("## ")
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
         // What it starts with now: a bullet's "- ", or a heading's #s.
         U64 words = first;
         if (hashes != 0) {
            words = first + hashes;
         } else if (first + 1 < line_end && text.str[first] == '-' && text.str[first + 1] == ' ') {
            words = first + 1;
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
STATE_OP(Edit_SetLineKind)

// A click on a small slide: the cursor to that slide's first line.
void
Edit_GoToSlide(App_State* app_state, StateOp_List* ops, Edit_GoToSlideOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor != 0) {
      // Not with a text box a click made and left as it was, which would
      // move the slides after it.
      if (g_edit_view.has_new_box) {
         editor->cursor = editor->mark = g_edit_view.new_box_range.min;
         _Edit_TakeOutNewBox(app_state);
      }
      FR_SyncDeck(app_state);
      if (params->slide_idx < app_state->deck->slide_count) {
         Editor_SetCursor(editor, Min(app_state->deck->slides[params->slide_idx].text_pos, editor->size));
         editor->last_input_us = NowTimeUS();
      }
   }
}
STATE_OP(Edit_GoToSlide)

// An image or video file dropped on the window: on the slide the cursor is
// on, and into the deck's folder (_Edit_DropPicture). path: on ops->arena.
// (Its params are in edit.h: complete pushes it too.)
void
Edit_DropPicture(App_State* app_state, StateOp_List* ops, Edit_DropPictureOpParams* params) {
   UnusedVariable(ops);
   if (app_state->editor != 0) {
      FR_SyncDeck(app_state);
      Editor_Editor* editor = app_state->editor;
      U64            edit_count_before = editor->edit_count;
      U64            undo_before = editor->undo_count;
      _Edit_DropPicture(app_state, params->path);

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
            _Edit_ReplaceKeepingCursor(editor, line_start, line_start, line);
            Editor_JoinUndoSince(editor, undo_before);
         }
         ScratchEnd(scratch);
      }
   }
}
STATE_OP(Edit_DropPicture)

// A click on a name in the list of pictures: on the slide the cursor is on,
// and the list closed. name: on ops->arena.
void
Edit_PutPicture(App_State* app_state, StateOp_List* ops, Edit_PutPictureOpParams* params) {
   UnusedVariable(ops);
   if (app_state->editor != 0) {
      FR_SyncDeck(app_state);
      _Edit_PutPicture(app_state, params->name, 0);
      app_state->show_pictures = 0;
   }
}
STATE_OP(Edit_PutPicture)

// A click on a line of the Format panel: what the line does.
void
Edit_FormatRow(App_State* app_state, StateOp_List* ops, Edit_FormatRowOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || params->row_idx >= ArrayCount(_edit_format_rows)) {
      return;
   }
   _Edit_FormatRow* row = &_edit_format_rows[params->row_idx];
   if (row->action == _Edit_FormatAction_Pictures) {
      app_state->show_pictures = 1;
      MemoryZeroStruct(&g_edit_view.pictures_scroll); // the list starts at its top
      _Edit_ScanPictures(app_state);
   } else if (row->action == _Edit_FormatAction_Theme || row->action == _Edit_FormatAction_Layout) {
      // The deck as the text is now, to know what there is to change.
      FR_SyncDeck(app_state);
      if (row->action == _Edit_FormatAction_Theme) {
         _Edit_NextTheme(editor, app_state->deck);
      } else {
         _Edit_NextLayout(editor, app_state->deck, Deck_SlideFromTextPos(app_state->deck, editor->cursor));
      }
      editor->last_input_us = NowTimeUS();
   } else if (row->action == _Edit_FormatAction_Size || row->action == _Edit_FormatAction_Color ||
              row->action == _Edit_FormatAction_Align) {
      // The row's own click does nothing: what is in it is what is clicked.
   } else if (row->action == _Edit_FormatAction_Link) {
      _Edit_MakeLink(app_state);
   } else if (row->action == _Edit_FormatAction_Wrap && !_Edit_CanWrap(app_state)) {
      // Said by the notice.
   } else if (row->action == _Edit_FormatAction_Wrap) {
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
STATE_OP(Edit_FormatRow)

// The preview: a press on the slide at pos, as a click - on words, the
// cursor to the letter (caret\caret.c); on a picture, its file's name
// selected, to be typed over. From the slide as it was last laid out:
// nothing if the text has changed since.
void
Edit_PreviewClick(App_State* app_state, StateOp_List* ops, Edit_PreviewClickOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || editor->edit_count != g_edit_view.hits_edit_count) {
      return;
   }
   //- bgz: Ctrl: the piece added to those picked, or taken out of them. Shift
   // with pieces picked: every piece of the kind of the first. The cursor
   // stays where it is.
   B32 was_good = Edit_PickedIsGood(app_state);
   if (params->picks && (params->adds || params->picks_all)) {
      if (!was_good) {
         // Typing in a piece, and Ctrl+click on another: both are picked,
         // as in other editors.
         g_edit_view.picked_count = 0;
         U64            target_slide = 0;
         Deck_PlaceKind target_kind = Deck_PlaceKind_Title;
         U64            target_idx = 0;
         if (params->adds && !g_caret_view.focus_hidden && Look_Target(app_state, &target_slide, &target_kind, &target_idx) &&
             target_slide == app_state->slide_idx && !(target_kind == params->kind && target_idx == params->idx)) {
            g_edit_view.picked_kinds[0] = target_kind;
            g_edit_view.picked_idxs[0] = target_idx;
            g_edit_view.picked_count = 1;
         }
      }
      if (params->adds) {
         S64 at = _Edit_PickedIndexOf(params->kind, params->idx);
         if (at >= 0) {
            g_edit_view.picked_count -= 1;
            for (U64 i = (U64)at; i < g_edit_view.picked_count; i += 1) {
               g_edit_view.picked_kinds[i] = g_edit_view.picked_kinds[i + 1];
               g_edit_view.picked_idxs[i] = g_edit_view.picked_idxs[i + 1];
            }
         } else if (g_edit_view.picked_count < VIEW_MAX_BOXES) {
            g_edit_view.picked_kinds[g_edit_view.picked_count] = params->kind;
            g_edit_view.picked_idxs[g_edit_view.picked_count] = params->idx;
            g_edit_view.picked_count += 1;
         }
      } else {
         Deck_PlaceKind kind = (g_edit_view.picked_count != 0) ? g_edit_view.picked_kinds[0] : params->kind;
         Deck_Slide*    slide = &app_state->deck->slides[app_state->slide_idx];
         g_edit_view.picked_count = 0;
         for (U64 i = 0; i < g_edit_view.box_count && g_edit_view.picked_count < VIEW_MAX_BOXES; i += 1) {
            View_Box* box = &g_edit_view.boxes[i];
            if (box->kind == kind && !(kind == Deck_PlaceKind_Picture && box->idx >= slide->picture_count)) {
               g_edit_view.picked_kinds[g_edit_view.picked_count] = box->kind;
               g_edit_view.picked_idxs[g_edit_view.picked_count] = box->idx;
               g_edit_view.picked_count += 1;
            }
         }
      }
      g_caret_view.focus_hidden = 0;
      _Edit_PickedSnapshot(app_state);
      return;
   }

   //- bgz: a plain press on one of several picked: they stay picked, to be
   // dragged together (place\place.c). Let go of with no drag, it alone is
   // (picks_only).
   if (params->picks && !params->picks_only && was_good && g_edit_view.picked_count > 1 && _Edit_PickedIndexOf(params->kind, params->idx) >= 0) {
      return;
   }

   g_edit_view.picked_count = 0;
   if (!Caret_Click(app_state, params->pos, params->keeps_mark)) {
      S64 hit_idx = Edit_PreviewHitAt(params->pos);
      // Not a picture under a text box pressed where it has no words: the
      // press was the text box's.
      if (hit_idx >= 0 && g_edit_view.hits[hit_idx].text_range.max <= editor->size &&
          !(params->picks && params->kind != Deck_PlaceKind_Picture)) {
         View_Hit* hit = &g_edit_view.hits[hit_idx];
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
   _Edit_TakeOutNewBox(app_state);

   if (params->picks && !params->keeps_mark) {
      g_edit_view.picked_kinds[0] = params->kind;
      g_edit_view.picked_idxs[0] = params->idx;
      g_edit_view.picked_count = 1;
      _Edit_PickedSnapshot(app_state);
   }
}
STATE_OP(Edit_PreviewClick)

// A piece of the preview's slide picked alone, the cursor left where it is:
// a row of the Animations pane clicked. From the slide as it was last laid
// out: nothing if the text has changed since.
void
Edit_PickPiece(App_State* app_state, StateOp_List* ops, Edit_PickPieceOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || editor->edit_count != g_edit_view.hits_edit_count) {
      return;
   }
   _Edit_TakeOutNewBox(app_state);
   g_edit_view.picked_kinds[0] = params->kind;
   g_edit_view.picked_idxs[0] = params->idx;
   g_edit_view.picked_count = 1;
   _Edit_PickedSnapshot(app_state);
}
STATE_OP(Edit_PickPiece)

// A box drawn on the preview's slide where nothing is: a text box there
// (_Edit_AddTextBox), at rect, in parts of the page. From the slide as it
// was last laid out: nothing if the text has changed since.
void
Edit_AddTextBox(App_State* app_state, StateOp_List* ops, Edit_AddTextBoxOpParams* params) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || editor->edit_count != g_edit_view.hits_edit_count) {
      return;
   }
   g_edit_view.picked_count = 0;
   U64 slide_idx = app_state->slide_idx;
   // One made before and left as it was: this one is in its place.
   if (g_edit_view.has_new_box) {
      editor->cursor = editor->mark = g_edit_view.new_box_range.min;
      _Edit_TakeOutNewBox(app_state);
   }
   FR_SyncDeck(app_state);
   _Edit_AddTextBox(app_state, ops, slide_idx, params->rect);
}
STATE_OP(Edit_AddTextBox)

// Delete or Backspace with pieces picked whole: all of them taken out
// (_Edit_DeletePieces).
void
Edit_DeletePiece(App_State* app_state, StateOp_List* ops) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || !Edit_PickedIsGood(app_state)) {
      return;
   }
   U64 count = g_edit_view.picked_count;
   g_edit_view.picked_count = 0;
   FR_SyncDeck(app_state);
   if (_Edit_DeletePieces(app_state, g_edit_view.picked_slide_idx, g_edit_view.picked_kinds, g_edit_view.picked_idxs, count)) {
      String8 what = (count == 1) ? _Edit_PieceName(g_edit_view.picked_kinds[0])
                                  : PushStr8F(ops->arena, "%llu pieces", (unsigned long long)count);
      StateOp_App_Notice(ops)->notice = PushStr8F(ops->arena, "%S taken out. Ctrl+Z brings %s back", what, (count == 1) ? "it" : "them");
   }
}
STATE_OP_NO_PARAMS(Edit_DeletePiece)

// Ctrl+C, or Ctrl+X with is_cut, with pieces picked whole: copied, as
// pieces (g_edit_view.clip) and as their lines on the system's clipboard -
// and with is_cut taken out.
void
Edit_CopyPieces(App_State* app_state, StateOp_List* ops, Edit_CopyPiecesOpParams* params) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || !Edit_PickedIsGood(app_state)) {
      return;
   }
   FR_SyncDeck(app_state);
   if (g_edit_view.clip_arena == 0) {
      g_edit_view.clip_arena = ArenaAlloc();
   }
   ArenaClear(g_edit_view.clip_arena);
   g_edit_view.clip_count = _Edit_ClipFromPicked(g_edit_view.clip_arena, app_state, g_edit_view.clip);
   g_edit_view.clip_slide_idx = app_state->slide_idx;
   g_edit_view.clip_paste_count = 0;
   if (g_edit_view.clip_count == 0) {
      return;
   }

   // Their lines, as text: pasted anywhere else, they are what was copied.
   String8List lines = {0};
   for (U64 i = 0; i < g_edit_view.clip_count; i += 1) {
      Str8ListPush(g_edit_view.clip_arena, &lines, g_edit_view.clip[i].lines);
   }
   g_edit_view.clip_text = Str8ListJoin(g_edit_view.clip_arena, &lines, 0);
   Core_WM_SetClipboardText(g_edit_view.clip_text);

   U64 count = g_edit_view.clip_count;
   if (params->is_cut) {
      U64 picked = g_edit_view.picked_count;
      g_edit_view.picked_count = 0;
      _Edit_DeletePieces(app_state, app_state->slide_idx, g_edit_view.picked_kinds, g_edit_view.picked_idxs, picked);
      // Pasted back on this slide, it goes where it was.
      g_edit_view.clip_paste_count = (U64)-1;
   }
   StateOp_App_Notice(ops)->notice = PushStr8F(ops->arena, "%s %llu piece%s. Ctrl+V pastes %s", params->is_cut ? "Cut" : "Copied",
                                               (unsigned long long)count, (count == 1) ? "" : "s", (count == 1) ? "it" : "them");
}
STATE_OP(Edit_CopyPieces)

// Ctrl+V, with the clipboard as copying the pieces left it: they go on the
// slide showing, and are picked.
void
Edit_PastePieces(App_State* app_state, StateOp_List* ops) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || g_edit_view.clip_count == 0) {
      return;
   }
   FR_SyncDeck(app_state);
   U64 slide_idx = app_state->slide_idx;
   F32 offset = 0;
   if (slide_idx == g_edit_view.clip_slide_idx) {
      g_edit_view.clip_paste_count += 1; // from -1 after a cut: 0, where it was
      offset = _EDIT_PASTE_STEP * (F32)g_edit_view.clip_paste_count;
   }
   _Edit_PastePieces(app_state, ops, slide_idx, g_edit_view.clip, g_edit_view.clip_count, offset, 0);
}
STATE_OP_NO_PARAMS(Edit_PastePieces)

// Ctrl+D with pieces picked whole: a copy of them a little down and right,
// picked in their place. The clipboard is left as it is.
void
Edit_DuplicatePieces(App_State* app_state, StateOp_List* ops) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || !Edit_PickedIsGood(app_state)) {
      return;
   }
   FR_SyncDeck(app_state);
   Temp            scratch = ScratchBegin(0, 0);
   Edit_ClipPiece* pieces = PushArray(scratch.arena, Edit_ClipPiece, VIEW_MAX_BOXES);
   U64             count = _Edit_ClipFromPicked(scratch.arena, app_state, pieces);
   _Edit_PastePieces(app_state, ops, app_state->slide_idx, pieces, count, _EDIT_PASTE_STEP, 0);
   ScratchEnd(scratch);
}
STATE_OP_NO_PARAMS(Edit_DuplicatePieces)

// Ctrl+Shift+] and Ctrl+Shift+[ with pieces picked whole: in front of the
// slide's other pieces, or with to_back behind them.
//
// What is over what is the order of the lines (view.c): the slide's
// pictures and blocks are one stack, each drawn over those whose lines
// are before its own, and the title over them all. So a piece is brought
// to the front by moving its lines to the end of the slide's, and sent to
// the back by moving them to its start (_Edit_PastePieces) - a picture
// over a text box as well as a text box over a picture. The title's place
// is its own. A block with no @place line gets one, where it is.
void
Edit_OrderPieces(App_State* app_state, StateOp_List* ops, Edit_OrderPiecesOpParams* params) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || !Edit_PickedIsGood(app_state) || !Place_BoxesAreGood(app_state)) {
      return;
   }
   FR_SyncDeck(app_state);

   // Not the title. And in the order they are in now, which they keep
   // among themselves.
   U64 count = 0;
   for (U64 i = 0; i < g_edit_view.picked_count; i += 1) {
      if (g_edit_view.picked_kinds[i] != Deck_PlaceKind_Title) {
         g_edit_view.picked_kinds[count] = g_edit_view.picked_kinds[i];
         g_edit_view.picked_idxs[count] = g_edit_view.picked_idxs[i];
         count += 1;
      }
   }
   g_edit_view.picked_count = count;
   if (count == 0) {
      StateOp_App_Notice(ops)->notice = Str8Lit("The title is always on top: its line starts the slide");
      return;
   }
   for (U64 i = 1; i < count; i += 1) {
      for (U64 k = i; k > 0; k -= 1) {
         B32 is_after = (g_edit_view.picked_kinds[k - 1] > g_edit_view.picked_kinds[k] ||
                         (g_edit_view.picked_kinds[k - 1] == g_edit_view.picked_kinds[k] &&
                          g_edit_view.picked_idxs[k - 1] > g_edit_view.picked_idxs[k]));
         if (!is_after) {
            break;
         }
         Deck_PlaceKind kind = g_edit_view.picked_kinds[k - 1];
         U64            idx = g_edit_view.picked_idxs[k - 1];
         g_edit_view.picked_kinds[k - 1] = g_edit_view.picked_kinds[k];
         g_edit_view.picked_idxs[k - 1] = g_edit_view.picked_idxs[k];
         g_edit_view.picked_kinds[k] = kind;
         g_edit_view.picked_idxs[k] = idx;
      }
   }

   Temp            scratch = ScratchBegin(0, 0);
   Edit_ClipPiece* pieces = PushArray(scratch.arena, Edit_ClipPiece, VIEW_MAX_BOXES);
   U64             clip_count = _Edit_ClipFromPicked(scratch.arena, app_state, pieces);
   if (clip_count == count) {
      Deck_PlaceKind kinds[VIEW_MAX_BOXES];
      U64            idxs[VIEW_MAX_BOXES];
      MemoryCopy(kinds, g_edit_view.picked_kinds, sizeof(kinds));
      MemoryCopy(idxs, g_edit_view.picked_idxs, sizeof(idxs));
      U64 slide_idx = app_state->slide_idx;
      U64 undo_before = editor->undo_count;
      g_edit_view.picked_count = 0;
      if (_Edit_DeletePieces(app_state, slide_idx, kinds, idxs, count)) {
         FR_SyncDeck(app_state);
         _Edit_PastePieces(app_state, ops, slide_idx, pieces, clip_count, 0, params->to_back);
         Editor_JoinUndoSince(editor, undo_before);
         StateOp_App_Notice(ops)->notice = params->to_back ? Str8Lit("Sent to the back") : Str8Lit("Brought to the front");
      }
   }
   ScratchEnd(scratch);
}
STATE_OP(Edit_OrderPieces)

// The right-click menu's "Set as background" and "Remove background". A
// slide's background is the picture-behind layout's picture (deck's
// Deck_BackgroundOf): the slide's first picture. So the picture picked is
// sent to the back - its lines first of the slide's, as Ctrl+Shift+[ does -
// and the slide's @layout line made picture-behind; one that was the
// background before is an ordinary picture again, where its lines are.
// removes: the @layout line taken out, and the picture is an ordinary one
// where it is. Either is one step to undo.
void
Edit_SetBackground(App_State* app_state, StateOp_List* ops, Edit_SetBackgroundOpParams* params) {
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
         Edit_TakeOutLine(editor, slide->layout_line);
         StateOp_App_Notice(ops)->notice = Str8Lit("The background is an ordinary picture again");
      }
   } else {
      B32 is_picked = (g_edit_view.picked_count == 1 && g_edit_view.picked_kinds[0] == Deck_PlaceKind_Picture &&
                       g_edit_view.picked_idxs[0] == params->idx && params->idx < deck->slides[slide_idx].picture_count);
      if (!is_picked) {
         return;
      }
      if (params->idx != 0) {
         Edit_OrderPiecesOpParams to_back = {1};
         Edit_OrderPieces(app_state, ops, &to_back);
         FR_SyncDeck(app_state);
      }
      _Edit_WriteLayout(editor, app_state->deck, slide_idx, Deck_Layout_PictureBehind);
      Editor_JoinUndoSince(editor, undo_before);
      g_edit_view.picked_count = 0;
      StateOp_App_Notice(ops)->notice = Str8Lit("Set as the slide's background: right-click the slide's open space to remove it");
   }
   editor->last_input_us = NowTimeUS();
}
STATE_OP(Edit_SetBackground)

// Ctrl+Shift+N with pieces picked whole: they are taken off the slide - a
// board, most often - and written as a slide of their own at the deck's
// end, so slides made this way are in the order they were made. The first
// block's first line is the new slide's title, if it is a heading or plain
// words; its other lines are the slide's body, and each other block is an
// @box of it. They keep their sizes and colours, and not their places:
// the new slide's layout puts them. One step to undo.
void
Edit_LiftPieces(App_State* app_state, StateOp_List* ops) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || !Edit_PickedIsGood(app_state) || !Place_BoxesAreGood(app_state)) {
      return;
   }
   FR_SyncDeck(app_state);
   Temp            scratch = ScratchBegin(0, 0);
   Edit_ClipPiece* pieces = PushArray(scratch.arena, Edit_ClipPiece, VIEW_MAX_BOXES);
   U64             count = _Edit_ClipFromPicked(scratch.arena, app_state, pieces);

   // The new slide's lines: the blocks, then the pictures.
   String8List added = {0};
   Str8ListPush(scratch.arena, &added, Str8Lit("@slide\n"));
   B32 has_block = 0;
   for (U64 i = 0; i < count; i += 1) {
      Edit_ClipPiece* piece = &pieces[i];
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
   MemoryCopy(kinds, g_edit_view.picked_kinds, sizeof(kinds));
   MemoryCopy(idxs, g_edit_view.picked_idxs, sizeof(idxs));
   U64 picked = g_edit_view.picked_count;
   U64 undo_before = editor->undo_count;
   g_edit_view.picked_count = 0;
   if (count != 0 && count == picked && _Edit_DeletePieces(app_state, app_state->slide_idx, kinds, idxs, picked)) {
      // Under the text's last line with anything on it, an empty line
      // between. The cursor stays where taking the pieces out left it: on
      // the board, for the next.
      String8 text = Editor_Text(editor);
      U64     end = text.size;
      while (end > 0 && (text.str[end - 1] == '\n' || text.str[end - 1] == ' ' || text.str[end - 1] == '\t')) {
         end -= 1;
      }
      String8 joined = PushStr8F(scratch.arena, "%s%S", (end != 0) ? "\n\n" : "", body);
      _Edit_ReplaceKeepingCursor(editor, end, text.size, joined);
      Editor_JoinUndoSince(editor, undo_before);
      FR_SyncDeck(app_state);
      StateOp_App_Notice(ops)->notice = PushStr8F(ops->arena, "Moved to a new slide, the deck's last: slide %llu",
                                                  (unsigned long long)app_state->deck->slide_count);
   }
   ScratchEnd(scratch);
}
STATE_OP_NO_PARAMS(Edit_LiftPieces)

// A drag on the slide's open space: every piece the box drawn touches is
// picked whole - in place of those picked already, or with adds (Shift)
// with them. rect: in pixels, of the slide as it was last laid out -
// nothing if the text has changed since.
void
Edit_PickRect(App_State* app_state, StateOp_List* ops, Edit_PickRectOpParams* params) {
   UnusedVariable(ops);
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || editor->edit_count != g_edit_view.hits_edit_count || app_state->slide_idx >= app_state->deck->slide_count) {
      return;
   }
   if (!Edit_PickedIsGood(app_state) || !params->adds) {
      g_edit_view.picked_count = 0;
   }
   Deck_Slide* slide = &app_state->deck->slides[app_state->slide_idx];
   Rng2F32     rect = params->rect;
   for (U64 i = 0; i < g_edit_view.box_count && g_edit_view.picked_count < VIEW_MAX_BOXES; i += 1) {
      View_Box* box = &g_edit_view.boxes[i];
      B32 touches = (box->rect.min.x < rect.max.x && box->rect.max.x > rect.min.x && box->rect.min.y < rect.max.y &&
                     box->rect.max.y > rect.min.y);
      if (!touches || (box->kind == Deck_PlaceKind_Picture && box->idx >= slide->picture_count) ||
          _Edit_PickedIndexOf(box->kind, box->idx) >= 0) {
         continue;
      }
      g_edit_view.picked_kinds[g_edit_view.picked_count] = box->kind;
      g_edit_view.picked_idxs[g_edit_view.picked_count] = box->idx;
      g_edit_view.picked_count += 1;
   }
   g_caret_view.focus_hidden = 0;
   _Edit_PickedSnapshot(app_state);
}
STATE_OP(Edit_PickRect)
