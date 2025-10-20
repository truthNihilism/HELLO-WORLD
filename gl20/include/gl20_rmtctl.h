#ifndef __GL20_RMTCTL_H__
#define __GL20_RMTCTL_H__

#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include <stdint.h>
#include "gl20_data.h"


#define UnixSec_2000_RMT  946656000
#define ACKMSG_MAX   3
// 远控相关指令
typedef enum{
    RMT_FUNC_ID_AUTHEN    = 1,  // 鉴权认证 
    RMT_FUNC_ID_CAR_FIND,       // 寻车鸣笛闪灯
    RMT_FUNC_ID_UNLOCK,         // 解锁
    RMT_FUNC_ID_LOCK,           // 闭锁
    RMT_FUNC_ID_POWERON,        // 电源ON档 5
    RMT_FUNC_ID_POWEROFF,       // 电源OFF档
    RMT_FUNC_ID_AIRON,          // 开启空调
    RMT_FUNC_ID_AIROFF,         // 关闭空调
    RMT_FUNC_ID_DEFOSTON,       // 开启一键除霜
    RMT_FUNC_ID_DEFOSTOFF,      // 关闭一键除霜 10
    RMT_FUNC_ID_AIRCLEANON,     // 开启空调净化
    RMT_FUNC_ID_AIRCLEANOFF,    // 关闭空调净化
    RMT_FUNC_ID_SEATVENTON,     // 开启座椅通风
    RMT_FUNC_ID_SEATVENTOFF,    // 关闭座椅通风
    RMT_FUNC_ID_SEATHEATON,     // 开启座椅加热 15
    RMT_FUNC_ID_SEATHEATOFF,    // 关闭座椅加热
    RMT_FUNC_ID_CARPREON,       // 开启一键备车
    RMT_FUNC_ID_CARPREOFF,      // 取消一键备车
    RMT_FUNC_ID_VEHICLE_SEARCH, //车辆信息主动查询
    RMT_FUNC_ID_TRIGGER_STATU,  //车辆信息触发上报 20
    RMT_FUNC_ID_YYCHARGE,       // 预约充电
    RMT_FUNC_ID_QXCHARGE,       // 取消预约充电 20
    RMT_FUNC_ID_CHARGEON,       // 充电开始
    RMT_FUNC_ID_CHARGEOFF,      // 充电结束
    RMT_FUNC_ID_DIS_POWON,      // 禁止上高压 
    RMT_FUNC_ID_EN_POWON,       // 使能上高压
    RMT_FUNC_ID_CAR_FLASHLIGHT, // 闪灯寻车
    RMT_FUNC_ID_RMTON,

    //ChengDu LYNK 
    //上装控制
    RMT_FUNC_ID_CARGO_UP,        //货箱举升
    RMT_FUNC_ID_CARGO_DOWN,      //货箱降下
    RMT_FUNC_ID_EME_STOP_CMD,    //急停指令
    RMT_FUNC_ID_SING_DOOR_OPEN,  //单动开门
    RMT_FUNC_ID_SING_DOOR_CLOSE, //单动关门
    //智驾控制
    RMT_FUNC_ID_TEMP_STOP,       //临时停车
    RMT_FUNC_ID_EME_STOP_CAR,    //紧急停车   
    RMT_FUNC_ID_RESUME_DRV,      //恢复行驶
    RMT_FUNC_ID_REQ_MOVE,        //请求移动    
    RMT_FUNC_ID_TASK_CMD,         //任务指令
    RMT_FUNC_ID_POWER_DELAY,    //引擎延时请求
    RMT_FUNC_ID_WINDOW_OPEN,         //开窗  
    RMT_FUNC_ID_WINDOW_CLOSE,        //关窗
    RMT_FUNC_ID_MAX, 
}rmtctl_command_Func_Id;  // 远控功能ID


// 远控命令索引
typedef enum{
    COMMANDID_CAR_FIND = 0,     // 寻车
    COMMANDID_UNLOCK,           // 解锁
    COMMANDID_LOCK,             // 闭锁
    COMMANDID_POWERON,          // 电源ON档
    COMMANDID_POWEROFF,         // 电源OFF档
    COMMANDID_AIRON,            // 开启空调
    COMMANDID_AIROFF,           // 关闭空调
    COMMANDID_DEFOSTON,         // 开启一键除霜
    COMMANDID_ID_DEFOSTOFF,     // 关闭一键除霜
    COMMANDID_AIRCLEANON,       // 开启空调净化
    COMMANDID_AIRCLEANOFF,      // 关闭空调净化
    COMMANDID_SEATVENTON,       // 开启座椅通风
    COMMANDID_SEATVENTOFF,      // 关闭座椅通风
    COMMANDID_SEATHEATON,       // 开启座椅加热
    COMMANDID_SEATHEATOFF,      // 关闭座椅加热
    COMMANDID_CARPREON,         // 开启一键备车
    COMMANDID_CARPREOFF,        // 取消一键备车
    COMMANDID_YYCHARGE,         // 预约充电
    COMMANDID_QXCHARGE,         // 取消预约充电
    COMMANDID_CHARGEON,         // 充电开始
    COMMANDID_CHARGEOFF,        // 充电结束
    COMMANDID_DIS_POWON,        // 禁止上高压
    COMMANDID_EN_POWON,         // 使能上高压
    COMMANDID_EN_FLASHLIGHT,    // 闪灯寻车

    COMMANDID_CARGO_UP,         //货箱举升
    COMMANDID_CARGO_DOWN,      //货箱降下
    COMMANDID_EME_STOP_CMD,    //急停指令
    COMMANDID_SING_DOOR_OPEN,  //单动开门
    COMMANDID_SING_DOOR_CLOSE, //单动关门
    COMMANDID_TEMP_STOP,       //临时停车
    COMMANDID_EME_STOP_CAR,    //紧急停车  
    COMMANDID_RESUME_DRV,      //恢复行驶
    COMMANDID_REQ_MOVE,        //请求移动
    COMMANDID_TASK_CMD,         //任务指令
    COMMANDID_MAX, 
}rmtctl_command_Id;             // 远控命令ID
// 需要注意的是这些ID并不和rmtctl_cmds结构体一一匹配，建议别直接用，需要做匹配操作。


typedef struct 
{ 
    uint8_t  sender;                     // 发送者
    uint8_t  flow_id;                    // 流水ID
    uint8_t  code;                       // 远控指令代码
    uint8_t  size;                       // 远控数据大小
    uint8_t  buf[40];                    // 远控数据缓存
    uint8_t  subfunc_flag;               // 子功能
}st_rmt_cmd_type;



typedef struct 
{
    uint8_t code;              // 远控指令代码
    uint8_t result;            //0 :成功 1：失败
    uint8_t errcode;           
}st_rmt_cmd_respone_msg_type;


typedef long long int timervar_t;
typedef struct 
{ 
    uint8_t sender;              // 发送者
    uint8_t flow_id;             // 流水ID
    timervar_t time_stamp;         // 结果产生时间
    timervar_t live_time;          // 存活时间
    union{
        uint8_t buf[32];         // 远控数据缓存
        st_rmt_cmd_respone_msg_type reply;
    };
}st_rmt_cmd_reply;



typedef struct{
    uint16_t duration;   // 持续时间 单位:s
    uint8_t  temper;     // 温度
    uint8_t  level;      // 目标等级
    uint16_t pm25_val;   // PM2.5
    uint8_t  position;   // 位置
    uint8_t  target;     // 目标
    uint64_t schedutime; // 预约时间
    uint8_t  repeat;     // 重复执行

    //chengdu LYNK
    uint8_t  movetype;    //请求移动type
    uint8_t  taskType;    //任务指令type
    uint8_t  startID;     //起始区域的编号
    uint8_t  endID;       //目的区域的编号
    uint16_t heading;     //航向角
    int32_t  longitude;   //任务指令目的地经度
    int32_t  latitude;    //任务指令目的地纬度
}Commandparam_Type;


typedef struct _rmtctl_cmd_param_t
{
    Commandparam_Type commonparam;
    uint8_t paramLen; 
} rmtctl_cmd_param;


typedef enum
{
    RMTCTL_IDLE = 0,             /* 该命令空闲 */
    RMTCTL_SEND_SCHEDCMD_TO_MCU, /* 发送预约命令至MCU */
    RMTCTL_SCHEDULE_PROGRESS,    /* 预约中-存在EMMC */  
	RMTCTL_SEND_CTRLCMD_TO_MCU,  /* TBOX 发送控制命令至MCU */
    RMTCTL_CTRLCMD_EXECUTING,    /* TBOX 控制命令执行中 */
    RMTCTL_TERMINATE_PROGRESS,   /* TBOX命令终止进程 */
    RMTCTL_STAT_MAX,             /* TBOX 状态 */
}rmtctl_command_stat;



typedef enum
{
    RMTCTL_ACKINIT = 0,         /* ACK初始化 */
    RMTCTL_WAITACK,             /* 等待ACK */
    RMTCTL_ACKRCV,              /* 收到ACK */
    RMTCTL_ACK_MAX,             /* ACK应答   */
}rmtctl_ack_stat;



#define RMTCTL_SEQUENCEID_LEN (30)
#define RMTCTL_NAME_LEN (32)
#define RMTCTL_TOPIC_LEN (128)


typedef struct _rmtctl_commmand_param_t
{
    VehicleParam_ServiceId serviceid;   //表示车辆参数服务id
    VehicleParam_CommandType commandtype; //表示车辆参数相关的命令类型
    char pubtopic[RMTCTL_TOPIC_LEN]; //topic
}
rmtctl_command_param;


typedef struct _rmtctl_ack_msg_t
{
    uint8_t  flow_id;
    uint8_t  comd_id;
    uint8_t  stat;
    uint64_t times;
    uint8_t  ackres;
    uint8_t  errcode;
}rmtctl_ack_msg_t;


typedef struct _rmtctl_command_ack_t
{
    char sequenceId[RMTCTL_SEQUENCEID_LEN];
    rmtctl_command_param  param;
    VehicleParam_Result   result;
    rmtctl_ack_msg_t  ackmsg[ACKMSG_MAX];
    int32_t  errorCode; 
    uint8_t  ackcnt;
    uint8_t  rcvcnt;
    uint8_t  scheduexecust;
}rmtctl_command_ack;


typedef int (*rmtctl_command_func)(VehicleParam_CommandParam*, rmtctl_command_stat*, rmtctl_command_ack*);

typedef struct rmtctl_comm_cmd_t
{    
    rmtctl_command_stat state;
    uint8_t command_name[RMTCTL_NAME_LEN];
    VehicleParam_ServiceId serviceid;;
    VehicleParam_CommandType commandtype;
    char pubtopic[RMTCTL_TOPIC_LEN];
    rmtctl_command_func   rmtctl_handle;
    rmtctl_command_ack    *rmtctl_ack;
}
Rmtctl_Comm_Cmd;



extern int rmtctl_command_param_init(void);
extern int gl20_rmtctl_rec_handle(gl20_t *gl20, MainParam *msg_mainparam,  VehicleParam *msg_vehicle);
extern int rmtctl_mainfunc_proc(void);
extern int shell_scheduleCar_cancel(void);
extern int shell_scheduleChr_cancel(void);
extern int rmtctl_commandparam_analysis(uint8_t parameters_count, VehicleParam_Parameter *parameter, rmtctl_cmd_param *rmtctlpar);
extern int rmtctl_command_send_handle(rmtctl_command_Func_Id   command_id, rmtctl_cmd_param   command_param, rmtctl_command_ack   *command_ack);

#endif
