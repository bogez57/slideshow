////////////////////////////////
//~ bgz: the log's file and the console

// The console, for a run started from one: the one file to change for
// another OS.
#include "log_file_win32.c"

// The log's file for this run, and how much has been written to it.
typedef struct _LogFile_State _LogFile_State;
struct _LogFile_State {
   File file;
   U64  off;
};
PRIVATE _LogFile_State _log_file;

void
LogFile_Open(void) {
   Temp    scratch = ScratchBegin(0, 0);
   String8 folder = PushStr8F(scratch.arena, "%S\\logs", FR_LocalFolder(scratch.arena));
   if (!FilePathExists(folder)) {
      MakeDirectory(folder);
   }

   // The last run's log is kept, one back: it is the one wanted after a run
   // that went wrong.
   String8 path = PushStr8F(scratch.arena, "%S\\slideshow_log.txt", folder);
   if (FilePathExists(path)) {
      CopyFilePath(PushStr8F(scratch.arena, "%S\\slideshow_log_previous.txt", folder), path);
   }

   // ShareRead: it can be read while the program runs.
   _log_file.file = FileOpen(AccessFlag_Write | AccessFlag_ShareRead, path);
   _log_file.off = 0;

   ScratchEnd(scratch);
}

void
LogFile_Close(void) {
   FileClose(_log_file.file);
}

void
LogFile_Write(LogScopeResult logs) {
   Temp scratch = ScratchBegin(0, 0);

   char* prefixes[LogMsgKind_COUNT] = {0};
   prefixes[LogMsgKind_Info] = ">>> ";
   prefixes[LogMsgKind_UserError] = "!!! ";
   prefixes[LogMsgKind_UserWarning] = "??? ";

   for (U64 kind = 0; kind < LogMsgKind_COUNT; kind += 1) {
      // A line at a time, each with what kind it is in front.
      String8 text = logs.strings[kind];
      U64     pos = 0;
      while (pos < text.size) {
         U64 line_start = pos;
         while (pos < text.size && text.str[pos] != '\n') pos += 1;
         String8 line = Str8SkipChopWhitespace(Str8Substr(text, R1U64(line_start, pos)));
         pos += 1;
         if (line.size == 0) {
            continue;
         }

         String8 out = PushStr8F(scratch.arena, "%s%S\n", prefixes[kind], line);
         if (!FileMatch(_log_file.file, FileZero())) {
            _log_file.off += FileWrite(_log_file.file, R1U64(_log_file.off, _log_file.off + out.size), out.str);
         }
         // And to the console, for a run started from one.
         LogFile_WriteConsole(out);
      }
   }

   ScratchEnd(scratch);
}

// F9: the op history (state_ops\state_ops.h), to the log's file and the
// console as it is, its columns kept: not a line of the log each.
void
LogFile_WriteOpHistory(void) {
   Temp    scratch = ScratchBegin(0, 0);
   String8 text = StateOp_HistoryText(scratch.arena, 0);
   if (!FileMatch(_log_file.file, FileZero())) {
      _log_file.off += FileWrite(_log_file.file, R1U64(_log_file.off, _log_file.off + text.size), text.str);
   }
   LogFile_WriteConsole(text);
   ScratchEnd(scratch);
}
