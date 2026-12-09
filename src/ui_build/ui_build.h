#pragma once

////////////////////////////////
//~ bgz: ui_build
//
// What the screens build their UI boxes with, beyond the UI library (src\ui):
// boxes at a place of their own, a window's UI build begun and its tree
// drawn, the sizes of what is not a slide.

//- bgz: sizes of what is not a slide
//
// The screens' sizes are for a window 900 pixels tall, and grow with a taller
// one - a large or dense screen - up to twice, but do not shrink with a
// shorter: how many pixels a unit is.
F32 UIBuild_Scale(Vec2F32 window_dim);

// The UI layer's font size for text px pixels tall, as the hand-drawn text
// of that size (Text_Draw) is drawn: the font cache's points, whole ones.
F32 UIBuild_FontSize(F32 px);

//- bgz: boxes at a place of their own
//
// UIBuild_RectBox: a UI box at rect, in window pixels, under the parent
// pushed - the UI's root, or a box built with UIBuild_RectBox. Its signal is
// from rect, this frame's, and not from where the box was laid out last
// frame. UIBuild_Edge: a box that draws only an outline thick pixels wide,
// around rect exactly, in color.
UI_Box* UIBuild_RectBox(UI_BoxFlags flags, Rng2F32 rect, char* fmt, ...);
UI_Box* UIBuild_Edge(Rng2F32 rect, F32 thick, Vec4F32 color, char* fmt, ...);
// Between the two, the boxes those build are kept inside rect: only what of
// each is in it is built, and nothing of one that is all outside. For the
// pieces of a board (edit_screen\edit_screen.c), which can be anywhere, past the preview.
void UIBuild_BeginClip(Rng2F32 rect);
void UIBuild_EndClip(void);

//- bgz: a window's UI build
//
// Each window has a UI_State of its own: the main window's is
// app_state->ui_state, the presenter's its Presenter_Window's ui_state.
// UIBuild_Begin selects ui_state and begins its build with this frame's
// events of that window - the slideshow's theme, icons and fonts, and
// last_frame_us for its animations - until UI_EndBuild. UIBuild_DrawTree draws
// a state's laid-out tree into the draw bucket that is open.
void UIBuild_Begin(const App_State* app_state, UI_State* ui_state, WM_Window window, U64* last_frame_us);
void UIBuild_DrawTree(UI_State* ui_state);

// A line of words at top_left, as Text_Draw would put it, px tall, in color.
void UIBuild_Words(FNT_Tag font, F32 px, Vec2F32 top_left, Vec4F32 color, String8 words, char* fmt, ...);
// A small panel of words under anchor, or over it where bounds has no room
// under it, kept inside bounds: a link's address where the mouse is on the
// link. Built before what it is over, as boxes built earlier are on top.
// One a frame per UI build.
void UIBuild_Tip(FNT_Tag font, F32 px, F32 ui, Rng2F32 anchor, Rng2F32 bounds, String8 words);

// What the UI's signal counts for a notch of the wheel (UI_SignalFromBox's
// scroll, with the slideshow's UI_AnimationInfo).
#define UIBUILD_SCROLL_PER_NOTCH 4.0f
