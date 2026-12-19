# VDP1 framebuffer swap trace

With the debugger tracer enabled, set `YMIR_TRACE_VDP1_SWAP` to an exclusive
frame-counter range such as `1600:1616` and launch Ymir with `--debug`.
Trace rows go to standard error. Redirect them to a task-specific file outside
the source tree.

The trace records FBCR writes and the framebuffer indices immediately before
and after an actual swap. `next_frame` is the current VDP1 frame counter
before the next frame begins. It does not identify a game command list by
itself. FBCR write rows include the written value and the prior register state.
The range may span at most 256 frames and output is capped at 4,096 rows.
No trace is emitted without an enabled debugger tracer and a valid range.
