#include "log.h"
#include "diag.h"
#include "dev_api.h"
#include "lcctrl_sm.h"
#include "lcctrl.h"
#include "lcctrl_api.h"
#include "foton_api.h"

#define LCCTRL_REMOTE_OP_LOCAL_TIMOUT       (200)

int check_before_remote_operate_event(void)
{
/*
    if(!dev_diag_get_can_status( CAN_BUS2 ))
    {
        return LC_OP_CAN_ERROR;
    }
*/
    if(ctrl_state.remote_wake_need != (uint64_t)0)
    {
        /*alreadey under remote*/
       // return 0XF;
       return FT_CTRL_ERROR_NONE;
    }

    if( dev_get_KL15_signal() )
    {
        //return LC_OP_NOT_SLEEP;
        return FT_CTRL_ERROR_NOT_OFF_GEAR;
    }

    if(dev_get_KL75_signal())
    {
        return FT_CTRL_ERROR_NOT_OFF_GEAR;
    }

    return FT_CTRL_ERROR_NONE;
}
