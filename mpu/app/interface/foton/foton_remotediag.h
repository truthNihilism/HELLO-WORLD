#ifndef __FOTON_REMOTEDIAG_H__
#define __FOTON_REMOTEDIAG_H__
#include "uds_define.h"
#include "list.h"

#define PROTOTCL_MAIN_VERSION            0x03
#define PROTOTCL_MOJR_VERSION            0x01

//#define  MAX_ECU_NUMBER   10
#define FOTON_REMOTEDIAG                  1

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
}DTC_1904_RQ;
typedef struct
{
 unsigned char DID[2];
}DID_22_RQ;


typedef struct
{
    int sid;
    int (*ServFun)(int port,int ecu_pid,int ecu_rid,unsigned char *subfun,char *response_data,int *response_len);
}REMOTEDIAG_UDS_sERV_LIST;


#define NRC_ECU_ACK_TIMEOUT            0x00
#define NRC_ECU_DTC_TO_MANY            0x01
#define NRC_ECU_DATA_INCONPLETE        0x02
#define NRC_BUS_BUSY                   0x03
#define NRC_CAR_CONDITION_NO_SUPPORT   0x04
#define NRC_OTHER                      0x10
#define NRC_SUBFUNCTION_NOT_SUPPORT    0x12
#define NRC_INCORRECT_MESSAGE_LENGTH   0x13
#define NRC_CONDITION_NOT_CORRECT      0x22
#define NRC_REQUEST_OUTOF_RANGE        0x31
#define NRC_SECURITYACCESS_DENIED      0x33
#define NRC_SERVICE_NOT_SUPPORT        0x7F

unsigned short vcu_dtc_did[49][2] = 
{
   {0xA001,0x01},{0xA002,0x02},
   {0xA003,0x04},{0xA004,0x02},
   {0xE781,0x08},{0xE782,0x05},
   {0xE784,0x06},{0xE800,0x02},
   {0xE783,0x05},{0xE801,0x04},
   {0xE785,0x02},{0xE789,0x04}, 
   {0xE78A,0x09},{0xE78B,0x01},
   {0xE78C,0x02},{0xE790,0x01},
   {0xE796,0x02},{0xE78D,0x1A},
   {0xE748,0x15},{0xE747,0x07},
   {0xE793,0x01},{0xE794,0x03},
   {0xE795,0x01},{0xE78E,0x01},
   {0xE749,0x01},{0xE797,0x01},{0xE798,0x01},
   {0xE796,0x01},{0xE799,0x01},
   {0xE79A,0x01},{0xE780,0x02},
   {0xE824,0x06},{0xE820,0x0A},
   {0xE821,0x05},{0xE822,0x02},
   {0xE823,0x02},{0xE750,0x04},
   {0xE751,0x02},{0xE754,0x02},
   {0xE823,0x02},{0xE752,0x1C},
   {0xE75A,0x03},{0xE75C,0x04},
   {0xE760,0x06},{0xE753,0x01},
   {0xE756,0x01},{0xE747,0x07},
   {0xE75D,0x06},{0xE75E,0x06}
};
unsigned short bms_dtc_did[37][2] = 
{
 {0xE330,0x04},{0xE331,0x01},
 {0xE332,0x01},{0xE333,0x04},
 {0xE334,0x02},{0xE335,0x04},
 {0xE336,0x04},{0xE337,0x03},
 {0xE338,0x03},{0xE339,0x01},
 {0xE33A,0x02},{0xE33B,0x01},
 {0xE33C,0x02},{0xE33D,0x02},
 {0xE33E,0x02},{0xE33F,0x01},
 {0xE340,0x01},{0xE341,0x01},
 {0xE342,0x01},{0xE343,0x02},
 {0xE344,0x02},{0xE345,0x02},
 {0xE346,0x01},{0xE347,0x01},
 {0xE348,0x01},{0xE349,0x01},
 {0xE34A,0x02},{0xE34B,0x02},
 {0xE34C,0x01},{0xE34D,0x01},
 {0xE34E,0x02},{0xE34F,0x01},
 {0xE350,0x04},{0xE351,0x01},
 {0xE352,0x01},{0xE353,0x02},
 {0xE354,0x04} 
};
unsigned short mcu_dtc_did[37][2]=
{ 
 {0xE535,0x02},{0xE536,0x02},
 {0xE537,0x02},{0xE538,0x02},
 {0xE539,0x01},{0xE53A,0x01},
 {0xE53B,0x02},{0xE53C,0x02},
 {0xE53D,0x02},{0xE53E,0x02},
 {0xE53F,0x02},{0xE540,0x02},
 {0xE541,0x02},{0xE542,0x02},
 {0xE543,0x02},{0xE544,0x02},
 {0xE545,0x02},{0xE546,0x02},
 {0xE547,0x02},{0xE548,0x02},
 {0xE549,0x02},{0xE54A,0x02},
 {0xE54B,0x01},{0xE54C,0x01},
 {0xE54D,0x01},{0xE54E,0x01},
 {0xE54F,0x01},{0xE54F,0x01},{0xE550,0x01},
 {0xE551,0x01},{0xE552,0x01},
 {0xE553,0x01},{0xE554,0x01},
 {0xE555,0x01},{0xE556,0x01},
 {0xE557,0x02},{0xE558,0x01}
};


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



typedef struct
{
    unsigned char diag_14sev_sub[3];
}FOTON_ECU_SEV14;

typedef struct
{
    unsigned char sev_sub;
    unsigned char dtc_ypte;
}FOTON_ECU_SEV19H2;

typedef struct
{
    unsigned char sev_sub;
	unsigned char dtc_number;
	DTC_1904_RQ dtc_1904_rq[10];
    unsigned char freeze_record_code;
}FOTON_ECU_SEV19H4;

typedef struct
{
    unsigned char diag_sev_type;
	unsigned char diag_sev_time;
	unsigned char did_total_number;
	DID_22_RQ did_22_rq[10];
}FOTON_ECU_SEV22;



typedef struct
{
    unsigned char ecu_seq_number;
	unsigned char ecu_id;
	unsigned char ecu_attribute;
	unsigned int  ecu_canid;
	unsigned char diag_sev;
}FOTON_ECU_SEQ_INFO;

typedef struct
{
    unsigned char ecu_total_number;
	FOTON_ECU_SEQ_INFO foton_diag_ecu_seq[10];
}FOTON_REMOTEDIAG_REQUEST;

/*************************************respone data*******************/

enum
{
   SUCCESS,
   FAIL
};

#if 1
typedef struct
{
    unsigned char ok_or_nrc_code;
}FOTON_ECU_SEV14_RSP;
#endif

typedef struct
{
	unsigned int dtc_data_len;
    unsigned char dtc_data[512];
}FOTON_ECU_SEV19H2_RSP;

typedef struct
{
    unsigned int freeeze_data_len;
	unsigned char ok_or_not;
	unsigned char nrc_code;
    unsigned char freeeze_data[512];
}SEV19H4_RSP_DATA;

typedef struct
{
    unsigned char dtc_number;
	SEV19H4_RSP_DATA sev19h4_data[10];
}FOTON_ECU_SEV19H4_RSP;

#define DID_DATA_MAXLEN (64)

typedef struct
{
    unsigned int did_data_len;
	unsigned int did_data_len_ds;
	unsigned char ok_or_not;
	unsigned char nrc_code;
    unsigned char did_data[DID_DATA_MAXLEN];
}SEV22_RSP_DATA;

typedef struct
{
    
    unsigned char did_number;
	unsigned char diag_sev_type;
	unsigned char hold_time;
	SEV22_RSP_DATA sev22_data[10];
}FOTON_ECU_SEV22_RSP;

#if 1
typedef struct
{
  FOTON_ECU_SEV22_RSP foton_ecu_sev22_rsp_2[10];
}FOTON_ECU_SEV22_RSP_22;
FOTON_ECU_SEV22_RSP_22 foton_sev22_ds[512];
#endif


typedef struct
{
    unsigned char ecu_seq_number;
	unsigned char ecu_id;
	unsigned char ecu_attribute; 
	unsigned int  ecu_canid;
	unsigned short  data_len;
	unsigned char ok_or_not;	
	//unsigned char ok_or_nrc_code;
}FOTON_ECU_RSP_INFO;

typedef struct
{
    unsigned short total_packet;
    unsigned char ecu_total_number;
	unsigned char diag_sev;
	unsigned char diag_sev_sub;
	unsigned short packet_total_number;
    unsigned short packet_seq_number;
    FOTON_ECU_RSP_INFO diag_ecu_info[10];
	
}FOTON_REMOTEDIAG_RESPONE;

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


uint32_t uds_data_request(UDS_T *uds, UDS_TL_ID id, uint32_t u32_ai, uint8_t *pu8_data,
                          uint16_t pdu_dlc);
void ft_remotediag_handle_main();

#endif




