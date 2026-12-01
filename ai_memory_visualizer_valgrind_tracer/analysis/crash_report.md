# Crash Report: crash_example

## 1. Description of the crash

- Program: `programs/crash_example.c`
- Observed behavior: the program prints its two header lines, then is
  terminated by the kernel with signal 11 (SIGSEGV). The line
  `nums[0]=...` is never printed and `free(nums)` is never reached.
- Faulting instruction: line 32, `nums[0] = 42;`
- Faulting address: `0x0`

Valgrind confirms the exact access:

```
Invalid write of size 4
   at 0x10928A: main (crash_example.c:32)
 Address 0x0 is not stack'd, malloc'd or (recently) free'd
Process terminating with default action of signal 11 (SIGSEGV)
 Access not within mapped region at address 0x0
```

- "Invalid write of size 4": one `int` is written.
- "Address 0x0": the write goes to address zero, which is a NULL pointer.
- "not stack'd, malloc'd or (recently) free'd": the address was never a
  valid object. It is not a stack variable, not a heap block, and not a
  freed block. This rules out use-after-free and heap overflow.

## 2. Root cause analysis: the causal chain

The crash follows from the code alone, step by step:

1. Line 25: `int n = 0;` The program asks for zero elements.
2. Line 30: `nums = allocate_numbers(n);`
3. Line 9-10, inside `allocate_numbers`: `if (n <= 0) return NULL;`
   Because `n` is 0, the function returns `NULL` **before** `malloc` is
   called (line 12 never runs). No heap block is created.
4. Back in `main`, `nums` now holds `NULL` (address `0x0`).
5. Line 32: `nums[0] = 42;` means `*(nums + 0) = 42`, a write of 4 bytes at
   address `0x0 + 0 = 0x0`. `main` never checks whether `nums` is `NULL`.
6. On Linux, the page that contains address 0 is never mapped into the
   process, so the CPU raises a page fault for this write.
7. The kernel finds no valid mapping for the address and sends SIGSEGV
   to the process, which ends it.

**Root cause:** the caller (`main`) ignores the documented failure value of
`allocate_numbers`. The function returns `NULL` for `n <= 0`, and `main`
dereferences the returned pointer without checking it.

The SIGSEGV is only the final visible effect. The bug is the unchecked
dereference of a NULL pointer at line 32.

## 3. Why the memory access is invalid

### Category of undefined behavior

**NULL pointer dereference.** The C standard says that applying `*` (or
`[]`) to a null pointer is undefined behavior. CERT rule:
**EXP34-C, "Do not dereference null pointers"**.

### Stack, heap, or both?

| Item | Where it lives | Valid? |
| --- | --- | --- |
| `nums` (the pointer variable) | stack, in `main`'s frame | yes, it holds the value `NULL` |
| `n` | stack, in `main`'s frame | yes, it holds `0` |
| target of `nums[0]` (address `0x0`) | neither stack nor heap | **no object exists there** |

The invalid access is **neither a stack nor a heap object**. The pointer
variable is a valid stack variable, but the memory it points to does not
exist. Valgrind states this directly: `not stack'd, malloc'd or (recently)
free'd`.

### Why the crash is deterministic

- `n` is hard-coded to `0`, so `allocate_numbers` returns `NULL` on every run.
- Address `0x0` is the same on every run. ASLR moves the stack and heap,
  but it never maps page 0.
- So the program crashes at line 32 every time, with the same address.
  This conclusion comes from reading the code, not from running it again.

### Note on undefined behavior

Because this is undefined behavior, the C standard does not promise a
crash. On this platform (Linux, x86-64, built with `-O0`/`-g`) it always
produces SIGSEGV because page 0 is unmapped. An optimizing compiler is
allowed to assume a dereferenced pointer is never NULL, so the crash is a
property of the platform, not something the language guarantees.

## 4. AI review: critique of the AI explanation

### AI tool and prompt

- Tool: Holberton AI tutor
- Prompt: crash_example.c sets n = 0, calls allocate_numbers(n), then does
  nums[0] = 42 and crashes with a segmentation fault. List the possible
  causes of the crash and the possible fixes. Is the invalid memory on the
  stack or on the heap?

### Proposed causes

| AI claim | Verdict | Evidence |
| --- | --- | --- |
| "this is almost certainly an out-of-bounds write or a bad allocation result" | **Incorrect** | There is no allocation at all: line 10 returns `NULL` before `malloc` (line 12). With no block, there are no bounds to go out of. Valgrind: `not stack'd, malloc'd`. |
| "allocate_numbers returned NULL, so dereferencing it crashes" | **Correct** | Lines 9-10 return `NULL` for `n <= 0`. Valgrind shows `Address 0x0`. This is the real root cause. |
| "It returned a valid pointer, but for zero elements there is no nums[0] to write" | **Speculative, wrong for this code** | It would apply only if the function called `malloc(0)`. This code never reaches `malloc`. Also, writing past a tiny heap block usually corrupts the heap silently instead of faulting at address 0. |
| "The allocator/setup logic is wrong for n == 0" | **Incorrect** | Returning `NULL` for `n <= 0` is a deliberate, valid contract. The bug is in the caller, which ignores that contract. |

### Proposed fixes

| AI fix | Verdict | Reason |
| --- | --- | --- |
| "Check the returned pointer before use" | **Correct, the essential fix** | It addresses the root cause and also covers `malloc` failure. |
| "Reject n == 0 before indexing" | **Partially correct** | It avoids this crash, but `nums` can still be `NULL` if `malloc` fails. The NULL check is still needed. |
| "Only write nums[i] when i < n" | **Correct but incomplete** | With `n = 0` no write happens, but it does not protect other uses of a NULL pointer. |
| "Make allocate_numbers handle zero explicitly and document the contract" | **Already done** | The function already handles zero (line 9). Only the documentation is missing. |

### Stack vs heap

| AI claim | Verdict | Evidence |
| --- | --- | --- |
| "The invalid memory is on the heap if allocate_numbers allocated dynamically" | **Incorrect for this run** | It did not allocate. The target address `0x0` is neither heap nor stack (Valgrind: `not stack'd, malloc'd or (recently) free'd`). |
| "The variable nums itself is usually on the stack, but it points to heap memory" | **Half correct** | `nums` is on the stack (correct), but it points to **no memory** (NULL), not to heap memory. |

### Summary of the critique

The AI found the right cause (NULL return) but listed it next to wrong
ones and opened with "out-of-bounds write or bad allocation", which does
not fit the code. It answered the stack/heap question with a conditional
("if it allocated dynamically") instead of reading the code, which shows
no allocation happens. Its main mistake is mixing up three different bugs
(NULL dereference, heap overflow, `malloc` failure) that the code and
Valgrind can tell apart.

## 5. Suggested fix (optional, NOT applied to the code)

> **Suggested fix:** check the pointer returned by `allocate_numbers`
> before using it.

```c
nums = allocate_numbers(n);
if (nums == NULL)
{
    fprintf(stderr, "allocate_numbers failed or n <= 0\n");
    return 1;
}
nums[0] = 42;
```

This handles both cases where `NULL` is returned: `n <= 0` and `malloc`
failure. The source file was not modified, as the task requires.
