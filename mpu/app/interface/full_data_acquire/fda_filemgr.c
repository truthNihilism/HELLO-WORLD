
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
#include "queue.h"

struct FILE_ITEM
{
    char filename[64];
    char uploadedUri[128];
    unsigned int time;
    unsigned int duration;
    unsigned int size;
    unsigned char valid;      /* invalid:0  updated:1  newly added:2 */
    unsigned char needtrans;  /* files needs to be transmitted to HTTP server under one upload task */
    unsigned char transdone;  /* 1: uploaded to HTTP server, 2: result uploaded to TSP */
    TAILQ_ENTRY(FILE_ITEM) item;
};

typedef TAILQ_HEAD(, FILE_ITEM) QUEUE_HEADER;

static pthread_mutex_t filemgr_mtx = PTHREAD_MUTEX_INITIALIZER;
static char readBuf[MAX_FILEITEM_NUM * 64];
static int filesCnt, oldcnt, newcnt;
static unsigned int itercnt;

static struct FILE_ITEM itemspaces[MAX_FILEITEM_NUM];
static TAILQ_HEAD(, FILE_ITEM) freequeue;
static TAILQ_HEAD(, FILE_ITEM) dataqueue;
static int filemgr_checked;
static int g_fileMgrCtl = 1;

#if 1
void do_lock_filemgr(pthread_mutex_t * mtx, const char * caller);
void do_unlock_filemgr(pthread_mutex_t * mtx, const char * caller);

#define lock_filemgr(x)   do_lock_filemgr(x, __FUNCTION__)
#define unlock_filemgr(x) do_unlock_filemgr(x, __FUNCTION__)

void do_lock_filemgr(pthread_mutex_t * mtx, const char * caller)
{
    //printf(" [FDA]lock %s \n", caller);
    pthread_mutex_lock(&filemgr_mtx);
}

void do_unlock_filemgr(pthread_mutex_t * mtx, const char * caller)
{
    //printf(" [FDA]unlock %s \n", caller);
    pthread_mutex_unlock(&filemgr_mtx);
}
#endif

// 220322_135952_021d4d4d_00000205.asc to 220322135952.asc
static char * bcd_part(char * fname)
{
    static char bcd[64] = {0};
    
    memset(bcd, 0, sizeof(bcd));
    memcpy(bcd, fname, 6);
    memcpy(bcd + 6, fname + 7, 6);
#if ENABLE_COMPRESS
    strcat(bcd, ".zip");
#else
    strcat(bcd, ".asc");
#endif

    return bcd;
}

__attribute__((unused)) static char* getTimeStr(unsigned int sec)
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

static unsigned int fda_mk_time(char * timestr)
{
    struct tm * timeinfo;
    time_t rawtime;
    char str[16];

    time ( &rawtime );
    timeinfo = localtime ( &rawtime );
    
    /* year */
    memset(str, 0, sizeof(str));
    memcpy(str, timestr, 2);
    timeinfo->tm_year = atoi(str) + 100;
    
    /* mon */
    memset(str, 0, sizeof(str));
    memcpy(str, timestr + 2, 2);
    timeinfo->tm_mon  = atoi(str) - 1;

    /* day */
    memset(str, 0, sizeof(str));
    memcpy(str, timestr + 4, 2);
    timeinfo->tm_mday = atoi(str);

    /* hour */
    memset(str, 0, sizeof(str));
    memcpy(str, timestr + 7, 2);
    timeinfo->tm_hour = atoi(str);

    /* minute */
    memset(str, 0, sizeof(str));
    memcpy(str, timestr + 9, 2);
    timeinfo->tm_min  = atoi(str);

    /* sec */
    memset(str, 0, sizeof(str));
    memcpy(str, timestr + 11, 2);
    timeinfo->tm_sec  = atoi(str);

    #if 0
    printf("%02d-%02d-%02d %02d:%02d:%02d\n", \
        (timeinfo->tm_year + 1900) % 100, timeinfo->tm_mon + 1, timeinfo->tm_mday, \
        timeinfo->tm_hour,         timeinfo->tm_min,     timeinfo->tm_sec);
    #endif
    
    return mktime(timeinfo);
}

static unsigned int fda_mk_time0(char * timestr)
{
    struct tm timeinfo;
    time_t rawtime;
    char str[16];

    time ( &rawtime );
    //timeinfo = localtime ( &rawtime );
    localtime_r ( &rawtime , &timeinfo);
    
    /* year */
    memset(str, 0, sizeof(str));
    memcpy(str, timestr, 2);
    timeinfo.tm_year = atoi(str) + 100;
    
    /* mon */
    memset(str, 0, sizeof(str));
    memcpy(str, timestr + 2, 2);
    timeinfo.tm_mon  = atoi(str) - 1;

    /* day */
    memset(str, 0, sizeof(str));
    memcpy(str, timestr + 4, 2);
    timeinfo.tm_mday = atoi(str);

    /* hour */
    memset(str, 0, sizeof(str));
    memcpy(str, timestr + 6, 2);
    timeinfo.tm_hour = atoi(str);

    /* minute */
    memset(str, 0, sizeof(str));
    memcpy(str, timestr + 8, 2);
    timeinfo.tm_min  = atoi(str);

    /* sec */
    memset(str, 0, sizeof(str));
    memcpy(str, timestr + 10, 2);
    timeinfo.tm_sec  = atoi(str);
    
    return mktime(&timeinfo);
}

static unsigned int fda_mk_duration(char * timestr)
{
    char str[16];
    unsigned int duration;
    
    memset(str, 0, sizeof(str));
    memcpy(str, timestr + 14 + 9, 8);

    duration = 0;
    sscanf(str, "%x", &duration);
    
    return duration;
}

static void delete_all_data(void)
{
    unsigned int ii = 0;

    log_o(LOG_FDA, "[FDA] delete_all_data");

    system("rm -rf "FDA_DATA_PATH"*");
    system("rm -rf "FDA_PROGRESS_PATH"*");

    memset(readBuf, 0, sizeof(readBuf));

    TAILQ_INIT(&freequeue);
    TAILQ_INIT(&dataqueue);

    for(; ii < MAX_FILEITEM_NUM; ii++)
    {
        TAILQ_INSERT_TAIL(&freequeue, &itemspaces[ii], item);
    }
}

static FDA_RET check_freespace(unsigned int reqSize)
{
    struct FILE_ITEM * pItem = 0;
    unsigned int used = 0;
    unsigned int maxSize = MAX_DATA_DIR_SIZE;
    
    TAILQ_FOREACH(pItem, &dataqueue, item)
    {
        used += pItem->size;
    }

    if(used > MAX_DATA_DIR_SIZE)
    {
        log_o(LOG_FDA, "[FDA] used space beyond MAX_DATA_DIR_SIZE");
        delete_all_data();
        used = 0;
    }
    
    log_o(LOG_FDA, "[FDA] req (0x%08x : %uK) used (0x%08x : %uM)", reqSize, reqSize/(1024), used, used/(1024*1024));
    
    if(used + reqSize >= maxSize)
    {
        return RET_FAILED;
    }
    
    return RET_SUCCESS;
}

static FDA_RET delete_for_space(unsigned int rmSize)
{
    struct FILE_ITEM * pItem = 0;
    unsigned int removed = 0;
    char filepath[128];

    while((pItem = TAILQ_FIRST(&dataqueue)))
    {
        memset(filepath, 0, sizeof(filepath));
        sprintf(filepath, "%s%s", FDA_DATA_PATH, pItem->filename);
        unlink(filepath);
        removed += pItem->size;
        log_e(LOG_FDA, "[FDA] (%s) removed", filepath);
        
		TAILQ_REMOVE(&dataqueue, pItem, item);
        TAILQ_INSERT_TAIL(&freequeue, pItem, item);

        if(removed >= rmSize)
        {
            log_o(LOG_FDA, "[FDA] removal of rmSize (%u) done.", rmSize);
            return RET_SUCCESS;
        }
	}

    log_e(LOG_FDA, "[FDA] removal of rmSize (%u) failed.", rmSize);
    return RET_FAILED;
}

static unsigned int get_timesec(void)
{
    time_t rawtime;
    time(&rawtime);
    return rawtime;
}

static int find_identical(struct FILE_ITEM * pNewItem)
{
    struct FILE_ITEM * pItem = 0;
            
    TAILQ_FOREACH(pItem, &dataqueue, item)
    {
        if(strcmp(pNewItem->filename, pItem->filename) == 0)
        {
            pItem->valid = 1;
            if(!pItem->duration)
            {
                log_o(LOG_FDA, "[FDA] force %s(old item) to 10 mins", pItem->filename);
                pItem->duration  = 10 * 60;
            }
            return RET_SUCCESS;
        }
    }

    return RET_FAILED;
}

static unsigned int getQueueCnt(QUEUE_HEADER * queue)
{
    struct FILE_ITEM * pItem = 0;
    unsigned int cnt = 0;
    
    TAILQ_FOREACH(pItem, queue, item)
    {
        cnt++;
    }

    return cnt;
}

static void save_progress(void)
{
    struct FILE_ITEM * pItem = 0;
    unsigned int saved = 0;
    char path[256] = {0};
    int fd;
    
    sprintf(path, "%s", FDA_PROGRESS_PATH"progress.dat");
    if ((fd = open(path, O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FDA, "[FDA] truncate %s fail (%s)", path, strerror(errno));
        return;
    }
    
    lock_filemgr(&filemgr_mtx);
    
    pItem = TAILQ_FIRST(&dataqueue);
    while(pItem)
    {
        //TAILQ_REMOVE(&dataqueue, pItem, item);

        if(write(fd, (char *)pItem, sizeof(struct FILE_ITEM)) != sizeof(struct FILE_ITEM))
        {
            log_e(LOG_FDA, "[FDA] write item into %s fail", path);
            unlock_filemgr(&filemgr_mtx);
            close(fd);
            return;
        }
        
        saved++;
        //TAILQ_INSERT_TAIL(&freequeue, pItem, item);
        pItem = TAILQ_NEXT(pItem, item);
    }

    unlock_filemgr(&filemgr_mtx);

    close(fd);
    log_o(LOG_FDA, "[FDA] (%u) items saved successfully into (%s)", saved, path);
}

static void load_progress(void)
{
    struct FILE_ITEM * pItem = 0;
    unsigned int removed = 0;
    unsigned int loaded = 0, filesize;
    char path[256] = {0};
    int fd;

    pItem = TAILQ_FIRST(&dataqueue);
    while(pItem)
    {
		TAILQ_REMOVE(&dataqueue, pItem, item);
		removed++;
		
        TAILQ_INSERT_TAIL(&freequeue, pItem, item);
        //pItem = TAILQ_NEXT(pItem, item);
        pItem = TAILQ_FIRST(&dataqueue);
	}
	log_o(LOG_FDA, "[FDA] (%u) items removed from dataq", removed);
	
    sprintf(path, "%s", FDA_PROGRESS_PATH"progress.dat");    
    filesize = getfilesize(path);
    
    if(filesize && (filesize % sizeof(struct FILE_ITEM) == 0))
    {
        loaded = filesize / sizeof(struct FILE_ITEM);
        if ((fd = open(path, O_RDWR, S_IRUSR | S_IWUSR)) < 0)
        {
            log_e(LOG_FDA, "[FDA] truncate %s fail (%s)", path, strerror(errno));
            return;
        }
        
        while(filesize)
        {
            pItem = TAILQ_FIRST(&freequeue);
            if(pItem == 0)
            {
                log_e(LOG_FDA, "[FDA] freeq depleted");
                // delete all files
                delete_all_data();
                close(fd);
                return;
            }
            TAILQ_REMOVE(&freequeue, pItem, item);

            memset((char *)pItem, 0, sizeof(struct FILE_ITEM));
            if(read(fd, (char *)pItem, sizeof(struct FILE_ITEM)) != sizeof(struct FILE_ITEM))
            {
                log_e(LOG_FDA, "[FDA] read %s fail", path);
                TAILQ_INSERT_TAIL(&freequeue, pItem, item);
                close(fd);
                return;
            }

            switch(pItem->transdone)
            {
                case 0:
                case 1:
                case 3:
                {
                    //log_o(LOG_FDA, " (%s) loaded (%d)", pItem->filename, pItem->transdone);
                }
                break;
                case 2:
                {
                    log_o(LOG_FDA, "[FDA] (%s) loaded (%d->1)", pItem->filename, pItem->transdone);
                    pItem->transdone = 1;
                }
                break;
                default:
                {
                    log_e(LOG_FDA, "[FDA] (%s) loaded (unknown)", pItem->filename);
                    pItem->valid = 0;
                }
                break;
            }

            if(pItem->size >= MAX_ONE_FILE_SIZE)
            {
                char filepath[128];

                log_e(LOG_FDA, "[FDA] (%s) not loaded (large in size)", pItem->filename);
                memset(filepath, 0, sizeof(filepath));
                sprintf(filepath, "%s%s", FDA_DATA_PATH, pItem->filename);
                unlink(filepath);
                log_e(LOG_FDA, "[FDA] (%s) was forced to be removed", filepath);

                TAILQ_INSERT_TAIL(&freequeue, pItem, item);
            }
            else
            {
                TAILQ_INSERT_TAIL(&dataqueue, pItem, item);
            }
            
            filesize -= sizeof(struct FILE_ITEM);
    	}
    	close(fd);
    }

    log_o(LOG_FDA, "[FDA] (%u) items loaded successfully from (%s)", loaded, path);
}

void fda_filemgr_init(void)
{
    unsigned int ii = 0;
    memset(readBuf, 0, sizeof(readBuf));

    TAILQ_INIT(&freequeue);
    TAILQ_INIT(&dataqueue);

    for(; ii < MAX_FILEITEM_NUM; ii++)
    {
        TAILQ_INSERT_TAIL(&freequeue, &itemspaces[ii], item);
    }    
}

FDA_RET fda_filemgr_scan(void)
{
    char filepath[128];
    char tmpname[64];
    unsigned int ii, jj, len, delcnt;
    FILE * file;  
    struct FILE_ITEM * pItem = 0;
    unsigned int workingCnt = 0;
    
    if(!fda_main_ready())
        return RET_FAILED;
    
    lock_filemgr(&filemgr_mtx);
    
    TAILQ_FOREACH(pItem, &dataqueue, item)
    {
        if(pItem->valid && pItem->needtrans)
        {
            if(pItem->transdone == 0 || pItem->transdone == 1)
            {
                workingCnt++;
            }
        }
    }

    if(workingCnt > 0)
    {
        log_o(LOG_FDA, "[FDA] skip scan when uploading (%u)", workingCnt);
        unlock_filemgr(&filemgr_mtx);
        return RET_SUCCESS;
    }
    
    load_progress();
    
    file = popen("ls -l "FDA_DATA_PATH" | awk '{print $9 }'", "r");
    if (!file)
    {
        log_e(LOG_FDA, "[FDA] list data file failed , error:%s", strerror(errno));
        unlock_filemgr(&filemgr_mtx);
        return RET_FAILED;
    }
    
    memset(readBuf, 0, sizeof(readBuf));
    len = fread(readBuf, sizeof(char), sizeof(readBuf), file);
    pclose(file);

    if(len > 30)
    {
        if(!TAILQ_EMPTY(&dataqueue))
        {
            struct FILE_ITEM * pItem = 0;
            
            TAILQ_FOREACH(pItem, &dataqueue, item)
            {
                pItem->valid = 0;
            }
        }
        
        filesCnt = 0; oldcnt = 0; newcnt = 0;
        memset(tmpname, 0, sizeof(tmpname));

        for(ii = 0, jj = 0; ii < len ; ii++)
        {
            tmpname[jj++] = readBuf[ii];
            if(jj >= 64)
            {
                log_e(LOG_FDA, "[FDA] filename too long");
                // delete all files
                delete_all_data();
                unlock_filemgr(&filemgr_mtx);
                return RET_FAILED;
            }

            if(readBuf[ii] == '\n')
            {
                if(jj > 1)
                {
                    struct FILE_ITEM * pItem;
                    
                    if(filesCnt >= MAX_FILEITEM_NUM)
                    {
                        log_e(LOG_FDA, "[FDA] delete all due to (%u) too many files", filesCnt);
                        // delete all files to avoid an endless sending situation
                        delete_all_data();
                        unlock_filemgr(&filemgr_mtx);
                        return RET_FAILED;
                    }

                    pItem = TAILQ_FIRST(&freequeue);
                    if(!pItem)
                    {
                        log_e(LOG_FDA, "[FDA] src queue depleted");
                        // delete all files to avoid an endless sending situation
                        delete_all_data();
                        unlock_filemgr(&filemgr_mtx);
                        return RET_FAILED;
                    }

                    memset(filepath, 0, sizeof(filepath));
                    memset(pItem->filename, 0, sizeof(pItem->filename));
                    strncpy(pItem->filename, tmpname, jj - 1);
                    if(strlen(pItem->filename) <= 16)
                    {
                        pItem->time = fda_mk_time0(pItem->filename);
                        //pItem->duration  = 10 * 60;
                    }
                    else
                    {
                        pItem->time = fda_mk_time(pItem->filename);
                        pItem->duration  = fda_mk_duration(pItem->filename);
                    }
                    sprintf(filepath, "%s/%s", FDA_DATA_PATH, pItem->filename);
                    pItem->size = getfilesize(filepath);
                    pItem->valid = 0;
                    pItem->needtrans = 0;
                    pItem->transdone = 0;

                    if(find_identical(pItem) == RET_SUCCESS)
                    {
                        oldcnt++;
                    }
                    else
                    {
                        if(!pItem->duration)
                        {
                            log_o(LOG_FDA, "[FDA] force %s(new item) to 10 mins", pItem->filename);
                            pItem->duration  = 10 * 60;
                        }
                        
                        TAILQ_REMOVE(&freequeue, pItem, item);
                        TAILQ_INSERT_TAIL(&dataqueue, pItem, item);
                        pItem->valid = 2; /* newly added */
                        newcnt++;
                    }

                    if(!pItem->size)
                    {
                        pItem->valid = 0;
                    }

                    filesCnt++;
                }
                
                jj = 0;
                memset(tmpname, 0, sizeof(tmpname));
            } 
        }

        /* delete */
        delcnt = 0;
        log_o(LOG_FDA, "[FDA] freeq cnt(%u), dataq cnt(%u), oldcnt (%u), newcnt (%u), delcnt(%u)", \
              getQueueCnt((QUEUE_HEADER *)&freequeue), getQueueCnt((QUEUE_HEADER *)&dataqueue), \
              oldcnt, newcnt, delcnt);

        /* remove invalid files */
        {
            struct FILE_ITEM * pItem = 0;
            struct FILE_ITEM * pNext;
            pItem = TAILQ_FIRST(&dataqueue);
            while(pItem)
            {
                pNext = TAILQ_NEXT(pItem, item);
                
                if(!pItem->valid)
                {
                    memset(filepath, 0, sizeof(filepath));
                    sprintf(filepath, "%s%s", FDA_DATA_PATH, pItem->filename);
                    unlink(filepath);

                    if(!pItem->size)
                    {
                        log_o(LOG_FDA, "[FDA] (%s) removed (due to zero size)", filepath);
                    }
                    else
                    {
                        log_o(LOG_FDA, "[FDA] (%s) removed (due to invalid)", filepath);
                    }
                    
            		TAILQ_REMOVE(&dataqueue, pItem, item);
                    TAILQ_INSERT_TAIL(&freequeue, pItem, item);

                    delcnt++;
                }

                pItem = pNext;
        	}
    	}

        log_o(LOG_FDA, "[FDA] freeq cnt(%u), dataq cnt(%u), oldcnt (%u), newcnt (%u), delcnt(%u)", \
              getQueueCnt((QUEUE_HEADER *)&freequeue), getQueueCnt((QUEUE_HEADER *)&dataqueue), \
              oldcnt, newcnt, delcnt);
        
        unlock_filemgr(&filemgr_mtx);
        return RET_SUCCESS;
    }

    unlock_filemgr(&filemgr_mtx);
    return RET_SUCCESS;
}

void fda_periodic_check(void)
{
    //static unsigned int lastSec, thisSec;
    static unsigned int needScan;
    
    if(!g_fileMgrCtl)
    {
        if(filemgr_checked){
            log_o(LOG_FDA, "[FDA][fdapwr] filemgr stopped");
        }

        if(needScan){
            if(fda_filemgr_scan() == RET_SUCCESS){
                save_progress();
            }
            needScan = 0;
        }
        
        filemgr_checked = 0;
        return;
    }
    
    if(!filemgr_checked)
    {
        if(fda_filemgr_scan() == RET_SUCCESS)
        {
            //lastSec = get_timesec();
            filemgr_checked = 1;
            save_progress();
        }

        needScan = 1;
        return;
    }

#if 0
    /* scan every one hour */
    thisSec = get_timesec();
    //if(thisSec >= lastSec + 3600)
    if(thisSec >= lastSec + 120)
    {
        if(fda_filemgr_scan() == RET_SUCCESS)
        {
            save_progress();
        }
        lastSec = get_timesec();
    }
#endif
}

FDA_RET fda_filemgr_request(unsigned int reqSize)
{
    FDA_RET ret = RET_FAILED;

    lock_filemgr(&filemgr_mtx);
    if(filemgr_checked)
    {
        if(check_freespace(reqSize) == RET_SUCCESS)
        {
            ret = RET_SUCCESS;
        }
    }
    unlock_filemgr(&filemgr_mtx);
    
    return ret;
}

FDA_RET fda_filemgr_remove(unsigned int rmSize)
{
    FDA_RET ret = RET_FAILED;
    //struct FILE_ITEM * pItem = 0;
    //unsigned int workingCnt = 0;
    
    lock_filemgr(&filemgr_mtx);

#if 0
    TAILQ_FOREACH(pItem, &dataqueue, item)
    {
        if(pItem->valid && pItem->needtrans)
        {
            /* if there are still files remain unsent to HTTP server or sent but haven't been report to TSP server, then doing file deletion is prohibited */
            if((pItem->transdone == 0) || (pItem->transdone == 1))
            {
                workingCnt++;
            }
        }
    }

    if(workingCnt > 0)
    {
        log_o(LOG_FDA, "[FDA] skip remove when uploading (%u)", workingCnt);
        unlock_filemgr(&filemgr_mtx);
        return ret;
    }
#endif

    if(filemgr_checked)
    {
        if(delete_for_space(rmSize) == RET_SUCCESS)
        {
            ret = RET_SUCCESS;
        }
    }
    unlock_filemgr(&filemgr_mtx);
    return ret;
}

FDA_RET fda_filemgr_add(char * filename)
{
    char filepath[128];
    char filepath0[128];
    struct FILE_ITEM * pItem;
    unsigned int thisold = 0, thisnew = 0;
    
    lock_filemgr(&filemgr_mtx);
    if(filemgr_checked)
    {
        pItem = TAILQ_FIRST(&freequeue);
        if(!pItem)
        {
            log_e(LOG_FDA, "[FDA] src queue depleted");
            // delete all files to avoid an endless sending situation
            delete_all_data();
            unlock_filemgr(&filemgr_mtx);
            return RET_FAILED;
        }
                        
        memset(filepath, 0, sizeof(filepath));
        memset(filepath0, 0, sizeof(filepath0));
        memset(pItem->filename, 0, sizeof(pItem->filename));
        strncpy(pItem->filename, filename, sizeof(pItem->filename) - 1);
        pItem->time = fda_mk_time(pItem->filename);
        pItem->duration  = fda_mk_duration(pItem->filename);
        sprintf(filepath, "%s/%s", FDA_DATA_PATH, pItem->filename);
        sprintf(filepath0, "%s/%s", FDA_DATA_PATH, bcd_part(pItem->filename));
        pItem->size = getfilesize(filepath);
        pItem->valid = 0;
        pItem->needtrans = 0;
        pItem->transdone = 0;

        //  RENAME FILE to BCD[6].asc
        rename(filepath, filepath0);
        memset(pItem->filename, 0, sizeof(pItem->filename));
        strncpy(pItem->filename, bcd_part(filename), sizeof(pItem->filename) - 1);
        
        if(find_identical(pItem) == RET_SUCCESS)
        {
            thisold++;
        }
        else
        {
            TAILQ_REMOVE(&freequeue, pItem, item);
            TAILQ_INSERT_TAIL(&dataqueue, pItem, item);
            pItem->valid = 2; /* newly added */
            thisnew++;
        }

        log_o(LOG_FDA, "[FDA] freeq cnt(%u), dataq cnt(%u), thisold(%u), thisnew (%u), file (%s) added", \
                  getQueueCnt((QUEUE_HEADER *)&freequeue), getQueueCnt((QUEUE_HEADER *)&dataqueue), \
                  thisold, thisnew, filename);
    }
    unlock_filemgr(&filemgr_mtx);

    fda_filemgr_dumpfiles();

    save_progress();
    
    return RET_SUCCESS;
}

FDA_RET fda_filemgr_setmask(unsigned int starttime, unsigned int endtime)
{
    struct FILE_ITEM * pItem = 0;
    unsigned int maskedCnt = 0;
    unsigned int pendingCnt = 0;
    
    log_o(LOG_FDA, "[FDA] start time:(%s)", getTimeStr(starttime));
    log_o(LOG_FDA, "[FDA] end   time:(%s)", getTimeStr(endtime));
    
    lock_filemgr(&filemgr_mtx);
    TAILQ_FOREACH(pItem, &dataqueue, item)
    {
        unsigned int fileStart = pItem->time;
        unsigned int fileStop  = pItem->time + pItem->duration;

        //log_o(LOG_FDA, "start(%u) stop(%u) start time(%s) file %s", fileStart, fileStop, getTimeStr(fileStart), pItem->filename);
        if( !(((starttime < fileStart) && (endtime < fileStart)) || \
            ((starttime > fileStop) && (endtime > fileStop))) )
        {
            pItem->needtrans = 1;
            pItem->transdone = 0;
            log_o(LOG_FDA, "[FDA] %s need upload", pItem->filename);
        }
    }

    TAILQ_FOREACH(pItem, &dataqueue, item)
    {
        if(pItem->valid && pItem->needtrans)
        {
            maskedCnt++;
            if(!pItem->transdone)
            {
                pendingCnt++;
            }
        }
    }
    unlock_filemgr(&filemgr_mtx);
    
    log_o(LOG_FDA,"[FDA] fileCnt(%u) pendingCnt(%u)", maskedCnt, pendingCnt);
    
    return RET_SUCCESS;
}

FDA_RET fda_filemgr_cancel(void)
{
    struct FILE_ITEM * pItem = 0;

    lock_filemgr(&filemgr_mtx);
    TAILQ_FOREACH(pItem, &dataqueue, item)
    {
        pItem->needtrans = 0;
        pItem->transdone = 0;
    }
    unlock_filemgr(&filemgr_mtx);
    
    return RET_SUCCESS;
}

void fda_filemgr_dumpfiles(void)
{
#if 0
    struct FILE_ITEM * pItem = 0;
    unsigned int idx = 0;
    
    lock_filemgr(&filemgr_mtx);
    TAILQ_FOREACH(pItem, &dataqueue, item)
    {
        printf("[FDA] (%03u)%s, v%u, needtrans %u, transdone %u, %s\n", idx++, pItem->filename, pItem->valid, pItem->needtrans, pItem->transdone, pItem->uploadedUri);
    }
    unlock_filemgr(&filemgr_mtx);
#endif
}

unsigned int fda_filemgr_getCnt(void * iter)
{
    struct FILE_ITEM * pItem = 0;
    unsigned int cnt = 0;
    
    lock_filemgr(&filemgr_mtx);
    TAILQ_FOREACH(pItem, &dataqueue, item)
    {
        if(pItem->valid && pItem->needtrans)
        {
            cnt++;
        }
    }
    unlock_filemgr(&filemgr_mtx);

    return cnt;
}

unsigned int fda_filemgr_getPendingCnt(void)
{
    struct FILE_ITEM * pItem = 0;
    unsigned int undoneCnt = 0;
    
    lock_filemgr(&filemgr_mtx);
    TAILQ_FOREACH(pItem, &dataqueue, item)
    {
        if(pItem->valid && pItem->needtrans)
        {
            if(!pItem->transdone)
            {
                undoneCnt++;
            }
        }
    }
    unlock_filemgr(&filemgr_mtx);

    return undoneCnt;
}

unsigned int fda_filemgr_getUnSyncNum(void)
{
    struct FILE_ITEM * pItem = 0;
    unsigned int unSyncNum = 0;
    
    lock_filemgr(&filemgr_mtx);
    TAILQ_FOREACH(pItem, &dataqueue, item)
    {
        if(pItem->valid && pItem->needtrans)
        {
            if(pItem->transdone == 1) /* was sent to HTTP server, yet to report to TSP server */
            {
                unSyncNum++;
            }
        }
    }
    unlock_filemgr(&filemgr_mtx);

    return unSyncNum;
}


void * fda_filemgr_getIter(void)
{
    lock_filemgr(&filemgr_mtx);
    itercnt = 0;
    unlock_filemgr(&filemgr_mtx);
    
    return (void *)&itercnt;
}

FDA_RET fda_filemgr_getnext(void * pIter, char * name, int len, unsigned int * fileSize, char * pTransDone)
{
    struct FILE_ITEM * pItem = 0;
    struct FILE_ITEM * pSelect = 0;
    unsigned int cnt = 0;
    unsigned int iter_cnt = *(unsigned int *)pIter;

    log_o(LOG_FDA, "[FDA] iter_cnt %u\n", iter_cnt);
    lock_filemgr(&filemgr_mtx);
    TAILQ_FOREACH(pItem, &dataqueue, item)
    {
        if(pItem->valid)
        {
            if(pItem->needtrans == 1)
            {
                cnt++;
                if(cnt > iter_cnt)
                {
                    *(unsigned int *)pIter = cnt;
                    pSelect = pItem;
                    break;
                }
            }
        }
    }
    unlock_filemgr(&filemgr_mtx);

    if(pSelect == 0)
    {
        return RET_NULL;
    }
    else
    {
        if(name && strlen(pItem->filename) < len)
        {
            strcpy(name, pItem->filename);
        }

        if(fileSize)
        {
            *fileSize = pItem->size;
        }

        if(pTransDone)
        {
            *pTransDone = pItem->transdone;
        }
        
        return RET_SUCCESS;
    }
}

FDA_RET fda_filemgr_confirm(void * pIter)
{
    struct FILE_ITEM * pItem = 0;
    unsigned int cnt = 0;
    unsigned int iter_cnt = *(unsigned int *)pIter;
    
    lock_filemgr(&filemgr_mtx);
    TAILQ_FOREACH(pItem, &dataqueue, item)
    {
        if(pItem->valid)
        {
            if(pItem->needtrans == 1)
            {
                cnt++;
                if(cnt == iter_cnt)
                {
                    pItem->transdone = 1;
                    break;
                }
            }
        }
    }
    unlock_filemgr(&filemgr_mtx);
    
    return RET_SUCCESS;
}

FDA_RET fda_filemgr_confirmSync(void)
{
    struct FILE_ITEM * pItem = 0;
    unsigned int cnt = 0;
    
    lock_filemgr(&filemgr_mtx);
    TAILQ_FOREACH(pItem, &dataqueue, item)
    {
        if(pItem->valid)
        {
            if(pItem->needtrans == 1)
            {
                if(pItem->transdone == 2)
                {
                    pItem->transdone = 3;
                    cnt++;
                }
            }
        }
    }
    unlock_filemgr(&filemgr_mtx);

    log_o(LOG_FDA, "[FDA] confirmed (%u) files", cnt);
    fda_filemgr_dumpfiles();
    
    return RET_SUCCESS;
}

FDA_RET fda_filemgr_seturi(void * pIter, char * uri)
{
    struct FILE_ITEM * pItem = 0;
    unsigned int cnt = 0;
    unsigned int iter_cnt = *(unsigned int *)pIter;
    
    lock_filemgr(&filemgr_mtx);
    TAILQ_FOREACH(pItem, &dataqueue, item)
    {
        if(pItem->valid)
        {
            if(pItem->needtrans == 1)
            {
                cnt++;
                if(cnt == iter_cnt)
                {
                    memset(pItem->uploadedUri, 0, sizeof(pItem->uploadedUri));
                    strcpy(pItem->uploadedUri, uri);
                    break;
                }
            }
        }
    }
    unlock_filemgr(&filemgr_mtx);
    
    return RET_SUCCESS;
}

FDA_RET fda_filemgr_getReport(char * buf, int * size, int * pFileCnt)
{
    struct FILE_ITEM * pItem = 0;
    unsigned int cnt = 0, ii;
    unsigned int offset = 0;
    
    lock_filemgr(&filemgr_mtx);
    TAILQ_FOREACH(pItem, &dataqueue, item)
    {
        if(pItem->valid && pItem->needtrans)
        {
            if(pItem->transdone == 1)
            {
                if(!strstr(pItem->uploadedUri, "upload fail"))
                {
                    cnt++;
                    
                    buf[offset] = strlen(pItem->filename); offset++;
                    for(ii = 0; ii < strlen(pItem->filename); ii++)
                    {
                        *(buf + offset + ii) = pItem->filename[ii];
                    }
                    offset += ii;
                    
                    buf[offset] = strlen(pItem->uploadedUri); offset++;
                    for(ii = 0; ii < strlen(pItem->uploadedUri); ii++)
                    {
                        *(buf + offset + ii) = pItem->uploadedUri[ii];
                    }
                    offset += ii;

                    pItem->transdone = 2;

                    log_o(LOG_FDA,"[FDA] loop offset(%u)", offset);
                    if(offset + 128 > *size)
                    {
                        break;
                    }
                }
                else
                {
                    pItem->transdone = 2;
                }
            }
        }
    }

    if(size)
    {
        log_o(LOG_FDA,"[FDA] offset(%u)", offset);
        *size = offset;
    }
    
    if(pFileCnt)
    {
        *pFileCnt = cnt;
    }
    unlock_filemgr(&filemgr_mtx);
    
    return RET_SUCCESS;
}

int fda_filemgr_getReady(void)
{
    return filemgr_checked;
}

void fda_filemgr_wakeup(void)
{
    log_o(LOG_FDA, "[FDA][fdapwr] fda filemgr wakeup");
    g_fileMgrCtl = 1;
}

void fda_filemgr_sleep(void)
{
    log_o(LOG_FDA, "[FDA][fdapwr] fda filemgr sleep");
    g_fileMgrCtl = 0;
    filemgr_checked = 0;
    save_progress();
}

void fda_filemgr_saveprog(void)
{
    save_progress();
}

