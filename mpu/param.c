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
    PARA_GL20_URL,
    PARA_GL20_PORT,
    PARA_GL20_SINGLE_URL,
    PARA_GL20_SINGLE_PORT,
    PARA_GL20_DOUBLE_URL,
    PARA_GL20_DOUBLE_PORT,
    PARA_GL20_ACTIVE_FLAG,
    PARA_GL20_USR,
    PARA_GL20_PSWD,
    PARA_GL20_TMOUT,
    PARA_GL20_RECHARGE_VOLVAL,
    PARA_GL20_EXCAN_FILE_SIZE,
    PARA_GL20_ONLINE,
    PARA_GL20_VEHI_NAME,
    PARA_FUNC_CONFIG,
    PARA_GL20_UPGRADE_URL,
    PARA_NET_TYPE,
    PARA_GL20_LINK_TYPE,
    PARA_GB32960_URL,
    PARA_GB32960_PORT,
    PARA_VERSION_MCU_APP,
    PARA_APN1,
    PARA_APN2,
    PARA_APN3,
    PARA_APN4,
	PARA_GL20_CARLOCK_SEQID,
    PARA_GL20_CARLOCK_WAIT_RESP,
    PARA_GL20_CARLOCK_WAIT_TIMES,
    PARA_GL20_TBOXLOG_UPLOAD_PATH,
    PARA_GL20_RPT_INTERVAL,
    PARA_GL20_DIGITALKEY_CONF,
    PARA_WRT_SK,
    PARA_PKI_CERT_REQ,
    PARA_PKI_CERT_CANNST,
    PARA_PKI_P10_REQ,
    PARA_GL20_SET_CERTST,
    PARA_GL20_SELFDIAG_ST,
    PARA_GPS_MODULE_STATE,
    PARA_SIM_STATUS,
    PARA_GL10_ONLINE,
    PARA_G6_ONLINE,
    PARA_FACTORY_MODEL,
    PARA_NET_SMS_WAKEUP,
    PARA_BCALL_STATE,
    PARA_ECALL_STATE,
    PARA_ICALL_STATE, 
    PARA_NET_APN1_ACT,
    PARA_NET_APN1_IFACE, 
    PARA_NET_APN2_ACT,
    PARA_NET_APN2_IFACE, 
    PARA_TBOX_TSP_LINK01_STATUS, 
    PARA_NET_CONFIG,
    PARA_GL20_LIFETIME_ST,
    PARA_SIM_ICCID,
/*****************MCU INFO ,do not change index**************************/
    PARA_TBOX_ON,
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
    PARA_GL20_LOCATION_SERICES_ST,
    /*****************MCU INFO end**************************/
    PARA_EMMC_STS,
    PARA_MF_ECU_SW_VER,
    PARA_MF_ECU_HW_VER,
    PARA_GPS_MODULE_STATE,
    PARA_SIM_MSISDN,
    PARA_NET_APN3_IFACE,
    PARA_NET_APN4_IFACE,
    PARA_TBOX_USB,
    PARA_TBOX_ADB,
    PARA_WIFI_AP_CONNSTS,
    PARA_WIFI_STA_CONNSTS,
	PARA_NET_SINGAL_LEVEL,
    PARA_GL20_CERT_PLAT,
    PARA_GL20_INTECHARG_VOLVAL,
	PARA_GL20_SOC,
    PARA_GL20_SOH,
    PARA_GL20_BATTERY_LEVEL,
    PARA_GL20_DTE_BATTERY,
    PARA_GL20_DTE_FUEL,
    PARA_GL20_FUEL_LEVEL,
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
    }

    paramer_struct ver_para[1] = {PARA_APP_VERSION};
    strcpy((char *)ver_para[0].val_s,SOFT_VERSION);
    ret = moduleParamer_ParamerSetOpt_call((uint8_t *)&ver_para[0], sizeof(paramer_struct),0);
    if(ret) ERROR("Set paramer(%s,data:%s) is fail(%d)!",paramer_info[0].path,ver_para[0].val_s,ret);
    return ret;
}

void moduleParamer_ParamerChange_subscribe_cb(const uint8_t *data, uint32_t *data_len)
{
    unsigned i = 0;

    //INFOR("moduleParamer_ParamerChange_subscribe_cb");
    if((data) && (*data_len == sizeof(paramer_struct)))
    {
        paramer_struct *_paramer = (paramer_struct*)data;
        
        for(i = 0 ; i < sizeof(paramer_info)/sizeof(paramer_struct);i++)
        {
            //WARNN("_paramer name:%s,paramer_info[%d].path:%s",_paramer->path,i,paramer_info[i].path);
            //WARNN("_paramer->val_s:%s,paramer_info[%d].val_s:%s",_paramer->val_s,i,paramer_info[i].val_s);
            if (strlen((char*)paramer_info[i].path)&&( 0 == memcmp(_paramer->path,paramer_info[i].path,strlen((char*)paramer_info[i].path))))
            //&&(( memcmp(_paramer->val_s,paramer_info[i].val_s,sizeof(paramer_info[i].val_s) )))
            {
                memset((char *)paramer_info[i].val_s, 0, sizeof(paramer_info[i].val_s));
                strcpy((char*)paramer_info[i].val_s,(char*)_paramer->val_s);
                call_back(i,&paramer_info[i], sizeof(&paramer_info[i]));
                //strcpy((char*)paramer_info[i].val_s,(char*)_paramer->val_s);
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
    int ret = -1;
    unsigned int dLen;

    if(data && len)
    {
        dLen = *len;
        
        switch(id)
        {
            case CFG_ITEM_FOTON_VIN:
            {
                ret = param_get_by_id_string(PARA_CFG_GL20_VIN, (char *)data, dLen);
            }
            break;
            
            case EOL_CFG_ITEM_FT_TID:
            {
                strcat(data, "K86G006");
                *len = 7;
            }
            break;

            case EOL_CFG_ITEM_FT_SIM:
            {
                strcat(data, "1060000003156");
                *len = 13;
            }
            break;

            case EOL_CFG_ITEM_FT_DTN:
            {
                strcat(data, "A6878*L179400000038R013628");
                *len = 26;
            }
            break;

            case EOL_CFG_ITEM_FT_DEV_TYPE:
            {
                strcat(data, "A6878");
                *len = 5;
            }
            break;

            case EOL_CFG_ITEM_FT_DEV_SN:
            {
                strcat(data, "TEST_SN_RW156");
                *len = 13;
            }
            break;

            case EOL_CFG_ITEM_PART_NUM:
            {
                strcat(data, "L179400000038");
                *len = 13;
            }
            break;

            case EOL_CFG_ITEM_FT_TYPE:
            {
                *((char *)data) = 0;
                *len = 1;
            }
            break;

            case EOL_CFG_ITEM_FT_PORT:
            {
                *((char *)data) = 0;
                *len = 1;
            }
            break;

            case CFG_ITEM_GB32960_VIN:
            case CFG_ITEM_GB32960_0_VIN:
            case CFG_ITEM_GB32960_1_VIN:
            {
                memcpy((char *)data, "00000000000000000", 17);
                *((char *)data + 17) = 0;
                ret = 0;
            }
            break;

            case CFG_ITEM_FOTON_URL:
            {
                memcpy((char *)data, "gate.itink.com.cn", 17);
                *((char *)data + 17) = 0;
                ret = 0;
            }
            break;

            case CFG_ITEM_FOTON_PORT:
            {
                *(uint16_t *)data = 39091;
                ret = 0;
            }
            break;

            case CFG_ITEM_FTZK_HW_VERSION:
            {
                strcat(data, FTZK_HW_VERSION);
                *len = 5;
            }
            break;

            case CFG_ITEM_FTZK_SW_VERSION:
            {
                strcat(data, FTZK_SW_VERSION);
                *len = 5;
            }
            break;
            
            default:
            break;
        }
    }
    
    return ret;
}

//TODO j_delete:
int eol_cfg_register(CFG_PARA_ITEM_ID id, udef_on_changed onchanged)
{
    return 0;
}
int udef_cfg_init(INIT_PHASE phase)
{
    return 0;
}
int cfg_set_eol_para(CFG_PARA_ITEM_ID id, void *data, unsigned int len)
{
    return 0;
}
int cfg_set_clbt_para(CFG_PARA_ITEM_ID id, void *data, unsigned int len)
{
    return 0;
}
int cfg_get_eol_para(CFG_PARA_ITEM_ID id, void *data, unsigned int *len)
{
    return cfg_get_para(id, data, len);
}
int cfg_get_clbt_para(CFG_PARA_ITEM_ID id, void *data, unsigned int *len)
{
    return 0;
}

int cfg_set_para(CFG_PARA_ITEM_ID id, void *data, unsigned int len)
{
    switch(id)
    {
        case CFG_ITEM_FOTON_VIN:
        {
            param_set_by_id_string(PARA_CFG_GL20_VIN, (char *)data, 1);
        }
        break;

        default:
        break;
    }
    
    return 0;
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

