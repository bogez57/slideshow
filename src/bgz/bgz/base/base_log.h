////////////////////////////////
//~ bgz: Log
//
// bgz's functions for raddebugger's log (rad/base/base_log.h), plus a third
// kind of message raddebugger's log has no room for: user warnings. bgz keeps
// those itself, one list per open scope, beside raddebugger's; LogScopeEnd
// hands back all three kinds together. Everything else only calls
// raddebugger's function of the same name.

#ifndef BGZ_BASE_LOG_H
#define BGZ_BASE_LOG_H

typedef enum LogKind
{
  LogKind_Info        = LogMsgKind_Info,
  LogKind_UserError   = LogMsgKind_UserError,
  LogKind_UserWarning = LogMsgKind_COUNT,
  LogKind_COUNT
}
LogKind;

// What a scope logged, a string per kind (raddebugger's LogScopeResult, with
// the warnings).
typedef struct LogResult LogResult;
struct LogResult
{
  String8 strings[LogKind_COUNT];
};

exported Log*      LogAlloc(void);
exported void      LogSelect(Log* log);
exported void      LogMsg(LogKind kind, String8 string);
exported void      LogScopeBegin(void);
exported LogResult LogScopeEnd(Arena* arena);

// Functions here, macros in raddebugger.
exported void      LogInfo(String8 string);
exported void      LogInfoF(char* fmt, ...);
exported void      LogUserError(String8 string);
exported void      LogUserErrorF(char* fmt, ...);

// Something the user should know but nothing failed - a change that needs a
// restart. Shown like a user error (the editor's diagnostics layer), in a
// warning colour.
exported void      LogUserWarning(String8 string);
exported void      LogUserWarningF(char* fmt, ...);

// raddebugger's own names, redefined: raddebugger's versions call log_infof.
#undef LogInfoNamedBlock
#undef LogInfoNamedBlockF
#define LogInfoNamedBlock(s)    DeferLoop(LogInfoF("%S:\n{\n", (s)), LogInfoF("}\n"))
#define LogInfoNamedBlockF(...) DeferLoop((LogInfoF(__VA_ARGS__), LogInfoF(":\n{\n")), LogInfoF("}\n"))

#endif // BGZ_BASE_LOG_H
