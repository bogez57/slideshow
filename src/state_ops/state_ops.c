////////////////////////////////
//~ bgz: state ops
//
// See state_ops.h.

// The ops arena's reserve. It is also how much history is kept: the arena is
// cleared, and the history with it, once it has grown past this.
#define _STATE_OP_ARENA_RESERVE MB(8)

// The history (state_ops.h). total counts every op ever run, those dropped
// with the arena too, and gives each its seq: a gap in seq is history that
// was dropped.
typedef struct _StateOp_History _StateOp_History;
struct _StateOp_History {
   StateOp* first;
   StateOp* last;
   U64      count;
   U64      total;
};

PRIVATE _StateOp_History _state_op_history;

void
StateOp_Init(StateOp_List* ops) {
   MemoryZeroStruct(ops);
   ops->arena = ArenaAlloc(.reserve_size = _STATE_OP_ARENA_RESERVE, .commit_size = KB(64));
}

void*
StateOp_PushRaw(StateOp_List* ops, StateOp_Proc* proc, char* name, U64 params_size) {
   StateOp* op = PushArray(ops->arena, StateOp, 1);
   op->proc = proc;
   op->name = name;
   op->pushed_by_op = ops->inside_op;
   if (params_size > 0) {
      op->params = PushArray(ops->arena, U8, params_size);
   }

   SLLQueuePush(ops->first, ops->last, op);
   ops->count += 1;

   return op->params;
}

void
StateOp_ProcessList(App_State* app_state, StateOp_List* ops, U64 frame_idx) {
   U64 processed_count = 0;

   // An op may push more as it runs. Those land at the end of the queue, so
   // this loop comes to them in the same pass.
   for (StateOp* op = ops->first; op != 0; op = op->next) {
      Assert(processed_count++ < 10000);

      op->frame_idx = frame_idx;
      op->seq = _state_op_history.total;
      op->time_us = NowTimeUS();
      _state_op_history.total += 1;

      ops->inside_op = 1;
      op->proc(app_state, ops, op->params);
      ops->inside_op = 0;

      op->duration_us = NowTimeUS() - op->time_us;
      op->history_next = 0;
      if (_state_op_history.last != 0) {
         _state_op_history.last->history_next = op;
      } else {
         _state_op_history.first = op;
      }
      _state_op_history.last = op;
      _state_op_history.count += 1;
   }

   ops->first = 0;
   ops->last = 0;
   ops->count = 0;

   // The ops that have run stay on the arena as the history, until it has
   // grown past its reserve. The queue is empty here, so nothing that is
   // still to run goes with them.
   if (ArenaPos(ops->arena) > _STATE_OP_ARENA_RESERVE) {
      ArenaClear(ops->arena);
      _state_op_history.first = 0;
      _state_op_history.last = 0;
      _state_op_history.count = 0;
   }
}

// A span of time: in microseconds, or past a millisecond in those.
PRIVATE String8
_StateOp_TimeText(Arena* arena, U64 time_us) {
   String8 result = (time_us >= 1000) ? PushStr8F(arena, "%.1f ms", (F64)time_us / 1000.0)
                                      : PushStr8F(arena, "%llu us", (unsigned long long)time_us);
   return result;
}

String8
StateOp_HistoryText(Arena* arena, U64 max_rows) {
   Temp        scratch = ScratchBegin(&arena, 1);
   String8List lines = {0};

   U64 rows = _state_op_history.count;
   if (max_rows != 0 && max_rows < rows) {
      rows = max_rows;
   }

   String8 header = PushStr8F(scratch.arena, "-- op history: the last %llu of %llu run", (unsigned long long)rows,
                              (unsigned long long)_state_op_history.total);
   if (_state_op_history.total > _state_op_history.count) {
      header = PushStr8F(scratch.arena, "%S (%llu older ones dropped)", header,
                         (unsigned long long)(_state_op_history.total - _state_op_history.count));
   }
   Str8ListPush(scratch.arena, &lines, header);

   // The newest rows: past the ones before them.
   StateOp* op = _state_op_history.first;
   for (U64 skip = _state_op_history.count - rows; skip > 0 && op != 0; skip -= 1) {
      op = op->history_next;
   }

   // A line for each frame, with how long it has been since the frame
   // before that had any: whole frames of drawing and waiting, which no op's
   // own time shows.
   StateOp* previous = 0;
   for (; op != 0; previous = op, op = op->history_next) {
      if (previous == 0 || previous->frame_idx != op->frame_idx) {
         String8 rule = PushStr8F(scratch.arena, "Frame %llu", (unsigned long long)op->frame_idx);
         if (previous != 0) {
            rule = PushStr8F(scratch.arena, "%S  +%S", rule, _StateOp_TimeText(scratch.arena, op->time_us - previous->time_us));
         }
         Str8ListPushF(scratch.arena, &lines, "%S ---------------------------------------------", rule);
      }
      // The times right-aligned, in a column 10 wide.
      String8 took = _StateOp_TimeText(scratch.arena, op->duration_us);
      int     took_pad = (took.size < 10) ? (int)(10 - took.size) : 0;
      Str8ListPushF(scratch.arena, &lines, "   #%-7llu %*s%S  %s%s", (unsigned long long)op->seq, took_pad, "", took,
                    op->pushed_by_op ? "-> " : "", op->name);
   }

   StringJoin join = {0};
   join.sep = Str8Lit("\n");
   join.post = Str8Lit("\n");
   String8 result = Str8ListJoin(arena, &lines, &join);

   ScratchEnd(scratch);
   return result;
}
