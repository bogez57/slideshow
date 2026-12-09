// The open layer's drawing: the panel. Included by open.c, never by
// main.c. It reads state and pushes ops.

////////////////////////////////
//~ bgz: the panel, in the UI layer
//
//    backdrop    the whole window, dimmed: a click on it closes the panel, and
//                it takes every click and turn of the wheel that misses the
//                panel, so nothing underneath gets them
//       panel    title, the rows (UI_ScrollRows), foot
//
// Built first in the frame's UI build, so it is drawn over everything else
// and asked for clicks first.

// The strip across the panel's top: the title, and at its right, smaller,
// the keys - or a notice.
PRIVATE void
_Open_BuildTitle(const App_State* app_state, Rng2F32 rect, F32 pad, F32 ui, String8 title, String8 right_tag, String8 right) {
   UI_SetNextPrefWidth(UI_Px(Dim2F32(rect).x, 1));
   UI_SetNextPrefHeight(UI_Px(Dim2F32(rect).y, 1));
   UI_SetNextChildLayoutAxis(Axis2_X);
   UI_SetNextColorTag(Str8Lit("panel_bar"));
   UI_Box* bar = UI_BuildBoxFromStringf(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clip, "###open title");
   UI_Parent(bar) UI_PrefHeight(UI_Pct(1, 1)) {
      UI_Spacer(UI_Px(pad, 1));
      UI_SetNextPrefWidth(UI_Pct(1, 0));
      UI_SetNextFont(app_state->fonts.bold);
      UI_SetNextFontSize(UIBuild_FontSize((F32)(S32)(20.0f * ui)));
      UI_Label(title);
      UI_SetNextPrefWidth(UI_TextDim(1, 1));
      UI_SetNextColorTag(right_tag);
      UI_Label(right);
      UI_Spacer(UI_Px(pad, 1));
   }
}

// A button in the strip along the panel's bottom. 1 when it is clicked.
PRIVATE B32
_Open_BuildButton(String8 name, F32 h, F32 ui, U64 idx) {
   UI_SetNextPrefWidth(UI_TextDim(28.0f * ui, 1));
   UI_SetNextPrefHeight(UI_Px(h, 1));
   UI_SetNextTextAlignment(UI_TextAlign_Center);
   UI_SetNextBackgroundColor(V4F32(1, 1, 1, 0.07f));
   UI_SetNextCornerRadius00(4.0f * ui);
   UI_SetNextCornerRadius01(4.0f * ui);
   UI_SetNextCornerRadius10(4.0f * ui);
   UI_SetNextCornerRadius11(4.0f * ui);
   UI_SetNextColorTag(Str8Lit("action"));
   // Keyed by its place, showing only its name (the screen is built with
   // UI_BoxFlag_DisableIDString: a "###" in what is shown would be shown).
   UI_Box* button = UI_BuildBoxFromStringf(UI_BoxFlag_DrawBackground | UI_BoxFlag_DrawText | UI_BoxFlag_Clickable,
                                           "open button %llu", (unsigned long long)idx);
   UI_BoxEquipDisplayString(button, name);
   UI_Signal signal = UI_SignalFromBox(button);
   if (UI_Hovering(signal)) {
      button->background_color = V4F32(1, 1, 1, 0.18f);
   }
   return !!UI_Clicked(signal);
}

// A path that is wider than room, px tall in font, with its front left off -
// "...\talks\intro\slides.md" - at a \ , as much of its end as fits. The
// end is what tells decks apart: the decks opened lately are often in
// folders deep under the same one, and cut off at the right, every one of
// their lines reads the same. A path that fits is as it is.
PRIVATE String8
_Open_FitPath(Arena* arena, FNT_Tag font, F32 px, String8 path, F32 room) {
   String8 result = path;
   if (Text_Width(font, px, path) > room) {
      String8 dots = Str8Lit("...");
      // The last part alone, if nothing longer fits: cut at the right then,
      // as any line too long for the panel is.
      result = PushStr8F(arena, "%S\\%S", dots, Str8SkipLastSlash(path));
      for (U64 i = 1; i < path.size; i += 1) {
         if (path.str[i - 1] == '\\' || path.str[i - 1] == '/') {
            String8 tail = Str8Skip(path, i);
            String8 fitted = PushStr8F(arena, "%S\\%S", dots, tail);
            if (Text_Width(font, px, fitted) <= room) {
               result = fitted;
               break;
            }
         }
      }
   }
   return result;
}

void
Open_Build(const App_State* app_state, Vec2F32 window_dim) {
   // The rows, read again every so often, and at once for a folder just gone
   // into. Before the layout: the panel is as tall as its rows.
   U64 scan_us = (U64)(_OPEN_SCAN_SECONDS * 1000000.0f);
   if (_open_view.scanned_us == 0 || NowTimeUS() - _open_view.scanned_us >= scan_us) {
      _Open_Scan(app_state);
   }

   _Open_Layout layout = _Open_LayoutFromWindowDim(window_dim, _open_view.row_count);
   F32          ui = layout.ui;
   F32          pad = 18.0f * ui;
   F32          indent = 22.0f * ui;
   F32          panel_w = Dim2F32(layout.panel).x;
   // Where the second column starts.
   F32          second_x = (F32)(S32)(panel_w * 0.46f);
   FNT_Tag      regular = app_state->fonts.regular;
   Temp         scratch = ScratchBegin(0, 0);

   // The row clicked, if one was.
   Open_Row* picked = 0;

   UI_SetNextRect(R2F32P(0, 0, window_dim.x, window_dim.y));
   UI_SetNextColorTag(Str8Lit("backdrop"));
   UI_Box* backdrop = UI_BuildBoxFromStringf(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clickable | UI_BoxFlag_Scroll,
                                             "###open backdrop");

   UI_Parent(backdrop) UI_FontSize(UIBuild_FontSize(layout.ui_px)) {
      UI_SetNextFixedX(layout.panel.min.x);
      UI_SetNextFixedY(layout.panel.min.y);
      UI_SetNextPrefWidth(UI_Px(Dim2F32(layout.panel).x, 1));
      UI_SetNextPrefHeight(UI_Px(Dim2F32(layout.panel).y, 1));
      UI_SetNextChildLayoutAxis(Axis2_Y);
      UI_SetNextColorTag(Str8Lit("panel"));
      UI_Box* panel = UI_BuildBoxFromStringf(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clickable | UI_BoxFlag_Scroll |
                                                 UI_BoxFlag_Clip,
                                             "###open panel");

      UI_Parent(panel) {
         //- bgz: the title, and beside it the keys - or a notice
         {
            String8 notice = FR_CurrentNotice(app_state);
            if (notice.size != 0) {
               _Open_BuildTitle(app_state, layout.title, pad, ui, Str8Lit("Open a deck"), Str8Lit("notice"), notice);
            } else {
               _Open_BuildTitle(app_state, layout.title, pad, ui, Str8Lit("Open a deck"), Str8Lit("dim"),
                                Str8Lit("Backspace: up      Esc: close"));
            }
         }

         //- bgz: the rows
         //
         // What a row is, by its colour - and for the ones that are not a
         // name, said beside it. A label row says what the rows under it are,
         // and takes no clicks.
         UI_ScrollRowsFlags scroll_flags = UI_ScrollRowsFlag_RowClicks;
         UI_ScrollRowsFrame rows_frame = UI_ScrollRowsBegin(&_open_view.scroll, Dim2F32(layout.rows),
                                                            (S64)_open_view.row_count, layout.row_h, 0,
                                                            scroll_flags, "###open rows");
         UI_ScrollRowsEnd(&_open_view.scroll, &rows_frame, 0, scroll_flags);

         UI_Parent(rows_frame.rows_box) UI_ColorTag(Str8Lit("row")) {
            for (S64 row_idx = rows_frame.first_row; row_idx < rows_frame.last_row; row_idx += 1) {
               Open_Row* row = &_open_view.rows[row_idx];
               B32       is_label = (row->kind == Open_RowKind_Label);

               UI_BoxFlags flags = is_label ? 0 : (UI_BoxFlag_Clickable | UI_BoxFlag_DrawBackground);
               UI_Box*     row_box = UI_ListRow(layout.row_h, 0, flags, "###open row %lld", row_idx);

               // What a row is, by its colour. A section's heading is on
               // a band of its own, across the panel.
               //
               // Two columns: the second starts at the same place on every
               // row that has one.
               String8 color_tag = Str8Lit("");
               String8 label = row->label;
               String8 second = {0};
               F32     left = is_label ? pad : pad + indent;
               UI_IconKind icon = UI_IconKind_Null;
               switch (row->kind) {
                  case Open_RowKind_Label: {
                     second = row->path;
                     if (label.size != 0) {
                        row_box->flags |= UI_BoxFlag_DrawBackground;
                        row_box->background_color = UI_ThemeColor(Str8Lit("header"), UI_ColorSlot_Background);
                     }
                  } break;
                  case Open_RowKind_Recent: {
                     color_tag = Str8Lit("deck");
                     icon = UI_IconKind_File;
                     // The deck's name with the folder it is in, which is
                     // what tells decks apart - most are slides.md - and
                     // where that folder is in the second column.
                     String8 folder = Str8ChopLastSlash(row->path);
                     String8 above = Str8ChopLastSlash(folder);
                     if (above.size != 0 && above.size < folder.size) {
                        label = Str8Skip(row->path, above.size + 1);
                        second = above;
                     }
                  } break;
                  case Open_RowKind_Deck: {
                     color_tag = Str8Lit("deck");
                     icon = UI_IconKind_File;
                  } break;
                  case Open_RowKind_Up:
                  case Open_RowKind_Folder: {
                     color_tag = Str8Lit("folder");
                     icon = (row->kind == Open_RowKind_Up) ? UI_IconKind_FolderOpen : UI_IconKind_FolderClosed;
                  } break;
                  default: {
                  } break;
               }

               FNT_Tag label_font = is_label ? app_state->fonts.bold : regular;
               F32     gap = 18.0f * ui;
               // The icons' column: every row that can be clicked has it.
               F32     icon_w = is_label ? 0 : (F32)(S32)(layout.ui_px * 1.7f);
               F32     label_w = panel_w - left - icon_w - pad;
               if (second.size != 0) {
                  label_w = second_x - left - icon_w;
                  second = _Open_FitPath(scratch.arena, regular, layout.ui_px, second, panel_w - second_x - pad);
               }
               label = _Open_FitPath(scratch.arena, label_font, layout.ui_px, label, label_w - gap);

               UI_Parent(row_box) UI_PrefHeight(UI_Pct(1, 1)) {
                  UI_Spacer(UI_Px(left, 1));
                  if (!is_label) {
                     B32 has_font = !Core_FNT_TagMatch(UI_IconFont(), Core_FNT_TagZero());
                     UI_SetNextPrefWidth(UI_Px(icon_w, 1));
                     UI_SetNextColorTag(color_tag);
                     UI_SetNextFont(has_font ? UI_IconFont() : regular);
                     UI_Label((has_font && icon != UI_IconKind_Null) ? UI_IconStringFromKind(icon) : Str8Zero());
                  }
                  UI_SetNextPrefWidth(UI_Px(label_w, 1));
                  UI_SetNextColorTag(color_tag);
                  UI_SetNextFont(label_font);
                  UI_Label(label);
                  if (second.size != 0) {
                     UI_SetNextPrefWidth(UI_TextDim(1, 0));
                     UI_SetNextColorTag(Str8Lit("dim"));
                     UI_Label(second);
                  }
               }

               if (!is_label) {
                  UI_Signal signal = UI_SignalFromBox(row_box);
                  if (UI_Hovering(signal)) {
                     row_box->background_color = UI_ThemeColor(Str8Lit("hot"), UI_ColorSlot_Background);
                  }
                  if (UI_Clicked(signal)) {
                     picked = row;
                  }
               }
            }
         }

         //- bgz: the foot: what else can be done in the folder, as buttons
         {
            F32 foot_h = Dim2F32(layout.foot).y;
            F32 button_h = (F32)(S32)(foot_h * 0.62f);
            UI_SetNextPrefWidth(UI_Px(panel_w, 1));
            UI_SetNextPrefHeight(UI_Px(foot_h, 1));
            UI_SetNextChildLayoutAxis(Axis2_X);
            UI_SetNextColorTag(Str8Lit("panel_bar"));
            UI_Box* foot = UI_BuildBoxFromStringf(UI_BoxFlag_DrawBackground | UI_BoxFlag_Clip, "###open foot");
            // With a deck waiting on unsaved changes, the question and its
            // three answers are here, in the buttons' place.
            B32 asks = (app_state->open.pending_size != 0);
            if (asks) UI_Parent(foot) {
               UI_Spacer(UI_Px(pad, 1));
               UI_SetNextPrefWidth(UI_TextDim(1, 1));
               UI_SetNextPrefHeight(UI_Px(foot_h, 1));
               UI_SetNextColorTag(Str8Lit("notice"));
               UI_Label(Str8Lit("Unsaved changes:"));
               UI_Spacer(UI_Px(12.0f * ui, 1));
               char* answers[3] = {"Save and open", "Discard and open", "Cancel"};
               for (U64 i = 0; i < ArrayCount(answers); i += 1) {
                  UI_SetNextPrefWidth(UI_ChildrenSum(1));
                  UI_SetNextPrefHeight(UI_Px(foot_h, 1));
                  UI_SetNextChildLayoutAxis(Axis2_Y);
                  UI_Box* cell = UI_BuildBoxFromStringf(0, "open answer cell %llu", (unsigned long long)i);
                  UI_Parent(cell) {
                     UI_SetNextPrefWidth(UI_Px(0, 1));
                     UI_Spacer(UI_Px((foot_h - button_h) * 0.5f, 1));
                     if (_Open_BuildButton(Str8CString(answers[i]), button_h, ui, 10 + i)) {
                        Open_ResolveOpParams* resolve = StateOp_Open_Resolve(app_state->op_list);
                        resolve->saves = (i == 0);
                        resolve->discards = (i == 1);
                     }
                  }
                  UI_Spacer(UI_Px(10.0f * ui, 1));
               }
            }
            if (!asks) UI_Parent(foot) {
               UI_Spacer(UI_Px(pad, 1));
               for (U64 i = 0; i < _open_view.action_count; i += 1) {
                  // A column, to put the button in the strip's middle.
                  UI_SetNextPrefWidth(UI_ChildrenSum(1));
                  UI_SetNextPrefHeight(UI_Px(foot_h, 1));
                  UI_SetNextChildLayoutAxis(Axis2_Y);
                  UI_Box* cell = UI_BuildBoxFromStringf(0, "open button cell %llu", (unsigned long long)i);
                  UI_Parent(cell) {
                     UI_SetNextPrefWidth(UI_Px(0, 1));
                     UI_Spacer(UI_Px((foot_h - button_h) * 0.5f, 1));
                     if (_Open_BuildButton(_open_view.actions[i].label, button_h, ui, i)) {
                        picked = &_open_view.actions[i];
                     }
                  }
                  UI_Spacer(UI_Px(10.0f * ui, 1));
               }
            }
         }
      }

      // After the rows have had theirs: a click or the wheel on the rest of
      // the panel stops here, and does not close it.
      UI_SignalFromBox(panel);
   }

   // Last: whatever missed the panel. A click closes it.
   UI_Signal backdrop_signal = UI_SignalFromBox(backdrop);
   if (picked != 0) {
      _Open_PickRow(app_state->op_list, picked);
   } else if (UI_Clicked(backdrop_signal)) {
      StateOp_Open_Close(app_state->op_list);
   }

   ScratchEnd(scratch);
}
