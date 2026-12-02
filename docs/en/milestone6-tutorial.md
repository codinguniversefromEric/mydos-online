# MYDOS Tutorial: Milestone 6 — Hard Disk and the FAT16 File System

[中文](../milestone6-tutorial.md) | **English**

## Goal and result

This is the milestone where MYDOS really starts to feel like DOS: it has a drive C: where you can list directories, view files, make folders, copy and delete. When you're done the version is v0.6.

When it works you will see:

- Boot messages `[ ok ] Disk: QEMU HARDDISK, 32 MB` and `[ ok ] Drive C: FAT16 "MYDOS" mounted`
- The prompt shows the current directory: `C:\DOCS>`
- New commands: `DIR` `CD` `MD` `RD` `TYPE` `COPY` `DEL` `REN` `VOL` `COLOR`
- `COPY CON filename`: type a file straight from the keyboard and end with Ctrl+Z then Enter (a DOS classic)
- Wildcards: `DIR *.TXT`, `DEL *.*`, `COPY *.TXT SUB`

| Layer | File | Responsibility |
| --- | --- | --- |
| Command prompt | `shell.c`, `cmd_fs.c` | Current directory, relative paths, wildcards, DOS-style output |
| File system | `fat.c` (interface in `fs.h`) | File names → sectors |
| Disk driver | `ata.c` | Read and write sector N |

The upper layers only talk to the file system through `fs.h` and have no idea it's FAT16 underneath. Switching to another file system later won't touch the prompt.

## The disk image

`make` builds `disk.img` with Linux tools:

```makefile
disk.img: user-programs $(shell find disk -type f)
	mkfs.fat -F 16 -n MYDOS -C $@ 32768     # 32 MB, FAT16, label MYDOS
	mcopy -s -i $@ disk/* ::/               # copy the contents of the disk/ folder in
```

The `disk/` folder is the "original contents" of drive C:. To put a file into MYDOS, drop it in `disk/` and run `make`. You need `dosfstools` and `mtools` installed.

**Note:** `make` rebuilds `disk.img` whenever `disk/` changes, and files you created inside MYDOS disappear. To keep one, copy it out first with `mcopy -i disk.img ::/FILENAME .`.

QEMU attaches it with `-drive file=disk.img,format=raw,if=ide,index=0` as the master disk on the first IDE channel (the CD drive is on the second channel, so they don't clash).

## ATA PIO: two bytes at a time

The simplest disk interface is **PIO** (Programmed I/O): the CPU moves the data itself, one word at a time, through a port. It's slow, but needs no DMA and no interrupts, and fits in a few dozen lines.

Ports on the primary channel:

| Port | Read | Write |
| --- | --- | --- |
| `0x1F0` | Data (16 bit) | Data |
| `0x1F2` | | Sector count |
| `0x1F3–0x1F5` | | LBA bits 0–23 |
| `0x1F6` | | `0xE0` \| LBA bits 24–27 (LBA mode, master) |
| `0x1F7` | Status | Command |

**LBA** (Logical Block Address) is just "sector number N", counting from 0. A sector is 512 bytes.

Reading one sector:

```text
1. Wait for BSY to clear
2. Write the sector count, LBA, 0xE0|high LBA bits, command 0x20 (READ)
3. Wait for BSY to clear and DRQ to set
4. Read 0x1F0 with inw 256 times → 512 bytes
```

Writing uses command `0x30` and `outw`, then `0xE7` (FLUSH) so the drive writes its internal cache to the platter.

Status bits:

| Bit | Name | Meaning |
| --- | --- | --- |
| 7 | BSY | Busy; **no other bit can be trusted** |
| 3 | DRQ | Data ready |
| 5 | DF | Drive fault |
| 0 | ERR | Command failed |

After sending a command, read the control register 4 times (about 400 ns) before checking status, because the drive needs a moment to raise BSY.

`ata_init()` sends IDENTIFY (`0xEC`) to make sure a disk is there and reads its model and capacity. The model string has every pair of bytes swapped (historical baggage in the ATA spec), so swap them back.

> **Update in 1.0:** the timeouts in `wait_ready()` are now measured in time (5 seconds via the PIT) instead of loop iterations, because the WebAssembly QEMU in the web version can be slow enough to make a fixed count of one million polls fail spuriously.

## FAT16: the map on the disk

### Overall layout

```text
┌──────┬──────────┬───────┬───────┬────────────┬──────────────────────
│ boot │ reserved │ FAT 1 │ FAT 2 │ root dir   │ data area: cluster 2, 3, 4…
│sector│ sectors  │       │(backup)│(fixed size)│
└──────┴──────────┴───────┴───────┴────────────┴──────────────────────
```

The **boot sector** starts with the BPB (BIOS Parameter Block), which records how big each area is. `fs_mount()` reads it and computes where each area starts:

```c
fat_lba  = reserved_sectors;
root_lba = fat_lba + fat_count * sectors_per_fat;
data_lba = root_lba + root_entries * 32 / 512;
```

A **cluster** is the allocation unit of the data area, made of several sectors (usually 4 = 2 KB on a 32 MB disk). Even a 3-byte file takes a whole cluster.

FAT12, 16 and 32 differ only in how many bits each FAT entry has. You tell them apart by the **total number of clusters**: under 4085 is FAT12, 65525 and up is FAT32, anything between is FAT16.

### FAT: a "next stop" table

The FAT is a big array where `fat[n]` means "the cluster after cluster n":

```text
fat[5] = 9    fat[9] = 6    fat[6] = 0xFFFF
→ this file occupies clusters 5 → 9 → 6, in that order
```

| Value | Meaning |
| --- | --- |
| `0` | Free |
| `0xFFF8` and up | End of chain |
| anything else | Next cluster |

On a 32 MB disk the FAT is only 64 KB, so MYDOS reads the whole thing into memory (`kmalloc`) at mount time and writes both copies back after changes.

### Directories: 32 bytes per entry

A directory is just a list of fixed-format entries:

```c
struct dirent {
    char     name[11];     // "HELLO   EXE": 8 + 3, padded with spaces, no dot
    uint8_t  attr;         // 0x10 = directory, 0x01 = read-only…
    …
    uint16_t mtime, mdate; // modification time
    uint16_t cluster;      // first cluster
    uint32_t size;         // size in bytes
};
```

`name[0]` is special: `0x00` = this entry and all after it were never used; `0xE5` = deleted.

The **root directory** has a fixed location and size (usually 512 entries). **Subdirectories** live in the data area like files, are chained by clusters and can grow. Every subdirectory begins with `.` (pointing to itself) and `..` (pointing to its parent; the root is cluster 0).

**Timestamps** are packed into 16 bits: `hour<<11 | minute<<5 | second/2` and `(year-1980)<<9 | month<<5 | day`. Seconds only have two-second precision.

### 8.3 file names

`to_83("hello.exe")` → `"HELLO   EXE"`: upper case, at most 8 characters of name and 3 of extension, only certain characters allowed. `from_83` goes the other way. Invalid names return `FS_EINVAL`.

Windows long file names add a few special entries with `attr == 0x0F` before the 8.3 entry. MYDOS skips them when reading and marks them deleted together with the file, so no orphans are left behind.

## The design of fat.c

### Always full paths

Every function in `fs.h` takes only absolute paths like `\DOCS\NOTES.TXT`. Relative paths, `.`, `..` and `C:` are all resolved first by the prompt's `path_resolve()`. That keeps the file system simple: start at the root and look up one component at a time (`walk()`).

### Reading and writing directory entries

```c
static int entry_location(uint32_t dir, uint32_t idx, uint32_t *lba, uint32_t *off);
static int entry_get(uint32_t dir, uint32_t idx, struct dirent *e);
static int entry_put(uint32_t dir, uint32_t idx, const struct dirent *e);
```

"Which sector and which byte holds entry idx" is the only place that needs to tell the root directory apart from subdirectories; everything else uses `entry_get/put`. `entry_put` is **read–modify–write**: a sector holds 16 entries, so changing one still means reading the whole sector, changing it and writing it back.

### The order of writing a file

```text
1. If it exists → return the old cluster chain to the FAT; if not → find a free slot in the parent directory
2. Cluster by cluster: allocate, link, write the data
3. Write the FAT (both copies)
4. Write the directory entry last
```

Writing the FAT before the directory entry **minimizes damage if power fails**: a failure between steps 3 and 4 at worst leaves a few clusters marked in use with nothing pointing to them (`fsck` reclaims them). It can never produce "the directory says the file is in cluster 5, but cluster 5 belongs to someone else", which would destroy data.

### When a directory is full

When a subdirectory has no free slot, `dir_free_slot()` allocates a new cluster, zeroes it and appends it to the directory's chain. The root directory has a fixed size; when it's full, it's full (same as DOS).

## The command prompt

### Current directory and path resolution

`shell_cwd` holds the current directory (`"\"` or `"\DOCS\SUB"`). `path_resolve()` works like this:

1. Strip a leading `C:`
2. If it doesn't start with `\`, append it to `shell_cwd`
3. Process one component at a time: skip `.`, drop the last component for `..`, otherwise upper-case it and append

```text
current directory is \DOCS
  "sub\a.txt"     → \DOCS\SUB\A.TXT
  "..\readme.txt" → \README.TXT
  "\bin"          → \BIN
  "..\..\.."      → \ (never escapes the root)
```

DOS also accepts `CD..` and `CD\` without a space; `shell_execute` handles those specially.

### Wildcards

```c
int wildcard_match(const char *pat, const char *name);
```

A recursive implementation: `*` tries eating 0, 1, 2… characters and checks whether the rest matches; `?` eats exactly one. Following DOS habits, `*.*` matches every file, and `README.*` also matches `README` with no extension.

Be careful with `DEL *.TXT`: **you can't delete while reading the directory**, because deleting one entry changes the state for the rest. So collect all matching names first, then delete them one by one. `DEL *.*` asks `Are you sure (Y/N)?`, like DOS.

### COPY CON

```text
C:\>COPY CON HELLO.TXT
Hi from MYDOS
line two^Z
        1 file(s) copied
```

Characters from the keyboard go into a buffer that grows automatically (when full, allocate twice the size and copy over). Ctrl+Z (ASCII 26) is DOS's end-of-file marker; press Enter after `^Z` to save.

## Verification

Looking right inside MYDOS isn't enough; you need to confirm the on-disk format is **really correct**. The method: do a series of operations in MYDOS, close QEMU, and check from the outside with Linux tools:

```bash
fsck.fat -n disk.img          # check FAT consistency; -n only looks, never repairs
mdir -i disk.img ::/DOCS      # list a directory with mtools
mtype -i disk.img ::/DOCS/B2.LOG
```

In my tests I created files, copied (including with wildcards), renamed, deleted, removed folders, and created 70 subfolders in one folder (so the directory grew into a second cluster). `fsck.fat` reported no errors and `mtools` read the same contents MYDOS showed.

| Test | Expected |
| --- | --- |
| `DIR` | Aligned columns with dates; last two lines are the file count and free space |
| `CD DOCS` → `CD ..` | The prompt follows along |
| `TYPE README.TXT` | Prints the contents |
| `COPY CON A.TXT` | After Ctrl+Z, Enter: `1 file(s) copied` |
| `MD SUB` → `COPY *.TXT SUB` | Lists the copied file names |
| `DEL SUB\*.*` → `RD SUB` | Deletes after confirmation; the folder can be removed |
| `REN A.TXT B.TXT` | Renamed |
| `fsck.fat -n disk.img` after closing QEMU | No errors |

**Common problems:**

| Symptom | Cause |
| --- | --- |
| `[FAIL] No hard disk` | QEMU lacks `-drive … if=ide,index=0` |
| `[FAIL] Drive C: No disk` | The image isn't FAT16 (too small becomes FAT12); use `mkfs.fat -F 16` |
| File contents come out shifted | `data_lba` miscomputed (round the root directory's sector count up) |
| New files vanish after running `make` again | `disk.img` was rebuilt; see the note above |
| `fsck` reports lost clusters | A write was interrupted, or `free_chain` wasn't called |

## Exercises

- [ ] Make `TYPE` pause after each screenful (`-- More --`) and continue on a key press
- [ ] `DIR /W`: names only, five per line
- [ ] `ATTRIB +R file`: set read-only (`fs_write_file` already refuses to overwrite read-only files)
- [ ] `MOVE`: moving a file on the same disk only needs to move the directory entry, not copy the data
- [ ] Advanced: write a sector cache (say, the 64 most recently used sectors); `DIR` on big folders gets much faster
