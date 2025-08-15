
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
static DECEL subobj5;
static unsigned int tick;
//static unsigned int voltt; /* time tag of the last reception of this signal */
//static unsigned int curtt; /* time tag of the last reception of this signal */
static unsigned int spdtt; /* time tag of the last reception of this signal */
static unsigned int bratt;
float tempmileage5[SPEED_ZONES][DECEL_ZONES];
unsigned int temptimes5[SPEED_ZONES][DECEL_ZONES];
float temptimeLen5[SPEED_ZONES][DECEL_ZONES];
static unsigned int decelFlag, lostFlag, braTick;
static float llastSpeed, lastSpeed, startSpeed, averDec, sumDec, t, tempMileage, braSig, lastDec;

static unsigned int signal_on_time(ZONEDDATA * zd)
{
    DECEL * sub = (DECEL *)zd->part;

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

static void start_decel(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    DECEL * sub = (DECEL *)zd->part;

    if(state == VEHICLE_READY)
    {
        if(sub->started)
        {
            log_e(LOG_ZONEDDATA, "decel repetitive start");
            return;
        }

        memset(&sub->startUpTime, 0, sizeof(DECEL) - FIELD_OFFSET(DECEL, startUpTime));    
        sub->started = 1;
        decelFlag = 0, lostFlag = 0, braTick = 0, llastSpeed = 0, lastSpeed = 0, startSpeed = 0;
        averDec = 0, sumDec = 0, t = 0, tempMileage = 0, braSig = 0, lastDec = 0;
        memset(tempmileage5, 0, sizeof(tempmileage5));
        memset(temptimes5, 0, sizeof(temptimes5));
        memset(temptimeLen5, 0, sizeof(temptimeLen5));

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;

        log_o(LOG_ZONEDDATA, "decel started at(%u)", sub->startUpTime);
    }
    return;
}

static unsigned int stop_decel(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    DECEL * sub = (DECEL *)zd->part;
    static char printbuf[1024 * 64];
    char tempbuf[256];
    unsigned int ii,jj;
    
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "decel not started");
        return 0;
    }

    //log_o(LOG_ZONEDDATA, "startspeed(%f) averacc(%f)", startSpeed, averDec);
    if(decelFlag == 1)
    {
        unsigned int ii,jj;
        for(ii = 0; ii < SPEED_ZONES; ii++)
        {
            for(jj = 0; jj < DECEL_ZONES; jj++)
            {
                if(jj == 0)
                {
                    if((startSpeed > subobj5.thresholds5[ii]) && (startSpeed <= subobj5.thresholds5[ii + 1]) && (averDec >= subobj5.thresholds15[jj]) && (averDec <= subobj5.thresholds15[jj + 1]))
                    {
                        tempmileage5[ii][jj] += tempMileage;
                        temptimes5[ii][jj] += 1;
                        temptimeLen5[ii][jj] += 0.2 * t;
                        //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, tempmileage5[ii][jj]);
                        break;
                    }
                }
                else
                {
                    if((startSpeed > subobj5.thresholds5[ii]) && (startSpeed <= subobj5.thresholds5[ii + 1]) && (averDec > subobj5.thresholds15[jj]) && (averDec <= subobj5.thresholds15[jj + 1]))
                    {
                        tempmileage5[ii][jj] += tempMileage;
                        temptimes5[ii][jj] += 1;
                        temptimeLen5[ii][jj] += 0.2 * t;
                        //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, tempmileage5[ii][jj]);
                        break;
                    }
                }
            }
        }
        for(ii = 0; ii < SPEED_ZONES; ii++)
        {
            for(jj = 0; jj < DECEL_ZONES; jj++)
            {
                subobj5.mileage5[ii][jj] += tempmileage5[ii][jj]; 
                subobj5.times5[ii][jj] += temptimes5[ii][jj];
                subobj5.timeLen5[ii][jj] += temptimeLen5[ii][jj]; 
            }
        }
    }
    // format into json format
    memset(printbuf, 0, sizeof(printbuf));
    for(ii = 0; ii < SPEED_ZONES; ii++)
    {
        for(jj = 0; jj < DECEL_ZONES; jj++)
        {
            if(sub->mileage5[ii][jj] || sub->times5[ii][jj] || sub->timeLen5[ii][jj])
            {
                memset(tempbuf, 0, sizeof(tempbuf));
                sprintf(tempbuf, "{\"type\":\"DECEL\",\"mileage\":%f,\"times\":%u,\"timeLen\":%f,\"x\":%u,\"y\":%u}", sub->mileage5[ii][jj], sub->times5[ii][jj], sub->timeLen5[ii][jj], ii, jj);
                strcat(printbuf, tempbuf);
                strcat(printbuf, ",\n");
            }
        }
    }
    // save to local file
    zd->save((unsigned char *)printbuf, strlen(printbuf));
    decelFlag = 0, lostFlag = 0, braTick = 0, llastSpeed = 0, lastSpeed = 0, startSpeed = 0;
    averDec = 0, sumDec = 0, t = 0, tempMileage = 0, braSig = 0, lastDec = 0;
    memset(tempmileage5, 0, sizeof(tempmileage5));
    memset(temptimes5, 0, sizeof(temptimes5));
    memset(temptimeLen5, 0, sizeof(temptimeLen5));
    sub->stopUpTime = zd_get_uptime();
    log_o(LOG_ZONEDDATA, "decel stopped at(%u)", sub->startUpTime);
    sub->started = 0;
    
    return 0;
}


static void tick_decel(ZONEDDATA * zd, VEHIWORK_STATE state, unsigned int tc)
{
    DECEL * sub = (DECEL *)zd->part;
    //static unsigned int lastSpdtt;
    
    if(state != VEHICLE_READY)
    {
        return;
    }
    
    if( ((tick += tc) % (subobj5.samplePeriod * 10) == 0) || (sub->waitmore && (++sub->waittick <= sub->rightTolerance)) )    //以0.2s为周期采集一次信号
    {
        float speed = zd_get_speed(&spdtt);
        float dec = 0;
        //log_o(LOG_ZONEDDATA, "speed(%f) spdtt(%u) tick(%u)", speed, spdtt, tick);
        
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
                    
                    tempMileage += (speed / 3.6 * 0.001 * 0.2 * 10.0);      //0.1km
                    lastSpeed = speed;
                    lostFlag = 0;
                    if(tick % (subobj5.samplePeriod * 10) == 0)
                        tick = 0;
                    return;
                }
                
                if(lastSpeed || decelFlag == 1)
                {
                    dec = ((int)((lastSpeed - speed) * 5.0 / 3.6 * 100.0 + 0.05)) / 100.0;      //m/s2
                }

                if(llastSpeed >= 10 && lastDec >= 0.5 && dec >= 0.5 && decelFlag == 0)
                {
                    decelFlag = 1;
                    startSpeed = llastSpeed;
                }

                /*
                            log_o(LOG_ZONEDDATA, "lastSpd(%f) llastSpd(%f,%u) lastDec(%f,%u) dec(%f,%u) decFlag (%u) startSpeed(%f)", \
                                lastSpeed, llastSpeed, (llastSpeed >= 10), lastDec, (lastDec >= 0.5), dec, (dec >= 0.5), decelFlag, startSpeed);
                         */

                llastSpeed = lastSpeed;
                lastSpeed = speed;
                
                if(decelFlag == 1 && speed <= 3)
                {
                    unsigned int ii,jj;
                    //log_o(LOG_ZONEDDATA, "startspeed(%f) averDec(%f)", startSpeed, averDec);
                    for(ii = 0; ii < SPEED_ZONES; ii++)
                    {
                        for(jj = 0; jj < DECEL_ZONES; jj++)
                        {
                            if(jj == 0)
                            {
                                if((startSpeed > subobj5.thresholds5[ii]) && (startSpeed <= subobj5.thresholds5[ii + 1]) && (averDec >= subobj5.thresholds15[jj]) && (averDec <= subobj5.thresholds15[jj + 1]))
                                {
                                    tempmileage5[ii][jj] += tempMileage;
                                    temptimes5[ii][jj] += 1;
                                    temptimeLen5[ii][jj] += 0.2 * t;
                                    //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, tempmileage5[ii][jj]);
                                    break;
                                }
                            }
                            else
                            {
                                if((startSpeed > subobj5.thresholds5[ii]) && (startSpeed <= subobj5.thresholds5[ii + 1]) && (averDec > subobj5.thresholds15[jj]) && (averDec <= subobj5.thresholds15[jj + 1]))
                                {
                                    tempmileage5[ii][jj] += tempMileage;
                                    temptimes5[ii][jj] += 1;
                                    temptimeLen5[ii][jj] += 0.2 * t;
                                    //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, tempmileage5[ii][jj]);
                                    break;
                                }
                            }
                        }
                    }
                    for(ii = 0; ii < SPEED_ZONES; ii++)
                    {
                        for(jj = 0; jj < DECEL_ZONES; jj++)
                        {
                            subobj5.mileage5[ii][jj] += tempmileage5[ii][jj]; 
                            subobj5.times5[ii][jj] += temptimes5[ii][jj];
                            subobj5.timeLen5[ii][jj] += temptimeLen5[ii][jj]; 
                        }
                    }
                    decelFlag = 0, lostFlag = 0, braTick = 0, llastSpeed = 0, lastSpeed = 0;
                    startSpeed = 0, averDec = 0, sumDec = 0, t = 0, tempMileage = 0, braSig = 0, lastDec = 0;
                    memset(tempmileage5, 0, sizeof(tempmileage5));
                    memset(temptimes5, 0, sizeof(temptimes5));
                    memset(temptimeLen5, 0, sizeof(temptimeLen5));
                }
                if(decelFlag == 1)
                {
                    t++;
                    sumDec += dec;
                    averDec = ((int)(sumDec / t * 100.0 + 0.05)) / 100.0;
                    tempMileage += (speed / 3.6 * 0.001 * 0.2 * 10.0);      //0.1km
                    //log_o(LOG_ZONEDDATA, "tempmileage(%f)", tempMileage1);
                }      
                lastDec = dec;
                
                if(sub->waitmore)
                {
                    sub->curUpTime = sub->curUpTime1;
                    log_i(LOG_ZONEDDATA, "decel summed @uptime(%u) with roffset(%u)", sub->curUpTime, sub->waittick);
                }
                else
                {
                    sub->curUpTime = zd_get_uptime();
                    log_i(LOG_ZONEDDATA, "decel summed @uptime(%u) with loffset", sub->curUpTime);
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
                        tempMileage += (speed / 3.6 * 0.001 * 0.2 * 10.0);      //0.1km
                        //log_o(LOG_ZONEDDATA, "lostTimes(%u)", lostFlag);
                        if(lostFlag == 5)
                        {
                            decelFlag = 0, lostFlag = 0, braTick = 0, llastSpeed = 0, lastSpeed = 0;
                            startSpeed = 0, averDec = 0, sumDec = 0, t = 0, tempMileage = 0, braSig = 0, lastDec = 0;
                            memset(tempmileage5, 0, sizeof(tempmileage5));
                            memset(temptimes5, 0, sizeof(temptimes5));
                            memset(temptimeLen5, 0, sizeof(temptimeLen5));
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
                //log_o(LOG_ZONEDDATA, "not braking signal");
                for(ii = 0; ii < SPEED_ZONES; ii++)
                {
                    for(jj = 0; jj < DECEL_ZONES; jj++)
                    {
                        if(jj == 0)
                        {
                            if((startSpeed > subobj5.thresholds5[ii]) && (startSpeed <= subobj5.thresholds5[ii + 1]) && (averDec >= subobj5.thresholds15[jj]) && (averDec <= subobj5.thresholds15[jj + 1]))
                            {
                                tempmileage5[ii][jj] += tempMileage;
                                temptimes5[ii][jj] += 1;
                                temptimeLen5[ii][jj] += 0.2 * t;
                                //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, tempmileage5[ii][jj]);
                                break;
                            }
                        }
                        else
                        {
                            if((startSpeed > subobj5.thresholds5[ii]) && (startSpeed <= subobj5.thresholds5[ii + 1]) && (averDec > subobj5.thresholds15[jj]) && (averDec <= subobj5.thresholds15[jj + 1]))
                            {
                                tempmileage5[ii][jj] += tempMileage;
                                temptimes5[ii][jj] += 1;
                                temptimeLen5[ii][jj] += 0.2 * t;
                                //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, tempmileage5[ii][jj]);
                                break;
                            }
                        }
                    }
                }
                for(ii = 0; ii < SPEED_ZONES; ii++)
                {
                    for(jj = 0; jj < DECEL_ZONES; jj++)
                    {
                        subobj5.mileage5[ii][jj] += tempmileage5[ii][jj]; 
                        subobj5.times5[ii][jj] += temptimes5[ii][jj];
                        subobj5.timeLen5[ii][jj] += temptimeLen5[ii][jj]; 
                    }
                }
                decelFlag = 0, lostFlag = 0, braTick = 0, llastSpeed = 0, lastSpeed = 0;
                startSpeed = 0, averDec = 0, sumDec = 0, t = 0, tempMileage = 0, braSig = 0, lastDec = 0;
                memset(tempmileage5, 0, sizeof(tempmileage5));
                memset(temptimes5, 0, sizeof(temptimes5));
                memset(temptimeLen5, 0, sizeof(temptimeLen5));
            }
        }
        if(tick % (subobj5.samplePeriod * 10) == 0)
            tick = 0;
    }

    return;
}

static void split_decel(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    DECEL * sub = (DECEL *)zd->part;
    static char printbuf[1024 * 64];
    char tempbuf[256];
    unsigned int ii,jj;
    
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "decel not started");
        return;
    }
    if(state == VEHICLE_READY)
    {
        if(decelFlag == 1)
        {
            unsigned int ii,jj;
            for(ii = 0; ii < SPEED_ZONES; ii++)
            {
                for(jj = 0; jj < DECEL_ZONES; jj++)
                {
                    if(jj == 0)
                    {
                        if((startSpeed > subobj5.thresholds5[ii]) && (startSpeed <= subobj5.thresholds5[ii + 1]) && (averDec >= subobj5.thresholds15[jj]) && (averDec <= subobj5.thresholds15[jj + 1]))
                        {
                            tempmileage5[ii][jj] += tempMileage;
                            temptimes5[ii][jj] += 1;
                            temptimeLen5[ii][jj] += 0.2 * t;
                            //log_o(LOG_ZONEDDATA, "mileage(%f)", tempmileage5[ii][jj]);
                            break;
                        }
                    }
                    else
                    {
                        if((startSpeed > subobj5.thresholds5[ii]) && (startSpeed <= subobj5.thresholds5[ii + 1]) && (averDec > subobj5.thresholds15[jj]) && (averDec <= subobj5.thresholds15[jj + 1]))
                        {
                            tempmileage5[ii][jj] += tempMileage;
                            temptimes5[ii][jj] += 1;
                            temptimeLen5[ii][jj] += 0.2 * t;
                            //log_o(LOG_ZONEDDATA, "mileage(%f)", tempmileage5[ii][jj]);
                            break;
                        }
                    }
                }
            }
            for(ii = 0; ii < SPEED_ZONES; ii++)
            {
                for(jj = 0; jj < DECEL_ZONES; jj++)
                {
                    subobj5.mileage5[ii][jj] += tempmileage5[ii][jj]; 
                    subobj5.times5[ii][jj] += temptimes5[ii][jj];
                    subobj5.timeLen5[ii][jj] += temptimeLen5[ii][jj]; 
                }
            }
        }
        // flush current statistic data into file
        memset(printbuf, 0, sizeof(printbuf));
        for(ii = 0; ii < SPEED_ZONES; ii++)
        { 
            for(jj = 0; jj < DECEL_ZONES; jj++)
            {
                if(sub->mileage5[ii][jj] || sub->times5[ii][jj] || sub->timeLen5[ii][jj])
                {
                    memset(tempbuf, 0, sizeof(tempbuf));
                    sprintf(tempbuf, "{\"type\":\"DECEL\",\"mileage\":%f,\"times\":%u,\"timeLen\":%f,\"x\":%u,\"y\":%u}", sub->mileage5[ii][jj], sub->times5[ii][jj], sub->timeLen5[ii][jj], ii, jj);
                    strcat(printbuf, tempbuf);
                    strcat(printbuf, ",\n");
                }
            }
        }
        zd->save((unsigned char *)printbuf, strlen(printbuf));
        // refresh for a new start
        memset(&sub->startUpTime, 0, sizeof(ACCEL) - FIELD_OFFSET(ACCEL, startUpTime));    
        sub->started = 1;
        decelFlag = 0, lostFlag = 0, braTick = 0, llastSpeed = 0, lastSpeed = 0;
        startSpeed = 0, averDec = 0, sumDec = 0, t = 0, tempMileage = 0, braSig = 0, lastDec = 0;
        memset(tempmileage5, 0, sizeof(tempmileage5));
        memset(temptimes5, 0, sizeof(temptimes5));
        memset(temptimeLen5, 0, sizeof(temptimeLen5));
        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;
        log_o(LOG_ZONEDDATA, "decel splited at(%u)", sub->startUpTime);
    }
    return;
}

#if 1
static unsigned int aggr_decel(ZONEDDATA * zd, AGGR_EVT evt, char * str, unsigned int * len)
{
    static unsigned int mileage[SPEED_ZONES][DECEL_ZONES];
    static unsigned int times[SPEED_ZONES][DECEL_ZONES];
    static unsigned int timeLen[SPEED_ZONES][DECEL_ZONES];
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
            
            if(strstr(localbuf, "\"DECEL\""))
            {
                unsigned int x = get_x(localbuf);
                unsigned int y = get_y(localbuf);
                
                //log_o(LOG_ZONEDDATA, " x(%u) (%s)", x, localbuf);
                if(x < SPEED_ZONES && y < DECEL_ZONES)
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
                for(jj = 0; jj < DECEL_ZONES; jj++)
                {
                    if(mileage[ii][jj] || times[ii][jj] || timeLen[ii][jj])
                    {
                        memset(localbuf, 0, sizeof(localbuf));
                        sprintf(localbuf, "{\"type\":\"DECEL\",\"mileage\":%u,\"times\":%u,\"timeLen\":%u,\"x\":%u,\"y\":%u},\n", mileage[ii][jj], times[ii][jj], timeLen[ii][jj], ii, jj);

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

ZONEDDATA * zd_get_decel(void)
{
    unsigned int thresholds5[SPEED_ZONES + 1] = {0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120, 0xff};
    float thresholds15[DECEL_ZONES + 1] = {0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0, 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 1.7, 1.8, 1.9, 2.0, 0xff};
    
    memset(&obj, 0, sizeof(obj));
    memset(&subobj5, 0, sizeof(subobj5));

    obj.start = (ZD_START)&start_decel;
    obj.stop  = (ZD_STOP)&stop_decel;
    obj.tick  = (ZD_TICK)&tick_decel;
    obj.split = (ZD_SPLIT)&split_decel;
    obj.aggr =  (ZD_AGGR)&aggr_decel;
    obj.name = "decel";
    obj.part = &subobj5;
    obj.inited = 1;
    
    subobj5.samplePeriod = ONE_SEC / 5;
    subobj5.leftTolerance = 5;
    subobj5.rightTolerance = 5; /* 100 milliseconds */

    memcpy(subobj5.thresholds5, thresholds5, sizeof(thresholds5));
    memcpy(subobj5.thresholds15, thresholds15, sizeof(thresholds15));
    
    return &obj;
}

