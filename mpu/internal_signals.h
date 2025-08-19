
#ifndef   __INTERNAL_SIGNALS_H__
#define   __INTERNAL_SIGNALS_H__

#include "log_038.h"
#include "foton_data.h"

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
extern int internal_sig_get_wakesrc(void);
#endif

