// EDIT.EXE：全螢幕文字編輯器（藍底白字，向 DOS 的 EDIT 致敬，畫面是 MYDOS 自己的設計）
//
//   EDIT 檔名        打開或新增一個檔案
//   方向鍵 Home End PgUp PgDn   移動
//   F2 或 Ctrl+S     存檔                Ctrl+Y   刪掉這一行
//   Esc              離開（有改過會問要不要存）
//
// 做法：整個檔案讀進記憶體，一行一個字串。每按一個鍵只重畫有變的那一行，
// 捲動時才整頁重畫，網頁版經過序列埠也不會卡。
#include "../lib/mydos.h"

#define MAXLINES 1500
#define LINEW    200

#define C_TEXT_FG 0xFFFFFF
#define C_TEXT_BG 0x0000AA
#define C_BAR_FG  0x000000
#define C_BAR_BG  0xAAAAAA
#define C_HL_FG   0x000000
#define C_HL_BG   0x00AAAA

static char lines[MAXLINES][LINEW + 1];
static int  nlines = 1;
static int  cx, cy;              // 游標在檔案裡的位置（第幾行、第幾個字）
static int  top, left;           // 畫面左上角對應到檔案的哪裡
static int  cols, rows, textrows;
static int  dirty;
static char path[64];
static char msg[80];

static int len_of(int y) { return (int)strlen(lines[y]); }

static void draw_line(int screen_row) {
    int y = top + screen_row;
    char buf[256];
    int w = cols - 1, n = 0;
    if (y < nlines) {
        const char *s = lines[y];
        int L = len_of(y);
        for (int i = left; i < L && n < w; i++) buf[n++] = s[i];
    }
    while (n < w) buf[n++] = ' ';
    buf[n] = 0;
    color(C_TEXT_FG, C_TEXT_BG);
    gotoxy(0, 1 + screen_row);
    print(buf);
}

static void draw_all(void) {
    for (int r = 0; r < textrows; r++) draw_line(r);
}

static void draw_bars(void) {
    char buf[256];
    int w = cols - 1;
    // 上：選單列
    snprintf(buf, sizeof(buf), "  MYDOS EDIT    %s%s", path[0] ? path : "UNTITLED", dirty ? " *" : "");
    int n = (int)strlen(buf);
    while (n < w) buf[n++] = ' ';
    buf[w] = 0;
    color(C_BAR_FG, C_BAR_BG);
    gotoxy(0, 0);
    print(buf);
    // 下：狀態列
    if (msg[0]) snprintf(buf, sizeof(buf), " %s", msg);
    else snprintf(buf, sizeof(buf), " F2/Ctrl+S Save   Ctrl+Y Delete line   Esc Exit");
    n = (int)strlen(buf);
    char pos[32];
    snprintf(pos, sizeof(pos), "Ln %d  Col %d ", cy + 1, cx + 1);
    int pl = (int)strlen(pos);
    while (n < w - pl) buf[n++] = ' ';
    buf[n] = 0;
    if (n + pl <= w) strcpy(buf + n, pos);
    color(C_HL_FG, C_HL_BG);
    gotoxy(0, rows - 1);
    print(buf);
}

static void place_cursor(void) {
    color(C_TEXT_FG, C_TEXT_BG);
    gotoxy(cx - left, 1 + cy - top);
}

// 游標跑出畫面就捲動；回傳要不要整頁重畫
static int scroll_into_view(void) {
    int old_top = top, old_left = left;
    if (cy < top) top = cy;
    if (cy >= top + textrows) top = cy - textrows + 1;
    if (cx < left) left = cx;
    if (cx >= left + cols - 2) left = cx - (cols - 2) + 1;
    return top != old_top || left != old_left;
}

static void load(void) {
    nlines = 1;
    lines[0][0] = 0;
    int fd = open(path, MYDOS_O_READ);
    if (fd < 0) { snprintf(msg, sizeof(msg), "New file: %s", path); return; }
    char buf[512];
    int y = 0, x = 0, n, eof = 0;
    while (!eof && (n = read(fd, buf, sizeof(buf))) > 0) {
        for (int i = 0; i < n; i++) {
            char c = buf[i];
            if (c == 26) { eof = 1; break; }           // ^Z：DOS 的檔案結尾
            if (c == '\r') continue;
            if (c == '\n') {
                lines[y][x] = 0;
                if (y + 1 >= MAXLINES) { eof = 1; break; }
                y++; x = 0;
                continue;
            }
            if (c == '\t') c = ' ';
            if (x < LINEW && c >= 32 && c <= 126) lines[y][x++] = c;
        }
    }
    lines[y][x] = 0;
    nlines = y + 1;
    close(fd);
    snprintf(msg, sizeof(msg), "Opened %s (%d lines)", path, nlines);
}

static int ask(const char *prompt, char *out, int max) {
    // 在狀態列問一個字串；Esc 取消
    int n = 0;
    out[0] = 0;
    for (;;) {
        char buf[256];
        snprintf(buf, sizeof(buf), " %s%s", prompt, out);
        int len = (int)strlen(buf);
        while (len < cols - 1) buf[len++] = ' ';
        buf[cols - 1] = 0;
        color(C_HL_FG, C_HL_BG);
        gotoxy(0, rows - 1);
        print(buf);
        gotoxy((int)strlen(prompt) + 1 + n, rows - 1);
        int k = getkey();
        if (k == KEY_ESC) return 0;
        if (k == '\n') return n > 0;
        if (k == '\b') { if (n) out[--n] = 0; continue; }
        if (k > 32 && k < 127 && n < max - 1) { out[n++] = (char)toupper(k); out[n] = 0; }
    }
}

static int save(void) {
    if (!path[0]) {
        char name[64];
        if (!ask("Save as: ", name, sizeof(name))) { snprintf(msg, sizeof(msg), "Not saved"); return 0; }
        strcpy(path, name);
    }
    int fd = open(path, MYDOS_O_WRITE);
    if (fd < 0) { snprintf(msg, sizeof(msg), "Cannot save %s", path); return 0; }
    long bytes = 0;
    for (int y = 0; y < nlines; y++) {
        int L = len_of(y);
        if (L) write(fd, lines[y], L);
        if (y + 1 < nlines) write(fd, "\r\n", 2);
        bytes += L + 2;
    }
    if (close(fd) < 0) { snprintf(msg, sizeof(msg), "Disk error while saving %s", path); return 0; }
    dirty = 0;
    snprintf(msg, sizeof(msg), "Saved %s (%d lines)", path, nlines);
    return 1;
}

static void insert_char(char c) {
    int L = len_of(cy);
    if (L >= LINEW) { snprintf(msg, sizeof(msg), "Line too long"); return; }
    char *s = lines[cy];
    for (int i = L; i >= cx; i--) s[i + 1] = s[i];
    s[cx++] = c;
    dirty = 1;
}

static int split_line(void) {
    if (nlines >= MAXLINES) { snprintf(msg, sizeof(msg), "File too long"); return 0; }
    for (int y = nlines; y > cy + 1; y--) strcpy(lines[y], lines[y - 1]);
    nlines++;
    // 新的一行：保留目前這行的縮排
    char *cur = lines[cy], *nxt = lines[cy + 1];
    int indent = 0;
    while (cur[indent] == ' ' && indent < cx) indent++;
    memset(nxt, ' ', indent);
    strcpy(nxt + indent, cur + cx);
    cur[cx] = 0;
    cy++;
    cx = indent;
    dirty = 1;
    return 1;
}

static void join_with_next(int y) {
    if (y + 1 >= nlines) return;
    int L = len_of(y), M = len_of(y + 1);
    if (L + M > LINEW) { snprintf(msg, sizeof(msg), "Line too long to join"); return; }
    strcpy(lines[y] + L, lines[y + 1]);
    for (int i = y + 1; i < nlines - 1; i++) strcpy(lines[i], lines[i + 1]);
    nlines--;
    dirty = 1;
}

int main(int argc, char **argv) {
    cols = screen_cols();
    rows = screen_rows();
    if (cols > 250) cols = 250;
    textrows = rows - 2;
    if (argc > 1) {
        int i = 0;
        for (const char *s = argv[1]; *s && i < 63; s++) path[i++] = (char)toupper(*s);
        path[i] = 0;
        load();
    } else {
        snprintf(msg, sizeof(msg), "New file - F2 to save it");
    }

    color(C_TEXT_FG, C_TEXT_BG);
    cls();
    draw_all();
    draw_bars();
    place_cursor();

    for (;;) {
        int k = getkey();
        int full = 0, line_only = 1;
        msg[0] = 0;

        if (k == KEY_ESC) {
            if (dirty) {
                char yn[4];
                if (!ask("Save changes? (Y/N, Esc = keep editing) ", yn, sizeof(yn))) { draw_bars(); place_cursor(); continue; }
                if (yn[0] == 'Y' && !save()) { draw_bars(); place_cursor(); continue; }
            }
            break;
        }
        else if (k == KEY_F2 || k == 19) { save(); line_only = 0; }                 // Ctrl+S = 19
        else if (k == KEY_UP)    { if (cy > 0) cy--; line_only = 0; }
        else if (k == KEY_DOWN)  { if (cy + 1 < nlines) cy++; line_only = 0; }
        else if (k == KEY_LEFT)  { if (cx > 0) cx--; else if (cy > 0) { cy--; cx = len_of(cy); } line_only = 0; }
        else if (k == KEY_RIGHT) { if (cx < len_of(cy)) cx++; else if (cy + 1 < nlines) { cy++; cx = 0; } line_only = 0; }
        else if (k == KEY_HOME)  { cx = 0; line_only = 0; }
        else if (k == KEY_END)   { cx = len_of(cy); line_only = 0; }
        else if (k == KEY_PGUP)  { cy -= textrows; if (cy < 0) cy = 0; line_only = 0; }
        else if (k == KEY_PGDN)  { cy += textrows; if (cy >= nlines) cy = nlines - 1; line_only = 0; }
        else if (k == '\n')      { if (split_line()) full = 1; }
        else if (k == '\b') {
            if (cx > 0) { char *s = lines[cy]; strcpy(s + cx - 1, s + cx); cx--; dirty = 1; }
            else if (cy > 0) { cy--; cx = len_of(cy); join_with_next(cy); full = 1; }
        }
        else if (k == KEY_DEL) {
            if (cx < len_of(cy)) { char *s = lines[cy]; strcpy(s + cx, s + cx + 1); dirty = 1; }
            else { join_with_next(cy); full = 1; }
        }
        else if (k == 25) {                                                     // Ctrl+Y：刪整行
            if (nlines > 1) { for (int i = cy; i < nlines - 1; i++) strcpy(lines[i], lines[i + 1]); nlines--; if (cy >= nlines) cy = nlines - 1; }
            else lines[0][0] = 0;
            cx = 0; dirty = 1; full = 1;
        }
        else if (k == '\t') { insert_char(' '); insert_char(' '); }
        else if (k >= 32 && k <= 126) insert_char((char)k);
        else continue;

        if (cx > len_of(cy)) cx = len_of(cy);
        if (scroll_into_view() || full) draw_all();
        else if (line_only) draw_line(cy - top);
        draw_bars();
        place_cursor();
    }

    color(C_GRAY, C_BLACK);
    cls();
    if (path[0]) {
        printf("%s %s\n", dirty ? "Not saved:" : "Edited", path);
        int L = (int)strlen(path);
        if (L > 4 && !strcmp(path + L - 4, ".BAS")) printf("Run it with:  BASIC %s\n", path);
    }
    return 0;
}
