# Slideshow

A slideshow program written in C on bgz, J's library. It shows a folder of
images, one image, or a deck written as a text file, with an edit screen for
that text beside a live preview of the slide, and a presenter's window.

It runs on Windows.

## Build

From the repo root, in a shell that has clang-cl on PATH:

```
build
```

`build.bat` builds bgz first (`src\bgz\build.bat`, into `src\bgz\_bin`),
copies `bgz.dll` into `bin`, then builds `src\main.c`, the program's one
unit. The comment at its top lists every argument:

| Command | What it builds |
| --- | --- |
| `build` | bgz, then the program, `bin\slideshow.exe` |
| `build no_bgz` | the program only, against the bgz already in `bin` |
| `build o2` | optimized |
| `build tests` | the tests, `bin\slideshow_tests.exe`, in place of the program, then runs them |
| `build tests no_run` | the tests, without running them |

The build also runs the checks in `docs/code_rules.md` that it can (only ops
write app state), and fails when one is broken.

## Run

```
bin\slideshow.exe [folder | image | deck.md]
```

With nothing named, it opens the deck that was open last. `data\example`
has a small text deck (`slides.md`) with pictures and a video. Ctrl+O opens
the open screen from anywhere. The presentation's keys are at the top of
`src\present\present.c`, the edit screen's at the top of
`src\edit_screen\edit_screen.c`. The text format of a deck is written out at
the top of `src\deck\deck.h`.

## Where to start reading

1. `docs/architecture.md`: a short map of how the parts fit together (the
   frame, app state and ops, the windows, the screens).
2. `docs/code_rules.md`: the rules the code follows. Read it before your
   first change.
3. `src/main.c`, then `src/frame.c`: the program's start and its loop, then
   one frame's work.

Every layer has a page of its own beside its code, named like its folder
(`src/deck/deck.md`). It says what the layer is for, what state it keeps, its
functions and ops, and who uses it.

## What is where

| Folder | What is in it |
| --- | --- |
| `src` | The program, one folder per layer. `main.c` includes them all in one unity build, and `frame.c` runs a frame. `app.c` and `app.h` hold app state and its own ops. |
| `src/bgz` | bgz: a copy of the editor project's, with raddebugger's layers unedited in `src/bgz/rad`. Never changed here. |
| `src/ui` | The editor project's UI layer, kept as the editor has it. |
| `src/third_party` | FFmpeg and stb_image. |
| `test` | The tests. It mirrors `src`: a layer's tests are in `test/<layer>/<layer>_tests.c`. |
| `data` | What the program ships with: the icon font (Lucide, `data/fonts/lucide.ttf`, ISC licence in `data/fonts/lucide_LICENSE.txt`) and the example decks. |
| `docs` | The architecture map and the rules of the code. |
| `local` | Not in git: profile captures and decks made to try things. The program keeps its own log and the decks opened lately in `bin\local`, beside itself. |

## Other docs

- `CLAUDE.md`: working notes for AI assistants.
