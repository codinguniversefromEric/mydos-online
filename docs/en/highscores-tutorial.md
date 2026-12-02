# MYDOS Tutorial: Online High Scores

[中文](../highscores-tutorial.md) | **English**

## Goal and result

After a game of SNAKE, BLOCKS, 2048, CODEWORD or DEFRAG, type your name to get onto a board shared by every visitor:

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

The web desktop gains a High Scores window with one tab per game, updated as scores arrive. The local version asks for a name too, but nothing receives it, so the score isn't sent anywhere.

## How it works

It's the same trick as the guestbook, plus one new system call so ring 3 games can use it:

```text
game (ring 3)  submit_score("2048", "Ada", 3120)
     │ int 0x80, SYS_SCORE = 17
     ▼
kernel sys_score(): check pointers, keep only printable characters, turn ; into _, check the score range
     │ serial port sends ESC ] 7777 ; SCORE ; 2048 ; Ada ; 3120 BEL
     ▼
web index.html: xterm's OSC handler intercepts → Scores.submit() → POST to Supabase
```

Reading works like the guestbook too: before boot, `scores.js` fetches each game's top 10 and writes them in place into an 8 KB reserved file in the disk image, `C:\GUEST\SCORES.TXT`. `SCORES` is just a batch file (`C:\BIN\SCORES.BAT`) containing `TYPE \GUEST\SCORES.TXT`.

**Why a new system call instead of letting the game `print` the OSC itself?** Whatever a game prints is also drawn on the local screen, and the MYDOS terminal doesn't understand OSC, so it would show a pile of garbage. Leaving it to the kernel means it goes only to the serial port, and the kernel can clean up the name first: nothing a user program sends can be trusted.

## A shared helper

Every game calls `ask_online_score(game, score)` from the library:

1. If the score is 0, don't ask.
2. Flush keys pressed during the game first (otherwise arrow keys end up in the name).
3. Ask for a name with `readline`; pressing Enter alone skips.
4. Call `submit_score`.

People often quit 2048 halfway with Q, so it also asks on quit — unless it already asked when the board ran out of moves.

## Anti-cheating? Honestly: it can't be done here

The key on the web page is public, so anyone can call the Supabase API directly with a made-up score. Real anti-cheating would need the server to replay the whole game, which is far too heavy for a fun leaderboard. So the protections here only aim to make messing around pointless:

| Protection | How |
| --- | --- |
| Impossible scores | Table checks: SNAKE at most 3840 (24×16 cells, 10 points per fruit), 2048 at most 4 million, BLOCKS at most 10 million, CODEWORD at most 1200 (solved on the first try), DEFRAG at most 12000 |
| Stuffing extra columns | Column privileges only allow `game`, `name`, `score`; the database sets the time; no updates, no deletes |
| Names carrying escapes or HTML | The kernel filters first; only ASCII goes into `SCORES.TXT`; the page window uses `textContent` |
| Flooding | At most 30 entries per minute site-wide; the page sends at most once every 10 seconds |

If you see an absurd score, delete it in Supabase under **Table Editor → scores**.

## Setup

In Supabase's **SQL Editor**, paste `docs/sql/scores.sql` and click **Run**. If you already ran an older version, run `docs/sql/scores-add-defrag.sql` instead so the board accepts DEFRAG. It shares the guestbook's project and `guestbook-config.js`, so no other settings change.

## Exercises

- [ ] Put MINES on the board too: it's ranked by seconds, lower is better, so the table check and sort order must go from small to large
- [ ] Add a "this week" tab (hint: `created_at=gte.` plus the time one week ago)
- [ ] Have the page send the rank back to MYDOS, so the game-over screen can say "you're #3"
- [ ] Advanced: server-side verification — the game sends its random seed and key log, and a Supabase Edge Function replays it to confirm the score
