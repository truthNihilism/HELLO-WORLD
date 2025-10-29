
#include "ccs_priv.h"
#include "timer.h"

extern uint32_t g_ccsDumpAll;

static pthread_mutex_t ccs_mutex = PTHREAD_MUTEX_INITIALIZER;

static CCS_SAMPLE samples[CCS_HDR_NUM_INRAM];

static uint8_t ccsOn;

static unsigned long long get_delay;

static CCS_SAMPLE * smaller_time(CCS_SAMPLE * pSmall, CCS_SAMPLE * pOther)
{
    CCS_TIME * pNew;
    CCS_TIME * pOld;
    uint32_t ii;
    
    if(!pSmall)
    {
        return pOther;
    }

    if(!pOther)
    {
        return pSmall;
    }

    pNew = &pOther->data_set.sample_time;
    pOld = &pSmall->data_set.sample_time;
    
    for(ii = 0; ii < sizeof(CCS_TIME); ii++)
    {
        if(((uint8_t *)pNew)[ii] > ((uint8_t *)pOld)[ii])
        {
            return pSmall;
        }

        if(((uint8_t *)pOld)[ii] > ((uint8_t *)pNew)[ii])
        {
            return pOther;
        }
    }

    return pSmall;
}

static CCS_SAMPLE * get_oldest(void)
{
    uint32_t ii, savedCnt = 0;
    CCS_SAMPLE * emmcSample = NULL;
    CCS_SAMPLE * ramSample = NULL;

    /* saved samples take precedence over newly generated but not saved ones */
    for(ii = 0; ii < CCS_HDR_NUM_INRAM; ii++)
    {
        if(samples[ii].hdr.is_new && samples[ii].hdr.in_emmc)
        {
            emmcSample = smaller_time(emmcSample, &samples[ii]);
            savedCnt++;
        }
    }

    if(savedCnt > CCS_HDR_MAX_SAVED)
    {
        ccslog_e(LOG_CCS, " num of saved slots err (%u)", savedCnt);
    }
    
    if(emmcSample)
    {
        return emmcSample;
    }
    
    for(ii = 0; ii < CCS_HDR_NUM_INRAM; ii++)
    {
        if(samples[ii].hdr.is_new && !samples[ii].hdr.in_emmc)
        {
            ramSample = smaller_time(ramSample, &samples[ii]);
        }
    }

    return ramSample;
}

static CCS_SAMPLE * tsp_get_slot(void)
{
    uint32_t ii;

    for(ii = 0; ii < CCS_HDR_NUM_INRAM; ii++)
    {
        if(!samples[ii].hdr.is_new)
        {
            return &samples[ii];
        }
    }

    return (CCS_SAMPLE *)NULL;
}

static void dump_all_slots(void)
{
    uint32_t ii;

    for(ii = 0; ii < CCS_HDR_NUM_INRAM; ii++)
    {
        log_o(LOG_CCS, " %u, new %x, in_emmc %x, idx %x, %02u:%02u:%02u",   ii, \
                                                            samples[ii].hdr.is_new, \
                                                            samples[ii].hdr.in_emmc, \
                                                            samples[ii].hdr.index, \
                                                            samples[ii].data_set.sample_time.hour, \
                                                            samples[ii].data_set.sample_time.minute, \
                                                            samples[ii].data_set.sample_time.second);
    }
}

static void tsp_flush(CCS_FLUSH_RANGE range)
{
    uint32_t ii;
    CCS_RET ret = R_FAILED;

    //log_o(LOG_CCS, "in");
    
    do{
        CCS_SAMPLE * pSample = NULL;
        uint32_t emptyCnt = 0, newCnt = 0, savedCnt = 0;
        
        for(ii = 0; ii < CCS_HDR_NUM_INRAM; ii++)
        {
            if(samples[ii].hdr.is_new && !samples[ii].hdr.in_emmc)
            {
                pSample = smaller_time(pSample, &samples[ii]);
                newCnt++;
            }

            if(samples[ii].hdr.is_new && samples[ii].hdr.in_emmc)
            {
                savedCnt++;
            }

            if(!samples[ii].hdr.is_new)
            {
                emptyCnt++;
            }
        }

        if(((newCnt + savedCnt + emptyCnt) != CCS_HDR_NUM_INRAM) || (savedCnt > CCS_HDR_MAX_SAVED))
        {
            ccslog_e(LOG_CCS, " cnt of slots err (%u %u %u)", emptyCnt, newCnt, savedCnt);
        }
        
        if(pSample)
        {
            log_o(LOG_CCS, " [slot] flushing %u (%02u:%02u:%02u)", (pSample - &samples[0]), \
                                                                    pSample->data_set.sample_time.hour, \
                                                                    pSample->data_set.sample_time.minute, \
                                                                    pSample->data_set.sample_time.second);
            
            ret = ccs_storage_save(pSample);
            if(ret == R_SUCCESS)
            {
                pSample->hdr.is_new = 0; /* free this slot since it is saved */
                if(range == FLUSH_ONE)
                {
                    break;
                }
            }
            else
            {
                if(ret == R_FULL)
                {
                    ccslog_o(LOG_CCS, " emmc full");
                }
                
                pSample->hdr.is_new  = 1;
                pSample->hdr.in_emmc = 0; /* keep this slot since it is unsaved */
            }
        }
        else
        {
            break;
        }
    }while(ret == R_SUCCESS);

    //log_o(LOG_CCS, "out");
}

static CCS_RET tsp_load(CCS_LOAD_RANGE range)
{
    uint32_t ii, savedCnt = 0;
    CCS_RET ret;
    
    for(ii = 0; ii < CCS_HDR_NUM_INRAM; ii++)
    {
        if(samples[ii].hdr.is_new && samples[ii].hdr.in_emmc)
        {
            savedCnt++;
        }
    }

    for(ii = savedCnt; ii < CCS_HDR_MAX_SAVED; ii++)
    {
        CCS_SAMPLE * slot;
        
        slot = tsp_get_slot();
            
        if(!slot)
        {
            tsp_flush(FLUSH_ONE);
            slot = tsp_get_slot();
        }

        if(slot)
        {
            memset(slot, 0, sizeof(CCS_SAMPLE));
            ret = ccs_storage_get(slot);
            if(ret == R_SUCCESS)
            {
                log_o(LOG_CCS, " load one from emmc success (%02u:%02u:%02u)", \
                                                slot->data_set.sample_time.hour, \
                                                slot->data_set.sample_time.minute, \
                                                slot->data_set.sample_time.second);
                continue;
            }
            else if(ret == R_EMPTY)
            {
                ccslog_o(LOG_CCS, " load one from emmc empty");
                break;
            }
            else
            {
                ccslog_o(LOG_CCS, " load one from emmc fail");
                break;
            }
        }
    }

    return R_SUCCESS;
}

static void clear_all_data_of_old_table(void)
{
    /* clear tsp layer and storage */
    memset((char *)samples, 0, sizeof(samples));
    ccs_storage_clear();
    
    /* clear cfg table */
    ccs_tbl_clear();
    
    /* clear samples  */
    ccs_sample_clear();

    sync();
}

CCS_RET ccs_tsp_init(int phase)
{
    if(!phase)
    {        
        ccs_storage_init();
        
        ccs_tbl_init();

        ccs_sample_init();
        
        ccslog_o(LOG_CCS, " ccs tsp init done");
    }

    if(phase == 2)
    {
        uint32_t paraLen = 1;
        
        cfg_get_para(CFG_ITEM_CCS_FUNC_SWITCH, &ccsOn, &paraLen);
        log_o(LOG_CCS," ccs func switch init to %u", ccsOn);
    }
    
    return R_SUCCESS; 
}

CCS_RET ccs_tsp_tbl_parse(uint8_t * pTbl, uint32_t len)
{
    if(ccsOn)
    {
        return ccs_tbl_try_parse(pTbl, len);
    }
    else
    {
        return R_FAILED;
    }
}

void ccs_tsp_tbl_renew(void)
{
    pthread_mutex_lock(&ccs_mutex);
    clear_all_data_of_old_table();
    ccs_tbl_parse_last();
    pthread_mutex_unlock(&ccs_mutex);

    return;
}

CCS_RET ccs_tsp_save_sample(CCS_SAMPLE * pSample)
{
    CCS_SAMPLE * slot;
    
    if(!ccs_tbl_get_validity())
    {
        return R_FAILED;
    }

    pthread_mutex_lock(&ccs_mutex);
    
    slot = tsp_get_slot();
    
    if(!slot)
    {
        uint32_t cntInEmmc = ccs_storage_getcnt();

        if(cntInEmmc < CCS_MAX_HDR_NUM - 2)
        {
            tsp_flush(FLUSH_ONE);
            slot = tsp_get_slot();
        }
        else
        {
            log_o(LOG_CCS," [slot] slots in emmc nearly used up");
        }
    }
    
    if(slot)
    {
        log_o(LOG_CCS, " [slot] saving (%02u:%02u:%02u) of tbl(%u) to %u ", pSample->data_set.sample_time.hour, \
                                                                 pSample->data_set.sample_time.minute, \
                                                                 pSample->data_set.sample_time.second, \
                                                                 pSample->data_set.table_idx, \
                                                                 (slot - &samples[0]));
        
        memcpy((char *)slot, (char *)pSample, sizeof(CCS_SAMPLE));
        slot->hdr.is_new = 1;        
        pthread_mutex_unlock(&ccs_mutex);
        return R_SUCCESS;
    }
    
    ccslog_e(LOG_CCS, " [slot] sample dropped.");    
    pthread_mutex_unlock(&ccs_mutex);
    return R_FAILED;
}

CCS_RET ccs_tsp_get_sample(CCS_SAMPLE * pSample)
{
    CCS_SAMPLE * slot;
    
    if(!ccs_tbl_get_validity())
    {
        return R_FAILED;
    }

    if(get_delay)
    {
        if((tm_get_systick() > get_delay) || ccs_storage_getinit())
        {
            get_delay = 0;
            log_o(LOG_CCS, " [PM] get samples granted (storeinit:%u)", ccs_storage_getinit());
        }
        else
        {
            return R_FAILED;
        }
    }
    
    pthread_mutex_lock(&ccs_mutex);
    if(ccs_storage_getcnt())
    {
        /* load from emmc */
        tsp_load(LOAD_MAX);
    }

    slot = get_oldest();

    if(slot)
    {
        log_o(LOG_CCS, " [slot] reading from %u (%02u:%02u:%02u) of tbl(%u)",   (slot - &samples[0]), \
                                                                        slot->data_set.sample_time.hour, \
                                                                        slot->data_set.sample_time.minute, \
                                                                        slot->data_set.sample_time.second, \
                                                                        slot->data_set.table_idx);
        memcpy((char *)pSample, (char *)slot, sizeof(CCS_SAMPLE));
        //slot->hdr.is_new = 0;
        pthread_mutex_unlock(&ccs_mutex);
        return R_SUCCESS;
    }

    pthread_mutex_unlock(&ccs_mutex);

    return R_FAILED;
}

CCS_RET ccs_tsp_confirm_sample(void)
{
    uint32_t ii;
    CCS_SAMPLE * slot;
    
    pthread_mutex_lock(&ccs_mutex);
    for(ii = 0; ii < CCS_HDR_NUM_INRAM; ii++)
    {
        //char * pDstTime = (char *)&samples[ii].data_set.sample_time;

        if(samples[ii].hdr.is_new)
        {
            if((samples[ii].hdr.in_emmc != 0) && (samples[ii].hdr.in_emmc != 1))
            {
                samples[ii].hdr.is_new = 0;
                ccslog_e(LOG_CCS, " [SEQ] erase (%02u:%02u:%02u) in_emmc (%x)", samples[ii].data_set.sample_time.hour, \
                                                        samples[ii].data_set.sample_time.minute, \
                                                        samples[ii].data_set.sample_time.second, \
                                                        samples[ii].hdr.in_emmc);
            }

            if(samples[ii].hdr.index >= CCS_MAX_HDR_NUM)
            {
                samples[ii].hdr.is_new = 0;
                ccslog_e(LOG_CCS, " [SEQ] erase (%02u:%02u:%02u) emmc_index (%x)", samples[ii].data_set.sample_time.hour, \
                                                        samples[ii].data_set.sample_time.minute, \
                                                        samples[ii].data_set.sample_time.second, \
                                                        samples[ii].hdr.index);
            }

            if((samples[ii].data_set.table_idx != 0) && (samples[ii].data_set.table_idx != 1))
            {
                samples[ii].hdr.is_new = 0;
                ccslog_e(LOG_CCS, " [SEQ] erase (%02u:%02u:%02u) table_idx (%x)", samples[ii].data_set.sample_time.hour, \
                                                        samples[ii].data_set.sample_time.minute, \
                                                        samples[ii].data_set.sample_time.second, \
                                                        samples[ii].data_set.table_idx);
            }
        }

#if 0
        //if(samples[ii].hdr.is_new && (pSample->hdr.crc_ds == samples[ii].hdr.crc_ds))
        if(samples[ii].hdr.is_new && !memcmp(pDstTime, pTime, sizeof(CCS_TIME)) && (pSample->data_set.table_idx == samples[ii].data_set.table_idx))
        {
            if(samples[ii].hdr.in_emmc)
            {
                ccs_storage_confirm(&samples[ii]);
            }

            samples[ii].hdr.is_new = 0;
            log_o(LOG_CCS, " [SEQ] confirm (%02u:%02u:%02u) in emmc (%u)", samples[ii].data_set.sample_time.hour, \
                                                        samples[ii].data_set.sample_time.minute, \
                                                        samples[ii].data_set.sample_time.second, \
                                                        samples[ii].hdr.in_emmc);
            pthread_mutex_unlock(&ccs_mutex);
            return R_SUCCESS;
        }
#else
        slot = get_oldest();
        if(slot)
        {
            if(slot->hdr.in_emmc)
            {
                ccs_storage_confirm(slot);
            }

            slot->hdr.is_new = 0;
            log_o(LOG_CCS, " [SEQ] confirm (%02u:%02u:%02u) in emmc (%u)", slot->data_set.sample_time.hour, \
                                                        slot->data_set.sample_time.minute, \
                                                        slot->data_set.sample_time.second, \
                                                        slot->hdr.in_emmc);
            pthread_mutex_unlock(&ccs_mutex);
            return R_SUCCESS;
        }
#endif
    }

    pthread_mutex_unlock(&ccs_mutex);
    return R_FAILED;
}

void ccs_tsp_sleep(void)
{
    ccs_tbl_disable();
    ccslog_o(LOG_CCS, " [PM] slept");
}

void ccs_tsp_wakeup(void)
{
    get_delay = tm_get_systick() + 1000 * 20;
    ccs_sample_awake();
    ccs_tbl_enable();
    ccslog_o(LOG_CCS, " [PM] waking up");
}

void ccs_tsp_dump_all(void)
{
    uint32_t paraLen = 1;
    uint8_t  ccsSwitch;
    
    printf("\r\n");
        
    cfg_get_para(CFG_ITEM_CCS_FUNC_SWITCH, &ccsSwitch, &paraLen);
    log_o(LOG_CCS," func switch (%u)", ccsSwitch);
    
    dump_all_slots();
    dump_all_slots_in_emmc();
    dump_table();
    
    printf("\r\n");
}

void ccs_tsp_dump_samples(void)
{
    printf(" samples: \r\n");
    
    dump_all_slots();
    dump_all_slots_in_emmc();
    
    printf("\r\n");
}

void ccs_tsp_func_onoff(uint32_t onoff)
{
    pthread_mutex_lock(&ccs_mutex);
    
    if(onoff == 1)
    {
        /* switch on */
        ccsOn = 1;
    }
    
    if(onoff == 2)
    {
        /* switch off */
        clear_all_data_of_old_table();
        ccsOn = 0;
    }
    
    pthread_mutex_unlock(&ccs_mutex);
    
    cfg_set_para(CFG_ITEM_CCS_FUNC_SWITCH, &ccsOn, 1);
    ccslog_o(LOG_CCS," ccs func switch set to %u", ccsOn);
}

void ccs_tsp_tbl_clear(void)
{
    ccslog_o(LOG_CCS," ccs cfg table clearing start");
    
    pthread_mutex_lock(&ccs_mutex);
    clear_all_data_of_old_table();
    pthread_mutex_unlock(&ccs_mutex);
    
    ccslog_o(LOG_CCS," ccs cfg table cleared (due to tsp request)");
}

