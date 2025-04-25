#include "dri_beh.h"
#include <inttypes.h>
#include <string.h>
#include "dbc.h"
#include "gl20_data_notifi.h"
#include "gl20_data.h"
#include "gl_fun_config.h"
#include "log.h"
// rad转换为度数值
#define INST_PI     (3.14159)
#define INST_ARC    (180)
#define MS2TOSG		(0.102)     // m/s2 to g


// 获取电源状态
static uint8_t get_PowerStatusisON(void)
{
//     #define POWERMODE_ON    2
//      /* arc */
//    gl20_notifi_t *gl20_dribehinf = get_gl20_notifi_info(); 
//    if(gl20_dribehinf && gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_POWERMODE])
//    {
//        if(dbc_getsig(gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_POWERMODE])->curr_val == POWERMODE_ON)
//        return 1;
//    }
   return gl20_data_get_powermode();
}


static double radtoarc(double rad)
{
    return (rad/INST_PI*INST_ARC);
}

// 获取反向盘角度值
static double get_SteerWheelAngle(void)
{
    double wheelangle = 0.0;
     /* arc */
    gl20_notifi_t *gl20_dribehinf = get_gl20_notifi_info(); 
   if(gl20_dribehinf && gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_WHEELANGLE])
   {
       wheelangle = dbc_getsig(gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_WHEELANGLE])->curr_val;
   }

   return radtoarc(wheelangle);
}

// 获取转速灯状态
uint8_t get_TurnLightSts(void)
{
   uint8_t LightSts = 0;
   uint32_t tmp = 0;
   gl20_notifi_t *gl20_dribehinf = get_gl20_notifi_info(); 
   if(gl20_dribehinf && gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_LTURNLIGHT])
   {
       tmp = dbc_getsig(gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_LTURNLIGHT])->curr_val;
   }
   if(tmp)LightSts |= 0x01;
    if(gl20_dribehinf && gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_RTURNLIGHT])
    {
       tmp = dbc_getsig(gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_RTURNLIGHT])->curr_val;
    }
   if(tmp)LightSts |= 0x02;
   return LightSts;
}

// 转弯不打转向灯
int inst_get_status_TurnWithoutTurnSignal(uint64_t cantime)
{
    #define  JUDGE_ARC 90  //90°
    #define  JUDGE_TurnWithoutSig_TIMES    3000    // 单位:ms
    static uint64_t judge_ltimestamp = 0;
    static uint64_t judge_rtimestamp = 0;
    static uint8_t  TurnWithoutTurnSignal_Trig = 0,TurnWithoutTurnSignal_Trig_Last = 0;

    unsigned func_en = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_DRI_BEHVIOR,&func_en,sizeof(func_en));
    if(func_en != DRI_BEHVIOR_G3)return 0;
    if(!get_PowerStatusisON())return 0;

    double wheelangle = get_SteerWheelAngle();
    uint8_t ligthsts = get_TurnLightSts();
    
    if(wheelangle > JUDGE_ARC && (!ligthsts)){ 
        judge_rtimestamp = 0;
        if(judge_ltimestamp == 0)judge_ltimestamp = time_ms64();
        if(((judge_ltimestamp + JUDGE_TurnWithoutSig_TIMES) <= time_ms64()) && (!TurnWithoutTurnSignal_Trig)){
            TurnWithoutTurnSignal_Trig = 1;
        }
    }
    else if(wheelangle < (-JUDGE_ARC) && (!ligthsts)){
        judge_ltimestamp = 0;
        if(judge_rtimestamp == 0)judge_rtimestamp = time_ms64();
        if(((judge_rtimestamp + JUDGE_TurnWithoutSig_TIMES) <= time_ms64()) && (!TurnWithoutTurnSignal_Trig)){
            TurnWithoutTurnSignal_Trig = 1;
        }
    }
    else{
        judge_ltimestamp = 0;
        judge_rtimestamp = 0;
        TurnWithoutTurnSignal_Trig = 0;
    }

    if(TurnWithoutTurnSignal_Trig_Last == 0 &&  TurnWithoutTurnSignal_Trig){
        // 事件上报
        WARNN("inst_get_status_TurnWithoutTurnSignal report");
        gl20_notification_save_realtm(VehicleParam_Notification_Reason_TURN_WITHOUT_LIGHT,cantime);
    }
    TurnWithoutTurnSignal_Trig_Last = TurnWithoutTurnSignal_Trig;
    return 0;
}


// 获取横向加速度值
static double get_LongitudinalAcc(void)
{
    double Accelaration = 0.0;
    gl20_notifi_t *gl20_dribehinf = get_gl20_notifi_info(); 
    if(gl20_dribehinf && gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_LONGITUDACC])
    {
       Accelaration = dbc_getsig(gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_LONGITUDACC])->curr_val; 
	   // m/s² 》》 g
    }
    return (Accelaration * MS2TOSG);
}

// 急加减速
int inst_get_status_RapdidlyAccelerate(uint64_t cantime)
{
    #define  JUDGE_ACCELER      0.28  //0.28g
    #define  JUDGE_RapdidlyAcc_TIMES        2000//300    // 单位:ms
    static uint64_t judge_utimestamp = 0;
    static uint64_t judge_dtimestamp = 0;
    static uint8_t  RapAcce_Trig = 0;
	static uint8_t  RapDeAcce_Trig = 0;
    unsigned func_en = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_DRI_BEHVIOR,&func_en,sizeof(func_en));
     if(func_en != DRI_BEHVIOR_G3)return 0;
    if(!get_PowerStatusisON())return 0;
    double Accelaration = get_LongitudinalAcc();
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
    else if(Accelaration < (-JUDGE_ACCELER)){ 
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
    return 0;
}


// 获取纵向加速度值
static double  get_LateralAccesleration(void)
{
    double Accelaration = 0.0;
    gl20_notifi_t *gl20_dribehinf = get_gl20_notifi_info(); 
    if(gl20_dribehinf && gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_LATERALACC])
    {
       Accelaration = dbc_getsig(gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_LATERALACC])->curr_val;
    }
    return (Accelaration * MS2TOSG);
}

// 急转弯
int inst_get_status_SharpBend(uint64_t cantime)
{
    #define  JUDGE_SharpBend_ACCELER      0.35
    #define  JUDGE_SharpBend_TIMES        2000//300    // 单位:ms
    
    static uint64_t judge_utimestamp = 0;
    static uint64_t judge_dtimestamp = 0;
    static uint8_t  SharpBend_Trig = 0,SharpBend_Trig_Last = 0;

    unsigned func_en = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_DRI_BEHVIOR,&func_en,sizeof(func_en));
     if(func_en != DRI_BEHVIOR_G3)return 0;
    if(!get_PowerStatusisON())return 0;
    double Accelaration = get_LateralAccesleration();
    if(Accelaration > JUDGE_SharpBend_ACCELER){ 
        judge_dtimestamp = 0;
        if(judge_utimestamp == 0)judge_utimestamp = time_ms64();
        if(((judge_utimestamp + JUDGE_SharpBend_TIMES) <= time_ms64()) && (!SharpBend_Trig)){
            SharpBend_Trig = 1;
        }
    }
    else if(Accelaration < (-JUDGE_SharpBend_ACCELER)){ 
        judge_utimestamp = 0;
        if(judge_dtimestamp == 0)judge_dtimestamp = time_ms64();
        if(((judge_dtimestamp + JUDGE_SharpBend_TIMES) <= time_ms64()) && (!SharpBend_Trig)){
            SharpBend_Trig = 1;
        }
    }
    else{
        judge_utimestamp = 0;
        judge_dtimestamp = 0;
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
static double get_CurrentGear(void)
{
    uint8_t Gear = 0;
    gl20_notifi_t *gl20_dribehinf = get_gl20_notifi_info(); 
    if(gl20_dribehinf && gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_CURRENTGEAR])
    {
       Gear = dbc_getsig(gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_CURRENTGEAR])->curr_val;
    }
    return Gear;
}

static uint32_t get_VehSpeed(void)
{
    uint32_t VehSpeed = 0;
    gl20_notifi_t *gl20_dribehinf = get_gl20_notifi_info(); 
    if(gl20_dribehinf && gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_WHEELVEHSPD])
    {
       VehSpeed = dbc_getsig(gl20_dribehinf->dribehchk_info[GL20_DRIBEH_CHK_WHEELVEHSPD])->curr_val;
    }
    return VehSpeed;
}

// 空挡滑行
int inst_get_status_CoastinNeutral(uint64_t cantime)
{
    #define  JUDGE_Gear         0
    #define  JUDGE_Speed        10  //km/h     
    #define  JUDGE_CoastinNeutral_TIMES        10000    // 单位:ms
    static uint64_t judge_utimestamp = 0;
    static uint8_t  CosatNeut_Trig = 0,CosatNeut_Trig_Last = 0;

    unsigned func_en = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_DRI_BEHVIOR,&func_en,sizeof(func_en));
    if(func_en == DRI_BEHVIOR_NONE)return 0;
    if(!get_PowerStatusisON())return 0;
    uint8_t GearVaule = get_CurrentGear();
    uint32_t SpeedVal = get_VehSpeed();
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