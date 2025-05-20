#ifndef __LCCTRL_AUTH_VIN_H__
#define __LCCTRL_AUTH_VIN_H__

#include "lcctrl_sm.h"

int lcctrl_vertify_id(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ);
int lcctrl_remote_diagnosis(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ);
#endif//__LCCTRL_WINDOW_H__

