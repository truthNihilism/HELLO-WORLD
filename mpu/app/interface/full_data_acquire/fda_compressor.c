
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>
#include "dir.h"
#include "file.h"
#include "dev_api.h"
#include "fda.h"

static unsigned int stop = 1;
static FDA_CALLBACK localCB;
static pthread_t    compressor_tid;
static RAM_FILE   * g_rf;
static pthread_mutex_t compressor_mtx = PTHREAD_MUTEX_INITIALIZER;
static int          busy;

__attribute__((unused)) static char * getTimeStr(unsigned int sec)
{
    static char strbuf[64] = {0};
    time_t rawtime = sec;
    struct tm timenow;
    
    localtime_r(&rawtime, &timenow);
    
    memset(strbuf, 0, sizeof(strbuf));
    snprintf(strbuf, sizeof(strbuf), "%02d%02d%02d_%02d:%02d:%02d", \
        (timenow.tm_year + 1900) % 100, timenow.tm_mon + 1, timenow.tm_mday, \
        timenow.tm_hour,         timenow.tm_min,     timenow.tm_sec);

    return strbuf;
}

static char * getTimeStrSpaced(unsigned int sec)
{
    static char strbuf[64] = {0};
    time_t rawtime = sec;
    struct tm timenow;
    
    localtime_r(&rawtime, &timenow);
    
    memset(strbuf, 0, sizeof(strbuf));
    snprintf(strbuf, sizeof(strbuf), "%02d%02d%02d_%02d%02d%02d", \
        (timenow.tm_year + 1900) % 100, timenow.tm_mon + 1, timenow.tm_mday, \
        timenow.tm_hour,         timenow.tm_min,     timenow.tm_sec);

    return strbuf;
}

RAM_FILE * get_rf(void)
{
    RAM_FILE   * rf;
    
    pthread_mutex_lock(&compressor_mtx);
    rf = g_rf;
    pthread_mutex_unlock(&compressor_mtx);

    return rf;
}

void reset_rf(void)
{
    pthread_mutex_lock(&compressor_mtx);
    g_rf = 0;
    busy = 0;
    pthread_mutex_unlock(&compressor_mtx);
}

/*
static void get_bcd(char * fname, char * bcd)
{
    memcpy(bcd, fname, 6);
    memcpy(bcd + 6, fname + 7, 6);
    strcat(bcd, ".asc");
}
*/

static void * compressor_main(void)
{
    unsigned int rfsize;
    unsigned int targetSize;
    char srcFile[128];
    char cmd[512];
    char newname[128];
    
    prctl(PR_SET_NAME, "COMPRESSOR");

    while (1)
    {
        RAM_FILE * rf = NULL;

        fda_periodic_check();

        if(!rf && busy)
        {
            rf = get_rf();
            log_o(LOG_FDA, " [buf] formating data on 0x%x", (unsigned int)rf);
        }

        /* progressive compression */
        if(localCB)
        {
            (*localCB)(COMP_EVT_COMPRESS, NULL);
        }
            
        if(rf)
        {
            // compress start
            if(localCB)
            {
                (*localCB)(COMP_EVT_TIDYUP, rf);
                (*localCB)(COMP_EVT_START, rf);
            }
            
            if(rf->fileDataLen)
            {
                memset(srcFile, 0, sizeof(srcFile));
                strcpy(srcFile, rf->filePath);
                
                log_o(LOG_FDA, " [CHUNK] saving %s, (ram: %u), (emmc: %u, %u) (errCnt %u)", srcFile, \
                rf->ramDataLen, rf->fileDataLen, getfilesize(rf->filePath), rf->errCnt);

                /* generate dst file name */
                memset(newname, 0, sizeof(newname));
                snprintf(newname, sizeof(newname) - 1, "%s_%08x_%08x.zip", getTimeStrSpaced(rf->startTime), rf->startUpTime, rf->duration);
                
                /* compose file move cmd */
                memset(cmd, 0, sizeof(cmd));
                sprintf(cmd, "mv -f %s %s%s", srcFile, FDA_DATA_PATH, newname);
                
                rfsize = getfilesize(srcFile);
                if(fda_filemgr_request(rfsize) == RET_FAILED)
                {
                    targetSize = (rfsize > MIN_REMOVE_SIZE)?(rfsize + MIN_REMOVE_SIZE/2):MIN_REMOVE_SIZE;
                    if(fda_filemgr_remove(targetSize))
                    {
                        log_o(LOG_FDA, "[FDA] can not free space");
                        fda_filemgr_dumpfiles();
                        rf = 0;
                        busy = 0;
                        continue;
                    }
                }

                /* final move */
                log_o(LOG_FDA, " [CHUNK] cmd: %s", cmd);
                system(cmd);

                fda_filemgr_add(newname);
            }
            
            // compress done
            if(localCB)
            {
                (*localCB)(COMP_EVT_DONE, rf);
            }
            reset_rf();
        }
        else
        {
           if(stop){
               sleep(2);
           }else{
               usleep(100 * 1000);
           }
        }
    }

    return NULL;
}

void fda_compressor_start(void)
{
    stop = 0;
}

void fda_compressor_stop(void)
{
    stop = 1;
}

int fda_compressor_init(void)
{
    int ret;
    pthread_attr_t ta;
    struct sched_param param;
    
    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);

    pthread_attr_setinheritsched(&ta, PTHREAD_EXPLICIT_SCHED);
    pthread_attr_setschedpolicy(&ta, SCHED_FIFO);

    param.sched_priority = 1;
    pthread_attr_setschedparam(&ta, &param);
    
    // create working thread
    ret = pthread_create(&compressor_tid, &ta, (void *)compressor_main, NULL);
    if (ret != 0)
    {
        return -1;
    }
    
    return 0;
}

int fda_compressor_commit(RAM_FILE * rf)
{
    pthread_mutex_lock(&compressor_mtx);
    if(!g_rf)
    {
        g_rf = rf;
        busy = 1;
        pthread_mutex_unlock(&compressor_mtx);
        return 0;
    }
    pthread_mutex_unlock(&compressor_mtx);

    return -1;
}

__attribute__((unused)) int fda_compressor_busy(void)
{
    return busy;
}

void fda_compressor_regcallback(FDA_CALLBACK cb)
{
    localCB = cb;
}

