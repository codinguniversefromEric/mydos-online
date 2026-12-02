# MYDOS Tutorial: The Web Version — Booting in a Browser

[中文](../web-tutorial.md) | **English**

## Goal and result

Let anyone use MYDOS just by opening a URL, with no WSL, no QEMU and no compiling.

When you're done you will have:

- `make serve-web`: a local preview at http://localhost:8000
- `./tools/publish-github-pages.sh`: one command to publish at `https://your-account.github.io/mydos-online/`
- After that, every push rebuilds and redeploys automatically through GitHub Actions

What you see on the page is **not a fake**: a real emulated x86-64 PC runs in the browser and boots BIOS → Limine → MYDOS kernel, from exactly the same `mydos.iso` and `disk.img` as `make run`.

## Why QEMU Wasm

The best-known PC emulator in the browser is v86, but it **only supports 32-bit**, and MYDOS runs in 64-bit long mode. [QEMU Wasm](https://github.com/ktock/qemu-wasm) is QEMU itself compiled to WebAssembly with Emscripten; it supports x86_64, and its author publishes prebuilt files on GitHub, which we use directly (`tools/fetch-qemu-wasm.sh`, pinned to one commit).

The price is size: `qemu-system-x86_64.wasm` is about 40 MB, so the first load takes a while; after that the browser caches it.

This prebuilt version has **no graphical output**, only a serial port wired to a terminal on the page (xterm.js). Luckily, since milestone 2 MYDOS has mirrored every character to COM1 — a design originally meant for seeing output in the WSL terminal, which now pays off.

## Two changes on the MYDOS side

### 1. The serial port doubles as a keyboard

The web version has no PS/2 keyboard; key presses arrive through the serial port. When COM1 has received data, bit 0 of the line status register (port `0x3FD`) is set:

```c
int serial_getc(void) {
    if (!(inb(COM1 + 5) & 0x01)) return -1;   // no data
    return inb(COM1);
}
```

Every 10 ms the timer calls `keyboard_serial_poll()`, which pushes received characters into the same keyboard buffer PS/2 uses. So the prompt, programs and batch files have no idea where a character came from.

But a terminal sends **text**, not scancodes, so a few things need translating:

| Terminal sends | Meaning | Translated to |
| --- | --- | --- |
| `\r` | Enter | `\n` |
| `0x7F` | Backspace | `\b` |
| `ESC [ A` / `B` / `C` / `D` | Arrow keys | `KEY_UP` … |
| `ESC O R` | F3 | `KEY_F3` |
| A lone `ESC` | The Esc key | `27` |

Arrow keys are three-character sequences, handled by a small state machine: `ESC` enters state 1, `[` enters state 2, and the next letter emits the matching key. The awkward part is that **pressing Esc alone** also sends `ESC`, and you can't tell right away. The fix is to wait: if nothing follows `ESC` within 30 ms, it's the Esc key.

### 2. Screen actions become ANSI escape codes

Clearing the screen, moving the cursor and changing colors used to change only the framebuffer, which the serial side never sees. The web version only sees the serial port, so ANSI escape codes are sent as well:

| Action | Sends |
| --- | --- |
| `term_clear()` | `ESC [2J ESC [H` (clear screen, cursor to top left) |
| `term_goto(col, row)` | `ESC [row+1;col+1H` (ANSI counts from 1) |
| `term_set_color(fg, bg)` | `ESC [38;2;R;G;Bm ESC [48;2;R;G;Bm` (24-bit true color) |
| `\b` | `\b \b` (back one, print a space over it, back again) |

With these, `LIFE`'s full-screen animation, `COLOR 1F` and the blue crash screen all display correctly on the web. At boot a clear-screen is sent once too, wiping the BIOS leftovers from the serial output.

## The web page itself

```text
web/
  index.html            Win95-style windows + the xterm.js terminal
  i18n.js               Chinese / English switching
  mydos-boot.js         QEMU boot arguments, putting the images into the virtual file system
  coi-serviceworker.js  lets GitHub Pages use SharedArrayBuffer (see below)
  vendor/               xterm.js, xterm-pty
  qemu/                 QEMU Wasm, downloaded by make web
  mydos.iso.gz          produced by make web
  disk.img.gz
```

### Boot arguments

Almost the same as `make run`; the differences are `-nographic` (serial port to the page) and `-L /pack-rom/` (where the BIOS files are):

```js
Module['arguments'] = [
    '-nographic', '-M', 'pc', '-m', '256M',
    '-L', '/pack-rom/',
    '-cdrom', '/mydos/mydos.iso',
    '-drive', 'file=/mydos/disk.img,format=raw,if=ide,index=0',
    '-boot', 'd', '-rtc', 'base=localtime',
];
```

### Putting the images in

QEMU in the browser reads from Emscripten's **in-memory file system**, not a real disk. So before QEMU starts (`preRun`), the images are downloaded and written to `/mydos/`:

```js
Module['addRunDependency']('mydos:' + name);          // "don't start yet, something isn't ready"
fetch(name + '.gz')
    .then((r) => new Response(r.body.pipeThrough(new DecompressionStream('gzip'))).arrayBuffer())
    .then((buf) => {
        Module['FS_createDataFile']('/mydos', name, new Uint8Array(buf), true, true, true);
        Module['removeRunDependency']('mydos:' + name);   // "ready, go ahead"
    });
```

**Why gzip?** `disk.img` is 32 MB but almost entirely zeros, so it compresses to about 40 KB; `mydos.iso` goes from 4 MB to 1 MB. The browser's built-in `DecompressionStream` decompresses while downloading, with no library needed.

The fetches use `{ cache: 'no-cache' }`, so the browser always asks the server whether the file changed (an unchanged file costs only a 304). Otherwise GitHub Pages' 10-minute cache can pair a new page with an old disk, and new programs can't be found.

Because the file system lives in memory, **files you create on the web page disappear when you reload**.

### SharedArrayBuffer and coi-serviceworker

QEMU Wasm uses multiple threads (Web Workers) that share memory (`SharedArrayBuffer`). To defend against attacks like Spectre, browsers only allow it when the page is "cross-origin isolated", which requires the server to send two headers:

```text
Cross-Origin-Opener-Policy: same-origin
Cross-Origin-Embedder-Policy: require-corp
```

GitHub Pages can't set custom headers. [coi-serviceworker](https://github.com/gzuidhof/coi-serviceworker) registers a Service Worker that intercepts every request, adds the two headers itself, and reloads the page once. So the page reloads itself once on the first visit; that's normal.

**A trap I fell into:** a Service Worker only controls pages **at or below its own folder**. I first put it in `vendor/`, so it only controlled `/vendor/` and not the home page, which then never became isolated and kept reloading forever. It has to live at the site root.

## Automatic deployment with GitHub Actions

On every push to `main`, `.github/workflows/pages.yml`:

```text
1. Installs gcc, xorriso, dosfstools and mtools on a GitHub Ubuntu machine
2. make web          builds the kernel and programs, makes the images, downloads QEMU Wasm, compresses
3. Uploads the whole web/ folder as the Pages content
4. Deploys
```

QEMU Wasm and the images are produced at build time and **don't need to be committed** (`.gitignore` excludes them), keeping the repo clean.

The build job is pinned to `ubuntu-24.04`, and user programs are compiled with `-march=x86-64 -mtune=generic`. Without that, a newer compiler on GitHub's machines once emitted BMI2 instructions (`shlx`) that the emulated CPU doesn't have, and games crashed with Invalid Opcode on the web.

### Publishing for the first time

```bash
cd ~/mydos-1.0
./tools/publish-github-pages.sh          # or name the repo: ./tools/publish-github-pages.sh my-os
```

The script checks that the GitHub CLI (`gh`) is installed and logged in → creates a **public** repo (Pages on free accounts requires public) → sets the Pages source to GitHub Actions → pushes → waits for the build and prints the URL.

To set it up by hand: create the repo on GitHub, push, then under **Settings → Pages → Source** choose **GitHub Actions**.

## Testing

I tested with a plain HTTP server without special headers (to mimic GitHub Pages) and Chrome:

| Item | Result |
| --- | --- |
| Boot to `C:\>` | About 12 seconds (not counting the first QEMU download) |
| `VER`, `DIR \BIN`, `HELLO web` | Work |
| `CRASH`, `CRASH LOOP` + Ctrl+C | The program is ended, the system carries on |
| Ctrl+C in the middle of `GUESS` | Ends immediately |
| ↑ ↑ Enter | Recalls history |
| `COPY CON` + Ctrl+Z | Saves; `TYPE` reads it back |
| `LIFE` | Full-screen green animation |
| `PANIC` | Blue crash screen |

**Common problems:**

| Symptom | Cause |
| --- | --- |
| The page keeps reloading | `coi-serviceworker.js` isn't at the site root |
| Stuck at "Loading QEMU" | The first visit downloads 40 MB; or the browser isn't supported (use desktop Chrome/Edge) |
| Typing does nothing | Click the black screen first so the terminal gets focus |
| Opening index.html via `file://` doesn't work | Service Workers need http(s); use `make serve-web` |
| Actions succeeds but the URL is 404 | Settings → Pages → Source isn't set to GitHub Actions |
| A new program says `Bad command` | The browser cached an old disk image; press Ctrl+F5 |

## Exercises

- [ ] Save `disk.img` in IndexedDB so files survive a reload
- [ ] Add an "upload a file to drive C:" button on the page (write it into the Emscripten FS, then reboot)
- [ ] Make xterm.js's columns and rows match MYDOS's `term_cols()`/`term_rows()`
- [ ] Advanced: build your own QEMU with Emscripten that has graphical output, and draw the framebuffer on a `<canvas>`
