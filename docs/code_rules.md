# Rules of the code

The rules everyone who changes the slideshow's code follows. What each layer
is for is in the `.md` beside its code (`src/deck/deck.md`, ...).

- Plain code a person can hold in their head. A slightly long function is
  better than five small ones to chase: nothing is pulled into a helper or an
  abstraction until there is a real need. A change touches only the files it
  has to.
- A layer is a folder in `src/`: its `.h`, `.c` and `.md`. A layer that
  builds UI also has a `_view.c`, however short, as the editor's layers do:
  its UI building and drawing, which reads state and pushes ops, included at
  the end of its `.c` and never by `main.c`. Its input (keys, the wheel)
  stays in the `.c`. A layer that is drawing through and through (`view`,
  `text`, `ui_build`) is not split. A layer is not split into more files
  unless it clearly earns it; a file per OS or per outside library is the
  usual case.
  `main.c` includes every layer's `.c` into one unit (a unity build). The
  header is the whole
  of what the rest of the program may use; everything else in the layer is
  `PRIVATE` (`#define PRIVATE static`) with a leading `_`:
  `PRIVATE void _EditScreen_LayoutPreview(...)`. A layer is something you could
  split, rearrange or delete without touching anything outside it.
- `frame.c` is the catch-all for small one-off things and for what is
  passing rather than kept: the frame's own work, the log. Something can
  start there, and moves out to a layer of its own once it is a decent amount
  of code, or into app state when it is kept from frame to frame or run to
  run.
- State lives in one place, `App_State` (`app.h`), and changes in one
  place: a state op, run by the frame (`state_ops/state_ops.md`). A layer
  that wants a change pushes an op (`StateOp_<Name>(ops)`); every op is
  declared in its layer's header. Everything else is given a
  `const App_State*` and only reads. A layer's own screen state (the edit
  screen's `g_edit_screen_view`) is that layer's, not app state.
- Reading and writing are kept apart. Code that builds or draws the screen
  reads state and pushes ops; it never changes state itself. Slow work
  happens on a copy and hands back a result: no locks, no shared mutable
  data.
- Dependencies run one way: bgz, then the layers, lower ones knowing nothing
  of those above. `src/bgz` is bgz, kept as its own project: never edited
  from here. `src/ui` is the editor project's UI layer: kept as the editor
  has it. An outside library is wrapped once, in one place (FFmpeg in
  `video/video_ffmpeg.c`), and only the wrapper is called. The program calls
  no C library function itself: bgz has what it needs. Platform differences
  are files of their own per OS (`audio/audio_wasapi.c`), never `#if
  OS_WINDOWS` inside a function.
- All UI is built with the UI library, `src/ui` (its boxes, widgets,
  layout, fonts, icon font and icon kinds, theme colours), and `ui_build`
  only for what goes with it (a window's build begun, boxes at a place in
  window pixels). Nothing is drawn or kept beside the library that it
  already offers. When the library does not offer something a change
  needs, J is told first; then it is written as a new widget in
  `src/ui/ui_basic_widgets` (`.h` and `.c`), built on ui_core (its boxes,
  signals, drag, hot and active animation, theme colours), in the editor
  project's copy first and the same code in the slideshow's - not in a
  layer's `_view.c` or in `ui_build`. `UI_Slider` is the first.
- The build enforces a rule once it is settled: a hard failure is better
  than a silent mistake.
- Names say whose a thing is and what it is: `Deck_` for the deck layer's,
  a leading `_` for a private one, `<Op>OpParams` for an op's params, `g_`
  for a global other layers use. Things are found by their names, not
  listed by hand somewhere.
- Simple over clever: plain structs, fixed-size types (`U32`, `F32`), memory
  in arenas with clear lifetimes. A struct is not hidden behind a handle
  unless the part will really be swapped out. Bad input is clamped or gives
  back a failure value, and the caller decides what to do.
- Comments say why, only where the code can't, and never narrate a change:
  that is the commit message's. A layer's `.md` says what is true now, about
  a screen, and is changed in the same commit as its code.
- Tests are small and plain: data in, data out, a minimal harness, no
  framework, in `test/`, which mirrors `src/` (`test/deck/deck_tests.c`).
  `build tests` builds `bin\slideshow_tests.exe` and runs it. What needs the
  real program running is checked by using it.
- Bigger features are talked through and planned first, then land as small,
  clearly explained steps, each built and checked before the next.
- Hand-written sources, docs and `.bat` files have CRLF line endings.
- What the program writes as it runs - profile captures, test decks - goes
  in `local/`, which git ignores.
