/*
 * @Author: your name
 * @Date: 2021-08-12 20:36:29
 * @LastEditTime: 2021-12-30 10:55:50
 * @LastEditors: Please set LastEditors
 * @Description: In User Settings Edit
 * @FilePath: \ft_28pin_ota_in_tbox_app_branch\app\interface\fota\fota_curl.c
 */

#include <stdio.h>
#include <sys/io.h> 
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <semaphore.h>
#include <sys/sem.h>
#include <sys/socket.h>
#include <pthread.h>
#include "curl.h"
#include <sys/stat.h> 
#include <dirent.h>
#include <sys/inotify.h>
#include <pthread.h>
#include "dev_api.h"
#include "fota_log.h"
#include <sys/types.h>
#include <sys/stat.h> 
#include "file.h"
#include "fota.h"
#include "nm_api.h"
#include "openssl/x509.h"
#include "openssl/ssl.h"
#include "openssl/err.h"

#if LIBCURL_VERSION_NUM >= 0x073d00
/* In libcurl 7.61.0, support was added for extracting the time in plain
    microseconds. Older libcurl versions are stuck in using 'double' for this
    information so we complicate this example a bit by supporting either
    approach. */
#define CURL_TIME_IN_US 1
#define CURL_TIMETYPE curl_off_t
#define CURL_CONT_LEN_TYPE curl_off_t
#define CURL_CONTENT_LENGTH_DOWN_TYPE CURLINFO_CONTENT_LENGTH_DOWNLOAD_T
#define CURL_TIMEOPT CURLINFO_TOTAL_TIME_T
#define CURL_MIN_PCT_INTERVAL 1000000 //1s
#else
#define CURL_TIMETYPE double
#define CURL_CONT_LEN_TYPE double
#define CURL_CONTENT_LENGTH_DOWN_TYPE CURLINFO_CONTENT_LENGTH_DOWNLOAD
#define CURL_TIMEOPT CURLINFO_TOTAL_TIME
#define CURL_MIN_PCT_INTERVAL 1 //1s
#endif

#define HTTP_RSP_OK                 (200)
#define HTTP_RSP_PARTIAL_OK         (206)

#define CURL_ERR_MSG_SIZE (1024)
#define CURL_ERR_KEY "x-obs-error-message: "

#define NGCP_APP_CND_NET_ERR        0x01
#define NGCP_APP_CND_SLEEP          0x02
#define NGCP_APP_CND_KL15OFF        0x04
#define NGCP_APP_CND_CANCEL         0x08

/* 内部数据结构 */
typedef struct
{
    /**
     * ftp_down:ftp://usr:pwd@ip:port/test.txt
     * http_down:http://ip:port/test.txt
     * ftp_up:ftp://usr:pwd@ip:port/test.txt
     * http_up:http://ip:port/upload.ashx
     */
    char url[512];
    /**
     * * 本地需要上传的文件或者下载文件在本地存储的文件位置
     * * http上传时用于表单填充
     */
    char localpath[128];
    //http文件上传时远程文件存储位置、用于表单填充
    char remotpath[128];
    //应用层进度或者状态回调函数
    void (*callback)(int, int, char*);
    int (*app_cnd)(int);
    int used; // 0:unuse 1:used
    //本地文件读写描述符
    FILE *fp;
    //线程id
    pthread_t tid;
    CURL *curl;
    //上次进度回调时间
    CURL_TIMETYPE lastruntime;
    //传输百分比
    int lastpct;
    //断点续传位置
    int range;
    //是否断点续传
    int isrange;
    //延时执行,unit:S
    int delay;
    int rspcode;
    char errmsg[CURL_ERR_MSG_SIZE];
} curl_info_t;

/**
 * bit0:net status
 * bit1:sleep status
 */
static int app_conditions(int evt)
{
    int ret = 0;

    if (!dev_get_KL15_signal())
    {
        ret |= NGCP_APP_CND_KL15OFF;
        fota_error("fota kl15 off at downloading");
    }
    if (fota_file_down_task_is_cancel())
    {
        ret |= NGCP_APP_CND_CANCEL;
        fota_error("fota file down is cancel");
    }

    return ret;
}

static int curl_down_prog_func(void *p,
                                curl_off_t dltotal, curl_off_t dlnow,
                                curl_off_t ultotal, curl_off_t ulnow)
{
    CURLcode res;

    if (NULL == p)
    {
        return 0;
    }

    curl_info_t *info = (curl_info_t*) p;
    CURL_TIMETYPE curtime = 0;
    double speed = 0;
    int curpct = 0;
    int pct_intv = 0;

    if (info->rspcode != HTTP_RSP_OK && info->rspcode != HTTP_RSP_PARTIAL_OK)
    {
        return 0;
    }

    dlnow += info->range;
    dltotal += info->range;
    curpct = ((float)dlnow / (float)dltotal) * 100;

    /* get curl time infomation */
    res = curl_easy_getinfo(info->curl, CURL_TIMEOPT, &curtime);
    if (CURLE_OK != res)
    {
        fota_error("Fail to get curl infomation CURL_TIMEOPT :%d", res);
    }

    if (info->app_cnd && info->app_cnd(0))
    {
        fota_error("Fail by app conditions");
        return 1;
    }

    pct_intv = (curtime >= (CURL_MIN_PCT_INTERVAL + info->lastruntime)) ? 1 : 0;
    if (pct_intv || ((info->lastpct != curpct) && (100 == curpct)))
    {
        curl_off_t tspd = 0;

        if ((CURLE_OK == curl_easy_getinfo(info->curl, CURLINFO_SPEED_DOWNLOAD_T, &tspd)))
        {
            speed = tspd;
            fota_info("getting file......%.1lfkB/s, %d%%", speed / 1024, curpct);
        }
        info->lastruntime = curtime;
    }
    /* print load  percentage*/
    if (info->lastpct != curpct || pct_intv)
    {
        info->lastpct = curpct;

        /* call back */
        if (info->callback)
            info->callback(CURL_EVT_PCT, curpct, "file is in transit");
    }

    return 0;
}

size_t curl_get_down_header(void *ptr, size_t size, size_t nmemb, void *stream)
{
    curl_info_t *info = (curl_info_t *)stream;
    size_t len = (size * nmemb);

    // fota_info("header len:%zu", len);
    // fota_info("header str:%s", ptr);
    // if (!strncmp((const char *)ptr, CURL_ERR_KEY, strlen(CURL_ERR_KEY)))
    // {
    //     char *h = (char *)stream;
    //     char *t = NULL;
    //     strncpy((char *)stream, (const char *)ptr + strlen(CURL_ERR_KEY), CURL_ERR_MSG_SIZE - 1);
    //     t = h + strlen((const char *)h) - 1;
    //     for (; h < t; t--)
    //     {
    //         if (*t == 0x0D || *t == 0x0A)
    //         {
    //             *t = 0;
    //         }
    //     }
    // }
    sscanf((const char*)ptr, "HTTP/1.1 %d", &info->rspcode);

    return len;
}

size_t curl_write_body(void *ptr, size_t size, size_t nmemb, void *stream)
{
    curl_info_t *info = (curl_info_t *)stream;
    size_t len = 0;

    if (info->rspcode != HTTP_RSP_OK && info->rspcode != HTTP_RSP_PARTIAL_OK)
    {
        strncpy(info->errmsg, (const char *)ptr, sizeof(info->errmsg) - 1);
        return (size * nmemb);
    }

    if (!info->fp)
    {
        fota_error("fota no file stream");
        return -1;
    }

    len = fwrite(ptr, size, nmemb, info->fp);
    if (len != size * nmemb)
    {
        fota_error("fota pkg file write error");
    }

    return len;
}

int fota_cali_file_len_get(char *url)
{
    CURLcode res = 0xff;
    int len = 0;
    long response_code = 0;
    struct curl_slist *hlist = NULL;
    char headval[2][512];
    CURL_CONT_LEN_TYPE down_file_len = 0;
    CURL *curl = curl_easy_init();

    if (!curl)
    {
        fota_error("file to create curl!");
        return -1;
    }

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_HEADER, 1);
    curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);

    memset(headval, 0, sizeof(headval));
    fota_curl_get_auth(headval[0], headval[1]);
    hlist = curl_slist_append(hlist, headval[0]);
    hlist = curl_slist_append(hlist, headval[1]);
    // fota_info("headval[0]:%s", headval[0]);
    // fota_info("headval[1]:%s", headval[1]);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hlist);

    res = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
    if (res == CURLE_OK)
    {
        if (response_code == 200)
        {
            curl_easy_getinfo(curl, CURL_CONTENT_LENGTH_DOWN_TYPE, &down_file_len);
        }
        else
        {
            down_file_len = -1;
        }
    }
    else
    {
        down_file_len = -1;
    }

    if (hlist)
        curl_slist_free_all(hlist);
    curl_easy_cleanup(curl);
    len = down_file_len;

    return len;
}

#if 0
#define COM_OTHER_LOG_DIR "/usrdata/"
static int curl_dbg_info(CURL *curl, curl_infotype itype, char * pData, size_t size, void *usrp)
{
    char fname[128] = {0};
    char buf[128*1024] = {0};
    RTCTIME rtc;
    tm_get_abstime(&rtc);
    snprintf(fname,sizeof(buf), "%scurllog.log",COM_OTHER_LOG_DIR);
    snprintf(buf,sizeof(buf),"[%04d%02d%02d_%02d:%02d:%02d.%03d] ", rtc.year, rtc.mon, rtc.mday, rtc.hour, rtc.min, rtc.sec, rtc.mday);
    
    FILE* fp = fopen(fname, "a+");
    if(fp)
    {
        if(itype == CURLINFO_TEXT)
        {
            strcat(buf, "[TEXT]:\n");
        }
        else if(itype == CURLINFO_HEADER_IN)
        {
            strcat(buf, "[HEADER_IN]:\n");
        }
        else if(itype == CURLINFO_HEADER_OUT)
        {
            strcat(buf, "[HEADER_OUT]:\n");
        }
        else if(itype == CURLINFO_DATA_IN)
        {
            strcat(buf, "[DATA_IN]:\n");
        }
        else if(itype == CURLINFO_DATA_OUT)
        {
            strcat(buf, "[DATA_OUT]:\n");
        }
        strcat(buf, pData);
        strcat(buf,"\r\n");
        fwrite((const void*)buf, 1, strlen(buf), fp);
        fflush(fp);
        fclose(fp);
    }
	return 0;
}
#endif


// #define FOTA_CIPHER_LIST       "AES128-SHA"
#define FOTA_CIPHER_LIST       "AES128-SHA256"
#define FOTA_CACERT_DIR        COM_APP_CUR_IMAGE_DIR // "/usrapp/current/data/image"
#define FOTA_CACERT_PATH       FOTA_CACERT_DIR "/cacert.pem"

//#define FOTA_CACERT_DIR        "/mnt"
//#define FOTA_CACERT_PATH       FOTA_CACERT_DIR "/CA.crt"

static CURLcode fota_sslctx_function(CURL *curl, void *sslctx, void *parm)
{
    if (!sslctx)
    {
        fota_error("fota curl sslctx is NULL.\r\n\r\n");
        return -1;
    }

    if (SSL_CTX_set_cipher_list(sslctx, FOTA_CIPHER_LIST) <= 0)
    {
        fota_error("Error setting the cipher list.\r\n\r\n");
        return -1;
    }

    return 0;
}

static int curl_dld(void *par)
{
    CURL *curl;
    CURLcode res = 0xff;
    struct curl_slist *hlist = NULL;
    curl_info_t *info = (curl_info_t *)par;
    int ret = 0, fsz = 0;
    char f_rng[64] = { 0 };
    long response_code = 0;
    char headval[2][512];

    if (info->delay > 0)
    {
        fota_info("perform curl after %ds", info->delay);
        sleep(info->delay);
    }

    /* open download file */
    if (info->isrange)
    {
        fota_info("creating local file(%s)......%s", info->localpath, "additional");
        info->fp = fopen(info->localpath, "ab");
        fsz = file_size(info->localpath);
        info->range = fsz < 0 ? 0 : fsz;
    }
    else
    {
        fota_info("creating local file(%s)......%s", info->localpath, "new and clear");
        info->fp = fopen(info->localpath, "wb");
    }
    sprintf(f_rng, "%d-", info->range);
    fota_info("Range:%s", f_rng);

    if (NULL == info->fp)
    {
        fota_error("Fail to open \"%s\":%s\r\n", info->localpath, strerror(errno));

        ret = -1;
        goto exit3;
    }

    /* create curl handle */
    curl = curl_easy_init();

    if (NULL == curl)
    {
        fota_info("Fail to create curl!");

        ret = -1;
        fclose(info->fp);
        goto exit3;
    }

    info->curl = curl;
    info->rspcode = HTTP_RSP_PARTIAL_OK;
    memset(info->errmsg, 0, sizeof(info->errmsg));

    /* set curl options */
    curl_easy_setopt(curl, CURLOPT_URL, info->url); //set url
    curl_easy_setopt(curl, CURLOPT_RANGE, f_rng);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 60);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60);
    // curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void* )info->fp); //set download data write fp
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void* )info); //set download data write fp
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write_body);
    // curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L); //enable 4xx errors
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, curl_down_prog_func);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, (void* )info);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L); //enable progress pecent display
    curl_easy_setopt(curl, CURLOPT_VERBOSE, 1L);    /* 打开调试信息*/
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, curl_get_down_header);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, (void* )info); //输出返回头信息
    //curl_easy_setopt(curl, CURLOPT_DEBUGFUNCTION, curl_dbg_info);
#if 1
    if (!strncmp(info->url, "https", 5))
    {
        //设置TLSv1.2
        curl_easy_setopt(curl, CURLOPT_SSLVERSION, CURL_SSLVERSION_TLSv1_2);
        fota_info("CURLOPT_SSL_VERIFYPEER:true, CURLOPT_SSL_VERIFYHOST:2");
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, true);
        curl_easy_setopt(curl, CURLOPT_CAINFO, FOTA_CACERT_PATH);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2);
        curl_easy_setopt(curl, CURLOPT_CAPATH, FOTA_CACERT_DIR);
        //主要是设置加密机套件，OBS不支持GM的加密算法，不设置会报错
        //error:100B3090:elliptic curve routines:ec_GFp_simple_oct2point:invalid encoding
        curl_easy_setopt(curl, CURLOPT_SSL_CTX_FUNCTION, fota_sslctx_function);
    }
#endif

    memset(headval, 0, sizeof(headval));
    if (fota_curl_get_auth(headval[0], headval[1]))
    {
        fota_error("Download OBS-KEY is empty!");
        if (info->callback)
            info->callback(CURL_EVT_FAIL_OBS_KEY, 0x42, "Download OBS-KEY is empty!");
        fclose(info->fp);
        goto exit2;
    }
    hlist = curl_slist_append(hlist, headval[0]);
    hlist = curl_slist_append(hlist, headval[1]);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hlist);
    // fota_info("headval[0]:%s", headval[0]);
    // fota_info("headval[1]:%s", headval[1]);

#if 1
    char nm_dev_name[128]; //net devices name
    /* set interface */
    memset(nm_dev_name, 0, sizeof(nm_dev_name));
    nm_get_interface(NM_PRIVATE_NET, nm_dev_name);
    res = curl_easy_setopt(curl, CURLOPT_INTERFACE, nm_dev_name);
    if (CURLE_OK != res)
    {
        fota_error("Fail to bind device[%s]", nm_dev_name);
        if (info->callback)
            info->callback(CURL_EVT_FAIL_INF, info->lastpct, "Fail to bind device");
        fclose(info->fp);
        goto exit2;
    }
#endif

    /* start download */
    res = curl_easy_perform(curl);

    fflush(info->fp);
    fclose(info->fp);

    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
    if (CURLE_OK != res)
    {
        fota_error("Fail to download,error code:%d,server response:%ld!", res, response_code);
        if (res == CURLE_COULDNT_CONNECT || res == CURLE_COULDNT_RESOLVE_HOST/* ||
            res == CURLE_OPERATION_TIMEDOUT*/)
        {
            if (info->callback)
                info->callback(CURL_EVT_FAIL_RETRY, info->lastpct, "Download need retry!");
        }
        else if (response_code == 403 || response_code == 404)
        {
            if (info->callback)
                info->callback(CURL_EVT_FAIL_OBS_KEY, 0x43,
                               info->errmsg[0] ? info->errmsg : "Download OBS-KEY expired!");
        }
        else
        {
            if (info->callback)
                info->callback(CURL_EVT_FAIL_INF, info->lastpct, "Download failed!");
        }

        ret = res;
    }
    else
    {
        fota_info("curl file down complete,error code:%d,server response:%ld!", res, response_code);
        ret = CURLE_OK;
        if (info->callback)
        {
            if (response_code == HTTP_RSP_PARTIAL_OK)
            {
                info->callback(CURL_EVT_OK, 100, "Download success!");
            }
            else if (response_code == 403 || response_code == 404)
            {
                if (info->callback)
                    info->callback(CURL_EVT_FAIL_OBS_KEY, 0x43,
                                   info->errmsg[0] ? info->errmsg : "Download OBS-KEY expired!");
            }
            else
            {
                if (info->callback)
                    info->callback(CURL_EVT_FAIL_INF, info->lastpct,
                                   info->errmsg[0] ? info->errmsg : "response code not 206");
            }
        }
    }

exit2:
    if (hlist)
        curl_slist_free_all(hlist);
    curl_easy_cleanup(curl);

exit3:
    if (info->callback)
        info->callback(CURL_EVT_APP_TASK_CLEAN, 0, "curl perform end");
    memset(info, 0, sizeof(curl_info_t));

    return ret;
}

static curl_info_t curl_info;
int fota_curl_down_req(fota_file_t *info, void (*callback)(int, int, char*))
{
    pthread_attr_t ta;

    if (NULL == info)
    {
        fota_error("Into the parameter error");
        return -1;
    }

    if (curl_info.used)
    {
        fota_error("curl task is busy");
        return -2;
    }

    memset(&curl_info, 0, sizeof(curl_info_t));
    curl_info.used = 1;
    strcpy(curl_info.url, info->tsp_file_path);
    fota_info("fota url:%s", curl_info.url);
    strcpy(curl_info.localpath,info->tbox_file_path);
    curl_info.callback = callback;
    curl_info.app_cnd = app_conditions;
    curl_info.isrange = info->isrange;
    curl_info.delay = info->delay;
    curl_info.lastpct = -1;

    // fota_info("tsp issued file size[%d]", fota_cali_file_len_get(curl_info.url));

    /* create pthead */
    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&curl_info.tid, &ta, (void *)curl_dld, (void *)&curl_info) < 0)
    {
        fota_error("creating thread fail");

        /* reset infomation */
        memset(&curl_info, 0, sizeof(curl_info_t));
        return -3;
    }

    /* return infomation index */
    return 0;
}
