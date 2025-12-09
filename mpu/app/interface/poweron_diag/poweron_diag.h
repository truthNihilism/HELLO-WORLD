#ifndef __POWEROB_DIAG_H_
#define __POWEROB_DIAG_H_

#define N_AR_TIMEOUT            0x01
#define N_CR_TIMEOUT            0x03
#define APP_TIMEOUT             0x24
#define DATA_MAX                1024
#define DIAG_RETRY_MAX          3

typedef enum
{
    DIAG_UDS_PROC_ERROR         = 0x00, //error in diagnose process
    DIAG_TIMEOUT                = 0x00,
    DIAG_DTC_NIMIETY            = 0x01, //DTC number too many
    DIAG_DATA_LENGTH_ERRO       = 0x02, //response length error
    DIAG_UDS_NORAML             = 0x10, //normal
} DIAG_ERROR_TABLE;

typedef enum
{
    NRC_ECU_ACK_TIMEOUT             = 0x00, // 终端未请求到应答反馈此值，非实际读取值（超时150ms，应答此否定响应项）
    NRC_ECU_DTC_TO_MANY             = 0x01, // 故障码数量过多
    NRC_ECU_DATA_INCONPLETE         = 0x02, // 数据不全（多帧报文未接收全）
    NRC_BUS_BUSY                  	= 0x03, // 在执行其他命令，当前命令未执行
    NRC_CAR_CONDITION_NO_SUPPORT  	= 0x04, // 车辆条件不满足
    NRC_OTHER                     	= 0x10, // 当否定响应码不属于本表格任意一项时，上报此项
    NRC_SUBFUNCTION_NOT_SUPPORT     = 0x12, // 子功能不支持
    NRC_INCORRECT_MESSAGE_LENGTH    = 0x13, // 报文长度错误或者格式非法\报文长度错误
    NRC_CONDITION_NOT_CORRECT     	= 0x22, // 条件未满足\如果服务器的内部条件阻止清除存储在服务器中DTC 的相应信息，要求使用此否定响应码
    NRC_REQUEST_OUTOF_RANGE         = 0x31, // 请求超出范围
    NRC_SECURITYACCESS_DENIED     	= 0x33, // 安全访问拒绝
    NRC_SERVICE_NOT_SUPPORT       	= 0x7F, // 激活会话中不支持服务
    NRC_MAX,
} DIAG_NRC_TALBE;

#define ECU_TBOX        0x05

enum
{
    ECU_VCU = 0x00,
    ECU_BMS = 0x01,
    ECU_MCU = 0x02,
    ECU_DIAG_MAX
};

typedef struct
{
    unsigned int uds_ecuid;
    unsigned int ecu_attribute;
    unsigned int ecu_canport;
    unsigned int uds_tx_canid;
    unsigned int uds_rx_canid;
    unsigned int uds_fn_canid;
} ECU_DIAG_PARA;

enum
{
    NONE_RESP_RESULT = 0,   //7F 59
    SURE_RESP_RESULT,       //59 02
};

enum
{
    DIAG_RESP_RESULT = 0,   //0：诊断信息上报
    GENERAL_RESP_RESULT,    //1：通用消息上报
};

enum
{
    ECU_DIAG_STATE_INIT = 0,
    ECU_DIAG_STATE_WAITEXE,
    ECU_DIAG_STATE_EXEING,
    ECU_DIAG_STATE_SKIP, //mcu diagnose skip
    ECU_DIAG_STATE_OVER,
};

typedef struct
{
    ECU_DIAG_PARA ecu_para;
    char ecu_state;             //diagnose status
    unsigned char result_type;  //0：诊断信息上报 1：通用消息上报
    unsigned char try_times;    //noAck try times
} DIAG_ECU;

typedef struct
{
    char resp; //response result
    char nrc;         //NRC
    unsigned int data_len;
    unsigned char data[DATA_MAX];
} POWERON_DIAG_DATA_INFO;

typedef struct
{
    char isuse;
    unsigned int length;
    unsigned char rep_data[DATA_MAX];
} SEND_PACK;

typedef struct
{
    unsigned short pack_total_num;
    unsigned short pack_num;
    POWERON_DIAG_DATA_INFO data[ECU_DIAG_MAX];
    SEND_PACK send_data[ECU_DIAG_MAX];
} POWERON_DIAG_PACK_INFO;


#define _PD_BT_UDS_DIAG_REQ_ID_        (0x18DA21F9)
#define _PD_BT_UDS_DIAG_RESP_ID_       (0x18DAF921)
typedef enum
{
    BT_KEY_DIAG_ST_FINISH = 0,
    BT_KEY_DIAG_ST_FAULT,
}BT_KEY_DIAG_ST;
#define DIAG_BT_COUNTE_MAX      3
#define DIAG_BT_DATA_LEN        136         //min:130+3
#define DIAG_BT_TIME_CHECK      5000        //5s
#define BT_KEY_DIAG_NUM     (BT_KEY_DID_MAX-BT_KEY_HWDEVICESN)
typedef struct
{
    unsigned char used;                                 //diagnose amount
    unsigned char diag_result;                          //diagnose result
    unsigned char diag_length;                          //diagnose data length
    unsigned char diag_data[DIAG_BT_DATA_LEN];          //diagnose data
}bluetooth_st;
extern int tsp_bluetooth_init();
extern int tsp_check_bluetooth_data();
#endif