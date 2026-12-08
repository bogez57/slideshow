// Copyright (c) Epic Games Tools
// Licensed under the MIT license (https://opensource.org/license/mit/)

////////////////////////////////
//~ bgz: Render, stub
//
// Draws nothing: for an OS with no backend yet (Linux - see bgz/build.c).
// Every handle it gives out is non-zero, so callers take it as made.

exported void
Core_R_Init(CmdLine* cmdline) {
   UnusedVariable(cmdline);
}

exported R_Handle
Core_R_WindowEquip(WM_Window window) {
   UnusedVariable(window);
   R_Handle result = {{1}};
   return result;
}

exported void
Core_R_WindowUnequip(WM_Window window, R_Handle window_equip) {
   UnusedVariable(window);
   UnusedVariable(window_equip);
}

exported R_Handle
Core_R_Tex2DAlloc(R_ResourceKind kind, Vec2S32 size, R_Tex2DFormat format, void* data) {
   UnusedVariable(kind);
   UnusedVariable(size);
   UnusedVariable(format);
   UnusedVariable(data);
   R_Handle result = {{1}};
   return result;
}

exported void
Core_R_Tex2DRelease(R_Handle texture) {
   UnusedVariable(texture);
}

exported void
Core_R_FillTex2DRegion(R_Handle texture, Rng2S32 subrect, void* data) {
   UnusedVariable(texture);
   UnusedVariable(subrect);
   UnusedVariable(data);
}

exported R_Handle
Core_R_BufferAlloc(R_ResourceKind kind, U64 size, void* data) {
   UnusedVariable(kind);
   UnusedVariable(size);
   UnusedVariable(data);
   R_Handle result = {{1}};
   return result;
}

exported void
Core_R_BufferRelease(R_Handle buffer) {
   UnusedVariable(buffer);
}

exported void
Core_R_BeginFrame(void) {
}

exported void
Core_R_EndFrame(void) {
}

exported void
Core_R_WaitForFrame(R_Handle window_equip) {
   UnusedVariable(window_equip);
}

exported void
Core_R_WindowBeginFrame(WM_Window window, R_Handle window_equip) {
   UnusedVariable(window);
   UnusedVariable(window_equip);
}

exported void
Core_R_WindowEndFrame(WM_Window window, R_Handle window_equip) {
   UnusedVariable(window);
   UnusedVariable(window_equip);
}

exported void
Core_R_WindowSubmit(WM_Window window, R_Handle window_equip, R_PassList* passes) {
   UnusedVariable(window);
   UnusedVariable(window_equip);
   UnusedVariable(passes);
}

exported R_FrameStats
Core_R_LastFrameStats(void) {
   R_FrameStats result = {0};
   return result;
}

exported R_MessageList
Core_R_TakeMessages(Arena* arena) {
   UnusedVariable(arena);
   R_MessageList result = {0};
   return result;
}

exported void
Core_R_Shutdown(void) {
}
