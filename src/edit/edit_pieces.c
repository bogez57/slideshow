// The edit screen's pieces of the text: slides, blocks and pictures found,
// made, taken out, copied and pasted. Part of edit.c, which includes it.

////////////////////////////////
//~ bgz: slides, as pieces of the text
//
// A slide's piece of the text is from its text_pos to the next slide's: its
// # Title or --- line and everything under it. What is above the first
// slide - @theme and other lines that are about the deck, empty lines - is
// no slide's, and stays where it is when slides move. The deck has to be of
// the text as it is: FR_SyncDeck first.

PRIVATE Rng1U64
_Edit_TextRangeFromSlide(Editor_Editor* editor, Deck_Deck* deck, U64 slide_idx) {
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
_Edit_AddSlideAfter(Editor_Editor* editor, Deck_Deck* deck, U64 slide_idx) {
   U64     at = _Edit_TextRangeFromSlide(editor, deck, slide_idx).max;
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
_Edit_MoveSlide(Editor_Editor* editor, Deck_Deck* deck, U64 slide_idx, B32 to_later) {
   B32 result = 0;

   // Either way two slides next to each other change places: first, second.
   U64 first_idx = to_later ? slide_idx : slide_idx - 1;
   if (slide_idx < deck->slide_count && (to_later ? slide_idx + 1 < deck->slide_count : slide_idx > 0)) {
      Temp    scratch = ScratchBegin(0, 0);
      String8 text = Editor_Text(editor);
      Rng1U64 first_range = _Edit_TextRangeFromSlide(editor, deck, first_idx);
      Rng1U64 second_range = _Edit_TextRangeFromSlide(editor, deck, first_idx + 1);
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
_Edit_ReplaceKeepingCursor(Editor_Editor* editor, U64 start, U64 end, String8 string) {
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
Edit_PutLineFor(Editor_Editor* editor, Deck_Slide* slide, Deck_PlaceKind kind, U64 idx, B32 has_line, Rng1U64 old_line,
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
      Edit_TakeOutLine(editor, old_line);
      text = Editor_Text(editor);
      has_line = 0;
   }

   if (has_line && old_line.max <= text.size) {
      _Edit_ReplaceKeepingCursor(editor, old_line.min, old_line.max, line);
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
         _Edit_ReplaceKeepingCursor(editor, line_start, line_start, PushStr8F(scratch.arena, "%S\n", line));
      } else {
         _Edit_ReplaceKeepingCursor(editor, line_end, line_end, PushStr8F(scratch.arena, "\n%S", line));
      }
   }

   ScratchEnd(scratch);
}

// Takes such a line out of the text, with its line ending.
void
Edit_TakeOutLine(Editor_Editor* editor, Rng1U64 line) {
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
      _Edit_ReplaceKeepingCursor(editor, start, end, Str8Lit(""));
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
// out again (_Edit_TakeOutNewBox). Anything done to it keeps it: a key, a
// drag.
//
// A piece picked whole (g_edit_view.picked_count) - a picture clicked, or the
// title or a block clicked in its box away from the words - is taken out by
// Delete or Backspace, all of its lines in one step to undo: a picture's
// line and its @place line; a block's lines, its @box line and its @place,
// @size and @color lines; the title's words, with its own lines, the slide
// kept by a --- in the title's place.

// The least a text box drawn is made, in parts of the page: a drag that
// barely moved still gives a box a word fits in.
#define _EDIT_NEW_BOX_MIN_W 0.08f
#define _EDIT_NEW_BOX_MIN_H 0.06f

// How large the text box a double click makes is, in parts of the page:
// from the click across and down, its first line where the click was.
#define _EDIT_CLICK_BOX_W 0.30f
#define _EDIT_CLICK_BOX_H 0.20f

// How far the mouse goes with the button down on open space before it is
// drawing a box and not a click. In UI units.
#define _EDIT_DRAW_START 4.0f

// What a click makes the new box's words: selected, to be typed over.
#define _EDIT_NEW_BOX_WORDS "Text"

// Takes out the text box a click made, if nothing has been done to it
// since - unless the cursor is in it: clicked again, it is being typed in.
// 1 if it was taken out.
PRIVATE B32
_Edit_TakeOutNewBox(App_State* app_state) {
   B32            result = 0;
   Editor_Editor* editor = app_state->editor;
   if (g_edit_view.has_new_box && editor != 0) {
      Rng1U64 range = g_edit_view.new_box_range;
      B32     is_untouched = (editor->edit_count == g_edit_view.new_box_edit_count && range.max <= editor->size);
      B32     is_in_it = (editor->cursor > range.min && editor->cursor <= range.max);
      if (!is_untouched) {
         g_edit_view.has_new_box = 0;
      } else if (!is_in_it) {
         _Edit_ReplaceKeepingCursor(editor, range.min, range.max, Str8Lit(""));
         editor->mark = editor->cursor;
         g_edit_view.has_new_box = 0;
         result = 1;
      }
   }
   return result;
}

// A text box on slide_idx where rect is, in parts of the page: see above.
// The deck has to be of the text as it is.
PRIVATE void
_Edit_AddTextBox(App_State* app_state, StateOp_List* ops, U64 slide_idx, Rng2F32 rect) {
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
   Rng1U64 range = _Edit_TextRangeFromSlide(editor, deck, slide_idx);
   U64     end = range.max;
   while (end > range.min && (text.str[end - 1] == '\n' || text.str[end - 1] == ' ' || text.str[end - 1] == '\t')) {
      end -= 1;
   }

   // All of it on the page, and no smaller than a word needs.
   F32 w = Clamp(_EDIT_NEW_BOX_MIN_W, rect.max.x - rect.min.x, 1.0f);
   F32 h = Clamp(_EDIT_NEW_BOX_MIN_H, rect.max.y - rect.min.y, 1.0f);
   F32 x = Clamp(0.0f, rect.min.x, 1.0f - w);
   F32 y = Clamp(0.0f, rect.min.y, 1.0f - h);
   if (slide->is_canvas) {
      // Anywhere, on a board.
      x = rect.min.x;
      y = rect.min.y;
   }

   Temp    scratch = ScratchBegin(0, 0);
   String8 added = PushStr8F(scratch.arena, "\n\n@box\n@place text %.3f %.3f %.3f %.3f\n%s", x, y, w, h,
                             _EDIT_NEW_BOX_WORDS);
   Editor_ReplaceRange(editor, end, end, added);
   U64 words_end = end + added.size;
   editor->mark = words_end - (sizeof(_EDIT_NEW_BOX_WORDS) - 1);
   editor->cursor = words_end;
   editor->last_input_us = NowTimeUS();
   g_caret_view.focus_hidden = 0;
   // To be typed over.
   Vim_StartTyping(app_state);
   ScratchEnd(scratch);

   g_edit_view.has_new_box = 1;
   g_edit_view.new_box_edit_count = editor->edit_count;
   g_edit_view.new_box_range = R1U64(end, words_end);
}

// The line of the text pos is on, from its start to past its ending - or,
// for the text's last line with none, from the ending before it.
PRIVATE Rng1U64
_Edit_WholeLineAt(String8 text, U64 pos) {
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
#define _EDIT_MAX_PIECE_LINES 256
typedef struct _Edit_PieceLines _Edit_PieceLines;
struct _Edit_PieceLines {
   Rng1U64 lines[_EDIT_MAX_PIECE_LINES]; // whole lines, as _Edit_WholeLineAt
   String8 put[_EDIT_MAX_PIECE_LINES];   // what goes in the line's place: empty to take it out
   U64     count;
};

PRIVATE void
_Edit_PieceLinesAdd(_Edit_PieceLines* lines, String8 text, U64 pos, String8 put) {
   if (lines->count < _EDIT_MAX_PIECE_LINES && pos <= text.size) {
      Rng1U64 line = _Edit_WholeLineAt(text, pos);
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
_Edit_PieceName(Deck_PlaceKind kind) {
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
_Edit_DeletePieces(App_State* app_state, U64 slide_idx, Deck_PlaceKind* kinds, U64* idxs, U64 count) {
   Editor_Editor* editor = app_state->editor;
   Deck_Deck*     deck = app_state->deck;
   if (slide_idx >= deck->slide_count) {
      return 0;
   }
   Deck_Slide* slide = &deck->slides[slide_idx];
   String8     text = Editor_Text(editor);
   Temp        scratch = ScratchBegin(0, 0);
   _Edit_PieceLines* lines = PushArray(scratch.arena, _Edit_PieceLines, 1);
   String8           none = Str8Lit("");

   for (U64 piece = 0; piece < count; piece += 1) {
      Deck_PlaceKind kind = kinds[piece];
      U64            idx = idxs[piece];
      if (kind == Deck_PlaceKind_Picture && idx < slide->picture_count) {
         Deck_Picture* picture = &slide->pictures[idx];
         _Edit_PieceLinesAdd(lines, text, picture->range.min, none);
         if (picture->place.has_line) {
            _Edit_PieceLinesAdd(lines, text, picture->place.line.min, none);
         }
         if (picture->has_opacity) {
            _Edit_PieceLinesAdd(lines, text, picture->opacity_line.min, none);
         }
         if (picture->has_crop) {
            _Edit_PieceLinesAdd(lines, text, picture->crop_line.min, none);
         }
         if (picture->has_turns) {
            _Edit_PieceLinesAdd(lines, text, picture->turns_line.min, none);
         }
         if (picture->has_flip) {
            _Edit_PieceLinesAdd(lines, text, picture->flip_line.min, none);
         }
         if (picture->has_step) {
            _Edit_PieceLinesAdd(lines, text, picture->step_line.min, none);
         }
      } else if (kind == Deck_PlaceKind_Text && idx < slide->box_count) {
         Deck_Box* block = &slide->boxes[idx];
         Deck_Item* item = block->first_item;
         for (U64 i = 0; i < block->item_count && item != 0; i += 1, item = item->next) {
            _Edit_PieceLinesAdd(lines, text, item->text_range.min, none);
            // And the lines above it that are its own.
            if (item->look.has_size) {
               _Edit_PieceLinesAdd(lines, text, item->look.size_line.min, none);
            }
            if (item->look.has_color) {
               _Edit_PieceLinesAdd(lines, text, item->look.color_line.min, none);
            }
            if (item->look.has_align) {
               _Edit_PieceLinesAdd(lines, text, item->look.align_line.min, none);
            }
         }
         // Its @box line, which starts it: the slide's first block has none.
         if (block->text_pos != slide->text_pos) {
            _Edit_PieceLinesAdd(lines, text, block->text_pos, none);
         }
         if (block->place.has_line) {
            _Edit_PieceLinesAdd(lines, text, block->place.line.min, none);
         }
         if (block->look.has_size) {
            _Edit_PieceLinesAdd(lines, text, block->look.size_line.min, none);
         }
         if (block->look.has_color) {
            _Edit_PieceLinesAdd(lines, text, block->look.color_line.min, none);
         }
         if (block->look.has_align) {
            _Edit_PieceLinesAdd(lines, text, block->look.align_line.min, none);
         }
         if (block->look.has_opacity) {
            _Edit_PieceLinesAdd(lines, text, block->look.opacity_line.min, none);
         }
         if (block->look.has_step) {
            _Edit_PieceLinesAdd(lines, text, block->look.step_line.min, none);
         }
      } else if (kind == Deck_PlaceKind_Title && slide->title.size != 0) {
         // The title's line starts the slide: a --- in its place goes on doing
         // that, with no title.
         _Edit_PieceLinesAdd(lines, text, slide->title_range.min, Str8Lit("---\n"));
         Deck_Place* place = &slide->places[Deck_PlaceKind_Title];
         if (place->has_line) {
            _Edit_PieceLinesAdd(lines, text, place->line.min, none);
         }
         if (slide->title_look.has_size) {
            _Edit_PieceLinesAdd(lines, text, slide->title_look.size_line.min, none);
         }
         if (slide->title_look.has_color) {
            _Edit_PieceLinesAdd(lines, text, slide->title_look.color_line.min, none);
         }
         if (slide->title_look.has_align) {
            _Edit_PieceLinesAdd(lines, text, slide->title_look.align_line.min, none);
         }
         if (slide->title_look.has_opacity) {
            _Edit_PieceLinesAdd(lines, text, slide->title_look.opacity_line.min, none);
         }
         if (slide->title_look.has_step) {
            _Edit_PieceLinesAdd(lines, text, slide->title_look.step_line.min, none);
         }
      } else {
         continue;
      }
      for (U64 i = 0; i < slide->anim_count; i += 1) {
         if (slide->anims[i].kind == kind && slide->anims[i].idx == idx) {
            _Edit_PieceLinesAdd(lines, text, slide->anims[i].line.min, none);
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
Edit_PickedIsGood(const App_State* app_state) {
   Editor_Editor* editor = app_state->editor;
   return (g_edit_view.picked_count != 0 && editor != 0 && editor->edit_count == g_edit_view.picked_edit_count &&
           editor->cursor == g_edit_view.picked_cursor && editor->mark == g_edit_view.picked_mark &&
           app_state->slide_idx == g_edit_view.picked_slide_idx && !g_caret_view.focus_hidden);
}

// Where the piece of kind and idx is in those picked, or -1.
PRIVATE S64
_Edit_PickedIndexOf(Deck_PlaceKind kind, U64 idx) {
   S64 result = -1;
   for (U64 i = 0; i < g_edit_view.picked_count && result < 0; i += 1) {
      if (g_edit_view.picked_kinds[i] == kind && g_edit_view.picked_idxs[i] == idx) {
         result = (S64)i;
      }
   }
   return result;
}

B32
Edit_PieceIsPicked(const App_State* app_state, Deck_PlaceKind kind, U64 idx) {
   return (Edit_PickedIsGood(app_state) && _Edit_PickedIndexOf(kind, idx) >= 0);
}

// What is picked is good for the text, the cursor and the slide as they are
// now.
PRIVATE void
_Edit_PickedSnapshot(App_State* app_state) {
   Editor_Editor* editor = app_state->editor;
   g_edit_view.picked_slide_idx = app_state->slide_idx;
   g_edit_view.picked_edit_count = editor->edit_count;
   g_edit_view.picked_cursor = editor->cursor;
   g_edit_view.picked_mark = editor->mark;
}

void
Edit_KeepPicked(App_State* app_state, B32 was_good) {
   if (was_good && app_state->editor != 0) {
      _Edit_PickedSnapshot(app_state);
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
// lines, as a text box drawn does (_Edit_AddTextBox), with an @place line
// where it was copied from: a block - or the title, as a block of a
// heading - is an @box block with its words' lines and its @size and
// @color lines, a picture is its line. All of a paste is one step to undo.

// How far an arrow key moves the pieces picked, and with Shift. In page
// units (VIEW_PAGE_W by VIEW_PAGE_H).
#define _EDIT_NUDGE_SMALL 4.0f
#define _EDIT_NUDGE_LARGE 20.0f

// How far down and right a paste on the slide copied from, or a duplicate,
// is from what it is of. In parts of the page.
#define _EDIT_PASTE_STEP 0.03f

// The whole line at pos, without its ending, then \n.
PRIVATE String8
_Edit_LineAt(Arena* arena, String8 text, U64 pos) {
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
_Edit_ColorLineAsText(Arena* arena, String8 text, Rng1U64 line, B32 for_line) {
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
_Edit_StepWritten(String8 text, Rng1U64 line) {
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

// The pieces picked, as they are written (Edit_ClipPiece), into pieces, on
// arena: how many. The deck, the text and the preview's boxes have to be of
// the text as it is.
PRIVATE U64
_Edit_ClipFromPicked(Arena* arena, const App_State* app_state, Edit_ClipPiece* pieces) {
   U64 count = 0;
   if (!Place_BoxesAreGood(app_state)) {
      return 0;
   }
   Deck_Slide* slide = &app_state->deck->slides[app_state->slide_idx];
   String8     text = Editor_Text(app_state->editor);
   Rng2F32     page = g_edit_view.page;
   Vec2F32     page_dim = Dim2F32(page);
   for (U64 i = 0; i < g_edit_view.picked_count; i += 1) {
      Deck_PlaceKind kind = g_edit_view.picked_kinds[i];
      U64            idx = g_edit_view.picked_idxs[i];
      View_Box*      box = 0;
      for (U64 k = 0; k < g_edit_view.box_count; k += 1) {
         if (g_edit_view.boxes[k].kind == kind && g_edit_view.boxes[k].idx == idx) {
            box = &g_edit_view.boxes[k];
         }
      }
      if (box == 0) {
         continue;
      }
      Edit_ClipPiece piece = {0};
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
            Str8ListPush(arena, &lines, PushStr8F(arena, "@step picture %u\n", _Edit_StepWritten(text, slide->pictures[idx].step_line)));
         }
         for (U64 n = 0; n < slide->anim_count; n += 1) {
            if (slide->anims[n].kind == kind && slide->anims[n].idx == idx) {
               Str8ListPush(arena, &lines, PushStr8F(arena, "@animate picture %S\n", Deck_AnimWords(arena, &slide->anims[n])));
            }
         }
         Str8ListPush(arena, &lines, _Edit_LineAt(arena, text, slide->pictures[idx].range.min));
      } else if (kind == Deck_PlaceKind_Text && idx < slide->box_count) {
         Deck_Box*  block = &slide->boxes[idx];
         Deck_Item* item = block->first_item;
         for (U64 n = 0; n < block->item_count && item != 0; n += 1, item = item->next) {
            // A line's own @size, @color and @align lines, above it.
            if (item->look.has_size) {
               Str8ListPush(arena, &lines, PushStr8F(arena, "@size line %.2f\n", item->look.size));
            }
            if (item->look.has_color) {
               Str8ListPush(arena, &lines, _Edit_ColorLineAsText(arena, text, item->look.color_line, 1));
            }
            if (item->look.has_align) {
               Str8ListPush(arena, &lines, PushStr8F(arena, "@align line %S\n", Deck_AlignName(item->look.align)));
            }
            Str8ListPush(arena, &lines, _Edit_LineAt(arena, text, item->text_range.min));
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
         Str8ListPush(arena, &looks, _Edit_ColorLineAsText(arena, text, look->color_line, 0));
      }
      if (look != 0 && look->has_align) {
         Str8ListPush(arena, &looks, PushStr8F(arena, "@align %S\n", Deck_AlignName(look->align)));
      }
      if (look != 0 && look->has_opacity) {
         Str8ListPush(arena, &looks, PushStr8F(arena, "@opacity %.0f\n", look->opacity * 100.0f));
      }
      if (look != 0 && look->has_step) {
         Str8ListPush(arena, &looks, PushStr8F(arena, "@step %u\n", _Edit_StepWritten(text, look->step_line)));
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
_Edit_PastePieces(App_State* app_state, StateOp_List* ops, U64 slide_idx, Edit_ClipPiece* pieces, U64 count, F32 offset, B32 at_back) {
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
      Edit_ClipPiece* piece = &pieces[i];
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
      Rng1U64 range = _Edit_TextRangeFromSlide(editor, deck, slide_idx);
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
   g_edit_view.picked_count = 0;
   if (slide_idx < deck->slide_count) {
      slide = &deck->slides[slide_idx];
      for (U64 i = 0; i < slide->picture_count && g_edit_view.picked_count < VIEW_MAX_BOXES; i += 1) {
         if (slide->pictures[i].range.min >= at && slide->pictures[i].range.min < added_end) {
            g_edit_view.picked_kinds[g_edit_view.picked_count] = Deck_PlaceKind_Picture;
            g_edit_view.picked_idxs[g_edit_view.picked_count] = i;
            g_edit_view.picked_count += 1;
         }
      }
      for (U64 i = 0; i < slide->box_count && g_edit_view.picked_count < VIEW_MAX_BOXES; i += 1) {
         Deck_Box* block = &slide->boxes[i];
         if (block->item_count != 0 && block->first_item != 0 && block->first_item->text_range.min >= at &&
             block->first_item->text_range.min <= added_end) {
            g_edit_view.picked_kinds[g_edit_view.picked_count] = Deck_PlaceKind_Text;
            g_edit_view.picked_idxs[g_edit_view.picked_count] = i;
            g_edit_view.picked_count += 1;
         }
      }
   }
   _Edit_PickedSnapshot(app_state);
   g_edit_view.picked_slide_idx = slide_idx;
   if (g_edit_view.picked_count < count) {
      StateOp_App_Notice(ops)->notice = PushStr8F(ops->arena, "Not all of it fits: a slide has at most %d pictures and %d text boxes", DECK_MAX_PICTURES, DECK_MAX_BOXES);
   }
   return 1;
}

// Gives the deck the theme after the one it has: its @theme line is
// written again, or a new one is put at the top of the text.
PRIVATE void
_Edit_NextTheme(Editor_Editor* editor, Deck_Deck* deck) {
   Temp       scratch = ScratchBegin(0, 0);
   Deck_Theme theme = (Deck_Theme)((deck->theme + 1) % Deck_Theme_COUNT);
   String8    line = PushStr8F(scratch.arena, "@theme %S", Deck_ThemeName(theme));

   if (deck->has_theme_line && deck->theme_line.max <= editor->size) {
      _Edit_ReplaceKeepingCursor(editor, deck->theme_line.min, deck->theme_line.max, line);
   } else {
      _Edit_ReplaceKeepingCursor(editor, 0, 0, PushStr8F(scratch.arena, "%S\n", line));
   }

   ScratchEnd(scratch);
}

// Gives slide_idx the layout after the one it has: its @layout line is
// written again, or a new one is put above the slide's # Title - or under
// the --- or @slide line it starts with.
PRIVATE void _Edit_WriteLayout(Editor_Editor* editor, Deck_Deck* deck, U64 slide_idx, Deck_Layout layout);
PRIVATE void _Edit_PutSlideLine(Editor_Editor* editor, Deck_Slide* slide, String8 line);

PRIVATE void
_Edit_NextLayout(Editor_Editor* editor, Deck_Deck* deck, U64 slide_idx) {
   if (slide_idx < deck->slide_count) {
      _Edit_WriteLayout(editor, deck, slide_idx, (Deck_Layout)((deck->slides[slide_idx].layout + 1) % Deck_Layout_COUNT));
   }
}

// The slide's @layout line, written: over the one it has, or as a new one.
PRIVATE void
_Edit_WriteLayout(Editor_Editor* editor, Deck_Deck* deck, U64 slide_idx, Deck_Layout layout) {
   if (slide_idx >= deck->slide_count) {
      return;
   }
   Temp        scratch = ScratchBegin(0, 0);
   Deck_Slide* slide = &deck->slides[slide_idx];
   String8     line = PushStr8F(scratch.arena, "@layout %S", Deck_LayoutName(layout));
   String8     text = Editor_Text(editor);

   if (slide->has_layout_line && slide->layout_line.max <= text.size) {
      _Edit_ReplaceKeepingCursor(editor, slide->layout_line.min, slide->layout_line.max, line);
   } else {
      _Edit_PutSlideLine(editor, slide, line);
   }

   ScratchEnd(scratch);
}

// A new line that is about the slide as a whole (@layout, @video).
PRIVATE void
_Edit_PutSlideLine(Editor_Editor* editor, Deck_Slide* slide, String8 line) {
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
      _Edit_ReplaceKeepingCursor(editor, line_end, line_end, PushStr8F(scratch.arena, "\n%S", line));
   } else {
      _Edit_ReplaceKeepingCursor(editor, line_start, line_start, PushStr8F(scratch.arena, "%S\n", line));
   }
   ScratchEnd(scratch);
}

////////////////////////////////
//~ bgz: pictures

// How often the folder is looked in again while the list is open.
#define _EDIT_PICTURES_SCAN_SECONDS 1.0f

PRIVATE void
_Edit_ScanPictures(const App_State* app_state) {
   if (g_edit_view.pictures_arena == 0) {
      g_edit_view.pictures_arena = ArenaAlloc();
   }
   ArenaClear(g_edit_view.pictures_arena);
   g_edit_view.pictures = Deck_PictureNamesFromFolder(g_edit_view.pictures_arena, app_state->deck->folder);
   g_edit_view.pictures_scanned_us = NowTimeUS();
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
_Edit_PutPicture(App_State* app_state, String8 name, B32 only_ask) {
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
_Edit_DropPicture(App_State* app_state, String8 path) {
   Temp    scratch = ScratchBegin(0, 0);
   String8 name = Str8SkipLastSlash(path);
   String8 in_folder = PushStr8F(scratch.arena, "%S\\%S", app_state->deck->folder, name);

   // Not copied at all for a slide with no room for it: the notice says so.
   if (!_Edit_PutPicture(app_state, name, 1)) {
      ScratchEnd(scratch);
      return;
   }

   B32 is_there = FilePathExists(in_folder);
   if (!is_there && Video_NameIsVideo(name)) {
      // A video is not waited for: it is copied in the background and
      // plays from where it is meanwhile (copy\copy.c).
      if (!Copy_IsCopyingTo(app_state, in_folder)) {
         Copy_Start(app_state, path, in_folder);
         app_state->quit_warned_copy = 0;
         StateOp_App_Notice(app_state->op_list)->notice = Video_NameIsSound(name) ? Str8Lit("Copying the sound into the deck's folder. It plays from where it is meanwhile.")
                                                                                  : Str8Lit("Copying the video into the deck's folder. It plays from where it is meanwhile.");
      }
      _Edit_PutPicture(app_state, name, 0);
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
      _Edit_PutPicture(app_state, name, 0);
      g_edit_view.pictures_scanned_us = 0; // the list, if open, is out of date
   }

   ScratchEnd(scratch);
}
