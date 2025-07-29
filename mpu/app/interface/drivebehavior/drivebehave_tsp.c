
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>
#include "dir.h"
#include "file.h"
#include "dev_api.h"
#include "diag.h"
#include "pm_api.h"
#include "drivebehave.h"

extern int g_tsp_read;
extern DRB_RET drb_store_init(void);
extern void drb_store_uninit(void);
extern DRB_RET drb_store_save(DRB_TSP_ITEM * pItem);
extern DRB_RET drb_store_load_item(DRB_TSP_ITEM * pItem);
extern void drb_store_dump(void);

#define TSP_ITEMS_MAXCNT (2)

DRB_TSP_ITEM items[TSP_ITEMS_MAXCNT];

static pthread_mutex_t drb_mutex = PTHREAD_MUTEX_INITIALIZER;
static uint64_t lastSndTime;
static uint32_t storage_on;

static uint32_t getTimeSec(void)
{
    time_t rawtime;
    time(&rawtime);
    return rawtime;
}

static uint32_t get_free_cnt(void)
{
    uint32_t ii;
    uint32_t cnt = 0;
    
    for(ii = 0; ii < TSP_ITEMS_MAXCNT; ii++)
    {
        DRB_TSP_ITEM * pItem = &items[ii];

        if((pItem->flags == NOT_OCCUPIED) || (pItem->flags == REPORTED_SUCCESS))
        {
            cnt++;
        }
    }

    return cnt;
}

static DRB_TSP_ITEM * get_one_occpied_item(void)
{
    uint32_t ii;
    
    for(ii = 0; ii < TSP_ITEMS_MAXCNT; ii++)
    {
        DRB_TSP_ITEM * pItem = &items[ii];

        if(pItem->flags == DATA_READY)
        {
            return pItem;
        }
    }

    for(ii = 0; ii < TSP_ITEMS_MAXCNT; ii++)
    {
        DRB_TSP_ITEM * pItem = &items[ii];

        if(pItem->flags == RPT_IN_PROGRESS)
        {
            return pItem;
        }
    }
    
    return NULL;
}

/* must return a valid item */
static DRB_TSP_ITEM * get_one_free_item(void)
{
    uint32_t ii;
    
    for(ii = 0; ii < TSP_ITEMS_MAXCNT; ii++)
    {
        DRB_TSP_ITEM * pItem = &items[ii];

        if((pItem->flags == NOT_OCCUPIED) || (pItem->flags == REPORTED_SUCCESS))
        {
            return pItem;
        }
    }

    for(ii = 0; ii < TSP_ITEMS_MAXCNT; ii++)
    {
        DRB_TSP_ITEM * pItem = &items[ii];

        if(pItem->flags == RPT_IN_PROGRESS)
        {
            return pItem;
        }
    }
    
    return &items[0];
}

static void clear_item(DRB_TSP_ITEM * pItem)
{
    if(pItem)
    {
        memset((char *)pItem, 0, sizeof(DRB_TSP_ITEM));
        pItem->magic = sizeof(DRB_TSP_ITEM);
    }
}

static uint32_t save_bytes(uint8_t * dstBuf, uint8_t * src, uint8_t srcLen, uint8_t srcNum)
{
    uint32_t ii, jj;
    
    for(ii = 0; ii < srcNum; ii++)
    {
        for(jj = srcLen; jj > 0; jj--)
        {
            *dstBuf = *(src + jj - 1);
            dstBuf++;
        }
        src += srcLen;
    }

    return srcLen * srcNum;
}

uint32_t drb_tsp_get_item(uint8_t * buf, uint32_t * len, uint32_t * dataTime)
{
    uint32_t ii;

    if(!g_tsp_read)
        return -1;
    
    pthread_mutex_lock(&drb_mutex);
    
    if(drb_store_init() == RET_SUCCESS)
    {
        storage_on = 1;
    }
    
    if(!lastSndTime || (tm_get_time() > lastSndTime + 5000))
    {
        DRB_TSP_ITEM * item = NULL;
        
        for(ii = 0; ii < TSP_ITEMS_MAXCNT; ii++)
        {
            DRB_TSP_ITEM * pItem = &items[ii];

            if(pItem->flags == RPT_IN_PROGRESS)
            {
                if(len && (*len >= sizeof(pItem->data) + 1))
                {
                    pItem->rptCnt++;
                    if(pItem->rptCnt > 2)
                    {
                        clear_item(pItem);
                        log_o(LOG_DRB, " send failed    on idx %u genTime %u size %u rptCnt %u", ii, pItem->genTime, pItem->dataLen, pItem->rptCnt);
                        break;
                    }
                    
                    memcpy(buf, (uint8_t *)&pItem->blkCnt, 1); buf += 1;
                    memcpy(buf, (uint8_t *)pItem->data,  pItem->dataLen);

                    *len = pItem->dataLen + 1;
                    if(dataTime)
                        *dataTime = pItem->genTime;

                    lastSndTime = tm_get_time();
                    log_o(LOG_DRB, " send retrying  on idx %u genTime %u size %u rptCnt %u", ii, pItem->genTime, pItem->dataLen, pItem->rptCnt);
                    pthread_mutex_unlock(&drb_mutex);
                    return 0;
                }
            }
        }

        for(ii = 0; ii < TSP_ITEMS_MAXCNT; ii++)
        {
            DRB_TSP_ITEM * pItem = &items[ii];

            if(pItem->flags == DATA_READY)
            {
                if(len && (*len >= sizeof(pItem->data) + 1))
                {
                    memcpy(buf, (uint8_t *)&pItem->blkCnt, 1); buf += 1;
                    memcpy(buf, (uint8_t *)pItem->data,  pItem->dataLen);
                    pItem->flags = RPT_IN_PROGRESS;

                    *len = pItem->dataLen + 1;
                    if(dataTime)
                        *dataTime = pItem->genTime;

                    pItem->rptCnt++;
                    lastSndTime = tm_get_time();
                    log_o(LOG_DRB, " send started   on idx %u genTime %u size %u rptCnt %u", ii, pItem->genTime, pItem->dataLen, pItem->rptCnt);
                    pthread_mutex_unlock(&drb_mutex);
                    return 0;
                }
            }
        }

        /* load an tsp item from storage */
        item = get_one_free_item();
        if(item)
        {
            if(drb_store_load_item(item) == RET_SUCCESS)
            {
                log_o(LOG_DRB, " item loaded   genTime %u size %u rptCnt %u", item->genTime, item->dataLen, item->rptCnt);
            }
        }
        else
        {
            log_o(LOG_DRB, " no free item slot");
        }
    }

    pthread_mutex_unlock(&drb_mutex);
    return -1;
}

void drb_tsp_confirm(void)
{
    uint32_t ii;

    pthread_mutex_lock(&drb_mutex);
    for(ii = 0; ii < TSP_ITEMS_MAXCNT; ii++)
    {
        DRB_TSP_ITEM * pItem = &items[ii];

        if(pItem->flags == RPT_IN_PROGRESS)
        {
            pItem->flags = REPORTED_SUCCESS;
            lastSndTime = 0;
            log_o(LOG_DRB, " send confirmed on idx %u genTime %u size %u rptCnt %u", ii, pItem->genTime, pItem->dataLen, pItem->rptCnt);
            pthread_mutex_unlock(&drb_mutex);
            return;
        }
    }
    
    log_e(LOG_DRB, " non gets confirmed");
    pthread_mutex_unlock(&drb_mutex);
}

uint32_t drb_tsp_push_to_buf(DRB_BLOCK * block, uint32_t cnt)
{
    uint32_t ii;
    DRB_TSP_ITEM * pItem = NULL;

    pthread_mutex_lock(&drb_mutex);
    if(drb_store_init() == 0)
    {
        storage_on = 1;
    }
    
    /* if all slots are occupied, then do a save at first to free up some slots */
    if(!get_free_cnt())
    {
        pItem = get_one_occpied_item();
        if(storage_on)
        {
            if(drb_store_save(pItem) == RET_FAILED)
            {
                log_o(LOG_DRB, " tsp item overwritten (due to save fail), genTime %u size %u rptCnt %u", pItem->genTime, pItem->dataLen, pItem->rptCnt);
            }
        }
        else
        {
            log_o(LOG_DRB, " tsp item overwritten (due to emmc not ready), genTime %u size %u rptCnt %u", pItem->genTime, pItem->dataLen, pItem->rptCnt);
        }
    }

    if(!pItem)
        pItem = get_one_free_item();
    
    if(pItem)
    {
        uint8_t * pBuf = pItem->data;

        /* do some cleaning before reuse since item may be dirty */
        clear_item(pItem);
        
        for(ii = 0 ; ii < cnt; ii++, block++)
        {
            if((block->blkId != NULL_ID) && (block->state))
            {
                log_o(LOG_DRB, " idx %u blkid %u state %u dataLen %u data 0x%x,0x%x,0x%x,0x%x", \
                                 ii, block->blkId,  block->state, block->dataLen, \
                                 block->data[0], block->data[1], block->data[2], block->data[3]);
                
                if( (block->dataLen < sizeof(DRB_COMMON)) && (block->dataLen > sizeof(DRB_COMMON) + 10) )
                {
                    log_e(LOG_DRB, " invalid .datalen (%u) of current block", block->dataLen);
                    continue;
                }
                
                pBuf += save_bytes(pBuf, (uint8_t *)&block->blkId,   2, 1);
                pBuf += save_bytes(pBuf, (uint8_t *)&block->dataLen, 1, 1);
                pBuf += save_bytes(pBuf, (uint8_t *)&block->common,  4, 6);
                pBuf += save_bytes(pBuf, (uint8_t *)block->data, 1, block->dataLen - sizeof(DRB_COMMON));
                
                pItem->dataLen += (block->dataLen + 3);
                pItem->blkCnt++;

                block->blkId = NULL_ID;
                block->state = 0;
            }
        }
        
        pItem->genTime = getTimeSec();
        pItem->rptCnt = 0;
        pItem->flags = DATA_READY;

        log_o(LOG_DRB, " %u blocks pushed, dataLen %u genTime %u", pItem->blkCnt, pItem->dataLen, pItem->genTime);
    }
    else
    {
        log_e(LOG_DRB, " no free space for this item, it will be dropped.");
    }
    
    pthread_mutex_unlock(&drb_mutex);
    return 0;
}

void drb_tsp_dump(void)
{
    uint32_t ii;
    
    pthread_mutex_lock(&drb_mutex);
    if(drb_store_init() == 0)
    {
        storage_on = 1;
    }

    log_o(LOG_DRB, " flags (0 unused, 1 ready, 2 in prog, 3 sent)");
    for(ii = 0 ; ii < TSP_ITEMS_MAXCNT; ii++)
    {
        DRB_TSP_ITEM * pItem = NULL;
        pItem = &items[ii];
        log_o(LOG_DRB, " tsp idx %02u, flags %u, blkcnt %u, dataLen %u genTime %u rptcnt %u", \
                         ii, pItem->flags, pItem->blkCnt, pItem->dataLen, pItem->genTime, pItem->rptCnt);
    }

    log_o(LOG_DRB, " ------------------------------------");
    if(storage_on)
    {
        drb_store_dump();
        log_o(LOG_DRB, " ------------------------------------");
    }
    pthread_mutex_unlock(&drb_mutex);
}

/* before going into sleep, call flush to save all buffered drb data */
void drb_tsp_flush(void)
{
    uint32_t ii;

    pthread_mutex_lock(&drb_mutex);
    if(storage_on)
    {
        for(ii = 0; ii < TSP_ITEMS_MAXCNT; ii++)
        {
            DRB_TSP_ITEM * pItem = &items[ii];

            if((pItem->flags == DATA_READY) || (pItem->flags == RPT_IN_PROGRESS))
            {
                drb_store_save(pItem);
            }
            clear_item(pItem);
        }
        
        log_o(LOG_DRB, " all items saved successfully into emmc");
    }
    else
    {
        log_o(LOG_DRB, " nothing will be saved since emmc not ready");
    }

    drb_store_uninit();
    storage_on = 0;
    pthread_mutex_unlock(&drb_mutex);
}

