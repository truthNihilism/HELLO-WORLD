#ifndef __FOTON_API_H__
#define __FOTON_API_H__
int get_foton_time_st(void );
uint32_t ft_get_cell_cnt(void);
uint32_t ft_get_temp_cnt(void);
extern int ft_set_addr(const char *url, uint16_t port);
extern int ft_set_vin(const char *vin);
extern int ft_set_datintv(uint16_t period);
extern int ft_set_regintv(uint16_t period);
extern int ft_set_timeout(uint16_t timeout);
extern int ft_init(INIT_PHASE phase);
extern int ft_run(void);

extern void ft_clean_odo_back(const unsigned char* buf);
#endif