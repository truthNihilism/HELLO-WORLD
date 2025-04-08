#ifndef __GL20_XCALL_H__
#define __GL20_XCALL_H__

#include "gl20_prot.h"

#define PACK_XCALL_DATA_LEN_MAX (512)
#define GL20_XCALL_RPT_INTV     (10) //10s


typedef struct
{
    uint8_t  st;
    uint8_t  type;
}XCALL_MSG;


typedef struct
{
    uint8_t  rptflag;
    uint8_t  type;
    uint64_t rpttimes;
    uint8_t  buff[PACK_XCALL_DATA_LEN_MAX];
}XCALL_RPT_INFO;

typedef enum
{
    XCALL_IDLE   = 0,
    XCALL_ING,
    XCALL_END
} XCALL_ST;


typedef enum
{
    X_ECALL   = 0, 
    X_BCALL,       
    X_ICALL,
    X_MCALL,
}XCALL_TYPE;


extern int gl20_xcall_report(gl20_t *gl20);
extern int gl20_xcall_set(uint8_t type, uint8_t st);

#endif

