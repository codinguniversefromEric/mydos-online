<p align="center"><img src="web/og-image.png" alt="MYDOS 1.0" width="720"></p>

# MYDOS

[中文](README.md) | **English**

**MYDOS 1.0** — a DOS-style operating system written from scratch in C, designed for humans and AI together.

**▶ [Boot it in your browser](https://codinguniversefromeric.github.io/mydos-online/)**

```text
MYDOS v1.0                                         2026-11-26 14:05:03
[ ok ] GDT loaded
[ ok ] IDT loaded, CPU exceptions handled
[ ok ] Memory: 254 MB free
[ ok ] System calls on int 0x80
[ ok ] PIC remapped to vectors 32-47
[ ok ] PIT timer at 100 Hz, RTC clock
[ ok ] PS/2 keyboard on IRQ1
[ ok ] Disk: QEMU HARDDISK, 32 MB
[ ok ] Drive C: FAT16 "MYDOS" mounted

  Welcome to MYDOS 1.0 - for humans and AI together.

C:\>_
```

## Features

- x86-64 long mode, booted by Limine (BIOS and UEFI)
- Framebuffer text terminal with scrolling and a status-bar clock
- Interrupt and exception handling, with a blue screen when the kernel crashes
- Physical memory allocator, paging, `kmalloc`
- PS/2 keyboard (Shift, Caps Lock, Ctrl, arrow keys)
- PIT timer, RTC clock
- ATA disk driver, FAT16 read and write
- DOS-style prompt: `DIR CD MD RD TYPE COPY DEL REN VOL`, wildcards, `COPY CON`
- Programs run in ring 3 with memory protection; a crashing program does not take the system down, and Ctrl+C stops it
- System calls, an ELF loader, a tiny C library
- Batch files (parameters, `IF`, `GOTO`), `AUTOEXEC.BAT`, command history
- Games, an online guestbook and online high scores on the web version

## Build and run

On Ubuntu, or WSL2 on Windows:

```bash
sudo apt install build-essential xorriso qemu-system-x86 dosfstools mtools git
make run
```

The first `make` downloads Limine (v11 binaries) and limine-protocol automatically.

| Command | What it does |
| --- | --- |
| `make` | Builds the kernel and programs into `mydos.iso` (boot CD) and `disk.img` (drive C:) |
| `make run` | Boots in QEMU; serial output is mirrored in your terminal |
| `make clean` | Removes everything that was built |

Everything in `disk/` is copied to drive C:, and `user/programs/*.c` become `C:\BIN\*.EXE`. Note: `disk.img` is rebuilt whenever `disk/` or a program changes, so files you created inside MYDOS disappear.

## Run it in a browser (GitHub Pages)

MYDOS also boots on a web page: [QEMU Wasm](https://github.com/ktock/qemu-wasm) emulates a real x86-64 PC in the browser, and its serial port is wired to a terminal on the page.

```bash
make serve-web                          # local preview: http://localhost:8000
./tools/publish-github-pages.sh         # create a public repo, enable Pages, deploy
```

After that, every push to `main` rebuilds and redeploys through `.github/workflows/pages.yml`. See the [web tutorial](docs/en/web-tutorial.md).

The page is in Chinese or English depending on your browser language; the **EN / 中** button on the taskbar switches.

### App Studio 2010

The site's [App Studio](https://codinguniversefromeric.github.io/mydos-online/studio/) is a retro phone-app IDE: write JavaScript, press Run, and it runs in a Glossy- or Holo-style phone emulator, with 8-bit versions of public-domain classics. See the [tutorial](docs/en/studio-tutorial.md).

### Online guestbook and high scores

Visitors to the web version can type `SIGN` in MYDOS to leave a message, and everyone can read it with `GUESTBOOK` or the Guestbook window on the desktop. Finished games of SNAKE, BLOCKS, 2048, CODEWORD and DEFRAG can go on a shared high-score board. Both need a free Supabase database; see the [guestbook setup](docs/en/guestbook-setup.md). Without it everything still works, but messages stay in your own tab.

## Try it

```text
HELP                    list all commands
DIR \BIN                see which programs exist
DEMO Ada                batch file demo
GAMES                   list all games
SNAKE                   snake
BLOCKS                  falling blocks (amber CRT style)
MINES                   minesweeper (MINES 2 is the 16x16 board)
2048                    slide and merge numbers
CODEWORD                crack a 6-letter computer word from HIT/NEAR clues
DEFRAG                  a MYDOS original: the disk defragmenting puzzle
SCORES                  online high scores (web version)
EDIT \BASIC\HELLO.BAS   full-screen editor (F2 saves)
BASIC \BASIC\GUESS      run a BASIC program; plain BASIC starts interactive mode
GUESS                   guess the number
LIFE                    Game of Life animation, any key stops it
CRASH                   a program that corrupts memory on purpose, to see the system protect itself
COPY CON NOTE.TXT       type a file, end with Ctrl+Z then Enter
SIGN                    sign the guestbook (every web visitor can read it)
```

## Project layout

```text
src/                kernel
  main.c            boot sequence
  term.c serial.c   screen, serial port
  kprintf.c         formatted output
  gdt.c idt.c       segment table, interrupt table, TSS
  panic.c           exception handling, blue crash screen
  pic.c apic.c irq.c  interrupt controllers
  keyboard.c timer.c rtc.c ata.c  drivers
  pmm.c vmm.c heap.c  memory management
  fat.c             FAT16 file system (interface: fs.h)
  process.c syscall.c  user programs, system calls
  shell.c cmd_fs.c batch.c  command prompt
user/               user programs
  lib/              tiny C library
  programs/         EDIT, BASIC, games SNAKE BLOCKS MINES 2048 CODEWORD DEFRAG, plus HELLO GUESS WC UPPER LIFE CRASH
disk/               initial contents of drive C: (AUTOEXEC.BAT, README.TXT…)
web/                web version (index.html, QEMU Wasm loader)
tools/              scripts to fetch QEMU Wasm and publish to GitHub Pages
docs/               a tutorial for every milestone (Chinese); docs/en/ has the English versions
```

## Tutorials

| Milestone | Version | Topics |
| --- | --- | --- |
| [1](docs/en/milestone1-tutorial.md) | v0.1 | Toolchain, booting with Limine, drawing text on the framebuffer, COM1 |
| [2](docs/en/milestone2-tutorial.md) | v0.2 | Text terminal, scrolling, kprintf, a self-maintaining Makefile |
| [3](docs/en/milestone3-tutorial.md) | v0.3 | GDT, IDT, exceptions, PIC, keyboard, command prompt |
| [4](docs/en/milestone4-tutorial.md) | v0.4 | Physical memory, paging, kmalloc, LAPIC |
| [5](docs/en/milestone5-tutorial.md) | v0.5 | PIT timer, RTC, status-bar clock |
| [6](docs/en/milestone6-tutorial.md) | v0.6 | ATA disk, FAT16, file commands |
| [7](docs/en/milestone7-tutorial.md) | v0.7 | Ring 3, system calls, ELF, sample programs |
| [8](docs/en/milestone8-tutorial.md) | v1.0 | Batch files, AUTOEXEC.BAT, command history |
| [Web](docs/en/web-tutorial.md) | v1.0 | Serial keyboard, ANSI escapes, QEMU Wasm, GitHub Pages |
| [Games](docs/en/games-tutorial.md) | v1.0 | Game loops, non-blocking input, redrawing only what changed, piece bitmasks, flood fill |
| [Guestbook](docs/en/guestbook-setup.md) | v1.0 | OSC escape sequences, patching a disk image in place, Supabase and Row Level Security |
| [Real PC or VirtualBox](docs/en/real-hardware.md) | v1.0 | Why it is a real OS, VirtualBox steps, the limits of real hardware |
| [EDIT and BASIC](docs/en/basic-tutorial.md) | v1.0 | A full-screen editor, an interpreter, recursive descent, drive C: saved in the browser (IndexedDB + FAT16 in JS) |
| [Explain window](docs/en/explain-tutorial.md) | v1.0 | Kernel counters, which layers each command touches, learning the OS from real numbers |
| [App Studio 2010](docs/en/studio-tutorial.md) | v1.0 | Sandboxed iframes, postMessage, Web Audio chiptunes, a 2010s phone UI |
| [High scores](docs/en/highscores-tutorial.md) | v1.0 | A new system call, filtering user input in the kernel, database checks, being honest about cheating |

Every milestone is one git commit; `git log` and `git show` show what each step changed.

## License

MYDOS is released under the [MIT license](LICENSE). Third-party components such as the Limine bootloader (BSD-2), QEMU on the web version (GPL-2.0) and xterm.js keep their own licenses; full texts and source links are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
