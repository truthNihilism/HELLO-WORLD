#ifndef __GL20_CARLOCK_H__
#define __GL20_CARLOCK_H__

#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include "gl20_prot.h"
#include "list.h"

#define CARLOCK_CANTX_TIMEOUT       (50)


#define CARLOCK_COMMAND_ACTIVE      0x01  //激活锁车功能
#define CARLOCK_COMMAND_INACTIVE    0x02  //解除激活锁车功能
#define CARLOCK_COMMAND_LOCK        0x11  //锁车指令
#define CARLOCK_COMMAND_UNLOCK      0x12  //解锁指令
#define CARLOCK_COMMAND_ACTIVERM    0x20  //激活防拆功能
#define CARLOCK_COMMAND_INACTIVERM  0x21  //取消防拆功能
#define CARLOCK_COMMAND_CHARGELOCK  0x13  //充电锁车
#define CARLOCK_COMMAND_HIGHVOLLOCK 0x31
#define CARLOCK_COMMAND_RESET       0xCE   //复位tbox锁车流程


//限速配置命令
#define CARLOCK_COMMAND_LIMIT0      0xE1
#define CARLOCK_COMMAND_LIMIT5      0xE2
#define CARLOCK_COMMAND_LIMIT10     0xE3
#define CARLOCK_COMMAND_LIMIT20     0xE4
#define CARLOCK_COMMAND_LIMITSPEED  0xFE //test 

#define PB_CARLK_ACK_LOCK_FAIL         0x00
#define PB_CARLK_ACK_LOCK_OK           0x01
#define PB_CARLK_ACK_COND_NOT          0x02
#define PB_CARLK_ACK_UNLOCK_OK         0x04
#define PB_CARLK_ACK_UNLOCK_FAIL       0x05
#define PB_CARLK_ACK_ACTIVE_OK         0x10
#define PB_CARLK_ACK_ACTIVE_FAIL       0x11
#define PB_CARLK_ACK_INACITVE_OK       0x12
#define PB_CARLK_ACK_ACTIVERM_OK       0x20
#define PB_CARLK_ACK_ACTIVERM_FAIL     0x21
#define PB_CARLK_ACK_INACTIVERM_OK     0x22
#define PB_CARLK_ACK_INACTIVERM_FAIL   0x23
#define PB_CARLK_ACK_INACITVE_FAIL     0x13
#define PB_CARLK_ACK_COMMAND_STORE     0x03
#define PB_CARLK_ACK_PMS_TIMEOUT       0x30
#define PB_CARLK_ACK_AUTH_FAIL         0x32
#define PB_CARLK_ACK_STATE_NOT         0x34
#define PB_CARLK_ACK_PRE_NOT_END       0x35
#define PB_CARLK_ACK_UNKNOWN_CMD       0x36
#define PB_CARLK_ACK_CMD_TERMINATION   0x37
#define PB_CARLK_ACK_LIMIT_OK          0x40
#define PB_CARLK_ACK_LIMIT_FAIL        0x41
#define PB_CARLK_ACK_CMD_COVER         0x46
#define PB_CARLK_ACK_CMD_SUSPEND       0x47
#define PB_CARLK_ACK_LAST_CMD_NOT_FIN  0x53
#define PB_CARLK_ACK_RESET             0xCE
#define PB_CARLK_ACK_AUTH_TIMEOUT      0x30


typedef enum
{
    CARLOCK_VEHICLE_ELEC = 0x01, //LR08 quan xin qing ka 全新轻卡geely_carlock.c 1.0
    CARLOCK_VEHICLE_WC = 0x02,   //TN01 潍柴LNG
    CARLOCK_VEHICLE_YC = 0x03,   //TN01 玉柴LNG
    CARLOCK_VEHICLE_JC = 0x04,   //TN01甲醇国六重卡
    CARLOCK_VEHICLE_TJ = 0x05, //yun nei LD01 唐骏K3 LD02全新轻卡燃油版（轻商燃油国六，云内）
    CARLOCK_VEHICLE_LC02A = 0x06,//LC02Y LC02A E5L商改 VCU锁车
    CARLOCK_VEHICLE_LC02B = 0x07,  //E6商改   VCU锁车
    CARLOCK_VEHICLE_JLYC,
    CARLOCK_VEHICLE_LC02H, //LC02H 1.5代4.5吨降本     VCU锁车
    CARLOCK_VEHICLE_LD02_Y,//yun nei
	CARLOCK_VEHICLE_LD02_K,		//康明斯
	CARLOCK_VEHICLE_TJ_WC ,   // 唐骏项目新增了潍柴动力
    CARLOCK_VEHICLE_MAX
}CARLOCK_VEHICLE_TYPE_T;

typedef enum
{
    PB_CARLOCK_STEP_IDLE = 00,
    PB_CARLOCK_STEP_AUTH_REQ_SEED,
    PB_CARLOCK_STEP_AUTH_WAIT,
    PB_CARLOCK_STEP_HANDSHAKE_REQ_SEED,
    PB_CARLOCK_STEP_HANDSHAKE_WAIT,
    PB_CARLOCK_STEP_WAITRES,/* 锁车、解锁、充电锁车指令下发成功后，等待下次上电执行锁车 */
    PB_CARLOCK_STEP_WAITLIMIT,
    PB_CARLOCK_STEP_HANDSHAKE_OK,
    PB_CARLOCK_STEP_GETEXCUTRESTS_ERROR,
    PB_CARLOCK_STEP_WAITMCURES, /*等待MCU返回认证结果*/
}PB_CARLOCK_STEP_T;
    
typedef enum
{
    CARLOCK_STATE_INACTIVE = 1<< 0,
    CARLOCK_STATE_ACTIVED,
    CARLOCK_STATE_LOCKED,
    CARLOCK_STATE_UNLOCK,
    CARLOCK_STATE_CHARGELOCK,
    CARLOCK_STATE_ACTIVERM,
} GL20_CARLOCK_STATE_T;

typedef struct
{
        union
        {
            unsigned short int st                : 16;
            struct
            { 
                unsigned short int locked                : 1; //车辆已限扭
                unsigned short int locked_command        : 1; //车辆限速 BY 指令
                unsigned short int locked_charge         : 1;  //车辆在充电时执行了限速，EMS没有此状态，未使用。
                unsigned short int locked_default        : 1;  //防拆锁了车，EMS没有此状态，未使用。
                unsigned short int active                : 1; //车辆远程锁车功能是否激活
                unsigned short int lock_default_active   : 1;  //防拆锁车激活
                unsigned short int engine_disconnect     : 1;  //终端拆除，与发动机未认证通过判定
                unsigned short int limit_speed     : 3;  //限速配置结果
                unsigned short int lock_execut_sts     : 3;  //锁车执行情况
            };
        };
}gl20_carlock_state_t;

typedef struct
{
    uint8_t port;
    union
    {
        uint32_t  msid;
        struct
        {
            uint32_t  id  : 29;  
            uint32_t  esi : 1;//resever
            uint32_t  brs : 1;//CAN FD 使能标识
            uint32_t  edl : 1; //扩展帧标识
        };
    };
    uint8_t size;
    uint8_t  da08[8];
    unsigned repeat;
    unsigned cycle;

}gl20_carlock_canpdu_t;

typedef struct
{

    uint8_t repeat;
    uint16_t cycle;
    unsigned timeout;
    void (*done)(unsigned char errn,void *msg);        // 
    gl20_carlock_canpdu_t pdu;

}gl20_carlock_cantx_t;


/* 锁车相关数据类型 */
typedef struct
{
    CARLOCK_VEHICLE_TYPE_T vtype;
    uint8_t cmd;/* 指令类型 */
    uint8_t valid_cmd;/*车辆上电时，缓存的命令  */
    uint8_t step;/* step */
    uint8_t wait_resp;/* 锁车、解锁、充电锁车指令下发成功后，等待下次上电执行锁车 */
    uint8_t wait_resp_cycle_on;//经过3次上电周期仍然没有接收到指令执行结果反馈，则认为执行失败
    gl20_carlock_state_t st;
    uint8_t on;
    /* 当前锁车acksequenceId */
    char       sequenceId[20];
    unsigned timeout;
    unsigned auth_reseq_timer;
    unsigned auth_repeat;
    unsigned on_timer;
    unsigned usr_timer;
    gl20_carlock_cantx_t cantx;
}gl20_carlock_t;



typedef struct
{
    /* 当前锁车acksequenceId */
    char    sequenceId[20];
    uint8_t ack;
    list_t *list;
    list_t  link;
}gl20_carlock_ack_t;


int gl20_carlock_init(void);
gl20_carlock_t* gl20_carlk_get_carlock_ptr(void);
void gl20_carlk_set_vtype(uint8_t value);
void gl20_carlock_set_ack(uint8_t ack,char* sequenceId,uint8_t size);
void gl20_carlock_rec_handle(VehicleParam *p_msg_VehicleParam,MainParam *p_msg_MainParam);
int gl20_carlock_report(gl20_t *gl20);
int gl20_carlock_qcom_msg_decode(uint32_t msgid,
    uint8_t* msg,uint8_t size,uint8_t seq);
int gl20_carlock_timer(void);
void gl20_carlock_cantx(gl20_carlock_t *gl20_carlock);
void gl20_carlock_reset_timer(gl20_carlock_t *gl20_carlock);
void gl20_carlock_ack_ack_pack(void);
void gl20_carlock_ack_timeout_pack(void);
void gl20_carlk_set_wait_resp(uint8_t cmd,uint8_t wait_times);
void gl20_carlk_save_sequenceId(char *sequenceId,uint8_t size);

#endif

