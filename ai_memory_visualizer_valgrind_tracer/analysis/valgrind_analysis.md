# Valgrind Analysis

## 0. How Valgrind was run

All programs were built with the project Makefile (`-g` keeps line numbers),
then run under Memcheck with full leak details and origin tracking:

```
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./stack_example
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./heap_example
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./aliasing_example
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./crash_example
```

- `--leak-check=full`: shows where every leaked block was allocated.
- `--show-leak-kinds=all`: also shows "still reachable" blocks.
- `--track-origins=yes`: if uninitialized memory is used, shows where it came from.

### Summary table

| Program | Valgrind report | Classification | Memory object |
| --- | --- | --- | --- |
| stack_example | 0 errors, no leaks | none | stack frames only |
| heap_example | 6 bytes definitely lost | leak due to lost ownership | `alice->name` ("Alice"), heap_example.c:21 |
| aliasing_example | Invalid read of size 4 (line 42) | use-after-free (read) | 20-byte array, freed at line 38 |
| aliasing_example | Invalid write of size 4 (line 44) | use-after-free (write) | same 20-byte array |
| aliasing_example | Invalid read of size 4 (line 45) | use-after-free (read) | same 20-byte array |
| crash_example | Invalid write of size 4 at address 0x0, SIGSEGV | NULL pointer dereference | `nums`, which is NULL |
| crash_example | 4,096 bytes still reachable | not a program bug (stdout buffer) | buffer allocated by `printf` |

No "Conditional jump or move depends on uninitialised value(s)" and no
"Use of uninitialised value" errors were reported in any program, so there
is no use of uninitialized memory. In each program, every value is written
before it is read.

---

## 1. stack_example

```
in use at exit: 0 bytes in 0 blocks
All heap blocks were freed -- no leaks are possible
ERROR SUMMARY: 0 errors from 0 contexts
```

- Classification: no error.
- Reason: the program uses only local variables. Each one lives inside its
  function's stack frame and is only used while that frame is alive, so no
  access happens outside an object's lifetime.
- The one heap allocation counted (`1 allocs, 1 frees, 4,096 bytes`) is the
  stdout buffer that `printf` creates. The C library frees it at exit.
- This matches the memory map from Task 0: each frame is 0x30 bytes below
  the previous one, and nothing points into a frame after it returns.

---

## 2. heap_example: leak due to lost ownership

```
6 bytes in 1 blocks are definitely lost in loss record 1 of 1
   at 0x4846828: malloc
   by 0x109211: person_new (heap_example.c:21)
   by 0x1092FA: main (heap_example.c:51)
LEAK SUMMARY:
   definitely lost: 6 bytes in 1 blocks
   indirectly lost: 0 bytes in 0 blocks
```

- Error type: memory leak, "definitely lost".
- Memory object: the string `"Alice"` (5 letters + `'\0'` = 6 bytes),
  allocated at line 21 inside `person_new`, called for `alice` at line 51.
- Misuse: ownership chain `main -> alice (Person) -> alice->name`.
  `person_free_partial(alice)` (line 69) calls `free(p)` on the struct only.
  The struct was the only owner of the pointer `alice->name`, so once it is
  freed, no pointer to the 6-byte block exists anywhere. The block can
  never be freed, which is a leak due to lost ownership.
- Why "definitely" and not "indirectly": "indirectly lost" means the block
  is reachable only through another *leaked* block. Here the parent struct
  was freed, not leaked, so nothing points to the string at all, and
  Valgrind reports it as "definitely lost".
- Why `bob` does not leak: lines 66-67 free `bob->name` first, then `bob`.
  That is the correct order: inner block first, then its owner.
- Counts check: `5 allocs, 4 frees`. Allocations: 2 structs, 2 names, 1
  stdout buffer. Frees: bob->name, bob, alice, stdout buffer. The missing
  free is `alice->name`.

---

## 3. aliasing_example: use-after-free through an alias

Memory object for all three errors: the 20-byte array (`5 * sizeof(int)`)
allocated at line 12 in `make_numbers` and returned to `a` at line 30.
Line 34 (`b = a`) copies only the address, so `a` and `b` are aliases of one
block. Line 38 `free(a)` ends the block's lifetime for **both** pointers.
`b` still holds the address `0x4a7f080`, so it becomes a dangling pointer.

### Error 3.1: Invalid read of size 4 (line 42)

```
Invalid read of size 4
   at 0x1092F5: main (aliasing_example.c:42)
 Address 0x4a7f088 is 8 bytes inside a block of size 20 free'd
   by 0x1092D1: main (aliasing_example.c:38)
 Block was alloc'd at
   by 0x1091E4: make_numbers (aliasing_example.c:12)
```

- Type: use-after-free (read).
- Object: element `b[2]`. "size 4" = one `int`. "8 bytes inside" = index 2
  (2 * 4 bytes).
- Misuse: reading through the dangling alias `b` after the block was freed
  through `a`. Valgrind shows all three lifetime events: alloc (line 12),
  free (line 38), use (line 42).

### Error 3.2: Invalid write of size 4 (line 44)

```
Invalid write of size 4
   at 0x109315: main (aliasing_example.c:44)
 Address 0x4a7f08c is 12 bytes inside a block of size 20 free'd
```

- Type: use-after-free (write). This is more dangerous than a read.
- Object: element `b[3]` (12 bytes = index 3).
- Misuse: `b[3] = 1234` writes into memory the program no longer owns.
  The allocator may already use those bytes, so the write can corrupt the
  heap and cause a crash later, somewhere else.

### Error 3.3: Invalid read of size 4 (line 45)

```
Invalid read of size 4
   at 0x109323: main (aliasing_example.c:45)
 Address 0x4a7f08c is 12 bytes inside a block of size 20 free'd
```

- Type: use-after-free (read).
- Object: `b[3]` again, read back by the `printf`.
- Misuse: same dangling pointer, same freed block.

### Why no leak is reported

`2 allocs, 2 frees`: the array was freed once (through `a`), so it is not a
leak. The bug is not "too few frees" but "using memory after its free".

---

## 4. crash_example: NULL pointer dereference

```
Invalid write of size 4
   at 0x10928A: main (crash_example.c:32)
 Address 0x0 is not stack'd, malloc'd or (recently) free'd
Process terminating with default action of signal 11 (SIGSEGV)
 Access not within mapped region at address 0x0
```

- Type: invalid write to address 0x0, which is a NULL pointer dereference.
  It ends the program with SIGSEGV.
- Object: none. `n = 0`, so `allocate_numbers` returns `NULL` at line 10
  without calling `malloc`. `nums` points to no object at all.
- Misuse: line 32 `nums[0] = 42` writes through `nums` without checking for
  `NULL`. Address 0 is never mapped, so the CPU faults immediately.
- "not stack'd, malloc'd or (recently) free'd" tells us it is **not** a
  use-after-free and not a stack bug: the address was never a valid object.

### The 4,096 bytes "still reachable"

```
4,096 bytes in 1 blocks are still reachable in loss record 1 of 1
   by 0x48EFD3C: puts (ioputs.c:40)
   by 0x10925E: main (crash_example.c:27)
```

- Classification: still reachable, not a program leak.
- This is the stdout buffer created by the first `printf` (compiled as
  `puts`) at line 27. The program was killed by SIGSEGV before the C library
  could free it at normal exit. A pointer to it still existed, so Valgrind
  calls it "still reachable", not "definitely lost". The real bug is the
  crash, not this block.

---

## 5. AI review: where the AI explanation was wrong

### AI tool and prompt

- Tool: Holberton AI tutor
- Prompt: Explain aliasing_example.c step by step: after b = a, is b a copy
  of the array? After free(a), what exact value will printf print for b[2],
  and why?

### AI claim (partially incorrect)

> "After free(a), is the old data guaranteed to stay readable, or merely
> still sitting there by accident? ... should you trust the old 22"

The AI treats the read as "the old 22 still sitting there by accident".

### Verification against code, memory map and Valgrind

| Run | Printed `b[2]` |
| --- | --- |
| normal run (Task 0, glibc malloc) | `805660755` / `-1252946495` |
| under Valgrind | `22` |

- In a normal run the old value is **not** still there. glibc's `free`
  writes its free-list data (next pointer + key, 16 bytes) at the start of
  the chunk, and `b[2]` is at offset 8, so it is overwritten.
- Under Valgrind it prints `22`, because Valgrind replaces `malloc`/`free`
  and keeps freed blocks in a quarantine without reusing them. That is why
  the old data seems to "survive".
- So the AI is only partly right: the value depends on which allocator is
  running, and it is not a property of the program.

### Correction

The correct conclusion is not "the value may or may not still be 22". It is:
`b[2]` after `free(a)` is a **use-after-free** with no valid value at all.
Valgrind proves this independently of what is printed: it reports
`Invalid read of size 4 ... 8 bytes inside a block of size 20 free'd` even
in the run where the output looks correct (`22`). A correct-looking output
does not mean correct memory use.
