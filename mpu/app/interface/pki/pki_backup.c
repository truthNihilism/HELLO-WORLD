#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <sys/time.h>
#include "com_app_def.h"
#include "dir.h"
#include "file.h"
#include "pki.h"

#define PKI_FILENUM_MAX  5


typedef struct
{
    char filename[64];
}pkifile_t;

static const pkifile_t file_tab[PKI_FILENUM_MAX]=
{
    {"clientCert.crt"},
    {"clientCert.key"},
    {"CA.crt"},
    {"clientCert_enc.crt"},
    {"clientCert_enc.key"},
};


static int file_pki_path_check(char *path)
{
    if(path == NULL)
    {
        log_e(LOG_FOTON,"pki check path is NULL\n");
        return -1;
    }
    if(!dir_exists(path))
    {
        return -1;
    }
    return 0;
}

static int file_pki_file_check(char *path, char *filename)
{
    char pfile[64] = {0};
    if(path == NULL)
    {
        log_o(LOG_FOTON,"pki check path is NULL\n");
        return -1;
    }
    if(filename == NULL)
    {
        log_o(LOG_FOTON,"pki check filename is NULL\n");
        return -1;
    }
    if(sizeof(pfile) < (strlen(path) + strlen(filename)))
    {
        log_o(LOG_FOTON,"pki check file lengnth error\n");
        return -1;
    }
    strcpy(pfile,path);
    strcat(pfile,filename);
    if(!file_exists(pfile))
    {
        log_o(LOG_FOTON,"file :%s not exist\n",pfile);
        return -1;
    }

    if(!file_size(pfile))
    {
        log_o(LOG_FOTON, "file(%s) pki check file size is 0\n",pfile);
        return -1;
    }
    return 0;
}


static int file_pki_file_sync(char *src, char *dst, char *filename)
{
    char path_s[64] = {0};
    char path_d[64] = {0};
    int err_cnt = 0;
    #ifdef FUNC_CAR_38
    int ret = 0;
    #endif
    if(src == NULL || dst == NULL || filename == NULL)
    {
        log_o(LOG_FOTON,"param is NULL\n");
        return -1;
    }
    if(sizeof(path_s) <(strlen(src) + strlen(filename)) 
    || sizeof(path_d) <(strlen(dst) + strlen(filename)))
    {
        log_e(LOG_FOTON,"param length error\n");
        return -1;
    }
    
    strcpy(path_s,src);           //获取路径
    
    if(file_pki_file_check(path_s,filename) < 0)
    {
        log_e(LOG_FOTON,"file(%s) of src is no exist!!!\n",filename);
        return -1;
    }
    strcat(path_s,filename);      //获取源文件名 
    strcpy(path_d,dst);           //获取备份路径  
    strcat(path_d,filename);      //获取备份文件名  
    #ifdef FUNC_CAR_38
    if(file_comp(path_s,path_d))
    {
        do
        {
            ret = file_copy(path_s,path_d);
            ret = file_comp(path_s,path_d);
            err_cnt++;
        } while(ret && err_cnt <= 5);
    }
    #endif
    
    if(!err_cnt)
    {
        log_i(LOG_FOTON,"file(%s) MD5 is same\n",path_s);
    }
    else if(err_cnt <= 5)
    {
        log_o(LOG_FOTON,"file(%s) bk successud!!!\n",path_s);
    }
    else
    {
        log_e(LOG_FOTON,"copy file fail :%s",path_s);
        return -1;
    }
    return 0;
}


int pki_file_backup(char *srcpath, char *bakpath)
{
    int i = 0;
    if(srcpath == NULL || bakpath == NULL)
    {
        log_e(LOG_FOTON,"path(bakpath) is NULL!\n");
        return -1;
    }

    log_o(LOG_FOTON,"file_sync src: %s to dst: %s \n" ,srcpath, bakpath);

    if(file_pki_path_check(srcpath) < 0)
    {
        log_e(LOG_FOTON,"path(%s) is no exits!!!\n",srcpath);
        if (dir_make_path(srcpath, S_IRUSR | S_IWUSR | S_IXUSR, false))
        {
            log_e(LOG_FOTON,"Fail to create dir:%s", srcpath);      // 创建指定路径
        }
        return -1;
    }

    if(file_pki_path_check(bakpath) < 0)
    {
        if (dir_make_path(bakpath, S_IRUSR | S_IWUSR | S_IXUSR, false))
        {
            log_e(LOG_FOTON,"Fail to create dir:%s", bakpath);      // 创建指定路径   
        }
    }

    for( i = 0;i< PKI_FILENUM_MAX;i++)
    {
        char *file_name = (char *)(file_tab[i].filename);
        if(file_pki_file_sync(srcpath,bakpath,file_name) < 0)
        {
            log_e(LOG_FOTON,"path(%s%s) is write error!!!\n",srcpath,(const char *)(file_tab[i].filename));
        }
    }
    return 0;
}



