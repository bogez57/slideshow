#pragma once

////////////////////////////////
//~ bgz: open
//
// The open screen. What it is and how it works is at the top of open.c; here
// is what the rest of the program calls.

typedef struct App_State App_State;

// In App_State. Changed by ops only. Its rows and where they are scrolled
// to are open.c's own.
typedef struct Open_State Open_State;
struct Open_State {
   B32 show; // it is up

   // A deck that was to be opened while the one that is open had unsaved
   // changes: the open screen asks what to do with them - save, let go, or
   // not open it after all. pending_size 0: none. pending_is_new: it is a
   // new deck, still to be made. discards: set by the op that answers, while
   // it opens the deck, for the changes to be let go.
   U8  pending[1024];
   U64 pending_size;
   B32 pending_is_new;
   B32 discards;

   Arena*  arena;  // folder
   String8 folder; // whole, from the drive. Empty: the list of drives

   // The decks opened lately, the latest first, as whole paths, on
   // recents_arena. Kept in a file in the program's local folder from one
   // run to the next. Written at the start, and when a deck opens.
   Arena*       recents_arena;
   String8Array recents;
};

// A line of the open screen.
typedef enum Open_RowKind {
   Open_RowKind_Label,   // says what the rows under it are. Not to be clicked
   Open_RowKind_Recent,  // a deck opened lately
   Open_RowKind_Up,      // the folder this one is in
   Open_RowKind_Browse,  // Windows' own open-file window, starting in this folder
   Open_RowKind_New,     // a new text deck, in this folder
   Open_RowKind_Present, // this folder's pictures, as a deck
   Open_RowKind_Folder,
   Open_RowKind_Deck,    // a text deck in this folder
} Open_RowKind;

typedef struct Open_Row Open_Row;
struct Open_Row {
   Open_RowKind kind;
   String8      label; // as shown
   String8      path;  // what a click opens, or goes to
};

// Open_Input is its keys; Open_Build builds the panel, in FrameWork's UI
// build, and takes its clicks and wheel. Both push state ops.
void Open_Input(const App_State* app_state, StateOp_List* ops);
void Open_Build(const App_State* app_state, Vec2F32 window_dim);

// The decks opened lately: read from their file once, at the start (main.c),
// and path put first among them and written out, from the op helper that
// opens a deck.
void Open_LoadRecents(App_State* app_state);
void Open_RememberDeck(App_State* app_state, String8 path);

//- bgz: state ops, pushed with StateOp_<Name>(ops)

// Puts the screen up, in the folder of the deck that is open, and takes it
// down.
void StateOp_Open_Show(StateOp_List* ops);
void StateOp_Open_Close(StateOp_List* ops);

// Shows what is in folder: whole, from the drive, or empty for the list of
// drives. folder and path must last until the op has run: a copy on
// ops->arena does.
typedef struct Open_GoToFolderOpParams Open_GoToFolderOpParams;
struct Open_GoToFolderOpParams {
   String8 folder;
};
Open_GoToFolderOpParams* StateOp_Open_GoToFolder(StateOp_List* ops);

// Makes a new text deck at path and opens it.
typedef struct Open_NewDeckOpParams Open_NewDeckOpParams;
struct Open_NewDeckOpParams {
   String8 path;
};
Open_NewDeckOpParams* StateOp_Open_NewDeck(StateOp_List* ops);

typedef struct Open_ResolveOpParams Open_ResolveOpParams;
struct Open_ResolveOpParams {
   B32 saves;
   B32 discards;
};
Open_ResolveOpParams* StateOp_Open_Resolve(StateOp_List* ops);
