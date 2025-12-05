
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
#include "cfg_api.h"
#include "zd.h"
#include "cfg_api.h"

#define MAX_ZD_NUM (20)

unsigned int g_startsplit;
unsigned int g_readyCnt;

static VEHIWORK_STATE g_lastState = VEHICLE_IDLE;
static VEHIWORK_STATE g_curState  = VEHICLE_IDLE;

static int objnum = 0;
static ZONEDDATA* objs[MAX_ZD_NUM];

/* statistic file */
static char g_startFileStr[64];
static char g_startTimeStr[20];
static int  g_startDay;
static int  g_hold;
static int  g_fcnt;

static char curFilePath[128];
static int  curFd;
static int  endTimePos = 48;

/* event file */
static int  curEvtFd;
static int  g_evtfcnt;
static int  g_evtStartDay;
static char g_evtFileStr[20];
static char g_evtTimeStr[20];
static char g_evtFilePath[128];

static uint8_t onvalue;
static unsigned int readySig;
static unsigned int chgDemand;
static unsigned int chgState;
static unsigned int heatDemand;
static int current;

int g_zd_on = 1;

//extern int cfg_save_para(void);
extern bool file_exists(const char *path);
extern int dir_make_path(const char *path, mode_t mode, bool is_file);
extern bool dev_is_time_syn(void);
void zd_save_data(unsigned char * pData, unsigned int len);
void zd_save_evtdata(unsigned char * pData, unsigned int len);
void zd_append_data(unsigned char * pData, unsigned int len);
void zd_split_all(VEHIWORK_STATE curState);
VEHIWORK_STATE zd_get_nextState(void);

static char * get_local_time_str(int * pDay, char * fileName)
{
    static char ltBuf[32] = {0};
    static char retBuf[32] = {0};
    time_t rawtime;
    struct tm  timeinfo;

    time (&rawtime);
    //timeinfo = localtime (&rawtime);
    localtime_r(&rawtime ,&timeinfo );

    if(timeinfo.tm_year > 30)
    {
        memset(retBuf, 0, sizeof(retBuf));
        memset(ltBuf,  0, sizeof(ltBuf));
        
        snprintf(retBuf, sizeof(retBuf), "%02d%02d%02d_%02d%02d%02d_", \
            (timeinfo.tm_year + 1900) % 100, timeinfo.tm_mon + 1, timeinfo.tm_mday, \
             timeinfo.tm_hour,         timeinfo.tm_min,     timeinfo.tm_sec);

        snprintf(ltBuf, sizeof(ltBuf), "%04d-%02d-%02d %02d:%02d:%02d", \
        (timeinfo.tm_year + 1900), timeinfo.tm_mon + 1, timeinfo.tm_mday, \
         timeinfo.tm_hour,         timeinfo.tm_min,     timeinfo.tm_sec);
         
        if(fileName)
        {
            memcpy(fileName, retBuf, strlen(retBuf));
        }

        if(pDay)
        {
            *pDay = zd_mk_day(retBuf);
        }
        
        return ltBuf;
    }
    else
    {
        if(pDay)
            *pDay = 0;
            
        return "00-00-00 00:00:00";
    }
}

unsigned int zd_get_timesec(void)
{
    time_t rawtime;
    time(&rawtime);
    return rawtime;
}

char * zd_get_timestr(unsigned int sec)
{
    static char strbuf[32] = {0};
    time_t rawtime = sec;
    struct tm timeinfo;
    
    //timeinfo = localtime (&rawtime);
    localtime_r(&rawtime,&timeinfo);
    
    memset(strbuf, 0, sizeof(strbuf));
    snprintf(strbuf, sizeof(strbuf), "%04d-%02d-%02d %02d:%02d:%02d", \
        (timeinfo.tm_year + 1900), timeinfo.tm_mon + 1, timeinfo.tm_mday, \
        timeinfo.tm_hour,         timeinfo.tm_min,     timeinfo.tm_sec);

    return strbuf;
}

unsigned int zd_mk_time(char * timestr)
{
    struct tm timeinfo;
    time_t rawtime;
    char str[16];

    time ( &rawtime );
    //timeinfo = localtime ( &rawtime );
    localtime_r( &rawtime , &timeinfo );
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
    memcpy(str, timestr + 7, 2);
    timeinfo.tm_hour = atoi(str);

    /* minute */
    memset(str, 0, sizeof(str));
    memcpy(str, timestr + 9, 2);
    timeinfo.tm_min  = atoi(str);

    /* sec */
    memset(str, 0, sizeof(str));
    memcpy(str, timestr + 11, 2);
    timeinfo.tm_sec  = atoi(str);

    #if 0
    printf("%02d-%02d-%02d %02d:%02d:%02d", \
        (timeinfo->tm_year + 1900) % 100, timeinfo->tm_mon + 1, timeinfo->tm_mday, \
        timeinfo->tm_hour,         timeinfo->tm_min,     timeinfo->tm_sec);
    #endif
    
    return mktime(&timeinfo);
}

unsigned int zd_mk_day(char * timestr)
{
    struct tm timeinfo;
    time_t rawtime;
    char str[16];

    time ( &rawtime );
    //timeinfo = localtime ( &rawtime );
    localtime_r( &rawtime , &timeinfo );
    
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
    timeinfo.tm_hour = 0;

    /* minute */
    timeinfo.tm_min  = 0;

    /* sec */
    timeinfo.tm_sec  = 0;
    
    return mktime(&timeinfo);
}

void zd_time2name(char * time, char * name)
{
    char year[3] = {0};
    char mon[3]  = {0};
    char day[3]  = {0};
    char hour[3] = {0};
    char minu[3] = {0};
    char sec[3]  = {0};
    
    sscanf(time, "%2s-%2s-%2s %2s:%2s:%2s", year, mon, day, hour, minu, sec);
    sprintf(name, "%2s%2s%2s_%2s%2s%2s_", year, mon, day, hour, minu, sec);

    printf(" [zd_time2name] (%s)\n", name);
}

unsigned int zd_mk_cnt(char * timestr)
{
    char str[16];
    
    memset(str, 0, sizeof(str));
    memcpy(str, timestr + 14, 6);

    return atoi(str);
}

static unsigned int endofday(time_t time)
{
    //time_t rawtime;
    struct tm timenow;
    
    //time (&rawtime);
    //rawtime += offset;
    
    localtime_r(&time, &timenow);

    /* hour */
    timenow.tm_hour = 23;

    /* minute */
    timenow.tm_min  = 59;

    /* sec */
    timenow.tm_sec  = 59;
    
    return mktime(&timenow);
}

static unsigned int past_days()
{
    unsigned int mode = 0;
    unsigned int settime = 0;
    unsigned int lasttime = 0;
    int curTime = zd_get_timesec();
    
    zd_load_para(&mode, ZD_PARA_REPORT_MODE);
    if(mode > 2)
    {
        mode = 0;
    }

    switch(mode)
    {
        case 0: /* generate report per day */
        case 2: /* generate report at every move */
        {
            log_o(LOG_ZONEDDATA, " mode (%u)", mode);
            return 1;
        }
        break;

        case 1: /* generate report on a 7 day basis */
        {
            char eod1[20] = {0};
            char eod2[20] = {0};
            char eod3[20] = {0};
            
            zd_load_para(&settime, ZD_PARA_REPORT_SETTIME);
            zd_load_para(&lasttime, ZD_PARA_REPORT_LASTTIME);

            if(!lasttime)
            {
                lasttime = settime;
            }
            
            if(curTime >= (endofday(lasttime) + 6 * 24 * 3600))
            {
                int last = curTime + 1;
                zd_save_para(&last, ZD_PARA_REPORT_LASTTIME);

                strcpy(eod1, zd_get_timestr(curTime));
                strcpy(eod2, zd_get_timestr(endofday(lasttime) + 6 * 24 * 3600));
                strcpy(eod3, zd_get_timestr(last));
                log_o(LOG_ZONEDDATA, " endofday ... (%u, %u)(%s, %s), update last to (%u)(%s)", curTime, endofday(lasttime) + 6 * 24 * 3600, eod1, eod2, last, eod3);
                return 1;
            }
        }
        break;

        default:
        break;
    }

    return 0;
}

static void split_per_move(void)
{
    unsigned int mode = 0;
    
    zd_load_para(&mode, ZD_PARA_REPORT_MODE);
    log_o(LOG_ZONEDDATA, " MM mode (%u)", mode);
    if(mode > 2)
    {
        mode = 0;
    }

    switch(mode)
    {
        case 2: /* generate report at every move */
        {
            log_o(LOG_ZONEDDATA, " mode (%u)", mode);
            zd_split_all(VEHICLE_IDLE);
            g_startDay = get_cur_day(0);
            g_fcnt = 1; /* start from 1 in a new day */
            g_readyCnt++; /* enable a report */
            
            zd_sync_reportfile(3);
        }
        break;

        default:
        break;
    }

    return;
}

int get_cur_day(int offset)
{
#if 0
    time_t rawtime;
    struct tm * timeinfo;

    time (&rawtime);
    rawtime += offset;
    timeinfo = localtime (&rawtime);

    /* hour */
    timeinfo->tm_hour = 0;

    /* minute */
    timeinfo->tm_min  = 0;

    /* sec */
    timeinfo->tm_sec  = 0;
    
    return mktime(timeinfo);
#else
    time_t rawtime;
    struct tm timenow;
    
    time (&rawtime);
    rawtime += offset;
    
    localtime_r(&rawtime, &timenow);

    /* hour */
    timenow.tm_hour = 0;

    /* minute */
    timenow.tm_min  = 0;

    /* sec */
    timenow.tm_sec  = 0;
    
    return mktime(&timenow);
#endif
}

static void add_object(ZONEDDATA * obj)
{
    if(obj && objnum < MAX_ZD_NUM)
    {
        objs[objnum] = obj;
        objnum++;

        obj->save = &zd_save_data;
        obj->saveevt = &zd_save_evtdata;
        obj->append = &zd_append_data;
        obj->getNextState = &zd_get_nextState;
        log_o(LOG_ZONEDDATA, " obj %s added", obj->name);
    }
}

int zd_trans_mode(int mode)
{
    int srvmode = mode;
    
    // inner service mode (0:perday 1:perweek 2:permove)
    switch(mode)
    {
        case 1:
        srvmode = 2;
        break;

        case 2:
        srvmode = 0;
        break;

        case 3:
        srvmode = 1;
        break;

        case 0:
        srvmode = 3;
        break;

        default:
        break;
    }

    return srvmode;
}

int zd_detrans_mode(int srvmode)
{
    int mode = srvmode;
    
    switch(srvmode)
    {
        case 2:
        mode = 1;
        break;

        case 0:
        mode = 2;
        break;

        case 1:
        mode = 3;
        break;

        case 3:
        mode = 0;
        break;
        
        default:
        break;
    }

    return mode;
}

void zd_set_mode(int mode)
{
    unsigned int val = mode;
    unsigned int curval = 0;
    unsigned int cfglen = 4;
    unsigned int timeVal = 0;
    
    cfg_get_para(CFG_ITEM_ZD_REPORT_MODE, (void *)&curval, &cfglen);
    log_o(LOG_ZONEDDATA, "mode(%d) zd_detrans_mode(%d) val(%d) ", mode,zd_detrans_mode(curval), val);
    if(zd_detrans_mode(curval) != val)
    {
        val = zd_trans_mode(val);
        log_o(LOG_ZONEDDATA, "setting to %d (0:perday 1:perweek 2:permove 3:stop)", val);
        cfg_set_para(CFG_ITEM_ZD_REPORT_MODE, (unsigned char *)&val, cfglen);
        
        if(val == 3){
            g_zd_on = 0;
        }else{
            g_zd_on = 1;
        }
        
        timeVal = 0;
        cfg_set_para(CFG_ITEM_ZD_REPORT_SETTIME, (unsigned char *)&timeVal, cfglen);
        cfg_set_para(CFG_ITEM_ZD_REPORT_LASTTIME, (unsigned char *)&timeVal, cfglen);
        if(val == 1){
            int curTime = zd_get_timesec() + 1;
            zd_save_para(&curTime, ZD_PARA_REPORT_LASTTIME);
        }
        
        g_startsplit = 1;

        //cfg_save_para();
    }
}

void zd_reset_lastfile(void)
{
    memset(g_startFileStr, 0, sizeof(g_startFileStr));
}

void zd_create_file(VEHIWORK_STATE curState)
{
    int ret, fd;
    int wlen = 0, len;
    char printbuf[1024];
    char * loc;
    
    if(curFd)
    {
        log_o(LOG_ZONEDDATA, " %s create and open success (repetitive open)", curFilePath);
        return;
    }

    memset(g_startTimeStr, 0, sizeof(g_startTimeStr));
    memset(g_startFileStr, 0, sizeof(g_startFileStr));
    memcpy(g_startTimeStr, get_local_time_str(&g_startDay, g_startFileStr), sizeof(g_startTimeStr) - 1);

    memset(curFilePath, 0, sizeof(curFilePath));
    strcat(curFilePath, ZD_STATISTIC_PATH);
    strcat(curFilePath, g_startFileStr);

    memset(printbuf, 0, sizeof(printbuf));
    sprintf(printbuf, "%06d_", g_fcnt);
    strcat(curFilePath, printbuf);
    g_fcnt++;
    
    switch(curState)
    {
        case VEHICLE_READY:
        {
            strcat(curFilePath, "ready.log");
        }
        break;
        case VEHICLE_CHARGING:
        {
            strcat(curFilePath, "charge.log");
        }
        break;
        case VEHICLE_HEATING:
        {
            strcat(curFilePath, "heat.log");
        }
        break;
        default:
        {
            strcat(curFilePath, "default.log");
        }
        break;
    }

    // save last file name
    loc = strrchr(curFilePath, '/');
    if(loc)
    {
        memset(g_startFileStr, 0, sizeof(g_startFileStr));
        memcpy(g_startFileStr, loc + 1, strlen(curFilePath) - (loc - curFilePath + 1));
    }
    
    if (!file_exists(curFilePath))
    {
        ret = dir_make_path(curFilePath, S_IRUSR | S_IWUSR | S_IXUSR, true);

        if (ret != 0)
        {
            log_e(LOG_ZONEDDATA, " %s create failed", curFilePath);
            return;
        }
    }

    if ((fd = open(curFilePath, O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_ZONEDDATA, " open %s fail", curFilePath);
        return;
    }
    curFd = fd;

    memset(printbuf, 0, sizeof(printbuf));
    sprintf(printbuf, "{\n\"startTime\":\"%s\",\n\"endTime\":\"%s\",\n\"items\":[\n", g_startTimeStr, g_startTimeStr);
    
    len = strlen(printbuf);
    wlen = write(fd, printbuf, len);
    if(len != wlen)
    {
        log_e(LOG_ZONEDDATA, " %s write fail", curFilePath);
        return;
    }
    
    log_o(LOG_ZONEDDATA, " %s create and open success", curFilePath);
}

void zd_close_file(VEHIWORK_STATE curState)
{
    char endTimeStr[64];

    if(curFd)
    {
        int wlen = 0;

        /* replace end time */
        if(lseek(curFd, endTimePos, SEEK_SET) < 0)
        {
            log_e(LOG_ZONEDDATA, " %s lseek to end time fail", curFilePath);
        }

        memset(endTimeStr, 0, sizeof(endTimeStr));
        memcpy(endTimeStr, get_local_time_str(0, 0), sizeof(endTimeStr) - 1);
        
        wlen = write(curFd, endTimeStr, 19);
        if(wlen != 19)
        {
            log_e(LOG_ZONEDDATA, " %s write curly brace fail", curFilePath);
        }
        
        fsync(curFd);
        close(curFd);
        
        log_o(LOG_ZONEDDATA, " %s close success", curFilePath);
        memset(curFilePath, 0, sizeof(curFilePath));
        curFd = 0;
    }
    else
    {
        log_o(LOG_ZONEDDATA, " nothing to be closed");
    }
}

void zd_save_data(unsigned char * pData, unsigned int len)
{
    int wlen;

    if(curFd)
    {        
        /* mainly used to store 'items' field, but when the car still operates on 23:59, "datas" will be append also by this code snippet */
        wlen = write(curFd, pData, len);
        if(wlen != len)
        {
            log_e(LOG_ZONEDDATA, " %s save to file fail (%s)", curFilePath, pData);
        }
    }
    else
    {
        /* open latest file to store 'datas' field when the car didn't operate on 23:59 of yesterday */
        zd_create_file(g_curState);
        wlen = write(curFd, pData, len);
        if(wlen != len)
        {
            log_e(LOG_ZONEDDATA, " %s save to file fail (%s)", curFilePath, pData);
        }
        zd_close_file(g_curState);
    }
}

void zd_append_data(unsigned char * pData, unsigned int len)
{
    int wlen;
    int fd;
    
    if(curFd)
    {
        if(lseek(curFd, 0, SEEK_END) < 0)
        {
            log_e(LOG_ZONEDDATA, " %s lseek to end time fail", curFilePath);
        }
        
        wlen = write(curFd, pData, len);
        if(wlen != len)
        {
            log_e(LOG_ZONEDDATA, " %s save to file fail (%s)", curFilePath, pData);
        }
        else
        {
            log_o(LOG_ZONEDDATA, " %s save to file success (%s)", curFilePath, pData);
        }
    }
    else
    {
        char curFilePath[128];
        char fileName[128];
        char testbuf[128];
        struct stat fileState;
        
        memset(curFilePath, 0, sizeof(curFilePath));
        strcat(curFilePath, ZD_STATISTIC_PATH);

        if(strlen(g_startFileStr))
        {
            strcat(curFilePath, g_startFileStr);
            log_o(LOG_ZONEDDATA, " save to newly created file %s", g_startFileStr);
        }
        else
        {
            memset(fileName, 0, sizeof(fileName));
            if(zd_get_lastfile(fileName))
            {
                strcat(curFilePath, fileName);
                log_o(LOG_ZONEDDATA, " save to last file on disk %s", fileName);
            }
        }

        if ((fd = open(curFilePath, O_RDWR, S_IRUSR | S_IWUSR)) < 0)
        {
            log_e(LOG_ZONEDDATA, " open %s fail", curFilePath);
            return;
        }

        memset(&fileState, 0, sizeof(fileState));
        if(fstat(fd, &fileState) < 0)
        {
            log_e(LOG_ZONEDDATA, " stat on %s fail", curFilePath);
            close(fd);
            return;
        }

        if(fileState.st_size > 127)
        {
            if(lseek(fd, fileState.st_size - 127, SEEK_SET) < 0)
            {
                log_e(LOG_ZONEDDATA, " lseek on %s fail", curFilePath);
                close(fd);
                return;
            }

            memset(testbuf, 0, sizeof(testbuf));
            wlen = read(fd, (void *)testbuf, 127);
            if(wlen < 0)
            {
                log_e(LOG_ZONEDDATA, " read fail on file %s", curFilePath);
                close(fd);
                return;
            }

            if(!strstr(testbuf, "\"datas\""))
            {
                lseek(fd, 0, SEEK_END);
                
                wlen = write(fd, pData, len);
                if(len != wlen)
                {
                    log_e(LOG_ZONEDDATA, " %s save to file fail", curFilePath);
                }
                else
                {
                    log_o(LOG_ZONEDDATA, " %s save to file success", curFilePath);
                }
            }
            else
            {
                log_e(LOG_ZONEDDATA, " %s repetitive save", curFilePath);
            }
        }
        else
        {
            lseek(fd, 0, SEEK_END);
                
            wlen = write(fd, pData, len);
            if(len != wlen)
            {
                log_e(LOG_ZONEDDATA, " %s save to small file fail", curFilePath);
            }
            else
            {
                log_o(LOG_ZONEDDATA, " %s save to small file success", curFilePath);
            }
        }
        
        fsync(fd);
        close(fd);
        log_o(LOG_ZONEDDATA, " %s close success", curFilePath);
    }
}

void zd_save_evtdata(unsigned char * pData, unsigned int len)
{
    int ret, fd;
    int wlen = 0;
    char printbuf[32];
    
    log_o(LOG_ZONEDDATA, "saving charge event string: %s", pData);
    
    g_evtfcnt++;    
    memset(g_evtTimeStr, 0, sizeof(g_evtTimeStr));
    memcpy(g_evtTimeStr, get_local_time_str(&g_evtStartDay, g_evtFileStr), sizeof(g_evtTimeStr) - 1);

    memset(g_evtFilePath, 0, sizeof(g_evtFilePath));
    strcat(g_evtFilePath, ZD_EVENT_PATH);
    strcat(g_evtFilePath, g_evtFileStr);

    memset(printbuf, 0, sizeof(printbuf));
    sprintf(printbuf, "%06d_", g_evtfcnt);
    strcat(g_evtFilePath, printbuf);

    strcat(g_evtFilePath, "trigger.log");   
    
    if (!file_exists(g_evtFilePath))
    {
        ret = dir_make_path(g_evtFilePath, S_IRUSR | S_IWUSR | S_IXUSR, true);

        if (ret != 0)
        {
            log_e(LOG_ZONEDDATA, " %s create failed", g_evtFilePath);
            return;
        }
    }

    zd_set_working_evtfile(g_evtFilePath);
    
    if ((fd = open(g_evtFilePath, O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_ZONEDDATA, " open %s fail", g_evtFilePath);
        return;
    }
    curEvtFd = fd;
    
    wlen = write(fd, pData, len);
    if(len != wlen)
    {
        log_e(LOG_ZONEDDATA, " %s write failed", g_evtFilePath);
    }

    fsync(curEvtFd);
    close(curEvtFd);
    log_o(LOG_ZONEDDATA, " %s close success", g_evtFilePath);
    memset(g_evtFilePath, 0, sizeof(g_evtFilePath));
    curEvtFd = 0;

    zd_set_working_evtfile(g_evtFilePath);
}

CHECK_RET zd_get_condition(VEHIWORK_STATE state)
{    
    if(current < 0)
        current = -current;
    
    if(state == VEHICLE_READY)
    {
        /* car in ready mode && not charging */
        if(onvalue && readySig && !chgState)
        {
            return RET_CONDMEET;
        }
    }
    else if(state == VEHICLE_CHARGING)
    {
        if(g_curState == VEHICLE_IDLE)
        {
            if((chgState == 1 && current > 3) && !(chgDemand && current > 3 && heatDemand == 1))
            {
                return RET_CONDMEET;
            }
        }
        else
        {
            if(chgState == 1)
            {
                //printf("(%u:%u %u %u %u)", state, g_curState, readySig, chgDemand, heatDemand);
                return RET_CONDMEET;
            }
        }
    }
    else if(state == VEHICLE_HEATING)
    {
        if(g_curState == VEHICLE_IDLE)
        {
            if(chgDemand && current > 3 && heatDemand == 1)
            {
                return RET_CONDMEET;
            }
        }
        else
        {
            //if((chgState == 1 && current > 3) || (chgState != 1))
            if(!(chgDemand && heatDemand == 1))
            {
                return RET_CONDNOTMEET;
            }
            else
            {
                return RET_CONDMEET;
            }
        }
    }
    else
    {
        // do nothing
    }

    return RET_CONDNOTMEET;
}

VEHIWORK_STATE zd_get_nextState(void)
{
    VEHIWORK_STATE g_nextState = VEHICLE_IDLE;
    VEHIWORK_STATE backup = g_curState;
    
    CHECK_RET cond_ready;
    CHECK_RET cond_charging;
    CHECK_RET cond_heating;
    
    g_curState = VEHICLE_IDLE;
    cond_ready    = zd_get_condition(VEHICLE_READY);
    cond_charging = zd_get_condition(VEHICLE_CHARGING);
    cond_heating  = zd_get_condition(VEHICLE_HEATING);
    g_curState = backup;

    if(cond_heating == RET_CONDMEET)
    {
        g_nextState = VEHICLE_HEATING;
    }
    else if(cond_charging == RET_CONDMEET)
    {
        g_nextState = VEHICLE_CHARGING;
    }
    else if(cond_ready == RET_CONDMEET)
    {
        g_nextState = VEHICLE_READY;
    }
    else
    {
        // do nothing
    }

    return g_nextState;
}

void zd_start_all(VEHIWORK_STATE curState)
{
    unsigned int ii;

    log_o(LOG_ZONEDDATA, " startall g_curState(%u) g_lastState(%u) (0:IDLE 1:READY 2:HEAT 3:CHG)", g_curState, g_lastState);
    
    /* create local file to store following generated zoned data */
    zd_create_file(curState);
    
    for(ii = 0; ii < objnum; ii++)
    {
        objs[ii]->start(objs[ii], curState);
    }

    if(curState == VEHICLE_READY)
    {
        g_readyCnt++;
    }
}

unsigned int zd_stop_all(VEHIWORK_STATE curState)
{
    unsigned int ret = 0;
    unsigned int ii;
    
    for(ii = 0; ii < objnum; ii++)
    {
        ret += objs[ii]->stop(objs[ii], curState);
    }

    if(ret)
    {
        return ret;
    }
    else
    {
        zd_close_file(curState);

        log_o(LOG_ZONEDDATA, " stopall  g_curState(%u) g_lastState(%u) (0:IDLE 1:READY 2:HEAT 3:CHG)", g_curState, g_lastState);
        return 0;
    }
}

void zd_tick_all(VEHIWORK_STATE curState)
{
    unsigned int ii;
    
    for(ii = 0; ii < objnum; ii++)
    {
        objs[ii]->tick(objs[ii], curState, 1);
    }
}

void zd_split_all(VEHIWORK_STATE curState)
{
    unsigned int ii;

    log_o(LOG_ZONEDDATA, " split start, curfile(%s)", curFilePath);
    
    for(ii = 0; ii < objnum; ii++)
    {
        objs[ii]->split(objs[ii], curState);
    }
    
    if(curFd)
    {
        zd_close_file(curState);
    }
}

void zd_init(void)
{
    unsigned int val = 0;
    unsigned int cfglen = 4;

    cfg_get_para(CFG_ITEM_ZD_REPORT_MODE, (void *)&val, &cfglen);
    if(val == 3)
    {
        g_zd_on = 0;
    }
    log_o(LOG_ZONEDDATA, "current report mode %d (0:perday 1:perweek 2:permove 3:stop)", val);
    
    add_object(zd_get_sp_mileage());
    add_object(zd_get_sp_battery());
    add_object(zd_get_accel());
    add_object(zd_get_accel_peak());
    add_object(zd_get_decel());
    add_object(zd_get_decel_peak());
    add_object(zd_get_turn());
    add_object(zd_get_turn_peak());
    add_object(zd_get_air_compress());
    add_object(zd_get_ac_run());
    add_object(zd_get_air_gear());
    add_object(zd_get_ptc());
    add_object(zd_get_temp_charge());
    add_object(zd_get_charge_behavior());
    add_object(zd_get_temp_motor());
    // this one should keep in the last position
    add_object(zd_get_dissum_discap());
    
}

void zd_state_shift(void)
{
    static int scnt = 0;
    unsigned int len = 1;
    CHECK_RET cond_ready;
    CHECK_RET cond_charging;
    CHECK_RET cond_heating;

    // wait till time synced
    if(!dev_is_time_syn())
    {
        return;
    }

    // wait till emmc gets ready
    if(zd_check_emmc() == RET_FAILURE)
    {
        return;
    }

    // do a first time sync of emmc files
    if(zd_sync_reportfile(0) == RET_FAILURE)
    {
        return;
    }

    if(!g_fcnt)
    {
        g_startDay = zd_get_curDay();
        g_fcnt = zd_get_curCnt();
        log_o(LOG_ZONEDDATA, " --- startup g_startDay (%u) g_fcnt (%u)", g_startDay, g_fcnt);
    }

    if(!g_zd_on)
    {
        return;
    }
    
    readySig = zd_get_readySig(0);
    chgDemand = zd_get_chgDemand(0);
    chgState  = zd_get_chgState(0);
    heatDemand = zd_get_heatDemand(0);
    current = zd_get_current(0);
    st_get(ST_ITEM_KL15_SIG, &onvalue, &len);
    //log_o(LOG_ZONEDDATA, " readySig(%d) chgState(%d)  onvalue(%d)", readySig, chgState, onvalue);
    cond_ready    = zd_get_condition(VEHICLE_READY);
    cond_charging = zd_get_condition(VEHICLE_CHARGING);
    cond_heating  = zd_get_condition(VEHICLE_HEATING);

    if(++scnt % 100 == 0)
    {
        if(g_curState == VEHICLE_IDLE){
            log_i(LOG_ZONEDDATA, " ticking (%u)", zd_get_uptime());
        }
        scnt = 0;
    }

    /* test purpose only */
    if(g_startsplit)
    {
        zd_split_all(g_curState);
        
        zd_sync_reportfile(2);
        g_startDay = get_cur_day(1);
        g_fcnt = 1; /* start from 1 in a new day */
        
        g_startsplit = 0;
        log_o(LOG_ZONEDDATA, " test split g_startDay (%u) g_fcnt (%u)", g_startDay, g_fcnt);
    }
    
    /* renew file storage of statistics at the end of day */
    if(g_startDay && (g_startDay != get_cur_day(1)) && !g_hold)
    {
        if(past_days(get_cur_day(0)))
        {
            log_o(LOG_ZONEDDATA, " g_startDay (%u) cur_day (%u)", g_startDay, get_cur_day(1));
            zd_split_all(g_curState);
            
            if(g_readyCnt && g_curState != VEHICLE_READY){
                log_o(LOG_ZONEDDATA, " g_readyCnt cleared in state(%u)", g_curState);
                g_readyCnt = 0;
            }
            
            g_hold = 1;
        }
    }

    if(g_hold){
        if(get_cur_day(0) == get_cur_day(1)){
            zd_sync_reportfile(3);
            g_startDay = get_cur_day(1);
            g_fcnt = 1; /* start from 1 in a new day */            
            g_hold = 0;

            log_o(LOG_ZONEDDATA, " auto split g_startDay (%u) g_fcnt (%u)", g_startDay, g_fcnt);
        }else{
            return;
        }
    }

    if(g_curState && !curFd)
    {
        zd_create_file(g_curState);
    }

    /* a transition to stop must be ensured before switching to other working state of vehicle */
    if(g_lastState == VEHICLE_READY && cond_ready != RET_CONDMEET)
    {
        zd_stop_all(g_curState);
        g_lastState = VEHICLE_IDLE;
        g_curState = VEHICLE_IDLE;
        split_per_move();
        zd_sync_para();     
    }
    else if(g_lastState == VEHICLE_CHARGING && cond_charging != RET_CONDMEET)
    {
        zd_stop_all(g_curState);
        g_lastState = VEHICLE_IDLE;
        g_curState = VEHICLE_IDLE;
        split_per_move();
        zd_sync_para();
    }
    else if(g_lastState == VEHICLE_HEATING && cond_heating != RET_CONDMEET)
    {
        if(0 == zd_stop_all(g_curState))
        {
            g_lastState = VEHICLE_IDLE;
            g_curState = VEHICLE_IDLE;
            split_per_move();
            zd_sync_para();
        }
    }
    else
    {
        // do nothing
    }

    if(g_curState == VEHICLE_IDLE)
    { 
        cond_ready    = zd_get_condition(VEHICLE_READY);
        cond_charging = zd_get_condition(VEHICLE_CHARGING);
        cond_heating  = zd_get_condition(VEHICLE_HEATING);
        
        if(cond_ready!=3 || cond_charging!=3 || cond_heating!=3)
        log_o(LOG_ZONEDDATA, " cond_ready (%u) cond_charging (%u) cond_heating (%u)", cond_ready, cond_charging, cond_heating);
        
        if(cond_heating == RET_CONDMEET)
        {
            g_curState = VEHICLE_HEATING;
        }
        else if(cond_charging == RET_CONDMEET)
        {
            g_curState = VEHICLE_CHARGING;
        }
        else if(cond_ready == RET_CONDMEET)
        {
            g_curState = VEHICLE_READY;
        }
        else
        {
            // do nothing
        }
        
        if(g_curState)
        {
            memset(g_startTimeStr, 0, sizeof(g_startTimeStr));
            memcpy(g_startTimeStr, get_local_time_str(&g_startDay, 0), sizeof(g_startTimeStr) - 1);

            if(g_startDay)
            {
                unsigned int mode = 0;
    
                zd_load_para(&mode, ZD_PARA_REPORT_MODE);
                if(mode == 2) /* generate report at every move */
                {
                    log_o(LOG_ZONEDDATA, " mode (%u) fcnt set to 1", mode);
                    
                    g_startDay = get_cur_day(0);
                    g_fcnt = 1; /* start from 1 in a new day */
                }
    
                zd_start_all(g_curState);
            }
            else
            {
                /* do not start if there is no time available */
                g_curState = VEHICLE_IDLE;
            }
        }
    }

    // drive statistics of all zoned data
    if(g_lastState != VEHICLE_IDLE && g_curState != VEHICLE_IDLE)
    {
        zd_tick_all(g_curState);
    }
    
    g_lastState = g_curState;
}

void zd_print_info(void)
{
    unsigned int mode = 0, settime = 0, lasttime = 0, curtime = 0;
    char eod0[20] = {0};
    char eod1[20] = {0};
    char eod2[20] = {0};
    
    log_o(LOG_ZONEDDATA, " g_curState(%u) g_lastState(%u) (0:IDLE 1:READY 2:HEAT 3:CHG)", g_curState, g_lastState);
    
    zd_load_para(&mode, ZD_PARA_REPORT_MODE);
    zd_load_para(&settime, ZD_PARA_REPORT_SETTIME);
    zd_load_para(&lasttime, ZD_PARA_REPORT_LASTTIME);
    
    log_o(LOG_ZONEDDATA, " mode     (%u) (0:perday 1:perweek 2:permove 3:stop)", mode);
    
    strcpy(eod0, zd_get_timestr(settime));
    log_o(LOG_ZONEDDATA, " settime  (%u) (%s)", settime, eod0);
    
    strcpy(eod1, zd_get_timestr(lasttime));
    log_o(LOG_ZONEDDATA, " lasttime (%u) (%s)", lasttime, eod1);
    
    curtime = zd_get_timesec();
    strcpy(eod2, zd_get_timestr(curtime));
    log_o(LOG_ZONEDDATA, " curtime  (%u) (%s)", curtime, eod2);
    
}

void zd_aggr_clear(void)
{
    unsigned int ii;   
    
    for(ii = 0; ii < objnum; ii++)
    {
        if(objs[ii]->aggr)
        {
            objs[ii]->aggr(objs[ii], AGGR_CLEAR, 0, 0);
        }
    }
}

int zd_aggr_line(char * line, unsigned int len)
{
    unsigned int ii;   
    
    for(ii = 0; ii < objnum; ii++)
    {
        if(objs[ii]->aggr)
        {
            if(objs[ii]->aggr(objs[ii], AGGR_LINE, line, &len))
            {
                return 1;
            }
        }
    }

    return 0;
}

void zd_aggr_result(char * result, unsigned int * len)
{
    if(len == NULL)
    {
        return;
    }
    unsigned int ii;
    unsigned int cnt = 0;
    unsigned int size;
    unsigned int limit = *len;
    
    for(ii = 0; ii < objnum; ii++)
    {
        if(objs[ii]->aggr)
        {
            size = limit - cnt;
            objs[ii]->aggr(objs[ii], AGGR_RESULT, result + cnt, &size);
            cnt += size;
        }
    }

    if(len)
    {
        *len = cnt;
    }
}
