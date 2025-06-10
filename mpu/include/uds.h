#ifndef __UDS_H__
#define __UDS_H__
#include "mid_def.h"
#include "init.h"
#ifdef FUNC_CAR_38
#include "uds_define.h"
#endif 

#define  UDS_DIAG_TIMER        TIMER_MAX
#define  UDS_DIAG_INTERVAL     1000

/* errcode definition */
typedef enum UDS_ERROR_CODE
{
#ifdef FUNC_CAR_38
    UDS_INVALID_PARA = (MPU_MID_UDS << 16) | 0x01,
#else
    UDS_INVALID_PARA,
#endif
    UDS_STATUS_INVALID,
    UDS_PARA_OVERFLOW,
    UDS_CHECK_TABLE_FAILED,
} UDS_ERROR_CODE;

typedef enum
{
#ifdef FUNC_CAR_38
    UDS_SCOM_MSG_IND = MPU_MID_UDS,
#else
    UDS_SCOM_MSG_IND,
#endif
} UDS_MSG_ID;

typedef enum
{
    UDS_12V_POWER = 12,
	UDS_24V_POWER = 24,
} UDS_POWER;

int flt_sync_dtc(unsigned char* fault_buf);

typedef enum
{
    UDS_CLI_REQ_NONE = 0,
    UDS_CLI_REQ_FOTA,
    UDS_CLI_REQ_RMTDIAG,
    UDS_CLI_REQ_POWERON_DIAG,
    UDS_CLI_REQ_RMTCTRL,
    UDS_CLI_REQ_G6,
    UDS_CLI_REQ_MAXSZ,
} uds_cli_req_type;

extern int uds_cli_rsrc_req(uds_cli_req_type req);
extern int uds_cli_rsrc_rls(uds_cli_req_type req);
extern int uds_cli_rsrc_is_busy(void);
extern int uds_cli_rsrc_is_idle(void);
extern int uds_cli_rsrc_used_get(void);

int uds_init(INIT_PHASE phase);
void uds_hold_client(int en);
int uds_run(void);
int uds_set_client_ex(int port, int pid, int fid, int rid, uint8_t FillValue, void *cb);
int uds_set_client_clc(int port,void *cb);
int uds_clr_client(void);
int uds_client_request(int msg_id, int can_id, char *data, int len);
unsigned int Uds_Get_Dtc_data(unsigned char* data);
#ifdef FUNC_CAR_38
uint32_t uds_data_request(UDS_T *uds, UDS_TL_ID msg_id, uint32_t can_id, uint8_t *pdu_data,uint16_t pdu_dlc);
#endif

#endif
