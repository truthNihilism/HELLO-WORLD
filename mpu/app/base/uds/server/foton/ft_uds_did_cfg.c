#include "cfg_api.h"
#include "cfg_para_api.h"
#include "log_038.h"
#include "uds.h"
#include "at.h"
#include "nm_api.h"
#include "tbox_limit.h"
#include "can_api.h"
#include "ft_uds_tbox_rule.h"
#include "gps_api.h"
#include "diag.h"
#include "fault_sync.h"
#ifdef FOTON_AUTO_REG
#include "udef_cfg_api.h"
#endif

int ft_uds_did_get_apn1_address(unsigned char *did, unsigned int len)
{
    unsigned int length;

    if (64 > len)
    {
        log_e(LOG_UDS, "get apn1 address error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    memset(did, 0, len);

    length = 32;
    return cfg_get_para(CFG_ITEM_LOCAL_APN, did, &length);
}

int ft_uds_did_get_apn1_user(unsigned char *did, unsigned int len)
{
    int ret;
    unsigned int length;
    CFG_DIAL_AUTH auth;

    if (32 > len)
    {
        log_e(LOG_UDS, "get apn1 user error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = sizeof(auth);
    ret = cfg_get_para(CFG_ITEM_LOC_APN_AUTH, &auth, &length);

    if (ret != 0)
    {
        log_e(LOG_NM, "get apn auth failed, ret:0x%08x", ret);
        return ret;
    }


    memset(did, 0, len);
    memcpy(did, auth.user, sizeof(auth.user));

    return 0;
}

int ft_uds_did_get_apn1_pass(unsigned char *did, unsigned int len)
{
    int ret;
    unsigned int length;
    CFG_DIAL_AUTH auth;

    if (32 > len)
    {
        log_e(LOG_UDS, "get apn1 pwd error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = sizeof(auth);
    ret = cfg_get_para(CFG_ITEM_LOC_APN_AUTH, &auth, &length);

    if (ret != 0)
    {
        log_e(LOG_NM, "get apn auth failed, ret:0x%08x", ret);
        return ret;
    }

    memset(did, 0, len);
    memcpy(did, auth.pwd, sizeof(auth.pwd));

    return 0;
}


int ft_uds_did_get_apn2_address(unsigned char *did, unsigned int len)
{
    unsigned int length;

    if (64 > len)
    {
        log_e(LOG_UDS, "get apn2 address error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    memset(did, 0, len);

    length = 32;
    return cfg_get_para(CFG_ITEM_WAN_APN, did, &length);
}

int ft_uds_did_get_apn2_user(unsigned char *did, unsigned int len)
{
    int ret;
    unsigned int length;
    CFG_DIAL_AUTH auth;

    if (32 > len)
    {
        log_e(LOG_UDS, "get apn2 user error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = sizeof(auth);
    ret = cfg_get_para(CFG_ITEM_WAN_APN_AUTH, &auth, &length);

    if (ret != 0)
    {
        log_e(LOG_NM, "get apn auth failed, ret:0x%08x", ret);
        return ret;
    }

    memset(did, 0, len);
    memcpy(did, auth.user, sizeof(auth.user));

    return 0;
}

int ft_uds_did_get_apn2_pass(unsigned char *did, unsigned int len)
{
    int ret;
    unsigned int length;
    CFG_DIAL_AUTH auth;

    if (32 > len)
    {
        log_e(LOG_UDS, "get apn1 pwd error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = sizeof(auth);
    ret = cfg_get_para(CFG_ITEM_WAN_APN_AUTH, &auth, &length);

    if (ret != 0)
    {
        log_e(LOG_NM, "get apn auth failed, ret:0x%08x", ret);
        return ret;
    }

    memset(did, 0, len);
    memcpy(did, auth.pwd, sizeof(auth.pwd));

    return 0;
}

int ft_uds_did_get_tsp_ip(unsigned char *did, unsigned int len)
{
    if (32 > len)
    {
        log_e(LOG_UDS, "get tsp ip error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    memset(did, 0, 32);

    /* Resvered TBD */
    log_e(LOG_UDS, "get tsp ip is not supported!");

    return 0;
}

int ft_uds_did_get_http(unsigned char *did, unsigned int len)
{
    if (32 > len)
    {
        log_e(LOG_UDS, "get http error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    memset(did, 0, 32);

    /* Resvered TBD */
    log_e(LOG_UDS, "get http is not supported!");

    return 0;
}

int ft_uds_did_get_tsp_ip_num(unsigned char *did, unsigned int len)
{
    if (6 > len)
    {
        log_e(LOG_UDS, "get tsp ip port number error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    memset(did, 0, 32);

    /* Resvered TBD */
    log_e(LOG_UDS, "get ip port is not supported!");

    return 0;
}

int ft_uds_did_get_avn_sn(unsigned char *did, unsigned int len)
{
    unsigned int length;

    if (16 > len)
    {
        log_e(LOG_UDS, "get avn sn error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = 16;
    return cfg_get_para(CFG_ITEM_FT_UDS_AVN_SERIAL_NUMBER, did, &length);
}

#define READ_PHONE_FROM_AT_ENABLE	0
int ft_uds_did_get_phone(unsigned char *did, unsigned int len)
{
    unsigned int length;

	#if READ_PHONE_FROM_AT_ENABLE
    char tel[TBOX_TEL_LEN];
	#endif

    if (15 > len)
    {
        log_e(LOG_UDS, "get phone error, len:%d", len);
        return UDS_INVALID_PARA;
    }

	#if READ_PHONE_FROM_AT_ENABLE
    at_get_telno(tel);
    memset(did, 0, len);
	#endif

	length = 15;
	memset(did, 0, length);

	#if READ_PHONE_FROM_AT_ENABLE
	if(strlen(tel))
	{
   		memcpy(did, tel, length);
	}else
	#endif
	{
		length = 13;
		#ifdef FOTON_AUTO_REG
		cfg_get_eol_para(EOL_CFG_ITEM_FT_SIM, did, &length);
		#else
		cfg_get_para(CFG_ITEM_FT_SIM, did, &length);
		#endif
	}
	
    return 0;
}

int ft_uds_did_get_iccid(unsigned char *did, unsigned int len)
{
    unsigned int length;
    char readiccid[CCID_LEN];

    if (20 > len)
    {
        log_e(LOG_UDS, "get iccid error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    nm_get_iccid(readiccid);
    
    length = 20;
	memset(did, 0, length);
    memcpy(did, readiccid, length);

    return 0;
}

int ft_uds_did_get_imsi(unsigned char *did, unsigned int len)
{
    unsigned int length;
    char readimsi[TBOX_IMSI_LEN];

    if (15 > len)
    {
        log_e(LOG_UDS, "get IMSI error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    at_get_imsi(readimsi);
    
    length = 15;
	memset(did, 0, length);
    memcpy(did, readimsi, length);

    return 0;
}

int ft_uds_did_get_imei(unsigned char *did, unsigned int len)
{
    unsigned int length;
    char readimei[TBOX_IMEI_LEN];

    if (15 > len)
    {
        log_e(LOG_UDS, "get IMEI error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    at_get_imei(readimei);   

    length = 15;
	memset(did, 0, length);
    memcpy(did, readimei, length);

    return 0;
}

int ft_uds_did_get_vehicle_type(unsigned char *did, unsigned int len)
{
    unsigned int length;
	int ret;

    if (1 > len)
    {
        log_e(LOG_UDS, "get vehicle type error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = 1;
	#ifdef FOTON_AUTO_REG
	ret = cfg_get_eol_para(EOL_CFG_ITEM_FT_UDS_VEHICLE_TYPE, did, &length);
	#else
    ret = cfg_get_para(CFG_ITEM_FT_UDS_VEHICLE_TYPE, did, &length);
	#endif
	return ret;
}

#if 0
int ft_uds_did_get_reg_status(unsigned char *did, unsigned int len) 
{	
	unsigned int length;

    if (1 > len)
    {
        log_e(LOG_UDS, "get reg status error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = 1;
    return cfg_get_para(CFG_ITEM_FT_REGISTER, did, &length);
}
#endif

int ft_uds_did_get_brand_type(unsigned char *did, unsigned int len) 
{
	unsigned int length;
	int ret;

    if (1 > len)
    {
        log_e(LOG_UDS, "get brand_type error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    length = 1;
	#ifdef FOTON_AUTO_REG
	ret = cfg_get_eol_para(EOL_CFG_ITEM_FT_PORT, did, &length);
	#else
	ret = cfg_get_para(CFG_ITEM_FT_PORT, did, &length);
	#endif
    return ret;
}

int ft_uds_did_set_brand_type(unsigned char *did, unsigned int len)
{
	int ret;
	if (1 > len)
    {
        log_e(LOG_UDS, "set brand type len error, len:%d", len);
        return UDS_INVALID_PARA;
    }
	#ifdef FOTON_AUTO_REG
	ret = cfg_set_eol_para(EOL_CFG_ITEM_FT_PORT, did, 1);
	#else
	ret = cfg_set_para(CFG_ITEM_FT_PORT, did, 1);
	#endif
   	return ret;
}

int ft_uds_did_get_terminal_sn(unsigned char *did, unsigned int len) 
{
	unsigned int length = 13;
	int ret = 0;
	if (13 > len)
    {
        log_e(LOG_UDS, "get terminal_sn len error, len:%d", len);
        return UDS_INVALID_PARA;
    }
	#ifdef FOTON_AUTO_REG
	ret = cfg_get_eol_para(EOL_CFG_ITEM_FT_DEV_SN, did, &length);
	#else
	ret = cfg_get_para(CFG_ITEM_FT_DEV_SN, did, &length);
	#endif
	return ret;
}

int ft_uds_did_get_engine_type(unsigned char *did, unsigned int len) 
{	
	unsigned int length = 1;
	int ret = 0;
	if (1 > len)
	{
		log_e(LOG_UDS, "get engine_type error, len:%d", len);
		return UDS_INVALID_PARA;
	}

	length = 1;
	#ifdef FOTON_AUTO_REG
	ret = cfg_get_eol_para(EOL_CFG_ITEM_FT_TYPE, did, &length);	
	#else
	ret = cfg_get_para(CFG_ITEM_FT_TYPE, did, &length);	
	#endif
	return ret;
}

int ft_uds_did_set_engine_type(unsigned char *did, unsigned int len) 
{
	int ret = 0;
	if (1 > len)
    {
        log_e(LOG_UDS, "set engine_type len error, len:%d", len);
        return UDS_INVALID_PARA;
    }
	#ifdef FOTON_AUTO_REG
	ret = cfg_set_eol_para(EOL_CFG_ITEM_FT_TYPE, did, 1);
	#else
	ret = cfg_set_para(CFG_ITEM_FT_TYPE, did, 1);
	#endif
   	return ret;
}

int ft_uds_did_get_lock_status(unsigned char *did, unsigned int len) 
{
	unsigned int length = 1;
	memset(did, 0, length);

	if (1 > len)
    {
        log_e(LOG_UDS, "get lock_status len error, len:%d", len);
        return UDS_INVALID_PARA;
    }
	
	log_e(LOG_UDS, "not supported!");

	did[0] = 0xff;
	return 0;
}

int ft_uds_did_get_enmergncy_locked_random(unsigned char *did, unsigned int len) 
{
	unsigned int length = 10;
	memset(did, 0, length);

	if (10 > len)
    {
        log_e(LOG_UDS, "get enmergncy_locked_random len error, len:%d", len);
        return UDS_INVALID_PARA;
    }
	
	log_e(LOG_UDS, "not supported!");
	return 0;
}

#if 0
int ft_uds_did_set_enmergncy_locked_random(unsigned char *did, unsigned int len) 
{
	return 0;
}

int ft_uds_did_get_enmergncy_locked_key(unsigned char *did, unsigned int len) 
{
	return 0;
}
#endif

int ft_uds_did_set_enmergncy_locked_key(unsigned char *did, unsigned int len) 
{
	unsigned int length = 6;
	memset(did, 0, length);

	if (6 > len)
    {
        log_e(LOG_UDS, "set enmergncy_locked_key len error, len:%d", len);
        return UDS_INVALID_PARA;
    }
	
	log_e(LOG_UDS, "not supported!");
	return 0;
}

int ft_uds_did_get_platform_locked_key(unsigned char *did, unsigned int len) 
{
	unsigned int length = 8;
	memset(did, 0, length);

	if (8 > len)
    {
        log_e(LOG_UDS, "get platform_locked_key len error, len:%d", len);
        return UDS_INVALID_PARA;
    }
	log_e(LOG_UDS, "not supported!");
	return 0;
}

int ft_uds_did_set_platform_locked_key(unsigned char *did, unsigned int len) 
{
	unsigned int length = 8;
	memset(did, 0, length);

	if (8 > len)
    {
        log_e(LOG_UDS, "set platform_locked_key len error, len:%d", len);
        return UDS_INVALID_PARA;
    }
	log_e(LOG_UDS, "not supported!");
	return 0;
}

int ft_uds_did_get_communication_ip(unsigned char *did, unsigned int len) 
{		
	if (4 > len)
    {
        log_e(LOG_UDS, "get communition ip, len:%d", len);
        return UDS_INVALID_PARA;
    }

	memset(did, 0, 4);

	log_e(LOG_UDS, "not supported!");

	#if 0
	unsigned int length;
	char url[256];
	int dec_ip[4], i;

	length = 256;

	if(cfg_get_para(CFG_ITEM_FOTON_URL, url, &length))
	{
		log_e(LOG_UDS, "get url, len:%d", length);
	}

	if(4 != sscanf(url, "%d.%d.%d.%d", &dec_ip[0], &dec_ip[1], &dec_ip[2], &dec_ip[3]))
	{
		log_e(LOG_UDS, "url format error!");
	}else
	{
		for(i = 0; i < 4; i++)
		{
			did[i] = (unsigned char)dec_ip[i];
		}
	}
	#endif
	
    return 0;
}

int ft_uds_did_get_terminal_info(unsigned char *did, unsigned int len) 
{
	/*
		读取车辆注册状态（保存）	√0	×	×	1-2 12
		读取TF卡状态（保存）	√0	×	×		11
		读取定位测试结果（保存）	√0	×	×		10
		读取无线通信1测试结果（保存） √0	×	×		9
		读取无线通信2测试结果（保存） √0	×	×		8
		读取左转向灯测试结果（保存）	√0	×	×		7
		读取右转向灯测试结果（保存）	√0	×	×		6
		读取刹车灯测试结果（保存） √0	×	×		5
		读取近光灯测试结果（保存） √0	×	×		4
		读取远光灯测试结果（保存） √0	×	×		3
		读取车速测试结果（保存）	√0	×	×		2
		读取CAN1通信测试结果（保存）	√0	×	×		1
		读取CAN2通信测试结果（保存）	√0	×	×		0
	*/

	/*高字节->低字节*/
	typedef struct
	{		
		unsigned char no_support2    	:   1;
		unsigned char commu_4g_status	:	1;	
		unsigned char gps_fixed			:	1;
		unsigned char no_support3		:	1;
		unsigned char reg_status		: 	1;
		unsigned char reserve1			:	3;

		unsigned char can2_status 		: 	1;
		unsigned char can1_status 		: 	1;
		unsigned char no_support1 		:	6;
	}terminal_info;

	terminal_info info;
	unsigned int length = 1;
	unsigned char status = 0;
	
	if (2 > len)
    {
        log_e(LOG_UDS, "get terminal info, len:%d", len);
        return UDS_INVALID_PARA;
    }

	memset(did, 0, 2);
	memset((unsigned char*)&info, 0, 2);

	if(dev_diag_get_can_status(CAN_BUS1) == 1)
	{
		info.can1_status = 1;
	}

	if(dev_diag_get_can_status(CAN_BUS2) == 1)
	{
		info.can2_status = 1;
	}
	
	if(dev_diag_get_4G_status() == 1)
	{
		info.commu_4g_status = 1;
	}

	if (GPS_FIX == gps_get_fix_status())
	{
		info.gps_fixed = 1;
	}
	#ifdef FOTON_AUTO_REG
	cfg_get_eol_para(EOL_CFG_ITEM_FOTON_REGSTAT, &status, &length);
	#else
	cfg_get_para(CFG_ITEM_FT_REGISTER, &status, &length);
	#endif

	if(status == 1)
	{
		info.reg_status = 1;
	}

	memcpy(did, (unsigned char*)&info, 2);

	log_i(LOG_UDS, "can2_status:%d, can1_status:%d, commu_4g_status:%d, gps_fixed:%d, reg_status:%d", 
		info.can2_status, info.can1_status, info.commu_4g_status, info.gps_fixed, info.reg_status);
	
	return 0;	
}

/*SET*/
int ft_uds_did_set_apn1_user(unsigned char *did, unsigned int len)
{
    log_e(LOG_UDS, "set apn1 user is not supported!");
    return 0;
}

int ft_uds_did_set_apn1_address(unsigned char *did, unsigned int len)
{
    log_e(LOG_UDS, "set apn1 address is not supported!");
    return 0;
}

int ft_uds_did_set_apn1_pass(unsigned char *did, unsigned int len)
{
    log_e(LOG_UDS, "set apn1 pwd is not supported!");
    return 0;
}

int ft_uds_did_set_apn2_user(unsigned char *did, unsigned int len)
{
    log_e(LOG_UDS, "set apn2 user is not supported!");
    return 0;
}

int ft_uds_did_set_apn2_address(unsigned char *did, unsigned int len)
{
    log_e(LOG_UDS, "set apn2 address is not supported!");
    return 0;
}

int ft_uds_did_set_apn2_pass(unsigned char *did, unsigned int len)
{
    log_e(LOG_UDS, "set apn1 pwd is not supported!");
    return 0;
}

int ft_uds_did_set_tsp_ip(unsigned char *did, unsigned int len)
{
    log_e(LOG_UDS, "set tsp ip is not supported!");
    return 0;
}

int ft_uds_did_set_http(unsigned char *did, unsigned int len)
{
    log_e(LOG_UDS, "set http is not supported!");
    return 0;
}

int ft_uds_did_set_tsp_ip_num(unsigned char *did, unsigned int len)
{
    log_e(LOG_UDS, "set tsp ip is not supported!");
    return 0;
}

int ft_uds_did_set_avn_sn(unsigned char *did, unsigned int len)
{
    if (16 > len)
    {
        log_e(LOG_UDS, "set vehicle type len error, len:%d", len);
        return UDS_INVALID_PARA;
    }

    return cfg_set_para(CFG_ITEM_FT_UDS_AVN_SERIAL_NUMBER, did, 16);
}

int ft_uds_did_set_vehicle_type(unsigned char *did, unsigned int len)
{
    int ret;

    if (1 > len)
    {
        log_e(LOG_UDS, "set vehicle type len error, len:%d", len);
        return UDS_INVALID_PARA;
    }


    ret = dbc_set_by_type(*did, 1);

    if (ret == 0)
    {
		#ifdef FOTON_AUTO_REG
		ret = cfg_set_eol_para(EOL_CFG_ITEM_FT_UDS_VEHICLE_TYPE, did, 1);
		#else
		ret = cfg_set_para(CFG_ITEM_FT_UDS_VEHICLE_TYPE, did, 1);
		#endif
    }
    else
    {
        log_e(LOG_UDS, "set vehicle type  failture type:0x%x", ret);
    }

    return ret;
}

