/* MiniOS EFI: ФС в файле minifs.img на ESP (UEFI SimpleFileSystem) */
#include <efi.h>
#include <efilib.h>
#include "fs.h"

#define FS_MAGIC "MINIFS01"

static File files[FS_MAX_FILES];
static int dirty = 0;
static EFI_FILE *root = NULL;
static const CHAR16 *IMG_NAME = L"minifs.img";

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

int fs_is_dirty(void) { return dirty; }
int fs_count(void) {
    int c = 0;
    for (int i = 0; i < FS_MAX_FILES; i++) if (files[i].used) c++;
    return c;
}
File *fs_at(int i) {
    if (i < 0 || i >= FS_MAX_FILES) return 0;
    return files[i].used ? &files[i] : 0;
}

File *fs_find(const char *name) {
    for (int i = 0; i < FS_MAX_FILES; i++)
        if (files[i].used && s_eq(files[i].name, name)) return &files[i];
    return 0;
}

File *fs_create(const char *name) {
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

int fs_write(const char *name, const char *data, int len) {
    File *f = fs_create(name);
    if (!f) return 0;
    if (len > FS_MAX_SIZE) len = FS_MAX_SIZE;
    for (int i = 0; i < len; i++) f->data[i] = data[i];
    f->size = len;
    dirty = 1;
    return 1;
}

const char *fs_read(const char *name, int *len) {
    File *f = fs_find(name);
    if (!f) return 0;
    if (len) *len = f->size;
    return f->data;
}

int fs_delete(const char *name) {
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

void fs_format(void) {
    for (int i = 0; i < FS_MAX_FILES; i++) {
        files[i].used = 0; files[i].size = 0; files[i].name[0] = 0;
    }
    fs_seed();
}

static int file_open_img(EFI_FILE **out) {
    EFI_STATUS s;
    if (!root) return 0;
    s = uefi_call_wrapper(root->Open, 5, root, out, (CHAR16 *)IMG_NAME,
                          EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE, 0);
    return !EFI_ERROR(s);
}

int fs_load(void) {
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

int fs_save(void) {
    EFI_FILE *fh = NULL;
    UINTN n;
    if (!file_open_img(&fh)) return 0;
    uefi_call_wrapper(fh->SetPosition, 2, fh, 0);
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

int fs_init(void *img_handle) {
    EFI_HANDLE img = (EFI_HANDLE)img_handle;
    EFI_LOADED_IMAGE *li = NULL;
    if (EFI_ERROR(uefi_call_wrapper(BS->HandleProtocol, 3, img, &LoadedImageProtocol, (void **)&li)) || !li)
        return -1;
    root = LibOpenRoot(li->DeviceHandle);
    if (!fs_load()) {
        fs_seed();
        if (root) fs_save();
    }
    return 0;
}
