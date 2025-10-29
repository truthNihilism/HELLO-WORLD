
#include "rds.h"
#include "log.h"
#include "scom_api.h"
#include "can_api.h"
#include "J1939tp.h"
#include "can.h"
#include "xpc.h"

#define CHN_MASK  (0xC0000000)
#define CHN_SHIFT (30)

#define EXT_MASK (0x20000000)
#define EXT_SHIFT (29)

typedef enum
{
    PDU1_FORMAT, /* DA present */
    PDU2_FORMAT, /* DA absent */
}J1939PDU_FORMAT;

typedef enum
{
    RECEPTION_IDLE,   /* Transfer method unknown by now */
    RECEPTION_DIRECT, /* Peer ECU sends PGN directly */
    RECEPTION_BAM,    /* Peer ECU sends PGN in BAM mode */
    RECEPTION_CMDT,   /* Peer ECU sends PGN in Connection mode */
    RECEPTION_DONE
}J1939TP_RECV_MODE;

J1939TP_TRANSFER * j1939tp_request_pgn(uint32_t, uint8_t, uint8_t, uint8_t, uint8_t, uint8_t, uint8_t);

static pthread_mutex_t tp_mutex = PTHREAD_MUTEX_INITIALIZER;

static J1939TP_TRANSFER transfers[5];

static J1939TP_CB tp_callback;

static uint32_t tp_ticks;

uint32_t jdbg_flag;

static uint32_t send_frame(uint8_t port, CAN_SEND_MSG * pMsg)
{
    int retv;
    unsigned ret;
    mpu_can_bc_msg_t msg;
    
    msg.pdu.port = port;
    msg.pdu.msid = pMsg->MsgID;
    msg.pdu.size = pMsg->DLC;
    msg.pdu.edl = 1;
    memcpy(msg.pdu.da08, pMsg->Data, pMsg->DLC);
    
    
    msg.send_type = MSG_SENDTYPE_EVENT;
    msg.cycle = 0;
    msg.fast_cycle = 1;
    msg.fast_reption = 1;
    msg.byte_order = 0;
    
    ret = xpc_call("CAN_SEND_MSG", &retv, "%u%*p%u", BC_MSG_REG_MSG, sizeof(mpu_can_bc_msg_t), (void *)&msg, sizeof(mpu_can_bc_msg_t));
    if(ret || retv)
    {
        ERROR("xpc_call j1939_snd_frame err %u, retv %d\n", ret, retv);
        return 1;
    }
    
    return 0;
}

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

static uint8_t get_sa(CAN_MSG * pMsg)
{
    return pMsg->MsgID & 0x000000ff;
}

static uint32_t get_pgn(CAN_MSG * pMsg)
{
    uint32_t pgn;
    
    /* pgn contains 18 bit */
    pgn = ( pMsg->MsgID & 0x03ffff00 ) >> 8;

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

static uint32_t get_sdu_pgn(CAN_MSG * pMsg)
{
    uint32_t pgn;
    
    /* pgn contains 18 bit */
    pgn = ( pMsg->Data[7] << 16 ) | ( pMsg->Data[6] << 8 ) | pMsg->Data[5];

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

static void deposit_tp_control(J1939TP_TRANSFER * pTrans, CAN_MSG * pMsg)
{
    pTrans->dueByteCnt = pMsg->Data[1] + pMsg->Data[2] * 255;
    pTrans->duePduCnt  = pMsg->Data[3];

    log_o(LOG_UDS, " sdu_pgn 0x%x, data0 0x%02x, dueByteCnt %u, duePduCnt %u", get_sdu_pgn(pMsg), pMsg->Data[0], pTrans->dueByteCnt, pTrans->duePduCnt);
}

static J1939TP_TRANSFER * get_trans(uint8_t port, uint32_t pgn)
{
    uint32_t ii;

    for(ii = 0; ii < sizeof(transfers)/sizeof(J1939TP_TRANSFER); ii++)
    {
        if(transfers[ii].inUse && (transfers[ii].port == port) && (transfers[ii].pgn == pgn))
        {
            return &transfers[ii];
        }
    }
    
    return NULL;
}

static void arise_bam_reception(CAN_MSG * pMsg)
{
    J1939TP_TRANSFER * pTrans;
    uint32_t canid = pMsg->MsgID;
    uint32_t pgn = get_sdu_pgn(pMsg);
    uint8_t  sa = (canid & 0x000000ff);
    uint8_t  port = pMsg->port;
    uint8_t  ext = pMsg->exten;

    if(ext)
    {
        /* find match by pgn */
        pTrans = get_trans((port - 1), pgn);
        //log_o(LOG_UDS, " pgn (%u) 0x%x, port %u", pgn, pTrans, port);
        
        if(pTrans && (pTrans->state == TP_IDLE || pTrans->state == TP_REQUESTED))
        {
            /* update reception control info */
            pTrans->dstAddr = sa;
            pTrans->myAddr = 255;
            if(jdbg_flag) log_o(LOG_UDS, " [JDBG] pTrans (0x%x) updated", pTrans->pgn);
        }
    }
}

static void send_cts(J1939TP_TRANSFER * pTrans)
{
    uint8_t cmdStr[1 + sizeof(CAN_SEND_MSG)];
    CAN_SEND_MSG msg;
    
    memset((char *)&msg, 0, sizeof(msg));
    
    msg.DLC = 8;
    msg.isRTR = 0;
    msg.isEID = 1;
    msg.MsgID = ((0x1CEC00 | pTrans->dstAddr) << 8) | pTrans->myAddr;
    msg.Data[0] = 0x11;
    msg.Data[1] = pTrans->duePduCnt;
    msg.Data[2] = 1;
    msg.Data[3] = 0xFF;
    msg.Data[4] = 0xFF;
    msg.Data[5] = pTrans->pgn & 0x000000ff;
    msg.Data[6] = (pTrans->pgn & 0x0000ff00) >> 8;
    msg.Data[7] = (pTrans->pgn & 0x00ff0000) >> 16;

    cmdStr[0] = pTrans->port;
    memcpy(&cmdStr[1], (char *)&msg, sizeof(CAN_SEND_MSG));

    send_frame(pTrans->port, &msg);
}

static J1939TP_RECV_MODE get_method(J1939TP_TRANSFER * pTrans, CAN_MSG * pMsg, uint32_t * pCnt)
{
    *pCnt = 0;

    if((pTrans->state == TP_IDLE) || (pTrans->state == TP_REQUESTED))
    {
        if(get_pgn(pMsg) == pTrans->pgn)
        {
            *pCnt = 8;
            return RECEPTION_DIRECT;
        }
        else if(get_pgn(pMsg) == 0xEC00)
        {
            if((pMsg->Data[0] == 0x20) && (get_sdu_pgn(pMsg) == pTrans->pgn))
            {
                pTrans->state = TP_RECV_BAM;
                deposit_tp_control(pTrans, pMsg);
                return RECEPTION_BAM;
            }
            
            if((pMsg->Data[0] == 0x10) && (get_sdu_pgn(pMsg) == pTrans->pgn))
            {
                pTrans->state = TP_RECV_CMDT;
                deposit_tp_control(pTrans, pMsg);
                send_cts(pTrans);
                return RECEPTION_CMDT;
            }
        }
        else
        {
            /* do nothing */
        }
    }
    else if((pTrans->state == TP_RECV_BAM) || (pTrans->state == TP_RECV_CMDT))
    {
        if(get_pgn(pMsg) == 0x00EB00)
        {
            if(pMsg->Data[0] == (pTrans->curPdu + 1))
            {
                pTrans->curPdu++;
                *pCnt = 7;
                
                //if(pTrans->curByteCnt + 7 >= pTrans->dueByteCnt)
                if(pMsg->Data[0] >= pTrans->duePduCnt)
                {
                    if(pTrans->state == TP_RECV_CMDT)
                    {
                        //send_ack(pTrans);
                    }
                    
                    *pCnt = pTrans->dueByteCnt % 7;
                    return RECEPTION_DONE;
                }

                if(pTrans->state == TP_RECV_CMDT)
                {
                    return RECEPTION_CMDT;
                }
                
                return RECEPTION_BAM;
            }
            else
            {
                log_e(LOG_UDS, " transfer seq err, expected(%u) but get(%u)", (pTrans->curPdu + 1), pMsg->Data[0]);
            }
        }
        else
        {
            log_e(LOG_UDS, " concurrent transfers from one ECU (%u)", pTrans->dstAddr);
        }
    }

    return RECEPTION_IDLE;
}

static J1939TP_TRANSFER * alloc_transfer(void)
{
    uint32_t ii;

    for(ii = 0; ii < sizeof(transfers)/sizeof(J1939TP_TRANSFER); ii++)
    {
        if(!transfers[ii].inUse)
        {
            memset((char *)&transfers[ii], 0, sizeof(J1939TP_TRANSFER));
            transfers[ii].inUse = 1;
            return &transfers[ii];
        }
    }
    
    return NULL;
}

static void cancel_transfer(J1939TP_TRANSFER * pTrans)
{
    uint32_t ii;

    for(ii = 0; ii < sizeof(transfers)/sizeof(J1939TP_TRANSFER); ii++)
    {
        if(&transfers[ii] == pTrans)
        {
            transfers[ii].inUse = 0;
            return;
        }
    }
    
    return;
}

static void grab_sdu(J1939TP_TRANSFER * pTrans, CAN_MSG * pMsg, uint32_t cnt)
{
    int ii;
    uint32_t offset;

    if(cnt <= 8 && pMsg->len == 8)
    {
        //offset = 8 - cnt;
        offset = 1;
        
        for(ii = 0; ii < cnt; ii++)
        {
            pTrans->sdu[pTrans->curByteCnt] = pMsg->Data[offset + ii];
            pTrans->curByteCnt++;
        }
    }
}

void  j1939tp_init(J1939TP_CB cb)
{
    if(!tp_callback)
        tp_callback = cb;

    log_o(LOG_UDS, " tp init done");
}

J1939TP_TRANSFER * j1939tp_request_pgn(uint32_t pgn, uint8_t sa, uint8_t da, uint8_t pri, uint8_t ext, uint8_t port, uint8_t send)
{
    uint8_t cmdStr[1 + sizeof(CAN_SEND_MSG)];
    CAN_SEND_MSG msg;
    J1939TP_TRANSFER * pTrans;
    
    memset((char *)&msg, 0, sizeof(msg));
    
    msg.DLC = 3;
    msg.isRTR = 0;
    msg.isEID = ext;
    msg.MsgID = (pri << 26) | ((0x00EA00 | da) << 8) | sa;
    msg.Data[0] = pgn & 0x000000ff;
    msg.Data[1] = (pgn & 0x0000ff00) >> 8;
    msg.Data[2] = (pgn & 0x00ff0000) >> 16;

    cmdStr[0] = port;
    memcpy(&cmdStr[1], (char *)&msg, sizeof(CAN_SEND_MSG));

    pthread_mutex_lock(&tp_mutex);
    pTrans = get_trans(port, pgn);
    if(pTrans)
    {
        if(jdbg_flag) log_o(LOG_UDS, " [JDBG] pgn (0x%05x), port %u, req reused.", pTrans->pgn, pTrans->port);
        memset((char *)pTrans, 0, sizeof(J1939TP_TRANSFER));
        pTrans->inUse = 1;
    }
    else
    {
        if(jdbg_flag) log_o(LOG_UDS, " [JDBG] pgn (0x%05x), port %u, req new.", pgn, port);
        pTrans = alloc_transfer();
    }
    
    if(pTrans)
    {
        int ret = 0;
        
        if(send)
        {
            if(jdbg_flag) log_o(LOG_UDS, " [JDBG] sending pgn (0x%05x), port %u.", pgn, port);
            ret = send_frame(port, &msg);
        }
        
        if(ret)
        {
            cancel_transfer(pTrans);

            if(jdbg_flag) log_e(LOG_UDS, " [JDBG] pgn (0x%x) request canceled (sending request failed)", pgn);
            pthread_mutex_unlock(&tp_mutex);
            return NULL;
        }
        else
        {
            pTrans->pgn = pgn;
            pTrans->reqTime = tp_ticks;
            pTrans->myAddr = sa;
            pTrans->dstAddr = da;
            pTrans->port = port;

            pTrans->state = TP_REQUESTED;

            if(jdbg_flag) log_o(LOG_UDS, " [JDBG] requested pgn (0x%x) sa (0x%x) da (0x%x) port (%u) success", pgn, sa, da, port);
            pthread_mutex_unlock(&tp_mutex);
            return pTrans;
        }
    }

    if(jdbg_flag) log_e(LOG_UDS, " [JDBG] pgn (0x%x) request canceled (too many transfers)", pgn);
    pthread_mutex_unlock(&tp_mutex);
    return NULL;
}

J1939TP_TRANSFER * j1939tp_request_by_canid(uint32_t canid)
{
    uint32_t pgn;
    uint8_t  da;
    uint8_t  sa = (canid & 0x000000ff);
    uint8_t  priority = (canid & 0x1C000000) >> 26;
    uint8_t  port = (canid & CHN_MASK) >> CHN_SHIFT;
    uint8_t  ext = (canid & EXT_MASK) >> EXT_SHIFT;
    
    /* pgn contains 18 bit */
    pgn = ( canid & 0x03ffff00 ) >> 8;

    if ( (( pgn >> 8 ) & 0x000000ff) < 240 )
    {
        /* PDU1 FORMAT */
        da  = pgn & 0x000000ff;
        pgn = pgn & 0xffffff00;

        if(jdbg_flag) log_o(LOG_UDS, " [JDBG] req pgn (0x%05x) in PDU1 fmt (id: 0x%08x), port %u", pgn, canid, port);
        
        return j1939tp_request_pgn(pgn, sa, da, priority, !ext, port, 1);
    }
    else
    {
        /* PDU2 FORMAT */
        if(jdbg_flag) log_o(LOG_UDS, " [JDBG] req pgn (0x%05x) in PDU2 fmt (id: 0x%08x), port %u", pgn, canid, port);
        
        return j1939tp_request_pgn(pgn, sa, 255, priority, !ext, port, 1);
    }
}

void j1939tp_inject_tick(void)
{
    uint32_t ii;

    pthread_mutex_lock(&tp_mutex);
    
    if(tp_ticks % 10 == 0)
    {
        for(ii = 0; ii < sizeof(transfers)/sizeof(J1939TP_TRANSFER); ii++)
        {        
            if(transfers[ii].inUse)
            {
                transfers[ii].waitCnt++;
                if(transfers[ii].waitCnt > 5 * 10) /* 5 second timeout */
                {
                    if(jdbg_flag) log_o(LOG_UDS, " [JDBG] pgn (0x%05x) request at %u closed (timeout)", transfers[ii].pgn, ii);
                    transfers[ii].inUse = 0; /* 500ms elapsed on an existing transfer, then do a TP close */
                }
            }
        }
    }
    
    tp_ticks++;
    pthread_mutex_unlock(&tp_mutex);
    return;
}

void j1939tp_inject_canframe(CAN_MSG * pMsg)
{
    uint32_t ii;

    pthread_mutex_lock(&tp_mutex);
    
    if(!pMsg->exten)
    {
        pthread_mutex_unlock(&tp_mutex);
        return;
    }

    if( (get_da(pMsg) && ((get_da(pMsg) - 1) == 255)) && (get_pgn(pMsg) == 0x00EC00) )
    {
        arise_bam_reception(pMsg);
    }

    for(ii = 0; ii < sizeof(transfers)/sizeof(J1939TP_TRANSFER); ii++)
    {
#if 0
        if(transfers[ii].inUse)
            log_o(LOG_UDS, " pgn (0x%x), ii %u, %u, %u", get_pgn(pMsg), ii, pMsg->port, transfers[ii].port);
#endif

        if(transfers[ii].inUse && (pMsg->port == transfers[ii].port + 1))
        {
#if 0
            log_o(LOG_UDS, " pgn (0x%x) due_pgn (0x%x) in", get_pgn(pMsg), transfers[ii].pgn);
            log_o(LOG_UDS, " sa %u, due_sa %u, da %u, due_da %u", get_sa(pMsg), transfers[ii].dstAddr, get_da(pMsg), (uint32_t)transfers[ii].myAddr);
#endif
            if(((transfers[ii].dstAddr != 255) ? (get_sa(pMsg) == transfers[ii].dstAddr) : 1) && \
                (get_da(pMsg) ? ((get_da(pMsg) - 1) == (uint32_t)transfers[ii].myAddr) : 1))
            {
                uint32_t cnt = 0;
                J1939TP_RECV_MODE ret;

                ret = get_method(&transfers[ii], pMsg, &cnt);
                
                if(cnt)
                {
                    grab_sdu(&transfers[ii], pMsg, cnt);
                }

                if(ret == RECEPTION_DIRECT || ret == RECEPTION_DONE)
                {
                    /* callback to upper layer */
                    tp_callback(transfers[ii].pgn, transfers[ii].dstAddr, transfers[ii].sdu, transfers[ii].curByteCnt);
                    
                    /* tear down current transfer */
                    transfers[ii].state = TP_IDLE;
                    transfers[ii].inUse = 0;
                }
            }
        }
    }

    pthread_mutex_unlock(&tp_mutex);
}

uint32_t j1939tp_get_pgn(uint32_t msgid)
{
    uint32_t pgn;
    
    /* pgn contains 18 bit */
    pgn = ( msgid & 0x03ffff00 ) >> 8;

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

