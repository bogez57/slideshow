# ui_build

What the screens build their UI boxes with, beyond the UI library (src\ui, kept as the editor has it): a window's UI build begun with its events and the slideshow's theme, its tree drawn, boxes at a place of their own in window pixels, words and tips, and the sizes of what is not a slide.

## State

- `_uibuild_has_clip`, `_uibuild_clip`: while a clip is begun, what boxes built here are kept inside.

## Functions

- `UIBuild_Begin`: selects a window's `UI_State` and begins its build with that window's events, the theme table (the editor's palette and the slideshow's tags), the icons, the fonts and the animation rates. `UIBuild_DrawTree`: draws a laid-out tree into the open draw bucket.
- `UIBuild_RectBox`: a box at a rect in window pixels, its signal from this frame's place. `UIBuild_Edge`: an outline around a rect. `UIBuild_BeginClip`, `UIBuild_EndClip`: boxes kept inside a rect (a board's pieces).
- `UIBuild_Words`: a line of words where the hand-drawn text would put it. `UIBuild_Tip`: a link's address in a small panel.
- `UIBuild_Scale`, `UIBuild_FontSize`, `UIBUILD_SCROLL_PER_NOTCH`: sizes, and the wheel's notch.

## Used by

- frame.c: the main window's build, and its draw.
- presenter: its window's build and draw.
- edit_screen, open, caret, place, complete, slide_video: their boxes.
