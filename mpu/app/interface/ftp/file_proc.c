#include <sys/times.h>
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include "file_proc.h"
#include "log.h"
#include "file.h"
#include "timer.h"
#include "dev_api.h"
#include "com_app_def.h"
#include "microtar.h"
#include "dir.h"
#include "log_file_mgr.h"
#include "../../../base/minizip/zip.h"

static FILE_PROC_REQ_PAR_TYPE req;

/*pack tar*/
static int tar_log_file_proc(char *tarpath)
{
    int ret = 0;
    RTCTIME time;

    if( NULL ==  tarpath)
    {
        log_e(LOG_FTP, "par error");
        return -1;        
    }

    /*check EMMC status*/
    if(DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FTP,"emmc status is not ok!");
        return -2;
    }

    if(!dir_exists(COM_LOG_DIR) || dir_is_empty(COM_LOG_DIR))
    {
        log_e(LOG_FTP, "log file dir not exists or empty:%s", COM_LOG_DIR);
        return -3;
    }

    /*check tar path exist, to creat if no exist*/
    if(!dir_exists(COM_LOG_GZ_DIR))
    {
        if(dir_make_path(COM_LOG_GZ_DIR, S_IRUSR | S_IWUSR | S_IXUSR ,false))
        {
            log_e(LOG_FTP, "Fail to create dir:%s", COM_LOG_GZ_DIR);
            return -4;
        }
    }

    memset(&time, 0, sizeof(time));
    strcpy(tarpath,COM_LOG_GZ_DIR);
    tm_get_abstime(&time);
    sprintf(tarpath + strlen(tarpath), "/%04d%02d%02d%02d%02d%02d_%s.tar",time.year,time.mon,time.mday,time.hour,time.min,time.sec,COM_APP_MAIN_VER);

    /* 遍历log文件路劲，将log文件 */
    {
        DIR *dir;
        struct dirent *file;
        char tmp_path[256];
        char data_buf[64 * 1024]; //buffer
        FILE *srcfp;
        int numBytes = 0; //read length from file
        long filesize;    //log file size
        mtar_t tar;       //tar file

        /* open csv file path*/
        /* csv:第一行包含表格的列标签，随后每一行代表表格的一行。逗号分割行中的单元格 */
        if((dir = opendir(COM_LOG_DIR)) == NULL)
        {
            log_e(LOG_FTP, "Fail to open dir, error:%s, path;%s", strerror(errno), COM_LOG_DIR);
            ret = -5;
            goto exit4;            
        }

        /* open tar file */
        if(MTAR_ESUCCESS !=mtar_open(&tar, tarpath, "w"))
        {
            log_e(LOG_FTP, "Fail to open tar file:%s", tarpath);
            ret = -6;
            goto exit3;
        }

        /*循环读取目录中log文件*/
        while ( (file = readdir(dir)) != NULL )
        {
            if (strcmp(file->d_name, ".") == 0 || strcmp(file->d_name, "..") == 0)
            {
                continue;
            }

            /* 普通文�?*/        
			if (DT_REG == file->d_type)
            {
                /* 判断为log文件 */          
				if (strstr(file->d_name, "log_"))
                {
                    strcpy(tmp_path, COM_LOG_DIR);
                    strcat(tmp_path, file->d_name);
                    log_o(LOG_FTP, "file:%s", file->d_name);

                    /* 打开log文件 */
                    srcfp = fopen(tmp_path, "r");
                    if (NULL == srcfp)
                    {
                        log_e(LOG_FTP, "Fail to open file:%s ,error:%s", tmp_path, strerror(errno));
                        ret = -7;
                        goto exit2;
                    }

                    /* 获取log文件大小 */
                    fseek(srcfp, 0, SEEK_END);
                    filesize = ftell(srcfp);
                    fseek(srcfp, 0, SEEK_SET);

                    /* 往tar中加文件 */                    
					if (MTAR_ESUCCESS != mtar_write_file_header(&tar, file->d_name, filesize))
                    {
                        log_e(LOG_FTP, "Fail to add file to tar pack");
                        ret = -8;
                        goto exit1;
                    }

                    /* 循环读文件内容，写到tar包中 */       
					while (!feof(srcfp))
                    {
                        numBytes = fread(data_buf, 1, sizeof(data_buf), srcfp);

                        if (MTAR_ESUCCESS != mtar_write_data(&tar, data_buf, numBytes))
                        {
                            ret = -9;
                            goto exit1;
                        }

                        if (ferror(srcfp))
                        {
                            ret = -10;
                            goto exit1;
                        }
                    }
                exit1:
                    fclose(srcfp);
                }
            }
        }
    exit2: //关闭tar�?      
	    mtar_finalize(&tar);
        mtar_close(&tar);       
    exit3: 
		//关闭log文件所在路�?       
		closedir(dir);
    }

exit4:
    return ret;
}

/*压缩gz*/
static int gz_log_file(char *path)
{
    FILE *tarFd;
    gzFile gzFd;
    char zbuf[64 * 1024];
    size_t read_len;
    char tar_path[256];

    if (NULL == path || NULL == strstr(path, ".tar"))
    {
        log_e(LOG_FTP, "par error");
        return -1;
    }
    /* path 是打包后的tar文件 */
    strcpy(tar_path, path);

    tarFd = fopen(path, "rb");
    if (tarFd == NULL)
    {
        log_e(LOG_FTP, "Fail to open tar file [%s],error:%s", path, strerror(errno));
        return -2;
    }

    strcat(path, ".gz");
    gzFd = gzopen(path, "wb");
    if (gzFd == NULL)
    {
        fclose(tarFd);
        log_e(LOG_FTP, "gzopen error\n");
        return -3;
    }

    while ((read_len = fread(zbuf, 1, sizeof(zbuf), tarFd)) > 0)
    {
        gzwrite(gzFd, zbuf, read_len);
    }

    gzclose(gzFd);
    fclose(tarFd);
    remove(tar_path);
    return 0;    
}

/*
    检查删除无用文�?*/
void check_delet_file(void)
{
    if(DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FTP, " emmc_status is not ok");
        return;
    }
    /* 删除遗留的黑匣子数据ZIP文件 */    
	if (!dir_is_empty(COM_LOG_GZ_DIR))
    {
        if (dir_remove_path(COM_LOG_GZ_DIR))
        {
            log_e(LOG_FTP, "Fail to remove dir:%s", COM_LOG_GZ_DIR);
            return;
        }
        sync();

        log_e(LOG_FTP, "*********** delete file ***********");

    }
}

/*
*  压缩/media/sdcard/log下的log文件
*/
static int comperss_log_file_proc(FILE_PROC_REQ_PAR_TYPE *par, char *file_path)
{
    char pathlocal[512];
    
    if(NULL == par || NULL == file_path)
    {
        log_e(LOG_FTP,"par is NULL");
        return -1;
    }

    memset(pathlocal,0,sizeof(pathlocal));

    /*打包tar*/
    /*打包操作：也就是备份操作，可以将一个文件、多个文件或一个目录打包成一个文件，tar本身只是打包，而不是压�?/*/
    log_o(LOG_FTP,"start comperss log");
    if(tar_log_file_proc(pathlocal))
    {
        log_e(LOG_FTP,"fail to pack tar");
        return -2;
    }

    /*压缩gz*/
    if(gz_log_file(pathlocal)) //tar文件的地址
    {
        log_e(LOG_FTP,"fail to comperss");
        return -3;        
    }

    strcpy(file_path,pathlocal);

    log_o(LOG_FTP,"compress end,target file:%s",file_path);

    return 0;
}

/*
* 文件处理线程
*/
void *file_proc_thread_run(void *par)
{
    char file_path[512];
    FILE_PROC_REQ_PAR_TYPE *file_par;
    int success = 0;

    log_o(LOG_FTP,"thread run...");

    if( NULL == par )
    {
        log_e(LOG_FTP,"oar is NULL");
        return NULL;
    }

    file_par = (FILE_PROC_REQ_PAR_TYPE *)par;

    memset(file_path,0,sizeof(file_path));

    switch(file_par->type)
    {
        case FILE_PROC_TYPE_LOG:
            if(comperss_log_file_proc(file_par,file_path))
            {
                log_e(LOG_FTP,"fail to comperss log file");
            }
            else
            {
                success = 1;
            }
            break;

        default:
            log_e(LOG_FTP,"unknow file type",file_par->type);
            break;
    }

    /* 生成压缩文件是否成功 */  
    if(success)
    {
        log_o(LOG_FTP,"comperss log file success");
        file_par->callback(FILE_PROC_RST_OK,file_par->type,file_path,strlen(file_path));
    }
    else
    {
        if(file_par->callback)
        {
            log_o(LOG_FTP,"do callback");
            file_par->callback(FILE_PROC_RST_FAIL,file_par->type,NULL,0);
        }
    }

    return NULL;
}

/*文件处理请求
*参数�?[IN] req: 请求信息
*返回�?*       0：成�?   其他，失�?*/
int file_proc_req(FILE_PROC_REQ_PAR_TYPE *preq)
{
    pthread_attr_t ta;
    pthread_t tid;

    if(NULL == preq || preq->type >= FILE_PROC_TYPE_MAX)
    {
        log_e(LOG_FTP,"par error");
        return -1;
    }

    /*create pthead*/
    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);
    if(pthread_create(&tid, &ta, file_proc_thread_run, (void *)preq) < 0)
    {
        log_e(LOG_FTP,"create thread fail");
        return -2;
    }

    return 0;
}

extern int ftp_upload_logfile(FILE_PROC_TYPE fileType,char *filePath);
/*处理压缩日志文件的回调函�?/*/
static void file_proc_cb(FILE_PROC_RST_TYPE result,FILE_PROC_TYPE type,char *par,int len)
{
    switch(result)
    {
        case FILE_PROC_RST_OK:
            ftp_upload_logfile(type,par);
            log_o(LOG_FTP, "proc success:%s",par);
            break;

        case FILE_PROC_RST_FAIL:
            log_e(LOG_FTP, "fail to proc");
            break;

        case FILE_PROC_RST_PCT:
            break;

        default:
            log_e(LOG_FTP, "unknown result");
            break;
    }

    return;
}

/*处理压缩日志文件消息*/
int ftp_compress_log_file_handler(void)
{
    req.type = FILE_PROC_TYPE_LOG;
    req.callback = file_proc_cb; 

    if(file_proc_req(&req))
    {
        log_e(LOG_FTP,"Fail to request");
        return -1;
    }

    return 0;
}
