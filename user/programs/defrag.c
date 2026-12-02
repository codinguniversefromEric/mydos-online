// DEFRAG.EXE：MYDOS 原創益智遊戲 — 磁碟重組
//
// 畫面是一張磁碟的 cluster 地圖。每個字母是一個檔案的一塊資料，同一個檔案被打散在磁碟各處。
// 你的工作：在步數限制內，把每個檔案的所有區塊搬成「連在一起」的一段
// （照磁碟順序，由左到右、由上到下，換行也算連續）。
//
//   方向鍵      移動游標
//   空白／Enter 拿起一塊 → 移到空的 cluster 再按一次放下（算一步）
//   U           復原上一步（步數也還回來）
//   R           重來這一關      Esc 放下手上的區塊      Q 離開
//   XX          壞軌，不能放東西，檔案也不能跨過它
//
// 關卡怎麼保證有解：先擺好一個「已經重組好」的磁碟，再隨機打散 k 步；
// 把打散的步驟倒著做一遍就能還原，所以 k 步內一定解得開。步數上限給 k + 2。
// 一共 10 關，越後面檔案越多、打得越散、壞軌越多。
#include "../lib/mydos.h"

#define GW     16              // 地圖寬（cluster）
#define GH     10              // 地圖高
#define N      (GW * GH)
#define OX     4
#define OY     4
#define LEVELS 10

#define FREE   0
#define BAD    -1              // 壞軌；1..7 是檔案

static const uint32_t file_color[8] = {
    0, 0x55FFFF, 0xFFFF55, 0xFF55FF, 0x55FF55, 0xFFA040, 0x9090FF, 0xFF6060,
};

static int disk[N];
static int nfiles, fsize[8];
static int level, moves, limit, total;
static int cur, held;                           // 游標位置；拿在手上的區塊位置（-1 = 沒有）
static int hist_from[64], hist_to[64], nhist;   // 復原用
static int start_disk[N];                       // 這一關的初始狀態（R 重來用）

static int is_contig(int f) {
    int lo = N, hi = -1, cnt = 0;
    for (int i = 0; i < N; i++)
        if (disk[i] == f) { if (i < lo) lo = i; if (i > hi) hi = i; cnt++; }
    return cnt && hi - lo + 1 == cnt;          // 中間沒有別的東西（壞軌、空格、別的檔案）
}

static int fragmented(void) {
    int n = 0;
    for (int f = 1; f <= nfiles; f++) if (!is_contig(f)) n++;
    return n;
}

static void draw_cell(int i) {
    int f = disk[i];
    char s[4] = { ' ', ' ', ' ', 0 };
    uint32_t fg, bg;
    if (f == BAD)       { s[0] = 'X'; s[1] = 'X'; fg = 0xFFFFFF; bg = 0x700000; }
    else if (f == FREE) { s[1] = '.'; fg = 0x506070; bg = 0x101820; }
    else {
        s[1] = (char)('A' + f - 1);
        fg = 0x000000;
        bg = file_color[f];
        if (!is_contig(f)) s[0] = '~';          // 還是碎的：左邊加波浪
    }
    if (i == held) { fg = file_color[f]; bg = 0xFFFFFF; fg = 0x000000; s[0] = '*'; }
    if (i == cur)  { s[0] = '['; s[2] = ']'; if (f == FREE || f == BAD) fg = 0xFFFFFF; }
    color(fg, bg);
    gotoxy(OX + (i % GW) * 3, OY + i / GW);
    print(s);
}

static void draw_status(void) {
    int sx = OX + GW * 3 + 4;
    color(0xFFFFFF, 0x000000);
    gotoxy(sx, OY);     printf("LEVEL %2d / %d", level, LEVELS);
    gotoxy(sx, OY + 1); printf("MOVES %2d / %-2d", moves, limit);
    gotoxy(sx, OY + 2); printf("SCORE %-6d", total);
    gotoxy(sx, OY + 4); color(0xC0C0C0, 0); print("FILE  SIZE  STATE");
    for (int f = 1; f <= 7; f++) {
        gotoxy(sx, OY + 4 + f);
        if (f > nfiles) { color(0, 0); print("                 "); continue; }
        color(0x000000, file_color[f]); printf(" %c ", 'A' + f - 1);
        int ok = is_contig(f);
        color(ok ? 0x55FF55 : 0xFF8080, 0);
        printf("   %d    %s", fsize[f], ok ? "OK  " : "FRAG");
    }
}

static void draw_all(void) {
    for (int i = 0; i < N; i++) draw_cell(i);
    draw_status();
}

static void message(const char *s, uint32_t fg) {
    color(fg, 0);
    gotoxy(OX, OY + GH + 1);
    printf("%-72s", s);
}

static void frame(void) {
    color(0xC0C0C0, 0);
    cls();
    color(0x000000, 0x00AAAA);
    gotoxy(0, 0);
    print(" DEFRAG - Drive C: cluster map                                   MYDOS original ");
    color(0xC0C0C0, 0);
    gotoxy(OX, 2);
    print("Make every file one unbroken run of clusters (left to right, row by row).");
    color(0x808080, 0);
    gotoxy(OX, OY + GH + 3); print("Arrows move   Space/Enter pick up / put down   U undo   R restart level");
    gotoxy(OX, OY + GH + 4); print("Esc drop held block   Q quit      ~A = still fragmented   XX = bad sector");
}

// 產生關卡：先擺好、再打散
static void make_level(void) {
    for (;;) {
        for (int i = 0; i < N; i++) disk[i] = FREE;
        nfiles = level + 1 < 7 ? level + 1 : 7;
        int bad = level - 1 < 6 ? level - 1 : 6;
        for (int b = 0; b < bad; b++) disk[rand() % N] = BAD;

        // 每個檔案找一段夠長、沒有壞軌、沒人用的連續空間
        int ok = 1;
        for (int f = 1; f <= nfiles && ok; f++) {
            fsize[f] = 3 + rand() % (level < 4 ? 3 : 5);
            int tries = 0, placed = 0;
            while (!placed && tries++ < 500) {
                int s = rand() % (N - fsize[f]), free_run = 1;
                for (int k = 0; k < fsize[f]; k++) if (disk[s + k] != FREE) free_run = 0;
                if (free_run) { for (int k = 0; k < fsize[f]; k++) disk[s + k] = f; placed = 1; }
            }
            ok = placed;
        }
        if (!ok) continue;

        // 打散：k 次「隨機挑一塊檔案區塊，搬到隨機的空格」
        int k = 3 + level * 2;
        if (k > 24) k = 24;
        for (int m = 0; m < k; m++) {
            int from, to;
            do from = rand() % N; while (disk[from] <= 0);
            do to = rand() % N; while (disk[to] != FREE);
            disk[to] = disk[from];
            disk[from] = FREE;
        }
        if (fragmented() < (nfiles + 1) / 2) continue;   // 打得不夠散就重來
        limit = k + 2;
        break;
    }
    for (int i = 0; i < N; i++) start_disk[i] = disk[i];
    moves = 0; nhist = 0; held = -1; cur = 0;
}

static void restart_level(void) {
    for (int i = 0; i < N; i++) disk[i] = start_disk[i];
    moves = 0; nhist = 0; held = -1;
}

int main(void) {
    srand((uint32_t)ticks());
again:
    level = 1; total = 0;
    frame();

    for (; level <= LEVELS; level++) {
        make_level();
        draw_all();
        message("Pick up a block with Space, move to a free cluster, press Space again.", 0xC0C0C0);

        for (;;) {
            if (fragmented() == 0) break;                       // 過關
            if (moves >= limit) {                               // 步數用完
                message("Out of moves!  R = retry this level (score kept), Q = give up", 0xFF5555);
                int k;
                do k = getkey(); while (k != 'r' && k != 'R' && k != 'q' && k != 'Q' && k != KEY_ESC);
                if (k == 'r' || k == 'R') { restart_level(); draw_all(); message("Level restarted.", 0xC0C0C0); continue; }
                goto game_over;
            }
            int k = getkey(), old = cur;
            if (k == 'q' || k == 'Q') goto game_over;
            if (k == KEY_LEFT  && cur % GW > 0)      cur--;
            if (k == KEY_RIGHT && cur % GW < GW - 1) cur++;
            if (k == KEY_UP    && cur >= GW)         cur -= GW;
            if (k == KEY_DOWN  && cur < N - GW)      cur += GW;
            if (cur != old) { draw_cell(old); draw_cell(cur); continue; }

            if (k == KEY_ESC && held >= 0) { int h = held; held = -1; draw_cell(h); message("", 0); continue; }
            if (k == 'r' || k == 'R') { restart_level(); draw_all(); message("Level restarted.", 0xC0C0C0); continue; }
            if ((k == 'u' || k == 'U') && nhist > 0 && held < 0) {
                nhist--;
                int from = hist_from[nhist], to = hist_to[nhist];
                disk[from] = disk[to]; disk[to] = FREE; moves--;
                draw_all();
                message("Undone.", 0xC0C0C0);
                continue;
            }
            if (k == ' ' || k == '\n') {
                if (held < 0) {
                    if (disk[cur] > 0) { held = cur; draw_cell(cur); message("Now move to a free cluster and press Space.", 0xC0C0C0); }
                    else message(disk[cur] == BAD ? "That is a bad sector." : "Nothing to pick up here.", 0xFFFF55);
                } else if (cur == held) {
                    held = -1; draw_cell(cur); message("", 0);
                } else if (disk[cur] == FREE) {
                    disk[cur] = disk[held]; disk[held] = FREE;
                    hist_from[nhist] = held; hist_to[nhist] = cur; nhist++;
                    held = -1; moves++;
                    draw_all();
                    message("", 0);
                } else {
                    message("You can only put a block on a free cluster ( . ).", 0xFFFF55);
                }
            }
        }

        int gained = 100 * level + 20 * (limit - moves);
        total += gained;
        draw_status();
        char s[80];
        snprintf(s, sizeof(s), "Level %d optimized! +%d points. Press any key...", level, gained);
        message(s, 0x55FF55);
        sleep(300);
        while (pollkey() >= 0) {}
        getkey();
    }

    // 十關全過
    color(0x000000, 0x55FF55);
    gotoxy(OX, OY + GH + 1);
    printf(" DRIVE C: FULLY OPTIMIZED - %d points ", total);
    color(0xC0C0C0, 0);
    printf("%-30s", "");
    goto finish;

game_over:
    color(0xFFFFFF, 0xAA0000);
    gotoxy(OX, OY + GH + 1);
    printf(" DEFRAG STOPPED at level %d - %d points ", level, total);
    color(0xC0C0C0, 0);
    printf("%-30s", "");
finish:
    sleep(400);
    while (pollkey() >= 0) {}
    color(0xC0C0C0, 0);
    gotoxy(OX, OY + GH + 3); printf("%-74s", "");
    gotoxy(OX, OY + GH + 4); printf("%-74s", "");
    gotoxy(OX, OY + GH + 3);
    ask_online_score("DEFRAG", total);
    gotoxy(OX, OY + GH + 5);
    print("R = defrag a new disk, any other key = exit");
    {
        int k = getkey();
        if (k == 'r' || k == 'R') goto again;
    }
    color(0xC0C0C0, 0);
    cls();
    printf("DEFRAG: %d points, reached level %d.\n", total, level > LEVELS ? LEVELS : level);
    return 0;
}
