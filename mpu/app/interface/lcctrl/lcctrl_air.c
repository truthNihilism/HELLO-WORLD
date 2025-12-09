#include "log.h"
#include "lcctrl.h"
#include "lcctrl_api.h"
#include "dev_api.h"
#include "lcctrl_local_event.h"
#include "lcctrl_sm.h"
#include "timer.h"
#include "foton_api.h"
#include "cfg_api.h"
#include "lcctrl_air.h"
#include "foton_data.h"


lcc_cfg_param_t param_air[CMD_MAX];

extern int ft_nm_check(double* result , unsigned int timeout);
extern int ft_check_local_event_status(void);
extern int ft_check_parking_status(void);

int get_air_type()
{
    INFOR( "ac type = %d", ft_platform_get_ac() );
    if((ft_platform_get_ac() == 0) ||
       (ft_platform_get_ac() == 0x03))
    {
        return EV_AIR;
    }

    return AUTO_AIR;
}

int Command_Correspondence_Table(int *id,int *cmd)
{
    switch (*id)
    {
        case CTRL_OPEN_AIR_CONDITIIONER:
            *id  = CTRL_CLOSE_AIR_CONDITIONER;
            *cmd = FT_CTRL_CLOSE_AIR_CONDITIONER;
            break;
        case CTRL_OPEN_SEAT_HEATING:
            *id = CTRL_CLOSE_SEAT_HEATING;
            *cmd = FT_CTRL_CLOSE_SEAT_HEATING;
            break;
        case CTRL_OPEN_STEERING_WHEEL_HEATING:
            *id = CTRL_CLOSE_STEERING_WHEEL_HEATING;
            *cmd = FT_CTRL_CLOSE_STEERING_WHEEL_HEATING;
            break;
        case CTRL_OPEN_MIRROR_HEATING:
            *id = CTRL_CLOSE_MIRROR_HEATING;
            *cmd = FT_CTRL_CLOSE_MIRROR_HEATING;
            break;
        case CTRL_OPEN_COLD_MACHINE:
        case CTRL_MANUAL_DEFROST:
        case CTRL_TEMPERATURE_SET:
            *id = CTRL_CLOSE_COLD_MACHINE;
            *cmd = FT_CTRL_CLOSE_COLD_MACHINE;
            break;
        default:
            log_o(LOG_LCCTRL, "other conversion required");
            break;
    }

    return 0;
}

int get_lcctrl_num(int type)
{
    int num = 0;

    switch (type)
    {
        case CTRL_OPEN_AIR_CONDITIIONER:
            num = CMD_AIR;
            break;
        case CTRL_OPEN_SEAT_HEATING:
            num = CMD_SEAT;
            break;  
        case CTRL_OPEN_STEERING_WHEEL_HEATING:
            num = CMD_STEERING;
            break;
        case CTRL_OPEN_MIRROR_HEATING:
            num = CMD_MIRROR;
            break;   
        default:
            break;
    }

    return num;
}
int get_cfgnum_by_num(int num)
{
    int cfgnum = 0;
    switch (num)
    {
        case CMD_AIR:
            cfgnum = PARA_CFG_ID_REMOTE_AIR;
            break;
        case CMD_SEAT:
            cfgnum = PARA_CFG_ID_REMOTE_SEAT;
            break;  
        case CMD_STEERING:
            cfgnum = PARA_CFG_ID_REMOTE_STEERING;
            break;
        case CMD_MIRROR:
            cfgnum = PARA_CFG_ID_REMOTE_MIRROR;
            break;   
        default:
            break;
    }
    return cfgnum;
}
int get_lcctrl_cfg_num(int type)
{
    int num = 0;
    switch (type)
    {
        case CTRL_OPEN_AIR_CONDITIIONER:
            num = PARA_CFG_ID_REMOTE_AIR;
            break;
        case CTRL_OPEN_SEAT_HEATING:
            num = PARA_CFG_ID_REMOTE_SEAT;
            break;  
        case CTRL_OPEN_STEERING_WHEEL_HEATING:
            num = PARA_CFG_ID_REMOTE_STEERING;
            break;
        case CTRL_OPEN_MIRROR_HEATING:
            num = PARA_CFG_ID_REMOTE_MIRROR;
            break;   
        default:
            break;
    }
    return num;
}
int open_cmd_check(int type)
{
    int ret = 0;
    switch (type)
    {
        case CTRL_OPEN_AIR_CONDITIIONER:
        case CTRL_OPEN_SEAT_HEATING:
        case CTRL_OPEN_STEERING_WHEEL_HEATING:
        case CTRL_OPEN_MIRROR_HEATING:
        case CTRL_OPEN_COLD_MACHINE:
        case CTRL_MANUAL_DEFROST:
        case CTRL_TEMPERATURE_SET:
            ret = 1;
            log_o(LOG_LCCTRL, "IS OPEN CMD %d",type);
        default:
            log_o(LOG_LCCTRL, "IS CLOSE CMD %d",type);
            break;
    }
    return ret;
}

int lcctrl_air_state(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ)
{
    //static uint32_t result = FT_CTRL_ERROR_NONE;/*According to this result, ASK to TSP module*/ //04 07 0A
    static uint8_t errorcode = 0;
    int ret = -1,len = 0;;
    double temp = 0;
    static tsp_ctrl_msg ask_tsp_msg;


    switch (sm->state)
    {
        case STATUS_SEND_REMOTE_NM:             //8.发送NM报文
        {
            sm->state = STATUS_WAIT_NM;
            rmtctl_NM_status_send_handle(sm->typ, msg->tsp_cmd.ctrlid, CTRL_NM_SET); //0x18FFA04A
            sm->start_time = tm_get_time();
            log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
            break;
        }
        case STATUS_WAIT_NM:                    //9.受控模块发出应用报文
        {
            ret = ft_nm_check(&temp, NM_CHECK_TIMOUT);
            if(ret == CHECK_OK) //唤醒成功
            {
                sm->state = STATUS_CHECK_PARKING_STS;
                sm->start_time = tm_get_time();
                log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
            }
            else if(tm_get_time() - sm->start_time >= NM_CHECK_TIMOUT) //唤醒超时 失败
            {
                errorcode = FT_CTRL_ERROR_NETWORK_WAKE_UP_FAIL;
                sm->state = STATUS_WAIT_TIMOUT;
                log_e(LOG_LCCTRL, "wait nm timeout!");
                log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
            }
            else
            {
                log_o(LOG_LCCTRL, "wait nm......");
            }
            break;
        }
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
		case STATUS_ID_CMD:                     //10. 11.发送识别码报文
        {
            if (tm_get_time() - sm->start_time > 500) // 等待500ms后发送认证请求
            {
                if (rmtctl_idkey_auth_send_handle(sm->typ, msg->tsp_cmd.ctrlid, msg) == 0)
                {
                    // 发送成功，切换状态，重置计时和重试次数
                    sm->state = STATUS_ENCRPYT_HANDSHAKE;
                    sm->start_time = tm_get_time();
                    sm->timeoutcunt = 0;
                    log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
                }
                else
                {
                    sm->timeoutcunt++; // 发送失败，增加重试计数
                    if (sm->timeoutcunt > 3)
                    {
                        log_e(LOG_LCCTRL, "STATUS_ID_CMD timeout after 3 retries");
                        errorcode = FT_CTRL_ERROR_MODULE_TIMEOUT;
                        sm->state = STATUS_WAIT_TIMOUT;
                    }
                    else
                    {
                        // 还没超过3次，重新更新时间，准备重发
                        sm->start_time = tm_get_time();
                        log_o(LOG_LCCTRL, "rmtctl_idkey_auth_send_handle failed, retry %d", sm->timeoutcunt);
                    }
                }
            }
            break;
        }    
        case STATUS_ENCRPYT_HANDSHAKE:          //12~14 随机码-加密数据 校验结果反馈 
        {
            ret = ctrl_cmd_resp_check(&temp, WAIT_IDKEY_AUTH_TIMEOUT);
            if( ret )
            {
                switch( (int)temp )
                {
                    case CTRL_HANDSHAKE_FAIL:                       /*handshake fail*/
                        sm->state = STATUS_BCM_RESPONSE_NG;
                        log_e(LOG_LCCTRL, "handshake error! sm state %d",sm->state);
                    break;
                    case CTRL_HANDSHAKE_TIMEOUT:                    /*handshake timeout*/
                        errorcode = FT_CTRL_ERROR_MODULE_TIMEOUT;
                        sm->state = STATUS_WAIT_TIMOUT;
                        log_e(LOG_LCCTRL, "handshake result timeout! %d",sm->state);
                    break;
                    case CTRL_HANDSHAKE_SUCCESS:                    /*handshake success*/
                    case CTRL_HANDSHAKE_NO_CARE:                    /*handshake no care*/
                        sm->state = STATUS_WAIT_STATUS_FINISH;
                    //    lcctrl_freq_cmd_set( sm->typ );
                        sm->start_time = tm_get_time();
                        log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
                    break;
                }
            }
            else if(tm_get_time() - sm->start_time >= WAIT_IDKEY_AUTH_TIMEOUT)
            {
                sm->state = STATUS_WAIT_TIMOUT;
                errorcode = FT_CTRL_ERROR_MODULE_TIMEOUT;
                log_e(LOG_LCCTRL, "waiting hankshake timout");
                log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
            }
            break;
        }
        case STATUS_WAIT_STATUS_FINISH:         //17. 远控执行结果反馈
            rmtctl_control_cmd_send_handle(sm->typ, msg->tsp_cmd.ctrlid, msg);
            sm->start_time = tm_get_time();
            sm->state = STATUS_CMD_FINISH;
            INFOR( "sm->state = %d", sm->state);
            break;
        case STATUS_CMD_FINISH:         //17. 远控执行结果反馈
        {
            ret = ctrl_power_result_check(sm->typ,sm,msg);
            if(ret == CHECK_OK)
            {
                sm->state = STATUS_CMD_CONTINUE; 
                lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_SUCCESS_TIMING, FT_CTRL_ERROR_NONE, &ask_tsp_msg); //上报 执行成功(计时中)
                log_e(LOG_LCCTRL, "ctrl cmd finished~ ^_^");
                log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
                int num = get_lcctrl_num(sm->typ);
                log_o(LOG_LCCTRL, " %d is_valid = %d", num,param_air[num].is_valid);
                if(!(param_air[num].is_valid))//参数保存 防止重启
                {
                    param_air[num].is_valid = 1;
                    uint64_t cur_time = 0;
                    tm_get_second(&cur_time);
                    memset(&param_air[num], 0, len);
                    len = sizeof(lcc_cfg_param_t);
                    lcc_cfg_param_t tmp_buf = {0};
                    unsigned int len = sizeof(lcc_cfg_param_t);
                    tmp_buf.is_valid = 1;
                    tmp_buf.end_time = cur_time + sm->hold_time/1000;//UFC
                    tmp_buf.sm_state = sm->state;
                    tmp_buf.type = sm->typ;
                    tmp_buf.hold_time = sm->hold_time;
                    IDUMP("tmp_buf:",&tmp_buf,len);
                    char buf[sizeof(lcc_cfg_param_t)] = {0};
                    snprintf(buf, sizeof(buf),
                        "%d,%llu,%llu,%d,%d",
                        tmp_buf.is_valid,
                        (unsigned long long)tmp_buf.end_time,
                        (unsigned long long)tmp_buf.hold_time,
                        tmp_buf.sm_state,
                        tmp_buf.type);  
                    IDUMP("buf:",&buf,sizeof(buf));
                    int ret = cfg_set_para(get_lcctrl_cfg_num(sm->typ), buf, sizeof(buf));
                    log_o(LOG_LCCTRL, "set lcc main cold param to cfg, ret(%d), len(%d) end_time(%lld) hold_time(%lld) state(%d) type(%d)",
                                                                        ret,   len,  tmp_buf.end_time, tmp_buf.hold_time, tmp_buf.sm_state, tmp_buf.type);
                }
            //    lcctrl_freq_cmd_set(0xff);
            }else if(ret == CHECK_NG_TIMEOUT || ret == CHECK_FAIL )
            {
                sm->state = STATUS_EXE_CMD_FAIL;
                log_e(LOG_LCCTRL, "waiting ctrl result fail! ret : %d",ret);
                log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
            //    lcctrl_freq_cmd_set(0xff);
            }
            else
            {
                log_o(LOG_LCCTRL, "waiting execution result");
            }
			break;
        }

		case STATUS_CMD_CONTINUE:               //空调开启 计时中
        {
                //int ret = cfg_set_para(CFG_ITEM_REMOTE_COLD, &param_air, len);

             
			if(tm_get_time() - sm->start_time >= sm->hold_time)  //计时时间到 关闭空调
			{
				log_e(LOG_LCCTRL, "%d, time up to OFF!", sm->typ);
				sm->state = STATUS_ID_CODE_POWEER_OFF_COMMAND;
				//lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_TIMED_OUT, FT_CTRL_ERROR_NONE, current_type, ask_tsp_msg); //计时时间到，主动关闭
			    break;
			}

			errorcode = ft_check_local_event_status();
            static int debugcnt = 0;
            if(debugcnt++ > 10)
            {
                debugcnt = 0;
                log_o(LOG_LCCTRL, " %s is keeping, (%d) continue_time(%lld) hold_time(%lld)",ctrl_cmd_name[sm->typ], errorcode, (tm_get_time() - sm->start_time), sm->hold_time );
            }
			if(errorcode != CHECK_OK)
			{
				log_e(LOG_LCCTRL, " %s sm->state = %d, keeping open cold Vehicle status error, event happen:0x%02x" , ctrl_cmd_name[sm->typ], sm->state, errorcode);
				sm->state = STATUS_NM_OFF;
				lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_INTERRUPTED, errorcode, &ask_tsp_msg); //计时时间到，主动关闭
			    break;
			}

			break;
        }

        case STATUS_ID_CODE_POWEER_OFF_COMMAND: //发送关闭空调识别码
        {
            int comid = sm->typ;
            int comcode = msg->tsp_cmd.ctrlid;
            Command_Correspondence_Table(&comid,&comcode);
            log_o(LOG_LCCTRL, "id(%d), code(0x%X)", comid, comcode);
            if (rmtctl_idkey_auth_send_handle(comid, comcode, msg) == 0)
            {
                // 发送成功，切换状态，重置计时和重试次数
                sm->state = STATUS_HANDSHAKE_POWEER_OFF_COMMAND;
                sm->start_time = tm_get_time();
                sm->timeoutcunt = 0;
                log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
            }
            else
            {
                sm->timeoutcunt++; // 发送失败，增加重试计数
                if (sm->timeoutcunt > 3)
                {
                    log_e(LOG_LCCTRL, "STATUS_ID_CMD timeout after 3 retries");
                    errorcode = FT_CTRL_ERROR_MODULE_TIMEOUT;
                    sm->state = STATUS_WAIT_TIMOUT;
                }
                else
                {
                    // 还没超过3次，重新更新时间，准备重发
                    sm->start_time = tm_get_time();
                    log_o(LOG_LCCTRL, "rmtctl_idkey_auth_send_handle failed, retry %d", sm->timeoutcunt);
                }
            }
            break;
        }
        case STATUS_HANDSHAKE_POWEER_OFF_COMMAND://握手校验
        {
            ret = ctrl_cmd_resp_check(&temp, WAIT_IDKEY_AUTH_TIMEOUT);
            if( ret )
            {
                switch( (int)temp )
                {
                    case CTRL_HANDSHAKE_FAIL:                       /*handshake fail*/
                        sm->state = STATUS_BCM_RESPONSE_NG;
                        log_e(LOG_LCCTRL, "handshake error! sm state %d",sm->state);
                    break;
                    case CTRL_HANDSHAKE_TIMEOUT:                    /*handshake timeout*/
                        errorcode = FT_CTRL_ERROR_MODULE_TIMEOUT;
                        sm->state = STATUS_WAIT_TIMOUT;
                        log_e(LOG_LCCTRL, "handshake result timeout! %d",sm->state);
                    break;
                    case CTRL_HANDSHAKE_SUCCESS:                    /*handshake success*/
                    case CTRL_HANDSHAKE_NO_CARE:                    /*handshake no care*/
                        sm->state = STATUS_WAIT_FINISH_POWEER_OFF_COMMAND;
                    //    lcctrl_freq_cmd_set( sm->typ );
                        sm->start_time = tm_get_time();
                        log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
                    break;
                }
            }
            else if(tm_get_time() - sm->start_time >= WAIT_IDKEY_AUTH_TIMEOUT)
            {
                sm->state = STATUS_WAIT_TIMOUT;
                errorcode = FT_CTRL_ERROR_MODULE_TIMEOUT;
                log_e(LOG_LCCTRL, "waiting hankshake timout");
                log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
            }
            break;
        }
        case STATUS_WAIT_FINISH_POWEER_OFF_COMMAND: //等待远控执行结果
        {
            int id = sm->typ;
            int cmdid = msg->tsp_cmd.ctrlid;
            Command_Correspondence_Table(&id,&cmdid);
            log_o(LOG_LCCTRL, "off id(%d), code(0x%X)", id, cmdid);
            rmtctl_control_cmd_send_handle(id, cmdid, msg);
            sm->start_time = tm_get_time();
            sm->state = STATUS_CMD_FINISH_POWEER_OFF_COMMAND;
            INFOR( "sm->state = %d", sm->state);
            break;
        }     
        case STATUS_CMD_FINISH_POWEER_OFF_COMMAND: //等待远控执行结果
        {
            int comid = sm->typ;
            int comcode = msg->tsp_cmd.ctrlid;
            Command_Correspondence_Table(&comid,&comcode);
            log_o(LOG_LCCTRL, "id(%d), code(0x%X)", comid, comcode);
            ret = ctrl_power_result_check(comid,sm,msg);
            if(ret == CHECK_OK)
            {
                sm->state = STATUS_FINISH_POWEER_OFF_COMMAND; 
                log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
            //    lcctrl_freq_cmd_set(0xff);
            }else if(ret == CHECK_NG_TIMEOUT || ret == CHECK_FAIL )
            {
                sm->state = STATUS_EXE_CMD_FAIL;
                log_e(LOG_LCCTRL, "waiting ctrl result fail! ret : %d",ret);
                log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
            //    lcctrl_freq_cmd_set(0xff);
            }
            break;
        }
        case STATUS_FINISH_POWEER_OFF_COMMAND://上报平台执行结果
        {
			sm->state = STATUS_NM_OFF;
            if(open_cmd_check(sm->typ))
            {
            lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_SUCCESS_TIMING_PHASE, FT_CTRL_ERROR_NONE, &ask_tsp_msg); //上报 执行成功(计时阶段)
            }
            else
            {
                lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_SUCCESS, FT_CTRL_ERROR_NONE, &ask_tsp_msg); //上报 执行成功
            }
			log_e(LOG_LCCTRL, "power off cmd finished~ ^_^");
			log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
            break;
        }

		case STATUS_BCM_RESPONSE_NG:
        {
			sm->state = STATUS_NM_OFF;
			// result = FT_CTRL_RESULT_VEH_AUTH_FAIL;//LC_OP_AUTH_ERROR;
			// lcctrl_ask_tsp_result(&sm->typ, &result, &sm->typ);
            lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, FT_CTRL_ERROR_SECURITY_FAIL, &ask_tsp_msg); 
			log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
			break;
        }
		case STATUS_WAIT_TIMOUT:
        {
			sm->state = STATUS_NM_OFF;
			// result = FT_CTRL_RESULT_VEH_TIMEOUT;      //��ʱ
			// lcctrl_ask_tsp_result(&sm->typ, &result, &sm->typ);
            lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, errorcode, &ask_tsp_msg); 
			log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
			break;
        }
        case STATUS_EXE_CMD_FAIL:
        {
            sm->state = STATUS_NM_OFF;
            lcctrl_ask_new_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, FT_CTRL_ERROR_MODULE_EXECUTION_FAIL, &ask_tsp_msg); 
            log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
            break;
        }
		case STATUS_LOCAL_EVENT:
        {
            log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
            sm->state = STATUS_NM_OFF;
            break;
        }
        case STATUS_NM_OFF:
        {
            if (rmtctl_NM_status_send_handle(sm->typ, msg->tsp_cmd.ctrlid, CTRL_NM_CLEAN))
            {
                log_o(LOG_LCCTRL, "rmtctl_NM_status_send_handle failed, retry 1");
            	rmtctl_NM_status_send_handle(sm->typ, msg->tsp_cmd.ctrlid, CTRL_NM_CLEAN);
            }
            lcctrl_remote_wake_release_by_type(sm->typ);
            //lcctrl_remote_nm_wake_off();
            if(open_cmd_check(sm->typ))
            {
                param_air[get_lcctrl_num(sm->typ)].is_valid = 0;
                len = sizeof(lcc_cfg_param_t);
                char buf[sizeof(lcc_cfg_param_t)] = {0};
                int ret = cfg_set_para(get_lcctrl_cfg_num(sm->typ), buf, sizeof(buf));
                INFOR( "set lcc  param to cfg, ret = %d, len %d", ret, len);
            }
            sm->state = 0;
            sm->start_time = 0;
            log_o(LOG_LCCTRL, "sm->state = %d", sm->state);
            lcctrl_set_sleep_allow_inter(sm->typ, 1);
            break;
        }
        default:
            break;
    }
    return 0;
}


int lcctrl_air_on(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ)
{
    static uint32_t result = FT_CTRL_ERROR_NONE;/*According to this result, ASK to TSP module*/
    static tsp_ctrl_msg ask_tsp_msg;

    if (LCCTRL_SIG_CTRCMD == *sig) //远控指令开始 
    {
        log_e(LOG_LCCTRL, "typ = %d ,sm->typ = %d", *typ , sm->typ);
        if(sm->typ != *typ) //远控类型非当前模式处理 退出
        {
            if( ((*typ == CTRL_CLOSE_AIR_CONDITIONER) || 
              (*typ == CTRL_CLOSE_SEAT_HEATING)    ||
              (*typ == CTRL_CLOSE_STEERING_WHEEL_HEATING) ||
              (*typ == CTRL_CLOSE_MIRROR_HEATING) ) && ( sm->state == STATUS_CMD_CONTINUE))//平台关闭 退出当前指令
            {
                sm->state = STATUS_NM_OFF;
                sm->receive_time = 0;
                sm->hold_time = 0;
                sm->start_time = 0; 
                INFOR( "%s, quit prosess of receiving  off cmd", ctrl_cmd_name[sm->typ]);	
            }
            return 1;
        }
        else
        {
            *sig = LCCTRL_SIG_TIMEOUT;

            result = check_before_remote_operate_event(); //7.前置条件检查

            if(lcctrl_remote_op_before_event_action(sm, msg, &result,&sm->typ) != 0) //设置不允许终端休眠
            {
                return -1;
            }
        }

        memcpy(&ask_tsp_msg, &msg->tsp_cmd, sizeof(ask_tsp_msg));
		sm->start_time = tm_get_time();
		sm->receive_time = tm_get_time();
        if(ask_tsp_msg.other_para.holdtime == 0)
        {
            ask_tsp_msg.other_para.holdtime = 1200; //20min
        }
		sm->hold_time = ask_tsp_msg.other_para.holdtime * 1000; //持续时间S

		log_o(LOG_LCCTRL, "start_time(%llu) keep time = %d s, %llu ms",sm->start_time, ask_tsp_msg.other_para.holdtime, sm->hold_time);	
    }
    // else if()
    // {
    //     接收到关闭空调指令退出 当前指令
    // }

    lcctrl_air_state(sm, sig, msg,&sm->typ);

	return 0;
}

int lcctrl_air_off(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ)
{
    static uint32_t errorcode = 0xf;	
	static tsp_ctrl_msg ask_tsp_msg;
	
    if (LCCTRL_SIG_CTRCMD == *sig) //远控指令开始 
	{
        log_e(LOG_LCCTRL, "typ = %d ,sm->typ = %d", *typ , sm->typ);
        if(sm->typ != *typ) //远控类型非当前模式处理 退出
		{
            return 1;
		}
        else

	{	
		*sig = LCCTRL_SIG_TIMEOUT;	
            sm->state = STATUS_ID_CODE_POWEER_OFF_COMMAND;
        }

		memcpy(&ask_tsp_msg, &msg->tsp_cmd, sizeof(ask_tsp_msg));
		sm->start_time = tm_get_time();
		sm->receive_time = tm_get_time();

        errorcode = check_before_remote_operate_event();
		if(lcctrl_remote_op_before_event_action(sm, msg, &errorcode,&sm->typ) != 0)
		{
			return -1;
		}	
        rmtctl_NM_status_send_handle(sm->typ, msg->tsp_cmd.ctrlid, CTRL_REMOTE_SET); //0x18FFED4A
		log_o(LOG_LCCTRL, "*** OFF CMD start*** _time(%llu)",sm->start_time);	
	}
    //在特定状态下执行远程本地事件操作，并根据结果更新状态机的状态

    lcctrl_air_state(sm, sig, msg,&sm->typ);
	
	return 0;
}