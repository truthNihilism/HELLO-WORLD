
#ifndef __FOTA_LOG_H__
#define __FOTA_LOG_H__

#include "log.h"
#include "com_app_def.h"

#define FOTA_LOG  "Log_"
#define FOTA_FILE "FOTA_log_file"
#define LOG_TAR_GZ  ".gz"
#define LOG_TAR_ZIP ".zip"
#define TBOX_DATA_DIR        COM_SDCARD_DIR
#define TBOX_DIR_LOG        TBOX_DATA_DIR"/intestlog/"
#define FOTA_LOG_LOOP
#ifndef FOTA_LOG_LOOP
#define fota_error(fmt,...)   fota_log_msg(LOG_FOTA, LOG_ERROR, __FUNCTION__,__LINE__, fmt,##__VA_ARGS__)
#define fota_info(fmt,...)    fota_log_msg(LOG_FOTA, LOG_INFO, __FUNCTION__,__LINE__, fmt,##__VA_ARGS__)

void fota_log_init(void);
void fota_log_msg(int id, int lv, const char *func, int line, const char *fmt, ...);
int fota_set_info(int argc, const char **argv);
int fota_set_mid_log(int argc, const char **argv);
int fota_delete_log_file();
void fota_log_lock_mtx();
void fota_log_unlock_mtx();
void fota_reset_log_name();
char *fota_get_log_name();
void fota_delete_log_tar_gz_file();
void fota_get_gz_file_path_name(const char *file_dir, const char *tail, char *name, int len);

#else
extern int fota_log_loop_init(void);
extern void fota_log_loop_suspend(void);
extern void fota_log_loop_resume(void);
extern void fota_log_loop_msg(int id, int lv, const char *func, int line, const char *fmt, ...);
extern void fota_dump(const char *title, const uint8_t *data, int len, int dir);
extern void fota_log_loop_test(void);
extern int fota_log_loop_test_cnt(int argc, const char **argv);

#define fota_loop_error(fmt,...)   fota_log_loop_msg(LOG_FOTA, LOG_ERROR, __FUNCTION__,__LINE__, fmt,##__VA_ARGS__)
#define fota_loop_info(fmt,...)    fota_log_loop_msg(LOG_FOTA, LOG_INFO, __FUNCTION__,__LINE__, fmt,##__VA_ARGS__)
#define fota_error(fmt,...)        fota_log_loop_msg(LOG_FOTA, LOG_ERROR, __FUNCTION__,__LINE__, fmt,##__VA_ARGS__)
#define fota_info(fmt,...)         fota_log_loop_msg(LOG_FOTA, LOG_INFO, __FUNCTION__,__LINE__, fmt,##__VA_ARGS__)
#define fota_debug(fmt,...)        fota_log_loop_msg(LOG_FOTA, LOG_DEBUG, __FUNCTION__,__LINE__, fmt,##__VA_ARGS__)
#endif

static __inline int fota_log_lvl_is_en(int lv, char *logname)
{
    log_info_t log_enty;

    memset(&log_enty, 0, sizeof(log_enty));
    fota_get_cfg(&log_enty, LOG_FOTA);
    if (log_enty.level < lv)
    {
        // printf("....[%s:%d] log_enty.level:%d lv:%d\r\n", __FUNCTION__, __LINE__, log_enty.level, lv);
        return 0;
    }
    if (logname)
    {
        strcpy(logname, log_enty.name);
    }

    return 1;
}

#endif
