# text_style

The edit screen: the size, the colour and the side of a slide's words - the title's, or a block of the body's, whichever the cursor is in. Ctrl+] and Ctrl+[ make them larger and smaller (Ctrl with + and - too, for a touchpad, except on a board, where they zoom), Ctrl+Shift+L, E and R put them against the left, in the middle and against the right; the Format panel's @size, @color and @align lines have the rest to click. What comes of it is an `@size`, `@color` or `@align` line in the deck's text. With words selected inside one line of a block, a size and a colour are of those words alone, as marks around them: `{red 1.5:these words}`. Selected across lines, or a whole line, they are of the lines the selection is in, each its own: `@size line 1.5` above each. Which side is always a line's. The keys are at the top of text_style.c.

## State

- None of its own: what it does is in the deck's text.

## Functions

- `TextStyle_Input`: the keys. Pushes `TextStyle_StepSize` and `TextStyle_SetAlign`. Ctrl and the wheel over a piece of the preview push it too (place), for that piece - or for every piece picked whole, over one of them - as one step to undo.
- Ops: `TextStyle_StepSize`, `TextStyle_SetColor`, `TextStyle_SetAlign`: larger, smaller or usual; a colour with a name or the theme's; a side or the layout's. Each writes or takes out a line of the text - the piece's the cursor is in, the lines' selected, or with `has_piece` a piece's of the preview and all picked with it.
- `TextStyle_Describe`, `TextStyle_DescribeAlign`, `TextStyle_ColorIsNow`, `TextStyle_AlignIsNow`, `TextStyle_SizeIsUsual`: what the piece, or the first of the lines selected, has now, for the Format panel and the right-click menu.
- `TextStyle_Target`: the piece the cursor is in.
- `TextStyle_Of`: how a slide's piece's words look.

## Used by

- edit_screen: its keys, the Format panel's size, colour and align rows, and the right-click menu's.
- caret: the piece the cursor is in, and its words' look, for the caret.
