////////////////////////////////
//~ bgz: raddebugger's Processes
//
// bgz's own process functions are per OS, in win32_base.c.

exported ProcessInfo*
GetProcessInfo(void) {
   ProcessInfo* result = get_process_info();
   return result;
}

exported String8
GetCurrentPath(Arena* arena) {
   String8 result = get_current_path(arena);
   return result;
}

exported void
AbortSelf(U64 exit_code) {
   abort_self(exit_code);
}

////////////////////////////////
//~ bgz: stdout, stderr, stdin
//
// Through the C runtime. It is one copy for core and the programs (the hybrid
// CRT, src/build/build.c), so this is the stdout ConsoleAttachToParent set.
// StdioSetBinary is per OS, in win32_base.c.

exported void
StdoutWrite(String8 text) {
   fwrite(text.str, 1, text.size, stdout);
   fflush(stdout);
}

exported void
StdoutF(char* fmt, ...) {
   Temp    scratch = ScratchBegin(0, 0);
   va_list args;
   va_start(args, fmt);
   String8 text = PushStr8FV(scratch.arena, fmt, args);
   va_end(args);
   StdoutWrite(text);
   ScratchEnd(scratch);
}

exported void
StderrWrite(String8 text) {
   fwrite(text.str, 1, text.size, stderr);
   fflush(stderr);
}

exported void
StderrF(char* fmt, ...) {
   Temp    scratch = ScratchBegin(0, 0);
   va_list args;
   va_start(args, fmt);
   String8 text = PushStr8FV(scratch.arena, fmt, args);
   va_end(args);
   StderrWrite(text);
   ScratchEnd(scratch);
}

exported B32
StdinReadByte(U8* out) {
   int c      = fgetc(stdin);
   B32 result = c != EOF;
   if (result) {
      *out = (U8)c;
   }
   return result;
}
