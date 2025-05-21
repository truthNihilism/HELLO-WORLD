#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>	
#include <pthread.h>
#include <sys/time.h>
#include <limits.h>        /* for CHAR_BIT */
#include "com_app_def.h"
#include "init_038.h"
#include "log_038.h"
#include "list_038.h"
#include "can_api.h"
#include "gps_api.h"
#include "foton.h"
#include "foton_api.h"
#include "cfg_api.h"
#include "shell_api.h"
#include "timer.h"
#include "../support/protocol_038.h"
#include "dev_rw.h"
#include "dir.h"
#include "diag.h"
#include "rds.h"
#include "dev_api.h"
#include "foton_data.h"
#include "J1939.h"

extern ft_info_t *ft_inf;
extern int evt_report_enable;

#define FT_DM1_VERSION           0x3     //协议主版本号
#define FT_DM1_MAJOR_REVERSION   0x1     //协议修订版本号

#define FT_MAX_DM1_NODE   500

#define FT_DM1_CACHE_PATH        COM_SDCARD_DIR"/foton/"
#define FT_DM1_CACHE_SIZE        (1 << 16)
#define FT_DM1_CACHE_MASK        (FT_DM1_CACHE_SIZE - 1)
#define FT_DM1_CACHE_GRADE       6

#define MAX_ECU_CNT              3
#define MAX_DTC_CNT              64

#define FT_RPTTYPE_DM1           0x0E

static int ft_dm1_index_r, ft_dm1_index_w;
static int ft_dm1_index_get_flag = 0;

static  ft_dm1_pack_t  ft_dm1_mem[FT_MAX_DM1_NODE];
list_t  ft_dm1_free_lst;
list_t  ft_dm1_realtm_lst;	
list_t  ft_dm1_delay_lst;	
list_t  ft_dm1_trans_lst;

static pthread_mutex_t ft_dm1_mtx = PTHREAD_MUTEX_INITIALIZER;

#define DM1_LOCK()          pthread_mutex_lock(&ft_dm1_mtx)
#define DM1_UNLOCK()        pthread_mutex_unlock(&ft_dm1_mtx)

#define FOTON_DM1_BUFF_MAXSIZE     (20)

typedef enum
{
	node_insert_before,
    node_insert_after,
} ft_list_insert_dir;

/* FOTON_DM1_TIME structure */
typedef struct
{
    unsigned char     year;  /* year value - [0,4095] */
	unsigned char     mon;    /* month value - [1,12] */
	unsigned char     mday;   /* day of the month value - [1,31] */
	unsigned char     hour;   /* hour value - [0,23] */
	unsigned char     min;    /* minute value - [0,59] */
	unsigned char     sec;    /* second value - [0,59] */
} FOTON_DM1_TIME;

#define BITMASK(b) (1 << ((b) % CHAR_BIT))
#define BITSLOT(b) ((b) / CHAR_BIT)
#define BITSET(a, b) ((a)[BITSLOT(b)] |= BITMASK(b))
#define BITCLEAR(a, b) ((a)[BITSLOT(b)] &= ~BITMASK(b))
#define BITTEST(a, b) ((a)[BITSLOT(b)] & BITMASK(b))
#define BITNSLOTS(nb) ((nb + CHAR_BIT - 1) / CHAR_BIT)

extern int ft_dm1_confirm_wait(int cust_msgid, int flowid);
extern ft_dm1_pack_t *ft_dm1_get_first_pack(list_t * list);
extern void ft_dm1_ack_pack(list_t *node);
extern void ft_dm1_wait_putback(ft_dm1_pack_t *pack);
extern int ft_aebs_dwarn_trigger();
extern int ft_aebs_dwarn_trigger_end();
void ft_dm1_print_node_cnt(void);

typedef struct
{
    unsigned char spn_lb;        /* spn lowest byte */
    unsigned char spn_mb;        /* spn middle byte */
    union
    {
        unsigned char third_byte;
        struct{
            unsigned char fmi   :5;
            unsigned char spn_hb:3;  /* spn highest 3 bits */
        };
    };
    union
    {
        unsigned char fourth_byte;
        struct{
            unsigned char oc    :7;  /* occurence count */
            unsigned char scm   :1;  /* spn conversion method */
        };
    };
}__attribute__ ((packed))ft_dm1_dtc_t;

typedef struct
{
    unsigned char ecuCanId;
    unsigned char ecuAttr;
    unsigned char lampState0; /* malfunction indication lamp state first byte */
    unsigned char lampState1; /* malfunction indication lamp state second byte */
    unsigned char dtcNum;
    ft_dm1_dtc_t  dtc[MAX_DTC_CNT];
    unsigned char ecuTmo;     /* ecu ceased sending this DM1 frame */
}__attribute__ ((packed))ft_dm1_ecu_t;

typedef struct
{
    list_t        list;
    unsigned char ecuNum; /* ECU detected on CAN with sending DM1 report, including those sending DM1 containing no fault */
    unsigned long long sampleTime;
    ft_dm1_ecu_t  ecus[MAX_ECU_CNT];
}__attribute__ ((packed))ft_dm1_data_t;

typedef enum _LIST_STATE
{
    LIST_IDLE,    /* dm1 data will periodically be generated and then shift in a short list of five elements */
    LIST_WORKING, /* on entry of this state, five elements in short list will all be copied into a full list, and then capture at most four frame of dm1 data */
    LIST_FADING,  /* if dtc vanish or dtc endures longer than ten seconds, then capture the last five frames of dm1 data as a finalization  */
    LIST_MATURE   /* in this state, dm1 in the full list can be reported to the TSP server  */
} LIST_STATE;

typedef struct
{
    LIST_STATE state;
    list_t     freeList;
    list_t     dataList;
    
    unsigned int idleCnt;
    unsigned int workCnt;
    unsigned int wrkTick;
    unsigned int fadeCnt;
} dm1_full_list_t;

static ft_dm1_data_t   short_list_space[5];
static list_t          short_freeList;
static list_t          short_dataList;

static ft_dm1_data_t   full_list_space0[14];
static ft_dm1_data_t   full_list_space1[14];
static dm1_full_list_t full_list[2];

static DTC_T dtcs[MAX_DTC_CNT];

static int ft_dm1_get_event_id(void);

static void foton_dm1_init_list()
{
#ifdef FUNC_CAR_38
    unsigned int ii;
#endif
    memset(short_list_space, 0, sizeof(short_list_space));
    memset(full_list_space0, 0, sizeof(full_list_space0));
    memset(full_list_space1, 0, sizeof(full_list_space1));

    list_init(&short_freeList);
    list_init(&short_dataList);
    
    list_init(&full_list[0].freeList);
    list_init(&full_list[0].dataList);
    list_init(&full_list[1].freeList);
    list_init(&full_list[1].dataList);
#ifdef FUNC_CAR_38
    for(ii = 0; ii < sizeof(short_list_space) / sizeof(ft_dm1_data_t); ii++)
    {
        list_insert_before(&short_freeList, &short_list_space[ii].list);
    }
    
    for(ii = 0; ii < sizeof(full_list_space0) / sizeof(ft_dm1_data_t); ii++)
    {
        list_insert_before(&full_list[0].freeList, &full_list_space0[ii].list);
    }

    for(ii = 0; ii < sizeof(full_list_space1) / sizeof(ft_dm1_data_t); ii++)
    {
        list_insert_before(&full_list[1].freeList, &full_list_space1[ii].list);
    }
    
    return;
#endif
}

static void copy_from_list(dm1_full_list_t * full_list, list_t * src_list, unsigned int cnt)
{
#ifdef FUNC_CAR_38
    unsigned int ii, tmp;
    list_t putback_list;

    //log_o(LOG_FOTON, "in");
    if( full_list == 0 || src_list == 0 || cnt == 0 )
    {
        log_e(LOG_FOTON, "invalid param");
        return;
    }

    if( !list_count(src_list) )
    {
        log_e(LOG_FOTON, "src list has no element");
        return;
    }
    
    if( cnt > list_count(src_list) )
    {
        tmp = cnt;
        cnt = list_count(src_list);
        log_e(LOG_FOTON, "number to copy is corrected from %d to %d", tmp, cnt);
    }

    list_init(&putback_list);

    /* get elements to be copied from source into intermediate list and maintain its original order */
    for(ii = 0; ii < cnt; ii++)
    {
        list_t * node = list_get_last(src_list);
        list_insert_after(&putback_list, node);
    }
    log_o(LOG_FOTON, " %d was put into intermediate list", list_count(&putback_list));
    
    /* copy elements from intermediate list into dst list, and put all nodes back to source list */
    for(ii = 0; ii < cnt; ii++)
    {
        ft_dm1_data_t * pDst;
        ft_dm1_data_t * pSrc = list_entry(list_get_first(&putback_list), ft_dm1_data_t, list);
        list_t * node;
        
        if(list_empty(&full_list->freeList))
        {
            node = list_get_first(&full_list->dataList); /* overwrite the oldest element */
        }
        else
        {
            node = list_get_first(&full_list->freeList);
        }

        if(node == (list_t *)0)
        {
            log_e(LOG_FOTON, "no free node for dm1 copy !");
            return;
        }

        // content copy
        pDst = list_entry(node, ft_dm1_data_t, list);
        memcpy((char *)pDst + sizeof(list_t), (char *)pSrc + sizeof(list_t), sizeof(ft_dm1_data_t) - sizeof(list_t));
        
        #if 0
        log_o(LOG_FOTON, " node:0x%x, pDst:0x%x, bias:0x%x direct:0x%x, list_t:%d, bias:%d, direct:%d", node, pDst, (char *)pDst + sizeof(list_t), &(pDst->ecuNum), sizeof(list_t), sizeof(ft_dm1_data_t) - sizeof(list_t), sizeof(ft_dm1_ecu_t) * MAX_ECU_CNT );
        pDst->ecuNum = pSrc->ecuNum;
        pDst->sampleTime = pSrc->sampleTime;
        memcpy(pDst->ecus, pSrc->ecus, sizeof(ft_dm1_ecu_t) * MAX_ECU_CNT);
        #endif
        
        list_insert_before(&full_list->dataList, node);
        
        list_insert_before(src_list, &pSrc->list);
    }

    log_o(LOG_FOTON, "%d copied into full list (0x%x)", cnt, full_list);
    
    //log_o(LOG_FOTON, "out");
    
    return;
#endif
}

static dm1_full_list_t * get_idle()
{
    unsigned int ii;

    for(ii = 0; ii < sizeof(full_list) / sizeof(dm1_full_list_t); ii++)
    {
        if(full_list[ii].state == LIST_IDLE)
        {
            return &full_list[ii];
        }
    }

    return (dm1_full_list_t *)0;
}

static dm1_full_list_t * get_working()
{
    unsigned int ii;

    for(ii = 0; ii < sizeof(full_list) / sizeof(dm1_full_list_t); ii++)
    {
        if(full_list[ii].state == LIST_WORKING)
        {
            return &full_list[ii];
        }
    }

    return (dm1_full_list_t *)0;
}

static dm1_full_list_t * get_fading()
{
    unsigned int ii;

    for(ii = 0; ii < sizeof(full_list) / sizeof(dm1_full_list_t); ii++)
    {
        if(full_list[ii].state == LIST_FADING)
        {
            return &full_list[ii];
        }
    }

    return (dm1_full_list_t *)0;
}

static dm1_full_list_t * get_mature()
{
    unsigned int ii;

    for(ii = 0; ii < sizeof(full_list) / sizeof(dm1_full_list_t); ii++)
    {
        if(full_list[ii].state == LIST_MATURE)
        {
            return &full_list[ii];
        }
    }

    return (dm1_full_list_t *)0;
}

static void dm1_full_list_reset()
{
    full_list[0].state = LIST_IDLE;
    full_list[1].state = LIST_IDLE;
    log_e(LOG_FOTON, "full list all reset to IDLE state");
}

static void sample_dm1_data(ft_dm1_data_t * pData)
{
    unsigned int ii, jj;
    unsigned long long sample_time = 0;
    
    pData->ecuNum = J1939_get_ecu_cnt();      
    sample_time =   (unsigned long long)time(NULL) * (unsigned long long)1000 - (unsigned long long)8 * 3600 * 1000;
    sample_time =   (unsigned long long)((sample_time >> 56) & 0xff) << 0 | \
                    (unsigned long long)((sample_time >> 48) & 0xff) << 8 | \
                    (unsigned long long)((sample_time >> 40) & 0xff) << 16 | \
                    (unsigned long long)((sample_time >> 32) & 0xff) << 24 | \
                    (unsigned long long)((sample_time >> 24) & 0xff) << 32 | \
                    (unsigned long long)((sample_time >> 16) & 0xff) << 40 | \
                    (unsigned long long)((sample_time >> 8) & 0xff) << 48 | \
                    (unsigned long long)((sample_time >> 0) & 0xff) << 56;
    
    pData->sampleTime = sample_time;
    
    for(ii = 0; ii < J1939_get_ecu_cnt(); ii++)
    {
        pData->ecus[ii].ecuCanId = J1939_get_sa(ii);
        pData->ecus[ii].ecuAttr  = 0x00;
        pData->ecus[ii].lampState0 = J1939_get_mil_byte0(ii);
        pData->ecus[ii].lampState1 = J1939_get_mil_byte1(ii);
        pData->ecus[ii].dtcNum     = J1939_get_dtc_count(ii);

        memset(dtcs, 0, sizeof(dtcs));
        J1939_get_dtcs(ii, dtcs, sizeof(dtcs) / sizeof(DTC_T));
        for(jj = 0; jj < pData->ecus[ii].dtcNum; jj++)
        {
            pData->ecus[ii].dtc[jj].spn_lb = (dtcs[jj].spn & 0xff);
            pData->ecus[ii].dtc[jj].spn_mb = (dtcs[jj].spn >> 8 & 0xff);
            pData->ecus[ii].dtc[jj].spn_hb = (dtcs[jj].spn >> 16 & 0x07);
            pData->ecus[ii].dtc[jj].fmi    = dtcs[jj].fmi;
            pData->ecus[ii].dtc[jj].oc     = dtcs[jj].oc;
            pData->ecus[ii].dtc[jj].scm    = dtcs[jj].cm;
        }

        if(J1939_get_frame_valid(ii))
        {
            pData->ecus[ii].ecuTmo = 0;
        }
        else
        {
            pData->ecus[ii].ecuTmo = 1;
        }
    }

    return;
}

static unsigned int dtc_occur()
{
#if 0
    unsigned int ii;
    unsigned int dtcCnt = 0;
    
    for(ii = 0; ii < J1939_get_ecu_cnt(); ii++)
    {
        dtcCnt += J1939_get_dtc_count(ii);
    }

    return dtcCnt;
#else
    return (unsigned int)ft_aebs_dwarn_trigger_end();
#endif
}

static void debug_full_list(void)
{
    printf("full list 0: \r\n");
    printf("\t state:   %d, freelist cnt: %d, datalist cnt: %d \r\n", full_list[0].state, list_count(&full_list[0].freeList), list_count(&full_list[0].dataList));
    printf("\t idleCnt: %u, workCnt     : %u, wrkTick:      %u, fadeCnt:      %u \r\n", full_list[0].idleCnt, full_list[0].workCnt, full_list[0].wrkTick, full_list[0].fadeCnt);

    printf("full list 1: \r\n");
    printf("\t state:   %d, freelist cnt: %d, datalist cnt: %d \r\n", full_list[1].state, list_count(&full_list[1].freeList), list_count(&full_list[1].dataList));
    printf("\t idleCnt: %u, workCnt     : %u, wrkTick:      %u, fadeCnt:      %u \r\n", full_list[1].idleCnt, full_list[1].workCnt, full_list[1].wrkTick, full_list[1].fadeCnt);
}

static void debug_short_list(void)
{
    printf("short list: \r\n");
    printf("\t freelist cnt: %d, datalist cnt: %d \r\n", list_count(&short_freeList), list_count(&short_dataList));
}

static unsigned int not_all_busy(void)
{
    if( (full_list[0].state == LIST_FADING) || (full_list[1].state == LIST_FADING) )
    {
        return 0;
    }
    
    if( (full_list[0].state == LIST_IDLE) || (full_list[1].state == LIST_IDLE) )
    {
        return 1;
    }

    if( (full_list[0].state == LIST_WORKING) || (full_list[1].state == LIST_WORKING) )
    {
        return 1;
    }

    return 0;
}

extern void ft_dm1_print_node_cnt(void);
static int ft_dm1_dumplist(int argc, const char **argv)
{
    if (argc != 1)
    {
        shellprintf(" usage: ftdm1 [opt1]\r\n");
        return -1;
    }

    if (strlen(argv[0]) == 1)
    {
        char optChar = *(char *)argv[0];
        switch(optChar)
        {
            case 's':
            case 'S':
                debug_short_list();
                break;

            case 'f':
            case 'F':
                debug_full_list();
                break;

            case 'l':
            case 'L':
                ft_dm1_print_node_cnt();
                break;
                
            default:
                debug_short_list();
                debug_full_list();
                ft_dm1_print_node_cnt();
                break;
        }
    }

    return 0;
}

ft_dm1_pack_t* ft_dm1_get_unuse_node(list_t *list, ft_list_insert_dir dir);

#if 0
static int ft_dm1_get_dbc_data_tm_diff(int id,uint32_t time)
{
    if( id > 0)
  	{
		if (tm_get_time() <= time)
		{
			if (dbc_get_signal_from_id(id)->last_uptime > 0)
				return 0;
			else
				return 1;
		}
		else
		{
			if ((tm_get_time() - dbc_get_signal_from_id(id)->last_uptime) > time)
			{
		        return 1;		
		    }
		    else 
		    {
		        return 0;	//有报文
		    }
		}
	}
	else 
		return 1;
}
#endif

void dm1_get_time(FOTON_DM1_TIME* time, RTCTIME rtctime)
{
	time->year = rtctime.year - 2000;
	time->mon = rtctime.mon;
	time->mday = rtctime.mday;
	time->hour = rtctime.hour;
	time->min = rtctime.min;
	time->sec = rtctime.sec;
}

//大数据模型的数据格式包头
static int  ft_dm1_pack_head_abstime(uint8_t *buf,int flowid)
{
	RTCTIME time;
	uint32_t len = 0;

	//数据上报时间
//    can_get_time(uptime, &time);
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
    
	buf[len++] = FT_DM1_VERSION;	//协议主版本号
    buf[len++] = FT_DM1_MAJOR_REVERSION; 

	return len;

}

static uint32_t ft_dm1_8102(void)
{
	uint32_t len = 0;
	uint32_t tmpLen = 0, cstLen = 0, dtcSecLen = 0;
	uint32_t ecuDecNum = 0;
	unsigned int ii;
	ft_dm1_pack_t *rpt;
    uint8_t * pLenLow;
    uint8_t * pLenHigh;
    
	if(get_mature())
	{
	    list_t * node = list_get_first(&get_mature()->dataList);
        while(node)
        {
            ft_dm1_data_t * pSrc = list_entry(node, ft_dm1_data_t, list);
            int flowid = ft_dm1_get_event_id();
            
            rpt = ft_dm1_get_unuse_node(&ft_dm1_realtm_lst, node_insert_before);
            if(rpt == 0)
            {
                log_e(LOG_FOTON, "no free space for dm1 report");
                list_insert_before(&get_mature()->freeList, node);
                break;
            }

            ecuDecNum = 0;
            for(ii = 0; ii < pSrc->ecuNum; ii++)
            {
                if(pSrc->ecus[ii].ecuTmo)
                {
                    ecuDecNum++;
                }
            }
            
            len = ft_dm1_pack_head_abstime(rpt->data,flowid);

            /* customed msg id */
        	rpt->data[len++] = 0x81;
            rpt->data[len++] = 0x02;

            pLenHigh = &rpt->data[len];
            rpt->data[len++] = 0;
            pLenLow  = &rpt->data[len];
	        rpt->data[len++] = 0;

            dtcSecLen = 0;
            cstLen = sizeof(unsigned char) + sizeof(unsigned long long);

            // update ecu num, deduct inactive ones
            pSrc->ecuNum -= ecuDecNum;
	        memcpy(&rpt->data[len], (char *)pSrc + sizeof(list_t), cstLen);
	        pSrc->ecuNum += ecuDecNum;
	        
	        len += cstLen; dtcSecLen += cstLen;
	        
            for(ii = 0; ii < pSrc->ecuNum; ii++)
            {
                if(pSrc->ecus[ii].ecuTmo == 0)
                {
                    memcpy(&rpt->data[len], (char *)&(pSrc->ecus[ii]), 5);
                    len += 5; dtcSecLen += 5;
                    
                    if(pSrc->ecus[ii].dtcNum != 0)
                    {
                        tmpLen = 4 * pSrc->ecus[ii].dtcNum;
                        memcpy(&rpt->data[len], (char *)&(pSrc->ecus[ii].dtc[0]), tmpLen);
                        len += tmpLen; dtcSecLen += tmpLen; 
                    }
                }
            }

            /* rewrite the length */
            * pLenHigh = (dtcSecLen >> 8) & 0xff;
            * pLenLow  = dtcSecLen & 0xff;

	        rpt->len = len;
    
            rpt->ack = 0;
            rpt->flowid = flowid;
            rpt->cust_msgid = 0x8102;
            rpt->dir = 0xFE;

            list_insert_before(&get_mature()->freeList, node);
            node = list_get_first(&get_mature()->dataList);
        }

        // reset list to IDLE state
        dm1_full_list_t * pThis = get_mature();
        pThis->state = LIST_IDLE;
        pThis->idleCnt = 0;
        pThis->workCnt = 0;
        pThis->wrkTick = 0;
        pThis->fadeCnt = 0;
        log_o(LOG_FOTON, "[dm1] reseting full list 0x%x to idle with freelist %d, datalist %d", pThis, list_count(&pThis->freeList), list_count(&pThis->dataList));
	}
    
	return len;
}

#if 0
int ft_handle_custcom_cmd(ft_stat_t *state, uint8_t *data, int len)
{    
    uint16_t cust_id = 0;
    int flow_id = 0;


    flow_id = (*(data+6) <<16) + (*(data+7)<<8) + *(data+8);


    data += 11;
        
 //   cust_id = *(data+8) <<8 +*(data+9);
    
 //   cust_msg_len = *(data+10) <<8 +*(data+11);

    cust_id = (*data++) <<8;
    cust_id += *data++;

    log_e(LOG_FOTON,"cust_id = %d",cust_id);
    
    ft_dm1_confirm_wait(cust_id, flow_id);

    switch (cust_id)
    {
        case 0x0302:
            {
              uint8_t  evt_num ,i= 0;
              
          	  ft_dm1_pack_t *rpt;
              
              evt_num = *data++;

              for (i = 0;i<evt_num;i++)
              {
                  uint16_t evt_id = 0;
                  
                  evt_id = (*data++) <<8;
                  evt_id += *data++;
                    
                  switch (evt_id)
                  {
                      case 0x1:
                      {
                          uint32_t cfglen = 0;
                          evt_report_enable =  *data++;
                          cfglen = sizeof(evt_report_enable);
				          //cfg_set_para(CFG_ITEM_EVENT_REPOTR_ENABLE, &evt_report_enable, cfglen);
                          break;
                      }
                      
                      default:
                          data++;  
                          break;
                  }
              }
             
                
         	  rpt = ft_dm1_get_unuse_node(&ft_dm1_realtm_lst,node_insert_before);
 
         	  len = ft_dm1_pack_head_abstime(rpt->data, flow_id);
         	
         	  rpt->data[len++] = 0x03;
              rpt->data[len++] = 0x02;                //自定义消息ID
             
         	  rpt->data[len++] = 0x0;   
              rpt->data[len++] = 0x0;
              
              rpt->len = len;
              rpt->ack = 0;
              rpt->flowid = flow_id;
              rpt->cust_msgid = 0x0302;
              rpt->dir = 1;
            }
            break;
    }

    return 0;
}
#endif

int ft_dm1_cache_read(int fd, uint8_t *buf, int len)
{
    int rlen = 0;

    while (rlen < len)
    {
        /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

        if (DIAG_EMMC_OK != get_emmc_status())
        {
            log_e(LOG_FOTON, "emmc status error");
            return -2; //formatting
        }

        /* RF_BUG00118-yuzm end-> */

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

int ft_dm1_cache_write(int fd, uint8_t *buf, int len)
{
    int wlen = 0;

    while (wlen < len)
    {
        /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

        if (DIAG_EMMC_OK != get_emmc_status())
        {
            log_e(LOG_FOTON, "emmc status error");
            return -2; //formatting
        }

        /* RF_BUG00118-yuzm end-> */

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

static int ft_dm1_cache_check_sum(uint8_t *data, int len)
{
    uint8_t cs = 0;

    while (len--)
    {
        cs ^= *data++;
    }

    return cs;
}


static int ft_dm1_cache_load_info(int *index_r, int *index_w)
{
    uint8_t info[9];
    int fd;

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != dev_diag_get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -1; //formatting
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_DM1_CACHE_PATH"dm1_cache_info", O_RDONLY)) < 0)
    {
        log_e(LOG_FOTON, "open dm1_cache_info fail %s",strerror(errno));
        if(errno == 2)//No file result in fail
        {
            log_e(LOG_FOTON,"create new file");
            if((fd = open( FT_DM1_CACHE_PATH"dm1_cache_info" , O_CREAT)) >= 0)
            {
                close(fd);
            }
            if((fd = open( FT_DM1_CACHE_PATH"dm1_cache_data" , O_CREAT)) >= 0)
            {
                close(fd);
            }
        }
        *index_r = *index_w = 0;
        return 1;
    }

    if (ft_dm1_cache_read(fd, info, 9) != 9 || ft_dm1_cache_check_sum(info, 8) != info[8])
    {
        log_e(LOG_FOTON, "read dm1_cache_info fail %s",strerror(errno));
        *index_r = *index_w = 0;
        close(fd);
        return 2;
    }

    memcpy(index_r, info, 4);
    memcpy(index_w, info + 4, 4);
    close(fd);
    log_o(LOG_FOTON, "read dm1_cache_info, index_r=%d, index_w=%d", *index_r, *index_w);
    return 0;
}

static int ft_dm1_cache_save_info(int index_r, int index_w)
{
    uint8_t info[9];
    int fd;

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_DM1_CACHE_PATH"dm1_cache_info", O_RDWR | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open dm1_cache_info fail");
        return -1;
    }

    memcpy(info, &index_r, 4);
    memcpy(info + 4, &index_w, 4);
    info[8] = ft_dm1_cache_check_sum(info, 8);

    if (ft_dm1_cache_write(fd, info, 9) != 9)
    {
        log_e(LOG_FOTON, "write dm1_cache_info fail");
        close(fd);
        return -1;
    }

    close(fd);
    log_i(LOG_FOTON, "write dm1_cache_info, index_r=%d, index_w=%d", index_r, index_w);
    return 0;
}


static int ft_dm1_cache_save_pack(int fd, int index, ft_dm1_pack_t *pack)
{
    int posi = index * sizeof(ft_dm1_pack_t), size = sizeof(ft_dm1_pack_t);

    return lseek(fd, posi, SEEK_SET) < 0 || ft_dm1_cache_write(fd, (uint8_t *)pack, size) != size;
}

static int ft_dm1_cache_load_pack(int fd, int index, ft_dm1_pack_t *pack)
{
    int posi = index * sizeof(ft_dm1_pack_t), size = sizeof(ft_dm1_pack_t);

    return lseek(fd, posi, SEEK_SET) < 0 || ft_dm1_cache_read(fd, (uint8_t *)pack, size) != size;
}

static int ft_dm1_cache_load(void)
{
    int cnt = 0, fd;
    int checkLenCnt = 0;

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }
    if(ft_dm1_index_get_flag)
    {
        if(ft_dm1_cache_load_info(&ft_dm1_index_r, &ft_dm1_index_w) != 0)
        {
            log_e(LOG_FOTON,"load cache_info fail");
            return 0;
        }
        else
        {
            ft_dm1_index_get_flag = 0;
        }
    }
    
    if (ft_dm1_index_r == ft_dm1_index_w)
    {
        ft_dm1_index_r = ft_dm1_index_w = 0;
        return 0;
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_DM1_CACHE_PATH"dm1_cache_info", O_RDONLY)) < 0)
    {
        log_e(LOG_FOTON, "open dm1_cache_data fail, reset all index");
        ft_dm1_index_r = ft_dm1_index_w;
        return 0;
    }

    while (cnt < FT_DM1_CACHE_GRADE && ft_dm1_index_r != ft_dm1_index_w)
    {
        ft_dm1_pack_t *pack;
        list_t *node;

        //DAT_LOCK();
        if ((node = list_get_first(&ft_dm1_free_lst)) == NULL)
        {
            /* it should not be happened */
            log_e(LOG_FOTON, "BIG ERROR: no enough buffer to load dm1_cache.");

            while (1);
        }

        //DAT_UNLOCK();

        pack = list_entry(node, ft_dm1_pack_t, link);

        if (ft_dm1_cache_load_pack(fd, ft_dm1_index_r, pack) != 0)
        {
            log_e(LOG_FOTON, "read dm1_cache_data fail, index=%d", ft_dm1_index_r);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_dm1_index_r = ft_dm1_index_w = 0;
            //DAT_LOCK();
            list_insert_before(&ft_dm1_free_lst, node);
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
                log_e(LOG_FOTON, "read cache_data fail, index=%d", ft_dm1_index_r);
                log_e(LOG_FOTON, "reset all index, cache will lost");
                ft_dm1_index_r = ft_dm1_index_w = 0;
                list_insert_before(&ft_dm1_free_lst, node);
                ft_dm1_cache_save_info(ft_dm1_index_r, ft_dm1_index_w);
                close(fd);
                file_delete(FT_DM1_CACHE_PATH"dm1_cache_info");
                fd = 0;
                break;
            }
        }

        log_i(LOG_FOTON, "read data from dm1_cache_data, index=%d", ft_dm1_index_r);

        pack->list = &ft_dm1_delay_lst;
        pack->type = FT_RPTTYPE_DM1;

        //DAT_LOCK();
        list_insert_before(&ft_dm1_delay_lst, node);
        //DAT_UNLOCK();

        ft_dm1_index_r = (ft_dm1_index_r + 1) & FT_DM1_CACHE_MASK;
        cnt++;
    }

    if (cnt > 0)
    {
        log_i(LOG_FOTON, "read %d aebs_dwarn from dm1_cache_data", cnt);
        ft_dm1_cache_save_info(ft_dm1_index_r, ft_dm1_index_w);
    }

    close(fd);
    return cnt;
}

static int ft_dm1_cache_save(void)
{
    int cnt = 0, fd;

    if (dir_exists(FT_DM1_CACHE_PATH) == 0 &&
        dir_make_path(FT_DM1_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_FOTON, "open dm1_cache path fail, reset all index");
        ft_dm1_index_r = ft_dm1_index_w = 0;
        return 0;
    }

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_DM1_CACHE_PATH"dm1_cache_info", O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open dm1_cache_data fail, reset all index");
        ft_dm1_index_r = ft_dm1_index_w = 0;
        return 0;
    }

    while (cnt < FT_DM1_CACHE_GRADE)
    {
        ft_dm1_pack_t *pack;
        list_t *node;

        //DAT_LOCK();
        if ((node = list_get_first(&ft_dm1_delay_lst)) == NULL &&
            (node = list_get_first(&ft_dm1_realtm_lst)) == NULL)
        {
            /* it should not be happened */
            log_e(LOG_FOTON, "BIG ERROR: no enough data to save aebs_dwarn cache.");

            while (1);
        }

        //DAT_UNLOCK();

        pack = list_entry(node, ft_dm1_pack_t, link);

        if (ft_dm1_cache_save_pack(fd, ft_dm1_index_w, pack) != 0)
        {
            log_e(LOG_FOTON, "write dm1_cache_data fail, dm1_index=%d", ft_dm1_index_w);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_dm1_index_r = ft_dm1_index_w = 0;
            //DAT_LOCK();
            list_insert_before(pack->list, node);
            //DAT_UNLOCK();
            break;
        }

        log_i(LOG_FOTON, "write data to dm1_cache_data, index=%d", ft_dm1_index_w);

        //DAT_LOCK();
        list_insert_before(&ft_dm1_free_lst, node);
        //DAT_UNLOCK();

        ft_dm1_index_w = (ft_dm1_index_w + 1) & FT_DM1_CACHE_MASK;

        if (ft_dm1_index_r == ft_dm1_index_w)
        {
            log_e(LOG_FOTON, "dm1_cache_data overflow, lost index=%d", ft_dm1_index_r);
            ft_dm1_index_r = (ft_dm1_index_r + 1) & FT_DM1_CACHE_MASK;
        }

        cnt++;
    }

    if (cnt > 0)
    {
        log_i(LOG_FOTON, "write %d data to dm1_cache_data", cnt);
        ft_dm1_cache_save_info(ft_dm1_index_r, ft_dm1_index_w);
    }

    close(fd);
    return cnt;
}


int ft_dm1_cache_save_all(void)
{
    int cnt = 0, fd;

    if (dir_exists(FT_DM1_CACHE_PATH) == 0 &&
        dir_make_path(FT_DM1_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_FOTON, "open dm1_cache path fail, reset all index");
        ft_dm1_index_r = ft_dm1_index_w = 0;
        return 0;
    }

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    if(ft_dm1_index_get_flag)
    {
        if(ft_dm1_cache_load_info(&ft_dm1_index_r, &ft_dm1_index_w) != 0)
        {
            log_e(LOG_FOTON,"load cache_info fail");
            return 0;
        }
        else
        {
            ft_dm1_index_get_flag = 0;
        }
    }
    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_DM1_CACHE_PATH"dm1_cache_info", O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open dm1_cache_data fail, reset all index");
        ft_dm1_index_r = ft_dm1_index_w = 0;
        return 0;
    }

    DM1_LOCK();

    while (!list_empty(&ft_dm1_delay_lst) || !list_empty(&ft_dm1_realtm_lst))
    {
        ft_dm1_pack_t *pack;
        list_t *node = list_get_first(&ft_dm1_delay_lst);

        if (node == NULL)
        {
            node = list_get_first(&ft_dm1_realtm_lst);
        }

        pack = list_entry(node, ft_dm1_pack_t, link);

        if (ft_dm1_cache_save_pack(fd, ft_dm1_index_w, pack) != 0)
        {
            log_e(LOG_FOTON, "write dm1_cache_data fail, index=%d", ft_dm1_index_w);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_dm1_index_r = ft_dm1_index_w = 0;
            //DAT_LOCK();
            list_insert_before(pack->list, node);
            //DAT_UNLOCK();
            break;
        }

        log_i(LOG_FOTON, "write data to dm1_cache_data, index=%d", ft_dm1_index_w);

        //DAT_LOCK();
        list_insert_before(&ft_dm1_free_lst, node);
        //DAT_UNLOCK();

        ft_dm1_index_w = (ft_dm1_index_w + 1) & FT_DM1_CACHE_MASK;

        if (ft_dm1_index_r == ft_dm1_index_w)
        {
            log_e(LOG_FOTON, "dm1_cache_data overflow, lost index=%d", ft_dm1_index_r);
            ft_dm1_index_r = (ft_dm1_index_r + 1) & FT_DM1_CACHE_MASK;
        }

        cnt++;
    }

    DM1_UNLOCK();

    if (cnt > 0)
    {
        log_o(LOG_FOTON, "write %d data to dm1_cache_data", cnt);
        ft_dm1_cache_save_info(ft_dm1_index_r, ft_dm1_index_w);
    }

    close(fd);
    return cnt;
}

static int ft_dm1_get_event_id(void)
{
    static int cont = 0;
    RTCTIME time;
    static int day = 0;
	tm_get_abstime(&time);
    
    if ((cont++ > 0xffffff)||(day != time.mday))
    {
        cont = 0;
    }
    day = time.mday;
    return cont;
}

void ft_dm1_put_free(ft_dm1_pack_t *rpt)
{
    
    DM1_LOCK();
    
    list_insert_before(&ft_dm1_free_lst, &rpt->link);
    
    DM1_UNLOCK();
}

void ft_dm1_put_send(ft_dm1_pack_t *pack);

int ft_dm1_confirm_wait(int cust_msgid, int flowid)
{  
    ft_dm1_pack_t *rpt, *first_node_addr;
    
    if (NULL != (rpt = ft_dm1_get_first_pack(&ft_dm1_trans_lst)) )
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
                
                ft_dm1_ack_pack(&rpt->link);
                return 0;
            }
            ft_dm1_put_send(rpt);
            rpt = ft_dm1_get_first_pack(&ft_dm1_trans_lst);
        }
        while (first_node_addr != rpt);
        /*找完一轮，需要退出,并插回节点*/
        ft_dm1_wait_putback(rpt);
    }
    return 1;
}


ft_dm1_pack_t* ft_dm1_get_unuse_node(list_t *list, ft_list_insert_dir dir)
{
    ft_dm1_pack_t *rpt;
    list_t *node;
   
    
    if (list_empty(&ft_dm1_free_lst) && ft_dm1_cache_save() == 0)
    {
        log_e(LOG_FOTON, "cache data fail, oldest data will lost");
    }
    
    if ((node = list_get_first(&ft_dm1_free_lst)) == NULL)
    {
        if ((node = list_get_first(&ft_dm1_delay_lst)) == NULL &&
            (node = list_get_first(&ft_dm1_realtm_lst)) == NULL)
        {
            /* it should not be happened */
            log_e(LOG_FOTON, "BIG ERROR: no buffer to use for dm1.");

            while (1);
        }
    }
    log_i(LOG_FOTON,"got unused node for dm1");
    rpt = list_entry(node, ft_dm1_pack_t, link);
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

	rpt->type = FT_RPTTYPE_DM1;
    return rpt;
    
}


void ft_dm1_flush_sending(void)
{
    list_t *node;

    DM1_LOCK();

    while ((node = list_get_last(&ft_dm1_trans_lst)) != NULL)
    {
        ft_dm1_pack_t *pack = list_entry(node, ft_dm1_pack_t, link);

        list_insert_after(pack->list, &pack->link);
    }

    DM1_UNLOCK();
}


void ft_dm1_flush_realtm(void)
{
    list_t *node;

    DM1_LOCK();

    while ((node = list_get_first(&ft_dm1_realtm_lst)) != NULL)
    {
        ft_dm1_pack_t *pack = list_entry(node, ft_dm1_pack_t, link);
        pack->list = &ft_dm1_delay_lst;
        pack->type = FT_RPTTYPE_DM1;
        list_insert_before(&ft_dm1_delay_lst, &pack->link);
    }

    DM1_UNLOCK();
}

int ft_do_dm1_process(void)
{
    DM1_LOCK();
	ft_dm1_8102();
	DM1_UNLOCK();
	return 0;
}

static int ft_dm1_can_cb(uint32_t event, uint32_t arg1, uint32_t arg2)
{
	if ( (CAN_EVENT_DATAIN == event) && (ft_inf) )
	{
		int i, dtcOccur;     
		static long counter = 0;

		assert((int)arg2 > 0);
		CAN_MSG *canmsg = (CAN_MSG *) arg1;

		for( i = 0; i < arg2; i++, canmsg++ )
		{
			if (evt_report_enable)
            {         
                if (canmsg->type == 'T' )
                {
                    if ((++counter % 100) == 0)
                    {
                        DM1_LOCK();
                        counter = 0;
                        /* for debug only: start */
                        {
                            DTC_T temp_dtcs[32];
                            unsigned int ii, jj, size;
                            
                            memset(temp_dtcs, 0, sizeof(temp_dtcs));
                            for(ii = 0; ii < J1939_get_ecu_cnt(); ii++)
                            {
                                if(J1939_get_dtc_count(ii))
                                {
                                    log_i(LOG_FOTON, " ecu 0x%02x: dtccnt %d", J1939_get_sa(ii), J1939_get_dtc_count(ii));
                                    size = J1939_get_dtcs(ii, temp_dtcs, 32);
                                    for(jj = 0; jj < size; jj++)
                                    {
                                        //log_o(LOG_FOTON, "%d: 0x%x 0x%x 0x%x 0x%x", jj, temp_dtcs[jj].spn, temp_dtcs[jj].fmi, temp_dtcs[jj].oc, temp_dtcs[jj].sa);
                                    }
                                }
                            }
                        }
                        /* for debug only: end */
                        
                        /* sampling dm1 data into short list constantly: start */
                        ft_dm1_data_t * pData;
                        list_t * node;
                        
                        if(list_empty(&short_freeList))
                        {
                            node = list_get_first(&short_dataList);
                        }
                        else
                        {
                            node = list_get_first(&short_freeList);
                        }

                        if(node == (list_t *)0)
                        {
                            log_e(LOG_FOTON, "no free node for dm1 sample !");
                            DM1_UNLOCK();
                            return 0;
                        }

                        pData = list_entry(node, ft_dm1_data_t, list);
                        sample_dm1_data(pData);
                        list_insert_before(&short_dataList, node);

                        #if 0
                        if(!get_working())
                            log_o(LOG_FOTON, "[dm1] short free cnt: %d, data cnt: %d \r\n", list_count(&short_freeList), list_count(&short_dataList));
                        #endif
                        /* sampling dm1 data into short list constantly: end */
                        
                        /* sampling dm1 data into full list if error occurs: start */
                        if(get_fading())
                        {
                            copy_from_list(get_fading(), &short_dataList, 1);
                            get_fading()->fadeCnt++;
                            log_i(LOG_FOTON, "[dm1] %x, freelist: %d, datalist: %d", get_fading(), list_count(&(get_fading()->freeList)), list_count(&(get_fading()->dataList)));
                            
                            if(get_fading()->fadeCnt >= 5)
                            {
                                log_i(LOG_FOTON, "[dm1] full list 0x%x goes into mature state", get_fading());
                                get_fading()->state = LIST_MATURE;
                            }
                        }
                        
                        dtcOccur = dtc_occur();
                        //log_i(LOG_FOTON, "[dm1] dtc_occur: %d", dtcOccur);
                        if( dtcOccur && (!get_working() || (get_working()->wrkTick < 4)) && not_all_busy() )
                        {
                            if(get_working())
                            {
                                if(get_working()->workCnt < 4)
                                {
                                    copy_from_list(get_working(), &short_dataList, 1);
                                    get_working()->workCnt++;
                                    log_i(LOG_FOTON, "[dm1] full list 0x%x workCnt %d", get_working(), get_working()->workCnt);
                                }
                                get_working()->wrkTick++;
                                log_i(LOG_FOTON, "[dm1] full list 0x%x wrkTick %d", get_working(), get_working()->wrkTick);
                                log_i(LOG_FOTON, "[dm1] %x, freelist: %d, datalist: %d", get_working(), list_count(&(get_working()->freeList)), list_count(&(get_working()->dataList)));
                                
                                if(get_working()->wrkTick >= 4)
                                {
                                    log_i(LOG_FOTON, "[dm1] full list 0x%x goes into fade state (due to maxsize)", get_working());
                                    get_working()->state = LIST_FADING;
                                }
                            }
                            else
                            {
                                // copy last four and this data chunck from short list, total five frames
                                dm1_full_list_t * list = get_idle();
                                unsigned int srcCnt = list_count(&short_dataList);

                                if(list == (dm1_full_list_t *)0)
                                {
                                    log_e(LOG_FOTON, "full list used up !");
                                    dm1_full_list_reset();
                                    DM1_UNLOCK();
                                    return 0;
                                }

                                copy_from_list(list, &short_dataList, srcCnt);
                                list->idleCnt += srcCnt;
                                list->state = LIST_WORKING;
                                log_i(LOG_FOTON, "[dm1] full list 0x%x goes into work state with %d copied", list, srcCnt);
                                log_i(LOG_FOTON, "[dm1] %x, freelist: %d, datalist: %d", list, list_count(&(list->freeList)), list_count(&(list->dataList)));
                            }
                        }
                        else if(!dtcOccur /* || get_working()->wrkTick >= 10 */)
                        {
                            if(get_working())
                            {
                                log_i(LOG_FOTON, "[dm1] full list 0x%x goes into fade state (due to dtc vanish)", get_working());
                                get_working()->state = LIST_FADING;
                            }
                        }
                        else
                        {
                            
                        }
                        /* sampling dm1 data into full list if error occurs: end */
                        DM1_UNLOCK();
                    }
                }
            }
        }
		
	}
	return 0;
}

int ft_dm1_init(INIT_PHASE phase)
{
    int ret = 0,i;

    switch (phase)
    {
        case INIT_PHASE_INSIDE:
			
			list_init(&ft_dm1_realtm_lst);
            list_init(&ft_dm1_delay_lst);
            list_init(&ft_dm1_trans_lst);
            list_init(&ft_dm1_free_lst);

            for (i = 0; i < FT_MAX_DM1_NODE; i++)
            {
                list_insert_before(&ft_dm1_free_lst, &ft_dm1_mem[i].link);
            }
            
            foton_dm1_init_list();
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
            {				
                int res = 0;
                if ((res =ft_dm1_cache_load_info(&ft_dm1_index_r, &ft_dm1_index_w)) != 0)
                {
                    log_e(LOG_FOTON, "load cache_info fail");
                    if(res < 0)
                    {
                        ft_dm1_index_get_flag = 1;
                    }
                }

				ret |= can_register_callback(ft_dm1_can_cb);
                ret |= shell_cmd_register("ftdm1", ft_dm1_dumplist, "ft dm1 dump list");
               
				//cfg_get_para(CFG_ITEM_EVENT_REPOTR_ENABLE, &evt_report_enable, &cfglen);

                log_o(LOG_FOTON, "foton dm1 report inited");
                break;
            }
    }

    return ret;
}

void ft_dm1_put_back(ft_dm1_pack_t *pack)
{
    DM1_LOCK();
    list_insert_after(pack->list, &pack->link);
    DM1_UNLOCK();
}

void ft_dm1_put_send(ft_dm1_pack_t *pack)
{
    DM1_LOCK();
    list_insert_before(&ft_dm1_trans_lst, &pack->link);
    DM1_UNLOCK();
}

void ft_dm1_wait_putback(ft_dm1_pack_t *pack)
{
    DM1_LOCK();
    list_insert_after(&ft_dm1_trans_lst, &pack->link);
    DM1_UNLOCK();
}

ft_dm1_pack_t *ft_dm1_get_first_pack(list_t * list)
{
    list_t *node = NULL;
    DM1_LOCK();
    node = list_get_first(list);
    DM1_UNLOCK();
    return node == NULL ? NULL : list_entry(node, ft_dm1_pack_t, link);;
}

ft_dm1_pack_t *ft_dm1_get_last_pack(list_t * list)
{
    list_t *node = NULL;
    DM1_LOCK();

    node =  list_get_last(list);

    DM1_UNLOCK();
    return node == NULL ? NULL : list_entry(node, ft_dm1_pack_t, link);
}


void ft_dm1_ack_pack(list_t *node)
{
    DM1_LOCK();

    if (node != NULL)
    {
        list_insert_before(&ft_dm1_free_lst, node);
    }

    DM1_UNLOCK();
}


ft_dm1_pack_t *ft_dm1_get_pack(void)
{
    list_t *node;

    DM1_LOCK();

    if ((node = list_get_first(&ft_dm1_realtm_lst)) == NULL)
    {
        if( can_get_active_st() )
        {
            if (list_empty(&ft_dm1_delay_lst))
            {
                ft_dm1_cache_load();
            }

         //   node = ft_emerg ? list_get_last(&ft_delay_lst) : list_get_first(&ft_delay_lst);
         	node = list_get_last(&ft_dm1_delay_lst);
         }
    }

    DM1_UNLOCK();

    return node == NULL ? NULL : list_entry(node, ft_dm1_pack_t, link);;
}

void ft_dm1_print_node_cnt(void)
{
    unsigned int total;

    total = list_count(&ft_dm1_trans_lst) + list_count(&ft_dm1_free_lst) + list_count(&ft_dm1_realtm_lst) + list_count(&ft_dm1_delay_lst);
    
    log_o(LOG_FOTON," trans(%d) free(%d) realtm(%d) delay(%d) total(%d)", list_count(&ft_dm1_trans_lst), list_count(&ft_dm1_free_lst), \
    list_count(&ft_dm1_realtm_lst), list_count(&ft_dm1_delay_lst), total);
}

int ft_dm1_nosending(void)
{
    int ret;

    DM1_LOCK();
    ret = list_empty(&ft_dm1_trans_lst);
    DM1_UNLOCK();
    return ret;
}

