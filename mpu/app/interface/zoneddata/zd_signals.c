
#include "zd.h"
#include "can_api.h"
#include "gps_api.h"
#include "foton_data.h"
#include "cfg_api.h"
#include "udef_cfg_api.h"

#ifdef FUNC_CAR_38
    #define SIG_CAN_UPTIME(sig)  ((sig)->can_uptime)
#else
    #define SIG_CAN_UPTIME(sig)  (sig->message->time64)
#endif

extern ft_info_t *ft_inf;
extern uint32_t ft_data_gpsconv(double);
extern uint32_t ft_get_cantag_uptime(void);

/* get current uptime from mcu can frame */
unsigned int zd_get_uptime(void)
{
    return ft_get_cantag_uptime();  
}

unsigned int zd_get_carspeed_type(void)
{
    char dbcpath[256 + 1] = {0};
    unsigned int length = 256;

#ifdef FOTON_AUTO_REG
    if (0 == cfg_get_eol_para(EOL_CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#else
    if (0 == cfg_get_para(CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#endif
    {
        if((strstr(dbcpath, "0X32") != 0)) 
        {
            return 1;
        }
        else
        {
            return 2;
        }
    }
    return 0;
}

unsigned int zd_get_carodo_type(void)
{
    char dbcpath[256 + 1] = {0};
    unsigned int length = 256;

#ifdef FOTON_AUTO_REG
    if (0 == cfg_get_eol_para(EOL_CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#else
    if (0 == cfg_get_para(CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#endif
    {
        if((strstr(dbcpath, "[0]") != 0) || (strstr(dbcpath, "[3]") != 0) || (strstr(dbcpath, "[2]") != 0)) 
        {
            return 1;
        }
        else if((strstr(dbcpath, "[1]") != 0) || (strstr(dbcpath, "[4]") != 0))
        {
            return 2;
        }
        else
            return 3;
    }
    return 0;
}

unsigned int zd_get_carReady_type(void)
{
    char dbcpath[256 + 1] = {0};
    unsigned int length = 256;

#ifdef FOTON_AUTO_REG
    if (0 == cfg_get_eol_para(EOL_CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#else
    if (0 == cfg_get_para(CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#endif
    {
        if((strstr(dbcpath, "0X32") != 0)) 
        {
            return 1;
        }
        else
        {
            return 2;
        }
    }
    return 0;
}

double zd_get_speed(unsigned int * pTime)
{
    unsigned int carType;
    dbc_sig_t * sig;
    carType = zd_get_carspeed_type();
        if(!ft_inf->vehi.info[FT_VINF_OTA_VehicleSpeed])
        {
            log_e(LOG_ZONEDDATA, " bigerror FT_VINF_OTA_VehicleSpeed");
            return 0;
        }
    if(carType == 1)
    {
        sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_OTA_VehicleSpeed]);
    }
    else
    {
        if(!ft_inf->vehi.info[FT_VINF_CAR_SPEED_BY_ABS])
        {
            //log_o(LOG_ZONEDDATA, " bigerror FT_VINF_CAR_SPEED_BY_ABS");
            return 0;
        }
        sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_CAR_SPEED_BY_ABS]);
    }
        
    
    if(sig == 0)
        return 0;
        
    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);
    
    return sig->curr_val;
}


double zd_get_current(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_CURRENT]);

    if(sig == 0)
        return 0;
        
    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);
    
    return sig->curr_val;
}

double zd_get_voltage(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_VOLTAGE]);

    if(sig == 0)
        return 0;
        
    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);
    
    return sig->curr_val;
}

double zd_get_temp(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP]);

    if(sig == 0)
        return 0;
        
    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);
    
    return sig->curr_val;
}

double zd_get_motor_speed(unsigned int * pTime)
{
    dbc_sig_t * sig;
    sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_SPEED]);
 
    if(sig == 0)
        return 0;
        
    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);
    
    return sig->curr_val;
}

double zd_get_motor_temp(unsigned int * pTime)
{
    if(!ft_inf->vehi.info[FT_VINF_MORTOR_TEMP])
        {
            log_e(LOG_ZONEDDATA, " bigerror FT_VINF_MORTOR_TEMP");
            return 0;
        }
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_MORTOR_TEMP]);

    if(sig == 0)
        return 0;
        
    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);
    
    return sig->curr_val;
}

double zd_get_braking(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_BRKPAD]);
    if(sig == 0)
        return 0;

    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);
    
    return sig->curr_val;
}

double zd_get_steeAngle(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->aebs_dwarn[FT_AEINF_SteerWheelAngle]);
    if(sig == 0)
        return 0;

    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);
    
    return sig->curr_val;
}

double zd_get_coolState(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_COOLST]);
    if(sig == 0)
        return 0;

    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);
    
    return sig->curr_val;
}

double zd_get_heatState(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_HEATST]);
    if(sig == 0)
        return 0;

    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);
    
    return sig->curr_val;
}

double zd_get_dcacSta(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_DCAC_RUN_STATE]);
    if(sig == 0)
        return 0;

    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);
    
    return sig->curr_val;
}

/*double zd_get_airRunSta(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_AC_RUN_STATE]);
    if(sig == 0)
        return 0;

    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);
    
    return sig->curr_val;
}
*/

double zd_get_fanGear(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_FAN_GEAR]);
    if(sig == 0)
        return 0;

    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);
    
    return sig->curr_val;
}

double zd_get_turnDirection(unsigned int * pTime)
{
    if(!ft_inf->vehi.info[FT_VINF_TURN_DIRECTION])
    {
        //log_o(LOG_ZONEDDATA, " bigerror FT_VINF_TURN_DIRECTION");
        return 0;
    }
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_TURN_DIRECTION]);
    if(sig == 0)
        return 0;

    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);
    
    return sig->curr_val;
}

double zd_get_acRunSta(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_AC_RUN_STATE]);
    if(sig == 0)
        return 0;

    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);
    
    return sig->curr_val;
}


double zd_get_readySig(unsigned int * pTime)
{
    static int history = 0;
    dbc_sig_t * sig = 0;
    int readycurr_val = 0;
    int readycurr_val1 = 0;
//     short curBaud = can_get_auto_baud();

//     if(zd_get_carReady_type()){
//         if(curBaud == 500){
//             sig = (dbc_sig_t *) dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_READY_2]); /* ready signal: 0x102500EF */
//         }else{
//             sig = (dbc_sig_t *) dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_READY]);   /* ready signal: 0x18FF12EF */
//         }
//     }else{
//         sig = (dbc_sig_t *) dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_READY]);   /* ready signal: 0x18FF12EF */
//     }

    if(!ft_inf->vehi.info[FT_VINF_READY_2])
        {
            log_e(LOG_ZONEDDATA, " bigerror FT_VINF_READY_2");
            return 0;
        }

    if(zd_get_carReady_type())
    {
       sig = (dbc_sig_t *) dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_READY_2]);   /* ready signal: 0x102500EF */
       readycurr_val = sig->curr_val;
       sig = (dbc_sig_t *) dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_READY]);   //0x214
       readycurr_val1 =  sig->curr_val;

    }
    else
    {
        sig = (dbc_sig_t *) dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_READY_2]);   /* ready signal: 0x18FF12EF */
    }  

    //log_o(LOG_ZONEDDATA, " sig->curr_val(%d)",sig->curr_val);

    if(sig == 0)
        return 0;
    
    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);

    if(SIG_CAN_UPTIME(sig) && zd_get_uptime() > SIG_CAN_UPTIME(sig) + 3 * 100){
        if(history == 1){
            log_o(LOG_ZONEDDATA, " ready sig timed out");
            history = 0;
        }
        return 0;
    }

    history = 1;
    return readycurr_val|readycurr_val1;
}

double zd_get_chgState(unsigned int * pTime)
{
    static int history = 0;
    static int lastVal = 0, bLast;
    static unsigned int lastTime;
    
    dbc_sig_t * sig = (dbc_sig_t *) dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_CHARGE]); 

    if(sig == 0)
        return 0;
    
    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);

    if(SIG_CAN_UPTIME(sig) && zd_get_uptime() > SIG_CAN_UPTIME(sig) + 3 * 100){
        if(history == 1){
            //log_w(LOG_ZONEDDATA, " chgstate sig timed out");
            history = 0;
        }
        return 0;
    }

    if(bLast)
    {
        if(sig->curr_val != 1)
        {
            if(SIG_CAN_UPTIME(sig) >= lastTime + 3 * 100)
            {
                return sig->curr_val;
            }
            else
            {
                //log_w(LOG_ZONEDDATA, " chgstate timed out 11");
                return 1; /* return a forced 'charging state' */
            }
        }
        else
        {
            lastVal = sig->curr_val;
            bLast = 0;
        }
    }
    else
    {
        if((lastVal == 1) && (sig->curr_val != 1))
        {
            lastTime = SIG_CAN_UPTIME(sig);
            bLast = 1;
            //log_w(LOG_ZONEDDATA, " chgstate timed out");
            return 1; /* return a forced 'charging state' */
        }
        lastVal = sig->curr_val;
    }
    
    history = 1;
    return sig->curr_val;
}

double zd_get_chgDemand(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *) dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_POWER_BAT_CHARING_REQ]); 

    if(sig == 0)
        return 0;
    
    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);

    if(SIG_CAN_UPTIME(sig) && zd_get_uptime() > SIG_CAN_UPTIME(sig) + 3 * 100)
        return 0;
    
    return sig->curr_val;
}

double zd_get_heatDemand(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *) dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_POWER_BAT_HEAT_REQ]); 

    if(sig == 0)
        return 0;
    
    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);

    if(SIG_CAN_UPTIME(sig) && zd_get_uptime() > SIG_CAN_UPTIME(sig) + 3 * 100)
        return 0;
    
    return sig->curr_val;
}

double zd_get_chgMode(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *) dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_CHARGE_MODE]); 

    if(sig == 0)
        return 0;
        
    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);
    
    return sig->curr_val;
}

double zd_get_soc(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *) dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_SOC]); 

    if(sig == 0)
        return 0;
        
    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);
    
    return sig->curr_val;
}

double zd_get_odo(unsigned int * pTime)
{
    static double lastVal;
    //unsigned int carType;
    dbc_sig_t * sig;

    // carType = zd_get_carodo_type();
    
    // if(!ft_inf->vehi.info[FT_VINF_ODO_TWO]  || !ft_inf->vehi.info[FT_VINF_ODO_THREE])
    // {
    //     log_o(LOG_ZONEDDATA, " bigerror FT_VINF_ODO_TWO,FT_VINF_ODO_THREE");
    //     return 0;
    // }

    // if(carType == 1)
    // {
    //     sig = (dbc_sig_t *) dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_ODO]);
    // }
    // else if(carType == 2)
    // {
    //     sig = (dbc_sig_t *) dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_ODO_TWO]);
    // }
    // else
    //     sig = (dbc_sig_t *) dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_ODO_THREE]);

    sig = (dbc_sig_t *) dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_ODO]);

    if(sig == 0)
        return 0;
        
    if(pTime)
        *pTime = SIG_CAN_UPTIME(sig);

    if(sig->curr_val)
    {
        lastVal = sig->curr_val;
        return sig->curr_val;
    }

    return lastVal;
}

static int  longitudeBak = 0;
static int  latitudeBak  = 0;
static GPS_DATA  gpsdata;

CHECK_RET zd_get_fixState(void)
{
    if (gps_get_fix_status() == 2)
    {
        gps_get_snap(&gpsdata);
        
        longitudeBak = ft_data_gpsconv(gpsdata.longitude);
        latitudeBak  = ft_data_gpsconv(gpsdata.latitude);

        if(!gpsdata.is_north && latitudeBak > 0)
        {
            latitudeBak = -latitudeBak;
        }

        if(!gpsdata.is_east && longitudeBak > 0)
        {
            longitudeBak = -longitudeBak;
        }

        return RET_SUCC;
    }

    return RET_FAILURE;
}

int zd_get_longitude(void)
{
    return longitudeBak;
}

int zd_get_latitude(void)
{
    return latitudeBak;
}


