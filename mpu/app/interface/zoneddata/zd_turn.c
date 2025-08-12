
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>

#include "log_038.h"
#include "zd.h"
#include "cfg_api.h"
#include "udef_cfg_api.h"

static ZONEDDATA  obj;
static TURN subobj7;
static unsigned int tick;
//static unsigned int voltt; /* time tag of the last reception of this signal */
//static unsigned int curtt; /* time tag of the last reception of this signal */
static unsigned int spdtt; /* time tag of the last reception of this signal */
static unsigned int turtt; /* time tag of the last reception of this signal */
static unsigned int dirtt;
float tempmileage7[SPEED_ZONES][TURNANGLE_ZONES];
unsigned int temptimes7[SPEED_ZONES][TURNANGLE_ZONES];
float temptimeLen7[SPEED_ZONES][TURNANGLE_ZONES];
static unsigned int tt, turnFlag, lostFlag;
static float startSpeed, tempmileage;
static int lastTurnAngle, averAng, sumAngle;

static unsigned int signal_on_time(ZONEDDATA * zd)
{
    TURN * sub = (TURN *)zd->part;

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
            //printf(" [turn] mileage(%s) val(%f)", valstr, val);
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

static void start_turn(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    TURN * sub = (TURN *)zd->part;

    if(state == VEHICLE_READY)
    {
        if(sub->started)
        {
            log_e(LOG_ZONEDDATA, "turn repetitive start");
            return;
        }

        memset(&sub->startUpTime, 0, sizeof(TURN) - FIELD_OFFSET(TURN, startUpTime));    
        sub->started = 1;
        tt = 0, turnFlag = 0, sumAngle = 0, lostFlag = 0, lastTurnAngle = 0, tempmileage = 0, averAng = 0, startSpeed = 0;
        memset(tempmileage7, 0, sizeof(tempmileage7));
        memset(temptimes7, 0, sizeof(temptimes7));
        memset(temptimeLen7, 0, sizeof(temptimeLen7));

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;

        log_o(LOG_ZONEDDATA, "turn started at(%u)", sub->startUpTime);
    }
    
    return;
}

static unsigned int stop_turn(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    TURN * sub = (TURN *)zd->part;
    static char printbuf[1024 * 64];
    char tempbuf[256];
    unsigned int ii,jj;
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "turn not started");
        return 0;
    }
    
    //log_o(LOG_ZONEDDATA, "turnFlag(%u)", turnFlag);
    if(turnFlag == 1)
    {
        unsigned int ii,jj;
        //log_o(LOG_ZONEDDATA, "startspeed(%f) averAng(%d)", startSpeed, averAng);
        for(ii = 0; ii < SPEED_ZONES; ii++)
        {
            for(jj = 0; jj < TURNANGLE_ZONES; jj++)
            {
                if(averAng <= (-10))
                {
                    if((startSpeed > subobj7.thresholds7[ii]) && (startSpeed <= subobj7.thresholds7[ii + 1]) && (averAng > subobj7.thresholds17[jj]) && (averAng <= subobj7.thresholds17[jj + 1]))
                    {
                        tempmileage7[ii][jj] += tempmileage;
                        temptimes7[ii][jj] += 1;
                        temptimeLen7[ii][jj] += 0.2 * tt;
                        //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, tempmileage7[ii][jj]);
                        break;
                    }
                }
                if(averAng >= 10)
                {
                    if((startSpeed > subobj7.thresholds7[ii]) && (startSpeed <= subobj7.thresholds7[ii + 1]) && (averAng >= subobj7.thresholds17[jj]) && (averAng < subobj7.thresholds17[jj + 1]))
                    {
                        tempmileage7[ii][jj] += tempmileage;
                        temptimes7[ii][jj] += 1;
                        temptimeLen7[ii][jj] += 0.2 * tt;
                        //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, tempmileage7[ii][jj]);
                        break;
                    }
                }
            }
        }
        for(ii = 0; ii < SPEED_ZONES; ii++)
        {
            for(jj = 0; jj < TURNANGLE_ZONES; jj++)
            {
                subobj7.mileage7[ii][jj] += tempmileage7[ii][jj]; 
                subobj7.times7[ii][jj] += temptimes7[ii][jj];
                subobj7.timeLen7[ii][jj] += temptimeLen7[ii][jj]; 
            }
        }
    }
    // format into json format
    memset(printbuf, 0, sizeof(printbuf));
    for(ii = 0; ii < SPEED_ZONES; ii++)
    {
        for(jj = 0; jj < TURNANGLE_ZONES; jj++)
        {
            if(sub->mileage7[ii][jj] || sub->times7[ii][jj] || sub->timeLen7[ii][jj])
            {
                memset(tempbuf, 0, sizeof(tempbuf));
                sprintf(tempbuf, "{\"type\":\"TURN\",\"mileage\":%f,\"times\":%u,\"timeLen\":%f,\"x\":%u,\"y\":%u}", sub->mileage7[ii][jj], sub->times7[ii][jj],sub->timeLen7[ii][jj], ii, jj);
                strcat(printbuf, tempbuf);
                strcat(printbuf, ",\n");
            }
        }
    }
    // save to local file
    zd->save((unsigned char *)printbuf, strlen(printbuf));
    tt = 0, turnFlag = 0, sumAngle = 0, lostFlag = 0, lastTurnAngle = 0, tempmileage = 0, averAng = 0, startSpeed = 0;
    memset(tempmileage7, 0, sizeof(tempmileage7));
    memset(temptimes7, 0, sizeof(temptimes7));
    memset(temptimeLen7, 0, sizeof(temptimeLen7));
    sub->stopUpTime = zd_get_uptime();
    log_o(LOG_ZONEDDATA, "turn stopped at(%u)", sub->startUpTime);
    sub->started = 0;
    return 0;
}

unsigned int zd_turn_car_type(void)
{
    char dbcpath[256 + 1] = {0};
    unsigned int length = 256;

#ifdef FOTON_AUTO_REG
    if (0 == cfg_get_eol_para(EOL_CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#else
    if (0 == cfg_get_para(CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#endif
    {
        if((strstr(dbcpath, "[0]") != 0) || (strstr(dbcpath, "[3]") != 0)) 
        {
            return 1;
        }
        if((strstr(dbcpath, "[1]") != 0) || (strstr(dbcpath, "[2]") != 0) || (strstr(dbcpath, "[4]") != 0)) 
        {
            return 2;
        }
        if(strstr(dbcpath, "[6]") != 0) 
        {
            return 3;
        }
    }
    return 0;
}

static void tick_turn(ZONEDDATA * zd, VEHIWORK_STATE state, unsigned int tc)
{
    TURN * sub = (TURN *)zd->part;
    unsigned int carType;
    carType = zd_turn_car_type();
    //log_o(LOG_ZONEDDATA, "carType(%u)", carType);
    if(!sub->started)
    {
        return;
    }
    if( ( (tick += tc) % (subobj7.samplePeriod * 10) == 0 ) || ( sub->waitmore && (++sub->waittick <= sub->rightTolerance) ) )
    {
        float radian = zd_get_steeAngle(&turtt);
        float speed = zd_get_speed(&spdtt);
        float direction = zd_get_turnDirection(&dirtt);
        int averAngle2 = 0, averAngle2Valid = 0;
        int turnAngle = 0;
        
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
        
        if(signal_on_time(zd))
        {
            lostFlag = 0;
            if(lastTurnAngle || (1 == turnFlag))
            {
                averAngle2 = (turnAngle + lastTurnAngle) / 2;
                averAngle2Valid = 1;
            }

            //log_o(LOG_ZONEDDATA, "radian(%f) speed(%f) turnAngle(%d) averAngle2(%d) turnFlag(%u) lastTurnAngle(%d)", radian, speed, turnAngle, averAngle2, turnFlag, lastTurnAngle );
            //log_o(LOG_ZONEDDATA, "carType(%u)", carType);
            lastTurnAngle = turnAngle;
            if(speed >= 30 && ABS1(turnAngle) >= 20 && turnFlag == 0)
            {
                startSpeed = speed;
                turnFlag = 1;
            }
            if(turnFlag == 1)
            {
                //unsigned int ii,jj;
                tt = tt + 1;
                sumAngle += turnAngle;
                if(tt)
                {
                    averAng = (int)((sumAngle) / (int)tt);
                }
                //log_o(LOG_ZONEDDATA, "sumAngle(%d) t(%u) averAng(%d)", sumAngle, tt, averAng);
                tempmileage += (speed / 3.6 * 0.001 * 0.2 * 10.0);      //0.1km
            }
            
            //log_o(LOG_ZONEDDATA, "averAngle2(%d)", averAngle2);
            if(turnFlag == 1 && averAngle2Valid && ABS1(averAngle2) <= 10)
            {
                unsigned int ii,jj;
                for(ii = 0; ii < SPEED_ZONES; ii++)
                {
                    for(jj = 0; jj < TURNANGLE_ZONES; jj++)
                    {
                        if(averAng <= (-10))
                        {
                            if((startSpeed > subobj7.thresholds7[ii]) && (startSpeed <= subobj7.thresholds7[ii + 1]) && (averAng > subobj7.thresholds17[jj]) && (averAng <= subobj7.thresholds17[jj + 1]))
                            {
                                tempmileage7[ii][jj] += tempmileage;
                                temptimes7[ii][jj] += 1;
                                temptimeLen7[ii][jj] += 0.2 * tt;
                                //log_o(LOG_ZONEDDATA, "averAng(%d) mileage[%d][%d] mileage(%f)", averAng, ii, jj, tempmileage7[ii][jj]);
                                break;
                            }
                        }
                        if(averAng >= 10)
                        {
                            if((startSpeed > subobj7.thresholds7[ii]) && (startSpeed <= subobj7.thresholds7[ii + 1]) && (averAng >= subobj7.thresholds17[jj]) && (averAng < subobj7.thresholds17[jj + 1]))
                            {
                                tempmileage7[ii][jj] += tempmileage;
                                temptimes7[ii][jj] += 1;
                                temptimeLen7[ii][jj] += 0.2 * tt;
                                //log_o(LOG_ZONEDDATA, "averAng(%d) mileage[%d][%d] mileage(%f)", averAng, ii, jj, tempmileage7[ii][jj]);
                                break;
                            }
                        }
                    }
                }
                for(ii = 0; ii < SPEED_ZONES; ii++)
                {
                    for(jj = 0; jj < TURNANGLE_ZONES; jj++)
                    {
                        subobj7.mileage7[ii][jj] += tempmileage7[ii][jj]; 
                        subobj7.times7[ii][jj] += temptimes7[ii][jj];
                        subobj7.timeLen7[ii][jj] += temptimeLen7[ii][jj]; 
                    }
                }
                memset(tempmileage7, 0, sizeof(tempmileage7));
                memset(temptimes7, 0, sizeof(temptimes7));
                memset(temptimeLen7, 0, sizeof(temptimeLen7));
                tt = 0, turnFlag = 0, sumAngle = 0, lostFlag = 0, lastTurnAngle = 0, tempmileage = 0, averAng = 0, startSpeed = 0;
            }
            if(sub->waitmore)
            {
                sub->curUpTime = sub->curUpTime1;
                log_i(LOG_ZONEDDATA, "turn summed @uptime(%u) with roffset(%u)", sub->curUpTime, sub->waittick);
            }
            else
            {
                sub->curUpTime = zd_get_uptime();
                log_i(LOG_ZONEDDATA, "turn summed @uptime(%u) with loffset", sub->curUpTime);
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
                    #if 0
                    if(turnAngle)
                    {
                        tt = tt + 1;
                        sumAngle += ABS1(turnAngle);
                    }
                    #endif
                    //log_o(LOG_ZONEDDATA, "lostflag(%u)", lostFlag);
                    if(lostFlag == 5)
                    {
                        tt = 0, turnFlag = 0, sumAngle = 0, lostFlag = 0, lastTurnAngle = 0, tempmileage = 0, averAng = 0, startSpeed = 0;
                        memset(tempmileage7, 0, sizeof(tempmileage7));
                        memset(temptimes7, 0, sizeof(temptimes7));
                        memset(temptimeLen7, 0, sizeof(temptimeLen7));
                    }
                }
            }
            else
            {
                // do nothing
            }
        }
        if(tick % (subobj7.samplePeriod * 10) == 0)
            tick = 0;
    } 
    return;
}

static void split_turn(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    TURN * sub = (TURN *)zd->part;
    static char printbuf[1024 * 64];
    char tempbuf[256];
    unsigned int ii,jj;
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "turn not started");
        return;
    }
    if(state == VEHICLE_READY)
    {
        if(turnFlag == 1)
        {
            unsigned int ii,jj;
            for(ii = 0; ii < SPEED_ZONES; ii++)
            {
                for(jj = 0; jj < TURNANGLE_ZONES; jj++)
                {
                    if(averAng <= (-10))
                    {
                        if((startSpeed > subobj7.thresholds7[ii]) && (startSpeed <= subobj7.thresholds7[ii + 1]) && (averAng > subobj7.thresholds17[jj]) && (averAng <= subobj7.thresholds17[jj + 1]))
                        {
                            tempmileage7[ii][jj] += tempmileage;
                            temptimes7[ii][jj] += 1;
                            temptimeLen7[ii][jj] += 0.2 * tt;
                            break;
                        }
                    }
                    if(averAng >= 10)
                    {
                        if((startSpeed > subobj7.thresholds7[ii]) && (startSpeed <= subobj7.thresholds7[ii + 1]) && (averAng >= subobj7.thresholds17[jj]) && (averAng < subobj7.thresholds17[jj + 1]))
                        {
                            tempmileage7[ii][jj] += tempmileage;
                            temptimes7[ii][jj] += 1;
                            temptimeLen7[ii][jj] += 0.2 * tt;
                            break;
                        }
                    }
                }
            }
            for(ii = 0; ii < SPEED_ZONES; ii++)
            {
                for(jj = 0; jj < TURNANGLE_ZONES; jj++)
                {
                    subobj7.mileage7[ii][jj] += tempmileage7[ii][jj]; 
                    subobj7.times7[ii][jj] += temptimes7[ii][jj];
                    subobj7.timeLen7[ii][jj] += temptimeLen7[ii][jj]; 
                }
            }
        }
        // flush current statistic data into file
        memset(printbuf, 0, sizeof(printbuf));
        for(ii = 0; ii < SPEED_ZONES; ii++)
        { 
            for(jj = 0; jj < TURNANGLE_ZONES; jj++)
            {
                if(sub->mileage7[ii][jj] || sub->times7[ii][jj] || sub->timeLen7[ii][jj])
                {
                    memset(tempbuf, 0, sizeof(tempbuf));
                    sprintf(tempbuf, "{\"type\":\"TURN\",\"mileage\":%f,\"times\":%u,\"timeLen\":%f,\"x\":%u,\"y\":%u}", sub->mileage7[ii][jj], sub->times7[ii][jj],sub->timeLen7[ii][jj], ii, jj);
                    strcat(printbuf, tempbuf);
                    strcat(printbuf, ",\n");
                }
            }
        }
        zd->save((unsigned char *)printbuf, strlen(printbuf));
        // refresh for a new start
        memset(&sub->startUpTime, 0, sizeof(TURN) - FIELD_OFFSET(TURN, startUpTime));    
        sub->started = 1;
        tt = 0, turnFlag = 0, sumAngle = 0, lostFlag = 0, lastTurnAngle = 0, tempmileage = 0, averAng = 0, startSpeed = 0;
        memset(tempmileage7, 0, sizeof(tempmileage7));
        memset(temptimes7, 0, sizeof(temptimes7));
        memset(temptimeLen7, 0, sizeof(temptimeLen7));
        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;
        log_o(LOG_ZONEDDATA, "turn splited at(%u)", sub->startUpTime);
    }
    return;
}

#if 1
static unsigned int aggr_turn(ZONEDDATA * zd, AGGR_EVT evt, char * str, unsigned int * len)
{
    static unsigned int mileage[SPEED_ZONES][TURNANGLE_ZONES];
    static unsigned int times[SPEED_ZONES][TURNANGLE_ZONES];
    static unsigned int timeLen[SPEED_ZONES][TURNANGLE_ZONES];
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
            
            if(strstr(localbuf, "\"TURN\""))
            {
                unsigned int x = get_x(localbuf);
                unsigned int y = get_y(localbuf);
                
                //log_o(LOG_ZONEDDATA, " x(%u) (%s)", x, localbuf);
                if(x < SPEED_ZONES && y < TURNANGLE_ZONES)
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
                for(jj = 0; jj < TURNANGLE_ZONES; jj++)
                {
                    if(times[ii][jj] || mileage[ii][jj] || timeLen[ii][jj])
                    {
                        memset(localbuf, 0, sizeof(localbuf));
                        sprintf(localbuf, "{\"type\":\"TURN\",\"mileage\":%u,\"times\":%u,\"timeLen\":%u,\"x\":%u,\"y\":%u},\n", mileage[ii][jj], times[ii][jj], timeLen[ii][jj], ii, jj);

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

ZONEDDATA * zd_get_turn(void)
{
    unsigned int thresholds7[SPEED_ZONES + 1] = {0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120, 0xffff};
    unsigned int thresholds17[TURNANGLE_ZONES + 1] = {-0xffff, -90, -80, -70, -60, -50, -40, -30, -20, 10, 20, 30, 40, 50, 60, 70, 80, 90, 0xffff};

    memset(&obj, 0, sizeof(obj));
    memset(&subobj7, 0, sizeof(subobj7));
    
    obj.start = (ZD_START)&start_turn;
    obj.stop  = (ZD_STOP)&stop_turn;
    obj.tick  = (ZD_TICK)&tick_turn;
    obj.split = (ZD_SPLIT)&split_turn;
    obj.aggr =  (ZD_AGGR)&aggr_turn;
    obj.name = "turn";
    obj.part = &subobj7;
    obj.inited = 1;
    
    subobj7.samplePeriod = ONE_SEC / 5;
    subobj7.leftTolerance = 5;
    subobj7.rightTolerance = 5; /* 100 milliseconds */
    memcpy(subobj7.thresholds7, thresholds7, sizeof(thresholds7));
    memcpy(subobj7.thresholds17, thresholds17, sizeof(thresholds17));
    
    return &obj;
}

