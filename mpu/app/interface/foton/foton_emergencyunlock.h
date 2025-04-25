#ifndef __FOTON_EMERGENCYUNLOCK_H__
#define __FOTON_EMERGENCYUNLOCK_H__

#include "foton_lockcar.h"
#define PASSWD_LENGTH     4
#define ONTIMEOUT         60000    //60s
typedef enum
{
    FOTON_EMERGENCY_UNLOCK_INIT = 0,
	FOTON_EMERGENCY_UNLOCK_CHECK,
	FOTON_EMERGENCY_UNLOCK_WAITPASSWD,
	FOTON_EMERGENCY_UNLOCK_COMMAND,
	FOTON_EMERGENCY_UNLOCK_WAITRESULT,
	FOTON_EMERGENCY_UNLOCK_WAITONCHANGE,
	
} FOTON_EMERGENCY_UNLOCK_STAGE;

typedef enum
{
    FOTON_INPUTPASSWD_INIT = 0,
	FOTON_INPUTPASSWD_BRAKE,
	FOTON_INPUTPASSWD_CONFIRM,
} FOTON_EMERGENCY_UNLOCK_INPUTWD;	

typedef enum
{
    FOTON_EMERGENCY_UNLOCK_RUNNING = 0,
	FOTON_EMERGENCY_UNLOCK_FINISH,	
} FOTON_EMERGENCY_UNLOCK_CMD;	

typedef enum
{
    FOTON_EMERGENCY_UNLOCK_FAIL = 0,
	FOTON_EMERGENCY_UNLOCK_SUCCESS,	
} FOTON_EMERGENCY_UNLOCK_RESULT;	

extern void foton_emergency_unlock_datesync(foton_lc_sync_msg *data);
extern uint8_t foton_emergency_unlock_state(void);
extern void foton_reset_emergency_unlock(void);
extern void foton_set_emergency_time(unsigned short time);
extern int ft_emergency_unlock_init(int phase);
extern void ft_emergency_unlock_main(ft_stat_t *state);
extern void foton_emergency_unlock_creatkey(int data);
extern void foton_set_flowid(void);

#endif



