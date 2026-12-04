# Valgrind Analysis

Analysis of every Valgrind report for `heap_example` and `aliasing_example`. Each warning is classified, linked to a specific memory object and line, and explained as a lifetime or ownership violation. The explanations use the memory maps in `memory_maps.md`.

## Environment and command

- Holberton sandbox: Ubuntu 22.04, gcc 11, Valgrind 3.18.1
- Built with the provided `Makefile` (`-Wall -Wextra -Werror -pedantic -std=gnu89 -g`)

```
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./heap_example
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./aliasing_example
```

| Flag | Why |
|---|---|
| `--leak-check=full` | shows where each leaked block was allocated, not just totals |
| `--show-leak-kinds=all` | also shows indirectly lost, possibly lost and still reachable blocks |
| `--track-origins=yes` | shows where uninitialised values come from |

No "uninitialised value" errors were reported by either program, even with `--track-origins=yes`.

## Summary

| # | Program | Valgrind message | Classification | Memory object | Real cause |
|---|---|---|---|---|---|
| 1 | heap_example | 6 bytes in 1 blocks are definitely lost | memory leak: leak due to lost ownership | Alice's name `"Alice\0"` (6 bytes) | `person_free_partial` (line 41, called at line 69) frees the struct but not `p->name` |
| 2 | aliasing_example | Invalid read of size 4, 8 bytes inside a block of size 20 free'd | use-after-free (read) | `b[2]` in the freed array | line 42 |
| 3 | aliasing_example | Invalid write of size 4, 12 bytes inside a block of size 20 free'd | use-after-free (write) | `b[3]` | line 44 |
| 4 | aliasing_example | Invalid read of size 4, 12 bytes inside a block of size 20 free'd | use-after-free (read) | `b[3]` | line 45 |

---

## 1. heap_example

### Output (addresses shortened)

```
HEAP SUMMARY:
    in use at exit: 6 bytes in 1 blocks
  total heap usage: 5 allocs, 4 frees, 4,138 bytes allocated

6 bytes in 1 blocks are definitely lost in loss record 1 of 1
   at 0x...: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
   by 0x...: person_new (heap_example.c:21)
   by 0x...: main (heap_example.c:51)

LEAK SUMMARY:
   definitely lost: 6 bytes in 1 blocks
   indirectly lost: 0 bytes in 0 blocks
ERROR SUMMARY: 1 errors from 1 contexts
```

### Accounting: which allocation is which

| # | Allocation | Line | Size | Freed? |
|---|---|---|---|---|
| 1 | stdout buffer (made by `printf`, not by the program) | 49 | 4096 | yes |
| 2 | Alice's `Person` struct | 14 (called from 51) | 16 | yes, line 41 via line 69 |
| 3 | Alice's name `"Alice\0"` | 21 (called from 51) | 6 | **no** |
| 4 | Bob's `Person` struct | 14 (called from 52) | 16 | yes, line 67 |
| 5 | Bob's name `"Bob\0"` | 21 (called from 52) | 4 | yes, line 66 |

4096 + 16 + 6 + 16 + 4 = 4138 bytes, and 5 allocs with 4 frees. Both match Valgrind's totals. The leaked 6 bytes equal `strlen("Alice") + 1`, and the trace goes through `main` line 51 (`alice = person_new(...)`), so the leaked block is Alice's name.

`sizeof(Person)` is 16: an 8-byte `char *name`, a 4-byte `int age` and 4 bytes of padding.

### Classification: definitely lost (leak due to lost ownership)

Ownership chain: `alice` (stack) → struct (heap) → `alice->name` → name block (heap). The name block can only be reached through the struct.

`person_free_partial(alice)` (line 69) runs `free(p)` at line 41 and nothing else. The struct's lifetime ends, and with it the only stored pointer to the name block. The name block is still allocated, but no pointer to it exists anywhere: not in registers, on the stack, in globals, or in any live heap block. It can never be freed.

### Why line 21 is not the bug

For a leak, Valgrind can only show where the block was **allocated**, because it checks at exit which blocks have no pointers left. Line 21 (`p->name = malloc(len + 1)`) is correct code. The real misuse is the missing `free(p->name)` in `person_free_partial` (line 41), reached from line 69.

### Why "definitely lost" and not "indirectly lost"

"Indirectly lost" means the only pointer to a block lives inside **another leaked block**. Here the struct that held the pointer was **freed**, not leaked. Freed memory doesn't count as a place where a pointer can live, so the name block has zero pointers to it, which makes it definitely lost.

### Compare with Bob

`main` frees Bob correctly: `free(bob->name)` (line 66) before `free(bob)` (line 67). Alice's path skips the first step.

### Suggested fix (not applied)

```c
free(p->name);
free(p);
```
inside `person_free_partial`, in that order.

---

## 2. aliasing_example

### Output

```
Invalid read of size 4
   at 0x1092F5: main (aliasing_example.c:42)
 Address 0x4a8d088 is 8 bytes inside a block of size 20 free'd
   at 0x484B27F: free (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
   by 0x1092D1: main (aliasing_example.c:38)
 Block was alloc'd at
   at 0x4848899: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
   by 0x1091E4: make_numbers (aliasing_example.c:12)
   by 0x109272: main (aliasing_example.c:30)

Invalid write of size 4
   at 0x109315: main (aliasing_example.c:44)
 Address 0x4a8d08c is 12 bytes inside a block of size 20 free'd
   (same free and alloc stacks)

Invalid read of size 4
   at 0x109323: main (aliasing_example.c:45)
 Address 0x4a8d08c is 12 bytes inside a block of size 20 free'd
   (same free and alloc stacks)

aliasing_example: aliasing and use-after-free (Valgrind should report it)
  a=0x4a8d080 b=0x4a8d080 a[2]=22 b[2]=22
  after free(a): b=0x4a8d080 (dangling)
  reading b[2]=22
  wrote b[3]=1234

HEAP SUMMARY:
    in use at exit: 0 bytes in 0 blocks
  total heap usage: 2 allocs, 2 frees, 4,116 bytes allocated
All heap blocks were freed -- no leaks are possible
ERROR SUMMARY: 3 errors from 3 contexts
```

### How to read each part

| Part | Meaning here |
|---|---|
| `Invalid read` / `Invalid write` | the program touched memory it no longer owns |
| `of size 4` | one `int` (4 bytes) |
| `block of size 20` | the array from `make_numbers`: `5 * sizeof(int)` |
| `8 bytes inside` | offset 8 = index 2, so `b[2]` |
| `12 bytes inside` | offset 12 = index 3, so `b[3]` |
| `free'd at ... line 38` | the block's lifetime ended at `free(a)` |
| `alloc'd at ... line 12 (called from 30)` | identifies the block: the array returned into `a` |

Address check: the block starts at `0x4a8d080` (printed as `a`). `0x4a8d080 + 8 = 0x4a8d088` and `0x4a8d080 + 12 = 0x4a8d08c`, which both match Valgrind.

### Error at line 42: invalid read of size 4 (`b[2]`)

- **Type:** use-after-free (read).
- **Object:** element 2 of the freed 20-byte heap array.
- **Misuse:** `b = a` (line 34) made `b` an alias: same address, one block. `free(a)` at line 38 ended the block's lifetime. `free` does not change `a` or `b`, so `b` still holds `0x4a8d080`, but that address no longer refers to a valid object. Line 42 reads through it.

### Error at line 44: invalid write of size 4 (`b[3] = 1234`)

- **Type:** use-after-free (write). This is the most dangerous of the three, because it changes memory the allocator now owns and can corrupt its bookkeeping.
- **Object:** element 3 of the freed array (offset 12).

### Error at line 45: invalid read of size 4 (`b[3]`)

- **Type:** use-after-free (read).
- **Object:** the same `b[3]`. It is a separate Valgrind context because it is a different instruction (a read) from the write at line 44.

### What Valgrind did not report, and why

| Line | Code | Reported? | Why |
|---|---|---|---|
| 36 | `a[2]`, `b[2]` before `free` | no | the block is still alive; aliasing alone is not an error |
| 40 | `printf("%p", (void *)b)` | no | only the pointer's value is printed; no memory is read through it |
| end | no leak | no | the one block was freed exactly once |

### Why it still printed 22 and 1234

Under Valgrind, `reading b[2]=22` shows the original value. Valgrind keeps freed blocks unchanged in a quarantine so it can detect accesses to them. Without Valgrind the result depends on the allocator: on my Mac (LLDB, see `memory_maps.md`) the same block became `4 0 4 0 0` right after `free`, and the program printed `reading b[2]=4`. The value means nothing; the access itself is the bug.

---

## AI explanations that were incorrect

AI tool used: Claude (a separate session with no access to my results).
Prompt: "For each Valgrind error: explain it, say which memory is involved, which line of code causes it, the type of error, and how to fix it. Also tell me how many errors Valgrind reports for program 2 and why." The code and Valgrind output of both programs were included.

Most of the AI's answer was correct (the 6-byte leak is Alice's name, definitely lost rather than indirectly lost, 3 use-after-free errors, line 40 not reported). The errors below were found by checking every line number against the source code (`cat -n heap_example.c`).

### Error 1: wrong line given as the cause of the leak

> **AI said:** "The line that actually causes it: line 66, person_free_partial(alice)."

**Why it is wrong:** line 66 is `free(bob->name);`, which is correct code that frees Bob's name. The call `person_free_partial(alice);` is on **line 69**. Following the AI's line number would send someone to the wrong code.

**Correction:** the leak is caused by `person_free_partial(alice)` at line 69, whose body (line 41) frees only the struct and never `p->name`.

### Error 2: wrong lines for Bob's correct cleanup

> **AI said:** "Bob has no leak because main frees bob->name before bob (lines 63 and 64)."

**Why it is wrong:** lines 63 and 64 are the two `printf` calls that print the addresses. The frees are `free(bob->name);` on **line 66** and `free(bob);` on **line 67**.

**Correction:** Bob is freed correctly at lines 66 and 67, inner block first, then the struct. This order is exactly what `person_free_partial` is missing for Alice.

**Lesson:** the AI's reasoning was right, but its line numbers were wrong. The task requires mapping each warning to a specific line, so every line number from an AI has to be checked against the code.
