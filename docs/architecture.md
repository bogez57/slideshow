# Slideshow - architecture

A short map of how the slideshow fits together, for what cuts across layers.
It is current as of 2026-12-09.

- The rules of the code are in `code_rules.md` beside this file. How J works
  is in `CLAUDE.md` at the repo root.
- How one layer works is in its own `<folder>/<folder>.md`. Those are kept
  current with the code; read them rather than this file for detail.

When this file and the code disagree, the code is right: fix this file.

The slideshow is built the way J's editor project is (Theseus,
`software_projects/editor`): the same bgz, the same UI layer, state changed
only by ops, a frame in the same order, layers laid out the same way. When
it is unclear how something should be done here, do it as the editor does.

## The programs

- `bin\slideshow.exe`: the program. A unity build: `src/main.c` includes
  `build_config.h`, bgz, the UI layer, every layer's header, `app.h` and
  `frame.h`, then every layer's `.c`, then `frame.c`.
- `bgz.dll`: bgz, built by `src\bgz\build.bat` from `src/bgz` (raddebugger's
  layers in `rad/`, bgz's own in `bgz/`) and copied into `bin`. It is a copy
  of the editor project's bgz, with the slideshow's own `bgz_inc.h` and build
  script. `src/build_config.h` says what bgz is built into (title, a
  graphical program, the render checks), as the editor's does.
- `bin\slideshow_tests.exe`: the tests, the same `main.c` built with
  `BUILD_TESTS` set, so its entry point is `test/tests.c`'s. `test/` mirrors
  `src/`.

## State and ops

- One `App_State` (`src/app.h`), made in main.c's `_EntryPoint`. It holds
  what is kept: the deck, the editor with the deck's text, the slide and step
  showing, which screen is up, and a struct per layer that keeps something
  (`present`, `edit_screen`, `open`, `vim`, `complete`, `presenter`,
  `slide_video`, `file_copy`). A few things made at the start are in it and
  read only after: the frame arena, the fonts, the log.
- It is changed by state ops only (`src/state_ops/state_ops.md`). A layer
  pushes an op; the frame runs the queue in `_FR_UpdateAppState`, the one
  function handed a writable `App_State`. Everything else gets a
  `const App_State*`. The build's state check and the debug build's
  per-frame check catch what the `const` cannot.
- What only matters for a few frames is not app state, and is written with
  no op by the one that owns it: frame.c's `_frame_state`, a layer's view
  (`g_edit_screen_view`, `g_caret_view`, `g_place_view`, open's and
  present's own).
- The windows are not app state either. main.c keeps the main window
  (`FR_Window`, frame.h: the OS window, its renderer handle, its UI state)
  and the presenter's (`Presenter_Window`) and the frame's events, and hands
  them to `FrameWork`. App state only says what there should be
  (`presenter.open`, `fullscreen`); main.c's loop opens, closes and sizes the
  actual windows to match, between frames, as the editor's main.c does.

## A frame

main.c's loop: wait for vsync, get the events, run a frame, then make the
windows match app state and clear the frame arena. A frame
(`_Main_RunFrame`) is the main window's `FrameWork`, then the presenter's
window drawn (`Presenter_Draw`) if it is open. Windows also runs a frame,
with no events, while the window is being resized (`_Main_RepaintFrame`).

`FrameWork` (frame.c), in the editor's order:

1. `_FR_UpdateAppState`: the ops the UI build pushed last frame.
2. The input of what is up: the presenter's window's keys, then the open
   screen, the edit screen or the presentation. It reads the events and
   pushes ops.
3. `_FR_UpdateAppState` again, so a key is drawn the frame it is pressed.
   After the ops it makes the deck again from the text if that changed, and
   runs what goes on by itself (file copies, a slide's videos).
4. The UI build: the open screen if it is up, then the edit screen or the
   presentation, as UI boxes. Clicks on them push ops for step 1 of the next
   frame.
5. The draw: the background, then the UI tree, into the main window. Last,
   the deck's unsaved text is copied to disk for a crash (`recovery`).

The layers read the frame's events and the main window through frame.h
(`FR_Events`, `FR_MainWindow`). A key or a click that is read is taken off
the list, so what is read first wins: that is why the order in step 2
matters.

## The screens

Two screens, one up at a time (`is_editing`), and the open screen over
either:

- The presentation (`present`): the slide showing, a step at a time, the
  fade between slides, and what is over it (the notice, the keys, the notes,
  a video's strip of controls).
- The edit screen (`edit_screen`), for a deck that is a text file: the text
  on the left, in the `editor` layer, with `vim`'s keys and `complete`'s list,
  and a preview of the slide the cursor is on. The preview is typed into
  (`caret`), its pieces moved and sized (`place`), its words styled
  (`text_style`). Every change the screen makes is a change to the text,
  and the deck is made again from it.
- The open screen (`open`): over whichever is up, to pick a deck.
- The presenter's window (`presenter`): a second window while presenting.

## Layers

A layer is a folder in `src/`: `<layer>.h`, `<layer>.c`, `<layer>.md`, and a
`<layer>_view.c` if it builds UI (its building and drawing, included at the
end of its `.c`; its input stays in the `.c`). The rest of the rules are in
`code_rules.md`. From the bottom up:

- Files and drawing: `image`, `audio`, `video` (FFmpeg behind
  `video_ffmpeg.c`), `text`, `ui_build` (on the editor's `src/ui`),
  `state_ops`. Every screen's UI is built with `src/ui`, the UI library;
  what it does not offer is J's call first (`code_rules.md`).
- The deck: `deck` (the slides, from a folder or from text), `view` (draws a
  slide), `editor` (a plain text editor for the deck's text).
- The screens and what they are made of: `caret`, `complete`, `file_copy`,
  `edit_screen`, `text_style`, `open`, `place`, `present`, `presenter`,
  `slide_video`, `vim`.
- `recovery`: the deck's unsaved text kept on disk, and put back after a
  crash.
- `app.c` (app state's own ops: the notice, quitting, the overlays,
  fullscreen, playing, opening a deck, going to a slide) and `frame.c` (the
  frame's work and the catch-all for small, passing things: the log, opening
  a path, making the deck again from the text).
