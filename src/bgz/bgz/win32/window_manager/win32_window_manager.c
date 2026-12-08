////////////////////////////////
//~ bgz: Window Manager, Windows
//
// bgz's own window manager functions that need Windows. The rest of
// bgz/window_manager/window_manager.c calls raddebugger's, which has its own
// per-OS files.

exported B32
Core_WM_RectIsOnAMonitor(Rng2F32 rect) {
   RECT r = {(LONG)rect.x0, (LONG)rect.y0, (LONG)rect.x1, (LONG)rect.y1};
   B32  result = MonitorFromRect(&r, MONITOR_DEFAULTTONULL) != 0;
   return result;
}

// The smallest a window may be dragged to, in 96-dpi pixels, packed into a
// window property (high 16 bits width, low 16 height) that WM_SubclassProc
// reads. raddebugger's window procedure has no minimum and answers
// WM_GETMINMAXINFO with Windows' default, a few dozen pixels; the window's
// procedure is swapped for WM_SubclassProc, which answers it and hands every
// other message to raddebugger's.
#define WM_MIN_SIZE_PROP L"bgz_min_size"

internal LRESULT CALLBACK
WM_SubclassProc(HWND hwnd, UINT message, WPARAM w_param, LPARAM l_param) {
   if (message == WM_GETMINMAXINFO) {
      U64 packed = (U64)GetPropW(hwnd, WM_MIN_SIZE_PROP);
      if (packed != 0) {
         F32         dpi       = w32_GetDpiForWindow_func ? (F32)w32_GetDpiForWindow_func(hwnd) : 96.f;
         F32         dpi_scale = dpi / 96.f;
         MINMAXINFO* info      = (MINMAXINFO*)l_param;
         info->ptMinTrackSize.x = (LONG)((F32)((packed >> 16) & 0xffff) * dpi_scale);
         info->ptMinTrackSize.y = (LONG)((F32)(packed & 0xffff) * dpi_scale);
         return 0;
      }
   } else if (message == WM_NCDESTROY) {
      RemovePropW(hwnd, WM_MIN_SIZE_PROP);
   }
   LRESULT result = w32_wm_wnd_proc(hwnd, message, w_param, l_param);
   return result;
}

exported void
Core_WM_WindowSetMinSize(WM_Window handle, Vec2F32 min_size) {
   W32_WM_Window* window = w32_wm_window_from_handle(handle);
   if (window != 0 && window->hwnd != 0) {
      HWND hwnd   = window->hwnd;
      U64  width  = (U64)Clamp(0.f, min_size.x, 65535.f);
      U64  height = (U64)Clamp(0.f, min_size.y, 65535.f);
      SetPropW(hwnd, WM_MIN_SIZE_PROP, (HANDLE)((width << 16) | height));
      if ((WNDPROC)GetWindowLongPtrW(hwnd, GWLP_WNDPROC) != WM_SubclassProc) {
         SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)WM_SubclassProc);
      }

      // Already smaller (a saved place from before there was a minimum): grow
      // it, unless it is maximized or minimized, where Windows sets the size.
      RECT rect = {0};
      if (!IsZoomed(hwnd) && !IsIconic(hwnd) && GetWindowRect(hwnd, &rect)) {
         F32  dpi_scale = (w32_GetDpiForWindow_func ? (F32)w32_GetDpiForWindow_func(hwnd) : 96.f) / 96.f;
         LONG min_x     = (LONG)((F32)width * dpi_scale);
         LONG min_y     = (LONG)((F32)height * dpi_scale);
         LONG cur_x     = rect.right - rect.left;
         LONG cur_y     = rect.bottom - rect.top;
         if (cur_x < min_x || cur_y < min_y) {
            SetWindowPos(hwnd, 0, 0, 0, Max(cur_x, min_x), Max(cur_y, min_y), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
         }
      }
   }
}

// Only one program has the clipboard open at a time, and others (Windows'
// clipboard history) open it for a moment after every change. Opens it,
// trying for about 50 ms, and leaves it open: the caller closes it. There is
// no moment between the wait and the use for another program to take it in -
// waiting first and then calling raddebugger's function, which opens it
// again, lost a copy now and then, more often the faster the build.
internal B32
WM_ClipboardOpen(void) {
   B32 opened = 0;

   for (U32 i = 0; i < 50 && !opened; i += 1) {
      opened = OpenClipboard(0) != 0;
      if (!opened) {
         Sleep(1);
      }
   }
   return opened;
}

// raddebugger's wm_get_clipboard_text and wm_set_clipboard_text
// (rad/win32/window_manager), opening the clipboard with WM_ClipboardOpen.
internal String8
WM_ClipboardGetText(Arena* arena) {
   String8 result = {0};

   if (IsClipboardFormatAvailable(CF_UNICODETEXT) && WM_ClipboardOpen()) {
      HANDLE data_handle = GetClipboardData(CF_UNICODETEXT);
      if (data_handle) {
         U16* buffer = (U16*)GlobalLock(data_handle);
         if (buffer) {
            result = str8_from_16(arena, str16(buffer, cstring16_length(buffer)));
            GlobalUnlock(data_handle);
         }
      }
      CloseClipboard();
   }
   return result;
}

internal void
WM_ClipboardSetText(String8 string) {
   Temp scratch = scratch_begin(0, 0);

   if (WM_ClipboardOpen()) {
      EmptyClipboard();
      String16 string16 = str16_from_8(scratch.arena, string);
      HANDLE   copy     = GlobalAlloc(GMEM_MOVEABLE, (string16.size + 1) * sizeof(string16.str[0]));
      if (copy) {
         U16* copy_buffer = (U16*)GlobalLock(copy);
         MemoryCopy(copy_buffer, string16.str, string16.size * sizeof(string16.str[0]));
         copy_buffer[string16.size] = 0;
         GlobalUnlock(copy);
         SetClipboardData(CF_UNICODETEXT, copy);
      }
      CloseClipboard();
   }
   scratch_end(scratch);
}
