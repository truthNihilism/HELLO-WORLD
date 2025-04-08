
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>

#include "log.h"
#include "zd.h"

static ZONEDDATA    obj;
static TEMP_CHARGE  subobj;
static unsigned int tick;
static unsigned int tmptt;
static unsigned int g_charge;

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

static float get_timeLen(char * str)
{
    char * substr;
    char * comma;
    char   valstr[32] = {0};
    unsigned int val = 0;
    
    substr = strstr(str, "timeLen");
    comma  = strstr(substr, ",");

    if(comma - substr - 9 > 0)
    {
        memcpy(valstr, substr + 9, comma - substr - 9);
        sscanf(valstr, "%u", &val);
        //if(val)
            //printf(" [temp_charge] timeLen(%s) val(%u)", valstr, val);
    }

    return val;
}

static void start_temp_charge(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    TEMP_CHARGE * sub = (TEMP_CHARGE *)zd->part;

    if((state == VEHICLE_READY) || (state == VEHICLE_CHARGING) || (state == VEHICLE_HEATING))
    {
        if(sub->started)
        {
            log_e(LOG_ZONEDDATA, "temp_charge repetitive start");
            return;
        }
        
        memset(&sub->startUpTime, 0, sizeof(TEMP_CHARGE) - FIELD_OFFSET(TEMP_CHARGE, startUpTime));    
        sub->started = 1;

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;

        if((state == VEHICLE_CHARGING) || (state == VEHICLE_HEATING))
        {
            g_charge = 1;
        }
        log_o(LOG_ZONEDDATA, "temp_charge started at(%u) charge(%u)", sub->startUpTime, g_charge);
    }
    
    return;
}

static unsigned int stop_temp_charge(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    TEMP_CHARGE * sub = (TEMP_CHARGE *)zd->part;
    char printbuf[2048];
    char tempbuf[256];
    unsigned int ii;
    
    if(!sub->started)
    {
        log_e(LOG_ZONEDDATA, "temp_charge not started");
        return 0;
    }

    // format into json format
    memset(printbuf, 0, sizeof(printbuf));
    for(ii = 0; ii < TEMP_ZONES; ii++)
    {        
        memset(tempbuf, 0, sizeof(tempbuf));
        sprintf(tempbuf, "{\"type\":\"%s\",\"timeLen\":%u,\"x\":%u}", g_charge?"TEMP_CHAR":"TEMP_DIS", sub->timeConsume[ii], ii);
        strcat(printbuf, tempbuf);

        /*
            if(ii != TEMP_ZONES - 1){
                strcat(printbuf, ",");
            }
            */
        strcat(printbuf, ",\n");
    }
    
    // save to local file
    zd->save((unsigned char *)printbuf, strlen(printbuf));

    sub->stopUpTime = zd_get_uptime();
    log_o(LOG_ZONEDDATA, "temp_charge stopped at(%u)", sub->stopUpTime);

    sub->started = 0;
    g_charge = 0;
    
    return 0;
}

static void tick_temp_charge(ZONEDDATA * zd, VEHIWORK_STATE state, unsigned int tc)
{
    //TEMP_CHARGE * sub = (TEMP_CHARGE *)zd->part;

    if( (tick += tc) % (subobj.samplePeriod * 10) == 0 )
    {
        float temperature = zd_get_temp(&tmptt);
        unsigned int ii;
        
        for(ii = 0; ii < TEMP_ZONES; ii++)
        {
            //log_i(LOG_ZONEDDATA, "l(%d) r(%d) t(%f) \n", subobj.thresholds[ii], subobj.thresholds[ii+1], temperature);
            if(ii == 0)
            {
                if((temperature >= subobj.thresholds[ii]) && (temperature <= subobj.thresholds[ii + 1]))
                {
                    subobj.timeConsume[ii] += 10;
                    break;
                }
            }
            else
            {
                if((temperature > subobj.thresholds[ii]) && (temperature <= subobj.thresholds[ii + 1]))
                {
                    subobj.timeConsume[ii] += 10;
                    break;
                }
            }
        }

        tick = 0;
    }
    
    return;   
}

static void split_temp_charge(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    TEMP_CHARGE * sub = (TEMP_CHARGE *)zd->part;
    char printbuf[2048];
    char tempbuf[256];
    unsigned int ii;
    
    if(!sub->started)
    {
        log_e(LOG_ZONEDDATA, "temp_charge not started");
        return;
    }

    if((state == VEHICLE_READY) || (state == VEHICLE_CHARGING) || (state == VEHICLE_HEATING))
    {
        // flush current statistic data into file
        memset(printbuf, 0, sizeof(printbuf));
        for(ii = 0; ii < TEMP_ZONES; ii++)
        {        
            memset(tempbuf, 0, sizeof(tempbuf));
            sprintf(tempbuf, "{\"type\":\"%s\",\"timeLen\":%u,\"x\":%u}", g_charge?"TEMP_CHAR":"TEMP_DIS", sub->timeConsume[ii], ii);
            strcat(printbuf, tempbuf);

            strcat(printbuf, ",\n");
        }
        
        zd->save((unsigned char *)printbuf, strlen(printbuf));

        // refresh for a new start
        memset(&sub->startUpTime, 0, sizeof(TEMP_CHARGE) - FIELD_OFFSET(TEMP_CHARGE, startUpTime));    
        sub->started = 1;

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;

        if((state == VEHICLE_CHARGING) || (state == VEHICLE_HEATING))
        {
            g_charge = 1;
        }
        log_o(LOG_ZONEDDATA, "temp_charge splited at(%u) charge(%u)", sub->startUpTime, g_charge);
    }
    
    return;
}

static unsigned int aggr_temp_charge(ZONEDDATA * zd, AGGR_EVT evt, char * str, unsigned int * len)
{
    static unsigned int charge[TEMP_ZONES];
    static unsigned int discharge[TEMP_ZONES];
    static char localbuf[1024];
    unsigned int ii, limit = 0;
    
    switch(evt)
    {
        case AGGR_CLEAR:
        {
            memset(charge, 0, sizeof(charge));
            memset(discharge, 0, sizeof(discharge));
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
            
            if(strstr(localbuf, "TEMP_DIS"))
            {
                unsigned int x = get_x(localbuf);
                
                if(x < TEMP_ZONES)
                {
                    discharge[x] += get_timeLen(localbuf);
                }
                return 1;
            }
            else if(strstr(localbuf, "TEMP_CHAR"))
            {
                unsigned int x = get_x(localbuf);
                
                if(x < TEMP_ZONES)
                {
                    charge[x] += get_timeLen(localbuf);
                }
                return 1;
            }
            else
            {
                
            }
        }
        break;

        case AGGR_RESULT:
        {
            unsigned int cnt = 0;

            if(len)
                limit = *len;
                
            for(ii = 0; ii < TEMP_ZONES; ii++)
            {
                if(discharge[ii])
                {
                    memset(localbuf, 0, sizeof(localbuf));
                    sprintf(localbuf, "{\"type\":\"%s\",\"timeLen\":%u,\"x\":%u},\n", "TEMP_DIS", discharge[ii], ii);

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

            for(ii = 0; ii < TEMP_ZONES; ii++)
            {
                if(charge[ii])
                {
                    memset(localbuf, 0, sizeof(localbuf));
                    sprintf(localbuf, "{\"type\":\"%s\",\"timeLen\":%u,\"x\":%u},\n", "TEMP_CHAR", charge[ii], ii);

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

ZONEDDATA * zd_get_temp_charge(void)
{
    int thresholds[TEMP_ZONES + 1] = {-30, -20, -10, 0, 10, 20, 30, 40, 50, 60};
    
    memset(&obj, 0, sizeof(obj));
    memset(&subobj, 0, sizeof(subobj));
    
    obj.start = (ZD_START)&start_temp_charge;
    obj.stop  = (ZD_STOP)&stop_temp_charge;
    obj.tick  = (ZD_TICK)&tick_temp_charge;
    obj.split = (ZD_SPLIT)&split_temp_charge;
    obj.aggr = (ZD_AGGR)aggr_temp_charge;
    obj.name = "temp_charge";
    obj.part = &subobj;
    obj.inited = 1;
    
    subobj.samplePeriod = ONE_SEC * 10;
    subobj.leftTolerance = 50;
    subobj.rightTolerance = 20; /* 200 milliseconds */
    memcpy(subobj.thresholds, thresholds, sizeof(thresholds));
    
    return &obj;
}

