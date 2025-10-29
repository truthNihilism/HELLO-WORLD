#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <pthread.h>
#include <inttypes.h>
#include <arpa/inet.h>
#include "protocol.h"
#include "predef.h"
#include "init.h"
#include "lock.h"
#include "systime.h"
#include "error.h"
#include "log.h"
#include "shell.h"
#include "task.h"
#include "can.h"
#include "param.h"
#include "sock.h"
#include "gb32960.h"
#include "emmc.h"
#include "rtc.h"
#include "commonapi/ModuleParamerClientImpl.h"
#include "commonapi/ModuleGNSSClientImpl.h"
#include "commonapi/ModulePMClientImpl.h"
#include "pwdg.h"
#include "systime.h"
#include "commonapi/ModuleModemNetDialClientImpl.h"
#include "gl_fun_config.h"
#include "inst_se.h"
#include "nm_api.h"
#include "cfg_api.h"
#include "sock_api.h"
#include "timer.h"
#include "dev_api.h"
#include "foton_extend.h"

#define PROT_LOGIN 0x01
#define PROT_REPORT 0x02
#define PROT_REISSUE 0x03
#define PROT_LOGOUT 0x04
#define PROT_HBEAT 0x07
#define PROT_CALTIME 0x08

#define PROT_ACTIVE 0x09
#define PROT_ACTIVE_ACK 0x0A

#define PROT_QUREY 0x80
#define PROT_SETUP 0x81
#define PROT_CONTRL 0x82

#define GB_FORCESLEEPTIME      180*1000

typedef struct
{
    /* protocol status */
    int online;
    int wait;
    int socket;
    int retry;
    uint64_t waittime;
    uint8_t rcvbuf[1024];
    int rcvlen;
    int rcvstep;
    int datalen;
    uint32_t contime;
    /* static status */
    uint32_t active;
    int login;
    int suspend;
    int caltime;
    int can;
    uint32_t network;
    int allow_sleep;
    int allow_logout;
    uint64_t forcesleep_timestamp;
    int errtrig;
    // char        ifrn_name[SOCK_MAX_IFRNLEN];
    char emmc_hascheck;
    int emmc_status;
    int pwdg_id;
} gb_stat_t;

typedef struct 
{
    char vin[18];
    svr_addr_t svr_addr;
    uint16_t timeout;
    uint16_t regintv;
    uint16_t regdate;
    uint16_t regseq;
    char iccid[21];
    char battcode[64];
    uint32_t gb_version;
}gb_para_t;



typedef struct
{
    int device;
    int acteved;
    lock_t raw_lock[1];
} gb_lock_t;

static uint16_t gb_regdate = 0;
static uint16_t gb_regseq = 1;
static uint16_t dbc_reload = 0;
static uint8_t logout_cnt = 0;

static pthread_mutex_t gb_prot_mtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t gb_emmcst_mtx;

#define GB_LOCK()      pthread_mutex_lock(&gb_prot_mtx)
#define GB_UNLOCK()    pthread_mutex_unlock(&gb_prot_mtx)


static gb_stat_t state;
static gb_para_t gb_para;


// DECLARE_SOCK(GBSOCK, SOCK_TYPE_SYNCTCP,NULL,SOCK_APNID_PUBLIC);

#define GB_SERVR_TIMEOUT (1000 * gb_para.timeout)
#define GB_LOGIN_INTV (1000 * gb_para.regintv)
#define GB_SOCKET_RSVD 1024

static int thr_get_pm_st(void);
void gb_do_logout_check(void);


#if 0
static int  net_GetIpAddresByURL(NET_APN_TYPE apnid, const char *url,char *ip,unsigned ip_len)
{
    ERROR_CHECK((apnid < NET_APN_MAX && url != NULL), return -1, "Invaild param");
    INFOR("URL: %s", url);
    comapi_net_add_auto_iproutelist_t net_s;
    comapi_net_url_to_ip_t net_r;
    
    uint32_t out_data_len;
    memset(&net_r, 0, sizeof(net_r));
    memset(&net_s, 0, sizeof(net_s));
    net_s.header.msgid = NMCOMAPI_MSG_TYPE_ADD_AUTO_IPROUTELIST;
    net_s.header.msglen = sizeof(net_s);
    if(inet_addr(url) != INADDR_NONE)
    {
        INFOR("src string is ip:%s!",url);
        if(ip_len > strlen(url))
        {
            memcpy(ip,url,strlen(url));
            net_s.type = NET_IP;
        }
        else return -4;
    }
    else net_s.type = NET_URL;

    net_s.apnid = NET_APN_2;
    ERROR_CHECK(sizeof(net_s.msg) >= strlen(url), return -1, "Err: not enough space");
    strcpy(net_s.msg, url);
    out_data_len = sizeof(net_r);
    INFOR("nslookup Net url:%s",net_s.msg);
    ERROR_CHECK(moduleModemNetDial_comdata_sendrecv_call((uint8_t *)&net_s, sizeof(net_s), \
    (uint8_t *)&net_r,&out_data_len) == 0, return -1, "Get Net ip failed");
    
    if(net_r.header.recv)
    {
        INFOR("net_r->header.recv:%u",net_r.header.recv);
        return -2;
    }
    if(net_s.type == NET_URL)
    {
        INFOR("Get Net ip:%s",net_r.ip);
        if(strlen(net_r.ip) >= ip_len)return -2;
        strcpy(ip, net_r.ip);
    }
    return 0;
}
#endif

int get_gb_version()
{
    return gb_para.gb_version;
}


int gb_sign(uint8_t *inbuf, int inbuflen, uint8_t *data)
{
    uint8_t outbuf[2048] = {0};
    unsigned int outbuflen = 0;
    int len = 0;

    outbuflen = sizeof(outbuf);
    if((0 == inst_se_get_sm2_sign_with_za(inbuf, inbuflen, outbuf, &outbuflen)) && (64 == outbuflen))
    {
        data[len++] = 0x01;

        data[len++] = 32 >> 8;
        data[len++] = 32;
        memcpy(data + len, outbuf, 32);
        len += 32;

        data[len++] = 32 >> 8;
        data[len++] = 32;
        memcpy(data + len, outbuf+32, 32);
        len += 32;
    }
    else
    {
        data[len++] = 0;
        data[len++] = 0;
        len += 2;
        ERROR("get sm2 sign error!");
    }
    
    return len;
}

static int
gb_reset(gb_stat_t *state)
{
    sock_close_ext(state->socket);
    state->wait = 0;
    state->online = 0;
    state->retry = 0;
    state->waittime = 0;
    state->rcvstep = -1;
    state->rcvlen = 0;
    state->datalen = 0;
    return 0;
}


static int
gb_makeup_pack(gb_stat_t *state, uint8_t *input, int len, int *uselen)
{
    int rlen = 0;

    while (len--)
    {
        if ((input[rlen] == '#' && input[rlen + 1] == '#') || (input[rlen] == '$' && input[rlen + 1] == '$'))
        {
            state->rcvlen = 0;
            state->datalen = 0;
            state->rcvstep = 0;
        }

        state->rcvbuf[state->rcvlen++] = input[rlen++];

        switch (state->rcvstep)
        {
        case 0: /* read head */
            if (state->rcvlen == 22)
            {
                state->rcvstep = 1;
            }

            break;

        case 1: /* read data length */
            state->datalen = state->datalen * 256 + input[rlen - 1];

            if (state->rcvlen == 24)
            {
                state->rcvstep = 2;
            }

            break;

        case 2: /* read data */
            if (state->rcvlen == 24 + state->datalen)
            {
                state->rcvstep = 3;
            }

            break;

        case 3: /* check sum */
            state->rcvstep = -1;
            *uselen = rlen;
            return 0;

        default: /* unknown */
            state->rcvlen = 0;
            state->datalen = 0;
            break;
        }
    }

    *uselen = rlen;
    return -1;
}
static int 
gb_checksum(uint8_t *data, int len)
{
    uint8_t cs = 0;

    while (len--)
    {
        cs ^= *data++;
    }

    return cs;
}


static int
gb_handle_query(gb_stat_t *state, uint8_t *data, int len)
{
    return 0;
}

static int
gb_handle_setup(gb_stat_t *state, uint8_t *data, int len)
{
    return 0;
}


int
gb_handle_control(void)
{
    if((!gb_para.svr_addr.url[3]) || (!gb_para.svr_addr.port))
    {
        return -1;
    }

    return 0;
}

static int
gb_do_checksock(gb_stat_t *state)
{
    if ((gb_para.svr_addr.port == 0xffff) || (!gb_para.svr_addr.url[0]) || state->allow_sleep)
    {
        return -1;
    }

    if (sock_status_ext(state->socket) == SOCK_STAT_CLOSED)
    {
        static uint64_t time = 0;

        if (!state->suspend &&
            (time == 0 || tm_get_time() - time > GB_SERVR_TIMEOUT))
        {
            INFOR("start to connect with server");

            if (sock_open_ext(NM_PRIVATE_NET,state->socket, gb_para.svr_addr.url, gb_para.svr_addr.port) != 0)
            {
                INFOR("open socket failed, retry later");
            }

            time = tm_get_time();
        }
    }
    else if (sock_status_ext(state->socket) == SOCK_STAT_OPENED)
    {
        if (sock_error(state->socket) || sock_sync(state->socket))
        {
            ERROR("socket error, reset protocol");
            gb_reset(state);
        }
        else
        {
            return 0;
        }
    }

    return -1;
}

static void gb_ack_active(gb_stat_t *state, uint8_t *data, int len)
{  
    uint8_t status_code, info_code;
    
    if (state->wait != PROT_ACTIVE_ACK)
    {
        ERROR("unexpected record acknowlage");
        return;
    }

    state->wait = 0;

    status_code = data[0];
    info_code = data[1];

    if((1 == status_code) || ((2 == status_code) && (1 == info_code)))
    {
        uint8_t tmp_g6_active_flag = 0; 
                    
        state->active = 1;
        
        if((0 == param_get_by_id_u8(GB_CFG_ACTIVE,&tmp_g6_active_flag)) &&
            (state->active != tmp_g6_active_flag))
        {
            param_set_by_id_u8(GB_CFG_ACTIVE, state->active , 1);
        }
            
        INFOR("tbox active is succeed");
    }
    else
    {
        DEBUG("tbox active is is failed(0x%02x, 0x%02x)", status_code, info_code);
    }
}

static int
gb_do_receive(gb_stat_t *state)
{
    int ret = 0, rlen;
    uint8_t rcvbuf[1024], *input = rcvbuf;

    if ((rlen = sock_recv_ext(state->socket, rcvbuf, sizeof(rcvbuf))) < 0)
    {
        ERROR("socket recv error: %s,%d, reset protocol", ERRSTR,rlen);
        gb_reset(state);
        return -1;
    }

    // protocol_dump((char *)rcvbuf, rlen, 0);

    while (ret == 0 && rlen > 0) {
        int uselen, type, ack, dlen;
        uint8_t *data;

        if (gb_makeup_pack(state, input, rlen, &uselen) != 0)
        {
            break;
        }

        rlen -= uselen;
        input += uselen;
        protocol_dump((char *)state->rcvbuf, state->rcvlen, 0);

        if (state->rcvbuf[state->rcvlen - 1] !=
            gb_checksum(state->rcvbuf + 2, state->rcvlen - 3))
        {
            ERROR("Packet checksum error");
            continue;
        }

        type = state->rcvbuf[2];
        ack = state->rcvbuf[3];
        dlen = state->rcvbuf[22] * 256 + state->rcvbuf[23];
        data = state->rcvbuf + 24;

        switch (type)
        {
        case PROT_LOGIN:
            if (state->wait != PROT_LOGIN)
            {
                ERROR("unexpected login acknowlage");
                break;
            }

            state->wait = 0;
            if (ack != 0x01)
            {
                ERROR("login is rejected");
                break;
            }

            state->online = 1;
            state->allow_logout = 0;

            if (state->login)
            {
                inspe_gb_data_flush_sending();
                inspe_gb_data_flush_realtm();
            }
            else
            {
                inspe_gb_data_clear_report();
                inspe_gb_data_clear_error();
                state->login = 1;
            }

            if (++gb_regseq > 65531)
            {
                gb_regseq = 1;
            }

            {
                uint32_t reginf = (gb_regdate << 16) + gb_regseq;
                param_set_by_id_u64(CFG_ITEM_GB32960_REGSEQ, reginf,0);
            }

            INFOR("login is succeed");
            break;
        case PROT_ACTIVE_ACK :
            INFOR("recv active ack");
            gb_ack_active(state, data, dlen);
            ret = -1;
            break;
        case PROT_REPORT:
        case PROT_REISSUE:
            break;

        case PROT_LOGOUT:
            if (state->wait != PROT_LOGOUT)
            {
                ERROR("unexpected logout acknowlage");
                break;
            }

            if (ack != 0x01)
            {
                ERROR("logout is rejected!");
                break;
            }

            INFOR("logout is succeed");
            gb_reset(state);
            state->login = 0;
            state->allow_sleep = 1;
            ret = -1;
            break;

        case PROT_CALTIME:
            if (state->wait != PROT_CALTIME)
            {
                ERROR("unexpected time-calibration acknowlage");
                break;
            }

            if (ack != 0x01)
            {
                ERROR("time-calibration is rejected!");
                break;
            }

            state->wait = 0;
            state->caltime = 0;
            DEBUG("time-calibration succeed");
            break;

        case PROT_QUREY:
            INFOR("receive query command");
            ret = gb_handle_query(state, data, dlen);
            break;

        case PROT_SETUP:
            INFOR("receive setup command");
            ret = gb_handle_setup(state, data, dlen);
            break;

        case PROT_CONTRL:
            INFOR("receive control command");
          //  ret = gb_handle_control(state, data, dlen);
            break;

        default:
            INFOR("receive unknown packet");
            break;
        }
    }

    return ret;
}


static int
gb_pack_head(int type, int dir, uint8_t *buf)
{
    int len = 0;

    if(get_gb_version() == GB_VERSION_2025)
    {
        buf[len++] = '$';
        buf[len++] = '$';
    }
    else
    {
        buf[len++] = '#';
        buf[len++] = '#';
    }

    buf[len++] = type;
    buf[len++] = dir;

    /* vin number */
    memcpy(buf + len, gb_para.vin, 17);
    len += 17;
    /* encryption mode : */
    /* 0x01 : NONE */
    /* 0x02 : RSA */
    /* 0x03 : AES128 */
    buf[len++] = 0x01;

    return len;
}

static int
gb_pack_active(uint8_t *buf)
{
    int len = 0, plen, pos;
    uint8_t *signbuf = NULL;
    uint8_t g6_seid[16] = {0};
    uint8_t g6_pubkey[64] = {0};
    int g6_seid_len = 0;
    int g6_pubkey_len = 0;

    g6_seid_len = inst_se_get_seid(g6_seid);
    g6_pubkey_len = inst_se_get_pubkey(g6_pubkey);

    if((g6_seid_len == 16) || (g6_pubkey_len == 64) || (strlen(gb_para.vin) == 17))
    {
        DEBUG("start to record to server");
    }
    else
    {
        ERROR("record error[seid_len=%u pubkey_len=%u vin_len=%u]", g6_seid_len, g6_pubkey_len, (strlen(gb_para.vin)));
        return -1;
    }

    RTCTIME abstime;
    //rtc_gettime(&time, &msec);
    tm_get_abstime(&abstime);

    DEBUG("GB32960 pack active data,time: %u/%u/%u %u:%u:%u", abstime.year,abstime.mon,abstime.mday,abstime.hour,abstime.min,abstime.sec);

    /* header */
    pos = gb_pack_head(PROT_ACTIVE, 0xfe, buf);

    /* jump length */
    len = pos + 2;

    signbuf = buf + len;
    /* time */
    buf[len++] = abstime.year % 100;
    buf[len++] = abstime.mon;
    buf[len++] = abstime.mday;
    buf[len++] = abstime.hour;
    buf[len++] = abstime.min;
    buf[len++] = abstime.sec;

    /* seid */
    memcpy(buf + len, g6_seid, 16);
    len += 16;

    /* pub key */
    buf[len++] = 64 >> 8 ;
    buf[len++] = 64 ;
    memcpy(buf + len, g6_pubkey, 64);
    len += 64;

    /* vin */
    memcpy(buf + len, gb_para.vin, 17);
    len += 17;

    /* sign */
    len += gb_sign(signbuf, (buf + len) - signbuf, buf + len);

    /* adjust length */
    plen = len - pos - 2;
    buf[pos++] = plen >> 8;
    buf[pos++] = plen;
    /* check sum */
    buf[len] = gb_checksum(buf + 2, len - 2);

    return len + 1;
}



static int
gb_pack_login(uint8_t *buf)
{
    int len = 0, tmp, plen, pos;
    RTCTIME abstime;
    //rtc_gettime(&time, &msec);
    tm_get_abstime(&abstime);
   // DEBUG("GB32960 pack login data,time: %s", RTC_STR(time));

    DEBUG("GB32960 pack login data,time: %u/%u/%u %u:%u:%u", abstime.year,abstime.mon,abstime.mday,abstime.hour,abstime.min,abstime.sec);

    if (gb_regdate != abstime.mon * 100 + abstime.mday)
    {
        uint32_t reginf;
        gb_regdate = abstime.mon * 100 + abstime.mday;
        gb_regseq = 1;
        reginf = (gb_regdate << 16) + gb_regseq;
        param_set_by_id_u64(CFG_ITEM_GB32960_REGSEQ, reginf,0);
    }

    /* header */
    pos = gb_pack_head(PROT_LOGIN, 0xfe, buf);

    /* jump length */
    len = pos + 2;

    /* time */
    buf[len++] = abstime.year % 100;
    buf[len++] = abstime.mon;
    buf[len++] = abstime.mday;
    buf[len++] = abstime.hour;
    buf[len++] = abstime.min;
    buf[len++] = abstime.sec;

    /* serial number */
    buf[len++] = gb_regseq >> 8;
    buf[len++] = gb_regseq;

    /* iccid */
    param_get_by_id_string(PARA_CFG_SIM_ICCID,(char *)gb_para.iccid,sizeof(gb_para.iccid));
    if (strlen(gb_para.iccid) < 18)
    {
        ERROR("Fail to get ICCID");
    }
    memcpy(buf + len, gb_para.iccid, 20);
    len += 20;

    /* support only one battery  */
    buf[len++] = 1;

    if(get_gb_version() == GB_VERSION_2016)
    {
        /* battery code */
        tmp = strlen(gb_para.battcode);
        buf[len++] = tmp;
        memcpy(buf + len, gb_para.battcode, tmp);
        len += tmp;
    }
    else if(get_gb_version() == GB_VERSION_2025)
    {
        buf[len++] = 1;
        memcpy(buf + len, gb_para.battcode, 24);
        len += 24;
    }

    /* adjust length */
    plen = len - pos - 2;
    buf[pos++] = plen >> 8;
    buf[pos++] = plen;

    /* check sum */
    buf[len] = gb_checksum(buf + 2, len - 2);

    return len + 1;
}


static int
gb_pack_logout(uint8_t *buf)
{
    int len = 0, tmp;

    RTCTIME abstime;
    //rtc_gettime(&time, &msec);
    tm_get_abstime(&abstime);
    //DEBUG("GB32960 pack logout data,time: %s", RTC_STR(time));
    DEBUG("GB32960 pack login data,time: %u/%u/%u %u:%u:%u", abstime.year,abstime.mon,abstime.mday,abstime.hour,abstime.min,abstime.sec);

    tmp = gb_regseq == 1 ? 65531 : gb_regseq - 1;

    len = gb_pack_head(PROT_LOGOUT, 0xfe, buf);

    /* length */
    buf[len++] = 0;
    buf[len++] = 8;

    /* time */
     /* time */
    buf[len++] = abstime.year % 100;
    buf[len++] = abstime.mon;
    buf[len++] = abstime.mday;
    buf[len++] = abstime.hour;
    buf[len++] = abstime.min;
    buf[len++] = abstime.sec;

    /* serial number */
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    buf[len] = gb_checksum(buf + 2, len - 2);

    return len + 1;
}

static int
gb_do_wait(gb_stat_t *state)
{
    if (!state->wait)
    {
        return 0;
    }

    if (time_ms64() - state->waittime > GB_SERVR_TIMEOUT)
    {
        if (state->wait == PROT_LOGIN)
        {
            state->wait = 0;
            ERROR("login time out, retry later");
            gb_reset(state);
        }
        else if (++state->retry > 3)
        {
            if (state->wait == PROT_LOGOUT)
            {
                state->login = 0;
                state->allow_sleep = 1;
            }

            ERROR("communication time out, reset protocol");
            gb_reset(state);
        }
        else if (state->wait == PROT_LOGOUT)
        {
            uint8_t buf[256];
            int len, res;

            ERROR("logout time out, retry [%d]", state->retry);

            len = gb_pack_logout(buf);
            res = sock_send_ext(state->socket, buf, len, NULL);
            protocol_dump((char *)buf, len, 1);

            if (res < 0)
            {
                ERROR("socket send error, reset protocol");
                gb_reset(state);
            }
            else
            {
                state->waittime = time_ms64();
            }
        }
    }

    return -1;
}

static int
gb_do_active(gb_stat_t *state)
{
    if(get_gb_version() == GB_VERSION_2016)
    {
        return 0;
    }
    if (state->active)
    {
        return 0;
    }
    if (state->waittime == 0 || time_ms64() - state->waittime > GB_LOGIN_INTV)
    {
        uint8_t buf[256];
        int len, res;

        ERROR("Start to active into server");

        len = gb_pack_active(buf);
        res = sock_send_ext(state->socket, buf, len, NULL);
        protocol_dump((char *)buf, len, 1);

        if (res < 0)
        {
            ERROR("Socket send error: %s, reset protocol", ERRSTR);
            gb_reset(state);
        }
        else
        {
            state->wait = PROT_ACTIVE_ACK;
            state->waittime = time_ms64();
        }
    }

    return -1;
}



static int
gb_do_login(gb_stat_t *state)
{
    if (state->online)
    {
        return 0;
    }
    if (state->waittime == 0 || time_ms64() - state->waittime > GB_LOGIN_INTV)
    {
        uint8_t buf[256];
        int len, res;

        ERROR("Start to log into server");

        len = gb_pack_login(buf);
        res = sock_send_ext(state->socket, buf, len, NULL);
        protocol_dump((char *)buf, len, 1);

        if (res < 0)
        {
            ERROR("Socket send error: %s, reset protocol", ERRSTR);
            gb_reset(state);
        }
        else
        {
            state->wait = PROT_LOGIN;
            state->waittime = time_ms64();
        }
    }

    return -1;
}

static int
gb_do_logout(gb_stat_t *state)
{
    if ((!state->can && inspe_gb_data_nosending()) || state->allow_logout)
    {
        uint8_t buf[256];
        int len, res;

        DEBUG("Start to log out from server");
        logout_cnt++;
        len = gb_pack_logout(buf);
        res = sock_send_ext(state->socket, buf, len, NULL);
        protocol_dump((char *)buf, len, 1);
        if (res < 0)
        {
            ERROR("Socket send error: %s, reset protocol", ERRSTR);
            gb_reset(state);
        }
        else
        {
            state->wait = PROT_LOGOUT;
            state->waittime = time_ms64();
        }
        return -1;
    }
    return 0;
}

static int
gb_do_suspend(gb_stat_t *state)
{
    if (state->suspend && inspe_gb_data_nosending())
    {
        ERROR("communication is suspended");
        gb_reset(state);
        return -1;
    }
    return 0;
}

static int
gb_pack_report(uint8_t *buf, gb_pack_t *rpt)
{
    int len;
    // uint8_t *signbuf = NULL;
    len = gb_pack_head(rpt->type, 0xfe, buf);
 
    // signbuf = buf + len;
    
    /* data length */
    buf[len++] = rpt->len >> 8;
    buf[len++] = rpt->len;

    /* report data */
    memcpy(buf + len, rpt->data, rpt->len);
    len += rpt->len;

    // /* gb sign */ 签名信息需要加入到数据单元长度
    // if(get_gb_version() == GB_VERSION_2025)
    // {
    //     buf[len++] = 0xFF;//签名数据开始标识
    //     len += gb_sign(signbuf, (buf + len) - signbuf, buf + len);
    // }

    /* check sum */
    buf[len] = gb_checksum(buf + 2, len - 2);
    return len + 1;
}

static int
gb_do_report(gb_stat_t *state)
{
    gb_pack_t *rpt;
    uint8_t buf[3280];
    if (state->allow_sleep) return 0;
    if ((rpt = inspe_gb_data_get_pack()))
    {
        int len, res;
        DEBUG("Start to send report to server...");

        len = gb_pack_report(buf, rpt);
        res = sock_send_ext(state->socket, buf, len, inspe_gb_data_ack_pack);
        DEBUG("Report data time tag: %04u-%02u-%02u  %02u:%02u:%02u",
              buf[24] + 2000,
              buf[25],
              buf[26],
              buf[27],
              buf[28],
              buf[29]);
        DDUMP("Report>>>>>>>>>>>>>up>>>>>>>>>>>>>>>", buf, len);
        DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
        if (res > 0) {
            inspe_gb_data_put_send(rpt);
            return 0;
        }

        if (res < 0)
        {
            ERROR("socket send error, reset protocol");
            inspe_gb_data_put_back(rpt);
            gb_reset(state);
            return -1;
        }
        else if (res == 0)
        {
            ERROR( "unack list is full, send is canceled");
            inspe_gb_data_put_back(rpt);
        }
        else
        {
            inspe_gb_data_put_send(rpt);
        }

        return 0;
    }

    return 0;
}

// extern void gb_data_update_gnss(GNSS_DATA *gnss_info_p);

static int  gb_check_emmc_st_proc(gb_stat_t *state)
{
	/*确认EMMC状态*/
    uint8_t emmcSt = 0;

	/*调用一次emmc检查*/
	emmcSt = emmc_st();
	INFOR("emmc_status check once, emmcSt: %d",emmcSt);
	pthread_mutex_lock(&gb_emmcst_mtx);
	if(state->emmc_status != emmcSt)
	{
	    /*更新状态*/
		ERROR("emmc_status change!!!, emmcSt: %d, last_emmcSt: %d",emmcSt,state->emmc_status);
	    state->emmc_status = emmcSt;
	}
    pthread_mutex_unlock(&gb_emmcst_mtx);
	return 0;
}

static int gb_emmc_check(gb_stat_t *state)  
{
	/*重启或者每次唤醒均执行一次EMMC状态检查*/
    if(!state->emmc_hascheck)
    {
       state->emmc_hascheck = 1;
	   gb_check_emmc_st_proc(state);
    }
	return 0;
}

static int gb_emmc_status_reset(void)
{
    pthread_mutex_lock(&gb_emmcst_mtx);
	state.emmc_hascheck = 0;
	state.emmc_status = EMMC_ST_UNKNOWN;
    pthread_mutex_unlock(&gb_emmcst_mtx);
	return 0;
}

int gb_get_emmc_status(void)
{
    int st;
    pthread_mutex_lock(&gb_emmcst_mtx);
    st = state.emmc_status;
    pthread_mutex_unlock(&gb_emmcst_mtx);
	return st;
}


static void poll_timer_2s(unsigned time_ms)
{
    static unsigned tiemr_tag = 0;
   if((thr_get_pm_st() == PM_M_SLEEPIND)
       || (thr_get_pm_st() == PM_M_POWEROFFIND))return;
       
    if(((time_ms > tiemr_tag) &&((time_ms - tiemr_tag) > 2000))
        || ((tiemr_tag == 0) || (time_ms < tiemr_tag)))
    {
        tiemr_tag = time_ms;
        param_get_by_id_u32(PARA_CFG_NET_APN2_ACT,&state.network);
        #if 0
         GNSS_DATA gnss_info;
        unsigned size = sizeof(gnss_info);
        memset(&gnss_info,0,size);
       
        int ret = moduleGNSS_get_gnss_state_call((uint8_t *)&gnss_info, &size);
        if(!ret)
        {
            gb_data_update_gnss(&gnss_info);
        }
        else ERROR("gb moduleGNSS_get_gnss_state_call is fail:%d.\n",ret) ;
        #endif
        gb_emmc_check(&state);
    }
}

void gb32960_can_st(int act)
{
    GB_LOCK();
    state.can = act;
    if(act)state.allow_sleep = 0;
    else state.allow_sleep = !state.online;
    GB_UNLOCK();
}

static void
cancb_gb32960_parse(unsigned event, long arg1, long arg2)
{
    if (event == CANEV_DATA)
    {
        
    }
    else if (event == CANEV_ACTIVE)
    {
        gb32960_can_st(1);
        INFOR("CAN is active");
    }
    else if (event == CANEV_DEACTIVE)
    {
        gb32960_can_st(0);
        INFOR("CAN is deactive");
    }
    else
    {
    }
}
DECLARE_CANCB(gb32960_parse);
static int 
gb_handle_sleep(gb_stat_t *state)
{
    inspe_gb_cache_save_all();
    return 0;
}

static int 
gb_handle_poweroff(gb_stat_t *state)
{
    // send_logout;
    // wait_logout_res;
    inspe_gb_cache_save_all();
    return 0;
}

// static pthread_mutex_t pm_st_mtx ;
// #define PM_ST_LOCK()    pthread_mutex_lock(&pm_st_mtx)
// #define PM_ST_UNLOCK()  pthread_mutex_unlock(&pm_st_mtx)
extern uint8_t pm_pmst;

 int pwdg_food_check(unsigned int event)
{

    if(pm_pmst == PM_MS_WKUP) 
    {
        return 1;
    }
    else
    {
        return 0;
    } 
}

static int thr_get_pm_st(void)
{
    int st;
    st = pm_pmst;

    return st;
}

// static void modulePM_Pm_state_subscribe_cb_func(const uint8_t *data,uint32_t *data_len)
// {
//     static uint8_t last_mode = PM_MS_WKUP;
//     PM_STRUCT info;

//     memcpy((char *)&info, (char *)data, *data_len);
//     if((info.sleep_mode != last_mode) && (info.sleep_mode == PM_MS_WKUP))
// 		pwdg_food(state.pwdg_id,PWDG_TIMEOUT_MAX);
//     PM_ST_LOCK();
//     pm_pmst = info.sleep_mode;
//     PM_ST_UNLOCK();
//     if(info.sleep_mode == last_mode)
//     {
//         return;
//     }
//     WARNN("modulePM_Pm_state_subscribe_cb_func,sleep_mode:%d",info.sleep_mode);
   
//     last_mode = info.sleep_mode;
// }

static void pm_st_check(gb_stat_t *state)
{
    //PM_STRUCT info;
    static uint8_t last_pmst = 0;

    if(last_pmst == pm_pmst)return;
    switch(pm_pmst)
    {
        case PM_MS_WKUP:
            INFOR("GB32960 module is wakeup...");
            {
                state->allow_sleep = 0;
                state->forcesleep_timestamp = 0;
                cancb_normal_mode();
				gb_set_wake_stamptimes();
            }
        break;
        case PM_M_POWEROFFIND:
        case PM_M_REQREBOOT:
            INFOR("GB32960 module go to poweroff... ");
            {
                gb_handle_poweroff(NULL);
                state->allow_sleep = !state->online;
                gb_emmc_status_reset();
            }
        break;
        case PM_M_REQPOWEROFF:
        {
            INFOR("GB32960 module poweroff req...");
        }
        break;
        case PM_M_REQSLEEP:
        {
            INFOR("GB32960 module req sleep... ");
            state->allow_sleep = 1;
            gb_handle_sleep(NULL);
        }
        break;
        case PM_M_SLEEPIND:
            gb_handle_sleep(NULL);
            gb_emmc_status_reset();
            gb_reset(state);
            cancb_sleep_mode();
            INFOR("GB32960 module going to sleep...");
        break;
    }

    last_pmst = pm_pmst;
}

static int
paramcb_gb(unsigned int paramid, paramer_struct *arg1, unsigned int arg2)
{
    if(!arg1)
    {
        ERROR("gb paramer callback arg1 is null !");
        return -1;
    }

    paramer_struct *gb_param = arg1;

    switch(paramid)
    {
        case PARA_CFG_ID_VIN:
            if(strlen((char*)gb_param->val_s) != 17)break;
            strcpy(gb_para.vin,(char*)gb_param->val_s);
            GB_LOCK();
            gb_reset(&state);
            GB_UNLOCK();
        break;
        case GB_CFG_INSPECTION_URL:
            strcpy(gb_para.svr_addr.url,(char*)gb_param->val_s);
            GB_LOCK();
            gb_reset(&state);
            GB_UNLOCK();
        break;
        case GB_CFG_INSPECTION_PORT:
            gb_para.svr_addr.port = gb_param->val_u;
            GB_LOCK();
            gb_reset(&state);
            GB_UNLOCK();
        break;
        case GB_CFG_BATCODE:
        if(strlen((char*)gb_param->val_s) >= sizeof(gb_para.battcode))break;
            strcpy(gb_para.battcode,(char*)gb_param->val_s);
            GB_LOCK();
            gb_reset(&state);
            GB_UNLOCK();
        break;
        case PARA_CFG_DBC_PATH:
             dbc_reload = 1;
        break;
        case PARA_CFG_NET_APN2_ACT:
        {
            state.network = gb_param->val_u;  
            INFOR("gb_insp data network:%u", state.network);  
            gb_reset(&state);
            break;
        }
        case PARA_CFG_EMMC_ST:
        if(state.emmc_status != ( unsigned char)gb_param->val_u)
        {
            INFOR("gb emmc_st:%d, new emmc_st:%llu",state.emmc_status,gb_param->val_u);
            pthread_mutex_lock(&gb_emmcst_mtx);
            state.emmc_status = gb_param->val_u;
            pthread_mutex_unlock(&gb_emmcst_mtx);
        }
        break;
        case PARA_CFG_GB_VERSION:
        if(get_gb_version() != ( unsigned char)gb_param->val_u)
        {
            INFOR("gb version tpye:%u, new gb version:%llu",gb_para.gb_version,gb_param->val_u);
            GB_LOCK();
            gb_reset(&state);
            gb_para.gb_version = gb_param->val_u;
            GB_UNLOCK();
        }
        break;
        case GB_CFG_ACTIVE:
        {
            INFOR("gb_insp data active:%u", state.active);  
            state.active = gb_param->val_u;
            // GB_LOCK();
            // gb_reset(&state);
            // GB_UNLOCK();
        }
        break;
        default:break;

    }
    return 0;
}
DECLARE_PARAMCB(gb);

int gb_creat_socket(void)
{
    uint32_t gb_pki_flag = 0;
    param_get_by_id_u32(GB_CFG_INSPECTION_PKI_ENABLE, &gb_pki_flag);

    if(gb_pki_flag)//使用PKI连平台
    {
        INFOR("use pki connect !!!");
        if ((state.socket = sock_create("GB", SOCK_TYPE_GMSSL_PEER)) < 0)
        {
            INFOR("create socket failed, thread exit");
            return -1;
        }
    }
    else//不使用PKI连平台
    {
        INFOR("normal connect !!!");
        if ((state.socket = sock_create("GB", SOCK_TYPE_SYNCTCP)) < 0)//SOCK_TYPE_SYNCTCP SOCK_TYPE_GMSSL_PEER
        {
            ERROR("create socket failed, thread exit");
            return -1;
        }
    }
    return 0;
}

static void task_GB(void)
{
    int ret =0;
    state.pwdg_id = pwdg_register_callback(pwdg_food_check,"task_GB ");
    param_get_by_id_u32(PARA_CFG_NET_APN2_ACT,&state.network);
    do {
        task_sleep(500);
    } while(gb_creat_socket());
    
    while (1) {
       // param_register_client();

        // if(dbc_reload){
        //     dbc_reload = 0;
        //     char dbcpath[256]={0};
        //     if(!param_get_by_id_string(GB_CFG_DBC_PATH, dbcpath,(unsigned int)sizeof(dbcpath)))
        //         reload_dbc(dbcpath); 
        // } 
        pwdg_food(state.pwdg_id,PWDG_TIMEOUT_MAX);
        // GB_LOCK();
        pm_st_check(&state);
        poll_timer_2s(time_msec());
        if(state.can)state.allow_sleep = 0;
        if (state.network && gb_para.svr_addr.url[0]&&gb_para.svr_addr.port && gb_para.gb_version ) {
            ret = gb_do_checksock(&state) ||
                  gb_do_receive(&state) ||
                  gb_do_wait(&state) ||
                  gb_do_active(&state) || 
                  gb_do_login(&state) ||
                  gb_do_suspend(&state) ||
                  gb_do_report(&state) ||
                  gb_do_logout(&state);
            (void)ret;
        }

        // GB_UNLOCK();
        
        task_sleep(100);
    }
}
DECLARE_TASK(GB,TASK_TYPE_EXTERN);
static int init_GB(void)
{	
	int ret = 0;
    int emmc_stat = 0;
    // PM_STRUCT info;
    // unsigned int len = 0;
    memset(&state, 0, sizeof(state));
    state.allow_sleep = 1;
    memset(&gb_para, 0, sizeof(gb_para));
    paramcb_resigster((paramcb_t *)PARAMCB_NODE(gb),1);
    param_register_client();
    
    moduleModemNetDial_register_client("ModuleNET_Client_GB");
    moduleGNSS_register_client("ModuleGNSS_Client_GB");
    // modulePM_register_client("ModulePM_register_GB");
    // modulePM_Pm_state_subscribe(modulePM_Pm_state_subscribe_cb_func);
    

    emmc_stat = emmc_st();
    pthread_mutex_lock(&gb_emmcst_mtx);
    state.emmc_status  = emmc_stat;
    pthread_mutex_unlock(&gb_emmcst_mtx);
    INIT_INFO("get emmc_status:%u",state.emmc_status);
    param_get_by_id_string(GB_CFG_BATCODE, gb_para.battcode,sizeof(gb_para.battcode));
    param_get_by_id_string(GB_CFG_INSPECTION_URL, gb_para.svr_addr.url,sizeof(gb_para.svr_addr.url));

    param_get_by_id_u32(PARA_CFG_GB_VERSION, &gb_para.gb_version);
    param_get_by_id_u32(GB_CFG_ACTIVE, &state.active);
    if(param_get_by_id_u16(GB_CFG_INSPECTION_PORT, &gb_para.svr_addr.port))
    {
        INIT_INFO(" get gb32960_port error!\n");
    }
    else INIT_INFO("  server url  : %s : %u\n", gb_para.svr_addr.url, gb_para.svr_addr.port);
    
    param_get_by_id_string(PARA_CFG_ID_VIN, gb_para.vin,sizeof(gb_para.vin));
    gb_para.timeout = 10;
    gb_para.regintv = 10;
    unsigned u32_data = 0;

    param_get_by_id_u32(GB_CFG_INSPECTION_REGSEQ, &u32_data);
    param_get_by_id_string(PARA_CFG_SIM_ICCID,(char *)gb_para.iccid,sizeof(gb_para.iccid));
    gb_para.regseq = u32_data & 0xffff;
    gb_regdate = (u32_data  >> 16)& 0xffff;

    uint8_t intv;
    param_get_by_id_u8(GB_CFG_DATSAVE, &intv);
    gb_savedat_set(intv);

    //sync pm status
    // memset(&info, 0, sizeof(PM_STRUCT));
    // len = sizeof(PM_STRUCT);
    // modulePM_get_pm_state_call((uint8_t *)&info, &len);
    // pm_pmst = info.sleep_mode;

    return ret;
}
DECLARE_INIT(GB);

int gb_set_battcode(char *code)
{
    if((code) && (strlen(code) < sizeof(gb_para.battcode)))
    {
        GB_LOCK();
        strcpy(gb_para.battcode ,code);
        GB_UNLOCK();
    }
    return 0;
}
static void
gb_show_status(gb_stat_t *state)
{
    sh_print("------GB32960 insp status------\r\n");
    sh_print("  gb_can         : %s\n", state->can ? "active" : "inactive");
    sh_print("  gb_network     : %s\n", state->network ? "on" : "off");
    // sh_print("  gb_ifrn_name    : %s\n", state->ifrn_name);
    sh_print("  socket         : %s(%d)\r\n", sock_strstat(sock_status_ext(state->socket)), state->socket);
    sh_print("  gb_server      : %s\n", state->online ? "connected" : "unconnected");
    sh_print("  gb_suspend     : %s\n", state->suspend ? "yes" : "no");
    sh_print("  gb_log out     : %s\n", state->login ? "no" : "yes");
    sh_print("  gb_allow sleep : %s\n", state->allow_sleep ? "yes" : "no");
    sh_print("  gb_server url  : %s : %u\n", gb_para.svr_addr.url, gb_para.svr_addr.port);
    sh_print("  gb_vin         : %s\n", gb_para.vin);
//    sh_print("  rpt period  : %u s\n", inspe_gb_data_get_intv());
    sh_print("  gb_srv timeout : %u s\n", gb_para.timeout);
    sh_print("  gb_reg period  : %u s\n", gb_para.regintv);
    sh_print("  gb_reg seq     : %u\n", gb_para.regseq);
    sh_print("  gb_fix iccid   : %s\n", gb_para.iccid);
    sh_print("  gb_batt code   : %s\n", gb_para.battcode);
    sh_print("  gb version     : %u\n", gb_para.gb_version);
    sh_print("  gb pmst        : %u\n", pm_pmst);
    sh_print("  gb_active      : %s\n", state->active ? "actived" : "no active");    
}


static int
shcmd_gbst(unsigned argc, const char **argv)
{
    gb_show_status(&state);
    sh_leave(0);
}
DECLARE_SHCMD(gbst, "Show GB32960 status.", "Usage: gbst\n");

/* set VIN shell CMD */
static int
shcmd_gbsetvin(unsigned argc, const char **argv)
{
    char vin[18];
    sh_print("GB32960 setvin shell CMD\r\n");
    if (argc != 1)
    {
        sh_leave(-1, "Invalid argument '%s'", argv[1]);
    }

    if (strlen(argv[0]) != 17)
    {
        sh_leave(-1, "Invalid argument '%s'", argv[0]);
    }
    memset(vin,0,sizeof(vin));
    memcpy(vin,(char *)argv[0],17);
    strcpy(gb_para.vin,vin);
    param_set_by_id_string(PARA_CFG_ID_VIN, (void *)vin,1);
    GB_LOCK();
    gb_reset(&state);
    GB_UNLOCK();
    sh_leave(0);
}

DECLARE_SHCMD(gbsetvin,
    "set GB32960 vin.",
    "Usage: gbsetvin <VIN>\n"
    "<VIN> Must be 17 bytes characterss\n");
/* set addr shell CMD */
static int
shcmd_gbsetaddr(unsigned argc, const char **argv)
{
    uint16_t port;
    sh_print("GB32960 setvin addr CMD\n");
    if (argc != 2)
    {
        sh_leave(-1, "Invalid argument '%s'", argv[1]);
    }

    if (strlen(argv[0]) >= 256)
    {
        sh_leave(-2, "url length can't over 256 charactores");
    }
    if (sscanf(argv[1], "%hu", &port) != 1)
    {
        sh_leave(-3, "\"%s\" is a invalid port\r\n", argv[1]);
        return -1;
    }
	gb_para.svr_addr.port = port;
    memset(gb_para.svr_addr.url,0,sizeof(gb_para.svr_addr.url));
    memcpy(gb_para.svr_addr.url,(char *)argv[0],strlen(argv[0]));
    param_set_by_id_string(GB_CFG_INSPECTION_URL, (void *)gb_para.svr_addr.url,0);
    param_set_by_id_u64(GB_CFG_INSPECTION_PORT, port,0);
    GB_LOCK();
    gb_reset(&state);
    GB_UNLOCK();
    sh_leave(0);
}

DECLARE_SHCMD(gbsetaddr,
    "set GB32960 server addr.",
    "Usage: gbsetaddr <url> <port>\n"
    "<URL> IP addr or URL,Maximum 256 bytes characters\n"
    "<port> unsigned short type\n");

/* set power bat code shell CMD */
static int shcmd_gbsetbatcode(unsigned argc, const char **argv)
{
   // uint16_t port;
    sh_print("set GB32960 power bat code CMD\n");
    if (argc != 1)
    {
        sh_leave(-1, "Invalid argument");
    }

    if (strlen(argv[0]) > 32)
    {
        sh_leave(-2, "url length can't over 32 charactores");
    }

    memset(gb_para.battcode,0,sizeof(gb_para.battcode));
    strcpy(gb_para.battcode,argv[0]);
    param_set_by_id_string(GB_CFG_BATCODE, (void *)gb_para.battcode,1);
    GB_LOCK();
    gb_reset(&state);
    GB_UNLOCK();
    
    sh_leave(0);
}

DECLARE_SHCMD(gbsetbatcode,
    "set GB32960 power bat code.",
    "Usage: gbsetbatcode <batcode: 24 char string>\n");

static int
shcmd_gbsuspend(unsigned argc, const char **argv)
{
    sh_print("stop GB32960 report data shell CMD\r\n");
    GB_LOCK();
    state.suspend = 1;
    inspe_gb_data_set_pendflag(1);
    GB_UNLOCK();
    sh_leave(0);
}

DECLARE_SHCMD(gbsuspend,
    "stop GB32960 report data.",
    "Usage: gbsuspend.\n");

static int
shcmd_gbresume(unsigned argc, const char **argv)
{
    sh_print("open GB32960 report data shell CMD\r\n");
    GB_LOCK();
    state.suspend = 0;
    inspe_gb_data_set_pendflag(0);
    GB_UNLOCK();
    sh_leave(0);
}

DECLARE_SHCMD(gbresume,
    "open GB32960 report data.",
    "Usage: gbresume.\n");

/* set power bat code shell CMD */
static int shcmd_gbsetversion(unsigned argc, const char **argv)
{
    uint32_t version;
    
    if (argc != 1)
    {
        sh_leave(-1, "Invalid argument");
    }

    if (sscanf(argv[0], "%u", &version) != 1)
    {
        sh_leave(-2, "Invalid argument '%s'\n", argv[0]);
    }

    if (version != 2025 && version != 2016)
    {
        sh_leave(-3, "The value must be 2025/2016 '%s'\n", argv[0]);
    }
    
    gb_para.gb_version = version;
    param_set_by_id_u64(PARA_CFG_GB_VERSION, gb_para.gb_version,1);
    // GB_LOCK();
    gb_reset(&state);
    // GB_UNLOCK();

    sh_print("set GB32960 version CMD(%u)\n",version);
    sh_leave(0);
}

DECLARE_SHCMD(gbsetversion,
    "set GB32960 report version.",
    "Usage: gbsetversion <num>\n");
