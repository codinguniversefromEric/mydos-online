#include "stats.h"
#include "serial.h"
#include "kprintf.h"
#include "timer.h"

struct kstats kstats;
static struct kstats before;
static uint64_t t0;

void stats_begin(void) {
    before = kstats;
    t0 = timer_ticks();
}

void stats_end(const char *cmdline, int errorlevel) {
    struct kstats d;
    uint64_t *a = (uint64_t *)&kstats, *b = (uint64_t *)&before, *o = (uint64_t *)&d;
    for (unsigned i = 0; i < sizeof(d) / sizeof(uint64_t); i++) o[i] = a[i] - b[i];

    // 指令內容只留可印字元，; 換成 ,（; 是欄位分隔符號）
    char cmd[64];
    int n = 0;
    for (const char *p = cmdline; *p && n < 60; p++) {
        char c = *p;
        if (c < 32 || c > 126) continue;
        cmd[n++] = (c == ';') ? ',' : c;
    }
    cmd[n] = 0;
    while (n > 0 && cmd[n - 1] == ' ') cmd[--n] = 0;
    if (!n) return;

    char buf[320];
    ksnprintf(buf, sizeof(buf),
        "\x1b]7777;STAT;%s;sys=%d;sysf=%d;syss=%d;sysk=%d;rd=%d;wr=%d;pg=%d;pf=%d;km=%d;tmr=%d;kbd=%d;prog=%d;flt=%d;ms=%d;el=%d\x07",
        cmd, (int)d.syscalls, (int)d.sys_file, (int)d.sys_screen, (int)d.sys_key,
        (int)d.sectors_read, (int)d.sectors_written, (int)d.pages_alloc, (int)d.pages_free,
        (int)d.kmallocs, (int)d.irq_timer, (int)d.irq_kbd, (int)d.programs, (int)d.faults,
        (int)((timer_ticks() - t0) * (1000 / TIMER_HZ)), errorlevel);
    serial_puts(buf);
}
