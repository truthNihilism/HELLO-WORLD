
#include "ccs_priv.h"
#include "dev_time.h"

#define CHN_MASK  (0xC0000000)
#define CHN_SHIFT (30)

#define EXT_MASK (0x20000000)
#define EXT_SHIFT (29)

typedef struct _CCS_CAN_ID
{
    uint32_t canId;
    uint8_t  period;  /* sampling period */
    uint8_t  request; /* 1939 request*/
}CCS_CAN_ID;

typedef struct _CCS_TBL
{
    uint8_t    nameLen;
    uint8_t    nameStr[CCS_TBL_NAME_MAXLEN];
    uint8_t    idNum;
    CCS_CAN_ID ids[CCS_CANID_MAX_NUM];
}CCS_TBL;

typedef struct _CCS_TSPTBL
{
    uint8_t tblnum;
    CCS_TBL tbls[CCS_TBL_MAX_NUM];
}CCS_TSPTBL;

static uint8_t g_hasTbl, g_disable;
static CCS_TSPTBL tbl, tmp;
static uint32_t newTbl_pending, newTbl_len;
static uint8_t  newTbl[1024];
//static pthread_mutex_t tbl_mutex = PTHREAD_MUTEX_INITIALIZER;

static uint32_t get_pgn(uint32_t canid)
{
    uint32_t pgn;
    
    /* pgn contains 18 bit */
    pgn = ( canid & 0x03ffff00 ) >> 8;

    if ( (( pgn >> 8 ) & 0x000000ff) < 240 )
    {
        /* PDU1 FORMAT */
        return pgn & 0x03ff00;
    }
    else
    {
        /* PDU2 FORMAT */
        return pgn;
    }
}

#if 0
static uint32_t get_da(CAN_MSG * pMsg)
{
    uint32_t pgn;
    uint8_t  da;
    
    /* pgn contains 18 bit */
    pgn = ( pMsg->MsgID & 0x03ffff00 ) >> 8;

    if ( (( pgn >> 8 ) & 0x000000ff) < 240 )
    {
        /* PDU1 FORMAT */
        da  = pgn & 0x000000ff;
        return (da + 1);
    }
    else
    {
        /* PDU2 FORMAT */
        return 0;
    }
}
#endif

static CCS_RET tbl_parse(uint8_t * pData, uint32_t len)
{
    uint8_t ii, jj;
    uint8_t * pStart = pData;

    if(pData)
    {
        memset((char *)&tmp, 0, sizeof(tmp));
        
        tmp.tblnum = *pData; pData++;
        if(!tmp.tblnum || tmp.tblnum > 2)
        {
            ccslog_e(LOG_CCS, " tbl num err %u", tmp.tblnum);
            return R_FAILED;
        }
        
        for(ii = 0; ii < tmp.tblnum; ii++)
        {
            uint8_t nameLen = *pData;
            uint8_t idCnt;

            tmp.tbls[ii].nameLen = nameLen;
            
            memcpy((char *)tmp.tbls[ii].nameStr, pData + 1, nameLen);
            pData += (1 + nameLen);

            if(strlen((char *)tmp.tbls[ii].nameStr) != nameLen)
            {
                ccslog_e(LOG_CCS, " tbl name err, declared %u bytes but actual %u", nameLen, strlen((char *)tmp.tbls[ii].nameStr));
                return R_FAILED;
            }
            ccslog_o(LOG_CCS, " tbl (%u) name (%s)", ii, (char *)tmp.tbls[ii].nameStr);
            
            idCnt = *pData; pData++;
            tmp.tbls[ii].idNum = idCnt;
            for(jj = 0; jj < idCnt; jj++)
            {                
                tmp.tbls[ii].ids[jj].canId =   ((pData[0]<<24) & 0xFF000000) | \
                                               ((pData[1]<<16) & 0x00FF0000) | \
                                               ((pData[2]<<8 ) & 0x0000FF00) | \
                                               ( pData[3]      & 0x000000FF);
                tmp.tbls[ii].ids[jj].period  = pData[4];
                tmp.tbls[ii].ids[jj].request = pData[5] & 0x03;

#if 0
                ccslog_o(LOG_CCS, " canid:0x%08x chn:%u ext:%u period:%03u request:%u", \
                                               tmp.tbls[ii].ids[jj].canId, \
                                               (canid & CHN_MASK) >> CHN_SHIFT, \
                                               (canid & EXT_MASK) >> EXT_SHIFT, \
                                               tmp.tbls[ii].ids[jj].period, \
                                               tmp.tbls[ii].ids[jj].request);
#endif
                
                pData += 6;
                if(((uint32_t)pData - (uint32_t)pStart) > len)
                {
                    ccslog_o(LOG_CCS, " table parse interrupted (incorrect len)");
                    return R_FAILED;
                }
            }
        }

        if(((uint32_t)pData - (uint32_t)pStart) != len)
        {
            ccslog_o(LOG_CCS, " table parse interrupted (len used unmatch) %d, %d", ((uint32_t)pData - (uint32_t)pStart), len);
            return R_FAILED;
        }

        ccslog_o(LOG_CCS, " table parse done success");
        return R_SUCCESS;
    }

    return R_FAILED;
}

/* cfg table stored in flash not in emmc for a quicker load */
CCS_RET ccs_tbl_init(void)
{
    uint8_t  buf[1024];
    int len;
    int fd;
    
    /* to assure dst dir exist */
    if (!file_exists(CCS_TBL_PATH))
    {
        dir_make_path(CCS_TBL_PATH, S_IRUSR | S_IWUSR | S_IXUSR, false);
    }

    if ((fd = open(CCS_TBL_CUR_ABSPATH, O_RDWR, S_IRUSR | S_IWUSR)) < 0)
    {
        ccslog_e(LOG_CCS, " init open %s fail (%s)", CCS_TBL_CUR_ABSPATH, strerror(errno));
        return R_FAILED;
    }

    len = read(fd, (char *)buf, sizeof(buf));
    if(len <= 0)
    {
        ccslog_e(LOG_CCS, " init read tbl failed");
        close(fd);
        return R_FAILED;
    }
    
    if(tbl_parse(buf, len) == R_SUCCESS)
    {
        /* renew data structure */
        memcpy((char *)&tbl, (char *)&tmp, sizeof(tbl));
        ccs_sample_reset();
        
        ccslog_o(LOG_CCS, " switch to new table success (init).");
        g_hasTbl = 1;
    }

    close(fd);
    
    return R_SUCCESS;
}

CCS_RET ccs_tbl_parse(uint8_t * pData, uint32_t len)
{
    int fd;
    
    if(tbl_parse(pData, len) == R_SUCCESS)
    {
        /* rename current to last */
        unlink(CCS_TBL_LAST_ABSPATH);
        rename(CCS_TBL_CUR_ABSPATH, CCS_TBL_LAST_ABSPATH);
        
        /* save new to current */
        ccslog_o(LOG_CCS, " new tables: (%s, %s), saving ...", tmp.tbls[0].nameStr, tmp.tbls[1].nameStr);
        if ((fd = open(CCS_TBL_CUR_ABSPATH, O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
        {
            //ccslog_e(LOG_CCS, " open %s fail (%s)", path, strerror(errno));
            return -1;
        }

        if(write(fd, (char *)pData, len) != len)
        {
            //ccslog_e(LOG_CCS, " save item to storage failed");
            close(fd);
            return -1;
        }

        fsync(fd);
        close(fd);
        
        /* renew data structure */
        memcpy((char *)&tbl, (char *)&tmp, sizeof(tbl));
        ccs_sample_reset();
        g_hasTbl = 1;
        
        ccslog_o(LOG_CCS, " switch to new table success (tsp).");

        return R_SUCCESS;
    }

    return R_FAILED;
}

CCS_RET ccs_tbl_try_parse(uint8_t * pData, uint32_t len)
{
    if(tbl_parse(pData, len) == R_SUCCESS)
    {
        memset(newTbl, 0, sizeof(newTbl));
        memcpy(newTbl, pData, len);
        newTbl_len = len;
        newTbl_pending = 1;

        return R_SUCCESS;
    }

    return R_FAILED;
}

void ccs_tbl_parse_last(void)
{
    if(newTbl_pending)
    {
        newTbl_pending = 0;
        ccs_tbl_parse(newTbl, newTbl_len);
    }
}

uint32_t ccs_tbl_get_pending(void)
{
    return newTbl_pending;
}

CCS_RET ccs_tbl_quickLocate(canpdu_t * pdu, uint32_t tbl_idx, uint32_t * index)
{
    uint32_t jj;
    
    for(jj = 0; jj < tbl.tbls[tbl_idx].idNum; jj++)
    {
        CCS_CAN_ID * pCan = &(tbl.tbls[tbl_idx].ids[jj]);

        if((pdu->msid & (~(CHN_MASK | EXT_MASK))) == 0x18FEE6EE)
        {
            //log_o(LOG_CCS, " msgid 0x%08x", pdu->msid);
        }
        
        //if(((pCan->canId & (~(CHN_MASK | EXT_MASK))) == pdu->msid) && (pMsg->len == 8))
        if((pCan->canId & (~(CHN_MASK | EXT_MASK))) == (pdu->msid & (~(CHN_MASK | EXT_MASK))))
        {
            //log_o(LOG_CCS, " match found %u %u on msgid 0x%08x", ii, jj, pMsg->msgid);
            
            if(index)
                *index = jj;

            return R_SUCCESS;
        }
    }

    return R_FAILED;
}

CCS_RET ccs_tbl_pgnLocate(uint32_t pgn, uint8_t sa, uint32_t tbl_idx, uint32_t * index)
{
    uint32_t jj;
    
    for(jj = 0; jj < tbl.tbls[tbl_idx].idNum; jj++)
    {
        CCS_CAN_ID * pCan = &(tbl.tbls[tbl_idx].ids[jj]);

#if 0
        if(pCan->request)
            log_o(LOG_UDS, " due_canid (0x%x) due_sa (0x%x) due_pgn (0x%x) sa(0x%x) pgn(0x%x)",  pCan->canId, \
                                                                               (pCan->canId & 0x000000ff), \
                                                                               get_pgn(pCan->canId), \
                                                                               sa, pgn);
#endif
        
        //if(pCan->request && pCan->period && ((pCan->canId & 0x000000ff) == sa) && (get_pgn(pCan->canId) == pgn))
        if(pCan->request && pCan->period && (get_pgn(pCan->canId) == pgn))
        {
            //log_o(LOG_CCS, " j1939 match found %u %u on msgid 0x%08x (pgn:0x%08x, %u)", ii, jj, pCan->canId, pgn, pgn);
                            
            if(index)
                *index = jj;

            return R_SUCCESS;
        }
    }
    
    return R_FAILED;
}

uint8_t ccs_tbl_get_validity(void)
{
    return g_hasTbl && (!g_disable) && dev_is_time_syn();
}

uint32_t ccs_tbl_getPeriod(uint32_t tblIdx, uint32_t index)
{
    return tbl.tbls[tblIdx].ids[index].period;
}

uint32_t ccs_tbl_getCanId(uint32_t tblIdx, uint32_t index)
{
    return tbl.tbls[tblIdx].ids[index].canId;
}

uint32_t ccs_tbl_getRequest(uint32_t tblIdx, uint32_t index)
{
    return tbl.tbls[tblIdx].ids[index].request;
}

CCS_RET ccs_tbl_get_name(uint32_t idx, uint8_t * pName, uint32_t * pNameLen)
{
    uint32_t ii;
    
    if(g_hasTbl)
    {
        for(ii = 0; ii < tbl.tblnum; ii++)
        {
            if(ii == idx)
            {
                if(pName && pNameLen && (*pNameLen > tbl.tbls[ii].nameLen))
                {
                    memset(pName, 0, *pNameLen);
                    memcpy(pName, tbl.tbls[ii].nameStr, tbl.tbls[ii].nameLen);
                    *pNameLen = tbl.tbls[ii].nameLen;
                    
                    return R_SUCCESS;
                }
            }
        }
    }

    return R_FAILED;
}

CCS_RET ccs_tbl_get(uint8_t * pBuf, uint32_t * pLen)
{
    int fd;
    int len;

    if(g_hasTbl && pLen && pBuf)
    {
        if ((fd = open(CCS_TBL_CUR_ABSPATH, O_RDWR, S_IRUSR | S_IWUSR)) < 0)
        {
            ccslog_e(LOG_CCS, " open %s fail (%s)", CCS_TBL_CUR_ABSPATH, strerror(errno));
            return R_FAILED;
        }

        len = read(fd, (char *)pBuf, *pLen);
        if(len <= 0)
        {
            ccslog_e(LOG_CCS, " read tbl failed");
            close(fd);
            return R_FAILED;
        }
        
        *pLen = len;
        
        close(fd);
        return R_SUCCESS;
    }

    return R_FAILED;
}

void ccs_tbl_clear(void)
{
    ccslog_o(LOG_CCS, " old tables: (%s, %s), clearing ...", tbl.tbls[0].nameStr, tbl.tbls[1].nameStr);
    unlink(CCS_TBL_LAST_ABSPATH);
    rename(CCS_TBL_CUR_ABSPATH, CCS_TBL_LAST_ABSPATH);
    memset((char *)&tbl, 0, sizeof(tbl));
    g_hasTbl = 0;
}

void ccs_tbl_disable(void)
{
    g_disable = 1;
}

void ccs_tbl_enable(void)
{
    g_disable = 0;
}

void dump_table(void)
{
    uint32_t ii, jj;
    
    if(g_hasTbl)
    {
        for(ii = 0; ii < tbl.tblnum; ii++)
        {
            log_o(LOG_CCS, " nLen %u, nStr %s, idNum %u", tbl.tbls[ii].nameLen, tbl.tbls[ii].nameStr, tbl.tbls[ii].idNum);
            for(jj = 0; jj < tbl.tbls[ii].idNum; jj++)
            {
                log_o(LOG_CCS, "  - canid 0x%08x, period %u, request %u", tbl.tbls[ii].ids[jj].canId, tbl.tbls[ii].ids[jj].period, tbl.tbls[ii].ids[jj].request);
            }
        }
    }
}

