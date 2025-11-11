#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include <stdlib.h>
#include <pthread.h>
#include <stdio.h>
#include "predef.h"
#include "init.h"
#include "systime.h"
#include "log.h"
#include "shell.h"
#include "task.h"
#include "can.h"
#include "dbc.h"
#include "init.h"
#include "commonapi/ModuleCanTpClientImpl.h"
#include "param.h"
#include "gl_fun_config.h"
#include "fota.h"
 

extern uint32_t j1939tp_get_pgn(uint32_t msgid);

static void cancb_CANDBC(unsigned event, long arg1, long arg2)
{
    //INFOR("cancb_dbcproc! event = %u,arg1 =%d",event,arg1);
    cancb_dbcproc( event, arg1, arg2);
}
DECLARE_CANCB(CANDBC);

#if 0
EX_DECLARE_DBCCB(gl20_data);
EX_DECLARE_DBCCB(selfdiag_dbcdata);
EX_DECLARE_DBCCB(trip_dbcdata);
EX_DECLARE_DBCCB(notifi_data);
#endif
EX_DECLARE_DBCCB(ft_data_dbc_cb);
EX_DECLARE_DBCCB(gb_data_dbc_cb);
EX_DECLARE_DBCCB(gb_0_data_dbc_cb);
EX_DECLARE_DBCCB(gb_1_data_dbc_cb);
EX_DECLARE_DBCCB(ft_big_data_dbc_cb);
#ifdef FOTON_G5_CHECK
EX_DECLARE_DBCCB(g5_data_dbc_cb);
#endif
#ifdef FOTON_GB32960_INSPECTION
EX_DECLARE_DBCCB(gb_data);
#endif

#if 0
EX_DECLARE_DBCFLAG(gl20_notifi);
EX_DECLARE_DBCFLAG(gl20_notifi_end);
EX_DECLARE_DBCFLAG(gl20_trigger);
EX_DECLARE_DBCFLAG(trip_flag);
EX_DECLARE_DBCFLAG(gl20_mcustatus);
EX_DECLARE_DBCFLAG(gl20_vehstat_param);
EX_DECLARE_DBCFLAG(gl20_travel_data);
#endif
EX_DECLARE_DBCFLAG(ft_warn);
EX_DECLARE_DBCFLAG(ft_adapt);
EX_DECLARE_DBCFLAG(gb_warnflag);
EX_DECLARE_DBCFLAG(link0_warnflag);
EX_DECLARE_DBCFLAG(link1_warnflag);
#ifdef FOTON_GB32960_INSPECTION
EX_DECLARE_DBCFLAG(gb_warn);
#endif
    
static int  init_candbccb(void)
{
    int ret = 0;

    printf(" [L5_STARTUP] init_candbccb in\n");
#if 0
    ret = dbccb_resigster((dbccb_t *)DBCCB_NODE(gl20_data),1);
    ret |= dbccb_resigster((dbccb_t *)DBCCB_NODE(selfdiag_dbcdata),1);
    ret |= dbccb_resigster((dbccb_t *)DBCCB_NODE(trip_dbcdata),1);
    ret |= dbccb_resigster((dbccb_t *)DBCCB_NODE(notifi_data),1);
#endif

    ret |= dbccb_resigster((dbccb_t *)DBCCB_NODE(ft_data_dbc_cb),1);
    ret |= dbcflg_resigster((dbcflg_t *)DBCFLAG_NODE(ft_warn),1);
    ret |= dbcflg_resigster((dbcflg_t *)DBCFLAG_NODE(ft_adapt),1);
    ret |= dbcflg_resigster((dbcflg_t *)DBCFLAG_NODE(gb_warnflag),1);
    ret |= dbcflg_resigster((dbcflg_t *)DBCFLAG_NODE(link0_warnflag),1);
    ret |= dbcflg_resigster((dbcflg_t *)DBCFLAG_NODE(link1_warnflag),1);
    ret |= dbccb_resigster((dbccb_t *)DBCCB_NODE(gb_data_dbc_cb),1);
#ifdef FOTON_GB32960_INSPECTION
    ret |= dbcflg_resigster((dbcflg_t *)DBCFLAG_NODE(gb_warn),1);
    ret |= dbccb_resigster((dbccb_t *)DBCCB_NODE(gb_data),1);
#endif 
    ret |= dbccb_resigster((dbccb_t *)DBCCB_NODE(gb_0_data_dbc_cb),1);
    ret |= dbccb_resigster((dbccb_t *)DBCCB_NODE(gb_1_data_dbc_cb),1);
    ret |= dbccb_resigster((dbccb_t *)DBCCB_NODE(ft_big_data_dbc_cb),1);
#ifdef FOTON_G5_CHECK
    ret |= dbccb_resigster((dbccb_t *)DBCCB_NODE(g5_data_dbc_cb),1);
#endif   

#if 0
    ret |= dbcflg_resigster((dbcflg_t *)DBCFLAG_NODE(gl20_notifi),1);
    ret |= dbcflg_resigster((dbcflg_t *)DBCFLAG_NODE(gl20_notifi_end),1);
    ret |= dbcflg_resigster((dbcflg_t *)DBCFLAG_NODE(gl20_trigger),1);
    ret |= dbcflg_resigster((dbcflg_t *)DBCFLAG_NODE(trip_flag),1);
    ret |= dbcflg_resigster((dbcflg_t *)DBCFLAG_NODE(gl20_mcustatus),1);
    ret |= dbcflg_resigster((dbcflg_t *)DBCFLAG_NODE(gl20_vehstat_param),1);
	ret |= dbcflg_resigster((dbcflg_t *)DBCFLAG_NODE(gl20_travel_data),1);
#endif

    printf(" [L5_STARTUP] init_candbccb out\n");
    return ret;
}
DECLARE_INIT(candbccb);


EX_DECLARE_CANCB(CANDBC);
EX_DECLARE_CANCB(ft_data_can_cb);
EX_DECLARE_CANCB(fota_getcan);
EX_DECLARE_CANCB(gb_data_can_cb);
EX_DECLARE_CANCB(gb_0_data_can_cb);
EX_DECLARE_CANCB(gb_1_data_can_cb);
EX_DECLARE_CANCB(ft_spe_event_can_callback);
#ifdef FOTON_G5_CHECK
EX_DECLARE_CANCB(g5_data_can_cb);
#endif
#ifdef FOTON_GB32960_INSPECTION
EX_DECLARE_CANCB(gb_data);
EX_DECLARE_CANCB(gb32960_parse);
#endif
#if 0
EX_DECLARE_CANCB(gl20_data);
EX_DECLARE_CANCB(notifi_data);
EX_DECLARE_CANCB(svt_data);
EX_DECLARE_CANCB(trip_candata);
EX_DECLARE_CANCB(gl20_digital_key_can);
EX_DECLARE_CANCB(gl20_carlockcan);
EX_DECLARE_CANCB(gl20_rmtctl_can);
EX_DECLARE_CANCB(IDPS);
EX_DECLARE_CANCB(can_ids);
#endif

static int init_cancb(void)
{
    int ret = 0;

    printf(" [L5_STARTUP] init_cancb in\n");
    
    ret = cancb_resigster((cancb_t *)CANCB_NODE(CANDBC),1);
    ret |= cancb_resigster((cancb_t *)CANCB_NODE(ft_data_can_cb),1);
    ret |= cancb_resigster((cancb_t *)CANCB_NODE(gb_data_can_cb),1);
    ret |= cancb_resigster((cancb_t *)CANCB_NODE(gb_0_data_can_cb),1);
    ret |= cancb_resigster((cancb_t *)CANCB_NODE(gb_1_data_can_cb),1);
    ret |= cancb_resigster((cancb_t *)CANCB_NODE(ft_spe_event_can_callback),1);
#ifdef FOTON_G5_CHECK
    ret |= cancb_resigster((cancb_t *)CANCB_NODE(g5_data_can_cb),1);
#endif
#if 0
    ret |= cancb_resigster((cancb_t *)CANCB_NODE(gl20_data),1);
    ret |= cancb_resigster((cancb_t *)CANCB_NODE(notifi_data),1);
    ret |= cancb_resigster((cancb_t *)CANCB_NODE(svt_data),1);
    ret |= cancb_resigster((cancb_t *)CANCB_NODE(gl20_digital_key_can),1);
    ret |= cancb_resigster((cancb_t *)CANCB_NODE(gl20_carlockcan),1);
    ret |= cancb_resigster((cancb_t *)CANCB_NODE(gl20_rmtctl_can),1);
#endif
    ret |= cancb_resigster((cancb_t *)CANCB_NODE(fota_getcan),1);
#ifdef FOTON_GB32960_INSPECTION
    ret |= cancb_resigster((cancb_t *)CANCB_NODE(gb_data),1);
    ret |= cancb_resigster((cancb_t *)CANCB_NODE(gb32960_parse),1);
#endif

    printf(" [L5_STARTUP] init_cancb out\n");
    return ret;
}
DECLARE_INIT(cancb);

static unsigned auth_msgid = 0;
static unsigned pmslockinfor_msgid = 0;
static unsigned carlock_on_msgid = 0;

static int init_cantp(void)
{
    int ret = 0;
   // char dbcpath[256]={0};
   
    printf(" [L5_STARTUP] init_cantp in\n");
    //moduleCanTp_register_client("moduleCanTp_Client_GL20");
    //moduleCanTp_Can_msg_subscribe(moduleCanTp_Can_msg_subscribe_callback);
    // if(!param_get_by_id_string(PARA_CFG_DBC_PATH, dbcpath,sizeof(dbcpath)))
    // {
    //     ret = init_dbc(dbcpath);
    // }

    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_AUTH_MSGID,&auth_msgid,sizeof(auth_msgid));
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_PMSLOCKINFOR_MSGID,&pmslockinfor_msgid,sizeof(pmslockinfor_msgid));
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_ON_MSGID,&carlock_on_msgid,sizeof(carlock_on_msgid));

    INIT_INFO("auth_msgid:%X,pmslockinfor_msgid:%X,carlock_on_msgid:%X",auth_msgid,pmslockinfor_msgid,carlock_on_msgid);

    printf(" [L5_STARTUP] init_cantp out\n");
    return ret;
}
DECLARE_INIT(cantp);


void XPCCALL_Thread_Create(void *(*func)(void *))
{
    WARNN("XPCCALL_Thread_Create");
    pthread_t thread;
    pthread_create(&thread,NULL,func,NULL);
    pthread_detach(thread);
}

int gl20_can_fitter(uint32_t id)
{
#ifdef FOTON_AEBS_DWARN
    return 0;
#endif
#ifdef FOTON_CCS
    extern uint8_t ccs_tbl_get_validity(void);
    if(ccs_tbl_get_validity()) return 0;
#endif
    if(!canmess_fitter(id))return 0;
    if(id == (0x18FEF433|CAN_EXTEND_FLAG))return 0;//tire press check ,TPMS1
    if(id == 0x6E7)return 0;
    if(id == 0x111)return 0;
    if(id == auth_msgid) return 0;
    if(id == pmslockinfor_msgid) return 0;
    if(id == carlock_on_msgid) return 0;
    if(!fota_can_fitter(id))return 0;
#ifdef FOTON_DM1
    {
        uint32_t pgn = j1939tp_get_pgn(id);
        if(pgn == 0xEC00) return 0; /* such as ABS_0x1CECFF0B EPS_0x1CECFF13 ETC_0x1CECFF9E EHB_0x1CECFFDE ABS_0x98ECFF0B LDWS_0x98ECFFE8 AEB_0x98ECFFA0 */
        if(pgn == 0xEB00) return 0; /* such as ABS_0x1CEBFF0B EPS_0x1CEBFF13 ETC_0x1CEBFF9E EHB_0x1CEBFFDE ABS_0x98EBFF0B LDWS_0x98EBFFE8 AEB_0x98EBFFA0 */
        if(pgn == 0xFECA) return 0; /* such as ABS_0x18FECA0B EPS_0x18FECA13 ETC_0x18FECA9E FCS_0x18FECAA0 EHB_0x18FECADE LDWS_0x18FECAE8 */
    }
#endif
    if(id == (0x18FFE927|CAN_EXTEND_FLAG))return 0; //vdcu
    if(id == (0x18FFEA27|CAN_EXTEND_FLAG))return 0; //vdcu

    return -1;
}

static void task_CANCB(void)
{
    // cancb_task_crt();
    cancb_task_crt_fitter(gl20_can_fitter);
}
DECLARE_TASK(CANCB,TASK_TYPE_EXTERN);

