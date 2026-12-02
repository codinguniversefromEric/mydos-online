// CODEWORD.EXE：破解 6 個字母的電腦單字。
//
// 玩法是古老的「Bulls and Cows」猜謎（比電腦還早），用單字來玩：
//   每猜一次，只告訴你兩個數字，不告訴你是哪幾個字母
//     HIT  = 字母對、位置也對
//     NEAR = 字母對、位置不對
//   12 次內猜中就贏。可以輸入任何 6 個字母（不一定要是單字），拿來試探。
//   一次猜測得到 HIT 0、NEAR 0，裡面的字母全部不在答案裡，右邊的字母表會自動劃掉。
//
// 畫面是 MYDOS 自己的設計：藍底白字，像 DOS 的 EDIT 和 QBasic。
// 操作：打字母、Backspace 修改、Enter 送出、Esc 離開（Q 是字母，所以不能拿來離開）。
#include "../lib/mydos.h"

#define LEN    6
#define TRIES 12
#define OX     4
#define OY     5

#define BG     0x0000AA
#define FG     0xFFFFFF
#define DIM    0x5555FF
#define HILITE 0xFFFF55
#define CYAN   0x55FFFF

static const char *words[] = {
    "BINARY", "KERNEL", "MEMORY", "SYNTAX", "BUFFER", "CURSOR", "DRIVER", "FOLDER",
    "FORMAT", "HEADER", "INSERT", "LAPTOP", "MODULE", "NIBBLE", "OBJECT", "OUTPUT",
    "PACKET", "PIXELS", "PLUGIN", "REBOOT", "RENDER", "ROUTER", "SCREEN", "SCRIPT",
    "SECTOR", "SERVER", "SOCKET", "STRING", "SWITCH", "TABLET", "THREAD", "TOKENS",
    "UPLOAD", "VECTOR", "WIDGET", "WINDOW", "BACKUP", "BRANCH", "BUTTON", "CLIENT",
    "CODING", "COMMIT", "DELETE", "DESIGN", "DEVICE", "DIGITS", "DOMAIN", "ENCODE",
    "EDITOR", "ENGINE", "EXPORT", "FILTER", "GADGET", "GLOBAL", "HACKER", "IMPORT",
    "INDENT", "INLINE", "INPUTS", "LAMBDA", "LAYOUT", "LEGACY", "LINKER", "LOGOUT",
    "MATRIX", "METHOD", "MOBILE", "MODEMS", "NUMBER", "ONLINE", "OPCODE", "PARSER",
    "PLAYER", "PORTAL", "PROMPT", "PUBLIC", "RANDOM", "RECORD", "REMOTE", "REPAIR",
    "RETURN", "ROBOTS", "SAMPLE", "SEARCH", "SECRET", "SELECT", "SIGNAL", "SPRITE",
    "STACKS", "STATIC", "STATUS", "STREAM", "SYSTEM", "TARGET", "TOGGLE", "TYPING",
    "UNLOCK", "UPDATE", "VOLUME", "BITMAP", "CIPHER", "COOKIE", "FLOPPY", "KEYPAD",
    "MACROS", "NEURAL", "QUBITS", "SHELLS", "TELNET", "ZIPPED", "ARRAYS", "ASSERT",
    "DOUBLE", "FLOATS", "STRUCT", "OFFSET", "MALLOC", "DAEMON", "SCHEMA", "LOGGER",
    "BUGFIX", "HOTKEY", "ESCAPE", "CHARGE",
};
#define NWORDS ((int)(sizeof(words) / sizeof(words[0])))

static char answer[LEN + 1];
static int  gone[26];                  // 確定不在答案裡的字母

static void at(int x, int y, uint32_t fg, const char *s) { color(fg, BG); gotoxy(x, y); print(s); }

static void score_guess(const char *g, int *hit, int *near) {
    int ca[26] = {0}, cg[26] = {0};
    *hit = 0;
    for (int i = 0; i < LEN; i++) {
        if (g[i] == answer[i]) (*hit)++;
        ca[answer[i] - 'A']++;
        cg[g[i] - 'A']++;
    }
    int common = 0;
    for (int i = 0; i < 26; i++) common += ca[i] < cg[i] ? ca[i] : cg[i];
    *near = common - *hit;
}

static void draw_alphabet(void) {
    int x = OX + 44;
    at(x, OY - 1, CYAN, "LETTERS");
    for (int i = 0; i < 26; i++) {
        char s[3] = { (char)('A' + i), ' ', 0 };
        at(x + (i % 7) * 2, OY + i / 7, gone[i] ? 0x3333AA : FG, gone[i] ? ". " : s);
    }
}

static void draw_frame(void) {
    color(FG, BG);
    cls();
    color(0x000000, 0xAAAAAA);
    gotoxy(0, 0);
    print(" CODEWORD                                      crack the 6-letter computer word ");
    at(OX, 2, FG, "Each try tells you only two numbers:");
    at(OX, 3, FG, "HIT = right letter, right spot    NEAR = right letter, wrong spot");
    at(OX, OY - 1, CYAN, " #   GUESS        HIT NEAR");
    for (int i = 0; i < TRIES; i++) {
        char s[8];
        snprintf(s, sizeof(s), "%2d", i + 1);
        at(OX, OY + i, DIM, s);
        at(OX + 5, OY + i, DIM, ". . . . . .");
    }
    at(OX + 44, OY + 5, DIM, "Type letters,");
    at(OX + 44, OY + 6, DIM, "Backspace fixes,");
    at(OX + 44, OY + 7, DIM, "Enter tries it.");
    at(OX + 44, OY + 8, DIM, "Esc quits.");
    at(OX + 44, OY + 10, DIM, "Any 6 letters");
    at(OX + 44, OY + 11, DIM, "count as a try.");
    draw_alphabet();
}

static void draw_entry(int row, const char *g, int n) {
    char s[16];
    int k = 0;
    for (int i = 0; i < LEN; i++) { s[k++] = i < n ? g[i] : '_'; s[k++] = ' '; }
    s[k] = 0;
    at(OX + 5, OY + row, HILITE, s);
    color(HILITE, BG);
    gotoxy(OX + 5 + (n < LEN ? n : LEN - 1) * 2, OY + row);
}

int main(void) {
    srand((uint32_t)ticks());
again:
    strcpy(answer, words[rand() % NWORDS]);
    for (int i = 0; i < 26; i++) gone[i] = 0;
    draw_frame();

    int row = 0, won = 0;
    char g[LEN + 1];
    while (row < TRIES && !won) {
        int n = 0;
        draw_entry(row, g, 0);
        for (;;) {
            int k = getkey();
            if (k == KEY_ESC) goto quit;
            if (k == '\b' && n > 0) { n--; draw_entry(row, g, n); continue; }
            if (k == '\n' && n == LEN) break;
            if (k >= 'a' && k <= 'z') k -= 32;
            if (k >= 'A' && k <= 'Z' && n < LEN) { g[n++] = (char)k; draw_entry(row, g, n); }
        }
        g[LEN] = 0;
        int hit, near;
        score_guess(g, &hit, &near);

        char s[40];
        int k = 0;
        for (int i = 0; i < LEN; i++) { s[k++] = g[i]; s[k++] = ' '; }
        s[k] = 0;
        at(OX + 5, OY + row, FG, s);
        snprintf(s, sizeof(s), "%3d  %3d  ", hit, near);
        at(OX + 18, OY + row, hit ? HILITE : FG, s);
        // 小記號：* 是 HIT、o 是 NEAR（只告訴你數量，不告訴你是哪個）
        k = 0;
        for (int i = 0; i < hit; i++)  s[k++] = '*';
        for (int i = 0; i < near; i++) s[k++] = 'o';
        s[k] = 0;
        at(OX + 29, OY + row, CYAN, s);

        if (hit == 0 && near == 0) {
            for (int i = 0; i < LEN; i++) gone[g[i] - 'A'] = 1;
            draw_alphabet();
        }
        if (hit == LEN) won = 1;
        row++;
    }

    int score = won ? (TRIES + 1 - row) * 100 : 0;
    color(0x000000, won ? HILITE : 0xFF5555);
    gotoxy(OX, OY + TRIES + 1);
    if (won) printf(" CRACKED in %d %s!  %d points ", row, row == 1 ? "try" : "tries", score);
    else     printf(" LOCKED OUT. The word was %s ", answer);
    sleep(400);
    while (pollkey() >= 0) {}
    color(FG, BG);
    gotoxy(OX, OY + TRIES + 3);
    ask_online_score("CODEWORD", score);
    color(FG, BG);
    gotoxy(OX, OY + TRIES + 4);
    print("R = new word, any other key = exit");
    {
        int k = getkey();
        if (k == 'r' || k == 'R') goto again;
    }
quit:
    color(C_GRAY, C_BLACK);
    cls();
    printf("CODEWORD: the word was %s.\n", answer);
    return 0;
}
