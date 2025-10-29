
#include <stdarg.h>
#include "ccs.h"
#include "cfg_api.h"
#include "can_api.h"
#include "file.h"
#include "dir.h"
#include "log_038.h"

#ifndef __CCS_PRIV_H__
#define __CCS_PRIV_H__

typedef enum
{
    INTERFACE_GB32960,
    INTERFACE_NGTP
}CCS_INTERFACE;

typedef enum
{
    CONSECUTIVE_EMPTY,
    CONSECUTIVE_DATA
}SAMPLE_DATA_STATE;

typedef enum
{
    FLUSH_ONE,
    FLUSH_ALL
}CCS_FLUSH_RANGE;

typedef enum
{
    LOAD_ONE,
    LOAD_MAX
}CCS_LOAD_RANGE;

typedef struct _CAN_HDR
{
    union{
        uint32_t canid;
        struct{
            uint8_t byte0;
            uint8_t byte1;
            uint8_t byte2;
            uint8_t byte3:5;
            uint8_t ext:1;   /* extended or not */
            uint8_t chn:2;   /* can channel number */
        };
    };
    uint8_t dataLen;
}CAN_HDR;

typedef struct _FILE_DESC
{    
    uint32_t read_pos;
    uint32_t write_pos;
    uint32_t samples;
}FILE_DESC;

typedef struct _CCS_LOG_HDR
{    
    uint8_t  is_new;     /* 1, means current line of log is valid */
}CCS_LOG_HDR;

typedef struct _CCS_LOG
{
    CCS_LOG_HDR    hdr;
}CCS_LOG;

CCS_RET ccs_tbl_init(void);

CCS_RET ccs_tbl_quickLocate(canpdu_t * pdu, uint32_t tbl_idx, uint32_t * index);

CCS_RET ccs_tbl_pgnLocate(uint32_t pgn, uint8_t sa, uint32_t tbl_idx, uint32_t * index);

uint8_t ccs_tbl_get_validity(void);

uint32_t ccs_tbl_getPeriod(uint32_t tblIdx, uint32_t index);

uint32_t ccs_tbl_getCanId(uint32_t tblIdx, uint32_t index);

uint32_t ccs_tbl_getRequest(uint32_t tblIdx, uint32_t index);

CCS_RET ccs_tbl_get_name(uint32_t idx, uint8_t * pName, uint32_t * pNameLen);

CCS_RET ccs_tbl_try_parse(uint8_t * pData, uint32_t len);

void ccs_tbl_parse_last(void);

void ccs_tbl_clear(void);

void ccs_tbl_disable(void);

void ccs_tbl_enable(void);

void dump_table(void);

void ccs_sample_init(void);

void ccs_sample_reset(void);

void ccs_sample_awake(void);

void ccs_sample_clear(void);

CCS_RET ccs_storage_init(void);

CCS_RET ccs_storage_save(CCS_SAMPLE * pSample);

CCS_RET ccs_storage_get(CCS_SAMPLE * pSample);

CCS_RET ccs_storage_confirm(CCS_SAMPLE * pSample);

uint32_t ccs_storage_getcnt(void);

int ccs_storage_getinit(void);

void ccs_storage_clear(void);

void dump_all_slots_in_emmc(void);

CCS_RET ccs_log_init(void);

CCS_RET ccs_tsp_confirm_sample(void);

void ccs_tsp_sleep(void);

void ccs_tsp_wakeup(void);

#endif

