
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
static SP_MILEAGE subobj;
static unsigned int tick;
static unsigned int voltt; /* time tag of the last reception of this signal */
static unsigned int curtt; /* time tag of the last reception of this signal */
static unsigned int spdtt; /* time tag of the last reception of this signal */

static unsigned int signal_on_time(ZONEDDATA * zd)
{
    SP_MILEAGE * sub = (SP_MILEAGE *)zd->part;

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
        //if(val)
            //printf(" [sp_mileage] mileage(%s) val(%f)", valstr, val);
    }

    return val;
}

static float get_pwrconsume(char * str)
{
    char * substr;
    char * comma;
    char   valstr[32] = {0};
    float  val = 0;
    
    substr = strstr(str, "powerSum");
    comma  = strstr(substr, ",");

    if(comma - substr - 10 > 0)
    {
        memcpy(valstr, substr + 10, comma - substr - 10);
        sscanf(valstr, "%f", &val);
        //if(val)
            //printf(" pwrconsume(%s) val(%f)\n", valstr, val);
    }

    return val;
}

static unsigned int get_x(char * str)
{
    char * substr;
    char * curlybrace;
    char   valstr[32] = {0};
    unsigned int val = 0;
    
    substr = strstr(str, "\"x\"");
    curlybrace  = strstr(substr, "}");

    if(curlybrace - substr - 4 > 0)
    {
        memcpy(valstr, substr + 4, curlybrace - substr - 4);
        sscanf(valstr, "%u", &val);
    }

    return val;
}

static void start_sp_mileage(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    SP_MILEAGE * sub = (SP_MILEAGE *)zd->part;

    if(state == VEHICLE_READY)
    {
        if(sub->started)
        {
            log_e(LOG_ZONEDDATA, "sp_mileage repetitive start");
            return;
        }
        
        memset(&sub->startUpTime, 0, sizeof(SP_MILEAGE) - FIELD_OFFSET(SP_MILEAGE, startUpTime));    
        sub->started = 1;

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;
        
        log_o(LOG_ZONEDDATA, "sp_mileage started at(%u)", sub->startUpTime);
    }
    
    return;
}

static unsigned int stop_sp_mileage(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    SP_MILEAGE * sub = (SP_MILEAGE *)zd->part;
    char printbuf[2048];
    char tempbuf[256];
    unsigned int ii;
    
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "sp_mileage not started");
        return 0;
    }

    // format into json format
    memset(printbuf, 0, sizeof(printbuf));
    for(ii = 0; ii < SPEED_ZONES; ii++)
    {        
        memset(tempbuf, 0, sizeof(tempbuf));
        sprintf(tempbuf, "{\"type\":\"SP_MILEAG\",\"mileage\":%f,\"powerSum\":%f,\"x\":%u}", sub->mileage[ii], sub->powerConsume[ii], ii);
        strcat(printbuf, tempbuf);

        //if(ii != SPEED_ZONES - 1){
        //    strcat(printbuf, ",");
        //}
        strcat(printbuf, ",\n");
    }
    
    // save to local file
    zd->save((unsigned char *)printbuf, strlen(printbuf));

    sub->stopUpTime = zd_get_uptime();
    log_o(LOG_ZONEDDATA, "sp_mileage stopped at(%u)", sub->stopUpTime);

    sub->started = 0;
    return 0;
}

static void tick_sp_mileage(ZONEDDATA * zd, VEHIWORK_STATE state, unsigned int tc)
{
    SP_MILEAGE * sub = (SP_MILEAGE *)zd->part;

    if(state != VEHICLE_READY)
    {
        return;
    }
    
    if( ((tick += tc) % (subobj.samplePeriod * 10) == 0) || (sub->waitmore && (++sub->waittick <= sub->rightTolerance)) )
    {
        float voltage = zd_get_voltage(&voltt);
        float current = zd_get_current(&curtt);
        float speed = zd_get_speed(&spdtt);

        log_i(LOG_ZONEDDATA, "upt(%u) cupt(%u) tick(%u) vol(%f,%u) cur(%f, %u) spd(%f, %u)", zd_get_uptime(), sub->curUpTime, tick, voltage, voltt, current, curtt, speed, spdtt);
        if(signal_on_time(zd))
        {
            unsigned int ii;
            
            for(ii = 0; ii < SPEED_ZONES; ii++)
            {
                if(ii == 0)
                {
                    if(speed == 0)
                    {
                        subobj.powerConsume[ii] += (voltage * current / (3600 * 1000));
                        break;
                    }
                }
                else if((speed > subobj.thresholds[ii - 1]) && (speed <= subobj.thresholds[ii]))
                {
                    subobj.mileage[ii] += (speed / 3.6f * 1.0f);
                    subobj.powerConsume[ii] += (voltage * current / (3600 * 1000));
                    log_i(LOG_ZONEDDATA, "mile(%f) delta(%f), pwrConsume(%f) delta(%f), sub0(%u), sub1(%u)", subobj.mileage[ii], (speed / 3.6f * 1.0f), subobj.powerConsume[ii], (voltage * current * 1.0f), subobj.mileage[0], subobj.mileage[1]);
                    break;
                }
            }
            
            if(sub->waitmore){
                sub->curUpTime = sub->curUpTime1;
                log_i(LOG_ZONEDDATA, "summed at(%u) with roffset(%u) voltt(%u) curtt(%u) spdtt(%u) \n", sub->curUpTime, sub->waittick, voltt, curtt, spdtt);
            }else{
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
                log_o(LOG_ZONEDDATA, "waitsig tmo");
            }
            else
            {
                // do nothing
            }
        }

        if(tick % (subobj.samplePeriod * 10) == 0)
            tick = 0;
    }
    
    return;
}

static void split_sp_mileage(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    SP_MILEAGE * sub = (SP_MILEAGE *)zd->part;
    char printbuf[2048];
    char tempbuf[256];
    unsigned int ii;
    
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "sp_mileage not started");
        return;
    }
    
    if(state == VEHICLE_READY)
    {
        // flush current statistic data into file
        memset(printbuf, 0, sizeof(printbuf));
        for(ii = 0; ii < SPEED_ZONES; ii++)
        {
            if(sub->mileage[ii] || sub->powerConsume[ii])
            {
                memset(tempbuf, 0, sizeof(tempbuf));
                sprintf(tempbuf, "{\"type\":\"SP_MILEAG\",\"mileage\":%f,\"powerSum\":%f,\"x\":%u}", sub->mileage[ii], sub->powerConsume[ii], ii);
                strcat(printbuf, tempbuf);

                strcat(printbuf, ",\n");
            }
        }
        
        zd->save((unsigned char *)printbuf, strlen(printbuf));

        // refresh for a new start
        memset(&sub->startUpTime, 0, sizeof(SP_MILEAGE) - FIELD_OFFSET(SP_MILEAGE, startUpTime));    
        sub->started = 1;

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;

        log_o(LOG_ZONEDDATA, "sp_mileage splited at(%u)", sub->startUpTime);
    }
    return;
}

static unsigned int aggr_sp_mileage(ZONEDDATA * zd, AGGR_EVT evt, char * str, unsigned int * len)
{
    static float mileage[SPEED_ZONES];
    static float pwrConsume[SPEED_ZONES];
    static char localbuf[1024];
    unsigned int ii, limit = 0;
    
    switch(evt)
    {
        case AGGR_CLEAR:
        {
            memset(mileage, 0, sizeof(mileage));
            memset(pwrConsume, 0, sizeof(pwrConsume));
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
            
            if(strstr(localbuf, "SP_MILEAG"))
            {
                unsigned int x = get_x(localbuf);
                
                //log_o(LOG_ZONEDDATA, " x(%u) (%s)", x, localbuf);
                if(x < SPEED_ZONES)
                {
                    mileage[x] += get_mileage(localbuf);
                    pwrConsume[x] += get_pwrconsume(localbuf);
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
                if(mileage[ii] || pwrConsume[ii])
                {
                    memset(localbuf, 0, sizeof(localbuf));
                    sprintf(localbuf, "{\"type\":\"SP_MILEAG\",\"mileage\":%u,\"powerSum\":%d,\"x\":%u},\n", (unsigned int)(mileage[ii] / 100), (int)(pwrConsume[ii] * 100), ii);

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

ZONEDDATA * zd_get_sp_mileage(void)
{
    unsigned int thresholds[SPEED_ZONES + 1] = {0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120, 0xffff};
    
    memset(&obj, 0, sizeof(obj));
    memset(&subobj, 0, sizeof(subobj));
    
    obj.start = (ZD_START)&start_sp_mileage;
    obj.stop  = (ZD_STOP)&stop_sp_mileage;
    obj.tick  = (ZD_TICK)&tick_sp_mileage;
    obj.split = (ZD_SPLIT)&split_sp_mileage;
    obj.aggr =  (ZD_AGGR)&aggr_sp_mileage;
    obj.name = "sp_mileage";
    obj.part = &subobj;
    obj.inited = 1;
    
    subobj.samplePeriod = ONE_SEC;
    subobj.leftTolerance = 50;
    subobj.rightTolerance = 20; /* 200 milliseconds */
    memcpy(subobj.thresholds, thresholds, sizeof(thresholds));
    
    return &obj;
}

