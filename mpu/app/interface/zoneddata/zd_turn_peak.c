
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
static TURN_PEAK subobj8;
static unsigned int tick;
//static unsigned int voltt; /* time tag of the last reception of this signal */
//static unsigned int curtt; /* time tag of the last reception of this signal */
static unsigned int spdtt; /* time tag of the last reception of this signal */
static unsigned int turtt; /* time tag of the last reception of this signal */
static unsigned int dirtt;
static unsigned int t, turnFlag, lostFlag;
static float startSpeed, tempMileage;
static int lastTurnAngle, peakAngle, pFlag;


static unsigned int signal_on_time(ZONEDDATA * zd)
{
    TURN_PEAK * sub = (TURN_PEAK *)zd->part;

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

static void start_turn_peak(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    TURN_PEAK * sub = (TURN_PEAK *)zd->part;

    if(state == VEHICLE_READY)
    {
        if(sub->started)
        {
            log_e(LOG_ZONEDDATA, "turn_peak repetitive start");
            return;
        }

        memset(&sub->startUpTime, 0, sizeof(TURN_PEAK) - FIELD_OFFSET(TURN_PEAK, startUpTime));    
        sub->started = 1;
        t = 0, turnFlag = 0, lostFlag = 0, lastTurnAngle = 0, startSpeed = 0, peakAngle = 0, pFlag = 0, tempMileage = 0;

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;

        log_o(LOG_ZONEDDATA, "turn_peak started at(%u)", sub->startUpTime);
    }
    
    return;
}


static unsigned int stop_turn_peak(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    TURN_PEAK * sub = (TURN_PEAK *)zd->part;
    static char printbuf[1024 * 64];
    char tempbuf[256];
    unsigned int ii,jj;
    
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "turn_peak not started");
        return 0;
    }
    if(turnFlag == 1)
    {
        unsigned int ii,jj;
        //log_o(LOG_ZONEDDATA, "startspeed(%f) peakangle(%d)", startSpeed, peakAngle);
        for(ii = 0; ii < SPEED_ZONES; ii++)
        {
            for(jj = 0; jj < TURNANGLEPEAK_ZONES; jj++)
            {
                if(peakAngle <= (-20))
                {
                    if((startSpeed > subobj8.thresholds8[ii]) && (startSpeed <= subobj8.thresholds8[ii + 1]) && (peakAngle > subobj8.thresholds18[jj]) && (peakAngle <= subobj8.thresholds18[jj + 1]))
                    {
                        subobj8.times8[ii][jj] += 1;
                        subobj8.timeLen8[ii][jj] += 0.2 * t;
                        subobj8.mileage8[ii][jj] += tempMileage;
                        //log_o(LOG_ZONEDDATA, "mileage[%d][%d]", ii, jj);
                        //log_o(LOG_ZONEDDATA, "mileage(%f) times(%u) timelen(%f)", subobj8.mileage8[ii][jj], subobj8.times8[ii][jj], subobj8.timeLen8[ii][jj]);
                        break;
                    }
                }
                if(peakAngle >= 20)
                {
                    if((startSpeed > subobj8.thresholds8[ii]) && (startSpeed <= subobj8.thresholds8[ii + 1]) && (peakAngle >= subobj8.thresholds18[jj]) && (peakAngle < subobj8.thresholds18[jj + 1]))
                    {
                        subobj8.times8[ii][jj] += 1;
                        subobj8.timeLen8[ii][jj] += 0.2 * t;
                        subobj8.mileage8[ii][jj] += tempMileage;
                        //log_o(LOG_ZONEDDATA, "mileage[%d][%d]", ii, jj);
                        //log_o(LOG_ZONEDDATA, "mileage(%f) times(%u) timelen(%f)", subobj8.mileage8[ii][jj], subobj8.times8[ii][jj], subobj8.timeLen8[ii][jj]);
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
        for(jj = 0; jj < TURNANGLEPEAK_ZONES; jj++)
        {
            if(sub->mileage8[ii][jj] || sub->times8[ii][jj] || sub->timeLen8[ii][jj])
            {
                memset(tempbuf, 0, sizeof(tempbuf));
                sprintf(tempbuf, "{\"type\":\"TURN_PEAK\",\"mileage\":%f,\"times\":%u,\"timeLen\":%f,\"x\":%u,\"y\":%u}", (sub->mileage8[ii][jj]), sub->times8[ii][jj], (sub->timeLen8[ii][jj]), ii, jj);
                strcat(printbuf, tempbuf);
                strcat(printbuf, ",\n");
            }
        }
    }
    // save to local file
    zd->save((unsigned char *)printbuf, strlen(printbuf));

    t = 0, turnFlag = 0, lostFlag = 0, lastTurnAngle = 0, startSpeed = 0, peakAngle = 0, pFlag = 0, tempMileage = 0;
    sub->stopUpTime = zd_get_uptime();
    log_o(LOG_ZONEDDATA, "turn_peak stopped at(%u)", sub->startUpTime);
    sub->started = 0;
    return 0;
}


static void tick_turn_peak(ZONEDDATA * zd, VEHIWORK_STATE state, unsigned int tc)
{
    TURN_PEAK * sub = (TURN_PEAK *)zd->part;
    unsigned int carType;
    carType = zd_turn_car_type();
    
    if(!sub->started)
    {
        return;
    }
    if( ((tick += tc) % (subobj8.samplePeriod * 10) == 0) || (sub->waitmore && (++sub->waittick <= sub->rightTolerance)) )
    {
        float radian = zd_get_steeAngle(&turtt);
        float speed = zd_get_speed(&spdtt);
        float direction = zd_get_turnDirection(&dirtt);
        int turnAngle = 0;
        int averAngle2 = 0, averAngle2Valid = 0;
        
        if(carType == 1)
        {
            turnAngle = (int)(radian * (180 / 3.1415926) + 0.5);
        }
        if(carType == 2)
        {
            if(radian >= 0)
            {
                turnAngle = (int)(radian + 0.5);
            }
            else
                turnAngle = (int)(radian - 0.5);
        }
        if(carType == 3)
        {
            if(direction == 0)
            {
                turnAngle = (int)(radian + 0.5);
            }
            if(direction == 1)
            {
                turnAngle = -(int)(radian + 0.5);
            }
        }
        //log_o(LOG_ZONEDDATA, "radian(%f) turtt(%u) speed(%f) spdtt(%u)", radian, turtt, speed, spdtt);
        //log_o(LOG_ZONEDDATA, "turnAngle(%d)", turnAngle);

        if(signal_on_time(zd))
        {
            lostFlag = 0;
            
            if(lastTurnAngle || (1 == turnFlag))
            {
                averAngle2 = (turnAngle + lastTurnAngle) / 2;
            }
            //log_o(LOG_ZONEDDATA, "radian(%f) turtt(%u) speed(%f) spdtt(%u)", radian, turtt, speed, spdtt);
            //log_o(LOG_ZONEDDATA, "turnAngle(%d)", turnAngle);
            //log_o(LOG_ZONEDDATA, "averAngle2(%d)", averAngle2);
            lastTurnAngle = turnAngle;
            if(speed >= 30 && ABS1(turnAngle) >= 20 && turnFlag == 0)
            {
                startSpeed = speed;
                turnFlag = 1;
            }
            if(turnFlag == 1)
            {
                if(turnAngle == peakAngle && peakAngle != 0)
                {
                    pFlag = 1;
                }
                if(ABS1(turnAngle) > ABS1(peakAngle))
                {
                    peakAngle = turnAngle;
                    pFlag = 0;
                }
                if(ABS1(turnAngle) < ABS1(peakAngle))
                {
                    pFlag = 2;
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
            //log_o(LOG_ZONEDDATA, "startSpeed(%f) peakAngle(%d) t(%f) tempMileage(%f)", startSpeed, peakAngle, t, tempMileage);
            if(turnFlag == 1 && averAngle2Valid && ABS1(averAngle2) <= 10)
            {
                unsigned int ii,jj;
                for(ii = 0; ii < SPEED_ZONES; ii++)
                {
                    for(jj = 0; jj < TURNANGLEPEAK_ZONES; jj++)
                    {
                        if(peakAngle <= (-20))
                        {
                            if((startSpeed > subobj8.thresholds8[ii]) && (startSpeed <= subobj8.thresholds8[ii + 1]) && (peakAngle > subobj8.thresholds18[jj]) && (peakAngle <= subobj8.thresholds18[jj + 1]))
                            {
                                subobj8.times8[ii][jj] += 1;
                                subobj8.timeLen8[ii][jj] += 0.2 * t;
                                subobj8.mileage8[ii][jj] += tempMileage;
                                break;
                            }
                        }
                        if(peakAngle >= 20)
                        {
                            if((startSpeed > subobj8.thresholds8[ii]) && (startSpeed <= subobj8.thresholds8[ii + 1]) && (peakAngle >= subobj8.thresholds18[jj]) && (peakAngle < subobj8.thresholds18[jj + 1]))
                            {
                                subobj8.times8[ii][jj] += 1;
                                subobj8.timeLen8[ii][jj] += 0.2 * t;
                                subobj8.mileage8[ii][jj] += tempMileage;
                                break;
                            }
                        }
                    }
                }
                t = 0, turnFlag = 0, lostFlag = 0, lastTurnAngle = 0, startSpeed = 0, peakAngle = 0, pFlag = 0, tempMileage = 0;
            }

            if(sub->waitmore)
            {
                sub->curUpTime = sub->curUpTime1;
                log_i(LOG_ZONEDDATA, "turn_peak summed @uptime(%u) with roffset(%u)", sub->curUpTime, sub->waittick);
            }
            else
            {
                sub->curUpTime = zd_get_uptime();
                log_i(LOG_ZONEDDATA, "turn_peak summed @uptime(%u) with loffset", sub->curUpTime);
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

                if(turnFlag == 1)
                {
                    lostFlag++;
                    if(lostFlag == 5)
                    {
                        t = 0, turnFlag = 0, lostFlag = 0, lastTurnAngle = 0, startSpeed = 0, peakAngle = 0, pFlag = 0, tempMileage = 0;
                    }
                }
            }
            else
            {
                // do nothing
            }

        }
        if(tick % (subobj8.samplePeriod * 10) == 0)
            tick = 0;
    } 
    return;
}


static void split_turn_peak(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    TURN_PEAK * sub = (TURN_PEAK *)zd->part;
    static char printbuf[1024 * 64];
    char tempbuf[256];
    unsigned int ii,jj;
    
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "turn_peak not started");
        return;
    }
    
    if(state == VEHICLE_READY)
    {
        if(turnFlag == 1)
        {
            unsigned int ii,jj;
            for(ii = 0; ii < SPEED_ZONES; ii++)
            {
                for(jj = 0; jj < TURNANGLEPEAK_ZONES; jj++)
                {
                    if(peakAngle <= (-20))
                    {
                        if((startSpeed > subobj8.thresholds8[ii]) && (startSpeed <= subobj8.thresholds8[ii + 1]) && (peakAngle > subobj8.thresholds18[jj]) && (peakAngle <= subobj8.thresholds18[jj + 1]))
                        {
                            subobj8.times8[ii][jj] += 1;
                            subobj8.timeLen8[ii][jj] += 0.2 * t;
                            subobj8.mileage8[ii][jj] += tempMileage;
                            break;
                        }
                    }
                    if(peakAngle >= 20)
                    {
                        if((startSpeed > subobj8.thresholds8[ii]) && (startSpeed <= subobj8.thresholds8[ii + 1]) && (peakAngle >= subobj8.thresholds18[jj]) && (peakAngle < subobj8.thresholds18[jj + 1]))
                        {
                            subobj8.times8[ii][jj] += 1;
                            subobj8.timeLen8[ii][jj] += 0.2 * t;
                            subobj8.mileage8[ii][jj] += tempMileage;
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
            for(jj = 0; jj < TURNANGLEPEAK_ZONES; jj++)
            {
                if(sub->mileage8[ii][jj] || sub->times8[ii][jj] || sub->timeLen8[ii][jj])
                {
                    memset(tempbuf, 0, sizeof(tempbuf));
                    sprintf(tempbuf, "{\"type\":\"TURN_PEAK\",\"mileage\":%f,\"times\":%u,\"timeLen\":%f,\"x\":%u,\"y\":%u}", (sub->mileage8[ii][jj]), sub->times8[ii][jj], (sub->timeLen8[ii][jj]), ii, jj);
                    strcat(printbuf, tempbuf);
                    strcat(printbuf, ",\n");
                }
            }
        }
        
        zd->save((unsigned char *)printbuf, strlen(printbuf));

        // refresh for a new start
        memset(&sub->startUpTime, 0, sizeof(TURN_PEAK) - FIELD_OFFSET(TURN_PEAK, startUpTime));    
        sub->started = 1;
        t = 0, turnFlag = 0, lostFlag = 0, lastTurnAngle = 0, startSpeed = 0, peakAngle = 0, pFlag = 0, tempMileage = 0;
        
        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;

        log_o(LOG_ZONEDDATA, "turn_peak splited at(%u)", sub->startUpTime);
    }
    return;
}

#if 1
static unsigned int aggr_turn_peak(ZONEDDATA * zd, AGGR_EVT evt, char * str, unsigned int * len)
{
    static unsigned int mileage[SPEED_ZONES][TURNANGLEPEAK_ZONES];
    static unsigned int times[SPEED_ZONES][TURNANGLEPEAK_ZONES];
    static unsigned int timeLen[SPEED_ZONES][TURNANGLEPEAK_ZONES];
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
            
            if(strstr(localbuf, "\"TURN_PEAK\""))
            {
                unsigned int x = get_x(localbuf);
                unsigned int y = get_y(localbuf);
                
                //log_o(LOG_ZONEDDATA, " x(%u) (%s)", x, localbuf);
                if(x < SPEED_ZONES && y < TURNANGLEPEAK_ZONES)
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
                for(jj = 0; jj < TURNANGLEPEAK_ZONES; jj++)
                {
                    if(mileage[ii][jj] || times[ii][jj] || timeLen[ii][jj])
                    {
                        memset(localbuf, 0, sizeof(localbuf));
                        sprintf(localbuf, "{\"type\":\"TURN_PEAK\",\"mileage\":%u,\"times\":%u,\"timeLen\":%u,\"x\":%u,\"y\":%u},\n", mileage[ii][jj], times[ii][jj], timeLen[ii][jj], ii, jj);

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

ZONEDDATA * zd_get_turn_peak(void)
{
    unsigned int thresholds8[SPEED_ZONES + 1] = {0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120, 0xffff};
    unsigned int thresholds18[TURNANGLEPEAK_ZONES + 1] = {-0xffff, -180, -160, -140, -120, -100, -80, -60, -40, 20, 40, 60, 80, 100, 120, 140, 160, 180, 0xffff};
    
    memset(&obj, 0, sizeof(obj));
    memset(&subobj8, 0, sizeof(subobj8));
    
    obj.start = (ZD_START)&start_turn_peak;
    obj.stop  = (ZD_STOP)&stop_turn_peak;
    obj.tick  = (ZD_TICK)&tick_turn_peak;
    obj.split = (ZD_SPLIT)&split_turn_peak;
    obj.aggr =  (ZD_AGGR)&aggr_turn_peak;
    obj.name = "turn_peak";
    obj.part = &subobj8;
    obj.inited = 1;
    
    subobj8.samplePeriod = ONE_SEC / 5;
    subobj8.leftTolerance = 5;
    subobj8.rightTolerance = 5; /* 100 milliseconds */
    memcpy(subobj8.thresholds8, thresholds8, sizeof(thresholds8));
    memcpy(subobj8.thresholds18, thresholds18, sizeof(thresholds18));
    
    return &obj;
}

