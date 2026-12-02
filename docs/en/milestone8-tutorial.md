# MYDOS Tutorial: Milestone 8 — Batch Files, AUTOEXEC.BAT and Command History (v1.0)

[中文](../milestone8-tutorial.md) | **English**

## Goal and result

The last milestone adds the three things that make DOS pleasant to use: **batch files** that store commands in a file and run them, **AUTOEXEC.BAT** that runs at boot, and the arrow keys for recalling earlier commands. When you're done, this is **MYDOS 1.0**.

When it works you will see:

- After boot, AUTOEXEC.BAT prints a welcome message instead of the old `Type HELP…`
- `DEMO` or `DEMO Ada` runs `C:\BIN\DEMO.BAT`, which shows off every batch file feature
- ↑ ↓ browse the last 16 commands, and F3 recalls the previous one (an old DOS habit)
- New commands: `REM` `PAUSE` `GOTO` `IF` `CALL`, and `ECHO` gains `ON` / `OFF`

## Batch files

### How they work

A batch file is just a text file with one command per line. `batch_run()` reads the whole file and hands it to `shell_execute()` line by line — exactly as if you'd typed it on the keyboard. So **every built-in command and every program automatically works in a batch file**.

```text
C:\>type \bin\demo.bat
@ECHO OFF
REM DEMO.BAT - a quick tour of batch file features
ECHO Hello %1! This is %0.
IF "%1"=="" ECHO (Tip: try DEMO yourname)
IF EXIST \README.TXT ECHO README.TXT is on drive C.
IF NOT EXIST \NOPE.TXT ECHO NOPE.TXT does not exist, as expected.
ECHO Running HELLO.EXE from a batch file:
HELLO from batch
IF ERRORLEVEL 1 GOTO failed
ECHO HELLO exited with code 0.
GOTO end
:failed
ECHO Something went wrong.
:end
ECHO Done.
```

`find_program()` from milestone 7 already tries `.EXE` and then `.BAT`, so typing `DEMO` finds `\BIN\DEMO.BAT`.

### How each line is processed

```text
1. Strip \r (DOS text files end lines with \r\n)
2. Blank lines and :labels → skip
3. Leading @ → don't show this line
4. Replace %0–%9 with the arguments and %% with %
5. If ECHO is on and there's no @ → print C:\>command first
6. shell_execute(command)
7. If what just ran was GOTO → jump to the label's line
```

### Feature overview

| Syntax | Effect |
| --- | --- |
| `@command` | Don't show this line |
| `ECHO OFF` / `ECHO ON` | Turn "show each command before running it" off/on |
| `ECHO.` | Print a blank line |
| `REM text` | Comment |
| `PAUSE` | `Press any key to continue . . .` |
| `%0` `%1` … `%9` | Batch file name and arguments |
| `:label` + `GOTO label` | Jump (case-insensitive) |
| `IF [NOT] EXIST file command` | Run only if the file exists |
| `IF [NOT] ERRORLEVEL n command` | Run only if the last program's exit code ≥ n |
| `IF [NOT] string1==string2 command` | Run only if the strings are equal |
| `CALL OTHER.BAT` | Run another batch file |

### How GOTO jumps

`GOTO` is an ordinary built-in command, but it can't move "which line we're on" by itself — that's a local variable inside `batch_run`'s loop. So `GOTO` only stores the label in `goto_label`; after each line, `batch_run` checks it, and if it's set, searches the file from the top for `:label` and moves the read position there.

### IF is recursive

`IF EXIST X ECHO hi` works like this: test the condition, and if it holds, **hand the rest of the string, `ECHO hi`, back to `shell_execute`**. So anything can follow an IF, including another IF or a GOTO.

`IF "%1"==""` is a classic DOS trick: with no argument, `%1` becomes an empty string and the test becomes `""==""`. The quotes keep the empty string from removing a word and breaking the syntax.

### ERRORLEVEL

The value returned from a program's `main` (or passed to `exit(n)`) is its exit code, which the prompt stores in `shell_errorlevel`. Programs that are force-quit get negative codes (crash -1, Ctrl+C -2). `IF ERRORLEVEL 1` means "≥ 1" — that's the DOS rule — so test from the largest value down.

### Nesting and stopping

Batch files can call batch files, up to 4 levels deep (`MAX_DEPTH`); deeper calls are refused so infinite recursion can't eat all memory. One difference from real DOS: in DOS, typing another batch file's name **doesn't come back** — you need `CALL` for that — whereas MYDOS always comes back, and `CALL` is kept only for compatibility.

Pressing Ctrl+C partway through is checked before each line and asks `Terminate batch job (Y/N)?`, just like DOS.

## AUTOEXEC.BAT

`shell_run()` starts by checking for `\AUTOEXEC.BAT` and runs it if present:

```c
if (!fs_stat("\\AUTOEXEC.BAT", &info)) batch_run("\\AUTOEXEC.BAT", "");
else kprintf("Type HELP for a list of commands.\n\n");
```

Its contents are in the project's `disk/AUTOEXEC.BAT`, with `\r\n` line endings like a real DOS text file. To change the boot message, edit that file and `make`, or rewrite it inside MYDOS with `COPY CON \AUTOEXEC.BAT`.

## Command history

### Arrow keys

Arrow keys are **extended keys**: the keyboard sends `0xE0` first, then an ordinary scancode. Milestone 3 only recognized right Ctrl; now it knows four more:

| Scancode | Key | Value put in the buffer |
| --- | --- | --- |
| `E0 48` | ↑ | `KEY_UP` (0x80) |
| `E0 50` | ↓ | `KEY_DOWN` (0x81) |
| `E0 4B` | ← | `KEY_LEFT` (0x82) |
| `E0 4D` | → | `KEY_RIGHT` (0x83) |
| `3D` | F3 | `KEY_F3` (0x84) |

Special keys use values from 0x80 up, because ASCII stops at 0x7F, so there's no collision. That's also why `keyboard_getc()` changed from returning `char` to `int`: `char` is signed on x86, and 0x80 would become -128.

### A ring array

```c
#define HISTORY 16
static char history[HISTORY][LINE_MAX + 1];
static int  hist_count;      // how many were ever stored; may exceed 16
```

Entry n lives in `history[n % 16]`, so beyond 16 entries the oldest are overwritten automatically. `browse` tracks which entry you're looking at: ↑ subtracts one, ↓ adds one, and `hist_count` means "a fresh (blank) line".

When an entry is recalled, `replace_line()` sends a run of `\b` to erase the current line, then prints the history entry. Blank lines and repeats of the previous command aren't stored, like most shells.

## Testing from a clean state

The 1.0 Makefile downloads Limine and limine-protocol automatically on the first build, so you can simulate "someone getting this project for the first time":

```bash
git clone your-repo mydos-test && cd mydos-test
make            # downloads Limine, builds the kernel and programs, makes the ISO and disk.img
make run
```

I built it from scratch this way with zero warnings, then ran the whole flow:

| Test | Expected |
| --- | --- |
| Boot | Nine `[ ok ]` lines, then AUTOEXEC.BAT's welcome message |
| `DEMO` | The "try DEMO yourname" tip, HELLO runs, ends with `Done.` |
| `DEMO Ada` | `Hello Ada! This is DEMO.BAT.`, without the tip |
| `ECHO` | `ECHO is on` |
| A few commands, then ↑ ↑ Enter | Runs the second-to-last command |
| F3 | Recalls the previous command |
| Your own batch file with PAUSE | Stops and waits for a key |
| Ctrl+C while a batch file runs | `Terminate batch job (Y/N)?` |
| Close QEMU when done, `fsck.fat -n disk.img` | No errors |

**Common problems:**

| Symptom | Cause |
| --- | --- |
| The last character of every batch line looks odd | `\r` wasn't stripped |
| `Label not found` | Label mistyped, or something other than spaces after `:label` |
| `IF "%1"==""` says Syntax error | No spaces allowed around `==` |
| ↑ prints a strange character | Extended keys not handled, so `0x48` was read as `8` |
| AUTOEXEC.BAT doesn't run at boot | Not in the root directory, or the name isn't upper-case 8.3 |

## MYDOS 1.0 at a glance

```text
                  ┌───────────────────────────────────────┐
  ring 3          │  HELLO  GUESS  WC  UPPER  LIFE  CRASH │  user/programs + user/lib
                  └──────────────────┬────────────────────┘
                                     │ int 0x80
  ─────────────────────────────────────────────────────────────────────
                  ┌──────────────────┴────────────────────┐
  prompt          │ shell.c  cmd_fs.c  batch.c             │
                  ├────────────────────────────────────────┤
  services        │ process.c syscall.c  fat.c  kprintf.c  │
                  ├────────────────────────────────────────┤
  memory          │ pmm.c  vmm.c  heap.c                   │
                  ├────────────────────────────────────────┤
  interrupts      │ gdt.c  idt.c  panic.c  irq.c  pic.c    │
                  │ apic.c                                 │
                  ├────────────────────────────────────────┤
  drivers         │ term.c  serial.c  keyboard.c  timer.c  │
  ring 0          │ rtc.c  ata.c                           │
                  └────────────────────────────────────────┘
                              Limine → kmain (main.c)
```

| Milestone | Version | Contents |
| --- | --- | --- |
| 1 | v0.1 | Limine boot, framebuffer, font, COM1 |
| 2 | v0.2 | Terminal, scrolling, kprintf |
| 3 | v0.3 | GDT, IDT, exceptions, PIC, keyboard, prompt |
| 4 | v0.4 | Physical memory, paging, kmalloc, LAPIC |
| 5 | v0.5 | PIT timer, RTC, status-bar clock |
| 6 | v0.6 | ATA disk, FAT16 read/write, file commands |
| 7 | v0.7 | Ring 3, system calls, ELF loading, sample programs |
| 8 | v1.0 | Batch files, AUTOEXEC.BAT, command history |

## Where to go next

MYDOS 1.0 is a complete single-tasking DOS. Directions from here, roughly by difficulty:

**Make it more like DOS**
- [ ] `SET` and environment variables, with a configurable `PATH`
- [ ] `MORE`, `FIND`, `SORT`, plus pipes `|` and redirection `>`
- [ ] A full-screen text editor, `EDIT.EXE`

**Make it run on real hardware**
- [ ] Faster scrolling with a shadow buffer (reading the framebuffer is slow on real machines)
- [ ] AHCI support (the SATA interface of modern PCs; ATA PIO doesn't exist on many new motherboards)
- [ ] USB keyboards (many laptops have no PS/2 emulation)

**The "AI era" direction you wanted from the start** — MYDOS already has the foundation: programs run in ring 3 and every action goes through a system call, where the kernel can check, log and refuse.
- [ ] A system call log: what every program did goes into `\LOG\`, readable by people and AI alike
- [ ] Permission lists: a program declares what it needs (read only one folder, no deleting) and the kernel enforces it
- [ ] Reversible changes: `fs_write_file` saves the old version before overwriting, plus an `UNDO` command
- [ ] Readable system state: `SYSINFO` outputs structured JSON so an AI can understand the system directly

**The next step up for the OS**
- [ ] Multitasking: switch to another program on the timer interrupt (needs a page table and register set per program)
- [ ] Traditional Chinese: a 16×16 bitmap font and Big5 or UTF-8 support
