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

// A PNG as it is, if the clipboard has one: browsers and the Snipping Tool
// put one there, with its alpha. Else Windows' own bitmap (CF_DIB, which
// Windows makes from any other bitmap there), 24 or 32 bits a pixel, made
// into one.
internal String8
WM_ClipboardGetImagePNG(Arena* arena) {
   String8 result     = {0};
   UINT    png_format = RegisterClipboardFormatW(L"PNG");

   if ((IsClipboardFormatAvailable(png_format) || IsClipboardFormatAvailable(CF_DIB)) && WM_ClipboardOpen()) {
      HANDLE png_handle = GetClipboardData(png_format);
      U8*    png        = png_handle ? (U8*)GlobalLock(png_handle) : 0;
      if (png) {
         result = push_str8_copy(arena, str8(png, GlobalSize(png_handle)));
         GlobalUnlock(png_handle);
      }

      HANDLE dib_handle = (result.size == 0) ? GetClipboardData(CF_DIB) : 0;
      U8*    dib        = dib_handle ? (U8*)GlobalLock(dib_handle) : 0;
      if (dib) {
         U64               dib_size = GlobalSize(dib_handle);
         BITMAPINFOHEADER* header   = (BITMAPINFOHEADER*)dib;
         S32               width    = header->biWidth;
         S32               height   = header->biHeight < 0 ? -header->biHeight : header->biHeight;
         S32               bytes    = header->biBitCount / 8;
         B32               is_rgb   = header->biCompression == BI_RGB || (header->biCompression == BI_BITFIELDS && bytes == 4);
         // Three colour masks follow a plain header with BI_BITFIELDS.
         U64 pixels_at  = header->biSize + ((header->biCompression == BI_BITFIELDS && header->biSize == sizeof(BITMAPINFOHEADER)) ? 12 : 0);
         U64 row_size   = ((U64)width * (U64)bytes + 3) & ~3ull;
         B32 fits       = dib_size >= sizeof(BITMAPINFOHEADER) && pixels_at + row_size * (U64)height <= dib_size;

         if (is_rgb && (bytes == 3 || bytes == 4) && width > 0 && height > 0 && fits) {
            Temp scratch = scratch_begin(&arena, 1);
            U8*  rgba    = push_array_no_zero(scratch.arena, U8, (U64)width * (U64)height * 4);
            B32  any_alpha = 0;
            for (S32 y = 0; y < height; y += 1) {
               // Bottom row first, unless the height is negative.
               S32 src_y = header->biHeight < 0 ? y : height - 1 - y;
               U8* src   = dib + pixels_at + row_size * (U64)src_y;
               U8* dst   = rgba + (U64)y * (U64)width * 4;
               for (S32 x = 0; x < width; x += 1) {
                  dst[x * 4 + 0] = src[x * bytes + 2];
                  dst[x * 4 + 1] = src[x * bytes + 1];
                  dst[x * 4 + 2] = src[x * bytes + 0];
                  dst[x * 4 + 3] = bytes == 4 ? src[x * bytes + 3] : 255;
                  any_alpha |= dst[x * 4 + 3] != 0;
               }
            }
            // Most programs leave the fourth byte 0: then it is not alpha.
            if (!any_alpha) {
               for (U64 i = 3; i < (U64)width * (U64)height * 4; i += 4) {
                  rgba[i] = 255;
               }
            }
            result = WM_PNGFromRGBA(arena, rgba, width, height);
            scratch_end(scratch);
         }
         GlobalUnlock(dib_handle);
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
