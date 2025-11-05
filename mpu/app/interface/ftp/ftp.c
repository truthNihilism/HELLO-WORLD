#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <libgen.h>
#include <sys/stat.h>
#include <time.h>
#include <stdlib.h>
#include "log.h"
#include "shell.h"
#include "ftplib.h"

#include "com_app_def.h"
#include "dir.h"
#include "file.h"
#include "ftp_api.h"
#include "init.h"
#include "timer.h"
#include "shell_api.h"
#include "file_proc.h"
#include "cfg_api.h"
#include "dev_api.h"
#include "log_038.h"

#define FTP_MAX_REQ     4
#define STR_OK_FAIL(a)  ((a) ? "success" : "fail")

typedef struct
{
    char user[32];
    char pswd[32];
    char host[64];
    char path[128];
    char buff[1024];
    uint16_t  port;
    void (*callback)(int evt, int par);
    char fpath[256];
    int  used;
    int  cmode; //FTPLIB_PASSIVE
} ftpreq_t;
char ftp_server_url[256]="";

static ftpreq_t        ftp_reqs[FTP_MAX_REQ];
static pthread_mutex_t ftp_mutex;

#define ftp_lock()      pthread_mutex_lock(&ftp_mutex)
#define ftp_unlock()    pthread_mutex_unlock(&ftp_mutex)

static int ftp_paseurl(const char *url, char *usr, char *psw, char *host, uint16_t *port,
                       char *path)
{
/*
    strcpy(usr, "anonymous");
    strcpy(psw, "");*/
    *path = '/';
    *port = 21;

    if (sscanf(url, "ftp://%63[^:@/]/%127s", host, path + 1) == 2 ||
        sscanf(url, "ftp://%63[^:@/]:%hu/%127s", host, port, path + 1) == 3 ||
        sscanf(url, "ftp://%31[^:@/]@%63[^:@/]/%127s", usr, host, path + 1) == 3 ||
        sscanf(url, "ftp://%31[^:@/]@%63[^:@/]:%hu/%127s", usr, host, port, path + 1) == 4 ||
        sscanf(url, "ftp://%31[^:@/]:%31[^:@/]@%63[^:@/]/%127s", usr, psw, host, path + 1) == 4 ||
        sscanf(url, "ftp://%31[^:@/]:%31[^:@/]@%63[^:@/]:%hu/%127s", usr, psw, host, port, path + 1) == 5)
    {
        log_o(LOG_FTP, "host=%s, port=%hu, user=%s, pswd=%s, path=%s",
              host, *port, usr, psw, path);
        return 0;
    }

    return -1;
}

static void *ftp_get(ftpreq_t *req)
{
    char tmpbuf[32],host[70];
    netbuf *ftp_conn, *ftp_file;
    unsigned int f_size, r_size, s_size, time;
    FILE *f_save = NULL;
    int res, err, id = req - ftp_reqs;

    sprintf(host,"%s:%d",req->host,req->port);
    res = FtpConnect(host, &ftp_conn);
    log_o(LOG_FTP, "<%d>:connecting server(%s:%hu)......%s",id, req->host, req->port, STR_OK_FAIL(res));

    if (!res)
    {
        err = FTP_ERR_CONNECT;
        goto get_exit0;
    }
    ftp_conn->cmode = req->cmode;
    res = FtpLogin(req->user, req->pswd, ftp_conn);
    log_o(LOG_FTP, "<%d>: cmode:%d logining to server(user:%s%s%s)......%s",id, ftp_conn->cmode,req->user, req->pswd[0] ? ", pswd:" : "", req->pswd, STR_OK_FAIL(res > 0));

    if (!res)
    {
        err = FTP_ERR_LOGIN;
        goto get_exit1;
    }
    else if(0 > res)
    {
        err = FTP_ERR_LOGIN;
        goto get_exit4;
    }

    res = FtpSize(req->path, &f_size, FTPLIB_IMAGE, ftp_conn);
    sprintf(tmpbuf, "%u", f_size);
    log_o(LOG_FTP, "<%d>:getting remote file size......%s",id, res > 0 ? tmpbuf : "fail");

    if (!res)
    {
        err = FTP_ERR_REMFILE;
        goto get_exit1;
    }
    else if(0 > res)
    {
        err= FTP_ERR_REMFILE;
        goto get_exit4;
    }
    res = FtpAccess(req->path, req->host, FTPLIB_FILE_READ, FTPLIB_IMAGE, ftp_conn, &ftp_file);
    log_o(LOG_FTP, "<%d>:openning remote file(%s)......%s",id, req->path, STR_OK_FAIL(res>0));

    if (!res)
    {
        err = FTP_ERR_REMFILE;
        goto get_exit1;
    }
    else if( 0 > res)
    {
        err = FTP_ERR_REMFILE;
        goto get_exit4;
    }

    if (file_exists(req->fpath))
    {
        file_delete(req->fpath);
    }

    if (dir_make_path(req->fpath, S_IRUSR | S_IWUSR, true) == 0)
    {
        f_save = fopen(req->fpath, "wb");
    }

    log_o(LOG_FTP, "<%d>:creating local file(%s)......%s",id, req->fpath, STR_OK_FAIL(f_save));

    if (!f_save)
    {
        err = FTP_ERR_LOCFILE;
        goto get_exit2;
    }

    r_size = s_size = 0;
    time = tm_get_systick();

    while (r_size < f_size)
    {
        int g_size = FtpRead(req->buff, sizeof(req->buff), ftp_file);

        if (g_size < 0)
        {
            log_o(LOG_FTP, "<%d>:getting file......fail", id);
            err = FTP_ERR_TRANS;
            goto get_exit3;
        }

        if (fwrite(req->buff, 1, g_size, f_save) < g_size)
        {
            log_o(LOG_FTP, "<%d>:getting file......fail", id);
            err = FTP_ERR_LOCFILE;
            goto get_exit3;
        }

        r_size += g_size;

        if (tm_get_systick() - time >=  1000)
        {
            double spd = (double)(r_size - s_size) / 1024;
            double pct = (double)r_size / (double)f_size * 100;

            s_size = r_size;
            time = tm_get_systick();
            log_o(LOG_FTP, "<%d>:getting file......%.1lfkB/s, %.1lf%%", id, spd, pct);

            if (req->callback)
            {
                req->callback(FTP_PROCESS, (int)pct);
            }
        }

    }

    log_o(LOG_FTP, "<%d>:getting file......finished", id);
    err = 0;

get_exit3:
    fclose(f_save);
get_exit2:
    FtpClose(ftp_file);
get_exit1:
    FtpQuit(ftp_conn);
get_exit4:
    FtpNetClose(ftp_conn);
get_exit0:

    if (req->callback)
    {
        err ? req->callback(FTP_ERROR, err) : req->callback(FTP_FINISH, 0);
    }

    ftp_lock();
    req->used = 0;
    ftp_unlock();
    return NULL;
}

void *ftp_put(ftpreq_t *req)
{
    int f_size = 0, w_size, s_size, res, err, id = req - ftp_reqs;
    FILE *f_read;
    char tmpbuf[32], *f_name;
    netbuf *ftp_conn, *ftp_file;
    unsigned int time;

    f_read = fopen(req->fpath, "rb");
    log_o(LOG_FTP, "<%d>:openning local file(%s)......%s",
          id, req->fpath, STR_OK_FAIL(f_read));

    if (!f_read)
    {
        err = FTP_ERR_LOCFILE;
        goto put_exit0;
    }

    res = fseek(f_read, 0, SEEK_END) || (f_size = ftell(f_read)) < 0 || fseek(f_read, 0, SEEK_SET);
    sprintf(tmpbuf, "%d", f_size);
    log_o(LOG_FTP, "<%d>:getting local file size......%s",
          id, res ? "fail" : tmpbuf);

    if (res)
    {
        err = FTP_ERR_LOCFILE;
        goto put_exit1;
    }

    res = FtpConnect(req->host, &ftp_conn);
    log_o(LOG_FTP, "<%d>:connecting server(%s:%hu)......%s",
          id, req->host, req->port, STR_OK_FAIL(res>0));

    if (!res)
    {
        err = FTP_ERR_CONNECT;
        goto put_exit1;
    }
    ftp_conn->cmode = req->cmode;
    res = FtpLogin(req->user, req->pswd, ftp_conn);
    log_o(LOG_FTP, "<%d>: cmode:%d logining to server(user:%s%s%s)......%s",
          id, ftp_conn->cmode, req->user, req->pswd[0] ? ", pswd:" : "", req->pswd, STR_OK_FAIL(res > 0));

    if (!res)
    {
        err = FTP_ERR_LOGIN;
        goto put_exit2;
    }
    else if(0 > res)
    {
        err = FTP_ERR_LOGIN;
        goto put_exit4;
    }
    res = FtpMkdir(req->path, ftp_conn);
    log_o(LOG_FTP, "<%d>:make remote directory(%s)......%s",
          id, req->path, STR_OK_FAIL(res > 0));
    if (!res)
    {
        err = FTP_ERR_REMFILE;
        goto put_exit2;
    }
    else if(0 > res)
    {
        err= FTP_ERR_REMFILE;
        goto put_exit4;
    }
    
    res = FtpChdir(req->path, ftp_conn);
    log_o(LOG_FTP, "<%d>:entering remote directory(%s)......%s",
          id, req->path, STR_OK_FAIL(res > 0 ));

    if (!res)
    {
        err = FTP_ERR_REMFILE;
        goto put_exit2;
    }
    else if(0 > res)
    {
        err= FTP_ERR_REMFILE;
        goto put_exit4;
    }
    f_name = strrchr(req->fpath, '/');
    f_name = f_name ? f_name + 1 : req->fpath;

    res = FtpAccess(f_name, req->host, FTPLIB_FILE_WRITE, FTPLIB_IMAGE, ftp_conn, &ftp_file);
    log_o(LOG_FTP, "<%d>:creating remote file(%s)......%s",
          id, f_name, STR_OK_FAIL(res > 0));

    if (!res)
    {
        err = FTP_ERR_REMFILE;
        goto put_exit2;
    }
    else if(0 > res)
    {
        err = FTP_ERR_REMFILE;
        goto put_exit4;
    }
    w_size = s_size = 0;
    time = tm_get_systick();

    while (w_size < f_size)
    {
        int g_size = fread(req->buff, 1, sizeof(req->buff), f_read);

        if (g_size < sizeof(req->buff) && ferror(f_read))
        {
            log_e(LOG_FTP, "<%d>:putting file......fail", id);
            err = FTP_ERR_LOCFILE;
            goto put_exit3;
        }

        if (g_size > 0 && FtpWrite(req->buff, g_size, ftp_file) < g_size)
        {
            log_e(LOG_FTP, "<%d>:putting file......fail", id);
            err = FTP_ERR_TRANS;
            goto put_exit3;
        }

        w_size += g_size;

        if (tm_get_systick() - time >=  1000)
        {
            double spd = (double)(w_size - s_size) / 1024;
            double pct = (double)w_size / (double)f_size * 100;

            s_size = w_size;
            time = tm_get_systick();
            log_e(LOG_FTP, "<%d>:putting file......%.1lfkB/s, %.1lf%%", id, spd, pct);

            if (req->callback)
            {
                req->callback(FTP_PROCESS, (int)pct);
            }
        }
    }

    log_o(LOG_FTP, "<%d>:putting file......finished", id);
    err = 0;

put_exit3:
    FtpClose(ftp_file);
put_exit2:
    FtpQuit(ftp_conn);
put_exit4:
    FtpNetClose(ftp_conn);
put_exit1:
    fclose(f_read);
put_exit0:

    if (req->callback)
    {
        err ? req->callback(FTP_ERROR, err) : req->callback(FTP_FINISH, 0);
    }

    ftp_lock();
    req->used = 0;
    ftp_unlock();
    return NULL;
}


int ftp_request(int req, int cmode, const char *url, const char *fpath, void (*callback)(int, int))
{
    pthread_t tid;
    pthread_attr_t ta;
    ftpreq_t *ftpreq;
    int i, ret = 0;

    log_o(LOG_FTP, "req= %s, url=%s, local file=%s", req ? "SEND" : "GET", url, fpath);

    ftp_lock();

    for (i = 0, ftpreq = NULL; i < FTP_MAX_REQ; i++)
    {
        if (!ftp_reqs[i].used)
        {
            ftpreq = ftp_reqs + i;
            ftpreq->used = 1;
            ftpreq->cmode = cmode;
            break;
        }
    }

    ftp_unlock();

    if (!ftpreq)
    {
        log_e(LOG_FTP, "FTP service is busy");
        ret = FTP_ERR_BUSY;
    }
    else if (ftp_paseurl(url, ftpreq->user, ftpreq->pswd, ftpreq->host, &ftpreq->port, ftpreq->path))//check url effectiveness
    {
        log_e(LOG_FTP, "invalid url: %s", url);
        ret = FTP_ERR_INVURL;
    }
    else
    {
        ftpreq->callback = callback;
        strncpy(ftpreq->fpath, fpath, 255);
        ftpreq->fpath[255] = 0;
        pthread_attr_init(&ta);
        pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);

        if (pthread_create(&tid, &ta, req ? (void *)ftp_put : (void *)ftp_get, ftpreq) < 0)
        {
            log_e(LOG_FTP, "creating thread fail");
            ret = FTP_ERR_SYSTEM;
        }
    }

    if (ret)
    {
        if (ftpreq)
        {
            ftp_lock();
            ftpreq->used = 0;
            ftp_unlock();
        }

        if (callback)
        {
            callback(FTP_ERROR, ret);
        }
    }

    return ret;
}

const char *ftp_errstr(int err)
{
    static const char *errstr[] =
    {
        "no error",
        "failed in system calling",
        "FTP service is busy",
        "the URL is invalid",
        "failed in connecting",
        "failed in login",
        "failed in remote file accessing",
        "failed in local file accessing",
        "failed in remote directory accessing",
        "failed in transmission",
    };

    if (err < 0 || err > FTP_ERR_TRANS)
    {
        return "";
    }

    return errstr[err];
}

static void ftp_result(int evt, int par)
{
    switch (evt)
    {
        case FTP_ERROR:
            shellprintf(" FTP: error code %d, %s\r\n", par, ftp_errstr(par));
            break;

        case FTP_FINISH:
            shellprintf(" FTP: finished\r\n");
            break;

        case FTP_PROCESS:
            shellprintf(" FTP: process %d%%\r\n", par);
            break;

        default:
            shellprintf(" FTP: unknown event\r\n");
            break;
    }
}

static int ftp_test(int argc, const char **argv)
{
    int req;

    if (argc != 3)
    {
        shellprintf(" para error, usage: ftptst <u/d> <url> <local file>\r\n");
        return -1;
    }

    if (strcmp(argv[0], "d") == 0)
    {
        req = FTP_REQ_GET;
    }
    else if (strcmp(argv[0], "u") == 0)
    {
        req = FTP_REQ_PUT;
    }
    else
    {
        shellprintf(" usage: ftptst <u/d> <url> <local file>\r\n");
        return -1;
    }

    shellprintf(" start to test FTP, req=%s, url=%s, local file=%s\r\n",
                req ? "SEND" : "GET", argv[1], argv[2]);
    return ftp_request(req, FTPLIB_PASSIVE, argv[1], argv[2], ftp_result);
    //return ftp_request(req, argv[1], argv[2], ftp_result);
}

/* �ϴ��ļ���FTP�Ľ������ */
void ftp_upload_logfile_result(int evt,int par)
{
    switch (evt)
    {
        case FTP_ERROR:
            check_delet_file();  //�ϴ�ʧ�ܺ� ɾ��ѹ����
            shellprintf(" FTP: error code %d, %s\r\n", par, ftp_errstr(par));
            break;

        case FTP_FINISH:
            check_delet_file();  //�ϴ��ɹ��� ɾ��ѹ����
            shellprintf(" FTP: finished\r\n");
            break;

        case FTP_PROCESS:
            shellprintf(" FTP: process %d%%\r\n", par);
            break;

        default:
            shellprintf(" FTP: unknown event\r\n");
            break;
    }
}

/* ����ѹ���ļ��� �ϴ���FTP������ */
int ftp_upload_logfile(FILE_PROC_TYPE fileType,char *filePath)
{
    int req;
    // int en = 1;
    req = FTP_REQ_PUT; //����Ϊsendģʽ

    /*����log��ӡ*/
    // if (cfg_set_para(CFG_ITEM_LOG_ENABLE, &en, 1) != 0)
    // {
    //     shellprintf(" save configuration failed!\r\n");
    //     return -1;
    // }

    // log_save_ctrl(en ? dev_get_reboot_cnt() : 0, COM_LOG_DIR);//�ж��Ƿ���Ҫ�ر�log�ļ�������

    // dev_print_softver_delay(); //��ʱ��ӡ�汾��

    shellprintf(" open log enanle!\r\n");
    
    if(NULL == filePath || fileType < 0 || fileType > 2)
    {
        log_e(LOG_FTP, "par error");
        return -1;
    }
    
    log_o(LOG_FTP, "filePath =%s",filePath);
    ftp_request(req,FTPLIB_PASSIVE,ftp_server_url, filePath, ftp_upload_logfile_result);
    //ftp_request(req,ftp_server_url, filePath, ftp_upload_logfile_result);

    return 0;
}

static int shcmd_ftpgetlog(unsigned argc, const char **argv)
{
    if (argc != 1)
    {
        sh_print(" para error, usage: ftpgetlog <url>\r\n");
        return -1;
    }
    /*�ر�log��ӡ*/
    // int en = 0;
    // if (cfg_set_para(CFG_ITEM_LOG_ENABLE, &en, 1) != 0)
    // {
    //     sh_print(" save configuration failed!\r\n");
    //     return -1;
    // }
    // sh_print(" close log enanle!\r\n");
    
    strcpy(ftp_server_url,argv[0]);
    sh_print(" start to transfer log , url=%s\r\n", ftp_server_url);
    ftp_compress_log_file_handler();
    sh_leave(0);
    return 0;
}
DECLARE_SHCMD(ftpgetlog,
    "ftpgetlog",
    "Usage: ftpgetlog <ftp_server_url>\n");

int ftp_init(int phase)
{
    int ret = 0;

    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            pthread_mutex_init(&ftp_mutex, NULL);
            memset(ftp_reqs, 0, sizeof(ftp_reqs));

            break;

        case INIT_PHASE_OUTSIDE:
            // ret |= shell_cmd_register("ftptst", ftp_test, "test FTP functions");
            // ret |= shell_cmd_register("ftpgetlog", ftpgetlog, "Transfer logs to the specified FTP server address");//ftp_get_log
            FtpInit();

        default:
            break;
    }

    return ret;
}
