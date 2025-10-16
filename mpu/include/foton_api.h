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

typedef enum
{
    FT_CTRL_AUTH_KEY_COORRECT           = 0x00, //��Կ��ȷ����֤ͨ��
    FT_CTRL_AUTH_KEY_INCOORRECTNESS,            //��Կ����ȷ
    FT_CTRL_AUTH_KEY_NO_RECV,                   //�ն�δ�յ���Կ
    FT_CTRL_AUTH_TIME_ERROR,                    //ʱ�����
}FT_CTRL_AUTH_STATE;

typedef enum
{
    FT_CTRL_RESULT_INVALID              = 0,    //��Ч����
    FT_CTRL_RESULT_EXE_SUCCESS,                 //ִ�гɹ�
    FT_CTRL_RESULT_EXE_FAIL,                    //ִ��δ�ɹ�
    FT_CTRL_RESULT_EXECING,                     //ִ����
    FT_CTRL_RESULT_VEH_AUTH_FAIL,               //��ȫ��֤δͨ��
    FT_CTRL_RESULT_VEH_TIMEOUT,                 //��ʱ
//5
    FT_CTRL_RESULT_VEH_UNCRTL,                  //IG �źſ������Ŵ򿪻�����̤����Ч���������ɿ�
    FT_CTRL_RESULT_FUEL_LEVEL_LOW,                     //ȼ��Һλ����
    FT_CTRL_RESULT_ACC_NO_OFF_VEH_NO_SLEEP,            //ACC ��Ϊ off ������δ����
    FT_CTRL_RESULT_VEH_NM_WAKEUP_FAIL,                 //�������绽��ʧ��
    FT_CTRL_RESULT_VEH_BCU_PART_FAIL,                  //BCU �㲿��ʧЧ
//10
    FT_CTRL_RESULT_VEH_DCM_PART_FAIL,                  //DCM ʧЧ
    FT_CTRL_RESULT_VEH_PAC_PART_FAIL,                  //PAC ʧЧ��פ���յ���
    FT_CTRL_RESULT_VEH_PHS_PART_FAIL,                  //PHS ʧЧ��������Դ��
    FT_CTRL_RESULT_VEH_BATTERY_SUPPY_LOW,               //���ص�ѹ����������������Χ��
    FT_CTRL_RESULT_VEH_HANDBRAKE_INVALID,               //��ɲ�ź���Ч
//15
    FT_CTRL_RESULT_GEAR_NO_P_N,                         //��λ�� P ���� N ��

    FT_CTRL_RESULT_CMD_NOMARL,//ָ������
}FT_CTRL_CMD_RESULT_ST;

//Զ�̿���ָ��ִ��״̬
typedef enum {
    FT_CTRL_EXECUTION_SUCCESS             = 0x01,   // ִ�гɹ�
    FT_CTRL_EXECUTION_FAILURE             = 0x02,   // ִ��ʧ��
    FT_CTRL_EXECUTION_IN_PROGRESS         = 0x03,   // ִ����(ԤԼ�ɹ�)
    FT_CTRL_EXECUTION_SUCCESS_TIMING      = 0x04,   // ִ�гɹ�����ʱ��
    FT_CTRL_EXECUTION_INTERRUPTED         = 0x05,   // ��ʱ�����У��쳣�¼������������ر�
    FT_CTRL_EXECUTION_TIMED_OUT           = 0x06,   // ��ʱʱ�䵽�������ر�
    FT_CTRL_EXECUTION_SUCCESS_TIMING_PHASE= 0x07,   // ִ�гɹ�
    FT_CTRL_EXECUTION_FAILURE_TIMING_PHASE= 0x08,   // ִ��ʧ�ܣ���ʱ�׶Σ�
    FT_CTRL_EXECUTION_INTERRUPTED_LCTASK  = 0x09,   // ��ʱ�����У��쳣�¼�����������Զ������
    FT_CTRL_EXECUTION_TIMED_OUT_LCTASK    = 0x0A,   // ��ʱʱ�䵽������Զ������
    FT_CTRL_EXECUTION_REPEAT_LCTASK       = 0x0B,   // Զ���������ս���(�ظ�)��
    FT_CTRL_EXECUTION_TERM_LOGIN          = 0xFF    // Ԥ���Ȼ��Ѻ��ն˵���
}FT_CTRL_EXECUTION_STATE;

//Զ�̿���ָ��ִ�д�����
typedef enum {
    FT_CTRL_ERROR_UNKNOWN               = 0xFFFF,   // δ֪����
    FT_CTRL_ERROR_NONE                  = 0x0000,   // �޴�����
    FT_CTRL_ERROR_INVALID_COMMAND       = 0x0001,   // ָ����Ч
    FT_CTRL_ERROR_INVALID_SUBCOMMAND    = 0x0002,   // ��ָ����Ч
    FT_CTRL_ERROR_INVALID_PARAMETER     = 0x0003,   // ������Ч
    FT_CTRL_ERROR_COMMAND_TOO_FAST      = 0x0004,   // ͬһģ��ָ��������ʱ��С��10��
    FT_CTRL_ERROR_NETWORK_WAKE_UP_FAIL  = 0x0005,   // �������绽��ʧ��
    FT_CTRL_ERROR_SECURITY_FAIL         = 0x0006,   // ��ȫ��֤δͨ�������ܿ�ģ�飩
    FT_CTRL_ERROR_MODULE_EXECUTION_FAIL = 0x0007,   // �ܿ�ģ��ִ��ʧ��
    FT_CTRL_ERROR_MODULE_TIMEOUT        = 0x0008,   // �ܿ�ģ��ִ�г�ʱ
    FT_CTRL_ERROR_NOT_OFF_GEAR          = 0x0009,   // ��OFF��
    FT_CTRL_ERROR_DOOR_OPEN             = 0x000A,   // ���Ŵ�
    FT_CTRL_ERROR_HANDBRAKE_RELEASED    = 0x000B,   // ��ɲ�ͷ�
    FT_CTRL_ERROR_LOW_FUEL_LEVEL        = 0x000C,   // ȼ��Һλ����
    FT_CTRL_ERROR_GEAR_NOT_P_OR_N       = 0x000D,   // ��λ��P����N��
    FT_CTRL_ERROR_ACCEL_PEDAL_ACTIVE    = 0x000E,   // ����̤����Ч
    FT_CTRL_ERROR_ALARM_TRIGGERED       = 0x000F,   // �������״̬����
    FT_CTRL_ERROR_IG_POWER_ON_FAIL      = 0x0010,   // IG�ϵ�ʧ��
    FT_CTRL_ERROR_IG_POWER_OFF_FAIL     = 0x0011,   // IG�µ�ʧ��
    // Ԥ�������뷶Χ
    FT_CTRL_ERROR_RESERVED_START        = 0x0012,
    FT_CTRL_ERROR_RESERVED_END          = 0x0033,
    FT_CTRL_ERROR_LOCAL_WORKING_MODE    = 0x0044,    //���ع���ģʽ
    FT_CTRL_ERROR_HIGH_VOLTAGE_CONNECTION_FAILED = 0x0045,  //��ѹ����ʧ��
    FT_CTRL_ERROR_COLD_MACHINE_NOT_STARTED       = 0x0046,  //���δ����
    FT_CTRL_ERROR_COLD_MACHINE_START_FAILED      = 0x0047,  //�������ʧ��
    FT_CTRL_ERROR_MANUAL_DEFROST_START_FAILED    = 0x0048,  //�ֶ���˪����ʧ��
    FT_CTRL_ERROR_MANUAL_DEFROST_STOP_FAILED     = 0x0049,  //�ֶ���˪�ر�ʧ��
    FT_CTRL_ERROR_TEMPERATURE_SET_FAILED         = 0x004A   //����ʧ��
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
extern int Inst_ft_check_remote_operating_local_ctrl_event(void);
extern int Inst_ft_check_lcctrl_resp_hande_result(double* result , unsigned int timeout);
extern int Inst_ft_ctrl_nm_check(void);
extern int ft_config_ioTSecuSrv(void);
extern unsigned char ft_get_cartype();
extern int  ft_get_chg_state(void);

extern void lcctrl_freq_cmd_set( unsigned char value );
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
extern int thr_get_pm_st(void);
#endif