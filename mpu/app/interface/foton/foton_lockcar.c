#include "foton_lockcar.h"
#include <semaphore.h>
#include "scom_msg_def.h"
#include "scom_api.h"
#include <sys/time.h>
#include <semaphore.h>
#include <pthread.h>
#include "foton_emergencyunlock.h"
#include "foton_extend.h"
#include "xpc.h"
#include "string.h"
#include "can.h"
#include "dbc.h"
#include <stdint.h>
#include "../../../../gl20/include/status.h"
#include "../../../internal_signals.h"
#include "param.h"

typedef struct
{
    foton_lc_spi_cmd data;
    unsigned char timestamp[PACKAGE_TIMESTAMP_LEN];
    list_t link;
} foton_lc_rpt_t;

// Whether the package group time is required
typedef enum
{
    NO_PACKAGE_TIMESTAMP, 
    NEED_PACKAGE_TIMESTAMP,
}FOTON_LC_RPT_PACKTIME;

static pthread_mutex_t lockcar_mutex;
static pthread_mutex_t lccmd_mutex;

#define LC_LOCK()    do{/*log_e(LOG_NGCP, "lock");*/pthread_mutex_lock(&lockcar_mutex);}while(0)
#define LC_UNLOCK()  do{/*log_e(LOG_NGCP, "unlock");*/pthread_mutex_unlock(&lockcar_mutex);}while(0)
#define LCCMD_LOCK()    do{/*log_e(LOG_NGCP, "lock");*/pthread_mutex_lock(&lccmd_mutex);}while(0)
#define LCCMD_UNLOCK()  do{/*log_e(LOG_NGCP, "unlock");*/pthread_mutex_unlock(&lccmd_mutex);}while(0)

extern uint16_t foton_get_flowid_id(void);
extern double foton_emergency_unlock_getspeed(void);
static int ft_bind_cmd_execresult_response(ft_stat_t *state , foton_lc_spi_cmd * data);
static int ft_lock_cmd_execresult_response(ft_stat_t *state , foton_lc_spi_cmd * data);

static int lckey_in_prog = 0;
static int startup_flag = 0;

static sem_t lockcmd_sem;
static scom_tl_lock_msg_t scom_tl_lock_msg;

foton_lc_infor ft_lock_information;//mcu 同步到 mpu 的信息

static uint8_t vcustate_timestamp[TIMESTAMP_LENGTH];
static uint8_t key_timestamp[TIMESTAMP_LENGTH];
static uint8_t query_key_timestamp[TIMESTAMP_LENGTH];
static int log_rpt_info = 0;
static uint16_t lock_flowid = 0;
extern int 	ft_allow_sleep;
extern char ft_vin[18];
ft_stat_t *lc_state;

/**
 * 用于锁车业务：mcu同步过来之后放入used列表，
 * mcu新来数据时若已有msgid的数据则覆盖，
 * 否则从free中获取并插入used
 * 上报至平台后移入free列表
 */
static foton_lc_rpt_t lc_rpt_mem[32];
static list_t lcrptlst_free;
static list_t lcrptlst_used;

#define CL_isDigit(c)             (((c) <= '9' && (c) >= '0') ? (1) : (0))
uint8_t CL_hex2dec(char hex)
{
    if (CL_isDigit(hex)) {
        return (hex - '0');
    }
    if (hex >= 'a' && hex <= 'f') {
        return (hex - 'a' + 10);
    }
    if (hex >= 'A' && hex <= 'F') {
        return (hex - 'A' + 10);
    }
    return 0;
}

int CL_hex2str(unsigned char *input, int input_len, char *output, int max_len)
{
    int  i = 0, j = 0;
    if (input_len % 2 != 0) {
        return 0;
    }
    if(max_len <= input_len *2 ){
        return 0;
    }
    for( i = 0 ;i < input_len ; i++ ){
       j = 2 *i;
   	   sprintf(output+j,  "%X", input[i]& 0XF0);
	   sprintf(output+(j+1),"%X", input[i]& 0X0F);
    }
    return i;
}
int CL_str2hex(char *input, int input_len, unsigned char *output, int max_len)
{
    int             i = 0;
    uint8_t         ch0, ch1;
    if (input_len % 2 != 0) {
        return -1;
    }
    while (i < input_len / 2 && i < max_len) {
        ch0 = CL_hex2dec((char)input[2 * i]);
        ch1 = CL_hex2dec((char)input[2 * i + 1]);
        output[i] = (ch0 << 4 | ch1);
        i++;
    }
    return i;
}

void cl_cfg_set_lockidkey_para(uint8_t* data , uint32_t length )
{
    if(data == NULL || length != 8)  return;
    uint8_t save_data[17] = {0};
    unsigned int save_len = 17;
    CL_hex2str( (unsigned char*)data , length , (char*)save_data, save_len );
    cfg_set_para(CFG_ITEM_EVENT_LOCKKEY, save_data, 17 );
}

void cl_cfg_get_lockidkey_para(uint8_t* data , uint32_t length )
{
    if( data == NULL || length != 8 )  return;
    uint8_t get_data[17] = {0};
    unsigned int get_len = 17;
    cfg_get_para(CFG_ITEM_EVENT_LOCKKEY, get_data, &get_len );
    CL_str2hex( (char*)get_data , get_len-1 , (unsigned char*)data, length );
}
/* foton lock list */ 
void foton_lst_init()
{
    int i =0;
    list_init(&lcrptlst_free);
    list_init(&lcrptlst_used);
    memset(lc_rpt_mem, 0, sizeof(lc_rpt_mem));
    for (i = 0; i < ARRAY_SZ(lc_rpt_mem); i++)
    {
        list_add_tail(&lcrptlst_free, &lc_rpt_mem[i].link);
    }
}
static void foton_lst_add_tail(list_t *list, list_t *node)
{
    list_add_tail(list, node);
}
static int foton_lc_rpt_put(foton_lc_spi_cmd *msg ,FOTON_LC_RPT_PACKTIME packtime)
{
    list_t *node;
    foton_lc_rpt_t *rpt = NULL;
    RTCTIME time;

    if (rpt == NULL)
    {
        if ((node = list_get_head(&lcrptlst_free)) == NULL)
        {
            log_e(LOG_FOTON, "report buffer is overflow");
        }
        else
        {
            rpt = list_entry(node, foton_lc_rpt_t, link);
            rpt->data.msgid = msg->msgid;
            rpt->data.usrlen = msg->usrlen;
            memset(rpt->timestamp,0x00,PACKAGE_TIMESTAMP_LEN);
            if(packtime)
            {
                tm_get_abstime(&time);
                rpt->timestamp[0] = time.year - 2000;
                rpt->timestamp[1] = time.mon;
                rpt->timestamp[2] = time.mday;
                rpt->timestamp[3] = time.hour;
                rpt->timestamp[4] = time.min;
                rpt->timestamp[5] = time.sec;
            }
            memset(rpt->data.usrdat,0,sizeof(rpt->data.usrdat));
            memcpy(rpt->data.usrdat,msg->usrdat,msg->usrlen);
            list_add_tail(&lcrptlst_used, node);
        }
    }
    return rpt ? 1 : 0;
}
/* foton lock list end*/ 

void foton_reset_lock_flag(void)
{
	lckey_in_prog = 0;
}
void foton_set_flowid(void)
{
	lock_flowid = foton_get_flowid_id();
}

static uint8_t lc_make_flowid(void)
{
    static uint8_t flowid = 0;
    if (flowid++ > 0xff)
    {
        flowid = 0;
    }
    return flowid;
}

static int ft_lockcarcmd_msg_send(unsigned char * data,unsigned int len)//同步指令数据到MPU
{
    unsigned char num = 3;
    int ret,retv=0;

    while (num--)//发送三次
    {
        errno = xpc_call("carlock_recv_cmd",&ret,"%*p%u",len,data,len);
        if( errno || retv)
            log_e(LOG_FOTON, "send lock cmd faild ! The remaining number of resends:%d ret:%d",num,ret);
        else
            break;
    }
    return retv;
}

int ft_lock_emergency_unlock_cmd()
{
    foton_lc_spi_cmd cmd;
    cmd.msgid = 0x05;
    cmd._05_pfm_type = 0xF1;
    cmd._05_limit_max = 0xfffe;
    cmd._05_limit_type = 0;
    memset(cmd._05_flowid_time,0x00,6);
    cmd.usrlen = 11;
    return ft_lockcarcmd_msg_send((unsigned char*) &cmd, 4 + cmd.usrlen);
}

int ft_lock_emergency_lock_cmd()
{
    foton_lc_spi_cmd cmd;
    cmd.msgid = 0x05;
    cmd._05_pfm_type = 0xF0;
    cmd._05_limit_max = 0;
    cmd._05_limit_type = 0;
    memset(cmd._05_flowid_time,0x00,6);
    cmd.usrlen = 11;
    return ft_lockcarcmd_msg_send((unsigned char*) &cmd, 4 + cmd.usrlen);
}

static int foton_lc_rpt_get_report(ft_stat_t *state)// 获取链表中的锁车相关事件进行上报
{
    list_t *node = NULL;
    foton_lc_rpt_t *rpt = NULL;
    LC_LOCK();
    if ((node = list_get_head(&lcrptlst_used)) == NULL)
    {
        //log_e(LOG_FOTON, "lcrptlst_used list is null");
    }
    else
    {
        rpt = list_entry(node, foton_lc_rpt_t, link);
        if(rpt)
        {
            switch (rpt->data.msgid)
            {
                case 0x8304:
                    ft_bind_cmd_execresult_response(state,&rpt->data);
                break;
                case 0x8305:
                    ft_lock_cmd_execresult_response(state,&rpt->data);
                break;
                case 0xF2:// 远程 VCU 状态主动上报
                case 0xF5:// 终端与 VCU 握手结果上报
                case 0xF4:// 主动绑定及锁车控制状态上报
                case 0xF1:// VCU 绑定及锁车控制状态 上报
                case 0xF6:// 终端及 VCU 锁车支持状态上报
                case 0xF3:// 启动信息上报
                    foton_msg_data(state,&rpt->data,rpt->timestamp,PACKAGE_TIMESTAMP_LEN);
                break;
                case 0xF7:// 远程 VCU 控制状态同步应答
                    foton_msg_data_resp_vcustate(state,&rpt->data);
                break;
                case 0xF8:// 查询终端初始密钥应答
                    if(startup_flag == 1)//启动信息上报
                    {
                        foton_lc_spi_cmd cmd;
                        cmd.msgid = 0xF3;
                        foton_msg_data(state,&cmd,rpt->timestamp,PACKAGE_TIMESTAMP_LEN); //启动信息上报
                        startup_flag = 0;
                    }
                    else
                    {
                        ft_hand_resp_query_key(state,&rpt->data);
                    }
                break;
                case 0xF9:// 下发终端初始密钥应答
                    foton_msg_data_resp_key(state,&rpt->data);
                break;
                default:
                // log_e(LOG_FOTON, "unknown event reporting!");
                // foton_lc_rpt_put(&rpt->data);
                break;
            }
        }
        log_o(LOG_FOTON, "lock event reporting,put free list!,rpt->data.msgid:0x%04x",rpt->data.msgid);
        foton_lst_add_tail(&lcrptlst_free, &rpt->link);
    }
    LC_UNLOCK();
    return rpt ? 1 : 0;
}



int foton_lcrpt_info(int argc, const char **argv)
{
    list_t *node;
    foton_lc_rpt_t *cmd;

    if (argc == 1 && sscanf(argv[0], "%d", &log_rpt_info) == 1)
    {
        log_rpt_info = log_rpt_info ? 1 : 0;
        shellprintf("........sscanf log_rpt_info %d\r\n", log_rpt_info);
    }
    else if(argc == 1)
    {
        log_rpt_info = 0;
        shellprintf("........sscanf log_rpt_info error\r\n");
    }

    LC_LOCK();
    shellprintf("lcrpt free:%d, used:%d\r\n", list_count(&lcrptlst_free), list_count(&lcrptlst_used));
    if (list_count(&lcrptlst_used))
    {
        list_for_each(node, &lcrptlst_used, next)
        {
            cmd = list_entry(node, foton_lc_rpt_t, link);
            shellprintf("lcrpt msgid:0x%04X\r\n", cmd->data.msgid);
        }
    }
    LC_UNLOCK();

    return 0;
}

//启动信息上报
void foton_msg_data_startup(ft_stat_t *state)
{
    static unsigned int status_kl15 = 0;
    status_kl15 <<= 1;
    status_kl15 |= dev_get_KL15_signal();
    if ((status_kl15 & 0x03) == 0x01)
    {
        foton_lc_spi_cmd cmd;
        cmd.msgid = 0x07;
        cmd.usrlen = 0;
        ft_lockcarcmd_msg_send((unsigned char*) &cmd, 4 + cmd.usrlen);
        startup_flag = 1; //启动信息上报
    }
}

// 下行数据 0x01 设置终端参数
static int ft_hand_setup_para(ft_stat_t *state,uint8_t *data,int len) //下行id 01
{
    uint8_t sdata[1024], *plen;
    int paranum = 0,paralen = 0,datalen = 0,i,slen,ulen,res;
    unsigned int length ;
    uint16_t paraid = 0;  

    slen = ft_pack_head(0x83, 0x01, sdata);   //应答
    plen = sdata + slen;
    slen += 2;   //预留自已消息体长度
    memcpy(sdata+slen,data+2,6);//tsp下发的时间
    slen += 6;
    sdata[slen++] = 0x01;  //应答ID为01
    data += 9;
    datalen += *data++ * 256 ;   
    datalen += *data++; // 自定义消息体长度
    paranum = *data++;                     //参数的个数

    for(i = 0; i < paranum; i++)
    {
        paraid = 0;
        paraid |= (uint16_t)*data++ << 8;
        paraid |= (uint16_t)*data++;
        paralen = *data++;   //参数长度

        switch(paraid)
        {
            case 0xF001:
            {
                uint16_t time;
                time = 0 ;
                time |= (uint16_t)(*data++) << 8;
                time |= (uint16_t)(*data++);
                cfg_set_para(CFG_ITEM_EVENT_LCKTIME, &time, sizeof(time));
                foton_set_emergency_time(time);
            }
            break;
            case 0xF002:
            {
                log_o(LOG_FOTON,"0xF002");
                uint8_t lock_type;
                length = 1;
                lock_type = *data++;
                cfg_set_para(CFG_ITEM_EVENT_LOCKTYPE, (void *)&lock_type, length);
            }
            break;
            case 0xF003:
            {
                log_o(LOG_FOTON,"0xF003");
                uint8_t vcu_num[32];
                length = paralen;
                memcpy(vcu_num,data,paralen);
                cfg_set_para(CFG_ITEM_EVENT_VCUNUM, (void *)vcu_num, length);
                data += paralen;		
            }
            break;
            case 0xF004:
            {
                log_o(LOG_FOTON,"0xF004");
                uint8_t lock_id[8];
                length = paralen;
                memcpy(lock_id,data,paralen);
                cfg_set_para(CFG_ITEM_EVENT_LOCKID, (void *)lock_id, length);
                data += paralen;
            }
            break;
        }
    }
    sdata[slen++] = 0; //结果成功

    ulen = slen - 24;
    *plen++ = ulen >> 8;
    *plen++ = ulen;

    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;

    pthread_mutex_lock(&send_mutex);
    res = sock_send_ext(state->socket, sdata, slen, NULL);
    protocol_dump(LOG_FOTON, "FOTON", sdata, slen, 1);
    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        ft_reset(state);
        pthread_mutex_unlock(&send_mutex);
        return -1;
    }
    if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
    pthread_mutex_unlock(&send_mutex);
    return 0;
}

// 下行数据 0x02 查询终端参数
static int ft_hand_query_all_para(ft_stat_t *state,uint8_t *data,int len) //下行id 02
{
    uint8_t sdata[1024], *plen;
    int slen,ulen,res;
    uint32_t cfglen;

    slen = ft_pack_head(0x83, 0x01, sdata);   //应答
    plen = sdata + slen;
    slen += 2;	 //预留自已消息体长度
    memcpy(sdata+slen,data+2,6);//tsp下发的时间
    slen += 6;

    sdata[slen++] = 0x02;  //应答ID为02
    sdata[slen++] = 4;
    uint16_t time = 0; //参数总数为4个

    cfglen = 2;
    cfg_get_para(CFG_ITEM_EVENT_LCKTIME, &time, &cfglen);
    sdata[slen++] = 0xF0;
    sdata[slen++] = 0x01;
    sdata[slen++] = 2;
    sdata[slen++] = time >> 8;
    sdata[slen++] = time;

    uint8_t lock_type = 0;
    cfglen = 1;
    cfg_get_para(CFG_ITEM_EVENT_LOCKTYPE, &lock_type, &cfglen);
    sdata[slen++] = 0xF0;
    sdata[slen++] = 0x02;
    sdata[slen++] = 0x01;
    sdata[slen++] = lock_type;

    uint8_t vcu_num[32];
    cfglen = 32;
    cfg_get_para(CFG_ITEM_EVENT_VCUNUM, vcu_num, &cfglen);
    sdata[slen++] = 0xF0;
    sdata[slen++] = 0x03;
    sdata[slen++] = (uint8_t)strlen((char *)vcu_num);
    memcpy(sdata+slen,vcu_num,strlen((char *)vcu_num));
    slen += strlen((char *)vcu_num);

    uint8_t lock_id[8];
    cfglen = 8;
    cfg_get_para(CFG_ITEM_EVENT_LOCKID, lock_id,  &cfglen);
    sdata[slen++] = 0xF0;
    sdata[slen++] = 0x04;
    sdata[slen++] = strlen((char *)lock_id);
    memcpy(sdata+slen,lock_id,strlen((char *)lock_id));
    slen += strlen((char *)lock_id);
    ulen = slen - 24;
    *plen++ = ulen >> 8;
    *plen++ = ulen;
    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;
    pthread_mutex_lock(&send_mutex);
    res = sock_send_ext(state->socket, sdata, slen, NULL);
    protocol_dump(LOG_FOTON, "FOTON", sdata, slen, 1);
    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        ft_reset(state);
        pthread_mutex_unlock(&send_mutex);
        return -1;
    }
    if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
    pthread_mutex_unlock(&send_mutex);
    return 0;
}

// 下行数据 0x03 查询指定终端参数
static int ft_hand_query_Specify_para(ft_stat_t *state,uint8_t *data,int len) //下行id 02
{
    uint8_t sdata[1024], *plen;
    int paranum = 0,i,slen,ulen,res;
    uint16_t paraid = 0;
    uint32_t cfglen;

    slen = ft_pack_head(0x83, 0x01, sdata);   //应答
    plen = sdata + slen;
    slen += 2;	 //预留自已消息体长度
    memcpy(sdata+slen,data+2,6);//tsp下发的时间
    slen += 6;
    sdata[slen++] = 0x03;  //应答ID为04
    data += 11;
    paranum = *data++;                     //参数的个数
    sdata[slen++] = paranum;    
    for(i = 0; i < paranum; i++)
    {
        paraid = 0;
        paraid |= (uint16_t)*data++ << 8;
        paraid |= (uint16_t)*data++;
        switch(paraid)
        {
            case 0xF001:
            {
                uint16_t time = 0; //参数总数为4个
                cfglen = 2;
                cfg_get_para(CFG_ITEM_EVENT_LCKTIME, &time, &cfglen);

                sdata[slen++] = 0xF0;
                sdata[slen++] = 0x01;
                sdata[slen++] = 2;
                sdata[slen++] = time >> 8;
                sdata[slen++] = time;
            }
            break;
            case 0xF002:
            {
                uint8_t lock_type = 0;
                cfglen = 1;
                cfg_get_para(CFG_ITEM_EVENT_LOCKTYPE, &lock_type, &cfglen);
                sdata[slen++] = 0xF0;
                sdata[slen++] = 0x02;
                sdata[slen++] = 0x01;
                sdata[slen++] = lock_type;
            }
            break;
            case 0xF003:
            {
                uint8_t vcu_num[32];
                cfglen = 32;
                cfg_get_para(CFG_ITEM_EVENT_VCUNUM, vcu_num, &cfglen);
                sdata[slen++] = 0xF0;
                sdata[slen++] = 0x03;
                sdata[slen++] = strlen((char *)vcu_num);
                memcpy(sdata+slen,vcu_num,strlen((char *)vcu_num));
                slen += strlen((char *)vcu_num);
            }
            break;
            case 0xF004:
            {
                uint8_t lock_id[8];
                cfglen = 8;
                cfg_get_para(CFG_ITEM_EVENT_LOCKID, lock_id,  &cfglen);
                sdata[slen++] = 0xF0;
                sdata[slen++] = 0x04;
                sdata[slen++] = strlen((char *)lock_id);
                memcpy(sdata+slen,lock_id,strlen((char *)lock_id));
                slen += strlen((char *)lock_id);
            }
        }
    }
    ulen = slen - 24;
    *plen++ = ulen >> 8;
    *plen++ = ulen;
    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;
    pthread_mutex_lock(&send_mutex);
    res = sock_send_ext(state->socket, sdata, slen, NULL);
    protocol_dump(LOG_FOTON, "FOTON", sdata, slen, 1);
    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        ft_reset(state);
        pthread_mutex_unlock(&send_mutex);
        return -1;
    }
    if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
    pthread_mutex_unlock(&send_mutex);
    return 0;
}

// 下行数据 0x04 VCU 绑定控制
static int ft_hand_bind_cmd(ft_stat_t *state,uint8_t *data,int len) //下行id 04
{
    uint8_t sdata[1024]={0}, *plen = sdata;
    int slen, ulen, res;

    if( foton_emergency_unlock_state() == 1)//紧急解锁执行中
    {
        slen = ft_pack_head(0x83, 0x01, sdata);   //应答
        plen = sdata + slen;
        slen += 2;   //预留自已消息体长度
        memcpy(sdata + slen, data + 2 , TIMESTAMP_LENGTH); //时间

        slen += TIMESTAMP_LENGTH;
        sdata[slen++] = 0x04;  //应答ID
        sdata[slen++] = *(data + 11); //操作类型
        sdata[slen++] = 9;  //已有指令在执行中
        ulen = slen - 24;
        
        *plen++ = ulen >> 8;
        *plen++ = ulen;
        sdata[slen] = ft_checksum(sdata + 2, slen - 2);
        slen++;

        pthread_mutex_lock(&send_mutex);
        res = sock_send_ext(state->socket, sdata, slen, NULL);
        protocol_dump(LOG_FOTON, "FOTON BIND", sdata, slen, 1);
        if (res < 0)
        {
            log_e(LOG_FOTON, "socket send error, reset protocol");
            ft_reset(state);
            pthread_mutex_unlock(&send_mutex);
            return -1;
        }
        if (res == 0)
        {
            log_e(LOG_FOTON, "unack list is full, send is canceled");
        }
        pthread_mutex_unlock(&send_mutex);
    }
    else
    {
        foton_lc_spi_cmd cmd;//指令发送给MCU处理
        cmd.msgid = 0x04;
        cmd.usrlen = 7;
        cmd._04_pfm_type = *(data + 11); //操作类型;
        memcpy(cmd._04_flowid_time,data + 2 , TIMESTAMP_LENGTH);
        ft_lockcarcmd_msg_send((unsigned char*) &cmd, 4 + cmd.usrlen);
        log_o(LOG_FOTON,"send bind cmd to mcu bind cmd type is:0x%x",cmd._04_pfm_type);
        log_o(LOG_FOTON,"send bind cmd flowidtime: %x %x %x %x %x %x",cmd._04_flowid_time[0],cmd._04_flowid_time[1],cmd._04_flowid_time[2]
        ,cmd._04_flowid_time[3],cmd._04_flowid_time[4],cmd._04_flowid_time[5]);
        log_o(LOG_FOTON,"recv bind cmd flowidtime: %x %x %x %x %x %x",data[2],data[3],data[4]
        ,data[5],data[6],data[7]);
    }
    return 0;
}

// 下行数据 0x04 VCU 绑定控制回复
static int ft_bind_cmd_execresult_response(ft_stat_t *state , foton_lc_spi_cmd * data)
{
    uint8_t sdata[1024]={0}, *plen=sdata;
    int slen, ulen, res ;

    slen = ft_pack_head(0x83, 0x01, sdata);   //应答
    plen = sdata + slen;
    slen += 2;   //预留自已消息体长度

    memcpy(sdata+slen,data->_8304_flowid_time,6);
    slen += TIMESTAMP_LENGTH;

    sdata[slen++] = 0x04;  //应答ID
    sdata[slen++] = data->_8304_pfm_type;
    sdata[slen++] = data->_8304_pfm_rst;

    ulen = slen - 24;
    *plen++ = ulen >> 8;
    *plen++ = ulen;

    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;

    pthread_mutex_lock(&send_mutex);
    res = sock_send_ext(state->socket, sdata, slen, NULL);
    protocol_dump(LOG_FOTON, "FOTON BIND", sdata, slen, 1);
    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        foton_lc_rpt_put(data,NO_PACKAGE_TIMESTAMP);
        ft_reset(state);
        pthread_mutex_unlock(&send_mutex);
        return -1;
    }
    if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
    pthread_mutex_unlock(&send_mutex);
    return 0;
}

// 下行数据 0x05 VCU 锁车控制
static int ft_hand_lock_cmd(ft_stat_t *state,uint8_t *data,int len) //下行id 05
{
    uint8_t sdata[1024]={0}, *plen = sdata;
    int slen=0, ulen=0, res=0;
    if( foton_emergency_unlock_state() == 1 && (*(data + 11)) != 1)//紧急解锁中，且下发下来的指令不为解锁指令
    {
        slen = ft_pack_head(0x83, 0x01, sdata);   //应答
        plen = sdata + slen;
        slen += 2;   //预留自已消息体长度
        memcpy(sdata + slen, data + 2 , TIMESTAMP_LENGTH); //时间
        slen += TIMESTAMP_LENGTH;
        sdata[slen++] = 0x05;  //应答ID
        sdata[slen++] = *(data + 11); //操作类型
        sdata[slen++] = 9;  //已有指令在执行中
        ulen = slen - 24;
        *plen++ = ulen >> 8;
        *plen++ = ulen;
        sdata[slen] = ft_checksum(sdata + 2, slen - 2);
        slen++;

        pthread_mutex_lock(&send_mutex);

        res = sock_send_ext(state->socket, sdata, slen, NULL);
        protocol_dump(LOG_FOTON, "FOTON LOCK", sdata, slen, 1);
        if (res < 0)
        {
            log_e(LOG_FOTON, "socket send error, reset protocol");
            ft_reset(state);
            pthread_mutex_unlock(&send_mutex);
            return -1;
        }

        if (res == 0)
        {
            log_e(LOG_FOTON, "unack list is full, send is canceled");
        }
        pthread_mutex_unlock(&send_mutex);
    }
    else
    {
        foton_lc_spi_cmd cmd;
        memset(&cmd, 0, sizeof(foton_lc_spi_cmd));
        if((*(data + 11)) == 1 && foton_emergency_unlock_state() == 1)  //解锁
        {
            foton_reset_emergency_unlock();//紧急解锁状态清掉
            cmd._05_emergencyunlock_flag = 1;  
        }
        cmd.msgid = 0x05;
        cmd.usrlen = 11;
        cmd._05_pfm_type = *(data + 11); //操作类型
        cmd._05_limit_max = *(data + 12) * 256 + *(data + 13);//限定速度
        cmd._05_limit_type = *(data + 14);     //限定类型 
        memcpy(cmd._05_flowid_time, data + 2 , TIMESTAMP_LENGTH); 
        lock_flowid = *(data + 15) * 256;
        lock_flowid += *(data + 16);
        log_o(LOG_FOTON,"_05_limit_max:%d", cmd._05_limit_max);
        log_o(LOG_FOTON,"lock_flowid = %d",lock_flowid);
        log_i(LOG_FOTON,"send bind cmd flowidtime: %x %x %x %x %x %x",cmd._05_flowid_time[0],cmd._05_flowid_time[1],cmd._05_flowid_time[2]
        ,cmd._05_flowid_time[3],cmd._05_flowid_time[4],cmd._05_flowid_time[5]);
        log_i(LOG_FOTON,"recv bind cmd flowidtime: %x %x %x %x %x %x",data[2],data[3],data[4]
        ,data[5],data[6],data[7]);
        ft_lockcarcmd_msg_send((unsigned char*) &cmd, 4 + cmd.usrlen);
    }
    return 0;
}

// 下行数据 0x05 VCU 锁车控制回复
static int ft_lock_cmd_execresult_response(ft_stat_t *state , foton_lc_spi_cmd * data)
{
    uint8_t sdata[1024]={0}, *plen=sdata;
    int slen, ulen, res ;

    slen = ft_pack_head(0x83, 0x01, sdata);   //应答
    plen = sdata + slen;
    slen += 2;   //预留自已消息体长度
    memcpy(sdata+slen,data->_8305_flowid_time,6);
    slen += TIMESTAMP_LENGTH;

    sdata[slen++] = 0x05;  //应答ID
    sdata[slen++] = data->_8305_pfm_type;
    sdata[slen++] = data->_8305_pfm_rst;

    ulen = slen - 24;
    *plen++ = ulen >> 8;
    *plen++ = ulen;

    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;

    pthread_mutex_lock(&send_mutex);

    res = sock_send_ext(state->socket, sdata, slen, NULL);
    protocol_dump(LOG_FOTON, "FOTON LOCK", sdata, slen, 1);
    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        foton_lc_rpt_put(data,NO_PACKAGE_TIMESTAMP);
        ft_reset(state);
        pthread_mutex_unlock(&send_mutex);
        return -1;
    }
    if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
    pthread_mutex_unlock(&send_mutex);
    return 0;
}

// 下行数据 0x06 远程 VCU 控制状态同步
static int ft_hand_req_vcustatus(ft_stat_t *state,uint8_t *data,int len) //下行id 06
{
    memcpy(vcustate_timestamp,data+2,6);
    foton_lc_spi_cmd cmd;
    cmd.msgid = 0x06;
    cmd.usrlen = 1;
    cmd._05_pfm_type = 0; //操作类型
    ft_lockcarcmd_msg_send((unsigned char*) &cmd, 4 + cmd.usrlen);
    return 0;
}

// 下行数据 0x07 查询终端初始秘钥
static int ft_hand_req_key(ft_stat_t *state,uint8_t *data,int len) //下行id 07
{
    memcpy(query_key_timestamp,data+2,6);
    foton_lc_spi_cmd cmd;
    cmd.msgid = 0x07;
    cmd.usrlen = 0;
    ft_lockcarcmd_msg_send((unsigned char*) &cmd, 4 + cmd.usrlen);
    return 0;
}

// 查询终端初始密钥应答
int ft_hand_resp_query_key(ft_stat_t *state,foton_lc_spi_cmd *result)
{
    uint8_t sdata[1024]={0}, *plen=sdata;
    int slen, ulen, res;

    slen = ft_pack_head(0x83, 0x01, sdata);   //应答

    plen = sdata + slen;
    slen += 2;   //预留自已消息体长度

    memcpy(sdata + slen,query_key_timestamp ,TIMESTAMP_LENGTH); //时间
    slen += TIMESTAMP_LENGTH;
    sdata[slen++] = 0x07;
    sdata[slen++] = 0x08;

    log_o(LOG_FOTON,"result->_F8_key_len = %d",result->_F8_key_len);
    protocol_dump(LOG_FOTON, "FOTON", result->_F8_key,result->_F8_key_len, 1);

    memcpy(sdata+slen,result->_F8_key,8);
    slen += 8;
    ulen = slen - 24;

    *plen++ = ulen >> 8;
    *plen++ = ulen;

    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;

    pthread_mutex_lock(&send_mutex);
    res = sock_send_ext(state->socket, sdata, slen, NULL);
    protocol_dump(LOG_FOTON, "FOTON", sdata, slen, 1);
    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        foton_lc_rpt_put(result,NO_PACKAGE_TIMESTAMP);
        ft_reset(state);
        pthread_mutex_unlock(&send_mutex);
        return -1;
    }

    if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }

    pthread_mutex_unlock(&send_mutex);

    return 0;
}

// 下行数据 0x08 下发终端初始密钥
static int ft_hand_setup_key(ft_stat_t *state,uint8_t *data,int len) //下行id 08
{
    uint8_t sdata[1024]={0},*plen=sdata;
    int slen,ulen, res;
    uint32_t length;

    slen = ft_pack_head(0x83, 0x01, sdata);   //应答
    plen = sdata + slen;
    slen += 2;   //预留自已消息体长度

    memcpy(sdata + slen, data + 2 , TIMESTAMP_LENGTH); //时间
    memcpy(key_timestamp,data + 2 , TIMESTAMP_LENGTH); 
    slen += TIMESTAMP_LENGTH;

    sdata[slen++] = 0x08;
    if(lckey_in_prog == 1)
    {
        sdata[slen++] = 0;
        data += 11;
        ulen = slen - 24;
            
        *plen++ = ulen >> 8;
        *plen++ = ulen;
        sdata[slen] = ft_checksum(sdata + 2, slen - 2);
        slen++;
        pthread_mutex_lock(&send_mutex);

        res = sock_send_ext(state->socket, sdata, slen, NULL);
        protocol_dump(LOG_FOTON, "FOTON", sdata, slen, 1);
        if (res < 0)
        {
            log_e(LOG_FOTON, "socket send error, reset protocol");
            ft_reset(state);
            pthread_mutex_unlock(&send_mutex);
            return -1;
        }
        if (res == 0)
        {
            log_e(LOG_FOTON, "unack list is full, send is canceled");
        }
        pthread_mutex_unlock(&send_mutex);
    }
    else 
    {
        data += 11;
        length = *data++;
        protocol_dump(LOG_FOTON, "FOTON", data, length, 0); 
        cl_cfg_set_lockidkey_para(data, length);
        foton_lc_spi_cmd cmd;
        cmd.msgid = 0x08;
        cmd.usrlen = 8;
        memcpy(cmd._08_key,data,length);
        ft_lockcarcmd_msg_send((unsigned char*) &cmd, 4 + cmd.usrlen);
        lckey_in_prog = 1;
    }
    return 0;
}

// 锁车功能 0x83 下行数据
int ft_handle_lock(ft_stat_t *state, uint8_t *data, int len)
{
    lc_state = state;
    uint8_t cmdid;
    cmdid = *(data+8);
    switch(cmdid)
    {
        case 0x01://设置终端参数
        {
            log_o(LOG_FOTON,"receive setup cmd");
            ft_hand_setup_para(state,data,len);
        }
        break;
        case 0x02://查询终端参数
        {
            log_o(LOG_FOTON,"receive check all para");
            ft_hand_query_all_para(state,data,len);
        }
        break;
        case 0x03://查询制定终端参数
        {
            log_o(LOG_FOTON,"receive specify para");
            ft_hand_query_Specify_para(state,data,len);
        }
        break;
        case 0x04://VCU绑定控制
        {
            log_o(LOG_FOTON,"receive bind cmd");
            ft_hand_bind_cmd(state,data,len);
        }
        break;
        case 0x05://VCU锁车控制
        {
            log_o(LOG_FOTON,"receive lockcar cmd");
            ft_hand_lock_cmd(state,data,len);
        }
        break;
        case 0x06://远程VCU控制状态同步
        {
            log_o(LOG_FOTON,"receive status sync cmd");
            ft_hand_req_vcustatus(state,data,len);
        }
        break;
        case 0x07://查询终端初始秘钥
        {
            log_o(LOG_FOTON,"receive check key cmd");
            ft_hand_req_key(state,data,len);
        }
        break;
        case 0x08://下发终端初始密钥
        {
            log_o(LOG_FOTON,"receive receivr key cmd");
            ft_hand_setup_key(state,data,len);
        }
        break;
        default:
            log_e(LOG_FOTON, "receive unknown lock packet");
            break;
    }
    return 0;
}

// 下发终端初始密钥应答
int foton_msg_data_resp_key(ft_stat_t *state,foton_lc_spi_cmd *result)
{
    if(state == NULL || result == NULL)
    {
        return 0;
    }
    uint8_t sdata[1024], *plen;

    int slen,ulen,res;

    slen = ft_pack_head(0x83, 0x01, sdata);   //应答
    plen = sdata + slen;

    slen += 2;	 //预留自已消息体长度

    memcpy(sdata+slen,key_timestamp,6);

    slen += 6;

    sdata[slen++] = 0x08;

    log_o(LOG_FOTON,"result->_F9_pfm_rst = %d",result->_F9_pfm_rst);

    if(result->_F9_pfm_rst != 1)
    {
        lckey_in_prog = 0;
    }
    sdata[slen++] = result->_F9_pfm_rst;

    ulen = slen - 24;
    *plen++ = ulen >> 8;
    *plen++ = ulen;
    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;
    pthread_mutex_lock(&send_mutex);
    res = sock_send_ext(state->socket, sdata, slen, NULL);
    protocol_dump(LOG_FOTON, "FOTON", sdata, slen, 1);
    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
            foton_lc_rpt_put(result,NO_PACKAGE_TIMESTAMP);
        ft_reset(state);
        pthread_mutex_unlock(&send_mutex);
        return -1;
    }
    if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
    pthread_mutex_unlock(&send_mutex);

    return 0;
}

// 远程 VCU 控制状态同步应答
int foton_msg_data_resp_vcustate(ft_stat_t *state,foton_lc_spi_cmd *result)
{
    if(state == NULL || result == NULL)
    {
        return 0;
    }
    uint8_t sdata[1024], *plen;
    int slen,ulen,res;
    slen = ft_pack_head(0x83, 0x01, sdata);   //应答
    plen = sdata + slen;
    slen += 2;	 //预留自已消息体长度
    memcpy(sdata+slen,vcustate_timestamp,6);
    slen += 6;
    sdata[slen++] = 0x06;
    log_o(LOG_FOTON,"result->_F7_limit_max = %d",result->_F7_limit_max);
    log_o(LOG_FOTON,"result->_F7_lock_type = %d",result->_F7_lock_type);
    log_o(LOG_FOTON,"result->_F7_vcu_valid = %d",result->_F7_vcu_valid);
    log_o(LOG_FOTON,"result->_F7_vcu_len = %d",result->_F7_vcu_len);
    protocol_dump(LOG_FOTON, "FOTON", result->_F7_vcu_state,result->_F7_vcu_len, 1);

    sdata[slen++] = result->_F7_limit_max >> 8;
    sdata[slen++] = result->_F7_limit_max;

    sdata[slen++] = result->_F7_lock_type;
    sdata[slen++] = result->_F7_vcu_valid;
    sdata[slen++] = result->_F7_vcu_len;

    memcpy(sdata+slen,result->_F7_vcu_state,result->_F7_vcu_len);

    slen += result->_F7_vcu_len;
    ulen = slen - 24;

    *plen++ = ulen >> 8;
    *plen++ = ulen;

    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;

    pthread_mutex_lock(&send_mutex);
    res = sock_send_ext(state->socket, sdata, slen, NULL);
    protocol_dump(LOG_FOTON, "FOTON", sdata, slen, 1);
    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        foton_lc_rpt_put(result,NO_PACKAGE_TIMESTAMP);
        ft_reset(state);
        pthread_mutex_unlock(&send_mutex);
        return -1;
    }
    if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
    pthread_mutex_unlock(&send_mutex);
    return 0;

}

/*************上行01 02 03 04 05 06***************/
int foton_msg_data(ft_stat_t *state,foton_lc_spi_cmd *result,unsigned char * timestamp, unsigned int timestamp_len)
{
    uint8_t sdata[1024], *plen,*p,rst_mg, key[8],lock_type = 0,vcu_num[32],lock_id[8];
    uint16_t offline_time = 0;
    int slen, ulen,len, res;
    uint32_t length;

    RTCTIME time;
    memset(sdata, 0, sizeof(sdata));

    slen = ft_pack_head(0x0B, 0xFE, sdata);

    plen = sdata + slen;
    slen += 2;   //预留自已消息体长度

    sdata[slen++] = FOTON_LC_MAJOR_VER;
    sdata[slen++] = FOTON_LC_MINOR_VER;

    if(memcmp(timestamp,sdata+slen,timestamp_len) == 0)
    {
        tm_get_abstime(&time);
        sdata[slen++] = time.year - 2000;
        sdata[slen++] = time.mon;
        sdata[slen++] = time.mday;
        sdata[slen++] = time.hour;
        sdata[slen++] = time.min;
        sdata[slen++] = time.sec;
    }
    else
    {
        memcpy(sdata+slen,timestamp,timestamp_len);
        slen += timestamp_len;
    }

    rst_mg = result->msgid - 0xF0;
    switch( rst_mg )
    {
        case 0x01:
        {
            log_o(LOG_FOTON,"result->_F1_pfm_type = %d",result->_F1_pfm_type);
            log_o(LOG_FOTON,"result->_F1_pfm_rst = %d",result->_F1_pfm_rst);
            log_o(LOG_FOTON,"result->flowtime:%x %x %x %x %x %x",result->flowid_time[0],result->flowid_time[1],\
                    result->flowid_time[2],result->flowid_time[3],result->flowid_time[4],result->flowid_time[5]);

            sdata[slen++] = rst_mg;
            sdata[slen++] = 0;  sdata[slen++] = 9;//msg len
            memcpy(sdata+slen,result->flowid_time,6);  slen += 6;

            switch( result->_F1_pfm_type)
            {
                case CL_CTL_VCU_BIND: case CL_CTL_VCU_UNBIND:
                {
                    sdata[slen++] = 0x04;//绑定相关指令
                }
                break;
                case CL_CTL_VCU_LOCK:     case CL_CTL_VCU_UNLOCK:     case CL_CTL_RMOTE_EMGY_UP:
                case CL_CTL_VCU_IMM_LOCK: case CL_CTL_VCU_IMM_UNLOCK: case CL_CTL_VCU_LIMIT_SPEED:
                {
                    sdata[slen++] = 0x05;//锁车相关质量
                }
                break;
                default:
                {
                    return 0;
                }
                break;
            }
            sdata[slen++] = result->_F1_pfm_type;
            sdata[slen++] = result->_F1_pfm_rst;
        }
        break;
        case 0x02:
        {
            sdata[slen++] = rst_mg;
            sdata[slen++] = 0;  sdata[slen++] = 11;//msg len
            
            log_o(LOG_FOTON,"result->_F2_lock_type = %d",result->_F2_lock_type);
            log_o(LOG_FOTON,"result->_F2_vcu_valid = %d",result->_F2_vcu_valid);
            log_o(LOG_FOTON,"result->_F2_vcu_len = %d",result->_F2_vcu_len);
            protocol_dump(LOG_FOTON, "FOTON", result->_F2_vcu_state,result->_F2_vcu_len, 1);
            
            sdata[slen++] = result->_F2_lock_type;
            sdata[slen++] = result->_F2_vcu_valid;
            sdata[slen++] = result->_F2_vcu_len;
            memcpy(sdata+slen,result->_F2_vcu_state,result->_F2_vcu_len);
            slen += result->_F2_vcu_len;
        }
        break;
        case 0x03:
        {
            sdata[slen++] = rst_mg;

            p = sdata + slen;
            slen += 2;

            memcpy(sdata+slen,ft_vin,17);
            slen += 17;

            length = 8; sdata[slen++] = length; //秘钥长度
            cl_cfg_get_lockidkey_para(key, length);
            memcpy(sdata+slen,key,length);
            slen += length;

            sdata[slen++] = 4; //参数总数为4个
           
            length = 2;
            //cfg_get_para(CFG_ITEM_EVENT_LCKTIME, &time, &length); // 2024/3/11 智科输入新能源暂时未有离线锁车功能，故此字节应填充0000
            sdata[slen++] = 0xF0;  sdata[slen++] = 0x01; // 0xF001
            sdata[slen++] = 2;
            sdata[slen++] = offline_time >> 8;
            sdata[slen++] = offline_time;

            length = 1;
            cfg_get_para(CFG_ITEM_EVENT_LOCKTYPE, &lock_type, &length);
            sdata[slen++] = 0xF0;  sdata[slen++] = 0x02; // 0xF002
            sdata[slen++] = 0x01;
            sdata[slen++] = lock_type;                  //VCU锁车类型

            length = 32;
            cfg_get_para(CFG_ITEM_EVENT_VCUNUM, vcu_num, &length);
            sdata[slen++] = 0xF0;  sdata[slen++] = 0x03;
            sdata[slen++] = (uint8_t)strlen((char *)vcu_num);
            memcpy(sdata+slen,vcu_num,strlen((char *)vcu_num));
            slen += strlen((char *)vcu_num);

            length = 8;
            cl_cfg_get_lockidkey_para( lock_id, length);
            sdata[slen++] = 0xF0;  sdata[slen++] = 0x04;
            sdata[slen++] = 4;
            memcpy(sdata+slen,lock_id,4);
            slen += 4;

            len = slen - 35;
            *p++ = len >> 8;
            *p++ = len;
        }
        break;
        case 0x04:
        {
            sdata[slen++] = rst_mg;
            sdata[slen++] = 0;
            sdata[slen++] = 2;
            log_o(LOG_FOTON,"_F4_pfm_type = %d _F4_pfm_rst %d",result->_F4_pfm_type,result->_F4_pfm_rst);
            sdata[slen++] = result->_F4_pfm_type;
            sdata[slen++] = result->_F4_pfm_rst;
        }
        break;
        case 0x05:
        {
            sdata[slen++] = rst_mg;
            sdata[slen++] = 0;
            sdata[slen++] = 3;
            log_o(LOG_FOTON,"result->_F5_lock_type = %d",result->_F5_lock_type);
            log_o(LOG_FOTON,"result->_F5_hand_rst = %d",result->_F5_hand_rst);
            log_o(LOG_FOTON,"result->_F5_lock_ver = %d",result->_F5_lock_ver);
            sdata[slen++] = result->_F5_lock_type;
            sdata[slen++] = result->_F5_hand_rst;
            sdata[slen++] = result->_F5_lock_ver;
        }
        break;
        case 0x06:
        {
            sdata[slen++] = rst_mg;
            sdata[slen++] = 0;
            sdata[slen++] = 2;
            log_o(LOG_FOTON,"_F6_lock_state = %d _F6_tbox_state = %d",result->_F6_lock_state,result->_F6_tbox_state);
            sdata[slen++] = result->_F6_lock_state;
            sdata[slen++] = result->_F6_tbox_state;
        }
        break;
    }

    ulen = slen - 24;
    *plen++ = ulen >> 8;
    *plen++ = ulen;

    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;

    pthread_mutex_lock(&send_mutex);
    res = sock_send_ext(state->socket, sdata, slen, NULL);
    protocol_dump(LOG_FOTON, "FOTON", sdata, slen, 1);
    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        if( result != NULL)
        {
            foton_lc_rpt_put(result,NEED_PACKAGE_TIMESTAMP);
        }
        ft_reset(state);
        pthread_mutex_unlock(&send_mutex);
        return -1;
    }
    if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
    pthread_mutex_unlock(&send_mutex);

    return 0;
}

extern uint32_t ft_lc_offline_pack_report(char* buf,int length);

/****************************************************************
function:     dev_scom_msg_proc
description:  process spi msg about dev
input:        unsigned char *msg, spi message;
              unsigned int len, message length
output:       none
return:       0 indicates success;
              others indicates failed
*****************************************************************/
int foton_scom_msg_proc(unsigned char *msg, unsigned int len)
{
#ifdef FUNC_CAR_38
    SCOM_TL_MSG_HDR *tl_hdr = (SCOM_TL_MSG_HDR *)msg;

    if (len < sizeof(SCOM_TL_MSG_HDR))
    {
        log_e(LOG_FOTON, "invalid message,len:%u", len);
        return -1;
    }

    if (((tl_hdr->msg_type & 0xf0) >> 4) != SCOM_TL_CHN_FOTON)
    {
        log_e(LOG_FOTON, "invalid message,msgtype:%02x, channel:%u", tl_hdr->msg_type, SCOM_TL_CHN_FOTON);
        return -1;
    }
    //log_o(LOG_FOTON, "receive mcu trail_event(%X)!", tl_hdr->msg_type);

    switch ((tl_hdr->msg_type))
    {
        case SCOM_TL_CMD_LC_SYNC_ACK:
        {
            foton_lc_spi_cmd *data = (foton_lc_spi_cmd*) &msg[sizeof(SCOM_TL_MSG_HDR)];

            switch (data->msgid)
            {
				break;
				case 0xF8:  //查询终端初始密钥应答
				{
					log_o(LOG_FOTON,"data->msgid = 0x%04x",data->msgid);
					if(data->msgid == 0xF8)
					{
						uint8_t temp;
						temp = data->_F8_key[0];
						data->_F8_key[0] = data->_F8_key[3];
						data->_F8_key[3] = temp;

						temp = data->_F8_key[1];
						data->_F8_key[1] = data->_F8_key[2];
						data->_F8_key[2] = temp;
						
						cfg_set_para(CFG_ITEM_EVENT_LOCKKEY, data->_F8_key, data->_F8_key_len);
						protocol_dump(LOG_FOTON, "FOTON", data->_F8_key, data->_F8_key_len, 1);
						LC_LOCK();
						foton_lc_rpt_put(data,NO_PACKAGE_TIMESTAMP);
						LC_UNLOCK();
					}
				}
                break;
                case 0xF001://sync lock car relevant information
                {
					mcu_lc_para_back_t mcu_lc_para;
					uint8_t lock_type = 0 ; 
					unsigned int type_len  = 1 , mcu_para_len = sizeof(mcu_lc_para_back_t);
                    //log_o(LOG_FOTON,"data->msgid = 0x%04x",data->msgid);
					if(data->cmd_F001._lc_bind_st > BIND || data->cmd_F001._lc_lock_st > LIMIT)
					{
						foton_lc_spi_cmd cmd;
						cfg_get_para ( CFG_ITEM_MCU_LC_PARA_BACK, &mcu_lc_para, &mcu_para_len);
						cmd.msgid = 0xF001;
						cmd.usrlen = sizeof(mcu_lc_para_back_t);
						memcpy(cmd.usrdat,&mcu_lc_para,sizeof(mcu_lc_para_back_t));
						// log_buf_dump(LOG_FOTON, "<<<<<<<<<<<<<<<<<<FOTON SEND MCU PARA BACK<<<<<<<<<<<<<<<<<<<", (unsigned char*) &cmd, 4 + cmd.usrlen);
						scom_tl_send_frame(SCOM_TL_CMD_LC_CMD, SCOM_TL_SINGLE_FRAME, 0, (unsigned char*) &cmd, 4 + cmd.usrlen);
					}
					else
					{
						memset(&mcu_lc_para,0x00,sizeof(mcu_lc_para_back_t));
						if(ft_lock_information.bind != data->cmd_F001._lc_bind_st)
						{
							ft_lock_information.bind = data->cmd_F001._lc_bind_st;
							mcu_lc_para.bindst = ft_lock_information.bind;
							mcu_lc_para.lockst = ft_lock_information.lock;
							cfg_set_para(CFG_ITEM_MCU_LC_PARA_BACK, &mcu_lc_para, sizeof(mcu_lc_para_back_t));
						}
						if(ft_lock_information.lock != data->cmd_F001._lc_lock_st)
						{
							ft_lock_information.lock = data->cmd_F001._lc_lock_st;
							mcu_lc_para.bindst = ft_lock_information.bind;
							mcu_lc_para.lockst = ft_lock_information.lock;
							cfg_set_para(CFG_ITEM_MCU_LC_PARA_BACK, &mcu_lc_para, sizeof(mcu_lc_para_back_t));
						}
					}
                    ft_lock_information.lock_check_st = data->cmd_F001._lc_lock_check_st;
                    ft_lock_information.bind_cmd_from =data->cmd_F001._lc_bind_from;
                    ft_lock_information.auto_lock_st = data->cmd_F001._lc_auto_lock_st;
                    ft_lock_information.offline_st = data->cmd_F001._lc_offline_st;
					cfg_get_para(CFG_ITEM_EVENT_LOCKTYPE, &lock_type, &type_len);
                    if(lock_type != data->cmd_F001._lc_vcu_version)  // 同步mcu端VCU类型
					{
						if(data->cmd_F001._lc_vcu_version == 1)
						{
							lock_type = data->cmd_F001._lc_vcu_version;
							cfg_set_para(CFG_ITEM_EVENT_LOCKTYPE, (void *)&lock_type, type_len);
							log_o(LOG_FOTON,"set vcu type is:%d",lock_type);
						}
						else if(data->cmd_F001._lc_vcu_version == 2)
						{
							lock_type = data->cmd_F001._lc_vcu_version;
							cfg_set_para(CFG_ITEM_EVENT_LOCKTYPE, (void *)&lock_type, type_len);
							log_o(LOG_FOTON,"set vcu type is:%d",lock_type);
						}
						else
						{
							lock_type = 1;
							cfg_set_para(CFG_ITEM_EVENT_LOCKTYPE, (void *)&lock_type, type_len);
							log_o(LOG_FOTON,"set vcu type is:%d",lock_type);
						}
					}
                    /*log_i(LOG_FOTON,"data %x %x %x %x %x %x",data->cmd_F001._lc_bind_st,data->cmd_F001._lc_lock_st,data->cmd_F001._lc_bind_from,\
                        data->cmd_F001._lc_lock_check_st,data->cmd_F001._lc_auto_lock_st,data->cmd_F001._lc_offline_st);
                    log_i(LOG_FOTON,"infor %x %x %x %x %x %x",ft_lock_information.bind,ft_lock_information.lock,ft_lock_information.bind_cmd_from,\
                        ft_lock_information.lock_check_st,ft_lock_information.auto_lock_st,ft_lock_information.offline_st);*/
                }
                break;
                case 0x858B:
                {
                    log_o(LOG_FOTON,"data->msgid = 0x%04x",data->msgid);
                    _858B_CMD_T send_dat_858B;
                    memcpy(&send_dat_858B, &data->cmd_858B , sizeof(_858B_CMD_T));
                    log_i(LOG_FOTON,"Send 858B to foton tsp");
                    ft_lc_offline_pack_report((char*)&send_dat_858B , sizeof(_858B_CMD_T));
                }
                break;
                case 0x8303:
                {
                    log_o(LOG_FOTON,"data->msgid = 0x%04x",data->msgid);
                    unsigned char send_da[50];
                    memset(send_da, 0 , 50);
                    unsigned int length = 0;
                    memcpy(send_da , data->cmd_8303._8303_time , 6);
                    length+=6;
                    send_da[length++] = data->cmd_8303._8303_eventid >> 8;
                    send_da[length++] = data->cmd_8303._8303_eventid;
                    send_da[length++] = data->cmd_8303._8303_length >> 8;
                    send_da[length++] = data->cmd_8303._8303_length;
                    send_da[length++] = data->cmd_8303._8303_data;
                    ft_lc_event_pack_report((unsigned char*)&send_da,sizeof(_8303_CMD_T));
                }
                break;
				case 0x8304:
				{
					log_o(LOG_FOTON,"data->msgid = 0x%04x",data->msgid);
					if (data->usrlen > sizeof(data->usrdat))
                    {
                        log_e(LOG_FOTON, "invalid message len,msgid:0x%04X,usrlen:%d", data->msgid, data->usrlen);
                    }
					else
					{
						LC_LOCK();
						foton_lc_rpt_put(data,NO_PACKAGE_TIMESTAMP);
						LC_UNLOCK();
					}
				}
				break;
				case 0x8305:
				{
					log_o(LOG_FOTON,"data->msgid = 0x%04x",data->msgid);
					if (data->usrlen > sizeof(data->usrdat))
                    {
                        log_e(LOG_FOTON, "invalid message len,msgid:0x%04X,usrlen:%d", data->msgid, data->usrlen);
                    }
					else
					{
						LC_LOCK();
						foton_lc_rpt_put(data,NO_PACKAGE_TIMESTAMP);
						LC_UNLOCK();
					}
				}
				break;
                default:
                    log_e(LOG_FOTON, "invalid message,msgid:0x%04X", data->msgid);
                break;
            }
        }
        break;
		case SCOM_MCU_LC_LOG_SEND:
		{
			unsigned char lc_log[256] = {0};
			LC_LOGSTR * msg_data = (LC_LOGSTR *) &msg[sizeof(SCOM_TL_MSG_HDR)];
			if(msg_data != NULL)
			{
				memcpy(lc_log,msg_data->log_msg,msg_data->msg_len);
				//mcu_log("%s",lc_log);
			}
			break;
		}
		case SCOM_TL_CMD_LC_CMD_SET: //MPU 同步下发MCU锁车命令(阻塞)
		{
			scom_tl_lock_msg_t *lock_msg = (scom_tl_lock_msg_t*) &msg[sizeof(SCOM_TL_MSG_HDR)];
			scom_locktypecmd_receive((unsigned char *)lock_msg,tl_hdr->flen);
		}
			break;
        default:
            log_e(LOG_FOTON, "invalid message,msgtype:%02x", tl_hdr->msg_type);
         break;
    }
#endif
    return 0;
}


static int scom_locktypecmd_send(unsigned char * data,unsigned int len)
{
    struct timespec time;
    int res = 0;
	
    if(scom_tl_lock_msg.header.usedflag) return SCOM_LC_BUSY;
    
    if((data == NULL)||(len == 0 || len > SCOM_LOCK_MSG_LEN)) return SCOM_LC_PARA_ERROR;
    
    memset(&scom_tl_lock_msg,0x00,sizeof(scom_tl_lock_msg));
    scom_tl_lock_msg.header.flowid = lc_make_flowid();
    scom_tl_lock_msg.header.usedflag = 1;
    scom_tl_lock_msg.header.msglen = len;
    memcpy(scom_tl_lock_msg.data,data,scom_tl_lock_msg.header.msglen);
	log_buf_dump(LOG_FOTON, "<<<<<<<<<<<<<<<<<<FOTON SEND LOCKCMD<<<<<<<<<<<<<<<<<<<", \
	(unsigned char*)&scom_tl_lock_msg,sizeof(scom_tl_lock_msg.header) + scom_tl_lock_msg.header.msglen);
    if(scom_tl_send_frame(SCOM_TL_CMD_LC_CMD_SET,SCOM_TL_SINGLE_FRAME,0, (unsigned char*)&scom_tl_lock_msg, \
	sizeof(scom_tl_lock_msg.header) + scom_tl_lock_msg.header.msglen)) 
    {
        scom_tl_lock_msg.header.usedflag = 0;
        return SCOM_LC_SEND_FAILD;
    }

    sem_init(&lockcmd_sem, 0, 0);
    clock_gettime(CLOCK_REALTIME, &time);
    time.tv_sec += 1;
    do
    {
        res = sem_timedwait(&lockcmd_sem, &time);
    } while (res < 0 && errno == EINTR);
    
    if(res < 0)  
    {
        scom_tl_lock_msg.header.usedflag = 0;
        return SCOM_LC_TMO;
    }
    
    scom_tl_lock_msg.header.usedflag = 0; 
    log_o(LOG_FOTON, "scom send lockcmd %s!",scom_tl_lock_msg.header.result == SCOM_LC_OK ? "ok" : "fail");
    return scom_tl_lock_msg.header.result;
}

void scom_locktypecmd_receive(unsigned char * data,unsigned int len)
{
    if(data == NULL || (len > sizeof(scom_tl_lock_msg_t) || len == 0))
    {
        log_e(LOG_FOTON, "receive lockcmd msg error");
        return ;
    }
    scom_tl_lock_msg_t * msg = (scom_tl_lock_msg_t *)data;
    //log_buf_dump(LOG_FOTON, "<<<<<<<<<<<<<<<<<<FOTON RECV LOCKCMD<<<<<<<<<<<<<<<<<<<",data,len);

    if(scom_tl_lock_msg.header.usedflag && (scom_tl_lock_msg.header.flowid == msg->header.flowid)) //receive lockcmd ack
    {
        scom_tl_lock_msg.header.result = msg->header.result;
        sem_post(&lockcmd_sem);
    }
  	else
    {
        log_e(LOG_FOTON, "receive lockcmd msg checkout flowid fail! usedflag :%d , \
                flowid : %d , msg flowid %d",scom_tl_lock_msg.header.usedflag \
                ,msg->header.flowid);
    }
    return ;
}
/* xpc mpu read mcu msg */
int cl_mcu_get_result()
{
    int retv = 0;
    char result_data[64]={0};
    int ret = 0;
    ret = xpc_call("cl_get_result", &retv, "%*po%u",(unsigned)sizeof(result_data),(void *)result_data,(unsigned)sizeof(result_data));
    if( ret || retv)
    {
        ERROR("cl get result error :%d  retv %d\n", ret , retv);
        return 0;
    }
    foton_lc_spi_cmd *data = (foton_lc_spi_cmd*)result_data;

    INFOR("data mgid 0x%04x",data->msgid);

    switch( data->msgid )
    {
        case 0xF1: // 终端主动上报 VCU 绑定及锁车控制状态
        case 0xF2: // 终端 远程 VCU 状态主动上报
        case 0xF4: // 主动绑定及锁车控制状态上报
        case 0xF5: // 终端与 VCU 握手结果上报
        case 0xF6: // 终端及 VCU 锁车支持状态上报
        case 0xF7: // 远程 VCU 控制状态同步应答
        case 0xF9:  //下发终端初始密钥应答
        {
            // 0B->01  或者 0B->04
            if(data->msgid == 0xF1 || data->msgid == 0xF4)
            {
                foton_lc_sync_msg msg;
                msg.flowid = lock_flowid;
                memcpy(&msg.cmd, data, sizeof(foton_lc_spi_cmd));
                //同步给紧急解锁模块
                foton_emergency_unlock_datesync(&msg);
            }

            LC_LOCK();
            if(data->msgid == 0xF6)
            {
                foton_lc_rpt_put(data,NEED_PACKAGE_TIMESTAMP);
            }
            else
            {
                foton_lc_rpt_put(data,NO_PACKAGE_TIMESTAMP);
            }
            LC_UNLOCK();

            if (log_rpt_info)
            {
                log_o(LOG_FOTON, "........receive message from mcu msgid:0x%04X", data->msgid);
                //foton_lcrpt_info(0, NULL);
            }
        }
        break;
        case 0xF8:
        {
            cl_cfg_set_lockidkey_para(data->_F8_key,data->_F8_key_len);
            LC_LOCK();
            foton_lc_rpt_put(data,NO_PACKAGE_TIMESTAMP);
            LC_UNLOCK();
        }
        break;
        case 0x8304:
        case 0x8305:
        {
            LC_LOCK();
            foton_lc_rpt_put(data,NO_PACKAGE_TIMESTAMP);
            LC_UNLOCK();
        }
        break;
        default://无效数据
        case 0:
        break;
    }
    return 0;
}

int foton_lockcar_result_st_check()
{
    switch( internal_sig_get_cl_rst() )
    {
        case CL_SIG_VALUE_GET_RST:
        {
            cl_mcu_get_result();
        }
        break;
        case CL_SIG_VALUE_DEFAULT:
        default:
            ;//do nothing
        break;
    }
    return 0;
}

void ft_lock_car_para_sync_form_mcu()
{
    static uint64_t time = 0;
    if( !time || ( (tm_get_time() - time) >= 5000) )
    {
        int retv = 0;
        uint8_t data[64] = {0};
        int ret = 0;

        ret = xpc_call("cl_para_sync", &retv, "%*po%u",(unsigned)sizeof(data),(void *)data,(unsigned)sizeof(data));
        if( ret || retv)
        {
            ERROR("cl_para_sync error :%d  retv %d\n", ret , retv);
            return;
        }
        foton_lc_spi_cmd* rpt = (foton_lc_spi_cmd*)data;
        if( rpt->msgid != 0xF001 ) 
        {
            ERROR("unkonw mgid 0x%x",rpt->msgid);
            return;
        }

        uint8_t lock_type = 0;
        unsigned int lock_type_len = 1;
        cfg_get_para(CFG_ITEM_EVENT_LOCKTYPE, &lock_type, &lock_type_len);
        if(lock_type != rpt->cmd_F001._lc_vcu_version)  // 同步mcu端VCU类型
        {
            switch ( rpt->cmd_F001._lc_vcu_version )
            {
                case 1:  case 2:
                    lock_type = rpt->cmd_F001._lc_vcu_version;
                break;
                default:
                    lock_type = 1;
                break;
            }
            cfg_set_para(CFG_ITEM_EVENT_LOCKTYPE, (void *)&lock_type, lock_type_len);
            log_o(LOG_FOTON,"carlock set vcu type is:%d",lock_type);
        }
        ft_lock_information.bind = rpt->cmd_F001._lc_bind_st;
        ft_lock_information.lock = rpt->cmd_F001._lc_lock_st;
        time = tm_get_time();
    }
}

/* xpc mpu read mcu msg end*/

void ft_lock_car_report(ft_stat_t *state)
{
    lc_state = state;
    if(ft_allow_sleep)
    {
        return ;
    }
    if ((state->online == 1) && (state->login == 1))  //连接平台成功
    {
        foton_msg_data_startup(state); //启动信息上报
        foton_lc_rpt_get_report(state);
    }
}

void ft_lock_car_event_poll(ft_stat_t *state)
{
    foton_lockcar_result_st_check();
    ft_lock_car_report(state);
    ft_lock_car_para_sync_form_mcu();
    ft_emergency_unlock_main(state);
}

/* foton carlock parameter init */
int foton_lc_init(int phase)
{
    int ret = 0;
    //mcu_lc_para_back_t mcu_para;
    //unsigned int mcu_para_len = sizeof(mcu_lc_para_back_t);
    switch (phase)
    {
        case INIT_PHASE_INSIDE:
        {
            pthread_mutex_init(&lockcar_mutex, NULL);
            pthread_mutex_init(&lccmd_mutex, NULL);
            foton_lst_init();
            //memset( &ft_lock_information , 0 , sizeof(foton_lc_infor) );
        }
        break;
        case INIT_PHASE_RESTORE:
            break;
        case INIT_PHASE_OUTSIDE:
        {
            //注册spi数据接收处理接口
            //ret = scom_tl_reg_proc_fun(SCOM_TL_CHN_FOTON, foton_scom_msg_proc);
            //ret |= shell_cmd_register("foton_lc_04", foton_lc_04, "foton_lc_04 test");
            //ret |= shell_cmd_register("foton_lc_05", foton_lc_05, "foton_lc_05 test");
            //ret |= shell_cmd_register("ftlcdump", foton_lc_shell_dump_sync_info, "dump lock car sync information");
            //ret |= cfg_get_para ( CFG_ITEM_MCU_LC_PARA_BACK, &mcu_para, &mcu_para_len);

            //ft_lock_information.bind = mcu_para.bindst;
            //ft_lock_information.lock = mcu_para.lockst;
        }
        break;
        default:
            break;
    }

    return ret;
}
/* foton carlock parameter init end*/

//shell demo
static int shcmd_locktest(unsigned argc, const char **argv)
{
    sh_leave(0);
    return 0; 
}
DECLARE_SHCMD(locktest,
    "get app version",
    "Usage: version\n");

    //test lockcar bind/unbind command
int foton_lc_04(int argc, const char **argv)
{
    unsigned int Req;
    foton_lc_spi_cmd cmd;

    if (argc != 1)
    {
        shellprintf(" usage: HOZON_PP_Setsuspend <xcall req> para 0 bind 1 unbind\r\n");
        return -1;
    }

    sscanf(argv[0], "%u", &Req);

    cmd.msgid = 0x04;
    cmd.usrlen = 1;
    cmd._04_pfm_type = Req;

    ft_lockcarcmd_msg_send((unsigned char*) &cmd, 4 + cmd.usrlen);
    return 0;
}

//test lockcar lock/unlock/就地锁车
int foton_lc_05(int argc, const char **argv)
{
    unsigned int Req,speed;
    foton_lc_spi_cmd cmd;

    if (argc != 2)
    {
        shellprintf(" usage: HOZON_PP_Setsuspend <xcall req> 0 lock 1 unlock \r\n");
        return -1;
    }

    sscanf(argv[0], "%u", &Req);
    sscanf(argv[1], "%u", &speed);

    cmd.msgid = 0x05;
    cmd.usrlen = 11;
    cmd._05_pfm_type = Req;
    cmd._05_limit_max = 0; 
    cmd._05_limit_type = 0;

    if(Req == 4 || Req == 3)
    {
        cmd._05_limit_max = speed; 
    }
    ft_lockcarcmd_msg_send((unsigned char*) &cmd, 4 + cmd.usrlen);
    return 0;
}
int foton_lc_shell_dump_sync_info(int argc,char* argv[])
{
    shellprintf("lock sync information\r\n");
    shellprintf("bind st       : %d\r\n",ft_lock_information.bind);
    shellprintf("lock st       : %d\r\n",ft_lock_information.lock);
    // shellprintf("auto lock st  : %d\r\n",ft_lock_information.auto_lock_st);
    // shellprintf("lock check st : %x\r\n",ft_lock_information.lock_check_st);
    // shellprintf("bind cmd from : %x\r\n",ft_lock_information.bind_cmd_from);
    // shellprintf("offline st    : %d\r\n",ft_lock_information.offline_st);
    return 0;
}
