#pragma once

////////////////////////////////
//~ bgz: log_file
//
// Where what is logged goes: the log's file in the program's local folder,
// local\logs\slideshow_log.txt (the run before's kept beside it as
// slideshow_log_previous.txt), and the console, for a run started from one.

// The file for this run, started and ended (main.c).
void LogFile_Open(void);
void LogFile_Close(void);

// What a log scope gathered, to the file and the console: what went wrong
// marked !!!, warnings ???, the rest >>>.
void LogFile_Write(LogScopeResult logs);

// F9: the op history, to the file and the console, its columns kept.
void LogFile_WriteOpHistory(void);

// text to the console as it is, if the run has one (log_file_win32.c).
void LogFile_WriteConsole(String8 text);
