// BLOCKS.EXE：落下積木，琥珀色單色螢幕風格（像 80 年代的終端機）。
//   ← → 移動   ↑ 或 X 旋轉   ↓ 加速   空白鍵直接落下   P 暫停   Q／Esc 離開
// 排滿一整行就消掉；每 8 行升一級，越來越快。
// 外觀是 MYDOS 自己的設計：12×18 的場地、只有琥珀色的深淺、每種積木用不同的字元拼成。
#include "../lib/mydos.h"

#define BW 12
#define BH 18
#define OX 4                 // 場地左上角
#define OY 3

// 7 種方塊 × 4 個方向，每個方向用 16 bit 表示一個 4×4 的格子（最高位元是左上角）
static const uint16_t shapes[7][4] = {
    { 0x0F00, 0x2222, 0x00F0, 0x4444 },   // I
    { 0x44C0, 0x8E00, 0x6440, 0x0E20 },   // J
    { 0x4460, 0x0E80, 0xC440, 0x2E00 },   // L
    { 0xCC00, 0xCC00, 0xCC00, 0xCC00 },   // O
    { 0x06C0, 0x8C40, 0x6C00, 0x4620 },   // S
    { 0x0E40, 0x4C40, 0x4E00, 0x4640 },   // T
    { 0x0C60, 0x4C80, 0xC600, 0x2640 },   // Z
};
// 琥珀色單色螢幕：只用同一個色相的深淺，每種積木靠「字元」來分辨
#define AMBER     0xFFB000
#define AMBER_MID 0xD08A00
#define AMBER_DIM 0x6A4500
#define AMBER_BG  0x1E1300
#define CRT_BG    0x0A0600
static const char *glyph[8] = { " .", "[]", "<>", "()", "{}", "##", "%%", "@@" };
static const uint32_t shade[8] = {
    0, AMBER, AMBER_MID, AMBER, AMBER_MID, AMBER, AMBER_MID, AMBER,
};

static unsigned char board[BH][BW];       // 0 = 空，1–7 = 已經落地的方塊顏色
static int shown[BH][BW];                 // 螢幕上目前畫的是什麼（只重畫有變的格子）
static int piece, rot, px, py, next_piece;
static int score, lines, level, best;

static int filled(int p, int r, int col, int row) { return shapes[p][r] & (0x8000 >> (row * 4 + col)); }

// 方塊放在 (x, y) 會不會撞到牆或其他方塊
static int fits(int p, int r, int x, int y) {
    for (int row = 0; row < 4; row++)
        for (int col = 0; col < 4; col++) {
            if (!filled(p, r, col, row)) continue;
            int bx = x + col, by = y + row;
            if (bx < 0 || bx >= BW || by >= BH) return 0;
            if (by >= 0 && board[by][bx]) return 0;
        }
    return 1;
}

static void put_cell(int x, int y, int v) {
    // v：0 空、1–7 方塊、-1–-7 落點提示（暗暗的冒號）
    gotoxy(OX + 1 + x * 2, OY + y);
    if (v > 0)       { color(shade[v], AMBER_BG); print(glyph[v]); }
    else if (v < 0)  { color(AMBER_DIM, CRT_BG); print("::"); }
    else             { color(0x2E1F00, CRT_BG); print(" ."); }
}

static void render(void) {
    int want[BH][BW];
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) want[y][x] = board[y][x];
    // 落點提示：方塊一路往下掉會停在哪
    int gy = py;
    while (fits(piece, rot, px, gy + 1)) gy++;
    for (int pass = 0; pass < 2; pass++) {
        int yy = pass ? py : gy, v = pass ? piece + 1 : -(piece + 1);
        for (int row = 0; row < 4; row++)
            for (int col = 0; col < 4; col++)
                if (filled(piece, rot, col, row) && yy + row >= 0)
                    want[yy + row][px + col] = v;
    }
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++)
            if (want[y][x] != shown[y][x]) { put_cell(x, y, want[y][x]); shown[y][x] = want[y][x]; }
    gotoxy(0, OY + BH + 1);
}

static void side_panel(void) {
    int sx = OX + BW * 2 + 6;
    color(AMBER, C_BLACK);
    gotoxy(sx, OY);      printf("> BLOCKS_");
    color(AMBER_MID, C_BLACK);
    gotoxy(sx, OY + 2);  printf("PTS   %06d", score);
    gotoxy(sx, OY + 3);  printf("ROWS  %06d", lines);
    gotoxy(sx, OY + 4);  printf("SPEED %02d", level);
    gotoxy(sx, OY + 5);  printf("HIGH  %06d", best);
    gotoxy(sx, OY + 7);  printf("QUEUE");
    for (int row = 0; row < 4; row++) {
        gotoxy(sx, OY + 8 + row);
        for (int col = 0; col < 4; col++) {
            int on = filled(next_piece, 0, col, row);
            if (on) { color(shade[next_piece + 1], AMBER_BG); print(glyph[next_piece + 1]); }
            else    { color(C_BLACK, C_BLACK); print("  "); }
        }
    }
    color(AMBER_DIM, C_BLACK);
    gotoxy(sx, OY + 13); print("<- ->  shift");
    gotoxy(sx, OY + 14); print("Up/X   turn");
    gotoxy(sx, OY + 15); print("Down   nudge");
    gotoxy(sx, OY + 16); print("Space  slam");
    gotoxy(sx, OY + 17); print("P hold  Q exit");
}

static int spawn(void) {
    piece = next_piece;
    next_piece = rand() % 7;
    rot = 0; px = (BW - 4) / 2; py = -1;
    side_panel();
    return fits(piece, rot, px, py);
}

// 落地：寫進 board，消掉滿的行，回傳消了幾行
static int lock_piece(void) {
    for (int row = 0; row < 4; row++)
        for (int col = 0; col < 4; col++)
            if (filled(piece, rot, col, row) && py + row >= 0)
                board[py + row][px + col] = piece + 1;
    int cleared = 0;
    for (int y = BH - 1; y >= 0; y--) {
        int full = 1;
        for (int x = 0; x < BW; x++) if (!board[y][x]) full = 0;
        if (!full) continue;
        for (int yy = y; yy > 0; yy--)
            for (int x = 0; x < BW; x++) board[yy][x] = board[yy - 1][x];
        for (int x = 0; x < BW; x++) board[0][x] = 0;
        cleared++;
        y++;                                  // 同一行要再檢查一次（上面掉下來的）
    }
    static const int pts[5] = { 0, 10, 25, 45, 70 };   // 一次消越多行越划算
    score += pts[cleared] * (level + 1);
    lines += cleared;
    level = lines / 8 + 1;
    if (score > best) best = score;
    return cleared;
}

static void try_rotate(void) {
    int nr = (rot + 1) % 4;
    static const int kicks[5] = { 0, -1, 1, -2, 2 };   // 貼著牆轉不過去就左右挪一下再試
    for (int i = 0; i < 5; i++)
        if (fits(piece, nr, px + kicks[i], py)) { rot = nr; px += kicks[i]; return; }
}

int main(void) {
    srand((uint32_t)ticks());
again:
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) { board[y][x] = 0; shown[y][x] = 99; }
    score = lines = 0; level = 1;
    color(AMBER_MID, C_BLACK);
    cls();
    color(AMBER_MID, C_BLACK);                 // 外框：用字元畫，像老終端機
    gotoxy(OX, OY - 1);
    print("+"); for (int x = 0; x < BW * 2; x++) print("-"); print("+");
    for (int y = 0; y < BH; y++) {
        gotoxy(OX, OY + y);              print("|");
        gotoxy(OX + BW * 2 + 1, OY + y); print("|");
    }
    gotoxy(OX, OY + BH);
    print("+"); for (int x = 0; x < BW * 2; x++) print("="); print("+");
    next_piece = rand() % 7;
    spawn();
    render();

    uint64_t last_drop = ticks();
    for (;;) {
        int interval = 700 - (level - 1) * 60;
        if (interval < 90) interval = 90;
        int k, changed = 0, landed = 0;
        while ((k = pollkey()) >= 0) {
            if (k == 'q' || k == 'Q' || k == KEY_ESC) goto quit;
            if (k == 'p' || k == 'P') {
                color(C_BLACK, AMBER); gotoxy(OX + 8, OY + BH / 2); print(" HOLD... ");
                getkey();
                for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) shown[y][x] = 99;   // 全部重畫
                last_drop = ticks();
                changed = 1;
            }
            if (k == KEY_LEFT  && fits(piece, rot, px - 1, py)) { px--; changed = 1; }
            if (k == KEY_RIGHT && fits(piece, rot, px + 1, py)) { px++; changed = 1; }
            if (k == KEY_UP || k == 'x' || k == 'X') { try_rotate(); changed = 1; }
            if (k == KEY_DOWN) {
                if (fits(piece, rot, px, py + 1)) { py++; score += 1; last_drop = ticks(); }
                else landed = 1;
                changed = 1;
            }
            if (k == ' ') {
                while (fits(piece, rot, px, py + 1)) { py++; score += 2; }
                landed = 1;
                changed = 1;
            }
        }
        if (!landed && ticks() - last_drop >= (uint64_t)interval) {   // 重力
            last_drop = ticks();
            if (fits(piece, rot, px, py + 1)) py++;
            else landed = 1;
            changed = 1;
        }
        if (landed) {
            lock_piece();
            if (!spawn()) break;                 // 新方塊一出來就卡住：遊戲結束
            last_drop = ticks();
        }
        if (changed) render();                   // 側邊欄只在 spawn（落地）時更新
        sleep(15);
    }

    color(C_BLACK, AMBER);
    gotoxy(OX + 6, OY + BH / 2);     print(" STACK FULL  ");
    sleep(500);
    while (pollkey() >= 0) {}                     // 清空之後才顯示提示
    color(AMBER_MID, C_BLACK);
    gotoxy(OX, OY + BH + 2);
    ask_online_score("BLOCKS", score);
    color(AMBER_MID, C_BLACK);
    gotoxy(OX, OY + BH + 3);
    print("R = run again, any other key = exit");
    {
        int k = getkey();
        if (k == 'r' || k == 'R') goto again;
    }
quit:
    color(C_GRAY, C_BLACK);
    cls();
    printf("BLOCKS: %d pts, %d rows cleared.\n", score, lines);
    return 0;
}
