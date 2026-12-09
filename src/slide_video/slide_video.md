# slide_video

A slide's video: when it plays, and its strip of controls - play and pause, the bar, the time and the sound. Presenting, a slide's videos start when it comes up and stop when it goes; editing, they wait until played by hand. Its keys (K, J, L, M) and how a slide's @video line changes this are at the top of slide_video.c. It knows nothing of decoding: it uses the video layer's header only. A sound file on a slide (`![](song.mp3)`) is one of the slide's videos here in every way: it starts and stops with the slide, together with the slide's videos, by the same keys and @video words, and has the same strip.

Its files: slide_video.c (when a slide's videos play, the state ops, the keys, the update) and slide_video_view.c, which slide_video.c includes at its end (a video's strip of controls, built in the UI layer).

## State

- `App_State`'s `slide_video`, a `SlideVideo_State`: `auto_slide`, the slide whose video was started because the presentation came to it, and `auto_step`, the step it was at, for videos that come in with a step (deck's @step). Written by `SlideVideo_Update`.
- Whether a video plays and where it is are the video's own (src\video), changed by the ops below.
- When one of the video's keys was last pressed, for how long the strip shows, is the presentation's own (present).

## Functions and ops

- `SlideVideo_BuildStripHits`, `SlideVideo_BuildStripLook`: the strip as UI boxes - the ones clicked, which push ops, and the ones drawn.
- `SlideVideo_SlideIsPlaying`: whether any of a slide's videos is playing.
- `SlideVideo_Keys`: the video's keys while presenting. Pushes ops.
- `SlideVideo_Update`: once a frame, from `_FR_UpdateAppState`, starts and stops videos as slides come and go. A video with an @step starts from its beginning when its step comes in, and stops and goes back to its start when the step is taken away; until then it waits at its start. K plays the slide's videos all together, those not in yet too.
- Ops: `SlideVideo_ToggleSlide` and `SlideVideo_StepSlide` (a slide's videos together), `SlideVideo_TogglePicture` and `SlideVideo_SeekPicture` (one video, by its slide and which picture it is), `SlideVideo_ToggleMuted`.
- `SVID_STRIP_SECONDS`: how long the presentation shows the strip after a key.

## Used by

- frame.c: the update.
- present: the keys, and the strip over the presentation.
- edit_screen: the strip of a video in the preview, which takes clicks.
- presenter: its play and pause button.
