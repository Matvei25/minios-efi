#ifndef FS_H
#define FS_H
#include <stdint.h>

#define FS_MAX_FILES 24
#define FS_NAME_LEN  24
#define FS_MAX_SIZE  1024

typedef struct {
    char name[FS_NAME_LEN];
    char data[FS_MAX_SIZE];
    int size;
    int used;
} File;

int   fs_init(void *img_handle);    /* img_handle = EFI_HANDLE */
int   fs_save(void);
int   fs_load(void);
void  fs_format(void);
File *fs_find(const char *name);
File *fs_create(const char *name);
int   fs_write(const char *name, const char *data, int len);
const char *fs_read(const char *name, int *len);
int   fs_delete(const char *name);
File *fs_at(int i);
int   fs_count(void);
int   fs_is_dirty(void);

#endif
