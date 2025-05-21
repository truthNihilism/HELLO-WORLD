#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/times.h>
#include "uds.h"
#include "log.h"
#include "fota.h"
//#include "uds_client.h"
#include "../support/protocol_038.h"
#include "uds_request.h"
#include "fota_log.h"
#include "init.h"
#include "fota_api.h"
#include "fota_upgst_dat.h"

#define FOTA_UDS_TIMEOUT    3

enum
{
    UDS_STATE_IDLE,    
    UDS_STATE_OPEN,
    UDS_STATE_WAIT_OPEN,
    UDS_STATE_WAIT_SERV,
};

typedef struct
{
    int req_type;
    int sid;
    int sub;
    
} fota_uds_t;

static pthread_mutex_t uds_mutex = PTHREAD_MUTEX_INITIALIZER; 
static pthread_cond_t  uds_cond1 = PTHREAD_COND_INITIALIZER; 
static pthread_cond_t  uds_cond2 = PTHREAD_COND_INITIALIZER;  
static uint8_t uds_data[512];
static int     uds_size, uds_code, blk_cnt;

static int uds_state;
static int uds_srv_id;
static int uds_sub_fun;
static int uds_req_id;
static UDS_T *uds_client;

int fota_uds_rsrc_req(int tmo)
{
    int32_t req_uds_cli = -1;
    uint64_t tick = tm_get_systick();

    while (req_uds_cli && (tm_get_systick() < (tick + tmo * 1000)))
    {
        if (uds_cli_rsrc_is_idle())
        {
            req_uds_cli = uds_cli_rsrc_req(UDS_CLI_REQ_FOTA);
        }
        else
        {
            usleep(100 * 1000);
        }
    }

    return req_uds_cli;
}

int fota_uds_rsrc_rls(void)
{
    return uds_cli_rsrc_rls(UDS_CLI_REQ_FOTA);
}

static void fota_uds_callback(UDS_T *uds, int msg_id, int can_id, uint8_t *data, int len)
{
    int next = uds_state, sid;

    pthread_mutex_lock(&uds_mutex);

    //printf("uds state: %d\n", uds_state);
    
    switch (msg_id)
    {
        case -1:
            switch (uds_state)
            {
                case UDS_STATE_WAIT_SERV:
                    if (uds_req_id == uds->can_id_fun || (uds_sub_fun & 0x80))
                    {
                        uds_code = 0;
                        uds_size = 0;
                    }
                    else
                    {
                        uds_code = -1;
                    }
                    next = UDS_STATE_OPEN;
                    break;
                case UDS_STATE_WAIT_OPEN:                    
                    uds_code = -1;
                    next = UDS_STATE_IDLE;
                default:
                    break;
            }
            break;
        case MSG_ID_UDS_C_ACK:
            if (uds_state == UDS_STATE_WAIT_OPEN)
            {
                uds_code = 0;
                uds_size = 0;
                uds_client = uds;
                next = UDS_STATE_OPEN;
            }
            break;
        case MSG_ID_UDS_IND:            
            sid = data[0] == SID_NegativeResponse ? data[1] : data[0] - POS_RESPOND_SID_MASK;
            
            if (uds_state == UDS_STATE_WAIT_SERV && uds_srv_id == sid)
            {
                if (data[0] == SID_NegativeResponse)
                {
                    uds_code = data[2];
                    uds_size = 0;
                    next = UDS_STATE_OPEN;
                }
                else if (uds_req_id != uds->can_id_fun && uds->can_id_res == can_id)
                {
                    if (uds_sub_fun && uds_sub_fun == data[1])
                    {
                        uds_size = len - 2;
                        memcpy(uds_data, data + 2, len - 2);
                        uds_code = 0;
                        next = UDS_STATE_OPEN;
                    }
                    else if (!uds_sub_fun)
                    {
                        uds_size = len - 1;
                        memcpy(uds_data, data + 1, len - 1);
                        uds_code = 0;
                        next = UDS_STATE_OPEN;
                    }
                }
            }
        default:
            break;
    }

    if (next != uds_state)
    {
        if (data && len > 0)
        {
            if (fota_log_lvl_is_en(LOG_DEBUG, NULL))
                fota_dump("UDS RESPONSE", data, len, 0);
        }
        
        uds_state = next;
        //printf("wakeup, %llu\n", tm_get_systick());
        pthread_cond_signal(&uds_cond1);
        pthread_cond_wait(&uds_cond2, &uds_mutex);        
    }

    pthread_mutex_unlock(&uds_mutex);
}
extern int uds_set_client_ex(int port, int pid, int fid, int rid, uint8_t FillValue, void *cb);
extern int uds_clr_client(void);

int fota_uds_open(int port, uint32_t fid, uint32_t rid, uint32_t pid, uint8_t FillValue)
{
    struct timespec time;
    int res;
    
    if (uds_state != UDS_STATE_IDLE)
    {        
        fota_error("UDS is already opened");
        return -1;
    }

    memset(&time, 0, sizeof(time));
    clock_gettime(CLOCK_REALTIME, &time);
    time.tv_sec += FOTA_UDS_TIMEOUT;
    
    pthread_mutex_lock(&uds_mutex);
    
    pid = 0x7FF < pid ? (pid | 0x80000000) : pid;
    rid = 0x7FF < rid ? (rid | 0x80000000) : rid;
    fid = 0x7FF < fid ? (fid | 0x80000000) : fid;
    if (uds_set_client_ex(port, pid ,fid, rid, FillValue, fota_uds_callback) != 0)
    {
        fota_error("open UDS client failed");
        pthread_mutex_unlock(&uds_mutex);
        return -1;
    }

    uds_state = UDS_STATE_WAIT_OPEN;
    res = pthread_cond_timedwait(&uds_cond1, &uds_mutex, &time);
    pthread_cond_signal(&uds_cond2);
    
    if (res)
    {
        fota_error("wait for openning UDS error: %s", strerror(res));
        uds_clr_client();
        uds_state = UDS_STATE_IDLE;
        pthread_mutex_unlock(&uds_mutex);
        return -1;
    }

    fota_info("UDS open ok");
    pthread_mutex_unlock(&uds_mutex);
    return 0;
}

int fota_uds_open_check(void)
{
    return uds_client == NULL ? 1 : 0;
}

extern void uds_hold_client(int en);
extern int uds_clr_client(void);

void fota_uds_close(void)
{
    if (uds_state == UDS_STATE_IDLE)
    {
        fota_info("UDS is already closed");
        return;
    }

    uds_state = UDS_STATE_IDLE;
    uds_hold_client(0);
    uds_clr_client();
}

extern int cgw_31flag;
extern unsigned char fota_ecu_uds_err_code;

int set_error_code(uint8_t *data,unsigned char *buff)
{
	int i = 0;
	for(;i < 4;i++)
	{
		if(data[i]=='\0')
		{
			for(;i<4;i++)
			{
				buff[i] = 0x00;
			}
		}
		else
		{
			buff[i] = data[i];
		}
	}
	return 0;
}



int fota_uds_request(int bc, int sid, int sub, uint8_t *data, int len, int timeout)
{
    struct timespec time;
    int res, tmplen = len;
    static uint8_t tmp[2048];

    if (uds_state != UDS_STATE_OPEN)
    {
        fota_info("UDS is busy or not opened");
        return -1;
    }

    if (len + 2 > 1027)
    {
        fota_info("data is too long");
        return -1;
    }

    tmp[0] = sid;
    if (sub)
    {
        tmp[1] = sub;
        memcpy(tmp + 2, data, len);
        len += 2;
    }
    else
    {
        memcpy(tmp + 1, data, len);
        len += 1;
    }
    
    memset(&time, 0, sizeof(time));
    clock_gettime(CLOCK_REALTIME, &time);
    time.tv_sec += 2;
    
    pthread_mutex_lock(&uds_mutex);

    uds_srv_id  = sid;
    uds_sub_fun = sub;
    uds_req_id  = bc ? uds_client->can_id_fun : uds_client->can_id_phy;

    if (uds_data_request(uds_client, MSG_ID_UDS_REQ, uds_req_id, tmp, len) != 0)
    {        
        fota_error("UDS request(%s, sid=%02X, sub=%04X) fail", 
            bc ? "function" : "physical", sid, sub);
        pthread_mutex_unlock(&uds_mutex);
        return -1;
    }

    if (fota_log_lvl_is_en(LOG_DEBUG, NULL))
        fota_dump("UDS REQUEST", tmp, len < 20 ? len : 20, 1);
retry:
    //printf("request, %llu\n", tm_get_systick());
    uds_state = UDS_STATE_WAIT_SERV;
    res = pthread_cond_timedwait(&uds_cond1, &uds_mutex, &time);
    pthread_cond_signal(&uds_cond2);
    
    if (res)
    {
        uds_state = UDS_STATE_OPEN;
        if (res == ETIMEDOUT && uds_req_id == uds_client->can_id_fun)
        {
            uds_code = 0;
            uds_size = 0;
        }
        else
        {
            //printf("error, %llu\n", tm_get_systick());
            fota_error("wait for UDS request(%s, sid=%02X, sub=%04X) error: %s", 
                bc ? "function" : "physical", sid, sub, strerror(res));
            if (fota_ecu_uds_err_code == 1)
            {
                uint8_t errcode[8];
                memset(errcode, 0xFF, sizeof(errcode));
                errcode[0] = sid;
                errcode[1] = 0x02;
                errcode[2] = 0x41;
                if (sub)
                {
                    errcode[3] = sub;
                }
                if (data)
                {
                    if (sub)
                    {
                        memcpy(errcode + 4, data, tmplen > 3 ? 3 : tmplen);
                    }
                    else
                    {
                        memcpy(errcode + 3, data, tmplen > 4 ? 4 : tmplen);
                    }
                }
                // fota_upgst_errcode_reset();
                errcode[6] = uds_code & 0xFF;
                fota_upgst_errcode_set(errcode);
                fota_error("error code uds:%#x %#x %#x %#x %#x %#x %#x", errcode[0], errcode[1], errcode[2],
                           errcode[3], errcode[4], errcode[5], errcode[6]);
                fota_error("error code uds response fail:ECU no response");
			}
            if (!fota_log_lvl_is_en(LOG_DEBUG, NULL))
                fota_dump("error code for UDS REQUEST", tmp, len < 20 ? len : 20, 1);

            pthread_mutex_unlock(&uds_mutex);
            return -1;
        }
    }
#if 0
	if(uds_code == 0x78 &&cgw_31flag == 1)
	{
		printf("get cgw Positive response\n");
		cgw_31flag = 0;
		pthread_mutex_unlock(&uds_mutex);
		return 0;
	}
#endif

#if 1
    if (uds_code == 0x78)
    {
        fota_info("UDS request delayed");
        memset(&time, 0, sizeof(time));
        clock_gettime(CLOCK_REALTIME, &time);
        time.tv_sec += 6;
        //printf("retry, %llu\n", tm_get_systick());
        goto retry;
    }
#endif
#if 0
    if (cgw_31flag == 1)//CGW刷写时需延时接收数据
    {
        fota_info("CGW SET UDS request delayed");
        memset(&time, 0, sizeof(time));
        clock_gettime(CLOCK_REALTIME, &time);
        time.tv_sec += 6;
		cgw_31flag = 0;
        //printf("retry, %llu\n", tm_get_systick()); 
        goto retry;
    }
#endif
	
    #if 1
    if (uds_code)
    {
        fota_info("UDS request fail: %02X", uds_code & 0xff);
		#if 1
        if ((uds_code & 0xff) == 0xff && fota_ecu_uds_err_code == 1)
		{
            uint8_t errcode[8];
            memset(errcode, 0xFF, sizeof(errcode));
            errcode[0] = sid;
            errcode[1] = 0x02;
            errcode[2] = 0x41;
            if (sub)
            {
                errcode[3] = sub;
            }
            if (data)
            {
                if (sub)
                {
                    memcpy(errcode + 4, data, tmplen > 3 ? 3 : tmplen);
                }
                else
                {
                    memcpy(errcode + 3, data, tmplen > 4 ? 4 : tmplen);
                }
            }
            // fota_upgst_errcode_reset();
            errcode[6] = uds_code & 0xFF;
            fota_upgst_errcode_set(errcode);
            fota_error("error code uds:%#x %#x %#x %#x %#x %#x %#x", errcode[0], errcode[1], errcode[2],
                       errcode[3], errcode[4], errcode[5], errcode[6]);
			fota_error("error code uds response fail:ECU no response");
            if (!fota_log_lvl_is_en(LOG_DEBUG, NULL))
                fota_dump("error code for UDS REQUEST", tmp, len < 20 ? len : 20, 1);
        }
		#endif
        if ((uds_code & 0xff) != 0xff && fota_ecu_uds_err_code == 1)
        {
            uint8_t errcode[8];
            memset(errcode, 0xFF, sizeof(errcode));
            errcode[0] = sid;
            errcode[1] = 0x00;
            errcode[2] = uds_code & 0xFF;
            if (sub)
            {
                errcode[3] = sub;
            }
            if (data)
            {
                if (sub)
                {
                    memcpy(errcode + 4, data, tmplen > 3 ? 3 : tmplen);
                }
                else
                {
                    memcpy(errcode + 3, data, tmplen > 4 ? 4 : tmplen);
                }
            }
            // fota_upgst_errcode_reset();
            fota_upgst_errcode_set(errcode);
            fota_error("error code uds:%#x %#x %#x %#x %#x %#x %#x", errcode[0], errcode[1], errcode[2],
                       errcode[3], errcode[4], errcode[5], errcode[6]);
            if (!fota_log_lvl_is_en(LOG_DEBUG, NULL))
                fota_dump("error code for UDS REQUEST", tmp, len < 20 ? len : 20, 1);
       }
		pthread_mutex_unlock(&uds_mutex);
        return -1;
    }
    #endif
	#if 0
	if (uds_code)
    {
        fota_info("UDS request fail: %02X", uds_code & 0xff);
        pthread_mutex_unlock(&uds_mutex);
        return -1;
    }
	#endif
    pthread_mutex_unlock(&uds_mutex);
    return 0;
}
unsigned int fota_get_UDSclient_PhyID(void)
{
	return uds_client->can_id_phy;
}


int fota_uds_result(uint8_t *buf, int siz)
{
    if (uds_code || siz < uds_size)
    {
        return -1;
    }

    memcpy(buf, uds_data, uds_size);
    return uds_size;
}

int fota_uds_req_download(uint32_t base, int size,char select_ecu)
{
    int i = 0;
    uint8_t buf[64];
    if(0 == select_ecu)
    {
    /* data format identifier */
    buf[i++] = 0;
    /* address & length format identifier */
    buf[i++] = 0x44;
    /* address */
    buf[i++] = base >> 24;
    buf[i++] = base >> 16;
    buf[i++] = base >> 8;
    buf[i++] = base;
    /* length */
    buf[i++] = size >> 24;
    buf[i++] = size >> 16;
    buf[i++] = size >> 8;
    buf[i++] = size;
   }
   else
   {
       buf[i++] = 0;
       buf[i++] = 0x33;

       buf[i++] = base >> 16;
       buf[i++] = base >> 8;
       buf[i++] = base;
       buf[i++] = (size) >> 16;
       buf[i++] = (size) >> 8;
       buf[i++] = (size);
   	}
    if (fota_uds_request(0, 0x34, 0, buf, i, 3) != 0)
    {
        fota_error("request download failed");
        return -1;
    }

    if (fota_uds_result(buf, sizeof(buf)) < 0)
    {
        fota_error("response data is too long(max %d)", sizeof(buf));
    }
    else
    {
        uint8_t *p;
        int l, plen;

        for (plen = 0, l = buf[0] >> 4, p = buf + 1; l > 0; l--, p++)
        {
            plen = plen * 256 + *p;
        }
        blk_cnt = 0;
        return plen > 514 ? 512 : plen - 2;
    }

    return -1;
}

int fota_uds_trans_data(uint8_t *data, int size)
{
    uint8_t buf[1024 + 10];

    if (size + 1 > sizeof(buf))
    {
        fota_error("data size is too long(max %d)", sizeof(buf) - 1);
        return -1;
    }

    buf[0] = ++blk_cnt;
    memcpy(buf + 1, data, size);

    return fota_uds_request(0, 0x36, 0, buf, size + 1, 3);
}
unsigned short check_sum_check = 0;
int fota_uds_trans_data_file(FILE *pDataFile, uint32_t Offset, int size)
{
    uint8_t buf[1024 + 10];
    uint8_t data[1024 + 10];
	unsigned int i = 0;
    if (size + 1 > sizeof(buf))
    {
        fota_error("data size is too long(max %d)", sizeof(buf) - 1);
        return -1;
    }
    
    if(fseek(pDataFile, Offset, SEEK_SET) != 0)
	{
		fota_error("fseek error, offset=%d.", Offset);
		return -1;
	}
	if(fread(data, size, 1, pDataFile) != 1)
    {
        fota_error("fread(len=%d) with offset(%d).",
                size, Offset);
        return -1;
    }
    buf[0] = ++blk_cnt;
    memcpy(buf + 1, data, size);

    for(i = 0;i < size;i++)
    {
       check_sum_check += data[i];
	}
    return fota_uds_request(0, 0x36, 0, buf, size + 1, 3);
}

int fota_uds_trans_data_0xFF(int size)
{
    uint8_t buf[1024 + 10];

    if (size + 1 > sizeof(buf))
    {
        fota_error("data size is too long(max %d)", sizeof(buf) - 1);
        return -1;
    }

    memset(buf, 0xFF, sizeof(buf));
    buf[0] = ++blk_cnt;

    return fota_uds_request(0, 0x36, 0, buf, size + 1, 3);
}

int fota_uds_trans_exit(void)
{
    return fota_uds_request(0, 0x37, 0, NULL, 0, 3);
}
