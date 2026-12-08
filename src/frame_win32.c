////////////////////////////////
//~ bgz: the log: the console, on Windows
//
// The only file of frame.c's that calls Windows. A run started from a
// console writes the log there too; one started any other way has no
// console, and this does nothing.

#pragma push_macro("internal")
#pragma push_macro("global")
#undef internal
#undef global
#include <windows.h>
#pragma pop_macro("global")
#pragma pop_macro("internal")

PRIVATE void
_FR_WriteConsole(String8 text) {
   HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
   for (U64 at = 0; at < text.size && out != 0 && out != INVALID_HANDLE_VALUE;) {
      DWORD written = 0;
      DWORD size = (DWORD)Min(text.size - at, (U64)max_U32);
      if (!WriteFile(out, text.str + at, size, &written, 0) || written == 0) {
         break;
      }
      at += written;
   }
}