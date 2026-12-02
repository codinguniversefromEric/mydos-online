# MYDOS Tutorial: The Explain Window — Seeing What Each Command Does Inside the OS

[中文](../explain-tutorial.md) | **English**

## Goal and result

The **Explain** window on the web desktop: after every command, it draws MYDOS's layers, lights up the ones this command used in order, labels them with **numbers the kernel actually measured**, and adds an explanation, a source link and "try next" buttons.

```text
C:\> hello one
You (keyboard)          web: keys arrive via the serial port
Command prompt
Program (ring 3)        1 program
System calls int 0x80   5 (file 0, screen 4, keys 0)
File system FAT16       read 64 sectors (32 KB), wrote 0
Memory manager          280 pages in, 274 out, 1 kmalloc
Drivers                 12 timer IRQs
Hardware                120 ms
```

## How it's measured

`src/stats.c` holds a set of counters, `kstats`, that the kernel bumps as things happen:

| Counter | Where it's incremented |
| --- | --- |
| `syscalls`, `sys_file`, `sys_screen`, `sys_key` | On entry to `syscall_dispatch()` |
| `sectors_read`, `sectors_written` | In `ata.c`, after each 512-byte sector |
| `pages_alloc`, `pages_free` | `pmm_alloc()`, `pmm_free()` |
| `kmallocs` | `kmalloc()` |
| `irq_timer`, `irq_kbd` | `irq_dispatch()` |
| `programs`, `faults` | `process_run()`, `process_fault()` |

Before each command the shell calls `stats_begin()` to take a snapshot; afterwards `stats_end()` sends "now − snapshot" to the page with the same kind of OSC sequence the guestbook uses:

```text
ESC ] 7777 ; STAT ; hello one ; sys=5 ; rd=64 ; pg=280 ; … BEL
```

The page's `explain.js` splits it up, decides which layers light up and what the badges say, and looks up the explanation in a "command → explanation" table. Under `make run` in WSL, the terminal simply ignores the sequence.

## What the numbers teach

- **HELLO allocates 280 pages (about 1.1 MB)**: the user library's `malloc` is a 1 MB static array in `.bss`, and every page of it is allocated and zeroed at load time. Nearly all of it is returned when the program ends.
- **DIR reads more sectors than you'd expect**: listing a directory looks up each file again by walking the path from the root. A great exercise: add a sector cache and watch the number drop.
- **LIFE and the games make tens of thousands of system calls**: in a protected system even "draw one cell" goes through the kernel — the price of safety.
- **CRASH's "1 fault caught"**: the CPU exception happened in ring 3, so the kernel ended only that program and the system carried on.

## Exercises

- [ ] Add a counter for calls to `fs_write_file` and show it on the file system layer
- [ ] Add a `STATS` command to the kernel that prints the last command's numbers inside MYDOS (so the local version sees them too)
- [ ] Add a sector cache for `DIR` and compare "sectors read" before and after
- [ ] Advanced: record each system call number too, and draw a bar chart in the Explain window
