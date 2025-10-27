#ifndef __FUN_CONFIG_H__
#define __FUN_CONFIG_H__

#include "shell.h"
#include <stdbool.h>
#include <inttypes.h>


enum
{
    CAN_PORT0 = 0,
    CAN_PORT1 ,
    CAN_PORT2 ,
    CAN_PORT3 ,
};
enum
{
    CAN_DIAG_CHANNEL_NONE = 0,
    CAN_DIAG_CHANN_FIRST ,
};
enum
{
    CANFD_DIAG_CHANNEL_NONE = 0,
    CANFD_DIAG_CHANN_FIRST ,
};
enum
{
    ETHER_DIAG_CHANNEL_NONE = 0,
    ETHER_DIAG_CHANN_FIRST ,
};
enum
{
    BT_KEY_NOT_CONFIGURED = 0,
    BT_KEY_CONFIGURED ,
};
enum
{
    SEAT_VENTILATION_NOT_CONFIGURED = 0,
    SEAT_VENTILATION_MAIN_CONFIGURED = 1 << 0,
    SEAT_VENTILATION_VICE_CONFIGURED = 1 << 1,
};
enum
{
    SEAT_HEAT_NOT_CONFIGURED = 0,
    SEAT_HEAT_MAIN_CONFIGURED = 1 << 0,
    SEAT_HEAT_VICE_CONFIGURED = 1 << 1,
};
#define FUNCTION_CONFIG_HEX_LEN8    (8)
#define FUNCTION_CONFIG_HEX_LEN16   (16)
#define FUNCTION_CONFIG_HEX_LEN     FUNCTION_CONFIG_HEX_LEN16
#define FUNCTION_CONFIG_STR_LEN     (FUNCTION_CONFIG_HEX_LEN<<1)

#define FUNC_CONFIG_VOLT_12V  0x01
#define FUNC_CONFIG_VOLT_24V  0x02

#define FUNC_CONFIG_ECALL     0x01
#define FUNC_CONFIG_ECALL_NO  0x00


#define CFG_FILE_NAME_L5     "L5_0X32"  //cartype1
#define CFG_FILE_NAME_P4     "P4_0X33"  //cartype2

typedef enum
{   
    FUNC_VEHTYPE_L5 = 0x32,
    FUNC_VEHTYPE_P4 = 0x33
}FunConfig_VehType_enum;

typedef enum
{   
    HARDWARE_TYPE_L5 = 0x32,
    HARDWARE_TYPE_P4 = 0x33,
    HARDWARE_TYPE_MAX,
}Hareware_Type_enum;
#define HARDWARE_TYPE_FIRST HARDWARE_TYPE_L5

typedef enum
{
    CAN_BC_L5 = 1 << 0,
    CAN_BC_P4 = 1 << 1,
}FunConfig_CAN_BC_TYPE_enum;

typedef enum
{   
    FUNC_VEHTYPE_REMOTE_CTRL_L5 = 0,
    FUNC_VEHTYPE_REMOTE_CTRL_P4,
    FUNC_VEHTYPE_REMOTE_CTRL_NULL = 0xff,
}FunConfig_REMOTE_CTRL_TYPE_enum;



#define LR0X_ECALL_FUNC_ENABLE 1

enum
{
  Not_used  = 0,
  Disable,
  Enable,
  EnableMain,
};

enum
{
  DRI_BEHVIOR_UNKNOWN = 0,    //DRI_BEHVIOR_NONE
  DRI_BEHVIOR_L5,
  DRI_BEHVIOR_P4,
};

enum
{
  UDS_DIAG_PLAT_L5  = 0,
  UDS_DIAG_PLAT_P4,
};

enum
{
  CARLOCK_VERSION_FT01 = 01,
  CARLOCK_VERSION_FT02 = 02,
};

enum
{
  HEX_TYPE  = 0,
  STR_TYPE,
};

enum
{
  SYS_VOLTAGE_NONE  = 0,
  SYS_VOLTAGE_12V,
  SYS_VOLTAGE_24V,
};

enum
{
    ECALL_TYPE_CHN = 0,                     //CHINA
    ECALL_TYPE_EU,                          //欧盟
};


#define CARLK_ON_MSGID_L5               0           //TODO
#define CARLK_ON_MSGID_P4               0           //TODO

#define CARLOCK_VERSION_L5  CARLOCK_VERSION_FT01    //TODO
#define CARLOCK_VERSION_P4  CARLOCK_VERSION_FT02    //TODO

typedef enum
{
    VEH_GB32960_WARN_VER_NONE = 0,                  // 使用存量车优化策略上报3级告警
    VEH_GB32960_WARN_VER_01,                        // 使用最高报警等级上报
}VEH_GB32960_WARN_VER_ENUM;

typedef enum
{
    VEH_ENERGY_TYPE_NONE= 0,
    VEH_ENERGY_TYPE_GAS,                            // 汽油
    VEH_ENERGY_TYPE_DIESELOIL,                      // 柴油
    VEH_ENERGY_TYPE_EV,                             // 纯电
    VEH_ENERGY_TYPE_EXEV,                           // 增程(汽油增程，单平台32960)
    VEH_ENERGY_TYPE_METH,                           // 甲醇
    VEH_ENERGY_TYPE_LNG,                            // LNG
    VEH_ENERGY_TYPE_FCEV_H2,                        // 氢燃料
    VEH_ENERGY_TYPE_METH_EXEV,                      // 甲醇P2、甲醇增程，双平台
    VEH_ENERGY_TYPE_DIESELOIL_EXEV,                 // 柴油增程、柴油混动，双平台
    VEH_ENERGY_TYPE_LNG_EXEV,                       // 天燃气增程、天燃气混动，双平台
    VEH_ENERGY_TYPE_MAX,
}VEH_ENERGY_TYPE_ENUM;


typedef enum
{   
    FUNC_VEHENGRY_TYPE = 0,
    FUNC_SYS_VOLTAGE,
    FUNC_DIAG_ADDR_TYPE,
    FUNC_GPS_SWITCH,
    FUNC_SOFT_UPDATE_OTA,
    FUNC_REMOTE_DIAG_DTC, //5
    FUNC_RMTCTL_SWITCH,
    FUNC_WIFI_SWITCH,
    FUNC_NET_CONNECT_SWITCH,
    FUNC_XCALL_SWITCH,
    FUNC_DOORLOCK_SWITCH, //10 
    FUNC_RMTCTL_FINDCAR_SWITCH,
    FUNC_RMTCTL_SUNROOF_SWITCH,
    FUNC_RMTCTL_WINSUP_SWITCH,
    FUNC_RMTCTL_POWER_SWITCH,
    FUNC_RMTCTL_AC_SWITCH, //15
    FUNC_AIR_CLEAN_SWITCH,
    FUNC_SEAT_HEAT_SWITCH,
    FUNC_CAN_TIMESTAMP_SWITCH,
    FUNC_CAN_GPS_SWITCH,  //20
    FUNC_CAN_VIN_SWITCH, 
    FUNC_ADAS_SWITCH,
    FUNC_BLEKEY_SWITCH,
    FUNC_LOCK_TYPE,
    FUNC_OTA_INTERACTION_TYPE,
    FUNC_MMIIPK, //25 
    FUNC_MMIIPK_OTA,
    FUNC_VEHICLE_TYPE,
    FUNC_SEAT_VENT_SWITCH,
    FUNC_SMS_PUSH_ALARM, //30
    FUNC_TPMS,
    FUNC_ECALL_SWITCH,
    FUNC_DIGITALKEY_TYPE, 
    FUNC_ETHER_DIAGCHANNEL,
    FUNC_CANFD_DIAGCHANNEL,  //35
    FUNC_CAN_DIAGCHANNEL, 
    FUNC_MAX_ID,
}FunConfig_Id_enum;

typedef enum
{
    ONE_BUTTTON = 1,
    DOUBLE_BUTTON,
}key_type_e;


/* Type definition function message */
typedef struct
{
    uint8_t MsgData_Hex[FUNCTION_CONFIG_HEX_LEN];
    uint8_t MsgData_Str[FUNCTION_CONFIG_STR_LEN+1];
    uint8_t  veh_info_index;
} FUN_CONFIG_INFO_MSG;

typedef enum
{   
    /***************Please do not arbitrarily adjust the order of the following enumeration statements.
     *  Please seek approval from the project team and synchronize them with various business processes**********************/

    /************不要乱动此枚举声明的顺序，如有需求请向项目组审批，并同步到各个项目组*****************/
    VEH_FUNC_INFO_INDEX = 0,
    VEH_FUNC_INFO_CFGFILENAME,
    VEH_FUNC_INFO_GPS_TYPE,
    VEH_FUNC_INFO_REMOTE_TYPE,
    VEH_FUNC_INFO_DRI_BEHVIOR,
    VEH_FUNC_INFO_INTECHARGE,
    VEH_FUNC_INFO_LIFETIMECHK,
    VEH_FUNC_INFO_SOCTIMEOUT,
    VEH_FUNC_INFO_CARLOCK_ON_MSGID,
    VEH_FUNC_INFO_CARLOCK_AUTH_MSGID,
    VEH_FUNC_INFO_CARLOCK_CTRL_MSGID,
    VEH_FUNC_INFO_CARLOCK_RESP_MSGID,
    VEH_FUNC_INFO_CARLOCK_PMSLOCKRESP_MSGID,
    VEH_FUNC_INFO_CARLOCK_PMSLOCKINFOR_MSGID,
    VEH_FUNC_INFO_CARLOCK_VERSION,
    VEH_FUNC_INFO_CARLOCK_PORT,
    VEH_FUNC_INFO_UDS_DIAG_PLAT,
    VEH_FUNC_INFO_BUSOFF_ID,
    VEH_FUNC_INFO_CAN_BC_TYPE,
    VEH_FUNC_INFO_PEPS_CHGL_ID,
    VEH_FUNC_INFO_LIN_NUM,
    VEH_FUNC_INFO_GB32960_WARN_VER,
    VEH_FUNC_INFO_ECALL_CE,
    VEH_FUNC_INFO_IMU,
    VEH_FUNC_INFO_CARLOCK_CHG_MSGID,
    VEH_FUNC_INFO_WIFI,
    VEH_FUNC_INFO_TTS,
    VEH_FUNC_INFO_SE_SFX,
    VEH_FUNC_INFO_IDS_ALERT_MSGID,
}VEH_FUNC_INFO_ENUM;


typedef struct _FUNCONFIG_VEHTYPE_FUNC_T
{
	FunConfig_VehType_enum index;
    const char cfgfile_name[64];
	unsigned char dhu_gps_func;
    unsigned char can_bc_type;
    unsigned char can_nm_port;
    union
    {
        unsigned  can_nm_id ;
        struct
        {
            unsigned  id  : 29;  
            unsigned  esi : 1;//resever
            unsigned  brs : 1;//CAN FD 使能标识
            unsigned  edl : 1; //扩展帧标识
        };
    };
    unsigned int can_nm_max;
    unsigned int can_nm_min;
    unsigned int can_busoff_id;
    unsigned char remote_func_type;  //远控方案
	unsigned ble_auth_pduid;
    unsigned char dri_behvior; 
	unsigned intecharge_msgid;  //智能补电功能
    bool lifetimechk;
    bool SOCTimeout;
    bool wifi_en;
    bool phy_en;
    bool imu_en;
    unsigned carlock_on_msgid;
    unsigned carlock_auth_msgid;
    unsigned carlock_ctrl_msgid;
	unsigned carlock_chg_msgid;
    unsigned carlock_resp_msgid;
    unsigned carlock_pmslockResp_msgid;
    unsigned carlock_pmslockInfor_msgid;
    unsigned char carlock_version;
    unsigned char carlock_port;
    unsigned char uds_diag_plat;
    unsigned peps_chgl_id;
    unsigned char lin_num;
    unsigned char gb32960_warn_ver;
    unsigned char ecall_ce;
	unsigned char xcall_key_type;
    int tts_canid;
    const char SE_SFX[3];
    unsigned ids_alert_msgid;
}FUNCONFIG_VEHTYPE_FUNC_T;

extern int ConfigCode_Init(char *configcode);
extern int get_config_veh_func_info(VEH_FUNC_INFO_ENUM id,void *func_info,unsigned len);
extern uint8_t get_funconfig_value(FunConfig_Id_enum id);
extern uint8_t set_funconfig_value(FunConfig_Id_enum id, uint8_t setval);
extern int funconfig_data_set(uint8_t type, uint8_t *funconfig, uint8_t len);
extern int funconfig_data_get(uint8_t type, uint8_t *data, uint8_t len);


EX_DECLARE_SHCMD(funconfig_dump);

#endif

