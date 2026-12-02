# MYDOS Tutorial: Milestone 5 — Timer and Clock

[中文](../milestone5-tutorial.md) | **English**

## Goal and result

This milestone gives MYDOS a sense of time: how long since boot, what time it is, and the ability to sleep for a while and wake up. When you're done the version is v0.5.

When it works you will see:

- `2026-11-26 14:05:03` on the right of the status bar, ticking every second
- New commands `TIME`, `DATE` (with the day of the week) and `UPTIME`
- A new kernel function `timer_sleep_ms()`, which the LIFE animation and programs' `sleep()` rely on later

| File | Hardware | Purpose |
| --- | --- | --- |
| `timer.c` | PIT (8253/8254 timer chip) | Raises IRQ0 every 10 ms and counts ticks |
| `rtc.c` | CMOS RTC (the battery-powered clock on the motherboard) | Reads year, month, day, hour, minute, second |

Also, `kprintf.c` was refactored and gained `ksnprintf` (print into a string) and `%-8s` left alignment.

## PIT: the programmable interval timer

Inside the PIT is a counter ticking at **1,193,182 Hz**. That odd number comes from the crystal in the 1981 IBM PC (14.31818 MHz ÷ 12), and it has stuck around ever since.

Give it a **divisor** N and it raises IRQ0 every N counts:

```text
frequency = 1193182 / N      →  for 100 Hz: N = 11931
```

Setting it up takes three `outb`s:

```c
outb(0x43, 0x36);              // channel 0, low byte then high byte, mode 3 (square wave)
outb(0x40, divisor & 0xFF);
outb(0x40, divisor >> 8);
irq_install(0, timer_irq);     // milestone 3's irq.c, which also unmasks IRQ0
```

`0x36` broken down: `00` (channel 0) `11` (low byte + high byte) `011` (mode 3) `0` (binary counting).

The interrupt handler does just one thing: `ticks++`. `ticks` must be `volatile`, because the interrupt changes it and the compiler mustn't assume its value stays the same when the main code reads it.

**Why 100 Hz?** The higher the frequency, the finer the timing, but the more CPU time goes into handling interrupts. 100 Hz (every 10 ms) was the choice of many older systems, and is plenty for a DOS-style system.

### Sleeping

```c
void timer_sleep_ms(uint64_t ms) {
    uint64_t end = ticks + (ms * TIMER_HZ + 999) / 1000;   // round up
    while (ticks < end)
        __asm__ volatile ("sti; hlt");
}
```

`hlt` sleeps the CPU until the next interrupt; the timer wakes it at least every 10 ms to check whether time is up. Compared with a busy loop `while (ticks < end) {}`, CPU usage drops from 100% to nearly 0.

## RTC: reading the motherboard clock

The PIT only knows how long it's been since boot, not what time it is. The real time lives in the motherboard's **CMOS**: a small piece of memory kept alive by a coin battery, so it survives power-off.

To read it, write the register number to port `0x70`, then read the value from `0x71`:

| Register | Contents |
| --- | --- |
| `0x00` | Seconds |
| `0x02` | Minutes |
| `0x04` | Hours |
| `0x07` | Day |
| `0x08` | Month |
| `0x09` | Year (last two digits only) |
| `0x0A` | Bit 7 = update in progress |
| `0x0B` | Bit 1 = 24-hour mode, bit 2 = binary (not BCD) |

### Three traps

**1. The second changes halfway through a read.** At the instant 23:59:59 rolls over to 00:00:00, you might read "seconds 00, hours still 23". Fix: wait for the update flag in `0x0A` to clear before reading, and **read twice; only accept the result when both reads match exactly**.

**2. BCD format.** Most RTCs store numbers in BCD: `0x59` means 59 (each hex digit is one decimal digit), not 89. Conversion:

```c
static int bcd(int v) { return (v & 0x0F) + (v >> 4) * 10; }   // 0x59 → 9 + 50
```

**3. 12-hour mode.** If bit 1 of `0x0B` is 0, bit 7 of the hour means PM.

### Time zones

Whether the RTC holds local time or UTC depends on how the computer is set up (Windows usually stores local time, Linux usually UTC). QEMU defaults to UTC, so `make run` adds `-rtc base=localtime` to make MYDOS show local time (Taiwan time, in the author's case).

## The status bar clock

Every 100 ticks (one second) the timer reads the RTC and draws it on the right of the status bar:

```c
static void timer_irq(void) {
    ticks++;
    if (ticks % TIMER_HZ == 0) update_clock();
}
```

One thing to watch: **`update_clock` runs inside an interrupt**, and the main code may be halfway through drawing a character. So `term_status_right()` is deliberately written to touch only the status bar pixels; it never reads or changes the cursor `(cx, cy)` and never sends to the serial port. The two sides touch completely separate memory, so they can't interfere.

`update_clock` formats the time into a string with the new `ksnprintf`. That required refactoring `kprintf`:

```c
struct sink {
    void (*put)(struct sink *s, char c);   // where characters go
    char  *buf;
    size_t size, len;
};
```

The formatting logic is written once (`format()`); `kprintf`'s sink sends characters to `term_putc`, and `ksnprintf`'s sink stores them in a buffer. This is a common way to imitate an "interface" in C: a function pointer plus some state.

The `-` flag was added too: `%-8s` left-aligns a string in an 8-character field, so the `HELP` command no longer needs hand-padded spaces.

## Day of the week

`DATE` shows the day of the week using Sakamoto's method:

```c
static const int k[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
int y = year - (month < 3);                // January and February count as the previous year
int w = (y + y/4 - y/100 + y/400 + k[month - 1] + day) % 7;   // 0 = Sunday
```

`y/4 - y/100 + y/400` accounts for leap years; `k[]` is the weekday offset of the 1st of each month.

## Testing

| Command | Expected |
| --- | --- |
| Boot | `[ ok ] PIT timer at 100 Hz, RTC clock`; the time appears on the right of the status bar and updates every second |
| `TIME` | `Current time is 14:05:03` (matches the Windows clock) |
| `DATE` | `Current date is Thu 2026-11-26` |
| `UPTIME` | Time since boot, matching your watch |

**Common problems:**

| Symptom | Cause |
| --- | --- |
| Time is off by several hours | QEMU lacks `-rtc base=localtime` |
| Weird values (like 89 minutes) | Forgot the BCD conversion |
| Status bar time doesn't move | IRQ0 not unmasked, or interrupts turned off before `timer_init` |
| UPTIME runs too fast/slow | Wrong divisor; check `1193182 / 100` |
| A stray character occasionally flashes while typing | Drawing inside the interrupt touched the cursor state |

## Exercises

- [ ] Write a `SLEEP n` command that sleeps n seconds (tests `timer_sleep_ms`)
- [ ] Show `UPTIME` in the middle of the status bar
- [ ] Implement `TIME 14:30:00` to set the time: convert the values back to BCD and write them into CMOS (set bit 7 of `0x0B` first to pause updates)
- [ ] Advanced: change the PIT to 1000 Hz, compare the drift with `UPTIME`, and think about the cost of a higher interrupt rate
