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

lcc_cfg_param_t param_cold;

static int lccold_allow_logout = 0;  //1禁止登出，0可以登出

extern uint8_t check_remote_cold_event_after_on_before_process(void);
extern int Inst_ft_check_lcctrl_M_resp_hande_result(double* result , unsigned int timeout);
extern uint8_t ft_igon_ready_check(int lcctrl_cmd_type);
extern int ft_nm_check(double* result , unsigned int timeout);
extern int ft_check_operate_status(void);
extern uint8_t lcctrl_check_coldstatus_after_cmd(int* typ, unsigned int* target_result, tsp_ctrl_msg* ctrl_ptr);

int get_cold_allow_logout(void)
{
    return lccold_allow_logout;
}

int lcctrl_remote_cold_before_event_action(ctrl_sm_t *sm, lcctrl_msg_t *msg, unsigned int errorcode, int* current_type)
{
	if( errorcode == 0xf)
	{
		sm->state = STATUS_SEND_REMOTE_NM;

		lcctrl_set_sleep_allow_inter(sm->typ, 0);	
		lcctrl_remote_wake_set_by_type(sm->typ); 
		lcctrl_on_set_by_type(sm->typ);
	
		log_i(LOG_LCCTRL, "%s", ctrl_cmd_name[sm->typ]);
		log_i(LOG_LCCTRL, "sm->state = %d", sm->state);
		
		return 0;
	}
	else
	{
		lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, errorcode, current_type, &msg->tsp_cmd);

		return 1;
	}
}

int lcctrl_cold_state(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, tsp_ctrl_msg* ask_tsp_msg, uint32_t* re_errorcode, int *current_type)
{
	double temp = 0;
	int ret = -1, len = 0;
	static uint8_t errorcode = 0;
	unsigned int target_result = 0;
	static int lcctrl_cmd_type = CTRL_ENGINE_IGON;
	
	switch (sm->state)
	{	
		case STATUS_SEND_REMOTE_NM:		
			sm->state = STATUS_WAIT_NM;	
			ctrl_nm_mcu(1);	//将远程唤醒标识置为1，并同步给mcu		
			sm->start_time = tm_get_time();
			log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[sm->typ], sm->state);	
			break;
			
		case STATUS_WAIT_NM://收到唤醒响应报文
			ret = ft_nm_check(&temp, NM_CHECK_TIMOUT);	//检查是否收到网络管理报文 0x18FF0534
			if(ret == CHECK_OK)
			{
				sm->state = STATUS_ON_CMD; //当前ig_on流程发送网络管理报文后直接发送命令标识
				log_i(LOG_LCCTRL, "%s, sm->state = %d, nm ok", ctrl_cmd_name[sm->typ], sm->state);	
			}else if(tm_get_time() - sm->start_time >= NM_CHECK_TIMOUT)
			{
				log_e(LOG_LCCTRL, "%s, sm->state = %d, wait nm timeout!", ctrl_cmd_name[sm->typ], sm->state);	
				sm->state = STATUS_WAIT_TIMOUT;
				errorcode = FT_CTRL_ERROR_NETWORK_WAKE_UP_FAIL;
			}else
			{
				log_i(LOG_LCCTRL, "%s, wait nm......", ctrl_cmd_name[sm->typ]);
			}
			break;

		case STATUS_ON_CMD:
			if (sm->typ == CTRL_CLOSE_COLD_MACHINE)
			{
				lcctrl_cmd_type = CTRL_ENGINE_IGOFF;
				ctrl_bcm_cold_machine(ask_tsp_msg);	//远控打冷命令发送到mcu
				sm->state = STATUS_CMD_FINISH;
			}
			else{
				ctrl_bcm_cold_remotectrl(FT_CTRL_ENGINE_IGON);
				lcctrl_cmd_type = CTRL_ENGINE_IGON;
				sm->state = STATUS_ID_CMD_IGON;
			}
			sm->start_time = tm_get_time();
			log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[lcctrl_cmd_type], sm->state);
			if(0 == param_cold.is_valid)
			{
				uint64_t cur_time = 0;
				tm_get_second(&cur_time);
				len = sizeof(lcc_cfg_param_t);
				memset(&param_cold, 0, len);
				param_cold.is_valid = 1;
				param_cold.end_time = cur_time + sm->hold_time/1000;
				param_cold.sm_state = sm->state;
				param_cold.type = sm->typ;
				param_cold.hold_time = sm->hold_time;
				int ret = cfg_set_para(CFG_ITEM_REMOTE_COLD, &param_cold, len);
				log_o(LOG_LCCTRL, "set lcc main cold param to cfg, ret = %d, len %d", ret, len);
			}
			break;
		case STATUS_ID_CMD_IGON:
			if (tm_get_time() - sm->start_time > WAIT_LOCAL_EVENT_TIME)
			{
			//发送识别码报文ID
			if(crtl_id_send(LCCTRL_CAN_TYP_EVENT, LCCTRL_CMD, &lcctrl_cmd_type) == 0)
			{
				sm->state = STATUS_WAIT_RANDOM_MSG_IGON;
				sm->start_time = tm_get_time();
				log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[lcctrl_cmd_type], sm->state);
			}else if(tm_get_time() - sm->start_time >= 300)
			{
                log_e( LOG_LCCTRL , "igon send crtl id timeout");
				sm->state = STATUS_WAIT_TIMOUT;
				errorcode = FT_CTRL_ERROR_SECURITY_FAIL;	
				}
			}			
			break;
			
		case STATUS_WAIT_RANDOM_MSG_IGON:
			if(LCCTRL_SIG_RANDOM  == *sig)
			{	//发送秘钥数据
				ctrl_bcm_encrypt_send1(LCCTRL_CAN_TYP_MIX, msg->buf, LCCTRL_CMD, &lcctrl_cmd_type);
				sm->start_time = tm_get_time();
				sm->state = STATUS_ENCRPYT_HANDSHAKE_IGON;
				log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
				break;
			}
			
			if(tm_get_time() - sm->start_time >= WAIT_PEPS_RANDOM_TIMOUT)
			{
				sm->state = STATUS_WAIT_TIMOUT;
				errorcode = FT_CTRL_ERROR_SECURITY_FAIL;
				log_e(LOG_LCCTRL, "igonwaiting random timout!");
			}
			break;
					
		case STATUS_ENCRPYT_HANDSHAKE_IGON:			
			ret = Inst_ft_check_lcctrl_M_resp_hande_result(&temp, WAIT_PEPS_HANDSHAKE_TIMOUT);
			if(ret)
			{
				if(((int)temp == 1) || ((int)temp == 3))/*handshake success*/						
				{
					sm->state = STATUS_WAIT_STATUS_IGON;
					sm->start_time = tm_get_time();
					log_i(LOG_LCCTRL, "%s, sm->state = %d, handshake success", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
				}else /*handshake Fail*/
				{
					log_e(LOG_LCCTRL, "%s, sm->state = %d, handshake error!", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
					sm->state = STATUS_BCM_RESPONSE_NG;
				}			
			}else if(tm_get_time() - sm->start_time >= WAIT_PEPS_HANDSHAKE_TIMOUT)
			{
				log_e(LOG_LCCTRL, "%s, sm->state = %d, waiting hankshake timout", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
				sm->state = STATUS_WAIT_TIMOUT;
				errorcode = FT_CTRL_ERROR_SECURITY_FAIL;	
			}
			else
			{
				log_i(LOG_LCCTRL, "%s, sm->state = %d, waiting hankshake result....", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
			}
			break;

		case STATUS_WAIT_STATUS_IGON:
			//igon阶段：要求通过0x18FF0534(电源档位信号)获取IG_ON执行结果
			//ready阶段：获取 0x18FF46EF ( 远程高压状态) READLY执行结果和获取 0x18FF0534(电源档位信号)  ACC执行结果
			errorcode = ft_igon_ready_check(lcctrl_cmd_type);
			if(errorcode == FT_CTRL_ERROR_NONE)
			{
				sm->start_time = tm_get_time();
				log_i(LOG_LCCTRL, "%s, sm->state = %d, ctrl cmd finished~ ^_^", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
					sm->state = STATUS_CHECK_EVENT_BEFORE;
				lcctrl_cmd_type = CTRL_ENGINE_READY; 
				}
			else if(tm_get_time() - sm->start_time >=  NM_CHECK_TIMOUT ) //5s
			{
				log_e(LOG_LCCTRL, "%s, sm->state = %d, waiting ctrl result fail!", ctrl_cmd_name[lcctrl_cmd_type], sm->state);
				sm->state = STATUS_WAIT_TIMOUT;
			}
			else
			{
				log_i(LOG_LCCTRL, "%s, sm->state = %d, waiting igon result....", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
			}
			break;		
		case STATUS_ID_CMD_READY:
			if(crtl_id_send(LCCTRL_CAN_TYP_EVENT, LCCTRL_CMD, &lcctrl_cmd_type) == 0)
				{
				sm->state = STATUS_WAIT_RANDOM_MSG_READY;
				sm->start_time = tm_get_time();
				log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[lcctrl_cmd_type], sm->state);
			}else if(tm_get_time() - sm->start_time >= 300)
			{
                log_e( LOG_LCCTRL , "ready send crtl id timeout");
				sm->state = STATUS_WAIT_IGOFF_TIMOUT;
				errorcode = FT_CTRL_ERROR_SECURITY_FAIL;	
			}
			break;
		case STATUS_WAIT_RANDOM_MSG_READY:
			if(LCCTRL_SIG_RANDOM  == *sig)
			{	//发送秘钥数据
				ctrl_bcm_encrypt_send1(LCCTRL_CAN_TYP_MIX, msg->buf, LCCTRL_CMD, &lcctrl_cmd_type);
				sm->start_time = tm_get_time();
				sm->state = STATUS_ENCRPYT_HANDSHAKE_READY;
				log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
				break;
			}
			
			if(tm_get_time() - sm->start_time >= WAIT_PEPS_RANDOM_TIMOUT)
			{
				sm->state = STATUS_WAIT_IGOFF_TIMOUT;
				errorcode = FT_CTRL_ERROR_SECURITY_FAIL;
				log_e(LOG_LCCTRL, "ready waiting random timout!");
			}
			break;
		case STATUS_ENCRPYT_HANDSHAKE_READY:			
			ret = Inst_ft_check_lcctrl_M_resp_hande_result(&temp, WAIT_PEPS_HANDSHAKE_TIMOUT);
			if(ret)
			{
				if(((int)temp == 1) || ((int)temp == 3))/*handshake success*/
				{
					sm->state = STATUS_WAIT_STATUS_READY;
					sm->start_time = tm_get_time();
					log_i(LOG_LCCTRL, "%s, sm->state = %d, handshake success", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
				}else /*handshake Fail*/
				{
					log_e(LOG_LCCTRL, "%s, sm->state = %d, handshake error!", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
					sm->state = STATUS_BCM_RESPONSE_IGOFF_NG;
				}			
			}else if(tm_get_time() - sm->start_time >= WAIT_PEPS_HANDSHAKE_TIMOUT)
			{
				log_e(LOG_LCCTRL, "%s, sm->state = %d, waiting hankshake timout", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
				sm->state = STATUS_WAIT_IGOFF_TIMOUT;
				errorcode = FT_CTRL_ERROR_SECURITY_FAIL;	
				}	
			else
			{
				log_i(LOG_LCCTRL, "%s, sm->state = %d, waiting hankshake result....", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
			}
			break;
		case STATUS_WAIT_STATUS_READY:
			errorcode = ft_igon_ready_check(lcctrl_cmd_type);
			if(errorcode == FT_CTRL_ERROR_NONE)
			{
				sm->start_time = tm_get_time();
				log_i(LOG_LCCTRL, "%s, sm->state = %d, ctrl cmd finished~ ^_^", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
				sm->state = STATUS_CHECK_EVENT_BEFORE;
					lcctrl_cmd_type = CTRL_OPEN_COLD_MACHINE;
			}
			else if(tm_get_time() - sm->start_time >=  ((lcctrl_cmd_type == CTRL_ENGINE_READY) ? WAIT_BCM_READY_H:WAIT_BCM_COLD_CTRL) )
			{
				log_e(LOG_LCCTRL, "%s, sm->state = %d, waiting ctrl result fail!", ctrl_cmd_name[lcctrl_cmd_type], sm->state);
				sm->state = STATUS_WAIT_IGOFF_TIMOUT;//STATUS_ON_OFF;
				//lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, errorcode, current_type, ask_tsp_msg);
				}
				else
				{
				log_i(LOG_LCCTRL, "%s, sm->state = %d, waiting ready result....", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
			}

			break;		
		case STATUS_ID_CMD_IGOFF:
			if(crtl_id_send(LCCTRL_CAN_TYP_EVENT, LCCTRL_CMD, &lcctrl_cmd_type) == 0)
			{
				sm->state = STATUS_WAIT_RANDOM_MSG_IGOFF;
				sm->start_time = tm_get_time();
				log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[lcctrl_cmd_type], sm->state);
			}else if(tm_get_time() - sm->start_time >= 300)
			{
                log_e( LOG_LCCTRL , "igoff send crtl id timeout");
				sm->state = STATUS_WAIT_TIMOUT;
				errorcode = FT_CTRL_ERROR_SECURITY_FAIL;	
				}	
			break;
		case STATUS_WAIT_RANDOM_MSG_IGOFF:
			if(LCCTRL_SIG_RANDOM  == *sig)
			{	//发送秘钥数据
				ctrl_bcm_encrypt_send1(LCCTRL_CAN_TYP_MIX, msg->buf, LCCTRL_CMD, &lcctrl_cmd_type);
				sm->start_time = tm_get_time();
				sm->state =  STATUS_ENCRPYT_HANDSHAKE_IGOFF;
				lccold_allow_logout = 1;  //ig_on-ig_off期间禁止因为下电导致logout
				log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
				break;
			}
			
			if(tm_get_time() - sm->start_time >= WAIT_PEPS_RANDOM_TIMOUT)
			{
				sm->state = STATUS_WAIT_TIMOUT;
				errorcode = FT_CTRL_ERROR_SECURITY_FAIL;
				log_e(LOG_LCCTRL, "igoff waiting random timout!");
			}
			break;
		case STATUS_ENCRPYT_HANDSHAKE_IGOFF:			
			ret = Inst_ft_check_lcctrl_M_resp_hande_result(&temp, WAIT_PEPS_HANDSHAKE_TIMOUT);
			if(ret)
			{
				if(((int)temp == 1) || ((int)temp == 3))/*handshake success*/
				{
					sm->state = STATUS_WAIT_STATUS_IGOFF;
					sm->start_time = tm_get_time();
					log_i(LOG_LCCTRL, "%s, sm->state = %d, handshake success", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
				}else /*handshake Fail*/
				{
					log_e(LOG_LCCTRL, "%s, sm->state = %d, handshake error!", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
					sm->state = STATUS_BCM_RESPONSE_NG;
				}			
			}else if(tm_get_time() - sm->start_time >= WAIT_PEPS_HANDSHAKE_TIMOUT)
			{
				log_e(LOG_LCCTRL, "%s, sm->state = %d, waiting hankshake timout", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
				sm->state = STATUS_WAIT_TIMOUT;
				errorcode = FT_CTRL_ERROR_SECURITY_FAIL;	
			}
			else
			{
				log_i(LOG_LCCTRL, "%s, sm->state = %d, waiting hankshake result....", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
			}
			break;
		case STATUS_WAIT_STATUS_IGOFF:
			errorcode = ft_igon_ready_check(lcctrl_cmd_type);
			if(errorcode == FT_CTRL_ERROR_NONE)
			{
				sm->start_time = tm_get_time();
				log_i(LOG_LCCTRL, "%s, sm->state = %d, ctrl cmd finished~ ^_^", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
				sm->state = STATUS_ON_OFF;
				if(sm->typ == CTRL_CLOSE_COLD_MACHINE)
				{
					lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_EXECUTION_SUCCESS, FT_CTRL_ERROR_NONE, current_type, ask_tsp_msg);
				}
			}
			else if(tm_get_time() - sm->start_time >=  ((lcctrl_cmd_type == CTRL_ENGINE_READY) ? WAIT_BCM_READY_H:WAIT_LOCAL_EVENT_WAIT_AFTER_OFF) )
			{
				log_e(LOG_LCCTRL, "%s, sm->state = %d, waiting ctrl result fail!", ctrl_cmd_name[lcctrl_cmd_type], sm->state);
				sm->state = STATUS_WAIT_TIMOUT;
			}
			else
			{
				log_i(LOG_LCCTRL, "%s, sm->state = %d, waiting igoff result....", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
			}

			break;		
			
		//执行READY阶段/命令执行阶段
		case STATUS_CHECK_EVENT_BEFORE:	
			if ((lcctrl_cmd_type == CTRL_OPEN_COLD_MACHINE) || \
				((lcctrl_cmd_type == CTRL_ENGINE_READY) && (tm_get_time() - sm->start_time > WAIT_LOCAL_EVENT_WAIT_AFTER_ON)))
			{
				//主要用于检查远程引擎控制的状态信号，并根据这些信号的状态返回相应的错误代码或状态代码
				//车门关闭 &手刹拉起 &车辆档位为N档 &加速踏板开度等于0% &设防报警状态未触发
				errorcode = check_remote_cold_event_after_on_before_process();
				if(errorcode == -1)//在CAN通信中未能检测到信号
				{
					log_e(LOG_LCCTRL, "%s, sm->state = %d, dbc not loaded", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
					sm->state = STATUS_WAIT_IGOFF_TIMOUT;
					sm->start_time = tm_get_time();
				}else if(errorcode == FT_CTRL_ERROR_NONE)//条件成立
				{
					sm->state = STATUS_ID_CMD_READY;
					if (lcctrl_cmd_type == CTRL_OPEN_COLD_MACHINE)
					{
						ctrl_bcm_cold_machine(ask_tsp_msg);	//向mcu端发送 0x18FFED4A 启动冷机
						sm->state = STATUS_CMD_FINISH;
					}
					sm->start_time = tm_get_time();
					log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
				}else//条件不成立
				{
					log_e(LOG_LCCTRL, "%s, sm->state = %d, ready or opening cold Vehicle status error,event happen:0x%02x", ctrl_cmd_name[lcctrl_cmd_type], sm->state, errorcode);
					sm->state = STATUS_LOCAL_EVNET_AFTER_ON;
					sm->start_time = tm_get_time();
					lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, errorcode, current_type, ask_tsp_msg);
				}
			}
			break;

		//命令执行阶段 开启打冷持续时间
		//改为通过命令方式匹配入口条件sm->typ，新增conte阶段存储持续时间和状态机信息，保证异常重启后获取信息让状态机正常
		case STATUS_CMD_FINISH:

			//检查命令执行后的状态 
			errorcode = lcctrl_check_coldstatus_after_cmd(&sm->typ, &target_result, ask_tsp_msg);
			if(errorcode == -1)//在CAN通信中未能检测到信号
			{
				log_e(LOG_LCCTRL, "%s, sm->state = %d, dbc not loaded", ctrl_cmd_name[lcctrl_cmd_type], sm->state);
				sm->state = STATUS_WAIT_IGOFF_TIMOUT;
				sm->start_time = tm_get_time();
			}
			else if(errorcode == CHECK_OK)
			{
				if(lcctrl_cmd_type == CTRL_OPEN_COLD_MACHINE)
				{
				sm->state = STATUS_CMD_CONTINUE;//STATUS_CMD_FINISH;	
					lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_EXECUTION_SUCCESS_TIMING, FT_CTRL_ERROR_NONE, current_type, ask_tsp_msg); //执行成功,计时中
				log_i(LOG_LCCTRL, "%s, sm->state = %d, ctrl cold open sucess", ctrl_cmd_name[lcctrl_cmd_type],sm->state);	
				}
				else{
					sm->state = STATUS_ID_CMD_IGOFF;
					log_i(LOG_LCCTRL, "%s, sm->state = %d, ctrl cold close sucess", ctrl_cmd_name[lcctrl_cmd_type],sm->state);
				}
			}
			else if(tm_get_time() - sm->start_time >= WAIT_BCM_OPEN_ORCLOSE_COLD )
			{
				log_e(LOG_LCCTRL, "%s, sm->state = %d, waiting ctrl result fail!", ctrl_cmd_name[lcctrl_cmd_type], sm->state);
				if(lcctrl_cmd_type == CTRL_OPEN_COLD_MACHINE)
				{
					sm->state = STATUS_WAIT_IGOFF_TIMOUT;
				}
				else
				{
					sm->state = STATUS_ID_CMD_IGOFF;
				}
			}
			else
			{
				log_i(LOG_LCCTRL, "%s, sm->state = %d, waiting result....", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
			}
			break;
			
		case STATUS_CMD_CONTINUE:
		    if(2 != param_cold.is_valid)
            {
                uint64_t cur_time = 0;
                tm_get_second(&cur_time);
                len = sizeof(lcc_cfg_param_t);
                memset(&param_cold, 0, len);
                param_cold.is_valid = 2;
                param_cold.end_time = cur_time + sm->hold_time/1000;
                param_cold.sm_state = sm->state;
                param_cold.type = sm->typ;
                param_cold.hold_time = sm->hold_time;
                int ret = cfg_set_para(CFG_ITEM_REMOTE_COLD, &param_cold, len);
                log_o(LOG_LCCTRL, "set lcc main cold param to cfg, ret = %d, len %d", ret, len);
            }
			if(tm_get_time() - sm->start_time >= sm->hold_time)
			{
				log_e(LOG_LCCTRL, "%s, keep cold open timeout!", ctrl_cmd_name[lcctrl_cmd_type]);
				sm->state = STATUS_LOCAL_EVNET_AFTER_ON;
				lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_EXECUTION_TIMED_OUT, FT_CTRL_ERROR_NONE, current_type, ask_tsp_msg); //计时时间到，主动关闭
			break;
			}

			errorcode = check_remote_cold_event_after_on_before_process();
			if(errorcode != CHECK_OK)
			{
				log_e(LOG_LCCTRL, "%s, sm->state = %d, keeping open cold Vehicle status error, event happen:0x%02x", ctrl_cmd_name[lcctrl_cmd_type], sm->state, errorcode);
				sm->state = STATUS_LOCAL_EVNET_AFTER_ON;
				lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_EXECUTION_INTERRUPTED, errorcode, current_type, ask_tsp_msg); //计时时间到，主动关闭
			break;
			}

			break;

		case STATUS_COLD_HOLD_TIMOUT:
			sm->state = STATUS_ID_CMD_IGOFF;
			lcctrl_cmd_type = CTRL_ENGINE_IGOFF;
			log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
			sm->start_time = tm_get_time();
			sm->receive_time = 0;
			sm->hold_time = 0;
			ask_tsp_msg->ctrlid = FT_CTRL_CLOSE_COLD_MACHINE;
			ctrl_bcm_cold_machine(ask_tsp_msg);	//向mcu端发送 0x18FFED4A 关闭冷机
            break;

		case STATUS_BCM_RESPONSE_NG: //握手失败
			sm->state = STATUS_ON_OFF;
			if ((sm->typ == CTRL_CLOSE_COLD_MACHINE) && (lcctrl_cmd_type == CTRL_ENGINE_IGOFF)) 
			{
				;
			}//关闭打冷IGOFF时候才上报[开启打冷&&IGON或关闭打冷&&IGOFF]
			else{
				lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, FT_CTRL_ERROR_SECURITY_FAIL, current_type, ask_tsp_msg);//身份验证失败
			}
			break;
		case STATUS_WAIT_TIMOUT:  //等待超时
			sm->state = STATUS_ON_OFF;
			if ((sm->typ == CTRL_CLOSE_COLD_MACHINE) && (lcctrl_cmd_type == CTRL_ENGINE_IGOFF)) 
			{
				;
			}//关闭打冷IGOFF时候才上报[开启打冷&&IGON或关闭打冷&&IGOFF]
			else{
			lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, errorcode, current_type, ask_tsp_msg);//响应超时
			}
			break;
		case STATUS_BCM_RESPONSE_IGOFF_NG: //握手失败 --包含READY和开启打冷异常处理
			sm->state = STATUS_ID_CMD_IGOFF;
			lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, FT_CTRL_ERROR_SECURITY_FAIL, current_type, ask_tsp_msg);//身份验证失败
			break;
		case STATUS_WAIT_IGOFF_TIMOUT:  //等待超时--包含READY和开启打冷异常处理
			sm->state = STATUS_ID_CMD_IGOFF;
			lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, errorcode, current_type, ask_tsp_msg);//响应超时
			break;
        case STATUS_LOCAL_EVNET_AFTER_ON: //本地事件车辆状态条件不满足
			sm->state = STATUS_ID_CMD_IGOFF;
			lcctrl_cmd_type = CTRL_ENGINE_IGOFF;
			log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[lcctrl_cmd_type], sm->state);	
			sm->start_time = tm_get_time();
			ask_tsp_msg->ctrlid = FT_CTRL_CLOSE_COLD_MACHINE;
			ctrl_bcm_cold_machine(ask_tsp_msg);	//向mcu端发送 0x18FFED4A 关闭冷机
            break;
        case STATUS_ON_OFF:
            sm->start_time = tm_get_time();
            sm->receive_time = 0;
            sm->hold_time = 0;
			len = sizeof(lcc_cfg_param_t);
		    memset(&param_cold, 0, sizeof(lcc_cfg_param_t));
            param_cold.is_valid = 0;
            int ret = cfg_set_para(CFG_ITEM_REMOTE_COLD, &param_cold, len);
			log_o(LOG_LCCTRL, "set lcc main cold param to cfg, ret = %d, len %d", ret, len);
            lcctrl_on_release_by_type(sm->typ);
            log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[lcctrl_cmd_type], sm->state);
            sm->state = STATUS_NM_OFF;
			lcctrl_cmd_type = CTRL_ENGINE_IGON;
            break;
		case STATUS_NM_OFF:
			lcctrl_remote_wake_release_by_type(sm->typ); //释放特定类型的远程唤醒(remote_wake_need=0)
			if(tm_get_time() - sm->start_time >= WAIT_BCM_ON_OFF) 
			{
				ctrl_bcm_cold_remotectrl(FT_CTRL_ENGINE_IGOFF); //延迟2s发送
				lcctrl_remote_nm_wake_off(); //将 MPU状态和故障同步到 MCU
				sm->state = 0;
				sm->start_time = 0;
				lccold_allow_logout = 0;
				log_i(LOG_LCCTRL, "%s, sm->state = %d, nm off and over", ctrl_cmd_name[sm->typ], sm->state);	
				lcctrl_set_sleep_allow_inter(sm->typ, 1); //允许进入睡眠状态
			}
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
	
	//平台下发启动冷机指令，终端发起IG_ON-->READY(启动发动机)-->发送启动冷机指令
	if (LCCTRL_SIG_CTRCMD == *sig)
   	{	
        log_o(LOG_LCCTRL, "typ = %d ,sm->typ = %d", *typ , sm->typ);
        if(sm->typ != *typ)
        {
            return 1;
        }
    
		*sig = LCCTRL_SIG_TIMEOUT;	
		//执行远程引擎事件之前条件检查
		errorcode = check_before_remote_cold_event();
		
		//根据result的取值执行不同的操作，包括设置状态机状态、发送控制消息等
		if(lcctrl_remote_cold_before_event_action(sm, msg, errorcode, &sm->typ) != 0)
		{
			return -1;
		}	

		memcpy(&ask_tsp_msg, &msg->tsp_cmd, sizeof(ask_tsp_msg));
		sm->start_time = tm_get_time();
		sm->receive_time = tm_get_time();
		sm->hold_time = ask_tsp_msg.other_para.holdtime * 1000; //持续时间S

		log_i(LOG_LCCTRL, "keep time = %d s, %llu ms", ask_tsp_msg.other_para.holdtime, sm->hold_time);	
	}
	else if(*typ == CTRL_CLOSE_COLD_MACHINE && sm->state == STATUS_CMD_CONTINUE)
	{
		sm->state = STATUS_NM_OFF;
		sm->receive_time = 0;
		sm->hold_time = 0;
		sm->start_time = 0; 
		log_i(LOG_LCCTRL, "%s, quit prosess of receiving cold off cmd", ctrl_cmd_name[sm->typ]);	
		return -1;
	}
	
	//在特定状态下执行远程本地事件操作，并根据结果更新状态机的状态 此处直接IG_ON
	lcctrl_cold_state(sm, sig, msg, &ask_tsp_msg, &errorcode, &sm->typ);
	
	return 0;
}


int lcctrl_defrost_and_settemp_state(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, tsp_ctrl_msg* ask_tsp_msg, uint32_t* re_errorcode, int *current_type)
{
	double temp = 0;
	uint8_t errorcode = 0;
	int ret = -1,len = 0;
	unsigned int target_result = 0;
	switch (sm->state)
	{	
		case STATUS_CHECK_EVENT_BEFORE:	
			//主要用于检查远程引擎控制的状态信号，并根据这些信号的状态返回相应的错误代码或状态代码
			//车门关闭 &手刹拉起 &车辆档位为N档 &加速踏板开度等于0% &设防报警状态未触发
			ret = check_remote_cold_event_after_on_before_process();
			if(ret == -1)//在CAN通信中未能检测到信号
			{
				sm->state = STATUS_WAIT_TIMOUT;
				sm->start_time = tm_get_time();
				log_e(LOG_LCCTRL, "%s, sm->state = %d, dbc not loaded", ctrl_cmd_name[sm->typ], sm->state);	
			}else if(ret == 0)//条件成立
			{
				ret = ft_check_operate_status();
				if(ret != 0)
				{
					log_e(LOG_LCCTRL, "%s, errorcode:%02x, sm->state = %d", ctrl_cmd_name[sm->typ], ret, sm->state);
					lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, ret, current_type, ask_tsp_msg);//身份验证失败
					sm->state = STATUS_NM_OFF;
					sm->start_time = tm_get_time();
				}
				else
				{
				ctrl_bcm_cold_machine(ask_tsp_msg);	//远控打冷命令发送到mcu
				sm->state = STATUS_ON_CMD;
				sm->start_time = tm_get_time();
				log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[sm->typ], sm->state);	
				}
			}else//条件不成立
			{
				log_e(LOG_LCCTRL, "%s, errorcode:%02x, sm->state = %d", ctrl_cmd_name[sm->typ], ret, sm->state);	
				sm->state = STATUS_LOCAL_EVNET_AFTER_ON;
				sm->start_time = tm_get_time();
			}
		break;

		case STATUS_ON_CMD:
			sm->state = STATUS_CMD_CONTINUE;
			sm->start_time = tm_get_time();
			log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[sm->typ], sm->state);
			break;
		//命令执行阶段
		case STATUS_CMD_CONTINUE:	
			errorcode = lcctrl_check_coldstatus_after_cmd(&sm->typ, &target_result, ask_tsp_msg);
			if(errorcode == FT_CTRL_ERROR_NONE)
			{
				sm->start_time = tm_get_time();
				sm->state = STATUS_CMD_FINISH;	
				log_i(LOG_LCCTRL, "%s, sm->state = %d, ctrl cmd finished~ ^_^", ctrl_cmd_name[sm->typ], sm->state);	
			}
			else if(tm_get_time() - sm->start_time >= ((sm->typ == CTRL_MANUAL_DEFROST) ? WAIT_BCM_ANUAL_DEFROST :WAIT_BCM_ANUAL_TEMP))//除霜临时改为30s 稳定后10s
			{
				log_e(LOG_LCCTRL, "%s, sm->state = %d, waiting ctrl result fail!", ctrl_cmd_name[sm->typ], sm->state);
				sm->state = STATUS_ON_OFF;
				lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, errorcode, current_type, ask_tsp_msg);
			}
			else
			{
				log_i(LOG_LCCTRL, "%s, sm->state = %d, waiting result....", ctrl_cmd_name[sm->typ], sm->state);	
			}			
			break;
			
		case STATUS_CMD_FINISH:
			if (sm->typ == FT_CTRL_ENGINE_IGOFF) //关闭打冷IGON->IGOFF流程
			{
				sm->state = STATUS_ID_CMD;
			}
			else{
				sm->state = STATUS_ON_OFF;
			}
			lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_RESULT_EXE_SUCCESS, FT_CTRL_ERROR_NONE, current_type, ask_tsp_msg); //执行成功
			break;
//IG_ON-->IG_OFF beg
		case STATUS_ID_CMD:
			//发送识别码报文ID
			if(crtl_id_send(LCCTRL_CAN_TYP_EVENT, LCCTRL_CMD,  &(sm->typ)) == 0)
			{
				sm->state = STATUS_WAIT_RANDOM_MSG;
				sm->start_time = tm_get_time();
				log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[sm->typ], sm->state);	
			}else if(tm_get_time() - sm->start_time >= 300)
			{
                log_e( LOG_LCCTRL , "%s, sm->state = %d, IG_ON-->IG_OFF timeout",  ctrl_cmd_name[sm->typ],sm->state);				
				sm->state = STATUS_WAIT_TIMOUT;			
			}			
			break;
			
		case STATUS_WAIT_RANDOM_MSG:
			if(LCCTRL_SIG_RANDOM  == *sig)
			{	//发送秘钥数据
				ctrl_bcm_encrypt_send1(LCCTRL_CAN_TYP_MIX, msg->buf, LCCTRL_CMD,  &(sm->typ));
				sm->start_time = tm_get_time();
				sm->state = STATUS_ENCRPYT_HANDSHAKE;	
				break;
			}
			
			if(tm_get_time() - sm->start_time >= WAIT_PEPS_RANDOM_TIMOUT)
			{
				log_e(LOG_LCCTRL, "waiting random timout!");
				sm->state = STATUS_WAIT_TIMOUT;	
			}
			break;
					
		case STATUS_ENCRPYT_HANDSHAKE:			
			//0x18FFE834 握手状态,temp握手结果:1=成功
			ret = Inst_ft_check_lcctrl_M_resp_hande_result(&temp, WAIT_PEPS_HANDSHAKE_TIMOUT);
			if(ret)
			{
				if(((int)temp == 1) || ((int)temp == 3))/*handshake success*/						
				{
					sm->state = STATUS_WAIT_STATUS_FINISH;
					sm->start_time = tm_get_time();
					log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[sm->typ], sm->state);	
				}else /*handshake Fail*/
				{
					log_e(LOG_LCCTRL, "%s, sm->state = %d, handshake error!", ctrl_cmd_name[sm->typ], sm->state);	
					sm->state = STATUS_BCM_RESPONSE_NG;
				}			
			}else if(tm_get_time() - sm->start_time >= WAIT_PEPS_HANDSHAKE_TIMOUT)
			{
				log_e(LOG_LCCTRL, "%s, sm->state = %d, waiting hankshake timout", ctrl_cmd_name[sm->typ], sm->state);
				sm->state = STATUS_WAIT_TIMOUT;
			}
			else
			{
				log_i(LOG_LCCTRL, "%s, sm->state = %d, waiting hankshake result....", ctrl_cmd_name[sm->typ], sm->state);	
			}
			break;
		case STATUS_WAIT_STATUS_FINISH:
		   //igon->off阶段：要求通过 0x18FF0534 (电源档位信号)获取ACC执行结果
			errorcode = ft_igon_ready_check(FT_CTRL_ENGINE_IGOFF);
			if(errorcode == FT_CTRL_ERROR_NONE)
			{
				sm->start_time = tm_get_time();
				sm->state = STATUS_ON_OFF;
				lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_RESULT_EXE_SUCCESS, FT_CTRL_ERROR_NONE, current_type, ask_tsp_msg);	
				log_i(LOG_LCCTRL, "%s, sm->state = %d, ctrl cmd finished~ ^_^", ctrl_cmd_name[sm->typ], sm->state);	
			}

			else if(tm_get_time() - sm->start_time >= WAIT_LOCAL_EVENT_WAIT_AFTER_OFF)
			{
				log_e(LOG_LCCTRL, "%s, sm->state = %d, waiting ctrl result fail!", ctrl_cmd_name[sm->typ], sm->state);
				sm->state = STATUS_ON_OFF;
				lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, errorcode, current_type, ask_tsp_msg);
			}
			else
			{
				log_i(LOG_LCCTRL, "%s, sm->state = %d, waiting result....", ctrl_cmd_name[sm->typ], sm->state);	
			}

			break;
//IG_ON-->IG_OFF end			
		case STATUS_BCM_RESPONSE_NG: //握手失败
			sm->state = STATUS_ON_OFF;
			lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, FT_CTRL_ERROR_SECURITY_FAIL, current_type, ask_tsp_msg);//身份验证失败
			break;

		case STATUS_WAIT_TIMOUT:  //等待超时
			sm->state = STATUS_ON_OFF;

			lcctrl_ask_cold_tsp_result(&sm->typ, FT_CTRL_EXECUTION_FAILURE, FT_CTRL_ERROR_NONE, current_type, ask_tsp_msg);//响应超时
			break;

        case STATUS_LOCAL_EVNET_AFTER_ON: //本地事件车辆状态条件不满足，走IG_ON-->IG_OFF流程
			sm->state = STATUS_ID_CMD;
			sm->typ = FT_CTRL_ENGINE_IGOFF;
			log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[sm->typ], sm->state);	

			sm->start_time = tm_get_time();
			ask_tsp_msg->ctrlid = FT_CTRL_CLOSE_COLD_MACHINE;
			ctrl_bcm_cold_machine(ask_tsp_msg);	//向mcu端发送 0x18FFED4A 关闭冷机
            break;
        case STATUS_ON_OFF:
            sm->start_time = tm_get_time();
            sm->receive_time = 0;
            sm->hold_time = 0;
			len = sizeof(lcc_cfg_param_t);
			log_o(LOG_LCCTRL, "set lcc main cold param to cfg, ret = %d, len %d", ret, len);
            sm->state = STATUS_NM_OFF;
            log_i(LOG_LCCTRL, "%s, sm->state = %d", ctrl_cmd_name[sm->typ], sm->state);
            break;		
		case STATUS_NM_OFF:	
			lcctrl_remote_wake_release_by_type(sm->typ); //释放特定类型的远程唤醒(remote_wake_need=0)
			if((tm_get_time() - sm->start_time >= WAIT_BCM_ON_OFF) || (dev_get_KL15_signal() == 0))
			{
				lcctrl_remote_nm_wake_off(); //远程唤醒关闭操作 同步到mcu
				sm->state = 0;
				sm->start_time = 0;
				log_i(LOG_LCCTRL, "%s, sm->state = %d, nm off and over", ctrl_cmd_name[sm->typ], sm->state);	
				lcctrl_set_sleep_allow_inter(sm->typ, 1); //允许进入睡眠状态
			}
			break;
			
		default:	
			break;
	}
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
			log_e(LOG_LCCTRL, "hold lcctrl cold timeout, begin to auto send lcctrl close cold! ctrlid %02x",ask_tsp_msg.ctrlid);
		}
	}


	if (LCCTRL_SIG_CTRCMD == *sig && sm->typ == *typ)
	{	
		log_o(LOG_LCCTRL, "typ = %d ,sm->typ = %d", *typ , sm->typ);
		*sig = LCCTRL_SIG_TIMEOUT;	
		//errorcode = check_before_remote_cold_event();
		if(lcctrl_remote_cold_before_event_action(sm, msg, errorcode, &sm->typ) != 0)
		{
			return -1;
		}	

		memcpy(&ask_tsp_msg, &msg->tsp_cmd, sizeof(ask_tsp_msg));
		sm->state = STATUS_ON_CMD;
	}
    //在特定状态下执行远程本地事件操作，并根据结果更新状态机的状态

	lcctrl_cold_state(sm, sig, msg, &ask_tsp_msg, &errorcode, &sm->typ);
	
	return 0;
}

int lcctrl_cold_set(ctrl_sm_t *sm, int* sig, lcctrl_msg_t *msg, int* typ)
{
	static uint32_t errorcode = 0xf;	
	static tsp_ctrl_msg ask_tsp_msg;

	if (LCCTRL_SIG_CTRCMD == *sig && sm->typ == *typ)
	{	
		*sig = LCCTRL_SIG_TIMEOUT;	
		if(lcctrl_remote_cold_before_event_action(sm, msg, errorcode, &sm->typ) != 0)
		{
			return -1;
		}	

		memcpy(&ask_tsp_msg, &msg->tsp_cmd, sizeof(ask_tsp_msg));
		sm->state = STATUS_CHECK_EVENT_BEFORE;
	}

    //在特定状态下执行远程本地事件操作，并根据结果更新状态机的状态

	lcctrl_defrost_and_settemp_state(sm, sig, msg, &ask_tsp_msg, &errorcode, &sm->typ);
	
	return 0;
}