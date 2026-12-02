#pragma once
// MYDOS 程式用的迷你 C 函式庫。
// 這裡的每個函式最後都變成一個 int 0x80 系統呼叫，交給核心去做。
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include "../../src/syscall_nums.h"

// ---- 特殊按鍵（getkey / pollkey 的回傳值，跟核心的 keyboard.h 一致）----
#define KEY_ESC   27
#define KEY_UP    0x80
#define KEY_DOWN  0x81
#define KEY_LEFT  0x82
#define KEY_RIGHT 0x83
#define KEY_F3    0x84
#define KEY_HOME  0x85
#define KEY_END   0x86
#define KEY_DEL   0x87
#define KEY_PGUP  0x88
#define KEY_PGDN  0x89
#define KEY_F2    0x8A

// ---- 常用顏色（0xRRGGBB）----
#define C_BLACK   0x000000
#define C_GRAY    0xC0C0C0
#define C_WHITE   0xFFFFFF
#define C_RED     0xFF5555
#define C_GREEN   0x55FF55
#define C_YELLOW  0xFFFF55
#define C_BLUE    0x5555FF
#define C_CYAN    0x55FFFF
#define C_MAGENTA 0xFF55FF
#define C_ORANGE  0xFFAA00
#define C_DGRAY   0x555555

// ---- 系統呼叫 ----
__attribute__((noreturn)) void exit(int code);
int   getkey(void);                     // 等一個按鍵
int   pollkey(void);                    // 沒按鍵回傳 -1
int   readline(char *buf, int max);
int   open(const char *path, int mode); // MYDOS_O_READ / MYDOS_O_WRITE
int   read(int fd, void *buf, int len);
int   write(int fd, const void *buf, int len);
int   close(int fd);
int   delete(const char *path);
uint64_t ticks(void);                   // 開機以來幾毫秒
void  sleep(int ms);
struct datetime { int year, month, day, hour, minute, second; };
void  gettime(struct datetime *t);
void  cls(void);
void  color(uint32_t fg, uint32_t bg);
int   screen_cols(void);
int   screen_rows(void);
void  gotoxy(int col, int row);
int   submit_score(const char *game, const char *name, int score);   // 線上排行榜（網頁版）
void  ask_online_score(const char *game, int score);                 // 問名字再送出；分數 0 就不問

// ---- 輸出 ----
void  putchar(char c);
void  print(const char *s);
int   printf(const char *fmt, ...);     // %d %u %x %s %c %%，可加寬度、0、-
int   snprintf(char *buf, size_t n, const char *fmt, ...);

// ---- 字串與記憶體 ----
size_t strlen(const char *s);
int    strcmp(const char *a, const char *b);
char  *strcpy(char *d, const char *s);
void  *memcpy(void *d, const void *s, size_t n);
void  *memset(void *d, int c, size_t n);
int    atoi(const char *s);
int    toupper(int c);

// ---- 記憶體配置（從程式自己的一塊靜態區切，結束時整塊還給系統）----
void  *malloc(size_t n);
void   free(void *p);

// ---- 亂數 ----
void     srand(uint32_t seed);
uint32_t rand(void);
