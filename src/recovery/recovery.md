# recovery

Keeps the deck's unsaved text on disk so a crash does not lose it, and puts it back at the next start, as the editor project's recovery layer does for its documents. While the text has unsaved changes, a copy of it is in `local\recovery` beside the program (`bin\local\recovery`), written about a second after the typing stops. The copy is deleted when the text is saved, undone back to what is saved, or another deck is opened, and when the program quits: closing with unsaved text, twice, is the choice not to keep it. So a copy that is still there at the next start is text a crash would have lost: it goes back into its deck as unsaved text, one undo step away from what the file holds, with a notice saying so. The deck's own file is never written by this layer.

A copy is a few lines about the deck, then its text as the editor holds it. The format, and what a copy's name says, are at the top of recovery.c. In short: `<pid>.txt` is slideshow `<pid>`'s copy; `<pid>_restoring_<name>.txt` is a left-over copy that slideshow `<pid>` claimed at startup and is putting back; `not_restored_<name>.txt` was not put back and never will be, and is kept for reading by hand.

## State

All in recovery.c, private to it, written with no op:

- `_recovery` (`_Recovery_State`): `copy_path` and `copy_edit_count` (where the copy is, empty for none, and the editor's edit count in it), `is_restoring` (the copy is the one the deck was restored from, still under that name), while the text is ahead of the copy `is_behind`, `behind_since_us`, `seen_edit_count` and `last_change_us`, and `write_failed` (the last write failed, so the log is told once and not every second).
- `_RECOVERY_STILL_US`: how long the text must stay as it is before the copy is written (1 second). `_RECOVERY_MAX_WAIT_US`: the longest a copy may be behind while the typing never stops, and how long a restored deck keeps the copy it came from (10 seconds).

## Functions and ops

- `Recovery_RestoreAtStartup`: looks through the folder. A copy whose process ID is a running slideshow's is left alone. Of the rest, an unfinished write (`.tmp`) is deleted, and a copy still named `restoring` is set aside, since the slideshow that claimed it ended too and the text in it may be why. Of the others, the newest is claimed, by renaming it to `<this pid>_restoring_<name>`, and gets a `Recovery_RestoreCopy`; the rest are set aside, since only one deck is open at a time. The work is in `_Recovery_PushRestores`, which is handed the folder so the tests can use their own.
- Op `Recovery_RestoreCopy` (`Recovery_RestoreCopyOpParams`): reads the copy and opens its deck, if that is not the one open. The text goes in as one change with its own undo step, and the cursor goes where it was. If the file was written by something else since, the text still comes back, and the notice says that saving writes over the file. The copy then becomes the deck's (`is_restoring`), and the notice and the log say what came back. A damaged copy, one whose deck cannot be opened, or one for a deck that already has unsaved text is set aside (`_Recovery_SetAside`: renamed to `not_restored_...`, and the log says where it is).
- `Recovery_FrameStep`: once a frame. Deletes the copy when the text has no unsaved changes, or no text deck is open. Otherwise writes the copy once the wait is over. A restored deck waits `_RECOVERY_MAX_WAIT_US` whatever its text does, and its first write deletes the copy it came from; a slideshow that ends before that leaves the copy named `restoring`. A copy is written beside itself and swapped in, as a save is, so a crash part way leaves the copy from before. The work is in `_Recovery_Update`, which is handed the editor, the folder and the time so the tests can use their own.
- `Recovery_Shutdown`: deletes this run's copy. Only a quit gets here.

## Used by

- main.c: `Recovery_RestoreAtStartup` after the last deck is opened, `Recovery_Shutdown` when the program quits.
- frame.c: `Recovery_FrameStep` at the end of each frame.
- test\recovery\recovery_tests.c: runs `_Recovery_Update` and `_Recovery_PushRestores` in folders under `bin\tests_tmp`.
