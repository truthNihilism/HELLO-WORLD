#ifndef __LCCTRL_AIR_H__
#define __LCCTRL_AIR_H__

#include "lcctrl_sm.h"

int lcctrl_air_state(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ);
int lcctrl_air_on(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ);
int lcctrl_air_off(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ);
#endif
