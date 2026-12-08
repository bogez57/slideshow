#pragma once

////////////////////////////////
//~ bgz: recents
//
// The decks opened lately, the latest first, as whole paths: app state's
// recents, on its recents_arena. Kept in a file in the program's local
// folder from one run to the next, for the open screen and for the next
// start to open the last.

// Reads them from their file. Once, at the start (main.c).
void Recents_Load(App_State* app_state);

// Puts path first among them, and writes them out. From the op helper that
// opens a deck.
void Recents_Remember(App_State* app_state, String8 path);
