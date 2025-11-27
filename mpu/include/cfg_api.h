
/****************************************************************
file:         cfg_api.h
description:  the header file of configuration manager api definition
date:         2016/9/25
author        liuzhongwen
****************************************************************/

#ifndef __CFG_API_H__
#define __CFG_API_H__
#include <stdint.h>
#include "mid_def.h"
#include "init_038.h"
#include <stdbool.h>

#ifdef FUNC_CAR_38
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
    
#else
//see param.h  (such as:PARA_CFG_ID_VIN)
#define    CFG_PARA_ITEM_ID                             uint32_t
#define    CFG_ITEM_SN_NUM                              PARA_CFG_ID_SN_NUM
//#define  CFG_ITEM_DEV_NUM                          
//#define  CFG_ITEM_SLEEP_MODE                        
//#define  CFG_ITEM_LOCAL_APN                          
//#define  CFG_ITEM_LOC_APN_AUTH                         
//#define  CFG_ITEM_WAN_APN                          
//#define  CFG_ITEM_WAN_APN_AUTH
#define    CFG_ITEM_DBC_PATH                            PARA_CFG_DBC_PATH
//#define  CFG_ITEM_WIFI_SET                          
//#define  CFG_ITEM_DCOM_SET                          
//#define  CFG_ITEM_NET_TYPE                          
//#define  CFG_ITEM_WIFI_MAXASSOC                        
//#define  CFG_ITEM_WIFI_SSID                          
//#define  CFG_ITEM_WIFI_KEY                          
#define    CFG_ITEM_ICALL                               PARA_CFG_ID_ICALL
#define    CFG_ITEM_BCALL                               PARA_CFG_ID_BCALL
#define    CFG_ITEM_WHITE_LIST                          PARA_CFG_ID_WHITE_LIST
//#define  CFG_ITEM_SLEEP_TIME                          
//#define  CFG_ITEM_DSLEEP_TIME                          
//#define  CFG_ITEM_VTD                         
//#define  CFG_ITEM_ACC_THS                          
//#define  CFG_ITEM_ICALL_F                          
//#define  CFG_ITEM_BCALL_F                          
//#define  CFG_ITEM_ECALL_F                          
//#define  CFG_ITEM_CAN_DEFAULT_BAUD_0                          
//#define  CFG_ITEM_CAN_DEFAULT_BAUD_1                          
//#define  CFG_ITEM_CAN_DEFAULT_BAUD_2                        
//#define  CFG_ITEM_CAN_DEFAULT_BAUD_3                         
//#define  CFG_ITEM_CAN_DEFAULT_BAUD_4                 
//#define  CFG_ITEM_LOG_ENABLE                        
//#define  CFG_ITEM_RTC_WAKEUP_TIME                        
//#define  CFG_ITEM_BAT_TYPE                       
             /* GB32960 Configuration */
#define    CFG_ITEM_GB32960_VIN                         PARA_CFG_ID_VIN
#define    CFG_ITEM_GB32960_URL                         PARA_CFG_ID_GB32960_URL                          
#define    CFG_ITEM_GB32960_PORT                        PARA_CFG_ID_GB32960_PORT                          
#define    CFG_ITEM_GB32960_INTERVAL                    PARA_CFG_ID_GB32960_INTERVAL                         
#define    CFG_ITEM_GB32960_REGINTV                     PARA_CFG_ID_GB32960_REGINTV                       
#define    CFG_ITEM_GB32960_TIMEOUT                     PARA_CFG_ID_GB32960_TIMEOUT                          
#define    CFG_ITEM_GB32960_REGSEQ                      PARA_CFG_ID_GB32960_REGSEQ                               
            /* Data save Configuration */
// #define    CFG_ITEM_DSU_AUTHKEY                          
// #define    CFG_ITEM_DSU_CANLOG_TIME                          
// #define    CFG_ITEM_DSU_CANLOG_MODE                          
// #define    CFG_ITEM_DSU_SDHZ                          
// #define    CFG_ITEM_DSU_HOURFILE                          
// #define    CFG_ITEM_DSU_LOOPFILE                          
            /* FOTON Configuration */
#define    CFG_ITEM_FOTON_VIN                           PARA_CFG_ID_VIN
#define    CFG_ITEM_FOTON_URL                           PARA_CFG_ID_FOTON_URL
#define    CFG_ITEM_FOTON_PORT                          PARA_CFG_ID_FOTON_PORT
#define    CFG_ITEM_FOTON_INTERVAL                      PARA_CFG_ID_FOTON_INTERVAL
#define    CFG_ITEM_FOTON_REGINTV                       PARA_CFG_ID_FOTON_REGINTV
#define    CFG_ITEM_FOTON_TIMEOUT                       PARA_CFG_ID_FOTON_TIMEOUT
            /* EOL Configuration */
#define    CFG_ITEM_FT_UDS_REPAIR_SHOP_CODE             PARA_CFG_ID_REPAIR_SHOP_CODE
#define    CFG_ITEM_FT_UDS_AVN_SERIAL_NUMBER            PARA_CFG_ID_AVN_SERIAL_NUMBER
#define    CFG_ITEM_FT_UDS_VEHICLE_TYPE                 PARA_CFG_ID_FT_UDS_VEHICLE_TYPE
//#define    CFG_ITEM_CAN2_AUTO_BAUD 
#define    CFG_ITEM_FT_UDS_POWER                       
#define    CFG_ITEM_FUELCELL                            PARA_CFG_ID_fuel_cell
#define    CFG_ITEM_PART_NUM                            PARA_CFG_PART_NUMBER
#define    CFG_ITEM_FT_UDS_HW                           PARA_CFG_DID_ECU_HW_VER
#define    CFG_ITEM_INTEST_HW                           PARA_CFG_ID_INTEST_HW
#define    CFG_ITEM_FT_HBINTV                           PARA_CFG_ID_FT_HBINTV
#define    CFG_ITEM_FT_REGISTER                         PARA_CFG_ID_FOTON_REGSTAT
#define    CFG_ITEM_FT_TID                              PARA_CFG_ID_FT_TID
#define    CFG_ITEM_FT_SIM                              PARA_CFG_ID_FT_SIM
#define    CFG_ITEM_FT_DTN                              PARA_CFG_ID_FT_DTN
#define    CFG_ITEM_FT_DEV_TYPE                         PARA_CFG_ID_FT_DEV_TYPE
#define    CFG_ITEM_FT_DEV_SN                           PARA_CFG_ID_FT_DEV_SN
#define    CFG_ITEM_FT_TYPE                             PARA_CFG_ID_FT_TYPE
#define    CFG_ITEM_FT_PORT                             PARA_CFG_ID_FT_PORT
//#define    CFG_ITEM_FT_TUKEY_FLAG                     
#define    CFG_ITEM_FTTSP_VIN                           PARA_CFG_ID_VIN
#define    CFG_ITEM_FTTSP_URL                           PARA_CFG_ID_FOTON_URL
#define    CFG_ITEM_FTTSP_PORT                          PARA_CFG_ID_FOTON_PORT
#define    CFG_ITEM_FTTSP_INTERVAL                      PARA_CFG_ID_FOTON_INTERVAL
//#define    CFG_ITEM_FTTSP_TUKEY                      
#define    CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER           PARA_CFG_ID_FTBIGDATA_AVER_AMB_TEMPER
#define    CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME      PARA_CFG_ID_FTBIGDATA_AVER_AMB_TEMPER_TIME
#define    CFG_ITEM_FTBIGDATA_AVER_AMB_INTV             PARA_CFG_ID_FTBIGDATA_AVER_AMB_INTV
#define    CFG_ITEM_FTBIGDATA_TRIPINTV                  PARA_CFG_ID_FTBIGDATA_TRIPINTV
#define    CFG_ITEM_FTBIGDATA_TRIPTOURNO                PARA_CFG_ID_FTBIGDATA_TRIPTOURNO
#define    CFG_ITEM_FTBIGDATA_TRIP_ENDTIME              PARA_CFG_ID_FTBIGDATA_TRIP_ENDTIME
#define    CFG_ITEM_FTBIGDATA_TRIP_AVER_AMB_INTV        PARA_CFG_ID_FTBIGDATA_TRIP_AVER_AMB_INTV
#define    CFG_ITEM_FTZK_HW_VERSION                     PARA_CFG_ID_FTZK_HW_VERSION
#define    CFG_ITEM_FTZK_SW_VERSION                     PARA_CFG_ID_FTZK_SW_VERSION
#define    CFG_ITEM_FTBIGDATA_CHARGE_ENDTIME            PARA_CFG_ID_FTBIGDATA_CHARGE_ENDTIME
#define    CFG_ITEM_EVENT_REPOTR_ENABLE                 PARA_CFG_ID_EVENT_REPOTR_ENABLE
#define    CFG_ITEM_FTBIGDATA_NO_REPOTR_DATA_TIME       PARA_CFG_ID_FTBIGDATA_NO_REPOTR_DATA_TIME
#define    CFG_ITEM_EVENT_LOCKKEY                       PARA_CFG_ID_EVENT_LOCKKEY
#define    CFG_ITEM_EVENT_LCKTIME                       PARA_CFG_ID_EVENT_LCKTIME
#define    CFG_ITEM_EVENT_LOCKTYPE                      PARA_CFG_ID_EVENT_LOCKTYPE
#define    CFG_ITEM_EVENT_VCUNUM                        PARA_CFG_ID_EVENT_VCUNUM
#define    CFG_ITEM_EVENT_LOCKID                        PARA_CFG_ID_EVENT_LOCKID
#define    CFG_ITEM_EYUNLOCKGLAG                        PARA_CFG_ID_EYUNLOCKGLAG
#define    CFG_ITEM_RUNNINGTIME                         PARA_CFG_ID_RUNNINGTIME
#define    CFG_ITEM_LOCKCARSTATU                        PARA_CFG_ID_LOCKCARSTATU
#define    CFG_ITEM_KEY                                 PARA_CFG_ID_KEY
#define    CFG_ITEM_LOCKID                              PARA_CFG_ID_LOCKID
#define    CFG_ITEM_TRANS_CANMSG_FUNCCONTROL            PARA_CFG_ID_TRANS_CANMSG_FUNCCONTROL
#define    CFG_ITEM_BIGDATA_FUNCCONTROL                 PARA_CFG_ID_BIGDATA_FUNCCONTROL
#define    CFG_ITEM_FAULTCODE_COLL_FUNCCONTROL          PARA_CFG_ID_FAULTCODE_COLL_FUNCCONTROL
#define    CFG_ITEM_FTEOL_HW_VERSION                    PARA_CFG_DID_ECU_HW_VER
#define    CFG_ITEM_FTEOL_SW_VERSION                    PARA_CFG_DID_ECU_SW_VER
#define    CFG_ITEM_LOCK_BIND_TIMESTAMP                 PARA_CFG_ID_LOCK_BIND_TIMESTAMP
#define    CFG_ITEM_LOCK_LOCK_TIMESTAMP                 PARA_CFG_ID_LOCK_LOCK_TIMESTAMP
            /* NEVLINK0(GB32960) Configuration */
#define    CFG_ITEM_GB32960_0_VIN                          PARA_CFG_ID_VIN
#define    CFG_ITEM_GB32960_0_URL                          PARA_CFG_ID_GB32960_0_URL
#define    CFG_ITEM_GB32960_0_PORT                         PARA_CFG_ID_GB32960_0_PORT
#define    CFG_ITEM_GB32960_0_INTERVAL                     PARA_CFG_ID_GB32960_0_INTERVAL
#define    CFG_ITEM_GB32960_0_REGINTV                      PARA_CFG_ID_GB32960_0_REGINTV
#define    CFG_ITEM_GB32960_0_TIMEOUT                      PARA_CFG_ID_GB32960_0_TIMEOUT
#define    CFG_ITEM_GB32960_0_REGSEQ                       PARA_CFG_ID_GB32960_0_REGSEQ
            /* NEVLINK1(GB32960) Configuration */
#define    CFG_ITEM_GB32960_1_VIN                          PARA_CFG_ID_VIN
#define    CFG_ITEM_GB32960_1_URL                          PARA_CFG_ID_GB32960_1_URL
#define    CFG_ITEM_GB32960_1_PORT                         PARA_CFG_ID_GB32960_1_PORT
#define    CFG_ITEM_GB32960_1_INTERVAL                     PARA_CFG_ID_GB32960_1_INTERVAL
#define    CFG_ITEM_GB32960_1_REGINTV                      PARA_CFG_ID_GB32960_1_REGINTV
#define    CFG_ITEM_GB32960_1_TIMEOUT                      PARA_CFG_ID_GB32960_1_TIMEOUT
#define    CFG_ITEM_GB32960_1_REGSEQ                       PARA_CFG_ID_GB32960_1_REGSEQ
#define    CFG_ITEM_GB32960_ENABLE                         PARA_CFG_ID_GB32960_ENABLE
#define    CFG_ITEM_GB32960_0_ENABLE                       PARA_CFG_ID_GB32960_0_ENABLE
#define    CFG_ITEM_GB32960_1_ENABLE                       PARA_CFG_ID_GB32960_1_ENABLE
#define    CFG_ITEM_FT_HTTP_POST_VERTBL_SERVER             PARA_CFG_ID_FT_HTTP_POST_VERTBL_SERVER
#define    CFG_ITEM_FT_HTTP_POST_DATA_SERVER               PARA_CFG_ID_FT_HTTP_POST_DATA_SERVER
#define    CFG_ITEM_FT_HTTP_POST_TBLVERSION                PARA_CFG_ID_FT_HTTP_POST_TBLVERSION
#define    CFG_ITEM_FT_HTTP_POST_UPDATETIME                PARA_CFG_ID_FT_HTTP_POST_UPDATETIME
#define    CFG_ITEM_FT_HTTP_POST_HASTBL                    PARA_CFG_ID_FT_HTTP_POST_HASTBL
#define    CFG_ITEM_RAWCAN_HTTP_PACKSEQ_NO                 PARA_CFG_ID_RAWCAN_HTTP_PACKSEQ_NO
#define    CFG_ITEM_RAWCAN_HTTP_SENDSEQ_NO                 PARA_CFG_ID_RAWCAN_HTTP_SENDSEQ_NO
#define    CFG_ITEM_RAWCAN_HTTP_EMMCSEQ_MIN_NO             PARA_CFG_ID_RAWCAN_HTTP_EMMCSEQ_MIN_NO
#define    CFG_ITEM_RAWCAN_HTTP_EMMCSEQ_MAX_NO             PARA_CFG_ID_RAWCAN_HTTP_EMMCSEQ_MAX_NO
#define    CFG_ITEM_ZD_DISSUM                              PARA_CFG_ID_ZD_DISSUM
#define    CFG_ITEM_ZD_DISCAP                              PARA_CFG_ID_ZD_DISCAP
#define    CFG_ITEM_ZD_TRIPTIME                            PARA_CFG_ID_ZD_TRIPTIME
#define    CFG_ITEM_ZD_IDLETIME                            PARA_CFG_ID_ZD_IDLETIME
#define    CFG_ITEM_ZD_LASTDAY                             PARA_CFG_ID_ZD_LASTDAY
#define    CFG_ITEM_ZD_LASTCHG_ENDTIME                     PARA_CFG_ID_ZD_LASTCHG_ENDTIME
#define    CFG_ITEM_ZD_LASTCHG_ENDSOC                      PARA_CFG_ID_ZD_LASTCHG_ENDSOC
#define    CFG_ITEM_ZD_LASTCHG_MILEAGE                     PARA_CFG_ID_ZD_LASTCHG_MILEAGE
#define    CFG_ITEM_ZD_LASTCHG_LAT                         PARA_CFG_ID_ZD_LASTCHG_LAT
#define    CFG_ITEM_ZD_LASTCHG_LON                         PARA_CFG_ID_ZD_LASTCHG_LON
#define    CFG_ITEM_ZD_HTTP_MAIN_SERVER                    PARA_CFG_ID_ZD_HTTP_MAIN_SERVER
#define    CFG_ITEM_ZD_HTTP_EVT_SERVER                     PARA_CFG_ID_ZD_HTTP_EVT_SERVER
#define    CFG_ITEM_ZD_REPORT_MODE                         PARA_CFG_ID_ZD_REPORT_MODE
#define    CFG_ITEM_ZD_REPORT_SETTIME                      PARA_CFG_ID_ZD_REPORT_SETTIME
#define    CFG_ITEM_ZD_REPORT_LASTTIME                     PARA_CFG_ID_ZD_REPORT_LASTTIME
#define    CFG_ITEM_ZD_STARTMIL                            PARA_CFG_ID_ZD_STARTMIL
#define    CFG_ITEM_ZD_ENDMIL                              PARA_CFG_ID_ZD_ENDMIL
#define    CFG_ITEM_ZD_CRITICAL_CNT                        PARA_CFG_ID_ZD_CRITICAL_CNT
#define    CFG_ITEM_FDA_HTTP_SERVER                        PARA_CFG_ID_FDA_HTTP_SERVER
#define    CFG_ODO_DATA_SAVE                               PARA_CFG_ID_ODO_DATA_SAVE
#define    CFG_ITEM_ECALL                                  PARA_CFG_ID_ECALL
#define    CFG_ITEM_FDA_FUNCCONTROL                        PARA_CFG_ID_FDA_FUNCCONTROL
#define    CFG_PKI_ENABLE                                  PARA_CFG_ID_PKI_ENABLE       //pki/ca 使能
#define    CFG_ITEM_PKI_FOTON_PORT                         PARA_CFG_ID_PKI_FOTON_PORT   //连接平台端口号 带有PKI功能后不再使用品牌端口作为连接TSP平台端口
#define    CFG_ITEM_CERT_NET_ADDRESS                       PARA_CFG_ID_CERT_NET_ADDRESS  //证书管理平台地址
#define    CFG_ITEM_CERT_NET_PORT                          PARA_CFG_ID_CERT_NET_PORT    //证书管理平台端口号
#define    CFG_ITEM_CERT_USED                              PARA_CFG_ID_CERT_USED         //证书是否下载过标识
#define    CFG_ITEM_MCU_LC_PARA_BACK                       PARA_CFG_ID_MCU_LC_PARA_BACK
#define    CFG_ITEM_BCM_CONTACT_ID_KEY                     PARA_CFG_ID_BCM_CONTACT_ID_KEY        //long range control vehicle ID and KEY
#define    CFG_ITEM_TSP_CONTACT_ID                         PARA_CFG_ID_TSP_CONTACT_ID            //long range control platform vehicle ID
#define    CFG_ITEM_ID_KEY_PLATFROM_RESPONSE               PARA_CFG_ID_ID_KEY_PLATFROM_RESPONSE  //TSP whether RESPONSE vechicle ID KEY
#define    CFG_ITEM_XML_FILE_VERSION                       PARA_CFG_ID_XML_FILE_VERSION			//XML file version from ftp path
#define    CFG_ITEM_SPE_EVENT_SWITCH                       PARA_CFG_ID_SPE_EVENT_SWITCH          //special default event switch
#define    CFG_ITEM_SPE_CFG_SWITCH                         PARA_CFG_ID_SPE_CFG_SWITCH            //special config event switch
#define    CFG_ITEM_SPE_FILE_SEQ                           PARA_CFG_ID_SPE_FILE_SEQ
#define    CFG_ITEM_SPE_FILE_NUMBER                        PARA_CFG_ID_SPE_FILE_NUMBER
#define    CFG_ITEM_CCS_FUNC_SWITCH                        PARA_CFG_ID_CCS_FUNC_SWITCH
#define    CFG_ITEM_FT_CANACQ_HTTP_SERVER                  PARA_CFG_ID_FT_CANACQ_HTTP_SERVER
#define    CFG_ITEM_FT_CANACQ_FUNC_SWITCH                  PARA_CFG_ID_FT_CANACQ_FUNC_SWITCH
#define    CFG_ITEM_BATTERY_HEART                          PARA_CFG_ID_BATTERY_HEART
#define    CFG_ITEM_V2G_SWITCH                             PARA_CFG_ID_V2G_SWITCH
#define    CFG_ITEM_SMS_WAKEUP                             PARA_CFG_ID_NET_SMS_WAKEUP
#define    CFG_ITEM_SPE_CFG_DYN_SERVER                     PARA_CFG_ID_SPE_CFG_DYN_SERVER
#define    CFG_ITEM_DYN_UPDATE_VERSION                     PARA_CFG_ID_DYN_UPDATE_VERSION
#define    CFG_ITEM_DYN_UPDATE_TIME                        PARA_CFG_ID_DYN_UPDATE_TIME
#define    CFG_ITEM_REMOTE_COLD                            PARA_CFG_ID_REMOTE_COLD
#define    CFG_ITEM_REMOTE_DEF                             PARA_CFG_ID_REMOTE_DEF
#define    CFG_ITEM_AEBS_TSP_FLOWID                        PARA_CFG_ID_AEBS_TSP_FLOWID
#define    CFG_ITEM_HARD_TYPE                              PARA_CFG_ID_HARD_TYPE
//#define    CFG_ITEM_GPS_HARDWARE_STATUS                    
//#define    CFG_ITEM_ID_MAX                               

#endif //endif of FUNC_CAR_38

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
