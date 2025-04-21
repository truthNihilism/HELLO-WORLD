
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

#define FOR_EACH_FOTABUS(bus, fota) \
    for (bus = (fota)->bus; bus->port && bus < (fota)->bus + FOTA_MAX_BUS; bus++)
#define FOR_EACH_BUSECU(ecu, bus) \
    for (ecu = (bus)->ecu; ecu->name[0] && ecu < (bus)->ecu + FOTA_MAX_ECU; ecu++)

static unsigned int check_base = 0;
static int check_size = 0;
extern int cgw_31flag;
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




int foton_ecuname(uint8_t *buff, int size)
{
    int len;

    if (fota_uds_request(0, 0x22, 0, (uint8_t *)"\xf1\x97", 2, 5) != 0 ||
        (len = fota_uds_result(buff, size)) < 2 ||
        buff[0] != 0xf1 || buff[1] != 0x97)
    {
        return -1;
    }

    memcpy(buff, buff + 2, len - 2);
    buff[len - 2] = 0;
    return len - 2;
}

int foton_swver(uint8_t *buff, int size)
{
    int len;

    if (fota_get_UDSclient_PhyID() == 0x7E0)
    {
        if (fota_uds_request(0, 0x22, 0, (uint8_t *)"\xf1\x89", 2, 5) != 0 ||
            (len = fota_uds_result(buff, size)) < 2 ||
            buff[0] != 0xf1 || buff[1] != 0x89)
        {
            return -1;
        }
    }
    else
    {
        if (fota_uds_request(0, 0x22, 0, (uint8_t *)"\xf1\x95", 2, 5) != 0 ||
            (len = fota_uds_result(buff, size)) < 2 ||
            buff[0] != 0xf1 || buff[1] != 0x95)
        {
            return -1;
        }
    }

    memcpy(buff, buff + 2, len - 2);
    buff[len - 2] = 0;
    return len - 2;
}

int foton_hwver(uint8_t *buff, int size)
{
    int len;

    if (fota_get_UDSclient_PhyID() == 0x7E0)
    {
        if (fota_uds_request(0, 0x22, 0, (uint8_t *)"\xf1\x91", 2, 5) != 0 ||
            (len = fota_uds_result(buff, size)) < 2 ||
            buff[0] != 0xf1 || buff[1] != 0x91)
        {
            return -1;
        }
    }
    else
    {
        if (fota_uds_request(0, 0x22, 0, (uint8_t *)"\xf1\x93", 2, 5) != 0 ||
            (len = fota_uds_result(buff, size)) < 2 ||
            buff[0] != 0xf1 || buff[1] != 0x93)
        {
            return -1;
        }
    }

    memcpy(buff, buff + 2, len - 2);
    buff[len - 2] = 0;
    return len - 2;;
}


int foton_partno(uint8_t *buff, int size)
{
    int len;
    
    if (fota_uds_request(0, 0x22, 0, (uint8_t*)"\xf1\x87", 2, 5) != 0 ||
        (len = fota_uds_result(buff, size)) < 2 ||
        buff[0] != 0xf1 || buff[1] != 0x87)
    {
        return -1;
    }

    memcpy(buff, buff + 2, len - 2);
    buff[len - 2] = 0;
    return len - 2;;
}

int foton_supplier(uint8_t *buff, int size)
{
    int len;
    
    if (fota_uds_request(0, 0x22, 0, (uint8_t*)"\xf1\x8a", 2, 5) != 0 ||
        (len = fota_uds_result(buff, size)) < 2 ||
        buff[0] != 0xf1 || buff[1] != 0x8a)
    {
        return -1;
    }

    memcpy(buff, buff + 2, len - 2);
    buff[len - 2] = 0;
    return len - 2;;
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

void foton_update_ecu_info(void)
{
    bus_inf_t bus_inf[FOTA_MAX_BUS], *bus;
    foton_ecu_info_t ecu_inf[FOTA_MAX_ECU];
    int ecu_cnt;
    int res = 0;
    
    if (fota_load_bus(bus_inf) != 0)
    {
        fota_error("load BUS information fail");
        return;
    }

    if ((res = fota_uds_rsrc_req(10)))
    {
        fota_error("uds resource req error, res:%d", res);
        return;
    }
 
    fota_info("start read ECUs ver for UDS");
    log_set_level_term_file(LOG_FOTA, LOG_DEBUG);
    for (bus = bus_inf, ecu_cnt = 0;
         ecu_cnt < FOTA_MAX_ECU && bus->port && bus < bus_inf + FOTA_MAX_BUS; 
         bus++)
    {
        ecu_inf_t *ecu;
       // int baud = can_get_baud(bus->port - 1);

        //if (baud != bus->baud && can_set_baud(bus->port - 1, bus->baud) != 0)
        //{
        //    fota_info("can't set baud rate of bus %d", bus->port);
        //    continue;
        //}

        sleep(2);
        
        FOR_EACH_BUSECU(ecu, bus)
        {
            int ret[8] = {0};
            char ecu_name[32] = {0};
            foton_ecu_info_t *ecu_i = ecu_inf + ecu_cnt;
                
            if (ecu_cnt >= FOTA_MAX_ECU)
            {
                break;
            }

            fota_info("UDS read ver for ECU(%s) rid(0x%08X) pid(0x%08X) start", ecu->name, ecu->rid, ecu->pid);
            if (fota_uds_open(bus->port - 1, bus->fid, ecu->rid, ecu->pid) != 0)
            {
                fota_error("open UDS for ECU(%s) fail", ecu->name);
                fota_uds_close();
				//ecu_cnt++;
                continue;
            }

            if ((ret[0] = foton_swver((uint8_t*)ecu_i->swver, sizeof(ecu_i->swver)) <= 0) ||
                (ret[1] = foton_hwver((uint8_t*)ecu_i->hwver, sizeof(ecu_i->hwver)) <= 0) ||
                (ret[2] = foton_partno((uint8_t*)ecu_i->partno, sizeof(ecu_i->partno)) <= 0) ||
                (ret[3] = foton_supplier((uint8_t*)ecu_i->supplier, sizeof(ecu_i->supplier)) <= 0) ||
                (ret[4] = foton_ecuname((uint8_t*)ecu_name, sizeof(ecu_name))) <= 0)
            {
                fota_uds_close();
                fota_error("UDS read ver for ECU(%s) fail, ecucnt:%d", ecu->name, ecu_cnt);
                fota_error("ret[]:%d %d %d %d %d", ret[0], ret[1], ret[2], ret[3], ret[4]);
				//ecu_cnt++;
                continue;
            }
            else
            {
                fota_error("UDS read ver for ECU(%s) succeed", ecu->name);
            }

            if (ecu->pid == 0x7E0)
            {
                int len2 = 0;
                unsigned char buff2[64] = {0};
                if (fota_uds_request(0, 0x22, 0, (uint8_t *)"\xf1\x95", 2, 5) != 0 ||
                    (len2 = fota_uds_result((uint8_t *)buff2, sizeof(buff2))) < 2 ||
                    buff2[0] != 0xf1 || buff2[1] != 0x95)
                {
                    fota_error("developer software version number failed!");
                }
                else
                {
                    int swlen = strlen(ecu_i->swver);
                    ecu_i->swver[swlen++] = '*';
                    memcpy(ecu_i->swver + swlen, buff2 + 2, len2 - 2);
                    fota_info("developer software version number:%s", buff2 + 2);
                }
            }

            fota_uds_close();
            fota_info("UDS read name(%s) for ECU(%s) succeed", ecu_name, ecu->name);
            if (foton_ecu_name_proc(ecu_name, strlen(ecu_name)))
            {
                fota_info("UDS read name(%s) for ECU(%s) succeed and process complete", ecu_name, ecu->name);
            }
            strncpy(ecu_i->name, ecu_name, sizeof(ecu_i->name));
			ecu_i->name[sizeof(ecu_i->name) - 1] = 0;
			ecu_cnt++;	 
        }

        //can_set_baud(bus->port - 1, baud);
        sleep(2);
    }
    log_set_level_term_file(LOG_FOTA, LOG_INFO);
    fota_uds_rsrc_rls();
    fota_info("end read ECUs ver for UDS, ecn_cnt:%d", ecu_cnt);
    if (ecu_cnt > 0)
    {
        pthread_mutex_lock(&foton_ecu_m);
        foton_ecu_c = ecu_cnt;
        memcpy(foton_ecu_i, ecu_inf, ecu_cnt * sizeof(foton_ecu_info_t));
        pthread_mutex_unlock(&foton_ecu_m);
    }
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
