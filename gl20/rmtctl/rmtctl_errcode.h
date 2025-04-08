#ifndef __RMTCTL_ERRCODE_H__
#define __RMTCTL_ERRCODE_H__

#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include <stdint.h>


typedef enum
{
    /*MCU端错误码*/
    RMTCTL_FAIL_No_fai_reason = 0,              // 无错误
    RMTCTL_FAIL_Wrong_Command  ,                // 错误命令
    RMTCTL_FAIL_Wrong_Param ,                   // 错误参数
    RMTCTL_FAIL_PEPS_TimeOut,                   // PEPS认证超时
    RMTCTL_FAIL_PEPS_Fail,                      // PEPS认证失败
    RMTCTL_FAIL_PEPS_Response_Fail,             // PEPS响应失败
    RMTCTL_FAIL_PEPS_CMD_Proging,               // PEPS响应有远控指令在执行
    RMTCTL_FAIL_CMD_PROG_Fail,                  // 指令执行失败
    RMTCTL_FAIL_PowerMode_Fail,                 // 电源模式不满足
    RMTCTL_FAIL_DrvDoor_No_Lock,                // 驾驶门未锁
    RMTCTL_FAIL_Door_No_Lock,                   // 门未锁
    RMTCTL_FAIL_RemoteMode_Fail,                // 车辆未处于远程模式
    RMTCTL_FAIL_CMD_PROG_TimeOut,          // 指令执行超时

    /*扩展错误码*/
    RMTCTL_FAIL_RemoteCTRL_DISENABLE,           /*远控功能关闭*/
    RMTCTL_FAIL_SUBFUNCTION_DISEABLE,           /*远控子功能关闭*/
    RMTCTL_FAIL_RemoteCTRL_NOT_SETABLE,         /*远控功能未配置*/  
    RMTCTL_FAIL_MULTIPLE_COMMAND_RECEIVED,      /*多指令接收*/ 
    RMTCTL_FAIL_COMMUNICATION_ERROR,            /*传输命令失败*/
    RMTCTL_FAIL_SIGN_VERIFICCATION_ERROR,       /*验签失败*/
    RMTCTL_FAIL_Engine_Off_Fail,                //远控高压故障
    RMTCTL_FAIL_Engine_No_run , //执行失败，请重试。2028
    RMTCTL_FAIL_CMD_PROG_CLOSE, //远程控制失败：业务已关闭 2080
    RMTCTL_FAIL_YY_FINISH = 0xFF,    // 预约成功
    RMTCTL_FAIL_MAX,
    #if 0
    RMTCTL_FAIL_No_fai_reason = 0x00,
    RMTCTL_FAIL_Wrong_command = 0x01 ,
    RMTCTL_FAIL_Termial_NOTOFF = 0x02, //非OFF档
    RMTCTL_FAIL_Voltage_out_of_range = 0x03,
    RMTCTL_FAIL_TeleOption_not_set = 0x04,
    RMTCTL_FAIL_Speed_Invalid = 0x05,
    RMTCTL_FAIL_Vehicle_is_moving = 0x06,
    RMTCTL_FAIL_Any_door_opened = 0x07,
    RMTCTL_FAIL_Key_in_the_car = 0x08,
    RMTCTL_FAIL_PEPS_not_learnt = 0x09,
    RMTCTL_FAIL_Communication_error = 0x0A,
    RMTCTL_FAIL_Any_door_not_locked = 0x0B,
    RMTCTL_FAIL_Any_window_not_closed = 0x0C,
    RMTCTL_FAIL_Brake_is_pressed = 0x0D,
    RMTCTL_FAIL_ATWS_status_not_armed = 0x0E,
    RMTCTL_FAIL_IGN1_output_failure = 0x0F,
    RMTCTL_FAIL_Starter_output_failure = 0x10,
    RMTCTL_FAIL_SSB_pressed  = 0x12,
    RMTCTL_FAIL_Telematic_authentication_failure = 0x13,
    RMTCTL_FAIL_IMMO_auth_failed = 0x14,
    RMTCTL_FAIL_Starter_output_timer_expired = 0x16,
    RMTCTL_FAIL_Transition_to_normal_power_mode = 0x17,
    RMTCTL_FAIL_Remote_engine_off_request = 0x18, 
    RMTCTL_FAIL_Reset_caused_quiting = 0x19,
    RMTCTL_FAIL_Engine_ePT_forbid_not_support = 0x1A,
    RMTCTL_FAIL_Multiple_command_received = 0x1B,
    RMTCTL_FAIL_hood_is_open = 0x1D,
    RMTCTL_FAIL_Trunk_open = 0x1E,
    RMTCTL_FAIL_Engine_ePT_not_run = 0x1F,
    RMTCTL_FAIL_ATWS_Ststus_is_alarm = 0x21,
    RMTCTL_FAIL_No_Valid_fob_found = 0x22,
    RMTCTL_FAIL_GearPosition_is_not_PN = 0x23,
    RMTCTL_FAIL_Any_door_not_unlocked = 0x24,
    RMTCTL_FAIL_Exceed_Maximum_engine_ePT_start_time = 0x25,
    RMTCTL_FAIL_OBC_connection_is_on = 0x26,
    RMTCTL_FAIL_Exceed_Maximum_engine_ePT_start_retry = 0x27,
    RMTCTL_FAIL_Remote_Engine_ePT_Start_is_already_in_working = 0x28,
    RMTCTL_FAIL_Trunk_open_failure = 0x29,
    RMTCTL_FAIL_Window_open_failed = 0x2A,
    RMTCTL_FAIL_ESCL_auth_fail = 0x2B,   
    RMTCTL_FAIL_ESCL_unlock_fail = 0x2C,  
    RMTCTL_FAIL_Smart_Access_Start_Option_not_set = 0x2D,

    RMTCTL_FAIL_SEND = 0x31,
    RMTCTL_FAIL_NO_EXP_VAL = 0x32,
    RMTCTL_FAIL_EXP_ERROR_VAL = 0x33,
 

    //RMTCTL_FAIL_AUTH = 0x32,
    //RMTCTL_FAIL_PRE_NOT_MET = 0x33,
    #endif
   
}RMTCTL_FAIL_ERROR_CODE;



typedef struct _rmtctl_fail_code
{
    RMTCTL_FAIL_ERROR_CODE index;
    int32_t errcode;
    char errmsg[128];
}rmtctl_fail_code;

extern rmtctl_fail_code rmtctl_fail_code_TAB[];


#endif
