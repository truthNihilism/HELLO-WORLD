#ifndef __BLE_KEY_H__
#define __BLE_KEY_H__

#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include <stdint.h>
#include "gl20_data.h"


#define Digital_Key_MAX_LEN    (1024)



typedef struct 
{
    uint16_t cmd;
    uint16_t buflen; 
    uint8_t  buf[Digital_Key_MAX_LEN];
}st_BLESDK_Command_Type;


enum{
    SDK_CMD_PRODUCECAN = 0,       // 产线罐装
    SDK_CMD_REMOTECAN,            // 远程罐装
    SDK_CMD_SETCAN_SETACTIVE,     // 设置罐装状态：已罐装
    SDK_CMD_SETCAN_SETDEACTIVE,   // 设置罐装状态：未罐装
    SDK_CMD_GETCANSTS,            // 获取罐装状态
    SDK_CMD_SALECHANGEPART,       // 售后换件
    SDK_CMD_TSP_RESPONSE_DATA,    // 接收服务器响应数据/密钥更新
    SDK_CMD_UDS_READ_CAN_DATA,    // UDS读取罐装数据
    SDK_CMD_BLE_DOORLCOK_CFG,     // 无感闭锁配置项
    SDK_CMD_BLE_DOORUNLCOK_CFG,   // 无感解锁配置项
};

typedef struct
{
    uint32_t result;
    uint16_t cmd;
    uint16_t outdatalen;
    uint8_t  outdata[512];
}GenData_OutParam;



/*BLE应答*/
enum{
    SDK_NO_CMD = 0,
    SDK_Iwall_RptTspData,         //上报数据
    SDK_Iwall_ParseTspData,       //上报结果
    SDK_Iwall_GenReqFillingData,  //灌装数据
    //SDK_Iwall_GenReqVechicleKey,
    SDK_Iwall_GetFillingdataStatus,
    SDK_Iwall_SetFillingdataStatus,
    SDK_Iwall_ParseBleData,
    SDK_Iwall_BleCtrl_Reqs,
    SDK_Iwall_SE_GetCOSVersion,
    SDK_Iwall_SE_GetAppVersion,
    SDK_Iwall_SE_SEUpdatePrepare,
    SDK_Iwall_SE_GetWriteAddr,
    SDK_Iwall_SE_UpdateSE,
    SDK_Iwall_RestoreFactory,
};


/*BLE灌装状态*/    
enum{
    SDK_FILLING_KEY_SUCCESS = 0,
    SDK_FILLING_KEY_FAIL,
    SDK_FILLING_FAIL,
    SDK_FILLING_NO,
};

/*KEY_CONF状态*/    
typedef enum{
    NO_REQUEST = 0,
    OFF,
    ON,
    KEY_RESERVE,
}DIGITALKEY_ST;


typedef struct
{
    union
    {
        uint8_t rptflag;
        struct  
        {
            /*BYTE[0]*/
            unsigned char datflag      : 1;      /* 数据上报 bit0*/ 
            unsigned char errflag      : 1;      /* 错误码上报 bit1*/  
            unsigned char reserve      : 6;      /* 保留 bit2~bit7*/ 
        };
    };
    uint32_t errorcode;
    uint32_t rptticks;
    uint64_t rpttimes;
}DIGITAL_KEY_RPT_INFO;


typedef struct
{
    uint16_t outdatalen;
    uint8_t  outdata[Digital_Key_MAX_LEN];
}BLE_DIGITAL_INFO;


typedef struct
{
    union
    {
        uint8_t data;
        struct  
        {
            /*BYTE[0]*/
            unsigned char proximityUnlock  : 1;   /* 靠近解锁 bit0*/ 
            unsigned char leftLock         : 1;   /* 远离闭锁 bit1*/  
            unsigned char reserve          : 6;   /* 保留 bit2~bit7*/ 
        };
    };
    uint8_t leftlock_sync_ok;
    uint8_t proxiunlock_sync_ok;
}DIGITAL_KEY_CONFIG;

extern void gl20_set_digitalkey_rpt_reset(void);
extern void gl20_set_digitalkey_confifg(uint8_t config);
extern uint8_t gl20_get_digitalkey_proxUnlock(void);
extern uint8_t gl20_get_digitalkey_leftlock(void);
extern uint8_t Synchronize_proximity_unlock_mcu(void);
extern uint8_t Synchronize_left_lock_mcu(void);







#endif
