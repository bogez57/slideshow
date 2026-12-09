////////////////////////////////
//~ bgz: view
//
// See view.h. Sizes are in page units until multiplied by the scale.

//- bgz: the page's measurements
// The margins are in view.h.
#define _VIEW_TITLE_PX       54.0f
#define _VIEW_BIG_TITLE_PX   76.0f // a slide that is only a title
#define _VIEW_BODY_PX        31.0f
#define _VIEW_HEADING_PX     36.0f
#define _VIEW_BULLET_INDENT  38.0f // per level, and from the bullet to its text
#define _VIEW_PICTURE_GUTTER 48.0f // between the body and a picture beside it

// How much of the theme's background is laid over a picture that is behind
// the words, so they can be read on it.
#define _VIEW_BEHIND_SCRIM 0.62f

//- bgz: colors
View_Colors
View_ColorsFromTheme(Deck_Theme theme) {
   View_Colors result = {0};
   switch (theme) {
      default:
      case Deck_Theme_Dark: {
         result.background = V4F32(0.05f, 0.05f, 0.06f, 1.0f);
         result.title = V4F32(1.00f, 1.00f, 1.00f, 1.0f);
         result.body = V4F32(0.88f, 0.89f, 0.92f, 1.0f);
         result.accent = V4F32(0.36f, 0.66f, 1.00f, 1.0f);
      } break;
      case Deck_Theme_Light: {
         result.background = V4F32(0.97f, 0.97f, 0.96f, 1.0f);
         result.title = V4F32(0.09f, 0.10f, 0.13f, 1.0f);
         result.body = V4F32(0.22f, 0.24f, 0.28f, 1.0f);
         result.accent = V4F32(0.10f, 0.45f, 0.90f, 1.0f);
      } break;
      case Deck_Theme_Blue: {
         result.background = V4F32(0.05f, 0.10f, 0.21f, 1.0f);
         result.title = V4F32(1.00f, 1.00f, 1.00f, 1.0f);
         result.body = V4F32(0.84f, 0.89f, 0.97f, 1.0f);
         result.accent = V4F32(1.00f, 0.78f, 0.30f, 1.0f);
      } break;
      case Deck_Theme_Paper: {
         result.background = V4F32(0.96f, 0.93f, 0.86f, 1.0f);
         result.title = V4F32(0.20f, 0.14f, 0.09f, 1.0f);
         result.body = V4F32(0.31f, 0.25f, 0.19f, 1.0f);
         result.accent = V4F32(0.74f, 0.30f, 0.14f, 1.0f);
      } break;
   }
   return result;
}

// color, showing through by alpha as well as by its own.
PRIVATE Vec4F32
_View_Faded(Vec4F32 color, F32 alpha) {
   color.w *= alpha;
   return color;
}

//- bgz: animations (deck's @animate)
View_Motion
View_MotionNone(void) {
   View_Motion result = {0};
   result.alpha = 1.0f;
   result.zoom = 1.0f;
   result.wipe = R2F32P(0, 0, 1, 1);
   return result;
}

void
View_MotionsNone(View_Motions* motions) {
   motions->title = View_MotionNone();
   for (U64 i = 0; i < ArrayCount(motions->boxes); i += 1) {
      motions->boxes[i] = View_MotionNone();
   }
   for (U64 i = 0; i < ArrayCount(motions->pictures); i += 1) {
      motions->pictures[i] = View_MotionNone();
   }
}

View_Motion*
View_MotionOf(View_Motions* motions, Deck_PlaceKind kind, U64 idx) {
   View_Motion* result = 0;
   if (kind == Deck_PlaceKind_Picture && idx < ArrayCount(motions->pictures)) {
      result = &motions->pictures[idx];
   } else if (kind == Deck_PlaceKind_Text && idx < ArrayCount(motions->boxes)) {
      result = &motions->boxes[idx];
   } else if (kind == Deck_PlaceKind_Title) {
      result = &motions->title;
   }
   return result;
}

void
View_MotionAdd(View_Motion* motion, Deck_Anim* anim, F32 t) {
   t = Clamp(0.0f, t, 1.0f);
   F32 away = 1.0f - t;
   switch (anim->effect) {
   default:
   case Deck_AnimEffect_Fade: {
      motion->alpha *= t;
   } break;
   case Deck_AnimEffect_Fly: {
      // From a page's width or height away on its side: off the page.
      switch (anim->side) {
      default:
      case Deck_Side_Left: motion->fly.x -= away; break;
      case Deck_Side_Right: motion->fly.x += away; break;
      case Deck_Side_Top: motion->fly.y -= away; break;
      case Deck_Side_Bottom: motion->fly.y += away; break;
      }
   } break;
   case Deck_AnimEffect_Zoom: {
      motion->zoom *= t;
   } break;
   case Deck_AnimEffect_Wipe: {
      // Shown from its side across.
      switch (anim->side) {
      default:
      case Deck_Side_Left: motion->wipe.max.x = Min(motion->wipe.max.x, t); break;
      case Deck_Side_Right: motion->wipe.min.x = Max(motion->wipe.min.x, away); break;
      case Deck_Side_Top: motion->wipe.max.y = Min(motion->wipe.max.y, t); break;
      case Deck_Side_Bottom: motion->wipe.min.y = Max(motion->wipe.min.y, away); break;
      }
   } break;
   }
}

F32
View_AnimRate(Deck_AnimSpeed speed, F32 dt) {
   // Half of what is left each half_life: VIEW_ANIM_DONE of the way, all but
   // a fiftieth, is 5.64 of them (2 to the 5.64 is 50).
   F32 seconds = (speed == Deck_AnimSpeed_Slow) ? 0.8f : (speed == Deck_AnimSpeed_Fast) ? 0.2f : 0.4f;
   F32 half_life = seconds / 5.64f;
   return 1.0f - PowF32(2.0f, -dt / half_life);
}

// rect as motion has it: made larger or smaller about middle, then moved.
PRIVATE Rng2F32
_View_MovedAbout(Rng2F32 rect, Vec2F32 middle, F32 zoom, View_Motion* motion, Rng2F32 page) {
   Vec2F32 off = V2F32(motion->fly.x * Dim2F32(page).x, motion->fly.y * Dim2F32(page).y);
   if (zoom != 1.0f) {
      rect = R2F32P(middle.x + (rect.min.x - middle.x) * zoom, middle.y + (rect.min.y - middle.y) * zoom,
                    middle.x + (rect.max.x - middle.x) * zoom, middle.y + (rect.max.y - middle.y) * zoom);
   }
   return R2F32P(rect.min.x + off.x, rect.min.y + off.y, rect.max.x + off.x, rect.max.y + off.y);
}

PRIVATE Rng2F32
_View_Moved(Rng2F32 rect, View_Motion* motion, Rng2F32 page) {
   Vec2F32 middle = V2F32((rect.min.x + rect.max.x) * 0.5f, (rect.min.y + rect.max.y) * 0.5f);
   return _View_MovedAbout(rect, middle, motion->zoom, motion, page);
}

// What of a piece drawn at rect - moved already - shows, within the clip
// there is: the part a wipe leaves of rect, and only the page once it is
// moved, so it comes in from the page's edge and not from the window's.
PRIVATE Rng2F32
_View_MotionClip(Rng2F32 rect, View_Motion* motion, Rng2F32 page) {
   Rng2F32 result = Core_D_TopClip();
   Rng2F32 wipe = motion->wipe;
   if (wipe.min.x > 0 || wipe.min.y > 0 || wipe.max.x < 1 || wipe.max.y < 1) {
      Vec2F32 dim = Dim2F32(rect);
      result = Intersect2F32(result, R2F32P(rect.min.x + dim.x * wipe.min.x, rect.min.y + dim.y * wipe.min.y,
                                            rect.min.x + dim.x * wipe.max.x, rect.min.y + dim.y * wipe.max.y));
   }
   if (motion->fly.x != 0 || motion->fly.y != 0) {
      result = Intersect2F32(result, page);
   }
   return result;
}

// Words drawn larger or smaller come at a sixteenth of their size at a
// time: every size is a size more for the font cache to keep.
PRIVATE F32
_View_TextZoom(View_Motion* motion) {
   F32 result = motion->zoom;
   if (result != 1.0f) {
      result = (F32)(S32)(result * 16.0f + 0.5f) / 16.0f;
   }
   return result;
}

F32
View_ScaleFromDim(Vec2F32 dim) {
   F32 result = Min(dim.x / VIEW_PAGE_W, dim.y / VIEW_PAGE_H);
   return result;
}

Rng2F32
View_PageRectFromRect(Rng2F32 rect) {
   Vec2F32 dim = Dim2F32(rect);
   F32     scale = View_ScaleFromDim(dim);
   F32     x = rect.min.x + (dim.x - VIEW_PAGE_W * scale) * 0.5f;
   F32     y = rect.min.y + (dim.y - VIEW_PAGE_H * scale) * 0.5f;
   return R2F32P(x, y, x + VIEW_PAGE_W * scale, y + VIEW_PAGE_H * scale);
}

// Where a picture that could not be loaded would have been: a box, with the
// file's name, so a wrong path can be seen and read.
PRIVATE void
_View_DrawMissingPicture(const Text_Fonts* fonts, View_Colors* colors, String8 path, Rng2F32 rect, F32 scale, F32 alpha) {
   Vec2F32 dim = Dim2F32(rect);
   if (dim.x > 0 && dim.y > 0) {
      Core_D_Rect(rect, R2F32P(0, 0, 1, 1), _View_Faded(colors->body, 0.07f * alpha));

      String8 lines[] = {Str8Lit("Picture not found"), Str8SkipLastSlash(path)};
      F32     px = 22.0f * scale;
      F32     line_height = Text_LineHeight(fonts->regular, px);
      F32     y = rect.min.y + (dim.y - line_height * (F32)ArrayCount(lines)) * 0.5f;
      for (U64 i = 0; i < ArrayCount(lines); i += 1) {
         F32 w = Text_Width(fonts->regular, px, lines[i]);
         Text_Draw(fonts->regular, px, V2F32(rect.min.x + (dim.x - w) * 0.5f, y), _View_Faded(colors->body, 0.6f * alpha), lines[i]);
         y += line_height;
      }
   }
}

// Where something of size, in pixels, goes in rect as large as fits with
// its shape kept, in the middle. Nothing of a rect - all zero - for a size
// or a rect with none.
PRIVATE Rng2F32
_View_FitSize(Vec2F32 size, Rng2F32 rect) {
   Rng2F32 result = {0};
   Vec2F32 rect_dim = Dim2F32(rect);
   F32     image_w = size.x;
   F32     image_h = size.y;

   if (rect_dim.x > 0 && rect_dim.y > 0 && image_w > 0 && image_h > 0) {
      F32 scale = Min(rect_dim.x / image_w, rect_dim.y / image_h);
      F32 w = image_w * scale;
      F32 h = image_h * scale;
      F32 x = rect.min.x + (rect_dim.x - w) * 0.5f;
      F32 y = rect.min.y + (rect_dim.y - h) * 0.5f;
      result = R2F32P(x, y, x + w, y + h);
   }
   return result;
}

// Where View_DrawImageFit draws the image in rect.
PRIVATE Rng2F32
_View_FitRect(Image_Image* image, Rng2F32 rect) {
   return _View_FitSize(V2F32((F32)image->size.x, (F32)image->size.y), rect);
}

//- bgz: a picture's @crop, @rotate and @flip (deck.h)
//
// A still picture's pixels are turned when it is decoded (image's
// Image_LoadFromPath): its texture is the picture as it is shown, but for
// the mirror. Its @crop is in parts of the file, so it is turned the same
// way to say which part of the texture shows. A mirror is the source rect
// drawn with its sides the other way round, which the renderer takes as it
// is: its left edge drawn at the right.

// The part of the picture's texture it shows, in the texture's own pixels.
PRIVATE Rng2F32
_View_PictureSrc(Deck_Picture* picture) {
   F32     w = (F32)picture->image.size.x;
   F32     h = (F32)picture->image.size.y;
   Rng2F32 crop = picture->has_crop ? picture->crop : R2F32P(0, 0, 1, 1);
   U32     turns = picture->image.turns;
   Vec2F32 a = Deck_TurnedFromFile(crop.min, turns);
   Vec2F32 b = Deck_TurnedFromFile(crop.max, turns);
   crop = R2F32P(Min(a.x, b.x), Min(a.y, b.y), Max(a.x, b.x), Max(a.y, b.y));
   return R2F32P(crop.min.x * w, crop.min.y * h, crop.max.x * w, crop.max.y * h);
}

// A source rect with its sides swapped for the picture's @flip.
PRIVATE Rng2F32
_View_Mirrored(Deck_Picture* picture, Rng2F32 src) {
   if (picture->has_flip && picture->flip_x) {
      F32 swap = src.min.x;
      src.min.x = src.max.x;
      src.max.x = swap;
   }
   if (picture->has_flip && picture->flip_y) {
      F32 swap = src.min.y;
      src.min.y = src.max.y;
      src.max.y = swap;
   }
   return src;
}

// How large it is as it is shown, in the texture's pixels.
PRIVATE Vec2F32
_View_PictureSize(Deck_Picture* picture) {
   return Dim2F32(_View_PictureSrc(picture));
}

// The picture, as it is shown, as large as fits in rect: where it went.
PRIVATE Rng2F32
_View_DrawPictureFit(Deck_Picture* picture, Rng2F32 rect, F32 alpha) {
   Rng2F32 fit = _View_FitSize(_View_PictureSize(picture), rect);
   if (fit.max.x > fit.min.x) {
      Core_D_Img(fit, _View_Mirrored(picture, _View_PictureSrc(picture)), picture->image.texture, V4F32(1, 1, 1, alpha));
   }
   return fit;
}

// The picture, as it is shown, filling rect with its shape kept: what does
// not fit, at the sides or at the top and bottom, is left out - an equal
// part at each.
PRIVATE void
_View_DrawPictureFill(Deck_Picture* picture, Rng2F32 rect, F32 alpha) {
   Vec2F32 rect_dim = Dim2F32(rect);
   Vec2F32 size = _View_PictureSize(picture);
   if (rect_dim.x > 0 && rect_dim.y > 0 && size.x > 0 && size.y > 0) {
      F32 scale = Max(rect_dim.x / size.x, rect_dim.y / size.y);
      // The part of each way that shows.
      F32     part_x = rect_dim.x / (size.x * scale);
      F32     part_y = rect_dim.y / (size.y * scale);
      Rng2F32 src = _View_PictureSrc(picture);
      Vec2F32 src_dim = Dim2F32(src);
      F32     cut_x = src_dim.x * (1.0f - part_x) * 0.5f;
      F32     cut_y = src_dim.y * (1.0f - part_y) * 0.5f;
      src = R2F32P(src.min.x + cut_x, src.min.y + cut_y, src.max.x - cut_x, src.max.y - cut_y);
      Core_D_Img(rect, _View_Mirrored(picture, src), picture->image.texture, V4F32(1, 1, 1, alpha));
   }
}

void
View_DrawImageFit(Image_Image* image, Rng2F32 rect, F32 alpha) {
   Rng2F32 fit = _View_FitRect(image, rect);
   if (fit.max.x > fit.min.x) {
      // The source rect is in the image's own pixels.
      Core_D_Img(fit, R2F32P(0, 0, (F32)image->size.x, (F32)image->size.y), image->texture, V4F32(1, 1, 1, alpha));
   }
}

PRIVATE void
_View_PushHit(Arena* arena, View_HitList* hits, Rng2F32 rect, Rng1U64 text_range) {
   if (hits != 0 && rect.max.x > rect.min.x && rect.max.y > rect.min.y) {
      View_Hit* hit = PushArray(arena, View_Hit, 1);
      hit->rect = rect;
      hit->text_range = text_range;
      SLLQueuePush(hits->first, hits->last, hit);
      hits->count += 1;
   }
}

// Whose runs of letters are being drawn, for View_HitList's runs: the
// title's or a block's, and where in the deck's text the first letter of
// the text being drawn is.
typedef struct _View_RunsOf _View_RunsOf;
struct _View_RunsOf {
   View_HitList*  hits;
   Deck_PlaceKind kind;
   U64            idx;
   U64            text_pos;
};

// letters is a part of text, drawn at x, y in font at px. Nothing with
// runs_of 0, or no hits to add to.
PRIVATE void
_View_PushRun(Arena* arena, _View_RunsOf* runs_of, FNT_Tag font, F32 px, String8 text, String8 letters, F32 x, F32 y, F32 width) {
   if (runs_of != 0 && runs_of->hits != 0) {
      View_Run* run = PushArray(arena, View_Run, 1);
      U64       start = runs_of->text_pos + ((letters.size != 0) ? (U64)(letters.str - text.str) : 0);
      run->rect = R2F32P(x, y, x + width, y + Text_LineHeight(font, px));
      run->text_range = R1U64(start, start + letters.size);
      run->font = font;
      run->px = px;
      run->kind = runs_of->kind;
      run->idx = runs_of->idx;
      SLLQueuePush(runs_of->hits->first_run, runs_of->hits->last_run, run);
      runs_of->hits->run_count += 1;
   }
}

// A piece of a link's words, drawn at rect: one more piece of the link
// pushed last on the same line makes that one longer. address is a part of
// text. Nothing with runs_of 0, or no hits to add to.
PRIVATE void
_View_PushLink(_View_RunsOf* runs_of, String8 text, String8 address, Rng2F32 rect) {
   if (runs_of == 0 || runs_of->hits == 0) {
      return;
   }
   View_HitList* hits = runs_of->hits;
   U64           start = runs_of->text_pos + (U64)(address.str - text.str);
   View_Link*    last = (hits->link_count != 0) ? &hits->links[hits->link_count - 1] : 0;
   if (last != 0 && last->address_range.min == start && last->rect.min.y == rect.min.y) {
      last->rect.max.x = Max(last->rect.max.x, rect.max.x);
   } else if (hits->link_count < VIEW_MAX_LINKS) {
      View_Link* link = &hits->links[hits->link_count];
      hits->link_count += 1;
      MemoryZeroStruct(link);
      link->rect = rect;
      link->address_range = R1U64(start, start + address.size);
      if (address.size <= VIEW_LINK_ADDRESS_MAX) {
         MemoryCopy(link->address, address.str, address.size);
         link->address_size = address.size;
      }
   }
}

S64
View_LinkAt(View_Link* links, U64 link_count, Vec2F32 pos) {
   S64 result = -1;
   for (U64 i = 0; i < link_count && result < 0; i += 1) {
      if (Contains2F32(links[i].rect, pos)) {
         result = (S64)i;
      }
   }
   return result;
}

// How far across the room it has a line's left end is, as a part of what
// the line leaves of it: by a Deck_Align, which is what the "centered" of
// the functions below is - 0 against the left, as it was when it was only
// whether to put lines in the middle.
PRIVATE F32
_View_AlignT(B32 centered) {
   F32 result = (centered == Deck_Align_Right) ? 1.0f : (centered == Deck_Align_Center) ? 0.5f : 0.0f;
   return result;
}

// Lines of wrapped text from top down, each starting at x. Returns the y
// under the last. With do_draw 0 nothing is drawn: it only measures.
// centered puts each line in the middle of max_width. widest_out, if not 0,
// gets the width of the widest line drawn. runs_of, if not 0, is given a
// run for each line drawn.
PRIVATE F32
_View_Lines(Arena* arena, FNT_Tag font, F32 px, String8 text, F32 x, F32 y, F32 max_width, Vec4F32 color, B32 do_draw,
            B32 centered, F32* widest_out, _View_RunsOf* runs_of) {
   F32         line_height = Text_LineHeight(font, px);
   String8List lines = Text_Wrap(arena, font, px, text, max_width);
   F32         widest = 0;

   for (String8Node* node = lines.first; node != 0; node = node->next) {
      if (do_draw) {
         F32 line_w = (centered || widest_out != 0 || runs_of != 0) ? Text_Width(font, px, node->string) : 0;
         // Centered: each line in the middle of the width it could have had.
         F32 line_x = centered ? x + (max_width - line_w) * _View_AlignT(centered) : x;
         Text_Draw(font, px, V2F32(line_x, y), color, node->string);
         _View_PushRun(arena, runs_of, font, px, text, node->string, line_x, y, line_w);
         widest = Max(widest, line_w);
      }
      y += line_height;
   }

   if (widest_out != 0) {
      *widest_out = widest;
   }
   return y;
}

////////////////////////////////
//~ bgz: words in bold and in code
//
// In a paragraph or a bullet:
//
//    **these words**   are drawn bold
//    `these`           in the font with every letter the same width, on a
//                      faint box, as code is written. Inside, ** is only **
//    {red 1.5:these}   in a colour and at a size of their own (deck.h's
//                      Deck_SpanOpenAt). A line with larger words in it is
//                      as tall as they need. In a title or a heading too,
//                      whose words are bold without marks
//    [these](address)  a link (deck.h's Deck_LinkOpenAt): in the theme's
//                      accent colour, unless they have one of their own,
//                      and underlined, across the spaces between its
//                      words. Where they are drawn goes in View_HitList's
//                      links
//
// The marks themselves are not drawn. One with no partner later in the line
// is not a mark: it is drawn as written.

enum {
   _View_Style_Bold = (1 << 0),
   _View_Style_Code = (1 << 1),
};

// A run of letters drawn alike, with no space in it. A word is one, or
// several end to end where the look changes inside it.
typedef struct _View_Piece _View_Piece;
struct _View_Piece {
   _View_Piece* next;
   String8      text;          // a part of the item's own text
   U32          style;
   U32          spaces_before; // 0: it goes on from the piece before, and is never parted from it
   U32          code_span;     // code: which `...` it is in, counted from 1. 0: not code
   F32          pad_before;    // code: room inside its box before the letters, at the start of a span
   F32          width;         // the letters', with the room before and after them
   B32          has_color;     // a colour of their own ({red:...})
   Vec4F32      color;
   F32          scale;         // a size of their own, as a part of the line's. 1: the line's
   U32          link_span;     // a link's words: which [...](...) it is in, counted from 1. 0: none
   String8      link_address;  // a part of the item's own text
};

typedef struct _View_PieceList _View_PieceList;
struct _View_PieceList {
   _View_Piece* first;
   _View_Piece* last;
};

PRIVATE B32
_View_HasLater(String8 text, U64 from, String8 mark) {
   B32 result = 0;
   for (U64 i = from; i + mark.size <= text.size; i += 1) {
      if (MemoryMatch(text.str + i, mark.str, mark.size)) {
         result = 1;
         break;
      }
   }
   return result;
}

PRIVATE FNT_Tag
_View_FontFromStyle(const Text_Fonts* fonts, U32 style) {
   FNT_Tag result = fonts->regular;
   if (style & _View_Style_Code) {
      result = fonts->mono;
   } else if (style & _View_Style_Bold) {
      result = fonts->bold;
   }
   return result;
}

// The room inside a code box, before and after its letters, as a part of the
// text's size.
#define _View_CodePad 0.18f

// Code is a little smaller: the letters of that font are wide.
PRIVATE F32
_View_PxFromStyle(U32 style, F32 px) {
   return (style & _View_Style_Code) ? px * 0.9f : px;
}

// base_style: what the words are with no marks around them - bold, for a
// title or a heading.
PRIVATE _View_PieceList
_View_PiecesFromText(Arena* arena, const Text_Fonts* fonts, F32 px, String8 text, U32 base_style) {
   _View_PieceList result = {0};

   U32 style = base_style;
   U32 spaces = 0;
   U64 piece_start = 0;
   B32 in_piece = 0;
   B32 is_first = 1;
   U32 code_span = 0;
   // The {...:words} the letters are in, if any.
   B32       in_span = 0;
   Deck_Span span = {0};
   // The [words](address) the letters are in, if any.
   U32       link_span = 0;
   B32       in_link = 0;
   Deck_Link link = {0};

   // One past the end is gone through too, as a space: it ends the last
   // piece.
   for (U64 i = 0; i <= text.size;) {
      U8        c = (i < text.size) ? text.str[i] : ' ';
      U32       new_style = style;
      B32       new_in_span = in_span;
      Deck_Span new_span = span;
      B32       new_in_link = in_link;
      U64       skip = 0; // the length of a mark here. 0: a letter or a space

      if (i < text.size) {
         if (in_link && i == link.words_end) {
            // The ](address) after its words.
            new_in_link = 0;
            skip = link.end - i;
         } else if (c == '[' && !(style & _View_Style_Code) && !in_link) {
            skip = Deck_LinkOpenAt(text, i, &link);
            new_in_link = (skip != 0);
            link_span += new_in_link;
         } else if (c == '`') {
            if (style & _View_Style_Code) {
               new_style &= ~_View_Style_Code;
               skip = 1;
            } else if (_View_HasLater(text, i + 1, Str8Lit("`"))) {
               new_style |= _View_Style_Code;
               skip = 1;
               code_span += 1;
            }
         } else if (c == '*' && !(style & _View_Style_Code) && i + 1 < text.size && text.str[i + 1] == '*') {
            if (style & _View_Style_Bold) {
               new_style &= ~_View_Style_Bold;
               skip = 2;
            } else if (_View_HasLater(text, i + 2, Str8Lit("**"))) {
               new_style |= _View_Style_Bold;
               skip = 2;
            }
         } else if (c == '{' && !(style & _View_Style_Code) && !in_span) {
            skip = Deck_SpanOpenAt(text, i, &new_span);
            new_in_span = (skip != 0);
         } else if (c == '}' && !(style & _View_Style_Code) && in_span) {
            MemoryZeroStruct(&new_span);
            new_in_span = 0;
            skip = 1;
         }
      }

      B32 is_space = (skip == 0 && c == ' ');
      if (in_piece && (is_space || skip != 0)) {
         _View_Piece* piece = PushArray(arena, _View_Piece, 1);
         piece->text = Str8Substr(text, R1U64(piece_start, i));
         piece->style = style;
         piece->spaces_before = is_first ? 0 : spaces;
         piece->code_span = (style & _View_Style_Code) ? code_span : 0;
         piece->has_color = in_span && span.has_color;
         piece->color = span.color;
         piece->scale = (in_span && span.has_size) ? span.size : 1.0f;
         piece->link_span = in_link ? link_span : 0;
         piece->link_address = in_link ? link.address : Str8Zero();
         piece->width = Text_Width(_View_FontFromStyle(fonts, style), _View_PxFromStyle(style, px) * piece->scale, piece->text);
         SLLQueuePush(result.first, result.last, piece);
         in_piece = 0;
         is_first = 0;
         spaces = 0;
      }

      if (skip != 0) {
         style = new_style;
         in_span = new_in_span;
         span = new_span;
         in_link = new_in_link;
         i += skip;
      } else {
         if (is_space) {
            spaces += 1;
         } else if (!in_piece) {
            in_piece = 1;
            piece_start = i;
         }
         i += 1;
      }
   }

   // A code span's box reaches a little past its letters at each end, and that
   // room is part of the width, so the words beside it are not touched.
   F32 pad = px * _View_CodePad;
   for (_View_Piece *piece = result.first, *prev = 0; piece != 0; prev = piece, piece = piece->next) {
      if (piece->code_span != 0) {
         if (prev == 0 || prev->code_span != piece->code_span) {
            piece->pad_before = pad;
            piece->width += pad;
         }
         if (piece->next == 0 || piece->next->code_span != piece->code_span) {
            piece->width += pad;
         }
      }
   }

   return result;
}

// As _View_Lines, for text that may have words in bold and in code. A run
// is given for each piece: every one as tall as the line, whatever its font.
// base_style: _View_Style_Bold for a title's or a heading's words, which
// are bold with no marks, and measured by the bold font.
PRIVATE F32
_View_RichLinesOf(Arena* arena, const Text_Fonts* fonts, View_Colors* colors, F32 px, String8 text, F32 x, F32 y, F32 max_width,
                  Vec4F32 color, F32 alpha, B32 do_draw, B32 centered, F32* widest_out, _View_RunsOf* runs_of, U32 base_style) {
   FNT_Tag         base_font = _View_FontFromStyle(fonts, base_style);
   F32             line_height = Text_LineHeight(base_font, px);
   F32             space_width = Text_Width(base_font, px, Str8Lit(" "));
   _View_PieceList pieces = _View_PiecesFromText(arena, fonts, px, text, base_style);
   F32             widest = 0;

   // A line at a time: first how many pieces go on it, then they are drawn.
   for (_View_Piece* line_first = pieces.first; line_first != 0;) {
      _View_Piece* line_end = line_first; // the first piece not on the line
      F32          line_w = 0;
      while (line_end != 0) {
         // A word: this piece and the ones that go on from it.
         F32          word_w = line_end->width;
         _View_Piece* word_end = line_end->next;
         while (word_end != 0 && word_end->spaces_before == 0) {
            word_w += word_end->width;
            word_end = word_end->next;
         }
         F32 gap_w = (line_end == line_first) ? 0 : space_width * (F32)line_end->spaces_before;
         // The first word of a line always goes on it.
         if (line_end != line_first && line_w + gap_w + word_w > max_width) {
            break;
         }
         line_w += gap_w + word_w;
         line_end = word_end;
      }

      // As tall as its largest words need: the line's own size, or more.
      F32 line_scale = 1.0f;
      for (_View_Piece* piece = line_first; piece != line_end; piece = piece->next) {
         line_scale = Max(line_scale, piece->scale);
      }
      F32 this_line_height = (line_scale > 1.0f) ? Text_LineHeight(base_font, px * line_scale) : line_height;

      if (do_draw) {
         // Every piece stands on one baseline, whatever its font and size:
         // the regular font's, at the size of the line's largest words. A
         // code box reaches from a little above a capital to a little under
         // the baseline, around the letters of the line.
         F32     baseline = Text_Baseline(base_font, px * line_scale);
         F32     cap_h = Text_CapHeight(base_font, px);
         F32     box_top = y + baseline - cap_h * 1.32f;
         F32     box_bottom = y + baseline + cap_h * 0.42f;
         Vec4F32 box_color = _View_Faded(colors->body, alpha * 0.13f);

         F32 piece_x = centered ? x + (max_width - line_w) * _View_AlignT(centered) : x;
         for (_View_Piece *piece = line_first, *prev = 0; piece != line_end; prev = piece, piece = piece->next) {
            // The space between two words of one piece of code is code too:
            // the box goes on under it, one box under them all.
            F32 box_x = piece_x;
            F32 prev_end_x = piece_x;
            if (prev != 0) {
               F32 gap_w = space_width * (F32)piece->spaces_before;
               piece_x += gap_w;
               if (piece->code_span == 0 || prev->code_span != piece->code_span) {
                  box_x = piece_x;
               }
            }

            FNT_Tag font = _View_FontFromStyle(fonts, piece->style);
            F32     piece_px = _View_PxFromStyle(piece->style, px) * piece->scale;
            F32     piece_y = y + baseline - Text_Baseline(font, piece_px);
            if (piece->code_span != 0) {
               Core_D_Rect(R2F32P(box_x, box_top, piece_x + piece->width, box_bottom), R2F32P(0, 0, 1, 1), box_color);
            }
            Vec4F32 piece_color = piece->has_color   ? _View_Faded(piece->color, alpha)
                                  : piece->link_span ? _View_Faded(colors->accent, alpha)
                                                     : color;
            Text_Draw(font, piece_px, V2F32(piece_x + piece->pad_before, piece_y), piece_color, piece->text);
            F32 letters_w = Text_Width(font, piece_px, piece->text);
            if (piece->link_span != 0) {
               // From the end of the piece before, when that is of the same
               // link: under the space between its words too.
               B32 goes_on = (prev != 0 && prev->link_span == piece->link_span);
               F32 line_x = goes_on ? prev_end_x : piece_x + piece->pad_before;
               F32 line_end_x = piece_x + piece->pad_before + letters_w;
               F32 thick = Max(1.0f, (F32)(S32)(piece_px * 0.06f));
               F32 line_y = (F32)(S32)(y + baseline + thick * 1.5f);
               Core_D_Rect(R2F32P(line_x, line_y, line_end_x, line_y + thick), R2F32P(0, 0, 1, 1), piece_color);
               _View_PushLink(runs_of, text, piece->link_address, R2F32P(line_x, y, line_end_x, y + this_line_height));
            }
            if (runs_of != 0 && runs_of->hits != 0) {
               _View_PushRun(arena, runs_of, font, piece_px, text, piece->text, piece_x + piece->pad_before, y, letters_w);
               // As tall as the line, not as its own font.
               runs_of->hits->last_run->rect.max.y = y + this_line_height;
            }
            piece_x += piece->width;
         }
         widest = Max(widest, line_w);
      }

      y += this_line_height;
      line_first = line_end;
   }

   if (widest_out != 0) {
      *widest_out = widest;
   }
   return y;
}

PRIVATE F32
_View_RichLines(Arena* arena, const Text_Fonts* fonts, View_Colors* colors, F32 px, String8 text, F32 x, F32 y, F32 max_width,
                Vec4F32 color, F32 alpha, B32 do_draw, B32 centered, F32* widest_out, _View_RunsOf* runs_of) {
   return _View_RichLinesOf(arena, fonts, colors, px, text, x, y, max_width, color, alpha, do_draw, centered, widest_out, runs_of, 0);
}

// 1 if the text may have words with a look of their own in it ({red:...}),
// or a link: a title or a heading is then drawn a piece at a time, as a
// paragraph is.
PRIVATE B32
_View_MayHaveSpans(String8 text) {
   B32 result = 0;
   for (U64 i = 0; i < text.size && !result; i += 1) {
      result = (text.str[i] == '{' || text.str[i] == '[');
   }
   return result;
}

// The items of one block of the slide's body - its box_idx-th - from rect's
// top left down, no wider than rect, at the block's own size if it has one
// (@size). Returns the y under the last. The caller clips: the hits given
// are only of what is inside shown, and the runs of everything. A line
// whose step (@step, the block's or its own) is past step takes its room
// and is not seen, with no hit, run or link.
PRIVATE F32
_View_Body(Arena* arena, const Text_Fonts* fonts, View_Colors* colors, Deck_Slide* slide, Deck_Box* box, U64 box_idx, Rng2F32 rect,
           Rng2F32 shown, F32 scale, F32 alpha, U32 step, View_HitList* hits) {
   // A Deck_Align: the block's own (@align), or the layout's.
   B32 box_centered = (B32)Deck_AlignOf(slide, &box->look);
   alpha *= box->look.has_opacity ? box->look.opacity : 1.0f; // @opacity
   F32 box_unit = scale * (box->look.has_size ? box->look.size : 1.0f);
   F32 y = rect.min.y;

   _View_RunsOf runs_of = {hits, Deck_PlaceKind_Text, box_idx, 0};
   U64          first_link = (hits != 0) ? hits->link_count : 0;

   // A colour of the block's own (@color) is the colour of all its words,
   // headings too - and of what is drawn from the words' colour, a code
   // box. The bullets' dots keep the theme's.
   View_Colors box_colors = *colors;
   Vec4F32     box_heading_color = colors->accent;
   Vec4F32     dot_color = colors->accent;
   if (box->look.has_color) {
      box_colors.body = box->look.color;
      box_heading_color = box->look.color;
   }

   Deck_Item* item = box->first_item;
   for (U64 item_idx = 0; item_idx < box->item_count && item != 0; item_idx += 1, item = item->next) {
      // A line's own size, colour and side (Deck_Item's look), where it
      // has them: else the block's.
      B32         centered = item->look.has_align ? (B32)item->look.align : box_centered;
      F32         unit = item->look.has_size ? scale * item->look.size : box_unit;
      View_Colors own_colors = box_colors;
      Vec4F32     heading_color = box_heading_color;
      if (item->look.has_color) {
         own_colors.body = item->look.color;
         heading_color = item->look.color;
      }
      colors = &own_colors;
      B32           is_in = (box->look.step <= step && item->step <= step);
      F32           item_alpha = is_in ? alpha : 0.0f;
      View_HitList* item_hits = is_in ? hits : 0;
      F32 body_px = _VIEW_BODY_PX * unit;
      F32 body_line_height = Text_LineHeight(fonts->regular, body_px);

      // Room between items: a little always, more where the file had an empty
      // line - and above a heading, which belongs to what is under it.
      if (item != box->first_item) {
         y += body_line_height * 0.30f;
         if (item->gap_before || item->kind == Deck_ItemKind_Heading) {
            y += body_line_height * 0.45f;
         }
      }

      // Where the item is drawn, for its hit: from its left - a bullet's dot
      // - to the end of its widest line.
      F32  item_x = rect.min.x;
      F32  item_y = y;
      F32  text_x = rect.min.x;
      F32  widest = 0;
      F32* widest_out = (hits != 0) ? &widest : 0;
      runs_of.text_pos = item->text_range.min;
      runs_of.hits = item_hits;

      switch (item->kind) {
      case Deck_ItemKind_Heading: {
         if (_View_MayHaveSpans(item->text)) {
            y = _View_RichLinesOf(arena, fonts, colors, _VIEW_HEADING_PX * unit, item->text, rect.min.x, y, Dim2F32(rect).x,
                                  _View_Faded(heading_color, item_alpha), item_alpha, 1, centered, widest_out, &runs_of, _View_Style_Bold);
         } else {
            y = _View_Lines(arena, fonts->bold, _VIEW_HEADING_PX * unit, item->text, rect.min.x, y, Dim2F32(rect).x,
                            _View_Faded(heading_color, item_alpha), 1, centered, widest_out, &runs_of);
         }
      } break;

      case Deck_ItemKind_Bullet: {
         // Inner levels are a little smaller.
         F32 px = body_px * (item->level == 0 ? 1.0f : 0.88f);
         F32 indent = _VIEW_BULLET_INDENT * unit;
         text_x = rect.min.x + indent * (F32)(item->level + 1);
         item_x = text_x - indent * 0.62f;
         if (centered) {
            // In the middle, a bullet is a line like any other: no dot, and
            // nothing in from the left.
            text_x = rect.min.x;
            item_x = rect.min.x;
         }

         if (!centered && item->is_numbered) {
            // Its number and a dot, ending where a bullet's dot would.
            String8 number = PushStr8F(arena, "%u.", item->number);
            F32     number_x = (F32)(S32)(text_x - indent * 0.3f - Text_Width(fonts->regular, px, number));
            Text_Draw(fonts->regular, px, V2F32(number_x, y), _View_Faded(dot_color, item_alpha), number);
         } else if (!centered) {
            // A round dot, level with the middle of the first line. Not under
            // 4 pixels across, or in the small preview it all but vanishes.
            F32 dot = Max(px * 0.28f, 4.0f);
            F32 dot_x = (F32)(S32)(text_x - indent * 0.62f);
            F32 dot_y = (F32)(S32)(y + Text_LineHeight(fonts->regular, px) * 0.54f - dot * 0.5f);

            R_Rect2DInst* inst = Core_D_Rect(R2F32P(dot_x, dot_y, dot_x + dot, dot_y + dot), R2F32P(0, 0, 1, 1),
                                             _View_Faded(dot_color, item_alpha));
            for (U64 i = 0; i < ArrayCount(inst->corner_radii); i += 1) {
               inst->corner_radii[i] = dot * 0.5f;
            }
            // The soft edge is taken out of the dot, so a small dot gets a
            // thin one or there is nothing left of it.
            inst->edge_softness = Min(1.0f, dot * 0.1f);
         }

         // A bullet with no text yet still takes up its line, and has a
         // run with no letters: where the first will go.
         if (item->text.size == 0) {
            F32 empty_x = centered ? rect.min.x + Dim2F32(rect).x * _View_AlignT(centered) : text_x;
            _View_PushRun(arena, &runs_of, fonts->regular, px, item->text, item->text, empty_x, y, 0);
            y += Text_LineHeight(fonts->regular, px);
         }
         y = _View_RichLines(arena, fonts, colors, px, item->text, text_x, y, rect.max.x - text_x,
                             _View_Faded(colors->body, item_alpha), item_alpha, 1, centered, widest_out, &runs_of);
      } break;

      default: {
         y = _View_RichLines(arena, fonts, colors, body_px, item->text, rect.min.x, y, Dim2F32(rect).x,
                             _View_Faded(colors->body, item_alpha), item_alpha, 1, centered, widest_out, &runs_of);
      } break;
      }

      {
         // A bullet with no words yet is still something to click: as wide
         // as a few letters.
         F32     hit_w = Max(widest, body_px * 3.0f);
         Rng2F32 hit_rect = R2F32P(item_x, item_y, text_x + hit_w, y);
         if (centered) {
            F32 hit_x = rect.min.x + (Dim2F32(rect).x - hit_w) * _View_AlignT(centered);
            hit_rect = R2F32P(hit_x, item_y, hit_x + hit_w, y);
         }
         _View_PushHit(arena, item_hits, Intersect2F32(hit_rect, shown), item->text_range);
      }
   }

   // Its links as far as they show: none under its room.
   if (hits != 0) {
      U64 kept = first_link;
      for (U64 i = first_link; i < hits->link_count; i += 1) {
         Rng2F32 link_rect = Intersect2F32(hits->links[i].rect, shown);
         if (link_rect.max.x > link_rect.min.x && link_rect.max.y > link_rect.min.y) {
            hits->links[kept] = hits->links[i];
            hits->links[kept].rect = link_rect;
            kept += 1;
         }
      }
      hits->link_count = kept;
   }

   return y;
}

// The room between two blocks of the body that share the body's room, at
// unit (the scale): a line of the body's words. More than the most
// _View_Body leaves between two of its lines - three quarters of one, at an
// empty line or a heading - so that where one block ends and the next
// begins can be seen, and not so much that they stop reading as one body.
PRIVATE F32
_View_BlockGap(const Text_Fonts* fonts, F32 unit) {
   return Text_LineHeight(fonts->regular, _VIEW_BODY_PX * unit);
}

// The scroll bar of a room with more words than fit it: beside its right
// edge, outside it - the words wrap at the room's width, and a bar inside
// would be over their ends. words_height is how tall all the words are and
// scroll how far down them the room's top is, both in pixels. Drawn, and
// put on the box hits has last been given, if there are more words than
// room; nothing if they fit.
PRIVATE void
_View_ScrollBar(View_HitList* hits, View_Colors* colors, Rng2F32 room, Rng2F32 page, F32 words_height, F32 scroll, F32 scale,
                F32 alpha) {
   F32 room_h = room.max.y - room.min.y;
   if (room_h > 0 && words_height > room_h + 0.5f) {
      // A few pixels each at least, on a slide the size of the edit
      // screen's preview, where a page unit is under half a pixel: the box
      // around the block the caret is in, with its corner handles, reaches
      // some pixels past the room, and a bar any nearer is hidden by them.
      // Not on the small slides, where that would be most of the page.
      F32     width = Max(5.0f * scale, Min(3.0f, 12.0f * scale));
      F32     gap = Max(8.0f * scale, Min(8.0f, 30.0f * scale));
      Rng2F32 track = R2F32P(room.max.x + gap, room.min.y, room.max.x + gap + width, room.max.y);
      // On the page: a room at the page's right edge has it inside.
      if (track.max.x > page.max.x) {
         track.min.x -= track.max.x - page.max.x;
         track.max.x = page.max.x;
      }
      F32 thumb_h = Clamp(Min(24.0f * scale, room_h), room_h * room_h / words_height, room_h);
      F32 part = Clamp(0.0f, scroll / (words_height - room_h), 1.0f);
      F32 thumb_y = track.min.y + part * (room_h - thumb_h);
      Rng2F32 thumb = R2F32P(track.min.x, thumb_y, track.max.x, thumb_y + thumb_h);

      if (hits == 0 || !hits->bars_by_caller) {
         R_Rect2DInst* track_inst = Core_D_Rect(track, R2F32P(0, 0, 1, 1), _View_Faded(colors->body, 0.2f * alpha));
         R_Rect2DInst* thumb_inst = Core_D_Rect(thumb, R2F32P(0, 0, 1, 1), _View_Faded(colors->body, 0.55f * alpha));
         for (U64 i = 0; i < ArrayCount(thumb_inst->corner_radii); i += 1) {
            track_inst->corner_radii[i] = width * 0.5f;
            thumb_inst->corner_radii[i] = width * 0.5f;
         }
      }

      if (hits != 0 && hits->box_count != 0) {
         View_Box* box = &hits->boxes[hits->box_count - 1];
         box->bar_track = track;
         box->bar_thumb = thumb;
         box->words_height = words_height;
      }
   }
}

PRIVATE void
_View_PushBox(View_HitList* hits, Deck_PlaceKind kind, U64 idx, Rng2F32 rect, F32 text_size, Rng2F32 room, F32 words_max_y) {
   if (hits != 0 && hits->box_count < ArrayCount(hits->boxes) && rect.max.x > rect.min.x && rect.max.y > rect.min.y) {
      View_Box* box = &hits->boxes[hits->box_count];
      hits->box_count += 1;
      box->kind = kind;
      box->idx = idx;
      box->rect = rect;
      box->text_size = text_size;
      box->room = room;
      box->words_max_y = words_max_y;
   }
}

// An @place line's rect, from parts of the page to pixels.
PRIVATE Rng2F32
_View_PlacedRect(Rng2F32 page, Deck_Place* place) {
   Vec2F32 page_dim = Dim2F32(page);
   return R2F32P(page.min.x + place->rect.min.x * page_dim.x, page.min.y + place->rect.min.y * page_dim.y,
                 page.min.x + place->rect.max.x * page_dim.x, page.min.y + place->rect.max.y * page_dim.y);
}

// How thick a shape's line, or an outline, is, in page units.
#define _VIEW_SHAPE_THICKNESS 6.0f

// A thick line from a to b, as round dots close together: the renderer has
// rects, and a rect with all its corners round is a dot.
PRIVATE void
_View_DrawThickLine(Vec2F32 a, Vec2F32 b, F32 thickness, Vec4F32 color) {
   F32 dx = b.x - a.x;
   F32 dy = b.y - a.y;
   F32 length = Length2F32(V2F32(dx, dy));
   F32 half = thickness * 0.5f;
   U64 count = Min((U64)(length / Max(thickness * 0.3f, 0.5f)) + 1, 4096);
   for (U64 i = 0; i <= count; i += 1) {
      F32           t = (F32)i / (F32)count;
      Vec2F32       p = V2F32(a.x + dx * t, a.y + dy * t);
      R_Rect2DInst* dot = Core_D_Rect(R2F32P(p.x - half, p.y - half, p.x + half, p.y + half), R2F32P(0, 0, 1, 1), color);
      for (U64 corner = 0; corner < Corner_COUNT; corner += 1) {
         dot->corner_radii[corner] = half;
      }
   }
}

// Where a shape (an @shape line, deck.h) goes: in its place, or in the
// middle of the page with none.
PRIVATE Rng2F32
_View_ShapeRect(Deck_Picture* shape, Rng2F32 page) {
   Deck_Place place = {0};
   place.rect = R2F32P(0.35f, 0.35f, 0.65f, 0.65f);
   if (shape->place.is_set) {
      place.rect = shape->place.rect;
   }
   return _View_PlacedRect(page, &place);
}

// The shape, at rect.
PRIVATE void
_View_DrawShape(Deck_Picture* shape, Rng2F32 rect, F32 scale, Vec4F32 accent, F32 alpha) {
   Vec4F32 color = _View_Faded(shape->shape_has_color ? shape->shape_color : accent, alpha);
   F32     thickness = Max(_VIEW_SHAPE_THICKNESS * scale, 1.5f);
   Vec2F32 dim = Dim2F32(rect);
   if (shape->shape == Deck_ShapeKind_Rect || shape->shape == Deck_ShapeKind_Oval) {
      // An oval's ends are round: a circle in a square place.
      R_Rect2DInst* inst = Core_D_Rect(rect, R2F32P(0, 0, 1, 1), color);
      if (shape->shape == Deck_ShapeKind_Oval) {
         for (U64 corner = 0; corner < Corner_COUNT; corner += 1) {
            inst->corner_radii[corner] = Min(dim.x, dim.y) * 0.5f;
         }
      }
      if (shape->shape_outline) {
         inst->border_thickness = thickness;
      }
   } else {
      // From one side or corner of the place to the other, the way it goes.
      Vec2F32 step = Deck_ShapeWayStep(shape->shape_way);
      Vec2F32 middle = V2F32((rect.min.x + rect.max.x) * 0.5f, (rect.min.y + rect.max.y) * 0.5f);
      Vec2F32 from = V2F32(middle.x - step.x * dim.x * 0.5f, middle.y - step.y * dim.y * 0.5f);
      Vec2F32 to = V2F32(middle.x + step.x * dim.x * 0.5f, middle.y + step.y * dim.y * 0.5f);
      _View_DrawThickLine(from, to, thickness, color);

      // An arrow's head at its end: two short lines back from it, either
      // side of the way it comes.
      F32 dx = to.x - from.x;
      F32 dy = to.y - from.y;
      F32 length = Length2F32(V2F32(dx, dy));
      if (shape->shape == Deck_ShapeKind_Arrow && length > 0) {
         F32 head = Min(thickness * 5.0f, length * 0.5f);
         F32 back_x = -dx / length;
         F32 back_y = -dy / length;
         F32 c = 0.866f; // cos and sin of 30 degrees
         F32 s = 0.5f;
         _View_DrawThickLine(to, V2F32(to.x + (back_x * c - back_y * s) * head, to.y + (back_x * s + back_y * c) * head), thickness, color);
         _View_DrawThickLine(to, V2F32(to.x + (back_x * c + back_y * s) * head, to.y + (-back_x * s + back_y * c) * head), thickness, color);
      }
   }
}

// A sound file of the slide (Deck_Picture's is_sound), on the edit screen: a
// box with the file's name at its top, in its place - or, with none, at the
// page's bottom left, the nth of those with none above the one before. The
// edit screen builds the sound's controls along the bottom of the box, as it
// does along a video. Returns where it was drawn.
PRIVATE Rng2F32
_View_DrawSound(const Text_Fonts* fonts, View_Colors* colors, Deck_Picture* sound, U64 nth, Rng2F32 page, F32 scale, F32 alpha) {
   Deck_Place place = sound->place;
   if (!place.is_set) {
      F32 top = Max(0.84f - 0.14f * (F32)nth, 0.0f);
      place.rect = R2F32P(0.03f, top, 0.35f, top + 0.12f);
   }
   Rng2F32 rect = _View_PlacedRect(page, &place);

   R_Rect2DInst* box = Core_D_Rect(rect, R2F32P(0, 0, 1, 1), _View_Faded(colors->body, 0.10f * alpha));
   for (U64 corner = 0; corner < Corner_COUNT; corner += 1) {
      box->corner_radii[corner] = 6.0f * scale;
   }

   Temp    scratch = ScratchBegin(0, 0);
   String8 name = Str8SkipLastSlash(sound->path);
   String8 line = sound->load_failed ? PushStr8F(scratch.arena, "Sound not found: %S", name) : PushStr8F(scratch.arena, "Sound: %S", name);
   F32     px = 18.0f * scale;
   Core_D_PushClip(rect);
   Text_Draw(fonts->regular, px, V2F32(rect.min.x + 8.0f * scale, rect.min.y + 6.0f * scale), _View_Faded(colors->body, 0.8f * alpha), line);
   Core_D_PopClip();
   ScratchEnd(scratch);
   return rect;
}

// The shape a picture is laid out by: its width over its height. One that is
// not loaded - not yet, or not found - is taken to be 4:3, the shape of the
// box that says it is missing.
PRIVATE F32
_View_AspectOf(Deck_Picture* picture) {
   F32     result = 4.0f / 3.0f;
   Vec2F32 size = _View_PictureSize(picture);
   if (Image_IsLoaded(&picture->image) && size.x > 0 && size.y > 0) {
      result = size.x / size.y;
   }
   return result;
}

// Where each of count pictures goes in the room they share, as a grid: rects
// into out, each the picture's own shape, as large as its cell allows.
//
// The number of columns is the one that gives the pictures the most room
// between them, from their shapes: wide pictures beside a body go one above
// the other, in a wide room side by side, and in rows and columns past a
// few. Then each row is only as tall as its tallest picture, and the rows are
// put together with gap between them - not spread over cells as tall as the
// room, which leaves wide pictures far apart - in the middle of the room, or
// from its top with from_top: beside a body, level with its first line, as
// one picture is. A row with fewer pictures than the others has them in the
// middle.
PRIVATE void
_View_PictureGrid(Rng2F32 room, F32* aspects, U64 count, F32 gap, B32 from_top, Rng2F32* out) {
   Vec2F32 dim = Dim2F32(room);
   if (count == 0 || dim.x <= 0 || dim.y <= 0) {
      for (U64 i = 0; i < count; i += 1) {
         out[i] = R2F32P(room.min.x, room.min.y, room.min.x, room.min.y);
      }
      return;
   }

   //- bgz: how many columns
   U64 cols = 1;
   F32 best_area = -1.0f;
   for (U64 try_cols = 1; try_cols <= count; try_cols += 1) {
      U64 try_rows = (count + try_cols - 1) / try_cols;
      F32 cell_w = (dim.x - gap * (F32)(try_cols - 1)) / (F32)try_cols;
      F32 cell_h = (dim.y - gap * (F32)(try_rows - 1)) / (F32)try_rows;
      if (cell_w <= 0 || cell_h <= 0) {
         continue;
      }
      F32 area = 0;
      for (U64 i = 0; i < count; i += 1) {
         F32 w = Min(cell_w, cell_h * aspects[i]);
         area += w * (w / aspects[i]);
      }
      // A little more is not worth a grid that is less square: the first
      // that gives the most, by more than a hair, is kept.
      if (area > best_area * 1.01f) {
         best_area = area;
         cols = try_cols;
      }
   }
   U64 rows = (count + cols - 1) / cols;
   F32 cell_w = Max((dim.x - gap * (F32)(cols - 1)) / (F32)cols, 1.0f);
   F32 cell_h = Max((dim.y - gap * (F32)(rows - 1)) / (F32)rows, 1.0f);

   //- bgz: each picture's size in its cell, and each row's height
   F32 row_heights[DECK_MAX_PICTURES] = {0};
   F32 total_h = gap * (F32)(rows - 1);
   for (U64 row = 0; row < rows; row += 1) {
      for (U64 i = row * cols; i < Min((row + 1) * cols, count); i += 1) {
         F32 w = Min(cell_w, cell_h * aspects[i]);
         out[i] = R2F32P(0, 0, w, w / aspects[i]);
         row_heights[row] = Max(row_heights[row], w / aspects[i]);
      }
      total_h += row_heights[row];
   }

   //- bgz: put together
   F32 y = from_top ? room.min.y : room.min.y + (dim.y - total_h) * 0.5f;
   for (U64 row = 0; row < rows; row += 1) {
      U64 first = row * cols;
      U64 end = Min(first + cols, count);
      F32 row_w = gap * (F32)(end - first - 1);
      for (U64 i = first; i < end; i += 1) {
         row_w += out[i].max.x;
      }
      F32 x = room.min.x + (dim.x - row_w) * 0.5f;
      for (U64 i = first; i < end; i += 1) {
         F32 w = out[i].max.x;
         F32 h = out[i].max.y;
         F32 top = y + (row_heights[row] - h) * 0.5f;
         out[i] = R2F32P(x, top, x + w, top + h);
         x += w + gap;
      }
      y += row_heights[row] + gap;
   }
}

// The slide's title, in rect: from its top, no wider than it. With measure
// 0 it is drawn, with the bar under it, and its hit and its box are given.
// Returns the y under the bar.
PRIVATE F32
_View_Title(Arena* arena, const Text_Fonts* fonts, View_Colors* colors, Deck_Slide* slide, Rng2F32 rect, F32 scale, B32 is_big,
            B32 centered, F32 alpha, B32 measure, View_HitList* hits) {
   // Its words at a size and in a colour of their own, where the slide says
   // (@size title, @color title). The bar under it stays as it is.
   Deck_Look* look = &slide->title_look;
   alpha *= look->has_opacity ? look->opacity : 1.0f; // @opacity title, the bar under it too
   // Its own side (@align title), over what the caller has for it.
   if (look->has_align) {
      centered = (B32)look->align;
   }
   F32        size = look->has_size ? look->size : 1.0f;
   Vec4F32    color = look->has_color ? look->color : colors->title;
   F32        px = (is_big ? _VIEW_BIG_TITLE_PX : _VIEW_TITLE_PX) * scale * size;
   F32        width = Dim2F32(rect).x;
   F32 line_height = Text_LineHeight(fonts->bold, px);
   F32 widest = 0;
   _View_RunsOf runs_of = {measure ? 0 : hits, Deck_PlaceKind_Title, 0, slide->title_range.min};
   F32 y = 0;
   if (_View_MayHaveSpans(slide->title)) {
      y = _View_RichLinesOf(arena, fonts, colors, px, slide->title, rect.min.x, rect.min.y, width, _View_Faded(color, alpha), alpha,
                            !measure, centered, &widest, &runs_of, _View_Style_Bold);
   } else {
      y = _View_Lines(arena, fonts->bold, px, slide->title, rect.min.x, rect.min.y, width, _View_Faded(color, alpha), !measure,
                      centered, &widest, &runs_of);
   }
   if (slide->title.size == 0) {
      // No words yet: a run with no letters, where the first will go.
      _View_PushRun(arena, &runs_of, fonts->bold, px, slide->title, slide->title, centered ? rect.min.x + width * _View_AlignT(centered) : rect.min.x,
                    rect.min.y, 0);
   }
   y = Max(y, rect.min.y + line_height); // a title with no words yet still has its line

   F32 bar_w = (is_big ? 96.0f : 72.0f) * scale;
   F32 bar_h = (is_big ? 5.0f : 4.0f) * scale;
   F32 bar_gap = (is_big ? 14.0f : 8.0f) * scale;
   if (!measure) {
      // A title with no words yet is still something to click.
      widest = Max(widest, px * 2.0f);
      F32 title_x = centered ? rect.min.x + (width - widest) * _View_AlignT(centered) : rect.min.x;
      _View_PushHit(arena, hits, R2F32P(title_x, rect.min.y, title_x + widest, y), slide->title_range);

      // The box to move it by: placed, as wide as the place. Not placed, as
      // wide as the words and a little over, so that they wrap the same
      // once it is.
      Rng2F32 box = R2F32P(rect.min.x, rect.min.y, rect.max.x, y);
      if (!slide->places[Deck_PlaceKind_Title].is_set) {
         F32 slack = 8.0f * scale;
         box.min.x = Max(title_x - (centered ? slack : 0), rect.min.x);
         box.max.x = Min(title_x + widest + slack, rect.max.x);
      }
      // Its room: the width its words wrap at. Its height is theirs: a
      // title is all shown, however long.
      _View_PushBox(hits, Deck_PlaceKind_Title, 0, box, size, R2F32P(rect.min.x, rect.min.y, rect.max.x, y), y);

      // The bar under it is under its start - or its middle, when centered.
      F32 bar_x = centered ? rect.min.x + (width - bar_w) * _View_AlignT(centered) : rect.min.x;
      Core_D_Rect(R2F32P(bar_x, y + bar_gap, bar_x + bar_w, y + bar_gap + bar_h), R2F32P(0, 0, 1, 1),
                  _View_Faded(colors->accent, alpha));
   }
   return y + bar_gap + bar_h;
}

PRIVATE void _View_DrawSlideAt(Arena* arena, const Text_Fonts* fonts, Deck_Theme theme, Deck_Slide* slide, Rng2F32 page, Rng2F32 rect,
                                F32 alpha, U32 step, View_Motions* motions, View_HitList* hits);

void
View_DrawSlide(Arena* arena, const Text_Fonts* fonts, Deck_Theme theme, Deck_Slide* slide, Rng2F32 rect, F32 alpha, U32 step,
               View_Motions* motions, View_HitList* hits) {
   _View_DrawSlideAt(arena, fonts, theme, slide, View_PageRectFromRect(rect), rect, alpha, step, motions, hits);
}

void
View_DrawSlideOn(Arena* arena, const Text_Fonts* fonts, Deck_Theme theme, Deck_Slide* slide, Rng2F32 page, Rng2F32 rect, F32 alpha,
                 View_Motions* motions, View_HitList* hits) {
   _View_DrawSlideAt(arena, fonts, theme, slide, page, rect, alpha, VIEW_ALL_STEPS, motions, hits);
}

// What of the slide comes in later than step (deck's @step) takes its room
// and is not seen: drawn at no alpha, with no hits, runs or links for its
// words, so a link that is not there yet is not clicked. So is a piece
// whose motion is hidden.
PRIVATE void
_View_DrawSlideAt(Arena* arena, const Text_Fonts* fonts, Deck_Theme theme, Deck_Slide* slide, Rng2F32 page, Rng2F32 rect, F32 alpha,
                  U32 step, View_Motions* motions, View_HitList* hits) {
   Vec2F32 rect_dim = Dim2F32(rect);
   Vec2F32 page_dim = Dim2F32(page);
   if (rect_dim.x <= 0 || rect_dim.y <= 0 || page_dim.x <= 0 || page_dim.y <= 0) {
      return;
   }
   View_Motion  none = View_MotionNone();
#define _View_MotionFor(kind_, idx_) \
   ((motions != 0 && View_MotionOf(motions, (kind_), (idx_)) != 0) ? View_MotionOf(motions, (kind_), (idx_)) : &none)

   Core_D_PushClip(rect);

   F32 scale = View_ScaleFromDim(page_dim);
   // A board: no bottom to a block's room, which is as tall as its words.
   B32 is_board = slide->is_canvas;
   if (hits != 0) {
      hits->page = page;
   }

   View_Colors colors = View_ColorsFromTheme(theme);
   B32         has_text = Deck_SlideHasText(slide);
   B32         centered = (slide->layout == Deck_Layout_Center);
   Deck_Place* title_place = &slide->places[Deck_PlaceKind_Title];

   //- bgz: which pictures go where
   //
   // With the picture-behind layout the slide's first picture is behind
   // the words. The rest have the room the layout keeps for pictures
   // (below). A picture with an @place line is where that says, and the
   // others share the room between them, as a grid - a picture moved out
   // of the grid does not leave a hole in it. The room itself is there for
   // every picture, placed or not: the title and the body do not move when
   // a picture does, and a drag that has only just started does not shift
   // the words under the mouse.
   // A shape is none of these: it is where its place is, or in the middle,
   // and takes no room from the words (_View_DrawShape).
   U64 behind_idx = Deck_BackgroundOf(slide);
   U64 beside_count = 0; // every picture not behind
   U64 shared_count = 0; // of those, the ones not placed
   for (U64 i = 0; i < slide->picture_count; i += 1) {
      if (i != behind_idx && !slide->pictures[i].is_shape && !slide->pictures[i].is_sound) {
         beside_count += 1;
         shared_count += !slide->pictures[i].place.is_set;
      }
   }

   //- bgz: the picture behind the words: all of the page, under a wash of
   // the background's colour where there are words to read over it, and no
   // hit of its own - it is under everything
   if (behind_idx != max_U64) {
      Deck_Picture* picture = &slide->pictures[behind_idx];
      if (Image_IsLoaded(&picture->image)) {
         View_Motion* motion = _View_MotionFor(Deck_PlaceKind_Picture, behind_idx);
         F32          behind_alpha = (picture->step <= step && !motion->hidden) ? alpha * motion->alpha : 0.0f;
         Rng2F32      moved = _View_Moved(page, motion, page);
         Core_D_PushClip(_View_MotionClip(moved, motion, page));
         _View_DrawPictureFill(picture, moved, behind_alpha * (picture->has_opacity ? picture->opacity : 1.0f));
         Core_D_PopClip();
         if (has_text) {
            Core_D_Rect(page, R2F32P(0, 0, 1, 1), _View_Faded(colors.background, _VIEW_BEHIND_SCRIM * alpha));
         }
      } else if (picture->load_failed) {
         _View_DrawMissingPicture(fonts, &colors, picture->path, page, scale, alpha);
      }
   }

   //- bgz: the page
   Rng2F32 content = R2F32P(page.min.x + VIEW_MARGIN_X * scale,
                            page.min.y + VIEW_MARGIN_TOP * scale,
                            page.max.x - VIEW_MARGIN_X * scale,
                            page.max.y - VIEW_MARGIN_BOTTOM * scale);
   F32     gutter = _VIEW_PICTURE_GUTTER * scale;

   //- bgz: where the title is
   //
   // Alone on the slide - no body, and no picture but one behind it - it is
   // large, in the middle. Else it is at the top. An @place line puts it
   // where that says, wrapped at that width; the body stays where the
   // title's own place would have left it.
   B32     has_title = (slide->title.size != 0);
   B32     title_is_big = (has_title && slide->item_count == 0 && beside_count == 0);
   Rng2F32 title_rect = content;
   F32     y = content.min.y;
   if (has_title) {
      if (title_is_big) {
         // Its words are what is in the middle: the bar is under that.
         F32 height = _View_Title(arena, fonts, &colors, slide, content, scale, 1, 1, alpha, 1, 0) - content.min.y - 19.0f * scale;
         title_rect.min.y = Max((content.min.y + content.max.y - height) * 0.5f, content.min.y);
      }
      y = _View_Title(arena, fonts, &colors, slide, title_rect, scale, title_is_big, centered || title_is_big, alpha, 1, 0);
      y += 30.0f * scale;
      if (title_place->is_set) {
         title_rect = _View_PlacedRect(page, title_place);
      }
   }

   //- bgz: the room of the body, and of the pictures that share one
   //
   // The body has the full width under the title, or half of it when there
   // are pictures beside it, which then have the other half: which half is
   // the slide's layout. With no body the pictures have it all - and with
   // no title either, all of the rect: a slide that is only a picture
   // fills the window, not the page. The pictures' room is kept even when
   // they are not loaded, so the body does not move when they arrive.
   Rng2F32 body_rect = R2F32P(content.min.x, y, content.max.x, content.max.y);
   Rng2F32 picture_rect = body_rect;
   if (!has_text) {
      picture_rect = (beside_count == 1 && !is_board) ? rect : R2F32P(page.min.x + gutter, page.min.y + gutter, page.max.x - gutter,
                                                         page.max.y - gutter);
   } else if (beside_count != 0 && slide->item_count != 0) {
      F32 middle = (content.min.x + content.max.x) * 0.5f;
      if (slide->layout == Deck_Layout_PictureLeft) {
         picture_rect.max.x = middle - gutter * 0.5f;
         body_rect.min.x = middle + gutter * 0.5f;
      } else {
         body_rect.max.x = middle - gutter * 0.5f;
         picture_rect.min.x = middle + gutter * 0.5f;
      }
   }

   //- bgz: the pictures' rooms
   //
   // The ones not placed share the room as a grid (above). One alone has all
   // of it.
   Rng2F32 cells[DECK_MAX_PICTURES] = {0};
   if (shared_count > 1) {
      F32 aspects[DECK_MAX_PICTURES] = {0};
      for (U64 i = 0, cell_idx = 0; i < slide->picture_count && cell_idx < DECK_MAX_PICTURES; i += 1) {
         if (i != behind_idx && !slide->pictures[i].place.is_set && !slide->pictures[i].is_shape &&
             !slide->pictures[i].is_sound) {
            aspects[cell_idx] = _View_AspectOf(&slide->pictures[i]);
            cell_idx += 1;
         }
      }
      _View_PictureGrid(picture_rect, aspects, Min(shared_count, DECK_MAX_PICTURES), gutter * 0.5f, slide->item_count != 0,
                        cells);
   }
   //- bgz: the body, a block at a time
   //
   // A block with an @place line is where that says. The rest are one under
   // another in the body's room, as one body would be: the pictures stay
   // where the layout has them, and moving a block does not move them.
   //
   // The words stay the size they are. What does not fit a block's room -
   // its place, or the body's room for those that share it - is not shown,
   // and the block's scroll (Deck_Box's, or the slide's body_scroll for the
   // ones that share) says how far down its words the room shows.
   U64 last_shared = max_U64; // the last block that is not placed
   {
      for (U64 i = 0; i < slide->box_count; i += 1) {
         if (slide->boxes[i].item_count != 0 && !slide->boxes[i].place.is_set) {
            last_shared = i;
         }
      }

      if (is_board && slide->item_count != 0) {
         // No bottom: the words go on down, off the page.
         body_rect.max.y = Max(body_rect.max.y, rect.max.y) + 100000.0f * scale;
      }
   }
   //- bgz: the pictures and the blocks, as one stack
   //
   // What is over what is the order of the lines in the deck's text: the
   // one whose line is later is drawn later, over the others - a picture
   // over a block of words as well as under one. The pictures are in the
   // order of their lines already, and so are the blocks: the two are gone
   // through together, the earlier line of the two next. The title is drawn
   // after them all: its line starts the slide, and it would be under
   // everything.
   F32 y_at = body_rect.min.y - slide->body_scroll * scale;
   U64 cell_idx = 0;
   U64 sound_nth = 0; // of the sounds with no place
   for (U64 picture_at = 0, block_at = 0; picture_at < slide->picture_count || block_at < slide->box_count;) {
      B32 takes_picture = (block_at >= slide->box_count);
      if (picture_at < slide->picture_count && block_at < slide->box_count) {
         Deck_Box* next_block = &slide->boxes[block_at];
         U64       block_pos = (next_block->first_item != 0 && next_block->item_count != 0) ? next_block->first_item->text_range.min
                                                                                             : next_block->text_pos;
         takes_picture = (slide->pictures[picture_at].range.min < block_pos);
      }

      if (takes_picture) {
         U64 i = picture_at;
         picture_at += 1;
         if (i == behind_idx) {
            continue;
         }
         Deck_Picture* picture = &slide->pictures[i];
         B32           is_placed = picture->place.is_set;
         B32           is_loaded = Image_IsLoaded(&picture->image);
         Rng2F32       room = picture_rect;
         F32           picture_alpha = alpha * (picture->has_opacity ? picture->opacity : 1.0f); // @opacity picture
         View_Motion*  motion = _View_MotionFor(Deck_PlaceKind_Picture, i);
         picture_alpha *= motion->alpha;
         if (picture->step > step || motion->hidden || motion->zoom <= 0) {
            picture_alpha = 0;
         }
         if (picture->is_shape) {
            Rng2F32 drawn = _View_Moved(_View_ShapeRect(picture, page), motion, page);
            Core_D_PushClip(_View_MotionClip(drawn, motion, page));
            _View_DrawShape(picture, drawn, scale * motion->zoom, colors.accent, picture_alpha);
            Core_D_PopClip();
            _View_PushHit(arena, hits, drawn, picture->range);
            _View_PushBox(hits, Deck_PlaceKind_Picture, i, drawn, 0, drawn, 0);
            continue;
         }
         // Only where it can be clicked: the edit screen's slide.
         if (picture->is_sound) {
            if (hits != 0) {
               Rng2F32 drawn = _View_DrawSound(fonts, &colors, picture, sound_nth, page, scale, alpha * motion->alpha);
               _View_PushHit(arena, hits, drawn, picture->range);
               _View_PushBox(hits, Deck_PlaceKind_Picture, i, drawn, 0, drawn, 0);
            }
            sound_nth += !is_placed;
            continue;
         }
         if (is_placed) {
            room = _View_PlacedRect(page, &picture->place);
         } else if (shared_count > 1) {
            room = cells[Min(cell_idx, DECK_MAX_PICTURES - 1)];
            cell_idx += 1;
         }

         // The one picture beside a body starts level with the body's first
         // line, not in the middle of its half's height: its room is cut down
         // to the picture's own height, from the top. (The grid does that for
         // several.)
         Vec2F32 shown_size = _View_PictureSize(picture); // its @crop and @rotate's
         if (!is_placed && shared_count == 1 && slide->item_count != 0 && is_loaded && shown_size.x > 0 && shown_size.y > 0) {
            Vec2F32 room_dim = Dim2F32(room);
            F32     fit = Min(room_dim.x / shown_size.x, room_dim.y / shown_size.y);
            room.max.y = room.min.y + shown_size.y * fit;
         }

         // As far through its animations as it is: its room moved, and the
         // picture cut to the part a wipe leaves of it as drawn.
         room = _View_Moved(room, motion, page);
         Rng2F32 drawn = room;
         if (is_loaded) {
            Core_D_PushClip(_View_MotionClip(_View_FitSize(shown_size, room), motion, page));
            drawn = _View_DrawPictureFit(picture, room, picture_alpha);
            Core_D_PopClip();
         } else if (picture->load_failed) {
            // In the page, for the one picture that would fill the window.
            if (!has_text && !is_placed && beside_count == 1) {
               drawn = _View_Moved(page, motion, page);
            }
            Core_D_PushClip(_View_MotionClip(drawn, motion, page));
            _View_DrawMissingPicture(fonts, &colors, picture->path, drawn, scale, (picture->step <= step && !motion->hidden) ? alpha * motion->alpha : 0.0f);
            Core_D_PopClip();
         }
         // A placed picture's hit is the picture as drawn. One that is not
         // placed keeps all of its room, as before there were places - which,
         // in a grid, is the picture as drawn too.
         _View_PushHit(arena, hits, is_placed ? drawn : room, picture->range);
         _View_PushBox(hits, Deck_PlaceKind_Picture, i, drawn, 0, drawn, 0);
      } else {
         U64 i = block_at;
         block_at += 1;
         Deck_Box* block = &slide->boxes[i];
         if (block->item_count == 0) {
            continue;
         }
         F32 text_size = block->look.has_size ? block->look.size : 1.0f;
         // As far through its animations as it is: its words drawn moved, and
         // at a size of their own, about the middle of their room.
         View_Motion*  motion = _View_MotionFor(Deck_PlaceKind_Text, i);
         B32           moves = (motion->zoom != 1.0f || motion->fly.x != 0 || motion->fly.y != 0 || motion->wipe.min.x > 0 ||
                      motion->wipe.min.y > 0 || motion->wipe.max.x < 1 || motion->wipe.max.y < 1);
         F32           zoom = _View_TextZoom(motion);
         F32           block_alpha = (motion->hidden || zoom <= 0) ? 0.0f : alpha * motion->alpha;
         View_HitList* block_hits = (motion->hidden || zoom <= 0) ? 0 : hits;
         if (block->place.is_set) {
            Rng2F32 room = _View_PlacedRect(page, &block->place);
            if (is_board) {
               // As far down as its words go: measured first, drawn with
               // nothing of them showing and no hits.
               F32 words_y = _View_Body(arena, fonts, &colors, slide, block, i, room, R2F32P(0, 0, 0, 0), scale, 0, step, 0);
               room.max.y = Max(room.max.y, words_y + 8.0f * scale);
            }
            Vec2F32 middle = V2F32((room.min.x + room.max.x) * 0.5f, (room.min.y + room.max.y) * 0.5f);
            Rng2F32 moved_room = _View_MovedAbout(room, middle, zoom, motion, page);
            Rng2F32 shown = Intersect2F32(Intersect2F32(moved_room, rect), _View_MotionClip(moved_room, motion, page));
            Rng2F32 block_rect = room;
            block_rect.min.y -= is_board ? 0 : block->scroll * scale;
            block_rect = _View_MovedAbout(block_rect, middle, zoom, motion, page);
            Core_D_PushClip(shown);
            F32 end_y = _View_Body(arena, fonts, &colors, slide, block, i, block_rect, shown, scale * zoom, block_alpha, step, block_hits);
            Core_D_PopClip();
            _View_PushBox(hits, Deck_PlaceKind_Text, i, room, text_size, room, end_y);
            _View_ScrollBar(hits, &colors, moved_room, page, end_y - block_rect.min.y, block->scroll * scale * zoom, scale * zoom,
                            block_alpha);
         } else {
            Rng2F32 shown = Intersect2F32(body_rect, rect);
            Rng2F32 block_rect = R2F32P(body_rect.min.x, y_at, body_rect.max.x, body_rect.max.y);
            F32     end_y = 0;
            if (moves) {
               // Where its words end as it is, for the blocks under it and
               // its middle: measured first, with nothing drawn.
               F32     words_y = _View_Body(arena, fonts, &colors, slide, block, i, block_rect, R2F32P(0, 0, 0, 0), scale, 0, step, 0);
               Vec2F32 middle = V2F32((block_rect.min.x + block_rect.max.x) * 0.5f, (block_rect.min.y + words_y) * 0.5f);
               Rng2F32 words = _View_MovedAbout(R2F32P(block_rect.min.x, block_rect.min.y, block_rect.max.x, words_y), middle, zoom, motion, page);
               Rng2F32 moved_shown = Intersect2F32(Intersect2F32(_View_MovedAbout(body_rect, middle, zoom, motion, page), rect),
                                                   _View_MotionClip(words, motion, page));
               Core_D_PushClip(moved_shown);
               _View_Body(arena, fonts, &colors, slide, block, i, _View_MovedAbout(block_rect, middle, zoom, motion, page), moved_shown,
                          scale * zoom, block_alpha, step, block_hits);
               Core_D_PopClip();
               end_y = words_y;
            } else {
               Core_D_PushClip(shown);
               end_y = _View_Body(arena, fonts, &colors, slide, block, i, block_rect, shown, scale, block_alpha, step, block_hits);
               Core_D_PopClip();
            }
            y_at = end_y + _View_BlockGap(fonts, scale);

            // The box to move it by: as tall as the words, not all the room
            // down to the bottom margin - that box would be mostly empty,
            // and would already touch the page's bottom, so it could hardly
            // be dragged down at all. A little over, so that the words
            // still fit once it is placed. And only what of it is in the
            // body's room.
            Rng2F32 box = block_rect;
            box.min.y = Clamp(body_rect.min.y, block_rect.min.y, body_rect.max.y);
            box.max.y = Clamp(box.min.y + 1.0f, end_y + 8.0f * scale, Max(body_rect.max.y, box.min.y + 1.0f));
            Rng2F32 room = box;
            if (i == last_shared && !is_board) {
               room.max.y = Max(body_rect.max.y, box.max.y);
            }
            _View_PushBox(hits, Deck_PlaceKind_Text, i, box, text_size, room, end_y);
            if (i == last_shared && !is_board) {
               // The one bar of the blocks that share the body's room.
               F32 scroll = slide->body_scroll * scale;
               _View_ScrollBar(hits, &colors, body_rect, page, end_y - (body_rect.min.y - scroll), scroll, scale, alpha);
            }
         }
      }
   }

   //- bgz: the title, over them
   if (has_title) {
      // As far through its animations as it is, as a block is.
      View_Motion* motion = _View_MotionFor(Deck_PlaceKind_Title, 0);
      F32          zoom = _View_TextZoom(motion);
      B32          title_is_in = (slide->title_look.step <= step && !motion->hidden && zoom > 0);
      B32          is_wiped = (motion->wipe.min.x > 0 || motion->wipe.min.y > 0 || motion->wipe.max.x < 1 || motion->wipe.max.y < 1);
      F32          title_y = title_rect.max.y;
      if (zoom != 1.0f || is_wiped) {
         // Where its words end, for their middle: measured first.
         title_y = _View_Title(arena, fonts, &colors, slide, title_rect, scale, title_is_big, centered || title_is_big, 0, 1, 0);
      }
      Vec2F32      middle = V2F32((title_rect.min.x + title_rect.max.x) * 0.5f, (title_rect.min.y + title_y) * 0.5f);
      Rng2F32      words = _View_MovedAbout(R2F32P(title_rect.min.x, title_rect.min.y, title_rect.max.x, title_y), middle, zoom, motion, page);
      Core_D_PushClip(_View_MotionClip(words, motion, page));
      _View_Title(arena, fonts, &colors, slide, _View_MovedAbout(title_rect, middle, zoom, motion, page), scale * zoom, title_is_big,
                  centered || title_is_big, title_is_in ? alpha * motion->alpha : 0.0f, 0, title_is_in ? hits : 0);
      Core_D_PopClip();
   }

#undef _View_MotionFor
   Core_D_PopClip();
}
