#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/times.h>
#include "com_app_def.h"
#include "init.h"
#include "log.h"
#include "timer.h"
#include "tcom_api.h"
#include "nm_api.h"
#include "sock_api.h"
#include "dev_api.h"
#include "at.h"
#include "at_api.h"
#include "shell_api.h"
#include "hu.h"
#include "fault_sync.h"
#include "assist.h"
#include "cfg_api.h"
static pthread_mutex_t call_mtx;


#define CALL_LOCK()          pthread_mutex_lock(&call_mtx)
#define CALL_UNLOCK()        pthread_mutex_unlock(&call_mtx)

#define SOSBTN_PRESS_TIME	 3*1000

static int hu_func_proc_20h(int event,int evt_id,hu_pack_t *pack,void *para,int *fp);
static int hu_func_proc_21h(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_22h(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_2bh(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_2ch(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);



//call类型
typedef enum
{
	HU_XCALL_TYPE_NONE,
	HU_XCALL_TYPE_ICALL,
    HU_XCALL_TYPE_BCALL,
    HU_XCALL_TYPE_ECALL,
    HU_XCALL_TYPE_SOSCALL,
    HU_XCALL_TYPE_OTHERCALL,   
} HU_XCALL_TYPE;


//通话请求类型
typedef enum					
{
	HU_XCALL_SERV_IDLE,			//空闲
	HU_XCALL_SERV_HANGUP,		//挂断
    HU_XCALL_SERV_DIAL,			//拨号
    HU_XCALL_SERV_CONNECT,		//接通,指的是外部呼入
} HU_XCALL_REQ;

//通话行为 call action
typedef enum					
{
	HU_XCALL_ACTION_NONE,	
	HU_XCALL_ACTION_COMING,		//指的是外部呼入
    HU_XCALL_ACTION_OUTING,		//指的是打电话出去
} HU_XCALL_ACTION;



//实际通话状态
typedef enum
{
//	COMM_STATE_HANGING, 			//挂断
	COMM_STATE_IDLE,				//空闲
	COMM_STATE_ONLINE,				//正在通话中	
	COMM_STATE_INCOMING,			//电话呼入
    COMM_STATE_OUTGOING,			//电话呼出 
} COMM_STATE;


static unsigned comm_stat = COMM_STATE_IDLE;		    //实际通话的状态
static unsigned calling_type = HU_XCALL_TYPE_NONE;		//正在执行的xcall的类型 icall    bcall ecall		(如果有bcall来电呼入的话，calling_type值不变，因为tbox还没接通)
//static unsigned call_request = HU_XCALL_SERV_IDLE;	    //通话请求类型
static unsigned call_action = HU_XCALL_ACTION_NONE;		//call行为 呼入/呼出
//static unsigned precall_type = HU_XCALL_TYPE_NONE;		//准备想执行的xcall的类型 icall    bcall ecall	

static int tsp_handup_flag = 0;

char     call_num[6][32] =
{
    "",
    "",
    "",
    "",
};

/*
int hu_send_xcall_trigger_to_tsp(unsigned int type)
{

	TCOM_MSG_HEADER msg;

    msg.msgid    = HU_MSG_XCALL_TO_TSP;
    msg.sender   = MPU_MID_TSPHU;
    msg.receiver = MPU_MID_FTTSP;
    msg.msglen   = sizeof(int);

    tcom_send_msg(&msg,&type);

    return 0;
}
*/

/* AT_call.status:
 <stat>  State of the call
 0    Active					
 1    Held						保持
 2    Dialing  (MO call)		拨号
 3    Alerting (MO call)		拨号
 4    Incoming (MT call)		来电
 5    Waiting  (MT call)		来电等待
 6    No call					空闲
 7    RING						(响铃)
 */
 //实际通话的状态
int get_call_real_status(void)
{
    int status;
    int temp = at_get_call_status();

    /* incoming call 来电*/
    if ((temp == 4) || (temp == 5))
    {
        status = COMM_STATE_INCOMING;
		comm_stat = COMM_STATE_INCOMING;
    }
    /* outgoing call 呼出*/
    else if ((temp == 2) || (temp == 3))
    {
        status = COMM_STATE_OUTGOING;
		comm_stat = COMM_STATE_OUTGOING;
    }
    /* on line 正在通话中*/
    else if ((temp == 0) || (temp == 1))
    {
        status = COMM_STATE_ONLINE;
		comm_stat = COMM_STATE_ONLINE;
    }
    /* idle 空间*/
    else if ((temp == 6) || (temp == 7))
    {
        status = COMM_STATE_IDLE;
		comm_stat = COMM_STATE_IDLE;
	//	calling_type = HU_XCALL_TYPE_NONE;
    }
    else
    {
        status = COMM_STATE_IDLE;
		comm_stat = COMM_STATE_IDLE;
	//	calling_type = HU_XCALL_TYPE_NONE;
    }
//	log_i(LOG_TSPHU,"comm_stat = %d,temp = %d,calling_type = %d",comm_stat,temp,calling_type);

    return status;
}

static int hu_xcall_do_service(int type,int request)
{
	int ret = 0;
	
	comm_stat = get_call_real_status();
	
	if (request == HU_XCALL_SERV_HANGUP)
    {
        switch (type)
        {
            case HU_XCALL_TYPE_ICALL:
            {
				if((comm_stat == COMM_STATE_ONLINE)||((comm_stat == COMM_STATE_OUTGOING)))
				{
					if(calling_type == HU_XCALL_TYPE_ICALL)
					{
						log_e(LOG_TSPHU,"now is icall busy,hangup icall");
						at_hang_call();
						calling_type = HU_XCALL_TYPE_NONE;
					}
					else
						ret = -1;
				}
				else if(comm_stat == COMM_STATE_INCOMING)
				{
					if((calling_type == HU_XCALL_TYPE_BCALL)||(calling_type == HU_XCALL_TYPE_OTHERCALL))				//这里不用处理，没用
					{
						log_e(LOG_TSPHU,"now is bcall/other busy,ignore bcall/other");
					}
					else
					{
						log_e(LOG_TSPHU,",hangup icall");
						at_hang_call();
						calling_type = HU_XCALL_TYPE_NONE;
					}
				}
				else
				{
					calling_type = HU_XCALL_TYPE_NONE;
					ret = -1;
					log_e(LOG_TSPHU,"now comm_stat is free,no need handup");
				}		
			}
			break;
				
            case HU_XCALL_TYPE_BCALL:
            {
				if((comm_stat == COMM_STATE_ONLINE)||((comm_stat == COMM_STATE_OUTGOING)))
				{
					if(calling_type == HU_XCALL_TYPE_BCALL)
					{
						log_e(LOG_TSPHU,"now is bcall busy,hangup bcall");
						at_hang_call();
						calling_type = HU_XCALL_TYPE_NONE;
					}
					else
						ret = -1;
				}
				else if(comm_stat == COMM_STATE_INCOMING)
				{
					if((calling_type == HU_XCALL_TYPE_ICALL)||(calling_type == HU_XCALL_TYPE_OTHERCALL))
					{
						log_e(LOG_TSPHU,"now is icall/othercall busy,ignore icall/othercall");
					}
					else
					{
						log_e(LOG_TSPHU,",hangup bcall");
						at_hang_call();
						calling_type = HU_XCALL_TYPE_NONE;
					}
				}
				else
				{
					calling_type = HU_XCALL_TYPE_NONE;
					ret = -1;
					log_e(LOG_TSPHU,"now comm_stat is free,no need handup");
				}

			}
			break;	
			case HU_XCALL_TYPE_OTHERCALL:
            {
				if((comm_stat == COMM_STATE_ONLINE)||((comm_stat == COMM_STATE_OUTGOING)))
				{
					if(calling_type == HU_XCALL_TYPE_OTHERCALL)
					{
						log_e(LOG_TSPHU,"now is othercall busy,hangup icall");
						at_hang_call();
						calling_type = HU_XCALL_TYPE_NONE;
					}
					else
						ret = -1;
				}
				else if(comm_stat == COMM_STATE_INCOMING)
				{
					if((calling_type == HU_XCALL_TYPE_ICALL)||(calling_type == HU_XCALL_TYPE_BCALL))				//这里不用处理，没用
					{
						log_e(LOG_TSPHU,"now is icall/bcall busy,ignore icall/bcall");
					}
					else
					{
						log_e(LOG_TSPHU,",hangup icall");
						at_hang_call();
						calling_type = HU_XCALL_TYPE_NONE;
					}
				}
				else
				{
					calling_type = HU_XCALL_TYPE_NONE;
					ret = -1;
					log_e(LOG_TSPHU,"now comm_stat is free,no need handup");
				}		
			}
			break;
				
            case HU_XCALL_TYPE_ECALL:
			{
				if((comm_stat == COMM_STATE_ONLINE)||(comm_stat == COMM_STATE_INCOMING)||((comm_stat == COMM_STATE_OUTGOING)))
				{
					if((calling_type == HU_XCALL_TYPE_ECALL)||(calling_type == HU_XCALL_TYPE_SOSCALL))
					{
						log_e(LOG_TSPHU,"now is ecall/soscall busy,hangup ecall/soscall");
						at_hang_call();
						calling_type = HU_XCALL_TYPE_NONE;
					}
					else
						ret = -1;
				}
				else
				{
					calling_type = HU_XCALL_TYPE_NONE;
					log_e(LOG_TSPHU,"now comm_stat is free,no need handup");
					ret = -1;
				}

			}
			break;
			case HU_XCALL_TYPE_SOSCALL:
			{
				if((comm_stat == COMM_STATE_ONLINE)||(comm_stat == COMM_STATE_INCOMING)||((comm_stat == COMM_STATE_OUTGOING)))
				{
					if(calling_type == HU_XCALL_TYPE_SOSCALL)
					{
						log_e(LOG_TSPHU,"now is soscall busy,hangup soscall");
						at_hang_call();
						calling_type = HU_XCALL_TYPE_NONE;
					}
					else
						ret = -1;
				}
				else
				{
					calling_type = HU_XCALL_TYPE_NONE;
					log_e(LOG_TSPHU,"now comm_stat is free,no need handup");
					ret = -1;
				}

			}
			break;	
				
			default:
			break;
        }
    }
    else if (request == HU_XCALL_SERV_DIAL)			//拨号
    {
	   call_action = HU_XCALL_ACTION_OUTING;
	   switch (type)
        {
            case HU_XCALL_TYPE_ICALL:
            {
				if((comm_stat == COMM_STATE_ONLINE)||(comm_stat == COMM_STATE_INCOMING)||((comm_stat == COMM_STATE_OUTGOING)))
				{
					if((calling_type == HU_XCALL_TYPE_ECALL)||(calling_type == HU_XCALL_TYPE_SOSCALL))
					{
						log_e(LOG_TSPHU,"now is ecall busy,ignore icall");
					}
					else if((calling_type == HU_XCALL_TYPE_BCALL)||(calling_type == HU_XCALL_TYPE_OTHERCALL))
					{
						log_e(LOG_TSPHU,"now is bcall/othercall busy,notice hu");	//通知hu,不会走到这里来，应为bcall正在通话中的话，icall不会主动再次拨号触发
						ret = -1;
					}
					else if(calling_type == HU_XCALL_TYPE_NONE)
					{
						log_e(LOG_TSPHU,"now call is incoming ,ignore icall");
					}
				}
				else
				{
					at_make_call(call_num[HU_XCALL_TYPE_ICALL]);
					calling_type = HU_XCALL_TYPE_ICALL;
				}
				
			}
			break;
				
            case HU_XCALL_TYPE_BCALL:
			{
				if((comm_stat == COMM_STATE_ONLINE)||(comm_stat == COMM_STATE_INCOMING)||((comm_stat == COMM_STATE_OUTGOING)))
				{
					if((calling_type == HU_XCALL_TYPE_ECALL)||(calling_type == HU_XCALL_TYPE_SOSCALL))
					{
						log_e(LOG_TSPHU,"now is ecall busy,ignore bcall");
						ret = -1;
					}
					else if((calling_type == HU_XCALL_TYPE_ICALL)||(calling_type == HU_XCALL_TYPE_OTHERCALL))
					{
						log_e(LOG_TSPHU,"now is icall/othercall busy,notice hu");	//通知hu
						ret = -1;
					}
					else if(calling_type == HU_XCALL_TYPE_NONE)
					{
						log_e(LOG_TSPHU,"now call is incoming ,ignore bcall");
					}
				}
				else
				{
					at_make_call(call_num[HU_XCALL_TYPE_BCALL]);
					calling_type = HU_XCALL_TYPE_BCALL;
				}
				
			}
			break;	
			//othercall 没有拨号	
            case HU_XCALL_TYPE_ECALL:
			case HU_XCALL_TYPE_SOSCALL:
            {
				if((comm_stat == COMM_STATE_ONLINE)||(comm_stat == COMM_STATE_INCOMING)||((comm_stat == COMM_STATE_OUTGOING)))
				{
					if(calling_type == HU_XCALL_TYPE_ICALL)
					{
						log_e(LOG_TSPHU,"now  icall is busy,hangup icall");
						at_hang_call();
						at_make_call(call_num[HU_XCALL_TYPE_ECALL]);
						calling_type = type;
					}
					else if(calling_type == HU_XCALL_TYPE_BCALL)
					{
						log_e(LOG_TSPHU,"now  bcall is busy,hangup bcall");
						at_hang_call();
						at_make_call(call_num[HU_XCALL_TYPE_ECALL]);
						calling_type = type;
					}
					else if(calling_type == HU_XCALL_TYPE_OTHERCALL)
					{
						log_e(LOG_TSPHU,"now  othercall is busy,hangup othercall");
						at_hang_call();
						at_make_call(call_num[HU_XCALL_TYPE_ECALL]);
						calling_type = type;
					}
					else if(calling_type == HU_XCALL_TYPE_NONE)
					{
						log_e(LOG_TSPHU,"now call is incoming ,hangup incomingcall");
						at_hang_call();
						at_make_call(call_num[HU_XCALL_TYPE_ECALL]);
						calling_type = type;
					}
					else 
					{
						log_e(LOG_TSPHU,"now is ecall/soscall busy,notice hu");	//
						ret = -1;
					}
				}
				else
				{
					at_make_call(call_num[HU_XCALL_TYPE_ECALL]);
					calling_type = type;
				}
			}
			break;	
				
			default:
			break;
        }
    }
	else if (request == HU_XCALL_SERV_CONNECT)		//接通
	{
		switch (type)
		{
			case HU_XCALL_TYPE_ICALL:
            {
            	if((comm_stat == COMM_STATE_ONLINE)||((comm_stat == COMM_STATE_OUTGOING)))
				{
					if((calling_type == HU_XCALL_TYPE_BCALL)||(calling_type == HU_XCALL_TYPE_OTHERCALL))
					{
						log_e(LOG_TSPHU,"now  bcall/othercall is busy,hangup bcall/othercall");		//这里有问题
						at_divert_call();
						calling_type = HU_XCALL_TYPE_ICALL;
					}
					else
						ret = -1;
            	}
				else
				{
					answercall();
					log_e(LOG_TSPHU,"now  icall is aswercalling");
					calling_type = HU_XCALL_TYPE_ICALL;
				}
			}
			break;
			case HU_XCALL_TYPE_BCALL:
            {
            	if((comm_stat == COMM_STATE_ONLINE)||((comm_stat == COMM_STATE_OUTGOING)))
				{
					if((calling_type == HU_XCALL_TYPE_ICALL)||(calling_type == HU_XCALL_TYPE_OTHERCALL))
					{
						log_e(LOG_TSPHU,"now  icall/othercall is busy,hangup icall/othercall"); //这里有问题
						at_divert_call();
						calling_type = HU_XCALL_TYPE_BCALL;
					}
					else
						ret = -1;
            	}
				else
				{
					answercall();
					log_e(LOG_TSPHU,"now  bcall is aswercalling");
					calling_type = HU_XCALL_TYPE_BCALL;
				}
			}
			break;
			case HU_XCALL_TYPE_OTHERCALL:
            {
            	if((comm_stat == COMM_STATE_ONLINE)||((comm_stat == COMM_STATE_OUTGOING)))
				{
					if((calling_type == HU_XCALL_TYPE_ICALL)||(calling_type == HU_XCALL_TYPE_BCALL))
					{
						log_e(LOG_TSPHU,"now  icall/bcall is busy,hangup icall/bcall"); //这里有问题
						at_divert_call();
						calling_type = HU_XCALL_TYPE_OTHERCALL;
					}
					else
						ret = -1;
            	}
				else
				{
					answercall();
					log_e(LOG_TSPHU,"now  othercall is aswercalling");
					calling_type = HU_XCALL_TYPE_OTHERCALL;
				}
			}
			break;
			case HU_XCALL_TYPE_ECALL:
            {
            	if((comm_stat == COMM_STATE_ONLINE)||((comm_stat == COMM_STATE_OUTGOING)))
				{
					if((calling_type == HU_XCALL_TYPE_ICALL)||(calling_type == HU_XCALL_TYPE_BCALL)||(calling_type == HU_XCALL_TYPE_OTHERCALL))
					{
						log_e(LOG_TSPHU,"now  icall/bcall/othercall is busy,hangup icall/bcall/othercall"); //这里有问题
						at_divert_call();
						calling_type = HU_XCALL_TYPE_ECALL;
					}
					else 
						ret = -1;
            	}
				else if(comm_stat == COMM_STATE_INCOMING)	//如果是bcall来电的话，ecall此时打不进来，处理不了，所以这里不加判断来电是什么call类型了
				{
					answercall();
					calling_type = HU_XCALL_TYPE_ECALL;
				}
				else
				{
					answercall();
					log_e(LOG_TSPHU,"now  ecall is aswercalling");
					calling_type = HU_XCALL_TYPE_ECALL;
				}
			}
			break;

			default:
			break;
			
		}
	}

	get_call_real_status();
    return ret;
}


typedef struct
{
    char  name[15];
} hu_ctrl_test_t;


static int hu_shell_ctrl(int argc, const const char **argv)
{
    char ctrl[15] ;
    int i ,cmdnum;
	int ret = 0;
    hu_ctrl_test_t buf[]=
    {
        {"ecall"},
        {"soscall"},
        {"icallcoming"},
        {"bcallcoming"},
        {"getnodecnt"},
    }; 
    cmdnum = sizeof(buf)/sizeof(hu_ctrl_test_t);

    memset(ctrl , 0, sizeof(ctrl) );
    if(sizeof(argv) > 15)
    {
        shellprintf(" input data to long");
        return -1;
    }
    if (argc != 1 || sscanf(argv[0],"%14s",ctrl ) != 1)
    {
        shellprintf(" usage: huctrl <ecall/soscall/icallcoming/bcallcoming\r\n");
        return -1;
    }
	
    for(i = 0; i < cmdnum; i++ )
    {
        if (0 == strcmp( ctrl, buf[i].name))
        {
            break;
        }
    }
	
    if (i == cmdnum)
    {
       shellprintf(" unknow commend %s!\r\n",ctrl);
       shellprintf(" usage: huctrl <ecall/soscall/icallcoming/bcallcoming\r\n");
	   return -1;
    }
	

	if (0 == strcmp( ctrl, buf[0].name) )			//如果发出碰撞信号
 	{
		log_i(LOG_TSPHU, "hu_xcall_trigger ecall now start ");	
																						
		ret = hu_xcall_do_service(HU_XCALL_TYPE_ECALL,HU_XCALL_SERV_DIAL);//拨号呼叫中心 ，
//		if(ret != -1)
//			hu_send_xcall_trigger_to_tsp(TSP_XCALL_TYPE_ECALL);
		//hu_func_proc_22h(EVENT_SENDDATA,hu_get_event_id(),NULL,NULL,NULL);		

	}
	
	if (0 == strcmp( ctrl, buf[1].name) )							//如果手动按下sos求助 ecall未通话状态 ,手动取消
	{
		int type;
		int request;
		
		log_e(LOG_TSPHU, "hu_xcall_trigger soscall now start ");

		if(((comm_stat == COMM_STATE_ONLINE)||(comm_stat == COMM_STATE_INCOMING)||((comm_stat == COMM_STATE_OUTGOING)))&&(calling_type == HU_XCALL_TYPE_SOSCALL))
			request = HU_XCALL_SERV_HANGUP;
		else
			request = HU_XCALL_SERV_DIAL;

		type = HU_XCALL_TYPE_SOSCALL;

		log_e(LOG_TSPHU, "hu_xcall_trigger soscall  111 request = %d,calling_type = %d",request,calling_type);
					
		ret = hu_xcall_do_service(type,request);
		log_e(LOG_TSPHU, "hu_xcall_trigger soscall	222 request = %d,calling_type = %d",request,calling_type);

		if(ret != -1)
		{
//			if(request == HU_XCALL_SERV_HANGUP)
//				hu_send_xcall_trigger_to_tsp(TSP_XCALL_TYPE_SOSCALL_HANDUP);
//			
//			else if(request == HU_XCALL_SERV_DIAL)
//				hu_send_xcall_trigger_to_tsp(TSP_XCALL_TYPE_SOSCALL);
//				hu_func_proc_22h(EVENT_SOSCALL,hu_get_event_id(),NULL,NULL,NULL);	
		}
	}

	//外部呼入触发,(如果icall通话，bcall来电，comstat状态没改变的话，就直接发送EVENT_CALLINCOMING)
	if(0 == strcmp(ctrl, buf[2].name))	
	{
		int incoming_request = HU_XCALL_TYPE_ICALL;
		call_action = HU_XCALL_ACTION_COMING;	
		incoming_request =HU_XCALL_TYPE_ICALL;
		if(calling_type != HU_XCALL_TYPE_ECALL)
			hu_func_proc_22h(EVENT_CALLINCOMING,hu_get_event_id(),NULL,&incoming_request,NULL);
	}

	if(0 == strcmp( ctrl, buf[3].name))	
	{
		int incoming_request = HU_XCALL_TYPE_BCALL;
		call_action = HU_XCALL_ACTION_COMING;
		incoming_request =HU_XCALL_TYPE_BCALL;
		if(calling_type != HU_XCALL_TYPE_ECALL)
			hu_func_proc_22h(EVENT_CALLINCOMING,hu_get_event_id(),NULL,&incoming_request,NULL);
	}

	if (0 == strcmp(ctrl, buf[4].name) )			//获取hu节点信息
	{
		hu_print_node_cnt();
	}

	
	return ret;
}


//xcall条件触发
/*ecall的优先级最高，如果正在拨打bcall之类的，突然ecall，终端是要自动将bcall挂断的，然后呼出的
 ecall呼入的话，终端也是要挂断其他call并且自动接听ecall不需用户确认*/
void hu_xcall_trigger()
{
	uint8_t srs_sig = 0;
    int len = sizeof(srs_sig);
	static int srscount;
	int srs_sig_flag = 0;
	int ret;
	static uint64_t soscalltime;
	static int comstatus;
	int soscallflag = 0; 
	static int sosprintcount;
    char incoming_num_str[CALL_NUM_SIZE] = {0};
	static char last_incoming_num_str[CALL_NUM_SIZE];
	int incomingnumchange = 0;
	st_get(ST_ITEM_SRS_SIG, (void *)&srs_sig, (void *)&len);
	
	get_call_real_status();
	at_get_call_incoming_telno(incoming_num_str);
	
	if(strcmp(last_incoming_num_str,incoming_num_str)&&(last_incoming_num_str!=NULL)&&(incoming_num_str!=NULL))		
		incomingnumchange = 1;

	memset(last_incoming_num_str,0,sizeof(last_incoming_num_str));
	strcpy(last_incoming_num_str,incoming_num_str);	

//	log_i(LOG_TSPHU, "hu_xcall_trigger incoming_num_str = %s,comstatus =%d,comm_stat=%d,calling_type = %d,call_action = %d",incoming_num_str,comstatus,comm_stat,calling_type,call_action);

	//当状态改变时就发送一次22h		,有一个问题，当icall正在呼入时，ecall触发，comstaus还是3，这时候状态变化无法通知
	//ecall触发是硬线触发，会主动挂断当前icall电话，然后呼叫，没有问题;
	if(comstatus != comm_stat)
	{
		if(comm_stat == COMM_STATE_INCOMING)
		{
			int incoming_request = 0;
		//	incomingstatus = 1;	
			at_get_call_incoming_telno(incoming_num_str);
		
			log_o(LOG_TSPHU, "incoming_num_str =%s",incoming_num_str);

			memset(incoming_num_str,0,sizeof(incoming_num_str));

			if(!strcmp(incoming_num_str,call_num[HU_XCALL_TYPE_ICALL]))
			{			
				log_e(LOG_TSPHU, "hu_xcall_trigger icall incoming ");
				incoming_request =HU_XCALL_TYPE_ICALL;
				if(calling_type != HU_XCALL_TYPE_ECALL)
				{
					call_action = HU_XCALL_ACTION_COMING;	
					hu_func_proc_22h(EVENT_CALLINCOMING,hu_get_event_id(),NULL,&incoming_request,NULL);
				}
			}
			else if(!strcmp(incoming_num_str,call_num[HU_XCALL_TYPE_BCALL]))
			{				
				log_e(LOG_TSPHU, "hu_xcall_trigger bcall incoming ");
				incoming_request =HU_XCALL_TYPE_BCALL;
				if(calling_type != HU_XCALL_TYPE_ECALL)
				{
					call_action = HU_XCALL_ACTION_COMING;
					hu_func_proc_22h(EVENT_CALLINCOMING,hu_get_event_id(),NULL,&incoming_request,NULL);
				}
			}
			else if(!strcmp(incoming_num_str,call_num[HU_XCALL_TYPE_ECALL]))
			{				
				log_i(LOG_TSPHU, "hu_xcall_trigger ecall incoming ");	
																								
				ret = hu_xcall_do_service(HU_XCALL_TYPE_ECALL,HU_XCALL_SERV_CONNECT);//拨号呼叫中心 ，
				if(ret != -1)
				{
					call_action = HU_XCALL_ACTION_COMING;
					hu_func_proc_22h(EVENT_SENDDATA,hu_get_event_id(),NULL,NULL,NULL);	
//					hu_send_xcall_trigger_to_tsp(TSP_XCALL_TYPE_ECALL);
				}
			}
			else 		//other call
			{				
				log_i(LOG_TSPHU, "hu_xcall_trigger othercall incoming ");
				incoming_request =HU_XCALL_TYPE_OTHERCALL;
				if(calling_type != HU_XCALL_TYPE_ECALL)
				{
					call_action = HU_XCALL_ACTION_COMING;
					hu_func_proc_22h(EVENT_CALLINCOMING,hu_get_event_id(),NULL,&incoming_request,NULL);
				}
			}
			
		}
		else
		{
			hu_func_proc_22h(EVENT_SENDDATA,hu_get_event_id(),NULL,NULL,NULL);
			
			//处理呼叫中心挂断的情况(当正在通话中时，呼叫中心电话挂断),不是用户挂断,不是平台的挂断
			if((comm_stat == COMM_STATE_IDLE)&&(tsp_handup_flag == 0))	
			{
//				if(calling_type == HU_XCALL_TYPE_ICALL)
//					hu_send_xcall_trigger_to_tsp(TSP_XCALL_TYPE_ICALL_HANDUP);
//				else if(calling_type == HU_XCALL_TYPE_BCALL)
//					hu_send_xcall_trigger_to_tsp(TSP_XCALL_TYPE_BCALL_HANDUP);
//				else if(calling_type == HU_XCALL_TYPE_ECALL)
//					hu_send_xcall_trigger_to_tsp(TSP_XCALL_TYPE_ECALL_HANDUP);
//				else if(calling_type == HU_XCALL_TYPE_SOSCALL)
//					hu_send_xcall_trigger_to_tsp(TSP_XCALL_TYPE_SOSCALL_HANDUP);

				calling_type = HU_XCALL_TYPE_NONE;
			}
		}
	
		comstatus = comm_stat;
	}

	if ((ret = flt_get_by_id(SOSBTN)) == 0x02)	
	{
		if((tm_get_time() - soscalltime > SOSBTN_PRESS_TIME)&&(soscalltime != 0))
		{
			soscallflag = 1;
			soscalltime = 0;
		}
	}
	else
	{
		soscalltime = tm_get_time();
		
		if (ret == 0)
		{
			sosprintcount++;

			if(sosprintcount == 30)
			{
				log_e(LOG_TSPHU, "soscall button is not exist");
				sosprintcount = 0;
			}
		}
				
	}
	
//	log_e(LOG_TSPHU, "hu_xcall_trigger ret =%d,soscallflag = %d,srs_sig=%d",ret,soscallflag,srs_sig);

	if((srs_sig == 0x02)&&(srscount < 30*10))	
	{
		srscount++;
	}
	else
	{
		srs_sig_flag = 0;
		srscount = 0;
	}
	
	if(srscount == 4*5)	//判断4s钟
		srs_sig_flag =1;
	

	if (srs_sig_flag == 1)			//如果发出碰撞信号
 	{
		log_o(LOG_TSPHU, "hu_xcall_trigger ecall now start ");	

//		hu_send_xcall_trigger_to_tsp(TSP_XCALL_TYPE_ECALL);

		#if 0
		ret = hu_xcall_do_service(HU_XCALL_TYPE_ECALL,HU_XCALL_SERV_DIAL);//拨号呼叫中心 ，
		if(ret != -1)
			hu_send_xcall_trigger_to_tsp(TSP_XCALL_TYPE_ECALL);
		#endif 
	
	}
	
	if (soscallflag == 1)						//如果手动按下sos求助 ecall未通话状态 ,手动取消
	{
		int type;
		int request;
		
		log_o(LOG_TSPHU, "hu_xcall_trigger soscall now start ");

		if(((comm_stat == COMM_STATE_ONLINE)||(comm_stat == COMM_STATE_INCOMING)||((comm_stat == COMM_STATE_OUTGOING)))&&(calling_type == HU_XCALL_TYPE_SOSCALL))
			request = HU_XCALL_SERV_HANGUP;
		else
			request = HU_XCALL_SERV_DIAL;

		type = HU_XCALL_TYPE_SOSCALL;
		log_i(LOG_TSPHU, "hu_xcall_trigger soscall request = %d ,request = %d,calling_type =%d",request,comm_stat,calling_type);


				
		if(request == HU_XCALL_SERV_HANGUP)
		{
			hu_xcall_do_service(type,request);
//			hu_send_xcall_trigger_to_tsp(TSP_XCALL_TYPE_SOSCALL_HANDUP);
		}
//		else if(request == HU_XCALL_SERV_DIAL)
//			hu_send_xcall_trigger_to_tsp(TSP_XCALL_TYPE_SOSCALL);

		#if 0
		ret = hu_xcall_do_service(type,request);

		if(ret != -1)
		{
			if(request == HU_XCALL_SERV_HANGUP)
				hu_send_xcall_trigger_to_tsp(TSP_XCALL_TYPE_SOSCALL_HANDUP);
			
			else if(request == HU_XCALL_SERV_DIAL)
				hu_send_xcall_trigger_to_tsp(TSP_XCALL_TYPE_SOSCALL);
		}
		#endif
	}

	//如果当前正在通话中,又有来电呼入的话，此时通话状态未改变，并且还是呼出的状态；只有电话号码改变了
	if((comm_stat == COMM_STATE_ONLINE)&&(incomingnumchange==1))
	{	
		int incoming_request = 0;
	//	incomingstatus = 1;	
		incomingnumchange = 0;
		at_get_call_incoming_telno(incoming_num_str);

		
		log_o(LOG_TSPHU, "incoming_num_str =%s",incoming_num_str);

		if(!strcmp(incoming_num_str,call_num[HU_XCALL_TYPE_ICALL]))
		{			
			log_e(LOG_TSPHU, "hu_xcall_trigger icall incoming ");
			incoming_request =HU_XCALL_TYPE_ICALL;
			if(calling_type != HU_XCALL_TYPE_ECALL)
			{
			//	call_action = HU_XCALL_ACTION_COMING;	
				hu_func_proc_22h(EVENT_CALLINCOMING,hu_get_event_id(),NULL,&incoming_request,NULL);
			}
			else
				log_i(LOG_TSPHU, " ecall is busy,ignore icall incomming");
		}
		else if(!strcmp(incoming_num_str,call_num[HU_XCALL_TYPE_BCALL]))
		{				
			log_i(LOG_TSPHU, "hu_xcall_trigger bcall incoming ");
			incoming_request =HU_XCALL_TYPE_BCALL;
			if(calling_type != HU_XCALL_TYPE_ECALL)
			{
			//	call_action = HU_XCALL_ACTION_COMING;
				hu_func_proc_22h(EVENT_CALLINCOMING,hu_get_event_id(),NULL,&incoming_request,NULL);
			}
			else
				log_i(LOG_TSPHU, " ecall is busy,ignore bcall incomming");
		}
		else if(!strcmp(incoming_num_str,call_num[HU_XCALL_TYPE_ECALL]))
		{				
			log_i(LOG_TSPHU, "hu_xcall_trigger ecall incoming ");	
																							
			ret = hu_xcall_do_service(HU_XCALL_TYPE_ECALL,HU_XCALL_SERV_CONNECT);//拨号呼叫中心 ，
			if(ret != -1)
			{
				call_action = HU_XCALL_ACTION_COMING;
				hu_func_proc_22h(EVENT_SENDDATA,hu_get_event_id(),NULL,NULL,NULL);	
//				hu_send_xcall_trigger_to_tsp(TSP_XCALL_TYPE_ECALL);
			}
		}
		else 	//如果两个都是othercall呼入的电话，那么就不会进入到这里;正常，这里就是比如bcall通话中，来了个othercall的话，则进入到这里
		{				
			log_i(LOG_TSPHU, "hu_xcall_trigger othercall incoming ");
			incoming_request =HU_XCALL_TYPE_OTHERCALL;
			if(calling_type != HU_XCALL_TYPE_ECALL)
			{
			//	call_action = HU_XCALL_ACTION_COMING;
				hu_func_proc_22h(EVENT_CALLINCOMING,hu_get_event_id(),NULL,&incoming_request,NULL);
			}
			else
				log_i(LOG_TSPHU, " ecall is busy,ignore bcall incomming");
		}
	}

	
	#if 0
	if(comm_stat != COMM_STATE_INCOMING)
		incomingstatus = 0;
	log_e(LOG_TSPHU, "comm_stat =%d,incomingstatus =%d",comm_stat,incomingstatus);

	//外部呼入触发
	if((comm_stat == COMM_STATE_INCOMING)&&(incomingstatus == 0))
	{
		int incoming_request = 0;
		incomingstatus = 1;	
		at_get_call_incoming_telno(incoming_num_str);

		
		log_e(LOG_TSPHU, "incoming_num_str =%s",incoming_num_str);

		

		if(!strcmp(incoming_num_str,call_num[HU_XCALL_TYPE_ICALL]))
		//if(1)
		{
			call_action = HU_XCALL_ACTION_COMING;	
			incoming_request =HU_XCALL_TYPE_ICALL;
			if(calling_type != HU_XCALL_TYPE_ECALL)
				hu_func_proc_22h(EVENT_CALLINCOMING,hu_get_event_id(),NULL,&incoming_request,NULL);
		}
		//else if(!strcmp(incoming_num_str,call_num[HU_XCALL_TYPE_BCALL]))
		else if(1)
		{
			call_action = HU_XCALL_ACTION_COMING;
			incoming_request =HU_XCALL_TYPE_BCALL;
			if(calling_type != HU_XCALL_TYPE_ECALL)
				hu_func_proc_22h(EVENT_CALLINCOMING,hu_get_event_id(),NULL,&incoming_request,NULL);
		}
		
	}
	#endif
	
}

//处理tsp平台发过来的xcall消息
void hu_xcall_handle_msg_from_tsp(unsigned int type)
{
	int request;
	
	switch (type)
	{	
		case TSP_XCALL_TYPE_ICALL:
		break;
		
		case TSP_XCALL_TYPE_ICALL_HANDUP:
			{
																					
				request = HU_XCALL_SERV_HANGUP;
				type = HU_XCALL_TYPE_ICALL;
				tsp_handup_flag = 1;			
				hu_xcall_do_service(type,request);
				
			//	hu_func_proc_22h(EVENT_SENDDATA,hu_get_event_id(),NULL,NULL,NULL);
									
			}
		break;

		case TSP_XCALL_TYPE_BCALL:
		break;
		
		case TSP_XCALL_TYPE_BCALL_HANDUP:			//bcall 挂断，发送bcall挂断给hu
			{
																					
				request = HU_XCALL_SERV_HANGUP;
				type = HU_XCALL_TYPE_BCALL;
				tsp_handup_flag = 1;
							
				hu_xcall_do_service(type,request);
				
			//	hu_func_proc_22h(EVENT_SENDDATA,hu_get_event_id(),NULL,NULL,NULL);
									
			}
		break;
		case TSP_XCALL_TYPE_ECALL_HANDUP:			//ecall 挂断，发送ecall挂断给hu
			{																					
				request = HU_XCALL_SERV_HANGUP;
				type = HU_XCALL_TYPE_ECALL;
				tsp_handup_flag = 1;
				
				hu_xcall_do_service(type,request);
				
			//	hu_func_proc_22h(EVENT_SENDDATA,hu_get_event_id(),NULL,NULL,NULL);
									
			}

		break;
		
		case TSP_XCALL_TYPE_SOSCALL:

		break;
		
		case TSP_XCALL_TYPE_SOSCALL_HANDUP:		//sos-call 挂断，发送sos-call挂断指令给hu
			{
																					
				request = HU_XCALL_SERV_HANGUP;
				type = HU_XCALL_TYPE_SOSCALL;
				tsp_handup_flag = 1;			
				hu_xcall_do_service(type,request);
				
			//	hu_func_proc_22h(EVENT_SENDDATA,hu_get_event_id(),NULL,NULL,NULL);
									
			}
		break;
		
		default:
		break;
	}
		
}


//处理tsp平台发过来的callstart消息,开始打电话
void hu_xcall_handle_callstart_from_tsp(unsigned int type)
{
//	int request;
//	int ret;
	
	switch (type)
	{	

		case TSP_XCALL_TYPE_BCALL:
			{
				log_o(LOG_TSPHU, "afger 2s,now begin to makecall bcall");
				hu_xcall_do_service(HU_XCALL_TYPE_BCALL,HU_XCALL_SERV_DIAL);//拨号呼叫中心 ，	
			}
		break;
		

		break;
		case TSP_XCALL_TYPE_ECALL:			
			{																					
				log_o(LOG_TSPHU, "afger 2s,now begin to makecall ecall");
				hu_xcall_do_service(HU_XCALL_TYPE_ECALL,HU_XCALL_SERV_DIAL);//拨号呼叫中心 ，	
			}

		break;
		
		case TSP_XCALL_TYPE_SOSCALL:
			{
				log_o(LOG_TSPHU, "afger 2s,now begin to makecall soscall");
				hu_xcall_do_service(HU_XCALL_TYPE_SOSCALL,HU_XCALL_SERV_DIAL);
			}

		break;
		
		default:
		break;
	}
		
}


int hu_xcall_set_callnum(int argc, const char **argv)
{
    int type;

    //shellprintf("argv[0]: %s argv[1]: %s \r\n",argv[0],argv[1]);

    if (argc != 2 || argv[0][1] != 0 || (argv[0][0] != 'e' && argv[0][0] != 'b' && argv[0][0] != 'i'))
    {
        shellprintf(" usage: husetcallnum <type, 'e' or 'b' or 'i'> <number>\r\n");
        return -1;
    }

    if (strlen(argv[1]) > 31)
    {
        shellprintf(" error: call number is too long(maximum 31)\r\n");
        return -2;
    }

    CALL_LOCK();  

    if (calling_type != HU_XCALL_TYPE_NONE)
    {
        CALL_UNLOCK();  
        shellprintf(" error: xcall is in service, please try later\r\n");
        return -3;
    }

    if ('i' == argv[0][0])
    {
        type = HU_XCALL_TYPE_ICALL;
		strncpy(call_num[type], argv[1], 31);
    	call_num[type][31] = 0;
		cfg_set_para(CFG_ITEM_ICALL, call_num[type], sizeof(call_num[type]));
    }
    else if ('b' == argv[0][0])
    {
        type = HU_XCALL_TYPE_BCALL;
		strncpy(call_num[type], argv[1], 31);
    	call_num[type][31] = 0;
		cfg_set_para(CFG_ITEM_BCALL, call_num[type], sizeof(call_num[type]));
    }
    else if ('e' == argv[0][0])
    {
        type = HU_XCALL_TYPE_ECALL;
		strncpy(call_num[type], argv[1], 31);
    	call_num[type][31] = 0;

		type = HU_XCALL_TYPE_SOSCALL;
		strncpy(call_num[type], argv[1], 31);
    	call_num[type][31] = 0;
		
		cfg_set_para(CFG_ITEM_ECALL, call_num[type], sizeof(call_num[type]));
    }
    else
    {
        shellprintf("error: xcall type unknow\r\n");
		CALL_UNLOCK();  
        return -4;
    }

    CALL_UNLOCK();  

    return 0;
}

static int hu_xcall_show_callnum(int argc, const char **argv)
{
	shellprintf(" I-call: %s\r\n", call_num[HU_XCALL_TYPE_ICALL]);
	shellprintf(" B-call: %s\r\n", call_num[HU_XCALL_TYPE_BCALL]);
    shellprintf(" E-call: %s\r\n", call_num[HU_XCALL_TYPE_ECALL]);
    return 0;
}



static hu_subfunc_t hu_func_20h = 
{
	.cmd    = HU_CMD_NOTICE_DOCALL,
    .uptype = HU_CMD_TYPE_NONE,
    .dir = 1, .ack = 0, 
   // .period = 5000,
    .msg_proc = hu_func_proc_20h,
};


static hu_subfunc_t hu_func_21h = 
{
	.cmd    = HU_CMD_CALL_STATUS_INQUIRE,
    .uptype = HU_CMD_TYPE_NONE,
    .dir = 1, .ack = 0, 
   // .period = 5000,
    .msg_proc = hu_func_proc_21h,
};

//tbox主动反馈通话状态
static hu_subfunc_t hu_func_22h = 
{
	.cmd    = HU_CMD_CALL_STATUS_FEEDBACK,
    .uptype = HU_CMD_TYPE_NONE,
    .dir = 0, .ack = 1, 
   // .period = 5000,
    .msg_proc = hu_func_proc_22h,
};

//拨号键盘数字项
static hu_subfunc_t hu_func_2bh = 
{
	.cmd    = HU_CMD_DIALPAD_NUM,
    .uptype = HU_CMD_TYPE_NONE,
    .dir = 1, .ack = 0, 
    .msg_proc = hu_func_proc_2bh,
};

//拨号键盘符号项
static hu_subfunc_t hu_func_2ch = 
{
	.cmd    = HU_CMD_DIALPAD_SYMBOL,
    .uptype = HU_CMD_TYPE_NONE,
    .dir = 1, .ack = 0, 
    .msg_proc = hu_func_proc_2ch,
};





//hu通知t-box拨打、挂断,接通各类call                按键控制
static int hu_func_proc_20h(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0 ;
	int calltype = -1;
	int callrequest = -1;
	
	switch (event)
	{
		case EVENT_RECEIVE:			    //
			{
				CALL_LOCK();
				hu_data_t *rpt;
			    if (pack->len != 2)
			    {
				   rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);
				   rpt->len = 1;
				   rpt->data[0] = 0x1;
				   rpt->cmd = 0x01;
				   rpt->dir = hu_func_20h.dir;
				   rpt->ack = hu_func_20h.ack;
				   rpt->evt = evt_id;
				   CALL_UNLOCK();
				   return HU_ERR_CHECKSUM;
			    }

			    switch (pack->dat[0])
			    {
			    	case 0:
						calltype =HU_XCALL_TYPE_ICALL;
					break;
					
					case 1:
						calltype =HU_XCALL_TYPE_BCALL;
					break;
					
					case 2:
						calltype =HU_XCALL_TYPE_ECALL;
					break;
					
					case 3:
						calltype =HU_XCALL_TYPE_OTHERCALL;
					break;
					
					default:
					break;
						
			    }

				switch (pack->dat[1])
			    {
			    	case 0:
						callrequest = HU_XCALL_SERV_HANGUP;
					break;
					
					case 1:
						callrequest =HU_XCALL_SERV_DIAL;
					break;
					
					case 2:
						callrequest =HU_XCALL_SERV_CONNECT;
					break;
					default:
					break;
						
			    }

			   log_e(LOG_TSPHU, "hu_func_proc_20h calltype =%d, callrequest =%d,comm_stat =%d,calling_type = %d",calltype,callrequest,comm_stat,calling_type);	

			   if(callrequest != HU_XCALL_SERV_DIAL)
			  	 ret = hu_xcall_do_service(calltype,callrequest);
 
			   rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);
			   rpt->len = 0;	
			   rpt->cmd = hu_func_20h.cmd;
			   rpt->dir = hu_func_20h.dir;
			   rpt->ack = hu_func_20h.ack;
			   rpt->evt = evt_id;

			   CALL_UNLOCK();
				   
				   
		   }
	   break;

	   default:
	   break;
	}

	return ret;
}


//Call status inquiry hu向t-box主动发送通话状态查询报文
static int hu_func_proc_21h(int event,int evt_id,hu_pack_t *pack,void *para, int *fp)
{
	int ret = 0 ;
	switch (event)
	{
		case EVENT_GETDATA:					//	
			CALL_LOCK();

		
			CALL_UNLOCK();
			break;
		case EVENT_RECEIVE:			    //
			{
			  	CALL_LOCK();
				hu_data_t *rpt;
				
			    rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);
			 						
				switch (comm_stat)
				{
					case COMM_STATE_ONLINE:
							rpt->data[0] = 1;
						break;
					case COMM_STATE_INCOMING:
					case COMM_STATE_OUTGOING:
						   rpt->data[0] = 2;
						break;	
					
					case COMM_STATE_IDLE:
						   rpt->data[0] = 0;
						break;
					default:
						break;
				}
				
				switch (call_action)
				{
					case HU_XCALL_ACTION_COMING:
						 rpt->data[1] = 0;
						break;
					case HU_XCALL_ACTION_OUTING:
							rpt->data[1] = 1;
						break;
					default:
					break;				   
				}
			
				switch (calling_type)
				{
					case HU_XCALL_TYPE_ICALL:
						{
							rpt->len = 4 + strlen(call_num[HU_XCALL_TYPE_ICALL]);
							rpt->data[2] = 0;
							rpt->data[3] = strlen(call_num[HU_XCALL_TYPE_ICALL]);
							memcpy(&rpt->data[4],call_num[HU_XCALL_TYPE_ICALL],strlen(call_num[HU_XCALL_TYPE_ICALL]));
						}
					break;

					case HU_XCALL_TYPE_BCALL:
						{
							rpt->len = 4 + strlen(call_num[HU_XCALL_TYPE_BCALL]);
							rpt->data[2] = 2;
							rpt->data[3] = strlen(call_num[HU_XCALL_TYPE_BCALL]);
							memcpy(&rpt->data[4],call_num[HU_XCALL_TYPE_BCALL],strlen(call_num[HU_XCALL_TYPE_BCALL]));
						}
					break;
					
					case HU_XCALL_TYPE_ECALL:
					case HU_XCALL_TYPE_SOSCALL:
						{
							rpt->len = 4 + strlen(call_num[HU_XCALL_TYPE_ECALL]);
							rpt->data[2] = 1;
							rpt->data[3] = strlen(call_num[HU_XCALL_TYPE_ECALL]);
							memcpy(&rpt->data[4],call_num[HU_XCALL_TYPE_ECALL],strlen(call_num[HU_XCALL_TYPE_ECALL]));
						}
					break;	
					
					case HU_XCALL_TYPE_NONE:
						{
							rpt->len = 4 + strlen(call_num[HU_XCALL_TYPE_NONE]);
							rpt->data[2] = 4;
							rpt->data[3] = strlen(call_num[HU_XCALL_TYPE_NONE]);
							memcpy(&rpt->data[4],call_num[HU_XCALL_TYPE_NONE],strlen(call_num[HU_XCALL_TYPE_NONE]));
						}
					break;	
					
					default:
						{
							rpt->len = 4 + strlen(call_num[HU_XCALL_TYPE_OTHERCALL]);
							rpt->data[2] = 3;
							rpt->data[3] = strlen(call_num[HU_XCALL_TYPE_OTHERCALL]);
							memcpy(&rpt->data[4],call_num[HU_XCALL_TYPE_OTHERCALL],strlen(call_num[HU_XCALL_TYPE_OTHERCALL]));
						}
					break;
				}

			//	log_e(LOG_TSPHU,"hu_func_proc_21h call_action =%d,rpt->data[1] =%d,rpt->len = %d",call_action,rpt->data[1],rpt->len);
								
			    rpt->cmd = 0x21;
			    rpt->dir = hu_func_21h.dir;
			    rpt->ack = hu_func_21h.ack;
			    rpt->evt = evt_id;
			    				
				CALL_UNLOCK();
			 }
			break;

		default:
			break;
	}

	return ret;
}

//Call status feedback tbox通知正在拨号，已挂断，来电呼入 ,当通话状态发生改变时，主动向hu发送此报文
static int hu_func_proc_22h(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0 ;
	int type;
	int request;
	int incoming_requset = 0;
	int callingtype = calling_type;
	
	if(para == NULL)
		incoming_requset = 0;
	else
		incoming_requset = *(int*)para;					
     
	switch (event)
	{
		case EVENT_SOSCALL:					//发生soscall事件 按键触发
			 {
			  	CALL_LOCK();
				hu_data_t *rpt;

				type = HU_XCALL_TYPE_SOSCALL;

				if((comm_stat == COMM_STATE_ONLINE)||(comm_stat == COMM_STATE_INCOMING)||((comm_stat == COMM_STATE_OUTGOING)))
					request = HU_XCALL_SERV_HANGUP;
				else
					request = HU_XCALL_SERV_DIAL;
							
				hu_xcall_do_service(type,request);
				
//				if(request == HU_XCALL_SERV_HANGUP)
//					hu_send_xcall_trigger_to_tsp(TSP_XCALL_TYPE_SOSCALL_HANDUP);
//				
//				else if(request == HU_XCALL_SERV_DIAL)
//					hu_send_xcall_trigger_to_tsp(TSP_XCALL_TYPE_SOSCALL);
				
				rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);
				if(NULL == rpt)
			    {
			        log_e(LOG_TSPHU,"list no buff to use");
					CALL_UNLOCK();
			        return -1;
			    }

				if(request == HU_XCALL_SERV_DIAL)
				{
					if((comm_stat == COMM_STATE_ONLINE)&&(calling_type == HU_XCALL_TYPE_ECALL))
						rpt->data[0] = 1;
					else 
						rpt->data[0] = 2;
				}
				else if(request == HU_XCALL_SERV_HANGUP)
				{
					rpt->data[0] = 0;
				}
				rpt->data[1] = 1;
				rpt->data[2] = 1;
				
				rpt->len = 4 + strlen(call_num[HU_XCALL_TYPE_ECALL]);
				rpt->data[3] = strlen(call_num[HU_XCALL_TYPE_ECALL]);
				memcpy(&rpt->data[4],call_num[HU_XCALL_TYPE_ECALL],strlen(call_num[HU_XCALL_TYPE_ECALL]));
				
			    rpt->cmd = 0x22;
			    rpt->dir = hu_func_22h.dir;
			    rpt->ack = hu_func_22h.ack;
			    rpt->evt = evt_id;
			    log_i(LOG_TSPHU, "hu_func_proc_22h EVENT_SOSCALL ");	

				
				CALL_UNLOCK();
			 }
			break;

		case EVENT_CALLINCOMING:			//来电呼入bcall/ecall, 需要车机选择接通还是不接通，当前状态可能是正在通话中的，呼出的，与要发给hu的22h状态不同
			{
			  	CALL_LOCK();
				hu_data_t *rpt;
				
			    rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);
				if(NULL == rpt)
			    {
			        log_e(LOG_TSPHU,"list no buff to use");
					CALL_UNLOCK();
			        return -1;
			    }
			 	log_i(LOG_TSPHU, "EVENT_CALLINCOMING comm_stat=%d,call_action=%d,callingtype=%d ",comm_stat,call_action,callingtype);
			
				
				if(incoming_requset == HU_XCALL_TYPE_ICALL)
				{
					rpt->data[0] = 2;
					rpt->data[1] = 0;
					rpt->len = 4 + strlen(call_num[HU_XCALL_TYPE_ICALL]);
					rpt->data[2] = 0;
					rpt->data[3] = strlen(call_num[HU_XCALL_TYPE_ICALL]);
					memcpy(&rpt->data[4],call_num[HU_XCALL_TYPE_ICALL],strlen(call_num[HU_XCALL_TYPE_ICALL]));
				}
				else if(incoming_requset == HU_XCALL_TYPE_BCALL)
				{
					rpt->data[0] = 2;
					rpt->data[1] = 0;
					rpt->len = 4 + strlen(call_num[HU_XCALL_TYPE_BCALL]);
					rpt->data[2] = 2;
					rpt->data[3] = strlen(call_num[HU_XCALL_TYPE_BCALL]);
					memcpy(&rpt->data[4],call_num[HU_XCALL_TYPE_BCALL],strlen(call_num[HU_XCALL_TYPE_BCALL]));
				}
				else if(incoming_requset == HU_XCALL_TYPE_OTHERCALL)
				{
					rpt->data[0] = 2;
					rpt->data[1] = 0;
					rpt->len = 4 + strlen(call_num[HU_XCALL_TYPE_OTHERCALL]);
					rpt->data[2] = 3;
					rpt->data[3] = strlen(call_num[HU_XCALL_TYPE_OTHERCALL]);
					memcpy(&rpt->data[4],call_num[HU_XCALL_TYPE_OTHERCALL],strlen(call_num[HU_XCALL_TYPE_OTHERCALL]));
				}
								
			    rpt->cmd = 0x22;
			    rpt->dir = hu_func_22h.dir;
			    rpt->ack = hu_func_22h.ack;
			    rpt->evt = evt_id;
			    log_i(LOG_TSPHU, "hu_func_proc_22h EVENT_CALLINCOMING ");	
				
				CALL_UNLOCK();
			 }
			break;
		case EVENT_SENDDATA:					//tbox通知正在拨号
			 {
			  	CALL_LOCK();
				hu_data_t *rpt;
				
			    rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);
				if(NULL == rpt)
			    {
			        log_e(LOG_TSPHU,"list no buff to use");
					CALL_UNLOCK();
			        return -1;
			    }
				
			 	log_i(LOG_TSPHU, "comm_stat=%d,call_action=%d,callingtype=%d ",comm_stat,call_action,callingtype);
				
				switch (comm_stat)
				{
					case COMM_STATE_ONLINE:
							rpt->data[0] = 1;
						break;
					case COMM_STATE_INCOMING:
					case COMM_STATE_OUTGOING:
						   rpt->data[0] = 2;
						break;	
					
					case COMM_STATE_IDLE:
						   rpt->data[0] = 0;
						break;
					default:
						break;
				}

				switch (call_action)
				{
					case HU_XCALL_ACTION_COMING:
						   rpt->data[1] = 0;
					break;
					case HU_XCALL_ACTION_OUTING:
						   rpt->data[1] = 1;
					break;
					default:
					break;				   
				}
				
				switch (callingtype)
				{
					case HU_XCALL_TYPE_ICALL:
						{
							rpt->len = 4 + strlen(call_num[HU_XCALL_TYPE_ICALL]);
							rpt->data[2] = 0;
							rpt->data[3] = strlen(call_num[HU_XCALL_TYPE_ICALL]);
							memcpy(&rpt->data[4],call_num[HU_XCALL_TYPE_ICALL],strlen(call_num[HU_XCALL_TYPE_ICALL]));
						}
					break;

					case HU_XCALL_TYPE_BCALL:
						{
							rpt->len = 4 + strlen(call_num[HU_XCALL_TYPE_BCALL]);
							rpt->data[2] = 2;
							rpt->data[3] = strlen(call_num[HU_XCALL_TYPE_BCALL]);
							memcpy(&rpt->data[4],call_num[HU_XCALL_TYPE_BCALL],strlen(call_num[HU_XCALL_TYPE_BCALL]));
						}
					break;
					
					case HU_XCALL_TYPE_ECALL:
					case HU_XCALL_TYPE_SOSCALL:
						{
							rpt->len = 4 + strlen(call_num[HU_XCALL_TYPE_ECALL]);
							rpt->data[2] = 1;
							rpt->data[3] = strlen(call_num[HU_XCALL_TYPE_ECALL]);
							memcpy(&rpt->data[4],call_num[HU_XCALL_TYPE_ECALL],strlen(call_num[HU_XCALL_TYPE_ECALL]));
						}
					break;	
					
					case HU_XCALL_TYPE_NONE:
						{
							rpt->len = 4 + strlen(call_num[HU_XCALL_TYPE_NONE]);
							rpt->data[2] = 4;
							rpt->data[3] = strlen(call_num[HU_XCALL_TYPE_NONE]);
							memcpy(&rpt->data[4],call_num[HU_XCALL_TYPE_NONE],strlen(call_num[HU_XCALL_TYPE_NONE]));
						}
					break;	
					
					default:
						{
							rpt->len = 4 + strlen(call_num[HU_XCALL_TYPE_OTHERCALL]);
							rpt->data[2] = 3;
							rpt->data[3] = strlen(call_num[HU_XCALL_TYPE_OTHERCALL]);
							memcpy(&rpt->data[4],call_num[HU_XCALL_TYPE_OTHERCALL],strlen(call_num[HU_XCALL_TYPE_OTHERCALL]));
						}
					break;
				}
								
			    rpt->cmd = 0x22;
			    rpt->dir = hu_func_22h.dir;
			    rpt->ack = hu_func_22h.ack;
			    rpt->evt = evt_id;
			    log_i(LOG_TSPHU, "hu_func_proc_22h EVENT_SENDDATA dddddd");	
				
				CALL_UNLOCK();
			 }
			 break;
		case EVENT_RECEIVE:			    
			{
			   log_i(LOG_TSPHU, "recv  22h respon from hu ");
		
			}
			break;
		
		default:
			break;
			
	}

	return ret;
}



static int hu_func_proc_2bh(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0 ;
	char dialpanum[128] = {0};
	switch (event)
	{
		case EVENT_RECEIVE:			    //
			{
				 CALL_LOCK();
				 hu_data_t *rpt;

				 
				 log_i(LOG_TSPHU,"hu_func_proc_2bh");
				 

				 rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);

				 if (pack->len != 1)
				 {				
					rpt->len = 1;
					rpt->data[0] = 0x1;
					rpt->cmd = 0x01;
					rpt->dir = hu_func_2bh.dir;
					rpt->ack = hu_func_2bh.ack;
					rpt->evt = evt_id;
					CALL_UNLOCK();
					return HU_ERR_CHECKSUM;
				 }

			//	 dialpanum[0] = pack->dat[0];
				 sprintf(dialpanum,"%d",pack->dat[0]);
				 log_i(LOG_TSPHU,"hu_func_proc_2bh dialpanum = %s,pack->dat[0] = %d",dialpanum,pack->dat[0]);
				 at_vts_call(dialpanum);

				 rpt->len = 0;				 
				 rpt->cmd = hu_func_2bh.cmd;
				 rpt->dir = hu_func_2bh.dir;
				 rpt->ack = hu_func_2bh.ack;
				 rpt->evt = evt_id;
				 
				 CALL_UNLOCK();
			}
			break;

		default:
			break;
	}

	return ret;
}

static int hu_func_proc_2ch(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0 ;
	char dialpanum[128] = {0};
	switch (event)
	{
		case EVENT_RECEIVE: 			//
			{
				 CALL_LOCK();
				 hu_data_t *rpt;				 

				 rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);

				 log_i(LOG_TSPHU,"hu_func_proc_2ch");

				 if (pack->len != 1)
				 {				
					rpt->len = 1;
					rpt->data[0] = 0x1;
					rpt->cmd = 0x01;
					rpt->dir = hu_func_2ch.dir;
					rpt->ack = hu_func_2ch.ack;
					rpt->evt = evt_id;
					CALL_UNLOCK();
					return HU_ERR_CHECKSUM;
				 }

				 switch (pack->dat[0])
				 {
				 	case 0:
						dialpanum[0] = '*';
						break;
					case 1:
						dialpanum[0] = '#';
						break;
					default:
						break;
				 }

				 log_i(LOG_TSPHU,"hu_func_proc_2ch pack->dat[0] = %d,dialpanum = %s",pack->dat[0],dialpanum);
				 at_vts_call(dialpanum);

				 rpt->len = 0;				 
				 rpt->cmd = hu_func_2ch.cmd;
				 rpt->dir = hu_func_2ch.dir;
				 rpt->ack = hu_func_2ch.ack;
				 rpt->evt = evt_id;
				 
				 CALL_UNLOCK();
			}
			break;

		default:
			break;
	}

	return ret;
}



int hu_xcall_init(int phase)
{
    int ret = 0;

    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            ret |= pthread_mutex_init(&call_mtx, NULL);
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
        	{
				uint32_t cfglen;
				
				ret |= hu_register_func(&hu_func_20h);		
				ret |= hu_register_func(&hu_func_21h);
				ret |= hu_register_func(&hu_func_22h);
				ret |= hu_register_func(&hu_func_2bh);
				ret |= hu_register_func(&hu_func_2ch);

				
	            ret |= shell_cmd_register("husetcallnum", hu_xcall_set_callnum, "set TSP HU X-call number");
	            ret |= shell_cmd_register("hushowcallnum", hu_xcall_show_callnum, "show TSP HU X-call number");
				ret |= shell_cmd_register("huctrl", hu_shell_ctrl, "hu control test");
						 

				cfglen = sizeof(call_num[HU_XCALL_TYPE_ICALL]);
				ret |= cfg_get_para(CFG_ITEM_ICALL, call_num[HU_XCALL_TYPE_ICALL], &cfglen);

				cfglen = sizeof(call_num[HU_XCALL_TYPE_BCALL]);
				ret |= cfg_get_para(CFG_ITEM_BCALL, call_num[HU_XCALL_TYPE_BCALL], &cfglen);
				
				cfglen = sizeof(call_num[HU_XCALL_TYPE_ECALL]);
				ret |= cfg_get_para(CFG_ITEM_ECALL, call_num[HU_XCALL_TYPE_ECALL], &cfglen);
				ret |= cfg_get_para(CFG_ITEM_ECALL, call_num[HU_XCALL_TYPE_SOSCALL], &cfglen);

			}
			
            break;
    }

    return ret;
}






