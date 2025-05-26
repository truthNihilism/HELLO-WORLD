#include <stdint.h>
#include <pthread.h>
#include "lcctrl_sm.h"
#include <stddef.h>
#include "timer.h"
#include "log.h"
#include "dev_api.h"
#include "lcctrl_lock_seek.h"
#include "lcctrl_auth_vin.h"
#include "scom_msg_def.h"
#include "scom_api.h"
#include "aes.h"
#include "string.h"
#include "dev_api.h"
#include "foton_api.h"
#include "lcctrl_api.h"
#include "lcctrl_cold.h"
#include "cfg_api.h"


static pthread_mutex_t lcctrl_remote_mcu_mutex;
static pthread_mutex_t lcctrl_process_status;


/**********************************************************************
	int typ;														//reserve: State Machine Type (defined in lcctrl_cmd_type_t)
    int sidtyp;
	int (*fun)(struct _ctrl_sm *, int*, lcctrl_msg_t *, int *);
    int state;														//State, 0 is idle, others are defined by specific control commands themselves
    unsigned long long receive_time;								//Receiving remote control time, mainly for air conditioning start time and engine start time
    unsigned long long start_time;									//Time of each step state machine for each period of timeout
    unsigned long long hold_time;
************************************************************************/
ctrl_state_t ctrl_state =
{
    .wakeup_vehi_st = CTRL_WKUPVEHI_ST_NO,		//reserved
    .security_auth_st = CTRL_SECAUTH_ST_NO,		//reserved
    .ctrl_process = CTRL_PROCESS_NO_USE,
    .remote_wake_need = 0,
	.on_need = 0,

    .ctrl_sm =
    {
        /*type      ,sidytpy     ,fun        ,state     ,recv_time      ,start_time     ,hold_time  ,fun()*/
    
        {(int)CTRL_UNLOCK_VEHI  ,   0xff,   lcctrl_lock_seek,               0,  0,  0,  0,  NULL},
        {(int)CTRL_LOCK_VEHI    ,   0xff,   lcctrl_lock_seek,               0,  0,  0,  0,  NULL},
        {(int)CTRL_DANGER_OPEN  ,   0xff,   lcctrl_lock_seek,               0,  0,  0,  0,  NULL},
        {(int)CTRL_DANGER_CLOSE ,   0xff,   lcctrl_lock_seek,               0,  0,  0,  0,  NULL},
        {(int)CTRL_SEEK_VEHI    ,   0xff,   lcctrl_lock_seek,               0,  0,  0,  0,  NULL},
        {(int)CTRL_OPEN_COLD_MACHINE  ,0xff,   lcctrl_cold_on,            0,  0,  0,  0,  NULL},//新增启动冷机
        {(int)CTRL_CLOSE_COLD_MACHINE ,0xff,   lcctrl_cold_off,           0,  0,  0,  0,  NULL},//新增关闭冷机
        {(int)CTRL_MANUAL_DEFROST  ,   0xff,   lcctrl_cold_set,           0,  0,  0,  0,  NULL},//除霜
        {(int)CTRL_TEMPERATURE_SET ,   0xff,   lcctrl_cold_set,           0,  0,  0,  0,  NULL},//调温
    //    {(int)CTRL_OPEN_BATTERY_HEART,    0xff,   lcctrlnew_lock_seek,               0,  0,  0,  0,  NULL},
    //    {(int)CTRL_CLOSE_BATTERY_HEART,   0xff,   lcctrlnew_lock_seek,               0,  0,  0,  0,  NULL},
        //{(int)CTRL_VIN_CHANGE_VERTIFY_ID  , 0xff, lcctrl_vertify_id,          0,  0,  0,  0,  NULL},
        //{(int)CTRL_REMOTE_DIAGNOSIS       , 0xff, lcctrl_remote_diagnosis,    0,  0,  0,  0,  NULL},
    },
};

FT_CTRL_ACCOUNT_ST ctrl_cmd_type[ CTRL_MAX ] = {
    /* ctrl_result  ,  cmd id             ,       cmd password                timeout */
    {    2  , FT_CTRL_UNLOCK_DOOR     , { 0x02 , 0x00 , 0x00 , 0x00 , 0x00 } , 1 },     //CTRL_UNLOCK_VEHI
    {    1  , FT_CTRL_LOCK_DOOR       , { 0x01 , 0x00 , 0x00 , 0x00 , 0x00 } , 1 },     //CTRL_LOCK_VEHI
    {    1  , FT_CTRL_OPEN_ALARM      , { 0x00 , 0x04 , 0x00 , 0x00 , 0x00 } , 3 },     //CTRL_DANGER_OPEN
    {    1  , FT_CTRL_CLOSE_ALARM     , { 0x00 , 0x08 , 0x00 , 0x00 , 0x00 } , 3 },     //CTRL_DANGER_CLOSE
    {    1  , FT_CTRL_SEEK_VEHILE     , { 0x00 , 0x00 , 0x04 , 0x00 , 0x00 } , 3 },     //CTRL_SEEK_VEHI
    {    1  , FT_CTRL_ENGINE_IGON     , { 0x05 , 0x12 , 0x00 , 0x10, 0x22 } , 5 },     //CTRL_ENGINE_IGON
    {    1  , FT_CTRL_ENGINE_READY    , { 0x40 , 0x00 , 0x00 , 0x00, 0x00 } , 7 },     //CTRL_ENGINE_READY
    {    1  , FT_CTRL_ENGINE_IGOFF    , { 0x80 , 0x00 , 0x00 , 0x00, 0x00 } , 2 },     //CTRL_ENGINE_CLOSE
    {    1  , FT_CTRL_OPEN_COLD_MACHINE,{ 0x00 , 0x00 , 0x01 , 0x00, 0x00 } , 2 },     //CTRL_OPEN_COLD_MACHINE
    {    1  , FT_CTRL_CLOSE_COLD_MACHINE , { 0x00 , 0x00 , 0x02 , 0x00, 0x00 } , 2 },  //CTRL_CLOSE_COLD_MACHINE
    {    1  , FT_CTRL_MANUAL_DEFROST  , { 0x00 , 0x00 , 0x00 , 0x00, 0x00 } , 2 },     //CTRL_MANUAL_DEFROST
    {    1  , FT_CTRL_TEMPERATURE_SET , { 0x00 , 0x00 , 0x00 , 0x00, 0x00 } , 2 },     //CTRL_TEMPERATURE_SET
    {    1  , FT_CTRL_OPEN_TIMING_HEART  , { 0xF2 , 0x00 , 0x00 , 0x00, 0x00 } , 2 },     //CTRL_OPEN_TIMING_HEART
    {    1  , FT_CTRL_CLOSE_TIMING_HEART , { 0xF3 , 0x00 , 0x00 , 0x00, 0x00 } , 2 },     //CTRL_CLOSE_TIMING_HEART
    {    1  , FT_CTRL_OPEN_CHARGE_KEEPWARM  , { 0xF4 , 0x00 , 0x00 , 0x00, 0x00 } , 2 },  //CTRL_OPEN_CHARGE_KEEPWARM
    {    1  , FT_CTRL_CLOSE_CHARGE_KEEPWARM , { 0xF5 , 0x00 , 0x00 , 0x00, 0x00 } , 2 },  //CTRL_CLOSE_CHARGE_KEEPWARM
};

//control command name
unsigned char ctrl_cmd_name[CTRL_NULL][50] = 
{
    {"Central control unlock"},
    {"Central control lock"},
    {"Daming Report Close"},
    {"Daming Report Open"},
    {"Car searching"},
    {"control ig_on"},             //IG_ON
    {"control engine ready"},      //发动机控制打开
    {"control engine off"},        //动机控制关闭 
    {"control cold machine open"}, //启动冷机
    {"control cold machine close"},//关闭冷机
    {"control manual defrost"},    //除霜
    {"control temp set"},          //调温
    {"control timing heart open"},    //定时加热开
    {"control timing heart close"},   //定时加热关
    {"control charge keepwarm open"}, //充电保温开
    {"control charge keepwarm close"},//充电保温关
    {"VIN CHANGE ID"},
};

unsigned char ctrl_remote_error[][64] = 
{
	{"0: Control content format error "},
	{"1: Response timeout"},
	{"2: Bus communication error"},
	{"3: ACC not off or not sleep"},
	{"4: Authentication Failure"},
	{"5: Defense alarm trigge"},
	{"6: Open door"},
	{"7: Accelerator pedal valid"},
	{"8: Bcm fail"},
	{"9: Handbrake release"},
	{"10:Fule level too low"},
	{"11: Gear change"},
	{"12: Battery voltage too low"},
	{"13: Accelerator pedal opening is greater than 0%"},
};

/*
unsigned char ctrl_remote_engine_error[][128] = 
{
	{"0: Control content error"},
	{"1: Response timeout"},
	{"2: Bus communication error"},
	{"3: ACC not off or car not sleep"},
	{"4: Authentication Failure"},
	{"5: Doors and cover open"},
	{"6: Voltage not in range"},
	{"7: Handbrake invalid "},
	{"8: Fuel level below 20% "},
	{"9: Current communication failure"},
	{"10: Alarm of fortification status "},
	{"11: Gear status change"},
	{"12: Door maneuver  "},
	{"13: Accelerator pedal valid"},
	{"14: Non-P or N gear "},
	{"0xF: Invalid"},
};
*/


/****************************************************************
function:     ft_lcctrl_get_pass_code
description:  foton remote control get command password
input:        cmd code , void buff
output:       passwod code
return:       password length
****************************************************************/
int ft_lcctrl_get_pass_code ( uint8_t cmd , unsigned char* pass_code , int pass_len)
{
    if( pass_code == NULL || pass_len < CTRL_AUTH_PASSWORD_LENGTH )
    {
        log_e( LOG_LCCTRL , "Input Parameter Invalid ,pass_code ->%d  pass_len -> %d " , (pass_code == NULL)?0:1 ,pass_len );
        return  0;
    }
    int i = 0;

    for( i = 0; i < CTRL_MAX ; i++)
    {
        if( ctrl_cmd_type[i].head_code == cmd )
        {
            break;
        }
    }
    if( i >= CTRL_MAX )
    {
        log_e( LOG_FOTON , " PassWord not find !!! " );
        return 0;
    }

    memcpy(pass_code , ctrl_cmd_type[i].pass_code , CTRL_AUTH_PASSWORD_LENGTH );
    log_o( LOG_LCCTRL , "cmd %d :pass_code: %X %X %X %X %X" , cmd , pass_code[0], pass_code[1], pass_code[2], pass_code[3], pass_code[4]);

    return CTRL_AUTH_PASSWORD_LENGTH;
}

int ft_lcctrl_get_pass_code_by_serial( uint8_t serial , unsigned char* pass_code , int pass_len )
{
    if( pass_code == NULL || pass_len < CTRL_AUTH_PASSWORD_LENGTH || serial < CTRL_UNLOCK_VEHI || serial >= CTRL_MAX )
    {
        log_e( LOG_LCCTRL , "Input Parameter Invalid ,pass_code ->%d  pass_len -> %d , serial --> %d " , (pass_code == NULL)?0:1 ,pass_len,serial );
        return  0;
    }
    memcpy(pass_code , ctrl_cmd_type[serial].pass_code , CTRL_AUTH_PASSWORD_LENGTH );
    return CTRL_AUTH_PASSWORD_LENGTH;
}

const FT_CTRL_ACCOUNT_ST* lcctrl_get_cmd_type()
{
    return (const FT_CTRL_ACCOUNT_ST*)ctrl_cmd_type;
}


/****************************************************************
function:     lcctrl_decode_tsp_cmd
description:  more decode tsp command
input:        ctrl_msg(control message)
output:       none
return:       FT_CTRL_CMD_LIST(specific instruction)
****************************************************************/
int lcctrl_decode_tsp_cmd(lcctrl_msg_t* ctrl_msg)
{
    log_o( LOG_LCCTRL , "ctrl id : 0x%02x  ,  flowid : 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x  ,  ctrl para : 0x%02x  ctrl opt : 0x%02x"\
        ,ctrl_msg->tsp_cmd.ctrlid,ctrl_msg->tsp_cmd.flowid[0],ctrl_msg->tsp_cmd.flowid[1],ctrl_msg->tsp_cmd.flowid[2],ctrl_msg->tsp_cmd.flowid[3]\
        ,ctrl_msg->tsp_cmd.flowid[4],ctrl_msg->tsp_cmd.flowid[5],ctrl_msg->tsp_cmd.other_para.ctrlpara,ctrl_msg->tsp_cmd.other_para.ctrlopt);
    
	switch(ctrl_msg->tsp_cmd.ctrlid)
	{
        case FT_CTRL_UNLOCK_DOOR:
            return CTRL_UNLOCK_VEHI;
        case FT_CTRL_LOCK_DOOR:
            return CTRL_LOCK_VEHI;
        case FT_CTRL_OPEN_ALARM:
            return CTRL_DANGER_OPEN;
        case FT_CTRL_CLOSE_ALARM:
            return CTRL_DANGER_CLOSE;
        case FT_CTRL_SEEK_VEHILE:
            return CTRL_SEEK_VEHI;
        case FT_CTRL_OPEN_COLD_MACHINE:
            return CTRL_OPEN_COLD_MACHINE;
        case FT_CTRL_CLOSE_COLD_MACHINE:
            return CTRL_CLOSE_COLD_MACHINE;
        case FT_CTRL_MANUAL_DEFROST:
            return CTRL_MANUAL_DEFROST;
        case FT_CTRL_TEMPERATURE_SET:
            return CTRL_TEMPERATURE_SET;

		/***Impossible to RUN here. TSP filter remote control******/
		default:
			log_e(LOG_LCCTRL, "receive ctrl cmd and not meet the agreetment 0x%02x",ctrl_msg->tsp_cmd.ctrlid);
			return CTRL_NULL;
	}
}



int lcctrl_remote_op_before_event_action(ctrl_sm_t *sm, lcctrl_msg_t *msg, unsigned int* result, int* current_type)
{
    if( *result == FT_CTRL_RESULT_CMD_NOMARL )
    {
        int veh_st = lcctrl_vehicle_check();
        
        if ( veh_st == 0 )//other
        {
            sm->state = STATUS_ID_WAKE;
        }
        else if( veh_st == 1)//M4
        {
            sm->state = STATUS_SEND_REMOTE_NM;
        }
        else
        {
            sm->state = STATUS_WAIT_TIMOUT;
            log_e(LOG_LCCTRL , "vehicle is invalid cmd error");
            return -1;
        }

        lcctrl_freq_cmd_set(0xFF);
        lcctrl_set_sleep_allow_inter(sm->typ, 0);   //remote control not allow sleep

        set_ctrl_state(CTRL_PROCESS_USE);           //exist command is execute

        lcctrl_remote_wake_set_by_type(sm->typ);

        //if(sm->typ <= CTRL_WINDOWN_100)
        //{
        //lcctrl_on_set_by_type(sm->typ);
        //}
        log_i(LOG_LCCTRL, "%s", ctrl_cmd_name[sm->typ]);
        log_i(LOG_LCCTRL, "sm->state = %d", sm->state);

        return 0;
    }
    else
    {
        log_e(LOG_LCCTRL, "%s", ctrl_remote_error[*result]);

        tsp_ctrl_msg ask_tsp_msg;
        memset(&ask_tsp_msg , 0 , sizeof(tsp_ctrl_msg));
        
        ask_tsp_msg.ctrlid = msg->tsp_cmd.ctrlid;
        memcpy( ask_tsp_msg.flowid , msg->tsp_cmd.flowid , FT_CTRL_FLOWID_LENGTH );
        
        ask_tsp_msg.result.plat_auth_st = FT_CTRL_AUTH_KEY_COORRECT;
        ask_tsp_msg.result.ctrl_cmd_result = *result;
        
        log_e(LOG_LCCTRL, "ctrl cmd format error!");
        lcctrl_ack_foton(&ask_tsp_msg);

        return 1;
    }
}

void lcctrl_remote_op_local_event_action(ctrl_sm_t *sm, unsigned int* result)
{
    if(sm->state >= STATUS_ON_CMD && sm->state < STATUS_LOCAL_EVENT)
    {
        *result = Inst_ft_check_remote_operating_local_ctrl_event();

        if ( *result != FT_CTRL_RESULT_CMD_NOMARL)
        {
            sm->state = STATUS_LOCAL_EVENT;//*result;

            log_i(LOG_LCCTRL, "sm->state = %d", sm->state);

            log_e(LOG_LCCTRL, "remote local event happened; quit remote process!");

            log_e(LOG_LCCTRL, "%s", ctrl_remote_error[*result]);
        }
    }
}
extern uint8_t check_remote_cold_event_after_on_before_process(void);
//在特定状态下执行远程本地事件操作，并根据结果更新状态机的状态
void lcctrl_remote_cold_local_event_action(ctrl_sm_t *sm, unsigned int* result)
{
    //首先检查状态机sm的状态是否在STATUS_ON_CMD和STATUS_LOCAL_EVENT之间
    if(sm->state >= STATUS_ON_CMD && sm->state < STATUS_LOCAL_EVNET_AFTER_ON) //STATUS_LOCAL_EVENT
    {
        *result = check_remote_cold_event_after_on_before_process();

        //if ( *result != FT_CTRL_RESULT_CMD_NOMARL)
        if ( *result != FT_CTRL_ERROR_NONE)
        {
            sm->state = STATUS_LOCAL_EVNET_AFTER_ON;// STATUS_LOCAL_EVENT;
            log_i(LOG_LCCTRL, "errorcode:%02x, sm->state = %d", *result, sm->state);
            log_e(LOG_LCCTRL, "remote local event happened; quit remote process!");
        }
    }
}

/****************************************************************
function:     lcctrl_get_remote_wake_mcu_flag
description:  lcctrl whether need mcu wake 
input:        void buff
output:       remote_wake_need
return:       none
****************************************************************/
void lcctrl_get_remote_wake_mcu_flag(unsigned char* buf)
{
	pthread_mutex_lock(&lcctrl_remote_mcu_mutex);
	if(ctrl_state.remote_wake_need)
	{
		*buf = 1;
	}else
	{
		*buf = 0;
	}
	pthread_mutex_unlock(&lcctrl_remote_mcu_mutex);
}

/****************************************************************
function:     lcctrl_remote_get_wake
description:  more decode tsp command
input:        ctrl_msg(control message)
output:       none
return:       FT_CTRL_CMD_LIST(specific instruction)
****************************************************************/
uint64_t lcctrl_remote_get_wake()
{
    return ctrl_state.remote_wake_need;
}

void lcctrl_remote_wake_set_by_type(FT_CTRL_CMD_LIST type)
{
    uint64_t i = 1;
	if((ctrl_state.remote_wake_need & (i << type)) == 0)
	{
		pthread_mutex_lock(&lcctrl_remote_mcu_mutex);
		ctrl_state.remote_wake_need |= (i << type);
		pthread_mutex_unlock(&lcctrl_remote_mcu_mutex);
	}
}

void lcctrl_remote_wake_release_by_type(FT_CTRL_CMD_LIST type)
{
    uint64_t i = 1;
	if(ctrl_state.remote_wake_need & (i << type))
	{
		pthread_mutex_lock(&lcctrl_remote_mcu_mutex);
		ctrl_state.remote_wake_need &= ~(i << type);
		pthread_mutex_unlock(&lcctrl_remote_mcu_mutex);
	}
}

void lcctrl_on_set_by_type(FT_CTRL_CMD_LIST type)
{
    uint64_t i = 1;
    ctrl_state.on_need |= (i << type);
}

void lcctrl_on_release_by_type(FT_CTRL_CMD_LIST type)
{
    uint64_t i = 1;
	ctrl_state.on_need &= ~(i << type);
}

void set_ctrl_state(unsigned int enable)
{
	pthread_mutex_lock(&lcctrl_process_status);
	ctrl_state.ctrl_process = enable;
	pthread_mutex_unlock(&lcctrl_process_status);
}

unsigned int get_ctrl_state(void)
{
	unsigned int state;
	pthread_mutex_lock(&lcctrl_process_status);
	state =  ctrl_state.ctrl_process;
	pthread_mutex_unlock(&lcctrl_process_status);
	return state;
}

int lcctrl_sm_reset(FT_CTRL_CMD_LIST typ)
{
    ctrl_state.ctrl_sm[typ].state = 0;
    ctrl_state.ctrl_sm[typ].start_time = 0;
	lcctrl_remote_wake_release_by_type(typ);
	lcctrl_on_release_by_type(typ);
	lcctrl_set_sleep_allow_inter(typ, 1);
    return 0;
}

void lcctrl_state_init(void)
{
	int i = 0;

	pthread_mutex_init(&lcctrl_remote_mcu_mutex, NULL);
	pthread_mutex_init(&lcctrl_process_status, NULL);

	ctrl_state.on_need = 0;
	ctrl_state.remote_wake_need = 0;

	for(i = 0; i < CTRL_VIN_CHANGE_VERTIFY_ID; i++)
	{
		ctrl_state.ctrl_sm[i].state = 0;
		ctrl_state.ctrl_sm[i].start_time = 0;
		ctrl_state.ctrl_sm[i].hold_time = 0;
	}
}

int lcctrl_sm_init(INIT_PHASE phase)
{
    int ret = 0;

    switch (phase)
    {
        case INIT_PHASE_INSIDE:
			lcctrl_state_init();
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
            break;
    }

    return ret;
}

void lcctrl_state_check(int* sig, lcctrl_msg_t *msg, int* typ)
{
    tsp_ctrl_msg ask_tsp_msg;

    *typ = CTRL_NULL;

    if(*sig == LCCTRL_SIG_CTRCMD)
    {
        *typ = lcctrl_decode_tsp_cmd(msg);

        if(*typ == CTRL_NULL)
        {
            *sig = LCCTRL_SIG_TIMEOUT;

            ask_tsp_msg.ctrlid = msg->tsp_cmd.ctrlid;
            memcpy( ask_tsp_msg.flowid , msg->tsp_cmd.flowid , FT_CTRL_FLOWID_LENGTH );

            ask_tsp_msg.result.plat_auth_st = FT_CTRL_AUTH_KEY_COORRECT;
            ask_tsp_msg.result.ctrl_cmd_result = FT_CTRL_RESULT_INVALID;

            log_e(LOG_LCCTRL, "ctrl cmd format error!");
            lcctrl_ack_foton(&ask_tsp_msg);
        }
    }
}

void lcctrl_remote_on_off(void)
{
	if(ctrl_state.on_need == 0)
	{
		if(ctrl_hardline_on_check() == CHECK_OK)
		{
			ctrl_bcm_on_boradcast(BCM_RSQ_OFF);

		}else
		{

			ctrl_bcm_on_boradcast(BCM_RSQ_NO_RSQ);
		}
		log_e(LOG_LCCTRL, "ctrl bcm off");
	}
}

void lcctrl_remote_nm_wake_off(void)
{
	if(ctrl_state.remote_wake_need == 0)
	{
        //ctrl_bcm_on_boradcast(BCM_RSQ_NO_RSQ);
        ctrl_nm_mcu(0);
		log_e(LOG_LCCTRL, "remote awake off");
	}
}

int ctrl_nm_mcu(int enable)
{
    dev_sync_timeout();

    #if 0
	unsigned char msg[2];
	msg[0] = LCCTRL_MCU_NM_INDEX;
	msg[1] = enable;
	scom_tl_send_frame(SCOM_TL_CMD_CUSTOM_CAN_SEND, 0, 0, msg, sizeof(msg));
    #endif

	return 0;
}

int ctrl_bcm_on_boradcast(int enable)//֪ͨbcm��ON,P204��0x478������һ����ON
{
    unsigned char msg[3];

    msg[0] = LCCTRL_MCU_ON_STATUS_INDEX;
    msg[1] = ON_RSQ_BYTE_POSTION;
    msg[2] = enable;

    log_buf_dump(LOG_LCCTRL, "<<<<<<<<<<<<<lcctrl send<<<<<<<<<<<<<", msg, sizeof(msg));

    if(scom_tl_send_frame(SCOM_TL_CMD_CUSTOM_CAN_SEND, 0, 0, msg, sizeof(msg)))
    {
        log_e(LOG_LCCTRL, "Fail to send remte on to MCU");
        return 1;
    }
    return 0;
}

//远控打冷命令发送到mcu
int ctrl_bcm_cold_machine(tsp_ctrl_msg* ctrl_ptr)
{
	unsigned char msg[23];

	//记录当前空调控制参数的日志，包括操作选项、除霜状态和温度设置
	log_i(LOG_LCCTRL, "ctrlid:0x%x, holdtime:%d, temp:%d",  ctrl_ptr->ctrlid, ctrl_ptr->other_para.holdtime, ctrl_ptr->other_para.temp);

    switch(ctrl_ptr->ctrlid)
    {
        case FT_CTRL_OPEN_COLD_MACHINE: //启动冷机
            msg[0] = LCCTRL_MCU_COLD_CMD_INDEX;
            msg[1] = 1;
            memcpy(msg+2, &(ctrl_ptr->other_para.holdtime), 2);//持续时间 2位
            msg[4] = ctrl_ptr->other_para.temp + 40;//温度
            break;

        case FT_CTRL_CLOSE_COLD_MACHINE: //关闭冷机
            msg[0] = LCCTRL_MCU_COLD_CMD_INDEX;
            msg[1] = 0;
            msg[2] = 0;
            break;

        case FT_CTRL_MANUAL_DEFROST: //除霜
            msg[0] = LCCTRL_MCU_MANUAL_DEFROST_CMD_INDEX;
            msg[1] = ctrl_ptr->other_para.defrost; // 1：开，2：关
            msg[2] = 0;
            break;
            
        case FT_CTRL_TEMPERATURE_SET: //调温
            msg[0] = LCCTRL_MCU_TEMPERATURE_SET_CMD_INDEX;
            msg[1] = ctrl_ptr->other_para.temp + 40;
            msg[2] = 0;
            break;
        default:
            break;
    }


	log_buf_dump(LOG_LCCTRL, "<<<<<<<<<<<<<lcctrl send<<<<<<<<<<<<<", msg, sizeof(msg));

	if(scom_tl_send_frame(SCOM_TL_CMD_CUSTOM_CAN_SEND, 0, 0, msg, sizeof(msg)))
	{
		log_e(LOG_LCCTRL, "Fail to send airconditional ctrl to MCU");
		return 1;
	}

	return 0;	
}

int ctrl_bcm_cold_remotectrl(uint8_t lcctrl_code_type)
{
	unsigned char msg[23];

    switch(lcctrl_code_type)
    {
        case FT_CTRL_ENGINE_IGON:   //IG_ON
            msg[0] = LCCTRL_MCU_ROMTECTRL;
            msg[1] = 1;
            msg[2] = 0;
            break;

        case FT_CTRL_ENGINE_IGOFF: //IG_OFF
            msg[0] = LCCTRL_MCU_ROMTECTRL;
            msg[1] = 0;
            msg[2] = 0;
            break;

        default:
            break;
    }

	log_buf_dump(LOG_LCCTRL, "<<<<<<<<<<<<<lcctrl send<<<<<<<<<<<<<", msg, sizeof(msg));
	if(scom_tl_send_frame(SCOM_TL_CMD_CUSTOM_CAN_SEND, 0, 0, msg, sizeof(msg)))
	{
		log_e(LOG_LCCTRL, "Fail to send airconditional ctrl to MCU");
		return 1;
	}

	return 0;	
}

//通过lcctrl_send_brd_info_to_mcu接口发送秘钥数据CAN报文到mcu[msgid=0X18FFE74A] 
int ctrl_bcm_encrypt_send1(ctrl_can_typ type, unsigned char* buf, int codetype,int* stype)
{
    ctrl_can_msg_info_t caninfo = {0};
    unsigned char id_key[16] = {0};

    lcctrl_get_contact_key(id_key , 16);

    int vehicle_type = lcctrl_vehicle_check();

    caninfo.typ = type;
    caninfo.id = vehicle_type?(LCCTRL_ENCRYPT_CANID_B):(LCCTRL_ENCRYPT_CANID_A);
    caninfo.period = 50;//10ms改为50ms
    caninfo.port = 1;
    caninfo.times_event = 3;
    caninfo.len = 16;

    memset((unsigned char*)caninfo.data, 0, sizeof(caninfo.data));
    
    ft_lcctrl_get_pass_code_by_serial(*stype , caninfo.data,5);//0~4
    lcctrl_get_contact_local_id( &caninfo.data[5] , 6 );//����id

    memcpy(&caninfo.data[11], &buf[1], 3);

    caninfo.data[14] = 0xff;
    caninfo.data[15] = 0xff;

    log_buf_dump(LOG_LCCTRL, "<<<<<<<<<<<<<lcctrl before encrypt<<<<<<<<<<<<<", caninfo.data, 16);

    AEScrypt(caninfo.data, 16, id_key); 

    log_buf_dump(LOG_LCCTRL, "<<<<<<<<<<<<<key<<<<<<<<<<<<<",id_key, 16);

    log_buf_dump(LOG_LCCTRL, "<<<<<<<<<<<<<lcctrl send: after encrpt<<<<<<<<<<<<<", caninfo.data, 16);

    if(*stype == -1)
    {
        log_e(LOG_LCCTRL, "sstye -1 !");
        return 2;
    }

    if (lcctrl_send_brd_info_to_mcu(&caninfo))
    {
        log_e(LOG_LCCTRL, "Fail to send encrypt msg to MCU");
        return 1;
    }

    return 0;
}

int crtl_id_send (    ctrl_can_typ type,int cantype, int* stype )
{
    ctrl_can_msg_info_t caninfo = {0};

    int vehicle_type = lcctrl_vehicle_check();
    if( vehicle_type < 0)
    {
        log_e( LOG_LCCTRL , "vehicle type unknown , vehicle_type : %d",vehicle_type);
        return -1;
    }
    
    caninfo.id = vehicle_type?(LCCTRL_RSQ_BCM_CANID_B):(LCCTRL_RSQ_BCM_CANID_A);
    caninfo.period = 200;
    caninfo.port = 1;
    caninfo.len = 8;
    caninfo.typ = type;

    switch( cantype )
    {
        case LCCTRL_WAKE:
            caninfo.times_event = 3;
            break;
        case LCCTRL_CMD:
            caninfo.data[0] = ctrl_cmd_type[*stype].head_code;
            caninfo.times_event = vehicle_type?3:1;
            break;
    }
    
    caninfo.data[1] = 0x01;//wake
    
    log_i( LOG_LCCTRL , "stype : %d  head code : 0x%02x  times : %d" , *stype , ctrl_cmd_type[*stype].head_code , caninfo.times_event);
    
	if (lcctrl_send_brd_info_to_mcu(&caninfo))
    {
        log_e(LOG_LCCTRL, "Fail to send msg to MCU");
		return 1;
    }
	return 0;

}

/*
int crtl_id_send(ctrl_can_typ type, unsigned int canid, int* stype)
{

	ctrl_can_msg_info_t caninfo = {0};

	caninfo.typ = type;
	caninfo.id = canid;
	caninfo.period = 100;
	caninfo.port = 1;
	caninfo.times_event = 4;
	caninfo.len = 8;

	memset((unsigned char*)caninfo.data, 0, sizeof(caninfo.data));
	caninfo.data[0] = cmd_byte[*stype][1];

	log_buf_dump(LOG_LCCTRL, "<<<<<<<<<<<<<lcctrl send<<<<<<<<<<<<<", (unsigned char*)&caninfo, sizeof(caninfo));

	if (lcctrl_send_brd_info_to_mcu(&caninfo))
    {
        log_e(LOG_LCCTRL, "Fail to send msg to MCU");
		return 1;
    }
	return 0;

	return 0;

}
*/

//����Ӧģ�鱨���Ƿ�ʱ
int Inst_ctrl_nm_check()
{
    double val;
    if(lcctrl_get_dbc_sig_val(LCCTRL_DBC_BCM_NM_ID, &val, NM_CHECK_TIMOUT) == 0)//�жϵ�һ��Ӧ�ñ���
    {
        return CHECK_OK;
    }
    ctrl_nm_mcu(1);
    return CHECK_NG_TIMEOUT;

}

int ctrl_nm_check(void)/*  ����һ������ID��ͨ��IDȷ�϶�Ӧ��ģ���Ƿ���*/
{
    double val;

    if(lcctrl_get_dbc_sig_val(LCCTRL_DBC_BCM_NM_ID, &val, NM_CHECK_TIMOUT) == 0)//�жϵ�һ��Ӧ�ñ���
    {
        return CHECK_OK;
    }

    ctrl_nm_mcu(1);

	return CHECK_NG_TIMEOUT;
}

int ctrl_hardline_on_check(void)
{
	if(dev_get_KL15_signal())
	{
		return CHECK_OK;
	}

	return CHECK_NG_NOT_TIMEOUT;
}

int ctrl_cmd_resp_check(double* val, unsigned int timeout)
{
    return Inst_ft_check_lcctrl_resp_hande_result( val , timeout );
}


int ctrl_result_check(ctrl_sm_t *sm)
{
    unsigned int timeout_wait = (unsigned int)ctrl_cmd_type[sm->typ].timeout * 1000;

    //log_o(LOG_LCCTRL, "timeout_wait %d result:%d",timeout_wait,ctrl_cmd_type[sm->typ].ctrl_rst);
    
    //CTRL_DANGER_CLOSE check after 1 second
    if( ( sm->typ == CTRL_DANGER_CLOSE ) && ( (tm_get_time() - sm->start_time) < 1000 ) )
    {
        return CHECK_NG_NOT_TIMEOUT;
    }

    int check_ret = Inst_lcctrl_check_status_after_cmd(&(sm->typ), &(ctrl_cmd_type[sm->typ].ctrl_rst));

    if( check_ret == CHECK_OK && sm->typ != CTRL_DANGER_CLOSE )
    {
        return CHECK_OK;
    }
    else if( sm->typ == CTRL_DANGER_CLOSE)
    {
        if( check_ret == CHECK_FAIL )
        {
            return CHECK_FAIL;
        }
    }

    if( tm_get_time() - sm->start_time >= timeout_wait )
    {
        if(sm->typ == CTRL_DANGER_CLOSE && check_ret != CHECK_NG_CAN_TIMEOUT )
        {
            return CHECK_OK;
        }
        return CHECK_NG_TIMEOUT;
    }

    return CHECK_NG_NOT_TIMEOUT;
}


int lcctrl_sm_ex(int* sig, lcctrl_msg_t *msg, int* type)
{
	int i = 0;

//	#if LCCTRL_ENABLE_PROCESS

	lcctrl_state_check(sig, msg, type);

    for (i = 0; i < CTRL_NULL; i++)
    {
        if (ctrl_state.ctrl_sm[i].fun)
        {
            ctrl_state.ctrl_sm[i].fun((ctrl_sm_t *)&ctrl_state.ctrl_sm[i], sig, msg, type);
        }
    }

//	#endif
/*
	for(i = CTRL_VIN_CHANGE_VERTIFY_ID; i < CTRL_NULL; i++)
	{
		if (ctrl_state.ctrl_sm[i].fun)
        {
            ctrl_state.ctrl_sm[i].fun((ctrl_sm_t *)&ctrl_state.ctrl_sm[i], sig, msg, type);
        }
	}
*/
    return 0;
}
int lcctrl_cfg_param_cold_init(void)
{
    int i = 0;
    lcc_cfg_param_t param;
    memset(&param, 0, sizeof(lcc_cfg_param_t));
    unsigned int len = sizeof(lcc_cfg_param_t);
    if(0 == cfg_get_para(CFG_ITEM_REMOTE_COLD, &param, &len))
    {
        if (param.is_valid)
        {
            for (i = 0; i < CTRL_VIN_CHANGE_VERTIFY_ID; i++)
            {
                if(i == param.type)
                {
                    uint64_t cur_time = 0;
                    uint64_t hold_time = 0;
                    uint64_t tmp = 0;
                    tm_get_second(&cur_time);
                    tmp = param.end_time - cur_time;
                    if(STATUS_CMD_CONTINUE != param.sm_state)
                    {
                        log_o(LOG_LCCTRL, "set lcctrl param on off");
                        ctrl_state.ctrl_sm[i].state = STATUS_ON_OFF;
                    }
                    else
                    {
                        log_o(LOG_LCCTRL, "set lcctrl param continue");
                        ctrl_state.ctrl_sm[i].state = param.sm_state;
                    }
                    if(tmp > 0 && tmp <= 3*60*60)
                    {
                        hold_time = tmp;
                    }
                    else{
                        hold_time = 0;
                    }
                    ctrl_state.ctrl_sm[i].start_time = 0;
                    ctrl_state.ctrl_sm[i].hold_time = hold_time*1000;
                    log_o(LOG_LCCTRL, "set lcctrl param");
                    log_o(LOG_LCCTRL, "hold time(%lld)", ctrl_state.ctrl_sm[i].hold_time);
                    lcctrl_remote_wake_set_by_type(i);
                    lcctrl_on_set_by_type(i);
                    break;
                }
            }
        }
        else
        {
            log_e(LOG_LCCTRL, "set lcctrl param is invalid");
        }
    }
    else
    {
        log_o(LOG_LCCTRL, "get lcctrl param fail");
    }
    return 0;
}
