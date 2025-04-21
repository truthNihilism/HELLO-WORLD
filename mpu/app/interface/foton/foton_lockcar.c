#include "foton_lockcar.h"
#include <semaphore.h>
#include "scom_msg_def.h"
#include "scom_tl.h"
#include "scom_api.h"
#include <sys/time.h>
#include "foton_emergencyunlock.h"

static pthread_mutex_t lockcar_mutex;
static pthread_mutex_t lccmd_mutex;
static int foton_engine_msg = 0;
static int lccmd_in_prog = 0;
static int lccmd_bind_prog = 0;
static int lccmd_llock_prog = 0;
static int lckey_in_prog = 0;
static int startup_flag = 0;

#define LC_LOCK()    do{/*log_e(LOG_NGCP, "lock");*/pthread_mutex_lock(&lockcar_mutex);}while(0)
#define LC_UNLOCK()  do{/*log_e(LOG_NGCP, "unlock");*/pthread_mutex_unlock(&lockcar_mutex);}while(0)
#define LCCMD_LOCK()    do{/*log_e(LOG_NGCP, "lock");*/pthread_mutex_lock(&lccmd_mutex);}while(0)
#define LCCMD_UNLOCK()  do{/*log_e(LOG_NGCP, "unlock");*/pthread_mutex_unlock(&lccmd_mutex);}while(0)

typedef struct
{
    foton_lc_spi_cmd data;
    list_t link;
} foton_lc_rpt_t;

/**
 * 用于锁车业务：mcu同步过来之后放入used列表，mcu新来数据时若已有msgid的数据则覆盖，否则从free中获取并插入used
 * 上报至平台后移入free列表
 */
static foton_lc_rpt_t lc_rpt_mem[32];

static uint8_t bind_timestamp[TIMESTAMP_LENGTH];
static uint8_t lock_timestamp[TIMESTAMP_LENGTH];
static uint8_t vcustate_timestamp[TIMESTAMP_LENGTH];
static uint8_t key_timestamp[TIMESTAMP_LENGTH];
static uint8_t query_key_timestamp[TIMESTAMP_LENGTH];



static int log_rpt_info = 0;
static uint16_t lock_flowid = 0;

static list_t lcrptlst_free;
static list_t lcrptlst_used;

extern int 	ft_allow_sleep;
extern char ft_vin[18];

ft_stat_t *lc_state;

extern uint16_t foton_get_flowid_id(void);
extern double foton_emergency_unlock_getspeed(void);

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

static foton_lc_rpt_t* foton_lc_rpt_get(uint16_t msgid)
{
    list_t *node;
    foton_lc_rpt_t *rpt = NULL;

    LC_LOCK();

    list_for_each(node, &lcrptlst_used, next)
    {
        rpt = list_entry(node, foton_lc_rpt_t, link);
        if (rpt->data.msgid == msgid)
        {
            break;
        }
        rpt = NULL;
    }

    if (rpt)
    {
        list_delete(node);
    }

    LC_UNLOCK();

    return rpt;
}

static int foton_lc_rpt_put(foton_lc_spi_cmd *msg)
{
    list_t *node;
    foton_lc_rpt_t *rpt = NULL;

    LC_LOCK();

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
            memset(rpt->data.usrdat,0,sizeof(rpt->data.usrdat));
            memcpy(rpt->data.usrdat,msg->usrdat,msg->usrlen);
			list_add_tail(&lcrptlst_used, node);
        }
    }

    LC_UNLOCK();

    return rpt ? 1 : 0;
}

static void foton_lst_add_tail(list_t *list, list_t *node)
{
    LC_LOCK();
    list_add_tail(list, node);
    LC_UNLOCK();
}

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
		scom_tl_send_frame(SCOM_TL_CMD_LC_CMD, SCOM_TL_SINGLE_FRAME, 0, (unsigned char*) &cmd, 4 + cmd.usrlen);
		startup_flag = 1; //启动信息上报
    }
}

void ft_lock_car_report(ft_stat_t *state)
{
	foton_lc_rpt_t *rpt = NULL;

	lc_state = state;

	if(ft_allow_sleep)
	{
		return ;
	}
	if ((state->online == 1) && (state->login == 1))  //连接平台成功
	{
		foton_msg_data_startup(state); //启动信息上报
	
		if((rpt = foton_lc_rpt_get(0xF1)))
		{
			foton_msg_data(state,&rpt->data);
			foton_lst_add_tail(&lcrptlst_free, &rpt->link);
		}
		if((rpt = foton_lc_rpt_get(0xF2)))
		{
			foton_msg_data(state,&rpt->data);
			foton_lst_add_tail(&lcrptlst_free, &rpt->link);
		}
		if((rpt = foton_lc_rpt_get(0xF4)))
		{
			foton_msg_data(state,&rpt->data);
			foton_lst_add_tail(&lcrptlst_free, &rpt->link);
		}
		if((rpt = foton_lc_rpt_get(0xF5)))
		{
			foton_msg_data(state,&rpt->data);
			foton_lst_add_tail(&lcrptlst_free, &rpt->link);
		}
		if((rpt = foton_lc_rpt_get(0xF6)))
		{
			foton_msg_data(state,&rpt->data);
			foton_lst_add_tail(&lcrptlst_free, &rpt->link);
		}
		if((rpt = foton_lc_rpt_get(0xF7)))
		{
			foton_msg_data_resp_vcustate(state,&rpt->data);
			foton_lst_add_tail(&lcrptlst_free, &rpt->link);
		}
		if((rpt = foton_lc_rpt_get(0xF8)))
		{
			if(startup_flag == 1)
			{
				foton_lc_spi_cmd cmd;
				cmd.msgid = 0xF3;
		        foton_msg_data(state,&cmd); //启动信息上报
		        startup_flag = 0;
			}
			else
			{
				ft_hand_resp_query_key(state,&rpt->data);
			}
			
			foton_lst_add_tail(&lcrptlst_free, &rpt->link);
		
}
		if((rpt = foton_lc_rpt_get(0xF9)))
		{
			foton_msg_data_resp_key(state,&rpt->data);
			foton_lst_add_tail(&lcrptlst_free, &rpt->link);
		}
		
		if((rpt = foton_lc_rpt_get(0xF3)))
		{
			foton_msg_data(state,&rpt->data);
			foton_lst_add_tail(&lcrptlst_free, &rpt->link);
		}
	}
	
}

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
	
    res = socks_send(state->socket, sdata, slen, NULL);
	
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

	res = socks_send(state->socket, sdata, slen, NULL);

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

	res = socks_send(state->socket, sdata, slen, NULL);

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

static int ft_hand_bind_cmd(ft_stat_t *state,uint8_t *data,int len) //下行id 04
{
	uint8_t sdata[1024], *plen;

	int slen, ulen, res;

	int lccmd_to_mcu = 0;
	
	memset(sdata, 0, sizeof(sdata));

    slen = ft_pack_head(0x83, 0x01, sdata);   //应答

	plen = sdata + slen;
	
 	slen += 2;   //预留自已消息体长度
	
    memcpy(sdata + slen, data + 2 , TIMESTAMP_LENGTH); //时间

	memcpy(bind_timestamp,data + 2 , TIMESTAMP_LENGTH);

	cfg_set_para(CFG_ITEM_LOCK_BIND_TIMESTAMP, bind_timestamp, sizeof(bind_timestamp));
	
  	slen += TIMESTAMP_LENGTH;
	
	sdata[slen++] = 0x04;  //应答ID

	sdata[slen++] = *(data + 11); //操作类型

	if(foton_emergency_unlock_state() == 1 || lccmd_in_prog == 1)
	{
		sdata[slen++] = 9;  //已有指令在执行中
	}
	else
	{
		sdata[slen++] = 1;  //执行中	
	}
	lccmd_to_mcu = (!foton_emergency_unlock_state() && !lccmd_in_prog) ? 1 : 0;
	lccmd_in_prog = lccmd_to_mcu ? 1 : lccmd_in_prog;
	if(lccmd_to_mcu == 1)
	{
		lccmd_bind_prog = 1;
		foton_lc_spi_cmd cmd;
		cmd.msgid = 0x04;
		cmd.usrlen = 1;
		cmd._04_pfm_type = *(data + 11); //操作类型;
		scom_tl_send_frame(SCOM_TL_CMD_LC_CMD, SCOM_TL_SINGLE_FRAME, 0, (unsigned char*) &cmd, 4 + cmd.usrlen);
	}
	 ulen = slen - 24;
	 
    *plen++ = ulen >> 8;
	
    *plen++ = ulen;
	
	sdata[slen] = ft_checksum(sdata + 2, slen - 2);
	
    slen++;

    pthread_mutex_lock(&send_mutex);
	
    res = socks_send(state->socket, sdata, slen, NULL);
	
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


void foton_engine_msg_check(CAN_MSG * pMsg)
{
    static unsigned long long timeout = 0;

    if (pMsg &&  ((pMsg->MsgID == 0x18FF12EF) || (pMsg->MsgID == 0x214)))
    {
        if (!foton_engine_msg)
            log_e(LOG_FOTON, "....The VCU did not shut off");
        foton_engine_msg = 1;
        timeout = tm_get_time();
    }
    else if (tm_get_time() > timeout + 3000)
    {
        if(foton_engine_msg)
            log_e(LOG_FOTON,"....The VCU did shut off");
        foton_engine_msg = 0;
    }
}

static int ft_hand_lock_cmd(ft_stat_t *state,uint8_t *data,int len) //下行id 05
{
	uint8_t sdata[1024], *plen;

	int slen, ulen, res;
	
	int lccmd_to_mcu = 0;
	
	memset(sdata, 0, sizeof(sdata));

    slen = ft_pack_head(0x83, 0x01, sdata);   //应答

	plen = sdata + slen;
	
 	slen += 2;   //预留自已消息体长度
	
    memcpy(sdata + slen, data + 2 , TIMESTAMP_LENGTH); //时间

	memcpy(lock_timestamp,data + 2 , TIMESTAMP_LENGTH);

	cfg_set_para(CFG_ITEM_LOCK_LOCK_TIMESTAMP, lock_timestamp, sizeof(lock_timestamp));
    
  	slen += TIMESTAMP_LENGTH;
	
	sdata[slen++] = 0x05;  //应答ID

	sdata[slen++] = *(data + 11); //操作类型
	
	if(foton_emergency_unlock_state() == 1) //紧急解锁中
	{	
		if(*(data + 11) == 1)  //解锁
		{
			sdata[slen++] = 0;  //执行成功
			lccmd_to_mcu = 0;
			foton_reset_emergency_unlock();//紧急就锁状态清掉
		}
		else    //上锁
		{
			sdata[slen++] = 9;  //已有指令在执行中
			lccmd_to_mcu = 0;
		}
	}
	else 
	{
		log_o(LOG_FOTON,"*(data + 12) * 256 + *(data + 13) = %d",*(data + 12) * 256 + *(data + 13));
		
		lccmd_to_mcu = (!foton_emergency_unlock_state() && !lccmd_in_prog) ? 1 : 0;
		
		if(lccmd_to_mcu == 0 )
		{
			
			if((*(data + 11) == 1 || *(data + 11) == 0 || *(data + 11) == 4) && (lccmd_bind_prog == 0) && (lccmd_llock_prog == 0))
			{
				sdata[slen++] = 1;  //执行中
				lccmd_to_mcu = 1;
			}
			else
			{
				sdata[slen++] = 9;  //已有指令在执行中
			}
		}
		else if(*(data + 11) == 0 || *(data + 11) == 4)
		{
			if(*(data + 12) * 256 + *(data + 13) >= 0  && *(data + 12) * 256 + *(data + 13) <= 90)
			{
				sdata[slen++] = 1;  //执行中
				lccmd_to_mcu = 1;
			}
			else
			{
				sdata[slen++] = 12;  //车速不合理
				lccmd_to_mcu = 0;
				log_e(LOG_FOTON,"Unreasonable speed........!");
			}
		}
		else if(*(data + 11) == 2 || *(data + 11) == 3)
		{
			 log_e(LOG_FOTON, "foton_engine_msg:%d,kl15:%d", foton_engine_msg, dev_get_KL15_signal());
             if (foton_engine_msg || (foton_engine_msg == 0 && dev_get_KL15_signal()))
             {
                 sdata[slen++] = 11;//车辆非熄火状态
                 lccmd_to_mcu = 0;
				 log_e(LOG_FOTON,"The vehicle is not stalled........!");
             }
			 else
		 	{
		 		sdata[slen++] = 1;  //执行中
				lccmd_to_mcu = 1;
				lccmd_llock_prog = 1;  //立即锁车、立即解锁执行中
			}
		}
		else
		{
			sdata[slen++] = 1;  //执行中
			lccmd_to_mcu = 1;
		}
	}
	lccmd_in_prog = lccmd_to_mcu ? 1 : lccmd_in_prog;
	if(lccmd_to_mcu == 1)
	{
		foton_lc_spi_cmd cmd;
		cmd.msgid = 0x05;
		cmd.usrlen = 4;
		cmd._05_pfm_type = *(data + 11); //操作类型
		cmd._05_limit_max += *(data + 12) * 256;
		cmd._05_limit_max += *(data + 13);     //限定速度
		cmd._05_limit_type = *(data + 14);     //限定类型 
		lock_flowid = *(data + 15) * 256;
		lock_flowid += *(data + 16);
		log_o(LOG_FOTON,"lock_flowid = %d",lock_flowid);
		scom_tl_send_frame(SCOM_TL_CMD_LC_CMD, SCOM_TL_SINGLE_FRAME, 0, (unsigned char*) &cmd, 4 + cmd.usrlen);
	}
	ulen = slen - 24;
	 
    *plen++ = ulen >> 8;
	
    *plen++ = ulen;
	
	sdata[slen] = ft_checksum(sdata + 2, slen - 2);
	
    slen++;

    pthread_mutex_lock(&send_mutex);
	
    res = socks_send(state->socket, sdata, slen, NULL);
	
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
static int ft_hand_req_vcustatus(ft_stat_t *state,uint8_t *data,int len) //下行id 06
{
	memcpy(vcustate_timestamp,data+2,6);
	foton_lc_spi_cmd cmd;
	cmd.msgid = 0x06;
	cmd.usrlen = 1;
	cmd._05_pfm_type = 0; //操作类型
	scom_tl_send_frame(SCOM_TL_CMD_LC_CMD, SCOM_TL_SINGLE_FRAME, 0, (unsigned char*) &cmd, 4 + cmd.usrlen);
	return 0;
}

static int ft_hand_req_key(ft_stat_t *state,uint8_t *data,int len) //下行id 07
{
	memcpy(query_key_timestamp,data+2,6);
	foton_lc_spi_cmd cmd;
	cmd.msgid = 0x07;
	cmd.usrlen = 0;
	scom_tl_send_frame(SCOM_TL_CMD_LC_CMD, SCOM_TL_SINGLE_FRAME, 0, (unsigned char*) &cmd, 4 + cmd.usrlen);
	return 0;
}

int ft_hand_resp_query_key(ft_stat_t *state,foton_lc_spi_cmd *result)
{
	uint8_t sdata[1024], *plen;

	int slen, ulen, res;
	
	memset(sdata, 0, sizeof(sdata));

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

	res = socks_send(state->socket, sdata, slen, NULL);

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

static int ft_hand_setup_key(ft_stat_t *state,uint8_t *data,int len) //下行id 08
{
	uint8_t sdata[1024],*plen;

	int slen,ulen, res;

	uint32_t length;
	
	memset(sdata, 0, sizeof(sdata));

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
	
		res = socks_send(state->socket, sdata, slen, NULL);
	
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
		cfg_set_para(CFG_ITEM_EVENT_LOCKKEY, (void *)data, length);
	
		foton_lc_spi_cmd cmd;
		cmd.msgid = 0x08;
		cmd.usrlen = 8;
		memcpy(cmd._08_key,data,length);
		scom_tl_send_frame(SCOM_TL_CMD_LC_CMD, SCOM_TL_SINGLE_FRAME, 0, (unsigned char*) &cmd, 4 + cmd.usrlen);
		lckey_in_prog = 1;
	}
	
	
	return 0;
}


int ft_handle_lock(ft_stat_t *state, uint8_t *data, int len)
{
	lc_state = state;
	uint8_t cmdid;
	cmdid = *(data+8);
	switch(cmdid)
	{
		case 0x01:
			log_o(LOG_FOTON,"receive setup cmd");
			ft_hand_setup_para(state,data,len);
			break;
		case 0x02:
			log_o(LOG_FOTON,"receive check all para");
			ft_hand_query_all_para(state,data,len);
			break;
		case 0x03:
			log_o(LOG_FOTON,"receive specify para");
			ft_hand_query_Specify_para(state,data,len);
			break;
		case 0x04:
			log_o(LOG_FOTON,"receive bind cmd");
			ft_hand_bind_cmd(state,data,len);
			break;
		case 0x05:
			log_o(LOG_FOTON,"receive lockcar cmd");
			ft_hand_lock_cmd(state,data,len);
			break;
		case 0x06:
			log_o(LOG_FOTON,"receive status sync cmd");
			ft_hand_req_vcustatus(state,data,len);
			break;
		case 0x07:
			log_o(LOG_FOTON,"receive check key cmd");
			ft_hand_req_key(state,data,len);
			break;
		case 0x08:
			log_o(LOG_FOTON,"receive receivr key cmd");
			ft_hand_setup_key(state,data,len);
			break;
		default:
            log_i(LOG_FOTON, "receive unknown lock packet");
            break;
	}
	return 0;
}

int foton_msg_data_resp_key(ft_stat_t *state,foton_lc_spi_cmd *result)
{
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
		
	res = socks_send(state->socket, sdata, slen, NULL);

	protocol_dump(LOG_FOTON, "FOTON", sdata, slen, 1);
	
	if (res < 0)
	{
		log_e(LOG_FOTON, "socket send error, reset protocol");
		if( result != NULL)
		{
			foton_lc_rpt_put(result);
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

int foton_msg_data_resp_vcustate(ft_stat_t *state,foton_lc_spi_cmd *result)
{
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
		
	res = socks_send(state->socket, sdata, slen, NULL);

	protocol_dump(LOG_FOTON, "FOTON", sdata, slen, 1);
	
	if (res < 0)
	{
		log_e(LOG_FOTON, "socket send error, reset protocol");
		if( result != NULL)
		{
			foton_lc_rpt_put(result);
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

/*************上行01 02 03 04 05 06***************/
int foton_msg_data(ft_stat_t *state,foton_lc_spi_cmd *result)
{
	uint8_t sdata[1024], *plen,*p;

	int slen, ulen,len, res;

	RTCTIME time;
	
	memset(sdata, 0, sizeof(sdata));

    slen = ft_pack_head(0x0B, 0xFE, sdata);   //应

	plen = sdata + slen;
	
 	slen += 2;   //预留自已消息体长度

	sdata[slen++] = FOTON_LC_MAJOR_VER;

	sdata[slen++] = FOTON_LC_MINOR_VER;

	tm_get_abstime(&time);
	
	sdata[slen++] = time.year - 2000;
    sdata[slen++] = time.mon;
    sdata[slen++] = time.mday;
    sdata[slen++] = time.hour;
    sdata[slen++] = time.min;
    sdata[slen++] = time.sec;

	switch(result->msgid - 0xF0)
	{
		case 0x01:
		{
			unsigned int cfglen = 0;
			sdata[slen++] = 0x01;
			sdata[slen++] = 0;
			sdata[slen++] = 9;
			log_o(LOG_FOTON,"result->_F1_pfm_type = %d",result->_F1_pfm_type);
			log_o(LOG_FOTON,"result->_F1_pfm_rst = %d",result->_F1_pfm_rst);
			if((result->_F1_pfm_type == 0) || (result->_F1_pfm_type == 1))
			{
				cfglen = 6;
				cfg_get_para(CFG_ITEM_LOCK_BIND_TIMESTAMP, bind_timestamp, &cfglen);
				memcpy(sdata+slen,bind_timestamp,6);
				slen += 6;
				sdata[slen++] = 0x04;
			}
			else if((result->_F1_pfm_type == 2) || (result->_F1_pfm_type == 3)|| (result->_F1_pfm_type == 4)||  \
				    (result->_F1_pfm_type == 5) || (result->_F1_pfm_type == 6) || (result->_F1_pfm_type == 7))
			{
				cfglen = 6;
				cfg_get_para(CFG_ITEM_LOCK_LOCK_TIMESTAMP, lock_timestamp, &cfglen);
				memcpy(sdata+slen,lock_timestamp,6);
				slen += 6;
				sdata[slen++] = 0x05;
			}
			else
			{
				return 0;
			}
			sdata[slen++] =  result->_F1_pfm_type;
			sdata[slen++] = result->_F1_pfm_rst;
		}
		break;
		case 0x02:
		{
			sdata[slen++] = 0x02;
			sdata[slen++] = 0;
			sdata[slen++] = 11;
			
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
		case 0x04:
		{
			sdata[slen++] = 0x04;
			sdata[slen++] = 0;
			sdata[slen++] = 2;
			log_o(LOG_FOTON,"result->_F4_pfm_type = %d",result->_F4_pfm_type);
			log_o(LOG_FOTON,"result->_F4_pfm_rst = %d",result->_F4_pfm_rst);
			sdata[slen++] = result->_F4_pfm_type;
			sdata[slen++] = result->_F4_pfm_rst;
		}
		break;
		case 0x05:
		{
			sdata[slen++] = 0x05;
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
			sdata[slen++] = 0x06;
			sdata[slen++] = 0;
			sdata[slen++] = 2;
			log_o(LOG_FOTON,"result->_F6_lock_state = %d",result->_F6_lock_state);
			log_o(LOG_FOTON,"result->_F6_tbox_state = %d",result->_F6_tbox_state);
			sdata[slen++] = result->_F6_lock_state;
			sdata[slen++] = result->_F6_tbox_state;
		}
		break;
		case 0x03:
		{
			uint32_t length;

			sdata[slen++] = 0x03; //消息ID = 3

			p = sdata + slen;

			slen += 2;
			
			memcpy(sdata+slen,ft_vin,17);

			slen += 17;

			sdata[slen++] = 8; //秘钥长度

			uint8_t key[8];

			length = 8;

			cfg_get_para(CFG_ITEM_EVENT_LOCKKEY, key, &length);

			memcpy(sdata+slen,key,length);
			
			slen += length;

			sdata[slen++] = 4;

			uint16_t time = 0; //参数总数为4个

			length = 2;

			cfg_get_para(CFG_ITEM_EVENT_LCKTIME, &time, &length);

			sdata[slen++] = 0xF0;

			sdata[slen++] = 0x01;

			sdata[slen++] = 2;

			sdata[slen++] = time >> 8;

			sdata[slen++] = time;

			//sdata[slen++] = 0xFF;

			//sdata[slen++] = 0xFF;

			uint8_t lock_type = 0;

			length = 1;

			cfg_get_para(CFG_ITEM_EVENT_LOCKTYPE, &lock_type, &length);

			sdata[slen++] = 0xF0;

			sdata[slen++] = 0x02;

			sdata[slen++] = 0x01;

			//sdata[slen++] = lock_type;

			sdata[slen++] = 1;  //VCU锁车
			
			uint8_t vcu_num[32];

			length = 32;

			cfg_get_para(CFG_ITEM_EVENT_VCUNUM, vcu_num, &length);

			sdata[slen++] = 0xF0;

			sdata[slen++] = 0x03;

			sdata[slen++] = (uint8_t)strlen((char *)vcu_num);

			memcpy(sdata+slen,vcu_num,strlen((char *)vcu_num));

			slen += strlen((char *)vcu_num);

			uint8_t lock_id[8];

			length = 8;

			cfg_get_para(CFG_ITEM_EVENT_LOCKKEY, lock_id,  &length);

			sdata[slen++] = 0xF0;

			sdata[slen++] = 0x04;
				
			sdata[slen++] = 4;

			memcpy(sdata+slen,lock_id,4);

			slen += 4;

			len = slen - 35;
			
		    *p++ = len >> 8;
	
    		*p++ = len;
		}
		break;
	}
	
	ulen = slen - 24;
	 
    *plen++ = ulen >> 8;
	
    *plen++ = ulen;
	
	sdata[slen] = ft_checksum(sdata + 2, slen - 2);
		
	slen++;
	
	pthread_mutex_lock(&send_mutex);
		
	res = socks_send(state->socket, sdata, slen, NULL);

	protocol_dump(LOG_FOTON, "FOTON", sdata, slen, 1);
	
	if (res < 0)
	{
		log_e(LOG_FOTON, "socket send error, reset protocol");
		if( result != NULL)
		{
			foton_lc_rpt_put(result);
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
    else
    {
        log_i(LOG_FOTON, "receive mcu trail_event(%02X)!", tl_hdr->msg_type);
    }

    switch ((tl_hdr->msg_type))
    {
        case SCOM_TL_CMD_LC_SYNC_ACK:
        {
            foton_lc_spi_cmd *data = (foton_lc_spi_cmd*) &msg[sizeof(SCOM_TL_MSG_HDR)];

            switch (data->msgid)
            {
  				case 0xF1: //终端主动上报VCU状态
				case 0xF2: //终端主动上报VCU状
				case 0xF4:
				case 0xF5:
				case 0xF6:
				case 0xF7:
				//case 0xF8:
				case 0xF9:
				{
				 	log_o(LOG_FOTON,"data->msgid = 0x%04x",data->msgid);
                    if (data->usrlen > sizeof(data->usrdat))
                    {
                        log_e(LOG_FOTON, "invalid message len,msgid:0x%04X,usrlen:%d", data->msgid, data->usrlen);
                    }
                    else
                    {
              			if(data->msgid == 0xF1)
              			{
              				//if((data->_F1_pfm_type == 2) &&(data->_F1_pfm_rst == 0))
              				{
              					foton_lc_sync_msg msg;
								msg.flowid = lock_flowid;
								memcpy(&msg.cmd, data, sizeof(foton_lc_spi_cmd));
								//同步给紧急解锁模块
								foton_emergency_unlock_datesync(&msg);
              				}
							if((data->_F1_pfm_type == 0 || data->_F1_pfm_type == 1) && data->_F1_pfm_rst == 0)
							{
								lccmd_bind_prog = 0;
							}
							if((data->_F1_pfm_type == 5 || data->_F1_pfm_type == 6) && data->_F1_pfm_rst == 0)
							{
								lccmd_llock_prog = 0;
							}
							lccmd_in_prog = data->_F1_pfm_rst == 1 ? 1 : 0;
              			}
					    foton_lc_rpt_put(data);
						
                        if (log_rpt_info)
                        {
                            log_o(LOG_FOTON, "........receive message from mcu msgid:0x%04X", data->msgid);
                            foton_lcrpt_info(0, NULL);
                        }
                    }
                }
				break;
				case 0xF8:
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
						foton_lc_rpt_put(data);
					}
				}
                default:
                    log_e(LOG_FOTON, "invalid message,msgid:0x%04X", data->msgid);
                break;
            }
        }
        break;

        default:
            log_e(LOG_FOTON, "invalid message,msgtype:%02x", tl_hdr->msg_type);
         break;
    }

    return 0;
}

int foton_lc_04(int argc, const char **argv)
{
	unsigned int Req;
	foton_lc_spi_cmd cmd;
	
    if (argc != 1)
    {
        shellprintf(" usage: HOZON_PP_Setsuspend <xcall req>\r\n");
        return -1;
    }
	
	sscanf(argv[0], "%u", &Req);
	
	cmd.msgid = 0x04;
	cmd.usrlen = 1;
	cmd._04_pfm_type = Req;
	scom_tl_send_frame(SCOM_TL_CMD_LC_CMD, SCOM_TL_SINGLE_FRAME, 0, (unsigned char*) &cmd, 4 + cmd.usrlen);
	return 0;
}

int foton_lc_05(int argc, const char **argv)
{
	unsigned int Req,speed;
	foton_lc_spi_cmd cmd;
	
    if (argc != 2)
    {
        shellprintf(" usage: HOZON_PP_Setsuspend <xcall req>\r\n");
        return -1;
    }
	
	sscanf(argv[0], "%u", &Req);
	sscanf(argv[1], "%u", &speed);
	
	cmd.msgid = 0x05;
	cmd.usrlen = 4;
	cmd._05_pfm_type = Req;
	cmd._05_limit_max = 0; 
	cmd._05_limit_type = 0;

	if(Req == 4 || Req == 3)
	{
		cmd._05_limit_max = speed; 
	}
	scom_tl_send_frame(SCOM_TL_CMD_LC_CMD, SCOM_TL_SINGLE_FRAME, 0, (unsigned char*) &cmd, 4 + cmd.usrlen);
	return 0;
}

int foton_lc_init(int phase)
{
    int ret = 0,i;

    switch (phase)
    {
	    case INIT_PHASE_INSIDE:
	        pthread_mutex_init(&lockcar_mutex, NULL);
	        pthread_mutex_init(&lccmd_mutex, NULL);
	        list_init(&lcrptlst_free);
	        list_init(&lcrptlst_used);
	        memset(lc_rpt_mem, 0, sizeof(lc_rpt_mem));
	        for (i = 0; i < ARRAY_SZ(lc_rpt_mem); i++)
	        {
	            list_add_tail(&lcrptlst_free, &lc_rpt_mem[i].link);
	        }
	        break;
	    case INIT_PHASE_RESTORE:
	        break;
	    case INIT_PHASE_OUTSIDE:
	        //注册spi数据接收处理接口
	        ret = scom_tl_reg_proc_fun(SCOM_TL_CHN_FOTON, foton_scom_msg_proc);
			ret |= shell_cmd_register("foton_lc_04", foton_lc_04, "foton_lc_04 test");
	        ret |= shell_cmd_register("foton_lc_05", foton_lc_05, "foton_lc_05 test");
			
	        break;
	    default:
	        break;
    }

    return ret;
}
void foton_reset_lock_flag(void)
{
	lccmd_in_prog = 0;
	lckey_in_prog = 0;
	lccmd_bind_prog = 0;
	lccmd_llock_prog = 0;
}
void foton_set_flowid(void)
{
	lock_flowid = foton_get_flowid_id();
}