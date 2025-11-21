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
#include "xpc.h"
#include "lcctrl_air.h"
#include "lcctrl_charging.h"
#include "lcctrl_v2g.h"
#include "lcctrl_req.h"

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
        {(int)CTRL_SEEK_VEHI_HORN, 	0xff, lcctrl_lock_seek, 0, 0, 0, 0, NULL}, //喇叭寻车
        {(int)CTRL_SEEK_VEHI_LIGHT, 0xff, lcctrl_lock_seek, 0, 0, 0, 0, NULL}, //灯光寻车
        {(int)CTRL_SEEK_VEHI_LIGHTCHK, 0xff, lcctrl_lock_seek, 0, 0, 0, 0, NULL}, //灯光巡检
        {(int)CTRL_WINDOWN, 	0xff, lcctrl_lock_seek, 0, 0, 0, 0, NULL}, 
        {(int)CTRL_WINDOWN_10, 	0xff, lcctrl_lock_seek, 0, 0, 0, 0, NULL}, 
        {(int)CTRL_WINDOWN_50, 	0xff, lcctrl_lock_seek, 0, 0, 0, 0, NULL}, 
        {(int)CTRL_WINDOWN_100, 0xff, lcctrl_lock_seek, 0, 0, 0, 0, NULL}, 
        {(int)CTRL_OPEN_AIR_CONDITIIONER, 0xff, lcctrl_air_on, 0, 0, 0, 0, NULL},  //开启空调
        {(int)CTRL_CLOSE_AIR_CONDITIONER, 0xff, lcctrl_air_off, 0, 0, 0, 0, NULL},  //关闭空调
        {(int)CTRL_OPEN_SEAT_HEATING, 	0xff, lcctrl_air_on, 0, 0, 0, 0, NULL},    //座椅加热
        {(int)CTRL_CLOSE_SEAT_HEATING, 	0xff, lcctrl_air_off, 0, 0, 0, 0, NULL}, 
        {(int)CTRL_OPEN_STEERING_WHEEL_HEATING, 0xff, lcctrl_air_on, 0, 0, 0, 0, NULL},//方向盘加热
        {(int)CTRL_CLOSE_STEERING_WHEEL_HEATING, 0xff, lcctrl_air_off, 0, 0, 0, 0, NULL}, 
        {(int)CTRL_OPEN_MIRROR_HEATING, 	0xff, lcctrl_air_on, 0, 0, 0, 0, NULL},  //后视镜加热
        {(int)CTRL_CLOSE_MIRROR_HEATING, 	0xff, lcctrl_air_off, 0, 0, 0, 0, NULL},
        {(int)CTRL_OPEN_SCHEDULED_CHARGING, 0xff, lcctrl_charging, 0, 0, 0, 0, NULL}, //预约充电
        {(int)CTRL_CLOSE_SCHEDULED_CHARGING, 0xff, lcctrl_charging, 0, 0, 0, 0, NULL},
        {(int)CTRL_OPEN_INSTANT_CHARGING, 0xff, lcctrl_charging, 0, 0, 0, 0, NULL}, //立即充电
        {(int)CTRL_CLOSE_INSTANT_CHARGING, 0xff, lcctrl_charging, 0, 0, 0, 0, NULL}, 
        {(int)CTRL_OPEN_CHARGE_KEEPWARM, 0xff, lcctrl_charging, 0, 0, 0, 0, NULL},  //充电保温
        {(int)CTRL_CLOSE_CHARGE_KEEPWARM, 0xff, lcctrl_charging, 0, 0, 0, 0, NULL},
        {(int)CTRL_OPEN_COLD_MACHINE  ,0xff,   lcctrl_cold_on,            0,  0,  0,  0,  NULL},//新增启动冷机
        {(int)CTRL_CLOSE_COLD_MACHINE ,0xff,   lcctrl_cold_off,           0,  0,  0,  0,  NULL},//新增关闭冷机
        {(int)CTRL_MANUAL_DEFROST  ,   0xff,   lcctrl_cold_on,0,  0,  0,  0,  NULL},//除霜
        {(int)CTRL_TEMPERATURE_SET ,   0xff,   lcctrl_cold_on,0,  0,  0,  0,  NULL},//调温+启动冷机
    //    {(int)CTRL_OPEN_BATTERY_HEART,    0xff,   lcctrlnew_lock_seek,               0,  0,  0,  0,  NULL},
        {(int)CTRL_OPEN_V2G, 0xff, lcctrl_v2g, 0, 0, 0, 0, NULL},  //V2G
        {(int)CTRL_CLOSE_V2G, 0xff, lcctrl_v2g, 0, 0, 0, 0, NULL},
        {(int)CTRL_OPEN_SCHEDULED_V2G, 0xff, lcctrl_v2g, 0, 0, 0, 0, NULL}, //预约用车开启
        {(int)CTRL_CLOSE_SCHEDULEDE_V2G, 0xff, lcctrl_v2g, 0, 0, 0, 0, NULL},
        {(int)CTRL_CLOSE_DISCHARGE, 0xff, lcctrl_v2g, 0, 0, 0, 0, NULL}, //关闭对外放电
    },
};

FT_CTRL_ACCOUNT_ST ctrl_cmd_type[ CTRL_MAX ] = {
    /* ctrl_result  ,  cmd id             ,       cmd password                timeout */
    {CTRL_UNLOCK_VEHI,   0  , 0x61 , { 0x02 , 0x00 , 0x00 , 0x00 , 0x00 } , 5 },     //CTRL_UNLOCK_VEHI
    {CTRL_LOCK_VEHI,    1  , 0x62 , { 0x01 , 0x00 , 0x00 , 0x00 , 0x00 } , 5 },     //CTRL_LOCK_VEHI
    {CTRL_SEEK_VEHI_HORN,    1  , 0xA1 , { 0xA1 , 0x00 , 0x00 , 0x00 , 0x00 } , 5 },     //CTRL_SEEK_VEHI_HORN
    {CTRL_SEEK_VEHI_LIGHT,    1  , 0xA2 , { 0xA2 , 0x00 , 0x00 , 0x00 , 0x00 } , 5 },     //CTRL_SEEK_VEHI_LIGHT
    {CTRL_SEEK_VEHI_LIGHTCHK,   1  , 0xA0 , { 0xA0 , 0x00 , 0x00 , 0x00 , 0x00 } , 5 },     //CTRL_SEEK_VEHI_LIGHTCHK
	{CTRL_WINDOWN,   5,      0x65 ,   {0x04, 0x00, 0x00, 0x00, 0x00}, 10}, //全关
	{CTRL_WINDOWN_10,   10,   	0x70 ,   {0x09, 0x00, 0x00, 0x00, 0x00}, 10},
	{CTRL_WINDOWN_50,   50, 	0x68 ,   {0x06, 0x00, 0x00, 0x00, 0x00}, 10},
	{CTRL_WINDOWN_100,   95, 	0x66 ,   {0x08, 0x00, 0x00, 0x00, 0x00}, 10}, //全开

    {CTRL_OPEN_AIR_CONDITIIONER, 1, 0x35, {0x00, 0x00, 0x01, 0x00, 0x00}, 10}, //远程空调
    {CTRL_CLOSE_AIR_CONDITIONER, 1, 0x36, {0x00, 0x00, 0x02, 0x00, 0x00}, 10}, 
    {CTRL_OPEN_SEAT_HEATING, 1, 0xF6, {0xF6, 0x00, 0x00, 0x00, 0x00}, 10}, //座椅加热 
    {CTRL_CLOSE_SEAT_HEATING,1, 0xF7, {0xF7, 0x00, 0x00, 0x00, 0x00}, 10},
    {CTRL_OPEN_STEERING_WHEEL_HEATING,1, 0xF8, {0xF8, 0x00, 0x00, 0x00, 0x00}, 10}, //方向盘加热
    {CTRL_CLOSE_STEERING_WHEEL_HEATING, 0, 0xF9, {0xF9, 0x00, 0x00, 0x00, 0x00}, 10},
    {CTRL_OPEN_MIRROR_HEATING,1, 0xA3, {0xA3, 0x00, 0x00, 0x00, 0x00}, 10}, //后视镜加热
    {CTRL_CLOSE_MIRROR_HEATING, 0, 0xA4, {0xA4, 0x00, 0x00, 0x00, 0x00}, 10},
    {CTRL_OPEN_SCHEDULED_CHARGING,1, 0xFA, {0xFA, 0x00, 0x00, 0x00, 0x00}, 10}, //预约充电
    {CTRL_CLOSE_SCHEDULED_CHARGING,0, 0xFB, {0xFB, 0x00, 0x00, 0x00, 0x00}, 10},
    {CTRL_OPEN_INSTANT_CHARGING, 1, 0xFC, {0xFC, 0x00, 0x00, 0x00, 0x00}, 60}, //立即充电 开启和关闭判断不通的信号，但是值都是0x1
    {CTRL_CLOSE_INSTANT_CHARGING, 1, 0xFD, {0xFD, 0x00, 0x00, 0x00, 0x00}, 30},
    {CTRL_OPEN_CHARGE_KEEPWARM, 1, 0xF4, {0xF4, 0x00, 0x00, 0x00, 0x00}, 10}, //充电保温 0x14250027
    {CTRL_CLOSE_CHARGE_KEEPWARM, 0, 0xF5, {0xF5, 0x00, 0x00, 0x00, 0x00}, 10},
    {CTRL_OPEN_COLD_MACHINE, 2, 0x92, {0x00, 0x00, 0x01, 0x00, 0x00}, 30}, //冷机 0x18FFCF63  0x2开 0x1关
    {CTRL_CLOSE_COLD_MACHINE,1, 0x93, {0x00, 0x00, 0x02, 0x00, 0x00}, 10},
    {CTRL_MANUAL_DEFROST, 2, 0x94, {0x00, 0x00, 0x00, 0x00, 0x00}, 10},  //除霜 0x2开 0x1关
    {CTRL_TEMPERATURE_SET,1, 0x95, {0x00, 0x00, 0x00, 0x00, 0x00}, 30},  //流程图没有判断条件
    {CTRL_OPEN_V2G, 1, 0xA5, {0xA5, 0x00, 0x00, 0x00, 0x00}, 5},       //V2G
    {CTRL_CLOSE_V2G, 0, 0xA6, {0xA6, 0x00, 0x00, 0x00, 0x00}, 5},
    {CTRL_OPEN_SCHEDULED_V2G, 1, 0xA7, {0xA7, 0x00, 0x00, 0x00, 0x00}, 5},  //预约用车开启 0x0：V2G预约出行功能关闭 0x1：V2G预约出行功能开启
    {CTRL_CLOSE_SCHEDULEDE_V2G,0, 0xA8, {0xA8, 0x00, 0x00, 0x00, 0x00},5},
    {CTRL_CLOSE_DISCHARGE, 1,0xEF, {0xEF, 0x00, 0x00, 0x00, 0x00},5}, //关闭对外放电  总线值： 0x1：放电已停止 0x2：已接收放电停止请求
};

//control command name
unsigned char ctrl_cmd_name[CTRL_NULL][50] = 
{
    {"** unlock **"},  //解锁
    {"** lock **"}, 
    {"** seek vehi horn **"}, //寻车
    {"** seek vehi light **"},
    {"** seek vehi lightchk **"},
    {"** windown **"},  //车窗
    {"** windown 10 **"},
    {"** windown 50 **"},
    {"** windown 100 **"},
    {"** open air **"}, //空调
    {"** colse air **"},
    {"** open seat heating **"}, //座椅
    {"** close seat heating **"},
    {"** open steeging wheel heating **"}, //方向盘
    {"** close steeging whell heating **"},
    {"** open scheduled charging **"}, //预约充电
    {"** close scheduled charging **"},
    {"** open instant charging **"}, //立即充电
    {"** close instant charging **"},
    {"** charg keep warm **"},
    {"** charg keep warm **"},
    {"** mirror heaing **"},
    {"** mirror heaing **"},
    {"** cold machine **"},
    {"** ucold machinenlock **"},
    {"** manual defrost **"},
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

/****************************************************************
function:     lcctrl_decode_tsp_cmd
description:  more decode tsp command
input:        ctrl_msg(control message)
output:       none
return:       FT_CTRL_CMD_LIST(specific instruction)
****************************************************************/
int lcctrl_decode_tsp_cmd(lcctrl_msg_t* ctrl_msg)
{
    INFOR( "ctrl id : 0x%02x  ,  flowid : 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x  ,  ctrl para : 0x%02x  ctrl opt : 0x%02x airmod(%d), temp(%d) gear(%d)"\
        ,ctrl_msg->tsp_cmd.ctrlid,ctrl_msg->tsp_cmd.flowid[0],ctrl_msg->tsp_cmd.flowid[1],ctrl_msg->tsp_cmd.flowid[2],ctrl_msg->tsp_cmd.flowid[3]\
        ,ctrl_msg->tsp_cmd.flowid[4],ctrl_msg->tsp_cmd.flowid[5],ctrl_msg->tsp_cmd.other_para.ctrlpara,ctrl_msg->tsp_cmd.other_para.ctrlopt,
        ctrl_msg->tsp_cmd.other_para.airmode,ctrl_msg->tsp_cmd.other_para.temp,ctrl_msg->tsp_cmd.other_para.gear);
    
	switch(ctrl_msg->tsp_cmd.ctrlid)
	{
        case FT_CTRL_UNLOCK_DOOR:
            return CTRL_UNLOCK_VEHI;
        case FT_CTRL_LOCK_DOOR:
            return CTRL_LOCK_VEHI;
        case FT_CTRL_SEEK_VEHI_HORN:
            return CTRL_SEEK_VEHI_HORN;
        case FT_CTRL_SEEK_VEHI_LIGHT:
            return CTRL_SEEK_VEHI_LIGHT;
        case FT_CTRL_SEEK_VEHI_LIGHTCHK:
            return CTRL_SEEK_VEHI_LIGHTCHK;
        case FT_CTRL_WINDOWN:
            return CTRL_WINDOWN;
        case FT_CTRL_WINDOWN_10:
            return CTRL_WINDOWN_10;
        case FT_CTRL_WINDOWN_50:
            return CTRL_WINDOWN_50;
        case FT_CTRL_WINDOWN_100:
                return CTRL_WINDOWN_100;
        case FT_CTRL_OPEN_AIR_CONDITIIONER:
                return CTRL_OPEN_AIR_CONDITIIONER;
        case FT_CTRL_CLOSE_AIR_CONDITIONER:
                return CTRL_CLOSE_AIR_CONDITIONER;
        case FT_CTRL_OPEN_SEAT_HEATING:
            return CTRL_OPEN_SEAT_HEATING;
        case FT_CTRL_CLOSE_SEAT_HEATING:
            return CTRL_CLOSE_SEAT_HEATING;
        case FT_CTRL_OPEN_STEERING_WHEEL_HEATING:
            return CTRL_OPEN_STEERING_WHEEL_HEATING;
        case FT_CTRL_CLOSE_STEERING_WHEEL_HEATING:
            return CTRL_CLOSE_STEERING_WHEEL_HEATING;
        case FT_CTRL_OPEN_MIRROR_HEATING:
            return CTRL_OPEN_MIRROR_HEATING;
        case FT_CTRL_CLOSE_MIRROR_HEATING:
            return CTRL_CLOSE_MIRROR_HEATING;
        case FT_CTRL_OPEN_SCHEDULED_CHARGING:
            return CTRL_OPEN_SCHEDULED_CHARGING;
        case FT_CTRL_CLOSE_SCHEDULED_CHARGING:
            return CTRL_CLOSE_SCHEDULED_CHARGING;
        case FT_CTRL_OPEN_INSTANT_CHARGING:
            return CTRL_OPEN_INSTANT_CHARGING;
        case FT_CTRL_CLOSE_INSTANT_CHARGING:
            return CTRL_CLOSE_INSTANT_CHARGING;
        case FT_CTRL_OPEN_CHARGE_KEEPWARM:
            return CTRL_OPEN_CHARGE_KEEPWARM;
        case FT_CTRL_CLOSE_CHARGE_KEEPWARM:
            return CTRL_CLOSE_CHARGE_KEEPWARM;
        case FT_CTRL_OPEN_COLD_MACHINE: //开冷机和调温走同一流程
        case FT_CTRL_TEMPERATURE_SET:
            return CTRL_OPEN_COLD_MACHINE;
        case FT_CTRL_CLOSE_COLD_MACHINE:
            return CTRL_CLOSE_COLD_MACHINE;
        case FT_CTRL_MANUAL_DEFROST:
            return CTRL_MANUAL_DEFROST;
		/***Impossible to RUN here. TSP filter remote control******/
        case FT_CTRL_OPEN_V2G:
            return CTRL_OPEN_V2G;
        case FT_CTRL_CLOSE_V2G:
            return CTRL_CLOSE_V2G;
        case FT_CTRL_OPEN_SCHEDULED_V2G:
            return CTRL_OPEN_SCHEDULED_V2G;
        case FT_CTRL_CLOSE_SCHEDULEDE_V2G:
            return CTRL_CLOSE_SCHEDULEDE_V2G;
        case FT_CTRL_CLOSE_DISCHARGE:
            return CTRL_CLOSE_DISCHARGE;
		default:
			ERROR( "receive ctrl cmd and not meet the agreetment 0x%02x",ctrl_msg->tsp_cmd.ctrlid);
			return CTRL_NULL;
	}
}



int lcctrl_remote_op_before_event_action(ctrl_sm_t *sm, lcctrl_msg_t *msg, unsigned int* result, int* current_type)
{
    if( *result == FT_CTRL_ERROR_NONE )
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
            ERROR( "vehicle is invalid cmd error");
            return -1;
        }

        lcctrl_set_sleep_allow_inter(sm->typ, 0);   //remote control not allow sleep
        lcctrl_remote_wake_set_by_type(sm->typ);

        //if(sm->typ <= CTRL_WINDOWN_100)
        //{
        //lcctrl_on_set_by_type(sm->typ);
        //}
        INFOR( "%s", ctrl_cmd_name[sm->typ]);
        INFOR( "sm->state = %d", sm->state);

        return 0;
    }
    else
    {
       // log_e(LOG_LCCTRL, "%s", ctrl_remote_error[*result]);

        tsp_ctrl_msg ask_tsp_msg;
        memset(&ask_tsp_msg , 0 , sizeof(tsp_ctrl_msg));
        
        ask_tsp_msg.ctrlid = msg->tsp_cmd.ctrlid;
        memcpy( ask_tsp_msg.flowid , msg->tsp_cmd.flowid , FT_CTRL_FLOWID_LENGTH );
        
        ask_tsp_msg.result.ctrl_cmd_result = FT_CTRL_EXECUTION_FAILURE;
        ask_tsp_msg.result.errorcode_st = *result;
        
        ERROR( "ctrl cmd format error!, errorcode_st:0x%04x", *result);
        lcctrl_new_ack_foton(&ask_tsp_msg);

        return 1;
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

            // ask_tsp_msg.result.errorcode_st = FT_CTRL_AUTH_KEY_COORRECT;
            // ask_tsp_msg.result.ctrl_cmd_result = FT_CTRL_RESULT_INVALID;

            ERROR( "ctrl cmd format error!");
            //lcctrl_ack_foton(&ask_tsp_msg);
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
		ERROR( "ctrl bcm off");
	}
}

void lcctrl_remote_nm_wake_off(void)
{
	if(ctrl_state.remote_wake_need == 0)
	{
        //ctrl_bcm_on_boradcast(BCM_RSQ_NO_RSQ);
        ctrl_nm_mcu(0);
		ERROR( "remote awake off");
	}
}

int ctrl_nm_mcu(int enable)
{
   // dev_sync_timeout();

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

    IDUMP("<<<<<<<<<<<<<lcctrl send<<<<<<<<<<<<<", msg, sizeof(msg));

    if(scom_tl_send_frame(SCOM_TL_CMD_CUSTOM_CAN_SEND, 0, 0, msg, sizeof(msg)))
    {
        ERROR( "Fail to send remte on to MCU");
        return 1;
    }
    return 0;
}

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
    

    int check_ret = Inst_lcctrl_check_status_after_cmd(&(sm->typ), &(ctrl_cmd_type[sm->typ].ctrl_rst));
    if( check_ret == CHECK_OK)
    {
        return CHECK_OK;
    }
    else if( check_ret == CHECK_FAIL )
    {
        return CHECK_FAIL;
    }


    if( tm_get_time() - sm->start_time >= timeout_wait )
    {
        return CHECK_NG_TIMEOUT;
    }

    return CHECK_NG_NOT_TIMEOUT;
}
extern uint8_t lcctrl_check_chargeorv2gstatus_after_cmd(int* typ, unsigned char* target_result, tsp_ctrl_msg* tsp_cmd);
int ctrl_chargingorv2g_result_check(ctrl_sm_t *sm, lcctrl_msg_t *msg)
{
    unsigned int timeout_wait = (unsigned int)ctrl_cmd_type[sm->typ].timeout * 1000;

    //INFOR( "timeout_wait %d result:%d",timeout_wait,ctrl_cmd_type[sm->typ].ctrl_rst);
    
    int check_ret = lcctrl_check_chargeorv2gstatus_after_cmd(&(sm->typ), &(ctrl_cmd_type[sm->typ].ctrl_rst),&(msg->tsp_cmd));
    if( check_ret == CHECK_OK)
    {
        return CHECK_OK;
    }
    else if( check_ret == CHECK_FAIL )
    {
        return CHECK_FAIL;
    }

    if( tm_get_time() - sm->start_time >= timeout_wait )
    {

        return CHECK_NG_TIMEOUT;
    }

    return CHECK_NG_NOT_TIMEOUT;
}

int ctrl_power_result_check(int comid, ctrl_sm_t *sm ,lcctrl_msg_t* msg)
{
    unsigned int timeout_wait = (unsigned int)ctrl_cmd_type[sm->typ].timeout * 1000;
    unsigned char expected_result = 0;
    expected_result = ctrl_cmd_type[sm->typ].ctrl_rst;
    switch (comid)
    {
        case CTRL_OPEN_AIR_CONDITIIONER:
        {
            expected_result = msg->tsp_cmd.other_para.temp;
        }  
            break;
        case CTRL_CLOSE_AIR_CONDITIONER:
        {
            expected_result = ctrl_cmd_type[sm->typ].ctrl_rst;
        }  
            break;
        case CTRL_OPEN_SEAT_HEATING:
        {
            expected_result =  msg->tsp_cmd.other_para.gear +1;
        }  
            break;
        case CTRL_CLOSE_SEAT_HEATING:
        {
            expected_result = ctrl_cmd_type[sm->typ].ctrl_rst;
        }  
            break;
        case CTRL_OPEN_STEERING_WHEEL_HEATING:
        {
            expected_result =  msg->tsp_cmd.other_para.gear;
        }  
            break;
        case CTRL_CLOSE_STEERING_WHEEL_HEATING:
        {
            expected_result = ctrl_cmd_type[CTRL_CLOSE_STEERING_WHEEL_HEATING].ctrl_rst;
        }  
            break;
        default:
            break;
    }
    log_o(LOG_LCCTRL, "comid(%d) expected_result(%d)",comid, expected_result);
    int check_ret = 0;
    if( (comid == CTRL_OPEN_AIR_CONDITIIONER) &&
        ( msg->tsp_cmd.other_para.airmode == 0x01 ||
        msg->tsp_cmd.other_para.airmode == 0x06 ||
        msg->tsp_cmd.other_para.airmode == 0x07 ||
        msg->tsp_cmd.other_para.airmode == 0x08 ))
    {
        check_ret = Inst_lcctrl_check_air_mode_sult(msg->tsp_cmd.other_para.airmode); 
    }
    else
    {
        check_ret  = Inst_lcctrl_check_status_after_cmd(&comid, &expected_result);
    }
    if( check_ret == CHECK_OK)
    {
        return CHECK_OK;
    }
    else if( check_ret == CHECK_FAIL )
    {
        return CHECK_FAIL;
    }
    if( tm_get_time() - sm->start_time >= timeout_wait )
    {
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
    int i = 0,j=0;
    lcc_cfg_param_t param;
    memset(&param, 0, sizeof(lcc_cfg_param_t));
    unsigned int len = sizeof(lcc_cfg_param_t);
    char data[sizeof(lcc_cfg_param_t)] = {0};
    len = sizeof(data);
    for(j = 0 ; j < CMD_MAX ; j++)
    {
        memset(&data, 0, sizeof(data));
        memset(&param, 0, sizeof(lcc_cfg_param_t));
         INFOR("num(%d)\r\n", get_cfgnum_by_num(j));     
        if(0 == cfg_get_para(get_cfgnum_by_num(j), &data, &len))
        {
            sscanf(data,
                            "%d,%llu,%llu,%d,%d",
                            &param.is_valid,
                            (unsigned long long *)&param.end_time,
                            (unsigned long long *)&param.hold_time,
                            &param.sm_state,
                            &param.type);
            memset(&data, 0, sizeof(data));
            INFOR("is_valid(%d) end_time(%lld) hold_time(%lld) state(%d) type(%d)\r\n", param.is_valid,
                                        param.end_time,param.hold_time,param.sm_state,param.type);            
        }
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
                    INFOR( "d_time(%lld)",tmp);
                    if(STATUS_CMD_CONTINUE != param.sm_state)
                    {
                        INFOR( "set lcctrl param on off");
                        ctrl_state.ctrl_sm[i].state = STATUS_ON_OFF;
                    }
                    else
                    {
                        INFOR( "set lcctrl param continue");
                        ctrl_state.ctrl_sm[i].state = param.sm_state;
                    }
                    if(tmp > 0 && tmp <= 30*60)
                    {
                        hold_time = tmp;
                    }
                    else{
                        hold_time = 0;
                    }
                    ctrl_state.ctrl_sm[i].start_time = tm_get_time();
                    ctrl_state.ctrl_sm[i].hold_time = hold_time*1000;
                    INFOR( "set lcctrl param");
                    INFOR( "hold time(%lld)", ctrl_state.ctrl_sm[i].hold_time);
                    lcctrl_remote_wake_set_by_type(i);
                    lcctrl_on_set_by_type(i);
                    break;
                }
            }
        }
        else
        {
            INFOR( "%d param is No need to read",j);
        }
    }
    for(j = 0 ; j < 2 ; j++)
    {
        memset(&data, 0, sizeof(data));
        if(0 == cfg_get_para(j ? CFG_ITEM_REMOTE_DEF : CFG_ITEM_REMOTE_COLD, &data, &len))
        {
            sscanf(data, "%d,%llu,%llu,%d,%d",
                    &param.is_valid,
                    (unsigned long long *)&param.end_time,
                    (unsigned long long *)&param.hold_time,
                    &param.sm_state,
                    &param.type);
            INFOR("is_valid(%d) end_time(%lld) hold_time(%lld) state(%d) type(%d)\r\n", param.is_valid,
                                        param.end_time,param.hold_time,param.sm_state,param.type);   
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
                            INFOR( "set lcctrl param on off");
                            ctrl_state.ctrl_sm[i].state = STATUS_ON_OFF;
                        }
                        else
                        {
                            INFOR( "set lcctrl param continue");
                            ctrl_state.ctrl_sm[i].state = param.sm_state;
                        }
                        if(tmp > 0 && tmp <= 30*60)
                        {
                            hold_time = tmp;
                        }
                        else{
                            hold_time = 0;
                        }
                        ctrl_state.ctrl_sm[i].start_time = 0;
                        ctrl_state.ctrl_sm[i].hold_time = hold_time*1000;
                        INFOR( "set lcctrl param");
                        INFOR( "hold time(%lld)", ctrl_state.ctrl_sm[i].hold_time);
                        lcctrl_remote_wake_set_by_type(i);
                        lcctrl_on_set_by_type(i);
                        break;
                    }
                }
            }
            else
            {
                ERROR( "set lcctrl param is invalid");
            }
        }
    }
    return 0;
}
/*  unsigned char ctrl_type;    //远控类型
    unsigned char id;           //id--新增id 索引
    unsigned char cmd;          //cmd
    unsigned char set;          //set type 周期类型，单次或周期
    unsigned char time[2];      //time
    unsigned char flowid[6];    //flow id*/
int rmtctl_NM_status_send_handle(uint8_t id, uint8_t cmdid, uint8_t ctrl_type)
{
   int retv = 0;
   unsigned code = 0;
   //unsigned ackcnt = 0;
   RVT_SCOM_SYNC_ST command_dat = {0};

   code = MPU_CMD_RMT;
   command_dat.ctrl_type = ctrl_type; 
   command_dat.id = id;
   command_dat.cmd = cmdid;

   IDUMP("CMD SEND:",&command_dat,sizeof(command_dat));
    // 通过xpc_call接口发送命令，参数格式为：code + 数据指针 + 数据长度
   errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, (unsigned)sizeof(command_dat), (void*)&command_dat, sizeof(command_dat));
   if(errno || retv)
   {
      ERROR("xpc_call remote_cmd = %d : error :%d,retv = %d \n",cmdid, errno, retv);
      return -1;
   }
   INFOR("xpc_call remote_cmd ok \n");

   return 0;

}

int rmtctl_idkey_auth_send_handle(uint8_t id, uint8_t cmdid, lcctrl_msg_t* msg)
{
   int retv = 0;
   unsigned code = 0;
   //unsigned ackcnt = 0;
   RVT_SCOM_SYNC_ST command_dat = {0};

   code = MPU_CMD_RMT;
   command_dat.ctrl_type = CTRL_AUTH_IDKEY;
   command_dat.id = id;
   command_dat.cmd = cmdid;

    switch (command_dat.cmd)
    {
        case FT_CTRL_OPEN_AIR_CONDITIIONER:
        {
            command_dat.air_mode  = msg->tsp_cmd.other_para.airmode;
            command_dat.SetTemp   = msg->tsp_cmd.other_para.temp;
            if(command_dat.air_mode == 1)
            {
                command_dat.DefrostReq = 0x02;
            }
            else if(command_dat.air_mode == 6) 
            {
                command_dat.HeatingMaxSwt = 0x02;
            } 
            else if(command_dat.air_mode == 7) 
            {
                command_dat.AcMaxSwt = 0x02;
            } 
            else if(command_dat.air_mode == 8) 
            {
                command_dat.Cockpit_Cleaning = 0x02;
            }      
        }  
            break;
        case FT_CTRL_OPEN_SEAT_HEATING:
        {
            command_dat.DrSeatHeatSw  = msg->tsp_cmd.other_para.gear + 1;
        } 
            break;
        case FT_CTRL_OPEN_STEERING_WHEEL_HEATING:
        {
            command_dat.DrSeatHeatSw  = msg->tsp_cmd.other_para.gear;
        } 
            break;
        default:
            break;
    }

   INFOR( "mode(%d) SetTemp(%d) DrSeatHeatSw(%d)", command_dat.air_mode,command_dat.SetTemp,command_dat.DrSeatHeatSw);

   IDUMP("CMD SEND:",&command_dat,sizeof(command_dat));
    // 通过xpc_call接口发送命令，参数格式为：code + 数据指针 + 数据长度
   errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, (unsigned)sizeof(command_dat), (void*)&command_dat, sizeof(command_dat));
   if(errno || retv)
   {
      ERROR("xpc_call remote_cmd = 0x%02x : error :%d,retv = %d \n",cmdid, errno, retv);
      return -1;
   }
   INFOR("xpc_call remote_cmd ok \n");

   return 0;

}
int rmtctl_control_cmd_send_handle(uint8_t id, uint8_t cmdid, lcctrl_msg_t* msg)
{
   int retv = 0;
   unsigned code = 0;
   RVT_SCOM_SYNC_ST command_dat = {0};

   code = MPU_CMD_RMT;
   command_dat.ctrl_type = CTRL_CONTROL_CMD;
   command_dat.id = id;
   command_dat.cmd = cmdid;
    switch (command_dat.cmd)
    {
        case FT_CTRL_OPEN_AIR_CONDITIIONER:
        {
            INFOR( "mode(%d) Temp(%d)", msg->tsp_cmd.other_para.airmode,
                                                          msg->tsp_cmd.other_para.temp);
            command_dat.air_mode  = msg->tsp_cmd.other_para.airmode;
            if(msg->tsp_cmd.other_para.temp)//开启空调
            {
                command_dat.air_AcOnOffReq = 0x02;
            }

            if(get_air_type() == EV_AIR)//温度设定
            {
                command_dat.air_ElecACSetTempLvl  = msg->tsp_cmd.other_para.temp;
            }
            else{
                command_dat.SetTemp   = msg->tsp_cmd.other_para.temp;
            }
            
            if(command_dat.air_mode == 1)//空调模式设定
            {
                command_dat.DefrostReq = 0x02;
            }
            else if(command_dat.air_mode == 6) 
            {
                command_dat.HeatingMaxSwt = 0x02;
            } 
            else if(command_dat.air_mode == 7) 
            {
                command_dat.AcMaxSwt = 0x02;
            } 
            else if(command_dat.air_mode == 8) 
            {
                command_dat.Cockpit_Cleaning = 0x02;
            }      
        } 
            break;
        case FT_CTRL_OPEN_SEAT_HEATING:
        {
            command_dat.DrSeatHeatSw  = msg->tsp_cmd.other_para.gear + 1;
        } 
            break;
        case FT_CTRL_CLOSE_SEAT_HEATING:
        {
            command_dat.DrSeatHeatSw  = 1;//OFF
        } 
            break;
        case FT_CTRL_OPEN_STEERING_WHEEL_HEATING:
        {
            command_dat.DrSeatHeatSw  = msg->tsp_cmd.other_para.gear + 1;
        } 
            break;
        case FT_CTRL_CLOSE_STEERING_WHEEL_HEATING:
        {
            command_dat.DrSeatHeatSw  = 1;//OFF
        } 
            break;
        case FT_CTRL_OPEN_SCHEDULED_CHARGING:
            command_dat.DCChargngByApntmntHourStart = msg->tsp_cmd.other_para.ordertime[0]; 
            command_dat.DCChargingByApntmntMinuteStart = msg->tsp_cmd.other_para.ordertime[1];
            command_dat.DCChargingByApntmnReplication_St = msg->tsp_cmd.other_para.orderRes;
            command_dat.DCChargngByApntmntHourEnd = msg->tsp_cmd.other_para.endtime[0];
            command_dat.DCChargingByApntmntMinuteEnd = msg->tsp_cmd.other_para.endtime[1];
            command_dat.DCChargingByUntilfully = msg->tsp_cmd.other_para.FullCharge_Flag;
            break;
        case FT_CTRL_OPEN_V2G:
            command_dat.v2g_soc = msg->tsp_cmd.other_para.v2g_soc;
            break;
        case FT_CTRL_OPEN_SCHEDULED_V2G:
            command_dat.v2g_soc = msg->tsp_cmd.other_para.v2g_soc;
            command_dat.DCChargngByApntmntHourStart = msg->tsp_cmd.other_para.ordertime[0]; 
            command_dat.DCChargingByApntmntMinuteStart = msg->tsp_cmd.other_para.ordertime[1];
            break;
        case FT_CTRL_OPEN_COLD_MACHINE:
        case FT_CTRL_TEMPERATURE_SET:
            command_dat.SetTemp = msg->tsp_cmd.other_para.temp;
            break;
        case FT_CTRL_MANUAL_DEFROST:
            break;
        default:
            break;
    }
   INFOR( "mode(%d) AC(%d) SetTemp(%d) ElTemp(%d) DrSeatHeatSw(%d)", command_dat.air_mode,
                                                          command_dat.air_AcOnOffReq,
                                                          command_dat.SetTemp,
                                                          command_dat.air_ElecACSetTempLvl,
                                                          command_dat.DrSeatHeatSw);
   IDUMP("CMD SEND:",&command_dat,sizeof(command_dat));
   errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, (unsigned)sizeof(command_dat), (void*)&command_dat, sizeof(command_dat));
   if(errno || retv)
   {
      ERROR("xpc_call remote_cmd = 0x%02x : error :%d,retv = %d \n",cmdid, errno, retv);
      return -1;
   }
   INFOR("xpc_call remote_cmd ok \n");
   return 0;
}
static int shcmd_rmtctl_xpc_test(unsigned argc, const char **argv)
{
    sh_print("rmtctl_xpc_test\n");
    lcctrl_msg_t msg;
    memset(&msg, 0x00, sizeof(lcctrl_msg_t));
    if (argc < 2)
    {
        sh_leave(-1, "Missing argument\n");
        return -1;
    }

    unsigned int type_tmp = 0, typ_tmp = 0, ctrlid_tmp = 0;

    int ret = sscanf(argv[1], "%x-%x-%x", &type_tmp, &typ_tmp, &ctrlid_tmp);
    if (ret != 3)
    {
        sh_leave(-2, "Invalid argument '%s'\n", argv[1]);
        return -2;
    }

    // 强制转换为 uint8_t，确保数值范围
    uint8_t type = (uint8_t)type_tmp;
    uint8_t typ = (uint8_t)typ_tmp;
    uint8_t ctrlid = (uint8_t)ctrlid_tmp;
    msg.tsp_cmd.other_para.gear = 1;  //档位
    msg.tsp_cmd.other_para.airmode = 1;//空调模式
    msg.tsp_cmd.other_para.temp = 9;

    sh_print("rmtctl type %u, typ %u, ctrlid %u (0x%02x)\n", type, typ, ctrlid, ctrlid);

    switch (type)
    {
        case 1:
            rmtctl_NM_status_send_handle(typ, ctrlid, CTRL_NM_SET);
            break;
        case 2:
            rmtctl_NM_status_send_handle(typ, ctrlid, CTRL_NM_CLEAN);
            break;
        case 3:
           rmtctl_idkey_auth_send_handle(typ, ctrlid, &msg);
            break;
        case 4:
           rmtctl_control_cmd_send_handle(typ, ctrlid, &msg);
            break;
        case 5:
           rmtctl_set_v2gsrc_send_handle(ctrlid);
            break;
        default:
            sh_print("Unknown type %u\n", type);
            break;
    }

    sh_leave(0);
    return 0;
}
DECLARE_SHCMD(rmtctl_xpc_test,
        "get_result",
        "Usage:rmtctl_command_test\n"
        "<lcctrl rmtctl_command_test\n");