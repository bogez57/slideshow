# state_ops

State ops: the one way app state is changed. A layer pushes an op onto a queue during the frame, and `_FR_UpdateAppState` (frame.c) runs the queue in order, which is where `App_State` is written. It is the editor project's state ops (src\editor\state_ops there) without the metaprogram: each op is written by hand.

An op is a function `<Name>(App_State*, StateOp_List*, <Name>OpParams*)` with `STATE_OP(<Name>)` under it, or `<Name>(App_State*, StateOp_List*)` with `STATE_OP_NO_PARAMS(<Name>)`. The macro makes its pusher, `StateOp_<Name>(ops)`, which queues the op and returns its params, zeroed, to fill in: `StateOp_App_GoToSlide(ops)->slide_idx = 3;`. Code that is not an op pushes it and never calls it. An op that is running may call another op's function directly when it needs that done before it carries on: a push would only run after it returns.

Every op has its params struct (with any enum its params use) and its pusher declared in its layer's header, so the header lists every way the layer changes app state; the op's function and its `STATE_OP` stay in the `.c`.

The frame runs the queue twice, as the editor's does: at its start, for what the UI build pushed last frame, and after the input, so a key is drawn the frame it is pressed. A click on a UI box is drawn the frame after.

`_FR_UpdateAppState` is the only function handed an `App_State` it can write: `FrameWork` gives everything else a `const App_State*`, so a write outside an op does not compile. After the ops it also does what follows from them: makes the deck again from the text if that changed (`FR_SyncDeck`), finds the slide the cursor is on while editing, and once a frame runs what goes on by itself (`FileCopy_Update`, `SlideVideo_Update`) and scrolls the text to the cursor (`EditScreen_ScrollText`).

What is not app state is written with no op, by its own layer: frame.c's `_frame_state` (the frame's number, the font cache's window size, when the file was last looked at, the log's file), present's `_present_view` (the fade's clock, the wheel's left-over, the links of the slide showing, its animations), and a layer's view - `g_edit_screen_view` (the preview as laid out, the panel's lists), `g_caret_view` (scrolls, a scroll bar held), `g_place_view` (a drag), open.c's `_open_view` (its rows) - as the editor project's frame state and views are. A view's value that a slide is drawn with is put on a copy of the slide made to draw it, never on the deck's (`Caret_BeforeDraw`, `Place_PutDrag`).

Where the ops are, each layer's `.md` naming its own: app.c (the notice, quitting, the overlays, fullscreen, the presenter's window, playing, opening a deck, going to a slide, opening a link outside the program), open, presenter, slide_video, vim (every key in the text: typing, taking out, moving the cursor, undo, vim's commands), edit_screen (the edit screen's panels and the mouse in the text), caret, place, text_style and recovery (putting unsaved text back after a crash).

A function that changes the text or app state and is not an op is an op's helper, called from ops only: `Caret_Click`, `EditScreen_PutLineFor`, `EditScreen_TakeOutLine`, `FileCopy_Start`, the editor layer's `Editor_` functions. Opening a deck and making it again from the text (`FR_OpenPath`, `FR_SyncDeck`) are called from ops, from `_FR_UpdateAppState`, and by main.c before the first frame, and from nothing else: not from another of the helpers or the `state_writers` below. The const pointer does not reach through `editor` and `deck`, so two checks stand in for the compiler there:

- The build (build.bat, "checks") fails if a function of the program's own is given a writable `App_State*` and is not an op, a layer's private helper (starting with `_`), or one of the few on its `state_writers` list - and if anything casts to a writable `App_State*`. A new one of those is added to the list on purpose, or made an op.
- The debug build checks every frame that the app state, the deck and its slides, and the editor are as the update left them when it runs again, and at the frame's end (`_FR_StateCheck`, frame.c), and stops in the debugger if not. Not the pictures: loading them as they are shown is no change.

Windows are not app state: main.c keeps the main window (the OS window, its renderer handle, its UI state), the presenter's and the frame's events, and hands them to `FrameWork`. App state says whether there should be a presenter's window (`presenter.open`) and whether the main window is fullscreen (`fullscreen`), set by ops, and main.c's loop opens and closes the actual window and sets fullscreen to match - maximized, since bgz has no fullscreen - between frames, as the editor project's main.c does with its windows. Not ops: main.c makes the `App_State` at the start, and a slide's pictures are loaded when it is first drawn (`Deck_LoadSlide`).

The op history: every op that has run is kept, with the frame it ran in, its number, when it began and how long it took, and whether another op pushed it. F9, on any screen, writes it to the log's file and the console, a line for each frame and a row for each op, oldest first (frame.c). It is the ops themselves, left on the queue's arena after they run, so it is kept until that arena has grown past its reserve (8 MB) and then dropped all at once; the numbers go on counting, and the print says how many were dropped.

## State

- The queue, a `StateOp_List`: made in `_EntryPoint` (main.c), and `App_State`'s `op_list` points at it. Its arena holds the ops and their params, until they have run and long after, as the history.
- The history, state_ops.c's own: its first and last op, how many it has, and how many ops have run in all. Written by `StateOp_ProcessList` only, beside `App_State` and not in it.

## Functions

- `StateOp_Init`: zeroes a `StateOp_List` and gives it its arena.
- `StateOp_PushRaw`: queues a function with zeroed params of a size, marked as pushed by an op if one is running. The pushers `STATE_OP` makes call it.
- `StateOp_ProcessList`: runs the queue in push order, including ops pushed while it runs, stamps each with the frame (frame.c counts them) and its timing and adds it to the history, then empties the queue - and the arena and history, once the arena is past its reserve.
- `StateOp_HistoryText`: the history as text, the newest so many or all of it.
- `STATE_OP`, `STATE_OP_NO_PARAMS`: under an op's function, make its pusher.
- `PRIVATE`: `static`, for a layer's own functions and variables, which start with `_`.

## Used by

- main.c: `StateOp_Init` at startup.
- frame.c: `_FR_UpdateAppState` calls `StateOp_ProcessList` with the frame's number; F9 prints `StateOp_HistoryText`.
- app.c: its ops. Every layer that shows a notice, quits or asks for fullscreen pushes them.
