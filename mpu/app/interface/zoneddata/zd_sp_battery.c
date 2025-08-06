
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
static SP_BATTERY  subobj2;
static unsigned int tick;
static unsigned int voltt; /* time tag of the last reception of this signal */
static unsigned int curtt; /* time tag of the last reception of this signal */
static unsigned int spdtt; /* time tag of the last reception of this signal */
static unsigned int spdTick;
static float powerSum;
static unsigned int pwFlog[14][21];


static unsigned int signal_on_time(ZONEDDATA * zd)
{
    SP_BATTERY * sub = (SP_BATTERY *)zd->part;

    if(sub->waitmore)
    {
        unsigned int dueTimeMax = sub->curUpTime + sub->samplePeriod * 10 + sub->rightTolerance;
        unsigned int dueTimeMin = sub->curUpTime + sub->samplePeriod * 10 - sub->leftTolerance;
        
        if( (voltt >= dueTimeMin && voltt <= dueTimeMax) && \
             (curtt >= dueTimeMin && curtt <= dueTimeMax) && \
             (spdtt >= dueTimeMin && spdtt <= dueTimeMax) )
            
        {
            return 1;
        }
    }
    else
    {
        unsigned int nextDueTime = sub->curUpTime + sub->samplePeriod * 10;
        
        if( ((voltt + sub->leftTolerance) >= nextDueTime) && \
            ((curtt + sub->leftTolerance) >= nextDueTime) && \
            ((spdtt + sub->leftTolerance) >= nextDueTime) )
        {
            return 1;
        }
    }
            
    return 0;
}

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
        //printf(" [sp_battery] mileage(%s) val(%f)\n", valstr, val);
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
        //printf("x(%s) val(%u)", valstr, val);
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

static void start_sp_battery(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    SP_BATTERY * sub = (SP_BATTERY *)zd->part;

    if(state == VEHICLE_READY)
    {
        if(sub->started)
        {
            log_e(LOG_ZONEDDATA, "sp_battery repetitive start");
            return;
        }

        memset(&sub->startUpTime, 0, sizeof(SP_BATTERY) - FIELD_OFFSET(SP_BATTERY, startUpTime));    
        sub->started = 1;
        powerSum = 0;
        spdTick = 0;
        memset(pwFlog, 0, sizeof(pwFlog));

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;
        log_o(LOG_ZONEDDATA, "sp_battery started at(%u)", sub->startUpTime);
    }
    
    return;
}

static unsigned int stop_sp_battery(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    SP_BATTERY * sub = (SP_BATTERY *)zd->part;
    static char printbuf[64 * 1024];
    char tempbuf[256];
    unsigned int ii,jj;
    
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "sp_battery not started");
        return 0;
    }

    #if 0
    for(ii = 0; ii < 13; ii++)
    {
        for(jj = 0; jj < 21; jj++)
        {
            if(pwFlog[ii][jj])
            {
                log_o(LOG_ZONEDDATA, "pwFlog[%u][%u](%u)", ii, jj, pwFlog[ii][jj]);
            }
        }
    }
    #endif

    // format into json format
    memset(printbuf, 0, sizeof(printbuf));
    for(ii = 0; ii < SPEED_ZONES; ii++)
    {
        for(jj = 0; jj < OUTPUTPOWER_ZONES; jj++)
        {
            if(sub->mileage2[ii][jj] != 0)
            {
                memset(tempbuf, 0, sizeof(tempbuf));
                sprintf(tempbuf, "{\"type\":\"SP_BATTERY\",\"mileage\":%f,\"x\":%u,\"y\":%u}", sub->mileage2[ii][jj], ii,jj);
                strcat(printbuf, tempbuf);
                strcat(printbuf, ",\n");
            }
            else
            {
                if(pwFlog[ii][jj] == 1)
                {
                    memset(tempbuf, 0, sizeof(tempbuf));
                    sprintf(tempbuf, "{\"type\":\"SP_BATTERY\",\"mileage\":%f,\"x\":%u,\"y\":%u}", sub->mileage2[ii][jj], ii,jj);
                    strcat(printbuf, tempbuf);
                    strcat(printbuf, ",\n");
                    //log_o(LOG_ZONEDDATA, "printbuf(%s)", printbuf);
                }
            }
        }
    }

    //log_o(LOG_ZONEDDATA, "printbuf(%c)", printbuf);
    
    // save to local file
    zd->save((unsigned char *)printbuf, strlen(printbuf));

    powerSum = 0;
    spdTick = 0;
    sub->stopUpTime = zd_get_uptime();
    log_o(LOG_ZONEDDATA, "sp_battery stopped at(%u)", sub->stopUpTime);
    sub->started = 0;
    return 0;
}

static void tick_sp_battery(ZONEDDATA * zd, VEHIWORK_STATE state, unsigned int tc)
{
    SP_BATTERY * sub = (SP_BATTERY *)zd->part;
    if(state != VEHICLE_READY)
    {
        return;
    }
    
    if(((tick += tc) % (subobj2.samplePeriod * 10) == 0) || (sub->waitmore && (++sub->waittick <= sub->rightTolerance)) )
    {
        float voltage = zd_get_voltage(&voltt);
        float current = zd_get_current(&curtt);
        float speed = zd_get_speed(&spdtt);
        if(signal_on_time(zd))
        {
            powerSum += voltage * ABS1(current) * 0.001;
            spdTick += 1;
            //log_o(LOG_ZONEDDATA, "vol(%f) voltt(%u) cur(%f) curtt(%u) speed(%f) spdtt(%u) powerSum(%f) tick(%u) spdtick(%u)", voltage,voltt, current, curtt, speed, spdtt, powerSum, tick, spdTick);
            if( spdTick  > 9 )
            {
                unsigned int ii,jj;
                float power = powerSum / spdTick;
                powerSum = 0;
                spdTick = 0;
                //log_o(LOG_ZONEDDATA, "speed(%f) power(%f)", speed, power);
                for(ii = 0; ii < SPEED_ZONES; ii++)
                {
                    for(jj = 0; jj < OUTPUTPOWER_ZONES; jj++)
                    {
                        if(speed == 0)
                        {
                            if( (speed == subobj2.thresholds2[ii]) && (power > subobj2.thresholds12[jj]) && (power <= subobj2.thresholds12[jj + 1]) )
                            {
                                pwFlog[ii][jj + 1] = 1;
                                subobj2.mileage2[ii][jj + 1] += 0;
                                log_i(LOG_ZONEDDATA, "zd_battery mileage[%u][%u]", ii, jj + 1);
                                break;
                            }
                        }
                        if(power == 0)
                        {
                            if( (power == subobj2.thresholds12[jj]) && (speed > subobj2.thresholds2[ii]) && (speed <= subobj2.thresholds2[ii + 1]) )
                            {
                                pwFlog[ii + 1][jj] = 1;
                                subobj2.mileage2[ii + 1][jj] += (speed / 3.6f * 0.001f) * 10;      //0.1km
                                log_i(LOG_ZONEDDATA, "zd_battery mileage[%u][%u]", ii + 1, jj);
                                break;
                            }
                        }
                        if(power == 0 && speed == 0)
                        {
                            if( (power == subobj2.thresholds12[jj]) && speed == subobj2.thresholds2[ii] )
                            {
                                pwFlog[ii][jj] = 1;
                                subobj2.mileage2[ii][jj] += 0;
                                log_i(LOG_ZONEDDATA, "zd_battery mileage[%u][%u]", ii, jj);
                                break;
                            }
                        }
                        if((speed > subobj2.thresholds2[ii]) && (speed <= subobj2.thresholds2[ii + 1]) && (power > subobj2.thresholds12[jj]) && (power <= subobj2.thresholds12[jj + 1]))
                        {
                            pwFlog[ii + 1][jj + 1] = 1;
                            subobj2.mileage2[ii + 1][jj + 1] += (speed / 3.6f * 0.001) * 10;      //0.1km
                            log_i(LOG_ZONEDDATA, "zd_battery mileage[%u][%u]", ii + 1, jj + 1);
                            break;
                        }
                    }
                }
            }
            if(sub->waitmore)
            {
                sub->curUpTime = sub->curUpTime1;
                log_i(LOG_ZONEDDATA, "summed at(%u) with roffset(%u) voltt(%u) curtt(%u) spdtt(%u) \n", sub->curUpTime, sub->waittick, voltt, curtt, spdtt);
            }
            else
            {
                sub->curUpTime = zd_get_uptime();
                log_i(LOG_ZONEDDATA, "summed at(%u) with loffset voltt(%u) curtt(%u) spdtt(%u) \n", sub->curUpTime, voltt, curtt, spdtt);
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
                powerSum = 0;
                spdTick = 0;
                //memset(pwFlog, 0, sizeof(pwFlog));
                //log_o(LOG_ZONEDDATA, "waitsig tmo");
            }
            else
            {	                
                // do nothing
            }
        }   
        if(tick % (subobj2.samplePeriod * 10) == 0) 
            tick = 0;
    }
    return;
}

static void split_sp_battery(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    SP_BATTERY * sub = (SP_BATTERY *)zd->part;
    static char printbuf[1024 * 64];
    char tempbuf[256];
    unsigned int ii,jj;
    
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "sp_battery not started");
        return;
    }
    
    if(state == VEHICLE_READY)
    {
        // flush current statistic data into file
        memset(printbuf, 0, sizeof(printbuf));
        for(ii = 0; ii < SPEED_ZONES; ii++)
        { 
            for(jj = 0; jj < OUTPUTPOWER_ZONES; jj++)
            {
                if(sub->mileage2[ii][jj])
                {
                    memset(tempbuf, 0, sizeof(tempbuf));
                    sprintf(tempbuf, "{\"type\":\"SP_BATTERY\",\"mileage\":%f,\"x\":%u,\"y\":%u}", sub->mileage2[ii][jj], ii,jj);
                    strcat(printbuf, tempbuf);
                    strcat(printbuf, ",\n");
                }
                else
                {
                    if(1 == pwFlog[ii][jj])
                    {
                        memset(tempbuf, 0, sizeof(tempbuf));
                        sprintf(tempbuf, "{\"type\":\"SP_BATTERY\",\"mileage\":%f,\"x\":%u,\"y\":%u}", sub->mileage2[ii][jj], ii,jj);
                        strcat(printbuf, tempbuf);
                        strcat(printbuf, ",\n");
                    }
                }
        	}
        }
        
        zd->save((unsigned char *)printbuf, strlen(printbuf));

        // refresh for a new start
        memset(&sub->startUpTime, 0, sizeof(SP_BATTERY) - FIELD_OFFSET(SP_BATTERY, startUpTime));    
        sub->started = 1;
        powerSum = 0;
        spdTick = 0;

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;
        log_o(LOG_ZONEDDATA, "sp_battery splited at(%u)", sub->startUpTime);
    }
    return;
}

static unsigned int aggr_sp_battery(ZONEDDATA * zd, AGGR_EVT evt, char * str, unsigned int * len)
{
    static unsigned int mileage[SPEED_ZONES + 1][OUTPUTPOWER_ZONES + 1];
    static char localbuf[1024];
    unsigned int ii, jj, limit = 0;
    
    switch(evt)
    {
        case AGGR_CLEAR:
        {
            memset(mileage, 0, sizeof(mileage));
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
            
            if(strstr(localbuf, "SP_BATTERY"))
            {
                unsigned int x = get_x(localbuf);
                unsigned int y = get_y(localbuf);
                
                //log_o(LOG_ZONEDDATA, " x(%u) y(%u) (%s)", x, y, localbuf);
                if(x < SPEED_ZONES && y <= OUTPUTPOWER_ZONES)
                {
                    mileage[x][y] += get_mileage(localbuf);
                }
                //log_o(LOG_ZONEDDATA, "%f, %u, %u", mileage[x][y], x, y);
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
                for(jj = 0; jj < OUTPUTPOWER_ZONES; jj++)
                {   
                    if(mileage[ii][jj])
                    {
                        memset(localbuf, 0, sizeof(localbuf));
                        sprintf(localbuf, "{\"type\":\"SP_BATTERY\",\"mileage\":%u,\"x\":%u, \"y\":%u},\n", mileage[ii][jj], ii, jj);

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
                    #if 1
                    if((1 == pwFlog[ii][jj]) && (0 == mileage[ii][jj]))
                    {
                        memset(localbuf, 0, sizeof(localbuf));
                        sprintf(localbuf, "{\"type\":\"SP_BATTERY\",\"mileage\":%u,\"x\":%u, \"y\":%u},\n", mileage[ii][jj], ii, jj);
                        log_o(LOG_ZONEDDATA, "localbuf(%s)", localbuf);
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
                    #endif
                }
            }

            if(len)
            {
                *len = strlen(str);
                log_o(LOG_ZONEDDATA, " %u commited to extbuf", *len);
            }
        }
        memset(pwFlog, 0, sizeof(pwFlog));
        break;

        default:
        break;
    }
    
    return 0;
}


ZONEDDATA * zd_get_sp_battery(void)
{
    unsigned int thresholds2[SPEED_ZONES] = {0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120, 0xffff};
    unsigned int thresholds12[OUTPUTPOWER_ZONES] = {0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120, 130, 140, 150, 160, 170, 180, 200, 0xffff};

    memset(&obj, 0, sizeof(obj));
    memset(&subobj2, 0, sizeof(subobj2));

    obj.start = (ZD_START)&start_sp_battery;
    obj.stop  = (ZD_STOP)&stop_sp_battery;
    obj.tick  = (ZD_TICK)&tick_sp_battery;
    obj.split = (ZD_SPLIT)&split_sp_battery;
    obj.aggr =  (ZD_AGGR)&aggr_sp_battery;
    obj.name = "sp_battery";
    obj.part = &subobj2;
    obj.inited = 1;
    
    subobj2.samplePeriod = ONE_SEC / 10;
    subobj2.leftTolerance = 10;
    subobj2.rightTolerance = 10; /* 50 milliseconds */
    memcpy(subobj2.thresholds2, thresholds2, sizeof(thresholds2));
    memcpy(subobj2.thresholds12, thresholds12, sizeof(thresholds12));
   
    return &obj;
}

