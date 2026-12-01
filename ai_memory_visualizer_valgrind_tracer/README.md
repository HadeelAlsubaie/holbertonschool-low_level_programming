# AI Memory Visualizer + Valgrind Tracer

Reviewer guide: where each point of the checklist is answered.

| Checklist point | Where to look |
| --- | --- |
| Memory lifetimes (stack vs heap) | `analysis/memory_maps.md` sections 1-2: lifetime tables per variable; "When `dump_frame` returns, its frame is released" |
| Stack memory does not survive return | `analysis/memory_maps.md` section 1, steps 2 and 4: the `exit` frame is a new frame at the same address, not the old one |
| Heap ownership (who frees) | `analysis/memory_maps.md` section 2 "Ownership"; `analysis/valgrind_analysis.md` section 2 (chain `main -> alice -> alice->name`) |
| Aliasing and dangling pointers | `analysis/memory_maps.md` section 2, steps 3-6: `b = a` copies the address, `free(a)` makes both `a` and `b` dangling |
| Valgrind interpreted, not pasted | `analysis/valgrind_analysis.md`: each warning has type, memory object and the lifetime violation |
| Crash explained causally | `analysis/crash_report.md` section 2: 7-step chain from `n = 0` to SIGSEGV; root cause is the unchecked NULL return |
| AI usage documented and critiqued | `memory_maps.md` section 4, `valgrind_analysis.md` section 5, `crash_report.md` section 4 |

## Key facts in one place

- **Stack:** each
