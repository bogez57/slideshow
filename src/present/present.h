#pragma once

////////////////////////////////
//~ bgz: present
//
// The presentation: the deck shown slide by slide, fading from one to the
// next, a step at a time, with what is over it - a notice, the list of
// keys, the notes, the slide's number, the play bar, a video's strip. Its
// keys are at the top of present.c.

// In App_State. Changed by ops only (app_state.c's), and by opening a deck
// and making it again from the text.
typedef struct Present_State Present_State;
struct Present_State {
   B32 show_info;  // the slide's number and name, in the corner
   B32 show_notes; // the slide's notes and what comes next, along the bottom
   B32 show_help;  // the list of keys

   // A change of slide fades the old one out as the new one comes in. The
   // fade is of the change made at slide_changed_us; how far through it is
   // is the presentation's (Present_IsFading).
   B32 fade_active;
   U64 fade_from_idx;  // the slide that was showing. Past the last: none, fade from the background
   U32 fade_from_step; // how many of its steps were in

   // Playing: the deck moves on by itself, a slide every FR_PLAY_SECONDS,
   // and from the last slide back to the first.
   B32 playing;
   U64 play_from_us; // when the slide showing began its turn
};

// The keys, the clicks and the wheel, while it is the screen that is up.
// Nothing is changed here: each pushes its op.
void Present_Input(const App_State* app_state, StateOp_List* ops);

// A frame it is not up: the wheel's small movements, added up while
// presenting, are let go of.
void Present_LetGoOfWheel(void);

// Its UI build, in FrameWork's: the slide as a box the view draws, and
// what is over it. Boxes that take no clicks: its clicks are read with the
// keys.
void Present_Build(const App_State* app_state, Vec2F32 window_dim);

// Whether the slide showing is still fading in over the one before it.
B32 Present_IsFading(const App_State* app_state);

// A new deck is open: what was kept of the old one's video keys is let go.
// From the op helper that opens a deck.
void Present_DeckOpened(void);
