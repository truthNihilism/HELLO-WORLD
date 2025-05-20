/*
 * @Author: your name
 * @Date: 2021-11-22 14:13:42
 * @LastEditTime: 2021-12-04 13:53:08
 * @LastEditors: Please set LastEditors
 * @Description: In User Settings Edit
 * @FilePath: \ft_nek1_ota_in_tbox_app\app\interface\fota\fota_log_loop.c
 */

#include <stdlib.h>
#include <stdarg.h>
#include <sys/types.h>
#include <dirent.h>
#include "dir.h"
#include "init.h"
#include "timer.h"
#include "file.h"
#include "fota_log.h"
#include "dev_api.h"

#define FOTA_LOG_FILE_NAME                     TBOX_DIR_LOG "intest_fota_log_file.log"
#define FOTA_LOG_FILE_SZ_MAX                   (1024 * 1024 * 20)
#define FOTA_LOG_FILE_OFFSET_NAME              TBOX_DIR_LOG "intest_fota_log_file_offset.dat"

static uint32_t fota_log_file_store = 1;
static uint32_t fota_log_file_offset = 0;
static pthread_mutex_t fota_log_loop_mtx;

#define fota_log_loop_lock()      pthread_mutex_lock(&fota_log_loop_mtx)
#define fota_log_loop_unlock()    pthread_mutex_unlock(&fota_log_loop_mtx)

enum
{
    FLOG_COLOR_BLACK,
    FLOG_COLOR_RED,
    FLOG_COLOR_GREEN,
    FLOG_COLOR_PURPLE,
    FLOG_COLOR_BLUE,
};

const char *fcolr[] =
{
    "\033[0m",
    "\033[47;31m",
    "\033[47;32m",
    "\033[47;35m",
    "\033[47;34m",
};

static int fota_log_file_offset_read(uint32_t *offset)
{
    int ret = -1;
    FILE *fp;
    uint32_t dat = 0;

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        *offset = 0;
        return -1; //formatting
    }

    if ((fp = fopen(FOTA_LOG_FILE_OFFSET_NAME, "a+")))
    {
        ret = fread(&dat, sizeof(dat), 1, fp);
        if (ret != 1)
        {
            ret = -1;
            *offset = 0;
            printf("....[%s:%d] read offset failed\r\n", __FUNCTION__, __LINE__);
        }
        else
        {
            ret = 0;
            *offset = dat;
        }
        fclose(fp);
    }

    return ret;
}

//storage during sleep or before power-off
static int fota_log_file_offset_save(uint32_t offset)
{
    int ret = -1;
    FILE *fp;

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        return -1; //formatting
    }

    if ((fp = fopen(FOTA_LOG_FILE_OFFSET_NAME, "w+")))
    {
        if (1 == fwrite(&offset, sizeof(offset), 1, fp))
        {
            ret = 0;
        }
        fflush(fp);
        fclose(fp);
    }

    return ret;
}

int fota_log_loop_init(void)
{
    pthread_mutex_init(&fota_log_loop_mtx, NULL);

    if (!dir_exists(TBOX_DIR_LOG))
    {
        int ret = 0;
        ret = dir_make_path(TBOX_DIR_LOG, S_IRUSR | S_IWUSR | S_IXUSR, 0);
        if (0 != ret)
        {
            printf("....[%s:%d] make path error(%d):%s\r\n", __FUNCTION__, __LINE__, ret, TBOX_DIR_LOG);
            return 0;
        }
    }

    fota_log_file_offset_read(&fota_log_file_offset);
    log_set_level_term_file(LOG_FOTA, LOG_INFO);

    return 0;
}

void fota_log_loop_suspend(void)
{
    fota_log_file_offset_save(fota_log_file_offset);
    fota_log_file_store = 0;
}

void fota_log_loop_resume(void)
{
    fota_log_file_store = 1;
}

static void fota_log_loop_date_gen(char *date_str, int len)
{
    RTCTIME abs_time;
    
    tm_get_abstime(&abs_time);
    snprintf(date_str, len, "%04d-%02d-%02d %02d:%02d:%02d.%03d",
                    abs_time.year, abs_time.mon, abs_time.mday,abs_time.hour,abs_time.min,abs_time.sec,abs_time.msec);
}

static int fota_log_loop_file_size(const char *file_name, uint32_t *file_size)
{
    struct stat file_info;

    if ((NULL == file_name) || (NULL == file_size))
    {
        printf("....[%s:%d] file_name:%p, file_size:%p is error!\r\n", __FUNCTION__, __LINE__, file_name, file_size);
        return -1;
    }
    if(stat(file_name, &file_info) == 0) 
    {
        *file_size =  file_info.st_size;
        return 0;
    }

    return -1;
}

static int fota_log_file_offset_get(uint32_t *fileoffset)
{
    int ret = 0;
    uint32_t offset = fota_log_file_offset;
    uint32_t filesz = 0;

    if (fota_log_loop_file_size(FOTA_LOG_FILE_NAME, &filesz))
    {
        // offset = FOTA_LOG_FILE_SZ_MAX + 1024;
        ret = -1;
    }
    else if (filesz < FOTA_LOG_FILE_SZ_MAX)
    {
        offset = filesz;
    }
    else if (offset >= FOTA_LOG_FILE_SZ_MAX)
    {
        offset = 0;
        printf("....[%s:%d] fota log file is more than 2M, then loop store\r\n", __FUNCTION__, __LINE__);
    }
    // printf("....[%s:%d] offset:%d filesz:%d ret:%d\r\n", __FUNCTION__, __LINE__, offset, filesz, ret);

    *fileoffset = offset;

    return ret;
}

static void fota_log_flush(char *log_str)
{
    if (NULL == log_str)
    {
        return;
    }
    int ret = -1;
    FILE *fp = NULL;
    int len = strlen(log_str);
    uint32_t offset = 0;

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        return ; //formatting
    }

    fota_log_loop_lock();

    if (fota_log_file_offset_get(&offset))
    {
        //a+ open,offset is set to the end of the file
        if ((fp = fopen(FOTA_LOG_FILE_NAME, "a+")))
        {
            if (1 != fwrite(log_str, len, 1, fp))
            {
                fclose(fp);
                goto flush_exit;
            }
            fseek(fp, 0, SEEK_END);
            offset = ftell(fp);
            fflush(fp);
            fclose(fp);
            ret = 0;
        }
    }
    else
    {
        //a+ open,offset is accumulated backwards
        if ((fp = fopen(FOTA_LOG_FILE_NAME, "r+")))
        {
            if (!fseek(fp, offset, SEEK_SET))
            {
                if (1 != fwrite(log_str, len, 1, fp))
                {
                    fclose(fp);
                    goto flush_exit;
                }
                offset += len;
                fflush(fp);
                fclose(fp);
                ret = 0;
            }
            else
            {
                fclose(fp);
            }
        }
    }

flush_exit:
    if (!ret)
    {
        fota_log_file_offset = offset;
    }
    // printf("....[%s:%d] offset:%d ret:%d\r\n", __FUNCTION__, __LINE__, fota_log_file_offset, ret);

    fota_log_loop_unlock();
}

void fota_log_loop_msg(int id, int lv, const char *func, int line, const char *fmt, ...)
{
    int size;
    int colr = LOG_ERROR == lv ? FLOG_COLOR_RED : FLOG_COLOR_BLACK;
    char buf_str[4096];
    char lv_str[8];
    char time_str[128];
    char logname[32];

    memset(buf_str, 0, sizeof(buf_str));
    memset(lv_str, 0, sizeof(lv_str));
    memset(time_str, 0, sizeof(time_str));
    memset(logname, 0, sizeof(logname));

    if (!fota_log_lvl_is_en(lv, logname))
    {
        // printf("....[%s:%d] log_enty.level:%d lv:%d\r\n", __FUNCTION__, __LINE__, log_enty.level, lv);
        return;
    }

    // fota_log_loop_lock();

    if (LOG_ERROR == lv)
    {
        strcpy(lv_str, "error");
    }
    else if (LOG_WARNING == lv)
    {
        strcpy(lv_str, "warn");
    }
    else if (LOG_INFO == lv)
    {
        strcpy(lv_str, "info");
    }
    else if (LOG_DEBUG == lv)
    {
        strcpy(lv_str, "debug");
    }

    fota_log_loop_date_gen(time_str, sizeof(time_str));
    size = snprintf(buf_str, sizeof(buf_str), " %s>[%s][%s:%d][%s]", logname, time_str, func, line, lv_str);

    va_list args;

    va_start(args, fmt);
    size += vsnprintf(buf_str + size, sizeof(buf_str) - size, fmt, args);
    va_end(args);

    size += snprintf(buf_str + size, sizeof(buf_str) - size, "\r\n");

    printf("%s%s", fcolr[colr], buf_str);
    if (fota_log_file_store)
    {
        fota_log_flush(buf_str);
    }

    // fota_log_loop_unlock();
}

void fota_dump(const char *title, const uint8_t *data, int len, int dir)
{
    char buf_str[4096];
    uint32_t tlen;
    const char *cover;
    uint8_t color;
    int size, out, cnt, i;

    if (!fota_log_lvl_is_en(LOG_INFO, NULL))
    {
        return;
    }

    color = dir ? LOG_COLOR_GREEN : LOG_COLOR_PURPLE;
    cover = dir ? ">>>>>>>>>>>>>>>>>>>>>>>>>>>>>>" : "<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<";

    tlen = (strlen(title) + 1) / 2;
    tlen = tlen > 25 ? 25 : tlen;
    memset(buf_str, 0, sizeof(buf_str));
    snprintf(buf_str, sizeof(buf_str), " %-.*s%-*s%.*s\r\n", 29 - tlen, cover, tlen * 2, title, 30 - tlen, cover);
    size = strlen(buf_str);

    for (out = 0, cnt = 0; len > 0; len -= cnt, out += cnt)
    {
        cnt = len > 20 ? 20 : len;

        if (cnt * 3 + 2 >= sizeof(buf_str) - size)
        {
            break;
        }

        for (i = 0; i < cnt; i++)
        {
            size += sprintf(buf_str + size, " %02X", data[out + i]);
        }

        size += sprintf(buf_str + size, "\r\n");
    }

    printf("%s%s", fcolr[color], buf_str);
    if (fota_log_file_store)
    {
        fota_log_flush(buf_str);
    }
}

#include "fota_prot.h"
void fota_log_loop_lvl_chk(void)
{
    static uint64_t etime = 0;
    static uint8_t kl15_st = 0;
    uint8_t kl15_cur;
    char ctm[32] = {0};

    kl15_cur = fota_get_on_sig(__FUNCTION__);
    if (kl15_st == 0 && kl15_cur == 1)
    {
        log_set_level_term_file(LOG_FOTA, LOG_INFO);
        etime = tm_get_systick() + 1000 * 120;
        fota_info("kl15 off to on, set fota log lvl is error if upg task is idle after the %d s[%s]",
              120, fota_get_date_str(ctm, sizeof(ctm), NULL));
    }
    kl15_st = kl15_cur;
    if (tm_get_systick() > etime)
    {
        int taskst = fota_upg_task_taskst_get();
        if (taskst)
        {
            fota_info("fota log lvl is last timeout, but task is busy");
        }
        else
        {
            fota_info("fota log lvl is last timeout, and task is idle, then set lvl is error");
        }
    }
}

static uint32_t fota_log_loop_cnt = 0;

void fota_log_loop_test(void)
{
    if (fota_log_loop_cnt > 0)
    {
        fota_loop_error("[this is a test string]");
        fota_log_loop_cnt--;
    }
}

int fota_log_loop_test_cnt(int argc, const char **argv)
{
    uint32_t tmp = 0;

    if (argc != 1 || sscanf(argv[0], "%u", &tmp) != 1)
    {
        shellprintf(" usage: loglpcnt <cnt>\r\n");
        return -1;
    }

    shellprintf(" set fota_log_loop_cnt:%u-->%u\r\n", fota_log_loop_cnt, tmp);
    shellprintf(" fota_log_file_offset:%u\r\n", fota_log_file_offset);
    fota_log_loop_cnt = tmp;
    sleep(1);

    return 0;
}

