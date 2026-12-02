# MYDOS Tutorial: Games — SNAKE, BLOCKS, MINES, 2048, CODEWORD, DEFRAG

[中文](../games-tutorial.md) | **English**

## Goal and result

Six games, all ordinary programs in `C:\BIN`, running in ring 3 and using only milestone 7's system calls. They work on both the web and local versions.

| Command | Game | Controls |
| --- | --- | --- |
| `SNAKE` | Snake; faster as it grows; the high score is saved in `C:\SNAKE.HI` | Arrows/WASD, P pauses |
| `BLOCKS` | Falling blocks (amber monochrome CRT style, 12×18 well); one level per 8 rows | ←→ move, ↑ or X rotate, ↓ speed up, Space drops |
| `MINES` | Minesweeper; `MINES 2` is 16×16 | Arrows, Space opens, F flags |
| `2048` | Slide and merge numbers | Arrows/WASD, R restarts |
| `CODEWORD` | Guess a 6-letter computer word; each try only tells you how many HIT/NEAR | Letters, Backspace, Enter, Esc quits |
| `DEFRAG` | A MYDOS original: reassemble scattered files into unbroken runs within a move limit, 10 levels | Arrows, Space picks up/puts down, U undo, R restart |
| `GAMES` | Lists all games (a batch file) | |

Every game quits with Q or Esc (CODEWORD only with Esc, since Q is a letter), and R plays again after a game ends.

These games needed no kernel changes; `user/lib/mydos.h` only gained constants for the arrow keys and colors. That's exactly the point of milestone 7: once the system calls are enough, all kinds of programs can be built on top.

## The game loop: you can't wait for a key

Earlier programs were "ask, then wait for the answer", stopping in `getkey()` or `readline()`. A real-time game can't do that: the snake keeps moving whether or not you press anything.

```c
for (;;) {
    int k;
    while ((k = pollkey()) >= 0) {   // 1. read every key pressed since last time (returns -1 at once if none)
        …change direction…
    }
    …move, check what we hit…        // 2. update the game state
    …redraw the cells that changed…   // 3. draw
    sleep(delay);                     // 4. rest a bit; this sets the game speed
}
```

`pollkey()` has existed since milestone 7: it returns a key if there is one and -1 otherwise, without waiting. `sleep()` rests the CPU (the kernel uses `hlt`), so games don't eat 100% CPU.

**A snake trap:** press Up and then Left within one tick and the snake turns twice in one step, straight into its own neck. So only the "last valid direction" is used, and validity is judged against "the direction at the start of this step".

**BLOCKS uses time, not counts:** a piece doesn't drop one row per loop; it drops when `ticks()` shows that `interval` has passed since the last drop. Keys respond quickly (checked every 15 ms), while the fall speed stays fixed. Higher levels shorten `interval`.

## Drawing: only redraw what changed

System calls and drawing characters both cost something, and the web version also sends every character through the serial port to the browser. Redrawing every cell would be slow and flickery.

- **SNAKE:** each step changes just three cells: the new head, the old head becoming body, and the tail disappearing. So only those three are drawn.
- **BLOCKS:** build a `want[18][12]` (the well plus the current piece plus the landing preview), compare it with `shown[18][12]` from the last draw, and draw only the cells that differ. It's the same idea as the "virtual DOM diff" in modern web frameworks.
- **MINES:** moving the cursor redraws two cells (old and new position); opening cells draws each one as it's revealed.

**How the blocks are drawn:** one cell is two characters wide, because characters are usually tall and thin, and two of them side by side are close to square. BLOCKS deliberately looks like an 80s amber monochrome monitor: the whole screen uses only shades of amber, and the seven pieces are told apart by **characters** (`[]`, `<>`, `()`, `{}`, `##`, `%%`, `@@`), with a dim `::` for the landing preview and a frame drawn with `+ - | =`. 2048 uses the DOS 16-color palette, going from blue, cyan and green to red, magenta and white, with the bottom row of each tile one shade darker for a Win95 button-style bevel.

## A note on copyright

A game's **rules** (snake, minesweeper, falling blocks, merging numbers) aren't protected by copyright; what's protected is the specific **expression**: the original's graphics, colors, music, icons and trademarked names. So these games are written from scratch and their look is MYDOS's own design — BLOCKS doesn't use the original's rainbow colors, and 2048 doesn't reuse the original's beige palette. Keep this line in mind when making games: borrowing rules is fine, copying looks isn't, and steer clear of other people's trademarks in names.

## BLOCKS: a piece in 16 bits

Seven pieces, four orientations each, and every orientation fits in a 4×4 grid, which is 16 cells. One bit per cell makes each orientation a `uint16_t`:

```text
T piece pointing up = 0x0E40 = 0000 1110 0100 0000

  . . . .     row 0: 0000
  # # # .     row 1: 1110
  . # . .     row 2: 0100
  . . . .     row 3: 0000
```

To test whether cell (row, col) is filled: `shape & (0x8000 >> (row * 4 + col))`. All four orientations of all seven pieces go into one table (`shapes[7][4]`), and rotating just moves to the next orientation: `(rot + 1) % 4`.

**Rotating against a wall:** a piece touching the wall may collide after rotating. Then try shifting left 1, right 1, left 2, right 2, in that order, and use the first position that fits. It's a simplified "wall kick".

**Clearing rows:** check from the bottom up; when a row is full, move everything above it down one row. Check the same `y` again afterwards, because the row that just fell might also be full.

## MINES: a safe first click and automatic opening

**Placing mines late:** no mines at the start. They're placed randomly on the first click, avoiding the clicked cell and its 8 neighbors. That's how Windows Minesweeper does it too, so the first click always opens an area.

**Opening (flood fill):** opening a cell with no neighboring mines (a 0) automatically opens its 8 neighbors, and any of those that are 0 keep spreading. Recursion is the most natural way to write it, but on 16×16 it can nest a couple of hundred levels deep, and a user program's stack is only 64 KB. So it uses its own array as a stack:

```c
push(start);
while (stack not empty) {
    pop a cell; skip it if already open or flagged
    open it
    if it's 0: push all 8 neighbors
}
```

Each cell is opened at most once and pushes at most 8 neighbors, so an array of "cells × 8" is guaranteed to be big enough.

## 2048: four directions, one piece of code

Pushing left is the easiest rule to write: squeeze the non-zero numbers to the left and merge equal neighbors once. The other three directions don't get their own copies; instead you **transform coordinates**: pushing right is reversing each row, pushing left and reversing back; up and down treat each column as a row.

In one slide each tile merges at most once (`2 2 4` pushed left is `4 4`, not `8`). The code uses the number's lowest bit as a "just merged" mark: every number is even, so the lowest bit is otherwise unused, and it's cleared after the push.

## CODEWORD: an old game with new puzzles

CODEWORD plays "Bulls and Cows", a pencil-and-paper guessing game older than computers; the board game Mastermind is the same idea. Each guess only gives you two numbers and **never says which letters**, so you have to reason it out:

- **HIT**: right letter, right spot.
- **NEAR**: right letter, wrong spot.

Watch out for repeated letters. With the answer `BUFFER` and the guess `FFFFFF`, HIT is 2 (positions 3 and 4) and NEAR is 0, not 4. The correct method counts HIT first, then for each letter adds up the smaller of "how many in the answer" and "how many in the guess"; subtract HIT and you have NEAR:

```c
for (i = 0; i < 26; i++) common += min(ca[i], cg[i]);
*near = common - *hit;
```

**Why not make it Wordle?** The New York Times actively sends takedown notices over Wordle's name and look (the 5×6 grid, green/yellow/gray tiles). CODEWORD uses 6 letters and 12 tries, gives counts rather than positions, has a blue-and-white DOS EDIT look, and draws from its own list of 124 computer words — it plays as a completely different deduction game.

## DEFRAG: a game of our own

It's inspired by watching the old Windows disk defragmenter run all night, except this time you do the work. The screen is a 16×10 cluster map, and the same letter means blocks of the same file. The goal is to make every file **one unbroken run** (in disk order, left to right, wrapping to the next row counts), with no free cluster, bad sector or other file in between. Each block moved to a free cluster costs one move.

**How is every level guaranteed solvable?** No solver needed — the puzzle is built backwards:

1. Lay out an already-defragmented disk (each file one run, placed randomly).
2. Scramble it with k random moves: each move takes a file block and puts it on a free cluster.
3. Doing those k moves in reverse always restores the original, so a solution within k moves always exists. The move limit is k + 2, leaving a little room for mistakes.

Why can't the reversal get stuck? After step i moves a block from p to q, p is free. Even if a later step puts something else into p, undoing in reverse order removes that first, so p is always free by the time step i is undone.

**Checking for a single run** takes one line: find the file's leftmost and rightmost positions; `rightmost - leftmost + 1 == number of blocks` means nothing sits in between.

**Undo (U)** keeps a small array of "from where, to where" for every move, and gives the move back when undone. Later levels have more files (up to 7), heavier scrambling (k up to 24) and more bad sectors (up to 6).

## Cursor trails on the local version

Making the games uncovered a long-hidden problem: on the local QEMU screen, small underline trails appeared next to colored blocks.

The cause was the terminal cursor: after each character, the cursor underline is drawn in the next cell, and when it moves away it's erased with "the current background color". In ordinary text mode the cell under the cursor is background-colored anyway, so nobody noticed; but in games the cursor often sits on a colored block, and erasing with black leaves a line.

The fix in `term.c`: **save the pixels under the cursor before drawing it, and restore them exactly when it moves** (`cursor_show` / `cursor_hide`), with no assumptions about what color lies underneath. The web version uses the browser's terminal (xterm.js), which handles its own cursor, so it never had the problem.

## Exercises

- [ ] SNAKE: let the snake pass through walls (out on the right, in on the left)
- [ ] BLOCKS: add a "hold" feature (C stores the current piece to swap back later)
- [ ] MINES: add `MINES 3` expert (30×16, 99 mines); check that it fits on the screen first
- [ ] 2048: save the best score to a file, like SNAKE does
- [ ] CODEWORD: add a "hard mode" where only words from the list are accepted
- [ ] DEFRAG: add a hard mode where each file's blocks must also be in order (A1 A2 A3…)
- [ ] Advanced: make another OS-themed original, such as IRQ STORM, where you dispatch interrupts before the queue overflows
