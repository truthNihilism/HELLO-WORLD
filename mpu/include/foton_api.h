#ifndef __FOTON_API_H__
#define __FOTON_API_H__

typedef enum
{
    FT_M4_EV_VEHICLE        = 0,
    FT_V1_VEHICLE           = 1,
    FT_P202_VEHICLE         = 2,
    FT_M4_FUEL_VEHICLE      = 3,
    FT_K1_VEHICLE           = 4,
    FT_P203_EV_VEHICLE      = 6,
    FT_VB2_EV_VEHICLE       = 0x28,//EVB2
    FT_UNKNOWN_VEHICLE      = 0XFF,
}FT_VEHICLE_TYPE_KIND;  


//远程控制指令执行状态
typedef enum {
    FT_CTRL_EXECUTION_SUCCESS             = 0x01,   // 执行成功
    FT_CTRL_EXECUTION_FAILURE             = 0x02,   // 执行失败
    FT_CTRL_EXECUTION_IN_PROGRESS         = 0x03,   // 指令接收成功
    FT_CTRL_EXECUTION_SUCCESS_TIMING      = 0x04,   // 执行成功，计时中
    FT_CTRL_EXECUTION_INTERRUPTED         = 0x05,   // 计时过程中，异常事件触发，主动关闭
    FT_CTRL_EXECUTION_TIMED_OUT           = 0x06,   // 计时时间到，主动关闭
    FT_CTRL_EXECUTION_SUCCESS_TIMING_PHASE= 0x07,   // 执行成功
    FT_CTRL_EXECUTION_FAILURE_TIMING_PHASE= 0x08,   // 执行失败（计时阶段）
    FT_CTRL_EXECUTION_INTERRUPTED_LCTASK  = 0x09,   // 计时过程中，异常事件触发，结束远控任务
    FT_CTRL_EXECUTION_TIMED_OUT_LCTASK    = 0x0A,   // 计时时间到，结束远控任务
    FT_CTRL_EXECUTION_REPEAT_LCTASK       = 0x0B,   // 远控任务最终结束(重复)；
    FT_CTRL_EXECUTION_TERM_LOGIN          = 0xFF    // 预加热唤醒后终端登入
}FT_CTRL_EXECUTION_STATE;

//远程控制指令执行错误码
typedef enum {
    FT_CTRL_ERROR_UNKNOWN               = 0xFFFF,   // 未知错误
    FT_CTRL_ERROR_NONE                  = 0x0000,   // 无错误码
    FT_CTRL_ERROR_INVALID_COMMAND       = 0x0001,   // 指令无效
    FT_CTRL_ERROR_INVALID_SUBCOMMAND    = 0x0002,   // 子指令无效
    FT_CTRL_ERROR_INVALID_PARAMETER     = 0x0003,   // 参数无效
    FT_CTRL_ERROR_COMMAND_TOO_FAST      = 0x0004,   // 同一模块指令请求间隔时间小于10秒
    FT_CTRL_ERROR_NETWORK_WAKE_UP_FAIL  = 0x0005,   // 整车网络唤醒失败
    FT_CTRL_ERROR_SECURITY_FAIL         = 0x0006,   // 安全认证未通过（与受控模块）
    FT_CTRL_ERROR_MODULE_EXECUTION_FAIL = 0x0007,   // 受控模块执行失败
    FT_CTRL_ERROR_MODULE_TIMEOUT        = 0x0008,   // 受控模块执行超时
    FT_CTRL_ERROR_NOT_OFF_GEAR          = 0x0009,   // 非OFF档
    FT_CTRL_ERROR_DOOR_OPEN             = 0x000A,   // 车门打开
    FT_CTRL_ERROR_HANDBRAKE_RELEASED    = 0x000B,   // 手刹释放
    FT_CTRL_ERROR_LOW_FUEL_LEVEL        = 0x000C,   // 燃油液位过低
    FT_CTRL_ERROR_GEAR_NOT_P_OR_N       = 0x000D,   // 档位非P档或N档
    FT_CTRL_ERROR_ACCEL_PEDAL_ACTIVE    = 0x000E,   // 加速踏板有效
    FT_CTRL_ERROR_ALARM_TRIGGERED       = 0x000F,   // 设防报警状态触发
    FT_CTRL_ERROR_IG_POWER_ON_FAIL      = 0x0010,   // IG上电失败
    FT_CTRL_ERROR_IG_POWER_OFF_FAIL     = 0x0011,   // IG下电失败
    // 预留错误码范围
    FT_CTRL_ERROR_RESERVED_START        = 0x0012,
    FT_CTRL_ERROR_RESERVED_END          = 0x0033,
    FT_CTRL_ERROR_LOCAL_WORKING_MODE    = 0x0044,    //本地工作模式
    FT_CTRL_ERROR_HIGH_VOLTAGE_CONNECTION_FAILED = 0x0045,  //高压连接失败
    FT_CTRL_ERROR_COLD_MACHINE_NOT_STARTED       = 0x0046,  //冷机未启动
    FT_CTRL_ERROR_COLD_MACHINE_START_FAILED      = 0x0047,  //冷机启动失败
    FT_CTRL_ERROR_MANUAL_DEFROST_START_FAILED    = 0x0048,  //手动除霜开启失败
    FT_CTRL_ERROR_MANUAL_DEFROST_STOP_FAILED     = 0x0049,  //手动除霜关闭失败
    FT_CTRL_ERROR_TEMPERATURE_SET_FAILED         = 0x004A   //调温失败
}FT_CTRL_NEWCMD_RESULT_ST;

typedef struct
{   
    uint16_t ecuvoltage;    //ECU供电电压
    double vehiclespd;    //车速
    uint32_t odometer;      //故障里程数
    uint8_t powermode;      //电源档位
    uint16_t battsoc;        //电池包SOC
    uint16_t enginespd;        //引擎转速
    uint16_t motorspd;        //电机转速
} mcu_data_t;

int get_foton_time_st(void );
uint32_t ft_get_cell_cnt(void);
uint32_t ft_get_temp_cnt(void);
uint8_t ft_get_batt_system_cnt(void);
uint8_t ft_get_batt_packnum(void);
extern int ft_set_addr(const char *url, uint16_t port);
extern int ft_set_vin(const char *vin);
extern int ft_set_datintv(uint16_t period);
extern int ft_set_regintv(uint16_t period);
extern int ft_set_timeout(uint16_t timeout);
extern int ft_init(INIT_PHASE phase);
extern int ft_run(void);

extern void ft_clean_odo_back(const unsigned char* buf);
extern int ft_get_sms_allow_login(void);
extern void ft_set_sms_allow_login(int stat);

extern void set_pki_enable(unsigned char enable);
extern int set_tsp_port_by_pki_enable(void);
extern int ft_tcom_send_reset_net();

extern int ft_check_vinf_charge_status();


extern int Inst_lcctrl_check_status_after_cmd(int* typ, unsigned char* target_result);
extern int Inst_lcctrl_check_air_mode_sult(int airmode);
extern int Inst_ft_check_lcctrl_resp_hande_result(double* result , unsigned int timeout);
extern int Inst_ft_ctrl_nm_check(void);
extern int ft_config_ioTSecuSrv(void);
extern unsigned char ft_get_cartype();
extern int  ft_get_chg_state(void);

extern int get_allow_logout(void);
extern int ft_get_logint_st();
// extern double get_vehi_speed(void);//车速
extern double get_vehi_GEAR(void);//档位
extern double get_vehi_charge(void);//充电状态
extern double get_OTA_VehicleSpeed(void);
extern double get_OTA_HVConnect_st(void);
extern double get_OTA_ParkingBrake(void);
extern double get_OTA_CabAntitheftSts(void);//车身防盗状态
extern double get_OTA_AmbAirT(void);//环境温度
extern double get_OTA_SOC(void);//动力电池soc
extern double get_RDS_sdk_Gears(void);
extern double get_RDS_sdk_VBUS_SOC(void);
extern double get_RDS_sdk_DCVolt(void);
extern double get_RDS_sdk_RemoteDiagAuthnResult(void);
extern int thr_get_pm_st(void);
#endif