////////////////////////////////
//~ bgz: the presentation
//
// The deck shown slide by slide, a step at a time, with what is over it.
// This file: what it keeps from frame to frame, and its keys. Its UI build
// and drawing are present_view.c, included at the end.

// One notch of a mouse wheel, in the units Windows reports it in.
#define _PRESENT_SCROLL_PER_SLIDE 120.0f

// What the presentation keeps from one frame to the next that is not app
// state: it matters for a few frames, and nothing is lost with it. Written
// by this layer only, with no state op.
typedef struct _Present_View _Present_View;
struct _Present_View {
   // Mouse wheel movement not yet enough for a slide.
   F32 scroll_left_over;

   // When one of the video's keys was last pressed - its strip of controls
   // shows for a moment after. 0: never.
   U64 video_key_us;

   // The fade of a change of slide: the change it is of (app_state's
   // slide_changed_us), when it was first drawn, and the change whose fade
   // is over.
   U64 fade_of_us;
   U64 fade_start_us;
   U64 fade_done_of_us;

   // The links of the slide showing, as it was last drawn, and which slide
   // that was - what a click on one opens (Present_Input).
   View_Link links[VIEW_MAX_LINKS];
   U64       link_count;
   U64       links_slide_idx;

   // The slide showing's pieces as far through their animations as this
   // frame's UI build has them (_Present_AnimateSlide), and which slide that
   // is. max_U64: none.
   View_Motions motions;
   U64          motions_slide_idx;
};

PRIVATE _Present_View _present_view;

B32
Present_IsFading(const App_State* app_state) {
   return (app_state->present.fade_active && _present_view.fade_done_of_us != app_state->slide_changed_us);
}

void
Present_DeckOpened(void) {
   _present_view.video_key_us = 0;
}

void
Present_LetGoOfWheel(void) {
   _present_view.scroll_left_over = 0;
}

////////////////////////////////
//~ bgz: the presentation: input
//
//    next slide       Right, Down, Space, Return, Page Down, left click, wheel down:
//                     the slide's next step first, while it has one (@step)
//    previous slide   Left, Up, Backspace, Page Up, right click, wheel up: its
//                     last step taken away first
//    first / last     Home / End
//    a link           a left click on its words opens it, and is not the
//                     next slide
//    play / pause     P
//    fullscreen       F, F11 or Alt+Return. Esc leaves it
//    slide number     I
//    notes            N: the slide's @note lines and what comes next
//    video            K plays and pauses the slide's video, J and L go back
//                     and on 5 seconds, M turns sound off and on (slide_video\slide_video.c)
//    presenter view   V: a second window with the slide, the next one, the
//                     notes and a clock (presenter\presenter.c)
//    this list        H or F1
//    edit             F5 or Esc, for a text deck: back to the edit screen
//    open             drop a folder, an image or a text deck (.md, .txt) on the
//                     window
//    quit             Esc (a folder of images), or closing the window

void
Present_Input(const App_State* app_state, StateOp_List* ops) {
   WM_EventList* events = FR_Events();
   WM_Window     window = FR_MainWindow()->os_window;
   U64           now_us = NowTimeUS();

   F32 scroll = 0;
   for (WM_Event* event = events->first; event != 0; event = event->next) {
      if (event->kind == WM_EventKind_WindowClose) {
         StateOp_App_RequestQuit(ops);
      }
      if (event->kind == WM_EventKind_Scroll) {
         // Over a block with more words than room, the wheel moves through
         // its words (caret\caret.c). Anywhere else, through the slides.
         //
         // Over the block in this window only: the presenter's window hands
         // its wheel on too (Presenter_Input), and where its mouse is says
         // nothing of what is under it here - asked of this window's mouse,
         // a turn over the presenter's notes would scroll whatever block of
         // the slide happens to be at the same place in this one. The
         // event's own place, which is in the window it came to.
         B32 is_here = (event->window.u64[0] == window.u64[0]);
         if (!(is_here && Caret_PresentWheel(app_state, event->pos, event->delta.y / 120.0f))) {
            scroll += event->delta.y;
         }
      }
      // Of several things dropped at once, the first is opened. The rest of
      // this frame's input was for the deck that is going.
      if (event->kind == WM_EventKind_FileDrop && event->strings.first != 0) {
         StateOp_App_OpenPath(ops)->path = PushStr8Copy(ops->arena, event->strings.first->string);
         return;
      }
   }

   //- bgz: overlays
   if (Core_WM_KeyPress(events, window, 0, WM_Key_I)) {
      StateOp_App_ToggleInfo(ops);
   }
   if (Core_WM_KeyPress(events, window, 0, WM_Key_N)) {
      StateOp_App_ToggleNotes(ops);
   }
   if (Core_WM_KeyPress(events, window, 0, WM_Key_V)) {
      StateOp_App_TogglePresenter(ops);
   }

   //- bgz: the slide's video, if it has one (slide_video\slide_video.c)
   {
      if (SlideVideo_Keys(app_state)) {
         _present_view.video_key_us = now_us;
      }
   }
   if (Core_WM_KeyPress(events, window, 0, WM_Key_H) || Core_WM_KeyPress(events, window, 0, WM_Key_F1)) {
      StateOp_App_ToggleHelp(ops);
   }

   //- bgz: fullscreen, the edit screen and quit
   B32 is_fullscreen = app_state->fullscreen;
   B32 fullscreen_pressed = 0;
   fullscreen_pressed |= Core_WM_KeyPress(events, window, 0, WM_Key_F);
   fullscreen_pressed |= Core_WM_KeyPress(events, window, 0, WM_Key_F11);
   fullscreen_pressed |= Core_WM_KeyPress(events, window, WM_Modifier_Alt, WM_Key_Return);
   if (fullscreen_pressed) {
      StateOp_App_ToggleFullscreen(ops);
   }

   B32 edit_pressed = Core_WM_KeyPress(events, window, 0, WM_Key_F5);
   if (edit_pressed && app_state->editor == 0) {
      // Said, rather than nothing happening: F5 is in the list of keys.
      StateOp_App_Notice(ops)->notice = Str8Lit("A folder of images has no text to edit. F5 is for text decks (.md).");
   }
   if (Core_WM_KeyPress(events, window, 0, WM_Key_Esc)) {
      if (is_fullscreen) {
         StateOp_App_ToggleFullscreen(ops);
      } else if (app_state->editor != 0) {
         edit_pressed = 1;
      } else {
         StateOp_App_RequestQuit(ops);
      }
   }
   if (edit_pressed && app_state->editor != 0) {
      StateOp_App_StartEditing(ops);
      return;
   }

   //- bgz: a link on the slide (deck.h's Deck_Link): a click on it opens
   // it, and is not the next slide. The links are where the slide was last
   // drawn; the mouse is asked, as a press says nothing of where it was.
   S64 link_idx = (_present_view.links_slide_idx == app_state->slide_idx)
                      ? View_LinkAt(_present_view.links, _present_view.link_count, Core_WM_MouseFromWindow(window))
                      : -1;
   if (link_idx >= 0) {
      WM_Event* next_event = 0;
      for (WM_Event* event = events->first; event != 0; event = next_event) {
         next_event = event->next;
         if (event->kind == WM_EventKind_Press && event->key == WM_Key_LeftMouseButton && event->window.u64[0] == window.u64[0]) {
            View_Link* link = &_present_view.links[link_idx];
            StateOp_App_OpenLink(ops)->address = PushStr8Copy(ops->arena, Str8(link->address, link->address_size));
            Core_WM_EatEvent(events, event);
         }
      }
   }

   //- bgz: which slide, and which of its steps
   //
   // Worked out here, however many presses there were this frame, and asked
   // for once: the fade is from the slide that was on screen to the one that
   // ends up showing (App_GoToSlide). A press is the slide's next step
   // (deck's @step) while it has one, and back takes the last away
   // (Deck_StepFrom).
   WM_Key next_keys[] = {WM_Key_Right, WM_Key_Down, WM_Key_Space, WM_Key_Return, WM_Key_PageDown, WM_Key_LeftMouseButton};
   WM_Key prev_keys[] = {WM_Key_Left, WM_Key_Up, WM_Key_Backspace, WM_Key_PageUp, WM_Key_RightMouseButton};

   Deck_Deck* deck = app_state->deck;
   U64        slide_count = deck->slide_count;
   U64        slide_idx = app_state->slide_idx;
   U32        step = app_state->step_idx;
   if (slide_count != 0) {
      U64 last_idx = slide_count - 1;

      // A key held down repeats, and each repeat is a press of its own. The
      // deck does not wrap by hand: next at the last slide's end stays there.
      for (U64 i = 0; i < ArrayCount(next_keys); i += 1) {
         while (Core_WM_KeyPress(events, window, 0, next_keys[i])) {
            Deck_StepFrom(deck, slide_idx, step, 1, &slide_idx, &step);
         }
      }
      for (U64 i = 0; i < ArrayCount(prev_keys); i += 1) {
         while (Core_WM_KeyPress(events, window, 0, prev_keys[i])) {
            Deck_StepFrom(deck, slide_idx, step, -1, &slide_idx, &step);
         }
      }

      // The wheel: a press a notch. A touchpad sends many small movements,
      // which add up here until they come to a notch.
      _present_view.scroll_left_over += scroll;
      while (_present_view.scroll_left_over >= _PRESENT_SCROLL_PER_SLIDE) {
         _present_view.scroll_left_over -= _PRESENT_SCROLL_PER_SLIDE;
         Deck_StepFrom(deck, slide_idx, step, 1, &slide_idx, &step);
      }
      while (_present_view.scroll_left_over <= -_PRESENT_SCROLL_PER_SLIDE) {
         _present_view.scroll_left_over += _PRESENT_SCROLL_PER_SLIDE;
         Deck_StepFrom(deck, slide_idx, step, -1, &slide_idx, &step);
      }

      // The first and the last that are shown: not a board. The first at
      // its start, the last with all its steps.
      if (Core_WM_KeyPress(events, window, 0, WM_Key_Home)) {
         U64 first_shown = Deck_SlideToShow(deck, 0, 1);
         if (first_shown < slide_count) {
            slide_idx = first_shown;
            step = 0;
         }
      }
      if (Core_WM_KeyPress(events, window, 0, WM_Key_End)) {
         U64 last_shown = Deck_SlideToShow(deck, last_idx, -1);
         if (last_shown < slide_count) {
            slide_idx = last_shown;
            step = deck->slides[last_shown].step_count;
         }
      }

      //- bgz: playing
      //
      // P's op runs after this, so what it will leave is worked out here.
      B32 playing = app_state->present.playing;
      U64 play_from_us = app_state->present.play_from_us;
      if (Core_WM_KeyPress(events, window, 0, WM_Key_P)) {
         StateOp_App_TogglePlaying(ops);
         playing = !playing;
         play_from_us = now_us;
      }
      // Only when nothing above moved the deck this frame: a slide or a step
      // changed by hand starts its turn over (App_GoToSlide). A turn is a
      // press: a step of the slide, or the next slide.
      if (playing && slide_idx == app_state->slide_idx && step == app_state->step_idx) {
         U64 play_us = (U64)(FR_PLAY_SECONDS * 1000000.0f);
         if (now_us - play_from_us >= play_us) {
            // The next press, and from the last slide's end the first.
            U64 next_idx = slide_idx;
            U32 next_step = step;
            Deck_StepFrom(deck, slide_idx, step, 1, &next_idx, &next_step);
            if (next_idx == slide_idx && next_step == step) {
               U64 first_shown = Deck_SlideToShow(deck, 0, 1);
               next_idx = (first_shown < slide_count) ? first_shown : slide_idx;
               next_step = 0;
            }
            slide_idx = next_idx;
            step = next_step;
         }
      }
   }

   if (slide_idx != app_state->slide_idx || step != app_state->step_idx) {
      App_GoToSlideOpParams* go = StateOp_App_GoToSlide(ops);
      go->slide_idx = slide_idx;
      go->step = step;
   }
}

#include "present_view.c"
