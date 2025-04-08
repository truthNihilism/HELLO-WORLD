#ifndef __SCHEDULE_DATA_H__
#define __SCHEDULE_DATA_H__

#include <stdint.h>
#include "global.h"
#include "init.h"
#include "gl20_rmtctl.h"
#include "gl20_pb_codec.h"
#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include "gl20_rmtctl.h"


#define SCHEDULECAR_COUNT_MAX 2
#define SCHEDULECAR_FUNCTION_LENMAX 64

#define SCHEDULECAR_DURATION_TIMES_S  (20*60) //20min
#define SCHEDULECAR_DURATION_TIMES_MS (20*60*1000) //20min
typedef struct 
{ 
    uint8_t   scheduleSt;
    uint8_t   schedule_count;
	uint8_t   schedule_stop;
    uint64_t  scheduletime; 
    uint64_t  scheduexecutime; 
    uint8_t   tspservid[SCHEDULECAR_COUNT_MAX];
    uint8_t   commandid[SCHEDULECAR_COUNT_MAX];
    rmtctl_cmd_param schedule_param[SCHEDULECAR_COUNT_MAX];
    rmtctl_command_ack schedule_ack;
}scheduleCar_Info;


typedef enum
{
    NO_SCHEDULE = 0,         /* 无预约 */
    SCHEDULEING,             /* 预约中 */
    IMMEDIATE_EXECTING,      /* 立即预约执行中 */
    SCHEDULE_EXECTING,       /* 预约执行中   */
}SCHEDULECAR_ST;
typedef enum
{
	NONE,
	SCHEDUING,
	EXECUTING,
	EXECUTEND,
}SCHEDULECAR_EXECUT_ST;

typedef struct 
{ 
    uint8_t   tspservid;
    uint8_t   commandid;
    char      function[SCHEDULECAR_FUNCTION_LENMAX]; 
}schedule_convert_Info;


extern SCHEDULECAR_ST get_scheduleSt(void);
extern int renew_scheduleinfo(scheduleCar_Info *scheduleinfo);
extern scheduleCar_Info* get_scheduleinfo(void);
extern uint64_t get_scheduletime(void);
extern int set_scheduletime(uint64_t times);
extern int set_scheduleSt(SCHEDULECAR_ST      st);
extern int set_scheduleAck(rmtctl_command_ack * scheduack);
extern int rmtctl_scheduleCar_result(void);
extern int save_scheduleinfo_to_emmc(void);
extern int rmtctl_scheduleCar_clear(void);
extern int rmtctl_init_schedulecarinfo(Rmtctl_Comm_Cmd *rmtctl_param);
extern int rmtctl_cmd_ScheduleCar_commandparam(VehicleParam_ScheduleCarControl *vehicle_schedulecarcontrol, scheduleCar_Info *schedulecar);
extern int rmtctl_command_scheduleCar_send(Rmtctl_Comm_Cmd *rmtctl_cmd , scheduleCar_Info *schedulecar_param);
extern int rmtctl_scheduleCar_cancel(void);
extern int rmtctl_VehicleParam_scheduleStatus_set(VehicleParam *des);
extern int set_schedule_executiontime(uint64_t times);
extern int rmtctl_scheduleCar_saveresult(void);
extern uint8_t get_schedule_stop(void);
extern int set_schedule_stop(uint8_t setval);
extern uint64_t get_schedule_executiontime(void);


#endif
