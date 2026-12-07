# view

Draws one slide into a rect: lays out its title, body and pictures on a page of `VIEW_PAGE_W` by `VIEW_PAGE_H` units, scaled to fit, and issues the draw calls. How a slide is laid out is at the top of view.h.

## State

- None. A slide is laid out again every time it is drawn.

## Functions

- `View_DrawSlide`: lays out and draws a slide. Given a `View_HitList`, it also says where each piece went (`View_Hit`, `View_Box`) and where its letters are (`View_Run`), for clicks and the caret.
- `View_DrawSlideOn`: the same with the page anywhere, any size, and a rect that is only what is drawn in: for a board (an @canvas slide), whose blocks are as tall as their words and whose pieces can be off the page. The edit screen's.
- `View_ColorsFromTheme`: a theme's colours.
- `View_ScaleFromDim`, `View_PageRectFromRect`: where the page goes in a rect, and how large.
- `View_DrawImageFit`: a picture as large as fits, its shape kept.
- A shape (an `@shape` line, deck.h) is drawn by `_View_DrawShape` where its place is, or in the middle of the page with none: a rect, an oval (a rect with round ends: a circle in a square place), filled or an outline, or a line or an arrow from one side or corner of its place to the other, as round dots close together. It takes no room from the words or the other pictures, and is in the stack below as a picture is.
- `VIEW_MARGIN_X`, `VIEW_MARGIN_TOP`, `VIEW_MARGIN_BOTTOM`: the page's margins.

## Used by

- frame.c: the presentation.
- edit: the preview, and the small slides.
- presenter: the slide showing and the next one.
- place, caret, look: the boxes and runs of the preview's slide; place lines pieces up with the margins.

## Words with a look of their own

- `_View_PiecesFromText` reads `{red 1.5:words}` (deck's `Deck_SpanOpenAt`) beside bold and code: the pieces inside have a colour and a scale, and `_View_RichLines` makes a line as tall as its largest words.

## What is over what

- `View_DrawSlideOn` draws the slide's pictures and blocks as one stack, in the order of their lines in the text (the earlier line of the next picture and the next block each time), then the title. The picture-behind layout's picture is first of all. Hits and boxes are pushed in that order, so the last is the one on top: place builds what is clicked from them, top first.
