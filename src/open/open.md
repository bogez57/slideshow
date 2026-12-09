# open

The open screen: a panel over whichever screen is up, to pick a deck without leaving the program. Three parts: the title, with the keys or a notice beside it; the list, in two sections under headings - the decks opened lately that are still there, then one folder: the folder above, its text decks, its folders - with a second column that starts at the same place on every line; and along the bottom, as buttons, what else can be done in the folder: a new text deck, its pictures as a deck, Windows' own open-file window. The panel is as tall as its lines, up to the window's height. Its picture and keys are at the top of open.c.

Its files: open.c (the rows read from a folder, the state ops, the layout, its keys, the decks opened lately) and open_view.c, which open.c includes at its end (the panel, built in the UI layer).

## State

In `App_State`'s `open`, an `Open_State`, changed by the ops below:

- `show`: the panel is up.
- `pending`, `pending_size`, `pending_is_new`, `discards`: a deck that was to be opened over unsaved changes. The panel's foot asks what to do with them: save and open, discard and open, or cancel.
- `arena`, `folder`: the folder shown.
- `recents`, `recents_arena`: the decks opened lately, the latest first, as whole paths, up to 8. Kept in `recent.txt` in the program's local folder from one run to the next: the panel lists them, and a start with nothing on the command line opens the first. Written at the start and when a deck opens, not by an op of its own.

The panel's own, `_open_view` in open.c, written with no op:

- `rows`, `row_count` (`Open_Row`), `arena`: the lines, made again from the folder every second while the panel is built.
- `actions`, `action_count`: the buttons along the bottom, each a row's kind, label and path.
- `scroll`, `scanned_us`: where the lines are scrolled to, and when the folder was last read.

## Functions and ops

- `Open_Input`: its keys. Pushes ops.
- `Open_Build`: the panel, in FrameWork's UI build, with its clicks and wheel. Reads the folder into the rows, and pushes ops. A folder, the folder above, a deck and a recent deck have an icon before their name (the UI library's folder and file icon kinds), in the row's colour.
- `Open_LoadRecents`: reads the decks opened lately from their file. Once, at the start. Paths no longer there are left out.
- `Open_RememberDeck`: puts a deck first among them and writes the file. Not being able to write it loses only the list.
- Ops: `Open_Show` (puts the panel up, in the folder of the deck that is open), `Open_Close`, `Open_GoToFolder`, `Open_NewDeck` (makes a text deck and opens it), `Open_Resolve` (the answer to unsaved changes: saves or lets them go, and opens the deck that was waiting). Opening a deck is app.c's `App_OpenPath`.

## Used by

- frame.c: Ctrl+O, and its input and build while it is up; opening a deck remembers it.
- main.c: reads the decks opened lately at the start, then opens the first; the first run, with no deck opened before.
