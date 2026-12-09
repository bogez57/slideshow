# Slideshow - notes for Claude

A native C unity-build Windows slideshow on bgz: `bin\slideshow.exe`, built
from `src\main.c`, with one folder per layer in `src\`. It follows J's
editor project (`software_projects\editor`) in how the code is laid out:
when unsure how to do something here, do it as the editor does.

How the code works now: each layer's own `<folder>/<folder>.md` (e.g.
`src/deck/deck.md`) - what it's for, State, Functions and ops, Used by.
Current facts only, plain enough for J to keep up by hand. A change to a
layer updates its `.md` in the same change. In a doc or a comment, try not to
name another layer's functions: say what that layer does for this one, in
words.

How the layers fit together: `docs/architecture.md`, a short map of what
cuts across layers (app state and ops, the windows, the frame, the screens).
Keep it current when one of those changes.

The rules of the code: `docs/code_rules.md`. Read them before changing code,
and keep them current when a rule changes.

For a person new to the repo: `README.md`.

## How J works

- Don't run git commands in this repo. Give J the commands to run.
- A commit is given as one command: `git ac "subject" -m "paragraph" -m "paragraph"`.
- J builds and runs. Plan larger features first, then small, clearly
  explained steps. A proposal needs J's clear yes before code is written.
- Tests: `build tests` builds `bin\slideshow_tests.exe` and runs it. Claude
  runs the tests only when J says so for that run, with a memory cap. A
  syntax check (`clang-cl /Zs` on `src\main.c`, with build.bat's flags and
  include paths) is fine any time.
- Only touch the files that are necessary. Don't abstract or pull things into
  functions unnecessarily. A layer is `.h`, `.c`, `.md` and at most a
  `_view.c`; no tiny layers.
- Comments only where the code can't explain itself - short, no narrating the
  change.
- Line endings: hand-written sources, docs and `.bat` files are CRLF.
  Preserve each file's endings.
- `src\bgz` is a copy of the editor's bgz: never edit it here. A change bgz
  needs goes into the editor's bgz first and is copied over. `src\ui` is the
  editor's UI layer: keep it as the editor has it.
- Never copy or paste the private SSH key (`id_ed25519`) - only the `.pub`
  goes anywhere. Don't paste API keys.
- The program writes its log to `bin\local\logs\slideshow_log.txt` (the run
  before's is `slideshow_log_previous.txt`). Read it rather than asking J to
  paste output.

## Where we left off

- The reorganisation to match the editor is done (2026-12-09): layers with
  `_view.c` files, per-layer state structs, only ops write app state, the
  windows and the frame's events kept by main.c, not app state, bgz copied
  from the editor's.
- Crash recovery (2026-12-09): the `recovery` layer keeps the deck's unsaved
  text in `bin\local\recovery` and puts it back at the next start. Written,
  not built or run yet.
- Numbered bullets ("1. point", counted) and Ctrl+V of a clipboard picture
  (bgz's clipboard picture, Windows only) (2026-12-09): written, checked by
  compiling only.
- UI rule (J, 2026-12-09): every UI need uses what `src/ui` offers; what it
  lacks, J is told, then it is a new widget in `src/ui/ui_basic_widgets` on
  ui_core, editor's copy too (`docs/code_rules.md`). `UI_Slider` is the first.
- Known, not done: true fullscreen (bgz has none, so the main window is
  maximized) and a condition variable video.c no longer releases both need
  additions to bgz, made in the editor's bgz first.
- Talked through and left out on purpose, as more than a slideshow needs:
  the editor's view registry, `<Layer>_HandleEvent` focus routing, settings
  and key bindings, generated ops, a build program, replay of a run. `src\ui`
  differs from the editor's in a few files; sync it when the slideshow next
  needs a UI change from the editor.
