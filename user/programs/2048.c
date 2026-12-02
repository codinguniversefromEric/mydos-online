// 2048.EXE：滑動合併數字。方向鍵／WASD 把所有方塊往一邊推，
// 一樣的數字撞在一起就合併。湊出 2048 就贏了（可以繼續玩）。Q／Esc 離開。
#include "../lib/mydos.h"

#define N  4
#define CW 8            // 一格的寬（字元）
#define CH 3            // 一格的高（行）
#define OX 4
#define OY 4

static int g[N][N], score, best, reached, asked;

// MYDOS 自己的配色：DOS 16 色調色盤，從冷色一路走到熱色，越大越亮。
// 每格的最後一行用暗一階的顏色，做出 Win95 按鈕那種立體感。
static int tile_level(int v) { int n = 0; while (v > 1) { v >>= 1; n++; } return n; }   // 2→1, 4→2 …

static uint32_t tile_bg(int v) {
    static const uint32_t pal[12] = {
        0x202040,                                   // 空格：深藍灰
        0x0000AA, 0x0055AA, 0x00AAAA, 0x00AA55,     // 2 4 8 16：藍 → 青 → 綠
        0x55AA00, 0xAAAA00, 0xAA5500, 0xAA0000,     // 32 64 128 256：黃綠 → 黃 → 褐 → 紅
        0xAA00AA, 0xFF55FF, 0xFFFFFF,               // 512 1024 2048+：紫 → 粉紅 → 白
    };
    int n = tile_level(v);
    return pal[n > 11 ? 11 : n];
}

static uint32_t darker(uint32_t c) { return (c >> 1) & 0x7F7F7F; }

static void draw(void) {
    char line[CW + 1];
    for (int r = 0; r < N; r++)
        for (int c = 0; c < N; c++) {
            int v = g[r][c];
            uint32_t bg = tile_bg(v);
            uint32_t fg = (tile_level(v) >= 10) ? C_BLACK : C_WHITE;
            for (int k = 0; k < CH; k++) {
                memset(line, ' ', CW);                       // 先填滿空白
                line[CW] = 0;
                if (k == CH / 2 && v) {                      // 中間那行放數字，置中
                    char num[8];
                    int n = snprintf(num, sizeof(num), "%d", v);
                    memcpy(line + (CW - n) / 2, num, n);
                } else if (k == 0 && v) {
                    line[0] = '*';                           // 左上角小星號
                }
                color(fg, k == CH - 1 ? darker(bg) : bg);
                gotoxy(OX + c * (CW + 1), OY + r * (CH + 1) + k);
                print(line);
            }
        }
    color(0x55FFFF, C_BLACK);
    gotoxy(OX, 1);
    printf("2048 :: MYDOS edition   SCORE %-7d  TOP %-7d", score, best);
    gotoxy(0, OY + N * (CH + 1) + 2);
}

static int empty_count(void) {
    int n = 0;
    for (int r = 0; r < N; r++) for (int c = 0; c < N; c++) if (!g[r][c]) n++;
    return n;
}

static void add_tile(void) {
    int n = empty_count();
    if (!n) return;
    int pick = rand() % n;
    for (int r = 0; r < N; r++)
        for (int c = 0; c < N; c++)
            if (!g[r][c] && pick-- == 0) { g[r][c] = (rand() % 10 == 0) ? 4 : 2; return; }
}

// 把一列往左推並合併；回傳有沒有動
static int slide_row(int *a) {
    int out[N] = {0}, n = 0, moved = 0;
    for (int i = 0; i < N; i++) {
        if (!a[i]) continue;
        if (n && out[n - 1] == a[i] && !(out[n - 1] & 1)) {   // 用最低位元標記「這格剛合併過」
            out[n - 1] = a[i] * 2 + 1;
            score += a[i] * 2;
        } else {
            out[n++] = a[i];
        }
    }
    for (int i = 0; i < N; i++) {
        int v = out[i] & ~1;                  // 清掉合併標記
        if (v != a[i]) moved = 1;
        a[i] = v;
    }
    return moved;
}

// 方向：0 左 1 右 2 上 3 下。先把那一排取出成「往左推」的形式，推完再放回去
static int move(int dir) {
    int moved = 0;
    for (int i = 0; i < N; i++) {
        int a[N];
        for (int j = 0; j < N; j++) {
            int r = (dir < 2) ? i : (dir == 2 ? j : N - 1 - j);
            int c = (dir < 2) ? (dir == 0 ? j : N - 1 - j) : i;
            a[j] = g[r][c];
        }
        moved |= slide_row(a);
        for (int j = 0; j < N; j++) {
            int r = (dir < 2) ? i : (dir == 2 ? j : N - 1 - j);
            int c = (dir < 2) ? (dir == 0 ? j : N - 1 - j) : i;
            g[r][c] = a[j];
        }
    }
    return moved;
}

static int can_move(void) {
    if (empty_count()) return 1;
    for (int r = 0; r < N; r++)
        for (int c = 0; c < N; c++) {
            if (c + 1 < N && g[r][c] == g[r][c + 1]) return 1;
            if (r + 1 < N && g[r][c] == g[r + 1][c]) return 1;
        }
    return 0;
}

static void message(const char *s, uint32_t fg) {
    color(fg, C_BLACK);
    gotoxy(OX, 2);
    printf("%-36s", s);
}

int main(void) {
    srand((uint32_t)ticks());
again:
    for (int r = 0; r < N; r++) for (int c = 0; c < N; c++) g[r][c] = 0;
    score = 0; reached = 0; asked = 0;
    color(C_GRAY, C_BLACK);
    cls();
    gotoxy(OX, OY + N * (CH + 1));
    print("Arrows/WASD slide   R restart   Q quit");
    add_tile(); add_tile();
    message("Arrows push every tile. Twins merge.", C_GRAY);
    draw();

    for (;;) {
        int k = getkey(), dir = -1;
        if (k == 'q' || k == 'Q' || k == KEY_ESC) break;
        if (k == 'r' || k == 'R') goto again;
        if (k == KEY_LEFT  || k == 'a' || k == 'A') dir = 0;
        if (k == KEY_RIGHT || k == 'd' || k == 'D') dir = 1;
        if (k == KEY_UP    || k == 'w' || k == 'W') dir = 2;
        if (k == KEY_DOWN  || k == 's' || k == 'S') dir = 3;
        if (dir < 0 || !move(dir)) continue;
        add_tile();
        if (score > best) best = score;
        for (int r = 0; r < N; r++)
            for (int c = 0; c < N; c++)
                if (g[r][c] >= 2048 && !reached) { reached = 1; message("2048 reached. Keep pushing?", C_GREEN); }
        draw();
        if (!can_move()) {
            message("No more moves.", C_RED);
            color(C_GRAY, C_BLACK);
            gotoxy(OX, OY + N * (CH + 1) + 1);
            ask_online_score("2048", score);
            asked = 1;                               // 已經問過了，離開時不要再問一次
            message("R to restart, Q to quit", C_RED);
            for (;;) {
                k = getkey();
                if (k == 'r' || k == 'R') goto again;
                if (k == 'q' || k == 'Q' || k == KEY_ESC) goto quit;
            }
        }
    }
quit:
    color(C_GRAY, C_BLACK);
    cls();
    printf("Thanks for playing 2048! Score %d, best %d.\n", score, best);
    if (!asked) ask_online_score("2048", score); // 2048 常常玩到一半就離開，離開時也可以上榜
    return 0;
}
