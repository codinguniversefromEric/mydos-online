# MYDOS 教學：線上排行榜

**中文** | [English](en/highscores-tutorial.md)

## 目標與成果

SNAKE、BLOCKS、2048、CODEWORD、DEFRAG 玩完後，輸入名字就能登上所有訪客共用的排行榜：

```text
Thanks for playing 2048! Score 3120, best 3120.
Online high scores (web version) - your name, Enter to skip: Ada
Sent! Open the High Scores window on the web page.

C:\>SCORES
MYDOS HIGH SCORES - finish a game on the web version to get listed
==================================================================

SNAKE
   1. Ada                   380
...
```

網頁桌面上多了「排行榜」視窗，每款遊戲一個分頁，名次即時更新。本機版也會問名字，但沒有網頁接收，所以分數不會送出去。

## 怎麼運作

跟留言簿是同一個技巧，只是多了一個系統呼叫，讓 ring 3 的遊戲也能用：

```text
遊戲（ring 3）  submit_score("2048", "Ada", 3120)
     │ int 0x80，SYS_SCORE = 17
     ▼
核心 sys_score()：檢查指標、只留可印字元、把 ; 換成 _、檢查分數範圍
     │ 序列埠送出 ESC ] 7777 ; SCORE ; 2048 ; Ada ; 3120 BEL
     ▼
網頁 index.html：xterm 的 OSC handler 攔截 → Scores.submit() → POST 到 Supabase
```

讀取方向也跟留言簿一樣：開機前 `scores.js` 抓每款遊戲的前 10 名，就地寫進磁碟映像裡 8 KB 的預留檔 `C:\GUEST\SCORES.TXT`。`SCORES` 只是一個批次檔（`C:\BIN\SCORES.BAT`），內容就是 `TYPE \GUEST\SCORES.TXT`。

**為什麼要新的系統呼叫，不讓遊戲自己 `print` 那串 OSC？** 遊戲印的字會同時畫在本機的畫面上，而 MYDOS 的終端機不認得 OSC，會印出一堆亂碼。交給核心，就能只送到序列埠，而且核心可以先把名字過濾乾淨：使用者程式送什麼都不能信。

## 共用的小函式

每款遊戲都呼叫函式庫裡的 `ask_online_score(game, score)`：

1. 分數是 0 就不問。
2. 先清掉遊戲中多按的鍵（不然方向鍵會變成名字的一部分）。
3. 用 `readline` 問名字，直接按 Enter 就跳過。
4. 呼叫 `submit_score`。

2048 常常玩到一半就按 Q 離開，所以離開時也會問；已經在「沒有步可以走」時問過，就不再問第二次。

## 防作弊？誠實地說：防不了

網頁上的金鑰是公開的，任何人都可以直接呼叫 Supabase API，送一個自己編的分數。真正防作弊要讓伺服器重播整場遊戲，對一個好玩的排行榜來說太重了。所以這裡只做「讓亂來變得沒意義」的防護：

| 防護 | 做法 |
| --- | --- |
| 不可能的分數 | 資料表 check：SNAKE 最多 3840（24×16 格，每個水果 10 分）、2048 最多 400 萬、BLOCKS 最多 1000 萬、CODEWORD 最多 1200（第 1 次就猜中）、DEFRAG 最多 12000 |
| 亂塞欄位 | 欄位權限只開 `game`、`name`、`score`；時間由資料庫決定；不能改、不能刪 |
| 名字夾帶跳脫碼或 HTML | 核心先過濾一次；寫進 `SCORES.TXT` 只留 ASCII；網頁視窗用 `textContent` |
| 洗版 | 全站每分鐘最多 30 筆；網頁端每 10 秒最多送一次 |

看到離譜的分數，到 Supabase 的 **Table Editor → scores** 刪掉就好。

## 設定

在 Supabase 的 **SQL Editor** 貼上 `docs/sql/scores.sql` 按 **Run**。已經跑過舊版的人，改跑 `docs/sql/scores-add-defrag.sql`，讓排行榜接受 DEFRAG。跟留言簿共用同一個專案和同一份 `guestbook-config.js`，不用改任何設定。

## 練習題

- [ ] MINES 也上榜：它比的是秒數，越少越好，資料表和排序都要改成由小到大
- [ ] 排行榜加上「本週」分頁（提示：`created_at=gte.` 加一週前的時間）
- [ ] 讓網頁把名次回傳給 MYDOS，遊戲結束畫面直接顯示「你是第 3 名」
- [ ] 進階：伺服器端驗證，遊戲送出亂數種子和按鍵紀錄，用 Supabase Edge Function 重播一次確認分數
