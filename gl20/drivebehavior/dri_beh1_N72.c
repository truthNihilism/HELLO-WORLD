#include "dri_beh.h"
#include <inttypes.h>
#include <string.h>
#include "dbc.h"
#include "gl20_data_notifi.h"
#include "gl20_data.h"
#include "gl_fun_config.h"
#include "log.h"

/* ----------------------------------------------

    适应于N72等车型判断逻辑  

   ----------------------------------------------*/
#define MS2TOSG_N72		(0.102)     // m/s2 to g

// 获取横向加速度值
static double get_LongitudinalAcc_N72(void)
{
    double Accelaration = 0.0;
    gl20_notifi_t *gl20_dribehinf = get_gl20_notifi_info(); 
    if(gl20_dribehinf && gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_LONGITUDACC])
    {
       Accelaration = dbc_getsig(gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_LONGITUDACC])->curr_val; 
	   // m/s² 》》 g
    }
    // return (Accelaration * MS2TOSG_N72);
    return Accelaration;
}

// 急加减速
int inst_get_status_RapdidlyAccelerate_N72(uint64_t cantime)
{
    #define  JUDGE_ACCELER      0.28  //0.28g
    #define  JUDGE_DECELER      0.43  //0.43g 
    #define  JUDGE_RapdidlyAcc_TIMES        2000//300    // 单位:ms
    #define  JUDGE_Speed        10
    static uint64_t judge_utimestamp = 0;
    static uint64_t judge_dtimestamp = 0;
    static uint8_t  RapAcce_Trig = 0;
	static uint8_t  RapDeAcce_Trig = 0;

    if(!gl20_data_get_powermode())return 0;
    double Accelaration = get_LongitudinalAcc_N72();
    unsigned Speed = gl20_data_get_vehicle_speed();
    if(Speed > JUDGE_Speed)
    {
        if(Accelaration > JUDGE_ACCELER){ 
            judge_dtimestamp = 0;
            RapDeAcce_Trig = 0;
            if(judge_utimestamp == 0)judge_utimestamp = time_ms64();
            if(((judge_utimestamp + JUDGE_RapdidlyAcc_TIMES) <= time_ms64()) && (!RapAcce_Trig)){
                RapAcce_Trig = 1;
                WARNN("inst_get_status_RapdidlyAccelerate report");
                gl20_notification_save_realtm(VehicleParam_Notification_Reason_ACCELERATE, cantime);
            }
        }
        else if(Accelaration < (-JUDGE_DECELER)){ 
            judge_utimestamp = 0;
            RapAcce_Trig = 0;
            if(judge_dtimestamp == 0)judge_dtimestamp = time_ms64();
            if(((judge_dtimestamp + JUDGE_RapdidlyAcc_TIMES) <= time_ms64()) && (!RapDeAcce_Trig)){
                RapDeAcce_Trig = 1;
                WARNN("-inst_get_status_RapdidlyAccelerate report");
                gl20_notification_save_realtm(VehicleParam_Notification_Reason_DECELERATE, cantime);
            }
        }
        else{
            judge_utimestamp = 0;
            judge_dtimestamp = 0;
            RapAcce_Trig = 0;
            RapDeAcce_Trig = 0;
        }
    }
    return 0;
}


// 获取纵向加速度值
static uint32_t  get_LateralAccesleration_N72(void)
{
    uint32_t Accelaration = 0.0;
    gl20_notifi_t *gl20_dribehinf = get_gl20_notifi_info(); 
    if(gl20_dribehinf && gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_LATERALACC])
    {
       Accelaration = dbc_getsig(gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_LATERALACC])->curr_val;
    }
    // return (Accelaration * MS2TOSG_N72);
    return Accelaration;
}

// 急转弯
int inst_get_status_SharpBend_N72(uint64_t cantime)
{
    #define  JUDGE_SharpBend_ACCELER1      45   // 单位:°/s
    #define  JUDGE_SharpBend_ACCELER2      40   // 单位:°/s
    #define  JUDGE_SharpBend_ACCELER3      30   // 单位:°/s
    #define  JUDGE_SharpBend_TIMES        2000//300    // 单位:ms
    #define  JUDGE_Speed_Section1         30    //单位:km/h
    #define  JUDGE_Speed_Section2         55    //单位:km/h
    #define  JUDGE_Speed_Section3         70    //单位:km/h

    
    static uint64_t judge_utimestamp = 0;
    static uint64_t SharpBend_Trig_Last = 0;
    static uint8_t  SharpBend_Trig = 0;

    if(!gl20_data_get_powermode())return 0;
    uint32_t Accelaration = get_LateralAccesleration_N72();
    unsigned Speed = gl20_data_get_vehicle_speed();
    if(((Speed >= JUDGE_Speed_Section1) && (Speed < JUDGE_Speed_Section2) && (Accelaration > JUDGE_SharpBend_ACCELER1))
    || ((Speed >= JUDGE_Speed_Section2) && (Speed < JUDGE_Speed_Section3) && (Accelaration > JUDGE_SharpBend_ACCELER2))
    || ((Speed > JUDGE_Speed_Section3) && (Accelaration > JUDGE_SharpBend_ACCELER3)))
    {
        if(judge_utimestamp == 0)judge_utimestamp = time_ms64();
        if(((judge_utimestamp + JUDGE_SharpBend_TIMES) <= time_ms64()) && (!SharpBend_Trig)){
            SharpBend_Trig = 1;
        }
    }
    else
    {
        judge_utimestamp = 0;
        SharpBend_Trig = 0;
    }

    if(SharpBend_Trig_Last == 0 &&  SharpBend_Trig){
        // 事件上报
        WARNN("inst_get_status_SharpBend report");
         gl20_notification_save_realtm(VehicleParam_Notification_Reason_TURN, cantime);
    }
    SharpBend_Trig_Last = SharpBend_Trig;
    return 0;
}

// 获取挡位值
static double get_CurrentGear_N72(void)
{
    uint8_t Gear = 0;
    gl20_info_t* gl20_info = get_gl20_info(); 
    if(gl20_info && gl20_info->drvbehaviour.info[GL20_DRVBEHAVIOUR_GEARPOS])
    {
        Gear = dbc_getsig(gl20_info->drvbehaviour.info[GL20_DRVBEHAVIOUR_GEARPOS])->curr_val;
        Gear = gl20_info->drvbehaviour.gearpos_tbl[Gear];
    }
    return Gear;
}

// 空挡滑行
int inst_get_status_CoastinNeutral_N72(uint64_t cantime)
{
    #define  JUDGE_Gear         0x3  //空档
    #define  JUDGE_Speed        10  //km/h     
    #define  JUDGE_CoastinNeutral_TIMES        10000    // 单位:ms
    static uint64_t judge_utimestamp = 0;
    static uint8_t  CosatNeut_Trig = 0,CosatNeut_Trig_Last = 0;

    if(!gl20_data_get_powermode())return 0;
    uint8_t GearVaule = get_CurrentGear_N72();
    uint32_t SpeedVal = gl20_data_get_vehicle_speed();
    if(GearVaule == JUDGE_Gear && SpeedVal > JUDGE_Speed){ 
        if(judge_utimestamp == 0)judge_utimestamp = time_ms64();
        if(((judge_utimestamp + JUDGE_CoastinNeutral_TIMES) <= time_ms64()) && (!CosatNeut_Trig)){
            CosatNeut_Trig = 1;
        }
    }
    else{
        judge_utimestamp = 0;
        CosatNeut_Trig = 0;
    }

    if(CosatNeut_Trig_Last == 0 &&  CosatNeut_Trig){
        // 事件上报
         WARNN("inst_get_status_CoastinNeutral report");
        gl20_notification_save_realtm(VehicleParam_Notification_Reason_NEUTRAL_GEAR_DRIVING, cantime);
    }
    CosatNeut_Trig_Last = CosatNeut_Trig;
    return 0;
}
