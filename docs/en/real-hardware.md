# Booting on VirtualBox or a Real PC

[中文](../real-hardware.md) | **English**

> **In one sentence:** the web page is only the frame. The "CD" it boots, `MYDOS.ISO`, boots on any x86-64 computer, virtual or real.

## Why MYDOS is a real operating system

The web version contains a PC emulated by QEMU: CPU, memory, an IDE disk and a BIOS. At boot you first see `SeaBIOS` and `Booting from DVD/CD...` — that's the virtual motherboard's BIOS. Then Limine loads the MYDOS kernel and switches the CPU to 64-bit mode. From that moment on, interrupts, paging, ring 3 protection and the FAT16 disk are all handled by MYDOS itself, which has no idea it's inside a web page.

The simple proof: boot it on a different "computer".

## Option 1: VirtualBox (easiest)

1. Download `MYDOS.ISO` from the site's Start menu. For a drive C:, also download https://codinguniversefromeric.github.io/mydos-online/disk.img.gz and unpack it to `disk.img` (7-Zip works).
2. (Only for drive C:) convert the disk to VirtualBox's format:
   ```text
   VBoxManage convertfromraw disk.img mydos-c.vdi --format VDI
   ```
3. Create a VM: type **Other**, version **Other/Unknown (64-bit)**, 256 MB of memory, no hard disk yet.
4. Settings → Storage: on the **IDE controller**, attach `MYDOS.ISO` as the optical drive; for drive C:, attach `mydos-c.vdi` as the master disk on the same IDE controller.
5. Settings → System: EFI on or off both work; Limine supports both.
6. Start it.

Without a hard disk, boot shows `[FAIL] No hard disk`, but the prompt still works — a nice demonstration that MYDOS really probes the hardware.

## Option 2: QEMU on your own machine

Set up WSL and the tools as in milestone 1, then run `make run` in the project folder. The web version uses the same ISO this command builds.

## Option 3: A real PC (advanced, with limits)

`MYDOS.ISO` is a "hybrid" image that can be written straight to a USB stick: on Windows use Rufus in **DD mode**, on Linux use `dd`. This erases everything on the stick.

Before booting, know that MYDOS's drivers are still basic:

| Hardware | What MYDOS supports today | What happens on a new PC |
| --- | --- | --- |
| Boot | Legacy BIOS and UEFI | Secure Boot must be off |
| Keyboard | PS/2 | USB keyboards only work if the BIOS has "USB Legacy Support" emulating PS/2; some laptops don't offer it |
| Disk | Classic IDE (port 0x1F0) | Modern PCs use AHCI/NVMe, so MYDOS finds no disk, shows `[FAIL]` and has no drive C: |
| Screen | Limine's framebuffer | Usually fine |

So on a new PC you'll most likely see MYDOS boot and take commands, but without drive C:. Older PCs whose BIOS can put SATA into "IDE compatible" mode have the best chance of everything working. This is the hardest part of OS development: writing a kernel isn't the hard part — supporting the endless variety of real hardware is.

## Exercises

- [ ] Run `MEM` in VirtualBox, change the VM's memory to 512 MB, boot again and see whether the numbers follow
- [ ] Move the VirtualBox disk to a SATA (AHCI) controller and see what MYDOS reports
- [ ] Advanced: write an AHCI driver for MYDOS so new PCs get a drive C: too
