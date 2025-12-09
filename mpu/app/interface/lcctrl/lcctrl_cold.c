#include "string.h"
#include "dev_api.h"
#include "timer.h"
#include "log.h"
#include "lcctrl.h"
#include "lcctrl_api.h"
#include "lcctrl_cold.h"
#include "lcctrl_local_event.h"
#include "foton_api.h"
#include "cfg_api.h"

lcc_cfg_param_t param_cold[2];

//static int lccold_allow_logout = 0;  //1禁止登出，0可以登出

//extern uint8_t check_remote_cold_event_after_on_before_process(void);
extern int Inst_ft_check_lcctrl_M_resp_hande_result(double* result , unsigned int timeout);
//extern uint8_t ft_igon_ready_check(int lcctrl_cmd_type);
extern int ft_nm_check(double* result , unsigned int timeout);
extern int ft_check_local_event_status(void);
extern int ft_check_parking_status(void);
extern int ft_check_operate_status(void);
extern int Command_Correspondence_Table(int *id,int *cmd);
extern uint8_t lcctrl_check_coldstatus_after_cmd(int* typ, tsp_ctrl_msg* ctrl_ptr);

// int get_cold_allow_logout(void)
// {
//     return lccold_allow_logout;
// }

int lcctrl_remote_cold_before_event_action(ctrl_sm_t *sm, lcctrl_msg_t *msg, unsigned int errorcode)
{
	if( errorcode == 0xf)
	{
		sm->state = STATUS_SEND_REMOTE_NM;

		lcctrl_set_sleep_allow_inter(sm->typ, 0);	
		lcctrl_remote_wake_set_by_type(sm->typ); 
		lcctrl_on_set_by_type(sm->typ);
	
		INFOR( "%s", ctrl_cmd_name[sm->typ]);
		INFOR( "sm->state = %d", sm->state);
		
		return 0;
	}
	else
	{
		lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, errorcode, &msg->tsp_cmd);

		return 1;
	}
}

int lcctrl_cold_state(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, tsp_ctrl_msg* ask_tsp_msg)
{
	double temp = 0;
	int ret = -1, len = 0, inx_num = 0;
    static int8_t errorcode = 0;
    int close_comid = CTRL_CLOSE_COLD_MACHINE;
    int comcode = FT_CTRL_CLOSE_COLD_MACHINE;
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
            //ret = Inst_ft_ctrl_nm_check();//VDCU反馈应用报文 0x102500EF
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
                    lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, errorcode, ask_tsp_msg); //计时时间到，主动关闭
                }
                else
                {
                    sm->state = STATUS_ID_CMD;
                    sm->start_time = tm_get_time();
                }
            }
            break;
		case STATUS_ID_CMD: //mpu端发送请求id和key，然后等待认证响应结果
            if (tm_get_time() - sm->start_time > 500) // 等待500ms后发送认证请求
            {
                if (rmtctl_idkey_auth_send_handle(sm->typ, msg->tsp_cmd.ctrlid,msg) == 0)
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

			case STATUS_ENCRPYT_HANDSHAKE: //等待握手结果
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

        case STATUS_WAIT_STATUS_FINISH: //等待应答结果
            rmtctl_control_cmd_send_handle(sm->typ, msg->tsp_cmd.ctrlid, msg);
            sm->start_time = tm_get_time();
            sm->state = STATUS_CMD_FINISH;
            INFOR( "sm->state = %d", sm->state);
            break;
        case STATUS_CMD_FINISH: //等待应答结果
            errorcode = ft_check_local_event_status();
			if(errorcode != CHECK_OK)
			{
				ERROR( "%s, sm->state = %d,  error event happen:0x%02x", ctrl_cmd_name[sm->typ], sm->state, errorcode);
				sm->state = STATUS_NM_OFF;
				lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_INTERRUPTED, errorcode, ask_tsp_msg);
				break;
			}
			errorcode = lcctrl_check_coldstatus_after_cmd(&sm->typ, ask_tsp_msg);
			if(errorcode == FT_CTRL_ERROR_NONE)
            {
                sm->state = STATUS_CMD_CONTINUE;
                sm->start_time = tm_get_time();
                lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_SUCCESS_TIMING, FT_CTRL_ERROR_NONE, ask_tsp_msg); //上报 执行成功(计时中)
                INFOR("ctrl cmd finished~ ^_^, continue .... timeout[%lu s]", sm->hold_time/1000);
                if( (sm->typ == CTRL_OPEN_COLD_MACHINE) || (sm->typ == CTRL_TEMPERATURE_SET) )
                {
                    inx_num = 0;
                }
                else if(sm->typ == CTRL_MANUAL_DEFROST)
                {
                    inx_num = 1;
                }
                if(0 == param_cold[inx_num].is_valid)
                {
                    uint64_t cur_time = 0;
                    tm_get_second(&cur_time);
                    len = sizeof(lcc_cfg_param_t);
                    memset(&param_cold[inx_num], 0, len);
                    param_cold[inx_num].is_valid = 2;
                    param_cold[inx_num].end_time = cur_time + sm->hold_time/1000;
                    param_cold[inx_num].sm_state = sm->state;
                    param_cold[inx_num].type = sm->typ;
                    param_cold[inx_num].hold_time = sm->hold_time;
                    char buf[sizeof(lcc_cfg_param_t)] = {0};
                    snprintf(buf, sizeof(buf), "%d,%llu,%llu,%d,%d",
                            param_cold[inx_num].is_valid,
                            (unsigned long long)param_cold[inx_num].end_time,
                            (unsigned long long)param_cold[inx_num].hold_time,
                            param_cold[inx_num].sm_state,
                            param_cold[inx_num].type);  
                    int ret = cfg_set_para(inx_num ? CFG_ITEM_REMOTE_DEF:CFG_ITEM_REMOTE_COLD, buf, len);
                    INFOR( "set lcc main cold param to cfg, ret = %d, len %d", ret, len);
                }
			}
			//冷机
			else if(tm_get_time() - sm->start_time >= WAIT_BCM_OPEN_ORCLOSE_COLD)
            {
                sm->state = STATUS_EXE_CMD_FAIL;
                ERROR( "waiting ctrl result fail! errorcode : 0x%02x",errorcode);
                INFOR( "sm->state = %d", sm->state);
			}
			else
			{
				INFOR("%s, sm->state = %d, waiting result....", ctrl_cmd_name[sm->typ], sm->state);	
            }
        break;
		case STATUS_CMD_CONTINUE:
			if(tm_get_time() - sm->start_time >= sm->hold_time)
			{
				ERROR( "%s, keep cold open timeout!", ctrl_cmd_name[sm->typ]);
				sm->state = STATUS_ID_CODE_POWEER_OFF_COMMAND;
				break;
			}

			errorcode = ft_check_local_event_status();
			if(errorcode != CHECK_OK)
			{
				ERROR( "%s, sm->state = %d, keeping open cold Vehicle status error, event happen:0x%02x", ctrl_cmd_name[sm->typ], sm->state, errorcode);
				sm->state = STATUS_LOCAL_EVENT;
				lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_INTERRUPTED, errorcode, ask_tsp_msg); //计时时间到，主动关闭
				break;
			}
			break;

		//远控关闭流程发送识别码
		case STATUS_ID_CODE_POWEER_OFF_COMMAND: //mpu端发送请求id和key，然后等待认证响应结果
            if (tm_get_time() - sm->start_time > 500) // 等待500ms后发送认证请求
            {
                if (rmtctl_idkey_auth_send_handle(close_comid, comcode, msg) == 0)
                {
                    // 发送成功，切换状态，重置计时和重试次数
                    sm->state = STATUS_HANDSHAKE_POWEER_OFF_COMMAND;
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

			case STATUS_HANDSHAKE_POWEER_OFF_COMMAND: //等待握手结果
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
                        sm->state = STATUS_WAIT_FINISH_POWEER_OFF_COMMAND;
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
                INFOR( "sm->state = %d, power off waiting hankshake ....", sm->state);
            }
        break;

        case STATUS_WAIT_FINISH_POWEER_OFF_COMMAND: //发送命令
            rmtctl_control_cmd_send_handle(close_comid, comcode, msg);
            sm->start_time = tm_get_time();
            sm->state = STATUS_CMD_FINISH_POWEER_OFF_COMMAND;
            INFOR( "sm->state = %d", sm->state);
            break;
        case STATUS_CMD_FINISH_POWEER_OFF_COMMAND: //等待应答结果


            errorcode = lcctrl_check_coldstatus_after_cmd(&close_comid, ask_tsp_msg);
			if(errorcode == FT_CTRL_ERROR_NONE)
            {
                sm->state = STATUS_FINISH_POWEER_OFF_COMMAND;
                INFOR( "sm->state = %d", sm->state);
			}
			else if(tm_get_time() - sm->start_time >= WAIT_BCM_OPEN_ORCLOSE_COLD)
            {
                sm->state = STATUS_EXE_CMD_FAIL;
                ERROR( "waiting ctrl result fail! errorcode : 0x%02x",errorcode);
                INFOR( "sm->state = %d", sm->state);
			}
			else
			{
				INFOR("sm->state = %d, close waiting result....",  sm->state);	
            }
            break;

        case STATUS_FINISH_POWEER_OFF_COMMAND://上报平台执行结果
        {
			sm->state = STATUS_NM_OFF;
            if (ask_tsp_msg->ctrlid ==  FT_CTRL_CLOSE_COLD_MACHINE)
            {
                lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_SUCCESS, FT_CTRL_ERROR_NONE, ask_tsp_msg); //上报 执行成功(计时阶段)
            }else
            {
            	lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_SUCCESS_TIMING_PHASE, FT_CTRL_ERROR_NONE, ask_tsp_msg); //上报 执行成功(计时阶段)
            }
			ERROR("power off cmd finished~ ^_^");
			INFOR("sm->state = %d", sm->state);
            break;
        }

		case STATUS_BCM_RESPONSE_NG:
			sm->start_time = tm_get_time();
			sm->state = STATUS_NM_OFF;
			// result = FT_CTRL_RESULT_VEH_AUTH_FAIL;//LC_OP_AUTH_ERROR;
			// lcctrl_ask_tsp_result(&sm->typ, &result, &sm->typ);
            lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, FT_CTRL_ERROR_SECURITY_FAIL, ask_tsp_msg); 
			INFOR( "sm->state = %d", sm->state);
			break;

		case STATUS_WAIT_TIMOUT:
			sm->start_time = tm_get_time();
			sm->state = STATUS_NM_OFF;
			// result = FT_CTRL_RESULT_VEH_TIMEOUT;      //��ʱ
			// lcctrl_ask_tsp_result(&sm->typ, &result, &sm->typ); FT_CTRL_ERROR_MODULE_TIMEOUT

            lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, errorcode, ask_tsp_msg); 
			INFOR( "sm->state = %d", sm->state);
			break;
      case STATUS_EXE_CMD_FAIL:
	  		sm->start_time = tm_get_time();
            sm->state = STATUS_NM_OFF;
            // result = FT_CTRL_RESULT_EXE_FAIL;      //ִ��ʧ��
            // lcctrl_ask_tsp_result(&sm->typ, &result, &sm->typ);
            lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, FT_CTRL_ERROR_MODULE_EXECUTION_FAIL, ask_tsp_msg); 
            INFOR( "sm->state = %d", sm->state);
            break;
		case STATUS_LOCAL_EVENT:
			sm->start_time = tm_get_time();
			sm->state = STATUS_NM_OFF;
            //result = FT_CTRL_RESULT_VEH_TIMEOUT;
            //lcctrl_ask_tsp_result(&sm->typ, &result, &sm->typ);
            INFOR( "sm->state = %d", sm->state);
            break;
        case STATUS_NM_OFF:
            if( (sm->typ == CTRL_OPEN_COLD_MACHINE) || (sm->typ == CTRL_TEMPERATURE_SET) )
            {
                inx_num = 0;
            }
            else if(sm->typ == CTRL_MANUAL_DEFROST)
            {
                inx_num = 1;
            }
			len = sizeof(lcc_cfg_param_t);
            char buf[sizeof(lcc_cfg_param_t)] = {0};
		    memset(&param_cold[inx_num], 0, sizeof(lcc_cfg_param_t));
            //param_cold.is_valid = 0;
            int ret = cfg_set_para(inx_num ? CFG_ITEM_REMOTE_DEF:CFG_ITEM_REMOTE_COLD, buf, len);
			INFOR( "set lcc main cold param to cfg, ret = %d, len %d", ret, len);

            if (rmtctl_NM_status_send_handle(sm->typ, msg->tsp_cmd.ctrlid, CTRL_NM_CLEAN))
            {
                INFOR( "rmtctl_NM_status_send_handle failed, retry 1");
                rmtctl_NM_status_send_handle(sm->typ, msg->tsp_cmd.ctrlid, CTRL_NM_CLEAN);
            }
            lcctrl_remote_wake_release_by_type(sm->typ);
            //lcctrl_remote_nm_wake_off();
            sm->state = 0;
            sm->start_time = 0;
			sm->receive_time = 0;
            sm->hold_time = 0;
            INFOR( "sm->state = %d", sm->state);
            lcctrl_set_sleep_allow_inter(sm->typ, 1);
            break;
        default:
            break;
	}
	return 0;
}

int lcctrl_cold_on(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ)
{
	static uint32_t errorcode = 0xf;			   	
	static tsp_ctrl_msg ask_tsp_msg;
	
	if (LCCTRL_SIG_CTRCMD == *sig)
   	{	
        INFOR( "typ = %d ,sm->typ = %d", *typ , sm->typ);
        if(sm->typ != *typ)
        {
            if(*typ == CTRL_CLOSE_COLD_MACHINE && sm->state == STATUS_CMD_CONTINUE)
            {
                sm->state = STATUS_NM_OFF;
                sm->receive_time = 0;
                sm->hold_time = 0;
                sm->start_time = 0; 
                INFOR( "%s, quit prosess of receiving cold off cmd", ctrl_cmd_name[sm->typ]);	
            }
            return 1;
        }
    
		*sig = LCCTRL_SIG_TIMEOUT;	
		//执行远程引擎事件之前条件检查
		errorcode = check_before_remote_operate_event();
		
		//根据result的取值执行不同的操作，包括设置状态机状态、发送控制消息等
		if(lcctrl_remote_op_before_event_action(sm, msg, &errorcode,&sm->typ) != 0)
		//if(lcctrl_remote_cold_before_event_action(sm, msg, errorcode, &sm->typ) != 0)
		{
			return -1;
		}	

		memcpy(&ask_tsp_msg, &msg->tsp_cmd, sizeof(ask_tsp_msg));
		sm->start_time = tm_get_time();
		sm->receive_time = tm_get_time();
		sm->hold_time = ask_tsp_msg.other_para.holdtime * 1000; //持续时间S

		INFOR( "keep time = %d s, %llu ms", ask_tsp_msg.other_para.holdtime, sm->hold_time);	
	}
	
	//在特定状态下执行远程本地事件操作，并根据结果更新状态机的状态 此处直接IG_ON
    if (msg->tsp_cmd.ctrlid == FT_CTRL_TEMPERATURE_SET) //开冷机和调温走同一流程
    {
        msg->tsp_cmd.ctrlid = FT_CTRL_OPEN_COLD_MACHINE;
    }
	lcctrl_cold_state(sm, sig, msg, &ask_tsp_msg);
	
	return 0;
}

int lcctrl_cold_off(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ)
{	
	static uint32_t errorcode = 0xf;	
	static tsp_ctrl_msg ask_tsp_msg;
	
	if (LCCTRL_SIG_HOLD_MACHINE_TIMOUT_OR_CHECKFAIL == *sig) /*timeout to turn off the cold.*/
	{
		*sig = LCCTRL_SIG_TIMEOUT; 
		if(sm->state == STATUS_NULL)
		{
			memcpy(&ask_tsp_msg, &msg->tsp_cmd, sizeof(ask_tsp_msg));
			sm->state = STATUS_COLD_HOLD_TIMOUT;

			lcctrl_set_sleep_allow_inter(sm->typ, 0);		
			lcctrl_remote_wake_set_by_type(sm->typ);
			lcctrl_on_set_by_type(sm->typ);
			ERROR( "hold lcctrl cold timeout, begin to auto send lcctrl close cold! ctrlid %02x",ask_tsp_msg.ctrlid);
		}
	}


	if (LCCTRL_SIG_CTRCMD == *sig && sm->typ == *typ)
	{	
		INFOR( "typ = %d ,sm->typ = %d", *typ , sm->typ);
		*sig = LCCTRL_SIG_TIMEOUT;	
        sm->state = STATUS_ID_CODE_POWEER_OFF_COMMAND;
        sm->start_time = tm_get_time();
		sm->receive_time = tm_get_time();
		errorcode = check_before_remote_operate_event();
		if(lcctrl_remote_op_before_event_action(sm, msg, &errorcode,&sm->typ) != 0)
		{
			return -1;
		}	
        rmtctl_NM_status_send_handle(sm->typ, msg->tsp_cmd.ctrlid, CTRL_REMOTE_SET); //0x18FFED4A

		memcpy(&ask_tsp_msg, &msg->tsp_cmd, sizeof(ask_tsp_msg));
	}
    //在特定状态下执行远程本地事件操作，并根据结果更新状态机的状态

	lcctrl_cold_state(sm, sig, msg, &ask_tsp_msg);
	
	return 0;
}

int lcctrl_cold_set(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ)
{
	static uint32_t errorcode = 0xf;	
	static tsp_ctrl_msg ask_tsp_msg;

	if (LCCTRL_SIG_CTRCMD == *sig && sm->typ == *typ)
	{	
		*sig = LCCTRL_SIG_TIMEOUT;	
		if(lcctrl_remote_op_before_event_action(sm, msg, &errorcode,&sm->typ) != 0)
		//if(lcctrl_remote_cold_before_event_action(sm, msg, errorcode, &sm->typ) != 0)
		{
			return -1;
		}	

		memcpy(&ask_tsp_msg, &msg->tsp_cmd, sizeof(ask_tsp_msg));
		sm->state = STATUS_CHECK_EVENT_BEFORE;
	}

    //在特定状态下执行远程本地事件操作，并根据结果更新状态机的状态

//	lcctrl_defrost_and_settemp_state(sm, sig, msg, &ask_tsp_msg, &errorcode, &sm->typ);
	
	return 0;
}