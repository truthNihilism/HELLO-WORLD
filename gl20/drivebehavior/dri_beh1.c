#include "dri_beh.h"
#include <inttypes.h>
#include <string.h>
#include "dbc.h"
#include "gl20_data_notifi.h"
#include "gl20_data.h"
#include "gl_fun_config.h"
#include "log.h"

/* ----------------------------------------------

    适应于LR08 \ VE21等车型判断逻辑  

   ----------------------------------------------*/

typedef enum ___BEHAVIOR_STATE
{
    BEHAVIOR_STOPPED = 0,
    BEHAVIOR_STARTED
}BEHAVIOR_STATE;

// 急加速
int gl20_noti_accelerate(uint64_t cantime)
{
    int accspeed;
    static uint64_t fastaccstart = 0;
    static uint64_t fastaccend = 0;
    double speed;
	static double notispeed = 0;
    static uint8_t fastaccsts = BEHAVIOR_STOPPED;
    if(!gl20_data_get_powermode())return 0;
    /* speed */
    gl20_notifi_t *gl20_dribehinf = get_gl20_notifi_info();
    if((!gl20_dribehinf) || (!gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_WHEELVEHSPD])) 
    {
       return 0;
    }
    speed = dbc_getsig(gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_WHEELVEHSPD])->curr_val;
    if (notispeed != speed)
    {
        accspeed = ((float)1000 * (speed - notispeed)) / (float)(3.6 * 200);
        notispeed = speed;
    }
    else
    {
        accspeed = 0;
        notispeed = speed;
    }

    if (accspeed > 3)
    {
        if (fastaccsts == BEHAVIOR_STOPPED)
        {
            fastaccstart = time_msec();
            fastaccsts = BEHAVIOR_STARTED;
        }
    }
    else
    {
        if (fastaccsts == BEHAVIOR_STARTED)
        {
            fastaccend = time_msec();
            fastaccsts = BEHAVIOR_STOPPED;
            if (fastaccend - fastaccstart >= 400)
            {
                gl20_notification_save_realtm(VehicleParam_Notification_Reason_ACCELERATE, cantime);
            }
        }    
    }
    
    return 0;
}

// 急减速
int gl20_noti_decelerate(uint64_t cantime)
{
    int accspeed;
    static uint64_t fastaccstart = 0;
    static uint64_t fastaccend = 0;
    double speed;
	static double notispeed = 0;
    static uint8_t fastaccsts = BEHAVIOR_STOPPED;
    if(!gl20_data_get_powermode())return 0;
    /* speed */
    gl20_notifi_t *gl20_dribehinf = get_gl20_notifi_info();
    if((!gl20_dribehinf) || (!gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_WHEELVEHSPD])) 
    {
       return 0;
    }
    speed = dbc_getsig(gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_WHEELVEHSPD])->curr_val;
    if (notispeed != speed)
    {
        accspeed = ((float)1000 * (speed - notispeed)) / (float)(3.6 * 200);
        notispeed = speed;
    }
    else
    {
        accspeed = 0;
        notispeed = speed;
    }

    if (accspeed < -4)
    {
        if (fastaccsts == BEHAVIOR_STOPPED)
        {
            fastaccstart = time_msec();
            fastaccsts = BEHAVIOR_STARTED;
        }
    }
    else
    {
        if (fastaccsts == BEHAVIOR_STARTED)
        {
            fastaccend = time_msec();
            fastaccsts = BEHAVIOR_STOPPED;
            if (fastaccend - fastaccstart >= 200)
            {
                gl20_notification_save_realtm(VehicleParam_Notification_Reason_DECELERATE, cantime);
            }
        }    
    }
    
    return 0;
}
