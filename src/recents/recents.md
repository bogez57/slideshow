# recents

The decks opened lately, the latest first, as whole paths, up to 8. Kept in `recent.txt` in the program's local folder from one run to the next: the open screen lists them, and a start with nothing on the command line opens the first.

## State

- `App_State`'s `recents`, a `Recents_State`: the list and its arena, written by this layer only, from the start and from the op helper that opens a deck.

## Functions

- `Recents_Load`: reads the file. Once, at the start. Paths no longer there are left out.
- `Recents_Remember`: puts a path first and writes the file. Not being able to write it loses only the list.

## Used by

- main.c: `Recents_Load` at the start, then opens the first.
- frame.c: opening a deck remembers it.
- open: shows the list (reads app state).
