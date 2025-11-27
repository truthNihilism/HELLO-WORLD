/* foton_spe_event.c -- (1)SpecialEvent condition check (2)Collect data zip (3)up zip to platform 
 * (1) ft_specific_event_deal_main (check event condition update ft_30s_offset_mask) 
 * (2) ft_spe_event_data_main => ft_data_zip (data zip if event happen by ft_30s_offset_mask)
 *     多个事件AB连续发生(1.设置掩码 2.A发生时不取前30秒全部，只取A最早的1秒,当B发生时，B的最早1秒在A前30秒内 3.按掩码取有效数据)
 * (3) ft_spe_event_up_main => ft_upload_file (send zip file to platform if have file)
 * 注:1.事件默认开启
 *    cantype[0]:每秒1988个 2000*31秒=62000
 *    2.事件发生(条件判断实时性不够)
 *      之前是条件持续3秒，若严格事件发生就上报，需重新自解析缓冲中接收CAN报文
 *    3.事件恢复正常(部分事件恢复也上传,在30秒内恢复，则只用上传后30秒,因恢复事件的前30秒在发生事件中)
 *      若30秒后恢复才上传
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>	
#include <pthread.h>
#include <sys/time.h>
#include <limits.h>   
#include <dirent.h>
#include <sys/stat.h> 
#include "can.h"
#include "log_038.h"
#include "init_038.h"
#include "cfg_api.h"
#include "curl/curl.h"
#include "udef_cfg_api.h"
#include "at.h"
#include "dev_api.h"
#include "foton_dyn_event.h"
#include "foton_spe_event.h"
#include "can_api.h"
#if FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5
#include "foton_data.h"
#endif
#include "cJSON.h"
#include "zlib.h"
#include "gps_api.h"
#include "foton_api.h"
#include "file_038.h"
#include "shell.h"
//#include "foton.h"
//#include "sock_api.h"
//#include "list.h"

#if FT_SPE_CARTYPE_IS_VALID //事件功能启用

#define GET_BITMASK(X)   ((uint64_t)1 << X)
extern uint32_t ft_data_gpsconv(double);
extern char * ft_getvin();
extern uint32_t ft_getRegState(void);

//_0_ 车型判断
static unsigned char ft_dbctype = DBC_TYPE_UNKNOWN;                    

//_1_ 事件条件判断(流程处理)
static unsigned char ft_event_conderr_mask = FT_SPE_EVENT_CONDERR_MASK_IGNITE; //switch default open(EOL)
static uint16_t ft_spe_cfg_switch_open = 1;                 //dynamic config event  0:close 1:open
static int ft_spe_canact = 0;                               //有CAN数据
static unsigned int ft_spe_netctl = 1;                      //网络正常
static FT_SPE_EVENT_INFO ft_spe_ev[FT_SPE_EVENT_ID_MAX];    //FT_SPE_EVENT_TYPE_ENUM
static unsigned char ft_cur_cond[FT_SPE_EVENT_ID_MAX];
static unsigned int ft_spe_cond_change_backup[FT_SPE_EVENT_ID_MAX];//condition backup check change
static unsigned int ft_spe_cond_back[FT_SPE_EVENT_ID_MAX];//condition backup check change for log
//_2_ 事件发生数据处理
static pthread_t ft_spe_event_data_tid;                     //thread id
static FT_SPE_EVENT_DATA ft_spe_data;                       //FT_SPE_EVENT_DATASTATE
static FT_SPE_CFG_CANMSG ft_cfg_canmsg;            //event cfg can message buffer
static pthread_mutex_t ft_canmsg_lock = PTHREAD_MUTEX_INITIALIZER;//thread canmsg share
static FT_SPE_EVENT_FILE ft_spe_file;                       //event data file
static volatile uint64_t ft_spe_cur_tickms = 0;             //tickms
static uint64_t ft_spe_switch_mask = 0;                     //switch mask
static unsigned int ft_cfg_samp_can[FOTON_CFG_EVENT_MAX][FOTON_CFG_EVENT_SAMP_CANID_MAX]; //sample can id(dynamic)
static volatile unsigned int ft_30s_offset[FT_SPE_EVENT_30S_BUF];    //per second index (can offset)
static volatile uint64_t ft_30s_offset_mask[FT_SPE_EVENT_30S_BUF];   //per second happen events mask
static pthread_mutex_t ft_30s_mask_lock = PTHREAD_MUTEX_INITIALIZER;
//static volatile unsigned char ft_30s_valid = 0;             //all 30s valid
static volatile unsigned int ft_30s_in = 0;                 //current second index(save then add)
static pthread_mutex_t ft_30s_in_lock = PTHREAD_MUTEX_INITIALIZER;
static volatile unsigned int ft_30s_out = 0;                //current second index(need get out)
static pthread_mutex_t ft_30s_out_lock = PTHREAD_MUTEX_INITIALIZER;
static volatile uint64_t ft_spe_sum_mask = 0;               //current sum mask
static int ft_spe_zip_step = 0;                             //0:not zip  1:zip
static volatile uint64_t ft_spe_happened_mask = 0;          //happened sum mask

//_3_ 事件产生的zip文件上传(统计事件上传)
static pthread_t ft_spe_event_up_tid;                       //thread id
static unsigned int ft_spe_zip_count = 0;                   //zip file counter
static pthread_mutex_t ft_zip_count_lock = PTHREAD_MUTEX_INITIALIZER;//thread zip file counter share
static pthread_mutex_t ft_zip_limitsize_lock = PTHREAD_MUTEX_INITIALIZER;//thread limitsize share
static FT_SPE_ZIP_FILE ft_zip;                              //zip files info
static FT_SPE_EVENT_UPLOAD  ft_spe_upload;                  //http upload
static FT_SPE_HTTPUP_INFO http_wakup_upload;                //upload
static FT_SPE_STATISTICS ft_spe_stat;                       //upload event statistics
static FT_SPE_UPZIP_RESPONSE ft_ziprespchunk;               //up zip file result
static char ft_spe_statisBuf[FT_EVENT_STATISTICS_SIZE]={0}; //Statistics event
static FT_SPE_STATIS_RESPONSE ft_statisrespchunk;           //up statis result
static pthread_mutex_t ft_spe_statis_lock = PTHREAD_MUTEX_INITIALIZER;//thread statis share

//其它功能
unsigned short ft_spe_disp_freq = FT_SPE_DISP_FREQ;   //display info freq (unit:second)
static unsigned char ft_spe_event_mask_switch[FT_SPE_DOWN_SWITCH_SIZE];
static unsigned char ft_file_type = 0;                         //0:quick_save 1:slow_save
static char ft_spe_tickcheckover = 0;
static unsigned int ft_spe_countcheckover = 0;
static uint32_t ft_spe_ec_cond[FT_SPE_EVENT_ID_MAX] = {0};
//static pthread_mutex_t ft_spe_18FFFDDE_crbs_lock = PTHREAD_MUTEX_INITIALIZER;
//static volatile unsigned int ft_18FFFDDE_crbs_rx = 0;
#define SPE_TRACE    (ft_spe_disp_freq == 5)    //5s

#if FOTON_DYNAMIC_EVENT
extern FT_DYN_VER_INFO ft_dynver;
extern int ft_dyn_check_event(CAN_sMSG * msg);
extern int ft_dyn_get_event_name(unsigned int eventid, char* buf, unsigned int buflen);
extern const char * ft_dyn_get_event_pname(unsigned int eventid);
extern unsigned int  ft_dyn_event_check_happen(unsigned int eventid);
extern unsigned int ft_dyn_get_all_happen_mask(void);
extern uint64_t ft_dyn_get_happen_mask(unsigned int id);
extern uint64_t ft_dyn_get_curmask(unsigned int id);
static int dyn_happen_index = -1;
static uint32_t ft_spe_date_file_seq = 0;
#define dyn_count()     ft_dyn_get_event_count()
#else
#define dyn_count()     0
#endif
#define ft_spe_filt()   (!dyn_count())      //dyn not filt

const unsigned char ft_spe_event_mask_none[FT_SPE_DOWN_SWITCH_SIZE] = {//[0]LowByte
            0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}; 
const unsigned char ft_spe_event_mask_all[FT_SPE_DOWN_SWITCH_SIZE] = {//[0]LowByte
            0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
#if FT_SPE_CARTYPE_IS_P001 || FT_SPE_CARTYPE_IS_L5
const char ft_spe_event_name[FT_SPE_EVENT_ID_MAX][FT_SPE_EVENT_NAME_SIZE] = {//name [mask seq]
    {"RegularDrivingData"},                     //[61]
    {"HBB(HyperVacuumAssist)Function"},         //[12]
    {"ExtremeColdStartFault"},                  //[13]  
    {"EngineFault"},                            //[03]
    {"TyrePressureSystemFault"},                //[14]
    {"LightingSystemFault"},                    //[15]
    {"CombinationSwitchSystemFault"},           //[16]
    {"WindowSystemFault"},                      //[17]
    {"RadarSystemFault"},                       //[18]
    {"AutomaticEmergencyBrakingSystemFault"},   //[19]
    {"ForwardCollisionWarningSystemFault"},     //[20]  
    {"LaneDepartureSysteFault"},                //[21]
    {"AdaptiveCruiseControlSystemFault"},       //[22]
    {"LaneDepartureWarning"},                   //[23]
    {"ForwardCollisionWarning"},                //[24]
    {"AutonomousEmergencyBrakingTrigger"},      //[56]
    {"cfg0"},{"cfg1"},{"cfg2"},{"cfg3"},{"cfg4"},{"cfg5"},{"cfg6"},{"cfg7"},{"cfg8"},{"cfg9"},
};
/*const unsigned char ft_spe_event_id_seq[FT_SPE_EVENT_ID_MAX] = { //seq
    61,12,13,2,14,15,16,17,18,19,20,21,22,23,24,56,   //fix
    0,0,0,0,0,0,0,0,0,0}; 
*/
const uint64_t ft_spe_event_id_map[FT_SPE_EVENT_ID_MAX] = { //mask seq bit
    0x2000000000000000,0x800,0x1000,0x04,0x2000,0x4000,0x8000,0x10000,0x20000,0x40000,0x80000,0x100000,0x200000,0x400000,0x800000,0x80000000000000,   //fix
    0x20000000000,0x40000000000,0x80000000000,0x100000000000,0x200000000000,0x800000000000,0x1000000000000,0x2000000000000,0x4000000000000,0x8000000000000};//dynamic:41-51(no-47)
#elif FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5
const char ft_spe_event_name[FT_SPE_EVENT_ID_MAX][FT_SPE_EVENT_NAME_SIZE] = {//name [mask seq]
   //dbctype0/1/3/4/6 
   {"RegularDrivingData"},                      //[61]  常规行驶数据
   //dbctype6
   {"HBB(HyperVacuumAssist)Function"},          //[12]  HBB（真空不足辅助）功能
   {"TyrePressureSystemFault"},                 //[14]  胎压系统故障
   {"LightingSystemFault"},                     //[15]  灯光系统故障
   {"CombinationSwitchSystemFault"},            //[16]  组合开关系统故障
   {"WindowSystemFault"},                       //[17]  车窗系统故障
   {"RadarSystemFault"},                        //[18]  雷达系统故障
   {"AirConditioningCompressorFault"},          //[25]  空调压缩机故障
   {"BatteryRefrigerationFault"},               //[26]  空调压缩机故障
   {"CrewCabinHeatingFault"},                   //[27]  乘员舱制热失效
   {"ElectricDriveSystemFault"},                //[40]  电驱动系统故障
   {"BatterySystemFault"},                      //[33]  电池系统故障
   {"On-boardChargingSystemFault"},             //[34]  车载充电系统故障
   {"DC-DCConversionSystemFault"},              //[35]  直流直流转换系统故障
   {"VehicleControllerFault"},                  //[32]  整车控制器故障
   
    //dbctype0/3
   {"SteeringSystemFault"},                     //转向系统故障[30]
   {"EPBOperatingStatus"},                      //EPB运行状态[31]
   {"ASRAntiskidActivation"},                   //ASR防滑激活[04]
   {"ABSAntilockBrakingActivation"},            //ABS防抱死制动激活[05]
   {"HSAHillStartAssistActivation"},            //HSA坡道起步辅助功能激活[06]
   {"ESCFunctionActivated"},                    //ESC电子稳定控制系统功能激活[47]
   {"ProstopFunctionActivation"},               //临停功能激活[07]
   {"ABS_EBSSystemFault"},                      //ABS/EBS故障[01]
   {"ElectricAirCompressorFault"},              //电动空压机故障[37]
   {"AVHFunctionActivation"},                   //AVH功能激活[08]
   {"EnergyRecoveryFunctionOff"},               //能量回收功能关闭[38]
   {"EHPSystemFault"},                          //EHP系统故障[39]
   {"AirConditioningCompressorFault"},          //空调压缩机故障[25]
   {"CrewCabinHeatingFault"},                   //乘员舱制热失效[27]
   {"VehicleControllerFault"},                  //整车控制器故障[32]
   {"ElectricDriveSystemFault"},                //电驱动系统故障[40]
   {"BatterySystemFault"},                      //电池系统故障[33]
   {"On-boardChargingSystemFault"},             //车载充电系统故障[34]
   {"FuelCellSystemFault"},                     //燃料电池系统故障[29]
   {"ReversingRadarSystemAbnormality"},         //倒车雷达系统异常[36]
   {"TurnSignalFault"},                         //转向灯故障[09]
   {"AbnormalVehicleInDefenceState"},           //设防状态下，车辆异常[10]
   {"cfg0"},{"cfg1"},{"cfg2"},{"cfg3"},{"cfg4"},{"cfg5"},{"cfg6"},{"cfg7"},{"cfg8"},{"cfg9"},
};
/*const unsigned char ft_spe_event_id_seq[FT_SPE_EVENT_ID_MAX] = { //seq
    61,12,14,15,16,17,18,25,26,27,40,33,34,35,32,//dbc[6]
    61,30,31,4,5,6,47,7,1,37,8,38,39,25,27,32,40,33,34,39,46,9,10,  //dbc[0]/[3]
    0,0,0,0,0,0,0,0,0,0}; 
*/
const uint64_t ft_spe_event_id_map[FT_SPE_EVENT_ID_MAX] = { //mask seq bit
    0x2000000000000000, //dbc[0]/[1]/[3]/[4]/[6]
    0x800,0x2000,0x4000,0x8000,0x10000,0x20000,0x1000000,0x2000000,0x4000000,0x8000000000,0x100000000,0x200000000,0x400000000,0x80000000,//dbc[6]
    0x20000000,0x40000000,0x08,0x10,0x20,0x400000000000,0x40,0x01,0x1000000000,0x80,0x2000000000,0x4000000000,0x1000000,0x4000000,0x80000000,0x8000000000,0x100000000,0x200000000,0x10000000,0x800000000,0x100,0x200, //dbc[0]/[3]
    0x20000000000,0x40000000000,0x80000000000,0x100000000000,0x200000000000,0x800000000000,0x1000000000000,0x2000000000000,0x4000000000000,0x8000000000000};//dynamic:41-51(no-47)
#endif  //FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5

#define FT_SPE_EVENT_DYN_MASK    0xFBE0000000000
#define ft_event_change_up(ID)  ((ID >= FT_SPE_EVENT_ID_TPS) && (ID <= FT_SPE_EVENT_ID_RADARSYS)) //有变则传
#define ft_event_unhappen(ID)   ((ft_specific_event_get_state(ID) == FT_SPE_EVENT_ST_UNHAPPEN)||(ft_specific_event_get_state(ID) == FT_SPE_EVENT_ST_FINIISH))
#define ft_event_close(ID) (((ID < FT_SPE_EVENT_ID_CFG1)&&(ft_event_conderr_mask & FT_SPE_EVENT_COND_ERR_MASK_VALID))||((ID >= FT_SPE_EVENT_ID_CFG1)&&((ft_event_conderr_mask & FT_DYN_EVENT_COND_ERR_MASK_VALID)||(dyn_count() == 0))))
#define ft_event_open(ID) (((ID < FT_SPE_EVENT_ID_CFG1)&&((ft_event_conderr_mask & FT_SPE_EVENT_COND_ERR_MASK_VALID)==0))||((ID >= FT_SPE_EVENT_ID_CFG1)&&((ft_event_conderr_mask & FT_DYN_EVENT_COND_ERR_MASK_VALID)==0)&&(dyn_count())))

#if FT_SPE_CARTYPE_IS_P001          //P001
    #define ft_on_charge()          0                                               //V1.2
    extern unsigned char fda_net_status(void);
    extern uint64_t ft_get_event_cond_signal_value(int id);
    extern uint64_t ft_get_event_cond_signal2_value(int id);
    extern double ft_spe_get_event_cond_signal_double_value(int id);
    extern double ft_spe_get_event_cond_signal2_double_value(int id);
#elif FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5       //P038
    extern ft_info_t *ft_inf;  
    #define ft_on_charge()          (ft_check_vinf_charge_status() > 0)             //V1.2
    #define map(_SID_)              ft_inf->aebs_dwarn[_SID_]
    #define map_WPTC1_PTC           ft_inf->bigdata_warn[0][0xDB]                   //DBC6:GC0DB   //0x550 Motorola LSB 4 1 [0|1]<<FOTON_P203EV_CAN_Matrix_TBOX_20240725——TBOX增加特定场景数据采集（新增部分）(1).xlsx>>
    #define map_DCDC_351_STA        ft_inf->vehi.info[FT_VINF_DCDC]                 /*DBC6:G1007*/
    #define map_520_MSSPD           ft_inf->vehi.info[FT_VINF_MSSPEED]              /*DBC6:G1038*/
    #define map_EAS_ACCM_CmpsrSts_car6    ft_inf->vehi.info[FT_VINF_AC_RUN_STATE]   /*DBC6:G1034*/
    #define map_VBUS_VCU4_N_VehicleSpeed ft_inf->vehi.info[FT_VINF_SPEED]           /*DBC0:G1002*/
#endif


static uint32_t ft_specific_last_time(unsigned int event_id,uint64_t dealmask,unsigned int type)
{
    uint32_t last_second = FT_SPE_EVENT_DATA_SECOND;
    if(event_id == FT_SPE_EVENT_ID_REGULARDRIVING){
        if(type == FT_SPE_TIME_CHANGE_BEFORE_HAPPEN){
            if(dealmask == 0)
            {  //only regular event(no other event)
                last_second = FT_SPE_REGULAR_BEFORE_HAPPEN_TIMES; //happen
            }
        }else{
            last_second = FT_SPE_REGULAR_AFTER_HAPPEN_TIMES; //happen
        }
    }
    return(last_second);
}

/*static uint64_t ft_specific_check_timems(unsigned int event_id,unsigned int type)
{
    uint64_t timems = FT_SPE_EVENT_DATA_TIMEMS;
    //数据写那里时间处理
    if(event_id == FT_SPE_EVENT_ID_REGULARDRIVING){
        if(type == FT_SPE_TIME_CHANGE_BEFORE_HAPPEN){
            timems = FT_SPE_REGULAR_BEFORE_HAPPEN_TIMEMS;
        }else if(type == FT_SPE_TIME_CHANGE_AFTER_HAPPEN){
            timems = FT_SPE_REGULAR_AFTER_HAPPEN_TIMEMS;
        }
    }
    return(timems);
}*/

static uint64_t ft_specific_update_mask(uint64_t add_mask, uint64_t dec_mask)
{
    static uint64_t cur_mask = 0;
    static int head_30s = 0;
    uint64_t tmp_mask = 0;
    unsigned int i = 0; 
    //unsigned int index_current = ft_30s_in;
    if(head_30s < FT_SPE_EVENT_30S_BUF){
        head_30s++;
    }
    tmp_mask = cur_mask;
    tmp_mask |= add_mask;
    tmp_mask &= ~dec_mask;
    if(cur_mask != tmp_mask){
        log_i(LOG_FOTON,"cur_mask is add=%llX dec=%llx %llx to %llx",add_mask,dec_mask,cur_mask,tmp_mask);
        cur_mask = tmp_mask;
    }
    if(add_mask){
        pthread_mutex_lock(&ft_30s_mask_lock);
        #if 1
        for(i = 0; i < FT_SPE_EVENT_30S_BUF; i++ ){
            ft_30s_offset_mask[i] |= add_mask;  //estp 1:事件发生设置全部标志(前30s)
        }
        #else
        if(head_30s > FT_SPE_EVENT_30S_BUF){
            for(i = 0; i < FT_SPE_EVENT_30S_BUF; i++ ){
                ft_30s_offset_mask[i] |= add_mask;
            }
        }else{
            for(i = 0; i < head_30s; i++){
                ft_30s_offset_mask[(index_current + FT_SPE_EVENT_30S_BUF - i)%FT_SPE_EVENT_30S_BUF] |= add_mask;
            }
        }
        #endif
        pthread_mutex_unlock(&ft_30s_mask_lock);
    }
    return(cur_mask);
}

unsigned int ft_specific_event_get_state(unsigned int event_id)
{
    return (ft_spe_ev[event_id].ustate);
}

unsigned int ft_specific_event_check_happen(unsigned int event_type, unsigned int event_id, unsigned int cond)
{
    unsigned int ret = FT_SPE_EVENT_UNHAPPEN;
    if(event_type == FT_SPE_EVENT_TYPE_DEFAULT){
        if(ft_event_change_up(event_id)){ //发生/恢复都上传的事件 
            if(ft_spe_cond_change_backup[event_id] != cond){
                ft_spe_cond_change_backup[event_id] = cond;
                cond = FT_SPE_EVENT_HAPPEN;
                ret = FT_SPE_EVENT_HAPPEN;
            }else{
                cond = FT_SPE_EVENT_UNHAPPEN;
            }
            if(ft_spe_cond_back[event_id] != cond){
                log_i(LOG_FOTON,"cond_ID_%d_%s  %X to %X",event_id,ft_spe_event_name[event_id],ft_spe_cond_back[event_id],cond);
                ft_spe_cond_back[event_id] = cond;
            } 
        }else{
            if(ft_spe_cond_back[event_id] != cond){
                log_i(LOG_FOTON,"cond_id_%d_%s  %X to %X",event_id,ft_spe_event_name[event_id],ft_spe_cond_back[event_id],cond);
                ft_spe_cond_back[event_id] = cond;
            }
            ret = cond ? FT_SPE_EVENT_HAPPEN : FT_SPE_EVENT_UNHAPPEN;
        }
    }
    return(ret);
}
#if FT_SPE_CARTYPE_IS_P001
/*
 * special event check
 * @event_type: ref FT_SPE_EVENT_TYPE_ENUM
 * @event_id:   ref ft_spe_event_happen_enum
 */
unsigned int ft_specific_event_check(unsigned int event_type, unsigned int event_id)
{
    unsigned int cond = 0;
    uint64_t m = 1ULL;
    pfn_get_event_signal_value psignal = ft_get_event_cond_signal_value;    //1XX
    pfn_get_event_signal_value psignal2 = ft_get_event_cond_signal2_value;  //2XX
    pfn_get_event_signal_double_value psignaldouble2 = ft_spe_get_event_cond_signal2_double_value;
    if(ft_dbctype == DBC_TYPE_UNKNOWN)
    {
        return -1;
    }
    if(event_type == FT_SPE_EVENT_TYPE_DEFAULT)
    {
        switch(ft_dbctype)
        {
            case DBC_TYPE_14:
            case DBC_TYPE_27:
            case DBC_TYPE_31:
            {
                switch(event_id)
                {
                    case FT_SPE_EVENT_ID_REGULARDRIVING://常规行驶数据
                        cond = (((psignal(FT_EC_BR1_N_VehicleSpeed)) > 1)&&(   \
                            ((psignal(FT_EC_EMS5_St_Bpedal)) == 1)||((psignal2(FT_EC_EHB1_BrkPelPosAct)) > 3)||((psignal2(FT_EC_VBUS_VCU11_St_BrakSwitchSts)) == 1)))|| \
                            ((((psignal(FT_EC_BR1_N_VehicleSpeed)) > 10)&&(     \
                            ((psignal2(FT_EC_EPB1_St_PBrakeSwInfo)) == 2)||((psignal(FT_EC_ICM1_N_Handbrake)) == 1)))<<1)|| \
                            (((psignaldouble2(FT_EC_FRS1_N_AEBTgtDeceleration)) < 0.0)<<2) ||   \
                            (((psignaldouble2(FT_EC_FRS3_N_ACCTgtAcceleration)) < 0.0)<<3);
                            if(SPE_TRACE){
                                log_o(LOG_FOTON, "regular_31=%X 1.VehicleSpeed=%lld 2.Bpedal=%lld 3.BrkPelPosAct=%lld 4.BrakSwitchSts=%lld",cond,psignal(FT_EC_BR1_N_VehicleSpeed),\
                                    psignal(FT_EC_EMS5_St_Bpedal),psignal2(FT_EC_EHB1_BrkPelPosAct),psignal2(FT_EC_VBUS_VCU11_St_BrakSwitchSts));
                                log_o(LOG_FOTON, "5.PBrakeSwInfo=%lld 6.Handbrake=%lld 7.AEBTgtDeceleration=%f 8.ACCTgtAcceleration=%f",psignal2(FT_EC_EPB1_St_PBrakeSwInfo),\
                                    psignal(FT_EC_ICM1_N_Handbrake),psignaldouble2(FT_EC_FRS1_N_AEBTgtDeceleration),psignaldouble2(FT_EC_FRS3_N_ACCTgtAcceleration));
                            }
                        break;
                    case FT_SPE_EVENT_ID_HBB:                   //HBB（真空不足辅助）功能 
                        cond = (psignal2(FT_EC_BR7_St_HBBIntervention) == 1);
                        break;

                    case FT_SPE_EVENT_ID_COLD_START:            //极寒启动失效
                        if(ft_dbctype == DBC_TYPE_31){
                            cond =  (psignal2(FT_EC_BCM6_S_ClutchPedalSwitch) == 1) || \
                                ((psignal2(FT_EC_BCM6_S_BreakPedalSwitch) == 1) && (psignal2(FT_EC_PEPS1_S_StartStopButton) == 1) && (psignal(FT_EC_EMS3_N_EngineSpeed) == 0));
                        }else if((ft_dbctype == DBC_TYPE_14)||(ft_dbctype == DBC_TYPE_27)){
                            cond =  (psignal2(FT_EC_BCM6_S_ClutchPedalSwitch) == 1) || 
                                ((psignal2(FT_EC_BCM6_S_BreakPedalSwitch) == 1) && (psignal2(FT_EC_BCM6_S_StartStopButton) == 1) && (psignal(FT_EC_EMS3_N_EngineSpeed) == 0));
                        }
                        break;

                    case FT_SPE_EVENT_ID_EMS:                    //EMS故障 
                        cond =  ((psignal2(FT_EC_EMS8_St_DTCFlag) != 0)<<0) | ((psignal2(FT_EC_EMS4_St_EgasLamp) != 0)<<1)
                                | ((psignal(FT_EC_EMS4_St_EOBDMILLamp) != 0)<<2) | ((psignal2(FT_EC_EMS11_St_StopLamp) != 0)<<3);
                        break;

                    case FT_SPE_EVENT_ID_TPS:                    //胎压系统故障 
                        cond = ((psignal(FT_EC_TPMS1_F_SensorFL)==1)<<0) | ((psignal(FT_EC_TPMS1_F_SensorFR)==1)<<1) 
                                | ((psignal(FT_EC_TPMS1_F_SensorRL)==1)<<2) | ((psignal(FT_EC_TPMS1_F_SensorRR)==1)<<3);
                        break;

                    case FT_SPE_EVENT_ID_LIGHTSYS:               //灯光系统故障 
                        if(ft_dbctype == DBC_TYPE_31){
                            cond = ((psignal2(FT_EC_LA1_F_RCM_M_Fault)==1)<<0) | ((psignal(FT_EC_LA1_F_PosLampF)==1)<<1) | ((psignal(FT_EC_LA1_F_PosLampR)==1)<<2)\
                                    |((psignal(FT_EC_LA1_F_RFogLamp)==1)<<3) | ((psignal(FT_EC_LA1_F_ReverseLamp)==1)<<4) | ((psignal(FT_EC_LA1_F_DirectionLampL)==1)<<5)\
                                    |((psignal(FT_EC_LA1_F_DirectionLampR)==1)<<6) | ((psignal(FT_EC_LA1_F_BrakeLamp)==1)<<7) | ((psignal(FT_EC_LA1_F_CHMSL)==1)<<8)\
                                    |((psignal(FT_EC_LA1_F_DayRunLamp)==1)<<9) | ((psignal2(FT_EC_LA1_F_LowBeamL)==1)<<10) | ((psignal2(FT_EC_LA1_F_LowBeamR)==1)<<11)\
                                    |((psignal2(FT_EC_LA1_F_WelcomeLamp)==1)<<12) | ((psignal2(FT_EC_LA1_F_LisencePlateLamp)==1)<<13) | ((psignal2(FT_EC_LA1_F_RCM_L_Fault)==1)<<14)\
                                    |((psignal2(FT_EC_LA1_F_RCM_R_Fault)==1)<<15) | ((psignal2(FT_EC_LA1_F_HCM_L_Fault)==1)<<16) | ((psignal2(FT_EC_LA1_F_HCM_R_Fault)==1)<<17);
                        }else if((ft_dbctype == DBC_TYPE_14)||(ft_dbctype == DBC_TYPE_27)){
                            cond = ((psignal(FT_EC_LA1_F_PosLampF)==1)<<0 | ((psignal(FT_EC_LA1_F_PosLampR)==1)<<1) |((psignal(FT_EC_LA1_F_RFogLamp)==1)<<2)\
                                    | ((psignal(FT_EC_LA1_F_ReverseLamp)==1)<<3) | ((psignal(FT_EC_LA1_F_DirectionLampL)==1)<<4) |((psignal(FT_EC_LA1_F_DirectionLampR)==1)<<5)\
                                    | ((psignal(FT_EC_LA1_F_BrakeLamp)==1)<<6) | ((psignal(FT_EC_LA1_F_CHMSL)==1)<<7) |((psignal(FT_EC_LA1_F_DayRunLamp)==1)<<8)\
                                    | ((psignal2(FT_EC_LA1_F_WelcomeLamp)==1)<<9) | ((psignal2(FT_EC_LA1_F_LisencePlateLamp)==1)<<10) | ((psignal2(FT_EC_LA1_F_HCM_L_Fault)==1)<<11)\
                                    | ((psignal2(FT_EC_LA1_F_HCM_R_Fault)==1)<<12));
                                    
                        }
                        break;

                    case FT_SPE_EVENT_ID_COMBSWITCH:             //组合开关系统故障 
                        if(ft_dbctype == DBC_TYPE_31){
                            cond = ((psignal2(FT_EC_LA1_F_SSMComError)==1)<<0) | ((psignal2(FT_EC_LA1_F_SSMFault)==1)<<1);
                        }else if((ft_dbctype == DBC_TYPE_14)||(ft_dbctype == DBC_TYPE_27)){
                            cond = ((psignal2(FT_EC_LA1_F_SSMLinError)==1)<<0);
                            if(SPE_TRACE){
                                log_o(LOG_FOTON, "comb14=%d %d",psignal2(FT_EC_LA1_F_SSMLinError),cond);
                            }
                        }
                        break;

                    case FT_SPE_EVENT_ID_WINDSYS:                //车窗系统故障 
                        if(ft_dbctype == DBC_TYPE_31){
                            cond = ((psignal2(FT_EC_BD1_RM_F_Error)==1)<<0) | ((psignal2(FT_EC_BD1_RM_F_LINError)==1)<<1)\
                                |((psignal2(FT_EC_BD1_WLM_LF_F_Error)==1)<<2) | ((psignal2(FT_EC_BD1_WLM_LF_F_LINError)==1)<<3)\
                                |((psignal2(FT_EC_BW1_WLM_RF_F_Error)==1)<<4) | ((psignal2(FT_EC_BW1_WLM_RF_F_LINError)==1)<<5)\
                                |((psignal2(FT_EC_BW1_WLM_LR_F_Error)==1)<<6) | ((psignal2(FT_EC_BW1_WLM_LR_F_LINError)==1)<<7)\
                                |((psignal2(FT_EC_BW1_WLM_RR_F_Error)==1)<<8) | ((psignal2(FT_EC_BW1_WLM_RR_F_LINError)==1)<<9);
                        }else if((ft_dbctype == DBC_TYPE_14)||(ft_dbctype == DBC_TYPE_27)){
                             cond = ((psignal2(FT_EC_BD1_F_DDCM)==1)<<0) | ((psignal2(FT_EC_BD1F_DDCMLINError)==1)<<1);
                        }
                        break;
                    case FT_SPE_EVENT_ID_RADARSYS:               //雷达系统故障 
                        cond = ((psignal2(FT_EC_BCM_F_FPASLINError)==1)<<0) | ((psignal2(FT_EC_BCM_F_RPASLINError)==1)<<1);
                        break;

                    case FT_SPE_EVENT_ID_AEBS:                   //自动紧急制动系统故障 
                        cond = (psignal2(FT_EC_FCS1_St_AEB) == 4);
                        break;

                    case FT_SPE_EVENT_ID_FCWS:                   //前碰撞预警系统故障 
                        cond = (psignal2(FT_EC_FCS1_St_FCW) == 4);
                        break;

                    case FT_SPE_EVENT_ID_LDS:                    //车道偏离系统故障 
                        cond = (psignal(FT_EC_FCS1_St_LDWFunctionStatus) == 4);
                        break;

                    case FT_SPE_EVENT_ID_ACS:                    //自适应巡航系统故障 
                        cond = (psignal2(FT_EC_FRS3_St_ACCMode) == 7);
                        break;

                    case FT_SPE_EVENT_ID_LDW:                    //车道偏离报警
                        cond = (psignal(FT_EC_FCS1_St_LDWFunctionStatus) == 3); 
                        break;

                    case FT_SPE_EVENT_ID_FCW:                    //前碰撞预警 
                        cond = (psignal2(FT_EC_FCS1_St_FCW) == 3);
                        break;

                    case FT_SPE_EVENT_ID_AEB:                    //自动紧急制动 
                        cond = (psignal2(FT_EC_FCS1_St_AEB) == 3);
                        break;           	
                }
                ft_spe_ec_cond[event_id] = cond;
                if(cond){
                    ft_spe_file.condmask |= m << event_id;
                }else{
                    ft_spe_file.condmask &= ~(m << event_id);
                }
                cond = ft_specific_event_check_happen(event_type,event_id,cond);
            }
            break;
        }
    }
    else if(event_type == FT_SPE_EVENT_TYPE_CFG)
    {
         cond = ft_dyn_event_check_happen(event_id - FT_SPE_EVENT_ID_CFG1);
    }
    return(cond);
}

static inline int ft_spe_judge31_mask(uint64_t mask, uint32_t msgid)
{
    int flag = 0;
    switch(msgid)
    {
        CASE_ID_REGULARDRIVING_CAR31
            FT_EVENT_JUDG31_0(mask,FT_SPE_EVENT_ID_REGULARDRIVING,flag);
            break;
        CASE_ID_HBB         
            FT_EVENT_JUDG31_0(mask,FT_SPE_EVENT_ID_HBB,flag);
            break;
        CASE_ID_COLD_START  
            FT_EVENT_JUDG31_0(mask,FT_SPE_EVENT_ID_COLD_START,flag);
            break;
        CASE_ID_EMS 
            FT_EVENT_JUDG31_0(mask,FT_SPE_EVENT_ID_EMS,flag);        
            break;
        CASE_ID_TPS     
            FT_EVENT_JUDG31_0(mask,FT_SPE_EVENT_ID_TPS,flag);    
            break;
        CASE_ID_COMBSWITCH 
            FT_EVENT_JUDG31_0(mask,FT_SPE_EVENT_ID_COMBSWITCH,flag); 
            break;
        CASE_ID_WINDSYS   
            FT_EVENT_JUDG31_0(mask,FT_SPE_EVENT_ID_WINDSYS,flag);  
            break;
        CASE_ID_RADARSYS  
            FT_EVENT_JUDG31_0(mask,FT_SPE_EVENT_ID_RADARSYS,flag);  
            break;
        CASE_ID_LDW    
            FT_EVENT_JUDG31_0(mask,FT_SPE_EVENT_ID_LDW,flag);     
            break;
        case 0x360:
            FT_EVENT_JUDG31_2(mask,flag);
            break;
        case 0x435:
            FT_EVENT_JUDG31_3(mask,flag);
            break;
        case 0x130:
            FT_EVENT_JUDG31_4(mask,flag);
            break;
        case 0x225:
            FT_EVENT_JUDG31_5(mask,flag);
            break;
        case 0x125:
            FT_EVENT_JUDG31_6(mask,flag);
            break;
        case 0x363:
            FT_EVENT_JUDG31_7(mask,flag);
            break;
        case 0x120:
            FT_EVENT_JUDG31_8(mask,flag);
            break;
        case 0x476:
        case 0x472:
        case 0x332:
        case 0x383:
            FT_EVENT_JUDG31_9(mask,flag);
            break;
        case 0x41B:
            FT_EVENT_JUDG31_10(mask,flag);
            break;
        case 0x31A:
        case 0x331:
        case 0x430:
            FT_EVENT_JUDG31_11(mask,flag);
            break;
        case 0x221:
            FT_EVENT_JUDG31_12(mask,flag);
            break;
        case 0x21A:
            FT_EVENT_JUDG31_13(mask,flag);
            break;
        case 0x470:
        case 0x039:
            FT_EVENT_JUDG31_14(mask,flag);
            break;
        case 0x319:
            FT_EVENT_JUDG31_15(mask,flag);
            break;
    }
    return(flag);
}


/*
 * fill event can data all the time
 * @msg: can message
 */
static int ft_spe_event_can_fill(CAN_MSG *msg)
{
    int flag = 1;
    uint64_t switchmask = 0;
    uint32_t MsgID = 0;
    if(ft_spe_filt()){
        switchmask = ft_spe_switch_mask;
        MsgID = msg->msgid;
        if((ft_dbctype == DBC_TYPE_14)||(ft_dbctype == DBC_TYPE_27)||(ft_dbctype == DBC_TYPE_31)){
            flag = ft_spe_judge31_mask(switchmask,MsgID);
        }
    }
    if(flag)
    {
        pthread_mutex_lock(&ft_canmsg_lock);
        //memcpy(&ft_cfg_canmsg.msg[ft_cfg_canmsg.msgin],msg,sizeof(CAN_MSG));
        FT_sMsg_FILL(ft_cfg_canmsg.msg[ft_cfg_canmsg.msgin],msg);
        ft_cfg_canmsg.msgin++;
        if(ft_cfg_canmsg.msgin >= FT_SPE_MAX_MSG_COUNT)
        {
            ft_cfg_canmsg.msgin = 0;
        }
        pthread_mutex_unlock(&ft_canmsg_lock);
    }
    return 0;
}
#endif //FT_SPE_CARTYPE_IS_P001

void ft_specific_set_cartype(unsigned char type)
{
    if(ft_dbctype != type){
        log_o( LOG_FOTON ,"ft_dbctype %d to %d ",ft_dbctype,type);
        ft_dbctype = type;
    }
}

static int ft_get_car_type(void)
{
#if FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5
    char dbcpath[256 + 1] = {0};
    unsigned int length = 256;

#ifdef FOTON_AUTO_REG
    if (0 == cfg_get_eol_para(EOL_CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#else
    if (0 == cfg_get_para(CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#endif
    {
        if(strstr(dbcpath, "[0]") != 0){
            return 0;
        }else if(strstr(dbcpath, "[1]") != 0){
            return 1;
        }else if(strstr(dbcpath, "[2]") != 0){
            return 2;
        }else if(strstr(dbcpath, "[3]") != 0){
            return 3;
        }else if(strstr(dbcpath, "[4]") != 0){
            return 4;
        }else if(strstr(dbcpath, "[6]") != 0){
            return 6;
        }
    }
#else
    unsigned int length = 256;
    uint8_t type = DBC_TYPE_UNKNOWN;
    length = sizeof(type);
    if(0 == cfg_get_eol_para(EOL_CFG_ITEM_FT_UDS_VEHICLE_TYPE, &type, &length))
    {
        log_o(LOG_FOTON,"vehicle type %d ",type);
        return type;
    }
#endif
    return -1;
}

#if FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5
static uint64_t ft_spe_get_event_cond_signal_value(int id)
{
    dbc_sig_t * sig;
    if((ft_inf)&&(id))
    {
        sig = (dbc_sig_t *)dbc_get_signal_from_id(id);
        return((uint64_t)sig->curr_val);
    }
    else
    {
        log_i(LOG_FOTON, "ft cond error id=%d",id); //20241230
    }
    return 0;
}


static double ft_spe_get_event_cond_signal_double_value(int id)
{
    dbc_sig_t * sig;
    if((ft_inf)&&(id))
    {
        sig = (dbc_sig_t *)dbc_get_signal_from_id(id);
        return(sig->curr_val);
    }
    else
    {
        //log_e(LOG_FOTON, "ft cond error id=%d",id);
    }
    return 0.0;
}

unsigned int ft_specific_event_check(unsigned int event_type, unsigned int event_id)
{
    unsigned int cond = 0;
    uint64_t m = 1ULL;
    //get value : ft_get_event_cond_signal_value  dbc_get_signal_value
    pfn_get_event_signal_value psignal = ft_spe_get_event_cond_signal_value; //dbc_get_signal_value
    pfn_get_event_signal_double_value psignaldouble = ft_spe_get_event_cond_signal_double_value; 
    uint64_t value = 0;
    if(ft_dbctype == DBC_TYPE_UNKNOWN)
    {
        return -1;
    }
    if(event_type == FT_SPE_EVENT_TYPE_DEFAULT)
    {
        switch(ft_dbctype){
            case DBC_TYPE_1:
            case DBC_TYPE_4:{
                switch(event_id)
                {
                    case FT_SPE_EVENT_ID_REGULARDRIVING:           //常规行驶数据
                        cond = ((psignal(map(FT_EC_ABS_ESP_VehicleSpeedVSOSig)) >= 1)&& \
                        ((psignal(map(FT_EC_BUS_VCU11_St_BrakSwitchSts)) == 1) || (psignal(map(FT_EC_BrakePedalStatus)) == 1)))|| \
                            ((uint64_t)((psignal(map(FT_EC_ABS_ESP_VehicleSpeedVSOSig)) > 10) &&  ((psignal(map(FT_EC_ParkBrake)) == 1) || (psignal(map(FT_EC_EPBSwitchState)) == 2)))<<1)|| \
                        ((uint64_t)(psignal(map(FT_EC_AEB_ACC_StatusDecelerationRequest)) < 0)<<2); //psignaldouble
                        if(SPE_TRACE){
                            log_i(LOG_FOTON, "regular_1=%X 1.VehicleSpeedVSOSig=%lld 2.BrakSwitchSts=%lld 3.BrakePedalStatus=%lld",cond,psignal(map(FT_EC_ABS_ESP_VehicleSpeedVSOSig)),
                                psignal(map(FT_EC_BUS_VCU11_St_BrakSwitchSts)),psignal(map(FT_EC_BrakePedalStatus))); 
                            log_i(LOG_FOTON, "4.ParkBrake=%lld 5.EPBSwitchState=%lld 6.StatusDecelerationRequest=%lld",psignal(map(FT_EC_ParkBrake)),psignal(map(FT_EC_EPBSwitchState)),
                                psignal(map(FT_EC_AEB_ACC_StatusDecelerationRequest)));
                        }
                        break;
                }
            }
            break;

            case DBC_TYPE_6:{
                switch(event_id)
                {
                    case FT_SPE_EVENT_ID_REGULARDRIVING://常规行驶数据
                        cond = (((psignal(map(FT_EC_BR1_N_VehicleSpeed))) > 1)&&(   \
                            ((psignal(map(FT_EC_EMS5_St_Bpedal))) == 1)||((psignal(map(FT_EC_EHB1_BrkPelPosAct))) > 3)||((psignal(map(FT_EC_VBUS_VCU11_St_BrakSwitchSts))) == 1)))|| \
                            ((uint64_t)(((psignal(map(FT_EC_BR1_N_VehicleSpeed))) > 10)&&(((psignal(map(FT_EC_EPB1_St_PBrakeSwInfo))) == 2)||((psignal(map(FT_EC_ICM1_N_Handbrake))) == 1)))<<1)|| \
                            ((uint64_t)((psignaldouble(map(FT_EC_FRS1_N_AEBTgtDeceleration))) < 0.0)<<2) ||   \
                            ((uint64_t)((psignaldouble(map(FT_EC_FRS3_N_ACCTgtAcceleration))) < 0.0)<<3);
                            if(SPE_TRACE){
                                log_o(LOG_FOTON, "regular_6=%X 1.VehicleSpeed=%lld 2.Bpedal=%lld 3.BrkPelPosAct=%lld 4.BrakSwitchSts=%lld",cond,psignal(map(FT_EC_BR1_N_VehicleSpeed)),\
                                    psignal(map(FT_EC_EMS5_St_Bpedal)),psignal(map(FT_EC_EHB1_BrkPelPosAct)),psignal(map(FT_EC_VBUS_VCU11_St_BrakSwitchSts)));
                                log_o(LOG_FOTON, "5.PBrakeSwInfo=%lld 6.Handbrake=%lld 7.AEBTgtDeceleration=%f 8.ACCTgtAcceleration=%f",psignal(map(FT_EC_EPB1_St_PBrakeSwInfo)),\
                                    psignal(map(FT_EC_ICM1_N_Handbrake)),psignaldouble(map(FT_EC_FRS1_N_AEBTgtDeceleration)),psignaldouble(map(FT_EC_FRS3_N_ACCTgtAcceleration)));
                            }
                        break;
                    case FT_SPE_EVENT_ID_HBB:           //HBB（真空不足辅助）功能
                        cond = (psignal(map(FT_EC_BR7_St_HBBIntervention)) == 1);
                        break;
                    case FT_SPE_EVENT_ID_TPS:           //胎压系统故障
                        cond = ((psignal(map(FT_EC_TPMS1_F_SensorFL))==1)<<0) | ((psignal(map(FT_EC_TPMS1_F_SensorFR))==1)<<1) 
                            | ((psignal(map(FT_EC_TPMS1_F_SensorRL))==1)<<2) | ((psignal(map(FT_EC_TPMS1_F_SensorRR))==1)<<3);
                        break;
                    case FT_SPE_EVENT_ID_LIGHTSYS:      //灯光系统故障
                    cond = ((psignal(map(FT_EC_LA1_F_PosLampF))==1)<<0) | ((psignal(map(FT_EC_LA1_F_PosLampR))==1)<<1) | ((psignal(map(FT_EC_LA1_F_RFogLamp))==1)<<2) 
                            | ((psignal(map(FT_EC_LA1_F_ReverseLamp))==1)<<3) | ((psignal(map(FT_EC_LA1_F_DirectionLampL))==1)<<4) | ((psignal(map(FT_EC_LA1_F_DirectionLampR))==1)<<5) 
                            | ((psignal(map(FT_EC_LA1_F_BrakeLamp))==1)<<6) | ((psignal(map(FT_EC_LA1_F_CHMSL))==1)<<7) | ((psignal(map(FT_EC_LA1_F_DayRunLamp))==1)<<8) 
                            | ((psignal(map(FT_EC_LA1_F_WelcomeLamp))==1)<<9) | ((psignal(map(FT_EC_LA1_F_LisencePlateLamp))==1)<<10) | ((psignal(map(FT_EC_LA1_F_HCM_L_Fault))==1)<<11)
                            | ((psignal(map(FT_EC_LA1_F_HCM_R_Fault))==1)<<12);
                        break;
                    case FT_SPE_EVENT_ID_COMBSWITCH:    //组合开关系统故障
                        cond = (psignal(map(FT_EC_LA1_F_SSMLinError))==1);
                        break;
                    case FT_SPE_EVENT_ID_WINDSYS:       //车窗系统故障
                        cond = ((psignal(map(FT_EC_BD1_F_DDCM))==1)<<0) | ((psignal(map(FT_EC_BD1F_DDCMLINError))==1)<<1) | ((psignal(map(FT_EC_BD1_F_SunroofLINError))==1)<<2);
                        break;
                    case FT_SPE_EVENT_ID_RADARSYS:      //雷达系统故障
                        cond = ((psignal(map(FT_EC_BCM_F_FPASLINError))==1)<<0) | ((psignal(map(FT_EC_BCM_F_RPASLINError))==1)<<1);
                        break;
                    case FT_SPE_EVENT_ID_ACCOMPRE_CAR6: //空调压缩机故障
                        cond = (psignal(map_EAS_ACCM_CmpsrSts_car6)==3);
                        break;
                    case FT_SPE_EVENT_ID_BATCOOL:       //电池制冷失效 
                        cond = ((psignal(map(FT_EC_VCU5_F_OverTemperature)) == 1)<<0);
                        break;
                    case FT_SPE_EVENT_ID_CREWCABINHEAT_CAR6: //乘员舱制热失效
                        cond = ((psignal(map_WPTC1_PTC)) == 1);
                        break;
                    case FT_SPE_EVENT_ID_ELECTDRIVE_CAR6:   //电驱动系统故障
                        cond = ((((psignal(map(FT_EC_MCU_220_MOT_VCU_REQ_car6)) != 0))&&(psignal(map(FT_EC_MCU_220_MOT_VCU_REQ_car6)) <= 5))<<0) |  \
                            (((psignal(map(FT_EC_MCU_225_MOT_VCU_REQ_car6)) != 0)&&(psignal(map(FT_EC_MCU_225_MOT_VCU_REQ_car6)) <= 5))<<1) | \
                            (((psignal(map(FT_EC_MCU2_226_MOT_VCU_REQ_car6)) != 0)&&(psignal(map(FT_EC_MCU2_226_MOT_VCU_REQ_car6)) <= 5))<<2); 
                        break;
                    case FT_SPE_EVENT_ID_BATSYS_CAR6:       //电池系统故障  
                        value = psignal(map(FT_EC_BMS_230_BattFAULT_VCU_REQ_car6));
                        cond = ((value == 4)<<0) \
                            | ((psignal(map(FT_EC_BMS_230_BATTFAULT_Indicator_car6)) == 1)<<1)
                            | (((psignal(map(FT_EC_BMS_230_HV_OFF_REQ_car6)) == 1)&&(value >= 3)&&(value <= 5))<<2); 
                        break;
                    case FT_SPE_EVENT_ID_VEHICHARG_CAR6:    //车载充电系统故障
                        cond = ((psignal(map(FT_EC_OBC_320_FaultLevel_car6)) != 0)<<0) |  \
                            ((psignal(map(FT_EC_OBC_321_OBC_STA_car6)) == 4)<<1);
                        break;
                    case FT_SPE_EVENT_ID_DCCONVERSION:      ///直流直流转换系统故障 (<=2)
                        cond = (((psignal(map(FT_EC_DCDC_351_FaultLevel)) != 0)&&(psignal(map(FT_EC_DCDC_351_FaultLevel)) <= 2))<<0) | \
                            (((psignal(map(FT_EC_DCDC_352_FaultLevel)) != 0)&&(psignal(map(FT_EC_DCDC_352_FaultLevel)) <= 2))<<1) | \
                            (((psignal(map(FT_EC_DCDC_353_FaultLevel)) != 0)&&(psignal(map(FT_EC_DCDC_353_FaultLevel)) <= 2))<<2) | \
                            (((psignal(map(FT_EC_DCDC_354_FaultLevel)) != 0)&&(psignal(map(FT_EC_DCDC_354_FaultLevel)) <= 2))<<3) | \
                            (((psignal(map(FT_EC_DCDC_355_FaultLevel)) != 0)&&(psignal(map(FT_EC_DCDC_355_FaultLevel)) <= 2))<<4) | \
                            (((psignal(map(FT_EC_DCDC_356_FaultLevel)) != 0)&&(psignal(map(FT_EC_DCDC_356_FaultLevel)) <= 2))<<5) | \
                            ((psignal(map_DCDC_351_STA) == 2)<<6) | ((psignal(map(FT_EC_DCDC_352_STA)) == 2)<<7) | \
                            ((psignal(map(FT_EC_DCDC_353_STA)) == 2)<<8) | ((psignal(map(FT_EC_DCDC_354_STA)) == 2)<<9) | \
                            ((psignal(map(FT_EC_DCDC_355_STA)) == 2)<<10) | ((psignal(map(FT_EC_DCDC_356_STA)) == 2)<<11);
                        break;
                    case FT_SPE_EVENT_ID_VEHICTR_CAR6:      //整车控制器故障
                        cond = (((psignal(map(FT_EC_VCU_213_VCU_FAULT_LEVEL_car6)) >= 3)&&(psignal(map(FT_EC_VCU_213_VCU_FAULT_LEVEL_car6)) <= 6))<<0) |  \
                            (((psignal(map(FT_EC_VCU_213_VCU_FAULT_LEVEL_car6)) == 2)&&(psignal(map(FT_EC_BMS_230_BattFAULT_VCU_REQ_car6)) == 0))<<1); //TODO
                        break;
                }
            }
            break;

            case DBC_TYPE_0:
            case  DBC_TYPE_3:
            {
                switch(event_id)
                {
                    case FT_SPE_EVENT_ID_REGULARDRIVING:           //常规行驶数据
                        cond = (((psignal(map_VBUS_VCU4_N_VehicleSpeed)) >= 1) && (((psignal(map(FT_EC_VBUS_VCU4_St_BrakeSta))) == 1) || ((psignal(map(FT_EC_EHB_N_BrakePedalPosition))) > 3) || ((psignal(map(FT_AEINF_BRAKE_ST))) > 10)))
                                ||((uint64_t)(((psignal(map_VBUS_VCU4_N_VehicleSpeed)) >= 10) && (((psignal(map(FT_EC_EPB_BraSwitch))) == 1) || ((psignal(map(FT_EC_ParkBtSwitch))) == 1) || ((psignal(map(FT_AEINF_PARK_BRAKE_LAMP))) == 1)))<<1)
                                ||((uint64_t)(((psignal(map(FT_AEINF_TG_Speed))) >= 1) && ((psignal(map(FT_AEINF_BRAKE_SWITCH))) == 1))<<2)
                                ||((uint64_t)(((psignal(map(FT_AEINF_TG_Speed))) >= 10) && (((psignal(map(FT_EC_EPB_BraSwitch))) == 1) || ((psignal(map(FT_EC_ParkBtSwitch))) == 1) || ((psignal(map(FT_AEINF_PARK_BRAKE_LAMP))) == 1)))<<3);
                                if(SPE_TRACE){
                                    log_i(LOG_FOTON, "regular_0=%X, 1.VCU4_N_VehicleSpeed=%lld 2.VBUS_VCU4_St_BrakeSta=%lld 3.EHB_N_BrakePedalPosition=%lld 4.FT_AEINF_BRAKE_ST=%lld",
                                        cond,psignal(map_VBUS_VCU4_N_VehicleSpeed),psignal(map(FT_EC_VBUS_VCU4_St_BrakeSta)),psignal(map(FT_EC_EHB_N_BrakePedalPosition)),psignal(map(FT_AEINF_BRAKE_ST)));
                                    log_i(LOG_FOTON, "5.EPB_BraSwitch=%lld 6.ParkBtSwitch=%lld 7.PARK_BRAKE_LAMP=%lld ",psignal(map(FT_EC_EPB_BraSwitch)),psignal(map(FT_EC_ParkBtSwitch)),psignal(map(FT_AEINF_PARK_BRAKE_LAMP))); 
                                    log_i(LOG_FOTON, "8.AEINF_TG_Speed=%lld 9.AEINF_BRAKE_SWITCH=%lld",psignal(map(FT_AEINF_TG_Speed)),psignal(map(FT_AEINF_BRAKE_SWITCH)));
                                }
                        break;
                    case FT_SPE_EVENT_ID_STEERING:                   //转向系统故障 
                        value = psignal(map(FT_EC_EHPS_WarningLamp));
                        cond = ((value == 1) || (value == 2));
                        break;
                    case FT_SPE_EVENT_ID_EPBRUNST:                  //EPB运行状态
                        cond = (psignal(map(FT_EC_EPB1_WarningLamp)) == 1);
                        break;
                    case FT_SPE_EVENT_ID_ASRNONSLIP:                //ASR防滑激活
                        cond = ((psignal(map(FT_EC_ASREngCtrlActive)) == 1)<<0)|((psignal(map(FT_EC_ASRBrakeCtrlActive)) == 1)<<1);
                        break;
                    case FT_SPE_EVENT_ID_ABSANTILOCK:                //ABS防抱死制动激活
                        cond = (psignal(map(FT_EC_AntiLockBrakingActive)) == 1);
                        break;
                    case FT_SPE_EVENT_ID_HSARAMPSTART:                //HSA坡道起步辅助功能激活
                        cond = (psignal(map(FT_EC_HillHolderMode)) == 1);
                        break;
                    case FT_SPE_EVENT_ID_ESCELECTSTAB:                //ESC电子稳定控制系统功能激活
                        cond = ((psignal(map(FT_EC_VDCInformationSignal)) == 1)&&(psignal(map(FT_EC_VDCFullyOperational)) == 1));
                        break;
                    case FT_SPE_EVENT_ID_STOPFUNC:                  //临停功能激活
                        cond = ((psignal(map(FT_EC_HaltBrakeSwitch)) == 1)&&(psignal(map(FT_EC_HillHolderMode)) == 1));
                        break;
                    case FT_SPE_EVENT_ID_ABSEBS:                    //ABS/EBS故障
                        cond = (psignal(map(FT_EC_EBSAmberWarningSignal)) == 1);
                        break;
                    case FT_SPE_EVENT_ID_ELECAIRCOMPRE:                //电动空压机故障
                        value = psignal(map(FT_EC_IMCUA_420_FAULT));
                        cond = ((value == 1) || (value == 2));
                        break;
                    /*case FT_SPE_EVENT_ID_AVHFUNC:                       //AVH功能激活
                        cond = (psignal(map(FT_EC_EPB1_WarningLamp)) == 1);
                        break;*/
                    case FT_SPE_EVENT_ID_ENERGYRECOVERY:                //能量回收功能关闭
                        {
                            /*unsigned int tmp = 0;
                            pthread_mutex_lock(&ft_spe_18FFFDDE_crbs_lock);
                            tmp = ft_18FFFDDE_crbs_rx;
                            pthread_mutex_unlock(&ft_spe_18FFFDDE_crbs_lock);*/
                            value = psignal(map(FT_EC_EHB_F_FailLevel));
                            cond = ((((value >= 2) && (value <= 4)))<<0) | \
                                (/*(tmp >= 2)&&*/((psignal(map(FT_EC_CRBS_St_Active))==0)<<1)) | \
                                ((psignal(map(FT_EC_CRBS_St_Available))==1)<<2);
                        }
                        break;
                    case FT_SPE_EVENT_ID_EHPSYS:                        //EHP系统故障
                        value = psignal(map(FT_EC_EHP_FailureLevel));
                        cond = ((value == 1) || (value == 2));
                        break;
                    case FT_SPE_EVENT_ID_ACCOMPRE_CAR0:                        //空调压缩机故障
                        cond = (psignal(map(FT_EC_EAS_ACCM_CmpsrSts_car0)) == 3);
                        break;
                    case FT_SPE_EVENT_ID_CREWCABINHEAT_CAR0:                   //乘员舱制热失效
                        cond = (psignal(map(FT_EC_PTC_Fault)) == 1);
                        break;
                    case FT_SPE_EVENT_ID_VEHICTR_CAR0:                   //整车控制器故障
                        cond = (((psignal(map(FT_EC_VCU_213_VCU_FAULT_LEVEL_car0)) >= 3)&&(psignal(map(FT_EC_VCU_213_VCU_FAULT_LEVEL_car0)) <= 5))<<0) |  \
                            (((psignal(map(FT_EC_VCU_213_VCU_FAULT_LEVEL_car0)) == 2)&&(psignal(map(FT_EC_BMS_230_BattFAULT_VCU_REQ_car0)) == 0))<<1); //TODO
                        break;
                    case FT_SPE_EVENT_ID_ELECTDRIVE_CAR0:                   //电驱动系统
                        cond = (((psignal(map(FT_EC_MCU_220_MOT_VCU_REQ_car0)) != 0)&&(psignal(map(FT_EC_MCU_220_MOT_VCU_REQ_car0)) <= 5))<<0) |  \
                            (((psignal(map(FT_EC_MCU_225_MOT_VCU_REQ_car0)) != 0)&&(psignal(map(FT_EC_MCU_225_MOT_VCU_REQ_car0)) <= 5))<<1) | \
                            (((psignal(map(FT_EC_MCU2_226_MOT_VCU_REQ_car0)) != 0)&&(psignal(map(FT_EC_MCU2_226_MOT_VCU_REQ_car0)) <= 5))<<2); 
                        break;
                    case FT_SPE_EVENT_ID_BATSYS_CAR0:                   //电池系统故障
                        value = psignal(map(FT_EC_BMS_230_BattFAULT_VCU_REQ_car0));
                        cond = ((value == 4)<<0) \
                            | ((psignal(map(FT_EC_BMS_230_BATTFAULT_Indicator_car0)) == 1)<<1)
                            | (((psignal(map(FT_EC_BMS_230_HV_OFF_REQ_car0)) == 1)&&(value >= 3))<<2); 
                        break;
                    case FT_SPE_EVENT_ID_VEHICHARG_CAR0:                   //车载充电系统故障
                        cond = ((psignal(map(FT_EC_OBC_320_FaultLevel_car0)) != 0)<<0) |  \
                            ((psignal(map(FT_EC_OBC_321_OBC_STA_car0)) == 4)<<1);
                        break;
                    case FT_SPE_EVENT_ID_FUELCELL:                   //燃料电池系统故障
                        value = psignal(map(FT_EC_FCU_376_FCErrGrd));
                        cond = ((value >= 1) && (value <= 3));
                        break;
                    case FT_SPE_EVENT_ID_ASTERNRADAR:                //倒车雷达系统异常
                        cond = ((psignal(map(FT_EC_BDM_F_RPASLINError)) == 1)<<0) |  \
                            ((psignal(map(FT_EC_BDM_F_RPASPowerError)) == 1)<<1);
                        break;
                    case FT_SPE_EVENT_ID_TURNLIGHT:                //转向灯故障
                        cond = ((psignal(map(FT_EC_LEDleftfrontturnlightErrST)) == 1)<<0) |  \
                            ((psignal(map(FT_EC_LEDrightfrontturnlightErrST)) == 1)<<1) | \
                            ((psignal(map(FT_EC_LEDleftrearturnlightErrST)) == 1)<<2) | \
                            ((psignal(map(FT_EC_LEDrightrearturnlightErrST)) == 1)<<3);
                        break;
                    case FT_SPE_EVENT_ID_VIHIABNORMAL:                //设防状态下，车辆异常
                        cond = (psignal(map(FT_EC_SecAlarm)) == 3);
                        break;
                }
            }
            break;
        }
        ft_spe_ec_cond[event_id] = cond;
        if(cond){
            ft_spe_file.condmask |= m << event_id;
        }else{
            ft_spe_file.condmask &= ~(m << event_id);
        }
        cond = ft_specific_event_check_happen(event_type,event_id,cond);
    }
    else if(event_type == FT_SPE_EVENT_TYPE_CFG){
        cond = ft_dyn_event_check_happen(event_id - FT_SPE_EVENT_ID_CFG1);
    }
    return(cond);
}

static inline int ft_spe_judge6_mask(uint64_t mask, uint32_t msgid)
{
    int flag = 0;
    switch(msgid)
    {
        CASE_ID_REGULARDRIVING_CAR6
            FT_EVENT_JUDG6_0(mask,FT_SPE_EVENT_ID_REGULARDRIVING,flag);
            break;
        CASE_ID_HBB    //FT_SPE_EVENT_ID_HBB
            FT_EVENT_JUDG6_0(mask,FT_SPE_EVENT_ID_HBB,flag);
            break;
        CASE_ID_TPS     //FT_SPE_EVENT_ID_TPS
            FT_EVENT_JUDG6_0(mask,FT_SPE_EVENT_ID_TPS,flag);
            break;
        CASE_ID_COMBSWITCH   //FT_SPE_EVENT_ID_COMBSWITCH
            FT_EVENT_JUDG6_0(mask,FT_SPE_EVENT_ID_COMBSWITCH,flag);
            break;
        CASE_ID_WINDSYS   //FT_SPE_EVENT_ID_WINDSYS
            FT_EVENT_JUDG6_0(mask,FT_SPE_EVENT_ID_WINDSYS,flag);
            break;
        CASE_ID_RADARSYS     //FT_SPE_EVENT_ID_RADARSYS
            FT_EVENT_JUDG6_0(mask,FT_SPE_EVENT_ID_RADARSYS,flag);
            break;
        CASE_ID_CREWCABINHEAT_CAR6          //FT_SPE_EVENT_ID_CREWCABINHEAT_CAR6
            FT_EVENT_JUDG6_0(mask,FT_SPE_EVENT_ID_CREWCABINHEAT_CAR6,flag);
            break;
        CASE_ID_ELECTDRIVE_CAR6         //FT_SPE_EVENT_ID_ELECTDRIVE_CAR6
            FT_EVENT_JUDG6_0(mask,FT_SPE_EVENT_ID_ELECTDRIVE_CAR6,flag);
            break;
        CASE_ID_BATSYS_CAR6      //FT_SPE_EVENT_ID_BATSYS_CAR6
        //case 0x246://no TODO
        //case 0x249://no TODO
        //case 0x255://no TODO
        //case 0x256://no TODO
            FT_EVENT_JUDG6_0(mask,FT_SPE_EVENT_ID_BATSYS_CAR6,flag);
            break;
        CASE_ID_VEHICHARG_DCCON     //FT_SPE_EVENT_ID_VEHICHARG_CAR6 FT_SPE_EVENT_ID_DCCONVERSION
        case 0x31C:   //no TODO
            FT_EVENT_JUDG6_2(mask,flag);
            break;
        CASE_ID_VEHICTR_CAR6         //FT_SPE_EVENT_ID_VEHICTR_CAR6
            FT_EVENT_JUDG6_0(mask,FT_SPE_EVENT_ID_VEHICTR_CAR6,flag);
            break;
        case 0x381:	//7/8/14
        case 0x522:
            FT_EVENT_JUDG6_3(mask,flag);
            break;
        case 0x576:	//7/8/9
        case 0x36C:
        case 0x46C:
        case 0x57C:
            FT_EVENT_JUDG6_4(mask,flag);
            break;
        case 0x550:	//9/12/13
            FT_EVENT_JUDG6_5(mask,flag);
            break;
        case 0x221:	//0/10/11/12/13
            FT_EVENT_JUDG6_6(mask,flag);
            break;
        case 0x212:	//10/14
            FT_EVENT_JUDG6_7(mask,flag);
            break;
        case 0x321:	//1/12/13
            FT_EVENT_JUDG6_8(mask,flag);
            break;
        case 0x360:	//3/4
            FT_EVENT_JUDG6_9(mask,flag);
            break;
        
        case 0x214:	//10/11/12/13/14
            FT_EVENT_JUDG6_10(mask,flag);
            break;
        case 0x231:	//10/11
            FT_EVENT_JUDG6_11(mask,flag);
            break;
        case 0x351:	//10/12/13
            FT_EVENT_JUDG6_12(mask,flag);
            break;
        case 0x311:	//11/12/13/14
            FT_EVENT_JUDG6_13(mask,flag);
            break;
        case 0x312:	//11/12/13
        case 0x31A:
        case 0x31B:
            FT_EVENT_JUDG6_14(mask,flag);
            break;
        case 0x350:	//12/13/14
            FT_EVENT_JUDG6_15(mask,flag);
            break;
        case 0x435: //0/1
        case 0x130:
            FT_EVENT_JUDG6_16(mask,flag);
            break;
        case 0x352:
        case 0x353:
        case 0x354:
        case 0x355:
        case 0x233:
        case 0x230:
            FT_EVENT_JUDG6_17(mask,flag);
            break;
        case 0x356:
            FT_EVENT_JUDG6_18(mask,flag);
            break;
        case 0x211:
        case 0x210:
            FT_EVENT_JUDG6_19(mask,flag);
            break; 
    }
    return(flag);
}

static inline int ft_spe_judge0_mask(uint64_t mask, uint32_t msgid)
{ 
    int flag = 0;
    switch(msgid)
    {
        /*CASE_ID_STEERING    //FT_SPE_EVENT_ID_STEERING
            FT_EVENT_JUDG0_0(mask,FT_SPE_EVENT_ID_STEERING,flag);
            break;*/
        CASE_ID_EPBRUNST    //FT_SPE_EVENT_ID_EPBRUNST 
            FT_EVENT_JUDG0_0(mask,FT_SPE_EVENT_ID_EPBRUNST,flag);
            break;
        CASE_ID_ELECAIRCOMPRE   //FT_SPE_EVENT_ID_ELECAIRCOMPRE
            FT_EVENT_JUDG0_0(mask,FT_SPE_EVENT_ID_ELECAIRCOMPRE,flag);
            break;
        /*CASE_ID_AVHFUNC         //FT_SPE_EVENT_ID_AVHFUNC
            FT_EVENT_JUDG0_0(mask,FT_SPE_EVENT_ID_AVHFUNC,flag);
            break;*/
        CASE_ID_ENERGYRECOVERY    //FT_SPE_EVENT_ID_ENERGYRECOVERY 
            FT_EVENT_JUDG0_0(mask,FT_SPE_EVENT_ID_ENERGYRECOVERY,flag);
            break;
        CASE_ID_EHPSYS          //FT_SPE_EVENT_ID_EHPSYS
            FT_EVENT_JUDG0_0(mask,FT_SPE_EVENT_ID_EHPSYS,flag);
            break;
        CASE_ID_VEHICTR_CAR0    //FT_SPE_EVENT_ID_VEHICTR_CAR0
            FT_EVENT_JUDG0_0(mask,FT_SPE_EVENT_ID_VEHICTR_CAR0,flag);
            break;
        CASE_ID_ELECTDRIVE_CAR0 //FT_SPE_EVENT_ID_ELECTDRIVE_CAR0
            FT_EVENT_JUDG0_0(mask,FT_SPE_EVENT_ID_ELECTDRIVE_CAR0,flag);
            break;
        CASE_ID_BATSYS_CAR0      //FT_SPE_EVENT_ID_BATSYS_CAR0
        //case 0x246://no TODO
        //case 0x249://no TODO
        //case 0x255://no TODO
        //case 0x256://no TODO
            FT_EVENT_JUDG0_0(mask,FT_SPE_EVENT_ID_BATSYS_CAR0,flag);
            break;
        CASE_ID_VEHICHARG_CAR0     //FT_SPE_EVENT_ID_VEHICHARG_CAR0
        case 0x31C:   //no TODO
            FT_EVENT_JUDG0_0(mask,FT_SPE_EVENT_ID_VEHICHARG_CAR0,flag);
            break;
        CASE_ID_FUELCELL     //FT_SPE_EVENT_ID_FUELCELL
            FT_EVENT_JUDG0_0(mask,FT_SPE_EVENT_ID_FUELCELL,flag);
            break;
        CASE_ID_ASTERNRADAR    //FT_SPE_EVENT_ID_ASTERNRADAR
            FT_EVENT_JUDG0_0(mask,FT_SPE_EVENT_ID_ASTERNRADAR,flag);
            break;
        CASE_ID_TURNLIGHT    //FT_SPE_EVENT_ID_TURNLIGHT
            FT_EVENT_JUDG0_0(mask,FT_SPE_EVENT_ID_TURNLIGHT,flag);
            break;
        CASE_ID_ACCOMPRE_CAR0    //FT_SPE_EVENT_ID_ACCOMPRE_CAR0
            FT_EVENT_JUDG0_0(mask,FT_SPE_EVENT_ID_ACCOMPRE_CAR0,flag);
            break;
        CASE_ID_CREWCABINHEAT_CAR0    //FT_SPE_EVENT_ID_CREWCABINHEAT_CAR0
            FT_EVENT_JUDG0_0(mask,FT_SPE_EVENT_ID_CREWCABINHEAT_CAR0,flag);
            break;
        CASE_ID_REGULARDRIVING_CAR0 //FT_SPE_EVENT_ID_REGULARDRIVING
            FT_EVENT_JUDG0_0(mask,FT_SPE_EVENT_ID_REGULARDRIVING,flag);
            break;
        case 0xCFE6CEE:     //0/1
            FT_EVENT_JUDG0_1(mask,flag)
            break;
        case 0x18FF12EF:	//0/1/3/4/5/6/11
            FT_EVENT_JUDG0_2(mask,flag)
            break;			
        case 0x18F0010B:	//0/3/4/5/6/7/8/11
            FT_EVENT_JUDG0_3(mask,flag)
            break;				
        case 0x18FEBF0B:	//3/4/5/6/7/8
        case 0x18FEAD0B:
        case 0x08FE6E0B:
            FT_EVENT_JUDG0_4(mask,flag)
            break;
        case 0x0C00000B:	//3/6/8
            FT_EVENT_JUDG0_5(mask,flag)
            break;
        case 0x18FEF121:	//0  20241219(3/4/5)
            FT_EVENT_JUDG0_6(mask,flag)
            break;
        case 0x18FDC40B:	//5/7/8
            FT_EVENT_JUDG0_7(mask,flag)
            break;
        case 0x18FE4F0B:	//0/6/8
        case 0x18F0090B:
            FT_EVENT_JUDG0_8(mask,flag)
            break;
        case 0x18FFFEDE:	//0/2/10/11
            FT_EVENT_JUDG0_9(mask,flag);
            break;
        case 0x18FF25EF:	//13/14/15
            FT_EVENT_JUDG0_10(mask,flag);
            break;
        case 0x18FFBB19:	//13/14
        case 0x18FFBC19:
            FT_EVENT_JUDG0_11(mask,flag);
            break;
        case 0x212:	//15/16
            FT_EVENT_JUDG0_12(mask,flag);
            break;
        case 0x213:	//15/19
            FT_EVENT_JUDG0_13(mask,flag);
            break;
        case 0x214:	//15/16/17/18   
            FT_EVENT_JUDG0_14(mask,flag);
            break;
        case 0x311:	//15/17/18/19
            FT_EVENT_JUDG0_15(mask,flag);
            break;
        case 0x350:	//15/18
            FT_EVENT_JUDG0_16(mask,flag);
            break;
        case 0x221:	//16/17/18/19
            FT_EVENT_JUDG0_17(mask,flag);
            break;
        case 0x312:	//17/18
        case 0x31A:
        case 0x31B:
            FT_EVENT_JUDG0_18(mask,flag);
            break;
        case 0x351:	//16/18/19
        case 0x352:	
        case 0x353:
        case 0x354:
        case 0x355:
            FT_EVENT_JUDG0_19(mask,flag);
            break;
        case 0x356:
            FT_EVENT_JUDG0_20(mask,flag);
            break;
        case 0x231:	//16/17/19
            FT_EVENT_JUDG0_21(mask,flag);
            break;
        case 0x18FF0CEC:	//21/22
            FT_EVENT_JUDG0_22(mask,flag);
            break;
        case 0x18FF3913:    //0/30     
            FT_EVENT_JUDG0_23(mask,flag);
            break;
        case 0x18FF1EEF:    //0/38
            FT_EVENT_JUDG0_24(mask,flag);
            break;
        case 0x18FFB150:    //0/31
            FT_EVENT_JUDG0_25(mask,flag);
            break;
        case 0x233:
        case 0x230:
            FT_EVENT_JUDG0_26(mask,flag);
            break;
        case 0x211:
        case 0x210:
            FT_EVENT_JUDG0_27(mask,flag);
            break;
    }
    return(flag);
}

static inline int ft_spe_judge1_mask(uint64_t mask, uint32_t msgid)
{ 
    int flag = 0;
    switch(msgid)
    {
        CASE_ID_REGULARDRIVING_CAR1    //FT_SPE_EVENT_ID_REGULARDRIVING
            FT_EVENT_JUDG1_0(mask,FT_SPE_EVENT_ID_REGULARDRIVING,flag);
            break;
    }
    return(flag);
}

static int ft_spe_event_can_fill( CAN_MSG *msg)
{
    int flag = 1;
    uint64_t switchmask = 0;
    uint32_t MsgID = 0;
    if(ft_spe_filt()){
        switchmask = ft_spe_switch_mask;
        MsgID = msg->msgid;
        if(ft_dbctype == DBC_TYPE_6){
            flag = ft_spe_judge6_mask(switchmask,MsgID);
        }else if((ft_dbctype == DBC_TYPE_0)||(ft_dbctype == DBC_TYPE_3)){
            flag = ft_spe_judge0_mask(switchmask,MsgID);
            /*pthread_mutex_lock(&ft_spe_18FFFDDE_crbs_lock);
            if((ft_18FFFDDE_crbs_rx < 3)&&(MsgID == 0x18FFFDDE)){
                ft_18FFFDDE_crbs_rx++;
            }
            pthread_mutex_unlock(&ft_spe_18FFFDDE_crbs_lock);*/
        }else if((ft_dbctype == DBC_TYPE_1)||(ft_dbctype == DBC_TYPE_4)){
            flag = ft_spe_judge1_mask(switchmask,MsgID);
        }
    }
    if(flag)
    {
        pthread_mutex_lock(&ft_canmsg_lock); 
        //memcpy(&ft_cfg_canmsg.msg[ft_cfg_canmsg.msgin],msg,sizeof(CAN_MSG));
        FT_sMsg_FILL(ft_cfg_canmsg.msg[ft_cfg_canmsg.msgin],msg);
        ft_cfg_canmsg.msgin++;
        if(ft_cfg_canmsg.msgin >= FT_SPE_MAX_MSG_COUNT)
        {
            ft_cfg_canmsg.msgin = 0;
        }
        pthread_mutex_unlock(&ft_canmsg_lock);
    }
    return 0;
}
#endif //FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5


uint64_t ft_specific_event_get_switch(void)
{
    return(ft_spe_file.switchmask);
}

int ft_specific_event_set_switch(const unsigned char * data, int len)
{
    int ret = -1;
    int i = 0;
    uint64_t tmp = ft_spe_file.switchmask;
    if((data)&&(len == FT_SPE_DOWN_SWITCH_SIZE))
    {
        log_o(LOG_FOTON, "spe switch %02X-%02X-%02X-%02X %02X-%02X-%02X-%02X %02X-%02X-%02X-%02X",
            data[0],data[1],data[2],data[3],data[4],data[5],data[6],data[7],data[8],data[9],data[10],data[11]);

        if(0 != memcmp(ft_spe_event_mask_switch,data,len))
        {
            memcpy(ft_spe_event_mask_switch,data,FT_SPE_DOWN_SWITCH_SIZE);
            cfg_set_para(CFG_ITEM_SPE_EVENT_SWITCH,ft_spe_event_mask_switch,FT_SPE_DOWN_SWITCH_SIZE);
            log_o(LOG_FOTON, "renew switch for dbc%d",ft_dbctype);
            ret = 0;
        }
    }
    ft_spe_file.switchmask = 0;
    for(i = 8; i > 0; i--) //current max bit 63(8 Byte) [8]HighByte?
    {
        ft_spe_file.switchmask = ft_spe_file.switchmask << 8;
        ft_spe_file.switchmask |= ft_spe_event_mask_switch[i-1];
    } 
    ft_spe_switch_mask = ft_spe_file.switchmask;
    log_o(LOG_FOTON, "update switch %llX to %llX",tmp,ft_spe_file.switchmask);
    return(ret);
}

#ifdef FUNC_CAR_38
/*
 * can data call back
 * @event: can message
 * @arg1: point to CAN_MSG
 * @arg2: count of CAN_MSG
 */
static int ft_spe_event_can_callback(uint32_t event, uint32_t arg1, uint32_t arg2)
{
    switch (event)
    {
        case CAN_EVENT_ACTIVE:
            ft_spe_canact = 1;
            break;

        case CAN_EVENT_SLEEP:
        case CAN_EVENT_TIMEOUT:
            ft_spe_canact = 0;
            /*pthread_mutex_lock(&ft_spe_18FFFDDE_crbs_lock);
            ft_18FFFDDE_crbs_rx = 0;
            pthread_mutex_unlock(&ft_spe_18FFFDDE_crbs_lock);*/
            break;

        case CAN_EVENT_DATAIN:
            {
                CAN_MSG *msg = (CAN_MSG *)arg1;
                int i = 0;
                
                if(!ft_getRegState())
                {
                    return 0;
                }
                
                while (ft_spe_canact && (i < arg2))
                {
                    if (msg->type == 'C')
                    {
                        ft_spe_event_can_fill(msg);
                    }
                    msg++;
                    i++;
                }
                break;
            }

        default:
            break;
    }

    return 0;
}
#else
/*
 * can data call back
 * @event: can message
 * @arg1: point to CAN_MSG
 * @arg2: count of CAN_MSG
 */
static void cancb_ft_spe_event_can_callback(uint32_t event, long arg1, long arg2)
{
    switch (event)
    {
        case CANEV_ACTIVE:
            ft_spe_canact = 1;
            break;

        case CANEV_DEACTIVE:
            ft_spe_canact = 0;
            break;

        case CANEV_DATA:
            {
                int cnt = arg2;
                canpdu_t *pdu;
                if (!arg1){
                    return;
                }
                pdu = (void*)arg1;
                for (cnt = arg2; cnt; cnt--) {
                    if (pdu->msid != -1){
                        //printf("Testmsid=%X port=%X size=%X invalid=%X stat=%X\r\n",pdu->msid,pdu->port,pdu->size,pdu->invalid,pdu->state); //20250919
                        //ft_spe_event_can_fill(msg);
                    }
                    pdu = CAN_NEXT_PDU(pdu);
                }
                break;
            }
        case CANEV_TAG:
            break;
        default:
            break;
    }
}
DECLARE_CANCB(ft_spe_event_can_callback);
#endif

/*
 * net wakeup
 */
void ft_spe_net_wakeup(void)
{
    log_i(LOG_FOTON, " [foton] net wakeup");
    ft_spe_netctl = 1;
}

/*
 * net sleep 
 */
void ft_spe_net_sleep(void)
{
    log_i(LOG_FOTON, " [foton] net sleep");
    ft_spe_netctl = 0;
}


static int ft_spe_event_canmsg_valid(uint64_t eventmask, uint32_t MsgID)
{
    int flag = 0;
    if(MsgID == 0)
    {
        //log_i(LOG_FOTON, "ft canmsg id 0");
        return(flag);
    }
#if FT_SPE_CARTYPE_IS_P001
    if((ft_dbctype == DBC_TYPE_14)||(ft_dbctype == DBC_TYPE_27)||(ft_dbctype == DBC_TYPE_31)){
        flag = ft_spe_judge31_mask(eventmask,MsgID);
    }
#elif FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5
    if(ft_dbctype == DBC_TYPE_6){
        flag = ft_spe_judge6_mask(eventmask,MsgID);
    }else if((ft_dbctype == DBC_TYPE_0)||(ft_dbctype == DBC_TYPE_3)){
        flag = ft_spe_judge0_mask(eventmask,MsgID);
    }else if((ft_dbctype == DBC_TYPE_1)||(ft_dbctype == DBC_TYPE_4)){
        flag = ft_spe_judge1_mask(eventmask,MsgID);
    }
#endif
    return(flag);
}

/*
 * open file
 * @mode: 0:quick 1:slow
 * @cur_tickms: system tick ms 
 */
static int ft_open_file(const char *path, const char *mode)
{
    int ret = -1;
    if(ft_spe_file.gzfp == NULL)
    {
        ft_spe_file.gzfp = dynopen(path,mode);
        if(ft_spe_file.gzfp == NULL)
        {
            return(ret);
        }
        ret = 0;
    }
    else
    {
        ret = 0;
    }
    return (ret);
}

/*
 * close file
 * @ft_file_type: 0:quick 1:slow
 * @end_flag: 0:no 1:yes
 */
static int  ft_close_file(unsigned char ft_file_type,unsigned char end_flag)
{
    int ret = -1;
    if((!ft_file_type)||((ft_file_type)&&(end_flag)))
    {
        if(ft_spe_file.gzfp)
        {
            dynclose(ft_spe_file.gzfp);
            ft_spe_file.gzfp = NULL;
            ret = 0;
        }
    }
    return (ret);
}

/*
 * _2_ up event data zip
 */
static int ft_specific_data_set_state(unsigned int state)
{
    int ret = 0;
    if(ft_spe_data.ustate != state)
    {
        log_i(LOG_FOTON, "spe data from %d to %d",ft_spe_data.ustate,state);
        ft_spe_data.ustate = state;
        ft_spe_data.tstate = 0;
        switch(state)
        {
            case FT_SPE_EVENT_DATASTATE_TIMEOVER:
            case FT_SPE_EVENT_DATASTATE_NONE:
                ft_close_file(ft_file_type,1);
                break;
        }
    }
    return(ret);
}
 
static char * ft_getDir(unsigned int txflag)
{
    if(txflag)
    {
        return "Tx";
    }
    return "Rx";
}

/*
 * get special event data which id is happen per second
 * @ustate: ref FT_SPE_EVENT_DATASTATE_ENUM
 * @cur_tickms: system tick ms 
 * @mask: event mask
 */
#define ASC_LINE_STR_SIZE 255
static int ft_specific_event_get_data(unsigned int ustate, uint64_t cur_tickms,uint64_t curmask)
{
    static unsigned char index_back = 0xFF; //for save once per index
    unsigned int writecount = 0;
    unsigned int  i = 0;
    unsigned int  j = 0;
    unsigned int index_current = 0;
    unsigned int index_in = 0;
    unsigned int index_out = 0;
    unsigned int  count = 0;
    unsigned int  count_max = FT_SPE_MAX_MSG_COUNT;
    uint32_t uptime = 0;
    uint32_t miscUptime = 0;
    CAN_sMSG * eventmsg = NULL;
    CAN_sMSG * msg = NULL;
    unsigned char candatalen = 8;  //must 8 
    char line[ASC_LINE_STR_SIZE+1];
    float second = 0;
    float lower = 0;
    int ret = 0;
    int flag = 1;
    index_current = ft_30s_out;
    #ifdef FUNC_DEBUG_SPE
    log_i(LOG_FOTON, "ft get_data cur mask=%llX index=%d state=%d path[0]=%X",curmask,index_back,ustate,ft_spe_file.fpath[0]);
    #endif
    if(ft_spe_file.fpath[0] == 0)
    {
        //log_i(LOG_FOTON, "event asc open fail by path");
        return -2;
    }
    if(index_back == index_current)
    {
        //log_i(LOG_FOTON, "ft saved index=%d,out=%d,tick=%lld",index_back,index_out,cur_tickms);
        return(ret);
    }
    if(ft_open_file(ft_spe_file.fpath, "ab") == -1)
    {
        log_e(LOG_FOTON, "event file open %s fail (%s)", ft_spe_file.fpath, strerror(errno));
        return -3;
    }

    if(1)   //the earliest(oldest) 1 second
    {
        index_out = ft_30s_offset[(index_current + FT_SPE_EVENT_30S_BUF - 1) % FT_SPE_EVENT_30S_BUF];
        index_in  = ft_30s_offset[index_current % FT_SPE_EVENT_30S_BUF];
        //log_i(LOG_FOTON, "happened_1 out=%d in=%d (cur=%d) tick=%lld",index_out,index_in,index_current,cur_tickms);
        index_back = index_current;
    }
    
    pthread_mutex_lock(&ft_canmsg_lock);
    eventmsg = &ft_cfg_canmsg.msg[0];
    pthread_mutex_unlock(&ft_canmsg_lock);
    if(index_in >= index_out)
    {
        count = index_in - index_out;
    }
    else
    {
        count = (index_in + count_max)- index_out;
    }
    count = count > count_max ? count_max : count;
    log_i(LOG_FOTON, "caninfo st=%d out=%d,in=%d,cnt=%d(%d)",ustate,index_out,index_in,count,count_max);
    #ifdef FUNC_DEBUG_SPE
    log_o(LOG_FOTON, "can all mask write out=%d curmask=%llX",ft_30s_out,curmask);
    #endif
    if((eventmsg)&&(count))
    {
        for(i = 0; i < count; i++)
        {
            memset(line,0,sizeof(line));
            msg = &eventmsg[(index_out++)%FT_SPE_MAX_MSG_COUNT];
            if(ft_spe_filt() || ( dyn_count() && ((curmask & FT_SPE_EVENT_DYN_MASK)==0) )){//没有dyn(或dyn没有发生)
                flag = ft_spe_event_canmsg_valid(curmask,msg->msgid);
            }
            if( msg && flag)
            {
                if(msg->MsgID == 0)
                {
                    //log_i(LOG_FOTON, "can MsgID 0");
                    continue;
                }
                //log_i(LOG_FOTON, "cantinfo time=%X,%d-%d+%f => %f ",msg->uptime,msg->uptime,ft_spe_file.precantime,lower,(ft_spe_file.lastTime + lower)/1000.0);
                //log_i(LOG_FOTON, "MsgID=%08X  [%02X %02X %02X]",msg->MsgID,msg->Data[5],msg->Data[6],msg->Data[7]);
                uptime = (msg->uptime >> 16)&0xFFFF;    //change back: msg->uptime
                miscUptime = msg->uptime & 0xFFFF;      //change back: msg->miscUptime
                if(!ft_spe_file.precantime)
                {
                    ft_spe_file.precantime = uptime;
                }
                if(uptime >= ft_spe_file.precantime)
                {
                    ft_spe_file.lastTime += (uptime - ft_spe_file.precantime) * 10;
                    ft_spe_file.precantime = uptime;
                    if(miscUptime <= 50000)    //in 1ms(1000000)
                    {
                        lower = miscUptime* 10.0f / 50000;
                    }
                }
                else
                {
                    log_i(LOG_FOTON, "ft spe ms time winding (timeline reset) %d %d",ft_spe_file.precantime,uptime);
                    ft_spe_file.precantime = uptime;
                }
                second = ((ft_spe_file.lastTime + lower) / 1000);
                if(msg->exten)
                {
                    snprintf(line,ASC_LINE_STR_SIZE,"%0.6f %01u %8Xx %s d %u", second, msg->port, msg->msgid, ft_getDir(0), candatalen);
                }
                else
                {
                    snprintf(line,ASC_LINE_STR_SIZE,"%0.6f %01u %8X %s d %u", second, msg->port, msg->msgid, ft_getDir(0), candatalen);
                }
            #if 1 // not use sprintf
                j = strlen(line);
                if(j < 64){
                    unsigned char k = 0;
                    unsigned char high = 0;
                    unsigned char low = 0;
                    for(k = 0; k < candatalen; k++)
                    {
                        high = (msg->Data[k] >> 4) & 0x0F;
                        low = (msg->Data[k]) & 0x0F;
                        line[j+k*3+0] = ' ';
                        line[j+k*3+1] = (high <= 9) ? (high + '0') : (high - 10 +'A');
                        line[j+k*3+2] = (low <= 9) ? (low + '0') : (low - 10 +'A');
                    }
                    line[j+k*3+0] = '\r';
                    line[j+k*3+1] = '\n';
                    j += k * 3 + 2;
                }else{
                    log_e(LOG_FOTON, "ft can data len=%d",j);
                    continue;
                }
            #else
                for(j = 0; j < msg->len; j++)
                {
                    sprintf ( ( char * ) line + strlen ( ( const char * ) line ), " %02X", msg->Data[j] );
                }
                sprintf ( ( char * ) line + strlen ( ( const char * ) line ), " %s", "\r\n" );  // "\n"
            #endif
                j = strlen(line);
                #if defined(FT_SPE_GZ_FORMAT)
                if((ft_spe_file.gzfp==NULL)||(dynwrite(ft_spe_file.gzfp,line,j) != j))
                #else
                if((ft_spe_file.gzfp==NULL)||(dynwrite(line,sizeof(char),j,ft_spe_file.gzfp) != j))
                #endif
                {
                    log_e(LOG_FOTON, "ft gzfp=%#, write fail:%s",ft_spe_file.gzfp,line);
                    break;
                }else{
                    writecount++;
                }
                //msg->MsgID = 0;//20241230
            }
        }
        //log_i(LOG_FOTON, "ft can count=%d,write=%d,j=%d_%d",count,writecount,j,strlen(line));
    }
    ft_close_file(ft_file_type,0);
    return(ret);
}


static char * ft_spe_getAscTimeStr(unsigned int sec)
{
    static char ascStrbuf[64] = {0};
    time_t rawtime = sec;
    struct tm timenow;
    struct timeval tv;
    
    localtime_r(&rawtime, &timenow);
    gettimeofday(&tv, NULL);
    memset(ascStrbuf, 0, sizeof(ascStrbuf));
    snprintf(ascStrbuf, sizeof(ascStrbuf), "%d/%d/%d %d:%d:%d.%03ld", \
        timenow.tm_mday,(timenow.tm_mon + 1),(timenow.tm_year + 1900), \
        timenow.tm_hour,timenow.tm_min,timenow.tm_sec,tv.tv_usec/1000);

    return ascStrbuf;
}

static char * ft_spe_getTimeStrSpaced(unsigned int sec)
{
    static char strbuf[64] = {0};
    time_t rawtime = sec;
    struct tm timenow;
    localtime_r(&rawtime, &timenow);
    memset(strbuf, 0, sizeof(strbuf));
    snprintf(strbuf, sizeof(strbuf), "%02d%02d%02d_%02d%02d%02d", \
        (timenow.tm_year + 1900) % 100, timenow.tm_mon + 1, timenow.tm_mday, \
        timenow.tm_hour,timenow.tm_min,timenow.tm_sec);
    return strbuf;
}

static uint32_t ft_spe_getTimeSec(void)
{
    time_t rawtime;
    time(&rawtime);
    return rawtime;
}

static int ft_get_lnglati(int *longitude, int *latitude)
{
    int  longitudeCur = 0;
    int  latitudeCur  = 0;
    GPS_DATA  gpsdata;
    if (gps_get_fix_status() == 2)
    {
        gps_get_snap(&gpsdata);
        longitudeCur = ft_data_gpsconv(gpsdata.longitude);
        latitudeCur  = ft_data_gpsconv(gpsdata.latitude);
        if(!gpsdata.is_east && longitudeCur > 0)
        {
            longitudeCur = -longitudeCur;
        }
        if(!gpsdata.is_north && latitudeCur > 0)
        {
            latitudeCur = -latitudeCur;
        }
        *longitude = longitudeCur;
        *latitude = latitudeCur;
        return 0;
    }
    return -1;
}
int ft_spe_set_statistics(unsigned int event_id, char* fileName, unsigned int fileSize, RTCTIME time, unsigned int seq)
{
    char buf[512];
    char alarmNum[64];
    char alarmtime[32];
    unsigned int len = 0;
    unsigned char fileCount = 1;
    int lng = 0;
    int lati = 0;
    int stat_in = 0;
    double velSpdtmp = 0.0;
    uint32_t velSpd = 0;
    const char * event_name = NULL;
    char targetfilename[COM_APP_MAX_PATH_LEN];
    memset(targetfilename,0,sizeof(targetfilename));
    strcpy(targetfilename,fileName);
#if !defined(FT_SPE_GZ_FORMAT)
    targetfilename[strlen(targetfilename)-3] = 'z';
    targetfilename[strlen(targetfilename)-2] = 'i';
    targetfilename[strlen(targetfilename)-1] = 'p';
#endif
    log_i(LOG_FOTON,"set_atiststics current cnt=%d max=%d",ft_spe_stat.path_count,FT_EVENT_STATISTICS_COUNT);
    if(event_id < FT_SPE_EVENT_ID_CFG1){
        event_name = (const char *)ft_spe_event_name[event_id];
    }else{
        event_name = ft_dyn_get_event_pname(event_id-FT_SPE_EVENT_ID_CFG1);
    }
    if(ft_spe_stat.path_count < FT_EVENT_STATISTICS_COUNT)
    {
        memset(buf,0,sizeof(buf));
        memset(alarmNum,0,sizeof(alarmNum));
        memset(alarmtime,0,sizeof(alarmtime));
        ft_get_lnglati(&lng,&lati);
    #if FT_SPE_CARTYPE_IS_P001
        velSpdtmp = ft_spe_get_event_cond_signal_double_value(FT_EC_BR1_N_VehicleSpeed);
    #elif FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5
        if(ft_dbctype == DBC_TYPE_6){
            velSpdtmp = ft_spe_get_event_cond_signal_double_value(map_520_MSSPD);
        }else if((ft_dbctype == DBC_TYPE_0)||(ft_dbctype == DBC_TYPE_3)){
            velSpdtmp = ft_spe_get_event_cond_signal_double_value(map(FT_AEINF_WB_SPEED));
        }
    #endif
        velSpdtmp *= 256.0; //unit: 1/256
        velSpd = (uint32_t)velSpdtmp;
        log_i(LOG_FOTON,"spe record lng=%d,lati=%d,velSpd=%d",lng,lati,velSpd);
        snprintf(alarmNum,sizeof(alarmNum),"%s_%d%02d%02d_%u",event_name,time.year,time.mon,time.mday,seq);
        log_i(LOG_FOTON,"set_atiststics 1");
        snprintf(alarmtime,sizeof(alarmtime),"%d-%02d-%02d %02d:%02d:%02d",time.year,time.mon,time.mday,time.hour,time.min,time.sec);
        log_i(LOG_FOTON,"set_atiststics 2");
        //snprintf(buf,sizeof(buf), "{\"alarmId \":\"%s\",\"alarmNum \":\"%s\",\"alarmTime \":\"%s\",\"lng\":%d,\"lati\":%d,\"velSpd\":%d,\"fileCount\":%u,\"items\":[{\"fileName\":\"%s\",\"fileSize\":%u}]}",
        snprintf(buf,sizeof(buf), "[{ \"type\":\"S_ALARM\", \"trigTime\":\"%s\", \"alarmId\":\"%s\",\"alarmNum\":\"%s\",\"alarmTime\":\"%s\",\"lng\":%d,\"lati\":%d,\"velSpd\":%u,\"fileCount\":%u,\"items\":[{\"fileName\":\"%s\",\"fileSize\":%u}]}]",
                alarmtime,event_name,alarmNum,alarmtime,lng,lati,velSpd,fileCount,targetfilename,fileSize);
        len = strlen(buf);
        log_i(LOG_FOTON,"set_atiststics 3=%d data=%s",len,buf);
        if(len < FT_EVENT_STATISTICS_SIZE){
            stat_in = ft_spe_stat.stat_in;
            memset(ft_spe_stat.statbuf[stat_in],0,FT_EVENT_STATISTICS_SIZE);
            memcpy(ft_spe_stat.statbuf[stat_in],buf,len);
            stat_in = (stat_in + 1) % FT_EVENT_STATISTICS_COUNT;
            pthread_mutex_lock(&ft_spe_statis_lock);
            ft_spe_stat.stat_in = stat_in;
            ft_spe_stat.path_count++;
            pthread_mutex_unlock(&ft_spe_statis_lock);
            log_i(LOG_FOTON,"set_atiststics add record cnt=%d,in=%d,len=%d,data:%s",ft_spe_stat.path_count,stat_in,len,buf);
        }else{
            log_i(LOG_FOTON,"set_atiststics buf over len:%d max:%d",len,FT_EVENT_STATISTICS_SIZE);
        }
    }
    return 0;
}


/*
 * create file by event
 * @event_id: event id 
 */
static int ft_spe_new_file(unsigned int event_id)
{
    RTCTIME time;
    char line[COM_APP_MAX_PATH_LEN];
    char iccid[21];
    const char * event_name = NULL;
    unsigned int date = 0;
    unsigned int startTimeSecond = 0;
    unsigned int fileseq = ft_spe_file.fileseq + 1;
    uint64_t limit_size = 0;
    log_o(LOG_FOTON, "ft spe new file enter id=%d seq=%d num=%d data=0x%X",event_id,fileseq,ft_spe_file.filenumber,ft_spe_date_file_seq);
    if(event_id >= FT_SPE_EVENT_ID_MAX)
    {
        log_e(LOG_FOTON,"event_id error=%d",event_id);
        return -1;
    }
    if(event_id < FT_SPE_EVENT_ID_CFG1){
        event_name = (const char *)ft_spe_event_name[event_id];
    }else{
        event_name = ft_dyn_get_event_pname(event_id-FT_SPE_EVENT_ID_CFG1);
    }
    pthread_mutex_lock(&ft_zip_limitsize_lock);
    limit_size = ft_spe_file.limitsize;
    pthread_mutex_unlock(&ft_zip_limitsize_lock);
    if(limit_size > FT_SPE_EVENT_DATA_MAX_SIZE)
    {
        log_e(LOG_FOTON,"spe event_id %d error limit over=%lld",event_id,limit_size);
        return -2;
    }
    memset(ft_spe_file.gzname,0,sizeof(ft_spe_file.gzname));
    memset(ft_spe_file.fpath,0,sizeof(ft_spe_file.fpath));
    tm_get_abstime(&time);
    date = (time.mon<<8)|time.mday;
    if((((ft_spe_date_file_seq>>16)&0xFFFF)!= date)||(fileseq>65535))
    {
        log_o(LOG_FOTON, "ft spe data change 0x%x-0x%X,seq=%d",ft_spe_date_file_seq,date,fileseq);
        fileseq = 0; 
    }
    //<报警标识>_<年月日>_<报警序号>_<文件编号>.<后缀名>
    sprintf(ft_spe_file.gzname, dynfileformat,\
        event_name,time.year,time.mon,time.mday,fileseq,ft_spe_file.filenumber);
    sprintf(ft_spe_file.fpath, FEV_DATAFILE_PATH"%s",ft_spe_file.gzname);
    if(access(FEV_FILE_PATH, F_OK) != 0)
    {
        mkdir(FEV_FILE_PATH, 0777);
        log_i(LOG_FOTON, "spe new path:%s",FEV_FILE_PATH);
    }
    if(access(FEV_DATAFILE_PATH, F_OK) != 0) 
    {
        mkdir(FEV_DATAFILE_PATH, 0777);
        log_i(LOG_FOTON, "spe new path asc:%s",FEV_DATAFILE_PATH);
    }
    if(ft_open_file(ft_spe_file.fpath, "wb") == -1)
    {
        log_e(LOG_FOTON, "spe event asc open %s fail (%s)", ft_spe_file.fpath, strerror(errno));
        return -2;
    }
    ft_spe_file.filenumber++;       //after open ok
    ft_spe_file.fileseq = (fileseq + 1) > 65535 ? 0 : (fileseq + 1); 
    ft_spe_date_file_seq = ((date<<16) & 0xFFFF0000)|(ft_spe_file.fileseq&0xFFFF);  
    cfg_set_para(CFG_ITEM_SPE_FILE_NUMBER,&ft_spe_file.filenumber,sizeof(ft_spe_file.filenumber));
    cfg_set_para(CFG_ITEM_SPE_FILE_SEQ,&ft_spe_date_file_seq,sizeof(ft_spe_date_file_seq));   
    ft_spe_set_statistics(event_id,ft_spe_file.gzname,0xff,time,fileseq);
    ft_spe_file.lastTime = 0.0;
    ft_spe_file.precantime = 0;
    startTimeSecond = ft_spe_getTimeSec();
    at_get_iccid(iccid);
    snprintf(line, sizeof(line) - 1, "date %s\nbase hex timestamps absolute\nno internal events logged\n//intest tbox time:%s, tick:%0*llums\n//iccid:%s\n", \
        ft_spe_getAscTimeStr(startTimeSecond),ft_spe_getTimeStrSpaced(startTimeSecond), 10, ft_spe_cur_tickms, iccid);
#if defined(FT_SPE_GZ_FORMAT)
    if(dynwrite(ft_spe_file.gzfp, (char *)line, strlen(line)) != strlen(line))
#else
    if(dynwrite((char *)line,sizeof(char),strlen(line),ft_spe_file.gzfp) != strlen(line))
#endif
    {
        log_e(LOG_FOTON, "spe event write head %s fail", line);
        ft_close_file(ft_file_type,0);
        return -3;
    }
    else
    {
        log_i(LOG_FOTON,"spe event new asc file=%s",ft_spe_file.fpath);
    }
    ft_close_file(ft_file_type,0);
    return 0;
}

static size_t ft_spe_http_statis_cb ( void *data, size_t size, size_t nmemb, void *userp )
{
  size_t this_size = size * nmemb;
  FT_SPE_STATIS_RESPONSE *mem = ( FT_SPE_STATIS_RESPONSE * ) userp;
  if(mem == NULL)  {
    return -1;
  }
  if( mem && ( ( mem->len + this_size ) <= FT_SPE_MAX_STATIS_RES_SIZE ) ){
    memcpy ( & ( mem->resp[mem->len] ), data, this_size );
    mem->len += this_size;
  }
  log_i(LOG_FOTON, "ft spe up statis resp size=%d,nmemb=%d,len=%d,this=%d",size,nmemb,mem->len,this_size);
  return this_size;
}

char * ft_getLocalTimeStr(void)
{
    static char ltBuf[32] = {0};
    time_t rawtime;
    struct tm timeinfo ;

    time (&rawtime);
    //timeinfo = localtime (&rawtime);
    localtime_r(&rawtime,&timeinfo);
    printf (" Current local time and date: %s", asctime(&timeinfo));
    if(timeinfo.tm_year > 30)
    {
        snprintf(ltBuf, sizeof(ltBuf), "%02d-%02d-%02d %02d:%02d:%02d", \
        (timeinfo.tm_year + 1900) % 100, timeinfo.tm_mon + 1, timeinfo.tm_mday, \
         timeinfo.tm_hour,         timeinfo.tm_min,     timeinfo.tm_sec);

        return ltBuf;
    }
    else
    {
        return "00-00-00 00:00:00";
    }
}

/*
 * http send Statistics
 * @pstatisBuf:send data
 */
static int ft_spe_http_postSpeStatis(char* pstatisBuf)
{
    CURLcode res = 0;
    CURL *curl = curl_easy_init();
    struct curl_slist *list = NULL;
    if(pstatisBuf == NULL)
    {
        log_e(LOG_FOTON, "statis buf error");
        return(0);
    }
    if(curl) {
        unsigned char verServer[256 + 1];
        unsigned int  length = 256;
        char iccid[21]= {0};
        char curTime[64]= {0};
        char tmp[64]= {0};
        memset(verServer, 0, sizeof(verServer));
        cfg_get_para(CFG_ITEM_ZD_HTTP_EVT_SERVER, verServer, &length);
        at_get_iccid(iccid);    //snprintf(iccid, 20 + 1, "%s", ft_geticcid());
        
        memset(tmp, 0, sizeof(tmp));
        sprintf(tmp, "?vin=%s", (char *)ft_getvin());
        strcat((char *)verServer, tmp);
        
        memset(tmp, 0, sizeof(tmp));
        sprintf(tmp, "&iccid=%s&version=1.1", iccid);
        strcat((char *)verServer, tmp);
        
        log_i(LOG_FOTON, " spe event statis post start (%s) len=%d data=%s",verServer,strlen(pstatisBuf),pstatisBuf);

        memset(&ft_statisrespchunk, 0, sizeof(ft_statisrespchunk));
        
        list = curl_slist_append(list, "Content-Type: application/json");
        list = curl_slist_append(list, "Accept:");

        /* vehicle identity */
        sprintf(curTime, "DateTime:%s", ft_getLocalTimeStr());

        list = curl_slist_append(list, "ProtocolVersion:1.0.0.0");
        list = curl_slist_append(list, curTime);

        curl_easy_setopt(curl, CURLOPT_URL, verServer);
        
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);

        curl_easy_setopt(curl, CURLOPT_USERAGENT, "intest4g/0.1");

        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8); 

        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 8); 
        
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1);    //20251126

        /* size of the POST data */
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, strlen(pstatisBuf));

        /* pass in a pointer to the data - libcurl will not copy */
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, pstatisBuf);

        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, ft_spe_http_statis_cb);
        
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&ft_statisrespchunk);

        res = curl_easy_perform(curl);
        /* Check for errors */ 
        if(res != CURLE_OK)
        {
            log_e(LOG_FOTON, "curl_easy_perform() failed: %s", curl_easy_strerror(res));
            curl_easy_cleanup(curl);
            if(list)    //20250120
            {
            curl_slist_free_all(list);
            }
            return -1;
        }
        else
        {
            log_i(LOG_FOTON, " spe event post end resp len:%d\n",ft_statisrespchunk.len);
        }

        /* always cleanup */ 
        curl_easy_cleanup(curl);

        /* free slist */ 
        if(list)    //20250120
        {
        curl_slist_free_all(list);
        }
    }
    log_i(LOG_FOTON, "spe http post Spe Statis res = %d",res);
    return res;
}

/*
 * http send Statistics
 * @pstatisBuf:send data
 */
static int ft_spe_parse_StatisResp(void)
{
    int resCode = -1;
    int i = 0;
    cJSON * json;
    if(ft_statisrespchunk.len)
    {
        log_i(LOG_FOTON, "statis resp size %d (%s)", ft_statisrespchunk.len, ft_statisrespchunk.resp);
        json = cJSON_Parse(ft_statisrespchunk.resp);
        if(json)
        {
            log_i(LOG_FOTON, "statis array size(%d) %s", cJSON_GetArraySize(json), cJSON_Print(json));
            for(i = 0; i < cJSON_GetArraySize(json); i++)
            {
                cJSON * tmpJson;
                tmpJson = cJSON_GetArrayItem(json, i);
                if((strncmp(tmpJson->string, "result", 6) == 0) && ((tmpJson->type == cJSON_String) || (tmpJson->type == cJSON_Number)))
                {
                    if(tmpJson->type == cJSON_String)
                    {
                        log_i(LOG_FOTON, "statis result(str): %s", tmpJson->valuestring);
                        if(sscanf(tmpJson->valuestring, "%d", &resCode) != 1){
                            log_i(LOG_FOTON, "statis result conversion failed");
                            break;
                        }
                    }
                    if(tmpJson->type == cJSON_Number)
                    {
                        log_i(LOG_FOTON, "statis result(int): %d", tmpJson->valueint);
                        resCode = tmpJson->valueint;
                    }
                    log_i(LOG_FOTON, "statis invalid resCode %d", resCode);
                }
            }
            cJSON_Delete(json);
        }
    }
    else
    {
        log_i(LOG_FOTON, "statis resp chunk len:%d",ft_statisrespchunk.len);
    }
    return(resCode);
}

/*
 * update zip file (mv tmp to data)
 * @filename: the name of zip file
 * mv zip from tmp to data 
 */
static int ft_specific_event_zipfile(const char * filename, int step)
{
    int ret = 0;
    struct stat st;
    char cmd[COM_APP_MAX_PATH_LEN];
    char path[COM_APP_MAX_PATH_LEN];
    char targetfilename[COM_APP_MAX_PATH_LEN];
    const char *filemvformat = NULL;
    if((filename == NULL)||(filename[0]==0)||(strlen(filename)<3))
    {
        log_e(LOG_FOTON, "event zip file  name error");
        return(-1);
    }
    if(access(FEV_FILE_PATH, F_OK) != 0)
    {
        mkdir(FEV_FILE_PATH, 0777);
        log_i(LOG_FOTON, "spe new path=%s",FEV_FILE_PATH);
    }
    if(access(FEV_GZFILE_PATH, F_OK) != 0) 
    {
        mkdir(FEV_GZFILE_PATH, 0777);
        log_i(LOG_FOTON, "spe new path zip=%s",FEV_GZFILE_PATH);
    }
    memset(cmd,0,sizeof(cmd));
    memset(path,0,sizeof(path));
    if(strstr(filename,ft_spe_event_name[FT_SPE_EVENT_ID_HBB])){
        filemvformat = "mv     %s\"%s\" %s\"%s\"";  //cannot change
    }else{
        filemvformat = "mv     %s%s %s%s";          //cannot change
    }
    memset(targetfilename,0,sizeof(targetfilename));
    strcpy(targetfilename,filename);
#if defined(FT_SPE_GZ_FORMAT)
    if(step >= 0)
    {
        sprintf(cmd, filemvformat, FEV_DATAFILE_PATH, filename, FEV_GZFILE_PATH,filename);
#else
    targetfilename[strlen(targetfilename)-3] = 'z';
    targetfilename[strlen(targetfilename)-2] = 'i';
    targetfilename[strlen(targetfilename)-1] = 'p';
    if(step == 0)
    {
        sprintf(cmd, filemvformat, FEV_DATAFILE_PATH, targetfilename, FEV_DATAFILE_PATH,filename);
        cmd[0] = 'z';   //zip -j x.asc x.zip    //cannot change
        cmd[1] = 'i';
        cmd[2] = 'p';
        cmd[4] = '-';
        cmd[5] = 'j';
        log_o(LOG_FOTON, "spe zip cmd: %s", cmd);
        system(cmd);
        sprintf(path, "%s\"%s\"", FEV_GZFILE_PATH,filename);
        sprintf(cmd, filemvformat, FEV_DATAFILE_PATH, filename, path);
        return(1);
    }else{
        sprintf(path, FEV_DATAFILE_PATH"%s", filename);
        unlink(path);
        sprintf(cmd, filemvformat, FEV_DATAFILE_PATH, targetfilename, FEV_GZFILE_PATH,targetfilename);
#endif
        log_i(LOG_FOTON, "spe zipfile cmd: %s", cmd);
        system(cmd);
        memset(path,0,sizeof(path));
        sprintf(path,"%s%s",FEV_GZFILE_PATH,targetfilename);
        if(stat(path, &st) < 0)
        {
            log_e(LOG_FOTON, "zip file not exist:%s (%s)",path,strerror(errno));
            return(-2);
        }
        else
        {
            pthread_mutex_lock(&ft_zip_limitsize_lock);
            ft_spe_file.limitsize += st.st_size;
            pthread_mutex_unlock(&ft_zip_limitsize_lock);
        }
    }
    return (ret);
}


static int ft_specific_check_buf_winding(unsigned int msgin)
{
    if(ft_spe_tickcheckover < FT_SPE_EVENT_DATA_SECOND)
    {
        ++ft_spe_tickcheckover;
        if(ft_spe_countcheckover <= msgin)
        {
            ft_spe_countcheckover = msgin;
        }
        else
        {
            ft_spe_tickcheckover = 0xFE;   // over
        }
        if(ft_spe_tickcheckover >= FT_SPE_EVENT_DATA_SECOND)
        {
            if(ft_spe_tickcheckover != 0XFE)
            {
                ft_spe_tickcheckover = 0XFF;
            }
            log_o(LOG_FOTON, "ft_spe_tickcheckover=%X",ft_spe_tickcheckover);
        }
        log_i(LOG_FOTON, "ft spe over check tick=%X, count=%d",ft_spe_tickcheckover,ft_spe_countcheckover);
    }
    return(0);
}

static void * ft_spe_event_data_main(void)
{
    static uint64_t second_tickms = 0;    //1000ms
    static unsigned char other_happen_seq = FT_SPE_EVENT_ID_MAX;
    static unsigned int msginback = 0;//dyn
    static unsigned char second30_flag = 0;
    unsigned char first_happen_seq = FT_SPE_EVENT_ID_MAX; 
    unsigned char second_flag = 0;
    unsigned char regular_happen = 0;
	uint64_t  cur_tickms = 0;
    uint64_t mask = 0;
    uint32_t after_second = FT_SPE_EVENT_DATA_SECOND;
    uint32_t regular_delay25s = 0;
    int i = 0;
    int ret = 0;
    int out_index = 0;
    unsigned int msgin = 0;
    CAN_sMSG * eventmsg = NULL;
    CAN_sMSG * msg = NULL;
    while (1)
    {
        second_flag = 0;
        cur_tickms = tm_get_time();
        if(cur_tickms - second_tickms > 1000ULL)
        {
            second_tickms = cur_tickms;
            second_flag = 1;
            if(++second30_flag > 30){
                second30_flag = 0;
                /*if(ft_30s_valid == 0){
                    ft_30s_valid = 1;
                }*/
            }
        }else if(second_tickms > cur_tickms){
            second_tickms = cur_tickms;
        }

        //add_offset

        //if(ft_30s_valid)
        {
            if(second_flag)
            {
                ft_spe_data.tstate++;
                if(regular_delay25s){
                    regular_delay25s--;
                    log_i(LOG_FOTON, "regular_delay25s=%d",regular_delay25s);
                }
            }

            out_index = ft_30s_out;
            pthread_mutex_lock(&ft_30s_mask_lock);
            mask = ft_30s_offset_mask[out_index];
            pthread_mutex_unlock(&ft_30s_mask_lock);
            #ifdef FUNC_DEBUG_SPE
            if(second_flag){
                log_i(LOG_FOTON, "crmask=%llX %llX %d",mask,ft_spe_file.maskdeal,ft_spe_file.data_second);
            }
            #endif
            if(mask||ft_spe_file.maskdeal||ft_spe_file.data_second)  
            {
                for(i = 0; i < FT_SPE_EVENT_ID_MAX; i++)
                {
                    if(mask & ft_spe_event_id_map[i])                           //实时事件扫描有事件
                    {
                        if((ft_spe_file.maskdeal & ft_spe_event_id_map[i]) == 0)//且没有处理此事件
                        {   //start to end msg write
                            if((ft_spe_file.maskdeal==0)&&(i==FT_SPE_EVENT_ID_REGULARDRIVING)&&(regular_delay25s==0)&&(regular_happen==0)){//为常规事件
                                regular_happen = 1;
                                regular_delay25s = FT_SPE_REGULAR_DELAY_WRITE_TIMES;
                                log_i(LOG_FOTON, "regular happen");
                            }
                            if(ft_spe_file.maskdeal)  //之前有掩码说明在发生中
                            {
                                other_happen_seq = i;
                                log_i(LOG_FOTON, "ft spe happened id=%d mask=(%llX-%llx)",i,mask,ft_spe_file.maskdeal);
                            }
                            else if((i==FT_SPE_EVENT_ID_REGULARDRIVING)&&(regular_delay25s))
                            {
                                continue;           //若常规事件延时25秒(30-5)写入
                            }
                            else                    //之前没有掩码说明第一次发生
                            {   
                                regular_happen = 0;
                                first_happen_seq = i;
                                log_i(LOG_FOTON, "ft spe happening id=%d mask=(%llX-%llx) st=%d",i,mask,ft_spe_file.maskdeal,ft_spe_data.ustate);
                                if(ft_spe_data.ustate < FT_SPE_EVENT_DATASTATE_HAPPEN)
                                {
                                    ft_specific_data_set_state(FT_SPE_EVENT_DATASTATE_HAPPEN);
                                    ret = ft_spe_new_file(first_happen_seq);
                                }
                                else
                                {
                                    continue;
                                }
                            }
                            log_i(LOG_FOTON, "ft spe deal id=%d,sec=%d mask=%llX(%llX)",first_happen_seq,ft_spe_file.data_second,mask,ft_spe_file.maskdeal);
                            ft_spe_file.data_second = ft_specific_last_time(i,ft_spe_file.maskdeal,FT_SPE_TIME_CHANGE_BEFORE_HAPPEN); //renew 
                            after_second = ft_spe_file.data_second < FT_SPE_EVENT_DATA_SECOND ?  FT_SPE_REGULAR_AFTER_HAPPEN_TIMES : FT_SPE_EVENT_DATA_SECOND;
                            ft_spe_file.maskdeal |= ft_spe_event_id_map[i];
                            log_i(LOG_FOTON, "ft spe second=%d_%d,deal=%llX sstep1",ft_spe_file.data_second,after_second,ft_spe_file.maskdeal);
                        }
                    }
                    else if(ft_spe_file.maskdeal & ft_spe_event_id_map[i])
                    {   //clear bit
                        ft_spe_file.maskdeal &= ~ ft_spe_event_id_map[i];
                        log_i(LOG_FOTON, "ft spe umaskdeal=%llX",ft_spe_file.maskdeal);
                    }
                }
            }

            if(second_flag) //check 10min time over
            {
                log_i(LOG_FOTON, "spe=%llX i=%d o=%d m=%llX %llX %llX s=%d",ft_30s_offset_mask[ft_30s_in],msgin,ft_30s_out,mask,ft_spe_sum_mask,ft_spe_file.maskdeal,ft_spe_file.data_second);
                if(ft_spe_file.data_second)
                {
                    ft_spe_file.data_second--;
                    if(ft_spe_file.data_second == 0)
                    {
                        if((ft_spe_data.ustate < FT_SPE_EVENT_DATASTATE_TIMEFINISH)
                            &&(ft_spe_data.ustate > FT_SPE_EVENT_DATASTATE_HAPPEN)){
                            ft_specific_data_set_state(FT_SPE_EVENT_DATASTATE_TIMEFINISH);
                            ft_spe_file.data_second = after_second;
                            log_i(LOG_FOTON, "ft spe load after second=%d",after_second);
                        }
                    }
                    else
                    {
                        if(++ft_spe_file.data_maxsecond >= FT_SPE_EVENT_DATA_MAX_SECOND)
                        {
                            ft_specific_data_set_state(FT_SPE_EVENT_DATASTATE_TIMEOVER);
                            ft_spe_file.data_maxsecond = 0;
                        }
                    }
                }
                else
                {
                    ft_spe_file.data_maxsecond = 0;
                }
            }

            if((second_flag) && (ft_spe_data.ustate >= FT_SPE_EVENT_DATASTATE_HAPPEN) \
                            &&(ft_spe_data.ustate <= FT_SPE_EVENT_DATASTATE_TIMEFINISH))
            {   //head30s per second save 
                ft_specific_event_get_data(ft_spe_data.ustate,cur_tickms,mask);
                log_i(LOG_FOTON, "ft spe get data tick=%lld sstep3",cur_tickms);
            }

            switch(ft_spe_data.ustate)
            {
                case FT_SPE_EVENT_DATASTATE_NONE:
                    break;

                case FT_SPE_EVENT_DATASTATE_HAPPEN:
                    log_i(LOG_FOTON, "spe event new file ret=%d,mask=0x%X,id=%d",ret,mask);
                    if(ret)
                    {
                        log_e(LOG_FOTON, "spe event other file error=%d",ret);
                        ft_specific_data_set_state(FT_SPE_EVENT_DATASTATE_FAIL);
                        break;
                    }
                    ft_specific_data_set_state(FT_SPE_EVENT_DATASTATE_GETMSG);
                    break;

                case FT_SPE_EVENT_DATASTATE_GETMSG:
                    break;

                case FT_SPE_EVENT_DATASTATE_TIMEOVER:
                    memcpy(ft_spe_file.gzOkName,ft_spe_file.gzname,sizeof(ft_spe_file.gzname));
                    ft_spe_file.fpath[0] = 0;   //release path buffer
                    log_i(LOG_FOTON, "timeover id=%d,%d",other_happen_seq,first_happen_seq);
                    other_happen_seq = other_happen_seq < FT_SPE_EVENT_ID_MAX ? other_happen_seq : first_happen_seq; 
                    ret = ft_spe_new_file(other_happen_seq);
                    ft_specific_data_set_state(FT_SPE_EVENT_DATASTATE_GETMSG);
                    break;

                case FT_SPE_EVENT_DATASTATE_TIMEFINISH:
                    if(ft_spe_data.tstate > after_second)  //后面30秒也是每秒写1次
                    {
                        ft_specific_data_set_state(FT_SPE_EVENT_DATASTATE_OVER);
                    }
                    break;
                case FT_SPE_EVENT_DATASTATE_OVER:
                    if(ft_spe_data.tstate > 2) 
                    {
                        memcpy(ft_spe_file.gzOkName,ft_spe_file.gzname,sizeof(ft_spe_file.gzname));
                        ft_specific_data_set_state(FT_SPE_EVENT_DATASTATE_NONE);
                    }
                    break;
                case FT_SPE_EVENT_DATASTATE_FAIL:
                    ft_specific_data_set_state(FT_SPE_EVENT_DATASTATE_NONE);
                    break;
            }
            
            if(second_flag&&(ft_spe_file.gzOkName[0])&&(ft_spe_data.tstate > 1)) //1S
            {
                int res = ft_specific_event_zipfile(ft_spe_file.gzOkName,ft_spe_zip_step);
                if(res == 0)
                {
                    ft_spe_file.filetotal++;
                    //pthread_mutex_lock(&ft_zip_count_lock);  
                    //ft_spe_zip_count = ft_spe_file.filetotal;
                    //pthread_mutex_unlock(&ft_zip_count_lock);
                    log_i(LOG_FOTON, "spe zip file ok"); 
                }else if(res == 1){
                    ft_spe_zip_step = 1;
                }
                if(res != 1){
                    ft_spe_file.gzOkName[0] = 0;
                    ft_spe_zip_step = 0;
                }
            }
        }
        
        if((second_flag)&&(ft_spe_canact))
        {
            pthread_mutex_lock(&ft_canmsg_lock);
            msgin = ft_cfg_canmsg.msgin;
            pthread_mutex_unlock(&ft_canmsg_lock);
            pthread_mutex_lock(&ft_30s_mask_lock);
            ft_30s_offset_mask[ft_30s_in] &= ft_spe_sum_mask;  //estp 2:事件采集时间到后开始每秒清标志
            pthread_mutex_unlock(&ft_30s_mask_lock);
            ft_30s_offset[ft_30s_in] = msgin;
            ft_30s_in = (ft_30s_in + 1) % FT_SPE_EVENT_30S_BUF;
            //if(ft_30s_valid)
            {
                ft_30s_out = (ft_30s_in + 1) % FT_SPE_EVENT_30S_BUF;
            }
            #ifdef FUNC_DEBUG_SPE
            log_i(LOG_FOTON, "curft_spe_sum_mask=%llX,in=%d out=%d",ft_spe_sum_mask,ft_30s_in,ft_30s_out);
            #endif
            ft_specific_check_buf_winding(msgin);
            if(dyn_count() && ft_dyn_event_checking()){//setup30s
                uint32_t timeout = 0;
                eventmsg = &ft_cfg_canmsg.msg[0];
                while(msginback != msgin){  //max100ms
                    msg = &eventmsg[(msginback++)%FT_SPE_MAX_MSG_COUNT];
                    if(msg->msgid){
                        dyn_happen_index = ft_dyn_check_event(msg);
                    }
                    if(++timeout > FT_SPE_MAX_MSG_COUNT){
                        break;
                    }
                }
                msginback = msgin;
            }
        }
        usleep(200000); //0.2S 
    }
    return NULL;
}

/*
 * event data thread init
 */
int ft_spe_event_data_init(void)
{
    int ret = 0;
    pthread_attr_t ta;
    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);
    // create working thread
    ret = pthread_create(&ft_spe_event_data_tid, &ta, (void *)ft_spe_event_data_main, NULL);
    if (ret != 0)
    {
        log_e(LOG_FOTON, "pthread_create spe event data failed, error:%s", strerror(errno));
    }
    return(ret);
}




//http写入后应答的回调函数
//{"result":0,"uri":"/upload/gate/*.zip"}
static size_t ft_spe_http_upzip_cb( void *data, size_t size, size_t nmemb, void *userp )
{
  size_t this_size = size * nmemb;
  FT_SPE_UPZIP_RESPONSE *mem = ( FT_SPE_UPZIP_RESPONSE * ) userp;
  if(mem == NULL)  {
    return -1;
  }
  if( mem && ( ( mem->len + this_size ) <= FT_SPE_MAX_UPZIP_RES_SIZE ) )  {
    memcpy ( & ( mem->resp[mem->len] ), data, this_size );
    mem->len += this_size;
  }
  log_i(LOG_FOTON, "ft spe up zip resp size=%d,nmemb=%d,len=%d,this=%d",size,nmemb,mem->len,this_size);
  return this_size;
}


static int ft_spe_http_tmpfile_save( char * buf, unsigned int len )
{
  int fd;
  char * tmppath = FEV_DATAFILE_PATH"upload.data";

  if ( ( fd = open ( tmppath, O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR ) ) < 0 )
  {
    log_e(LOG_FOTON, " truncate %s fail (%s)", tmppath, strerror ( errno ) );
    return -1;
  }

  if ( write ( fd, buf, len ) != len )
  {
    log_e(LOG_FOTON, " write to %s fail (%s)", tmppath, strerror ( errno ) );
    return -1;
  }

  close ( fd );
  return 0;
}

static int ft_spe_is_file_exist(const char *file_path)
{
    if(file_path == NULL)
        return -1;
    if(access(file_path, F_OK) == 0)
        return 0;
    return -1;
}

#define DATA_BLOCK_SIZE     (32*1024) 
/*
 * 通过http方式上传zip文件
 * @httpurl: http url
 * @filename: file name 
 * @filesize: file size
 * @ziprespchunk: result chuck
 * @return: 0：上传成功  -1：上传失败  正数:已经上传分包数
 */
static int ft_spe_http_upload ( const char * httpurl, const char * filename, unsigned int filesize, void *ziprespchunk )
{
    char * kbuf = NULL;
    unsigned int packsum = 0;
    unsigned int curIdx = 0;
    unsigned long cursize = 0,clc_size;
    FILE * readfile = NULL;
    char filepath[COM_APP_MAX_PATH_LEN];
    CURL *curl;
    CURLcode res;
    struct curl_slist *list = NULL;
    struct curl_httppost* formpost = 0;
    struct curl_httppost* lastptr  = 0;
    char vin[18];
    char iccid[21];
    char httpsvr[512 + 1];
    int ret = 0;
    char targetfilename[COM_APP_MAX_PATH_LEN];
    if((httpurl == NULL)||(filename == NULL)||(filesize == 0))
    {
        log_e(LOG_FOTON," spe up param error filesize:%d",filesize);
        return -1;
    }
    #if FT_SPE_CARTYPE_IS_P001
    if(!fda_net_status())
    {
        log_i(LOG_FOTON,"spe net_status abnomal");
        return -1; 
    }
    #endif
    memset(targetfilename,0,sizeof(targetfilename));
    strcpy(targetfilename,filename);
#if !defined(FT_SPE_GZ_FORMAT)
    targetfilename[strlen(targetfilename)-3] = 'z';
    targetfilename[strlen(targetfilename)-2] = 'i';
    targetfilename[strlen(targetfilename)-1] = 'p';
#endif
    memset ( vin, 0x00, sizeof ( vin ) );
    memset ( iccid, 0x00, sizeof ( iccid ) );
    sprintf(vin, "%s", (char *)ft_getvin());
    at_get_iccid(iccid);
    log_i(LOG_FOTON,"ft spe get vin:%s iccid:%s[%X-%X]", vin, iccid,iccid[0],iccid[1]);
    if((iccid[0] == 0)||(iccid[1] == 0))
    {
        log_o(LOG_FOTON,"iccid not ready");
        return -1;
    }

    log_i(LOG_FOTON,"ft spe up filesize:%d name:%s(%s)",filesize,filename,targetfilename);
    memset ( filepath, 0x00, sizeof ( filepath ) );
    snprintf ( ( char * ) filepath, sizeof ( filepath ), "%s%s", FEV_GZFILE_PATH, targetfilename );
    if(access(filepath, F_OK) != 0)
    {
        log_i(LOG_FOTON,"file don't exist:%s",filepath);
        return(0);
    }
    //总文件大小
    if(http_wakup_upload.pathlen != 0)
    {
        if((memcmp(filepath, http_wakup_upload.filepath, http_wakup_upload.pathlen)) != 0)
        {
            log_e(LOG_FOTON,"filepath:%s, is different save filepath:%s, remove records");
            memset(&http_wakup_upload, 0, sizeof(FT_SPE_HTTPUP_INFO)); 
        }
    }

    log_i(LOG_FOTON,"ft spe open:%s",filepath);
    /* get the file size of the local file */
    readfile = fopen ( filepath, "rb" );
    if ( readfile == NULL )
    {
        log_e(LOG_FOTON, "open file %s faild", filepath );
        return -1;
    }
    log_i(LOG_FOTON,"ft spe open ok:%d",readfile);
    //需要拆分的包数
    packsum = ( filesize % DATA_BLOCK_SIZE ) ? ( filesize / DATA_BLOCK_SIZE  + 1 ) : ( filesize / DATA_BLOCK_SIZE );

    log_i(LOG_FOTON, "spe upfile %s filesize:%u,need post %u packs(%dk/pack)", filepath, filesize, packsum, DATA_BLOCK_SIZE/1024);

    fseek(readfile, http_wakup_upload.curIdx * DATA_BLOCK_SIZE, SEEK_SET);
    //分包上传
    //for ( curIdx = http_wakup_upload.curIdx; curIdx < packsum; curIdx++ )
    if((curIdx = http_wakup_upload.curIdx) < packsum)   //每次只发一包
    {
        if(kbuf == NULL){
            kbuf = (char*)malloc(DATA_BLOCK_SIZE);
            if (kbuf==NULL)
            {
                log_e(LOG_FOTON, "Error alloc memory size:%d",DATA_BLOCK_SIZE+1);
                return(-2);
            }
        }
        memset ( httpsvr, 0, sizeof ( httpsvr ) );
        memset ( ziprespchunk, 0x00, sizeof ( FT_SPE_UPZIP_RESPONSE ) );
        memset ( kbuf, 0x00, DATA_BLOCK_SIZE );
        if(ft_spe_is_file_exist(filepath))
        {
            log_e(LOG_FOTON, "spe file_path:%s don't exist", filepath);
            fclose(readfile);
            free(kbuf);
            return 0;
        }

        http_wakup_upload.pathlen = sizeof ( filepath );
        memcpy(http_wakup_upload.filepath, filepath, http_wakup_upload.pathlen);
        http_wakup_upload.curIdx = curIdx;

        //计算本包上传大小
        clc_size = ( ( ( curIdx + 1 ) < packsum ) ? DATA_BLOCK_SIZE : ( filesize % DATA_BLOCK_SIZE ) );

        log_i(LOG_FOTON, "spe pack:%d / %d size:%d", curIdx + 1, packsum, clc_size );

        cursize =  fread ( kbuf, 1, clc_size, readfile );

        if(clc_size != cursize)
        {
            log_e(LOG_FOTON, "spe error : pack:%d / %d clc_size:%lu,cursize:%lu,fd %p", curIdx + 1, packsum, clc_size ,cursize,readfile);
            fclose(readfile);
            free(kbuf);
            return -1;
        }

        log_i(LOG_FOTON, "spe pack:%d / %d clc_size:%lu,cursize:%lu,fd %p", curIdx + 1, packsum, clc_size ,cursize,readfile);
        //保存到文件
        if ( ft_spe_http_tmpfile_save ( kbuf, cursize ) )
        {
            log_e(LOG_FOTON, "spe save upload data faild" );
            fclose(readfile);
            free(kbuf);
            return -1;
        }
        free(kbuf);
        curl = curl_easy_init();
        if ( curl )
        {
        #if defined(FT_SPE_GZ_FORMAT)
            char compress[8] = {"="};   //{"=GZ"} 
        #else
            char compress[8] = {"="};   //{"=ZIP"}
        #endif
            char datatime[12] = {"2000-01-01"};
            int i = 0;
            int j = strlen(targetfilename);
            for(i = 0; i < j; i++){
                if((targetfilename[i] == '_')&&(targetfilename[i+1] >= '0')&&(targetfilename[i+1] <= '9')){
                    if(i+8 < j){
                        datatime[0] = targetfilename[i+1];
                        datatime[1] = targetfilename[i+2];
                        datatime[2] = targetfilename[i+3];
                        datatime[3] = targetfilename[i+4];
                        datatime[5] = targetfilename[i+5];
                        datatime[6] = targetfilename[i+6];
                        datatime[8] = targetfilename[i+7];
                        datatime[9] = targetfilename[i+8];
                        datatime[10] = 0;
                        break;
                    }
                }
            }
            //组织上传URL链接 
            snprintf ( httpsvr, 512, \
                            "%s?vin=%s&iccid=%s&fileName=%s&compressType%s&length=%u&totalPackage=%u&packageIndex=%u&version=1.3.1.0&datetime=%s", \
                            httpurl, ( char * ) vin, ( char * ) iccid, targetfilename, compress,filesize, filesize/DATA_BLOCK_SIZE+((filesize%DATA_BLOCK_SIZE)?1:0) , curIdx + 1 ,datatime);
            log_i(LOG_FOTON, "send file %s to :%s\r\n", filepath, httpsvr );

            list = curl_slist_append ( list, "Expect:" );
            curl_easy_setopt ( curl, CURLOPT_HTTPHEADER, list );

            curl_formadd ( &formpost,
                            &lastptr,
                            CURLFORM_COPYNAME, "file",
                            CURLFORM_FILE, FEV_DATAFILE_PATH"upload.data",
                            CURLFORM_CONTENTTYPE, "form-data",
                            CURLFORM_END );

            curl_easy_setopt ( curl, CURLOPT_HTTPPOST, formpost );

            curl_easy_setopt ( curl, CURLOPT_URL, httpsvr );
            curl_easy_setopt ( curl, CURLOPT_READFUNCTION, NULL );
            curl_easy_setopt ( curl, CURLOPT_WRITEFUNCTION, ft_spe_http_upzip_cb );
            curl_easy_setopt ( curl, CURLOPT_WRITEDATA, ( void* ) ziprespchunk );
            curl_easy_setopt ( curl, CURLOPT_NOSIGNAL, 1 );

            //if ( log_get_level(LOG_FOTON ) == LOG_DEBUG )
            {
                curl_easy_setopt ( curl, CURLOPT_VERBOSE, 1L );
            }

            curl_easy_setopt ( curl, CURLOPT_CONNECTTIMEOUT, 10 );//连接阶段超时
            curl_easy_setopt ( curl, CURLOPT_TIMEOUT, 10 );//整个请求的超时

            /* Perform the request, res will get the return code */
            res = curl_easy_perform ( curl );

            log_i(LOG_FOTON, "spe upload file %s  %d / %d", targetfilename, ( curIdx + 1 ), packsum);

            curl_easy_cleanup ( curl );
            curl_formfree(formpost);
            if(list)    //20250120
            {
            curl_slist_free_all(list);
            }

            /* Check for errors */
            if ( res != CURLE_OK )
            {
                log_e(LOG_FOTON,"spe curl_easy_perform() failed: %s", curl_easy_strerror(res));
                fclose(readfile);
                return -1;
            }
            log_i(LOG_FOTON, "spe success upload file cnt %d", curIdx + 1 );
        }
        else
        {
            log_e(LOG_FOTON, "curl_easy_init failed" );
            curl_formfree(formpost);
            if(list)    //20250120
            {
            curl_slist_free_all(list);
            }
            fclose(readfile);
            return -1;
        }
        //usleep(1000);   //延迟1ms
    }
    fclose(readfile);
    if((packsum)&&(curIdx < packsum)){   //每次只发一包
        if(++http_wakup_upload.curIdx >= packsum)
        {
            http_wakup_upload.curIdx = 0;
        }
    }else{
        http_wakup_upload.curIdx = 0;
    }
    ret = http_wakup_upload.curIdx;
    log_i(LOG_FOTON, "curIdx=%d,%d,sum=%d",curIdx,http_wakup_upload.curIdx,packsum);
    return(ret);
}


/*
 * set special event upload state
 * @state: ref FT_SPE_EVENT_UPSTATE_ENUM
 */
static int ft_specific_upload_set_state( unsigned int state)
{
    int ret = 0;
    if(ft_spe_upload.upstate != state)
    {
        log_i(LOG_FOTON, "spe up from %d to %d",ft_spe_upload.upstate,state);
        ft_spe_upload.upstate = state;
        ft_spe_upload.tupstate = 0;
    }
    return(ret);
}


/*
 * upload file 
 * @path_out: the index of file path out
 */
static int ft_upload_file(int path_out)
{
    int ret = -1;
    int res = -1;
    char path_tmp[COM_APP_MAX_PATH_LEN];
    unsigned int length = 0;
    const char * filename = NULL;
    unsigned int filesize = 0;
    if(path_out < FT_ZIP_PATH_COUNT)
    {
        filename = ft_zip.file_name[path_out];
        filesize = ft_zip.file_size[path_out];
    }
    else
    {
        log_e(LOG_FOTON, "ft spe up file index error %d",path_out);
        ft_specific_upload_set_state(FT_SPE_EVENT_UPSTATE_FAIL);
        return -1;
    }
    if(!ft_spe_netctl){
        ft_specific_upload_set_state(FT_SPE_EVENT_UPSTATE_INIT);
    }

    switch(ft_spe_upload.upstate)
    {
        case FT_SPE_EVENT_UPSTATE_INIT:
            ft_specific_upload_set_state(FT_SPE_EVENT_UPSTATE_READY);
            break;
        case FT_SPE_EVENT_UPSTATE_FAIL:
            ft_specific_upload_set_state(FT_SPE_EVENT_UPSTATE_INIT);
            break;
        case FT_SPE_EVENT_UPSTATE_READY:
            ft_specific_upload_set_state(FT_SPE_EVENT_UPSTATE_SEND);
            break;
        case FT_SPE_EVENT_UPSTATE_SEND:
            if((filename == NULL)||((filename)&&(filename[0] == 0)))
            {
                ft_specific_upload_set_state(FT_SPE_EVENT_UPSTATE_FINISH);
                break;
            }
            memset (&ft_ziprespchunk, 0x00, sizeof(ft_ziprespchunk));
            length = sizeof(path_tmp);
            cfg_get_para(CFG_ITEM_FDA_HTTP_SERVER, path_tmp, &length);
            log_i(LOG_FOTON, "spe up index:%d filesize:%d filename:%s",path_out,filesize,filename);
            res = ft_spe_http_upload((const char*)path_tmp,filename,filesize,(void*)&ft_ziprespchunk);
            if ( res != 0 ) //返回失败
            {
                if(res > 0)
                {
                    log_i(LOG_FOTON, "ft spe upload pack num:%d",res);
                    return(res);
                }
                else //if(res < 0)
                {
                    log_e(LOG_FOTON, "spe file %s upload faild:%d", filename,res);
                    ft_specific_upload_set_state(FT_SPE_EVENT_UPSTATE_FAIL);
                    ft_zip.result = 1;
                    return(-1);
                }
            }
            else    //返回成功
            {
                if ( ft_ziprespchunk.len == 0 )
                {
                    log_e(LOG_FOTON, "ft_ziprespchunk len error");
                    ft_zip.result = 1;
                }
                else
                {
                    if ( sscanf ( ( const char * ) ft_ziprespchunk.resp, "{\"result\":%u,\"uri\":\"%255[^\"]\"}", &ft_zip.result, ft_zip.uri ) != 2 )
                    {
                        log_e(LOG_FOTON, "get result para not 2" );
                        ft_zip.result = 2;
                    }
                }
            }
            log_i(LOG_FOTON, "spe zip file name : %s  (upload %s)", filename,( ft_zip.result == 0 ) ? "success" : "faild" );
            ft_specific_upload_set_state(FT_SPE_EVENT_UPSTATE_FINISH); //上传完成                      
            break;

        case FT_SPE_EVENT_UPSTATE_FINISH:
            ret = 0;
            memset(&http_wakup_upload, 0, sizeof(FT_SPE_HTTPUP_INFO));
            ft_specific_upload_set_state(FT_SPE_EVENT_UPSTATE_INIT);
            memset(path_tmp,0,sizeof(path_tmp));
            sprintf(path_tmp, FEV_GZFILE_PATH"%s", filename);
            unlink(path_tmp);
            log_i(LOG_FOTON, "spe zip file delete:%s",path_tmp);
            break;
    }
    return(ret);
}



/*
 * filter rules
 * @pDirent: poing to dirent
 */
static int filterRules(const struct dirent *pDirent)
{
    char *pTempStr = NULL;
    if (pDirent->d_type != DT_REG)
    {
        return 0;
    }
    if (NULL != (pTempStr = strstr(pDirent->d_name, dynformat)) )
    {
        if (strlen(pTempStr) == strlen(dynformat))
        {
            return 1;
        }
    }
    return 0;
}


/*
 * get the size with path
 * @path: poing to path
 */
static uint64_t  ft_spe_get_directory_size(const char *path) 
{
    struct dirent *direntp;
    struct stat stat_buf;
    char filepath[COM_APP_MAX_PATH_LEN];
    uint64_t size = 0;
    DIR *dir = opendir(path);
    if (dir == NULL) {
        log_e(LOG_FOTON,"opendir");
        return size;
    }
    while ((direntp = readdir(dir)) != NULL) {
        if (strcmp(direntp->d_name, ".") == 0 || strcmp(direntp->d_name, "..") == 0)
            continue;
        snprintf(filepath, sizeof(filepath), "%s%s", path, direntp->d_name);
        log_i(LOG_FOTON,"spe get zip file:%s",filepath);
        if (stat(filepath, &stat_buf) < 0) {
            log_e(LOG_FOTON,"stat");
            break;
        }
        if(S_ISREG(stat_buf.st_mode))
        {
            size += stat_buf.st_size;
        }
    }
    closedir(dir);
    log_i(LOG_FOTON,"spe get zip file size=%lld",size);
    return size;
}

/*
 * check the zip file status
 * @path: poing to path
 * @flag: 0:init  1:running
 */
static int ft_spe_event_zipfile_check(const char *path, int flag)
{
    int ret = 0;
    struct dirent **namelist;
    struct stat stat_buf;
    int count = 0;
    int i = 0;
    uint64_t limit = 0;
    char file_name_tmp[COM_APP_MAX_PATH_LEN] = {0};
    count = scandir(path, &namelist, filterRules, alphasort);
    if (count <= 0)
    {
        //log_i(LOG_FOTON,"spe scandir count:%d",count);
        count = 0;
    }
    else
    {
        log_i(LOG_FOTON, "spe zipfile check count=%d flag=%d", count,flag);
        if(flag == 0)
        {
            limit = ft_spe_get_directory_size(path);
            pthread_mutex_lock(&ft_zip_limitsize_lock);
            ft_spe_file.limitsize = limit;
            pthread_mutex_unlock(&ft_zip_limitsize_lock);
            if(limit > FT_SPE_EVENT_DATA_MAX_SIZE){
                ft_spe_file.filemax = count - 1;                //over 
                ft_spe_file.filetotal = ft_spe_file.filemax;    //size over at cur filemax
            }else{
                 ft_spe_file.filetotal = count;
            }
            pthread_mutex_lock(&ft_zip_count_lock);  
            ft_spe_zip_count = ft_spe_file.filetotal;
            pthread_mutex_unlock(&ft_zip_count_lock);
            log_o(LOG_FOTON, "spe limitsize=%lld,count=%d\n", limit,ft_spe_zip_count);
        }
        for (i = 0; i < count; i++)     //若文件数大于则通过unlink删除当前文件
        {
            log_i(LOG_FOTON, "d_name:%s\n", namelist[i]->d_name);
            if((flag == 0)&&(i < (count - ft_spe_file.filetotal)))
            {
                log_o(LOG_FOTON,"delete: %s\n", namelist[i]->d_name);
                memset(file_name_tmp, 0, sizeof(file_name_tmp));
                sprintf(file_name_tmp, FEV_GZFILE_PATH"%s", namelist[i]->d_name);
                unlink(file_name_tmp);
            }
            else if((flag == 1)&&(ft_zip.path_count < FT_ZIP_PATH_COUNT))
            {
                log_i(LOG_FOTON, "spe zip cur count:%d in:%d out:%d",ft_zip.path_count,ft_zip.path_in,ft_zip.path_out);
                ft_zip.path_in = ft_zip.path_in % FT_ZIP_PATH_COUNT;
                sprintf(ft_zip.file_name[ft_zip.path_in],"%s",namelist[i]->d_name);
                memset(file_name_tmp, 0, sizeof(file_name_tmp));
                sprintf(file_name_tmp, FEV_GZFILE_PATH"%s", namelist[i]->d_name);
                if(count == 1)  //mv finish
                {
                    sleep(2);
                }
                ret = stat(file_name_tmp, &stat_buf);
                log_i(LOG_FOTON,"ft spe update ret=%d size=%d name:%s",ret,stat_buf.st_size,file_name_tmp);
                if (ret < 0) {
                    log_e(LOG_FOTON,"stat error:%d",ret); 
                    continue;
                }
                else if(stat_buf.st_size)
                {
                    ft_zip.file_size[ft_zip.path_in] = stat_buf.st_size;
                    ft_zip.path_in = (ft_zip.path_in + 1) % FT_ZIP_PATH_COUNT;
                    ft_zip.path_count++;
                    log_i(LOG_FOTON,"ft spe update file count:%d in:%d size:%d",ft_zip.path_count,ft_zip.path_in,stat_buf.st_size);
                }
            }
            free(namelist[i]);
        }
        free(namelist);
    }
    return count;
}

static int ft_spe_get_statis(char* pEventBuf, uint32_t *EventId)
{
    if(ft_spe_stat.path_count)
    {
        memcpy(pEventBuf,&ft_spe_stat.statbuf[ft_spe_stat.stat_out%FT_EVENT_STATISTICS_COUNT][0],FT_EVENT_STATISTICS_SIZE);
        *EventId = ft_spe_stat.stat_out;
        return 0;
    }
    return(-1);
}

/*
 * _3_ up event data to tsp
 */
static void * ft_spe_event_up_main(void)
{
    //int zip_count = -1;
    //int zip_back = -1;
    uint32_t i = 0;
    int res = 0;
    while (1)
    {
    #if 0
        pthread_mutex_lock(&ft_zip_count_lock);  
        zip_count = ft_spe_zip_count;
        pthread_mutex_unlock(&ft_zip_count_lock);
        if(zip_back == -1){
            zip_back = zip_count;
        }
        if(zip_count && (zip_back != zip_count))
        {   //new zip 
            char path[COM_APP_MAX_PATH_LEN];
            memset(path,0,sizeof(path));
            sprintf(path, "%s%s",FEV_GZFILE_PATH,ft_spe_file.gzOkName);      
            log_i(LOG_FOTON, "spe zip count from %d to %d",zip_back,zip_count);      
            zip_back = zip_count;
            if(access(path,F_OK) == 0){
                if(ft_zip.path_count < FT_ZIP_PATH_COUNT){  
                    memcpy(ft_zip.file_name[ft_zip.path_in],ft_spe_file.gzOkName,sizeof(ft_spe_file.gzOkName));
                    ft_zip.file_size[ft_zip.path_in] = ft_spe_get_directory_size(path);
                    ft_zip.path_in = (ft_zip.path_in + 1) % FT_ZIP_PATH_COUNT;
                    ft_zip.path_count++;
                }
            }else{
                log_e(LOG_FOTON, "access file not exist: %s",strerror(errno));
            }
        }
    #endif
        
        if(ft_spe_get_statis(ft_spe_statisBuf,&i) >= 0)
        {
            log_i(LOG_FOTON, "spe statis up called %d",i);
            res = ft_spe_http_postSpeStatis(ft_spe_statisBuf);
            if(res == 0)
            {
                res = ft_spe_parse_StatisResp();
                if(res == 0)
                {
                    if(ft_spe_stat.path_count)
                    {
                        pthread_mutex_lock(&ft_spe_statis_lock);
                        ft_spe_stat.stat_out = (ft_spe_stat.stat_out + 1) % FT_EVENT_STATISTICS_COUNT;
                        ft_spe_stat.path_count--;
                        pthread_mutex_unlock(&ft_spe_statis_lock);
                    }
                }
                log_i(LOG_FOTON, "spe statis up result=%d,pathcount=%d",res,ft_spe_stat.path_count);
            }
        }
        else if(ft_zip.path_count == 0)// && (ft_zip.fileupload < zip_count))   //mult zip (old zip name to buf)
        {
            //ft_zip.path_in = 0;
            //ft_zip.path_out = 0;
            if(ft_spe_event_zipfile_check(FEV_GZFILE_PATH, 1)){
                log_i(LOG_FOTON, "spe zip renew count in:%d out:%d fileupload:%d count:%d",ft_zip.path_in,ft_zip.path_out,ft_zip.fileupload,ft_zip.path_count);
            }
        }
        else if(ft_zip.path_count)
        {
            if(ft_upload_file(ft_zip.path_out) == 0)
            {
                pthread_mutex_lock(&ft_zip_limitsize_lock);
                ft_spe_file.limitsize -= ft_zip.file_size[ft_zip.path_out];
                pthread_mutex_unlock(&ft_zip_limitsize_lock);
                ft_zip.fileupload++;
                ft_zip.path_out = (ft_zip.path_out + 1) % FT_ZIP_PATH_COUNT;
                ft_zip.path_count--;
                log_i(LOG_FOTON, "ft spe up=%d out=%d count=%d",ft_zip.fileupload,ft_zip.path_out,ft_zip.path_count);
            }
        }
        if((ft_spe_upload.upstate < FT_SPE_EVENT_UPSTATE_SEND)||(ft_zip.path_count == 0)){
            sleep(2);       //no file
        }else{
            usleep(1000);   //100
        }  
    }
    return NULL;
}



/*
 * event up thread init
 */
int ft_spe_event_up_init(void)
{
    int ret = 0;
    pthread_attr_t ta;
    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);
    // create working thread
    ret = pthread_create(&ft_spe_event_up_tid, &ta, (void *)ft_spe_event_up_main, NULL);
    if (ret != 0)
    {
        log_e(LOG_FOTON, "pthread_create spe event up failed, error:%s", strerror(errno));
    }
    return(ret);
}

static int ft_spe_switch(int argc, const char **argv)
{
    unsigned int dbctype = DBC_TYPE_AUTO;
    const unsigned char * pcfg = NULL;
    if (argc != 1)
    {
        log_e(LOG_FOTON, "usage: speswitch dbctype \r\n");
        return -1;
    }
    if (1 != sscanf((char *)argv[0], "%u", &dbctype))
    {
        shellprintf("spe switch dbctype format error\r\n");
        return -2;
    }
    #if FT_SPE_CARTYPE_IS_P001
        if((dbctype == DBC_TYPE_14)||(dbctype == DBC_TYPE_27)||(dbctype == DBC_TYPE_31)||(dbctype == DBC_TYPE_AUTO)){
            pcfg = ft_spe_event_mask_all;
        }else{
            shellprintf("P001 support dbc 14/27/31 or auto\r\n");
        }
    #elif FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5
        if((dbctype <= DBC_TYPE_6)||(dbctype == DBC_TYPE_AUTO)){
            pcfg = ft_spe_event_mask_all;
        }else{
            shellprintf("P038 support dbc <= 6 or auto\r\n");
        }
    #endif
    if(pcfg){
        ft_specific_event_set_switch(pcfg,FT_SPE_DOWN_SWITCH_SIZE);
        shellprintf("set spe switch dbc %d ok\r\n",dbctype);
    }else{
        pcfg = ft_spe_event_mask_none;
        ft_specific_event_set_switch(pcfg,FT_SPE_DOWN_SWITCH_SIZE);
        shellprintf("set spe switch dbc %d fail\r\n",dbctype);
    }
    return 0;
}

#ifdef FUNC_CAR_38
static int ft_spe_shell(int argc, const char **argv)
#else
static int shcmd_speevent(unsigned argc, const char **argv)
#endif
{
    int cmd = 0;
    int param = 0;
    unsigned char url[DYN_SERVER_SIZE + 1];
    if (argc != 2)
    {
        log_e(LOG_FOTON, "usage: speevent cmd(0x) param(0x)\r\n");
        return -1;
    }
    memset(url, 0, sizeof(url));
    sscanf((char *) argv[0], "%x", (unsigned int*)&cmd);
    shellprintf("rx spe event cmd=0x%X\r\n",cmd);
    if(cmd >= 7){
        if(cmd == 7){
            shellprintf("dyn clear \r\n");
            cfg_set_by_id(CFG_ITEM_SPE_CFG_DYN_SERVER, (void *)url, DYN_SERVER_SIZE, 0);
            cfg_set_by_id(CFG_ITEM_DYN_UPDATE_VERSION, (void *)url, DYN_UPDATE_VER_SIZE, 0);
        }
        else if(cmd == 8){
            memcpy(url, argv[1], strlen(argv[1]));
            shellprintf("dyn set server %s\r\n", url);
            cfg_set_by_id(CFG_ITEM_SPE_CFG_DYN_SERVER, (void *)url, DYN_SERVER_SIZE, 0);
        }else if(cmd == 9){
            memcpy(url, argv[1], strlen(argv[1]));
            shellprintf("dyn set ver %s\r\n", url);
            cfg_set_by_id(CFG_ITEM_DYN_UPDATE_VERSION, (void *)url, DYN_UPDATE_VER_SIZE, 0);
        }
        return 0;
    }else{
        sscanf((char *) argv[1], "%x", (unsigned int*)&param);
    }
    switch(cmd)
    {
        case 0:
            param = 0;
            ft_spe_date_file_seq = 0;
            ft_spe_file.fileseq = 0;
            ft_spe_file.filenumber = 0;
            cfg_set_para(CFG_ITEM_SPE_FILE_SEQ, &param, sizeof(param));
            cfg_set_para(CFG_ITEM_SPE_FILE_NUMBER, &param, sizeof(param));
            shellprintf("spe file seq and number clear\r\n");
            break;
        case 1: //check event condition 
        #if FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5
            shellprintf("signal indx=0x%X,ID=%d,Value=%d\r\n",param,map(param),ft_spe_get_event_cond_signal_value(map(param)));
        #elif FT_SPE_CARTYPE_IS_P001
            if(param < FT_EC_MAX)
                shellprintf("signal indx=0x%X,ID=%d,Value=%d,Value2=%d\r\n",param,ft_get_event_cond_signal_value(param),ft_get_event_cond_signal2_value(param));
            else
                shellprintf("signal indx=0x%X,ID=%d,Value2=%d\r\n",param,ft_get_event_cond_signal_value(param));
        #endif
            break;
        case 2: //event state by seq
            shellprintf("state=%d cond=0x%X\r\n",ft_spe_ev[param].ustate,ft_spe_cond_change_backup[param]);
            break;
        case 3: //event mask state
            shellprintf("mask id=%llX deal=%llX,sw=%llX,hap=%llX\r\n",ft_spe_file.eventidmask,ft_spe_file.maskdeal,ft_spe_file.switchmask,ft_spe_file.eventmask);
            shellprintf("stata data=%d up=%d\r\n",ft_spe_data.ustate,ft_spe_upload.upstate);
            break;
        case 4: //set disp freq 
            ft_spe_disp_freq = param;
            shellprintf("set ft_spe_disp_freq = %d",ft_spe_disp_freq);
            break;
    }
    return 0;
}
DECLARE_SHCMD(speevent, "speevent", "Usage: speevent cmd param\n");


/*int ft_specific_set_switch_default(void)
{
#if FT_SPE_CARTYPE_IS_P001
        ft_specific_event_set_switch(ft_spe_event_mask_dbc31,FT_SPE_DOWN_SWITCH_SIZE);
        log_i(LOG_FOTON, "renew switch to dbc31");
#elif FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5
    if(ft_dbctype == DBC_TYPE_6){
        ft_specific_event_set_switch(ft_spe_event_mask_dbc6,FT_SPE_DOWN_SWITCH_SIZE);
        log_i(LOG_FOTON, "renew switch to dbc6");
    }else if((ft_dbctype == DBC_TYPE_0)||(ft_dbctype == DBC_TYPE_3)){
        ft_specific_event_set_switch(ft_spe_event_mask_dbc0,FT_SPE_DOWN_SWITCH_SIZE);
        log_i(LOG_FOTON, "renew switch to dbc0");
    }
#endif
    return 0;
}*/

/*
 * special event init
 */
int ft_specific_event_init(INIT_PHASE phase)
{
    int ret = 0;
    unsigned int i = 0;
    unsigned char masks[FT_SPE_DOWN_SWITCH_SIZE];
    switch (phase)
    {
		case INIT_PHASE_INSIDE:
            break;
        case INIT_PHASE_RESTORE:
			break;
        case INIT_PHASE_OUTSIDE:
            memset(&ft_spe_ev,0,sizeof(ft_spe_ev));
            memset(ft_cur_cond,0,sizeof(ft_cur_cond));
            memset(&ft_cfg_canmsg,0,sizeof(ft_cfg_canmsg));
            memset(&ft_spe_file,0,sizeof(ft_spe_file));
            memset(&ft_zip,0,sizeof(ft_zip));
            memset(&ft_spe_upload,0,sizeof(ft_spe_upload));
            memset(&ft_spe_stat,0,sizeof(ft_spe_stat));
            memset(ft_cfg_samp_can,0,sizeof(ft_cfg_samp_can));
            memset(ft_spe_cond_change_backup,0,sizeof(ft_spe_cond_change_backup));
            memset(ft_spe_cond_back,0,sizeof(ft_spe_cond_back));
            ft_spe_upload.upload_fd = -1;
            memset(ft_spe_ec_cond,0,sizeof(ft_spe_ec_cond));
            for(i = 0; i < FT_SPE_EVENT_ID_MAX; i++)
            {
                ft_spe_ev[i].eventcheck = ft_specific_event_check;
                ft_spe_ev[i].ustate = FT_SPE_EVENT_ST_CLOSE;
            }
            for(i = 0; i < FT_SPE_EVENT_30S_BUF; i++){
                ft_30s_offset[i] = 0;
                ft_30s_offset_mask[i] = 0;
            }
            log_o(LOG_FOTON, "spe event init V1.0");
            #ifdef FUNC_CAR_38
            ret |= can_register_callback(ft_spe_event_can_callback); 
            ret |= shell_cmd_register("speswitch", ft_spe_switch, "make spe switch");
            ret |= shell_cmd_register("speevent", ft_spe_shell, "make spe event");
            #endif
            //#if FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5
            ft_dbctype = ft_get_car_type();
            log_o(LOG_FOTON, "ft_dbctype = %d",ft_dbctype);
            //#endif
            i = sizeof(masks);
            if (cfg_get_para(CFG_ITEM_SPE_EVENT_SWITCH, &masks, &i))
            {
                log_e(LOG_FOTON, "get spe event switch failed");
                //ft_specific_set_switch_default();
            }
            else
            {
                ft_specific_event_set_switch(masks,FT_SPE_DOWN_SWITCH_SIZE);
            }
            i = sizeof(ft_spe_cfg_switch_open);
            if (cfg_get_para(CFG_ITEM_SPE_CFG_SWITCH, &ft_spe_cfg_switch_open, &i))
            {
                log_e(LOG_FOTON, "get spe cfg event switch failed");
            }
            log_o(LOG_FOTON, "spe event switch def:%llX cfg:%d ret:%d",ft_spe_file.switchmask,ft_spe_cfg_switch_open,ret);
            ft_spe_event_zipfile_check(FEV_GZFILE_PATH, 0);
            ft_spe_event_data_init();
            ft_spe_event_up_init();
            if(path_exists(FEV_DATAFILE_PATH)){
                system("rm -rf "FEV_DATAFILE_PATH"*");
                log_o(LOG_FOTON, "spe event tmp sync");
            }
            i = sizeof(ft_spe_file.filenumber);
            ret |= cfg_get_para(CFG_ITEM_SPE_FILE_NUMBER, &ft_spe_file.filenumber,&i);
            i = sizeof(ft_spe_date_file_seq);
            ret |= cfg_get_para(CFG_ITEM_SPE_FILE_SEQ, &ft_spe_date_file_seq,&i);
            ft_spe_file.fileseq = ft_spe_date_file_seq & 0xFFFF;
            break;
    }
    return(ret);
}


/*
 * special event update state
 * @event_type: ref FT_SPE_EVENT_TYPE_ENUM
 * @event_id:   ref ft_spe_event_happen_enum
 * @state:      new state
 */
static int ft_specific_event_set_state(unsigned int event_type, unsigned int event_id, unsigned int state)
{
    int ret = 0;
    uint64_t m = 1ULL;
    if(ft_spe_ev[event_id].ustate != state)
    {
        if((event_type == FT_SPE_EVENT_TYPE_DEFAULT)&&(event_id <FT_SPE_EVENT_ID_CFG1)){
            log_o(LOG_FOTON, "spe event%d state from %d to %d [%s]",event_id,ft_spe_ev[event_id].ustate,state,ft_spe_event_name[event_id]);
        }else{
            log_o(LOG_FOTON, "dyn event%d state from %d to %d [%s]",event_id,ft_spe_ev[event_id].ustate,state,ft_dyn_get_event_pname(event_id-FT_SPE_EVENT_ID_CFG1));
        }

        ft_spe_ev[event_id].ustate = state;
        ft_spe_ev[event_id].tstate = 0;
        ft_spe_ev[event_id].tsustain = ft_spe_cur_tickms;
    }
    switch(state)
    {
        case FT_SPE_EVENT_ST_HAPPEN:
            ft_spe_file.eventidmask |= (uint64_t)m << event_id;
            ft_spe_file.eventmask |= ft_spe_event_id_map[event_id];
            ft_spe_happened_mask |= (uint64_t)m << event_id;
            break;
        case FT_SPE_EVENT_ST_FINIISH:
            ft_spe_file.eventidmask &= ~((uint64_t)m << event_id);
            ft_spe_file.eventmask &= ~ft_spe_event_id_map[event_id];
            break;
    }
    return(ret);
}

static void ft_spe_display(void)
{
    uint64_t limit = 0;
    int in = 0;
    int out = 0;
    int offsetnew = (in + FT_SPE_EVENT_30S_BUF - 1) % FT_SPE_EVENT_30S_BUF;
    int offsetold = (in + FT_SPE_EVENT_30S_BUF) % FT_SPE_EVENT_30S_BUF;
    pthread_mutex_lock(&ft_zip_limitsize_lock);  
    limit = ft_spe_file.limitsize;
    pthread_mutex_unlock(&ft_zip_limitsize_lock);
    pthread_mutex_lock(&ft_30s_in_lock);
    in = ft_30s_in;
    pthread_mutex_unlock(&ft_30s_in_lock);
    pthread_mutex_lock(&ft_30s_out_lock);
    out = ft_30s_out;
    pthread_mutex_unlock(&ft_30s_out_lock);
    #if defined(FUNC_DEBUG_SPE)||defined(FUNC_DEBUG_DYN)
    log_o(LOG_FOTON, "------- spe debug mode !!! -------");
    #endif
    log_o(LOG_FOTON, "--------- spe info type dbc[%d] car[%d] [20250206.1]---------",ft_dbctype,FT_SPE_CFG_CARTYPE);
    log_o(LOG_FOTON, "[even] 0x%08X-0x%08X-0x%08X-0x%08X",\
                            (ft_spe_ev[15].ustate<<24)|(ft_spe_ev[14].ustate<<16)|(ft_spe_ev[13].ustate<<8)|(ft_spe_ev[12].ustate),\
                            (ft_spe_ev[11].ustate<<24)|(ft_spe_ev[10].ustate<<16)|(ft_spe_ev[9].ustate<<8)|(ft_spe_ev[8].ustate),\
                            (ft_spe_ev[7].ustate<<24)|(ft_spe_ev[6].ustate<<16)|(ft_spe_ev[5].ustate<<8)|(ft_spe_ev[4].ustate),\
                            (ft_spe_ev[3].ustate<<24)|(ft_spe_ev[2].ustate<<16)|(ft_spe_ev[1].ustate<<8)|(ft_spe_ev[0].ustate));
    log_o(LOG_FOTON, "[30s ] %dS index in=%d,out=%d,seqnew=%d,seqold=%d",FT_SPE_EVENT_DATA_SECOND,in,out,ft_30s_offset[offsetnew],ft_30s_offset[offsetold]);
    log_o(LOG_FOTON, "[over] tag=%X(FF),sum=%d",ft_spe_tickcheckover,ft_spe_countcheckover);
    log_o(LOG_FOTON, "[mask] err=%X,cond=%llX id=%llX sw=%llX ev=%llX(%llX_%llX)",ft_event_conderr_mask,ft_spe_file.condmask,ft_spe_file.eventidmask,
            ft_spe_file.switchmask,ft_spe_file.eventmask,ft_spe_sum_mask,ft_spe_happened_mask);
    log_o(LOG_FOTON, "[up  ] st=%d,cnt=%d,out=%d,in=%d,up=%d,lim=%lld",ft_spe_upload.upstate,ft_zip.path_count,ft_zip.path_out,ft_zip.path_in,ft_zip.fileupload,limit);
    log_o(LOG_FOTON, "[tick] %lldms",ft_spe_cur_tickms);
    #if FOTON_DYNAMIC_EVENT
    log_o(LOG_FOTON, "[dyn ] st=%d,Tbl=%d,res=%d,cap=%d,cnt=%d",ft_dynver.ustate,ft_dynver.hasTbl,ft_dynver.result,ft_dynver.capturing,dyn_count());
    log_o(LOG_FOTON, "[dyn ] all=%X 0=%llX:%llX,1=%llX:%llX,2=%llX:%llX,3=%llX:%llX,4=%llX:%llX,5=%llX:%llX,6=%llX:%llX,7=%llX:%llX,8=%llX:%llX,9=%llX:%llX",ft_dyn_get_all_happen_mask(),\
                            ft_dyn_get_happen_mask(0),ft_dyn_get_curmask(0),ft_dyn_get_happen_mask(1),ft_dyn_get_curmask(1),\
                            ft_dyn_get_happen_mask(2),ft_dyn_get_curmask(2),ft_dyn_get_happen_mask(3),ft_dyn_get_curmask(3),\
                            ft_dyn_get_happen_mask(4),ft_dyn_get_curmask(4),ft_dyn_get_happen_mask(5),ft_dyn_get_curmask(5),\
                            ft_dyn_get_happen_mask(6),ft_dyn_get_curmask(6),ft_dyn_get_happen_mask(7),ft_dyn_get_curmask(7),\
                            ft_dyn_get_happen_mask(8),ft_dyn_get_curmask(8),ft_dyn_get_happen_mask(9),ft_dyn_get_curmask(9));
    #endif
    log_o(LOG_FOTON, "----------------------------");
    if(SPE_TRACE){
        for(offsetnew = 0; offsetnew < FT_SPE_EVENT_ID_MAX; offsetnew++){
            offsetold = ft_spe_file.eventmask & ft_spe_event_id_map[offsetnew];
            log_o(LOG_FOTON, "[EC  ] ID=%02d, cond=0x%X switch=%llX mask=%llX",offsetnew,ft_spe_ec_cond[offsetnew], ft_spe_file.switchmask&ft_spe_event_id_map[offsetnew],offsetold);
        }
    }
}


int ft_specific_update_On1HZ(void)
{
    static char tickdispsecond = 0;
    unsigned char mask = ft_event_conderr_mask;
    unsigned char onvalue = 0;
    unsigned int i = 0;
    i = sizeof(onvalue);
    if(ft_spe_file.switchmask){
         if(ft_event_conderr_mask & FT_SPE_EVENT_CONDERR_MASK_SWITCH)
            ft_event_conderr_mask &= ~FT_SPE_EVENT_CONDERR_MASK_SWITCH;
    }else{
        if((ft_event_conderr_mask & FT_SPE_EVENT_CONDERR_MASK_SWITCH) == 0)
            ft_event_conderr_mask |= FT_SPE_EVENT_CONDERR_MASK_SWITCH;
    }
    if(ft_spe_canact){
        if(ft_event_conderr_mask & FT_SPE_EVENT_CONDERR_MASK_CAN)
                ft_event_conderr_mask &= ~FT_SPE_EVENT_CONDERR_MASK_CAN;
    }else{
        if((ft_event_conderr_mask & FT_SPE_EVENT_CONDERR_MASK_CAN) == 0)
            ft_event_conderr_mask |= FT_SPE_EVENT_CONDERR_MASK_CAN;
    }
    if((0 == st_get(ST_ITEM_KL15_SIG, &onvalue, &i) && onvalue)||ft_on_charge()){
        if(ft_event_conderr_mask & FT_SPE_EVENT_CONDERR_MASK_IGNITE)
            ft_event_conderr_mask &= ~FT_SPE_EVENT_CONDERR_MASK_IGNITE;
    }else{
        if((ft_event_conderr_mask & FT_SPE_EVENT_CONDERR_MASK_IGNITE) == 0)
            ft_event_conderr_mask |= FT_SPE_EVENT_CONDERR_MASK_IGNITE;
    }
    if(mask != ft_event_conderr_mask) {
        log_o(LOG_FOTON, "spe event conderr mask from 0x%X to 0x%X",mask,ft_event_conderr_mask);
    }
    if(ft_spe_disp_freq&&(++tickdispsecond > ft_spe_disp_freq))
    {
        tickdispsecond = 0;
        ft_spe_display();   //show log
    }
    return(0);
}

/*
 * _1_ special event deal main 
 * set event mask at per second of 30s buf(为每秒的缓冲设置事件mask)
 * call per 200ms
 */
void ft_specific_event_deal_main(void)
{
    static uint64_t tick1HZ = 0;
    uint64_t dec_mask = 0ULL;
    uint64_t add_mask = 0ULL;
    unsigned int i = 0;
    //int cond = 0;
    int second_flag = 0;
    int type = FT_SPE_EVENT_TYPE_DEFAULT;
    
    ft_spe_cur_tickms = tm_get_time(); 
    if((ft_spe_cur_tickms - tick1HZ) > 1000)
    {        
        tick1HZ = ft_spe_cur_tickms;
        second_flag = 1;
        ft_specific_update_On1HZ();
    }
    if(second_flag == 0){
        return;    
    }
    if(ft_dbctype == DBC_TYPE_UNKNOWN){
        return;
    }
    for(i = 0; i < FT_SPE_EVENT_ID_MAX; i++)
    {
        #if FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5
        if((i < FT_SPE_EVENT_ID_CFG1)&&
            (((i >= FT_SPE_EVENT_ID_STEERING) && (i <= FT_SPE_EVENT_ID_VIHIABNORMAL)) ||
            (((ft_dbctype == DBC_TYPE_1)||(ft_dbctype == DBC_TYPE_4)) && (i != FT_SPE_EVENT_ID_REGULARDRIVING))))
            continue;
        #endif
        if(ft_spe_ev[i].tstate < 0xffffffff)
        {
            ft_spe_ev[i].tstate++;
        }
        if(i >=  FT_SPE_EVENT_ID_CFG1)
        {
            type = FT_SPE_EVENT_TYPE_CFG;
        }
        if((ft_spe_ev[i].ustate == FT_SPE_EVENT_ST_UNHAPPEN)||(ft_spe_ev[i].ustate == FT_SPE_EVENT_ST_FINIISH))
        { 
            ft_cur_cond[i] = ft_spe_ev[i].eventcheck(type,i);
        }
        #ifdef FUNC_DEBUG_SPE
        if(ft_cur_cond[i]){
            log_i(LOG_FOTON, "spe event deal %d state=%d cond=%d",i,ft_spe_ev[i].ustate,ft_cur_cond[i]);
        }
        #endif
        switch(ft_spe_ev[i].ustate)
        {
            case FT_SPE_EVENT_ST_UNKNOWN:
                if(ft_event_close(i))
                {
                    ft_specific_event_set_state(type,i,FT_SPE_EVENT_ST_CLOSE);
                    break;
                }else{
                    ft_specific_event_set_state(type,i,FT_SPE_EVENT_ST_UNHAPPEN);
                }

            case FT_SPE_EVENT_ST_UNHAPPEN:
                if(ft_cur_cond[i] == FT_SPE_EVENT_HAPPEN) //happen
                {  
                    ft_specific_event_set_state(type,i,FT_SPE_EVENT_ST_HAPPEN); 
                }else{
                    if(ft_event_close(i))
                    {
                        ft_specific_event_set_state(type,i,FT_SPE_EVENT_ST_CLOSE);
                    }
                    break;
                }
                
            case FT_SPE_EVENT_ST_HAPPEN:    //前30秒
                if(ft_spe_ev[i].tstate == 0){
                    add_mask |= ft_spe_event_id_map[i];
                }
                if((ft_spe_cur_tickms - ft_spe_ev[i].tsustain) > FT_SPE_EVENT_DATA_TIMEMS)
                {   //FT_SPE_TIME_CHANGE_BEFORE_HAPPEN
                    ft_specific_event_set_state(type,i,FT_SPE_EVENT_ST_WRITE_FILE);
                }else{
                    break;
                }

            case FT_SPE_EVENT_ST_WRITE_FILE: //后30秒 
                if(ft_spe_ev[i].tstate == 0){//20241219 from 4 to 3 
                    dec_mask |= ft_spe_event_id_map[i];
                }
                if(ft_spe_cur_tickms - ft_spe_ev[i].tsustain > FT_SPE_EVENT_DATA_TIMEMS)    
                {   //FT_SPE_TIME_CHANGE_AFTER_HAPPEN
                    ft_specific_event_set_state(type,i,FT_SPE_EVENT_ST_FINIISH);
                }else{
                    break;
                }

            case FT_SPE_EVENT_ST_FINIISH:
                if(ft_cur_cond[i] == FT_SPE_EVENT_UNHAPPEN)   //unhappen
                {
                    if((ft_spe_cur_tickms - ft_spe_ev[i].tsustain) >= FT_SPE_EVENT_UNHAPPEN_CONF_TIMEMS)
                    {
                        ft_specific_event_set_state(type,i,FT_SPE_EVENT_ST_UNHAPPEN);
                    }
                }
                else if(ft_spe_ev[i].tsustain)        //continue happen
                {
                    ft_spe_ev[i].tsustain = ft_spe_cur_tickms;
                }
                if(ft_event_close(i))
                {
                    ft_specific_event_set_state(type,i,FT_SPE_EVENT_ST_CLOSE);
                }
                break;

            case FT_SPE_EVENT_ST_CLOSE:
                if(ft_event_open(i))
                {
                    ft_specific_event_set_state(type,i,FT_SPE_EVENT_ST_UNKNOWN);
                }
                break;
        }
    }//end of for
    ft_spe_sum_mask = ft_specific_update_mask(add_mask,dec_mask);
}


#endif //FT_SPE_CARTYPE_IS_VALID