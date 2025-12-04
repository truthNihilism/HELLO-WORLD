#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>
#include <pthread.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <limits.h>
#include "com_app_def.h"
#include "init.h"
#include "log.h"
#include "list.h"
#include "can_api.h"
#include "gps_api.h"
#include "foton.h"
#include "foton_api.h"
#include "cfg_api.h"
#include "udef_cfg_api.h"
#include "shell_api.h"
#include "timer.h"
#include "../support/protocol_038.h"
#include "dev_rw.h"
#include "dir.h"
#include "diag.h"
#include "rds.h"
#include "dev_api.h"
#include "foton_data.h"
#include "fota_prot.h"
#include "dev.h"
#include "bcd.h"
#include "can.h"
#include "internal_signals.h"

#define FT_RPTTYPE_AEBS_DWARN           0x0E
#define FT_RPTTYPE_AEBS_DWARN_DELAY     0x0E

#define FT_MAX_AEBS_DWARN_NODE          500
#define FT_AEBS_DWARN_TMOUT             800   /* 0.8s */
#define FT_AEBS_DWARN_PACK_TMOUT        1500  /* 1.5s */

#define FT_AEBS_DWARN_VERSION           CUSTOM_EXTENSION_MAJOR_VER
#define FT_AEBS_DWARN_MAJOR_REVERSION   CUSTOM_EXTENSION_MINOR_VER

#define FT_AEB_CACHE_PATH        COM_SDCARD_DIR"/aeb/"
#define FT_AEB_CACHE_SIZE        (1 << 16)
#define FT_AEB_CACHE_MASK        (FT_AEB_CACHE_SIZE - 1)
#define FT_AEB_CACHE_GRADE       6

#define AEB_MAX_ITEM_CNT   (20)
#define MAX_AEBS_CANID_CNT (25)

extern ft_info_t *ft_inf;

typedef struct {
    uint32_t msid;
    struct {
        uint8_t port;
        uint8_t size;
        uint8_t invalid;
        uint8_t state;
    };
    uint8_t  da08[64];
} canpdu_b_t;

typedef struct {
    uint16_t period;
    uint8_t  dataSize;
    uint8_t  reported;
} AEBS_CANID_ATTR;

typedef struct {
    canpdu_b_t pdu;
    AEBS_CANID_ATTR attr;
} canpdu_a_t;

static canpdu_a_t datahouse[MAX_AEBS_CANID_CNT] = {
    {.pdu.msid = 0xCF02FA0,  .attr.period = 50},
    {.pdu.msid = 0xCF0EEA0,  .attr.period = 200},
    {.pdu.msid = 0xC040B2A,  .attr.period = 200},
    {.pdu.msid = 0x18F0010B, .attr.period = 100},
    {.pdu.msid = 0x18FEBF0B, .attr.period = 50},
    {.pdu.msid = 0x18FDC40B, .attr.period = 100},
    {.pdu.msid = 0x18FE4F0B, .attr.period = 100},
    {.pdu.msid = 0x18F0090B, .attr.period = 10},
    {.pdu.msid = 0x18FEE6EE, .attr.period = 1000},
    {.pdu.msid = 0xC0000A0,  .attr.period = 200},
    {.pdu.msid = 0x18FEC1EE, .attr.period = 1000},
    {.pdu.msid = 0x14250027, .attr.period = 100,  .attr.dataSize = 64},
    
    {.pdu.msid = 0x102500EF, .attr.period = 50,   .attr.dataSize = 48},
    {.pdu.msid = 0x18250000, .attr.period = 1000, .attr.dataSize = 12},
    {.pdu.msid = 0xC0A00A0,  .attr.period = 100},
    {.pdu.msid = 0x18FFFDDE, .attr.period = 100},
    {.pdu.msid = 0xCFDCC21,  .attr.period = 100},
    {.pdu.msid = 0x18FFFEDE, .attr.period = 500},
    {.pdu.msid = 0x18FF02E8, .attr.period = 100},
    {.pdu.msid = 0x18FF05E8, .attr.period = 100},
    {.pdu.msid = 0xCFF002A,  .attr.period = 10},
    {.pdu.msid = 0x18FF3913, .attr.period = 100},
    {.pdu.msid = 0xCFF0013,  .attr.period = 10},
    {.pdu.msid = 0x18F00913,  .attr.period = 10},
    
    {.pdu.msid = 0x10250003, .attr.period = 100, .attr.dataSize = 12},
};

typedef struct
{
    int head;
    int tail;
    int writeCnt;
    ft_aeb_data_t items[AEB_MAX_ITEM_CNT];
} FT_AEB_QUEUE;

typedef enum
{
    node_insert_before,
    node_insert_after,
} ft_aeb_list_insert_dir;

static pthread_mutex_t ft_aeb_mtx;
#define AEBS_DWARN_LOCK()          pthread_mutex_lock(&ft_aeb_mtx)
#define AEBS_DWARN_UNLOCK()        pthread_mutex_unlock(&ft_aeb_mtx)

extern uint8_t decimal_to_bcd(uint8_t decimal);
extern int ft_aeb_confirm_wait(int cust_msgid, int flowid);
extern ft_aeb_pack_t *ft_aeb_get_first_pack(list_t * list);
extern void ft_aeb_ack_pack(list_t *node);
extern void ft_aeb_wait_back(ft_aeb_pack_t *pack);
extern uint32_t ft_data_gpsconv(double dddmm);

static int ft_aeb_shell_list_node_cnt(int argc , const const char **argv);
static int ft_aeb_cache_save_info(int index_r, int index_w);
static ft_aeb_pack_t* ft_aeb_get_unuse_node(list_t *list,ft_aeb_list_insert_dir dir);

extern int evt_report_enable;
extern int ft_aebs_dwarn_datafinish;

static int ft_aeb_index_r, ft_aeb_index_w;
static int ft_aeb_index_get_flag;

static ft_aeb_pack_t  ft_aeb_mem[FT_MAX_AEBS_DWARN_NODE];
static list_t         ft_aeb_free_lst;
static list_t         ft_aeb_realtm_lst;
static list_t         ft_aeb_delay_lst;
static list_t         ft_aeb_trans_lst;

static uint64_t ft_aebs_flowid; /* the highest byte is used for DAY, the lowest three bytes are used for flow id */
static uint8_t  aebs_lastday;
static uint8_t  flowid_changed;

static int evt_end_flag;
static int triger_time;

static uint8_t aebs_status;
static uint8_t side_alarm;
static FT_AEB_QUEUE aeb_queue;
static uint8_t *    pCanIdCnt;

static int  longitudeBak = 0;
static int  latitudeBak  = 0;
static GPS_DATA  gpsdata;

static void __init_queue(FT_AEB_QUEUE * q)
{
    if (NULL == q)
        return;

    q->head = 0;
    q->tail = 0;
    memset(q->items, 0, AEB_MAX_ITEM_CNT * sizeof(ft_aeb_data_t));
    return;
}

static void ft_aeb_init_queue(void)
{
    /* do nothing */
}

static void ft_aeb_clear_queue(FT_AEB_QUEUE * q)
{
    __init_queue(q);
}

static bool ft_aeb_queue_is_empty(FT_AEB_QUEUE * q)
{
    if (NULL == q)
        return false;

    if (q->head == q->tail)
        return true;
    else
        return false;
}

static bool ft_aeb_queue_is_full(FT_AEB_QUEUE * q)
{
    if (NULL == q)
        return false;

    if (q->head == (q->tail + 1) % AEB_MAX_ITEM_CNT)
        return true;
    else
        return false;
}

static bool ft_aeb_enqueue(FT_AEB_QUEUE * q, ft_aeb_data_t* data)
{
    if (NULL == q)
        return false;

    if (q->head == (q->tail + 1) % AEB_MAX_ITEM_CNT)
    {
        /* overwrite the last one */
        q->head = (q->head + 1) % AEB_MAX_ITEM_CNT;
    }

    memcpy(&q->items[q->tail], data, sizeof(ft_aeb_data_t));
    q->tail = (q->tail + 1) % AEB_MAX_ITEM_CNT;
    return true;
}

static bool ft_aeb_dequeue(FT_AEB_QUEUE * q, ft_aeb_data_t* data)
{
    if (NULL == q)
        return false;

    if (true == ft_aeb_queue_is_empty(q))
    {
        return false;
    }
    else
    {
        memcpy(data, &q->items[q->head], sizeof(ft_aeb_data_t));
        q->head = (q->head + 1) % AEB_MAX_ITEM_CNT;
        return true;
    }
}

static void ft_aeb_inc(FT_AEB_QUEUE * q)
{
    if (q->head == (q->tail + 1) % AEB_MAX_ITEM_CNT)
    {
        /* overwrite the first to free one slot */
        q->head = (q->head + 1) % AEB_MAX_ITEM_CNT;
    }

    q->tail = (q->tail + 1) % AEB_MAX_ITEM_CNT;
}

static void ft_aeb_dec(FT_AEB_QUEUE * q)
{
    if (true == ft_aeb_queue_is_empty(q))
    {
        return;
    }
    else
    {
        q->head = (q->head + 1) % AEB_MAX_ITEM_CNT;
    }
}

static int ft_aeb_queue_get_len(FT_AEB_QUEUE * q)
{
    if (NULL == q)
        return false;

    if (q->tail >= q->head)
        return (q->tail - q->head);
    else
        return (q->tail - q->head + AEB_MAX_ITEM_CNT);
}

static ft_aeb_data_t * ft_aeb_queue_get_cur(void)
{
    return &(aeb_queue.items[aeb_queue.tail]);
}

static int ft_aeb_adjust_to_four(FT_AEB_QUEUE * q)
{
    int ii;
    int nonTriggerCnt = 0;
    int len = ft_aeb_queue_get_len(q);
    
    for(ii = 0; ii < len; ii++){
        if(!q->items[(q->head + ii) % AEB_MAX_ITEM_CNT].trigger){
            nonTriggerCnt++;
        }else{
            break;
        }
    }

    if(nonTriggerCnt > 4){
        int trimCnt = nonTriggerCnt - 4;

        for(ii = 0; ii < trimCnt; ii++){
            ft_aeb_dec(q);
        }
    }

    return (nonTriggerCnt > 4) ? 4 : nonTriggerCnt;
}

typedef struct
{
    uint64_t last_uptime;
    uint64_t tm_uptime;
    uint8_t  alive;
} id_runtime_info;

static id_runtime_info id_info[FT_AEINF_Trail_AEBS_ENABLE_ST + 1];

static id_runtime_info * get_id_runtime_info(int id, uint32_t threshold)
{
    if(!ft_inf->aebs_dwarn[id])
        return (id_runtime_info *)NULL;
    
    if(dbc_get_signal_last_uptime(ft_inf->aebs_dwarn[id]) != id_info[id].last_uptime)
    {
        id_info[id].alive = 1;
        id_info[id].last_uptime = dbc_get_signal_last_uptime(ft_inf->aebs_dwarn[id]);
        id_info[id].tm_uptime = tm_get_time();

        if(id == FT_AEINF_AEBS_ST)
        {
            //log_o(LOG_FOTON,"[dm1] --- last_uptime  %llu, tm_uptime  %llu (alive)", id_info[id].last_uptime, id_info[id].tm_uptime);
        }
    }
    else
    {
        if(tm_get_time() > id_info[id].tm_uptime + threshold)
        {
            id_info[id].alive = 0;
        }

        if(id == FT_AEINF_AEBS_ST)
        {
            //log_o(LOG_FOTON,"[dm1] --- last_uptime  %llu, tm_uptime  %llu (not alive, curTm:%llu)", id_info[id].last_uptime, id_info[id].tm_uptime, tm_get_time());
        }
    }

    return &id_info[id];
}

static int ft_aeb_get_dbc_data_tm_diff(int id,uint32_t time)
{
        id_runtime_info * pIdInfo;

        if(!ft_inf)
            return 1;
        
        if(id > FT_AEINF_Trail_AEBS_ENABLE_ST)
        {
            log_o(LOG_FOTON,"[dm1] id exceed range %d", id);
            return 1;
        }
        
        pIdInfo = get_id_runtime_info(id, time);
        if(pIdInfo && pIdInfo->alive)
        {
            return 0; /* alive */
        }

        return 1; /* gone */
}

static int  ft_aeb_pack_head_abstime(uint8_t *buf,int flowid)
{
    RTCTIME time;
    uint32_t len = 0;

    tm_get_abstime(&time);

    buf[len++] = time.year - 2000;
    buf[len++] = time.mon;
    buf[len++] = time.mday;
    buf[len++] = time.hour;
    buf[len++] = time.min;
    buf[len++] = time.sec;

    buf[len++] = flowid >>16;
    buf[len++] = flowid >>8;
    buf[len++] = flowid;

    buf[len++] = FT_AEBS_DWARN_VERSION;
    buf[len++] = FT_AEBS_DWARN_MAJOR_REVERSION; 

    return len;

}

static int32_t aeb_get_fixState(void)
{
    if (gps_get_fix_status() == 2)
    {
        gps_get_snap(&gpsdata);
        
        longitudeBak = ft_data_gpsconv(gpsdata.longitude);
        latitudeBak  = ft_data_gpsconv(gpsdata.latitude);

        if(!gpsdata.is_north && latitudeBak > 0)
        {
            latitudeBak = -latitudeBak;
        }

        if(!gpsdata.is_east && longitudeBak > 0)
        {
            longitudeBak = -longitudeBak;
        }

        return 0;
    }

    return -1;
}

static int aeb_get_longitude(void)
{
    return longitudeBak;
}

static int aeb_get_latitude(void)
{
    return latitudeBak;
}

void ft_aeb_sample_add(uint32_t tick, int trig)
{
    ft_aeb_data_t * pItem = ft_aeb_queue_get_cur();

    if(pItem)
    {
        if(tick == 1)
        {
            RTCTIME time;
            
            if(aeb_get_fixState() == 0)
            {
                /* GPS coordinates */
                pItem->latitude = aeb_get_latitude();
                pItem->longitude = aeb_get_longitude();
            }
            else
            {
                int invpos = 0xffffffff;
                pItem->latitude = invpos;
                pItem->longitude = invpos;
            }

            /* triggering event */
            pItem->curCondition = aebs_status ? aebs_status : side_alarm;

            /* item init */
            pItem->dataItemCnt = 100;
            pItem->dataLen = 0;

            aeb_queue.writeCnt = 0;

            /* time of generation */
            tm_get_abstime(&time);
            pItem->year = time.year - 1985;
            pItem->mon  = time.mon;
            pItem->day  = time.mday * 4;
            pItem->hour = time.hour;
            pItem->min  = time.min;
            pItem->sec  = time.sec * 4;

            pItem->trigger = trig;
            //log_o(LOG_FOTON,"[SAMPLE] init ");
        }
        
        /* used by offset */
        aeb_queue.writeCnt++;
        
        pItem->data[pItem->dataLen++] = (4000 + aeb_queue.writeCnt) >> 8;
        pItem->data[pItem->dataLen++] = (4000 + aeb_queue.writeCnt);

        pItem->data[pItem->dataLen] = 0;
        pCanIdCnt = &pItem->data[pItem->dataLen];
        pItem->dataLen += 1;

        //log_o(LOG_FOTON,"[SAMPLE] item now %u", aeb_queue.writeCnt);
    }
}

int ft_aeb_sample_append(canpdu_a_t * p)
{
    ft_aeb_data_t * pItem = ft_aeb_queue_get_cur();

    if(pItem)
    {
        if(p->pdu.size)
        {
            uint32_t canid = p->pdu.msid;

            pItem->data[pItem->dataLen++] = canid >> 24;
            pItem->data[pItem->dataLen++] = canid >> 16;
            pItem->data[pItem->dataLen++] = canid >> 8;
            pItem->data[pItem->dataLen++] = canid;

            pItem->data[pItem->dataLen++] = p->pdu.size;
            
            memcpy(&pItem->data[pItem->dataLen], p->pdu.da08, p->pdu.size);
            pItem->dataLen += p->pdu.size;
            //log_o(LOG_FOTON,"[SAMPLE] append 0x%x size %u", canid, p->pdu.size);
            return 1;
        }
    }

    return 0;
}

void ft_aeb_sample_update(uint32_t tick, uint32_t cnt)
{
    //ft_aeb_data_t * pItem = ft_aeb_queue_get_cur();
    
    if(pCanIdCnt)
    {
        *pCanIdCnt = cnt;
        //log_o(LOG_FOTON,"[SAMPLE] tick %u , cnt %u , datalen %u", tick, cnt, pItem->dataLen);
        
        if(tick == 100)
        {
            //log_o(LOG_FOTON,"[SAMPLE] finish %u", pItem->dataLen);
            ft_aeb_inc(&aeb_queue);
        }
    }
}

void ft_aeb_sample_tick(uint32_t tick, int trig)
{
    uint32_t ii;
    uint32_t cnt = 0;
    
    ft_aeb_sample_add(tick, trig);
    for(ii = 0; ii < MAX_AEBS_CANID_CNT; ii++){
        AEBS_CANID_ATTR * pAttr = &datahouse[ii].attr;
        if(tick && pAttr->period && (((tick * 10) % pAttr->period) == 0)){
            if(ft_aeb_sample_append(&datahouse[ii])){
                cnt++;
            }
        }
    }

    if(cnt || tick == 100){
        ft_aeb_sample_update(tick, cnt);
    }
}

static int sample_compare(const void *a, const void *b) {
    canpdu_a_t * aa = (canpdu_a_t *)a;
    canpdu_a_t * bb = (canpdu_a_t *)b;

    /* ascending sort */
    return (int32_t)(aa->pdu.msid & 0x1FFFFFFF) - (int32_t)(bb->pdu.msid & 0x1FFFFFFF);
}

canpdu_a_t * ft_aeb_sample_locate(uint32_t msid)
{
    return (canpdu_a_t *)bsearch((const void *)&msid, (const void *)datahouse, MAX_AEBS_CANID_CNT, sizeof(canpdu_a_t), &sample_compare);
}

void ft_aeb_canfd_inject(canpdu_t * pdu)
{
    canpdu_a_t* apdu = ft_aeb_sample_locate(pdu->msid);

    if(apdu){
        if((!apdu->attr.dataSize && (pdu->size == 8)) || (apdu->attr.dataSize == pdu->size)){
            memcpy(apdu->pdu.da08, pdu->da08, pdu->size);
            apdu->pdu.size = pdu->size;
        }else{
            if(!apdu->attr.reported){
                log_e(LOG_FOTON, " data size err, in attr %u, in pdu %u, drop ...", apdu->attr.dataSize, pdu->size);
                apdu->attr.reported = 1;
            }
        }
    }
}

void ft_aeb_sample_init(void)
{
    qsort((void *)datahouse, MAX_AEBS_CANID_CNT, sizeof(canpdu_a_t), &sample_compare);
}

static uint32_t ft_aeb_8301(ft_aeb_data_t * pItem, uint32_t num, int seq, int flowid)
{
    uint32_t len = 0;
    RTCTIME time;
    ft_aeb_pack_t *rpt;
    uint32_t dataLen = pItem->dataLen + 10;
    
    AEBS_DWARN_LOCK();
    rpt = ft_aeb_get_unuse_node(&ft_aeb_realtm_lst,node_insert_before);

    len = ft_aeb_pack_head_abstime(rpt->data,flowid);

    rpt->data[len++] = 0x83;
    rpt->data[len++] = 0x01;

#if 0
    rpt->data[len++] = (14 + sizeof(ft_aeb_data_t)) >> 8;
    rpt->data[len++] = (14 + sizeof(ft_aeb_data_t))&0xFF;
#else
    rpt->data[len++] = (14 + dataLen) >> 8;
    rpt->data[len++] = (14 + dataLen) & 0xFF;
#endif

    tm_get_abstime(&time); /* triggering time of this event */
    rpt->data[len++] = decimal_to_bcd(time.year - 2000);
    rpt->data[len++] = decimal_to_bcd(time.mon);
    rpt->data[len++] = decimal_to_bcd(time.mday);
    rpt->data[len++] = decimal_to_bcd(time.hour);
    rpt->data[len++] = decimal_to_bcd(time.min);
    rpt->data[len++] = decimal_to_bcd(time.sec);

    rpt->data[len++] = 0x0; 
    rpt->data[len++] = 0x3; /*  event id: 3 for L5 AEB */
    
    rpt->data[len++] = num; /*  total frame count of this event */
    rpt->data[len++] = 1;   /*  total block num of this frame */

#if 0
    rpt->data[len++] = (2+ sizeof(ft_aeb_data_t)) >>8;
    rpt->data[len++] = (2+ sizeof(ft_aeb_data_t))&0xFF;
#else
    rpt->data[len++] = (2 + dataLen) >> 8;
    rpt->data[len++] = (2 + dataLen) & 0xFF;
#endif

    rpt->data[len++] = seq >>8;
    rpt->data[len++] = seq;
    
    memcpy((rpt->data)+len, (char *)pItem, dataLen);

    rpt->len = len + dataLen;
    log_o(LOG_FOTON, " pItem->dataLen %u, rpt->len %u ", dataLen, rpt->len);
    
    rpt->ack = 0;
    rpt->flowid = flowid;
    rpt->cust_msgid = 0x8301;
    rpt->dir = 0xFE;

    AEBS_DWARN_UNLOCK();
    return len;
}

int ft_aeb_cache_read(int fd, uint8_t *buf, int len)
{
    int rlen = 0;

    while (rlen < len)
    {
        if (DIAG_EMMC_OK != get_emmc_status())
        {
            log_e(LOG_FOTON, "emmc status error");
            return -2; //formatting
        }

        int ret = read(fd, buf + rlen, len - rlen);

        if (ret < 0)
        {
            if (EINTR == errno)
            {
                continue;
            }

            return -1;
        }

        if (ret == 0)
        {
            break;
        }

        rlen += ret;
    }

    return rlen;
}

int ft_aeb_cache_write(int fd, uint8_t *buf, int len)
{
    int wlen = 0;

    while (wlen < len)
    {
        if (DIAG_EMMC_OK != get_emmc_status())
        {
            log_e(LOG_FOTON, "emmc status error");
            return -2; //formatting
        }
        
        int ret = write(fd, buf + wlen, len - wlen);

        if (ret < 0)
        {
            if (EINTR == errno)
            {
                continue;
            }

            return -1;
        }

        if (ret == 0)
        {
            break;
        }

        wlen += ret;
    }

    return wlen;
}

static int ft_aeb_cache_check_sum(uint8_t *data, int len)
{
    uint8_t cs = 0;

    while (len--)
    {
        cs ^= *data++;
    }

    return cs;
}

static void ft_aeb_cache_truncate(void)
{
    int fd;

    if (dir_exists(FT_AEB_CACHE_PATH) == 0 &&
        dir_make_path(FT_AEB_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_FOTON, "open aebs_dwarn_cache path fail, reset all index");
        ft_aeb_index_r = ft_aeb_index_w = 0;
        return;
    }

    if ((fd = open(FT_AEB_CACHE_PATH"aeb_cache_data", O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open aeb_cache_data fail, reset all index");
        ft_aeb_index_r = ft_aeb_index_w = 0;
        return;
    }

    log_o(LOG_FOTON, " %s was truncated ", FT_AEB_CACHE_PATH"aeb_cache_data");
    close(fd);
}

static int ft_aeb_cache_load_info(int *index_r, int *index_w)
{
    uint8_t info[9];
    int fd;

    if (DIAG_EMMC_OK != dev_diag_get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -1; //formatting
    }

    mkdir(FT_AEB_CACHE_PATH, 755);
    
    if ((fd = open(FT_AEB_CACHE_PATH"aeb_cache_info", O_RDONLY)) < 0)
    {
        log_e(LOG_FOTON, "open ext_data_cache_info fail :  %s",strerror(errno));
        if(errno == 2)//No file result in fail
        {
            log_e(LOG_FOTON,"create new file");
            if((fd = open( FT_AEB_CACHE_PATH"aeb_cache_info" , O_CREAT)) >= 0)
            {
                close(fd);
            }
            if((fd = open( FT_AEB_CACHE_PATH"aeb_cache_data" , O_CREAT)) >= 0)
            {
                close(fd);
            }
        }
        *index_r = *index_w = 0;
        return 1;
    }

    if (ft_aeb_cache_read(fd, info, 9) != 9 || ft_aeb_cache_check_sum(info, 8) != info[8])
    {
        log_e(LOG_FOTON, "read aeb_cache_info fail %s",strerror(errno));
        *index_r = *index_w = 0;
        close(fd);
        return 2;
    }

    memcpy(index_r, info, 4);
    memcpy(index_w, info + 4, 4);

    close(fd);

    /* truncate file size to zero */
    if(*index_r == *index_w)
    {
        int index = *index_r;
        ft_aeb_cache_truncate();

        *index_r = 0;
        *index_w = 0;
        ft_aeb_cache_save_info(0, 0);
        log_o(LOG_FOTON, " index reset done, former(%d) index_r=%d, index_w=%d", index, *index_r, *index_w);
    }
    
    log_o(LOG_FOTON, "read aeb_cache_info, index_r=%d, index_w=%d", *index_r, *index_w);
    return 0;
}

static int ft_aeb_cache_save_info(int index_r, int index_w)
{
    uint8_t info[9];
    int fd;

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    if ((fd = open(FT_AEB_CACHE_PATH"aeb_cache_info", O_RDWR | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open aeb_cache_info fail");
        return -1;
    }

    memcpy(info, &index_r, 4);
    memcpy(info + 4, &index_w, 4);
    info[8] = ft_aeb_cache_check_sum(info, 8);

    if (ft_aeb_cache_write(fd, info, 9) != 9)
    {
        log_e(LOG_FOTON, "write aeb_cache_info fail");
        close(fd);
        return -1;
    }

    close(fd);
    log_i(LOG_FOTON, "write aeb_cache_info, index_r=%d, index_w=%d", index_r, index_w);
    return 0;
}


static int ft_aeb_cache_save_pack(int fd, int index, ft_aeb_pack_t *pack)
{
    int posi = index * sizeof(ft_aeb_pack_t), size = sizeof(ft_aeb_pack_t);

    return lseek(fd, posi, SEEK_SET) < 0 || ft_aeb_cache_write(fd, (uint8_t *)pack, size) != size;
}

static int ft_aeb_cache_load_pack(int fd, int index, ft_aeb_pack_t *pack)
{
    int posi = index * sizeof(ft_aeb_pack_t), size = sizeof(ft_aeb_pack_t);

    return lseek(fd, posi, SEEK_SET) < 0 || ft_aeb_cache_read(fd, (uint8_t *)pack, size) != size;
}

static int ft_aeb_cache_load(void)
{
    int cnt = 0, fd;
    int checkLenCnt = 0;

    if (ft_aeb_index_r == ft_aeb_index_w)
    {
        ft_aeb_index_r = ft_aeb_index_w = 0;
        return 0;
    }
    
    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }
    
    if(ft_aeb_index_get_flag)
    {
        if(ft_aeb_cache_load_info(&ft_aeb_index_r, &ft_aeb_index_w) != 0)
        {
            log_e(LOG_FOTON,"load cache_info fail");
            return 0;
        }
        else
        {
            ft_aeb_index_get_flag = 0;
        }
    }

    if ((fd = open(FT_AEB_CACHE_PATH"aeb_cache_data", O_RDONLY)) < 0)
    {
        log_e(LOG_FOTON, "open aeb_cache_data fail, reset all index");
        ft_aeb_index_r = ft_aeb_index_w;
        return 0;
    }

    while (cnt < FT_AEB_CACHE_GRADE && ft_aeb_index_r != ft_aeb_index_w)
    {
        ft_aeb_pack_t *pack;
        list_t *node;

        //DAT_LOCK();
        if ((node = list_get_first(&ft_aeb_free_lst)) == NULL)
        {
            /* it should not be happened */
            log_e(LOG_FOTON, "BIG ERROR: no enough buffer to load aebs_dwarn_cache.");

            while (1);
        }

        //DAT_UNLOCK();

        pack = list_entry(node, ft_aeb_pack_t, link);

        if (ft_aeb_cache_load_pack(fd, ft_aeb_index_r, pack) != 0)
        {
            log_e(LOG_FOTON, "read aeb_cache_data fail, index=%d", ft_aeb_index_r);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_aeb_index_r = ft_aeb_index_w = 0;
            //DAT_LOCK();
            list_insert_before(&ft_aeb_free_lst, node);
            //DAT_UNLOCK();
            break;
        }
        
        if((pack->len < 10) || (pack->len > sizeof(pack->data)))
        {
            checkLenCnt++;
            log_e(LOG_FOTON, "get data from cache_data, pack->len=%d", pack->len);
            if(checkLenCnt >= 3)
            {
                checkLenCnt = 0;
                log_e(LOG_FOTON, "read cache_data fail, index=%d", ft_aeb_index_r);
                log_e(LOG_FOTON, "reset all index, cache will lost");
                ft_aeb_index_r = ft_aeb_index_w = 0;
                list_insert_before(&ft_aeb_free_lst, node);
                ft_aeb_cache_save_info(ft_aeb_index_r, ft_aeb_index_w);
                close(fd);
                file_delete(FT_AEB_CACHE_PATH"aeb_cache_data");
                fd = 0;
                break;
            }
        }

        log_i(LOG_FOTON, "read data from aeb_cache_data, index=%d", ft_aeb_index_r);

        pack->list = &ft_aeb_delay_lst;
        pack->type = FT_RPTTYPE_AEBS_DWARN_DELAY;

        //DAT_LOCK();
        list_insert_before(&ft_aeb_delay_lst, node);
        //DAT_UNLOCK();

        ft_aeb_index_r = (ft_aeb_index_r + 1) & FT_AEB_CACHE_MASK;
        cnt++;
    }

    if (cnt > 0)
    {
        log_i(LOG_FOTON, "read %d aebs_dwarn from aeb_cache_data", cnt);
        ft_aeb_cache_save_info(ft_aeb_index_r, ft_aeb_index_w);
    }

    close(fd);
    return cnt;
}

static int ft_aeb_cache_save(void)
{
    int cnt = 0, fd;

    if (dir_exists(FT_AEB_CACHE_PATH) == 0 &&
        dir_make_path(FT_AEB_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_FOTON, "open aebs_dwarn_cache path fail, reset all index");
        ft_aeb_index_r = ft_aeb_index_w = 0;
        return 0;
    }

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    if ((fd = open(FT_AEB_CACHE_PATH"aeb_cache_data", O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open aeb_cache_data fail, reset all index");
        ft_aeb_index_r = ft_aeb_index_w = 0;
        return 0;
    }

    while (cnt < FT_AEB_CACHE_GRADE)
    {
        ft_aeb_pack_t *pack;
        list_t *node;

        if ((node = list_get_first(&ft_aeb_delay_lst)) == NULL &&
            (node = list_get_first(&ft_aeb_realtm_lst)) == NULL)
        {
            /* it should not be happened */
            log_e(LOG_FOTON, "BIG ERROR: no enough data to save aebs_dwarn cache.");

            while (1);
        }

        pack = list_entry(node, ft_aeb_pack_t, link);

        if (ft_aeb_cache_save_pack(fd, ft_aeb_index_w, pack) != 0)
        {
            log_e(LOG_FOTON, "write aeb_cache_data fail, aebs_dwarn_index=%d", ft_aeb_index_w);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_aeb_index_r = ft_aeb_index_w = 0;
            list_insert_before(pack->list, node);
            break;
        }

        log_i(LOG_FOTON, "write data to aeb_cache_data, index=%d", ft_aeb_index_w);

        list_insert_before(&ft_aeb_free_lst, node);

        ft_aeb_index_w = (ft_aeb_index_w + 1) & FT_AEB_CACHE_MASK;

        if (ft_aeb_index_r == ft_aeb_index_w)
        {
            log_e(LOG_FOTON, "aeb_cache_data overflow, lost index=%d", ft_aeb_index_r);
            ft_aeb_index_r = (ft_aeb_index_r + 1) & FT_AEB_CACHE_MASK;
        }

        cnt++;
    }

    if (cnt > 0)
    {
        log_i(LOG_FOTON, "write %d data to aeb_cache_data", cnt);
        ft_aeb_cache_save_info(ft_aeb_index_r, ft_aeb_index_w);
    }

    close(fd);
    return cnt;
}

int ft_aeb_cache_save_all(void)
{
    int cnt = 0, fd;

    log_e(LOG_FOTON, " ft_aeb_cache_save_all in ");
    
    if (dir_exists(FT_AEB_CACHE_PATH) == 0 &&
        dir_make_path(FT_AEB_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_FOTON, "open aebs_dwarn_cache path fail, reset all index");
        ft_aeb_index_r = ft_aeb_index_w = 0;
        return 0;
    }

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    if(ft_aeb_index_get_flag)
    {
        if(ft_aeb_cache_load_info(&ft_aeb_index_r, &ft_aeb_index_w) != 0)
        {
            log_e(LOG_FOTON,"load cache_info fail");
            return 0;
        }
        else
        {
            ft_aeb_index_get_flag = 0;
        }
    }

    if ((fd = open(FT_AEB_CACHE_PATH"aeb_cache_data", O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open aeb_cache_data fail, reset all index");
        ft_aeb_index_r = ft_aeb_index_w = 0;
        return 0;
    }

    AEBS_DWARN_LOCK();

    while (!list_empty(&ft_aeb_delay_lst) || !list_empty(&ft_aeb_realtm_lst))
    {
        ft_aeb_pack_t *pack;
        list_t *node = list_get_first(&ft_aeb_delay_lst);

        if (node == NULL)
        {
            node = list_get_first(&ft_aeb_realtm_lst);
        }

        pack = list_entry(node, ft_aeb_pack_t, link);

        if (ft_aeb_cache_save_pack(fd, ft_aeb_index_w, pack) != 0)
        {
            log_e(LOG_FOTON, "write aeb_cache_data fail, index=%d", ft_aeb_index_w);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_aeb_index_r = ft_aeb_index_w = 0;
            list_insert_before(pack->list, node);
            break;
        }

        log_i(LOG_FOTON, "write data to aeb_cache_data, index=%d", ft_aeb_index_w);
        
        list_insert_before(&ft_aeb_free_lst, node);

        ft_aeb_index_w = (ft_aeb_index_w + 1) & FT_AEB_CACHE_MASK;

        if (ft_aeb_index_r == ft_aeb_index_w)
        {
            log_e(LOG_FOTON, "aeb_cache_data overflow, lost index=%d", ft_aeb_index_r);
            ft_aeb_index_r = (ft_aeb_index_r + 1) & FT_AEB_CACHE_MASK;
        }

        cnt++;
    }

    AEBS_DWARN_UNLOCK();

    if (cnt > 0)
    {
        log_o(LOG_FOTON, "write %d data to aeb_cache_data", cnt);
        ft_aeb_cache_save_info(ft_aeb_index_r, ft_aeb_index_w);
    }

    log_e(LOG_FOTON, " ft_aeb_cache_save_all out ");
    
    close(fd);
    return cnt;
}

int ft_aeb_get_event_id(void)
{
    RTCTIME time;
    tm_get_abstime(&time);

    if((ft_aebs_flowid > 0xffffff - 1) || (aebs_lastday != time.mday))
    {
        ft_aebs_flowid = 0;
    }
    aebs_lastday = time.mday;
    
    return ft_aebs_flowid++;
}

void ft_aeb_put_free(ft_aeb_pack_t *rpt)
{
    
    AEBS_DWARN_LOCK();
    
    list_insert_before(&ft_aeb_free_lst, &rpt->link);
    
    AEBS_DWARN_UNLOCK();
}

int ft_aeb_confirm_wait(int cust_msgid, int flowid)
{  
    ft_aeb_pack_t *rpt, *first_node_addr;
    
    if (NULL != (rpt = ft_aeb_get_first_pack(&ft_aeb_trans_lst)) )
    {
        log_i(LOG_FOTON,"find node (cust_msgid[%X],flowid[%d])", cust_msgid, flowid );
        
        first_node_addr = rpt;
        
        do
        {  
            log_i(LOG_FOTON,"find node (cust_msgid[%d/%d],flowid[%d/%d]) ",
                                    cust_msgid,      rpt->cust_msgid,
                                    flowid,     rpt->flowid);
            
            if (cust_msgid == rpt->cust_msgid &&  flowid == rpt->flowid )
            {              
                log_i(LOG_FOTON,"find node (cust_msgid[%d],flowid[%d]) and delet",
                                cust_msgid, flowid );
                
                ft_aeb_ack_pack(&rpt->link);
                return 0; 
            }
            ft_aeb_put_send(rpt);
            rpt = ft_aeb_get_first_pack(&ft_aeb_trans_lst);
        }
        while (first_node_addr != rpt);
        /*����һ�֣���Ҫ�˳�,����ؽڵ�*/
        ft_aeb_wait_back(rpt);
    }
    return 1;
}

static ft_aeb_pack_t* ft_aeb_get_unuse_node(list_t *list,ft_aeb_list_insert_dir dir)
{
    ft_aeb_pack_t *rpt;
    list_t *node;
   
    
    if (list_empty(&ft_aeb_free_lst) && ft_aeb_cache_save() == 0)
    {
        log_e(LOG_FOTON, "cache data fail, oldest data will lost");
    }
    
    if ((node = list_get_first(&ft_aeb_free_lst)) == NULL)
    {
        if ((node = list_get_first(&ft_aeb_delay_lst)) == NULL &&
            (node = list_get_first(&ft_aeb_realtm_lst)) == NULL)
        {
            /* it should not be happened */
            log_e(LOG_FOTON, "BIG ERROR: no buffer to use.");

            while (1);
        }
    }
    log_i(LOG_FOTON,"get unuse node");
    rpt = list_entry(node, ft_aeb_pack_t, link);
    memset(rpt->data,0,sizeof(rpt->data));
    rpt->list = list;
    if(node_insert_before == dir)
    {
        list_insert_before(list, node);
    }
    else
    {
        list_insert_after(list, node);
    }

    rpt->type = FT_RPTTYPE_AEBS_DWARN;
    return rpt;
    
}


void ft_aeb_flush_sending(void)
{
    list_t *node;

    AEBS_DWARN_LOCK();

    while ((node = list_get_last(&ft_aeb_trans_lst)) != NULL)
    {
        ft_aeb_pack_t *pack = list_entry(node, ft_aeb_pack_t, link);

        list_insert_after(pack->list, &pack->link);
    }

    AEBS_DWARN_UNLOCK();
}


void ft_aeb_flush_realtm(void)
{
    list_t *node;

    AEBS_DWARN_LOCK();

    while ((node = list_get_first(&ft_aeb_realtm_lst)) != NULL)
    {
        ft_aeb_pack_t *pack = list_entry(node, ft_aeb_pack_t, link);
        pack->list = &ft_aeb_delay_lst;
        pack->type = FT_RPTTYPE_AEBS_DWARN_DELAY;
        list_insert_before(&ft_aeb_delay_lst, &pack->link);
    }

    AEBS_DWARN_UNLOCK();
}

int ft_aeb_trigger(int * isTimeOut)
{
    static unsigned long long lastUptime;
    
    uint8_t aebs_status_tmo = 0;
    uint8_t side_alarm_tmo = 0;

    aebs_status = 0x0;
    if(ft_inf && ft_inf->aebs_dwarn[FT_AEINF_AEBS_ST]){
        if(!ft_aeb_get_dbc_data_tm_diff(FT_AEINF_AEBS_ST,FT_AEBS_DWARN_TMOUT)){
            aebs_status = dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ST]);    
        }else{
            aebs_status_tmo = 1;
        }
    }

    side_alarm = 0x0;
    if(ft_inf && ft_inf->aebs_dwarn[FT_AEINF_R_SIDE_ALARM]){
        if(!ft_aeb_get_dbc_data_tm_diff(FT_AEINF_R_SIDE_ALARM,FT_AEBS_DWARN_TMOUT)){
            side_alarm = dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_R_SIDE_ALARM]);    
        }else{
            side_alarm_tmo = 1;
        }
    }

    if(isTimeOut)
        *isTimeOut = 0;
    
    if ((aebs_status == 0x7) || (aebs_status == 0xE) || (side_alarm == 0x5) || (side_alarm == 0x6) || (side_alarm == 0x8)){
        lastUptime = tm_get_time();
        return 1;
    }else{
        if(aebs_status_tmo && side_alarm_tmo){
            if(isTimeOut)
                *isTimeOut = 1;

            return 0;
        }

        /* should time wrap, do time correction */
        if(tm_get_time() < lastUptime){
            lastUptime = tm_get_time();
        }
        
        /* delay 800 ms */
        if(!lastUptime || (tm_get_time() > lastUptime + 800)){
            return 0;
        }
        
        return 1;
    }
}

int ft_aeb_can_cb(void)
{
    static int evt_end_time;
    static int delay_ticks;
    static long counter;
    static int isTimeOut;
    int sigTimeOut;
    static int print_once;

    if(!print_once)
    {
        log_o(LOG_FOTON,"[ft_aeb_] first ever cb ... ");
        printf("[ft_aeb_] first ever cb ... ");
        print_once = 1;
    }
    
    if ( evt_report_enable && ft_inf )
    {
        if (!evt_end_time)
        {
            if(ft_aeb_trigger(&sigTimeOut)){
                if(!triger_time || (triger_time%100 == 0)){
                    log_o(LOG_FOTON,"[aebs] triggering %u ... ", triger_time / 100);
                }
                
                triger_time++;
                
                if(triger_time == 1){
                    delay_ticks = 99;
                    counter = 0;
                }
            }else if(triger_time){
                log_o(LOG_FOTON,"[aebs] triggering na ... ");
                
                evt_end_flag = 1;
                if(sigTimeOut)
                    isTimeOut = 1;
                else
                    isTimeOut = 0;
            }
        }

        if ( evt_end_flag || (triger_time >= 5*100) )
        {
            int expected = 1;
            int size;
            
            if(triger_time >= 100){
                expected = triger_time / 100;
            }

            if(expected > 5)
                expected = 5;

            evt_end_flag = 1;

            size = ft_aeb_adjust_to_four(&aeb_queue);
            if(delay_ticks && ((ft_aeb_queue_get_len(&aeb_queue) - size) >= expected)){
                log_o(LOG_FOTON,"[aebs] triggering reset delay_ticks ... get_len %d, expected %d", ft_aeb_queue_get_len(&aeb_queue) - size, expected);
                delay_ticks = 0;
            }
            
            if(delay_ticks){
                evt_end_time = 1;
                delay_ticks--;
                log_o(LOG_FOTON,"[aebs] counter %d, delay_ticks %d, get_len %d", counter, delay_ticks, ft_aeb_queue_get_len(&aeb_queue) - size);
                goto increment;
            }
            
            evt_end_time++;

            if ((evt_end_time == 2) || (evt_end_time%100 == 0))
                log_o(LOG_FOTON,"[aebs] triger_time %d, evt_end_time %d, queue_len %d, counter %d",triger_time,evt_end_time,ft_aeb_queue_get_len(&aeb_queue) - size,counter);                                      
 
            if (evt_end_time == 5*101)
            {
                ft_aeb_data_t aeb_data;
                int ii, seq = 0;

                log_o(LOG_FOTON,"[aebs] reporting, triger_time %d (expected 4+%d+5, actual 4+%d), queue_len %d, counter %d, istmo %d", \
                triger_time, expected, ft_aeb_queue_get_len(&aeb_queue) - size, ft_aeb_queue_get_len(&aeb_queue), counter, isTimeOut);

                if(size)
                {
                    /* get at most four aeb data frames of when event is not triggered */
                    for (ii = 0; ii < size; ii++)
                    {
                        log_o(LOG_FOTON,"[aebs] seq %u (get_len %d)", seq, ft_aeb_queue_get_len(&aeb_queue));

                        if(ft_aeb_dequeue(&aeb_queue, &aeb_data) == true)
                        {
                            log_o(LOG_FOTON,"[aebs] seq %u (dwarn history data), itemCnt %u, dLen %u", seq, aeb_data.dataItemCnt, aeb_data.dataLen);
                            ft_aeb_8301(&aeb_data, 9 + expected, seq++, ft_aeb_get_event_id());
                        }
                    }
                }

                if (ft_aeb_queue_get_len(&aeb_queue) < (5 + expected))
                {
                    log_o(LOG_FOTON,"[aebs] enqueue to len %d", ft_aeb_queue_get_len(&aeb_queue));
                }

                /* get at most ten aeb data frames of when event is triggered */
                while ((seq != 9 + expected) && (ft_aeb_queue_get_len(&aeb_queue)))
                {   
                    log_o(LOG_FOTON,"[aebs] seq %u (get_len %d)", seq, ft_aeb_queue_get_len(&aeb_queue));
                    
                    if(ft_aeb_dequeue(&aeb_queue, &aeb_data) == true)
                    {
                        log_o(LOG_FOTON,"[aebs] dequeue %d-%d-%d  %d:%d:%d, left len %d itemCnt %u, dLen %u", \
                        aeb_data.year + 1985, aeb_data.mon, aeb_data.day/4, aeb_data.hour, aeb_data.min, aeb_data.sec/4, ft_aeb_queue_get_len(&aeb_queue), \
                        aeb_data.dataItemCnt, aeb_data.dataLen);
                        
                        ft_aeb_8301(&aeb_data, 9 + expected, seq++, ft_aeb_get_event_id());
                    }
                }

                ft_aeb_clear_queue(&aeb_queue);
                triger_time = 0;
            }
            else if (evt_end_time > 10*100)
            {
                evt_end_time = 0;   
                evt_end_flag = 0;
                triger_time = 0;  
                counter = 0;
                flowid_changed = 1;
                log_o(LOG_FOTON,"[aebs] triggering end.");
            }                                                     
        }

increment:
        counter++;

        ft_aeb_sample_tick(counter, triger_time);
        
        if (counter == 100){
            counter = 0;
        }
    }
    return 0;
}

int ft_aeb_init(INIT_PHASE phase)
{
    int ret = 0,i;
    int result = 0;
    pthread_mutexattr_t mutex_attr;
    
    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            list_init(&ft_aeb_realtm_lst);
            list_init(&ft_aeb_delay_lst);
            list_init(&ft_aeb_trans_lst);
            list_init(&ft_aeb_free_lst);

            for (i = 0; i < FT_MAX_AEBS_DWARN_NODE; i++)
            {
                list_insert_before(&ft_aeb_free_lst, &ft_aeb_mem[i].link);
            }
            
            ft_aeb_init_queue();

            result |= pthread_mutexattr_init(&mutex_attr);
            result |= pthread_mutexattr_settype(&mutex_attr, PTHREAD_MUTEX_RECURSIVE);
            result |= pthread_mutex_init(&ft_aeb_mtx, &mutex_attr);
            log_o(LOG_FOTON, " ft_aeb_init %s", result?"fail":"success");
            
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
            {
                uint32_t cfglen;
                int res = 0;
                if (( res = ft_aeb_cache_load_info(&ft_aeb_index_r, &ft_aeb_index_w)) != 0)
                {
                    log_e(LOG_FOTON, " load cache_info fail");
                    if(res < 0)
                    {
                        ft_aeb_index_get_flag = 1;
                    }
                }

                cfglen = sizeof(ft_aebs_flowid);
                ret |= cfg_get_para(CFG_ITEM_AEBS_TSP_FLOWID, &ft_aebs_flowid, &cfglen);
                aebs_lastday = ft_aebs_flowid >> 56;
                ft_aebs_flowid = ft_aebs_flowid & 0x00ffffff;

                printf(" [ft_aeb_] loaded: aebs flow id (0x%hhx) (0x%llx) flag %d\n", aebs_lastday, ft_aebs_flowid, ft_aeb_index_get_flag);
                
                //ret |= shell_cmd_register("ftsetevtable", ft_shell_setevtable, "set FOTON evt able");
                //ret |= shell_cmd_register("ftaebslistcnt", ft_aeb_shell_list_node_cnt, "ftaebs show list node counter");
               
                cfglen = sizeof(evt_report_enable);
                cfg_get_para(CFG_ITEM_EVENT_REPOTR_ENABLE, &evt_report_enable, &cfglen);

                printf(" [ft_aeb_] evt_report_enable (%d)\n", evt_report_enable );
                
                ft_aeb_sample_init();
                break;
            }
    }

    return ret;
}

void ft_aeb_put_back(ft_aeb_pack_t *pack)
{
    AEBS_DWARN_LOCK();
    list_insert_after(pack->list, &pack->link);
    AEBS_DWARN_UNLOCK();
}

void ft_aeb_put_send(ft_aeb_pack_t *pack)
{
    AEBS_DWARN_LOCK();
    list_insert_before(&ft_aeb_trans_lst, &pack->link);
    AEBS_DWARN_UNLOCK();
}

void ft_aeb_wait_back(ft_aeb_pack_t *pack)
{
    AEBS_DWARN_LOCK();
    list_insert_after(&ft_aeb_trans_lst, &pack->link);
    AEBS_DWARN_UNLOCK();
}

ft_aeb_pack_t *ft_aeb_get_first_pack(list_t * list)
{
    list_t *node = NULL;
    AEBS_DWARN_LOCK();
    node = list_get_first(list);
    AEBS_DWARN_UNLOCK();
    return node == NULL ? NULL : list_entry(node, ft_aeb_pack_t, link);;
}

ft_aeb_pack_t *ft_aeb_get_first_pack_of_t(void)
{
    return ft_aeb_get_first_pack(&ft_aeb_trans_lst);
}

ft_aeb_pack_t *ft_aeb_get_last_pack(list_t * list)
{
    list_t *node = NULL;
    AEBS_DWARN_LOCK();

    node =  list_get_last(list);

    AEBS_DWARN_UNLOCK();
    return node == NULL ? NULL : list_entry(node, ft_aeb_pack_t, link);
}

void ft_aeb_ack_pack(list_t *node)
{
    AEBS_DWARN_LOCK();

    if (node != NULL)
    {
        list_insert_before(&ft_aeb_free_lst, node);
    }

    AEBS_DWARN_UNLOCK();
}

ft_aeb_pack_t *ft_aeb_get_pack(void)
{
    list_t *node;

    AEBS_DWARN_LOCK();

    if ((node = list_get_first(&ft_aeb_realtm_lst)) == NULL)
    {
        if( can_get_active_st() )
        {
            if (list_empty(&ft_aeb_delay_lst))
            {
                ft_aeb_cache_load();
            }

            node = list_get_first(&ft_aeb_delay_lst);
        }
    }

    AEBS_DWARN_UNLOCK();

    if(flowid_changed && (node == NULL))
    {
        uint64_t flowid = (uint64_t)aebs_lastday << 56;

        flowid += ft_aebs_flowid;
        if(cfg_set_para(CFG_ITEM_AEBS_TSP_FLOWID, (void *)&flowid, sizeof(flowid))){
            log_e(LOG_FOTON, " aebs flow id (0x%llx) written back failed", flowid);
        }else{
            log_o(LOG_FOTON, " aebs flow id (0x%llx) written back success", flowid);
        }

        flowid_changed = 0;
    }

    return node == NULL ? NULL : list_entry(node, ft_aeb_pack_t, link);;
}

int ft_aeb_no_pending_frames(void)
{
    int ret;

    AEBS_DWARN_LOCK();
    ret = list_empty(&ft_aeb_trans_lst);
    AEBS_DWARN_UNLOCK();
    return ret;
}

void ft_aeb_print_node_cnt(void)
{
    log_o(LOG_FOTON," trans list count %d",list_count(&ft_aeb_trans_lst));
    log_o(LOG_FOTON," free list count %d",list_count(&ft_aeb_free_lst));
    log_o(LOG_FOTON," realtm list count %d",list_count(&ft_aeb_realtm_lst));
    log_o(LOG_FOTON," delay list count %d",list_count(&ft_aeb_delay_lst));
}

static int ft_aeb_shell_list_node_cnt(int argc , const const char **argv)
{
    AEBS_DWARN_LOCK();
    ft_aeb_print_node_cnt();
    AEBS_DWARN_UNLOCK();
    return 0;
}

