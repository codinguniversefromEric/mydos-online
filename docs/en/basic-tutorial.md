# MYDOS Tutorial: EDIT, BASIC and a Drive C: That Remembers

[中文](../basic-tutorial.md) | **English**

> **In one sentence:** old computers let you write programs right after switching them on. Now MYDOS does too: write with `EDIT`, run with `BASIC`, and your files stay in your browser.

## Goal and result

```text
C:\>EDIT \BASIC\MINE.BAS          ← full-screen editor, F2 saves, Esc exits
C:\>BASIC \BASIC\MINE              ← run your program
C:\>BASIC                          ← interactive: type lines, RUN, LIST, SAVE, BYE
```

Drive C: comes with four samples: `HELLO.BAS` (asks your name, changes colors), `GUESS.BAS` (guess the number), `STARS.BAS` (a sky full of stars) and `BOUNCE.BAS` (a ball you steer with the arrow keys).

## 1. EDIT: editing a draft in memory

> **In one sentence:** while you type you're changing a draft in memory; F2 is what actually writes it to the disk.

`EDIT` is a ring 3 program (`user/programs/edit.c`):

1. It reads the whole file into memory with the `open`/`read` system calls, one string per line.
2. Each key press redraws only **that line** with `gotoxy` + `print`; the whole page is redrawn only when scrolling. On the web version every character travels over the serial port, so "draw only what changed" matters.
3. F2 (or Ctrl+S) saves with `open`/`write`/`close`; the kernel writes to FAT16 at the moment of `close`.

To make the editor usable, the keyboard driver learned a few more keys: Home, End, Delete, PgUp, PgDn and F2. A real keyboard sends scancodes like `E0 47`, while the web terminal sends sequences like `ESC [ 3 ~`; both become the same codes (`KEY_HOME`…), so programs don't care where a key came from.

## 2. BASIC: an interpreter that works line by line

> **In one sentence:** BASIC reads each line you wrote and turns it into actions on the spot. Your program runs inside BASIC, and BASIC runs inside MYDOS.

```basic
10 INPUT "What is your name"; N$
20 FOR I = 1 TO 3
30 PRINT "Hello, "; N$
40 NEXT I
```

### How the interpreter works

**It doesn't translate the whole program first; it reads and acts as it goes** (like 1980s BASICs):

- The program is stored as "line number + text", sorted by number. `GOTO 40` binary-searches for line 40 and carries on reading from there.
- Expressions are evaluated by **recursive descent** in order of precedence: `OR` → `AND` → `NOT` → comparisons → `+ -` → `* / MOD` → unary minus → `^` → numbers, strings, variables, functions. Each level handles only its own operators and hands finer parts to the next level.
- `FOR` records "which variable, up to what, by how much, and where to resume" on a stack; `NEXT` checks the stack to decide whether to jump back. `GOSUB`/`RETURN` use the same stack idea.
- True is `-1` and false is `0`, the traditional BASIC rule, so `NOT 0` is `-1`.

**Why integers only?** User programs are compiled with `-mgeneral-regs-only`, which keeps them off the floating-point registers (the kernel doesn't save those on a switch). So `7 / 2` is `3`, just like the earliest Tiny BASICs.

**Where do strings live?** A program's little `malloc` only ever moves forward and never reclaims, so BASIC manages its own memory: each string variable gets 256 bytes up front, and temporary strings during evaluation take turns in a fixed set of buffers, so long loops never run out of memory.

### Quick reference

| Category | Usage |
| --- | --- |
| Input/output | `PRINT a; b, c` (`;` joins, `,` aligns to the next column), `? x`, `INPUT "prompt"; A$` |
| Variables | `X = 5`, `N$ = "hi"`, `DIM A(100)`, `A$(3) = "x"` |
| Flow | `IF X > 3 THEN … ELSE …`, `GOTO 100`, `GOSUB 200` / `RETURN`, `FOR I = 1 TO 10 STEP 2` / `NEXT`, `END` |
| Data | `DATA 1, "two"`, `READ A, B$`, `RESTORE` |
| Screen | `CLS`, `COLOR fg, bg` (DOS 0–15), `LOCATE row, col` |
| Time | `SLEEP seconds`, `WAIT ms`, `TIMER`, `TICKS` |
| Functions | `RND(n)` (1 to n), `ABS` `SGN` `LEN` `VAL` `ASC` `STR$` `CHR$` `LEFT$` `RIGHT$` `MID$` `UCASE$` `LCASE$` `INSTR` |
| Keyboard | `INKEY$`: reads a key without waiting; arrow keys have `ASC` 128 (up), 129 (down), 130 (left), 131 (right) |
| Interactive | `RUN` `LIST` `NEW` `LOAD name` `SAVE name` `BYE` |

Line numbers are optional: when loading a file, unnumbered lines are numbered 10, 20, 30…

## 3. A drive C: that remembers

> **In one sentence:** every time MYDOS writes to the disk it slips the web page a note, and the page saves the whole drive C: in your browser.

- **On the MYDOS side:** after every successful write, delete, mkdir or rename, `fat.c` sends `ESC ] 7777 ; SYNC BEL` over the serial port.
- **On the page (`persist.js`):** after a SYNC it waits 0.6 s, reads the disk image QEMU is using with `Module.FS.readFile`, gzips it and stores it in IndexedDB.
- **At the next boot:** the old disk isn't used as-is, because after a site update the new disk may have new programs. Instead, the page fingerprints every file of the new system disk, then uses `fat16.js` (a mini FAT16 written in JavaScript) to move in the files you created or changed, and deletes the ones you deleted. `\GUEST` always comes fresh from online.

**Only you can see it**: the data lives in your own browser and disappears if you switch computers or clear the site's data. "Reset drive C:" in the Start menu starts fresh.

I checked disks written by `fat16.js` with `fsck.fat` (creating folders, writing a big file, overwriting, creating 80 files so a directory grows, deleting) and found no errors.

## Exercises

- [ ] Write a times table in BASIC and use `COLOR` to highlight the diagonal in yellow
- [ ] Change `BOUNCE.BAS`: switch colors when the ball hits a wall, and count the bounces
- [ ] Add a `SOUND` statement to BASIC (hint: it needs a PC speaker driver first)
- [ ] Add a "find" feature to EDIT (Ctrl+F)
- [ ] Advanced: give BASIC decimals with fixed-point numbers (store every number times 1000)
