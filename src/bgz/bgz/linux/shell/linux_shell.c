////////////////////////////////
//~ bgz: Shell, Linux
//
// bgz's own shell functions that need the OS. bgz/shell/shell.c has the
// rest.

exported void
ShShowInFileBrowser(String8 path) {
   sh_show_in_file_browser(path);
}

// xdg-open, which every freedesktop.org desktop has.
exported B32
ShOpen(String8 target) {
   B32     result = 0;
   Temp    scratch = scratch_begin(0, 0);
   String8 xdg_open = ProgramPathFromName(scratch.arena, str8_lit("xdg-open"));
   if (xdg_open.size != 0) {
      ProcessRunParams params = {0};
      params.executable = xdg_open;
      str8_list_push(scratch.arena, &params.arguments, target);
      ProcessRunResult run = ProcessRun(scratch.arena, &params);
      result = (run.exited && run.exit_code == 0);
   }
   scratch_end(scratch);
   return result;
}

//- bgz: trash
//
// The freedesktop.org trash, which file managers show and restore from: the
// file moves into <trash>/files, with <trash>/info/<name>.trashinfo saying
// where it was and when. The user's trash is $XDG_DATA_HOME/Trash
// (~/.local/share/Trash); a file on another drive (WSL's /mnt/d) goes in
// that drive's own, <top>/.Trash-<uid>, since a rename cannot cross drives.

// The folder at the top of path's drive: the last one up from it on the
// same device.
internal String8
LNX_ShDriveTop(Arena* arena, String8 path) {
   String8     result = str8_chop_last_slash(path);
   struct stat st = {0};
   if (stat((char*)push_str8_copy(arena, result).str, &st) == 0) {
      for (;;) {
         String8     parent = str8_chop_last_slash(result);
         struct stat parent_st = {0};
         if (parent.size == 0 || parent.size == result.size) {
            result = parent.size == 0 ? str8_lit("/") : result;
            break;
         }
         if (stat((char*)push_str8_copy(arena, parent).str, &parent_st) != 0 || parent_st.st_dev != st.st_dev) {
            break;
         }
         result = parent;
      }
   }
   return result;
}

// path, %-encoded where the spec asks (all but unreserved bytes and '/').
internal String8
LNX_ShTrashPathEncoded(Arena* arena, String8 path) {
   String8List parts = {0};
   for (U64 i = 0; i < path.size; i += 1) {
      U8 c = path.str[i];
      if (char_is_alpha(c) || char_is_digit(c, 10) || c == '/' || c == '-' || c == '_' || c == '.' || c == '~') {
         str8_list_push(arena, &parts, str8(path.str + i, 1));
      }
      else {
         str8_list_pushf(arena, &parts, "%%%02X", c);
      }
   }
   return str8_list_join(arena, &parts, 0);
}

// Moves path (absolute) into trash. 0 when the trash cannot be made or the
// rename fails - EXDEV when trash is on another drive.
internal B32
LNX_ShTrashInto(Arena* arena, String8 trash, String8 path) {
   B32     result = 0;
   String8 files = push_str8f(arena, "%S/files", trash);
   String8 info = push_str8f(arena, "%S/info", trash);
   mkdir((char*)trash.str, 0700);
   mkdir((char*)files.str, 0700);
   mkdir((char*)info.str, 0700);

   time_t    now = time(0);
   struct tm local = {0};
   localtime_r(&now, &local);
   String8 info_text = push_str8f(arena, "[Trash Info]\nPath=%S\nDeletionDate=%04d-%02d-%02dT%02d:%02d:%02d\n", LNX_ShTrashPathEncoded(arena, path),
                                  local.tm_year + 1900, local.tm_mon + 1, local.tm_mday, local.tm_hour, local.tm_min, local.tm_sec);

   // A name not in the trash yet: name, then "name 2", "name 3", ... The
   // .trashinfo is made first (O_EXCL), which claims the name.
   String8 name = str8_skip_last_slash(path);
   for (U32 attempt = 1; attempt < 1000 && !result; attempt += 1) {
      String8 trash_name = attempt == 1 ? name : push_str8f(arena, "%S %u", name, attempt);
      String8 info_path = push_str8f(arena, "%S/%S.trashinfo", info, trash_name);
      int     fd = open((char*)info_path.str, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
      if (fd < 0) {
         if (errno == EEXIST) {
            continue;
         }
         break;
      }

      B32 written = (U64)write(fd, info_text.str, info_text.size) == info_text.size;
      close(fd);

      String8 to = push_str8f(arena, "%S/%S", files, trash_name);
      result = written && rename((char*)push_str8_copy(arena, path).str, (char*)to.str) == 0;
      if (!result) {
         unlink((char*)info_path.str);
      }
      break;
   }

   return result;
}

exported B32
ShMoveToTrash(String8 path) {
   B32  result = 0;
   Temp scratch = scratch_begin(0, 0);

   String8 full = path;
   if (full.size != 0 && full.str[0] != '/') {
      full = push_str8f(scratch.arena, "%S/%S", get_current_path(scratch.arena), path);
   }
   while (full.size > 1 && full.str[full.size - 1] == '/') {
      full.size -= 1;
   }

   char*   data_home = getenv("XDG_DATA_HOME");
   char*   home = getenv("HOME");
   String8 home_trash = data_home != 0 && data_home[0] != 0 ? push_str8f(scratch.arena, "%s/Trash", data_home)
                        : home != 0                         ? push_str8f(scratch.arena, "%s/.local/share/Trash", home)
                                                            : str8_zero();

   if (full.size != 0) {
      if (home_trash.size != 0) {
         result = LNX_ShTrashInto(scratch.arena, home_trash, full);
      }
      if (!result) {
         String8 top = LNX_ShDriveTop(scratch.arena, full);
         String8 drive_trash = push_str8f(scratch.arena, "%S%s.Trash-%u", top, str8_match(top, str8_lit("/"), 0) ? "" : "/", (U32)getuid());
         result = LNX_ShTrashInto(scratch.arena, drive_trash, full);
      }
   }

   scratch_end(scratch);
   return result;
}

//- bgz: picking a file
//
// zenity's dialog, which GNOME and most desktops have (WSLg too, once
// installed: sudo apt install zenity). Without it, as if cancelled.
exported String8
ShPickFile(Arena* arena, String8 title, String8 initial_dir, String8 extension) {
   String8 result = {0};
   Temp    scratch = scratch_begin(&arena, 1);
   String8 zenity = ProgramPathFromName(scratch.arena, str8_lit("zenity"));

   if (zenity.size != 0) {
      ProcessRunParams params = {0};
      params.executable = zenity;
      str8_list_push(scratch.arena, &params.arguments, str8_lit("--file-selection"));
      if (title.size != 0) {
         str8_list_push(scratch.arena, &params.arguments, push_str8f(scratch.arena, "--title=%S", title));
      }
      if (initial_dir.size != 0) {
         str8_list_push(scratch.arena, &params.arguments, push_str8f(scratch.arena, "--filename=%S/", initial_dir));
      }
      if (extension.size != 0) {
         str8_list_push(scratch.arena, &params.arguments, push_str8f(scratch.arena, "--file-filter=*.%S | *.%S", extension, extension));
         str8_list_push(scratch.arena, &params.arguments, str8_lit("--file-filter=All files | *"));
      }

      ProcessRunResult run = ProcessRun(scratch.arena, &params);
      if (run.exited && run.exit_code == 0) {
         String8 picked = str8_skip_chop_whitespace(run.output);
         if (picked.size != 0) {
            result = push_str8_copy(arena, picked);
         }
      }
   }

   scratch_end(scratch);
   return result;
}
