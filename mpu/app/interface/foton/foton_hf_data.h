#ifndef __FOTON_HF_DATA__H_
#define __FOTON_HF_DATA__H_

#include "foton.h"
#include <stdint.h>

#define FT_HF_PACK_DATA_LENGTH        156


extern int ft_hfdata_init( INIT_PHASE phase );
extern void foton_hfdata_msg_report(ft_stat_t *state);
extern int ft_hfdata_do_send ( unsigned char type,unsigned char* data , int length , unsigned short event_id ,unsigned char dir);


#endif