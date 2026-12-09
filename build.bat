@echo off
setlocal

:: The program: the slideshow itself, built on bgz. Run from the repo root.
::
:: bgz has its own build, src\bgz\build.bat, which makes bgz.dll, bgz.lib and
:: bgz.pdb in src\bgz\_bin. This one calls it first, on every build, copies
:: those three into bin, then builds src\main.c - the program's one unit - and
:: links it against bgz.lib.
::
::   build            bgz, then the program
::   build no_bgz     the program only, against the bgz already in bin
::   build o2         optimized
::   build meta       rebuild metagen.exe, not only run it
::   build no_meta    do not run metagen
::   build tests      bin\slideshow_tests.exe (test\tests.c) in place of the
::                    program, then runs it
::   build tests no_run   only builds it
::
:: o2, meta and no_meta are handed on to bgz's build.

:: --- unpack args -----------------------------------
set "no_bgz=0"
set "o2=0"
set "tests=0"
set "no_run=0"

for %%a in (%*) do (
    if /I "%%~a"=="no_bgz" set "no_bgz=1"
    if /I "%%~a"=="o2" set "o2=1"
    if /I "%%~a"=="tests" set "tests=1"
    if /I "%%~a"=="no_run" set "no_run=1"
)

set "bin=bin"
if not exist %bin% mkdir %bin%

::--- (begin) bgz ------------------------------------------
:: bgz's build checks for the compiler itself, so this script does not.
:: /Y overwrites what is already in bin. A running slideshow has bgz.dll
:: loaded, and then the copy fails: close it and build again.
if "%no_bgz%"=="1" goto bgz_done
call src\bgz\build.bat %*
if errorlevel 1 exit /b 1
copy /Y src\bgz\_bin\bgz.dll %bin%\bgz.dll >NUL || echo Failed to copy bgz.dll
copy /Y src\bgz\_bin\bgz.lib %bin%\bgz.lib >NUL || echo Failed to copy bgz.lib
copy /Y src\bgz\_bin\bgz.pdb %bin%\bgz.pdb >NUL || echo Failed to copy bgz.pdb
:bgz_done
if not exist %bin%\bgz.lib (
	echo [ERROR] bin\bgz.lib not found - build without no_bgz once to make it
	exit /b 1
)
::--- (end) bgz --------------------------------------------

::--- (begin) ffmpeg ---------------------------------------
:: What decodes video (src\video\video_ffmpeg.c, and only that file). It is
:: in the repo as it comes: headers, the import libraries linked below, and
:: the DLLs, which are copied next to the exe - only if they are not there
:: yet or are older, since they are large.
set "ffmpeg=src\third_party\ffmpeg"
set "ffmpeg_libs=%ffmpeg%\lib\avformat.lib %ffmpeg%\lib\avcodec.lib %ffmpeg%\lib\avutil.lib %ffmpeg%\lib\swscale.lib %ffmpeg%\lib\swresample.lib"
xcopy /D /Y /Q %ffmpeg%\bin\*.dll %bin%\ >NUL || echo Failed to copy FFmpeg's DLLs
::--- (end) ffmpeg -----------------------------------------

::--- (begin) flags ----------------------------------------
set "opt=/Od"
if "%o2%"=="1" set "opt=/O2"

set "compile=clang-cl /nologo /Z7 %opt% /W4 /arch:AVX /diagnostics:caret /clang:-Wincompatible-pointer-types /clang:-Werror=incompatible-pointer-types"

:: src\bgz\rad first, because raddebugger's headers include each other from
:: there ("base/...", "win32/..."); then src\bgz\bgz, the same for bgz's;
:: src\bgz so that main.c's "rad/..." and "bgz/..." are found; src for the
:: program's own layers.
set "includes=-Isrc\bgz\rad -Isrc\bgz\bgz -Isrc\bgz -Isrc -I%ffmpeg%\include"
:: The defines raddebugger's headers expect - see src\bgz\build.bat.
set "defines=-D_USE_MATH_DEFINES -Dstrdup=_strdup -Dgnu_printf=printf"
:: The one warning turned off: an initializer that leaves out trailing fields,
:: which C zeroes.
set "warnings=-Wno-missing-field-initializers -Wno-initializer-overrides"
::--- (end) flags ------------------------------------------

::--- (begin) checks -----------------------------------------
:: What the compiler does not stop (src\state_ops\state_ops.md). App state
:: changes in ops only: a function of the program's own given a writable
:: App_State* is an op (it is given the ops too), a layer's private helper
:: (its name starts with _), or one of state_writers. And nothing casts to a
:: writable App_State*.
set "state_writers=FrameWork FR_OpenPath FR_SyncDeck Open_LoadRecents Open_RememberDeck FileCopy_Start FileCopy_Update FileCopy_CancelAll SlideVideo_Update EditScreen_ScrollText Caret_Click EditScreen_KeepPicked Vim_EditorOpened Vim_StartTyping Vim_AfterTextMouse"
(for %%n in (%state_writers%) do echo :%%n^() > %bin%\state_writers.txt
findstr /S /R /N /C:"^[A-Za-z][A-Za-z0-9_]*(App_State\*" src\*.c | findstr /V /C:"StateOp_List" | findstr /V /I /L /G:%bin%\state_writers.txt > %bin%\state_check.txt
findstr /S /N /C:"(App_State*)" /C:"(App_State *)" src\*.c >> %bin%\state_check.txt
for %%f in (%bin%\state_check.txt) do if %%~zf gtr 0 (
	echo [ERROR] App state written outside an op - make it an op, or see state_ops.md:
	type %bin%\state_check.txt
	exit /b 1
)
::--- (end) checks -------------------------------------------


::--- (begin) tests ----------------------------------------
:: The same unit with BUILD_TESTS=1: test\tests.c in place of the frame and
:: entry point (see main.c). Exits nonzero when a check fails.
if "%tests%"=="0" goto tests_done
echo [---building slideshow_tests]
%compile% %warnings% %defines% %includes% -DBUILD_TESTS=1 src\main.c %bin%\bgz.lib %ffmpeg_libs% /Fo%bin%\ /Fe%bin%\slideshow_tests.exe /link /DEBUG:FULL /INCREMENTAL:NO /PDB:%bin%\slideshow_tests.pdb
if errorlevel 1 exit /b 1
if "%no_run%"=="1" exit /b 0
%bin%\slideshow_tests.exe
exit /b %errorlevel%
:tests_done
::--- (end) tests ------------------------------------------

::--- (begin) slideshow ------------------------------------
echo [---building slideshow]
%compile% %warnings% %defines% %includes% src\main.c %bin%\bgz.lib %ffmpeg_libs% /Fo%bin%\ /Fe%bin%\slideshow.exe /link /DEBUG:FULL /INCREMENTAL:NO /PDB:%bin%\slideshow.pdb
if errorlevel 1 exit /b 1
::--- (end) slideshow --------------------------------------

exit /b 0
