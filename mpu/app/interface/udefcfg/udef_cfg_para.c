#include "tbox_limit.h"
#include "log.h"
#include "udef_cfg_api.h"
#include "com_app_def.h"
#include "udef_cfg.h"
#include "udef_para_def.h"
#include "rds.h"
#include "../../base/dev/dev_mcu_cfg.h"
#include "cfg_api.h"


#define EOL_CFG_PARA_BUF_LEN      512
#define CLBT_CFG_PARA_BUF_LEN     512
#define EOL_CFG_MAX_REG_ITEM_NUM    (128)

#define EOL_CFG_MAX_PARA_LEN          (512)



typedef enum 
{
    udef_cfg_foton_eol          = 0,
    udef_cfg_foton_calibration,
} udef_cfg_foton_item;

typedef struct EOL_CFG_REG_ITEM
{
    EOL_CFG_PARA_ITEM_ID id;
    udef_on_changed onchanged;
} EOL_CFG_REG_ITEM;


typedef struct EOL_CFG_REG_TBL
{
    unsigned short used_num;
    EOL_CFG_REG_ITEM   eol_cfgtbl[EOL_CFG_MAX_REG_ITEM_NUM];
} EOL_CFG_REG_TBL;


static pthread_mutex_t eol_cfg_para_mutex;
static pthread_mutex_t eol_cfg_set_mutex;
static pthread_mutex_t clbt_cfg_para_mutex;
static pthread_mutex_t clbt_cfg_set_mutex;
static pthread_mutex_t eol_cfg_regtbl_mutex;

static bool eol_cfg_para_status = true;
static unsigned char eol_cfg_para_buf[EOL_CFG_PARA_BUF_LEN];
static unsigned char clbt_cfg_para_buf[CLBT_CFG_PARA_BUF_LEN];

static EOL_CFG_REG_TBL eol_cfg_regtbl;


#define CFG_PARA_LOCK()             pthread_mutex_lock(&eol_cfg_para_mutex)
#define CFG_PARA_UNLOCK()           pthread_mutex_unlock(&eol_cfg_para_mutex)

#define CFG_SET_EOL_LOCK()          pthread_mutex_lock(&eol_cfg_set_mutex)
#define CFG_SET_EOL_UNLOCK()        pthread_mutex_unlock(&eol_cfg_set_mutex)

#define CFG_PARA_CLBT_LOCK()        pthread_mutex_lock(&clbt_cfg_para_mutex)  
#define CFG_PARA_CLBT_UNLOCK()      pthread_mutex_unlock(&clbt_cfg_para_mutex)

#define CFG_SET_CLBT_LOCK()         pthread_mutex_lock(&clbt_cfg_set_mutex)
#define CFG_SET_CLBT_UNLOCK()       pthread_mutex_unlock(&clbt_cfg_set_mutex)
    
//CFG_ITEM_INFO  eol_cfg_table[];
int eol_cfg_init_para(void)
{
    int i, j;
    int offset = 0, size = 0;
    int ret;
    for (i = 0; i < sizeof(eol_cfg_table) / sizeof(CFG_ITEM_INFO); i++)
    {
        for (j = 0; j < CFG_PARA_MAX_MEMBER_CNT; j++)
        {
            if (eol_cfg_table[i].member[j].type != CFG_DATA_INVALID)
            {
                /* check each field in one cfg item  */
                ret = cfg_para_check(eol_cfg_table[i].member[j].type, eol_cfg_table[i].member[j].len);

                if (ret != 0)
                {
                    log_e(LOG_UDEFCFG, "EOL cfg_para_check cfg item(%u) member(%u) failed, type:%u, len:%u",
                          i, j, eol_cfg_table[i].member[j].type, eol_cfg_table[i].member[j].len);
                    return CFG_CHECK_CFG_TABLE_FAILED;
                }

                size = size + eol_cfg_table[i].member[j].len;
            }
            else
            {
                break;
            }
        }

        /* compute each para length and offset */
        eol_cfg_table[i].offset = offset;
        eol_cfg_table[i].len    = size;  /* cfg item length */
        offset = offset + size;
        size = 0;
    }

    if ((eol_cfg_table[i - 1].offset +  eol_cfg_table[i - 1].len) > EOL_CFG_PARA_BUF_LEN)
    {
        log_e(LOG_UDEFCFG, "EOL cfg para buf overflow, total len:%u",
              eol_cfg_table[i - 1].offset +  eol_cfg_table[i - 1].len);
        return CFG_PARA_OVERFLOW;
    }
    return 0;
}
int clbt_cfg_init_para(viod)
{
    int i, j;
    int offset = 0, size = 0;
    int ret;
    for (i = 0; i < sizeof(clbt_cfg_table) / sizeof(CFG_ITEM_INFO); i++)
    {
        for (j = 0; j < CFG_PARA_MAX_MEMBER_CNT; j++)
        {
            if (clbt_cfg_table[i].member[j].type != CFG_DATA_INVALID)
            {
                /* check each field in one cfg item  */
                ret = cfg_para_check(clbt_cfg_table[i].member[j].type, clbt_cfg_table[i].member[j].len);

                if (ret != 0)
                {
                    log_e(LOG_UDEFCFG, "EOL cfg_para_check cfg item(%u) member(%u) failed, type:%u, len:%u",
                          i, j, clbt_cfg_table[i].member[j].type, clbt_cfg_table[i].member[j].len);
                    return CFG_CHECK_CFG_TABLE_FAILED;
                }

                size = size + clbt_cfg_table[i].member[j].len;
            }
            else
            {
                break;
            }
        }

        /* compute each para length and offset */
        clbt_cfg_table[i].offset = offset;
        clbt_cfg_table[i].len    = size;  /* cfg item length */
        offset = offset + size;
        size = 0;
    }
    #if 0
    if ((clbt_cfg_table[i - 1].offset +  clbt_cfg_table[i - 1].len) > EOL_CFG_PARA_BUF_LEN)
    {
        log_e(LOG_UDEFCFG, "EOL cfg para buf overflow, total len:%u",
              clbt_cfg_table[i - 1].offset +  clbt_cfg_table[i - 1].len);
        return CFG_PARA_OVERFLOW;
    }
    #endif
    return 0;
}


int udef_cfg_init_para(void)
{
    int ret = 0;
    memset(eol_cfg_para_buf, 0, sizeof(eol_cfg_para_buf));
    memset(clbt_cfg_para_buf, 0 , sizeof(clbt_cfg_para_buf));
    pthread_mutex_init(&eol_cfg_para_mutex, NULL);
    pthread_mutex_init(&eol_cfg_set_mutex, NULL);

    pthread_mutex_init(&clbt_cfg_para_mutex,NULL);
    pthread_mutex_init(&clbt_cfg_set_mutex,NULL);
    
    ret |= eol_cfg_init_para();
    ret |= clbt_cfg_init_para();

    return ret;
}



/*********************************************
function:     eol_cfg_register
description:  register callback
input:        unsigned short id, cfg item id;
              on_changed onchanged, callback for setting;
output:       none
return:       0 indicates success;
              others indicates failed
*********************************************/
int eol_cfg_register(EOL_CFG_PARA_ITEM_ID id, udef_on_changed onchanged)

{
    /* the paramerter is invalid */
    if (NULL == onchanged)
    {
        log_e(LOG_UDEFCFG, "onchanged is NULL");
        return EOL_CFG_INVALID_PARAMETER;
    }

    pthread_mutex_lock(&eol_cfg_regtbl_mutex);

    if (eol_cfg_regtbl.used_num >= EOL_CFG_MAX_REG_ITEM_NUM)
    {
        pthread_mutex_unlock(&eol_cfg_regtbl_mutex);
        log_e(LOG_UDEFCFG, "eol cfg register table overflow");
        return EOL_CFG_TABLE_OVERFLOW;
    }

    eol_cfg_regtbl.eol_cfgtbl[eol_cfg_regtbl.used_num].id        = id;
    eol_cfg_regtbl.eol_cfgtbl[eol_cfg_regtbl.used_num].onchanged = onchanged;
    eol_cfg_regtbl.used_num++;
    pthread_mutex_unlock(&eol_cfg_regtbl_mutex);

    return 0;
}


/*********************************************
function:     eol_cfg_notify_changed
description:  notify the configuration is changed
input:        CFG_PARA_ITEM_ID id, cfg itme id
              const unsigned char *old_para, old para value
              unsigned int para_len, para length
output:       none
return:       none
*********************************************/
int eol_cfg_notify_changed(EOL_CFG_PARA_ITEM_ID id, unsigned char *old_para, unsigned int para_len)
{
    int j, ret;
    unsigned int new_para_len;
    static unsigned char newpara[EOL_CFG_MAX_PARA_LEN];

    for (j = 0; j < eol_cfg_regtbl.used_num; j++)
    {
        if (eol_cfg_regtbl.eol_cfgtbl[j].id == id)   /* find the process callback */
        {
            new_para_len = EOL_CFG_MAX_PARA_LEN;
            memset(newpara, 0, sizeof(newpara));
            ret = cfg_get_eol_para(id, newpara, &new_para_len);

            if ((ret != 0) || (new_para_len != para_len))
            {
                log_e(LOG_UDEFCFG, "cfg_get_eol_para failed, para_len:%u, new_para_len:%u,ret:0x%08x",
                      para_len, new_para_len, ret);
                return ret;
            }

            /* notify the data is changed */
            ret = eol_cfg_regtbl.eol_cfgtbl[j].onchanged(id, old_para, newpara, para_len);

            if (ret != 0)
            {
                log_e(LOG_UDEFCFG, "onchanged failed, ret:0x%08x", ret);
                continue;
            }
        }
    }

    return 0;
}



/*********************************************
function:     cfg_get_para
description:  get para value
input:        CFG_PARA_ITEM_ID id, cfg item id
              unsigned int *len, the data buf size
output:       unsigned int *len, the para length
return:       0 indicates success;
              others indicates failed
*********************************************/

int cfg_get_eol_para(EOL_CFG_PARA_ITEM_ID id, void *data, unsigned int *len)
{
#ifdef FUNC_CAR_38
    if ((id >= EOL_CFG_ITEM_ID_MAX) || (NULL == data) || (NULL == len))
    {
        log_e(LOG_UDEFCFG, "invalid parameter");
        return CFG_INVALID_PARAMETER;
    }

    if (*len < eol_cfg_table[id].len)
    {
        log_e(LOG_UDEFCFG, "invalid length:%u,%u,id=%u", *len, eol_cfg_table[id].len, id);
        return CFG_INVALID_PARAMETER;
    }

    *len = eol_cfg_table[id].len;

    CFG_PARA_LOCK();
    memcpy(data, eol_cfg_para_buf + eol_cfg_table[id].offset, *len);
    CFG_PARA_UNLOCK();
#endif
    return 0;
}

int cfg_get_clbt_para(CLBT_CFG_PARA_ITEM_ID id, void *data, unsigned int *len)
{
#ifdef FUNC_CAR_38
    if ((id >= CLBT_CFG_ITEM_ID_MAX) || (NULL == data) || (NULL == len))
    {
        log_e(LOG_UDEFCFG, "invalid parameter");
        return CFG_INVALID_PARAMETER;
    }

    if (*len < clbt_cfg_table[id].len)
    {
        log_e(LOG_UDEFCFG, "invalid length:%u,%u,id=%u", *len, clbt_cfg_table[id].len, id);
        return CFG_INVALID_PARAMETER;
    }

    *len = clbt_cfg_table[id].len;

    CFG_PARA_CLBT_LOCK();
    memcpy(data, clbt_cfg_para_buf + clbt_cfg_table[id].offset, *len);
    CFG_PARA_CLBT_UNLOCK();
#endif
    return 0;
}



/*********************************************
function:     cfg_set_para_im
description:  set para value immediatly
input:        none
output:       none
return:       0 indicates success;
              -1 indicates failed
*********************************************/
int cfg_set_eol_para_im(EOL_CFG_PARA_ITEM_ID id, unsigned char *data, unsigned int len)
{
    if ((id >= EOL_CFG_ITEM_ID_MAX) || (NULL == data))
    {
        log_e(LOG_UDEFCFG, "invalid parameter");
        return CFG_INVALID_PARAMETER;
    }

    if (len != eol_cfg_table[id].len)
    {
        log_e(LOG_UDEFCFG, "invalid length,id:%u,%u,%u", id, len, eol_cfg_table[id].len);
        return CFG_INVALID_PARAMETER;
    }
    
    CFG_PARA_LOCK();
    memcpy(eol_cfg_para_buf + eol_cfg_table[id].offset, data, len);
    CFG_PARA_UNLOCK();
    
    return 0;
}


/*********************************************
function:     cfg_set_para_im
description:  set para value immediatly
input:        none
output:       none
return:       0 indicates success;
              -1 indicates failed
*********************************************/
int cfg_set_clbt_para_im(CLBT_CFG_PARA_ITEM_ID id, unsigned char *data, unsigned int len)
{
    if ((id >= CLBT_CFG_ITEM_ID_MAX) || (NULL == data))
    {
        log_e(LOG_UDEFCFG, "invalid parameter");
        return CFG_INVALID_PARAMETER;
    }

    if (len != clbt_cfg_table[id].len)
    {
        log_e(LOG_UDEFCFG, "invalid length,id:%u,%u,%u", id, len, clbt_cfg_table[id].len);
        return CFG_INVALID_PARAMETER;
    }
    
    CFG_PARA_CLBT_LOCK();
    memcpy(clbt_cfg_para_buf + clbt_cfg_table[id].offset, data, len);
    CFG_PARA_CLBT_UNLOCK();
    
    return 0;
}


/*********************************************
function:     cfg_save_para
description:  save para value
input:        none
output:       none
return:       0 indicates success;
              others indicates failed
*********************************************/
int udef_cfg_save_para(udef_cfg_foton_item item)
{
    int ret = 0;
    switch (item)
    {
        case udef_cfg_foton_eol:
            CFG_PARA_LOCK();
            ret = rds_update_once(RDS_FOTON_EOLBACK, (unsigned char *)&eol_cfg_para_buf, sizeof(eol_cfg_para_buf));
            CFG_PARA_UNLOCK();
            break;
        case udef_cfg_foton_calibration:
            CFG_PARA_CLBT_LOCK();
            ret = rds_update_once(RDS_FOTON_CALIBRATION, (unsigned char *)&clbt_cfg_para_buf, sizeof(clbt_cfg_para_buf));
            CFG_PARA_CLBT_UNLOCK();
            break;
        default:
            break;
    }
    
    return ret;
}

int eol_cfg_set_by_id(EOL_CFG_PARA_ITEM_ID id, void *data, unsigned int len, unsigned char silent)
{
#ifdef FUNC_CAR_38
    int ret;
    unsigned int paralen;
    static unsigned char oldpara[CFG_MAX_PARA_LEN];

    if (id >= EOL_CFG_ITEM_ID_MAX)
    {
        log_e(LOG_UDEFCFG, "invalid id, id:%u", id);
        return CFG_INVALID_PARAMETER;
    }

    CFG_SET_EOL_LOCK();
    
    /* update configuration */
    memset(oldpara, 0, sizeof(oldpara));
    paralen = CFG_MAX_PARA_LEN;
    ret = cfg_get_eol_para(id, oldpara, &paralen);

    if ((ret != 0) || (paralen != len))
    {
        CFG_SET_EOL_UNLOCK();
        log_e(LOG_UDEFCFG, "req len is invalid, reqlen:%u, paralen:%u", len, paralen);
        return CFG_INVALID_PARAMETER;
    }

    ret = cfg_set_eol_para_im(id, data, len);

    if (ret != 0)
    {
        CFG_SET_EOL_UNLOCK();
        log_e(LOG_CFG, "cfg_set_para_im failed, id:0x%04x", id);
        return CFG_TABLE_UPDATE_PARA_FAILED;
    }

    if (!silent)
    {
        /* save it into flash or eMMC */
        udef_cfg_save_para(udef_cfg_foton_eol);
		eol_cfg_notify_changed(id, oldpara, len);
    }

    CFG_SET_EOL_UNLOCK();
#endif
    return 0;
}

#ifdef FUNC_CAR_38
int clbt_cfg_set_by_id(CLBT_CFG_PARA_ITEM_ID id, void *data, unsigned int len, unsigned char silent)
{
    int ret;
    unsigned int paralen;
    static unsigned char oldpara[CFG_MAX_PARA_LEN];

    if (id >= CLBT_CFG_ITEM_ID_MAX)
    {
        log_e(LOG_UDEFCFG, "invalid id, id:%u", id);
        return CFG_INVALID_PARAMETER;
    }

    CFG_SET_CLBT_LOCK();
    
    /* update configuration */
    memset(oldpara, 0, sizeof(oldpara));
    paralen = CFG_MAX_PARA_LEN;
    ret = cfg_get_clbt_para(id, oldpara, &paralen);

    if ((ret != 0) || (paralen != len))
    {
        CFG_SET_CLBT_UNLOCK();
        log_e(LOG_UDEFCFG, "req len is invalid, reqlen:%u, paralen:%u", len, paralen);
        return CFG_INVALID_PARAMETER;
    }

    ret = cfg_set_clbt_para_im(id, data, len);

    if (ret != 0)
    {
        CFG_SET_CLBT_UNLOCK();
        log_e(LOG_CFG, "cfg_set_para_im failed, id:0x%04x", id);
        return CFG_TABLE_UPDATE_PARA_FAILED;
    }

    if (!silent)
    {
        /* save it into flash or eMMC */
        udef_cfg_save_para(udef_cfg_foton_calibration);
    }

    CFG_SET_CLBT_UNLOCK();

    return 0;
}
#endif

int eol_cfg_set_default_para(CFG_SET_TYPE type)
{
    char ft_part_num[14];
    memset(ft_part_num, 0, sizeof(ft_part_num));
	strcpy(ft_part_num, HIGH_MODEL_CODE);
    eol_cfg_set_by_id(EOL_CFG_ITEM_PART_NUM, ft_part_num, sizeof(ft_part_num), type);
    
    unsigned char regstate = 0;
    eol_cfg_set_by_id(EOL_CFG_ITEM_FOTON_REGSTAT, &regstate, sizeof(regstate), type);

	unsigned char temp = 0xff;
	eol_cfg_set_by_id(EOL_CFG_ITEM_FT_UDS_VEHICLE_TYPE, &temp, sizeof(regstate), type);
	
	char model_num[10];
	memset(model_num, 0, sizeof(model_num));
	strcpy(model_num, MODEL_NUM);
	eol_cfg_set_by_id(EOL_CFG_ITEM_FT_DEV_TYPE, model_num, sizeof(model_num), type);

	unsigned char brand = 0;
	eol_cfg_set_by_id(EOL_CFG_ITEM_FT_PORT, &brand, sizeof(brand), type);
		 
	char vin[18];
	memcpy(vin, VIN_DEFAUTL, 18);
	
	eol_cfg_set_by_id(EOL_CFG_ITEM_FOTON_VIN, &vin, 18, type);
	
	char supplier_code[5];
    memcpy(supplier_code, SUPPLIER_CODE, 5);
    eol_cfg_set_by_id(EOL_CFG_ITEM_SUPPLIER_CODE, &supplier_code, 5, type);

    char ft_plat_code[FT_PTF_CONFIG_WORD_LENGTH];
    memset( ft_plat_code , 0 , FT_PTF_CONFIG_WORD_LENGTH);
    eol_cfg_set_by_id(EOL_CFG_ITEM_PLATFORM_CAHR, &ft_plat_code, FT_PTF_CONFIG_WORD_LENGTH, type);

    return 0;
}

int clbt_cfg_set_default_para(CFG_SET_TYPE type)
{
    return 0;
}

int eol_cfg_restore_para(void)
{
    unsigned int len = 0;
    char ver[COM_APP_VER_LEN];
    int ret;

    len = sizeof(eol_cfg_para_buf);

    CFG_PARA_LOCK();
    ret = rds_get(RDS_FOTON_EOLBACK, eol_cfg_para_buf, &len, ver);
    CFG_PARA_UNLOCK();

    if (ret != 0)
    {
        /* file is not exist, set default data */
        eol_cfg_set_default_para(CFG_SET_SILENT);
        udef_cfg_save_para(udef_cfg_foton_eol);
        eol_cfg_para_status = false;
    }
    else
    {
        log_o(LOG_UDEFCFG, "cfg data ver:%s", ver);
    }
    return 0;
}


int clbt_cfg_restore_para(void)
{
    unsigned int len = 0;
    char ver[COM_APP_VER_LEN];
    int ret;

    len = sizeof(clbt_cfg_para_buf);

    CFG_PARA_CLBT_LOCK();
    ret = rds_get(RDS_FOTON_CALIBRATION, clbt_cfg_para_buf, &len, ver);
    CFG_PARA_CLBT_UNLOCK();

    if (ret != 0)
    {
        /* file is not exist, set default data */
        clbt_cfg_set_default_para(CFG_SET_SILENT);
        
        udef_cfg_save_para(udef_cfg_foton_calibration);
        eol_cfg_para_status = false;
    }
    else
    {
        log_o(LOG_UDEFCFG, "cfg data ver:%s", ver);
    }
    return 0;
}


int cfg_set_eol_para(EOL_CFG_PARA_ITEM_ID id, void *data, unsigned int len)
{
#ifdef FUNC_CAR_38
    return eol_cfg_set_by_id(id, data, len, CFG_SET_UNSILENT);
#else
    return 0;
#endif
}

int cfg_set_clbt_para(CLBT_CFG_PARA_ITEM_ID id, void *data, unsigned int len)
{
#ifdef FUNC_CAR_38
    return clbt_cfg_set_by_id(id, data, len, CFG_SET_UNSILENT);
#else
    return 0;
#endif
}


/************************************************************
function:     cfg_dump_para
description:  dump all para
input:        unsigned int argc, para count;
              unsigned char **argv, para value
output:       none
return:       0 indicates success;
              others indicates failed;
***********************************************************/

int clbt_cfg_dump_para(void )
{
    int i, j, k;
    unsigned char *para, *array_para;
    
    shellprintf(" -------------------------foton calibration data--------------------------------\r\n");
    for (i = 0; i < sizeof(clbt_cfg_table)/ sizeof(CFG_ITEM_INFO); i++)
    {
        /* dump cfg item id with index i */
        para = clbt_cfg_para_buf + clbt_cfg_table[i].offset;
        
        for (j = 0; j < CFG_PARA_MAX_MEMBER_CNT; j++)
        {
            if (CFG_DATA_INVALID == clbt_cfg_table[i].member[j].type)
            {
                break;
            }

            /* dump all para */
            switch (clbt_cfg_table[i].member[j].type)
            {
                case CFG_DATA_UCHAR:
                    shellprintf(" %-32s : %u\r\n", clbt_cfg_table[i].member[j].name, *para);
                    break;

                case CFG_DATA_USHORT:
                    shellprintf(" %-32s : %u\r\n", clbt_cfg_table[i].member[j].name, *((unsigned short *)para));
                    break;

                case CFG_DATA_UINT:
                    shellprintf(" %-32s : %u\r\n", clbt_cfg_table[i].member[j].name, *((unsigned int *)para));
                    break;

                case CFG_DATA_STRING:
					if((strcmp("BCM_TBOX_ID_KEY", clbt_cfg_table[i].member[j].name) == 0) ||
						(strcmp("FTTSP TUKEY", clbt_cfg_table[i].member[j].name) == 0))
					{
						shellprintf(" %-32s :", clbt_cfg_table[i].member[j].name);
						array_para = para; 
						for(k = 0; k < clbt_cfg_table[i].member[j].len; k++)
						{	
							shellprintf(" %02X",*(char *)array_para);
							array_para++;
						}
						shellprintf("\r\n");					
					}else
					{
						 shellprintf(" %-32s : %.*s\r\n",
                                clbt_cfg_table[i].member[j].name, clbt_cfg_table[i].member[j].len, (char *)para);
					}  
                    break;

                case CFG_DATA_DOUBLE:
                    shellprintf(" %-32s : %f\r\n", clbt_cfg_table[i].member[j].name, *((double *)para));
                    break;

                default:
                    shellprintf(" unknow type\r\n");
                    shellprintf(" --------------------------------dataover--------------------------------\r\n");
                    return  CFG_INVALID_DATA;
                    break;
            }

            para = para + clbt_cfg_table[i].member[j].len;
        }
    }
    
    shellprintf(" --------------------------------dataover--------------------------------\r\n");
    return 0;
}
int eol_cfg_dump_para(void )
{
    int i, j, k;
    unsigned char *para, *array_para;
    
    shellprintf(" --------------------------------foton eol data--------------------------------\r\n");
    for (i = 0; i < sizeof(eol_cfg_table) / sizeof(CFG_ITEM_INFO); i++)
    {
        /* dump cfg item id with index i */
        para = eol_cfg_para_buf + eol_cfg_table[i].offset;

        for (j = 0; j < CFG_PARA_MAX_MEMBER_CNT; j++)
        {
            if (CFG_DATA_INVALID == eol_cfg_table[i].member[j].type)
            {
                break;
            }

            /* dump all para */
            switch (eol_cfg_table[i].member[j].type)
            {
                case CFG_DATA_UCHAR:
                    shellprintf(" %-32s : %u\r\n", eol_cfg_table[i].member[j].name, *para);
                    break;

                case CFG_DATA_USHORT:
                    shellprintf(" %-32s : %u\r\n", eol_cfg_table[i].member[j].name, *((unsigned short *)para));
                    break;

                case CFG_DATA_UINT:
                    shellprintf(" %-32s : %u\r\n", eol_cfg_table[i].member[j].name, *((unsigned int *)para));
                    break;

                case CFG_DATA_STRING:
					if((strcmp("BCM_TBOX_ID_KEY", eol_cfg_table[i].member[j].name) == 0) ||
						(strcmp("FTTSP TUKEY", eol_cfg_table[i].member[j].name) == 0) ||
						(strcmp("Platform char", eol_cfg_table[i].member[j].name) == 0))
					{
						shellprintf(" %-32s :", eol_cfg_table[i].member[j].name);
						array_para = para; 
						for(k = 0; k < eol_cfg_table[i].member[j].len; k++)
						{	
							shellprintf(" %02X",*(char *)array_para);
							array_para++;
						}
						shellprintf("\r\n");					
					}else
					{
						 shellprintf(" %-32s : %.*s\r\n",
                                eol_cfg_table[i].member[j].name, eol_cfg_table[i].member[j].len, (char *)para);
					}  
                    break;

                case CFG_DATA_DOUBLE:
                    shellprintf(" %-32s : %f\r\n", eol_cfg_table[i].member[j].name, *((double *)para));
                    break;

                default:
                    shellprintf(" unknow type\r\n");
                    shellprintf(" --------------------------------dataover--------------------------------\r\n");
                    return  CFG_INVALID_DATA;
                    break;
            }

            para = para + eol_cfg_table[i].member[j].len;
        }
    }

    shellprintf(" --------------------------------dataover--------------------------------\r\n");
    return 0;
}

static int udef_cfg_dump_para(int argc, const char **argv)

{
    eol_cfg_dump_para();
    clbt_cfg_dump_para();
    return 0;
}

static int udef_cfg_para_back(int argc,const char **argv)
{
    int ret;
    ret = rds_bak_udef_para();
    if (ret)
    {
        shellprintf("save eol and calibration paramater fail\r\n");
    }
    else
    {
        shellprintf("save eol and calibration paramater successful\r\n");
    }
    return 0;
}

/****************************************************************
function:     cfg_init
description:  initiaze configuration manager module main function
input:        none
output:       none
return:       0 indicates success;
              others indicates failed
****************************************************************/
int udef_cfg_init(INIT_PHASE phase)
{
    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            udef_cfg_init_para();
            break;

        case INIT_PHASE_RESTORE:
            eol_cfg_restore_para();
            clbt_cfg_restore_para();
            break;

        case INIT_PHASE_OUTSIDE:
            shell_cmd_register("dumpcfgu",    udef_cfg_dump_para,   "dump user define configuration");
            shell_cmd_register("ucfgbak",     udef_cfg_para_back,   "user define config parameter back");
            //shell_cmd_register("ucfgrestor",  udef_cfg_para_restor, "user define config parameter restor");
            break;

        default:
            break;
    }

    return 0;
}




