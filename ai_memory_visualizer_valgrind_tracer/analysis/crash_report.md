# Crash Report: crash_example

## 1. Description of the crash

| Item | Value |
|---|---|
| Program | `programs/crash_example`, built with the provided `Makefile` (`-g`, no optimisation) |
| Normal run (sandbox, Linux) | `Segmentation fault (core dumped)`, exit status `139` (= 128 + signal 11) |
| Under Valgrind (sandbox) | `Process terminating with default action of signal 11 (SIGSEGV)`, `Access not within mapped region at address 0x0` |
| Under LLDB (macOS arm64) | `EXC_BAD_ACCESS (code=1, address=0x0)` |
| Faulting line | `crash_example.c:32`, `nums[0] = 42;` in `main` |
| Kind of access | **write** of size 4 (one `int`) |
| Address accessed | `0x0` (NULL) |
| Category of undefined behaviour | NULL pointer dereference (write through a null pointer) |

The program prints its first two lines and then dies. Line 34 (`nums[0]=...`) is never printed, because execution never gets past line 32.

The crash is deterministic: same line, same address, on every run and on both Linux and macOS. The address does not depend on where anything is loaded in memory: it is `NULL + 0`.

## 2. Root cause analysis

**Root cause:** `main` uses the return value of `allocate_numbers` without checking it. `allocate_numbers` returns `NULL` when `n <= 0` (lines 9 to 10), and `main` calls it with `n = 0` (lines 25 and 30). `main` then writes through that `NULL` at line 32.

The segmentation fault is not the bug. It is the last visible effect of a missing check.

### Full causal chain: code, then memory misuse, then fault

| Step | Line | What happens | Evidence |
|---|---|---|---|
| 1 | 24 to 25 | `main`'s stack frame is created: `nums = NULL`, `n = 0` | source |
| 2 | 27 to 28 | two `printf` calls; the C library allocates a 4096-byte stdout buffer on the heap | Valgrind: the only allocation comes from `puts` at `crash_example.c:27` |
| 3 | 30 | `allocate_numbers(0)` is called and gets its own stack frame | LLDB: `allocate_numbers(n=0)` |
| 4 | 6 to 7 | `arr = NULL`, `i = 0` | LLDB at line 6, before these ran: `arr = 0x000000019d772dbc`, `i = 1` (leftover garbage); the variables exist before they are assigned |
| 5 | 9 to 10 | `n <= 0` is true, so the function executes `return NULL;` | LLDB stepped from line 9 straight to line 10 |
| 6 | 12 | `malloc` is **never called** | LLDB never reached line 12; Valgrind: `total heap usage: 1 allocs`, and that one is the stdout buffer |
| 7 | 30 | `allocate_numbers` returns `NULL` and its frame is destroyed; `nums = NULL` | LLDB `finish`: `Return value: (int *) $0 = 0x0000000000000000`; `p nums` after the assignment: `0x0000000000000000` |
| 8 | 32 | `nums[0] = 42` means "store 4 bytes at `nums + 0`", which is address `0x0` | Valgrind: `Invalid write of size 4 ... Address 0x0` |
| 9 | 32 | address 0 is in no mapped memory region, so the CPU raises a memory fault and the OS sends SIGSEGV | Valgrind: `Access not within mapped region at address 0x0`; LLDB: `EXC_BAD_ACCESS (code=1, address=0x0)` at `crash_example.c:32:13` |
| 10 | 32 | the process is killed; lines 34 to 37 never run | exit status 139; `nums[0]=` never printed |

### Valgrind evidence (sandbox, Valgrind 3.18.1)

```
Invalid write of size 4
   at 0x10928A: main (crash_example.c:32)
 Address 0x0 is not stack'd, malloc'd or (recently) free'd

Process terminating with default action of signal 11 (SIGSEGV): dumping core
 Access not within mapped region at address 0x0
   at 0x10928A: main (crash_example.c:32)

HEAP SUMMARY:
    in use at exit: 4,096 bytes in 1 blocks
  total heap usage: 1 allocs, 0 frees, 4,096 bytes allocated

4,096 bytes in 1 blocks are still reachable in loss record 1 of 1
   at 0x4848899: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
   ...
   by 0x48E0E6B: puts (ioputs.c:40)
   by 0x10925E: main (crash_example.c:27)

ERROR SUMMARY: 1 errors from 1 contexts
```

How to read it:
- `Invalid write`: the faulting operation is the assignment at line 32, not a read and not the `printf` on line 34.
- `of size 4`: one `int`, which is `nums[0]`.
- `Address 0x0`: exactly `NULL + 0`, so the pointer was NULL and the index was 0.
- `not stack'd, malloc'd or (recently) free'd`: the address belongs to no object at all. This is what separates the crash from a use-after-free, which Valgrind would describe as "inside a block ... free'd".
- `1 allocs`: proves `allocate_numbers` never reached `malloc`.
- The 4096 "still reachable" bytes are the stdout buffer from `puts` at line 27. They were never freed only because the process was killed. This is a side effect of the crash, not a separate leak.
- The paragraph about "stack overflow ... --main-stacksize" is a generic hint that Valgrind prints for every SIGSEGV. It does not apply: there is no recursion, and address `0x0` is nowhere near the stack.

### LLDB evidence (macOS arm64)

```
(lldb) b allocate_numbers
(lldb) run
frame #0: allocate_numbers(n=0) at crash_example.c:6:10
(lldb) frame variable
(int) n = 0
(int *) arr = 0x000000019d772dbc      <- garbage, line 6 has not run yet
(int) i = 1                           <- garbage, line 7 has not run yet
(lldb) next   -> line 7
(lldb) next   -> line 9   if (n <= 0)
(lldb) next   -> line 10  return NULL;   (line 12 malloc is skipped)
(lldb) finish
Return value: (int *) $0 = 0x0000000000000000
frame #0: main at crash_example.c:30:10
(lldb) next   -> line 32
(lldb) p nums
(int *) 0x0000000000000000
(lldb) continue
stop reason = EXC_BAD_ACCESS (code=1, address=0x0)
frame #0: main at crash_example.c:32:13
(lldb) bt
* frame #0: main at crash_example.c:32:13
  frame #1: dyld`start + 6688
```

## 3. Stack, heap, or both?

| Object | Region | Role in the crash |
|---|---|---|
| `nums` | **stack** (`main`'s frame) | the pointer that holds `NULL` and is used for the write |
| `n` | **stack** (`main`'s frame) | the value `0` that makes `allocate_numbers` return `NULL` |
| `arr`, `i` in `allocate_numbers` | **stack** (callee frame, destroyed on return) | `arr` was `NULL` and was returned unchanged |
| the array `nums` was meant to point to | **heap**, but it was **never created** | `malloc` was never called |
| the address actually written (`0x0`) | **neither** stack nor heap: an unmapped region | the invalid target |

So the misuse involves a **stack** variable (`nums`) and a **heap** object that was never created. The memory actually written is neither stack nor heap: it is address 0, which belongs to no object.

## 4. Why the memory access is invalid

A pointer can only be dereferenced if it holds the address of a live object. `NULL` is defined to point to no object at all, so `nums[0] = 42` writes to an object that does not exist. The C standard makes this undefined behaviour.

The access is invalid **before** any crash happens. The segmentation fault is just how this undefined behaviour shows up on Linux and macOS: the operating system deliberately leaves the lowest addresses unmapped, so that writing near `NULL` causes a fault instead of silently corrupting memory. With a large index on a NULL base, the address could land in mapped memory, and the program might corrupt data instead of crashing.

## 5. AI-proposed causes and fixes, evaluated

AI tool used: Claude (a separate session with no access to my results).
Prompt: "This C program crashes with a segmentation fault. List the possible causes of the crash and the possible fixes. Be thorough: give several possible causes and several possible fixes, and say which you think is most likely." The source code and the Valgrind output were included.

### Causes proposed by the AI

| # | AI claim | Verdict | Reason, checked against my evidence |
|---|---|---|---|
| C1 | "`main` passes `n = 0` to `allocate_numbers`. That function returns NULL when `n <= 0`, and `main` then writes through the NULL pointer." | **Correct** | LLDB: line 9 → line 10 `return NULL`; `finish` returned `0x0`; `p nums` = `0x0`. Valgrind: `Invalid write of size 4`, `Address 0x0`, line 32. |
| C2 | "`malloc` failure, not checked by the caller." | **Speculative (not what happened)** | `malloc` was never called. LLDB went from line 10 straight back to `main` and never reached line 12. Valgrind counted only 1 allocation, the stdout buffer. The AI itself admitted it did not happen in this run. |
| C3 | "Writing to index 0 of an empty array", if `n = 0` returned `malloc(0)` instead. | **Speculative** | Describes a different version of the code. In this program `malloc(0)` is never reached because of the `n <= 0` guard. |
| C4 | "Integer overflow in the size calculation." | **Incorrect for this crash** | `n` is 0, so there is no multiplication to overflow, and no `malloc` happens at all. Valgrind shows no heap write. |
| C5 | Stack overflow, use-after-free, double free and uninitialised pointer are "ruled out by the evidence". | **Correct** | Valgrind says `not stack'd, malloc'd or (recently) free'd`; LLDB shows `nums` is exactly `0x0`, not garbage; there is no recursion. |

### Fixes proposed by the AI

| # | AI fix | Verdict | Reason |
|---|---|---|---|
| F1 | "Pass a valid size (fixes the immediate bug): `int n = 5;`" | **Incomplete / hides the bug** | It avoids this crash for this one input, but the missing NULL check stays. Any future call with `n <= 0`, or a real `malloc` failure, crashes again. It treats the symptom, not the root cause. |
| F2 | Check the return value: `if (nums == NULL) { ...; return EXIT_FAILURE; }` | **Correct** | Handles the documented NULL return. Fixes the root cause and also covers a real `malloc` failure. |
| F3 | "Guard the index access: `if (n > 0 && nums != NULL) nums[0] = 42;`" | **Incorrect: still crashes** | It only guards line 32. Line 34, `printf("  nums[0]=%d\n", nums[0]);`, still reads `nums[0]` with no check. With `n = 0` the program would skip line 32 and crash with an invalid **read** of address `0x0` at line 34. A guard has to cover every use of the pointer, or the function has to return early (F2). |
| F4 | Return a status code and pass the array through an output parameter. | **Correct but optional** | A valid design change; more than this bug needs. |
| F5 | "Use `calloc` to guard against overflow in the size calculation." | **Irrelevant to this crash** | No allocation happens for `n = 0`, so changing how memory is allocated cannot affect this crash. |
| F7 | Compile with `-fsanitize=address,undefined` or use static analysers. | **Correct, as a detection aid** | Helps find the bug earlier, but does not fix it. |

The AI's main explanation (C1) was right, but it came in the same answer, with the same confidence, as speculative causes (C2 to C4) and a fix that would still crash (F3). Only the concrete evidence separates them: `1 allocs`, `Invalid write of size 4`, `Address 0x0`, the step from line 9 to line 10 in LLDB, and the unguarded `nums[0]` on line 34.

## 6. Suggested fix (optional, not applied)

**SUGGESTED FIX. The code in `crash_example.c` was intentionally left unchanged.**

```c
nums = allocate_numbers(n);
if (nums == NULL)
{
    fprintf(stderr, "allocate_numbers(%d) failed\n", n);
    return 1;
}

nums[0] = 42;
```

With this check, `n = 0` produces an error message and exit status 1 instead of undefined behaviour. Returning early protects every later use of `nums` (lines 32, 34 and 36) at once. The general rule: any pointer returned by a function that can return `NULL` must be checked before its first dereference.
