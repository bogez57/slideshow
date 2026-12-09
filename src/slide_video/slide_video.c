////////////////////////////////
//~ bgz: a slide's video: when it plays, and its controls
//
// A slide whose picture is a video file (src\video) shows it playing:
//
//  - Presenting, a slide's video starts from its beginning when the slide
//    comes up, and stops when the slide goes. A slide with several has
//    them start, pause and step together: the keys below are for all of
//    them, and so is the presenter's button.
//  - Editing, it waits at wherever it is, until it is played by hand -
//    each by its own strip.
//
// A slide's @video line changes that (deck.h): loop has it start over at
// its end, mute keeps it silent, manual has it wait for K when the slide
// comes up.
//
// Its controls are a strip along the bottom of where it is drawn:
//
//    [Pause]  ====|--------------------  0:12 / 1:30  [Sound]
//
// A click on the first word plays and pauses, a click on the bar goes to
// that point, a click on the last word turns all sound off and on. The edit
// screen builds the strip in the preview as UI boxes, which take its clicks
// (edit_screen\edit_screen.c). The presentation draws it for a moment after one of the
// video's keys, and while the video is paused (present\present_view.c):
//
//    K            play, pause
//    J / L        back / on, 5 seconds
//    M            sound off, on (all of the program's: src\audio)
//
// Nothing here knows how a video is decoded: it uses video.h only.

#define _SVID_STEP_SECONDS 5.0

typedef struct _SlideVideo_Strip _SlideVideo_Strip;
struct _SlideVideo_Strip {
   Rng2F32 strip;  // all of it
   Rng2F32 button; // the word that plays and pauses
   Rng2F32 bar;    // the length of the video, left to right
   Rng2F32 sound;  // the word that turns sound off and on
   F32     px;
   F32     time_x; // where the time is written
};

PRIVATE String8
_SlideVideo_Clock(Arena* arena, F64 time_s) {
   U64     seconds = (U64)Max(time_s, 0.0);
   String8 result = PushStr8F(arena, "%llu:%02llu", (unsigned long long)(seconds / 60), (unsigned long long)(seconds % 60));
   return result;
}

// Where the strip's parts are, for a video drawn at video_rect. ui: how many
// pixels a unit of the sizes is.
PRIVATE _SlideVideo_Strip
_SlideVideo_StripFromRect(const App_State* app_state, Rng2F32 video_rect, F32 ui) {
   _SlideVideo_Strip result = {0};
   const Text_Fonts*     fonts = &app_state->fonts;

   F32 px = (F32)(S32)Max(14.0f * ui, 11.0f);
   F32 strip_h = (F32)(S32)(Text_LineHeight(fonts->regular, px) * 1.6f);
   F32 pad = (F32)(S32)(px * 0.6f);
   strip_h = Min(strip_h, Dim2F32(video_rect).y);

   result.px = px;
   result.strip = R2F32P(video_rect.min.x, video_rect.max.y - strip_h, video_rect.max.x, video_rect.max.y);

   // As wide as the wider of its two words, so that it does not change
   // size between them.
   F32 button_w = Max(Text_Width(fonts->regular, px, Str8Lit("Pause")), Text_Width(fonts->regular, px, Str8Lit("Play"))) + pad * 2.0f;
   result.button = R2F32P(result.strip.min.x, result.strip.min.y, Min(result.strip.min.x + button_w, result.strip.max.x),
                          result.strip.max.y);

   // At the right end, as wide as the wider of its two words.
   F32 sound_w = Max(Text_Width(fonts->regular, px, Str8Lit("Sound")), Text_Width(fonts->regular, px, Str8Lit("Muted"))) + pad * 2.0f;
   result.sound = R2F32P(Max(result.strip.max.x - sound_w, result.button.max.x), result.strip.min.y, result.strip.max.x,
                         result.strip.max.y);

   // The time takes as much room as its widest: "00:00 / 00:00".
   F32 time_w = Text_Width(fonts->regular, px, Str8Lit("00:00 / 00:00"));
   result.time_x = result.sound.min.x - pad - time_w;
   result.bar = R2F32P(result.button.max.x + pad, result.strip.min.y, result.time_x - pad, result.strip.max.y);
   if (result.bar.max.x < result.bar.min.x) {
      // Too narrow for the bar and the time: the word alone.
      result.bar.max.x = result.bar.min.x;
      result.time_x = result.strip.max.x;
      result.sound.min.x = result.sound.max.x; // nor for the last word
   }

   return result;
}

// Whether any of videos is playing.
PRIVATE B32
_FR_AnyPlaying(Video_Video** videos, U64 count) {
   B32 result = 0;
   for (U64 i = 0; i < count; i += 1) {
      result |= Video_IsPlaying(videos[i]);
   }
   return result;
}

B32
SlideVideo_SlideIsPlaying(Deck_Deck* deck, U64 slide_idx) {
   Video_Video* videos[DECK_MAX_PICTURES] = {0};
   U64        count = Deck_VideosFromSlide(deck, slide_idx, videos);
   return _FR_AnyPlaying(videos, count);
}

////////////////////////////////
//~ bgz: state ops
//
// What plays, pauses and moves a video, and turns sound off and on. A video
// is named by its slide and which of the slide's pictures it is, not by a
// pointer: the deck can be made again before the op runs.

// A slide with several videos plays and pauses them together: paused if any
// is playing, else all played. Not by the first alone: a shorter one that
// has reached its end while the others go on would have K start it over,
// and pause nothing.
void
SlideVideo_ToggleSlide(App_State* app_state, StateOp_List* ops, SlideVideo_ToggleSlideOpParams* params) {
   UnusedVariable(ops);
   Video_Video* videos[DECK_MAX_PICTURES] = {0};
   U64          count = Deck_VideosFromSlide(app_state->deck, params->slide_idx, videos);
   B32          play = !_FR_AnyPlaying(videos, count);
   for (U64 i = 0; i < count; i += 1) {
      Video_SetPlaying(videos[i], play);
   }
}
STATE_OP(SlideVideo_ToggleSlide)

// Every video of a slide back or on by seconds. Playing, every one of them
// plays on from where the step puts it: one that L took to its end and J
// brings back goes on with the others, not paused there while they play.
void
SlideVideo_StepSlide(App_State* app_state, StateOp_List* ops, SlideVideo_StepSlideOpParams* params) {
   UnusedVariable(ops);
   Video_Video* videos[DECK_MAX_PICTURES] = {0};
   U64          count = Deck_VideosFromSlide(app_state->deck, params->slide_idx, videos);
   B32          was_playing = _FR_AnyPlaying(videos, count);
   for (U64 i = 0; i < count; i += 1) {
      Video_Seek(videos[i], Video_Position(videos[i]) + params->seconds);
      Video_SetPlaying(videos[i], was_playing);
   }
}
STATE_OP(SlideVideo_StepSlide)

// All of the program's sound (src\audio).
void
SlideVideo_ToggleMuted(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(app_state);
   UnusedVariable(ops);
   Audio_SetMuted(!Audio_IsMuted());
}
STATE_OP_NO_PARAMS(SlideVideo_ToggleMuted)

// The open video that is picture picture_idx of slide slide_idx, or 0.
PRIVATE Video_Video*
_SlideVideo_VideoOfPicture(const App_State* app_state, U64 slide_idx, U64 picture_idx) {
   Video_Video* result = 0;
   Deck_Deck*   deck = app_state->deck;
   if (slide_idx < deck->slide_count && picture_idx < deck->slides[slide_idx].picture_count) {
      result = deck->slides[slide_idx].pictures[picture_idx].video;
   }
   return result;
}

void
SlideVideo_TogglePicture(App_State* app_state, StateOp_List* ops, SlideVideo_TogglePictureOpParams* params) {
   UnusedVariable(ops);
   Video_Video* video = _SlideVideo_VideoOfPicture(app_state, params->slide_idx, params->picture_idx);
   if (video != 0) {
      Video_SetPlaying(video, !Video_IsPlaying(video));
   }
}
STATE_OP(SlideVideo_TogglePicture)

void
SlideVideo_SeekPicture(App_State* app_state, StateOp_List* ops, SlideVideo_SeekPictureOpParams* params) {
   UnusedVariable(ops);
   Video_Video* video = _SlideVideo_VideoOfPicture(app_state, params->slide_idx, params->picture_idx);
   if (video != 0 && Video_Duration(video) > 0) {
      Video_Seek(video, Video_Duration(video) * Clamp(0.0, params->part, 1.0));
   }
}
STATE_OP(SlideVideo_SeekPicture)

// The keys of the videos of the slide showing, while presenting: one key
// is for all of them. Returns whether one was pressed.
B32
SlideVideo_Keys(const App_State* app_state) {
   WM_EventList* events = FR_Events();
   WM_Window     window = FR_MainWindow()->os_window;
   StateOp_List* ops = app_state->op_list;
   B32           result = 0;
   if (Deck_VideoFromSlide(app_state->deck, app_state->slide_idx) == 0) {
      return 0;
   }

   if (Core_WM_KeyPress(events, window, 0, WM_Key_K)) {
      StateOp_SlideVideo_ToggleSlide(ops)->slide_idx = app_state->slide_idx;
      result = 1;
   }
   if (Core_WM_KeyPress(events, window, 0, WM_Key_M)) {
      StateOp_SlideVideo_ToggleMuted(ops);
      result = 1;
   }
   // A key held down repeats: each is a step.
   while (Core_WM_KeyPress(events, window, 0, WM_Key_J)) {
      SlideVideo_StepSlideOpParams* step = StateOp_SlideVideo_StepSlide(ops);
      step->slide_idx = app_state->slide_idx;
      step->seconds = -_SVID_STEP_SECONDS;
      result = 1;
   }
   while (Core_WM_KeyPress(events, window, 0, WM_Key_L)) {
      SlideVideo_StepSlideOpParams* step = StateOp_SlideVideo_StepSlide(ops);
      step->slide_idx = app_state->slide_idx;
      step->seconds = _SVID_STEP_SECONDS;
      result = 1;
   }

   return result;
}

// Once a frame, after the frame's input, from _FR_UpdateAppState: starts the
// video of the slide that has come up in the presentation, stops the one of
// the slide that has gone, and moves every open video on.
void
SlideVideo_Update(App_State* app_state) {
   Deck_Deck* deck = app_state->deck;

   // The slide whose video plays of itself: the one presented. None while
   // editing. Plus one, so that 0 is none.
   U64 want = (!app_state->is_editing && deck->slide_count != 0) ? app_state->slide_idx + 1 : 0;
   if (want != app_state->slide_video.auto_slide) {
      Video_Video* videos[DECK_MAX_PICTURES] = {0};
      U64        old_count = (app_state->slide_video.auto_slide != 0) ? Deck_VideosFromSlide(deck, app_state->slide_video.auto_slide - 1, videos) : 0;
      for (U64 i = 0; i < old_count; i += 1) {
         Video_SetPlaying(videos[i], 0);
      }

      if (want == 0 || !Deck_SlideHasVideo(deck, want - 1)) {
         app_state->slide_video.auto_slide = want;
      } else {
         // Opened when the slide is first drawn, which may be later this
         // frame: until then this is asked again. All of the slide's
         // videos that are in start together; one that comes in with a
         // later step (@step) waits for it, at its start.
         Deck_Slide* slide = &deck->slides[want - 1];
         if (Deck_SlideVideosAreOpen(deck, want - 1)) {
            for (U64 i = 0; i < slide->picture_count; i += 1) {
               Video_Video* video = slide->pictures[i].video;
               if (video != 0) {
                  Video_Seek(video, 0);
                  // manual: at its start, and waiting. Paused, its strip
                  // shows, which says there is something to play.
                  Video_SetPlaying(video, !slide->video_manual && slide->pictures[i].step <= app_state->step_idx);
               }
            }
            app_state->slide_video.auto_slide = want;
            app_state->slide_video.auto_step = app_state->step_idx;
         }
      }
   } else if (want != 0 && app_state->step_idx != app_state->slide_video.auto_step) {
      // A step of the slide came in, or went: its videos start with it, from
      // their start, and stop with it.
      Deck_Slide* slide = &deck->slides[want - 1];
      U32         step = app_state->step_idx;
      for (U64 i = 0; i < slide->picture_count; i += 1) {
         Video_Video* video = slide->pictures[i].video;
         U32          video_step = slide->pictures[i].step;
         if (video != 0 && video_step > step) {
            Video_SetPlaying(video, 0);
            Video_Seek(video, 0);
         } else if (video != 0 && video_step > app_state->slide_video.auto_step) {
            Video_Seek(video, 0);
            Video_SetPlaying(video, !slide->video_manual);
         }
      }
      app_state->slide_video.auto_step = step;
   }

   // What each slide's @video line says, of the videos that are open. Asked
   // every frame: the line can be written or taken away at any time.
   for (U64 i = 0; i < deck->slide_count; i += 1) {
      Deck_Slide* slide = &deck->slides[i];
      for (U64 k = 0; k < slide->picture_count; k += 1) {
         Video_Video* video = slide->pictures[k].video;
         if (video != 0) {
            Video_SetMuted(video, slide->video_mute);
            if (slide->video_loop && Video_HasEnded(video)) {
               Video_SetPlaying(video, 1); // from its start
            }
         }
      }
   }

   Deck_UpdateVideos(deck);
}

#include "slide_video_view.c"
