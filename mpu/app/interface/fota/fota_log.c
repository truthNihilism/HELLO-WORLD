
#include <stdlib.h>
#include <stdarg.h>
#include <sys/types.h>
#include <dirent.h>
#include "dir.h"
#include "init.h"
#include "timer.h"
#include "file.h"
#include "fota_log.h"

#define FOTA_LOG_NMAE_MAX_LEN   (128)
#define FOTA_LOG_MAX_NUM        (5)

#define FOTA_LOG_MAX_BUF_LEN    (3*LOG_BUF_SIZE*LOG_BUF_SIZE)
#define FOTA_CHECK_LOG_GAP      (3) /*min*/
#define FOTA_MAX_LOG_SIZE       (20*1024*1024) /*20M*/

typedef struct
{
    char log_name[FOTA_LOG_NMAE_MAX_LEN];
    unsigned long long create_time; /*创建文件时间*/
    int max_size; /*3M:每个log文件最大值*/
} Fota_log_buf_t;

typedef struct
{
    int cur_id; /*当前保存在第几个log中,1~5*/
    Fota_log_buf_t log_list[FOTA_LOG_MAX_NUM];
} Fota_log_msg_t;


static pthread_mutex_t fota_log_mtx1;
static pthread_mutex_t fota_log_mtx2;

int log_record_flag = 1; /*配置可记录*/
Fota_log_msg_t g_fota_log_info;
static char g_log_name[FOTA_LOG_NMAE_MAX_LEN];

void fota_init_log_file()
{
    DIR *dirp = NULL;
    struct dirent *dir_entry = NULL;
    
    if(NULL == (dirp = opendir(TBOX_DIR_LOG)))
    {
        printf("[%s:%d]Opendir %s fail!\n", __FUNCTION__, __LINE__, TBOX_DIR_LOG);
        return;
    }

    memset(g_log_name, 0, sizeof(g_log_name));
    while(NULL != (dir_entry = readdir(dirp)))
    {
        if (0 != memcmp(dir_entry->d_name, FOTA_LOG, strlen(FOTA_LOG)))
        {
            continue;
        }

        if (0 != strstr(dir_entry->d_name, LOG_TAR_GZ))
        {
            continue;
        }
        
        snprintf(g_log_name, sizeof(g_log_name) - 1, "%s%s", TBOX_DIR_LOG, dir_entry->d_name);
    }
    if (NULL != dirp)
    {
        closedir(dirp);
        dirp = NULL;
    }
    printf("[%s:%d] log_name:%s \n",__FUNCTION__, __LINE__, g_log_name);
}

void fota_get_gz_file_path_name(const char *file_dir, const char *tail, char *name, int len)
{
    DIR *dirp = NULL;
    struct dirent *dir_entry = NULL;

    if ((NULL == file_dir) || (NULL == tail) || (NULL == name))
    {
        fota_error("file_dir:%p,tail%p,name%p is error!", file_dir,tail,name);
        return;
    }
    if(NULL == (dirp = opendir(file_dir)))
    {
        fota_error("Opendir %s fail!", file_dir);
        return;
    }
    
    while(NULL != (dir_entry = readdir(dirp)))
    {
        if (NULL == strstr(dir_entry->d_name, tail))
        {
            continue;
        }

        snprintf(name, len - 1, "%s%s", file_dir, dir_entry->d_name);
        break;
    }
    
    if (NULL != dirp)
    {
        closedir(dirp);
        dirp = NULL;
    }
}

void fota_delete_log_tar_gz_file()
{
    char path[128];

    memset(path, 0, sizeof(path));
    fota_get_gz_file_path_name(TBOX_DIR_LOG, LOG_TAR_GZ, path, sizeof(path));
   
    file_delete(path);
}

int fota_delete_log_file()
{
    if (0 == strlen(g_log_name))
    {
        return -1;
    }
    file_delete(g_log_name);
    memset(g_log_name, 0, sizeof(g_log_name));

    return 0;
}

int fota_is_record_set(int log_record)
{
    log_record_flag = log_record;
    if (log_record == 0)
        fota_delete_log_file();
    return 0;
}

int fota_is_record_log_get()
{
    return log_record_flag;
}

void fota_log_flush(char *log_str)
{
    FILE *fp = NULL;
    int buf_len = 0;
    RTCTIME abs_time;
    
    if (NULL == log_str)
    {
        return;
    }
    if (0 == fota_is_record_log_get())
    {
        return;
    }
    
    pthread_mutex_lock(&fota_log_mtx2);

    buf_len = strlen(log_str);

    if (0 == strlen(g_log_name))
    {
        tm_get_abstime(&abs_time);
        snprintf(g_log_name, sizeof(g_log_name) - 1, 
                "%s%s%04dy_%02dm_%02dd_%02dh_%02dm_%02ds", TBOX_DIR_LOG, FOTA_LOG,
                abs_time.year, abs_time.mon, abs_time.mday,abs_time.hour,abs_time.min,abs_time.sec);
    }
    
    fp = fopen(g_log_name, "a+");
    if (NULL != fp)
    {
        fwrite(log_str, 1, buf_len, fp);
        fclose(fp);
        fp = NULL;
    }
    else
    {
        if (0 == dir_exists(TBOX_DIR_LOG))
        {
            if (0 != dir_make(TBOX_DIR_LOG, S_IRUSR | S_IWUSR | S_IXUSR))
            {
                printf("[%s:%d]create dir:%s is failed,reason:%s! \n",__FUNCTION__,__LINE__, TBOX_DIR_LOG, strerror(errno));
            }
        }
        else
        {
            printf("[%s:%d]fopen %s is failed,reason:%s! \n",__FUNCTION__,__LINE__, g_log_name, strerror(errno));
        }
    }

    pthread_mutex_unlock(&fota_log_mtx2);
}

void fota_log_lock_mtx()
{
    pthread_mutex_lock(&fota_log_mtx2);
}

void fota_log_unlock_mtx()
{
    pthread_mutex_unlock(&fota_log_mtx2);
}

void fota_get_log_date(char *date_str, int len, int *ptr_min)
{
    RTCTIME abs_time;
    
    tm_get_abstime(&abs_time);
    snprintf(date_str, len - 1, "%04d-%02d-%02d %02d:%02d:%02d",
                    abs_time.year, abs_time.mon, abs_time.mday,abs_time.hour,abs_time.min,abs_time.sec);
    if (NULL == ptr_min)
    {
        printf("min is NULL!\n");
        return;
    }
    *ptr_min = abs_time.min;
}

int fota_get_log_file_size(const char *file_name, unsigned int *file_size)
{
    struct stat file_info; 

    if ((NULL == file_name) || (NULL == file_size))
    {
        printf("file_name:%p, file_size:%p is error! \n",file_name,file_size);
        return -1;
    }
    if(stat(file_name, &file_info) == 0) 
    {
        *file_size =  file_info.st_size;
        return 0;
    }

    return -1;
}

void fota_log_msg(int id, int lv, const char *func, int line, const char *fmt, ...)
{
    int size;
    log_info_t log_enty;
    char buf_str[4096];
    char lv_str[8];
    char time_str[128];
    char file_str[128];
    static int s_pre_time = 0; /*min*/
    int cur_min = 0;
    unsigned int log_size = 0;
    static char s_is_write_file = 1;
    
    memset(buf_str, 0, sizeof(buf_str));
    memset(lv_str, 0, sizeof(lv_str));
    memset(time_str, 0, sizeof(time_str));
    memset(&log_enty, 0, sizeof(log_enty));
    
    fota_get_cfg(&log_enty, id);
    if (log_enty.level < lv)
    {
        return;
    }
    pthread_mutex_lock(&fota_log_mtx1);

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

    fota_get_log_date(time_str, sizeof(time_str), &cur_min);
    size = snprintf(buf_str, sizeof(buf_str) - 1, " %s>[%s:%d][%s][%s]",log_enty.name, func, line,time_str,lv_str);
    
    va_list args;

    va_start(args, fmt);
    size += vsnprintf(buf_str + size, sizeof(buf_str) - size, fmt, args);
    va_end(args);

    size += snprintf(buf_str + size, sizeof(buf_str) - size, "\r\n");
    
    printf("%s", buf_str);
    
    if (0 >= s_pre_time)
    {
        s_pre_time = cur_min;
    }
    else if (cur_min > s_pre_time)
    {
        if (FOTA_CHECK_LOG_GAP <= cur_min - s_pre_time)
        {
            s_pre_time = cur_min;

            /*check log file is more 20M*/
            fota_get_log_file_size(g_log_name, &log_size);
            if (FOTA_MAX_LOG_SIZE < log_size)
            {
                s_is_write_file = 0;
                memset(file_str, 0, sizeof(file_str));
                snprintf(file_str, sizeof(file_str) - 1,"[%s]log_name:%s,log_size:%d is more than 20M,is_write_file:%d",
                                                            time_str,g_log_name,(int)log_size,s_is_write_file);
                printf("file_str[%s]\n", file_str);
                printf("%s\n", buf_str);
                fota_log_flush(buf_str);
            }
            else
            {
                s_is_write_file = 1;
            }
        }
    }
    else if (cur_min < s_pre_time)
    {
        s_pre_time = 60 - s_pre_time;
    }
    
    if (s_is_write_file)
    {
        fota_log_flush(buf_str);
    }
    
    pthread_mutex_unlock(&fota_log_mtx1);
}

int fota_set_info(int argc, const char **argv)
{   
    int lv = 0;
    int i = 0;
 //   int out_flag = 0;
    char name[16];
    int name_len = 0;
    
    if (argc < 1)
    {
        printf(" usage: unzip <zip file> [extractdir]\r\n");
        return -1;
    }

    memset(name, 0, sizeof(name));
    snprintf(name,sizeof(name) - 1, "%s", argv[0]);
    if (2 == argc)
    {
        lv = atoi(argv[1]);
    }
    else if (3 == argc)
    {
        lv = atoi(argv[1]);
   //     out_flag = atoi(argv[2]);
    }

    name_len = strlen(name);
    for (i = 0; i < name_len; i++)
    {
        if (name[i] >= 'a' && name[i] <= 'z')
        {
            name[i] = name[i] - 32;      //小写转大写
        }
    }
    
    printf(" name:%s  lv:%d \n",name, lv);
    
    for (i = 0; i < LOG_MAX; i++)
    {
        if (0 == strcmp(name, log_get_name(i)))
        {
            log_set_level_term_file(i, lv);
        }
    }
    
    return 0;
}

#if 0
int fota_set_mid_log(int argc, const char **argv)
{   
    int mid = 0;
    int flag = 0;
    
    if (argc < 1)
    {
        printf(" usage: unzip <zip file> [extractdir]\r\n");
        return -1;
    }

    mid = atoi(argv[0]);
    if (argc > 1)
    {
        flag = atoi(argv[1]);
    }
    fota_set_mid_log_output(mid, flag);
    printf("log_mid:%d, log_flag:%d\n", mid, flag);
    return 0;
}
#endif

void fota_reset_log_name()
{
    memset(g_log_name, 0, sizeof(g_log_name));
}

char *fota_get_log_name()
{
    return g_log_name;
}

void fota_log_init(void)
{
    int ret = 0;
    
    pthread_mutex_init(&fota_log_mtx1, NULL);
    pthread_mutex_init(&fota_log_mtx2, NULL);

    if (!dir_exists(TBOX_DIR_LOG))
    {
        ret = dir_make_path(TBOX_DIR_LOG, S_IRUSR | S_IWUSR | S_IXUSR, 0);
        if (0 != ret)
        {
            fota_error("make path error(%d):%s", ret, TBOX_DIR_LOG);
            return ;
        }
    }
    memset(g_log_name, 0, sizeof(g_log_name));
    fota_init_log_file();
    log_set_level_term_file(LOG_FOTA, LOG_INFO);
}

