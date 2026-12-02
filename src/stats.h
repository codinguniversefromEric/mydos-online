#pragma once
#include <stdint.h>

// 給教學用的計數器：核心各處遇到事情就 +1。
// 命令列在每個指令前後各拍一張快照，相減就知道「這個指令到底讓 OS 做了多少事」，
// 再用 OSC 序列（ESC ] 7777 ; STAT ; …）送給網頁版的「解說」視窗畫出來。
struct kstats {
    uint64_t syscalls;          // 系統呼叫總數
    uint64_t sys_file;          //   其中檔案相關（open/read/write/close/delete）
    uint64_t sys_screen;        //   其中畫面相關（puts/cls/color/gotoxy）
    uint64_t sys_key;           //   其中鍵盤相關
    uint64_t sectors_read;      // ATA 讀了幾個磁區（每個 512 byte）
    uint64_t sectors_written;
    uint64_t pages_alloc;       // PMM 配出去的實體頁（4 KB）
    uint64_t pages_free;
    uint64_t kmallocs;          // kmalloc 呼叫次數
    uint64_t irq_timer;         // IRQ0
    uint64_t irq_kbd;           // IRQ1
    uint64_t programs;          // 啟動了幾支 ring 3 程式
    uint64_t faults;            // 程式當掉（CPU 例外被核心攔下）
};
extern struct kstats kstats;

void stats_begin(void);                          // 指令開始前呼叫
void stats_end(const char *cmdline, int errorlevel);   // 指令結束後呼叫：送出差值
