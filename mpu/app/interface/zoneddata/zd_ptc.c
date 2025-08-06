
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
static PTC subobj12;
static unsigned int tick;
static unsigned int heatt;
static unsigned int timeLen, times, runFlag, startFlag, endFlag, tempStartTime, tempEndTime;
static float tempPowerSum;
static char a[32], b[32];

static unsigned int signal_on_time(ZONEDDATA * zd)
{
    PTC * sub = (PTC *)zd->part;

    if(sub->waitmore)
    {
        unsigned int dueTimeMax = sub->curUpTime + sub->samplePeriod * 10 + sub->rightTolerance;
        unsigned int dueTimeMin = sub->curUpTime + sub->samplePeriod * 10 - sub->leftTolerance;
        
        if( heatt >= dueTimeMin && heatt <= dueTimeMax )
            
        {
            return 1;
        }
    }
    else
    {
        unsigned int nextDueTime = sub->curUpTime + sub->samplePeriod * 10;
        
        if( (heatt + sub->leftTolerance) >= nextDueTime )
        {
            return 1;
        }
    }
            
    return 0;
}

static void start_ptc(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    PTC * sub = (PTC *)zd->part;

    if(state == VEHICLE_READY)
    {
        if(sub->started)
        {
            log_e(LOG_ZONEDDATA, "ptc repetitive start");
            return;
        }
        memset(&sub->startUpTime, 0, sizeof(PTC) - FIELD_OFFSET(PTC, startUpTime));    
        sub->started = 1;
        timeLen = 0, runFlag = 0, startFlag = 0, endFlag = 0, tempStartTime = 0, tempEndTime = 0, times = 0, tempPowerSum = 0;
        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;

        log_o(LOG_ZONEDDATA, "ptc started at(%u)", sub->startUpTime);
    }
    
    return;
}

static unsigned int stop_ptc(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    PTC * sub = (PTC *)zd->part;
    char printbuf[1024 * 8];
    char tempbuf[256];
    unsigned int ii;
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "ptc not started");
        return 0;
    }
    if(runFlag == 1)
    {
        if(tempEndTime == 0)
            tempEndTime = zd_get_timesec();
        memset(b, 0, sizeof(b));
        strcpy(b, zd_get_timestr(tempEndTime));
        //log_o(LOG_ZONEDDATA, "b(%s)", b);
        memcpy(&subobj12.endTime[times][0], b , sizeof(b));
        //log_o(LOG_ZONEDDATA, "endtime(%s) times(%u) timeLen(%u)", &subobj12.endTime[times][0], times, timeLen);
        subobj12.powerSum[times] = tempPowerSum * 100;
        //log_o(LOG_ZONEDDATA, "powersum(%f)", subobj12.powerSum[times]);
        if(timeLen < 300)
        {
            memset(sub->startTime[times], 0, sizeof(sub->startTime[times]));
            memset(sub->endTime[times], 0, sizeof(sub->endTime[times]));
            subobj12.powerSum[times] = 0;
            if(times)
                times--;
        }
        times++;
    }
    // format into json format
    memset(printbuf, 0, sizeof(printbuf));
    for(ii = 0; ii < times; ii++)
    {
        if(sub->startTime[ii][0] || sub->endTime[ii][0] || sub->powerSum[ii])
        {
            memset(tempbuf, 0, sizeof(tempbuf));
            sprintf(tempbuf, "{\"type\":\"PTC\", \"startTime\":\"%s\", \"endTime\":\"%s\", \"powerSum\":%d}", sub->startTime[ii], sub->endTime[ii], (int)sub->powerSum[ii]);
            strcat(printbuf, tempbuf);
            strcat(printbuf, ",\n");
        }
    }
    // save to local file
    zd->save((unsigned char *)printbuf, strlen(printbuf));
    timeLen = 0, runFlag = 0, startFlag = 0, endFlag = 0, tempStartTime = 0, tempEndTime = 0, times = 0, tempPowerSum = 0;
    sub->stopUpTime = zd_get_uptime();
    log_o(LOG_ZONEDDATA, "ptc stopped at(%u)", sub->stopUpTime);

    sub->started = 0;
    return 0;
}

static void tick_ptc(ZONEDDATA * zd, VEHIWORK_STATE state, unsigned int tc)
{
    PTC * sub = (PTC *)zd->part;
    if(state != VEHICLE_READY)
    {
        return;
    }
    if( ((tick += tc) % (subobj12.samplePeriod * 10) == 0) || (sub->waitmore && (++sub->waittick <= sub->rightTolerance)) )
    {
        float heatState = zd_get_heatState(&heatt);
        if(signal_on_time(zd))
        {
            //log_o(LOG_ZONEDDATA, "heatstate(%f) heatt(%u) tick(%u)", heatState, heatt, tick);
            if(heatState != 0 && runFlag == 0) 
            {
                startFlag++;
                //log_o(LOG_ZONEDDATA, "startflag(%u)", startFlag);

                if(startFlag == 1)
                {
                    tempStartTime = zd_get_timesec();
                }
                if(startFlag == 3)
                {
                    memset(a, 0, sizeof(a));
                    strcpy(a, zd_get_timestr(tempStartTime));
                    //log_o(LOG_ZONEDDATA, "a(%s)", a);
                    memcpy(&subobj12.startTime[times][0], a , sizeof(a));
                    //log_o(LOG_ZONEDDATA, "starttime(%s) times(%u)", &subobj12.startTime[times][0], times);
                    runFlag = 1;
                    startFlag = 0;
                }
            }
            if(runFlag == 1)
            {
                timeLen++;
                tempPowerSum += heatState * 0.001 / 3600.0;
            }
            if(runFlag == 1 && heatState != 0)
            {
                endFlag = 0;
            }
            if(runFlag == 0 && heatState == 0)
            {
                startFlag = 0;
            }
            //log_o(LOG_ZONEDDATA, "runflag(%u) t(%u)", runFlag, t);

            if(heatState == 0 && runFlag == 1)
            {
                endFlag++;
                //log_o(LOG_ZONEDDATA, "endflag(%u)", endFlag);
                if(endFlag == 1)
                {
                    tempEndTime = zd_get_timesec();
                }
                if(endFlag == 3)
                {
                    memset(b, 0, sizeof(b));
                    strcpy(b, zd_get_timestr(tempEndTime));
                    //log_o(LOG_ZONEDDATA, "b(%s)", b);
                    memcpy(&subobj12.endTime[times][0], b , sizeof(b));
                    //log_o(LOG_ZONEDDATA, "endtime(%s) times(%u) timeLen(%u)", &subobj12.endTime[times][0], times, timeLen);
                    subobj12.powerSum[times] = tempPowerSum * 100;
                    //log_o(LOG_ZONEDDATA, "powersum(%f)", subobj12.powerSum[times]);
                    if(timeLen < 300)
                    {
                        memset(sub->startTime[times], 0, sizeof(sub->startTime[times]));
                        memset(sub->endTime[times], 0, sizeof(sub->endTime[times]));
                        subobj12.powerSum[times] = 0;
                        if(times)
                            times--;
                    }
                    times++;
                    timeLen = 0, runFlag = 0, startFlag = 0, endFlag = 0, tempStartTime = 0, tempEndTime = 0, tempPowerSum = 0;
                }
            }
            if(sub->waitmore)
            {
                sub->curUpTime = sub->curUpTime1;
                log_i(LOG_ZONEDDATA, "ptc summed @uptime(%u) with roffset(%u)", sub->curUpTime, sub->waittick);
            }
            else
            {
                sub->curUpTime = zd_get_uptime();
                log_i(LOG_ZONEDDATA, "ptc summed @uptime(%u) with loffset", sub->curUpTime);
            }
            sub->waitmore = 0;
            sub->waittick = 0;
        }
        else
        {
            if(sub->waitmore == 0)
            {
                /* starting wait on the right tolerance */
                sub->waitmore = 1;
                sub->waittick = 0;
                sub->delaycnt++;
                sub->curUpTime1 = zd_get_uptime();
            }
            else if(sub->waittick >= sub->rightTolerance)
            {
                /* signal fail to arrive on the right tolerance, no more wait */
                sub->waitmore = 0;
                sub->waittick = 0;
                sub->dropcnt++;
                sub->curUpTime = sub->curUpTime1;
            }
            else
            {
                // do nothing
            }
        }
        if(tick % (subobj12.samplePeriod * 10) == 0)
            tick = 0;
    }
    return;
}

static void split_ptc(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    PTC * sub = (PTC *)zd->part;
    char printbuf[1024 * 8];
    char tempbuf[256];
    unsigned int ii;
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "ptc not started");
        return;
    }
    if(state == VEHICLE_READY)
    {
        if(runFlag == 1)
        {
            memset(b, 0, sizeof(b));
            if(tempEndTime == 0)
                tempEndTime = zd_get_timesec();
            strcpy(b, zd_get_timestr(tempEndTime));
            //log_o(LOG_ZONEDDATA, "b(%s)", b);
            memcpy(&subobj12.endTime[times][0], b , sizeof(b));
            //log_o(LOG_ZONEDDATA, "endtime(%s) times(%u) timeLen(%u)", &subobj12.endTime[times][0], times, timeLen);
            subobj12.powerSum[times] = tempPowerSum * 100;
            if(timeLen < 300)
            {
                memset(sub->startTime[times], 0, sizeof(sub->startTime[times]));
                memset(sub->endTime[times], 0, sizeof(sub->endTime[times]));
                subobj12.powerSum[times] = 0;
                if(times)
                    times--;
            }
            times++;
        }
        // flush current statistic data into file
        memset(printbuf, 0, sizeof(printbuf));
        for(ii = 0; ii < times; ii++)
        {        
            if(sub->startTime[ii][0] || sub->endTime[ii][0] || sub->powerSum[ii])
            {
                memset(tempbuf, 0, sizeof(tempbuf));
                sprintf(tempbuf, "{\"type\":\"PTC\", \"startTime\":\"%s\", \"endTime\":\"%s\", \"powerSum\":%d}", sub->startTime[ii], sub->endTime[ii], (int)sub->powerSum[ii]);
                strcat(printbuf, tempbuf);
                strcat(printbuf, ",\n");
            }
        }
        zd->save((unsigned char *)printbuf, strlen(printbuf));
        // refresh for a new start
        memset(&sub->startUpTime, 0, sizeof(PTC) - FIELD_OFFSET(PTC, startUpTime));    
        sub->started = 1;
        timeLen = 0, runFlag = 0, startFlag = 0, endFlag = 0, tempStartTime = 0, tempEndTime = 0, times = 0, tempPowerSum = 0;
        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;
        log_o(LOG_ZONEDDATA, "ptc splited at(%u)", sub->startUpTime);
    }
    return;
}

ZONEDDATA * zd_get_ptc(void)
{    
    memset(&obj, 0, sizeof(obj));
    memset(&subobj12, 0, sizeof(subobj12));
    
    obj.start = (ZD_START)&start_ptc;
    obj.stop  = (ZD_STOP)&stop_ptc;
    obj.tick  = (ZD_TICK)&tick_ptc;
    obj.split = (ZD_SPLIT)&split_ptc;
    obj.name = "ptc";
    obj.part = &subobj12;
    obj.inited = 1;
    
    subobj12.samplePeriod = ONE_SEC;
    subobj12.leftTolerance = 50;
    subobj12.rightTolerance = 20; /* 200 milliseconds */
    
    return &obj;
}

