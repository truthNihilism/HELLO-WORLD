#ifndef __G5_2016_H__
#define __G5_2016_H__

typedef enum
{
    GB_MSG_SOCKET = MPU_MID_G5,
    GB_MSG_CANON,
    GB_MSG_CANOFF,
    GB_MSG_TIMER,
    GB_MSG_SUSPEND,
    GB_MSG_RESUME,
    GB_MSG_ERRON,
    GB_MSG_ERROFF,
    GB_MSG_CONFIG,
    GB_MSG_NETWORK,
    GB_MSG_STATUS,
} GB_MSG_TYPE;

typedef struct
{
    uint8_t  data[1024];
    uint32_t len;
    uint32_t seq;
    uint32_t type;
    list_t *list;
    list_t  link;
} gb_pack_t;

extern void g5_data_put_back(gb_pack_t *rpt);
extern void g5_data_put_send(gb_pack_t *rpt);
extern void g5_data_ack_pack(void);
extern void g5_data_flush_sending(void);
extern void g5_data_flush_realtm(void);
extern void g5_data_clear_report(void);
extern void g5_data_clear_error(void);
extern int g5_data_init(INIT_PHASE phase);
extern gb_pack_t *g5_data_get_pack(void);
extern void g5_data_emergence(int set);
extern int g5_data_nosending(void);
extern int g5_data_noreport(void);
extern void g5_data_set_intv(uint16_t intv);
extern int g5_data_get_intv(void);
extern void g5_data_set_pendflag(int flag);

#endif