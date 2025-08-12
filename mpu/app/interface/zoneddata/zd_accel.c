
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
static ACCEL subobj3;
static unsigned int tick;
//static unsigned int voltt; /* time tag of the last reception of this signal */
//static unsigned int curtt; /* time tag of the last reception of this signal */
static unsigned int spdtt; /* time tag of the last reception of this signal */
float tempmileage3[SPEED_ZONES][ACCEL_ZONES];
unsigned int temptimes3[SPEED_ZONES][ACCEL_ZONES];
float temptimeLen3[SPEED_ZONES][ACCEL_ZONES];
static unsigned int accelFlag, lostFlag;
static float preSpd0, preSpd1, lastSpeed, startSpeed, averAcc, sumAcc, t, tempMileage1, llastAcc, lastAcc, acc0, acc1, acc2;

static unsigned int signal_on_time(ZONEDDATA * zd)
{
    ACCEL * sub = (ACCEL *)zd->part;

    if(sub->waitmore)
    {
        unsigned int dueTimeMax = sub->curUpTime + sub->samplePeriod * 10 + sub->rightTolerance;
        unsigned int dueTimeMin = sub->curUpTime + sub->samplePeriod * 10 - sub->leftTolerance;
        
        if( spdtt >= dueTimeMin && spdtt <= dueTimeMax )   
        {
            return 1;
        }
    }
    else
    {
        unsigned int nextDueTime = sub->curUpTime + sub->samplePeriod * 10;
        
        if( (spdtt + sub->leftTolerance) >= nextDueTime )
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
            //printf(" [accel] mileage(%s) val(%f)", valstr, val);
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
        if(val)
        {
            //printf("x(%s) val(%u)\n", valstr, val);
        }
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

static void start_accel(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    ACCEL * sub = (ACCEL *)zd->part;

    if(state == VEHICLE_READY)
    {
        if(sub->started)
        {
            log_e(LOG_ZONEDDATA, "accel repetitive start");
            return;
        }

        memset(&sub->startUpTime, 0, sizeof(ACCEL) - FIELD_OFFSET(ACCEL, startUpTime));    
        sub->started = 1;
        accelFlag = 0, lostFlag = 0, preSpd0 = 0, preSpd1 = 0, lastSpeed = 0, startSpeed = 0;
        averAcc = 0, sumAcc = 0, t = 0, tempMileage1 = 0, llastAcc = 0, lastAcc = 0, acc2 = 0, acc1 = 0, acc0 = 0;
        memset(tempmileage3, 0, sizeof(tempmileage3));
        memset(temptimes3, 0, sizeof(temptimes3));
        memset(temptimeLen3, 0, sizeof(temptimeLen3));

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;

        log_o(LOG_ZONEDDATA, "accel started at(%u)", sub->startUpTime);
    }
    
    return;
}


static unsigned int stop_accel(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    ACCEL * sub = (ACCEL *)zd->part;
    static char printbuf[1024 * 64];
    char tempbuf[256];
    unsigned int ii,jj;
    
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "accel not started");
        return 0;
    }

    //log_o(LOG_ZONEDDATA, "startspeed(%f) averacc(%f) accelFlag(%u)", startSpeed, averAcc, accelFlag);
    if(accelFlag == 1)
    {
        unsigned int ii,jj;

        for(ii = 0; ii < SPEED_ZONES; ii++)
        {
            for(jj = 0; jj < ACCEL_ZONES; jj++)
            {
                if(jj == 0)
                {
                    if((startSpeed > subobj3.thresholds3[ii]) && (startSpeed <= subobj3.thresholds3[ii + 1]) && (averAcc >= subobj3.thresholds13[jj]) && (averAcc <= subobj3.thresholds13[jj + 1]))
                    {
                        tempmileage3[ii][jj] += tempMileage1;
                        temptimes3[ii][jj] += 1;
                        temptimeLen3[ii][jj] += 0.2 * t;
                        //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, tempmileage3[ii][jj]);
                        break;
                    }
                }
                else
                {
                    if((startSpeed > subobj3.thresholds3[ii]) && (startSpeed <= subobj3.thresholds3[ii + 1]) && (averAcc > subobj3.thresholds13[jj]) && (averAcc <= subobj3.thresholds13[jj + 1]))
                    {
                        tempmileage3[ii][jj] += tempMileage1;
                        temptimes3[ii][jj] += 1;
                        temptimeLen3[ii][jj] += 0.2 * t;
                        //log_o(LOG_ZONEDDATA, "mileage[%d][%d] mileage(%f)", ii, jj, tempmileage3[ii][jj]);
                        break;
                    }
                }
            }
        }   
        for(ii = 0; ii < SPEED_ZONES; ii++)
        {
            for(jj = 0; jj < ACCEL_ZONES; jj++)
            {
                subobj3.mileage3[ii][jj] += tempmileage3[ii][jj]; 
                subobj3.times3[ii][jj] += temptimes3[ii][jj];
                subobj3.timeLen3[ii][jj] += temptimeLen3[ii][jj]; 
            }
        }
    }
    // format into json format
    memset(printbuf, 0, sizeof(printbuf));
    for(ii = 0; ii < SPEED_ZONES; ii++)
    {
        for(jj = 0; jj < ACCEL_ZONES; jj++)
        {
            if(sub->mileage3[ii][jj] || sub->times3[ii][jj] || sub->timeLen3[ii][jj])
            {
                memset(tempbuf, 0, sizeof(tempbuf));
                sprintf(tempbuf, "{\"type\":\"ACCEL\",\"mileage\":%f,\"times\":%u,\"timeLen\":%f,\"x\":%u,\"y\":%u}", sub->mileage3[ii][jj], sub->times3[ii][jj], sub->timeLen3[ii][jj], ii, jj);
                strcat(printbuf, tempbuf);
                strcat(printbuf, ",\n");
            }
        }
    }
    // save to local file
    zd->save((unsigned char *)printbuf, strlen(printbuf));
    sub->stopUpTime = zd_get_uptime();
    log_o(LOG_ZONEDDATA, "accel stopped at(%u)", sub->stopUpTime);
    sub->started = 0;
    accelFlag = 0, lostFlag = 0, preSpd0 = 0, preSpd1 = 0, lastSpeed = 0, startSpeed = 0;
    averAcc = 0, sumAcc = 0, t = 0, tempMileage1 = 0, llastAcc = 0, lastAcc = 0, acc2 = 0, acc1 = 0, acc0 = 0;
    memset(tempmileage3, 0, sizeof(tempmileage3));
    memset(temptimes3, 0, sizeof(temptimes3));
    memset(temptimeLen3, 0, sizeof(temptimeLen3));
    return 0;
}

static void tick_accel(ZONEDDATA * zd, VEHIWORK_STATE state, unsigned int tc)
{
    ACCEL * sub = (ACCEL *)zd->part;
    //static unsigned int lastSpdtt, lSpd, lastTick;
    
    if(state != VEHICLE_READY)
    {
        return;
    }
    
    if( ((tick += tc) % (subobj3.samplePeriod * 10) == 0) || (sub->waitmore && (++sub->waittick <= sub->rightTolerance)) )
    {
        float speed = zd_get_speed(&spdtt);
        float acc = 0;

        if(speed > 220.0)
        {
            speed = 220.0;
        }
        
        //log_i(LOG_ZONEDDATA, "tick(%u) tickdif(%u) speed(%f) spdtt(0x%x) spddif(%x)", tick, tick - lastTick, speed, spdtt, spdtt - lSpd);
        //lSpd = spdtt; lastTick = tick;
        
        if(signal_on_time(zd))
        {
            if(lostFlag != 0)
            {
                //unsigned int ii,jj;
                tempMileage1 += (speed / 3.6 * 0.001 * 0.2 * 10.0);      //0.1km
                lastSpeed = speed;
                lostFlag = 0;
                if(tick % (subobj3.samplePeriod * 10) == 0)
                    tick = 0;
                return;
            }
            
            if(lastSpeed || (1 == accelFlag))
            {
                acc = ((int)((speed - lastSpeed) * 5.0 / 3.6 * 100.0 + 0.05)) / 100.0;
            }
            
            if(lastSpeed >= 3 && (lastAcc + 0.02) >= 0.3 && (acc + 0.02) >= 0.3 && accelFlag == 0)
            {
                accelFlag = 1;
                startSpeed = lastSpeed;
                
                preSpd0 = lastSpeed;
                preSpd1 = speed;
            }

            #if 0
            log_o(LOG_ZONEDDATA, " [ACC] sspd (%f) lspd(%f) spd(%f) llacc(%f) lacc(%f) acc(%f), averAcc (%f), accelFlag %u, lostFlag %u, preSpd0(%f) preSpd1(%f), acc2(%f) acc1(%f) acc0(%f)", \
                                  startSpeed, lastSpeed, speed, llastAcc, lastAcc, acc, averAcc, accelFlag, lostFlag, preSpd0, preSpd1, acc2, acc1, acc0);
            #endif
            //lastSpdtt = spdtt;
            
            lastSpeed = speed;
            if(accelFlag == 1 && lastAcc <= 0.2 && acc <= 0.2)
            {
                unsigned int ii,jj;
                //log_o(LOG_ZONEDDATA, " [ACC] sspd(%f) averAcc(%f)", startSpeed, averAcc);
                for(ii = 0; ii < SPEED_ZONES; ii++)
                {
                    for(jj = 0; jj < ACCEL_ZONES; jj++)
                    {
                        if(jj == 0)
                        {
                            if((startSpeed > subobj3.thresholds3[ii]) && (startSpeed <= subobj3.thresholds3[ii + 1]) && (averAcc >= subobj3.thresholds13[jj]) && (averAcc <= subobj3.thresholds13[jj + 1]))
                            {
                                float mileageTick0, mileageTick1;
                                
                                temptimes3[ii][jj] += 1;

                                mileageTick0 = (preSpd0 / 3.6 * 0.001 * 0.2 * 10.0);
                                mileageTick1 = (preSpd1 / 3.6 * 0.001 * 0.2 * 10.0);
                                
                                if(llastAcc <= 0.2)
                                {
                                    tempmileage3[ii][jj] += (tempMileage1 + mileageTick0 + mileageTick1);
                                    temptimeLen3[ii][jj] += 0.2 * (t + 2);
                                    //log_o(LOG_ZONEDDATA, " [ACC] mileage[%d][%d] mileage(%f), t(%u), tick0(%f) tick1(%f)", ii, jj, tempmileage3[ii][jj], (t + 2), mileageTick0, mileageTick1);
                                }
                                else
                                {
                                    tempmileage3[ii][jj] += (tempMileage1 + mileageTick1);
                                    temptimeLen3[ii][jj] += 0.2 * (t + 1);
                                    //log_o(LOG_ZONEDDATA, " [ACC] mileage[%d][%d] mileage(%f), t(%u), tick1(%f)", ii, jj, tempmileage3[ii][jj], (t + 1), mileageTick1);
                                }
                                
                                break;
                            }
                        }
                        else
                        {
                            if((startSpeed > subobj3.thresholds3[ii]) && (startSpeed <= subobj3.thresholds3[ii + 1]) && (averAcc > subobj3.thresholds13[jj]) && (averAcc <= subobj3.thresholds13[jj + 1]))
                            {
                                float mileageTick0, mileageTick1;
                                
                                temptimes3[ii][jj] += 1;

                                mileageTick0 = (preSpd0 / 3.6 * 0.001 * 0.2 * 10.0);
                                mileageTick1 = (preSpd1 / 3.6 * 0.001 * 0.2 * 10.0);
                                
                                if(llastAcc <= 0.2)
                                {
                                    tempmileage3[ii][jj] += (tempMileage1 + mileageTick0 + mileageTick1);
                                    temptimeLen3[ii][jj] += 0.2 * (t + 2);
                                    //log_o(LOG_ZONEDDATA, " [ACC] mileage[%d][%d] mileage(%f), t(%u), tick0(%f) tick1(%f)", ii, jj, tempmileage3[ii][jj], (t + 2), mileageTick0, mileageTick1);
                                }
                                else
                                {
                                    tempmileage3[ii][jj] += (tempMileage1 + mileageTick1);
                                    temptimeLen3[ii][jj] += 0.2 * (t + 1);
                                    //log_o(LOG_ZONEDDATA, " [ACC] mileage[%d][%d] mileage(%f), t(%u), tick1(%f)", ii, jj, tempmileage3[ii][jj], (t + 1), mileageTick1);
                                }
                                
                                break;
                            }
                        }
                    }
                }   
                for(ii = 0; ii < SPEED_ZONES; ii++)
                {
                    for(jj = 0; jj < ACCEL_ZONES; jj++)
                    {
                        subobj3.mileage3[ii][jj] += tempmileage3[ii][jj]; 
                        subobj3.times3[ii][jj] += temptimes3[ii][jj];
                        subobj3.timeLen3[ii][jj] += temptimeLen3[ii][jj]; 
                    }
                }
                accelFlag = 0, lostFlag = 0, preSpd0 = 0, preSpd1 = 0, lastSpeed = 0, startSpeed = 0;
                averAcc = 0, sumAcc = 0, t = 0, tempMileage1 = 0, llastAcc = 0, lastAcc = 0, acc2 = 0, acc1 = 0, acc0 = 0;
                memset(tempmileage3, 0, sizeof(tempmileage3));
                memset(temptimes3, 0, sizeof(temptimes3));
                memset(temptimeLen3, 0, sizeof(temptimeLen3));
            }
            
            if(accelFlag == 1)
            {
                t++;
                acc2 = acc1;
                acc1 = acc0;
                acc0 = acc;
                sumAcc += acc2;
                if(t > 2)
                {
                    averAcc = ((int)(sumAcc / (t - 2) * 100.0 + 0.05)) / 100.0;
                }
                tempMileage1 += (speed / 3.6 * 0.001 * 0.2 * 10.0);      //0.1km
                //log_o(LOG_ZONEDDATA, " [ACC] sumAcc(%f) t(%f) averAcc (%f) tempMileage1(%f)", sumAcc, t, averAcc, tempMileage1);
            }

            llastAcc = lastAcc;
            lastAcc = acc;
            
            if(sub->waitmore)
            {
                sub->curUpTime = sub->curUpTime1;
                log_i(LOG_ZONEDDATA, "summed at(%u) with roffset(%u) spdtt(%u) \n", sub->curUpTime, sub->waittick, spdtt);
            }
            else
            {
                sub->curUpTime = zd_get_uptime();
                log_i(LOG_ZONEDDATA, "summed at(%u) with loffset spdtt(%u) \n", sub->curUpTime, spdtt);
            }
            sub->waitmore = 0;
            sub->waittick = 0;
        }
        else
        {
        	//unsigned int ii,jj;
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

                if(accelFlag == 1)
                {
                    lostFlag++;
                    //log_o(LOG_ZONEDDATA, "lostTimes(%u) firstspeed(%f) a(%f)", lostFlag, firstspeed, a);
                    tempMileage1 += (lastSpeed / 3.6 * 0.001 * 0.2 * 10.0);      //0.1km
                    if(lostFlag == 5)
                    {
                        accelFlag = 0, lostFlag = 0, preSpd0 = 0, preSpd1 = 0, lastSpeed = 0, startSpeed = 0;
                        averAcc = 0, sumAcc = 0, t = 0, tempMileage1 = 0, llastAcc = 0, lastAcc = 0, acc2 = 0, acc1 = 0, acc0 = 0;
                        memset(tempmileage3, 0, sizeof(tempmileage3));
                        memset(temptimes3, 0, sizeof(temptimes3));
                        memset(temptimeLen3, 0, sizeof(temptimeLen3));
                    }
                }
            }
            else
            {
                // do nothing
            }
        }
        if(tick % (subobj3.samplePeriod * 10) == 0)
            tick = 0;
    }
    return;
}

static void split_accel(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    ACCEL * sub = (ACCEL *)zd->part;
    static char printbuf[1024 * 64];
    char tempbuf[256];
    unsigned int ii,jj;
    
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "accel not started");
        return;
    }
    
    if(state == VEHICLE_READY)
    {
        // flush current statistic data into file
        if(accelFlag == 1)
        {
            unsigned int ii,jj;
            for(ii = 0; ii < SPEED_ZONES; ii++)
            {
                for(jj = 0; jj < ACCEL_ZONES; jj++)
                {
                    if(jj == 0)
                    {
                        if((startSpeed > subobj3.thresholds3[ii]) && (startSpeed <= subobj3.thresholds3[ii + 1]) && (averAcc >= subobj3.thresholds13[jj]) && (averAcc <= subobj3.thresholds13[jj + 1]))
                        {
                            tempmileage3[ii][jj] += tempMileage1;
                            temptimes3[ii][jj] += 1;
                            temptimeLen3[ii][jj] += 0.2 * t;
                            //log_o(LOG_ZONEDDATA, "mileage(%f)", tempmileage3[ii][jj]);
                            break;
                        }
                    }
                    else
                    {
                        if((startSpeed > subobj3.thresholds3[ii]) && (startSpeed <= subobj3.thresholds3[ii + 1]) && (averAcc > subobj3.thresholds13[jj]) && (averAcc <= subobj3.thresholds13[jj + 1]))
                        {
                            tempmileage3[ii][jj] += tempMileage1;
                            temptimes3[ii][jj] += 1;
                            temptimeLen3[ii][jj] += 0.2 * t;
                            //log_o(LOG_ZONEDDATA, "mileage(%f)", tempmileage3[ii][jj]);
                            break;
                        }
                    }
                }
            }   
            for(ii = 0; ii < SPEED_ZONES; ii++)
            {
                for(jj = 0; jj < ACCEL_ZONES; jj++)
                {
                    subobj3.mileage3[ii][jj] += tempmileage3[ii][jj]; 
                    subobj3.times3[ii][jj] += temptimes3[ii][jj];
                    subobj3.timeLen3[ii][jj] += temptimeLen3[ii][jj]; 
                }
            }
        }
        memset(printbuf, 0, sizeof(printbuf));
        for(ii = 0; ii < SPEED_ZONES; ii++)
        {
            for(jj = 0; jj < ACCEL_ZONES; jj++)
            {
                if(sub->mileage3[ii][jj] || sub->times3[ii][jj] || sub->timeLen3[ii][jj])
                {
                    memset(tempbuf, 0, sizeof(tempbuf));
                    sprintf(tempbuf, "{\"type\":\"ACCEL\",\"mileage\":%f,\"times\":%u,\"timeLen\":%f,\"x\":%u,\"y\":%u}", sub->mileage3[ii][jj], sub->times3[ii][jj], sub->timeLen3[ii][jj], ii, jj);
                    strcat(printbuf, tempbuf);
                    strcat(printbuf, ",\n");
                }
            }
        }
        zd->save((unsigned char *)printbuf, strlen(printbuf));
        // refresh for a new start
        memset(&sub->startUpTime, 0, sizeof(ACCEL) - FIELD_OFFSET(ACCEL, startUpTime));    
        sub->started = 1;
        accelFlag = 0, lostFlag = 0, preSpd0 = 0, preSpd1 = 0, lastSpeed = 0, startSpeed = 0;
        averAcc = 0, sumAcc = 0, t = 0, tempMileage1 = 0, llastAcc = 0, lastAcc = 0, acc2 = 0, acc1 = 0, acc0 = 0;
        memset(tempmileage3, 0, sizeof(tempmileage3));
        memset(temptimes3, 0, sizeof(temptimes3));
        memset(temptimeLen3, 0, sizeof(temptimeLen3));

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;
        log_o(LOG_ZONEDDATA, "accel splited at(%u)", sub->startUpTime);
    }
    return;
}

#if 1
static unsigned int aggr_accel(ZONEDDATA * zd, AGGR_EVT evt, char * str, unsigned int * len)
{
    static unsigned int mileage[SPEED_ZONES][ACCEL_ZONES];
    static unsigned int times[SPEED_ZONES][ACCEL_ZONES];
    static unsigned int timeLen[SPEED_ZONES][ACCEL_ZONES];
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
            
            if(strstr(localbuf, "\"ACCEL\""))
            {
                unsigned int x = get_x(localbuf);
                unsigned int y = get_y(localbuf);
                
                //log_o(LOG_ZONEDDATA, " x(%u) y(%u) (%s)", x, y, localbuf);
                if(x < SPEED_ZONES && y < ACCEL_ZONES)
                {
                    mileage[x][y] += get_mileage(localbuf);
                    times[x][y] += get_times(localbuf);
                    timeLen[x][y] += get_timeLen(localbuf);
                }
                //log_o(LOG_ZONEDDATA, " mileage(%f) times(%u) timeLen(%f) x(%u) y(%u)\n", mileage[x][y], times[x][y], timeLen[x][y], x, y);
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
                for(jj = 0; jj < ACCEL_ZONES; jj++)
                {
                    if(mileage[ii][jj] || times[ii][jj] || timeLen[ii][jj])
                    {
                        memset(localbuf, 0, sizeof(localbuf));
                        sprintf(localbuf, "{\"type\":\"ACCEL\",\"mileage\":%u,\"times\":%u,\"timeLen\":%u,\"x\":%u,\"y\":%u},\n", mileage[ii][jj], times[ii][jj], timeLen[ii][jj], ii, jj);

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

ZONEDDATA * zd_get_accel(void)
{
    unsigned int thresholds3[SPEED_ZONES + 1] = { 0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120, 0xff};
    float thresholds13[ACCEL_ZONES + 1] = { 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0, 1.1, 1.2, 1.3, 1.4, 1.5, 0xff};

    memset(&obj, 0, sizeof(obj));
    memset(&subobj3, 0, sizeof(subobj3));

    obj.start = (ZD_START)&start_accel;
    obj.stop  = (ZD_STOP)&stop_accel;
    obj.tick  = (ZD_TICK)&tick_accel;
    obj.split = (ZD_SPLIT)&split_accel;
    obj.aggr =  (ZD_AGGR)&aggr_accel;
    obj.name = "accel";
    obj.part = &subobj3;
    obj.inited = 1;
    
    subobj3.samplePeriod = ONE_SEC / 5;
    subobj3.leftTolerance = 5;
    subobj3.rightTolerance = 5; /* 50 milliseconds */
    memcpy(subobj3.thresholds3, thresholds3, sizeof(thresholds3));
    memcpy(subobj3.thresholds13, thresholds13, sizeof(thresholds13));
    
    return &obj;
}

