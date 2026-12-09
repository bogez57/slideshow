# present

The presentation: the deck shown slide by slide, a step at a time, with what is over it (the video's strip of controls, the notice, the panel). present.c is what it keeps from frame to frame and its keys and clicks; present_view.c, which present.c includes at its end, is its UI build and drawing, with the slide's animations and the fade between slides.

## State

In `App_State`'s `present`, a `Present_State`, changed by app_state.c's ops, and by opening a deck and making it again from the text:

- `show_info`, `show_notes`, `show_help`: the slide's number, its notes, the list of keys, over the slide.
- `fade_active`, `fade_from_idx`, `fade_from_step`: the fade of the last change of slide, and the slide and step it is from.
- `playing`, `play_from_us`: the deck moving on by itself, and when the slide showing began its turn.

- `_present_view`: what matters for a few frames and is lost with nothing: the wheel's left-over, when a video key was last pressed, the fade of the last change of slide, the links of the slide showing and its animations. Written by this layer only, with no state op. Everything else it shows is app state.

## Functions

- `Present_Input`: the presentation's keys, wheel and clicks, as state ops.
- `Present_LetGoOfWheel`: forgets the wheel's left-over, for a frame the presentation gets no input.
- `Present_Build`: the presentation's UI build for the frame.
- `Present_IsFading`: whether the slide is still fading in.
- `Present_DeckOpened`: forgets what belonged to the deck before.

## Used by

- frame.c: the input, the build, and a deck opened.
- app_state.c: whether a fade is still going.
