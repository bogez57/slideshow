////////////////////////////////
//~ bgz: recovery tests
//
// The frame step and the startup step, on a folder of their own under
// bin\tests_tmp, with the times handed in. Putting a copy back (the op)
// opens a deck, and is checked by using the program.

PRIVATE String8
_RecoveryTests_Folder(Arena* arena, char* name) {
   String8 folder = PushStr8F(arena, "%S\\tests_tmp\\recovery\\%s", GetProcessInfo()->binary_path, name);
   MakeDirectory(PushStr8F(arena, "%S\\tests_tmp", GetProcessInfo()->binary_path));
   MakeDirectory(PushStr8F(arena, "%S\\tests_tmp\\recovery", GetProcessInfo()->binary_path));
   MakeDirectory(folder);

   // Empty, from a run before.
   Temp      scratch = ScratchBegin(&arena, 1);
   FileIter* it = FileIterBegin(scratch.arena, folder, FileIterFlag_SkipFolders);
   for (FileInfo info = {0}; FileIterNext(scratch.arena, it, &info);) {
      DeleteFileAtPath(PushStr8F(scratch.arena, "%S\\%S", folder, info.name));
   }
   FileIterEnd(it);
   ScratchEnd(scratch);
   return folder;
}

PRIVATE B32
_RecoveryTests_Exists(String8 path) {
   return PropertiesFromFilePath(path).modified != 0;
}

PRIVATE void
_RecoveryTests_Write(String8 path, String8 data) {
   Temp        scratch = ScratchBegin(0, 0);
   String8List list = {0};
   Str8ListPush(scratch.arena, &list, data);
   _Recovery_WriteFile(path, list);
   ScratchEnd(scratch);
}

// The copy is written once the text has been still a second, and deleted
// once it is saved.
PRIVATE void
_RecoveryTests_Update(void) {
   Temp    scratch = ScratchBegin(0, 0);
   String8 folder = _RecoveryTests_Folder(scratch.arena, "update");
   String8 deck_path = PushStr8F(scratch.arena, "%S\\deck.md", folder);
   String8 copies = PushStr8F(scratch.arena, "%S\\copies", folder);
   _RecoveryTests_Write(deck_path, Str8Lit("# One\n"));
   MemoryZeroStruct(&_recovery);

   Editor_Editor* editor = Editor_Open(deck_path);
   _Recovery_Update(editor, copies, 1000000);
   TEST_CHECK(_recovery.copy_path.size == 0 && !_recovery.is_behind);

   Editor_ReplaceRange(editor, editor->size, editor->size, Str8Lit("more\n"));
   _Recovery_Update(editor, copies, 1000000);
   _Recovery_Update(editor, copies, 1500000);
   TEST_CHECK(_recovery.copy_path.size == 0);

   _Recovery_Update(editor, copies, 2100000);
   TEST_CHECK(_recovery.copy_path.size != 0);
   String8        copy_path = PushStr8Copy(scratch.arena, _recovery.copy_path);
   _Recovery_Copy copy = _Recovery_ParseCopy(DataFromFilePath(scratch.arena, copy_path));
   TEST_CHECK(copy.ok);
   TEST_CHECK(Str8Match(copy.path, editor->file, 0));
   TEST_CHECK(Str8Match(copy.text, Str8Lit("# One\nmore\n"), 0));
   TEST_CHECK(copy.disk_time == (U64)editor->file_modified);

   // Typing that never stops: written all the same, ten seconds on.
   for (U64 t = 3000000; t <= 13100000; t += 500000) {
      Editor_ReplaceRange(editor, editor->size, editor->size, Str8Lit("x"));
      _Recovery_Update(editor, copies, t);
   }
   copy = _Recovery_ParseCopy(DataFromFilePath(scratch.arena, copy_path));
   TEST_CHECK(copy.ok && copy.text.size > 11);

   Editor_Save(editor);
   _Recovery_Update(editor, copies, 14000000);
   TEST_CHECK(_recovery.copy_path.size == 0);
   TEST_CHECK(!_RecoveryTests_Exists(copy_path));

   Editor_Close(editor);
   ScratchEnd(scratch);
}

// What a start finds: the newest left-over copy claimed, the others set
// aside, an unfinished write deleted.
PRIVATE void
_RecoveryTests_Restores(void) {
   Temp    scratch = ScratchBegin(0, 0);
   String8 folder = _RecoveryTests_Folder(scratch.arena, "restores");
   String8 copy = Str8Lit("path = D:\\deck.md\ncursor = 2\ndisk_time = 7\ntext = 6\n# One\n");
   _RecoveryTests_Write(PushStr8F(scratch.arena, "%S\\3999999991.txt", folder), copy);
   _RecoveryTests_Write(PushStr8F(scratch.arena, "%S\\3999999992.txt", folder), copy);
   _RecoveryTests_Write(PushStr8F(scratch.arena, "%S\\3999999993_restoring_3999999990.txt", folder), copy);
   _RecoveryTests_Write(PushStr8F(scratch.arena, "%S\\3999999994.txt.tmp", folder), copy);

   StateOp_List ops;
   StateOp_Init(&ops);
   _Recovery_PushRestores(&ops, folder);
   TEST_CHECK(ops.count == 1);
   if (ops.count == 1) {
      Recovery_RestoreCopyOpParams* params = (Recovery_RestoreCopyOpParams*)ops.first->params;
      TEST_CHECK(Str8FindNeedle(params->copy_path, 0, Str8Lit("_restoring_"), 0) < params->copy_path.size);
      _Recovery_Copy parsed = _Recovery_ParseCopy(DataFromFilePath(scratch.arena, params->copy_path));
      TEST_CHECK(parsed.ok && parsed.cursor == 2 && parsed.disk_time == 7);
      TEST_CHECK(Str8Match(parsed.text, Str8Lit("# One\n"), 0));
   }

   U64       set_aside = 0;
   U64       left = 0;
   FileIter* it = FileIterBegin(scratch.arena, folder, FileIterFlag_SkipFolders);
   for (FileInfo info = {0}; FileIterNext(scratch.arena, it, &info);) {
      left += 1;
      set_aside += Str8Match(Str8Prefix(info.name, 13), Str8Lit("not_restored_"), 0) ? 1 : 0;
   }
   FileIterEnd(it);
   TEST_CHECK(set_aside == 2); // the older copy and the one left restoring
   TEST_CHECK(left == 3);      // those two and the claimed one: the .tmp is gone

   TEST_CHECK(!_Recovery_ParseCopy(Str8Lit("path = D:\\deck.md\ncursor = 2\ndisk_time = 7\ntext = 9\n# One\n")).ok);
   ScratchEnd(scratch);
}

PRIVATE void
_RecoveryTests_Run(void) {
   _RecoveryTests_Update();
   _RecoveryTests_Restores();
   MemoryZeroStruct(&_recovery);
}
