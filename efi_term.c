/* MiniOS EFI: терминал + ФС в файле minifs.img (UEFI SimpleFileSystem) */
#include <efi.h>
#include <efilib.h>

/* ---------- своя ФС (как в minios-vibecoded: структурно то же самое) ---------- */
#define FS_MAX_FILES 24
#define FS_NAME_LEN  24
#define FS_MAX_SIZE  1024
#define FS_MAGIC     "MINIFS01"

typedef struct {
    char name[FS_NAME_LEN];
    char data[FS_MAX_SIZE];
    int size;
    int used;
} File;

static File files[FS_MAX_FILES];
static int dirty = 0;
static EFI_FILE *root = NULL;
static const CHAR16 *IMG_NAME = L"minifs.img";
static EFI_HANDLE ImageHandle_g;

/* ---------- строковые помощники (без libc) ---------- */
static int s_len(const char *s) { int n = 0; while (s[n]) n++; return n; }
static int s_eq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}
static int s_copy(char *d, const char *s, int max) {
    int i = 0;
    while (s[i] && i < max - 1) { d[i] = s[i]; i++; }
    d[i] = 0;
    return i;
}
static int s_prefix(const char *s, const char *p) {
    while (*p) { if (*s != *p) return 0; s++; p++; }
    return 1;
}

/* ---------- вывод в консоль UEFI ---------- */
static void out(const char *s) {
    CHAR16 buf[128];
    int n = 0;
    while (*s) {
        if (*s == '\n') {
            buf[n++] = '\r'; buf[n++] = '\n';
        } else {
            buf[n++] = (unsigned char)*s;
        }
        s++;
        if (n > 120) { buf[n] = 0; uefi_call_wrapper(ST->ConOut->OutputString, 2, ST->ConOut, buf); n = 0; }
    }
    buf[n] = 0;
    if (n) uefi_call_wrapper(ST->ConOut->OutputString, 2, ST->ConOut, buf);
}
static void out_num(int v) {
    char b[16]; int i = 0;
    if (v == 0) { out("0"); return; }
    if (v < 0) { out("-"); v = -v; }
    while (v > 0) { b[i++] = '0' + (v % 10); v /= 10; }
    char r[16]; int j = 0;
    while (i > 0) r[j++] = b[--i];
    r[j] = 0;
    out(r);
}

/* ---------- ФС в памяти ---------- */
static File *fs_find(const char *name) {
    for (int i = 0; i < FS_MAX_FILES; i++)
        if (files[i].used && s_eq(files[i].name, name)) return &files[i];
    return 0;
}
static File *fs_create(const char *name) {
    File *f = fs_find(name);
    if (f) return f;
    for (int i = 0; i < FS_MAX_FILES; i++) {
        if (!files[i].used) {
            files[i].used = 1;
            s_copy(files[i].name, name, FS_NAME_LEN);
            files[i].size = 0;
            files[i].data[0] = 0;
            dirty = 1;
            return &files[i];
        }
    }
    return 0;
}
static int fs_write(const char *name, const char *data, int len) {
    File *f = fs_create(name);
    if (!f) return 0;
    if (len > FS_MAX_SIZE) len = FS_MAX_SIZE;
    for (int i = 0; i < len; i++) f->data[i] = data[i];
    f->size = len;
    dirty = 1;
    return 1;
}
static int fs_delete(const char *name) {
    File *f = fs_find(name);
    if (!f) return 0;
    f->used = 0; f->size = 0; f->name[0] = 0;
    dirty = 1;
    return 1;
}
static void fs_seed(void) {
    fs_write("readme.txt", "Files live in minifs.img on the ESP.\n", 37);
    fs_write("hello.txt", "hello from MiniOS EFI\n", 22);
    dirty = 1;
}

/* ---------- образ на диске: файл minifs.img ---------- */
static int file_open_img(EFI_FILE **out) {
    EFI_STATUS s;
    if (!root) return 0;
    s = uefi_call_wrapper(root->Open, 5, root, out, (CHAR16 *)IMG_NAME,
                          EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE, 0);
    return !EFI_ERROR(s);
}

static int fs_load(void) {
    EFI_FILE *fh = NULL;
    UINTN n;
    char buf[9];
    if (!file_open_img(&fh)) return 0;
    n = 8;
    buf[8] = 0;
    if (EFI_ERROR(uefi_call_wrapper(fh->Read, 3, fh, &n, buf)) || n != 8 || !s_eq(buf, FS_MAGIC)) {
        uefi_call_wrapper(fh->Close, 1, fh);
        return 0;
    }
    n = sizeof(files);
    if (EFI_ERROR(uefi_call_wrapper(fh->Read, 3, fh, &n, files))) {
        uefi_call_wrapper(fh->Close, 1, fh);
        return 0;
    }
    uefi_call_wrapper(fh->Close, 1, fh);
    return n == sizeof(files);
}

static int fs_save(void) {
    EFI_FILE *fh = NULL;
    UINTN n;
    if (!file_open_img(&fh)) return 0;
    uefi_call_wrapper(fh->SetPosition, 2, fh, 0);
    /* перезаписываем: сначала обрезать не надо — режим CREATE+WRITE поверх */
    n = 8;
    if (EFI_ERROR(uefi_call_wrapper(fh->Write, 3, fh, &n, (void *)FS_MAGIC)) || n != 8) {
        uefi_call_wrapper(fh->Close, 1, fh);
        return 0;
    }
    n = sizeof(files);
    if (EFI_ERROR(uefi_call_wrapper(fh->Write, 3, fh, &n, files)) || n != sizeof(files)) {
        uefi_call_wrapper(fh->Close, 1, fh);
        return 0;
    }
    uefi_call_wrapper(fh->Close, 1, fh);
    dirty = 0;
    return 1;
}

/* ---------- клавиатура ---------- */
static char read_key(void) {
    EFI_INPUT_KEY k;
    UINTN idx;
    for (;;) {
        EFI_STATUS s = uefi_call_wrapper(BS->WaitForEvent, 3, 1, &ST->ConIn->WaitForKey, &idx);
        if (EFI_ERROR(s)) continue;
        s = uefi_call_wrapper(ST->ConIn->ReadKeyStroke, 2, ST->ConIn, &k);
        if (EFI_ERROR(s)) continue;
        if (k.ScanCode) {
            if (k.ScanCode == 0x17) return 27;        /* ESC */
            if (k.ScanCode == 0x08) return 8;         /* backspace */
            return 0;
        }
        return (char)(k.UnicodeChar & 0xff);
    }
}

/* ---------- терминал ---------- */
static char line[256];
static int line_len;

static void cmd_ls(void) {
    int c = 0;
    for (int i = 0; i < FS_MAX_FILES; i++) {
        if (!files[i].used) continue;
        out(files[i].name); out("  "); out_num(files[i].size); out("b\n");
        c++;
    }
    if (!c) out("(empty)\n");
}

static void cmd_cat(const char *arg) {
    File *f = fs_find(arg);
    if (!f) { out("no such file\n"); return; }
    for (int i = 0; i < f->size; i++) {
        char ch = f->data[i];
        char t[2]; t[0] = ch; t[1] = 0;
        if (ch == '\n') out("\n"); else out(t);
    }
    if (f->size == 0 || f->data[f->size - 1] != '\n') out("\n");
}

static const char *skip_sp(const char *s) { while (*s == ' ') s++; return s; }

static void run_cmd(char *ln) {
    char *cmd = ln;
    const char *arg = "";
    for (char *p = ln; *p; p++) {
        if (*p == ' ') { *p = 0; arg = skip_sp(p + 1); break; }
    }
    if (!*cmd && !line_len) return;

    if (s_eq(cmd, "help")) {
        out("ls, cat <f>, write <f> <text>, rm <f>, whoami, sync, format, clear, exit\n");
    } else if (s_eq(cmd, "ls")) {
        cmd_ls();
    } else if (s_eq(cmd, "cat")) {
        cmd_cat(arg);
    } else if (s_eq(cmd, "write")) {
        const char *text = "";
        /* выделим первое слово */
        char nm[FS_NAME_LEN]; int i = 0;
        while (arg[i] && arg[i] != ' ' && i < FS_NAME_LEN - 1) { nm[i] = arg[i]; i++; }
        nm[i] = 0;
        text = arg[i] ? skip_sp(arg + i) : "";
        if (!nm[0]) { out("usage: write <file> <text>\n"); return; }
        if (fs_write(nm, text, s_len(text))) out("ok\n"); else out("fs full\n");
    } else if (s_eq(cmd, "rm")) {
        if (!arg[0]) { out("usage: rm <file>\n"); return; }
        out(fs_delete(arg) ? "deleted\n" : "no such file\n");
    } else if (s_eq(cmd, "whoami")) {
        out("matvey\n");
    } else if (s_eq(cmd, "sync")) {
        if (!root) { out("no filesystem: disk error\n"); return; }
        out(fs_save() ? "saved to minifs.img\n" : "disk error\n");
    } else if (s_eq(cmd, "format")) {
        for (int i = 0; i < FS_MAX_FILES; i++) { files[i].used = 0; files[i].size = 0; files[i].name[0] = 0; }
        fs_seed();
        out("disk formatted\n");
    } else if (s_eq(cmd, "clear")) {
        uefi_call_wrapper(ST->ConOut->ClearScreen, 1, ST->ConOut);
    } else if (s_eq(cmd, "exit") || s_eq(cmd, "quit")) {
        /* выход в EFI Shell */
        out("bye (returning to EFI shell)\r\n");
        uefi_call_wrapper(ST->ConOut->OutputString, 2, ST->ConOut, L"");
        if (dirty) fs_save();
        uefi_call_wrapper(BS->Exit, 4, ImageHandle_g, EFI_SUCCESS, 0, NULL);
    } else if (!cmd[0]) {
        /* пустая строка */
    } else {
        out("unknown command: "); out(cmd); out("\n");
    }
}

EFI_STATUS efi_main(EFI_HANDLE img, EFI_SYSTEM_TABLE *st) {
    InitializeLib(img, st);
    ImageHandle_g = img;

    /* корень файловой системы, с которой загрузились */
    EFI_LOADED_IMAGE *li = NULL;
    if (EFI_ERROR(uefi_call_wrapper(BS->HandleProtocol, 3, img, &LoadedImageProtocol, (void **)&li)) || !li) {
        out("no loaded image protocol\n");
        return EFI_SUCCESS;
    }
    root = LibOpenRoot(li->DeviceHandle);
    if (!root) out("no filesystem root\n");

    if (!fs_load()) {
        fs_seed();
        if (root) fs_save();
    }

    uefi_call_wrapper(ST->ConOut->ClearScreen, 1, ST->ConOut);
    out("MiniOS EFI terminal 0.1\n");
    out("fs: minifs.img (EFI SimpleFileSystem) — type help\n");

    for (;;) {
        out("minios> ");
        line_len = 0;
        for (;;) {
            char c = read_key();
            if (!c) continue;
            if (c == '\r' || c == '\n') { out("\n"); line[line_len] = 0; break; }
            if (c == 8) { if (line_len) { line_len--; out("\b \b"); } continue; }
            if (c == 27) { /* ESC */ line_len = 0; out("^C\n"); line[0] = 0; break; }
            if (c < 32) continue;
            if (line_len < 250) {
                line[line_len++] = c;
                char t[2]; t[0] = c; t[1] = 0; out(t);
            }
        }
        run_cmd(line);
    }
    return EFI_SUCCESS;
}
