////////////////////////////////
//~ bgz: Shell

exported void
ShMessage(B32 error, String8 title, String8 message) {
   sh_message(error, title, message);
}

// bgz's own shell functions that need the OS, one file per OS.
#if OS_WINDOWS
# include "../win32/shell/win32_shell.c" // relative: through -I it would find rad's
#elif OS_LINUX
# include "../linux/shell/linux_shell.c" // relative: through -I it would find rad's
#else
# error bgz shell not implemented for this OS.
#endif
