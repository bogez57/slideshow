////////////////////////////////
//~ bgz: test harness
//
// A harness, not a framework: a test is a function Tests_Run calls, and a
// check is one macro. Adding a test means writing a function and calling it.
//
// Built only into bin\slideshow_tests.exe ("build tests"), never the
// slideshow: main.c includes this in place of its frame and entry point when
// BUILD_TESTS is 1. -break_on_failure stops on a failed check, so you land on
// the line with the data still live.
//
// What belongs here is data in, data out: deck text in, slides out, or files
// in a folder of the tests' own under bin\tests_tmp. Anything that needs a
// window or an App_State is checked by using the program.

PRIVATE B32 _tests_break_on_failure = 0;
PRIVATE S32 _tests_checks_run = 0;
PRIVATE S32 _tests_checks_failed = 0;

PRIVATE void
_Tests_Check(B32 passed, char* expr, char* file, int line) {
   _tests_checks_run += 1;

   if (!passed) {
      _tests_checks_failed += 1;

      // Straight to the console, not the log: the failure has to be on screen
      // before the break below.
      Temp scratch = ScratchBegin(0, 0);
      StdoutWrite(PushStr8F(scratch.arena, "TEST FAILED  %s:%d\n             %s\n", file, line, expr));
      ScratchEnd(scratch);

      if (_tests_break_on_failure) {
         Trap();
      }
   }
}

#define TEST_CHECK(expr) _Tests_Check((expr) ? 1 : 0, #expr, __FILE__, __LINE__)

////////////////////////////////
//~ bgz: the tests, one file per layer
//
// test\ mirrors src\: the deck layer's tests are in test\deck\deck_tests.c.
// Adding a layer's tests means adding its file here and calling its tests
// from Tests_Run below.

#include "deck/deck_tests.c"
#include "recovery/recovery_tests.c"

PRIVATE S32
_Tests_Run(B32 break_on_failure) {
   _tests_break_on_failure = break_on_failure;

   _DeckTests_Run();
   _RecoveryTests_Run();

   Temp scratch = ScratchBegin(0, 0);
   if (_tests_checks_failed == 0) {
      StdoutWrite(PushStr8F(scratch.arena, "TESTS: all %d checks passed\n", _tests_checks_run));
   } else {
      StdoutWrite(PushStr8F(scratch.arena, "TESTS: %d of %d checks FAILED\n", _tests_checks_failed, _tests_checks_run));
   }
   ScratchEnd(scratch);

   return _tests_checks_failed;
}

////////////////////////////////
//~ bgz: entry point

// main hands bgz this, as the slideshow's repaint; the tests open no window.
PRIVATE B32
_Main_RepaintFrame(void) {
   return 0;
}

PRIVATE void
_EntryPoint(CmdLine* cmdline) {
   SetThreadName(Str8Lit("MainThread"));

   S32 failed = _Tests_Run(CmdLineHasFlag(cmdline, Str8Lit("break_on_failure")));
   _main_exit_code = (failed != 0) ? 1 : 0;
}
