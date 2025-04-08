#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "lifetime_chk.h"
#include "gl20_data.h"
#include "gl20_ConfigCode.h"
#include "gl_fun_config.h"
#include "shell.h"
#include "init.h"

typedef struct{
    
    union 
    {
        uint64_t status_tl;
        struct{
            uint64_t DriveMotoAssembly:1;           /* 驱动电机带变速器总成 */
            uint64_t AirSpringAssembly:1;           /* 空气弹簧总成 */
            uint64_t AirbagAssembly1:1;             /* 气囊总成1 */
            uint64_t AirbagAssembly2:1;             /* 气囊总成2 */
            uint64_t ElecAirCompreseAssembly:1;     /* 电动空压机总成 */
            uint64_t FrontCabAirSpring:1;           /* 驾驶室前悬置空气弹簧及减振器总成 */
            uint64_t FrontCabIntegHeight1:1;        /* 驾驶室前悬置集成高度阀式空气弹簧及减振器总成1 */
            uint64_t FrontCabIntegHeight2:1;        /* 驾驶室前悬置集成高度阀式空气弹簧及减振器总成2 */
            uint64_t LeftRearHeightAirSpring1:1;     /* 驾驶室左后悬置集成高度阀式空气弹簧及减振器总成1 */
            uint64_t LeftRearHeightAirSpring2:1;     /* 驾驶室左后悬置集成高度阀式空气弹簧及减振器总成2 */
            uint64_t RearAirSpring1:1;               /* 驾驶室后悬置空气弹簧及减振器总成1 */
            uint64_t RearAirSpring2:1;               /* 驾驶室后悬置空气弹簧及减振器总成2 */
            uint64_t CabFlipHydraulic1:1;            /* 驾驶室翻转液压缸总成1 */
            uint64_t CabFlipHydraulic2:1;            /* 驾驶室翻转液压缸总成2 */
            uint64_t CabFlipHydraulic3:1;            /* 驾驶室翻转液压缸总成3 */
            uint64_t CabHydraulicflip:1;             /* 驾驶室液压翻转手电一体泵总成 */
            uint64_t AirConditionCompress:1;         /* 空调压缩机总成 */
            uint64_t ElecCompress1:1;                /* 电动压缩机1 */
            uint64_t ElecCompress2:1;                /* 电动压缩机2 */
            uint64_t AirConditionAssembly:1;         /* 空调主机总成 */
            uint64_t HighPressureFanAssembly:1;      /* 高压风扇总成 */
            uint64_t DualMotorController1:1;         /* 双电机控制器1 */
            uint64_t DualMotorController2:1;         /* 双电机控制器2 */
            uint64_t HighVolAuxDrv1:1;               /* 高压辅驱控制器1 */
            uint64_t HighVolAuxDrv2:1;               /* 高压辅驱控制器2 */
        }status;
    };
    
}lifetime_sts_t;

static lifetime_sts_t life_status;
static lifetime_evensts_t evestatus;

#define LIFE_BIGPART_NUM    25
#define CFG_LEN             16
#define EVENT_NUM           9

typedef struct{
    char name[256];
    unsigned lifelength;
    int (*enable)();
}lifetime_info_t;

static uint8_t f101_cfg[CFG_LEN]={0,},f110_cfg[CFG_LEN]={0,};

#define F101_CFG_BIT(byte,bit)  f101_cfg[byte]&(1<<bit)
#define F110_CFG_BIT(byte,bit)  f110_cfg[byte]&(1<<bit)


int get_DriveMoto_EnableStatus(void)
{
    if(F101_CFG_BIT(10,0) 
     ||F101_CFG_BIT(10,1)
     ||F101_CFG_BIT(10,2)
     ||F101_CFG_BIT(10,3))return 1;
    return 0;
}

int get_ChassisAirSuspension_EnableStatus(void)
{
    if(F110_CFG_BIT(4,5))return 1;
    return 0;
}
int get_ElecAirCompress_EnableStatus(void)
{
    if(F110_CFG_BIT(4,5))return 1;
    return 0;
}
int get_DriverAirbagSuspension_EnableStatus(void)
{
    if(F101_CFG_BIT(10,7))return 1;
    return 0;
}

int get_DriverCabFlip_EnableStatus(void)
{
    if(F101_CFG_BIT(10,6))return 1;
    return 0;
}

int get_AirCondition_EnableStatus(void)
{
    if(F110_CFG_BIT(3,2))return 1;
    return 0;
}

int get_HighPressure_EnableStatus(void)
{
    if(F101_CFG_BIT(10,5))return 1;
    return 0;
}

int get_MotoControl1_EnableStatus(void)
{
    if(F110_CFG_BIT(4,1))return 1;
    return 0;
}
int get_MotoControl2_EnableStatus(void)
{
    if(F110_CFG_BIT(4,0))return 1;
    return 0;
}

int get_HighPressAuxDrive_EnableStatus(void)
{
    if(F110_CFG_BIT(6,5) || F110_CFG_BIT(0,3) )return 1;
    return 0;
}

const lifetime_info_t lifetime_infotbl[LIFE_BIGPART_NUM]={
    {"驱动电机带变速器总成",        90,                     &get_DriveMoto_EnableStatus},
    {"空气弹簧总成",                                135,    &get_ChassisAirSuspension_EnableStatus},
    {"气囊总成",                                    135,    &get_ChassisAirSuspension_EnableStatus},
    {"气囊总成",                                    135,    &get_ChassisAirSuspension_EnableStatus},
    {"电动空压机总成",                               135,    &get_ElecAirCompress_EnableStatus},
    {"驾驶室前悬置空气弹簧及减振器总成",               90,     &get_DriverAirbagSuspension_EnableStatus},
    {"驾驶室前悬置集成高度阀式空气弹簧及减振器总成",    90,     &get_DriverAirbagSuspension_EnableStatus},
    {"驾驶室前悬置集成高度阀式空气弹簧及减振器总成",    90,     &get_DriverAirbagSuspension_EnableStatus},
    {"驾驶室左后悬置集成高度阀式空气弹簧及减振器总成",  90,     &get_DriverAirbagSuspension_EnableStatus},
    {"驾驶室左后悬置集成高度阀式空气弹簧及减振器总成",  90,     &get_DriverAirbagSuspension_EnableStatus},
    {"驾驶室后悬置空气弹簧及减振器总成",               90,     &get_DriverAirbagSuspension_EnableStatus},
    {"驾驶室后悬置空气弹簧及减振器总成",               90,     &get_DriverAirbagSuspension_EnableStatus},
    {"驾驶室翻转液压缸总成",                          90,     &get_DriverCabFlip_EnableStatus},
    {"驾驶室翻转液压缸总成",                          90,      &get_DriverCabFlip_EnableStatus},
    {"驾驶室翻转液压缸总成",                          90,     &get_DriverCabFlip_EnableStatus},
    {"驾驶室液压翻转手电一体泵总成",                   90,     &get_DriverCabFlip_EnableStatus},
    {"空调压缩机总成",                               135,     &get_AirCondition_EnableStatus},
    {"电动压缩机",                                   135,    &get_AirCondition_EnableStatus},
    {"电动压缩机",                                   135,    &get_AirCondition_EnableStatus},
    {"空调主机总成",                                 135,    &get_AirCondition_EnableStatus},
    {"高压风扇总成",                                 135,    &get_HighPressure_EnableStatus},
    {"双电机控制器1",                                135,    &get_MotoControl1_EnableStatus},
    {"双电机控制器2",                                135,    &get_MotoControl2_EnableStatus},
    {"高压辅驱控制器",                               135,    &get_HighPressAuxDrive_EnableStatus},
    {"高压辅驱控制器",                               135,    &get_HighPressAuxDrive_EnableStatus},
};

static int init_lifetime(void)
{
    char cfg_str[FUNCTION_CONFIG_STR_LEN+1]="";
    INIT_INFO("lifetime_init");
    life_status.status_tl = 0;
    evestatus.evests_tl = 0;    
    if(!param_get_by_id_string(PARA_CFG_GL20_CONFIG_BYTE,cfg_str,sizeof(cfg_str)))
    {
        INIT_INFO("f101_cfg:%s",cfg_str);
        str2hex(cfg_str,strlen(cfg_str),f101_cfg,CFG_LEN);
    }
    else{
        INIT_FAIL("f101_cfg get fail!");
    }
    if(!param_get_by_id_string(PARA_CFG_NET_CONFIG,cfg_str,sizeof(cfg_str)))
    {
        INIT_INFO("f110_cfg:%s",cfg_str);
        str2hex(cfg_str,strlen(cfg_str),f110_cfg,CFG_LEN);
    }
    else{
        INIT_FAIL("f110_cfg get fail!");
    }
    if(!param_get_by_id_u16(PARA_CFG_LIFETIME_ST,&evestatus.evests_tl))
    {
        INIT_INFO("lifetime evestatus:%u",evestatus.evests_tl);
    }
    INIT_IDUMP("f101_cfg",f101_cfg,sizeof(f101_cfg));
    INIT_IDUMP("f110_cfg",f110_cfg,sizeof(f110_cfg));
    return 0;
}
DECLARE_INIT(lifetime);

static void BigPartLifetimeStatus_Check(void)
{
    lifetime_info_t *inf = NULL;
    unsigned vehicle_obo = 0;
    unsigned func_en = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_LIFETIMECHK,&func_en,sizeof(func_en));
    if(!func_en/* VE21车型不支持 */
    ||(!gl20_data_get_powermode())) /*前提条件不满足 */
    {
        life_status.status_tl = 0;
        return; 
    }
    
    vehicle_obo = gl20_data_get_vehicle_odo()/10000;// 单位为 万KM

    for(int i = 0;i< LIFE_BIGPART_NUM;i++)
    {
        inf = (lifetime_info_t *)&lifetime_infotbl[i];
        if(inf){
            if((inf->enable==NULL) || (!inf->enable()))continue;
            if(inf->lifelength <= vehicle_obo){  // 里程到了
                life_status.status_tl |= (1 << i);
            }
            else{
                life_status.status_tl &= ~(1 << i);
            }
        }
    }
}

static VehicleParam_Notification_Reason lifetime_reportReason[EVENT_NUM]={
    VehicleParam_Notification_Reason_DRIVE_MOTOR_END_SERVICE_LIFE,
    VehicleParam_Notification_Reason_CHASSIS_AIRBAG_SUSPENSION_END_SERVICE_LIFE,
    VehicleParam_Notification_Reason_ELECTRIC_COMPRESSOR_END_SERVICE_LIFE,
    VehicleParam_Notification_Reason_CABIN_AIRBAG_MOUNTING_END_SERVICE_LIFE,
    VehicleParam_Notification_Reason_CABIN_TILT_END_SERVICE_LIFE,
    VehicleParam_Notification_Reason_AIR_CONDITIONING_END_SERVICE_LIFE,
    VehicleParam_Notification_Reason_HIGH_PRESSURE_FAN_END_SERVICE_LIFE,
    VehicleParam_Notification_Reason_MOTOR_CONTROLLER_END_SERVICE_LIFE,
    VehicleParam_Notification_Reason_HIGH_VOLTAGE_AUXILIARY_END_SERVICE_LIFE
};


static uint16_t get_lifetime_eventstatus(void)
{
    lifetime_evensts_t tmp;
    tmp.evests_tl = 0;
    if(life_status.status.DriveMotoAssembly){
            tmp.drivemoto = 1;
    }

    if(life_status.status.AirSpringAssembly
    || life_status.status.AirbagAssembly1
    || life_status.status.AirbagAssembly2){
            tmp.ChaAirSusp = 1;
    }

    if(life_status.status.ElecAirCompreseAssembly){
            tmp.ElecAirComp = 1;
    }

    if(life_status.status.FrontCabAirSpring
    || life_status.status.FrontCabIntegHeight1
    || life_status.status.FrontCabIntegHeight2
    || life_status.status.LeftRearHeightAirSpring1
    || life_status.status.LeftRearHeightAirSpring2
    || life_status.status.RearAirSpring1
    || life_status.status.RearAirSpring2){
            tmp.DrvAirSusp = 1;
    }

    if(life_status.status.CabFlipHydraulic1
    || life_status.status.CabFlipHydraulic2
    || life_status.status.CabFlipHydraulic3
    || life_status.status.CabHydraulicflip){
            tmp.DrvCabFlp = 1;
    }

    if(life_status.status.AirConditionCompress
    || life_status.status.ElecCompress1
    || life_status.status.ElecCompress2
    || life_status.status.AirConditionAssembly){
            tmp.AirCond = 1;
    }

    if(life_status.status.HighPressureFanAssembly){
            tmp.HighPress = 1;
    }

     if(life_status.status.DualMotorController1
    || life_status.status.DualMotorController2){
            tmp.MotoControl = 1;
    }

    if(life_status.status.HighVolAuxDrv1
    || life_status.status.HighVolAuxDrv2){
            tmp.HighPressAux = 1;
    }

    return tmp.evests_tl;
}

void lifetime_event_report(void)
{
    BigPartLifetimeStatus_Check();

    uint16_t evensts = get_lifetime_eventstatus();
    uint16_t evenchange = 0;
    if(evensts != evestatus.evests_tl)
    {
        evenchange = evensts & (~evestatus.evests_tl);
        if(evenchange){
            for(int i=0; i< EVENT_NUM;i++){
                if(evenchange & (1<<i)){
                    gl20_notification_save_realtm(lifetime_reportReason[i],0);
                    INFOR("lifetime_event_report :%d",i);
                }
            }
            evestatus.evests_tl = evensts | evestatus.evests_tl;
            param_set_by_id_u64(PARA_CFG_LIFETIME_ST,evestatus.evests_tl,0);
        }
    }
}


static int shcmd_lifetime(unsigned argc, const char **argv)
{
    lifetime_info_t *inf = NULL;
    sh_print("name:\tlifetime:\tenable:\tstatus:\n");
    for(int i =0;i<LIFE_BIGPART_NUM;i++){
        inf = (lifetime_info_t *)&lifetime_infotbl[i];
        if(inf){
            sh_print("%s,%3d,%1d,%1lld\n",inf->name,inf->lifelength,inf->enable(),(life_status.status_tl&(1<<i))>>i);
        }
    }
	sh_leave(0);

    return 0; 
}
DECLARE_SHCMD(lifetime,
    "get lifetime",
    "Usage: lifetime\n");