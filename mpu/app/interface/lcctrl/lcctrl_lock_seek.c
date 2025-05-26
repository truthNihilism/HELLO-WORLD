#include "log.h"
#include "lcctrl.h"
#include "lcctrl_api.h"
#include "dev_api.h"
#include "lcctrl_local_event.h"
#include "lcctrl_sm.h"
#include "timer.h"
#include "foton_api.h"

int lcctrl_lock_seek(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ)
{
    static uint32_t result = FT_CTRL_RESULT_CMD_NOMARL;/*According to this result, ASK to TSP module*/
    int ret = -1;
    double temp = 0;

    if (LCCTRL_SIG_CTRCMD == *sig)
    {
        log_o(LOG_LCCTRL, "typ = %d ,sm->typ = %d", *typ , sm->typ);
        if(sm->typ != *typ)
        {
            return 1;
        }
        else
        {
            *sig = LCCTRL_SIG_TIMEOUT;

            result = check_before_remote_operate_event();

            if(lcctrl_remote_op_before_event_action(sm, msg, &result,&sm->typ) != 0)
            {
                return -1;
            }
        }
    }

    lcctrl_remote_op_local_event_action(sm, &result);

    switch (sm->state)
    {
        case STATUS_SEND_REMOTE_NM:             //sync wake need to mcu , send can NM message
            sm->state = STATUS_WAIT_NM;
            ctrl_nm_mcu(1);
            sm->start_time = tm_get_time();
            log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
            break;

        case STATUS_WAIT_NM:
            ret = Inst_ft_ctrl_nm_check();//need fix
            if(ret == CHECK_OK)
            {
                sm->state = STATUS_ID_CMD;
                sm->start_time = tm_get_time();
                log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
            }
            else if(tm_get_time() - sm->start_time >= NM_CHECK_TIMOUT)
            {
                sm->state = STATUS_WAIT_TIMOUT;
                log_e(LOG_LCCTRL, "wait nm timeout!");
                log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
            }
            else
            {
                log_i(LOG_LCCTRL, "wait nm......");
            }
            break;
        case STATUS_ID_WAKE:
            if(crtl_id_send(LCCTRL_CAN_TYP_EVENT, LCCTRL_WAKE, &(sm->typ)) == 0)
            {
                sm->state = STATUS_ID_CMD;
                sm->start_time = tm_get_time() + WAIT_BCM_WAKETIMEOUT;
                sm->wake_time = tm_get_time();
                log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
            }
            break;
		case STATUS_ID_CMD:
            if(tm_get_time() - sm->wake_time > WAIT_BCM_WAKETIMEOUT)
            {
                if(crtl_id_send(LCCTRL_CAN_TYP_EVENT, LCCTRL_CMD, &(sm->typ)) == 0)
                {
                    sm->state = STATUS_WAIT_RANDOM_MSG;
                    sm->start_time = tm_get_time();
                    log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
                }
                else if(tm_get_time() - sm->start_time >= 300)
                {
                    log_e( LOG_LCCTRL , "STATUS_ID_CMD timeout");
                    sm->state = STATUS_WAIT_TIMOUT;
                }
            }
            break;

        case STATUS_WAIT_RANDOM_MSG:
            if(LCCTRL_SIG_RANDOM  == *sig)
            {
                if(ctrl_bcm_encrypt_send1(LCCTRL_CAN_TYP_MIX, msg->buf, LCCTRL_CMD ,&(sm->typ)) == 0)
                {
                    sm->start_time = tm_get_time();
                    if( lcctrl_vehicle_check() )
                    {
                        sm->state = STATUS_WAIT_STATUS_FINISH;
                        lcctrl_freq_cmd_set( sm->typ );
                    }
                    else
                    {
                        sm->state = STATUS_ENCRPYT_HANDSHAKE;
                    }
                    log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
                    break;
                }
                else
                {
                    sm->state = STATUS_WAIT_TIMOUT;
                    log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
                }
            }
            if(tm_get_time() - sm->start_time >= WAIT_BCM_RANDOM_TIMOUT)
            {
                log_e(LOG_LCCTRL, "waiting random timout!");
                sm->state = STATUS_WAIT_TIMOUT;
            }
            break;

        case STATUS_ENCRPYT_HANDSHAKE:
            ret = ctrl_cmd_resp_check(&temp, WAIT_BCM_HANDSHAKE_TIMOUT);
            if( ret )
            {
                switch( (int)temp )
                {
                    case CTRL_HANDSHAKE_FAIL:                       /*handshake fail*/
                        sm->state = STATUS_BCM_RESPONSE_NG;
                        log_e(LOG_LCCTRL, "handshake error! sm state %d",sm->state);
                    break;
                    case CTRL_HANDSHAKE_TIMEOUT:                    /*handshake timeout*/
                        sm->state = STATUS_WAIT_TIMOUT;
                        log_e(LOG_LCCTRL, "handshake result timeout! %d",sm->state);
                    break;
                    case CTRL_HANDSHAKE_SUCCESS:                    /*handshake success*/
                    case CTRL_HANDSHAKE_NO_CARE:                    /*handshake no care*/
                        sm->state = STATUS_WAIT_STATUS_FINISH;
                        lcctrl_freq_cmd_set( sm->typ );
                        sm->start_time = tm_get_time();
                        log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
                    break;
                }
            }
            else if(tm_get_time() - sm->start_time >= WAIT_BCM_HANDSHAKE_TIMOUT)
            {
                sm->state = STATUS_WAIT_TIMOUT;
                log_e(LOG_LCCTRL, "waiting hankshake timout");
                log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
            }
        break;

        case STATUS_WAIT_STATUS_FINISH:
            ret = ctrl_result_check(sm);
            if(ret == CHECK_OK)
            {
                sm->state = STATUS_CMD_FINISH;
                log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
                lcctrl_freq_cmd_set(0xff);
            }else if(ret == CHECK_NG_TIMEOUT || ret == CHECK_FAIL )
            {
                sm->state = STATUS_EXE_CMD_FAIL;
                log_e(LOG_LCCTRL, "waiting ctrl result fail! ret : %d",ret);
                log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
                lcctrl_freq_cmd_set(0xff);
            }
        break;

		case STATUS_CMD_FINISH:
			sm->state = STATUS_NM_OFF;
			set_ctrl_state(CTRL_PROCESS_NO_USE);
			result = FT_CTRL_RESULT_EXE_SUCCESS;
			lcctrl_ask_tsp_result(&sm->typ, &result, &sm->typ);
			log_e(LOG_LCCTRL, "ctrl cmd finished~ ^_^");
			log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
			break;

		case STATUS_BCM_RESPONSE_NG:
			sm->state = STATUS_NM_OFF;
			set_ctrl_state(CTRL_PROCESS_NO_USE);
			result = FT_CTRL_RESULT_VEH_AUTH_FAIL;//LC_OP_AUTH_ERROR;
			lcctrl_ask_tsp_result(&sm->typ, &result, &sm->typ);
			log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
			break;

		case STATUS_WAIT_TIMOUT:
			sm->state = STATUS_NM_OFF;
			set_ctrl_state(CTRL_PROCESS_NO_USE);
			result = FT_CTRL_RESULT_VEH_TIMEOUT;      //��ʱ
			lcctrl_ask_tsp_result(&sm->typ, &result, &sm->typ);
			log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
			break;

        case STATUS_EXE_CMD_FAIL:
            sm->state = STATUS_NM_OFF;
            set_ctrl_state(CTRL_PROCESS_NO_USE);
            result = FT_CTRL_RESULT_EXE_FAIL;      //ִ��ʧ��
            lcctrl_ask_tsp_result(&sm->typ, &result, &sm->typ);
            log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
        break;

		case STATUS_LOCAL_EVENT:
			sm->state = STATUS_NM_OFF;
			set_ctrl_state(CTRL_PROCESS_NO_USE);
            //result = FT_CTRL_RESULT_VEH_TIMEOUT;
            lcctrl_ask_tsp_result(&sm->typ, &result, &sm->typ);
            log_i(LOG_LCCTRL, "sm->state = %d", sm->state);

            int veh_st = lcctrl_vehicle_check();
            if( veh_st == 1)
            {
                sm->state = STATUS_NM_OFF;
            }
            else
            {
                sm->state = 0;
            }
            break;
        case STATUS_NM_OFF:
            lcctrl_remote_wake_release_by_type(sm->typ);
            lcctrl_remote_nm_wake_off();
            sm->state = 0;
            sm->start_time = 0;
            log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
            lcctrl_set_sleep_allow_inter(sm->typ, 1);
            break;
        default:
            break;
    }
    return 0;
}
