#ifndef   __PARAM_H__
#define   __PARAM_H__
#include "commonapi/ModuleParamerClientImpl.h"


#define PARA_APP_VERSION        {"cycle:version/tb_tsp="C_STRING,  .val_s={"APP_TSP 00.00.00"}} 
#define SOFT_VERSION            "APP_TSP 02.01.20" "\\" __DATE__ "\\" __TIME__
typedef enum
{
	PARA_CFG_ID_VIN = 0,        //#define PARA_VIN  {"sys:dev/tbox_vin
    PARA_CFG_DBC_PATH,
    PARA_CFG_BARCODE,
    PARA_CFG_SN,
    PARA_CFG_PART_NUMBER,
    PARA_CFG_ID_FT_TID,
    PARA_CFG_ID_FT_SIM,
    PARA_CFG_ID_FT_DTN,
    PARA_CFG_ID_FT_DEV_TYPE,
    PARA_CFG_ID_FT_DEV_SN,
    PARA_CFG_ID_SUPPLIER_CODE,
    PARA_CFG_ID_PLATFORM_CAHR,
    PARA_CFG_ID_ECALL,
    PARA_CFG_ID_BCALL,
    PARA_CFG_ID_ICALL,
    PARA_CFG_ID_WHITE_LIST,
    PARA_CFG_ID_FOTON_URL,
    PARA_CFG_ID_GB32960_URL,       
    PARA_CFG_ID_GB32960_0_URL,     
    PARA_CFG_ID_GB32960_1_URL,     
    PARA_CFG_ID_REPAIR_SHOP_CODE,
    PARA_CFG_ID_AVN_SERIAL_NUMBER,
    PARA_CFG_ID_INTEST_HW,
    PARA_CFG_ID_FTBIGDATA_TRIPTOURNO,        
    PARA_CFG_ID_FTZK_HW_VERSION,              
    PARA_CFG_ID_FTZK_SW_VERSION,              
    PARA_CFG_ID_EVENT_VCUNUM,                 
    PARA_CFG_ID_EVENT_LOCKID,                 
    PARA_CFG_ID_LOCK_BIND_TIMESTAMP,          
    PARA_CFG_ID_LOCK_LOCK_TIMESTAMP,   
    PARA_CFG_ID_FT_HTTP_POST_VERTBL_SERVER,   
    PARA_CFG_ID_FT_HTTP_POST_DATA_SERVER,     
    PARA_CFG_ID_FT_HTTP_POST_TBLVERSION,      
    PARA_CFG_ID_FT_HTTP_POST_UPDATETIME,      
    PARA_CFG_ID_ZD_HTTP_MAIN_SERVER,          
    PARA_CFG_ID_ZD_HTTP_EVT_SERVER,           
    PARA_CFG_ID_FDA_HTTP_SERVER,              
    PARA_CFG_ID_CERT_NET_ADDRESS,             
    PARA_CFG_ID_MCU_LC_PARA_BACK,             
    PARA_CFG_ID_BCM_CONTACT_ID_KEY,           
    PARA_CFG_ID_TSP_CONTACT_ID,               
    PARA_CFG_ID_XML_FILE_VERSION,             
    PARA_CFG_ID_SPE_EVENT_SWITCH,                    
    PARA_CFG_ID_FT_CANACQ_HTTP_SERVER,        
    PARA_CFG_ID_SPE_CFG_DYN_SERVER,           
    PARA_CFG_ID_DYN_UPDATE_VERSION,       	
    PARA_CFG_ID_DYN_UPDATE_TIME,          	
    PARA_CFG_ID_REMOTE_COLD,
    PARA_CFG_GL20_CONFIG_BYTE,
    PARA_CFG_VERSION_MCU_APP,
    PARA_CFG_APN1,
    PARA_CFG_APN2,
    PARA_CFG_APN3,
    PARA_CFG_APN4,
    PARA_CFG_GL20_WRT_SK,
    PARA_CFG_NET_APN1_IFACE,
    PARA_CFG_NET_APN2_IFACE,
    PARA_CFG_NET_CONFIG,
    PARA_CFG_SIM_ICCID,
    PARA_CFG_DID_ECU_SW_VER,
    PARA_CFG_DID_ECU_HW_VER,
    PARA_CFG_SIM_MSISDN,
    PARA_CFG_NET_APN3_IFACE,
    PARA_CFG_NET_APN4_IFACE,
    PARA_CFG_ID_EVENT_LOCKKEY,
    PARA_CFG_SYSTEM_NAME, 
    PARA_CFG_TBOX_DTC,
    PARA_CFG_ID_GPS_HW_VERINFO,
    PARA_CFG_ID_GPS_HW_SERIAL,
    PARA_CFG_ID_FT_TYPE,        //------------------------------- C_LONGLONG_UINT
    PARA_CFG_ID_FT_PORT,
    PARA_CFG_ID_FOTON_REGSTAT,
    PARA_CYC_ID_SYNCTIME_STATE,
    PARA_CFG_ID_FT_UDS_VEHICLE_TYPE,
    PARA_CFG_ID_SN_NUM,
    PARA_CFG_ID_FOTON_PORT,
    PARA_CFG_ID_FOTON_INTERVAL,
    PARA_CFG_ID_FOTON_REGINTV,
    PARA_CFG_ID_FOTON_TIMEOUT,
    PARA_CFG_ID_GB32960_PORT,      
    PARA_CFG_ID_GB32960_INTERVAL,  
    PARA_CFG_ID_GB32960_REGINTV,   
    PARA_CFG_ID_GB32960_TIMEOUT,   
    PARA_CFG_ID_GB32960_REGSEQ, 
    PARA_CFG_ID_GB32960_0_PORT,    
    PARA_CFG_ID_GB32960_0_INTERVAL,
    PARA_CFG_ID_GB32960_0_REGINTV, 
    PARA_CFG_ID_GB32960_0_TIMEOUT, 
    PARA_CFG_ID_GB32960_0_REGSEQ, 
    PARA_CFG_ID_GB32960_1_PORT,    
    PARA_CFG_ID_GB32960_1_INTERVAL,
    PARA_CFG_ID_GB32960_1_REGINTV, 
    PARA_CFG_ID_GB32960_1_TIMEOUT, 
    PARA_CFG_ID_GB32960_1_REGSEQ,  
    PARA_CFG_ID_GB32960_ENABLE,    
    PARA_CFG_ID_GB32960_0_ENABLE,  
    PARA_CFG_ID_GB32960_1_ENABLE,
    PARA_CFG_ID_fuel_cell,							
    PARA_CFG_ID_FT_HBINTV,							
    PARA_CFG_ID_FTBIGDATA_AVER_AMB_TEMPER,			
    PARA_CFG_ID_FTBIGDATA_AVER_AMB_TEMPER_TIME,		
    PARA_CFG_ID_FTBIGDATA_AVER_AMB_INTV,            
    PARA_CFG_ID_FTBIGDATA_TRIPINTV,  				  
    PARA_CFG_ID_FTBIGDATA_TRIP_ENDTIME,  			    
    PARA_CFG_ID_FTBIGDATA_TRIP_AVER_AMB_INTV,	
	PARA_CFG_ID_FTBIGDATA_CHARGE_ENDTIME, 
	PARA_CFG_ID_EVENT_REPOTR_ENABLE,          
    PARA_CFG_ID_FTBIGDATA_NO_REPOTR_DATA_TIME,
    PARA_CFG_ID_EVENT_LCKTIME, 						               
    PARA_CFG_ID_EVENT_LOCKTYPE,         			 
    PARA_CFG_ID_EYUNLOCKGLAG,                 		
    PARA_CFG_ID_RUNNINGTIME,                        
    PARA_CFG_ID_LOCKCARSTATU,                       
    PARA_CFG_ID_KEY,                                
    PARA_CFG_ID_LOCKID,                             
    PARA_CFG_ID_TRANS_CANMSG_FUNCCONTROL,           
    PARA_CFG_ID_BIGDATA_FUNCCONTROL,                
    PARA_CFG_ID_FAULTCODE_COLL_FUNCCONTROL,         
    PARA_CFG_ID_FT_HTTP_POST_HASTBL,   				       
    PARA_CFG_ID_RAWCAN_HTTP_PACKSEQ_NO,             
    PARA_CFG_ID_RAWCAN_HTTP_SENDSEQ_NO,             
    PARA_CFG_ID_RAWCAN_HTTP_EMMCSEQ_MIN_NO,         
    PARA_CFG_ID_RAWCAN_HTTP_EMMCSEQ_MAX_NO,         
    PARA_CFG_ID_ZD_DISSUM,                          
    PARA_CFG_ID_ZD_DISCAP,                          
    PARA_CFG_ID_ZD_TRIPTIME,                        
    PARA_CFG_ID_ZD_IDLETIME,                        
    PARA_CFG_ID_ZD_LASTDAY,                         
    PARA_CFG_ID_ZD_LASTCHG_ENDTIME,                 
    PARA_CFG_ID_ZD_LASTCHG_ENDSOC,                  
    PARA_CFG_ID_ZD_LASTCHG_MILEAGE,                 
    PARA_CFG_ID_ZD_LASTCHG_LAT,                     
    PARA_CFG_ID_ZD_LASTCHG_LON,                     
    PARA_CFG_ID_ZD_REPORT_MODE,   					            
    PARA_CFG_ID_ZD_REPORT_SETTIME,                  
    PARA_CFG_ID_ZD_REPORT_LASTTIME,                 
    PARA_CFG_ID_ZD_STARTMIL,                        
    PARA_CFG_ID_ZD_ENDMIL,                          
    PARA_CFG_ID_ZD_CRITICAL_CNT,                    
    PARA_CFG_ID_ODO_DATA_SAVE, 						                    
    PARA_CFG_ID_FDA_FUNCCONTROL,                    
    PARA_CFG_ID_PKI_ENABLE,                         
    PARA_CFG_ID_PKI_FOTON_PORT,                     
    PARA_CFG_ID_CERT_NET_PORT,						                
    PARA_CFG_ID_CERT_USED,                          
    PARA_CFG_ID_ID_KEY_PLATFROM_RESPONSE, 			
    PARA_CFG_ID_SPE_CFG_SWITCH, 					              
    PARA_CFG_ID_CCS_FUNC_SWITCH,					
    PARA_CFG_ID_FT_CANACQ_FUNC_SWITCH,				        
    PARA_CFG_ID_BATTERY_HEART,				
    PARA_CFG_ID_NET_SMS_WAKEUP,
    PARA_CFG_GL20_NETTYPE,                 //------------- TBD																				
    PARA_CFG_PKI_CERT_REQ,						                                                        
    PARA_CFG_GPS_MODLE_ST,                      
    PARA_CFG_SIM_ST,                                               
    PARA_CFG_G6_ONLINE_ST,                      
    PARA_CFG_FACTORY_MODEL,                     
    PARAM_ID_NET_SMS_WAKEUP,                    
    PARA_CFG_BCALL_STATE,                       
    PARA_CFG_ECALL_STATE,                       
    PARA_CFG_ICALL_STATE,                       
    PARA_CFG_NET_APN1_ACT,                      
    PARA_CFG_NET_APN2_ACT,                      
    PARA_CFG_TSP_LINK01_STATUS_NET_DIAG,                               
    PARAM_CFG_ON ,                   //----------- MCU INFO ,do not change index								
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
    PARA_CFG_EMMC_ST,           //---------------- MCU INFO end							
    PARA_CFG_GPS_MODULE_STATE,					
    PARA_CFG_USB,								
    PARA_CFG_ADB,                               
    PARA_CFG_AP_CONNSTS,                        
    PARA_CFG_STA_CONNSTS,                       
	PARA_CFG_NET_SINGAL_LEVEL,                                                  
    PARA_CFG_DiagActivePort,
    PARA_CFG_Veh_PowerMode, 
    PARA_CFG_ID_FOTON_ONLINE,
	//FOTA FMS need    
    PARA_CFG_OTA_WAKE_TIMEOUT,   
    PARA_CFG_OTA_START_TIME,                 
    //DTC                
    PARA_CFG_PKI_CER_APPLY_FAULT,                         
    PARA_CFG_PKI_CHECK_SELF_RESULT,                            
    PARA_CFG_PKI_TWO_WAY_AUTH_FAULT,                                    
    PARA_CFG_PKI_CA_FAULT,                                              
    PARA_CFG_PKI_ONE_WAY_AUTH_FAULT,  
    PARA_CFG_ID_LASTCHG_LAT,
    PARA_CFG_ID_LASTCHG_LON,
    PARA_CFG_ID_AEBS_TSP_FLOWID,
    PARAM_CFG_G6_SEID_SFR,
    PARA_CFG_G6_SE_STATU,
    PARA_CFG_SE_PUB_KEY,
    PARA_CFG_G6_SE_ADAPTIVE,
    PARAM_CFG_G6_SE_ID,
    PARAM_CFG_SE_TYPE,
    PARA_CFG_ID_HARD_TYPE,
    PARAM_ITEM_ID_MAX ,
}PARAM_ITEM_ID;
#define PARA_CFG_ID_UINT_TYPE_START       PARA_CFG_ID_FT_TYPE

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
int param_get_by_id_double(PARAM_ITEM_ID id, double *data);
int param_set_by_id_hex(PARAM_ITEM_ID id, char *data,unsigned char bc,unsigned int len);
int param_set_by_id_u8(PARAM_ITEM_ID id, uint8_t data,unsigned char bc);


#endif
