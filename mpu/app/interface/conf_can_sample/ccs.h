
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/types.h>
#include <dirent.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/time.h>
#include "can_api.h"
#include "log_038.h"
#include "can.h"

#ifndef __CCS_H__
#define __CCS_H__

#define CCS_STORE_PATH       "/mnt/sdcard/ccs/"
#define CCS_STORE_HFILE      "dataset.hdr"
#define CCS_STORE_HPATH      (CCS_STORE_PATH CCS_STORE_HFILE)
#define CCS_STORE_DFILE      "dataset.ds"
#define CCS_STORE_DPATH      (CCS_STORE_PATH CCS_STORE_DFILE)

#define CCS_STORE_LOGHDR     "hdr.log"
#define CCS_STORE_LOGDATA    "log.log"
#define CCS_STORE_LOG_HPATH  (CCS_STORE_PATH CCS_STORE_LOGHDR)
#define CCS_STORE_LOG_DPATH  (CCS_STORE_PATH CCS_STORE_LOGDATA)
#define CCS_MAX_LOG_HDR_NUM  (3000)
#define CCS_MAX_LINE_BYTES   (128)

#if 0
#define CCS_MAX_HDR_NUM      (/* 3600 * */ 12)
#define CCS_MAX_DATASET_SIZE (/* 1560 */ 64 + 36)  /* 60 * (4 + 1 + 8) * 2 = 1560 */

#define CCS_HDR_NUM_INRAM    (5)
#define CCS_HDR_MAX_SAVED    (CCS_HDR_NUM_INRAM - 3)
#else
//#define CCS_MAX_HDR_NUM      (3600 * 24 * 2)  /* 172800 */
//#define CCS_MAX_HDR_NUM      (1024 * 170)  /* 174080 */
#define CCS_MAX_HDR_NUM      (1024 * 2)
#define CCS_MAX_DATASET_SIZE (1560)  /* 60 * (4 + 1 + 8) * 2 = 1560 */

#define CCS_HDR_NUM_INRAM    (30)
#define CCS_HDR_MAX_SAVED    (CCS_HDR_NUM_INRAM - 3)
#endif

#define CCS_TBL_PATH         "/usrdata/ccs/table/"
#define CCS_TBL_CUR          "current.tbl"
#define CCS_TBL_LAST         "last.tbl"
#define CCS_TBL_CUR_ABSPATH  (CCS_TBL_PATH CCS_TBL_CUR)
#define CCS_TBL_LAST_ABSPATH (CCS_TBL_PATH CCS_TBL_LAST)
#define CCS_TBL_NAME_MAXLEN  (256)
#define CCS_TBL_MAX_NUM      (2)

#define CCS_CANID_MAX_NUM    (60)
#define CCS_CANID_MAX_BYTES  (64)


typedef enum
{
    R_SUCCESS,
    R_FAILED,
    R_CREATED,
    R_CORRUPTED,
    R_EMPTY,
    R_FULL
}CCS_RET;

typedef struct _CCS_TIME
{
    uint8_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
}CCS_TIME;

typedef struct _CAN_SAMPLE
{
    uint8_t  version;    /* feature version, starting from 1 */
    uint8_t  table_idx;  /* to which cfg table following data set relating */
    uint32_t used_len;   /* used len in dataset field */
    CCS_TIME sample_time;
    uint8_t  idcnt;      /* count of due canid's in this sampling period */
    uint8_t  dataset[CCS_MAX_DATASET_SIZE];
}CAN_SAMPLE;

typedef struct _CCS_HDR
{
    uint32_t crc_hdr;    /* crc of the sample hdr, excluding itself */
    uint32_t crc_ds;     /* crc of the dataset,    excluding itself */
    
    uint8_t  is_new;     /* means current sample is holding a dataset */
    uint8_t  in_emmc;
    uint8_t  reserved0;
    uint8_t  reserved1;
    
    uint32_t index;      /* absolute offset starting from the head of the physical buf */
}CCS_HDR;

typedef struct _CCS_SAMPLE
{
    CCS_HDR    hdr;
    CAN_SAMPLE data_set;
}CCS_SAMPLE;

CCS_RET ccs_tsp_init(int phase);

CCS_RET ccs_tbl_parse(uint8_t * pData, uint32_t len);

CCS_RET ccs_tbl_get(uint8_t * pBuf, uint32_t * pLen);

uint32_t ccs_tbl_get_pending(void);

void ccs_sample_inject(canpdu_t * pdu);

void ccs_sample_tick(void);

CCS_RET ccs_tsp_save_sample(CCS_SAMPLE * pSample);

CCS_RET ccs_tsp_get_sample(CCS_SAMPLE * pSample);

void ccs_sleep(void);

void ccs_wakeup(void);

void ccs_tsp_dump_all(void);

void ccs_tsp_dump_samples(void);

void ccs_tsp_func_onoff(uint32_t onoff);

CCS_RET ccs_tsp_tbl_parse(uint8_t * pTbl, uint32_t len);

void ccs_tsp_tbl_renew(void);

void ccs_tsp_tbl_clear(void);

CCS_RET ccs_log_o(const char * funcName, uint32_t lineNum, const char * fmt, ...);

CCS_RET ccs_log_e(const char * funcName, uint32_t lineNum, const char * fmt, ...);


#define ccslog_o(id, fmt, ...) \
    do\
    {\
        INFOR(fmt, ##__VA_ARGS__); \
    } while (0)

#define ccslog_e(id, fmt, ...) \
    do\
    {\
        ERROR(fmt, ##__VA_ARGS__); \
    } while (0)

void ccs_table_set(uint8_t * data, uint32_t len);

void ccs_table_get(uint8_t * data, uint32_t len);

void ccs_report_sample(int socket);

void ccs_report_confirm(void);

#endif

