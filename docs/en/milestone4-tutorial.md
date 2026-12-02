# MYDOS Tutorial: Milestone 4 — Memory Management

[中文](../milestone4-tutorial.md) | **English**

## Goal and result

Up to milestone 3, MYDOS used only two kinds of memory: global variables fixed at compile time, and the stack Limine provides. To take "as much as you need, when you need it" — reading a file, storing command history, loading programs — you have to manage memory yourself. When you're done the version is v0.4.

When it works you will see:

- A new boot line `[ ok ] Memory: 254 MB free`
- A new `MEM` command that lists physical memory and kernel heap usage
- **The keyboard working again under Limine v11** (a problem left over from milestone 3; see the last section)

This milestone has three layers, from the bottom up:

| Layer | File | What it manages | Unit |
| --- | --- | --- | --- |
| Physical frame allocator (PMM) | `pmm.c` | Which physical RAM nobody is using | One 4 KB page |
| Paging (VMM) | `vmm.c` | Which physical page a virtual address maps to | One 4 KB page |
| Kernel heap | `heap.c` | Arbitrary sizes like `kmalloc(37)` | Bytes |

Also, `string.c` collects `memcpy` and friends that used to be scattered in `main.c`, plus `strcmp`, `strcpy` and other tools we'll keep needing.

## First, understand three kinds of address

| Name | Example | Description |
| --- | --- | --- |
| Physical address | `0x0000000001234000` | The real location on the RAM chips |
| HHDM address | `0xFFFF800001234000` | Physical address + a fixed offset, mapped for us by Limine |
| Ordinary virtual address | `0xFFFFC00000000000` | Wherever we decide to map a page |

Once the CPU has paging on, **every address your code uses is virtual** and goes through the page tables to become physical. So after getting a physical page, the kernel can't just write `*(uint64_t *)0x1234000`; it must convert to a virtual address first.

Limine helps a lot here: it maps **all of physical memory** at a fixed shift starting at `0xFFFF800000000000`, called the HHDM (Higher Half Direct Map). So:

```c
static inline void *phys_to_virt(uint64_t phys) { return (void *)(phys + hhdm_offset); }
```

`hhdm_offset` isn't a constant; ask Limine for it with `limine_hhdm_request`.

The MYDOS virtual memory map is at the top of `mm.h`:

```text
0x0000000000400000  user programs (milestone 7)
0x00007FFFFFFF0000  top of the user stack (milestone 7)
0xFFFF800000000000  HHDM: all of physical memory
0xFFFFC00000000000  kernel heap
0xFFFFD00000000000  MMIO (device registers)
0xFFFFFFFF80000000  the kernel itself
```

## PMM: a bitmap of which pages are free

### The memory map

Not all of RAM is usable: some belongs to the BIOS, some holds ACPI tables, some is the framebuffer. Limine provides a **memory map** (`limine_memmap_request`) where each entry is "start, length, type". Only `LIMINE_MEMMAP_USABLE` may be used.

### The bitmap

One bit per page: 1 = in use, 0 = free. Managing 4 GB takes only 1M pages ÷ 8 = 128 KB.

`pmm_init` does four things:

1. Find the highest usable address to decide how big the bitmap must be
2. Find a large enough usable region in the map and **put the bitmap itself there**
3. Fill the whole bitmap with 1s (all in use), then clear the usable regions to 0
4. Mark the bitmap's own pages, and physical address 0, as in use again

The order in step 3 matters: **unusable by default, opened up only when known usable**. Do it the other way round and holes the map doesn't list (like the old BIOS area at 640 KB–1 MB) get handed out as free.

Physical address 0 is reserved because `pmm_alloc()` uses 0 to mean "out of memory".

### Allocation

```c
uint64_t pmm_alloc(void) {
    for (uint64_t n = 0; n < max_pages; n++) {
        uint64_t i = (next_hint + n) % max_pages;
        if (!test_bit(i)) { set_bit(i); used_pages++; next_hint = i + 1; return i * PAGE_SIZE; }
    }
    return 0;
}
```

`next_hint` remembers where the last page was found, so the next search continues from there instead of scanning from the start every time. `pmm_free` checks "is this page really in use?", and a double free panics on the spot — the earlier this kind of bug blows up, the easier it is to find.

## VMM: editing the page tables yourself

### Four levels of page tables

x86-64 splits a 48-bit virtual address into five fields:

```text
 47    39 38    30 29    21 20    12 11       0
[ PML4  ][ PDPT  ][  PD   ][  PT   ][ offset   ]
   9 bit    9 bit    9 bit    9 bit    12 bit
```

Each level is 512 entries × 8 bytes = exactly one page. The CPU finds the PML4 through the CR3 register, uses the first field as an index to find the PDPT, and walks down to the PT, whose entry holds the physical page address. The low 12 bits of each entry are flags:

| Bit | Name | Meaning |
| --- | --- | --- |
| 0 | Present | The entry is valid |
| 1 | Write | Writable |
| 2 | User | Ring 3 may access it (used in milestone 7) |
| 4 | Cache Disable | Required for MMIO |
| 7 | Huge | Points straight at a 2 MB / 1 GB page; no further levels |

### Reusing Limine's page tables

We don't rebuild the page tables. We read CR3 to get the set Limine built and **add** our own mappings to it. The kernel, the HHDM and the framebuffer are already there.

```c
static uint64_t *next_level(uint64_t *table, int idx, int create, uint64_t flags) {
    uint64_t e = table[idx];
    if (e & PTE_PRESENT) return phys_to_virt(e & PTE_ADDR);
    if (!create) return 0;
    uint64_t page = pmm_alloc_zero();          // a new table level must start zeroed
    table[idx] = page | PTE_PRESENT | PTE_WRITE;
    return phys_to_virt(page);
}
```

`vmm_map(va, pa, flags)` calls `next_level` three times to reach the bottom entry, fills in the physical address and flags, and finally runs `invlpg`.

**Don't forget `invlpg`.** The CPU caches translations in the TLB. Change the page tables without telling it and the CPU may keep using the old translation. The symptoms — "page fault even though it's mapped" or "writes land somewhere else" — come and go, and are very hard to track down.

**The huge-page trap:** Limine maps the HHDM with 2 MB or 1 GB pages. To map a 4 KB page inside that range you'd first have to split the huge page. MYDOS chooses not to touch those ranges (the heap and MMIO live in their own PML4 slots) and panics as a reminder if it ever runs into one.

## kmalloc: carving small pieces out of virtual memory

The heap lives at `0xFFFFC00000000000`. It starts with 64 KB mapped and grows when that runs out.

### Data structure

Every block starts with a 32-byte header, and the blocks form a list sorted by address:

```text
┌────────┬─────────────┬────────┬──────┬────────┬───────────
│ header │ data in use │ header │ free │ header │ …
└────────┴─────────────┴────────┴──────┴────────┴───────────
```

```c
struct block {
    uint64_t magic;      // "MYDOSHEP", catches kfree on a wrong pointer
    size_t   size;       // size of the data area
    int      free;
    struct block *next;
};
```

The header is exactly 32 bytes, so data areas are always 16-byte aligned.

### kmalloc: first fit + splitting

Search from the start for the first block that is free and big enough. If the leftover space can still hold another header plus 16 bytes, split it in two and keep the second half free. If the whole list has nothing, `grow()` takes a few more pages from the PMM, maps them at the end of the heap, and the search runs again.

### kfree: merging

After marking a block free, walk the list and merge **neighboring blocks that are both free** into one. Without merging, the heap gets chopped into lots of small pieces, and even with plenty of total free space you can't get a large block — that's **external fragmentation**.

The `magic` field is a debugging lifesaver: calling `kfree` on a pointer that didn't come from `kmalloc`, or freeing twice, gets caught with a panic, instead of silently corrupting the heap and crashing minutes later somewhere completely unrelated.

### Verification

I ran a stress test: 50 rounds of 200 random-sized allocations with interleaved frees each, then one 8 MB allocation. After freeing everything, `heap_stats` showed used = 0, and free exactly equal to mapped minus one header — meaning every fragment merged back into one block.

## Fixing the keyboard under Limine v11

### Symptom

Milestone 3's code typed fine under Limine v9, and did nothing at all under v11 (base revision 6). Checking with the QEMU monitor:

```text
(qemu) info pic
pic0: irr=03 imr=fd ...       ← IRQ1 arrived (irr bit 1) and isn't masked (imr bit 1 = 0)
(qemu) info lapic
LVT0  0x00018700  masked  ExtINT   ← but the LAPIC's LINT0 is masked
```

### Cause

Every core of a modern CPU has a **Local APIC**. The old 8259 PIC's output is wired to the LAPIC's **LINT0** pin, and the LAPIC passes it on to the CPU. Limine v11 masks LINT0 at boot, so the PIC receives the key press but the CPU never gets the interrupt.

### Fix: virtual wire mode

`apic.c` sets LINT0 to **ExtINT**, meaning "pass along whatever the PIC sends, unchanged":

```c
uint64_t base = rdmsr(0x1B) & 0xFFFFF000;   // read the LAPIC's physical address from the MSR
lapic = vmm_map_mmio(base, 4096);           // ← this is why we needed the VMM first
lapic_write(LAPIC_SVR,  0x100 | 0xFF);      // enable the APIC, spurious interrupts on vector 255
lapic_write(LAPIC_LVT0, 7 << 8);            // LINT0 = ExtINT, unmasked
lapic_write(LAPIC_LVT1, 4 << 8);            // LINT1 = NMI
```

LAPIC registers are **MMIO**: they look like memory, but reading and writing them talks to hardware. So the mapping needs `PTE_NOCACHE`, or the CPU might hold a write in its cache and the hardware never sees it. The HHDM maps only RAM, not device addresses like this, so we map it ourselves with the VMM — which is why milestone 4 does memory first and then fixes the keyboard.

While at it, the 8042 keyboard controller initialization in `keyboard_init` was completed: disable the keyboard port, flush the buffer, read the configuration byte, enable IRQ1 and scancode translation, then re-enable the keyboard port. The principle: **don't trust the hardware state the bootloader left behind**.

## Testing

```bash
make clean && make run
```

| Test | Expected |
| --- | --- |
| Boot | `[ ok ] Memory: 254 MB free` (QEMU `-m 256M`) |
| Typing | Works (Limine v11) |
| `MEM` | Physical about 266,000,000 bytes, Used under 100 KB; kernel heap 65,536 mapped |

**Common problems:**

| Symptom | Cause |
| --- | --- |
| `VMM: address is inside a huge page` | The address falls in one of Limine's huge pages; use a different address range |
| A write after mapping has no effect or lands elsewhere | Missing `invlpg` |
| `PMM: no room for the page bitmap` at boot | QEMU has too little memory; use at least `-m 64M` |
| `HEAP: bad kfree` | Freed twice, or passed a pointer that didn't come from kmalloc |
| No keyboard under v11 | `apic_init()` not called, or called before `vmm_init()` |

## Exercises

- [ ] Write `krealloc(p, new_size)`: return the same pointer if the block is big enough, otherwise allocate a new one, copy, and free the old one
- [ ] Make `MEM` also show how many heap blocks there are and the size of the largest free one (watch fragmentation)
- [ ] Advanced: when `vmm_map` hits a huge page, split it into 512 small pages and carry on
- [ ] Advanced: make `pmm_alloc` scan 64 bits at a time (skip a `uint64_t` that is all 1s) and compare the speed
