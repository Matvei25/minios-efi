#include <efi.h>
#include <efilib.h>
#include "graphics.h"
#include "keyboard.h"
#include "mouse.h"
#include "desktop.h"
#include "fs.h"

static const char *session_user = "matvey";

/* ---------- helpers ---------- */

static int fmt_uint(char *buf, unsigned int v) {
    char tmp[16]; int n = 0, i = 0;
    if (v == 0) tmp[n++] = '0';
    while (v > 0) { tmp[n++] = '0' + v % 10; v /= 10; }
    while (n--) buf[i++] = tmp[n];
    buf[i] = 0;
    return i;
}

static int fmt_int(char *buf, int v) {
    int i = 0;
    if (v < 0) { buf[i++] = '-'; v = -v; }
    return i + fmt_uint(buf + i, (unsigned int)v);
}

static int str_len(const char *s) {
    int n = 0;
    while (s[n]) n++;
    return n;
}

/* ---------- Counter ---------- */

static int counter = 0;

static void counter_draw(window_t *w) {
    char buf[16];
    fmt_uint(buf, (unsigned int)counter);

    gfx_text(w->x + 12, w->y + 40, "Counter:", w->fg, w->bg);
    gfx_text(w->x + 12, w->y + 60, buf, w->fg, w->bg);

    gfx_fillrect(w->x + 12, w->y + 90, 100, 28, RGB(60, 120, 200));
    gfx_rect(w->x + 12, w->y + 90, 100, 28, RGB(30, 60, 130));
    gfx_text(w->x + 24, w->y + 100, "Increment", C_WHITE, RGB(60, 120, 200));
}

static void counter_click(window_t *w, int lx, int ly, int btn) {
    (void)w; (void)btn;
    if (lx >= 12 && lx < 112 && ly >= 90 && ly < 118)
        counter++;
}

static window_t win_counter = {
    .x = 100, .y = 80, .w = 240, .h = 180,
    .title = "Counter",
    .bg = RGB(240, 240, 240), .fg = C_BLACK,
    .border = RGB(50, 50, 70),
    .titlebar = RGB(70, 120, 200), .title_fg = C_WHITE,
    .on_draw = counter_draw,
    .on_click = counter_click,
};

/* ---------- About ---------- */

static void about_draw(window_t *w) {
    gfx_text(w->x + 12, w->y + 36, "MiniOS Desktop 0.3", w->fg, w->bg);
    gfx_text(w->x + 12, w->y + 56, "C + x86 asm", w->fg, w->bg);
    gfx_text(w->x + 12, w->y + 80, "Drag title bars.", w->fg, w->bg);
    gfx_text(w->x + 12, w->y + 96, "Click x to close.", w->fg, w->bg);
    gfx_text(w->x + 12, w->y + 120, "Type in Notepad!", w->fg, w->bg);
}

static window_t win_about = {
    .x = 420, .y = 220, .w = 280, .h = 150,
    .title = "About",
    .bg = RGB(240, 240, 240), .fg = C_BLACK,
    .border = RGB(50, 50, 70),
    .titlebar = RGB(120, 180, 90), .title_fg = C_WHITE,
    .on_draw = about_draw,
};

/* ---------- Notepad ---------- */

#define NOTE_COLS 40
#define NOTE_ROWS 20
#define NOTE_TX 12
#define NOTE_TY 46

static char note[NOTE_ROWS][NOTE_COLS];
static int note_len[NOTE_ROWS];
static int note_r = 0, note_c = 0;
static char note_file[FS_NAME_LEN] = "note.txt";
static int note_dirty = 0;

static void notepad_clear(void) {
    for (int r = 0; r < NOTE_ROWS; r++) note_len[r] = 0;
    note_r = 0; note_c = 0; note_dirty = 0;
}

static void notepad_load(const char *name) {
    int i = 0;
    while (name[i] && i < FS_NAME_LEN - 1) { note_file[i] = name[i]; i++; }
    note_file[i] = 0;

    notepad_clear();
    int len = 0;
    const char *data = fs_read(note_file, &len);
    if (!data) return;

    int r = 0, c = 0;
    for (int k = 0; k < len && r < NOTE_ROWS; k++) {
        char ch = data[k];
        if (ch == '\n') { note_len[r] = c; r++; c = 0; }
        else if (c < NOTE_COLS) note[r][c++] = ch;
    }
    if (r < NOTE_ROWS) note_len[r] = c;
    note_r = 0;
    note_c = note_len[0];
}

static void notepad_save(void) {
    char buf[FS_MAX_SIZE];
    int n = 0;
    int last = NOTE_ROWS - 1;
    while (last > 0 && note_len[last] == 0) last--;   /* не тащим пустые строки в файл */
    for (int r = 0; r <= last; r++) {
        for (int c = 0; c < note_len[r] && n < FS_MAX_SIZE - 2; c++)
            buf[n++] = note[r][c];
        if (n < FS_MAX_SIZE - 2) buf[n++] = '\n';
    }
    buf[n] = 0;
    fs_write(note_file, buf, n);
    note_dirty = 0;
}

static void notepad_draw(window_t *w) {
    gfx_text(w->x + 12, w->y + 30, note_file, RGB(90, 90, 110), w->bg);

    int bx = w->x + w->w - 60;
    gfx_fillrect(bx, w->y + 26, 48, 16, RGB(80, 160, 90));
    gfx_rect(bx, w->y + 26, 48, 16, RGB(40, 100, 50));
    gfx_text(bx + 8, w->y + 30, "Save", C_WHITE, RGB(80, 160, 90));

    for (int r = 0; r < NOTE_ROWS; r++)
        for (int c = 0; c < note_len[r]; c++)
            gfx_putchar(w->x + NOTE_TX + c * 8, w->y + NOTE_TY + r * 8,
                        note[r][c], w->fg, w->bg);

    /* каретка */
    gfx_fillrect(w->x + NOTE_TX + note_c * 8, w->y + NOTE_TY + note_r * 8,
                 1, 8, C_BLACK);
}

static void notepad_key(window_t *w, char c) {
    (void)w;
    if (c == '\n') {
        if (note_r < NOTE_ROWS - 1) note_r++;
        note_c = note_len[note_r];
        note_dirty = 1;
        return;
    }
    if (c == '\b') {
        if (note_c > 0) {
            for (int i = note_c - 1; i < note_len[note_r] - 1; i++)
                note[note_r][i] = note[note_r][i + 1];
            note_len[note_r]--;
            note_c--;
        } else if (note_r > 0) {
            note_r--;
            note_c = note_len[note_r];
        }
        note_dirty = 1;
        return;
    }
    if (c < 32 || c > 126) return;
    if (note_len[note_r] >= NOTE_COLS) {
        if (note_r < NOTE_ROWS - 1) { note_r++; note_c = note_len[note_r]; }
        if (note_len[note_r] >= NOTE_COLS) return;
    }
    for (int i = note_len[note_r]; i > note_c; i--)
        note[note_r][i] = note[note_r][i - 1];
    note[note_r][note_c++] = c;
    note_len[note_r]++;
    note_dirty = 1;
}

static void notepad_click(window_t *w, int lx, int ly, int btn) {
    (void)btn;
    if (ly >= 26 && ly < 42 && lx >= w->w - 60 && lx < w->w - 12) {
        notepad_save();
        return;
    }
    int r = (ly - NOTE_TY) / 8;
    int c = (lx - NOTE_TX) / 8;
    if (r < 0 || r >= NOTE_ROWS) return;
    if (c < 0) c = 0;
    if (c > note_len[r]) c = note_len[r];
    note_r = r;
    note_c = c;
}

static window_t win_notepad = {
    .x = 130, .y = 100, .w = 350, .h = 220,
    .title = "Notepad",
    .bg = RGB(250, 250, 245), .fg = C_BLACK,
    .border = RGB(50, 50, 70),
    .titlebar = RGB(70, 120, 200), .title_fg = C_WHITE,
    .on_draw = notepad_draw,
    .on_click = notepad_click,
    .on_key = notepad_key,
};

/* ---------- Calculator ---------- */

static char calc_expr[32];
static int calc_len = 0;
static int calc_result = 0;
static int calc_showing_result = 0;

static int calc_eval(const char *s) {
    int acc = 0, num = 0;
    char op = '+';
    int i = 0;
    for (;;) {
        num = 0;
        while (s[i] >= '0' && s[i] <= '9') num = num * 10 + (s[i++] - '0');
        if (op == '+') acc += num;
        else if (op == '-') acc -= num;
        else if (op == '*') acc *= num;
        else if (op == '/' && num != 0) acc /= num;
        if (!s[i]) break;
        op = s[i++];
        if (op != '+' && op != '-' && op != '*' && op != '/') break;
    }
    return acc;
}

#define CALC_BTN_W 50
#define CALC_BTN_H 26
#define CALC_BX 10
#define CALC_BY 54
#define CALC_STEP_X (CALC_BTN_W + 4)
#define CALC_STEP_Y (CALC_BTN_H + 4)

static const char *calc_labels[5][4] = {
    { "7", "8", "9", "/" },
    { "4", "5", "6", "*" },
    { "1", "2", "3", "-" },
    { "0", ".", "C", "+" },
    { "=", 0, 0, 0 },
};

static void calc_draw(window_t *w) {
    char buf[24];

    gfx_fillrect(w->x + 10, w->y + 26, w->w - 20, 22, RGB(30, 34, 44));
    gfx_rect(w->x + 10, w->y + 26, w->w - 20, 22, RGB(90, 100, 120));

    if (calc_showing_result) {
        fmt_int(buf, calc_result);
        int n = str_len(buf);
        gfx_text(w->x + w->w - 16 - n * 8, w->y + 33, buf,
                 RGB(120, 230, 140), RGB(30, 34, 44));
    } else {
        for (int i = 0; i < calc_len; i++)
            gfx_putchar(w->x + w->w - 16 - (calc_len - i) * 8, w->y + 33,
                        calc_expr[i], C_WHITE, RGB(30, 34, 44));
    }

    for (int r = 0; r < 5; r++) {
        for (int c = 0; c < 4; c++) {
            const char *lbl = calc_labels[r][c];
            if (!lbl) continue;
            int bx = w->x + CALC_BX + c * CALC_STEP_X;
            int by = w->y + CALC_BY + r * CALC_STEP_Y;
            int bw = (r == 4) ? (CALC_BTN_W * 4 + 12) : CALC_BTN_W;
            uint32_t col = RGB(225, 228, 235);
            if (r == 3 && c == 2) col = RGB(230, 120, 110);
            if (r == 4) col = RGB(110, 170, 240);
            gfx_fillrect(bx, by, bw, CALC_BTN_H, col);
            gfx_rect(bx, by, bw, CALC_BTN_H, RGB(120, 130, 150));
            gfx_text(bx + (bw - 8) / 2, by + 9, lbl, C_BLACK, col);
        }
    }
}

static void calc_press(char k) {
    if (k == 'C') {
        calc_len = 0; calc_expr[0] = 0;
        calc_showing_result = 0;
        return;
    }
    if (k == '=') {
        if (calc_len > 0) {
            calc_result = calc_eval(calc_expr);
            calc_showing_result = 1;
        }
        return;
    }
    if (calc_len >= 30) return;
    if (calc_showing_result) {
        calc_len = 0;
        calc_showing_result = 0;
    }
    calc_expr[calc_len++] = k;
    calc_expr[calc_len] = 0;
}

static void calc_click(window_t *w, int lx, int ly, int btn) {
    (void)w; (void)btn;
    int c = (lx - CALC_BX) / CALC_STEP_X;
    int r = (ly - CALC_BY) / CALC_STEP_Y;
    if (r < 0 || r > 4 || c < 0 || c > 3) return;
    if (r == 4) { calc_press('='); return; }
    const char *lbl = calc_labels[r][c];
    if (lbl) calc_press(lbl[0]);
}

static void calc_key(window_t *w, char c) {
    (void)w;
    if ((c >= '0' && c <= '9') || c == '.' || c == '+' || c == '-' ||
        c == '*' || c == '/') {
        calc_press(c);
    } else if (c == 'x' || c == 'X') {
        calc_press('*');
    } else if (c == '\n' || c == '=') {
        calc_press('=');
    } else if (c == '\b') {
        if (calc_len > 0 && !calc_showing_result) { calc_len--; calc_expr[calc_len] = 0; }
    } else if (c == 'c' || c == 'C') {
        calc_press('C');
    }
}

static window_t win_calculator = {
    .x = 160, .y = 120, .w = 236, .h = 226,
    .title = "Calculator",
    .bg = RGB(240, 240, 240), .fg = C_BLACK,
    .border = RGB(50, 50, 70),
    .titlebar = RGB(70, 120, 200), .title_fg = C_WHITE,
    .on_draw = calc_draw,
    .on_click = calc_click,
    .on_key = calc_key,
};

/* ---------- Terminal ---------- */

#define TERM_COLS 44
#define TERM_ROWS 22
#define TERM_TX 10
#define TERM_TY 28
#define TERM_MAXLINES 256

static char term_lines[TERM_MAXLINES][TERM_COLS + 1];
static int term_count = 0;
static char term_input[TERM_COLS];
static int term_inlen = 0;

static void term_push(const char *s) {
    if (term_count >= TERM_MAXLINES) {
        for (int i = 1; i < TERM_MAXLINES; i++)
            for (int j = 0; j <= TERM_COLS; j++)
                term_lines[i - 1][j] = term_lines[i][j];
        term_count--;
    }
    int i = 0;
    while (s[i] && i < TERM_COLS) { term_lines[term_count][i] = s[i]; i++; }
    term_lines[term_count][i] = 0;
    term_count++;
}

static void term_time(char *out) {
    EFI_TIME t;
    int i = 0;
    if (EFI_ERROR(uefi_call_wrapper(RT->GetTime, 2, &t, NULL))) { out[0] = 0; return; }
    int h = t.Hour, m = t.Minute, s = t.Second;
    out[i++] = '0' + h / 10; out[i++] = '0' + h % 10; out[i++] = ':';
    out[i++] = '0' + m / 10; out[i++] = '0' + m % 10; out[i++] = ':';
    out[i++] = '0' + s / 10; out[i++] = '0' + s % 10; out[i] = 0;
}

static int cmd_is(const char *cmd, const char *s) {
    int i = 0;
    while (cmd[i] && cmd[i] == s[i]) i++;
    return cmd[i] == 0 && s[i] == 0;
}

static int cmd_pref(const char *cmd, const char *pre) {
    int i = 0;
    while (pre[i] && cmd[i] == pre[i]) i++;
    return pre[i] == 0;
}

static int term_uint(char *out, unsigned int v) {
    char tmp[12]; int n = 0, i = 0;
    if (v == 0) tmp[n++] = '0';
    while (v > 0) { tmp[n++] = '0' + v % 10; v /= 10; }
    while (n--) out[i++] = tmp[n];
    out[i] = 0;
    return i;
}

static void term_run(void) {
    char buf[TERM_COLS + 1];
    term_input[term_inlen] = 0;

    int i = 0;
    buf[i++] = '>';
    buf[i++] = ' ';
    for (int j = 0; j < term_inlen && i < TERM_COLS; j++) buf[i++] = term_input[j];
    buf[i] = 0;
    term_push(buf);

    if (term_inlen == 0) return;

    if (cmd_is(term_input, "help")) {
        term_push("help   - this list");
        term_push("ver    - version");
        term_push("time   - read RTC clock");
        term_push("echo X - print X");
        term_push("ls     - list files");
        term_push("cat F  - show file F");
        term_push("rm F   - delete file F");
        term_push("whoami - current user");
        term_push("sync   - save FS to disk image");
        term_push("format - wipe disk, default files");
        term_push("clear  - clear screen");
        term_push("halt   - stop the OS");
    } else if (cmd_is(term_input, "ver")) {
        term_push("MiniOS 0.3 (vibecoded)");
    } else if (cmd_is(term_input, "time")) {
        char t[16];
        term_time(t);
        term_push("RTC: ");
        term_push(t);
    } else if (term_input[0] == 'e' && term_input[1] == 'c' &&
               term_input[2] == 'h' && term_input[3] == 'o' &&
               term_input[4] == ' ') {
        term_push(term_input + 5);
    } else if (cmd_pref(term_input, "cat ")) {
        int len = 0;
        const char *d = fs_read(term_input + 4, &len);
        if (!d) {
            term_push("no such file");
        } else {
            char line[TERM_COLS + 1];
            int li = 0;
            for (int k = 0; k <= len; k++) {
                char ch = (k < len) ? d[k] : '\n';
                if (ch == '\n') {
                    line[li] = 0;
                    term_push(line);
                    li = 0;
                } else if (li < TERM_COLS) {
                    line[li++] = ch;
                }
            }
        }
    } else if (cmd_is(term_input, "ls")) {
        char line[TERM_COLS + 1];
        int any = 0;
        for (int i = 0; i < FS_MAX_FILES; i++) {
            File *f = fs_at(i);
            if (!f) continue;
            any = 1;
            int n = 0;
            for (int j = 0; f->name[j] && n < 22; j++) line[n++] = f->name[j];
            line[n++] = ' ';
            char num[12];
            term_uint(num, (unsigned)f->size);
            for (int j = 0; num[j] && n < TERM_COLS - 1; j++) line[n++] = num[j];
            line[n++] = 'b';
            line[n] = 0;
            term_push(line);
        }
        if (!any) term_push("(empty)");
    } else if (cmd_pref(term_input, "rm ")) {
        term_push(fs_delete(term_input + 3) ? "removed" : "no such file");
    } else if (cmd_is(term_input, "whoami")) {
        term_push(session_user);
    } else if (cmd_is(term_input, "sync")) {
        term_push(fs_save() ? "saved to disk" : "disk error");
    } else if (cmd_is(term_input, "format")) {
        fs_format();
        term_push("disk formatted");
    } else if (cmd_is(term_input, "clear")) {
        term_count = 0;
    } else if (cmd_is(term_input, "halt")) {
        desktop.running = 0;
    } else {
        term_push("unknown command, try 'help'");
    }
    term_inlen = 0;
}

static void term_draw(window_t *w) {
    int rows = TERM_ROWS - 2;
    int first = term_count > rows ? term_count - rows : 0;
    for (int r = 0; r < term_count - first; r++)
        gfx_text(w->x + TERM_TX, w->y + TERM_TY + r * 8,
                 term_lines[first + r], RGB(160, 240, 160), RGB(12, 16, 20));

    int base = w->y + TERM_TY + rows * 8;
    gfx_text(w->x + TERM_TX, base, ">", RGB(160, 240, 160), RGB(12, 16, 20));
    for (int j = 0; j < term_inlen; j++)
        gfx_putchar(w->x + TERM_TX + (2 + j) * 8, base, term_input[j],
                    RGB(160, 240, 160), RGB(12, 16, 20));
    gfx_fillrect(w->x + TERM_TX + (2 + term_inlen) * 8, base, 1, 8, RGB(160, 240, 160));
}

static void term_key(window_t *w, char c) {
    (void)w;
    if (c == '\n') { term_run(); return; }
    if (c == '\b') { if (term_inlen > 0) term_inlen--; return; }
    if (c < 32 || c > 126) return;
    if (term_inlen < TERM_COLS - 4) term_input[term_inlen++] = c;
}

static window_t win_terminal = {
    .x = 100, .y = 80, .w = 380, .h = 220,
    .title = "Terminal",
    .bg = RGB(12, 16, 20), .fg = RGB(160, 240, 160),
    .border = RGB(50, 70, 60),
    .titlebar = RGB(40, 60, 50), .title_fg = C_WHITE,
    .on_draw = term_draw,
    .on_key = term_key,
};

/* ---------- File Manager ---------- */

static int fm_sel = -1;

static void fm_draw(window_t *w) {
    gfx_text(w->x + 12, w->y + 28, "RAM disk (/):", RGB(90, 90, 110), w->bg);

    int row = 0;
    for (int i = 0; i < FS_MAX_FILES && row < 8; i++) {
        File *f = fs_at(i);
        if (!f) continue;
        int y = w->y + 48 + row * 14;
        uint32_t bg = (i == fm_sel) ? RGB(200, 220, 250) : w->bg;
        if (i == fm_sel) gfx_fillrect(w->x + 8, y - 3, w->w - 16, 14, bg);
        gfx_text(w->x + 14, y, f->name, C_BLACK, bg);
        char num[12];
        fmt_uint(num, (unsigned)f->size);
        gfx_text(w->x + w->w - 64, y, num, RGB(90, 90, 110), bg);
        row++;
    }
    if (row == 0)
        gfx_text(w->x + 14, w->y + 48, "(no files)", RGB(120, 120, 140), w->bg);

    gfx_fillrect(w->x + 10, w->y + w->h - 34, 64, 20, RGB(90, 160, 100));
    gfx_rect(w->x + 10, w->y + w->h - 34, 64, 20, RGB(40, 100, 50));
    gfx_text(w->x + 22, w->y + w->h - 27, "New", C_WHITE, RGB(90, 160, 100));

    gfx_fillrect(w->x + 80, w->y + w->h - 34, 64, 20, RGB(210, 110, 100));
    gfx_rect(w->x + 80, w->y + w->h - 34, 64, 20, RGB(140, 60, 50));
    gfx_text(w->x + 92, w->y + w->h - 27, "Del", C_WHITE, RGB(210, 110, 100));

    gfx_text(w->x + 156, w->y + w->h - 27, "click file -> open",
             RGB(120, 120, 140), w->bg);
}

static void fm_new_file(void) {
    char name[FS_NAME_LEN];
    for (int n = 1; n < 100; n++) {
        int i = 0;
        name[i++] = 'f'; name[i++] = 'i'; name[i++] = 'l'; name[i++] = 'e';
        char num[12];
        fmt_uint(num, (unsigned)n);
        for (int j = 0; num[j]; j++) name[i++] = num[j];
        name[i++] = '.'; name[i++] = 't'; name[i++] = 'x'; name[i++] = 't';
        name[i] = 0;
        if (!fs_find(name)) break;
    }
    fs_create(name);
}

static void fm_click(window_t *w, int lx, int ly, int btn) {
    (void)btn;
    int h = w->h;
    if (ly >= h - 34 && ly < h - 14) {
        if (lx >= 10 && lx < 74) { fm_new_file(); return; }
        if (lx >= 80 && lx < 144) {
            File *f = fm_sel >= 0 ? fs_at(fm_sel) : 0;
            if (f) fs_delete(f->name);
            fm_sel = -1;
            return;
        }
    }
    if (ly >= 44 && ly < 44 + 8 * 14) {
        int row = (ly - 44) / 14;
        int cnt = 0;
        for (int i = 0; i < FS_MAX_FILES; i++) {
            File *f = fs_at(i);
            if (!f) continue;
            if (cnt == row) {
                fm_sel = i;
                notepad_load(f->name);
                app_launch(APP_NOTEPAD);
                return;
            }
            cnt++;
        }
    }
}

static window_t win_file_manager = {
    .x = 190, .y = 140, .w = 320, .h = 240,
    .title = "File Manager",
    .bg = RGB(240, 240, 240), .fg = C_BLACK,
    .border = RGB(50, 50, 70),
    .titlebar = RGB(70, 120, 200), .title_fg = C_WHITE,
    .on_draw = fm_draw,
    .on_click = fm_click,
};

/* ---------- launch ---------- */

/* ---------- запуск приложения (init графической сессии) ---------- */

void apps_init(void) {
    notepad_load("note.txt");
    term_push("MiniOS terminal 0.3 (EFI)");
    term_push("type 'help' and press Enter");
    term_push("");
}

void app_launch(int id) {
    window_t *w = 0;

    switch (id) {
        case APP_TERMINAL:     w = &win_terminal; break;
        case APP_NOTEPAD:      w = &win_notepad; break;
        case APP_CALCULATOR:   w = &win_calculator; break;
        case APP_FILE_MANAGER: w = &win_file_manager; break;
        case APP_COUNTER:      w = &win_counter; break;
        case APP_ABOUT:        w = &win_about; break;
        case APP_LOGOUT:
            desktop.running = 0;
            desktop.logout = 1;
            return;
        case APP_HALT:
            desktop.running = 0;
            return;
    }

    if (!w) return;

    // Если окно уже открыто, перемещаем его наверх.
    for (int i = 0; i < desktop.count; i++) {
        if (desktop.windows[i] == w) {
            desktop_remove(w);
            break;
        }
    }

    desktop_add(w);
    desktop_dirty(w->x, w->y, w->w, w->h);
}

/* конец apps.c */
