
#ifndef   __INTERNAL_SIGNALS_H__
#define   __INTERNAL_SIGNALS_H__

#include "log_038.h"
#include "foton_data.h"

typedef enum
{
    INTERN_SIG_ON               = 0x01,
    INTERN_SIG_ACC,
    INTERN_SIG_KL30             = 0x05,
    INTERN_SIG_CAN1_BUSOFF      = 0x0B,
    INTERN_SIG_CAN2_BUSOFF,
    INTERN_SIG_CAN3_BUSOFF,
    INTERN_SIG_CAN1_BUSOFF_SLOW,
    INTERN_SIG_CAN2_BUSOFF_SLOW,
    INTERN_SIG_CAN3_BUSOFF_SLOW,
    INTERN_SIG_WAKESRC          = 0x1A,
    INTERN_SIG_WORKVOLTAGE,
    INTERN_SIG_IO_WKUP_SRC,
    INTERN_SIG_CL_RST           = 0x28,
}internal_sig_table;

#define FT_MAX_INTERNAL_SIG (48)

typedef struct
{
    int sigMap[FT_MAX_INTERNAL_SIG];
} ft_internal_t;

extern int ft_data_parse_internal(ft_info_t *ftinf, int sigid, const char *sfx);
extern int internal_sig_get_on(void);
extern int internal_sig_get_acc(void);
double internal_sig_get_workvolt(void);
extern int internal_sig_get_cl_rst(void);
extern int internal_sig_get_by_id(unsigned int id);
extern int internal_sig_get_wakesrc(void);
#endif

