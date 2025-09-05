
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>
#include "dir.h"
#include "file.h"
#include "dev_api.h"
#include "diag.h"
#include "pm_api.h"
#include "drivebehave.h"
#include "foton_data.h"
#include "cfg_api.h"
#include "udef_cfg_api.h"
#include "gps_api.h"
#include "can_api.h"

extern ft_info_t *ft_inf;
extern uint32_t ft_data_gpsconv(double dddmm);
extern uint32_t ft_drb_get_cantag_uptime(void);

#define sigtime  (sig->message->time64)
#define sigvalue (sig->curr_val)

/* get current uptime from mcu can frame */
uint64_t drb_get_uptime(void)
{
    return ft_drb_get_cantag_uptime();  
}

static unsigned int drb_get_carspeed_type(void)
{
    char dbcpath[256 + 1] = {0};
    unsigned int length = 256;

#ifdef FOTON_AUTO_REG
    if (0 == cfg_get_eol_para(EOL_CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#else
    if (0 == cfg_get_para(CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#endif
    {
#if 0
        if((strstr(dbcpath, "[0]") != 0) || (strstr(dbcpath, "[3]") != 0)) 
        {
            return 1;
        }
        else if(strstr(dbcpath, "[6]") != 0) 
        {
            return 2;
        }
        else
        {
            return 3;
        }
#else
        if((strstr(dbcpath, "0X32") != 0)) 
        {
            return 1;
        }
        else
        {
            return 2;
        }
#endif
    }
    return 0;
}

double drb_get_speed(unsigned int * pTime)
{
    unsigned int carType;
    dbc_sig_t * sig;
    carType = drb_get_carspeed_type();
    if(carType == 1)
        sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_SPEED_REAL_TIME_DATA]);
    else if(carType == 2)
        sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_SPEED]);
    else
        sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_MSSPEED]);
    
    if(sig == 0)
        return 0;
        
    if(pTime)
        *pTime = sigtime;///can_uptime;

    /* sig timeout process */
    if(sigtime && drb_get_uptime() > sigtime + 1200){
        return 0;
    }
    
    return sigvalue;
}

double drb_get_rpm(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->motor[0].info[FT_MINF_SPEED]);
    
    if(sig == 0)
        return 0;
        
    if(pTime)
        *pTime = sigtime;
    
    return sigvalue;
}

double drb_get_braking(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_BRKPAD]);
    if(sig == 0)
        return 0;

    if(pTime)
        *pTime = sigtime;

    /* sig timeout process */
    if(sigtime && drb_get_uptime() > sigtime + 1200){
        return 0;
    }
    
    return sigvalue;
}

double drb_get_fuelPedal(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_ACCPAD]);
    if(sig == 0)
        return 0;

    if(pTime)
        *pTime = sigtime;

    /* sig timeout process */
    if(sigtime && drb_get_uptime() > sigtime + 1200){
        return 0;
    }
    
    return sigvalue;
}

double drb_get_fwd_warning(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->bigdata_warn[0][FT_BWINF_POSIOVERSPEEDTHREE]);
    if(sig == 0)
        return 0;

    if(pTime)
        *pTime = sigtime;

    /* sig timeout process */
    if(sigtime && drb_get_uptime() > sigtime + 1200){
        return 0;
    }
    
    return sigvalue;
}

double drb_get_backward_warning(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->bigdata_warn[0][FT_BWINF_RESERVEOVERSPEED]);
    if(sig == 0)
        return 0;

    if(pTime)
        *pTime = sigtime;

    /* sig timeout process */
    if(sigtime && drb_get_uptime() > sigtime + 1200){
        return 0;
    }
    
    return sigvalue;
}

uint8_t drb_get_gear(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_SHIFT]);
    if(sig == 0)
        return 0;

    if(pTime)
        *pTime = sigtime;

    /* sig timeout process */
    if(sigtime && drb_get_uptime() > sigtime + 1200){
        return 'P';
    }
    
    switch((uint32_t)sigvalue)
    {
        case 2:
            return 'N';
        case 3:
            return 'R';
        case 4:
            return 'D';
        default:
            return 0;
    }
}

double drb_get_bat_temp(unsigned int * pTime)
{
#if 0
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP]);

    if(sig == 0)
        return 1;
       
    if(pTime)
        *pTime = sig->can_uptime;

    /* sig not received from start */
    if(!sig->can_uptime){
        return 1;
    }
    
    /* sig timeout process */
    if(sig->can_uptime && drb_get_uptime() > sig->can_uptime + 120){
        return 1;
    }
    
    return sig->value;
#else
    // uint32_t i;
    double lowest = 1;
    
    // if(ft_inf && ((ft_inf->adapter[1].flg == FT_VALID) || ft_inf->batt.temp_cnt))
    // {
    //     dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->batt.temp[0]);
        
    //     if(sig == 0)
    //         return 1;
       
    //     if(pTime)
    //         *pTime = sigtime;

    //     /* sig not received from start */
    //     if(!sigtime){
    //         return 1;
    //     }
        
    //     /* sig timeout process */
    //     if(sigtime && drb_get_uptime() > sigtime + 10 * 1000){
    //         return 1;
    //     }
        
    //     for (i = 0; i < ft_inf->batt.temp_cnt; i++)
    //     {
    // 	    if(ft_inf->batt.temp[i])
    // 	    {
    // 	        dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->batt.temp[i]);
    	        
    //             if(!(sigvalue == 0xfffffffe))
    //             {
    //                 double temp = sigvalue;

    //                 if(temp < lowest)
    //                 {
    //                     lowest = temp;
    //                 }
    //             }
    // 	    }
    //     }
    // }

    return lowest;
#endif
}

double drb_get_seatbelt(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_SEATBELT]);

    if(sig == 0)
        return 0;
        
    if(pTime)
        *pTime = sigtime;

    /* sig not received from start */
    if(!sigtime){
        return 1;
    }
    
    /* sig timeout process */
    if(sigtime && drb_get_uptime() > sigtime + 1200){
        return 1;
    }
    
    return sigvalue;
}

double drb_get_handbrake(unsigned int * pTime)
{
    dbc_sig_t * sig = (dbc_sig_t *)dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_HANDBRAKE]);

    if(sig == 0)
        return 0;
    
    if(pTime)
        *pTime = sigtime;
    
    return sigvalue;
}

static int  longitudeBak = 0;
static int  latitudeBak  = 0;
static GPS_DATA  gpsdata;

DRB_RET drb_get_fixState(void)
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

        return RET_SUCCESS;
    }

    return RET_FAILED;
}

int drb_get_longitude(void)
{
    return longitudeBak;
}

int drb_get_latitude(void)
{
    return latitudeBak;
}

