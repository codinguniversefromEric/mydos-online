# MYDOS 教學：「解說」視窗 — 看見每個指令在 OS 裡做了什麼

**中文** | [English](en/explain-tutorial.md)

## 目標與成果

網頁版桌面上的「**解說**」視窗：每打一個指令，它會把 MYDOS 的分層畫出來，這個指令用到的層會依序亮起，旁邊標上**核心真的量到的數字**，下面再附一段說明、原始碼連結和「接著試試」的按鈕。

```text
C:\> hello one
你（鍵盤）           網頁版：按鍵經由序列埠進來
命令列
程式（ring 3）       1 支程式
系統呼叫 int 0x80    5 次（檔案 0、畫面 4、鍵盤 0）
檔案系統 FAT16       讀 64 磁區（32 KB）、寫 0
記憶體管理           配 280 頁、還 274 頁、kmalloc 1 次
驅動程式             計時器中斷 12 次
硬體                 用時 120 ms
```

## 怎麼量

`src/stats.c` 有一組計數器 `kstats`，核心各處遇到事情就 +1：

| 計數器 | 在哪裡 +1 |
| --- | --- |
| `syscalls`、`sys_file`、`sys_screen`、`sys_key` | `syscall_dispatch()` 一進來 |
| `sectors_read`、`sectors_written` | `ata.c` 每搬完一個 512 byte 的磁區 |
| `pages_alloc`、`pages_free` | `pmm_alloc()`、`pmm_free()` |
| `kmallocs` | `kmalloc()` |
| `irq_timer`、`irq_kbd` | `irq_dispatch()` |
| `programs`、`faults` | `process_run()`、`process_fault()` |

命令列執行每個指令前呼叫 `stats_begin()` 拍一張快照，執行完呼叫 `stats_end()` 把「現在 − 快照」的差值，用跟留言簿一樣的 OSC 序列送給網頁：

```text
ESC ] 7777 ; STAT ; hello one ; sys=5 ; rd=64 ; pg=280 ; … BEL
```

網頁的 `explain.js` 把它拆開，決定哪幾層要亮、徽章上寫什麼，再從一張「指令 → 說明」的表裡找出解說文字。在 WSL 的 `make run` 裡，這串序列會被終端機忽略，不影響使用。

## 從數字裡學到的事

- **HELLO 配了 280 頁（約 1.1 MB）記憶體**：使用者函式庫的 `malloc` 是一塊 1 MB 的靜態陣列，放在 `.bss`，載入時每一頁都要配好、清成 0。程式結束後幾乎全部還回去。
- **DIR 讀的磁區比想像多**：列出目錄時，每個檔案都會再從根目錄走一次路徑去查資料。這是很好的練習題：加一個磁區快取，再看數字降多少。
- **LIFE 和遊戲的系統呼叫上萬次**：在受保護的系統裡，連「畫一格」都要經過核心，這就是安全的代價。
- **CRASH 的「1 次當掉被攔下」**：CPU 例外發生在 ring 3，核心只結束那支程式，系統照常運作。

## 練習題

- [ ] 加一個計數器：`fs_write_file` 被呼叫幾次，顯示在「檔案系統」那一層
- [ ] 在核心加一個 `STATS` 指令，直接在 MYDOS 裡印出上一個指令的數字（本機版也看得到）
- [ ] 替 `DIR` 加磁區快取，比較前後「讀了幾個磁區」
- [ ] 進階：把每個系統呼叫的編號也記下來，在解說視窗畫成長條圖
