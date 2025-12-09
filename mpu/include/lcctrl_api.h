#ifndef __LCCTRL_API_H_
#define __LCCTRL_API_H_


#include "init.h"
#include <stdint.h>
#include "init_038.h"

#define FT_CTRL_FLOWID_LENGTH           6   //remote control flowid (time) length
#define FT_CTRL_RAND_LENGRH             3   //remote control random number length
#define FT_CTRL_VEHICLE_ID_LENGTH       6
#define FT_CTRL_CONTACT_KEY_LENGTH      16
#define FT_CTRL_NEWCMD_MAX              CTRL_NEW_CMD_MAX  //控制命令模块的最大值

typedef enum
{
    CTRL_UNLOCK_VEHI = 0,
    CTRL_LOCK_VEHI,
    CTRL_SEEK_VEHI_HORN,    //喇叭寻车
    CTRL_SEEK_VEHI_LIGHT,   //灯光寻车
    CTRL_SEEK_VEHI_LIGHTCHK,//灯光巡检
    CTRL_WINDOWN ,					    //Window Control   0% 
    CTRL_WINDOWN_25,					//Window Control   10%
    CTRL_WINDOWN_50,					//Window Control   50%
    CTRL_WINDOWN_100,					//Window Control   100%

    CTRL_OPEN_AIR_CONDITIIONER, //空调
    CTRL_CLOSE_AIR_CONDITIONER,
    CTRL_OPEN_SEAT_HEATING,  //座椅加热
    CTRL_CLOSE_SEAT_HEATING,
    CTRL_OPEN_STEERING_WHEEL_HEATING,//方向盘加热
    CTRL_CLOSE_STEERING_WHEEL_HEATING,
    CTRL_OPEN_MIRROR_HEATING, //后视镜加热
    CTRL_CLOSE_MIRROR_HEATING,
    CTRL_OPEN_SCHEDULED_CHARGING,    //预约充电
    CTRL_CLOSE_SCHEDULED_CHARGING, 
    CTRL_OPEN_INSTANT_CHARGING,      //立即充电
    CTRL_CLOSE_INSTANT_CHARGING, 

    // CTRL_OPEN_TIMING_HEART, //定时加热开启
    // CTRL_CLOSE_TIMING_HEART,
    CTRL_OPEN_CHARGE_KEEPWARM,//充电保温开启
    CTRL_CLOSE_CHARGE_KEEPWARM,

    CTRL_OPEN_COLD_MACHINE, //启动冷机
    CTRL_CLOSE_COLD_MACHINE,//关闭冷机
    CTRL_MANUAL_DEFROST,    //除霜
    CTRL_TEMPERATURE_SET,   //调温
    CTRL_OPEN_V2G,       //V2G
    CTRL_CLOSE_V2G,
    CTRL_OPEN_SCHEDULED_V2G, //预约用车开启
    CTRL_CLOSE_SCHEDULEDE_V2G,
    CTRL_CLOSE_DISCHARGE,    //关闭对外放电
    CTRL_VIN_CHANGE_VERTIFY_ID,//IN更改验证ID
    CTRL_NULL,              //代表空操作
    CTRL_MAX,
} FT_CTRL_CMD_LIST;                 //command list


typedef enum
{
    CTRL_LOCK_UNLOCK_VEHI = 0,
    CTRL_SEEK_VEHI,
    CTRL_NEW_CMD_WINDOWN ,					    //Window Control   0% 
    CTRL_AIR_CONDITIIONER, //空调
    CTRL_SEAT_HEATING,  //座椅加热
    CTRL_STEERING_WHEEL_HEATING,//方向盘加热G,
    CTRL_OPENMIRROR_HEATING,    //后视镜加热
    CTRL_SCHEDULED_CHARGING,    //预约充电
    CTRL_INSTANT_CHARGING,      //立即充电
    // CTRL_OPEN_TIMING_HEART, //定时加热开启
    CTRLCHARGE_KEEPWARM,//充电保温开启
    CTRL_COLD_MACHINE, //启动冷机
    CTRL_CLEAN_DEFROST,        //除霜
    CTRL_BATTERY_HEAT1,         //电池加热
    CTRL_BATTERY_HEAT2,
    CTRL_V2G,
    // CTRL_NEW_CMD_VIN_CHANGE_VERTIFY_ID,//IN更改验证ID
    // CTRL_NEW_CMD_NULL,              //代表空操作
    CTRL_NEW_CMD_MAX,
} FT_CTRL_NEW_CMD;                 //command list

typedef enum
{
    FT_CTRL_CMD_MOD_BCM     = 0,
    FT_CTRL_CMD_MOD_DCM,
    FT_CTRL_CMD_MOD_EPES,
    FT_CTRL_CMD_MOD_MAX,
}FT_CTRL_CMD_MODULE_LIST;

typedef enum
{
    FT_CTRL_UNLOCK_DOOR                 = 0x61, //代表解锁车门。
    FT_CTRL_LOCK_DOOR                   = 0x62, //代表锁定车门。
    FT_CTRL_SEEK_VEHI_HORN              = 0xA1,    //喇叭寻车
    FT_CTRL_SEEK_VEHI_LIGHT             = 0xA2,   //灯光寻车
    FT_CTRL_SEEK_VEHI_LIGHTCHK          = 0xA0, //灯光巡检
    FT_CTRL_WINDOWN                     = 0x65,	//Window Control   0% 
    FT_CTRL_WINDOWN_25                  = 0x69,	//Window Control   25%
    FT_CTRL_WINDOWN_50                  = 0x68,	//Window Control   50%
    FT_CTRL_WINDOWN_100                 = 0x66,	//Window Control   100%
    FT_CTRL_OPEN_AIR_CONDITIIONER       = 0x35,  //空调
    FT_CTRL_CLOSE_AIR_CONDITIONER       = 0x36,
    FT_CTRL_OPEN_SEAT_HEATING           = 0xF6,  //座椅加热
    FT_CTRL_CLOSE_SEAT_HEATING          = 0xF7,
    FT_CTRL_OPEN_STEERING_WHEEL_HEATING = 0xF8,//方向盘加热
    FT_CTRL_CLOSE_STEERING_WHEEL_HEATING= 0xF9,
    FT_CTRL_OPEN_MIRROR_HEATING          =0xA3, //后视镜加热
    FT_CTRL_CLOSE_MIRROR_HEATING         =0xA4,
    FT_CTRL_OPEN_SCHEDULED_CHARGING     =0xFA,  //预约充电
    FT_CTRL_CLOSE_SCHEDULED_CHARGING    =0xFB, 
    FT_CTRL_OPEN_INSTANT_CHARGING       =0xFC,  //立即充电
    FT_CTRL_CLOSE_INSTANT_CHARGING      =0xFD, 
    FT_CTRL_OPEN_CHARGE_KEEPWARM         = 0xF4, //充电保温开启
    FT_CTRL_CLOSE_CHARGE_KEEPWARM        = 0xF5, //充电保温关闭

    FT_CTRL_OPEN_COLD_MACHINE           = 0x92, //启动冷机
    FT_CTRL_CLOSE_COLD_MACHINE          = 0x93, //关闭冷机
    FT_CTRL_MANUAL_DEFROST              = 0x94, //除霜
    FT_CTRL_TEMPERATURE_SET             = 0x95, //调温

    FT_CTRL_OPEN_V2G                    = 0xA5, //远程开启V2G
    FT_CTRL_CLOSE_V2G                   = 0xA6, //远程关闭V2G
    FT_CTRL_OPEN_SCHEDULED_V2G          = 0xA7, //预约用车开启
    FT_CTRL_CLOSE_SCHEDULEDE_V2G        = 0xA8, //预约用车关闭
    FT_CTRL_CLOSE_DISCHARGE             = 0xEF,//关闭对外放电
    FT_CTRL_OPEN_BATTERY_HEAT          = 0xF0, //开启电池加热
    FT_CTRL_CLOSE_BATTERY_HEAT         = 0xF1, //关闭电池加热
    // FT_CTRL_CLOSE_TIMING_HEART           = 0xF3, //定时加热关闭


}FT_CTRL_CODE;                      //control code

typedef enum
{
    VALID     = 0, 
    INVALID,
}PARA_VALID;
typedef struct
{
    uint8_t errorcode_st;   //令执行错误码
    uint8_t ctrl_cmd_result;//远程控制指令执行结果
    uint8_t ctrl_wakedays;  //远程预加热剩余天数，天数为0表示30天周期结束 
    uint8_t ctrl_clcye;     //周期标识

}ctrl_result_t;

typedef struct
{
    uint8_t ctrlpara;           //cmd parameter
    uint8_t ctrlopt;            //cmd subfunction
    uint8_t ordertime[2];       //预约时间
    uint8_t endtime[2];         //预约结束时间
    uint8_t orderRes;           //预约重复标识 
    uint8_t FullCharge_Flag;    //预约加热功能重复设置
    uint16_t holdtime;          //打冷持续时间 单位:s
    int8_t temp;                //打冷设定温度 
    uint8_t airmode;             //空调模式
    uint8_t defrost;             //除霜开关 1：开，2：关
    uint8_t gear;                //加热档位 1：1挡，2：2挡，3：3挡
    uint8_t v2g_soc;            //soc
}ctrl_asy_para_t;//Accessory parameter

//used to TSP communication with LCCTRL
typedef struct
{
    unsigned char ctrlid;       //cmd id
    unsigned char flowid[6];    //flow id ( time )
    union
    {
        ctrl_asy_para_t other_para; //other parameter ( parameters and sub-functions )
        ctrl_result_t result;       //control result send to tsp
    };
}tsp_ctrl_msg;


extern int lcctrl_init(INIT_PHASE phase);
extern int lcctrl_run(void);

extern int lcctrl_get_contact_tsp_id( unsigned char* id , unsigned int len);
extern int lcctrl_get_contact_local_id( unsigned char* id , unsigned int len);
extern int lcctrl_get_contact_key( unsigned char* key , unsigned int len);
extern int lcctrl_set_contact_tsp_id( unsigned char* id , unsigned int len);

extern int ft_send_lcctrl_vin_change();
extern void lcctrl_get_remote_wake_mcu_flag(unsigned char *buf);
uint16_t  StringToHex(uint8_t *str, uint16_t strlen, uint8_t *hex);
uint16_t  HexToString(uint8_t *hex, uint16_t len, uint8_t *str);



//*********************************************************************************************

#define ON_REMOTE_CHECK_TIMOUT      (2000 +100)
#define WAIT_BCM_RANDOM_TIMOUT      (500 + 100)
#define WAIT_BCM_HANDSHAKE_TIMOUT   (500 + 300)
#define WAIT_BCM_ON_OFF             (2000 + 100)
#define WAIT_BCM_WAKETIMEOUT        (600)
#define WAIT_LOCAL_EVENT_WAIT_AFTER_ON		(4000 +100) //反馈IGON且4s后，再判断车辆状态
#define WAIT_LOCAL_EVENT_TIME		 (500)
#define WAIT_PEPS_RANDOM_TIMOUT      (2000 + 100) //PEPS获取随机码超时，2100毫秒
#define WAIT_PEPS_HANDSHAKE_TIMOUT   (1000 + 300) //PEPS握手超时，1300毫秒
#define WAIT_BCM_READY_H             (7000 + 100) //上高压超时  7100毫秒
#define WAIT_BCM_OPEN_ORCLOSE_COLD   (30000 + 100) //开启或关闭打冷超时  30秒
#define WAIT_BCM_COLD_CTRL           (2000 + 100) //打冷控制超时 2100毫秒
#define WAIT_BCM_ANUAL_DEFROST       (30000 + 100) //除霜 30秒
#define WAIT_BCM_ANUAL_TEMP          (4000 + 200)  //调温 4200毫秒
#define WAIT_LOCAL_EVENT_WAIT_AFTER_OFF  (5000 + 100) //IGOFF 5100毫秒

#define WAIT_IDKEY_AUTH_TIMEOUT        (3000 + 200)


/* Control Command Type Definition */


typedef enum
{
    BCM_RSQ_NO_RSQ,
    BCM_RSQ_OFF,
    BCM_RSQ_ACC,
    BCM_RSQ_ON,
    BCM_RSQ_CRANK,
    BCM_RSQ_RESERVED1,
    BCM_RSQ_RESERVED2,
    BCM_RSQ_INVALID,
}lcctrl_bcm_pwm_typ_t;

typedef enum
{
    CHECK_OK = 0,
    CHECK_NG_NOT_TIMEOUT,
    CHECK_NG_CAN_TIMEOUT,
    CHECK_NG_TIMEOUT,
    CHECK_FAIL,
    CHECK_ERROR,
    CHECK_MAX,
}check_result_type;

typedef enum
{
    CTRL_PROCESS_NO_USE = 0,
    CTRL_PROCESS_USE = 1,
}crtl_process_status;

typedef enum
{
    CTRL_REMOTE_DIAG_STOP = 0,
    CTRL_REMOTE_DIAG_START,
    CTRL_REMOTE_DIAG_PERSON_EVENT,
}crtl_remote_diag_need_status;

/*Control Result Callback Function Type Definition*/
typedef void *(* lcctrl_cb_t)(void *);

/*Control Command Type Definition*/
typedef struct
{
    FT_CTRL_CMD_LIST typ;
    unsigned int token;
    lcctrl_cb_t cb;
    unsigned int par_len;
    char par[256];
} lcctrl_req_cmd_t;

int lcctrl_new_ack_foton(tsp_ctrl_msg *cmd);
int lcctrl_ask_new_tsp_result(int *type, unsigned char result, unsigned char errorcode, tsp_ctrl_msg* ctrl_ptr);
//int lcctrl_ask_cold_tsp_result(int *type, unsigned char result, unsigned char errorcode, int* current_typ, tsp_ctrl_msg* ctrl_ptr);
int lcctrl_run(void);
int lcctrl_init(INIT_PHASE phase);

int ctrl_nm_mcu(int enable);
int ctrl_bcm_on_boradcast(int enable);
int get_id_key_contact_bcm(unsigned char *msg);
int save_id_key_contact_bcm(unsigned char *oldmsg, unsigned char *newmsg);

 extern int lcctrl_vehicle_check();


/*to tsp module�� 1�� remote ctrl is in process�� 0��no remote ctrl  is in process*/
unsigned int get_ctrl_state(void);

/*CTRL_REMOTE_DIAG_STOP = 0; CTRL_REMOTE_DIAG_START = 1, CTRL_REMOTE_DIAG_PERSON_EVENT = 2*/
int lcctrl_diag_request(unsigned char* enable);

#endif //__LCCTRL_API_H__
