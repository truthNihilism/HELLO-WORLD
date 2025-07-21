#ifndef __FILE_H__
#define __FILE_H__
#ifdef __cplusplus
extern "C" {
#endif
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <assert.h>
#include <stddef.h>
#include <stdbool.h>


#define COM_MAX_PATH_LEN       (256)

typedef enum FILE_ERROR_CODE
{
    FILE_INVALID_PARAMETER = 0x01,
    FILE_MAKE_FAILED,
    FILE_STAT_FAILED,
    FILE_REMOVE_FAILED,
    FILE_OPEN_FAILED,
    FILE_SET_ATTR_FAILED,
    FILE_INVALID_FILE_PATH,
    FILE_COPY_FAILED,
    FILE_READ_FAILED,
} FILE_ERROR_CODE;

extern int file_copy(const char *src_path, const char *dst_path);
extern int file_getmd5(const char *path, uint8_t *md5);
extern int bigfile_getmd5(const char *path, uint8_t *md5);
extern int file_write_atomic(const char *path, unsigned char *data, unsigned int len, mode_t mode);
extern bool file_exists(const char *path);
extern int file_read(const char *path, unsigned char *data, unsigned int *read_len);
extern int file_create(const char *path, mode_t mode);
extern int file_open_read(const char *path);
extern int file_update_atomic(const char *path, unsigned char *hdr, unsigned int hdr_len,
                       unsigned char *data, unsigned int data_len, mode_t mode);
static inline int 
file_exist(const char *path)
{
    struct stat sta;
    assert(path);
    return stat(path, &sta) == 0 && !S_ISDIR(sta.st_mode);
}
static inline int
file_size(const char *path)
{
    struct stat sta;
    assert(path);
    return stat(path, &sta) < 0 ? -1 : sta.st_size;
}
static inline int
file_delete(const char *path)
{
    assert(path);
    return unlink(path);
}
static inline int
file_rename(const char *old, const char *new)
{
    assert(old);
    assert(new);
    return rename(old, new);
}
static inline int
file_move(const char *dst, const char *src)
{
    assert(src);
    assert(dst);
    return file_copy(dst, src) < 0 ? -1 : unlink(src);
}
static inline int
file_chkmd5(const char *path, uint8_t *md5)
{
    uint8_t tmp[16];
    assert(path);
    assert(md5);
    return file_getmd5(path, tmp) < 0 ? -1 : memcmp(md5, tmp, 16);
}

bool bfile_exists(const char *path);

#ifdef __cplusplus
}
#endif
#endif
