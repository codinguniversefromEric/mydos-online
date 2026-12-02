# MYDOS Tutorial: Milestone 7 — Running Programs (User Mode)

[中文](../milestone7-tutorial.md) | **English**

## Goal and result

Until now, everything MYDOS could do was a command hard-coded into the kernel. This milestone lets it **load and run programs from disk**, and the programs run in protected **ring 3**: a program that crashes, scribbles over memory or tries to touch hardware only ends itself, and the system keeps going. When you're done the version is v0.7.

This is the biggest difference between MYDOS and the original DOS. A DOS program owned the whole computer, and one buggy program took the machine down. MYDOS is designed on the assumption that "programs may have bugs, and may even be written by an AI", so the kernel must protect itself.

When it works you will see:

- Six programs in `C:\BIN`: `HELLO` `GUESS` `WC` `UPPER` `LIFE` `CRASH`
- Type a name to run it, with no `.EXE` and no need to be in `\BIN` (like DOS's PATH)
- `CRASH` demonstrates four kinds of misbehavior, all of them stopped:

```text
C:\>crash
Writing to address 0 (null pointer)...
Page Fault in program at 0x0000000000400139 (exception 14, address 0x0000000000000000)
Program terminated.
C:\>
```

| File | Responsibility |
| --- | --- |
| `gdt.c` | Adds ring 3 segment descriptors and the TSS |
| `process.c` | Entering/leaving ring 3, ELF loading, user memory |
| `syscall.c`, `syscall_nums.h` | `int 0x80` system calls |
| `user/lib/` | A tiny C library for programs |
| `user/programs/` | Six sample programs |

## Ring 0 and ring 3

x86 has four privilege levels, of which only two are used in practice:

| | Ring 0 (kernel) | Ring 3 (user programs) |
| --- | --- | --- |
| Accessible memory | Everything | Only pages whose page table entries have the User bit |
| `in` / `out` (touching hardware) | Allowed | #GP exception |
| `cli` / `hlt` / `lidt` / changing CR3 | Allowed | #GP exception |

How does the CPU know which ring it's in? From **the lowest 2 bits of the CS register**. So the GDT needs two more segments with DPL=3:

```c
0x00CFF2000000FFFF,   // 0x18 user data (F2: DPL 3, data, writable)
0x00AFFA000000FFFF,   // 0x20 user code (FA: DPL 3, code, 64-bit)
```

The selectors carry RPL 3: code segment `0x20 | 3 = 0x23`, data segment `0x18 | 3 = 0x1B`.

## TSS: which stack to switch to on an interrupt

While a program runs in ring 3, the stack belongs to the program. When an interrupt arrives (a key, the timer, a system call), the CPU jumps into the kernel — but the kernel **can't use the program's stack**: the program might have set rsp to garbage, and the kernel's first push would wreck things.

So when the CPU goes from ring 3 to ring 0 it switches stacks automatically, to the one stored in the `rsp0` field of the **TSS** (Task State Segment):

```c
struct tss {
    uint32_t reserved0;
    uint64_t rsp0, rsp1, rsp2;   // ← stack used when entering ring 0
    uint64_t reserved1;
    uint64_t ist[7];             // "emergency" stacks
    …
    uint16_t iomap_base;
};
```

The TSS takes two GDT slots (a 16-byte descriptor) and is loaded with `ltr 0x28`.

`ist[0]` gets used too: **double faults switch to a separate clean stack** (IST field 1 in the IDT). Double faults are often caused by a blown stack, and handling them on that same stack just turns them into a triple fault and a reboot.

`iomap_base = sizeof(tss)` means "no I/O permission bitmap", so ring 3 touching any port is a #GP. That's why `CRASH PORT` gets stopped.

## Entering ring 3: pretending to return from an interrupt

The CPU has no "jump to ring 3" instruction, but `iretq` (interrupt return) restores CS from the stack — and if the stack holds a ring 3 CS, you land in ring 3. So we **build a fake interrupt frame ourselves**:

```text
push 0x1B          SS     user data segment
push user rsp      RSP
push 0x202         RFLAGS interrupts enabled (IF)
push 0x23          CS     user code segment
push entry point   RIP
iretq              → the CPU "returns" to the ring 3 entry point
```

This is `user_enter` in `process.c`, one of the few places MYDOS truly needs assembly (it has to control the stack precisely). Before going in, every general-purpose register is zeroed so no kernel data leaks to the program.

### How do we get back?

When a program ends it makes the `exit` system call. At that point the CPU is in the kernel, but on the `rsp0` stack, far away from where the prompt called `process_run`. The solution is the setjmp/longjmp idea:

- `user_enter` starts by pushing the six callee-saved registers and storing rsp in `saved_rsp`
- `user_leave(code)` switches rsp back to `saved_rsp`, pops those six registers and does `ret`

The effect: **`user_enter` appears to return normally, and its return value is the exit code**.

```c
int code = user_enter(entry, rsp, argc, argv);   // only "returns" once the program is done
```

`saved_rsp` must not be `static`: the assembly refers to it by name, but the compiler can't see any C code using it, optimizes it away, and linking fails with `undefined reference`.

## System calls

Programs can't touch hardware, so how do they print or read files? They ask the kernel to do it. The convention (much like Linux):

```text
rax = system call number     rdi, rsi, rdx = arguments
int $0x80
rax = return value
```

IDT entry 0x80 must have DPL 3, so ring 3 is allowed to trigger it with `int`; otherwise that's a #GP too.

### The entry point needs assembly

Earlier interrupt handlers used `__attribute__((interrupt))`, but that can't see the values of rax, rdi and friends. So `syscall_entry` is a small piece of assembly: it pushes all 15 general-purpose registers, which leaves the top of the stack laid out exactly as a `struct regs`, and passes its address to C:

```c
struct regs {
    uint64_t r15, r14, …, rbx, rax;   // reverse of the push order
    struct int_frame frame;            // rip cs rflags rsp ss pushed by the CPU
};

void syscall_dispatch(struct regs *r) {
    switch (r->rax) {
    case SYS_PUTS: … break;
    …
    }
    r->rax = ret;      // change the value on the stack; after it's popped, the program sees the return value
}
```

The system call numbers live in `src/syscall_nums.h`, and **the kernel and the user library include the same file**, so the two sides can never disagree.

| Number | Name | Purpose |
| --- | --- | --- |
| 0 | `exit` | End the program |
| 1 | `puts` | Print text |
| 2–4 | `getkey` `pollkey` `readline` | Keyboard |
| 5–9 | `open` `read` `write` `close` `delete` | Files |
| 10–12 | `ticks` `sleep` `time` | Time |
| 13–16 | `cls` `color` `screen` `gotoxy` | Screen |

(1.0 adds 17, `submit_score`, for the online high scores.)

### Never trust a pointer from a program

A program passes a pointer and says "please print the string here". The kernel can't just read it — it might be a kernel address (stealing data), or not mapped at all (a kernel page fault means a blue screen). So every pointer is checked first:

```c
int user_ptr_ok(const void *ptr, uint64_t len) {
    uint64_t a = (uint64_t)ptr;
    if (a < USER_BASE || a + len < a || a + len > USER_LIMIT) return 0;   // range, overflow
    for (each page) if (!vmm_translate(p)) return 0;                      // really mapped
    return 1;
}
```

`a + len < a` checks for integer overflow: a program could pass a huge `len` so the addition wraps around and slips past the range check.

### File descriptors

`open` reads the whole file into a kernel buffer and returns a small integer (starting at 3; 0–2 are reserved for keyboard and screen, following Unix tradition). `read` copies from the buffer. In write mode, data accumulates in the buffer and is saved with `fs_write_file` on `close`. When a program ends, the kernel closes any files it left open.

## Loading ELF

Programs use the **ELF** file format (the one Linux uses); only the extension is `.EXE`, as a nod to DOS. An ELF file starts with a header pointing to a **program header table**, where each entry says "Y bytes starting at byte X of the file go at memory address Z":

```c
for (each program header with type == PT_LOAD) {
    check that vaddr lies between 0x400000 and the bottom of the stack
    map every page of [vaddr, vaddr + memsz) (User | Write)
    memcpy(vaddr, file + offset, filesz);
    memset(vaddr + filesz, 0, memsz - filesz);    // .bss: globals start at 0
}
```

Whatever `memsz` has beyond `filesz` is the `.bss`. For example, `LIFE.EXE` has two 80×50 arrays that take memory but no space in the file.

Because MYDOS and the program share one page table (kernel in the upper half, program in the lower half), the kernel can `memcpy` straight to the program's addresses. When the program ends, `free_user_memory()` unmaps every recorded page and returns it to the PMM.

**Arguments** go at the top of the user stack: first the strings, then the `argv` pointer array, and finally rsp is set to `argv - 8`. The minus 8 is the x86-64 calling convention: on entry to a function, `rsp + 8` must be a multiple of 16 (as if it had just been `call`ed and a return address pushed).

## The user library

Programs can't use Linux's libc (its system calls are Linux's). `user/lib/libc.c` is a tiny version:

```c
static inline int64_t syscall3(int64_t n, int64_t a, int64_t b, int64_t c) {
    int64_t ret;
    __asm__ volatile ("int $0x80" : "=a"(ret) : "a"(n), "D"(a), "S"(b), "d"(c) : "memory");
    return ret;
}

void _start(int argc, char **argv) { exit(main(argc, argv)); }
```

Inline asm constraint letters: `a` = rax, `D` = rdi, `S` = rsi, `d` = rdx. `_start` is the real entry point; the kernel puts argc and argv in rdi and rsi, which are exactly a C function's first two parameters.

There's also `printf`, string functions, random numbers, and a "forward-only" `malloc` that carves from a 1 MB static array; `free` does nothing. The kernel reclaims all memory when the program ends, which is plenty for small programs.

`user/user.ld` makes programs start at `0x400000`; `user/Makefile` compiles `programs/hello.c` into `build/HELLO.EXE` (upper case for 8.3), and `make` puts it into `C:\BIN` automatically.

**To write a new program**, just add a `.c` to `user/programs/`, and after `make` it shows up in `C:\BIN`.

## When a program crashes

### CPU exceptions

`panic_exception` checks CS first:

```c
if ((f->cs & 3) == 3 && process_running())
    process_fault(vec, exc_names[vec], err, f);   // print a message, user_leave(-1)
bluescreen();                                      // only the kernel's own faults get the blue screen
```

The four cases in `CRASH`:

| Command | What it does | How the CPU reacts |
| --- | --- | --- |
| `CRASH` | Writes to address 0 | Page Fault: that page isn't mapped |
| `CRASH KERNEL` | Reads `0xFFFFFFFF80000000` | Page Fault: kernel pages lack the User bit |
| `CRASH PORT` | `outb` to the keyboard controller to try to reboot | General Protection: ring 3 can't do I/O |
| `CRASH LOOP` | Infinite loop | No fault, but Ctrl+C ends it |

### Ctrl+C

An infinite loop never raises an exception, so it's up to the keyboard. When the keyboard interrupt sees Ctrl+C while a program is running, it sets `process_break = 1`. But it **can't end the program right inside the keyboard interrupt**: EOI hasn't been sent yet, and if we jump away the PIC waits forever and the keyboard dies.

So the check happens at two safe moments:

1. In `irq_dispatch`, **after EOI has been sent**, if the interrupted code was ring 3 (`f->cs & 3`), end the program — the timer fires every 10 ms, so an infinite loop gets caught within 10 ms at most
2. When a system call finishes, just before returning to ring 3

If Ctrl+C is pressed while a program is waiting in `readline`, `sys_readline` returns immediately and point 2 takes over.

## Testing

```text
C:\>hello one two
Hello from user mode (ring 3)!
argc = 3
  argv[0] = "HELLO.EXE"
  argv[1] = "one"
  argv[2] = "two"
C:\>wc readme.txt
     11 lines      56 words     343 bytes  readme.txt
C:\>upper readme.txt shout.txt
343 bytes written to shout.txt
C:\>guess
C:\>life
```

| Test | Expected |
| --- | --- |
| `CRASH` / `CRASH KERNEL` / `CRASH PORT` | Prints the exception and `Program terminated.`, back to the prompt |
| `CRASH LOOP`, then Ctrl+C | `^C`, back to the prompt |
| Ctrl+C in the middle of `GUESS` | Ends immediately |
| `LIFE` | Full-screen green animation; any key ends it and colors are restored |
| `MEM` after running programs ten times | Used doesn't change (no memory leak) |
| `PANIC` | The kernel's own blue screen (for testing; it halts) |

**Common problems:**

| Symptom | Cause |
| --- | --- |
| #GP as soon as a program starts | The GDT user segments don't have DPL 3, or the selectors lack RPL 3 |
| #GP on the program's first system call | IDT 0x80 doesn't have DPL 3 |
| Page Fault right away, CR2 is a program address | Some intermediate page table level lacks the User bit (`next_level` must add it) |
| Triple fault after a system call returns | TSS `rsp0` not set, or `ltr` never executed |
| Keyboard dead after a program ends | Program ended from inside an interrupt without EOI; or no `sti` after `user_enter` returns |
| `undefined reference to saved_rsp` | The variable was declared `static` |
| The prompt turns green after a program ends | Colors weren't restored when it was force-quit (`run_program` handles this) |

## Exercises

- [ ] Write `ECHOARGS.EXE`, which prints its arguments in reverse
- [ ] Add a `SYS_READDIR` system call and write `LS.EXE` to list a directory
- [ ] Make the prompt remember the last program's exit code and print it with `ECHO %ERRORLEVEL%`
- [ ] Advanced: write a `TYPEWRIT.EXE` text editor (with `gotoxy` and `getkey`; the arrow keys already have codes like `KEY_UP`)
- [ ] Advanced (the AI-era direction): give every program a "permission list" — say `WC.EXE` may read files but not write them — and check it on each system call
