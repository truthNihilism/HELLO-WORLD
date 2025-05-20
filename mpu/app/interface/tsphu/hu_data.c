#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <pthread.h>

#include "hu.h"
#include "log.h"
#include "init.h"
#include "at.h"
#include "gps_api.h"
#include "cfg_api.h"

#define HU_MAX_REPORT       100//500
static hu_data_t  hu_datamem[HU_MAX_REPORT];

hu_subfunc_t hu_func_tbl[HU_MAX_CMD_NUM];

hu_stat_t gps_state; 
int gps_fd = -1; 


list_t     hu_free_lst;			//初始化链表(存放所有的空节点)	都是头指针
list_t     hu_realtm_lst;		//刚打包的实时数据(发送报文)
list_t     hu_delay_lst;		//补发链表(存放补发数据)(发送报文)
list_t     hu_trans_lst;		//等待车机应答的报文
list_t     hu_recv_lst;			//接收链表(处理hu发过来的报文)

pthread_mutex_t hu_listmtx;

#define LIST_LOCK()          pthread_mutex_lock(&hu_listmtx)
#define LIST_UNLOCK()        pthread_mutex_unlock(&hu_listmtx)

static int hu_func_proc_25h(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_26h(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_27h(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_28h(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_29h(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_2ah(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_2dh(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);

#if 0
static int hu_func_proc_41h(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_42h(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_43h(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_44h(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_46h(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_47h(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_48h(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_49h(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_4ah(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_4bh(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
static int hu_func_proc_4ch(int event,int evt_id,hu_pack_t *pack ,void *para,int *fp);
#endif

int hu_get_gps_fd()
{
    return gps_fd;
}
void hu_print_node_cnt(void)
{
    log_o(LOG_TSPHU," trans list count %d",list_count(&hu_trans_lst));
    log_o(LOG_TSPHU," free list count %d",list_count(&hu_free_lst));
    log_o(LOG_TSPHU," realtm list count %d",list_count(&hu_realtm_lst));
    log_o(LOG_TSPHU," recv list count %d",list_count(&hu_recv_lst));
    log_o(LOG_TSPHU," delay list count %d",list_count(&hu_delay_lst));
}

int hu_get_event_id(void)
{
    static int cont = 0;
    if (cont++ > 0xffffffff)
    {
        cont = 0;
    }
    return cont;
}


void hu_data_init_list(void)
{
    int i;

    LIST_LOCK();
    
    list_init(&hu_realtm_lst);
    list_init(&hu_delay_lst);
    list_init(&hu_trans_lst);
    list_init(&hu_free_lst);
    list_init(&hu_recv_lst);
    
    for (i = 0; i < HU_MAX_REPORT; i++)
    {
        list_insert_before(&hu_free_lst, &hu_datamem[i].link);
    }
  //  hu_print_node_cnt();
    LIST_UNLOCK();
}


void hu_data_put_back(hu_data_t *pack)
{
    LIST_LOCK();
    
    list_insert_after(pack->list, &pack->link);
    
    LIST_UNLOCK();
}

void hu_data_put_free(hu_data_t *rpt)
{
    
    LIST_LOCK();
    
    list_insert_before(&hu_free_lst, &rpt->link);
    
    LIST_UNLOCK();
}

hu_data_t *hu_get_unuse_node(list_t *list,hu_list_insert_dir dir)
{
    hu_data_t *rpt;
    list_t *node;
    
    LIST_LOCK();
    if ((node = list_get_first(&hu_free_lst)) == NULL)
    {
        if ( (node = list_get_first(&hu_delay_lst)) == NULL 
            &&(node = list_get_first(&hu_realtm_lst)) == NULL 
            &&(node = list_get_first(&hu_recv_lst))== NULL
            &&(node = list_get_first(&hu_trans_lst))== NULL)
        {
            /* it should not be happened */
            log_e(LOG_TSPHU, "BIG ERROR: no buffer to use.");
            
            while (1);
            //return NULL;
        }
    }
 //   log_i(LOG_TSPHU,"get unuse node");
    rpt = list_entry(node, hu_data_t, link);

    memset(rpt->data,0,sizeof(rpt->data));

    rpt->list = list;
	if(node_insert_before == dir)
	{
		list_insert_before(list, node);
	}
    else
 	{
		list_insert_after(list, node);
	}
    LIST_UNLOCK();

    return rpt;
    
}

void hu_data_put_send(hu_data_t *pack)
{
    LIST_LOCK();
    list_insert_before(&hu_trans_lst, &pack->link);
    LIST_UNLOCK();
}
void hu_data_wait_back(hu_data_t *pack)
{
    LIST_LOCK();
    list_insert_after(&hu_trans_lst, &pack->link);
    LIST_UNLOCK();
}
void hus_data_put_back_before(hu_data_t *pack)
{
    LIST_LOCK();
    list_insert_before(pack->list, &pack->link);
    LIST_UNLOCK();
}

hu_data_t *hu_data_get_first_pack(list_t * list)
{
    list_t *node = NULL;
    LIST_LOCK();
    node = list_get_first(list);
    LIST_UNLOCK();
    return node == NULL ? NULL : list_entry(node, hu_data_t, link);;
    //return NULL;
}

hu_data_t *hu_data_get_last_pack(list_t * list)
{
    list_t *node = NULL;
    LIST_LOCK();

    node =  list_get_last(list);

    LIST_UNLOCK();
    return node == NULL ? NULL : list_entry(node, hu_data_t, link);
}


void hu_data_ack_pack(list_t *node)
{
    LIST_LOCK();

    if (node != NULL)
    {
        list_insert_before(&hu_free_lst, node);
    }

    LIST_UNLOCK();
}

hu_data_t *hudata_get_last_pack(list_t * list)
{
    list_t *node = NULL;
    LIST_LOCK();

    node =  list_get_last(list);

    LIST_UNLOCK();
    return node == NULL ? NULL : list_entry(node, hu_data_t, link);
}

hu_data_t *hu_data_get_send_pack(void)
{
    list_t *node = NULL;
    LIST_LOCK();
    
    if ((node = list_get_first(&hu_realtm_lst)) == NULL)
    {
        node =  list_get_first(&hu_delay_lst);
    }
    
    LIST_UNLOCK();
    
    return node == NULL ? NULL : list_entry(node, hu_data_t, link);
}

int hu_data_nosending(void)
{
    int ret;

    LIST_LOCK();
    ret = list_empty(&hu_trans_lst);
    LIST_UNLOCK();
    return ret;
}

void hu_data_put_delay(void)
{
    list_t *node;

    DAT_LOCK();
    while (((node = list_get_first(&hu_realtm_lst)) != NULL)
        ||((node = list_get_last(&hu_trans_lst)) != NULL))
    {
        hu_data_t *pack = list_entry(node, hu_data_t, link);
        
        if (0 == pack->denyack)
        {
            /*修改补发标志*/
            pack->list = &hu_delay_lst;
            list_insert_before(&hu_delay_lst, &pack->link);
        }
        else 
        {
            hu_data_put_free(pack);
        }
    }
    DAT_UNLOCK();
}

hu_subfunc_t* hu_find_function(int cmd)
{
    hu_subfunc_t *hufunc = NULL;
//    log_i(LOG_TSPHU,"hu_find_function cmd 0x%2X",cmd);

	for (hufunc = hu_func_tbl; hufunc < ARRAY_LMT(hu_func_tbl) && hufunc->cmd != cmd; hufunc++)
    {
    }

    return hufunc < ARRAY_LMT(hu_func_tbl) ? hufunc : NULL;
	
}


#if 0
void hu_ota_handle_msg_from_tsp(unsigned int type,unsigned int ecu_no)
{
	switch (type)
	{	
		case TSP_MSG_OTA_DL_PUSH:
		{
			hu_func_proc_41h(EVENT_SENDDATA,hu_get_event_id(),NULL,&ecu_no,NULL);
		}
		break;
		case TSP_MSG_OTA_DL_PROCESS:
		{
			hu_func_proc_42h(EVENT_SENDDATA,hu_get_event_id(),NULL,&ecu_no,NULL);
		}
		break;
		case TSP_MSG_OTA_DL_SUCCESS:
		{
			int download_result = 0;
			hu_func_proc_43h(EVENT_SENDDATA,hu_get_event_id(),NULL,&download_result,NULL);
		}
		break;
		case TSP_MSG_OTA_DL_FAILED:
		{
			int download_result = 1;
			hu_func_proc_43h(EVENT_SENDDATA,hu_get_event_id(),NULL,&download_result,NULL);
		}
		break;
		case TSP_MSG_OTA_UPG_PROCESS:		//升级进度
		{
			hu_func_proc_49h(EVENT_SENDDATA,hu_get_event_id(),NULL,&ecu_no,NULL);
		}
		break;
		case TSP_MSG_OTA_UPG_SUCCESS:
		{
			int upgrade_result = 0;
			hu_func_proc_4ah(EVENT_SENDDATA,hu_get_event_id(),NULL,&upgrade_result,NULL);
		}
		break;
		case TSP_MSG_OTA_UPG_FAILED:
		{
			int upgrade_result = 1;
			hu_func_proc_4ah(EVENT_SENDDATA,hu_get_event_id(),NULL,&upgrade_result,NULL);
		}
		break;
		case TSP_MSG_OTA_RB_SUCCESS:	//回滚成功
		{
			int rollback_result = 0;
			hu_func_proc_4ch(EVENT_SENDDATA,hu_get_event_id(),NULL,&rollback_result,NULL);
		}
		break;
		case TSP_MSG_OTA_RB_FAILED:		//回滚失败
		{
			int rollback_result = 1;
			hu_func_proc_4ch(EVENT_SENDDATA,hu_get_event_id(),NULL,&rollback_result,NULL);
		}
		break;
		case TSP_MSG_OTA_UPG_REMINDER:	//升级提醒
		{
			hu_func_proc_4bh(EVENT_SENDDATA,hu_get_event_id(),NULL,NULL,NULL);
		}
		default:
			break;
	}
}

int hu_send_ota_msg_to_tsp(unsigned int type)
{

	TCOM_MSG_HEADER msg;

	msg.msgid	 = HU_MSG_OTA_TO_TSP;
	msg.sender	 = MPU_MID_TSPHU;
	msg.receiver = MPU_MID_FTTSP;
	msg.msglen	 = sizeof(int);

	tcom_send_msg(&msg,&type);

	return 0;
}
#endif





//tbox激活状态查询
static hu_subfunc_t hu_func_25h = 
{
	.cmd	= HU_CMD_ACTIVE_STATUS_QUERY,
	.dwtype = HU_CMD_TYPE_NONE,		
	.dir = 1, .ack = 0, 
	.msg_proc = hu_func_proc_25h,
};


//gps每个1s周期上报
static hu_subfunc_t hu_func_26h = 
{
	.cmd    = HU_CMD_GPS_INFO,
    .dwtype = HU_CMD_TYPE_NONE,		
    .dir = 0, .ack = 0, 
    .period = 1000,
    .msg_proc = hu_func_proc_26h,
};

//HU 开关机通知
static hu_subfunc_t hu_func_27h = 
{
	.cmd	= HU_CMD_SWITCH_NOTICE,
	.dwtype = HU_CMD_TYPE_NONE,		
	.dir = 1, .ack = 0, 
	.msg_proc = hu_func_proc_27h,
};


//信号强度每隔5s周期上报
static hu_subfunc_t hu_func_28h = 
{
	.cmd    = HU_CMD_SIGNAL_LEVEL,
    .dwtype = HU_CMD_TYPE_PERIOD,		
    .dir = 0, .ack = 0, 
    .period = 5000,
    .msg_proc = hu_func_proc_28h,
};

//当前基站信息,在tbox和hu建立连接时也会马上发一下;网络状态改变也会发一下
static hu_subfunc_t hu_func_29h = 
{
	.cmd	= HU_CMD_BASE_STATION_INFO,
	.dwtype = HU_CMD_TYPE_PERIOD,		
	.dir = 0, .ack = 0,
	.period = 5000,
	.msg_proc = hu_func_proc_29h,
};


//心跳
static hu_subfunc_t hu_func_2ah = 
{
	.cmd    = HU_CMD_HEART,
    .uptype = HU_CMD_TYPE_NONE,		
    .dir = 1, .ack = 0, 
    .msg_proc = hu_func_proc_2ah,
};


//
static hu_subfunc_t hu_func_2dh =
{
	.cmd    = HU_CMD_INQUIRE_VIN,
    .uptype = HU_CMD_TYPE_NONE,		
    .dir = 1, .ack = 0, 
    .msg_proc = hu_func_proc_2dh,
};


#if 0
//下载请求
static hu_subfunc_t hu_func_41h = 
{
	.cmd    = HU_CMD_FOTA_DL_REQUEST,
    .uptype = HU_CMD_TYPE_NONE,		
    .dir = 0, .ack = 1, 
    .msg_proc = hu_func_proc_41h,
};


//下载进度
static hu_subfunc_t hu_func_42h = 
{
	.cmd    = HU_CMD_FOTA_DL_PROCESS,
    .uptype = HU_CMD_TYPE_NONE,		
    .dir = 0, .ack = 1, 
    .msg_proc = hu_func_proc_42h,
};


//下载结果
static hu_subfunc_t hu_func_43h = 
{
	.cmd    = HU_CMD_FOTA_DL_FINISH,
    .uptype = HU_CMD_TYPE_NONE,		
    .dir = 0, .ack = 1, 
    .msg_proc = hu_func_proc_43h,
};


//下载授权
static hu_subfunc_t hu_func_44h = 
{
	.cmd    = HU_CMD_FOTA_DL_CONFIRM,
    .uptype = HU_CMD_TYPE_NONE,		
    .dir = 1, .ack = 0, 
    .msg_proc = hu_func_proc_44h,
};


//重新下载
static hu_subfunc_t hu_func_46h = 
{
	.cmd    = HU_CMD_FOTA_DL_RESTART,
    .uptype = HU_CMD_TYPE_NONE,		
    .dir = 0, .ack = 1, 
    .msg_proc = hu_func_proc_46h,
};

//用户主动升级
static hu_subfunc_t hu_func_47h = 
{
	.cmd    = HU_CMD_FOTA_UPD_REQUEST,
    .uptype = HU_CMD_TYPE_NONE,		
    .dir = 1, .ack = 0, 
    .msg_proc = hu_func_proc_47h,
};

//回滚请求
static hu_subfunc_t hu_func_48h = 
{
	.cmd    = HU_CMD_FOTA_ROLLUPD_REQUEST,
    .uptype = HU_CMD_TYPE_NONE,		
    .dir = 1, .ack = 0, 
    .msg_proc = hu_func_proc_48h,
};

//升级进度
static hu_subfunc_t hu_func_49h = 
{
	.cmd    = HU_CMD_FOTA_UPD_PROCESS,
    .uptype = HU_CMD_TYPE_NONE,		
    .dir = 0, .ack = 1, 
    .msg_proc = hu_func_proc_49h,
};

//升级结果
static hu_subfunc_t hu_func_4ah = 
{
	.cmd    = HU_CMD_FOTA_UPD_FINISH,
    .uptype = HU_CMD_TYPE_NONE,		
    .dir = 0, .ack = 1, 
    .msg_proc = hu_func_proc_4ah,
};

//升级提醒
static hu_subfunc_t hu_func_4bh = 
{
	.cmd    = HU_CMD_FOTA_UPD_WARN,
    .uptype = HU_CMD_TYPE_NONE,		
    .dir = 0, .ack = 1, 
    .msg_proc = hu_func_proc_4bh,
};

//回滚结果
static hu_subfunc_t hu_func_4ch = 
{
	.cmd    = HU_CMD_FOTA_ROLLUPD_FINISH,
    .uptype = HU_CMD_TYPE_NONE,		
    .dir = 0, .ack = 1, 
    .msg_proc = hu_func_proc_4ch,
};

#endif


//tbox激活状态查询			
static int hu_func_proc_25h(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0 ;
	hu_stat_t *state = (hu_stat_t*)para;

	switch (event)
	{
		case EVENT_GETDATA: 			//	
			DAT_LOCK();
			
		
			DAT_UNLOCK();
			break;
		case EVENT_RECEIVE: 			//
			{
				 hu_data_t *rpt;
				 rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_before);

				 rpt->len = 1;	
				 if(state->network == 1)
				 	rpt->data[0] = 0;
				 else
				 	rpt->data[0] = 1;
				 rpt->cmd = hu_func_25h.cmd;
				 rpt->dir = hu_func_25h.dir;
				 rpt->ack = hu_func_25h.ack;
				 rpt->evt = evt_id;
				
			}
			break;

			
			break;
		default:
			break;
	}

	return ret;
}


#if 0
//tbox周期上报gps数据			
static int hu_func_proc_26h(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0 ;
	char gps_data[2048];
	switch (event)
	{
		case EVENT_SENDDATA: 			//	打包发送gps数据
			{
				DAT_LOCK();
				hu_data_t *rpt;
				rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_before);

				gps_get_origin_data(gps_data,para);
			//	log_i(LOG_TSPHU,"hu_func_proc_26h time =%lld, gps_data = %s,",tm_get_time(),gps_data);

				memcpy(rpt->data,gps_data,strlen(gps_data));
		//		rpt->len += strlen(gps_data);
				rpt->len = strlen(gps_data);
				rpt->cmd = hu_func_26h.cmd;
				rpt->dir = hu_func_26h.dir;
				rpt->ack = hu_func_26h.ack;
				rpt->evt = evt_id;
				DAT_UNLOCK();
			}
			break;
		case EVENT_RECEIVE: 			//
			{
			   
			}
			break;

			
			break;
		default:
			break;
	}

	return ret;
}
#endif




#if 1
//tbox周期上报gps数据			
static int hu_func_proc_26h(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0 ;
	unsigned char gps_data[8192] = {0};
	hu_stat_t *state = (hu_stat_t*)para;
	switch (event)
	{
		case EVENT_SENDDATA: 			//	打包发送gps数据
			{
				DAT_LOCK();
				//hu_data_GPS_t rpt;
				hu_pack_GPS_t pack;

                log_i( LOG_TSPHU , "HU gps data to send ");
			    //rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_before);
                memset(&pack, 0 ,sizeof(hu_pack_GPS_t));

                //gps_get_origin_data(gps_data,sizeof(gps_data));
                gps_get_origin_data_ev(gps_data,sizeof(gps_data));
			    //log_i(LOG_TSPHU,"hu_func_proc_26h time =%lld, gps_data = %s,",tm_get_time(),gps_data);

				//memcpy(rpt.data,gps_data,strlen(gps_data));
				//rpt.len = strlen(gps_data);
				//rpt.cmd = hu_func_26h.cmd;
				//rpt.dir = hu_func_26h.dir;
				//rpt.ack = hu_func_26h.ack;
				//rpt.evt = evt_id;

				memcpy(pack.dat, gps_data, strlen((char *)gps_data));
				//log_hex_dump(LOG_TSPHU,(unsigned char *)gps_data,strlen(gps_data));
				pack.cmd = hu_func_26h.cmd;
				pack.len_m = strlen((char *)gps_data) >> 8;
				pack.len = strlen((char *)gps_data);

				ret = hu_do_GPS_send(state, &pack);
				#if 0
				if(ret < 0)
				{
				   hu_reset(state);
				   *fp = -1;
				   return -1;
				}
				#endif
				
				DAT_UNLOCK();
			}
			break;
		case EVENT_RECEIVE: 			//
			{
			   
			}
			break;

			
			break;
		default:
			break;
	}

	return ret;
}
#endif

static void hu_gps_callback(unsigned int event, unsigned int arg1, unsigned int arg2)
{
    if (GPS_EVENT_GPGSA == event)
    {
//		log_i(LOG_TSPHU,"hu_gps_callback time =%lld, gps_fd = %d,",tm_get_time(),gps_fd);
		if (gps_fd != -1)
		{
			hu_func_proc_26h(EVENT_SENDDATA,hu_get_event_id(),NULL,&gps_state,&gps_fd);				
		}
    }
}

//HU 开关机通知
static int hu_func_proc_27h(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0 ;
	switch (event)
	{
		case EVENT_GETDATA: 			//	
			DAT_LOCK();
			
		
			DAT_UNLOCK();
			break;
		case EVENT_RECEIVE: 			//
			{
			   hu_data_t *rpt;
			   
			   if(pack->dat[0] == 0x0) //hu开机
			   	  	log_i(LOG_TSPHU,"hu is open");
			   else if(pack->dat[0] == 0x1) //hu关机
			   		log_i(LOG_TSPHU,"hu is close");
			   else
			   	   log_e(LOG_TSPHU,"unknow hu current state");
			   
			   rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_before);
			   rpt->len = 0;
			   rpt->cmd = hu_func_27h.cmd;//0x00;
			   rpt->dir = hu_func_27h.dir;
			   rpt->ack = hu_func_27h.ack;
			   rpt->evt = evt_id;
		    }
			break;

			
			break;
		default:
			break;
	}

	return ret;
}


//信号强度每隔5s周期上报			
static int hu_func_proc_28h(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0 ;
//	hu_stat_t *state = (hu_stat_t *)para;
	
	switch (event)
	{
		case EVENT_SENDDATA: 			//	信号强度每隔5s周期上报
			{	
				DAT_LOCK();
				
				hu_data_t *rpt;
				rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_before);
				rpt->len = 1;
				rpt->data[0] = at_get_signal();
				rpt->cmd = hu_func_28h.cmd;
				rpt->dir = hu_func_28h.dir;
				rpt->ack = hu_func_28h.ack;
				rpt->evt = evt_id;
				
				//log_e(LOG_TSPHU, "hu_func_proc_28h rpt->data[0] = %d ",rpt->data[0]);
				DAT_UNLOCK();
			}
			break;
		case EVENT_RECEIVE: 			//
			{
			   
			}
			break;

			
			break;
		default:
			break;
	}

	return ret;
}

//当前基站信息,在tbox和hu建立连接时也会马上发一下;网络状态改变也会发一下(这个没必要做)
static int hu_func_proc_29h(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0 ;
	switch (event)
	{
		case EVENT_SENDDATA: 			//	
			{	
				DAT_LOCK();
				
				hu_data_t *rpt;
				int type;
				unsigned char op_name[65];
				rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_before);

				rpt->len = 0;
				type = at_get_net_type();

			    if (type == 0)
			    {
			        type = 2;
			    }
			    else if (type == 2 || type == 100)
			    {
			        type = 3;
			    }
			    else if (type == 7)
			    {
			        type = 4;
			    }
			    else
			    {
			        type = 0;
			    }
				rpt->data[rpt->len++] = type;
				rpt->data[rpt->len++] = 1;

				
				memset(op_name, 0, sizeof(op_name));
				at_get_operator(op_name);
				
				if (type == 0)
				{
					strncpy((char *)rpt->data + rpt->len, "00000", 5);
				}
				else if (strstr((char const *)op_name, "MOBILE") != 0)
				{
					if (type == 2)
					{
						strncpy((char *)rpt->data + rpt->len, "46000", 5);
					}
					else
					{
						strncpy((char *)rpt->data + rpt->len, "46002", 5);
					}
				
				}
				else if (strstr((char const *)op_name, "CHN-UNICOM") != 0)
				{
					strncpy((char *)rpt->data + rpt->len, "46001", 5);
				}
				else
				{
					strncpy((char *)rpt->data + rpt->len, "46003", 5);
				}
				rpt->len += 5;
				strncpy((char *)rpt->data + rpt->len, "192.168.1.1", 15);
				rpt->len += 15;
				
				rpt->cmd = hu_func_29h.cmd;
				rpt->dir = hu_func_29h.dir;
				rpt->ack = hu_func_29h.ack;
				rpt->evt = evt_id;

				DAT_UNLOCK();
			}
			break;
		case EVENT_RECEIVE: 			//
			{
			   
			}
			break;

			
			break;
		default:
			break;
	}

	return ret;
}


//心跳
static int hu_func_proc_2ah(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0 ;
	hu_stat_t *state = (hu_stat_t *)para;
	switch (event)
	{
		case EVENT_GETDATA:					
			DAT_LOCK();

		
			DAT_UNLOCK();
			break;
		case EVENT_RECEIVE:			    //
			{
				 hu_data_t *rpt;
				 rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_before);


				 if ((state->hbtime = tm_get_time()) == 0)
		         {
		                state->hbtime = 1;
		         }

				 rpt->len = 0;				 
				 rpt->cmd = hu_func_2ah.cmd;
				 rpt->dir = hu_func_2ah.dir;
				 rpt->ack = hu_func_2ah.ack;
				 rpt->evt = evt_id;
				
			}
			break;

			
			break;
		default:
			break;
	}

	return ret;
}

//send vin
static int hu_func_proc_2dh(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
    int ret = 0 ;
    unsigned int length = 18;
    //hu_stat_t *state = (hu_stat_t*)para;
    unsigned char vin[18];
    switch(event)
    {
        case EVENT_RECEIVE:             //
        {
                cfg_get_para(CFG_ITEM_FTTSP_VIN, (unsigned char *)vin, &length);
                 hu_data_t *rpt;
                 rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_before);
                 rpt->len = 17; 
                 memcpy(rpt->data,vin,17);
                 rpt->cmd = hu_func_2dh.cmd;
                 rpt->dir = hu_func_2dh.dir;
                 rpt->ack = hu_func_2dh.ack;
                 rpt->evt = evt_id;
        }
            break;
        default:
            break;
    }
    return ret;
}


#if 0
//下载请求
static int hu_func_proc_41h(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0;
	int ecu_no =0; 

	if(para == NULL)
		ecu_no = 0;
	else
		ecu_no = *(int*)para;		
	
	switch (event)
	{
		case EVENT_SENDDATA:					
			{
				DAT_LOCK();
			 	hu_data_t *rpt;
				rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);

				rpt->len = 0;
				rpt->data[0] = ecu_no;
				rpt->cmd = hu_func_41h.cmd;
				rpt->dir = hu_func_41h.dir;
				rpt->ack = hu_func_41h.ack;
				rpt->evt = evt_id;
		
				DAT_UNLOCK();
			}
			break;
		case EVENT_RESPONSE:			    //
			{
				DAT_LOCK();
				
				if(pack->dat[0] == 0x0) //
					 log_i(LOG_TSPHU,"hu recieved ota download request");
				else
					log_e(LOG_TSPHU,"unknow hu current state");
				 
				 DAT_UNLOCK();
				
			}
			break;

		default:
			break;
	}

	return ret;
}


//下载进度
static int hu_func_proc_42h(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0 ;
	int download_process =0; 

	if(para == NULL)
		download_process = 0;
	else
		download_process = *(int*)para;		

	switch (event)
	{
		case EVENT_SENDDATA:					
			{
				DAT_LOCK();
			 	hu_data_t *rpt;
				rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);

				rpt->len = 0;
				rpt->data[0] = download_process;
				rpt->cmd = hu_func_42h.cmd;
				rpt->dir = hu_func_42h.dir;
				rpt->ack = hu_func_42h.ack;
				rpt->evt = evt_id;
		
				DAT_UNLOCK();
			}
			break;
		case EVENT_RESPONSE:			    //
			{
				DAT_LOCK();

				if(pack->dat[0] == 0x0) //
					log_i(LOG_TSPHU,"hu recieved ota download progress");
				else
					log_e(LOG_TSPHU,"unknow hu current download state");
				
				DAT_UNLOCK();
			}
			break;
		default:
			break;
	}

	return ret;
}


//下载结果
static int hu_func_proc_43h(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0 ;
	int download_result = -1; 

	if(para == NULL)
		download_result = -1;
	else
		download_result = *(int*)para;		

	switch (event)
	{
		case EVENT_SENDDATA:					
			{
				DAT_LOCK();
			 	hu_data_t *rpt;
				rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);

				rpt->len = 0;
				rpt->data[0] = download_result;
				rpt->cmd = hu_func_43h.cmd;
				rpt->dir = hu_func_43h.dir;
				rpt->ack = hu_func_43h.ack;
				rpt->evt = evt_id;
		
				DAT_UNLOCK();
			}
			break;
		case EVENT_RESPONSE:			    //
			{
				DAT_LOCK();
				
				if(pack->dat[0] == 0x0) //
					 log_i(LOG_TSPHU,"hu recieved ota download progress");
				else
					log_e(LOG_TSPHU,"unknow hu current download progress state");
				 
				DAT_UNLOCK();
			}
			break;
		default:
			break;
	}

	return ret;
}

//下载授权
static int hu_func_proc_44h(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0;	
	
	switch (event)
	{
		case EVENT_SENDDATA:					
			{
				DAT_LOCK();

		
				DAT_UNLOCK();
			}
			break;
		case EVENT_RECEIVE:			    
			{
				DAT_LOCK();
				hu_data_t *rpt; 
				rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);
				
				if(pack->dat[0] == 0x0) //ota下载
				{
					log_i(LOG_TSPHU,"now begin ota download");
					hu_send_ota_msg_to_tsp(HU_MSG_OTA_DL_CONFIRM);
				}
				else if(pack->dat[0] == 0x1)//取消ota下载
				{
					log_i(LOG_TSPHU,"ota download cancle");
					hu_send_ota_msg_to_tsp(HU_MSG_OTA_DL_NONCONFIRM);
				}
				else
					log_e(LOG_TSPHU,"ota action unknow");

				if (pack->len != 1)
				{				
					rpt->len = 1;
					rpt->data[0] = 0x1;
					rpt->cmd = 0x01;
					rpt->dir = hu_func_44h.dir;
					rpt->ack = hu_func_44h.ack;
					rpt->evt = evt_id;
					DAT_UNLOCK();
					return HU_ERR_CHECKSUM;
				 }
				rpt->len = 0;				 
				rpt->cmd = hu_func_44h.cmd;
				rpt->dir = hu_func_44h.dir;
				rpt->ack = hu_func_44h.ack;
				rpt->evt = evt_id;
				 
				DAT_UNLOCK();
				
			}
			break;

			
			break;
		default:
			break;
	}

	return ret;
}

//重新下载
static int hu_func_proc_46h(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0;
		
	switch (event)
	{
		case EVENT_SENDDATA:					
			{
				DAT_LOCK();

		
				DAT_UNLOCK();
			}
			break;
		case EVENT_RECEIVE:			    
			{
				DAT_LOCK();
				hu_data_t *rpt; 
				rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);
				
				if(pack->dat[0] == 0x0) //重新下载
				{
					log_i(LOG_TSPHU,"now begin ota download");
					hu_send_ota_msg_to_tsp(HU_MSG_OTA_DL_AGAIN);
				}
				else if(pack->dat[0] == 0x1)//取消下载
				{
					log_i(LOG_TSPHU,"ota download cancle");
					hu_send_ota_msg_to_tsp(HU_MSG_OTA_DL_CANCLE);
				}
				else
					log_e(LOG_TSPHU,"ota action unknow");
				
				if (pack->len != 1)
				{				
					rpt->len = 1;
					rpt->data[0] = 0x1;
					rpt->cmd = 0x01;
					rpt->dir = hu_func_46h.dir;
					rpt->ack = hu_func_46h.ack;
					rpt->evt = evt_id;
					DAT_UNLOCK();
					return HU_ERR_CHECKSUM;
				 }
				rpt->len = 0;				 
				rpt->cmd = hu_func_46h.cmd;
				rpt->dir = hu_func_46h.dir;
				rpt->ack = hu_func_46h.ack;
				rpt->evt = evt_id;
				 
				DAT_UNLOCK();
			}
			break;

			
			break;
		default:
			break;
	}

	return ret;
}

//用户主动升级
static int hu_func_proc_47h(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0;
	int ecu_upgrade_state =-1; 

	if(para == NULL)
		ecu_upgrade_state = -1;
	else
		ecu_upgrade_state = *(int*)para;		
	
	switch (event)
	{
		case EVENT_SENDDATA:		//反馈升级状态					
			{
				DAT_LOCK();
				hu_data_t *rpt; 
				rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);
				
				if (ecu_upgrade_state != 0)		//ecu无法升级
				{				
					rpt->len = 1;
					rpt->data[0] = 0x1;
					rpt->cmd = 0x01;
					rpt->dir = hu_func_47h.dir;
					rpt->ack = hu_func_47h.ack;
					rpt->evt = evt_id;
					DAT_UNLOCK();
					return HU_ERR_CHECKSUM;
				 }
				
				rpt->len = 1;	
				rpt->data[0] = 0x0;
				rpt->cmd = hu_func_47h.cmd;
				rpt->dir = hu_func_47h.dir;
				rpt->ack = hu_func_47h.ack;
				rpt->evt = evt_id;
		
				DAT_UNLOCK();
			}
			break;
		case EVENT_RECEIVE: 				//用户选择升级，hu发升级请求到t-box
			{
				if(pack->dat[0] == 0x0) //ota升级包
				{
					log_i(LOG_TSPHU,"now begin ota download");
					hu_send_ota_msg_to_tsp(HU_MSG_OTA_UPGRADE);
				}
				else if(pack->dat[0] == 0x1)//本地升级包
				{
					log_i(LOG_TSPHU,"ota download cancle");
					hu_send_ota_msg_to_tsp(HU_MSG_OTA_UPGRADE);
				}
				else
					log_e(LOG_TSPHU,"ota action unknow");
				
			}
			break;

			
			break;
		default:
			break;
	}

	return ret;
}


//升级回滚
static int hu_func_proc_48h(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0;	
	
	switch (event)
	{
		case EVENT_SENDDATA:					
			{
				DAT_LOCK();

		
				DAT_UNLOCK();
			}
			break;
		case EVENT_RECEIVE:			    
			{
				DAT_LOCK();
				hu_data_t *rpt; 
				rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);
				
				if(pack->dat[0] == 0x0) //重新下载
				{
					log_i(LOG_TSPHU,"now ecu program rollback");
					hu_send_ota_msg_to_tsp(HU_MSG_OTA_UPG_ROLLBACK);
				}
				else
					log_e(LOG_TSPHU,"ota action unknow");
				
				if (pack->len != 1)
				{				
					rpt->len = 1;
					rpt->data[0] = 0x1;
					rpt->cmd = 0x01;
					rpt->dir = hu_func_48h.dir;
					rpt->ack = hu_func_48h.ack;
					rpt->evt = evt_id;
					DAT_UNLOCK();
					return HU_ERR_CHECKSUM;
				 }
				rpt->len = 0;				 
				rpt->cmd = hu_func_48h.cmd;
				rpt->dir = hu_func_48h.dir;
				rpt->ack = hu_func_48h.ack;
				rpt->evt = evt_id;
				 
				DAT_UNLOCK();
			}
			break;

			
			break;
		default:
			break;
	}

	return ret;
}


//升级进度
static int hu_func_proc_49h(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0 ;
	int upgrade_process =0; 

	if(para == NULL)
		upgrade_process = 0;
	else
		upgrade_process = *(int*)para;		

	switch (event)
	{
		case EVENT_SENDDATA:					
			{
				DAT_LOCK();
			 	hu_data_t *rpt;
				rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);

				rpt->len = 0;
				rpt->data[0] = upgrade_process;
				rpt->cmd = hu_func_49h.cmd;
				rpt->dir = hu_func_49h.dir;
				rpt->ack = hu_func_49h.ack;
				rpt->evt = evt_id;
		
				DAT_UNLOCK();
			}
			break;
		case EVENT_RESPONSE:			    //
			{
				DAT_LOCK();

				if(pack->dat[0] == 0x0) //
					log_i(LOG_TSPHU,"hu recieved ota upgrade progress");
				else
					log_e(LOG_TSPHU,"unknow hu current upgrade state");
			
				 
				DAT_UNLOCK();
			}
			break;
		default:
			break;
	}

	return ret;
}


//升级结果
static int hu_func_proc_4ah(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0 ;
	int upgrade_result = -1; 

	if(para == NULL)
		upgrade_result = -1;
	else
		upgrade_result = *(int*)para;		

	switch (event)
	{
		case EVENT_SENDDATA:					
			{
				DAT_LOCK();
			 	hu_data_t *rpt;
				rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);

				rpt->len = 0;
				rpt->data[0] = upgrade_result;
				rpt->cmd = hu_func_4ah.cmd;
				rpt->dir = hu_func_4ah.dir;
				rpt->ack = hu_func_4ah.ack;
				rpt->evt = evt_id;
		
				DAT_UNLOCK();
			}
			break;
		case EVENT_RESPONSE:			    //
			{
				DAT_LOCK();

				if(pack->dat[0] == 0x0) //
					 log_i(LOG_TSPHU,"hu recieved ota upgrade progress");
				else
					log_e(LOG_TSPHU,"unknow hu current upgrade progress state");
				 
				DAT_UNLOCK();
			}
			break;
		default:
			break;
	}

	return ret;
}

//升级提醒
static int hu_func_proc_4bh(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0;
	
	switch (event)
	{
		case EVENT_SENDDATA:					
			{
				DAT_LOCK();
				hu_data_t *rpt;
				rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);

				rpt->len = 0;
				rpt->data[0] = 0x0;
				rpt->cmd = hu_func_4bh.cmd;
				rpt->dir = hu_func_4bh.dir;
				rpt->ack = hu_func_4bh.ack;
				rpt->evt = evt_id;
		
				DAT_UNLOCK();
			}
			break;
		case EVENT_RESPONSE: 			//
			{
				DAT_LOCK();
				
				if(pack->dat[0] == 0x0) //
					 log_i(LOG_TSPHU,"hu recieved ota upgrade reminder");
				else
					log_e(LOG_TSPHU,"unknow hu current state");
				 
				 DAT_UNLOCK();
				
			}
			break;

		default:
			break;
	}

	return ret;
}






//回滚结果
static int hu_func_proc_4ch(int event,int evt_id,hu_pack_t *pack,void *para,int *fp)
{
	int ret = 0 ;
	int rollback_result = -1; 

	if(para == NULL)
		rollback_result = -1;
	else
		rollback_result = *(int*)para;		

	switch (event)
	{
		case EVENT_SENDDATA:					
			{
				DAT_LOCK();
			 	hu_data_t *rpt;
				rpt = hu_get_unuse_node(&hu_realtm_lst,node_insert_after);

				rpt->len = 0;
				rpt->data[0] = rollback_result;
				rpt->cmd = hu_func_4ch.cmd;
				rpt->dir = hu_func_4ch.dir;
				rpt->ack = hu_func_4ch.ack;
				rpt->evt = evt_id;
		
				DAT_UNLOCK();
			}
			break;
		case EVENT_RESPONSE:			    //
			{
				DAT_LOCK();
				
				if(pack->dat[0] == 0x0) //
					 log_i(LOG_TSPHU,"hu recieved ota rollback result");
				else
					log_e(LOG_TSPHU,"unknow hu current download progress state");
				 
				DAT_UNLOCK();
			}
			break;
		default:
			break;
	}

	return ret;
}

#endif

//将cmd拷贝到hu_cmd_tbl数组中
int hu_register_func(hu_subfunc_t *func)
{
    hu_subfunc_t *tmp;

    for (tmp = hu_func_tbl; tmp < ARRAY_LMT(hu_func_tbl); tmp++)
    {
        if (tmp->cmd == 0)
        {
            memcpy(tmp, func , sizeof(*tmp));
            return 0;
        }
    }

    return -1;
}


int hu_data_init(int phase)
{
    int ret = 0;

    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
			ret |= hu_register_func(&hu_func_2ah);
			ret |= hu_register_func(&hu_func_25h);
			ret |= hu_register_func(&hu_func_26h);
			ret |= hu_register_func(&hu_func_27h);
			ret |= hu_register_func(&hu_func_28h);
			ret |= hu_register_func(&hu_func_29h);
            ret |= hu_register_func(&hu_func_2dh);
			ret |= gps_reg_callback(hu_gps_callback);
            break;
    }

    return ret;
}


