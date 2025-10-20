#include "foton_extend.h"
#include "foton_hf_data.h"
#include "cfg_api.h"
#include "sock_api.h"
#include "aes.h"
#include "tcom_api.h"
#include "lcctrl_api.h"
#include "foton_api.h"
#include "timer.h"
#include "dev_api.h"
#include "scom_msg_def.h"
#include "foton_data.h"

typedef struct
{
    unsigned char data[ FT_HF_PACK_DATA_LENGTH ];
    unsigned int data_length;
    list_t link;
} FOTON_HF_DATA_ST;

#define FOTON_HF_LIST_NODE_MAX      500


//lcctrl send data list
static list_t ft_hfdata_free; //空闲数据链表
static list_t ft_hfdata_used; //远控发送数据链表

FOTON_HF_DATA_ST ft_hfdata_rpt_mem[FOTON_HF_LIST_NODE_MAX];

extern pthread_mutex_t send_mutex;
extern uint16_t Reverse16(uint16_t value);

pthread_mutex_t ft_hfdata_listmtx;
//pthread_mutex_t ft_ctrl_datamtx;

// #define INST_HF_LOCK()          pthread_mutex_lock(&ft_ctrl_datamtx)
// #define INST_HF_UNLOCK()        pthread_mutex_unlock(&ft_ctrl_datamtx)

#define INST_HF_DATA_LOCK()          pthread_mutex_lock(&ft_hfdata_listmtx)
#define INST_HF_DATA_UNLOCK()        pthread_mutex_unlock(&ft_hfdata_listmtx)

//push send message in list
//将发送消息放到ft_hfdata_used 链表中
static int foton_hfdata_rpt_msg_put(unsigned char* msg , unsigned int msg_length)
{
    list_t *node;
    FOTON_HF_DATA_ST *rpt = NULL;
    //RTCTIME time;

    if( msg == NULL || msg_length > FT_HF_PACK_DATA_LENGTH )
    {
        log_e(LOG_FOTON ,"Input parameter error , length %d",msg_length);
        return -1;
    }

    INST_HF_DATA_LOCK();

    if (rpt == NULL)
    {
        if ((node = list_get_head(&ft_hfdata_free)) == NULL)
        {
            log_e(LOG_FOTON, "report buffer is overflow");
        }
        else
        {
            rpt = list_entry(node, FOTON_HF_DATA_ST, link);
            rpt->data_length = msg_length;
            memcpy( rpt->data , msg , msg_length);
            list_add_tail(&ft_hfdata_used, node);
        }
    }

    INST_HF_DATA_UNLOCK();

    return rpt ? 1 : 0;
}

//get list message send
//获取ft_hfdata_used链表消息并调用sock_send发送
static int foton_hfdata_rpt_msg_get_report( ft_stat_t *state )
{
    list_t *node = NULL;
    FOTON_HF_DATA_ST *rpt = NULL;
    int res = 0;

    INST_HF_DATA_LOCK();

    if ((node = list_get_head(&ft_hfdata_used)) == NULL)
    {
       //log_e(LOG_FOTON, "lcrptlst_used list is null"); 
       //do nothing
    }
    else
    {
        rpt = list_entry(node, FOTON_HF_DATA_ST, link);
        if(rpt)
        {
            pthread_mutex_lock(&send_mutex);

            res = sock_send_ext(state->socket, rpt->data , rpt->data_length, NULL);

            protocol_dump(LOG_FOTON, "FOTON_HF", rpt->data, rpt->data_length, 1);

            if (res < 0)
            {
                log_e(LOG_FOTON, "socket send error, reset protocol");
                list_add_tail(&ft_hfdata_used, node);
                ft_reset(state);
                pthread_mutex_unlock(&send_mutex);
                INST_HF_DATA_UNLOCK();
                return -1;
            }
            else if (res == 0)
            {
                list_add_tail(&ft_hfdata_used, node);
                log_e(LOG_FOTON, "unack list is full, send is canceled");
            }
            else
            {
                list_add_tail(&ft_hfdata_free, &(rpt->link));     // free node
                log_i( LOG_FOTON , " foton hfdata upload , put list free ");
            }
            pthread_mutex_unlock(&send_mutex);
        }

        // list_add_tail(&ft_hfdata_free, &(rpt->link));     // free node
        // log_i( LOG_FOTON , " ft ctrl upload , put list free ");
    }

    INST_HF_DATA_UNLOCK();
    
    return rpt ? 1 : 0;
}
//数据上报
void foton_hfdata_msg_report(ft_stat_t *state)
{
    if ((state->online == 1) && (state->login == 1))  //连接平台成功
    {
        foton_hfdata_rpt_msg_get_report(state);
    }
}


/****************************************************************
function:     ft_hfdata_do_send
description:  foton hfdata message send to TSP
input:        ft_stat_t, send data , send data length , event ID
output:       none
return:       none
****************************************************************/
//组远控数据并将发送消息放到ft_hfdata_used 链表中 ft_lcctrl_do_send
int ft_hfdata_do_send ( unsigned char type,unsigned char* data , int length , unsigned short event_id ,unsigned char dir )
{
    unsigned char sdata[ FT_HF_PACK_DATA_LENGTH ];
    uint32_t flowid = 0 , len = 0 ,res = 0 , head_len = 0;
    uint16_t len_tage = 0;
    RTCTIME time;
    
    if( data == NULL && length > 0 )
    {
        log_e( LOG_FOTON ," Input para err %d", length );
        return -1;
    }
    
    memset( sdata , 0, FT_HF_PACK_DATA_LENGTH);
    tm_get_abstime(&time);

    len = ft_pack_head( type , dir , sdata);
    
    len_tage = len;
    len += 2;
    head_len = len;
    
    if(type == FT_EXTEND_DOWN_ACK_UP)
    {
        memcpy( sdata + len, data, FT_CTRL_FLOWID_LENGTH );
        len += FT_CTRL_FLOWID_LENGTH;
    }
    else{
        sdata[len++] = time.year - 2000;
        sdata[len++] = time.mon;
        sdata[len++] = time.mday;
        sdata[len++] = time.hour;
        sdata[len++] = time.min;
        sdata[len++] = time.sec;
    }

    flowid = 0;//ft_get_extend_flowid();
    sdata[len++] = flowid >>16;
    sdata[len++] = flowid >>8;
    sdata[len++] = flowid;

    sdata[len++] = FT_EXTEND_PROCTOL_VERSION;
    sdata[len++] = FT_EXTEND_PROCTOL_SUB_VERSION; 

    sdata[len++] = event_id >> 8;
    sdata[len++] = event_id ;

    sdata[len++] = length >> 8;
    sdata[len++] = length;

    if(length > 0)
    {
        memcpy( sdata + len, data , length);
        len += length;
    }

    sdata[ len_tage++ ] = ( len - head_len ) >> 8;
    sdata[ len_tage++ ] = ( len - head_len );

    sdata[len] = ft_checksum(sdata + 2, len - 2);
    len++;
    //将发送消息放到ft_hfdata_used 链表中
    res = foton_hfdata_rpt_msg_put( sdata , len );
    return res;
}


/****************************************************************
function:     ft_hfdata_init
description:  foton remote control initialize
input:        void
output:       none
return:       none
****************************************************************/
//初始化foton远程控制
int ft_hfdata_init( INIT_PHASE phase )
{
    int ret = 0 , i = 0;
    
    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            
            //add foton remote control message send
            list_init(&ft_hfdata_free);
            list_init(&ft_hfdata_used);
            memset( ft_hfdata_rpt_mem , 0 , sizeof(ft_hfdata_rpt_mem) );
            for( i = 0 ; i < (ARRAY_SZ(ft_hfdata_rpt_mem)) ; i++)
            {
                list_add_tail( &ft_hfdata_free, &ft_hfdata_rpt_mem[i].link );
            }
            break;
        case INIT_PHASE_RESTORE:
            break;
        case INIT_PHASE_OUTSIDE:
            break;
    }

    return ret;
}