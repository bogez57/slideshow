# log_file

Where what is logged goes. What a frame logs (`LogInfoF`, `LogUserErrorF`) is gathered by bgz's log in a scope, and written here at the frame's end: to `local\logs\slideshow_log.txt` beside the program, the last run's kept as `slideshow_log_previous.txt`, and to the console for a run started from one. log_file_win32.c is the console on Windows, the one file to change for another OS.

## State

- `_log_file`: the file for this run, and how much has been written to it.

## Functions

- `LogFile_Open`, `LogFile_Close`: at the start and end of the run.
- `LogFile_Write`: a log scope's lines, each marked with its kind (`!!!`, `???`, `>>>`).
- `LogFile_WriteOpHistory`: F9's op history, as it is.
- `LogFile_WriteConsole`: text to the console.

## Used by

- main.c: opens and closes the file, and writes what was logged before the first frame.
- frame.c: writes each frame's log, and F9's op history.
- the tests: their results, to the console.
