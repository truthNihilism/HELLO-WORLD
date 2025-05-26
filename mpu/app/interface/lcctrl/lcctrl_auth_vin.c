#include "log.h"
#include "lcctrl.h"
#include "lcctrl_api.h"
#include "dev_api.h"
#include "timer.h"
#include "lcctrl_sm.h"

#define LCCTRL_VERTIFY_TIMEOUT      5000//one module timeout period

typedef enum
{
	VIN_STATUS_NULL = 0,        //default states
	VIN_RSQ_AUTH_RSQ,
	VIN_RSQ_WAIT,
	VIN_RSQ_TIMEOUT,
	VIN_FINISH,	
}lcctrl_vin_auth_status_t;

/*vin change process diff from ctrl process */
int lcctrl_vertify_id(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ)
{
    if(sm->typ != CTRL_VIN_CHANGE_VERTIFY_ID)
    {
        log_e(LOG_LCCTRL, "not vin changed contrl cmd[id and key of bcm]");
        return 1;
    }

    if(get_ctrl_state() == CTRL_PROCESS_USE && LCCTRL_VIN_CHANGE == *sig)
    {
        log_e(LOG_LCCTRL, "remote cmd is working....abandom vin changed to bcm!");
        return 1;
    }

    if (LCCTRL_VIN_CHANGE == *sig && sm->state == VIN_STATUS_NULL)
    {
        sm->state = VIN_RSQ_AUTH_RSQ;
        sm->start_time = tm_get_time();
        set_ctrl_state(CTRL_PROCESS_USE);
    }

    switch(sm->state)
    {
        case VIN_RSQ_AUTH_RSQ:
            log_e(LOG_LCCTRL, "LCCTRL_MSG_VIN(TSP)_CHANGE");
            lcctrl_mcu_send(LCCTRL_MCU_ID_INDEX);//Í¬²½idÃÜÔ¿µ½MCU¶Ë
            sm->start_time = tm_get_time();
            sm->state = VIN_RSQ_WAIT;
        break;

        case VIN_RSQ_WAIT:
            if(*sig == LCCTRL_VIN_CHANGE_RSP)
            {
                sm->state = VIN_FINISH;
            }
            else if(tm_get_time() - sm->start_time >= (LCCTRL_VERTIFY_TIMEOUT*FT_CTRL_CMD_MOD_MAX))//
            {
                sm->start_time = tm_get_time();
                sm->state = VIN_RSQ_TIMEOUT;
                log_e(LOG_LCCTRL, "waited vin auth timeout!");
            }
        break;

        case VIN_RSQ_TIMEOUT:
            //if(tm_get_time() - sm->start_time >= 10000)   /*Suspension of 10 seconds*/
			{
				sm->state = VIN_RSQ_AUTH_RSQ;
				log_e(LOG_LCCTRL, "retry key of vin eol!");
			}	
			break;
			
		case VIN_FINISH:
			set_ctrl_state(CTRL_PROCESS_NO_USE);
			log_e(LOG_LCCTRL, "vin change finished");
			ctrl_state.ctrl_sm[sm->typ].state = 0;
    		ctrl_state.ctrl_sm[sm->typ].start_time = 0;	
			break;

		default:
			break;
	}
	return 0;
}

int lcctrl_remote_diagnosis(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ)
{
	int ret = -1;
	
	if(*sig == LCCTRL_SIG_REMOTE_DIAGNOSIS_NEED)
	{
		switch (msg->buf[0])
		{
			case CTRL_REMOTE_DIAG_START:
				log_e(LOG_LCCTRL, "receive remote diagnosis cmd : on");
				sm->state = STATUS_SEND_REMOTE_NM;
				lcctrl_set_sleep_allow_inter(sm->typ, 0);
				lcctrl_remote_wake_set_by_type(sm->typ);
				lcctrl_on_set_by_type(sm->typ);
				break;
			case CTRL_REMOTE_DIAG_STOP:
				log_e(LOG_LCCTRL, "receive remote diagnosis cmd : off");
				sm->state = STATUS_ON_OFF;
				break;
			case CTRL_REMOTE_DIAG_PERSON_EVENT:
				log_e(LOG_LCCTRL, "receive remote diagnosis cmd : person event");
				sm->state = STATUS_ON_OFF_PERSON_EVENT_ACTION;
				break;
			default:
				log_e(LOG_LCCTRL, "remote diagnosis invalid megs");
				break;
		}
	}

	switch (sm->state)
	{
		case STATUS_SEND_REMOTE_NM:		
			sm->state = STATUS_WAIT_NM;	
			ctrl_nm_mcu(1);			
			sm->start_time = tm_get_time();
			log_i(LOG_LCCTRL, "sm->state = %d", sm->state);	
			break;
			
		case STATUS_WAIT_NM:		
			ret = ctrl_nm_check();	
			if(ret == CHECK_OK)
			{
				sm->state = STATUS_ON_CMD;
				log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
			}else if(tm_get_time() - sm->start_time >= NM_CHECK_TIMOUT)
			{
				sm->state = STATUS_NM_OFF;
				log_e(LOG_LCCTRL, "wait nm timeout!");
				log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
			}else
			{
				log_i(LOG_LCCTRL, "wait nm......");
			}
			break;

		case STATUS_ON_CMD:
			ctrl_bcm_on_boradcast(BCM_RSQ_ON);
			sm->state = STATUS_WAIT_ON;
			sm->start_time = tm_get_time();
			log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
			break;
			
		case STATUS_WAIT_ON:
			ret = ctrl_hardline_on_check();
			if(ret == CHECK_OK)								
			{
				ctrl_bcm_on_boradcast(BCM_RSQ_NO_RSQ);
				sm->state = STATUS_ON_CONTINUE;
				sm->start_time = tm_get_time();
				log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
			}else if(tm_get_time() - sm->start_time >= 3500)
			{
				sm->state = STATUS_ON_OFF;
				log_e(LOG_LCCTRL, "waiting on timout!");
				log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
			}else
			{
				log_i(LOG_LCCTRL, "waiting on......");
			}
			break;	

		case STATUS_ON_CONTINUE:											/*waiting remote diagnosis stop event*/
			if(tm_get_time() - sm->start_time >= LCCTRL_DIAG_ON_TIMOUT)		/*if not received diagnosis stop event after 20MIN off*/
			{
				sm->state = STATUS_ON_OFF;
			}

			if(ctrl_hardline_on_check() != CHECK_OK)
			{
				sm->state = STATUS_ON_OFF;
				log_e(LOG_LCCTRL, "maintain on preriod, but on abnormally invalid; syns to vehicle!");
			}
			break;

		case STATUS_ON_OFF_PERSON_EVENT_ACTION:
			sm->start_time = tm_get_time();
			lcctrl_on_release_by_type(sm->typ);
			ctrl_bcm_on_boradcast(BCM_RSQ_NO_RSQ);
			sm->state = STATUS_NM_OFF;
			log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
			break;
			
		case STATUS_ON_OFF:
			sm->start_time = tm_get_time();
			lcctrl_on_release_by_type(sm->typ);
			lcctrl_remote_on_off();
			sm->state = STATUS_NM_OFF;
			log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
			break;
		
		case STATUS_NM_OFF:	
			lcctrl_remote_wake_release_by_type(sm->typ);
			if((tm_get_time() - sm->start_time >= WAIT_BCM_ON_OFF) || (dev_get_KL15_signal() == 0))
			{
				lcctrl_remote_nm_wake_off();
				sm->state = 0;
				sm->start_time = 0;
				log_i(LOG_LCCTRL, "%s, sm->state = %d, over", ctrl_cmd_name[sm->typ], sm->state);	
				lcctrl_set_sleep_allow_inter(sm->typ, 1);
			}
			break;
			
		default:
			break;
	}
	return 0;
}



