// The Digital Grove Codebase
// Copyright (c) 2024 Ryan Fleury. All rights reserved.

////////////////////////////////
//~ bgz: Linux
//
// bgz's base functions that need the OS, for Linux. Processes and pipes are
// raddebugger's (rad/linux/base/linux_base.c: process_launch, file_pipe_*,
// process_group_*); the rest - file watching, the pipe server, secrets, the
// crash report - raddebugger has no Linux version of.

#include <sys/inotify.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/eventfd.h>
#include <sys/resource.h>

////////////////////////////////
//~ bgz: Child Process Storage

global pthread_mutex_t lnx_bgz_process_mutex = PTHREAD_MUTEX_INITIALIZER;
global Arena*          lnx_bgz_process_arena = 0;
global LNX_Process*    lnx_bgz_first_free_process = 0;

internal LNX_Process*
LNX_ProcessAlloc(void) {
   LNX_Process* result = 0;
   pthread_mutex_lock(&lnx_bgz_process_mutex);
   {
      if (lnx_bgz_process_arena == 0) {
         lnx_bgz_process_arena = arena_alloc();
      }
      result = lnx_bgz_first_free_process;
      if (result != 0) {
         SLLStackPop(lnx_bgz_first_free_process);
      }
      else {
         result = push_array_no_zero(lnx_bgz_process_arena, LNX_Process, 1);
      }
      MemoryZeroStruct(result);
   }
   pthread_mutex_unlock(&lnx_bgz_process_mutex);
   return result;
}

internal void
LNX_ProcessRelease(LNX_Process* process) {
   pthread_mutex_lock(&lnx_bgz_process_mutex);
   {
      SLLStackPush(lnx_bgz_first_free_process, process);
   }
   pthread_mutex_unlock(&lnx_bgz_process_mutex);
}

////////////////////////////////
//~ bgz: Directory Watching
//
// inotify, non-blocking, so a poll only takes what has come in. inotify
// watches one folder at a time: a recursive watch has one per folder, and adds
// one for each folder that appears - reporting what is already in it, which
// came before its watch.

typedef struct LNX_FileWatchDir LNX_FileWatchDir;
struct LNX_FileWatchDir
{
   int     wd; // -1 once inotify has dropped it
   String8 path;
};

struct FileWatch {
   Arena*            arena; // its own: folders are added as they appear
   int               fd;
   B32               recursive;
   LNX_FileWatchDir* dirs;
   U64               dir_count;
   U64               dir_cap;
};

#define LNX_FILE_WATCH_MASK (IN_CREATE | IN_DELETE | IN_MODIFY | IN_MOVED_FROM | IN_MOVED_TO | IN_CLOSE_WRITE | IN_DELETE_SELF | IN_MOVE_SELF)

// Watches path and, when recursive, every folder under it. Each path in the
// folders added is pushed onto changes, when it is given.
internal void
LNX_FileWatchAdd(FileWatch* watch, String8 path, Arena* arena, String8List* changes) {
   Temp scratch = scratch_begin(&arena, 1);
   int  wd = inotify_add_watch(watch->fd, (char*)push_str8_copy(scratch.arena, path).str, LNX_FILE_WATCH_MASK | IN_ONLYDIR);

   if (wd >= 0) {
      if (watch->dir_count == watch->dir_cap) {
         U64               cap = Max(64, watch->dir_cap * 2);
         LNX_FileWatchDir* dirs = push_array(watch->arena, LNX_FileWatchDir, cap);
         if (watch->dir_count != 0) {
            MemoryCopy(dirs, watch->dirs, watch->dir_count * sizeof(LNX_FileWatchDir));
         }
         watch->dirs = dirs;
         watch->dir_cap = cap;
      }
      watch->dirs[watch->dir_count].wd = wd;
      watch->dirs[watch->dir_count].path = push_str8_copy(watch->arena, path);
      watch->dir_count += 1;

      if (watch->recursive || changes != 0) {
         FileIter* iter = file_iter_begin(scratch.arena, path, 0);
         FileInfo  info = {0};
         while (file_iter_next(scratch.arena, iter, &info)) {
            String8 child = push_str8f(scratch.arena, "%S/%S", path, info.name);
            if (changes != 0) {
               str8_list_push(arena, changes, push_str8_copy(arena, child));
            }
            if (watch->recursive && (info.props.flags & FilePropertyFlag_IsFolder)) {
               LNX_FileWatchAdd(watch, child, arena, changes);
            }
         }
         file_iter_end(iter);
      }
   }

   scratch_end(scratch);
}

internal LNX_FileWatchDir*
LNX_FileWatchDirFromWD(FileWatch* watch, int wd) {
   LNX_FileWatchDir* result = 0;
   for (U64 i = 0; i < watch->dir_count; i += 1) {
      if (watch->dirs[i].wd == wd) {
         result = &watch->dirs[i];
         break;
      }
   }
   return result;
}

exported FileWatch*
FileWatchOpen(Arena* arena, String8 dir_path, B32 recursive) {
   FileWatch* result = 0;
   int        fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);

   if (fd >= 0) {
      Arena* watch_arena = arena_alloc();
      result = push_array(arena, FileWatch, 1);
      result->arena = watch_arena;
      result->fd = fd;
      result->recursive = recursive;

      // Windows' paths have no slash at the end; neither do these.
      String8 path = dir_path;
      while (path.size > 1 && (path.str[path.size - 1] == '/' || path.str[path.size - 1] == '\\')) {
         path.size -= 1;
      }
      LNX_FileWatchAdd(result, path, arena, 0);

      if (result->dir_count == 0) {
         close(fd);
         arena_release(watch_arena);
         result = 0;
      }
   }

   return result;
}

exported FileChanges
FileWatchPoll(Arena* arena, FileWatch* watch) {
   FileChanges result = {0};

   if (watch != 0) {
      // Aligned for struct inotify_event, as inotify(7) asks.
      U8 buffer[16 * 1024] __attribute__((aligned(__alignof__(struct inotify_event))));

      for (;;) {
         ssize_t size = read(watch->fd, buffer, sizeof(buffer));
         if (size <= 0) {
            // EAGAIN: nothing more for now. Anything else: changes may have
            // been lost, so the caller rescans.
            if (size < 0 && errno != EAGAIN && errno != EINTR) {
               result.overflowed = 1;
            }
            break;
         }

         for (U8* at = buffer; at < buffer + size;) {
            struct inotify_event* event = (struct inotify_event*)at;
            at += sizeof(struct inotify_event) + event->len;

            if (event->mask & IN_Q_OVERFLOW) {
               result.overflowed = 1;
               continue;
            }

            LNX_FileWatchDir* dir = LNX_FileWatchDirFromWD(watch, event->wd);
            if (dir == 0) {
               continue;
            }

            String8 path = event->len != 0 ? push_str8f(arena, "%S/%s", dir->path, event->name) : push_str8_copy(arena, dir->path);
            str8_list_push(arena, &result.paths, path);

            if (watch->recursive && (event->mask & IN_ISDIR) && (event->mask & (IN_CREATE | IN_MOVED_TO))) {
               LNX_FileWatchAdd(watch, path, arena, &result.paths);
            }

            if (event->mask & IN_IGNORED) {
               dir->wd = -1;
            }
         }
      }
   }

   return result;
}

exported void
FileWatchClose(FileWatch* watch) {
   if (watch != 0) {
      close(watch->fd);
      arena_release(watch->arena);
      MemoryZeroStruct(watch);
   }
}

////////////////////////////////
//~ bgz: Child Processes
//
// The command through /bin/sh -c, in a process group of its own so killing it
// kills what it started too (a build's compiler). stdout and stderr share one
// pipe; stdin is /dev/null.

exported ChildProcess
ChildProcessLaunch(String8 command, String8 working_directory) {
   LNX_Process* lnx_proc = LNX_ProcessAlloc();
   Temp         scratch = scratch_begin(0, 0);

   FilePair output = file_pipe_make(0, 0);
   File     null_file = file_open(AccessFlag_Read, str8_lit("/dev/null"));

   ProcessLaunchParams params = {0};
   str8_list_push(scratch.arena, &params.cmd_line, str8_lit("/bin/sh"));
   str8_list_push(scratch.arena, &params.cmd_line, str8_lit("-c"));
   str8_list_push(scratch.arena, &params.cmd_line, command);
   params.path = working_directory;
   params.inherit_env = 1;
   params.process_group = process_group_make(0);
   params.stdout_file = output.write;
   params.stderr_file = output.write;
   params.stdin_file = null_file;

   if (!file_match(output.read, file_zero()) && !file_match(null_file, file_zero())) {
      lnx_proc->process = process_launch(&params);
   }

   if (!file_match(output.write, file_zero())) {
      file_close(output.write);
   }
   if (!file_match(null_file, file_zero())) {
      file_close(null_file);
   }

   lnx_proc->group = params.process_group;
   if (process_match(lnx_proc->process, process_zero())) {
      lnx_proc->status.launch_failed = 1;
      if (!file_match(output.read, file_zero())) {
         file_close(output.read);
      }
      process_group_close(lnx_proc->group);
   }
   else {
      lnx_proc->status.running = 1;
      lnx_proc->read = output.read;
   }

   scratch_end(scratch);

   ChildProcess result = {0};
   result.u64[0] = IntFromPtr(lnx_proc);
   return result;
}

exported void
ChildProcessRelease(ChildProcess handle) {
   LNX_Process* lnx_proc = (LNX_Process*)PtrFromInt(handle.u64[0]);
   if (!lnx_proc->status.launch_failed) {
      if (lnx_proc->status.running) {
         kill(-(pid_t)pid_from_process(lnx_proc->process), SIGKILL);
      }
      if (!lnx_proc->reaped) {
         process_join(lnx_proc->process, max_U64, 0);
      }
      file_close(lnx_proc->read);
      process_group_close(lnx_proc->group);
   }
   LNX_ProcessRelease(lnx_proc);
}

exported String8
ChildProcessReadOutput(Arena* arena, ChildProcess process) {
   LNX_Process* lnx_proc = (LNX_Process*)PtrFromInt(process.u64[0]);

   //- if the process has exited, save the exit code.
   B32 proc_exit = 0;
   if (lnx_proc->status.running) {
      U64 exit_code = 0;
      if (process_poll(lnx_proc->process, &exit_code)) {
         proc_exit = 1;
         lnx_proc->status.exit_code = (U32)exit_code;
      }
   }

   //- read anything that is ready on the pipe.
   String8 result = {0};
   B32     success = 0;
   if (lnx_proc->status.running &&
       !lnx_proc->status.launch_failed &&
       !lnx_proc->status.read_failed &&
       !lnx_proc->status.kill_failed) {
      U64 read_size = file_pipe_bytes_available(lnx_proc->read);
      if (read_size == 0) {
         success = 1;
      }
      else {
         result.str = push_array_no_zero(arena, U8, read_size);
         result.size = file_pipe_read(lnx_proc->read, result.str, read_size);
         success = result.size == read_size;
      }
   }

   //- mark failure.
   if (!success) {
      lnx_proc->status.read_failed = 1;
   }

   //- mark exits.
   if (proc_exit) {
      lnx_proc->status.running = 0;
      process_join(lnx_proc->process, 0, 0);
      lnx_proc->reaped = 1;
   }

   return result;
}

exported void
ChildProcessKill(ChildProcess process) {
   LNX_Process* lnx_proc = (LNX_Process*)PtrFromInt(process.u64[0]);
   B32          success = 0;
   if (lnx_proc->status.running) {
      if (kill(-(pid_t)pid_from_process(lnx_proc->process), SIGKILL) == 0) {
         success = 1;
      }
   }
   if (!success) {
      lnx_proc->status.kill_failed = 1;
   }
   else {
      lnx_proc->status.running = 0;
      lnx_proc->status.was_killed = 1;
   }
}

// ChildProcessKill already ends the whole process group the command runs in.
exported void
ChildProcessKillTree(ChildProcess process) {
   ChildProcessKill(process);
}

exported U64
PIDFromChildProcess(ChildProcess process) {
   LNX_Process* lnx_proc = (LNX_Process*)PtrFromInt(process.u64[0]);
   U64          result = pid_from_process(lnx_proc->process);
   return result;
}

exported ChildProcessStatus
StatusFromChildProcess(ChildProcess process) {
   LNX_Process*       lnx_proc = (LNX_Process*)PtrFromInt(process.u64[0]);
   ChildProcessStatus result = lnx_proc->status;
   return result;
}

////////////////////////////////
//~ bgz: Running A Tool @Added(ProcessRun)
//
// raddebugger's process_launch with three pipes, in a process group that is
// killed on close - which is how what the tool left running is ended on
// return. One thread: a poll over the three pipes, so neither side can fill a
// pipe and wait on the other.

internal B32
LNX_SetNonBlocking(File file) {
   int fd = (int)file.u64[0];
   int flags = fcntl(fd, F_GETFL);
   return flags != -1 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

exported ProcessRunResult
ProcessRun(Arena* arena, ProcessRunParams* params) {
   ProcessRunResult result = {0};
   result.launch_failed = 1;
   Temp         scratch = scratch_begin(&arena, 1);
   FilePair     pipes[3] = {0}; // stdin, stdout, stderr
   String8List  chunks[3] = {0};
   ProcessGroup group = {0};
   Process      process = {0};
   B32          completed = 0;
   U64          started_us = now_time_us();

   do {
      // A string with a 0 in it would end early. Rejected rather than
      // running something else.
      B32 invalid = params->executable.size == 0;
      String8List values = {0};
      str8_list_push(scratch.arena, &values, params->executable);
      str8_list_push(scratch.arena, &values, params->working_directory);
      for (String8Node* n = params->arguments.first; n != 0; n = n->next) {
         str8_list_push(scratch.arena, &values, n->string);
      }
      for (String8Node* n = values.first; n != 0; n = n->next) {
         for (U64 i = 0; i < n->string.size; i += 1) {
            if (n->string.str[i] == 0) invalid = 1;
         }
      }
      if (invalid) {
         result.os_error = EINVAL;
         break;
      }

      // No PATH search: a name without a folder is in the current one, as
      // on Windows - from before the change to working_directory.
      String8 executable = params->executable;
      if (executable.str[0] != '/') {
         executable = push_str8f(scratch.arena, "%S/%S", get_current_path(scratch.arena), executable);
      }

      B32 pipes_ready = 1;
      for (U32 i = 0; i < 3; i += 1) {
         pipes[i] = file_pipe_make(0, 0);
         if (file_match(pipes[i].read, file_zero())) {
            result.os_error = (U32)errno;
            pipes_ready = 0;
            break;
         }
      }
      if (!pipes_ready) break;

      group = process_group_make(1);

      ProcessLaunchParams launch = {0};
      str8_list_push(scratch.arena, &launch.cmd_line, executable);
      for (String8Node* n = params->arguments.first; n != 0; n = n->next) {
         str8_list_push(scratch.arena, &launch.cmd_line, n->string);
      }
      launch.path = params->working_directory;
      launch.inherit_env = 1;
      launch.process_group = group;
      launch.stdin_file = pipes[0].read;
      launch.stdout_file = pipes[1].write;
      launch.stderr_file = pipes[2].write;

      errno = 0;
      process = process_launch(&launch);

      // The child's ends: closing them here is how the child's going ends
      // the reads below.
      file_close(pipes[0].read);
      file_close(pipes[1].write);
      file_close(pipes[2].write);
      pipes[0].read = pipes[1].write = pipes[2].write = file_zero();

      if (process_match(process, process_zero())) {
         result.os_error = errno != 0 ? (U32)errno : ENOENT;
         break;
      }
      result.launch_failed = 0;

      for (U32 i = 0; i < 3; i += 1) {
         LNX_SetNonBlocking(i == 0 ? pipes[i].write : pipes[i].read);
      }

      U64 input_offset = 0;
      if (params->input.size == 0) {
         file_close(pipes[0].write);
         pipes[0].write = file_zero();
      }

      for (;;) {
         struct pollfd fds[3] = {0};
         nfds_t        fd_count = 0;
         U32           fd_pipe[3] = {0};
         for (U32 i = 0; i < 3; i += 1) {
            File end = i == 0 ? pipes[i].write : pipes[i].read;
            if (!file_match(end, file_zero())) {
               fds[fd_count].fd = (int)end.u64[0];
               fds[fd_count].events = i == 0 ? POLLOUT : POLLIN;
               fd_pipe[fd_count] = i;
               fd_count += 1;
            }
         }

         // Every pipe closed: done once the process is.
         if (fd_count == 0) {
            U64 exit_code = 0;
            if (process_join(process, 0, &exit_code)) {
               result.exited = 1;
               result.exit_code = (U32)exit_code;
               completed = 1;
               break;
            }
         }

         if (params->timeout_us != 0 && now_time_us() - started_us >= params->timeout_us) {
            result.timed_out = 1;
            break;
         }

         int ready = fd_count != 0 ? poll(fds, fd_count, 10) : (usleep(1000), 0);
         if (ready < 0 && errno != EINTR) {
            result.io_failed = 1;
            result.os_error = (U32)errno;
            break;
         }

         for (nfds_t f = 0; f < fd_count && ready > 0; f += 1) {
            U32 i = fd_pipe[f];
            if (fds[f].revents == 0) continue;

            if (i == 0) {
               ssize_t written = write(fds[f].fd, params->input.str + input_offset, params->input.size - input_offset);
               if (written > 0) {
                  input_offset += (U64)written;
               }
               // EPIPE: the child stopped reading. Not an error of ours.
               if (input_offset == params->input.size || (written < 0 && errno != EAGAIN && errno != EINTR)) {
                  file_close(pipes[0].write);
                  pipes[0].write = file_zero();
               }
            }
            else {
               U8      buffer[16384];
               ssize_t amount = read(fds[f].fd, buffer, sizeof(buffer));
               if (amount > 0) {
                  str8_list_push(scratch.arena, &chunks[i], push_str8_copy(scratch.arena, str8(buffer, (U64)amount)));
               }
               else if (amount == 0 || (errno != EAGAIN && errno != EINTR)) {
                  if (amount < 0) {
                     result.io_failed = 1;
                     if (result.os_error == 0) result.os_error = (U32)errno;
                  }
                  file_close(pipes[i].read);
                  pipes[i].read = file_zero();
               }
            }
         }
         if (result.io_failed) break;
      }
   } while (0);

   if (!result.launch_failed && !completed) {
      // Killed with its tree; still exited, with the signal's code.
      kill(-(pid_t)pid_from_process(process), SIGKILL);
      U64 exit_code = 0;
      if (process_join(process, max_U64, &exit_code)) {
         result.exited = 1;
         result.exit_code = (U32)exit_code;
      }
   }
   if (group.u64[0] != 0) {
      process_group_close(group);
   }
   for (U32 i = 0; i < 3; i += 1) {
      if (!file_match(pipes[i].read, file_zero())) file_close(pipes[i].read);
      if (!file_match(pipes[i].write, file_zero())) file_close(pipes[i].write);
   }

   result.output = str8_list_join(arena, &chunks[1], 0);
   result.error = str8_list_join(arena, &chunks[2], 0);
   scratch_end(scratch);
   return result;
}

exported String8
ProgramPathFromName(Arena* arena, String8 name) {
   String8 result = {0};
   Temp    scratch = scratch_begin(&arena, 1);

   if (name.size != 0) {
      String8List candidates = {0};
      if (str8_find_needle(name, 0, str8_lit("/"), 0) < name.size) {
         str8_list_push(scratch.arena, &candidates, name);
      }
      else {
         char*   path_env = getenv("PATH");
         String8 path = str8_cstring(path_env != 0 ? path_env : "/usr/local/bin:/usr/bin:/bin");
         U8      split = ':';
         String8List dirs = str8_split(scratch.arena, path, &split, 1, 0);
         for (String8Node* n = dirs.first; n != 0; n = n->next) {
            str8_list_pushf(scratch.arena, &candidates, "%S/%S", n->string, name);
         }
      }

      for (String8Node* n = candidates.first; n != 0; n = n->next) {
         char*       candidate = (char*)push_str8_copy(scratch.arena, n->string).str;
         struct stat st = {0};
         if (stat(candidate, &st) == 0 && S_ISREG(st.st_mode) && access(candidate, X_OK) == 0) {
            result = push_str8_copy(arena, n->string);
            break;
         }
      }
   }

   scratch_end(scratch);
   return result;
}

exported String8
ProgramFileName(Arena* arena, String8 name) {
   String8 result = push_str8_copy(arena, name);
   return result;
}

exported String8
SharedLibraryFileName(Arena* arena, String8 name) {
   String8 result = push_str8f(arena, "lib%S.so", name);
   return result;
}

exported String8
ShellScriptCommand(Arena* arena, String8 name) {
   String8 result = push_str8f(arena, "./%S.sh", name);
   return result;
}

exported String8
ShellCommandRunWithFallback(Arena* arena, String8 program, String8 arguments, String8 fallback_program, String8 started_path, String8 quit_path) {
   Temp    scratch = scratch_begin(&arena, 1);
   String8 result  = push_str8f(scratch.arena, "\"%S\"%s%S", program, arguments.size != 0 ? " " : "", arguments);
   if (fallback_program.size != 0) {
      result = push_str8f(scratch.arena, "%S; if [ -e \"%S\" ] && [ ! -e \"%S\" ]; then \"%S\" & fi; rm -f \"%S\"",
                          result, started_path, quit_path, fallback_program, quit_path);
   }

   result = push_str8_copy(arena, result);
   scratch_end(scratch);
   return result;
}

////////////////////////////////
//~ bgz: Files

// Not raddebugger's copy_file_path: on Linux that one makes dst even when
// there is no src, keeps what an older dst had past the new end, and returns
// 0 when it worked. dst gets src's permissions, so a program stays one.
exported B32
CopyFilePath(String8 dst, String8 src) {
   B32  result  = 0;
   Temp scratch = scratch_begin(0, 0);
   int  src_fd  = open((char*)push_str8_copy(scratch.arena, src).str, O_RDONLY | O_CLOEXEC);
   struct stat src_stat = {0};
   if (src_fd != -1 && fstat(src_fd, &src_stat) == 0 && S_ISREG(src_stat.st_mode)) {
      int dst_fd = open((char*)push_str8_copy(scratch.arena, dst).str, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, src_stat.st_mode & 0777);
      if (dst_fd != -1) {
         off_t offset = 0;
         for (; offset < src_stat.st_size;) {
            ssize_t sent = sendfile(dst_fd, src_fd, &offset, (size_t)(src_stat.st_size - offset));
            if (sent <= 0) {
               break;
            }
         }
         result = offset == src_stat.st_size;
         result = fchmod(dst_fd, src_stat.st_mode & 0777) == 0 && result;
         result = close(dst_fd) == 0 && result;
      }
   }
   if (src_fd != -1) {
      close(src_fd);
   }
   scratch_end(scratch);
   return result;
}

exported StringMatchFlags
PathMatchFlags(void) {
   return StringMatchFlag_SlashInsensitive;
}

////////////////////////////////
//~ bgz: Threads

// On Linux a nice value set by thread id belongs to that thread alone.
exported void
SetThreadLowPriority(void) {
   setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), 10);
}

////////////////////////////////
//~ bgz: Other Processes

// By the file name its command line started with, as in /proc/<pid>/cmdline,
// which every user can read.
exported B32
ProcessIsRunning(String8 exe_name) {
   B32 result = ProcessRunningCount(exe_name) != 0;
   return result;
}

exported U64
ProcessRunningCount(String8 exe_name) {
   U64  result = 0;
   DIR* proc = opendir("/proc");

   if (proc != 0) {
      for (struct dirent* entry = readdir(proc); entry != 0; entry = readdir(proc)) {
         if (entry->d_name[0] < '0' || entry->d_name[0] > '9') {
            continue;
         }

         char path[64];
         snprintf(path, sizeof(path), "/proc/%s/cmdline", entry->d_name);
         int fd = open(path, O_RDONLY | O_CLOEXEC);
         if (fd >= 0) {
            char    argv0[PATH_MAX];
            ssize_t size = read(fd, argv0, sizeof(argv0) - 1);
            close(fd);
            if (size > 0) {
               argv0[size] = 0;
               if (str8_match(str8_skip_last_slash(str8_cstring(argv0)), exe_name, StringMatchFlag_CaseInsensitive)) {
                  result += 1;
               }
            }
         }
      }
      closedir(proc);
   }

   return result;
}

exported B32
ProcessIDIsRunning(U32 pid, String8 exe_name) {
   B32  result = 0;
   char path[64];
   snprintf(path, sizeof(path), "/proc/%u/cmdline", pid);
   int fd = open(path, O_RDONLY | O_CLOEXEC);

   if (fd >= 0) {
      char    argv0[PATH_MAX];
      ssize_t size = read(fd, argv0, sizeof(argv0) - 1);
      close(fd);
      if (size > 0) {
         argv0[size] = 0;
         result = str8_match(str8_skip_last_slash(str8_cstring(argv0)), exe_name, StringMatchFlag_CaseInsensitive);
      }
   }

   return result;
}

// Linux has no rule about which program may bring its window to the front.
exported void
AllowOtherProcessToTakeFocus(void) {
}

////////////////////////////////
//~ bgz: Console

// A program holds its terminal's prompt until it ends. Started from one
// (stdin is it), the program goes on in a child process of its own session,
// still printing there, and this one ends, so the prompt comes back. Started
// any other way it is left alone: Editor Rebuild and Restart's shell waits
// for the new editor. Before any thread is started - fork keeps only this one.
exported void
ConsoleAttachToParent(void) {
   if (isatty(STDIN_FILENO)) {
      pid_t pid = fork();
      if (pid > 0) {
         _exit(0);
      }
      if (pid == 0) {
         setsid();
      }
   }
}

// Linux's stdin and stdout are bytes already.
exported void
StdioSetBinary(void) {
}

////////////////////////////////
//~ bgz: Named Pipes
//
// Unix sockets, in the abstract namespace (no file, so nothing is left behind
// by a crash; two servers cannot bind one name). Messages are a U64 size and
// then the bytes. Every wait is a poll that also ends on stop_fd or a timeout.
// SO_PEERCRED keeps out other users.

#define LNX_PIPE_SERVER_TIMEOUT_MS 5000 // for a client that connects and goes quiet

struct PipeServer {
   int listen_fd;
   int conn_fd;
   int stop_fd; // an eventfd; written by PipeServerStop
   B32 connected;
};

internal socklen_t
LNX_PipeAddress(struct sockaddr_un* address, String8 name) {
   MemoryZeroStruct(address);
   address->sun_family = AF_UNIX;
   U64 size = Min(name.size, sizeof(address->sun_path) - 1);
   MemoryCopy(address->sun_path + 1, name.str, size); // sun_path[0] = 0: abstract
   return (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + size);
}

// Waits until fd is ready for events, stop_fd (-1: none) is written or
// timeout_ms (0: no limit) passes. 1 when fd is ready.
internal B32
LNX_PipeWait(int fd, short events, int stop_fd, U64 timeout_ms) {
   struct pollfd fds[2] = {{.fd = fd, .events = events}, {.fd = stop_fd, .events = POLLIN}};
   int           ready = LNX_RETRY_ON_EINTR(poll(fds, stop_fd >= 0 ? 2 : 1, timeout_ms != 0 ? (int)Min(timeout_ms, 0x7fffffff) : -1));
   return ready > 0 && fds[0].revents != 0 && (stop_fd < 0 || fds[1].revents == 0);
}

internal B32
LNX_PipeIO(int fd, B32 write, U8* buffer, U64 size, int stop_fd, U64 timeout_ms) {
   B32 result = 1;
   for (U64 done = 0; done < size;) {
      if (!LNX_PipeWait(fd, write ? POLLOUT : POLLIN, stop_fd, timeout_ms)) {
         result = 0;
         break;
      }
      ssize_t amount = write ? send(fd, buffer + done, size - done, MSG_NOSIGNAL | MSG_DONTWAIT)
                             : recv(fd, buffer + done, size - done, MSG_DONTWAIT);
      if (amount > 0) {
         done += (U64)amount;
      }
      else if (amount == 0 || (errno != EAGAIN && errno != EINTR)) {
         result = 0;
         break;
      }
   }
   return result;
}

internal B32
LNX_PipeReadMessage(Arena* arena, int fd, int stop_fd, U64 timeout_ms, String8* out) {
   B32 result = 0;
   U64 size = 0;
   *out = str8_zero();

   if (LNX_PipeIO(fd, 0, (U8*)&size, sizeof(size), stop_fd, timeout_ms) && size <= PIPE_MESSAGE_MAX) {
      Temp    scratch = scratch_begin(&arena, 1);
      String8 message = {push_array_no_zero(scratch.arena, U8, size + 1), size};
      if (LNX_PipeIO(fd, 0, message.str, size, stop_fd, timeout_ms)) {
         *out = push_str8_copy(arena, message);
         result = 1;
      }
      scratch_end(scratch);
   }

   return result;
}

internal B32
LNX_PipeWriteMessage(int fd, String8 message, int stop_fd, U64 timeout_ms) {
   B32 result = 0;
   U64 size = message.size;
   if (size <= PIPE_MESSAGE_MAX) {
      result = LNX_PipeIO(fd, 1, (U8*)&size, sizeof(size), stop_fd, timeout_ms) &&
               LNX_PipeIO(fd, 1, message.str, message.size, stop_fd, timeout_ms);
   }
   return result;
}

internal B32
LNX_PipeServerStopped(PipeServer* server) {
   struct pollfd fds = {.fd = server->stop_fd, .events = POLLIN};
   return poll(&fds, 1, 0) > 0;
}

exported PipeServer*
PipeServerOpen(Arena* arena, String8 name) {
   PipeServer*        result = 0;
   struct sockaddr_un address;
   socklen_t          address_size = LNX_PipeAddress(&address, name);
   int                fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);

   if (fd >= 0) {
      if (bind(fd, (struct sockaddr*)&address, address_size) == 0 && listen(fd, 8) == 0) {
         result = push_array(arena, PipeServer, 1);
         result->listen_fd = fd;
         result->conn_fd = -1;
         result->stop_fd = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
      }
      else {
         close(fd);
      }
   }

   return result;
}

exported B32
PipeServerAccept(PipeServer* server) {
   B32 result = 0;

   while (server != 0 && !result && !LNX_PipeServerStopped(server)) {
      if (!LNX_PipeWait(server->listen_fd, POLLIN, server->stop_fd, 0)) {
         break;
      }

      int fd = accept4(server->listen_fd, 0, 0, SOCK_CLOEXEC | SOCK_NONBLOCK);
      if (fd < 0) {
         if (errno == EAGAIN || errno == EINTR || errno == ECONNABORTED) {
            continue;
         }
         break;
      }

      struct ucred credentials = {0};
      socklen_t    size = sizeof(credentials);
      if (getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &credentials, &size) == 0 && credentials.uid == getuid()) {
         server->conn_fd = fd;
         result = 1;
      }
      else {
         close(fd);
      }
   }

   if (server != 0) {
      server->connected = result;
   }

   return result;
}

exported B32
PipeServerRead(Arena* arena, PipeServer* server, String8* out) {
   B32 result = 0;
   *out = str8_zero();

   if (server != 0 && server->connected) {
      result = LNX_PipeReadMessage(arena, server->conn_fd, server->stop_fd, LNX_PIPE_SERVER_TIMEOUT_MS, out);
   }

   return result;
}

exported B32
PipeServerWrite(PipeServer* server, String8 message) {
   B32 result = 0;

   if (server != 0 && server->connected) {
      result = LNX_PipeWriteMessage(server->conn_fd, message, server->stop_fd, LNX_PIPE_SERVER_TIMEOUT_MS);
   }

   return result;
}

exported void
PipeServerDisconnect(PipeServer* server) {
   if (server != 0 && server->connected) {
      // Closing with unread bytes from the client would reset the connection
      // and lose the reply. So say no more is coming and wait for the client
      // to hang up first.
      shutdown(server->conn_fd, SHUT_WR);
      U8 byte = 0;
      while (LNX_PipeIO(server->conn_fd, 0, &byte, 1, server->stop_fd, LNX_PIPE_SERVER_TIMEOUT_MS)) {
      }

      close(server->conn_fd);
      server->conn_fd = -1;
      server->connected = 0;
   }
}

exported void
PipeServerStop(PipeServer* server) {
   if (server != 0) {
      U64 one = 1;
      ssize_t written = write(server->stop_fd, &one, sizeof(one));
      UnusedVariable(written);
   }
}

exported void
PipeServerClose(PipeServer* server) {
   if (server != 0) {
      if (server->conn_fd >= 0) {
         close(server->conn_fd);
      }

      close(server->listen_fd);
      close(server->stop_fd);
      MemoryZeroStruct(server);
   }
}

exported PipeRequestResult
PipeRequest(Arena* arena, String8 name, String8 request, U64 timeout_ms) {
   PipeRequestResult  result = {0};
   struct sockaddr_un address;
   socklen_t          address_size = LNX_PipeAddress(&address, name);
   int                fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);

   if (fd >= 0) {
      if (connect(fd, (struct sockaddr*)&address, address_size) == 0) {
         result.connected = 1;
         fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
         result.ok = LNX_PipeWriteMessage(fd, request, -1, timeout_ms) &&
                     LNX_PipeReadMessage(arena, fd, -1, timeout_ms, &result.reply);
      }
      close(fd);
   }

   return result;
}

////////////////////////////////
//~ bgz: Secrets
//
// A file per secret, readable only by this user (0600, in a 0700 folder):
// $XDG_CONFIG_HOME/bgz/secrets, or ~/.config/bgz/secrets. Not encrypted, as
// the Credential Manager's are - a keyring (libsecret) needs a service
// running, which WSL usually has none of. The file's name is the secret's
// name in hex, so any name works.

internal String8
LNX_SecretPath(Arena* arena, String8 name, B32 make_folders) {
   String8 result = {0};
   char*   config = getenv("XDG_CONFIG_HOME");
   char*   home = getenv("HOME");
   String8 base = config != 0 && config[0] != 0 ? push_str8f(arena, "%s", config) : home != 0 ? push_str8f(arena, "%s/.config", home) : str8_zero();

   if (base.size != 0) {
      String8 folders[] = {base, push_str8f(arena, "%S/bgz", base), push_str8f(arena, "%S/bgz/secrets", base)};
      if (make_folders) {
         for (U64 i = 0; i < ArrayCount(folders); i += 1) {
            mkdir((char*)folders[i].str, i == ArrayCount(folders) - 1 ? 0700 : 0755);
         }
         chmod((char*)folders[2].str, 0700);
      }

      String8List parts = {0};
      str8_list_push(arena, &parts, folders[2]);
      str8_list_push(arena, &parts, str8_lit("/"));
      for (U64 i = 0; i < name.size; i += 1) {
         str8_list_pushf(arena, &parts, "%02x", name.str[i]);
      }
      result = str8_list_join(arena, &parts, 0);
   }

   return result;
}

exported B32
SecretWrite(String8 name, String8 value) {
   B32  result = 0;
   Temp scratch = scratch_begin(0, 0);
   String8 path = LNX_SecretPath(scratch.arena, name, 1);

   if (value.size <= SECRET_VALUE_MAX && path.size != 0) {
      // Written beside it and renamed over it, so a crash part way leaves the
      // old value.
      String8 temp_path = push_str8f(scratch.arena, "%S.tmp", path);
      int     fd = open((char*)temp_path.str, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
      if (fd >= 0) {
         B32 written = (U64)write(fd, value.str, value.size) == value.size && fsync(fd) == 0;
         close(fd);
         result = written && rename((char*)temp_path.str, (char*)path.str) == 0;
         if (!result) {
            unlink((char*)temp_path.str);
         }
      }
   }

   scratch_end(scratch);
   return result;
}

exported String8
SecretRead(Arena* arena, String8 name) {
   String8 result = str8_zero();
   Temp    scratch = scratch_begin(&arena, 1);
   String8 path = LNX_SecretPath(scratch.arena, name, 0);
   int     fd = path.size != 0 ? open((char*)path.str, O_RDONLY | O_CLOEXEC) : -1;

   if (fd >= 0) {
      U8      buffer[SECRET_VALUE_MAX + 1];
      ssize_t size = read(fd, buffer, sizeof(buffer));
      close(fd);
      if (size > 0 && size <= SECRET_VALUE_MAX) {
         result = push_str8_copy(arena, str8(buffer, (U64)size));
      }
      MemoryZeroArray(buffer);
   }

   scratch_end(scratch);
   return result;
}

exported B32
SecretDelete(String8 name) {
   Temp    scratch = scratch_begin(0, 0);
   String8 path = LNX_SecretPath(scratch.arena, name, 0);
   B32     result = path.size != 0 && (unlink((char*)path.str) == 0 || errno == ENOENT);
   scratch_end(scratch);
   return result;
}

////////////////////////////////
//~ bgz: Crash Report @Added(CrashReport)
//
// A signal handler in front of raddebugger's (lnx_signal_handler, which
// prints the call stack and exits): raddebugger's page fault handling first,
// then the report, then raddebugger's. On the thread's own signal stack
// (CrashDebuggerThreadBegin), so a stack overflow is reported too. Fixed
// buffers here; function names and lines come from llvm-symbolizer, as
// raddebugger's handler gets them.

global char                      lnx_crash_report_dir[1024]     = {0}; // empty = off
global char                      lnx_crash_report_project[1024] = {0};
global volatile U32              lnx_crash_report_state         = 0; // 0 none yet, 1 being written, 2 written
global volatile pid_t            lnx_crash_report_writer_tid    = 0;
global char                      lnx_crash_report_text[KB(64)];
global U64                       lnx_crash_report_size;
global char                      lnx_crash_report_log[KB(16)];
global CrashReportExtraFunction* lnx_crash_report_extra = 0;
global char                      lnx_crash_report_extra_text[KB(32)];
global void*                     lnx_crash_report_pcs[1024];
global B32                       lnx_crash_handler_installed = 0;

internal void
LNX_CrashReportF(char* fmt, ...) {
   U64 room = sizeof(lnx_crash_report_text) - lnx_crash_report_size;
   if (room > 1) {
      va_list args;
      va_start(args, fmt);
      int size = raddbg_vsnprintf(lnx_crash_report_text + lnx_crash_report_size, room, fmt, args);
      va_end(args);
      if (size > 0) {
         lnx_crash_report_size += Min((U64)size, room - 1);
      }
   }
}

internal char*
LNX_CrashSignalName(int sig) {
   char* result = "signal";
   switch (sig) {
      case SIGSEGV: result = "SIGSEGV (segmentation fault)"; break;
      case SIGBUS:  result = "SIGBUS (bus error)"; break;
      case SIGILL:  result = "SIGILL (illegal instruction)"; break;
      case SIGFPE:  result = "SIGFPE (arithmetic error)"; break;
      case SIGABRT: result = "SIGABRT (abort)"; break;
      case SIGTRAP: result = "SIGTRAP (breakpoint)"; break;
      case SIGQUIT: result = "SIGQUIT (quit)"; break;
   }
   return result;
}

// "function  file:line  (module)", and a line end. lookup is the address to
// name: one before a return address, for the call it returns from.
internal void
LNX_CrashReportAddress(U64 address, U64 lookup) {
   Dl_info info = {0};
   B32     named = 0;

   if (dladdr((void*)lookup, &info) != 0 && info.dli_fname != 0) {
      char command[2048];
      raddbg_snprintf(command, sizeof(command), "llvm-symbolizer --relative-address -f -e '%s' 0x%llx 2>/dev/null", info.dli_fname,
                      (unsigned long long)(lookup - (U64)info.dli_fbase));
      FILE* f = popen(command, "r");
      if (f != 0) {
         char function[512] = {0};
         char line[1024] = {0};
         if (fgets(function, sizeof(function), f) != 0 && fgets(line, sizeof(line), f) != 0 && function[0] != '?') {
            function[strcspn(function, "\n")] = 0;
            line[strcspn(line, "\n")] = 0;
            LNX_CrashReportF("%s  %s", function, line);
            named = 1;
         }
         pclose(f);
      }

      if (!named && info.dli_sname != 0) {
         LNX_CrashReportF("%s+0x%llx", info.dli_sname, (U64)(lookup - (U64)info.dli_saddr));
         named = 1;
      }

      const char* slash = strrchr(info.dli_fname, '/');
      const char* module = slash != 0 ? slash + 1 : info.dli_fname;
      if (named) {
         LNX_CrashReportF("  (%s)\n", module);
      }
      else {
         LNX_CrashReportF("0x%llx (%s)\n", address, module);
      }
   }
   else {
      LNX_CrashReportF("0x%llx\n", address);
   }
}

// name in the report folder, opened with flags.
internal int
LNX_CrashReportOpen(char* name, int flags) {
   char path[1200] = {0};
   raddbg_snprintf(path, sizeof(path), "%s/%s", lnx_crash_report_dir, name);
   return open(path, flags | O_CLOEXEC, 0644);
}

internal void
LNX_CrashReportModule(char* label, char* path) {
   struct stat st = {0};
   if (path != 0 && stat(path, &st) == 0) {
      struct tm time = {0};
      localtime_r(&st.st_mtime, &time);
      LNX_CrashReportF("%s %04d-%02d-%02d %02d:%02d:%02d", label, time.tm_year + 1900, time.tm_mon + 1, time.tm_mday, time.tm_hour, time.tm_min,
                       time.tm_sec);
   }
}

internal void
LNX_CrashReportWrite(int sig, siginfo_t* info, void* context) {
   ucontext_t* uc = (ucontext_t*)context;
   U64         pc = (U64)uc->uc_mcontext.gregs[REG_RIP];

   // crash_<date>_<time>
   time_t    now = time(0);
   struct tm local = {0};
   localtime_r(&now, &local);
   char name[64] = {0};
   raddbg_snprintf(name, sizeof(name), "crash_%04d-%02d-%02d_%02d-%02d-%02d", local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                   local.tm_hour, local.tm_min, local.tm_sec);

   //- What, where, which thread
   LNX_CrashReportF("Editor crash report\n\n");
   LNX_CrashReportF("signal:    %d %s", sig, LNX_CrashSignalName(sig));
   if (sig == SIGSEGV || sig == SIGBUS) {
      B32 page_fault = uc->uc_mcontext.gregs[REG_TRAPNO] == 14;
      U64 error = (U64)uc->uc_mcontext.gregs[REG_ERR];
      LNX_CrashReportF(" %s 0x%llx", !page_fault ? "at" : (error & 16) ? "executing" : (error & 2) ? "writing" : "reading", (U64)info->si_addr);
   }
   LNX_CrashReportF("\nwhere:     ");
   LNX_CrashReportAddress(pc, pc);

   char thread_name[32] = {0};
   prctl(PR_GET_NAME, thread_name, 0, 0, 0);
   LNX_CrashReportF("thread:    %d %s\n", (int)syscall(SYS_gettid), thread_name);

   //- The stack, from the frame that faulted: backtrace starts in this
   // handler, and the faulting frame is the one with the context's pc.
   int frame_count = backtrace(lnx_crash_report_pcs, ArrayCount(lnx_crash_report_pcs));
   int first = 0;
   for (int i = 0; i < frame_count; i += 1) {
      if ((U64)lnx_crash_report_pcs[i] == pc) {
         first = i;
         break;
      }
   }
   LNX_CrashReportF("stack:     %d frames\n", frame_count - first);

   //- Which build
   Dl_info core = {0};
   dladdr((void*)&LNX_CrashReportWrite, &core);
   char exe[PATH_MAX] = {0};
   ssize_t exe_size = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
   LNX_CrashReportF("build:     ");
   LNX_CrashReportModule(exe_size > 0 ? strrchr(exe, '/') + 1 : "exe", exe_size > 0 ? exe : 0);
   LNX_CrashReportF(", ");
   LNX_CrashReportModule("libcore.so", (char*)core.dli_fname);
   LNX_CrashReportF("\n");

   if (lnx_crash_report_project[0] != 0) {
      LNX_CrashReportF("project:   %s\n", lnx_crash_report_project);
   }

   //- Call stack: the first 40 frames and the last 10.
   LNX_CrashReportF("\ncall stack:\n");
   U64 count = (U64)(frame_count - first);
   for (U64 i = 0; i < count; i += 1) {
      if (i == 40 && count > 50) {
         LNX_CrashReportF("  ... %llu frames left out\n", count - 50);
         i = count - 10;
      }
      U64 address = (U64)lnx_crash_report_pcs[first + (int)i];
      LNX_CrashReportF("  %5llu  ", i);
      LNX_CrashReportAddress(address, i == 0 ? address : address - 1);
   }

   //- The log's last 50 lines. The editor writes it at the end of each frame,
   // so the crashing frame's own lines are not in it.
   int log = LNX_CrashReportOpen("editor_log.txt", O_RDONLY);
   if (log >= 0) {
      off_t   size = lseek(log, 0, SEEK_END);
      U64     read_size = Min((U64)(size > 0 ? size : 0), sizeof(lnx_crash_report_log));
      ssize_t got = pread(log, lnx_crash_report_log, read_size, size - (off_t)read_size);
      close(log);
      U64 read = got > 0 ? (U64)got : 0;

      U64 start = read > 0 && lnx_crash_report_log[read - 1] == '\n' ? read - 1 : read;
      for (U64 lines = 0; start > 0; start -= 1) {
         if (lnx_crash_report_log[start - 1] == '\n') {
            lines += 1;
            if (lines == 50) {
               break;
            }
         }
      }

      LNX_CrashReportF("\nlog (the end of editor_log.txt):\n");
      for (U64 line_start = start; line_start < read;) {
         U64 line_end = line_start;
         while (line_end < read && lnx_crash_report_log[line_end] != '\n') {
            line_end += 1;
         }
         LNX_CrashReportF("  %.*s\n", (int)(line_end - line_start), lnx_crash_report_log + line_start);
         line_start = line_end + 1;
      }
   }

   //- The report, and last_crash.txt naming it, for the next start to find
   char file_name[80] = {0};
   raddbg_snprintf(file_name, sizeof(file_name), "%s.txt", name);

   int file = LNX_CrashReportOpen(file_name, O_WRONLY | O_CREAT | O_TRUNC);
   if (file >= 0) {
      ssize_t written = write(file, lnx_crash_report_text, lnx_crash_report_size);
      close(file);
      UnusedVariable(written);

      int last = LNX_CrashReportOpen("last_crash.txt", O_WRONLY | O_CREAT | O_TRUNC);
      if (last >= 0) {
         written = write(last, file_name, strlen(file_name));
         close(last);
      }
   }

   //- What the program adds (CrashReportSetExtra), last: it reads the
   // program's own state, which the crash may have broken. If it faults, the
   // handler sees this thread is the writer and goes on to raddebugger's.
   if (lnx_crash_report_extra != 0) {
      U64 size = lnx_crash_report_extra(lnx_crash_report_extra_text, sizeof(lnx_crash_report_extra_text));
      size = Min(size, sizeof(lnx_crash_report_extra_text));

      int extra = size > 0 ? LNX_CrashReportOpen(file_name, O_WRONLY | O_APPEND) : -1;
      if (extra >= 0) {
         ssize_t written = write(extra, "\n", 1);
         written = write(extra, lnx_crash_report_extra_text, size);
         UnusedVariable(written);
         close(extra);
      }
   }
}

internal void
LNX_CrashSignalHandler(int sig, siginfo_t* info, void* context) {
   if (lnx_dispatch_memory_read_fault(sig, info, context)) {
      return;
   }

   pid_t tid = (pid_t)syscall(SYS_gettid);
   if (lnx_crash_report_dir[0] != 0 && lnx_crash_report_writer_tid != tid) {
      if (ins_atomic_u32_eval_cond_assign(&lnx_crash_report_state, 1, 0) == 0) {
         lnx_crash_report_writer_tid = tid;
         LNX_CrashReportWrite(sig, info, context);
         ins_atomic_u32_eval_assign(&lnx_crash_report_state, 2);
      }
      else {
         // Another thread is writing the report: wait for it, then go on.
         while (lnx_crash_report_state == 1) {
            usleep(10 * 1000);
         }
      }
   }

   // rad's handler runs llvm-symbolizer once per frame, which takes minutes on a stack overflow.
   void* ips[512];
   if (backtrace(ips, ArrayCount(ips)) == ArrayCount(ips)) {
      fprintf(stderr, "A fatal signal was received: %s (%d). See the crash report in %s.\n", strsignal(sig), sig, lnx_crash_report_dir);
      _exit(1);
   }

   lnx_signal_handler(sig, info, context);
}

internal void
LNX_CrashHandlerInstall(void) {
   if (!lnx_crash_handler_installed) {
      lnx_crash_handler_installed = 1;
      struct sigaction handler = {.sa_sigaction = LNX_CrashSignalHandler, .sa_flags = SA_SIGINFO | SA_ONSTACK};
      sigfillset(&handler.sa_mask);
      int signals[] = {SIGILL, SIGTRAP, SIGABRT, SIGFPE, SIGBUS, SIGSEGV, SIGQUIT};
      for (U64 i = 0; i < ArrayCount(signals); i += 1) {
         sigaction(signals[i], &handler, 0);
      }
   }
}

////////////////////////////////
//~ bgz: Crash Debugger @Added(CrashDebugger)
//
// The RAD Debugger is Windows-only, so there is no debugger to bring in.

exported void
CrashDebuggerSet(String8 debugger) {
   UnusedVariable(debugger);
}

// The thread's own stack for the crash handler, so a stack overflow can still
// be reported - SetThreadStackGuarantee's part on Windows. Freed when the
// thread ends.
#define LNX_CRASH_SIGNAL_STACK_SIZE KB(256)

global pthread_once_t lnx_crash_stack_key_once = PTHREAD_ONCE_INIT;
global pthread_key_t  lnx_crash_stack_key;

internal void
LNX_CrashStackFree(void* stack) {
   stack_t none = {.ss_flags = SS_DISABLE};
   sigaltstack(&none, 0);
   munmap(stack, LNX_CRASH_SIGNAL_STACK_SIZE);
}

internal void
LNX_CrashStackKeyMake(void) {
   pthread_key_create(&lnx_crash_stack_key, LNX_CrashStackFree);
}

internal void
CrashDebuggerThreadBegin(void) {
   pthread_once(&lnx_crash_stack_key_once, LNX_CrashStackKeyMake);
   void* stack = mmap(0, LNX_CRASH_SIGNAL_STACK_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
   if (stack != MAP_FAILED) {
      stack_t alt = {.ss_sp = stack, .ss_size = LNX_CRASH_SIGNAL_STACK_SIZE};
      if (sigaltstack(&alt, 0) == 0) {
         pthread_setspecific(lnx_crash_stack_key, stack);
      }
      else {
         munmap(stack, LNX_CRASH_SIGNAL_STACK_SIZE);
      }
   }
}

exported void
CrashReportSet(String8 report_dir, String8 project) {
   U64 dir_size = Min(report_dir.size, sizeof(lnx_crash_report_dir) - 1);
   MemoryCopy(lnx_crash_report_dir, report_dir.str, dir_size);
   lnx_crash_report_dir[dir_size] = 0;

   U64 project_size = Min(project.size, sizeof(lnx_crash_report_project) - 1);
   MemoryCopy(lnx_crash_report_project, project.str, project_size);
   lnx_crash_report_project[project_size] = 0;

   LNX_CrashHandlerInstall();
}

exported void
CrashReportSetExtra(CrashReportExtraFunction* function) {
   lnx_crash_report_extra = function;
}

////////////////////////////////
//~ bgz: Entry Point

// raddebugger's main() (rad/linux/base/linux_base.c), renamed in bgz/build.c.
// The arguments come from /proc/self/cmdline - each one ended by a 0 - since
// the app's main() has them, not core. Read before raddebugger's base is up,
// so with malloc rather than an arena.
internal void
EntryPointCaller(void) {
   // A write to a pipe or socket whose reader has gone is an error to the
   // writer (EPIPE), not the end of the program.
   signal(SIGPIPE, SIG_IGN);

   int   fd       = open("/proc/self/cmdline", O_RDONLY);
   U64   size     = 0;
   U64   capacity = KB(4);
   char* data     = (char*)malloc(capacity + 1);

   if (fd >= 0) {
      for (;;) {
         if (size == capacity) {
            capacity *= 2;
            data = (char*)realloc(data, capacity + 1);
         }
         ssize_t read_size = read(fd, data + size, capacity - size);
         if (read_size <= 0) {
            break;
         }
         size += (U64)read_size;
      }
      close(fd);
   }
   data[size] = 0;

   int argc = 0;
   for (U64 idx = 0; idx < size; idx += 1) {
      if (data[idx] == 0) {
         argc += 1;
      }
   }

   char** argv = (char**)malloc(sizeof(char*) * (U64)(argc + 1));
   char*  at   = data;
   for (int idx = 0; idx < argc; idx += 1) {
      argv[idx] = at;
      at += strlen(at) + 1;
   }
   argv[argc] = 0;

   rad_linux_main(argc, argv);

   free(argv);
   free(data);
}
