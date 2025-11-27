//mpu/app/interface/foton/foton_prot.c
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <ctype.h>
#include <sys/times.h>
#include <dirent.h>
#include "com_app_def.h"
#include "init_038.h"
#include "log_038.h"
#include "list.h"
#include "can_api.h"
#include "foton.h"
#include "cfg_api.h"
#include "shell_api.h"
#include "timer.h"
#include "tcom_api.h"
#include "foton_api.h"
#include "nm_api.h"
#include "sock_api.h"
#include "../support/protocol_038.h"
#include "pm_api.h"
#include "at.h"
#include "at_api.h"
#include "ftp_api.h"
#include "dev_api.h"
#include "dev_time.h"
#include "rds.h"
#include "gb32960_api.h"
#include "bcd.h"
#include "diag.h"
#include "gps_api.h"
#include "foton_data.h"
#include "foton_hf_data.h"
#include "timer.h"
#include "foton_extend.h"
#include "poweron_ecu_diag.h"
#include "fota_prot.h"
#include "fota.h"
#include "foton_lockcar.h"
//mpu/app/base/dev/upg/fwupg.h
//#include "../../base/dev/upg/fwupg.h"
//#ifdef FOTON_AUTO_REG
#include "udef_cfg_api.h"
//#endif
#include <stdlib.h>
#include <locale.h>

#ifdef FOTON_FULLDATA_ACQ
#include "fda.h"
#endif
#ifdef FUNC_CAR_38
#include "uds_diag_op.h"
#include "../fota/xml.h"
#endif
#include "foton_ctrl.h"
#include "lcctrl_api.h"
#include "foton_ctrl.h"
#include "foton_spe_event.h"
#include "foton_dyn_event.h"
#include "foton_canacq.h"
#include "../ftp/ftplib.h"
#include "dev.h"
#include "commonapi/ModuleUpgradeClientImpl.h"
#include "xpc.h"
#include "mcu.h"
#include "../pki/pki.h"
#include "commonapi/ModuleUDSClientClientImpl.h"
#include "diag_comm.h"
#include "pm_policy.h"
#include "commonapi/ModuleSyncTimeClientImpl.h"
#include "can.h"
#include "http_uploader_api.h"
#include "xpc.h"
#include "internal_signals.h"
#include "inst_se.h"
 
#include "shell.h"
#include "curl.h"

int sock_tmp;
int ft_pki_flag = 0;    //0:none pki 1:use pki
//uint32_t g_resp_pending;
uint32_t g_hardtype = HARDWARE_TYPE_L5; /* default to L5 */

#define PROT_LOGIN        0x01
#define PROT_REPORT       0x02
#define PROT_REISSUE      0x03
#define PROT_LOGOUT       0x04
#define PROT_HEART        0x07
#define PROT_CALTIME      0x08
#define PROT_REGIST_QUERY 0x0A
#define PROT_QUREY        0x80					//?????��???��???????��
#define PROT_SETUP        0x81
#define PROT_CONTRL       0x82

#define PROT_LOCK         0x83
#define PROT_LOCK_ACK     0x0B
#define PROT_CUST_DOMN    0x84   
#define PROT_CUST_ACK     0x0E  

#define FT_SERVR_TIMEOUT    (1000 * ft_timeout)
#define FT_LOGIN_INTV       (1000 * ft_regintv)
#define FT_REGIST_INTV      (1000 * ft_regintv)
#define FT_HEART_INTV       (1000*60)    //1min
#define FT_SMS_HEART_INTV   (1000*30)

#define FT_SOCKET_RSVD      1024

#define SETBIT(x,y,flag) (flag?(x|=(1<<y)):(x&=~(1<<y)))

#define STBIT(a,b)				(a |= (1<<b))
#define CLBIT(a,b)				(a &= ~(1<<b))

#define TERMINAL_MANAGE 		1


extern int ft_terminal_para_report_judge(ft_stat_t *state);
extern int ft_handle_terminal_manage(ft_stat_t *state, uint8_t *data, int len);
extern int ft_ext_data_nosending(void);
extern int szitrus_check_self_result(void);
extern uint32_t ft_aebs_dwarn_0A80(void);
extern int fota_ftpxml_check_result(void);
#ifdef FOTON_DRIVE_BEHAVIOR
extern void drb_init(int phase);
#endif

typedef struct
{
    bool vin_write_flag;
    pthread_mutex_t mutex;
} VinModule;

static VinModule vin_module = 
{
    .vin_write_flag = false,
    .mutex = PTHREAD_MUTEX_INITIALIZER
};

int get_vin_write_flag(void)
{
    pthread_mutex_lock(&vin_module.mutex);
    int flag = vin_module.vin_write_flag;
    pthread_mutex_unlock(&vin_module.mutex);
    return flag;
}

void set_vin_write_flag(bool flag)
{
    pthread_mutex_lock(&vin_module.mutex);
    vin_module.vin_write_flag = flag;
    pthread_mutex_unlock(&vin_module.mutex);
}

typedef enum
{
    UNIDIRECTIONAL_AUTHENTICATION_PORT      = 10033 ,      //��ʽTSPƽ̨������֤�˿�
    BIDIRECTIONAL_AUTHENTICATION_PORT       = 10034 ,      //��ʽTSPƽ̨˫����֤�˿�
    TEST_UNIDIRECTIONAL_AUTHENTICATION_PORT = 19103 ,      //����TSPƽ̨������֤�˿�
    TEST_BIDIRECTIONAL_AUTHENTICATION_PORT  = 19104 ,      //����TSPƽ̨˫����֤�˿�
}FOTON_TSP_TCP_PORT;

typedef enum
{
    FT_CFG_URL = 1,
    FT_CFG_PORT,
    FT_CFG_ADDR,
    FT_CFG_VIN,
    FT_CFG_SIM,
    FT_CFG_FTPORT,
    FT_CFG_DATINTV,
    FT_CFG_REGINTV,
    FT_CFG_TIMEOUT,
    FT_CFG_RESET_NET,
    FT_CFG_CARTYPE,
} FT_CFG_TYPE;


typedef struct
{
    /* protocol status */
    /* static status */

    int cfgid;
    union
    {
        char vin[18];
		char sim[12];
		char ftport;
        svr_addr_t addr;
        uint16_t datintv;
        uint16_t regintv;
        uint16_t timeout;
        uint8_t cartype;
    };
} ft_cfg_t;

typedef union
{
    /* for FT_MSG_NETWORK */
    int network;
    /* for FT_MSG_SOCKET */
    int socket;
    /* for FT_MSG_CONFIG */
    ft_cfg_t cfg;
    struct
    {
        int ftp_evt;
        int ftp_par;
    };
    at_sms_data_t sms_t;
    tsp_ctrl_msg ctrl_t;
} ft_msg_t;

typedef struct _CUSTCOM_SW_VER
{
    char item[2];
    char hswid;
    char stage;
    char bver[2];
    char firmver[2];
    char mpuver[3];
    char mcuver[3];
}CUSTCOM_SW_VER;

typedef union
{	
	uint16_t parm;
	struct 
	{
		
		uint16_t can1	  	: 1;
		uint16_t can2	  	: 1;
		uint16_t reserve1   : 7;
		uint16_t wirecomm1 	: 1;
		uint16_t location	: 1;
		uint16_t tf_stat   	: 1;
		uint16_t conn_stat 	: 1;
		uint16_t reserve2  	: 3;
	};
	
}ft_regist_parm_t;

uint32_t gb_version = 0;

char       ft_vin[18];
unsigned char pki_enable = 0x0f;
unsigned char ft_cartype = FT_UNKNOWN_VEHICLE;
static uint16_t   ft_timeout;
static uint16_t   ft_regintv;
static uint16_t   ft_hbintv;
static uint16_t   ft_regdate;
static uint16_t   ft_regseq;
static char       ft_iccid[21];
static char       ft_iccid_at[21];
static char       ft_battcode[64];
static int        ft_ota_link_state = NM_OTA_LINK_FAULT;
//static int 		  send_terinfo_cnt = 0;
static unsigned char ft_login_stat_back = 0XFF;  //0:un login 1:login
static unsigned char ft_login_stat = 0;  //0:un login 1:login
static ft_stat_t state;
uint8_t pm_pmst = 1;

timer_t      ft_messagewake_timer;
int ft_message_allow_login = 0;

uint8_t    ft_register;
int 	   ft_allow_sleep = 1;//置0表示允许与福田平台交互
static uint32_t   ft_forbid_sleep_mask = 0;
static int ft_forbid_sleep_tick[FT_FORBID_SLEEP_ID_MAX] = {
    FT_FORBID_SLEEP_TIMEOUT_CAN,
    FT_FORBID_SLEEP_TIMEOUT_GPS_STATUS,
    FT_FORBID_SLEEP_TIMEOUT_SMS_WAKE,
    FT_FORBID_SLEEP_TIMEOUT_CHARGE_STATUS,
};  
static const int   ft_forbid_sleep_tick_const[FT_FORBID_SLEEP_ID_MAX] = {
    FT_FORBID_SLEEP_TIMEOUT_CAN,
    FT_FORBID_SLEEP_TIMEOUT_GPS_STATUS,
    FT_FORBID_SLEEP_TIMEOUT_SMS_WAKE,
    FT_FORBID_SLEEP_TIMEOUT_CHARGE_STATUS,
}; 
static int L5_canact = 0;
uint8_t    ft_data_save_doing = 0;
static int ft_allow_logout = 0;  //1禁止登出，0可以登出
static int ft_allow_rptdata = 0;  //上报数据标识
static unsigned long long login_time = 0;
static unsigned long long logout_time = 0;
extern uint64_t ft_can_tag;

svr_addr_t ft_addr;
int        ft_reCalib; /* set to 1 to force a time recalibration */
//extern int ft_is_allow_login;

timer_t      ft_doorlck_timer;
extern int ft_bigdata_igoff_datafinish;
extern int ft_bigdata_readyoff_datafinish;
extern int ft_bigdata_chargeoff_datafinish;
extern int ft_bigdata_charge_evt_flag;
extern char poweron_logout;
extern  int ft_aebs_dwarn_datafinish;

extern int  ft_self_check_allow_login;
int ft_remove_powerBattery_allow_login;//后续需要过扩展为预警功能的登入许可

int tsp_connect_flag = 0;

extern void ft_dm1_print_node_cnt(void);
extern int ft_do_dm1_process();
extern int ft_dm1_init(INIT_PHASE phase);

extern int foton_lc_init(int phase);
extern int foton_remotediag_init(int phase);

extern int ft_emergency_unlock_init(int phase);

void foton_check_pki_cert_backups(ft_stat_t *state);
extern fota_ftp_param_t fota_upg_xml;

extern unsigned char ecu_upgrade_finish_report_ecu_info_flag;

uint8_t login_debug = 1;
void set_ft_allow_sleep_ext(const char* caller_func, int caller_line, int value)
{
    static char last_caller_func[32] = {0};
    static int last_value = -1;
    
    // 检查是否与上一次相同
    if (last_caller_func[0] && !strncmp(caller_func, last_caller_func, sizeof(last_caller_func)) && value == last_value)
    {
        ft_allow_sleep = value;
        return;
    }
    
    memcpy(last_caller_func, caller_func, sizeof(last_caller_func));// 更新
    last_value = value;

    if (login_debug)
    {
        log_o(LOG_FOTON, "ft_allow_sleep set %d by: %s (Line: %d)", 
            value, caller_func, caller_line);
    }
    
    ft_allow_sleep = value;
}

uint32_t ft_forbid_sleep_set(int flag, int who)
{
    uint32_t i = 1;
    uint32_t mask = 0;
    mask = ft_forbid_sleep_mask;
    if(flag){
        mask |= (i << who);
    }else{
        mask &= ~(i << who);
    } 
    if(ft_forbid_sleep_mask != mask){
        log_o(LOG_FOTON, "forbid sleep who:%d mask from 0x%X to 0x%X\r\n",who,ft_forbid_sleep_mask,mask);
        ft_forbid_sleep_mask = mask;
    }
    if(flag){
        ft_forbid_sleep_tick[who] = ft_forbid_sleep_tick_const[who];
    }
    return mask;
}

uint32_t ft_forbid_sleep_get(void)
{
    return (ft_forbid_sleep_mask);
}


/****************************************************************
 function:     ft_get_tbox_ver
 description:  get all version
 input:        unsigned int size
 output:       unsigned char *ver
 return:       0 indicates upgrade success;
               others indicates upgrade failed
 *****************************************************************/
#if 0
int ft_get_tbox_ver(unsigned char *ver, unsigned int size)
{
    int ret;
    char version[TBOX_FW_VER_LEN];
    unsigned int fw, mpu_app, mcu_app;

    memset(version,0,sizeof(version));
    ret = upg_get_fw_ex_ver(version, TBOX_FW_VER_LEN);

    /* ex ver: "+FTCOMMxxx" */
    if (ret != 10 || 1 != sscanf(version, "+%*6s%3x", &fw))
    {
        fw = 0;
        log_e(LOG_DEV, "externd version error,ret:%d,ver:%s", ret, version);
    }

    /* mpu app ver: "MPU_J303FTCOMMxxx[A_xx]" */
    memset(version,0,sizeof(version));
    upg_get_app_ver((unsigned char *)version,COM_APP_VER_LEN);
    if (1 != sscanf(version, "MPU_J303FTCOMM%d[%*s]", &mpu_app))
    {
        mpu_app = 0;
        log_e(LOG_DEV, "MPU app version error,ver:%s", version);
    }

    /* mcu app ver: "MCU_J303FTCOMMxxx[A_xx]" */
    memset(version,0,sizeof(version));
    upg_get_mcu_run_ver((unsigned char *)version,APP_VER_LEN);
    if (1 != sscanf(version, "MCU_J303FTCOMM%d[%*s]", &mcu_app))
    {
        mcu_app = 0;
        log_e(LOG_DEV, "MCU app version error,ver:%s", version);
    }

    memset(ver, 0, size);
    snprintf((char *)&ver[0], size, "%02x", mcu_app);
    snprintf((char *)&ver[2], size, "%02x", mpu_app);
    snprintf((char *)&ver[4], size, "%d", fw % 10);

    return 0;
}
#else
typedef struct FT_TBOX_VER
{
    char mcuver[2];
    char mpuver[2];
    char firmver;
} FT_TBOX_VER;

typedef struct
{
    char mcu_ver[64];
    char mcu_ver_fromfile[64];
    char mpu_ver[64];
    char mpu_ver_fromfile[64];
    char fw_ver[64];
    char dbc_ver[64];
}L5_login_version;

L5_login_version versions;

int get_gb_report_version()
{
    return gb_version;
}

ft_stat_t* get_ft_state_st()
{
    return &state;
}

int get_allow_logout(void)
{
    return ft_allow_rptdata;
}

int get_pki_enable(void)
{
    return pki_enable;
}

void set_pki_enable(unsigned char enable)
{
    pki_enable = enable;
}

int ft_get_sms_allow_login(void)
{
    return ft_message_allow_login;
}

void ft_set_sms_allow_login(int stat)
{
    ft_message_allow_login = stat;
    if(stat == 0)
    {
        //st_clean_vir_on(VIRON_MESSAGE_WAKEUP);
        tm_stop(ft_messagewake_timer);
        ft_forbid_sleep_set(FORBID_CLR,FT_FORBID_SLEEP_ID_SMS_WAKE);
    }
    else if(stat == 1)
    {
        //st_set_vir_on(VIRON_MESSAGE_WAKEUP);
        tm_stop(ft_messagewake_timer);
        tm_start(ft_messagewake_timer, 180*1000, TIMER_TIMEOUT_REL_ONCE);
        ft_forbid_sleep_set(FORBID_SET,FT_FORBID_SLEEP_ID_SMS_WAKE);
    }
}

void ft_sms_waketimer_reset()
{
    //st_set_vir_on(VIRON_MESSAGE_WAKEUP);
    tm_stop(ft_messagewake_timer);
    tm_start(ft_messagewake_timer, 180*1000, TIMER_TIMEOUT_REL_ONCE);
    ft_forbid_sleep_set(FORBID_SET,FT_FORBID_SLEEP_ID_SMS_WAKE);
}

unsigned char ft_get_login_stat(void)
{
    return ft_login_stat;
}

char * ft_getvin()
{
    param_get_by_id_string(PARA_CFG_ID_VIN, ft_vin, sizeof(ft_vin));
    return ft_vin;
}

void ft_update_vin(uint8_t * vin)
{
    if(vin){
        strcpy(ft_vin,(char*)vin);
    }
}


char * ft_geticcid()
{
#ifdef FUNC_CAR_38_AT
    at_get_iccid(ft_iccid_at);
#else
    param_get_by_id_string(PARA_CFG_SIM_ICCID, ft_iccid_at, sizeof(ft_iccid_at));
#endif
    return ft_iccid_at;
}

int at_get_iccid(char *iccid)
{
    if(!param_get_by_id_string(PARA_CFG_SIM_ICCID, ft_iccid_at, sizeof(ft_iccid_at)))
    {
        memcpy(iccid, ft_iccid_at, CCID_LEN);
    }
    return 0;
}

uint32_t ft_getRegState(void)
{
    static uint8_t  cfg_register = 0;
    uint32_t cfg_len = 1;

    if(!cfg_register)
    {
        cfg_get_eol_para(EOL_CFG_ITEM_FOTON_REGSTAT, &cfg_register, &cfg_len);
        
        if(cfg_register)
        {
            log_o(LOG_FOTON, " registered to tsp ");
        }
    }

    return cfg_register;
}

int cfg_set_by_id(CFG_PARA_ITEM_ID id, void *data, unsigned int len, unsigned char silent)
{
    //TODO
    return 0;
}

unsigned char soc_back_value;
unsigned char ft_get_soc_back_value()
{
    return soc_back_value;
}
void ft_set_soc_back_value(unsigned char value)
{
    soc_back_value = value;
}
void ft_soc_back_value_sync(int st)// 1 get    0 set
{
    unsigned int soc_len = 1;
    if(st)
        cfg_get_para(FT_SOC_VALUE_BACKUP, &soc_back_value, &soc_len);
    else
        cfg_set_para(FT_SOC_VALUE_BACKUP,&soc_back_value,soc_len);
}

int odo_first_flag = 0;//���ڼ�¼�����ϵ��Ƿ��иñ���
unsigned int odo_back_value;
int ft_get_odo_flag()
{
    return odo_first_flag;
}
void ft_set_odo_flag(int value)
{
    odo_first_flag = value;
    if( value == 0 )
    {
        ft_odo_save();
    }
}
unsigned int ft_get_odo_back_value()
{
    return odo_back_value;
}
void ft_odo_save()
{
    cfg_set_para(CFG_ODO_DATA_SAVE,&odo_back_value,sizeof(odo_back_value));
    return;
}
void ft_set_odo_back_value(unsigned int value)
{
    if(odo_back_value != value && memcmp(ft_vin,"00000000000000000",17))
    {
        odo_back_value = value;
    }
}
void ft_shell_odo_show(int argc,char** argv)
{
    if(argc != 0)
    {
        unsigned int odo_set_value = 0;
        sscanf(argv[0] , "%u",&odo_set_value);
        shellprintf("input odo value is %u\r\n",odo_set_value);
        ft_set_odo_flag(0);
        ft_set_odo_back_value( odo_set_value );
    }

    shellprintf("flag %d , odo_back_value %u(0x%08x)\r\n",ft_get_odo_flag(),ft_get_odo_back_value(),ft_get_odo_back_value());
}

void ft_clean_odo_back(const unsigned char* buf)
{
    if(memcmp(buf,ft_vin,17) == 0)
    {
        return;
    }
    log_o(LOG_FOTON,"VIN have change clean back odo value");
    odo_back_value = 0;
    ft_odo_save();
    ft_soc_back_value_sync(0);
}

unsigned char ft_get_cartype()
{
    return ft_cartype;
}

void ft_set_cartype(unsigned char value)
{
    log_o( LOG_FOTON ,"Foton config set cartype 0x%x",value);
    ft_cartype = value;
    #if FT_SPE_CARTYPE_IS_VALID
    ft_specific_set_cartype(value);
    #endif
}

// add pki 

int ft_tcom_send_reset_net()
{
    TCOM_MSG_HEADER msg;
    ft_cfg_t cfg;

    msg.msgid    = FT_MSG_CONFIG;
    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_FOTON;
    msg.msglen   = sizeof(cfg.cfgid);
    cfg.cfgid = FT_CFG_RESET_NET;

    return tcom_send_msg(&msg, &cfg);
}

int set_tsp_port_by_pki_enable(void)
{
    int err = 0;
    unsigned int len;
    unsigned short tspport = 0;
    unsigned short ftport = 0;
    len = sizeof(tspport);
    cfg_get_para(CFG_ITEM_PKI_FOTON_PORT, &tspport, &len);
    
    cfg_get_para(CFG_ITEM_FOTON_PORT, &ftport, &len);//get foton addr port
    
    shellprintf(" FOTON PKI port %d , FOTON current port %d  - length %d",tspport,ftport,len);
    //shellprintf(" old tsport %d  ftport %d\r\n",tspport,ftport);

    //��VIN��PKIʹ�ܿ��� ʹ��˫����֤��������˫��˿�
    //PKIʹ�ܹر� ʹ�õ�����֤�������ӵ���˿�
    switch ( ftport )//(tspport)  
    {
        case UNIDIRECTIONAL_AUTHENTICATION_PORT://official platform one way port
            if( (strlen(ft_vin) > 0 ) && ( get_pki_enable() & 0x01 ) )  
            {
                ftport = BIDIRECTIONAL_AUTHENTICATION_PORT;
            }
            break;

        case BIDIRECTIONAL_AUTHENTICATION_PORT://official platform bothway port
            if( (get_pki_enable() & 0x01) == 0 )  //PKI ʹ�ܹر�  ʹ�õ�����֤�������ӵ���˿�
            {
                ftport = UNIDIRECTIONAL_AUTHENTICATION_PORT;               
            }
            break;

        case TEST_UNIDIRECTIONAL_AUTHENTICATION_PORT://test platform one way port
            if( (strlen(ft_vin) > 0 ) && ( get_pki_enable() & 0x01 ) )
            {
                ftport = TEST_BIDIRECTIONAL_AUTHENTICATION_PORT;
            }
            break;

        case TEST_BIDIRECTIONAL_AUTHENTICATION_PORT://test platform bothway port
            if( (get_pki_enable() & 0x01) == 0 )
            {
                ftport = TEST_UNIDIRECTIONAL_AUTHENTICATION_PORT;
            }
            break;
        
        default:
            err = 1;
            log_e(LOG_FOTON,"PKI port abnormal %d",ftport);
            break;
    }

    if(!err)
    {
        ft_addr.port = ftport;
        cfg_set_para(CFG_ITEM_PKI_FOTON_PORT, &ftport, len);
        cfg_set_para(CFG_ITEM_FOTON_PORT, &ftport, len);
    }

    shellprintf(" new tsport %d\r\n",ftport);
    shellprintf(" Go To Reset FOTON Network Link\r\n");
    ft_tcom_send_reset_net();

    return err;
}

int shell_set_pki_enable(int argc, const char **argv)
{
    unsigned char pkienable = 0;

    if (argc != 1 || atoi(argv[0]) > 15 )
    {
        shellprintf(" usage: pki enable <0/15>  , input : setpkienalbe <0~15>\r\n");
        return -1;
    }

    pkienable = atoi(argv[0]);

    if (cfg_set_para(CFG_PKI_ENABLE, &pkienable, 1))
    {
        shellprintf(" save pki enable failed\r\n");
        return -2;
    }
    set_pki_enable(pkienable);
    shellprintf(" save pki enable ok %d\r\n",pkienable);

    set_tsp_port_by_pki_enable();
    return 0;
}

int ft_set_battcode(uint32_t msid, uint8_t* msg)
{
    char tmp[24] = {0};
    memset(tmp, 0xff, sizeof(tmp));
    
    if(msid == 0x450)
    {
        memcpy(ft_battcode, msg, 8);
    }
    
    if(msid == 0x451)
    {
        memcpy(ft_battcode + 8, msg, 8);
    }
    
    if(msid == 0x452)
    {
        memcpy(ft_battcode + 16, msg, 8);
    }

    if(memcmp(ft_battcode, tmp, 24) == 0)
    {
        memset(ft_battcode, 0, sizeof(ft_battcode));
    }
        
    return 0;
}

int ft_get_tbox_ver(unsigned char *version, unsigned int size)
{
#ifdef FUNC_CAR_38
    char ver[64]; 
    FT_TBOX_VER sw;

    memset(&sw,0,sizeof(sw));
    memset(ver, 0, sizeof(ver));
    upg_get_mcu_run_ver((void *)ver, sizeof(ver));
    if (strlen(ver) == 0 || strchr((void *)ver, '[') == NULL)
    {
        log_e(LOG_FOTON, "mcu ver not syns to mpu!");
    }
    else
        memcpy((void *) & (sw.mcuver), (strchr((void *)ver, '[') - 2), 2);
    
    
    memset(ver, 0, sizeof(ver));
    upg_get_app_ver((void *)ver, sizeof(ver));
    if (strlen(ver) == 0 || strchr((void *)ver, '[') == NULL)
    {
        log_e(LOG_FOTON, "mpu ver blank!");
    }
    else
        memcpy((void *) & (sw.mpuver[0]), (strchr((void *)ver, '[') - 2), 2);
    
    memset(ver, 0, sizeof(ver));   
    upg_get_fw_ver((void *)ver, sizeof(ver));
    if (strlen(ver) == 0)
    {
        log_e(LOG_FOTON, "firmware blank!"); 
    }
        memcpy((void *) & (sw.firmver),  ver + strlen(ver) - 1, 1);
    size = sizeof(sw);
    memcpy( version ,&sw ,size );
#endif
    return 0;   
}


#endif

char *get_custcom_sw_ver(CUSTCOM_SW_VER *sw)
{
#ifdef FUNC_CAR_38
    char ver[64]; 
    memset(ver, 0, sizeof(ver));
    upg_get_mcu_run_ver((void *)ver, sizeof(ver));
    if (strlen(ver) == 0 || strchr((void *)ver, '[') == NULL)
    {
        log_e(LOG_FOTON, "mcu ver not syns to mpu!");
        return NULL;
    } 
    memcpy((void *) & (sw->mcuver), (strchr((void *)ver, '[') - 3), 3);
    
    memset(ver, 0, sizeof(ver));
    upg_get_mcu_blt_ver((void *)ver, sizeof(ver));
    if (strlen(ver) == 0 || strchr((void *)ver, '[') == NULL)
    {
        log_e(LOG_FOTON, "bootloader ver not syns to mpu!");
        memset(sw, 0, sizeof(CUSTCOM_SW_VER));
        return NULL;
    }
    memcpy((void *) & (sw->bver), (strchr((void *)ver, '[') - 2), 2);
    
    memset(ver, 0, sizeof(ver));
    upg_get_app_ver((void *)ver, sizeof(ver));
    if (strlen(ver) == 0 || strchr((void *)ver, '[') == NULL)
    {
        log_e(LOG_FOTON, "mpu ver blank!");
        memset(sw, 0, sizeof(CUSTCOM_SW_VER));
        return NULL;
    }
    memcpy((void *) & (sw->mpuver[0]), (strchr((void *)ver, '[') - 3), 3);

    memset(ver, 0, sizeof(ver));   
    upg_get_fw_ver((void *)ver, sizeof(ver));
    if (strlen(ver) == 0)
    {
        log_e(LOG_FOTON, "firmware blank!");
        memset(sw, 0, sizeof(CUSTCOM_SW_VER));
        return NULL;
    }
    memcpy((void *) & (sw->firmver[0]),  ver + strlen(ver) - 2, 2);

    memcpy((void *) & (sw->item), "H4", sizeof(sw->item));
    sw->hswid = 'S';
    sw->stage = 'A';
#endif
    return (char *)sw;   

}

unsigned int bigdata_adapted_cartype(void)
{
    char dbcpath[256 + 1] = {0};
    unsigned int length = 256;
    
#ifdef FOTON_AUTO_REG
    if(cfg_get_eol_para(EOL_CFG_ITEM_DBC_PATH, (void *)dbcpath, &length) == 0)
    {
        if(strstr(dbcpath, "1.5") != 0)
        {
            log_o(LOG_FOTON, "bigdata was adapted on current cartype with autoreg");
            return 1;
        }
    }
#else
    if(cfg_get_para(CFG_ITEM_DBC_PATH, (void *)dbcpath, &length) == 0)
    {
        if(strstr(dbcpath, "1.5") != 0)
        {
            log_o(LOG_FOTON, "bigdata was adapted on current cartype");
            return 1;
        }
    }
#endif

    log_o(LOG_FOTON, "bigdata can not be enabled");
    return 0;
}

void ft_reset(ft_stat_t *state)
{
    sock_close_ext(state->socket);
    state->wait     = 0;
	state->regist   = 0;
    state->online   = 0;
    state->retry    = 0;
    state->waittime = 0;
    state->rcvstep  = -1;
    state->rcvlen   = 0;
    state->datalen  = 0;
    ft_login_stat = 0;
}

int ft_checksum(uint8_t *data, int len)
{
    uint8_t cs = 0;

    while (len--)
    {
        cs ^= *data++;
    }

    return cs;
}

bool str_to_bcd(unsigned char *dst, char *src, int srcLen)
{
    unsigned char byteHigh = 0x00;
    unsigned char byteLow = 0x00;
    int dstLen = srcLen/2; //??????????????3/2=1
    int srcIndex = 0;
	int bytesIndex;
    for (bytesIndex = 0; bytesIndex < dstLen; ++bytesIndex)
    {
        srcIndex = bytesIndex*2;
        byteHigh = src[srcIndex] - '0';
        byteLow = src[srcIndex+1] - '0';
        dst[bytesIndex] = (byteHigh<<4) | byteLow;
    }
 
    if (srcLen > dstLen*2) // ??????
    {
        dst[dstLen] = (src[srcLen-1]-'0') << 4;
    }
    return true;
}


int sim_str_to_bcd(unsigned char *dst, int destLen ,char *src, int srcLen)
{
	unsigned char byteHigh = 0x00;
	unsigned char byteLow = 0x00;
	int srcIndex = srcLen;
	int bytesIndex;
		
	for (bytesIndex = destLen-1; bytesIndex >= (destLen*2-srcLen)/2; bytesIndex--)
	{
		byteLow = src[--srcIndex] - '0';
		byteHigh = src[--srcIndex] - '0';
		dst[bytesIndex] = (byteHigh<<4) | byteLow;
	}

    return 1;
}

int ft_pack_head(int type, int dir, uint8_t *buf)
{
    int len = 0;

    buf[len++] = '#';
    buf[len++] = '#';
    buf[len++] = type;
    buf[len++] = dir;
    /* vin number */
    memcpy(buf + len, ft_vin, 17);
    len += 17;
    /* encryption mode : */
    /* 0x01 : NONE */
    /* 0x02 : RSA */
    /* 0x03 : AES128 */
    buf[len++] = 0x01;

    return len;
}

int ft_pack_head_2025(int type, int dir, uint8_t *buf)
{
    int len = 0;

    buf[len++] = '$';
    buf[len++] = '$';
    buf[len++] = type;
    buf[len++] = dir;
    /* vin number */
    memcpy(buf + len, ft_vin, 17);
    len += 17;
    /* encryption mode : */
    /* 0x01 : NONE */
    /* 0x02 : RSA */
    /* 0x03 : AES128 */
    buf[len++] = 0x01;

    return len;
}

int ft_pack_report(uint8_t *buf, ft_pack_t *rpt,int buf_len)
{
    int len;

    if (get_gb_report_version() == GB_VERSION_2025)
    {
        len = ft_pack_head_2025(rpt->type, 0xfe, buf);
    } else {
        len = ft_pack_head(rpt->type, 0xfe, buf);
    }
    
    /* data length */
    buf[len++] = rpt->len >> 8;
    buf[len++] = rpt->len;
    if((rpt->len +len) > buf_len || rpt->len <= 0)
    {
        return -1;
    }
    /* report data */
    memcpy(buf + len, rpt->data, rpt->len);
    len += rpt->len;
    /* check sum */
    buf[len] = ft_checksum(buf + 2, len - 2);

    return len + 1;
}

int can_sample_pack_head(int type, int dir, uint8_t *buf)
{
    int len = 0;

    buf[len++] = '#';
    buf[len++] = '#';
    buf[len++] = type;
    buf[len++] = dir;
    /* vin number */
    memcpy(buf + len, ft_vin, 17);
    len += 17;
    /* encryption mode : */
    /* 0x01 : NONE */
    /* 0x02 : RSA */
    /* 0x03 : AES128 */
    buf[len++] = 0x01;

    return len;
} 

int can_sample_checksum(uint8_t *data, int len)
{
    uint8_t cs = 0;

    while (len--)
    {
        cs ^= *data++;
    }

    return cs;
}

#define MIN_TIMEZONE_OFFSET -12  // 最小时区（UTC-12）
#define MAX_TIMEZONE_OFFSET  14  // 最大时区（UTC+14）

void convert_tm_to_utc(struct tm *local_tm, int timezone_offset) {
    if (!local_tm) return;
    
    // 限制时区范围
    if (timezone_offset < MIN_TIMEZONE_OFFSET || timezone_offset > MAX_TIMEZONE_OFFSET) {
        ERROR("timezone_offset error !!!");
        return;
    }

    // 计算本地时间戳
    time_t local_time = timegm(local_tm);
    log_e(LOG_FOTON, "local_time:%lld",local_time);
    if (local_time == -1) {
        ERROR("timegm failed");
        return;
    }

    // 计算 UTC 时间戳
    time_t utc_time = local_time - timezone_offset * 3600;
    log_e(LOG_FOTON, "utc_time:%lld",utc_time);
    // 将 UTC 时间戳转换回 tm 结构体，并写回 local_tm
    gmtime_r(&utc_time, local_tm);
}

static int inst_synctime_set(struct tm *settime)
{
    if(settime == NULL){
        ERROR("settime == NULL");
        return -1;
    }
    SYNCTIME synctime;

    convert_tm_to_utc(settime, 8);

    synctime.datetime.year = settime->tm_year +1900 ;
    synctime.datetime.mon = settime->tm_mon +1;
    synctime.datetime.mday = settime->tm_mday;
    synctime.datetime.hour = settime->tm_hour;
    synctime.datetime.min = settime->tm_min;
    synctime.datetime.sec = settime->tm_sec;

    strcpy(synctime.timesource,"tsp");
    return moduleSyncTime_set_synctime_state_call((uint8_t *)&synctime,sizeof(SYNCTIME)); 
}
// ????????,???????,???????(?????????????)
static uint8_t first_reported_flag = 0;
void ft_security_certificate_info_reported(ft_stat_t *state)//add pki 230608
{
    uint8_t sdkenable_st = 0;
    uint32_t sdk_ab_length = 1;
    if ( cfg_get_para(CFG_PKI_ENABLE,&sdkenable_st,&sdk_ab_length))
    {
        log_e(LOG_FOTON,"get PKI SDK enable fail");
    }

    int ret = 0;
    static uint64_t delay_time = 0;
    if( tm_get_time() >  delay_time + 5000)//5s延时
    {
        log_e(LOG_FOTON," 0A80(%d %d)",first_reported_flag,sdkenable_st);
        delay_time = tm_get_time();
        if((!first_reported_flag) && (sdkenable_st))
    {
        if(state->online && internal_sig_get_on() )
        {
            ret = ft_aebs_dwarn_0A80();
            if(ret != 0)
            {
                log_e(LOG_FOTON, "rebooting reported security certificate info failed!");
            }
            else
            {
                first_reported_flag = 1;
                    log_i(LOG_FOTON, "rebooting reported security certificate info successful! enable %d now %d",sdkenable_st);
                }
            }
        }
    }

}

#ifdef FOTON_BIGDATA
static int ft_bigdata_pack_report(uint8_t *buf, ft_bigdata_pack_t *rpt,int buf_len)
{
    int len;

    len = ft_pack_head(rpt->type, 0xfe, buf);		//FE代表应答?�识为命�?
    
    buf[len++] = rpt->len >> 8;
    buf[len++] = rpt->len;
    if( (rpt->len +len) > buf_len || rpt->len <= 0 )
    {
        return -1;
    }
    memcpy(buf + len, rpt->data, rpt->len);			//rpt->data为数据单�?
    len += rpt->len;
    buf[len] = ft_checksum(buf + 2, len - 2);
    return len + 1;
}
#endif
#ifdef FOTON_AEBS_DWARN
static int ft_aebs_dwarn_pack_report(uint8_t *buf, ft_aebs_dwarn_pack_t *rpt)
{
    if(rpt == NULL)
    {
        log_e(LOG_FOTON,"input rpt is NULL");
        return 0;
    }
    int len;
    len = ft_pack_head(rpt->type, rpt->dir, buf);	
    	
    buf[len++] = rpt->len >> 8;
    buf[len++] = rpt->len;
    memcpy(buf + len, rpt->data, rpt->len);	
    len += rpt->len;
    buf[len] = ft_checksum(buf + 2, len - 2);
    return len + 1;
}

static int ft_aeb_pack_report(uint8_t *buf, ft_aeb_pack_t *rpt)
{
    if(rpt == NULL)
    {
        log_e(LOG_FOTON,"input rpt is NULL");
        return 0;
    }
    int len;
    len = ft_pack_head(rpt->type, rpt->dir, buf);
    
    buf[len++] = rpt->len >> 8;
    buf[len++] = rpt->len;
    memcpy(buf + len, rpt->data, rpt->len);
    len += rpt->len;
    buf[len] = ft_checksum(buf + 2, len - 2);
    return len + 1;
}
#endif

#ifdef FOTON_DM1
static int ft_dm1_pack_report(uint8_t *buf, ft_dm1_pack_t *rpt)
{
    if(rpt == NULL)
    {
        log_e(LOG_FOTON,"input rpt is NULL");
        return 0;
    }
    int len;

    len = ft_pack_head(rpt->type, rpt->dir, buf);		
    
    buf[len++] = rpt->len >> 8;
    buf[len++] = rpt->len;
    memcpy(buf + len, rpt->data, rpt->len);	
    len += rpt->len;
    buf[len] = ft_checksum(buf + 2, len - 2);
    return len + 1;
}
#endif

#ifdef FOTON_AUTO_REG
static int ft_pack_regist(uint8_t *buf)
{
    RTCTIME time;
    int len = 0, i, plen, pos;

    tm_get_abstime(&time);

    /* header */
    pos = ft_pack_head(PROT_QUREY, 0x01, buf);
    
    /* jump length */
    len = pos + 2;
    /* time */
    buf[len++] = time.year - 2000;
    buf[len++] = time.mon;
    buf[len++] = time.mday;
    buf[len++] = time.hour;
    buf[len++] = time.min;
    buf[len++] = time.sec;

    buf[len++] = FT_NUM - FT_VIN - 0x01;

    for(i = FT_VIN; i < FT_NUM; i++)
    {
        switch(i)
        {
            case FT_VIN:                
                buf[len++] = FT_VIN;
                memcpy(buf + len, ft_vin, 17);
                len += 17;
                log_o(LOG_FOTON, " vin \t= %s", ft_vin);
                break;
            case FT_TID:
            {
                char data[8] = {0};
                unsigned int datalen = 7;

                cfg_get_eol_para(EOL_CFG_ITEM_FT_TID, data, &datalen);

                buf[len++] = FT_TID;
                memcpy(buf + len, data, 7);
                len += 7;
                log_o(LOG_FOTON, " tid \t= %s", data);
                break;
            }
            case FT_SIM:
            {
                char data[32] = {0};
                unsigned char sim[7] = {0};

                unsigned int datalen = 13;
                cfg_get_eol_para(EOL_CFG_ITEM_FT_SIM, data, &datalen);

                sim_str_to_bcd(&sim[0],7, &data[0], strlen(data));

                buf[len++] = FT_SIM;


                memcpy(buf + len, sim, 7);
                len +=  7;
                log_o(LOG_FOTON, " sim \t= %s", data);
                break;
            }
            case FT_DTN:
            {
                char data[30] = {0};
                unsigned int datalen = 29;
                
                cfg_get_eol_para(EOL_CFG_ITEM_FT_DTN, data, &datalen);
                
                buf[len++] = FT_DTN;
                memcpy(buf + len, data, 30);
                len += 30;
                log_o(LOG_FOTON, " dtn \t= %s", data);
                break;
            }
            case FT_ST:
            {
                ft_regist_parm_t status;

                #if 0
                status.can1 =  (dev_diag_get_can_status(CAN_BUS1) == 1)? 1:0;
                status.can2 = (dev_diag_get_can_status(CAN_BUS2) == 1)? 1:0; 
                status.location = (GPS_FIX == gps_get_fix_status())? 1:0; 
                status.wirecomm1 = (dev_diag_get_4G_status() == 1)? 1:0; 
                #else
                status.can1 =  1;
                status.can2 = 1; 
                status.location = (GPS_FIX == gps_get_fix_status())? 1:0; 
                status.wirecomm1 = 1; 
                #endif
                status.conn_stat = 1;
                status.tf_stat =0;
                status.reserve1 =0;
                status.reserve2 =0;

                buf[len++] = FT_ST;
                buf[len++] = status.parm>>8;
                buf[len++] = status.parm;
                log_o(LOG_FOTON, " status \t= %d",status.parm);
                break;
            }
            case FT_DEV_TYPE:
			{
				char data[11] = {0};
				unsigned int datalen = 10;

                cfg_get_eol_para(EOL_CFG_ITEM_FT_DEV_TYPE, data, &datalen);    

                buf[len++] = FT_DEV_TYPE;
                memcpy(buf + len, data, 6);
                len += 6;
                log_o(LOG_FOTON, " dev type = %s", data);
                break;
            }
            case FT_DEV_SN:
			{
				char data[14] = {0};
				unsigned int datalen = 13;
				cfg_get_eol_para(EOL_CFG_ITEM_FT_DEV_SN, data, &datalen);
				
                buf[len++] = FT_DEV_SN;
                memcpy(buf + len, data, 13);
                len += 13;
                log_o(LOG_FOTON, " dev sn \t= %s", data);
                break;
            }
            case FT_TYPE:
			{
				char type = 0;
				unsigned int datalen = sizeof(type);
				cfg_get_eol_para(EOL_CFG_ITEM_FT_TYPE, &type, &datalen);
				
                buf[len++] = FT_TYPE;
                buf[len++] = type;
                log_o(LOG_FOTON, " ft type \t= %d", ((int)type) & 0x0ff);
                break;
            }
            case FT_FN:
			{
				char data[15] = {0};
				unsigned int datalen = 14;
				cfg_get_eol_para(EOL_CFG_ITEM_PART_NUM, data, &datalen);

                buf[len++] = FT_FN;
                memcpy(buf + len, data, 13);
                len += 13;
                log_o(LOG_FOTON, " ft fn \t= %s", data);
                break;
            }
            case FT_ICCID:
            {
                unsigned char bcd[10] = {0};
                at_get_iccid(ft_iccid);
                str_to_bcd(bcd, ft_iccid, 20);

                buf[len++] = FT_ICCID;
                memcpy(buf + len, bcd, 10);
                len += 10;
                log_o(LOG_FOTON, " iccid \t= %s", ft_iccid);
                break;
            }
			
            case FT_PORT:
			{
				char port = 0;
				unsigned int datalen = sizeof(port);
				cfg_get_eol_para(EOL_CFG_ITEM_FT_PORT, &port, &datalen);
				
                buf[len++] = FT_PORT;
                buf[len++] = port;
                log_o(LOG_FOTON, " ft port \t= %d", ((int)port) & 0x0ff);
                break;
            }
            
            case GB1_TSP_STS:
            {
                uint8_t enable = 0;
                gb_get_enable(&enable);
                buf[len++] = GB1_TSP_STS;
                buf[len++] = enable;
                break;
            }
            case GB1_TSP_URLLEN:
            {
                char gb_url[256];
                memset(gb_url, 0, sizeof(gb_url));
                gb_get_url(gb_url);
                buf[len++] = GB1_TSP_URLLEN;
                buf[len++] = strlen(gb_url);
                break;
            }
            case GB1_TSP_URL:
            {
                char gb_url[256];
                memset(gb_url, 0, sizeof(gb_url));
                gb_get_url(gb_url);
                buf[len++] = GB1_TSP_URL;
                memcpy(buf + len, gb_url, strlen(gb_url));
                len += strlen(gb_url);
                break;
            }
            case GB1_PORT:
            {
                uint16_t gb_port = 0; //0xffff;
                gb_get_port(&gb_port);
                buf[len++] = GB1_PORT;
            	buf[len++] = gb_port>>8;
                buf[len++] = gb_port;
				log_i(LOG_FOTON, "gb_port = %d",gb_port);
                break;
            }
            case GB2_TSP_STS:
            {
                uint8_t enable = 0;
                nevlink0_get_enable(&enable);
                buf[len++] = GB2_TSP_STS;
                buf[len++] = enable;
                break;
            }
            case GB2_TSP_URLLEN:
            {
                char nevlink0_url[256];
                memset(nevlink0_url, 0, sizeof(nevlink0_url));
                nevlink0_get_url(nevlink0_url);
                buf[len++] = GB2_TSP_URLLEN;
                buf[len++] = strlen(nevlink0_url);
                break;
            }
            case GB2_TSP_URL:
            {
                char nevlink0_url[256];
                memset(nevlink0_url, 0, sizeof(nevlink0_url));
                nevlink0_get_url(nevlink0_url);
                buf[len++] = GB2_TSP_URL;
                memcpy(buf + len, nevlink0_url, strlen(nevlink0_url));
                len += strlen(nevlink0_url);
                break;
            }
            case GB2_PORT:
            {
                uint16_t nevlink0_port = 0;
                nevlink0_get_port(&nevlink0_port);
                buf[len++] = GB2_PORT;
                buf[len++] = nevlink0_port >> 8;
                buf[len++] = nevlink0_port;
				log_i(LOG_FOTON, "nevlink0_port = %d",nevlink0_port);
                break;
            }
            case GB3_TSP_STS:
            {
                uint8_t enable = 0;
                nevlink1_get_enable(&enable);
                buf[len++] = GB3_TSP_STS;
                buf[len++] = enable;
                break;
            }
            case GB3_TSP_URLLEN:
            {
                char nevlink1_url[256];
                memset(nevlink1_url, 0, sizeof(nevlink1_url));
                nevlink1_get_url(nevlink1_url);
                buf[len++] = GB3_TSP_URLLEN;
                buf[len++] = strlen(nevlink1_url);
                break;
            }
            case GB3_TSP_URL:
            {
                char nevlink1_url[256];
                memset(nevlink1_url, 0, sizeof(nevlink1_url));
                nevlink1_get_url(nevlink1_url);
                buf[len++] = GB3_TSP_URL;
                memcpy(buf + len, nevlink1_url, strlen(nevlink1_url));
                len += strlen(nevlink1_url);
                break;
            }
            case GB3_PORT:
            {
                uint16_t nevlink1_port = 0;
                nevlink1_get_port(&nevlink1_port);
                buf[len++] = GB3_PORT;
                buf[len++] = nevlink1_port >> 8;
                buf[len++] = nevlink1_port;
                break;
            }

            default:break;
        }
    }
    
    /* adjust length */
    plen = len - pos - 2;
    buf[pos++] = plen >> 8;
    buf[pos++] = plen;
    /* check sum */
    buf[len] = ft_checksum(buf + 2, len - 2);

    return len + 1;
}

#if 0
static int ft_pack_terinfo(uint8_t *buf)
{
    RTCTIME time;
    int len = 0, i, plen, pos;

    tm_get_abstime(&time);

    /* header */
    pos = ft_pack_head(PROT_QUREY, 0x01, buf);
    /* jump length */
    len = pos + 2;
    /* time */
    buf[len++] = time.year - 2000;
    buf[len++] = time.mon;
    buf[len++] = time.mday;
    buf[len++] = time.hour;
    buf[len++] = time.min;
    buf[len++] = time.sec;

    buf[len++] = 26;

    for(i = FT_VIN; i < FT_EXTENT_NUM; i++)
    {
        switch(i)
        {
            case FT_VIN:                
                buf[len++] = FT_VIN;
                memcpy(buf + len, ft_vin, 17);
                len += 17;
                break;
            case FT_TID:
			{
				char data[8] = {0};				
				unsigned int datalen = 7;				
				cfg_get_eol_para(EOL_CFG_ITEM_FT_TID, data, &datalen);
				
                buf[len++] = FT_TID;
                memcpy(buf + len, data, 7);
                len += 7;
                break;
            }
            case FT_SIM:
			{
				char data[32] = {0};
				unsigned char sim[7] = {0};
				
				unsigned int datalen = 13;
				cfg_get_eol_para(EOL_CFG_ITEM_FT_SIM, data, &datalen);

				sim_str_to_bcd(&sim[0],7, &data[0], strlen(data));

                buf[len++] = FT_SIM;
                memcpy(buf + len, sim, 7);
                len += 7;
                break;
            }
            case FT_DTN:
			{
				char data[30] = {0};				
				unsigned int datalen = 29;				
				cfg_get_eol_para(EOL_CFG_ITEM_FT_DTN, data, &datalen);
				
                buf[len++] = FT_DTN;
                memcpy(buf + len, data, 30);
                len += 30;
                break;
            }
            case FT_ST:
			{
				/*Li guang change*/
				ft_regist_parm_t status;
				status.can1 =  (dev_diag_get_can_status(CAN_BUS1) == 1)? 1:0;
   				status.can2 = (dev_diag_get_can_status(CAN_BUS2) == 1)? 1:0; 
				status.location = (GPS_FIX == gps_get_fix_status())? 1:0; 
    			status.wirecomm1 = (dev_diag_get_4G_status() == 1)? 1:0; 
				status.conn_stat = 1;
				status.tf_stat =0;
				status.reserve1 =0;
				status.reserve2 =0;
				
                buf[len++] = FT_ST;
            	buf[len++] = status.parm>>8;
                buf[len++] = status.parm;
				log_e(LOG_FOTON, "status = %d",status.parm);
                break;
            }
            case FT_DEV_TYPE:
			{
				char data[11] = {0};				
				unsigned int datalen = 10;				
				cfg_get_eol_para(EOL_CFG_ITEM_FT_DEV_TYPE, data, &datalen);
	
                buf[len++] = FT_DEV_TYPE;
                memcpy(buf + len, data, 6);
                len += 6;
                break;
            }
            case FT_DEV_SN:
			{
				char data[14] = {0};				
				unsigned int datalen = 13;				
				cfg_get_eol_para(EOL_CFG_ITEM_FT_DEV_SN, data, &datalen);
				
                buf[len++] = FT_DEV_SN;
                memcpy(buf + len, data, 13);
                len += 13;
                break;
            }
            case FT_TYPE:
			{
				char type = 0;				
				unsigned int datalen = sizeof(type);				
				cfg_get_eol_para(EOL_CFG_ITEM_FT_TYPE, &type, &datalen);
				
                buf[len++] = FT_TYPE;
                buf[len++] = type;
                break;
            }
            case FT_FN:
			{
				char data[15] = {0};				
				unsigned int datalen = 14;						
				cfg_get_eol_para(EOL_CFG_ITEM_PART_NUM, data, &datalen);

                buf[len++] = FT_FN;
                memcpy(buf + len, data, 13);
                len += 13;
                break;
            }
            case FT_ICCID:
            {	
				unsigned char bcd[10] = {0};
				
				at_get_iccid(ft_iccid);
				str_to_bcd(bcd, ft_iccid, 20);
				
                buf[len++] = FT_ICCID;
                memcpy(buf + len, bcd, 10);
                len += 10;
                break;
            }
			
            case FT_PORT:
			{
				char port = 0;				
				unsigned int datalen = sizeof(port);				
				cfg_get_eol_para(EOL_CFG_ITEM_FT_PORT, &port, &datalen);
				
                buf[len++] = FT_PORT;
                buf[len++] = port;				
                break;
            }

			#if 0
	/* mpu version ???:H4SA0204090005????????��?��?��??????��???? */
		    case FT_SW_VER:
			{
				  char version[64];
				  memset(version, 0, sizeof(version));
				  get_custcom_sw_ver((CUSTCOM_SW_VER*)version);
				  buf[len++] = FT_SW_VER;
				  memcpy(buf + len, version, strlen(version));
				  len += strlen(version);
				  break;
			}
		  /*????????��?��????????��?????????????H4HA0002180814??��*/
		    case FT_HW_VER:
			{
				  char version[64];
				  unsigned int length = 14; 
				  memset(version, 0, sizeof(version));
				  cfg_get_para(CFG_ITEM_FT_UDS_HW, version, &length);
				  buf[len++] = FT_HW_VER;
				  memcpy(buf + len, version, 14);
				  len += 14;
				  break;
			}
		  /*????????��?��?DBC????��㨦?????N???��???????????N=37??��,????????��?��?DBC????���*/
		    case FT_DBC_PATH:
			{
				  char fpath[256];
				  char dbc_name[256];
				  unsigned int fpath_len;
				  fpath_len = sizeof(fpath);
				  cfg_get_eol_para(EOL_CFG_ITEM_DBC_PATH, (void *)fpath, &fpath_len);
				  strcpy(dbc_name,(strchr(fpath,'c')+2));
				  buf[len++] = FT_DBC_PATH;
				  fpath_len = strlen(dbc_name);
				  buf[len++] = fpath_len;
				  memcpy(buf + len, dbc_name, fpath_len);
				  len += fpath_len;
				  break;
			}
		  /*T-BOX????????????(Intest????????????,sn???)��?????M???��??(??????8)*/
		    case FT_SN:  
			{
				  char sn[64];
				  unsigned int sn_len; 
				  sn_len = sizeof(sn);
				  memset(sn, 0, sizeof(sn_len));
				  cfg_get_eol_para(EOL_CFG_ITEM_SN_NUM, sn, &sn_len);
				  buf[len++] = FT_SN;
				  sn_len=strlen(sn);
				  buf[len++] = sn_len;
				  memcpy(buf+ len, sn, sn_len);
				  len += sn_len;

				  break;
			}

			case FT_PRO_MODE:
			{
				  char mode[64];
				  unsigned int mode_len; 
				  mode_len = sizeof(mode);
				  memset(mode, 0, sizeof(mode_len));
				  cfg_get_eol_para(EOL_CFG_ITEM_FT_DEV_TYPE, mode, &mode_len);
				  mode_len=strlen(mode);
				  buf[len++] = FT_PRO_MODE;
				  buf[len++] = mode_len;
				  memcpy(buf+ len, mode, mode_len);
				  len += mode_len;

				  break;
			}
		  /*����??��??��??��????*/
		    case FT_POWER:  
			{
				  uint32_t power;
				  buf[len++] = FT_POWER;
				  power = dev_get_power_voltage();
				  buf[len++] = power>>24;
				  buf[len++] = power>>16;
				  buf[len++] = power>>8;
				  buf[len++] = power;
				  break;
			}
		  /* ?��??��??��??????��???*/
		    case FT_CELL_CNT:
			{
				  uint32_t cell_cnt;
				  cell_cnt = ft_get_cell_cnt();
				  buf[len++] = FT_CELL_CNT;
				  buf[len++] = cell_cnt>>24;
				  buf[len++] = cell_cnt>>16;
				  buf[len++] = cell_cnt>>8;
				  buf[len++] = cell_cnt;
				  break;
			}
		  /* ??????��??????????��???*/
		    case FT_TEMP_CNT:
			{
				  uint32_t temp_cnt;
				  temp_cnt = ft_get_temp_cnt();
				  buf[len++] = FT_TEMP_CNT;
				  buf[len++] = temp_cnt>>24;
				  buf[len++] = temp_cnt>>16;
				  buf[len++] = temp_cnt>>8;
				  buf[len++] = temp_cnt;
				  break;
			}

		  /*????????��??????��??????????????��?????1??????��?????0?????????��????��*/
		    case FT_INNUFUNC:
			{
				  buf[len++] = FT_INNUFUNC;
				  buf[len++] = 1;
				  break;
			}
		  /*��????��??��??????��??????????????��?????1??????��?????0?????????��????��*/
		    case FT_AUTOREG:
			{
				  buf[len++] = FT_AUTOREG;
				  buf[len++] = 1;
				  break;
			}
		  /*???��?????��??????????????��?????1??????��?????0?????????��????��*/
		    case FT_HEART:
			{
				  buf[len++] = FT_HEART;
				  buf[len++] = 0;
				  break;
			}

		  /*��????��??��??????��???????��???��????????��???????��???��??????????��??????��?��?��???��?��????��????��??��???????��??????????��??��??????????��
		  ???1????????��???0???????????��??��*/
		   case FT_REG_RELY:
		   {
			 	int flag = 1;
				uint8_t vehi_type;
				unsigned char telno[16];
				unsigned int len1 = 0;
			  
	  			if (!strlen((const char*)ft_vin)|| 0 == memcmp(ft_vin, VIN_DEFAUTL, 17))
				{
				    log_i(LOG_FOTON, "ft vin is invalid ",ft_vin);
				    flag = 0;
				}

				len1 = sizeof(vehi_type);
				#ifdef FOTON_AUTO_REG
				cfg_get_eol_para(EOL_CFG_ITEM_FT_UDS_VEHICLE_TYPE, &vehi_type, &len1);
				#else
				 cfg_get_eol_para(CFG_ITEM_FT_UDS_VEHICLE_TYPE, &vehi_type, &len1);
				#endif
				if (0xff == vehi_type)
				{
				    log_i(LOG_FOTON,"vehicle is invalid ,vehi_type = %#X ",vehi_type);
				    flag = 0;
				}    

				memset(telno, 0, sizeof(telno));
				len1 = sizeof(telno);
				#ifdef FOTON_AUTO_REG
				cfg_get_eol_para(EOL_CFG_ITEM_FT_SIM,telno , &len1);
				#else
				cfg_get_eol_para(CFG_ITEM_FT_SIM,telno , &len1);
				#endif

				if (!strlen((const char *)telno))
				{
					log_i(LOG_FOTON,"TEL nomber is empty");
					flag = 0;
				}	
  
			   buf[len++] = FT_REG_RELY;
			   buf[len++] = flag;
			   break;
			}
		  /*��?������?��???????????????����???1???????����???0??????????����??��*/
		    case FT_SEC_LINK_F:
			{
				  char url[256];
				  uint16_t port;
				  uint32_t urllen = sizeof(url);
				  uint32_t portlen = sizeof(port);
				  cfg_get_para(CFG_ITEM_GB32960_URL, url,&urllen);
				  cfg_get_para(CFG_ITEM_GB32960_PORT, &port,&portlen);	  
				  buf[len++] = FT_SEC_LINK_F;
				  if(strlen(url)&&port)
					  buf[len++] = 1;
				  else
				  	  buf[len++] = 0;

				  break;
			}
		  /*��?������?��??url*/
		    case FT_SEC_LINK:
			{
				  char url[256];
				  uint16_t port;
				  uint32_t urllen = sizeof(url);
				  uint32_t portlen = sizeof(port);
				  cfg_get_para(CFG_ITEM_GB32960_URL, url, &urllen);
				  cfg_get_para(CFG_ITEM_GB32960_PORT, &port, &portlen);   
				  buf[len++] = FT_SEC_LINK;
				  buf[len++] = strlen(url);	  
				  memcpy(buf + len, url, strlen(url));
				  len += strlen(url);
				  buf[len++] = port>>8;
				  buf[len++] = port;
				  break;
			}

			case FT_VEHICLE_TYPE:
			{
				unsigned int length;
				unsigned char car_type;
				length = sizeof(car_type);
				cfg_get_eol_para(EOL_CFG_ITEM_FT_UDS_VEHICLE_TYPE, &car_type, &length);
				buf[len++] = FT_VEHICLE_TYPE;
				buf[len++] = car_type;
			}
				break;
			#endif
            default:
				break;
        }
    }
    
    /* adjust length */
    plen = len - pos - 2;
    buf[pos++] = plen >> 8;
    buf[pos++] = plen;
    /* check sum */
    buf[len] = ft_checksum(buf + 2, len - 2);

    return len + 1;
}
#endif

#endif

static int ft_pack_caltime(uint8_t *buf)
{
    
        RTCTIME time;
        int len = 0, plen, pos;
    
        tm_get_abstime(&time);

        if (get_gb_report_version() == GB_VERSION_2025)
        {
            pos = ft_pack_head_2025(PROT_CALTIME, 0xFE, buf);	
        } else {
            pos = ft_pack_head(PROT_CALTIME, 0xFE, buf);
        }
        
        /* jump length */
        len = pos + 2;
        /* time */
        buf[len++] = time.year - 2000;
        buf[len++] = time.mon;
        buf[len++] = time.mday;
        buf[len++] = time.hour;
        buf[len++] = time.min;
        buf[len++] = time.sec;
            
        /* adjust length */
        plen = len - pos - 2;
        buf[pos++] = plen >> 8;
        buf[pos++] = plen;
        /* check sum */
        buf[len] = ft_checksum(buf + 2, len - 2);
    
        return len + 1;
}

#ifdef FOTON_AUTO_REG
static int ft_pack_reg_query(uint8_t *buf)
{
    
        RTCTIME time;
        int len = 0, plen, pos;
    
        tm_get_abstime(&time);

        /* header */
        pos = ft_pack_head(PROT_REGIST_QUERY, 0xFE, buf);
        
        /* jump length */
        len = pos + 2;
        /* time */
        buf[len++] = time.year - 2000;
        buf[len++] = time.mon;
        buf[len++] = time.mday;
        buf[len++] = time.hour;
        buf[len++] = time.min;
        buf[len++] = time.sec;
    
        buf[len++] = 0x01;
        buf[len++] = 0x8F;
        
        /* adjust length */
        plen = len - pos - 2;
        buf[pos++] = plen >> 8;
        buf[pos++] = plen;
        /* check sum */
        buf[len] = ft_checksum(buf + 2, len - 2);
    
        return len + 1;
}
#endif
static int ft_pack_login(uint8_t *buf)
{
    RTCTIME time;
    int len = 0, plen, pos;


    tm_get_abstime(&time);

    if (ft_regdate != time.mon * 100 + time.mday)
    {
        uint32_t reginf;

        ft_regdate  = time.mon * 100 + time.mday;
        ft_regseq   = 1;
        reginf      = (ft_regdate << 16) + ft_regseq;
        rds_update_once(RDS_FOTON_REGSEQ, (unsigned char *)&reginf, sizeof(reginf));
    }

    /* header */
    if (get_gb_report_version() == GB_VERSION_2025)
    {
        pos = ft_pack_head_2025(PROT_LOGIN, 0xfe, buf);
    } else {
        pos = ft_pack_head(PROT_LOGIN, 0xfe, buf);
    }
    /* jump length */
    len = pos + 2;
    /* time */
    buf[len++] = time.year - 2000;
    buf[len++] = time.mon;
    buf[len++] = time.mday;
    buf[len++] = time.hour;
    buf[len++] = time.min;
    buf[len++] = time.sec;
    buf[len++] = ft_regseq >> 8;
    buf[len++] = ft_regseq;

    /* iccid */
    at_get_iccid(ft_iccid);
    memcpy(buf + len, ft_iccid, 20);
    len += 20;

    if (get_gb_report_version() == GB_VERSION_2025)
    {
        int i,j;
        /* 电池管理系统数  */
        uint8_t batt_sysnum = ft_get_batt_system_cnt();
        buf[len++] = batt_sysnum;
        /* 电池管理系统对应动力蓄电池包个数 */
        for (i = 0; i < batt_sysnum; i++) {
            buf[len++] = ft_get_batt_pack_cnt(i+1);//电池管理系统序号从1开始
        }
        /* 动力蓄电池包编码 */
        uint8_t ft_battcode[24] = {0};
        for (i = 0; i < batt_sysnum; i++) {
            uint8_t packcnt = ft_get_batt_pack_cnt(i+1);//电池管理系统序号从1开始
            for (j = 0; j < packcnt; j++) {
                uint8_t ret = ft_get_batt_code(i+1,j+1,ft_battcode);
                if (ret < 0xff) {
                    log_e(LOG_FOTON, "get batt code error(%d %d %x)",i+1,j+1,ret);
                    memset(ft_battcode,0x0,sizeof(ft_battcode));
                } 
                memcpy(buf + len, ft_battcode, 24);
                len += 24;
            }
            
        }
    } else {
        int tmp;
        /* support only one battery  */
        buf[len++] = 1;
        /* battery code */
        tmp = strlen(ft_battcode);
        buf[len++] = tmp;
        memcpy(buf + len, ft_battcode, tmp);
        len += tmp;
    }

    /* adjust length */
    plen = len - pos - 2;
    buf[pos++] = plen >> 8;
    buf[pos++] = plen;
    /* check sum */
    buf[len] = ft_checksum(buf + 2, len - 2);

    return len + 1;
}

static int ft_pack_logout(uint8_t *buf)
{
    RTCTIME time;
    int len = 0, tmp;

    tmp = ft_regseq == 1 ? 65531 : ft_regseq - 1;
    tm_get_abstime(&time);

    if (get_gb_report_version() == GB_VERSION_2025)
    {
        len = ft_pack_head_2025(PROT_LOGOUT, 0xfe, buf);
    } else {
        len = ft_pack_head(PROT_LOGOUT, 0xfe, buf);
    }
    /* length */
    buf[len++] = 0;
    buf[len++] = 8;
    /* time */
    buf[len++] = time.year - 2000;
    buf[len++] = time.mon;
    buf[len++] = time.mday;
    buf[len++] = time.hour;
    buf[len++] = time.min;
    buf[len++] = time.sec;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;
    buf[len]   = ft_checksum(buf + 2, len - 2);

    return len + 1;
}

static int ft_handle_query(ft_stat_t *state, uint8_t *data, int len)
{
    int slen, ulen, res;
    uint8_t sdata[1024], *plen;
    int gb_url_len_flag = 0, nevlink0_url_len_flag = 0, nevlink1_url_len_flag = 0;
    
    //int      ret = 0;
    //uint32_t cfglen;
    //uint16_t curPort;
    //char     curUrl[256] = {0};
    //char     link1Switch = 0;
    //char     link2Switch = 0;
    //char     link3Switch = 0;
    
    if (len < 7)
    {
        return 0;
    }
    memset(sdata, 0, sizeof(sdata));
//    slen = ft_pack_head(PROT_REGIST_QUERY, 0x01, sdata);
    if (get_gb_report_version() == GB_VERSION_2025)
    {
        slen = ft_pack_head_2025(PROT_QUREY, 0x01, sdata);  
    } else {
        slen = ft_pack_head(PROT_QUREY, 0x01, sdata);  
    }
    plen = sdata + slen;
    slen += 2;
    memcpy(sdata + slen, data, 6);
    data += 6;
    slen += 6;

    if (*data == 0 || *data > 252 || *data != len - 7)
    {
        sdata[slen++] = 0xff;
    }
    else
    {
        uint8_t *pcnt = sdata + slen++;
        int incnt, outcnt;

        for (incnt = *data++, outcnt = 0; incnt > 0; incnt--, outcnt++)
        {
            int tmpint, para = *data++;
            //unsigned char version[64];

            if(para != 0x8D && para != 0x92 && para != 0x96)
                sdata[slen++] = para;

            switch (para)
            {
                /* local storage period */
                case 0x01:
                    tmpint = ft_data_get_intv();
                /* warnning report period */
                    sdata[slen++] = tmpint >> 8;
                    sdata[slen++] = tmpint;
                    break;

                /* normal report period */
                case 0x02:
                    tmpint = ft_data_get_intv();
                    if (get_gb_report_version() == GB_VERSION_2025)
                    {
                        sdata[slen++] = tmpint;
                    } else {
                        sdata[slen++] = tmpint >> 8;
                        sdata[slen++] = tmpint;
                    }    

                    break;
                case 0x03://出现报警时,信息上报时间周期,有效值范围:0~1(表示0s~1s)
                    tmpint = 1;
                    if (get_gb_report_version() == GB_VERSION_2025)
                    {
                        sdata[slen++] = tmpint;
                    } else {
                        sdata[slen++] = tmpint >> 8;
                        sdata[slen++] = tmpint;
                    }
                    break;

                /* server address length */
                case 0x04:
                    sdata[slen++] = strlen(ft_addr.url);
                    break;

                /* server address */
                case 0x05:
                    tmpint = strlen(ft_addr.url);
                    memcpy(sdata + slen, ft_addr.url, tmpint);
                    slen += tmpint;
                    break;

                /* server port */
                case 0x06:
                    sdata[slen++] = ft_addr.port >> 8;
                    sdata[slen++] = ft_addr.port;
                    break;

                /* OEM string */
                case 0x07:
                    {
                    	unsigned int length = 14;
                    	char ftzk_hw[14] = {0};
                    	cfg_get_para(CFG_ITEM_FTZK_HW_VERSION,(void *)ftzk_hw,  &length);
                        memcpy(sdata + slen, ftzk_hw, strlen(ftzk_hw));
                        slen += strlen(ftzk_hw);
                        break;
                    }

                case 0x08:
                    {
                        //unsigned char ver[5];
                        //ft_get_tbox_ver(ver, sizeof(ver));
                        unsigned int length = 14;
                        char ftzk_sw[14] = {0}; 
                    	cfg_get_para(CFG_ITEM_FTZK_SW_VERSION,(void *)ftzk_sw, &length);
                        memcpy(sdata + slen, ftzk_sw, strlen(ftzk_sw));
                        slen += strlen(ftzk_sw);
                        break;
                    }

                /* heart beat period */
                case 0x09:
                    sdata[slen++] = ft_hbintv;
                    break;

                /* terminal timeout */
                case 0x0a:
                    sdata[slen++] = 0;
                    sdata[slen++] = 10;
                    break;

                /* server timeout */
                case 0x0b:
                    sdata[slen++] = ft_timeout >> 8;
                    sdata[slen++] = ft_timeout;
                    break;

                /* relogin period */
                case 0x0c:
                    sdata[slen++] = ft_regintv;
                    break;

                /* not used */
                
				case 0x0e:
				break;

				case 0x0f:
					sdata[slen++] = 0;
                case 0x0d:								
                case 0x10:
                    sdata[slen++] = 0;
                    break;

                /* VIN */
                case FT_VIN:
                    memcpy(sdata + slen, ft_vin, 17);
                    slen += 17;
                    break;
                    
                case FT_TID:
           			{
					    char ft_tid[64];
						unsigned int length; 
						length = sizeof(ft_tid);
						memset(ft_tid, 0, sizeof(ft_tid));
                        #ifdef FOTON_AUTO_REG
                        cfg_get_eol_para(EOL_CFG_ITEM_FT_TID, ft_tid, &length);    
                        #else
                        cfg_get_para(CFG_ITEM_FT_TID, ft_tid, &length);
                        #endif
						
						memcpy(sdata + slen, ft_tid, 7);
						slen += 7;

						break;
					}

                    break;

                case FT_SIM:
				{
					char data[32] = {0};
					unsigned char sim[7] = {0};
					
					unsigned int datalen = 13;
					#ifdef FOTON_AUTO_REG
					cfg_get_eol_para(EOL_CFG_ITEM_FT_SIM, data, &datalen);
					#else
					cfg_get_para(CFG_ITEM_FT_SIM, data, &datalen);
	                #endif
					sim_str_to_bcd(&sim[0],7, &data[0], strlen(data));		
	                memcpy(sdata + slen, sim, 7);
	                slen += 7;
	                break;
	            }

                case FT_DTN:
                 	 {
					    char ft_dtn[64];
						unsigned int length; 
						length = sizeof(ft_dtn);
						memset(ft_dtn, 0, sizeof(ft_dtn));
                        #ifdef FOTON_AUTO_REG
                        cfg_get_eol_para(EOL_CFG_ITEM_FT_DTN, ft_dtn, &length);
                        #else
                        cfg_get_para(CFG_ITEM_FT_DTN, ft_dtn, &length);
                        #endif
						memcpy(sdata + slen, ft_dtn, 30);
						slen += 30;

						break;
					}
                case FT_ST:
					{
						#if 0
						/*Li guang change*/
						ft_regist_parm_t status;
						char str_status[32] = {0};
						memset(&status,0,sizeof(status));
						status.can1 =  (dev_diag_get_can_status(CAN_BUS1) == 1)? 1:0;
						status.can2 = (dev_diag_get_can_status(CAN_BUS2) == 1)? 1:0; 
						status.location = (GPS_FIX == gps_get_fix_status())? 1:0; 
						status.wirecomm1 = (dev_diag_get_4G_status() == 1)? 1:0; 
						status.conn_stat = 1;
						status.tf_stat =0;
						status.reserve1 =0;
						status.reserve2 =0;

						//itoa(status.parm,str_status,10);
						sprintf(str_status,"%d",status.parm);
						//log_i(LOG_FOTON,"status.parm:%d,status.wirecomm1 =%d,status.can1 =%d,status.can2 =%d",status.parm,status.wirecomm1 ,status.can1,status.can2  );
                  
						
						memcpy(sdata + slen, str_status, strlen(str_status));
						slen += 2;
						#endif
						sdata[slen++] = 0;
						sdata[slen++] = 0;
						
						break;
					}
				/*��???��???????*/
				case FT_DEV_TYPE:
                    {
					    char dev_type[64];
						unsigned int length; 
						length = sizeof(dev_type);
						memset(dev_type, 0, sizeof(dev_type));
                        #ifdef FOTON_AUTO_REG
                        cfg_get_eol_para(EOL_CFG_ITEM_FT_DEV_TYPE, dev_type, &length);
                        #else
                        cfg_get_para(CFG_ITEM_FT_DEV_TYPE, dev_type, &length);
                        #endif
						
						memcpy(sdata + slen, dev_type, 6);
						slen += 6;

						break;
					}
				case FT_DEV_SN:
                    {
					    char dev_sn[64];
						unsigned int length; 
						length = sizeof(dev_sn);
						memset(dev_sn, 0, sizeof(dev_sn));
                        #ifdef FOTON_AUTO_REG
                        cfg_get_eol_para(EOL_CFG_ITEM_FT_DEV_SN, dev_sn, &length);
                        #else
                        cfg_get_para(CFG_ITEM_FT_DEV_SN, dev_sn, &length);
                        #endif
						
						memcpy(sdata + slen, dev_sn, 13);
						slen += 13;

						break;
					}
				case FT_TYPE:
					{
						char type = 0;				
						unsigned int datalen = sizeof(type);	
                        #ifdef FOTON_AUTO_REG
                        cfg_get_eol_para(EOL_CFG_ITEM_FT_TYPE, &type, &datalen);
                        #else
                        cfg_get_para(CFG_ITEM_FT_TYPE, &type, &datalen);    
                        #endif
										
						sdata[slen++] = type;
						break;
					}
				case FT_FN:
					{
					    char part_num[64];
						unsigned int length; 
						length = sizeof(part_num);
						memset(part_num, 0, sizeof(part_num));
                        #ifdef FOTON_AUTO_REG
                        cfg_get_eol_para(EOL_CFG_ITEM_PART_NUM, part_num, &length);
                        #else
                        cfg_get_para(CFG_ITEM_PART_NUM, part_num, &length);
                        #endif
						
						memcpy(sdata + slen, part_num, 13);
						slen += 13;

						break;
					}
				case FT_ICCID:
					{	
						unsigned char bcd[10] = {0};
						char       iccid[21] ={"0"};
						at_get_iccid(iccid);
						str_to_bcd(bcd, iccid, 20);
		          
		                memcpy(sdata + slen, bcd, 10);
		                slen += 10;
		                break;
		            }

				case FT_PORT:
                   {
  						char port = 0;				
	  					unsigned int datalen = sizeof(port);	
                        #ifdef FOTON_AUTO_REG
                        cfg_get_eol_para(EOL_CFG_ITEM_FT_PORT, &port, &datalen);
                        #else
                        cfg_get_para(CFG_ITEM_FT_PORT, &port, &datalen);
                        #endif
	  					              
	  	                sdata[slen++] = port;				
	  	                break;
 	               }

                case 0x8B:
                    {
                        uint8_t enable = 0;
                        gb_get_enable(&enable);
                        if(enable == 0 || enable == 1)
                        {
                            sdata[slen++] = enable;
                        }
                        else
                        {
                            sdata[slen++] = 0;
                        }
                    }
					break;
				case 0x8C:
				    {
                        char gb_url[256];
                        memset(gb_url, 0, sizeof(gb_url));
                        gb_get_url(gb_url);
                        gb_url_len_flag = 1;
                        sdata[slen++] = strlen(gb_url);
                    }
					break;
				case 0x8D:
                    {
                        char gb_url[256];
                        memset(gb_url, 0, sizeof(gb_url));
                        gb_get_url(gb_url);
                        if(!gb_url_len_flag)
                        {
                            sdata[slen++] = 0x8C;
                            sdata[slen++] = strlen(gb_url);
                            outcnt++;
                        }
                        sdata[slen++] = 0x8D;
                        memcpy(sdata + slen, gb_url, strlen(gb_url));
                        slen += strlen(gb_url);
                    }
					break;
				case 0x8E:
					{
                        uint16_t gb_port = 0xffff;
                        gb_get_port(&gb_port);
                        if(gb_port < 0 || gb_port > 65531)
                        {
                            gb_port = 0xffff;
                        }
                        sdata[slen++] = gb_port >> 8;
                        sdata[slen++] = gb_port & 0xff;
                    }
					break;

			    case 0x90:
                    {
                        uint8_t enable = 0;
                        nevlink0_get_enable(&enable);
                        if(enable == 0 || enable == 1)
                        {
                            sdata[slen++] = enable;
                        }
                        else
                        {
                            sdata[slen++] = 0;
                        }
                    }
					break;
				case 0x91:
				    {
                        char nevlink0_url[256];
                        memset(nevlink0_url, 0, sizeof(nevlink0_url));
                        nevlink0_get_url(nevlink0_url);
                        nevlink0_url_len_flag = 1;
                        sdata[slen++] = strlen(nevlink0_url);
				    }
					break;
				case 0x92:
                    {
                        char nevlink0_url[256];
                        memset(nevlink0_url, 0, sizeof(nevlink0_url));
                        nevlink0_get_url(nevlink0_url);
                        if(!nevlink0_url_len_flag)
                        {
                            sdata[slen++] = 0x91;
                            sdata[slen++] = strlen(nevlink0_url);
                            outcnt++;
                        }
                        sdata[slen++] = 0x92;
                        memcpy(sdata + slen, nevlink0_url, strlen(nevlink0_url));
                        slen += strlen(nevlink0_url);
                    }
					break;
				case 0x93:
					{
                        uint16_t nevlink0_port = 0xffff;
                        nevlink0_get_port(&nevlink0_port);
                        if(nevlink0_port < 0 || nevlink0_port > 65531)
                        {
                            nevlink0_port = 0xffff;
                        }
                        sdata[slen++] = nevlink0_port >> 8;
                        sdata[slen++] = nevlink0_port & 0xff;
					}
					break;

			    case 0x94:
                    {
                        uint8_t enable = 0;
                        nevlink1_get_enable(&enable);
                        if(enable == 0 || enable == 1)
                        {
                            sdata[slen++] = enable;
                        }
                        else
                        {
                            sdata[slen++] = 0;
                        }
                    }
					break;
				case 0x95:
				    {
                        char nevlink1_url[256];
                        memset(nevlink1_url, 0, sizeof(nevlink1_url));
                        nevlink1_get_url(nevlink1_url);
                        nevlink1_url_len_flag = 1;
                        sdata[slen++] = strlen(nevlink1_url);
				    }
					break;
				case 0x96:
                    {
                        char nevlink1_url[256];
                        memset(nevlink1_url, 0, sizeof(nevlink1_url));
                        nevlink1_get_url(nevlink1_url);
                        if(!nevlink1_url_len_flag)
                        {
                            sdata[slen++] = 0x95;
                            sdata[slen++] = strlen(nevlink1_url);
                            outcnt++;
                        }
                        sdata[slen++] = 0x96;
                        memcpy(sdata + slen, nevlink1_url, strlen(nevlink1_url));
                        slen += strlen(nevlink1_url);
                    }
					break;
				case 0x97:
					{
                        uint16_t nevlink1_port = 0xffff;
                        nevlink1_get_port(&nevlink1_port);
                        if(nevlink1_port < 0 || nevlink1_port > 65531)
                        {
                            nevlink1_port = 0xffff;
                        }
                        sdata[slen++] = nevlink1_port >> 8;
                        sdata[slen++] = nevlink1_port & 0xff;
					}
					break;
					
				#if 0
                /* mpu version ???:H4SA0204090005????????��?��?��??????��???? */
                case FT_SW_VER:
                    {
						char version[64];
						memset(version, 0, sizeof(version));
						get_custcom_sw_ver((CUSTCOM_SW_VER*)version);
						memcpy(sdata + slen, version, strlen(version));
                        slen += strlen(version);
                        break;
                    }
	            case FT_HW_VER:
                    {
						char version[64];
						unsigned int length = 14; 
						memset(version, 0, sizeof(version));
						cfg_get_para(CFG_ITEM_FT_UDS_HW, version, &length);
						memcpy(sdata + slen, version, 14);
                        slen += 14;
                        break;
                    }
	            case FT_DBC_PATH:
	                {
						char fpath[256];
						char dbc_name[256];
						unsigned int length;
						length = sizeof(fpath);
                        #ifdef FOTON_AUTO_REG
                        cfg_get_eol_para(EOL_CFG_ITEM_DBC_PATH, (void *)fpath, &length);
                        #else
                        cfg_get_para(CFG_ITEM_DBC_PATH, (void *)fpath, &length);
                        #endif
						
						strcpy(dbc_name,(strchr(fpath,'c')+2));
						length = strlen(dbc_name);
						sdata[slen++] = length;
						memcpy(sdata + slen, dbc_name, length);
						slen += length;
	                    break;
	                }
	            case FT_SN:  
	                {
						char sn[64];
						unsigned int length; 
						length = sizeof(sn);
						memset(sn, 0, sizeof(sn));
                        #ifdef FOTON_AUTO_REG
                        cfg_get_eol_para(EOL_CFG_ITEM_SN_NUM, sn, &length);    
                        #else
                        cfg_get_para(CFG_ITEM_SN_NUM, sn, &length);
                        #endif
                      
						length = strlen(sn);
						sdata[slen++] = length;
						memcpy(sdata + slen, sn, length);
						slen += length;

	                    break;
	                }

				case FT_PRO_MODE:
				{
					  char mode[64];
					  unsigned int mode_len; 
					  mode_len = sizeof(mode);
					  memset(mode, 0, sizeof(mode_len));
                      #ifdef FOTON_AUTO_REG
					  cfg_get_eol_para(EOL_CFG_ITEM_FT_DEV_TYPE, mode, &mode_len);
                      #else
                      cfg_get_para(CFG_ITEM_FT_DEV_TYPE, mode, &mode_len);  
                      #endif
                      mode_len=strlen(mode);
					  sdata[len++] = mode_len;
					  memcpy(sdata+ len, mode, mode_len);
					  len += mode_len;

					  break;
				}
			
				
	            case FT_POWER:	
	                {
						uint32_t power;
						power = dev_get_power_voltage();
						sdata[slen++] = power>>24;
						sdata[slen++] = power>>16;
						sdata[slen++] = power>>8;
						sdata[slen++] = power;
	                    break;
	                }
				
	            case FT_CELL_CNT:
	                {
					 	uint32_t cell_cnt;
						cell_cnt = ft_get_cell_cnt();
					 	
						sdata[slen++] = cell_cnt>>24;
						sdata[slen++] = cell_cnt>>16;
						sdata[slen++] = cell_cnt>>8;
						sdata[slen++] = cell_cnt;
	                    break;
	                }
				
	            case FT_TEMP_CNT:
	                {
					 	uint32_t temp_cnt;
						temp_cnt = ft_get_temp_cnt();
					 	
						sdata[slen++] = temp_cnt>>24;
						sdata[slen++] = temp_cnt>>16;
						sdata[slen++] = temp_cnt>>8;
						sdata[slen++] = temp_cnt;
	                    break;
	                }

	            case FT_INNUFUNC:
	                {
						sdata[slen++] = 1;
	                    break;
	                }
	            case FT_AUTOREG:
	                {
						sdata[slen++] = 1;
	                    break;
	                }
	            case FT_HEART:
	                {
						sdata[slen++] = 0;
	                    break;
	                }

	            case FT_REG_RELY:
	                {
						uint8_t vehi_type;
						unsigned char telno[16];
						unsigned int length = 0;
						int flag = 1;
					  
					  	if (!strlen((const char*)ft_vin)|| 0 == memcmp(ft_vin, VIN_DEFAUTL, 17))
						{
						    log_i(LOG_FOTON, "ft vin is invalid ",ft_vin);
						    flag = 0;
						}

						length = sizeof(vehi_type);
						#ifdef FOTON_AUTO_REG
						cfg_get_eol_para(EOL_CFG_ITEM_FT_UDS_VEHICLE_TYPE, &vehi_type, &length);
						#else
						 cfg_get_para(CFG_ITEM_FT_UDS_VEHICLE_TYPE, &vehi_type, &length);
						#endif
						if (0xff == vehi_type)
						{
						    log_i(LOG_FOTON,"vehicle is invalid ,vehi_type = %#X ",vehi_type);
						    flag = 0;
						}    

						memset(telno, 0, sizeof(telno));
						length = sizeof(telno);
						#ifdef FOTON_AUTO_REG
						cfg_get_eol_para(EOL_CFG_ITEM_FT_SIM,telno , &length);
						#else
						cfg_get_para(CFG_ITEM_FT_SIM,telno , &length);
						#endif

						if (!strlen((const char *)telno))
						{
							log_i(LOG_FOTON,"TEL nomber is empty");
							flag = 0;
						}	
						sdata[slen++] = flag;
	                    break;
	                }
	            case FT_SEC_LINK_F:
	                {
						char url[256];
						uint16_t port;
						uint32_t urllen = sizeof(url);
						uint32_t portlen = sizeof(port);
						cfg_get_para(CFG_ITEM_GB32960_URL, url,&urllen);
						cfg_get_para(CFG_ITEM_GB32960_PORT, &port,&portlen);	
						if(strlen(url)&&port)
							sdata[slen++] = 1;
						else
							sdata[slen++] = 0;
	                    break;
	                }
	            case FT_SEC_LINK:
	                {
						char url[256];
						uint16_t port;
						uint32_t urllen = sizeof(url);
						uint32_t portlen = sizeof(port);
						cfg_get_para(CFG_ITEM_GB32960_URL, url, &urllen);
						cfg_get_para(CFG_ITEM_GB32960_PORT, &port, &portlen);	
						sdata[slen++] = strlen(url);	
						memcpy(sdata + slen, url, strlen(url));
						slen += strlen(url);
						sdata[slen++] = port>>8;
						sdata[slen++] = port;
	                    break;
	                }
				#endif

                default:
                    slen--;
                    outcnt--;
                    break;
            }
        }

        *pcnt = outcnt;
    }

    ulen = slen - 24;
    *plen++ = ulen >> 8;
    *plen++ = ulen;

    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;
    pthread_mutex_lock(&send_mutex);
    res = sock_send_ext(state->socket, sdata, slen, NULL);
    protocol_dump(LOG_FOTON, "FOTON.query", sdata, slen, 1);

    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        ft_reset(state);
        pthread_mutex_unlock(&send_mutex);
        return -1;
    }

    if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
    pthread_mutex_unlock(&send_mutex);
    return 0;
}



static int ft_check_setup(uint8_t *data, int len)
{
    int cnt, dlen = 0;
    uint32_t tmpint, urllen = 256, curllen = 256,gburllen = 256;

    for (cnt = *data++, len--; len > 0 && cnt > 0; cnt--, len -= dlen, data += dlen)
    {
        switch (*data)
        {
            /* local storage period */
            case 0x01:
                dlen = 3;
                break;
            /* warnning report period */
            case 0x03:
                if (get_gb_report_version() == GB_VERSION_2025)
                {
                    tmpint = data[1];
                    dlen = 2;
                    if (tmpint != 0 || tmpint != 1)
                    {
                        return -1;
                    }
                } else {
                    dlen = 3;
                }           
                break;
            /* server port */
            case 0x06:

            /* common server port */
            case 0x0f:

            /*GB32960 server port */
            case 0x8E:
            case 0x93:
            case 0x97:
            /* terminal timeout */
            case 0x0a:
                dlen = 3;
                break;

            /* normal report period */
            case 0x02:
                if (get_gb_report_version() == GB_VERSION_2025)
                {
                    tmpint = data[1];
                    dlen = 2;
                    if (tmpint < 1 || tmpint > 30)
                    {
                        return -1;
                    }
                } else {
                    tmpint = ((uint32_t)data[1] << 8) + data[2];
                    dlen = 3;
                    if (tmpint < 1 || tmpint > 600)
                    {
                        return -1;
                    }
                }
                break;
            /* server timeout */
            case 0x0b:
                tmpint = ((uint32_t)data[1] << 8) + data[2];

                if (tmpint < 1 || tmpint > 600)
                {
                    return -1;
                }

                dlen = 3;
                break;

            /* server address length */
            case 0x04:
                urllen = data[1];
                dlen = 2;
                break;

            /* server address */
            case 0x05:
                if (urllen > 255)
                {
                    return -1;
                }

                dlen = urllen + 1;
                break;

            /* heart beat period */
            case 0x09:

            /* relogin period */
            case 0x0c:
                if (data[1] < 1 || data[1] > 240)
                {
                    return -1;
                }

                dlen = 2;
                break;

            /* common server address length */
            case 0x0d:
                curllen = data[1];
                dlen = 2;
                break;

            /* common server address */
            case 0x0e:
                if (curllen > 255)
                {
                    return -1;
                }

                dlen = curllen + 1;
                break;

            case 0x10:
                #if 1
            /* log storage */
            case 0x8B:
            case 0x90:
            case 0x94:
                dlen = 2;
                break;
                #endif

            /* VIN */
            case 0x80:
                dlen = 18;
                break;
            case 0x81:
                dlen = 8;
                break;
            case 0x82:
                dlen = 8;
                break;
            case 0x83:
                dlen = 31;
                break;
            case 0x84:
                dlen = 3;
                break;
            case 0x85:
                dlen = 7;
                break;
            case 0x86:
                dlen = 14;
                break;
            case 0x87:
                dlen = 2;
                break;
            case 0x88:
                dlen = 14;
                break;
            case 0x89:
                dlen = 11;
                break;
            case 0x8A:
                dlen = 2;
                break;
            /*GB32960 server address length */
            case 0x8C:
            case 0x91:
            case 0x95:
                gburllen = data[1];
                dlen = 2;
                break;

            /*GB32960 server address */
            case 0x8D:
            case 0x92:
            case 0x96:
                if (gburllen > 255)
                {
                    return -1;
                }

                dlen = gburllen + 1;
                break;

            /*can sample type*/
            case 0xA0:
                dlen = 2;
                break;

            /*can sample channel*/
            case 0xA1:
                dlen = 2;
                break;

            /*can sample id number*/
            case 0xA2:
                {
#if 0
                    id_num = data[1];
                    if(id_num > 250)
                    {
                        return -1;
                    }
#endif
                    dlen = 2;
                }
                break;

            /*can sample id number*/
            case 0xA3:
                dlen = 5;
                break;

            /*can sample count each id number*/
            case 0xA4:
                dlen = 2;
                break;

            /*can sample total time*/
            case 0xA5:
                dlen = 2;
                break;
                
            default:
                return -1;

        }
    }

    return (cnt != 0 || len != 0);
}
static int bcd_to_str(char *str,unsigned char *BCD,int BCD_length)
{
  if(BCD==0 || BCD_length==0)
      return -1;
  int i,j;
  for(i=0,j=0;i<BCD_length;i++,j+=2)
  {
    str[j]= (BCD[i]>>4) +'0';
    str[j+1] = (BCD[i]&0x0F) +'0'; 
  }
  str[j]='\0';
  return 0;
}


static int ft_handle_setup(ft_stat_t *state, uint8_t *data, int len)
{
    int slen, res, ulen;
    uint8_t sdata[64];
    uint8_t can_sample_flag=0,can_sample_type=0,can_sample_channel=0,can_sample_id_num=0;
    uint8_t can_sample_id_index=0,i;
    uint32_t can_sample_id;
    ft_can_sample_para_set_t can_sample_para_set;
    int ret;
    uint8_t task_num;
    uint8_t *plen;
    
    memset(&can_sample_para_set,0,sizeof(ft_can_sample_para_set_t));

    if (len < 7)
    {
        return 0;
    }

    if (get_gb_report_version() == GB_VERSION_2025)
    {
        slen = ft_pack_head_2025(PROT_SETUP, 0x01, sdata);
    } else {
        slen = ft_pack_head(PROT_SETUP, 0x01, sdata);
    }
    
    plen = sdata + slen;
    slen += 2;
    
    //sdata[slen++] = 0;
    //sdata[slen++] = 6;
    memcpy(sdata + slen, data, 7);
    data += 6;
    slen += 7;

    if (ft_check_setup(data, len - 6))
    {
        sdata[3] = 0x02;
    }
    else
    {
        volatile int clen/*, tmpint*/;
        int urllen = 0, curllen = 0;
        
        char tmpstr[256] = {0};
		unsigned char gbswitch = 0, gburllen = 0;
		unsigned short port;

		char tmpstr0[256] = {0};
		unsigned char gbswitch0 = 0, gburllen0 = 0;
		unsigned short port0;
		
		char tmpstr1[256] = {0};
		unsigned char gbswitch1 = 0, gburllen1 = 0;
		unsigned short port1;
		
        for (len -= 7, data++, clen = 0; len > 0; data += clen, len -= clen)
        {
            sdata[slen++] = data[0];
            switch (*data)
            {
                /* local storage period */

                /* warnning report period */
                case 0x03:
                    if (get_gb_report_version() == GB_VERSION_2025)
                    {
                        sdata[slen++] = data[1];
                        clen = 2;
                    } else {
                        sdata[slen++] = data[1];
                        sdata[slen++] = data[2];
                        clen = 3;
                    } 
                    break;
                case 0x01:
                /* terminal timeout */
                case 0x0a:
                    sdata[slen++] = data[1];
                    sdata[slen++] = data[2];
                    clen = 3;
                    break;

                /* normal report period */
                case 0x02:
                    if (get_gb_report_version() == GB_VERSION_2025)
                    {
                        ft_set_datintv(data[1]);
                        //ft_set_datintv(((uint16_t)data[1]<<8) + data[2]);
                        sdata[slen++] = data[1];
                        //sdata[slen++] = data[2];
                        clen = 2;//3;
                    } else {
                        ft_set_datintv(((uint16_t)data[1]<<8) + data[2]);
                        sdata[slen++] = data[1];
                        sdata[slen++] = data[2];
                        clen = 3;
                    } 
                    break;

                /* server address length */
                case 0x04:
                    urllen = data[1];
                    log_i(LOG_FOTON,"server address length:%d",urllen);
                    sdata[slen++] = data[1];
                    clen = 2;
                    break;

                /* server address */
                case 0x05:
                {
					memset(tmpstr ,0,sizeof(tmpstr) );
                    memcpy(tmpstr, data + 1, urllen);
                    tmpstr[urllen] = 0;
                    log_i(LOG_FOTON,"server address:%s",tmpstr);
                    //ft_set_addr(tmpstr, ft_addr.port);
                    memcpy(sdata + slen, data + 1, urllen);
                    slen += urllen;
                    clen = urllen + 1;
                    break;
                }
                /* server port */
                case 0x06:
                {	
					port = ((uint16_t)data[1] << 8) + data[2];
                    log_i(LOG_FOTON,"server port:%d",port);
					
					if (strlen(tmpstr))
                   		ft_set_addr(tmpstr, port);
					else
						log_i(LOG_FOTON,"server address is empty");
                    sdata[slen++] = data[1];
                    sdata[slen++] = data[2];
                    clen = 3;
                    break;
                }

                /* heart beat period */
                case 0x09:
                    //ft_set_hbtintv(data[1]);
                    sdata[slen++] = data[1];
                    clen = 2;
                    break;

                /* server timeout */
                case 0x0b:
                    ft_set_timeout(((uint16_t)data[1] <<8)+ data[2]);
                    sdata[slen++] = data[1];
                    sdata[slen++] = data[2];
                    clen = 3;
                    break;

                /* relogin period */
                case 0x0c:
                    ft_set_regintv(data[1]);
                    sdata[slen++] = data[1];
                    clen = 2;
                    break;

                /* common server address length */
                case 0x0d:
                    curllen = data[1];
                    sdata[slen++] = data[1];
                    clen = 2;
                    break;

                /* common server address */
                case 0x0e:
                    memcpy(sdata + slen, data + 1, curllen);
                    slen += curllen;
                    clen = curllen + 1;
                    break;

                /* common server port */
                case 0x0f:
                    sdata[slen++] = data[1];
                    sdata[slen++] = data[2];
                    clen = 3;
                    break;

                case 0x10:
                    sdata[slen++] = data[1];
                    clen = 2;
                    break;

                /* VIN */
                case 0x80:
                {
					memcpy(tmpstr, data + 1, 17);
                    tmpstr[17] = 0;
                    ft_set_vin(tmpstr);
                    memcpy(sdata + slen, data + 1, 17);
                    slen += 17;
                    clen = 18;
                    break;
                }
                case FT_TID:
                {
                    memcpy(tmpstr,data + 1,7);
                    tmpstr[7] = 0;
                    unsigned int param_len;
                    param_len = 7;
                     #ifdef FOTON_AUTO_REG
                    cfg_set_eol_para(EOL_CFG_ITEM_FT_TID, tmpstr, param_len);    
                    #else
                    cfg_set_para(CFG_ITEM_FT_TID, tmpstr, param_len);
                    #endif
                    memcpy(sdata + slen, data + 1, 7);
                    slen += 7;
                    clen = 8;
                    break;
                }
                case FT_SIM:
                {
                    unsigned char bcd[7] = {0};
                    unsigned int param_len;
                    memcpy(bcd,data + 1,7);
                    memset(tmpstr,0,sizeof(tmpstr));
                    bcd_to_str(tmpstr,bcd,7);
                    char* tmpstr_t = tmpstr+1;
                    memmove(tmpstr,tmpstr_t,13);

                    param_len = 13;
                    #ifdef FOTON_AUTO_REG
					cfg_set_eol_para(EOL_CFG_ITEM_FT_SIM, tmpstr, param_len);
					#else
					cfg_set_para(CFG_ITEM_FT_SIM, tmpstr, param_len);
	                #endif
                    memcpy(sdata + slen, data + 1, 7);
                    slen += 7;
                    clen = 8;
                    break;
                }
                case FT_DTN:
                {
                    memcpy(sdata + slen, data + 1, 30);
                    slen += 30;
                    clen = 31;
                    break;
                }
                case FT_ST:
                {
                    memcpy(sdata + slen, data + 1, 2);
                    slen += 2;
                    clen = 3;
                    break;
                }
                case FT_DEV_TYPE:
                {
                    memcpy(sdata + slen, data + 1, 6);
                    slen += 6;
                    clen = 7;
                    break;
                }
                case FT_DEV_SN:
                {
                    memcpy(sdata + slen, data + 1, 13);
                    slen += 13;
                    clen = 14;
                    break;
                }
                case FT_TYPE:
                {
                    sdata[slen++] = data[1];
                    clen = 2;
                    break;
                }
                case FT_FN:
                {
                    unsigned int param_len;
                    memcpy(tmpstr,data + 1,13);
                    tmpstr[13] = 0;
                    param_len = 14;
                    #ifdef FOTON_AUTO_REG
                    cfg_set_eol_para(EOL_CFG_ITEM_PART_NUM, tmpstr,param_len);
                    #else
                    cfg_set_para(CFG_ITEM_PART_NUM, tmpstr,param_len);
                    #endif
                    memcpy(sdata + slen, data + 1, 13);
                    slen += 13;
                    clen = 14;
                    break;
                }
                case FT_ICCID:
                {
                    memcpy(sdata + slen, data + 1, 10);
                    slen += 10;
                    clen = 11;
                    break;
                }
                case FT_PORT:
                {
                    unsigned int param_len;
                    unsigned char tmp_uchar;
                    tmp_uchar = data[1];
                    param_len = 1;
                    #ifdef FOTON_AUTO_REG
                    cfg_set_eol_para(EOL_CFG_ITEM_FT_PORT, &tmp_uchar, param_len);
                    #else
                    cfg_set_para(CFG_ITEM_FT_PORT, &tmp_uchar, param_len);
                    #endif
                    sdata[slen++] = data[1];
                    clen = 2;
                    break;
                }
                case GB1_TSP_STS:
                    gbswitch =  data[1];
                    gb_set_enable(gbswitch);
                    sdata[slen++] = gbswitch;
                    clen = 2;
                    break;
                case GB1_TSP_URLLEN:
                    gburllen = data[1];
                    sdata[slen++] = gburllen;
                    clen = 2;
                    break;
                case GB1_TSP_URL:
                    memset(tmpstr ,0,sizeof(tmpstr) );
                    memcpy(tmpstr, data+1, gburllen);
                    cfg_set_para(CFG_ITEM_GB32960_URL, tmpstr, sizeof(tmpstr));
                    gb_get_port(&port);
                    gb_set_addr(tmpstr, port);
                    memcpy(sdata + slen, tmpstr, gburllen);
                    slen += gburllen;
					clen = gburllen + 1;
					break;
				case GB1_PORT:
					port = (data[1]<<8) + data[2];
                    memset(tmpstr ,0,sizeof(tmpstr));
                    cfg_set_para(CFG_ITEM_GB32960_PORT, &port, sizeof(port)); 
                    gb_get_url(tmpstr);
                    gb_set_addr(tmpstr, port);
                    sdata[slen++] = port >> 8;
                    sdata[slen++] = port & 0xff;
					clen = 3;
					break;

				/* nevlink0 setup as per "the second extended tsp link" requirement */
				case GB2_TSP_STS:
                    gbswitch0 =  data[1];
                    nevlink0_set_enable(gbswitch0);
                    sdata[slen++] = gbswitch0;
                    clen = 2;
					break;
				case GB2_TSP_URLLEN:
                    gburllen0 = data[1];
                    sdata[slen++] = gburllen0;
                    clen = 2;
					break;
				case GB2_TSP_URL:
                    memset(tmpstr0 ,0,sizeof(tmpstr0) );
                    memcpy(tmpstr0, data+1, gburllen0);
                    cfg_set_para(CFG_ITEM_GB32960_0_URL, tmpstr0, sizeof(tmpstr0));
                    nevlink0_get_port(&port0);
                    nevlink0_set_addr(tmpstr0, port0);
                    memcpy(sdata + slen, tmpstr0, gburllen0);
                    slen += gburllen0;
					clen = gburllen0 + 1;
					break;
				case GB2_PORT:
					port0 = (data[1]<<8) + data[2];
                    memset(tmpstr0 ,0,sizeof(tmpstr0));
                    cfg_set_para(CFG_ITEM_GB32960_0_PORT, &port0, sizeof(port0)); 
                    nevlink0_get_url(tmpstr0);
                    nevlink0_set_addr(tmpstr0, port0);
                    sdata[slen++] = port0 >> 8;
                    sdata[slen++] = port0 & 0xff;
					clen = 3;
					break;

			    /* nevlink1 setup as per "the third extended tsp link" requirement */
				case GB3_TSP_STS:
                    gbswitch1 =  data[1];
                    nevlink1_set_enable(gbswitch1);
                    sdata[slen++] = gbswitch1;
                    clen = 2;
					break;
				case GB3_TSP_URLLEN:
					gburllen1 = data[1];
                    sdata[slen++] = gburllen1;
					clen = 2;
					break;
				case GB3_TSP_URL:
                    memset(tmpstr1 ,0,sizeof(tmpstr1) );
                    memcpy(tmpstr1, data+1, gburllen1);
                    cfg_set_para(CFG_ITEM_GB32960_1_URL, tmpstr1, sizeof(tmpstr1));
                    nevlink1_get_port(&port1);
                    nevlink1_set_addr(tmpstr1, port1);
                    memcpy(sdata + slen, tmpstr1, gburllen1);
                    slen += gburllen1;
					clen = gburllen1 + 1;
					break;
				case GB3_PORT:
					port1 = (data[1]<<8) + data[2];
                    memset(tmpstr1 ,0,sizeof(tmpstr1));
                    cfg_set_para(CFG_ITEM_GB32960_1_PORT, &port1, sizeof(port1)); 
                    nevlink1_get_url(tmpstr1);
                    nevlink1_set_addr(tmpstr1, port1);
                    sdata[slen++] = port1 >> 8;
                    sdata[slen++] = port1 & 0xff;
					clen = 3;
					break;
					
				#if 0
                /* log storage */
                case 0x84:
                    clen = 3;
                    break;
                 #endif                 
                 
                case 0xA0:
                    can_sample_type = data[1];
                    if((can_sample_type != 0x01) && (can_sample_type != 0x02))
                    {
                        can_sample_para_set.can_sample_type = FT_CAN_SAMPLE_INVALID;
                    }
                    else
                    {
                        if(can_sample_type == 0x01)
                        {
                            can_sample_para_set.can_sample_type = FT_CAN_SAMPLE_MULTI_ID;
                        }
                        else
                        {
                            can_sample_para_set.can_sample_type = FT_CAN_SAMPLE_ALL_ID;
                        }
                    }
                    can_sample_flag |= 1 << 0;
                    sdata[slen++] = data[1];
                    clen = 2;
                    log_i(LOG_FOTON, "A0 can_sample_flag = %d",can_sample_flag);
                    break;

                /*can sample channel*/
                case 0xA1:
                    can_sample_channel = data[1];
                    can_sample_para_set.can1_sample_enable = (can_sample_channel & 0x01) >> 0;
                    can_sample_para_set.can2_sample_enable = (can_sample_channel & 0x02) >> 1;
                    can_sample_para_set.can3_sample_enable = (can_sample_channel & 0x04) >> 2;
                    can_sample_para_set.can4_sample_enable = (can_sample_channel & 0x08) >> 3;
                    can_sample_flag |= 1 << 1;
                    sdata[slen++] = data[1];
                    clen = 2;
                    log_i(LOG_FOTON, "A1 can_sample_flag = %d",can_sample_flag);
                    break;

                /*can sample id number*/
                case 0xA2:
                    {
                        can_sample_id_num = data[1];
                        if((can_sample_id_num > 250) || (can_sample_id_num == 0))
                        {
                            can_sample_id_num = 0;
                        }
                        can_sample_para_set.can_sample_id_num = can_sample_id_num;
                        can_sample_flag |= 1 << 2;
                        sdata[slen++] = data[1];
                        clen = 2;
                        log_i(LOG_FOTON, "A2 can_sample_flag = %d",can_sample_flag);
                    }
                    break;

                /*can sample id*/
                case 0xA3:
                    can_sample_id = (data[1] << 24) | (data[2] << 16) | (data[3] << 8) | data[4];
                    can_sample_para_set.can_sample_id[can_sample_id_index++] = can_sample_id;
                    can_sample_flag |= 1 << 3;
                    sdata[slen++] = data[1];
                    sdata[slen++] = data[2];
                    sdata[slen++] = data[3];
                    sdata[slen++] = data[4];
                    clen = 5;
                    log_i(LOG_FOTON, "A3 can_sample_flag = %d",can_sample_flag);
                    break;

                /*can sample count each id number*/
                case 0xA4:
                    can_sample_para_set.can_sample_count_each_id = data[1];
                    can_sample_flag |= 1 << 4;
                    sdata[slen++] = data[1];
                    clen = 2;
                    log_i(LOG_FOTON, "A4 can_sample_flag = %d",can_sample_flag);
                    break;

                /*can sample total time*/
                case 0xA5:
                    can_sample_para_set.can_sample_total_time = data[1];
                    if((can_sample_para_set.can_sample_total_time == 0) || (can_sample_para_set.can_sample_total_time > 240))
                    {
                        can_sample_para_set.can_sample_total_time = 0;
                    }
                    can_sample_flag |= 1 << 5;
                    sdata[slen++] = data[1];
                    clen = 2;
                    log_i(LOG_FOTON, "A5 can_sample_flag = %d",can_sample_flag);
                    break;
                
                default:
                    log_e(LOG_FOTON , "Unsupport setid (%20X)",*data);
                    break;
                
            }
        }
    }
	#if 1
	if(can_sample_para_set.sample_channel == 2) //���ð�����֮�����ֻ�ɼ�can2����ֱ���ϱ�ƽ̨
	{
		state->can2_flag = 0;
	}
	#endif
    if((can_sample_flag != 0x00) && (can_sample_flag != 0x1F) && (can_sample_flag != 0x23))
    {
        log_e(LOG_FOTON, "wrong can sample para set event");
        sdata[3] = 0x02;
    }
    else if((can_sample_flag == 0x1F) || (can_sample_flag == 0x23))
    {
        if(can_sample_flag == 0x1F)
        {
            if((can_sample_para_set.can_sample_id_num == can_sample_id_index)  && (can_sample_para_set.can_sample_type == FT_CAN_SAMPLE_MULTI_ID))
            {
                if((can_sample_para_set.can_sample_id_num > 0) && ((can_sample_para_set.sample_channel & 0x0F) > 0) && (can_sample_para_set.can_sample_count_each_id > 0))
                {
                    for(i=0;i<can_sample_id_index;i++)
                    {
                        if((((can_sample_para_set.can_sample_id[i] & 0x1FFFFFFF) > 0x7FF) && ((can_sample_para_set.can_sample_id[i] & 0x20000000) != 0x00000000))
                            || ((can_sample_para_set.can_sample_id[i] <= 0x7FF) && ((can_sample_para_set.can_sample_id[i] & 0x20000000) != 0x00000000)))
                        {
                            sdata[3] = 0x02;
                            log_i(LOG_FOTON, "AAA[%#x],[%#x]",(can_sample_para_set.can_sample_id[i] & 0x0FFFFFFF),(can_sample_para_set.can_sample_id[i] & 0x20000000));
                            log_i(LOG_FOTON, "AAAmulti id can sample para id para and id not matching111111");
                            break;
                        }
                        else
                        {
                            can_sample_para_set.can_sample_id[i] &= 0x1FFFFFFF;
                        }
                    }
                    if(i == can_sample_id_index)
                    {
                        log_i(LOG_FOTON, "multi id can sample para set OK");
                        memcpy(can_sample_para_set.can_start_time,sdata+24,6);
                        if((ret = insert_can_sample_task(can_sample_para_set,&task_num)) != 0)
                        {
                            if(ret == -1)
                            {
                                log_e(LOG_FOTON, "can_sample_task_buff is full");
                            }
                            else if(ret == -2)
                            {
                                log_e(LOG_FOTON, "start can_sample_task timer failed");
                            }
                            sdata[3] = 0x02;
                        }
                        else
                        {
                            pthread_t curl_https_tid;
            				pthread_attr_t ta;
                			pthread_attr_init(&ta);
                			pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);
                				/* create thread and monitor the incoming data */
            	   			ret = pthread_create(&curl_https_tid, &ta, (void *)can_sample_send[task_num], (void *)state);
            	
                			if (ret != 0)
                			{
            					log_e(LOG_FOTON, "pthread_create get_file_https failed");
                			}
                        }
                    }
                }
                else
                {
                    sdata[3] = 0x02;
                    log_e(LOG_FOTON, "multi id can sample para set NOK");
                }
            }
            else
            {
                    sdata[3] = 0x02;
                    log_e(LOG_FOTON, "multi id can sample para set id_num or type is wrong");
            }
        }
        else
        {
            if(can_sample_para_set.can_sample_type == FT_CAN_SAMPLE_ALL_ID)
            {
                if(((can_sample_para_set.sample_channel & 0x0F) > 0) && (can_sample_para_set.can_sample_total_time > 0))
                {
                    log_i(LOG_FOTON, "all id can sample para set OK");
                    memcpy(can_sample_para_set.can_start_time,sdata+24,6);
                    if((ret = insert_can_sample_task(can_sample_para_set,&task_num)) != 0)
                    {
                        if(ret == -1)
                        {
                            log_e(LOG_FOTON, "can_sample_task_buff is full");
                        }
                        else if(ret == -2)
                        {
                            log_e(LOG_FOTON, "start can_sample_task timer failed");
                        }
                        sdata[3] = 0x02;
                    }
                    else
                    {
                        pthread_t curl_https_tid;
        				pthread_attr_t ta;
            			pthread_attr_init(&ta);
            			pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);
            				/* create thread and monitor the incoming data */
        	   			ret = pthread_create(&curl_https_tid, &ta, (void *)can_sample_send[task_num], (void *)state);
        	
            			if (ret != 0)
            			{
        					log_e(LOG_FOTON, "pthread_create get_file_https failed");
            			}
                    }
                }
                else
                {
                    sdata[3] = 0x02;
                    log_e(LOG_FOTON, "all id can sample para set NOK");
                }
            }
            else
            {
                sdata[3] = 0x02;
                log_e(LOG_FOTON, "all id can sample para set type is wrong");
            }
        }
    }
    else
    {
        log_i(LOG_FOTON, "no can sample para set event");
    }
    
    ulen = slen - 24;
    *plen++ = ulen >> 8;
    *plen++ = ulen;
    
    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;
    pthread_mutex_lock(&send_mutex);
    res = sock_send_ext(state->socket, sdata, slen, NULL);
    protocol_dump(LOG_FOTON, "FOTON.setup", sdata, slen, 1);

    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        ft_reset(state);
        pthread_mutex_unlock(&send_mutex);
        return -1;
    }

    if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
    pthread_mutex_unlock(&send_mutex);
    return 0;
}

static void ft_ftp_cb(int evt, int par)
{
    TCOM_MSG_HEADER msg;
    ft_msg_t ftpmsg;

    ftpmsg.ftp_evt = evt;
    ftpmsg.ftp_par = par;
    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_FOTON;
    msg.msglen   = sizeof(ft_msg_t);
    msg.msgid    = FT_MSG_FTP;
    tcom_send_msg(&msg, &ftpmsg);
}



extern int snd_upgrade_common(void);
static void upg_tbox_via_tsp_cb(int evt, char *par)
{
    int par_local;
    switch (evt)
    {
        case CURL_EX_FAIL:
            INFOR("[ftp_upg_via_tsp] fail!");
            state.ftptrans = 0;
            break;

        case CURL_EX_OK:
            INFOR("[ftp_upg_via_tsp] OK!");
            snd_upgrade_common();
            break;

        case CURL_EX_PCT:
            par_local = *((int *)par);
            INFOR("[ftp_upg_via_tsp] percentage: %d%%", par_local);
            break;

        default:
            break;
    }
    return;
}

static void ft_xml_cb(int evt, int par)
{
    TCOM_MSG_HEADER msg;
    ft_msg_t ftpmsg;

    ftpmsg.ftp_evt = evt;
    ftpmsg.ftp_par = par;
    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_FOTON;
    msg.msglen   = sizeof(ft_msg_t);
    msg.msgid    = FT_MSG_XML;
    tcom_send_msg(&msg, &ftpmsg);
}


int ft_ftp_request(fota_ftp_param_t* ftpparam)
{
    int ret = 0;
    int cmode = FTPLIB_EPSV;    //foton:FTPLIB_EPSV 
    char ftp_url[256+8];    //usr:psw@host:port/path
    int i = 0;
    int len = 0;
    if(ftpparam == NULL)
    {
        ret = -1;
    }
    else
    {
        memset(ftp_url,0,sizeof(ftp_url));
        i = strlen("ftp://");
        memcpy(&ftp_url[len],"ftp://",i);
        len += i;
        i = strlen(ftpparam->ftp_user);
        memcpy(&ftp_url[len],ftpparam->ftp_user,i);
        len += i;
        ftp_url[len++] = ':'; 
        i = strlen(ftpparam->ftp_pswd);
        memcpy(&ftp_url[len],ftpparam->ftp_pswd,i);
        len += i;
        ftp_url[len++] = '@'; 
        i = strlen(ftpparam->ftp_host);
        memcpy(&ftp_url[len],ftpparam->ftp_host,i);
        len += i;
        ftp_url[len++] = ':';
        i = strlen(ftpparam->ftp_port);
        memcpy(&ftp_url[len],ftpparam->ftp_port,i);
        len += i;
        //ftp_url[len++] = '/'; //ftp_path have /
        i = strlen(ftpparam->ftp_path);
        if((len + i) > sizeof(ftp_url))
        {
            ret = -2;
        }
        else
        {
            memcpy(&ftp_url[len],ftpparam->ftp_path,i);
            len += i;
            log_o(LOG_FOTON,"ftp get xml url=%s,fpath=%s",ftp_url,ftpparam->ftp_fpath);
            if(strstr(ftpparam->ftp_host,"ftp.intestcar.com")){
                cmode = FTPLIB_PASSIVE; //intest:FTPLIB_PASSIVE
            }
            i = ftp_request(FTP_REQ_GET, cmode, ftp_url, ftpparam->ftp_fpath, ft_xml_cb);
            //i = ftp_request(FTP_REQ_GET, ftp_url, ftpparam->ftp_fpath, ft_xml_cb);
            log_o(LOG_FOTON,"ftp get xml len=%d,res=%d,cmode=%d",len,i,cmode); 
        }
    }
    return(ret);
}

static void * get_and_exec(void *par)
{
    char * ftppath = (char *)par;
    CURL *curl;
    FILE *fp;
    CURLcode res;
    const char *local_filename = "/mnt/sdcard/L5_mpushell.sh";

    log_o(LOG_FTP," downloading from %s", ftppath);

    curl = curl_easy_init();
    if (curl) {
        unlink(local_filename);
        fp = fopen(local_filename, "wb");
        if (!fp) {
            return 0;
        }
        
        curl_easy_setopt(curl, CURLOPT_URL, ftppath);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, fp);

        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 300L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 1800L);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);

        res = curl_easy_perform(curl);
        if (res != CURLE_OK)
            fprintf(stderr, "curl_easy_perform() failed: %s\n", curl_easy_strerror(res));

        curl_easy_cleanup(curl);
        
        fclose(fp);
        sync();

        log_o(LOG_FTP," exec start /mnt/sdcard/L5_mpushell.sh");
        if(res == CURLE_OK){
            system("chmod 777 /mnt/sdcard/L5_mpushell.sh; /mnt/sdcard/L5_mpushell.sh");
        }
        log_o(LOG_FTP," exec done /mnt/sdcard/L5_mpushell.sh");
    }
    return 0;
}

void create_thread_for_ftpget_and_exec(char * ftppath)
{
    pthread_attr_t ta;
    pthread_t tid;

    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);
    if(pthread_create(&tid, &ta, get_and_exec, (void *)ftppath) < 0)
    {
        log_e(LOG_FTP,"create thread fail");
        return;
    }

    return;
}

static char ftp_mpushell_url[256];
extern char ftp_server_url[256];
extern int ftp_compress_log_file_handler(void);
static int ft_handle_control(ft_stat_t *state, uint8_t *data, int len)
{
    int slen, res;
    uint8_t sdata[64];

    if (len < 7)
    {
        return 0;
    }

    if (get_gb_report_version() == GB_VERSION_2025)
    {
        slen = ft_pack_head_2025(PROT_CONTRL, 0x01, sdata);
    } else {
        slen = ft_pack_head(PROT_CONTRL, 0x01, sdata);
    }
    sdata[slen++] = 0;
    sdata[slen++] = 6;
    memcpy(sdata + slen, data, 6);
    slen += 6;

    switch (data[6])
    {
        case 0x01:
            {
                char *tmp = (char *)data + 7, *url = tmp;
                icurl_req_t ftp_req = {0};
                static char ftpURL[256];
                int ret = 0;
                while (*tmp != ';')
                {
                    tmp++;
                }
                *tmp = 0;
                log_o(LOG_FOTON, "get upgrade command, url=%s", url);

                if (tm_get_time() - state->ftpuptime >= (60 * 1000)/* 60 seconds */)
                {
                    state->ftptrans = 0;
                    state->ftpuptime = 0;
                }

                if (strstr(url, "upgradefile.zip"))
                {
                    if(!state->ftptrans)
                    {                    
                        memset(ftpURL, 0, sizeof(ftpURL));
                        strncpy(ftpURL, url, sizeof(ftpURL) - 1);
                        ftp_req.url = ftpURL;
                        ftp_req.localpath = "/mnt/sdcard/update_dir/upgradefile.zip";
                        strcat(ftp_req.net_interface, "br0");
                        ftp_req.req = CURL_REQ_GET;
                        ftp_req.callback = upg_tbox_via_tsp_cb;
                        ftp_req.timeout = 60 * 3;
                        ftp_req.retry_times = 2;

                        ret = i_curl_request(&ftp_req);
                        if(ret >= 0){
                            log_i(LOG_FOTON, " ftp requested on idx (%d)", ret);
                            state->ftptrans  = 0x01;
                            state->ftpuptime = tm_get_time();
                        }else{
                            log_e(LOG_FOTON, " ftp request failed (due to ftp download failed)\n");
                            sdata[3] = 0x02;
                        }
                    }
                    else
                    {
                        log_e(LOG_FOTON, " ftp request failed (due to previous work in progress)\n");
                        sdata[3] = 0x02;
                    }
                }
                else if((len > 14) && (url[0] == 'g') && (url[1] == 'e') && (url[2] == 't') && (url[3] == 'l') && (url[4] == 'o') && (url[5] == 'g') && (url[6] == ':'))
                {   //getlog:ftp://intestzr:fwU1y3PqPjsq@ftp.intestcar.com:21/FOTON/nzj/tbox_log
                    strcpy(ftp_server_url,&url[7]);
                    log_o("ftp start to transfer log , url=%s\r\n", ftp_server_url);
                    ftp_compress_log_file_handler();
                    state->ftptrans  = 0x01;
                    state->ftpuptime = tm_get_time();
                }
                else if((len > 14) && strstr(url, "mpushell:") == url)
                {
                    /* mpushell:ftp://intestzr:fwU1y3PqPjsq@ftp.intestcar.com:21/FOTON/test.sh */
                    memset(ftp_mpushell_url, 0, sizeof(ftp_mpushell_url));
                    if(strstr(url, "ftp://")){
                        strncpy(ftp_mpushell_url, strstr(url, "ftp://"), sizeof(ftp_mpushell_url) - 1);
                        log_o("mpushell init from inputted url=%s\r\n", ftp_mpushell_url);
                        create_thread_for_ftpget_and_exec(ftp_mpushell_url);
                    }else{
                        strncpy(ftp_mpushell_url, "ftp://intestzr:fwU1y3PqPjsq@ftp.intestcar.com:21/FOTON/ct/L5/query/test.sh", sizeof(ftp_mpushell_url) - 1);
                        log_o("mpushell init from default url=%s\r\n", ftp_mpushell_url);
                        create_thread_for_ftpget_and_exec(ftp_mpushell_url);
                    }
                    state->ftptrans = 0;
                }
                else
                {
                    log_e(LOG_FOTON, " ftp request failed (due to bad url)\n");
                    sdata[3] = 0x02;
                }

                #if 0
                char *path = NULL;
                if (state->ftptrans || ftp_request(FTP_REQ_GET, url, path, ft_ftp_cb) != 0)
                {
                    sdata[3] = 0x02;
                }
                else
                {
                    state->ftptrans  = 0x01;
                    state->ftpuptime = tm_get_time();
                }
                #endif 
            }
            break;


        default:
            sdata[3] = 0x02;
            break;
    }


    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;
    pthread_mutex_lock(&send_mutex);
    res = sock_send_ext(state->socket, sdata, slen, NULL);
    protocol_dump(LOG_FOTON, "FOTON.upg", sdata, slen, 1);

    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        ft_reset(state);
        pthread_mutex_unlock(&send_mutex);
        return -1;
    }

    if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
    pthread_mutex_unlock(&send_mutex);
    return 0;
}

#ifdef FOTON_FULLDATA_ACQ
int ft_data_sendReply(ft_stat_t *state, int result, char * timedata, unsigned int seq, unsigned short msgid)
{
    int slen, res;
    uint8_t sdata[64];
    
    memset(sdata, 0, sizeof(sdata));
    slen = ft_pack_head(PROT_CUST_DOMN, result, sdata);
    sdata[slen++] = 0;
    sdata[slen++] = 15;
    
    memcpy(sdata + slen, timedata, 6);
    *(sdata + slen + 6)  = (seq >> 8) & 0xff;
    *(sdata + slen + 7)  = (seq >> 4) & 0xff;
    *(sdata + slen + 8)  = (seq >> 0) & 0xff;
    *(sdata + slen + 9)  = CUSTOM_EXTENSION_MAJOR_VER;
    *(sdata + slen + 10) = CUSTOM_EXTENSION_MINOR_VER;
    *(sdata + slen + 11) = (msgid >> 8) & 0xff;
    *(sdata + slen + 12) = (msgid >> 0) & 0xff;;
    *(sdata + slen + 13) = 0;
    *(sdata + slen + 14) = 0;
    slen += 15;
    
    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;
    pthread_mutex_lock(&send_mutex);
    res = sock_send_ext(state->socket, sdata, slen, NULL);
    protocol_dump(LOG_FOTON, "FOTON.fda", sdata, slen, 1);
    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        ft_reset(state);
        pthread_mutex_unlock(&send_mutex);
        return -1;
    }

    if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
    pthread_mutex_unlock(&send_mutex);

    return 0;
}

int ft_data_sendReport(ft_stat_t *state, char * rpttime, unsigned int flowid, char * qId, char qIdLen)
{
    int slen, res;
    uint8_t sdata[1024];
    int ii, fileContentLen, fileCnt = 0;
    RTCTIME time;
    uint8_t * frmLen, *extLen;

    /* header of standard part */
    memset(sdata, 0, sizeof(sdata));
    slen = ft_pack_head(PROT_CUST_ACK, 0xFE, sdata); frmLen = &sdata[slen];
    sdata[slen++] = 0;
    sdata[slen++] = 15;

    /* header of extended part */
    tm_get_abstime(&time);
    sdata[slen++] = time.year - 2000;
    sdata[slen++] = time.mon;
    sdata[slen++] = time.mday;
    sdata[slen++] = time.hour;
    sdata[slen++] = time.min;
    sdata[slen++] = time.sec;

    sdata[slen++] = flowid >> 16;
    sdata[slen++] = flowid >> 8;
    sdata[slen++] = flowid >> 0;

    sdata[slen++] = CUSTOM_EXTENSION_MAJOR_VER;
    sdata[slen++] = CUSTOM_EXTENSION_MINOR_VER;

    sdata[slen++] = 0x89;
    sdata[slen++] = 0x85; extLen = &sdata[slen];

    sdata[slen++] = 0x00;
    sdata[slen++] = 0x00;

    /* covert to bcd */
    sdata[slen++] = rpttime[0];
    sdata[slen++] = rpttime[1];
    sdata[slen++] = rpttime[2];
    sdata[slen++] = rpttime[3];
    sdata[slen++] = rpttime[4];
    sdata[slen++] = rpttime[5];
    
    sdata[slen++] = qIdLen;
    for(ii = 0; ii < qIdLen; ii++)
    {
        sdata[slen++] = qId[ii];
    }

    fileContentLen = sizeof(sdata) - slen - 2;
    fda_filemgr_getReport((char *)&sdata[slen + 2], &fileContentLen, &fileCnt);
    sdata[slen++] = fileCnt >> 8;
    sdata[slen++] = fileCnt;
    log_o(LOG_FDA," slen(%u) fileContentLen(%u)", slen, fileContentLen);
    slen += fileContentLen;

    // update frame length
    *frmLen       = (slen - 24) >> 8;
    *(frmLen + 1) = (slen - 24);

    // update extended msg body length
    *extLen       = (slen - 39) >> 8;
    *(extLen + 1) = (slen - 39);
    
    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;
    
    pthread_mutex_lock(&send_mutex);
    res = sock_send_ext(state->socket, sdata, slen, NULL);
    protocol_dump(LOG_FOTON, "FOTON.fda", sdata, slen, 1);
    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        ft_reset(state);
        pthread_mutex_unlock(&send_mutex);
        return -1;
    }

    if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
    pthread_mutex_unlock(&send_mutex);

    return 0;
}

static int ft_do_fda_reply(ft_stat_t *state)
{
    int result;
    char timedata[6];
    unsigned int seq;
    unsigned short msgid;
    
    if(fda_net_getReply(&result, timedata, &seq, &msgid))
    {
        ft_data_sendReply(state, result, timedata, seq, msgid);
    }

    return 0;
}

static int ft_do_fda_report(ft_stat_t *state)
{
    if(ft_get_sms_allow_login() == 1  || ft_self_check_wakesrc_report_det() == 1 )
    {
        return 0;
    }
    unsigned int flowid = 0;
    char rpttime[6]  = {0};
    char queryId[64] = {0};
    char qIdLen = sizeof(queryId);

    if(fda_net_getReport(rpttime, &flowid, queryId, &qIdLen))
    {
        ft_data_sendReport(state, rpttime, flowid, queryId, qIdLen);
    }
    return 0;
}
#endif

#ifdef FOTON_DRIVE_BEHAVIOR
static int ft_drb_get_event_id(void)
{
    static int cont = 0;
    static int day = 0;
    RTCTIME time;
    
    tm_get_abstime(&time);
    if ((cont++ > 0xffffff)||(day != time.mday))
    {
        cont = 0;
    }
    day = time.mday;
    return cont;
}

#define FT_DRB_MAJOR_VERSION CUSTOM_EXTENSION_MAJOR_VER
#define FT_DRB_VERSION       CUSTOM_EXTENSION_MINOR_VER
uint8_t g_data[1024 + 128];
extern uint32_t drb_tsp_get_item(uint8_t * buf, uint32_t * len, uint32_t * dataTime);
extern void drb_tsp_confirm(void);
extern void drb_tsp_flush(void);

static int ft_do_drb_report(ft_stat_t *state)
{
    uint8_t buf[1024 + 256];
    int len, flowid;
    uint32_t dataLen = sizeof(g_data);
    uint32_t dataTime = 0;
    uint32_t gbLen = 0;

    if(ft_get_sms_allow_login() == 1 || ft_self_check_wakesrc_report_det() == 1)
    {
        return 0;
    }
    
    memset(g_data, 0, dataLen);

    if(drb_tsp_get_item(g_data, &dataLen, &dataTime) == 0)
    {
        RTCTIME abstime;
        time_t rawtime = dataTime;
        struct tm timenow;
        
        len = ft_pack_head(0x0E, 0xFE, buf);

        gbLen = dataLen + 15;
        buf[len++] = gbLen >> 8;
        buf[len++] = gbLen;
    
        flowid = ft_drb_get_event_id();
        
        /* get generation time of data */
        localtime_r(&rawtime, &timenow);
        abstime.msec  = 0;
        abstime.sec   = timenow.tm_sec;
        abstime.min   = timenow.tm_min;
        abstime.hour  = timenow.tm_hour;
        abstime.mday  = timenow.tm_mday;
        abstime.mon   = timenow.tm_mon + 1;
        abstime.year  = timenow.tm_year + 1900;
        
        buf[len++] = abstime.year - 2000;
        buf[len++] = abstime.mon;
        buf[len++] = abstime.mday;
        buf[len++] = abstime.hour;
        buf[len++] = abstime.min;
        buf[len++] = abstime.sec;
        log_o(LOG_DRB, " tsp item dated %u:%u:%u %u:%u:%u", abstime.year, abstime.mon, abstime.mday, abstime.hour, abstime.min, abstime.sec);

        buf[len++] = flowid >>16;
        buf[len++] = flowid >>8;
        buf[len++] = flowid;
        
        buf[len++] = FT_DRB_MAJOR_VERSION;
        buf[len++] = FT_DRB_VERSION;

        buf[len++] = 0x07;
        buf[len++] = 0x85;

        buf[len++] = dataLen >> 8;
        buf[len++] = dataLen;
        
        memcpy(buf + len, g_data, dataLen);
        len += dataLen;
        buf[len] = ft_checksum(buf + 2, len - 2);
        len += 1;
        
        sock_send_ext(state->socket, buf, len, NULL);
        protocol_dump(LOG_FOTON, "DRIVE_BEHAVIOR", buf, len, 1);
    }
    return 0;
}
#endif

static int cert_exist_check()
{
    DIR *dir;
    struct dirent *entry;
    int cnt = 0;

    dir = opendir(CERTS_BACKUPS_PATH);
    if(dir == NULL)
    {
        log_o(LOG_FOTON,"error opening /usrdata/cert/");
        return 1;
    }

    while( (entry = readdir(dir)) != NULL )
    {
        if(entry->d_type == DT_REG && !(strstr(entry->d_name, ".log")))
        {
            log_o(LOG_FOTON,"File: %s\n", entry->d_name);
            cnt ++;
        }
    }

    if(cnt == 5)
    {
        pki_file_backup(CERTS_BACKUPS_PATH,CERTS_PATH);
    }
    
    return 0;
}

#ifdef FOTON_CCS
static uint8_t mimicTbl0[128] = {0x01, 3, 0x4D, 0x34, 0x30, 2, 0x20, 0x00, 0x02, 0x13, 0x05, 0x00, 0x18 + 0x60, 0xFF, 0x0A, 0x17, 0x05, 0x00};
static uint8_t mimicTbl1[128] = {0x01, 3, 0x4D, 0x34, 0x31, 2, 0x20, 0x00, 0x02, 0x13, 0x03, 0x00, 0x18 + 0x60, 0xFF, 0x0A, 0x17, 0x06, 0x00};
static uint8_t mimicTbl2[128] = {0x01, 3, 0x4D, 0x34, 0x32, 5, \
                                 0x20, 0x00, 0x02, 0x13, 0x03, 0x00, \
                                 0x18 + 0x60, 0xFF, 0x0A, 0x17, 0x03, 0x00, \
                                 0x40 + 0x0 + 0x18, 0xEF, 0x02, 0x01, 0x03, 0x01, \
                                 0x40 + 0x0 + 0x18, 0xEE, 0x03, 0x01, 0x03, 0x01, \
                                 0x40 + 0x0 + 0x18, 0xF0, 0xF0, 0x01, 0x03, 0x01};

uint32_t g_ccsOnOff; /* 1: ON pending 2:OFF pending */
uint32_t g_ccsNewTbl, g_ccsTblLen, g_ccsRead = 1, g_ccsTblClr, g_ccsDumpAll;
uint8_t  g_ccsTbl[128];

#include "ccs.h"
static int ft_do_ccs_report(ft_stat_t *state)
{
    CCS_SAMPLE sample;

    if(ft_get_sms_allow_login() == 1 || ft_self_check_wakesrc_report_det() == 1)
    {
        return 0;
    }
    
    if(g_ccsDumpAll)
    {
        switch(g_ccsDumpAll)
        {
            case 1:
            {
                ccs_tsp_dump_all();
            }
            break;
            case 2:
            {
                ccs_tsp_dump_samples();
            }
            break;
            default:
            {
                ccs_tsp_dump_all();
            }
            break;
        }
        
        g_ccsDumpAll = 0;
    }
    
    memset((char *)&sample, 0, sizeof(sample));
    if(g_ccsRead)
    {
        ccs_report_sample(state->socket);
    }
    return 0;
}

static int shcmd_ccs(unsigned argc, const char **argv)
{
    uint32_t param;
    char subfunc[256];
    extern uint32_t jdbg_flag;
    
    INFOR(" getting from url0: (%s)", argv[0]);
    INFOR(" getting from url1: (%s)", argv[1]);
    
    if (argc != 2)
    {
        sh_leave(-1, " usage: ccs <subfunc> <param>\n");
    }

    memset(subfunc,0,sizeof(subfunc));
    if (sscanf(argv[0], "%255s", subfunc) == 1)
    {
        if(!strcmp(subfunc, "tbl"))
        {
            if (sscanf(argv[1], "%u", &param) == 1)
            {
                if(param == 1)
                {
                    g_ccsTblLen = 18;
                    memset(g_ccsTbl, 0, sizeof(g_ccsTbl));
                    memcpy(g_ccsTbl, mimicTbl0, g_ccsTblLen);

                    g_ccsNewTbl = param;
                    shellprintf(" g_ccsNewTbl %u \r\n", g_ccsNewTbl);
                }

                if(param == 2)
                {
                    g_ccsTblLen = 18;
                    memset(g_ccsTbl, 0, sizeof(g_ccsTbl));
                    memcpy(g_ccsTbl, mimicTbl1, g_ccsTblLen);

                    g_ccsNewTbl = param;
                    shellprintf(" g_ccsNewTbl %u \r\n", g_ccsNewTbl);
                }

                if(param == 3)
                {
                    g_ccsTblLen = 18 + 6 + 6 + 6;
                    memset(g_ccsTbl, 0, sizeof(g_ccsTbl));
                    memcpy(g_ccsTbl, mimicTbl2, g_ccsTblLen);

                    g_ccsNewTbl = param;
                    shellprintf(" g_ccsNewTbl %u \r\n", g_ccsNewTbl);
                }
            }
        }
        else if(!strcmp(subfunc, "read"))
        {
            if (sscanf(argv[1], "%u", &param) == 1)
            {
                g_ccsRead = param;
                shellprintf(" g_ccsRead %u \r\n", g_ccsRead);
            }
        }
        else if(!strcmp(subfunc, "jdbg"))
        {
            if (sscanf(argv[1], "%u", &param) == 1)
            {
                jdbg_flag = param;
                shellprintf(" jdbg_flag %u \r\n", jdbg_flag);
            }
        }
        else if(!strcmp(subfunc, "dump"))
        {
            if (sscanf(argv[1], "%u", &param) == 1)
            {
                g_ccsDumpAll = param;
                shellprintf(" g_ccsDumpAll %u \r\n", g_ccsDumpAll);
            }
        }
        else if(!strcmp(subfunc, "switchon"))
        {
            uint8_t ccson = 1;
            
            cfg_set_para(CFG_ITEM_CCS_FUNC_SWITCH, &ccson, 1);
            shellprintf(" switching on ccs \r\n");
            g_ccsOnOff = 1;
        }
        else
        {

        }
    }
    
    sh_leave(0, 0);
}

DECLARE_SHCMD(ccs, "ccs", "Usage:ccs <subfunc> <param>\n");
#endif


static int check_gmssl_sync_pare(void)
{
    static struct
    {
        char vin[18];
        char sn[14];
    }ioTSecuSrv_para = {{0},{0}};
    static int lastIgStatus = 0;

    if(!ft_pki_flag)
    {
        return 0;
    }

    /*PKI-SDK ??*/
    if( (dev_get_KL15_signal()==1) && (lastIgStatus == 0) ) //??IG_ON????
    {
        int sdkstatus = 0;
        unsigned int len = 0;
        int certStatus = 0;
        int cert_flag = 0;
        sdkstatus = szitrus_check_self_result(); //PKI-SDK ?????
        log_o(LOG_FOTON,"SDK error code %x", sdkstatus);
        if(sdkstatus)
        {
           sdkstatus = 1;
        }
        cfg_set_para(PARA_CFG_PKI_CHECK_SELF_RESULT, &sdkstatus, sizeof(sdkstatus)); 
    
        len = sizeof(cert_flag);
        cfg_get_para ( CFG_ITEM_CERT_USED, &cert_flag, &len);
        if(cert_flag)
        {
            cert_exist_check();
            certStatus = ioTSecuSrv_certStatus();//????
            log_i(LOG_FOTON,"check cert status %x",certStatus);
            if (   certStatus == ERROR_CERT_EXIST 
                || certStatus == ERROR_CERT_INCOMPLETE 
                || certStatus == ERROR_CERT_KEY_COMP)
            {
                certStatus = 1;
            }
            cfg_set_para(PARA_CFG_PKI_CER_APPLY_FAULT, &certStatus, sizeof(sdkstatus));

        }
    }
    lastIgStatus = dev_get_KL15_signal();

    if ((ft_vin[0] == 0) || (strcmp(ft_vin, "00000000000000000") == 0))
    {
        return -1;
    }

    if (memcmp(ioTSecuSrv_para.vin,ft_vin,18))
    {
        if(!ft_config_ioTSecuSrv())
        {
                    memcpy(ioTSecuSrv_para.vin,ft_vin,18);
        }
        else
        {
            return -1;
        }
    }
    return 0;
}

//配置PKI文件
int ft_config_ioTSecuSrv(void)
{  
    char dev_sn[14] = {0};
    unsigned int cfglen = 13; 
    char dev_imei[16];
    char cms_net_address[256];
    unsigned short cms_net_port = 0; 

    //IMEI
    cfglen = 13;
    cfg_get_eol_para(EOL_CFG_ITEM_FT_SIM, dev_imei, &cfglen);

    //SN
    cfglen = 13;    
    cfg_get_eol_para(EOL_CFG_ITEM_FT_DEV_SN, dev_sn, &cfglen); 
    if (strlen(dev_sn) != 13)
    {
        return -2;
    }
    
    //CMS URL
    cfglen = 256;
    cfg_get_para(CFG_ITEM_CERT_NET_ADDRESS, cms_net_address, &cfglen);
//    memcpy(cms_net_address,"pkicmstest.foton.com.cn",sizeof("pkicmstest.foton.com.cn"));

    //CMS PORT
    cfglen = 2;
    cfg_get_para(CFG_ITEM_CERT_NET_PORT, &cms_net_port, &cfglen);
//    cms_net_port = 4443;

    if (0 == ioTSecuSrv_sync_para(dev_sn,ft_vin,DEV_UIN,dev_imei,cms_net_address,cms_net_port,PRIVATE_PrePasswd))
    {
        log_o(LOG_FOTON, "ioTSecuSrv sync para sueccss");
        if (ioTSecuSrv_certStatus())
        {
            if (0 == ioTSecuSrv_update_cert())
            {
                log_o ( LOG_FOTON, "szitrus_did() OK");
                return 0;
            }
            else
            {
                return -3;
            }
            log_o(LOG_FOTON, "cert status %x",ioTSecuSrv_certStatus());
        }
        else
        {
            return 0;
        }
    }
    else
    {
        log_e(LOG_FOTON, "ioTSecuSrv sync para fail");
        return -1;    
    }

    return 0;
}

static int ft_check_ioTsecuSrv(void)
{
    static int sync_flag = 0;
    static long long check_time = 0;
    int cur = 0;
    int ret = 0;
    int certStatus;
    static int cert_cnt = 0;
    int cfg = 0;

    if(!ft_pki_flag)
    {
        return 0;
    }
    cur = ioTSecuSrv_Is_start ();   

    //检测PKI微服务是否正常运行
    if (cur)
    {
        log_e(LOG_FOTON, "ioTSecuSrv Is close");
        sync_flag = 1;           
        return -1;  
    }
    else if( sync_flag == 1 && cur == 0) 
    {
        sync_flag = 2;
        check_time = tm_get_time();
        log_e(LOG_FOTON, "ioTSecuSrv Is running ...");
    }

    //PKI微服务意外挂掉后 需要重新配置文件
    if( sync_flag == 2 )
    { 
        if( tm_get_time() - check_time >= 500 )
        {
            static unsigned int retry_cnt = 0;
            sync_flag = 0;
            log_o(LOG_FOTON, "begin ioTSecuSrv sync para");
            ret = ft_config_ioTSecuSrv();                //??????????
            if(ret)
            {
                retry_cnt++;
                if(retry_cnt > 5)
                {
                    sync_flag = 0;
                    retry_cnt = 0;
                    log_e(LOG_FOTON,"kmsota config ioTSecuSrv retry cnt > 5,kill ioTSecuSrv");
                    system("pkill /usrapp/current/data/image/ioTSecuSrv");
                    system("pkill ioTSecuSrv");

                }
                else
                {
                    check_time =tm_get_time();
                    sync_flag = 2;
                    log_o(LOG_FOTON,"again sync para to toTSecuSrv");
                }

                return -1;
            }
        }
        else 
        {
            return -1;
        }
    }

    /*??PKI SDK????*/
    certStatus = ioTSecuSrv_certStatus();
    if (certStatus) //check cert file if ok  
    {
        if( (certStatus == ERROR_CERT_GEN_CONFIG) || (certStatus == ERRRO_CERT_DEVICE_CKECH))
        {
            cert_cnt = 0;
            log_e( LOG_FOTON , "ft_config_ioTSecuSrv");
            ft_config_ioTSecuSrv(); //????????????,??????
        }
        else if(cert_cnt > 60)   //?????? ??????15s?? ???????????????
        {
            if (   certStatus == ERROR_CERT_EXIST 
                || certStatus == ERROR_CERT_INCOMPLETE 
                || certStatus == ERROR_CERT_KEY_COMP) //CA????????? 
            {
                cfg = 1;
                cfg_set_para(PARA_CFG_PKI_CA_FAULT, &cfg, 4);
            }
            else if (  certStatus == ERROR_CERT_GENER_SOCKET 
                    || certStatus == ERROR_CERT_GENER_CLIENT
                    || certStatus == ERROR_CERT_GENER_SERVER 
                    || certStatus == ERROR_CERT_GENER_CMS)              //TBOX??????  
            {
                cfg = 1;
                cfg_set_para(PARA_CFG_PKI_CER_APPLY_FAULT, &cfg, 4);
            }
            cert_cnt = 0;
            log_e(LOG_SOCK, "cert file error %x",certStatus);
        }
        
        log_e(LOG_SOCK, "wait totsecusrv updata cert , cert file error %x",certStatus);
        cert_cnt++;
        return -1;
    }
    else
    {
        unsigned char cert_flag = 1;
        cfg_set_para(CFG_ITEM_CERT_USED, &cert_flag, 1);

        cfg = 0;
        cfg_set_para(PARA_CFG_PKI_CA_FAULT, &cfg, 4);
        cfg_set_para(PARA_CFG_PKI_CER_APPLY_FAULT, &cfg, 4);
    }

    return 0;
}

static int ft_do_checksock(ft_stat_t *state)
{
    if (!ft_addr.port || !ft_addr.url[0])
    {
        return -1;
    }
    
    int res = 0;
    res = check_gmssl_sync_pare();
    if (res)
    {
        return -1;
    }

    if ((ft_forbid_sleep_mask == 0) && (!state->online))//无唤醒源，且平台连接已断开
    {
        return -1;
    }
    
    //log_o(LOG_FOTON, "start to connect cond=%d-%d-%d-%d-%d",!state->network,!ft_addr.port,!ft_addr.url[0],ft_forbid_sleep_mask,res);
    // if (!state->network || ft_allow_sleep) //network在n72表示驻网状态，旧版使用错误 屏蔽
    if (ft_allow_sleep)
    {
        if (get_gb_report_version() == GB_VERSION_2025)
        {
        } else {
            #ifdef FOTON_AUTO_REG
            if (0 == ft_register && sock_status_ext(state->socket) == SOCK_STAT_OPENED)
            {
                log_o(LOG_FOTON, "goto sock_check");
                goto sock_check;
            }
            #endif
        }
        // #ifndef FOTON_EMC_CHECK
        return -1;
        // #endif
    }

    if (sock_status_ext(state->socket) == SOCK_STAT_CLOSED)
    {
        static uint64_t time = 0;

        //if (!state->suspend && !ft_data_noreport() &&
	    if (!state->suspend && 
            (time == 0 || tm_get_time() - time > FT_SERVR_TIMEOUT))
        {
            time = tm_get_time();
            log_o(LOG_FOTON, "start to connect with server");

            ft_ota_link_state = NM_OTA_LINK_FAULT;
            if(ft_check_ioTsecuSrv())
            {
                log_e(LOG_FOTON,"error return");
                return -1;//????????
            }

            log_e(LOG_FOTON, "open NM_PRIVATE_NET socket ");
            if (sock_open_ext(NM_PRIVATE_NET, state->socket, ft_addr.url, ft_addr.port) != 0)
            {
                log_e(LOG_FOTON, "open NM_PRIVATE_NET socket failed, retry later");
            }
        }
        else
        {
            ft_ota_link_state = NM_OTA_LINK_NORMAL;
        }
    }
    else if (sock_status_ext(state->socket) == SOCK_STAT_OPENED)
    {
    #ifdef FOTON_AUTO_REG
sock_check:  
	#endif
		ft_ota_link_state = NM_OTA_LINK_NORMAL;
        pthread_mutex_lock(&send_mutex);
        if (sock_error(state->socket) || sock_sync(state->socket))
        {
            log_e(LOG_FOTON, "socket error, reset protocol");
            ft_reset(state);
        }
        else
        {
            pthread_mutex_unlock(&send_mutex);
            return 0;
        }
        pthread_mutex_unlock(&send_mutex);
    }

    return -1;
}

static int ft_do_wait(ft_stat_t *state)
{
    if (!state->wait)
    {
        return 0;
    }

    if (tm_get_time() - state->waittime > FT_SERVR_TIMEOUT)
    {
        if (state->wait == PROT_LOGIN)
        {
            state->wait = 0;
            log_e(LOG_FOTON, "login time out, retry later");
            ft_reset(state);
        }
        else if (++state->retry > 3)
        {
            if (state->wait == PROT_LOGOUT)
            {
                state->login = 0;
                ft_login_stat = 0;
                SET_FT_ALLOW_SLEEP(1);
                //ft_forbid_sleep_set(FORBID_CLR,FT_FORBID_SLEEP_ID_DATA_PERRIOD);
            }

            log_e(LOG_FOTON, "communication time out, reset protocol");
            ft_reset(state);
        }
        else if (state->wait == PROT_LOGOUT)
        {
            uint8_t buf[256];
            int len, res;

            log_e(LOG_FOTON, "logout time out, retry [%d]", state->retry);

            len = ft_pack_logout(buf);
            pthread_mutex_lock(&send_mutex);
            res = sock_send_ext(state->socket, buf, len, NULL);
            protocol_dump(LOG_FOTON, "FOTON.logout.repeat", buf, len, 1);

            if (res < 0)
            {
                log_e(LOG_FOTON, "socket send error, reset protocol");
                ft_reset(state);
            }
            else if (res == 0)
            {
                log_e(LOG_FOTON, "unack list is full, send is canceled");
            }
            else
            {
                state->waittime = tm_get_time();
            }
            pthread_mutex_unlock(&send_mutex);
        }
    }

    return -1;
}

static int ft_do_caltime(ft_stat_t *state)
{
    static unsigned long long tmp_time = 0;
	if (true == dev_is_time_syn() && !ft_reCalib)
	{
		state->caltime = 1;
		return 0;
	}

    if (tmp_time == 0 || tm_get_time() - tmp_time > FT_SERVR_TIMEOUT)
    {
        uint8_t buf[256];
        int len, res;

        log_o(LOG_FOTON, "start calibration time(%d)",ft_allow_sleep);
        
        len = ft_pack_caltime(buf);
        pthread_mutex_lock(&send_mutex);
        res = sock_send_ext(state->socket, buf, len, NULL);
        protocol_dump(LOG_FOTON, "FOTON.calib.time", buf, len, 1);
        
        if (res < 0)
        {
            log_e(LOG_FOTON, "socket send error, reset protocol");
            ft_reset(state);
        }
        else if (res == 0)
        {
            log_e(LOG_FOTON, "unack list is full, send is canceled");
        }
        else
        {
            state->wait = PROT_CALTIME;
            tmp_time = tm_get_time();
            state->waittime = tm_get_time();
            ft_reCalib = 0;
        }
        pthread_mutex_unlock(&send_mutex);
    }
    
    return -1;
}

#ifdef FOTON_AUTO_REG
static void foton_force_autoregup(ft_stat_t * state);
static int ft_do_regist(ft_stat_t *state)
{
	static int regist_cnt = 0;
	static unsigned int attemp_cnt;
	
    if (get_gb_report_version() == GB_VERSION_2025)
    {
        return 0;
    } else {
        if(ft_register)
        {
            return 0;
        }
    }
	
	if(!state->regist)
	{
		uint8_t vehi_type;
		unsigned char telno[16];
		unsigned int len = 0;

//		log_e(LOG_FOTON, "ft vin is  %s\n",ft_vin);

#if 0        
        /* skip auto register, debug only 20230615 */
        foton_force_autoregup(state);
        return 0;
#endif
	    
		if (!strlen((const char*)ft_vin)
	        || 0 == memcmp(ft_vin, VIN_DEFAUTL, 17))
	    {
	        log_i(LOG_FOTON, "ft vin is invalid ,return %s\n",ft_vin);
	        return -1;
	    }

		len = sizeof(vehi_type);
	    cfg_get_eol_para(EOL_CFG_ITEM_FT_UDS_VEHICLE_TYPE, &vehi_type, &len);
	    if (0xff == vehi_type)
	    {
	        log_i(LOG_FOTON,"vehicle is invalid ,%#X, retrun ",vehi_type);
	        return -1;
	    }    

		memset(telno, 0, sizeof(telno));
		len = sizeof(telno);
		cfg_get_eol_para(EOL_CFG_ITEM_FT_SIM,telno , &len);
		
		if (!strlen((const char *)telno))
		{
			log_i(LOG_FOTON,"TEL nomber is empty,retrun");
			return -1;
		}	

		if(regist_cnt < 3)
		{
	        uint8_t buf[256];
	        int len, res;

            log_o(LOG_FOTON, " [autoreg] begin register (attempts:%u)", ++attemp_cnt);
            
	        len = ft_pack_regist(buf);
            pthread_mutex_lock(&send_mutex);
	        res = sock_send_ext(state->socket, buf, len, NULL);
	        protocol_dump(LOG_FOTON, "REGIST", buf, len, 1);
            
	        if (res < 0)
	        {
	            log_e(LOG_FOTON, "socket send error, reset protocol");
	            ft_reset(state);
	        }
	        else if (res == 0)
	        {
	            log_e(LOG_FOTON, "unack list is full, send is canceled");
	        }
	        else
	        {
				regist_cnt++;
	        }
            pthread_mutex_unlock(&send_mutex);
			return -1;
		}
		else
		{
			regist_cnt = 0;
		}
	}
    return 0;
}

static int ft_do_reg_query(ft_stat_t *state)
{
    if (get_gb_report_version() == GB_VERSION_2025)
    {
        return 0;
    } else {
        if (ft_register)
        {
            return 0;
        }
    }

	if (state->waittime == 0 || tm_get_time() - state->waittime > 5*FT_SERVR_TIMEOUT)
    {
        uint8_t buf[256];
        int len, res;

        log_o(LOG_FOTON, " [autoreg] start query register result");
        
		state->regist = 1;

        len = ft_pack_reg_query(buf);
        pthread_mutex_lock(&send_mutex);
        res = sock_send_ext(state->socket, buf, len, NULL);
        protocol_dump(LOG_FOTON, "FOTON.reg.query", buf, len, 1);
        
        if (res < 0)
        {
            log_e(LOG_FOTON, "socket send error, reset protocol");
            ft_reset(state);
        }
        else if (res == 0)
        {
            log_e(LOG_FOTON, "unack list is full, send is canceled");
        }
        else
        {
            state->wait = PROT_REGIST_QUERY;
            state->waittime = tm_get_time();
        }
        pthread_mutex_unlock(&send_mutex);
    }

    return -1;
}

static int ft_do_send_terinfo(ft_stat_t *state)
{
#if 0
	if(!state->online)
    {
		send_terinfo_cnt = 0;
		return 0;
    }

	if(send_terinfo_cnt < 3)
	{
        uint8_t buf[1024];
        int len, res;

        len = ft_pack_terinfo(buf);
        pthread_mutex_lock(&send_mutex);
        res = sock_send_ext(state->socket, buf, len, NULL);
        protocol_dump(LOG_FOTON, "SEND_TERINFO", buf, len, 1);

        if (res < 0)
        {
            log_e(LOG_FOTON, "socket send error, reset protocol");
            ft_reset(state);
        }
        else if (res == 0)
        {
            log_e(LOG_FOTON, "unack list is full, send is canceled");
        }
        else
        {
			send_terinfo_cnt++;
        }
        pthread_mutex_unlock(&send_mutex);
		return -1;
	}
#endif

    return 0;
}
#endif

static int ft_do_login(ft_stat_t *state)
{
    if (get_gb_report_version() == GB_VERSION_2025)
    {
    } else {
	#ifdef FOTON_AUTO_REG
	if(!ft_register)
    {
        return -1;
    }
	#endif
    }
	
    if (state->online)
    {
        return 0;
    }

    if (state->waittime == 0 || tm_get_time() - state->waittime > FT_LOGIN_INTV)
    {
        uint8_t buf[256];
        int len, res;

        log_e(LOG_FOTON, "start to log into server");
#if 0
	    send_terinfo_cnt = 0;
#endif
        len = ft_pack_login(buf);
        pthread_mutex_lock(&send_mutex);
        res = sock_send_ext(state->socket, buf, len, NULL);
        protocol_dump(LOG_FOTON, "FOTON.login", buf, len, 1);

        if (res < 0)
        {
            log_e(LOG_FOTON, "socket send error, reset protocol");
            ft_reset(state);
        }
        else if (res == 0)
        {
            log_e(LOG_FOTON, "unack list is full, send is canceled");
        }
        else
        {
            state->wait = PROT_LOGIN;
            state->waittime = tm_get_time();

        }
        pthread_mutex_unlock(&send_mutex);
    }
	
    return -1;
}

static int ft_do_suspend(ft_stat_t *state)
{
    if(ft_get_sms_allow_login() == 1 || ft_self_check_wakesrc_report_det() == 1 )
    {
        return 0;
    }
	#ifdef FOTON_BIGDATA
	if (state->suspend && ft_data_nosending() && ft_bigdata_nosending())
	#else
    if (state->suspend && ft_data_nosending())
	#endif 
    {
        #ifdef FOTON_AEBS_DWARN
        //if (ft_aebs_dwarn_nosending())
        if(ft_aeb_no_pending_frames())
        #endif
        {
        log_e(LOG_FOTON, "communication is suspended");
        usleep(1000);
        ft_reset(state);
        return -1;
        }
    }
    return 0;
}

static int ft_sms_do_logout(ft_stat_t *state)
{
    uint8_t buf[256];
    int len, res;
    if(!(state->online))
    {
        ft_set_sms_allow_login(0);
        ft_forbid_sleep_set(FORBID_CLR,FT_FORBID_SLEEP_ID_SMS_WAKE);
    }
    
    log_i(LOG_FOTON, "message timeout start to log out from server");
    len = ft_pack_logout(buf);
    pthread_mutex_lock(&send_mutex);
    res = sock_send_ext(state->socket, buf, len, NULL);
    protocol_dump(LOG_FOTON, "FOTON.logout.sms", buf, len, 1);

    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        ft_reset(state);
        ft_forbid_sleep_set(FORBID_CLR,FT_FORBID_SLEEP_ID_SMS_WAKE);
    }
    else if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
    else
    {
        state->wait = PROT_LOGOUT;
        state->waittime = tm_get_time();
    }
    pthread_mutex_unlock(&send_mutex);
    ft_set_sms_allow_login(0);
    return 0;
}

static int ft_do_logout(ft_stat_t *state)
{
    uint8_t onvalue; 
    unsigned int len = 1;
    uint8_t second_flag = 0;;
    static uint64_t tick64_back = 0;
    static uint64_t tick64_cur = 0;
    tick64_cur = tm_get_time()/1000;
    if(tick64_back != tick64_cur)
    {
        tick64_back = tick64_cur;
        second_flag = 1;
    }
    st_get(ST_ITEM_KL15_SIG, &onvalue, &len);
    if((second_flag)&&(!onvalue)){
        log_o(LOG_FOTON, "logout_0 = %d",onvalue);
    }
    if (logout_time != 0)
    {
        if (logout_time - login_time < 10*1000)
        {
            logout_time = tm_get_time();
            if(second_flag){
                log_o(LOG_FOTON, "logout_1= %lld", logout_time);
            }
            return 0;
        }
        else{
            logout_time = 0;
            SET_FT_ALLOW_SLEEP(1);
            //ft_forbid_sleep_set(FORBID_CLR,FT_FORBID_SLEEP_ID_DATA_PERRIOD);
            ft_allow_logout = 0;
        }

    }

    if(ft_get_doorlock_rep_st() || (ft_allow_logout == 1))
    {
        if(second_flag){
            log_o(LOG_FOTON, "logout_2= %d %d", ft_get_doorlock_rep_st(),ft_allow_logout);
        }
        return 0;
    }

// #ifdef FOTON_BIGDATA
//     if (!onvalue && (!ft_bigdata_igoff_datafinish||!ft_bigdata_readyoff_datafinish))
//     {
//         if(second_flag){
//            log_o(LOG_FOTON, "logout_3= %d %d %d", !onvalue,!ft_bigdata_igoff_datafinish,!ft_bigdata_readyoff_datafinish);
//          }
//         return 0;
//     }
//     if (ft_bigdata_charge_evt_flag)
//     {
//         if (ft_bigdata_chargeoff_datafinish == 0){
//             if(second_flag){
//                    log_o(LOG_FOTON, "logout_4");
//              }
//             return 0;
//         }
//         else      
//             ft_bigdata_charge_evt_flag = 0;
//     }
// #endif

#ifdef FOTON_AEBS_DWARN
    if (!onvalue && !ft_aebs_dwarn_datafinish)
    {
        if(second_flag){
            log_o(LOG_FOTON, "logout_5=%d %d",!onvalue,!ft_aebs_dwarn_datafinish);
        }
        return 0;
    }
#endif

    //printf(" logout: %u,%u,%u,%u,%u,%u,%u,%u,%u\n", can_sample_st(), !ft_is_allow_login, ft_data_nosending(), state->login, !ft_message_allow_login, (tm_get_time() - state->caltime) > 5000, ft_ext_data_nosending(), !ft_self_check_allow_login, ft_aebs_dwarn_nosending());

	if ((can_sample_st() == 0)&&!ft_is_allow_login && ft_data_nosending() && ft_bigdata_nosending()&& state->login
        &&!ft_message_allow_login&& (tm_get_time() - state->caltime) > 5000 && ft_ext_data_nosending()&& !ft_self_check_allow_login && !ft_remove_powerBattery_allow_login) 
    {
        if(second_flag){
            log_o(LOG_FOTON, "logout_6=%d %d %d %d %d %d %d %d %d",can_sample_st() == 0,!ft_is_allow_login,ft_data_nosending() ,ft_bigdata_nosending(),state->login,!ft_message_allow_login,(tm_get_time() - state->caltime) > 5000,ft_ext_data_nosending(),!ft_self_check_allow_login,!ft_remove_powerBattery_allow_login);
        }
    #ifdef FOTON_AEBS_DWARN
        //if (ft_aebs_dwarn_nosending())
        if (ft_aeb_no_pending_frames())
    #endif   
        {
            uint8_t buf[256];
            int len, res;
            log_o(LOG_FOTON, "start to logout_7 from server");

            len = ft_pack_logout(buf);
            pthread_mutex_lock(&send_mutex);
            res = sock_send_ext(state->socket, buf, len, NULL);
            protocol_dump(LOG_FOTON, "FOTON.logout", buf, len, 1);

            if (res < 0)
            {
                log_e(LOG_FOTON, "socket send error, reset protocol");
                ft_reset(state);
            }
            else if (res == 0)
            {
                log_e(LOG_FOTON, "unack list is full, send is canceled");
            }
            else
            {
                state->wait = PROT_LOGOUT;
                state->waittime = tm_get_time();
            }
            pthread_mutex_unlock(&send_mutex);
            return -1;
        }
    }

    return 0;
}

static int ft_do_report(ft_stat_t *state)
{
    if(ft_get_sms_allow_login() == 1)
    {
        return 0;
    }
    ft_pack_t *rpt;
    uint8_t buf[3280];

    if ((rpt = ft_data_get_pack()) != NULL &&
        (sizeof(buf) + FT_SOCKET_RSVD) <= sock_bufsz(state->socket))
    {
        int len, res;
        if (rpt->len > sizeof(buf))//节点长度溢出
        {
            log_e(LOG_FOTON, "error:rpt->len is exceeded buf,rpt->len:%u", rpt->len);
            return -1;
        }
        log_i(LOG_FOTON, "start to send report to server");

        len = ft_pack_report(buf, rpt,sizeof(buf));
        if(len < 0)
        {
            log_e(LOG_FOTON, "data len is illegal return Package");
            return -1;
        }
        pthread_mutex_lock(&send_mutex);
        res = sock_send_ext(state->socket, buf, len, ft_data_ack_pack);
        protocol_dump(LOG_FOTON, "FOTON", buf, len, 1);

        if (res < 0)
        {
            log_e(LOG_FOTON, "socket send error, reset protocol");
            ft_data_put_back(rpt);
            ft_reset(state);
            pthread_mutex_unlock(&send_mutex);
            return -1;
        }
        else if (res == 0)
        {
            log_e(LOG_FOTON, "unack list is full, send is canceled");
            ft_data_put_back(rpt);
        }
        else
        {
            ft_data_put_send(rpt);
        }
        pthread_mutex_unlock(&send_mutex);
    }
    else
    {
        if(rpt != NULL)
        {
            ft_data_put_back(rpt);
        }
    }
        
    return 0;
}
#ifdef FOTON_AEBS_DWARN
int ft_aebs_dwarn_do_send(ft_stat_t *state, ft_aebs_dwarn_pack_t *rpt)
{
    uint8_t buf[1280];
    int len = 0;
    int out_len = 0;
    len = ft_aebs_dwarn_pack_report(buf, rpt);
    out_len = sock_send_ext(state->socket, buf, len, NULL);
    protocol_dump(LOG_FOTON, "FOTON_AEBS_DWARN", buf, len, 1);
    if (out_len < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        if(NULL  != rpt)
        {
            ft_aebs_dwarn_put_back(rpt);
        }
        ft_reset(state);  
        return out_len;
    }
    else if (rpt->ack)
    {
            rpt->time = tm_get_time() + FT_SERVR_TIMEOUT*1000;
       	 	ft_aebs_dwarn_put_send(rpt);

    }
    else 
    {
       	 	ft_aebs_dwarn_put_free(rpt);
		}

    return out_len;
}
static int ft_aebs_dwarn_check_wait(ft_stat_t *state)
{
    int ret = 0;
    ft_aebs_dwarn_pack_t *rpt;
    if ((rpt = ft_aebs_dwarn_get_first_pack(&ft_aebs_dwarn_trans_lst)) != NULL)
    {
        if (tm_get_time() > rpt->time )
        {
            log_e(LOG_FOTON, "communication timeout ");
            if (++rpt->trys > 3)
            {
                log_e(LOG_FOTON, "reach the maximum retry times, reset protocol");
                rpt->trys = 0;
            }
            else
            {
                log_e(LOG_FOTON, "retry [%d]", rpt->trys);
                ret = ft_aebs_dwarn_do_send(state, rpt);
            }
        }
        else 
        {
            ft_aebs_dwarn_put_send(rpt);
        }
    }
    return ret;
}
static int ft_do_aebs_dwarn_send(ft_stat_t *state)
{
    //if(ft_get_sms_allow_login() == 1)
    //{
    //    return 0;
    //}
    ft_aebs_dwarn_pack_t *rpt;
    int res=0;
    if ((rpt = ft_aebs_dwarn_get_pack()) != NULL)/*send realtm period data*/
    {
        state->waittime = tm_get_time();
		log_i(LOG_FOTON,"foton check send pack");
        rpt->trys = 0;
        res = ft_aebs_dwarn_do_send(state, rpt);                         
    }
    return res;
}

static uint8_t sndbuf[10 * 1024];
int ft_aeb_do_send(ft_stat_t *state, ft_aeb_pack_t *rpt)
{
    int len = 0;
    int out_len = 0;
    
    len = ft_aeb_pack_report(sndbuf, rpt);
    out_len = sock_send_ext(state->socket, sndbuf, len, NULL);
    protocol_dump(LOG_FOTON, (len > 1024) ? "FOTON_AEB(partial)" : "FOTON_AEB", sndbuf, (len > 1024) ? 1024 : len, 1);
    if (out_len < 0)
    {
        log_e(LOG_FOTON, " [ft_aeb] socket send error, reset protocol");
        if(NULL != rpt)
        {
            ft_aeb_put_back(rpt);
        }
        ft_reset(state);  
        return out_len;
    }
    else if (rpt->ack)
    {
        rpt->time = tm_get_time() + FT_SERVR_TIMEOUT*1000;
        ft_aeb_put_send(rpt);
    }
    else 
    {
        ft_aeb_put_free(rpt);
    }

    return out_len;
}

static int ft_aeb_check_wait(ft_stat_t *state)
{
    int ret = 0;
    ft_aeb_pack_t * rpt;
    
    if ((rpt = ft_aeb_get_first_pack_of_t()) != NULL)
    {
        if (tm_get_time() > rpt->time )
        {
            log_e(LOG_FOTON," [ft_aeb] communication timeout");
            if (++rpt->trys > 3)
            {
                log_e(LOG_FOTON, " [ft_aeb] max retry reached, reset protocol");
                rpt->trys = 0;
            }
            else
            {
                log_e(LOG_FOTON, " [ft_aeb] retry [%d]", rpt->trys);
                ret = ft_aeb_do_send(state, rpt);
            }
        }
        else 
        {
            ft_aeb_put_send(rpt); /* potential bug here */
        }
    }
    return ret;
}

static int ft_do_aeb_send(ft_stat_t *state)
{
    ft_aeb_pack_t * rpt;
    int res = 0;
    
    if ((rpt = ft_aeb_get_pack()) != NULL)
    {
        state->waittime = tm_get_time();
        log_o(LOG_FOTON," [ft_aeb] send pack");
        rpt->trys = 0;
        res = ft_aeb_do_send(state, rpt);
    }
    return res;
}
#endif

#ifdef FOTON_BIGDATA
static int ft_do_bigdata_report(ft_stat_t *state)
{
    if(ft_get_sms_allow_login() == 1 || ft_self_check_wakesrc_report_det() == 1)
    {
        return 0;
    }
    ft_bigdata_pack_t *rpt;
    uint8_t buf[12800];
    if ((rpt = ft_bigdata_get_pack()) != NULL &&
        (sizeof(buf) + FT_SOCKET_RSVD) <= sock_bufsz(state->socket))
    {
        int len, res;
        log_i(LOG_FOTON, "start to send bigdata to server");
        len = ft_bigdata_pack_report(buf, rpt,sizeof(buf));
        if(len < 0)
        {
            log_e(LOG_FOTON, "data len is illegal return Package");
            return -1;
        }
        pthread_mutex_lock(&send_mutex);
        res = sock_send_ext(state->socket, buf, len, ft_bigdata_ack_pack);
        protocol_dump(LOG_FOTON, "FOTON-BIGDATA", buf, len, 1);
        if (res < 0)
        {
            log_e(LOG_FOTON, "socket send error, reset protocol");
            ft_bigdata_put_back(rpt);
            ft_reset(state);
            pthread_mutex_unlock(&send_mutex);
            return -1;
        }
        else if (res == 0)
        {
            log_e(LOG_FOTON, "unack list is full, send is canceled");
            ft_bigdata_put_back(rpt);
        }
        else
        {
            ft_bigdata_put_send(rpt);
        }
        pthread_mutex_unlock(&send_mutex);
    }
    return 0;
}
#endif

#ifdef FOTON_DM1
extern list_t  ft_dm1_trans_lst;
extern void ft_dm1_put_back(ft_dm1_pack_t *pack);
extern void ft_dm1_put_send(ft_dm1_pack_t *pack);
extern void ft_dm1_put_free(ft_dm1_pack_t *rpt);
extern ft_dm1_pack_t *ft_dm1_get_first_pack(list_t * list);
extern ft_dm1_pack_t *ft_dm1_get_pack(void);
extern void ft_dm1_flush_sending(void);
extern void ft_dm1_flush_realtm(void);

int ft_dm1_do_send(ft_stat_t *state, ft_dm1_pack_t *rpt)
{
    uint8_t buf[1280];
    int len = 0;
    int out_len = 0;
    
    len = ft_dm1_pack_report(buf, rpt);
    out_len = sock_send_ext(state->socket, buf, len, NULL);
    protocol_dump(LOG_FOTON, "FOTON_DM1", buf, len, 1);
    if (out_len < 0)
    {
        log_e(LOG_FOTON, "socket send dm1 error, reset protocol");
        if(NULL  != rpt)
        {
            ft_dm1_put_back(rpt);
        }
        ft_reset(state);  
        return out_len;
    }
    else if (rpt->ack)
    {

            rpt->time = tm_get_time() + FT_SERVR_TIMEOUT*1000;
       	 	ft_dm1_put_send(rpt);

    }
    else 
    {
       	 	ft_dm1_put_free(rpt);
    }       
    return out_len;
}
static int ft_dm1_check_wait(ft_stat_t *state)
{
    int ret = 0;
    ft_dm1_pack_t *rpt;
    if ((rpt = ft_dm1_get_first_pack(&ft_dm1_trans_lst)) != NULL)
    {
        if (tm_get_time() > rpt->time )
        {
            log_e(LOG_FOTON, " dm1 comm timeout ");
            if (++rpt->trys > 3)
            {
                log_e(LOG_FOTON, "reach the maximum dm1 retry times, reset protocol");
                rpt->trys = 0;
            }
            else
            {
                log_e(LOG_FOTON, "dm1 retry [%d]", rpt->trys);
                ret = ft_dm1_do_send(state, rpt);
            }
        }
        else 
        {
            ft_dm1_put_send(rpt);
        }
    }
    return ret;
}
static int ft_do_dm1_send(ft_stat_t *state)
{
    if(ft_get_sms_allow_login() == 1 || ft_self_check_wakesrc_report_det() == 1)
    {
        return 0;
    }
    ft_dm1_pack_t *rpt;
    int res=0;
    int print = 0;
    
    if ((rpt = ft_dm1_get_pack()) != NULL)
    {
        print = 1;
        state->waittime = tm_get_time();
		log_i(LOG_FOTON,"foton check dm1 send pack");
        rpt->trys = 0;
        res = ft_dm1_do_send(state, rpt);                         
    }

    if(print)
        ft_dm1_print_node_cnt();
        
    return res;
}
#endif

static int ft_makeup_pack(ft_stat_t *state, uint8_t *input, int len, int *uselen)
{
    int rlen = 0;

    while (len--)
    {
        if ((input[rlen] == '#' && input[rlen + 1] == '#') || (input[rlen] == '$' && input[rlen + 1] == '$'))
        {
            //log_o(LOG_FOTON,"input[rlen] = %c,input[rlen + 1] =%c",input[rlen],input[rlen + 1]);
            state->rcvlen  = 0;
            state->datalen = 0;
            state->rcvstep = 0;
        }

        state->rcvbuf[state->rcvlen++] = input[rlen++];
        //log_o(LOG_FOTON,"state->rcvstep is %d",state->rcvstep);
        switch (state->rcvstep)
        {
            case 0: /* read head */
                if (state->rcvlen == 22)
                {
                    state->rcvstep = 1;
                }

                break;

            case 1: /* read data length */
                state->datalen = state->datalen * 256 + input[rlen - 1];

                if (state->rcvlen == 24)
                {
                    state->rcvstep = 2;
                }

                break;

            case 2: /* read data */
                //log_o(LOG_FOTON,"state->rcvlen is %d,"state->rcvlen)
                if (state->rcvlen == 24 + state->datalen)
                {
                    state->rcvstep = 3;
                }

                break;

            case 3: /* check sum */
                state->rcvstep = -1;
                *uselen = rlen;
                return 0;

            default: /* unknown */
                state->rcvlen  = 0;
                state->datalen = 0;
                break;
        }
    }

    *uselen = rlen;
    return -1;
}

static int ft_do_receive_shell (ft_stat_t *state,unsigned char * buf,int len)
{
    int ret = 0, rlen;
    uint8_t rcvbuf[1024], *input = rcvbuf;
    log_o(LOG_FOTON,"ft_do_receive_shell is start,len is %d",len);
    memcpy(rcvbuf,buf,len);
    rlen = len;
	//protocol_dump(LOG_FOTON, "FOTON", rcvbuf, len, 0);
	
    while (ret == 0 && rlen > 0)
    {
        int uselen, type, ack, dlen;
        uint8_t *data;

        if (ft_makeup_pack(state, input, rlen, &uselen) != 0)
        {
            log_e(LOG_FOTON,"ft_makeup_pack is fail ");
            break;
        }

        rlen  -= uselen;
        input += uselen;
        protocol_dump(LOG_FOTON, "FOTON", state->rcvbuf, state->rcvlen, 0);

        if (state->rcvbuf[state->rcvlen - 1] !=
            ft_checksum(state->rcvbuf + 2, state->rcvlen - 3))
        {
            log_e(LOG_FOTON, "packet checksum error,%2x %2x",state->rcvbuf[state->rcvlen - 1],ft_checksum(state->rcvbuf + 2, state->rcvlen - 3));
            continue;
        }

        type = state->rcvbuf[2];
        ack  = state->rcvbuf[3];
        dlen = state->rcvbuf[22] * 256 + state->rcvbuf[23];
        data = state->rcvbuf + 24;

        switch (type)
        {
            case PROT_LOGIN:
                if (state->wait != PROT_LOGIN)
                {
                    log_e(LOG_FOTON, "unexpected login acknowlage");
                    break;
                }

                state->wait = 0;

                if (ack != 0x01)
                {
                    log_e(LOG_FOTON, "login is rejected");
                    break;
                }

                state->online = 1;
                state->login  = 1;
                ft_data_flush_sending();
                ft_data_flush_realtm();

				#ifdef FOTON_BIGDATA
				ft_bigdata_flush_sending();
                ft_bigdata_flush_realtm();
				#endif
                #ifdef FOTON_AEBS_DWARN
                ft_aebs_dwarn_flush_sending();
                ft_aebs_dwarn_flush_realtm();
                ft_aeb_flush_sending();
                ft_aeb_flush_realtm();
                #endif
				#ifdef FOTON_DM1
				ft_dm1_flush_sending();
                ft_dm1_flush_realtm();
                #endif
                if (++ft_regseq > 65531)
                {
                    ft_regseq = 1;
                }

                {
                    uint32_t reginf = (ft_regdate << 16) + ft_regseq;
                    rds_update_once(RDS_FOTON_REGSEQ, (unsigned char *)&reginf, sizeof(reginf));
                }

                log_o(LOG_FOTON, "login is succeed");
                break;

            case PROT_LOGOUT:
                if (state->wait != PROT_LOGOUT)
                {
                    log_e(LOG_FOTON, "unexpected logout acknowlage");
                    break;
                }

                if (ack != 0x01)
                {
                    log_e(LOG_FOTON, "logout is rejected!");
                    break;
                }

                log_o(LOG_FOTON, "logout is succeed");
                ft_reset(state);
                state->login = 0;
                //ft_forbid_sleep_set(FORBID_CLR,FT_FORBID_SLEEP_ID_DATA_PERRIOD);
                ret = -1;
                break;
				
			case PROT_REPORT:
				log_i(LOG_FOTON, "receive report ack");
				break;

			case PROT_HEART:
				log_i(LOG_FOTON, "receive heart ack");
				break;
			
			#ifdef FOTON_AUTO_REG	
            case PROT_REGIST_QUERY:
            {
                unsigned char id, value;
				uint8_t    cfg_register = 0;	
				uint32_t cfg_len = 0;                
				cfg_len = sizeof(uint8_t);
				
                id    = state->rcvbuf[31];
                value = state->rcvbuf[32];
                if(id == 0x8F)
                {
                    if(value == 1)
                    {
                        ft_register = 1;
						state->regist = 0;
						
						cfg_get_eol_para(EOL_CFG_ITEM_FOTON_REGSTAT, &cfg_register, &cfg_len);
						
                        if (cfg_register != 1)
                       	 	cfg_set_eol_para(EOL_CFG_ITEM_FOTON_REGSTAT, &ft_register, 1);
                                    
						log_o(LOG_FOTON, "regist is succeed");
						/*
						if(ft_forbid_sleep_get() == 0)
				     	{
							sock_close_ext(state->socket);
						}
						*/
                    }
                    else
                    {
                    	//state->caltime = 0;
						state->regist = 0;
                        ft_register = 0;
						
						cfg_get_eol_para(EOL_CFG_ITEM_FOTON_REGSTAT, &cfg_register, &cfg_len);
						
						if (cfg_register != 0)
							cfg_set_eol_para(EOL_CFG_ITEM_FOTON_REGSTAT, &ft_register, 1);
						log_o(LOG_FOTON, "regist is failed");
                    }
					state->wait = 0;
					state->waittime = 0;
                    ret = 1;
                }
                break;
            }
             #endif
			 
            case PROT_CALTIME:
            {
                RTCTIME tsptime;
                if (state->wait != PROT_CALTIME)
                {
                    log_e(LOG_FOTON, "unexpected time-calibration acknowlage");
                    break;
                }

                if (ack != 0x01)
                {
                    log_e(LOG_FOTON, "time-calibration is rejected!");
                    break ;
                }

                state->wait     = 0;
                state->waittime = 0;
                state->caltime  = 1;
                tsptime.year = 2000 + state->rcvbuf[24];
                tsptime.mon  = state->rcvbuf[25];
                tsptime.mday = state->rcvbuf[26];
                tsptime.hour = state->rcvbuf[27];
                tsptime.min  = state->rcvbuf[28];
                tsptime.sec  = state->rcvbuf[29];
                #ifdef FUNC_CAR_38
                dev_syn_time(&tsptime, TSP_TIME_SOURCE);
                #endif
                log_o(LOG_FOTON, "time-calibration succeed sec=%d",tsptime.sec);
                break;
            }
            case PROT_QUREY:
                log_i(LOG_FOTON, "receive query command");
                ret = ft_handle_query(state, data, dlen);
                break;

            case PROT_SETUP:
                log_o(LOG_FOTON, "receive setup command");
                ret = ft_handle_setup(state, data, dlen);
                break;

            case PROT_CONTRL:
                log_i(LOG_FOTON, "receive control command");
                ret = ft_handle_control(state, data, dlen);
                break;



            case PROT_CUST_DOMN:
                {
                    log_i(LOG_FOTON, "receive custom command,data[11]=0x%x,data[12]=0x%x",data[11],data[12]);
                    if((0x01 == data[11])&&(0x01 == data[12]))
                    {
                        ret = ft_handle_remotediag(state, data, dlen);
                    }
#if TERMINAL_MANAGE
                    else if(data[11] == 0x4)
                    {
                        ft_handle_terminal_manage(state, data, dlen);
                    }
#endif
#if FOTON_FULLDATA_ACQ
                    else if(data[11] == 0x09 && data[12] == 0x84)
                    {
                        fda_net_handleCmd(data, dlen);
                    }
#endif
#ifdef FOTON_CCS
                    else if(data[11] == 0x05 && data[12] == 0x01)
                    {
                        
                    }
#endif
                    else
                    {
#if defined(FOTON_AEBS_DWARN) || defined(FOTON_DM1)
                        ret = ft_handle_custcom_cmd(state, data, dlen); 
#endif
                    } 
                }
                break;

            case PROT_LOCK:
                log_i(LOG_FOTON, "receive Financial lock car command");
                ret = ft_handle_lock(state, data, dlen);
            break;
            case PROT_LOCK_ACK:
                log_i(LOG_FOTON, "receive Financial lock car ack");
                break;
            case PROT_CUST_ACK:
                log_i(LOG_FOTON, "receive custom generic ack");
                break;
            default:
                log_i(LOG_FOTON, "receive unknown packet");
                break;
        }
    }

    return ret;
}


static int ft_do_receive(ft_stat_t *state)
{
    int ret = 0, rlen;
    uint8_t rcvbuf[1024], *input = rcvbuf;

    if ((rlen = sock_recv_ext(state->socket, rcvbuf, sizeof(rcvbuf))) < 0)
        {
            log_e(LOG_FOTON, "socket recv error: %s", strerror(errno));
            log_e(LOG_FOTON, "socket recv error, reset protocol");
            ft_reset(state);
            return -1;
        }
	//protocol_dump(LOG_FOTON, "FOTON", state->rcvbuf, rlen, 0);
	
    while (ret == 0 && rlen > 0)
    {
        int uselen, type, ack, dlen;
        uint8_t *data;

        if (ft_makeup_pack(state, input, rlen, &uselen) != 0)
        {
            break;
        }

        rlen  -= uselen;
        input += uselen;
        protocol_dump(LOG_FOTON, "FOTON", state->rcvbuf, state->rcvlen, 0);

        if (state->rcvbuf[state->rcvlen - 1] !=
            ft_checksum(state->rcvbuf + 2, state->rcvlen - 3))
        {
            log_e(LOG_FOTON, "packet checksum error");
            continue;
        }

        type = state->rcvbuf[2];
        ack  = state->rcvbuf[3];
        dlen = state->rcvbuf[22] * 256 + state->rcvbuf[23];
        data = state->rcvbuf + 24;

        switch (type)
        {
            case PROT_LOGIN:
                if (state->wait != PROT_LOGIN)
                {
                    log_e(LOG_FOTON, "unexpected login acknowlage");
                    break;
                }

                state->wait = 0;

                if (ack != 0x01)
                {
                    log_e(LOG_FOTON, "login is rejected");
                    break;
                }

                state->online = 1;
                ft_login_stat = 1;
                state->login  = 1;
                ft_data_flush_sending();
                ft_data_flush_realtm();

				#ifdef FOTON_BIGDATA
				ft_bigdata_flush_sending();
                ft_bigdata_flush_realtm();
				#endif
                #ifdef FOTON_AEBS_DWARN
                ft_aebs_dwarn_flush_sending();
                ft_aebs_dwarn_flush_realtm();
                ft_aeb_flush_sending();
                ft_aeb_flush_realtm();
                #endif
				#ifdef FOTON_DM1
				ft_dm1_flush_sending();
                ft_dm1_flush_realtm();
                #endif
                if (++ft_regseq > 65531)
                {
                    ft_regseq = 1;
                }
                log_o(LOG_FOTON, "login is succeed");

                if(ft_get_sms_allow_login())
                {
                    state->heartintv = tm_get_time();
                    log_o(LOG_FOTON,"message allow login %llu",state->heartintv);
                }
            #ifdef FUNC_CAR_38
                {
                    uint32_t reginf = (ft_regdate << 16) + ft_regseq;
                    rds_update_once(RDS_FOTON_REGSEQ, (unsigned char *)&reginf, sizeof(reginf));
                }

            #endif
                break;

            case PROT_LOGOUT:
                if (state->wait != PROT_LOGOUT)
                {
                    log_e(LOG_FOTON, "unexpected logout acknowlage");
                    break;
                }

                if (ack != 0x01)
                {
                    log_e(LOG_FOTON, "logout is rejected!");
                    break;
                }

                log_o(LOG_FOTON, "logout is succeed");
                ft_reset(state);
                state->login = 0;
                ft_login_stat = 0;
                SET_FT_ALLOW_SLEEP(1);
                // state->online = 0;
                //ft_forbid_sleep_set(FORBID_CLR,FT_FORBID_SLEEP_ID_DATA_PERRIOD);
                ret = -1;
                break;
				
			case PROT_REPORT:
				log_i(LOG_FOTON, "receive report ack");
				break;

			case PROT_HEART:
				log_i(LOG_FOTON, "receive heart ack");
				break;
			
			#ifdef FOTON_AUTO_REG	
            case PROT_REGIST_QUERY:
            {
                unsigned char id, value;
				uint8_t    cfg_register = 0;	
				uint32_t cfg_len = 0;                
				cfg_len = sizeof(uint8_t);
				
                id    = state->rcvbuf[31];
                value = state->rcvbuf[32];
                if(id == 0x8F)
                {
                    if(value == 1)
                    {
                        ft_register = 1;
						state->regist = 0;
						
						cfg_get_eol_para(EOL_CFG_ITEM_FOTON_REGSTAT, &cfg_register, &cfg_len);
						
                        if (cfg_register != 1)
                       	 	cfg_set_eol_para(EOL_CFG_ITEM_FOTON_REGSTAT, &ft_register, 1);
                                    
						log_o(LOG_FOTON, "regist is succeed");
						/*
						if(ft_forbid_sleep_get() == 0)
				     	{
							sock_close_ext(state->socket);
						}
						*/
                    }
                    else
                    {
                    	//state->caltime = 0;
						state->regist = 0;
                        ft_register = 0;
						
						cfg_get_eol_para(EOL_CFG_ITEM_FOTON_REGSTAT, &cfg_register, &cfg_len);
						
						if (cfg_register != 0)
							cfg_set_eol_para(EOL_CFG_ITEM_FOTON_REGSTAT, &ft_register, 1);
						log_o(LOG_FOTON, "regist is failed");
                    }
					state->wait = 0;
					state->waittime = 0;
                    ret = 1;
                }
                break;
            }
             #endif
			 
            case PROT_CALTIME:
            {
                RTCTIME tsptime = {0};
                if (state->wait != PROT_CALTIME)
                {
                    log_e(LOG_FOTON, "unexpected time-calibration acknowlage");
                    break;
                }

                if (ack != 0x01)
                {
                    log_e(LOG_FOTON, "time-calibration is rejected!");
                    break ;
                }

                state->wait     = 0;
                state->waittime = 0;
                state->caltime  = 1;
                tsptime.year = 2000 + state->rcvbuf[24];
                tsptime.mon  = state->rcvbuf[25];
                tsptime.mday = state->rcvbuf[26];
                tsptime.hour = state->rcvbuf[27];
                tsptime.min  = state->rcvbuf[28];
                tsptime.sec  = state->rcvbuf[29];
                #ifdef FUNC_CAR_38
                dev_syn_time(&tsptime, TSP_TIME_SOURCE);
                #endif
                struct tm settime ;
                memset(&settime,0,sizeof(settime));
                settime.tm_year = tsptime.year - 1900;
                settime.tm_mon  = tsptime.mon -1 ;
                settime.tm_mday = tsptime.mday;
                settime.tm_hour = tsptime.hour;
                settime.tm_min  = tsptime.min;
                settime.tm_sec  = tsptime.sec;
                ret = inst_synctime_set(&settime);

                log_o(LOG_FOTON, "formal time-calibration succeed hour=%d",tsptime.hour);
                break;
            }
            case PROT_QUREY:
                log_i(LOG_FOTON, "receive query command");
                ret = ft_handle_query(state, data, dlen);
                if(ft_get_sms_allow_login())
                {
                    log_i(LOG_FOTON,"ft_get_sms_allow_login PROT_QUREY reset sms_waketimer");
                    ft_sms_waketimer_reset();
                }
                break;

            case PROT_SETUP:
                log_i(LOG_FOTON, "receive setup command");
                ret = ft_handle_setup(state, data, dlen);
                if(ft_get_sms_allow_login())
                {
                    log_i(LOG_FOTON,"ft_get_sms_allow_login PROT_SETUP reset sms_waketimer");
                    ft_sms_waketimer_reset();
                    state->heartintv = tm_get_time();
                }

                break;

            case PROT_CONTRL:
                log_i(LOG_FOTON, "receive control command");
                ret = ft_handle_control(state, data, dlen);
                if(ft_get_sms_allow_login())
                {
                    log_i(LOG_FOTON,"ft_get_sms_allow_login PROT_CONTRL reset sms_waketimer");
                    ft_sms_waketimer_reset();
                    state->heartintv = tm_get_time();
                }
                break;

            case PROT_CUST_DOMN: // 0x84
                {
                    log_i(LOG_FOTON, "receive custom command,data[11]=0x%x,data[12]=0x%x",data[11],data[12]);
                    uint16_t cust_msgid = (*(data + 11) << 8) + *(data + 12);
                    log_i(LOG_FOTON, "receive custom command:0x%04X", cust_msgid);
                    if (cust_msgid == FOTA_CUST_MSGID_TASK_NTFY)
                    {                      
                        fota_tsp_recv_proc(state, data, dlen, ack);
                    }
                    else if((0x01 == data[11])&&(0x01 == data[12]))
                    {
                        ret = ft_handle_remotediag(state, data, dlen);
                    }
#if TERMINAL_MANAGE
                    else if(data[11] == 0x4)
                    {
                        ft_handle_terminal_manage(state, data, dlen);
                    }
#endif
#if FOTON_FULLDATA_ACQ
                    else if(data[11] == 0x09 && data[12] == 0x84)
                    {
                        fda_net_handleCmd(data, dlen);
                    }
#endif
#ifdef FOTON_CCS
                    else if(data[11] == 0x05 && data[12] == 0x01)
                    {
                        ccs_table_set(data, dlen);
                    }
                    else if(data[11] == 0x05 && data[12] == 0x03)
                    {
                        ccs_table_get(data, dlen);
                    }
#endif
                    else if(cust_msgid == TSPTOTBOX_CONTROL_CMD_NEW) 
                    {
                        //log_i(LOG_FOTON, "receive remote control CMD, control_cmdid:0x%04X", cust_msgid);
                        Inst_ft_lcctrl_recv_proc( cust_msgid, data, dlen );
                    }
                    else
                    {
#if defined(FOTON_AEBS_DWARN) || defined(FOTON_DM1)
                        ret = ft_handle_custcom_cmd(state, data, dlen); 
#endif
                    } 
                }
            
                if(ret == 0 && ft_get_sms_allow_login())
                {
                    log_i(LOG_FOTON,"ft_get_sms_allow_login PROT_CUST_DOMN reset sms_waketimer");
                    ft_sms_waketimer_reset();
                    state->heartintv = tm_get_time();
                }
                else if(ret != -1)
                {
                    ret = 0;
                }

                break;

#if 1
			case PROT_LOCK:
				log_i(LOG_FOTON, "receive Financial lock car command");
				ret = ft_handle_lock(state, data, dlen);
                if(ft_get_sms_allow_login())
                {
                    log_i(LOG_FOTON,"ft_get_sms_allow_login PROT_LOCK reset sms_waketimer");
                    ft_sms_waketimer_reset();
                    state->heartintv = tm_get_time();
                }
                break;
#endif

			case PROT_LOCK_ACK:
				log_i(LOG_FOTON, "receive Financial lock car ack");
				break;
            
			case PROT_CUST_ACK:
				{
                    uint16_t cust_msgid = (*(data + 11) << 8) + *(data + 12);
                    log_i(LOG_FOTON, "receive custom generic ack, cust_msgid:0x%04X", cust_msgid);
                    if (cust_msgid == FOTA_CUST_MSGID_VEHI_INFO ||
                        cust_msgid == FOTA_CUST_MSGID_UPGST_RPT)
                    {
                        fota_tsp_recv_proc(state, data, dlen, ack);
                    }
                }
                {
#if FOTON_FULLDATA_ACQ
                    if(data[11] == 0x89 && data[12] == 0x85)
                    {
                        fda_net_confirmSync();
                    }
#endif
                }
#ifdef FOTON_DRIVE_BEHAVIOR
                {
                    if(data[11] == 0x07 && data[12] == 0x85)
                    {
                        drb_tsp_confirm();
                    }
                }
#endif

#ifdef FOTON_CCS
                {
                    if(data[11] == 0x85 && data[12] == 0x02)
                    {
                        ccs_report_confirm();
                    }
                }
#endif
                break;
            default:
                log_i(LOG_FOTON, "receive unknown packet");
                break;
        }
    }

    return ret;
}

static int ft_handle_setup_test(uint8_t *data, int len)
{
    int slen;
    uint8_t sdata[64];
    uint8_t can_sample_flag=0,can_sample_type=0,can_sample_channel=0,can_sample_id_num=0;
    uint8_t can_sample_id_index=0,i;
    uint32_t can_sample_id;
    ft_can_sample_para_set_t can_sample_para_set;
    int ret;
    uint8_t task_num;
    ft_stat_t state;

    memset(&can_sample_para_set,0,sizeof(ft_can_sample_para_set_t));

    if (len < 7)
    {
        return 0;
    }

    if (get_gb_report_version() == GB_VERSION_2025)
    {
        slen = ft_pack_head_2025(PROT_SETUP, 0x01, sdata);
    } else {
        slen = ft_pack_head(PROT_SETUP, 0x01, sdata);
    }
    sdata[slen++] = 0;
    sdata[slen++] = 6;
    memcpy(sdata + slen, data, 6);
    data += 6;
    slen += 6;
#if 0
    if (ft_check_setup(data, len - 6))
    {
        sdata[3] = 0x02;
    }
#endif
//    else
//    {
        volatile int clen/*, tmpint*/;
        int urllen = 0, curllen = 0;
        char tmpstr[256] = {0};
		unsigned char gbswitch = 0, gburllen = 0;
		unsigned short port;
		char tmpstr0[256] = {0};
		unsigned char gbswitch0 = 0, gburllen0 = 0;
		unsigned short port0;
		char tmpstr1[256] = {0};
		unsigned char gbswitch1 = 0, gburllen1 = 0;
		unsigned short port1;
		
		
        for (len -= 7, data++, clen = 0; len > 0; data += clen, len -= clen)
        {
            switch (*data)
            {
                /* local storage period */
                case 0x01:

                /* warnning report period */
                case 0x03:

                /* terminal timeout */
                case 0x0a:
                    clen = 3;
                    break;

                /* normal report period */
                case 0x02:
                    ft_set_datintv(((uint16_t)data[1] <<8) + data[2]);
                    clen = 3;
                    break;

                /* server address length */
                case 0x04:
                    urllen = data[1];
                    log_i(LOG_FOTON,"server address length:%d",urllen);
                    clen = 2;
                    break;

                /* server address */
                case 0x05:
                {
					memset(tmpstr ,0,sizeof(tmpstr) );
                    memcpy(tmpstr, data + 1, urllen);
                    tmpstr[urllen] = 0;
                    log_i(LOG_FOTON,"server address:%s",tmpstr);
                    //ft_set_addr(tmpstr, ft_addr.port);
                    clen = urllen + 1;
                    break;
                }
                /* server port */
                case 0x06:
                {	
					port = ((uint16_t)data[1] << 8) + data[2];
                    log_i(LOG_FOTON,"server port:%d",port);
					
					if (strlen(tmpstr))
                   		ft_set_addr(tmpstr, port);
					else
						log_i(LOG_FOTON,"server address is empty");
                    clen = 3;
                    break;
                }

                /* heart beat period */
                case 0x09:
                    //ft_set_hbtintv(data[1]);
                    clen = 2;
                    break;

                /* server timeout */
                case 0x0b:
                    ft_set_timeout(((uint16_t)data[1] <<8)+ data[2]);
                    clen = 3;
                    break;

                /* relogin period */
                case 0x0c:
                    ft_set_regintv(data[1]);
                    clen = 2;
                    break;

                /* common server address length */
                case 0x0d:
                    curllen = data[1];
                    clen = 2;
                    break;

                /* common server address */
                case 0x0e:
                    clen = curllen + 1;
                    break;

                /* common server port */
                case 0x0f:
                    clen = 3;
                    break;

                case 0x10:
                    clen = 2;
                    break;

                /* VIN */
                case 0x80:
                {
					memcpy(tmpstr, data + 1, 17);
                    tmpstr[17] = 0;
                    ft_set_vin(tmpstr);
                    clen = 18;
                    break;
                }

				case 0x8B:
					gbswitch =  data[1];
					if(!gbswitch)
					{
						gb_set_addr("", 0);
					}
					clen = 2;
					break;
				case 0x8C:
					gburllen = data[1];
					clen = 2;
					break;
				case 0x8D:
                    memset(tmpstr ,0,sizeof(tmpstr) );
					memcpy(tmpstr, data+1, gburllen);
					clen = gburllen + 1;
					break;
				case 0x8E:
					port = (data[1]<<8) + data[2];
					if(gbswitch)
					{
						gb_set_addr(tmpstr, port);
					}
					clen = 3;
					break;
					
                /* nevlink0 setup as per "the second extended tsp link" requirement */
				case 0x90:
					gbswitch0 =  data[1];
					if(!gbswitch0)
					{
						nevlink1_set_addr("", 0);
					}
					clen = 2;
					break;
				case 0x91:
					gburllen0 = data[1];
					clen = 2;
					break;
				case 0x92:
                    memset(tmpstr0 ,0,sizeof(tmpstr0) );
					memcpy(tmpstr0, data+1, gburllen0);
					clen = gburllen0 + 1;
					break;
				case 0x93:
					port0 = (data[1]<<8) + data[2];
					if(gbswitch0)
					{
						nevlink0_set_addr(tmpstr0, port0);
					}
					clen = 3;
					break;

			    /* nevlink1 setup as per "the third extended tsp link" requirement */
				case 0x94:
					gbswitch1 =  data[1];
					if(!gbswitch1)
					{
						nevlink1_set_addr("", 0);
					}
					clen = 2;
					break;
				case 0x95:
					gburllen1 = data[1];
					clen = 2;
					break;
				case 0x96:
                    memset(tmpstr1 ,0,sizeof(tmpstr1) );
					memcpy(tmpstr1, data+1, gburllen1);
					clen = gburllen1 + 1;
					break;
				case 0x97:
					port1 = (data[1]<<8) + data[2];
					if(gbswitch1)
					{
						nevlink1_set_addr(tmpstr1, port1);
					}
					clen = 3;
					break;
					
				#if 0
                /* log storage */
                case 0x84:
                    clen = 3;
                    break;
                 #endif                 
                 
                case 0xA0:
                    can_sample_type = data[1];
                    if((can_sample_type != 0x01) && (can_sample_type != 0x02))
                    {
                        can_sample_para_set.can_sample_type = FT_CAN_SAMPLE_INVALID;
                    }
                    else
                    {
                        if(can_sample_type == 0x01)
                        {
                            can_sample_para_set.can_sample_type = FT_CAN_SAMPLE_MULTI_ID;
                        }
                        else
                        {
                            can_sample_para_set.can_sample_type = FT_CAN_SAMPLE_ALL_ID;
                        }
                    }
                    can_sample_flag |= 1 << 0;
                    clen = 2;
                    log_i(LOG_FOTON, "A0 can_sample_flag = %d",can_sample_flag);
                    break;

                /*can sample channel*/
                case 0xA1:
                    can_sample_channel = data[1];
                    can_sample_para_set.can1_sample_enable = (can_sample_channel & 0x01) >> 0;
                    can_sample_para_set.can2_sample_enable = (can_sample_channel & 0x02) >> 1;
                    can_sample_para_set.can3_sample_enable = (can_sample_channel & 0x04) >> 2;
                    can_sample_para_set.can4_sample_enable = (can_sample_channel & 0x08) >> 3;
                    can_sample_flag |= 1 << 1;
                    clen = 2;
                    log_i(LOG_FOTON, "A1 can_sample_flag = %d",can_sample_flag);
                    break;

                /*can sample id number*/
                case 0xA2:
                    {
                        can_sample_id_num = data[1];
                        if((can_sample_id_num > 250) || (can_sample_id_num == 0))
                        {
                            can_sample_id_num = 0;
                        }
                        can_sample_para_set.can_sample_id_num = can_sample_id_num;
                        can_sample_flag |= 1 << 2;
                        clen = 2;
                        log_i(LOG_FOTON, "A2 can_sample_flag = %d",can_sample_flag);
                    }
                    break;

                /*can sample id*/
                case 0xA3:
                    can_sample_id = (data[1] << 24) | (data[2] << 16) | (data[3] << 8) | data[4];
                    can_sample_para_set.can_sample_id[can_sample_id_index++] = can_sample_id;
                    can_sample_flag |= 1 << 3;
                    clen = 5;
                    log_i(LOG_FOTON, "A3 can_sample_flag = %d",can_sample_flag);
                    break;

                /*can sample count each id number*/
                case 0xA4:
                    can_sample_para_set.can_sample_count_each_id = data[1];
                    can_sample_flag |= 1 << 4;
                    clen = 2;
                    log_i(LOG_FOTON, "A4 can_sample_flag = %d",can_sample_flag);
                    break;

                /*can sample total time*/
                case 0xA5:
                    can_sample_para_set.can_sample_total_time = data[1];
                    if((can_sample_para_set.can_sample_total_time == 0) || (can_sample_para_set.can_sample_total_time > 240))
                    {
                        can_sample_para_set.can_sample_total_time = 0;
                    }
                    can_sample_flag |= 1 << 5;
                    clen = 2;
                    log_i(LOG_FOTON, "A5 can_sample_flag = %d",can_sample_flag);
                    break;
                
                default:
                    log_e(LOG_FOTON , "Unsupport setid (%20X)",*data);
                    break;
                
            }
        }
//    }
    log_i(LOG_FOTON, "can_sample_flag = %d",can_sample_flag);
    if((can_sample_flag != 0x00) && (can_sample_flag != 0x1F) && (can_sample_flag != 0x23))
    {
        log_e(LOG_FOTON, "wrong can sample para set event");
        sdata[3] = 0x02;
    }
    else if((can_sample_flag == 0x1F) || (can_sample_flag == 0x23))
    {
        if(can_sample_flag == 0x1F)
        {
            if((can_sample_para_set.can_sample_id_num == can_sample_id_index)  && (can_sample_para_set.can_sample_type == FT_CAN_SAMPLE_MULTI_ID))
            {
                if((can_sample_para_set.can_sample_id_num > 0) && ((can_sample_para_set.sample_channel & 0x0F) > 0) && (can_sample_para_set.can_sample_count_each_id > 0))
                {
                    for(i=0;i<can_sample_id_index;i++)
                    {
                        if((((can_sample_para_set.can_sample_id[i] & 0x0FFFFFFF) > 0x7FF) && ((can_sample_para_set.can_sample_id[i] & 0x20000000) != 0x20000000))
                            || ((can_sample_para_set.can_sample_id[i] <= 0x7FF) && ((can_sample_para_set.can_sample_id[i] & 0x20000000) != 0x00000000)))
                        {
                            sdata[3] = 0x02;
                            log_i(LOG_FOTON, "multi id can sample para id para and id not matching,id=%#x,i=%d",can_sample_para_set.can_sample_id[i],i);
                            break;
                        }
                    }
                    if(i == can_sample_id_index)
                    {
                        log_i(LOG_FOTON, "multi id can sample para set OK");
                        memcpy(can_sample_para_set.can_start_time,sdata+24,6);
                        if((ret = insert_can_sample_task(can_sample_para_set,&task_num)) != 0)
                        {
                            if(ret == -1)
                            {
                                log_e(LOG_FOTON, "can_sample_task_buff is full");
                            }
                            else if(ret == -2)
                            {
                                log_e(LOG_FOTON, "start can_sample_task timer failed");
                            }
                            sdata[3] = 0x02;
                        }
                        else
                        {
                            state.socket = sock_tmp;
                            pthread_t curl_https_tid;
            				pthread_attr_t ta;
                			pthread_attr_init(&ta);
                			pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);
                				/* create thread and monitor the incoming data */
            	   			ret = pthread_create(&curl_https_tid, &ta, (void *)can_sample_send[task_num], (void *)&state);
            	
                			if (ret != 0)
                			{
            					log_e(LOG_FOTON, "pthread_create get_file_https failed");
                			}
                        }
                    }
                }
                else
                {
                    sdata[3] = 0x02;
                    log_e(LOG_FOTON, "multi id can sample para set NOK");
                }
            }
            else
            {
                    sdata[3] = 0x02;
                    log_e(LOG_FOTON, "multi id can sample para set id_num or type is wrong");
            }
        }
        else
        {
            if(can_sample_para_set.can_sample_type == FT_CAN_SAMPLE_ALL_ID)
            {
                if(((can_sample_para_set.sample_channel & 0x0F) > 0) && (can_sample_para_set.can_sample_total_time > 0))
                {
                    log_i(LOG_FOTON, "all id can sample para set OK");
                    memcpy(can_sample_para_set.can_start_time,sdata+24,6);
                    if((ret = insert_can_sample_task(can_sample_para_set,&task_num)) != 0)
                    {
                        if(ret == -1)
                        {
                            log_e(LOG_FOTON, "can_sample_task_buff is full");
                        }
                        else if(ret == -2)
                        {
                            log_e(LOG_FOTON, "start can_sample_task timer failed");
                        }
                    }
                    else
                    {
                        state.socket = sock_tmp;
                        pthread_t curl_https_tid;
            			pthread_attr_t ta;
                		pthread_attr_init(&ta);
                		pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);
                		/* create thread and monitor the incoming data */
            	   		ret = pthread_create(&curl_https_tid, &ta, (void *)can_sample_send[task_num], (void *)&state);
            	
                		if (ret != 0)
                		{
            				log_e(LOG_FOTON, "pthread_create get_file_https failed");
                		}
                    }
                }
                else
                {
                    sdata[3] = 0x02;
                    log_e(LOG_FOTON, "all id can sample para set NOK");
                }
            }
            else
            {
                sdata[3] = 0x02;
                log_e(LOG_FOTON, "all id can sample para set type is wrong");
            }
        }
    }
    else
    {
        log_i(LOG_FOTON, "no can sample para set event");
    }

    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;
//    res = sock_send_ext(state->socket, sdata, slen, NULL);
    protocol_dump(LOG_FOTON, "FOTON", sdata, slen, 1);


    return 0;
}

int ft_do_receive_test(uint8_t *rcvbuf)
{
    int ret = 0;
    uint8_t *data;
    int type, dlen;
//    int ack;

    type = rcvbuf[2];
//    ack  = rcvbuf[3];
    dlen = rcvbuf[22] * 256 + rcvbuf[23];
    data = rcvbuf + 24;
    log_i(LOG_FOTON, "type[%#x],dlen[%d],data[0] [%#x],data[1] [%#x]",type,dlen,data[0],data[1]);
    

    switch (type)
    {
        case PROT_SETUP:
            log_i(LOG_FOTON, "receive setup command");
            ret = ft_handle_setup_test(data, dlen);
            break;

        default:
            log_i(LOG_FOTON, "receive unknown packet");
            break;
    }

    return ret;
}

static int ft_do_config(ft_stat_t *state, ft_cfg_t *cfg)
{
    switch (cfg->cfgid)
    {
        case FT_CFG_ADDR:
        {
			#ifdef FOTON_AUTO_REG
			ft_register = 0;
			cfg_set_eol_para(EOL_CFG_ITEM_FOTON_REGSTAT, &ft_register, 1);
			#endif

			if (cfg_set_para(CFG_ITEM_FOTON_URL, cfg->addr.url, sizeof(cfg->addr.url)) ||
                cfg_set_para(CFG_ITEM_FOTON_PORT, &cfg->addr.port, sizeof(cfg->addr.port)))
            {
                log_e(LOG_FOTON, "save server address failed");
                return -1;
            }

            memcpy(&ft_addr, &cfg->addr, sizeof(cfg->addr));
            ft_reset(state);
            break;
        }

        case FT_CFG_VIN:
		{
			#ifdef FOTON_AUTO_REG
			
			ft_register = 0;
			cfg_set_eol_para(EOL_CFG_ITEM_FOTON_REGSTAT, &ft_register, 1);

            #endif

			
            strcpy(ft_vin, cfg->vin);
            ft_reset(state);
            first_reported_flag =  0;
            set_tsp_port_by_pki_enable();

            ft_send_lcctrl_vin_change();
            break;
        }

		case FT_CFG_SIM:
		{
			unsigned char status = 0;
			#ifdef FOTON_AUTO_REG
			if (cfg_set_eol_para(EOL_CFG_ITEM_FT_SIM, &status, sizeof(status)))
			#else
			if (cfg_set_para(CFG_ITEM_FT_SIM, &status, sizeof(status)))
			#endif
            {
                log_e(LOG_FOTON, "save ft sim failed");
                return -1;
            }
	//		ft_register = 0;
			ft_reset(state);
			break;
		}
			
		case FT_CFG_FTPORT:
		{
			unsigned char status = 0;
			#ifdef FOTON_AUTO_REG
			if (cfg_set_eol_para(EOL_CFG_ITEM_FT_PORT, &status, sizeof(status)))
			#else
			if (cfg_set_para(CFG_ITEM_FT_PORT, &status, sizeof(status)))
			#endif
            {
                log_e(LOG_FOTON, "save heart bate failed");
                return -1;
            }
		//	ft_register = 0;
			ft_reset(state);
			break;
		}

        case FT_CFG_REGINTV:
            if (cfg_set_para(CFG_ITEM_FOTON_REGINTV, &cfg->regintv, sizeof(cfg->regintv)))
            {
                log_e(LOG_FOTON, "save login period failed");
                return -1;
            }

            ft_regintv = cfg->regintv;
            break;

        case FT_CFG_TIMEOUT:
            if (cfg_set_para(CFG_ITEM_FOTON_TIMEOUT, &cfg->timeout, sizeof(cfg->timeout)))
            {
                log_e(LOG_FOTON, "save communication timeout failed");
                return -1;
            }

            ft_timeout = cfg->timeout;
            break;

        case FT_CFG_DATINTV:
            if (cfg_set_para(CFG_ITEM_FOTON_INTERVAL, &cfg->datintv, sizeof(cfg->datintv)))
            {
                log_e(LOG_FOTON, "save report period failed");
                return -1;
            }

            ft_data_set_intv(cfg->datintv);
            gb_do_config_regintv(cfg->datintv);
            gb_do_config_regintv0(cfg->datintv);
            gb_do_config_regintv1(cfg->datintv);
            break;
        case FT_CFG_RESET_NET:
            ft_reset(state);
            break;
        case FT_CFG_CARTYPE:
            ft_set_cartype(cfg->cartype);
            break;
   	}
	return 0;
}
static int ft_shell_settid(int argc, const char **argv)
{
    if (argc != 1)
    {
        shellprintf(" usage: ftsettid <xxx>\r\n");
        return -1;
    }

    if (strlen(argv[0]) != 7)
    {
        shellprintf(" error: tid must be 7 charactores\r\n");
        return -1;
    }
    #ifdef FOTON_AUTO_REG
    if (cfg_set_eol_para(EOL_CFG_ITEM_FT_TID, (char *)argv[0], strlen(argv[0])))
	#else
	if (cfg_set_para(CFG_ITEM_FT_TID, (char *)argv[0], strlen(argv[0])))
	#endif
	{
        shellprintf(" save Terminal id failed\r\n");
        return -2;
    }
    shellprintf(" save ok\r\n");

    return 0;
}

static int ft_shell_setsim(int argc, const char **argv)
{
	char sim[13] = {0};
    if (argc != 1)
    {
        shellprintf(" usage: ftsetsim <xxx>\r\n");
        return -1;
    }

    if (strlen(argv[0]) > 13)
    {
        shellprintf(" error: sim must less than 13 charactores\r\n");
        return -1;
    }

	memcpy(sim, (char *)argv[0], strlen(argv[0]));	
	#ifdef FOTON_AUTO_REG
	if (cfg_set_eol_para(EOL_CFG_ITEM_FT_SIM, sim, 13))
    #else
	if (cfg_set_para(CFG_ITEM_FT_SIM, sim, 13))
	#endif
	{
        shellprintf(" save sim id failed\r\n");
        return -2;
    }
    shellprintf(" save ok\r\n");

    return 0;
}

static int ft_shell_setdtn(int argc, const char **argv)
{
    if (argc != 1)
    {
        shellprintf(" usage: ftsetdtn <xxx>\r\n");
        return -1;
    }

    if (strlen(argv[0]) != 29)
    {
        shellprintf(" error: dtn must be 29 charactores\r\n");
        return -1;
    }
	#ifdef FOTON_AUTO_REG
    if (cfg_set_eol_para(EOL_CFG_ITEM_FT_DTN, (char *)argv[0], strlen(argv[0]))) 
    #else
	if (cfg_set_para(CFG_ITEM_FT_DTN, (char *)argv[0], strlen(argv[0])))
    #endif
	{
        shellprintf(" save devices ID failed\r\n");
        return -2;
    }
    shellprintf(" save ok\r\n");

    return 0;
}

static int ft_shell_setdevtype(int argc, const char **argv)
{
	char devtype[10] = {0};
	
    if (argc != 1)
    {
        shellprintf(" usage: ftsetdevtype <xxx>\r\n");
        return -1;
    }

    if (strlen(argv[0]) > 10)
    {
        shellprintf(" error: dev type must be less than 10 charactores\r\n");
        return -1;
    }

	memcpy(devtype, (char *)argv[0], strlen(argv[0]));	
	#ifdef FOTON_AUTO_REG
	if (cfg_set_eol_para(EOL_CFG_ITEM_FT_DEV_TYPE, devtype, 10))
	#else
	if (cfg_set_para(CFG_ITEM_FT_DEV_TYPE, devtype, 10))
	#endif
    {
        shellprintf(" save devices type failed\r\n");
        return -2;
    }
    shellprintf(" save ok\r\n");

    return 0;
}

static int ft_shell_setdevsn(int argc, const char **argv)
{
    if (argc != 1)
    {
        shellprintf(" usage: ftsetdevsn <xxx>\r\n");
        return -1;
    }

    if (strlen(argv[0]) != 13)
    {
        shellprintf(" error: devices number must be 13 charactores\r\n");
        return -1;
    }
	#ifdef FOTON_AUTO_REG
	if (cfg_set_eol_para(EOL_CFG_ITEM_FT_DEV_SN, (char *)argv[0], strlen(argv[0])))
	#else
	if (cfg_set_para(CFG_ITEM_FT_DEV_SN, (char *)argv[0], strlen(argv[0])))
	#endif
    {
        shellprintf(" save devices number failed\r\n");
        return -2;
    }
    shellprintf(" save ok\r\n");

    //dev_create_lockid( (unsigned char*)argv[0],strlen(argv[0]));
    
    return 0;
}

static int ft_shell_settype(int argc, const char **argv)
{
    unsigned char type;
    
    if (argc != 1)
    {
        shellprintf(" usage: ftsettype <xxx>\r\n");
        return -1;
    }

    type = atoi(argv[0]);

	#ifdef FOTON_AUTO_REG
	if (cfg_set_eol_para(EOL_CFG_ITEM_FT_TYPE, &type, sizeof(type)))
	#else
	if (cfg_set_para(CFG_ITEM_FT_TYPE, &type, sizeof(type)))
	#endif
    {
        shellprintf(" save engine type failed\r\n");
        return -2;
    }
    shellprintf(" save ok\r\n");

    return 0;
}

static int ft_shell_setport(int argc, const char **argv)
{
    unsigned char port;
    
    if (argc != 1)
    {
        shellprintf(" usage: ftsetport <xxx>\r\n");
        return -1;
    }

    port = atoi(argv[0]);
	#ifdef FOTON_AUTO_REG
	if (cfg_set_eol_para(EOL_CFG_ITEM_FT_PORT, &port, sizeof(port)))
	#else
	if (cfg_set_para(CFG_ITEM_FT_PORT, &port, sizeof(port)))
	#endif
    {
        shellprintf(" save foton port failed\r\n");
        return -2;
    }
    
    shellprintf(" save ok\r\n");

    return 0;
}
static int ft_encodetest(int argc , const char **argv)
{
    #if 0
    char str[20]={0};
    wchar_t wstr[] = { 0x52B3, 0x788C, 0 };
    setlocale(LC_ALL, "");
    wcstombs(str, wstr, sizeof(str)/sizeof(char));
    shellprintf("encode test :%s", str);
    #endif
    return 0;
}

static int ft_certstatus(int argc , const char **argv)
{

    char str[20]={0};
    int ret = 0;
    if(ioTSecuSrv_version(str)==0)
    {
        shellprintf("cert version sdk is ok\r\n");
    }
#ifdef FUNC_CAR_38
    ret = ioTSecuSrv_certStatus();
#endif
    shellprintf("cert status:%x\r\n",ret);
    return 0;
}

static int ft_certsync(int argc , const char **argv)
{

    int ret = 0;
    ret = check_gmssl_sync_pare();
    shellprintf("cert sync:%d\r\n",ret);
    return 0;
}

static int ft_certdid(int argc , const char **argv)
{

    int ret = 0;
    ret = ioTSecuSrv_update_cert();
    shellprintf("cert did:%d\r\n",ret);
    return 0;
}


static int ft_shell_set_register(int argc, const char **argv)
{
    unsigned char status;
    
    if (argc != 1)
    {
        shellprintf(" usage: ftsetreg <xxx>\r\n");
        return -1;
    }

    status = atoi(argv[0]);
    #ifdef FOTON_AUTO_REG
    ft_regdate = status;
    if (cfg_set_eol_para(EOL_CFG_ITEM_FOTON_REGSTAT, &status, sizeof(status)))
    #else
    if (cfg_set_para(CFG_ITEM_FT_REGISTER, &status, sizeof(status)))
    #endif
    {
        shellprintf(" save foton register failed\r\n");
        return -2;
    }
    
    shellprintf(" save ok\r\n");

    return 0;    
}

//static int shcmd_ft_shell_setvin(int argc, const char **argv)
static int shcmd_ft_shell_setvin(unsigned int argc, const char **argv)
{
    if (argc != 1)
    {
        shellprintf(" usage: gbsetvin <vin>\r\n");
        return -1;
    }

    if (strlen(argv[0]) != 17)
    {
        shellprintf(" error: vin must be 17 charactores\r\n");
        return -1;
    }

    if (ft_set_vin(argv[0]))
    {
        shellprintf(" error: call FOTON API failed\r\n");
        return -2;
    }

    sleep(1);

    return 0;
}
DECLARE_SHCMD(ft_shell_setvin, "ftsetvin", "Usage:set FOTON vin \n");

static int ft_shell_setaddr(int argc, const char **argv)
{
    uint16_t port;

    if (argc != 2)
    {
        shellprintf(" usage: gbsetaddr <server url> <server port>\r\n");
        return -1;
    }

    if (strlen(argv[0]) > 63)
    {
        shellprintf(" error: url length can't over 63 charactores\r\n");
        return -1;
    }

    if (sscanf(argv[1], "%hu", &port) != 1)
    {
        shellprintf(" error: \"%s\" is a invalid port\r\n", argv[1]);
        return -1;
    }

    if (ft_set_addr(argv[0], port))
    {
        shellprintf(" error: call FOTON API failed\r\n");
        return -2;
    }

    sleep(1);

    return 0;
}

static int ft_shell_settmout(int argc, const const char **argv)
{
    uint16_t timeout;

    if (argc != 1 || sscanf(argv[0], "%hu", &timeout) != 1)
    {
        shellprintf(" usage: gbsetmout <timeout in seconds> \r\n");
        return -1;
    }

    if (timeout == 0)
    {
        shellprintf(" error: timeout value can't be 0\r\n");
        return -1;
    }

    if (ft_set_timeout(timeout))
    {
        shellprintf(" error: call FOTON API failed\r\n");
        return -2;
    }

    return 0;
}

static int ft_shell_setregtm(int argc, const const char **argv)
{
    uint16_t intv;

    if (argc != 1 || sscanf(argv[0], "%hu", &intv) != 1)
    {
        shellprintf(" usage: gbsetregtm <time in seconds>\r\n");
        return -1;
    }

    if (ft_set_regintv(intv))
    {
        shellprintf(" error: call FOTON API failed\r\n");
        return -2;
    }

    return 0;
}

int shell_set_cms_netaddress(int argc, const char **argv)
{
    uint16_t port;
    char cmsurl[256];

    if (argc != 2)
    {
        shellprintf(" usage: cmssetaddr <server url> <server port>\r\n");
        return -1;
    }

    if (strlen(argv[0]) > 63)
    {
        shellprintf(" error: url length can't over 63 charactores\r\n");
        return -1;
    }

    memset(cmsurl,0,sizeof(cmsurl));
    if (sscanf(argv[0], "%255s", cmsurl) == 1)
    {
        cfg_set_para(CFG_ITEM_CERT_NET_ADDRESS,cmsurl,256);
    }
    else
    {
        shellprintf(" error: \"%s\" is a invalid port\r\n", argv[0]);
        return -1;
    }

    if (sscanf(argv[1], "%hu", &port) == 1)
    {
        cfg_set_para(CFG_ITEM_CERT_NET_PORT,&port,2);
    }
    else
    {
        shellprintf(" error: \"%s\" is a invalid port\r\n", argv[1]);
        return -1;
    }

    shellprintf("cms net address %s : %hu\r\n",cmsurl,port);
    ft_tcom_send_reset_net();
    return 0;
}

#ifdef FOTON_DRIVE_BEHAVIOR
int g_tsp_read = 1;
int g_dump_all_bufs;
int g_print_switches;
int g_urge_a_report;
int g_shell_test1;
int g_shell_test2;
int g_shell_ext_overspd_test1;
int g_shell_ext_overspd_test2;
int g_shell_untied_seatbelt_1;
int g_shell_untied_seatbelt_2;
int g_shell_fatigue_drv_test1;
int g_shell_fatigue_drv_test2;
int g_shell_fatigue_drv_cfg = 1;

static int shcmd_drb(unsigned argc, const char** argv)
{
    uint32_t param;
    char subfunc[256];

    INFOR(" getting from url0: (%s)", argv[0]);
    INFOR(" getting from url1: (%s)", argv[1]);
    
    if (argc != 2)
    {
        sh_leave(-1, " usage: drb <subfunc> <param>\n");
    }

    memset(subfunc,0,sizeof(subfunc));
    if (sscanf(argv[0], "%255s", subfunc) == 1)
    {
        if(!strcmp(subfunc, "tsp_read"))
        {
            if (sscanf(argv[1], "%u", &param) == 1)
            {
                g_tsp_read = param;
                sh_print(" g_tsp_read %u \r\n", g_tsp_read);
            }
        }
        else if(!strcmp(subfunc, "dump_all_bufs"))
        {
            if (sscanf(argv[1], "%u", &param) == 1)
            {
                g_dump_all_bufs = param;
                sh_print(" g_dump_all_bufs %u \r\n", g_dump_all_bufs);
            }
        }
        else if(!strcmp(subfunc, "set_print"))
        {
            if (sscanf(argv[1], "%x", &param) == 1)
            {
                g_print_switches = param;
                sh_print(" g_print_switches 0x%08x \r\n", g_print_switches);
            }
        }
        else if(!strcmp(subfunc, "urge_a_report"))
        {
            if (sscanf(argv[1], "%u", &param) == 1)
            {
                g_urge_a_report = param;
                sh_print(" g_urge_a_report %u \r\n", g_urge_a_report);
            }
        }
        else if(!strcmp(subfunc, "normalspd_entry"))
        {
            if (sscanf(argv[1], "%u", &param) == 1)
            {
                g_shell_test1 = param;
                sh_print(" g_shell_test1 %u \r\n", g_shell_test1);
            }
        }
        else if(!strcmp(subfunc, "normalspd_exit"))
        {
            if (sscanf(argv[1], "%u", &param) == 1)
            {
                g_shell_test2 = param;
                sh_print(" g_shell_test2 %u \r\n", g_shell_test2);
            }
        }
        else if(!strcmp(subfunc, "extspd_entry"))
        {
            if (sscanf(argv[1], "%u", &param) == 1)
            {
                g_shell_ext_overspd_test1 = param;
                sh_print(" g_shell_ext_overspd_test1 %u \r\n", g_shell_ext_overspd_test1);
            }
        }
        else if(!strcmp(subfunc, "extspd_exit"))
        {
            if (sscanf(argv[1], "%u", &param) == 1)
            {
                g_shell_ext_overspd_test2 = param;
                sh_print(" g_shell_ext_overspd_test2 %u \r\n", g_shell_ext_overspd_test2);
            }
        }
        else if(!strcmp(subfunc, "untie_seatbelt_entry"))
        {
            if (sscanf(argv[1], "%u", &param) == 1)
            {
                g_shell_untied_seatbelt_1 = param;
                sh_print(" g_shell_untied_seatbelt_1 %u \r\n", g_shell_untied_seatbelt_1);
            }
        }
        else if(!strcmp(subfunc, "untie_seatbelt_exit"))
        {
            if (sscanf(argv[1], "%u", &param) == 1)
            {
                g_shell_untied_seatbelt_2 = param;
                sh_print(" g_shell_untied_seatbelt_2 %u \r\n", g_shell_untied_seatbelt_2);
            }
        }
        else if(!strcmp(subfunc, "fatigue_drv_entry"))
        {
            if (sscanf(argv[1], "%u", &param) == 1)
            {
                g_shell_fatigue_drv_test1 = param;
                sh_print(" g_shell_fatigue_drv_test1 %u \r\n", g_shell_fatigue_drv_test1);
            }
        }
        else if(!strcmp(subfunc, "fatigue_drv_exit"))
        {
            if (sscanf(argv[1], "%u", &param) == 1)
            {
                g_shell_fatigue_drv_test2 = param;
                sh_print(" g_shell_fatigue_drv_test2 %u \r\n", g_shell_fatigue_drv_test2);
            }
        }
        else if(!strcmp(subfunc, "fatigue_drv_cfg"))
        {
            if (sscanf(argv[1], "%u", &param) == 1)
            {
                g_shell_fatigue_drv_cfg = param;
                if(g_shell_fatigue_drv_cfg < 1)
                {
                    g_shell_fatigue_drv_cfg = 1;
                }
                sh_print(" g_shell_fatigue_drv_cfg %u \r\n", g_shell_fatigue_drv_cfg);
            }
        }
        else
        {

        }
    }
    
    sh_leave(0, 0);
}
DECLARE_SHCMD(drb, "drb", "Usage:drb <subfunc> <param>\n");
#endif

static int ft_shell_status(int argc, const const char **argv)
{
    TCOM_MSG_HEADER msg;

    msg.msgid    = FT_MSG_STATUS;
    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_FOTON;
    msg.msglen   = 0;

    return tcom_send_msg(&msg, NULL);
}

static int ft_shell_suspend(int argc, const const char **argv)
{
    TCOM_MSG_HEADER msg;

    msg.msgid    = FT_MSG_SUSPEND;
    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_FOTON;
    msg.msglen   = 0;

    return tcom_send_msg(&msg, NULL);
}

static int ft_shell_resume(int argc, const const char **argv)
{
    TCOM_MSG_HEADER msg;

    msg.msgid    = FT_MSG_RESUME;
    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_FOTON;
    msg.msglen   = 0;

    return tcom_send_msg(&msg, NULL);
}

static int ft_shell_set_heartbeat(int argc, const const char **argv)
{
	uint16_t intv;

	intv = atoi(argv[0]);

	ft_hbintv = intv;

	return cfg_set_para(CFG_ITEM_FT_HBINTV, &intv, sizeof(intv));
}

static int ft_nm_callback(NET_TYPE type, NM_STATE_MSG nmmsg)
{
    TCOM_MSG_HEADER msg;
    int network;

    if (NM_PUBLIC_NET != type)
    {
        return 0;
    }

    switch (nmmsg)
    {
        case NM_REG_MSG_CONNECTED:
            network = 1;
            break;

        case NM_REG_MSG_DISCONNECTED:
            network = 0;
            break;

        default:
            return -1;
    }

    msg.msgid    = FT_MSG_NETWORK;
    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_FOTON;
    msg.msglen   = sizeof(network);

    return tcom_send_msg(&msg, &network);
}

static int paramcb_L5_ACTIVE(unsigned int paramid, paramer_struct *arg1, unsigned int arg2)
{
    ERROR(" paramcb_L5_ACTIVE in %u", paramid);
    
    if(!arg1)
    {
        ERROR("cfg paramer callback arg1 is null !");
        return -1;
    }

    paramer_struct *cfg_param = arg1;

    switch(paramid)
    {
    #if 0
        case GB_CFG_VIN:
            if(strlen((char*)cfg_param->val_s) != 17)break;
            strcpy(g6_active_vin,(char*)cfg_param->val_s);
        break;

        case PARAM_CFG_G6_ACTIVE_FLAG:
            g6_active_flag = cfg_param->val_u;
        break;

        case PARAM_CFG_G6_ACTIVE_URL:
            strcpy(g6_active_addr.url,(char*)cfg_param->val_s);
        break;

        case PARAM_CFG_G6_ACTIVE_PORT:
            g6_active_addr.port = cfg_param->val_u;
        break;

        case PARAM_CFG_G6_ACTIVE_INTV:
            g6_active_intv = cfg_param->val_u;
        break;
        
        case PARA_CFG_FUNC_CONFIG:
            INFOR("config_byte:%s", (char*)cfg_param->val_s);
            ConfigCode_Init((char*)cfg_param->val_s);   //设置配置字
            g6_active_reset(&state);
        break;
    #endif
    
        case PARA_CFG_NET_APN1_ACT:
        case PARA_CFG_NET_APN2_ACT:
        {
            TCOM_MSG_HEADER msg;
            int network;
            
            if(cfg_param->val_u)
            {
                network = 1;
            }
            else
            {
                network = 0;
            }

            msg.msgid    = FT_MSG_NETWORK;
            msg.sender   = MPU_MID_FOTON;
            msg.receiver = MPU_MID_FOTON;
            msg.msglen   = sizeof(network);

            return tcom_send_msg(&msg, &network);
            
            ERROR(" L5 cell network state:%u with paramid %u", network, paramid);
            break;
        }
        
        default:
        break;
    }
    return 0;
}
DECLARE_PARAMCB(L5_ACTIVE);


static int ft_can_callback(uint32_t event, uint32_t arg1, uint32_t arg2)
{
    int ret = 0;

    switch (event)
    {
        case CAN_EVENT_ACTIVE:
            {
                TCOM_MSG_HEADER msg;

                msg.sender   = MPU_MID_FOTON;
                msg.receiver = MPU_MID_FOTON;
                msg.msglen   = 0;
                msg.msgid    = FT_MSG_CANON;
                ret = tcom_send_msg(&msg, NULL);
                break;
            }

        case CAN_EVENT_SLEEP:
        case CAN_EVENT_TIMEOUT:
            {
                TCOM_MSG_HEADER msg;

                msg.sender   = MPU_MID_FOTON;
                msg.receiver = MPU_MID_FOTON;
                msg.msglen   = 0;
                msg.msgid    = FT_MSG_CANOFF;
                ret = tcom_send_msg(&msg, NULL);
                ft_soc_back_value_sync(0);
                break;
            }

        default:
            break;
    }

    return ret;
}

static void ft_show_status(ft_stat_t *state)
{
    unsigned char version[6];
    
    shellprintf(" FOTON status\r\n");
    shellprintf("  can         : %s\r\n", state->can ? "active" : "inactive");
    shellprintf("  network     : %s\r\n", state->network ? "on" : "off");
    shellprintf("  socket      : %s\r\n", sock_strstat(sock_status_ext(state->socket)));
    shellprintf("  server      : %s\r\n", state->online ? "connected" : "unconnected");
    shellprintf("  suspend     : %s\r\n", state->suspend ? "yes" : "no");
    shellprintf("  log out     : %s\r\n", state->login ? "no" : "yes");

    shellprintf("  server url  : %s : %u\r\n", ft_addr.url, ft_addr.port);
    shellprintf("  vin         : %s\r\n", ft_vin);


    shellprintf("  rpt period  : %u s\r\n", ft_data_get_intv());
    shellprintf("  srv timeout : %u s\r\n", ft_timeout);
    shellprintf("  reg period  : %u s\r\n", ft_regintv);
    shellprintf("  reg seq     : %u\r\n", ft_regseq);
    shellprintf("  fix iccid   : %s\r\n", ft_iccid);
    // shellprintf("  batt code   : %s\r\n", ft_battcode);
    shellprintf("  batt code   : %s\r\n", ft_battcode);
    shellprintf("  sleep       : %s\r\n", ft_allow_sleep?"allow":"no allow");
    shellprintf("  sleep mask  : %X\r\n", ft_forbid_sleep_get());
    shellprintf("  logout allow: %s\r\n", ft_is_allow_login?"not allow":"allow");
    memset(version, 0, sizeof(version));
    ft_get_tbox_ver(version, sizeof(version));
    shellprintf("  tbox version: %s\r\n", version);
	shellprintf("  caltime state :%s\r\n", state->caltime ? "yes":"no" );

    shellprintf("  pm_pmst :%d, %s\r\n", pm_pmst, pm_get_state_str(pm_pmst));
}

static int ft_pack_heart(uint8_t *buf)
{
        //RTCTIME time;
        int len = 0, plen, pos;
    
       // tm_get_abstime(&time);
       //can_get_time(gb_can_tag_uptime, &time);

        /* header */
        if (get_gb_report_version() == GB_VERSION_2025)
        {
            pos = ft_pack_head_2025(PROT_HEART, 0xFE, buf);
        } else {
            pos = ft_pack_head(PROT_HEART, 0xFE, buf);
        }
        
        /* jump length */
        len = pos + 2;
        
        /* adjust length */
        plen = len - pos - 2;
        buf[pos++] = plen >> 8;
        buf[pos++] = plen;
        /* check sum */
        buf[len] = ft_checksum(buf + 2, len - 2);
    
        return len + 1;
}

static int ft_do_heart(ft_stat_t *state)
{
    if(!state->online )
    {
        return 0;
    }

	if ((ft_message_allow_login == 0) && (ft_self_check_allow_login == 0)&&(dev_get_KL15_signal() == 0))
    {
        return 0;
    }

    if (state->heartintv == 0 || tm_get_time() - state->heartintv > (ft_message_allow_login?FT_SMS_HEART_INTV:FT_HEART_INTV))
    {
        uint8_t buf[256];
        int len, res;

        len = ft_pack_heart(buf);
        res = sock_send_ext(state->socket, buf, len, NULL);
        protocol_dump(LOG_FOTON, "FOTON.heart", buf, len, 1);
        
        if (res < 0)
        {
            log_e(LOG_FOTON, "socket send error, reset protocol");
            ft_reset(state);
        }
        else if (res == 0)
        {
            log_e(LOG_FOTON, "unack list is full, send is canceled");
        }
        else
        {
		//	state->lastuploadtime = tm_get_time();
		
    	}
		
		state->heartintv = tm_get_time();

	}
	
	return 0;
}

void gl_data_update_gnss(GNSS_DATA *gnss_info_p);
static void foton_force_autoregdown(ft_stat_t * state)
{
    ft_register = 0;
    state->regist = 0;

    /* in case time deviates too much from that of TSP server which will result in auto registration failure */
    ft_reCalib = 1;
}

__attribute__((unused)) static void foton_force_autoregup(ft_stat_t * state)
{
    uint8_t   cfg_register = 0;	
    uint32_t  cfg_len = 0;                
    cfg_len = sizeof(uint8_t);

    ft_register = 1;
    state->regist = 0;

    cfg_get_eol_para(EOL_CFG_ITEM_FOTON_REGSTAT, &cfg_register, &cfg_len);
    if (cfg_register != 1)
        cfg_set_eol_para(EOL_CFG_ITEM_FOTON_REGSTAT, &ft_register, 1);
    
    log_o(LOG_FOTON, "regist is succeed (forced)");

    state->wait = 0;
    state->waittime = 0;
}


void ft_peripheral_state_chk(void)
{
    GNSS_DATA gnss_info;
    unsigned size = sizeof(gnss_info);
    
    int ret = moduleGNSS_get_gnss_state_call((uint8_t *)&gnss_info, &size);
    if(!ret)
    {
        gl_data_update_gnss(&gnss_info);
        #if 0
        g6_updata_gps_info(&gnss_info);  
        gb_data_update_gnss(&gnss_info);
        #endif
    }
    if(ft_login_stat_back != ft_login_stat){
        ft_login_stat_back  = ft_login_stat;
        cfg_set_para(PARA_CFG_ID_FOTON_ONLINE, &ft_login_stat_back, sizeof(ft_login_stat_back));
    }
}

void fota_upgxmlst_pack_gen_put(uint16_t state, uint8_t prog)
{   //[CARXML_STEP5.2:ack_ftp_result type]
    fota_upg_xml.filetype = FOTA_UP_FILE_TYPE_XML;
    fota_upg_xml.otast = state; 
    fota_upg_xml.totalprog = prog;
    fota_xmlst_pack_gen_put(&fota_upg_xml, __FUNCTION__);
}

void ft_data_do_save()
{
    ft_data_save_doing = 1;
    ft_cache_save_all();
    ft_aeb_cache_save_all();
#if 0
    ft_bigdata_cache_save_all();
    ft_aebs_dwarn_cache_save_all();
    ft_ext_data_cache_save_all();
    ft_dm1_cache_save_all();
#endif
    ft_data_save_doing = 0;
}

extern int ft_lcctrl_nosending(void);
void ft_diag_on( ft_stat_t *state )
{
    static char ig_last_st = 0;
    char ig_st = dev_get_KL15_signal();
    unsigned long long removal_power_time = 0;

    if( ig_last_st == 0 && ig_st == 1 )// IG_OFF to IG_ON
    {
        log_o(LOG_FOTON,"KL15 OFF->ON");
    #ifdef FUNC_CAR_38
        //req extenal gps dev hw
        gps_dev_extenal_info_check();
    #endif
    }
    else if( ig_last_st == 1 && ig_st == 0 )//IG_ON to IG_OFF
    {
        log_o(LOG_FOTON,"KL15 ON->OFF");
        ft_soc_back_value_sync(0);
    }
    ig_last_st = ig_st;

    //检测动力电池状态，如果状态切换，则登入请求登入保持一分钟，上报变更数据
    if (ft_data_removal_powerrBattery_check())
    {
        //ft_forbid_sleep_set(FORBID_SET,FT_FORBID_SLEEP_ID_DIAG_ON); //20251027 close
        // state->network = 1;
        SET_FT_ALLOW_SLEEP(0);
        ft_remove_powerBattery_allow_login = 1;
        removal_power_time = tm_get_time();
    }
    if(removal_power_time && ( ((tm_get_time() - removal_power_time) >= 60*1000 ) || ft_lcctrl_nosending() ))
    {
        ft_remove_powerBattery_allow_login = 0;
        removal_power_time = 0;
    }
}

static int ft_sleep_monitor_On1Hz(void)
{
    uint16_t i = 0;
    uint32_t mask = 1;
    // static int canst = 2;
    // if(canst != L5_canact){
    //     log_o(LOG_FOTON,"L5_canact from %d to %d",canst,L5_canact);
    //     if(L5_canact){
    //         ft_forbid_sleep_set(FORBID_SET,FT_FORBID_SLEEP_ID_CAN);
    //     }else{
    //         ft_forbid_sleep_set(FORBID_CLR,FT_FORBID_SLEEP_ID_CAN);
    //     }
    //     canst = L5_canact;
    // }
    for(i = 0; i < FT_FORBID_SLEEP_ID_MAX; i++){
        if((ft_forbid_sleep_tick[i] >= 0) && (ft_forbid_sleep_mask & (mask << i))){
            if(ft_forbid_sleep_tick[i]){
                ft_forbid_sleep_tick[i]--;
                if(ft_forbid_sleep_tick[i] == 0){
                    ft_forbid_sleep_set(FORBID_CLR,i);
                }
            }else{
                ft_forbid_sleep_set(FORBID_CLR,i);
            }
        }
    }
    return 0;
}

static void tsp_status_task(void)
{
    static uint8_t syn_flag = 0;
    static uint64_t time_5s = 0;
    static uint64_t time_1s = 0;
	uint64_t cur_time = tm_get_time();
	if(((cur_time - time_5s) >= 5000)||(!syn_flag))
    {  
        syn_flag = 1;
        time_5s = cur_time;  
            /* Synchronize info to mcu*/
		Synchronize_messages_proc();
            /* update network status */
        //gl20_get_nm_st(&gl20.state); 
            /*emmc_st*/
		//gl20_emmc_check(&gl20.state);
            /* update gnss info */
        //gl20_get_gnss_info();
            /* p10 info */
        //inst_get_p10_data();
    }
	if((cur_time - time_1s) >= 1000)
    {  
        time_1s = cur_time;  
        ft_sleep_monitor_On1Hz();
    }
}

extern int rmtctl_set_v2gsrc_send_handle(uint8_t type);
static int Synv2g_configbyte_mcu(void )
{
    uint8_t ft_v2g_switch = 0;
    uint32_t cfglen = 1;

    cfg_get_para(CFG_ITEM_V2G_SWITCH, &ft_v2g_switch, &cfglen);
    rmtctl_set_v2gsrc_send_handle(ft_v2g_switch);    //广播v2g开关信号
    INFOR("ft_v2g_switch : 0x%02x",ft_v2g_switch);
    return 0;
}
static void *ft_main(void)
{
    int tcomfd;
    unsigned int cfglen = 0;  

    log_o(LOG_FOTON, "FOTON thread running");

    prctl(PR_SET_NAME, "FOTON");

    if ((tcomfd = tcom_get_read_fd(MPU_MID_FOTON)) < 0)
    {
        log_e(LOG_FOTON, "get module pipe failed, thread exit");
        return NULL;
    }

    memset(&state, 0, sizeof(ft_stat_t));

    cfglen  = 1;
    cfg_get_para(CFG_PKI_ENABLE,&ft_pki_flag,&cfglen);

    if(ft_pki_flag)//使用PKI连平台
    {
        log_e(LOG_FOTON, "use pki connect !!!");
        if ((state.socket = sock_create("FOTON", SOCK_TYPE_GMSSL_PEER)) < 0)
        {
            log_e(LOG_FOTON, "create socket failed, thread exit");
            return NULL;
        }
    }
    else//不使用PKI连平台
    {
        log_e(LOG_FOTON, "normal connect !!!");
    if ((state.socket = sock_create("FOTON", SOCK_TYPE_SYNCTCP)) < 0)//SOCK_TYPE_SYNCTCP SOCK_TYPE_GMSSL_PEER
    {
        log_e(LOG_FOTON, "create socket failed, thread exit");
        return NULL;
        }
    }

    sock_tmp = state.socket;

    //tm_start( ft_doorlck_timer , 1000 ,TIMER_TIMEOUT_REL_PERIOD);//

    g6_se_init();
    Synv2g_configbyte_mcu();

    while (1)
    {
        TCOM_MSG_HEADER msg;
        ft_msg_t msgdata;
        int res;

        pm_keep_alive();
        tsp_status_task();
        memset(&msgdata , 0 ,sizeof(msgdata));
        res = protocol_wait_msg(MPU_MID_FOTON, tcomfd, &msg, &msgdata, 200);
        if (res < 0)
        {
            log_e(LOG_FOTON, "thread exit unexpectedly, error:%s", strerror(errno));
            break;
        }

        switch (msg.msgid)
        {
            case FT_MSG_FTP:
                if (msgdata.ftp_evt == FTP_PROCESS)
                {
                    log_i(LOG_FOTON, "get FTP message: PROCESS %d%%", msgdata.ftp_par);
                }
                else if (msgdata.ftp_evt == FTP_ERROR)
                {
                    log_i(LOG_FOTON, "get FTP message: ERROR %s", ftp_errstr(msgdata.ftp_par));
                }
                else if (msgdata.ftp_evt == FTP_FINISH)
                {
                    log_o(LOG_FOTON, "get FTP message: FINISH %d", msgdata.ftp_par);

                    if (msgdata.ftp_par == 0)
                    {
                        if (1 == state.upgtype)
                        {
                            log_e(LOG_FOTON, "try to upgrade: %s", shell_cmd_exec("pkgupgrade", NULL, 0) ? "ERR" : "OK");
                        }
                        else if (2 == state.upgtype)
                        {
                            //log_e(LOG_FOTON, "try to upgrade firmware: %s", upg_fw_start(UPG_FW_FPATH)?"ERR" : "OK");
                            //log_e(LOG_FOTON, "try to upgrade firmware: %s", fwupg_start_upgrade()?"ERR" : "OK");
                        }
                    }
                }
                else
                {
                    log_i(LOG_FOTON, "get FTP message: unknown event");
                }

                break;

            case FT_MSG_NETWORK:
                log_i(LOG_FOTON, "get NETWORK message: %d", msgdata.network);

                if (state.network != msgdata.network)
                {
                    ft_reset(&state);
                    state.network = msgdata.network;
                }

                break;
				
            case PM_MSG_EMERGENCY:
                log_o(LOG_FOTON, "get EMERGENCY message");
                ft_data_do_save();
                ft_data_emergence(1);
                ft_register ? 0 : sock_close_ext(state.socket);
                log_o(LOG_FOTON, " foton_dynainfo_reset (due to emergency)");
                foton_dynainfo_reset();
                foton_force_autoregdown(&state);
#ifdef FOTON_DRIVE_BEHAVIOR
                drb_tsp_flush();
#endif
                break;

            case PM_MSG_OFF:
                log_o(LOG_FOTON, "get POWER OFF message");
                set_fota_poweroff_st(1);
                ft_data_do_save();
                ft_data_emergence(0);
                ft_cache_save_all();                 
                ft_register ? 0 : sock_close_ext(state.socket);
                log_o(LOG_FOTON, " foton_dynainfo_reset (due to poweroff)");
                foton_dynainfo_reset();
                foton_force_autoregdown(&state);
#ifdef FOTON_DRIVE_BEHAVIOR
                drb_tsp_flush();
#endif
                break;
                
            case PM_MSG_SLEEP:
                log_o(LOG_FOTON, "get POWER sleep message");
                ft_data_do_save();
                ft_register ? 0 : sock_close_ext(state.socket);
                foton_force_autoregdown(&state);
                break;
                
            case PM_MSG_RUNNING:
                log_o(LOG_FOTON, "get RUNNING message");
                set_fota_poweroff_st(0);
                ft_data_emergence(0);
                ft_init_self_check();
                g6_se_init();
                break;

            case FT_MSG_CANON:
                log_o(LOG_FOTON, "ft_forbid_sleep_set CANON");
                state.can = 1;
                L5_canact = 1;
                ft_forbid_sleep_set(FORBID_SET,FT_FORBID_SLEEP_ID_CAN);
#ifdef FOTON_CCS
                ccs_wakeup();
#endif
                break;

            case FT_MSG_CANOFF:
                log_o(LOG_FOTON, "ft_forbid_sleep_set CANOFF");
                state.can = 0;
                state.caltime = tm_get_time();
                L5_canact = 0;
                SET_FT_ALLOW_SLEEP(!state.online);
                ft_is_allow_login = 0;
                ft_forbid_sleep_set(FORBID_CLR,FT_FORBID_SLEEP_ID_CAN);
                //st_clean_vir_on(VIRON_MESSAGE_WAKEUP);
#ifdef FOTON_CCS
                ccs_sleep();
#endif
                break;

            case FT_MSG_SUSPEND:
                log_i(LOG_FOTON, "get SUSPEND message");
                state.suspend = 1;
                ft_data_set_pendflag(1);
                break;

            case FT_MSG_RESUME:
                state.suspend = 0;
                log_i(LOG_FOTON, "get RESUME message");
                ft_data_set_pendflag(0);
                break;

            case FT_MSG_STATUS:
                log_i(LOG_FOTON, "get STATUS message");
                ft_show_status(&state);
                break;

            case FT_MSG_ERRON:
                log_i(LOG_FOTON, "get ERRON message");
                state.errtrig = 1;
                break;

            case FT_MSG_ERROFF:
                log_i(LOG_FOTON, "get ERROFF message");
                state.errtrig = 0;
                break;

            case FT_MSG_CONFIG:
                log_i(LOG_FOTON, "get CONFIG message");
                ft_do_config(&state, &msgdata.cfg);
                break;
            case AT_MSG_ID_SMS_REC:
                log_i(LOG_FOTON, "reaceive a short message,MSGID %#X",AT_MSG_ID_SMS_REC);
                ft_do_sms(msgdata.sms_t.buf, msgdata.sms_t.len);
                break;
                
            case MPU_MID_MID_PWDG:
                pwdg_feed(MPU_MID_FOTON);
                break;

            case FT_CAN_SAMPLE_TASK0:
            case FT_CAN_SAMPLE_TASK1:
            case FT_CAN_SAMPLE_TASK2:
                can_sample_timeout(msg.msgid);
                break;
            case FT_MESSAGE_WAKEUP:
                //tm_stop(ft_messagewake_timer);
                ft_sms_do_logout(&state);
                ft_set_sms_allow_login(0);
                ft_register = 0;
                log_i(LOG_FOTON,"ft_message_timer timeout");
                break;
            case AT_MSG_WAKETIMER_RESET:
                log_i(LOG_FOTON," receive MCU command reset sms_waketimer");
                ft_sms_waketimer_reset();
                break;    
             case FT_MESSAGE_TSP_SHELL:
                {
                    log_i(LOG_FOTON,"receive shell cmd");
                    ft_do_receive_shell(&state,(void *)&msgdata,msg.msglen);
                }
                break;
			 case FT_SELF_CHECK_TIMEOUT:
			 	ft_do_self_check(&state); 
			 	break;
			 case FT_POWERON_DIAG_SEND:
				log_o(LOG_FOTON,"sock send poweron_diag data");
				ft_power_diag_data_do_pkg((void *)&msgdata, msg.msglen);
				break;
             case FT_REMOTE_DIAG_MSG_SEND:
			 	ft_remotediag_report(&state);
				break;
             case FT_MSG_LCCTRL_SEND_ID_TSP:
                //ft_lcctrl_local_id_send((void *)&msgdata, msg.msglen);
                break;
             case FT_MSG_LCCTRL_SEND_TSP_ID:
                // ft_lcctrl_set_id_key_resp(0);
                // ft_lcctrl_send_calc_enrcy_create( &state );
                break;
             case FT_MSG_DOORLOCK_REP_TICK:
                ft_doorlock_st_det();
                break;
             case FT_MSG_LCCTRL_NEW_RESULT: //发送结果的逻辑控制消息
                log_e(LOG_FOTON, "receive new control result event,did 0x%2x!",msgdata.ctrl_t.ctrlid);
                ft_lcctrl_new_result_send( &state , (tsp_ctrl_msg*)&msgdata);
                break;
             case FT_MSG_LCCTRL_COLD_RESULT: //发送结果的逻辑控制消息
                log_e(LOG_FOTON, "receive control cold result event,did 0x%2x!",msgdata.ctrl_t.ctrlid);
                ft_lcctrl_cold_result_send( &state , (tsp_ctrl_msg*)&msgdata);
                break;
             case FT_MSG_LCCTRL_CHARGE_KEEPWARM_RESULT: //发送结果的逻辑控制消息
                log_e(LOG_FOTON, "receive control charge keepwarm result event,did 0x%2x!",msgdata.ctrl_t.ctrlid);
                ft_lcctrl_charge_keepwarm_result_send( &state , (tsp_ctrl_msg*)&msgdata);
                break;

             case FT_MSG_LCCTRL_BATTHEAT_RESULT: //电池加热结果
                log_e(LOG_FOTON, "receive control timingheat or battheat result event,did 0x%2x!",msgdata.ctrl_t.ctrlid);
                //控制结果上报，终端组数据上报至平台，终端反馈控制状态(0x86A1)  --上行
                ft_lcctrl_battheat_result_send( &state , (tsp_ctrl_msg*)&msgdata);  //此处msgdata原格式为ft_msg_t

                //根据mcu返回状态进行处理 
                if (msgdata.ctrl_t.result.ctrl_cmd_result == FT_CTRL_EXECUTION_TERM_LOGIN)//终端登入
                {
                    //ft_forbid_sleep_set(FORBID_SET,FT_FORBID_SLEEP_ID_LCCTRL_BATTHEAT);
                    SET_FT_ALLOW_SLEEP(0);
                    ft_allow_logout = 1;
                    login_time = tm_get_time();
                }
                else if (msgdata.ctrl_t.result.ctrl_cmd_result == FT_CTRL_EXECUTION_SUCCESS_TIMING)
                {
                    ft_allow_rptdata = 1;
                }
                else if(msgdata.ctrl_t.result.ctrl_cmd_result == FT_CTRL_EXECUTION_INTERRUPTED_LCTASK || \
                        msgdata.ctrl_t.result.ctrl_cmd_result == FT_CTRL_EXECUTION_TIMED_OUT_LCTASK || \
                        msgdata.ctrl_t.result.ctrl_cmd_result == FT_CTRL_EXECUTION_FAILURE  || \
                        msgdata.ctrl_t.result.ctrl_cmd_result == FT_CTRL_EXECUTION_SUCCESS) //异常和正常结束，终端登出
                {
                    ft_allow_rptdata = 0;
                    logout_time = tm_get_time();
                    if (tm_get_time() - login_time >= 10*1000)
                    {
                        logout_time = 0;
                        //ft_forbid_sleep_set(FORBID_CLR,FT_FORBID_SLEEP_ID_LCCTRL_BATTHEAT);
                        // SET_FT_ALLOW_SLEEP(1);
                        ft_allow_logout = 0;
                    }
                }
                break;
            //xml文件下载
             case FT_MSG_XML:
                switch(msgdata.ftp_evt)
                {   //[CARXML_STEP5.1:ack_ftp_result]
                    case FTP_PROCESS:
                        log_e(LOG_FOTON, "get xml message: PROCESS %d%%", msgdata.ftp_par);
                        break;
                    case FTP_ERROR:
                        log_e(LOG_FOTON, "get xml message: ERROR %d%%", msgdata.ftp_par);
                        switch(msgdata.ftp_par)
                        {
                            case FTP_ERR_INVURL:
                                fota_upgxmlst_pack_gen_put(OTA_ST_FTP_ADDR_ERR,0);
                                break;
                            default:
                                fota_upgxmlst_pack_gen_put(OTA_ST_FTP_DOWN_ERR,0);
                                break;
                        }
                        break;
                    case FTP_FINISH:
                        {
                            log_o(LOG_FOTON, "get xml message: FINISH %d%%", msgdata.ftp_par);
                            fota_ftpxml_check_result();
                        }
                        break;
                    default:
                        log_e(LOG_FOTON, "get xml message: unknown event");
                        break;
                }
                break;
                case FT_MSG_TIRE_PRESS_IMMLY_REPORT:
                {
                    INFOR("tire press immly report");
                    ft_ext_tire_info_immly_report(&state);
                    ft_ext_set_tire_immly_report_st(1);
                }
                break;
        }
        #ifdef FOTON_BIGDATA
        ft_do_bigdata_collect(&state);
        #endif

        #ifdef FOTON_DM1
        ft_do_dm1_process();
        #endif
        
        ft_peripheral_state_chk();

        res = ft_do_checksock(&state) ||
              ft_do_receive(&state) ||
              ft_do_wait(&state) ||            
              ft_do_caltime(&state)||
              #ifdef FOTON_AUTO_REG
              ft_do_regist(&state) ||
              ft_do_reg_query(&state) ||
              #endif
              ft_do_login(&state) ||
              #ifdef FOTON_AUTO_REG
              ft_do_send_terinfo(&state) ||        
              #endif
              ft_do_suspend(&state) ||
              ft_do_report(&state) ||
              fota_upgrade_report(&state) ||
              #ifdef FOTON_BIGDATA
              ft_do_bigdata_report(&state) ||
              #endif

			  ft_extend_do_timeout_chk(&state) ||   //20250818
			  ft_do_ext_data_send(&state)||         //20250818

              #ifdef FOTON_AEBS_DWARN
              ft_aebs_dwarn_check_wait(&state) ||
              ft_do_aebs_dwarn_send(&state) ||
              ft_aeb_check_wait(&state) ||
              ft_do_aeb_send(&state) ||
			  #endif
              #ifdef FOTON_DM1
              ft_dm1_check_wait(&state) ||
              ft_do_dm1_send(&state) ||
              #endif
              #ifdef FOTON_FULLDATA_ACQ
              ft_do_fda_reply(&state) ||
              ft_do_fda_report(&state) ||
              #endif
              #ifdef FOTON_DRIVE_BEHAVIOR
              ft_do_drb_report(&state) ||
              #endif
              #ifdef FOTON_CCS
              ft_do_ccs_report(&state) ||
              #endif
			  ft_do_heart(&state)     ||
              ft_do_logout(&state);
    #ifdef FUNC_CAR_38
        ft_lcctrl_check_enrcy_resp ( &state );
    #endif
        all_can_sample_st();
        can_sample_data_send(&state);

        ft_lock_car_event_poll(&state);

    #ifdef FUNC_CAR_38
        if(ft_getRegState())
        {
            ft_specific_event_deal_main();
            ft_dyn_event_deal_main();   //FOTON_DYNAMIC_EVENT
        }     
    #endif

		#if TERMINAL_MANAGE
		ft_terminal_para_report_judge(&state);
		#endif
        foton_lcctrl_result_st_check(); //检查预加热数据并上报
        foton_lcctrl_msg_report(&state);
        foton_hfdata_msg_report(&state); //获取ft_hfdata_used链表数据上报

        foton_check_pki_cert_backups(&state);
        ft_security_certificate_info_reported(&state);  //20250818
        ft_diag_on(&state);
        if (state.online == 1)
        {
            tsp_connect_flag = 1;
        }
        else
        {
            tsp_connect_flag = 0;
        }
    }

    sock_delete(state.socket);
    return NULL;
}

int get_tsp_connect_status(void)
{
    return tsp_connect_flag;
}

int ft_allow_sleep_handler(PM_EVT_ID id)
{
    return ((ft_forbid_sleep_get() == 0) && (ft_data_save_doing == 0) );// allow sleep && end of cache data save down
}

int ft_get_ota_status(void)
{
    log_i(LOG_FOTON, "foton ota link status:%s", ft_ota_link_state?"normal":"fault");
    return ft_ota_link_state;
}

#ifdef FOTON_AUTO_REG
int ft_eol_vin_changed(uint32_t id, unsigned char *old_para,
						unsigned char *new_para, unsigned int len)
{
	  TCOM_MSG_HEADER msg;
	  ft_cfg_t cfg;

	  if(EOL_CFG_ITEM_FOTON_VIN != id)
	  {
		  log_e(LOG_FOTON, "error id:%d ",id);
		  return 0;
	  }

      /* Writing VIN requires a re-calibration process */
      set_vin_write_flag(true);

	  /* auto config gb link in accordance with foton link */
	  gb_set_vin((char *)new_para);
      nevlink0_set_vin((char *)new_para);
      nevlink1_set_vin((char *)new_para);
      
	  /* not changed */
	  if (0 == strcmp((char *)old_para , (char *)new_para))
	  {
		  log_o(LOG_FOTON, "FOTON VIN is not changed!");
		  return 0;
	  }
	  else
	  {
		 log_i(LOG_FOTON, "FOTON VIN is changed!");
	  }

	  
	  msg.msgid    = FT_MSG_CONFIG;
	  msg.sender   = MPU_MID_FOTON;
	  msg.receiver = MPU_MID_FOTON;
	  msg.msglen   = sizeof(cfg.vin) + sizeof(cfg.cfgid);

	  cfg.cfgid = FT_CFG_VIN;
	  strncpy(cfg.vin, (char *)new_para, len);
	  cfg.vin[17] = 0;
	  
	  return tcom_send_msg(&msg, &cfg);

}

int ft_eol_cartpye_changed(uint32_t id, unsigned char *old_para,
                        unsigned char *new_para, unsigned int len)
{
    TCOM_MSG_HEADER msg;
    ft_cfg_t cfg;

    if(EOL_CFG_ITEM_FT_UDS_VEHICLE_TYPE != id)
    {
        log_e(LOG_FOTON, "error id:%d ",id);
        return 0;
    }

    /* not changed */
    if ( *old_para == *new_para)
    {
        log_o(LOG_FOTON, "FOTON eol cartype is not changed!");
        return 0;
    }
    else
    {
        log_i(LOG_FOTON, "FOTON eol cartype is changed!");
    }


    msg.msgid    = FT_MSG_CONFIG;
    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_FOTON;
    msg.msglen   = sizeof(cfg.vin) + sizeof(cfg.cfgid);

    cfg.cfgid = FT_CFG_CARTYPE;
    cfg.cartype = *new_para;

    return tcom_send_msg(&msg, &cfg);

}

#else						
int ft_vin_changed(CFG_PARA_ITEM_ID id, unsigned char *old_para,
						  unsigned char *new_para, unsigned int len)
{
    TCOM_MSG_HEADER msg;
    ft_cfg_t cfg;

    if(CFG_ITEM_FOTON_VIN != id)
    {
        log_e(LOG_FOTON, "error id:%d ",id);
        return 0;
    }

    /* Writing VIN requires a re-calibration process */
    set_vin_write_flag(true);

    /* auto config gb link in accordance with foton link */
	gb_set_vin((char *)new_para);
	nevlink0_set_vin((char *)new_para);
	nevlink1_set_vin((char *)new_para);
	
    /* not changed */
    if (0 == strcmp((char *)old_para , (char *)new_para))
    {
        log_i(LOG_FOTON, "FOTON VIN is not changed!");
        return 0;
    }else
    {
         log_i(LOG_FOTON, "FOTON VIN is changed!");
    }
    
    msg.msgid    = FT_MSG_CONFIG;
    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_FOTON;
    msg.msglen   = sizeof(cfg.vin) + sizeof(cfg.cfgid);

    cfg.cfgid = FT_CFG_VIN;
    strncpy(cfg.vin, (char *)new_para, len);
    cfg.vin[17] = 0;
    
    return tcom_send_msg(&msg, &cfg);

}

int ft_cartype_changed(CFG_PARA_ITEM_ID id, unsigned char *old_para,
                      unsigned char *new_para, unsigned int len)
{
  TCOM_MSG_HEADER msg;
  ft_cfg_t cfg;

  if(CFG_ITEM_FT_UDS_VEHICLE_TYPE != id)
  {
    log_e(LOG_FOTON, "error id:%d ",id);
    return 0;
  }

  /* not changed */
  if ( *old_para == *new_para)
  {
  log_o(LOG_FOTON, "FOTON eol cartype is not changed!");
  return 0;
  }
  else
  {
  log_i(LOG_FOTON, "FOTON eol cartype is changed!");
  }


  msg.msgid    = FT_MSG_CONFIG;
  msg.sender   = MPU_MID_FOTON;
  msg.receiver = MPU_MID_FOTON;
  msg.msglen   = sizeof(cfg.vin) + sizeof(cfg.cfgid);

  cfg.cfgid = FT_CFG_CARTYPE;
  cfg.cartype = *new_para;

  return tcom_send_msg(&msg, &cfg);
}

#endif

int ft_sim_changed(CFG_PARA_ITEM_ID id, unsigned char *old_para,
                          unsigned char *new_para, unsigned int len)
{
    TCOM_MSG_HEADER msg;
    ft_cfg_t cfg;

    if(CFG_ITEM_FT_SIM != id)
    {
        log_e(LOG_FOTON, "error id:%d ",id);
        return 0;
    }
    
    /* not changed */
    if (0 == strcmp((char *)old_para , (char *)new_para))
    {
        log_o(LOG_FOTON, "SIM num is not changed!");
        return 0;
    }
    
    msg.msgid    = FT_MSG_CONFIG;
    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_FOTON;
    msg.msglen   = sizeof(cfg.sim) + sizeof(cfg.cfgid);

    cfg.cfgid = FT_CFG_SIM;
    strncpy(cfg.sim, (char *)new_para, len);
    cfg.vin[12] = 0;
    
    return tcom_send_msg(&msg, &cfg);

}

int ft_port_changed(CFG_PARA_ITEM_ID id, unsigned char *old_para,
                          unsigned char *new_para, unsigned int len)
{
    TCOM_MSG_HEADER msg;
    ft_cfg_t cfg;

    if(CFG_ITEM_FT_PORT != id)
    {
        log_e(LOG_FOTON, "error id:%d ",id);
        return 0;
    }
    
    /* not changed */
    if (*old_para == *new_para)
    {
        log_o(LOG_FOTON, "FOTON port is not changed!");
        return 0;
    }
    
    msg.msgid    = FT_MSG_CONFIG;
    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_FOTON;
    msg.msglen   = sizeof(cfg.ftport) + sizeof(cfg.cfgid);

    cfg.cfgid = FT_CFG_FTPORT;
    cfg.ftport = *new_para;
		
    return tcom_send_msg(&msg, &cfg);

}

#ifdef FUNC_CAR_38						  
int  ft_shell_message(int argc, const char **argv)
{
	ft_message_allow_login = 1;//??????????
	tm_start(ft_messagewake_timer, 180*1000, TIMER_TIMEOUT_REL_ONCE);
	return 0;
}
#endif


int ft_shell_settermpara(int argc, const char **argv)
{
	uint8_t termpara = 0;
	uint8_t trans_can_msg_func_control = 0;//�ն�ת��CAN���Ĺ��ܿ���
	uint8_t bigdata_func_control = 0;//����Դ�����ݹ��ܿ���
	uint8_t faultcode_coll_func_control = 0;//����Դ������ɼ����ܿ���
	uint8_t fda_func_control = 0;//����Դ������ɼ����ܿ���
    if (argc != 1)
    {
        shellprintf(" usage:ftsettermpara <xxx>\r\n");
        return -1;
    }

 	termpara = atoi(argv[0]);
	trans_can_msg_func_control = termpara & 0x1;
	bigdata_func_control = (termpara&0x2)>>1;
	faultcode_coll_func_control = (termpara&0x4)>>2;
	fda_func_control = (termpara&0x8)>>3;
	
	if(trans_can_msg_func_control == 1)
	{
		STBIT(srv_evt_enable,0);
	}
	else
	{
		CLBIT(srv_evt_enable,0);
	}

	if(bigdata_func_control == 1)
	{
		STBIT(srv_evt_enable,1);
	}
	else
	{
		CLBIT(srv_evt_enable,1);
	}

	if(faultcode_coll_func_control == 1)
	{
		STBIT(srv_evt_enable,2);
	}
	else
	{
		CLBIT(srv_evt_enable,2);
	}

	if(fda_func_control == 1)
	{
		STBIT(srv_evt_enable,3);
	}
	else
	{
		CLBIT(srv_evt_enable,3);
	}
	
	if (cfg_set_para(CFG_ITEM_TRANS_CANMSG_FUNCCONTROL,&trans_can_msg_func_control,1))
	{
        shellprintf(" save can forward failed\r\n");
        return -2;
    }
	
	if (cfg_set_para(CFG_ITEM_BIGDATA_FUNCCONTROL,&bigdata_func_control,1))
	{
        shellprintf(" save bigdata func control\r\n");
        return -2;
    }
	if (cfg_set_para(CFG_ITEM_FAULTCODE_COLL_FUNCCONTROL,&faultcode_coll_func_control,1))
	{
        shellprintf(" save faultcode coll\r\n");
        return -2;
    }
	if (cfg_set_para(CFG_ITEM_FDA_FUNCCONTROL,&fda_func_control,1))
	{
        shellprintf(" save fda func control\r\n");
        return -2;
    }
    
    shellprintf(" save ok\r\n");

    return 0;

}

// int ft_shell_setversion(int argc, const char **argv)
// {
//     char ftzk_hw_ver[15];
//     char ftzk_sw_ver[15];

//     memset(ftzk_hw_ver, 0, sizeof(ftzk_hw_ver));
//     memset(ftzk_sw_ver, 0, sizeof(ftzk_sw_ver));
//     #ifdef FUNC_CAR_38
//     if(dev_get_part_no() == L179400000092)
//     {
//         strcpy(ftzk_hw_ver, FTZK_HW_VERSION_92);
//     }else
//     #endif
//     {
//         strcpy(ftzk_hw_ver, FTZK_HW_VERSION);
//     }
    
//     if(cfg_set_para(CFG_ITEM_FTZK_HW_VERSION, ftzk_hw_ver, sizeof(ftzk_hw_ver)-1))
//     {
//         shellprintf(" save ftzk_hw_ver failed\r\n");
//         return -2;
//     }
//     if(dev_get_part_no() == L179400000092)
//     {
//         strcpy(ftzk_sw_ver, FTZK_SW_VERSION_92);
//     }else
//     {
//         strcpy(ftzk_sw_ver, FTZK_SW_VERSION);
//     }

//     if(cfg_set_para(CFG_ITEM_FTZK_SW_VERSION, ftzk_sw_ver, sizeof(ftzk_sw_ver)-1))
//     {
//         shellprintf(" save ftzk_sw_ver failed\r\n");
//         return -2;
//     }

//     shellprintf(" save ok\r\n");

//     return 0;
// }


static void Str2Hex(unsigned char *pbDest, unsigned char *pbSrc, int nLen)
{
    char h1, h2;
    unsigned char s1, s2;
    int i;

    for (i = 0; i < nLen; i++)
    {
        h1 = pbSrc[2 * i];
        h2 = pbSrc[2 * i + 1];

        s1 = toupper(h1) - 0x30;

        if (s1 > 9)
        {
            s1 -= 7;
        }

        s2 = toupper(h2) - 0x30;

        if (s2 > 9)
        {
            s2 -= 7;
        }

        pbDest[i] = s1 * 16 + s2;
    }
}

static int ft_shell_check_pack(int argc, const const char **argv)
{

    TCOM_MSG_HEADER msg;
    unsigned char tembuf[1024];
    unsigned int datalen = 0;
    memset(tembuf,0x00,1024);
    
    if(argc ==1)
     {
        if (strlen(argv[0]) % 2)
        {
        log_e(LOG_FOTON, "shell input data error len = %d", strlen(argv[0]));
        return -1;
        }
        datalen = strlen((const char *)(argv[0])) / 2;
        Str2Hex(tembuf, (unsigned char *)argv[0], strlen((const char *)(argv[0])) / 2);
     }
    else
     {
      shellprintf("useage:tsptestdata xxxxxx");
      return -1;
     }
    tembuf[datalen]=ft_checksum(tembuf+2, datalen - 2);
    datalen++;
    //protocol_dump(LOG_FOTON, "FOTON", tembuf, datalen, 1);
    msg.sender = MPU_MID_FOTON;
    msg.receiver = MPU_MID_FOTON;
    msg.msgid = FT_MESSAGE_TSP_SHELL;
    msg.msglen = datalen;
    log_o(LOG_FOTON,"send tsp_shell_cmd");
    tcom_send_msg(&msg, tembuf);
    return 0;
}

static int ft_shell_set_platform(int argc,unsigned char** argv)
{
    int i =0;
    unsigned char* pargv = argv[0];
    unsigned char data[FT_PTF_CONFIG_WORD_LENGTH];
    if(argc != 1 || strlen((const char*)*argv) != FT_PTF_CONFIG_WORD_LENGTH*2)
    {
        shellprintf("usage : tspsetplat xxxxxxxxxxxxxxxxx :need length 24 ,input length%d , para num :%d\r\n",strlen((const char*)*argv),argc);
        return -1;
    }
    for ( i = 0 ; i < FT_PTF_CONFIG_WORD_LENGTH ; i++ )
    {
        sscanf( ( const char* )( pargv+i*2 ) , "%02x" , (unsigned int*)( data+i ));
    }

    shellprintf("%02x %02x %02x %02x %02x %02x %02x %02x\r\n",data[0],data[1],data[2],data[3],data[4],data[5],data[6],data[7]);
    shellprintf("%02x %02x %02x %02x %02x %02x %02x %02x\r\n",data[8],data[9],data[10],data[11],data[12],data[13],data[14],data[15]);
    shellprintf("%02x %02x %02x %02x %02x %02x %02x %02x\r\n",data[16],data[17],data[18],data[19],data[20],data[21],data[22],data[23]);
/*
    shellprintf("%02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x\r\n",\
    data[0],data[1],data[2],data[3],data[4],data[5],data[6],data[7],data[8],data[9],data[10],data[11],data[12],data[13],data[14],data[15],data[16],data[17]);
*/
    if(cfg_set_eol_para( EOL_CFG_ITEM_PLATFORM_CAHR , data , FT_PTF_CONFIG_WORD_LENGTH))
    {
        shellprintf("Set Abnormal\r\n");
        return -1;
    }
    ft_platform_init();
    shellprintf("Set OK\r\n");

    return 0;
}


static int ft_vin_sync()
{
    char vin[18];
    char gb_vin[18];
    char nevlink0_vin[18];
    char nevlink1_vin[18];
    memset(vin, 0, sizeof(vin));
    memset(gb_vin, 0, sizeof(gb_vin));
    memset(nevlink0_vin, 0, sizeof(nevlink0_vin));
    memset(nevlink1_vin, 0, sizeof(nevlink1_vin));
    
    int ret;
    unsigned int length = sizeof(vin);
    
#ifdef FOTON_AUTO_REG
	ret = cfg_get_eol_para(EOL_CFG_ITEM_FOTON_VIN, (unsigned char *)vin, &length);
#else
	ret = cfg_get_para(CFG_ITEM_FOTON_VIN, (unsigned char *)vin, &length);
#endif
    if(ret != 0)
    {
        log_e(LOG_FOTON,"foton vin get fail");
        return -1;
    }

    //foton vin is valid
    if(strlen(vin) == 0 || strncmp(vin, "00000000000000000", strlen(vin)) == 0)
        return -1;
    
    if (cfg_get_para(CFG_ITEM_GB32960_VIN, gb_vin, &length))
    {
        log_e(LOG_GB32960, "get GB32960 vin failed");
    }
    if (cfg_get_para(CFG_ITEM_GB32960_0_VIN, nevlink0_vin, &length))
    {
        log_e(LOG_GB32960, "get nevlink0 vin failed");
    }
    if (cfg_get_para(CFG_ITEM_GB32960_1_VIN, nevlink1_vin, &length))
    {
        log_e(LOG_GB32960, "get nevlink1 vin failed");
    }
    if(strlen(gb_vin) == 0 || strncmp(gb_vin, "00000000000000000", strlen(gb_vin)) != 0)
    {
        gb_set_vin((char *)vin);
    }
    if(strlen(nevlink0_vin) == 0 || strncmp(nevlink0_vin, "00000000000000000", strlen(nevlink0_vin)) != 0)
    {
        nevlink0_set_vin((char *)vin);
    }
    if(strlen(nevlink1_vin) == 0 || strncmp(nevlink1_vin, "00000000000000000", strlen(nevlink1_vin)) != 0)
    {
        nevlink1_set_vin((char *)vin);
    }
    
    return 0;
}

int thr_get_pm_st(void)
{
#if 0
    int st;
    PM_ST_LOCK();
    st = pm_pmst;
    PM_ST_UNLOCK();
    return st;
#else
    return pm_pmst;
#endif
}


void modulePM_Pm_state_subscribe_cb_func(const uint8_t *data,uint32_t *data_len)
{
    static uint8_t last_mode = PM_MS_WKUP,last_sms_wake=0xFF;
    PM_STRUCT info;

    memcpy((char *)&info, (char *)data, *data_len);

#if 0
	if((info.sleep_mode != last_mode) && (info.sleep_mode == PM_MS_WKUP))
		pwdg_food(gl20.state.pwdg_id,GL20_PWDG_TIMEOUT_MAX);

    PM_ST_LOCK();
    pm_pmst = info.sleep_mode;
    PM_ST_UNLOCK();
#else
    pm_pmst = info.sleep_mode;
#endif

    uint64_t sms_wake = 0;
    param_get_by_id_u64( PARA_CFG_ID_NET_SMS_WAKEUP , &sms_wake );

    if( last_sms_wake != sms_wake && sms_wake == 1)// other --> 1
    {
        ft_forbid_sleep_set(FORBID_SET,FT_FORBID_SLEEP_ID_SMS_WAKE);         //sms wake up
        ft_set_sms_allow_login(1);
        // get_ft_state_st()->network = 1;
        SET_FT_ALLOW_SLEEP(0);
        sms_wake = 2 ;
        param_set_by_id_u64( PARA_CFG_ID_NET_SMS_WAKEUP , sms_wake , 1 );
    }
    last_sms_wake = sms_wake;

    if(info.sleep_mode == last_mode)
    {
        return;
    }
    WARNN("modulePM_Pm_state_subscribe_cb_func,sleep_mode:%d",info.sleep_mode);
    last_mode = info.sleep_mode;
}

extern int ft_canacq_add_init( );
int ft_init(INIT_PHASE phase)
{
    int ret = 0,i;
    uint32_t reginf = 0, cfglen;
#if TERMINAL_MANAGE
	uint8_t char_tmp = 0;
#endif
    char ver[COM_APP_VER_LEN];
    ret |= ft_data_init(phase);
	#ifdef FOTON_BIGDATA
	ret |= ft_bigdata_init(phase);
	#endif
    #ifdef FOTON_AEBS_DWARN
    ret |= ft_aebs_dwarn_init(phase);
    ret |= ft_aeb_init(phase);
	#endif
	#ifdef FOTON_DM1
	ret |= ft_dm1_init(phase);
	#endif
    ret |= foton_lc_init(phase);
    #ifdef FOTON_POWERON_DIAG
	ret |= foton_remotediag_init(phase);
	ret |= ft_extend_init(phase);
    #endif
    ret |= ft_emergency_unlock_init(phase);
    ret |= ft_lcctrl_init(phase);
    ret |= ft_hfdata_init(phase); 
#ifdef FUNC_CAR_38
    ret |= ft_specific_event_init(phase);
    ret |= ft_dyn_event_init(phase);    //FOTON_DYNAMIC_EVENT
#endif //end of FUNC_CAR_38

    #ifdef FOTON_DRIVE_BEHAVIOR
    drb_init(phase);
    #endif
	
    #ifdef FOTON_CCS
    ccs_tsp_init(phase);
    #endif

    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            memset(ft_vin, 0, sizeof(ft_vin));
            memset(ft_iccid, 0, sizeof(ft_iccid));
            memset(ft_battcode, 0, sizeof(ft_battcode));
            ft_addr.url[0] = 0;
            ft_addr.port   = 0;
            ft_timeout   = 5;
            ft_regdate   = 0;
            ft_regseq    = 0;
            ft_register  = 0;
            for(i=0;i<CAN_TASK_NUM;i++)
            {
                can_sample_clear_queue(&can_sample_task[i].can_sample_queue);
                can_sample_task[i].timer_name = FT_CAN_SAMPLE_TASK0 + i;
                can_sample_tmp_clear_queue(&can_sample_all_tmp_buf[i]);
            }
            can_sample_send[0] = can_sample_send_task0;
            can_sample_send[1] = can_sample_send_task1;
            can_sample_send[2] = can_sample_send_task2;
            memcpy(can_sample_task[0].file_name_header,"task0",6);
            memcpy(can_sample_task[1].file_name_header,"task1",6);
            memcpy(can_sample_task[2].file_name_header,"task2",6);
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
            cfglen = sizeof(reginf);
            ret = rds_get(RDS_FOTON_REGSEQ, (unsigned char *) &reginf, &cfglen, ver);

            if (ret == 0)
            {
                ft_regdate = reginf >> 16;
                ft_regseq  = reginf;
            }
            else
            {
                reginf = 0;
                ret = rds_update_once(RDS_FOTON_REGSEQ, (unsigned char *) &reginf, sizeof(reginf));
            }

            cfglen = sizeof(ft_addr.url);
            ret |= cfg_get_para(CFG_ITEM_FOTON_URL, ft_addr.url, &cfglen);
            cfglen = sizeof(ft_addr.port);
            ret |= cfg_get_para(CFG_ITEM_FOTON_PORT, &ft_addr.port, &cfglen);
            log_i(LOG_FOTON, " get port=%d, url=%s",ft_addr.port, ft_addr.url);
            cfglen = sizeof(odo_back_value);
            ret |= cfg_get_para(CFG_ODO_DATA_SAVE, &odo_back_value,&cfglen);
            cfglen = sizeof(ft_vin);
            #ifdef FOTON_AUTO_REG
            ret |= cfg_get_eol_para(EOL_CFG_ITEM_FOTON_VIN, ft_vin, &cfglen);
            #else
            ret |= cfg_get_para(CFG_ITEM_FOTON_VIN, ft_vin, &cfglen);
            #endif

            cfglen = sizeof(ft_cartype);
            #ifdef FOTON_AUTO_REG
            ret |= cfg_get_eol_para(EOL_CFG_ITEM_FT_UDS_VEHICLE_TYPE, &ft_cartype, &cfglen);
            #else
            ret |= cfg_get_para(CFG_ITEM_FT_UDS_VEHICLE_TYPE, &ft_cartype, &cfglen);
            #endif

            cfglen = sizeof(ft_regintv);
            ret |= cfg_get_para(CFG_ITEM_FOTON_REGINTV, &ft_regintv, &cfglen);
            cfglen = sizeof(ft_timeout);
            ret |= cfg_get_para(CFG_ITEM_FOTON_TIMEOUT, &ft_timeout, &cfglen);
            cfglen = sizeof(ft_register);
            #ifdef FOTON_AUTO_REG
            ret |= cfg_get_eol_para(EOL_CFG_ITEM_FOTON_REGSTAT, &ft_register, &cfglen);
            ft_register = 0;
            #else
            ret |= cfg_get_para(CFG_ITEM_FT_REGISTER, &ft_register, &cfglen);
            #endif

			#if TERMINAL_MANAGE
			cfglen = 1;
			cfg_get_para(CFG_ITEM_TRANS_CANMSG_FUNCCONTROL,&char_tmp,&cfglen);
			if(char_tmp == 1)
			{
				STBIT(srv_evt_enable,0);
			}
			else
			{
				CLBIT(srv_evt_enable,0);
			}

			cfglen = 1;
			cfg_get_para(CFG_ITEM_BIGDATA_FUNCCONTROL,&char_tmp,&cfglen);
			if(char_tmp == 1)
			{
				STBIT(srv_evt_enable,1);
			}
			else
			{
				CLBIT(srv_evt_enable,1);
			}
			cfglen = 1;
			cfg_get_para(CFG_ITEM_FAULTCODE_COLL_FUNCCONTROL,&char_tmp,&cfglen);
			if(char_tmp == 1)
			{
				STBIT(srv_evt_enable,2);
			}
			else
			{
				CLBIT(srv_evt_enable,2);
			}

			cfglen = 1;
			cfg_get_para(CFG_ITEM_FDA_FUNCCONTROL,&char_tmp,&cfglen);
			if(char_tmp == 1)
			{
				STBIT(srv_evt_enable,3);
			}
			else
			{
				CLBIT(srv_evt_enable,3);
			}
			#endif


//pki init----------
            unsigned char str[256];
            memset(str, 0 , 256);
            cfglen = 256;
            memset(str, 0, sizeof(str));
            unsigned short tmpshort = 0;
            unsigned char PkiCaEnable = 0;
            
            //��ʽ֤�����ƽ̨��ַ
            ret |= cfg_get_para(CFG_ITEM_CERT_NET_ADDRESS, str, &cfglen);
            if (str[0] == '\0')
            {
                memcpy(str,"pkicms.foton.com.cn",strlen("pkicms.foton.com.cn"));//formal platform
                ret |= cfg_set_para(CFG_ITEM_CERT_NET_ADDRESS, str, cfglen);

                //��ʽ֤�����ƽ̨�˿ں�
                cfglen = sizeof ( tmpshort );
                tmpshort = 4443;
                ret |= cfg_set_para(CFG_ITEM_CERT_NET_PORT,( unsigned char * ) &tmpshort,cfglen);

                //PKI����ʹ��
                cfglen = sizeof(PkiCaEnable);
                PkiCaEnable = 0xF;
                ret |= cfg_set_para(CFG_PKI_ENABLE,&PkiCaEnable,cfglen);

                
            }
            
#if 0
            cfglen = sizeof ( tmpshort );
            ret |= cfg_get_para ( CFG_ITEM_CERT_NET_PORT, &tmpshort, &cfglen);
            if(tmpshort == 0)
            {
                tmpshort = 4443;
                ret |= cfg_set_para(CFG_ITEM_CERT_NET_PORT,( unsigned char * ) &tmpshort,cfglen);
            }
            
            //PKI����ʹ��
            cfglen = sizeof(PkiCaEnable);
            ret |= cfg_get_para ( CFG_PKI_ENABLE, &PkiCaEnable, &cfglen);
            if(PkiCaEnable == 0)
            {
                PkiCaEnable = 0xF;
                ret |= cfg_set_para(CFG_PKI_ENABLE,&PkiCaEnable,cfglen);
            }
#endif
// pki init end----------

            ret |= shell_cmd_register("encode", ft_encodetest, "test encode ");
            #ifdef FUNC_CAR_38
            ret |= pm_reg_handler(MPU_MID_FOTON, ft_allow_sleep_handler);
            #endif
            ret |= shell_cmd_register("ftstat", ft_shell_status, "show FOTON status");
            // ret |= shell_cmd_register("ftsetvin", ft_shell_setvin, "set FOTON vin");
            ret |= shell_cmd_register("ftsetaddr", ft_shell_setaddr, "set FOTON server address");
            ret |= shell_cmd_register("ftsettmout", ft_shell_settmout, "set FOTON server timeout");
            ret |= shell_cmd_register("ftsetregtm", ft_shell_setregtm, "set FOTON register period");
            ret |= shell_cmd_register("ftsuspend", ft_shell_suspend, "stop FOTON");
            ret |= shell_cmd_register("ftresume", ft_shell_resume, "open FOTON");
			ret |= shell_cmd_register("ftsethbintv", ft_shell_set_heartbeat, "set heartbeat period ");
            ret |= shell_cmd_register("ftodoshow", ft_shell_odo_show, "show or set odo save value,");
            
			/*comm_code(7)*/
            ret |= shell_cmd_register("ftsettid", ft_shell_settid, "set Terminal ID");

			/*std_simcode*/
            ret |= shell_cmd_register("ftsetsim", ft_shell_setsim, "set sim phone num");

			/*trace_code*/
            ret |= shell_cmd_register("ftsetdtn", ft_shell_setdtn, "set Ternninal traceablity number ");
			/*terminal_kind; default ZKC02B*/
			/*ECU Model number*/
            ret |= shell_cmd_register("ftsetdevtype", ft_shell_setdevtype, "set devices type");
			ret |= shell_cmd_register("ftsetdevsn", ft_shell_setdevsn, "set devices number");
            ret |= shell_cmd_register("ftsettype", ft_shell_settype, "set engine type");
            ret |= shell_cmd_register("ftsetport", ft_shell_setport, "set foton port");		
		#ifdef FUNC_CAR_38
            ret |= shell_cmd_register("ftsetreg", ft_shell_set_register, "set foton register status");
            ret |= shell_cmd_register("ftrcv", ft_shell_rcv_register, "set foton receive");
			ret |= shell_cmd_register("ft_msssage", ft_shell_message, "set foton receive");
            ret |= shell_cmd_register("ftsettermpara", ft_shell_settermpara, "set terminal para");
			ret |= shell_cmd_register("ftsetversion", ft_shell_setversion, "set version number");
            ret |= shell_cmd_register("tsptestdata", ft_shell_check_pack, "checkout package date");
            ret |= shell_cmd_register("certstatus",ft_certstatus,"check status");
            ret |= shell_cmd_register("certsync",ft_certsync,"check sync");
            ret |= shell_cmd_register("certdid",ft_certdid,"check did");
            ret |= shell_cmd_register ( "setpkienable", shell_set_pki_enable, "set pki/ca enable" );
            ret |= shell_cmd_register ( "cmssetaddr", shell_set_cms_netaddress, "set CMS IP and port" );
            ret |= shell_cmd_register("ftsetplat", ft_shell_set_platform, "set platform config word");
        #endif

#ifdef FUNC_CAR_38
		#ifdef FOTON_AUTO_REG
			ret |= eol_cfg_register(EOL_CFG_ITEM_FOTON_VIN, ft_eol_vin_changed);
            ret |= eol_cfg_register(EOL_CFG_ITEM_FT_UDS_VEHICLE_TYPE , ft_eol_cartpye_changed);
        #else
			ret |= cfg_register(CFG_ITEM_FOTON_VIN, ft_vin_changed);
            ret |= cfg_register(CFG_ITEM_FT_UDS_VEHICLE_TYPE, ft_cartype_changed);
        #endif
        
            //ret |= cfg_register(CFG_ITEM_FT_SIM, ft_sim_changed);
            //ret |= cfg_register(CFG_ITEM_FT_PORT, ft_port_changed);		
#endif

            ret |= can_register_callback(ft_can_callback);
            //ret |= nm_reg_status_changed(NM_PUBLIC_NET, ft_nm_callback);
#ifdef FUNC_CAR_38            
            ret |= nm_register_status_changed(ft_nm_callback);
            
            ret |= nm_register_get_ota_status(ft_get_ota_status);
#endif
            ret |= can_sample_creat_timer();

			ret |= tm_create(TIMER_REL, FT_MESSAGE_WAKEUP, MPU_MID_FOTON, &ft_messagewake_timer);
            //add for gb link vin sync
            ft_vin_sync();

            ret |= tm_create(TIMER_REL, FT_MSG_DOORLOCK_REP_TICK, MPU_MID_FOTON, &ft_doorlck_timer);

            ret |= ft_canacq_add_init();
            ret |= ft_platform_init();

            param_get_by_id_u32(PARA_CFG_GB_VERSION, &gb_version);
            printf(" [L5_STARTUP] gb_version %u \n",gb_version);
            ft_soc_back_value_sync(1);
            break;
    }

    return ret;
}


int init_ft_init(void)
{
    int ret = 0;
    uint32_t cfglen = sizeof(g_hardtype);
    
    printf(" [L5_STARTUP] mpu initing ... \n");

    //paramcb_resigster((paramcb_t *)PARAMCB_NODE(L5_ACTIVE),1);
    param_register_client();
    cfg_get_para(CFG_ITEM_HARD_TYPE, &g_hardtype, &cfglen);
    
#if 0
    ret |= moduleModemNetDial_register_client("ModuleModemNM_Client_L5");
#endif

    ret |= moduleGNSS_register_client("ModuleGNSS_Client_L5");

    ret |= moduleUpgrade_register_client("moduleUpgrade_Client_L5");

    //ret |= moduleUpgrade_UpgradeChange_subscribe(moduleUpgrade_state_subscribe_L5_callback);
    ret |= modulePM_register_client("ModulePM_register_L5");
    ret |= moduleSyncTime_register_client("ModuleSyncTime_register_L5");

    ret |= modulePM_Pm_state_subscribe(modulePM_Pm_state_subscribe_cb_func);

#ifdef FOTON_POWERON_DIAG
    ret |= ModuleUDSClient_register_client("ModuleUDSClient_REMOTE_DAIG");
    ret |= moduleUDSClient_Response_subscribe(moduleUDSClient_Response);
    poweron_diag_init(INIT_PHASE_INSIDE);
    poweron_diag_init(INIT_PHASE_RESTORE);
    poweron_diag_init(INIT_PHASE_OUTSIDE);
#endif

    tcom_init(INIT_PHASE_INSIDE);
    tcom_init(INIT_PHASE_RESTORE);
    tcom_init(INIT_PHASE_OUTSIDE);

    shell_init(INIT_PHASE_INSIDE);
    shell_init(INIT_PHASE_RESTORE);
    shell_init(INIT_PHASE_OUTSIDE);
#ifdef FUNC_CAR_38
    sock_init(INIT_PHASE_INSIDE);
    sock_init(INIT_PHASE_RESTORE);
    sock_init(INIT_PHASE_OUTSIDE);
#endif
    ft_init(INIT_PHASE_INSIDE);
    ft_init(INIT_PHASE_RESTORE);
    ft_init(INIT_PHASE_OUTSIDE);

#ifdef FOTON_G5_CHECK
    g5_init(INIT_PHASE_INSIDE);
    g5_init(INIT_PHASE_RESTORE);
    g5_init(INIT_PHASE_OUTSIDE);
#else
    gb_init(INIT_PHASE_INSIDE);
    gb_init(INIT_PHASE_RESTORE);
    gb_init(INIT_PHASE_OUTSIDE);
#endif

    ftp_init(INIT_PHASE_INSIDE);
    ftp_init(INIT_PHASE_RESTORE);
    ftp_init(INIT_PHASE_OUTSIDE);

    nevlink0_init(INIT_PHASE_INSIDE);
    nevlink0_init(INIT_PHASE_RESTORE);
    nevlink0_init(INIT_PHASE_OUTSIDE);

    nevlink1_init(INIT_PHASE_INSIDE);
    nevlink1_init(INIT_PHASE_RESTORE);
    nevlink1_init(INIT_PHASE_OUTSIDE);

    httpuploader_init(INIT_PHASE_INSIDE);
    httpuploader_init(INIT_PHASE_RESTORE);
    httpuploader_init(INIT_PHASE_OUTSIDE);
    lcctrl_init(INIT_PHASE_INSIDE);
    lcctrl_init(INIT_PHASE_RESTORE);
    lcctrl_init(INIT_PHASE_OUTSIDE);
    set_dbg_level(2);

    {
        int ret;
        char dbc[256] = {0};
        
        ret = param_get_by_id_string(PARA_CFG_DBC_PATH, dbc, sizeof(dbc) - 1);
        if(!ret){
            init_dbc(dbc);
            //init_dbc("/usrdata/current/data/image/dbc/FOTON_M4_[0]_192_96_24_250_V1.5.15_X.dbc");
            printf(" [L5_STARTUP] init_dbc by %s\n", dbc);
        }else{
            init_dbc("/oemapp/current/data/dbc/default.dbc");
            printf(" [L5_STARTUP] init_dbc by default.dbc\n");
        }
    }
    
    printf(" [L5_STARTUP] mpu inited. \n");
    
    tcom_run();
    ft_run();
#ifdef FOTON_POWERON_DIAG 
    poweron_diag_run();
#endif

#ifdef FOTON_G5_CHECK
    g5_run();
#else
    gb_run();
#endif

    nevlink0_run();
    nevlink1_run();
    httpuploader_run();
    lcctrl_run();

    return 0;
}
DECLARE_INIT(ft_init);


int ft_run(void)
{
    int ret = 0;
    pthread_t tid;

    ret = pthread_create(&tid, NULL, (void *)ft_main, NULL);

    if (ret != 0)
    {
        log_e(LOG_FOTON, "pthread_create failed, error: %s", strerror(errno));
        return ret;
    }

    return 0;
}


int gl20_xpc_send_msg(MPU_CMD_TYPE_ENUM cmd_type, uint8_t *data, unsigned size)
{
   int retv = 0;
   unsigned _cmd_type = 0;

    if(_cmd_type >= MPU_CMD_MAX)
    {
        ERROR("cmd_typ(%u) is error!",cmd_type);
    }

   _cmd_type = cmd_type;

   IDUMP("xpc_send_msg",data,size);
   INFOR("_cmd_type = %d\n", _cmd_type);

   errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", _cmd_type,size, (void*)data, size);

   if(errno || retv)
   {
      ERROR("error :%d,retv = %d \n", errno, retv);
      return -1;
   }

   return 0;
}

gl20_prot_t *gl20_get_prot_ptr(void)
{
    return &state.prot;
}

int ft_set_addr(const char *url, uint16_t port)
{
    TCOM_MSG_HEADER msg;
    ft_cfg_t cfg;

    if (strlen(url) > 255)
    {
        log_e(LOG_FOTON, "url length must be less than 255: %s", url);
        return -1;
    }

    msg.msgid    = FT_MSG_CONFIG;
    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_FOTON;
    msg.msglen   = sizeof(cfg.addr) + sizeof(cfg.cfgid);

    cfg.cfgid = FT_CFG_ADDR;
    strcpy(cfg.addr.url, url);
    cfg.addr.port = port;

    return tcom_send_msg(&msg, &cfg);
}

#if 0
int ft_set_vin(const char *vin)
{
    char ftvin[18];
    
    if (strlen(vin) != 17)
    {
        log_e(LOG_FOTON, "vin number must be 17 charactor: %s", vin);
        return -1;
    }

	#ifdef FOTON_AUTO_REG
		ft_register = 0;
		cfg_set_eol_para(EOL_CFG_ITEM_FOTON_REGSTAT, &ft_register, 1);
	#endif
	
    memcpy(ftvin,vin,17);
    ftvin[17] = 0;
	log_e(LOG_FOTON, "ft_set_vin ftvin: %s", ftvin);
    #ifdef FOTON_AUTO_REG
    if (cfg_set_eol_para(EOL_CFG_ITEM_FOTON_VIN, ftvin, sizeof(ftvin)))
    #else
    if (cfg_set_para(CFG_ITEM_FOTON_VIN, ftvin, sizeof(ftvin)))
    #endif
    {
        log_e(LOG_FOTON, "save vin failed");
        return -1;
    }
    
    return 0;
}
#endif

extern char ap_vin[18];
int ft_set_vin(const char *vin)
{
    unsigned char ftvin[18],old_vin[18];
    memset(old_vin, 0, sizeof(old_vin));
    unsigned int vinlength = sizeof(old_vin);
	cfg_get_eol_para(EOL_CFG_ITEM_FOTON_VIN, (unsigned char *)old_vin, &vinlength);
	
	if (strlen(vin) != 17)
    {
        log_e(LOG_FOTON, "vin number must be 17 charactor: %s", vin);
        return -1;
    }
    memcpy(ftvin,vin,17);
    ftvin[17] = 0;

    ft_clean_odo_back((const unsigned char*)ftvin);
    
    #ifdef FOTON_AUTO_REG			
	if (cfg_set_eol_para(EOL_CFG_ITEM_FOTON_VIN, ftvin, sizeof(ftvin)))                		    
	{
		log_e(LOG_FOTON, "save vin failed");
		return -1;
	}
	#else	
    if (cfg_set_para(CFG_ITEM_FOTON_VIN, ftvin, sizeof(ftvin)))
    {
        log_e(LOG_FOTON, "save vin failed");
        return -1;
    }
    #endif
	if (cfg_set_para(CFG_ITEM_FTTSP_VIN, ftvin, sizeof(ftvin)))
    {
        log_e(LOG_FOTON, "save tspvin failed");
        return -1;
    }

    #ifdef FOTON_AUTO_REG
    ft_eol_vin_changed(EOL_CFG_ITEM_FOTON_VIN, old_vin, ftvin, sizeof(ftvin));
    //zuohao because of ap_vin undefined memcpy((char *)ap_vin, vin, 17);
    #endif

    return 0;
}

int ft_set_datintv(uint16_t period)
{
    TCOM_MSG_HEADER msg;
    ft_cfg_t cfg;

    msg.msgid    = FT_MSG_CONFIG;
    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_FOTON;
    msg.msglen   = sizeof(cfg.datintv) + sizeof(cfg.cfgid);

    cfg.cfgid = FT_CFG_DATINTV;
    cfg.datintv = period;

    return tcom_send_msg(&msg, &cfg);
}

int ft_set_regintv(uint16_t period)
{
    TCOM_MSG_HEADER msg;
    ft_cfg_t cfg;

    msg.msgid    = FT_MSG_CONFIG;
    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_FOTON;
    msg.msglen   = sizeof(cfg.regintv) + sizeof(cfg.cfgid);

    cfg.cfgid = FT_CFG_REGINTV;
    cfg.regintv = period;

    return tcom_send_msg(&msg, &cfg);
}

int ft_set_timeout(uint16_t timeout)
{
    TCOM_MSG_HEADER msg;
    ft_cfg_t cfg;

    msg.msgid    = FT_MSG_CONFIG;
    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_FOTON;
    msg.msglen   = sizeof(cfg.timeout) + sizeof(cfg.cfgid);

    cfg.cfgid = FT_CFG_TIMEOUT;
    cfg.timeout = timeout;

    return tcom_send_msg(&msg, &cfg);
}

int ft_shell_rcv_register(int argc, const char **argv)
{
    unsigned char status;
    unsigned char rcvbuf[49] = {0x23,0x23,0x81,0xFE,0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,
                                0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,0x0E,0X01,0x00,0x19,0x14,0x05,0x0E,0x00,0x00,0x00,
                                0x06,0xA0,0x01,0xA1,0x01,0xA2,0x02,0xA3,0x00,0x00,0x02,0x13,0xA3,0x00,0x00,0x02,0x14,0xA4,0xFA
                               };
    unsigned char rcvbuf1[44] = {0x23,0x23,0x81,0xFE,0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,
                                0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,0x0E,0X01,0x00,0x14,0x14,0x05,0x0E,0x01,0x01,0x01,
                                0x05,0xA0,0x01,0xA1,0x01,0xA2,0x01,0xA3,0x00,0x00,0x02,0x14,0xA4,0x0A
                               };
    unsigned char rcvbuf2[44] = {0x23,0x23,0x81,0xFE,0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,
                                0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,0x0E,0X01,0x00,0x0D,0x14,0x06,0x09,0x0F,0x28,0x02,
                                0x03,0xA0,0x02,0xA1,0x03,0xA5,0x78
                               };
    
    
    if (argc != 1)
    {
        shellprintf(" usage: ftrcv <xxx>\r\n");
        return -1;
    }

    status = atoi(argv[0]);
    if(status == 0)
    {
        ft_do_receive_test(rcvbuf);
    }
    else if(status == 1)
    {
        ft_do_receive_test(rcvbuf1);
    }
    else if(status == 2)
    {
        ft_do_receive_test(rcvbuf2);
    }
    else if(status == 254)
    {
//        log_i(LOG_FOTON, "ft_free_lst[%d]",list_count(&ft_free_lst));
    }
    else if(status == 255)
    {
        log_i(LOG_FOTON, "can_sample_task 0st head[%d] tail[%d]",can_sample_task[0].can_sample_queue.head,can_sample_task[0].can_sample_queue.tail);
        log_i(LOG_FOTON, "can_sample_task 1st head[%d] tail[%d]",can_sample_task[1].can_sample_queue.head,can_sample_task[1].can_sample_queue.tail);
        log_i(LOG_FOTON, "can_sample_task 2st head[%d] tail[%d]",can_sample_task[2].can_sample_queue.head,can_sample_task[2].can_sample_queue.tail);
        log_i(LOG_FOTON, "can_sample_all_tmp_buf 0st head[%d] tail[%d]",can_sample_all_tmp_buf[0].head,can_sample_all_tmp_buf[0].tail);
        log_i(LOG_FOTON, "can_sample_all_tmp_buf 1st head[%d] tail[%d]",can_sample_all_tmp_buf[1].head,can_sample_all_tmp_buf[1].tail);
        log_i(LOG_FOTON, "can_sample_all_tmp_buf 2st head[%d] tail[%d]",can_sample_all_tmp_buf[2].head,can_sample_all_tmp_buf[2].tail);
        log_i(LOG_FOTON, "can_sample_task 0st file head[%d] tail[%d]",can_sample_task[0].r_index,can_sample_task[0].w_index);
    }
    else
    {

    }

    return 0;
}

extern int httpuploader_allow_sleep_get(void);
static int shcmd_ftstat(unsigned argc, const char** argv)
{
#if 0
    unsigned apn_ch1 =0;
    if (argc > 2) {
        sh_leave(-1, "Invaild param\n");
    }
    char IP[256] = {0};
    if(argc == 2)
    {
        if (sscanf(argv[1], "%u", &apn_ch1) != 1)
        {
            sh_print(" error: \"%s\" is a invalid apn_ch1\r\n", argv[1]);
            return -1;
        }
    }
    else 
        apn_ch1 = GL20_APN_CHN;
    if(!net_GetIpAddresByURL(apn_ch1,(const char*)argv[0],IP,sizeof(IP)))
    {
         INFOR("ip:%s",  IP);
    }
#else
    uint16_t i = 0;
    uint16_t j = 0;
    uint16_t k = 0;
    if (argc > 2) {
        if (sscanf(argv[0], "%hu", &i) != 1){
            sh_print(" error: \"%s\" is a invalid i\r\n",i);
        }
        if (sscanf(argv[1], "%hu", &j) != 1){
            sh_print(" error: \"%s\" is a invalid j\r\n",j);
        }
        if(i == 1){
            sh_print("forbid=0x%X save=%d fota=%d http=%d busy=%d\r\n",ft_forbid_sleep_get(),ft_data_save_doing,fota_allow_sleep_st(0),httpuploader_allow_sleep_get(),fda_compressor_busy());
            if(j == 1){
                for(k = 0; k < FT_FORBID_SLEEP_ID_MAX; k++){
                    sh_print("who:%d tick=%d\r\n",k,ft_forbid_sleep_tick[k]);
                }
            }
        }
    }else if(argc <= 2){
        // sh_print(" forwarding to main control %s\r\n", argv[1]);
        ft_shell_status(argc, argv);
    }
#endif
    sh_leave(0, 0);
}
DECLARE_SHCMD(ftstat, "ftstat", "Usage:ftstat\n");


void L5_check_version(void)
{

    char appv[64];
    int retv;
#if 0
    char *chr_mcu;
    char *chr_dbc;
    char path[128];
    unsigned errn = param_get_by_id_string(GB_CFG_DBC_PATH,path,sizeof(path));
    if (errn) 
    {
        WARNN("Failed to get parameter 'dbc_path': %d", errn);
    }
    else
    {
        chr_dbc = strchr(path,'V');
        if(chr_dbc!=NULL)
        {
            sprintf(login_version.dbc_ver,"%.2s",chr_dbc+1);
            // strncpy((char *)buf + len,dbc,2);       
            INFOR("DBC: %s\n",login_version.dbc_ver);
        }
    }
#endif

    inst_mpuver_read(APP_FW_VERSION_PATH, versions.mpu_ver_fromfile, sizeof(versions.mpu_ver_fromfile));
    memcpy(versions.mpu_ver, COM_APP_MAIN_VER, sizeof(COM_APP_MAIN_VER));

    inst_mcuver_read(APP_FW_VERSION_PATH, versions.mcu_ver_fromfile, sizeof(versions.mcu_ver_fromfile));
    retv = mcu_appver(appv, sizeof(appv));
    if (retv >= 0) 
    {
        ERROR(" read ver from mcu: (%d)(%s) \n", retv, appv);
        snprintf(versions.mcu_ver, sizeof(versions.mcu_ver) - 1, "%s", appv);
    }
    else
    {
        ERROR(" read ver from mcu failed: (%d) \n", retv);
    }
    inst_fwver_read(APP_FW_VERSION_PATH, versions.fw_ver, sizeof(versions.fw_ver));

}


static int shcmd_versions(unsigned argc, const char** argv)
{
    L5_check_version();
    sh_print(" mpu : %s\r\n", versions.mpu_ver);
    sh_print(" mcu : %s\r\n", versions.mcu_ver);
    sh_print(" mpu_: %s\r\n", versions.mpu_ver_fromfile);
    sh_print(" mcu_: %s\r\n", versions.mcu_ver_fromfile);
    sh_print(" fw_ : %s\r\n", versions.fw_ver);
    sh_leave(0, 0);
}
DECLARE_SHCMD(versions, "versions", "Usage:versions\n");


static void test_upg_tbox_cb(int evt, char *par)
{
    int par_local;
    switch (evt)
    {
        case CURL_EX_FAIL:
            INFOR("[ftp download] fail!");
            break;

        case CURL_EX_OK:
            INFOR("[ftp download] OK!");
            //snd_upgrade_common();
            break;

        case CURL_EX_PCT:
            par_local = *((int *)par);
            INFOR("[ftp download] percentage: %d%%", par_local);
            break;

        default:
            break;
    }
    return;
}

static int shcmd_ftptest(unsigned argc, const char** argv)
{
    icurl_req_t ftp_req = {0};
    static char ftpURL[256];
    int ret;
    
    if (argc != 2) {
        sh_leave(-1, "Invaild param\n");
    }

    INFOR(" getting from url0: (%s)", argv[0]);
    INFOR(" getting from url1: (%s)", argv[1]);
    
    memset(ftpURL, 0, sizeof(ftpURL));
    strncpy(ftpURL, argv[1], sizeof(ftpURL) - 1);
    ftp_req.url = ftpURL;
    ftp_req.localpath = "/mnt/sdcard/update_dir/upgradefile.zip"; /* strlen(localpath) < 128 */
    //icurl_get_interface(ftp_req.net_interface, sizeof(ftp_req.net_interface), NET_APN_2);
    strcat(ftp_req.net_interface, "br0");
    ftp_req.req = CURL_REQ_GET;
    ftp_req.callback = test_upg_tbox_cb;
    ftp_req.timeout = 60 * 3;
    ftp_req.retry_times = 2;

    ret = i_curl_request(&ftp_req);
    if(ret >= 0){
        sh_print(" ftp requested on idx (%d)", ret);
        WARNN(" ftp requested on idx (%d)", ret);
        sh_leave(0, 0);
    }else{
        sh_leave(-1, " ftp request failed\n");
    }
}
DECLARE_SHCMD(ftptest, "ftptest", "Usage:ftptest <url>\n");

static int shcmd_dumpcfg(unsigned argc, const char **argv)
{
    sh_print("FOTON_VIN    : %s\n", ft_vin);
    sh_print("FOTON_URL    : %s\n", ft_addr.url);
    sh_print("FOTON_PORT   : %hu\n", ft_addr.port);
    sh_print("REG_INTERVAL : %hu\n", ft_regintv);
    sh_print("FT_TIMEOUT   : %hu\n", ft_timeout);
    sh_print("FT_REGSTAT   : %hhu\n", ft_register);
    sh_print("GNSSDATA_LEN : %d\n", sizeof(GNSS_DATA));
    sh_leave(0);

    return 0; 
}
DECLARE_SHCMD(dumpcfg, "get foton cfg", "Usage: dumpcfg\n");

void foton_check_pki_cert_backups(ft_stat_t *state)
{
    static char last_lg = 0;

    if( last_lg == 0 && state->login == 1 ) //logout -> login
    {
        pki_file_backup(CERTS_PATH,CERTS_BACKUPS_PATH);
    }
    last_lg = state->login;
}

int ft_get_logint_st()
{
    return state.login;
}


static int shcmd_dumppki(unsigned argc, const char **argv)
{
    uint8_t un_char = 0; 
    unsigned short un_short = 0;
    unsigned int cfglen = 0;  
    char cms_net_address[256];
    unsigned short cms_net_port = 0; 
    int cert_use_flag = 0;

    cfglen  = 1;
    cfg_get_para(CFG_PKI_ENABLE,&un_char,&cfglen);

    cfglen = 2;
    cfg_get_para(CFG_ITEM_PKI_FOTON_PORT, &un_short, &cfglen);  

    cfglen = 256;
    cfg_get_para(CFG_ITEM_CERT_NET_ADDRESS, cms_net_address, &cfglen);

    cfglen = 2;
    cfg_get_para(CFG_ITEM_CERT_NET_PORT, &cms_net_port, &cfglen);

    cfglen = 4;
    cfg_get_para ( CFG_ITEM_CERT_USED, &cert_use_flag, &cfglen);

    sh_print("pki enable    : %d\n", un_char);
    sh_print("tsp port      : %d\n", un_short);
    sh_print("cert ip       : %s\n", cms_net_address);
    sh_print("cert port     : %d\n", cms_net_port);
    sh_print("cert use flag : %d\n", cert_use_flag);

	sh_leave(0);

    return 0; 
}
DECLARE_SHCMD(dumppki, "get foton pki_info", "Usage: dumppki\n");

static int shcmd_testcert(unsigned argc, const char **argv)
{
    uint8_t un_char = 0; 
    unsigned short un_short = 0;
    unsigned int cfglen = 0;  
    char cms_net_address[256];
    unsigned short cms_net_port = 0; 
    int cert_use_flag = 0;
    char c_32[32] = {0};

    cfglen  = 1;
    cfg_get_para(CFG_PKI_ENABLE,&un_char,&cfglen);

    cfglen = 2;
    cfg_get_para(CFG_ITEM_FOTON_PORT, &un_short, &cfglen);  

    cfglen = 256;
    cfg_get_para(CFG_ITEM_CERT_NET_ADDRESS, cms_net_address, &cfglen);

    cfglen = 2;
    cfg_get_para(CFG_ITEM_CERT_NET_PORT, &cms_net_port, &cfglen);

    cfglen = 4;
    cfg_get_para ( CFG_ITEM_CERT_USED, &cert_use_flag, &cfglen);

    cfglen = 13;
    cfg_get_eol_para(EOL_CFG_ITEM_FT_SIM, c_32, &cfglen);

    sh_print("pki enable    : %d\n", un_char);
    sh_print("tsp port      : %d\n", un_short);
    sh_print("cert ip       : %s\n", cms_net_address);
    sh_print("cert port     : %d\n", cms_net_port);
    sh_print("cert use flag : %d\n", cert_use_flag);
    sh_print("cert vin      : %s\n", DEV_VIN);
    sh_print("cert sn       : %s\n", DEV_SN_TBOX_ID);
    sh_print("cert sn       : %s\n", c_32);


    if (ioTSecuSrv_Is_start()) 
    {
        sh_print("ioTSecuSrv_Is_start fail!!!");
        return -1;
    }

    if (0 == ioTSecuSrv_sync_para(DEV_SN_TBOX_ID,DEV_VIN, DEV_UIN , DEV_IMEI , cms_net_address , cms_net_port , PRIVATE_PrePasswd))
    {
        if (ioTSecuSrv_certStatus())
        {
            sh_print(" certStatus :%X \r\n",ioTSecuSrv_certStatus());
            if (0 == ioTSecuSrv_update_cert())
            {
                sh_print ("szitrus_did() OK\n"); 
            }
            else
            {
                sh_print ("szitrus_did() fail\n"); 
            }    
        }
        else
        {
            sh_print(" cert OK \n");
             
        }
    }
    else
    {
         sh_print(" sync_para fail \n");
    }
    

	sh_leave(0);

    return 0; 
}
DECLARE_SHCMD(testcert, "get foton pki_info", "Usage: testcert\n");

static void ft_data_time_show(void)
{
    unsigned time_s, time_ms;
    unsigned timestamp;
    int64_t timestamp_s;
    int64_t timestamp_ms;
	int64_t linux_ms;

	/*取相对时间戳 单位:S*/
	timestamp =  can_time(ft_can_tag);
	sh_print(" can_timestamp: %d, time: %s\r\n",timestamp,RTC_STR(timestamp));
	
	/*取相对时间戳 s、ms*/
	rtc_gettime(&time_s, &time_ms);
	sh_print(" rtc_gettime_s: %d, time: %s, time_ms: %d, time2sec %u, sec2time(time2sec) %u\r\n",time_s,RTC_STR(time_s),time_ms, rtc_time2sec(time_s), rtc_sec2time(rtc_time2sec(time_s)));

	/*取得绝对时间戳 单位:S*/
	timestamp_s = rtc_time2sec(time_s) + UnixSec_20000101;
	sh_print(" abtimestamp_s: %"PRId64" S\r\n",timestamp_s);
	
	/*取得绝对时间戳 单位:MS*/
 	timestamp_ms = (1000 * timestamp_s) + (time_ms % 1000);
	sh_print("abtimestamp_ms: %"PRId64" MS\r\n",timestamp_ms);

	linux_ms= get_timestamp_ms();
	sh_print("      linux_ms: %"PRId64" MS\r\n",linux_ms );
}

static int shcmd_showtime(unsigned argc, const char **argv)
{
    sh_print("ft_show_time\n");
    ft_data_time_show();
    sh_leave(0);
}
DECLARE_SHCMD(showtime, "ft show time", "Usage: showtime \n");

static int shcmd_ftsetaddr(unsigned argc, const char **argv)
{
    uint32_t cfglen;
    char     url[256] = {0};
    uint16_t port;

    cfglen = sizeof(url);
    cfg_get_para(CFG_ITEM_FOTON_URL, url, &cfglen);
    
    cfglen = sizeof(port);
    cfg_get_para(CFG_ITEM_FOTON_PORT, &port, &cfglen);

    sh_print(" old url and port: %s, %d\n", url, port);
    sh_print(" new url and port: %s, %s\n", argv[0], argv[1]);

    port = atoi(argv[1]);
    if (cfg_set_para(CFG_ITEM_FOTON_URL, (void *)argv[0], sizeof(url)) ||
        cfg_set_para(CFG_ITEM_FOTON_PORT, &port, sizeof(port)))
    {
        sh_print(" set failed\n");
        return -1;
    }
            
    sh_print(" set success, taking effect ...\n");
    ft_set_addr(argv[0], port);
    
    sh_leave(0);
}
DECLARE_SHCMD(ftsetaddr, "ftsetaddr", "Usage: ftsetaddr \n");

static int shcmd_ftsuspend(unsigned argc, const char **argv)
{
    if (0 == argc)
    {
        shellprintf(" Usage: ftsuspend <0/1>\r\n");
        return SHELL_INVALID_PARAMETER;
    }else if(1 == argc){
        TCOM_MSG_HEADER msg;
        msg.sender   = MPU_MID_FOTON;
        msg.receiver = MPU_MID_FOTON;
        msg.msglen   = 0;

        if (argv[0][0] == '0'){
            msg.msgid    = FT_MSG_SUSPEND;
            shellprintf("ftdata report suspend\r\n");
        }else{
            msg.msgid    = FT_MSG_RESUME;
            shellprintf("ftdata report resume\r\n");
        }
        tcom_send_msg(&msg, NULL);
    }
    shellprintf("cmd execute completed\r\n");
    return 0;
}
DECLARE_SHCMD(ftsuspend, "ftdata report suspend", "Usage: ftsuspend <0/1> \n");

static int shcmd_ftlogset(unsigned argc, const char **argv)
{
    if (!argc) sh_leave(-1, "Missing <task>\n");
    if (argc > 2) sh_leave(-1, "Invalid argument '%s'\n", argv[2]);

    if(strlen(argv[0]) == 1){
        switch (argv[0][0]) {
            case 'e': set_ftdbg_loglv(LOGLV_ERROR); break;
            case 'w': set_ftdbg_loglv(LOGLV_WARNN); break;
            case 'i': set_ftdbg_loglv(LOGLV_INFOR); break;
            case 'd': set_ftdbg_loglv(LOGLV_DEBUG); break;
            default : sh_leave(-1, "Invalid argument '%s'\n", argv[1]);
        }
    }else{
        if(strstr(argv[0], "ee")){
            set_dbg_level(LOGLV_ERROR);
        }else if(strstr(argv[0], "ww")){
            set_dbg_level(LOGLV_WARNN);
        }else if(strstr(argv[0], "ii")){
            set_dbg_level(LOGLV_INFOR);
        }else if(strstr(argv[0], "dd")){
            set_dbg_level(LOGLV_DEBUG);
        }else if(strstr(argv[0], "login-0")){
            login_debug = 0;
        }else if(strstr(argv[0], "login-1")){
            login_debug = 1;
        }else{
            set_dbg_level(LOGLV_INFOR);
        }
    }
    shellprintf("cmd execute completed\r\n");
    return 0;
}
DECLARE_SHCMD(ftlogset, "Set LOG-level for ft report data.", "Usage: ftlogset <i/d> \n");