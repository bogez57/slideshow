////////////////////////////////
//~ bgz: files copied into the deck's folder, in the background
//
// A video dropped on the edit screen belongs in the deck's folder, with the
// deck's other pictures, and a video can be very large. So it is not waited
// for:
//
//  1. The slide gets its picture line at once, naming the file as it will
//     be in the deck's folder.
//  2. Until the file is there, the deck is told that its path stands for
//     the original's (Deck_SetPathAlias), and the video plays from where it
//     was dropped from.
//  3. A thread copies the file, a piece at a time, under another name
//     (name.copying), and gives it its real name when it is whole: a copy
//     that is cut short never looks like the video.
//  4. When the copy is whole and the video is not playing, the slide is
//     moved over to it, at the point the video was at. A video that is
//     playing is left to play: it is moved over when it is paused or ends.
//
// A copy that fails leaves the video playing from where it is, and says so.
// Closing the program while one is still going asks once, as unsaved changes
// do: the picture line would name a file that is not there.

#define _FILE_COPY_PIECE_SIZE MB(4)

struct FileCopy_Job {
   FileCopy_Job* next;
   Arena*    arena;
   String8   src; // the original
   String8   dst; // in the deck's folder
   String8   tmp; // what it is called there until it is whole
   Thread    thread;
   Mutex     mutex;

   //- bgz: under the mutex
   B32 cancel; // asked to stop
   B32 done;   // the thread is through, one way or the other
   B32 ok;     // dst is there, whole

   //- bgz: the main thread's
   B32 said_waiting; // that the copy is whole and waits for the video to stop
};

PRIVATE void
_FileCopy_Thread(void* p) {
   FileCopy_Job* job = (FileCopy_Job*)p;
   SetThreadNameF("file copy");

   Arena* arena = ArenaAlloc();
   // Shared: the video is played from the original while it is copied, and
   // the original is not ours to lock.
   File   in = FileOpen(AccessFlag_Read | AccessFlag_ShareRead | AccessFlag_ShareWrite, job->src);
   File   out = FileOpen(AccessFlag_Write, job->tmp);
   B32    ok = (!FileMatch(in, FileZero()) && !FileMatch(out, FileZero()));
   B32    cancelled = 0;

   if (ok) {
      U64 size = PropertiesFromFile(in).size;
      for (U64 off = 0; off < size && ok;) {
         MutexTake(job->mutex);
         cancelled = job->cancel;
         MutexDrop(job->mutex);
         if (cancelled) {
            ok = 0;
            break;
         }

         ArenaClear(arena);
         String8 piece = StringFromFileRange(arena, in, R1U64(off, Min(off + _FILE_COPY_PIECE_SIZE, size)));
         if (piece.size == 0 || FileWrite(out, R1U64(off, off + piece.size), piece.str) != piece.size) {
            ok = 0;
         }
         off += piece.size;
      }
   }

   if (!FileMatch(in, FileZero())) {
      FileClose(in);
   }
   if (!FileMatch(out, FileZero())) {
      FileClose(out);
   }
   if (ok) {
      ok = ReplaceFilePath(job->dst, job->tmp);
   }
   if (!ok) {
      DeleteFileAtPath(job->tmp);
   }
   ArenaRelease(arena);

   MutexTake(job->mutex);
   job->ok = ok;
   job->done = 1;
   MutexDrop(job->mutex);
}

// Whether dst is being copied to already.
B32
FileCopy_IsCopyingTo(const App_State* app_state, String8 dst) {
   B32 result = 0;
   for (FileCopy_Job* job = app_state->file_copy.first; job != 0; job = job->next) {
      if (Str8Match(job->dst, dst, StringMatchFlag_CaseInsensitive)) {
         result = 1;
         break;
      }
   }
   return result;
}

// Starts copying src to dst, and has dst stand for src in the deck until
// the copy has taken over.
void
FileCopy_Start(App_State* app_state, String8 src, String8 dst) {
   Arena*    arena = ArenaAlloc();
   FileCopy_Job* job = PushArray(arena, FileCopy_Job, 1);
   job->arena = arena;
   job->src = PushStr8Copy(arena, src);
   job->dst = PushStr8Copy(arena, dst);
   job->tmp = PushStr8F(arena, "%S.copying", dst);
   job->mutex = MutexAlloc();

   Deck_SetPathAlias(job->dst, job->src);

   job->next = app_state->file_copy.first;
   app_state->file_copy.first = job;
   job->thread = ThreadLaunch(_FileCopy_Thread, job);
   LogInfoF("Copying %S to %S\n", src, dst);
}

// Whether a copy is still being made.
B32
FileCopy_IsBusy(const App_State* app_state) {
   B32 result = 0;
   for (FileCopy_Job* job = app_state->file_copy.first; job != 0; job = job->next) {
      MutexTake(job->mutex);
      B32 done = job->done;
      MutexDrop(job->mutex);
      if (!done) {
         result = 1;
         break;
      }
   }
   return result;
}

PRIVATE void
_FileCopy_Release(FileCopy_Job* job) {
   ThreadJoin(job->thread, max_U64);
   MutexRelease(job->mutex);
   ArenaRelease(job->arena);
}

// Once a frame: a copy that is through is taken over to, if its video is not
// playing, or given up on.
void
FileCopy_Update(App_State* app_state) {
   Deck_Deck* deck = app_state->deck;

   FileCopy_Job** link = &app_state->file_copy.first;
   for (FileCopy_Job* job = *link; job != 0; job = *link) {
      MutexTake(job->mutex);
      B32 done = job->done;
      B32 ok = job->ok;
      MutexDrop(job->mutex);

      B32 is_finished = 0; // nothing more to do for it
      if (done && !ok) {
         // The alias stays: the video goes on playing from where it is, for
         // as long as the program runs.
         LogUserErrorF("Could not copy %S to %S\n", job->src, job->dst);
         StateOp_App_Notice(app_state->op_list)->notice = Str8Lit("Could not copy the video into the deck's folder. It plays from the original.");
         is_finished = 1;
      } else if (done) {
         B32 is_playing = 0;
         for (U64 i = 0; i < deck->slide_count && !is_playing; i += 1) {
            for (U64 k = 0; k < deck->slides[i].picture_count; k += 1) {
               Deck_Picture* picture = &deck->slides[i].pictures[k];
               if (picture->video != 0 && Video_IsPlaying(picture->video) &&
                   Str8Match(picture->path, job->dst, StringMatchFlag_CaseInsensitive)) {
                  is_playing = 1;
                  break;
               }
            }
         }

         if (is_playing) {
            if (!job->said_waiting) {
               job->said_waiting = 1;
               LogInfoF("%S is copied. The slide moves over to it when its video stops\n", job->dst);
            }
         } else {
            // From here on the path is its own. Every slide showing the
            // file is opened again, on the copy, where it was.
            Deck_ClearPathAlias(job->dst);
            for (U64 i = 0; i < deck->slide_count; i += 1) {
               for (U64 k = 0; k < deck->slides[i].picture_count; k += 1) {
                  Deck_Picture* picture = &deck->slides[i].pictures[k];
                  // One that could not be opened from the original is tried
                  // again too, now that the file is where the slide says.
                  if ((picture->video != 0 || picture->load_failed) &&
                      Str8Match(picture->path, job->dst, StringMatchFlag_CaseInsensitive)) {
                     F64 position_s = (picture->video != 0) ? Video_Position(picture->video) : 0;
                     Deck_ReopenPicture(picture);
                     if (picture->video != 0 && position_s > 0) {
                        Video_Seek(picture->video, position_s);
                     }
                  }
               }
            }
            LogInfoF("%S is copied, and used from now on\n", job->dst);
            StateOp_App_Notice(app_state->op_list)->notice = Str8Lit("Video copied into the deck's folder");
            g_edit_screen_view.pictures_scanned_us = 0; // the list of pictures, if open, is out of date
            is_finished = 1;
         }
      }

      if (is_finished) {
         *link = job->next;
         _FileCopy_Release(job);
      } else {
         link = &job->next;
      }
   }
}

// At exit: every copy still going is stopped, and what it had written is
// deleted.
void
FileCopy_CancelAll(App_State* app_state) {
   for (FileCopy_Job* job = app_state->file_copy.first, *next = 0; job != 0; job = next) {
      next = job->next;
      MutexTake(job->mutex);
      job->cancel = 1;
      MutexDrop(job->mutex);
      _FileCopy_Release(job);
   }
   app_state->file_copy.first = 0;
}
