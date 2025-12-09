#include "foton_extend.h"
#include "foton_ctrl.h"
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
#include "shell_api.h"
#include "../lcctrl/lcctrl_req.h"
#include "../lcctrl/lcctrl_air.h"
#include "../../../internal_signals.h"
#include "can.h"
#include "xpc.h"

typedef struct
{
    unsigned char data[ FT_CTRL_PACK_DATA_LENGTH ];
    unsigned int data_length;
    list_t link;
} FOTON_CTRL_DATA_ST;

#define FOTON_LCCTRL_LIST_NODE_MAX      300

static FT_LCCTRLNEW_ST ft_newctrl[FT_CTRL_NEWCMD_MAX];
//lcctrl send data list
static list_t ft_ctrl_free;
static list_t ft_ctrl_used;

static FOTON_CTRL_DATA_ST ft_ctrl_rpt_mem[FOTON_LCCTRL_LIST_NODE_MAX];

timer_t ft_ctrl_random_timer;

extern pthread_mutex_t send_mutex;
extern uint16_t Reverse16(uint16_t value);

pthread_mutex_t ft_ctrl_listmtx;
pthread_mutex_t ft_ctrl_datamtx;

#define INST_CTRL_LOCK()          pthread_mutex_lock(&ft_ctrl_datamtx)
#define INST_CTRL_UNLOCK()        pthread_mutex_unlock(&ft_ctrl_datamtx)

#define INST_CTRL_DATA_LOCK()          pthread_mutex_lock(&ft_ctrl_listmtx)
#define INST_CTRL_DATA_UNLOCK()        pthread_mutex_unlock(&ft_ctrl_listmtx)


int ft_lcctrl_do_send ( unsigned char type , unsigned char* data , int length , unsigned short event_id ,unsigned char dir );

/*  add foton remote control send platfrom messages on list  */

//push send message in list
static int foton_ctrl_rpt_msg_put(unsigned char* msg , unsigned int msg_length)
{
    list_t *node;
    FOTON_CTRL_DATA_ST *rpt = NULL;
    //RTCTIME time;

    if( msg == NULL || msg_length > FT_CTRL_PACK_DATA_LENGTH )
    {
        log_e(LOG_FOTON ,"Input parameter error , length %d",msg_length);
        return -1;
    }

    INST_CTRL_DATA_LOCK();

    if (rpt == NULL)
    {
        if ((node = list_get_head(&ft_ctrl_free)) == NULL)
        {
            log_e(LOG_FOTON, "report buffer is overflow");
        }
        else
        {
            rpt = list_entry(node, FOTON_CTRL_DATA_ST, link);
            rpt->data_length = msg_length;
            memcpy( rpt->data , msg , msg_length);
            list_add_tail(&ft_ctrl_used, node);
        }
    }

    INST_CTRL_DATA_UNLOCK();

    return rpt ? 1 : 0;
}

//get list message send
static int foton_ctrl_rpt_msg_get_report( ft_stat_t *state )
{
    list_t *node = NULL;
    FOTON_CTRL_DATA_ST *rpt = NULL;
    int res = 0;

    INST_CTRL_DATA_LOCK();

    if ((node = list_get_head(&ft_ctrl_used)) == NULL)
    {
       //log_e(LOG_FOTON, "lcrptlst_used list is null"); 
       //do nothing
    }
    else
    {
        rpt = list_entry(node, FOTON_CTRL_DATA_ST, link);
        if(rpt)
        {
            pthread_mutex_lock(&send_mutex);

            res = sock_send_ext(state->socket, rpt->data , rpt->data_length, NULL);

            protocol_dump(LOG_FOTON, "LCCTRL", rpt->data, rpt->data_length, 1);

            if (res < 0)
            {
                log_e(LOG_FOTON, "socket send error, reset protocol");
                list_add_tail(&ft_ctrl_used, node);
                ft_reset(state);
                pthread_mutex_unlock(&send_mutex);
                INST_CTRL_DATA_UNLOCK();
                return -1;
            }
            else if (res == 0)
            {
                list_add_tail(&ft_ctrl_used, node);
                log_e(LOG_FOTON, "unack list is full, send is canceled");
            }
            else
            {
                list_add_tail(&ft_ctrl_free, &(rpt->link));     // free node
                log_i( LOG_FOTON , " ft ctrl upload , put list free ");
            }
            pthread_mutex_unlock(&send_mutex);
        }

    }

    INST_CTRL_DATA_UNLOCK();
    
    return rpt ? 1 : 0;
}

void foton_lcctrl_msg_report(ft_stat_t *state)
{
    if ((state->online == 1) && (state->login == 1))  //连接平台成功
    {
        foton_ctrl_rpt_msg_get_report(state);
    }
}

/*  add end*/



//发送到LCCTRL远控模块去处理
static int ft_tcom_send_lcctrl( FT_LCCTRLNEW_ST* re_cmd )
{
    TCOM_MSG_HEADER msg;
    tsp_ctrl_msg send;
    
    memset( &send , 0 , sizeof(tsp_ctrl_msg) );

    send.ctrlid = re_cmd->ctrl_cmd;                         //ID
    send.other_para.ctrlopt = re_cmd->ctrl_cmd_ex;          //子命令 

    switch (send.ctrlid)
    {
        case FT_CTRL_OPEN_AIR_CONDITIIONER:
        {
            send.other_para.holdtime = re_cmd->ctrl_parameter.holdtime;//持续时间 单位:s
            send.other_para.temp = re_cmd->ctrl_parameter.temp;        //设定温度 
            send.other_para.airmode = re_cmd->ctrl_parameter.airmode;  //除霜开关 1：开，2：关
            break;
        }
        case FT_CTRL_OPEN_SEAT_HEATING:
        case FT_CTRL_OPEN_STEERING_WHEEL_HEATING:
        {
            send.other_para.holdtime = re_cmd->ctrl_parameter.holdtime;//持续时间 单位:s
            send.other_para.gear = re_cmd->ctrl_parameter.gear;//持续时间 单位:s
            break;
        }
        case FT_CTRL_OPEN_MIRROR_HEATING:
        {
            send.other_para.holdtime = re_cmd->ctrl_parameter.holdtime;//持续时间 单位:s
            break;
        }
        case FT_CTRL_CLOSE_AIR_CONDITIONER:
        case FT_CTRL_CLOSE_SEAT_HEATING:
        case FT_CTRL_CLOSE_STEERING_WHEEL_HEATING:
        case FT_CTRL_CLOSE_SCHEDULED_CHARGING:
        case FT_CTRL_CLOSE_MIRROR_HEATING:
        case FT_CTRL_OPEN_INSTANT_CHARGING:
        case FT_CTRL_CLOSE_INSTANT_CHARGING:
            break;
        case FT_CTRL_OPEN_SCHEDULED_CHARGING:
            memcpy(send.other_para.ordertime, re_cmd->ctrl_parameter.ordertime, sizeof(re_cmd->ctrl_parameter.ordertime));//预约出行时间
            memcpy(send.other_para.endtime, re_cmd->ctrl_parameter.endtime, sizeof(re_cmd->ctrl_parameter.endtime));//预约结束时间
            send.other_para.orderRes = re_cmd->ctrl_parameter.orderheat_reset;   //重复开关
            send.other_para.FullCharge_Flag = re_cmd->ctrl_parameter.FullCharge_Flag;   //直至充满
            break;
        case FT_CTRL_OPEN_BATTERY_HEAT:
        case FT_CTRL_CLOSE_BATTERY_HEAT:
            break;
        case FT_CTRL_OPEN_COLD_MACHINE:
        case FT_CTRL_TEMPERATURE_SET:
            send.other_para.holdtime = re_cmd->ctrl_parameter.holdtime;//打冷持续时间 单位:s
            send.other_para.temp = re_cmd->ctrl_parameter.temp;        //打冷设定温度 
            break;
        case FT_CTRL_CLOSE_COLD_MACHINE:
        case FT_CTRL_MANUAL_DEFROST:
        case FT_CTRL_OPEN_CHARGE_KEEPWARM:
        case FT_CTRL_CLOSE_CHARGE_KEEPWARM:
            break;
        case FT_CTRL_OPEN_V2G:
            send.other_para.v2g_soc = re_cmd->ctrl_parameter.v2g_soc;
            break;
        case FT_CTRL_OPEN_SCHEDULED_V2G:
            send.other_para.v2g_soc = re_cmd->ctrl_parameter.v2g_soc;
            memcpy(send.other_para.ordertime, re_cmd->ctrl_parameter.ordertime, sizeof(re_cmd->ctrl_parameter.ordertime));//预约出行时间
            break;
        case FT_CTRL_CLOSE_V2G:
        case FT_CTRL_CLOSE_SCHEDULEDE_V2G:
        case FT_CTRL_CLOSE_DISCHARGE:
            break;
        default:
            log_e(LOG_FOTON, "invalid command 0x%02x", send.ctrlid);
            break;
    }
    // send.other_para.holdtime = re_cmd->ctrl_parameter.holdtime;//打冷持续时间 单位:s
    // send.other_para.temp = re_cmd->ctrl_parameter.temp;        //打冷设定温度 
    // send.other_para.defrost = re_cmd->ctrl_parameter.defrost;  //除霜开关 1：开，2：关
    
    memcpy( send.flowid, re_cmd->flowid, FT_CTRL_FLOWID_LENGTH);//流水号
    log_i(LOG_FOTON,"flowid[%x %x %x %x %x %x]",re_cmd->flowid[0],re_cmd->flowid[1],re_cmd->flowid[2],re_cmd->flowid[3],re_cmd->flowid[4],re_cmd->flowid[5]);
    log_i(LOG_FOTON,"ctrl_cmd[%x],ctrl_cmd_ex[%x],holdtime[%d s], temp[%d], defrost[%d]",re_cmd->ctrl_cmd, re_cmd->ctrl_cmd_ex, re_cmd->ctrl_parameter.holdtime, re_cmd->ctrl_parameter.temp, re_cmd->ctrl_parameter.defrost);

    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_LCCTRL;
    msg.msgid    = LCCTRL_MSG_CTRLCMD;
    msg.msglen   = sizeof(tsp_ctrl_msg);
    if (tcom_send_msg(&msg, &send))
    {
        log_e(LOG_FOTON , "lcctrl tcom send fail");
        return -1;
    }

    return 0;
}

//发送到LCCTRL远控模块去处理
static int ft_tcom_send_lcctrl_new( FT_LCCTRLNEW_ST* re_cmd )
{
    tsp_ctrl_msg send;
    
    memset( &send , 0 , sizeof(tsp_ctrl_msg) );

    send.ctrlid = re_cmd->ctrl_cmd;                         //ID
    send.other_para.ctrlopt = re_cmd->ctrl_cmd_ex;          //子命令 
    memcpy(send.other_para.ordertime, re_cmd->ctrl_parameter.ordertime, sizeof(re_cmd->ctrl_parameter.ordertime));//预约时间
    send.other_para.orderRes = re_cmd->ctrl_parameter.orderheat_reset;           //预约重复标识
    memcpy( send.flowid , re_cmd->flowid , FT_CTRL_FLOWID_LENGTH);//流水号
    log_i(LOG_FOTON,"ctrl_cmd[%x],ctrl_cmd_ex[%x],ordertime[%d][%d]",re_cmd->ctrl_cmd,re_cmd->ctrl_cmd_ex,re_cmd->ctrl_parameter.ordertime[0],re_cmd->ctrl_parameter.ordertime[1]);
    log_i(LOG_FOTON,"orderheat_reset[%x],flowid[%x %x %x %x %x %x]",re_cmd->ctrl_parameter.orderheat_reset,re_cmd->flowid[0],re_cmd->flowid[1],re_cmd->flowid[2],re_cmd->flowid[3],re_cmd->flowid[4],re_cmd->flowid[5]);
    
    rmtctl_set_preheat_send_handle(re_cmd->ctrl_cmd, &send);

    return 0;
}

void copy_battheatbuf_to_struct(const char* data, FT_LCCTRLNEW_ST* st) 
{
    //预约加热格式：1预加热类型 + 1预约重复标识 + 6预约时间 + 6流水号
    // 使用 memcpy 逐字节复制数据
    memcpy(&(st->ctrl_cmd), data, sizeof(st->ctrl_cmd));
    data += sizeof(st->ctrl_cmd);

    memcpy(&(st->ctrl_parameter.orderheat_reset), data, sizeof(st->ctrl_parameter.orderheat_reset));
    data += sizeof(st->ctrl_parameter.orderheat_reset);

    memcpy(st->ctrl_parameter.ordertime, data, sizeof(st->ctrl_parameter.ordertime));
    data += sizeof(st->ctrl_parameter.ordertime);
 
    memcpy(st->flowid, data, sizeof(st->flowid));
    data += sizeof(st->flowid);
}

 //启用定时器
void ft_lcctrl_random_timer_start(unsigned int timeout)
{
    tm_start(ft_ctrl_random_timer, timeout , TIMER_TIMEOUT_REL_ONCE);
}

void ft_lcctrl_random_timer_stop()
{
    tm_stop(ft_ctrl_random_timer);
}


void Inst_ft_ctrlnew_mask_set(unsigned char cmd , unsigned char set)
{
    int i = 0;
    INST_CTRL_LOCK();
    for ( i = 0 ; i < FT_CTRL_NEWCMD_MAX ; i++)
    {
        if ( ft_newctrl[i].ctrl_cmd == cmd )
        {
            ft_newctrl[i].mask = set;
        }
    }
    INST_CTRL_UNLOCK();
}


FT_LCCTRLNEW_ST* ft_lcctrl_get_ctrlcmd(unsigned char cmd)
{
    int i = 0;
    for( i = 0 ; i < FT_CTRL_NEWCMD_MAX ; i++)
    {
        if(ft_newctrl[i].ctrl_cmd == cmd )        
        {
            break;
        }
    }
    if( i == FT_CTRL_NEWCMD_MAX )
    {
        return NULL;
    }
    else
    {
        return &ft_newctrl[i];
    }
}

FT_LCCTRLNEW_ST* ft_lcctrl_get_newcmd( unsigned char* flowid)
{
    int i = 0;
    for( i = 0 ; i < FT_CTRL_NEWCMD_MAX ; i++)
    {
        if(memcmp(flowid , ft_newctrl[i].flowid , 6) == 0 )
        {
            break;
        }
    }
    if( i == FT_CTRL_NEWCMD_MAX )
    {
        return NULL;
    }
    else
    {
        return &ft_newctrl[i];
    }
}
//根据控制命令获取流水号
unsigned char* ft_newlcctrl_get_flowid( unsigned char cmd)
{
    int i = 0;
    for( i = 0 ; i < FT_CTRL_NEWCMD_MAX ; i++)
    {
        if(ft_newctrl[i].ctrl_cmd == cmd )
        {
            break;
        }
    }
    if( i == FT_CTRL_NEWCMD_MAX )
    {
        return NULL;
    }
    else
    {
        return ft_newctrl[i].flowid;
    }
}

int ft_newlcctrl_clean_ctrl_tbl(unsigned char cmd)
{
    int i = 0;
    for( i = 0 ; i < FT_CTRL_NEWCMD_MAX ; i++)
    {    
        if( ft_newctrl[i].ctrl_cmd == cmd )
        {
            break;
        }
    }
    if ( i != FT_CTRL_NEWCMD_MAX )
    {
        memset(&ft_newctrl[i] , 0 , sizeof(FT_LCCTRLNEW_ST) );
    }
    return 0;
}



#if 1

/****************************************************************
function:     ft_lcctrl_do_send
description:  foton lcctrl message send to TSP
input:        ft_stat_t, send data , send data length , event ID
output:       none
return:       none
****************************************************************/
int ft_lcctrl_do_send ( unsigned char type,unsigned char* data , int length , unsigned short event_id ,unsigned char dir )
{
    unsigned char sdata[ FT_CTRL_PACK_DATA_LENGTH ];
    uint32_t flowid = 0 , len = 0 ,res = 0 , head_len = 0;
    uint16_t len_tage = 0;
    RTCTIME time;
    
    if( data == NULL && length > 0 )
    {
        log_e( LOG_FOTON ," Input para err %d", length );
        return -1;
    }
    
    memset( sdata , 0, FT_CTRL_PACK_DATA_LENGTH);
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

    res = foton_ctrl_rpt_msg_put( sdata , len );

#if 0
    pthread_mutex_lock(&send_mutex);

    res = sock_send_ext(state->socket, sdata, len, NULL);

    protocol_dump(LOG_FOTON, "FOTON", sdata, len, 1);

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
#endif
    return res;
}

#endif
/****************************************************************
function:     Inst_ft_lcctrl_cmd_valid_check
description:  check command validity and module idle status
input:        FT_LCCTRL_ST* new_cmd
output:       fill new_cmd parameter
return:       command validity
****************************************************************/
#if 0
int Inst_ft_lcctrl_cmd_valid_check( FT_LCCTRL_ST* new_cmd )
{
    int mod = 0;
    
    switch( new_cmd->ctrl_cmd )
    {
        case FT_CTRL_UNLOCK_DOOR:
        case FT_CTRL_LOCK_DOOR:
            mod = FT_CTRL_CMD_MOD_DCM;
            break;
        case FT_CTRL_CLOSE_ALARM:
        case FT_CTRL_OPEN_ALARM:
        case FT_CTRL_SEEK_VEHILE:
            //log_o( LOG_FOTON , " valid command 0x%x " , new_cmd->ctrl_cmd);
            mod = FT_CTRL_CMD_MOD_BCM;
            break;
        default:
            log_e( LOG_FOTON , " invalid command 0x%x",new_cmd->ctrl_cmd);
            return FT_CTRL_CMD_UNKNOWN;//command unknown
    }

    INST_CTRL_LOCK();

    if( (ft_ctrl[mod].mask == INST_LCCTRL_MASK_USE) &&(tm_get_time() - ft_ctrl[mod].timestamp) > FT_CTRL_CMD_TTMEOUT_MAX )
    {
        log_e( LOG_FOTON , " clean command model table ");
        memset( &ft_ctrl[mod] , 0 , sizeof(FT_LCCTRL_ST) );
    }

    //控制间隔小于10s 或 有指令执行就返回error
    if ( ( (tm_get_time() - ft_ctrl[mod].timestamp) <= FT_CTRL_CMD_ISSUE_TIMEOUT ) || ( ft_ctrl[mod].mask == INST_LCCTRL_MASK_USE ))
    {
        log_e( LOG_FOTON , "Same command requset time interval less than 10s , mask %d", ft_ctrl[mod].mask );
        INST_CTRL_UNLOCK();
        return FT_CTRL_CMD_REQ_NO_OVERTIME;
    }
    else
    {
        ft_ctrl[mod].mask = INST_LCCTRL_MASK_USE;
        ft_ctrl[mod].ctrl_cmd = new_cmd->ctrl_cmd;
        ft_ctrl[mod].timestamp = tm_get_time();
        memcpy(ft_ctrl[mod].flowid , new_cmd->flowid , 6);

        srand((unsigned int)ft_ctrl[mod].timestamp);//reflesh rand
        ft_ctrl[mod].rand[0] = rand() & 0xFF;
        ft_ctrl[mod].rand[1] = rand() & 0xFF;
        ft_ctrl[mod].rand[2] = rand() & 0xFF;

        memcpy( new_cmd->rand , ft_ctrl[mod].rand , 3 );//get rand
        
        log_o( LOG_FOTON , "Cmd 0x%x  Timestamp %ld  rand 0x%02x 0x%02x 0x%02x",\
            ft_ctrl[mod].ctrl_cmd,ft_ctrl[mod].timestamp,ft_ctrl[mod].rand[0] ,ft_ctrl[mod].rand[1],ft_ctrl[mod].rand[2]);
        log_o( LOG_FOTON , "Flowid time 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x",\
            ft_ctrl[mod].flowid[0],ft_ctrl[mod].flowid[1],ft_ctrl[mod].flowid[2],ft_ctrl[mod].flowid[3],ft_ctrl[mod].flowid[4],ft_ctrl[mod].flowid[5]);
    }
    INST_CTRL_UNLOCK();
    
    return FT_CTRL_CMD_VALID;//command valid
    
}
#endif

//指令有效校验
int Inst_ft_lockvehi_cmd_valid_check( FT_LCCTRLNEW_ST* new_cmd )
{
    if( (tm_get_time() - ft_newctrl[CTRL_LOCK_UNLOCK_VEHI].timestamp) > FT_CTRL_CMD_TTMEOUT_MAX )
    {
        log_e( LOG_FOTON , " clean command lock or unlock table ");
        memset( &ft_newctrl[CTRL_LOCK_UNLOCK_VEHI] , 0 , sizeof(FT_LCCTRLNEW_ST) );
    }
    if ( (tm_get_time() - ft_newctrl[CTRL_LOCK_UNLOCK_VEHI].timestamp) <= FT_CTRL_CMD_ISSUE_TIMEOUT ) 
    {
        log_e( LOG_FOTON , "Same command requset time interval less than 10s" );
        return FT_CTRL_ERROR_COMMAND_TOO_FAST;
    }
    else
    {
        ft_newctrl[CTRL_LOCK_UNLOCK_VEHI].ctrl_cmd = new_cmd->ctrl_cmd;
        ft_newctrl[CTRL_LOCK_UNLOCK_VEHI].timestamp = tm_get_time();
        memcpy(ft_newctrl[CTRL_LOCK_UNLOCK_VEHI].flowid , new_cmd->flowid , 6);
        ft_newctrl[CTRL_LOCK_UNLOCK_VEHI].tasknolen = new_cmd->tasknolen;
        memcpy(ft_newctrl[CTRL_LOCK_UNLOCK_VEHI].taskno , new_cmd->taskno , new_cmd->tasknolen);
        log_o( LOG_FOTON , "Cmd 0x%x  Timestamp %ld ", ft_newctrl[CTRL_LOCK_UNLOCK_VEHI].ctrl_cmd,ft_newctrl[CTRL_LOCK_UNLOCK_VEHI].timestamp);
    }
    return FT_CTRL_ERROR_NONE;
}
int Inst_ft_seekvehi_cmd_valid_check( FT_LCCTRLNEW_ST* new_cmd )
{
    if( (tm_get_time() - ft_newctrl[CTRL_SEEK_VEHI].timestamp) > FT_CTRL_CMD_TTMEOUT_MAX )
    {
        log_e( LOG_FOTON , " clean command seekwehi table ");
        memset( &ft_newctrl[CTRL_SEEK_VEHI] , 0 , sizeof(FT_LCCTRLNEW_ST) );
    }
    if ( (tm_get_time() - ft_newctrl[CTRL_SEEK_VEHI].timestamp) <= FT_CTRL_CMD_ISSUE_TIMEOUT ) 
    {
        log_e( LOG_FOTON , "Same command requset time interval less than 10s" );
        return FT_CTRL_ERROR_COMMAND_TOO_FAST;
    }
    else
    {
        ft_newctrl[CTRL_SEEK_VEHI].ctrl_cmd = new_cmd->ctrl_cmd;
        ft_newctrl[CTRL_SEEK_VEHI].timestamp = tm_get_time();
        memcpy(ft_newctrl[CTRL_SEEK_VEHI].flowid , new_cmd->flowid , 6);
        ft_newctrl[CTRL_SEEK_VEHI].tasknolen = new_cmd->tasknolen;
        memcpy(ft_newctrl[CTRL_SEEK_VEHI].taskno , new_cmd->taskno , new_cmd->tasknolen);
        log_o( LOG_FOTON , "Cmd 0x%x  Timestamp %ld ", ft_newctrl[CTRL_SEEK_VEHI].ctrl_cmd,ft_newctrl[CTRL_SEEK_VEHI].timestamp);
    }
    return FT_CTRL_ERROR_NONE;
}
int Inst_ft_window_cmd_valid_check( FT_LCCTRLNEW_ST* new_cmd )
{
    if (ft_platform_get_window() != 0x3)
    {
        log_e(LOG_FOTON, "get window type %d",ft_platform_get_window());
        return FT_CTRL_ERROR_INVALID_COMMAND;
    }
    if( (tm_get_time() - ft_newctrl[CTRL_NEW_CMD_WINDOWN].timestamp) > FT_CTRL_CMD_TTMEOUT_MAX )
    {
        log_e( LOG_FOTON , " clean command window table ");
        memset( &ft_newctrl[CTRL_NEW_CMD_WINDOWN] , 0 , sizeof(FT_LCCTRLNEW_ST) );
    }
    if ( (tm_get_time() - ft_newctrl[CTRL_NEW_CMD_WINDOWN].timestamp) <= FT_CTRL_CMD_ISSUE_TIMEOUT ) 
    {
        log_e( LOG_FOTON , "Same command requset time interval less than 10s" );
        return FT_CTRL_ERROR_COMMAND_TOO_FAST;
    }
    else
    {
        ft_newctrl[CTRL_NEW_CMD_WINDOWN].ctrl_cmd = new_cmd->ctrl_cmd;
        ft_newctrl[CTRL_NEW_CMD_WINDOWN].timestamp = tm_get_time();
        memcpy(ft_newctrl[CTRL_NEW_CMD_WINDOWN].flowid , new_cmd->flowid , 6);
        ft_newctrl[CTRL_NEW_CMD_WINDOWN].tasknolen = new_cmd->tasknolen;
        memcpy(ft_newctrl[CTRL_NEW_CMD_WINDOWN].taskno , new_cmd->taskno , new_cmd->tasknolen);
        log_o( LOG_FOTON , "Cmd 0x%x  Timestamp %ld ", ft_newctrl[CTRL_NEW_CMD_WINDOWN].ctrl_cmd,ft_newctrl[CTRL_NEW_CMD_WINDOWN].timestamp);
    }
    return FT_CTRL_ERROR_NONE;
}
int Inst_ft_seatheating_cmd_valid_check( FT_LCCTRLNEW_ST* new_cmd )
{
    if (ft_platform_get_seat_heat() != 0x1)
    {
        log_e(LOG_FOTON, "get seatheating type %d",ft_platform_get_seat_heat());
        return FT_CTRL_ERROR_INVALID_COMMAND;
    }
    if ( (tm_get_time() - ft_newctrl[CTRL_SEAT_HEATING].timestamp) <= FT_CTRL_CMD_ISSUE_TIMEOUT ) 
    {
        log_e( LOG_FOTON , "Same command requset time interval less than 10s" );
        return FT_CTRL_ERROR_COMMAND_TOO_FAST;
    }
    else
    {
        ft_newctrl[CTRL_SEAT_HEATING].ctrl_cmd = new_cmd->ctrl_cmd;
        ft_newctrl[CTRL_SEAT_HEATING].timestamp = tm_get_time();
        memcpy(ft_newctrl[CTRL_SEAT_HEATING].flowid , new_cmd->flowid , 6);
        ft_newctrl[CTRL_SEAT_HEATING].ctrl_parameter.gear = new_cmd->ctrl_parameter.gear; 
        ft_newctrl[CTRL_SEAT_HEATING].ctrl_parameter.holdtime = new_cmd->ctrl_parameter.holdtime; 
        ft_newctrl[CTRL_SEAT_HEATING].tasknolen = new_cmd->tasknolen;
        memcpy(ft_newctrl[CTRL_SEAT_HEATING].taskno , new_cmd->taskno , new_cmd->tasknolen);
        log_o( LOG_FOTON , "Cmd 0x%x  Timestamp %ld gear:%d", ft_newctrl[CTRL_SEAT_HEATING].ctrl_cmd,ft_newctrl[CTRL_SEAT_HEATING].timestamp, ft_newctrl[CTRL_SEAT_HEATING].ctrl_parameter.gear);
    }
    return FT_CTRL_ERROR_NONE;
}
int Inst_ft_steering_cmd_valid_check( FT_LCCTRLNEW_ST* new_cmd )
{
    if (ft_platform_get_steering() != 0x1)
    {
        log_e(LOG_FOTON, "get steering type %d",ft_platform_get_steering());
        return FT_CTRL_ERROR_INVALID_COMMAND;
    }
    if ( (tm_get_time() - ft_newctrl[CTRL_STEERING_WHEEL_HEATING].timestamp) <= FT_CTRL_CMD_ISSUE_TIMEOUT ) 
    {
        log_e( LOG_FOTON , "Same command requset time interval less than 10s" );
        return FT_CTRL_ERROR_COMMAND_TOO_FAST;
    }
    else
    {
        ft_newctrl[CTRL_STEERING_WHEEL_HEATING].ctrl_cmd = new_cmd->ctrl_cmd;
        ft_newctrl[CTRL_STEERING_WHEEL_HEATING].timestamp = tm_get_time();
        memcpy(ft_newctrl[CTRL_STEERING_WHEEL_HEATING].flowid , new_cmd->flowid , 6);
        ft_newctrl[CTRL_STEERING_WHEEL_HEATING].tasknolen = new_cmd->tasknolen;
        ft_newctrl[CTRL_STEERING_WHEEL_HEATING].ctrl_parameter.holdtime = new_cmd->ctrl_parameter.holdtime;
        ft_newctrl[CTRL_STEERING_WHEEL_HEATING].ctrl_parameter.gear = new_cmd->ctrl_parameter.gear; 
        memcpy(ft_newctrl[CTRL_STEERING_WHEEL_HEATING].taskno , new_cmd->taskno , new_cmd->tasknolen);
        log_o( LOG_FOTON , "Cmd 0x%x  Timestamp %ld gear:%d", ft_newctrl[CTRL_STEERING_WHEEL_HEATING].ctrl_cmd,ft_newctrl[CTRL_STEERING_WHEEL_HEATING].timestamp ,ft_newctrl[CTRL_STEERING_WHEEL_HEATING].ctrl_parameter.gear);
    }
    return FT_CTRL_ERROR_NONE;
}
int Inst_ft_mirrorheating_cmd_valid_check( FT_LCCTRLNEW_ST* new_cmd )
{
    if ( (tm_get_time() - ft_newctrl[CTRL_OPENMIRROR_HEATING].timestamp) <= FT_CTRL_CMD_ISSUE_TIMEOUT ) 
    {
        log_e( LOG_FOTON , "Same command requset time interval less than 10s" );
        return FT_CTRL_ERROR_COMMAND_TOO_FAST;
    }
    else
    {
        ft_newctrl[CTRL_OPENMIRROR_HEATING].ctrl_cmd = new_cmd->ctrl_cmd;
        ft_newctrl[CTRL_OPENMIRROR_HEATING].timestamp = tm_get_time();
        memcpy(ft_newctrl[CTRL_OPENMIRROR_HEATING].flowid , new_cmd->flowid , 6);
        ft_newctrl[CTRL_OPENMIRROR_HEATING].tasknolen = new_cmd->tasknolen;
        ft_newctrl[CTRL_OPENMIRROR_HEATING].ctrl_parameter.holdtime = new_cmd->ctrl_parameter.holdtime;
        memcpy(ft_newctrl[CTRL_OPENMIRROR_HEATING].taskno , new_cmd->taskno , new_cmd->tasknolen);
        log_o( LOG_FOTON , "Cmd 0x%x  Timestamp %ld ", ft_newctrl[CTRL_OPENMIRROR_HEATING].ctrl_cmd,ft_newctrl[CTRL_OPENMIRROR_HEATING].timestamp);
    }
    return FT_CTRL_ERROR_NONE;
}
int Inst_ft_scheduled_charging_cmd_valid_check( FT_LCCTRLNEW_ST* new_cmd )
{
    if ( (tm_get_time() - ft_newctrl[CTRL_SCHEDULED_CHARGING].timestamp) <= FT_CTRL_CMD_ISSUE_TIMEOUT ) 
    {
        log_e( LOG_FOTON , "Same command requset time interval less than 10s" );
        return FT_CTRL_ERROR_COMMAND_TOO_FAST;
    }
    else
    {
        ft_newctrl[CTRL_SCHEDULED_CHARGING].ctrl_cmd = new_cmd->ctrl_cmd;
        ft_newctrl[CTRL_SCHEDULED_CHARGING].timestamp = tm_get_time();
        memcpy(ft_newctrl[CTRL_SCHEDULED_CHARGING].flowid , new_cmd->flowid , 6);
        ft_newctrl[CTRL_SCHEDULED_CHARGING].tasknolen = new_cmd->tasknolen;
        memcpy(ft_newctrl[CTRL_SCHEDULED_CHARGING].taskno , new_cmd->taskno , new_cmd->tasknolen);
        memcpy(ft_newctrl[CTRL_SCHEDULED_CHARGING].ctrl_parameter.ordertime , new_cmd->ctrl_parameter.ordertime , 2);
        memcpy(ft_newctrl[CTRL_SCHEDULED_CHARGING].ctrl_parameter.endtime , new_cmd->ctrl_parameter.endtime , 2);
        ft_newctrl[CTRL_SCHEDULED_CHARGING].ctrl_parameter.orderheat_reset = new_cmd->ctrl_parameter.orderheat_reset; 
        log_o( LOG_FOTON , "Cmd 0x%x  Timestamp %ld ", ft_newctrl[CTRL_SCHEDULED_CHARGING].ctrl_cmd,ft_newctrl[CTRL_SCHEDULED_CHARGING].timestamp);
    }
    return FT_CTRL_ERROR_NONE;
}
int Inst_ft_instant_charging_cmd_valid_check( FT_LCCTRLNEW_ST* new_cmd )
{
    if( (tm_get_time() - ft_newctrl[CTRL_INSTANT_CHARGING].timestamp) > FT_CTRL_CMD_TTMEOUT_MAX )
    {
        log_e( LOG_FOTON , " clean command instant_charging table ");
        memset( &ft_newctrl[CTRL_INSTANT_CHARGING] , 0 , sizeof(FT_LCCTRLNEW_ST) );
    }
    if ( (tm_get_time() - ft_newctrl[CTRL_INSTANT_CHARGING].timestamp) <= FT_CTRL_CMD_ISSUE_TIMEOUT ) 
    {
        log_e( LOG_FOTON , "Same command requset time interval less than 10s" );
        return FT_CTRL_ERROR_COMMAND_TOO_FAST;
    }
    else
    {
        ft_newctrl[CTRL_INSTANT_CHARGING].ctrl_cmd = new_cmd->ctrl_cmd;
        ft_newctrl[CTRL_INSTANT_CHARGING].timestamp = tm_get_time();
        memcpy(ft_newctrl[CTRL_INSTANT_CHARGING].flowid , new_cmd->flowid , 6);
        ft_newctrl[CTRL_INSTANT_CHARGING].tasknolen = new_cmd->tasknolen;
        memcpy(ft_newctrl[CTRL_INSTANT_CHARGING].taskno , new_cmd->taskno , new_cmd->tasknolen);
        log_o( LOG_FOTON , "Cmd 0x%x  Timestamp %ld ", ft_newctrl[CTRL_INSTANT_CHARGING].ctrl_cmd,ft_newctrl[CTRL_INSTANT_CHARGING].timestamp);
    }
    return FT_CTRL_ERROR_NONE;
}
int Inst_ft_battheart_cmd_valid_check( FT_LCCTRLNEW_ST* new_cmd )
{
    int mod = 0;

    //车型配置字检查,检查车型是否开启预约加热功能
    //控制命令和控制参数检查
    switch( new_cmd->ctrl_cmd )
    {
        case FT_CTRL_OPEN_BATTERY_HEAT:
            //远控任务重复检查，当前只检测预开启电池加热指令
            if (new_cmd->ctrl_parameter.parid03 != 0x03)
            {
                return FT_CTRL_ERROR_INVALID_PARAMETER;
            }
            if (new_cmd->ctrl_parameter.parid04 != 0x04)
            {
                return FT_CTRL_ERROR_INVALID_PARAMETER;
            }
            if ((new_cmd->ctrl_parameter.ordertime[0] > 24) || (new_cmd->ctrl_parameter.ordertime[1] > 59))
            {
                return FT_CTRL_ERROR_INVALID_PARAMETER;
            }
            mod = FT_CTRL_CMD_MOD_BCM;
            break;
        case FT_CTRL_CLOSE_BATTERY_HEAT:
            mod = FT_CTRL_CMD_MOD_BCM;
            break;
        default:
            log_e( LOG_FOTON , " invalid command 0x%x",new_cmd->ctrl_cmd);
            return FT_CTRL_ERROR_INVALID_COMMAND;//command unknown
    }

    //控制间隔小于10s 或 有指令执行就返回error
    if ( (ft_newctrl[CTRL_BATTERY_HEAT2].ctrl_cmd != 0) && ((tm_get_time() - ft_newctrl[CTRL_BATTERY_HEAT2].timestamp) <= FT_CTRL_CMD_ISSUE_TIMEOUT )) 
    {
        log_e( LOG_FOTON , "Same command requset time interval less than 10s [1]");
        return FT_CTRL_ERROR_COMMAND_TOO_FAST;
    }
    
    if ( (tm_get_time() - ft_newctrl[CTRL_BATTERY_HEAT1].timestamp) <= FT_CTRL_CMD_ISSUE_TIMEOUT ) 
    {
        log_e( LOG_FOTON , "Same command requset time interval less than 10s [0]" );
        return FT_CTRL_ERROR_COMMAND_TOO_FAST;
    }
    else
    {
        if (ft_newctrl[CTRL_BATTERY_HEAT1].cmd_status == 1)
        {
            ft_newctrl[CTRL_BATTERY_HEAT2].ctrl_cmd = new_cmd->ctrl_cmd;
            ft_newctrl[CTRL_BATTERY_HEAT2].timestamp = tm_get_time();
            memcpy(ft_newctrl[CTRL_BATTERY_HEAT2].flowid , new_cmd->flowid , 6);
            memcpy(ft_newctrl[CTRL_BATTERY_HEAT2].ctrl_parameter.ordertime , new_cmd->ctrl_parameter.ordertime , 2);
            ft_newctrl[CTRL_BATTERY_HEAT2].ctrl_parameter.orderheat_reset = new_cmd->ctrl_parameter.orderheat_reset; 
            ft_newctrl[CTRL_BATTERY_HEAT2].tasknolen = new_cmd->tasknolen;
            memcpy(ft_newctrl[CTRL_BATTERY_HEAT2].taskno , new_cmd->taskno , new_cmd->tasknolen);

            log_e(LOG_FOTON,"ft_newctrl[CTRL_BATTERY_HEAT2] set ctrl_cmd[%x],ctrl_cmd_ex[%x],ordertime[%d][%d]",ft_newctrl[CTRL_BATTERY_HEAT2].ctrl_cmd,ft_newctrl[CTRL_BATTERY_HEAT2].ctrl_cmd_ex,ft_newctrl[CTRL_BATTERY_HEAT2].ctrl_parameter.ordertime[0],ft_newctrl[CTRL_BATTERY_HEAT2].ctrl_parameter.ordertime[1]);
            log_e(LOG_FOTON,"ft_newctrl[CTRL_BATTERY_HEAT2] set orderheat_reset[%x],flowid[%x %x %x %x %x %x]",ft_newctrl[CTRL_BATTERY_HEAT2].ctrl_parameter.orderheat_reset,ft_newctrl[CTRL_BATTERY_HEAT2].flowid[0],ft_newctrl[CTRL_BATTERY_HEAT2].flowid[1],ft_newctrl[CTRL_BATTERY_HEAT2].flowid[2],ft_newctrl[CTRL_BATTERY_HEAT2].flowid[3],ft_newctrl[CTRL_BATTERY_HEAT2].flowid[4],ft_newctrl[CTRL_BATTERY_HEAT2].flowid[5]);
              
        }
        else
        {
            ft_newctrl[CTRL_BATTERY_HEAT1].ctrl_cmd = new_cmd->ctrl_cmd;
            ft_newctrl[CTRL_BATTERY_HEAT1].timestamp = tm_get_time();
            memcpy(ft_newctrl[CTRL_BATTERY_HEAT1].flowid , new_cmd->flowid , 6);
            memcpy(ft_newctrl[CTRL_BATTERY_HEAT1].ctrl_parameter.ordertime , new_cmd->ctrl_parameter.ordertime , 2);
            ft_newctrl[CTRL_BATTERY_HEAT1].ctrl_parameter.orderheat_reset = new_cmd->ctrl_parameter.orderheat_reset; 
            ft_newctrl[CTRL_BATTERY_HEAT1].tasknolen = new_cmd->tasknolen;
            memcpy(ft_newctrl[CTRL_BATTERY_HEAT1].taskno , new_cmd->taskno , new_cmd->tasknolen);
        }

        log_o( LOG_FOTON , "Cmd 0x%x  Timestamp %ld ", ft_newctrl[mod].ctrl_cmd,ft_newctrl[mod].timestamp);
    }

    return FT_CTRL_ERROR_NONE;
}

//打冷参数检查和赋值
int Inst_ft_cold_cmd_valid_check( FT_LCCTRLNEW_ST* new_cmd )
{

    //车型配置字检查,检查车型是否开启打冷功能
    if (ft_platform_get_remote_cool() != 0x1)
    {
        log_e(LOG_FOTON, "get cold type %d",ft_platform_get_remote_cool());
        return FT_CTRL_ERROR_INVALID_COMMAND;
    }
    //控制命令和控制参数检查
    switch( new_cmd->ctrl_cmd )
    {
        case FT_CTRL_OPEN_COLD_MACHINE:
            if (new_cmd->ctrl_parameter.holdparid01 != 0x01)
            {
                return FT_CTRL_ERROR_INVALID_PARAMETER;
            }
            if (new_cmd->ctrl_parameter.holdparid06 != 0x06)
            {
                return FT_CTRL_ERROR_INVALID_PARAMETER;
            }
            break;
        case FT_CTRL_CLOSE_COLD_MACHINE:
            break;
        case FT_CTRL_MANUAL_DEFROST: 
            break;
        case FT_CTRL_TEMPERATURE_SET:
            if (new_cmd->ctrl_parameter.holdparid06 != 0x06)
            {
                return FT_CTRL_ERROR_INVALID_PARAMETER;
            }
            break;
            
        default:
            log_e( LOG_FOTON , " invalid command 0x%x",new_cmd->ctrl_cmd);
            return FT_CTRL_ERROR_INVALID_COMMAND;//command unknown
    }

    if( (tm_get_time() - ft_newctrl[CTRL_CLEAN_DEFROST].timestamp) > FT_CTRL_CMD_TTMEOUT_MAX )
    {
        log_e( LOG_FOTON , " clean command cold table ");
        memset( &ft_newctrl[CTRL_CLEAN_DEFROST] , 0 , sizeof(FT_LCCTRLNEW_ST) );
    }
    
    if ( (tm_get_time() - ft_newctrl[CTRL_COLD_MACHINE].timestamp) <= FT_CTRL_CMD_ISSUE_TIMEOUT ) 
    {
        log_e( LOG_FOTON , "Same command requset time interval less than 10s [2]" );
        return FT_CTRL_ERROR_COMMAND_TOO_FAST;
    }
    else if ( (tm_get_time() - ft_newctrl[CTRL_CLEAN_DEFROST].timestamp) <= FT_CTRL_CMD_ISSUE_TIMEOUT ) 
    {
        log_e( LOG_FOTON , "Same command requset time interval less than 10s [3]" );
        return FT_CTRL_ERROR_COMMAND_TOO_FAST;
    }
    else
    {
        if ((new_cmd->ctrl_cmd == FT_CTRL_OPEN_COLD_MACHINE) || (new_cmd->ctrl_cmd == FT_CTRL_TEMPERATURE_SET))
        {
            ft_newctrl[CTRL_COLD_MACHINE].ctrl_cmd = new_cmd->ctrl_cmd;
            ft_newctrl[CTRL_COLD_MACHINE].timestamp = tm_get_time();
            memcpy(ft_newctrl[CTRL_COLD_MACHINE].flowid , new_cmd->flowid , 6);
            ft_newctrl[CTRL_COLD_MACHINE].ctrl_parameter.holdtime = new_cmd->ctrl_parameter.holdtime; 
            ft_newctrl[CTRL_COLD_MACHINE].ctrl_parameter.temp = new_cmd->ctrl_parameter.temp; 
            ft_newctrl[CTRL_COLD_MACHINE].tasknolen = new_cmd->tasknolen;
            memcpy(ft_newctrl[CTRL_COLD_MACHINE].taskno , new_cmd->taskno , new_cmd->tasknolen);
            log_o( LOG_FOTON , "Cmd 0x%x  Timestamp %ld ", ft_newctrl[CTRL_COLD_MACHINE].ctrl_cmd,ft_newctrl[CTRL_COLD_MACHINE].timestamp);
            unsigned char cold_buf[FT_CFG_ITEM_BATTERY_LEN] = {0};
            cold_buf[0] = new_cmd->ctrl_cmd ;
            cold_buf[1] = new_cmd->tasknolen; 
            memcpy(cold_buf+2, new_cmd->taskno, new_cmd->tasknolen);
            memcpy(cold_buf+2+new_cmd->tasknolen, new_cmd->flowid, 6);
        //    cfg_set_para(CFG_ITEM_REMOTE_OPENCOLD, cold_buf, FT_CFG_ITEM_BATTERY_LEN);
        }
        else if (new_cmd->ctrl_cmd == FT_CTRL_CLOSE_COLD_MACHINE)
        {
            memset(&ft_newctrl[CTRL_COLD_MACHINE] , 0 , sizeof(FT_LCCTRLNEW_ST) );
            ft_newctrl[CTRL_COLD_MACHINE].ctrl_cmd = new_cmd->ctrl_cmd;
            ft_newctrl[CTRL_COLD_MACHINE].timestamp = tm_get_time();
            memcpy(ft_newctrl[CTRL_COLD_MACHINE].flowid , new_cmd->flowid , 6);
            ft_newctrl[CTRL_COLD_MACHINE].tasknolen = new_cmd->tasknolen;
            memcpy(ft_newctrl[CTRL_COLD_MACHINE].taskno , new_cmd->taskno , new_cmd->tasknolen);
            log_o( LOG_FOTON , "ctrl command 0x%x",new_cmd->ctrl_cmd);
            unsigned char cold_buf[FT_CFG_ITEM_BATTERY_LEN] = {0};
            cold_buf[0] = new_cmd->ctrl_cmd ;
            cold_buf[1] = new_cmd->tasknolen; 
            memcpy(cold_buf+2, new_cmd->taskno, new_cmd->tasknolen);
            memcpy(cold_buf+2+new_cmd->tasknolen, new_cmd->flowid, 6);
         //   cfg_set_para(CFG_ITEM_REMOTE_OPENCOLD, cold_buf, FT_CFG_ITEM_BATTERY_LEN);
        }
        else if (new_cmd->ctrl_cmd == FT_CTRL_MANUAL_DEFROST)
        {
            ft_newctrl[CTRL_CLEAN_DEFROST].ctrl_cmd = new_cmd->ctrl_cmd;
            ft_newctrl[CTRL_CLEAN_DEFROST].timestamp = tm_get_time();
            memcpy(ft_newctrl[CTRL_CLEAN_DEFROST].flowid , new_cmd->flowid , 6);
            ft_newctrl[CTRL_CLEAN_DEFROST].ctrl_parameter.defrost = new_cmd->ctrl_parameter.defrost; 
            ft_newctrl[CTRL_CLEAN_DEFROST].tasknolen = new_cmd->tasknolen;
            memcpy(ft_newctrl[CTRL_CLEAN_DEFROST].taskno , new_cmd->taskno , new_cmd->tasknolen);
            log_o( LOG_FOTON , "Cmd 0x%x  Timestamp %ld ", ft_newctrl[CTRL_CLEAN_DEFROST].ctrl_cmd,ft_newctrl[CTRL_CLEAN_DEFROST].timestamp);
        }
        else{
            log_e( LOG_FOTON , " invalid command 0x%x",new_cmd->ctrl_cmd);
        }
    }
    return FT_CTRL_ERROR_NONE;
}

int Inst_ft_air_cmd_valid_check( FT_LCCTRLNEW_ST* new_cmd )
{

    //车型配置字检查,检查车型是否开启空调功能
    if (ft_platform_get_ac() > 0x03)
    {
        log_e(LOG_FOTON, "get air type %d",ft_platform_get_ac());
        return FT_CTRL_ERROR_INVALID_COMMAND;
    }
    log_o(LOG_FOTON, "check get air type %d",ft_platform_get_ac());
    //控制命令和控制参数检查
    switch( new_cmd->ctrl_cmd )
    {
        case FT_CTRL_OPEN_AIR_CONDITIIONER:
            // if ( (new_cmd->ctrl_parameter.holdparid01 != 0x01) ||
            //      (new_cmd->ctrl_parameter.holdparid02 != 0x02) ||
            //      (new_cmd->ctrl_parameter.holdparid06 != 0x06))
            // {
            //     return FT_CTRL_ERROR_INVALID_PARAMETER;
            // }
        case FT_CTRL_CLOSE_AIR_CONDITIONER:
            break;
            
        default:
            log_e( LOG_FOTON , " invalid command 0x%x",new_cmd->ctrl_cmd);
            return FT_CTRL_ERROR_INVALID_COMMAND;//command unknown
    }
    
    if ( (tm_get_time() - ft_newctrl[CTRL_AIR_CONDITIIONER].timestamp) <= FT_CTRL_CMD_ISSUE_TIMEOUT ) 
    {
        log_e( LOG_FOTON , "Same command requset time interval less than 10s [2]" );
        return FT_CTRL_ERROR_COMMAND_TOO_FAST;
    }
    else
    {
        if (new_cmd->ctrl_cmd == FT_CTRL_OPEN_AIR_CONDITIIONER)
        {
            ft_newctrl[CTRL_AIR_CONDITIIONER].ctrl_cmd = new_cmd->ctrl_cmd;
            ft_newctrl[CTRL_AIR_CONDITIIONER].timestamp = tm_get_time();
            memcpy(ft_newctrl[CTRL_AIR_CONDITIIONER].flowid , new_cmd->flowid , 6);
            ft_newctrl[CTRL_AIR_CONDITIIONER].ctrl_parameter.holdtime = new_cmd->ctrl_parameter.holdtime; 
            ft_newctrl[CTRL_AIR_CONDITIIONER].ctrl_parameter.airmode = new_cmd->ctrl_parameter.airmode; 
            ft_newctrl[CTRL_AIR_CONDITIIONER].ctrl_parameter.temp = new_cmd->ctrl_parameter.temp; 
            ft_newctrl[CTRL_AIR_CONDITIIONER].tasknolen = new_cmd->tasknolen;
            memcpy(ft_newctrl[CTRL_AIR_CONDITIIONER].taskno , new_cmd->taskno , new_cmd->tasknolen);
            log_o( LOG_FOTON , "Cmd 0x%x  Timestamp %ld ", ft_newctrl[CTRL_COLD_MACHINE].ctrl_cmd,ft_newctrl[CTRL_COLD_MACHINE].timestamp);
            log_o( LOG_FOTON , "air param hold(%d) airmode(%d) trmp(%d)", ft_newctrl[CTRL_AIR_CONDITIIONER].ctrl_parameter.holdtime,
                                                                          ft_newctrl[CTRL_AIR_CONDITIIONER].ctrl_parameter.airmode,
                                                                          ft_newctrl[CTRL_AIR_CONDITIIONER].ctrl_parameter.temp);
        }
        else if (new_cmd->ctrl_cmd == FT_CTRL_CLOSE_AIR_CONDITIONER)
        {
            memset(&ft_newctrl[CTRL_AIR_CONDITIIONER] , 0 , sizeof(FT_LCCTRLNEW_ST) );
            ft_newctrl[CTRL_AIR_CONDITIIONER].ctrl_cmd = new_cmd->ctrl_cmd;
            ft_newctrl[CTRL_AIR_CONDITIIONER].timestamp = tm_get_time();
            memcpy(ft_newctrl[CTRL_AIR_CONDITIIONER].flowid , new_cmd->flowid , 6);
            ft_newctrl[CTRL_AIR_CONDITIIONER].tasknolen = new_cmd->tasknolen;
            memcpy(ft_newctrl[CTRL_AIR_CONDITIIONER].taskno , new_cmd->taskno , new_cmd->tasknolen);
            log_o( LOG_FOTON , "ctrl command 0x%x",new_cmd->ctrl_cmd);
        }
        else{
            log_e( LOG_FOTON , " invalid command 0x%x",new_cmd->ctrl_cmd);
        }
    }
    return FT_CTRL_ERROR_NONE;
}



int Inst_ft_charge_keepware_cmd_valid_check( FT_LCCTRLNEW_ST* new_cmd )
{

    if( (tm_get_time() - ft_newctrl[CTRLCHARGE_KEEPWARM].timestamp) > FT_CTRL_CMD_TTMEOUT_MAX )
    {
        log_e( LOG_FOTON , " clean command charge_keepwarm table ");
        memset( &ft_newctrl[CTRLCHARGE_KEEPWARM] , 0 , sizeof(FT_LCCTRLNEW_ST) );
    }
    if ( (tm_get_time() - ft_newctrl[CTRLCHARGE_KEEPWARM].timestamp) <= FT_CTRL_CMD_ISSUE_TIMEOUT ) 
    {
        log_e( LOG_FOTON , "Same command requset time interval less than 10s" );
        return FT_CTRL_ERROR_COMMAND_TOO_FAST;
    }
    else
    {
        ft_newctrl[CTRLCHARGE_KEEPWARM].ctrl_cmd = new_cmd->ctrl_cmd;
        ft_newctrl[CTRLCHARGE_KEEPWARM].timestamp = tm_get_time();
        memcpy(ft_newctrl[CTRLCHARGE_KEEPWARM].flowid , new_cmd->flowid , 6);
        ft_newctrl[CTRLCHARGE_KEEPWARM].tasknolen = new_cmd->tasknolen;
        memcpy(ft_newctrl[CTRLCHARGE_KEEPWARM].taskno , new_cmd->taskno , new_cmd->tasknolen);
        log_o( LOG_FOTON , "Cmd 0x%x  Timestamp %ld ", ft_newctrl[CTRLCHARGE_KEEPWARM].ctrl_cmd,ft_newctrl[CTRLCHARGE_KEEPWARM].timestamp);
    }
    return FT_CTRL_ERROR_NONE;
}

int Inst_ft_V2G_cmd_valid_check( FT_LCCTRLNEW_ST* new_cmd )
{
    if (ft_platform_get_V2G() != 0x1)
    {
        log_e(LOG_FOTON, "get v2g type %d",ft_platform_get_V2G());
        return FT_CTRL_ERROR_INVALID_COMMAND;
    }
    if( (tm_get_time() - ft_newctrl[CTRL_V2G].timestamp) > FT_CTRL_CMD_TTMEOUT_MAX )
    {
        log_e( LOG_FOTON , " clean command CTRL_V2G table ");
        memset( &ft_newctrl[CTRL_V2G] , 0 , sizeof(FT_LCCTRLNEW_ST) );
    }
    if ( (tm_get_time() - ft_newctrl[CTRL_V2G].timestamp) <= FT_CTRL_CMD_ISSUE_TIMEOUT ) 
    {
        log_e( LOG_FOTON , "Same command requset time interval less than 10s" );
        return FT_CTRL_ERROR_COMMAND_TOO_FAST;
    }
    else
    {
        ft_newctrl[CTRL_V2G].ctrl_cmd = new_cmd->ctrl_cmd;
        ft_newctrl[CTRL_V2G].timestamp = tm_get_time();
        memcpy(ft_newctrl[CTRL_V2G].flowid , new_cmd->flowid , 6);
        ft_newctrl[CTRL_V2G].tasknolen = new_cmd->tasknolen;
        memcpy(ft_newctrl[CTRL_V2G].taskno , new_cmd->taskno , new_cmd->tasknolen);
        memcpy(ft_newctrl[CTRL_V2G].ctrl_parameter.ordertime , new_cmd->ctrl_parameter.ordertime , 2);
        ft_newctrl[CTRL_V2G].ctrl_parameter.v2g_soc = new_cmd->ctrl_parameter.v2g_soc; 
        log_o( LOG_FOTON , "Cmd 0x%x  Timestamp %ld ", ft_newctrl[CTRL_V2G].ctrl_cmd,ft_newctrl[CTRL_V2G].timestamp);
    }
    return FT_CTRL_ERROR_NONE;
}

void ft_lcctrl_set_id_key_resp(unsigned char num ) //收到平台应答后，设置�?1
{
    unsigned int length = 1;
    cfg_set_para(CFG_ITEM_ID_KEY_PLATFROM_RESPONSE, &num, length);
}
int temp_value_conversion(int temp)
{
    int can_value = 0xFF;
    switch (temp)
    {
    case 17:
        can_value = 0x01;
        break;
    case 18:
        can_value = 0x03;
        break;
    case 19:
        can_value = 0x05;
        break;
    case 20:
        can_value = 0x07;
        break;
    case 21:
        can_value = 0x09;
        break;
    case 22:
        can_value = 0x0B;
        break;
    case 23:
        can_value = 0x0D;
        break;
    case 24:
        can_value = 0x0F;
        break;
    case 25:
        can_value = 0x11;
        break;
    case 26:
        can_value = 0x13;
        break;
    case 27:
        can_value = 0x15;
        break;
    case 28:
        can_value = 0x17;
        break;
    case 29:
        can_value = 0x19;
        break;
    case 30:
        can_value = 0x1B;
        break;
    case 31:
        can_value = 0x1D;
        break;
    case 32:
        can_value = 0x1F;
        break;
    default:
        log_o( LOG_FOTON , "error param temp %d ", temp);
        break;
    }
    return can_value;
}

void ft_lcctrl_check_enrcy_resp(  ft_stat_t *state )//上报平台后是否应答，未应答重新上�?
{
    unsigned int length = 1;
    unsigned char st = 0;
    static unsigned int  igon_send_flag = 1;
    static unsigned char last_ig_stat   = 0;

    if(dev_get_KL15_signal())
    {
        if( last_ig_stat == 0 )
		{
			igon_send_flag = 1;
		}       
    }
    else
    {
        igon_send_flag = 0;
    }
    last_ig_stat = dev_get_KL15_signal();

//    log_i(LOG_FOTON ,"online:%d  send:%d kill:%d",state->online,igon_send_flag,dev_get_KL15_signal());
    if( (!state->online) || (0 == igon_send_flag) )
    {
        return;
    }

    cfg_get_para(CFG_ITEM_ID_KEY_PLATFROM_RESPONSE , &st , &length);
    //log_i(LOG_FOTON ,"st:%d",st);
    if( !st )
    {
        igon_send_flag = 0;
        log_i(LOG_FOTON ,"send secret key to tsp %d",st);
    //    ft_lcctrl_send_calc_enrcy_create( state );          //放到extand里面上报
    }
}
// 函数用于将 char* 数据复制到 FT_LCCTRLNEW_ST 结构体
static void copy_data_to_struct(const char* data, FT_LCCTRLNEW_ST* st) {
    uint8_t parameter_id, i=0;
    // 使用 memcpy 逐字节复制数据
    memcpy(st->flowid, data, sizeof(st->flowid));
    data += sizeof(st->flowid) + 9; //报文头[6+9(3+1+1+2+2)]+消息体
    log_o( LOG_FOTON ,"st->flowid(%d-%d-%d-%d-%d-%d)",st->flowid[0],st->flowid[1],st->flowid[2],st->flowid[3],st->flowid[4],st->flowid[5] );
    memcpy(&(st->tasknolen), data, sizeof(st->tasknolen));
    data += sizeof(st->tasknolen);
	
    memcpy(st->taskno, data, st->tasknolen);
    data += st->tasknolen;
    
    data += 1;
    memcpy(&(st->ctrl_cmd), data, 1);
    data += 1;
 
    memcpy(&(st->ctrl_cmd_ex), data, sizeof(st->ctrl_cmd_ex));
    data += sizeof(st->ctrl_cmd_ex);
 
    memcpy(&(st->ctrl_parno), data, sizeof(st->ctrl_parno));
    data += sizeof(st->ctrl_parno);
    log_o( LOG_FOTON ," Recv control command : Cmd 0x%x Cmd_ex %d, ctrl_parno %d" , st->ctrl_cmd , st->ctrl_cmd_ex,st->ctrl_parno );

    switch( st->ctrl_cmd )
    {
        case FT_CTRL_UNLOCK_DOOR:
        case FT_CTRL_LOCK_DOOR:
        case FT_CTRL_SEEK_VEHI_HORN:
        case FT_CTRL_SEEK_VEHI_LIGHT:
        case FT_CTRL_SEEK_VEHI_LIGHTCHK:
        case FT_CTRL_WINDOWN:
        case FT_CTRL_WINDOWN_10:
        case FT_CTRL_WINDOWN_50:
        case FT_CTRL_WINDOWN_100:
            break;
        case FT_CTRL_OPEN_AIR_CONDITIIONER:
        {
            for(i=0; i < st->ctrl_parno; i++)
            {
                parameter_id = 0;
                memcpy(&(parameter_id), data, sizeof(parameter_id));
                data += sizeof(parameter_id);
                if (parameter_id == 0x01) //持续时间
                {
                    st->ctrl_parameter.holdparid01 = parameter_id;
                    memcpy(&(st->ctrl_parameter.holdparid01len), data, sizeof(st->ctrl_parameter.holdparid01len));
                    data += sizeof(st->ctrl_parameter.holdparid01len);
                    memcpy(&(st->ctrl_parameter.holdtime), data, sizeof(st->ctrl_parameter.holdtime));
                    st->ctrl_parameter.holdtime = Reverse16(st->ctrl_parameter.holdtime); 
                    data += sizeof(st->ctrl_parameter.holdtime);
                    log_o( LOG_FOTON ,"parameter_id[%x] holdtime[%d] holdparid01len[%d]" , parameter_id, st->ctrl_parameter.holdtime,st->ctrl_parameter.holdparid01len );
                }
                else if(parameter_id == 0x02) //空调模式
                {
                    st->ctrl_parameter.holdparid02 = parameter_id;
                    memcpy(&(st->ctrl_parameter.holdparid02len), data, sizeof(st->ctrl_parameter.holdparid02len));
                    data += sizeof(st->ctrl_parameter.holdparid02len);
                    memcpy(&(st->ctrl_parameter.airmode), data, sizeof(st->ctrl_parameter.airmode));
                    //st->ctrl_parameter.airmode ; //偏移量
                    data += sizeof(st->ctrl_parameter.airmode);
                    log_o( LOG_FOTON ," Recv control command : parameter_id[%x] airmode[%d]" , parameter_id, st->ctrl_parameter.airmode );
                }                
                else if(parameter_id == 0x06) //温度
                {
                    st->ctrl_parameter.holdparid06 = parameter_id;
                    memcpy(&(st->ctrl_parameter.holdparid06len), data, sizeof(st->ctrl_parameter.holdparid06len));
                    data += sizeof(st->ctrl_parameter.holdparid06len);
                    memcpy(&(st->ctrl_parameter.temp), data, sizeof(st->ctrl_parameter.temp));
                    if(get_air_type() == AUTO_AIR)
                    {
                        st->ctrl_parameter.temp = temp_value_conversion(st->ctrl_parameter.temp);
                    }
                    data += sizeof(st->ctrl_parameter.temp);
                    log_o( LOG_FOTON ," Recv control command : parameter_id[%x] temp[%d]" , parameter_id, st->ctrl_parameter.temp );
                }
                else
                {
                    log_e( LOG_FOTON , "open air ctrl parameter error");
                }
                
            }            
        }
            break;
        
        case FT_CTRL_OPEN_STEERING_WHEEL_HEATING:
        case FT_CTRL_OPEN_SEAT_HEATING:
        {
            for(i=0; i < st->ctrl_parno; i++)
            {
                parameter_id = 0;
                memcpy(&(parameter_id), data, sizeof(parameter_id));
                data += sizeof(parameter_id);
                if (parameter_id == 0x01) //持续时间
                {
                    st->ctrl_parameter.holdparid01 = parameter_id;
                    memcpy(&(st->ctrl_parameter.holdparid01len), data, sizeof(st->ctrl_parameter.holdparid01len));
                    data += sizeof(st->ctrl_parameter.holdparid01len);
                    memcpy(&(st->ctrl_parameter.holdtime), data, sizeof(st->ctrl_parameter.holdtime));
                    st->ctrl_parameter.holdtime = Reverse16(st->ctrl_parameter.holdtime); 
                    data += sizeof(st->ctrl_parameter.holdtime);
                    log_o( LOG_FOTON ,"parameter_id[%x] holdtime[%d] holdparid01len[%d]" , parameter_id, st->ctrl_parameter.holdtime,st->ctrl_parameter.holdparid01len );
                }
                else if(parameter_id == 0x09) //档位
                {
                    st->ctrl_parameter.holdparid09 = parameter_id;
                    memcpy(&(st->ctrl_parameter.holdparid09len), data, sizeof(st->ctrl_parameter.holdparid09len));
                    data += sizeof(st->ctrl_parameter.holdparid09len);
                    memcpy(&(st->ctrl_parameter.gear), data, sizeof(st->ctrl_parameter.gear));
                    data += sizeof(st->ctrl_parameter.gear);
                    log_o( LOG_FOTON ," Recv control command : parameter_id[%x] gear[%d]" , parameter_id, st->ctrl_parameter.gear );
                }
                else
                {
                    log_e( LOG_FOTON , "open seat/steeging ctrl parameter error %d",parameter_id);
                }
                
            }            
        }
            break;
        case FT_CTRL_OPEN_MIRROR_HEATING:
        {
            for(i=0; i < st->ctrl_parno; i++)
            {
                parameter_id = 0;
                memcpy(&(parameter_id), data, sizeof(parameter_id));
                data += sizeof(parameter_id);
                if (parameter_id == 0x01) //持续时间
                {
                    st->ctrl_parameter.holdparid01 = parameter_id;
                    memcpy(&(st->ctrl_parameter.holdparid01len), data, sizeof(st->ctrl_parameter.holdparid01len));
                    data += sizeof(st->ctrl_parameter.holdparid01len);
                    memcpy(&(st->ctrl_parameter.holdtime), data, sizeof(st->ctrl_parameter.holdtime));
                    st->ctrl_parameter.holdtime = Reverse16(st->ctrl_parameter.holdtime); 
                    data += sizeof(st->ctrl_parameter.holdtime);
                    log_o( LOG_FOTON ,"parameter_id[%x] holdtime[%d] holdparid01len[%d]" , parameter_id, st->ctrl_parameter.holdtime,st->ctrl_parameter.holdparid01len );
                }
                else
                {
                    log_e( LOG_FOTON , "open seat/steeging ctrl parameter error %d",parameter_id);
                }
            }            
        }
            break;
        case FT_CTRL_CLOSE_AIR_CONDITIONER:
        case FT_CTRL_CLOSE_SEAT_HEATING:
        case FT_CTRL_CLOSE_STEERING_WHEEL_HEATING:
        case FT_CTRL_CLOSE_SCHEDULED_CHARGING:
            break;
        case FT_CTRL_OPEN_SCHEDULED_CHARGING:
            for(i=0; i < st->ctrl_parno; i++)
            {
                parameter_id = 0;
                memcpy(&(parameter_id), data, sizeof(parameter_id));
                data += sizeof(parameter_id);
                if (parameter_id == 0x0A)
                {
                    st->ctrl_parameter.parid03 = parameter_id;
                    memcpy(&(st->ctrl_parameter.parid03len), data, sizeof(st->ctrl_parameter.parid03len));
                    data += sizeof(st->ctrl_parameter.parid03len);
                    memcpy(st->ctrl_parameter.ordertime, data, sizeof(st->ctrl_parameter.ordertime));
                    data += sizeof(st->ctrl_parameter.ordertime);

                }
                else if (parameter_id == 0x0B)
                {
                    st->ctrl_parameter.parid0B = parameter_id;
                    memcpy(&(st->ctrl_parameter.parid0Blen), data, sizeof(st->ctrl_parameter.parid0Blen));
                    data += sizeof(st->ctrl_parameter.parid0Blen);
                    memcpy(st->ctrl_parameter.endtime, data, sizeof(st->ctrl_parameter.endtime));
                    data += sizeof(st->ctrl_parameter.endtime);
                }
                else if(parameter_id == 0x04)
                {
                    st->ctrl_parameter.parid04 = parameter_id;
                    memcpy(&(st->ctrl_parameter.parid04len), data, sizeof(st->ctrl_parameter.parid04len));
                    data += sizeof(st->ctrl_parameter.parid04len);
                    memcpy(&(st->ctrl_parameter.orderheat_reset), data, sizeof(st->ctrl_parameter.orderheat_reset));
                    data += sizeof(st->ctrl_parameter.orderheat_reset);
                }
                else if(parameter_id == 0x0C) //0x0C	BYTE 直至充满
                {
                    st->ctrl_parameter.parid0C = parameter_id;
                    memcpy(&(st->ctrl_parameter.parid0Clen), data, sizeof(st->ctrl_parameter.parid0Clen));
                    data += sizeof(st->ctrl_parameter.parid0Clen);
                    memcpy(&(st->ctrl_parameter.FullCharge_Flag), data, sizeof(st->ctrl_parameter.FullCharge_Flag));
                    data += sizeof(st->ctrl_parameter.FullCharge_Flag);
                }
                else
                {
                    log_e( LOG_FOTON , "SCHEDULED_CHARGING ctrl parameter error");
                }
            }
            break;
        case FT_CTRL_OPEN_INSTANT_CHARGING:
        case FT_CTRL_CLOSE_INSTANT_CHARGING:
        case FT_CTRL_CLOSE_MIRROR_HEATING:
            break;
        case FT_CTRL_OPEN_V2G:
            for(i=0; i < st->ctrl_parno; i++)
            {
                parameter_id = 0;
                memcpy(&(parameter_id), data, sizeof(parameter_id));
                data += sizeof(parameter_id);
                if (parameter_id == 0x07)
                {
                    st->ctrl_parameter.parid07 = parameter_id;
                    memcpy(&(st->ctrl_parameter.parid07len), data, sizeof(st->ctrl_parameter.parid07len));
                    data += sizeof(st->ctrl_parameter.parid07len);
                    memcpy(&(st->ctrl_parameter.v2g_soc), data, sizeof(st->ctrl_parameter.v2g_soc));
                    data += sizeof(st->ctrl_parameter.v2g_soc);
                }
                else
                {
                    log_e( LOG_FOTON , "OPEN_V2G ctrl parameter error");
                }
            }
            break;
        case FT_CTRL_OPEN_SCHEDULED_V2G:
            for(i=0; i < st->ctrl_parno; i++)
            {
                parameter_id = 0;
                memcpy(&(parameter_id), data, sizeof(parameter_id));
                data += sizeof(parameter_id);
                if (parameter_id == 0x08)
                {
                    st->ctrl_parameter.parid07 = parameter_id;
                    memcpy(&(st->ctrl_parameter.parid07len), data, sizeof(st->ctrl_parameter.parid07len));
                    data += sizeof(st->ctrl_parameter.parid07len);
                    memcpy(&(st->ctrl_parameter.v2g_soc), data, sizeof(st->ctrl_parameter.v2g_soc));
                    data += sizeof(st->ctrl_parameter.v2g_soc);
                }
                else if(parameter_id == 0x03)
                {
                    st->ctrl_parameter.parid03 = parameter_id;
                    memcpy(&(st->ctrl_parameter.parid03len), data, sizeof(st->ctrl_parameter.parid03len));
                    data += sizeof(st->ctrl_parameter.parid03len);
                    memcpy(st->ctrl_parameter.ordertime, data, sizeof(st->ctrl_parameter.ordertime));
                    data += sizeof(st->ctrl_parameter.ordertime);
                }
                else
                {
                    log_e( LOG_FOTON , "SCHEDULED_V2G ctrl parameter error");
                }
            }
            break;
        case FT_CTRL_CLOSE_V2G:
        case FT_CTRL_CLOSE_SCHEDULEDE_V2G:
        case FT_CTRL_CLOSE_DISCHARGE:
            break;
        case FT_CTRL_OPEN_BATTERY_HEAT:
            for(i=0; i < st->ctrl_parno; i++)
            {
                parameter_id = 0;
                memcpy(&(parameter_id), data, sizeof(parameter_id));
                data += sizeof(parameter_id);
                if (parameter_id == 0x03)
                {
                    st->ctrl_parameter.parid03 = parameter_id;
                    memcpy(&(st->ctrl_parameter.parid03len), data, sizeof(st->ctrl_parameter.parid03len));
                    data += sizeof(st->ctrl_parameter.parid03len);
                    memcpy(st->ctrl_parameter.ordertime, data, sizeof(st->ctrl_parameter.ordertime));
                    data += sizeof(st->ctrl_parameter.ordertime);

                }
                else if(parameter_id == 0x04)
                {
                    st->ctrl_parameter.parid04 = parameter_id;
                    memcpy(&(st->ctrl_parameter.parid04len), data, sizeof(st->ctrl_parameter.parid04len));
                    data += sizeof(st->ctrl_parameter.parid04len);
                    memcpy(&(st->ctrl_parameter.orderheat_reset), data, sizeof(st->ctrl_parameter.orderheat_reset));
                    data += sizeof(st->ctrl_parameter.orderheat_reset);
                }
                else
                {
                    log_e( LOG_FOTON , "open battery heart ctrl parameter error");
                }
            }
            break;
        case FT_CTRL_CLOSE_BATTERY_HEAT:
            break;
        case FT_CTRL_OPEN_COLD_MACHINE:
            st->ctrl_parameter.holdtime = 20 * 60; //默认20min
            for(i=0; i < st->ctrl_parno; i++)
            {
                parameter_id = 0;
                memcpy(&(parameter_id), data, sizeof(parameter_id));
                data += sizeof(parameter_id);
                if (parameter_id == 0x01)
                {
                    st->ctrl_parameter.holdparid01 = parameter_id;
                    memcpy(&(st->ctrl_parameter.holdparid01len), data, sizeof(st->ctrl_parameter.holdparid01len));
                    data += sizeof(st->ctrl_parameter.holdparid01len);
                    memcpy(&(st->ctrl_parameter.holdtime), data, sizeof(st->ctrl_parameter.holdtime));
                    st->ctrl_parameter.holdtime = Reverse16(st->ctrl_parameter.holdtime); 
                    data += sizeof(st->ctrl_parameter.holdtime);
                    log_o( LOG_FOTON ,"parameter_id[%x] holdtime[%d] holdparid01len[%d]" , parameter_id, st->ctrl_parameter.holdtime,st->ctrl_parameter.holdparid01len );
                }
                else if(parameter_id == 0x06)
                {
                    st->ctrl_parameter.holdparid06 = parameter_id;
                    memcpy(&(st->ctrl_parameter.holdparid06len), data, sizeof(st->ctrl_parameter.holdparid06len));
                    data += sizeof(st->ctrl_parameter.holdparid06len);
                    memcpy(&(st->ctrl_parameter.temp), data, sizeof(st->ctrl_parameter.temp));
                    data += sizeof(st->ctrl_parameter.temp);
                    log_o( LOG_FOTON ," Recv control command : parameter_id[%x] temp[%d]" , parameter_id, st->ctrl_parameter.temp );
                }
                else
                {
                    log_e( LOG_FOTON , "open cold ctrl parameter error");
                }
                
            }
            break;
        case FT_CTRL_CLOSE_COLD_MACHINE:

            break;
        case FT_CTRL_MANUAL_DEFROST:
            st->ctrl_parameter.holdtime = 20 * 60; //默认20min
            for(i=0; i < st->ctrl_parno; i++)
            {
                parameter_id = 0;
                memcpy(&(parameter_id), data, sizeof(parameter_id));
                data += sizeof(parameter_id);
                if (parameter_id == 0x05)
                {
                    st->ctrl_parameter.defrostparid05 = parameter_id;
                    memcpy(&(st->ctrl_parameter.defrostparid05len), data, sizeof(st->ctrl_parameter.defrostparid05len));
                    data += sizeof(st->ctrl_parameter.defrostparid05len);
                    memcpy(&(st->ctrl_parameter.defrost), data, sizeof(st->ctrl_parameter.defrost));
                    //data += sizeof(st->ctrl_parameter.defrost);

                }
                else
                {
                    log_e( LOG_FOTON , "defrost ctrl parameter error");
                }
            }
            break;
        case FT_CTRL_TEMPERATURE_SET:
            st->ctrl_parameter.holdtime = 20 * 60; //默认20min
            for(i=0; i < st->ctrl_parno; i++)
            {
                parameter_id = 0;
                memcpy(&(parameter_id), data, sizeof(parameter_id));
                data += sizeof(parameter_id);
                if(parameter_id == 0x06)
                {
                    st->ctrl_parameter.holdparid06 = parameter_id;
                    memcpy(&(st->ctrl_parameter.holdparid06len), data, sizeof(st->ctrl_parameter.holdparid06len));
                    data += sizeof(st->ctrl_parameter.holdparid06len);
                    memcpy(&(st->ctrl_parameter.temp), data, sizeof(st->ctrl_parameter.temp));
                }
                else
                {
                    log_e( LOG_FOTON , "temp ctrl parameter error");
                }
            }
            break;
        case FT_CTRL_OPEN_CHARGE_KEEPWARM:
        case FT_CTRL_CLOSE_CHARGE_KEEPWARM:

            break;
        default:
            log_e( LOG_FOTON , " invalid command 0x%x",st->ctrl_cmd);
            break;
    }
    return;
}
static  uint16_t ft_handle_ctrl_cmd(FT_LCCTRLNEW_ST *new_cmd)
{
    uint16_t ident_st = 0;
    switch (new_cmd->ctrl_cmd)
    {
        case FT_CTRL_UNLOCK_DOOR:
        case FT_CTRL_LOCK_DOOR:
            ident_st = Inst_ft_lockvehi_cmd_valid_check(new_cmd);
            break;
        case FT_CTRL_SEEK_VEHI_HORN:
        case FT_CTRL_SEEK_VEHI_LIGHT:
        case FT_CTRL_SEEK_VEHI_LIGHTCHK:
            ident_st = Inst_ft_seekvehi_cmd_valid_check(new_cmd);
            break;
        case FT_CTRL_WINDOWN:
        case FT_CTRL_WINDOWN_10:
        case FT_CTRL_WINDOWN_50:
        case FT_CTRL_WINDOWN_100:
            ident_st = Inst_ft_window_cmd_valid_check(new_cmd);
            break;
        case FT_CTRL_OPEN_AIR_CONDITIIONER:
        case FT_CTRL_CLOSE_AIR_CONDITIONER:
            ident_st = Inst_ft_air_cmd_valid_check(new_cmd); //第一步
            break;
        case FT_CTRL_OPEN_SEAT_HEATING:
        case FT_CTRL_CLOSE_SEAT_HEATING:
            ident_st = Inst_ft_seatheating_cmd_valid_check(new_cmd);
            break;
        case FT_CTRL_OPEN_STEERING_WHEEL_HEATING:
        case FT_CTRL_CLOSE_STEERING_WHEEL_HEATING:
            ident_st = Inst_ft_steering_cmd_valid_check(new_cmd);
            break;
        case FT_CTRL_OPEN_SCHEDULED_CHARGING:
        case FT_CTRL_CLOSE_SCHEDULED_CHARGING:
            ident_st = Inst_ft_scheduled_charging_cmd_valid_check(new_cmd);
            break;
        case FT_CTRL_OPEN_INSTANT_CHARGING:
        case FT_CTRL_CLOSE_INSTANT_CHARGING:
            ident_st = Inst_ft_instant_charging_cmd_valid_check(new_cmd);
            break;
        case FT_CTRL_OPEN_MIRROR_HEATING:
        case FT_CTRL_CLOSE_MIRROR_HEATING:
            ident_st = Inst_ft_mirrorheating_cmd_valid_check(new_cmd);
            break;

        case FT_CTRL_OPEN_BATTERY_HEAT:
        case FT_CTRL_CLOSE_BATTERY_HEAT:
            ident_st = Inst_ft_battheart_cmd_valid_check(new_cmd);
            break;
        case FT_CTRL_OPEN_COLD_MACHINE:
        case FT_CTRL_CLOSE_COLD_MACHINE:
        case FT_CTRL_MANUAL_DEFROST:
        case FT_CTRL_TEMPERATURE_SET:
            ident_st = Inst_ft_cold_cmd_valid_check(new_cmd);
            break;
        case FT_CTRL_OPEN_CHARGE_KEEPWARM:
        case FT_CTRL_CLOSE_CHARGE_KEEPWARM:
            ident_st = Inst_ft_charge_keepware_cmd_valid_check(new_cmd);
            break;
        case FT_CTRL_OPEN_V2G:
        case FT_CTRL_CLOSE_V2G:
        case FT_CTRL_OPEN_SCHEDULED_V2G:
        case FT_CTRL_CLOSE_SCHEDULEDE_V2G:
        case FT_CTRL_CLOSE_DISCHARGE:
            ident_st = Inst_ft_V2G_cmd_valid_check(new_cmd);
            break;
        default:
            ident_st = FT_CTRL_ERROR_INVALID_COMMAND;
            log_e(LOG_FOTON, "invalid command 0x%02x", new_cmd->ctrl_cmd);
            break;
    }
    return ident_st;
}

static uint16_t ft_ctrl_cmd_st(FT_LCCTRLNEW_ST *new_cmd)
{
    uint16_t cmd_st = 0;
    switch (new_cmd->ctrl_cmd)
    {
        case FT_CTRL_UNLOCK_DOOR:
        case FT_CTRL_LOCK_DOOR:
        case FT_CTRL_SEEK_VEHI_HORN:
        case FT_CTRL_SEEK_VEHI_LIGHT:
        case FT_CTRL_SEEK_VEHI_LIGHTCHK:
        case FT_CTRL_WINDOWN:
        case FT_CTRL_WINDOWN_10:
        case FT_CTRL_WINDOWN_50:
        case FT_CTRL_WINDOWN_100:
            cmd_st = FT_CTRL_EXECUTION_SUCCESS;
            break;
        case FT_CTRL_OPEN_AIR_CONDITIIONER:
        case FT_CTRL_OPEN_SEAT_HEATING:
        case FT_CTRL_OPEN_STEERING_WHEEL_HEATING:
        case FT_CTRL_OPEN_MIRROR_HEATING:
        case FT_CTRL_OPEN_COLD_MACHINE:
        case FT_CTRL_MANUAL_DEFROST:
        case FT_CTRL_TEMPERATURE_SET:
            cmd_st = FT_CTRL_EXECUTION_IN_PROGRESS;
            break;
        case FT_CTRL_CLOSE_AIR_CONDITIONER:
        case FT_CTRL_CLOSE_SEAT_HEATING:
        case FT_CTRL_CLOSE_STEERING_WHEEL_HEATING:
        case FT_CTRL_CLOSE_SCHEDULED_CHARGING:
        case FT_CTRL_CLOSE_INSTANT_CHARGING:
        case FT_CTRL_CLOSE_MIRROR_HEATING:
        case FT_CTRL_OPEN_BATTERY_HEAT:
        case FT_CTRL_CLOSE_BATTERY_HEAT:
        case FT_CTRL_CLOSE_COLD_MACHINE:
        case FT_CTRL_OPEN_SCHEDULED_CHARGING:
        case FT_CTRL_OPEN_INSTANT_CHARGING:
        case FT_CTRL_OPEN_CHARGE_KEEPWARM:
        case FT_CTRL_CLOSE_CHARGE_KEEPWARM:
            cmd_st = FT_CTRL_EXECUTION_SUCCESS;
            break;
        case FT_CTRL_OPEN_V2G:
        case FT_CTRL_CLOSE_V2G:
        case FT_CTRL_OPEN_SCHEDULED_V2G:
        case FT_CTRL_CLOSE_SCHEDULEDE_V2G:
        case FT_CTRL_CLOSE_DISCHARGE:
            cmd_st = FT_CTRL_EXECUTION_SUCCESS;
            break;
        default:
            cmd_st = FT_CTRL_EXECUTION_FAILURE;
            log_e(LOG_FOTON, "invalid command 0x%02x", new_cmd->ctrl_cmd);
            break;
    }
    return cmd_st;
}
//平台请求电池加热06A1 --下行
int Inst_ft_lcctrl_newcontrol_cmd( unsigned char* data , int length )
{
    FT_LCCTRLNEW_ST new_cmd;
    FT_CTRL_MSG_86A1 re_dat;
    
    memset(&new_cmd , 0 , sizeof( FT_LCCTRLNEW_ST ) );
    memset(&re_dat , 0 , sizeof( FT_CTRL_MSG_86A1 ) );
    
    if( data == NULL || length < 0)
    {
        log_e(LOG_FOTON,"input data or length abnormal , length %d",length);
        return -1;
    }

    //cmd指令解析
    copy_data_to_struct((const char*)data, &new_cmd);
    re_dat.tasknolen = new_cmd.tasknolen;
    memcpy(re_dat.taskno, new_cmd.taskno, re_dat.tasknolen);
    memcpy(re_dat.flowid, new_cmd.flowid, FT_CTRL_FLOWID_LENGTH );
    //re_dat.cmd_st = FT_CTRL_EXECUTION_IN_PROGRESS;
    //check if command is valid 命令校验,同时将new_cmd赋值给 ft_ctrl 全局变量

        //case FT_CTRL_TEMPERATURE_SET:
    re_dat.ident_st = ft_handle_ctrl_cmd(&new_cmd);
    re_dat.cmd_st =ft_ctrl_cmd_st(&new_cmd);

    log_i(LOG_FOTON ,"Recv control command 06A1: Cmd:0x%02x, ident_st ctrl_cmd_result:%02x" , new_cmd.ctrl_cmd ,re_dat.ident_st);
    if(re_dat.ident_st == FT_CTRL_ERROR_NONE) //ret cmd有效
    {
        switch (new_cmd.ctrl_cmd)
        {
            case FT_CTRL_UNLOCK_DOOR:
            case FT_CTRL_LOCK_DOOR:
            case FT_CTRL_SEEK_VEHI_HORN:
            case FT_CTRL_SEEK_VEHI_LIGHT:
            case FT_CTRL_SEEK_VEHI_LIGHTCHK:
            case FT_CTRL_WINDOWN:
            case FT_CTRL_WINDOWN_10:
            case FT_CTRL_WINDOWN_50:
            case FT_CTRL_WINDOWN_100:
            case FT_CTRL_CLOSE_AIR_CONDITIONER:
            case FT_CTRL_CLOSE_SEAT_HEATING:
            case FT_CTRL_CLOSE_STEERING_WHEEL_HEATING:
            case FT_CTRL_CLOSE_SCHEDULED_CHARGING:
            case FT_CTRL_CLOSE_INSTANT_CHARGING:
            case FT_CTRL_CLOSE_MIRROR_HEATING:
            case FT_CTRL_CLOSE_COLD_MACHINE:
            case FT_CTRL_OPEN_SCHEDULED_CHARGING:
            case FT_CTRL_OPEN_INSTANT_CHARGING:
            case FT_CTRL_OPEN_CHARGE_KEEPWARM:
            case FT_CTRL_CLOSE_CHARGE_KEEPWARM:
                // 仅返回通用应答

            //计时类开启先返回收到指令0x03
            case FT_CTRL_OPEN_AIR_CONDITIIONER:
            case FT_CTRL_OPEN_SEAT_HEATING:
            case FT_CTRL_OPEN_STEERING_WHEEL_HEATING:
            case FT_CTRL_OPEN_MIRROR_HEATING:
            case FT_CTRL_OPEN_COLD_MACHINE:
            case FT_CTRL_MANUAL_DEFROST:
            case FT_CTRL_TEMPERATURE_SET:
            case FT_CTRL_OPEN_V2G:
            case FT_CTRL_CLOSE_V2G:
            case FT_CTRL_OPEN_SCHEDULED_V2G:
            case FT_CTRL_CLOSE_SCHEDULEDE_V2G:
            case FT_CTRL_CLOSE_DISCHARGE:
                ft_lcctrl_do_send( FT_EXTEND_DOWN_ACK_UP , new_cmd.flowid , 0 , TSPTOTBOX_CONTROL_CMD_NEW , FT_CTRL_UP_ANSWER );
                ft_tcom_send_lcctrl( &new_cmd );//发送到LCCTRL去处理
                return 0;

            case FT_CTRL_OPEN_BATTERY_HEAT:
            case FT_CTRL_CLOSE_BATTERY_HEAT:
                re_dat.cmd_st = FT_CTRL_EXECUTION_IN_PROGRESS;
            if (new_cmd.ctrl_cmd == FT_CTRL_CLOSE_BATTERY_HEAT)
            {
                re_dat.cmd_st = FT_CTRL_EXECUTION_SUCCESS;
            }

                log_e( LOG_FOTON , "command valid cmd_status[%x]", ft_newctrl[CTRL_BATTERY_HEAT1].cmd_status);
            unsigned char battheat_buf[FT_CFG_ITEM_BATTERY_LEN] = {0};
                if (ft_newctrl[CTRL_BATTERY_HEAT1].cmd_status == 1) //执行中
            {
                if (new_cmd.ctrl_cmd == FT_CTRL_OPEN_BATTERY_HEAT)	
                {   
                    //记录到参数表 预约加热格式：1预加热类型 + 1预约重复标识 + 2预约时间 + 6流水号
                    battheat_buf[0] = new_cmd.ctrl_cmd ;
                    battheat_buf[1] = new_cmd.ctrl_parameter.orderheat_reset; 
                    memcpy(battheat_buf+2, new_cmd.ctrl_parameter.ordertime, 2);
                    memcpy(battheat_buf+4, new_cmd.flowid, 6);
                }
                //清除
                else if(new_cmd.ctrl_cmd == FT_CTRL_CLOSE_BATTERY_HEAT)
                {
                    log_i( LOG_FOTON ," Recv control close battery_heart do nothing");
                }
            }
            else
            {
                    ft_tcom_send_lcctrl_new(&new_cmd); //远控消息发送到mcu
                if (new_cmd.ctrl_cmd == FT_CTRL_OPEN_BATTERY_HEAT)	
                {   
                    //记录到参数表 预约加热格式：1预加热类型 + 1预约重复标识 + 2预约时间 + 6流水号
                    battheat_buf[0] = new_cmd.ctrl_cmd ;
                    battheat_buf[1] = new_cmd.ctrl_parameter.orderheat_reset; 
                    memcpy(battheat_buf+2, new_cmd.ctrl_parameter.ordertime, 2);
                    memcpy(battheat_buf+4, new_cmd.flowid, 6);
                }
                //清除
                else if(new_cmd.ctrl_cmd == FT_CTRL_CLOSE_BATTERY_HEAT)
                {
                        memset(&ft_newctrl[CTRL_BATTERY_HEAT1] , 0 , sizeof(FT_LCCTRLNEW_ST) );
                }
            }
            cfg_set_para(CFG_ITEM_BATTERY_HEART, battheat_buf, FT_CFG_ITEM_BATTERY_LEN);
                //ft_tcom_send_lcctrl( &new_cmd );//发送到LCCTRL去处理
                break;
            default:
                log_e(LOG_FOTON, "invalid command 0x%02x", new_cmd.ctrl_cmd);
                break;
        }

    }
    else{
        re_dat.cmd_st = FT_CTRL_EXECUTION_FAILURE;
    }
    //组0x86A1应答数据
    unsigned char re_dat_buf[128] = {0};
    int re_dat_buf_len = 0;
    int taskno_len = new_cmd.tasknolen;
    re_dat_buf[0] = new_cmd.tasknolen;

    memcpy(re_dat_buf+1, new_cmd.taskno, taskno_len);
    memcpy(re_dat_buf+1+taskno_len, new_cmd.flowid, 6);
    re_dat_buf[taskno_len+7] = re_dat.cmd_st;
    re_dat_buf[taskno_len+8] = re_dat.ident_st >>8;
	re_dat_buf[taskno_len+9] = re_dat.ident_st;
    re_dat_buf_len = sizeof(new_cmd.tasknolen) + taskno_len + sizeof(new_cmd.flowid) + sizeof(re_dat.cmd_st) + sizeof(re_dat.ident_st);

    //组0x84响应消息放到ft_ctrl_used 链表中,平台请求远程控制应答
    ft_lcctrl_do_send( FT_EXTEND_DOWN_ACK_UP , new_cmd.flowid , 0 , TSPTOTBOX_CONTROL_CMD_NEW , FT_CTRL_UP_ANSWER );
    //组0x0E数据放到ft_ctrl_used 链表中, 终端应答远程控制 0x86A1
    ft_lcctrl_do_send( FT_EXTEND_UP , re_dat_buf ,re_dat_buf_len , TBOXTOTSP_CONTROL_RESULT_NEW , FT_CTRL_UP_COMMAND );

    return 0;
}


//电池加热结果上报，终端组数据上报至平台，终端反馈控制状态(0x86A1)  --上行
int ft_lcctrl_battheat_result_send( ft_stat_t *state, tsp_ctrl_msg* cmd)
{
    if ( cmd->result.ctrl_cmd_result == FT_CTRL_EXECUTION_SUCCESS_TIMING)
    {
        ft_newctrl[CTRL_BATTERY_HEAT1].cmd_status = 1;
    }
    //前提条件单次预约情况，命令id=0xF0，收到mcu端返回异常和正常结束时清理数据[包含单次和30天周期结束]
    else if ( cmd->result.ctrl_cmd_result == FT_CTRL_EXECUTION_INTERRUPTED_LCTASK || cmd->result.ctrl_cmd_result == FT_CTRL_EXECUTION_TIMED_OUT_LCTASK || \
        (cmd->result.ctrl_cmd_result == FT_CTRL_EXECUTION_FAILURE) || (cmd->result.ctrl_cmd_result == FT_CTRL_EXECUTION_SUCCESS) || \
        (cmd->result.ctrl_cmd_result == FT_CTRL_EXECUTION_FAILURE_TIMING_PHASE))
    {
        if ((cmd->result.ctrl_clcye) && (cmd->result.ctrl_wakedays == 0))//周期
        {

            cmd->result.ctrl_cmd_result = FT_CTRL_EXECUTION_REPEAT_LCTASK;
        }
    }
    else if ( cmd->result.ctrl_cmd_result == FT_CTRL_EXECUTION_TERM_LOGIN)
    {
        log_i(LOG_FOTON,"ctrl_cmd_result is 0xFF bgein term login ");
        return 0;
    }
    else
    {
        log_e(LOG_FOTON,"ctrl_cmd_result is err:%2x",cmd->result.ctrl_cmd_result);
        return -1;
    }
    
    unsigned char re_dat_buf[128] = {0};
    int re_dat_buf_len = 0;
    int taskno_len = ft_newctrl[CTRL_BATTERY_HEAT1].tasknolen;
    re_dat_buf[0] = taskno_len;
    memcpy(re_dat_buf+1, ft_newctrl[CTRL_BATTERY_HEAT1].taskno, taskno_len);
    memcpy(re_dat_buf+1+taskno_len, cmd->flowid, 6);
    re_dat_buf[taskno_len+7] = cmd->result.ctrl_cmd_result;

	re_dat_buf[taskno_len+9] = cmd->result.errorcode_st;

    re_dat_buf_len = 1 + taskno_len + 6 + 1 + 2;

    //终端组数据上报至平台，终端反馈控制状态(0x86A1)  --上行
    ft_lcctrl_do_send( FT_EXTEND_UP ,  re_dat_buf, re_dat_buf_len , TBOXTOTSP_CONTROL_RESULT_NEW , FT_CTRL_UP_COMMAND );

    if ( cmd->result.ctrl_cmd_result == FT_CTRL_EXECUTION_INTERRUPTED_LCTASK || cmd->result.ctrl_cmd_result == FT_CTRL_EXECUTION_TIMED_OUT_LCTASK || \
        (cmd->result.ctrl_cmd_result == FT_CTRL_EXECUTION_FAILURE)  || (cmd->result.ctrl_cmd_result == FT_CTRL_EXECUTION_SUCCESS) || \
        (cmd->result.ctrl_cmd_result == FT_CTRL_EXECUTION_FAILURE_TIMING_PHASE))
    {
        if (cmd->result.ctrl_clcye)//周期
        {
            ft_newctrl[CTRL_BATTERY_HEAT1].cmd_status = 0;
            if(cmd->result.ctrl_wakedays == 0)
            {
                log_i(LOG_FOTON,"End of cycle, clean ft_newctrl");
                memset(&ft_newctrl[CTRL_BATTERY_HEAT1] , 0 , sizeof(FT_LCCTRLNEW_ST) );
            }
            //同时把指令2(指令2存在)同步到指令1，指令2清空，保持指令1是执行指令，指令待2待更新指令
            if (ft_newctrl[CTRL_BATTERY_HEAT2].ctrl_cmd)
            {
                memset(&ft_newctrl[CTRL_BATTERY_HEAT1] , 0 , sizeof(FT_LCCTRLNEW_ST) );
                ft_newctrl[CTRL_BATTERY_HEAT1] = ft_newctrl[CTRL_BATTERY_HEAT2];
                memset(&ft_newctrl[CTRL_BATTERY_HEAT2] , 0 , sizeof(FT_LCCTRLNEW_ST) );
                ft_tcom_send_lcctrl_new(&ft_newctrl[CTRL_BATTERY_HEAT1]);  //下发新的指令到mcu

            }

        }
        else//单次
        {   
            log_i(LOG_FOTON,"End of once, clean ft_newctrl");           
            memset(&ft_newctrl[CTRL_BATTERY_HEAT1] , 0 , sizeof(FT_LCCTRLNEW_ST) );
            //同时把指令2(指令2存在)同步到指令1，指令2清空，保持指令1是执行指令，指令待2待更新指令
            if (ft_newctrl[CTRL_BATTERY_HEAT2].ctrl_cmd)
            {
                ft_newctrl[CTRL_BATTERY_HEAT1] = ft_newctrl[CTRL_BATTERY_HEAT2];
                memset(&ft_newctrl[CTRL_BATTERY_HEAT2] , 0 , sizeof(FT_LCCTRLNEW_ST) );
                ft_tcom_send_lcctrl_new(&ft_newctrl[CTRL_BATTERY_HEAT1]); //下发新的指令到mcu
            }
        }
        ft_data_ctrl_onecycle_report(); //预加热结束后上报一次周期结果
    }    

    return 0;
}

//远控打冷结果上报，终端组数据上报至平台，终端反馈控制状态(0x86A1)  --上行
int ft_lcctrl_new_result_send( ft_stat_t *state, tsp_ctrl_msg* cmd)
{
    unsigned char re_dat_buf[128] = {0};
    int re_dat_buf_len = 0;
    int taskno_len = 0;
        
    switch (cmd->ctrlid)
    {
        case FT_CTRL_UNLOCK_DOOR:
        case FT_CTRL_LOCK_DOOR:
            //ft_newctrl[CTRL_LOCK_UNLOCK_VEHI].tasknolen;
            taskno_len = re_dat_buf[0] = ft_newctrl[CTRL_LOCK_UNLOCK_VEHI].tasknolen;
            memcpy(re_dat_buf+1, ft_newctrl[CTRL_LOCK_UNLOCK_VEHI].taskno, ft_newctrl[CTRL_LOCK_UNLOCK_VEHI].tasknolen);
            break;
        case FT_CTRL_SEEK_VEHI_HORN:
        case FT_CTRL_SEEK_VEHI_LIGHT:
        case FT_CTRL_SEEK_VEHI_LIGHTCHK:
            taskno_len = re_dat_buf[0] = ft_newctrl[CTRL_SEEK_VEHI].tasknolen;
            memcpy(re_dat_buf+1, ft_newctrl[CTRL_SEEK_VEHI].taskno, ft_newctrl[CTRL_SEEK_VEHI].tasknolen);
            break;
        case FT_CTRL_WINDOWN:
        case FT_CTRL_WINDOWN_10:
        case FT_CTRL_WINDOWN_50:
        case FT_CTRL_WINDOWN_100:
            taskno_len = re_dat_buf[0] = ft_newctrl[CTRL_NEW_CMD_WINDOWN].tasknolen;
            memcpy(re_dat_buf+1, ft_newctrl[CTRL_NEW_CMD_WINDOWN].taskno, ft_newctrl[CTRL_NEW_CMD_WINDOWN].tasknolen);
            break;
        case FT_CTRL_OPEN_AIR_CONDITIIONER:
        case FT_CTRL_CLOSE_AIR_CONDITIONER:
            taskno_len = re_dat_buf[0] = ft_newctrl[CTRL_AIR_CONDITIIONER].tasknolen;
            memcpy(re_dat_buf+1, ft_newctrl[CTRL_AIR_CONDITIIONER].taskno, ft_newctrl[CTRL_AIR_CONDITIIONER].tasknolen);
            break;
        case FT_CTRL_OPEN_SEAT_HEATING:
        case FT_CTRL_CLOSE_SEAT_HEATING:
            taskno_len = re_dat_buf[0] = ft_newctrl[CTRL_SEAT_HEATING].tasknolen;
            memcpy(re_dat_buf+1, ft_newctrl[CTRL_SEAT_HEATING].taskno, ft_newctrl[CTRL_SEAT_HEATING].tasknolen);
            break;
        case FT_CTRL_OPEN_STEERING_WHEEL_HEATING:
        case FT_CTRL_CLOSE_STEERING_WHEEL_HEATING: 
            taskno_len = re_dat_buf[0] = ft_newctrl[CTRL_STEERING_WHEEL_HEATING].tasknolen;
            memcpy(re_dat_buf+1, ft_newctrl[CTRL_STEERING_WHEEL_HEATING].taskno, ft_newctrl[CTRL_STEERING_WHEEL_HEATING].tasknolen);
            break;
        case FT_CTRL_OPEN_MIRROR_HEATING:
        case FT_CTRL_CLOSE_MIRROR_HEATING:
            taskno_len = re_dat_buf[0] = ft_newctrl[CTRL_OPENMIRROR_HEATING].tasknolen;
            memcpy(re_dat_buf+1, ft_newctrl[CTRL_OPENMIRROR_HEATING].taskno, ft_newctrl[CTRL_OPENMIRROR_HEATING].tasknolen);
            break;
        case FT_CTRL_OPEN_SCHEDULED_CHARGING:
        case FT_CTRL_CLOSE_SCHEDULED_CHARGING:
            taskno_len = re_dat_buf[0] = ft_newctrl[CTRL_SCHEDULED_CHARGING].tasknolen;
            memcpy(re_dat_buf+1, ft_newctrl[CTRL_SCHEDULED_CHARGING].taskno, ft_newctrl[CTRL_SCHEDULED_CHARGING].tasknolen);
            break;
        case FT_CTRL_OPEN_INSTANT_CHARGING: 
        case FT_CTRL_CLOSE_INSTANT_CHARGING:
            taskno_len = re_dat_buf[0] = ft_newctrl[CTRL_INSTANT_CHARGING].tasknolen;
            memcpy(re_dat_buf+1, ft_newctrl[CTRL_INSTANT_CHARGING].taskno, ft_newctrl[CTRL_INSTANT_CHARGING].tasknolen);
            break;
        case FT_CTRL_OPEN_CHARGE_KEEPWARM: 
        case FT_CTRL_CLOSE_CHARGE_KEEPWARM:
            taskno_len = re_dat_buf[0] = ft_newctrl[CTRLCHARGE_KEEPWARM].tasknolen;
            memcpy(re_dat_buf+1, ft_newctrl[CTRLCHARGE_KEEPWARM].taskno, ft_newctrl[CTRLCHARGE_KEEPWARM].tasknolen);
            break;
        case FT_CTRL_OPEN_COLD_MACHINE:
        case FT_CTRL_TEMPERATURE_SET:
        case FT_CTRL_CLOSE_COLD_MACHINE:  
            taskno_len = re_dat_buf[0] = ft_newctrl[CTRL_COLD_MACHINE].tasknolen;
            memcpy(re_dat_buf+1, ft_newctrl[CTRL_COLD_MACHINE].taskno, ft_newctrl[CTRL_COLD_MACHINE].tasknolen);
            break;
        case FT_CTRL_MANUAL_DEFROST:
            taskno_len = re_dat_buf[0] = ft_newctrl[CTRL_CLEAN_DEFROST].tasknolen;
            memcpy(re_dat_buf+1, ft_newctrl[CTRL_CLEAN_DEFROST].taskno, ft_newctrl[CTRL_CLEAN_DEFROST].tasknolen);
            break;
        case FT_CTRL_OPEN_BATTERY_HEAT:
        case FT_CTRL_CLOSE_BATTERY_HEAT:
            taskno_len = re_dat_buf[0] = ft_newctrl[CTRL_BATTERY_HEAT1].tasknolen; //CTRL_BATTERY_HEAT2
            memcpy(re_dat_buf+1, ft_newctrl[CTRL_BATTERY_HEAT1].taskno, ft_newctrl[CTRL_BATTERY_HEAT1].tasknolen);
            break;
        case FT_CTRL_OPEN_V2G:
        case FT_CTRL_CLOSE_V2G:
        case FT_CTRL_OPEN_SCHEDULED_V2G:
        case FT_CTRL_CLOSE_SCHEDULEDE_V2G:
        case FT_CTRL_CLOSE_DISCHARGE:
            taskno_len = re_dat_buf[0] = ft_newctrl[CTRL_V2G].tasknolen;
            memcpy(re_dat_buf+1, ft_newctrl[CTRL_V2G].taskno, ft_newctrl[CTRL_V2G].tasknolen);
            break;

        default:
            log_e(LOG_FOTON, "invalid command 0x%02x", cmd->ctrlid);
            break;
    }       
    memcpy(re_dat_buf+1+taskno_len, cmd->flowid, 6);
    re_dat_buf[taskno_len+7] = cmd->result.ctrl_cmd_result;
    re_dat_buf[taskno_len+9] = cmd->result.errorcode_st;
    re_dat_buf_len = 1 + taskno_len + 6 + 1 + 2;
    ft_lcctrl_do_send( FT_EXTEND_UP,  re_dat_buf, re_dat_buf_len, TBOXTOTSP_CONTROL_RESULT_NEW, FT_CTRL_UP_COMMAND );
    return 0;
}
int ft_lcctrl_cold_result_send( ft_stat_t *state, tsp_ctrl_msg* cmd)
{

    unsigned char re_dat_buf[128] = {0};
    int re_dat_buf_len = 0;
    int taskno_len = (cmd->ctrlid == FT_CTRL_MANUAL_DEFROST) ? ft_newctrl[CTRL_CLEAN_DEFROST].tasknolen : ft_newctrl[CTRL_COLD_MACHINE].tasknolen;
    re_dat_buf[0] = taskno_len;
    memcpy(re_dat_buf+1, (cmd->ctrlid == FT_CTRL_MANUAL_DEFROST)  ? ft_newctrl[CTRL_CLEAN_DEFROST].taskno : ft_newctrl[CTRL_COLD_MACHINE].taskno, taskno_len);
    memcpy(re_dat_buf+1+taskno_len, (cmd->ctrlid == FT_CTRL_MANUAL_DEFROST) ? ft_newctrl[CTRL_CLEAN_DEFROST].flowid : ft_newctrl[CTRL_COLD_MACHINE].flowid, 6);
    re_dat_buf[taskno_len+7] = cmd->result.ctrl_cmd_result;
    re_dat_buf[taskno_len+9] = cmd->result.errorcode_st;
    re_dat_buf_len = 1 + taskno_len + 6 + 1 + 2;

    //终端组数据上报至平台，终端反馈控制状态(0x86A1)  --上行
    ft_lcctrl_do_send( FT_EXTEND_UP ,  re_dat_buf, re_dat_buf_len , TBOXTOTSP_CONTROL_RESULT_NEW , FT_CTRL_UP_COMMAND );

    return 0;
}

int ft_lcctrl_charge_keepwarm_result_send( ft_stat_t *state, tsp_ctrl_msg* cmd)
{
    unsigned char re_dat_buf[128] = {0};
    int re_dat_buf_len = 0;
    int taskno_len = ft_newctrl[CTRLCHARGE_KEEPWARM].tasknolen;
    re_dat_buf[0] = taskno_len;
    memcpy(re_dat_buf+1, ft_newctrl[CTRLCHARGE_KEEPWARM].taskno, taskno_len);
    memcpy(re_dat_buf+1+taskno_len, cmd->flowid, 6);
    re_dat_buf[taskno_len+7] = cmd->result.ctrl_cmd_result;
    re_dat_buf[taskno_len+9] = cmd->result.errorcode_st;
    re_dat_buf_len = 1 + taskno_len + 6 + 1 + 2;
    ft_lcctrl_do_send( FT_EXTEND_UP,  re_dat_buf, re_dat_buf_len, TBOXTOTSP_CONTROL_RESULT_NEW, FT_CTRL_UP_COMMAND );
    return 0;
}

/****************************************************************
function:     ft_lcctrl_recv_proc
description:  foton remote control information receive
input:        void
output:       none
return:       none
****************************************************************/
int Inst_ft_lcctrl_recv_proc ( FT_LCCTRL_TSP_MSG_ID msgid , unsigned char* data , int length )
{
    switch(msgid)
    {
        //L5远控走新架构

        //0x06A1,   //平台请求远程控制新协议 --下行
        case TSPTOTBOX_CONTROL_CMD_NEW:
        {
            log_i(LOG_FOTON,"lcctrl recv TSPTOTBOX_CONTROL_CMD_NEW : 0x%04X",msgid);
            Inst_ft_lcctrl_newcontrol_cmd( data, length);
        }
        break;

        default:
            log_e(LOG_FOTON,"lcctrl recv msgid 0x%04X",msgid);
        break;
    }
    return 0;
}




static int ft_ctl_shell_clean_plat_resp (int argc, const char **argv )
{
    unsigned char set = 0;
    unsigned int length = 1;

    shellprintf(" clean key platform response \r\n");

    cfg_set_para(CFG_ITEM_ID_KEY_PLATFROM_RESPONSE, &set, length);

    return 0;
}

static int shcmd_ctrl_cmd_test(unsigned argc, const char **argv )
{
    shellprintf("input less 4 ,such as -->09 F0/F1-01-02 04-01-01 03-02-16-25\r\n");

    unsigned char time_order[] = {
        0x18, 0x0B, 0x1B, 0x0D, 0x31, 0x01, 0x00, 0x00, 0x00, 0x06, 0x00, 0x06, 0xA1, 0x00, 0x0F, 0x03, 0x12, 0x31, 0x23, 
        0x00,0xF0, 0x01, 0x02, 0x04, 0x01, 0x01, 0x03, 0x02, 0x11, 0x0C, 0x03, 0x02, 0x11, 0x0C};
        
    sscanf((const char *)argv[0],"%x", (unsigned int*)&time_order[5]);  //fowid最后一位流水号+1
    sscanf((const char *)argv[1],"%x-%x-%x", (unsigned int*)&time_order[20], (unsigned int*)&time_order[21], (unsigned int*)&time_order[22]); //预加热类型 F0/F1-01-02 
    sscanf((const char *)argv[2],"%x-%x-%x", (unsigned int*)&time_order[23], (unsigned int*)&time_order[24], (unsigned int*)&time_order[25]); //参数id04 预加热重复标识0x01单次/0x02多次 04-01-01
    if (time_order[20] == 0xF0)
    {
        sscanf((const char *)argv[3],"%x-%x-%d-%d", (unsigned int*)&time_order[26], (unsigned int*)&time_order[27],(int*)&time_order[28],(int*)&time_order[29]); //参数id03 小时/分钟  03-02-16-25    
    }
    else{
        sscanf((const char *)argv[3],"%x-%x-%x-%x", (unsigned int*)&time_order[26], (unsigned int*)&time_order[27],(unsigned int*)&time_order[28],(unsigned int*)&time_order[29]); //参数id01 维持时间  01-02-0E-10 
    }
    if (time_order[20] == 0xFA)
    {
    sscanf((const char *)argv[4],"%x-%x-%x-%x", (unsigned int*)&time_order[30], (unsigned int*)&time_order[31],(unsigned int*)&time_order[32],(unsigned int*)&time_order[33]); //03-02-16-25  
    }
    DDUMP("<<<<<<<<<<<<<lcctrlnew shell send<<<<<<<<<<<<<", time_order, sizeof(time_order));
    int i=0;
    for (i=0; i<sizeof(time_order); i++)
    {
        shellprintf("%02x ",time_order[i]);
    }
    Inst_ft_lcctrl_recv_proc( TSPTOTBOX_CONTROL_CMD_NEW, time_order, sizeof(time_order) );

    shellprintf("shell send success\r\n");
    return 0;
}
DECLARE_SHCMD(ctrl_cmd_test, "ctrl_cmd_test", "Usage:ctrl_cmd_test\n");

/****************************************************************
function:     ft_lcctrl_init
description:  foton remote control initialize
input:        void
output:       none
return:       none
****************************************************************/
int ft_lcctrl_init( INIT_PHASE phase )
{
    int ret = 0 , i = 0;
    
    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            
            //add foton remote control message send
            list_init(&ft_ctrl_free);
            list_init(&ft_ctrl_used);
            memset( ft_ctrl_rpt_mem , 0 , sizeof(ft_ctrl_rpt_mem) );
            for( i = 0 ; i < (ARRAY_SZ(ft_ctrl_rpt_mem)) ; i++)
            {
                list_add_tail( &ft_ctrl_free, &ft_ctrl_rpt_mem[i].link );
            }

            break;
        case INIT_PHASE_RESTORE:
            break;
        case INIT_PHASE_OUTSIDE:
            memset( ft_newctrl , 0 , sizeof(FT_LCCTRLNEW_ST)*FT_CTRL_NEWCMD_MAX);
            ret |= tm_create(TIMER_REL, FT_MSG_CTRL_RANDOM_TIMEOUT, MPU_MID_FOTON, &ft_ctrl_random_timer);

            /* shell list */
           // ret |= shell_cmd_register("ftctrlclean", ft_ctrl_shell_clean, "foton clean ft_ctrl table");
           // ret |= shell_cmd_register("ftctrltest", ft_ctl_shell_cmd_test, "foton clean ft_ctrl table");
            ret |= shell_cmd_register("ftctrlcleanresp", ft_ctl_shell_clean_plat_resp , "foton ctrl clean platform response");
         //   ret |= shell_cmd_register("ftctrl_lcc", ft_ctlnew_shell_cmd_test, "ftctrl_lcc");
            /* list end */
            break;
    }

    return ret;
}

int ft_lcctrl_nosending(void)
{
    int ret;
    INST_CTRL_DATA_LOCK();
    ret = list_empty(&ft_ctrl_used);
    INST_CTRL_DATA_UNLOCK();
    return ret;
}
int rmtctl_get_exect_res(void)
{
    //int i = 0,j = 0;
    int retv = 0;
    char data[64];
    int ret = 0;
    // rmtctl_command_ack *rmtctl_command_ack = NULL;
    // rmtctl_ack_msg_t  *ackmsg = NULL;
    memset(data,0,sizeof(data));
    
    ret = xpc_call("remote_get_result", &retv, "%*po%u",(unsigned)sizeof(data),(void *)data,(unsigned)sizeof(data));
    
    if(ret)
    {
        ERROR("remote get result error :%d\n", ret);
        return 0;
    }
    DEBUG("remote get result ret = :%d, retv = %d\n", ret, retv);
    IDUMP("remote_get_result data: ",data,64) ;
  //  scom_tl_mcu_resp_ctrlnew((unsigned char*)data, sizeof(data));
    tsp_ctrl_msg ack_msg;
    memset(&ack_msg, 0x00, sizeof(ack_msg));

    //根据mcu响应result:6流水号 + 1状态码 +1指令执行状态 + 2执行错误码 + 1剩余天数 + 1预约重复设置标志
    if (data[12] == FT_CTRL_OPEN_BATTERY_HEAT)
    {
	    memcpy(ack_msg.flowid, data, 6);
	    ack_msg.result.ctrl_cmd_result = data[7]; //指令执行状态
	    ack_msg.result.errorcode_st  = data[9];   //mcu返回错误码是2位
	    ack_msg.result.ctrl_wakedays = data[10];
	    ack_msg.result.ctrl_clcye = (data[11] == 0x02) ? 1 : 0;
        ack_msg.ctrlid = data[12];

	    INFOR("Recv control flowid : 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x", ack_msg.flowid[0],ack_msg.flowid[1],ack_msg.flowid[2],ack_msg.flowid[3],ack_msg.flowid[4],ack_msg.flowid[5]);
        INFOR( "Recv result mcustatus:%x,ctrl_cmd_result:%02x, errorcode_st:%04x,ctrl_wakedays:%x,ctrl_clcye:%x",data[6], data[7],data[9],data[10],ack_msg.result.ctrl_clcye);
	    //lcctrl_battheat_ack_foton(&ack_msg);
        ft_lcctrl_battheat_result_send( NULL , &ack_msg); 
    }

    return 0;
}

int foton_lcctrl_result_st_check()
{
    unsigned wakesrc = internal_sig_get_lcctrl_rst();//internal_sig_get_by_id(INTERN_SIG_LCCTRL_RST);
    switch( wakesrc )
    {
        case 1:
            {
                rmtctl_get_exect_res();
            }
            break;
        case 0:
        default:
            ;//do nothing
            break;
    }
    return 0;
}

static int
shcmd_rmtctl_get_result(unsigned argc, const char **argv)
{
     sh_print("rmtctl_get_result\n");
     rmtctl_get_exect_res();
     sh_leave(0);
}
DECLARE_SHCMD(rmtctl_get_result,
        "get_result",
        "Usage:rmtctl_get_result\n"
        "<foton rmtctl_get_result\n");