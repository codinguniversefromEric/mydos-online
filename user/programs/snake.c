// SNAKE.EXE：貪食蛇。方向鍵或 WASD 移動，P 暫停，Q／Esc 離開。
// 每吃一顆果子身體變長、速度變快；最高分存在 C:\SNAKE.HI。
#include "../lib/mydos.h"

#define W  24                 // 場地寬（格）；一格畫成 2 個字元寬，看起來比較方
#define H  16                 // 場地高
#define OX 2                  // 場地左上角在螢幕上的位置
#define OY 3

static unsigned char occ[H][W];       // 1 = 蛇的身體佔據
static int bx[W * H], by[W * H];      // 環狀陣列：蛇身每一節的座標
static int head, len;
static int fx, fy;                    // 果子

static void cell(int x, int y, uint32_t bg, const char *s) {
    color(C_WHITE, bg);
    gotoxy(OX + 1 + x * 2, OY + 1 + y);
    print(s);
}

static void border(void) {
    color(C_GRAY, C_DGRAY);
    for (int x = 0; x < W * 2 + 2; x++) {
        gotoxy(OX + x, OY);         print(" ");
        gotoxy(OX + x, OY + H + 1); print(" ");
    }
    for (int y = 0; y <= H + 1; y++) {
        gotoxy(OX, OY + y);             print(" ");
        gotoxy(OX + W * 2 + 1, OY + y); print(" ");
    }
}

static int read_best(void) {
    char buf[16] = {0};
    int fd = open("\\SNAKE.HI", MYDOS_O_READ);
    if (fd < 0) return 0;
    read(fd, buf, sizeof(buf) - 1);
    close(fd);
    return atoi(buf);
}

static void save_best(int v) {
    char buf[16];
    int n = snprintf(buf, sizeof(buf), "%d\n", v);
    int fd = open("\\SNAKE.HI", MYDOS_O_WRITE);
    if (fd < 0) return;
    write(fd, buf, n);
    close(fd);
}

static void status(int score, int best, const char *msg) {
    color(C_YELLOW, C_BLACK);
    gotoxy(OX, 1);
    printf("SNAKE   Score %-5d Best %-5d  %-22s", score, best, msg);
}

static void place_food(void) {
    do { fx = rand() % W; fy = rand() % H; } while (occ[fy][fx]);
    cell(fx, fy, C_RED, "<>");
}

int main(void) {
    srand((uint32_t)ticks());
    int best = read_best();
    cls();

again:
    color(C_GRAY, C_BLACK);
    cls();
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) occ[y][x] = 0;
    border();
    color(C_GRAY, C_BLACK);
    gotoxy(OX, OY + H + 3);
    print("Arrows/WASD move   P pause   Q quit");

    // 一開始 4 節，在中間往右走
    len = 4; head = len - 1;
    for (int i = 0; i < len; i++) {
        bx[i] = W / 2 - len + 1 + i; by[i] = H / 2;
        occ[by[i]][bx[i]] = 1;
        cell(bx[i], by[i], i == head ? C_YELLOW : C_GREEN, "  ");
    }
    int dx = 1, dy = 0, score = 0, delay = 150;
    place_food();
    status(score, best, "");

    for (;;) {
        // 1. 讀這段時間按的所有鍵（只看最後一個有效方向，避免一次轉兩次彎撞到自己）
        int k, ndx = dx, ndy = dy;
        while ((k = pollkey()) >= 0) {
            if (k == 'q' || k == 'Q' || k == KEY_ESC) goto quit;
            if (k == 'p' || k == 'P') {
                status(score, best, "PAUSED - any key");
                getkey();
                status(score, best, "");
            }
            if ((k == KEY_UP    || k == 'w' || k == 'W') && dy == 0) { ndx = 0;  ndy = -1; }
            if ((k == KEY_DOWN  || k == 's' || k == 'S') && dy == 0) { ndx = 0;  ndy = 1;  }
            if ((k == KEY_LEFT  || k == 'a' || k == 'A') && dx == 0) { ndx = -1; ndy = 0;  }
            if ((k == KEY_RIGHT || k == 'd' || k == 'D') && dx == 0) { ndx = 1;  ndy = 0;  }
        }
        dx = ndx; dy = ndy;

        // 2. 算出新的頭
        int nx = bx[head] + dx, ny = by[head] + dy;
        int eat = (nx == fx && ny == fy);
        int tail = (head - len + 1 + W * H) % (W * H);
        // 撞牆，或撞到自己（尾巴這一步會移走，所以撞尾巴不算）
        if (nx < 0 || nx >= W || ny < 0 || ny >= H ||
            (occ[ny][nx] && !(nx == bx[tail] && ny == by[tail] && !eat)))
            break;

        // 3. 沒吃到就把尾巴收回來
        if (!eat) {
            occ[by[tail]][bx[tail]] = 0;
            cell(bx[tail], by[tail], C_BLACK, "  ");
        } else {
            len++;
            score += 10;
            if (delay > 60) delay -= 6;     // 越吃越快
        }
        cell(bx[head], by[head], C_GREEN, "  ");     // 舊的頭變成身體
        head = (head + 1) % (W * H);
        bx[head] = nx; by[head] = ny;
        occ[ny][nx] = 1;
        cell(nx, ny, C_YELLOW, "  ");
        if (eat) {
            if (len == W * H) break;            // 填滿整個場地：贏了
            place_food();
            status(score, best, "");
        }
        gotoxy(0, OY + H + 4);                  // 游標停在不礙眼的地方
        sleep(delay);
    }

    // 遊戲結束
    if (score > best) { best = score; save_best(best); }
    status(score, best, score == best && score ? "NEW HIGH SCORE!" : "GAME OVER");
    color(C_WHITE, C_RED);
    gotoxy(OX + W - 9, OY + H / 2);
    print("  GAME OVER  ");
    sleep(500);
    while (pollkey() >= 0) {}                     // 丟掉撞牆時還按著的鍵
    color(C_GRAY, C_BLACK);                       // 清空之後才顯示提示：看到提示時按的鍵一定收得到
    gotoxy(OX, OY + H + 3);
    ask_online_score("SNAKE", score);
    gotoxy(OX, OY + H + 4);
    print("Press R to play again, any other key to quit");
    int k = getkey();
    if (k == 'r' || k == 'R') goto again;
quit:
    color(C_GRAY, C_BLACK);
    cls();
    printf("Thanks for playing SNAKE! Score %d, best %d.\n", score, best);
    return 0;
}
