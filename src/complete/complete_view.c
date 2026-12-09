// The complete layer's drawing: the list under an @ line. Included by complete.c, never by
// main.c. It reads state and pushes ops.

////////////////////////////////
//~ bgz: the list, in the UI layer
//
// With no list, a hint of what the line still wants (_Complete_HintFromState).
//
// Under the word, or over it when there is no room under: a panel with a
// row for each item, the name and then what it does, dimmer. The one
// selected is on a wash. It takes no clicks: the keys are Complete_Input's.

void
Complete_Build(const App_State* app_state, Editor_Box box, Vec2F32 window_dim, F32 ui, F32 px) {
   Complete_List list = Complete_ListFromState(app_state, app_state->frame_arena);
   if (list.count == 0) {
      //- bgz: no list: the hint, if the line has one, after the cursor in
      // the text's own font, dim
      String8 hint = _Complete_HintFromState(app_state, app_state->frame_arena);
      if (hint.size != 0) {
         Rng2F32 at = Editor_RectFromPos(app_state->editor, app_state->frame_arena, box, app_state->editor->cursor);
         if (at.max.y > at.min.y) {
            Vec4F32 color = UI_ThemeColor(Str8Lit("dim"), UI_ColorSlot_Text);
            color.w *= 0.75f;
            UIBuild_Words(box.font, box.px, at.min, color, hint, "###complete hint");
         }
      }
      return;
   }
   Rng2F32 word = Editor_RectFromPos(app_state->editor, app_state->frame_arena, box, list.word_start);
   if (word.max.y <= word.min.y) {
      // The word is scrolled out of the box.
      return;
   }

   FNT_Tag name_font = app_state->fonts.mono;
   FNT_Tag what_font = app_state->fonts.regular;
   F32     line_h = Max(Text_LineHeight(name_font, px), Text_LineHeight(what_font, px));
   F32     row_h = (F32)(S32)(line_h * 1.45f);
   F32     pad = (F32)(S32)(10.0f * ui);

   // Ten rows at most, scrolled to keep the one selected in view.
   U64 shown = Min(list.count, _COMPLETE_ROWS_SHOWN);
   U64 first = (list.selected_idx >= shown) ? list.selected_idx - shown + 1 : 0;

   F32 name_w = 0;
   F32 what_w = 0;
   for (U64 i = 0; i < list.count; i += 1) {
      name_w = Max(name_w, Text_Width(name_font, px, list.v[i].name));
      what_w = Max(what_w, Text_Width(what_font, px, list.v[i].what));
   }
   F32 width = (F32)(S32)(pad + name_w + (what_w > 0 ? pad * 2.0f + what_w : 0) + pad);
   F32 height = row_h * (F32)shown + pad * 0.5f;

   F32 x = Clamp(0, word.min.x - pad, Max(window_dim.x - width, 0));
   F32 y = word.max.y + 2.0f * ui;
   if (y + height > window_dim.y && word.min.y - 2.0f * ui - height >= 0) {
      y = word.min.y - 2.0f * ui - height;
   }
   x = (F32)(S32)x;
   y = (F32)(S32)y;

   Vec4F32 name_color = UI_ThemeColor(Str8Lit("syntax"), UI_ColorSlot_Text);
   Vec4F32 what_color = UI_ThemeColor(Str8Lit("dim"), UI_ColorSlot_Text);

   // What is built first is drawn over what is built after: the words, the
   // wash under the one selected, then the panel under all of it.
   F32 row_y = y + (F32)(S32)(pad * 0.25f);
   for (U64 i = first; i < first + shown; i += 1) {
      Complete_Item* item = &list.v[i];
      F32            text_y = (F32)(S32)(row_y + (row_h - line_h) * 0.5f);
      UIBuild_Words(name_font, px, V2F32(x + pad, text_y), name_color, item->name, "###complete name %llu", (unsigned long long)i);
      if (item->what.size != 0) {
         UIBuild_Words(what_font, px, V2F32(x + pad + name_w + pad * 2.0f, text_y), what_color, item->what, "###complete what %llu",
                       (unsigned long long)i);
      }
      if (i == list.selected_idx) {
         UI_SetNextBackgroundColor(V4F32(0.22f, 0.32f, 0.55f, 1.0f));
         UIBuild_RectBox(UI_BoxFlag_DrawBackground, R2F32P(x, row_y, x + width, row_y + row_h), "###complete selected");
      }
      row_y += row_h;
   }

   UI_SetNextBackgroundColor(V4F32(0.12f, 0.125f, 0.145f, 1.0f));
   UI_Box* panel = UIBuild_RectBox(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawBorder, R2F32P(x, y, x + width, y + height), "###complete panel");
   panel->border_color = V4F32(1, 1, 1, 0.16f);
}
