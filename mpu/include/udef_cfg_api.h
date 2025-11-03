#ifndef __UDEF_CFG_API_H__
#define __UDEF_CFG_API_H__

#include "init_038.h"
#include "mid_def.h"
#include "param.h"

#ifdef FUNC_CAR_38
typedef enum 
{
    EOL_CFG_ITEM_PART_NUM = 0,
    EOL_CFG_ITEM_FT_TID,
    EOL_CFG_ITEM_FT_SIM,
    EOL_CFG_ITEM_FT_DTN,
    EOL_CFG_ITEM_FT_DEV_TYPE,
    EOL_CFG_ITEM_FT_DEV_SN,
    EOL_CFG_ITEM_FT_TYPE,
    EOL_CFG_ITEM_FT_PORT,
    EOL_CFG_ITEM_FOTON_VIN,
    EOL_CFG_ITEM_FOTON_REGSTAT,
    EOL_CFG_ITEM_FT_UDS_VEHICLE_TYPE,
    EOL_CFG_ITEM_DBC_PATH,
    EOL_CFG_ITEM_SN_NUM,
    EOL_CFG_ITEM_SUPPLIER_CODE,
    EOL_CFG_ITEM_PLATFORM_CAHR,
	EOL_CFG_ITEM_ID_MAX,
}  EOL_CFG_PARA_ITEM_ID;

#else
//see param.h  (such as:PARA_CFG_ID_VIN)
#define EOL_CFG_PARA_ITEM_ID                uint32_t
#define EOL_CFG_ITEM_PART_NUM               PARA_CFG_PART_NUMBER
#define EOL_CFG_ITEM_FT_TID                 PARA_CFG_ID_FT_TID  //PARA_CFG_ID_FT_TID[7] => PARA_CFG_SN[8]
#define EOL_CFG_ITEM_FT_SIM                 PARA_CFG_ID_FT_SIM
#define EOL_CFG_ITEM_FT_DTN                 PARA_CFG_BARCODE    //PARA_CFG_ID_FT_DTN[29] => PARA_CFG_BARCODE[26]
#define EOL_CFG_ITEM_FT_DEV_TYPE            PARA_CFG_ID_FT_DEV_TYPE
#define EOL_CFG_ITEM_FT_DEV_SN              PARA_CFG_ID_FT_DEV_SN
#define EOL_CFG_ITEM_FT_TYPE                PARA_CFG_ID_FT_TYPE
#define EOL_CFG_ITEM_FT_PORT                PARA_CFG_ID_FT_PORT
#define EOL_CFG_ITEM_FOTON_VIN              PARA_CFG_ID_VIN
#define EOL_CFG_ITEM_FOTON_REGSTAT          PARA_CFG_ID_FOTON_REGSTAT
#define EOL_CFG_ITEM_FT_UDS_VEHICLE_TYPE    PARA_CFG_ID_FT_UDS_VEHICLE_TYPE
#define EOL_CFG_ITEM_DBC_PATH               PARA_CFG_DBC_PATH
#define EOL_CFG_ITEM_SN_NUM                 PARA_CFG_ID_SN_NUM
#define EOL_CFG_ITEM_SUPPLIER_CODE          PARA_CFG_ID_SUPPLIER_CODE
#define EOL_CFG_ITEM_PLATFORM_CAHR          PARA_CFG_ID_PLATFORM_CAHR
#define EOL_CFG_ITEM_ID_MAX                 PARAM_ITEM_ID_MAX

#endif  //end of FUNC_CAR_38

typedef enum 
{
    CLBT_CFG_ITEM_ID_MAX = 0,
} CLBT_CFG_PARA_ITEM_ID;
typedef enum EOL_CFG_PARA_ERROR_CODE
{
    EOL_CFG_INVALID_PARAMETER = (MPU_MID_CFG << 16) | 0x01,
    EOL_CFG_TABLE_OVERFLOW,
    EOL_CFG_TABLE_UPDATE_PARA_FAILED,
    EOL_CFG_CREATE_THREAD_FAILED,
    EOL_CFG_CHECK_CFG_TABLE_FAILED,
    EOL_CFG_PARA_OVERFLOW,
    EOL_CFG_FN_NOT_FOUND,
    EOL_CFG_INVALID_STRING,
    EOL_CFG_OPEN_FAILED,
    EOL_CFG_STAT_FAILED,
    EOL_CFG_INVALID_DATA,
} EOL_CFG_PARA_ERROR_CODE;

typedef int (*udef_on_changed)(EOL_CFG_PARA_ITEM_ID id, unsigned char *old_para,unsigned char *new_para, unsigned int len);
int eol_cfg_register(EOL_CFG_PARA_ITEM_ID id, udef_on_changed onchanged);
int udef_cfg_init(INIT_PHASE phase);
int cfg_set_eol_para(EOL_CFG_PARA_ITEM_ID id, void *data, unsigned int len);
int cfg_set_clbt_para(CLBT_CFG_PARA_ITEM_ID id, void *data, unsigned int len);
int cfg_get_eol_para(EOL_CFG_PARA_ITEM_ID id, void *data, unsigned int *len);
int cfg_get_clbt_para(CLBT_CFG_PARA_ITEM_ID id, void *data, unsigned int *len);

#endif  //end of file 
