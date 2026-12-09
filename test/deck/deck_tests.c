////////////////////////////////
//~ bgz: deck tests
//
// Deck text in, slides out (Deck_OpenText). No pictures: those would load
// files.

PRIVATE void
_DeckTests_Slides(void) {
   Deck_Deck* deck = Deck_OpenText(Str8Lit("# One\n"
                                           "- a\n"
                                           "  - b\n"
                                           "# Two\n"
                                           "plain\n"
                                           "---\n"
                                           "last\n"),
                                   Str8Lit("test.md"));

   TEST_CHECK(deck->slide_count == 3);
   TEST_CHECK(Str8Match(deck->slides[0].title, Str8Lit("One"), 0));
   TEST_CHECK(Str8Match(deck->slides[1].title, Str8Lit("Two"), 0));
   TEST_CHECK(deck->slides[2].title.size == 0);

   Deck_Slide* one = &deck->slides[0];
   TEST_CHECK(one->item_count == 2);
   TEST_CHECK(one->first_item->kind == Deck_ItemKind_Bullet);
   TEST_CHECK(Str8Match(one->first_item->text, Str8Lit("a"), 0));
   TEST_CHECK(one->first_item->level == 0);
   TEST_CHECK(one->first_item->next->level == 1);

   Deck_Slide* two = &deck->slides[1];
   TEST_CHECK(two->first_item->kind == Deck_ItemKind_Text);
   TEST_CHECK(Str8Match(two->first_item->text, Str8Lit("plain"), 0));

   TEST_CHECK(deck->theme == Deck_Theme_Dark);

   Deck_Close(deck);
}

PRIVATE void
_DeckTests_Theme(void) {
   Deck_Deck* deck = Deck_OpenText(Str8Lit("# One\n@theme light\n"), Str8Lit("test.md"));
   TEST_CHECK(deck->theme == Deck_Theme_Light);
   Deck_Close(deck);
}

PRIVATE void
_DeckTests_Animate(void) {
   Deck_Deck* deck = Deck_OpenText(Str8Lit("# Anims\n"
                                           "words\n"
                                           "@animate fly left click 2\n"
                                           "@animate title zoom\n"
                                           "@animate wipe order 1 click 2 after fast\n"),
                                   Str8Lit("test.md"));

   TEST_CHECK(deck->slide_count == 1);
   Deck_Slide* slide = &deck->slides[0];
   TEST_CHECK(slide->anim_count == 3);

   // In the order they play: by press, then order, then line.
   Deck_Anim* title = &slide->anims[0];
   TEST_CHECK(title->kind == Deck_PlaceKind_Title);
   TEST_CHECK(title->effect == Deck_AnimEffect_Zoom);
   TEST_CHECK(title->side == Deck_Side_Bottom);
   TEST_CHECK(title->step == 0);
   TEST_CHECK(!title->has_click);

   Deck_Anim* wipe = &slide->anims[1];
   TEST_CHECK(wipe->kind == Deck_PlaceKind_Text);
   TEST_CHECK(wipe->idx == 0);
   TEST_CHECK(wipe->effect == Deck_AnimEffect_Wipe);
   TEST_CHECK(wipe->side == Deck_Side_Left);
   TEST_CHECK(wipe->has_order && wipe->order == 1);
   TEST_CHECK(wipe->has_click && wipe->click == 2);
   TEST_CHECK(wipe->step == 2);
   TEST_CHECK(wipe->after);
   TEST_CHECK(wipe->speed == Deck_AnimSpeed_Fast);

   Deck_Anim* fly = &slide->anims[2];
   TEST_CHECK(fly->effect == Deck_AnimEffect_Fly);
   TEST_CHECK(fly->side == Deck_Side_Left);
   TEST_CHECK(fly->step == 2);
   TEST_CHECK(!fly->has_order);
   TEST_CHECK(!fly->after);
   TEST_CHECK(fly->speed == Deck_AnimSpeed_Normal);

   // The block comes in with its soonest animation.
   TEST_CHECK(slide->boxes[0].look.step == 2);
   TEST_CHECK(slide->step_count == 2);

   Deck_Close(deck);
}

PRIVATE void
_DeckTests_StepBullets(void) {
   Deck_Deck* deck = Deck_OpenText(Str8Lit("# Steps\n"
                                           "@step bullets\n"
                                           "- a\n"
                                           "- b\n"
                                           "- c\n"),
                                   Str8Lit("test.md"));

   Deck_Slide* slide = &deck->slides[0];
   TEST_CHECK(slide->step_bullets);
   TEST_CHECK(slide->step_count == 3);
   U32 want = 1;
   for (Deck_Item* item = slide->first_item; item != 0; item = item->next, want += 1) {
      TEST_CHECK(item->step == want);
   }

   Deck_Close(deck);
}

// Numbered bullets count on from the first of a run, whatever the others are
// typed as; deeper bullets between do not end a run, other lines do.
PRIVATE void
_DeckTests_Numbered(void) {
   Deck_Deck* deck = Deck_OpenText(Str8Lit("# Numbers\n"
                                           "3. a\n"
                                           "1. b\n"
                                           "  1. inner\n"
                                           "  - dot\n"
                                           "  7. inner again\n"
                                           "1. c\n"
                                           "plain\n"
                                           "1. d\n"
                                           "2.5 not a bullet\n"
                                           "4.\n"),
                                   Str8Lit("test.md"));
   TEST_CHECK(deck->slide_count == 1);
   Deck_Slide* slide = &deck->slides[0];
   TEST_CHECK(slide->item_count == 10);

   Deck_Item* items[16] = {0};
   U64        count = 0;
   for (Deck_Item* item = slide->first_item; item != 0 && count < ArrayCount(items); item = item->next) {
      items[count] = item;
      count += 1;
   }
   if (count == 10) {
      TEST_CHECK(items[0]->is_numbered && items[0]->number == 3 && Str8Match(items[0]->text, Str8Lit("a"), 0));
      TEST_CHECK(items[1]->number == 4);
      TEST_CHECK(items[2]->is_numbered && items[2]->level == 1 && items[2]->number == 1);
      TEST_CHECK(items[3]->kind == Deck_ItemKind_Bullet && !items[3]->is_numbered);
      TEST_CHECK(items[4]->number == 7); // after a dot bullet, a new run
      TEST_CHECK(items[5]->level == 0 && items[5]->number == 5);
      TEST_CHECK(items[6]->kind == Deck_ItemKind_Text);
      TEST_CHECK(items[7]->number == 1);
      TEST_CHECK(items[8]->kind == Deck_ItemKind_Text);
      TEST_CHECK(items[9]->is_numbered && items[9]->number == 4 && items[9]->text.size == 0);
   }

   Deck_Close(deck);
}

PRIVATE void
_DeckTests_Run(void) {
   _DeckTests_Slides();
   _DeckTests_Theme();
   _DeckTests_Animate();
   _DeckTests_StepBullets();
   _DeckTests_Numbered();
}
