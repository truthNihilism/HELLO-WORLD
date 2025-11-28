
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>

#include "log_038.h"
#include "zd.h"

static ZONEDDATA    obj;
static TEMP_MOTOR  subobj;
static unsigned int tick;
static unsigned int tmptt;
static unsigned int spdtt; /* time tag of the last reception of this signal */
static unsigned int start_time; 

static unsigned int signal_on_time(ZONEDDATA * zd)
{
    TEMP_MOTOR * sub = (TEMP_MOTOR *)zd->part;

    if(sub->waitmore)
    {
        unsigned int dueTimeMax = sub->curUpTime + sub->samplePeriod * 10 + sub->rightTolerance;
        unsigned int dueTimeMin = sub->curUpTime + sub->samplePeriod * 10 - sub->leftTolerance;
        
        if( (tmptt >= dueTimeMin && tmptt <= dueTimeMax) && \
            (spdtt >= dueTimeMin && spdtt <= dueTimeMax) ) 
        {
            return 1;
        }
    }
    else
    {
        unsigned int nextDueTime = sub->curUpTime + sub->samplePeriod * 10;
        
        if( ((tmptt + sub->leftTolerance) >= nextDueTime) && \
            ((spdtt + sub->leftTolerance) >= nextDueTime))
        {
            return 1;
        }
    }
            
    return 0;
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
            //printf(" [temp_motor] timeLen(%s) val(%u)", valstr, val);
    }

    return val;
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
        if(val)
            log_o(LOG_ZONEDDATA," [accel_peak] mileage(%s) val(%f)", valstr, val);
    }

    return val;
}

static void start_temp_motor(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    TEMP_MOTOR * sub = (TEMP_MOTOR *)zd->part;

    if((state == VEHICLE_READY))
    {
        if(sub->started)
        {
            log_e(LOG_ZONEDDATA, "temp_motor repetitive start");
            return;
        }
        
        memset(&sub->startUpTime, 0, sizeof(TEMP_MOTOR) - FIELD_OFFSET(TEMP_MOTOR, startUpTime));    
        sub->started = 1;

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;
        start_time = zd_get_uptime();
        log_o(LOG_ZONEDDATA, "start_time %u",start_time);
        log_o(LOG_ZONEDDATA, "temp_motor started at(%u)", sub->startUpTime);
    }
    
    return;
}

static unsigned int stop_temp_motor(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    TEMP_MOTOR * sub = (TEMP_MOTOR *)zd->part;
    char printbuf[2048];
    char tempbuf[256];
    unsigned int ii;
    
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "temp_motor not started");
        return 0;
    }

    // format into json format
    memset(printbuf, 0, sizeof(printbuf));
    for(ii = 0; ii < MOTOR_TEMP_ZONES; ii++)
    {   
        if(zd_get_uptime() - start_time < 5 * 60 * 1000) 
        {
            log_o(LOG_ZONEDDATA, "temp_motor < 5min.");
            break;
        }   
        memset(tempbuf, 0, sizeof(tempbuf));
        sprintf(tempbuf, "{\"type\":\"ELE_WATEMP\",\"mileage\":%f,\"timeLen\":%u,\"x\":%u}",sub->mileage[ii], sub->timeConsume[ii], ii);
        strcat(printbuf, tempbuf);
        
        // if(ii != MOTOR_TEMP_ZONES - 1){
        //     strcat(printbuf, ",");
        // }
        
        strcat(printbuf, ",\n");
    }
    
    // save to local file
    zd->save((unsigned char *)printbuf, strlen(printbuf));

    sub->stopUpTime = zd_get_uptime();
    log_o(LOG_ZONEDDATA, "temp_motor stopped at(%u)", sub->stopUpTime);

    sub->started = 0;
    
    return 0;
}

static void tick_temp_motor(ZONEDDATA * zd, VEHIWORK_STATE state, unsigned int tc)
{
    TEMP_MOTOR * sub = (TEMP_MOTOR *)zd->part;

    if(state != VEHICLE_READY)
    {
        return;
    }

    if(((tick += tc) % (subobj.samplePeriod * 10) == 0) || (sub->waitmore && (++sub->waittick <= sub->rightTolerance)) )
    {
        int temperature = zd_get_motor_temp(&tmptt);       
        float speed = zd_get_motor_speed(&spdtt);
        log_i(LOG_ZONEDDATA,"temp(%d) speed(%f)",temperature,speed);
        if(signal_on_time(zd))
        {
            unsigned int ii;
            for(ii = 0; ii < MOTOR_TEMP_ZONES; ii++)
            {
                if(ii == 0)
                {
                    if((temperature < subobj.thresholds[ii + 1]))
                    {
                        subobj.mileage[ii] += (speed / 3.6f * 1.0f);
                        subobj.timeConsume[ii] += 10;
                        log_i(LOG_ZONEDDATA, "mile(%f) delta(%f), pwrConsume(%d)",subobj.mileage[ii], (speed / 3.6f * 1.0f), subobj.timeConsume[ii]);
                        log_i(LOG_ZONEDDATA, "**temperature(%d) thresholds0(%u) thresholds1(%u)",
                                                temperature,subobj.thresholds[ii],subobj.thresholds[ii+1]);    
                        break;
                    }
                }
                else
                {
                    if((temperature >= subobj.thresholds[ii]) && (temperature < subobj.thresholds[ii + 1]))
                    {
                        subobj.mileage[ii] += (speed / 3.6f * 1.0f);
                        subobj.timeConsume[ii] += 10;
                        log_i(LOG_ZONEDDATA, "mile(%f) delta(%f), pwrConsume(%d)",subobj.mileage[ii], (speed / 3.6f * 1.0f), subobj.timeConsume[ii]);
                        log_i(LOG_ZONEDDATA, "***temperature(%u) thresholds0(%u) thresholds1(%u)",
                                                temperature, subobj.thresholds[ii],subobj.thresholds[ii+1]);                                      
                        break;
                    }
                }
            }
            
            if(sub->waitmore)
            {
                sub->curUpTime = sub->curUpTime1;
            }
            else
            {
                sub->curUpTime = zd_get_uptime();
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

static void split_temp_motor(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    TEMP_MOTOR * sub = (TEMP_MOTOR *)zd->part;
    char printbuf[2048];
    char tempbuf[256];
    unsigned int ii;
    
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "temp_motor not started");
        return;
    }

    if(state == VEHICLE_READY)
    {
        // flush current statistic data into file
        memset(printbuf, 0, sizeof(printbuf));
        for(ii = 0; ii < MOTOR_TEMP_ZONES; ii++)
        {    
            log_o(LOG_ZONEDDATA, "sub->mileage[ii]   (%f)", sub->mileage[ii]   ); 
            memset(tempbuf, 0, sizeof(tempbuf));
            sprintf(tempbuf, "{\"type\":\"ELE_WATEMP\",\"mileage\":%f,\"timeLen\":%u,\"x\":%u}",sub->mileage[ii], sub->timeConsume[ii], ii);
            strcat(printbuf, tempbuf);

            strcat(printbuf, ",\n");
        }
        
        zd->save((unsigned char *)printbuf, strlen(printbuf));

        // refresh for a new start
        memset(&sub->startUpTime, 0, sizeof(TEMP_MOTOR) - FIELD_OFFSET(TEMP_MOTOR, startUpTime));    
        sub->started = 1;

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;

        log_o(LOG_ZONEDDATA, "temp_motor splited at(%u)", sub->startUpTime);
    }
    
    return;
}

static unsigned int aggr_temp_motor(ZONEDDATA * zd, AGGR_EVT evt, char * str, unsigned int * len)
{
    static unsigned int temp[MOTOR_TEMP_ZONES];
    static float mileage[SPEED_ZONES];
    static char localbuf[1024];
    unsigned int ii, limit = 0;
    
    switch(evt)
    {
        case AGGR_CLEAR:
        {
            memset(temp, 0, sizeof(temp));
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
            
            if(strstr(localbuf, "ELE_WATEMP"))
            {
                unsigned int x = get_x(localbuf);
                
                if(x < MOTOR_TEMP_ZONES)
                {
                    mileage[x] += get_mileage(localbuf);
                    temp[x] += get_timeLen(localbuf);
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

            for(ii = 0; ii < MOTOR_TEMP_ZONES; ii++)
            {
                if(temp[ii])
                {
                    memset(localbuf, 0, sizeof(localbuf));
                    log_o(LOG_ZONEDDATA, "mileage[%d](%f)m",ii, mileage[ii]   ); 
                    sprintf(localbuf, "{\"type\":\"ELE_WATEMP\",\"mileage\":%u,\"timeLen\":%u,\"x\":%u},\n", (unsigned int)(mileage[ii] / 100), temp[ii], ii);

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

ZONEDDATA * zd_get_temp_motor(void)
{
    int thresholds[MOTOR_TEMP_ZONES + 1] = {-40, 50, 56, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 81, 215};
    
    memset(&obj, 0, sizeof(obj));
    memset(&subobj, 0, sizeof(subobj));
    
    obj.start = (ZD_START)&start_temp_motor;
    obj.stop  = (ZD_STOP)&stop_temp_motor;
    obj.tick  = (ZD_TICK)&tick_temp_motor;
    obj.split = (ZD_SPLIT)&split_temp_motor;
    obj.aggr = (ZD_AGGR)aggr_temp_motor;
    obj.name = "temp_motor";
    obj.part = &subobj;
    obj.inited = 1;
    
    subobj.samplePeriod = ONE_SEC;
    subobj.leftTolerance = 50;
    subobj.rightTolerance = 20; /* 200 milliseconds */
    memcpy(subobj.thresholds, thresholds, sizeof(thresholds));
    
    return &obj;
}

