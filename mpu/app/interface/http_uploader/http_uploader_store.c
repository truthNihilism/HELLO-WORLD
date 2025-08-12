
#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
//#include "qep_port.h"

#include "log_038.h"
#include "nm_api.h"
#include "pm_api.h"
#include "tcom_api.h"
#include "shell_api.h"
#include "dev_api.h"
#include "can_api.h"
#include "timer.h"
#include "cfg_api.h"
#include "cfg_para_api.h"
#include "diag.h"
#include "file.h"
#include "dir.h"

#include "http_uploader_api.h"
#include "http_uploader.h"

#include "rawcan_http_api.h"

extern char * outgoBuf;
extern unsigned long long dataChunkId;

static char g_verTbl[MAX_VER_TBL_SIZE];
static unsigned char g_verBuf[64 + 1];
static unsigned char g_upTimeBuf[32 + 1];
static unsigned char g_hasTbl;

static VER_TBL_VARIATION ver_variation(void)
{
    unsigned char verBuf[64 + 1];
    unsigned int  dataLen = 64;    
    unsigned char upTimeBuf[32 + 1];
    unsigned int  upTimeLen = 32;
    unsigned char hasTbl = 0;
    unsigned int  hasTblLen = 1;
    
    memset(verBuf, 0, sizeof(verBuf));
    memset(upTimeBuf, 0, sizeof(upTimeBuf));

    cfg_get_para(CFG_ITEM_FT_HTTP_POST_TBLVERSION, verBuf,  &dataLen);
    cfg_get_para(CFG_ITEM_FT_HTTP_POST_UPDATETIME, upTimeBuf,  &upTimeLen);
    cfg_get_para(CFG_ITEM_FT_HTTP_POST_HASTBL, &hasTbl,  &hasTblLen);

    if( !hasTbl )
    {
        log_o(LOG_HTTPUP, " vertbl VARY_TBL_INVALID");
        return VARY_TBL_INVALID;
    }
    
    if( g_hasTbl )
    {
        log_o(LOG_HTTPUP, " vertbl g_verbuf(%s), g_uptimebuf(%s) verbuf(%s), uptimebuf(%s) ", g_verBuf, g_upTimeBuf, verBuf, upTimeBuf );
        if( (!memcmp(g_verBuf, verBuf, 64)) && (!memcmp(g_upTimeBuf, upTimeBuf, 32)) )
        {
            log_o(LOG_HTTPUP, " vertbl VARY_SAME_ASLAST");
            return VARY_SAME_ASLAST;
        }
        else
        {
            log_o(LOG_HTTPUP, " vertbl VARY_DIFF_SINCELAST");
            return VARY_DIFF_SINCELAST;
        }
    }
    else
    {
        log_o(LOG_HTTPUP, " vertbl VARY_NEWLY_OBTAINED");
        return VARY_NEWLY_OBTAINED;
    }    
}

unsigned char * httpuploader_store_getVersion(void)
{
    static unsigned char verBuf[64 + 1];
    unsigned int  dataLen = 64;    
    
    memset(verBuf, 0, sizeof(verBuf));
    cfg_get_para(CFG_ITEM_FT_HTTP_POST_TBLVERSION, verBuf,  &dataLen);
    
    return verBuf;
}

unsigned char * httpuploader_store_getUpTime(void)
{ 
    static unsigned char upTimeBuf[32 + 1];
    unsigned int  upTimeLen = 32;

    memset(upTimeBuf, 0, sizeof(upTimeBuf));
    cfg_get_para(CFG_ITEM_FT_HTTP_POST_UPDATETIME, upTimeBuf,  &upTimeLen);

    return upTimeBuf;
}

int httpuploader_store_checkReady(HTTPUPLOADER_USER_CB cb)
{
    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_HTTPUP, " emmc status error");
        return -2;
    }
    
    if(cb)
    {
        (*cb)(CB_EVT_STORAGE_READY, 0);
    }

    return 0;
}

int httpuploader_store_checkVerTbl(HTTPUPLOADER_USER_CB cb)
{
    unsigned char dataBuf[64 + 1];
    unsigned int  dataLen = 64;
    unsigned char upTimeBuf[32 + 1];
    unsigned int  upTimeLen = 32;
    unsigned char hasTbl = 0;
    unsigned int  hasTblLen = 1, has = 0;

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_HTTPUP, " emmc status error");
        return -2;
    }

    if (file_exists(VER_TBL_SAVE_PATH))
    {
        memset(dataBuf, 0, sizeof(dataBuf));
        cfg_get_para(CFG_ITEM_FT_HTTP_POST_TBLVERSION, dataBuf,  &dataLen);

        memset(upTimeBuf, 0, sizeof(upTimeBuf));
        cfg_get_para(CFG_ITEM_FT_HTTP_POST_UPDATETIME, upTimeBuf,  &upTimeLen);

        cfg_get_para(CFG_ITEM_FT_HTTP_POST_HASTBL, &hasTbl,  &hasTblLen);

        if(strlen((char *)dataBuf) == 0 || strlen((char *)upTimeBuf) == 0)
        {
            hasTbl = 0;
            cfg_set_by_id(CFG_ITEM_FT_HTTP_POST_HASTBL, &hasTbl, sizeof(hasTbl), 0);
        }
        
    	log_o(LOG_HTTPUP, " vertbl valid, dataBuf(%d) upTimeBuf(%d) hasTbl(%d)", strlen((char *)dataBuf), strlen((char *)upTimeBuf), hasTbl);
    	
        if(cb)
        {
            has = (unsigned int)hasTbl;
            (*cb)(CB_EVT_VERTBL_LOADED, (void *)&has);
        }
    }
    else
    {
        httpuploader_store_delVerTbl();

        log_o(LOG_HTTPUP, " vertbl invalid");
        if(cb)
        {
            has = 0;
            (*cb)(CB_EVT_VERTBL_LOADED, (void *)&has);
        }
    }

    /* make sure 'last state' gets cleaned if has == 0 */
    memset(g_verBuf, 0, sizeof(g_verBuf));
    memset(g_upTimeBuf, 0, sizeof(g_upTimeBuf));
    
    if(has)
    {
        dataLen = 64;
        cfg_get_para(CFG_ITEM_FT_HTTP_POST_TBLVERSION, g_verBuf,  &dataLen);

        upTimeLen = 32;
        cfg_get_para(CFG_ITEM_FT_HTTP_POST_UPDATETIME, g_upTimeBuf,  &upTimeLen);
    }
    
    g_hasTbl = has;

    return 0;
}

int httpuploader_store_delVerTbl(void)
{
    unsigned char dataBuf[64 + 1];
    unsigned char hasTbl;
    
    memset(dataBuf, 0, sizeof(dataBuf));
    cfg_set_by_id(CFG_ITEM_FT_HTTP_POST_TBLVERSION,  dataBuf, 64, 1);

    memset(dataBuf, 0, sizeof(dataBuf));
    cfg_set_by_id(CFG_ITEM_FT_HTTP_POST_UPDATETIME,  dataBuf, 32, 1);

    hasTbl = 0;
	cfg_set_by_id(CFG_ITEM_FT_HTTP_POST_HASTBL, &hasTbl, sizeof(hasTbl), 0);

    if (file_exists(VER_TBL_SAVE_PATH))
    {
        file_delete(VER_TBL_SAVE_PATH);
    }
    
	log_o(LOG_HTTPUP, " vertbl deleted");

	return 0;
}

int httpuploader_store_saveVerTbl(char * verStr)
{
    int ret, fd;
    int wlen = 0, len = strlen(verStr);
    
    if(len > MAX_VER_TBL_SIZE)
    {
        log_e(LOG_HTTPUP, " vertbl size too large");
        return -1;
    }

    if (!file_exists(VER_TBL_SAVE_PATH))
    {
        ret = dir_make_path(VER_TBL_SAVE_PATH, S_IRUSR | S_IWUSR | S_IXUSR, true);

        if (ret != 0)
        {
            log_e(LOG_HTTPUP, " vertbl create failed");
            return -1;
        }
    }

    if ((fd = open(VER_TBL_SAVE_PATH, O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_HTTPUP, " open %s fail", VER_TBL_SAVE_PATH);
        return -1;
    }

    while (wlen < len)
    {
        if (DIAG_EMMC_OK != get_emmc_status())
        {
            log_e(LOG_HTTPUP, " emmc status error");
            return -2;
        }

        int code = write(fd, verStr + wlen, len - wlen);

        if (code < 0)
        {
            if (EINTR == errno)
            {
                continue;
            }

            return -1;
        }

        if (code == 0)
        {
            break;
        }

        wlen += code;
    }

    log_o(LOG_HTTPUP, " vertbl saved");
	return 0;
}

int httpuploader_store_pushVerTable(void)
{
    int ret, fd;

    log_o(LOG_HTTPUP, " push vertbl");
    if (file_exists(VER_TBL_SAVE_PATH))
    {
        if ((fd = open(VER_TBL_SAVE_PATH, O_RDONLY)) >= 0)
        {
            int rlen = 0;

            memset(g_verTbl, 0, sizeof(g_verTbl));
            
            while (rlen < sizeof(g_verTbl))
            {
                if (DIAG_EMMC_OK != get_emmc_status())
                {
                    log_e(LOG_FOTON, "emmc status error");
                    
                    close(fd);
                    return -2; //formatting
                }

                ret = read(fd, g_verTbl + rlen, sizeof(g_verTbl) - rlen);
                
                if (ret < 0)
                {
                    if (EINTR == errno)
                    {
                        continue;
                    }

                    close(fd);
                    return -1;
                }

                if (ret == 0)
                {
                    break;
                }

                rlen += ret;
            }

            /* pre-check of the config file */
            if(strstr(g_verTbl, "tunnelId") && strstr(g_verTbl, "canItems"))
            {
                /* send big str to can service */
                //printf("------\r\n%s\r\n------\r\n", g_verTbl);
#ifdef USE_RAWCAN
                pushVerTable(g_verTbl, ver_variation());
#endif
            }
            else
            {
                log_o(LOG_HTTPUP, " cfg table has no 'can section', so can cap won't be started");
                rlen = 0;
            }
            
            close(fd);
            return rlen;
        }
    }
    
    return 0;
}

int httpuploader_store_startCanCap(void)
{
    log_o(LOG_HTTPUP, " start can cap");
#ifdef USE_RAWCAN
    startCanCap();
#endif    
    return 0;
}

int httpuploader_store_stopCanCap(void)
{
    log_o(LOG_HTTPUP, " stop can cap");
#ifdef USE_RAWCAN
    stopCanCap();
#endif     
    return 0;
}

int httpuploader_store_getCanData(void)
{
    if(dataChunkId)
    {
        return 0;
    }
    
    if(!dataChunkId)
    {
#ifdef USE_RAWCAN
        if(getOneShot(&outgoBuf, &dataChunkId) > 0)
        {
            dataChunkId++;
            log_o(LOG_HTTPUP, " >>> get one shot (%llu, buf:0x%x, datalen:%d)", dataChunkId - 1, outgoBuf, strlen(outgoBuf));
            return 0;
        }
#endif 
    }

    return 1;
}

int httpuploader_store_confirmCanCap(void)
{    
    if(dataChunkId)
    {
        log_o(LOG_HTTPUP, " <<< confirm one shot (%llu)", dataChunkId - 1);
#ifdef USE_RAWCAN
        delOneShot(dataChunkId - 1);
#endif 
    }

    dataChunkId = 0;
    outgoBuf = 0;
    
    return 0;
}

