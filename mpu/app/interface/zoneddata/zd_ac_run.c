
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>

#include "log.h"
#include "zd.h"
#include "cfg_api.h"
#include "udef_cfg_api.h"

static ZONEDDATA  obj;
static AC_RUN subobj10;
static unsigned int tick;
static unsigned int airtt;
static unsigned int acrtt;
static unsigned int g_charge;
static unsigned int timeLen, times, runFlag, lostFlag, startFlag, endFlag, tempStartTime, tempEndTime;
static char a[32], b[32];

static unsigned int signal_on_time(ZONEDDATA * zd)
{
    AC_RUN * sub = (AC_RUN *)zd->part;

    if(sub->waitmore)
    {
        unsigned int dueTimeMax = sub->curUpTime + sub->samplePeriod * 10 + sub->rightTolerance;
        unsigned int dueTimeMin = sub->curUpTime + sub->samplePeriod * 10 - sub->leftTolerance;
        if( (airtt >= dueTimeMin && airtt <= dueTimeMax) || (acrtt >= dueTimeMin && acrtt <= dueTimeMax) )
        {
            return 1;
        }
    }
    else
    {
        unsigned int nextDueTime = sub->curUpTime + sub->samplePeriod * 10;
        
        if( ((airtt + sub->leftTolerance) >= nextDueTime) || ((acrtt + sub->leftTolerance) >= nextDueTime) )
        {
            return 1;
        }
    }
            
    return 0;
}

static void start_ac_run(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    AC_RUN * sub = (AC_RUN *)zd->part;

    if((state == VEHICLE_READY) || (state == VEHICLE_CHARGING) || (state == VEHICLE_HEATING))
    {
        if(sub->started)
        {
            log_e(LOG_ZONEDDATA, "ac_run repetitive start");
            return;
        }
        memset(&sub->startUpTime, 0, sizeof(AC_RUN) - FIELD_OFFSET(AC_RUN, startUpTime));    
        sub->started = 1;
        timeLen = 0, times = 0, runFlag = 0, lostFlag = 0, startFlag = 0, endFlag = 0, tempStartTime = 0, tempEndTime = 0;
        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;

        if((state == VEHICLE_CHARGING) || (state == VEHICLE_HEATING))
        {
            g_charge = 1;
        }
        else
            g_charge = 0;
        log_o(LOG_ZONEDDATA, "ac_run started at(%u) charge(%u)", sub->startUpTime, g_charge);
    }
    
    return;
}

static unsigned int stop_ac_run(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    AC_RUN * sub = (AC_RUN *)zd->part;
    char printbuf[1024 * 8];
    char tempbuf[256];
    unsigned int ii;
    if(!sub->started)
    {
        log_e(LOG_ZONEDDATA, "ac_run not started");
        return 0;
    }
    if(runFlag == 1)
    {
        tempEndTime = zd_get_timesec();
        memset(b, 0, sizeof(b));
        strcpy(b, zd_get_timestr(tempEndTime));
        //log_o(LOG_ZONEDDATA, "b(%s)", b);
        memcpy(&subobj10.endTime[times][0], b , sizeof(b));
        //log_o(LOG_ZONEDDATA, "endtime(%s) times(%u) timeLen(%u)", &subobj10.endTime[times][0], times, timeLen);
        
        if((g_charge == 0) && timeLen < 300)
        {
            memset(sub->startTime[times], 0, sizeof(sub->startTime[times]));
            memset(sub->endTime[times], 0, sizeof(sub->endTime[times]));
            if(times)
                times--;
        }
        times++;
        //log_o(LOG_ZONEDDATA, "times(%u)", times);
    }
    // format into json format
    memset(printbuf, 0, sizeof(printbuf));
    for(ii = 0; ii < times; ii++)
    {   
        if(sub->startTime[ii][0] || sub->endTime[ii][0])
        {
            memset(tempbuf, 0, sizeof(tempbuf));
            sprintf(tempbuf, "{\"type\":\"%s\",\"startTime\":\"%s\",\"endTime\":\"%s\"}", g_charge?"AC_CHARGE":"AC_RUN", sub->startTime[ii], sub->endTime[ii]);
            strcat(printbuf, tempbuf);
            strcat(printbuf, ",\n");
        }
    }
    // save to local file
    zd->save((unsigned char *)printbuf, strlen(printbuf));
    timeLen = 0, times = 0, runFlag = 0, lostFlag = 0, startFlag = 0, endFlag = 0, tempStartTime = 0, tempEndTime = 0, g_charge = 0;
    sub->stopUpTime = zd_get_uptime();
    log_o(LOG_ZONEDDATA, "ac_run stopped at(%u)", sub->stopUpTime);
    sub->started = 0;
    return 0;
}

unsigned int zd_acRun_car_type(void)
{
    char dbcpath[256 + 1] = {0};
    unsigned int length = 256;

#ifdef FOTON_AUTO_REG
    if (0 == cfg_get_eol_para(EOL_CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#else
    if (0 == cfg_get_para(CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#endif
    {
        if((strstr(dbcpath, "[2]") != 0) || (strstr(dbcpath, "[6]") != 0)) 
        {
            return 0;
        }
        else
            return 1;
    }
    return 2;
}

static void tick_ac_run(ZONEDDATA * zd, VEHIWORK_STATE state, unsigned int tc)
{
    AC_RUN * sub = (AC_RUN *)zd->part;
    unsigned int carType;
    carType = zd_acRun_car_type();
    if((state != VEHICLE_CHARGING) && (state != VEHICLE_READY))
    {
        return;
    }
    if( ((tick += tc) % (subobj10.samplePeriod * 10) == 0) || (sub->waitmore && (++sub->waittick <= sub->rightTolerance)) )
    {
        float runSta;
        //log_o(LOG_ZONEDDATA, "carType(%u)", carType);
        if(carType)
            runSta = zd_get_coolState(&airtt);
        else
            runSta = zd_get_acRunSta(&acrtt);
        if(signal_on_time(zd))
        {
            lostFlag = 0;
            //log_o(LOG_ZONEDDATA, "carType(%u)", carType);
            //log_o(LOG_ZONEDDATA, "runSta(%f) acrtt(%u) tick(%u)", runSta, acrtt, tick);
            if(runSta != 0 && runFlag == 0) 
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
                    memcpy(&subobj10.startTime[times][0], a , sizeof(a));
                    //log_o(LOG_ZONEDDATA, "starttime(%s) times(%u)", &subobj10.startTime[times][0], times);
                    runFlag = 1;
                    startFlag = 0;
                }
            }
            if(runFlag == 1)
            {
                timeLen++;
            }
            if(runFlag == 1 && runSta != 0)
            {
                endFlag = 0;
            }
            if(runFlag == 0 && runSta == 0)
            {
                startFlag = 0;
            }
            //log_o(LOG_ZONEDDATA, "runflag(%u) t(%u)", runFlag, t);

            if(runSta == 0 && runFlag == 1)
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
                    memcpy(&subobj10.endTime[times][0], b , sizeof(b));
                    //log_o(LOG_ZONEDDATA, "endtime(%s) times(%u) timeLen(%u)", &subobj10.endTime[times][0], times, timeLen);
                    if((g_charge == 0) && timeLen < 300)
                    {
                        memset(sub->startTime[times], 0, sizeof(sub->startTime[times]));
                        memset(sub->endTime[times], 0, sizeof(sub->endTime[times]));
                        if(times)
                            times--;
                    }
                    times++;
                    timeLen = 0, runFlag = 0, lostFlag = 0, startFlag = 0, endFlag = 0, tempStartTime = 0, tempEndTime = 0;
                }
            }
            if(sub->waitmore)
            {
                sub->curUpTime = sub->curUpTime1;
                log_i(LOG_ZONEDDATA, "ac_run summed @uptime(%u) with roffset(%u)", sub->curUpTime, sub->waittick);
            }
            else
            {
                sub->curUpTime = zd_get_uptime();
                log_i(LOG_ZONEDDATA, "ac_run summed @uptime(%u) with loffset", sub->curUpTime);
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

                if(runFlag == 1)
                {
                    timeLen++;
                    lostFlag++;
                    //log_o(LOG_ZONEDDATA, "lostFlag(%u)", lostFlag);
                    if(lostFlag == 5)
                    {
                        memset(sub->startTime[times], 0, sizeof(sub->startTime[times]));
                        memset(sub->endTime[times], 0, sizeof(sub->endTime[times]));
                        timeLen = 0, runFlag = 0, lostFlag = 0, startFlag = 0, endFlag = 0, tempStartTime = 0, tempEndTime = 0;
                    }
                }
            }
            else
            {
                // do nothing
            }
        }
        if(tick % (subobj10.samplePeriod * 10) == 0)
            tick = 0;
    }
    return;
}

static void split_ac_run(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    AC_RUN * sub = (AC_RUN *)zd->part;
    char printbuf[1024 * 8];
    char tempbuf[256];
    unsigned int ii;
    if(!sub->started)
    {
        log_e(LOG_ZONEDDATA, "ac_run not started");
        return;
    }
    if((state == VEHICLE_READY) || (state == VEHICLE_CHARGING) || (state == VEHICLE_HEATING))
    {
        if(runFlag == 1)
        {
            tempEndTime = zd_get_timesec();
            memset(b, 0, sizeof(b));
            strcpy(b, zd_get_timestr(tempEndTime));
            //log_o(LOG_ZONEDDATA, "b(%s)", b);
            memcpy(&subobj10.endTime[times][0], b , sizeof(b));
            //log_o(LOG_ZONEDDATA, "endtime(%s) times(%u)", &subobj10.endTime[times][0], times);
            if((g_charge == 0) && timeLen < 300)
            {
                memset(sub->startTime[times], 0, sizeof(sub->startTime[times]));
                memset(sub->endTime[times], 0, sizeof(sub->endTime[times]));
                if(times)
                    times--;
            }
            times++;
        }
        // flush current statistic data into file
        memset(printbuf, 0, sizeof(printbuf));
        for(ii = 0; ii < times; ii++)
        {   
            if(sub->startTime[ii][0] || sub->endTime[ii][0])
            {
                memset(tempbuf, 0, sizeof(tempbuf));
                sprintf(tempbuf, "{\"type\":\"%s\",\"startTime\":\"%s\",\"endTime\":\"%s\"}", g_charge?"AC_CHARGE":"AC_RUN}", sub->startTime[ii], sub->endTime[ii]);
                strcat(printbuf, tempbuf);
                strcat(printbuf, ",\n");
            }
        }
        zd->save((unsigned char *)printbuf, strlen(printbuf));
        // refresh for a new start
        memset(&sub->startUpTime, 0, sizeof(AC_RUN) - FIELD_OFFSET(AC_RUN, startUpTime));    
        timeLen = 0, times = 0, runFlag = 0, lostFlag = 0, startFlag = 0, endFlag = 0, tempStartTime = 0, tempEndTime = 0;
        sub->started = 1;
        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;

        if((state == VEHICLE_CHARGING) || (state == VEHICLE_HEATING))
        {
            g_charge = 1;
        }
        else
            g_charge = 0;
        log_o(LOG_ZONEDDATA, "ac_run splited at(%u) charge(%u)", sub->startUpTime, g_charge);
    }
    return;
}

ZONEDDATA * zd_get_ac_run(void)
{    
    memset(&obj, 0, sizeof(obj));
    memset(&subobj10, 0, sizeof(subobj10));
    
    obj.start = (ZD_START)&start_ac_run;
    obj.stop  = (ZD_STOP)&stop_ac_run;
    obj.tick  = (ZD_TICK)&tick_ac_run;
    obj.split = (ZD_SPLIT)&split_ac_run;
    obj.name = "ac_run";
    obj.part = &subobj10;
    obj.inited = 1;
    
    subobj10.samplePeriod = ONE_SEC;
    subobj10.leftTolerance = 50;
    subobj10.rightTolerance = 20; /* 200 milliseconds */
    
    return &obj;
}

