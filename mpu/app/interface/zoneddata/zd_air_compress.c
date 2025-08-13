
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>

#include "log_038.h"
#include "zd.h"

static ZONEDDATA  obj;
static AIR_COMPRESS subobj9;
static unsigned int tick;
//static unsigned int spdtt; /* time tag of the last reception of this signal */
static unsigned int u_voltt;
static unsigned int times, runFlag;
unsigned int tempStartTime, tempEndTime;
static char a[32], b[32];

static void start_air_compress(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    AIR_COMPRESS * sub = (AIR_COMPRESS *)zd->part;

    if(state == VEHICLE_READY)
    {
        if(sub->started)
        {
            log_e(LOG_ZONEDDATA, "air_compress repetitive start");
            return;
        }
        memset(&sub->startUpTime, 0, sizeof(AIR_COMPRESS) - FIELD_OFFSET(AIR_COMPRESS, startUpTime));    
        sub->started = 1;
        times = 0, runFlag = 0;
        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;
        log_o(LOG_ZONEDDATA, "air_compress started at(%u)", sub->startUpTime);
    }
    return;
}

static unsigned int stop_air_compress(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    AIR_COMPRESS * sub = (AIR_COMPRESS *)zd->part;
    char printbuf[1024 * 64];
    char tempbuf[256];
    unsigned int ii;
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "air_compress not started");
        return 0;
    }
    if(runFlag == 1)
    {
        tempEndTime = zd_get_timesec();
        memset(b, 0, sizeof(b));
        strcpy(b, zd_get_timestr(tempEndTime));
        memcpy(&subobj9.endTime[times][0], b , sizeof(b));
        times++;
        runFlag = 0;
        //log_o(LOG_ZONEDDATA, "endtime(%s) times(%u)", &subobj9.endTime[times][0], times);
    }
    // format into json format
    memset(printbuf, 0, sizeof(printbuf));
    for(ii = 0; ii < times; ii++)
    {        
        if(sub->startTime[ii][0] || sub->endTime[ii][0])
        {
            memset(tempbuf, 0, sizeof(tempbuf));
            sprintf(tempbuf, "{\"type\":\"AIR_COMPRESS\",\"startTime\":\"%s\",\"endTime\":\"%s\"}", sub->startTime[ii], sub->endTime[ii]);
            strcat(printbuf, tempbuf);
            strcat(printbuf, ",\n");
        }
    }
    // save to local file
    zd->save((unsigned char *)printbuf, strlen(printbuf));
    times = 0, runFlag = 0;
    sub->stopUpTime = zd_get_uptime();
    log_o(LOG_ZONEDDATA, "air_compress stopped at(%u)", sub->stopUpTime);
    sub->started = 0;
    return 0;
}

static void tick_air_compress(ZONEDDATA * zd, VEHIWORK_STATE state, unsigned int tc)
{
    //AIR_COMPRESS * sub = (AIR_COMPRESS *)zd->part;

    if(state != VEHICLE_READY)
    {
        return;
    }
    if( ((tick += tc) % (subobj9.samplePeriod * 10) == 0) )
    {
        float dcacSta = zd_get_dcacSta(&u_voltt);
        //log_o(LOG_ZONEDDATA, "dcacSta(%f) u_voltt(%u) runFlag(%u)",  dcacSta, u_voltt, runFlag);
        
        if(dcacSta == 1 && runFlag == 0)
        {
            tempStartTime = zd_get_timesec();
            memset(a, 0, sizeof(a));
            strcpy(a, zd_get_timestr(tempStartTime));
            //log_o(LOG_ZONEDDATA, "a(%s)", a);
            memcpy(&subobj9.startTime[times][0], a , sizeof(a));
            //log_o(LOG_ZONEDDATA, "starttime(%s) times(%u)", &subobj9.startTime[times][0], times);
            runFlag = 1;
        }
        if(dcacSta == 0 && runFlag == 1)
        {
            tempEndTime = zd_get_timesec();
            memset(b, 0, sizeof(b));
            strcpy(b, zd_get_timestr(tempEndTime));
            //log_o(LOG_ZONEDDATA, "b(%s)", b);
            memcpy(&subobj9.endTime[times][0], b , sizeof(b));
            //log_o(LOG_ZONEDDATA, "endtime(%s) times(%u)", &subobj9.endTime[times][0], times);
            runFlag = 0;
            if(times + 1 < TIMES){
                times++;
            }
        }
        if(tick % (subobj9.samplePeriod * 10) == 0)
            tick = 0;
    }
    return;
}

static void split_air_compress(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    AIR_COMPRESS * sub = (AIR_COMPRESS *)zd->part;
    char printbuf[1024 * 64];
    char tempbuf[256];
    unsigned int ii;
    
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "air_compress not started");
        return;
    }
    
    if(state == VEHICLE_READY)
    {
        if(runFlag == 1)
        {
            tempEndTime = zd_get_timesec();
            memset(b, 0, sizeof(b));
            strcpy(b, zd_get_timestr(tempEndTime));
            memcpy(&subobj9.endTime[times][0], b , sizeof(b));
            //log_o(LOG_ZONEDDATA, "endtime(%s) times(%u)", subobj9.endTime[times], times);
            times++;
            runFlag = 0;
        }
        // flush current statistic data into file
        memset(printbuf, 0, sizeof(printbuf));
        for(ii = 0; ii < times; ii++)
        {   
            if(sub->startTime[ii][0] || sub->endTime[ii][0])
            {
                memset(tempbuf, 0, sizeof(tempbuf));
                sprintf(tempbuf, "{\"type\":\"AIR_COMPRESS\",\"startTime\":\"%s\",\"endTime\":\"%s\"}", sub->startTime[ii], sub->endTime[ii]);
                strcat(printbuf, tempbuf);
                strcat(printbuf, ",\n");
            }
        }
        zd->save((unsigned char *)printbuf, strlen(printbuf));
        // refresh for a new start
        memset(&sub->startUpTime, 0, sizeof(AIR_COMPRESS) - FIELD_OFFSET(AIR_COMPRESS, startUpTime));    
        sub->started = 1;
        times = 0, runFlag = 0;
        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;
        log_o(LOG_ZONEDDATA, "air_compress splited at(%u)", sub->startUpTime);
    }
    return;
}

ZONEDDATA * zd_get_air_compress(void)
{    
    memset(&obj, 0, sizeof(obj));
    memset(&subobj9, 0, sizeof(subobj9));
    
    obj.start = (ZD_START)&start_air_compress;
    obj.stop  = (ZD_STOP)&stop_air_compress;
    obj.tick  = (ZD_TICK)&tick_air_compress;
    obj.split = (ZD_SPLIT)&split_air_compress;
    obj.name = "air_compress";
    obj.part = &subobj9;
    obj.inited = 1;
    
    subobj9.samplePeriod = ONE_SEC;
    subobj9.leftTolerance = 50;
    subobj9.rightTolerance = 20; /* 200 milliseconds */
    
    return &obj;
}

