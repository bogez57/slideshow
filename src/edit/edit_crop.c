// The edit screen's ops on a picture's @crop, @rotate and @flip, and what
// crop mode draws with. Part of edit.c, which includes it.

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
_Edit_TurnCode(Deck_Picture* picture) {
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
_Edit_FileFromShown(Vec2F32 p, U32 code) {
   if (code & 4) p.x = 1.0f - p.x;
   if (code & 8) p.y = 1.0f - p.y;
   return Deck_FileFromTurned(p, code & 3);
}
PRIVATE Vec2F32
_Edit_ShownFromFile(Vec2F32 p, U32 code) {
   Vec2F32 result = Deck_TurnedFromFile(p, code & 3);
   if (code & 4) result.x = 1.0f - result.x;
   if (code & 8) result.y = 1.0f - result.y;
   return result;
}

// A rect of parts, the same way: its corners through, then which is which.
PRIVATE Rng2F32
_Edit_RectThroughTurns(Rng2F32 rect, U32 turns, B32 to_file) {
   Vec2F32 a = to_file ? _Edit_FileFromShown(rect.min, turns) : _Edit_ShownFromFile(rect.min, turns);
   Vec2F32 b = to_file ? _Edit_FileFromShown(rect.max, turns) : _Edit_ShownFromFile(rect.max, turns);
   return R2F32P(Min(a.x, b.x), Min(a.y, b.y), Max(a.x, b.x), Max(a.y, b.y));
}

// Where the preview last drew the slide's idx-th picture, in pixels: 0 if
// it did not.
PRIVATE B32
_Edit_PictureDrawn(U64 idx, Rng2F32* rect_out) {
   B32 result = 0;
   for (U64 k = 0; k < g_edit_view.box_count && !result; k += 1) {
      if (g_edit_view.boxes[k].kind == Deck_PlaceKind_Picture && g_edit_view.boxes[k].idx == idx) {
         *rect_out = g_edit_view.boxes[k].rect;
         result = 1;
      }
   }
   return result;
}

// A rect in pixels on the preview's page, in parts of the page.
PRIVATE Rng2F32
_Edit_PageParts(Rng2F32 rect) {
   Rng2F32 page = g_edit_view.page;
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
_Edit_WholeFromKept(Rng2F32 drawn, Rng2F32 keep) {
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
_Edit_WritePicturePlace(App_State* app_state, U64 idx, Rng2F32 place) {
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
   Edit_PutLineFor(app_state->editor, slide, Deck_PlaceKind_Picture, idx, picture->place.has_line, picture->place.line, line);
   ScratchEnd(scratch);
}

// The idx-th picture of the slide showing, if it is one that can be turned
// and cropped - a file's, not a shape or a sound - after the deck is read
// again.
PRIVATE Deck_Picture*
_Edit_CroppablePicture(App_State* app_state, U64 idx) {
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
Edit_SetTurns(App_State* app_state, StateOp_List* ops, Edit_SetTurnsOpParams* params) {
   UnusedVariable(ops);
   Deck_Picture* picture = _Edit_CroppablePicture(app_state, params->idx);
   if (picture == 0 || Video_NameIsVideo(picture->path) || Video_NameIsMovingPicture(picture->path)) {
      return;
   }
   Editor_Editor* editor = app_state->editor;
   Deck_Slide*    slide = &app_state->deck->slides[app_state->slide_idx];
   B32            was_picked = Edit_PickedIsGood(app_state);
   U64            undo_before = editor->undo_count;
   if ((params->turns & 3) == 0) {
      if (picture->has_turns) {
         Edit_TakeOutLine(editor, picture->turns_line);
      }
   } else {
      Temp    scratch = ScratchBegin(0, 0);
      String8 line = PushStr8F(scratch.arena, "@rotate picture %u", (params->turns & 3) * 90);
      Edit_PutLineFor(editor, slide, Deck_PlaceKind_Picture, params->idx, picture->has_turns, picture->turns_line, line);
      ScratchEnd(scratch);
   }
   if (params->has_place) {
      _Edit_WritePicturePlace(app_state, params->idx, params->place);
   }
   Editor_JoinUndoSince(editor, undo_before);
   Edit_KeepPicked(app_state, was_picked);
   editor->last_input_us = NowTimeUS();
}
STATE_OP(Edit_SetTurns)

// The picture's @flip line written, over the one it has, or taken out: one
// step to undo. Its shape is as it was, so its @place too.
void
Edit_SetFlip(App_State* app_state, StateOp_List* ops, Edit_SetFlipOpParams* params) {
   UnusedVariable(ops);
   Deck_Picture* picture = _Edit_CroppablePicture(app_state, params->idx);
   if (picture == 0) {
      return;
   }
   Editor_Editor* editor = app_state->editor;
   Deck_Slide*    slide = &app_state->deck->slides[app_state->slide_idx];
   B32            was_picked = Edit_PickedIsGood(app_state);
   if (!params->flip_x && !params->flip_y) {
      if (picture->has_flip) {
         Edit_TakeOutLine(editor, picture->flip_line);
      }
   } else {
      String8 line = (params->flip_x && params->flip_y) ? Str8Lit("@flip picture across down")
                     : params->flip_x                   ? Str8Lit("@flip picture across")
                                                        : Str8Lit("@flip picture down");
      Edit_PutLineFor(editor, slide, Deck_PlaceKind_Picture, params->idx, picture->has_flip, picture->flip_line, line);
   }
   Edit_KeepPicked(app_state, was_picked);
   editor->last_input_us = NowTimeUS();
}
STATE_OP(Edit_SetFlip)

// The picture's @crop line written, over the one it has, or taken out, and
// its @place line with has_place: one step to undo.
void
Edit_SetCrop(App_State* app_state, StateOp_List* ops, Edit_SetCropOpParams* params) {
   UnusedVariable(ops);
   Deck_Picture* picture = _Edit_CroppablePicture(app_state, params->idx);
   if (picture == 0) {
      return;
   }
   Editor_Editor* editor = app_state->editor;
   Deck_Slide*    slide = &app_state->deck->slides[app_state->slide_idx];
   B32            was_picked = Edit_PickedIsGood(app_state);
   U64            undo_before = editor->undo_count;
   if (!params->has_crop) {
      if (picture->has_crop) {
         Edit_TakeOutLine(editor, picture->crop_line);
      }
   } else {
      Rng2F32 crop = params->crop;
      Temp    scratch = ScratchBegin(0, 0);
      String8 line = PushStr8F(scratch.arena, "@crop picture %.3f %.3f %.3f %.3f", crop.min.x, crop.min.y, crop.max.x - crop.min.x,
                               crop.max.y - crop.min.y);
      Edit_PutLineFor(editor, slide, Deck_PlaceKind_Picture, params->idx, picture->has_crop, picture->crop_line, line);
      ScratchEnd(scratch);
   }
   if (params->has_place) {
      _Edit_WritePicturePlace(app_state, params->idx, params->place);
   }
   Editor_JoinUndoSince(editor, undo_before);
   Edit_KeepPicked(app_state, was_picked);
   editor->last_input_us = NowTimeUS();
}
STATE_OP(Edit_SetCrop)

// Crop mode: the picture drawn whole at crop_full, its @crop off, on every
// drawing of the slide - drawn, a copy of slide_idx made to be drawn - as a
// piece being dragged is (place\place.c). Nothing is written until crop mode
// is done.
PRIVATE void
_Edit_PutCrop(U64 slide_idx, Deck_Slide* drawn) {
   if (g_edit_view.crop_open && slide_idx == g_edit_view.crop_slide_idx && g_edit_view.crop_idx < drawn->picture_count) {
      Deck_Picture* picture = &drawn->pictures[g_edit_view.crop_idx];
      picture->place.is_set = 1;
      picture->place.rect = g_edit_view.crop_full;
      picture->has_crop = 0;
   }
}

// Crop mode done: what it keeps written.
PRIVATE void
_Edit_CropDone(const App_State* app_state) {
   Deck_Deck* deck = app_state->deck;
   if (g_edit_view.crop_slide_idx < deck->slide_count && g_edit_view.crop_idx < deck->slides[g_edit_view.crop_slide_idx].picture_count) {
      Deck_Picture* picture = &deck->slides[g_edit_view.crop_slide_idx].pictures[g_edit_view.crop_idx];
      U32           turns = _Edit_TurnCode(picture);
      Rng2F32       keep = g_edit_view.crop_keep;
      Rng2F32       full = g_edit_view.crop_full;
      Vec2F32       full_dim = Dim2F32(full);
      F32           edge = 0.002f;
      Edit_SetCropOpParams* set = StateOp_Edit_SetCrop(app_state->op_list);
      set->idx = g_edit_view.crop_idx;
      set->has_crop = !(keep.min.x < edge && keep.min.y < edge && keep.max.x > 1.0f - edge && keep.max.y > 1.0f - edge);
      set->crop = _Edit_RectThroughTurns(keep, turns, 1);
      set->has_place = 1;
      set->place = R2F32P(full.min.x + keep.min.x * full_dim.x, full.min.y + keep.min.y * full_dim.y, full.min.x + keep.max.x * full_dim.x,
                          full.min.y + keep.max.y * full_dim.y);
   }
   g_edit_view.crop_open = 0;
   g_edit_view.crop_held = 0;
}
