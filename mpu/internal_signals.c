#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <stdio.h>
#include <stdbool.h>
#include <sys/types.h>
#include "timer.h"
#include "internal_signals.h"
#include "dbc.h"

extern ft_info_t * ft_inf;

ft_internal_t  internal;

int ft_data_parse_internal(ft_info_t *ftinf, int sigid, const char *sfx)
{
    uint32_t gbtype, gbindex;

    if (2 != sscanf(sfx, "H%1x%3x", &gbtype, &gbindex))
    {
        return 0;
    }
    
    switch (gbtype)
    {
        case FT_DATA_VEHIINFO:
            if (gbindex < FT_MAX_INTERNAL_SIG)
            {
                internal.sigMap[gbindex] = sigid;
                //printf(" internal : %u, %u\n\n", gbindex, sigid);
            }
            break;

        default:
            log_e(LOG_FOTON, "unknown type %s", sfx);
            break;
    }

    return 5;
}

int internal_sig_get_on(void)
{
    if(ft_inf)
    {
        int id_on = internal.sigMap[INTERN_SIG_ON];
        int id_kl30 = internal.sigMap[INTERN_SIG_KL30];
        if( id_kl30 && id_on )
        {
            const dbcsig_t * sig_on = dbc_getsig(id_on);
            const dbcsig_t * sig_kl30 = dbc_getsig(id_kl30);
            if(sig_kl30 && sig_on)
            {
                if(sig_kl30->hold_val && sig_on->hold_val)
                {
                    return 1;
                }
            }
        }
    }

    return 0;
}

int internal_sig_get_acc(void)
{
    if(ft_inf)
    {
        int id_acc = internal.sigMap[INTERN_SIG_ACC];
        int id_kl30 = internal.sigMap[INTERN_SIG_KL30];
        if( id_kl30 && id_acc )
        {
            const dbcsig_t * sig_acc = dbc_getsig(id_acc);
            const dbcsig_t * sig_kl30 = dbc_getsig(id_kl30);
            if(sig_kl30 && sig_acc)
            {
                if(sig_kl30->hold_val && sig_acc->hold_val)
                {
                    return 1;
                }
            }
        }
    }

    return 0;
}

double internal_sig_get_workvolt(void)
{
    if(ft_inf)
    {
        int id_workvolt = internal.sigMap[INTERN_SIG_WORKVOLTAGE];
        if( id_workvolt )
        {
            const dbcsig_t * sig_workvolt = dbc_getsig(id_workvolt);
            if(sig_workvolt)
            {
                return sig_workvolt->curr_val;

            }
        }
    }
    return 0;
}

int internal_sig_get_cl_rst(void)
{
    if(ft_inf)
    {
        int cl_rst = internal.sigMap[INTERN_SIG_CL_RST];
        if( cl_rst )
        {
            const dbcsig_t * sig_cl_rst = dbc_getsig(cl_rst);
            if(sig_cl_rst)
            {
                return sig_cl_rst->curr_val;
            }
        }
    }
    return 0;
}

int internal_sig_get_lcctrl_rst(void)
{
    if(ft_inf)
    {
        int cl_rst = internal.sigMap[INTERN_SIG_LCCTRL_RST];
        if( cl_rst )
        {
            const dbcsig_t * sig_cl_rst = dbc_getsig(cl_rst);
            if(sig_cl_rst)
            {
                return sig_cl_rst->curr_val;
            }
        }
    }
    return 0;
}
int internal_sig_get_by_id(unsigned int id)
{
    if( ft_inf && id < FT_MAX_INTERNAL_SIG )
    {
        int cl_rst = internal.sigMap[id];
        if( cl_rst )
        {
            const dbcsig_t * sig_cl_rst = dbc_getsig(cl_rst);
            if(sig_cl_rst)
            {
                return sig_cl_rst->curr_val;
            }
        }
    }
    return 0;
}

int internal_sig_get_wakesrc(void)
{
    if(ft_inf)
    {
        int wakesrc = internal.sigMap[INTERN_SIG_WAKESRC];
        if( wakesrc )
        {
            const dbcsig_t * sig_wakesrc = dbc_getsig(wakesrc);
            if(sig_wakesrc)
            {
                return sig_wakesrc->curr_val;
            }
        }
    }
    return 0;
}

int internal_sig_get_NMState(void)
{
    if(ft_inf)
    {
        int NM_state = internal.sigMap[INTERN_SIG_NM_STATE];
        if( NM_state )
        {
            const dbcsig_t * sig = dbc_getsig(NM_state);
            if(sig)
            {
                return sig->curr_val;
            }
        }
    }
    return 0;
}

int internal_sig_NM_LogStCheck(void)
{
    switch( internal_sig_get_NMState() )
    {
        case INTERN_MPU_MODE_BUS_SLEEP:// bus sleep mode mean can-bus is slient
        case INTERN_MPU_NM_MODE_NONE:
        case INTERN_MPU_MODE_PRE_SLEEP:
        case INTERN_MPU_MODE_NORMAL:
        case INTERN_MPU_MODE_READY_SLEEP:
            return 0;
        break;
        default:
            return 1;
        break;
    }
}
