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
    NRC_ECU_ACK_TIMEOUT             = 0x00,
    NRC_ECU_DTC_TO_MANY             = 0x01,
    NRC_ECU_DATA_INCONPLETE         = 0x02,
    NRC_BUS_BUSY                  	= 0x03,
    NRC_CAR_CONDITION_NO_SUPPORT  	= 0x04,
    NRC_OTHER                     	= 0x10,
    NRC_SUBFUNCTION_NOT_SUPPORT     = 0x12,
    NRC_INCORRECT_MESSAGE_LENGTH    = 0x13,
    NRC_CONDITION_NOT_CORRECT     	= 0x22,
    NRC_REQUEST_OUTOF_RANGE         = 0x31,
    NRC_SECURITYACCESS_DENIED     	= 0x33,
    NRC_SERVICE_NOT_SUPPORT       	= 0x7F,
    NRC_MAX,
} DIAG_NRC_TALBE;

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
    NONE_RESP_RESULT = 0,
    SURE_RESP_RESULT,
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


#endif