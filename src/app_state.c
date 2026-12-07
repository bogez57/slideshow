////////////////////////////////
//~ bgz: app state's ops
//
// The state ops for what belongs to no layer: the notice, quitting, what is
// shown over a slide, which slide is showing. Declared in app_state.h, pushed
// with StateOp_<Name>(ops), and run by _FR_UpdateAppState (frame.c).

void
App_Notice(App_State* app_state, StateOp_List* ops, App_NoticeOpParams* params) {
   UnusedVariable(ops);
   app_state->notice = params->notice;
   app_state->notice_us = NowTimeUS();
}
STATE_OP(App_Notice)

void
App_RequestQuit(App_State* app_state, StateOp_List* ops) {
   B32 has_unsaved = (app_state->editor != 0 && Editor_HasUnsavedChanges(app_state->editor));
   if (has_unsaved && !app_state->quit_warned) {
      app_state->quit_warned = 1;
      StateOp_App_Notice(ops)->notice = Str8Lit("Unsaved changes. Ctrl+S saves. Close again to quit without saving.");
   } else if (Copy_IsBusy(app_state) && !app_state->quit_warned_copy) {
      // Its slide names the file as it will be in the deck's folder.
      app_state->quit_warned_copy = 1;
      StateOp_App_Notice(ops)->notice = Str8Lit("Still copying a video into the deck's folder. Close again to quit anyway.");
   } else {
      app_state->quit = 1;
   }
}
STATE_OP_NO_PARAMS(App_RequestQuit)

void
App_ToggleInfo(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   app_state->show_info = !app_state->show_info;
}
STATE_OP_NO_PARAMS(App_ToggleInfo)

void
App_ToggleNotes(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   app_state->show_notes = !app_state->show_notes;
}
STATE_OP_NO_PARAMS(App_ToggleNotes)

void
App_ToggleHelp(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   app_state->show_help = !app_state->show_help;
}
STATE_OP_NO_PARAMS(App_ToggleHelp)

void
App_ToggleFullscreen(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   app_state->fullscreen = !app_state->fullscreen;
}
STATE_OP_NO_PARAMS(App_ToggleFullscreen)

void
App_TogglePresenter(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   app_state->presenter_open = !app_state->presenter_open;
   if (app_state->presenter_open) {
      app_state->presenter_started_us = NowTimeUS();
      app_state->presenter_paused_us = 0;
   }
}
STATE_OP_NO_PARAMS(App_TogglePresenter)

void
App_ClosePresenter(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   app_state->presenter_open = 0;
}
STATE_OP_NO_PARAMS(App_ClosePresenter)

void
App_TogglePlaying(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   app_state->playing = !app_state->playing;
   app_state->play_from_us = NowTimeUS();
}
STATE_OP_NO_PARAMS(App_TogglePlaying)

void
App_StartEditing(App_State* app_state, StateOp_List* ops) {
   UnusedVariable(ops);
   if (app_state->editor == 0) {
      return;
   }

   // Back to the text, at the slide that was showing - unless the cursor
   // is on that slide already, and then it stays where it was.
   Deck_Deck* deck = app_state->deck;
   if (deck->slide_count != 0 && Deck_SlideFromTextPos(deck, app_state->editor->cursor) != app_state->slide_idx) {
      Editor_SetCursor(app_state->editor, deck->slides[app_state->slide_idx].text_pos);
   }
   app_state->is_editing = 1;
   app_state->playing = 0;
   app_state->fade_active = 0;
   app_state->fullscreen = 0;
}
STATE_OP_NO_PARAMS(App_StartEditing)

void
App_OpenPath(App_State* app_state, StateOp_List* ops, App_OpenPathOpParams* params) {
   UnusedVariable(ops);
   if (FR_OpenPath(app_state, params->path)) {
      app_state->show_open = 0;
   }
}
STATE_OP(App_OpenPath)

// A link's address opened outside the program, with what the system has for
// it, as a double click in the file browser would: 1 when one was started.
// Windows' ShellExecuteW: COBJMACROS as audio_wasapi.c has it, as this
// includes windows.h before that file does.
#if OS_WINDOWS
#pragma push_macro("internal")
#pragma push_macro("global")
#undef internal
#undef global
#define COBJMACROS
#include <windows.h>
#include <shellapi.h>
#pragma pop_macro("global")
#pragma pop_macro("internal")
#pragma comment(lib, "shell32")
#endif

PRIVATE B32
_App_OpenOutside(String8 target) {
   B32 result = 0;
#if OS_WINDOWS
   Temp   scratch = ScratchBegin(0, 0);
   int    wide_count = MultiByteToWideChar(CP_UTF8, 0, (char*)target.str, (int)target.size, 0, 0);
   WCHAR* wide = PushArray(scratch.arena, WCHAR, (U64)wide_count + 1);
   MultiByteToWideChar(CP_UTF8, 0, (char*)target.str, (int)target.size, wide, wide_count);
   wide[wide_count] = 0;
   // Above 32 is success; the rest are error codes.
   HINSTANCE opened = ShellExecuteW(0, L"open", wide, 0, 0, SW_SHOWNORMAL);
   result = ((INT_PTR)opened > 32);
   ScratchEnd(scratch);
#else
   UnusedVariable(target);
#endif
   return result;
}

void
App_OpenLink(App_State* app_state, StateOp_List* ops, App_OpenLinkOpParams* params) {
   String8 address = Str8SkipChopWhitespace(params->address);
   if (address.size == 0) {
      StateOp_App_Notice(ops)->notice = Str8Lit("That link has no address yet: it goes between its ( and )");
      return;
   }
   Temp scratch = ScratchBegin(0, 0);
   B32  is_web = 0;
   for (U64 i = 0; i + 3 <= address.size && !is_web; i += 1) {
      is_web = MemoryMatch(address.str + i, "://", 3);
   }
   is_web |= Str8Match(Str8Prefix(address, 7), Str8Lit("mailto:"), StringMatchFlag_CaseInsensitive);
   String8 target = address;
   if (!is_web && Str8Match(Str8Prefix(address, 4), Str8Lit("www."), StringMatchFlag_CaseInsensitive)) {
      target = PushStr8F(scratch.arena, "https://%S", address);
   } else if (!is_web) {
      // A file or a folder: from the deck's, as a picture's path is.
      B32 is_whole = ((address.size >= 2 && address.str[1] == ':') || address.str[0] == '\\' || address.str[0] == '/');
      if (!is_whole && app_state->deck != 0 && app_state->deck->folder.size != 0) {
         target = PushStr8F(scratch.arena, "%S\\%S", FR_WholePath(scratch.arena, app_state->deck->folder), address);
      } else {
         target = PushStr8Copy(scratch.arena, address);
      }
      for (U64 i = 0; i < target.size; i += 1) {
         if (target.str[i] == '/') {
            target.str[i] = '\\';
         }
      }
   }
   if (!_App_OpenOutside(target)) {
      StateOp_App_Notice(ops)->notice = Str8Lit("Could not open that link: no such file, or nothing to open it with");
   }
   ScratchEnd(scratch);
}
STATE_OP(App_OpenLink)

void
App_GoToSlide(App_State* app_state, StateOp_List* ops, App_GoToSlideOpParams* params) {
   UnusedVariable(ops);
   U64 slide_count = app_state->deck->slide_count;
   U64 slide_idx = (slide_count != 0) ? Min(params->slide_idx, slide_count - 1) : app_state->slide_idx;

   // A board is not shown when presenting: the next slide the way the deck
   // is going, or no change with none that way.
   if (!app_state->is_editing && slide_count != 0 && app_state->deck->slides[slide_idx].is_canvas) {
      U64 shown_idx = Deck_SlideToShow(app_state->deck, slide_idx, (slide_idx >= app_state->slide_idx) ? 1 : -1);
      slide_idx = (shown_idx < slide_count) ? shown_idx : app_state->slide_idx;
   }

   // The fade is from the slide that was on screen to this one.
   //
   // A change that comes before the last one's fade is over is a cut, with no
   // fade. Otherwise a held key, which changes slide many times in the length
   // of one fade, would show every slide it passes only faintly.
   if (slide_idx != app_state->slide_idx) {
      U64 now_us = NowTimeUS();
      U64 fade_us = (U64)(FR_FADE_SECONDS * 1000000.0f);
      B32 is_soon_after_last = (FR_IsFading(app_state) ||
                                (app_state->slide_changed_us != 0 && now_us - app_state->slide_changed_us < fade_us));

      app_state->fade_active = !is_soon_after_last;
      app_state->fade_from_idx = app_state->slide_idx;
      app_state->fade_from_step = app_state->step_idx;

      app_state->slide_idx = slide_idx;
      app_state->slide_changed_us = now_us;
      app_state->play_from_us = now_us;
   }

   U32 step = (slide_count != 0) ? Min(params->step, app_state->deck->slides[app_state->slide_idx].step_count) : 0;
   if (step != app_state->step_idx) {
      app_state->step_idx = step;
      app_state->play_from_us = NowTimeUS();
   }
}
STATE_OP(App_GoToSlide)
