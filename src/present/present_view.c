////////////////////////////////
//~ bgz: the presentation: drawing
//
// UI boxes, built in FrameWork's UI build, that take no clicks: the slide is
// a box the size of the window whose custom draw is _Present_DrawSlide, and what
// is over it - the play bar, the slide's number, the notes, the list of
// keys, a notice, the video's strip of controls - are boxes of their own.
// The presentation's clicks and wheel are the whole window's, read with its
// keys (Present_Input): a click anywhere is the next slide, and the wheel
// adds up a touchpad's small movements until they come to a notch.

// Overlays are sized with the page (view.h), but not below this part of full
// size: in a small window the slides can be read small, a list of keys not.
#define _PRESENT_MIN_OVERLAY_SCALE 0.7f

// The slide showing's animations (deck's @animate, Deck_Anim), in the UI
// build: each is a value of the UI layer's (UI_Anim) on its way to 1 once it
// has started, and to 0 when a step back takes its press away - so it plays
// out backwards - into _present_view.motions for the draw. Those of a press
// start when it comes - with the slide, once the slide's fade is over - in
// the order they play (Deck_Slide's anims): the first at once, one with
// "after" once all before it of the press are VIEW_ANIM_DONE of the way, the
// others together with the one before. Come to with its presses in already
// - a step back from the next slide - what has played shows at its end, and
// plays nothing again. A
// piece with an animation on the press it comes in on is not seen until one
// of those starts; one on a later press plays it in again from nothing.
PRIVATE void
_Present_AnimateSlide(const App_State* app_state) {
   Deck_Deck* deck = app_state->deck;
   _present_view.motions_slide_idx = max_U64;
   if (app_state->slide_idx >= deck->slide_count || deck->slides[app_state->slide_idx].anim_count == 0) {
      return;
   }
   Deck_Slide* slide = &deck->slides[app_state->slide_idx];
   U32         step = app_state->step_idx;
   B32         slide_is_in = !Present_IsFading(app_state);
   View_MotionsNone(&_present_view.motions);
   _present_view.motions_slide_idx = app_state->slide_idx;

   // Of each press: whether the last animation gone through has started, and
   // whether all gone through have finished.
   B32 seen[DECK_STEP_MAX + 1] = {0};
   B32 started_of[DECK_STEP_MAX + 1] = {0};
   B32 done_of[DECK_STEP_MAX + 1] = {0};
   // Of each piece: whether it has an animation on the press it comes in
   // on, and whether one of those has started or is still playing out.
   B32 has_entrance[1 + DECK_MAX_BOXES + DECK_MAX_PICTURES] = {0};
   B32 entered[1 + DECK_MAX_BOXES + DECK_MAX_PICTURES] = {0};

   for (U64 i = 0; i < slide->anim_count; i += 1) {
      Deck_Anim*   anim = &slide->anims[i];
      U32          press = Min(anim->step, DECK_STEP_MAX);
      View_Motion* motion = View_MotionOf(&_present_view.motions, anim->kind, anim->idx);
      U32          piece_step = 0;
      U64          piece = 0;
      if (anim->kind == Deck_PlaceKind_Picture && anim->idx < slide->picture_count) {
         piece_step = slide->pictures[anim->idx].step;
         piece = 1 + DECK_MAX_BOXES + anim->idx;
      } else if (anim->kind == Deck_PlaceKind_Text && anim->idx < slide->box_count) {
         piece_step = slide->boxes[anim->idx].look.step;
         piece = 1 + anim->idx;
      } else if (anim->kind != Deck_PlaceKind_Title || motion == 0) {
         continue;
      } else {
         piece_step = slide->title_look.step;
      }

      B32 has_come = (press == 0) ? slide_is_in : (press <= step);
      B32 started = has_come;
      if (seen[press]) {
         started = anim->after ? done_of[press] : started_of[press];
      }
      UI_AnimParams params = {0};
      params.target = started ? 1.0f : 0.0f;
      params.initial = (step > 0 && press <= step) ? 1.0f : 0.0f;
      params.rate = View_AnimRate(anim->speed, UI_Dt());
      F32 t = UI_Anim_(UI_KeyFromStringf(UI_KeyZero(), "present anim %llu %llu", (unsigned long long)app_state->slide_idx, (unsigned long long)i), &params);
      done_of[press] = (seen[press] ? done_of[press] : 1) && started && t >= VIEW_ANIM_DONE;
      seen[press] = 1;
      started_of[press] = started;

      B32 is_entrance = (anim->step == piece_step);
      if (started || (is_entrance && t > 0.001f)) {
         View_MotionAdd(motion, anim, t);
      }
      if (is_entrance) {
         has_entrance[piece] = 1;
         entered[piece] |= (started || t > 0.001f);
      }
   }

   _present_view.motions.title.hidden = (has_entrance[0] && !entered[0]);
   for (U64 i = 0; i < DECK_MAX_BOXES; i += 1) {
      _present_view.motions.boxes[i].hidden = (has_entrance[1 + i] && !entered[1 + i]);
   }
   for (U64 i = 0; i < DECK_MAX_PICTURES; i += 1) {
      _present_view.motions.pictures[i].hidden = (has_entrance[1 + DECK_MAX_BOXES + i] && !entered[1 + DECK_MAX_BOXES + i]);
   }
}

// The slide, and the one fading out under it: the custom draw of the
// window's box.
PRIVATE void
_Present_DrawSlide(UI_Box* box, void* user_data) {
   const App_State* app_state = (const App_State*)user_data;
   Deck_Deck* deck = app_state->deck;
   Rng2F32    window_rect = box->rect;

   // The slide showing is asked for first: that is what loads its picture,
   // and what releases the pictures of slides far from it.
   Deck_LoadSlide(deck, app_state->slide_idx);

   // How far through the fade this frame is, 0 to 1. The clock starts here,
   // after the load above, and not at the key press: decoding a big photo can
   // take longer than the whole fade, which would then never be seen.
   F32 fade_t = 1.0f;
   if (Present_IsFading(app_state)) {
      U64 now_us = NowTimeUS();
      if (_present_view.fade_of_us != app_state->slide_changed_us) {
         _present_view.fade_of_us = app_state->slide_changed_us;
         _present_view.fade_start_us = now_us;
      }
      F32 seconds = (F32)(now_us - _present_view.fade_start_us) / 1000000.0f;
      F32 t = seconds / FR_FADE_SECONDS;
      if (t >= 1.0f) {
         _present_view.fade_done_of_us = app_state->slide_changed_us;
      } else {
         fade_t = t * t * (3.0f - 2.0f * t); // eased at both ends
      }
   }

   // The slide being left is drawn with its picture only if that is still
   // loaded. It is after a step to a neighbour. After a jump across the deck
   // it has been released, and the slide goes without it. fade_from_idx past
   // the last slide is no slide: the new one fades in over the background.
   if (Present_IsFading(app_state) && app_state->present.fade_from_idx < deck->slide_count) {
      // As far down its blocks' words as it was: not back at their top.
      Deck_Slide* drawn = Deck_CopySlide(app_state->frame_arena, &deck->slides[app_state->present.fade_from_idx]);
      Caret_BeforeDrawOf(app_state, app_state->present.fade_from_idx, drawn);
      View_DrawSlide(app_state->frame_arena, &app_state->fonts, deck->theme, drawn, window_rect, 1.0f - fade_t,
                     app_state->present.fade_from_step, 0, 0);
   }
   if (app_state->slide_idx < deck->slide_count) {
      // With its blocks as far down their words as the wheel has them
      // (caret\caret.c): a block with more words than room has a scroll
      // bar - the view's own, part of the slide, which fades with it - and
      // the wheel over it moves it.
      View_HitList hits = {0};
      Deck_Slide*  drawn = Deck_CopySlide(app_state->frame_arena, &deck->slides[app_state->slide_idx]);
      Caret_BeforeDraw(app_state, drawn);
      View_Motions* motions = (_present_view.motions_slide_idx == app_state->slide_idx) ? &_present_view.motions : 0;
      View_DrawSlide(app_state->frame_arena, &app_state->fonts, deck->theme, drawn, window_rect, fade_t, app_state->step_idx,
                     motions, &hits);
      Caret_PresentAfterDraw(app_state, &hits);
      MemoryCopyArray(_present_view.links, hits.links);
      _present_view.link_count = hits.link_count;
      _present_view.links_slide_idx = app_state->slide_idx;
   }
}

// A panel's background at rect, in the colour of tag.
PRIVATE UI_Box*
_Present_BuildPanel(String8 tag, Rng2F32 rect, F32 radius, char* key) {
   UI_SetNextColorTag(tag);
   UI_SetNextCornerRadius00(radius);
   UI_SetNextCornerRadius01(radius);
   UI_SetNextCornerRadius10(radius);
   UI_SetNextCornerRadius11(radius);
   return UIBuild_RectBox(UI_BoxFlag_DrawBackground, rect, "%s", key);
}

// What is drawn over the slide, top first: a notice, the list of keys, the
// notes, the slide's number, the play bar, what to do with no slides, the
// video's strip - then the slide itself.
void
Present_Build(const App_State* app_state, Vec2F32 window_dim) {
   Deck_Deck* deck = app_state->deck;
   const Text_Fonts* fonts = &app_state->fonts;
   F32        scale = Max(View_ScaleFromDim(window_dim), _PRESENT_MIN_OVERLAY_SCALE);
   Temp       scratch = ScratchBegin(0, 0);

   //- bgz: a notice, along the top
   String8 notice = FR_CurrentNotice(app_state);
   if (notice.size != 0) {
      F32 px = 20.0f * scale;
      F32 pad = 10.0f * scale;
      F32 w = Text_Width(fonts->regular, px, notice);
      F32 h = Text_LineHeight(fonts->regular, px);
      F32 x = (window_dim.x - w) * 0.5f;
      F32 y = pad * 2.0f;
      UIBuild_Words(fonts->regular, px, V2F32(x, y), UI_ThemeColor(Str8Lit("notice"), UI_ColorSlot_Text), notice, "###present notice");
      _Present_BuildPanel(Str8Lit("notice"), R2F32P(x - pad * 1.5f, y - pad * 0.5f, x + w + pad * 1.5f, y + h + pad * 0.5f), 0,
                     "###present notice panel");
   }

   //- bgz: the list of keys
   if (app_state->present.show_help) {
      // Pairs: the keys, then what they do.
      String8 rows[][2] = {
          {Str8Lit("Right, Down, Space, Enter, click"), Str8Lit("Next step or slide")},
          {Str8Lit("Left, Up, Backspace, right click"), Str8Lit("Previous step or slide")},
          {Str8Lit("Mouse wheel"), Str8Lit("Next and previous slide")},
          {Str8Lit("Home, End"), Str8Lit("First and last slide")},
          {Str8Lit("Click a link"), Str8Lit("Open it")},
          {Str8Lit("P"), Str8Lit("Play and pause")},
          {Str8Lit("F, F11, Alt+Enter"), Str8Lit("Fullscreen")},
          {Str8Lit("I"), Str8Lit("Slide number")},
          {Str8Lit("N"), Str8Lit("Notes, and what comes next")},
          {Str8Lit("V"), Str8Lit("Presenter view, in a second window")},
          {Str8Lit("K"), Str8Lit("Play or pause the slide's video")},
          {Str8Lit("J / L"), Str8Lit("Video back or on 5 seconds")},
          {Str8Lit("M"), Str8Lit("Sound off or on")},
          {Str8Lit("H, F1"), Str8Lit("This list")},
          {Str8Lit("F5, Esc"), Str8Lit("Back to editing (a text deck)")},
          {Str8Lit("Esc"), Str8Lit("Leave fullscreen, or quit")},
          {Str8Lit("Ctrl+O"), Str8Lit("Open another deck, or start a new one")},
          {Str8Lit("Drop a folder or file"), Str8Lit("Open it")},
      };

      // Measured at the overlays' size, and then, in a window too small for
      // that - narrower than the list is wide, or shorter than it is tall -
      // measured again smaller, to fit inside it. The overlays' least size
      // is for reading, but a list cut off at both sides, the keys gone off
      // the left and what they do off the right, can't be read at all.
      F32 list_scale = scale;
      F32 px = 0;
      F32 row_h = 0;
      F32 pad = 0;
      F32 column_gap = 0;
      F32 key_w = 0;
      F32 what_w = 0;
      F32 panel_w = 0;
      F32 panel_h = 0;
      for (U64 pass = 0; pass < 2; pass += 1) {
         px = 20.0f * list_scale;
         row_h = Text_LineHeight(fonts->regular, px) * 1.25f;
         pad = 28.0f * list_scale;
         column_gap = 36.0f * list_scale;

         // As wide as the widest of each column.
         key_w = 0;
         what_w = 0;
         for (U64 i = 0; i < ArrayCount(rows); i += 1) {
            key_w = Max(key_w, Text_Width(fonts->bold, px, rows[i][0]));
            what_w = Max(what_w, Text_Width(fonts->regular, px, rows[i][1]));
         }

         panel_w = pad + key_w + column_gap + what_w + pad;
         panel_h = pad + row_h * (F32)ArrayCount(rows) + pad;

         F32 fit = Min(window_dim.x / Max(panel_w, 1.0f), window_dim.y / Max(panel_h, 1.0f));
         if (fit >= 1.0f) {
            break;
         }
         // A little under what fits: the sizes are whole points, and the
         // line heights do not shrink exactly with them.
         list_scale *= fit * 0.95f;
      }
      F32 panel_x = (window_dim.x - panel_w) * 0.5f;
      F32 panel_y = (window_dim.y - panel_h) * 0.5f;

      Vec4F32 key_color = UI_ThemeColor(Str8Lit("keys"), UI_ColorSlot_Text);
      Vec4F32 what_color = UI_ThemeColor(Str8Lit("keys what"), UI_ColorSlot_Text);
      F32     y = panel_y + pad;
      for (U64 i = 0; i < ArrayCount(rows); i += 1) {
         UIBuild_Words(fonts->bold, px, V2F32(panel_x + pad, y), key_color, rows[i][0], "###present key %llu", (unsigned long long)i);
         UIBuild_Words(fonts->regular, px, V2F32(panel_x + pad + key_w + column_gap, y), what_color, rows[i][1], "###present what %llu",
                        (unsigned long long)i);
         y += row_h;
      }
      _Present_BuildPanel(Str8Lit("keys"), R2F32P(panel_x, panel_y, panel_x + panel_w, panel_y + panel_h), 10.0f * scale, "###present keys");
   }

   //- bgz: the notes: the slide's @note lines and the next slide's title, on a
   // strip along the bottom - for whoever presents, on a screen only they see
   if (app_state->present.show_notes && deck->slide_count != 0) {
      Deck_Slide* slide = &deck->slides[app_state->slide_idx];
      F32         px = 22.0f * scale;
      F32         small_px = 17.0f * scale;
      F32         pad = 18.0f * scale;
      F32         line_h = Text_LineHeight(fonts->regular, px);
      F32         small_h = Text_LineHeight(fonts->regular, small_px);
      F32         text_w = Max(window_dim.x - pad * 2.0f, 1.0f);

      // What comes next: the slide's next step (@step), the next slide's
      // title, or that this is the last. On the build arena: its box shows
      // it once the build is done.
      String8 next = Str8Lit("Next: the end");
      U64 next_idx = Deck_SlideToShow(deck, app_state->slide_idx + 1, 1);
      if (app_state->step_idx < slide->step_count) {
         next = PushStr8F(UI_BuildArena(), "Next: step %u of %u of this slide", app_state->step_idx + 1, slide->step_count);
      } else if (next_idx < deck->slide_count) {
         Deck_Slide* next_slide = &deck->slides[next_idx];
         String8     next_name = next_slide->title;
         if (next_name.size == 0) {
            next_name = (next_slide->picture_count != 0) ? Str8SkipLastSlash(next_slide->pictures[0].path)
                                                         : Str8Lit("a slide with no title");
         }
         next = PushStr8F(UI_BuildArena(), "Next: %S", next_name);
      }

      // The notes' lines, wrapped, to know how tall the strip is.
      String8List lines = {0};
      for (String8Node* note = slide->notes.first; note != 0; note = note->next) {
         String8List wrapped = Text_Wrap(UI_BuildArena(), fonts->regular, px, note->string, text_w);
         for (String8Node* line = wrapped.first; line != 0; line = line->next) {
            Str8ListPush(scratch.arena, &lines, line->string);
         }
      }
      if (lines.node_count == 0) {
         Str8ListPush(scratch.arena, &lines, Str8Lit("No notes on this slide. A line of  @note Say this  adds one."));
      }

      F32 strip_h = pad + line_h * (F32)lines.node_count + pad * 0.5f + small_h + pad;
      F32 strip_y = window_dim.y - strip_h;

      F32     y = strip_y + pad;
      B32     has_notes = (slide->notes.node_count != 0);
      Vec4F32 color = UI_ThemeColor(has_notes ? Str8Lit("notes") : Str8Lit("notes none"), UI_ColorSlot_Text);
      U64     line_idx = 0;
      for (String8Node* line = lines.first; line != 0; line = line->next, line_idx += 1) {
         UIBuild_Words(fonts->regular, px, V2F32(pad, y), color, line->string, "###present note %llu", (unsigned long long)line_idx);
         y += line_h;
      }
      y += pad * 0.5f;
      UIBuild_Words(fonts->regular, small_px, V2F32(pad, y), UI_ThemeColor(Str8Lit("notes next"), UI_ColorSlot_Text), next,
                     "###present next");
      _Present_BuildPanel(Str8Lit("notes"), R2F32P(0, strip_y, window_dim.x, window_dim.y), 0, "###present notes");
   }

   //- bgz: the slide's number, and the name of the file it is from
   if (app_state->present.show_info && deck->slide_count != 0) {
      Deck_Slide* slide = &deck->slides[app_state->slide_idx];
      String8     name = Str8SkipLastSlash(deck->file.size != 0 ? deck->file
                                                                    : (slide->picture_count != 0 ? slide->pictures[0].path : Str8Lit("")));
      // Of the slides that are shown: boards are not counted.
      U64         shown_count = 0;
      U64         shown_number = Deck_ShownNumber(deck, app_state->slide_idx, &shown_count);
      String8     text = PushStr8F(UI_BuildArena(), "%llu / %llu   %S", (unsigned long long)shown_number,
                                   (unsigned long long)shown_count, name);

      F32 px = 18.0f * scale;
      F32 pad = 8.0f * scale;
      F32 w = Text_Width(fonts->regular, px, text);
      F32 h = Text_LineHeight(fonts->regular, px);
      F32 x = window_dim.x - w - pad * 3.0f;
      F32 y = window_dim.y - h - pad * 3.0f;

      UIBuild_Words(fonts->regular, px, V2F32(x, y), UI_ThemeColor(Str8Lit("info"), UI_ColorSlot_Text), text, "###present info");
      _Present_BuildPanel(Str8Lit("info"), R2F32P(x - pad, y - pad * 0.5f, x + w + pad, y + h + pad * 0.5f), 0, "###present info panel");
   }

   //- bgz: playing: a thin bar along the bottom that fills as the slide's
   // turn runs out - which is also what shows that it is playing at all
   if (app_state->present.playing && deck->slide_count > 1) {
      F32 play_seconds = (F32)(NowTimeUS() - app_state->present.play_from_us) / 1000000.0f;
      F32 play_t = Clamp(0, play_seconds / FR_PLAY_SECONDS, 1);
      F32 bar_h = 3.0f;
      UI_SetNextBackgroundColor(UI_ThemeColor(Str8Lit("present play"), UI_ColorSlot_Background));
      UIBuild_RectBox(UI_BoxFlag_DrawBackground, R2F32P(0, window_dim.y - bar_h, window_dim.x * play_t, window_dim.y), "###present play");
   }

   //- bgz: no slides
   if (deck->slide_count == 0) {
      String8 lines[] = {
          Str8Lit("No slides"),
          Str8Lit("Ctrl+O opens a deck or starts a new one"),
      };
      F32     sizes[] = {40.0f * scale, 22.0f * scale};
      Vec4F32 colors[] = {UI_ThemeColor(Str8Lit("present"), UI_ColorSlot_Text), UI_ThemeColor(Str8Lit("present hint"), UI_ColorSlot_Text)};

      F32 y = window_dim.y * 0.5f - Text_LineHeight(fonts->bold, sizes[0]);
      for (U64 i = 0; i < ArrayCount(lines); i += 1) {
         FNT_Tag font = (i == 0) ? fonts->bold : fonts->regular;
         F32     w = Text_Width(font, sizes[i], lines[i]);
         UIBuild_Words(font, sizes[i], V2F32((window_dim.x - w) * 0.5f, y), colors[i], lines[i], "###present empty %llu", (unsigned long long)i);
         y += Text_LineHeight(font, sizes[i]) * 1.2f;
      }
   }

   //- bgz: the slide's video has its strip of controls along the bottom of
   // the slide for a moment after one of its keys, and while it is paused -
   // once it has been started: not in the frame or two before it is. Not
   // clicked: a click is the next slide. Lit where the mouse is.
   Video_Video* video = Deck_VideoFromSlide(deck, app_state->slide_idx);
   if (video != 0 && app_state->slide_video.auto_slide == app_state->slide_idx + 1) {
      U64 strip_us = (U64)(SVID_STRIP_SECONDS * 1000000.0f);
      B32 key_was_recent = (_present_view.video_key_us != 0 && NowTimeUS() - _present_view.video_key_us < strip_us);
      // Paused: all of the slide's videos, not only the first, which may be
      // a short one that has ended while the others play on.
      if (!SlideVideo_SlideIsPlaying(deck, app_state->slide_idx) || key_was_recent) {
         SlideVideo_BuildStripLook(app_state, video, View_PageRectFromRect(R2F32P(0, 0, window_dim.x, window_dim.y)), UIBuild_Scale(window_dim), 0, 0);
      }
   }

   //- bgz: its links, under the overlays: only for the hand over them. A
   // click on one is read with the keys (Present_Input).
   if (_present_view.links_slide_idx == app_state->slide_idx) {
      for (U64 i = 0; i < _present_view.link_count; i += 1) {
         UI_Box* link_box = UIBuild_RectBox(UI_BoxFlag_MouseClickable, _present_view.links[i].rect, "###present link %llu", (unsigned long long)i);
         link_box->hover_cursor = WM_Cursor_HandPoint;
      }
   }

   //- bgz: the slide, under all of it, as far through its animations as it is
   _Present_AnimateSlide(app_state);
   UI_Box* slide_box = UIBuild_RectBox(0, R2F32P(0, 0, window_dim.x, window_dim.y), "###present slide");
   // Handed on as the UI hands any box's own data on: _Present_DrawSlide reads it
   // as const again.
   UI_BoxEquipCustomDraw(slide_box, _Present_DrawSlide, (void*)app_state);

   ScratchEnd(scratch);
}
