#ifndef __LCCTRL_AIR_H__
#define __LCCTRL_AIR_H__

#include "lcctrl_sm.h"
typedef enum
{
    CMD_AIR = 0,
    CMD_SEAT,
    CMD_STEERING,
    CMD_MIRROR,
    CMD_MAX,
}lcctrl_num;

typedef enum
{
    EV_AIR = 0,
    AUTO_AIR,
}AIR_TYPE;

int lcctrl_air_state(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ);
int lcctrl_air_on(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ);
int lcctrl_air_off(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ);
int get_cfgnum_by_num(int num);
int get_air_type();
#endif
