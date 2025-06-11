#ifndef __GB32960_API_H__
#define __GB32960_API_H__

typedef enum
{
    GB_NOT_ALLOW_LOGIN = 0,
    GB_ALLOW_LOGIN,
}GB_LOGIN_ALLOW_ST;

extern int gb_set_addr(const char *url, uint16_t port);
extern int gb_set_vin(const char *vin);
extern int gb_set_datintv(uint16_t period);
extern int gb_set_regintv(uint16_t period);
extern int gb_set_timeout(uint16_t timeout);
extern int gb_init(INIT_PHASE phase);
extern int gb_run(void);
extern int gb_data_warn_stat(void);
extern int gb_get_pendflag(void);
extern void foton_engine_msg_check(CAN_MSG * pMsg);
extern int gb_get_enable(uint8_t *enable);
extern int gb_set_enable(uint8_t enable);
extern int gb_get_url(char *tmpstr);
extern int gb_get_port(uint16_t *port);

extern int nevlink0_set_addr(const char *url, uint16_t port);
extern int nevlink0_set_vin(const char *vin);
extern int nevlink0_set_datintv(uint16_t period);
extern int nevlink0_set_regintv(uint16_t period);
extern int nevlink0_set_timeout(uint16_t timeout);
extern int nevlink0_init(INIT_PHASE phase);
extern int nevlink0_run(void);
extern int nevlink0_get_enable(uint8_t *enable);
extern int nevlink0_set_enable(uint8_t enable);
extern int nevlink0_get_url(char *tmpstr);
extern int nevlink0_get_port(uint16_t *port);

extern int nevlink1_set_addr(const char *url, uint16_t port);
extern int nevlink1_set_vin(const char *vin);
extern int nevlink1_set_datintv(uint16_t period);
extern int nevlink1_set_regintv(uint16_t period);
extern int nevlink1_set_timeout(uint16_t timeout);
extern int nevlink1_init(INIT_PHASE phase);
extern int nevlink1_run(void);
extern int nevlink1_get_enable(uint8_t *enable);
extern int nevlink1_set_enable(uint8_t enable);
extern int nevlink1_get_url(char *tmpstr);
extern int nevlink1_get_port(uint16_t *port);

extern void gb_zk_data_in(uint8_t* buf,uint32_t length,uint32_t seq);
extern void gb_0_zk_data_in(uint8_t* buf,uint32_t length,uint32_t seq);
extern void gb_1_zk_data_in(uint8_t* buf,uint32_t length,uint32_t seq);

extern int gb_get_enable_st();
extern int nevlink0_get_enable_st();
extern int nevlink1_get_enable_st();
extern int gb_do_config_regintv(uint16_t regintv);
extern int gb_do_config_regintv0(uint16_t regintv);
extern int gb_do_config_regintv1(uint16_t regintv);

extern int g5_set_addr(const char *url, uint16_t port);
extern int g5_set_vin(const char *vin);
extern int g5_set_datintv(uint16_t period);
extern int g5_set_regintv(uint16_t period);
extern int g5_set_timeout(uint16_t timeout);
extern int g5_init(INIT_PHASE phase);
extern int g5_run(void);

#endif