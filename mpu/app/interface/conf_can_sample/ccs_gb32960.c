
#define CCS_INTERFACE_GB32960 (1)

#if CCS_INTERFACE_GB32960
#include "com_app_def.h"
#include "ccs_priv.h"
#include "foton.h"

#define FT_CCS_MAJOR_VERSION CUSTOM_EXTENSION_MAJOR_VER
#define FT_CCS_VERSION       CUSTOM_EXTENSION_MINOR_VER
#define EXT_HDR_SIZE (6 + 3 + 1 + 1 + 2 + 2)

extern int sock_send_ext(int sid, uint8_t *buf, int len, void (*sync)(void));

extern uint8_t decimal_to_bcd(uint8_t);
extern uint32_t g_ccsTblClr;

static uint8_t ack_pending, nak_pending, get_pending;
static uint8_t ack_data[EXT_HDR_SIZE], nak_data[EXT_HDR_SIZE], get_data[EXT_HDR_SIZE];
static uint8_t sentCnt, delayCnt, waitCnt;

static int get_event_id(void)
{
    static int cont = 0;
    static int day = 0;
    RTCTIME time;
    
    tm_get_abstime(&time);
    if ((cont++ > 0xffffff)||(day != time.mday))
    {
        cont = 0;
    }
    
    day = time.mday;
    return cont;
}

static uint32_t getCanDataLen(CCS_SAMPLE * pSample)
{
#if 0
    uint32_t ii;
    uint32_t len = 0, offset = 0;
    
    for(ii = 0; ii < pSample->data_set.idcnt; ii++)
    {
        len += pSample->data_set.dataset[offset + 4];
        offset = len + (ii + 1) * 5;
    }

    if(len > CCS_MAX_DATASET_SIZE)
    {
        return 0;
    }

    return offset;
#else
    return pSample->data_set.used_len;
#endif
}

static void do_ack(int socket)
{
    uint8_t buf[1024];
    uint32_t gbLen;
    int len;
        
    len = ft_pack_head(0x84, 0x01, buf);

    gbLen = sizeof(ack_data);
    buf[len++] = gbLen >> 8;
    buf[len++] = gbLen;

    memcpy(buf + len, ack_data, sizeof(ack_data));
    len += sizeof(ack_data);
    
    buf[len] = ft_checksum(buf + 2, len - 2);
    len += 1;

    sock_send_ext(socket, buf, len, NULL);
    protocol_dump(LOG_FOTON, "CCS (ACK TO TSP)", buf, len, 1);
}

static void do_nak(int socket)
{
    uint8_t buf[1024];
    uint32_t gbLen;
    int len;
        
    len = ft_pack_head(0x84, 0x02, buf);

    gbLen = sizeof(nak_data);
    buf[len++] = gbLen >> 8;
    buf[len++] = gbLen;

    memcpy(buf + len, nak_data, sizeof(nak_data));
    len += sizeof(nak_data);
    
    buf[len] = ft_checksum(buf + 2, len - 2);
    len += 1;

    sock_send_ext(socket, buf, len, NULL);
    protocol_dump(LOG_FOTON, "CCS (NAK TO TSP)", buf, len, 1);
}

static void do_get(int socket)
{
    uint8_t  dataBuf[1024], buf[1024];
    uint32_t dataLen;
    uint32_t gbLen;
    int len;

    memset(dataBuf, 0, sizeof(dataBuf));
    dataLen = sizeof(dataBuf);
    
    if(ccs_tbl_get(dataBuf, &dataLen) == R_SUCCESS)
    {
        len = ft_pack_head(0x0E, 0xFE, buf);

        gbLen = sizeof(get_data) + dataLen + 6;
        buf[len++] = gbLen >> 8;
        buf[len++] = gbLen;

        *(uint8_t *)((uint32_t)get_data + sizeof(get_data) - 4) = 0x85;
        *(uint8_t *)((uint32_t)get_data + sizeof(get_data) - 3) = 0x03;
        *(uint8_t *)((uint32_t)get_data + sizeof(get_data) - 2) = (dataLen + 6) >> 8;
        *(uint8_t *)((uint32_t)get_data + sizeof(get_data) - 1) = (dataLen + 6);
        memcpy(buf + len, get_data, sizeof(get_data));
        len += sizeof(get_data);
 
        memcpy(buf + len, get_data, 6);
        len += 6;
        
        memcpy(buf + len, dataBuf, dataLen);
        len += dataLen;
        
        buf[len] = ft_checksum(buf + 2, len - 2);
        len += 1;

        sock_send_ext(socket, buf, len, NULL);
        protocol_dump(LOG_FOTON, "CCS (TBL TO TSP)", buf, len, 1);
    }
    else
    {
        len = ft_pack_head(0x0E, 0xFE, buf);

        gbLen = sizeof(get_data) + 6 + 1;
        buf[len++] = gbLen >> 8;
        buf[len++] = gbLen;

        *(uint8_t *)((uint32_t)get_data + sizeof(get_data) - 4) = 0x85;
        *(uint8_t *)((uint32_t)get_data + sizeof(get_data) - 3) = 0x03;
        *(uint8_t *)((uint32_t)get_data + sizeof(get_data) - 2) = 0;
        *(uint8_t *)((uint32_t)get_data + sizeof(get_data) - 1) = 1 + 6;
        
        memcpy(buf + len, get_data, sizeof(get_data));
        len += sizeof(get_data);

        memcpy(buf + len, get_data, 6);
        len += 6;

        buf[len] = 0; /* table num: 0 */
        len += 1;
        
        buf[len] = ft_checksum(buf + 2, len - 2);
        len += 1;

        sock_send_ext(socket, buf, len, NULL);
        protocol_dump(LOG_FOTON, "CCS (TBL NAK TO TSP)", buf, len, 1);
    }
}

static void ack(uint8_t * data, uint32_t len)
{
    ack_pending = 1;
    memcpy(ack_data, data, EXT_HDR_SIZE);
}

static void nak(uint8_t * data, uint32_t len)
{
    nak_pending = 1;
    memcpy(nak_data, data, EXT_HDR_SIZE);
}

static void get(uint8_t * data, uint32_t len)
{
    get_pending = 1;
    memcpy(get_data, data, EXT_HDR_SIZE);
}

void ccs_table_set(uint8_t * data, uint32_t len)
{
    unsigned short cusMsgId, cusMsgLen;
    uint8_t * pData = data;
    
    data += 11;    
    cusMsgId = (*data++) <<8;
    cusMsgId += (*data++);

    cusMsgLen = (*data++) <<8;
    cusMsgLen += (*data++);

    log_o(LOG_CCS," setting ccs table, cusMsgId = 0x%04x, cusMsgLen %u", cusMsgId, cusMsgLen);

    *(uint8_t *)((uint32_t)data - 2) = 0;
    *(uint8_t *)((uint32_t)data - 1) = 0;

    if((cusMsgLen == 1) && (data[0] == 0x00))
    {
        ack(pData, EXT_HDR_SIZE);
        g_ccsTblClr = 1;
    }
    else
    {
        if(ccs_tsp_tbl_parse(data, cusMsgLen) == R_SUCCESS)
        {
            ack(pData, EXT_HDR_SIZE);
        }
        else
        {
            nak(pData, EXT_HDR_SIZE);
        }
    }
    
    return;
}

void ccs_table_get(uint8_t * data, uint32_t len)
{
    ack(data, EXT_HDR_SIZE);
    get(data, EXT_HDR_SIZE);
    
    return;
}

void ccs_report_sample(int socket)
{
    uint8_t buf[1024 + 256];
    int len, flowid, ret;
    uint32_t dataLen;
    uint32_t gbLen = 0, nameLen;
    uint8_t name[256];
    CCS_SAMPLE sample;

    memset((char *)&sample, 0, sizeof(sample));

    if(ack_pending)
    {
        do_ack(socket);
        ack_pending = 0;
    }

    if(nak_pending)
    {
        do_nak(socket);
        nak_pending = 0;
    }

    if(get_pending)
    {
        do_get(socket);
        get_pending = 0;
    }

    if(delayCnt)
    {
        delayCnt--;
        return;
    }

    if(waitCnt)
    {
        waitCnt--;
        return;
    }
    
    if(ccs_tsp_get_sample(&sample) == R_SUCCESS)
    {
        log_o(LOG_CCS, " [SEQ] read (%02u:%02u:%02u) in emmc (%u)", sample.data_set.sample_time.hour, \
                                                 sample.data_set.sample_time.minute, \
                                                 sample.data_set.sample_time.second, \
                                                 sample.hdr.in_emmc);
                                                 
        len = ft_pack_head(0x0E, 0xFE, buf);

        dataLen = getCanDataLen(&sample) + 7;
        
        nameLen = sizeof(name);
        if(ccs_tbl_get_name(sample.data_set.table_idx, name, &nameLen) != R_SUCCESS)
        {
            ccslog_e(LOG_CCS, " get tbl name by idx err (%u)", sample.data_set.table_idx);
            return;
        }

        //log_o(LOG_CCS, " name (%s) nlen (%u), dLen(%u)", name, nameLen, dataLen - 7);
        //protocol_dump(LOG_FOTON, "CCS (raw)", sample.data_set.dataset, 120, 1);
        
        if(!dataLen)
        {
            ccslog_e(LOG_CCS, " dataset err (ZERO len)");
            return;
        }
        
        if(len + 15 + (1 + nameLen) + dataLen > sizeof(buf))
        {
            ccslog_e(LOG_CCS, " read (%02u:%02u:%02u) exceeds buf size", sample.data_set.sample_time.hour, \
                                                        sample.data_set.sample_time.minute, \
                                                        sample.data_set.sample_time.second);
            return;
        }
        
        gbLen = 15 + (1 + nameLen) + dataLen;
        buf[len++] = gbLen >> 8;
        buf[len++] = gbLen;
        
        buf[len++] = sample.data_set.sample_time.year;
        buf[len++] = sample.data_set.sample_time.month;
        buf[len++] = sample.data_set.sample_time.day;
        buf[len++] = sample.data_set.sample_time.hour;
        buf[len++] = sample.data_set.sample_time.minute;
        buf[len++] = sample.data_set.sample_time.second;

        flowid = get_event_id();
        buf[len++] = flowid >>16;
        buf[len++] = flowid >>8;
        buf[len++] = flowid;
        
        buf[len++] = FT_CCS_MAJOR_VERSION;
        buf[len++] = FT_CCS_VERSION;

        buf[len++] = 0x85;
        buf[len++] = 0x02;

        buf[len++] = (dataLen + nameLen + 1) >> 8;
        buf[len++] = (dataLen + nameLen + 1);

        /* cfg tbl */
        buf[len++] = nameLen;
        memcpy((char *)(buf + len), (char *)name, nameLen);
        len += nameLen;

        /* can data */
        memcpy((char *)(buf + len), (char *)(&sample.data_set.sample_time.year), dataLen);
        /* convert to bcd */
        *(char *)(buf + len + 0) = decimal_to_bcd(sample.data_set.sample_time.year);
        *(char *)(buf + len + 1) = decimal_to_bcd(sample.data_set.sample_time.month);
        *(char *)(buf + len + 2) = decimal_to_bcd(sample.data_set.sample_time.day);
        *(char *)(buf + len + 3) = decimal_to_bcd(sample.data_set.sample_time.hour);
        *(char *)(buf + len + 4) = decimal_to_bcd(sample.data_set.sample_time.minute);
        *(char *)(buf + len + 5) = decimal_to_bcd(sample.data_set.sample_time.second);
        len += dataLen;
        
        buf[len] = ft_checksum(buf + 2, len - 2);
        len += 1;
        
        ret = sock_send_ext(socket, buf, len, NULL);
        if(ret == len)
        {
            protocol_dump(LOG_FOTON, "CCS", buf, len, 1);
            sentCnt++;
            waitCnt = 2;
        }
        else
        {
            log_o(LOG_CCS, " sock_send_ext (%d)", ret);
            delayCnt = 10;
        }
        
        if(sentCnt >= 3)
        {
            ccslog_o(LOG_CCS, " [SEQ] ! confirm (%02u:%02u:%02u) in emmc (%u)", sample.data_set.sample_time.hour, \
                                                        sample.data_set.sample_time.minute, \
                                                        sample.data_set.sample_time.second, \
                                                        sample.hdr.in_emmc);
            ccs_tsp_confirm_sample();
            sentCnt = 0;
            waitCnt = 0;
        }
    }
}

void ccs_report_confirm(void)
{
    if(sentCnt)
    {
        ccs_tsp_confirm_sample();
        sentCnt = 0;
    }
    
    waitCnt = 0;
}

void ccs_sleep(void)
{
    ccs_tsp_sleep();
}

void ccs_wakeup(void)
{
    ccs_tsp_wakeup();
}

#endif

