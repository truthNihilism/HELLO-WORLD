#include <sys/times.h>
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <errno.h>
#include "dir.h"
#include "file.h"
#include "gl20_prot.h"
#include "gl20_file_proc.h"
#include "log.h"
#include "minizip/zip.h"
#include "microtar.h"
#include <curl/curl.h>
#include "init.h"
#include "icurl_api.h"
#include "emmc.h"
#include "systime.h"

static GL20_FILE_PROC_REQ_PAR_TYPE  req = {0};

#define URL_LEN_MAX  256
static char file_url[URL_LEN_MAX] = {0};

#define COM_SDCARD_DIR            "/mnt/sdcard"
#define COM_LOG_DIR               COM_SDCARD_DIR"/tbox_log/"
#define COM_EXCAN_DIR             COM_SDCARD_DIR"/excache_rt/"
#define GL20_LOG_GZ_DIR           COM_SDCARD_DIR"/logupload"




int gl20_log_url_setting(char *Url)
{
    int ret = 0;

    if(Url == NULL )
    {
        ERROR( "Url is NULL");
        return -1;
    }

    memset(file_url, 0, sizeof(file_url));
    strncpy(file_url, Url, URL_LEN_MAX-1);
    INFOR("file_url %s:",file_url);
    return ret;
}



/*
* 检查EMMC状态
* 返回值：
*       0，OK  -1，EMMC full   -2，EMMC error
*/
static int gl20_log_disk_check(void)
{
    int ret;
    ret = emmc_st();
    if (EMMC_ST_OK == ret)
    {
        ret = 0;//EMMC ok
    }
    else if (EMMC_ST_FULL == ret)
    {
        ERROR("EMMC is full");
        ret = -1;//EMMC is full
    }
    else
    {
        ERROR("EMMC error");
        ret = -2;//EMMC error
    }
    return ret;
}

#define ZIP_BUFFER_SIZE 4096
#define ZIP_PATH_MAX 1024
void add_file_to_zip(zipFile zf, const char *filepath, const char *zippath) {
    FILE *file = fopen(filepath, "rb");
    if (!file) {
        ERROR("fopen");
        return;
    }

    zip_fileinfo zi;
    RTCTIME time;
    memset(&zi, 0, sizeof(zi));
    tm_get_abstime(&time);
    zi.tmz_date.tm_year = time.year;
    zi.tmz_date.tm_mon = time.mon;
    zi.tmz_date.tm_mday = time.mday;
    zi.tmz_date.tm_hour = time.hour;
    zi.tmz_date.tm_min = time.min;
    zi.tmz_date.tm_sec = time.sec;

    if (zipOpenNewFileInZip(zf, zippath, &zi, NULL, 0, NULL, 0, NULL, Z_DEFLATED, Z_DEFAULT_COMPRESSION) != ZIP_OK) {
        ERROR("zipOpenNewFileInZip");
        fclose(file);
        return;
    }

    char buffer[ZIP_BUFFER_SIZE];
    int bytes_read;
    while ((bytes_read = fread(buffer, 1, ZIP_BUFFER_SIZE, file)) > 0) {
        if (zipWriteInFileInZip(zf, buffer, bytes_read) != ZIP_OK) {
            ERROR("zipWriteInFileInZip");
            zipCloseFileInZip(zf);
            fclose(file);
            return;
        }
        usleep(50);
    }

    zipCloseFileInZip(zf);
    fclose(file);
}

void add_directory_to_zip(zipFile zf, const char *dirpath, const char *basepath) {
    DIR *dir = opendir(dirpath);
    if (!dir) {
        ERROR("opendir");
        return;
    }

    struct dirent *entry;
    char filepath[ZIP_PATH_MAX];
    char zippath[ZIP_PATH_MAX];

    while ((entry = readdir(dir)) != NULL) {
        if (entry->d_name[0] == '.') {
            continue; // Skip . and ..
        }

        snprintf(filepath, sizeof(filepath), "%s/%s", dirpath, entry->d_name);
        snprintf(zippath, sizeof(zippath), "%s/%s", basepath, entry->d_name);

        struct stat file_stat;
        if (stat(filepath, &file_stat) == -1) {
            ERROR("stat");
            continue;
        }

        if (S_ISDIR(file_stat.st_mode)) {
            // Append a trailing slash to directory names in the ZIP path
            size_t len = strlen(zippath);
            if (zippath[len - 1] != '/') {
                zippath[len] = '/';
                zippath[len + 1] = '\0';
            }
            char subdirpath[ZIP_PATH_MAX];
            snprintf(subdirpath, sizeof(subdirpath), "%s/%s", basepath, entry->d_name);
            INFOR("subdirpath: %s", subdirpath);
            add_directory_to_zip(zf, filepath, subdirpath);
        } else {
            INFOR("zippath: %s", zippath);
            add_file_to_zip(zf, filepath, zippath);
        }
    }

    closedir(dir);
}

int log_compress(const char *zipname, const char *logname)
{
    zipFile zf = zipOpen(zipname, APPEND_STATUS_CREATE);
    if (!zf) {
        ERROR("zip open err, zipname: %s", zipname);
        return -1;
    }

    add_directory_to_zip(zf, logname, "");
    if (zipClose(zf, NULL) != ZIP_OK) {
        ERROR("zipClose");
    }
    return 0;
}

/*
    检查删除无用文件
*/
void gl20_check_delet_file(void)
{
    if(gl20_log_disk_check()!= EMMC_ST_OK)
    {
        ERROR("gl20 emmc_status is not ok");
        return;
    }

    /* 删除GZ文件 */     
	if ( dir_exists(GL20_LOG_GZ_DIR) && !dir_is_empty(GL20_LOG_GZ_DIR))
    {
        if (dir_remove_path(GL20_LOG_GZ_DIR))
        {
            ERROR("Fail to remove dir:%s", GL20_LOG_GZ_DIR);
            return;
        }
        sync();

        ERROR("*********** delete file dir ok :%s ***********",GL20_LOG_GZ_DIR);
    }
}

static int gl20_file_proc_log(GL20_FILE_PROC_REQ_PAR_TYPE *par, char *file_path)
{
    if(NULL == par || NULL == file_path) {
        ERROR("par error");
        return -1;
    }

    char PathLocal[512] = {0}, zipname[512] = {0};
    par->sta = BUSY;
    INFOR("start compress file :%d ",par->type);

    if(par->type == GL20_FILE_PROC_TYPE_LOG) {
        strcpy(PathLocal,COM_LOG_DIR);
    }
    else {
        strcpy(PathLocal,COM_EXCAN_DIR);
    }

    if (!dir_exists(GL20_LOG_GZ_DIR) && dir_make_path(GL20_LOG_GZ_DIR, S_IRUSR | S_IWUSR | S_IXUSR, false)) {
        ERROR("mkdir err");
        return -1;
    }

    RTCTIME time;
    memset(&time, 0, sizeof(time));
    strcpy(zipname, GL20_LOG_GZ_DIR);
    tm_get_abstime(&time);
    snprintf(zipname + strlen(zipname), sizeof(zipname) - strlen(zipname), "/%04d%02d%02d%02d%02d%02d_%s.zip",
            time.year, time.mon, time.mday, time.hour, time.min, time.sec, gl20_get_prot_ptr()->vin);

    if (!log_compress(zipname, PathLocal)) {
        strcpy(file_path,zipname);
    }
    else {
        ERROR("Fail to compress");
        return -3;
    }

    INFOR("compress end,target file:%s",file_path);
    return 0;
}

static void curlupload_cb(int evt, char *par)
{
    int par_local;
    switch (evt)
    {
        case CURL_EX_FAIL:
            ERROR("upload fail!\r\n");
            /* 删除已上传的文件 */
            file_delete(par);
            sync();
            break;
            
        case CURL_EX_OK:
            ERROR("file:\"%s\" upload OK!\r\n",par);
            /* 删除已上传的文件 */
            file_delete(par);
            ERROR("locath file:\"%s\" delete OK!\r\n",par);
            break;
        case CURL_EX_PCT:
            par_local = *((int *)par);
            ERROR("upload percentage:%d%%\r\n", par_local);
            break;
        default:
            break;
    }
    return;
}



/*
  上传文件到FTP服务器
  file_typ: 0,日志文件     1,CAN报文文件
*/
extern void icurl_get_interface(char *device, size_t len, NET_APN_TYPE apnNum);
int gl20_upload_file_handler(int file_typ, char *path)
{
    icurl_req_t reqInfo;  
    if (file_typ < 0 || file_typ > 2 || NULL == path)
    {
        ERROR("par error");
        return -1;
    }

    if(file_url == NULL)
    {
        ERROR("file_url is NULL");
        return -1;
    }

    reqInfo.req =  CURL_REQ_PUT;
    reqInfo.localpath = path;
    reqInfo.url = file_url;
    reqInfo.retry_times = 3; //重试3次
    icurl_get_interface(reqInfo.net_interface, sizeof(reqInfo.net_interface), NET_APN_2);
    reqInfo.timeout = 900;    //超时时间900秒
    reqInfo.callback = curlupload_cb;

    DEBUG("reqInfo.url: %s", reqInfo.url);
    DEBUG("reqInfo.localpath: %s", reqInfo.localpath);
    
    if (i_curl_request(&reqInfo) != 0)  
    {
        ERROR("request upload for \"%s\" failed", reqInfo.localpath);
    }

    return 0;
}


/*
* 文件处理线程函数
*/
void *gl20_file_proc_thread_run(void *par)
{
    char file_path[512];
    GL20_FILE_PROC_REQ_PAR_TYPE *file_par = NULL;
    int success = 0;
    INFOR("thread run...");
    if(NULL == par)
    {
        ERROR("par is NULL");
        return NULL;
    }

    file_par =  (GL20_FILE_PROC_REQ_PAR_TYPE *)par;
    
	memset(file_path, 0, sizeof(file_path));

    switch (file_par->type)
    {
        case GL20_FILE_PROC_TYPE_LOG:
        case GL20_FILE_PROC_TYPE_CAN:
            if(gl20_file_proc_log(file_par,file_path))
            {
                ERROR("Fail to proc log file");
            }
            else
            {
                success = 1;
            }
            break;
            
        default:
            ERROR("unknown file type:%d",file_par->type);
            break;
    }

    if(success)
    {
        INFOR("gl20_file_proc_log successed");
        file_par->callback(GL20_FILE_PROC_RST_OK, file_par->type, file_path, strlen(file_path));
    }
    else
    {
        if(file_par->callback)
        {
            ERROR("do callback");
            file_par->callback(GL20_FILE_PROC_RST_FAIL, file_par->type, NULL, 0);
        }
    }

    req.sta = IDLE;
    return NULL;
}



/* 文件处理请求
* 参数：[IN] req，请求信息
* 返回：
*       0，成功  其他，失败
*/
int gl20_file_proc_req(GL20_FILE_PROC_REQ_PAR_TYPE *preq)
{
    pthread_attr_t ta;
    pthread_t tid;
    
    if(NULL == preq || preq->type >= GL20_FILE_PROC_TYPE_MAX)
    {
        ERROR("par error");
        return -1;
    }

    /* create pthead */
    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&tid, &ta, gl20_file_proc_thread_run,(void *)preq) < 0)
    {
        ERROR("creating thread fail");
        return -2;
    }

    return 0;
}



static void gl20_file_proc_cb(GL20_FILE_PROC_RST_TYPE result, GL20_FILE_PROC_TYPE type, char *par, int len)
{
    int ret = 0;
    switch (result)
    {
        case GL20_FILE_PROC_RST_OK:
            INFOR("type = %d,par = %s",type,par);
            ret = gl20_qcom_put_queue(GL20_MSG_FID_UPLDFILE,type,(uint8_t*)par,strlen(par),1);
            if(ret)
            {
                ERROR("gl20_qcom_put_queue failed");
            }
            break;
            
        case GL20_FILE_PROC_RST_FAIL:
            ERROR("Fail to proc");
            break;
        
        case GL20_FILE_PROC_RST_PCT:
            /* code */
            break;
            
        default:
        ERROR("unknown result");
        break;
    }
    return;
}


    
/*处理压缩日志文件消息*/
int gl20_compress_log_file_handler(char file_type)
{
    if(req.sta == BUSY)
    {
        ERROR("compress is busy");
        return -1;
    }

    req.type = file_type;
    req.callback = gl20_file_proc_cb;   //注册回调函数
 
    if(gl20_file_proc_req(&req))
    {
        ERROR("Fail to request");
        return -1;
    }
    return 0;
}




