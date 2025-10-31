/****************************************************************
file:         pwdg.h
description:  the header file of pwdg definition
date:         
author        
****************************************************************/

#ifndef __PWDG_H__
#define __PWDG_H__


typedef enum PWDG_CALL_EVENT
{
    PWDG_CALL_FEED =  0x01,
} PWDG_CALL_EVENT;

#define  PWDG_TIMEOUT_MAX 180*1000

typedef int (*pwdg_task_cb_t)(unsigned int);
int pwdg_register_callback(pwdg_task_cb_t cb, char *pwdgtaskname);
int pwdg_food(unsigned id,unsigned  t);
#endif