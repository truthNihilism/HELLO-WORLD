#ifndef __LCCTRL_CAN_H__
#define __LCCTRL_CAN_H__
#include "init.h"
#include "init_038.h"

typedef enum
{
    LCCTRL_DBC_BCM_CMD_RESULT_ID = 0,   //LC0000
    LCCTRL_DBC_BCM_RANDOM ,             //unuse
    LCCTRL_DBC_BCM_NM_ID,               //unuse
    LCCTRL_DBC_SIG_MAX,
} ctrl_dbc_sig_idx_t;

typedef enum
{
    LCCTRL_CAN_TYP_EVENT = 0x00f0,		//Event message
    LCCTRL_CAN_TYP_MIX,					//Mixed message
    LCCTRL_CAN_TYP_MAX,
} ctrl_can_typ;

typedef struct
{
    ctrl_can_typ typ;					//CAN mes type
    unsigned int id;					//CAN ID
    unsigned char port;					//CAN Message sending port
    unsigned char data[16];				//CAN Message datas
    unsigned char len;					//CAN packet length
    unsigned char times_event;			//Number of times event messages are sent
    unsigned int period;				//Period cycle of Event message sending 
} ctrl_can_msg_info_t;

int lcctrl_can_init(INIT_PHASE phase);
int lcctrl_get_dbc_sig_val(int ctrl_sig_idx, double *val, unsigned int timeout);
int lcctrl_send_brd_info_to_mcu(ctrl_can_msg_info_t *caninfo);

#endif //__LCCTRL_CAN_H__

