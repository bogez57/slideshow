# view

Draws one slide into a rect: lays out its title, body and pictures on a page of `VIEW_PAGE_W` by `VIEW_PAGE_H` units, scaled to fit, and issues the draw calls. How a slide is laid out is at the top of view.h.

## State

- None. A slide is laid out again every time it is drawn.

## Functions

- `View_DrawSlide`: lays out and draws a slide. Given a `View_HitList`, it also says where each piece went (`View_Hit`, `View_Box`) and where its letters are (`View_Run`), for clicks and the caret. Its `step` is how many of the slide's steps (deck's @step) are in: what comes in later keeps its room and is drawn at no alpha, with no hit, run or link for its words. `VIEW_ALL_STEPS` for the whole slide: the edit screen's small slides, the presenter's row.
- `View_DrawSlideOn`: the same with the page anywhere, any size, and a rect that is only what is drawn in: for a board (an @canvas slide), whose blocks are as tall as their words and whose pieces can be off the page. The edit screen's, with all its steps.
- `View_ColorsFromTheme`: a theme's colours.
- `View_ScaleFromDim`, `View_PageRectFromRect`: where the page goes in a rect, and how large.
- `View_DrawImageFit`: a picture as large as fits, its shape kept.
- A shape (an `@shape` line, deck.h) is drawn by `_View_DrawShape` where its place is, or in the middle of the page with none: a rect, an oval (a rect with round ends: a circle in a square place), filled or an outline, or a line or an arrow from one side or corner of its place to the other, as round dots close together. It takes no room from the words or the other pictures, and is in the stack below as a picture is.
- A sound file (deck's `is_sound`) is drawn by `_View_DrawSound` only when there is a hit list - the edit screen's slide - as a box with the file's name at its top, where its place is, or at the page's bottom left with none (several with none, one above another). The edit screen puts the sound's controls along the box's bottom. It takes no room from the words or the pictures. Presenting, in the presenter and on the small slides, nothing of it is drawn.
- A piece's @opacity (deck's `has_opacity`, `opacity`) multiplies the alpha it is drawn with: a picture's, a video's and a shape's in the stack and behind the words, a block's in `_View_Body`, the title's (its bar too) in `_View_Title`. The same everywhere a slide is drawn. Its hits and boxes are as they were, so a piece at 0 can still be clicked on the edit screen.
- A picture's @crop, @rotate and @flip (deck's `crop`, `turns`, `flip_x`, `flip_y`): only the cropped part of the file is drawn, turned then mirrored - a still picture's texture is turned already (image turns its pixels when it is decoded, deck's `Deck_PictureTurns` says by how much, and a video or a gif is not turned), the crop is turned the same way to find its part of the texture, and a mirror is that part drawn with its source rect's sides swapped - and its shape - its fit in its place, the stack's sizes, a picture behind the words - is that of the part, turned. Its hit and its place are that box, so picking and the handles follow it. The same everywhere a slide is drawn; a video's frames and a gif's are cropped and mirrored too, not turned.
- `VIEW_MARGIN_X`, `VIEW_MARGIN_TOP`, `VIEW_MARGIN_BOTTOM`: the page's margins.

## Animations

- `View_DrawSlide` and `View_DrawSlideOn` take a `View_Motions`, or 0 for a slide drawn as it is: of each piece, how its animations (deck's @animate) have it now - a `View_Motion`, from `View_MotionNone`, with each animation `View_MotionAdd`'ed at how far through it is, 0 to 1: fade multiplies its alpha, fly moves it from a page away on its side, zoom grows it from its middle, wipe shows it from a side. `hidden`: not drawn at all, before its first animation. `View_MotionOf` finds a piece's. Who works them out is the caller: frame.c presenting, edit_screen for what its Animations pane plays.
- A moved piece is clipped to the page; its hits and boxes stay where it ends up. Words are zoomed in steps of 1/16, so the font cache holds few sizes.
- `View_AnimRate`: the UI's rate for an animation's value at a speed - about 0.4 s to `VIEW_ANIM_DONE` of the way, 0.8 slow, 0.2 fast, slowing to its end.

## Used by

- present: the presentation.
- edit_screen: the preview, and the small slides.
- presenter: the slide showing and the next one.
- place, caret, text_style: the boxes and runs of the preview's slide; place lines pieces up with the margins.

## Words with a look of their own

- `_View_PiecesFromText` reads `{red 1.5:words}` (deck's `Deck_SpanOpenAt`) beside bold and code: the pieces inside have a colour and a scale, and `_View_RichLines` makes a line as tall as its largest words.
- It reads links too, `[words](address)` (deck's `Deck_LinkOpenAt`): their words are drawn in the theme's accent colour (unless they have a colour of their own) and underlined, the spaces between them too. With a hit list, where they were drawn goes in its `links` (`View_Link`: one per line of a link's words, with a copy of the address), up to `VIEW_MAX_LINKS`; a block's are cut to what of it shows. `View_LinkAt` says which a point is on. A title or a heading with a `[` in it is drawn a piece at a time for them.
- Who opens them: present (a click), presenter (a click on the slide showing), edit_screen (Ctrl+click), each with app_state.c's `App_OpenLink`. The presenter window and the edit screen show a link's address with the mouse on it; presenting on the main window does not, as the audience sees that window.

## What is over what

- `View_DrawSlideOn` draws the slide's pictures and blocks as one stack, in the order of their lines in the text (the earlier line of the next picture and the next block each time), then the title. The picture-behind layout's picture - the slide's background (deck's `Deck_BackgroundOf`) - is first of all: all of the page, filled, under a wash of the theme's background when the slide has words, with no hit or box of its own. With no words it is the slide's whole picture, unwashed. Hits and boxes are pushed in that order, so the last is the one on top: place builds what is clicked from them, top first.
