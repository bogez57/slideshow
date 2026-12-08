#pragma once

////////////////////////////////
//~ bgz: present
//
// The presentation: the deck shown slide by slide, fading from one to the
// next, a step at a time, with what is over it - a notice, the list of
// keys, the notes, the slide's number, the play bar, a video's strip. Its
// keys are at the top of present.c.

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
