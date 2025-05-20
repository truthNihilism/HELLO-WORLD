#ifndef __NEVLINK1_H__
#define __NEVLINK1_H__

typedef enum
{
    GB_MSG_SOCKET = MPU_MID_NEVLINK1,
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

extern void gb_1_data_put_back(gb_pack_t *rpt);
extern void gb_1_data_put_send(gb_pack_t *rpt);
extern void gb_1_data_ack_pack(void);
extern void gb_1_data_flush_sending(void);
extern void gb_1_data_flush_realtm(void);
extern void gb_1_data_clear_report(void);
extern void gb_1_data_clear_error(void);
extern int gb_1_data_init(INIT_PHASE phase);
extern gb_pack_t *gb_1_data_get_pack(void);
extern void gb_1_data_emergence(int set);
extern int gb_1_data_nosending(void);
extern int gb_1_data_noreport(void);
extern void gb_1_data_set_intv(uint16_t intv);
extern int gb_1_data_get_intv(void);
extern void gb_1_data_set_pendflag(int flag);

extern int gb_link1_get_sleep_allow();
extern void gb_link1_set_sleep_allow(int value);
extern int gb_link1_get_login_allow();
extern void gb_link1_set_login_allow(int value);

extern int link1_cache_save_all(void);
#endif