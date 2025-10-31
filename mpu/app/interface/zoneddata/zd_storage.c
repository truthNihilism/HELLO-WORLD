#include "zd.h"
#include "cfg_api.h"
#include "diag.h"
#include "file.h"
#include "dir.h"

#define MAX_FILEBLOB_NUM (2000)
#define MAX_DAYS_ON_STORAGE (15)
#define MAX_EVTFILE_NUM  (64)

extern void zd_reset_lastfile(void);
//extern int cfg_save_para(void);

static char namebuf[MAX_FILEBLOB_NUM * 32];
static FILE_BLOB fbs[MAX_FILEBLOB_NUM];
static FILE_BLOB fbsout[MAX_FILEBLOB_NUM];
static unsigned int fbsUsed;
static unsigned int bSynced;
static unsigned int days[MAX_DAYS_ON_STORAGE];
static unsigned int daysCnt;

static unsigned int forced;
static unsigned int curDay;
static unsigned int curCnt;

static FB_ITERATOR  curIter;
static unsigned int curIterCnt;
static unsigned int curIterIdx;
static pthread_mutex_t zd_mutex = PTHREAD_MUTEX_INITIALIZER;

static char evtfilebuf[MAX_EVTFILE_NUM * 64];
static char curEvtFileName[64];

static char paraChanged = 0;

static void add_day(unsigned int day)
{
    unsigned int ii;

    for(ii = 0; ii < 5; ii++)
    {
        if(days[ii] && (days[ii] != day))
        {
            continue;
        }
        else if(days[ii] && (days[ii] == day))
        {
            break;
        }
        else
        {
            days[daysCnt++] = day;
            break;
        }
    }
}

static void bubble_sort_fileblobs(FILE_BLOB fblobs[], unsigned int fcnt)
{
    int i, j;
    FILE_BLOB temp;

    if(fcnt > 1)
    {
        for (i = 0; i < fcnt - 1; i++){
            for (j = 0; j < fcnt - 1 - i; j++){
                if ((fblobs[j].time > fblobs[j+1].time) || ((fblobs[j].time == fblobs[j+1].time) && (fblobs[j].cnt > fblobs[j+1].cnt))){
                    memset(&temp, 0, sizeof(temp));
                    //temp = arr[j];
                    memcpy(&temp, &fblobs[j], sizeof(temp));
                    //arr[j] = arr[j + 1];
                    memcpy(&fblobs[j], &fblobs[j+1], sizeof(temp));
                    //arr[j + 1] = temp;
                    memcpy(&fblobs[j+1], &temp, sizeof(temp));
                }
            }
        }
    }

#if 0
    for(ii = 0; ii < fcnt; ii++)
    {
        printf(" [bubble_sort_fileblobs] %03u time:%u, cnt:%u, day:%u, name:(%s)\n", (unsigned int)ii, fbs[ii].time, fbs[ii].cnt, fbs[ii].day, fbs[ii].filename);
    }
#endif
    
    daysCnt = 0;
    memset(&days[0], 0, sizeof(unsigned int) * MAX_DAYS_ON_STORAGE);
    // get current day, current count, and days cnt of all files
    for (i = 0; i < fcnt; i++){
        if(daysCnt >= MAX_DAYS_ON_STORAGE)
            break;
            
        add_day(fblobs[i].day);
    }

    curCnt = 1;
    if(daysCnt)
    {
        curDay = days[daysCnt - 1];
        curCnt = fbs[fcnt - 1].cnt;
        curCnt++; /* if there is at least one file, count should be added by 1 */
    }
    printf(" [bubble_sort_fileblobs] daysCnt %u, curDay %u, curCnt %u\n", daysCnt, curDay, curCnt);

    return;
}

#define ZD_STATISTIC_PATH "/mnt/sdcard/zd/statistic/"
static void delete_all_files(void)
{
    system("rm -rf "ZD_STATISTIC_PATH);
    system("rm -rf "ZD_EVENT_PATH"*");
    
    fbsUsed = 0;
    memset(fbs, 0, sizeof(fbs));

    curDay = 0;
    curCnt = 1;
    daysCnt = 0;
}

void zd_sync_para(void)
{
    if(paraChanged){
        //cfg_save_para();
        paraChanged = 0;
    }
}

CHECK_RET zd_save_para(void * val, ZD_PARA para)
{
    unsigned int cfglen = 8;

    paraChanged = 1;
    
    switch(para)
    {
        case ZD_PARA_STARTMIL:
        {
            cfg_set_para(CFG_ITEM_ZD_STARTMIL, (unsigned char *)val, cfglen);
        }
        break;

        case ZD_PARA_ENDMIL:
        {
            cfg_set_para(CFG_ITEM_ZD_ENDMIL, (unsigned char *)val, cfglen);
        }
        break;
        
        case ZD_PARA_DISSUM:
        {
            cfg_set_para(CFG_ITEM_ZD_DISSUM, (unsigned char *)val, cfglen);
        }
        break;

        case ZD_PARA_DISCAP:
        {
            cfg_set_para(CFG_ITEM_ZD_DISCAP, (unsigned char *)val, cfglen);
        }
        break;

        case ZD_PARA_TRIPTIME:
        {
            cfg_set_para(CFG_ITEM_ZD_TRIPTIME, (unsigned char *)val, cfglen);
        }
        break;

        case ZD_PARA_IDLETIME:
        {
            cfg_set_para(CFG_ITEM_ZD_IDLETIME, (unsigned char *)val, cfglen);
        }
        break;

        case ZD_PARA_LASTDAY:
        {
            cfglen = 4;
            cfg_set_para(CFG_ITEM_ZD_LASTDAY, (unsigned char *)val, cfglen);
        }
        break;

        case ZD_PARA_LASTCHG_ENDTIME:
        {
            cfglen = 4;
            cfg_set_para(CFG_ITEM_ZD_LASTCHG_ENDTIME, (unsigned char *)val, cfglen);
        }
        break;

        case ZD_PARA_LASTCHG_ENDSOC:
        {
            cfg_set_para(CFG_ITEM_ZD_LASTCHG_ENDSOC, (unsigned char *)val, cfglen);
        }
        break;

        case ZD_PARA_LASTCHG_MILEAGE:
        {
            cfg_set_para(CFG_ITEM_ZD_LASTCHG_MILEAGE, (unsigned char *)val, cfglen);
        }
        break;

        case ZD_PARA_LASTCHG_LAT:
        {
            cfglen = 4;
            cfg_set_para(CFG_ITEM_ZD_LASTCHG_LAT, (unsigned char *)val, cfglen);
        }
        break;

        case ZD_PARA_LASTCHG_LON:
        {
            cfglen = 4;
            cfg_set_para(CFG_ITEM_ZD_LASTCHG_LON, (unsigned char *)val, cfglen);
        }
        break;

        case ZD_PARA_REPORT_MODE:
        {
            cfglen = 4;
            cfg_set_para(CFG_ITEM_ZD_REPORT_MODE, (unsigned char *)val, cfglen);
        }
        break;

        case ZD_PARA_REPORT_SETTIME:
        {
            cfglen = 4;
            cfg_set_para(CFG_ITEM_ZD_REPORT_SETTIME, (unsigned char *)val, cfglen);
        }
        break;

        case ZD_PARA_REPORT_LASTTIME:
        {
            cfglen = 4;
            cfg_set_para(CFG_ITEM_ZD_REPORT_LASTTIME, (unsigned char *)val, cfglen);
        }
        break;

        case ZD_PARA_CRITICAL_CNT:
        {
            cfglen = 4;
            cfg_set_para(CFG_ITEM_ZD_CRITICAL_CNT, (unsigned char *)val, cfglen);
        }
        break;
        
        default:
        break;
    }

    return RET_SUCC;
}

CHECK_RET zd_load_para(void * val, ZD_PARA para)
{
    unsigned int cfglen = 8;
    
    switch(para)
    {
        case ZD_PARA_STARTMIL:
        {
            memset(val, 0, cfglen);
            cfg_get_para(CFG_ITEM_ZD_STARTMIL, (void *)val, &cfglen);
        }
        break;

        case ZD_PARA_ENDMIL:
        {
            memset(val, 0, cfglen);
            cfg_get_para(CFG_ITEM_ZD_ENDMIL, (void *)val, &cfglen);
        }
        break;
    
        case ZD_PARA_DISSUM:
        {
            memset(val, 0, cfglen);
            cfg_get_para(CFG_ITEM_ZD_DISSUM, (void *)val, &cfglen);
        }
        break;

        case ZD_PARA_DISCAP:
        {
            memset(val, 0, cfglen);
            cfg_get_para(CFG_ITEM_ZD_DISCAP, (void *)val, &cfglen);
        }
        break;

        case ZD_PARA_TRIPTIME:
        {
            memset(val, 0, cfglen);
            cfg_get_para(CFG_ITEM_ZD_TRIPTIME, (void *)val, &cfglen);
        }
        break;

        case ZD_PARA_IDLETIME:
        {
            memset(val, 0, cfglen);
            cfg_get_para(CFG_ITEM_ZD_IDLETIME, (void *)val, &cfglen);
        }
        break;

        case ZD_PARA_LASTDAY:
        {
            cfglen = 4;
            memset(val, 0, cfglen);
            cfg_get_para(CFG_ITEM_ZD_LASTDAY, (void *)val, &cfglen);
        }
        break;

        case ZD_PARA_LASTCHG_ENDTIME:
        {
            cfglen = 4;
            memset(val, 0, cfglen);
            cfg_get_para(CFG_ITEM_ZD_LASTCHG_ENDTIME, (void *)val, &cfglen);
        }
        break;

        case ZD_PARA_LASTCHG_ENDSOC:
        {
            memset(val, 0, cfglen);
            cfg_get_para(CFG_ITEM_ZD_LASTCHG_ENDSOC, (void *)val, &cfglen);
        }
        break;

        case ZD_PARA_LASTCHG_MILEAGE:
        {
            memset(val, 0, cfglen);
            cfg_get_para(CFG_ITEM_ZD_LASTCHG_MILEAGE, (void *)val, &cfglen);
        }
        break;

        case ZD_PARA_LASTCHG_LAT:
        {
            cfglen = 4;
            memset(val, 0, cfglen);
            cfg_get_para(CFG_ITEM_ZD_LASTCHG_LAT, (void *)val, &cfglen);
        }
        break;

        case ZD_PARA_LASTCHG_LON:
        {
            cfglen = 4;
            memset(val, 0, cfglen);
            cfg_get_para(CFG_ITEM_ZD_LASTCHG_LON, (void *)val, &cfglen);
        }
        break;

        case ZD_PARA_REPORT_MODE:
        {
            cfglen = 4;
            memset(val, 0, cfglen);
            cfg_get_para(CFG_ITEM_ZD_REPORT_MODE, (void *)val, &cfglen);
        }
        break;

        case ZD_PARA_REPORT_SETTIME:
        {
            cfglen = 4;
            memset(val, 0, cfglen);
            cfg_get_para(CFG_ITEM_ZD_REPORT_SETTIME, (void *)val, &cfglen);
        }
        break;

        case ZD_PARA_REPORT_LASTTIME:
        {
            cfglen = 4;
            memset(val, 0, cfglen);
            cfg_get_para(CFG_ITEM_ZD_REPORT_LASTTIME, (void *)val, &cfglen);
        }
        break;

        case ZD_PARA_CRITICAL_CNT:
        {
            cfglen = 4;
            memset(val, 0, cfglen);
            cfg_get_para(CFG_ITEM_ZD_CRITICAL_CNT, (void *)val, &cfglen);
        }
        break;
        
        default:
        break;
    }

    return RET_SUCC;
}

CHECK_RET zd_check_emmc(void)
{
    if (DIAG_EMMC_OK != get_emmc_status())
    {
        return RET_FAILURE;
    }

    return RET_SUCC;
}

void zd_print_all_fbs(void)
{
    unsigned int ii;
    char eod[20] = {0};
    
    log_o(LOG_ZONEDDATA, "daysCnt %u", daysCnt);
    printf(" days  :");
    for(ii = 0; ii < MAX_DAYS_ON_STORAGE; ii++)
    {
        memset(eod, 0, sizeof(eod));
        strcpy(eod, zd_get_timestr(days[ii]));
        if(days[ii])
            printf(" (%u:%s)", days[ii], eod);
        else
            printf(" 0");
    }
    log_o(LOG_ZONEDDATA, "\n curDay: %u\n curCnt: %u\n", curDay, curCnt);

    for(ii = 0; ii < fbsUsed; ii++)
    {
        log_o(LOG_ZONEDDATA, " %03u time:%u, cnt:%u, day:%u, name:(%s)\n", ii, fbs[ii].time, fbs[ii].cnt, fbs[ii].day, fbs[ii].filename);
    }
}

void zd_del_all(void)
{
    pthread_mutex_lock(&zd_mutex);
    delete_all_files();
    pthread_mutex_unlock(&zd_mutex);
}

CHECK_RET zd_sync_reportfile(int force)
{
    char tmpname[64];
    unsigned int ii, jj, len;
    FILE * file;

    if(bSynced && !force)
    {
        return RET_SUCC;
    }
    
    pthread_mutex_lock(&zd_mutex);
    file = popen("ls -lt "ZD_STATISTIC_PATH" | awk '{print $9 }'", "r");
    if (!file)
    {
        log_e(LOG_ZONEDDATA, "list report file failed , error:%s", strerror(errno));
        pthread_mutex_unlock(&zd_mutex);
        return RET_FAILURE;
    }
    
    memset(namebuf, 0, sizeof(namebuf));
    len = fread(namebuf, sizeof(char), sizeof(namebuf), file);
    pclose(file);

    bSynced = 1;
    printf("\n");
    //log_o(LOG_ZONEDDATA, "namebuf(%s)", namebuf);

    /* make defaults in case len == 0 or there is no file on the storage */
    curDay = 0;
    curCnt = 1;
    daysCnt = 0;
    
    if(len > 30)
    {
        fbsUsed = 0;
        memset(fbs, 0, sizeof(fbs));
        memset(tmpname, 0, sizeof(tmpname));
        
        for(ii = 0, jj = 0; ii < len ; ii++)
        {
            tmpname[jj++] = namebuf[ii];
            if(jj >= 64)
            {
                log_e(LOG_ZONEDDATA, "filename too long");
                // delete all files
                delete_all_files();
                pthread_mutex_unlock(&zd_mutex);
                return RET_FAILURE;
            }
            
            if(namebuf[ii] == '\n')
            {
                if(jj > 1)
                {
                    if(fbsUsed >= MAX_FILEBLOB_NUM || strlen(tmpname) <= 26)
                    {
                        log_e(LOG_ZONEDDATA, "delete all due to too many (%u) files or short name (%s) ", fbsUsed, tmpname);
                        // delete all files to avoid an endless sending situation
                        delete_all_files();
                        pthread_mutex_unlock(&zd_mutex);
                        return RET_FAILURE;
                    }
                    
                    strncpy(fbs[fbsUsed].filename, tmpname, jj - 1);
                    fbs[fbsUsed].time = zd_mk_time(fbs[fbsUsed].filename);
                    fbs[fbsUsed].cnt  = zd_mk_cnt(fbs[fbsUsed].filename);
                    fbs[fbsUsed].day = zd_mk_day(fbs[fbsUsed].filename);
                    //log_o(LOG_ZONEDDATA, "(%s) %u", fbs[fbsUsed].filename, fbsUsed);

                    fbsUsed++;
                }
                
                jj = 0;
                memset(tmpname, 0, sizeof(tmpname));
            } 
        }

        if(fbsUsed)
        {
            // sort by time and cnt
            bubble_sort_fileblobs(fbs, fbsUsed);
            if(daysCnt > 14)
            {
                log_e(LOG_ZONEDDATA, "delete all files due to (%u) days file left on storage", daysCnt);
                // delete all files to avoid an endless sending situation
                delete_all_files();
            }
        }

        if(force == 2){
            forced = 2;
        }else if(force == 3){
            forced = 3;
        }else{
            // do nothing
        }
            
        log_o(LOG_ZONEDDATA, "report file synced (daysCnt %u curDay:%u curCnt:%u)", daysCnt, curDay, curCnt);
        pthread_mutex_unlock(&zd_mutex);

        zd_reset_lastfile();
        return RET_SUCC;
    }

    pthread_mutex_unlock(&zd_mutex);
    return RET_SUCC;
}

unsigned int zd_get_lastfile(char * name)
{
    if(bSynced == 0)
    {
        return 0;
    }

    if(fbsUsed)
    {
        strcpy(name, fbs[fbsUsed - 1].filename);
        return 1;
    }

    return 0;
}

unsigned int zd_get_curCnt(void)
{
    return curCnt;
}

unsigned int zd_get_curDay(void)
{
    return curDay;
}

static int is_filegrp_end(char * fname)
{
    char curFilePath[128];
    char testbuf[128];
    struct stat fileState;
    int fd, wlen;
    
    memset(curFilePath, 0, sizeof(curFilePath));
    strcat(curFilePath, ZD_STATISTIC_PATH);
    strcat(curFilePath, fname);

    if ((fd = open(curFilePath, O_RDWR, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_ZONEDDATA, " open %s fail", curFilePath);
        return 0;
    }

    memset(&fileState, 0, sizeof(fileState));
    if(fstat(fd, &fileState) < 0)
    {
        log_e(LOG_ZONEDDATA, " stat on %s fail", curFilePath);
        close(fd);
        return 0;
    }

    if(fileState.st_size > 127)
    {
        if(lseek(fd, fileState.st_size - 127, SEEK_SET) < 0)
        {
            log_e(LOG_ZONEDDATA, " lseek on %s fail", curFilePath);
            close(fd);
            return 0;
        }

        memset(testbuf, 0, sizeof(testbuf));
        wlen = read(fd, (void *)testbuf, 127);
        if(wlen < 0)
        {
            log_e(LOG_ZONEDDATA, " read fail on file %s", curFilePath);
            close(fd);
            return 0;
        }

        if(strstr(testbuf, "\"datas\""))
        {
            close(fd);
            return 1;
        }
    }
    
    close(fd);
    return 0;
}

FB_ITERATOR zd_get_iterator(void)
{
    unsigned int day;
    unsigned int ii, jj = 0;
    unsigned int seq = 0;
    int bBrk = 0;
    
    if(bSynced == 0)
    {
        return 0;
    }

    pthread_mutex_lock(&zd_mutex);
    
    if(daysCnt >= 1)
    {
        memset(fbsout, 0, sizeof(fbsout));

        curIter = 0;
        curIterCnt = 0;
        curIterIdx = 0;
            
        day = days[0];

        if(day)
        {
            for(ii = 0, jj = 0; ii < fbsUsed; ii++)
            {
                if(fbs[ii].day)
                {
                    if(seq == 0)
                    {
                        seq = fbs[ii].cnt;
                    }
    
                    if(seq == fbs[ii].cnt)
                    {
                        memcpy(&fbsout[jj], &fbs[ii], sizeof(FILE_BLOB));
                        seq++; jj++;
                        if(is_filegrp_end(fbs[ii].filename))
                        {
                            log_e(LOG_ZONEDDATA, " break at file %s (datas found)", fbsout[jj].filename);
                            bBrk = 1;
                            break;
                        }
                    }
                    else
                    {
                        log_e(LOG_ZONEDDATA, " break at file %s (discontinuity found)", fbsout[jj].filename);
                        bBrk = 1;
                        break;
                    }
                }
            }

            if(fbsUsed && (bBrk || ((ii == fbsUsed) && (forced == 2 || forced == 3))))
            {
                curIter = day;
                curIterCnt = jj;
                curIterIdx = 0;
            }
        }

        forced = 0;
        pthread_mutex_unlock(&zd_mutex);
        return curIter;
    }

    pthread_mutex_unlock(&zd_mutex);
    return 0;
}

FILE_BLOB * zd_get_next(FB_ITERATOR iter)
{
    FILE_BLOB * pfb;

    if(!(iter && iter == curIter))
    {
        return 0;
    }
    
    if(curIterIdx >= curIterCnt)
    {
        return 0;
    }

    pfb = &fbsout[curIterIdx]; curIterIdx++;    
    return pfb;
}

char * zd_get_next_fname(FB_ITERATOR iter)
{
    FILE_BLOB * pfb = zd_get_next(iter);

    if(pfb)
    {
        return pfb->filename;
    }
    else
    {
        return 0;
    }
}

unsigned int zd_get_cnt_of_iter(FB_ITERATOR iter)
{
    if(!(iter && iter == curIter))
    {
        return 0;
    }
    
    return curIterCnt;
}

void zd_sending_confirmed(FB_ITERATOR iter)
{
    unsigned int ii;
    char fName[128];
    
    pthread_mutex_lock(&zd_mutex);
    
    if(!(iter && iter == curIter))
    {
        pthread_mutex_unlock(&zd_mutex);
        return;
    }

    printf(" sending confirmed\n");
    for(ii = 0; ii < curIterCnt; ii++)
    {
        printf(" deleting file: %s \n", fbsout[ii].filename);

        memset(fName, 0, sizeof(fName));
        sprintf(fName, "%s%s", ZD_STATISTIC_PATH, fbsout[ii].filename);
        unlink(fName);
    }
    printf(" \n");
    
    /* delete all confirmed files */
    pthread_mutex_unlock(&zd_mutex);
}

void zd_set_working_evtfile(char * fname)
{
    pthread_mutex_lock(&zd_mutex);
    
    memset(curEvtFileName, 0, sizeof(curEvtFileName));
    if(strlen(fname) && strlen(fname) < sizeof(curEvtFileName))
    {
        strcpy(curEvtFileName, fname); 
    }
    pthread_mutex_unlock(&zd_mutex);
}

char * zd_get_next_evtfname(void)
{
    static char tmpname[64];
    unsigned int len;
    FILE * file;

    pthread_mutex_lock(&zd_mutex);

    file = popen("ls -lt "ZD_EVENT_PATH" | awk '{print $9 }'", "r");
    if (!file)
    {
        log_e(LOG_ZONEDDATA, "list report file failed , error:%s", strerror(errno));
        pthread_mutex_unlock(&zd_mutex);
        return 0;
    }

    memset(evtfilebuf, 0, sizeof(evtfilebuf));
    len = fread(evtfilebuf, sizeof(char), sizeof(evtfilebuf), file);
    pclose(file);

    if(len > 32)
    {
        char * pLastCg, * pPriorCg;
        
        pLastCg  = strrchr(evtfilebuf, '\n');
        if(pLastCg != NULL)
        {
            *pLastCg = 0;
        }
        pPriorCg = strrchr(evtfilebuf, '\n');

        if(pLastCg != NULL)
        {
            *pLastCg = '\n';
        }

        memset(tmpname, 0, sizeof(tmpname));
        if(pLastCg && pPriorCg)
        {
            if((pLastCg > pPriorCg + 1) && pLastCg - pPriorCg - 1 < sizeof(tmpname))
            {
                memcpy(tmpname, pPriorCg + 1, pLastCg - pPriorCg - 1);
            }
            printf(" evt file: (%s) \n", tmpname);

            if(strcmp(tmpname, curEvtFileName) == 0)
            {
                printf(" memset filename: (%s) \n", tmpname);
                memset(tmpname, 0, sizeof(tmpname));
            }
        }
        
        pthread_mutex_unlock(&zd_mutex);
        return tmpname;
    }
    
    pthread_mutex_unlock(&zd_mutex);
    return 0;
}

void zd_evtsend_confirmed(char * pname)
{
    char fName[128];
    pthread_mutex_lock(&zd_mutex);
    
    if(!pname)
    {
        pthread_mutex_unlock(&zd_mutex);
        return;
    }

    printf(" evt sending confirmed\n");

    memset(fName, 0, sizeof(fName));
    sprintf(fName, "%s%s", ZD_EVENT_PATH, pname);
    unlink(fName);
    printf(" deleting file: (%s) \n", fName);
    printf(" \n");
    
    /* delete all confirmed files */
    pthread_mutex_unlock(&zd_mutex);
}

