#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include "com_app_def.h"
#include "init.h"
#include "log_038.h"
#include "list.h"
#include "can_api.h"
#include "gps_api.h"
#include "foton.h"
#include "foton_api.h"
#include "cfg_api.h"
#include "shell_api.h"
#include "timer.h"
#include "../support/protocol_038.h"
#include "dev_rw.h"
#include "dir.h"
#include "diag.h"
#include "rds.h"
#include "dev_api.h"
#include "foton_data.h"
#include "foton_queue.h"
#include "sock_api.h"
#include "dev.h"

static int determined = 0;
static int failed = 0;
static unsigned int switchON = 0;
static unsigned long long elasped = 0;
static unsigned long long lastUpTime = 0;

static int motorCnt;
static int runMode;
static int cellVoltAccuracy;

static int sig_received(ft_info_t *ftinf, int mcuIdx, int id)
{
    if(dbc_get_signal_from_id(ftinf->motor[mcuIdx].info[id]))
    {
        if(lastUpTime && dbc_get_signal_last_uptime(ftinf->motor[mcuIdx].info[id]) > lastUpTime)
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
        return dbc_get_signal_curr_value(ftinf->motor[mcuIdx].info[id]);
    }
    else
    {
        return 0;
    }
}

/* vehicle enters or re-enters ON state*/
void foton_dynainfo_reset(void)
{
    if(switchON){
        log_o(LOG_FOTON, " [dyna] reset done");
    }
    motorCnt = 0;
    cellVoltAccuracy = 0;
    runMode = 0;
    
    determined = 0;
    lastUpTime = 0;
    elasped = 0;
    switchON = 0;
    failed = 0;
    log_i(LOG_FOTON, "switchON close by reset");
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
    log_i(LOG_FOTON, "switchON open");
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
    // if(switchON && !determined)
    if(!determined)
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
            // cellVoltAccuracy = 1;
            // if(ftinf->vehi.info[FT_VINF_CELLVOL_ACCURACY] && (dbc_get_signal_last_uptime(ftinf->vehi.info[FT_VINF_CELLVOL_ACCURACY]) > lastUpTime))
            // {
            //     if(dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_CELLVOL_ACCURACY]))
            //     {
            //         cellVoltAccuracy = 2;
            //     }
            // }
            // else
            // {
            //     failed = 1;
            // }

            // get motor count (default to 1)

            // if(ftinf->batt.cellcnt_id && (dbc_get_signal_last_uptime(ftinf->batt.cellcnt_id) > lastUpTime))
            // {
            //     if (dbc_get_signal_curr_value(ftinf->batt.cellcnt_id) != 0)
            //     {
            //         ftinf->batt.cell_cnt = (dbc_get_signal_curr_value(ftinf->batt.cellcnt_id));
            //     }
            // }
            // if(ftinf->batt.tempcnt_id && (dbc_get_signal_last_uptime(ftinf->batt.tempcnt_id) > lastUpTime))
            // {
            //     if (dbc_get_signal_curr_value(ftinf->batt.tempcnt_id) != 0)
            //     {
            //         ftinf->batt.temp_cnt = (dbc_get_signal_curr_value(ftinf->batt.tempcnt_id));
            //     }
            // }

            
            if (ftinf->adapter[FT_ADAPT_CELLS].sig && (dbc_get_signal_last_uptime(ftinf->adapter[FT_ADAPT_CELLS].sig)))
            {
                if (dbc_get_signal_curr_value(ftinf->adapter[FT_ADAPT_CELLS].sig) != 0.0)
                {
                    ftinf->batt.cell_cnt = (dbc_get_signal_curr_value(ftinf->adapter[FT_ADAPT_CELLS].sig));
                }
            }
            if (ftinf->adapter[FT_ADAPT_TEMPS].sig && (dbc_get_signal_last_uptime(ftinf->adapter[FT_ADAPT_TEMPS].sig)))
            {
                if (dbc_get_signal_curr_value(ftinf->adapter[FT_ADAPT_TEMPS].sig) != 0.0)
                {
                    ftinf->batt.temp_cnt = (dbc_get_signal_curr_value(ftinf->adapter[FT_ADAPT_TEMPS].sig));
                }
            }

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
            if (mcuIdx == 1)//驱动电机2判断专属信号
            {
                if(sig_received(ftinf, 1, id))
                {
                    return sig_value(ftinf, 1, id);
                }
                else
                {
                    return 0;
                }
            }
            else//驱动电机1判断信号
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
    printf(" switchON:%u  determined:%u  accuracyRecv:%s\n", switchON, (unsigned int)determined,failed?"no":"yes");
    printf(" MCU Number: %s %u (GB Value)\n", sig_received(ftinf, 0, FT_MINF_MCUNUM)?"real":"default", (unsigned int)foton_dynainfo_getval(ftinf, 0, FT_MINF_MCUNUM));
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
    printf(" batt cell cnt: %d \n", ftinf->batt.cell_cnt);
    printf(" batt temp cnt: %d \n", ftinf->batt.temp_cnt);
}

// foton total electricity offset standardization
int ft_total_elec_offset_std( ft_info_t *ftinf , unsigned int elec)
{
    static unsigned long long on_time = 0;
    static char on_last = 0;
    static char std_flag = 0;

    /*
        1 only support by L179400000092 
        2 speed check CANID 0xCFE6CEE , this canid is only available in M4
        3 no more calibration after calibration
    */
    if( (dev_get_part_no() != L179400000092 && dev_get_part_no() != L179400000038 && dev_get_part_no() != L579400000001 )|| \
        (ft_get_cartype() != FT_M4_EV_VEHICLE && ft_get_cartype() != FT_M4_FUEL_VEHICLE))
    {
        return -1;
    }

    /* sign need definition */
    if( ( !ftinf || !ftinf->vehi.info[FT_VINF_CHARGE] ) || \
        ( !ftinf->vehi.info[FT_VINF_ACCPEDALST] ) || \
        ( !ftinf->vehi.info[FT_VINF_CURRENT] ) || \
        ( !ftinf->vehi.info[FT_VINF_SPEED_REAL_TIME_DATA] ) )
    {
        return -1;
    }

    //log_i( LOG_FOTON ,"total_elec_std input 0x%x",elec);
    int on_current = dev_get_KL15_signal();

    if( on_last != on_current )
    {
        on_last = on_current;
        if( on_current )
        {
            log_o( LOG_FOTON ,"total_elec_std set ON time");
            on_time = tm_get_time();
        }
        else
        {
            log_o( LOG_FOTON ,"total_elec_std clean ON time");
            on_time = 0;
        }
    }

    if( on_current )// ig ON 
    {
        if( ( ( tm_get_time() - on_time ) >= 1000 ) && on_time != 0 && std_flag == 0)
        {
            if( ( dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_SPEED_REAL_TIME_DATA]) == 0 ) && \
                ( dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_ACCPEDALST]) == 0 ) && \
                ( dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_CHARGE]) == 0 ) )
            {
                if( elec > 0x251C )// 0x550A
                {
                    log_o( LOG_FOTON , "total elec stand -3000");
                    #ifdef FUNC_CAR_38
                    double elec_offset = -3000;//,elec_max = 3000,elec_min=-3000;
                    dbc_set_offset_signal_from_id( ftinf->vehi.info[FT_VINF_CURRENT] , elec_offset );
                    #endif
                    //dbc_set_max_signal_from_id( ftinf->vehi.info[FT_VINF_CURRENT] , elec_max);
                    //dbc_set_min_signal_from_id( ftinf->vehi.info[FT_VINF_CURRENT] , elec_min);elec_offset
                    std_flag = 1;
                }
            }
        }
    }
    return 0;
}
// foton total electricity offset standardization

