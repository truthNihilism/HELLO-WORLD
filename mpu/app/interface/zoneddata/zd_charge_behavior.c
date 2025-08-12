
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>

#include "log_038.h"
#include "zd.h"

#define COUNT_DOWN_NUM (1)

static ZONEDDATA  obj;
static CHARGE_BEHAVIOR subobj;
static unsigned int tick;
static unsigned int voltt; /* time tag of the last reception of this signal */
static unsigned int curtt; /* time tag of the last reception of this signal */
static unsigned int temptt; /* time tag of the last reception of this signal */
static unsigned int tripTimeBetweenChg; /* trip time sum in between two charges */
static double       lastChgStartTemp;

static unsigned int signal_on_time(ZONEDDATA * zd)
{
    CHARGE_BEHAVIOR * sub = (CHARGE_BEHAVIOR *)zd->part;

    if(sub->waitmore)
    {
        unsigned int dueTimeMax = sub->curUpTime + sub->samplePeriod * 10 + sub->rightTolerance;
        unsigned int dueTimeMin = sub->curUpTime + sub->samplePeriod * 10 - sub->leftTolerance;
        
        if( (voltt >= dueTimeMin && voltt <= dueTimeMax) && \
             (curtt >= dueTimeMin && curtt <= dueTimeMax) && \
             (temptt >= dueTimeMin && temptt <= dueTimeMax) )
            
        {
            return 1;
        }
    }
    else
    {
        unsigned int nextDueTime = sub->curUpTime + sub->samplePeriod * 10;
        
        if( ((voltt + sub->leftTolerance) >= nextDueTime) && \
            ((curtt + sub->leftTolerance) >= nextDueTime) && \
            ((temptt + sub->leftTolerance) >= nextDueTime) )
        {
            return 1;
        }
    }
            
    return 0;
}

static double average_heat_temp(ZONEDDATA * zd)
{
    CHARGE_BEHAVIOR * sub = (CHARGE_BEHAVIOR *)zd->part;
    unsigned int arrayCnt = (sizeof(subobj.heatTemp) / sizeof(double));
    
    if(sub->curSum == arrayCnt)
    {
        double tempsum = 0;
        int ii = 0;
        
        for(; ii < arrayCnt; ii++)
        {
            tempsum += sub->heatTemp[ii];
        }

        return tempsum / arrayCnt;
    }

    return 0;
}

static void start_charge_behavior(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    CHARGE_BEHAVIOR * sub = (CHARGE_BEHAVIOR *)zd->part;

    if(state == VEHICLE_READY)
    {
        zd_load_para(&tripTimeBetweenChg, ZD_PARA_TRIPTIMEBC);
    }
    
    if((state == VEHICLE_HEATING) || (state == VEHICLE_CHARGING))
    {
        if(!sub->postpone)
        {
            if(sub->started)
            {
                log_e(LOG_ZONEDDATA, "charge_behavior repetitive start");
                return;
            }

            memset(&sub->startUpTime, 0, sizeof(CHARGE_BEHAVIOR) - FIELD_OFFSET(CHARGE_BEHAVIOR, startUpTime));    
            sub->started = 1;

            sub->startUpTime = zd_get_uptime();
            sub->curUpTime = sub->startUpTime;
            tick = 0;

            if(state == VEHICLE_HEATING)
            {
                sub->heating = 1;
                sub->cntdown = COUNT_DOWN_NUM;

                // record heat starting time
                sub->heatStartTime = zd_get_timesec();
                //sub->heatStartTemp = zd_get_temp(0);
            }
            else
            {
                unsigned int lastStopTime = 0;
                
                sub->heating = 0;
                // record charge starting time
                sub->chgStartTime = zd_get_timesec();
                sub->chgStartTemp = zd_get_temp(0);
                sub->chgMaxTemp = sub->chgStartTemp;

                /* if apart from last charge end less than 10 mins, then use the starttemp of last time to overwrite it of this time */
                zd_load_para((void *)&lastStopTime,  ZD_PARA_LASTCHG_ENDTIME);
                if(lastChgStartTemp && (sub->chgStartTime < lastStopTime + 10 * 60))
                {
                    sub->chgStartTemp = lastChgStartTemp;
                }
                lastChgStartTemp = sub->chgStartTemp;
            }
            
            sub->chgMode = (unsigned int)zd_get_chgMode(0);
            if(sub->chgMode)
            {
                if(sub->chgMode == 1){
                    sub->chgMode = 2;
                }else if(sub->chgMode == 2){
                    sub->chgMode = 1;
                }else{
                    // do nothing
                }
            }
            
            sub->startSOC = zd_get_soc(0);
            sub->startMileage = zd_get_odo(0);
            
            log_o(LOG_ZONEDDATA, "charge_behavior started at(%u) with heating(%u) chgmode(%u)", sub->startUpTime, sub->heating, sub->chgMode);
        }
        else
        {
            unsigned int lastStopTime = 0;
            
            sub->heating =  0;
            sub->postpone = 0;
            // record charge starting time
            sub->chgStartTime = zd_get_timesec();
            sub->chgStartTemp = zd_get_temp(0);
            sub->chgMaxTemp = sub->chgStartTemp;

            /* if apart from last charge end less than 10 mins, then use the starttemp of last time to overwrite it of this time */
            zd_load_para((void *)&lastStopTime,  ZD_PARA_LASTCHG_ENDTIME);
            if(lastChgStartTemp && (sub->chgStartTime < lastStopTime + 10 * 60))
            {
                sub->chgStartTemp = lastChgStartTemp;
            }
            lastChgStartTemp = sub->chgStartTemp;
        }
    }
    
    return;
}

static void save_para_after_chg(ZONEDDATA * zd)
{
    CHARGE_BEHAVIOR * sub = (CHARGE_BEHAVIOR *)zd->part;
    double soc = zd_get_soc(0);
    double mileage = sub->startMileage;
    
    // save to a seperate file and save ending time, soc, location, mileage
    zd_save_para((void *)&soc,   ZD_PARA_LASTCHG_ENDSOC);
    zd_save_para((void *)&mileage, ZD_PARA_LASTCHG_MILEAGE);
    
    if(zd_get_fixState() == RET_SUCC)
    {
        int latitude = zd_get_latitude();
        int longitude = zd_get_longitude();
        
        zd_save_para((void *)&latitude, ZD_PARA_LASTCHG_LAT);
        zd_save_para((void *)&longitude, ZD_PARA_LASTCHG_LON);
    }
    else
    {
        int invpos = 0xffffffff;
        zd_save_para((void *)&invpos, ZD_PARA_LASTCHG_LAT);
        zd_save_para((void *)&invpos, ZD_PARA_LASTCHG_LON);
    }
}

static char * print_chgevt(ZONEDDATA * zd)
{
    static char buf[2048];
    
    CHARGE_BEHAVIOR * sub = (CHARGE_BEHAVIOR *)zd->part;
    double pRate = 0;
    int powerRate = 0;
    int heatRate = 0;
    int lon = 0, lat = 0;
    double soc = zd_get_soc(0);
    double mileage = sub->startMileage;
    
    int lastLat = 0, lastLon = 0;
    double lastSoc = 0;
    double lastMileage = 0;
    unsigned int lastStopTime = 0;

    char chgstm[32] = {0};
    char chgetm[32] = {0};
    char heatstm[32] = {0};
    char heatetm[32] = {0};
    char lchgetm[32] = {0};

    char * overallstm = 0;
    
    if(sub->stopUpTime > sub->startUpTime)
    {
        if(sub->chgTime){
            pRate = sub->chgsum * (60) / sub->chgTime;
        }else{
            pRate = 0;
        }
        powerRate = (int)(pRate + 0.5);
        log_o(LOG_ZONEDDATA, "start(%u) stop(%u) powerRate(%f)", sub->startUpTime, sub->stopUpTime, pRate);
    }

    if(sub->stopUpTime > sub->startUpTime)
    {
        if(sub->heatTime && sub->tempSampled){
            heatRate = (int)((sub->heatStopTemp - sub->heatStartTemp) * (3600) / sub->heatTime + 0.5);
        }else{
            heatRate = 0;
        }
    }

    if(zd_get_fixState() == RET_SUCC)
    {
        lat = zd_get_latitude();
        lon = zd_get_longitude();
    }
    else
    {
        int invpos = 0xffffffff;
        lat = invpos;
        lon = invpos;
    }

    zd_load_para((void *)&lastStopTime,  ZD_PARA_LASTCHG_ENDTIME);
    zd_load_para((void *)&lastSoc,       ZD_PARA_LASTCHG_ENDSOC);
    zd_load_para((void *)&lastMileage,   ZD_PARA_LASTCHG_MILEAGE);
    zd_load_para((void *)&lastLat,       ZD_PARA_LASTCHG_LAT);
    zd_load_para((void *)&lastLon,       ZD_PARA_LASTCHG_LON);

    strcpy(chgstm,  zd_get_timestr(sub->chgStartTime));
    strcpy(chgetm,  zd_get_timestr(sub->chgStopTime) );
    strcpy(heatstm, zd_get_timestr(sub->heatStartTime));
    strcpy(heatetm, zd_get_timestr(sub->heatStopTime));
    strcpy(lchgetm, zd_get_timestr(lastStopTime));

    overallstm = chgstm;
    if(sub->heatStartTime)
    {
        overallstm = heatstm;
    }
    
    // print to buffer
    memset(buf, 0, sizeof(buf));
    sprintf(buf, "[{ \"type\":\"CHARGE_DONE\", \"trigTime\":\"%s\", \"chargeType\":%u, \"startSOC\":%u, \"startTime\":\"%s\", \"endTime\":\"%s\", \
\"powerSum\":%u, \"powerRate\":%u, \"startTemp\":%u, \"maxTemp\":%u, \
\"heatTemp\":%u, \"startHeat\":\"%s\", \"endHeat\":\"%s\", \"heatRate\":%d, \
\"mileage\":%u, \"lng\":%d, \"lati\":%d, \"preETime\":\"%s\", \
\"preSoc\":%u, \"preLong\":%d, \"preLati\":%d, \"preMil\":%u, \
\"timeDiff\":%u }]", \
                    overallstm, sub->chgMode, (unsigned int)sub->startSOC, chgstm, chgetm, \
                    (unsigned int)sub->chgsum,  (unsigned int)powerRate, (unsigned int)sub->chgStartTemp + 30, (unsigned int)sub->chgMaxTemp + 30, \
                    (unsigned int)sub->heatStartTemp + 30, heatstm, heatetm, heatRate, \
                    (unsigned int)(sub->startMileage * 10), lon, lat, lchgetm, \
                    (unsigned int)lastSoc, lastLon, lastLat, (unsigned int)(lastMileage * 10), \
                    tripTimeBetweenChg / 100);
    
    //  overwrite ending time, soc, location, mileage of last time by this time
    if(sub->heating)
    {
        zd_save_para((void *)&sub->heatStopTime, ZD_PARA_LASTCHG_ENDTIME);
    }
    else
    {
        zd_save_para((void *)&sub->chgStopTime, ZD_PARA_LASTCHG_ENDTIME);
    }
    soc = 0; mileage = 0; lat = 0; lon = 0;
    zd_save_para((void *)&soc,     ZD_PARA_LASTCHG_ENDSOC);
    zd_save_para((void *)&mileage, ZD_PARA_LASTCHG_MILEAGE);
    zd_save_para((void *)&lat,     ZD_PARA_LASTCHG_LAT);
    zd_save_para((void *)&lon,     ZD_PARA_LASTCHG_LON);

    tripTimeBetweenChg = 0;
    zd_save_para((void *)&tripTimeBetweenChg, ZD_PARA_TRIPTIMEBC);

    return buf;
}

static unsigned int stop_charge_behavior(ZONEDDATA * zd, VEHIWORK_STATE state)
{
    CHARGE_BEHAVIOR * sub = (CHARGE_BEHAVIOR *)zd->part;
    VEHIWORK_STATE nextState;

    if(state == VEHICLE_READY)
    {
        zd_save_para((void *)&tripTimeBetweenChg, ZD_PARA_TRIPTIMEBC);
        return 0;
    }
    
    if(!sub->started)
    {
        //log_e(LOG_ZONEDDATA, "charge_behavior not started");
        return 0;
    }

    if(sub->heating && !sub->heatStopTime)
    {
        sub->heatStopTime = zd_get_timesec();
    }

    if(!sub->heating && !sub->chgStopTime)
    {
        sub->chgStopTime = zd_get_timesec() - 3;
    }
    
    if((state == VEHICLE_HEATING) && sub->heating == 1 && sub->cntdown)
    {
        sub->cntdown--;
        log_o(LOG_ZONEDDATA, "heating %u, cntdown %u", sub->heating, sub->cntdown);
        return 1;
    }

    if(sub->heating == 1)
    {
        nextState = zd->getNextState();
        log_o(LOG_ZONEDDATA, "nextState %d", nextState);
        
        if(nextState == VEHICLE_CHARGING)
        {
            // delay all report to following CHARGING state
            log_o(LOG_ZONEDDATA, "charge_behavior report postponed");
            sub->postpone = 1;
            sub->heatStopTemp = average_heat_temp(zd);
        }
        else if(nextState == VEHICLE_HEATING)
        {
            // back again to HEAT state
            sub->postpone = 0;
            sub->cntdown = COUNT_DOWN_NUM;
            sub->heatStopTime = 0;
            log_o(LOG_ZONEDDATA, "charge_behavior back again to HEAT");
        }
        else
        {            
            // generate an instant report since no CHARGING following
            log_o(LOG_ZONEDDATA, "charge_behavior generating instant report");
            sub->stopUpTime = zd_get_uptime();
            sub->heatStopTemp = average_heat_temp(zd);
            
            if(sub->stopUpTime >= sub->startUpTime + 2 * 60 * 100)
            {
                char * evt = print_chgevt(zd);
                save_para_after_chg(zd);
                zd->saveevt((unsigned char*)evt, strlen(evt));
                            
                log_o(LOG_ZONEDDATA, "charge_behavior(h) stopped at(%u) with report generated", sub->stopUpTime);
            }
            else
            {
                log_o(LOG_ZONEDDATA, "charge_behavior(h) stopped at(%u) no report due to short time", sub->stopUpTime);
            }
            sub->postpone = 0;
            sub->started = 0;
        }
    }
    else
    {
        sub->stopUpTime = zd_get_uptime();
        
        if(zd_get_uptime() > 300)
            sub->stopUpTime = zd_get_uptime() - 300;
        
        if(sub->stopUpTime >= sub->startUpTime + 5 * 60 * 100)
        {
            char * evt = print_chgevt(zd);
            save_para_after_chg(zd);
            zd->saveevt((unsigned char*)evt, strlen(evt));
            
            log_o(LOG_ZONEDDATA, "charge_behavior(hc) stopped at(%u) with report generated", sub->stopUpTime);
        }
        else
        {
            log_o(LOG_ZONEDDATA, "charge_behavior(hc) stopped at(%u) no report due to short time", sub->stopUpTime);
        }
        sub->started = 0;
    }
    
    return 0;
}

static void tick_charge_behavior(ZONEDDATA * zd, VEHIWORK_STATE state, unsigned int tc)
{
    CHARGE_BEHAVIOR * sub = (CHARGE_BEHAVIOR *)zd->part;

    if(state == VEHICLE_READY)
    {
        tripTimeBetweenChg++;
    }
    
    if((state == VEHICLE_HEATING) || (state == VEHICLE_CHARGING))
    {
        if( ((tick += tc) % (subobj.samplePeriod * 10) == 0) || (sub->waitmore && (++sub->waittick <= sub->rightTolerance)) )
        {
            double voltage = zd_get_voltage(&voltt);
            double current = zd_get_current(&curtt);
            double temp = zd_get_temp(&temptt);

            if(zd_get_uptime() < sub->startUpTime + 60 * 100){
                if(!sub->chgMode){
                    sub->chgMode = (unsigned int)zd_get_chgMode(0);
                    if(sub->chgMode){
                        if(sub->chgMode == 1){
                            sub->chgMode = 2;
                        }else if(sub->chgMode == 2){
                            sub->chgMode = 1;
                        }else{
                            // do nothing
                        }
                    }
                }

                if(state == VEHICLE_CHARGING){
                    if(!sub->chgStartTemp){
                        sub->chgStartTemp = zd_get_temp(0);
                        sub->chgMaxTemp = sub->chgStartTemp;
                        lastChgStartTemp = sub->chgStartTemp;
                    }
                }
            }
            
            if(signal_on_time(zd))
            {
                if(current < 0)
                {
                    current = (-current);
                    subobj.chgsum += voltage * current * 1.0f / (3600 * 10); /* J -> 0.01kwh   1kwh = 3.6 * 1000000 J*/
                }
                
                subobj.chgTime++;
                
                if(state == VEHICLE_HEATING)
                {
                    subobj.heatTime++;
                }

                log_i(LOG_ZONEDDATA, "upt(%u) cupt(%u) chgsum(%f) chgTime(%f) vol(%f) cur(%f) temp(%f)", zd_get_uptime(), sub->curUpTime, subobj.chgsum, subobj.chgTime, voltage, current, temp);

                if(!subobj.heating)
                {
                    if(temp > subobj.chgMaxTemp)
                    {
                        subobj.chgMaxTemp = temp;
                    }
                }
                else
                {
                    unsigned int arrayCnt = (sizeof(subobj.heatTemp) / sizeof(double));

                    if(subobj.curSum < arrayCnt)
                    {
                        unsigned int curIdx  = (subobj.curHead + subobj.curSum) % arrayCnt;
                        
                        subobj.heatTemp[curIdx] = temp;
                        subobj.curSum++;
                    }
                    else
                    {
                        unsigned int curIdx   = subobj.curHead;
                        
                        subobj.heatTemp[curIdx] = temp;
                        subobj.curHead = (subobj.curHead + 1) % arrayCnt;

                        if(!sub->heatStartTemp)
                        {
                            sub->heatStartTemp = average_heat_temp(zd);
                            sub->tempSampled = 1;
                        }
                    }
                }
                
                if(sub->waitmore){
                    sub->curUpTime = sub->curUpTime1;
                    log_i(LOG_ZONEDDATA, "summed at(%u) with roffset(%u) voltt(%u) curtt(%u) temptt(%u) \n", sub->curUpTime, sub->waittick, voltt, curtt, temptt);
                }else{
                    sub->curUpTime = zd_get_uptime();
                    log_i(LOG_ZONEDDATA, "summed at(%u) with loffset voltt(%u) curtt(%u) temptt(%u) \n", sub->curUpTime, voltt, curtt, temptt);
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
    }
    
    return;
}

static void split_charge_behavior(ZONEDDATA * zd, VEHIWORK_STATE state)
{    
    return;
}

ZONEDDATA * zd_get_charge_behavior(void)
{    
    memset(&obj, 0, sizeof(obj));
    memset(&subobj, 0, sizeof(subobj));
    
    obj.start = (ZD_START)&start_charge_behavior;
    obj.stop  = (ZD_STOP)&stop_charge_behavior;
    obj.tick  = (ZD_TICK)&tick_charge_behavior;
    obj.split = (ZD_SPLIT)&split_charge_behavior;
    obj.name = "charge_behavior";
    obj.part = &subobj;
    obj.inited = 1;
    
    subobj.samplePeriod = ONE_SEC;
    subobj.leftTolerance = 50;
    subobj.rightTolerance = 20; /* 200 milliseconds */
    
    return &obj;
}

