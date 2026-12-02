// 2048.EXE：滑動合併數字。方向鍵／WASD 把所有方塊往一邊推，
// 一樣的數字撞在一起就合併。湊出 2048 就贏了（可以繼續玩）。Q／Esc 離開。
#include "../lib/mydos.h"

#define N  4
#define CW 8            // 一格的寬（字元）
#define CH 3            // 一格的高（行）
#define OX 4
#define OY 4

static int g[N][N], score, best, reached;

static uint32_t tile_bg(int v) {
    switch (v) {
    case 0:    return 0x3A3A3A;
    case 2:    return 0xEEE4DA;
    case 4:    return 0xEDE0C8;
    case 8:    return 0xF2B179;
    case 16:   return 0xF59563;
    case 32:   return 0xF67C5F;
    case 64:   return 0xF65E3B;
    case 128:  return 0xEDCF72;
    case 256:  return 0xEDCC61;
    case 512:  return 0xEDC850;
    case 1024: return 0xEDC53F;
    default:   return 0xEDC22E;
    }
}

static void draw(void) {
    char line[CW + 1];
    for (int r = 0; r < N; r++)
        for (int c = 0; c < N; c++) {
            int v = g[r][c];
            color(v <= 4 ? 0x776E65 : C_WHITE, tile_bg(v));
            for (int k = 0; k < CH; k++) {
                memset(line, ' ', CW);                       // 先填滿空白
                line[CW] = 0;
                if (k == CH / 2 && v) {                      // 中間那行放數字，置中
                    char num[8];
                    int n = snprintf(num, sizeof(num), "%d", v);
                    memcpy(line + (CW - n) / 2, num, n);
                }
                gotoxy(OX + c * (CW + 1), OY + r * (CH + 1) + k);
                print(line);
            }
        }
    color(C_YELLOW, C_BLACK);
    gotoxy(OX, 1);
    printf("2048     Score %-7d Best %-7d", score, best);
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
    score = 0; reached = 0;
    color(C_GRAY, C_BLACK);
    cls();
    gotoxy(OX, OY + N * (CH + 1));
    print("Arrows/WASD slide   R restart   Q quit");
    add_tile(); add_tile();
    message("Join the numbers to get 2048!", C_GRAY);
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
                if (g[r][c] >= 2048 && !reached) { reached = 1; message("YOU MADE 2048! Keep going?", C_GREEN); }
        draw();
        if (!can_move()) {
            message("No more moves. R to restart, Q to quit", C_RED);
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
    return 0;
}
