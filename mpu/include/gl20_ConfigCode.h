#ifndef __GL20_CONFIGCODE_H__
#define __GL20_CONFIGCODE_H__

#include "gl_fun_config.h"
  
#define FUNC_VEHTYPE_MIN_ID  0x80
#define FUNC_VEHTYPE_VE21_MIN_ID  0x85
// typedef enum
// {   
//     FUNC_VEHTYPE_G3_P2_METH_HC31_4H4A = FUNC_VEHTYPE_MIN_ID,  //G3_甲醇P2
//     FUNC_VEHTYPE_G3_FUEL_EXTEN_HC31_4H4B,  //G3_增程后背换电  HC31-4H4B
//     FUNC_VEHTYPE_G3_EV_EXCH_HC31_4E4B , //G3_纯电换电基础款  HC31-4E4B 
//     FUNC_VEHTYPE_G3_EV_CHRG_HC31_4E4A,  //G3_纯电充电1           HC31-4E4A
//     FUNC_VEHTYPE_G3_METH_EXTEN_HC31F,     //甲醇增程(非换电)        HC31E/F/G
//     FUNC_VEHTYPE_VE21_L4_EV = FUNC_VEHTYPE_VE21_MIN_ID,
//     FUNC_VEHTYPE_G3_METH_DRIVER_HC31H = 0x88,   //G3_甲醇直驱HC31H
//     FUNC_VEHTYPE_G3_METH_EXTEN_CHRG_HC31E = 0x89,   //G3_甲醇增程充电_HC31E_四电机
//     FUNC_VEHTYPE_MAX_ID,
// }FunConfig_VehType_enum;


typedef struct funconfig_dbc
{
    FunConfig_VehType_enum index;
    const char name[64];
}
FUNCONFIG_DBC_T;

typedef enum
{
    MPU_NOT_CMD = 0,
    MPU_CMD_CFG,                     // 配置字
    MPU_CMD_VIN,                     // VIN   
    MPU_CMD_BLESDK,                  // 蓝牙SDK
    MPU_CMD_RMT,                     // 远控
    MPU_CMD_CANTX,                   // CANTX
    MPU_CHARG_VOL_SET,               //低电压报警阈值   
    MPU_CAN_SET,                     // 设置CAN通信
    MPU_SK128_SET,                   // 设置SK128码
    MPU_OTA_SET_RTC_ALARM ,           // 设置OTA 定时唤醒闹钟
    MPU_OTA_WAKE,                     // 设置OTA唤醒 
    MPU_THEFT_SET_RTC_ALARM ,         // 设置拖车定时唤醒闹钟
    MPU_VEHICLE_SEARCH,              //远程查询
    MPU_OTA_KL15,                    //设置OTA KL15 ON
    MPU_LOCATION_SERICES_EN,         //定位服务使能
    MPU_CMD_MSISDN,
    MPU_CMD_RENT_BATT,
    MPU_CMD_CARLOCK,                 //锁车
    MPU_INTECHARG_VOL_SET,           //智能补电阈值
    MPU_VDCU_VLAN_MIRROR,            // VDCU全量数据采集镜像转发的开关
    MPU_REMOTE_DIAG_AUTH_REQ,           //远程诊断授权请求
    MPU_REMOTE_DIAG_RESULT,             //远程诊断结果
    MPU_REMOTE_DIAG_DISPINFO,           //远程诊断显示信息预留
    MPU_CMD_MAX,
}MPU_CMD_TYPE_ENUM;

// typedef enum
// {
//     VEH_ENERGY_TYPE_NONE= 0,
//     VEH_ENERGY_TYPE_GAS,                     // 汽油
//     VEH_ENERGY_TYPE_DIESELOIL,               // 柴油
//     VEH_ENERGY_TYPE_EV,                      // 纯电
//     VEH_ENERGY_TYPE_EXEV,                    // 预留
//     VEH_ENERGY_TYPE_METH,                    // 甲醇
//     VEH_ENERGY_TYPE_LNG,                     // LNG
//     VEH_ENERGY_TYPE_H2,                  
//     VEH_ENERGY_TYPE_MAX,
// }VEH_ENERGY_TYPE_ENUM;


typedef enum
{
  SYNC_INIT  = 0,
  SYNC_OK,
  SYNC_STRCHGE,
  SYNC_HEXCHGE,
  SYNC_PARCHGE,
}sync_type;

#define VE21_CARLK_ON_MSGID         0x162
#define G3_CARLK_ON_MSGID         0x367

extern void Synchronize_messages_configbyte(void );
extern void Synchronize_messages_configbyte_once(uint8_t synctype);  
extern void Synchronize_messages_vincode(void);
extern void Synchronize_messages_rechargevol(void );
extern void Synchronize_messages_intechargvol(void);
extern void Synchronize_messages_reset(void );
extern void Synchronize_messages_eskcode(void );
extern void Synchronize_messages_proc(void );
extern int  gl20_digital_key_generate(int32_t intval, char *stringval, int boolval);
extern int  get_digital_key_status(unsigned char *val, unsigned int *len);
extern int gl20_digital_key_replace(int32_t intval, char *stringval, int boolval);
extern int gl20_dk_proximity_unlock(int32_t intval, char *stringval, int boolval);
extern int gl20_dk_left_lock(int32_t intval, char *stringval, int boolval);
extern int str2hex(char *input, int input_len, unsigned char *output, int max_len);
extern int hex2str(unsigned   char *input, int input_len, char *output, int max_len);
extern int funconfig_find_index(unsigned vehicle_type);


#endif






