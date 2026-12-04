# Memory Maps

## Environment and method

- Platform: macOS on Apple Silicon (arm64), Apple clang, built with the provided `Makefile` (`-Wall -Wextra -Werror -pedantic -std=gnu89 -g`)
- Debugger: LLDB (same role as GDB on Linux)
- All addresses below come from my own LLDB session. Absolute addresses change between runs, but the distances between them stay the same.

Notation:
- **STACK**: memory inside a function's frame. It exists only while that call is running.
- **HEAP**: memory from `malloc`. It exists until `free` is called on it.
- The stack grows toward **lower** addresses.

---

## 1. stack_example.c

This program uses **no heap memory**. Every variable is on the stack.

### Which variables belong to which function

| Variable | Function | Region | Lifetime |
|---|---|---|---|
| `depth`, `max_depth`, `marker` | `walk_stack` | stack | one copy per `walk_stack` call, ends when that call returns |
| `label`, `depth` | `dump_frame` (parameters) | stack | one copy per `dump_frame` call |
| `local_int`, `local_buf[16]`, `p_local` | `dump_frame` | stack | one copy per `dump_frame` call |
| `"enter"`, `"exit"` | string literals | read-only program data (`0x100000693`), not stack | whole program |

`walk_stack` does **not** contain `local_int`, `local_buf` or `p_local`. Those exist only inside `dump_frame`.

### Step 1: `main` calls `walk_stack(0, 3)` (line 35)

A frame for `walk_stack(depth=0)` is created. `marker = depth * 10 = 0`, at `0x16fdfeff4`.

### Step 2: each `walk_stack` calls `dump_frame("enter", depth)` (line 22), then calls itself (line 26)

`dump_frame` runs, prints, and **returns** before `walk_stack` calls itself. So its frame is destroyed before the next `walk_stack` frame is created.

### Step 3: deepest point, inside `dump_frame("enter", 3)`

Breakpoint: `breakpoint set -n dump_frame -c 'depth == 3'`. Output of `bt`:

```
frame #0  dump_frame(label="enter", depth=3)    stack_example.c:5
frame #1  walk_stack(depth=3, max_depth=3)      stack_example.c:22
frame #2  walk_stack(depth=2, max_depth=3)      stack_example.c:26
frame #3  walk_stack(depth=1, max_depth=3)      stack_example.c:26
frame #4  walk_stack(depth=0, max_depth=3)      stack_example.c:26
frame #5  main                                  stack_example.c:35
```

Memory map at this moment:

```
STACK (higher addresses at the top, grows downward)
  main
  walk_stack(depth=0)    marker @0x16fdfeff4 = 0
  walk_stack(depth=1)    marker @0x16fdfefb4 = 10
  walk_stack(depth=2)    marker @0x16fdfef74 = 20
  walk_stack(depth=3)    marker @0x16fdfef34 = 30
  dump_frame("enter",3)  local_int @0x16fdfeed8 = 103
                         p_local   = 0x16fdfeed8  (alias of local_int)
                         local_buf @0x16fdfeee8 = 'D', '\0', then 14 leftover bytes
HEAP
  (none)
```

Observations:
- There are **4 `walk_stack` frames** alive at the same time, each with its own `marker` and `depth`. They share a name, not memory.
- There is only **1 `dump_frame` frame**, so only one `local_int`, `local_buf` and `p_local` exist right now, not four.
- Each `walk_stack` frame is **64 bytes**: `0x16fdfeff4 - 0x16fdfefb4 = 64`, and the gap is the same between every depth.
- Deeper calls have **lower** addresses (`...eff4` → `...ef34`), so the stack grows downward.

### Step 4: variables exist before they are assigned

When LLDB first stopped in `dump_frame("enter", 3)` it was at **line 5**, before any line of the function had run:

| Variable | At line 5 (before assignment) | At line 9 (after lines 5 and 7 ran) |
|---|---|---|
| `local_int` | `-1653254292` (garbage) | `103` (= 100 + 3) |
| `p_local` | `0x16fdfeef0` (garbage) | `0x16fdfeed8` (= `&local_int`) |
| `&local_int` | `0x16fdfeed8` | `0x16fdfeed8` |

The address of `local_int` never changes: the variable **exists from the moment the frame is created**. Until line 5 runs, it only holds leftover bytes from whatever used that stack memory before.

`local_buf` is only partly initialised: lines 9 and 10 set `local_buf[0] = 'D'` and `local_buf[1] = '\0'`. Bytes 2 to 15 keep leftover garbage. This is not a bug, because the program only reads `local_buf[0]`.

`p_local` points to `local_int` in the **same** frame. Both die at the same moment, so this alias is always safe.

### Step 5: unwinding, and why `exit` prints the same addresses as `enter`

At depth 3, `depth < max_depth` is false, so the recursion stops. Each `walk_stack` then calls `dump_frame("exit", depth)` (line 28) and returns. Frames are destroyed in reverse order: depth 3, 2, 1, then 0.

The program prints the **same addresses** for `[enter] depth=3` and `[exit] depth=3`. I checked whether it is the same frame still alive:

| | `enter` call | `exit` call |
|---|---|---|
| `&local_int` | `0x16fdfeed8` | `0x16fdfeed8` |
| `local_int` at line 5 | garbage | `51445976` (garbage again, not 103) |
| called from (`bt` frame #1) | `walk_stack` line **22** | `walk_stack` line **28** |

**Conclusion:** it is a **new** call, not the old frame. The `enter` call returned and its frame was destroyed. The `exit` call is made from the same `walk_stack(depth=3)` frame, so the stack pointer is in the same position and the new frame lands at the same address. If it were the same frame, `local_int` would still be 103, but it is garbage, because other code (the `printf` at line 23) reused that stack memory in between.

**Same address does not mean same object.** Lifetime belongs to each call.

---

## 2. aliasing_example.c

### Step 1: `make_numbers(5)` creates the heap block (lines 4 to 20, called at line 30)

```
STACK make_numbers frame (temporary)
  arr -> heap block A
HEAP
  block A @0x10065d560, 20 bytes (5 * sizeof(int)): [0][11][22][33][44]
```

When `make_numbers` returns, its frame (with `arr` and `i`) is destroyed. Block A is on the heap, so it survives. Its address is returned and stored in `a`, so ownership moves to `a`.

### Step 2: `b = a;` (line 34): two names, one block

LLDB at line 38, before `free`:

```
STACK main
  a @0x16fdff020 = 0x10065d560 --+
  b @0x16fdff018 = 0x10065d560 --+--> HEAP block A [0][11][22][33][44]
```

- `a` and `b` hold the **same address**: `b = a` copied the address, not the array. There is **one** heap block with two names.
- `a` and `b` themselves are two separate 8-byte variables on the **stack** (`0x16f...`). The data they point to is on the **heap** (`0x100...`).
- The program prints `a[2]=22 b[2]=22`: the same element, read through two names.
- Ownership: `a` is the owner (it is the one passed to `free`); `b` is an alias.

### Step 3: `free(a);` (line 38): the block's lifetime ends

LLDB at line 40, after `free`:

| | before `free` | after `free` |
|---|---|---|
| `a` | `0x10065d560` | `0x10065d560` (unchanged) |
| `b` | `0x10065d560` | `0x10065d560` (unchanged) |
| block contents (`parray 5 b`) | `0 11 22 33 44` | `4 0 4 0 0` |

```
STACK main
  a = 0x10065d560   dangling
  b = 0x10065d560   dangling
HEAP
  block A @0x10065d560: FREED. Contents now [4][0][4][0][0] (allocator bookkeeping, not program data)
```

- `free` does **not** change any pointer variable. `a` and `b` still hold the old address, but it no longer refers to a valid object.
- `free` **does** end the block's lifetime. The macOS allocator immediately reused the freed bytes, which is why the numbers changed.
- Because there was only one block, freeing it through `a` also makes `b` dangling.

### Step 4: line 40: printing `b`

Only the pointer's **value** is printed (`b=0x10065d560 (dangling)`). No memory is read through it here.

### Step 5: line 42: reading `b[2]` (use-after-free, read)

Reads 4 bytes from the freed block. The program printed `reading b[2]=4`, not the original `22`, because the allocator overwrote that memory. The value has no meaning; the access itself is the bug.

### Step 6: lines 44 to 45: `b[3] = 1234`, then reading it (use-after-free, write then read)

Writes into memory the allocator now owns, which can corrupt its bookkeeping. It printed `wrote b[3]=1234` only because nothing reused that spot in between. The program exited with status 0, but **no crash does not mean the access was valid**.

### Step 7: end of `main`

No leak: the block was freed exactly once. The bug is about **when** it was accessed (after its lifetime ended), not about losing it.

---

## AI errors found and corrected

AI tool used: Claude (a separate session with no access to my results)
Prompts used:
- aliasing_example.c: "Generate a step-by-step memory map of this C program: stack frames and local variables, heap allocations, pointer values and aliases, and object lifetimes. Explain what happens after free(a) and what b[2] will print."
- stack_example.c: "Generate a step-by-step memory map of this program. How many copies of local_int exist at maximum recursion depth? Why does the [exit] line print the same addresses as the [enter] line? Is it the same stack frame?"

Most of the AI output was correct (one heap block with two names, free ends the block not the pointers, one dump_frame frame at a time, the exit call is a new frame). The errors below were found by checking every claim against my LLDB session.

### Error 1: wrong prediction of the freed block's contents (aliasing_example)

> **AI said:** b[2] would be "the low 32 bits of the tcache key", "often a large positive or negative value", and "[4] at offset 16 is usually left as it was (44)".

**Why it is wrong:** the AI assumed x86-64 Linux with glibc. My program runs on macOS (arm64), which uses a different memory allocator. In LLDB, `parray 5 b` right after `free(a)` showed `4 0 4 0 0`: `b[2]` was `4` (small, not large), and `[4]` changed from `44` to `0`, so it was not left untouched. The program printed `reading b[2]=4`.

**Correction:** what a freed block contains depends entirely on the allocator. The only reliable fact is that reading `b[2]` after `free(a)` is a use-after-free (undefined behaviour). The value printed has no meaning and must not be predicted as if it were a property of the program.

### Error 2: wrong frame size (stack_example)

> **AI said:** "Each &local_int is 48 bytes lower than the one before, matching the walk_stack frame size."

**Why it is wrong:** I measured the distance between `&marker` at consecutive depths in LLDB: `0x16fdfeff4 - 0x16fdfefb4 = 64`, and the gap is 64 at every depth (`...eff4`, `...efb4`, `...ef74`, `...ef34`). The AI stated an assumed size as if it were the result.

**Correction:** each `walk_stack` frame is 64 bytes on my machine (macOS arm64, clang). Frame size depends on the architecture and compiler; only the pattern (constant gap, decreasing addresses) is general.

### Error 3: incomplete explanation of why the exit frame holds new values (stack_example)

> **AI said:** "In between, that same memory was overwritten by walk_stack(d+1) and everything below it."

**Why it is incomplete:** this cannot be true at depth 3. Since `depth < max_depth` is false at depth 3, `walk_stack(4)` is never called. But in LLDB, at the start of `dump_frame("exit", 3)` (line 5), `local_int` held `51445976` (garbage), not the old `103`, at the same address `0x16fdfeed8`. `bt` showed the call coming from `walk_stack` line 28, while the enter call came from line 22.

**Correction:** at depth 3, the old `dump_frame` memory was overwritten by the `printf` on line 23, which ran after `dump_frame("enter", 3)` returned and used the same stack area. The conclusion stays the same (a new frame at the same address, not the old one), but the reason has to match what actually ran between the two calls.
