
/****************************************************************
file:         cfg_api.h
description:  the header file of configuration manager api definition
date:         2016/9/25
author        liuzhongwen
****************************************************************/

#ifndef __CFG_API_H__
#define __CFG_API_H__

#include "mid_def.h"
#include "init_038.h"
#include <stdbool.h>

#define CFG_ITEM_INVALID    0xffffffff

typedef enum CFG_PARA_ITEM_ID
{
    /* General Configuration */
    CFG_ITEM_SN_NUM = 0,
    CFG_ITEM_DEV_NUM,
    CFG_ITEM_SLEEP_MODE,
    CFG_ITEM_LOCAL_APN,
    CFG_ITEM_LOC_APN_AUTH,
    CFG_ITEM_WAN_APN,
    CFG_ITEM_WAN_APN_AUTH,
    CFG_ITEM_DBC_PATH,
    CFG_ITEM_WIFI_SET,
    CFG_ITEM_DCOM_SET,
    CFG_ITEM_NET_TYPE,
    CFG_ITEM_WIFI_MAXASSOC,
    CFG_ITEM_WIFI_SSID,
    CFG_ITEM_WIFI_KEY,
    CFG_ITEM_ICALL,
    CFG_ITEM_BCALL,
    CFG_ITEM_WHITE_LIST,
    CFG_ITEM_SLEEP_TIME,
    CFG_ITEM_DSLEEP_TIME,
    CFG_ITEM_VTD,
    CFG_ITEM_ACC_THS,
    CFG_ITEM_ICALL_F,
    CFG_ITEM_BCALL_F,
    CFG_ITEM_ECALL_F,
    CFG_ITEM_CAN_DEFAULT_BAUD_0,
    CFG_ITEM_CAN_DEFAULT_BAUD_1,
    CFG_ITEM_CAN_DEFAULT_BAUD_2,
    CFG_ITEM_CAN_DEFAULT_BAUD_3,
    CFG_ITEM_CAN_DEFAULT_BAUD_4,
    CFG_ITEM_LOG_ENABLE,
    CFG_ITEM_RTC_WAKEUP_TIME,
    CFG_ITEM_BAT_TYPE,

    /* GB32960 Configuration */
    CFG_ITEM_GB32960_VIN,
    CFG_ITEM_GB32960_URL,
    CFG_ITEM_GB32960_PORT,
    CFG_ITEM_GB32960_INTERVAL,
    CFG_ITEM_GB32960_REGINTV,
    CFG_ITEM_GB32960_TIMEOUT,
    CFG_ITEM_GB32960_REGSEQ,

    /* Data save Configuration */
    CFG_ITEM_DSU_AUTHKEY,
    CFG_ITEM_DSU_CANLOG_TIME,
    CFG_ITEM_DSU_CANLOG_MODE,
    CFG_ITEM_DSU_SDHZ,
    CFG_ITEM_DSU_HOURFILE,
    CFG_ITEM_DSU_LOOPFILE,

    /* FOTON Configuration */
    CFG_ITEM_FOTON_VIN,
    CFG_ITEM_FOTON_URL,
    CFG_ITEM_FOTON_PORT,
    CFG_ITEM_FOTON_INTERVAL,
    CFG_ITEM_FOTON_REGINTV,
    CFG_ITEM_FOTON_TIMEOUT,

    /* EOL Configuration */
    CFG_ITEM_FT_UDS_REPAIR_SHOP_CODE,   /* 4S shop code */
    CFG_ITEM_FT_UDS_AVN_SERIAL_NUMBER,  /* Reserved */
    CFG_ITEM_FT_UDS_VEHICLE_TYPE,       /* Vehicle type */

    CFG_ITEM_CAN2_AUTO_BAUD,            /*CAN2 ADP auto baud*/
    CFG_ITEM_FT_UDS_POWER,
    
    CFG_ITEM_FUELCELL,
	CFG_ITEM_PART_NUM,
	
    CFG_ITEM_FT_UDS_HW,
    CFG_ITEM_INTEST_HW,

	CFG_ITEM_FT_HBINTV,
    CFG_ITEM_FT_REGISTER,

    CFG_ITEM_FT_TID,
    CFG_ITEM_FT_SIM,
    CFG_ITEM_FT_DTN,
    CFG_ITEM_FT_DEV_TYPE,
    CFG_ITEM_FT_DEV_SN,
    CFG_ITEM_FT_TYPE,
    CFG_ITEM_FT_PORT,

	CFG_ITEM_FT_TUKEY_FLAG,
	
	CFG_ITEM_FTTSP_VIN,
    CFG_ITEM_FTTSP_URL,
    CFG_ITEM_FTTSP_PORT,
    CFG_ITEM_FTTSP_INTERVAL,
    CFG_ITEM_FTTSP_TUKEY,
    CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER,
    CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME,
    CFG_ITEM_FTBIGDATA_AVER_AMB_INTV,
    CFG_ITEM_FTBIGDATA_TRIPINTV,
    CFG_ITEM_FTBIGDATA_TRIPTOURNO,
    CFG_ITEM_FTBIGDATA_TRIP_ENDTIME,
    CFG_ITEM_FTBIGDATA_TRIP_AVER_AMB_INTV,
    CFG_ITEM_FTZK_HW_VERSION,
    CFG_ITEM_FTZK_SW_VERSION,
	CFG_ITEM_FTBIGDATA_CHARGE_ENDTIME,
    CFG_ITEM_EVENT_REPOTR_ENABLE,
	CFG_ITEM_FTBIGDATA_NO_REPOTR_DATA_TIME,
    CFG_ITEM_EVENT_LOCKKEY,
    CFG_ITEM_EVENT_LCKTIME,
    CFG_ITEM_EVENT_LOCKTYPE,
    CFG_ITEM_EVENT_VCUNUM,
    CFG_ITEM_EVENT_LOCKID,
    
    CFG_ITEM_EYUNLOCKGLAG, //紧急解锁标志
	CFG_ITEM_RUNNINGTIME,  //紧急解锁运行时间
	CFG_ITEM_LOCKCARSTATU, //锁车状态
	CFG_ITEM_KEY,          //紧急解锁密码
	CFG_ITEM_LOCKID,

	CFG_ITEM_TRANS_CANMSG_FUNCCONTROL,//终端转发CAN报文功能控制
	CFG_ITEM_BIGDATA_FUNCCONTROL,//新能源大数据功能控制
	CFG_ITEM_FAULTCODE_COLL_FUNCCONTROL,//新能源故障码采集功能控制

    CFG_ITEM_FTEOL_HW_VERSION,
    CFG_ITEM_FTEOL_SW_VERSION,
    CFG_ITEM_LOCK_BIND_TIMESTAMP,
    CFG_ITEM_LOCK_LOCK_TIMESTAMP,

	/* NEVLINK0(GB32960) Configuration */
    CFG_ITEM_GB32960_0_VIN,
    CFG_ITEM_GB32960_0_URL,
    CFG_ITEM_GB32960_0_PORT,
    CFG_ITEM_GB32960_0_INTERVAL,
    CFG_ITEM_GB32960_0_REGINTV,
    CFG_ITEM_GB32960_0_TIMEOUT,
    CFG_ITEM_GB32960_0_REGSEQ,

    /* NEVLINK1(GB32960) Configuration */
    CFG_ITEM_GB32960_1_VIN,
    CFG_ITEM_GB32960_1_URL,
    CFG_ITEM_GB32960_1_PORT,
    CFG_ITEM_GB32960_1_INTERVAL,
    CFG_ITEM_GB32960_1_REGINTV,
    CFG_ITEM_GB32960_1_TIMEOUT,
    CFG_ITEM_GB32960_1_REGSEQ,

    CFG_ITEM_GB32960_ENABLE,
    CFG_ITEM_GB32960_0_ENABLE,
    CFG_ITEM_GB32960_1_ENABLE,

    CFG_ITEM_FT_HTTP_POST_VERTBL_SERVER,
    CFG_ITEM_FT_HTTP_POST_DATA_SERVER,
    CFG_ITEM_FT_HTTP_POST_TBLVERSION,
    CFG_ITEM_FT_HTTP_POST_UPDATETIME,
    CFG_ITEM_FT_HTTP_POST_HASTBL,
    CFG_ITEM_RAWCAN_HTTP_PACKSEQ_NO,
    CFG_ITEM_RAWCAN_HTTP_SENDSEQ_NO,
    CFG_ITEM_RAWCAN_HTTP_EMMCSEQ_MIN_NO,
    CFG_ITEM_RAWCAN_HTTP_EMMCSEQ_MAX_NO,

    CFG_ITEM_ZD_DISSUM,
    CFG_ITEM_ZD_DISCAP,
    CFG_ITEM_ZD_TRIPTIME,
    CFG_ITEM_ZD_IDLETIME,
    CFG_ITEM_ZD_LASTDAY,
    CFG_ITEM_ZD_LASTCHG_ENDTIME,
    CFG_ITEM_ZD_LASTCHG_ENDSOC,
    CFG_ITEM_ZD_LASTCHG_MILEAGE,
    CFG_ITEM_ZD_LASTCHG_LAT,
    CFG_ITEM_ZD_LASTCHG_LON,
    CFG_ITEM_ZD_HTTP_MAIN_SERVER,
    CFG_ITEM_ZD_HTTP_EVT_SERVER,
    CFG_ITEM_ZD_REPORT_MODE,
    CFG_ITEM_ZD_REPORT_SETTIME,
    CFG_ITEM_ZD_REPORT_LASTTIME,
    CFG_ITEM_ZD_STARTMIL,
    CFG_ITEM_ZD_ENDMIL,
    CFG_ITEM_ZD_CRITICAL_CNT,

    CFG_ITEM_FDA_HTTP_SERVER,
    
    CFG_ODO_DATA_SAVE,
    CFG_ITEM_ECALL,
    CFG_ITEM_FDA_FUNCCONTROL,   //全量采集功能开关
    CFG_PKI_ENABLE,             //pki/ca 使能
    CFG_ITEM_PKI_FOTON_PORT,    //连接平台端口号 带有PKI功能后不再使用品牌端口作为连接TSP平台端口
    CFG_ITEM_CERT_NET_ADDRESS,  //证书管理平台地址
    CFG_ITEM_CERT_NET_PORT,     //证书管理平台端口号
    CFG_ITEM_CERT_USED,         //证书是否下载过标识
    
    CFG_ITEM_MCU_LC_PARA_BACK,
    CFG_ITEM_BCM_CONTACT_ID_KEY,        //long range control vehicle ID and KEY
    CFG_ITEM_TSP_CONTACT_ID,            //long range control platform vehicle ID
    CFG_ITEM_ID_KEY_PLATFROM_RESPONSE,  //TSP whether RESPONSE vechicle ID KEY
    CFG_ITEM_XML_FILE_VERSION,			//XML file version from ftp path
    CFG_ITEM_SPE_EVENT_SWITCH,          //special default event switch
    CFG_ITEM_SPE_CFG_SWITCH,            //special config event switch

    CFG_ITEM_CCS_FUNC_SWITCH,
	CFG_ITEM_FT_CANACQ_HTTP_SERVER,
    CFG_ITEM_FT_CANACQ_FUNC_SWITCH,
    CFG_ITEM_BATTERY_HEART,
    CFG_ITEM_SPE_CFG_DYN_SERVER,
    CFG_ITEM_DYN_UPDATE_VERSION,
    CFG_ITEM_DYN_UPDATE_TIME,
    CFG_ITEM_REMOTE_COLD,
    CFG_ITEM_GPS_HARDWARE_STATUS,
    CFG_ITEM_ID_MAX,
} CFG_PARA_ITEM_ID;
    
typedef enum CFG_DATA_TYPE
{
    CFG_DATA_UINT = 0,
    CFG_DATA_USHORT,
    CFG_DATA_UCHAR,
    CFG_DATA_STRING,
    CFG_DATA_DOUBLE,
    CFG_DATA_UINT64,
    CFG_DATA_UCHAR_ARRAY,
    CFG_DATA_USHORT_ARRAY,
    CFG_DATA_UINT_ARRAY,
    CFG_DATA_UCHAR_ARRAY_HEX,
    CFG_DATA_INVALID = 0xff,
} CFG_DATA_TYPE;

typedef enum CFG_PARA_ERROR_CODE
{
    CFG_INVALID_PARAMETER = (MPU_MID_CFG << 16) | 0x01,
    CFG_TABLE_OVERFLOW,
    CFG_TABLE_UPDATE_PARA_FAILED,
    CFG_CREATE_THREAD_FAILED,
    CFG_CHECK_CFG_TABLE_FAILED,
    CFG_PARA_OVERFLOW,
    CFG_FN_NOT_FOUND,
    CFG_INVALID_STRING,
    CFG_OPEN_FAILED,
    CFG_STAT_FAILED,
    CFG_INVALID_DATA,
} CFG_PARA_ERROR_CODE;

typedef int (*on_changed)(CFG_PARA_ITEM_ID id, unsigned char *old_para,
                          unsigned char *new_para, unsigned int len);
/* initiaze configuration manager module*/
int cfg_init(INIT_PHASE phase);

/* starup configuration manager module*/
int cfg_run(void);

/* register configuration changed function */
int cfg_register(CFG_PARA_ITEM_ID id, on_changed onchanged);

/* get para value */
int cfg_get_para(CFG_PARA_ITEM_ID id, void *data, unsigned int *len);

/* set para value */
int cfg_set_para(CFG_PARA_ITEM_ID id, void *data, unsigned int len);

/* get para restore staus */
bool cfg_get_para_status(void);

/* set para value immediatly */
int cfg_set_para_im(CFG_PARA_ITEM_ID id, unsigned char *data, unsigned int len);

extern int cfg_set_by_id(CFG_PARA_ITEM_ID id, void *data, unsigned int len, unsigned char silent);
#endif
