#include "cfg_api.h"
#include "log_038.h"
#include "uds.h"
#include "dev_api.h"
#include "gps_api.h"
#include "tbox_limit.h"
#include "ft_uds_tbox_rule.h"
#ifdef FOTON_AUTO_REG
#include "udef_cfg_api.h"
#include "foton_api.h"
#endif
#include <string.h>
#include <stdio.h>

extern char ap_vin[18];
int ft_uds_did_get_ecu_id(unsigned char *did, unsigned int len)
{
    unsigned int length;
    unsigned int ecu_id = 0;
    char string[32] = {0};
    int ret = 0;

    if (8 > len)
    {
        log_e(LOG_UDS, "get ecu id len error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = 4;
    ret = cfg_get_para(CFG_ITEM_SN_NUM, (void *)&ecu_id, &length);

    if (ret == 0)
    {
        sprintf(string, "%d", ecu_id);
        memset(did, 0, 8);
        memcpy(did, string, 8);
    }
    else
    {
        log_e(LOG_UDS, "get ecu_id error");
    }

    return ret;
}

int ft_uds_did_get_ecu_code(unsigned char *did, unsigned int len)
{
    unsigned int length;

    if (14 > len)
    {
        log_e(LOG_UDS, "get ecu code len error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = 14;

    memset(did, 0, length);

    memcpy(did, TBOX_CODE, strlen(TBOX_CODE));

    return 0;
}

int ft_uds_did_get_ecu_model_num(unsigned char *did, unsigned int len)
{
    unsigned int length;

    if (10 > len)
    {
        log_e(LOG_UDS, "get ecu model num len error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = 10;

    memset(did, 0, length);
 //   memcpy(did, MODEL_NUM, strlen(MODEL_NUM));
 	#ifdef FOTON_AUTO_REG
	cfg_get_eol_para(EOL_CFG_ITEM_FT_DEV_TYPE, did, &length);
	#else
	cfg_get_para(CFG_ITEM_FT_DEV_TYPE, did, &length);
	#endif
	

    return 0;
}

int ft_uds_did_get_ecu_supplier_code(unsigned char *did, unsigned int len)
{
    unsigned int length;

    if (5 > len)
    {
        log_e(LOG_UDS, "get ecu supplier code len error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = 5;
    memset(did, 0, length);

    #ifdef FOTON_AUTO_REG
    cfg_get_eol_para(EOL_CFG_ITEM_SUPPLIER_CODE, did, &length);
    #else
    memcpy(did, SUPPLIER_CODE, length);
    #endif

    return 0;
}

int ft_uds_did_get_repair_shop_id(unsigned char *did, unsigned int len)
{
    unsigned int length;

    if (10 > len)
    {
        log_e(LOG_UDS, "get repair shop len error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = 10;

    return cfg_get_para(CFG_ITEM_FT_UDS_REPAIR_SHOP_CODE, did, &length);
}

int ft_uds_did_get_manufacturer_part_id(unsigned char *did, unsigned int len)
{
    unsigned int length;
    char ft_part_num[14] = {0};
    int ret = -1;

    if (13 > len)
    {
        log_e(LOG_UDS, "get manufacturer part id len error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = 13;

    memset(did, 0, length);

    length = 14;
	#ifdef FOTON_AUTO_REG
	ret = cfg_get_eol_para(EOL_CFG_ITEM_PART_NUM, ft_part_num, &length);
	#else
	ret = cfg_get_para(CFG_ITEM_PART_NUM, ft_part_num, &length);
	#endif

    if (ret != 0)
    {
        log_e(LOG_UDS, "get_manufacturer_part_id error");
    }

    memcpy(did, ft_part_num, 13);

    return ret;
}

int ft_uds_did_get_vin(unsigned char *did, unsigned int len)
{
    unsigned int length;
    unsigned char vin[18];
    int ret;

    if (17 > len)
    {
        log_e(LOG_UDS, "get vin len error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = 18;
	#ifdef FOTON_AUTO_REG
	ret = cfg_get_eol_para(EOL_CFG_ITEM_FOTON_VIN, (unsigned char *)vin, &length);	//NGTP cfg: VIN
	#else
	ret = cfg_get_para(CFG_ITEM_FOTON_VIN, (unsigned char *)vin, &length);
	#endif

    if (ret != 0)
    {
        log_e(LOG_UDS, "get vin error");
    }

    memcpy(did, (unsigned char *)vin, 17);

    return ret;
}

int ft_uds_did_set_vin(unsigned char *did, unsigned int len)
{
    unsigned int length;
    unsigned char vin[18];
	int ret = 0;
    if (17 > len)
    {
        log_e(LOG_UDS, "set vin len error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    memcpy((unsigned char *)vin, did, 17);

    length = 18;
    vin[17] = 0;

    ft_clean_odo_back(vin);
    
	#ifdef FOTON_AUTO_REG
	ret = cfg_set_eol_para(EOL_CFG_ITEM_FOTON_VIN, (void *)vin, length);	
	#else
	ret = cfg_set_para(CFG_ITEM_FOTON_VIN, (void *)vin, length);
	#endif
	ret |=cfg_set_para(CFG_ITEM_FTTSP_VIN, (void *)vin, length);
	if(0 == ret)
	{
	    //zuohao because of ap_vin undefined memcpy((char *)ap_vin, did, 17);		
	}
    return ret;
}


int ft_uds_did_get_program_date(unsigned char *did, unsigned int len)
{
    unsigned int length;
    uint8_t *program_date;
    char buf[8] = {0};
    uint8_t hex2bcd[4] = {0};

    if (4 > len)
    {
        log_e(LOG_UDS, "get program date len error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = 4;

    memset(did, 0, length);

    program_date = get_date_yymmdd(buf, 1, hex2bcd);

    memcpy(did, (unsigned char *)program_date, length);

    return 0;
}

int ft_uds_did_set_program_date(unsigned char *did, unsigned int len)
{
    log_e(LOG_UDS, "set_program_date is not supported!");

    return 0;
}

int ft_uds_did_get_system_name(unsigned char *did, unsigned int len)
{
    unsigned int length;

    if (14 > len)
    {
        log_e(LOG_UDS, "get system name len error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = 14;
    memset(did, 0, length);
    memcpy(did, SYSTEM_NAME, strlen(SYSTEM_NAME));

    return 0;
}

int ft_uds_did_get_hw_version(unsigned char *did, unsigned int len)
{
    char ft_hw_ver[17];
    unsigned int length;
    int ret = 0;

    if (17 > len)
    {
        log_e(LOG_UDS, "get hw version len error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = 17;

    memset(did, 0, length);
    memset(ft_hw_ver, 0, sizeof(ft_hw_ver));

//    ret = cfg_get_para(CFG_ITEM_FT_UDS_HW, ft_hw_ver, &length);
    ret = cfg_get_para(CFG_ITEM_FTEOL_HW_VERSION, ft_hw_ver, &length);

    if (ret != 0)
    {
        log_e(LOG_UDS, "get ft uds hw error");
        return ret;
    }

    memcpy(did, ft_hw_ver, strlen(ft_hw_ver));

    return ret;
}


int ft_uds_did_get_sw_version(unsigned char *did, unsigned int len)
{
    unsigned int length;

    if (17 > len)
    {
        log_e(LOG_UDS, "get sw version len error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = 17;

    memset(did, 0, length);
    //get_uds_sw_ver((UDS_DID_VER *) did);
    char ft_sw_ver[17];
    int ret = 0;

    memset(ft_sw_ver, 0, sizeof(ft_sw_ver));

    ret = cfg_get_para(CFG_ITEM_FTEOL_SW_VERSION, ft_sw_ver, &length);

    if (ret != 0)
    {
        log_e(LOG_UDS, "get ft uds sw error");
        return ret;
    }

    memcpy(did, ft_sw_ver, strlen(ft_sw_ver));

    return ret;

//    return 0;
}

int ft_uds_did_get_finger_print_id(unsigned char *did, unsigned int len)
{
    unsigned int length;
    char buf[8] = {0};
    uint8_t hex2bcd[4] = {0};

    if (14 > len)
    {
        log_e(LOG_UDS, "get finger_print_id len error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = 14;

    memset(did, 0, length);

    length = 4;
    memcpy(did, get_date_yymmdd(buf, 1, hex2bcd), length);

    length = 10;

    return  cfg_get_para(CFG_ITEM_FT_UDS_REPAIR_SHOP_CODE, did + 4, &length);
}


