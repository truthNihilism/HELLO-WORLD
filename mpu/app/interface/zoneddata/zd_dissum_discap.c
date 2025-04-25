
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>

#include "log.h"
#include "zd.h"

static ZONEDDATA  obj;
static DISSUM_DISCAP subobj;
static unsigned int tick;
static unsigned int voltt; /* time tag of the last reception of this signal */
static unsigned int curtt; /* time tag of the last reception of this signal */
static unsigned int spdtt; /* time tag of the last reception of this signal */
static unsigned int miltt;

static unsigned int signal_on_time(ZONEDDATA * zd)
{
    DISSUM_DISCAP * sub = (DISSUM_DISCAP *)zd->part;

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

static void start_dissum_discap(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    DISSUM_DISCAP * sub = (DISSUM_DISCAP *)zd->part;

    if(state == VEHICLE_READY)
    {
        if(sub->started)
        {
            log_e(LOG_ZONEDDATA, "dissum_discap repetitive start");
            return;
        }
        
        memset(&sub->startUpTime, 0, sizeof(DISSUM_DISCAP) - FIELD_OFFSET(DISSUM_DISCAP, startUpTime));    
        sub->started = 1;

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        tick = 0;

        zd_load_para(&sub->startMil, ZD_PARA_STARTMIL);
        zd_load_para(&sub->endMil,   ZD_PARA_ENDMIL);
        zd_load_para(&sub->dissum,   ZD_PARA_DISSUM);
        zd_load_para(&sub->discap,   ZD_PARA_DISCAP);
        zd_load_para(&sub->tripTime, ZD_PARA_TRIPTIME);
        zd_load_para(&sub->idleTime, ZD_PARA_IDLETIME);

        if(sub->startMil == 0)
        {
            sub->startMil = zd_get_odo(&miltt) * 10;
        }
        log_o(LOG_ZONEDDATA, "sub->startMil(%lf)", sub->startMil);
        sub->curMil = sub->startMil;
        
        log_o(LOG_ZONEDDATA, "dissum_discap started at(%u)", sub->startUpTime);
    }
    
    return;
}

static unsigned int stop_dissum_discap(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    DISSUM_DISCAP * sub = (DISSUM_DISCAP *)zd->part;
    
    if(!sub->started)
    {
        log_e(LOG_ZONEDDATA, "dissum_discap not started");
        return 0;
    }
    sub->endMil = zd_get_odo(&miltt) * 10;
    log_o(LOG_ZONEDDATA, "sub->startMil(%lf)", sub->startMil);
    log_o(LOG_ZONEDDATA, "sub->endMil(%lf)", sub->endMil);

    zd_save_para((void *)&sub->startMil, ZD_PARA_STARTMIL);
    zd_save_para((void *)&sub->endMil,   ZD_PARA_ENDMIL);
    zd_save_para((void *)&sub->dissum,   ZD_PARA_DISSUM);
    zd_save_para((void *)&sub->discap,   ZD_PARA_DISCAP);
    zd_save_para((void *)&sub->tripTime, ZD_PARA_TRIPTIME);
    zd_save_para((void *)&sub->idleTime, ZD_PARA_IDLETIME);

    sub->stopUpTime = zd_get_uptime();
    log_o(LOG_ZONEDDATA, "dissum_discap stopped at(%u)", sub->stopUpTime);

    sub->started = 0;
    return 0;
}

static void tick_dissum_discap(ZONEDDATA * zd, VEHIWORK_STATE state, unsigned int tc)
{
    DISSUM_DISCAP * sub = (DISSUM_DISCAP *)zd->part;

    if(state != VEHICLE_READY)
    {
        return;
    }
    
    if( ((tick += tc) % (subobj.samplePeriod * 10) == 0) || (sub->waitmore && (++sub->waittick <= sub->rightTolerance)) )
    {
        double voltage = zd_get_voltage(&voltt);
        double current = zd_get_current(&curtt);
        double speed = zd_get_speed(&spdtt);
        //double sumMil = zd_get_odo(&miltt);

        log_i(LOG_ZONEDDATA, "upt(%u) cupt(%u) tick(%u) vol(%f) cur(%f) spd(%f)", zd_get_uptime(), sub->curUpTime, tick, voltage, current, speed);
        if(signal_on_time(zd))
        {
            if(current > 0)
            {
                subobj.dissum += voltage * current * 1.0f / (3.6 * 10000); /* J -> 0.01kwh   1kwh = 3.6 * 1000000 J*/
                subobj.discap += current / 360; /* 0.1Ah */
            }
            
            if(speed > 1.0){
                subobj.tripTime++;
            }else{
                subobj.idleTime++;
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

static void split_dissum_discap(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    DISSUM_DISCAP * sub = (DISSUM_DISCAP *)zd->part;
    double dissum, discap, tripTime, idleTime, startMil, endMil; 
    //double startMil, endMil;
    char tempbuf[512];

    if(!subobj.dissum)
    {
        log_o(LOG_ZONEDDATA, "dissum_discap not splited due to no data, but yet to save");
        //return;
    }
    
    memset(tempbuf, 0, sizeof(tempbuf));
    if(sub->started)
    {
        sub->endMil = zd_get_odo(&miltt) * 10;
        //log_o(LOG_ZONEDDATA, "sub->endMil(%lf)", sub->endMil);
        sprintf(tempbuf, "],\"datas\":\n{\"startMil\":%u,\n\"endMil\":%u,\n\"tripTime\":%u,\n\"idleTime\":%u,\n\"dissum\":%d,\n\"discap\":%d,\n}", \
                          (unsigned int)sub->startMil, (unsigned int)sub->endMil, (unsigned int)sub->tripTime, (unsigned int)sub->idleTime, (unsigned int)sub->dissum, (unsigned int)sub->discap);
        zd->save((unsigned char *)tempbuf, strlen(tempbuf));
        //sprintf(tempbuf, "],\n{\"startMil\":%u,\"endMil\":%u,\"tripTime\":%u,\"idleTime\":%u,\"dissum\":%d,\"discap\":%d}\n}", \
                          //(unsigned int)sub->startMil, (unsigned int)sub->endMil, (unsigned int)sub->tripTime, (unsigned int)sub->idleTime, (unsigned int)sub->dissum, (unsigned int)sub->discap);
        //zd->save((unsigned char *)tempbuf, strlen(tempbuf));
    }
    else
    {
        dissum = discap = tripTime = idleTime = startMil = endMil = 0;

        zd_load_para(&startMil, ZD_PARA_STARTMIL);
        zd_load_para(&endMil,   ZD_PARA_ENDMIL);
        zd_load_para(&dissum,   ZD_PARA_DISSUM);
        zd_load_para(&discap,   ZD_PARA_DISCAP);
        zd_load_para(&tripTime, ZD_PARA_TRIPTIME);
        zd_load_para(&idleTime, ZD_PARA_IDLETIME);
        #if 0
        sprintf(tempbuf, "],\"datas\":\n{\"startMil\":%u,\"endMil\":%u,\"tripTime\":%u,\"idleTime\":%u,\"dissum\":%d,\"discap\":%d}\n}", \
                          (unsigned int)startMil, (unsigned int)endMil, (unsigned int)tripTime, (unsigned int)idleTime, (unsigned int)dissum, (unsigned int)discap);
        zd->append((unsigned char *)tempbuf, strlen(tempbuf));
        #endif
        sprintf(tempbuf, "],\"datas\":\n{\"startMil\":%u,\n\"endMil\":%u,\n\"tripTime\":%u,\n\"idleTime\":%u,\n\"dissum\":%d,\n\"discap\":%d,\n}", \
                          (unsigned int)startMil, (unsigned int)endMil, (unsigned int)tripTime, (unsigned int)idleTime, (unsigned int)dissum, (unsigned int)discap);
        zd->append((unsigned char *)tempbuf, strlen(tempbuf));
    }

    dissum = discap = tripTime = idleTime = startMil = endMil = 0;
    zd_save_para((void *)&startMil, ZD_PARA_STARTMIL);
    zd_save_para((void *)&endMil, ZD_PARA_ENDMIL);
    zd_save_para((void *)&dissum, ZD_PARA_DISSUM);
    zd_save_para((void *)&discap, ZD_PARA_DISCAP);
    zd_save_para((void *)&tripTime, ZD_PARA_TRIPTIME);
    zd_save_para((void *)&idleTime, ZD_PARA_IDLETIME);
    sub->discap = sub->dissum = sub->tripTime = sub->idleTime = sub->startMil = sub->endMil = 0;
    
    if(sub->started)
    {
        // refresh for a new start if currently has already been started
        memset(&sub->startUpTime, 0, sizeof(DISSUM_DISCAP) - FIELD_OFFSET(DISSUM_DISCAP, startUpTime));    
        sub->started = 1;

        sub->startUpTime = zd_get_uptime();
        sub->curUpTime = sub->startUpTime;
        if(sub->startMil == 0)
        {
            sub->startMil = zd_get_odo(&miltt) * 10;
            sub->curMil = sub->startMil;
        }
        tick = 0;
        
        log_o(LOG_ZONEDDATA, "dissum_discap splited at(%u) with start refresh", sub->startUpTime);
    }
    else
    {
        log_o(LOG_ZONEDDATA, "dissum_discap splited at(%u)", sub->startUpTime);
    }
    
    return;
}

ZONEDDATA * zd_get_dissum_discap(void)
{    
    memset(&obj, 0, sizeof(obj));
    memset(&subobj, 0, sizeof(subobj));
    
    obj.start = (ZD_START)&start_dissum_discap;
    obj.stop  = (ZD_STOP)&stop_dissum_discap;
    obj.tick  = (ZD_TICK)&tick_dissum_discap;
    obj.split = (ZD_SPLIT)&split_dissum_discap;
    obj.name = "dissum_discap";
    obj.part = &subobj;
    obj.inited = 1;
    
    subobj.samplePeriod = ONE_SEC;
    subobj.leftTolerance = 50;
    subobj.rightTolerance = 20; /* 200 milliseconds */
    
    return &obj;
}

