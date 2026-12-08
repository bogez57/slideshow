// The Digital Grove Codebase
// Copyright (c) 2024 Ryan Fleury. All rights reserved.

#ifndef LINUX_BGZ_BASE_H
#define LINUX_BGZ_BASE_H

////////////////////////////////
//~ bgz: Child Processes

typedef struct LNX_Process LNX_Process;
struct LNX_Process
{
  LNX_Process *next;
  Process process;
  ProcessGroup group; // its own, so the whole tree can be killed
  File read;
  B32 reaped;
  ChildProcessStatus status;
};

#endif // LINUX_BGZ_BASE_H
