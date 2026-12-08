# copy

Files copied into the deck's folder in the background. A video dropped on the edit screen goes in the deck's folder, and can be very large, so it is not waited for: the slide names the file at once, plays it from where it was dropped from until the copy is whole, and is moved over to the copy when the video is not playing. The steps are at the top of copy.c.

## State

`App_State`'s `copy`, a `Copy_State`:

- `first`: the copies under way, a `Copy_Job` each (its fields are copy.c's), each with a thread.
- `quit_warned`: closing while one is under way has been warned about once.

## Functions

- `Copy_Start`: starts copying a file into the deck's folder.
- `Copy_IsCopyingTo`, `Copy_IsBusy`.
- `Copy_Update`: once a frame, from `_FR_UpdateAppState`, moves slides over to copies that are whole, and says what failed.
- `Copy_CancelAll`: at the end of the run.

## Used by

- edit: a dropped video.
- frame.c: the update, and the warning when closing.
- main.c: cancels what is left when the program ends.
