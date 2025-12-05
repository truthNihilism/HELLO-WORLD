
#ifndef   __INTERNAL_SIGNALS_H__
#define   __INTERNAL_SIGNALS_H__

#include "log_038.h"
#include "foton_data.h"

typedef enum
{
    INTERN_MPU_NM_MODE_NONE,               /*表示没有进入NM(网络管理)时的状态*/
    INTERN_MPU_MODE_BUS_SLEEP,
    INTERN_MPU_MODE_PRE_SLEEP,
    INTERN_MPU_MODE_REPEAT_MSG,
    INTERN_MPU_MODE_REPEAT_MSG_IMMEDIATE,
    INTERN_MPU_MODE_NORMAL,
    INTERN_MPU_MODE_READY_SLEEP,
} INTERN_NM_MODE_MPU;

typedef enum
{
    INTERN_SIG_ON                   = 0x01,
    INTERN_SIG_ACC                  = 0x02,
    INTERN_SIG_KL30                 = 0x05,
    INTERN_SIG_CAN1_BUSOFF          = 0x0B,
    INTERN_SIG_CAN2_BUSOFF          = 0x0C,
    INTERN_SIG_CAN3_BUSOFF          = 0x0D,
    INTERN_SIG_CAN1_BUSOFF_SLOW     = 0x0E,
    INTERN_SIG_CAN2_BUSOFF_SLOW     = 0x0F,
    INTERN_SIG_CAN3_BUSOFF_SLOW     = 0x10,
    INTERN_SIG_WAKESRC              = 0x1A,
    INTERN_SIG_NM_STATE             = 0x1B,
    INTERN_SIG_WORKVOLTAGE          = 0x1C,//主电电压
    INTERN_SIG_CL_RST               = 0x28,
    INTERN_SIG_IO_WKUP_SRC          = 0x29,
    INTERN_SIG_LCCTRL_RST           = 0x2A,
}internal_sig_table;

#define FT_MAX_INTERNAL_SIG (48)
#define INTERN_WAKESRC_PW_BIT           0x08//当前唤醒源中搭铁检测占位
typedef struct
{
    int sigMap[FT_MAX_INTERNAL_SIG];
} ft_internal_t;

extern int ft_data_parse_internal(ft_info_t *ftinf, int sigid, const char *sfx);
extern int internal_sig_get_on(void);
extern int internal_sig_get_acc(void);
double internal_sig_get_workvolt(void);
extern int internal_sig_get_cl_rst(void);
extern int internal_sig_get_lcctrl_rst(void);
extern int internal_sig_get_by_id(unsigned int id);
extern int internal_sig_get_wakesrc(void);
extern int internal_sig_NM_LogStCheck(void);
extern int internal_sig_get_NMState(void);
#endif

