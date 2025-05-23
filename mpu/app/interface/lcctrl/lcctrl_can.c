#include "lcctrl_can.h"
#include "init.h"
#include "can_api.h"
#include "tcom_api.h"
#include "lcctrl.h"
#include "lcctrl_can.h"
#include "scom_api.h"
#include "timer.h"

/* MAX number of related remote control signals in DBC */
#define LCCTRL_SIGNAL_CNT_MAX (5) //Up to 256 control-related signaling chanels

typedef struct _lcctrl_dbc_info_t
{
    int ctrl_sig[LCCTRL_SIGNAL_CNT_MAX];
    struct _lcctrl_dbc_info_t *next;
} lcctrl_dbc_info_t;
static lcctrl_dbc_info_t  lcctrl_dbc_infmem[2];
static lcctrl_dbc_info_t *lcctrl_dbc_inf;
static int lcctrl_dbc_flag;

/**
 * Get control-related (C00XX suffix in DBC file) DBC channel values
 * @param[in]    ctrl_sig_idx-----get the value from the channel (defined in ctrl_dbc_sig_idx_t)
 * @param[out]   val------------- Returns the acquired value
 * @return       0: Send success - 1: Input parameter error - 2: Acquisition failure, including unloaded DBC   
 * @ref
 * @see
 * @note         Control-related values can only be obtained through this interface
*/
int lcctrl_get_dbc_sig_val(int ctrl_sig_idx, double *val, unsigned int timeout)
{
    if (ctrl_sig_idx >= LCCTRL_DBC_SIG_MAX)
    {
        return -1;
    }

    if (NULL == lcctrl_dbc_inf)
    {
        log_e(LOG_LCCTRL, "DBC file is not loaded");
        return -2;
    }

    if (0 == lcctrl_dbc_inf->ctrl_sig[ctrl_sig_idx])
    {
        log_e(LOG_LCCTRL, "contrl index %d not defined in DBC file", ctrl_sig_idx);
        return -1;
    }

	if(timeout == 0)	//timout: 0 -----No overtime judgment is made.
	{
		return 0;
	}else if(tm_get_time() - (dbc_get_signal_last_uptime(lcctrl_dbc_inf->ctrl_sig[ctrl_sig_idx])) > timeout)
	{
		return 1;
	}

	*val = dbc_get_signal_value(lcctrl_dbc_inf->ctrl_sig[ctrl_sig_idx]);
	
    return 0;
}

/**
 * Send CAN data information to MCU CAN bus
 * @param[in]    caninfo CAN data information to be sent
 * @return       0: Send Successfully - 1: Parameter Error - 2: MPU and MCU Communication Error
 * @ref          scom_msg_def.h
 * @see
 * @note
*/
int lcctrl_send_brd_info_to_mcu(ctrl_can_msg_info_t *caninfo)
{
    int len = 0;

    if (NULL == caninfo)
    {
        log_e(LOG_LCCTRL, "caninfo pointer is NULL");
        return -1;
    }

    if ( caninfo->typ > LCCTRL_CAN_TYP_MAX || caninfo->len > 16 || caninfo->port > 4 )
    {
        log_e(LOG_LCCTRL, "caninfo parameter error");
        return -1;
    }

    unsigned char buf[64];
    len = sizeof(ctrl_can_msg_info_t);
    memcpy(buf, (unsigned char*)caninfo, sizeof(ctrl_can_msg_info_t));

    if (scom_tl_send_frame(SCOM_TL_CMD_CUSTOM_CAN_SEND, SCOM_TL_SINGLE_FRAME, 0, buf, len))
    {
        log_e(LOG_LCCTRL, "Fail to send msg to MCU");
        return -2;
    }

    return 0;
}

/*******************************************************************************************************************
 * Resolve channel suffixes when loading DBC files
 * @param[in]    info     carlockinf
 * @param[in]    sigid----Index of channels parsed in DBC module channel list
 * @param[in]    sigidsfx-Suffix string
 * @return       0: No parsing to the specified;	suffix other: This parsed suffix length
 * @ref          can_dbc.c
 * @see
 * @note         Controlling the suffix of the relevant channel is "CXXXX", 
 				 note: the return value of the function must be the length of the suffix character parsed this time.
********************************************************************************************************************/
static int lcctrl_parse_surfix(lcctrl_dbc_info_t *dbcinf, int sigid, const char *sfx)
{
    uint32_t type, index;

    assert(sigid > 0 && sfx != NULL);

    if (2 != sscanf(sfx, "LC%2x%2x", &type, &index))
    {
        return 0;
    }

    //Temporary Appointment-----type 00: the control channel
    if (0 == type)
    {
        log_o(LOG_LCCTRL, "konwn local ctrl signal %s", sfx);
        dbcinf->ctrl_sig[index] =  sigid;
    }
    else
    {
        log_e(LOG_LCCTRL, "unkonwn local ctrl signal %s", sfx);
    }

    return 1;
}


/*****************************************************************************************************************
 * CANdbc callback
 * @param[in]    event    Event type
 * @param[in]    arg1     DBC Chanel ID
 * @param[in]    arg2     Transferred parameters
 * @return
 * @ref          can_dbc.c
 * @see
 * @note         needs to be returned immediately, called by the CAN-DBC module,
 				 and can not do time-consuming work in this function.
******************************************************************************************************************/
int lcctrl_dbc_cb(uint32_t event, uint32_t arg1, uint32_t arg2)
{
    int ret = 0;
    int i = 0;
    static lcctrl_dbc_info_t *rld = NULL;

    switch (event)
    {
        case DBC_EVENT_RELOAD:
            {
                lcctrl_dbc_info_t *next;

                rld = lcctrl_dbc_inf == NULL ? lcctrl_dbc_infmem : lcctrl_dbc_inf->next;
                next = rld->next;
                memset(rld, 0, sizeof(lcctrl_dbc_info_t));
                rld->next = next;
                break;
            }

        case DBC_EVENT_SURFIX:
            if (rld)
            {
                ret = lcctrl_parse_surfix(rld, (int)arg1, (const char *)arg2);
            }

            break;

        case DBC_EVENT_DEFINE://BA string
            if (rld)
            {
                //lcctrl_dbc_parse_define(rld, (const char *)arg1);
            }

            break;

        case DBC_EVENT_FINISHED:
            if (rld && arg1 == 0)
            {
                lcctrl_dbc_inf = rld;
            }

            for (i = 0; i < LCCTRL_SIGNAL_CNT_MAX; i++)
            {
                if (0 != lcctrl_dbc_inf->ctrl_sig[i])
                {
                    #ifdef FUNC_CAR_38_DBC
                    dbc_set_signal_flag(lcctrl_dbc_inf->ctrl_sig[i], lcctrl_dbc_flag);
                    #endif
                }
            }

            rld = NULL;
            break;

        case DBC_EVENT_UPDATE:
            //id_tmp = (int)arg1;

            break;

        case DBC_EVENT_RESET://can overtime
            log_i(LOG_LCCTRL, "can timeout");
            break;
        default:
            break;
    }

    return ret;
}

int lcctrl_can_init(INIT_PHASE phase)
{
    int ret = 0;

    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            /* init DBC information */
            //memset(lcctrl_dbc_infmem, 0, sizeof(lcctrl_dbc_infmem));
            //lcctrl_dbc_infmem[0].next = lcctrl_dbc_infmem + 1;
            //lcctrl_dbc_infmem[1].next = lcctrl_dbc_infmem;
            lcctrl_dbc_inf = NULL;
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
            //ret |= dbc_register_callback(lcctrl_dbc_cb);
            //ret |= can_register_callback(lcctrl_data_can_cb);
            //lcctrl_dbc_flag =  dbc_request_flag();
            break;
    }

    return ret;
}

