// BASIC.EXE：MYDOS 的小 BASIC 直譯器（整數版，像 1980 年代家用電腦的 BASIC）
//
//   BASIC              互動模式：打 10 PRINT "HI" 存一行、RUN 執行、LIST 列出、BYE 離開
//   BASIC GAME.BAS     載入檔案並執行，跑完回到 DOS
//
// 指令：PRINT(?) INPUT LET IF…THEN…ELSE GOTO GOSUB RETURN FOR…TO…STEP NEXT END STOP REM(')
//       DIM DATA READ RESTORE CLS COLOR LOCATE SLEEP WAIT RANDOMIZE
// 函式：ABS SGN RND INT LEN VAL ASC STR$ CHR$ LEFT$ RIGHT$ MID$ UCASE$ LCASE$ INSTR INKEY$ TIMER TICKS
// 互動模式：RUN LIST NEW LOAD SAVE BYE（或 SYSTEM、EXIT）
//
// 使用者程式編譯時關掉了浮點數（-mgeneral-regs-only），所以數字都是 64 位元整數，/ 是整數除法。
// 設計：不先轉成 token，拿程式文字一邊讀一邊執行，跟早期的 BASIC 一樣。
#include "../lib/mydos.h"

typedef long long num;

#define MAXLINES  1500
#define MAXVARS   200
#define STRMAX    255
#define NTEMP     64
#define MAXFOR    16
#define MAXGOSUB  32
#define NONE      (-2)            // jump_to：沒有要跳
#define DIRECT    (-1)            // 直接模式（打在提示字元後面、沒有行號的那一行）

// ================================================================ 資料
struct line { int num; char *text; };
static struct line prog[MAXLINES];
static int nprog;
static char pool[200000];          // 程式文字；NEW 時整個清掉
static int pool_used;
static char direct[256];           // 直接模式的那一行

enum { V_NUM, V_STR, V_NUMARR, V_STRARR };
struct var { char name[16]; int type, size; num n; char *s; num *arr; char *sarr; };
static struct var vars[MAXVARS];
static int nvars;
static char heap[600000];          // 變數和陣列的空間；RUN／NEW 時清掉
static int heap_used;

struct val { int str; num n; char *s; };

static const char *p;              // 目前讀到哪
static int cur;                    // 目前在第幾行（prog 的索引，或 DIRECT）
static int jump_to;                // 這行執行完要跳去哪
static const char *jump_pos;       //   以及從那一行的哪裡開始（0 = 開頭）
static int running, error;
static int out_col;
static int resume;                 // IF 成立後要接著執行同一行後面的敘述
static struct { int var; num limit, step; int line; const char *pos; } fors[MAXFOR];
static int nfor;
static struct { int line; const char *pos; } gosubs[MAXGOSUB];
static int ngosub;
static int data_line; static const char *data_pos;
static char temps[NTEMP][STRMAX + 1];
static int tnext;

// ================================================================ 小工具
static int is_alpha(int c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
static int is_digit(int c) { return c >= '0' && c <= '9'; }
static int is_alnum(int c) { return is_alpha(c) || is_digit(c); }
static void skip(void) { while (*p == ' ' || *p == '\t') p++; }
static int strchr_(const char *s, char c) { for (; *s; s++) if (*s == c) return 1; return 0; }
static int memcmp_(const char *a, const char *b, int n) { for (int i = 0; i < n; i++) if (a[i] != b[i]) return 1; return 0; }
static char *tmp(void) { char *t = temps[tnext++ % NTEMP]; t[0] = 0; return t; }
static const char *line_text(int i) { return i == DIRECT ? direct : prog[i].text; }

static void copy_str(char *d, const char *s) {
    int i = 0;
    for (; s[i] && i < STRMAX; i++) d[i] = s[i];
    d[i] = 0;
}
static void out(const char *s) {
    for (const char *q = s; *q; q++) out_col = (*q == '\n') ? 0 : out_col + 1;
    print(s);
}
static void num_to_str(num v, char *buf) {
    char t[24];
    int n = 0, i = 0;
    unsigned long long u = v < 0 ? (unsigned long long)0 - (unsigned long long)v : (unsigned long long)v;
    do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    if (v < 0) buf[i++] = '-';
    while (n) buf[i++] = t[--n];
    buf[i] = 0;
}
static num str_to_num(const char *s) {
    while (*s == ' ') s++;
    int neg = 0;
    if (*s == '-' || *s == '+') neg = (*s++ == '-');
    num v = 0;
    while (is_digit(*s)) v = v * 10 + (*s++ - '0');
    return neg ? -v : v;
}
static void *halloc(int bytes) {
    bytes = (bytes + 15) & ~15;
    if (heap_used + bytes > (int)sizeof(heap)) return 0;
    void *r = heap + heap_used;
    memset(r, 0, bytes);
    heap_used += bytes;
    return r;
}

static void fail(const char *what) {
    if (error) return;
    error = 1;
    if (out_col) out("\n");
    color(C_RED, C_BLACK);
    char buf[96];
    if (cur >= 0) { char ln[24]; num_to_str(prog[cur].num, ln); snprintf(buf, sizeof(buf), "?%s in line %s\n", what, ln); }
    else snprintf(buf, sizeof(buf), "?%s\n", what);
    out(buf);
    color(C_GRAY, C_BLACK);
}

// 關鍵字：不分大小寫，後面不能緊接字母或數字（TOTAL 不會被當成 TO）
static int at_kw(const char *w) {
    const char *q = p;
    while (*q == ' ' || *q == '\t') q++;
    for (; *w; w++, q++) if (toupper(*q) != *w) return 0;
    if (w[-1] != '$' && is_alnum(*q)) return 0;
    return (int)(q - p);
}
static int kw(const char *w) { int n = at_kw(w); if (n) p += n; return n != 0; }
static int expect(char c) { skip(); if (*p == c) { p++; return 1; } fail("Syntax error"); return 0; }
static int end_of_stmt(void) { skip(); return *p == 0 || *p == ':' || *p == '\'' || at_kw("ELSE"); }

static int find_line(num n) {
    int lo = 0, hi = nprog - 1;
    while (lo <= hi) { int m = (lo + hi) / 2; if (prog[m].num == n) return m; if (prog[m].num < n) lo = m + 1; else hi = m - 1; }
    return -1;
}

// ================================================================ 變數
static int read_name(char *name) {
    skip();
    if (!is_alpha(*p)) return 0;
    int n = 0;
    while (is_alnum(*p)) { if (n < 14) name[n++] = (char)toupper(*p); p++; }
    if (*p == '$') { name[n++] = '$'; p++; }
    name[n] = 0;
    return 1;
}
static int find_var(const char *name, int type) {
    for (int i = 0; i < nvars; i++) if (vars[i].type == type && !strcmp(vars[i].name, name)) return i;
    return -1;
}
static int make_var(const char *name, int type, int size) {
    int i = find_var(name, type);
    if (i >= 0) return i;
    if (nvars >= MAXVARS) { fail("Too many variables"); return -1; }
    struct var *v = &vars[nvars];
    memset(v, 0, sizeof(*v));
    copy_str(v->name, name);
    v->type = type;
    v->size = size;
    if (type == V_STR) v->s = halloc(STRMAX + 1);
    if (type == V_NUMARR) v->arr = halloc((size + 1) * (int)sizeof(num));
    if (type == V_STRARR) v->sarr = halloc((size + 1) * (STRMAX + 1));
    if ((type == V_STR && !v->s) || (type == V_NUMARR && !v->arr) || (type == V_STRARR && !v->sarr)) { fail("Out of memory"); return -1; }
    return nvars++;
}

static struct val expr(void);

// 變數或陣列元素的位置（給讀和寫共用）
struct ref { int str; num *n; char *s; };
static int get_ref(struct ref *r) {
    char name[16];
    if (!read_name(name)) { fail("Syntax error"); return 0; }
    int str = name[strlen(name) - 1] == '$';
    skip();
    if (*p == '(') {
        p++;
        struct val ix = expr();
        if (error || !expect(')')) return 0;
        if (ix.str) { fail("Type mismatch"); return 0; }
        int type = str ? V_STRARR : V_NUMARR;
        int i = find_var(name, type);
        if (i < 0) i = make_var(name, type, 10);          // 沒有 DIM 就自動給 0..10
        if (i < 0) return 0;
        if (ix.n < 0 || ix.n > vars[i].size) { fail("Subscript out of range"); return 0; }
        r->str = str;
        if (str) r->s = vars[i].sarr + ix.n * (STRMAX + 1); else r->n = &vars[i].arr[ix.n];
        return 1;
    }
    int i = make_var(name, str ? V_STR : V_NUM, 0);
    if (i < 0) return 0;
    r->str = str;
    if (str) r->s = vars[i].s; else r->n = &vars[i].n;
    return 1;
}

// ================================================================ 運算式
static struct val num_val(num n) { struct val v = { 0, n, 0 }; return v; }
static struct val str_val(char *s) { struct val v = { 1, 0, s }; return v; }
static num want_num(struct val v) { if (v.str) fail("Type mismatch"); return v.n; }
static char *want_str(struct val v) { if (!v.str) { fail("Type mismatch"); return tmp(); } return v.s; }

static struct val call_fn(void);

static struct val atom(void) {
    skip();
    if (is_digit(*p)) { num v = 0; while (is_digit(*p)) v = v * 10 + (*p++ - '0'); return num_val(v); }
    if (*p == '"') {
        char *t = tmp();
        int n = 0;
        p++;
        while (*p && *p != '"') { if (n < STRMAX) t[n++] = *p; p++; }
        t[n] = 0;
        if (*p == '"') p++;
        return str_val(t);
    }
    if (*p == '(') { p++; struct val v = expr(); expect(')'); return v; }
    if (is_alpha(*p)) {
        struct val f = call_fn();
        if (f.str >= 0) return f;
        struct ref r;
        if (!get_ref(&r)) return num_val(0);
        if (r.str) { char *t = tmp(); copy_str(t, r.s); return str_val(t); }
        return num_val(*r.n);
    }
    fail("Syntax error");
    return num_val(0);
}

static struct val unary(void) {
    skip();
    if (*p == '-') { p++; return num_val(-want_num(unary())); }
    if (*p == '+') { p++; return unary(); }
    struct val a = atom();
    skip();
    if (*p == '^') {
        p++;
        num b = want_num(unary()), r = 1, base = want_num(a);
        for (num i = 0; i < b && i < 64; i++) r *= base;
        return num_val(r);
    }
    return a;
}
static struct val mul(void) {
    struct val a = unary();
    for (;;) {
        skip();
        int op = 0;
        if (*p == '*' || *p == '/' || *p == '\\') op = *p++;
        else if (kw("MOD")) op = '%';
        else return a;
        num x = want_num(a), y = want_num(unary());
        if (error) return num_val(0);
        if ((op == '/' || op == '\\' || op == '%') && y == 0) { fail("Division by zero"); return num_val(0); }
        a = num_val(op == '*' ? x * y : op == '%' ? x % y : x / y);
    }
}
static struct val add(void) {
    struct val a = mul();
    for (;;) {
        skip();
        if (*p != '+' && *p != '-') return a;
        char op = *p++;
        struct val b = mul();
        if (error) return a;
        if (a.str && b.str && op == '+') {                   // 字串相加 = 接起來
            char *t = tmp();
            copy_str(t, a.s);
            int n = (int)strlen(t);
            for (const char *q = b.s; *q && n < STRMAX; q++) t[n++] = *q;
            t[n] = 0;
            a = str_val(t);
        } else {
            num x = want_num(a), y = want_num(b);
            a = num_val(op == '+' ? x + y : x - y);
        }
    }
}
static struct val compare(void) {
    struct val a = add();
    skip();
    int op = 0;
    if (p[0] == '<' && p[1] == '>') { op = 'n'; p += 2; }
    else if (p[0] == '<' && p[1] == '=') { op = 'l'; p += 2; }
    else if (p[0] == '>' && p[1] == '=') { op = 'g'; p += 2; }
    else if (*p == '<' || *p == '>' || *p == '=') op = *p++;
    else return a;
    struct val b = add();
    if (error) return num_val(0);
    num c;
    if (a.str != b.str) { fail("Type mismatch"); return num_val(0); }
    if (a.str) c = strcmp(a.s, b.s); else c = (a.n > b.n) - (a.n < b.n);
    int r = op == '=' ? c == 0 : op == 'n' ? c != 0 : op == '<' ? c < 0 : op == '>' ? c > 0 : op == 'l' ? c <= 0 : c >= 0;
    return num_val(r ? -1 : 0);                               // 真 = -1、假 = 0（傳統 BASIC）
}
static struct val not_(void) {
    if (kw("NOT")) return num_val(~want_num(not_()));
    return compare();
}
static struct val and_(void) {
    struct val a = not_();
    while (kw("AND")) { num b = want_num(not_()); a = num_val(want_num(a) & b); }
    return a;
}
static struct val expr(void) {
    struct val a = and_();
    while (kw("OR")) { num b = want_num(and_()); a = num_val(want_num(a) | b); }
    return a;
}

static int args(struct val *v, int min, int max) {
    int n = 0;
    if (!expect('(')) return -1;
    skip();
    if (*p != ')') {
        do { if (n < max) v[n] = expr(); n++; skip(); } while (!error && *p == ',' && p++);
    }
    if (error || !expect(')')) return -1;
    if (n < min || n > max) { fail("Wrong number of arguments"); return -1; }
    return n;
}

// 內建函式；不是函式就回傳 str = -1，讓 atom 當成變數處理
static struct val call_fn(void) {
    struct val a[3];
    struct val none = { -1, 0, 0 };
    if (kw("INKEY$")) { int k = pollkey(); char *t = tmp(); if (k >= 0) { t[0] = (char)k; t[1] = 0; } return str_val(t); }
    if (kw("TIMER")) return num_val((num)(ticks() / 1000));
    if (kw("TICKS")) return num_val((num)ticks());
    if (kw("ABS"))   { if (args(a, 1, 1) < 0) return num_val(0); num x = want_num(a[0]); return num_val(x < 0 ? -x : x); }
    if (kw("SGN"))   { if (args(a, 1, 1) < 0) return num_val(0); num x = want_num(a[0]); return num_val((x > 0) - (x < 0)); }
    if (kw("INT"))   { if (args(a, 1, 1) < 0) return num_val(0); return num_val(want_num(a[0])); }
    if (kw("RND"))   { if (args(a, 1, 1) < 0) return num_val(0); num x = want_num(a[0]); return num_val(x > 0 ? (num)(rand() % (uint32_t)x) + 1 : 0); }
    if (kw("LEN"))   { if (args(a, 1, 1) < 0) return num_val(0); return num_val((num)strlen(want_str(a[0]))); }
    if (kw("VAL"))   { if (args(a, 1, 1) < 0) return num_val(0); return num_val(str_to_num(want_str(a[0]))); }
    if (kw("ASC"))   { if (args(a, 1, 1) < 0) return num_val(0); return num_val((unsigned char)want_str(a[0])[0]); }
    if (kw("STR$"))  { if (args(a, 1, 1) < 0) return str_val(tmp()); char *t = tmp(); num_to_str(want_num(a[0]), t); return str_val(t); }
    if (kw("CHR$"))  { if (args(a, 1, 1) < 0) return str_val(tmp()); char *t = tmp(); t[0] = (char)want_num(a[0]); t[1] = 0; return str_val(t); }
    if (kw("UCASE$") || kw("LCASE$")) {
        int up = toupper(p[-6]) == 'U';
        if (args(a, 1, 1) < 0) return str_val(tmp());
        char *t = tmp(); copy_str(t, want_str(a[0]));
        for (char *q = t; *q; q++) { if (up && *q >= 'a' && *q <= 'z') *q -= 32; if (!up && *q >= 'A' && *q <= 'Z') *q += 32; }
        return str_val(t);
    }
    if (kw("LEFT$") || kw("RIGHT$")) {
        int left = toupper(p[-5]) == 'L';
        if (args(a, 2, 2) < 0) return str_val(tmp());
        const char *s = want_str(a[0]);
        num n = want_num(a[1]), L = (num)strlen(s);
        if (n < 0) n = 0;
        if (n > L) n = L;
        char *t = tmp();
        memcpy(t, left ? s : s + L - n, (size_t)n);
        t[n] = 0;
        return str_val(t);
    }
    if (kw("MID$")) {
        int n = args(a, 2, 3);
        if (n < 0) return str_val(tmp());
        const char *s = want_str(a[0]);
        num L = (num)strlen(s), st = want_num(a[1]) - 1, len = n == 3 ? want_num(a[2]) : L;
        if (st < 0) st = 0;
        if (st > L) st = L;
        if (len < 0) len = 0;
        if (st + len > L) len = L - st;
        char *t = tmp();
        memcpy(t, s + st, (size_t)len);
        t[len] = 0;
        return str_val(t);
    }
    if (kw("INSTR")) {
        if (args(a, 2, 2) < 0) return num_val(0);
        const char *s = want_str(a[0]), *f = want_str(a[1]);
        int fl = (int)strlen(f);
        for (int i = 0; s[i]; i++) if (!memcmp_(s + i, f, fl)) return num_val(i + 1);
        return num_val(0);
    }
    return none;
}

// ================================================================ 敘述
static const uint32_t dos_palette[16] = {
    0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
    0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF,
};
static uint32_t cur_fg = 0xC0C0C0, cur_bg = 0x000000;

static void goto_line(num n) {
    int i = find_line(n);
    if (i < 0) { fail("Undefined line number"); return; }
    jump_to = i;
    jump_pos = 0;
}

static void st_print(void) {
    int newline = 1;
    for (;;) {
        if (end_of_stmt()) break;
        if (*p == ';') { p++; newline = 0; continue; }
        if (*p == ',') { p++; newline = 0; do out(" "); while (out_col % 14); continue; }
        struct val v = expr();
        if (error) return;
        if (v.str) out(v.s);
        else { char b[24]; num_to_str(v.n, b); out(b); }
        newline = 1;
    }
    if (newline) out("\n");
}

static void st_input(void) {
    skip();
    if (*p == '"') {
        struct val v = atom();
        out(v.s);
        skip();
        if (*p == ';') { p++; out("? "); } else if (*p == ',') p++;
    } else {
        out("? ");
    }
    char line[160];
    readline(line, sizeof(line));
    out_col = 0;
    const char *q = line;
    for (;;) {
        struct ref r;
        if (!get_ref(&r)) return;
        char field[160];
        int n = 0;
        while (*q && *q != ',') { if (n < 159) field[n++] = *q; q++; }
        field[n] = 0;
        if (*q == ',') q++;
        if (r.str) copy_str(r.s, field); else *r.n = str_to_num(field);
        skip();
        if (*p != ',') break;
        p++;
    }
}

static void st_let(void) {
    struct ref r;
    if (!get_ref(&r)) return;
    if (!expect('=')) return;
    struct val v = expr();
    if (error) return;
    if (r.str) copy_str(r.s, want_str(v)); else *r.n = want_num(v);
}

// FOR 的條件一開始就不成立：往後找到對應的 NEXT，跳到它後面
static void skip_to_next(void) {
    int depth = 0, line = cur;
    const char *q = p;
    for (;;) {
        while (*q) {
            if (*q == '"') { q++; while (*q && *q != '"') q++; if (*q) q++; continue; }
            const char *save = p; p = q;
            if (kw("FOR")) depth++;
            else if (kw("NEXT")) {
                if (depth == 0) {
                    while (*p && *p != ':') p++;   // 略過 NEXT 後面的變數名稱
                    jump_to = line; jump_pos = p;
                    return;
                }
                depth--;
            } else p++;
            q = p; p = save;
        }
        if (line == DIRECT || ++line >= nprog) { fail("FOR without NEXT"); return; }
        q = prog[line].text;
    }
}

static void st_for(void) {
    char name[16];
    if (!read_name(name)) { fail("Syntax error"); return; }
    int vi = make_var(name, V_NUM, 0);
    if (vi < 0 || !expect('=')) return;
    num start = want_num(expr());
    if (!kw("TO")) { fail("Syntax error"); return; }
    num limit = want_num(expr()), step = 1;
    if (kw("STEP")) step = want_num(expr());
    if (error) return;
    if (step == 0) { fail("STEP 0"); return; }
    vars[vi].n = start;
    for (int i = 0; i < nfor; i++) if (fors[i].var == vi) { nfor = i; break; }   // 同一個變數重新開始
    if ((step > 0 && start > limit) || (step < 0 && start < limit)) { skip_to_next(); return; }
    if (nfor >= MAXFOR) { fail("Too many nested FORs"); return; }
    fors[nfor].var = vi; fors[nfor].limit = limit; fors[nfor].step = step;
    fors[nfor].line = cur; fors[nfor].pos = p;
    nfor++;
}

static void st_next(void) {
    for (;;) {
        char name[16];
        int vi = -1;
        skip();
        if (is_alpha(*p)) { read_name(name); vi = find_var(name, V_NUM); }
        int i = nfor - 1;
        if (vi >= 0) while (i >= 0 && fors[i].var != vi) i--;
        if (i < 0) { fail("NEXT without FOR"); return; }
        nfor = i + 1;
        struct var *v = &vars[fors[i].var];
        v->n += fors[i].step;
        if ((fors[i].step > 0 && v->n <= fors[i].limit) || (fors[i].step < 0 && v->n >= fors[i].limit)) {
            jump_to = fors[i].line;
            jump_pos = fors[i].pos;
            return;
        }
        nfor = i;                                  // 迴圈結束
        skip();
        if (*p != ',') return;
        p++;
    }
}

static void st_if(void) {
    num c = want_num(expr());
    if (error) return;
    int has_then = kw("THEN");
    if (!has_then && !at_kw("GOTO")) { fail("Syntax error"); return; }
    if (c) {
        skip();
        if (has_then && is_digit(*p)) goto_line(want_num(atom()));
        resume = 1;
        return;                                    // 成立：繼續執行 THEN 後面的敘述（遇到 ELSE 就停）
    }
    // 不成立：找同一行的 ELSE（跳過字串）
    while (*p) {
        if (*p == '"') { p++; while (*p && *p != '"') p++; if (*p) p++; continue; }
        if ((p[-1] == ' ' || p[-1] == ':') && kw("ELSE")) {
            skip();
            if (is_digit(*p)) goto_line(want_num(atom()));
            else resume = 1;
            return;
        }
        p++;
    }
}

static void st_dim(void) {
    do {
        char name[16];
        if (!read_name(name) || !expect('(')) { fail("Syntax error"); return; }
        num size = want_num(expr());
        if (error || !expect(')')) return;
        if (size < 0 || size > 20000) { fail("Bad array size"); return; }
        int str = name[strlen(name) - 1] == '$';
        if (find_var(name, str ? V_STRARR : V_NUMARR) >= 0) { fail("Array already dimensioned"); return; }
        make_var(name, str ? V_STRARR : V_NUMARR, (int)size);
        skip();
    } while (!error && *p == ',' && p++);
}

// READ：從 DATA 一個一個拿值
static int next_data(char *field) {
    for (;;) {
        if (data_pos && *data_pos) {
            const char *q = data_pos;
            while (*q == ' ' || *q == ',') q++;
            if (*q && *q != ':') {
                int n = 0;
                if (*q == '"') { q++; while (*q && *q != '"') { if (n < STRMAX) field[n++] = *q; q++; } if (*q) q++; }
                else { while (*q && *q != ',' && *q != ':') { if (n < STRMAX) field[n++] = *q; q++; } while (n && field[n - 1] == ' ') n--; }
                field[n] = 0;
                data_pos = q;
                return 1;
            }
        }
        // 找下一個 DATA
        data_pos = 0;
        while (data_line < nprog) {
            const char *t = prog[data_line++].text;
            while (*t == ' ') t++;
            if ((t[0] | 32) == 'd' && (t[1] | 32) == 'a' && (t[2] | 32) == 't' && (t[3] | 32) == 'a' && !is_alnum(t[4])) { data_pos = t + 4; break; }
        }
        if (!data_pos) return 0;
    }
}
static void st_read(void) {
    do {
        struct ref r;
        if (!get_ref(&r)) return;
        char field[STRMAX + 1];
        if (!next_data(field)) { fail("Out of DATA"); return; }
        if (r.str) copy_str(r.s, field); else *r.n = str_to_num(field);
        skip();
    } while (*p == ',' && p++);
}

static void statement(void) {
    skip();
    if (*p == '?') { p++; st_print(); return; }
    if (*p == '\'' || kw("REM") || kw("DATA")) { while (*p) p++; return; }
    if (kw("PRINT")) { st_print(); return; }
    if (kw("INPUT")) { st_input(); return; }
    if (kw("LET")) { st_let(); return; }
    if (kw("IF")) { st_if(); return; }
    if (kw("GOTO")) { goto_line(want_num(expr())); return; }
    if (kw("GOSUB")) {
        num n = want_num(expr());
        if (error) return;
        if (ngosub >= MAXGOSUB) { fail("Too many nested GOSUBs"); return; }
        gosubs[ngosub].line = cur; gosubs[ngosub].pos = p; ngosub++;
        goto_line(n);
        return;
    }
    if (kw("RETURN")) {
        if (!ngosub) { fail("RETURN without GOSUB"); return; }
        ngosub--;
        jump_to = gosubs[ngosub].line; jump_pos = gosubs[ngosub].pos;
        return;
    }
    if (kw("FOR")) { st_for(); return; }
    if (kw("NEXT")) { st_next(); return; }
    if (kw("END") || kw("STOP")) { running = 0; return; }
    if (kw("DIM")) { st_dim(); return; }
    if (kw("READ")) { st_read(); return; }
    if (kw("RESTORE")) { data_line = 0; data_pos = 0; return; }
    if (kw("CLS")) { cls(); out_col = 0; return; }
    if (kw("COLOR")) {
        num f = want_num(expr());
        skip();
        if (*p == ',') { p++; num b = want_num(expr()); if (b >= 0 && b < 16) cur_bg = dos_palette[b]; }
        if (f >= 0 && f < 16) cur_fg = dos_palette[f];
        color(cur_fg, cur_bg);
        return;
    }
    if (kw("LOCATE")) {
        num r = want_num(expr()), c = 1;
        skip();
        if (*p == ',') { p++; c = want_num(expr()); }
        if (!error) { gotoxy((int)c - 1, (int)r - 1); out_col = (int)c - 1; }
        return;
    }
    if (kw("SLEEP")) { num s = end_of_stmt() ? 1 : want_num(expr()); if (!error) sleep((int)(s * 1000)); return; }
    if (kw("WAIT")) { num ms = want_num(expr()); if (!error) sleep((int)ms); return; }
    if (kw("RANDOMIZE")) { num s = end_of_stmt() ? (num)ticks() : want_num(expr()); srand((uint32_t)s); return; }
    if (kw("BEEP")) return;                       // MYDOS 還沒有喇叭驅動，先什麼都不做
    if (is_alpha(*p)) { st_let(); return; }       // 省略 LET 的指定：X = 5
    fail("Syntax error");
}

// 執行目前這一行（從 p 開始），直到行尾、要跳行、出錯或結束
static void exec_line(void) {
    while (running && !error && jump_to == NONE) {
        skip();
        if (*p == 0) return;
        if (*p == ':') { p++; continue; }
        if (kw("ELSE")) { while (*p) p++; return; } // 執行 THEN 那段遇到 ELSE：這行結束
        resume = 0;
        statement();
        if (error || jump_to != NONE || !running) return;
        if (resume) continue;
        skip();
        if (*p && *p != ':' && *p != '\'' && !at_kw("ELSE")) { fail("Syntax error"); return; }
    }
}

static void run_from(int line, const char *pos) {
    running = 1;
    error = 0;
    cur = line;
    p = pos;
    while (running && !error) {
        jump_to = NONE;
        exec_line();
        if (error || !running) break;
        if (jump_to != NONE) { cur = jump_to; p = jump_pos ? jump_pos : line_text(cur); continue; }
        if (cur == DIRECT || ++cur >= nprog) break;
        p = prog[cur].text;
    }
    running = 0;
    if (out_col) out("\n");
    color(C_GRAY, C_BLACK);
    cur_fg = 0xC0C0C0; cur_bg = 0;
}

static void clear_vars(void) { nvars = 0; heap_used = 0; nfor = 0; ngosub = 0; data_line = 0; data_pos = 0; }

static void run_program(void) {
    clear_vars();
    srand((uint32_t)ticks());
    if (nprog) run_from(0, prog[0].text);
}

// ================================================================ 程式的行
static void store_line(int n, const char *text) {
    while (*text == ' ') text++;
    int i = find_line(n);
    if (!*text) {                                  // 只有行號：刪掉那一行
        if (i >= 0) { for (int j = i; j < nprog - 1; j++) prog[j] = prog[j + 1]; nprog--; }
        return;
    }
    int L = (int)strlen(text);
    if (pool_used + L + 1 > (int)sizeof(pool)) { fail("Program too big"); return; }
    char *t = pool + pool_used;
    memcpy(t, text, L + 1);
    pool_used += L + 1;
    if (i >= 0) { prog[i].text = t; return; }
    if (nprog >= MAXLINES) { fail("Program too long"); return; }
    int j = nprog;
    while (j > 0 && prog[j - 1].num > n) { prog[j] = prog[j - 1]; j--; }
    prog[j].num = n;
    prog[j].text = t;
    nprog++;
}

static void new_program(void) { nprog = 0; pool_used = 0; clear_vars(); }

static int load_file(const char *name) {
    int fd = open(name, MYDOS_O_READ);
    if (fd < 0) { out("?File not found\n"); return 0; }
    new_program();
    char buf[512], line[256];
    int n, L = 0, auto_num = 0, eof = 0;
    while (!eof && (n = read(fd, buf, sizeof(buf))) > 0) {
        for (int i = 0; i <= n; i++) {
            char c = i < n ? buf[i] : 0;
            if (i == n) break;
            if (c == 26) { eof = 1; c = '\n'; }
            if (c == '\r') continue;
            if (c != '\n') { if (L < 255) line[L++] = c; continue; }
            line[L] = 0;
            const char *q = line;
            while (*q == ' ') q++;
            if (*q) {
                if (is_digit(*q)) { int num_ = 0; while (is_digit(*q)) num_ = num_ * 10 + (*q++ - '0'); store_line(num_, q); auto_num = num_; }
                else { auto_num += 10; store_line(auto_num, q); }   // 沒寫行號：自動編 10、20、30…
            }
            L = 0;
            if (eof) break;
        }
    }
    if (L) { line[L] = 0; const char *q = line; while (*q == ' ') q++;
        if (*q) { if (is_digit(*q)) { int num_ = 0; while (is_digit(*q)) num_ = num_ * 10 + (*q++ - '0'); store_line(num_, q); } else store_line(auto_num + 10, q); } }
    close(fd);
    return 1;
}

static void save_file(const char *name) {
    int fd = open(name, MYDOS_O_WRITE);
    if (fd < 0) { out("?Cannot save\n"); return; }
    for (int i = 0; i < nprog; i++) {
        char ln[24];
        num_to_str(prog[i].num, ln);
        write(fd, ln, (int)strlen(ln));
        write(fd, " ", 1);
        write(fd, prog[i].text, (int)strlen(prog[i].text));
        write(fd, "\r\n", 2);
    }
    if (close(fd) < 0) out("?Disk error\n"); else out("Saved.\n");
}

static void list_program(void) {
    for (int i = 0; i < nprog; i++) {
        char ln[24];
        num_to_str(prog[i].num, ln);
        out(ln); out(" "); out(prog[i].text); out("\n");
    }
}

// 互動模式指令後面的檔名：可以有引號，也可以沒有
static void file_arg(char *name) {
    skip();
    int n = 0;
    if (*p == '"') p++;
    while (*p && *p != '"' && *p != ' ' && n < 60) name[n++] = (char)toupper(*p++);
    name[n] = 0;
    if (n && !strchr_(name, '.')) { name[n++] = '.'; name[n++] = 'B'; name[n++] = 'A'; name[n++] = 'S'; name[n] = 0; }
}

int main(int argc, char **argv) {
    color(C_GRAY, C_BLACK);
    if (argc > 1) {                                 // BASIC 檔名：執行完就回 DOS
        char name[64];
        int n = 0;
        for (const char *s = argv[1]; *s && n < 59; s++) name[n++] = (char)toupper(*s);
        name[n] = 0;
        int dot = 0;
        for (int i = 0; i < n; i++) if (name[i] == '.') dot = 1;
        if (!dot) strcpy(name + n, ".BAS");
        if (!load_file(name)) return 1;
        run_program();
        return error ? 1 : 0;
    }

    out("MYDOS BASIC 1.0 (integer edition)\n");
    out("Type a numbered line to store it, RUN to run, LIST, NEW, LOAD, SAVE, BYE to quit.\n");
    out("Ok\n");
    for (;;) {
        readline(direct, sizeof(direct));
        out_col = 0;
        p = direct;
        error = 0;
        skip();
        if (!*p) continue;
        if (is_digit(*p)) {                         // 有行號：存起來
            int n = 0;
            while (is_digit(*p)) n = n * 10 + (*p++ - '0');
            cur = DIRECT;
            store_line(n, p);
            continue;
        }
        cur = DIRECT;
        if (kw("BYE") || kw("SYSTEM") || kw("EXIT")) break;
        if (kw("RUN")) { run_program(); }
        else if (kw("LIST")) { list_program(); }
        else if (kw("NEW")) { new_program(); }
        else if (kw("LOAD")) { char f[64]; file_arg(f); if (f[0] && load_file(f)) out("Loaded.\n"); }
        else if (kw("SAVE")) { char f[64]; file_arg(f); if (f[0]) save_file(f); else out("?Missing file name\n"); }
        else { run_from(DIRECT, p); }             // 沒有行號：馬上執行（例如 PRINT 2+3）
        out("Ok\n");
    }
    return 0;
}
