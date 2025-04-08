#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include "com_app_def.h"
#include "init.h"
#include "log.h"
#include "list.h"
#include "can_api.h"
#include "gps_api.h"
#include "foton.h"
#include "foton_api.h"
#include "cfg_api.h"
#include "shell_api.h"
#include "timer.h"
#include "../support/protocol.h"
#include "dev_rw.h"
#include "dir.h"
#include "diag.h"
#include "rds.h"
#include "dev_api.h"
#include "foton_data.h"
#include "foton_queue.h"
#include "sock_api.h"

static int determined;
static int failed;
static unsigned int switchON;
static unsigned long long elasped;
static unsigned long long lastUpTime;

static int motorCnt;
static int runMode;
static int cellVoltAccuracy;

static int sig_received(ft_info_t *ftinf, int mcuIdx, int id)
{
    if(dbc_get_signal_from_id(ftinf->motor[mcuIdx].info[id]))
    {
        if(lastUpTime && dbc_get_signal_from_id(ftinf->motor[mcuIdx].info[id])->last_uptime > lastUpTime)
        {
            return 1;
        }
    }
    
    return 0;
}

static double sig_value(ft_info_t *ftinf, int mcuIdx, int id)
{
    if(dbc_get_signal_from_id(ftinf->motor[mcuIdx].info[id]))
    {
        return dbc_get_signal_from_id(ftinf->motor[mcuIdx].info[id])->value;
    }
    else
    {
        return 0;
    }
}

/* vehicle enters or re-enters ON state*/
void foton_dynainfo_reset(void)
{
    if(switchON)
        log_o(LOG_FOTON, " [dyna] reset done");
    
    motorCnt = 0;
    cellVoltAccuracy = 0;
    runMode = 0;
    
    determined = 0;
    lastUpTime = 0;
    elasped = 0;
    switchON = 0;
    failed = 0;
}

int foton_dynainfo_determined(void)
{
    if(!switchON)
    {
        return -1;
    }

    return determined;
}

void foton_dynainfo_switchON(void)
{
    if(failed == 2)
    {
        log_o(LOG_FOTON, " foton_dynainfo_reset (due to unsuccessful determine on accuracy)");
        foton_dynainfo_reset();
    }
    
    switchON = 1;
}

void foton_dynainfo_switchOFF(void)
{
    if(failed == 1)
    {
        failed = 2;
    }
}

unsigned int foton_dynainfo_getSwitch(void)
{
    return switchON;
}

void foton_dynainfo_chk(ft_info_t *ftinf)
{
    if(switchON && !determined)
    {
        if(!lastUpTime || lastUpTime > tm_get_time())
        {
            lastUpTime = tm_get_time();
        }

        if(tm_get_time() > lastUpTime)
        {
            elasped += tm_get_time() - lastUpTime;
        }

        if(elasped / 1000 >= 5)
        {            
            if(!determined)
                log_o(LOG_FOTON, " [dyna] chk done, determined");

            // get voltage factor (default to 1 which represents 0.01)
            cellVoltAccuracy = 1;
            if(ftinf->vehi.info[FT_VINF_CELLVOL_ACCURACY] && (dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_CELLVOL_ACCURACY])->last_uptime > lastUpTime))
            {
                if(dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_CELLVOL_ACCURACY])->value)
                {
                    cellVoltAccuracy = 2;
                }
            }
            else
            {
                failed = 1;
            }

            // get motor count (default to 1)
            motorCnt = 1;
            if(sig_received(ftinf, 0, FT_MINF_MCUNUM))
            {
                motorCnt = sig_value(ftinf, 0, FT_MINF_MCUNUM) + 1;
            }

            determined = 1;
            foton_dynainfo_dumpall(ftinf);
        }
    }
}

int foton_dynainfo_getaccuracy(void)
{
    return cellVoltAccuracy;
}

double foton_dynainfo_getval(ft_info_t *ftinf, int mcuIdx, int id)
{
    switch(id)
    {
        case FT_MINF_MCUNUM:
        {
            return motorCnt;
        }
        break;

        case FT_MINF_MCUSEQ:
        {
            if(sig_received(ftinf, mcuIdx, id))
            {
                return sig_value(ftinf, mcuIdx, id) + 1;
            }

            // take default value
            if(!mcuIdx)
            {
                return 1;
            }
            else
            {
                return 2;
            }
        }
        break;
        
        case FT_MINF_STATE:
        {
            if(sig_received(ftinf, 0, id))
            {
                return sig_value(ftinf, 0, id);
            }
            else if(sig_received(ftinf, 2, id))
            {
                return sig_value(ftinf, 2, id);
            }
            else
            {
                return 0;
            }
        }
        break;

        case FT_MINF_SPEED:
        case FT_MINF_TORQUE:
        {
            if(!mcuIdx)
            {
                if(sig_received(ftinf, 0, id))
                {
                    return sig_value(ftinf, 0, id);
                }
                else if(sig_received(ftinf, 2, id))
                {
                    return sig_value(ftinf, 2, id);
                }
                else
                {
                    return 0;
                }
            }

            return sig_value(ftinf, mcuIdx, id); 
        }
        break;

        case FT_MINF_MCUTMP:
        case FT_MINF_MOTTMP:
        case FT_MINF_VOLTAGE:
        case FT_MINF_CURRENT:
        {
            return sig_value(ftinf, mcuIdx, id);
        }
        break;
        
        default:
        return 0;
    }
}

void foton_dynainfo_dumpall(ft_info_t *ftinf)
{    
    printf(" ---------------------- MCU DYNA INFO ------------------------ \n");
    printf(" switchON:%u  determined:%u  accuracyRecv:%s\n", switchON, determined, failed?"no":"yes");
    printf(" MCU Number: %s %u (GB Value)\n", sig_received(ftinf, 0, FT_MINF_MCUNUM)?"real":"default", (int)foton_dynainfo_getval(ftinf, 0, FT_MINF_MCUNUM));
    printf(" MCU SEQ   : %s %d %s %d (GB Value)\n", sig_received(ftinf, 0, FT_MINF_MCUSEQ)?"real":"default", (int)foton_dynainfo_getval(ftinf, 0, FT_MINF_MCUSEQ), \
                                          sig_received(ftinf, 1, FT_MINF_MCUSEQ)?"real":"default", (int)foton_dynainfo_getval(ftinf, 1, FT_MINF_MCUSEQ));
    printf(" MCU State : %s %d %d \n", sig_received(ftinf, 0, FT_MINF_STATE)?"0x220":(sig_received(ftinf, 2, FT_MINF_STATE)?"0x225":"default"), \
                                       (int)foton_dynainfo_getval(ftinf, 0, FT_MINF_STATE), (int)foton_dynainfo_getval(ftinf, 2, FT_MINF_STATE));
    printf(" MCU0 Speed: %s %f %f \n", sig_received(ftinf, 0, FT_MINF_SPEED)?"0x220":(sig_received(ftinf, 2, FT_MINF_SPEED)?"0x225":"default"), \
                                       sig_value(ftinf, 0, FT_MINF_SPEED), sig_value(ftinf, 2, FT_MINF_SPEED));
    printf(" MCU0Torque: %s %f %f \n", sig_received(ftinf, 0, FT_MINF_TORQUE)?"0x220":(sig_received(ftinf, 2, FT_MINF_TORQUE)?"0x225":"default"), \
                                       sig_value(ftinf, 0, FT_MINF_TORQUE), sig_value(ftinf, 2, FT_MINF_TORQUE));
    printf(" MCU Temp  : mcu0 %d, mcu1 %d \n", (int)sig_value(ftinf, 0, FT_MINF_MCUTMP), (int)sig_value(ftinf, 1, FT_MINF_MCUTMP));
    printf(" Voltage Accuracy: %s \n", (cellVoltAccuracy==2) ? "0.001":"0.01");
}

