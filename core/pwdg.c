#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include "log.h"
#include <pthread.h>
#include "assert.h"
#include "systime.h"
#include "shell.h"
#include "task.h"
#include "init.h"
#include "pwdg.h"
#include "ModulePMClientImpl.h"
#include "procname.h"

#define PWDG_TASK_MAX_CALLBACK  10


typedef struct  
{
    char  taskname[32];
    pwdg_task_cb_t cb;
    unsigned long long tick;
} pwdg_cb_lst_t;

pthread_mutex_t pwdg_mtx ; 
static pwdg_cb_lst_t pwdg_cb_lst[PWDG_TASK_MAX_CALLBACK];
/****************************************************************
function:     pwdg_register_callback
description:  pwdg register callback function
input:        pwdg_food_cb_t cb
output:       0:ok,-1:fail
return:       none
*****************************************************************/
int pwdg_register_callback(pwdg_task_cb_t cb, char *pwdgtaskname)
{
    int i = 0;

    if(cb == NULL)
    {
        ERROR("error! cb is NULL!");
        return -1;
    }
    pthread_mutex_lock(&pwdg_mtx);
    while (i < PWDG_TASK_MAX_CALLBACK && pwdg_cb_lst[i].cb != NULL)
    {
        i++;
    }

    if (i >= PWDG_TASK_MAX_CALLBACK)
    {
        ERROR("error!no space for new callback!");
        pthread_mutex_unlock(&pwdg_mtx);
        return -2;
    }
    
    pwdg_cb_lst[i].tick = time_ms64() + 180000;
    pwdg_cb_lst[i].cb  = cb;
    INFOR(" task reg:(%s)!",pwdgtaskname);
    if(strlen((char *)pwdgtaskname) < sizeof(pwdg_cb_lst[i].taskname))
    {
        strcpy(pwdg_cb_lst[i].taskname,(char *)pwdgtaskname);
    }
    else  pwdg_cb_lst[i].taskname[0] = i+0x30;

    pthread_mutex_unlock(&pwdg_mtx);
    return i;
}

int pwdg_food(unsigned id,unsigned  t)
{
    if(id >= PWDG_TASK_MAX_CALLBACK)
    {
         ERROR("task pwdg id error!!");
        return -1;
    }
    pthread_mutex_lock(&pwdg_mtx);
    pwdg_cb_lst[id].tick = time_ms64() + t;
    pthread_mutex_unlock(&pwdg_mtx);

    return 0;
}

/****************************************************************
function:     pwdg_food
description:  get the food
input:        none
output:       none
return:       none
*****************************************************************/
static unsigned int pwdg_chk()
{
    int i =0;

    for (i = 0; i < PWDG_TASK_MAX_CALLBACK; i++)
    {
        int ret = 0;
        if(pwdg_cb_lst[i].taskname[0] == 0)
        {
            break;
        }

		pthread_mutex_lock(&pwdg_mtx);
        if(pwdg_cb_lst[i].cb != NULL)ret = pwdg_cb_lst[i].cb(PWDG_CALL_FEED);
        else ret = 1;
		
		if((!ret) || (time_left64(pwdg_cb_lst[i].tick)))
        {
            DEBUG("task (%s) is pwdg callback normal!", pwdg_cb_lst[i].taskname);
        }
        else
        {
            ERROR("task (%s) is pwdg timeout!",pwdg_cb_lst[i].taskname);
            sleep(2);
            exit(EXIT_FAILURE); 
        }
        pthread_mutex_unlock(&pwdg_mtx);
    }

    return i;
}


/****************************************************************
function:     pwdg_food
description:  get the food
input:        none 
output:       none
return:       none
*****************************************************************/

static void
task_PWDG(void)
{
    INFOR("PWDG thread running");
    
    while (1)
    {
        time_sleep(10000);
        pwdg_chk();   
    }
}
DECLARE_TASK(PWDG, TASK_TYPE_EXTERN);

static void task_WDGFEED(void)
{
    while(1){
        PM_STRUCT pm_data;
        pm_data.sleep_mode = PM_M_WDGFEED;
        strncpy((char *)pm_data.pname,__PROC__,19);
        modulePM_set_pm_state_call((uint8_t *)&pm_data, sizeof(PM_STRUCT));
		//INFOR("task_WDGFEED_name=%s",pm_data.pname);
        time_sleep(5000);
   }
}
DECLARE_TASK(WDGFEED,TASK_TYPE_EXTERN);

static int init_PWDG(void)
{
    int ret = 0;
    for(unsigned i = 0;i < PWDG_TASK_MAX_CALLBACK;i++)
    { 
        pwdg_cb_lst[i].cb = NULL;
        pthread_mutex_init(&pwdg_mtx, NULL);
        pwdg_cb_lst[i].tick = 0;
        memset(pwdg_cb_lst[i].taskname,0,sizeof(pwdg_cb_lst[i].taskname));
    }
    return ret;
}
DECLARE_INIT(PWDG);
