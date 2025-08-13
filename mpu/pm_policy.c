#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <stdio.h>
#include <stdbool.h>
#include <sys/types.h>
#include "init_038.h"
#include "log_038.h"
#include "timer.h"
#include "internal_signals.h"
#include "dbc.h"
#include "pm_api.h"
#include "tcom_api.h"
#include "commonapi/ModulePMClientImpl.h"
#include "fota.h"

extern ft_info_t * ft_inf;
extern uint64_t ft_can_tag;
extern int ft_allow_sleep_handler(PM_EVT_ID id);
extern int httpuploader_allow_sleep_handler(PM_EVT_ID id);
static sleep_handler pm_client_cbs[] = {
    &ft_allow_sleep_handler,
    &fota_allow_sleep_st,
    &httpuploader_allow_sleep_handler,
    NULL
};

static uint32_t pm_client_modules[] = {
    MPU_MID_FOTON,
    MPU_MID_FOTA,
    MPU_MID_GB32960,
    MPU_MID_NEVLINK0,
    MPU_MID_NEVLINK1,
    MPU_MID_HTTP_UPLODER,
    0
};

#define STRINGIFY(x) #x

static char * stateStr[] = {
    STRINGIFY(PM_INVALID),
    STRINGIFY(PM_MS_WKUP),
    STRINGIFY(PM_M_REQSLEEP),
    STRINGIFY(PM_M_SLEEPIND),
    STRINGIFY(PM_M_REQPOWEROFF),
    STRINGIFY(PM_M_POWEROFFIND),
    STRINGIFY(PM_M_REQREBOOT),
    STRINGIFY(PM_M_REQRESET_MPU),
    STRINGIFY(PM_M_REQRESTAR_APP),
    STRINGIFY(PM_M_REQFACTORY),
    STRINGIFY(PM_M_WDGFEED)
};

char * pm_get_state_str(int curState)
{
    if(curState <= PM_M_WDGFEED)
        return stateStr[curState];
    else
        return "unknown";
}

static char * eventStr[] = {
    STRINGIFY(PM_MSG_OFF),
    STRINGIFY(PM_MSG_SLEEP),
    STRINGIFY(PM_MSG_EMERGENCY),
    STRINGIFY(PM_MSG_RUNNING),
    STRINGIFY(PM_MSG_RTC_WAKEUP),
    STRINGIFY(PM_MSG_RING_WAKEUP),
    STRINGIFY(PM_MSG_ID_MAX)
};

char * pm_get_event_str(int curEvent)
{
    curEvent -= PM_MSG_OFF;
    if(curEvent < (PM_MSG_ID_MAX - PM_MSG_OFF))
        return eventStr[curEvent];
    else
        return "unknown";
}

static int task_against_sleep(void)
{
    int ii = 0;
    int against_sleep = 0;
    
    while(pm_client_cbs[ii]){
        if( !(*pm_client_cbs[ii])(PM_MSG_SLEEP) ){
            against_sleep = 1;
        }
        
        printf(" [POLICY] %u, %u, %u\n", ii, !(*pm_client_cbs[ii])(PM_MSG_SLEEP), against_sleep);

        ii++;
    }

    return against_sleep;
}

int pm_notify_module(PM_EVT_ID msgid)
{
    int ret, ii = 0;
    TCOM_MSG_HEADER msghdr;

    log_o(LOG_PM, " [PM_POLICY] pm broadcast event 0x%x (%s)", msgid, pm_get_event_str(msgid));

    while(pm_client_modules[ii]){
        msghdr.sender     = MPU_MID_PM ;
        msghdr.receiver   = pm_client_modules[ii];
        msghdr.msgid      = msgid;
        msghdr.msglen     = 0;

        ret = tcom_send_msg(&msghdr, NULL);

        if (ret != 0)
        {
            log_e(LOG_PM, " [PM_POLICY] send event to module 0x%x fail", pm_client_modules[ii]);
            return ret;
        }

        ii++;
    }
    
    return 0;
}

void pm_keep_alive(void)
{
    static uint8_t last_pmst = PM_INVALID;
    extern uint8_t pm_pmst;
    PM_STRUCT info;
    uint32_t changed = 0;
    
    if(pm_pmst == PM_M_REQSLEEP || pm_pmst == PM_M_REQPOWEROFF)
    {
        if(task_against_sleep()) 
        {
            memset((char *)&info, 0, sizeof(PM_STRUCT));
            strcpy((char *)info.pname,"foton");
            info.sleep_mode = PM_MS_WKUP;
            modulePM_set_pm_state_call((uint8_t *)&info,sizeof(PM_STRUCT));

            pm_pmst = PM_MS_WKUP;
        }
    }

    //gl20_terminal_powerst_check(_gl20,thr_get_pm_st());
    if(last_pmst != pm_pmst)
    {
        //confirmTime = ft_can_tag;
        changed = 1;
    }

    if(changed)
    {
        log_o(LOG_PM, " [PM_POLICY] pm state chg from %s -> %s", pm_get_state_str(last_pmst), pm_get_state_str(pm_pmst));
        
        if(pm_pmst == PM_MS_WKUP){
            pm_notify_module(PM_MSG_RUNNING);
        }

        if((pm_pmst == PM_M_REQSLEEP) || ((last_pmst != PM_M_REQSLEEP) && (pm_pmst == PM_M_SLEEPIND))){
            pm_notify_module(PM_MSG_SLEEP);
        }

        if((pm_pmst == PM_M_REQPOWEROFF) || ((last_pmst != PM_M_REQPOWEROFF) && (pm_pmst == PM_M_POWEROFFIND))){
            pm_notify_module(PM_MSG_OFF);
        }

        if((pm_pmst == PM_M_REQREBOOT) || (pm_pmst == PM_M_REQRESET_MPU) || (pm_pmst == PM_M_REQRESTAR_APP)){
            pm_notify_module(PM_MSG_OFF);
        }

        if(pm_pmst == PM_M_REQFACTORY){
            //pm_notify_module(PM_LISTEN_MODE);
        }
    }

    last_pmst = pm_pmst;
    
#if 0
    switch(pm_pmst)
    {
        case PM_MS_WKUP:
        {
            if(last_pmst == pm_pmst)break;
            INFOR("GL20 module is wakeup...");
            _gl20->state.allow_sleep = 0;
            #if GL20_NSLOOKUP_EN
            nslookup_stat.state = INT_NSLOOKUP_NONE;
            #endif
            gl20_set_confitem_flag(1);
            Synchronize_messages_reset();
            gl20_emmc_status_reset();
            gl20_get_tsp20_spec_val();
            cancb_normal_mode();
        }  
        break;
        case PM_M_POWEROFFIND:
        case PM_M_REQREBOOT:
            if(last_pmst == pm_pmst)break;
            if(time_ms64() < _gl20->state.rpttime) return;
            INFOR("GL20 module go to poweroff... ");
            {
                _gl20->state.allow_sleep = 1;
                gl20_reset(&gl20);
                gl20_handle_poweroff(NULL);  /*暂时调用*/
            }
            INFOR("GL20 module poweroff ok... ");
        break;
        case PM_M_REQPOWEROFF:
        {
            if(_gl20->state.svt_endtimestamp)
            {
                break;
            }
            if(last_pmst == pm_pmst)break;
                INFOR("GL20 module poweroff req...");
                gl20_handle_poweroff(NULL);
            }
        break;
        case PM_M_REQSLEEP:
        {
            if(last_pmst == pm_pmst)break;
            INFOR("GL20 module req sleep... ");
        }
        break;
        case PM_M_SLEEPIND:
            if(last_pmst == pm_pmst)break;
            if(time_ms64() < _gl20->state.rpttime) return;
            _gl20->state.allow_sleep = 1;
            gl20_handle_sleep(_gl20);
            gl20_event_info_record(1,0,NULL);
            cancb_sleep_mode();
            INFOR("GL20 module going to sleep...");
        break;
    }

    last_pmst = pm_pmst;
#endif
}

