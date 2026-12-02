# MYDOS Tutorial: Milestone 2 — Text Terminal, Scrolling and kprintf

[中文](../milestone2-tutorial.md) | **English**

> **Updates for MYDOS 1.0**
>
> - The 60-line scrolling test has been removed from `kmain`; the boot screen now shows `[ ok ]` messages, one per step.
> - `kprintf` was refactored in [milestone 5](milestone5-tutorial.md): the formatting logic is written once, the output destination is swappable, and it gained `ksnprintf` (print into a string) and `%-8s` left alignment.
> - `term.c` later gained `term_clear`, `term_goto` and the clock on the right of the status bar; the [web version](web-tutorial.md) also makes it emit ANSI escape codes at the same time.
> - `memcpy` and friends moved from `main.c` to `string.c`.

## Goal and result

Milestone 2 takes MYDOS from "drawing text at fixed coordinates" to "printing text like a real terminal": automatic line wrapping, scrolling when the screen is full, and formatted output with `kprintf`. When you're done the version is v0.2.

When it works you will see:

- A teal status bar at the top, `MYDOS v0.2`, which never gets scrolled away
- 60 lines of test output scrolling all the way to `line 59`
- A format test line: `[  -42] [-0042] [ok] [Z] [%] [-9223372036854775808]`
- Finally `C:\>` with an underline cursor
- The WSL terminal (COM1) printing exactly the same text

Prerequisite: milestone 1 works, meaning Limine boot, the framebuffer, the 8x8 font and COM1 all function.

## Project layout

The rule is one job per file. `main.c` only does boot checks and calls other modules; drawing, scrolling and formatting each belong to a dedicated module.

| File | Responsibility | Used by |
| --- | --- | --- |
| `src/main.c` | Limine requests, `mem*` functions, the `kmain` entry point | Limine |
| `src/kprintf.c` / `.h` | Formats strings and hands characters to the terminal one by one | `main.c`, later every module |
| `src/term.c` / `.h` | Cursor, line breaks, scrolling, status bar, drawing characters | `kprintf.c` |
| `src/serial.c` / `.h` | COM1 setup and sending characters | `term.c`, `main.c` |
| `src/io.h` | The two inline-asm functions `outb` / `inb` | `serial.c`, later the keyboard and PIC |
| `src/font8x8_basic.h` | 8x8 bitmaps for 128 characters | only `term.c` |

Calls only go downward:

```text
kmain ──▶ kprintf ──▶ term_putc ──┬──▶ framebuffer (screen)
                                  └──▶ serial_putc ──▶ COM1 (WSL terminal)
```

Lower layers don't know the upper layers exist, so replacing one layer later (say, a bigger font) doesn't disturb the others.

Two design decisions worth remembering:

1. **Why the serial port was split out**: in milestone 1, `serial_putc` was `static`, visible only inside `main.c`. `term.c` needs it too, so it moved to `serial.c` with a public declaration in `serial.h`.
2. **Why only one `.c` may include the font**: `font8x8_basic.h` contains `char font8x8_basic[128][8] = {…};`, which is a **definition**, not just a declaration. If two `.c` files include it, the linker sees two arrays with the same name and reports `multiple definition`. So only `term.c` includes it, and `main.c` no longer touches the font at all.

## Framebuffer basics

The screen is just a block of memory: write a 32-bit number into it and the matching pixel changes color. Limine gives you the address and size of that memory in a `struct limine_framebuffer`.

| Field | Meaning |
| --- | --- |
| `address` | Address of the first pixel |
| `width` / `height` | Number of visible pixels |
| `pitch` | **Bytes per row** |
| `bpp` | Bits per pixel (we ask for 32) |

At 32 bpp a pixel is `0x00RRGGBB`; for example `0x008080` is teal and `0xC0C0C0` is DOS gray.

The address of pixel (x, y):

```text
addr = address + y × pitch + x × 4
```

**Pitch is the most common trap.** To keep things aligned, the hardware may leave a few extra bytes at the end of every row, so pitch can be larger than `width × 4`. In QEMU the two happen to be equal, so a bug goes unnoticed; on real hardware or another resolution the picture comes out slanted. The rule is simple: **moving between rows always multiplies by pitch; only moving within a row multiplies by 4.**

`term.c` wraps that rule in a tiny function that all drawing goes through:

```c
static inline uint32_t *row_ptr(uint64_t y) {
    return (uint32_t *)(fb_base + y * fb_pitch);   // fb_base is uint8_t*, so it advances in bytes
}
// usage: row_ptr(y)[x] = color;
```

`main.c` also gained a check: if `fb->bpp != 32`, report it on the serial port and halt, instead of drawing noise with no idea why.

## Drawing one character

Each character is 8 bytes: one byte per row, one bit per pixel. `font8x8_basic['A']` looks like this (`#` is 1):

```text
byte 0x0C   ..##....
byte 0x1E   .####...
byte 0x33   ##..##..
byte 0x33   ##..##..
byte 0x3F   ######..
byte 0x33   ##..##..
byte 0x33   ##..##..
byte 0x00   ........
```

Notice that `0x0C` is binary `00001100`, yet it draws as `..##....`. That's because this font puts **the lowest bit (bit 0) on the leftmost pixel**, so pixel number `col` is tested with `bits & (1 << col)`. With a font that puts bit 7 on the left, everything would come out mirrored, and you'd use `1 << (7 - col)` instead.

Plain 8x8 is too small at high resolutions, so every dot is scaled up into a `SCALE × SCALE` (2×2) block, making each character 16×16:

```c
for (int row = 0; row < 8; row++) {
    uint8_t bits = (uint8_t)font8x8_basic[c][row];   // the font is char; make it unsigned first
    for (int col = 0; col < 8; col++) {
        uint32_t color = (bits & (1 << col)) ? f : b;
        for (int sy = 0; sy < SCALE; sy++) {
            uint32_t *p = row_ptr(py + row * SCALE + sy) + px + col * SCALE;
            for (int sx = 0; sx < SCALE; sx++)
                p[sx] = color;
        }
    }
}
```

Two differences from milestone 1:

- **Draw the background too.** Milestone 1 only drew the lit dots, since the background was black anyway. A terminal writes into the same cell again and again (typing after a Backspace, for example), and drawing only the foreground would overlap the old character.
- **Convert to `uint8_t` first.** The font array is `char`, which is signed on x86. Values from `0x80` up become negative, and bit shifts can go wrong.

## Terminal state and term_putc

The heart of a terminal is a cursor `(cx, cy)`, measured in cells, not pixels. For each incoming character it decides whether to draw it or move the cursor.

**State:**

| Variable | Meaning |
| --- | --- |
| `cols`, `rows` | How many columns and rows the text area has |
| `cx`, `cy` | The cell the cursor is in |
| `top_px` | The pixel row where the text area starts (the status bar sits above it) |
| `fg`, `bg` | Current foreground and background colors |

Cell to pixel: `x = MARGIN + cx × 16`, `y = top_px + cy × 16`.

**How each character is handled:**

| Character | Action |
| --- | --- |
| `\n` | New line: `cx = 0`, `cy + 1`; scroll if past the last row |
| `\r` | Back to the start of the line: `cx = 0` |
| `\b` | Back one cell and draw a space over the old character |
| `\t` | Jump to the next multiple of 8: `cx = (cx + 8) & ~7` |
| anything else | Draw it at `(cx, cy)`, `cx + 1`; wrap at the end of the line |

The `(cx + 8) & ~7` trick is worth remembering: `~7` ends in three zero bits in binary, so `& ~7` rounds a number down to a multiple of 8. Add 8 first and then round down, and you get the *next* multiple of 8.

**Reserved status bar area.** `term_status()` draws the teal bar at the top, then sets `top_px` just below it and recomputes `rows`. From then on all drawing, scrolling and clearing only touch the area below `top_px`, so the status bar is never overwritten.

**Cursor.** At the start of every `term_putc`, the old cursor is erased with the background color; at the end, a 3-pixel-tall underline is drawn at the new position.

**Mirroring to the serial port.** `term_putc` sends each character to `serial_putc` first. Serial terminals need `\r\n` to return to the start of the line, so a `\r` is sent before every `\n`.

## Scrolling

Scrolling means moving the whole text area up by one character row (16 pixel rows) and painting the freed last row with the background color. You don't need to remember what character is in each cell; the framebuffer itself is the record.

```c
static void scroll(void) {
    uint8_t *dst = fb_base + top_px * fb_pitch;          // text row 0
    uint8_t *src = dst + CELL_H * fb_pitch;              // text row 1
    uint64_t total = (uint64_t)(rows - 1) * CELL_H * fb_pitch;

    uint64_t n8 = total / 8;                             // move 8 bytes at a time
    uint64_t *d8 = (uint64_t *)dst, *s8 = (uint64_t *)src;
    for (uint64_t i = 0; i < n8; i++)
        d8[i] = s8[i];
    for (uint64_t i = n8 * 8; i < total; i++)            // finish the last few bytes
        dst[i] = src[i];

    fill_rect(0, cell_y(rows - 1), fb_w, CELL_H, bg);    // clear the last row
}
```

Three key points:

1. **Do all the math with pitch.** We're moving whole rows of memory, including the padding at the end of each row, so offsets and lengths use `pitch`, never `width × 4`.
2. **Copying front to back is safe.** The source is after the destination (higher address), so copying forward never overwrites data not yet read. Scrolling the other way (down) would require copying from the end, which is exactly why `memmove` handles two directions.
3. **8 bytes at a time.** About 8 times faster than one byte at a time. The build uses `-mno-sse`, so SSE's 16-byte moves are off the table; `uint64_t` is the widest option for now.

**Performance note:** on real hardware, *reading* video memory is much slower than writing it, so scrolling stutters noticeably. The usual fix is a shadow buffer in ordinary memory: scrolling reads the shadow and writes the screen. You can't feel it in QEMU, so it goes on the to-do list.

## kprintf

`kprintf` is the kernel's `printf`: it scans the format string character by character, passes ordinary characters to `term_putc`, and on `%` takes a value from the arguments and turns it into text.

**Variable arguments.** `<stdarg.h>` is a header built into the compiler, not part of the C standard library, so it still works under `-ffreestanding`:

```c
void kprintf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);     // start taking arguments after fmt
    kvprintf(fmt, ap);     // the real work; panic() and friends can reuse it later
    va_end(ap);
}
```

**After a `%`, four parts are parsed in order:**

1. Flag: `0` means pad with zeros, otherwise spaces
2. Width: a run of digits, like the `8` in `%08x`
3. Length: `l` or `ll`, meaning the argument is 64-bit
4. Conversion: `c s d i u x X p %`

**Why the length modifier matters.** `va_arg` must use the right type. If an `int` (4 bytes) was passed and you read a `long long`, you pick up garbage from next door. So `%d` uses `va_arg(ap, int)` and `%lld` uses `va_arg(ap, long long)`; 64-bit values must be printed with `ll`.

**Number to string** works by repeatedly dividing by the base; the remainder is the lowest digit, so digits land in the buffer backwards and are printed in reverse:

```c
do {
    buf[len++] = digits[u % base];   // e.g. 255, base 16 → 'f', 'f'
    u /= base;
} while (u);                         // do-while, so 0 still prints "0"
while (len) term_putc(buf[--len]);
```

**Order of minus sign and padding:** `%05d` with -42 must give `-0042`, minus before the zeros; `%5d` must give `  -42`, spaces before the minus. So where the minus goes depends on whether `pad` is `'0'` or `' '`.

**The most negative number.** The smallest int64 is -9223372036854775808, but the largest is only 9223372036854775807, so plain `-v` overflows. Convert to unsigned first, then negate: `(uint64_t)0 - (uint64_t)v`. Unsigned overflow is well defined, and the result comes out exactly right. The last field of the test line checks precisely this.

**`%p`** always prints `0x` plus 16 hex digits, because a 64-bit address is exactly 16 digits and aligned output is easier to read.

## Makefile

The old Makefile had a single rule for `build/main.o`, so new `.c` files never got compiled and linking failed with `undefined reference to term_init`. The new one automatically picks up every `.c` under `src/`:

```makefile
SRCS := $(wildcard src/*.c)                       # src/main.c src/term.c ...
OBJS := $(patsubst src/%.c,build/%.o,$(SRCS))     # build/main.o build/term.o ...
DEPS := $(OBJS:.o=.d)                             # build/main.d build/term.d ...

build/%.o: src/%.c | limine-protocol
	@mkdir -p build
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(KERNEL): $(OBJS) linker.ld
	$(CC) $(CFLAGS) $(LDFLAGS) $(OBJS) -o $@

-include $(DEPS)
```

| Syntax | What it does |
| --- | --- |
| `$(wildcard src/*.c)` | Lists every `.c`; adding `keyboard.c` later needs no Makefile change |
| `build/%.o: src/%.c` | Pattern rule: any `build/X.o` is compiled from `src/X.c` |
| `$<` / `$@` | The first prerequisite (`.c`) / the target (`.o`) |
| `-MMD` | While compiling, also write a `.d` file listing which `.h` files this `.c` includes |
| `-MP` | Adds an empty rule for each `.h`, so deleting a header doesn't break the build |
| `-include $(DEPS)` | Reads the `.d` files; the `-` means "no error if they don't exist yet" |
| `\| limine-protocol` | Only needs it to exist; updating it doesn't trigger a rebuild |

Result: change `term.h` and `main.c`, `kprintf.c` and `term.c` recompile automatically, while `serial.c` is left alone.

**Indent with Tabs.** Makefile command lines must start with a Tab; if pasting turns them into spaces you get `missing separator`. The bottom-right corner of VS Code shows whether you're using Tabs or Spaces.

## Building, testing and debugging

```bash
cd ~/mydos
make clean && make run
```

The test in `kmain` deliberately prints 60 lines, more than a screenful, to exercise scrolling. Check against this table:

| Checkpoint | Expected | What it verifies |
| --- | --- | --- |
| Status bar | White on teal `MYDOS v0.2`, always at the top | Reserved area, scroll range |
| Last numbered line | `line 59`, earlier lines scrolled away | Scrolling |
| `hex=` field | `0003b000`, always 8 digits | `%08x` |
| `ptr=` field | `0xffff8000…`, always 16 digits | `%p` |
| Format test line | `[  -42] [-0042] [ok] [Z] [%] [-9223372036854775808]` | Space padding, zero padding, most negative number |
| End | `C:\>` with an underline cursor | Cursor |
| WSL terminal | Same content, no extra blank lines | COM1 mirroring |

`ptr=` starts with `0xffff8000` because the stack lives in Limine's higher-half direct map (HHDM). That's normal.

**Common problems:**

| Symptom | Cause | Fix |
| --- | --- | --- |
| `undefined reference to term_init` | The Makefile doesn't compile the new files | Use the new Makefile |
| `multiple definition of font8x8_basic` | Two `.c` files include the font | Only `term.c` should include it |
| `missing separator` | A Makefile command line uses spaces | Change it to a Tab |
| Characters mirrored | The font has bit 7 on the left | Use `1 << (7 - col)` |
| Picture slanted, characters misplaced | Rows computed with `width × 4` | Always use `pitch` |
| Leftovers at the bottom after scrolling | The last row wasn't cleared | Check the `fill_rect` at the end of `scroll()` |
| Blank line between every line in WSL | `\r\n` added twice | Drop one of the `\r`s |
| QEMU reboots right away | A CPU exception, and there's no IDT yet to show why | See how far COM1 got; milestone 3 adds exception handling |

Once everything checks out, commit:

```bash
git add -A && git commit -m "Milestone 2: terminal, scrolling, kprintf"
```

## Exercises and next steps

Changing things yourself is the best way to make sure you understand them. From easy to hard:

- [ ] Change `SCALE` to 1 and 3 and watch how `cols` and `rows` change
- [ ] Print `cols` and `rows` with `kprintf` (hint: add a query function to `term.h`)
- [ ] Add `%b` to print in binary, e.g. `%08b` with 5 gives `00000101`
- [ ] Add `%-5d` left alignment (number on the left, spaces on the right)
- [ ] Write `term_set_cursor(col, row)` and print placeholder text where the clock will go on the right of the status bar
- [ ] Advanced: add a shadow buffer so `scroll()` reads only ordinary memory, never the framebuffer

**Next: milestone 3, keyboard input**, after which you can really type after `C:\>`:

1. GDT and IDT: set up the segment and interrupt tables, plus CPU exception handlers so a crash shows its cause on screen
2. PIC remapping: move IRQ 0–15 to vectors 32–47 and enable IRQ1 (keyboard)
3. PS/2 keyboard driver: scancodes to ASCII, handling Shift and Backspace
4. The simplest command prompt: read a line, echo it on Enter, then add `VER`, `CLS`, `HELP`

The `kprintf` and `\b` handling from milestone 2 get used right away there.
