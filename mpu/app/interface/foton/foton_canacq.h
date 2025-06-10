#ifndef __FOTON_CANACQ_H_
#define __FOTON_CANACQ_H_

#include "foton.h"

#define _FOTON_CANACQ_FUNC_ENABLE            1

#define FOTON_CANACQ_RESP_DATA_MAX                (1*1024)
#define FOTON_CANACQ_SEND_DATA_MAX                (5*1024)//51 canid Max 4283
#define FOTON_CANACQ_CAN_SIG_TIMEOUT_MAX          (3*1000)    //3s
#define FOTON_CANACQ_CANID_DEF_MAX                (51)//33

#define FT_HTTP_CANACQ_DATA_SRV_DEFAULT      "http://gate.itink.com.cn:8280/v1/gate/canData"

typedef struct
{
    int  len;
    char resp[FOTON_CANACQ_RESP_DATA_MAX];
} FOTON_CANACQ_RESPONSE;

typedef struct
{
    unsigned char CanData[8];
    unsigned long long save_time;
}FOTON_CANACQ_TYPE;

extern int ft_canacq_add_init();
extern int  ft_22_set_time(int argc, const char **argv);
extern int ft_canacq_data_record( unsigned int canid , unsigned char* data , int data_len );
extern int ft_canacq_postCanData();
extern int ft_canacq_data_pack_json();

#endif
