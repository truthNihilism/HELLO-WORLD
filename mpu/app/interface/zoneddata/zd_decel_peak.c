
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>

#include "log_038.h"
#include "cfg_api.h"
#include "zd.h"

static ZONEDDATA  obj;
static DECEL_PEAK subobj6;
static unsigned int tick;
//static unsigned int voltt; /* time tag of the last reception of this signal */
//static unsigned int curtt; /* time tag of the last reception of this signal */
static unsigned int spdtt; /* time tag of the last reception of this signal */
static unsigned int bratt;
static unsigned int decelFlag, lostFlag, braTick;
static float lastSpeed, startSpeed, t, tempMileage, peakDec, pFlag, braSig, lastDec;

static unsigned int signal_on_time(ZONEDDATA * zd)
{
    DECEL_PEAK * sub = (DECEL_PEAK *)zd->part;

     if(sub->waitmore)
    {
        unsigned int dueTimeMax = sub->curUpTime + sub->samplePeriod * 10 + sub->rightTolerance;
        unsigned int dueTimeMin = sub->curUpTime + sub->samplePeriod * 10 - sub->leftTolerance;
        
        if(spdtt >= dueTimeMin && spdtt <= dueTimeMax) 
            
        {
            return 1;
        }
    }
    else
    {
        unsigned int nextDueTime = sub->curUpTime + sub->samplePeriod * 10;
        
        if((spdtt + sub->leftTolerance) >= nextDueTime) 
        {
            return 1;
        }
    }
            
    return 0;
}

#if 1
static float get_mileage(char * str)
{
    char * substr;
    char * comma;
    char   valstr[32] = {0};
    float  val = 0;
    
    substr = strstr(str, "mileage");
    comma  = strstr(substr, ",");

    if(comma - substr - 9 > 0)
    {
        memcpy(valstr, substr + 9, comma - substr - 9);
        sscanf(valstr, "%f", &val);
        //if(val)
            //printf(" [decel] mileage(%s) val(%f)", valstr, val);
    }

    return val;
}

static unsigned int get_times(char * str)
{
    char * substr;
    char * comma;
    char   valstr[32] = {0};
    unsigned int  val = 0;
    
    substr = strstr(str, "times");
    comma  = strstr(substr, ",");

    if(comma - substr - 7 > 0)
    {
        memcpy(valstr, substr + 7, comma - substr - 7);
        sscanf(valstr, "%u", &val);
        //if(val)
            //printf(" times(%s) val(%u)\n", valstr, val);
    }

    return val;
}

static float get_timeLen(char * str)
{
    char * substr;
    char * comma;
    char   valstr[32] = {0};
    float  val = 0;
    
    substr = strstr(str, "timeLen");
    comma  = strstr(substr, ",");

    if(comma - substr - 9 > 0)
    {
        memcpy(valstr, substr + 9, comma - substr - 9);
        sscanf(valstr, "%f", &val);
        //if(val)
            //printf(" timeLen(%s) val(%f)\n", valstr, val);
    }

    return val;
}


static unsigned int get_x(char * str)
{
    char * substr;
    char * comma;
    char   valstr[32] = {0};
    unsigned int val = 0;
    
    substr = strstr(str, "\"x\"");
    comma  = strstr(substr, ",");

    if(comma - substr - 4 > 0)
    {
        memcpy(valstr, substr + 4, comma - substr - 4);
        sscanf(valstr, "%u", &val);
    }

    return val;
}

static unsigned int get_y(char * str)
{
    char * substr;
    char * curlybrace;
    char   valstr[32] = {0};
    unsigned int val = 0;
    
    substr = strstr(str, "\"y\"");
    curlybrace  = strstr(substr, "}");

    if(curlybrace - substr - 4 > 0)
    {
        memcpy(valstr, substr + 4, curlybrace - substr - 4);
        sscanf(valstr, "%u", &val);
    }
    
    return val;
}
#endif

static unsigned int start_decel_peak(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    DECEL_PEAK * sub = (DECEL_PEAK *)zd->part;

    if(state == VEHICLE_READY)
    {
        if(sub->started)
        {
            log_e(LOG_ZONEDDATA, "decel_peak repetitive start");
            return 0;
        }
        memset(&sub->startUpTime, 0, sizeof(DECEL_PEAK) - FIELD_OFFSET(DECEL_PEAK, startUpTime));    
        sub->started = 1;
        decelFlag = 0, lostFlag = 0, lastSpeed = 0, startSpeed = 0, t = 0, tempMileage = 0, peakDec = 0, pFlag = 0, braTick = 0, braSig = 0, lastDec = 0;

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;
        log_o(LOG_ZONEDDATA, "decel_peak started at(%u)", sub->startUpTime);
    }
    return 0;
}


static unsigned int stop_decel_peak(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    DECEL_PEAK * sub = (DECEL_PEAK *)zd->part;
    static char printbuf[1024 * 64];
    char tempbuf[256];
    unsigned int ii,jj;

    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "decel not started");
        return 0;
    }
    //log_o(LOG_ZONEDDATA, "startspeed(%f) peakdec(%f)", startSpeed, peakDec);
    if(decelFlag == 1)
    {
        unsigned int ii,jj;
        for(ii = 0; ii < SPEED_ZONES; ii++)
        {
            for(jj = 0; jj < DECELPEAK_ZONES; jj++)
            {
                if(jj == 0)
                {
                    if((startSpeed > subobj6.thresholds6[ii]) && (startSpeed <= subobj6.thresholds6[ii + 1]) && (peakDec >= subobj6.thresholds16[jj]) && (peakDec <= subobj6.thresholds16[jj + 1]))
                    {
                        subobj6.mileage6[ii][jj] += tempMileage; 
                        subobj6.times6[ii][jj] += 1;
                        subobj6.timeLen6[ii][jj] += 0.2 * t;
                        //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, subobj6.mileage6[ii][jj]);
                        break;
                    }
                }
                else
                {
                    if((startSpeed > subobj6.thresholds6[ii]) && (startSpeed <= subobj6.thresholds6[ii + 1]) && (peakDec > subobj6.thresholds16[jj]) && (peakDec <= subobj6.thresholds16[jj + 1]))
                    {
                        subobj6.mileage6[ii][jj] += tempMileage; 
                        subobj6.times6[ii][jj] += 1;
                        subobj6.timeLen6[ii][jj] += 0.2 * t;
                        //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, subobj6.mileage6[ii][jj]);
                        break;
                    }
                }
            }
        }
    }
    // format into json format
    memset(printbuf, 0, sizeof(printbuf));
    for(ii = 0; ii < SPEED_ZONES; ii++)
    {
        for(jj = 0; jj < DECELPEAK_ZONES; jj++)
        {
            if(sub->times6[ii][jj])
            {
                memset(tempbuf, 0, sizeof(tempbuf));
                sprintf(tempbuf, "{\"type\":\"DECEL_PEAK\",\"mileage\":%f,\"times\":%u,\"timeLen\":%f,\"x\":%u,\"y\":%u}", sub->mileage6[ii][jj], sub->times6[ii][jj], sub->timeLen6[ii][jj], ii, jj);
                strcat(printbuf, tempbuf);
                strcat(printbuf, ",\n");
            }
        }
    }
    // save to local file
    zd->save((unsigned char *)printbuf, strlen(printbuf));
    decelFlag = 0, lostFlag = 0, lastSpeed = 0, startSpeed = 0, t = 0, tempMileage = 0, peakDec = 0, pFlag = 0, braTick = 0, braSig = 0, lastDec = 0;
    sub->stopUpTime = zd_get_uptime();
    log_o(LOG_ZONEDDATA, "decel_peak stopped at(%u)", sub->startUpTime);
    sub->started = 0;
    return 0;
}

static void tick_decel_peak(ZONEDDATA * zd, VEHIWORK_STATE state, unsigned int tc)
{
    DECEL_PEAK * sub = (DECEL_PEAK *)zd->part;
    //static unsigned int lastSpdtt;
    
    if(state != VEHICLE_READY)
    {
        return;
    }
    
    if( ((tick += tc) % (subobj6.samplePeriod * 10) == 0) || (sub->waitmore && (++sub->waittick <= sub->rightTolerance)) )    //以0.2s为周期采集一次信号
    {
        float speed = zd_get_speed(&spdtt);
        float dec = 0;

        if(speed > 220.0)
        {
            speed = 220.0;
        }

        if(!braSig || (braTick += 1) > 9)
        {
            braSig = zd_get_braking(&bratt);
            //log_o(LOG_ZONEDDATA, "brasig(%f) bratick(%u) bratt(%u)", braSig, braTick, bratt);
            braTick = 0;
        }
        
        if(braSig)
        {
            if(signal_on_time(zd))
            {
                if(lostFlag != 0)
                {
                    lastSpeed = speed;
                    lostFlag = 0;
                    if(tick % (subobj6.samplePeriod * 10) == 0)
                        tick = 0;
                    return;
                }
                if(lastSpeed || decelFlag == 1)
                {
                    dec = ((int)((lastSpeed - speed) * 5.0 / 3.6 * 100.0 + 0.05)) / 100.0;      //m/s2
                }

                //log_i(LOG_ZONEDDATA, "lSpd(%f) spd(%f) dif(%f) dec(%f), decelFlag %u, tmdif:%x, t%f, mileage:%f", lastSpeed, speed, speed - lastSpeed, dec, decelFlag, spdtt - lastSpdtt, t, tempMileage );
                //lastSpdtt = spdtt;
                //log_o(LOG_ZONEDDATA, "speed(%f) dec(%f)", speed, dec);
                //log_o(LOG_ZONEDDATA, "startspeed(%f) peakDec(%f)", startSpeed, peakDec);
                if(lastSpeed >= 10 && lastDec >= 0.5 && dec >= 0.5 && decelFlag == 0)
                {
                    decelFlag = 1;
                    startSpeed = lastSpeed;
                }
                lastSpeed = speed;
                if(decelFlag == 1 && speed <= 3)
                {
                    unsigned int ii,jj;
                    //log_o(LOG_ZONEDDATA, "startspeed(%f) peakDec(%f)", startSpeed, peakDec);
                    for(ii = 0; ii < SPEED_ZONES; ii++)
                    {
                        for(jj = 0; jj < DECELPEAK_ZONES; jj++)
                        {
                            if(jj == 0)
                            {
                                if((startSpeed > subobj6.thresholds6[ii]) && (startSpeed <= subobj6.thresholds6[ii + 1]) && (peakDec >= subobj6.thresholds16[jj]) && (peakDec <= subobj6.thresholds16[jj + 1]))
                                {
                                    subobj6.mileage6[ii][jj] += tempMileage; 
                                    subobj6.times6[ii][jj] += 1;
                                    subobj6.timeLen6[ii][jj] += 0.2 * t;
                                    //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, subobj6.mileage6[ii][jj]);
                                    break;
                                }
                            }
                            else
                            {
                                if((startSpeed > subobj6.thresholds6[ii]) && (startSpeed <= subobj6.thresholds6[ii + 1]) && (peakDec > subobj6.thresholds16[jj]) && (peakDec <= subobj6.thresholds16[jj + 1]))
                                {
                                    subobj6.mileage6[ii][jj] += tempMileage; 
                                    subobj6.times6[ii][jj] += 1;
                                    subobj6.timeLen6[ii][jj] += 0.2 * t;
                                    //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, subobj6.mileage6[ii][jj]);
                                    break;
                                }
                            }
                        }
                    }
                    decelFlag = 0, lostFlag = 0, lastSpeed = 0, startSpeed = 0, t = 0, tempMileage = 0, peakDec = 0, pFlag = 0, braTick = 0, braSig = 0, lastDec = 0;
                }
                
                if(decelFlag == 1)
                {
                    float meanDec = (dec + lastDec) / 2;

                    if(peakDec >= 0.6){
                        if((meanDec >= peakDec - 0.02) && (meanDec <= peakDec + 0.02)){
                            pFlag = 1;
                        }else if(meanDec > peakDec + 0.02){
                            peakDec = meanDec;
                            pFlag = 0;
                        }else{
                            pFlag = 2;
                        }
                    }else{
                        peakDec = meanDec;
                    }
                    
                    if(pFlag == 1)
                    {
                        t++;
                        tempMileage += speed / 3.6 * 0.001 * 0.2 * 10.0;
                    }
                    
                    if(pFlag == 0)
                    {
                        t = 1;
                        tempMileage = 0;
                    }
                }
                lastDec = dec;
                
                if(sub->waitmore)
                {
                    sub->curUpTime = sub->curUpTime1;
                    log_i(LOG_ZONEDDATA, "decel_peak summed @uptime(%u) with roffset(%u)", sub->curUpTime, sub->waittick);
                }
                else
                {
                    sub->curUpTime = zd_get_uptime();
                    log_i(LOG_ZONEDDATA, "decel_peak summed @uptime(%u) with loffset", sub->curUpTime);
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

                    if(decelFlag == 1)
                    {
                        lostFlag++;
                        if(lostFlag == 5)
                        {
                            decelFlag = 0, lostFlag = 0, lastSpeed = 0, startSpeed = 0, t = 0, tempMileage = 0, peakDec = 0, pFlag = 0, braTick = 0, braSig = 0, lastDec = 0;
                        }
                    }
                }
                else
                {
                    // do nothing
                }
            }  
        }
        else
        {
            if(decelFlag == 1)
            {
                unsigned int ii,jj;
                for(ii = 0; ii < SPEED_ZONES; ii++)
                {
                    for(jj = 0; jj < DECELPEAK_ZONES; jj++)
                    {
                        if(jj == 0)
                        {
                            if((startSpeed > subobj6.thresholds6[ii]) && (startSpeed <= subobj6.thresholds6[ii + 1]) && (peakDec >= subobj6.thresholds16[jj]) && (peakDec <= subobj6.thresholds16[jj + 1]))
                            {
                                subobj6.mileage6[ii][jj] += tempMileage; 
                                subobj6.times6[ii][jj] += 1;
                                subobj6.timeLen6[ii][jj] += 0.2 * t;
                                //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, subobj6.mileage6[ii][jj]);
                                break;
                            }
                        }
                        else
                        {
                            if((startSpeed > subobj6.thresholds6[ii]) && (startSpeed <= subobj6.thresholds6[ii + 1]) && (peakDec > subobj6.thresholds16[jj]) && (peakDec <= subobj6.thresholds16[jj + 1]))
                            {
                                subobj6.mileage6[ii][jj] += tempMileage; 
                                subobj6.times6[ii][jj] += 1;
                                subobj6.timeLen6[ii][jj] += 0.2 * t;
                                //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, subobj6.mileage6[ii][jj]);
                                break;
                            }
                        }
                    }
                }
                decelFlag = 0, lostFlag = 0, lastSpeed = 0, startSpeed = 0, t = 0, tempMileage = 0, peakDec = 0, pFlag = 0, braTick = 0, braSig = 0, lastDec = 0;
            }
        }
    }
    if(tick % (subobj6.samplePeriod * 10) == 0)
        tick = 0;
    return;
}

static void split_decel_peak(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    DECEL_PEAK * sub = (DECEL_PEAK *)zd->part;
    static char printbuf[1024 * 64];
    char tempbuf[256];
    unsigned int ii,jj;
    
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "decel_peak not started");
        return;
    }

    if(state == VEHICLE_READY)
    {
        if(decelFlag == 1)
        {
            unsigned int ii,jj;
            for(ii = 0; ii < SPEED_ZONES; ii++)
            {
                for(jj = 0; jj < DECELPEAK_ZONES; jj++)
                {
                    if(jj == 0)
                    {
                        if((startSpeed > subobj6.thresholds6[ii]) && (startSpeed <= subobj6.thresholds6[ii + 1]) && (peakDec >= subobj6.thresholds16[jj]) && (peakDec <= subobj6.thresholds16[jj + 1]))
                        {
                            subobj6.mileage6[ii][jj] += tempMileage; 
                            subobj6.times6[ii][jj] += 1;
                            subobj6.timeLen6[ii][jj] += 0.2 * t;
                            //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, subobj6.mileage6[ii][jj]);
                            break;
                        }
                    }
                    else
                    {
                        if((startSpeed > subobj6.thresholds6[ii]) && (startSpeed <= subobj6.thresholds6[ii + 1]) && (peakDec > subobj6.thresholds16[jj]) && (peakDec <= subobj6.thresholds16[jj + 1]))
                        {
                            subobj6.mileage6[ii][jj] += tempMileage; 
                            subobj6.times6[ii][jj] += 1;
                            subobj6.timeLen6[ii][jj] += 0.2 * t;
                            //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, subobj6.mileage6[ii][jj]);
                            break;
                        }
                    }
                }
            }
        }
        // flush current statistic data into file
        memset(printbuf, 0, sizeof(printbuf));
        for(ii = 0; ii < SPEED_ZONES; ii++)
        { 
            for(jj = 0; jj < DECELPEAK_ZONES; jj++)
            {
                if(sub->times6[ii][jj])
                {
                    memset(tempbuf, 0, sizeof(tempbuf));
                    sprintf(tempbuf, "{\"type\":\"DECEL_PEAK\",\"mileage\":%f,\"times\":%u,\"timeLen\":%f,\"x\":%u,\"y\":%u}", sub->mileage6[ii][jj], sub->times6[ii][jj], sub->timeLen6[ii][jj], ii, jj);
                    strcat(printbuf, tempbuf);
                    strcat(printbuf, ",\n");
                }
            }
        }
        zd->save((unsigned char *)printbuf, strlen(printbuf));
        // refresh for a new start
        memset(&sub->startUpTime, 0, sizeof(ACCEL) - FIELD_OFFSET(ACCEL, startUpTime));    
        sub->started = 1;
        decelFlag = 0, lostFlag = 0, lastSpeed = 0, startSpeed = 0, t = 0, tempMileage = 0, peakDec = 0, pFlag = 0, braTick = 0, braSig = 0, lastDec = 0;
        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;

        log_o(LOG_ZONEDDATA, "decel_peak splited at(%u)", sub->startUpTime);
    }
    return;
}

#if 1
static unsigned int aggr_decel_peak(ZONEDDATA * zd, AGGR_EVT evt, char * str, unsigned int * len)
{
    static unsigned int mileage[SPEED_ZONES][DECELPEAK_ZONES];
    static unsigned int times[SPEED_ZONES][DECELPEAK_ZONES];
    static unsigned int timeLen[SPEED_ZONES][DECELPEAK_ZONES];
    static char localbuf[1024];
    unsigned int ii, jj, limit = 0;
    
    switch(evt)
    {
        case AGGR_CLEAR:
        {
            memset(mileage, 0, sizeof(mileage));
            memset(times, 0, sizeof(times));
            memset(timeLen, 0, sizeof(timeLen));
        }
        break;

        case AGGR_LINE:
        {            
            if(*len >= sizeof(localbuf))
            {
                log_e(LOG_ZONEDDATA, " src data size overflow");
                return 0;
            }
            
            memset(localbuf, 0, sizeof(localbuf));
            memcpy(localbuf, str, *len);
            
            if(strstr(localbuf, "\"DECEL_PEAK\""))
            {
                unsigned int x = get_x(localbuf);
                unsigned int y = get_y(localbuf);
                
                //log_o(LOG_ZONEDDATA, " x(%u) (%s)", x, localbuf);
                if(x < SPEED_ZONES && y < DECELPEAK_ZONES)
                {
                    mileage[x][y] += get_mileage(localbuf);
                    times[x][y] += get_times(localbuf);
                    timeLen[x][y] += get_timeLen(localbuf);
                }
                return 1;
            }
        }
        break;

        case AGGR_RESULT:
        {
            unsigned int cnt = 0;

            if(len)
                limit = *len;
                
            for(ii = 0; ii < SPEED_ZONES; ii++)
            {
                for(jj = 0; jj < DECELPEAK_ZONES; jj++)
                {
                    if(times[ii][jj] || mileage[ii][jj] || timeLen[ii][jj])
                    {
                        memset(localbuf, 0, sizeof(localbuf));
                        sprintf(localbuf, "{\"type\":\"DECEL_PEAK\",\"mileage\":%u,\"times\":%u,\"timeLen\":%u,\"x\":%u,\"y\":%u},\n", mileage[ii][jj], times[ii][jj], timeLen[ii][jj], ii, jj);

                        if(cnt + strlen(localbuf) < limit)
                        {
                            strcat(str, localbuf);
                            cnt += strlen(localbuf);
                        }
                        else
                        {
                            log_o(LOG_ZONEDDATA, " buf overflow");
                        }
                    }
                }
            }

            if(len)
            {
                *len = strlen(str);
                log_o(LOG_ZONEDDATA, " %u commited to extbuf", *len);
            }
        }
        break;

        default:
        break;
    }

    return 0;
}
#endif

ZONEDDATA * zd_get_decel_peak(void)
{

    unsigned int thresholds6[SPEED_ZONES + 1] = {0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120, 0xff};
    float thresholds16[DECELPEAK_ZONES + 1] = {0.6, 0.8, 1.0, 1.2, 1.4, 1.6, 1.8, 2.0, 2.2, 2.4, 2.6, 2.8, 3.0, 3.2, 3.4, 3.6, 3.8, 4.0, 0xff};

    memset(&obj, 0, sizeof(obj));
    memset(&subobj6, 0, sizeof(subobj6));

    obj.start = (ZD_START)&start_decel_peak;
    obj.stop  = (ZD_STOP)&stop_decel_peak;
    obj.tick  = (ZD_TICK)&tick_decel_peak;
    obj.split = (ZD_SPLIT)&split_decel_peak;
    obj.aggr =  (ZD_AGGR)&aggr_decel_peak;
    obj.name = "decel_peak";
    obj.part = &subobj6;
    obj.inited = 1;
    
    subobj6.samplePeriod = ONE_SEC / 5;
    subobj6.leftTolerance = 5;
    subobj6.rightTolerance = 5; /* 200 milliseconds */
    memcpy(subobj6.thresholds6, thresholds6, sizeof(thresholds6));
    memcpy(subobj6.thresholds16, thresholds16, sizeof(thresholds16));
    
    return &obj;
}

