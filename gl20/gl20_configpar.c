
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "shell.h"
#include "param.h"
#include "mcu.h"
#include "systime.h"
#include "rtc.h"
#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include "gl20_ConfigCode.h"
#include "gl20_pb_codec.h"
#include "gl20_prot.h"
#include "gl20_data.h"
#include "gl20_configpar.h"
#include "commonapi/ModuleUpgradeClientImpl.h"
#include "gl_fun_config.h"
#include "icurl_api.h"
#include "ble_key.h"
#include "app_version.h"
#include "ftp_api.h"
#include "log.h"
//#include "ftp_api.h"
//#include "upgrade.h"


#define CONFIG_ITME_OK      1
#define CONFIG_ITME_FAIL    0

/* 因为不连续，所以必须查表 */
char gl20_bartoselfsn_year_tab[30] = {'1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F', 'G', \
                                    'H', 'J', 'K', 'L', 'M', 'N', 'P', 'R', 'S', 'T', 'V', 'W', 'X', 'Y'
};

char gl20_bartoselfsn_mou_tab[12] = \
{'1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C'};

char gl20_bartoselfsn_day_tab[31] = \
{
        '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'J', 'K', 'L', 'M', 'N', 'P', \
    'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y'
};

static glpb_config_result_t Config_Res;



static int get_config_apn(unsigned char *val, unsigned int *len);
static int config_ns_serveraddr(int32_t intval, char *stringval, int boolval);
static int get_config_ns_serveraddr(unsigned char *val, unsigned int *len);
static int get_config_tsp_nopki_serveraddr(unsigned char *val, unsigned int *len);
static int set_config_tsp_nopki_serveraddr(int32_t intval, char *stringval, int boolval);
static int get_config_tsp_single_serveraddr(unsigned char *val, unsigned int *len);
static int set_config_tsp_single_serveraddr(int32_t intval, char *stringval, int boolval);
static int get_config_tsp_double_serveraddr(unsigned char *val, unsigned int *len);
static int set_config_tsp_double_serveraddr(int32_t intval, char *stringval, int boolval);
static int set_config_tsp_user(int32_t intval, char *stringval, int boolval);
static int get_config_tsp_user(unsigned char *val, unsigned int *len);
static int set_config_tsp_pswd(int32_t intval, char *stringval, int boolval);
static int get_config_tsp_pswd(unsigned char *val, unsigned int *len);
static int get_config_dbc_version(unsigned char *val, unsigned int *len);
static int get_config_mpu_version(unsigned char *val, unsigned int *len);
static int get_config_mcu_version(unsigned char *val, unsigned int *len);
static int get_config_tbox_version(unsigned char *val, unsigned int *len);
static int get_config_tbox_cur_config(unsigned char *val, unsigned int *len);
static int set_config_word_update(int32_t intval, char *stringval, int boolval);
static int set_config_upgrade_tbox_url(int32_t intval, char *stringval, int boolval);
static int get_config_upgrade_tbox_url(unsigned char *val, unsigned int *len);
static int config_log_upload_path(int32_t intval, char *stringval, int boolval);
static int get_config_log_upload_path(unsigned char *val, unsigned int *len);
static int config_recharge_volval(int32_t intval, char *stringval, int boolval);
static int get_recharge_volval(unsigned char *val, unsigned int *len);

//static int config_rctrl_all(int32_t intval, char *stringval, int boolval);
//static int get_rctrl_all(unsigned char *val, unsigned int *len);
static int config_rctrl_doorlock(int32_t intval, char *stringval, int boolval);
static int get_rctrl_doorlock(unsigned char *val, unsigned int *len);
static int config_rctrl_searchvehi(int32_t intval, char *stringval, int boolval);
static int get_rctrl_searchvehi(unsigned char *val, unsigned int *len);
static int config_rctrl_seatheat(int32_t intval, char *stringval, int boolval);
static int get_rctrl_seatheat(unsigned char *val, unsigned int *len);
static int config_rctrl_power(int32_t intval, char *stringval, int boolval);
static int get_rctrl_power(unsigned char *val, unsigned int *len);
static int config_rctrl_aircondition(int32_t intval, char *stringval, int boolval);
static int get_rctrl_aircondition(unsigned char *val, unsigned int *len);
static int config_rpt_interval(int32_t intval, char *stringval, int boolval);
static int get_rpt_interval(unsigned char *val, unsigned int *len);
static int get_proximity_unlock(unsigned char *val, unsigned int *len);
static int get_left_lock(unsigned char *val, unsigned int *len);
static int gl20_set_pki_req(int32_t intval, char *stringval, int boolval);
static int gl20_get_pki_cannst(unsigned char *val, unsigned int *len);
static int set_batt_undercharge(int val, char *stringval, int len);
static int config_intecharg_volval(int32_t intval, char *stringval, int boolval);
static int get_intecharg_volval(unsigned char *val, unsigned int *len);

const gl20_config_item_t config_Items[] = 
{
    /*{"MSG_TIMEOUT",              CONFIG_DATA_UINT, config_msgtimeout_fn, get_config_msgtimeout},
    {"MSG_RETRY_NUMBERS",          CONFIG_DATA_UINT, config_msgretrynum_fn, get_config_msgretrynum},
    {"MSG_RETRY_DURATION",         CONFIG_DATA_UINT, config_msgretryduration_fn, get_config_msgretryduration},
    {"TEM_DATA_STORE_MAXTIME",     CONFIG_DATA_UINT, NULL},
    {"STANDBY_MAXTIME",            CONFIG_DATA_UINT, NULL},
    {"SLEEP_POLL_MAXTIME_1",       CONFIG_DATA_UINT, NULL},
    {"SLEEP_POLL_MAXTIME_2",       CONFIG_DATA_UINT, NULL},
    {"SLEEP_POLL_INTERVAL_1",      CONFIG_DATA_UINT, NULL},
    {"SLEEP_POLL_INTERVAL_2",      CONFIG_DATA_UINT, NULL},
    {"DTC_T1",                     CONFIG_DATA_UINT, config_dtc_t1_fn, get_config_dtc_t1},
    {"DTC_T2",                     CONFIG_DATA_UINT, config_dtc_t2_fn, get_config_dtc_t2},*/
    {"RVS_INTERVAL",               CONFIG_DATA_UINT, config_rpt_interval,get_rpt_interval},
   /*{"PM25_PULL_DELAY",            CONFIG_DATA_UINT, NULL},
    {"JOURNAL_LOG_MAX",            CONFIG_DATA_UINT, NULL},
    {"RC_TIMEOUT",                 CONFIG_DATA_UINT, config_doortimeout, get_config_doortimeout},*/
    {"SET_LOW_VOLTAGE",            CONFIG_DATA_UINT, config_recharge_volval, get_recharge_volval},
/*  {"RES_TIMEOUT",                CONFIG_DATA_UINT, config_restimeout, get_config_restimeout},
    {"RWS_TIMEOUT",                CONFIG_DATA_UINT, config_rwstimeout, get_config_rwstimeout},
    {"PROTOBUFFER_UPLOAD_URL_IP",  CONFIG_DATA_UINT, NULL},
    {"PROTOBUFFER_UPLOAD_URL_PORT",CONFIG_DATA_UINT, NULL},
    {"CAN_DATA",                   CONFIG_DATA_UINT, NULL},
    {"CONTROL_TBOX_TAMPER",        CONFIG_DATA_UCHAR,NULL},
    {"CONTROL_FENCE",              CONFIG_DATA_UCHAR,NULL},*/
//  {"CONTROL_ALL",                CONFIG_DATA_UCHAR, config_rctrl_all, get_rctrl_all},
    {"CONTROL_DOOR",               CONFIG_DATA_UCHAR, config_rctrl_doorlock, get_rctrl_doorlock},
//  {"CONTROL_WIN",                CONFIG_DATA_UCHAR,config_controlwin, get_config_controlwin},
//  {"CONTROL_TRUNK",              CONFIG_DATA_UCHAR,config_controltrunk, get_config_controltrunk},
    {"FIND_CAR",                   CONFIG_DATA_UCHAR, config_rctrl_searchvehi, get_rctrl_searchvehi},
    {"SEAT_HEAT",                  CONFIG_DATA_UCHAR, config_rctrl_seatheat,get_rctrl_seatheat},
//  {"SCHEDULE_CHARGE",            CONFIG_DATA_UCHAR,NULL},
//  {"CONTROL_PM25",               CONFIG_DATA_UCHAR,NULL},
//  {"SPEED_LIMIT",                CONFIG_DATA_UCHAR,NULL},
    {"CONTROL_POWER",              CONFIG_DATA_UCHAR, config_rctrl_power, get_rctrl_power},
    {"CONTROL_AIR",                CONFIG_DATA_UCHAR, config_rctrl_aircondition, get_rctrl_aircondition},
  /*{"ECALL_NUMBER",               CONFIG_DATA_UCHAR,NULL},
    {"ECALL_NUMBER_B",             CONFIG_DATA_UCHAR,NULL},
    {"BCALL_NUMBER",               CONFIG_DATA_UCHAR,NULL},
    {"BCALL_NUMBER_B",             CONFIG_DATA_UCHAR,NULL},
    {"ICALL_NUMBER",               CONFIG_DATA_UCHAR,NULL},
    {"ICALL_NUMBER_B",             CONFIG_DATA_UCHAR,NULL},
    {"SMS_NUMBER",                 CONFIG_DATA_UCHAR,NULL},
    {"CALLBACK_TIME",              CONFIG_DATA_UCHAR,NULL},
    {"LOGGING",                    CONFIG_DATA_UCHAR,NULL},
    {"LOGGING_UPLOAD_URL",         CONFIG_DATA_UCHAR,NULL},
    {"LOGGING_UPLOAD_MAX_LENGTH",  CONFIG_DATA_UCHAR,NULL},*/
    {"APN",                        CONFIG_DATA_STRING,NULL, get_config_apn},
  /*{"GSEN_DETECT_TIME",           CONFIG_DATA_UCHAR,NULL},
    {"GSEN_DETECT_COUNTS",         CONFIG_DATA_UCHAR,NULL},
    {"GSEN_DETECT_SP",             CONFIG_DATA_UCHAR,NULL},
    {"GSEN_WAITING_TIME",          CONFIG_DATA_UCHAR,NULL},*/  
    {"NS_SERVER_ADDR",             CONFIG_DATA_STRING, config_ns_serveraddr, get_config_ns_serveraddr},
    {"TSP_SERVER_ADDR_NOPKI",      CONFIG_DATA_STRING, set_config_tsp_nopki_serveraddr, get_config_tsp_nopki_serveraddr},
    {"TSP_SERVER_ADDR_SINGLE",     CONFIG_DATA_STRING, set_config_tsp_single_serveraddr, get_config_tsp_single_serveraddr},
    {"TSP_SERVER_ADDR_DUAL",       CONFIG_DATA_STRING, set_config_tsp_double_serveraddr, get_config_tsp_double_serveraddr},
    {"TSP_SERVER_USRNAME",         CONFIG_DATA_STRING, set_config_tsp_user, get_config_tsp_user},
    {"TSP_SERVER_PASSWORD",        CONFIG_DATA_STRING, set_config_tsp_pswd, get_config_tsp_pswd},
    {"TBOX_SOFTVERSION",	      CONFIG_DATA_STRING,NULL, get_config_tbox_version},
    {"MPU_SOFTVERSION",         CONFIG_DATA_STRING,NULL, get_config_mpu_version},
    {"MCU_SOFTVERSION",         CONFIG_DATA_STRING,NULL, get_config_mcu_version},
    {"DBC_SOFTVERSION",         CONFIG_DATA_STRING,NULL, get_config_dbc_version},
    {"TBOX_CURRENT_CONFIG_WORD",CONFIG_DATA_STRING, NULL, get_config_tbox_cur_config},
    {"TBOX_CONFIG_WORD_UPDATE", CONFIG_DATA_STRING, set_config_word_update,  NULL},
    {"REMOTE_UPGRADE_ADDRESS",  CONFIG_DATA_STRING, set_config_upgrade_tbox_url,get_config_upgrade_tbox_url},
    {"LOGGING_UPLOAD_URL",      CONFIG_DATA_STRING, config_log_upload_path,get_config_log_upload_path},
    {"GENERATE_DIGITAL_KEY",    CONFIG_DATA_STRING, gl20_digital_key_generate,NULL},
    {"UPLOAD_DIGITAL_KEY_STATUS",  CONFIG_DATA_UINT,NULL,get_digital_key_status}, 
    {"REPLACE_TRIGGER_DK_UPDATE",  CONFIG_DATA_UINT,gl20_digital_key_replace,NULL}, 
    {"DK_LEFT_LOCK",  CONFIG_DATA_UINT, gl20_dk_left_lock,get_left_lock}, 
    {"DK_PROXIMITY_UNLOCK",  CONFIG_DATA_UINT, gl20_dk_proximity_unlock,get_proximity_unlock}, 
    {"APPLY_CERT",  CONFIG_DATA_UINT, gl20_set_pki_req,NULL}, 
    {"UPLOAD_CERT_STATUS",  CONFIG_DATA_UINT, NULL,gl20_get_pki_cannst}, 
    {"BATT_UNDERCHARGE_REMINDER_CONFIG",  CONFIG_DATA_UINT, set_batt_undercharge,NULL}, 
    {"SMART_RECHARGE_VOLTAGE_THRESHOLD",  CONFIG_DATA_UINT, config_intecharg_volval, get_intecharg_volval},  // ÖÇÄÜ²¹µçãÐÖµ
};


static const uint8_t TSP_CONFIG_MAP[2] = {Disable, Enable};
static const uint8_t CONFIG_TSP_MAP[3] = {0, 0, 1};

const gl20_config_item_t *gl20_get_configitem(void)
{
    return config_Items;
}

int gl20_get_itemnum(void)
{
    return sizeof(config_Items)/sizeof(gl20_config_item_t);
}

#if 0
static int config_rctrl_all(int32_t intval, char *stringval, int boolval)
{
    uint8_t setval = intval;
    INFOR("intval = %d\r\n",intval); //转义 0: 禁止   1： 开启
    setval += 1;
    set_funconfig_value(FUNC_RMTCTL_SWITCH,setval);
    INFOR(" set FUNC_RMTCTL_SWITCH val:%d!\r\n",setval);
    return 0;
}

static int get_rctrl_all(unsigned char *val, unsigned int *len)
{
    uint8_t value = 0;
    value = get_funconfig_value(FUNC_RMTCTL_SWITCH);

    value = (value >= 1) ? value - 1 : value;
    *len = sizeof(value);
    memcpy(val,(void*)&value,*len);
    return 0;
}
#endif

static int config_rctrl_doorlock(int32_t intval, char *stringval, int boolval)
{
    uint8_t setval = 0;
    INFOR("boolval = %d\r\n",boolval); 
    setval = TSP_CONFIG_MAP[intval]; //转义 0: 禁止   1： 开启
    if(set_funconfig_value(FUNC_DOORLOCK_SWITCH,setval))
    {
        Synchronize_messages_configbyte_once(SYNC_HEXCHGE);
    }
    DEBUG(" set FUNC_DOORLOCK_SWITCH boolval :%d,val:%d!\r\n",boolval,setval);
    return 0;
}


static int get_rctrl_doorlock(unsigned char *val, unsigned int *len)
{
    uint8_t value = 0;
    value = get_funconfig_value(FUNC_DOORLOCK_SWITCH);
    value = value > Enable ? 0 : value;
    value = CONFIG_TSP_MAP[value];
    *len = sizeof(value);
    memcpy(val,(void*)&value,*len);
    return 0;
}


static int config_rctrl_searchvehi(int32_t intval, char *stringval, int boolval)
{
    uint8_t setval = 0;
    INFOR("boolval = %d\r\n",boolval); 
    setval = TSP_CONFIG_MAP[boolval]; //转义 0: 禁止   1： 开启
    if(set_funconfig_value(FUNC_RMTCTL_FINDCAR_SWITCH,setval))
    {
        Synchronize_messages_configbyte_once(SYNC_HEXCHGE);
    }
    DEBUG(" set FUNC_RMTCTL_FINDCAR_SWITCH boolval :%d, setval:%d\r\n",boolval,setval);
    return 0;
}


static int get_rctrl_searchvehi(unsigned char *val, unsigned int *len)
{
    uint8_t value = 0;
    value = get_funconfig_value(FUNC_RMTCTL_FINDCAR_SWITCH);
    value = value > Enable ? 0 : value;
    value = CONFIG_TSP_MAP[value];
    *len = sizeof(value);
    memcpy(val,(void*)&value,*len);
    return 0;
}

static int config_rctrl_seatheat(int32_t intval, char *stringval, int boolval)
{
    uint8_t setval = 0;
    INFOR("boolval = %d\r\n",boolval); 
    setval = TSP_CONFIG_MAP[boolval]; //转义 0: 禁止   1： 开启
    if(set_funconfig_value(FUNC_SEAT_HEAT_SWITCH,setval))
    {
        Synchronize_messages_configbyte_once(SYNC_HEXCHGE);
    }
    DEBUG(" set FUNC_SEAT_HEAT_SWITCH boolval :%d, setval:%d\r\n",boolval,setval);
    return 0;
}


static int get_rctrl_seatheat(unsigned char *val, unsigned int *len)
{
    uint8_t value = 0;
    value = get_funconfig_value(FUNC_SEAT_HEAT_SWITCH);
    value = value > Enable ? 0 : value;
    value = CONFIG_TSP_MAP[value];
    *len = sizeof(value);
    memcpy(val,(void*)&value,*len);
    return 0;
}


static int config_rctrl_power(int32_t intval, char *stringval, int boolval)
{
    uint8_t setval = 0;
    INFOR("boolval = %d\r\n",boolval); 
    setval = TSP_CONFIG_MAP[boolval]; //转义 0: 禁止   1： 开启
    if(set_funconfig_value(FUNC_RMTCTL_POWER_SWITCH,setval))
    {
        Synchronize_messages_configbyte_once(SYNC_HEXCHGE);
    }
    DEBUG(" set FUNC_RMTCTL_POWER_SWITCH boolval :%d, setval:%d\r\n",boolval,setval);
    return 0;
}


static int get_rctrl_power(unsigned char *val, unsigned int *len)
{
    uint8_t value = 0;
    value = get_funconfig_value(FUNC_RMTCTL_POWER_SWITCH);
    value = value > Enable ? 0 : value;
    value = CONFIG_TSP_MAP[value];
    *len = sizeof(value);
    memcpy(val,(void*)&value,*len);
    return 0;
}

static int config_rctrl_aircondition(int32_t intval, char *stringval, int boolval)
{
    uint8_t setval = 0;
    INFOR("boolval = %d\r\n",boolval); 
    setval = TSP_CONFIG_MAP[boolval]; //转义 0: 禁止   1： 开启
    if(set_funconfig_value(FUNC_RMTCTL_AC_SWITCH,setval))
    {
        Synchronize_messages_configbyte_once(SYNC_HEXCHGE);
    }
    DEBUG(" set FUNC_RMTCTL_AC_SWITCH boolval :%d, setval:%d\r\n",boolval,setval);
    return 0;
}


static int get_rctrl_aircondition(unsigned char *val, unsigned int *len)
{
    uint8_t value = 0;
    value = get_funconfig_value(FUNC_RMTCTL_AC_SWITCH);
    value = value > Enable ? 0 : value;
    value = CONFIG_TSP_MAP[value];
    *len = sizeof(value);
    memcpy(val,(void*)&value,*len);
    return 0;
}


static int get_config_apn(unsigned char *val, unsigned int *len)
{
    char apn1[256] = {0};
    char apn2[256] = {0};
    char apn3[256] = {0};
    char apn4[256] = {0};
    char apn[1024] = {0};
    int  apnlen = 0;

    memset(apn, 0x0,sizeof(apn));
    if(param_get_by_id_string(PARA_CFG_APN1, apn1, sizeof(apn1) - 1))
    {
        ERROR("Fail to get PARA_CFG_APN1 from configfile "); 
        return -1;
    }
    
    strcpy(apn,apn1);
    apnlen += strlen(apn1);

    apn[apnlen++] = ';';
    apn[apnlen++] = ' ';
    apn[apnlen++] = ' ';

    if(param_get_by_id_string(PARA_CFG_APN2, apn2, sizeof(apn2) - 1))
    {
        ERROR("Fail to get PARA_CFG_APN2 from configfile "); 
        return -1;
    }

    strcpy(apn + apnlen,apn2);
    apnlen += strlen(apn2);
    apn[apnlen++] = ';';
    apn[apnlen++] = ' ';
    apn[apnlen++] = ' ';

    if(param_get_by_id_string(PARA_CFG_APN3, apn3, sizeof(apn3) - 1))
    {
        ERROR("Fail to get PARA_CFG_APN3 from configfile "); 
        return -1;
    }

    strcpy(apn + apnlen,apn3);
    apnlen += strlen(apn3);
    apn[apnlen++] = ';';
    apn[apnlen++] = ' ';
    apn[apnlen++] = ' ';

    if(param_get_by_id_string(PARA_CFG_APN4, apn4, sizeof(apn4) - 1))
    {
        ERROR("Fail to get PARA_CFG_APN4 from configfile "); 
        return -1;
    }

    strcpy(apn + apnlen,apn4);
    apnlen += strlen(apn4);
    apn[apnlen] = '\0';

    DEBUG("apn :%s",apn);

    *len = apnlen;
    memcpy(val, (unsigned char *)apn, *len);
    return 0;

}


static int config_ns_serveraddr(int32_t intval, char *stringval, int boolval)
{
    char    url[256];
    uint16_t port;

    if (sscanf(stringval, "%255[^:]:%hu", url, &port) != 2)
    {
        ERROR(" error: \"%s\" is a invalid addr\r\n", stringval);
        return -1;
    }

    if (strlen(url) > 63)
    {
        ERROR(" error: url length can't over 63 charactores\r\n");
        return -1;
    }

    if(param_set_by_id_string(PARA_CFG_GB32960_URL, url, 1))
    {
        ERROR("Fail to save GB32960 url to configfile\n");
        return -1;
    }

    if(param_set_by_id_i64(PARA_CFG_GB32960_PORT, port, 1))
    {
        ERROR("Fail to save GB32960 port to configfile\n");
        return -1;
    }

    INFOR(" set gb addr ok!\r\n");
    return 0;
}

static int get_config_ns_serveraddr(unsigned char *val, unsigned int *len)
{
    char    url[128] = {0};
    uint16_t port;
    char tmpbuf[256] = {0}; 

    if(param_get_by_id_string(PARA_CFG_GB32960_URL, url, sizeof(url) - 1))
    {
        ERROR("Fail to get GB32960 url from configfile "); 
        return -1;
    }

    if(param_get_by_id_u16(PARA_CFG_GB32960_PORT, &port))
    {
        ERROR("Fail to get GB32960 port from configfile "); 
        return -1;
    }        

    sprintf(tmpbuf, "%s:%d", url, port);
    *len = strlen(tmpbuf);
    memcpy(val, (unsigned char *)tmpbuf, *len);
    return 0;

}

static int get_config_tsp_nopki_serveraddr(unsigned char *val, unsigned int *len)
{
    char    url[128] = {0};
    uint16_t port;
    char tmpbuf[256] = {0}; 

    if(param_get_by_id_string(PARA_CFG_GL20_URL, url, sizeof(url) - 1))
    {
        ERROR("Fail to get  url from configfile "); 
        return -1;
    }

    if(param_get_by_id_u16(PARA_CFG_GL20_PORT, &port))
    {
        ERROR("Fail to get  port from configfile "); 
        return -1;
    }        

    sprintf(tmpbuf, "%s:%d", url, port);
    *len = strlen(tmpbuf);
    memcpy(val, (unsigned char *)tmpbuf, *len);
    
    return 0;
}

static int set_config_tsp_nopki_serveraddr(int32_t intval, char *stringval, int boolval)
{
    char  url[128] = {0};
    uint16_t port;
    
    DEBUG( "stringval:%s \r\n", stringval);
   
    if (sscanf(stringval, "%127[^:]:%hu", url, &port) != 2)
    {
        ERROR(" error: \"%s\" is a invalid addr\r\n", stringval);
        return -1;
    }

    if (strlen(url) > 128)
    {
        ERROR(" error: url length can't over 63 charactores\r\n");
        return -1;
    }

    if(param_set_by_id_string(PARA_CFG_GL20_URL, url, 1))
    {
        ERROR("Fail to save gl20 url to configfile\n");
        return -1;
    }

    if(param_set_by_id_i64(PARA_CFG_GL20_PORT, port, 1))
    {
        ERROR("Fail to save gl20 port to configfile\n");
        return -1;
    }
    return 0;
}

static int get_config_tsp_single_serveraddr(unsigned char *val, unsigned int *len)
{
    char    url[128] = {0};
    uint16_t port;
    char tmpbuf[256] = {0}; 

    if(param_get_by_id_string(PARA_CFG_GL20_SINGLE_URL, url, sizeof(url) - 1))
    {
        ERROR("Fail to get single url from configfile "); 
        return -1;
    }

    if(param_get_by_id_u16(PARA_CFG_GL20_SINGLE_PORT, &port))
    {
        ERROR("Fail to get single port from configfile "); 
        return -1;
    }        

    sprintf(tmpbuf, "%s:%d", url, port);
    *len = strlen(tmpbuf);
    memcpy(val, (unsigned char *)tmpbuf, *len);
    
    return 0;
}



static int set_config_tsp_single_serveraddr(int32_t intval, char *stringval, int boolval)
{
    char  url[128] = {0};
    uint16_t port;

    DEBUG( "single stringval:%s \r\n", stringval);
    if (sscanf(stringval, "%127[^:]:%hu", url, &port) != 2)
    {
        ERROR(" error: \"%s\" is a invalid addr\r\n", stringval);
        return -1;
    }

    if (strlen(url) > 128)
    {
        ERROR(" error: url length can't over 63 charactores\r\n");
        return -1;
    }

    //DEBUG( "single stringval single URL:%s \r\n", url);
    if(param_set_by_id_string(PARA_CFG_GL20_SINGLE_URL, url, 1))
    {
        ERROR("Fail to save gl20 url to configfile\n");
        return -1;
    }

    //DEBUG( "single stringval port:%d \r\n", port);
    if(param_set_by_id_u64(PARA_CFG_GL20_SINGLE_PORT, port, 1))
    {
        ERROR("Fail to save single gl20 port to configfile\n");
        return -1;
    }
    return 0;
}


static int get_config_tsp_double_serveraddr(unsigned char *val, unsigned int *len)
{
    char    url[128] = {0};
    uint16_t port;
    char tmpbuf[256] = {0}; 

    if(param_get_by_id_string(PARA_CFG_GL20_DOUBLE_URL, url, sizeof(url) - 1))
    {
        ERROR("Fail to get url from configfile "); 
        return -1;
    }

    if(param_get_by_id_u16(PARA_CFG_GL20_DOUBLE_PORT, &port))
    {
        ERROR("Fail to get port from configfile "); 
        return -1;
    }        

    sprintf(tmpbuf, "%s:%d", url, port);
    *len = strlen(tmpbuf);
    memcpy(val, (unsigned char *)tmpbuf, *len);
    
    return 0;
}


static int set_config_tsp_double_serveraddr(int32_t intval, char *stringval, int boolval)
{
    char    url[128] = {0};
    uint16_t port;
   
    DEBUG( "double stringval:%s \r\n", stringval);
    
    if (sscanf(stringval, "%127[^:]:%hu", url, &port) != 2)
    {
        ERROR(" error: \"%s\" is a invalid addr\r\n", stringval);
        return -1;
    }

    if (strlen(url) > 128)
    {
        ERROR(" error: url length can't over 63 charactores\r\n");
        return -1;
    }

    if(param_set_by_id_string(PARA_CFG_GL20_DOUBLE_URL, url, 1))
    {
        ERROR("Fail to set double url from configfile "); 
        return -1;
    }

    if(param_set_by_id_u64(PARA_CFG_GL20_DOUBLE_PORT, port,1 ))
    {
        ERROR("Fail to set double port from configfile "); 
        return -1;
    }        
    
    return 0;
}


static int set_config_tsp_user(int32_t intval, char *stringval, int boolval)
{
    if (strlen(stringval) > 64)
    {
        ERROR(" error: user length can't over 63 charactores\r\n");
        return -1;
    }

    if(param_set_by_id_string(PARA_CFG_GL20_USR, stringval, 1))
    {
        ERROR("Fail to save user to configfile\n");
        return -2;
    }
 
    return 0;
}



static int get_config_tsp_user(unsigned char *val, unsigned int *len)
{
    char  usr[64] = {0};
    size_t usrlen = sizeof(usr);
    if(param_get_by_id_string(PARA_CFG_GL20_USR, usr, sizeof(usr) - 1))
    {
        ERROR("Fail to get usr from configfile "); 
        return -1;
    }

    strncpy((char *)val, usr,usrlen);
    *len = strlen(usr);
    return 0;
}


static int set_config_tsp_pswd(int32_t intval, char *stringval, int boolval)
{
    if (strlen(stringval) > 63)
    {
        ERROR(" error: pswd length can't over 63 charactores\r\n");
        return -1;
    }

    if(param_set_by_id_string(PARA_CFG_GL20_PSWD, stringval, 1))
    {
        ERROR( "Fail to save pswd to configfile\n");
        return -2;
    }
   
    return 0;
}


static int get_config_tsp_pswd(unsigned char *val, unsigned int *len)
{
    char  pswd[64] = {0};
    size_t pswdlen = sizeof(pswd);
    if(param_get_by_id_string(PARA_CFG_GL20_PSWD, pswd, sizeof(pswd) - 1))
	{
        ERROR("Fail to get password from configfile "); 
        return -1;
    }

    strncpy((char *)val,pswd,pswdlen);
    *len = strlen(pswd);
    return 0;
}


static int get_config_dbc_version(unsigned char *val, unsigned int *len)
{
    char dbcpath[128] = {0};
    char *dbcversion = NULL;
    memset(dbcpath, 0x0 ,sizeof(dbcpath));
    if(param_get_by_id_string(PARA_CFG_DBC_PATH, dbcpath, sizeof(dbcpath) - 1))
    {
        ERROR("Fail to get dbc patch "); 
        return -1;
    }
    
    DEBUG("get dbc patch :%s ",dbcpath); 

    dbcversion = strrchr(dbcpath,'/');
    if(dbcversion)
    {
        strcpy((char *)val, dbcversion+1);
        *len = strlen(dbcversion) - 1;
        return 0;
    }

    INFOR("dbcversion = %s ",dbcversion); 

    return 0;
}

static int get_config_mpu_version(unsigned char *val, unsigned int *len)
{   
    char mpuver[64] = {0};
    size_t verlen = sizeof(mpuver);
    inst_mpuver_read(APP_FW_VERSION_PATH,mpuver,sizeof(mpuver));
    DEBUG("mpuver = %s ",mpuver); 
    strncpy((char*)val,mpuver,verlen);
    *len = strlen(mpuver);
    return 0;  
}

static int get_config_mcu_version(unsigned char *val, unsigned int *len)
{
    char mcuver[64] = {0};
    char *sfx = NULL;
    size_t verlen = sizeof(mcuver);

    mcu_appver(mcuver,verlen);
    DEBUG("mcuver = %s ",mcuver); 

    #if 0
    if(param_get_by_id_string(PARA_CFG_VERSION_MCU_APP,mcuver, sizeof(mcuver) - 1))
    {
        ERROR("Fail to get mcu version"); 
        return -1;
    }
    DEBUG("mcuver1 = %s ",mcuver); 
    #endif

    if((sfx = strchr(mcuver, ']')))
    {
        *(sfx+1) = 0;
    }

    //strncpy((char*)val,mcuver,verlen);
    *len = strlen (mcuver) ;
    memcpy(val, mcuver, *len);
    return 0;
}

static int get_config_tbox_version(unsigned char *val, unsigned int *len)
{
    char tboxver[64];
    size_t tboxvlen = sizeof(tboxver);

    memset(tboxver, 0, sizeof(tboxver));
    inst_fwver_read(APP_FW_VERSION_PATH,tboxver,tboxvlen);

    *len = strlen(tboxver);
    memcpy(val, (unsigned char *)tboxver, *len);
    return 0;
}

static int get_config_tbox_cur_config(unsigned char *val, unsigned int *len)
{
	char configbuf[64] = {0};
	memset(configbuf , 0x0 ,sizeof(configbuf));
    
    if (param_get_by_id_string(PARA_CFG_GL20_CONFIG_BYTE,configbuf, sizeof(configbuf) - 1))
    {
        ERROR("Fail to get config_byte configfile"); 
        return -1;
    }

    DEBUG("configbuf = %s ",configbuf); 
    *len = strlen(configbuf);
    memcpy(val, configbuf, *len);
    return 0;
}

static int set_config_word_update(int32_t intval, char *stringval, int boolval)
{
    char configbuf[64] = {0};
    char configstr[64] = {0};

    if(strlen(stringval) > sizeof(configbuf))
    {
        ERROR("stringval len is over");
        return -1;
    }

    memset(configbuf, 0x0 ,sizeof(configbuf));
	memset(configstr, 0x0 ,sizeof(configstr));
	strncpy(configbuf, stringval, FUNCTION_CONFIG_STR_LEN + 2);

    if(configbuf[0] != 0x30 || configbuf[1] != 0x31)//指令第一个字节为01
    {
        ERROR("TBOX_CONFIG_WORD_UPDATE byte_0 != 01");
        return -1;
    }
    memmove(configbuf,configbuf + 2,FUNCTION_CONFIG_STR_LEN);
	INFOR("set_config_word_update %s\r\n",configbuf);
    configbuf[FUNCTION_CONFIG_STR_LEN] = '\0';

    /*获取当前配置字内容*/
    funconfig_data_get(STR_TYPE,(uint8_t*)configstr, sizeof(configstr));

    if(strncmp(configstr,configbuf,FUNCTION_CONFIG_STR_LEN))  //配置字内容有更新
    {
       	INFOR("configstr ischange!");
		funconfig_data_set(STR_TYPE,(uint8_t*)configbuf,FUNCTION_CONFIG_STR_LEN); //更新字符串配置类型
        Synchronize_messages_configbyte_once(SYNC_STRCHGE);
    } 
    return  0;
}


static int snd_upgrade_common(void)
{
    Upgrade_struct req, rsp;
    memset(&req, 0, sizeof(req));
    memset(&rsp, 0, sizeof(rsp));
    strncpy(req.m_header.m_sender, "GL2.0", sizeof(req.m_header.m_sender));
    strncpy(req.m_msgBody, "/sdcard/update_dir/upgradefile.zip", sizeof(req.m_msgBody));
    req.m_header.m_type = UPG_REQ_MSG_TYPE_UPDATE;
    INFOR("Send upg msg to tb_upg!");
    int ret = moduleUpgrade_UpgradeGet_call((uint8_t *)&req, sizeof(req), (uint8_t *)&rsp);
    INFOR("moduleUpgrade_UpgradeGet_call ret :%d, rsp.m_msgBody[0] = %d",ret,rsp.m_msgBody[0]);
    if (rsp.m_msgBody[0] != 3) { /* 1 -- upgrading, 2 -- syncing, 3 -- succ */
        WARNN("Trigger failed, reply %d", rsp.m_msgBody[0]);
        return -1;
    }
    return 0;
}

#define _UPG_USED_CRUL
#ifdef _UPG_USED_CRUL
static void set_upgrade_tbox_curldld_cb(int evt, char *par)
{
    int par_local;
    switch (evt)
    {
        case CURL_EX_FAIL:
            INFOR("download fail!");
            break;

        case CURL_EX_OK:
            INFOR("download OK!");
            snd_upgrade_common();
            break;

        case CURL_EX_PCT:
            par_local = *((int *)par);
            INFOR("download percentage:%d%%", par_local);
            break;

        default:
            break;
    }
    return;
}
#else
static void update_tbox_ftp_cb(int evt, int par)
{
    switch (evt) {
        case FTP_ERROR:
            INFOR(" FTP: error code %d, %s\r\n", par, ftp_errstr(par));
            break;

        case FTP_FINISH:
            INFOR(" FTP: finished\r\n");
            snd_upgrade_common();
            break;

        case FTP_PROCESS:
            INFOR(" FTP: process %d%%\r\n", par);
            break;

        default:
            INFOR(" FTP: unknown event\r\n");
            break;
    }
}
#endif

void icurl_get_interface(char *device, size_t len, NET_APN_TYPE apnNum) {
    PARAM_ITEM_ID apn_id = PARA_CFG_NET_APN2_IFACE;
    switch (apnNum) {
        case NET_APN_1: apn_id = PARA_CFG_NET_APN1_IFACE; break;
        case NET_APN_2: apn_id = PARA_CFG_NET_APN2_IFACE; break;
        case NET_APN_3: apn_id = PARA_CFG_NET_APN3_IFACE; break;
        case NET_APN_4: apn_id = PARA_CFG_NET_APN4_IFACE; break;
        default: break;        
    }
    int ret = param_get_by_id_string(apn_id, device, len);
    if (ret) {
        ERROR("get interface failure");
    } else {
        INFOR("used interface: %s", device);
    }
}

static int set_config_upgrade_tbox_url(int32_t intval, char *stringval, int boolval)
{
    int res = -1;
    if (!stringval || (strlen(stringval) >= 256)) {
        ERROR("Invaild param");
        return res;
    }
	
	if(param_set_by_id_string(PARA_CFG_GL20_UPGRADE_URL,stringval,1))
	{
	    ERROR("param Fail to set upgrade_url from configfile");
	}
	
    INFOR("url: %s", stringval);
#ifdef _UPG_USED_CRUL
    icurl_req_t info_tmpe;
    memset(&info_tmpe, 0, sizeof(info_tmpe));
    info_tmpe.url = stringval;
    info_tmpe.localpath = "/mnt/sdcard/update_dir/upgradefile.zip"; /* strlen(localpath) < 128 */
    icurl_get_interface(info_tmpe.net_interface, sizeof(info_tmpe.net_interface), NET_APN_2);
    info_tmpe.req = CURL_REQ_GET;
    info_tmpe.callback = set_upgrade_tbox_curldld_cb;
    info_tmpe.timeout = 60 * 30;//60s
    info_tmpe.retry_times = 2;
    if (i_curl_request(&info_tmpe) >= 0) {
        res = 0;
    }
#else
    res = ftp_request(FTP_REQ_PULL, stringval, "/mnt/sdcard/update_dir/upgradefile.zip", update_tbox_ftp_cb);
    if (res != 0) {
        INFOR("Failed to update tbox ftp request, res = %d", res);
        res = -1;
    }
#endif
    return res;
}




static int get_config_upgrade_tbox_url(unsigned char *val, unsigned int *len)
{
    char  url[256] = {0};

    if(param_get_by_id_string(PARA_CFG_GL20_UPGRADE_URL,url,sizeof(url) - 1))
    {
         ERROR("Fail to get upgrade_url from configfile");
         return -1;
    }
    
    *len = strlen(url);
    memcpy(val, (unsigned char *)url, *len);
    return 0;
}


static int config_log_upload_path(int32_t intval, char *stringval, int boolval)
{
    char upload_path[256];
    int  log_type = 0;
    /* check if url lenth is zero */
    if (!stringval || (!strlen(stringval)))
    {
        ERROR("gl20:log upload url len is 0");
        return -1;
    }

    if (strlen(stringval) >= sizeof(upload_path))
    {
        ERROR("ERROR:log upload url len is over 256");
        return -2;
    }

    memset(upload_path, 0, sizeof(upload_path));

    INFOR("stringval:%s\r\n",stringval);

    char *pstr = strtok(stringval , ",");
    if(pstr)
    {
        INFOR("pstr:%s",pstr);
        strncpy(upload_path,stringval,sizeof(upload_path)- 1);
        pstr = strtok(NULL, ",");
        if(pstr)
        {
            INFOR("pstr:%s",pstr);
            if(sscanf((char const *)pstr, "%d",&log_type) != 1)
            {
                return -1;
            }
        }
    }
    else 
    {
        strncpy(upload_path,stringval,sizeof(upload_path)- 1);
    }

    if (log_type > 2)
    {
        ERROR("log_type error");
        return -2;
    }

    INFOR("log upload url: %s\r\n", upload_path);
    INFOR("log_type: %d\r\n", log_type);

    gl20_log_url_setting(upload_path);

    if(param_set_by_id_string(PARA_CFG_GL20_TBOXLOG_UPLOAD_PATH,upload_path,0))
    {
         ERROR("Fail to set upgrade_url from configfile");
    }

    gl20_compress_log_file_handler((char)log_type);

    return 0;

}



static int get_config_log_upload_path(unsigned char *val, unsigned int *len)
{
    char  log_upload_path[256];
    memset(log_upload_path, 0x0, sizeof(log_upload_path));
    if(param_get_by_id_string(PARA_CFG_GL20_TBOXLOG_UPLOAD_PATH,log_upload_path,sizeof(log_upload_path) - 1))
    {
         ERROR("Fail to get tboxlog_upload_path");
         return -1;
    }
 
    *len = strlen(log_upload_path);
    memcpy(val,log_upload_path,*len);
    return 0;
}


static int config_recharge_volval(int32_t intval, char *stringval, int boolval)
{
    DEBUG("intval = %d",intval);
    if(param_set_by_id_u64(PARA_CFG_GL20_RECHARGE_VOLVAL,intval,1))
    {
         ERROR("Fail to set recharge_volval");
         return -1;
    }
    return 0;
}



static int get_recharge_volval(unsigned char *val, unsigned int *len)
{
    uint32_t recharge_volval = 0;

    if(param_get_by_id_u32(PARA_CFG_GL20_RECHARGE_VOLVAL,&recharge_volval))
    {
         ERROR("Fail to get recharge_volval");
         return -1;
    }
 
    *len = sizeof(recharge_volval);
    memcpy(val,(void*)&recharge_volval,*len);
    return 0;
}


static int config_rpt_interval(int32_t intval, char *stringval, int boolval)
{
    DEBUG("intval = %d",intval);

    if(intval > 600 || intval < 1)
    {
        ERROR("intval is error ");
        return -1;
    }
    if(param_set_by_id_u64(PARA_CFG_GL20_RPT_INTERVAL,intval,0))
    {
         ERROR("Fail to set rpt_interval");
         return -1;
    }
    gl20_set_datintv(intval);
    return 0;
}


static int get_rpt_interval(unsigned char *val, unsigned int *len)
{
    uint32_t rpt_intv = 0;

    if(param_get_by_id_u32(PARA_CFG_GL20_RPT_INTERVAL,&rpt_intv))
    {
         ERROR("Fail to get recharge_volval");
         return -1;
    }
 
    INFOR( "rpt_intv: = %d",rpt_intv);

    *len = sizeof(rpt_intv);
    memcpy(val,(void*)&rpt_intv,*len);
    return 0;
}


static int get_proximity_unlock(unsigned char *val, unsigned int *len)
{
    uint32_t proximityUnlock = 0;
    proximityUnlock = gl20_get_digitalkey_proxUnlock();
    *len = sizeof(proximityUnlock);
    memcpy(val,(void*)&proximityUnlock,*len);
    return 0;
}

static int get_left_lock(unsigned char *val, unsigned int *len)
{
    uint32_t leftLock = 0;
    leftLock = gl20_get_digitalkey_leftlock();
    *len = sizeof(leftLock);
    memcpy(val,(void*)&leftLock,*len);
    return 0;
}


static int gl20_set_pki_req(int32_t intval, char *stringval, int boolval)
{
     uint8_t req_flag = 1;
     if(inst_gl20_set_req_cert(req_flag))
     {
          ERROR("Fail to set pki cert flag");
          return -1;
     }
     return 0;
}


static int gl20_get_pki_cannst(unsigned char *val, unsigned int *len)
{
     /* 0：已罐装、 1：未灌装、2：无效 */

     uint32_t cannst = CERT_CANNFAIL; 
     if(param_get_by_id_u32(PARA_CFG_PKI_CERT_CANNST,&cannst))
     {
          ERROR("Fail to get cert cannst");
          return -1;
     }
     DEBUG("cannst = %d",cannst);

     if(cannst != CERT_CANNFAIL)
     {
        cannst =  (cannst == CERT_CANNOK) ? 0 : 1;
     }
     *len = sizeof(cannst);
     memcpy(val,(void*)&cannst,*len);
     return 0;
}

static int set_batt_undercharge(int val, char *stringval, int len)
{
    uint8_t cannst = 0;
    if((int)val > 7)
    {
        ERROR("Fail to val");
        return -1;
    }
    cannst = (uint8_t)val;
    gl20_xpc_send_msg(MPU_CMD_RENT_BATT, &cannst, sizeof(cannst));
  
     return 0;
}

static int config_intecharg_volval(int32_t intval, char *stringval, int boolval)
{
    DEBUG("intecharg_vol = %d",intval);
    if(param_set_by_id_u64(PARA_CFG_GL20_INTECHARG_VOLVAL,intval,1))
    {
         ERROR("Fail to set intecharg_volval");
         return -1;
    }
    return 0;
}

static int get_intecharg_volval(unsigned char *val, unsigned int *len)
{
    uint32_t intecharg_volval = 0;

    if(param_get_by_id_u32(PARA_CFG_GL20_INTECHARG_VOLVAL,&intecharg_volval))
    {
         ERROR("Fail to get intecharg_volval");
         return -1;
    }
 
    *len = sizeof(intecharg_volval);
    memcpy(val,(void*)&intecharg_volval,*len);
    return 0;
}

int gl20_configpar_rec_handle(VehicleParam *msg_VehicleParam)
{
    uint8_t i, j;
    VehicleParam_ConfigurationItem *item ;
    uint8_t n_items = msg_VehicleParam->commandParam.configuration.items_count;

    memset(&Config_Res, 0, sizeof(glpb_config_result_t));
    Config_Res.res = VehicleParam_Result_SUCCESS;

    INFOR( "n_items: = %d",n_items);
    if(!n_items)
    {
       ERROR("items_count is no parameters");
       return -1;
    }

    for (i = 0; i < n_items; i++)
    {
         item = &msg_VehicleParam->commandParam.configuration.items[i];
         
         for (j = 0; j < sizeof(config_Items)/sizeof(gl20_config_item_t); j++)
         {
             if (strcmp(config_Items[j].key, item->parameter.key) == 0 && config_Items[j].config_fn != NULL)
             {
                 INFOR( "received  config item key: %s", item->parameter.key);  
                 if (!config_Items[j].config_fn(item->parameter.intVal, item->parameter.stringVal, item->parameter.boolVal))
                 {
                     strcpy(Config_Res.item[i].key, item->parameter.key);
                     Config_Res.item[i].configres = CONFIG_ITME_OK;
                     Config_Res.cnt++;
                 }
                 else
                 {
                     strcpy(Config_Res.item[i].key, item->parameter.key);
                     Config_Res.item[i].configres = CONFIG_ITME_FAIL;
                     Config_Res.res = VehicleParam_Result_FAILURE;
                     Config_Res.cnt++;
                 }

                 break;
             }
         }
         
         if (j >= sizeof(config_Items)/sizeof(gl20_config_item_t))
         {
             ERROR( "received unknown config item key: %s", item->parameter.key);
             strcpy(Config_Res.item[i].key, item->parameter.key);
             Config_Res.item[i].configres = CONFIG_ITME_FAIL;
             Config_Res.res = VehicleParam_Result_FAILURE;
             Config_Res.cnt++;
         }
         
    }
    return 0;
}


int gl20_pb_release_VehicleParam_Response(VehicleParam_Response *des)
{
    
    if(des->parameters)
	{
	     for (unsigned int i = 0 ; i < Config_Res.cnt; i++)
         {
//            if(des->parameters[i].key)free(des->parameters[i].key);
            
         }
         
         free(des->parameters);
	}
    return 0;
}

static int gl20_configpar_response_set(VehicleParam_Response *des)
{
    int i;
    VehicleParam_Response *pobj = des;

    if (pobj)
    {
        if (Config_Res.res == VehicleParam_Result_SUCCESS)
        {
            pobj->result = VehicleParam_Result_SUCCESS;
            INFOR("geelypb config success");
        }
        else
        {
            pobj->result = VehicleParam_Result_FAILURE;

            ERROR("gl20 config FAILURE");
            pobj->parameters = (VehicleParam_Parameter*) calloc(Config_Res.cnt, sizeof(VehicleParam_Parameter));
            
            if (pobj->parameters == NULL)
		    {
		        ERROR("malloc parameters failed");
		        return -1;
		    }
            memset(pobj->parameters,0,Config_Res.cnt*sizeof(VehicleParam_Parameter));
            INFOR("gl20 n_parameters : %d", Config_Res.cnt);
            
            for (i = 0, pobj->parameters_count = 0; i < Config_Res.cnt; i++, pobj->parameters_count++)
			{
			    
                if(&pobj->parameters[i] == NULL)
                {
                    ERROR("malloc parameters failed");
                    return -1;
                }

                pobj->parameters[i].key = Config_Res.item[i].key;
                pobj->parameters[i].has_intVal = 1;
                pobj->parameters[i].intVal = Config_Res.item[i].configres;
	
                INFOR("gl20 response n_parameters on");
			}
        }
        INFOR("gl20 response done");
    }   
    return 0;
}


static int gl20_configpar_CommandParam_set(VehicleParam_CommandParam *des)
{  
    VehicleParam_CommandParam *pobj = des;
    
    if (pobj)
    {
        if (gl20_VehicleParam_CommandParam_set(pobj,
            VehicleParam_ServiceId_CONFIGURATION_DATA_UPDATE,
            VehicleParam_CommandType_EXECUTION_ACTION,
            0))
        {
            ERROR("gl20 configpar_CommandParam set error");
            return -1;
        }

        if (gl20_configpar_response_set(&pobj->response))
        {
            ERROR("gl20 configparCommandParam response set error");
            return -1;
        }
        
        pobj->has_response = 1;
        
    }   
    return 0;
}

int gl20_configpar_transmit_data_set(VehicleParam *p_msg_VehicleParam,uint8_t *buf_veh,uint16_t buf_len)
{
    int ret = 0;
	if (p_msg_VehicleParam)
    {
        memset(p_msg_VehicleParam,0,sizeof(VehicleParam));
        /* commandParam */
        if (gl20_configpar_CommandParam_set(&p_msg_VehicleParam->commandParam))
        {
            ERROR("geelypb transmitData CommandParam set error");
            ret =  -1;
            goto exit;
        }

        /* basicParam */
        p_msg_VehicleParam->basicParam.vehicleType = VehicleParam_VehicleType_COMMERCIAL_CAR;
        p_msg_VehicleParam->basicParam.IsEV = 1;
        p_msg_VehicleParam->has_basicParam = 1;

         /* TransmitData 结构打包 */
        ret = gl20_pb_encode_vehicleparam(buf_veh,buf_len,p_msg_VehicleParam);
	}

exit:
gl20_pb_release_VehicleParam_Response(&p_msg_VehicleParam->commandParam.response);  
	return ret;
}

int gl20_configpar_set_pack(MainParam *p_msg_MainParam, gl20_t *gl20)
{
    uint16_t len;

    gl20_pb_set_mainparam_basic(VehicleParamT,gl20->msg.sequenceId, p_msg_MainParam);

    gl20_pb_set_mainparam_oem(p_msg_MainParam);

    if (gl20_configpar_transmit_data_set(&gl20->msg.msg_VehicleParam, gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh)))
    {        
        ERROR("gl20 main transmit_data set error");
        return -1;
    }

        /*Main打包*/
    len = sizeof(gl20->msg.buf_main);

    if(gl20_pb_encode(gl20->msg.buf_veh, gl20->msg.buf_main, &len,p_msg_MainParam)){
        ERROR("main encode error");
        return -1;
    }

    return len;
    
}
int gl20_configpar_do_report(MainParam *msg_MainParam, gl20_t *gl20)
{
    char pubtopic[200];
    int res;
    MainParam *p_msg_MainParam = &gl20->msg.msg_MainParam;
    unsigned time, msec;

    memset(gl20->msg.sequenceId, 0, sizeof(gl20->msg.sequenceId));
    strcpy(gl20->msg.sequenceId, msg_MainParam->sequenceId);
    gl20->msg.timestamp = msg_MainParam->timestamp;

    strcpy(pubtopic, "mqtt/server/topic/configuration_data_update");
    res = gl20_configpar_set_pack(p_msg_MainParam, gl20);
    if (res  < 0)
    {
        ERROR("gl20 cofigpar set pack error");
        return 1;
    }

    rtc_gettime(&time, &msec);
    DEBUG("glpb configpar report time : %04u-%02u-%02u  %02u:%02u:%02u", \
                                              RTC_YEAR(time)+2000, \
                                              RTC_MON(time), \
                                              RTC_DAY(time), \
                                              RTC_HOUR(time), \
                                              RTC_MIN(time), \
                                              RTC_SEC(time));

	DDUMP( "CONFIGURATION>>>>>>>>>>>>>up>>>>>>>>>>>>>>>",gl20->msg.buf_main,res);
    DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
    gl20->state.seq = gl20_get_packid();
    /*mqtt发布*/
    res = gl20_Mqtt_Publish( pubtopic,gl20->msg.buf_main, res, 1,gl20->state.seq);
    if (res == 0)
    {
        //gl20->state.wait = VehicleParam_ServiceId_CONFIGURATION_DATA_UPDATE;
        //gl20->state.waittime = time_ms64();
        DEBUG( "configpar report socket send sucess");
    }
    else
    {
        ERROR( "socket send error, reset protocol");
        return -1;
    }

    return 0;
}



int gl20_pb_get_config_pack(VehicleParam_Configuration *des)
{
    int i;
    VehicleParam_Configuration *pobj = des;
    const gl20_config_item_t *config = gl20_get_configitem();
    int32_t intval;
    char stringval[256];
    uint8_t boolval;
    unsigned int len;

    if (pobj)
    {
        pobj->items_count = gl20_get_itemnum();
        pobj->items = (VehicleParam_ConfigurationItem*)malloc(sizeof(VehicleParam_ConfigurationItem) * pobj->items_count);
        if (pobj->items  == NULL)
	    {
	        ERROR("malloc VehicleParam_Configuration items is failed!");
	        return -1;
	    }
        memset(pobj->items,0, sizeof(VehicleParam_ConfigurationItem) * pobj->items_count);

        for (i = 0; i < pobj->items_count; i++)
		{
            if(config[i].config_get == NULL)
            {
                continue;
            }

            pobj->items[i].name = (char*)config[i].key;
            pobj->items[i].has_parameter = 1;
            pobj->items[i].parameter.key = (char*)config[i].key;
    
            if (config[i].type == CONFIG_DATA_UINT)
            {
                config[i].config_get((unsigned char *)&intval, &len);
                pobj->items[i].parameter.has_intVal = 1;
                pobj->items[i].parameter.intVal = intval;
            }
            else if (config[i].type == CONFIG_DATA_UCHAR)
            {
                config[i].config_get((unsigned char *)&boolval, &len);
                pobj->items[i].parameter.has_boolVal = 1;
                pobj->items[i].parameter.boolVal = boolval;
            }
            else if (config[i].type == CONFIG_DATA_STRING)
            {
                memset(stringval, 0, sizeof(stringval));
                if((config[i].config_get) != NULL)
                {
                    config[i].config_get((unsigned char *)stringval, &len);
                    
                    if(gl20_string_op_set(&pobj->items[i].parameter.stringVal,stringval,len))
                    {
                        ERROR("search item stringval malloc fail!");
                        return -1;
                    }
                }
            }
		}
    }
    
    return 0;
}


int gl20_pb_release_configuration(VehicleParam_Configuration *des)
{
    unsigned int items_count = gl20_get_itemnum();
    
    if(des->items)
    {
        for(unsigned int i = 0;i < items_count;i++)
        {
//           if(des->items[i].name)free(des->items[i].name);
//           if(des->items[i].parameter.key)free(des->items[i].parameter.key);
             if(des->items[i].parameter.stringVal)free(des->items[i].parameter.stringVal);
        }
        free(des->items);
    }

    return 0;
}


/**
* 查表,从数组中找字符
* 返回：成功：返回数组下标 ，失败：-1
*/
static int gl20_lookup_char_tab(const char *tab, const char find, int len)
{
    int i = 0;
    int ret = -1;

    for (i = 0; i < len; i++)
    {
        if (tab[i] == find)
        {
            ret = i;
            break;
        }
    }

    if (i == len)
    {
        ret = -1;
    }

    return ret;
}

/**
* 从“终端条码”获取“厂商自定义编号”
* 返回：获取成功：0 获取失败：-1
*/
int gl20_get_oemsn_from_barcode(void)
{
    int inx = 0;
    uint16_t tmp_sn = 0;
    gl20_prot_t* prot = gl20_get_prot_ptr();

    if (strlen(prot->barcode) == 0)
    {
        ERROR("get selfdefcade from barcode error:barcode(oemsn) is empty!");
        return -1;
    }

    memset(prot->oemsn, 0, sizeof(prot->oemsn));
    strcpy(prot->oemsn, "ITST");

    /* 年 ，条码第25字节*/
    inx = gl20_lookup_char_tab(gl20_bartoselfsn_year_tab, prot->barcode[24],
                               sizeof(gl20_bartoselfsn_year_tab) / sizeof(gl20_bartoselfsn_year_tab[0]));

    if (-1 == inx)
    {
        memset(prot->oemsn, 0, sizeof(prot->oemsn));
        ERROR("get selfdefcade from barcode error:fail to get year code!");
        return -1;
    }
    else
    {
        sprintf(prot->oemsn + 4, "%02d", inx + 1);
    }

    /* 月 ，条码第26字节*/
    inx = gl20_lookup_char_tab(gl20_bartoselfsn_mou_tab, prot->barcode[25],
                               sizeof(gl20_bartoselfsn_mou_tab) / sizeof(gl20_bartoselfsn_mou_tab[0]));

    if (-1 == inx)
    {
        memset(prot->oemsn, 0, sizeof(prot->oemsn));
        ERROR("get selfdefcade from barcode error:fail to get month code!");
        return -1;
    }
    else
    {
        sprintf(prot->oemsn + 6, "%02d", inx + 1);
    }

    /* 日 ，条码第27字节*/
    inx = gl20_lookup_char_tab(gl20_bartoselfsn_day_tab, prot->barcode[26],
                               sizeof(gl20_bartoselfsn_day_tab) / sizeof(gl20_bartoselfsn_day_tab[0]));

    if (-1 == inx)
    {
        memset(prot->oemsn, 0, sizeof(prot->oemsn));
        ERROR("get selfdefcade from barcode error:fail to get day code!");
        return -1;
    }
    else
    {
        sprintf(prot->oemsn + 8, "%02d", inx + 1);
    }

    /* 终端流水号 ，2字节，条码第28、29、30字节*/
    tmp_sn = ((prot->barcode[27] - 48) * 100) + ((prot->barcode[28] - 48) * 10) + ((prot->barcode[29] - 48) * 1);

    if (tmp_sn > 9999)
    {
        memset(prot->oemsn, 0, sizeof(prot->oemsn));
        ERROR("get selfdefcade from barcode error:sn code error!");
        return -1;
    }
    sprintf(prot->oemsn + 10, "%04d", tmp_sn);
    prot->oemsn[14] = 0;

   // if (param_set("gl:tsp20/oemsn=%s", prot->oemsn))
    {
  //      ERROR("Fail to save oemsn to configfile\n");
    }
  //  param_sync("gl");
    return 0;
}


static int gl20_configpar_ack_set_pack(MainParam *p_msg_MainParam, gl20_t *gl20)
{
    int ret = 0;
    uint16_t len;
    gl20_pb_set_mainparam_basic(VehicleParamT,gl20->msg.sequenceId, p_msg_MainParam);
    gl20_pb_set_mainparam_oem(p_msg_MainParam);

    VehicleParam *vehiclepobj = &gl20->msg.msg_VehicleParam;

    if (vehiclepobj)
    {
        memset(vehiclepobj, 0, sizeof(VehicleParam));
        /* commandParam */
        if (gl20_VehicleParam_CommandParam_set(&vehiclepobj->commandParam,
            VehicleParam_ServiceId_CONFIGURATION_DATA_UPDATE,
            VehicleParam_CommandType_EXECUTION_ACTION,
            VehicleParam_Result_ACK))
        {
            ERROR("gl20 configpar_ack CommandParam set error");
            return -1;
        }
         /* basicParam */
        vehiclepobj->basicParam.vehicleType = VehicleParam_VehicleType_COMMERCIAL_CAR;
        vehiclepobj->basicParam.IsEV = 1;
        vehiclepobj->has_basicParam = 1;
        ret = gl20_pb_encode_vehicleparam(gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh),vehiclepobj);
        if(ret)
        {
            ERROR("gl20 pb_configpar_ack_data_set error");
            return ret;
        }
    }
    
    /*Main打包*/
    len = sizeof(gl20->msg.buf_main);
    
    if(gl20_pb_encode( gl20->msg.buf_veh, gl20->msg.buf_main, &len,p_msg_MainParam)){
        ERROR("main encode error");
        return -1;
    }

    return len;
}

int gl20_configpar_ack(MainParam *msg_MainParam, gl20_t *gl20)
{
     char pubtopic[200]={0};
     int res = 0;
     unsigned time, msec;
     MainParam *p_msg_MainParam = &gl20->msg.msg_MainParam;

     memset(gl20->msg.sequenceId, 0, sizeof(gl20->msg.sequenceId));
     strcpy(gl20->msg.sequenceId, msg_MainParam->sequenceId);
     gl20->msg.timestamp = msg_MainParam->timestamp;

     strcpy(pubtopic, "mqtt/server/topic/configuration_data_update");
     res = gl20_configpar_ack_set_pack(p_msg_MainParam, gl20);
     if(res < 0)
     {
         ERROR("gl20 configpar_set_pack error");
         return 1;
     }
     
     rtc_gettime(&time, &msec);
     DEBUG("gl20 configpar_ack time : %04u-%02u-%02u  %02u:%02u:%02u", \
                                               RTC_YEAR(time) + 2000, \
                                               RTC_MON(time), \
                                               RTC_DAY(time), \
                                               RTC_HOUR(time), \
                                               RTC_MIN(time), \
                                               RTC_SEC(time));

 //    if (datAckStat == DAT_ACK)
     {
      
         DDUMP( "GL20 configpar ack>>>>>>>>>>>>>up>>>>>>>>>>>>>>>",gl20->msg.buf_main,res);
         DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
         gl20->state.seq = gl20_get_packid();
         /*mqtt发布*/
         res = gl20_Mqtt_Publish( pubtopic,gl20->msg.buf_main, res, 1,gl20->state.seq);
         if (res == 0)
         {
             //gl20->state.wait = VehicleParam_ServiceId_VEHICLE_SEARCH;
             //gl20->state.waittime = time_ms64();
             DEBUG( "configpar ack socket send sucess");
         }
         else
         {
             ERROR( "socket send error, reset protocol");
             //return -1;
         }
     }
    
     return res;
}

/* set addr shell CMD */
static int
shcmd_setbarcode(unsigned argc, const char **argv)
{
    gl20_prot_t* prot = gl20_get_prot_ptr();

    sh_print("set bar code CMD\n");
    if (argc != 1)
    {
        sh_leave(-1, "Invalid argument '%s'\n", argv[1]);
    }

    if (strlen(argv[0]) > sizeof(prot->barcode))
    {
        sh_leave(-2, " length can't over %u charactores\n",sizeof(prot->barcode));
    }

    if (param_set_by_id_string(PARA_CFG_BARCODE, (char*)argv[0], 1))
    {
       sh_leave(-5, "Fail to save barcode to configfile\n");
    }
    strcpy(prot->barcode, argv[0]);
    gl20_get_oemsn_from_barcode();
    sh_leave(0);
}
DECLARE_SHCMD(setbarcode,
        "set gl20 bar code.",
        "Usage: gl20setbarcode <barcode>\n"
        "<barcode> bar code,Maximum 31 bytes characters\n");

/* set addr shell CMD */

static int
shcmd_gl20gettsp(unsigned argc, const char **argv)
{
    sh_print("get gl20gettsp\n");

    char    url[256] = {0};
    uint64_t port;

    if(param_get_by_id_string(PARA_CFG_GL20_URL, url, sizeof(url) - 1))
    {
        sh_print("Fail to get  url from configfile "); 
        sh_leave(0);
    }

    if(param_get_by_id_u64(PARA_CFG_GL20_PORT, &port))
    {
        sh_print("Fail to get  port from configfile "); 
        sh_leave(0);
    }     

    sh_print("url :%s, port:%lld\n",url,port);
    sh_leave(0);

}

DECLARE_SHCMD(gl20gettsp,
        "get gl20 tsp",
        "Usage: gl20 tsp\n"
        "<barcode> gl20 tsp\n");

static void cmd_icurl_put_cb(int evt, char *par)
{
    int par_local;

    switch (evt)
    {
        case CURL_EX_FAIL:
            DEBUG("upload fail!");
            break;

        case CURL_EX_OK:
            DEBUG("upload OK!");
            break;

        case CURL_EX_PCT:
            par_local = *((int *)par);
            DEBUG("upload percentage:%d%%", par_local);
            break;

        default:
            break;
    }

    return;
}

static void cmd_icurl_get_cb(int evt, char *par)
{
    int par_local;

    switch (evt)
    {
        case CURL_EX_FAIL:
            ERROR("download fail!");
            break;

        case CURL_EX_OK:
            INFOR("download OK!");
            break;

        case CURL_EX_PCT:
            par_local = *((int *)par);
            INFOR("download percentage:%d%%", par_local);
            break;

        default:
            break;
    }

    return;
}


/**
* curl上传数据
*/

static int
shcmd_icurl_put(unsigned argc, const char **argv)
{
    if (argc != 3) sh_leave(-1, "usage: curl_put <url> <local file abspath> <interface>\n");
    sh_print("%-10s: %s\n", "url", argv[0]);
    sh_print("%-10s: %s\n", "abspath", argv[1]);
    sh_print("%-10s: %lu\n", "interface", strtoul(argv[2], NULL, 10));
    
    icurl_req_t info_tmpe;
    memset(&info_tmpe, 0, sizeof(info_tmpe));
    info_tmpe.url = argv[0];
    info_tmpe.localpath = argv[1];
    icurl_get_interface(info_tmpe.net_interface, sizeof(info_tmpe.net_interface), strtoul(argv[2], NULL, 10));
    info_tmpe.req = CURL_REQ_PUT;
    info_tmpe.callback = cmd_icurl_put_cb;
    info_tmpe.timeout = 60 * 30;
    info_tmpe.retry_times = 1;

    if (i_curl_request(&info_tmpe) < 0) sh_leave(-1, "curl put failure\n");
    sh_leave(0);
}
DECLARE_SHCMD(icurl_put,
    "curl_put\n",
    "Usage:curl_put <url> <local adsfpath> <interface/Na>\n"
    "<curl_put>\n");

/**
* curl下载数据
*/

static int
shcmd_icurl_get(unsigned argc, const char **argv)
{
    if (argc != 3) sh_leave(-1, "usage: curl_get <url> <local file abspath> <interface>\n");
    sh_print("%-10s: %s\n", "url", argv[0]);
    sh_print("%-10s: %s\n", "abspath", argv[1]);
    sh_print("%-10s: %lu\n", "interface", strtoul(argv[2], NULL, 10));

    icurl_req_t info_tmpe;
    memset(&info_tmpe, 0, sizeof(info_tmpe));
    info_tmpe.url = argv[0];
    info_tmpe.localpath = argv[1];
    icurl_get_interface(info_tmpe.net_interface, sizeof(info_tmpe.net_interface), strtoul(argv[2], NULL, 10));
    info_tmpe.req = CURL_REQ_GET;
    info_tmpe.callback = cmd_icurl_get_cb;
    info_tmpe.timeout = 60 * 30;
    info_tmpe.retry_times = 1;

    if (i_curl_request(&info_tmpe) < 0) sh_leave(-1, "curl put failure\n");
    sh_leave(0);
}

DECLARE_SHCMD(icurl_get,
    "curl_get",
    "Usage:curl_get <url> <local adsfpath> <interface/Na>\n"
    "<curl_get>\n");


