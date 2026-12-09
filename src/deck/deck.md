# deck

The slides, in the order they are shown: opened from a folder of images, one image (its folder), or a text file that says what is on each slide. The text format is written out in full at the top of deck.h.

A slide's pictures - images or videos - are loaded the first time they are asked for, and only those of the slides around the one showing are kept.

## State

- A `Deck_Deck` is the caller's: `App_State`'s `deck`.
- `_deck_alias_arena`, `_deck_first_alias`: paths that stand for others for a while - a video on its way into the deck's folder plays from where it was dropped from (copy). For every deck, so a deck read again keeps them.

## Functions

- Opening: `Deck_OpenPath` (any kind), `Deck_OpenFolder`, `Deck_OpenFile`, `Deck_OpenText` (from the editor's text), `Deck_Close`.
- Reading a deck: `Deck_SlideToShow` (the next slide that is not a board, an @canvas slide: those are not presented), `Deck_StepFrom` (a press on or back, by slide and step), `Deck_ShownNumber` (a slide's number among those shown, and how many there are), `Deck_SlideFromTextPos`, `Deck_SlideHasText`, `Deck_CopySlide` (a copy to draw with a view's values put on it - a drag's place, a block's scroll - so the deck itself is never changed for drawing), `Deck_PlaceName`, `Deck_ThemeName`, `Deck_LayoutName`, `Deck_NamedColorFromIdx`, `Deck_ColorFromString`.
- Pictures: `Deck_LoadSlide`, `Deck_LoadSlideOnly`, `Deck_TakeImages` (a deck read again keeps what the old one loaded), `Deck_ReopenPicture`, `Deck_PictureNamesFromFolder`, `Deck_SetPathAlias`, `Deck_ClearPathAlias`.
- Videos: `Deck_VideoFromSlide`, `Deck_VideosFromSlide`, `Deck_SlideHasVideo`, `Deck_SlideVideosAreOpen`, `Deck_UpdateVideos`. A sound file's line, `![](song.mp3)`, is a picture whose video has no picture: `Deck_Picture`'s `is_sound`, set from the file's name when the text is read, and a video of the slide's in all of these.
- File names: `Deck_NameIsTextDeck`, `Deck_SortNames`.

## Used by

- frame.c: opens, reads again and closes decks, and loads the slide showing.
- main.c: an empty deck under the open screen, the first time.
- view: draws a slide from its fields.
- edit_screen, place, text_style, caret: the slide the cursor is on, and where in the text its pieces are.
- app.c, present, presenter: `Deck_SlideToShow`, to pass over boards when presenting, and `Deck_StepFrom` and `step_count`, for the steps.
- slide_video, presenter: a slide's videos, and the presenter's next slide.
- file_copy: path aliases while a video is copied.
- open: which files are text decks, and their order.

## Numbered bullets

- `1. point` (the format at the top of deck.h): a bullet with a number in place of its dot, nested as a bullet is. A `Deck_ItemKind_Bullet` with `is_numbered` and its `number`, counted as the text is read: a run of them at one level counts on from its first one's number, whatever the others are typed as. Deeper bullets between do not end a run; a dot bullet at that level, any other line, or another block does. Everything else about a bullet - @step bullets, animations, the look - is the same for one.

## Opacity

- `@opacity 50`, `@opacity title 50`, `@opacity picture 50` (the format at the top of deck.h): how much of a block, the title or a picture (a video, a shape) shows, 0 to 100. Read into `Deck_Look`'s `has_opacity`, `opacity` (0 to 1) and `opacity_line` for the title and a block, and the same three fields of `Deck_Picture`. A picture's is for the one whose line is right under it, past its @place line; an @place line right above a picture's looks past an @opacity line between them too. Of a block it is always the whole block's: a line of words has none.

## Background

- `Deck_BackgroundOf`: which picture is the slide's background - with `@layout picture-behind`, its first picture, if that is a picture or a video and not a shape or a sound, with words on the slide or not. Its @place is not used while it is; its @crop, @rotate and @opacity are. A video there plays by the slide's @video line, as any of the slide's videos.

## Crop, rotate and flip

- `@crop picture 0.1 0 0.8 1` and `@rotate picture 90` (the format at the top of deck.h; "picture" may be left out, or be "video"): the part of the file's picture to show, left top width height in parts of the file before it is turned, and quarter turns to the right - 90, 180 or 270, any multiple of 90 read the same way round. Read into `Deck_Picture`'s `has_crop`, `crop`, `crop_line` and `has_turns`, `turns` (0 to 3), `turns_line`. Each is for the picture whose line is right under it, past its other @ lines (@place, @opacity, @crop, @rotate in any order); not right above one, it is for the last picture above it. The first line of each kind counts. A crop is held to at least `DECK_CROP_MIN` of each side. A shape has neither. `Deck_PictureTurns`: the turns a picture is drawn with - its @rotate's for a still picture, 0 for a video or a gif, whose frames are drawn as they come; a still's pixels are turned when it is loaded (image), and loaded again when the line changes. `Deck_TurnedFromFile`, `Deck_FileFromTurned`: a point of a picture, in parts of it, through the turns and back.
- `@flip picture across`, `@flip picture down`, or both words: the picture mirrored left to right, top to bottom, as it is shown - after its @rotate. Read into `has_flip`, `flip_x`, `flip_y`, `flip_line`, found as @rotate's is.

## Steps

- `@step 2`, `@step title 2`, `@step picture 2` (the format at the top of deck.h): presenting, the block, the title or a picture (a video, a shape) comes in on the slide's second press of the next key, not at once. Read into `Deck_Look`'s and `Deck_Picture`'s `has_step`, `step`, `step_line`, found as @opacity's are; 0 is at once, as with no line, and no more than `DECK_STEP_MAX`.
- `@step bullets`, anywhere on the slide: its bullets come in a press at a time, in order. `Deck_Slide`'s `step_bullets`, `step_bullets_line`, and each bullet's `Deck_Item` `step`, from 1. A bullet of a block with a step of its own comes in no sooner than the block.
- `Deck_Slide`'s `step_count`: the latest step of anything on the slide, its animations' too, worked out when the text is read. 0 for a slide that is all there at once, and for a board.
- A piece's `step` is the press it comes in on: the sooner of its @step's and its animations' (below). Its @step line's own number is in the line.

## Animations

- `@animate fly left`, `@animate title fade`, `@animate picture zoom click 2 after slow` (the format at the top of deck.h): presenting, how a block, the title or a picture (a video, a shape) comes in. Whose is found as @opacity's is; then the words in any order: an effect (`Deck_AnimEffect`: fade, fly, zoom, wipe), a side for fly and wipe (`Deck_Side`: left, right, top, bottom; up and down too; bottom for fly and left for wipe with none), `click N` (the press it plays on; without it, with the piece's @step, or with the slide), `after` (waits for all the animations before it on the same press to end; else plays with the one before it), `order N` (where it plays among its press's: those with one first, by it, then the rest as their lines are; the edit screen writes it on all of a press's, and only when their lines' order is not the order wanted), and a speed (`Deck_AnimSpeed`: slow, fast). Words not known are passed over.
- Every line counts: `Deck_Slide`'s `anims`, `anim_count` (up to `DECK_MAX_ANIMS`), in the order they play: by `step`, then `order`, then line. Each `Deck_Anim` has whose it is (`kind`, `idx`), its words, `step` (the press it plays on, worked out when the text is read) and `line`.
- `Deck_AnimWords`: the words of a line for an animation, as edit_screen writes them; `Deck_AnimEffectName`, `Deck_SideName`, `Deck_AnimSpeedName`.
- `Deck_StepFrom`: where one press on or back goes from a slide and a step - the slide's next or last step, else the next slide shown at its start, or the one before with all its steps.

## Shapes

- `@shape rect red` and the like (the format at the top of deck.h): a picture with no file, `Deck_Picture`'s `is_shape` and the `shape_` fields, so that it is placed, picked, moved, copied, deleted and stacked as a picture is. Nothing is loaded for it. `Deck_ShapeName`, `Deck_ShapeWayName`, `Deck_ShapeWayStep`: the words of the line. `Deck_PictureLineAt`: whether a line is a picture's, `![...](...)` or `@shape`, for the @place line above it.

## Words with a look of their own

- `{red:words}`, `{1.5:words}`, `{red 1.5:words}` inside a paragraph or a bullet: a colour and a size for those words alone. `Deck_SpanOpenAt` reads the opening mark; view draws it, look writes it.

## Links

- `[words](address)` inside a paragraph, a bullet, a heading or a title: words that open a web address or a file when clicked. `Deck_LinkOpenAt` reads one from its `[`: where its words end and its address. Nothing of it is kept on the deck: view finds it in the words as it draws them, and app.c's `App_OpenLink` opens the address.
