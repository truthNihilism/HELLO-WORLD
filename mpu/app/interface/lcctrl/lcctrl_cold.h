#ifndef __LCCTRL_COLD_H__
#define __LCCTRL_COLD_H__

#include "lcctrl_sm.h"

int lcctrl_cold_on(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ);
int lcctrl_cold_off(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ);
int lcctrl_cold_set(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ);


#endif
