////////////////////////////////
//~ bgz: the UI layer
//
// The editor project's UI library (src\ui), built once a frame in FrameWork:
// UIBuild_Begin, then the boxes, then UI_EndBuild, which lays them out.
// The tree is drawn by UIBuild_DrawTree, over the window's background. Ported
// from the editor's frame.c (_FR_ProcessEvents, _FR_BeginUIBuild,
// _FR_DrawUITree). The presenter's window is built the same way, with a
// UI_State of its own (Presenter_Draw, presenter\presenter.c).
//
// Built with it: the open screen (Open_Build, open\open.c) and the whole
// edit screen (EditScreen_Build, edit_screen\edit_screen.c): the text (drawn by its box, with the
// editor), the Format panel, list of pictures, status line, and the preview -
// the slide (drawn by its box, with the view), what is over it (the caret,
// the boxes of its pieces and their corners, scroll bars, videos' controls),
// the caption, the small slides and the + - and the presentation
// (Present_Build, present\present_view.c): its slide, drawn by its box, and what is over it.
//
// The UI's events are what the screens' own input (EditScreen_Input, Open_Input)
// left: a click that took is eaten there. The hand-drawn parts that take
// clicks and the UI parts do not overlap, so neither gets the other's
// clicks; while the open screen is up, the edit screen's input does not run
// at all, and its UI boxes are built only to be seen.

// This frame's events of window as the UI's. Selects the UI's state first:
// the list is on UI_BuildArena, which is the selected state's, and lasts
// until the next UI_EndBuild. Another window's events are not this one's: a
// press in the presenter's window is at a place in that window.
PRIVATE UI_EventList
_UIBuild_EventsFromEvents(UI_State* ui_state, WM_Window window) {
   UI_SelectState(ui_state);

   UI_EventList ui_events = {0};
   for (WM_Event* event = FR_Events()->first; event != 0; event = event->next) {
      if (event->window.u64[0] != window.u64[0] && event->window.u64[0] != 0) {
         continue;
      }
      UI_EventKind kind = UI_EventKind_Null;
      switch (event->kind) {
         default: {
         } break;
         case WM_EventKind_Press: {
            kind = UI_EventKind_Press;
         } break;
         case WM_EventKind_Release: {
            kind = UI_EventKind_Release;
         } break;
         case WM_EventKind_MouseMove: {
            kind = UI_EventKind_MouseMove;
         } break;
         case WM_EventKind_Text: {
            kind = UI_EventKind_Text;
         } break;
         case WM_EventKind_Scroll: {
            // Not a sideways wheel: with Shift held the UI turns one into an
            // up and down one, and a touchpad sends a steady trickle of them
            // (the editor's frame.c).
            if (event->delta.y != 0) {
               kind = UI_EventKind_Scroll;
            }         } break;
      }

      UI_Event ui_event = zero_struct;
      ui_event.kind = kind;
      ui_event.key = event->key;
      ui_event.modifiers = event->modifiers;
      ui_event.string = event->character ? Str8From32(UI_BuildArena(), Str32(&event->character, 1)) : Str8Zero();
      ui_event.pos = event->pos;
      ui_event.timestamp_us = event->timestamp_us;
      ui_event.delta_2f32 = event->delta;
      UI_EventListPush(UI_BuildArena(), &ui_events, &ui_event);
   }

   return ui_events;
}

// What boxes built with UIBuild_RectBox and UIBuild_Edge are kept inside,
// while there is one (UIBuild_BeginClip).
global B32     _uibuild_has_clip;
global Rng2F32 _uibuild_clip;

void
UIBuild_BeginClip(Rng2F32 rect) {
   _uibuild_has_clip = 1;
   _uibuild_clip = rect;
}

void
UIBuild_EndClip(void) {
   _uibuild_has_clip = 0;
}

PRIVATE UI_Box*
_UIBuild_RectBoxV(UI_BoxFlags flags, Rng2F32 rect, char* fmt, va_list args) {
   if (_uibuild_has_clip) {
      // What of it is inside: nothing, for one that is all outside.
      rect = Intersect2F32(rect, _uibuild_clip);
      if (rect.max.x <= rect.min.x || rect.max.y <= rect.min.y) {
         rect = R2F32P(0, 0, 0, 0);
      }
   }
   Temp    scratch = ScratchBegin(0, 0);
   String8 key = PushStr8FV(scratch.arena, fmt, args);
   // A box's fixed place is from its parent's top left: the parent's rect is
   // this frame's if it was built here too, and the root's is the window's.
   Vec2F32 origin = UI_TopParent()->rect.p0;
   UI_SetNextRect(R2F32P(rect.min.x - origin.x, rect.min.y - origin.y, rect.max.x - origin.x, rect.max.y - origin.y));
   UI_Box* box = UI_BuildBoxFromString(flags, key);
   // The layout puts it at rect too, from its fixed place, but only at
   // UI_EndBuild: its signal would be asked of where it was last frame - a
   // frame behind a piece of the slide that has just moved.
   box->rect = rect;
   ScratchEnd(scratch);
   return box;
}

UI_Box*
UIBuild_RectBox(UI_BoxFlags flags, Rng2F32 rect, char* fmt, ...) {
   va_list args;
   va_start(args, fmt);
   UI_Box* box = _UIBuild_RectBoxV(flags, rect, fmt, args);
   va_end(args);
   return box;
}

typedef struct _UIBuild_Edge _UIBuild_Edge;
struct _UIBuild_Edge {
   Rng2F32 rect;
   F32     thick;
   B32     has_clip; // the build's clip when it was built: nothing is drawn outside it
   Rng2F32 clip;
};

// Drawn at the rect it was given, not the box's: the layout puts a box on
// whole pixels, and an outline around a piece of the slide is where the
// piece is, which is not.
PRIVATE void
_UIBuild_DrawEdge(UI_Box* box, void* user_data) {
   _UIBuild_Edge* edge = (_UIBuild_Edge*)user_data;
   Rng2F32   r = edge->rect;
   F32       t = edge->thick;
   Vec4F32   c = box->border_color;
   if (edge->has_clip) {
      Core_D_PushClip(edge->clip);
   }
   Core_D_Rect(R2F32P(r.min.x, r.min.y, r.max.x, r.min.y + t), R2F32P(0, 0, 1, 1), c);
   Core_D_Rect(R2F32P(r.min.x, r.max.y - t, r.max.x, r.max.y), R2F32P(0, 0, 1, 1), c);
   Core_D_Rect(R2F32P(r.min.x, r.min.y, r.min.x + t, r.max.y), R2F32P(0, 0, 1, 1), c);
   Core_D_Rect(R2F32P(r.max.x - t, r.min.y, r.max.x, r.max.y), R2F32P(0, 0, 1, 1), c);
   if (edge->has_clip) {
      Core_D_PopClip();
   }
}

UI_Box*
UIBuild_Edge(Rng2F32 rect, F32 thick, Vec4F32 color, char* fmt, ...) {
   va_list args;
   va_start(args, fmt);
   UI_Box* box = _UIBuild_RectBoxV(0, rect, fmt, args);
   va_end(args);
   // On the build arena: it is drawn after the build, and gone with it.
   _UIBuild_Edge* edge = PushArray(UI_BuildArena(), _UIBuild_Edge, 1);
   edge->rect = rect;
   edge->thick = thick;
   edge->has_clip = _uibuild_has_clip;
   edge->clip = _uibuild_clip;
   box->border_color = color;
   UI_BoxEquipCustomDraw(box, _UIBuild_DrawEdge, edge);
   return box;
}

F32
UIBuild_Scale(Vec2F32 window_dim) {
   return Clamp(1.0f, window_dim.y / 900.0f, 2.0f);
}

F32
UIBuild_FontSize(F32 px) {
   // As text.c's _Text_PointsFromPx: the UI hands its size to the same font
   // cache, which takes points, 72 to an inch where pixels are 96.
   return Max((F32)(S32)(px * 0.75f), 1.0f);
}

// Each icon's character in data\fonts\lucide.ttf (Lucide, ISC licence,
// data\fonts\lucide_LICENSE.txt) as UTF-8, its name in the font beside it.
PRIVATE String8 _uibuild_icon_texts[UIBuild_Icon_COUNT] = {
    [UIBuild_Icon_Copy] = Str8LitComp("\xEE\x82\x9E"), // copy
    [UIBuild_Icon_Cut] = Str8LitComp("\xEE\x85\x8E"), // scissors
    [UIBuild_Icon_Paste] = Str8LitComp("\xEE\x8F\xA8"), // clipboard-paste
    [UIBuild_Icon_Delete] = Str8LitComp("\xEE\x86\x8D"), // trash-2
    [UIBuild_Icon_Duplicate] = Str8LitComp("\xEE\x8F\xBD"), // copy-plus
    [UIBuild_Icon_Front] = Str8LitComp("\xEE\x93\xAF"), // bring-to-front
    [UIBuild_Icon_Back] = Str8LitComp("\xEE\x93\xB3"), // send-to-back
    [UIBuild_Icon_Arrange] = Str8LitComp("\xEE\x94\xAA"), // layers-2
    [UIBuild_Icon_Larger] = Str8LitComp("\xEE\x86\xB6"), // zoom-in
    [UIBuild_Icon_Smaller] = Str8LitComp("\xEE\x86\xB7"), // zoom-out
    [UIBuild_Icon_UsualSize] = Str8LitComp("\xEE\x8B\xAC"), // scaling
    [UIBuild_Icon_Bold] = Str8LitComp("\xEE\x81\x9D"), // bold
    [UIBuild_Icon_Code] = Str8LitComp("\xEE\x82\x93"), // code
    [UIBuild_Icon_Link] = Str8LitComp("\xEE\x84\x82"), // link
    [UIBuild_Icon_Bullets] = Str8LitComp("\xEE\x84\x86"), // list
    [UIBuild_Icon_Heading] = Str8LitComp("\xEE\x8E\x84"), // heading
    [UIBuild_Icon_Paragraph] = Str8LitComp("\xEE\x8E\xA3"), // pilcrow
    [UIBuild_Icon_Color] = Str8LitComp("\xEE\x87\x9D"), // palette
    [UIBuild_Icon_Align] = Str8LitComp("\xEE\x86\x82"), // align-center
    [UIBuild_Icon_RotateRight] = Str8LitComp("\xEE\x85\x89"), // rotate-cw
    [UIBuild_Icon_RotateLeft] = Str8LitComp("\xEE\x85\x88"), // rotate-ccw
    [UIBuild_Icon_Flip] = Str8LitComp("\xEE\x8D\x9D"), // flip-horizontal
    [UIBuild_Icon_Crop] = Str8LitComp("\xEE\x82\xAB"), // crop
    [UIBuild_Icon_Opacity] = Str8LitComp("\xEE\x96\x9C"), // blend
    [UIBuild_Icon_Background] = Str8LitComp("\xEE\x91\x8B"), // wallpaper
    [UIBuild_Icon_Picture] = Str8LitComp("\xEE\x83\xB6"), // image
    [UIBuild_Icon_Replace] = Str8LitComp("\xEE\x8F\x9B"), // replace
    [UIBuild_Icon_Video] = Str8LitComp("\xEE\x86\xA5"), // video
    [UIBuild_Icon_Rect] = Str8LitComp("\xEE\x85\xA7"), // square
    [UIBuild_Icon_Oval] = Str8LitComp("\xEE\x81\xB6"), // circle
    [UIBuild_Icon_Line] = Str8LitComp("\xEE\x94\x9D"), // slash
    [UIBuild_Icon_Arrow] = Str8LitComp("\xEE\x92\x90"), // move-right
    [UIBuild_Icon_Outline] = Str8LitComp("\xEE\x92\xB0"), // circle-dashed
    [UIBuild_Icon_NewSlide] = Str8LitComp("\xEE\x83\x89"), // file-plus
    [UIBuild_Icon_Board] = Str8LitComp("\xEE\x83\xBF"), // layout-grid
    [UIBuild_Icon_Lift] = Str8LitComp("\xEE\x91\x9B"), // arrow-up-to-line
    [UIBuild_Icon_PickAll] = Str8LitComp("\xEE\x87\x8B"), // box-select
    [UIBuild_Icon_PutBack] = Str8LitComp("\xEE\x8A\xA1"), // undo-2
    [UIBuild_Icon_Home] = Str8LitComp("\xEE\x83\xB5"), // home
    [UIBuild_Icon_Layout] = Str8LitComp("\xEE\x88\x87"), // layout-template
    [UIBuild_Icon_Later] = Str8LitComp("\xEE\x92\x8C"), // move-down
    [UIBuild_Icon_Sooner] = Str8LitComp("\xEE\x92\x91"), // move-up
    [UIBuild_Icon_Steps] = Str8LitComp("\xEE\x87\x91"), // list-ordered
    [UIBuild_Icon_Animate] = Str8LitComp("\xEE\x90\x92"), // sparkles
};

String8
UIBuild_IconText(UIBuild_Icon icon) {
   return (icon < UIBuild_Icon_COUNT) ? _uibuild_icon_texts[icon] : Str8Zero();
}

void
UIBuild_Begin(const App_State* app_state, UI_State* ui_state, WM_Window window, U64* last_frame_us) {
   Vec2F32      window_dim = Dim2F32(Core_WM_ClientRectFromWindow(window));
   UI_EventList ui_events = _UIBuild_EventsFromEvents(ui_state, window);
   // The colours, by tag. A box asks under the tags pushed with UI_ColorTag,
   // and the pattern with the most of them wins; a pattern counts only if
   // the box has all of its tags. The first part is the editor's palette
   // (ui_colors.h), for what the basic widgets ask for; the rest are the
   // slideshow's own colours, the ones its hand-drawn screens use.
   static UI_ThemePattern theme_patterns[] = {
       //  tags          slot                      colour
       {"", UI_ColorSlot_Text, {{0.84f, 0.86f, 0.90f, 1.00f}}},
       {"", UI_ColorSlot_Background, UI_BG_1},
       {"", UI_ColorSlot_Border, UI_TRANSPARENT},
       {"", UI_ColorSlot_Selection, UI_ACCENT_BG},
       {"", UI_ColorSlot_Cursor, UI_FG},
       {"selected", UI_ColorSlot_Background, UI_ACCENT_BG},
       {"weak", UI_ColorSlot_Text, UI_FG_WEAK},
       {"soft", UI_ColorSlot_Text, UI_FG_SOFT},
       {"error", UI_ColorSlot_Text, UI_ERROR},
       {"warning", UI_ColorSlot_Text, UI_WARNING},
       {"highlight", UI_ColorSlot_Text, UI_HIGHLIGHT},
       {"button", UI_ColorSlot_Background, UI_BG_4},
       {"button", UI_ColorSlot_Text, UI_FG},
       {"popup", UI_ColorSlot_Background, UI_BG_3},
       {"popup", UI_ColorSlot_Border, UI_LINE},
       {"menu", UI_ColorSlot_Background, UI_TRANSPARENT},
       {"scroll track", UI_ColorSlot_Background, UI_TRANSPARENT},
       {"scroll thumb", UI_ColorSlot_Background, {{1.00f, 1.00f, 1.00f, 0.18f}}},
       {"slider track", UI_ColorSlot_Background, {{1.00f, 1.00f, 1.00f, 0.25f}}},
       {"slider fill", UI_ColorSlot_Background, {{0.30f, 0.50f, 0.95f, 1.00f}}},
       {"slider knob", UI_ColorSlot_Background, {{1.00f, 1.00f, 1.00f, 1.00f}}},

       //- bgz: the slideshow's panels: the open screen (open\open.c), the
       // edit screen's Format panel and status line (edit_screen\edit_screen.c)
       {"backdrop", UI_ColorSlot_Background, {{0.00f, 0.00f, 0.00f, 0.60f}}}, // over what is behind the open screen
       {"panel", UI_ColorSlot_Background, {{0.11f, 0.115f, 0.135f, 1.00f}}},
       {"panel_bar", UI_ColorSlot_Background, {{0.16f, 0.17f, 0.20f, 1.00f}}}, // title, foot, status line
       {"header", UI_ColorSlot_Background, {{0.14f, 0.15f, 0.17f, 1.00f}}},    // the Format panel's
       {"header hot", UI_ColorSlot_Background, {{0.17f, 0.18f, 0.21f, 1.00f}}},
       {"row", UI_ColorSlot_Background, UI_TRANSPARENT},                       // a list's row: the panel shows through
       {"row hot", UI_ColorSlot_Background, {{1.00f, 1.00f, 1.00f, 0.07f}}},   // under the mouse
       {"dim", UI_ColorSlot_Text, {{0.84f, 0.86f, 0.90f, 0.55f}}},             // what a row is, hints, keys
       {"notice", UI_ColorSlot_Text, {{1.00f, 0.85f, 0.50f, 1.00f}}},          // App_Notice's
       {"vim command", UI_ColorSlot_Text, {{1.00f, 0.72f, 0.35f, 1.00f}}},     // the mode, in the edit screen's status line
       {"vim insert", UI_ColorSlot_Text, {{0.55f, 0.85f, 0.60f, 1.00f}}},
       {"vim visual", UI_ColorSlot_Text, {{0.60f, 0.65f, 1.00f, 1.00f}}},
       {"deck", UI_ColorSlot_Text, {{1.00f, 0.80f, 0.40f, 1.00f}}},            // a deck to open
       {"folder", UI_ColorSlot_Text, {{0.55f, 0.75f, 1.00f, 1.00f}}},
       {"action", UI_ColorSlot_Text, {{0.60f, 0.85f, 0.60f, 1.00f}}},          // Browse, New deck, Present
       {"syntax", UI_ColorSlot_Text, {{1.00f, 0.80f, 0.40f, 1.00f}}},          // a Format line, as it is written
       {"picture", UI_ColorSlot_Text, {{0.60f, 0.85f, 0.60f, 1.00f}}},         // a picture's name

       //- bgz: the edit screen's preview (edit_screen\edit_screen.c, caret\caret.c,
       // place\place.c, slide_video\slide_video.c). What is of the slide itself - the
       // caret, a piece's outline, the wash under the mouse, a block's scroll
       // bar - is in the slide's theme's colours instead, to show on it.
       {"focus", UI_ColorSlot_Border, {{0.26f, 0.60f, 1.00f, 1.00f}}},       // the box of the piece the cursor is in
       {"focus", UI_ColorSlot_Background, {{0.26f, 0.60f, 1.00f, 0.35f}}},   // what is selected, on the slide
       {"guide", UI_ColorSlot_Background, {{1.00f, 0.25f, 0.65f, 0.90f}}},   // what Shift lines a drag up with: no theme has it
       {"guide", UI_ColorSlot_Border, {{1.00f, 0.25f, 0.65f, 0.54f}}},       // and the box the line is from
       {"handle", UI_ColorSlot_Background, {{1.00f, 1.00f, 1.00f, 1.00f}}},  // inside a corner's handle
       {"strip", UI_ColorSlot_Background, {{0.00f, 0.00f, 0.00f, 0.62f}}},   // a video's controls: dark over any video
       {"strip", UI_ColorSlot_Text, {{1.00f, 1.00f, 1.00f, 0.95f}}},
       {"strip hot", UI_ColorSlot_Background, {{1.00f, 1.00f, 1.00f, 0.18f}}},
       {"strip muted", UI_ColorSlot_Text, {{1.00f, 1.00f, 1.00f, 0.50f}}},
       {"strip track", UI_ColorSlot_Background, {{1.00f, 1.00f, 1.00f, 0.25f}}},
       {"strip played", UI_ColorSlot_Background, {{1.00f, 1.00f, 1.00f, 0.95f}}},
       {"preview", UI_ColorSlot_Background, {{0.125f, 0.13f, 0.15f, 1.00f}}}, // around the slide
       {"divider", UI_ColorSlot_Background, {{0.00f, 0.00f, 0.00f, 0.50f}}},  // where the text ends and the preview begins
       {"thumb", UI_ColorSlot_Border, {{1.00f, 0.80f, 0.40f, 1.00f}}},        // the frame of the small slide showing
       {"thumb hot", UI_ColorSlot_Border, {{1.00f, 1.00f, 1.00f, 0.35f}}},    // and of one under the mouse
       {"add", UI_ColorSlot_Background, {{1.00f, 1.00f, 1.00f, 0.07f}}},      // the + that adds a slide
       {"add", UI_ColorSlot_Text, {{0.84f, 0.86f, 0.90f, 0.55f}}},
       {"add hot", UI_ColorSlot_Background, {{1.00f, 1.00f, 1.00f, 0.16f}}},
       {"add hot", UI_ColorSlot_Text, {{0.84f, 0.86f, 0.90f, 1.00f}}},

       //- bgz: the presentation's overlays (Present_Build): white on
       // dark panels, since they may be over a bright picture
       {"present", UI_ColorSlot_Text, {{1.00f, 1.00f, 1.00f, 0.90f}}},        // "No slides"
       {"present hint", UI_ColorSlot_Text, {{1.00f, 1.00f, 1.00f, 0.55f}}},
       {"present play", UI_ColorSlot_Background, {{1.00f, 1.00f, 1.00f, 0.50f}}}, // the bar that fills as a slide's turn runs out
       {"info", UI_ColorSlot_Background, {{0.00f, 0.00f, 0.00f, 0.55f}}},     // the slide's number
       {"info", UI_ColorSlot_Text, {{1.00f, 1.00f, 1.00f, 0.85f}}},
       {"notes", UI_ColorSlot_Background, {{0.02f, 0.02f, 0.03f, 0.86f}}},
       {"notes", UI_ColorSlot_Text, {{1.00f, 1.00f, 1.00f, 0.95f}}},
       {"notes none", UI_ColorSlot_Text, {{1.00f, 1.00f, 1.00f, 0.50f}}},     // a slide with no notes says how to add one
       {"notes next", UI_ColorSlot_Text, {{1.00f, 0.85f, 0.50f, 0.90f}}},     // what comes next
       {"keys", UI_ColorSlot_Background, {{0.02f, 0.02f, 0.03f, 0.88f}}},     // the list of keys
       {"keys", UI_ColorSlot_Text, {{1.00f, 1.00f, 1.00f, 0.95f}}},
       {"keys what", UI_ColorSlot_Text, {{1.00f, 1.00f, 1.00f, 0.70f}}},
       {"notice", UI_ColorSlot_Background, {{0.00f, 0.00f, 0.00f, 0.75f}}},

       //- bgz: the presenter's window (presenter\presenter.c), all of it under
       // this tag
       {"presenter", UI_ColorSlot_Background, {{0.09f, 0.095f, 0.11f, 1.00f}}},
       {"presenter", UI_ColorSlot_Text, {{0.92f, 0.93f, 0.95f, 1.00f}}},
       {"presenter dim", UI_ColorSlot_Text, {{0.92f, 0.93f, 0.95f, 0.55f}}},
       {"presenter clock", UI_ColorSlot_Text, {{1.00f, 0.85f, 0.50f, 1.00f}}},
       {"presenter button", UI_ColorSlot_Background, {{1.00f, 1.00f, 1.00f, 0.10f}}},
       {"presenter button hot", UI_ColorSlot_Background, {{1.00f, 1.00f, 1.00f, 0.22f}}},
       {"presenter button off", UI_ColorSlot_Background, {{1.00f, 1.00f, 1.00f, 0.04f}}},
       {"presenter button off", UI_ColorSlot_Text, {{0.92f, 0.93f, 0.95f, 0.35f}}},
       {"presenter end", UI_ColorSlot_Background, {{1.00f, 1.00f, 1.00f, 0.04f}}}, // where the next slide would be, after the last
       {"presenter hot", UI_ColorSlot_Border, {{1.00f, 1.00f, 1.00f, 0.45f}}},     // the next slide's frame under the mouse
       {"presenter now", UI_ColorSlot_Border, {{1.00f, 0.85f, 0.50f, 1.00f}}},     // the bar under the small slide showing
       {"presenter thumb hot", UI_ColorSlot_Border, {{1.00f, 1.00f, 1.00f, 0.60f}}}, // and under one under the mouse
   };
   static UI_Theme theme = {theme_patterns, ArrayCount(theme_patterns)};

   // The UI's icons - scroll arrows, carets, check boxes, folders - are single
   // characters of Lucide, the icon font main.c loads, as UTF-8.
   UI_IconInfo icon_info = {0};
   icon_info.icon_font = app_state->ui_icon_font;
   icon_info.icon_kind_text_map[UI_IconKind_RightArrow] = Str8Lit("\xEE\x81\x89");
   icon_info.icon_kind_text_map[UI_IconKind_DownArrow] = Str8Lit("\xEE\x81\x82");
   icon_info.icon_kind_text_map[UI_IconKind_LeftArrow] = Str8Lit("\xEE\x81\x88");
   icon_info.icon_kind_text_map[UI_IconKind_UpArrow] = Str8Lit("\xEE\x81\x8A");
   icon_info.icon_kind_text_map[UI_IconKind_RightCaret] = Str8Lit("\xEE\x81\xAF");
   icon_info.icon_kind_text_map[UI_IconKind_DownCaret] = Str8Lit("\xEE\x81\xAD");
   icon_info.icon_kind_text_map[UI_IconKind_LeftCaret] = Str8Lit("\xEE\x81\xAE");
   icon_info.icon_kind_text_map[UI_IconKind_UpCaret] = Str8Lit("\xEE\x81\xB0");
   icon_info.icon_kind_text_map[UI_IconKind_CheckHollow] = Str8Lit("\xEE\x85\xA7");
   icon_info.icon_kind_text_map[UI_IconKind_CheckFilled] = Str8Lit("\xEE\x85\xAA");
   icon_info.icon_kind_text_map[UI_IconKind_WindowMinimize] = Str8Lit("\xEE\x84\x9C");
   icon_info.icon_kind_text_map[UI_IconKind_WindowMaximize] = Str8Lit("\xEE\x85\xA7");
   icon_info.icon_kind_text_map[UI_IconKind_WindowRestore] = Str8Lit("\xEE\x82\x9E");
   icon_info.icon_kind_text_map[UI_IconKind_WindowClose] = Str8Lit("\xEE\x86\xB2");
   icon_info.icon_kind_text_map[UI_IconKind_FolderClosed] = Str8Lit("\xEE\x83\x97");
   icon_info.icon_kind_text_map[UI_IconKind_FolderOpen] = Str8Lit("\xEE\x89\x87");
   icon_info.icon_kind_text_map[UI_IconKind_File] = Str8Lit("\xEE\x83\x80");

   // The time since the last build, for hover fades and scroll glides. A
   // long gap - the first frame, or a wait inside a drag of the window -
   // counts as one frame at 60 a second, so nothing jumps.
   U64 now_us = NowTimeUS();
   F32 dt = 1.0f / 60.0f;
   if (*last_frame_us != 0 && now_us - *last_frame_us < 250000) {
      dt = (F32)(now_us - *last_frame_us) / 1000000.0f;
   }
   *last_frame_us = now_us;

   // Hover and press come in fast, as raddebugger's do: the scroll bar's thumb
   // widens under the mouse by them (_UI_DrawScrollThumb). The rest is not
   // used here.
   UI_AnimationInfo animation_info = {0};
   animation_info.hot_animation_rate = 1.0f - PowF32(2.0f, -60.0f * dt);
   animation_info.active_animation_rate = animation_info.hot_animation_rate;
   // The events live on the build arena until UI_EndBuild: a copy of the list
   // head there too, which UI_BeginBuild keeps.
   UI_EventList* events = PushArray(UI_BuildArena(), UI_EventList, 1);
   *events = ui_events;
   UI_BeginBuild(window, events, &icon_info, &theme, &animation_info, dt, dt);

   // The slideshow's regular font, at the hand-drawn screens' text size
   // (15 pixels at UIBuild_Scale 1, as the edit screen's), and drawn as they
   // draw it (text.h's TXT_RASTER_FLAGS), so the two look alike side by
   // side. Panels push their own sizes and fonts where they differ.
   FNT_Tag font = app_state->fonts.regular;
   UI_PushFont(font);
   UI_PushFontSize(UIBuild_FontSize((F32)(S32)(15.0f * UIBuild_Scale(window_dim))));
   UI_PushTextRasterFlags(TXT_RASTER_FLAGS);
   UI_SetLabelFont(font, TXT_RASTER_FLAGS);

   // A ctx menu builds with the stack's bottom value, which is whatever was
   // last pushed on the empty stack. Pinned here, or a UI_PrefWidth(UI_Pct(..))
   // anywhere earlier in the frame makes the menu's root as wide as the window
   // (the editor's frame.c).
   UI_PushPrefWidth(UI_TopPrefWidth());
   UI_PushPrefHeight(UI_TopPrefHeight());
}

void
UIBuild_DrawTree(UI_State* ui_state) {
   for (UI_Box* box = UI_RootFromState(ui_state); !UI_BoxIsNil(box);) {
      UI_BoxRec rec = UI_BoxRecDfPost(box, &ui_nil_box);

      // Under the box, down and right of it, soft. raddebugger's sizes. Not
      // for an empty box: the UI's own ctx menu root always has the flag.
      if ((box->flags & UI_BoxFlag_DrawDropShadow) && box->rect.x1 > box->rect.x0 && box->rect.y1 > box->rect.y0) {
         Vec4F32 shadow_color = {{0, 0, 0, 0.40f}};

         // A box that is fading takes its shadow with it.
         if (box->flags & UI_BoxFlag_DrawBackground) {
            shadow_color.w *= Min(1.0f, box->background_color.w);
         }
         Rng2F32       shadow_rect = R2F32P(box->rect.x0 - 6, box->rect.y0 - 2, box->rect.x1 + 6, box->rect.y1 + 10);
         R_Rect2DInst* inst = Core_D_Rect(shadow_rect, R2F32(V2F32(0, 0), V2F32(1, 1)), shadow_color);
         inst->edge_softness = 12.0f;
         for EachEnumVal(Corner, corner) {
            inst->corner_radii[corner] = box->corner_radii[corner] + 6.0f;
         }
      }

      if (box->flags & UI_BoxFlag_DrawBackground) {
         R_Rect2DInst* inst = Core_D_Rect(box->rect, R2F32(V2F32(0, 0), V2F32(1, 1)), box->background_color);
         MemoryCopyArray(inst->corner_radii, box->corner_radii);
      }

      // A pixel outside the rect, so a rounded corner's is that much wider.
      if (box->flags & UI_BoxFlag_DrawBorder) {
         R_Rect2DInst* inst = Core_D_Rect(Pad2F32(box->rect, 1.0f), R2F32(V2F32(0, 0), V2F32(1, 1)), box->border_color);
         inst->border_thickness = 1.0f;
         for EachEnumVal(Corner, corner) {
            inst->corner_radii[corner] = box->corner_radii[corner] > 0 ? box->corner_radii[corner] + 1.0f : 0;
         }
      }

      if (box->flags & UI_BoxFlag_DrawText) {
         Vec2F32 text_pos = UI_BoxTextPosition(box);
         F32     max_x = box->rect.x1 - text_pos.x;
         FNT_Run ellipses_run = {0};
         Core_D_TruncatedFancyRunList(text_pos, &box->display_fruns, max_x, ellipses_run);
      }

      if (box->custom_draw != 0) {
         box->custom_draw(box, box->custom_draw_user_data);
      }

      // A UI_BoxFlag_Clip box keeps everything under it inside its rect, and
      // inside any clip above it. Pushed here, on the way down to its
      // children, and popped below once the walk has left them.
      if (box->flags & UI_BoxFlag_Clip) {
         Rng2F32 top_clip = Core_D_TopClip();
         Rng2F32 new_clip = box->rect;

         // A zero clip is "none", not a rect at the origin to intersect with.
         if (top_clip.x1 != 0 || top_clip.y1 != 0) {
            new_clip = Intersect2F32(new_clip, top_clip);
         }
         Core_D_PushClip(new_clip);
      }

      // Pop the clip of every box this step finishes: this one, unless it has
      // children still to draw (the last of them pops it), and each ancestor
      // the walk climbs out of - rec.pop_count of them.
      {
         S32 pop_idx = 0;
         for (UI_Box* b = box; !UI_BoxIsNil(b) && pop_idx <= rec.pop_count; b = b->parent) {
            pop_idx += 1;
            if (b == box && rec.push_count != 0) {
               continue;
            }
            if (b->flags & UI_BoxFlag_Clip) {
               Core_D_PopClip();
            }
         }
      }

      box = rec.next;
   }
}

//- bgz: words and tips, at a place of their own

void
UIBuild_Words(FNT_Tag font, F32 px, Vec2F32 top_left, Vec4F32 color, String8 words, char* fmt, ...) {
   Temp    scratch = ScratchBegin(0, 0);
   va_list args;
   va_start(args, fmt);
   String8 key = PushStr8FV(scratch.arena, fmt, args);
   va_end(args);
   // A little wider than the words: the UI cuts words that do not fit their
   // box short, and its measure can be a pixel over the font cache's.
   F32 w = Text_Width(font, px, words) + px;
   // A line's height: the UI puts the words in the middle of it, down, which
   // is where Text_Draw puts them from its top - to the pixel at most sizes,
   // a pixel higher at some.
   F32 top = top_left.y;
   F32 h = Text_LineHeight(font, px);
   UI_SetNextFont(font);
   UI_SetNextFontSize(UIBuild_FontSize(px));
   UI_SetNextTextColor(color);
   UI_SetNextTextPadding(0);
   UI_SetNextTextAlignment(UI_TextAlign_Left);
   UI_Box* box = UIBuild_RectBox(UI_BoxFlag_DrawText, R2F32P(top_left.x, top, top_left.x + w, top + h), "%S", key);
   UI_BoxEquipDisplayString(box, words);
   ScratchEnd(scratch);
}

void
UIBuild_Tip(FNT_Tag font, F32 px, F32 ui, Rng2F32 anchor, Rng2F32 bounds, String8 words) {
   Temp scratch = ScratchBegin(0, 0);
   F32  pad = (F32)(S32)Max(6.0f * ui, 3.0f);
   F32  line_h = Text_LineHeight(font, px);
   F32  max_w = Max(Dim2F32(bounds).x - pad * 4.0f, px * 4.0f);
   // Too long for the window: its end left out.
   String8 shown = words;
   if (Text_Width(font, px, shown) > max_w) {
      F32 room = max_w - Text_Width(font, px, Str8Lit("..."));
      U64 lo = 0;
      U64 hi = words.size;
      while (lo < hi) {
         U64 mid = (lo + hi + 1) / 2;
         if (Text_Width(font, px, Str8Prefix(words, mid)) <= room) {
            lo = mid;
         } else {
            hi = mid - 1;
         }
      }
      while (lo > 0 && lo < words.size && (words.str[lo] & 0xC0) == 0x80) {
         lo -= 1;
      }
      shown =PushStr8F(scratch.arena, "%S...", Str8Prefix(words, lo));
   }
   F32 w = (F32)(S32)(Text_Width(font, px, shown) + pad * 2.0f);
   F32 h = (F32)(S32)(line_h + pad * 2.0f);
   // Under what it is about, or over it where there is no room under it.
   F32 x = Clamp(bounds.min.x + pad, anchor.min.x, Max(bounds.max.x - w - pad, bounds.min.x + pad));
   F32 y = anchor.max.y + pad;
   if (y + h > bounds.max.y - pad) {
      y = anchor.min.y - pad - h;
   }
   Rng2F32 rect = R2F32P((F32)(S32)x, (F32)(S32)y, (F32)(S32)x + w, (F32)(S32)y + h);
   UIBuild_Words(font, px, V2F32(rect.min.x + pad, rect.min.y + pad), V4F32(0.93f, 0.93f, 0.93f, 1.0f), shown, "###tip words");
   UIBuild_Edge(rect, 1.0f, V4F32(1, 1, 1, 0.22f), "###tip edge");
   UI_SetNextBackgroundColor(V4F32(0.13f, 0.14f, 0.17f, 0.97f));
   UIBuild_RectBox(UI_BoxFlag_DrawBackground, rect, "###tip ground");
   ScratchEnd(scratch);
}
