#ifndef __LCCTRL_H__
#define __LCCTRL_H__
#include "mid_def.h"
#include "lcctrl_api.h"
#include "lcctrl_can.h"
//#include "fttsp_api.h"

//识别码报文
#define LCCTRL_RSQ_BCM_CANID                (0X113)//乘用车 0x113 商用车 0x0X18FFE54A

//识别码报文ID
#define LCCTRL_RSQ_BCM_CANID_A              (0X113)//乘用车
#define LCCTRL_RSQ_BCM_CANID_B              (0x18FFE54A)//商用车

#define LCCTRL_ENCRYPT_CANID_A	(0X119)   
#define LCCTRL_ENCRYPT_CANID_B	(0X18FFE74A)    //设备发送秘钥数据CAN报文,周期80ms

#define LCCTRL_SEND_NM_CANID     0x18FFA04A
#define LCCTRL_SEND_AC_CANID     0x18FFED4A    //??????????,??100ms

#define LCCTRL_MSG_TIMOUT                   (100)				/*Maximum polling time of LCCTRL thread state machine*/
#define LCCTRL_STATE_TIMOUT                 (40)				/*reserve*/

#define LCCTRL_ENABLE_ID_CLEAR              (1)					/*FOR DEBUG INNORMAL KEY & ID*/
#define LCCTRL_ENABLE_PROCESS               (1) 
#define CANCEL_EVENT_ENABLE                 (1)

#define LCCTRL_DIAG_ON_TIMOUT               (20 * 60* 1000)

typedef enum
{
	ID_WINDOW_OPEN_00 	= 0X66,
	ID_WINDOW_OPEN_25 	= 0X69,
	ID_WINDOW_OPEN_50 	= 0X68,
	ID_WINDOW_OPEN_75 	= 0X67,
	ID_WINDOW_OPEN_100 	= 0X65,
	ID_FIND_CAR			= 0X73,
	ID_LOCK_CAR			= 0X62,
	ID_UNLOCK_CAR		= 0X61,
}ID_CRTL;

/* 控制线程消息定义 */
typedef enum
{
    LCCTRL_MSG_CAN_DATA = MPU_MID_LCCTRL,			//CAN data
    LCCTRL_MSG_CTRLCMD,                  			//control command
    LCCTRL_MSG_TIMER,                    			//Timer: reserve
    LCCTRL_MSG_VIN_CHANGE,
    LCCTRL_MSG_ASK_MCU,
    LCCTRL_MSG_VIN_ASK_MCU,
    LCCTRL_MSG_RANDOM,
    LCCTRL_MSG_REMOTE_DIAGNOSIS_NEED,
    LCCTRL_MSG_TIMEOUT,
    LCCTRL_MSG_ACK_MCUNEW,
} LCCTRL_MSG_TYPE;

typedef enum
{
	LCTRL_MCU_DEFAULT = 0,
	LCCTRL_MCU_ID_INDEX,
	LCCTRL_MCU_NM_INDEX,
	LCCTRL_MCU_ON_STATUS_INDEX,
	LCCTRL_MCU_RANDOM_INDEX,
	LCCTRL_MCU_AIR_CMD_INDEX,
	LCCTRL_MCU_SEAT_CMD_INDEX,
	LCCTRL_MCU_COLD_CMD_INDEX, 
	LCCTRL_MCU_MANUAL_DEFROST_CMD_INDEX,
	LCCTRL_MCU_TEMPERATURE_SET_CMD_INDEX,
	LCCTRL_MCU_ROMTECTRL,      //MCU远程控制状态	
	LCCTRL_MCU_CAN_SNED,       //MCU消息中CAN发送指令
	LCCTRL_MCU_MAX,
}LCCTRL_MCU_MSG_TYPE;

typedef enum
{
    LCCTRL_CFG_VIN = 1,
} LCCTRL_CFG_TYPE;

typedef struct
{
    union
    {
        int dbc_index;              //Controlling the Indexing of Related CAN Channels in DBC---reserved
        int allow_sleep;            //0:not allow sleep;  1：allow sleep
        lcctrl_req_cmd_t ctrl_cmd;
		tsp_ctrl_msg tsp_cmd;
		unsigned char buf[512];
    };
} lcctrl_msg_t;

#pragma pack(1)
typedef struct
{
	unsigned char flowid[6];
    unsigned char status;
    unsigned char result_st; 
    unsigned short result_err_code;
}RVT_HEAT_RESULT_ST;
#pragma pack(0)

typedef struct
{
    int      is_valid;
    uint64_t end_time;
    uint64_t hold_time;
    int      sm_state;
    int      type;
}lcc_cfg_param_t;

typedef enum
{
    NM_SLEEP_MODE            = (1 << 0),
    NM_PREPARE_SLEEP_MODE    = (1 << 1),
    NM_REPEATE_MSG_STATE     = (1 << 2),
    NM_NORMAL_STATE          = (1 << 3),
    NM_READY_SLEEP_STATE     = (1 << 4),
} NM_STATE;
	
typedef enum
{
	NM_WKUP_DEFAULT= 0,
    NM_WKUP_CAN,
    NM_WKUP_ACC,
    NM_WKUP_ON,
    NM_GSENOR,
   	NM_REMOTE_CMD,
} NM_WKUP_TYPE;

typedef enum
{
    CTRL_NM_SET = 0,     //????????
    CTRL_REMOTE_SET,     //??????
    CTRL_NM_CLEAN,
    CTRL_AUTH_IDKEY,
    CTRL_CONTROL_CMD,
    CTRL_REQ_IDKEY,
    CTRL_SET_IDKEY,
    CTRL_SET_V2GSRC,
    CTRL_SET_PREHEAT,   //?????
    OTA_UPG_SET,
    CTRL_MAX_IDKEY,
}CTRL_CONTROL_TYPE;

int lcctrl_set_sleep_allow_inter(int sm_index, int allow);
int lcctrl_mcu_send(unsigned char msg_id);
int lcctrl_vehicle_check();

typedef enum
{
    CTRL_HANDSHAKE_FAIL = 0,
    CTRL_HANDSHAKE_SUCCESS,
    CTRL_HANDSHAKE_TIMEOUT,
    CTRL_HANDSHAKE_NO_CARE,
} CTRL_HANDSHAKE_MODE;

#endif //__LCCTRL_H__
