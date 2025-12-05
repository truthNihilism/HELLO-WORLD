#include "log.h"
#include "lcctrl.h"
#include "lcctrl_api.h"
#include "dev_api.h"
#include "lcctrl_local_event.h"
#include "lcctrl_sm.h"
#include "timer.h"
#include "foton_api.h"

extern int ft_nm_check(double* result , unsigned int timeout);
extern int ft_check_parking_status(void);
int lcctrl_lock_seek(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ)
{
    static uint32_t result = FT_CTRL_ERROR_NONE;/*According to this result, ASK to TSP module*/
    static uint8_t errorcode = 0;
    int ret = -1;
    double temp = 0;
    static tsp_ctrl_msg ask_tsp_msg;

    if (LCCTRL_SIG_CTRCMD == *sig)
    {
        ERROR( "typ = %d ,sm->typ = %d", *typ , sm->typ);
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
        memcpy(&ask_tsp_msg, &msg->tsp_cmd, sizeof(ask_tsp_msg));
    }

    //lcctrl_remote_op_local_event_action(sm, &result);

    switch (sm->state)
    {
        case STATUS_SEND_REMOTE_NM:             //sync wake need to mcu , send can NM message
            sm->state = STATUS_WAIT_NM;
            //ctrl_nm_mcu(1);   //将远程唤醒状态， 通过xpc方式识别cmdid方式发送给mcu
            rmtctl_NM_status_send_handle(sm->typ, msg->tsp_cmd.ctrlid, CTRL_NM_SET); //0x18FFA04A
            sm->start_time = tm_get_time();
            INFOR( "sm->state = %d", sm->state);
            break;

        case STATUS_WAIT_NM:
            ret = ft_nm_check(&temp, NM_CHECK_TIMOUT);
            if(ret == CHECK_OK)
            {
                sm->state = STATUS_CHECK_PARKING_STS;
                sm->start_time = tm_get_time();
                INFOR( "sm->state = %d", sm->state);
            }
            else if(tm_get_time() - sm->start_time >= NM_CHECK_TIMOUT)
            {   
                errorcode = FT_CTRL_ERROR_NETWORK_WAKE_UP_FAIL;
                sm->state = STATUS_WAIT_TIMOUT;
                ERROR( "wait nm timeout!");
                INFOR( "sm->state = %d", sm->state);
            }
            else
            {
                INFOR( "wait nm......");
            }
            break;
        case STATUS_CHECK_PARKING_STS: //检查驻车状态
            if (tm_get_time() - sm->start_time > 100)
            {
                errorcode = ft_check_parking_status();
                if(errorcode != CHECK_OK)
                {
                    INFOR("sm->state = %d, parking status error, errorcode:0x%02x",sm->state, errorcode);
                    sm->state = STATUS_NM_OFF;
                    lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, errorcode, &ask_tsp_msg); //计时时间到，主动关闭
                }
                else
                {
                    sm->state = STATUS_ID_CMD;
                    sm->start_time = tm_get_time();
                }
            }
            break;
		case STATUS_ID_CMD: //mpu端发送id请求，然后等待响应结果
            if (tm_get_time() - sm->start_time > 500) // 等待500ms后发送认证请求
            {
                if (rmtctl_idkey_auth_send_handle(sm->typ, msg->tsp_cmd.ctrlid, msg) == 0)
                {
                    // 发送成功，切换状态，重置计时和重试次数
                    sm->state = STATUS_ENCRPYT_HANDSHAKE;
                    sm->start_time = tm_get_time();
                    sm->timeoutcunt = 0;
                    INFOR( "sm->state = %d", sm->state);
                }
                else
                {
                    // 发送失败，增加重试计数
                    sm->timeoutcunt++;
                    if (sm->timeoutcunt > 3)
                    {
                        ERROR( "STATUS_ID_CMD timeout after 3 retries");
                        errorcode = FT_CTRL_ERROR_MODULE_TIMEOUT;
                        sm->state = STATUS_WAIT_TIMOUT;
                    }
                    else
                    {
                        // 还没超过3次，重新更新时间，准备重发
                        sm->start_time = tm_get_time();
                        INFOR( "rmtctl_idkey_auth_send_handle failed, retry %d", sm->timeoutcunt);
                    }
                }
            }
            break;

        case STATUS_ENCRPYT_HANDSHAKE:
            ret = ctrl_cmd_resp_check(&temp, WAIT_IDKEY_AUTH_TIMEOUT);
            if( ret )
            {
                switch( (int)temp )
                {
                    case CTRL_HANDSHAKE_FAIL:                       /*handshake fail*/
                        sm->state = STATUS_BCM_RESPONSE_NG;
                        ERROR( "handshake error! sm state %d",sm->state);
                    break;
                    case CTRL_HANDSHAKE_TIMEOUT:                    /*handshake timeout*/
                        errorcode = FT_CTRL_ERROR_MODULE_TIMEOUT;
                        sm->state = STATUS_WAIT_TIMOUT;
                        ERROR( "handshake result timeout! %d",sm->state);
                    break;
                    case CTRL_HANDSHAKE_SUCCESS:                    /*handshake success*/
                    case CTRL_HANDSHAKE_NO_CARE:                    /*handshake no care*/
                        sm->state = STATUS_WAIT_STATUS_FINISH;
                    //    lcctrl_freq_cmd_set( sm->typ );
                        sm->start_time = tm_get_time();
                        INFOR( "sm->state = %d", sm->state);
                    break;
                }
            }
            else if(tm_get_time() - sm->start_time >= WAIT_IDKEY_AUTH_TIMEOUT)
            {
                sm->state = STATUS_WAIT_TIMOUT;
                errorcode = FT_CTRL_ERROR_MODULE_TIMEOUT;
                ERROR( "waiting hankshake timout");
                INFOR( "sm->state = %d", sm->state);
            }
            else
            {
                INFOR( "sm->state = %d, waiting hankshake ....", sm->state);
            }
        break;

        case STATUS_WAIT_STATUS_FINISH:
            rmtctl_control_cmd_send_handle(sm->typ, msg->tsp_cmd.ctrlid, msg);
            sm->start_time = tm_get_time();
            sm->state = STATUS_CMD_FINISH;
            INFOR( "sm->state = %d", sm->state);
            break;
        case STATUS_CMD_FINISH: //等待应答结果 新增远控命令
            ret = ctrl_result_check(sm);
            if(ret == CHECK_OK)
            {
                sm->state = STATUS_NM_OFF;
                lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_SUCCESS, FT_CTRL_ERROR_NONE, &ask_tsp_msg);
                ERROR( "ctrl cmd finished~ ^_^");
                INFOR( "sm->state = %d", sm->state);
            //    lcctrl_freq_cmd_set(0xff);
            }else if(ret == CHECK_NG_TIMEOUT || ret == CHECK_FAIL )
            {
                sm->state = STATUS_EXE_CMD_FAIL;
                ERROR( "waiting ctrl result fail! ret : %d",ret);
                INFOR( "sm->state = %d", sm->state);
            //    lcctrl_freq_cmd_set(0xff);
            }
            else
            {
                INFOR( "waiting ctrl result...");
            }
			break;

		case STATUS_BCM_RESPONSE_NG:
			sm->state = STATUS_NM_OFF;
			// result = FT_CTRL_RESULT_VEH_AUTH_FAIL;//LC_OP_AUTH_ERROR;
			// lcctrl_ask_tsp_result(&sm->typ, &result, &sm->typ);
            lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, FT_CTRL_ERROR_SECURITY_FAIL, &ask_tsp_msg); 
			INFOR( "sm->state = %d", sm->state);
			break;

		case STATUS_WAIT_TIMOUT:
			sm->state = STATUS_NM_OFF;
			// result = FT_CTRL_RESULT_VEH_TIMEOUT;      //��ʱ
			// lcctrl_ask_tsp_result(&sm->typ, &result, &sm->typ);
            lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, errorcode, &ask_tsp_msg); 
			INFOR( "sm->state = %d", sm->state);
			break;

        case STATUS_EXE_CMD_FAIL:
            sm->state = STATUS_NM_OFF;
            // result = FT_CTRL_RESULT_EXE_FAIL;      //ִ��ʧ��
            // lcctrl_ask_tsp_result(&sm->typ, &result, &sm->typ);
            lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, FT_CTRL_ERROR_MODULE_EXECUTION_FAIL, &ask_tsp_msg); 
            INFOR( "sm->state = %d", sm->state);
        break;

		case STATUS_LOCAL_EVENT:
			sm->state = STATUS_NM_OFF;
            //result = FT_CTRL_RESULT_VEH_TIMEOUT;
            //lcctrl_ask_tsp_result(&sm->typ, &result, &sm->typ);
            INFOR( "sm->state = %d", sm->state);

                sm->state = STATUS_NM_OFF;
            break;
        case STATUS_NM_OFF:
            if (rmtctl_NM_status_send_handle(sm->typ, msg->tsp_cmd.ctrlid, CTRL_NM_CLEAN))
            {
                INFOR( "rmtctl_NM_status_send_handle failed, retry 1");
            	rmtctl_NM_status_send_handle(sm->typ, msg->tsp_cmd.ctrlid, CTRL_NM_CLEAN);
            }
            lcctrl_remote_wake_release_by_type(sm->typ);
            //lcctrl_remote_nm_wake_off();
            sm->state = 0;
            sm->start_time = 0;
            INFOR( "sm->state = %d", sm->state);
            lcctrl_set_sleep_allow_inter(sm->typ, 1);
            break;
        default:
            break;
    }
    return 0;
}
