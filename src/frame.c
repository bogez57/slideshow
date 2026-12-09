////////////////////////////////
//~ bgz: one frame's work
//
// FrameWork is everything between the renderer's begin and end of a frame
// (main.c), in the editor project's order:
//
//    1. _FR_UpdateAppState   runs the state ops the UI build pushed last frame
//    2. the input            of the screen that is up, which pushes ops
//    3. _FR_UpdateAppState   runs those, so a key is drawn the frame it is pressed
//    4. the UI build         the open screen, and the whole of the screen that
//                            is up: the edit screen (edit_screen\edit_screen.c), or the
//                            presentation (present\present.c). Its clicks
//                            push ops, for step 1 of the next frame
//    5. the draw
//
// App state is written in _FR_UpdateAppState only (state_ops\state_ops.h):
// every other step is handed a const App_State. It also runs with no events
// at all, when Windows asks for a repaint during a resize - see
// _Main_RepaintFrame in main.c.

////////////////////////////////
//~ bgz: what the two screens share

// How often a text deck's file is looked at for having been written when
// nothing says it has been: the watch on its folder (FileWatchOpen) says so
// at once, and this is for a folder that could not be watched, or a change
// the watch missed.
#define _FR_RELOAD_CHECK_SECONDS 2.0f

// What a frame remembers from one frame to the next that is not app state:
// it matters for a few frames, and nothing is lost with it. Written by this
// file only, with no state op.
typedef struct FR_State FR_State;
struct FR_State {
   // The window's size when the font cache was last emptied (_FR_BeginText).
   Vec2F32 text_window_dim;

   // When the main window's last UI build began, for its animations. 0: none
   // yet.
   U64 ui_last_frame_us;

   // When the text deck's file was last looked at for changes from outside
   // (FR_SyncDeck).
   U64 reload_checked_us;

   // Counts the frames, for the op history (state_ops\state_ops.h).
   U64 frame_idx;

   // The log's file for this run, and how much has been written to it.
   File log_file;
   U64  log_file_off;

   // What main.c handed to the last FrameWork (FR_MainWindow, FR_Events).
   const FR_Window* window;
   WM_EventList*    events;
};

PRIVATE FR_State _frame_state;

String8
FR_CurrentNotice(const App_State* app_state) {
   String8 result = {0};
   U64     notice_us = (U64)(FR_NOTICE_SECONDS * 1000000.0f);
   if (app_state->notice.size != 0 && NowTimeUS() - app_state->notice_us < notice_us) {
      result = app_state->notice;
   }
   return result;
}

String8
FR_WholePath(Arena* arena, String8 path) {
   B32 is_whole = ((path.size >= 2 && path.str[1] == ':') ||
                   (path.size >= 1 && (path.str[0] == '\\' || path.str[0] == '/')));

   String8 result = {0};
   if (is_whole) {
      result = PushStr8Copy(arena, path);
   } else {
      Temp    scratch = ScratchBegin(&arena, 1);
      String8 start = GetCurrentPath(scratch.arena);
      while (start.size > 0 && (start.str[start.size - 1] == '\\' || start.str[start.size - 1] == '/')) {
         start.size -= 1;
      }
      // "." and ".\\name" are the folder itself and name in it.
      while (path.size >= 1 && path.str[0] == '.' &&
             (path.size == 1 || path.str[1] == '\\' || path.str[1] == '/')) {
         path = Str8Skip(path, Min(path.size, 2));
      }
      result = (path.size != 0) ? PushStr8F(arena, "%S\\%S", start, path) : PushStr8Copy(arena, start);
      ScratchEnd(scratch);
   }

   for (U64 i = 0; i < result.size; i += 1) {
      if (result.str[i] == '/') {
         result.str[i] = '\\';
      }
   }
   // No \ at the end - but a drive's own folder keeps its one: C:\ .
   while (result.size > 3 && result.str[result.size - 1] == '\\') {
      result.size -= 1;
   }

   return result;
}

String8
FR_LocalFolder(Arena* arena) {
   String8 result = PushStr8F(arena, "%S\\local", GetProcessInfo()->binary_path);
   if (!FilePathExists(result)) {
      MakeDirectory(result);
   }
   return result;
}

////////////////////////////////
//~ bgz: the log's file and the console



void
FR_OpenLogFile(void) {
   Temp    scratch = ScratchBegin(0, 0);
   String8 folder = PushStr8F(scratch.arena, "%S\\logs", FR_LocalFolder(scratch.arena));
   if (!FilePathExists(folder)) {
      MakeDirectory(folder);
   }

   // The last run's log is kept, one back: it is the one wanted after a run
   // that went wrong.
   String8 path = PushStr8F(scratch.arena, "%S\\slideshow_log.txt", folder);
   if (FilePathExists(path)) {
      CopyFilePath(PushStr8F(scratch.arena, "%S\\slideshow_log_previous.txt", folder), path);
   }

   // ShareRead: it can be read while the program runs.
   _frame_state.log_file = FileOpen(AccessFlag_Write | AccessFlag_ShareRead, path);
   _frame_state.log_file_off = 0;

   ScratchEnd(scratch);
}

void
FR_CloseLogFile(void) {
   FileClose(_frame_state.log_file);
}

void
FR_WriteLogs(LogResult logs) {
   Temp scratch = ScratchBegin(0, 0);

   char* prefixes[LogKind_COUNT] = {0};
   prefixes[LogKind_Info] = ">>> ";
   prefixes[LogKind_UserError] = "!!! ";
   prefixes[LogKind_UserWarning] = "??? ";

   for (U64 kind = 0; kind < LogKind_COUNT; kind += 1) {
      // A line at a time, each with what kind it is in front.
      String8 text = logs.strings[kind];
      U64     pos = 0;
      while (pos < text.size) {
         U64 line_start = pos;
         while (pos < text.size && text.str[pos] != '\n') pos += 1;
         String8 line = Str8SkipChopWhitespace(Str8Substr(text, R1U64(line_start, pos)));
         pos += 1;
         if (line.size == 0) {
            continue;
         }

         String8 out = PushStr8F(scratch.arena, "%s%S\n", prefixes[kind], line);
         if (!FileMatch(_frame_state.log_file, FileZero())) {
            _frame_state.log_file_off += FileWrite(_frame_state.log_file, R1U64(_frame_state.log_file_off, _frame_state.log_file_off + out.size), out.str);
         }
         // And to the console, for a run started from one.
         StdoutWrite(out);
      }
   }

   ScratchEnd(scratch);
}

// F9: the op history (state_ops\state_ops.h), to the log's file and the
// console as it is, its columns kept: not a line of the log each.
PRIVATE void
_FR_PrintOpHistory(void) {
   Temp    scratch = ScratchBegin(0, 0);
   String8 text = StateOp_HistoryText(scratch.arena, 0);
   if (!FileMatch(_frame_state.log_file, FileZero())) {
      _frame_state.log_file_off += FileWrite(_frame_state.log_file, R1U64(_frame_state.log_file_off, _frame_state.log_file_off + text.size), text.str);
   }
   StdoutWrite(text);
   ScratchEnd(scratch);
}

////////////////////////////////
//~ bgz: opening a deck, and keeping it the text's

B32
FR_OpenPath(App_State* app_state, String8 path) {
   // Not over unsaved changes, unless they were chosen to be let go: the
   // path is kept, and the open screen asks what to do with them (its foot:
   // Open_Build, Open_Resolve).
   if (app_state->editor != 0 && Editor_HasUnsavedChanges(app_state->editor) && !app_state->open.discards) {
      if (path.size <= sizeof(app_state->open.pending)) {
         MemoryCopy(app_state->open.pending, path.str, path.size);
         app_state->open.pending_size = path.size;
         app_state->open.pending_is_new = 0;
         if (!app_state->open.show) {
            StateOp_Open_Show(app_state->op_list);
         }
      } else {
         StateOp_App_Notice(app_state->op_list)->notice = Str8Lit("Unsaved changes. Save (Ctrl+S) before opening something else.");
      }
      return 0;
   }
   app_state->open.pending_size = 0;

   U64        first_slide = 0;
   Deck_Deck* deck = Deck_OpenPath(path, &first_slide);
   B32        is_text = (deck->file.size != 0);

   // A text file with no slides yet is a deck to be written. Anything else
   // with no slides is nothing to show, and the deck that is open stays.
   if (!is_text && deck->slide_count == 0 && app_state->deck != 0) {
      LogUserErrorF("Nothing to show in %S: no images, and not a text deck (.md, .txt)\n", path);
      StateOp_App_Notice(app_state->op_list)->notice = Str8Lit("Nothing to show there: no images, and not a text deck (.md, .txt).");
      Deck_Close(deck);
      return 0;
   }

   LogInfoF("Opened %S: %llu slides\n", is_text ? deck->file : deck->folder, (unsigned long long)deck->slide_count);

   if (app_state->deck != 0) {
      Deck_Close(app_state->deck);
   }
   if (app_state->editor != 0) {
      Editor_Close(app_state->editor);
      app_state->editor = 0;
   }
   if (app_state->deck_watch != 0) {
      FileWatchClose(app_state->deck_watch);
      app_state->deck_watch = 0;
   }

   U64 now_us = NowTimeUS();
   app_state->deck = deck;
   app_state->slide_idx = first_slide;
   app_state->step_idx = 0;
   app_state->slide_changed_us = now_us;
   app_state->present.play_from_us = now_us;
   app_state->present.playing = 0;
   app_state->quit_warned = 0;
   // The slide numbers are the new deck's: none of its videos was started.
   app_state->slide_video.auto_slide = 0;
   Present_DeckOpened();
   // Nor is what the edit screen kept of the old deck's slide the new one's:
   // where its pieces were laid out, and a piece held by the mouse.
   g_edit_screen_view.hit_count = 0;
   g_edit_screen_view.run_count = 0;
   g_edit_screen_view.box_count = 0;
   Place_GiveUp();

   // A text deck opens on the edit screen. Its deck is made again from the
   // editor's text at the next FR_SyncDeck: 0 is no edit_count an editor has.
   if (is_text) {
      app_state->editor = Editor_Open(deck->file);
      app_state->parsed_edit_count = 0;
      Vim_EditorOpened(app_state);

      // Its folder is watched, to know at once when something else writes
      // the file.
      if (app_state->watch_arena == 0) {
         app_state->watch_arena = ArenaAlloc();
      }
      ArenaClear(app_state->watch_arena);
      Temp scratch = ScratchBegin(0, 0);
      app_state->deck_watch = FileWatchOpen(app_state->watch_arena, FR_WholePath(scratch.arena, deck->folder), 0);
      if (app_state->deck_watch == 0) {
         LogInfoF("Could not watch %S for changes: the deck's file is looked at every %.0f seconds instead\n", deck->folder,
                  _FR_RELOAD_CHECK_SECONDS);
      }
      ScratchEnd(scratch);
   }
   app_state->is_editing = is_text;
   app_state->edit_screen.show_format = 1;

   // The old deck's slides are gone, so the first of the new one fades in
   // over the background.
   app_state->present.fade_active = 1;
   app_state->present.fade_from_idx = deck->slide_count;

   // Remembered, to be opened again at the next start - if it is there: a
   // text deck that has not been saved yet is not.
   String8 opened = is_text ? deck->file : deck->folder;
   if (opened.size != 0 && FilePathExists(opened)) {
      Open_RememberDeck(app_state, opened);
   }

   return 1;
}

void
FR_SyncDeck(App_State* app_state) {
   Editor_Editor* editor = app_state->editor;
   if (editor == 0) {
      return;
   }

   //- bgz: the file, written by something else
   //
   // Read again only if nothing here would be lost by it. With unsaved
   // changes the text here wins, and saving it writes over the file.
   //
   // The watch only says that something in the folder changed - when to
   // look. What is looked at is the file's own time (Editor_FileHasChanged).
   B32 look_now = 0;
   if (app_state->deck_watch != 0) {
      Temp        scratch = ScratchBegin(0, 0);
      FileChanges changes = FileWatchPoll(scratch.arena, app_state->deck_watch);
      look_now = (changes.paths.node_count != 0 || changes.overflowed);
      ScratchEnd(scratch);
   }
   U64 now_us = NowTimeUS();
   U64 check_us = (U64)(_FR_RELOAD_CHECK_SECONDS * 1000000.0f);
   if (look_now || now_us - _frame_state.reload_checked_us >= check_us) {
      _frame_state.reload_checked_us = now_us;
      if (Editor_FileHasChanged(editor) && !Editor_HasUnsavedChanges(editor)) {
         Editor_Reload(editor);
         LogInfoF("%S was written by something else: read again\n", editor->file);
      }
   }

   //- bgz: the deck, from the text as it is now
   if (editor->edit_count != app_state->parsed_edit_count) {
      app_state->parsed_edit_count = editor->edit_count;

      // Pictures already loaded go over to the new deck, or every key typed
      // would decode the slide's picture again.
      Deck_Deck* deck = Deck_OpenText(Editor_Text(editor), editor->file);
      Deck_TakeImages(deck, app_state->deck);
      Deck_Close(app_state->deck);
      app_state->deck = deck;

      if (app_state->slide_idx >= deck->slide_count) {
         app_state->slide_idx = (deck->slide_count != 0) ? deck->slide_count - 1 : 0;
      }
      // The slide a fade was from may be no more.
      app_state->present.fade_active = 0;
   }
}

////////////////////////////////
//~ bgz: the frame

// The font cache's turn of the frame, before any text is measured or drawn.
PRIVATE void
_FR_BeginText(Vec2F32 window_dim) {
   // Text is drawn at sizes that follow the window's (view.h), and the font
   // cache keeps every glyph of every size it has drawn, in textures. Left
   // alone, dragging the window's edge would fill it with sizes never used
   // again. So a new window size empties it: what this frame draws is put
   // back in as it is drawn.
   if (window_dim.x != _frame_state.text_window_dim.x || window_dim.y != _frame_state.text_window_dim.y) {
      _frame_state.text_window_dim = window_dim;
      Core_FNT_Reset();
   }

   // Lets go of the last frame's measured strings.
   Core_FNT_Frame();
}

// The one place app state is changed: runs the state ops pushed since it was
// last called (state_ops\state_ops.h). Twice a frame, as in the editor
// project: at its start, for what the UI build pushed last frame, and after
// the input. What it returns is the app state for the code after it to read.
PRIVATE const App_State*
_FR_UpdateAppState(App_State* app_state, StateOp_List* ops, B32 is_after_input, Vec2F32 window_dim) {
   StateOp_ProcessList(app_state, ops, _frame_state.frame_idx);

   // The deck, made again from the text if an op changed it - or something
   // else wrote the file - and on the edit screen the slide the cursor is on.
   // So everything after this reads a deck that is of the text as it is.
   FR_SyncDeck(app_state);
   if (app_state->is_editing && app_state->editor != 0) {
      app_state->slide_idx = Deck_SlideFromTextPos(app_state->deck, app_state->editor->cursor);
   }

   // Once a frame, on the state the input's ops left - the slide showing,
   // the screen that is up: what goes on by itself.
   if (is_after_input) {
      FileCopy_Update(app_state);
      SlideVideo_Update(app_state);
      EditScreen_ScrollText(app_state, window_dim);
   }

   return app_state;
}

// The debug build's check that only the update changes app state: what it
// left - the app state, the deck and its slides, the editor - is still so
// when the update runs again, and at the frame's end. The compiler stops a
// write to a field of a const App_State, but not one through its pointers.
// Not the pictures: loading them as they are shown is no change.
typedef struct _FR_StateCheck _FR_StateCheck;
struct _FR_StateCheck {
   App_State     app_state;
   Deck_Deck     deck;
   Deck_Slide*   slides;
   Editor_Editor editor;
};

PRIVATE void
_FR_StateCheckTake(_FR_StateCheck* check, const App_State* app_state) {
   check->app_state = *app_state;
   check->deck = *app_state->deck;
   check->slides = PushArrayNoZero(app_state->frame_arena, Deck_Slide, Max(app_state->deck->slide_count, 1));
   MemoryCopy(check->slides, app_state->deck->slides, sizeof(Deck_Slide) * app_state->deck->slide_count);
   MemoryZeroStruct(&check->editor);
   if (app_state->editor != 0) {
      check->editor = *app_state->editor;
   }
}

PRIVATE B32
_FR_StateCheckMatches(_FR_StateCheck* check, const App_State* app_state) {
   B32 result = (MemoryMatchStruct(&check->app_state, app_state) && MemoryMatchStruct(&check->deck, app_state->deck) &&
                 MemoryMatch(check->slides, app_state->deck->slides, sizeof(Deck_Slide) * app_state->deck->slide_count));
   if (result && app_state->editor != 0) {
      result = MemoryMatchStruct(&check->editor, app_state->editor);
   }
   return result;
}

const FR_Window*
FR_MainWindow(void) {
   return _frame_state.window;
}

WM_EventList*
FR_Events(void) {
   return _frame_state.events;
}

void
FrameWork(App_State* rw_app_state, const FR_Window* window, WM_EventList* events, const Presenter_Window* presenter_window) {
   // The one handle here that app state can be changed through: only
   // _FR_UpdateAppState is given it. Everything else reads app_state.
   StateOp_List* ops = rw_app_state->op_list;

   _frame_state.frame_idx += 1;
   _frame_state.window = window;
   _frame_state.events = events;

   // What is logged this frame is gathered, and written at the frame's end.
   LogSelect(rw_app_state->log);
   LogScopeBegin();

   Vec2F32 window_dim = Dim2F32(Core_WM_ClientRectFromWindow(window->os_window));

   // Before the ops and the input: both measure text, to know what a click
   // is on.
   _FR_BeginText(window_dim);

   // Before the UI build too: the edit screen lays its slide out there, into
   // a bucket of its own, to know where its pieces are this frame.
   Core_D_BeginFrame();

   // What the UI build asked for last frame, so the input below is read
   // against state that has those clicks in it.
   const App_State* app_state = _FR_UpdateAppState(rw_app_state, ops, 0, window_dim);
   _FR_StateCheck   check = {0};
   if (BUILD_DEBUG) {
      _FR_StateCheckTake(&check, app_state);
   }

   // The presenter's window is for presenting: it goes when the text comes
   // back. Its keys are made the main window's before anything reads them.
   Presenter_Input(app_state, events, presenter_window);
   if (app_state->presenter.open && app_state->is_editing) {
      StateOp_App_ClosePresenter(ops);
   }

   // The open screen is over either screen, and while it is up the input is
   // all its own.
   if (!app_state->open.show && Core_WM_KeyPress(events, window->os_window, WM_Modifier_Ctrl, WM_Key_O)) {
      StateOp_Open_Show(ops);
   }

   // On every screen. What is up to here: this frame's input is not in it.
   if (Core_WM_KeyPress(events, window->os_window, 0, WM_Key_F9)) {
      _FR_PrintOpHistory();
   }

   // Input can change which screen is up, so that is asked again for drawing.
   if (app_state->open.show) {
      Open_Input(app_state, ops);
   } else if (app_state->is_editing) {
      EditScreen_Input(app_state, ops, window_dim);
   } else {
      Present_Input(app_state, ops);
   }
   // The wheel's small movements add up only while presenting.
   if (app_state->open.show || app_state->is_editing) {
      Present_LetGoOfWheel();
   }

   // What the input asked for, so that it is drawn this frame.
   Assert(!BUILD_DEBUG || _FR_StateCheckMatches(&check, app_state));
   app_state = _FR_UpdateAppState(rw_app_state, ops, 1, window_dim);
   if (BUILD_DEBUG) {
      _FR_StateCheckTake(&check, app_state);
   }

   // The UI tree, built after the screens' own input, against the screen
   // that input left up. UI_EndBuild lays it out; it is drawn below, over
   // what the screens draw by hand.
   //
   // What is built first is drawn on top and asked for clicks first, so the
   // open screen comes first: its backdrop takes every click and turn of the
   // wheel that misses its panel. Under it, the edit screen's panels are
   // built only to be seen.
   {
      UIBuild_Begin(app_state, window->ui_state, window->os_window, &_frame_state.ui_last_frame_us);

      // What the panels show is text as it is - paths, names, "## Heading" -
      // never a box's key: the UI would show only what is before a ##.
      UI_FlagsAdd(UI_BoxFlag_DisableIDString) {
         if (app_state->open.show) {
            Open_Build(app_state, window_dim);
         }
         // Asked after: a deck opened from the open screen is up already.
         if (app_state->is_editing) {
            EditScreen_Build(app_state, ops, window_dim, !app_state->open.show);
         } else {
            Present_Build(app_state, window_dim);
         }
      }

      UI_EndBuild();
   }

   D_Bucket* bucket = Core_D_BucketMake();
   Core_D_BucketScope(bucket) {
      // The background, which is all there is behind a slide that does not
      // fill the window.
      Core_D_Rect(R2F32P(0, 0, window_dim.x, window_dim.y), R2F32P(0, 0, 1, 1),
                  View_ColorsFromTheme(app_state->deck->theme).background);

      // Over it, all there is: the open screen, and the edit screen or the
      // presentation, the slide among it.
      UIBuild_DrawTree(window->ui_state);
   }
   Core_D_SubmitBucket(window->os_window, window->eqp, bucket);
   Assert(!BUILD_DEBUG || _FR_StateCheckMatches(&check, app_state));

   // The deck's unsaved text, copied to disk for a crash.
   Recovery_FrameStep(app_state);

   FR_WriteLogs(LogScopeEnd(app_state->frame_arena));
}
