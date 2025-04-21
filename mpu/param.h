#ifndef   __PARAM_H__
#define   __PARAM_H__
#include "commonapi/ModuleParamerClientImpl.h"


#define PARA_APP_VERSION        {"cycle:version/tb_gl20="C_STRING,  .val_s={"APP_GL20 00.00.00"}} 
#define SOFT_VERSION            "APP_GL20 02.01.14" "\\" __DATE__ "\\" __TIME__

typedef enum
{
    PARA_CFG_GL20_VIN = 0,
    PARA_CFG_DBC_PATH,
    PARA_CFG_BARCODE,
    PARA_CFG_SN,
    PARA_CFG_PART_NUMBER,
    PARA_CFG_GL20_URL,
    PARA_CFG_GL20_PORT,
    PARA_CFG_GL20_SINGLE_URL,
    PARA_CFG_GL20_SINGLE_PORT,
    PARA_CFG_GL20_DOUBLE_URL,
    PARA_CFG_GL20_DOUBLE_PORT,
    PARA_CFG_GL20_ACTIVE_FLAG,
    PARA_CFG_GL20_USR,
    PARA_CFG_GL20_PSWD,
    PARA_CFG_GL20_MQTT_TMOUT,
    PARA_CFG_GL20_RECHARGE_VOLVAL,
    PARA_CFG_GL20_EXCAN_FILE_SIZE,
    PARA_CFG_GL20_ONLINE,
    PARA_CFG_GL20_VEHI_NAME,
    PARA_CFG_GL20_CONFIG_BYTE,
    PARA_CFG_GL20_UPGRADE_URL,
    PARA_CFG_GL20_NETTYPE,
    PARA_CFG_GL20_LINKTYPE,
    PARA_CFG_GB32960_URL,
    PARA_CFG_GB32960_PORT,
    PARA_CFG_VERSION_MCU_APP,
    PARA_CFG_APN1,
    PARA_CFG_APN2,
    PARA_CFG_APN3,
    PARA_CFG_APN4,
	PARA_CFG_GL20_CARLOCK_SEQID,
    PARA_CFG_GL20_CARLOCK_WAIT_RESP,
    PARA_CFG_GL20_CARLOCK_WAIT_TIMES,
    PARA_CFG_GL20_TBOXLOG_UPLOAD_PATH,
    PARA_CFG_GL20_RPT_INTERVAL,
    PARA_CFG_GL20_DIGITALKEY_CONF,
    PARA_CFG_GL20_WRT_SK,
    PARA_CFG_PKI_CERT_REQ,
    PARA_CFG_PKI_CERT_CANNST,
    PARA_CFG_PKI_P10_REQ,
    PARA_CFG_GL20_SET_CERTST,
    PARA_CFG_GL20_SELFDIAG_ST,
    PARA_CFG_GPS_MODLE_ST,
    PARA_CFG_SIM_ST,
    PARA_CFG_GL10_ONLINE_ST,
    PARA_CFG_G6_ONLINE_ST,
    PARA_CFG_FACTORY_MODEL,
    PARAM_ID_NET_SMS_WAKEUP,
    PARA_CFG_BCALL_STATE,
    PARA_CFG_ECALL_STATE,
    PARA_CFG_ICALL_STATE,
    PARA_CFG_NET_APN1_ACT,
    PARA_CFG_NET_APN1_IFACE,
    PARA_CFG_NET_APN2_ACT,
    PARA_CFG_NET_APN2_IFACE,
    PARA_CFG_TSP_LINK01_STATUS_NET_DIAG,
    PARA_CFG_NET_CONFIG,
    PARA_CFG_LIFETIME_ST,
    PARA_CFG_SIM_ICCID,
    /*****************MCU INFO ,do not change index**************************/
    PARAM_CFG_ON ,
    PARAM_CFG_ACC ,
    PARAM_CFG_OVER_VOLT ,
    PARAM_CFG_LOW_VOLT ,
    PARAM_CFG_PM_KL30 ,
    PARAM_CFG_5G_ANT_SLAVE ,
    PARAM_CFG_BATT_STATE ,
    PARAM_CFG_BTE_STATE ,
    PARAM_CFG_MIMO_ANT1,
    PARAM_CFG_MIMO_ANT2,
    PARAM_CFG_CAN1_BUSOFF,
    PARAM_CFG_CAN2_BUSOFF ,
    PARAM_CFG_CAN3_BUSOFF ,
    PARAM_CFG_CAN1_BUSOFF_SLOW,
    PARAM_CFG_CAN2_BUSOFF_SLOW ,
    PARAM_CFG_CAN3_BUSOFF_SLOW ,
    PARAM_CFG_ECALL_BTN_EVENT,
    PARAM_CFG_ECALL_BTN_FAULT,
    PARAM_CFG_SPK_FAULT,
    PARAM_CFG_MIC_FAULT,
    PARAM_CFG_BLE_S1_FAULT,
    PARAM_CFG_BLE_S2_FAULT,
    PARAM_CFG_BLE_S3_FAULT,
    PARAM_CFG_MCU_SE_FAULT,
    PARAM_CFG_SRS_PHY_EVENT, 
    PARAM_CFG_MCU_WAKESRC,
    PARAM_CFG_MCU_NM_STATE,
    PARAM_CFG_KL30_VOLT,
    PARAM_CFG_MCU_BATT_VOL,
    PARAM_CFG_MCU_BATT_TEMP,
    PARAM_CFG_CAN1_ST,
    PARAM_CFG_CAN2_ST,
    PARAM_CFG_CAN3_ST,
    PARAM_CFG_MCU_BLE_M_RSSI,
    PARAM_CFG_MCU_BLE_S1_RSSI,
    PARAM_CFG_MCU_BLE_S2_RSSI, 
    PARA_CFG_GPS_ANT_ST,
    PARA_CFG_THEFTST,
    PARA_CFG_BLECONNECT,
	PARAM_POWER_MODE,
    PARAM_OTA_MODE,
    PARAM_CFG_DHU_ECALL_EVENT,
    PARAM_CFG_DHU_BCALL_EVENT,
    PARAM_CFG_DHU_ICALL_EVENT,
    PARAM_CFG_ACU_CRASH_EVENT,
    PARAM_CFG_PCC_LICENCE_REQ,
    PARAM_CFG_XCALL_Dial_REQ,
	PARA_CFG_LOCATION_SERICES_ST,
/*****************MCU INFO end**************************/
    PARA_CFG_EMMC_ST,
    PARA_CFG_MF_ECU_SW_VER,
    PARA_CFG_MF_ECU_HW_VER,
    PARA_CFG_GPS_MODULE_STATE,
    PARA_CFG_SIM_MSISDN,
    
    PARA_CFG_NET_APN3_IFACE,
    PARA_CFG_NET_APN4_IFACE,

    PARA_CFG_USB,
    PARA_CFG_ADB,
    PARA_CFG_AP_CONNSTS,
    PARA_CFG_STA_CONNSTS,
	PARA_CFG_NET_SINGAL_LEVEL,
    PARA_CFG_GL20_CERT_PLAT,
    PARA_CFG_GL20_INTECHARG_VOLVAL,
	/*******TSP SPEC  val*/
    PARA_CFG_GL20_SOC,
    PARA_CFG_GL20_SOH,
    PARA_CFG_GL20_BATTERY_LEVEL,
    PARA_CFG_GL20_DTE_BATTERY,
    PARA_CFG_GL20_DTE_FUEL,
    PARA_CFG_GL20_FUEL_LEVEL,
    //EOL_CFG_ITEM_FOTON_REGSTAT,
    PARAM_ITEM_ID_MAX ,
}PARAM_ITEM_ID;

typedef struct
{
    const char *name;
    const char *file;
    int (*call)(unsigned int paramid, paramer_struct *arg1, unsigned int arg2);
} paramcb_t;

#define MAKE_PARAMCB(_name)    {\
    .name = "paramcb_" # _name,\
    .file = __FILE__,\
    .call = paramcb_ ## _name,\
}


#define DECLARE_PARAMCB(_name)  \
const paramcb_t paramcb_## _name ## tbl[] ={ MAKE_PARAMCB(_name), };

#define EX_DECLARE_PARAMCB(_name) \
extern const paramcb_t paramcb_ ## _name ## tbl[];

#define PARAMCB_NODE(_name)   paramcb_ ## _name ## tbl

int paramcb_resigster(paramcb_t  *param_cbl, unsigned cbn);
int param_init(void);
int param_register_client(void);
int param_set_by_id_string(PARAM_ITEM_ID id, char *data,unsigned char bc);
int param_set_by_id_double(PARAM_ITEM_ID id, double data,unsigned char bc);
int param_set_by_id_i64(PARAM_ITEM_ID id, int64_t data,unsigned char bc);
int param_set_by_id_u64(PARAM_ITEM_ID id, uint64_t data,unsigned char bc);
int param_get_by_id_string(PARAM_ITEM_ID id, char *data,unsigned int size);
int param_get_by_id_u64(PARAM_ITEM_ID id, uint64_t *data);
int param_get_by_id_u32(PARAM_ITEM_ID id, uint32_t *data);
int param_get_by_id_u16(PARAM_ITEM_ID id, uint16_t *data);
int param_get_by_id_u8(PARAM_ITEM_ID id, uint8_t *data);



#endif
