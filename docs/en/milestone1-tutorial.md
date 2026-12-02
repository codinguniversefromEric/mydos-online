# MYDOS Tutorial: Building an OS That Boots, From Zero

[中文](../milestone1-tutorial.md) | **English**

> **Updates for MYDOS 1.0**
>
> - This tutorial records how milestone 1 was written at the time: everything lived in a single `main.c` of about 150 lines. Version 1.0 splits it into `term.c` (drawing text), `serial.c` (serial port), `io.h` (`outb`/`inb`) and `string.c` (`memcpy` and friends). The ideas are exactly the same; only the locations changed.
> - The `mydos.tar.gz` in chapter 5 was how the code was shipped back then. Today you just `git clone` this repo and run `make run`.
> - Add `dosfstools` to the package list in 2.3 (milestone 6 uses it to build the disk image): `sudo apt install -y build-essential git qemu-system-x86 xorriso mtools dosfstools`
> - If you don't want to install anything, you can also [boot it in your browser](https://codinguniversefromeric.github.io/mydos-online/).

## Introduction

By the end of this tutorial you will have written your own kernel in C on Windows, booted it in an emulator, and drawn a black screen with the system name and `C:\>`. This is MYDOS milestone 1.

MYDOS is a hardcore, text-mode, DOS-style operating system designed for humans and AI together:

1. **Transparent**: everything the AI does becomes a visible command that a human confirms before it runs.
2. **Readable**: every command comes with a structured description that people and AI both read.
3. **Reversible**: every change is logged and can be undone at any time.
4. **Controlled**: permissions are enforced by the kernel; no AI, however capable, can get around them.
5. **Self-sufficient**: eventually it can run fully offline, with the AI running inside its own kernel.

Commands are in English (`DIR`, `TYPE`); system messages and AI conversation are in Traditional Chinese; everything inside is UTF-8.

**Background you need**: C, including pointers, structs and memory allocation. You do not need to know assembly.

---

## Chapter 1 The idea: building one OS on top of another

Your OS does not run "inside" Windows. It runs on an empty computer emulated by **QEMU**.

1. Write C code in WSL (Linux inside Windows).
2. Compile it with gcc into a kernel file that depends on no operating system.
3. Package the kernel and the **Limine** bootloader into an `.iso`.
4. QEMU boots from the `.iso`: Limine sets up the CPU, then jumps into your `kmain()`.

Development loop: edit code → `make run` → look at the QEMU window → close it and edit again.

| Ordinary programming | Writing your own OS |
| --- | --- |
| `printf("Hello")` | Doesn't exist; you write pixels into video memory yourself |
| `malloc()` | Doesn't exist; you write your own memory allocator |
| `fopen()` | Doesn't exist; you write your own disk driver and file system |
| Your program crashes and the OS cleans up | The whole virtual computer crashes; just restart QEMU |

**Why Limine**: it switches the CPU into 64-bit mode, sets up a stack and jumps straight into a C function, so you don't have to write the boot assembly. It also hands you a **framebuffer**: the memory address that maps to the screen's pixels.

---

## Chapter 2 Setting up the development environment on Windows

### 2.1 Install WSL2

Open PowerShell **as Administrator**:

```powershell
wsl --install
```

After rebooting, choose a user name and password for Ubuntu.

### 2.2 Troubleshooting: REGDB_E_CLASSNOTREG

If you see `Error code: Wsl/CallMsi/Install/REGDB_E_CLASSNOTREG`, install manually instead:

1. Download the latest `wsl.x.x.x.0.x64.msi` from https://github.com/microsoft/WSL/releases and install it (use `arm64.msi` on ARM machines).
2. In an Administrator PowerShell:
   ```powershell
   dism.exe /online /enable-feature /featurename:Microsoft-Windows-Subsystem-Linux /all /norestart
   dism.exe /online /enable-feature /featurename:VirtualMachinePlatform /all /norestart
   ```
3. After rebooting:
   ```powershell
   wsl --set-default-version 2
   wsl --install -d Ubuntu
   ```

If you get an error about virtualization, enable VT-x (Intel) or SVM (AMD) in the BIOS.

### 2.3 Install the development tools

Open "Ubuntu" directly from the Start menu:

```bash
sudo apt update
sudo apt install -y build-essential git qemu-system-x86 xorriso mtools
```

| Tool | Purpose |
| --- | --- |
| `build-essential` | gcc, make |
| `git` | Version control, downloading Limine |
| `qemu-system-x86` | Emulating the computer |
| `xorriso`, `mtools` | Packaging the boot image |

### 2.4 Check that graphical windows work

```bash
sudo apt install -y x11-apps
xeyes
```

If a pair of eyes pops up, you're good. If not, run `wsl --update` first.

### 2.5 Editor (recommended)

Install VS Code with the WSL extension, then type `code .` in the project folder.

---

## Chapter 3 Project layout

```
mydos/
├── src/
│   ├── main.c             the kernel (about 150 lines)
│   └── font8x8_basic.h    public-domain 8×8 bitmap font
├── linker.ld              linker script
├── limine.conf            boot configuration
├── Makefile               build script
└── README.md              philosophy and progress
```

The first `make` downloads `limine/` and `limine-protocol/` automatically.

- **font8x8_basic.h**: ASCII 0–127, 8 bytes per character, one byte per row, lowest bit on the left.
- **linker.ld**: `ENTRY(kmain)` sets the entry point; the kernel lives at `0xffffffff80000000` (the top 2 GB, as Limine requires); the `.limine_requests` section comes first.
- **limine.conf**: `timeout: 0` hides the menu; `path` is where the kernel sits inside the image.
- **Makefile**: `make` builds, `make run` boots, `make clean` cleans up.

Compiler flags that differ from ordinary programs:

- `-ffreestanding`, `-nostdlib`: no standard library.
- `-mno-sse -mno-mmx -mno-80387`: the kernel hasn't initialized the floating-point unit yet.
- `-mno-red-zone`: keeps interrupts from overwriting data on the stack.
- `-mcmodel=kernel`: matches addresses in the top 2 GB.

---

## Chapter 4 Reading main.c piece by piece

### 4.1 Telling Limine what you need

```c
__attribute__((used, section(".limine_requests")))
static volatile struct limine_framebuffer_request framebuffer_request = {
    .id = LIMINE_FRAMEBUFFER_REQUEST_ID,
    .revision = 0,
};
```

The kernel and Limine talk by "filling in forms": you place structs with IDs in a special section, and Limine fills the answer into `response` at boot. `used` stops the compiler from deleting it; `volatile` says someone else writes to it. `LIMINE_BASE_REVISION(6)` declares the protocol version, and the start/end markers delimit the request area.

### 4.2 Writing memcpy and friends yourself

gcc may quietly call `memcpy`, `memset`, `memmove` and `memcmp`. With no standard library you must implement them, or linking fails.

### 4.3 The only assembly

```c
static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}
```

C can't reach I/O ports, so one line of inline asm wraps it in a function. `inb` reads; `halt_forever` uses `cli; hlt` to park the CPU.

### 4.4 The COM1 serial port

Seven `outb` calls configure the serial port. `make run` uses `-serial stdio` to connect it to your terminal. For now it's a debug log; later it becomes the channel for talking to an external AI.

### 4.5 Drawing text on the framebuffer

```c
static void put_pixel(uint64_t x, uint64_t y, uint32_t color) {
    volatile uint32_t *p = (volatile uint32_t *)((uint8_t *)fb->address + y * fb->pitch);
    p[x] = color;
}
```

Each pixel is 4 bytes (`0x00RRGGBB`). Use `pitch` for the length of a row, not `width * 4`, because the graphics card may leave padding at the end of each row.

1. `fill_rect`: fills a rectangle.
2. `draw_char`: draws a 2×2 block wherever a font bit is 1, so each character is 16×16 pixels.
3. `draw_text`: calls `draw_char` for each character.

### 4.6 kmain

1. Initialize the serial port and print `[MYDOS] kernel started`.
2. Check the Limine protocol revision.
3. Check that we got a framebuffer.
4. Draw the black background, the teal status bar, the text, `C:\>` and the cursor.
5. `halt_forever()`: a kernel has nowhere to "return" to.

To change the system name, edit `OS_NAME`.

---

## Chapter 5 Building and booting

```bash
cd ~
explorer.exe .          # drag mydos.tar.gz in here
tar xzf mydos.tar.gz
cd mydos
make run
```

Keep the project in `/home/<your name>/`, not under `/mnt/c/...` (slow, and permissions cause trouble).

**Expected result**: the QEMU window shows a black screen, a `MYDOS v0.1` status bar and `C:\>`; the Ubuntu window prints `[MYDOS] kernel started`.

| Symptom | Fix |
| --- | --- |
| `make` / `gcc: not found` | Go back to 2.3 |
| `xorriso: not found` | Install `xorriso mtools` |
| No QEMU window | Go back to 2.4 |
| Downloading Limine fails | Delete `limine/` and `limine-protocol/` and run again |
| Terminal prints `no framebuffer` | Limine didn't provide a graphics mode; check the message |
| Terminal prints nothing | Check `path` in `limine.conf` |

---

## Chapter 6 Saving progress with Git

```bash
cd ~/mydos
pwd                     # make sure it is /home/<your name>/mydos

git config --global user.name "Your Name"
git config --global user.email "you@example.com"
git config --global init.defaultBranch main

git init
printf "build/\nlimine/\nlimine-protocol/\n*.iso\n" > .gitignore
git add .
git commit -m "Milestone 1: first boot"
```

### Lesson learned: accidentally creating a repo in system32

If you enter Ubuntu from an Administrator PowerShell, you start in `/mnt/c/WINDOWS/system32`. Running `git init` there creates a repo in a system folder. No system files are changed; to clean up:

1. Press Ctrl+C to stop.
2. Check: `ls -ld /mnt/c/WINDOWS/system32/.git /mnt/c/WINDOWS/system32/.gitignore`
3. Delete with full paths (no wildcards):
   ```bash
   rm -rf /mnt/c/WINDOWS/system32/.git
   rm -f /mnt/c/WINDOWS/system32/.gitignore
   ```

**Prevention**: open "Ubuntu" from the Start menu, and look at the path in the prompt before running commands.

---

## Chapter 7 Roadmap and next steps

| Stage | Time | Contents |
| --- | --- | --- |
| 1 Foundations | 2–3 months | Boot ✅ → text terminal → interrupts and keyboard → memory allocation → command prompt |
| 2 File system | 2–3 months | initrd → disk driver → FAT reading (DIR, TYPE) → FAT writing |
| 3 AI moves in, v1 | 1 month | Serial bridge to an external AI; `ASK` proposes commands that run only after you press Y |
| 4 A system AI can read | 2 months | Structured descriptions for commands, parseable output, an action log |
| 5 Reversible and controlled | 3–6 months | Versioned file system and UNDO; user mode, system calls, paging |
| 6 Offline AI | 2–3 months | Floating point, hand-written math functions, porting llama2.c |
| 7 Hardcore extras | No end | Network stack, booting real old PCs, a Win95-style graphics easter egg |

### Next: milestone 2, the text terminal

- Remember the cursor position and keep printing after it.
- `\n` starts a new line; text past the right edge wraps.
- When you reach the bottom, scroll the whole screen up.
- Implement `kprintf` with `%s`, `%d` and `%x`.

After each milestone: take a screenshot, tick it off in the README, `git commit`.

---

## Resources

- OSDev Wiki: https://wiki.osdev.org
- Limine: https://github.com/limine-bootloader/limine
- Limine protocol: https://github.com/limine-bootloader/limine-protocol
- font8x8: https://github.com/dhepper/font8x8
- WSL releases: https://github.com/microsoft/WSL/releases
- OSTEP: https://pages.cs.wisc.edu/~remzi/OSTEP/
- xv6: https://github.com/mit-pdos/xv6-public
- SerenityOS: https://github.com/SerenityOS/serenity
- llama2.c: https://github.com/karpathy/llama2.c
- NCKU "Linux Kernel Design" (Chinese): https://wiki.csie.ncku.edu.tw/linux/schedule
