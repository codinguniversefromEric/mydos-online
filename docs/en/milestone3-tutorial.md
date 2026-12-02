# MYDOS Tutorial: Milestone 3 — Interrupts, Keyboard and Command Prompt

[中文](../milestone3-tutorial.md) | **English**

> **Updates for MYDOS 1.0**
>
> - This tutorial was written against Limine v9. With Limine v11 (base revision 6) the keyboard goes silent, because Limine v11 masks LINT0 on the Local APIC. The fix is in the last section of [milestone 4](milestone4-tutorial.md) (`apic.c`), and `keyboard_init` now does a full 8042 initialization.
> - The built-in `CRASH` was renamed `PANIC`, leaving the name `CRASH` to milestone 7's `CRASH.EXE`.
> - `keyboard_getc()` now returns `int`, so it can represent special keys such as the arrows (milestone 8).
> - The "Merging into your project" section below is for merging into an older project step by step; you don't need it if you use the 1.0 repo directly.

## Goal and result

Milestone 3 lets MYDOS "listen" to the user for the first time: a key press triggers an interrupt, the kernel turns it into a character and hands it to a DOS-style command prompt. When you're done the version is v0.3.

When it works you will see:

- Boot messages ticked off one by one: GDT, IDT, PIC, keyboard
- You can type after `C:\>`; Backspace, Shift, Caps Lock and Ctrl+C all work
- Commands (case-insensitive): `HELP`, `VER`, `CLS`, `ECHO`, `CRASH`, `REBOOT`
- A mistyped command answers `Bad command or file name`
- `CRASH` shows a white-on-blue `*** MYDOS STOP ***` with the exception name and registers

Milestone 3 has five steps. 3a (our own GDT) was finished last time; this tutorial covers 3b–3e.

## Merging into your project

### New files

Put these 12 files in `src/`. The Makefile uses `$(wildcard src/*.c)`, so they compile without touching any rules.

| File | Responsibility | Step |
| --- | --- | --- |
| `panic.c` / `.h` | Blue crash screen, `struct int_frame` | 3b |
| `idt.c` / `.h` | 256-entry interrupt table, handlers for the 32 CPU exceptions | 3b |
| `pic.c` / `.h` | 8259 PIC remapping, masking, EOI | 3c |
| `irq.c` / `.h` | Entry points and dispatch table for IRQ 0–15 | 3c |
| `keyboard.c` / `.h` | PS/2 scancodes to characters, ring buffer | 3d |
| `shell.c` / `.h` | Reading a line, splitting the command, the command table | 3e |

### Existing files to change (4 places)

**1. `term.h` / `term.c`: add `term_clear()`** (if you don't have it yet). `CLS` and the crash screen both need it:

```c
// term.h
void term_clear(void);

// term.c: clear only the text area; leave the status bar alone
void term_clear(void) {
    fill_rect(0, top_px, fb_w, fb_h - top_px, bg);
    cx = cy = 0;
}
```

Use the variable names from your own `term.c` (`fb_h` may be called something else).

**2. `kprintf.h`: make `kvprintf` public.** Milestone 2's `kprintf` hands its work to `kvprintf`, and now `panic()` needs it too:

```c
#include <stdarg.h>
void kvprintf(const char *fmt, va_list ap);
```

If it's `static` in `kprintf.c`, remove the `static`.

**3. `Makefile`: add `-mgeneral-regs-only` to CFLAGS.** It means "the whole kernel uses only general-purpose registers", which guarantees interrupt handlers never touch floating-point/SSE registers (the CPU doesn't save those for you on an interrupt). It compiles without it with the current flags, but it's the safer choice. Also make sure `run` has `-no-reboot`.

**4. `main.c`: replace the second half of `kmain`.** Remove milestone 2's 60-line scrolling test and use:

```c
#include "idt.h"
#include "irq.h"
#include "keyboard.h"
#include "shell.h"

    // …after term_init, term_status("MYDOS v0.3"), term_set_color:
    gdt_init();
    kprintf("[ ok ] GDT loaded\n");
    idt_init();
    kprintf("[ ok ] IDT loaded, CPU exceptions handled\n");
    irq_init();
    kprintf("[ ok ] PIC remapped to vectors 32-47\n");
    keyboard_init();
    irq_enable();                       // interrupts only arrive from here on
    kprintf("[ ok ] PS/2 keyboard on IRQ1\n\n");

    shell_run();                        // never returns
```

**Order matters**: the IDT must be loaded and the PIC remapped before interrupts are enabled. Get it backwards and the first interrupt jumps to a handler that doesn't exist, and the CPU reboots on the spot.

The archive's `reference/main.c` is the complete version I tested with, for comparison.

## 3b: IDT and exception handling

### What an interrupt is

Two kinds of events make the CPU "drop what it's doing and handle something else":

| Kind | Source | Examples | Vector numbers |
| --- | --- | --- | --- |
| Exception | The CPU itself | Divide by zero, reading memory that doesn't exist | 0–31 (fixed) |
| Hardware interrupt | External devices through the PIC | Key press, timer | We set them to 32–47 |

How does the CPU know where to jump? It looks up the **IDT (Interrupt Descriptor Table)**: a 256-entry table whose entry N says "here is the handler for vector N". The `lidt` instruction tells the CPU where the table is.

Before 3b there was no IDT, so any exception became a triple fault and QEMU simply rebooted, with no clue what happened — that's how the `const` GDT bug in 3a showed up. Now it becomes a readable crash screen.

### What one IDT entry looks like

```c
struct __attribute__((packed)) idt_entry {
    uint16_t offset_lo;    // handler address bits 0–15
    uint16_t selector;     // 0x08: which segment CS uses after the jump (3a's kernel code)
    uint8_t  ist;          // 0: keep using the current stack
    uint8_t  type_attr;    // 0x8E
    uint16_t offset_mid;   // bits 16–31
    uint32_t offset_hi;    // bits 32–63
    uint32_t zero;
};
```

The address is split into three pieces for historical reasons: the 16-bit era only had `offset_lo`, 32-bit added `mid`, and 64-bit added `hi`.

`0x8E` broken down: `1` (present) `00` (ring 0) `0` `1110` (64-bit interrupt gate). An "interrupt gate" means the CPU automatically disables interrupts on entry, so another interrupt can't cut in halfway through.

**Don't make the IDT array `const` either**, for the same reason as 3a's GDT: even though `lidt` doesn't write it, keeping it out of read-only memory is the safer habit, and we may want to change the table at runtime later.

### Interrupt handlers without assembly

Ordinary functions end with `ret`; an interrupt handler must end with `iretq` and save every register itself. The traditional way is a `.S` assembly file. GCC offers another way:

```c
__attribute__((interrupt))
static void exc0(struct int_frame *f) { … }
```

With the `interrupt` attribute, GCC automatically saves the registers it uses, ends with `iretq`, and hands you what the CPU pushed on the stack through the `f` pointer.

`struct int_frame` is the five values the CPU pushes automatically on an interrupt:

```c
struct int_frame { uint64_t rip, cs, rflags, rsp, ss; };
```

`rip` is the most useful: it's **the address of the instruction that went wrong**, and `addr2line` maps it straight back to the source:

```bash
addr2line -f -e build/kernel.elf 0xffffffff800028cc
# cmd_crash
# src/shell.c:56
```

### With and without an error code

For vectors 8, 10–14, 17, 21, 29 and 30, the CPU pushes an extra error code, so the handler must take an extra parameter. Otherwise the stack is off by one slot and every RIP you read is wrong. So two macros generate the 32 functions:

```c
#define EXC(n)     … exc##n(struct int_frame *f)                    { panic_exception(n, 0, 0, f); }
#define EXC_ERR(n) … exc##n(struct int_frame *f, unsigned long err) { panic_exception(n, err, 1, f); }

EXC(0) EXC(1) … EXC_ERR(8) … EXC_ERR(14) …
```

`##` is the preprocessor's "paste": with `n = 14`, `exc##n` becomes `exc14`. Each vector needs its own function because the CPU never tells you "this is number N" — the only way to tell is which function it jumped into.

### The crash screen

`panic_exception` first runs `cli` to disable interrupts, clears the screen to white on blue, prints the exception name and registers, and finally stops forever with `cli; hlt`. A page fault (14) also prints **CR2**, the register where the CPU puts the address it tried and failed to access.

There's also a general-purpose `panic("…%d…", x)`, which anything can call later when something "impossible" happens.

## 3c: Remapping the PIC

### Why move them

Devices such as the keyboard and timer aren't wired straight to the CPU. They go through two chained **8259 PICs**: the master handles IRQ 0–7, the slave handles 8–15, and the slave is connected to the master's IRQ2.

The problem is that at power-on the PIC sends IRQ 0–7 to vectors 8–15, **right on top of the CPU exceptions**. The keyboard, IRQ1, would become vector 9; the timer, IRQ0, would become vector 8 — a double fault. So the first job is moving them to 32–47.

### The initialization sequence

The PIC is configured with four "initialization command words" (ICWs) in a fixed order:

| Step | Written to | Master | Slave | Meaning |
| --- | --- | --- | --- | --- |
| ICW1 | command port | `0x11` | `0x11` | Start initialization; ICW4 will follow |
| ICW2 | data port | `32` | `40` | First vector number |
| ICW3 | data port | `0x04` | `0x02` | Master: slave is on IRQ2 (bit 2); slave: my ID is 2 |
| ICW4 | data port | `0x01` | `0x01` | 8086 mode |

After each write, call `io_wait()` (a write to the unused port `0x80`) to give old chips a moment to react.

Finally write `0xFF` to both to **mask every IRQ**; whoever needs one unmasks it with `pic_unmask()`. For now only IRQ1 is open. The timer stays off, or 18 unhandled interrupts a second would show up.

### EOI: report when you're done

After the PIC sends an interrupt, it waits for the CPU to report "done" (End Of Interrupt) before sending another of the same priority. Forgetting EOI has a classic symptom: **only the first key press works**. Interrupts from the slave must notify both chips.

`irq.c` handles this in one place: all 16 entry functions call `irq_dispatch(n)`, which calls the driver's registered function and then sends EOI. A driver only needs:

```c
irq_install(1, keyboard_irq);   // register + unmask IRQ1
```

**Spurious interrupts**: IRQ7 and IRQ15 occasionally fire from electrical noise when no device asked. `pic_is_spurious()` checks the PIC's ISR register; spurious ones get no EOI (a spurious one from the slave only notifies the master).

## 3d: PS/2 keyboard

### Scancodes

On every key press the keyboard controller puts a **scancode** at port `0x60` and raises IRQ1. A scancode identifies the physical key, not an ASCII character:

| Action | Scancode |
| --- | --- |
| Press A | `0x1E` |
| Release A | `0x9E` (= `0x1E \| 0x80`) |
| Press left Shift | `0x2A` |
| Press right Ctrl | `0xE0` then `0x1D` |

Rules: **if bit 7 is 1, the key was released**; `0xE0` is the extended-key prefix, meaning the next byte is read differently.

Two 58-entry tables, `keymap[]` and `keymap_shift[]`, indexed by scancode, do the translation. Four pieces of state are remembered: `shift`, `ctrl`, `caps` and `extended`.

```c
uint8_t sc = inb(0x60);          // must read it, or the controller won't send the next one
if (sc == 0xE0) { extended = 1; return; }
int released = sc & 0x80;
uint8_t key  = sc & 0x7F;
```

Tricks:

- **Caps Lock only affects letters**, so `c ^= 0x20` flips the case (ASCII upper and lower case differ exactly in bit 5). Shift + Caps Lock types lower case, just like a real keyboard.
- **Ctrl + letter** becomes control code 1–26: Ctrl+C is 3, and later Ctrl+L is 12.

### The ring buffer

An interrupt handler must be as quick as possible; it can't wait for the user to finish a whole line. So the interrupt only drops characters into a 128-slot ring buffer, and `keyboard_getc()` takes them out at its own pace:

```text
          tail            head
           ▼               ▼
 [ . . . . h e l l o . . . . ]
           └─ not read yet ─┘
```

`head` is the next write position, `tail` the next read position, and `head == tail` means empty. Both wrap around with `% BUF_SIZE`. When full, new characters are dropped rather than overwriting old ones. The variables are `volatile` because the interrupt changes them, so the compiler mustn't assume their values stay put.

### Let the CPU rest while waiting

```c
char keyboard_getc(void) {
    for (;;) {
        irq_disable();
        if (head != tail) { …take one character…; irq_enable(); return c; }
        __asm__ volatile ("sti; hlt");
    }
}
```

`hlt` sleeps the CPU until the next interrupt, and QEMU's CPU usage drops from 100% to nearly 0.

There's a classic race here. If you write "enable interrupts → check the buffer → hlt", a key press landing after the check but before `hlt` puts the CPU to sleep and misses the character until the next key press. The fix uses an x86 quirk: **`sti` only takes effect after the next instruction completes**, so no interrupt can slip in between `sti` and `hlt` — it always arrives after `hlt` has gone to sleep, and wakes it.

## 3e: The command prompt

`shell_run()` is an endless loop: print `C:\>`, read a line, run it.

**Reading a line**: ordinary characters are stored and echoed; Backspace does nothing at the start of the line, otherwise `len--` and sends `\b` (milestone 2's `term_putc` steps back and paints a space over the character); Ctrl+C prints `^C` and abandons the line; Enter finishes it.

**Splitting the command**: skip leading spaces, replace the first space with `\0`; the first half is the command name, the rest is the arguments:

```text
"  echo  hi there"  →  name = "echo"   args = "hi there"
```

**The command table**: a new command is one more line in the array, with no change to the matching logic:

```c
static const struct command commands[] = {
    { "HELP", "List commands",      cmd_help },
    { "VER",  "Show MYDOS version", cmd_ver  },
    …
};
```

Matching uses our own `streq_nocase()`, so `ver`, `VER` and `Ver` all work, just like DOS.

**Two test commands**:

- `CRASH`: divides by zero on purpose to raise exception 0 and test 3b's crash screen. Note that **both the dividend and the divisor must be `volatile`**. GCC is clever: `1 / x` gets rewritten as a comparison, "1 if x is 1, else 0", the divide instruction never runs, and the screen just prints `0`.
- `REBOOT`: sends `0xFE` to the keyboard controller (port `0x64`). It's an odd trick left over from the PC/AT: the keyboard controller has a wire to the CPU's reset pin.

## Building and testing

```bash
cd ~/mydos
make clean && make run
```

| Test | Expected | What it verifies |
| --- | --- | --- |
| Boot | Four `[ ok ]` lines, then `C:\>` | Initialization order |
| Type `help` | Lists six commands | Keyboard, echo, command table |
| Type `VeR` | `MYDOS Version 0.3` | Case-insensitive matching |
| Type `dirx`, one Backspace, Enter | `Bad command or file name`, screen shows `dir` | `\b` handling |
| `echo` + Shift to type `Hello!` | Printed as typed | Shift table |
| Caps Lock on, type `abc` | `ABC` | Caps Lock |
| Ctrl+C halfway through a line | `^C`, newline, new prompt | Control codes |
| `cls` | Screen cleared, status bar still there | `term_clear` |
| `crash` | Blue screen, `CPU exception 0: Divide Error` | IDT, exception handling |
| Mash keys after the crash | Nothing happens | `cli` |

**Common problems:**

| Symptom | Cause | Fix |
| --- | --- | --- |
| Reboots as soon as interrupts are enabled | IDT not loaded, or PIC not remapped | Check the order in `kmain`; make sure of `-no-reboot` |
| `Double Fault` on the first key press | PIC still on the default vectors 8–15 | Make sure `irq_init()` comes before `irq_enable()` |
| Only the first key works | No EOI, or port `0x60` not read | Check `irq_dispatch` and `keyboard_irq` |
| Keys do nothing at all | IRQ1 still masked, or no `sti` | `irq_install(1, …)`, `irq_enable()` |
| Every letter is wrong | The scancode table has a slot too many or too few | Compare: `0x10` is `q`, `0x1E` is `a`, `0x2C` is `z` |
| Every character appears twice | Releases treated as presses | Check the `released` test |
| RIP on the crash screen looks odd | An exception with an error code used `EXC` instead of `EXC_ERR` | Compare against vectors 8, 10–14, 17, 21, 29, 30 |
| `undefined reference to term_clear` / `kvprintf` | Old files not updated yet | See "Existing files to change" |
| `crash` just prints `0` | The compiler optimized the division away | Make the dividend `volatile` too |

Once everything checks out, commit:

```bash
git add -A && git commit -m "Milestone 3: IDT, PIC, keyboard, shell (v0.3)"
git push
```

## Exercises and next steps

From easy to hard:

- [ ] Add a `COLOR` command: `COLOR 1F` switches to white on blue (DOS color codes)
- [ ] Make `HELP` use `%-8s`: first add the `-` left-alignment flag to `kprintf`
- [ ] Next to `CRASH`, add a `PF` command that reads address `0x1234` to cause a page fault, and check that CR2 is shown correctly
- [ ] Support the arrow keys: `0xE0 0x48` is Up; build a "previous command" history
- [ ] Advanced: enable IRQ0 (the timer, about 18.2 Hz) and show seconds since boot on the right of the status bar

**Next: milestone 4, memory management** — read the memory map Limine provides, build a physical page frame allocator, then paging and `kmalloc`. With that, the prompt can keep a history and, later, load programs.
