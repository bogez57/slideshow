# ui_build

What the screens build their UI boxes with, beyond the UI library (src\ui, kept as the editor has it): a window's UI build begun with its events and the slideshow's theme, its tree drawn, boxes at a place of their own in window pixels, words and tips, and the sizes of what is not a slide.

## State

- `_uibuild_has_clip`, `_uibuild_clip`: while a clip is begun, what boxes built here are kept inside.

## Functions

- `UIBuild_Begin`: selects a window's `UI_State` and begins its build with that window's events, the theme table (the editor's palette and the slideshow's tags), the icons, the fonts and the animation rates. `UIBuild_DrawTree`: draws a laid-out tree into the open draw bucket.
- `UIBuild_RectBox`: a box at a rect in window pixels, its signal from this frame's place. `UIBuild_Edge`: an outline around a rect. `UIBuild_BeginClip`, `UIBuild_EndClip`: boxes kept inside a rect (a board's pieces).
- `UIBuild_Words`: a line of words where the hand-drawn text would put it. `UIBuild_Tip`: a link's address in a small panel.
- `UIBuild_Scale`, `UIBuild_FontSize`, `UIBUILD_SCROLL_PER_NOTCH`: sizes, and the wheel's notch.
- `UIBuild_Icon`, `UIBuild_IconText`: only because the UI library's icon kinds (`UI_IconKind`) have none for the menus' actions, until J decides whether they go into the library; where a `UI_IconKind` fits (the open screen's folders and files), that is used. The slideshow's icons by what they are for, and each one's letter in the icon font (`UI_IconFont()`, app state's `ui_icon_font`), from the table `_uibuild_icon_texts`. Every icon has one in Lucide; one left empty would be drawn as nothing, with its room kept. The menus draw them at 0.85 of the words' size, since Lucide's fill the whole height of a line.

## Changing the icon font

The font is Lucide, `data\fonts\lucide.ttf` (ISC licence, `data\fonts\lucide_LICENSE.txt`, which ships with it), loaded in main.c (`ui_icon_font`). Its icons are characters from U+E000 up, written in the tables as UTF-8 (`"\xEE\x82\x9E"` is U+E09E, copy); the font has each icon's name inside it. `data\fonts\Icons.ttf`, raddebugger's, is no longer loaded. For another one: put it in `data\fonts`, change the path in main.c, and give each `UIBuild_Icon` its character in the new font in `_uibuild_icon_texts` (ui_build.c) - an icon still empty there gets one just by filling it in. src\ui's own icons (arrows, checks, folders) take their letters from the map in `UIBuild_Begin`, which needs the same. Nothing where the icons are used changes.

## Used by

- frame.c: the main window's build, and its draw.
- presenter: its window's build and draw.
- edit_screen, open, caret, place, complete, slide_video: their boxes.
