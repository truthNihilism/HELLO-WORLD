#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <stdio.h>
#include <stdbool.h>
#include <sys/types.h>
#include "ModuleParamerClientImpl.h"
#include "param.h"
#include "log.h"
#include "systime.h"
#include "shell.h"
#include <assert.h>
#include "app_version.h"
// #define PARAMCB_HEAD      LNKTBL_HEAD(paramcb_t)
// #define PARAMCB_TAIL      LNKTBL_TAIL(paramcb_t)

// 038_INCLUDES
#include "cfg_api.h"
#include "udef_cfg_api.h"
#include "com_app_def.h"

static paramcb_t  **paramcbl_;
static unsigned paramcbn_;

#define FOR_EACH_NODE(_t,_type,_list,_listnum)   \
for (int i_ = 0; i_ < _listnum && (_t =(_type  *)_list[i_]); i_++)


#define     LNKTBL_NUM(_type)   _type ## cbn_
#define     LNKTBL_TBL(_type)   _type ## cbl_    

int paramcb_resigster(paramcb_t  *param_cbl, unsigned cbn)
{
    paramcb_t  **newl = &param_cbl;
    assert(param_cbl);

    if (cbn && (newl = realloc(paramcbl_, sizeof(paramcb_t) * (paramcbn_ + cbn)))) {
        for (int i = 0; i < cbn; i++) newl[paramcbn_ + i] = &param_cbl[i];
        paramcbl_ = newl;
        paramcbn_ = paramcbn_ + cbn;
    }
    return !newl;
}

static int
call_back(int paramid, paramer_struct *arg1, long arg2)
{
    int res = 0;
    paramcb_t *callback;
    // INFOR("paramid:%d",paramid);
    // for (res = 0, callback = PARAMCB_HEAD; callback < PARAMCB_TAIL; callback++)
    FOR_EACH_NODE(callback,paramcb_t,paramcbl_,paramcbn_)
        res += callback->call(paramid, arg1, arg2);
    return res;
}


static paramer_struct paramer_info[PARAM_ITEM_ID_MAX] = 
{   /*path*/                                            /*default value*/
    PARA_VIN,
    PARA_DBC_PATH,
    PARA_BARCODE,
    PARA_SN,
    PARA_PART_NUMBER,
    PARA_EOL_CFG_ITEM_FT_TID,
    PARA_EOL_CFG_ITEM_FT_SIM,
    PARA_EOL_CFG_ITEM_FT_DTN,
    PARA_DID_ECU_NUMBER,
    PARA_DID_TERMINAL_SN,
    PARA_DID_SYSTEM_SUPPLIER_IDENTIFIER,
    PARA_DID_PLATFORM_CFG_CHAR,
    PARA_ECALL_NUMBER,
    PARA_BCALL_NUMBER,
    PARA_ICALL_NUMBER,
    PARA_CFG_ITEM_WHITE_LIST,     
    PARA_CFG_ITEM_FOTON_URL,
    PARA_GB32960_URL, 
    PARA_CFG_ITEM_GB32960_0_URL,     
    PARA_CFG_ITEM_GB32960_1_URL,     
    PARA_DID_REPAIR_SHOP_CODE,
    PARA_DID_AVN_SERIAL_NUMBER,
    PARA_CFG_ITEM_INTEST_HW,
    PARA_CFG_ITEM_FTBIGDATA_TRIPTOURNO,        
    PARA_CFG_ITEM_FTZK_HW_VERSION,              
    PARA_CFG_ITEM_FTZK_SW_VERSION,              
    PARA_CFG_ITEM_EVENT_VCUNUM,                 
    PARA_CFG_ITEM_EVENT_LOCKID,                 
    PARA_CFG_ITEM_LOCK_BIND_TIMESTAMP,          
    PARA_CFG_ITEM_LOCK_LOCK_TIMESTAMP, 
    PARA_CFG_ITEM_FT_HTTP_POST_VERTBL_SERVER,   
    PARA_CFG_ITEM_FT_HTTP_POST_DATA_SERVER,     
    PARA_CFG_ITEM_FT_HTTP_POST_TBLVERSION,      
    PARA_CFG_ITEM_FT_HTTP_POST_UPDATETIME,      
    PARA_CFG_ITEM_ZD_HTTP_MAIN_SERVER,          
    PARA_CFG_ITEM_ZD_HTTP_EVT_SERVER,           
    PARA_CFG_ITEM_FDA_HTTP_SERVER,              
    PARA_CFG_ITEM_CERT_NET_ADDRESS,             
    PARA_CFG_ITEM_MCU_LC_PARA_BACK,             
    PARA_CFG_ITEM_BCM_CONTACT_ID_KEY,           
    PARA_CFG_ITEM_TSP_CONTACT_ID,               
    PARA_CFG_ITEM_XML_FILE_VERSION,         
    PARA_CFG_ITEM_SPE_EVENT_SWITCH,      
    PARA_CFG_ITEM_SPE_CFG_SWITCH,
    PARA_CFG_ITEM_SPE_FILE_SEQ,     
    PARA_CFG_ITEM_SPE_FILE_NUMBER,                  
    PARA_CFG_ITEM_FT_CANACQ_HTTP_SERVER,        
    PARA_CFG_ITEM_SPE_CFG_DYN_SERVER,           
    PARA_CFG_ITEM_DYN_UPDATE_VERSION,
    PARA_CFG_ITEM_DYN_UPDATE_TIME,
    PARA_CFG_ITEM_REMOTE_COLD,
    PARA_CFG_ITEM_REMOTE_DEF,
    PARA_CFG_ITEM_REMOTE_AIR,
    PARA_CFG_ITEM_REMOTE_SEAT,
    PARA_CFG_ITEM_REMOTE_STEERING,
    PARA_CFG_ITEM_REMOTE_MIRROR,
    PARA_FUNC_CONFIG,
    PARA_VERSION_MCU_APP,
    PARA_APN1,
    PARA_APN2,
    PARA_APN3,
    PARA_APN4,
    PARA_WRT_SK,
    PARA_NET_APN1_IFACE, 
    PARA_NET_APN2_IFACE, 
    PARA_NET_CONFIG,
    PARA_SIM_ICCID,
    PARA_DID_SW_VER,
    PARA_DID_HW_VER,
    PARA_SIM_MSISDN,
    PARA_NET_APN3_IFACE,
    PARA_NET_APN4_IFACE,
    PARA_CFG_ITEM_EVENT_LOCKKEY,
    PARA_DID_SYSTEM_NAME, 
    PARA_TBOX_DTC,
    PARA_GPS_HW_VERINFO,
    PARA_GPS_HW_SERIAL,
    PARA_FT_RDS_ADAPTIVE_CFG,
    PARA_DID_ENGINE_TYPE,   //------------------------------- C_LONGLONG_UINT start
    PARA_DID_BRAND_PORT,
    PARA_EOL_CFG_ITEM_FOTON_REGSTAT,
    PARA_SYNCTIME_STATUS,
    PARA_DID_VEHICLE_TYPE,
    PARA_EOL_CFG_ITEM_SN_NUM,
    PARA_CFG_ITEM_FOTON_PORT,
    PARA_CFG_ITEM_FOTON_INTERVAL,
    PARA_CFG_ITEM_FOTON_REGINTV,
    PARA_CFG_ITEM_FOTON_TIMEOUT,
    PARA_GB32960_PORT,
    PARA_GB32960_INTV,  
    PARA_CFG_ITEM_GB32960_REGINTV,   
    PARA_GB32960_TMOUT,   
    PARA_GB32960_REGSEQ, 
    PARA_CFG_ITEM_GB32960_0_PORT,    
    PARA_CFG_ITEM_GB32960_0_INTERVAL,
    PARA_CFG_ITEM_GB32960_0_REGINTV, 
    PARA_CFG_ITEM_GB32960_0_TIMEOUT, 
    PARA_CFG_ITEM_GB32960_0_REGSEQ, 
    PARA_CFG_ITEM_GB32960_1_PORT,    
    PARA_CFG_ITEM_GB32960_1_INTERVAL,
    PARA_CFG_ITEM_GB32960_1_REGINTV, 
    PARA_CFG_ITEM_GB32960_1_TIMEOUT, 
    PARA_CFG_ITEM_GB32960_1_REGSEQ,  
    PARA_CFG_ITEM_GB32960_ENABLE,    
    PARA_CFG_ITEM_GB32960_0_ENABLE,  
    PARA_CFG_ITEM_GB32960_1_ENABLE, 
    PARA_CFG_ITEM_fuel_cell,
    PARA_CFG_ITEM_FT_HBINTV,
    PARA_CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER,
    PARA_CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME,
    PARA_CFG_ITEM_FTBIGDATA_AVER_AMB_INTV,
    PARA_CFG_ITEM_FTBIGDATA_TRIPINTV,
    PARA_CFG_ITEM_FTBIGDATA_TRIP_ENDTIME,
    PARA_CFG_ITEM_FTBIGDATA_TRIP_AVER_AMB_INTV,
    PARA_CFG_ITEM_FTBIGDATA_CHARGE_ENDTIME,
    PARA_CFG_ITEM_EVENT_REPOTR_ENABLE,
    PARA_CFG_ITEM_FTBIGDATA_NO_REPOTR_DATA_TIME,
    PARA_CFG_ITEM_EVENT_LCKTIME,
    PARA_CFG_ITEM_EVENT_LOCKTYPE,
    PARA_CFG_ITEM_EYUNLOCKGLAG,
    PARA_CFG_ITEM_RUNNINGTIME,
    PARA_CFG_ITEM_LOCKCARSTATU,
    PARA_CFG_ITEM_KEY,
    PARA_CFG_ITEM_LOCKID,
    PARA_CFG_ITEM_TRANS_CANMSG_FUNCCONTROL,
    PARA_CFG_ITEM_BIGDATA_FUNCCONTROL,
    PARA_CFG_ITEM_FAULTCODE_COLL_FUNCCONTROL,
    PARA_CFG_ITEM_FT_HTTP_POST_HASTBL,
    PARA_CFG_ITEM_RAWCAN_HTTP_PACKSEQ_NO,
    PARA_CFG_ITEM_RAWCAN_HTTP_SENDSEQ_NO,        
    PARA_CFG_ITEM_RAWCAN_HTTP_EMMCSEQ_MIN_NO,    
    PARA_CFG_ITEM_RAWCAN_HTTP_EMMCSEQ_MAX_NO,    
    PARA_CFG_ITEM_ZD_DISSUM,                    
    PARA_CFG_ITEM_ZD_DISCAP,                    
    PARA_CFG_ITEM_ZD_TRIPTIME,                  
    PARA_CFG_ITEM_ZD_IDLETIME,                  
    PARA_CFG_ITEM_ZD_LASTDAY,                   
    PARA_CFG_ITEM_ZD_LASTCHG_ENDTIME,           
    PARA_CFG_ITEM_ZD_LASTCHG_ENDSOC,            
    PARA_CFG_ITEM_ZD_LASTCHG_MILEAGE,           
    PARA_CFG_ITEM_ZD_LASTCHG_LAT,               
    PARA_CFG_ITEM_ZD_LASTCHG_LON,               
    PARA_CFG_ITEM_ZD_REPORT_MODE,                
    PARA_CFG_ITEM_ZD_REPORT_SETTIME,             
    PARA_CFG_ITEM_ZD_REPORT_LASTTIME,           
    PARA_CFG_ITEM_ZD_STARTMIL,                  
    PARA_CFG_ITEM_ZD_ENDMIL,                    
    PARA_CFG_ITEM_ZD_CRITICAL_CNT,              
    PARA_CFG_ITEM_ODO_DATA_SAVE,                    
    PARA_CFG_ITEM_FDA_FUNCCONTROL,              
    PARA_CFG_ITEM_PKI_ENABLE,                      
    PARA_CFG_ITEM_PKI_FOTON_PORT,               
    PARA_CFG_ITEM_CERT_NET_PORT,                
    PARA_CFG_ITEM_CERT_USED,                    
    PARA_CFG_ITEM_ID_KEY_PLATFROM_RESPONSE,		    			           
    PARA_CFG_ITEM_CCS_FUNC_SWITCH,              
    PARA_CFG_ITEM_FT_CANACQ_FUNC_SWITCH,        
    PARA_CFG_ITEM_BATTERY_HEART,
    PARA_CFG_ITEM_V2G_SWITCH,
    PARA_CFG_ITEM_NET_SMS_WAKEUP,
    PARA_NET_TYPE,  //------------- TBD											
    PARA_PKI_CERT_REQ,														
    PARA_GPS_MODULE_STATE,			
    PARA_SIM_STATUS,							
    PARA_G6_ONLINE,					
    PARA_FACTORY_MODEL,				
    PARA_NET_SMS_WAKEUP,			
    PARA_BCALL_STATE,               
    PARA_ECALL_STATE,               
    PARA_ICALL_STATE,               
    PARA_NET_APN1_ACT,				
    PARA_NET_APN2_ACT,				
    PARA_TBOX_TSP_LINK01_STATUS,				
	PARA_TBOX_ON,   //----------- MCU INFO ,do not change index				
    PARA_TBOX_ACC,					
    PARA_TBOX_OVER_VOLT,			
    PARA_TBOX_LOW_VOLT,				
    PARA_TBOX_PM_KL30,				
    PARA_TBOX_5G_ANT_SLAVE,			
    PARA_TBOX_BATT_STATE,			
    PARA_TBOX_BTE_STATE,			
    PARA_TBOX_MIMO_ANT1,			
    PARA_TBOX_MIMO_ANT2,			
    PARA_TBOX_CAN1_BUSOFF,			
    PARA_TBOX_CAN2_BUSOFF,			
    PARA_TBOX_CAN3_BUSOFF,			
    PARA_TBOX_CAN1_BUSOFF_SLOW,		
    PARA_TBOX_CAN2_BUSOFF_SLOW,		
    PARA_TBOX_CAN3_BUSOFF_SLOW,		
    PARA_TBOX_ECALL_BTN_EVENT,		
    PARA_TBOX_ECALL_BTN_FAULT,		
    PARA_TBOX_SPK_FAULT,			
    PARA_TBOX_MIC_FAULT,			
    PARA_TBOX_BLE_S1_FAULT,			
    PARA_TBOX_BLE_S2_FAULT,			
    PARA_TBOX_BLE_S3_FAULT,			
    PARA_TBOX_MCU_SE_FAULT,			
    PARA_SRS_PHY_EVENT,				
    PARA_TBOX_MCU_WAKESRC,			
    PARA_TBOX_MCU_CANNM,			
    PARA_TBOX_KL30_VOLT,			
    PARA_TBOX_MCU_BATT_VOL,			
    PARA_TBOX_MCU_BATT_TEMP,		
    PARA_TBOX_CAN1_ST,				
    PARA_TBOX_CAN2_ST,				
    PARA_TBOX_CAN3_ST,				
    PARA_TBOX_BLE_M_RSSI,			
    PARA_TBOX_BLE_S1_RSSI,			
    PARA_TBOX_BLE_S2_RSSI,  		
    PARA_GPS_ANT_STS,  				
    PARA_TBOX_THEFT_ST,				
    PARA_MCU_BLECONNECT,            
	PARA_POWER_MODE,                
    PARA_OTA_MODE,                  
    PARA_DHU_ECALL_EVENT,           
    PARA_DHU_BCALL_EVENT,           
    PARA_DHU_ICALL_EVENT,           
    PARA_ACU_CRASH_EVENT,           
    PARA_PCC_LICENCE_REQ,           
    PARA_DHU_XCALL_Dial_REQ,         
    PARA_EMMC_STS,  //---------------- MCU INFO end					
    PARA_GPS_MODULE_STATE,			
    PARA_TBOX_USB,					
    PARA_TBOX_ADB,					
    PARA_WIFI_AP_CONNSTS,			
    PARA_WIFI_STA_CONNSTS,			
	PARA_NET_SINGAL_LEVEL,				
	PARA_DiagActivePort,
    PARA_Veh_PowerMode,     
    PARA_FOTON_ONLINE,
	//FOTA FMS need  
    PARA_OTA_WAKE_TIMEOUT,  
    PARA_OTA_START_TIME,   
    PARA_OTA_Scheduled_Wake_TIME,    
    //DTC 
    PARA_DTC_PKI_CER_APPLY_FAULT,                         
    PARA_DTC_PKI_CHECK_SELF_RESULT,                            
    PARA_DTC_PKI_TWO_WAY_AUTH_FAULT,                                    
    PARA_DTC_PKI_CA_FAULT,                                              
    PARA_DTC_PKI_ONE_WAY_AUTH_FAULT,
    PARA_CFG_ITEM_LASTCHG_LAT,
    PARA_CFG_ITEM_LASTCHG_LON,
    PARA_AEBS_TSP_FLOWID,
    PARA_G6_SEID_SFR,
    PARA_G6_SE_STATU,
    PARA_SE_PUB_KEY,
    PARA_G6_SE_ADAPTIVE,
    PARA_G6_SE_ID,
    PARA_SE_SE_TYPE,
    PARA_CFG_ITEM_HARD_TYPE,
    PARA_GB32960_DATSAVE,
    PARA_GB32960_ACTIVE,
    PARA_GB32960_BATCODE,
    PARA_GB32960_VERSION,
    PARA_GB32960_INSPECTION_URL,
    PARA_GB32960_INSPECTION_PORT,
    PARA_GB32960_INSPECTION_PKI_ENABLE,
    PARA_GB32960_INSPECTION_DATAINTV,
    PARA_GB32960_INSPECTION_REGSEQ,
    PARA_GB32960_INSPECTION_CACHSIZE,
    PARA_FT_SOC_VALUE_BACKUP,
};
/*********************************************
function:     param_set_by_id_u64
description:  setting parameter from ehu or app
input:        
              
output:       none
return:       0 indicates success;
              others indicates failed
*********************************************/
int param_set_by_id_u64(PARAM_ITEM_ID id, uint64_t data,unsigned char bc)
{
    if(id >=  sizeof(paramer_info)/sizeof(paramer_struct))
    {
        ERROR("id request out of range!!! id:%d",id);
        return -1;
    }

    paramer_info[id].val_u = data;
    int ret = moduleParamer_ParamerSetOpt_call((uint8_t *)&paramer_info[id], sizeof(paramer_struct),bc);

    if(ret) ERROR("Set paramer(%s,data:%llu) is fail(%d)!",paramer_info[id].path,data,ret);
    return ret;
}
/*********************************************
function:     param_set_by_id_i64
description:  setting parameter from ehu or app
input:        
              
output:       none
return:       0 indicates success;
              others indicates failed
*********************************************/
int param_set_by_id_i64(PARAM_ITEM_ID id, int64_t data,unsigned char bc)
{
    if(id >=  sizeof(paramer_info)/sizeof(paramer_struct))
    {
        ERROR("id request out of range!!! id:%d",id);
        return -1;
    }

    paramer_info[id].val_i = data;
    int ret = moduleParamer_ParamerSetOpt_call((uint8_t *)&paramer_info[id], sizeof(paramer_struct),bc);
    if(ret) ERROR("Set paramer(%s,data:%lld) is fail(%d)!",paramer_info[id].path,data,ret);
    return ret;
}
/*********************************************
function:     param_set_by_id_double
description:  setting parameter from ehu or app
input:        
              
output:       none
return:       0 indicates success;
              others indicates failed
*********************************************/
int param_set_by_id_double(PARAM_ITEM_ID id, double data,unsigned char bc)
{
    if(id >=  sizeof(paramer_info)/sizeof(paramer_struct))
    {
        ERROR("id request out of range!!! id:%d",id);
        return -1;
    }

    paramer_info[id].val_f = data;
    int ret = moduleParamer_ParamerSetOpt_call((uint8_t *)&paramer_info[id], sizeof(paramer_struct),bc);
    if(ret) ERROR("Set paramer(%s,data:%lf) is fail(%d)!",paramer_info[id].path,data,ret);
    return ret;
}
/*********************************************
function:     param_set_by_id_string
description:  setting parameter from ehu or app
input:        
              
output:       none
return:       0 indicates success;
              others indicates failed
*********************************************/
int param_set_by_id_string(PARAM_ITEM_ID id, char *data,unsigned char bc)
{
    if(data == NULL)
    {
        ERROR("param ID(%u) data is null!!!",id);
        return -1;
    }

    if(strlen(data) >=  sizeof(paramer_info[id].val_s))
    {
        ERROR("param ID(%u),  data len(%u) out of range!!! ",id,strlen(data));
        return -1;
    }

    if(id >=  sizeof(paramer_info)/sizeof(paramer_struct))
    {
        ERROR("id request out of range!!! id:%d",id);
        return -1;
    }
    memset((char *)paramer_info[id].val_s,0,sizeof(paramer_info[id].val_s));
    strcpy((char *)paramer_info[id].val_s,data);
    int ret = moduleParamer_ParamerSetOpt_call((uint8_t *)&paramer_info[id], sizeof(paramer_struct),bc);
    if(ret) ERROR("Set paramer(%s,data:%s) is fail(%d)!",paramer_info[id].path,data,ret);
    return ret;
}

int param_set_by_id_hex(PARAM_ITEM_ID id, char *data,unsigned char bc,unsigned int len)
{
    paramer_struct * pParam = NULL;
    if(data == NULL)
    {
        ERROR("param ID(%u) data is null!!!",id);
        return -1;
    }

    if(strlen(data) >=  sizeof(paramer_info[id].val_s))
    {
        ERROR("param ID(%u),  data len(%u) out of range!!! ",id,strlen(data));
        return -1;
    }

    if(id >=  sizeof(paramer_info)/sizeof(paramer_struct))
    {
        ERROR("id request out of range!!! id:%d",id);
        return -1;
    }
    
    pParam = &(paramer_info[id]);
    memset(pParam->val_s,0,sizeof(pParam->val_s));
    char tmpbuf[5]="";
    char buf[256]={0};
    for(int i = 0;i<len;i++)
    {
        sprintf(tmpbuf,"%02hhX",(unsigned char)data[i]);
        strcat(buf,tmpbuf);
    }
    memcpy(pParam->val_s,buf,strlen(buf));

    int ret = moduleParamer_ParamerSetOpt_call((uint8_t *)&paramer_info[id], sizeof(paramer_struct),bc);
    if(ret) ERROR("Set paramer(%s,data:%s) is fail(%d)!",paramer_info[id].path,data,ret);
    return ret;
}

int param_set_by_id_u8(PARAM_ITEM_ID id, uint8_t data,unsigned char bc)
{
    if(id >=  sizeof(paramer_info)/sizeof(paramer_struct))
    {
        ERROR("id request out of range!!! id:%d",id);
        return -1;
    }

    paramer_info[id].val_u = data;
    int ret = moduleParamer_ParamerSetOpt_call((uint8_t *)&paramer_info[id], sizeof(paramer_struct),bc);

    if(ret) ERROR("Set paramer(%s,data:%u) is fail(%d)!",paramer_info[id].path,data,ret);
    return ret;
}

/*********************************************
function:     param_get_by_id_u64
description:  setting parameter from ehu or app
input:        
              
output:       none
return:       0 indicates success;
              others indicates failed
*********************************************/
int param_get_by_id_u64(PARAM_ITEM_ID id, uint64_t *data)
{
    // paramer_struct tmp_para;

    if(data == NULL)
    {
        ERROR("param ID(%u) data is null!!!",id);
        return -1;
    }

    if(id >=  sizeof(paramer_info)/sizeof(paramer_struct))
    {
        ERROR("id request out of range!!! id:%d",id);
        return -1;
    }

    // int ret = moduleParamer_ParamerGet_call((uint8_t *)&paramer_info[id], sizeof(paramer_struct), (uint8_t *)&tmp_para);
    // if(ret) ERROR("Get paramer(%s) is fail(%d)!",paramer_info[id].path,ret);
    // else 
    {
        // memcpy(&paramer_info[id], &tmp_para, sizeof(paramer_struct));
        *data = paramer_info[id].val_u;
    }
    return 0;//ret;
}

int param_get_by_id_u32(PARAM_ITEM_ID id, uint32_t *data)
{
    // paramer_struct tmp_para;

    if(data == NULL)
    {
        ERROR("param ID(%u) data is null!!!",id);
        return -1;
    }

    if(id >=  sizeof(paramer_info)/sizeof(paramer_struct))
    {
        ERROR("id request out of range!!! id:%d",id);
        return -1;
    }

    // int ret = moduleParamer_ParamerGet_call((uint8_t *)&paramer_info[id], sizeof(paramer_struct), (uint8_t *)&tmp_para);
    // if(ret) ERROR("Get paramer(%s) is fail(%d)!",paramer_info[id].path,ret);
    // else 
    {
        // memcpy(&paramer_info[id], &tmp_para, sizeof(paramer_struct));
        *data = (uint32_t)paramer_info[id].val_u;
    }
    return 0;//ret;
}
int param_get_by_id_u16(PARAM_ITEM_ID id, uint16_t *data)
{
    // paramer_struct tmp_para;

    if(data == NULL)
    {
        ERROR("param ID(%u) data is null!!!",id);
        return -1;
    }

    if(id >=  sizeof(paramer_info)/sizeof(paramer_struct))
    {
        ERROR("id request out of range!!! id:%d",id);
        return -1;
    }

    // int ret = moduleParamer_ParamerGet_call((uint8_t *)&paramer_info[id], sizeof(paramer_struct), (uint8_t *)&tmp_para);
    // if(ret) ERROR("Get paramer(%s) is fail(%d)!",paramer_info[id].path,ret);
    // else 
    {
        // memcpy(&paramer_info[id], &tmp_para, sizeof(paramer_struct));
        *data = (uint16_t)paramer_info[id].val_u;
    }
    return 0;// ret;
}
int param_get_by_id_u8(PARAM_ITEM_ID id, uint8_t *data)
{
    // paramer_struct tmp_para;

    if(data == NULL)
    {
        ERROR("param ID(%u) data is null!!!",id);
        return -1;
    }

    if(id >=  sizeof(paramer_info)/sizeof(paramer_struct))
    {
        ERROR("id request out of range!!! id:%d",id);
        return -1;
    }

    // int ret = moduleParamer_ParamerGet_call((uint8_t *)&paramer_info[id], sizeof(paramer_struct), (uint8_t *)&tmp_para);
    // if(ret) ERROR("Get paramer(%s) is fail(%d)!",paramer_info[id].path,ret);
    // else 
    {
        // memcpy(&paramer_info[id], &tmp_para, sizeof(paramer_struct));
        *data = (uint8_t)paramer_info[id].val_u;
    }
    return 0;//ret;
}



/*********************************************
function:     param_get_by_id_string
description:  setting parameter from ehu or app
input:        
              
output:       none
return:       0 indicates success;
              others indicates failed
*********************************************/
int param_get_by_id_string(PARAM_ITEM_ID id, char *data, unsigned int size)
{
    // paramer_struct tmp_para;

    if(data == NULL)
    {
        ERROR("param ID(%u) data is null!!!",id);
        return -1;
    }

    if(id >=  sizeof(paramer_info)/sizeof(paramer_struct))
    {
        ERROR("id request out of range!!! id:%d",id);
        return -1;
    }
    //INFOR("1Get paramer:path(%s),str(%s)",paramer_info[id].path,paramer_info[id].val_s);
    // memset((void*)&tmp_para, 0x0,sizeof(tmp_para));
    // int ret = moduleParamer_ParamerGet_call((uint8_t *)&paramer_info[id], sizeof(paramer_struct), (uint8_t *)&tmp_para);
    // if(ret) ERROR("Get paramer(%s) is fail(%d)!",paramer_info[id].path,ret);
    
    // else if(size <  strlen((char*)tmp_para.val_s))
    // {
    //     INFOR("Get paramer:(%s)",tmp_para.val_s);
    //     ERROR("param ID(%u),  data len(%u) vallen( %u) out of range!!! ",id,size,strlen((char*)tmp_para.val_s));
    //     return -1;
    // }
    // else 
    {
        //INFOR("2Get paramer:path(%s),str(%s)",paramer_info[id].path,paramer_info[id].val_s);
        // memcpy(&paramer_info[id], &tmp_para, sizeof(paramer_struct));
        strcpy(data,(char *)paramer_info[id].val_s);
        //INFOR("3Get paramer:path(%s),str(%s) data(%s)",paramer_info[id].path,paramer_info[id].val_s,data);
    }
    return 0;//ret;
}

/*********************************************
function:     param_get_by_id_double
description:  setting parameter from ehu or app
input:        
              
output:       none
return:       0 indicates success;
              others indicates failed
*********************************************/
int param_get_by_id_double(PARAM_ITEM_ID id, double *data)
{
    // paramer_struct tmp_para;

    if(data == NULL)
    {
        ERROR("param ID(%u) data is null!!!",id);
        return -1;
    }

    if(id >=  sizeof(paramer_info)/sizeof(paramer_struct))
    {
        ERROR("id request out of range!!! id:%d",id);
        return -1;
    }

    // int ret = moduleParamer_ParamerGet_call((uint8_t *)&paramer_info[id], sizeof(paramer_struct),(uint8_t *)&tmp_para);
    // if(ret) ERROR("Get paramer(%s) is fail(%d)!",paramer_info[id].path,ret);
    // else 
    // {
    //     memcpy(&paramer_info[id], &tmp_para, sizeof(paramer_struct));
        *data = paramer_info[id].val_f;
    // }
    return 0;//ret;
}


// static int
// call_back(int paramid, paramer_struct *arg1, long arg2)
// {
//     int res;
//     paramcb_t *callback;
//     INFOR("paramid:%d",paramid);
//     for (res = 0, callback = PARAMCB_HEAD; callback < PARAMCB_TAIL; callback++)
//         res += callback->call(paramid, arg1, arg2);
//     return res;
// }

#define BUF_SIZE        64
#define VER_OFFSET      5   //L5SW:X
#define VER_LEN         17
#define VER_LINE_LEN    22  
static int param_check_update(int paramid, paramer_struct *par)
{
    int ret = 0;
    int res = 0;
    char buf[BUF_SIZE] = {0};

    switch(paramid){
        case PARA_CFG_DID_ECU_HW_VER:
            memset(buf,0,sizeof(buf));
            if (inst_hw_ver_read(APP_FW_VERSION_PATH, buf, sizeof(buf))){
                ERROR("Fail to get hw ver from /verInfo");
                ret += 1;
            }else if(strlen(buf) >= VER_LINE_LEN){    //L5HW:L5794A6878S001002
                if(memcmp(par->val_s,&buf[VER_OFFSET],VER_LEN)){
                    memcpy(par->val_s,&buf[VER_OFFSET],VER_LEN);
                    res = moduleParamer_ParamerSetOpt_call((uint8_t *)par, sizeof(paramer_struct),1);
                    if(res){
                        ERROR("update hw paramer(%s,data:%s) is fail(%d)!",par->path,par->val_s,ret);
                    }
                }else{
                    INFOR("check hw same");
                }
            }else{
                INFOR("check no hw = %s",buf);
            }
            break;
        case PARA_CFG_DID_ECU_SW_VER:
            memset(buf,0,sizeof(buf));
            if (inst_sw_ver_read(APP_FW_VERSION_PATH, buf, sizeof(buf))){
                ERROR("Fail to get sw ver from /verInfo");
                ret += 1;
            }else if(strlen(buf) >= VER_LINE_LEN){    //L5SW:L5794A6878S001002
                if(memcmp(par->val_s,&buf[VER_OFFSET],VER_LEN)){
                    memcpy(par->val_s,&buf[VER_OFFSET],VER_LEN);
                    res = moduleParamer_ParamerSetOpt_call((uint8_t *)par, sizeof(paramer_struct),1);
                    if(res){
                        ERROR("update sw paramer(%s,data:%s) is fail(%d)!",par->path,par->val_s,ret);
                    }
                }else{
                    INFOR("check sw same");
                }
            }else{
                INFOR("check no sw = %s",buf);
            }
            break;
    }
    return ret;
}

int json_param_init(void)
{
    paramer_struct tmp_para;
    int ret = 0;
    
    for (int i = 0; i < sizeof(paramer_info)/sizeof(paramer_struct); i++)
    {
        memset(&tmp_para,0,sizeof(tmp_para));
        if(moduleParamer_ParamerGet_call((uint8_t *)&paramer_info[i], sizeof(paramer_struct), (uint8_t *)&tmp_para) == 0)
        {
            memcpy(&paramer_info[i], &tmp_para, sizeof(paramer_struct));
        }
        else
        {
            ERROR("Get paramer(%s) is fail!",paramer_info[i].path);
        }
        param_check_update(i,&tmp_para);
    }
    paramer_struct ver_para[1] = {PARA_APP_VERSION};
    strcpy((char *)ver_para[0].val_s,SOFT_VERSION);
    ret = moduleParamer_ParamerSetOpt_call((uint8_t *)&ver_para[0], sizeof(paramer_struct),0);
    if(ret) ERROR("Set paramer(%s,data:%s) is fail(%d)!",paramer_info[0].path,ver_para[0].val_s,ret);
    return ret;
}

extern void configbyte_change_sync(void);
void ft_update_vin(uint8_t * vin);
void moduleParamer_ParamerChange_subscribe_cb(const uint8_t *data, uint32_t *data_len)
{
    unsigned i = 0;

    //INFOR("moduleParamer_ParamerChange_subscribe_cb");
    if((data) && (*data_len == sizeof(paramer_struct)))
    {
        paramer_struct *_paramer = (paramer_struct*)data;
        
        for(i = 0 ; i < sizeof(paramer_info)/sizeof(paramer_struct);i++)
        {
            // WARNN("_paramer name:%s,paramer_info[%d].path:%s",_paramer->path,i,paramer_info[i].path);
            // WARNN("_paramer->val_s:%s,paramer_info[%d].val_s:%s",_paramer->val_s,i,paramer_info[i].val_s);
            if (strlen((char*)paramer_info[i].path)&&( 0 == memcmp(_paramer->path,paramer_info[i].path,strlen((char*)paramer_info[i].path))))
            //&&(( memcmp(_paramer->val_s,paramer_info[i].val_s,sizeof(paramer_info[i].val_s) )))
            {
                memset((char *)paramer_info[i].val_s, 0, sizeof(paramer_info[i].val_s));
                strcpy((char*)paramer_info[i].val_s,(char*)_paramer->val_s);
                call_back(i,&paramer_info[i], sizeof(&paramer_info[i]));
                //strcpy((char*)paramer_info[i].val_s,(char*)_paramer->val_s);
                switch(i){
                    case PARA_CFG_ID_CONFIG_BYTE:
                        configbyte_change_sync();
                        break;
                    case PARA_CFG_ID_VIN:
                        ft_update_vin(paramer_info[i].val_s);
                        break;
                }
            }
        }   
    }
}

int param_register_client(void)
{
    static int resister_flag = 0;

    if(!resister_flag)
    {
        if(!moduleParamer_register_client("moduleParamer_Client_GL20"))
        {
            moduleParamer_ParamerChange_subscribe(moduleParamer_ParamerChange_subscribe_cb);
            resister_flag = 1;
            json_param_init();
  
        }
        else 
        {
            ERROR("nm moduleParamer_register_client is fail!");
            return -1;
        }
    } 

    return resister_flag;  
}

int cfg_get_para(CFG_PARA_ITEM_ID id, void *data, unsigned int *len)
{
    int ret = 0;
    uint64_t value = 0;
    if((data == NULL)||(len==NULL)||((*len)==0)){
        return ret;
    }

    if(id < PARAM_ITEM_ID_MAX)
    {
        if(id < PARA_CFG_ID_UINT_TYPE_START)
        {
            ret = param_get_by_id_string(id, (char *)data, *len);
            //log_i(LOG_FOTON, "get_para id(char)=%d < %d,len=%d,data=%s",id,PARA_CFG_ID_UINT_TYPE_START,*len,(char*)data);
        }
        else
        {
            ret = param_get_by_id_u64(id, &value);
            if(0 == ret)
            {
                switch(*len)
                {
                    case 1:
                        *(uint8_t*)(data) =  value;
                        break;
                    case 2:
                        *(uint16_t*)(data) = value;
                        break;
                    case 4:
                        *(uint32_t*)(data) =  value;
                        break;
                    case 8:
                        *(uint64_t*)(data) =  value;
                        break;
                }
                //log_i(LOG_FOTON, "get_para id(uint)=%d >= %d,len=%d,value=%lld",id,PARA_CFG_ID_UINT_TYPE_START,*len,value);
            }
        }
    }
    return ret;
}

int cfg_set_para(CFG_PARA_ITEM_ID id, void *data, unsigned int len)
{
    int ret = 0;
    uint64_t value = 0;
    if(id < PARAM_ITEM_ID_MAX)
    {
        if(id < PARA_CFG_ID_UINT_TYPE_START)
        {
            if(param_set_by_id_string(id,data,1))
            {
                ret = -1;
                ERROR("set para str error %d", id);
            }
        }
        else
        {
            switch(len)
            {
                case 1: 
                    value = *(uint8_t*)data;
                    break;
                case 2:
                    value = *(uint16_t*)data;
                    break;
                case 4:
                    value = *(uint32_t*)data;
                    break;
                case 8:
                    value = *(uint64_t*)data;
                    break;
            }
            if(param_set_by_id_u64(id,value,1))
            {
                ret = -1;
                ERROR("set para uint error %d", id);
            }
        }
    }
    return ret;
}


int eol_cfg_register(EOL_CFG_PARA_ITEM_ID id, udef_on_changed onchanged)
{
    return 0;
}
int udef_cfg_init(INIT_PHASE phase)
{
    return 0;
}
int cfg_set_eol_para(EOL_CFG_PARA_ITEM_ID id, void *data, unsigned int len)
{
    return cfg_set_para(id,data,len);
}
int cfg_set_clbt_para(CLBT_CFG_PARA_ITEM_ID id, void *data, unsigned int len)
{
    return 0;
}
int cfg_get_eol_para(EOL_CFG_PARA_ITEM_ID id, void *data, unsigned int *len)
{
    return cfg_get_para(id, data, len);
}
int cfg_get_clbt_para(CLBT_CFG_PARA_ITEM_ID id, void *data, unsigned int *len)
{
    return 0;
}

bool dev_is_time_syn(void)
{
    static uint64_t lastTime;
    static uint8_t interval = 1;
    paramer_struct tmp_para;
    uint64_t syncState;

    if(!lastTime || (time_ms64() > (lastTime + interval * 1000)))
    {
        int ret = moduleParamer_ParamerGet_call((uint8_t *)&paramer_info[PARA_CYC_ID_SYNCTIME_STATE], \
                                                 sizeof(paramer_struct), (uint8_t *)&tmp_para);
        if(ret)
        {
            ERROR(" get para(%s) fail(%d)",paramer_info[PARA_CYC_ID_SYNCTIME_STATE].path, ret);
        }
        else 
        {
            memcpy(&paramer_info[PARA_CYC_ID_SYNCTIME_STATE], &tmp_para, sizeof(paramer_struct));
        }
        
        lastTime = time_ms64();
    }
    
    param_get_by_id_u64(PARA_CYC_ID_SYNCTIME_STATE, (uint64_t *)&syncState);

    if(syncState)
    {
        interval = 60;
    }
    else
    {
        interval = 1;
    }
    
    return (syncState ? true : false);
}

static int shcmd_version(unsigned argc, const char **argv)
{
    sh_print("app version : %s\n", SOFT_VERSION);
	sh_leave(0);

    return 0; 
}
DECLARE_SHCMD(version,
    "get app version",
    "Usage: version\n");

