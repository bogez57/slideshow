////////////////////////////////
//~ bgz: app state: opening outside the program, on Windows
//
// The only file of app_state.c's that calls Windows. It is the first in the
// program to include windows.h, so COBJMACROS is set here, as
// audio_wasapi.c wants it.

#pragma push_macro("internal")
#pragma push_macro("global")
#undef internal
#undef global
#define COBJMACROS
#include <windows.h>
#include <shellapi.h>
#pragma pop_macro("global")
#pragma pop_macro("internal")
#pragma comment(lib, "shell32")

PRIVATE B32
_App_OpenOutside(String8 target) {
   Temp   scratch = ScratchBegin(0, 0);
   int    wide_count = MultiByteToWideChar(CP_UTF8, 0, (char*)target.str, (int)target.size, 0, 0);
   WCHAR* wide = PushArray(scratch.arena, WCHAR, (U64)wide_count + 1);
   MultiByteToWideChar(CP_UTF8, 0, (char*)target.str, (int)target.size, wide, wide_count);
   wide[wide_count] = 0;
   // Above 32 is success; the rest are error codes.
   HINSTANCE opened = ShellExecuteW(0, L"open", wide, 0, 0, SW_SHOWNORMAL);
   B32       result = ((INT_PTR)opened > 32);
   ScratchEnd(scratch);
   return result;
}