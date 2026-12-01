# Memory Maps

Programs analyzed: `stack_example.c` and `aliasing_example.c` (mandatory), `heap_example.c` (optional).
Build: `make` in `programs/` (flags `-Wall -Wextra -Werror -pedantic -std=gnu89 -g`).
Addresses below come from one real run. They change between runs (ASLR), but the
distances between them stay the same.

---

## 1. stack_example.c

### What the program does

`main` calls `walk_stack(0, 3)`. `walk_stack` calls itself until `depth == 3`.
Each `walk_stack` call calls `dump_frame` once on the way down ("enter")
and once on the way back up ("exit").

Everything in this program lives on the **stack**. There is no `malloc`,
so the **heap is never used**.

### Variables

| Variable | Function | Memory | Lifetime |
| --- | --- | --- | --- |
| `depth`, `max_depth`, `marker` | `walk_stack` | stack | from entry to return of that one `walk_stack` call |
| `label`, `depth` | `dump_frame` | stack | from entry to return of that one `dump_frame` call |
| `local_int` | `dump_frame` | stack | same as above |
| `local_buf[16]` | `dump_frame` | stack | same as above; only `[0]` and `[1]` are written, `[2]..[15]` stay uninitialized |
| `p_local` | `dump_frame` | stack | same as above; holds `&local_int` (an alias of `local_int` inside the same frame) |
| `"enter"`, `"exit"` | string literals | read-only data segment | whole program |

### Key execution points

**Step 1: `main` calls `walk_stack(0, 3)`**

```
STACK (grows toward LOWER addresses)
+--------------------------------------------+ high
| main                                       |
+--------------------------------------------+
| walk_stack(depth=0)  marker=0   @...7084   |
+--------------------------------------------+ low
HEAP: empty
```

**Step 2: `dump_frame("enter", 0)` runs, then returns**

```
+--------------------------------------------+
| main                                       |
| walk_stack(depth=0)  marker=0   @...7084   |
| dump_frame("enter",0)                      |
|   local_int=100              @...7034      |
|   p_local  = ...7034  (points to local_int)|
|   local_buf @...7040  ['A','\0', ?...]     |
+--------------------------------------------+
```

When `dump_frame` returns, its frame is released. `local_int`,
`local_buf` and `p_local` no longer exist. Nothing outside the frame
kept their addresses, so no dangling pointer is created.

**Step 3: recursion down to depth 3**

Real addresses of `marker`:

| depth | `&marker` | distance from previous |
| --- | --- | --- |
| 0 | `0x7fffb6fd7084` | |
| 1 | `0x7fffb6fd7054` | -0x30 (48 bytes) |
| 2 | `0x7fffb6fd7024` | -0x30 |
| 3 | `0x7fffb6fd6ff4` | -0x30 |

Each recursive call adds a new `walk_stack` frame 48 bytes **lower**.
This shows the stack grows downward on this machine. At the deepest
point there are 4 `walk_stack` frames alive at the same time, each with
its own `marker`:

```
+--------------------------------------------+ high
| main                                       |
| walk_stack(0)  marker=0   @...7084         |
| walk_stack(1)  marker=10  @...7054         |
| walk_stack(2)  marker=20  @...7024         |
| walk_stack(3)  marker=30  @...6ff4         |
| dump_frame("enter",3) local_int=103 @...6fa4|
+--------------------------------------------+ low
```

**Step 4: unwinding (exit)**

`walk_stack(3)` does not recurse, calls `dump_frame("exit", 3)`, prints
`marker` again, and returns. Then `walk_stack(2)` continues after its
recursive call, and so on back to depth 0.

`marker` keeps its value (`30`, `20`, `10`, `0`) because each
`walk_stack` frame stays alive while the deeper calls run on top of it.

The `exit` call for a given depth prints the **same addresses** as the
`enter` call for that depth (example: depth 3, `local_int` at `...6fa4`
both times). It is **not the same variable**. The `enter` frame was
destroyed when it returned. The `exit` call is a new frame that is placed
at the same position, because it is called from the same `walk_stack`
frame with the same stack pointer. The value `103` is the same only
because the code computes `100 + depth` again.

**Step 5: `walk_stack(0)` returns to `main`**

All `walk_stack` and `dump_frame` frames are gone. Only `main` remains.

### Aliasing in stack_example

`p_local` is an alias of `local_int` (`p_local == &local_int`, same
address printed). The alias is safe because both live in the same frame
and die at the same moment.

---

## 2. aliasing_example.c

### Variables

| Variable | Memory | Lifetime |
| --- | --- | --- |
| `a`, `b`, `n` | stack, frame of `main` | whole run of `main` |
| `i`, `arr` | stack, frame of `make_numbers` | until `make_numbers` returns |
| 20-byte block `{0, 11, 22, 33, 44}` | heap | from `malloc` (line 12) to `free(a)` (line 38) |

The block is `5 * sizeof(int) = 20` bytes.

### Key execution points

**Step 1: inside `make_numbers(5)`, after the loop**

```
STACK                                  HEAP
main:          a=NULL  b=NULL  n=5
make_numbers:  arr ----------------->  [0][11][22][33][44]  20 bytes (alive)
               i=5
```

**Step 2: `make_numbers` returns, `a = make_numbers(n)` (line 30)**

The frame of `make_numbers` is destroyed (`arr` and `i` are gone), but
the **heap block survives**, because heap memory lives until `free`.
Its address was copied into `a` before the frame was destroyed.

```
STACK                    HEAP
main: a ------------->  [0][11][22][33][44]  (alive)
      b = NULL
```

**Step 3: `b = a;` (line 34): aliasing**

Only the **address** is copied. No new memory is allocated.

```
STACK                    HEAP
main: a ------+
              +----->  [0][11][22][33][44]  (alive, ONE block)
      b ------+
```

Proof from the run: `a=0x5640739b22b0 b=0x5640739b22b0`, and
`a[2]=22 b[2]=22`.

**Step 4: `free(a);` (line 38)**

The block's lifetime ends. `free` does **not** change the value stored
in `a` or `b`. Both still hold `0x5640739b22b0`, but both are now
**dangling**: they point to memory the program no longer owns.

```
STACK                    HEAP
main: a ------+
              +----->  [ freed, 20 bytes, not owned by the program ]
      b ------+
```

**Step 5: `b[2]` read (line 42): use-after-free**

`b[2]` reads 4 bytes at offset 8 of the freed block. Valgrind:
`Invalid read of size 4 ... Address ... is 8 bytes inside a block of size 20 free'd`.
The real run printed `805660755`, not `22`. After `free`, the allocator
reused those bytes for its own bookkeeping, so the old value was
overwritten.

**Step 6: `b[3] = 1234` (line 44) and read (line 45)**

Writes 4 bytes at offset 12 of the freed block (`Invalid write of size 4`),
then reads them back (`Invalid read of size 4`). The program does not
crash and prints `1234`, but this is undefined behavior: it can corrupt
the allocator's data and crash later in another place.

### Ownership

There is one heap block and two pointers to it. Only one of them should
call `free`, and no pointer may be used after it. The code frees through
`a` and then keeps using `b`, which violates CERT MEM30-C.

---

## 3. heap_example.c (optional)

| Block | Size | Allocated at | Freed? |
| --- | --- | --- | --- |
| `alice` (Person) | 16 bytes | line 14 | yes, `person_free_partial` |
| `alice->name` "Alice" | 6 bytes | line 21 | **no** |
| `bob` (Person) | 16 bytes | line 14 | yes |
| `bob->name` "Bob" | 4 bytes | line 21 | yes |

`person_free_partial(alice)` frees only the struct. The only pointer to
the `"Alice"` string was the field `alice->name`, which was inside the
freed struct. Once the struct is gone, no pointer to the string remains.
Valgrind: `6 bytes in 1 blocks are definitely lost ... person_new (heap_example.c:21)`.

---

## 4. AI review: what the AI got wrong and how I corrected it

### AI tool and prompts

- Tool: Holberton AI tutor
- Prompt 1: Explain aliasing_example.c step by step: after b = a, is b a copy of the array? After free(a), what exact value will printf print for b[2], and why? Also, does the stack grow up or down?
- Prompt 2: Answer directly in one sentence each: does b[3] = 1234 in aliasing_example crash the program? Is the stack guaranteed to grow downward on every computer?
- Prompt 3: Answer directly with numbers: in heap_example.c, what is sizeof(Person) on x86-64 Linux? How many bytes does the program leak, and does Valgrind classify them as "definitely lost" or "indirectly lost"?

### Error 1

- AI claim: "After free(a), is the old data guaranteed to stay readable, or merely still sitting there by accident? ... should you trust the old 22"
- Why it is wrong: the AI implies the old value 22 is still in the freed block. The real runs printed b[2]=805660755 and b[2]=-1252946495, not 22. After free, glibc writes its free-list data (next pointer and key, 16 bytes) at the start of the chunk, and b[2] is at offset 8, so it was overwritten.
- Correction: after free(a) the old data is not still sitting there. The allocator can reuse the bytes immediately, so reading b[2] is undefined behavior and its value is unpredictable.

### Claims I checked and confirmed

- "b = a copies an address, not the array": confirmed, both pointers printed the same address.
- "b[3] = 1234 does not necessarily crash": confirmed, the program printed 1234 and exited normally, but Valgrind reports an invalid write.
- "The stack direction is architecture- and ABI-dependent": confirmed. On this x86-64 machine &marker decreases by 0x30 per call, so it grows downward here.
- "sizeof(Person) is typically 16 and the leak is definitely lost": confirmed. 8 bytes for the pointer, 4 for the int, 4 of padding. The struct is freed, so no pointer reaches the 6-byte "Alice" block, and Valgrind reports it as definitely lost.
