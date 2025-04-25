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
};

#define FUNCTION_CONFIG_HEX_LEN8 (8)
#define FUNCTION_CONFIG_HEX_LEN16 (16)
#define FUNCTION_CONFIG_STR_LEN (32)
#define  FUNCTION_CONFIG_HEX_LEN FUNCTION_CONFIG_HEX_LEN16

#define FUNC_CONFIG_VOLT_12V  0x01
#define FUNC_CONFIG_VOLT_24V  0x02

#define FUNC_CONFIG_ECALL     0x01
#define FUNC_CONFIG_ECALL_NO  0x00
  
#define FUNC_VEHTYPE_MIN_ID  0x80
#define FUNC_VEHTYPE_VE21_MIN_ID  0x85

#define VE21_CARLK_ON_MSGID         0x162
#define G3_CARLK_ON_MSGID         0x367
#define LR0X_CARLK_ON_MSGID         0x98FAB027

typedef enum
{   
    FUNC_VEHTYPE_VE21_L4_EV = FUNC_VEHTYPE_VE21_MIN_ID,
    FUNC_VEHTYPE_L2LE5C_LREV = 0x40,    //LR08 降本
    FUNC_VEHTYPE_LR24_METH_EXTEN = 0x41,
    FUNC_VEHTYPE_LR23_METH_EXTEN = 0x44,
    FUNC_VEHTYPE_N72_EV_H = 0x60,
    FUNC_VEHTYPE_N72_EV_HUILIAN = 0x61,
    FUNC_VEHTYPE_N72_EV_HAIWAI = 0x62,
    FUNC_VEHTYPE_LRVAN_LREV = 0x89,
    FUNC_VEHTYPE_LE25_LREV = 0x8A,
    FUNC_VEHTYPE_VR21_METH_EXTEN = 0x90,
    FUNC_VEHTYPE_MAX_ID,
}FunConfig_VehType_enum;

typedef enum
{
    CAN_BC_L2LE5C = 1 << 1,
    CAN_BC_LR24_LR23 = 1 << 2,
    CAN_BC_N72 = 1 << 3,
    CAN_BC_VR21 = 1 << 4,
    CAN_BC_LE25 = 1 << 5,
}FunConfig_CAN_BC_TYPE_enum;

typedef enum
{   
    FUNC_VEHTYPE_REMOTE_CTRL_G3 = 0,
    FUNC_VEHTYPE_REMOTE_CTRL_VE21,
    FUNC_VEHTYPE_REMOTE_CTRL_LR08,
    FUNC_VEHTYPE_REMOTE_CTRL_LRXX ,
    FUNC_VEHTYPE_REMOTE_CTRL_N72 ,
    FUNC_VEHTYPE_REMOTE_CTRL_VR21 ,
    FUNC_VEHTYPE_REMOTE_CTRL_NULL = 0xff,
}FunConfig_REMOTE_CTRL_TYPE_enum;

#define FUNC_VEHTYPE_ALL_BIT  0x00
#define FUNC_CONFIG_VOLT_12V  0x01
#define FUNC_CONFIG_VOLT_24V  0x02

#define FUNC_CONFIG_BLE_AUTH_ID_G3  0x5E9
#define FUNC_CONFIG_BLE_AUTH_ID_VE21  0x102


#define VE21_CARLK_ON_MSGID         0x162
#define G3_CARLK_ON_MSGID           0x367
#define LR0X_CARLK_ON_MSGID    0x98FAB027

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
  DRI_BEHVIOR_NONE  = 0,
  DRI_BEHVIOR_G3,
  DRI_BEHVIOR_LR0X,
  DRI_BEHVIOR_N72,
};

enum
{
  UDS_DIAG_PLAT_G3  = 0,
  UDS_DIAG_PLAT_LR0X,
  UDS_DIAG_PLAT_N72,
  UDS_DIAG_PLAT_VR21,
};

enum
{
  CARLOCK_VERSION_JL16 = 16,
  CARLOCK_VERSION_JL20 = 20,
  CARLOCK_VERSION_JL22 = 22,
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

enum
{
    LIN_ANT_TYPE_LEFT = 1 << 0,
    LIN_ANT_TYPE_RIGHT = 1 << 1,
    LIN_ANT_TYPE_BEHIND = 1 << 2,
};

typedef enum
{
    VEH_GB32960_WARN_VER_NONE = 0,            //use gleely 使用存量车优化策略上报3级告警
    VEH_GB32960_WARN_VER_01,                     // 使用最高报警等级上报
}VEH_GB32960_WARN_VER_ENUM;

typedef enum
{
    VEH_ENERGY_TYPE_NONE= 0,
    VEH_ENERGY_TYPE_GAS,                     // 汽油
    VEH_ENERGY_TYPE_DIESELOIL,                     // 柴油
    VEH_ENERGY_TYPE_EV,                  // 纯电
    VEH_ENERGY_TYPE_EXEV,                     // 增程(汽油增程，单平台32960)
    VEH_ENERGY_TYPE_METH,                   // 甲醇
    VEH_ENERGY_TYPE_LNG,                   // LNG
    VEH_ENERGY_TYPE_FCEV_H2,                   // 氢燃料
    VEH_ENERGY_TYPE_METH_EXEV,                   // 甲醇P2、甲醇增程，双平台
    VEH_ENERGY_TYPE_LNG_EXEV,                   // 天燃气增程、天燃气混动，双平台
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
    union
    {
         uint8_t MsgData_Hex[FUNCTION_CONFIG_HEX_LEN];
         struct 
         {
             union
            {
                uint8_t MsgData_0_8byte[8];
                struct  
                {
                    /*BYTE[0]*/
                    unsigned char Diag_Addrtype      : 2;      /* 诊断地址类型 bit0~bit1*/ 
                    unsigned char Voltage_type       : 2;      /* 系统供电电压 bit2~bit3*/
                    unsigned char Energy_type        : 4;      /* 能源类型         bit4~bit7*/

                    /*BYTE[1]*/
                    unsigned char All_Rctrol_sta     : 2;      /* 远程控制全功能开关状态              bit0~bit1*/
                    unsigned char DiagRead_dtc       : 2;      /* 远程读取故障功能开关状态 bit2~bit3*/
                    unsigned char Update_ota         : 2;      /* 远程升级T-Box功能开关            bit4~bit5*/
                    unsigned char Remote_Gps_sta     : 2;      /* 远程车辆定位功能开关状态 bit6~bit7*/

                    /*BYTE[2]*/
                    unsigned char AlldoorLock_sta    : 2;      /* 远程控制开闭锁功能开关 bit0~bit1*/
                    unsigned char XCALL_Func_sta     : 2;      /* XCALL功能开关状态 bit2~bit3*/  
                    unsigned char NetConnect_sta     : 2;      /* 网络连接功能开关状态 bit4~bit5*/  
                    unsigned char Wifi_Working_sta   : 2;      /* Wifi功能开关状态 bit6~bit7*/  

                    /*BYTE[3]*/
                    unsigned char PowerStart_sta     : 2;      /* 远程启动功能开关状态 bit0~bit1*/ 
                    unsigned char WindowsUpctrl_sta  : 2;      /* 远程四门玻璃升起开关 bit2~bit3*/  
                    unsigned char SunroofCtrl        : 2;      /* 远程天窗玻璃关闭开关 bit4~bit5*/  
                    unsigned char SearchCarctrl_sta  : 2;      /* 远程寻车功能开关 bit6~bit7*/  

                    /*BYTE[4]*/
                    unsigned char SendTimeStamp      : 2;      /* 通过总线发送时间功能            bit0~bit1*/  
                    unsigned char  Seat_heating      : 2;      /* 座椅加热        bit2~bit3*/ 
                    unsigned char AircleanCtrl_sta   : 2;      /* 远程空气净化器开关 bit4~bit5*/  
                    unsigned char AirContionder_sta  : 2;      /* 远程启动空调功能开关 bit6~bit7*/  

                    /*BYTE[5]*/
                    unsigned char Bluetooth          : 2;      /* 蓝牙钥匙功能       bit0~bit1*/ 
                    unsigned char AdasCtrl           : 2;      /* ADAS功能开关 bit2~bit3*/  
                    unsigned char Vin_broadcast      : 2;      /* 广播VIN功能 bit4~bit5*/  
                    unsigned char Send_Gps           : 2;      /* 通过总线发送位置功能 bit6~bit7*/ 

                    /*BYTE[6]*/
                    unsigned char  MMI_IPK_Ota       : 1;      /* MMI/IPK OTA  bit0*/ 
                    unsigned char  NMI_IPK           : 1;      /* NMI_IPK nit1 */ 
                    unsigned char  Ota_inter         : 2;      /* OTA交互方式 bit2~bit3 */ 
                    unsigned char  LockType          : 4;      /* 锁车功能 bit4~bit7*/ 

                    /*BYTE[7]*/
                    unsigned char  Vehtype           : 8;      /*车型 bit0~bit7*/              
                };
            };
            union 
            {   
                union
                {
                    uint8_t MsgData_Hex_8_16_G3[8];
                    struct  
                    {
                        /*BYTE[8]*/
                        unsigned char  G3_BYTE8_bit1       : 1;        /*保留位*/
                        unsigned char G3_ECALL_Fun_sta     : 1;      /* ECALL功能开关 bit2*/  
                        unsigned char  G3_TPMS_config       : 1;      /* TPMS配置      bit3*/
                        unsigned char  G3_SMS_push_alarm    : 1;      /* 电量、油量低短信推送报警        bit4*/ 
                        unsigned char  G3_Seat_ventilation  : 2;      /* 座椅通风        bit4~bit5*/ 
                        unsigned char  G3_BYTE8_bit67       : 2;      /* 保留位        bit6~bit7*/ 

                        /*BYTE[9]*/
                        unsigned char  G3_Can_DiagChannel   : 1;      /* CAN诊断通道        bit0*/
                        unsigned char  G3_CanFD_DiagChannel : 1;      /* CANFD诊断通道      bit1*/  
                        unsigned char  G3_Ether_DiagChannel : 1;      /* 以太网诊断通道     bit2*/
                        unsigned char  G3_byte9_reserve1    : 1;      /* reserve1       bit3*/ 
                        unsigned char  G3_G3_byte9_reserve2    : 1;      /* reserve2       bit4*/ 
                        unsigned char  G3_DigitalKey_Type   : 3;      /* bit5~bit7*/ 
                                
                        /*BYTE[10~15]*/
                        unsigned char  G3_BYTE_10;                    /*保留位*/
                        unsigned char  G3_BYTE_11;                    /*保留位*/
                        unsigned char  G3_BYTE_12;                    /*保留位*/
                        unsigned char  G3_BYTE_13;                    /*保留位*/
                        unsigned char  G3_BYTE_14;                    /*保留位*/
                        unsigned char  G3_BYTE_15;                    /*保留位*/                     
                    };
                };
                union
                {
                    uint8_t MsgData_Hex_8_16_N72[8];
                    struct  
                    {
                        /*BYTE[8]*/
                        unsigned char  N72_BYTE8_bit1       : 1;        /*保留位*/
                        unsigned char N72_ECALL_Fun_sta     : 1;      /* ECALL功能开关 bit2*/  
                        unsigned char  N72_TPMS_config       : 1;      /* TPMS配置      bit3*/
                        unsigned char  N72_SMS_push_alarm    : 1;      /* 电量、油量低短信推送报警        bit4*/ 
                        unsigned char  N72_Seat_ventilation  : 2;      /* 座椅通风        bit4~bit5*/ 
                        unsigned char  N72_BYTE8_bit67       : 2;      /* 保留位        bit6~bit7*/ 

                        /*BYTE[9]*/
                        unsigned char  N72_byte03_reserve1    : 4;      /* reserve1       bit0-3*/ 
                        unsigned char  N72_GB32960_PLAT   : 1;      /* 国标32960通道        bit4*/
                        unsigned char  N72_Can_DiagChannel   : 1;      /* CAN诊断通道        bit5*/
                        unsigned char  N72_CanFD_DiagChannel : 1;      /* CANFD诊断通道      bit6*/  
                        unsigned char  N72_Ether_DiagChannel : 1;      /* 以太网诊断通道     bit7*/
                                
                        /*BYTE[10~15]*/
                        unsigned char  N72_BYTE_10;                    /*保留位*/
                        unsigned char  N72_BYTE_11;                    /*保留位*/
                        unsigned char  N72_BYTE_12;                    /*保留位*/
                        unsigned char  N72_BYTE_13;                    /*保留位*/
                        unsigned char  N72_BYTE_14;                    /*保留位*/
                        unsigned char  N72_BYTE_15;                    /*保留位*/                     
                    };
                };
            };
            
         };
         
    };
    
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
}FUNCONFIG_VEHTYPE_FUNC_T;





extern int ConfigCode_Init(char *configcode);
extern int get_config_veh_func_info(VEH_FUNC_INFO_ENUM id,void *func_info,unsigned len);
extern uint8_t get_funconfig_value(FunConfig_Id_enum id);
extern uint8_t set_funconfig_value(FunConfig_Id_enum id, uint8_t setval);
extern int funconfig_data_set(uint8_t type, uint8_t *funconfig, uint8_t len);
extern int funconfig_data_get(uint8_t type, uint8_t *data, uint8_t len);


EX_DECLARE_SHCMD(funconfig_dump);

#endif







