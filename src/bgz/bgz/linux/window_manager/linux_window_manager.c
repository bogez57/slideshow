////////////////////////////////
//~ bgz: Window Manager, Linux
//
// bgz's own window manager functions that need the OS. The rest of
// bgz/window_manager/window_manager.c calls raddebugger's, which has its own
// per-OS files.

#include <X11/Xutil.h> // XSizeHints, for Core_WM_WindowSetMinSize

// Any part of rect on any monitor, as Windows' MonitorFromRect - from Xrandr,
// on raddebugger's display. With no monitors to ask about, it is taken as on.
exported B32
Core_WM_RectIsOnAMonitor(Rng2F32 rect) {
   B32 result = 1;

   if (lnx_wm_state != 0 && lnx_wm_state->display != 0) {
      int            count = 0;
      XRRMonitorInfo* monitors = XRRGetMonitors(lnx_wm_state->display, XDefaultRootWindow(lnx_wm_state->display), True, &count);

      if (monitors != 0) {
         result = count == 0;
         for (int i = 0; i < count && !result; i += 1) {
            Rng2F32 monitor = r2f32p((F32)monitors[i].x, (F32)monitors[i].y, (F32)(monitors[i].x + monitors[i].width), (F32)(monitors[i].y + monitors[i].height));
            result = rect.x0 < monitor.x1 && monitor.x0 < rect.x1 && rect.y0 < monitor.y1 && monitor.y0 < rect.y1;
         }
         XRRFreeMonitors(monitors);
      }
   }

   return result;
}

// The window manager keeps the window at least min_size: X's size hints, which
// most window managers honor. No DPI scaling - raddebugger's Linux side has
// none either (wm_dpi_from_window is 96).
exported void
Core_WM_WindowSetMinSize(WM_Window handle, Vec2F32 min_size) {
   LNX_WM_Window* window = (LNX_WM_Window*)handle.u64[0];
   if (window != 0 && lnx_wm_state != 0 && lnx_wm_state->display != 0) {
      XSizeHints* hints = XAllocSizeHints();
      if (hints != 0) {
         long supplied = 0;
         XGetWMNormalHints(lnx_wm_state->display, window->window, hints, &supplied);
         hints->flags     |= PMinSize;
         hints->min_width  = (int)min_size.x;
         hints->min_height = (int)min_size.y;
         XSetWMNormalHints(lnx_wm_state->display, window->window, hints);
         XFree(hints);
      }
   }
}

// The X clipboard is not one program's at a time: nothing to wait for, and
// raddebugger's functions do as they are.
internal String8
WM_ClipboardGetText(Arena* arena) {
   String8 result = wm_get_clipboard_text(arena);
   return result;
}

internal void
WM_ClipboardSetText(String8 string) {
   wm_set_clipboard_text(string);
}

// Not yet: X11 hands a picture over as "image/png" by the same selection
// requests as text, which raddebugger's clipboard does not make.
internal String8
WM_ClipboardGetImagePNG(Arena* arena) {
   (void)arena;
   String8 result = {0};
   return result;
}
