#ifndef __J1939TP_H__
#define __J1939TP_H__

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

#define J1939TP_MAX_SDU_SIZE (1785)

typedef enum
{
    TP_IDLE,
    TP_REQUESTED,
    TP_RECV_BAM,
    TP_RECV_CMDT,
    TP_ACKED,
}J1939TP_STATE;

typedef struct _J1939TP_TRANSFER
{
    /* request section */
    uint32_t  pgn;       /* pgn being requested */
    uint32_t  reqTime;   /* time on which the pgn request was sent */
    uint8_t   myAddr;
    uint8_t   dstAddr;
    uint8_t   port;
    uint8_t   inUse;
    
    /* response section */
    uint32_t dueByteCnt;
    uint8_t  duePduCnt;
    
    /* transfer control */
    J1939TP_STATE state;
    uint32_t curByteCnt;
    uint8_t  curPdu;
    uint8_t  waitCnt;
    
    uint8_t  sdu[J1939TP_MAX_SDU_SIZE];
}J1939TP_TRANSFER;

typedef void (*J1939TP_CB)(uint32_t, uint8_t, uint8_t *, uint32_t);

void  j1939tp_init(J1939TP_CB cb);

J1939TP_TRANSFER * j1939tp_request_by_canid(uint32_t canid);

void j1939tp_inject_canframe(CAN_MSG * pMsg);

void j1939tp_inject_tick(void);

#endif
