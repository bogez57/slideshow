# presenter

The presenter's window: a second window for whoever presents, with the slide showing, the next one, the notes, a clock and every slide small, while the main window shows only the slide. V, while presenting, opens and closes it. Its keys are handed to the main window; its mouse is its own. Its picture is at the top of presenter.c.

Its files: presenter.c (opening and closing the window, its events, the clock's ops) and presenter_view.c, which presenter.c includes at its end (the window's UI: the slides, the buttons, the notes and the clock).

## State

In `App_State`'s `presenter`, a `Presenter_State`, changed by ops only:

- `open`: there should be the window. Set by app_state.c's `App_TogglePresenter` (V) and `App_ClosePresenter` (the window's own close, and the edit screen coming back).
- `started_us`, `paused_us`: its clock, from 00:00 when the window opens, changed by the ops below.

Not app state: the window itself, a `Presenter_Window` (presenter.h) of main.c's - the OS window, its renderer handle and its own `UI_State` - which main.c opens and closes to match `presenter.open`, between frames. presenter.c's own `_presenter_ui_last_frame_us`: when its UI was last built, for its animations. `_presenter_links`, `_presenter_link_count`, `_presenter_links_slide_idx`: the links of the slide showing as it was last drawn there (view's `View_Link`), which the next build puts clickable boxes over.

## Functions and ops

- `Presenter_OpenWindow`, `Presenter_CloseWindow`: open the window and show it drawn, and close it. Between frames only, from main.c's loop: not ops.
- `Presenter_Input`: takes the window's events off the frame's, given the frame's event list by the frame, the one place that can change it.
- `Presenter_Draw`: builds and draws the window, in its own frame after the main window's. The slide showing is drawn with the steps that are in (`step_idx`, deck's @step), and the count under Next says how many: "Slide 3 of 12, step 2 of 5". Its animations (deck's @animate) are not played there: each piece is drawn as they leave it. "Next" is what the next press shows - the same slide with one more step ("Next step"), or the next slide at its start - and Next and Previous go a press on or back (deck's `Deck_StepFrom`). The row along the bottom shows every slide whole. Its clicks push ops, run at the start of the next frame: `App_GoToSlide` for a slide and a step, `App_OpenLink` for a link on the slide showing (the mouse on one shows its address under it), slide_video's `SlideVideo_ToggleSlide` for the video's button, and its own for the clock.
- Ops: `Presenter_ToggleClock`, `Presenter_ResetClock`.

## Used by

- main.c: keeps the window, opens and closes it to match app state, draws it, and closes it at the end.
- frame.c: its input, handed main.c's window.
