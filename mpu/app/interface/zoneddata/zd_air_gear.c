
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
static AIR_GEAR subobj11;
static unsigned int tick;
//static unsigned int spdtt;
static unsigned int gertt;      /* time tag of the last reception of this signal */
//static unsigned int gearFlag4;
//static unsigned int gearFlag8;
static unsigned int gearFlag[GEAR_ZONE];

static unsigned int signal_on_time(ZONEDDATA * zd)
{
    AIR_GEAR * sub = (AIR_GEAR *)zd->part;

    if(sub->waitmore)
    {
        unsigned int dueTimeMax = sub->curUpTime + sub->samplePeriod * 10 + sub->rightTolerance;
        unsigned int dueTimeMin = sub->curUpTime + sub->samplePeriod * 10 - sub->leftTolerance;
        
        if( gertt >= dueTimeMin && gertt <= dueTimeMax )
            
        {
            return 1;
        }
    }
    else
    {
        unsigned int nextDueTime = sub->curUpTime + sub->samplePeriod * 10;
        
        if( (gertt + sub->leftTolerance) >= nextDueTime )
        {
            return 1;
        }
    }
	
    return 0;
}

static unsigned int get_x(char * str)
{
    char * substr;
    char * comma;
    char   valstr[32] = {0};
    unsigned int val = 0;
    
    substr = strstr(str, "\"x\"");
    comma  = strstr(substr, "}");

    if(comma - substr - 4 > 0)
    {
        memcpy(valstr, substr + 4, comma - substr - 4);
        sscanf(valstr, "%u", &val);
    }

    return val;
}

static float get_timelen(char * str)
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
    }

    return val;
}

static void start_air_gear(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    AIR_GEAR * sub = (AIR_GEAR *)zd->part;

    if(state == VEHICLE_READY)
    {
        if(sub->started)
        {
            log_e(LOG_ZONEDDATA, "air_gear repetitive start");
            return;
        }

        memset(&sub->startUpTime, 0, sizeof(AIR_GEAR) - FIELD_OFFSET(AIR_GEAR, startUpTime));    
        sub->started = 1;
        //gearFlag4 = 0, gearFlag8 = 0;
        memset(gearFlag, 0, sizeof(gearFlag));

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;
        
        log_o(LOG_ZONEDDATA, "air_gear started at(%u)", sub->startUpTime);
    }

    return;
}

static unsigned int stop_air_gear(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    AIR_GEAR * sub = (AIR_GEAR *)zd->part;
    char printbuf[1024];
    char tempbuf[256];
    unsigned int ii;
    
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "air_gear not started");
        return 0;
    }

    // format into json format
    memset(printbuf, 0, sizeof(printbuf));
    for(ii = 0; ii < GEAR_ZONE; ii++)
    {
        if(sub->timeLen9[ii])
        {
            memset(tempbuf, 0, sizeof(tempbuf));
            sprintf(tempbuf, "{\"type\":\"AIR_GEAR\",\"timeLen\":%u,\"x\":%u}", sub->timeLen9[ii] + 4, sub->thresholds9[ii] - 1);
            strcat(printbuf, tempbuf);
            strcat(printbuf, ",\n");
        }
    }
    
    // save to local file
    zd->save((unsigned char *)printbuf, strlen(printbuf));

    //gearFlag4 = 0, gearFlag8 = 0;
    memset(gearFlag, 0, sizeof(gearFlag));
    sub->stopUpTime = zd_get_uptime();
    log_o(LOG_ZONEDDATA, "air_gear stopped at(%u)", sub->stopUpTime);

    sub->started = 0;
    return 0;
}

static void tick_air_gear(ZONEDDATA * zd, VEHIWORK_STATE state, unsigned int tc)
{
    AIR_GEAR * sub = (AIR_GEAR *)zd->part;

    if(state != VEHICLE_READY)
    {
        return;
    }

    if( ((tick += tc) % (subobj11.samplePeriod * 10) == 0) || (sub->waitmore && (++sub->waittick <= sub->rightTolerance)) )
    {
        float gear = zd_get_fanGear(&gertt);
        //float speed = zd_get_speed(&spdtt);

        
        //log_o(LOG_ZONEDDATA, "speed(%f) spdtt(%u)", speed, spdtt);
        //log_o(LOG_ZONEDDATA, "gear(%d) gertt(%u)", (int)gear, gertt);

        if(signal_on_time(zd))
        {
            int i;
            for(i = 0; i < GEAR_ZONE; i++)
            {
                if(gear == subobj11.thresholds9[i])
                {
                    gearFlag[i]++;
                    if(gearFlag[i] >= 5)
                    {
                        subobj11.timeLen9[i] += 1;
                    }
                }
                else
                {
                    gearFlag[i] = 0;
                }
            }
#if 0
            //log_o(LOG_ZONEDDATA, "gear(%d) gertt(%u)", (int)gear, gertt);
            if((int)gear == subobj11.thresholds9[0])
            {
                gearFlag4++;
                //log_o(LOG_ZONEDDATA, "tick(%u) gerflag4(%u)", tick, gearFlag4);
                gearFlag8 = 0;
                if(gearFlag4 >= 5)
                {
                    subobj11.timeLen9[0] += 1;
                    //log_o(LOG_ZONEDDATA, "tick(%u) timelen4(%u)", tick, sub->timeLen9[0]);
                }

            }
            if((int)gear == subobj11.thresholds9[1])
            {
                gearFlag8++;
                //log_o(LOG_ZONEDDATA, "tick(%u) gerflag8(%u)", tick, gearFlag8);
                gearFlag4 = 0;
                if(gearFlag8 >= 5)
                {
                    subobj11.timeLen9[1] += 1;
                    //log_o(LOG_ZONEDDATA, "tick(%u) timelen8(%u)", tick, sub->timeLen9[1]);
                }

            }
#endif
            if(sub->waitmore)
            {
                sub->curUpTime = sub->curUpTime1;
                log_i(LOG_ZONEDDATA, "air_gear summed @uptime(%u) with roffset(%u)", sub->curUpTime, sub->waittick);
            }
            else
            {
                sub->curUpTime = zd_get_uptime();
                log_i(LOG_ZONEDDATA, "air_gear summed @uptime(%u) with loffset", sub->curUpTime);
            }
            sub->waitmore = 0;
            sub->waittick = 0;
        }
        else
        {
            //gearFlag4 = 0;
            //gearFlag8 = 0;
            memset(gearFlag, 0, sizeof(gearFlag));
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
                //log_o(LOG_ZONEDDATA, "waitsig tmo");
            }
            else
            {
                // do nothing
            }
        }
        if(tick % (subobj11.samplePeriod * 10) == 0)
            tick = 0;
    }
    return;
}

static void split_air_gear(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    AIR_GEAR * sub = (AIR_GEAR *)zd->part;
    char printbuf[1024];
    char tempbuf[256];
    unsigned int ii;
    
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "air_gear not started");
        return;
    }
    
    if(state == VEHICLE_READY)
    {
        // flush current statistic data into file
        memset(printbuf, 0, sizeof(printbuf));
        for(ii = 0; ii < GEAR_ZONE; ii++)
        {        
            if(sub->timeLen9[ii])
            {
                memset(tempbuf, 0, sizeof(tempbuf));
                sprintf(tempbuf, "{\"type\":\"AIR_GEAR\",\"timeLen\":%u,\"x\":%u}", sub->timeLen9[ii] + 4, sub->thresholds9[ii] - 1);
                strcat(printbuf, tempbuf);
                strcat(printbuf, ",\n");
            }
        }
        
        zd->save((unsigned char *)printbuf, strlen(printbuf));

        // refresh for a new start
        memset(&sub->startUpTime, 0, sizeof(AIR_GEAR) - FIELD_OFFSET(AIR_GEAR, startUpTime));    
        sub->started = 1;
        //gearFlag4 = 0, gearFlag8 = 0;
        memset(gearFlag, 0, sizeof(gearFlag));

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;

        log_o(LOG_ZONEDDATA, "air_gear splited at(%u)", sub->startUpTime);
    }
    return;
}

static unsigned int aggr_air_gear(ZONEDDATA * zd, AGGR_EVT evt, char * str, unsigned int * len)
{
    static unsigned int timeLen9[GEAR_ZONE];
    static char localbuf[1024];
    unsigned int ii, limit = 0;
    
    switch(evt)
    {
        case AGGR_CLEAR:
        {
            memset(timeLen9, 0, sizeof(timeLen9));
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
            
            if(strstr(localbuf, "AIR_GEAR"))
            {
                unsigned int x = get_x(localbuf);
                
                if(x < GEAR_ZONE)
                {
                    timeLen9[x] += get_timelen(localbuf);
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

            /* {"type":"AIR_GEAR","timeLen":64,"x":3}, */
            for(ii = 0; ii < GEAR_ZONE; ii++)
            {
                if(timeLen9[ii])
                {
                    memset(localbuf, 0, sizeof(localbuf));
                    sprintf(localbuf, "{\"type\":\"AIR_GEAR\",\"timeLen\":%u,\"x\":%u},\n", timeLen9[ii], ii);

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

ZONEDDATA * zd_get_air_gear(void)
{
    unsigned int thresholds9[GEAR_ZONE] = {1, 2, 3, 4, 5, 6, 7, 8};
    
    memset(&obj, 0, sizeof(obj));
    memset(&subobj11, 0, sizeof(subobj11));
    
    obj.start = (ZD_START)&start_air_gear;
    obj.stop  = (ZD_STOP)&stop_air_gear;
    obj.tick  = (ZD_TICK)&tick_air_gear;
    obj.split = (ZD_SPLIT)&split_air_gear;
    obj.aggr  = (ZD_AGGR)&aggr_air_gear;
    obj.name = "air_gear";
    obj.part = &subobj11;
    obj.inited = 1;
    
    subobj11.samplePeriod = ONE_SEC;
    subobj11.leftTolerance = 50;
    subobj11.rightTolerance = 20; /* 200 milliseconds */
    memcpy(subobj11.thresholds9, thresholds9, sizeof(thresholds9));
    
    return &obj;
}

