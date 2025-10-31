
#include "ccs_priv.h"
#include "timer.h"
#include "J1939tp.h"

typedef struct _CCS_DATA
{
    uint8_t curTick;
    uint8_t dataValid;
    uint8_t dataLen;
    uint8_t dataBytes[CCS_CANID_MAX_BYTES];
}CCS_DATA;

static CCS_DATA datas[CCS_TBL_MAX_NUM][CCS_CANID_MAX_NUM];
static CCS_SAMPLE sample;
static uint32_t g_ticks, g_rstTime;
static struct timeval  lastTV;

void j1939_data(uint32_t pgn, uint8_t sa, uint8_t * sdu, uint32_t len)
{
    uint32_t tbl, index;
    extern uint32_t jdbg_flag;
    
    if(!ccs_tbl_get_validity())
    {
        return;
    }

    for(tbl = 0; tbl < CCS_TBL_MAX_NUM; tbl++)
    {
        if(ccs_tbl_pgnLocate(pgn, sa, tbl, &index) == R_SUCCESS)
        {
            if(jdbg_flag) log_o(LOG_CCS, " [JDBG] pgn 0x%08x cb at (tbl:%u, idx:%u), len:%u, sdu:%02x %02x %02x ...", pgn, tbl, index, len, sdu[0], sdu[1], sdu[2]);

            if(len <= CCS_CANID_MAX_BYTES)
            {
                datas[tbl][index].dataValid = 1;
                datas[tbl][index].dataLen = len;
                memcpy(datas[tbl][index].dataBytes, sdu, len);
            }
        }
    }
}

static void get_curTime(uint8_t * pBuf)
{
    struct tm timenow;
    time_t sec = lastTV.tv_sec + g_ticks;
    
    // tm_get_abstime(&time);
    localtime_r(&sec, &timenow);
    
    pBuf[0] = (timenow.tm_year + 1900) - 2000;
    pBuf[1] = timenow.tm_mon + 1;
    pBuf[2] = timenow.tm_mday;
    pBuf[3] = timenow.tm_hour;
    pBuf[4] = timenow.tm_min;
    pBuf[5] = timenow.tm_sec;
}

static void tick_curTime(void)
{
    if(!g_ticks)
    {
        struct timezone tz;
        struct tm timenow;
        
        gettimeofday(&lastTV, &tz);
        localtime_r(&lastTV.tv_sec, &timenow);
        
        ccslog_o(LOG_CCS, " [PM] time sync after wakeup (now: %02u:%02u:%02u:%02u:%02u:%02u)", (timenow.tm_year + 1900) - 2000, \
                                timenow.tm_mon + 1, timenow.tm_mday, timenow.tm_hour, timenow.tm_min, timenow.tm_sec);
    }
    
    g_ticks++;
}

void ccs_sample_init(void)
{
    j1939tp_init(&j1939_data);
}

/* called when cfg table changed */
void ccs_sample_reset(void)
{
    g_rstTime = 1;
    memset((char *)&datas, 0, sizeof(datas));
}

void ccs_sample_awake(void)
{
    g_rstTime = 1;
}

/* called when can data received */
void ccs_sample_inject(canpdu_t * pdu)
{
    uint32_t tbl, index;

    if(!ccs_tbl_get_validity())
    {
        return;
    }

    for(tbl = 0; tbl < CCS_TBL_MAX_NUM; tbl++)
    {
        if(ccs_tbl_quickLocate(pdu, tbl, &index) == R_SUCCESS)
        {
            datas[tbl][index].dataValid = 1;
            datas[tbl][index].dataLen = pdu->size;
            if(pdu->size <= CCS_CANID_MAX_BYTES){
                memcpy(datas[tbl][index].dataBytes, pdu->da08, pdu->size);
            }
        }
    }
}

/* called once every second */
void ccs_sample_tick(void)
{
    uint32_t tbl, ii;

    if(!ccs_tbl_get_validity())
    {
        return;
    }

    if(g_rstTime)
    {
        g_ticks = 0;
        g_rstTime = 0;
        memset((char *)&datas, 0, sizeof(datas));
    }
    
    tick_curTime();
    
    memset((char *)&sample, 0, sizeof(sample));
    for(tbl = 0; tbl < CCS_TBL_MAX_NUM; tbl++)
    {
        uint8_t sampled = 0;
        uint8_t idcnt = 0;
        uint32_t pos = 0;
        
        for(ii = 0; ii < CCS_CANID_MAX_NUM; ii++)
        {
            uint32_t period = ccs_tbl_getPeriod(tbl, ii);
            uint32_t canId = ccs_tbl_getCanId(tbl, ii);
            uint32_t request = ccs_tbl_getRequest(tbl, ii);
            CCS_DATA * pData = &datas[tbl][ii];
            
            if(period && ((++pData->curTick) % period == 0))
            {
                sampled = 1;
                idcnt++;

                if(pos + 4 + ((pData->dataValid) ? pData->dataLen : 1) <= CCS_MAX_DATASET_SIZE)
                {
                    sample.data_set.dataset[pos++] = canId >> 24;
                    sample.data_set.dataset[pos++] = canId >> 16;
                    sample.data_set.dataset[pos++] = canId >> 8;
                    sample.data_set.dataset[pos++] = canId;
                    
                    if(pData->dataValid)
                    {
                        sample.data_set.dataset[pos++] = pData->dataLen;
                        memcpy(&sample.data_set.dataset[pos], pData->dataBytes, pData->dataLen);
                        pos += pData->dataLen;
                    }
                    else
                    {
                        sample.data_set.dataset[pos++] = 0;
                    }
                }
                
                pData->curTick = 0;
                pData->dataValid = 0;

                /* SAE 1939 REQUEST */
                if(request)
                {
                    j1939tp_request_by_canid(canId);
                }
            }
        }

        if(sampled)
        {
            sample.data_set.version = 1;
            sample.data_set.table_idx = tbl;
            get_curTime((uint8_t *)&sample.data_set.sample_time);
            sample.data_set.idcnt = idcnt;
            sample.data_set.used_len = pos;
            
            ccs_tsp_save_sample(&sample);
        }
    }
}

void ccs_sample_clear(void)
{
    ccs_sample_reset();
}

