#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include "log_038.h"
#include "fota.h"
#include "fota_foton.h"
#include "fota_api.h"
#include "fota_log.h"

extern unsigned int fota_get_UDSclient_PhyID(void);
extern unsigned char fota_get_on_signal(void);

#define FOR_EACH_FOTABUS(bus, fota) \
    for (bus = (fota)->bus; bus->port && bus < (fota)->bus + FOTA_MAX_BUS; bus++)
#define FOR_EACH_BUSECU(ecu, bus) \
    for (ecu = (bus)->ecu; ecu->name[0] && ecu < (bus)->ecu + FOTA_MAX_ECU; ecu++)

static unsigned int check_base = 0;
static int check_size = 0;
extern int cgw_31flag;
extern int ft_uds_did_get_sw_version(unsigned char *did, unsigned int len);
extern int ft_uds_did_get_hw_version(unsigned char *did, unsigned int len);
extern int ft_uds_did_get_manufacturer_part_id(unsigned char *did, unsigned int len);
extern int ft_uds_did_get_ecu_supplier_code(unsigned char *did, unsigned int len);

int foton_erase(uint32_t base, int size,char select_ecu)
{
    uint8_t tmp[16];
    if(0 == select_ecu)
    {
	    tmp[0]  = 0xff;
	    tmp[1]  = 0;
	    tmp[2]  = 0x44;
	    tmp[3]  = base >> 24;
	    tmp[4]  = base >> 16;
	    tmp[5]  = base >> 8;
	    tmp[6]  = base;
	    tmp[7]  = size >> 24;
	    tmp[8]  = size >> 16;
	    tmp[9]  = size >> 8;
	    tmp[10] = size;
		if(cgw_31flag == 1)
		{
			if (fota_uds_request(0, 0x31, 0x01, tmp, 11, 60) != 0)
		    {
		        fota_error("erase flash(base=%08X, size=%d) fail", base, size);
		        return -1;
	    	}
		}
		else
		{
		    if (fota_uds_request(0, 0x31, 0x01, tmp, 11, 60) != 0 ||
		        fota_uds_result(tmp, sizeof(tmp)) != 3 || tmp[0] != 0xff || tmp[1] != 0 || tmp[2] != 0)
		    {
		        fota_error("erase flash(base=%08X, size=%d) fail", base, size);
		        return -1;
	    	}
		}
	}

    else
   	{
		tmp[0]	= 0xFF;
		tmp[1]	= 0x00;
		tmp[2]	= base >> 16;
		tmp[3]	= base >> 8;
		tmp[4]	= base;
		tmp[5]	= (base+size-1) >> 16;
		tmp[6]	= (base+size-1) >> 8;
		tmp[7]	= (base+size-1) ; 
        check_base = base;
		check_size = base+size-1;
		if (fota_uds_request(0, 0x31, 0x01, tmp, 8, 60) != 0 ||
			fota_uds_result(tmp, sizeof(tmp)) != 2 || tmp[0] != 0xff || tmp[1] != 0)
		{
			fota_error("erase flash(base=%08X, size=%d) fail", base, size);
			return -1;
		}
   	}
    return 0;
}

int foton_check0(char select_ecu)
{
    uint8_t tmp[16];

    return (fota_uds_request(0, 0x31, 0x01, (uint8_t*)"\xf0\x02", 2, 3) != 0 ||
        fota_uds_result(tmp, sizeof(tmp)) != 3 || 
        tmp[0] != 0xf0 || tmp[1] != 0x02 || tmp[2] != 0);
}

extern unsigned short check_sum_check;
int foton_check1(char select_ecu)
{
    uint8_t tmp[16];
    if(0 == select_ecu)
    {
    return (fota_uds_request(0, 0x31, 0x01, (uint8_t*)"\xf0\x01", 2, 3) != 0 ||
        fota_uds_result(tmp, sizeof(tmp)) != 3 || 
        tmp[0] != 0xf0 || tmp[1] != 0x01 || tmp[2] != 0);
    }
	else
	{
        tmp[0]	= 0xFF;
        tmp[1]	= 0x01;
        tmp[2]	= check_base >>16;
        tmp[3]	= check_base >>8;
	    tmp[4]	= check_base;
        tmp[5]	= check_size >>16;
	    tmp[6]	= check_size >>8;
	    tmp[7]	= check_size ;
	    tmp[8]	= check_sum_check>>8;
	    tmp[9]	= check_sum_check;
        return (fota_uds_request(0, 0x31, 0x01,tmp, 10, 3) != 0 ||
	          fota_uds_result(tmp, sizeof(tmp)) != 2 || 
	         tmp[0] != 0xff || tmp[1] != 0x01);
	}
}

int foton_check2(char select_ecu)
{
    uint8_t tmp[16];

    return (fota_uds_request(0, 0x31, 0x01, (uint8_t*)"\xff\x01", 2, 3) != 0 ||
        fota_uds_result(tmp, sizeof(tmp)) != 3 || 
        tmp[0] != 0xff || tmp[1] != 0x01 || tmp[2] != 0);
}


void test_security(void)
{
	uint8_t seed[128] = {0xF9,0x7C,0x3E,0x9F};
	int par[32]={0};
	uint8_t key[256];
	foton_security(seed,par,key,256,0x01);
	fota_info("test1sec111111111111");
}
int foton_security(uint8_t *seed, int *par, uint8_t *key, int keysz,char select_ecu)
{
    if (keysz < 4)
    {
        return -1;
    }
    
    key[0] = par[0] * seed[0] * seed[0] + 
             par[1] * seed[1] * seed[1] + 
             par[2] * seed[0] * seed[1];
    
    key[1] = par[0] * seed[0] + 
             par[1] * seed[1] + 
             par[3] * seed[0] * seed[1];
    
    key[2] = par[0] * seed[2] * seed[3] +
             par[1] * seed[3] * seed[3] +
             par[2] * seed[2] * seed[3];
    
    key[3] = par[0] * seed[2] * seed[3] + 
             par[1] * seed[3] + 
             par[3] * seed[2] * seed[3];

    fota_info("par  :%02X, %02X, %02X, %02X", par[0], par[1], par[2], par[3]);
    fota_info("seed :%02X, %02X, %02X, %02X", seed[0], seed[1], seed[2], seed[3]);
    fota_info("key  :%02X, %02X, %02X, %02X", key[0], key[1], key[2], key[3]);
    return 4;
}

int foton_ecuname(uint8_t *buff, int size, int did)
{
    int len;
    uint8_t did_bytes[2] = {0};

    did_bytes[0] = (did >> 8) & 0xFF;
    did_bytes[1] = did & 0xFF;

    if (fota_uds_request(0, 0x22, 0, did_bytes, 2, 5) != 0 ||
        (len = fota_uds_result(buff, size)) < 2 ||
        buff[0] != did_bytes[0] || buff[1] != did_bytes[1])
    {
        return -1;
    }

    memcpy(buff, buff + 2, len - 2);
    buff[len - 2] = 0;
    return len - 2;
}

int foton_partno(uint8_t *buff, int size, int did)
{
    int len;
    uint8_t did_bytes[2] = {0};

    did_bytes[0] = (did >> 8) & 0xFF;
    did_bytes[1] = did & 0xFF;

    if (fota_uds_request(0, 0x22, 0, did_bytes, 2, 5) != 0 ||
        (len = fota_uds_result(buff, size)) < 2 ||
        buff[0] != did_bytes[0] || buff[1] != did_bytes[1])
    {
        return -1;
    }

    memcpy(buff, buff + 2, len - 2);
    buff[len - 2] = 0;
    return len - 2;
}

int foton_supplier(uint8_t *buff, int size, int did)
{
    int len;
    uint8_t did_bytes[2] = {0};

    did_bytes[0] = (did >> 8) & 0xFF;
    did_bytes[1] = did & 0xFF;

    if (fota_uds_request(0, 0x22, 0, did_bytes, 2, 5) != 0 ||
        (len = fota_uds_result(buff, size)) < 2 ||
        buff[0] != did_bytes[0] || buff[1] != did_bytes[1])
    {
        return -1;
    }

    memcpy(buff, buff + 2, len - 2);
    buff[len - 2] = 0;
    return len - 2;
}

int foton_system_hwver(uint8_t *hwver, int size, int did)
{
    int len = 0;
    uint8_t buff[128] = {0};
    uint8_t did_bytes[2] = {0};

    did_bytes[0] = (did >> 8) & 0xFF;
    did_bytes[1] = did & 0xFF;

    unsigned int pid = fota_get_UDSclient_PhyID();
    if (pid == 0)
    {
        fota_error("get uds pid error");
        return -1;
    }

    if (fota_uds_request(0, 0x22, 0, did_bytes, 2, 5) != 0 ||
        (len = fota_uds_result(buff, size)) < 2 ||
        buff[0] != did_bytes[0] || buff[1] != did_bytes[1])
    {
        return -1;
    }

    memcpy(hwver, buff + 2, len - 2);
    hwver[len - 2] = 0;
    return len - 2;
}

int foton_vendor_hwver(uint8_t *hwver, int size, int did)
{
    int len = 0;
    uint8_t buff[128] = {0};
    uint8_t did_bytes[2] = {0};

    did_bytes[0] = (did >> 8) & 0xFF;
    did_bytes[1] = did & 0xFF;

    unsigned int pid = fota_get_UDSclient_PhyID();
    if (pid == 0)
    {
        fota_error("get uds pid error");
        return -1;
    }

    if (fota_uds_request(0, 0x22, 0, did_bytes, 2, 5) != 0 ||
        (len = fota_uds_result(buff, size)) < 2 ||
        buff[0] != did_bytes[0] || buff[1] != did_bytes[1])
    {
        return -1;
    }

    memcpy(hwver, buff + 2, len - 2);
    hwver[len - 2] = 0;
    return len - 2;
}

int foton_hwver(uint8_t *hwver, int size, int system_did, int vendor_did)
{
    uint8_t hwver1[64] = {0};
    uint8_t hwver2[64] = {0};
    foton_system_hwver(hwver1, sizeof(hwver1), system_did);
    foton_vendor_hwver(hwver2, sizeof(hwver2), vendor_did);
    int hwlen1 = strlen((const char *)hwver1);
    int hwlen2 = strlen((const char *)hwver2);
    int total_len = 0;

    if ((hwlen1 > 0 || hwlen2 > 0) && (hwlen1 + hwlen2 + 1 < size))
    {
        if (hwlen1 > 0)
        {
            memcpy(hwver, hwver1, hwlen1);
            total_len += hwlen1;
        }

        if (hwlen2 > 0)
        {
            hwver[total_len] = '*';
            total_len += 1;

            memcpy(hwver + total_len, hwver2, hwlen2);
            total_len += hwlen2;
        }
        hwver[total_len] = '\0';

        return total_len;
    }
    else
    {
        return -1;
    }
}

int foton_system_swver(uint8_t *swver, int size, int did)
{
    int len = 0;
    uint8_t buff[128] = {0};
    uint8_t did_bytes[2] = {0};

    did_bytes[0] = (did >> 8) & 0xFF;
    did_bytes[1] = did & 0xFF;

    unsigned int pid = fota_get_UDSclient_PhyID();
    if (pid == 0)
    {
        fota_error("get uds pid error");
        return -1;
    }

    if (fota_uds_request(0, 0x22, 0, did_bytes, 2, 5) != 0 ||
        (len = fota_uds_result(buff, size)) < 2 ||
        buff[0] != did_bytes[0] || buff[1] != did_bytes[1])
    {
        return -1;
    }

    memcpy(swver, buff + 2, len - 2);
    swver[len - 2] = 0;
    return len - 2;
}

int foton_vendor_swver(uint8_t *swver, int size, int did)
{
    int len = 0;
    uint8_t buff[128] = {0};
    uint8_t did_bytes[2] = {0};

    did_bytes[0] = (did >> 8) & 0xFF;
    did_bytes[1] = did & 0xFF;

    unsigned int pid = fota_get_UDSclient_PhyID();
    if (pid == 0)
    {
        fota_error("get uds pid error");
        return -1;
    }

    if (fota_uds_request(0, 0x22, 0, did_bytes, 2, 5) != 0 ||
        (len = fota_uds_result(buff, size)) < 2 ||
        buff[0] != did_bytes[0] || buff[1] != did_bytes[1])
    {
        return -1;
    }

    memcpy(swver, buff + 2, len - 2);
    swver[len - 2] = 0;
    return len - 2;
}

int foton_swver(uint8_t *swver, int size, int system_did, int vendor_did)
{
    uint8_t swver1[64] = {0};
    uint8_t swver2[64] = {0};
    foton_system_swver(swver1, sizeof(swver1), system_did);
    foton_vendor_swver(swver2, sizeof(swver2), vendor_did);
    int swlen1 = strlen((const char *)swver1);
    int swlen2 = strlen((const char *)swver2);
    int total_len = 0;

    if ((swlen1 > 0 || swlen2 > 0) && (swlen1 + swlen2 + 1 < size))
    {
        if (swlen1 > 0)
        {
            memcpy(swver, swver1, swlen1);
            total_len += swlen1;
        }

        if (swlen2 > 0)
        {
            swver[total_len] = '*';
            total_len += 1;

            memcpy(swver + total_len, swver2, swlen2);
            total_len += swlen2;
        }
        swver[total_len] = '\0';

        return total_len;
    }
    else
    {
        return -1;
    }
}

int foton_ver(uint8_t *ver, int size, uint8_t *ver1, uint8_t *ver2)
{
    int len1 = strlen((const char *)ver1);
    int len2 = strlen((const char *)ver2);
    int total_len = 0;

    if ((len1 > 0 || len2 > 0) && (len1 + len2 + 1 < size))
    {
        if (len1 > 0)
        {
            memcpy(ver, ver1, len1);
            total_len += len1;
        }

        if (len2 > 0)
        {
            ver[total_len] = '*';
            total_len += 1;

            memcpy(ver + total_len, ver2, len2);
            total_len += len2;
        }
        ver[total_len] = '\0';

        return total_len;
    }
    else
    {
        return -1;
    }
}

const char* foton_verstr(uint8_t *ver, int size)
{
    return (char*)ver;
}

#if 1


static pthread_mutex_t foton_ecu_m = PTHREAD_MUTEX_INITIALIZER;
static foton_ecu_info_t foton_ecu_i[FOTA_MAX_ECU];
static int foton_ecu_c = 0;


int foton_get_ecu_info(foton_ecu_info_t *inf, int max)
{
    int cnt = 0;
    
    pthread_mutex_lock(&foton_ecu_m);
    cnt = max > foton_ecu_c ? foton_ecu_c : max;
    memcpy(inf, foton_ecu_i, cnt * sizeof(foton_ecu_info_t));
    pthread_mutex_unlock(&foton_ecu_m);
    return cnt;
}

static int foton_ecu_name_proc(char *name, int len)
{
    int i;

    for (i = 0; i < len; i++)
    {
        if (name[i] < 0x21 || name[i] > 0x7E)
        {
            name[i] = 0;
            return 1;
        }
    }

    return 0;
}

static int fota_query_ecu_info(int (*func)(uint8_t *, int, int), uint8_t *buff, int size, int did, uint32_t pid, const char *info)
{
    int retry = 3;

    if (did == 0)
    {
        fota_error("UDS read did(%X) for ECU pid(0x%08X) error", did, pid);
        return -1;
    }

    for (; retry > 0; retry--)
    {
        if (func && func(buff, size, did) <= 0)
        {
            fota_error("UDS read ver for ECU pid(0x%08X) %s fail, retry: %d", pid, info, retry);
            if (retry)
                usleep(100 * 1000);
        }
        else
        {
            return 0;
        }
    }

    return -1;
}

int foton_update_ecu_info(void)
{
    int ecu_cnt;
    int ret = 0;
    foton_ecu_info_t ecu_inf[FOTA_MAX_ECU];
    item_info_t item_info[FOTA_MAX_ECU], *item;
    memset(ecu_inf, 0, sizeof(ecu_inf));
    memset(item_info, 0, sizeof(item_info));

    if ((ret = fota_load_fota_bus(item_info)))
    {
        fota_error("load fota BUS information fail");
        return ret;
    }

    if ((ret = fota_uds_rsrc_req(10)))
    {
        fota_error("uds resource req error, ret:%d", ret);
        return ret;
    }

    fota_info("start read ECUs ver for UDS");
    log_set_level_term_file(LOG_FOTA, LOG_DEBUG);

    for (ecu_cnt = 0, item = item_info;
         ecu_cnt < FOTA_MAX_ECU && item->port && item < item_info + FOTA_MAX_ECU;
         item++)
    {
        int res = 0;
        char ecu_name[32] = {0};
        char system_hwver[64] = {0};
        char vendor_hwver[64] = {0};
        char system_swver[64] = {0};
        char vendor_swver[64] = {0};
        foton_ecu_info_t *ecu_i = ecu_inf + ecu_cnt;

        if (fota_get_on_signal() == 0)
        {
            fota_error("vehi power is off, exit ecu ver qry!");
            ret = 0xA5;
            goto off_exit;
        }

        if (ecu_cnt >= FOTA_MAX_ECU)
        {
            break;
        }

        fota_info("UDS read ver for ECU pid(0x%08X) rid(0x%08X) fid(0x%08X) port(%d) start", item->pid, item->rid, item->fid, item->port);

        if (fota_uds_open(item->port - 1, item->fid, item->rid, item->pid, 0x00) != 0)
        {
            fota_error("open UDS for ECU pid(0x%08X) fail", item->pid);
            fota_uds_close();
            continue;
        }

        if (fota_uds_open_check())
        {
            fota_error("open UDS for ECU pid(0x%08X) fail. uds_client is null", item->pid);
            fota_uds_close();
            continue;
        }

        if (fota_query_ecu_info(foton_ecuname, (uint8_t *)ecu_name, sizeof(ecu_name), item->name_did, item->pid, "ecu_name"))
        {
            res |= 1 << 0;
        }

        if (fota_query_ecu_info(foton_partno, (uint8_t *)ecu_i->partno, sizeof(ecu_i->partno), item->partno_did, item->pid, "partno"))
        {
            res |= 1 << 1;
        }

        if ((res & 0x03) == 0x03)
        {
            fota_uds_close();
            fota_error("UDS read ver for ECU pid(0x%08X) fail, ecucnt:%d, res: %#X", item->pid, ecu_cnt, res);
            continue;
        }

        if (fota_query_ecu_info(foton_supplier, (uint8_t *)ecu_i->supplier, sizeof(ecu_i->supplier), item->supply_did, item->pid, "supplier"))
        {
            res |= 1 << 2;
        }

        if (fota_query_ecu_info(foton_system_hwver, (uint8_t *)system_hwver, sizeof(system_hwver), item->system_hw_did, item->pid, "hwver"))
        {
            res |= 1 << 3;
        }

        if (fota_query_ecu_info(foton_vendor_hwver, (uint8_t *)vendor_hwver, sizeof(vendor_hwver), item->vendor_hw_did, item->pid, "vendor hwver"))
        {
            res |= 1 << 4;
        }

        if (fota_query_ecu_info(foton_system_swver, (uint8_t *)system_swver, sizeof(system_swver), item->system_sw_did, item->pid, "swver"))
        {
            res |= 1 << 5;
        }

        if (fota_query_ecu_info(foton_vendor_swver, (uint8_t *)vendor_swver, sizeof(vendor_swver), item->vendor_sw_did, item->pid, "vendor swver"))
        {
            res |= 1 << 6;
        }

        // 主机厂软硬件版本号和系统开发商软硬件版本号中间需要用*号间隔
        foton_ver((uint8_t *)ecu_i->hwver, sizeof(ecu_i->hwver), (uint8_t *)system_hwver, (uint8_t *)vendor_hwver);
        foton_ver((uint8_t *)ecu_i->swver, sizeof(ecu_i->swver), (uint8_t *)system_swver, (uint8_t *)vendor_swver);

        fota_error("UDS read ver for ECU pid(0x%08X) succeed", item->pid);
        fota_uds_close();

        fota_info("UDS read name(%s) for ECU pid(0x%08X) succeed", ecu_name, item->pid);
        fota_info("%15s: %s", "name", ecu_name);
        fota_info("%15s: %s", "Partno", ecu_i->partno);
        fota_info("%15s: %s", "Supplier", ecu_i->supplier);
        fota_info("%15s: %s", "Hw version", ecu_i->hwver);
        fota_info("%15s: %s", "Sw version", ecu_i->swver);

        if (foton_ecu_name_proc(ecu_name, strlen(ecu_name)))
        {
            fota_info("UDS read name(%s) for ECU pid(0x%08X) succeed and process complete", ecu_name, item->pid);
        }
        strncpy(ecu_i->name, ecu_name, sizeof(ecu_i->name));
        ecu_i->name[sizeof(ecu_i->name) - 1] = 0;
        ecu_cnt++;
    }
    log_set_level_term_file(LOG_FOTA, LOG_INFO);

off_exit:
    fota_info("end read ECUs ver for UDS, ecn_cnt:%d", ecu_cnt);
    if (ecu_cnt > 0)
    {
        pthread_mutex_lock(&foton_ecu_m);
        foton_ecu_c = ecu_cnt;
        memcpy(foton_ecu_i, ecu_inf, ecu_cnt * sizeof(foton_ecu_info_t));
        pthread_mutex_unlock(&foton_ecu_m);
    }

    fota_uds_rsrc_rls();
    return ret;
}

int fota_get_tbox_info(void* info)
{
    int rst = 0;
    foton_ecu_info_t* ecu = (foton_ecu_info_t*)info;

    strcpy((char*)ecu->name, "TBOX");
    rst <<= (ft_uds_did_get_sw_version((uint8_t*)ecu->swver, sizeof(ecu->swver)) != 0)?1:0;
    rst <<= (ft_uds_did_get_hw_version((uint8_t*)ecu->hwver, sizeof(ecu->hwver)) != 0)?1:0;
    rst <<= (ft_uds_did_get_manufacturer_part_id((uint8_t*)ecu->partno, sizeof(ecu->partno)) != 0)?1:0;
    rst <<= (ft_uds_did_get_ecu_supplier_code((uint8_t*)ecu->supplier, sizeof(ecu->supplier)) != 0)?1:0;
    fota_info("Get tbox info rst %02X", rst);
    return rst&(1<<4)?rst:0;
}

int ecu_info_set(int argc, const char **argv)
{
    foton_ecu_info_t ecuinf;

    if (argc != 5)
    {
        shellprintf(" usage: ecuinfoset <name> <supplier> <partno> <swver> <hwver>\r\n");
        return -1;
    }

    shellprintf(" set ecu inf     name:%s\r\n", argv[0]);
    shellprintf(" set ecu inf supplier:%s\r\n", argv[1]);
    shellprintf(" set ecu inf   partno:%s\r\n", argv[2]);
    shellprintf(" set ecu inf    swver:%s\r\n", argv[3]);
    shellprintf(" set ecu inf    hwver:%s\r\n", argv[4]);

    snprintf(ecuinf.name, sizeof(ecuinf.name), "%s", argv[0]);
    snprintf(ecuinf.supplier, sizeof(ecuinf.supplier), "%s", argv[1]);
    snprintf(ecuinf.partno, sizeof(ecuinf.partno), "%s", argv[2]);
    snprintf(ecuinf.swver, sizeof(ecuinf.swver), "%s", argv[3]);
    snprintf(ecuinf.hwver, sizeof(ecuinf.hwver), "%s", argv[4]);

    pthread_mutex_lock(&foton_ecu_m);
    foton_ecu_c = 1;
    memcpy(foton_ecu_i, &ecuinf, 1 * sizeof(foton_ecu_info_t));
    pthread_mutex_unlock(&foton_ecu_m);

    return 0;
}

#endif
