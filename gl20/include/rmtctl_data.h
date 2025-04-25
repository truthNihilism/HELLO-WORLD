#ifndef __RMTCTL_DATA_H__
#define __RMTCTL_DATA_H__

#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include <stdint.h>
#include "gl20_data.h"
#include "gl20_rmtctl.h"


#define PACK_RMTCTL_DATA_LEN_MAX 1024


typedef struct
{
    uint8_t  data[PACK_RMTCTL_DATA_LEN_MAX];
    uint32_t len;
    uint32_t seq;
    uint64_t timestamp;
    list_t *list;
    list_t  link;
    char pubtopic[200];
} rmtctl_pack_t;


extern int  rmtctl_data_init(void);
extern int rmtctl_data_pack_report(gl20_t *gl20);
extern void rmtctl_pack_ackdat_save(VehicleParam_Result result,  int32_t errorCode, rmtctl_command_ack *commandack);


#endif
