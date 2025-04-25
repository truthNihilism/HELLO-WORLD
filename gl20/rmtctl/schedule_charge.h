#ifndef __SCHEDULE_CHARGE_H__
#define __SCHEDULE_CHARGE_H__

#include <stdint.h>
#include "global.h"
#include "init.h"
#include "gl20_rmtctl.h"
#include "gl20_pb_codec.h"
#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include "gl20_rmtctl.h"

typedef struct 
{ 
    uint8_t   scheduleSt;
    uint8_t   scheduleRepeat;
    uint64_t  scheduletime; 
    rmtctl_cmd_param schedule_param;
    rmtctl_command_ack schedule_ack;
}scheduleChr_Info;


typedef enum
{
    NO_CHRSCHEDULE = 0,         /* 无充电预约 */
    CHRSCHEDULEING,             /* 充电预约中 */
    CHRSCHEDULE_EXECTING,       /* 充电预约执行中   */
}SCHEDULECHR_ST;

typedef enum
{
    CHRSCHEDULE_NONE = 0,       /* 无预约 */
    CHRSCHEDULE_ONCE,           /* 预约一次 */
    CHRSCHEDULE_DOUBLE,         /* 重复预约   */
}REPEAT_ST;



extern int rmtctl_cmd_scheduchrparam(VehicleParam_CommandParam *commandparam, rmtctl_cmd_param *param);
extern int rmtctl_command_scheduleChr_send(Rmtctl_Comm_Cmd *rmtctl_cmd, scheduleChr_Info *schedulecar_param);
extern int rmtctl_init_schedulechrinfo(Rmtctl_Comm_Cmd            *rmtctl_param);
extern SCHEDULECHR_ST get_scheduleChrSt(void);
extern int set_scheduleChrSt(SCHEDULECHR_ST       st);
extern scheduleChr_Info* get_scheduleChrinfo(void);
extern uint64_t get_scheduleChrtime(void);
extern int rmtctl_scheduleChr_clear(void);
extern int rmtctl_scheduleChr_cancel(void);
extern int save_schedulechr_to_emmc(void);
extern int renew_scheduleChrinfo(scheduleChr_Info *scheduleinfo);
extern int set_scheduleChrAck(rmtctl_command_ack *scheduack);    
extern uint8_t get_scheduleChrRpeat(void);
extern uint8_t set_scheduleChrRpeat(uint8_t repeat);

#endif
