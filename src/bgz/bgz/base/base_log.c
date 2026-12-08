////////////////////////////////
//~ bgz: Log

// A scope's warnings, beside raddebugger's scope for the same log. On that
// log's arena, pushed after raddebugger's scope, so raddebugger's
// log_scope_end frees them with the rest of the scope.
typedef struct LogWarningScope LogWarningScope;
struct LogWarningScope
{
  LogWarningScope* next;
  Log*             log;
  String8List      strings;
};

thread_static LogWarningScope* log_warning_top;

exported Log*
LogAlloc(void) {
   Log* result = log_alloc();
   return result;
}

exported void
LogSelect(Log* log) {
   log_select(log);
}

exported void
LogMsg(LogKind kind, String8 string) {
   if (kind == LogKind_UserWarning) {
      LogUserWarning(string);
   }
   else {
      log_msg((LogMsgKind)kind, string);
   }
}

exported void
LogScopeBegin(void) {
   log_scope_begin();
   if (log_active != 0) {
      LogWarningScope* scope = push_array(log_active->arena, LogWarningScope, 1);
      scope->log             = log_active;
      SLLStackPush(log_warning_top, scope);
   }
}

exported LogResult
LogScopeEnd(Arena* arena) {
   LogResult        result = {0};
   LogWarningScope* scope  = log_warning_top;

   // Read before raddebugger's end frees the scope's arena.
   if (scope != 0 && scope->log == log_active && log_active->top_scope != 0) {
      if (arena != 0) {
         Temp    scratch    = scratch_begin(&arena, 1);
         String8 unindented = str8_list_join(scratch.arena, &scope->strings, 0);
         result.strings[LogKind_UserWarning] = indented_from_string(arena, unindented);
         scratch_end(scratch);
      }
      SLLStackPop(log_warning_top);
   }

   LogScopeResult rad_result = log_scope_end(arena);
   result.strings[LogKind_Info]      = rad_result.strings[LogMsgKind_Info];
   result.strings[LogKind_UserError] = rad_result.strings[LogMsgKind_UserError];
   return result;
}

exported void
LogInfo(String8 string) {
   log_info(string);
}

exported void
LogInfoF(char* fmt, ...) {
   Temp    scratch = scratch_begin(0, 0);
   va_list args;
   va_start(args, fmt);
   String8 string = str8fv(scratch.arena, fmt, args);
   va_end(args);
   log_info(string);
   scratch_end(scratch);
}

exported void
LogUserError(String8 string) {
   log_user_error(string);
}

exported void
LogUserErrorF(char* fmt, ...) {
   Temp    scratch = scratch_begin(0, 0);
   va_list args;
   va_start(args, fmt);
   String8 string = str8fv(scratch.arena, fmt, args);
   va_end(args);
   log_user_error(string);
   scratch_end(scratch);
}

exported void
LogUserWarning(String8 string) {
   LogWarningScope* scope = log_warning_top;
   if (scope != 0 && scope->log == log_active) {
      String8 copy = push_str8_copy(log_active->arena, string);
      str8_list_push(log_active->arena, &scope->strings, copy);
   }
}

exported void
LogUserWarningF(char* fmt, ...) {
   Temp    scratch = scratch_begin(0, 0);
   va_list args;
   va_start(args, fmt);
   String8 string = str8fv(scratch.arena, fmt, args);
   va_end(args);
   LogUserWarning(string);
   scratch_end(scratch);
}
