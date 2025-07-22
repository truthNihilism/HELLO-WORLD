#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/times.h>
#include "com_app_def.h"
#include "init.h"
#include "log.h"
#include "tcom_api.h"
#include "nm_api.h"
#include "sock_api.h"
#include "hu.h"
#include "fota_api.h"
#include "dev_api.h"
#include "file.h"
#ifdef FUNC_CAR_38
#include "../fota/fota.h"
#include "../fota/fota_log.h"
#include "../fota/fota_upgst_dat.h"
#include "../fota/fota_prot.h"
#endif

//int wait_hmi_flag = 0;
//long long statr_send_hmi = 0xffffffffffffffff;
#define HU_DUMP_TITLE       "TSP HU"
static timer_t recreate_timer;
static timer_t hu_check_timer;


//Direction of Message

//Channel
#define CHN_UART            0
#define CHN_CAN             1
#define CHN_IP              2
#define CHN_BT              3

//Source &Destination：
#define DEV_MCU             0
#define DEV_MPU             1
#define DEV_HU              2
#define DEV_PC              3

#define SORC(s)             ((s) << 2)
#define DEST(d)             ((d) << 5)

typedef union
{
    /* for HU_MSG_NETWORK */
    int network;
    hu_xcall_t xcall;
	unsigned xcall_type;
	struct
	{
		unsigned ota_type;
		unsigned ecu_no;

	}ota_msg;
	
} hu_msg_t;


typedef struct
{
    int fd;
    unsigned int lasthearttime;
    struct sockaddr_in addr;
} hu_client;


hu_client hu_clients[MAX_HU_NUM];


void hu_reset(hu_stat_t *state)
{
//    state->wait = NULL;
    state->hbtime = 0;
	hu_data_init_list();
    sock_close_ext(state->socket);	//关闭的是接受套接字
    gps_fd = -1;
}


static int hu_checksum(uint8_t *data, int len)
{
    uint8_t cs = 0;

    while (len--)
    {
        cs ^= data[len];
    }

    return cs;
}

/****************************************************************
function:     assit_timer_msg_proc
description:  process the inner message from timer
input:        none
output:       none
return:       0 indicates success;
              others indicates failed
*****************************************************************/
int hu_timer_msg_proc(int sid)
{
    int tcp_fd = 0;

	log_e(LOG_ASSIST, "hu recreate server socket");

	tcp_fd = tbox_hu_create_tcp_socket(sid,MAX_HU_NUM,HU_SERVER_PORT);

	if (tcp_fd < 0)
	{
		sock_close_ext(sid);

		log_e(LOG_TSPHU,"tbox_hu_create_tcp_socket failed!!!");

		tm_start(recreate_timer, RECREATE_INTERVAL, TIMER_TIMEOUT_REL_ONCE);

	}
	return tcp_fd;

}


#if 0
static int hu_decode(uint8_t *data, int size)
{
    int si, di, conv = 0;
    uint8_t trans[3] = {0, 0x0d, 0x0e};

    for (si = 0, di = 0; si < size; si++)
    {
        if (conv)
        {
            if (data[si] == 0x01 || data[si] == 0x02)
            {
                conv = 0;
                data[di++] = trans[data[si]];
            }
            else
            {
                log_e(LOG_TSPHU, "unexpected byte 0x%02x after 0x0e", data[si]);
                break;
            }
        }
        else if (data[si] == 0x0e)
        {
            conv = 1;
        }
        else
        {
            data[di++] = data[si];
        }
    }

    return conv ? 0 : di;
}

static int hu_encode(uint8_t *src, int srcsz, uint8_t *dst, int dstsz)
{
    int si, di;

    for (si = 0, di = 0; si < srcsz && di < dstsz; si++, di++)
    {
        int next;

        if (src[si] == 0x0d)
        {            
            dst[di++] = 0x0e;
            next = 0x01;
        }
        else if (src[si] == 0x0e)
        {
            dst[di++] = 0x0e;
            next = 0x02;
        }
        else
        {
            next = src[si];
        }

        if (di >= dstsz)
        {
            log_e(LOG_TSPHU, "output buffer over flow");
            break;
        }

        dst[di] = next;
    }

    log_e(LOG_TSPHU, "encode, isz=%d, osz=%d ", srcsz, di);
    return si < srcsz ? 0 : di;
}
#endif

extern void printf_hu_fota_data(unsigned char cmd,int data_len,unsigned char *buff);
//发送hu报文     传进去的  pack参数只需要填充cmd,len,dat三个内容即可
int hu_do_send(hu_stat_t *state, hu_pack_t *pack,hu_data_t *rpt)
{
	int len = 0;
	int date_len = 0;
	pack->dle = 0x0d;
	pack->som = 0x05;
	pack->dom = CHN_IP | SORC(DEV_MPU) | DEST(DEV_HU);	  
//	pack->len_m = 0;
	date_len = (pack->len_m<<8)|pack->len;

	pack->dat[date_len] = hu_checksum(pack->cshead, date_len + 3);
	pack->dat[date_len + 1] = 0x0d;
	pack->dat[date_len + 2] = 0x0a;
	//txlen = hu_encode(pack->raw + 2, pack->len + 5, txbuf + 2, HU_MAX_SEND_LEN - 4);
	
    protocol_dump(LOG_TSPHU, HU_DUMP_TITLE, pack->raw, date_len + 9, 1);
//	log_i(LOG_TSPHU, "date_len = %d",date_len);
    printf_hu_fota_data(pack->cmd,date_len,pack->raw);
	len = sock_send_ext(state->socket, pack->raw, date_len + 9, 0);
	if(len < 0)
	{
        log_e(LOG_TSPHU, "socket send error, reset protocol");
        
        if(NULL != rpt)
        {
            hu_data_put_back(rpt);
        }
        hu_reset(state);  
        return len;
    }
	else 
	{
		if (NULL != rpt)
		{
			if (rpt->ack)
			{
				rpt->time = tm_get_time() + HU__INTERACTION_TIMEOUT;				
				hu_data_put_send(rpt);								
			}
			else
				hu_data_put_free(rpt);
		}

	}

	#if 0
    else if (rpt->ack)
    {
		rpt->time = tm_get_time() + HU__INTERACTION_TIMEOUT;
		if(NULL != rpt)
        {
       	 	hu_data_put_send(rpt);
		}
    }
	else
	{
		if(NULL  != rpt)
        {
       	 	hu_data_put_free(rpt);
		}
	}
	#endif
	return len;	
}


int hu_do_GPS_send(hu_stat_t *state, hu_pack_GPS_t *pack)
{
	int len = 0;
	int date_len = 0;
	pack->dle = 0x0d;
	pack->som = 0x05;
	pack->dom = CHN_IP | SORC(DEV_MPU) | DEST(DEV_HU);
    
	date_len = (pack->len_m<<8)|pack->len;

	pack->dat[date_len] = hu_checksum(pack->cshead, date_len + 3);
	pack->dat[date_len + 1] = 0x0d;
	pack->dat[date_len + 2] = 0x0a;
	
    protocol_dump(LOG_TSPHU, HU_DUMP_TITLE, pack->raw, date_len + 9, 1);

    printf_hu_fota_data(pack->cmd,date_len,pack->raw);
	len = sock_send_ext(state->socket, pack->raw, date_len + 9, 0);
	if(len < 0)
	{
        log_e(LOG_TSPHU, "socket GPS send error, reset protocol");
        //hu_reset(state);  
        return len;
    }

	return len;	
}

static void hu_data_put_recv(hu_pack_t *pack)
{
    hu_data_t *rpt;

    rpt = hu_get_unuse_node(&hu_recv_lst,node_insert_before);
    if(NULL == rpt)
    {
        log_e(LOG_TSPHU,"list no buff to use");
        return;
    }

// 	rpt->len = pack->len;
	rpt->len = (pack->len_m << 8)|pack->len;

//    log_i(LOG_TSPHU,"receive data length %#X",rpt->len);
	
	rpt->evt = hu_get_event_id();		//每次hu发过来的指令都当做一个新的事件evt
    memcpy(rpt->data , pack->dat, rpt->len);
    
    rpt->cmd = pack->cmd;	

	#if 0
	if(pack->dom == 0x46)		
   	 	rpt->dir = 0;
	else if(pack->dom == 0x2A)
		rpt->dir = 0;
	else
		rpt->dir = 0xFF;
	#endif
	
	rpt->dir = 0xFF;
	
    rpt->ack = 0xFF;
}


//清空state结构体
static void empty_recv_hu_state(hu_stat_t *state)
{
    memset(&state->rpak, 0 ,sizeof(hu_pack_t));
    state->rpos = (uint8_t*)&state->rpak;
    state->glen = 1;
    state->need = 2;
    state->stat = 0;
    state->rlen = 0;
}

//处理发送链表中的需要应答的报文，如果找到，将报文删除，说明已经应答成功;
static int hu_confirm_wait(int cmd, int evt)
{  
    hu_data_t *rpt,*first_node_addr;
    if (NULL != (rpt = hu_data_get_first_pack(&hu_trans_lst)) )
    {

        log_i(LOG_TSPHU,"find node (cmd[%X],event_id[%d])",
                                    cmd,evt);
        first_node_addr = rpt;
        do
        {  
            log_i(LOG_TSPHU,"find node (cmd[%x],event_id[%d/%d]) ",
                                    rpt->cmd,evt,rpt->evt);
			//如果在hu_trans_lst找到对应的需要应答的报文，就说明此报文响应了,将节点返回给hu_free_lst
          //  if (cmd == rpt->cmd &&  evt == rpt->evt )	//主动发给hu的evt是新创建的，从hu接收回来的又是新赋给的evt，两者不一样
          	if (cmd == rpt->cmd)	
            {
  
                log_i(LOG_TSPHU,"find node (cmd[%x],event_id[%d]) and delet",
                                cmd,evt);
                hu_data_ack_pack(&rpt->link);	//将节点反回给初始化链表
                return 0;           

            }
            hu_data_put_send(rpt);		//如果没有找到,将节点返回给hu_trans_lst
            rpt = hu_data_get_first_pack(&hu_trans_lst);
        }
        while (first_node_addr != rpt);
        /*找完一轮，需要退出,并插回节点*/
        hu_data_wait_back(rpt);			
    }
    return -1;
}


////0D 05 2A 2A 00 03 00 00 00 41 0D 0A 
static int hu_catch_pack(hu_stat_t *state, int size)
{
    uint8_t i;
    const static uint8_t head_byte[] = {0x0d, 0x05};
    const static uint8_t tail_byte[] = {0x0d, 0x0a};

    if (state->stat != 0 && state->stat != 3)
    {
        state->rpos += size;
        state->rlen += size;
        state->need -= size;
        state->glen -= size;
    }
    
    switch (state->stat)
    {
        case 0:
            if (head_byte[2 - state->need] == state->rpos[0])
            {
                /* get a start sequence byte */
                state->rpos++;
                state->rlen++;
                state->need--;                        
                
                if (!state->need)
                {
                    /* start sequence complete 0x0d, 0x05*/
					//log_e(LOG_TSPHU, "hu_catch_pack state->rpak.dle=%x, state->rpak.som = %x",state->rpak.dle,state->rpak.som);
                    state->glen = state->need = sizeof(state->rpak.dom);	//指令方向字节数
                    state->stat++;
                }
            }
            else
            {
                /* package error, reset state */
				//log_e(LOG_TSPHU,"recv pack head error");
                empty_recv_hu_state(state);
            }
            break;
        case 1:
            if (!state->need)
            {
				//log_e(LOG_TSPHU, "hu_catch_pack state->rpak.dom = %x ",state->rpak.dom);
				if ((state->rpak.dom == 0x46)||(state->rpak.dom == 0x2A))
                {
                    /* dom complete */				
                    state->glen = state->need = sizeof(state->rpak.cmd) + sizeof(state->rpak.len_m) + sizeof(state->rpak.len) + sizeof(state->rpak.rsv1[0]);
                    state->stat++;
				//	log_e(LOG_TSPHU, "hu_catch_pack state->glen = %d ",state->glen);
                }
                else
                {
	
                    /* package error, reset state */
					//log_e(LOG_TSPHU,"recv pack dom error");
                    empty_recv_hu_state(state);
                }
            }
            break;
        case 2:
            if (!state->need)
            {
                /* data complete */
                state->glen = 2;
                state->need = 2;                        
                state->stat++;
            }
            break;
        case 3:
            
            for(i = 0; i < size; i++ )
            {   
                if (tail_byte[2 - state->need] == state->rpos[i])
                {
                    state->need --;
                    /*
                    if (0 == state->need )
                    {
                        break;
                    }*/
                }
                else 
                {
                    state->need = 2;
                }
                
            }
            
            state->rlen += i;
            state->rpos += i;
            
            if (!state->need)
            {
                /* end sequence complete */
              //  log_e(LOG_TSPHU,"end sequence complete");
                return 0;
            }
            else 
            {
                state->glen = state->need ;
            }
            break;     
      
    }

    return -1;
}


//执行一次检测一个完整pack包
static int hu_check_recv(hu_stat_t *state,int* fp)
{
	int finish, rlen = 0;

	empty_recv_hu_state(state);

	memcpy(&gps_state,state,sizeof(gps_state));
	gps_fd = *fp;

//	log_i(LOG_TSPHU, "hu_check_recv:gps_fd = %d", gps_fd);

	do
    {
        rlen = sock_recv_ext(state->socket, state->rpos, state->glen);
        
        if (rlen < 0)
        {
            log_e(LOG_TSPHU, "socket recv error: %s", strerror(errno));
            log_e(LOG_TSPHU, "socket recv error, reset protocol");
            hu_reset(state);
			*fp = -1;
            return -1;
        }
		finish = rlen ? !hu_catch_pack(state, rlen) : 0;

    } while (rlen && !finish);	

//	log_e(LOG_TSPHU, "hu_check_recv finish = %d",finish);

	//如果收到一个完整的数据包
	if(finish)
	{
		int data_len;
		data_len = (state->rpak.len_m << 8)|state->rpak.len;
	
	//	log_i(LOG_TSPHU, "cmd = 0x%02X,state->rpak.dat[0] = %x,  data_len = %d, %d",state->rpak.cmd,state->rpak.dat[0],data_len,hu_checksum(state->rpak.cshead, state->rpak.len + 3)); 
		
		protocol_dump(LOG_TSPHU, HU_DUMP_TITLE, state->rpak.raw, data_len+9, 0);

		if(state->rpak.dat[data_len] != hu_checksum(state->rpak.cshead, data_len + 3))	//checksum校验失败
		{
		    DAT_LOCK();
			hu_data_t *rpt;
			rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_before);
			rpt->len = 1;
		 	rpt->data[0] = HU_CHECKSUM_ERR;			//命令字无法识别
			rpt->cmd = 0x01;
			rpt->dir = 0x01;
		 	rpt->ack = 0;
			rpt->evt = hu_get_event_id();
			DAT_UNLOCK();			
		}
		else
		{
		    printf_hu_fota_data(state->rpak.cmd,data_len,state->rpak.raw);
			hu_data_put_recv(&state->rpak);
		}
		//log_e(LOG_TSPHU, "hu_check_recv hu_recv_lst recv a pack");

	}

	return rlen;
	
}


#if 0
//接收hu数据并保存到pack结构体中
static int hu_check_recv(hu_stat_t *state)
{
    static int opos = 0, ipos = 0, vpos = 0, step = 0;			/*vpos for recv length;opos and ipos for buf;step for head and tail*/
    static uint8_t ibuf[HU_MAX_SEND_LEN], obuf[HU_MAX_SEND_LEN];/*ibuf for recv pack;obuf for return pack*/
    static uint8_t dict[4] = {0x0d, 0x05, 0x0d, 0x0a};
    int retv = 0;
    hu_pack_t *rpak = &state->rpak;

//	log_e(LOG_TSPHU, "hu_recv_pack 11111 state->socket =%d",state->socket);

    
#if 1 /*subpackage,deal each pack for static variable*/ 
	//0D 05 2A 2A 00 03 00 00 00 41 0D 0A 
    do
    {   
        while (step < 4 && opos < HU_MAX_SEND_LEN && ipos < vpos)		//ibuf接收到数据 
        {
            if (ibuf[ipos] == dict[step])
            {
                step++;
            }
            else if (step == 0)
            {
                ipos++;
            }
            else if (step != 2)
            {
                step = opos = 0;
            }
            
            if (step)
            {
                obuf[opos++] = ibuf[ipos++];
            }
        }

        if (step >= 4)
        {
            retv = opos;
            step = opos = 0;            
            rpak = (hu_pack_t*)obuf;
            protocol_dump(LOG_TSPHU, HU_DUMP_TITLE, obuf, retv, 0);
        }
        else if (opos >= HU_MAX_SEND_LEN)
        {
            step = opos = 0;
        }
        else if (ipos >= vpos)
        {
            ipos = vpos = 0;
			
            if ((retv = sock_recv_ext(state->socket, ibuf + vpos, HU_MAX_SEND_LEN - vpos)) < 0)
            {
				opos = step = 0;
            }
            else
            {
				vpos += retv;
            }
        }     
    } while (!rpak && ipos < vpos);
  /*single pack*/
    if ((rxlen = sock_recv_ext(state->socket, obuf, HU_MAX_SEND_LEN)) > 0)
    {
        protocol_dump(LOG_TSPHU, HU_DUMP_TITLE, obuf, rxlen, 0);
        *pack = (hu_pack_t *)obuf;
    }
    ret = rxlen;
#endif
    //*pack = rpak;



	if(rpak)
		hu_data_put_recv(&state->rpak);

	empty_recv_hu_state(state);

	log_e(LOG_TSPHU, "hu_recv_pack 555 state->socket =%d,retv = %d",state->socket,retv);
    return retv;
}
#endif


//检查hu发过来的消息
static int hu_handle_recv(hu_stat_t *state,int* fp)
{
	hu_data_t *recv_rpt;
//    hu_cmd_t  *pcmd;
	hu_subfunc_t *func;
	hu_pack_t pack;
    int ret = 0;

	memcpy(&gps_state,state,sizeof(gps_state));
	gps_fd = *fp;

//	log_e(LOG_TSPHU, "hu_handle_recv aaaaaaaaaaaaa state->socket =%d",state->socket);

    if ((recv_rpt = hu_data_get_first_pack(&hu_recv_lst)) != NULL) 
    {
		log_i(LOG_TSPHU, "hu_handle_recv  recv_rpt->data =%x,recv_rpt->cmd = %x",recv_rpt->data[0],recv_rpt->cmd);


        if ((func = hu_find_function(recv_rpt->cmd)) == NULL)    //
        {		
			if(recv_rpt->cmd == 0x00)
			{
				 log_i(LOG_TSPHU, "command respon success ");
				 return 0;
			}
			else if(recv_rpt->cmd == 0x01)		//hu返回来的错误响应
			{
				log_e(LOG_TSPHU, "command respon failed，errno = %d ", recv_rpt->data[0]);
				return 0;
			}				
			else
			{
				log_e(LOG_TSPHU, "command 0x%02x is unsupported ", recv_rpt->cmd);
				#if 1
				DAT_LOCK();
				hu_data_t *rpt;
				rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_before);
				rpt->len = 1;
			 	rpt->data[0] = HU_CMD_ERR;			//命令字无法识别
				rpt->cmd = 0x01;
				rpt->dir = 0x01;
			 	rpt->ack = 0;
				rpt->evt = hu_get_event_id();
				DAT_UNLOCK();
				#endif   			
				hu_data_put_free(recv_rpt);
				return 0;
			}
        }

		if (func->dir)    /* function is up link 如果报文是上行的，hu主动发给t-box*/
        {
			if (func->msg_proc)
            {
         //       log_i(LOG_TSPHU,"function is down link");
                memcpy(pack.dat , recv_rpt->data, recv_rpt->len);
		 		pack.len_m = recv_rpt->len>>8;
				pack.len = recv_rpt->len;
			//	log_e(LOG_TSPHU,"function is down link pack.len =%d",pack.len);
                func->msg_proc(EVENT_RECEIVE,recv_rpt->evt,&pack,state,fp);		//处理hu主动发过来的指令
            }
        }
		else	//t-box->hu 处理车机发过来的应答报文
        {			
            if (func->ack)  // 代表t-box主动发过去的报文需要应答  
            {
                /* it's response for function */
                if (hu_confirm_wait(recv_rpt->cmd,recv_rpt->evt) != 0)
                {
                  //  goto down_link;
                  log_i(LOG_TSPHU,"hu response is not correct");
				  return ret;
                }  
            }
            if (func->msg_proc)
            {                    
                memcpy(pack.dat , recv_rpt->data, recv_rpt->len);
				pack.len_m = recv_rpt->len>>8;
				pack.len = recv_rpt->len;
                func->msg_proc(EVENT_RESPONSE,0, &pack,state,fp);	//处理车机发过来的应答报文
            }
        }
		hu_data_put_free(recv_rpt);

    }
	else			//可能有问题
	{
	//	log_e(LOG_TSPHU, "hu_handle_recv bbbbbbb state->socket =%d",state->socket);
		//sock_close_ext(state->socket);
      //  *fp = -1;		
	}

    return ret;
}


//static hu_pack_t pack_temp;
//static int wait_huconut = 0;

extern unsigned char fota_ecu_upgradeing_flag;
static int hu_check_send(hu_stat_t *state,int *fp)
{
	int ret = 0;
    hu_pack_t pack;
    hu_data_t *rpt;
	hu_subfunc_t * func;
	
    while ((rpt = hu_data_get_send_pack()) != NULL)/*send realtm data*/
    {
        rpt->trys = 0;
   		if((rpt->cmd == 0x20)||(rpt->cmd == 0x21)||(rpt->cmd == 0x22)||(rpt->cmd == 0x2b)||(rpt->cmd == 0x2c))
   	//	if(rpt->cmd == 0x26)
     	  	log_i(LOG_TSPHU,"TSPHU check send pack rpt->data[0] =%d,rpt->data[1] =%d ,rpt->data[2] =%d,rpt->len = %d,rpt->cmd=%X",rpt->data[0],rpt->data[1],rpt->data[2],rpt->len,rpt->cmd);

		

		memcpy(pack.dat, rpt->data, rpt->len);
		pack.cmd = rpt->cmd;
		pack.len_m = rpt->len >> 8;
		pack.len = rpt->len;
        ret = hu_do_send(state, &pack, rpt);
		if(ret < 0)
		{
		// hu_reset(state);
		   *fp = -1;
		   return -1;
		}
    }

	#if 1

	//发送周期数据
	for (func = hu_func_tbl; func < ARRAY_LMT(hu_func_tbl); func++)
	{
        if (func->msg_proc != NULL)
        {
			int send = 0;
			switch (func->dwtype)
            {
                case HU_CMD_TYPE_PERIOD:
                    {
						send = (tm_get_time() - func->sendtm >= func->period - 100) ? 1 : 0;  //send =1 开始周期上报
						if(send == 1)
						{
							func->msg_proc(EVENT_SENDDATA,hu_get_event_id(),NULL,state,fp);
							func->sendtm = tm_get_time();
						}
							
                	}
                    break;
			 #if 0
               case HU_CMD_TYPE__CONDITION_PERIOD:
			   	    {
						
						if(fota_ecu_upgradeing_flag == 1)
						{
						    send = (tm_get_time() - func->sendtm >= func->period) ? 1 : 0;  //send =1 开始周期上报
						    if(send == 1)
						    {
						        fota_info("fota period send progress 2s");
							    func->msg_proc(EVENT_SENDDATA,hu_get_event_id(),NULL,NULL,fp);
							    func->sendtm = tm_get_time();
						    }
						}
							
                	}
			   	break;
			#endif
                default:
                    break;
            }
        }
	}
	#endif
	
	return ret;
	
}

//处理超时重发指令
static int hu_check_wait(hu_stat_t *state,int *fp)
{
    hu_data_t *rpt;
    hu_pack_t pack;
	int ret = 0;
	
    if ((rpt = hu_data_get_first_pack(&hu_trans_lst)) != NULL)//如果超时了就进行重发处理
    {
        if (tm_get_time() > rpt->time )
        {
            log_e(LOG_TSPHU, "communication timeout with CMD(0x%02x)", rpt->cmd);
            if (++rpt->trys > HU_MAX_RETRY)		//重发次数超过3次
            {
                log_e(LOG_TSPHU, "reach the maximum retry times, reset protocol");
                rpt->trys = 0;
          // 		*fp = -1;
         //		hu_reset(state);
                return -1;
            }
            else									//重发超时的报文
            {
				log_e(LOG_TSPHU, "retry [%d]", rpt->trys);
				memcpy(pack.dat, rpt->data, rpt->len);
				memcpy(&pack.cmd, &rpt->cmd, sizeof(rpt->cmd));
				pack.len_m = rpt->len >> 8;
				pack.len = rpt->len;
                ret = hu_do_send(state, &pack, rpt);
				if(ret < 0)
				{
				//	hu_reset(state);
					*fp = -1;
				}
            }
        }
        else 
        {
            hu_data_put_send(rpt);		//如果没超时放回发送链表中
        }
        
    }
	
	return ret;


}

static int hu_nm_callback(NET_TYPE type, NM_STATE_MSG nmmsg)
{
    TCOM_MSG_HEADER msg;
    int network;

    if (NM_PUBLIC_NET != type)
    {
        return 0;
    }

    switch (nmmsg)
    {
        case NM_REG_MSG_CONNECTED:
            network = 1;
            break;

        case NM_REG_MSG_DISCONNECTED:
            network = 0;
            break;

        default:
            return -1;
    }

    msg.msgid    = TSP_MSG_NETSTAT_TO_HU;
    msg.sender   = MPU_MID_TSPHU;
    msg.receiver = MPU_MID_TSPHU;
    msg.msglen   = sizeof(network);

    return tcom_send_msg(&msg, &network);
}

#if 0
extern int fota_upg_cb(int evt, int par);
extern int fota_request_low_precondition(const char *fzip, int (*cb)(int, int));

static unsigned char fota_report_bar_cnt = 1 ;
extern int fota_ic_upgrade_status_get(void);
int fota_can_cansend_ic(unsigned char *can_data, unsigned int times,int val);
extern FOTA_PRECONDITION_INFO fota_precondition_info[8];
// extern FOTA_STATUS_CAN fota_status_can_manager;
extern unsigned char fota_precondition_cnt;
extern volatile unsigned char g_ota_precondition[10];
extern int ecu_percent;//发送进度
extern int ecu_load_size;//ECU下载进度
extern int get_hmi_rsp;//hmi响应标志
extern void task_file_delete(void);

char *fota_hmist_str[] = {
    "NULL",
    "IDLE",
	"REQ",
    "REQ_WAIT_RSP",
	"REQ_ACK",
	"REQ_NACK",
	"REQ_TIMEOUT",
	"PRECONDITON_CHECK",
    "PRECONDITON_CHECK_SUCCESS",
	"PRECONDITON_CHECK_FAIL",
	"PRECONDITON_CHECK_AGAIN",
	"UPGRADE_START",
	"UPGRADE_SUCCESS",
	"ROLLBACK_SUCCESS",
	"ROLLBACK_FAIL",
	"QUERY_FEEDBACK",
	"UPGRADE_FAILED_END",
};

extern int cgw_percent;
extern int cgw_upg_time;
extern int total_upgtime;

static int hmi_send_cgw_prog_flag = 0;
static int hmi_install_cgw_flag = 0;
void hmi_install_cgw_flag_set(int flag)
{
	hmi_install_cgw_flag = flag;
	hmi_send_cgw_prog_flag = flag ? 3 : 0;
}

unsigned char hmi_priority_checkover=0;
static unsigned char  last_fota_status_can_manager = 0;
void fota_hmi_can_st_last_reset(void)
{
    last_fota_status_can_manager = FOTA_STATUS_IDLE;
}

void hu_fota_start_upgrade(void)
{
	fota_info("123");
	fota_request_low_precondition(FOTA_REQ_FILE, fota_upg_cb);
}

void task_finish_report(void)
{
	fota_upgst_rpt_task_end();
	fota_info("task finish report!");
}

int fota_can_manager_send(void)
{
   unsigned char data[8]={0xff};
   int  fota_upg_percent = 0;
   unsigned char i = 0,j = 0;
	int Timescale = 0;
	{
		static uint64_t tick = 0;
		if (last_fota_status_can_manager != fota_status_can_manager)
		{
			tick = tm_get_time();
			fota_info("fota_status_can_manager %s --> %s", fota_hmist_str[last_fota_status_can_manager], fota_hmist_str[fota_status_can_manager]);
		}

		if (tm_get_systick() >= tick + 5000 && fota_upg_task_taskst_get())
		{
			tick = tm_get_time();
			fota_info("fota_status_can_manager:%s", fota_hmist_str[fota_status_can_manager]);
		}
	}

	switch(fota_status_can_manager)
	{
        case FOTA_STATUS_IDLE:
			if (hmi_priority_checkover == 1)
			{
	           if(last_fota_status_can_manager != FOTA_STATUS_IDLE)
				{
				    data[0] = 0xFE;data[1] = 0xFF;data[2] = 0xFF;data[3] = 0xFF;
				    data[4] = 0xFF;data[5] = 0xFF;data[6] = 0xFF;data[7] = 0xFF;
	                fota_can_cansend_ic(data,1,200);	
				}
	            last_fota_status_can_manager = FOTA_STATUS_IDLE;
		 	}
        break;
        case FOTA_STATUS_REQ:
			get_hmi_rsp = 0;
			wait_hmi_flag = 1;
			statr_send_hmi = tm_get_time();
		    if(last_fota_status_can_manager != FOTA_STATUS_REQ)
			{
				fota_info("FOTA_STATUS_REQ send start, cgw_upg_time:%d, hmi_type:%d", cgw_upg_time, hmi_type);
				fota_info("cgw_upg_time:%d, cgw_percent:%d", cgw_upg_time, cgw_percent);
				data[0] = 0xFF;data[1] = 0xFF;data[2] = 0xFF;data[3] = 0xFF&hmi_type;
			    data[4] = 0xFF;data[5] = 0xFF;data[6] = 0xFF;data[7] = 0xFF;
                fota_can_cansend_ic(data,1,200);
#if 0
				if(cgw_upg_time && cgw_percent)
				{
					Timescale = (cgw_upg_time*60)/cgw_percent;
					data[0] = 0xFF;data[1] = 0xFF;data[2] = 0xFF;data[3] = 0xFF&hmi_type;
			    	data[4] = 0x03|(cgw_upg_time<<2);data[5] = 0xFF;data[6] = 0xFF&Timescale;data[7] = 0xFF;
					fota_can_cansend_ic(data,1,200);
					fota_info("Timescale:%d", Timescale);
				}
				else
				{
					data[0] = 0xFF;data[1] = 0xFF;data[2] = 0xFF;data[3] = 0xFF&hmi_type;
			    	data[4] = 0xFF;data[5] = 0xFF;data[6] = 0xFF;data[7] = 0xFF;
					fota_can_cansend_ic(data,1,200);
				}
#endif
				fota_status_can_manager = FOTA_STATUS_REQ_WAIT_RSP;
				fota_info("FOTA_STATUS_REQ send   end, cgw_upg_time:%d", cgw_upg_time);
			}
	        last_fota_status_can_manager = FOTA_STATUS_REQ;
        break;
		case FOTA_STATUS_REQ_WAIT_RSP:
			fota_info("wait hmi rsp! flag %d",wait_hmi_flag);
			if(get_hmi_rsp != 1)
			{
				data[0] = 0xFF;data[1] = 0xFF;data[2] = 0xFF;data[3] = 0xFF&hmi_type;
			    data[4] = 0xFF;data[5] = 0xFF;data[6] = 0xFF;data[7] = 0xFF;
                fota_can_cansend_ic(data,1,200);
				fota_info("cgw_upg_time:%d, cgw_percent:%d", cgw_upg_time, cgw_percent);
#if 0
				if(cgw_upg_time && cgw_percent)
				{
					Timescale = (cgw_upg_time*60)/cgw_percent;
					data[0] = 0xFF;data[1] = 0xFF;data[2] = 0xFF;data[3] = 0xFF&hmi_type;
			    	data[4] = 0x03|(cgw_upg_time<<2);data[5] = 0xFF;data[6] = 0xFF&Timescale;data[7] = 0xFF;
					fota_can_cansend_ic(data,1,200);
					fota_info("Timescale:%d", Timescale);
				}
				else
				{
					data[0] = 0xFF;data[1] = 0xFF;data[2] = 0xFF;data[3] = 0xFF&hmi_type;
			    	data[4] = 0xFF;data[5] = 0xFF;data[6] = 0xFF;data[7] = 0xFF;
					fota_can_cansend_ic(data,1,200);
				}
#endif
				fota_info("get hmi rsp flag %d",get_hmi_rsp);
			}
		 	if(last_fota_status_can_manager != FOTA_STATUS_REQ_WAIT_RSP)
	    	{
               ;
			}
	        last_fota_status_can_manager = FOTA_STATUS_REQ_WAIT_RSP;
		break;
        case FOTA_STATUS_REQ_ACK:
            if(last_fota_status_can_manager != FOTA_STATUS_REQ_ACK)
            {
            	fota_info("start predection check!");
		        hu_fota_start_upgrade();
            }
	        last_fota_status_can_manager = FOTA_STATUS_REQ_ACK;
        break;
        case FOTA_STATUS_REQ_NACK:
		    if(last_fota_status_can_manager != FOTA_STATUS_REQ_NACK)
		    {
				fota_status_can_manager = FOTA_STATUS_IDLE;	
			}
	        last_fota_status_can_manager = FOTA_STATUS_REQ_NACK;
        break;
        case FOTA_STATUS_REQ_TIMEOUT:
		    if(last_fota_status_can_manager != FOTA_STATUS_REQ_TIMEOUT)
            {
               // fota_info("user option timeout,so go to idle\r\n");
				fota_status_can_manager = FOTA_STATUS_IDLE;
            }
	        last_fota_status_can_manager = FOTA_STATUS_REQ_TIMEOUT;
        break;
        case FOTA_STATUS_PRECONDITON_CHECK:
		    if(last_fota_status_can_manager != FOTA_STATUS_PRECONDITON_CHECK)
            {
               ;
			}
	        last_fota_status_can_manager = FOTA_STATUS_PRECONDITON_CHECK;
        break;
        case FOTA_STATUS_PRECONDITON_CHECK_SUCCESS:
		    if(last_fota_status_can_manager != FOTA_STATUS_PRECONDITON_CHECK_SUCCESS)
			{
				for (j = 0; j < 3; j++)
				{
				    data[0] = 0xFE;data[1] = 0x55;data[2] = 0x5F;data[3] = 0xFF&hmi_type;
				    data[4] = 0xFD;data[5] = 0xFF;data[6] = 0xFF;data[7] = 0xFF;
					sleep(1);
	                fota_can_cansend_ic(data,1,200);
				}
				sleep(1);
				ecu_percent = 0;
				ecu_load_size = 0;
				fota_upg_prog_reset();
	            fota_request(FOTA_REQ_FILE, fota_upg_cb);
				fota_status_can_manager = FOTA_STATUS_UPGRADE_START;
				// fota_upgst_rpt_upg_ecu_start();
			}
	        last_fota_status_can_manager = FOTA_STATUS_PRECONDITON_CHECK_SUCCESS;
        break;
        case FOTA_STATUS_PRECONDITON_CHECK_FAIL:
			data[0] = 0xFE;
			data[1] = 0x55;//gear ok(02) | car speed ok(01) | IG ON ok(07) | cond ok
			data[2] = 0x5F;//engine ok(06) | handbrake ok(05) | charge not available(04) | high vol not available(03)
			data[3] = 0xFF&hmi_type;
			data[4] = 0xFD;//bat vol ok(08)
			data[5] = 0xFF;
			data[6] = 0xFF;
			data[7] = 0xFF;		 	
				    
		    if(last_fota_status_can_manager != FOTA_STATUS_PRECONDITON_CHECK_FAIL)
			{
				if (g_ota_precondition[7] != 1)
				{
					data[1] = data[1] & 0xFC;
					data[1] = data[1] & 0xF3;
					fota_info("fota_precondition_cnt:%d, g_ota_precondition[7] not ok", fota_precondition_cnt);
				}
				if (g_ota_precondition[8] != 1)
				{
					data[1] = data[1] & 0xFC;
					data[4] = data[4] & 0xFC;
					fota_info("fota_precondition_cnt:%d, g_ota_precondition[8] not ok", fota_precondition_cnt);
				}
				for(i=0;i<fota_precondition_cnt;i++)
                {
                    if(g_ota_precondition[fota_precondition_info[i].u8Number] != 1)
                    {
					    data[1] = data[1] & 0xFC;
						fota_info("fota_precondition_cnt:%d, g_ota_precondition[%d] not ok", fota_precondition_cnt,
								  fota_precondition_info[i].u8Number);
						if(fota_precondition_info[i].u8Number == 1)
                        {
							//car speed
                            data[1] = data[1] & 0xCF;
                   		}
						else if(fota_precondition_info[i].u8Number == 2)
				   		{
							//P gear
                            data[1] = data[1] & 0x3F;
				   		}
						else if(fota_precondition_info[i].u8Number == 3)
						{
							//high volt
                            data[2] = data[2] & 0xFC;
		     	   		}
						else if(fota_precondition_info[i].u8Number == 4)
		    	   		{
							//charge
                            data[2] = data[2] & 0xF3;
						}
						else if(fota_precondition_info[i].u8Number == 5)
                   		{
							//handbrake
                            data[2] = data[2] & 0xCF;
						}
						else if(fota_precondition_info[i].u8Number == 6)
						{
							//Engine flameout
                            data[2] = data[2] & 0x3F;
                   		}
						else if(fota_precondition_info[i].u8Number == 7)
                   		{
							//IG ON
                            data[1] = data[1] & 0xF3;
                   		}
						else if(fota_precondition_info[i].u8Number == 8)
				   		{
							//Battery voltage
                            data[4] = data[4] & 0xFC;
						}
	                }
			    }
				for(j = 0;j < 3;j++)
				{
					sleep(1);
                	fota_can_cansend_ic(data,1,200);
				}
				fota_status_can_manager = FOTA_STATUS_PRECONDITON_CHECK;	
			}
	        last_fota_status_can_manager = FOTA_STATUS_PRECONDITON_CHECK_FAIL;
        break;
		case FOTA_STATUS_PRECONDITON_CHECK_AGAIN:
            if(last_fota_status_can_manager != FOTA_STATUS_PRECONDITON_CHECK_AGAIN)
			{
				hu_fota_start_upgrade();
		    }
            last_fota_status_can_manager = FOTA_STATUS_PRECONDITON_CHECK_AGAIN;
		break;
        case FOTA_STATUS_UPGRADE_START:
		 	#if 1
			//if((fota_report_bar_cnt-1) % 1 == 0)
			if(!hmi_install_cgw_flag)
			{
			    fota_upg_percent = fota_upg_prog();
				if((fota_upg_percent>100)||(fota_upg_percent<0))
				{
                    fota_upg_percent = 100;
	    		}
				fota_upgst_set_prog(ecu_percent, fota_upg_percent);
				fota_info("total pragrass = %d, total_upgtime = %d", fota_upg_percent, total_upgtime);
			    fota_info("ecu_percent = %d",ecu_percent);
			    data[0] = fota_upg_percent<<1;data[1] = 0xFF;data[2] = 0xFF;data[3] = 0xFB&hmi_type;
			    data[4] = 0xFF;data[5] = 0xFF;data[6] = 0xFF;data[7] = total_upgtime;
                fota_can_cansend_ic(data,1,200);
				fota_report_bar_cnt = 1;
			}
			else
			{
				if (hmi_send_cgw_prog_flag)
				{
					int i;
					fota_info("total_upgtime:%d cgw_upg_time:%d, cgw_percent:%d", total_upgtime, cgw_upg_time, cgw_percent);
					if (cgw_upg_time && cgw_percent)
					{
						fota_upg_percent = fota_upg_prog();
						if ((fota_upg_percent > 100) || (fota_upg_percent < 0))
						{
							fota_upg_percent = 100;
						}
						Timescale = (cgw_upg_time * 60) / cgw_percent;
						data[0] = fota_upg_percent << 1;
						data[1] = 0xFF;
						data[2] = 0xFF;
						data[3] = 0xFF & hmi_type;
						data[4] = 0x03 | ((cgw_upg_time * 2) << 2);
						data[5] = 0xF0 | (Timescale >> 8);
						data[6] = 0xFF & Timescale;
						data[7] = total_upgtime;
						fota_info("Timescale:%d", Timescale);
						for (i = 0; i < 3; i++)
						{
							sleep(1);
							fota_can_cansend_ic(data, 1, 200);
						}
					}
					hmi_send_cgw_prog_flag = 0;
				}
			}
			//fota_report_bar_cnt++;
#endif
	        last_fota_status_can_manager = FOTA_STATUS_UPGRADE_START;
        break;
        case FOTA_STATUS_UPGRADE_SUCCESS:
			if(last_fota_status_can_manager != FOTA_STATUS_UPGRADE_SUCCESS)
			{
			    data[0] = 0xFE;data[1] = 0xFF;data[2] = 0xFF;data[3] = 0xF9&hmi_type;
			    data[4] = 0xFF;data[5] = 0xFF;data[6] = 0xFF;data[7] = 0xFF;
                fota_can_cansend_ic(data,3,200);			
			}
		  	sleep(1);
		  	fota_info("upg sucess report!");
		    last_fota_status_can_manager = FOTA_STATUS_UPGRADE_SUCCESS;
		  	fota_upgst_rpt_upg_suc();
			fota_info("upg sucess report! 1");
			task_finish_report();
			task_file_delete();
			fota_status_can_manager = FOTA_STATUS_IDLE;
        break;
        case FOTA_STATUS_UPGRADE_FAILED_END:
			if(last_fota_status_can_manager != FOTA_STATUS_UPGRADE_FAILED_END)
			{
			    data[0] = 0xFE;data[1] = 0xFF;data[2] = 0xFF;data[3] = 0xF9&hmi_type;
			    data[4] = 0xFF;data[5] = 0xFF;data[6] = 0xFF;data[7] = 0xFF;
                fota_can_cansend_ic(data,3,200);			
			}
		  	sleep(1);
		  	fota_info("upg failed report!");
			fota_upgst_rpt_upg_fail();
		    last_fota_status_can_manager = FOTA_STATUS_UPGRADE_FAILED_END;
			fota_info("upg failed report! 1");
			//The ECU that does not support rollback fails to be upgraded.
        	//In this case, the task cannot be finished and a major loop needs to be executed.
			fota_upg_task_upgcnt_add(1);
			fota_info("the roll back flag :%d", fota_upg_task_upgcnt_get());
			if (fota_upg_task_upgcnt_get() >= 4)
			{
				task_finish_report();
				task_file_delete();
			}
			fota_status_can_manager = FOTA_STATUS_IDLE;
        break;
        case FOTA_STATUS_ROLLBACK_SUCCESS:
			if(last_fota_status_can_manager != FOTA_STATUS_ROLLBACK_SUCCESS)
			{
			    data[0] = 0xFE;data[1] = 0xFF;data[2] = 0xFF;data[3] = 0xFA;
			    data[4] = 0xFF;data[5] = 0xFF;data[6] = 0xFF;data[7] = 0xFF;
                fota_can_cansend_ic(data,0,200);
			}
		  	sleep(1);
		  	fota_info("roll back sucess report!");
		    last_fota_status_can_manager = FOTA_STATUS_ROLLBACK_SUCCESS;
			fota_upgst_rpt_roll_suc();
			fota_info("roll back sucess report! 1");
			task_finish_report();
			task_file_delete();
			fota_status_can_manager = FOTA_STATUS_IDLE;
        break;
        case FOTA_STATUS_ROLLBACK_FAIL:
			if(last_fota_status_can_manager != FOTA_STATUS_ROLLBACK_FAIL)
			{
			    data[0] = 0xFE;data[1] = 0xFF;data[2] = 0xFF;data[3] = 0xF8;
			    data[4] = 0xFF;data[5] = 0xFF;data[6] = 0xFF;data[7] = 0xFF;
                fota_can_cansend_ic(data,0,200);
			}
		    sleep(1);
		  	fota_info("roll back fail report!");
			last_fota_status_can_manager = FOTA_STATUS_ROLLBACK_FAIL;
			fota_upgst_rpt_upg_fail();
			fota_info("roll back fail report! 1");
			fota_upg_task_upgcnt_add(1);
			fota_info("the roll back flag :%d", fota_upg_task_upgcnt_get());
			if (fota_upg_task_upgcnt_get() >= 4)
			{
				task_finish_report();
				task_file_delete();
			}
			fota_status_can_manager = FOTA_STATUS_IDLE;
        break;
		case FOTA_STATUS_QUERY_FEEDBACK:
		{
		 	if(last_fota_status_can_manager != FOTA_STATUS_QUERY_FEEDBACK)
		 	{
				if (file_exists(FOTA_REQ_FILE)) // exist task
				{
					data[0] = 0xFF;data[1] = 0xFF;data[2] = 0xFF;data[3] = 0xEF&hmi_type;
					data[4] = 0xFF;data[5] = 0xFF;data[6] = 0xFF;data[7] = 0xFF;
					fota_can_cansend_ic(data,0,200);
					fota_status_can_manager = FOTA_STATUS_REQ_WAIT_RSP;
				}
				else // no task
				{
					data[0] = 0xFE;data[1] = 0xFF;data[2] = 0xFF;data[3] = 0xE7&hmi_type;
					data[4] = 0xFF;data[5] = 0xFF;data[6] = 0xFF;data[7] = 0xFF;
					fota_can_cansend_ic(data,0,200);
					fota_status_can_manager = FOTA_STATUS_IDLE;
				}
		 	}
			last_fota_status_can_manager = FOTA_STATUS_QUERY_FEEDBACK;
		}
		break;
	}
	return 0;
}
#endif

static void *hu_main(void)
{
	int tcomfd;
    hu_stat_t state;
	int max_fd;
	fd_set read_set;
	struct timeval timeout;
	short i = 0,ret;
    struct sockaddr_in cli_addr;
    int new_conn_fd = -1;
	int tcp_fd;
	int res = 0;


    log_o(LOG_TSPHU, "TSP HU thread running");
    prctl(PR_SET_NAME, "TSP HU");
//	timeout.tv_sec = 0;
//	timeout.tv_usec = 200000;

    if ((tcomfd = tcom_get_read_fd(MPU_MID_TSPHU)) < 0)
    {
        log_e(LOG_TSPHU, "get tcom pipe fail, thread exit");
        return NULL;
    }

	FD_ZERO(&read_set);
    memset(&cli_addr, 0, sizeof(cli_addr));
	memset(&state,0,sizeof(state));
	
	#if 1
    if ((state.socket = sock_create("TSP HU", SOCK_TYPE_TCP)) < 0)
    {
        log_e(LOG_TSPHU, "create socket fail, thread exit");
        return NULL;
    }

	#endif

	
    for (i = 0; i < MAX_HU_NUM; i++)
    {
        hu_clients[i].fd = -1;
    }
	
	tcp_fd = tbox_hu_create_tcp_socket(state.socket,MAX_HU_NUM,HU_SERVER_PORT);

	if (tcp_fd < 0)
	{
		sock_close_ext(state.socket);

		log_e(LOG_TSPHU,"tbox_hu_create_tcp_socket failed!!!");

		tm_start(recreate_timer, RECREATE_INTERVAL, TIMER_TIMEOUT_REL_ONCE);

		//return NULL;
	}
	
	
	while (1)
    {
		TCOM_MSG_HEADER msg;
		hu_msg_t msgdata;
		FD_ZERO(&read_set);
        FD_SET(tcomfd, &read_set);

		timeout.tv_sec = 0;
		timeout.tv_usec = 200000;
		
		memset(&msgdata,0,sizeof(msgdata));
		memset(&msg,0,sizeof(msg));

        if( tcp_fd > 0 )
        {
            FD_SET(tcp_fd, &read_set);
        }

        max_fd = tcomfd > tcp_fd ? tcomfd : tcp_fd;

        for (i = 0; i < MAX_HU_NUM; i++)
        {
            if (hu_clients[i].fd <= 0)		//客户端断开连接之后监听套接字不能加入到read_set中;
            {
                continue;
            }

            FD_SET(hu_clients[i].fd, &read_set);

            if (max_fd < hu_clients[i].fd)
            {
                max_fd = hu_clients[i].fd;
            }

//            log_i(LOG_TSPHU, "client_fd[%d]=%d", i, hu_clients[i].fd);
        }


//		log_e(LOG_TSPHU, "max_fd111 =%d", max_fd);

        /* monitor the incoming data */
        ret = select(max_fd + 1, &read_set, NULL, NULL, &timeout);

        /* the file deccriptor is readable */
        if (ret > 0)
        {
			if(FD_ISSET(tcomfd, &read_set))
            {
                ret = tcom_recv_msg(MPU_MID_TSPHU, &msg, (unsigned char *)&msgdata);

				if (ret != 0)
                {
                    log_e(LOG_TSPHU, "tcom_recv_msg failed,ret:0x%08x", ret);
                    continue;
                }

				switch (msg.msgid)
        		{	
        			case MPU_MID_MID_PWDG:
						 pwdg_feed(MPU_MID_TSPHU);
						 break;
					
					case TIMER_HU_RECREATE:
						 tcp_fd = hu_timer_msg_proc(state.socket);
						 break;
					
					case TSP_MSG_NETSTAT_TO_HU:
						{
							log_i(LOG_TSPHU, "get NETWORK message: %d", msgdata.network);

			                if (state.network != msgdata.network)
			                {
			                    state.network = msgdata.network;
			                }													
						}
						break;

					case TSP_MSG_XCALL_TO_HUXCALL:
						{
							log_i(LOG_TSPHU, "get TSP_XCALL message: %d", msgdata.xcall_type);
							hu_xcall_handle_msg_from_tsp(msgdata.xcall_type);
						}
						break;

					case TSP_MSG_CALLSTART_TO_HU:
						{
							log_e(LOG_TSPHU, "get TSP_XCALL message: %d", msgdata.xcall_type);
							hu_xcall_handle_callstart_from_tsp(msgdata.xcall_type);
						}
						break;
					case HU_MSG_TIMER_EVENT:
					    { 
//							fota_can_manager_send();
					    }
						break;
				#if 0	
					case TSP_MSG_OTA_TO_HU:
						{
							log_i(LOG_TSPHU, "get TSP_OTA message: %d", msgdata.ota_msg.ota_type);
							hu_ota_handle_msg_from_tsp(msgdata.ota_msg.ota_type,msgdata.ota_msg.ecu_no);
						}
						break;
				#endif	
		            default:
		                break;
							
				}
            }

            if (FD_ISSET(tcp_fd, &read_set))
            {
                socklen_t len = sizeof(cli_addr);

                new_conn_fd = accept(tcp_fd, (struct sockaddr *)&cli_addr, &len);
                
//                log_o(LOG_TSPHU, "new client comes ,fd = %d", new_conn_fd);

                if (new_conn_fd < 0)
                {
                    log_e(LOG_TSPHU, "socket accept failed!!!");
                    continue;
                }
                else
                {
                    for (i = 0; i < MAX_HU_NUM; i++)
                    {
                        if (hu_clients[i].fd == -1)
                        {
                            hu_clients[i].fd = new_conn_fd;
                            hu_clients[i].addr = cli_addr;
                            hu_clients[i].lasthearttime = tm_get_time();
							state.hbtime = tm_get_time();
                            log_o(LOG_TSPHU, "add client_fd[%d] = %d", i, hu_clients[i].fd);
                            break;
                        }
                    }

                    if (i >= MAX_HU_NUM)
                    {
                        close(new_conn_fd);
                    }
                }
            }
            
            for (i = 0; i < MAX_HU_NUM; i++)
            {
             //   int num = 0;

                if (-1 == hu_clients[i].fd)
                {
                    continue;
                }

			   #if 1
				//如果心跳超时6s
			    if (state.hbtime && tm_get_time() - state.hbtime >= 6000)
			    {
			        log_e(LOG_TSPHU, "heart beat timeout");
				//	state.hbtime = 0;
				//	hu_data_init_list();
				//	close(hu_clients[i].fd);

					if (hu_clients[i].fd != -1)
                    {
                    	hu_clients[i].fd = -1;					
                		hu_reset(&state);	
					}
			    }
			   #endif
					
			   
                if (FD_ISSET(hu_clients[0].fd, &read_set))		//(客户端发数据和客户端主动断开之后都会进入，客户端不发送数据就不会进入)
                {
//                    log_e(LOG_TSPHU, "start read Client(%d) :%d\n", i, hu_clients[i].fd);
					
					tbox_hu_finish_socket(state.socket,hu_clients[0].fd);
					
					do	
					{
					    res =hu_check_recv(&state,&hu_clients[0].fd);						
					}
					while(res > 0);

					
					if(hu_clients[0].fd == -1)
						 continue ;
                }
            }
            i = 0;

        }
        else if (0 == ret)   /* timeout */
        {
            //continue;   /* continue to monitor the incomging data */
        }
        else
        {
            if (EINTR == errno)  /* interrupted by signal */
            {
                continue;
            }

            log_e(LOG_TSPHU, "hu_main exit, error:%s", strerror(errno));
            break;  /* thread exit abnormally */
        }
		if(hu_clients[0].fd > 0)  //轮询任务：信号强度、电话状态、绑车激活、远程诊断、(建立连接之后即执行)
		{
	//		log_e(LOG_TSPHU, "start read Client BBBBBBB (%d) :%d\n", i, hu_clients[i].fd);
	
			//检测硬线信号	
			hu_xcall_trigger();

			 tbox_hu_finish_socket(state.socket,hu_clients[0].fd);
			 res =hu_handle_recv(&state,&hu_clients[0].fd) ||
	              hu_check_wait(&state,&hu_clients[0].fd)  ||
	              hu_check_send(&state,&hu_clients[0].fd);
			  
			// usleep(200000);
				
		}
	//fota_off_on_trigger();
    }


    return NULL;
}


int hu_init(int phase)
{
    int ret = 0;
	ret |=hu_data_init(phase);
	ret |=hu_xcall_init(phase);
   // ret |=hu_fota_init(phase);
    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
			{
				hu_data_init_list();
				ret = tm_create(TIMER_REL, HU_MSG_TIMER_EVENT, MPU_MID_TSPHU, &hu_check_timer);
			    if (ret != 0)
	            {
	                log_e(LOG_TSPHU, "create OTA timer TIMER_HU_RECREATE failed ret=0x%08x", ret);
	                return ret;
	            }
			    ret = tm_create(TIMER_REL, TIMER_HU_RECREATE, MPU_MID_TSPHU, &recreate_timer);

	            if (ret != 0)
	            {
	                log_e(LOG_TSPHU, "create timer TIMER_HU_RECREATE failed ret=0x%08x", ret);
	                return ret;
	            }
				tm_start(hu_check_timer, HU_CHECK_INTERVAL, TIMER_TIMEOUT_REL_PERIOD);

				ret |= nm_register_status_changed(hu_nm_callback);
        	}
            break;
    }

    return ret;
}

int hu_run(void)
{
    int ret = 0;
    pthread_t tid;
    pthread_attr_t ta;

    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);

    ret = pthread_create(&tid, &ta, (void *)hu_main, NULL);

    if (ret != 0)
    {
        log_e(LOG_TSPHU, "create thread fail: %s", strerror(errno));
        return ret;
    }

    return 0;
}
