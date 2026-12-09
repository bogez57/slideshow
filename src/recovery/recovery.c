////////////////////////////////
//~ bgz: recovery
//
// The deck's unsaved text, kept on disk so a crash does not lose it, as the
// editor project's recovery layer keeps a document's. While the text has
// unsaved changes, a copy of it is in local\recovery beside the program,
// written about a second after the typing stops. The copy is deleted when
// the text is saved, undone back to what is saved, or another deck is
// opened, and when the program quits - closing with unsaved text, twice, is
// the choice not to keep it. So a copy that is still there at the next start
// is text a crash would have lost: it is put back into its deck as unsaved
// text, one undo step away from what the file holds.
//
// The deck's own file is never written here, only its copy.
//
// A copy, as written: a few lines about the deck, then its text as the
// editor holds it (\n line endings).
//
//    path = D:\...\slides.md   the deck's file
//    cursor = 5231             its cursor, a byte position
//    disk_time = 1337          the file's modified time when it was last read
//                              or written: tells whether it has changed since
//    text = 48211              how many bytes of text follow this line
//
// A copy's name says whose it is and what is happening to it:
//
//    <pid>.txt                  slideshow <pid>'s copy. The process ID keeps
//                               two slideshows apart, and says at startup
//                               whose are left over: those of one that is no
//                               longer running.
//    <pid>_restoring_<name>.txt a left-over copy that slideshow <pid> has
//                               claimed and is putting back. It keeps this
//                               name for _RECOVERY_MAX_WAIT_US.
//    not_restored_<name>.txt    one that was not put back and never will be:
//                               the log said why, and it is kept for reading
//                               by hand.
//
// A copy claimed by a slideshow that then ended as well is not tried again:
// the text in it may be what ends it, and it would at every start. Only one
// deck is open at a time, so of several copies left over only the newest is
// put back; the others are set aside.
//
// The copy is the disk's, not app state, so what is known about it lives
// here, written with no op.

// How long the text must stay as it is before its copy is written, and the
// longest a copy may be behind while the typing never stops. The second is
// also how long a restored deck keeps the copy it came from.
#define _RECOVERY_STILL_US    (1 * 1000 * 1000)
#define _RECOVERY_MAX_WAIT_US (10 * 1000 * 1000)

typedef struct _Recovery_State _Recovery_State;
struct _Recovery_State {
   Arena* arena; // copy_path; never cleared

   // The copy on disk: where it is, empty for none, and the editor's
   // edit_count in it.
   String8 copy_path;
   U64     copy_edit_count;

   // The copy is the one the deck was restored from, still under its
   // "restoring" name.
   B32 is_restoring;

   // The text is ahead of the copy: since when, the edit_count last seen,
   // and when that last changed.
   B32 is_behind;
   U64 behind_since_us;
   U64 seen_edit_count;
   U64 last_change_us;

   B32 write_failed; // the last write failed: logged once, not every second
};

PRIVATE _Recovery_State _recovery;

// Where the copies are.
PRIVATE String8
_Recovery_Folder(Arena* arena) {
   return PushStr8F(arena, "%S\\recovery", FR_LocalFolder(arena));
}

PRIVATE void
_Recovery_SetCopyPath(String8 path) {
   if (_recovery.arena == 0) {
      _recovery.arena = ArenaAlloc();
   }
   _recovery.copy_path = (path.size != 0) ? PushStr8Copy(_recovery.arena, path) : Str8Zero();
}

////////////////////////////////
//~ bgz: writing the copy

// The whole of a copy - see the top of this file.
PRIVATE String8List
_Recovery_CopyContents(Arena* arena, Editor_Editor* editor) {
   String8     text = Editor_Text(editor);
   String8List out = {0};
   Str8ListPushF(arena, &out, "path = %S\n", editor->file);
   Str8ListPushF(arena, &out, "cursor = %llu\n", (unsigned long long)editor->cursor);
   Str8ListPushF(arena, &out, "disk_time = %llu\n", (unsigned long long)editor->file_modified);
   Str8ListPushF(arena, &out, "text = %llu\n", (unsigned long long)text.size);
   Str8ListPush(arena, &out, text);
   return out;
}

// Written beside the copy, made sure of on disk, then swapped in, as a save
// is: a crash part way leaves the copy from before, not half of a new one.
PRIVATE B32
_Recovery_WriteFile(String8 path, String8List contents) {
   Temp    scratch = ScratchBegin(0, 0);
   String8 tmp_path = PushStr8F(scratch.arena, "%S.tmp", path);
   B32     result = 0;
   File    tmp = FileOpen(AccessFlag_Write, tmp_path);
   if (!FileMatch(tmp, FileZero())) {
      U64 written = FileWriteList(tmp, 0, contents);
      B32 flushed = FileFlush(tmp);
      FileClose(tmp);
      result = (written == contents.total_size && flushed && ReplaceFilePath(path, tmp_path));
      if (!result) {
         DeleteFileAtPath(tmp_path);
      }
   }
   ScratchEnd(scratch);
   return result;
}

// The frame step. editor is the deck's, 0 for a folder of images; folder is
// where the copy goes and now_us the time, handed in so the tests can use
// their own.
PRIVATE void
_Recovery_Update(Editor_Editor* editor, String8 folder, U64 now_us) {
   // A copy nothing needs any more: the text was saved, undone back to what
   // is saved, or another deck is open.
   if (editor == 0 || !Editor_HasUnsavedChanges(editor)) {
      _recovery.is_behind = 0;
      if (_recovery.copy_path.size != 0) {
         DeleteFileAtPath(_recovery.copy_path);
         _Recovery_SetCopyPath(Str8Zero());
         _recovery.is_restoring = 0;
      }
      return;
   }
   if (_recovery.copy_path.size != 0 && _recovery.copy_edit_count == editor->edit_count) {
      return;
   }

   if (!_recovery.is_behind) {
      _recovery.is_behind = 1;
      _recovery.behind_since_us = now_us;
      _recovery.seen_edit_count = editor->edit_count;
      _recovery.last_change_us = now_us;
   } else if (_recovery.seen_edit_count != editor->edit_count) {
      _recovery.seen_edit_count = editor->edit_count;
      _recovery.last_change_us = now_us;
   }

   B32 is_due = (now_us - _recovery.last_change_us >= _RECOVERY_STILL_US || now_us - _recovery.behind_since_us >= _RECOVERY_MAX_WAIT_US);
   // A restored deck keeps the copy it came from, under its "restoring" name,
   // for the longer wait whatever the text does: a slideshow that ends within
   // that time leaves it for the next start to set aside.
   if (_recovery.is_restoring) {
      is_due = (now_us - _recovery.behind_since_us >= _RECOVERY_MAX_WAIT_US);
   }
   if (!is_due) {
      return;
   }

   Temp    scratch = ScratchBegin(0, 0);
   String8 path = PushStr8F(scratch.arena, "%S\\%u.txt", folder, GetProcessInfo()->pid);
   MakeDirectory(folder);
   B32 wrote = _Recovery_WriteFile(path, _Recovery_CopyContents(scratch.arena, editor));
   if (wrote) {
      // The copy it was restored from goes.
      if (!Str8Match(_recovery.copy_path, path, StringMatchFlag_CaseInsensitive)) {
         if (_recovery.copy_path.size != 0) {
            DeleteFileAtPath(_recovery.copy_path);
         }
         _Recovery_SetCopyPath(path);
      }
      _recovery.copy_edit_count = editor->edit_count;
      _recovery.is_restoring = 0;
   } else if (!_recovery.write_failed) {
      LogUserErrorF("recovery: could not write %S - unsaved text is not being kept for a crash.\n", path);
   }
   // Behind again from the next frame when the write failed, so it is tried
   // again after the same wait.
   _recovery.write_failed = !wrote;
   _recovery.is_behind = 0;
   ScratchEnd(scratch);
}

void
Recovery_FrameStep(const App_State* app_state) {
   Temp scratch = ScratchBegin(0, 0);
   _Recovery_Update(app_state->editor, _Recovery_Folder(scratch.arena), NowTimeUS());
   ScratchEnd(scratch);
}

void
Recovery_Shutdown(void) {
   if (_recovery.copy_path.size != 0) {
      DeleteFileAtPath(_recovery.copy_path);
      _Recovery_SetCopyPath(Str8Zero());
   }
}

////////////////////////////////
//~ bgz: putting a copy back

// A copy that is not put back: renamed so no start tries it again, and the
// log says where it is. why ends the sentence "... was not put back: ".
PRIVATE void
_Recovery_SetAside(String8 path, char* why) {
   Temp    scratch = ScratchBegin(0, 0);
   String8 kept = PushStr8F(scratch.arena, "%S\\not_restored_%S", Str8ChopLastSlash(path), Str8SkipLastSlash(path));
   if (!ReplaceFilePath(kept, path)) {
      kept = path;
   }
   LogUserErrorF("Recovery: unsaved text was not put back: %s. It is kept in %S, below that file's first four lines.\n", why, kept);
   ScratchEnd(scratch);
}

// The value of "<key><value>" when that is the first line of *data, which
// then starts at the line after it. 0, and nothing changed, when it is not.
PRIVATE B32
_Recovery_TakeLine(String8* data, String8 key, String8* value) {
   U64     line_end = Str8FindNeedle(*data, 0, Str8Lit("\n"), 0);
   String8 line = Str8Prefix(*data, line_end);
   B32     result = (line_end < data->size && Str8Match(Str8Prefix(line, key.size), key, 0));
   if (result) {
      *value = Str8Skip(line, key.size);
      *data = Str8Skip(*data, line_end + 1);
   }
   return result;
}

// The same for a line whose value is a whole number.
PRIVATE B32
_Recovery_TakeNumber(String8* data, String8 key, U64* number) {
   String8 value = {0};
   U64     digits = 0;
   B32     result = _Recovery_TakeLine(data, key, &value);
   if (result) {
      *number = U64FromStr8Digits(value, &digits);
      result = (digits != 0 && digits == value.size);
   }
   return result;
}

// A copy's file, read - see the top of this file. path and text point into
// data.
typedef struct _Recovery_Copy _Recovery_Copy;
struct _Recovery_Copy {
   B32     ok; // every line was there, and as much text as the last one says
   String8 path;
   U64     cursor;
   U64     disk_time;
   String8 text;
};

PRIVATE _Recovery_Copy
_Recovery_ParseCopy(String8 data) {
   _Recovery_Copy copy = {0};
   U64            text_size = 0;
   copy.ok = (_Recovery_TakeLine(&data, Str8Lit("path = "), &copy.path) && _Recovery_TakeNumber(&data, Str8Lit("cursor = "), &copy.cursor) &&
              _Recovery_TakeNumber(&data, Str8Lit("disk_time = "), &copy.disk_time) && _Recovery_TakeNumber(&data, Str8Lit("text = "), &text_size) &&
              data.size == text_size && copy.path.size != 0);
   copy.text = data;
   return copy;
}

// The startup step, with the folder handed in for the tests. Of the copies
// whose slideshow is no longer running, the newest is claimed - renamed to
// this one's - and gets a Recovery_RestoreCopy; the others are set aside.
PRIVATE void
_Recovery_PushRestores(StateOp_List* ops, String8 folder) {
   Temp scratch = ScratchBegin(&ops->arena, 1);

   // The names first: files are renamed below, and a folder being walked may
   // hand a renamed file out again.
   String8List names = {0};
   U64         name_count = 0;
   if (PropertiesFromFilePath(folder).flags & FilePropertyFlag_IsFolder) {
      FileIter* it = FileIterBegin(scratch.arena, folder, FileIterFlag_SkipFolders | FileIterFlag_SkipHiddenFiles);
      for (FileInfo info = {0}; FileIterNext(scratch.arena, it, &info);) {
         Str8ListPush(scratch.arena, &names, PushStr8Copy(scratch.arena, info.name));
         name_count += 1;
      }
      FileIterEnd(it);
   }

   String8  program = ProgramFileName(scratch.arena, Str8Lit("slideshow"));
   U32      own_pid = GetProcessInfo()->pid;
   String8* candidates = PushArray(scratch.arena, String8, name_count + 1);
   U64      candidate_count = 0;
   U64      newest = 0;
   for (String8Node* node = names.first; node != 0; node = node->next) {
      String8 name = node->string;
      String8 path = PushStr8F(scratch.arena, "%S\\%S", folder, name);
      U64     digits = 0;
      U64     pid = U64FromStr8Digits(name, &digits);

      // Not named <pid>...: one set aside earlier, or not recovery's at all.
      if (digits == 0 || digits >= name.size || (name.str[digits] != '_' && name.str[digits] != '.')) {
         continue;
      }
      // Its slideshow is running, so it is that one's. This one has written
      // nothing yet: a file with its own ID is from one before it that had
      // the same.
      if (pid != own_pid && ProcessIDIsRunning((U32)pid, program)) {
         continue;
      }

      if (!Str8Match(Str8SkipLastDot(name), Str8Lit("txt"), StringMatchFlag_CaseInsensitive)) {
         // A write that never finished (.tmp).
         DeleteFileAtPath(path);
      } else if (Str8Match(Str8Prefix(Str8Skip(name, digits + 1), 10), Str8Lit("restoring_"), 0)) {
         _Recovery_SetAside(path, "the slideshow ended while putting it back last time, or just after");
      } else {
         if (candidate_count == 0 || PropertiesFromFilePath(path).modified > PropertiesFromFilePath(candidates[newest]).modified) {
            newest = candidate_count;
         }
         candidates[candidate_count] = path;
         candidate_count += 1;
      }
   }

   for (U64 i = 0; i < candidate_count; i += 1) {
      if (i != newest) {
         _Recovery_SetAside(candidates[i], "a newer copy was put back in its place");
         continue;
      }
      String8 claimed = PushStr8F(ops->arena, "%S\\%u_restoring_%S", folder, own_pid, Str8SkipLastSlash(candidates[i]));
      if (ReplaceFilePath(claimed, candidates[i])) {
         StateOp_Recovery_RestoreCopy(ops)->copy_path = claimed;
      }
   }

   ScratchEnd(scratch);
}

void
Recovery_RestoreAtStartup(StateOp_List* ops) {
   Temp scratch = ScratchBegin(&ops->arena, 1);
   _Recovery_PushRestores(ops, _Recovery_Folder(scratch.arena));
   ScratchEnd(scratch);
}

void
Recovery_RestoreCopy(App_State* app_state, StateOp_List* ops, Recovery_RestoreCopyOpParams* params) {
   Temp           scratch = ScratchBegin(&ops->arena, 1);
   _Recovery_Copy copy = _Recovery_ParseCopy(DataFromFilePath(scratch.arena, params->copy_path));
   if (!copy.ok) {
      _Recovery_SetAside(params->copy_path, "its copy is damaged");
      ScratchEnd(scratch);
      return;
   }

   // The copy's deck, if it is not the one open already.
   Editor_Editor* editor = app_state->editor;
   if (editor == 0 || !Str8Match(editor->file, copy.path, StringMatchFlag_CaseInsensitive)) {
      if (FR_OpenPath(app_state, copy.path)) {
         app_state->open.show = 0;
      }
      editor = app_state->editor;
   }
   if (editor == 0 || !Str8Match(editor->file, copy.path, StringMatchFlag_CaseInsensitive)) {
      _Recovery_SetAside(params->copy_path, "its deck's file could not be opened");
      ScratchEnd(scratch);
      return;
   }
   if (Editor_HasUnsavedChanges(editor)) {
      _Recovery_SetAside(params->copy_path, "the deck open already has unsaved text");
      ScratchEnd(scratch);
      return;
   }

   // One change over the whole text, as its own undo step: undo gives what
   // the file holds.
   if (!Str8Match(Editor_Text(editor), copy.text, 0)) {
      U64 undo_before = editor->undo_count;
      Editor_ReplaceRange(editor, 0, editor->size, copy.text);
      Editor_JoinUndoSince(editor, undo_before);
      Editor_SetCursor(editor, Min(copy.cursor, editor->size));
   }

   if (Editor_HasUnsavedChanges(editor)) {
      // Something else wrote the file since this text was typed over it. The
      // text comes back all the same, and a save writes over the file.
      B32 file_changed = ((U64)editor->file_modified != copy.disk_time);

      // From here the copy is the deck's, as if this run had written it.
      // Behind on purpose: the frame step writes a copy of this run's own
      // once the wait for a restored one is over.
      _Recovery_SetCopyPath(params->copy_path);
      _recovery.copy_edit_count = max_U64;
      _recovery.is_restoring = 1;
      _recovery.is_behind = 0;

      if (file_changed) {
         StateOp_App_Notice(ops)->notice = Str8Lit("Unsaved text brought back after a crash. Its file has changed since: Ctrl+S writes over it");
         LogUserWarningF("Recovered the unsaved text of %S. The file has changed on disk since: saving writes over it. Undo gives the file as it is now.\n",
                         copy.path);
      } else {
         StateOp_App_Notice(ops)->notice = Str8Lit("Unsaved text brought back after a crash: Ctrl+S keeps it, Ctrl+Z takes it back");
         LogUserWarningF("Recovered the unsaved text of %S. Undo gives the file as it is on disk.\n", copy.path);
      }
   } else {
      // The file holds this text already.
      DeleteFileAtPath(params->copy_path);
   }

   ScratchEnd(scratch);
}
STATE_OP(Recovery_RestoreCopy)
