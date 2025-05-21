#ifndef __FOTON_REMOTEDIAG_H__
#define __FOTON_REMOTEDIAG_H__
#ifdef FUNC_CAR_38
#include "uds_define.h"
#endif
#include "list_038.h"
#include "com_app_def.h"

#define PROTOTCL_MAIN_VERSION            CUSTOM_EXTENSION_MAJOR_VER
#define PROTOTCL_MOJR_VERSION            CUSTOM_EXTENSION_MINOR_VER

#define MAX_ECU_NUMBER                    50
#define FOTON_REMOTEDIAG                  1
#define REMOTEDIAG_22SERV_DID_MAX         50   // 2024/10/08 新增需求 2024/11/4 与客户沟通最大值目前支持50个
#define REMOTEDIAG_DURATION_MAX           10   // 远程诊断持续时间
#define REMOTEDIAG_DURATION_MAX_CNT       20   // 远程诊断持续产生最大诊断次数

#define REMOTEDIAG_TYN_BCM_RESPID         0x704    // 图雅诺BCM远程诊断响应ID
#define REMOTEDIAG_TYN_EPS_RESPID         0x779    // 图雅诺EPS远程诊断响应ID

enum
{
    DIAG_SRV_14 = 0x14,
    DIAG_SRV_19 = 0x19,
    DIAG_SRV_22 = 0x22
};

typedef enum
{
   UDS_CLEARDTCINFO_SERV14  = 0x14,
   UDS_READDTCINFO_SERV19H2   = 0x1902,
   UDS_READDTCINFO_SERV19H4   = 0x1904,
   UDS_READDIDINFO_SERV22   = 0x22
}REMOTEDIAG_SERV_TYPE;

typedef struct
{
 unsigned char dtc[3];
}__attribute__((packed)) DTC_1904_RQ;
typedef struct
{
 unsigned char DID[2];
}__attribute__((packed)) DID_22_RQ;


typedef struct
{
    int sid;
    int (*ServFun)(int port,int ecu_pid,int ecu_rid,unsigned char *subfun,char *response_data,int *response_len,unsigned char FillValue);
}REMOTEDIAG_UDS_sERV_LIST;


#define NRC_ECU_ACK_TIMEOUT            0x00   // 终端未请求到应答反馈此值，非实际读取值（超时150ms，应答此否定响应项）
#define NRC_ECU_DTC_TO_MANY            0x01   // 故障码数量过多
#define NRC_ECU_DATA_INCONPLETE        0x02   // 数据不全（多帧报文未接收全）
#define NRC_BUS_BUSY                   0x03   // 在执行其他命令，当前命令未执行
#define NRC_CAR_CONDITION_NO_SUPPORT   0x04   // 车辆条件不满足
#define NRC_OTHER                      0x10   // 当否定响应码不属于本表格任意一项时，上报此项
#define NRC_SUBFUNCTION_NOT_SUPPORT    0x12   // 子功能不支持
#define NRC_INCORRECT_MESSAGE_LENGTH   0x13   // 报文长度错误或者格式非法\报文长度错误
#define NRC_CONDITION_NOT_CORRECT      0x22   // 条件未满足\如果服务器的内部条件阻止清除存储在服务器中DTC 的相应信息，要求使用此否定响应码
#define NRC_REQUEST_OUTOF_RANGE        0x31   // 请求超出范围
#define NRC_SECURITYACCESS_DENIED      0x33   // 安全访问拒绝
#define NRC_SERVICE_NOT_SUPPORT        0x7F   // 激活会话中不支持服务

typedef struct _remotediag_block_info
{
    unsigned char block_id;
    unsigned char block_attribute;
    unsigned char can_port;
    unsigned int req_canid;
    unsigned int resp_canid;
} remotediag_block_info_t;

enum 
{
    VCU_BLOCK,
    BMS_BLOCK,
    MCU_BLOCK,
    TBOX_BLOCK = 5,
    OLD_BLOCK_MAX,
    NEW_BLOCK_MAX = 50 ,
    DEFINE_BLOCK = 0xF0 ,
} ;

typedef enum
{
  REMOTEDIAG_IDLE,
  REMOTEDIAG_START,
  REMOTEDIAG_22_DATA_STEAM,
  REMOTEDIAG_FINISH,
  REMOTEDIAG_REPORT,
  REMOTEDIAG_REPORT_NRF,
  REMOTEDIAG_REPORTING,
  REMOTEDIAG_REPORT_FINISH,
}REMOTEDIAG_STATUS;

enum
{
    UNFINISHED,
    FINISHED,
};


typedef struct
{
    unsigned char diag_14sev_sub[3];
}__attribute__((packed)) FOTON_ECU_SEV14;

typedef struct
{
    unsigned char sev_sub;
    unsigned char dtc_ypte;
}__attribute__((packed)) FOTON_ECU_SEV19H2;

typedef struct
{
    unsigned char sev_sub;
	unsigned char dtc_number;
	DTC_1904_RQ dtc_1904_rq[10];
    unsigned char freeze_record_code;
}__attribute__((packed)) FOTON_ECU_SEV19H4;

typedef struct
{
    unsigned char diag_sev_type;
	unsigned char diag_sev_time;
	unsigned char did_total_number;
	DID_22_RQ did_22_rq[REMOTEDIAG_22SERV_DID_MAX];
}__attribute__((packed)) FOTON_ECU_SEV22;



typedef struct
{
    unsigned char ecu_seq_number;
	unsigned char ecu_id;
	unsigned char ecu_attribute;
	unsigned int  ecu_canid;
	unsigned char diag_sev;
}__attribute__((packed)) FOTON_ECU_SEQ_INFO;

typedef struct
{
    unsigned char ecu_total_number;
	FOTON_ECU_SEQ_INFO foton_diag_ecu_seq[MAX_ECU_NUMBER]; 
}__attribute__((packed)) FOTON_REMOTEDIAG_REQUEST;

/*************************************respone data*******************/

enum
{
   FAIL,
   SUCCESS,
};

#if 1
typedef struct
{
    unsigned char ok_or_nrc_code;
}__attribute__((packed)) FOTON_ECU_SEV14_RSP;
#endif

typedef struct
{
	unsigned int dtc_data_len;
    unsigned char dtc_data[64];
}__attribute__((packed)) FOTON_ECU_SEV19H2_RSP;

typedef struct
{
    unsigned short freeeze_data_len;
	unsigned char ok_or_not;
	unsigned char nrc_code;
    unsigned char freeeze_data[64];
}__attribute__((packed)) SEV19H4_RSP_DATA;

typedef struct
{
    unsigned char dtc_number;
	SEV19H4_RSP_DATA sev19h4_data[10];
}__attribute__((packed)) FOTON_ECU_SEV19H4_RSP;

#define DID_DATA_MAXLEN (64)

typedef struct
{
    unsigned short did_data_len;
	unsigned short did_data_len_ds;
	unsigned char ok_or_not;
	unsigned char nrc_code;
    unsigned char did_data[DID_DATA_MAXLEN];
}__attribute__((packed)) SEV22_RSP_DATA;

typedef struct
{
    unsigned char did_number;
	unsigned char diag_sev_type;
	unsigned char hold_time;
	SEV22_RSP_DATA sev22_data[REMOTEDIAG_22SERV_DID_MAX];
}__attribute__((packed)) FOTON_ECU_SEV22_RSP;

#if 1
typedef struct
{
   FOTON_ECU_SEV22_RSP foton_ecu_sev22_rsp_2[MAX_ECU_NUMBER];
}__attribute__((packed)) FOTON_ECU_SEV22_RSP_22;
FOTON_ECU_SEV22_RSP_22 foton_sev22_ds[REMOTEDIAG_DURATION_MAX_CNT];
#endif

#define REMOTEDIAG_PACK_PATH "mnt/sdcard/foton/remotediag_file"

typedef struct
{
    unsigned short unused_packet;  // 文件未存储/剩余存储包数
    unsigned short used_packet; // 文件已存储包数
    unsigned int recorded_packet; // 已记录包数
    unsigned char reserve[8];
}FOTON_REMOTEDIAG_PACKINDEX;

/***16 byte: FOTON_ECU_SEV22_RSP_22 number***/
/***17: FOTON_ECU_SEV22_RSP_22-1 FOTON_ECU_SEV22_RSP_22-2 ***/
typedef struct
{
    unsigned char ecu_seq_number;
	unsigned char ecu_id;
	unsigned char ecu_attribute; 
	unsigned int  ecu_canid;
	unsigned short  data_len;
	unsigned char ok_or_not;	
	//unsigned char ok_or_nrc_code;
}__attribute__((packed)) FOTON_ECU_RSP_INFO;

typedef struct
{
    unsigned short total_packet;
    unsigned char ecu_total_number;
	unsigned char diag_sev;
	unsigned char diag_sev_sub;
	unsigned short packet_total_number;
    unsigned short packet_seq_number;
    FOTON_ECU_RSP_INFO diag_ecu_info[50];
}__attribute__((packed)) FOTON_REMOTEDIAG_RESPONE;

/*************************************respone data*******************/



#if 0
typedef struct
{
    unsigned char data[2048];
}FOTON_REMOTEDIAG_DATA;

typedef struct
{
    FOTON_REMOTEDIAG_DATA data;
    list_t link;
} foton_remotediag_rpt_t;
#endif

#ifdef FUNC_CAR_38 
int ft_remotediag_uds_hanle(void);
uint32_t uds_data_request(UDS_T *uds, UDS_TL_ID id, uint32_t u32_ai, uint8_t *pu8_data,
                          uint16_t pdu_dlc);
void ft_remotediag_handle_main();
int ft_hand_remotediag_request(uint8_t *data,int len);
int ft_remotediag_tsp_msg_do_send(unsigned char* data , unsigned int length);
#endif

#endif




