// MINES.EXE：踩地雷。
//   MINES     初級 9×9、10 顆雷
//   MINES 2   中級 16×16、40 顆雷
// 方向鍵／WASD 移動，空白鍵或 Enter 翻開，F 插旗，Q／Esc 離開。第一下保證不會踩到雷。
#include "../lib/mydos.h"

#define MAXW 16
#define MAXH 16
#define OX 3
#define OY 4

static int W, H, MINES;
static unsigned char mine[MAXH][MAXW], open_[MAXH][MAXW], flag[MAXH][MAXW], near_[MAXH][MAXW];
static int cx, cy, opened, flags, placed, dead, won;
static uint64_t start_ms;

// Win95 踩地雷的數字顏色
static const uint32_t numcol[9] = {
    0, 0x5555FF, 0x00AA00, 0xFF5555, 0x0000AA, 0xAA0000, 0x00AAAA, 0x000000, 0x808080,
};

static void draw_cell(int x, int y) {
    int cur = (x == cx && y == cy);
    uint32_t fg = C_BLACK, bg;
    char s[3] = "  ";
    if (!open_[y][x]) {
        bg = 0x9A9A9A;                               // 還沒翻開：凸起的灰色
        if (flag[y][x]) { s[0] = '!'; s[1] = '>'; fg = 0xCC0000; }
        if (dead && mine[y][x] && !flag[y][x]) { s[0] = '*'; s[1] = '*'; fg = C_BLACK; }
    } else if (mine[y][x]) {
        bg = 0xFF3333; s[0] = '*'; s[1] = '*';      // 踩到的那顆
    } else {
        bg = 0xD8D8D8;                               // 翻開：淺灰
        if (near_[y][x]) { s[0] = ' '; s[1] = '0' + near_[y][x]; fg = numcol[near_[y][x]]; }
    }
    if (cur && !dead && !won) bg = 0xFFFF55;          // 游標所在的格子：黃色
    color(fg, bg);
    gotoxy(OX + x * 2, OY + y);
    print(s);
}

static void draw_all(void) {
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) draw_cell(x, y);
}

static void status(const char *msg) {
    int secs = placed ? (int)((ticks() - start_ms) / 1000) : 0;
    color(C_YELLOW, C_BLACK);
    gotoxy(OX, 1);
    printf("MINES  %dx%d   Mines left %-3d  Time %-4d", W, H, MINES - flags, secs);
    gotoxy(OX, 2);
    color(won ? C_GREEN : dead ? C_RED : C_GRAY, C_BLACK);
    printf("%-40s", msg);
}

// 第一下才埋雷，避開點下去的那格和它的鄰居
static void place_mines(int sx, int sy) {
    int n = 0;
    while (n < MINES) {
        int x = rand() % W, y = rand() % H;
        if (mine[y][x] || (x >= sx - 1 && x <= sx + 1 && y >= sy - 1 && y <= sy + 1)) continue;
        mine[y][x] = 1;
        n++;
    }
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int c = 0;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    int xx = x + dx, yy = y + dy;
                    if (xx >= 0 && xx < W && yy >= 0 && yy < H && mine[yy][xx]) c++;
                }
            near_[y][x] = c;
        }
    placed = 1;
    start_ms = ticks();
}

// 翻開一格；是 0 的話用堆疊往外展開（不用遞迴，免得堆疊太深）
// 每個打開的空白格最多推 8 個鄰居，所以堆疊要留 8 倍空間
static int stk[MAXW * MAXH * 8 * 2 + 2];
static void reveal(int x, int y) {
    int sp = 0;
    stk[sp++] = x; stk[sp++] = y;
    while (sp) {
        int py = stk[--sp], px = stk[--sp];
        if (open_[py][px] || flag[py][px]) continue;
        open_[py][px] = 1;
        opened++;
        draw_cell(px, py);
        if (mine[py][px]) { dead = 1; return; }
        if (near_[py][px]) continue;
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                int xx = px + dx, yy = py + dy;
                if (xx >= 0 && xx < W && yy >= 0 && yy < H && !open_[yy][xx] && !flag[yy][xx]) {
                    stk[sp++] = xx; stk[sp++] = yy;
                }
            }
    }
}

int main(int argc, char **argv) {
    W = H = 9; MINES = 10;
    if (argc > 1 && argv[1][0] == '2') { W = H = 16; MINES = 40; }
    srand((uint32_t)ticks());

again:
    for (int y = 0; y < MAXH; y++)
        for (int x = 0; x < MAXW; x++) mine[y][x] = open_[y][x] = flag[y][x] = near_[y][x] = 0;
    cx = W / 2; cy = H / 2;
    opened = flags = placed = dead = won = 0;
    color(C_GRAY, C_BLACK);
    cls();
    draw_all();
    color(C_GRAY, C_BLACK);
    gotoxy(OX, OY + H + 1);
    print("Arrows/WASD move  Space open  F flag  Q quit");
    status("Find all the safe squares!");

    uint64_t last_tick = 0;
    while (!dead && !won) {
        int k = pollkey();
        if (k < 0) {                                  // 沒按鍵：更新計時器，休息一下
            if (placed && ticks() - last_tick >= 1000) { last_tick = ticks(); status(""); }
            sleep(30);
            continue;
        }
        int ox = cx, oy = cy;
        if (k == 'q' || k == 'Q' || k == KEY_ESC) goto quit;
        if ((k == KEY_UP    || k == 'w' || k == 'W') && cy > 0)     cy--;
        if ((k == KEY_DOWN  || k == 's' || k == 'S') && cy < H - 1) cy++;
        if ((k == KEY_LEFT  || k == 'a' || k == 'A') && cx > 0)     cx--;
        if ((k == KEY_RIGHT || k == 'd' || k == 'D') && cx < W - 1) cx++;
        if (k == 'f' || k == 'F') {
            if (!open_[cy][cx]) { flag[cy][cx] ^= 1; flags += flag[cy][cx] ? 1 : -1; status(""); }
        }
        if (k == ' ' || k == '\n') {
            if (!placed) place_mines(cx, cy);
            reveal(cx, cy);
            if (!dead && opened == W * H - MINES) won = 1;
        }
        draw_cell(ox, oy);
        draw_cell(cx, cy);
        gotoxy(0, OY + H + 3);
    }

    draw_all();                                       // 顯示所有雷的位置
    {
        int secs = (int)((ticks() - start_ms) / 1000);
        char msg[48];
        if (won) snprintf(msg, sizeof(msg), "YOU WIN! Cleared in %d seconds.", secs);
        else     snprintf(msg, sizeof(msg), "BOOM! You hit a mine.");
        status(msg);
    }
    sleep(500);
    while (pollkey() >= 0) {}                     // 清空之後才顯示提示
    color(C_GRAY, C_BLACK);
    gotoxy(OX, OY + H + 1);
    print("Press R to play again, any other key to quit  ");
    {
        int k = getkey();
        if (k == 'r' || k == 'R') goto again;
    }
quit:
    color(C_GRAY, C_BLACK);
    cls();
    print("Thanks for playing MINES!\n");
    return 0;
}
