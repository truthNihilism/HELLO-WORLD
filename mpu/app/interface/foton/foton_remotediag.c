#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>	
#include <pthread.h>
#include <sys/time.h>
#include <limits.h>    
#include "foton_remotediag.h"  
#include "foton.h"
#include "sock_api.h"
#include "list.h"
#include "dev_api.h"
#include "poweron_ecu_diag.h"
#include "foton_api.h"
#include "dev.h"

#ifdef FUNC_CAR_38


#define UDS_REMOATEDIAG_RESPONSE_22     0x62

/*****************uds*************/
static pthread_mutex_t uds_mutex = PTHREAD_MUTEX_INITIALIZER; 
static pthread_cond_t  uds_cond1 = PTHREAD_COND_INITIALIZER; 
static pthread_cond_t  uds_cond2 = PTHREAD_COND_INITIALIZER;  
static int     uds_size, uds_code;
static int uds_state;
#define FOTA_UDS_TIMEOUT    3
static const unsigned char nrc_table[11]={0x00,0x01,0x02,0x03,0x04,0x12,0x13,0x22,0x31,0x33,0x7F}; // 否定响应码
enum
{
    UDS_STATE_IDLE,    
    UDS_STATE_OPEN,
    UDS_STATE_WAIT_OPEN,
    UDS_STATE_WAIT_SERV,
};

static UDS_T *uds_client;
static int uds_srv_id;
static int uds_sub_fun;
static int uds_req_id;
static UDS_T *uds_client;

static int uds_state;
static uint8_t uds_data[512];

static const remotediag_block_info_t remotediag_block_info_old[OLD_BLOCK_MAX] = 
{
    {VCU_BLOCK,0x00,0x00,0x7E2,0x7EA},
    {BMS_BLOCK,0x00,0x00,0x7E1,0x7E9},
    {MCU_BLOCK,0x00,0x00,0x724,0x7A4},
    {3,0x00,0x00,0x00,0x00},
    {4,0x00,0x00,0x00,0x00},
    {TBOX_BLOCK,0x00,0x01,0x782,0x78A},
};
static const remotediag_block_info_t remotediag_block_info_new[NEW_BLOCK_MAX] = 
{
    {DEFINE_BLOCK,0x00,0x01,0x76B,0x701},{DEFINE_BLOCK,0x00,0x01,0x763,0x703},
    {DEFINE_BLOCK,0x00,0x01,0x766,0x706},{DEFINE_BLOCK,0x00,0x01,0x767,0x707},
    {DEFINE_BLOCK,0x00,0x01,0x719,0x709},{DEFINE_BLOCK,0x00,0x01,0x702,0x712},
    {DEFINE_BLOCK,0x00,0x01,0x740,0x748},{DEFINE_BLOCK,0x00,0x01,0x742,0x74A},
    {DEFINE_BLOCK,0x00,0x01,0x743,0x74B},{DEFINE_BLOCK,0x00,0x01,0x750,0x758},
    {DEFINE_BLOCK,0x00,0x01,0x772,0x77A},{DEFINE_BLOCK,0x00,0x01,0x780,0x788},
    {DEFINE_BLOCK,0x00,0x01,0x781,0x789},{DEFINE_BLOCK,0x00,0x01,0x712,0x792},
    {DEFINE_BLOCK,0x00,0x01,0x793,0x79B},{DEFINE_BLOCK,0x00,0x01,0x7A1,0x7A9},
    {DEFINE_BLOCK,0x00,0x01,0x7A3,0x7AB},{DEFINE_BLOCK,0x00,0x01,0x7A4,0x7AC},
    {DEFINE_BLOCK,0x00,0x01,0x7B0,0x7B8},{DEFINE_BLOCK,0x00,0x01,0x764,0x704},
	{DEFINE_BLOCK,0x00,0x01,0x7B2,0x7BA},{DEFINE_BLOCK,0x00,0x01,0x7B6,0x7BE},
    {DEFINE_BLOCK,0x00,0x01,0x7C0,0x7C8},{DEFINE_BLOCK,0x00,0x01,0x7C2,0x7CA},
    {DEFINE_BLOCK,0x00,0x01,0x771,0x779},{DEFINE_BLOCK,0x00,0x01,0x7C3,0x7CB},
    {DEFINE_BLOCK,0x00,0x01,0x7E0,0x7E8},{DEFINE_BLOCK,0x00,0x00,0x7E3,0x7EB},
    {DEFINE_BLOCK,0x00,0x00,0x7E4,0x7EC},{DEFINE_BLOCK,0x00,0x00,0x7E5,0x7ED},
    {DEFINE_BLOCK,0x00,0x00,0x7E6,0x7EE},{DEFINE_BLOCK,0x00,0x01,0x7F1,0x7F9},
	{DEFINE_BLOCK,0x00,0x01,0x793,0x79B},{DEFINE_BLOCK,0x00,0x01,0x753,0x75B},
	{DEFINE_BLOCK,0x00,0x01,0x7A5,0x7AD},
    {DEFINE_BLOCK,0x00,0x01,0x18DA0BF1,0x18DAF10B},{DEFINE_BLOCK,0x00,0x01,0x18DA2AF1,0x18DAF12A},
    {DEFINE_BLOCK,0x00,0x01,0x18DA2FF1,0x18DAF12F},{DEFINE_BLOCK,0x00,0x01,0x18DAE8F1,0x18DAF1E8},
    {DEFINE_BLOCK,0x00,0x01,0x18DA0BF9,0x18DAF90B},{DEFINE_BLOCK,0x00,0x01,0x18DA13F9,0x18DAF913},
    {DEFINE_BLOCK,0x00,0x01,0x18DA17F9,0x18DAF917},{DEFINE_BLOCK,0x00,0x01,0x18DA1DF9,0x18DAF91D},
    {DEFINE_BLOCK,0x00,0x01,0x18DA2FF9,0x18DAF92F},{DEFINE_BLOCK,0x00,0x01,0x18DA33F9,0x18DAF933},
    {DEFINE_BLOCK,0x00,0x01,0x18DA50F9,0x18DAF950},{DEFINE_BLOCK,0x00,0x01,0x18DAECF9,0x18DAF9EC},
    {DEFINE_BLOCK,0x00,0x01,0x18DA00FA,0x18DAFA00},{DEFINE_BLOCK,0x00,0x01,0x18DA10FA,0x18DAFA10},
    {DEFINE_BLOCK,0x00,0x01,0x18DA33FA,0x18DAFA33},
};

const unsigned short vcu_dtc_did[49][2] = 
{
   {0xA001,0x01},{0xA002,0x02},
   {0xA003,0x04},{0xA004,0x02},
   {0xE781,0x08},{0xE782,0x05},
   {0xE784,0x06},{0xE800,0x02},
   {0xE783,0x05},{0xE801,0x04},
   {0xE785,0x02},{0xE789,0x04}, 
   {0xE78A,0x09},{0xE78B,0x01},
   {0xE78C,0x02},{0xE790,0x01},
   {0xE796,0x02},{0xE78D,0x1A},
   {0xE748,0x15},{0xE747,0x07},
   {0xE793,0x01},{0xE794,0x03},
   {0xE795,0x01},{0xE78E,0x01},
   {0xE749,0x01},{0xE797,0x01},{0xE798,0x01},
   {0xE796,0x01},{0xE799,0x01},
   {0xE79A,0x01},{0xE780,0x02},
   {0xE824,0x06},{0xE820,0x0A},
   {0xE821,0x05},{0xE822,0x02},
   {0xE823,0x02},{0xE750,0x04},
   {0xE751,0x02},{0xE754,0x02},
   {0xE823,0x02},{0xE752,0x1C},
   {0xE75A,0x03},{0xE75C,0x04},
   {0xE760,0x06},{0xE753,0x01},
   {0xE756,0x01},{0xE747,0x07},
   {0xE75D,0x06},{0xE75E,0x06}
};
const unsigned short bms_dtc_did[37][2] = 
{
 {0xE330,0x04},{0xE331,0x01},
 {0xE332,0x01},{0xE333,0x04},
 {0xE334,0x02},{0xE335,0x04},
 {0xE336,0x04},{0xE337,0x03},
 {0xE338,0x03},{0xE339,0x01},
 {0xE33A,0x02},{0xE33B,0x01},
 {0xE33C,0x02},{0xE33D,0x02},
 {0xE33E,0x02},{0xE33F,0x01},
 {0xE340,0x01},{0xE341,0x01},
 {0xE342,0x01},{0xE343,0x02},
 {0xE344,0x02},{0xE345,0x02},
 {0xE346,0x01},{0xE347,0x01},
 {0xE348,0x01},{0xE349,0x01},
 {0xE34A,0x02},{0xE34B,0x02},
 {0xE34C,0x01},{0xE34D,0x01},
 {0xE34E,0x02},{0xE34F,0x01},
 {0xE350,0x04},{0xE351,0x01},
 {0xE352,0x01},{0xE353,0x02},
 {0xE354,0x04} 
};

const unsigned short mcu_dtc_did[37][2]=
{ 
 {0xE535,0x02},{0xE536,0x02},
 {0xE537,0x02},{0xE538,0x02},
 {0xE539,0x01},{0xE53A,0x01},
 {0xE53B,0x02},{0xE53C,0x02},
 {0xE53D,0x02},{0xE53E,0x02},
 {0xE53F,0x02},{0xE540,0x02},
 {0xE541,0x02},{0xE542,0x02},
 {0xE543,0x02},{0xE544,0x02},
 {0xE545,0x02},{0xE546,0x02},
 {0xE547,0x02},{0xE548,0x02},
 {0xE549,0x02},{0xE54A,0x02},
 {0xE54B,0x01},{0xE54C,0x01},
 {0xE54D,0x01},{0xE54E,0x01},
 {0xE54F,0x01},{0xE550,0x01},
 {0xE551,0x01},{0xE552,0x01},
 {0xE553,0x01},{0xE554,0x01},
 {0xE555,0x01},{0xE556,0x01},
 {0xE557,0x02},{0xE558,0x01}
};

/***************uds end*********/

// pthread_mutex_t remotediag_mutex;

#define REMOTEDIAG_LOCK() pthread_mutex_lock(&send_mutex)
#define REMOTEDIAG_UNLOCK() pthread_mutex_unlock(&send_mutex)

//static list_t rmlst_free;
//static list_t rmlst_used;

//static foton_remotediag_rpt_t remotediag_rpt_mem[32];


static REMOTEDIAG_STATUS remotediag_status = REMOTEDIAG_IDLE;
static FOTON_REMOTEDIAG_REQUEST foton_diag_rq_data;
static FOTON_ECU_SEV14 foton_ecu_sev14[10];  // 2024/10/08 新增需求 2024/11/4 与客户沟通最大值目前支持50个
static FOTON_ECU_SEV19H2 foton_ecu_sev19h2[10];
static FOTON_ECU_SEV19H4 foton_ecu_sev19h4[10];
static FOTON_ECU_SEV22 foton_ecu_sev22[REMOTEDIAG_22SERV_DID_MAX];


static FOTON_REMOTEDIAG_RESPONE foton_diag_rsp_data;
//static FOTON_ECU_SEV14_RSP foton_ecu_sev14_rsp[10];
static FOTON_ECU_SEV19H2_RSP foton_ecu_sev19h2_rsp[10];
static FOTON_ECU_SEV19H4_RSP foton_ecu_sev19h4_rsp[10];
static FOTON_ECU_SEV22_RSP foton_ecu_sev22_rsp[REMOTEDIAG_22SERV_DID_MAX];

static unsigned char remotediag_nrc_code[MAX_ECU_NUMBER] = {0};
static unsigned char remotediag_report_type = 0;
static unsigned char preremotediag_nrc_code = 0;
static int remotediag_uds_code = 0;
static unsigned char remotediag_rsp_sid = 0;
static unsigned char remotediag_report_busy_type = 0;// 1:have other diagnose doing report tsp busy , 0: do nothing

static int remoteDiag_uds_serv_14h(int port,int ecu_pid,int ecu_rid,unsigned char *subfun,char *response_data,int *response_len,unsigned char FillValue);
static int remoteDiag_uds_serv_19h2(int port,int ecu_pid,int ecu_rid,unsigned char *subfun,char *response_data,int *response_len,unsigned char FillValue);
static int remoteDiag_uds_serv_19h4(int port,int ecu_pid,int ecu_rid,unsigned char *subfun,char *response_data,int *response_len,unsigned char FillValue);
static int remoteDiag_uds_serv_22h(int port,int ecu_pid,int ecu_rid,unsigned char *subfun,char *response_data,int *response_len,unsigned char FillValue);

static unsigned char remote_diag_rq_time[6] = {0};
static unsigned char remote_diag_rq_busy_time[6] = {0};

extern unsigned int Uds_Get_Dtc_data(unsigned char* data);
extern int ft_pack_head(int type, int dir, uint8_t *buf);
extern int ft_checksum(uint8_t *data, int len);
extern unsigned char uds_l_result();

enum
{
   REMOTEDIAG_UDS_14SERV, 
   REMOTEDIAG_UDS_19H2SERV, 
   REMOTEDIAG_UDS_19h4SERV, 
   REMOTEDIAG_UDS_22SERV, 
   REMOTEDIAG_UDS_SERV_LIST_MAX,
};

const REMOTEDIAG_UDS_sERV_LIST RemoteDiag_Uds_Serv_List[REMOTEDIAG_UDS_SERV_LIST_MAX] = 
{
    {UDS_CLEARDTCINFO_SERV14 , &remoteDiag_uds_serv_14h},
    {UDS_READDTCINFO_SERV19H2  , &remoteDiag_uds_serv_19h2},
    {UDS_READDTCINFO_SERV19H4  , &remoteDiag_uds_serv_19h4},
    {UDS_READDIDINFO_SERV22  , &remoteDiag_uds_serv_22h},

};
unsigned char remotediag_get_rsp_sid()
{
	return remotediag_rsp_sid;
}
int remotediag_get_uds_code()
{
	return remotediag_uds_code;
}
static unsigned char remotediag_get_kl15()
{
   return  dev_get_KL15_signal();
}

static unsigned int remotediag_find_ecu_resp_canid(unsigned int req_canid)
{
    static unsigned int resp_canid = 0;
    static unsigned int request_canid = 0;
    unsigned char i = 0;
    if(request_canid == req_canid)
    {
        return resp_canid;
    }
    else
    {
        request_canid = req_canid;
    }

    for(i = 0 ; i < NEW_BLOCK_MAX ; ++i)
    {
        if(remotediag_block_info_new[i].req_canid == request_canid)
        {
            resp_canid = remotediag_block_info_new[i].resp_canid;
            break;
        }
    }

	if(i >= NEW_BLOCK_MAX)
	{
		resp_canid = 0;
	}

    return resp_canid;
}

static unsigned char remotediag_find_ecu_resp_canport(unsigned int req_canid)
{
    if(dev_get_part_no() == L179400000092)//image number is 92 ,default port is can2(1)
    {
        return 1;
    }
    static unsigned char remotediag_can_port = 0;
    static unsigned int request_canid = 0;
    unsigned char i = 0;
    if(request_canid == req_canid)
    {
        return remotediag_can_port;
    }
    else
    {
        request_canid = req_canid;
    }

    for(i = 0 ; i < NEW_BLOCK_MAX ; ++i)
    {
        if(remotediag_block_info_new[i].req_canid == request_canid)
        {
            remotediag_can_port = remotediag_block_info_new[i].can_port;
            break;
        }
    }
	
	if(i >= NEW_BLOCK_MAX)
	{
		remotediag_can_port = 0;
	}

    return remotediag_can_port;
}
/********************list start********************/
#if 0
static foton_remotediag_rpt_t* foton_remotediag_rpt_get()
{
    list_t *node;
    foton_remotediag_rpt_t *rpt = NULL;

    REMOTEDIAG_LOCK();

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

    REMOTEDIAG_UNLOCK();

    return rpt;
}

static int foton_remotediag_rpt_put(foton_lc_spi_cmd *msg)
{
    list_t *node;
    foton_lc_rpt_t *rpt = NULL;

   REMOTEDIAG_LOCK();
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

     REMOTEDIAG_UNLOCK();

    return rpt ? 1 : 0;
}

static void foton_lst_add_tail(list_t *list, list_t *node)
{
    REMOTEDIAG_LOCK();
    list_add_tail(list, node);
    REMOTEDIAG_UNLOCK();
}
#endif


static int ft_remotediag_get_event_id(void)
{
    static int cont = 0;
    RTCTIME time;
    static int day = 0;
	tm_get_abstime(&time);
    
    if ((cont++ > 0xffffff)||(day != time.mday))
    {
        cont = 0;
    }
    day = time.mday;
    return cont;
}

/************************list end*****************/
//report
#if 1
int foton_msg_remotediag_data(ft_stat_t *state,unsigned char *data)
{
	uint8_t sdata[2048];
    unsigned char i = 0,m = 0,w = 0;
	int slen, res;
	int did_plen;
    int plen,mlen;
	//unsigned short data_len,data_len2;
    int flow_id = 0;
	unsigned char nrc_match_success = 0;
    unsigned int resp_canid = 0;
		
	RTCTIME time;
	unsigned int freeeze_data_len = 0;
	unsigned int dtc_data_len = 0;
	unsigned int did_data_len = 0;
	
	memset(sdata, 0, sizeof(sdata));

    slen = ft_pack_head(0x0E, 0xFE, sdata);  
	
	plen = slen;
    slen = slen + 2;
	#if 1
    tm_get_abstime(&time);
	sdata[slen++] = time.year - 2000;
    sdata[slen++] = time.mon;
    sdata[slen++] = time.mday;
    sdata[slen++] = time.hour;
    sdata[slen++] = time.min;
    sdata[slen++] = time.sec;
   #endif

	
    flow_id = ft_remotediag_get_event_id();
	sdata[slen++] = flow_id >> 16;//flowid
    sdata[slen++] = flow_id >> 8;
	sdata[slen++] = flow_id;
	
	sdata[slen++] = PROTOTCL_MAIN_VERSION;
	sdata[slen++] = PROTOTCL_MOJR_VERSION;

	
	sdata[slen++] = 0x81;
	sdata[slen++] = 0x01;

    mlen = slen;
    slen = slen + 2;
    #if 0
	tm_get_abstime(&time);
	
	sdata[slen++] = time.year - 2000;
    sdata[slen++] = time.mon;
    sdata[slen++] = time.mday;
    sdata[slen++] = time.hour;
    sdata[slen++] = time.min;
    sdata[slen++] = time.sec;
  #endif
    sdata[slen++] = remote_diag_rq_time[0];
    sdata[slen++] = remote_diag_rq_time[1];
    sdata[slen++] = remote_diag_rq_time[2];
    sdata[slen++] = remote_diag_rq_time[3];
    sdata[slen++] = remote_diag_rq_time[4];
    sdata[slen++] = remote_diag_rq_time[5];
	
	sdata[slen++] = remotediag_report_type;

    if(remotediag_report_type == 0)//diag messege report
    {      
		sdata[slen++] = foton_diag_rsp_data.packet_total_number >> 8;
		sdata[slen++] = foton_diag_rsp_data.packet_total_number; //packet_total_number
	    sdata[slen++] =  foton_diag_rsp_data.packet_seq_number >> 8;
	    sdata[slen++] = foton_diag_rsp_data.packet_seq_number;//packet_seq_number
	    sdata[slen++] = foton_diag_rsp_data.ecu_total_number; 	
		
		for(i = 0;i < foton_diag_rsp_data.ecu_total_number;i++)
		{
            
            sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[i].ecu_seq_number;  
			sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[i].ecu_id;  
			sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[i].ecu_attribute;  
            if(foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id == VCU_BLOCK || \
            foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id == BMS_BLOCK || \
            foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id == MCU_BLOCK || \
            foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id == TBOX_BLOCK)
            {
                // pid = remotediag_block_info_old[foton_diag_rsp_data.diag_ecu_info[i].ecu_id].req_canid;
                resp_canid = remotediag_block_info_old[foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id].resp_canid |\
                ( (dev_get_part_no() == L179400000092)?(1):(remotediag_block_info_old[foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id].can_port)) << 31;
            }
            else if(foton_diag_rsp_data.diag_ecu_info[i].ecu_id == DEFINE_BLOCK)
            {
                resp_canid = remotediag_find_ecu_resp_canid(foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_canid) |\
				remotediag_find_ecu_resp_canport(foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_canid) << 31;
            }
			log_i(LOG_FOTON,"resp_canid(%08x)",resp_canid);
            sdata[slen++] = ((resp_canid >> 24) & 0xFF);
            sdata[slen++] = ((resp_canid >> 16) & 0xFF);
            sdata[slen++] = ((resp_canid >> 8) & 0xFF);
            sdata[slen++] = ((resp_canid) & 0xFF);
            // if(foton_diag_rsp_data.diag_ecu_info[i].ecu_id == 0)
            // {
            //     sdata[slen++] = 0x00;  
            //     sdata[slen++] = 0x00;	
            //     sdata[slen++] = 0x07;
            //     sdata[slen++] = 0xEA;
            // }
            // else if(foton_diag_rsp_data.diag_ecu_info[i].ecu_id == 1)
            // {
            //     sdata[slen++] = 0x00;
            //     sdata[slen++] = 0x00;
            //     sdata[slen++] = 0x07;
            //     sdata[slen++] = 0xE9;
            // }
            // else if(foton_diag_rsp_data.diag_ecu_info[i].ecu_id == 2)
            // {
            //     sdata[slen++] = 0x00;
            //     sdata[slen++] = 0x00;
            //     sdata[slen++] = 0x07;
            //     sdata[slen++] = 0xA4;
            // }

				
			if(foton_diag_rsp_data.diag_sev == 0x14)
			{
			    if(foton_diag_rsp_data.diag_ecu_info[i].ok_or_not == SUCCESS)
			    {
			    	sdata[slen++] = 0x02 >>8;
				    sdata[slen++] = 0x02;
				
				    sdata[slen++] = 0x14;
					sdata[slen++] = 0x54;
			    }
				else  if(foton_diag_rsp_data.diag_ecu_info[i].ok_or_not == FAIL)
				{
			    	sdata[slen++] = 0x03 >>8;
				    sdata[slen++] = 0x03;
				
				    sdata[slen++] = 0x14;
					sdata[slen++] = 0x7F;
					if(remotediag_nrc_code[i] == 0xFF)
					{
					    sdata[slen++] = 0;	
					}
					else
					{
					   nrc_match_success = 0;
					   for(w = 0;w<11;w++)
					   {
                           if(remotediag_nrc_code[i] == nrc_table[w])
                           {
                               nrc_match_success = 1;
						   }
					   }
					   if(1 == nrc_match_success)
					   {
					       sdata[slen++] = remotediag_nrc_code[i];  
					   }
					   else  if(0 == nrc_match_success)
					   {
						   sdata[slen++] = 0x10;	
					   }
						 
					}
				}
					
			}
			else if(foton_diag_rsp_data.diag_sev == 0x19)
			{
			  if(foton_diag_rsp_data.diag_sev_sub == 0x02)
			  {
				if(foton_diag_rsp_data.diag_ecu_info[i].ok_or_not == SUCCESS)
		        {
					dtc_data_len = foton_ecu_sev19h2_rsp[i].dtc_data_len;
					
					sdata[slen++] = (dtc_data_len + 4) >>8;
					sdata[slen++] = (dtc_data_len + 4);
							  
					sdata[slen++] = 0x19;
					sdata[slen++] = 0x02;
					sdata[slen++] = 0x59;
					sdata[slen++] = 0x02;
					//sdata[slen++] = 0x09; // dtc_ypte;
	
					memcpy(sdata+slen,foton_ecu_sev19h2_rsp[i].dtc_data,dtc_data_len);
					slen = slen + dtc_data_len; 
				}
				else if(foton_diag_rsp_data.diag_ecu_info[i].ok_or_not == FAIL)
				{
 			       sdata[slen++] = 0x04 >>8;
 			       sdata[slen++] = 0x04;
 			
 			       sdata[slen++] = 0x19;
				   sdata[slen++] = 0x02;
 			       sdata[slen++] = 0x7F;	
				   if(0xFF == remotediag_nrc_code[i])
				   {
					   sdata[slen++] = 0;	 
				   }
				   else
				   {
				      nrc_match_success = 0;
					   for(w = 0;w<11;w++)
					   {
                           if(remotediag_nrc_code[i] == nrc_table[w])
                           {
                               nrc_match_success = 1;
						   }
					   }
					   if(1 == nrc_match_success)
					   {
					       sdata[slen++] = remotediag_nrc_code[i];  
					   }
					   else  if(0 == nrc_match_success)
					   {
						   sdata[slen++] = 0x10;	
					   }
				   }
				}
			  }
			  else if(foton_diag_rsp_data.diag_sev_sub == 0x04)
			  {
                 if(foton_diag_rsp_data.diag_ecu_info[i].ok_or_not == SUCCESS)
		         {
				    freeeze_data_len = foton_ecu_sev19h4_rsp[i].sev19h4_data[0].freeeze_data_len;
					
					sdata[slen++] = (freeeze_data_len+1) >>8;
					sdata[slen++] = freeeze_data_len+1;
							  
					sdata[slen++] = 0x19;
					sdata[slen++] = 0x04;
					sdata[slen++] = 0x01;//dtc_number/dtc/frezze_len/did_number
				    memcpy(sdata+slen,foton_ecu_sev19h4_rsp[i].sev19h4_data[0].freeeze_data,freeeze_data_len);
					slen = slen + freeeze_data_len;
				}
				else
				{
 			       sdata[slen++] = 0x07 >>8;
 			       sdata[slen++] = 0x07;
 			
 			       sdata[slen++] = 0x19;
				   sdata[slen++] = 0x04;
				   sdata[slen++] = foton_ecu_sev19h4[i].dtc_1904_rq[0].dtc[0];
				   sdata[slen++] = foton_ecu_sev19h4[i].dtc_1904_rq[0].dtc[1];
				   sdata[slen++] = foton_ecu_sev19h4[i].dtc_1904_rq[0].dtc[2];

				   
 			       sdata[slen++] = 0x7F;	
				  // sdata[slen++] = remotediag_nrc_code[i];	
				       nrc_match_success = 0;
					   for(w = 0;w<11;w++)
					   {
                           if(remotediag_nrc_code[i] == nrc_table[w])
                           {
                               nrc_match_success = 1;
						   }
					   }
					   if(1 == nrc_match_success)
					   {
					       sdata[slen++] = remotediag_nrc_code[i];  
					   }
					   else  if(0 == nrc_match_success)
					   {
						   sdata[slen++] = 0x10;	
					   }
				}

			  }
			  
			}
			else if(foton_diag_rsp_data.diag_sev == 0x22)
			{
			    for(m = 0;m<foton_ecu_sev22_rsp[i].did_number;m++)
			    {
                    did_data_len += foton_ecu_sev22_rsp[i].sev22_data[m].did_data_len;
			    }
 			
 			    //sdata[slen++] = (did_data_len + 7) >> 8;
 			   // sdata[slen++] = (did_data_len + 7);
 			    did_plen = slen;
				slen = slen + 2;
                log_i(LOG_FOTON,"did_data_len(%d)",did_data_len);
			    sdata[slen++] = 0x22;
			    sdata[slen++] = foton_ecu_sev22_rsp[i].did_number;// did_number;
			    for(m = 0;m<foton_ecu_sev22_rsp[i].did_number;m++)
			    {
				    sdata[slen++] = foton_ecu_sev22[i].did_22_rq[m].DID[0];// did_par
				    sdata[slen++] = foton_ecu_sev22[i].did_22_rq[m].DID[1];// did_par

				
				    sdata[slen++] = 0x01;// did_par_number
				    if(foton_ecu_sev22_rsp[i].sev22_data[m].ok_or_not == SUCCESS)
				    {
				        sdata[slen++] = 0x62;// data_type
				    
					    sdata[slen++] = foton_ecu_sev22_rsp[i].sev22_data[m].did_data_len;// data_len		
					    memcpy(sdata+slen,foton_ecu_sev22_rsp[i].sev22_data[m].did_data,foton_ecu_sev22_rsp[i].sev22_data[m].did_data_len);
					    slen = slen + foton_ecu_sev22_rsp[i].sev22_data[m].did_data_len;
				    }
				    else if(foton_ecu_sev22_rsp[i].sev22_data[m].ok_or_not == FAIL)
				    {
                        sdata[slen++] = 0x0;// data_type
                        sdata[slen++] = 0x01;// data_len	
                      //  sdata[slen++] = remotediag_nrc_code[i];// data_len
                       // sdata[slen++] = foton_ecu_sev22_rsp[i].sev22_data[m].nrc_code ;
                       nrc_match_success = 0;
					   for(w = 0;w<11;w++)
					   {
                           if(foton_ecu_sev22_rsp[i].sev22_data[m].nrc_code == nrc_table[w])
                           {
                               nrc_match_success = 1;
						   }
					   }
					   if(1 == nrc_match_success)
					   {
					       sdata[slen++] = foton_ecu_sev22_rsp[i].sev22_data[m].nrc_code;  
					   }
					   else  if(0 == nrc_match_success)
					   {
						   sdata[slen++] = 0x10;	
					   }
				    }
			    }
				sdata[did_plen] = (slen - did_plen - 2)>>8;
				sdata[did_plen+1] = slen - did_plen - 2;
			   #if 0
			    for(j = 0;j<did_number;j++)
			    {
                    sdata[slen++] = did[0];
				    sdata[slen++] = did[1];
				    sdata[slen++] = canshu_number;
				    sdata[slen++] = 0x62;
				    sdata[slen++] = data_len4;
				    sdata[slen++] = data;		 
				}
			  #endif
        
			}
			
		}
	}
	else if(remotediag_report_type == 1)//result report
	{
        sdata[slen++] = 0x7F;
	    sdata[slen++] = preremotediag_nrc_code;
	}
	sdata[plen++] = (slen - 24)>>8;
	sdata[plen++] = (slen - 24);

	sdata[mlen++] = (slen-24-15)>>8;
	sdata[mlen++] = (slen-24-15);
	
	sdata[slen] = ft_checksum(sdata + 2, slen - 2);
		
	slen++;
	
	REMOTEDIAG_LOCK();
		
	res = sock_send(state->socket, sdata, slen, NULL);

	protocol_dump(LOG_FOTON, "FOTON REMOTEDIAG", sdata, slen, 1);
	
	if (res < 0)
	{
		log_e(LOG_FOTON, "socket send error, reset protocol");
	
		ft_reset(state);
		REMOTEDIAG_UNLOCK();
		return -1;
	}
	if (res == 0)
	{
		log_e(LOG_FOTON, "unack list is full, send is canceled");
	}
	
	REMOTEDIAG_UNLOCK();
 	
	return 0;
}

int foton_msg_remotediag_busy_data(ft_stat_t *state)
{
    uint8_t sdata[1024];
    int slen, res;
    int plen,mlen;
    int flow_id = 0;
    RTCTIME time;
    memset(sdata, 0, sizeof(sdata));
    
    slen = ft_pack_head(0x0E, 0xFE, sdata);
    plen = slen;
    slen = slen + 2;

    tm_get_abstime(&time);
    sdata[slen++] = time.year - 2000;
    sdata[slen++] = time.mon;
    sdata[slen++] = time.mday;
    sdata[slen++] = time.hour;
    sdata[slen++] = time.min;
    sdata[slen++] = time.sec;

    flow_id = ft_remotediag_get_event_id();
    sdata[slen++] = flow_id >> 16;//flowid
    sdata[slen++] = flow_id >> 8;
    sdata[slen++] = flow_id;

    sdata[slen++] = PROTOTCL_MAIN_VERSION;
    sdata[slen++] = PROTOTCL_MOJR_VERSION;


    sdata[slen++] = 0x81;
    sdata[slen++] = 0x01;

    mlen = slen;
    slen = slen + 2;

    sdata[slen++] = remote_diag_rq_time[0];
    sdata[slen++] = remote_diag_rq_time[1];
    sdata[slen++] = remote_diag_rq_time[2];
    sdata[slen++] = remote_diag_rq_time[3];
    sdata[slen++] = remote_diag_rq_time[4];
    sdata[slen++] = remote_diag_rq_time[5];

    sdata[slen++] = 1;
    sdata[slen++] = 0x7F;
    sdata[slen++] = NRC_BUS_BUSY;
    sdata[plen++] = (slen - 24)>>8;
    sdata[plen++] = (slen - 24);

    sdata[mlen++] = (slen-24-15)>>8;
    sdata[mlen++] = (slen-24-15);

    sdata[slen] = ft_checksum(sdata + 2, slen - 2);

    slen++;

    REMOTEDIAG_LOCK();

    res = sock_send(state->socket, sdata, slen, NULL);

    protocol_dump(LOG_FOTON, "FOTON", sdata, slen, 1);

    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");

        ft_reset(state);
        REMOTEDIAG_UNLOCK();
        return -1;
    }
    if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }

    REMOTEDIAG_UNLOCK();

    return 0;
}

unsigned char get_dtc_did_len(unsigned char ecu_type,unsigned char *r_data,unsigned int resp_canid)
{
     unsigned char len = 0;
	 unsigned char i = 0;
	 unsigned short did_number = 0;

	 did_number =((unsigned short)(r_data[0])<<8) + r_data[1];
	 log_i(LOG_FOTON,"did_number = 0x%x",did_number);
     if(VCU_BLOCK == ecu_type)//vcu
     {
         for(i = 0;i<49;i++)
         {
             if(vcu_dtc_did[i][0] == did_number)
             {
                 len = vcu_dtc_did[i][1];
                 return len;
			 } 
		 }
	   	
	 }
	 else if(BMS_BLOCK == ecu_type)//bms
	 {
		 for(i = 0;i<37;i++)
		 {
		     if(bms_dtc_did[i][0] == did_number )
			 {
				 len = bms_dtc_did[i][1];
                 return len;
			 } 
		 }

	 }
	 else if(MCU_BLOCK == ecu_type)//mcu
	 {
         for(i = 0;i<37;i++)
		 {
		     if(mcu_dtc_did[i][0] == did_number )
			 {
				 len = mcu_dtc_did[i][1];
                 return len;  
			 } 
		 }
	 }
	 else if(ecu_type == DEFINE_BLOCK)
	 {
		switch((resp_canid & 0x1FFFFFFF))
		{
			case REMOTEDIAG_TYN_BCM_RESPID:
			case REMOTEDIAG_TYN_EPS_RESPID:
				len = 2;
				break;
			default :
				len = 0;
				break;
		}
	 }
return len;
}


int foton_msg_remotediag_data_2(ft_stat_t *state,unsigned char *data,unsigned char index)
{
	uint8_t sdata[1024];
    unsigned char dtcdid_data[1024];
	//unsigned char output_data[512];
	int slen, res;
    int plen,mlen;
	int dtc_plen;
	//unsigned short data_len,data_len2;
    int flow_id = 0;
	int m = 0, k = 0,w = 0;
	RTCTIME time;
	//unsigned int freeeze_data_len = 0;
	unsigned int dtc_data_len = 0;
	unsigned int did_data_len = 0;
	unsigned int did_len = 0;
	unsigned int total_did_len = 0;
	//unsigned char total_did_len1 = 0;
	unsigned char nrc_match_success = 0;
	unsigned int freeeze_data_len_plen = 0;
	unsigned int freeeze_data_did_plen = 0;
	unsigned char did_number_test = 0;
	unsigned int resp_canid = 0;

	memset(sdata, 0, sizeof(sdata));
	memset(dtcdid_data, 0, sizeof(dtcdid_data));

    slen = ft_pack_head(0x0E, 0xFE, sdata);  
	
	plen = slen;
    slen = slen + 2;
	#if 1
    tm_get_abstime(&time);
	sdata[slen++] = time.year - 2000;
    sdata[slen++] = time.mon;
    sdata[slen++] = time.mday;
    sdata[slen++] = time.hour;
    sdata[slen++] = time.min;
    sdata[slen++] = time.sec;
    #endif
	
	
    flow_id = ft_remotediag_get_event_id();
	sdata[slen++] = flow_id >> 16;//flowid
    sdata[slen++] = flow_id >> 8;
	sdata[slen++] = flow_id;
	
	sdata[slen++] = PROTOTCL_MAIN_VERSION;
	sdata[slen++] = PROTOTCL_MOJR_VERSION;

	
	sdata[slen++] = 0x81;
	sdata[slen++] = 0x01;

    mlen = slen;
    slen = slen + 2;
    #if 0
	tm_get_abstime(&time);
	
	sdata[slen++] = time.year - 2000;
    sdata[slen++] = time.mon;
    sdata[slen++] = time.mday;
    sdata[slen++] = time.hour;
    sdata[slen++] = time.min;
    sdata[slen++] = time.sec;
   #endif
    sdata[slen++] = remote_diag_rq_time[0];
    sdata[slen++] = remote_diag_rq_time[1];
    sdata[slen++] = remote_diag_rq_time[2];
    sdata[slen++] = remote_diag_rq_time[3];
    sdata[slen++] = remote_diag_rq_time[4];
    sdata[slen++] = remote_diag_rq_time[5];
	
	sdata[slen++] = remotediag_report_type;
	
    foton_diag_rsp_data.packet_seq_number = index+1;
    if(remotediag_report_type == 0)//diag messege report
    {  
        sdata[slen++] = foton_diag_rsp_data.packet_total_number >> 8;
		sdata[slen++] = foton_diag_rsp_data.packet_total_number; //packet_total_number
	    sdata[slen++] = foton_diag_rsp_data.packet_seq_number >> 8;
	    sdata[slen++] = foton_diag_rsp_data.packet_seq_number;//packet_seq_number
	   // sdata[slen++] = foton_diag_rsp_data.ecu_total_number; 	
        sdata[slen++] = 0x01; 	
	   
		sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[index].ecu_seq_number;  
		sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[index].ecu_id;  
		sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[index].ecu_attribute;  
        if(foton_diag_rq_data.foton_diag_ecu_seq[index].ecu_id == VCU_BLOCK || \
        foton_diag_rq_data.foton_diag_ecu_seq[index].ecu_id == BMS_BLOCK || \
        foton_diag_rq_data.foton_diag_ecu_seq[index].ecu_id == MCU_BLOCK || \
        foton_diag_rq_data.foton_diag_ecu_seq[index].ecu_id == TBOX_BLOCK)
        {
        	// pid = remotediag_block_info_old[foton_diag_rsp_data.diag_ecu_info[i].ecu_id].req_canid;
            resp_canid = remotediag_block_info_old[foton_diag_rq_data.foton_diag_ecu_seq[index].ecu_id].resp_canid |\
			( (dev_get_part_no() == L179400000092)?(1):(remotediag_block_info_old[foton_diag_rq_data.foton_diag_ecu_seq[index].ecu_id].can_port)) << 31;
        }
        else if(foton_diag_rsp_data.diag_ecu_info[index].ecu_id == DEFINE_BLOCK)
        {
        	resp_canid = remotediag_find_ecu_resp_canid(foton_diag_rq_data.foton_diag_ecu_seq[index].ecu_canid) |\
			remotediag_find_ecu_resp_canport(foton_diag_rq_data.foton_diag_ecu_seq[index].ecu_canid) << 31;
        }
		log_i(LOG_FOTON,"resp_canid(%08X)",resp_canid);
        sdata[slen++] = ((resp_canid >> 24) & 0xFF);
        sdata[slen++] = ((resp_canid >> 16) & 0xFF);
        sdata[slen++] = ((resp_canid >> 8) & 0xFF);
        sdata[slen++] = ((resp_canid) & 0xFF);

	    if(foton_diag_rsp_data.diag_sev == 0x19)
	    {
	        if(foton_diag_rsp_data.diag_sev_sub == 0x02)
	        {
		        if(foton_diag_rsp_data.diag_ecu_info[index].ok_or_not == SUCCESS)
	            {
			        dtc_data_len = foton_ecu_sev19h2_rsp[index].dtc_data_len;
			
			        sdata[slen++] = (dtc_data_len + 4) >>8;
			        sdata[slen++] = (dtc_data_len + 4);
					  
			        sdata[slen++] = 0x19;
			        sdata[slen++] = 0x02;
			        sdata[slen++] = 0x59;
			        sdata[slen++] = 0x02;
			        //sdata[slen++] = 0x09; // dtc_ypte;
	
			        memcpy(sdata+slen,foton_ecu_sev19h2_rsp[index].dtc_data,dtc_data_len);
			        slen = slen + dtc_data_len; 
		        }
				else if(foton_diag_rsp_data.diag_ecu_info[index].ok_or_not == FAIL)
				{
		 	        sdata[slen++] = 0x04 >>8;
		 	        sdata[slen++] = 0x04;
		 	
		 	        sdata[slen++] = 0x19;
				    sdata[slen++] = 0x02;
		 	        sdata[slen++] = 0x7F;	
				    if(0xFF == remotediag_nrc_code[index])
				    {
					    sdata[slen++] = 0;	 
				    }
				    else
				    {
				       // sdata[slen++] = remotediag_nrc_code[index];	
				        nrc_match_success = 0;
					   for(w = 0;w<11;w++)
					   {
                           if(remotediag_nrc_code[index] == nrc_table[w])
                           {
                               nrc_match_success = 1;
						   }
					   }
					   if(1 == nrc_match_success)
					   {
					       sdata[slen++] = remotediag_nrc_code[index];  
					   }
					   else  if(0 == nrc_match_success)
					   {
						   sdata[slen++] = 0x10;	
					   }
				    }
				}
	      }
		  else if(foton_diag_rsp_data.diag_sev_sub == 0x04)
		  {
	       //  sdata[slen++] = (freeeze_data_len+1) >>8;
		   //  sdata[slen++] = freeeze_data_len+1;
		     dtc_plen = slen;
		     slen = slen+2;
			 sdata[slen++] = 0x19;
		     sdata[slen++] = 0x04;
			 sdata[slen++] = foton_ecu_sev19h4_rsp[index].dtc_number;
	        for(m = 0;m<foton_ecu_sev19h4_rsp[index].dtc_number;m++)
	        {
	             total_did_len = 0;
	             sdata[slen++] = foton_ecu_sev19h4[index].dtc_1904_rq[m].dtc[0];
			     sdata[slen++] = foton_ecu_sev19h4[index].dtc_1904_rq[m].dtc[1];
			     sdata[slen++] = foton_ecu_sev19h4[index].dtc_1904_rq[m].dtc[2];
				 
	             if(foton_ecu_sev19h4_rsp[index].sev19h4_data[m].ok_or_not == SUCCESS)
		         {	  
				     sdata[slen++] = 0x59;
					// sdata[slen++] = foton_ecu_sev19h4_rsp[index].sev19h4_data[m].freeeze_data_len>>8;//04+dtc+....,04:start
				   //  sdata[slen++] = foton_ecu_sev19h4_rsp[index].sev19h4_data[m].freeeze_data_len;//freeeze_data_len
				     freeeze_data_len_plen =  slen;
					 slen = slen+2;
					 
					 freeeze_data_did_plen = slen;
					 slen = slen + 1;
				   //  sdata[slen++] = foton_ecu_sev19h4_rsp[index].sev19h4_data[m].freeeze_data[4];
					 
					// memcpy(dtcdid_data,foton_ecu_sev19h4_rsp[index].sev19h4_data[m].freeeze_data+5,freeeze_data_len-5);
					 memcpy(dtcdid_data,foton_ecu_sev19h4_rsp[index].sev19h4_data[m].freeeze_data+5,foton_ecu_sev19h4_rsp[index].sev19h4_data[m].freeeze_data_len-5);
					 log_i(LOG_FOTON,"dtcdid_data[0] = %x dtcdid_data[1] = %x    dtcdid_data_len(0x%x) \r\n",dtcdid_data[0],dtcdid_data[1],strlen((char *)dtcdid_data));
                    log_hex_dump( LOG_FOTON , dtcdid_data ,foton_ecu_sev19h4_rsp[index].sev19h4_data[m].freeeze_data_len-5);
					 for(k = 0;k < foton_ecu_sev19h4_rsp[index].sev19h4_data[m].freeeze_data[4];k++ )
					 {
					    sdata[slen++] = dtcdid_data[total_did_len];
						sdata[slen++] = dtcdid_data[total_did_len+1];
						
					    did_len = get_dtc_did_len(foton_diag_rsp_data.diag_ecu_info[index].ecu_id,dtcdid_data+total_did_len,resp_canid);
                        log_i(LOG_FOTON,"did  %x, length %d,total_did_len %u",(dtcdid_data[total_did_len] << 8) | dtcdid_data[total_did_len+1],did_len,total_did_len);
						sdata[slen++] = did_len;
						memcpy(sdata+slen,dtcdid_data+total_did_len+2,did_len);
						slen = slen + did_len;
                        total_did_len = total_did_len + did_len + 2;
					 }
					 log_i(LOG_FOTON,"total_did_len = %x\r\n",total_did_len);
					// total_did_len1 =   total_did_len;
					 if((total_did_len + 2) < strlen((char *)dtcdid_data))
					 {
					     
					      did_number_test = dtcdid_data[total_did_len + 1];
						  log_i(LOG_FOTON,"did_number_test = %d\r\n",did_number_test);
					      memcpy(dtcdid_data,dtcdid_data+total_did_len+2,512);
						  total_did_len = 0;
                         for(k = 0;k < did_number_test;k++ )
					     {
					       sdata[slen++] = dtcdid_data[total_did_len];
						   sdata[slen++] = dtcdid_data[total_did_len+1];
						
					        did_len = get_dtc_did_len(foton_diag_rsp_data.diag_ecu_info[index].ecu_id,dtcdid_data+total_did_len,resp_canid);
						    sdata[slen++] = did_len;
						    memcpy(sdata+slen,dtcdid_data+total_did_len+2,did_len);
						    slen = slen + did_len;
                            total_did_len = total_did_len + did_len + 2;
					     }
					 }
                    
                      sdata[freeeze_data_did_plen] = foton_ecu_sev19h4_rsp[index].sev19h4_data[m].freeeze_data[4] + did_number_test;
					 
					 sdata[freeeze_data_len_plen] = (slen - freeeze_data_len_plen -2)>>8;
			         sdata[freeeze_data_len_plen+1] = slen - freeeze_data_len_plen -2;
			        // memcpy(sdata+slen,foton_ecu_sev19h4_rsp[index].sev19h4_data[m].freeeze_data,freeeze_data_len);
				    // slen = slen + freeeze_data_len;
		         }
			     else  if(foton_ecu_sev19h4_rsp[index].sev19h4_data[m].ok_or_not == FAIL)
			     {
	 	             sdata[slen++] = 0x7F;	
			       //  sdata[slen++] = foton_ecu_sev19h4_rsp[index].sev19h4_data[m].nrc_code;
			          nrc_match_success = 0;
					   for(w = 0;w<11;w++)
					   {
                           if(foton_ecu_sev19h4_rsp[index].sev19h4_data[m].nrc_code == nrc_table[w])
                           {
                               nrc_match_success = 1;
						   }
					   }
					   if(1 == nrc_match_success)
					   {
					       sdata[slen++] =  foton_ecu_sev19h4_rsp[index].sev19h4_data[m].nrc_code;  
					   }
					   else  if(0 == nrc_match_success)
					   {
						   sdata[slen++] = 0x10;	
					   }
	             }
			}
			sdata[dtc_plen] = (slen - dtc_plen -2)>>8;
			sdata[dtc_plen+1] = slen - dtc_plen -2;
	         
	      }
	  
	  }
	  else if(foton_diag_rsp_data.diag_sev == 0x22)
	  {
          did_data_len = foton_ecu_sev22_rsp[index].sev22_data[0].did_data_len;
  	
  	      sdata[slen++] = (did_data_len + 7) >> 8;
  	      sdata[slen++] = (did_data_len + 7);
          log_i(LOG_FOTON,"did_data_len(%u)",did_data_len);
 	      sdata[slen++] = 0x22;
 	      sdata[slen++] = 0x01;// did_number;
 	    
 		  sdata[slen++] = foton_ecu_sev22[index].did_22_rq[0].DID[0];// did_par
 		  sdata[slen++] = foton_ecu_sev22[index].did_22_rq[0].DID[1];// did_par
 
 		
 		  sdata[slen++] = 0x01;// did_par_number
 		  if(foton_diag_rsp_data.diag_ecu_info[index].ok_or_not == SUCCESS)
 		  {
 		      sdata[slen++] = 0x62;// data_type
 		    
 			  sdata[slen++] = did_data_len;// data_len		
 			  memcpy(sdata+slen,foton_ecu_sev22_rsp[index].sev22_data[0].did_data,did_data_len);
 			  slen = slen + did_data_len;
 		  }
 		  else if(foton_diag_rsp_data.diag_ecu_info[index].ok_or_not == FAIL)
 		  {
              sdata[slen++] = 0x0;// data_type
              sdata[slen++] = 0x01;// data_len	
              //sdata[slen++] = remotediag_nrc_code[index];// data_len
                      nrc_match_success = 0;
					   for(w = 0;w<11;w++)
					   {
                           if(remotediag_nrc_code[index] == nrc_table[w])
                           {
                               nrc_match_success = 1;
						   }
					   }
					   if(1 == nrc_match_success)
					   {
					       sdata[slen++] = remotediag_nrc_code[index];  
					   }
					   else  if(0 == nrc_match_success)
					   {
						   sdata[slen++] = 0x10;	
					   }
 		  }  
 	   }	
    }
	else if(remotediag_report_type == 1)//NRC 后续单独起个函数，此处不应重复上报
	{
        sdata[slen++] = 0x7F;
	    sdata[slen++] = preremotediag_nrc_code;
	}
	sdata[plen++] = (slen - 24)>>8;
	sdata[plen++] = (slen - 24);

	sdata[mlen++] = (slen-24-15)>>8;
	sdata[mlen++] = (slen-24-15);
	
	sdata[slen] = ft_checksum(sdata + 2, slen - 2);
		
	slen++;
	
	REMOTEDIAG_LOCK();
		
	res = sock_send(state->socket, sdata, slen, NULL);

	protocol_dump(LOG_FOTON, "FOTON REMOTEDIAG", sdata, slen, 1);
	
	if (res < 0)
	{
		log_e(LOG_FOTON, "socket send error, reset protocol");
	
		ft_reset(state);
		REMOTEDIAG_UNLOCK();
		return -1;
	}
	if (res == 0)
	{
		log_e(LOG_FOTON, "unack list is full, send is canceled");
	}
	
	REMOTEDIAG_UNLOCK();
	return 0;
}
static unsigned int read_cnt_22 = 0;
#if 1
int foton_msg_remotediag_data_3(ft_stat_t *state,unsigned char *data,unsigned char index)//data stream
{
  uint8_t sdata[1024];
  int slen, res,did22_plen;
  int plen,mlen;
  int flow_id = 0;
  int i = 0;
  RTCTIME time;
  unsigned int did_data_len = 0;
  //unsigned short index1 = 0,index2 = 0;
  unsigned int ds_22_len = 0;
  int diagecuindex = 0;    //需要确定当前包对应的ecu 
  unsigned int didindex_inner = 0;
  unsigned int indexbak= 0;
  unsigned char diag_result_last = 0,diag_result = 0;
  unsigned char read_cnt_number = 0;
  unsigned int resp_canid = 0;

  for(i = 0; i < MAX_ECU_NUMBER; i++)
  {
    if(index +1 <= (indexbak + foton_ecu_sev22[i].did_total_number))
    {
       diagecuindex = i;
       didindex_inner = index - indexbak;
       break;
    }
    else
    {
       indexbak += foton_ecu_sev22[i].did_total_number;
    }
  }
  log_i(LOG_FOTON,"index = %d,diagecuindex=%d,did index in ecu = %d",index,diagecuindex,didindex_inner);
  log_i(LOG_FOTON,"index = %d,ecuindex=%d,did index in ecu = %d",index,diagecuindex,didindex_inner);
  memset(sdata, 0, sizeof(sdata));
  slen = ft_pack_head(0x0E, 0xFE, sdata);  
  plen = slen;
  slen = slen + 2;
  tm_get_abstime(&time);
  sdata[slen++] = time.year - 2000;
  sdata[slen++] = time.mon;
  sdata[slen++] = time.mday;
  sdata[slen++] = time.hour;
  sdata[slen++] = time.min;
  sdata[slen++] = time.sec;
  flow_id = ft_remotediag_get_event_id();
  sdata[slen++] = flow_id >> 16;//flowid
  sdata[slen++] = flow_id >> 8;
  sdata[slen++] = flow_id;
  sdata[slen++] = PROTOTCL_MAIN_VERSION;
  sdata[slen++] = PROTOTCL_MOJR_VERSION;
  sdata[slen++] = 0x81;
  sdata[slen++] = 0x01;
  mlen = slen;
  slen = slen + 2;
  sdata[slen++] = remote_diag_rq_time[0];
  sdata[slen++] = remote_diag_rq_time[1];
  sdata[slen++] = remote_diag_rq_time[2];
  sdata[slen++] = remote_diag_rq_time[3];
  sdata[slen++] = remote_diag_rq_time[4];
  sdata[slen++] = remote_diag_rq_time[5];
  sdata[slen++] = remotediag_report_type;
  foton_diag_rsp_data.packet_seq_number = index+1;
  if(remotediag_report_type == 0)//diag messege report
  {  
    	sdata[slen++] = foton_diag_rsp_data.total_packet >> 8;
    	sdata[slen++] = foton_diag_rsp_data.total_packet;
     	sdata[slen++] = (index + 1)>>8;
     	sdata[slen++] = (index + 1);
     	sdata[slen++] = 0x01;
  	{
   		sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[diagecuindex].ecu_seq_number;  
   		sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[diagecuindex].ecu_id;  
   		sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[diagecuindex].ecu_attribute; 
		if(foton_diag_rq_data.foton_diag_ecu_seq[diagecuindex].ecu_id == VCU_BLOCK || \
        foton_diag_rq_data.foton_diag_ecu_seq[diagecuindex].ecu_id == BMS_BLOCK || \
        foton_diag_rq_data.foton_diag_ecu_seq[diagecuindex].ecu_id == MCU_BLOCK || \
        foton_diag_rq_data.foton_diag_ecu_seq[diagecuindex].ecu_id == TBOX_BLOCK)
        {
            // pid = remotediag_block_info_old[foton_diag_rsp_data.diag_ecu_info[i].ecu_id].req_canid;
            resp_canid = remotediag_block_info_old[foton_diag_rq_data.foton_diag_ecu_seq[diagecuindex].ecu_id].resp_canid |\
			( (dev_get_part_no() == L179400000092)?(1):(remotediag_block_info_old[foton_diag_rq_data.foton_diag_ecu_seq[diagecuindex].ecu_id].can_port)) << 31;
        }
        else if(foton_diag_rsp_data.diag_ecu_info[diagecuindex].ecu_id == DEFINE_BLOCK)
        {
            resp_canid = remotediag_find_ecu_resp_canid(foton_diag_rq_data.foton_diag_ecu_seq[diagecuindex].ecu_canid) |\
			remotediag_find_ecu_resp_canport(foton_diag_rq_data.foton_diag_ecu_seq[diagecuindex].ecu_canid) << 31;
        }
		log_i(LOG_FOTON,"resp_canid(%08X)",resp_canid);
        sdata[slen++] = ((resp_canid >> 24) & 0xFF);
        sdata[slen++] = ((resp_canid >> 16) & 0xFF);
        sdata[slen++] = ((resp_canid >> 8) & 0xFF);
        sdata[slen++] = ((resp_canid) & 0xFF);
    // if(foton_diag_rsp_data.diag_ecu_info[diagecuindex].ecu_id == 0)
    // {
    //    sdata[slen++] = 0x00;  
    //    sdata[slen++] = 0x00; 
    //    sdata[slen++] = 0x07;
    //    sdata[slen++] = 0xEA;
    // }
    // else if(foton_diag_rsp_data.diag_ecu_info[diagecuindex].ecu_id == 1)
    // {
    //  sdata[slen++] = 0x00;  
    //  sdata[slen++] = 0x00; 
    //  sdata[slen++] = 0x07;
    //  sdata[slen++] = 0xE9;
    // }
    // else if(foton_diag_rsp_data.diag_ecu_info[diagecuindex].ecu_id == 2)
    // {
    //  sdata[slen++] = 0x00;  
    //  sdata[slen++] = 0x00; 
    //  sdata[slen++] = 0x07;
    //  sdata[slen++] = 0xA4;
    // }
    did_data_len = foton_ecu_sev22_rsp[diagecuindex].sev22_data[didindex_inner].did_data_len;
    did22_plen = slen;
    slen = slen+2;
    log_i(LOG_FOTON,"did_data_len(%d)",did_data_len);
    sdata[slen++] = 0x22;
    sdata[slen++] = 0x01;// did_number;
    sdata[slen++] = foton_ecu_sev22[diagecuindex].did_22_rq[didindex_inner].DID[0];// did_par
    sdata[slen++] = foton_ecu_sev22[diagecuindex].did_22_rq[didindex_inner].DID[1];// did_par
	log_i(LOG_FOTON,"22 did(%02x %02x)",foton_ecu_sev22[diagecuindex].did_22_rq[didindex_inner].DID[0],foton_ecu_sev22[diagecuindex].did_22_rq[didindex_inner].DID[1]);
    read_cnt_number = slen;
    sdata[slen++] = 0;//read_cnt_22;
	log_i(LOG_FOTON,"read_cnt_22 is %d",read_cnt_22);
   for(i = 0 ;i<=read_cnt_22;i++)
   {
    ds_22_len = foton_sev22_ds[i].foton_ecu_sev22_rsp_2[diagecuindex].sev22_data[didindex_inner].did_data_len_ds;
    diag_result = foton_sev22_ds[i].foton_ecu_sev22_rsp_2[diagecuindex].sev22_data[didindex_inner].did_data[0];
    if(diag_result_last == UDS_REMOATEDIAG_RESPONSE_22 && diag_result != UDS_REMOATEDIAG_RESPONSE_22 && i!=0)
    {
        log_i(LOG_FOTON,"diag_result is 0x%x",diag_result);
        continue;
    }
    else if(diag_result_last != UDS_REMOATEDIAG_RESPONSE_22 && diag_result != UDS_REMOATEDIAG_RESPONSE_22 && i!=0)
    {
        if( memcmp(foton_sev22_ds[i].foton_ecu_sev22_rsp_2[diagecuindex].sev22_data[didindex_inner].did_data,foton_sev22_ds[i-1].foton_ecu_sev22_rsp_2[diagecuindex].sev22_data[didindex_inner].did_data,ds_22_len) == 0)
        {
            log_i(LOG_FOTON,"diag_result is 0x%x ,negative response",diag_result);
            continue;
        }
    }
    else if(diag_result_last != UDS_REMOATEDIAG_RESPONSE_22 && diag_result == UDS_REMOATEDIAG_RESPONSE_22 && i!=0)
    {
        slen -= foton_sev22_ds[i-1].foton_ecu_sev22_rsp_2[diagecuindex].sev22_data[didindex_inner].did_data_len_ds;
        log_i(LOG_FOTON,"diag_result is 0x%x ,negative response clear",diag_result);
        sdata[read_cnt_number]--;
    }
    memcpy(sdata+slen,foton_sev22_ds[i].foton_ecu_sev22_rsp_2[diagecuindex].sev22_data[didindex_inner].did_data,ds_22_len);
    slen = slen + ds_22_len;
    diag_result_last = diag_result;
    sdata[read_cnt_number]++;
	if(foton_sev22_ds[i].foton_ecu_sev22_rsp_2[diagecuindex].sev22_data[didindex_inner].ok_or_not == SUCCESS)
	{
		log_i(LOG_FOTON,"diag data Packed up! diag_result : %d",diag_result);
		break;
	}
   }
    sdata[did22_plen] = (slen - did22_plen - 2)>>8;
    sdata[did22_plen+1] = slen - did22_plen - 2;
  }
    }
 else if(remotediag_report_type == 1)//NRC 后续单独起个函数，此处不应重复上报
 {
        sdata[slen++] = 0x7F;
     sdata[slen++] = preremotediag_nrc_code;
 }
 sdata[plen++] = (slen - 24)>>8;
 sdata[plen++] = (slen - 24);

 sdata[mlen++] = (slen-24-15)>>8;
 sdata[mlen++] = (slen-24-15);
 
 sdata[slen] = ft_checksum(sdata + 2, slen - 2);
  
 slen++;
 
 REMOTEDIAG_LOCK();
 
 res = sock_send(state->socket, sdata, slen, NULL);

 protocol_dump(LOG_FOTON, "FOTON", sdata, slen, 1);
 
 if (res < 0)
 {
  log_e(LOG_FOTON, "socket send error, reset protocol");
 
  ft_reset(state);
  REMOTEDIAG_UNLOCK();
  return -1;
 }
 if (res == 0)
 {
  log_e(LOG_FOTON, "unack list is full, send is canceled");
 }
 
 REMOTEDIAG_UNLOCK();
 return 0;
}

#else
int foton_msg_remotediag_data_3(ft_stat_t *state,unsigned char *data,unsigned char index)//data stream
{
	uint8_t sdata[1024];
   // unsigned char dtcdid_data[1024];
	//unsigned char output_data[512];
	int slen, res,did22_plen;
    int plen,mlen;
	//int dtc_plen;
	//unsigned short data_len,data_len2;
    int flow_id = 0;
	int i = 0;
	RTCTIME time;
    //unsigned int freeeze_data_len = 0;
	//unsigned int dtc_data_len = 0;
	unsigned int did_data_len = 0;
	//unsigned char did_len = 0;
	//unsigned char total_did_len = 0;
	//unsigned char nrc_match_success = 0;
    unsigned short index1 = 0,index2 = 0;
	unsigned int ds_22_len = 0;
  unsigned int ecuindex = 0;    //需要确定当前包对应的ecu
  unsigned int indexbak = 0;

  for(i = 0; i < 10; i++)
   {
     if(index +1 <= (indexbak + foton_ecu_sev22[i].did_total_number))
      {
       ecuindex = i;
       log_i(LOG_FOTON,"ecuindex=%d",ecuindex);
       break;
      }
     else
      {
       indexbak += foton_ecu_sev22[i].did_total_number;
      }
   }

  i = 0;
	memset(sdata, 0, sizeof(sdata));

    slen = ft_pack_head(0x0E, 0xFE, sdata);  
	
	plen = slen;
    slen = slen + 2;
	#if 1
    tm_get_abstime(&time);
	sdata[slen++] = time.year - 2000;
    sdata[slen++] = time.mon;
    sdata[slen++] = time.mday;
    sdata[slen++] = time.hour;
    sdata[slen++] = time.min;
    sdata[slen++] = time.sec;
  #endif
   
	
    flow_id = ft_remotediag_get_event_id();
	sdata[slen++] = flow_id >> 16;//flowid
    sdata[slen++] = flow_id >> 8;
	sdata[slen++] = flow_id;
	
	sdata[slen++] = PROTOTCL_MAIN_VERSION;
	sdata[slen++] = PROTOTCL_MOJR_VERSION;

	
	sdata[slen++] = 0x81;
	sdata[slen++] = 0x01;

    mlen = slen;
    slen = slen + 2;
    #if 0
	tm_get_abstime(&time);
	
	sdata[slen++] = time.year - 2000;
    sdata[slen++] = time.mon;
    sdata[slen++] = time.mday;
    sdata[slen++] = time.hour;
    sdata[slen++] = time.min;
    sdata[slen++] = time.sec;
    #endif
	sdata[slen++] = remote_diag_rq_time[0];
    sdata[slen++] = remote_diag_rq_time[1];
    sdata[slen++] = remote_diag_rq_time[2];
    sdata[slen++] = remote_diag_rq_time[3];
    sdata[slen++] = remote_diag_rq_time[4];
    sdata[slen++] = remote_diag_rq_time[5];
	
	sdata[slen++] = remotediag_report_type;
	
    foton_diag_rsp_data.packet_seq_number = index+1;
    if(remotediag_report_type == 0)//diag messege report
    {  
       // sdata[slen++] = foton_diag_rsp_data.packet_total_number >> 8;
		//sdata[slen++] = foton_diag_rsp_data.packet_total_number; //packet_total_number
		sdata[slen++] = foton_diag_rsp_data.total_packet >> 8;
	    sdata[slen++] = foton_diag_rsp_data.total_packet;
	  //  sdata[slen++] = foton_diag_rsp_data.packet_seq_number >> 8;
	   // sdata[slen++] = foton_diag_rsp_data.packet_seq_number;//packet_seq_number
	     sdata[slen++] = (index + 1)>>8;
	     sdata[slen++] = (index + 1);
	   // sdata[slen++] = foton_diag_rsp_data.ecu_total_number; 	
        sdata[slen++] = 0x01;
		if((index+1) <= foton_ecu_sev22[0].did_total_number)
		{
			sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[0].ecu_seq_number;  
		    sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[0].ecu_id;  
			sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[0].ecu_attribute; 
			if(foton_diag_rsp_data.diag_ecu_info[0].ecu_id == 0)
		    {
			sdata[slen++] = 0x00;  
			sdata[slen++] = 0x00;	
		    sdata[slen++] = 0x07;
			sdata[slen++] = 0xEA;
		    }
	 		else if(foton_diag_rsp_data.diag_ecu_info[0].ecu_id == 1)
	 		{
	 			sdata[slen++] = 0x00;  
	 			sdata[slen++] = 0x00;	
	 		    sdata[slen++] = 0x07;
	 			sdata[slen++] = 0xE9;
	 		}
	 		else if(foton_diag_rsp_data.diag_ecu_info[0].ecu_id == 2)
	 		{
	 			sdata[slen++] = 0x00;  
	 			sdata[slen++] = 0x00;	
	 		    sdata[slen++] = 0x07;
	 			sdata[slen++] = 0xA4;
	 		}
		   did_data_len = foton_ecu_sev22_rsp[0].sev22_data[index].did_data_len;

  	     // sdata[slen++] = (did_data_len + 7) >> 8;
  	     // sdata[slen++] = (did_data_len + 7);
  	       did22_plen = slen;
	       slen = slen+2;
		   
          printf("did_data_len(%d)\r\n",did_data_len);
 	      sdata[slen++] = 0x22;
 	      sdata[slen++] = 0x01;// did_number;
 	    
 		  sdata[slen++] = foton_ecu_sev22[0].did_22_rq[index].DID[0];// did_par
 		  sdata[slen++] = foton_ecu_sev22[0].did_22_rq[index].DID[1];// did_par
 
 		
 		//  sdata[slen++] = 0x01;// did_par_number
 		    sdata[slen++] = read_cnt_22;
		
           for(i = 0 ;i<read_cnt_22;i++)
           {
               ds_22_len = foton_sev22_ds[i].foton_ecu_sev22_rsp_2[0].sev22_data[index].did_data_len_ds;
               memcpy(sdata+slen,foton_sev22_ds[i].foton_ecu_sev22_rsp_2[0].sev22_data[index].did_data,ds_22_len);
			   slen = slen + ds_22_len;
		   }
		  #if 0
 		  if(foton_ecu_sev22_rsp[0].sev22_data[index].ok_or_not == SUCCESS)
 		  {
 		    //  sdata[slen++] = 0x62;// data_type
 		    
 			//  sdata[slen++] = did_data_len;// data_len		
 			//  memcpy(sdata+slen,foton_ecu_sev22_rsp[0].sev22_data[index].did_data,did_data_len);
 			 // slen = slen + did_data_len;
            

			
 		  }
 		  else if(foton_ecu_sev22_rsp[0].sev22_data[index].ok_or_not == FAIL)
 		  {
 		  
              sdata[slen++] = 0x0;// data_type
              sdata[slen++] = 0x01;// data_len	
              //sdata[slen++] = remotediag_nrc_code[index];// data_len
              nrc_match_success = 0;
			 for(w = 0;w<11;w++)
			 {
               if(foton_ecu_sev22_rsp[0].sev22_data[index].nrc_code  == nrc_table[w])
               {
                   nrc_match_success = 1;
				}
			 }
			 if(1 == nrc_match_success)
			 {
			     sdata[slen++] = foton_ecu_sev22_rsp[0].sev22_data[index].nrc_code;  
			 }
			 else  if(0 == nrc_match_success)
			 {
				   sdata[slen++] = 0x10;	
			 }
 		  }
		  #endif
		   sdata[did22_plen] = (slen - did22_plen - 2)>>8;
		   sdata[did22_plen+1] = slen - did22_plen - 2;
		  
		}
		else if((index+1) <= (foton_ecu_sev22[0].did_total_number + foton_ecu_sev22[1].did_total_number))
		{
            index1 = (index) - foton_ecu_sev22[0].did_total_number;
		    sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[1].ecu_seq_number;	
			sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[1].ecu_id;	
			sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[1].ecu_attribute;  
			if(foton_diag_rsp_data.diag_ecu_info[1].ecu_id == 0)
		    {
			sdata[slen++] = 0x00;  
			sdata[slen++] = 0x00;	
		    sdata[slen++] = 0x07;
			sdata[slen++] = 0xEA;
		    }
	 		else if(foton_diag_rsp_data.diag_ecu_info[1].ecu_id == 1)
	 		{
	 			sdata[slen++] = 0x00;  
	 			sdata[slen++] = 0x00;	
	 		    sdata[slen++] = 0x07;
	 			sdata[slen++] = 0xE9;
	 		}
	 		else if(foton_diag_rsp_data.diag_ecu_info[1].ecu_id == 2)
	 		{
	 			sdata[slen++] = 0x00;  
	 			sdata[slen++] = 0x00;	
	 		    sdata[slen++] = 0x07;
	 			sdata[slen++] = 0xA4;
	 		}
           did_data_len = foton_ecu_sev22_rsp[1].sev22_data[index1].did_data_len;

  	     // sdata[slen++] = (did_data_len + 7) >> 8;
  	     // sdata[slen++] = (did_data_len + 7);
  	       did22_plen = slen;
	       slen = slen+2;
		   
          printf("22 did_data_len(%d)\r\n",did_data_len);
 	      sdata[slen++] = 0x22;
 	      sdata[slen++] = 0x01;// did_number;
 	    
 		  sdata[slen++] = foton_ecu_sev22[1].did_22_rq[index1].DID[0];// did_par
 		  sdata[slen++] = foton_ecu_sev22[1].did_22_rq[index1].DID[1];// did_par
 
 		
 		  sdata[slen++] = read_cnt_22;// did_par_number

		   for(i = 0 ;i<read_cnt_22;i++)
           {
               ds_22_len = foton_sev22_ds[i].foton_ecu_sev22_rsp_2[1].sev22_data[index1].did_data_len_ds;
               memcpy(sdata+slen,foton_sev22_ds[i].foton_ecu_sev22_rsp_2[1].sev22_data[index1].did_data,ds_22_len);
			   slen = slen + ds_22_len;
		   }
		  #if 0
 		 // if(foton_diag_rsp_data.diag_ecu_info[0].ok_or_not == SUCCESS)
 		  if(foton_ecu_sev22_rsp[1].sev22_data[index1].ok_or_not == SUCCESS)
 		  {
 		      sdata[slen++] = 0x62;// data_type
 		    
 			  sdata[slen++] = did_data_len;// data_len		
 			  memcpy(sdata+slen,foton_ecu_sev22_rsp[1].sev22_data[index1].did_data,did_data_len);
 			  slen = slen + did_data_len;
 		  }
 		  else if(foton_ecu_sev22_rsp[1].sev22_data[index1].ok_or_not == FAIL)
 		  {
 		  
              sdata[slen++] = 0x0;// data_type
              sdata[slen++] = 0x01;// data_len	
              //sdata[slen++] = remotediag_nrc_code[index];// data_len
              nrc_match_success = 0;
			 for(w = 0;w<11;w++)
			 {
               if(foton_ecu_sev22_rsp[1].sev22_data[index1].nrc_code  == nrc_table[w])
               {
                   nrc_match_success = 1;
				}
			 }
			 if(1 == nrc_match_success)
			 {
			     sdata[slen++] = foton_ecu_sev22_rsp[1].sev22_data[index1].nrc_code;  
			 }
			 else  if(0 == nrc_match_success)
			 {
				   sdata[slen++] = 0x10;	
			 }
 		  }
		  #endif
		   sdata[did22_plen] = (slen - did22_plen - 2)>>8;
		   sdata[did22_plen+1] = slen - did22_plen - 2;
			
		}
		else
		{
#if 1
      index2 = index - indexbak;
      sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[ecuindex].ecu_seq_number;
      sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[ecuindex].ecu_id;
      sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[ecuindex].ecu_attribute;
      if (foton_diag_rsp_data.diag_ecu_info[ecuindex].ecu_id == 0)
      {
        sdata[slen++] = 0x00;
        sdata[slen++] = 0x00;
        sdata[slen++] = 0x07;
        sdata[slen++] = 0xEA;
      }
      else if (foton_diag_rsp_data.diag_ecu_info[ecuindex].ecu_id == 1)
      {
        sdata[slen++] = 0x00;
        sdata[slen++] = 0x00;
        sdata[slen++] = 0x07;
        sdata[slen++] = 0xE9;
      }
      else if (foton_diag_rsp_data.diag_ecu_info[ecuindex].ecu_id == 2)
      {
        sdata[slen++] = 0x00;
        sdata[slen++] = 0x00;
        sdata[slen++] = 0x07;
        sdata[slen++] = 0xA4;
      }
      did_data_len = foton_ecu_sev22_rsp[ecuindex].sev22_data[index2].did_data_len;
      did22_plen = slen;
      slen = slen + 2;
      printf("33 did_data_len(%d)\r\n", did_data_len);
      sdata[slen++] = 0x22;
      sdata[slen++] = 0x01;// did_number;
      sdata[slen++] = foton_ecu_sev22[index].did_22_rq[index2].DID[0];// did_par
      sdata[slen++] = foton_ecu_sev22[index].did_22_rq[index2].DID[1];// did_par
      sdata[slen++] = read_cnt_22;// did_par_number
      for (i = 0 ; i < read_cnt_22; i++)
      {
        ds_22_len = foton_sev22_ds[i].foton_ecu_sev22_rsp_2[ecuindex].sev22_data[index2].did_data_len_ds;
        memcpy(sdata + slen, foton_sev22_ds[i].foton_ecu_sev22_rsp_2[ecuindex].sev22_data[index2].did_data, ds_22_len);
        slen = slen + ds_22_len;
      }
      sdata[did22_plen] = (slen - did22_plen - 2) >> 8;
      sdata[did22_plen + 1] = slen - did22_plen - 2;
      indexbak += foton_ecu_sev22[index].did_total_number;
    }
#else
		    index2 = (index) - (foton_ecu_sev22[0].did_total_number + foton_ecu_sev22[1].did_total_number);
			sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[2].ecu_seq_number;  
			sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[2].ecu_id;	  
			sdata[slen++] = foton_diag_rsp_data.diag_ecu_info[2].ecu_attribute;  
			if(foton_diag_rsp_data.diag_ecu_info[2].ecu_id == 0)
		    {
			    sdata[slen++] = 0x00;  
			    sdata[slen++] = 0x00;	
		        sdata[slen++] = 0x07;
			    sdata[slen++] = 0xEA;
		    }
	 		else if(foton_diag_rsp_data.diag_ecu_info[2].ecu_id == 1)
	 		{
	 			sdata[slen++] = 0x00;  
	 			sdata[slen++] = 0x00;	
	 		    sdata[slen++] = 0x07;
	 			sdata[slen++] = 0xE9;
	 		}
	 		else if(foton_diag_rsp_data.diag_ecu_info[2].ecu_id == 2)
	 		{
	 			sdata[slen++] = 0x00;  
	 			sdata[slen++] = 0x00;	
	 		    sdata[slen++] = 0x07;
	 			sdata[slen++] = 0xA4;
	 		}
		  did_data_len = foton_ecu_sev22_rsp[2].sev22_data[index2].did_data_len;

  	     // sdata[slen++] = (did_data_len + 7) >> 8;
  	     // sdata[slen++] = (did_data_len + 7);
  	       did22_plen = slen;
	       slen = slen+2;
		   
          printf("33 did_data_len(%d)\r\n",did_data_len);
 	      sdata[slen++] = 0x22;
 	      sdata[slen++] = 0x01;// did_number;
 	    
 		  sdata[slen++] = foton_ecu_sev22[2].did_22_rq[index2].DID[0];// did_par
 		  sdata[slen++] = foton_ecu_sev22[2].did_22_rq[index2].DID[1];// did_par
 
 		
 		  sdata[slen++] = read_cnt_22;// did_par_number

		   for(i = 0 ;i<read_cnt_22;i++)
           {
               ds_22_len = foton_sev22_ds[i].foton_ecu_sev22_rsp_2[2].sev22_data[index2].did_data_len_ds;
               memcpy(sdata+slen,foton_sev22_ds[i].foton_ecu_sev22_rsp_2[2].sev22_data[index2].did_data,ds_22_len);
			   slen = slen + ds_22_len;
		   }
		  #if 0
 		 // if(foton_diag_rsp_data.diag_ecu_info[0].ok_or_not == SUCCESS)
 		  if(foton_ecu_sev22_rsp[2].sev22_data[index2].ok_or_not  == SUCCESS)
 		  {
 		      sdata[slen++] = 0x62;// data_type
 		    
 			  sdata[slen++] = did_data_len;// data_len		
 			  memcpy(sdata+slen,foton_ecu_sev22_rsp[2].sev22_data[index2].did_data,did_data_len);
 			  slen = slen + did_data_len;
 		  }
 		  else if(foton_ecu_sev22_rsp[2].sev22_data[index2].ok_or_not  == FAIL)
 		  {
 		  
              sdata[slen++] = 0x0;// data_type
              sdata[slen++] = 0x01;// data_len	
              //sdata[slen++] = remotediag_nrc_code[index];// data_len
              nrc_match_success = 0;
			 for(w = 0;w<11;w++)
			 {
               if(foton_ecu_sev22_rsp[2].sev22_data[index2].nrc_code  == nrc_table[w])
               {
                   nrc_match_success = 1;
				}
			 }
			 if(1 == nrc_match_success)
			 {
			     sdata[slen++] = foton_ecu_sev22_rsp[2].sev22_data[index2].nrc_code;  
			 }
			 else  if(0 == nrc_match_success)
			 {
				   sdata[slen++] = 0x10;	
			 }
 		  }
		  #endif
		   sdata[did22_plen] = (slen - did22_plen - 2)>>8;
		   sdata[did22_plen+1] = slen - did22_plen - 2;
		}
#endif
    }
	else if(remotediag_report_type == 1)//NRC 后续单独起个函数，此处不应重复上报
	{
        sdata[slen++] = 0x7F;
	    sdata[slen++] = preremotediag_nrc_code;
	}
	sdata[plen++] = (slen - 24)>>8;
	sdata[plen++] = (slen - 24);

	sdata[mlen++] = (slen-24-15)>>8;
	sdata[mlen++] = (slen-24-15);
	
	sdata[slen] = ft_checksum(sdata + 2, slen - 2);
		
	slen++;
	
	REMOTEDIAG_LOCK();
		
	res = sock_send(state->socket, sdata, slen, NULL);

	protocol_dump(LOG_FOTON, "FOTON", sdata, slen, 1);
	
	if (res < 0)
	{
		log_e(LOG_FOTON, "socket send error, reset protocol");
	
		ft_reset(state);
		REMOTEDIAG_UNLOCK();
		return -1;
	}
	if (res == 0)
	{
		log_e(LOG_FOTON, "unack list is full, send is canceled");
	}
	
	REMOTEDIAG_UNLOCK();
	return 0;
}
#endif
void ft_remotediag_report(ft_stat_t *state)
{
   if(ft_get_sms_allow_login() == 1  || ft_self_check_wakesrc_report_det() == 1 )
   {
       return;
   }

   //foton_lc_rpt_t *rpt = NULL;
   //  FOTON_REMOTEDIAG_DATA foton_remotediag_data;
	//lc_state = state;
    unsigned char data[2048] = {0};
    unsigned char diag_sev = 0;
	//unsigned char diag_sev_sub = 0;
	unsigned char i= 0;
	static unsigned char report_cnt = 0;
	unsigned char ecu_total_number = 0;
	unsigned char diag_sev_type = 0;
	//unsigned int total_packet = 0;
	//if(ft_allow_sleep)
	//{
		//return ;
	//}
	
	//if ((state->online == 1) && (state->login == 1)&&(1 == remotediag_get_kl15())) 
	if ((state->online == 1) && (state->login == 1)) 
	{
        if( remotediag_report_busy_type )
        {
            log_o( LOG_FOTON , "remotediag report busy to busy");
            foton_msg_remotediag_busy_data(state);
            remotediag_report_busy_type = 0;
        }
        
	    if(REMOTEDIAG_REPORT == remotediag_status)
	    {
	        log_i(LOG_FOTON,"remotediag report");
			diag_sev = foton_diag_rsp_data.diag_sev;
		    switch(diag_sev)
		    {
                case DIAG_SRV_14:
			       remotediag_status = REMOTEDIAG_REPORTING;
	               foton_msg_remotediag_data(state,data);
			       remotediag_status = REMOTEDIAG_REPORT_FINISH;
			    break;
				case DIAG_SRV_19:
				    ecu_total_number = foton_diag_rsp_data.ecu_total_number;
					for(i = 0;i<ecu_total_number;i++)
					{
                        remotediag_status = REMOTEDIAG_REPORTING;
	                    foton_msg_remotediag_data_2(state,data,i);
					}
			       remotediag_status = REMOTEDIAG_REPORT_FINISH;
			    break;
				case DIAG_SRV_22:
				   diag_sev_type = foton_ecu_sev22_rsp[0].diag_sev_type;
				   if(0 == diag_sev_type)
				   {
				  	   remotediag_status = REMOTEDIAG_REPORTING;
					   foton_msg_remotediag_data(state,data);
					   remotediag_status = REMOTEDIAG_REPORT_FINISH;
				   }
				   else if(1 == diag_sev_type)
				   {
					   if(report_cnt == 0)
					   {
						for(i = 0;i<foton_diag_rsp_data.ecu_total_number;i++)
						{
							foton_diag_rsp_data.total_packet += foton_ecu_sev22_rsp[i].did_number ;
						//    log_i(LOG_FOTON,"22 did_number(%d)",foton_ecu_sev22_rsp[i].did_number);
						}
						log_i(LOG_FOTON,"22 total_packet(%d)",foton_diag_rsp_data.total_packet);
					   }

					   	foton_msg_remotediag_data_3(state,data,report_cnt);
						if(report_cnt >= (foton_diag_rsp_data.total_packet - 1))
						{
							log_o(LOG_FOTON,"report remote diag msg over!");
							report_cnt = 0;
					  		remotediag_status = REMOTEDIAG_REPORT_FINISH;
						}
						else
						{
							report_cnt++;
							log_i(LOG_FOTON,"report remote diag msg cnt :%d.",report_cnt);
						}
				   }
			      
			    break;
			}
	        
	    }
		else if(REMOTEDIAG_REPORT_NRF == remotediag_status)
		{
             foton_msg_remotediag_data(state,data);
			 remotediag_status = REMOTEDIAG_REPORT_FINISH;
		}
	}
	
}
#endif

/******************uds start**********************/
int remoteDiag_uds_request(int bc, int sid,int sub, uint8_t *data, int len, int timeout)
{
    struct timespec time;
    int res;
    static uint8_t tmp[1024];

    if (uds_state != UDS_STATE_OPEN)
    {
        log_e(LOG_FOTON, "UDS is busy or not opened");
        return -1;
    }

    if (len + 2 > 1024)
    {
        log_e(LOG_FOTON, "data is too long");
        return -1;
    }

    tmp[0] = sid;
    if (sub)
    {
        tmp[1] = sub;
        memcpy(tmp + 2, data, len);
        len += 2;
    }
    else
    {
        memcpy(tmp + 1, data, len);
        len += 1;
    }
    
    memset(&time, 0, sizeof(time));
    clock_gettime(CLOCK_REALTIME, &time);
    time.tv_sec += timeout;

    pthread_mutex_lock(&uds_mutex);

    uds_srv_id  = sid;
    uds_sub_fun = sub;
    uds_req_id  = bc ? uds_client->can_id_fun : uds_client->can_id_phy;

    if (uds_data_request(uds_client, MSG_ID_UDS_REQ, uds_req_id, tmp, len) != 0)
    {        
        log_i(LOG_FOTON, "UDS request(%s, sid=%02X, sub=%04X) fail", 
            bc ? "function" : "physical", sid, sub);
        pthread_mutex_unlock(&uds_mutex);
        return -1;
    }

    protocol_dump(LOG_FOTON, "UDS REQUEST", tmp, len, 1);
    
retry:
    //printf("request, %llu\n", tm_get_time());
    uds_state = UDS_STATE_WAIT_SERV;
    res = pthread_cond_timedwait(&uds_cond1, &uds_mutex, &time);
    pthread_cond_signal(&uds_cond2);
    
    if (res)
    {
        uds_state = UDS_STATE_OPEN;
        if (res == ETIMEDOUT && uds_req_id == uds_client->can_id_fun)
        {
            uds_code = 0;
            uds_size = 0;
        }
        else
        {
            //printf("error, %llu\n", tm_get_time());
            log_e(LOG_FOTON, "wait for UDS request(%s, sid=%02X, sub=%04X) error: %s", 
                bc ? "function" : "physical", sid, sub, strerror(res));
            pthread_mutex_unlock(&uds_mutex);
            return -1;
        }
    }

    if (uds_code == 0x78)
    {
        log_i(LOG_FOTON, "UDS request delayed");
        memset(&time, 0, sizeof(time));
        clock_gettime(CLOCK_REALTIME, &time);
        time.tv_sec += 6;
        //printf("retry, %llu\n", tm_get_time());
        goto retry;
    }
    
    if (uds_code)
    {
        log_e(LOG_FOTON, "UDS request fail: %02X", uds_code & 0xff);
		remotediag_uds_code = uds_code;
		
        pthread_mutex_unlock(&uds_mutex);
        return -1;
    }
    
    pthread_mutex_unlock(&uds_mutex);
    return 0;
}
int remoteDiag_uds_result(uint8_t *buf, int siz)
{
    if (uds_code || siz < uds_size)
    {
        log_e(LOG_FOTON,"uds_code = %d",uds_code);
        log_e(LOG_FOTON,"siz = %d,uds_size= %d \r\n",siz,uds_size);
    
        return -1;
    }
   // printf("uds_size = %d  uds_data[0] = %x,uds_data[1] = %x \r\n",uds_size,uds_data[0],uds_data[1]);
    memcpy(buf, uds_data, uds_size);
    return uds_size;
}
static void remoteDiag_uds_callback(UDS_T *uds, int msg_id, int can_id, uint8_t *data, int len)
{
    int next = uds_state, sid;

    pthread_mutex_lock(&uds_mutex);

    //printf("uds state: %d\n", uds_state);
    
    switch (msg_id)
    {
        case -1:
            switch (uds_state)
            {
                case UDS_STATE_WAIT_SERV:
                    if (uds_req_id == uds->can_id_fun || (uds_sub_fun & 0x80))
                    {
                        uds_code = 0;
                        uds_size = 0;
                    }
                    else
                    {
                        uds_code = -1;
                    }
                    next = UDS_STATE_OPEN;
                    break;
                case UDS_STATE_WAIT_OPEN:                    
                    uds_code = -1;
                    next = UDS_STATE_IDLE;
                default:
                    break;
            }
            break;
        case MSG_ID_UDS_C_ACK:
            if (uds_state == UDS_STATE_WAIT_OPEN)
            {
                uds_code = 0;
                uds_size = 0;
                uds_client = uds;
                next = UDS_STATE_OPEN;
            }
            break;
        case MSG_ID_UDS_IND:            
            sid = data[0] == SID_NegativeResponse ? data[1] : data[0] - POS_RESPOND_SID_MASK;
            
            if (uds_state == UDS_STATE_WAIT_SERV && uds_srv_id == sid)
            {
                if (data[0] == SID_NegativeResponse)
                {
                    uds_code = data[2];
                    uds_size = 0;
                    next = UDS_STATE_OPEN;
                }
                else if (uds_req_id != uds->can_id_fun && uds->can_id_res == can_id)
                {
                    remotediag_rsp_sid = data[0];
                    if (uds_sub_fun && uds_sub_fun == data[1])
                    {
                        uds_size = len - 2;
                        memcpy(uds_data, data + 2, len - 2);
                        uds_code = 0;
                        next = UDS_STATE_OPEN;
                    }
                    else if (!uds_sub_fun)
                    {
                        uds_size = len - 1;
                        memcpy(uds_data, data + 1, len - 1);
                        uds_code = 0;
                        next = UDS_STATE_OPEN;
                    }
                }
            }
        default:
            break;
    }

    if (next != uds_state)
    {
        if (data && len > 0)
        {
            protocol_dump(LOG_FOTON, "UDS RESPONSE", data, len, 0);
        }
        
        uds_state = next;
        //printf("wakeup, %llu\n", tm_get_time());
        pthread_cond_signal(&uds_cond1);
        pthread_cond_wait(&uds_cond2, &uds_mutex);        
    }

    pthread_mutex_unlock(&uds_mutex);
}
extern int uds_set_client_ex(int port, int pid,int fid, int rid, uint8_t FillValue, void *cb);
extern int uds_clr_client(void);

int remoteDiag_uds_open(unsigned char port, unsigned int rid, unsigned int pid ,unsigned char FillValue)
{
    struct timespec time;
    int res;
    
    if (uds_state != UDS_STATE_IDLE)
    {        
        log_e(LOG_FOTON, "UDS is already opened");
        return -1;
    }

    memset(&time, 0, sizeof(time));
    clock_gettime(CLOCK_REALTIME, &time);
    time.tv_sec += FOTA_UDS_TIMEOUT;
    
    pthread_mutex_lock(&uds_mutex);
	
	pid = 0x7FF < pid ? (pid | 0x80000000) : pid;
    rid = 0x7FF < rid ? (rid | 0x80000000) : rid;
	log_i(LOG_FOTON, "UDS pid:%08x rid:%08x",pid,rid);
    
    if (uds_set_client_ex(port, pid, 0x7DF,rid, FillValue ,remoteDiag_uds_callback) != 0)
    {
        log_e(LOG_FOTON, "open UDS client failed");
        pthread_mutex_unlock(&uds_mutex);
        return -1;
    }

    uds_state = UDS_STATE_WAIT_OPEN;
    res = pthread_cond_timedwait(&uds_cond1, &uds_mutex, &time);
    pthread_cond_signal(&uds_cond2);
    
    if (res)
    {
        log_e(LOG_FOTON, "wait for openning UDS error: %s", strerror(res));
        uds_clr_client();
        uds_state = UDS_STATE_IDLE;
        pthread_mutex_unlock(&uds_mutex);
        return -1;
    }

    log_i(LOG_FOTON, "UDS open ok");
    pthread_mutex_unlock(&uds_mutex);
    return 0;
}

extern void uds_hold_client(int en);
extern int uds_clr_client(void);

void remoteDiag_uds_close(void)
{
    if (uds_state == UDS_STATE_IDLE)
    {
        log_e(LOG_FOTON, "UDS is already closed");
        return;
    }

    uds_state = UDS_STATE_IDLE;
    log_i(LOG_FOTON, "UDS is closed");
    uds_hold_client(0);
    uds_clr_client();
}

/******************uds end***********************/

/******************remotediag sev start**********************/

int remoteDiag_dtcvalue(unsigned char *subfun,unsigned char *buff, int size,unsigned int *dtclen)
{
    int len;

    if (remoteDiag_uds_request(0, 0x19,0,subfun, 2, 4) != 0 ||
        (len = remoteDiag_uds_result(buff, size)) < 2 ||
         // ((buff[0] != 0x02)||(buff[1] != 0x09)))
       (buff[0] != 0x02))
    {
        log_i(LOG_FOTON,"read dtc error !!!");
        return -1;	
    }
    memcpy(buff, buff + 1, len - 1);
    buff[len - 1] = 0;
	*dtclen = len - 1;
    return len - 1;
}
int remoteDiag_1904dtcvalue(unsigned char *subfun,unsigned char *buff, int size,unsigned int *dtclen)
{
    int len;
    
    if (remoteDiag_uds_request(0, 0x19,0,subfun, 5, 5) != 0 ||
        (len = remoteDiag_uds_result(buff, size)) < 2 ||
         // ((buff[0] != 0x02)||(buff[1] != 0x09)))
       (buff[0] != 0x04))
    {
        log_i(LOG_FOTON,"read dtc error !!!");
        return -1;	
    }
    memcpy(buff, buff + 2, len - 2);
    buff[len - 2] = 0;
	*dtclen = len - 2;
    return len - 2;
}

int remoteDiag_didvalue(unsigned char *subfun,unsigned char *buff, int size,unsigned int *dtclen)
{
    int len;

    if (remoteDiag_uds_request(0, 0x22,0,subfun, 2, 4) != 0 ||
        (len = remoteDiag_uds_result(buff, size)) < 2  // ||
         // ((buff[0] != 0x02)||(buff[1] != 0x09)))
        // (buff[0] != 0x02)
        )
    {
        log_i(LOG_FOTON,"read did error !!!");
        return -1;	
    }
    memcpy(buff, buff + 2, len - 2);
    buff[len - 2] = 0;
	*dtclen = len - 2;
    return len - 2;
}

int remoteDiag_clc_dtcvalue(unsigned char *subfun,unsigned char *buff, int size,unsigned int *dtclen)
{
    int len;

    if (remoteDiag_uds_request(0, 0x14,0, subfun, 3, 4) != 0 ||
        (len = remoteDiag_uds_result(buff, size)) < 0 )
    {
        log_i(LOG_FOTON,"clean dtc error !!!\r\n");
        return -1;	
    }
    *dtclen = len;
    return 0;
}

static int remoteDiag_uds_serv_14h(int port,int ecu_pid,int ecu_rid,unsigned char *subfun,char *response_data,int *response_len,unsigned char FillValue)
{
    //  printf("111111\r\r\n");
    if (remoteDiag_uds_open(port,ecu_rid, ecu_pid , FillValue) != 0)
	{
		log_i(LOG_FOTON,"open UDS for ECU(0x%x) fail", ecu_pid);
		remoteDiag_uds_close();
		return -1;
			
    }
	// printf("22222\r\n");
    if (remoteDiag_clc_dtcvalue(subfun,(unsigned char*)response_data, 1024,(unsigned int *)response_len) < 0)
    {
        log_i(LOG_FOTON,"remote remoteDiag clc dtcvalue error");
	 	remoteDiag_uds_close();
		return -1;
    }
	// printf("33333\r\n");
    remoteDiag_uds_close();
    return 0;
}
static int remoteDiag_uds_serv_19h2(int port,int ecu_pid,int ecu_rid,unsigned char *subfun,char *response_data,int *response_len,unsigned char FillValue)
{
    if (remoteDiag_uds_open(port,ecu_rid, ecu_pid ,FillValue) != 0)
    {
        log_i(LOG_FOTON,"open UDS for ECU(0x%x) fail", ecu_pid);
        remoteDiag_uds_close();
		return -1;
        
    }
    if (remoteDiag_dtcvalue(subfun,(unsigned char *)response_data, 1024,(unsigned int *)response_len) < 0)
    {
        log_i(LOG_FOTON,"remote remoteDiag read_dtcvalue error");
        remoteDiag_uds_close();
        return -2;
    }
    remoteDiag_uds_close();
	return 0;
}
int poweron_uds_serv_19h2(int port,int ecu_pid,int ecu_rid,unsigned char *subfun,char *response_data,int *response_len)
{
    int ret = 0;
	remotediag_uds_code = 0;
	remotediag_rsp_sid = 0;
    ret = remoteDiag_uds_serv_19h2(port,ecu_pid,ecu_rid,subfun,response_data,response_len,0x00);
    
	return ret;
}
static int remoteDiag_uds_serv_19h4(int port,int ecu_pid,int ecu_rid,unsigned char *subfun,char *response_data,int *response_len,unsigned char FillValue)
{
    if (remoteDiag_uds_open(port,ecu_rid, ecu_pid,FillValue) != 0)
	{
	    log_i(LOG_FOTON,"open UDS for ECU(0x%x) fail", ecu_pid);
		remoteDiag_uds_close();
		return -1;
			
	}
	if (remoteDiag_1904dtcvalue(subfun,(unsigned char *)response_data, 512,(unsigned int *)response_len) < 0)
	{
		log_i(LOG_FOTON,"remote remoteDiag read_dtcvalue error");
		remoteDiag_uds_close();
		return -2;
	}
	remoteDiag_uds_close();
	return 0; 
}

static int remoteDiag_uds_serv_22h(int port,int ecu_pid,int ecu_rid,unsigned char *subfun,char *response_data,int *response_len,unsigned char FillValue)
{
    if (remoteDiag_uds_open(port,ecu_rid, ecu_pid ,FillValue) != 0)
	{
	    log_i(LOG_FOTON,"open UDS for ECU(0x%x) fail", ecu_pid);
		remoteDiag_uds_close();
		return -1;
			
	}
	if (remoteDiag_didvalue(subfun,(unsigned char *)response_data, 1024,(unsigned int *)response_len) < 0)
	{
		log_i(LOG_FOTON,"remote remoteDiag read_did error");
		remoteDiag_uds_close();
		return -2;
	}
	remoteDiag_uds_close();
	return 0; 
}

/******************remotediag sev end**********************/

void test_remotediag_14(void)
{
   int port,ecu_pid,ecu_rid;
   int rep_len = 0;
   char respone_data[512];
   unsigned char subfun[6] = {0xff,0xff,0xff};
   port = 0;
   ecu_pid = 0x7E2;
   ecu_rid = 0x7EA;
   printf("0000000\r\n");
   remoteDiag_uds_serv_14h(port,ecu_pid,ecu_rid,subfun,respone_data,&rep_len,0x00);
   printf("44444  %x   %x     %x",respone_data[0],respone_data[1],rep_len);
}

void test_remotediag_19(void)
{
   int port,ecu_pid,ecu_rid;
   int rep_len = 0;
   char respone_data[512];
   unsigned char subfun[6] = {0x02,0x09};
   port = 0;
   ecu_pid = 0x7E2;
   ecu_rid = 0x7EA;
   printf("1111111\r\n");
   remoteDiag_uds_serv_19h2(port,ecu_pid,ecu_rid,subfun,respone_data,&rep_len,0x00);
   printf("55555  %x   %x     %x",respone_data[0],respone_data[1],rep_len);//59 02 ff respone[0]
}

void test_remotediag_14_2ecu(void)
{
    memset(&foton_diag_rq_data,0,sizeof(FOTON_REMOTEDIAG_REQUEST));
	memset(&foton_ecu_sev14,0,10*sizeof(FOTON_ECU_SEV14));
	memset(&foton_ecu_sev19h2,0,10*sizeof(FOTON_ECU_SEV19H2));
	memset(&foton_ecu_sev19h4,0,10*sizeof(FOTON_ECU_SEV19H4));
	memset(&foton_ecu_sev22,0,10*sizeof(FOTON_ECU_SEV22));
	
	memset(&foton_diag_rsp_data,0,sizeof(FOTON_REMOTEDIAG_RESPONE));
	//memset(&foton_ecu_sev14,0,10*sizeof(foton_ecu_sev14));
	memset(&foton_ecu_sev19h2_rsp,0,10*sizeof(FOTON_ECU_SEV19H2_RSP));
	memset(&foton_ecu_sev19h4_rsp,0,10*sizeof(FOTON_ECU_SEV19H4_RSP));
	memset(&foton_ecu_sev22_rsp,0,10*sizeof(FOTON_ECU_SEV22_RSP));

	memset(&foton_sev22_ds,0,REMOTEDIAG_DURATION_MAX_CNT*sizeof(FOTON_ECU_SEV22_RSP_22));
	
	foton_diag_rq_data.ecu_total_number=2;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_seq_number = 0x01;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_canid = 0x7E2;
	foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x14;
	foton_ecu_sev14[0].diag_14sev_sub[0] = 0xff;
	foton_ecu_sev14[0].diag_14sev_sub[1] = 0xff;
	foton_ecu_sev14[0].diag_14sev_sub[2] = 0xff;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_seq_number = 0x02;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_id = 0x01;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_canid = 0x7E1;
	foton_diag_rq_data.foton_diag_ecu_seq[1].diag_sev = 0x14;
	foton_ecu_sev14[1].diag_14sev_sub[0] = 0xff;
	foton_ecu_sev14[1].diag_14sev_sub[1] = 0xff;
	foton_ecu_sev14[1].diag_14sev_sub[2] = 0xff;
	ft_remotediag_uds_hanle();
}

void test_remotediag_14_3ecu(void)
{
    memset(&foton_diag_rq_data,0,sizeof(FOTON_REMOTEDIAG_REQUEST));
	memset(&foton_ecu_sev14,0,10*sizeof(FOTON_ECU_SEV14));
	memset(&foton_ecu_sev19h2,0,10*sizeof(FOTON_ECU_SEV19H2));
	memset(&foton_ecu_sev19h4,0,10*sizeof(FOTON_ECU_SEV19H4));
	memset(&foton_ecu_sev22,0,10*sizeof(FOTON_ECU_SEV22));
	
	memset(&foton_diag_rsp_data,0,sizeof(FOTON_REMOTEDIAG_RESPONE));
	//memset(&foton_ecu_sev14,0,10*sizeof(foton_ecu_sev14));
	memset(&foton_ecu_sev19h2_rsp,0,10*sizeof(FOTON_ECU_SEV19H2_RSP));
	memset(&foton_ecu_sev19h4_rsp,0,10*sizeof(FOTON_ECU_SEV19H4_RSP));
	memset(&foton_ecu_sev22_rsp,0,10*sizeof(FOTON_ECU_SEV22_RSP));

	memset(&foton_sev22_ds,0,REMOTEDIAG_DURATION_MAX_CNT*sizeof(FOTON_ECU_SEV22_RSP_22));
	
	foton_diag_rq_data.ecu_total_number=3;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_seq_number = 0x01;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_canid = 0x7E2;
	foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x14;
	foton_ecu_sev14[0].diag_14sev_sub[0] = 0xff;
	foton_ecu_sev14[0].diag_14sev_sub[1] = 0xff;
	foton_ecu_sev14[0].diag_14sev_sub[2] = 0xff;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_seq_number = 0x02;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_id = 0x01;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_canid = 0x7E1;
	foton_diag_rq_data.foton_diag_ecu_seq[1].diag_sev = 0x14;
	foton_ecu_sev14[1].diag_14sev_sub[0] = 0xff;
	foton_ecu_sev14[1].diag_14sev_sub[1] = 0xff;
	foton_ecu_sev14[1].diag_14sev_sub[2] = 0xff;
	foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_seq_number = 0x03;
	foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_id = 0x02;
	foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_canid = 0x724;
	foton_diag_rq_data.foton_diag_ecu_seq[2].diag_sev = 0x14;
	foton_ecu_sev14[2].diag_14sev_sub[0] = 0xff;
	foton_ecu_sev14[2].diag_14sev_sub[1] = 0xff;
	foton_ecu_sev14[2].diag_14sev_sub[2] = 0xff;
	ft_remotediag_uds_hanle();
}


void test_remotediag_192_2ecu(void)
{
    memset(&foton_diag_rq_data,0,sizeof(FOTON_REMOTEDIAG_REQUEST));
	memset(&foton_ecu_sev14,0,10*sizeof(FOTON_ECU_SEV14));
	memset(&foton_ecu_sev19h2,0,10*sizeof(FOTON_ECU_SEV19H2));
	memset(&foton_ecu_sev19h4,0,10*sizeof(FOTON_ECU_SEV19H4));
	memset(&foton_ecu_sev22,0,10*sizeof(FOTON_ECU_SEV22));
	
	memset(&foton_diag_rsp_data,0,sizeof(FOTON_REMOTEDIAG_RESPONE));
	//memset(&foton_ecu_sev14,0,10*sizeof(foton_ecu_sev14));
	memset(&foton_ecu_sev19h2_rsp,0,10*sizeof(FOTON_ECU_SEV19H2_RSP));
	memset(&foton_ecu_sev19h4_rsp,0,10*sizeof(FOTON_ECU_SEV19H4_RSP));
	memset(&foton_ecu_sev22_rsp,0,10*sizeof(FOTON_ECU_SEV22_RSP));

	memset(&foton_sev22_ds,0,REMOTEDIAG_DURATION_MAX_CNT*sizeof(FOTON_ECU_SEV22_RSP_22));
	
	
	foton_diag_rq_data.ecu_total_number=2;

	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_seq_number = 0x01;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 0x01;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_canid = 0x7E1;
	foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x19;
	foton_ecu_sev19h2[0].sev_sub = 0x02;
	foton_ecu_sev19h2[0].dtc_ypte = 0x09;

	
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_seq_number = 0x02;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_id = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_canid = 0x7E2;
	foton_diag_rq_data.foton_diag_ecu_seq[1].diag_sev = 0x19;
	foton_ecu_sev19h2[1].sev_sub = 0x02;
	foton_ecu_sev19h2[1].dtc_ypte = 0x09;

	ft_remotediag_uds_hanle();
}

void test_remotediag_192_3ecu(void)
{
    memset(&foton_diag_rq_data,0,sizeof(FOTON_REMOTEDIAG_REQUEST));
	memset(&foton_ecu_sev14,0,10*sizeof(FOTON_ECU_SEV14));
	memset(&foton_ecu_sev19h2,0,10*sizeof(FOTON_ECU_SEV19H2));
	memset(&foton_ecu_sev19h4,0,10*sizeof(FOTON_ECU_SEV19H4));
	memset(&foton_ecu_sev22,0,10*sizeof(FOTON_ECU_SEV22));
	
	memset(&foton_diag_rsp_data,0,sizeof(FOTON_REMOTEDIAG_RESPONE));
	//memset(&foton_ecu_sev14,0,10*sizeof(foton_ecu_sev14));
	memset(&foton_ecu_sev19h2_rsp,0,10*sizeof(FOTON_ECU_SEV19H2_RSP));
	memset(&foton_ecu_sev19h4_rsp,0,10*sizeof(FOTON_ECU_SEV19H4_RSP));
	memset(&foton_ecu_sev22_rsp,0,10*sizeof(FOTON_ECU_SEV22_RSP));

	memset(&foton_sev22_ds,0,REMOTEDIAG_DURATION_MAX_CNT*sizeof(FOTON_ECU_SEV22_RSP_22));
	
	foton_diag_rq_data.ecu_total_number=3;
	

	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_seq_number = 0x02;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 0x01;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_canid = 0x7E1;
	foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x19;
	foton_ecu_sev19h2[0].sev_sub = 0x02;
	foton_ecu_sev19h2[0].dtc_ypte = 0x09;

	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_seq_number = 0x01;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_id = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_canid = 0x7E2;
	foton_diag_rq_data.foton_diag_ecu_seq[1].diag_sev = 0x19;
	foton_ecu_sev19h2[1].sev_sub = 0x02;
	foton_ecu_sev19h2[1].dtc_ypte = 0x09;

	foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_seq_number = 0x03;
	foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_id = 0x02;
	foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_canid = 0x724;
	foton_diag_rq_data.foton_diag_ecu_seq[2].diag_sev = 0x19;
	foton_ecu_sev19h2[2].sev_sub = 0x02;
	foton_ecu_sev19h2[2].dtc_ypte = 0x09;

	ft_remotediag_uds_hanle();
}



void test_remotediag_194_ecu(int a)
{
	printf("aaaaaa=%d",a);
	
	memset(&foton_diag_rq_data,0,sizeof(FOTON_REMOTEDIAG_REQUEST));
	memset(&foton_ecu_sev14,0,10*sizeof(FOTON_ECU_SEV14));
	memset(&foton_ecu_sev19h2,0,10*sizeof(FOTON_ECU_SEV19H2));
	memset(&foton_ecu_sev19h4,0,10*sizeof(FOTON_ECU_SEV19H4));
	memset(&foton_ecu_sev22,0,10*sizeof(FOTON_ECU_SEV22));
	
	memset(&foton_diag_rsp_data,0,sizeof(FOTON_REMOTEDIAG_RESPONE));
	//memset(&foton_ecu_sev14,0,10*sizeof(foton_ecu_sev14));
	memset(&foton_ecu_sev19h2_rsp,0,10*sizeof(FOTON_ECU_SEV19H2_RSP));
	memset(&foton_ecu_sev19h4_rsp,0,10*sizeof(FOTON_ECU_SEV19H4_RSP));
	memset(&foton_ecu_sev22_rsp,0,10*sizeof(FOTON_ECU_SEV22_RSP));

	memset(&foton_sev22_ds,0,REMOTEDIAG_DURATION_MAX_CNT*sizeof(FOTON_ECU_SEV22_RSP_22));
	
	if(a == 1)
	{
			foton_diag_rq_data.ecu_total_number=1;

			foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_seq_number = 0x01;
			foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 0x00;
			foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_attribute = 0x00;
			foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_canid = 0x7E2;
			foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x19;
			foton_ecu_sev19h4[0].sev_sub = 0x04;
			foton_ecu_sev19h4[0].dtc_number = 0x01;
			foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[0] = 0x12;
			foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[1] = 0x00;
			foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[2] = 0x43;
			foton_ecu_sev19h4[0].freeze_record_code = 0xff; 
	}
	else if(a == 2)
	{
			foton_diag_rq_data.ecu_total_number=1;
			foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_seq_number = 0x01;
			foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 0x01;
			foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_attribute = 0x00;
			foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_canid = 0x7E1;
			foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x19;
		    foton_ecu_sev19h4[0].sev_sub = 0x04;
			foton_ecu_sev19h4[0].dtc_number = 0x02;
			foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[0] = 0x13;
			foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[1] = 0x01;
			foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[2] = 0x22;
			foton_ecu_sev19h4[0].freeze_record_code = 0xff;	
			//foton_ecu_sev19h4[0].sev_sub = 0x04;
			//foton_ecu_sev19h4[0].dtc_number = 0x01;
			foton_ecu_sev19h4[0].dtc_1904_rq[1].dtc[0] = 0x13;
			foton_ecu_sev19h4[0].dtc_1904_rq[1].dtc[1] = 0x02;
			foton_ecu_sev19h4[0].dtc_1904_rq[1].dtc[2] = 0x22;
			//foton_ecu_sev19h4[0].freeze_record_code = 0xff;	
	}
	else
	{
			foton_diag_rq_data.ecu_total_number=1;
			foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_seq_number = 0x03;
			foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 0x02;
			foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_attribute = 0x00;
			foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_canid = 0x724;
			foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x19;
		    foton_ecu_sev19h4[0].sev_sub = 0x04;
			foton_ecu_sev19h4[0].dtc_number = 0x01;
			foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[0] = 0x12;
			foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[1] = 0x03;
			foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[2] = 0x00;
			foton_ecu_sev19h4[0].freeze_record_code = 0xff;	
	}
	ft_remotediag_uds_hanle();

	
}

void test_remotediag_194_2ecu(void)
{
	foton_diag_rq_data.ecu_total_number=2;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_seq_number = 0x01;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_canid = 0x7E2;
	foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x19;
    foton_ecu_sev19h4[0].sev_sub = 0x04;
	foton_ecu_sev19h4[0].dtc_number = 0x01;
	foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[0] = 0x12;
	foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[1] = 0x00;
	foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[2] = 0x43;
	foton_ecu_sev19h4[0].freeze_record_code = 0xff;	

	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_seq_number = 0x02;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_id = 0x01;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_canid = 0x7E1;
	foton_diag_rq_data.foton_diag_ecu_seq[1].diag_sev = 0x19;
    foton_ecu_sev19h4[1].sev_sub = 0x04;
	foton_ecu_sev19h4[1].dtc_number = 0x01;
	foton_ecu_sev19h4[1].dtc_1904_rq[0].dtc[0] = 0x13;
	foton_ecu_sev19h4[1].dtc_1904_rq[0].dtc[1] = 0x01;
	foton_ecu_sev19h4[1].dtc_1904_rq[0].dtc[2] = 0x22;
	foton_ecu_sev19h4[1].freeze_record_code = 0xff;	
	ft_remotediag_uds_hanle();
}

void test_remotediag_194_3ecu(void)
{
	foton_diag_rq_data.ecu_total_number=3;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_seq_number = 0x01;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_canid = 0x7E2;
	foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x19;
    foton_ecu_sev19h4[0].sev_sub = 0x04;
	foton_ecu_sev19h4[0].dtc_number = 0x01;
	foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[0] = 0x12;
	foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[1] = 0x00;
	foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[2] = 0x43;
	foton_ecu_sev19h4[0].freeze_record_code = 0xff;	

	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_seq_number = 0x02;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_id = 0x01;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_canid = 0x7E1;
	foton_diag_rq_data.foton_diag_ecu_seq[1].diag_sev = 0x19;
    foton_ecu_sev19h4[1].sev_sub = 0x04;
	foton_ecu_sev19h4[1].dtc_number = 0x01;
	foton_ecu_sev19h4[1].dtc_1904_rq[0].dtc[0] = 0x13;
	foton_ecu_sev19h4[1].dtc_1904_rq[0].dtc[1] = 0x01;
	foton_ecu_sev19h4[1].dtc_1904_rq[0].dtc[2] = 0x22;
	foton_ecu_sev19h4[1].freeze_record_code = 0xff;	

	foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_seq_number = 0x03;
	foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_id = 0x02;
	foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_canid = 0x724;
	foton_diag_rq_data.foton_diag_ecu_seq[2].diag_sev = 0x19;
    foton_ecu_sev19h4[2].sev_sub = 0x04;
	foton_ecu_sev19h4[2].dtc_number = 0x01;
	foton_ecu_sev19h4[2].dtc_1904_rq[0].dtc[0] = 0x12;
	foton_ecu_sev19h4[2].dtc_1904_rq[0].dtc[1] = 0x03;
	foton_ecu_sev19h4[2].dtc_1904_rq[0].dtc[2] = 0x00;
	foton_ecu_sev19h4[2].freeze_record_code = 0xff;	
	ft_remotediag_uds_hanle();
}

int DID_num = 0;
int ECU_num = 0;
int SEV_typ = 0;
unsigned short DID_22[20];
extern unsigned remote_sev_22_time;

void test_remotediag_22_test(void)
{
	int i = 0,j = 0;
	foton_diag_rq_data.ecu_total_number=ECU_num;
	for(;j < ECU_num;j++)
	{
		foton_diag_rq_data.foton_diag_ecu_seq[j].ecu_seq_number = j+1;
		foton_diag_rq_data.foton_diag_ecu_seq[j].ecu_id = j;
		foton_diag_rq_data.foton_diag_ecu_seq[j].ecu_attribute = 0x00;
		switch(j)
		{
			case 0:
				foton_diag_rq_data.foton_diag_ecu_seq[j].ecu_canid = 0x7E2;
				break;
			case 1:
				foton_diag_rq_data.foton_diag_ecu_seq[j].ecu_canid = 0x7E1;
				break;
			case 2:
				foton_diag_rq_data.foton_diag_ecu_seq[j].ecu_canid = 0x724;
				break;
				
		}
		foton_diag_rq_data.foton_diag_ecu_seq[j].diag_sev = 0x22;
		foton_ecu_sev22[j].diag_sev_type = SEV_typ;
		foton_ecu_sev22[j].diag_sev_time = remote_sev_22_time;
		foton_ecu_sev22[j].did_total_number =DID_num;
		for(;i<DID_num;i++)
		{
			foton_ecu_sev22[j].did_22_rq[i].DID[0] = DID_22[i]>>8;
		    foton_ecu_sev22[j].did_22_rq[i].DID[1] = DID_22[i];
		}
	}
	ft_remotediag_uds_hanle();
}

void test_remotediag_22_test_0109(unsigned char type,unsigned char ecu_id,unsigned char did_number,unsigned char diag_time)
{
	
	memset(&foton_diag_rq_data,0,sizeof(FOTON_REMOTEDIAG_REQUEST));
	memset(&foton_ecu_sev14,0,10*sizeof(FOTON_ECU_SEV14));
	memset(&foton_ecu_sev19h2,0,10*sizeof(FOTON_ECU_SEV19H2));
	memset(&foton_ecu_sev19h4,0,10*sizeof(FOTON_ECU_SEV19H4));
	memset(&foton_ecu_sev22,0,10*sizeof(FOTON_ECU_SEV22));
	
	memset(&foton_diag_rsp_data,0,sizeof(FOTON_REMOTEDIAG_RESPONE));
	//memset(&foton_ecu_sev14,0,10*sizeof(foton_ecu_sev14));
	memset(&foton_ecu_sev19h2_rsp,0,10*sizeof(FOTON_ECU_SEV19H2_RSP));
	memset(&foton_ecu_sev19h4_rsp,0,10*sizeof(FOTON_ECU_SEV19H4_RSP));
	memset(&foton_ecu_sev22_rsp,0,10*sizeof(FOTON_ECU_SEV22_RSP));

	memset(&foton_sev22_ds,0,REMOTEDIAG_DURATION_MAX_CNT*sizeof(FOTON_ECU_SEV22_RSP_22));
	
	if(type == 0)//fei data stream
	{
       foton_diag_rq_data.ecu_total_number = 0x01;
	   foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x22;
	   foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = ecu_id;
	   foton_ecu_sev22[0].did_total_number = did_number;

	   foton_ecu_sev22[0].diag_sev_type = type;
	   foton_ecu_sev22[0].diag_sev_time = 0;
	   
	}
	else if(type == 1)//data stream
	{
		foton_diag_rq_data.ecu_total_number = 0x01;
	    foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x22;
	    foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = ecu_id;
		foton_ecu_sev22[0].did_total_number = did_number;
		
		foton_ecu_sev22[0].diag_sev_type = type;
		foton_ecu_sev22[0].diag_sev_time = diag_time;
		if(did_number == 1)
		{
		    if(ecu_id == 0)
		    {
				foton_ecu_sev22[0].did_22_rq[0].DID[0] = 0xE7;
				foton_ecu_sev22[0].did_22_rq[0].DID[1] = 0x82;
			}
			else if(ecu_id == 1)
			{
				foton_ecu_sev22[0].did_22_rq[0].DID[0] = 0xE3;
				foton_ecu_sev22[0].did_22_rq[0].DID[1] = 0x32;

			}
			else if(ecu_id == 2)
			{
                foton_ecu_sev22[0].did_22_rq[0].DID[0] = 0xE5;
				foton_ecu_sev22[0].did_22_rq[0].DID[1] = 0x31;
			}
			
		}
		if(did_number == 2)
		{
		    if(ecu_id == 0)
		    {
		    foton_ecu_sev22[0].did_22_rq[0].DID[0] = 0xE7;
            foton_ecu_sev22[0].did_22_rq[0].DID[1] = 0x81;
            foton_ecu_sev22[0].did_22_rq[1].DID[0] = 0xE7;
            foton_ecu_sev22[0].did_22_rq[1].DID[1] = 0x82;
		    }
			else if(ecu_id == 1)
		    {
		     foton_ecu_sev22[0].did_22_rq[0].DID[0] = 0xE3;
            foton_ecu_sev22[0].did_22_rq[0].DID[1] =  0x31;
            foton_ecu_sev22[0].did_22_rq[1].DID[0] = 0xE3;
            foton_ecu_sev22[0].did_22_rq[1].DID[1] = 0x32;
		    }
			else if(ecu_id == 2)
		    {
		     foton_ecu_sev22[0].did_22_rq[0].DID[0] = 0xE5;
            foton_ecu_sev22[0].did_22_rq[0].DID[1] = 0x30;
            foton_ecu_sev22[0].did_22_rq[1].DID[0] = 0xE5;
            foton_ecu_sev22[0].did_22_rq[1].DID[1] = 0x31;
		    }
			
			
		}
		if(did_number == 5)
		{
			if(ecu_id == 1)
		    {
		    foton_ecu_sev22[0].did_22_rq[0].DID[0] = 0xE3;
            foton_ecu_sev22[0].did_22_rq[0].DID[1] =  0x31;
            foton_ecu_sev22[0].did_22_rq[1].DID[0] = 0xE3;
            foton_ecu_sev22[0].did_22_rq[1].DID[1] =  0x32;
            foton_ecu_sev22[0].did_22_rq[2].DID[0] = 0xE3;
            foton_ecu_sev22[0].did_22_rq[2].DID[1] =  0x33;
            foton_ecu_sev22[0].did_22_rq[3].DID[0] = 0xE3;
            foton_ecu_sev22[0].did_22_rq[3].DID[1] =  0x34;
            foton_ecu_sev22[0].did_22_rq[4].DID[0] = 0xE3;
            foton_ecu_sev22[0].did_22_rq[4].DID[1] =  0x35;
			}
			
		}
		if(did_number == 10)
		{
		    if(ecu_id == 1)
		    {
		    foton_ecu_sev22[0].did_22_rq[0].DID[0] = 0xE3;
            foton_ecu_sev22[0].did_22_rq[0].DID[1] =  0x31;
            foton_ecu_sev22[0].did_22_rq[1].DID[0] = 0xE3;
            foton_ecu_sev22[0].did_22_rq[1].DID[1] =  0x32;
            foton_ecu_sev22[0].did_22_rq[2].DID[0] = 0xE3;
            foton_ecu_sev22[0].did_22_rq[2].DID[1] =  0x33;
            foton_ecu_sev22[0].did_22_rq[3].DID[0] = 0xE3;
            foton_ecu_sev22[0].did_22_rq[3].DID[1] =  0x34;
            foton_ecu_sev22[0].did_22_rq[4].DID[0] = 0xE3;
            foton_ecu_sev22[0].did_22_rq[4].DID[1] =  0x35;
			foton_ecu_sev22[0].did_22_rq[5].DID[0] = 0xE3;
            foton_ecu_sev22[0].did_22_rq[5].DID[1] =  0x36;
            foton_ecu_sev22[0].did_22_rq[6].DID[0] = 0xE3;
            foton_ecu_sev22[0].did_22_rq[6].DID[1] =  0x38;
            foton_ecu_sev22[0].did_22_rq[7].DID[0] = 0xE3;
            foton_ecu_sev22[0].did_22_rq[7].DID[1] =  0x3A;
            foton_ecu_sev22[0].did_22_rq[8].DID[0] = 0xE3;
            foton_ecu_sev22[0].did_22_rq[8].DID[1] =  0x3C;
            foton_ecu_sev22[0].did_22_rq[9].DID[0] = 0xE3;
            foton_ecu_sev22[0].did_22_rq[9].DID[1] =  0x3D;
			}
			if(ecu_id == 0)
		    {
		    foton_ecu_sev22[0].did_22_rq[0].DID[0] = 0xE7;
            foton_ecu_sev22[0].did_22_rq[0].DID[1] =  0x81;
            foton_ecu_sev22[0].did_22_rq[1].DID[0] = 0xE7;
            foton_ecu_sev22[0].did_22_rq[1].DID[1] =  0x82;
            foton_ecu_sev22[0].did_22_rq[2].DID[0] = 0xE7;
            foton_ecu_sev22[0].did_22_rq[2].DID[1] =  0x83;
            foton_ecu_sev22[0].did_22_rq[3].DID[0] = 0xE7;
            foton_ecu_sev22[0].did_22_rq[3].DID[1] =  0x84;
            foton_ecu_sev22[0].did_22_rq[4].DID[0] = 0xE7;
            foton_ecu_sev22[0].did_22_rq[4].DID[1] =  0x85;
			foton_ecu_sev22[0].did_22_rq[5].DID[0] = 0xE7;
            foton_ecu_sev22[0].did_22_rq[5].DID[1] =  0x86;
			foton_ecu_sev22[0].did_22_rq[6].DID[0] = 0xE7;
            foton_ecu_sev22[0].did_22_rq[6].DID[1] =  0x87;
			foton_ecu_sev22[0].did_22_rq[7].DID[0] = 0xE7;
            foton_ecu_sev22[0].did_22_rq[7].DID[1] =  0x88;
			foton_ecu_sev22[0].did_22_rq[8].DID[0] = 0xE7;
            foton_ecu_sev22[0].did_22_rq[8].DID[1] =  0x89;
			foton_ecu_sev22[0].did_22_rq[9].DID[0] = 0xE7;
            foton_ecu_sev22[0].did_22_rq[9].DID[1] =  0x8A;
			}
			if(ecu_id == 2)
		    {
		    foton_ecu_sev22[0].did_22_rq[0].DID[0] = 0xE5;
            foton_ecu_sev22[0].did_22_rq[0].DID[1] =  0x30;
            foton_ecu_sev22[0].did_22_rq[1].DID[0] = 0xE5;
            foton_ecu_sev22[0].did_22_rq[1].DID[1] =  0x31;
            foton_ecu_sev22[0].did_22_rq[2].DID[0] = 0xE5;
            foton_ecu_sev22[0].did_22_rq[2].DID[1] =  0x32;
            foton_ecu_sev22[0].did_22_rq[3].DID[0] = 0xE5;
            foton_ecu_sev22[0].did_22_rq[3].DID[1] =  0x33;
            foton_ecu_sev22[0].did_22_rq[4].DID[0] = 0xE5;
            foton_ecu_sev22[0].did_22_rq[4].DID[1] =  0x34;
			foton_ecu_sev22[0].did_22_rq[5].DID[0] = 0xE5;
            foton_ecu_sev22[0].did_22_rq[5].DID[1] =  0x35;
            foton_ecu_sev22[0].did_22_rq[6].DID[0] = 0xE5;
            foton_ecu_sev22[0].did_22_rq[6].DID[1] =  0x36;
            foton_ecu_sev22[0].did_22_rq[7].DID[0] = 0xE5;
            foton_ecu_sev22[0].did_22_rq[7].DID[1] =  0x37;
            foton_ecu_sev22[0].did_22_rq[8].DID[0] = 0xE5;
            foton_ecu_sev22[0].did_22_rq[8].DID[1] =  0x38;
            foton_ecu_sev22[0].did_22_rq[9].DID[0] = 0xE5;
            foton_ecu_sev22[0].did_22_rq[9].DID[1] =  0x39;
			}
		
		}

	}
	ft_remotediag_uds_hanle();
}
void test_remotediag_22_test_0109_2(unsigned char ecu_number,unsigned char did_number)
{
	//int i = 0,j = 0,m= 0;
	
	memset(&foton_diag_rq_data,0,sizeof(FOTON_REMOTEDIAG_REQUEST));
	memset(&foton_ecu_sev14,0,10*sizeof(FOTON_ECU_SEV14));
	memset(&foton_ecu_sev19h2,0,10*sizeof(FOTON_ECU_SEV19H2));
	memset(&foton_ecu_sev19h4,0,10*sizeof(FOTON_ECU_SEV19H4));
	memset(&foton_ecu_sev22,0,10*sizeof(FOTON_ECU_SEV22));
	
	memset(&foton_diag_rsp_data,0,sizeof(FOTON_REMOTEDIAG_RESPONE));
	//memset(&foton_ecu_sev14,0,10*sizeof(foton_ecu_sev14));
	memset(&foton_ecu_sev19h2_rsp,0,10*sizeof(FOTON_ECU_SEV19H2_RSP));
	memset(&foton_ecu_sev19h4_rsp,0,10*sizeof(FOTON_ECU_SEV19H4_RSP));
	memset(&foton_ecu_sev22_rsp,0,10*sizeof(FOTON_ECU_SEV22_RSP));

	memset(&foton_sev22_ds,0,REMOTEDIAG_DURATION_MAX_CNT*sizeof(FOTON_ECU_SEV22_RSP_22));

       foton_diag_rq_data.ecu_total_number = ecu_number;
	   if(2 == ecu_number)
	   {
		   foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x22;
		   foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 1;
		   foton_ecu_sev22[0].did_total_number = 1;
		   
		   foton_ecu_sev22[0].diag_sev_type = 0;
		   foton_ecu_sev22[0].diag_sev_time = 0;
		   foton_ecu_sev22[0].did_22_rq[0].DID[0] = 0xF1 ;
		   foton_ecu_sev22[0].did_22_rq[0].DID[1] = 0x83 ;

		   foton_diag_rq_data.foton_diag_ecu_seq[1].diag_sev = 0x22;
		   foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_id = 0;
		   foton_ecu_sev22[1].did_total_number = 1;
		   
		   foton_ecu_sev22[1].diag_sev_type = 0;
		   foton_ecu_sev22[1].diag_sev_time = 0;
		   foton_ecu_sev22[1].did_22_rq[0].DID[0] = 0xF1 ;
		   foton_ecu_sev22[1].did_22_rq[0].DID[1] = 0x83 ;
		   			 
					
	   }
	   else if(3 == ecu_number)
	   {
	       if(3 == did_number)
	       	{
		   foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x22;
		   foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 1;
		   foton_ecu_sev22[0].did_total_number = 1;
					 
		   foton_ecu_sev22[0].diag_sev_type = 0;
		   foton_ecu_sev22[0].diag_sev_time = 0;
		   foton_ecu_sev22[0].did_22_rq[0].DID[0] = 0xF1 ;
		   foton_ecu_sev22[0].did_22_rq[0].DID[1] = 0x83 ;

		   foton_diag_rq_data.foton_diag_ecu_seq[1].diag_sev = 0x22;
		   foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_id = 0;
		   foton_ecu_sev22[1].did_total_number = 1;
		   
		   foton_ecu_sev22[1].diag_sev_type = 0;
		   foton_ecu_sev22[1].diag_sev_time = 0;
		   foton_ecu_sev22[1].did_22_rq[0].DID[0] = 0xF1 ;
		   foton_ecu_sev22[1].did_22_rq[0].DID[1] = 0x83 ;
		   
		    foton_diag_rq_data.foton_diag_ecu_seq[2].diag_sev = 0x22;
		   foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_id = 2;
		   foton_ecu_sev22[2].did_total_number = 1;
		   
		   foton_ecu_sev22[2].diag_sev_type = 0;
		   foton_ecu_sev22[2].diag_sev_time = 0;
		   foton_ecu_sev22[2].did_22_rq[0].DID[0] = 0xF1 ;
		   foton_ecu_sev22[2].did_22_rq[0].DID[1] = 0x83 ;
	       	}
		   else if(10 == did_number)
		   {
              foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x22;
		      foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 1;
		      foton_ecu_sev22[0].did_total_number = 4;
					 
		      foton_ecu_sev22[0].diag_sev_type = 0;
		      foton_ecu_sev22[0].diag_sev_time = 0;
			  	
		      foton_ecu_sev22[0].did_22_rq[0].DID[0] = 0xF1 ;
		      foton_ecu_sev22[0].did_22_rq[0].DID[1] = 0x83 ;
			  foton_ecu_sev22[0].did_22_rq[1].DID[0] = 0xF1 ;
		      foton_ecu_sev22[0].did_22_rq[1].DID[1] = 0x95 ;
			  foton_ecu_sev22[0].did_22_rq[2].DID[0] = 0xF1 ;
		      foton_ecu_sev22[0].did_22_rq[2].DID[1] = 0x93 ;
			  foton_ecu_sev22[0].did_22_rq[3].DID[0] = 0xF1 ;
		      foton_ecu_sev22[0].did_22_rq[3].DID[1] = 0xEE ;

			  foton_diag_rq_data.foton_diag_ecu_seq[1].diag_sev = 0x22;
		      foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_id = 0;
		      foton_ecu_sev22[1].did_total_number = 3;
					 
		      foton_ecu_sev22[1].diag_sev_type = 0;
		      foton_ecu_sev22[1].diag_sev_time = 0;
			  	
		      foton_ecu_sev22[1].did_22_rq[0].DID[0] = 0xF1 ;
		      foton_ecu_sev22[1].did_22_rq[0].DID[1] = 0x83 ;
			  foton_ecu_sev22[1].did_22_rq[1].DID[0] = 0xF1 ;
		      foton_ecu_sev22[1].did_22_rq[1].DID[1] = 0xA1 ;
			  foton_ecu_sev22[1].did_22_rq[2].DID[0] = 0xF1 ;
		      foton_ecu_sev22[1].did_22_rq[2].DID[1] = 0x8A ;


			   foton_diag_rq_data.foton_diag_ecu_seq[2].diag_sev = 0x22;
		      foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_id = 2;
		      foton_ecu_sev22[2].did_total_number = 3;
					 
		      foton_ecu_sev22[2].diag_sev_type = 0;
		      foton_ecu_sev22[2].diag_sev_time = 0;
			  	
		      foton_ecu_sev22[2].did_22_rq[0].DID[0] = 0xF1 ;
		      foton_ecu_sev22[2].did_22_rq[0].DID[1] = 0x83 ;
			  foton_ecu_sev22[2].did_22_rq[1].DID[0] = 0xF1 ;
		      foton_ecu_sev22[2].did_22_rq[1].DID[1] = 0x8A ;
			  foton_ecu_sev22[2].did_22_rq[2].DID[0] = 0xF1 ;
		      foton_ecu_sev22[2].did_22_rq[2].DID[1] = 0x90 ;

		   }

	   }
		
	ft_remotediag_uds_hanle();
}
void test_remotediag_22_test_0109_3(unsigned char ecu_number,unsigned char did_number,unsigned char time)
{
	   //int i = 0,j = 0,m= 0;
		
		memset(&foton_diag_rq_data,0,sizeof(FOTON_REMOTEDIAG_REQUEST));
		memset(&foton_ecu_sev14,0,10*sizeof(FOTON_ECU_SEV14));
		memset(&foton_ecu_sev19h2,0,10*sizeof(FOTON_ECU_SEV19H2));
		memset(&foton_ecu_sev19h4,0,10*sizeof(FOTON_ECU_SEV19H4));
		memset(&foton_ecu_sev22,0,10*sizeof(FOTON_ECU_SEV22));
		
		memset(&foton_diag_rsp_data,0,sizeof(FOTON_REMOTEDIAG_RESPONE));
		//memset(&foton_ecu_sev14,0,10*sizeof(foton_ecu_sev14));
		memset(&foton_ecu_sev19h2_rsp,0,10*sizeof(FOTON_ECU_SEV19H2_RSP));
		memset(&foton_ecu_sev19h4_rsp,0,10*sizeof(FOTON_ECU_SEV19H4_RSP));
		memset(&foton_ecu_sev22_rsp,0,10*sizeof(FOTON_ECU_SEV22_RSP));
	
		memset(&foton_sev22_ds,0,REMOTEDIAG_DURATION_MAX_CNT*sizeof(FOTON_ECU_SEV22_RSP_22));
		
		foton_diag_rq_data.ecu_total_number = ecu_number;

	   if(2 == ecu_number)
	   {
	        foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x22;
		   foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 1;
		   foton_ecu_sev22[0].did_total_number = 1;
		   
		   foton_ecu_sev22[0].diag_sev_type = 1;
		   foton_ecu_sev22[0].diag_sev_time = time;
		   foton_ecu_sev22[0].did_22_rq[0].DID[0] = 0xE3 ;
		   foton_ecu_sev22[0].did_22_rq[0].DID[1] = 0x31 ;

		   foton_diag_rq_data.foton_diag_ecu_seq[1].diag_sev = 0x22;
		   foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_id = 0;
		   foton_ecu_sev22[1].did_total_number = 1;
		   
		   foton_ecu_sev22[1].diag_sev_type = 1;
		   foton_ecu_sev22[1].diag_sev_time = time;
		   foton_ecu_sev22[1].did_22_rq[0].DID[0] = 0xE7 ;
		   foton_ecu_sev22[1].did_22_rq[0].DID[1] = 0x81 ;
	   }
	   else  if(3 == ecu_number)
	   {
           if(3 == did_number)
	       	{
		   foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x22;
		   foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 1;
		   foton_ecu_sev22[0].did_total_number = 1;
					 
		   foton_ecu_sev22[0].diag_sev_type = 1;
		   foton_ecu_sev22[0].diag_sev_time = time;
		   foton_ecu_sev22[0].did_22_rq[0].DID[0] = 0xE3 ;
		   foton_ecu_sev22[0].did_22_rq[0].DID[1] = 0x31 ;

		   foton_diag_rq_data.foton_diag_ecu_seq[1].diag_sev = 0x22;
		   foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_id = 0;
		   foton_ecu_sev22[1].did_total_number = 1;
		   
		    foton_ecu_sev22[1].diag_sev_type = 1;
		   foton_ecu_sev22[1].diag_sev_time = time;
		   foton_ecu_sev22[1].did_22_rq[0].DID[0] = 0xE7 ;
		   foton_ecu_sev22[1].did_22_rq[0].DID[1] = 0x81 ;
		   
		    foton_diag_rq_data.foton_diag_ecu_seq[2].diag_sev = 0x22;
		   foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_id = 2;
		   foton_ecu_sev22[2].did_total_number = 1;
		   
		   foton_ecu_sev22[2].diag_sev_type = 1;
		   foton_ecu_sev22[2].diag_sev_time = time;
		   foton_ecu_sev22[2].did_22_rq[0].DID[0] = 0xE5 ;
		   foton_ecu_sev22[2].did_22_rq[0].DID[1] = 0x30 ;
	       	}
		   else if(10 == did_number)
		   {
              foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x22;
		      foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 1;
		      foton_ecu_sev22[0].did_total_number = 4;
					 
		      foton_ecu_sev22[0].diag_sev_type = 1;
		      foton_ecu_sev22[0].diag_sev_time = time;
			  	
		      foton_ecu_sev22[0].did_22_rq[0].DID[0] = 0xE3 ;
		      foton_ecu_sev22[0].did_22_rq[0].DID[1] = 0x31 ;
			  foton_ecu_sev22[0].did_22_rq[1].DID[0] = 0xE3 ;
		      foton_ecu_sev22[0].did_22_rq[1].DID[1] = 0x32 ;
			  foton_ecu_sev22[0].did_22_rq[2].DID[0] = 0xE3 ;
		      foton_ecu_sev22[0].did_22_rq[2].DID[1] = 0x33 ;
			  foton_ecu_sev22[0].did_22_rq[3].DID[0] = 0xE3 ;
		      foton_ecu_sev22[0].did_22_rq[3].DID[1] = 0x34 ;

			  foton_diag_rq_data.foton_diag_ecu_seq[1].diag_sev = 0x22;
		      foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_id = 0;
		      foton_ecu_sev22[1].did_total_number = 3;
					 
		      foton_ecu_sev22[1].diag_sev_type = 1;
		      foton_ecu_sev22[1].diag_sev_time = time;
			  	
		      foton_ecu_sev22[1].did_22_rq[0].DID[0] = 0xE7 ;
		      foton_ecu_sev22[1].did_22_rq[0].DID[1] = 0x81 ;
			  foton_ecu_sev22[1].did_22_rq[1].DID[0] = 0xE7 ;
		      foton_ecu_sev22[1].did_22_rq[1].DID[1] = 0x82 ;
			  foton_ecu_sev22[1].did_22_rq[2].DID[0] = 0xE7 ;
		      foton_ecu_sev22[1].did_22_rq[2].DID[1] = 0x83 ;


			   foton_diag_rq_data.foton_diag_ecu_seq[2].diag_sev = 0x22;
		      foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_id = 2;
		      foton_ecu_sev22[2].did_total_number = 3;
					 
		      foton_ecu_sev22[2].diag_sev_type = 1;
		      foton_ecu_sev22[2].diag_sev_time = time;
			  	
		      foton_ecu_sev22[2].did_22_rq[0].DID[0] = 0xE5 ;
		      foton_ecu_sev22[2].did_22_rq[0].DID[1] = 0x30 ;
			  foton_ecu_sev22[2].did_22_rq[1].DID[0] = 0xE5 ;
		      foton_ecu_sev22[2].did_22_rq[1].DID[1] = 0x31 ;
			  foton_ecu_sev22[2].did_22_rq[2].DID[0] = 0xE5 ;
		      foton_ecu_sev22[2].did_22_rq[2].DID[1] = 0x32 ;

		   }
	     

	   }
    ft_remotediag_uds_hanle();
}

void test_remotediag_19h4_0127(unsigned char ecu_number,unsigned char ecu_id,unsigned char dtc_number,int dtc1,int dtc2,int dtc3)
{
    //char i = 0;
    memset(&foton_diag_rq_data,0,sizeof(FOTON_REMOTEDIAG_REQUEST));
	memset(&foton_ecu_sev14,0,10*sizeof(FOTON_ECU_SEV14));
	memset(&foton_ecu_sev19h2,0,10*sizeof(FOTON_ECU_SEV19H2));
	memset(&foton_ecu_sev19h4,0,10*sizeof(FOTON_ECU_SEV19H4));
	memset(&foton_ecu_sev22,0,10*sizeof(FOTON_ECU_SEV22));
	
	memset(&foton_diag_rsp_data,0,sizeof(FOTON_REMOTEDIAG_RESPONE));
	//memset(&foton_ecu_sev14,0,10*sizeof(foton_ecu_sev14));
	memset(&foton_ecu_sev19h2_rsp,0,10*sizeof(FOTON_ECU_SEV19H2_RSP));
	memset(&foton_ecu_sev19h4_rsp,0,10*sizeof(FOTON_ECU_SEV19H4_RSP));
	memset(&foton_ecu_sev22_rsp,0,10*sizeof(FOTON_ECU_SEV22_RSP));
	
	memset(&foton_sev22_ds,0,REMOTEDIAG_DURATION_MAX_CNT*sizeof(FOTON_ECU_SEV22_RSP_22));
		
	foton_diag_rq_data.ecu_total_number=ecu_number;//vcu 1: bms 2   mcu 3
	if(ecu_number == 1)
	{
		if(ecu_id == 1)
		{
           foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_seq_number = 0x01;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 0x00;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_attribute = 0x00;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_canid = 0x7E2;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x19;
           foton_ecu_sev19h4[0].sev_sub = 0x04;
		}
		else if(ecu_id == 2)
		{
			foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_seq_number = 0x01;
			foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 0x01;
			foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_attribute = 0x00;
		    foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_canid = 0x7E1;
		    foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x19;
			foton_ecu_sev19h4[0].sev_sub = 0x04;
		}
		else if(ecu_id == 3)
		{
		    foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_seq_number = 0x01;
			foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 0x02;
			foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_attribute = 0x00;
		    foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_canid = 0x724;
		    foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x19;
			foton_ecu_sev19h4[0].sev_sub = 0x04;
		}
		
		foton_ecu_sev19h4[0].dtc_number = dtc_number;
	    if(dtc_number == 1)
	    {
 	       foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[0] = (dtc1>>16)&0xff;
 	       foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[1] = (dtc1>>8)&0xff;
 	       foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[2] = dtc1&0xff;
 	       foton_ecu_sev19h4[0].freeze_record_code = 0xff;	
	    }
		else if(dtc_number == 2)
		{
			foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[0] = (dtc1>>16)&0xff;
			foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[1] = (dtc1>>8)&0xff;
			foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[2] = dtc1&0xff;
			foton_ecu_sev19h4[0].dtc_1904_rq[1].dtc[0] = (dtc2>>16)&0xff;
			foton_ecu_sev19h4[0].dtc_1904_rq[1].dtc[1] = (dtc2>>8)&0xff;
			foton_ecu_sev19h4[0].dtc_1904_rq[1].dtc[2] = dtc2&0xff;
			foton_ecu_sev19h4[0].freeze_record_code = 0xff; 

		}

	}
	else if(ecu_number == 2)
	{
		if(ecu_id == 3)
		{
		   foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_seq_number = 0x01;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 0x00;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_attribute = 0x00;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_canid = 0x7E2;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x19;
           foton_ecu_sev19h4[0].sev_sub = 0x04;
		   foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_seq_number = 0x02;
 	       foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_id = 0x01;
 	       foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_attribute = 0x00;
 	       foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_canid = 0x7E1;
 	       foton_diag_rq_data.foton_diag_ecu_seq[1].diag_sev = 0x19;
           foton_ecu_sev19h4[1].sev_sub = 0x04;
		}
		else if(ecu_id == 4)
		{
		   foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_seq_number = 0x01;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 0x00;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_attribute = 0x00;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_canid = 0x7E2;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x19;
           foton_ecu_sev19h4[0].sev_sub = 0x04;
		   foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_seq_number = 0x02;
 	       foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_id = 0x02;
 	       foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_attribute = 0x00;
 	       foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_canid = 0x724;
 	       foton_diag_rq_data.foton_diag_ecu_seq[1].diag_sev = 0x19;
           foton_ecu_sev19h4[1].sev_sub = 0x04;
		}
		else if(ecu_id == 5)
		{
		   foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_seq_number = 0x01;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 0x01;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_attribute = 0x00;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_canid = 0x7E1;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x19;
           foton_ecu_sev19h4[0].sev_sub = 0x04;
		   foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_seq_number = 0x02;
 	       foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_id = 0x02;
 	       foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_attribute = 0x00;
 	       foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_canid = 0x724;
 	       foton_diag_rq_data.foton_diag_ecu_seq[1].diag_sev = 0x19;
           foton_ecu_sev19h4[1].sev_sub = 0x04;		
		}
		foton_ecu_sev19h4[0].dtc_number = 0x01;
 	    foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[0] = (dtc1>>16)&0xff;
 	    foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[1] = (dtc1>>8)&0xff;
 	    foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[2] = dtc1&0xff;
 	    foton_ecu_sev19h4[0].freeze_record_code = 0xff;	
		foton_ecu_sev19h4[1].dtc_number = 0x01;
		foton_ecu_sev19h4[1].dtc_1904_rq[0].dtc[0] = (dtc2>>16)&0xff;
		foton_ecu_sev19h4[1].dtc_1904_rq[0].dtc[1] = (dtc2>>8)&0xff;
		foton_ecu_sev19h4[1].dtc_1904_rq[0].dtc[2] = dtc2&0xff;
		foton_ecu_sev19h4[1].freeze_record_code = 0xff; 

	}
	else if(ecu_number == 3)
	{
		if(ecu_id == 6)
		{
		   foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_seq_number = 0x01;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 0x00;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_attribute = 0x00;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_canid = 0x7E2;
 	       foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x19;
           foton_ecu_sev19h4[0].sev_sub = 0x04;
		   foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_seq_number = 0x02;
 	       foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_id = 0x01;
 	       foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_attribute = 0x00;
 	       foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_canid = 0x7E1;
 	       foton_diag_rq_data.foton_diag_ecu_seq[1].diag_sev = 0x19;
           foton_ecu_sev19h4[1].sev_sub = 0x04;
		   foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_seq_number = 0x03;
 	       foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_id = 0x02;
 	       foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_attribute = 0x00;
 	       foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_canid = 0x724;
 	       foton_diag_rq_data.foton_diag_ecu_seq[2].diag_sev = 0x19;
           foton_ecu_sev19h4[2].sev_sub = 0x04;
		}
		foton_ecu_sev19h4[0].dtc_number = 0x01;
		foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[0] = (dtc1>>16)&0xff;
 	    foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[1] = (dtc1>>8)&0xff;
 	    foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[2] = dtc1&0xff;
 	    foton_ecu_sev19h4[0].freeze_record_code = 0xff;	
		foton_ecu_sev19h4[1].dtc_number = 0x01;
		foton_ecu_sev19h4[1].dtc_1904_rq[0].dtc[0] = (dtc2>>16)&0xff;
 	    foton_ecu_sev19h4[1].dtc_1904_rq[0].dtc[1] = (dtc2>>8)&0xff;
 	    foton_ecu_sev19h4[1].dtc_1904_rq[0].dtc[2] = dtc2&0xff;
 	    foton_ecu_sev19h4[1].freeze_record_code = 0xff;	
		foton_ecu_sev19h4[2].dtc_number = 0x01;
		foton_ecu_sev19h4[2].dtc_1904_rq[0].dtc[0] = (dtc3>>16)&0xff;
 	    foton_ecu_sev19h4[2].dtc_1904_rq[0].dtc[1] = (dtc3>>8)&0xff;
 	    foton_ecu_sev19h4[2].dtc_1904_rq[0].dtc[2] = dtc3&0xff;
 	    foton_ecu_sev19h4[2].freeze_record_code = 0xff;	
	}
	ft_remotediag_uds_hanle();

	#if 0
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_seq_number = 0x01;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_id = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[0].ecu_canid = 0x7E2;
	foton_diag_rq_data.foton_diag_ecu_seq[0].diag_sev = 0x19;
    foton_ecu_sev19h4[0].sev_sub = 0x04;
	foton_ecu_sev19h4[0].dtc_number = 0x01;
	foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[0] = 0x12;
	foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[1] = 0x00;
	foton_ecu_sev19h4[0].dtc_1904_rq[0].dtc[2] = 0x43;
	foton_ecu_sev19h4[0].freeze_record_code = 0xff;	

	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_seq_number = 0x02;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_id = 0x01;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[1].ecu_canid = 0x7E1;
	foton_diag_rq_data.foton_diag_ecu_seq[1].diag_sev = 0x19;
    foton_ecu_sev19h4[1].sev_sub = 0x04;
	foton_ecu_sev19h4[1].dtc_number = 0x01;
	foton_ecu_sev19h4[1].dtc_1904_rq[0].dtc[0] = 0x13;
	foton_ecu_sev19h4[1].dtc_1904_rq[0].dtc[1] = 0x01;
	foton_ecu_sev19h4[1].dtc_1904_rq[0].dtc[2] = 0x22;
	foton_ecu_sev19h4[1].freeze_record_code = 0xff;	

	foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_seq_number = 0x03;
	foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_id = 0x02;
	foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_attribute = 0x00;
	foton_diag_rq_data.foton_diag_ecu_seq[2].ecu_canid = 0x724;
	foton_diag_rq_data.foton_diag_ecu_seq[2].diag_sev = 0x19;
    foton_ecu_sev19h4[2].sev_sub = 0x04;
	foton_ecu_sev19h4[2].dtc_number = 0x01;
	foton_ecu_sev19h4[2].dtc_1904_rq[0].dtc[0] = 0x12;
	foton_ecu_sev19h4[2].dtc_1904_rq[0].dtc[1] = 0x03;
	foton_ecu_sev19h4[2].dtc_1904_rq[0].dtc[2] = 0x00;
	foton_ecu_sev19h4[2].freeze_record_code = 0xff;	
	ft_remotediag_uds_hanle();
    #endif
}


int ft_remotediag_uds_hanle(void)
{
    unsigned char i = 0 ,j = 0,count=0,m=0;
	unsigned char ecu_total_number = 0;
	unsigned char diag_sev = 0;
    unsigned char request_channel = 0;
	unsigned int pid = 0;
	unsigned int rid = 0;
    unsigned char old_ver = 0;   // 原有已开发系统诊断报文不足8字节 可沿用0x55填充，新开发系统按照0xCC填充
	char response_data[1024];
	int response_data_len = 0;
	unsigned char requeset_subfun[64] = {0};
    int result = 0;
	ecu_total_number = foton_diag_rq_data.ecu_total_number;
	//printf("ecu_total_number = %d\r\n",ecu_total_number);
    for(i = 0;i < ecu_total_number;i++)
    {
        diag_sev = foton_diag_rq_data.foton_diag_ecu_seq[i].diag_sev;
		//printf("diag_sev = %d\r\n",diag_sev);
		// request_channel = foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_canid >> 31;
		//printf("request_channel = %d\r\n",request_channel);
		//printf("ecu_id = %d\r\n",foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id);
        // if(foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id)
        // {
        if(foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id == VCU_BLOCK || \
            foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id == BMS_BLOCK || \
            foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id == MCU_BLOCK || \
            foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id == TBOX_BLOCK)
        {
            pid = remotediag_block_info_old[foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id].req_canid;
            rid = remotediag_block_info_old[foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id].resp_canid;
			request_channel = ( (dev_get_part_no() == L179400000092)?(1):(remotediag_block_info_old[foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id].can_port));
            old_ver = 0;
        }
        else if(foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id == DEFINE_BLOCK)
        {
            rid = remotediag_find_ecu_resp_canid(foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_canid);
            if(rid)
            {
                pid = foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_canid ;
				request_channel = remotediag_find_ecu_resp_canport(foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_canid);
            }
            else
            {
                log_e(LOG_FOTON,"response canid for the ecu could not be found!");
                pid = 0;
				request_channel = 0;
            }
            old_ver = 1;
        }
        else
        {

        }
        // }

        // if(0 == foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id)//VCU
        // {
        //     pid = 0x7E2; rid = 0x7EA;
        // }
        // else if(1 == foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id)//BMS
        // {
        // 	pid = 0x7E1; rid = 0x7E9;
        // }
        // else if(2 == foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id)//MCU
        // {
        // 	pid = 0x724; rid = 0x7A4;
        // }
        // else if(5 == foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id)//TBOX
        // {
        //     pid = 0x782; rid = 0x78a;
        // }

        // if(dev_get_part_no() == L179400000092)
        // {
        //     if(request_channel != 1)
        //     {
        //         log_o(LOG_FOTON, " remote diag req regulated to CAN2");
        //         request_channel = 1;
        //     }
        // }

        switch(diag_sev)
   	    {
            case DIAG_SRV_14:
				  requeset_subfun[0] = foton_ecu_sev14[i].diag_14sev_sub[0] ;
				  requeset_subfun[1] = foton_ecu_sev14[i].diag_14sev_sub[1] ;
				  requeset_subfun[2] = foton_ecu_sev14[i].diag_14sev_sub[2] ;
				 remotediag_uds_code = 0;
				 remotediag_rsp_sid = 0;
				 for(j = 0;j < 3;j++)
				 {
                    result =  RemoteDiag_Uds_Serv_List[REMOTEDIAG_UDS_14SERV].ServFun(request_channel,\
                    pid,rid,requeset_subfun,response_data,&response_data_len,old_ver);

					 //printf("22222   remotediag_uds_code = %d\r\n",remotediag_uds_code);
				     if(0xFFFFFFFF != remotediag_uds_code)
				     {
                          if(0 == result)
                          {
                              //foton_ecu_sev14_rsp[i].ok_or_nrc_code = 0x54;
							  foton_diag_rsp_data.diag_ecu_info[i].ok_or_not = SUCCESS;
                            log_o(LOG_FOTON,"clc dtc success!!!!\r\n");
						  }
						  else
						  {
                            if(uds_l_result() == 0x04)
                            {
                                remotediag_uds_code = 0x02;
                            }
						      //foton_ecu_sev14_rsp[i].ok_or_nrc_code = response_data[0];
							  foton_diag_rsp_data.diag_ecu_info[i].ok_or_not = FAIL;
						      remotediag_nrc_code[i] = remotediag_uds_code;
                            log_o(LOG_FOTON,"clc dtc fail!!!!\r\n");
						  }
						 
                         
						  break; 
				     }
					 else
					 { 
					     if(0x54 == remotediag_rsp_sid)
					     {
                             foton_diag_rsp_data.diag_ecu_info[i].ok_or_not = FAIL;
						     remotediag_nrc_code[i] = 0x02;
							 break;
						 }
						 else
						 {
                             foton_diag_rsp_data.diag_ecu_info[i].ok_or_not = FAIL;
						     remotediag_nrc_code[i] = 0;
					 	 }
					 }
					  remotediag_uds_code = 0;
					  remotediag_rsp_sid = 0;
				 }
			break;
		    case DIAG_SRV_19:
				if(0x02 == foton_ecu_sev19h2[i].sev_sub)
				{   
				   // foton_ecu_sev19h2_rsp[i].dtc_number = 1;
					//foton_diag_rsp_data.diag_sev = 0x02;
				  	foton_diag_rsp_data.diag_sev_sub = 0x02;

				  requeset_subfun[0] = foton_ecu_sev19h2[i].sev_sub ;
				  requeset_subfun[1] = foton_ecu_sev19h2[i].dtc_ypte ;

					remotediag_uds_code = 0;	
					remotediag_rsp_sid = 0;
				    for(j = 0;j < 3;j++)	
				    {
                        if(5 == foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id)
                        {
                            response_data_len = (int)Uds_Get_Dtc_data((unsigned char*)response_data);
                            //log_o(LOG_FOTON,"read tbox dtc %d ",response_data_len);
                            //log_hex_dump(LOG_FOTON, response_data, response_data_len);
                            memcpy(foton_ecu_sev19h2_rsp[i].dtc_data,response_data+2,response_data_len-2);
                            foton_ecu_sev19h2_rsp[i].dtc_data_len = response_data_len-2;
							foton_diag_rsp_data.diag_ecu_info[i].ok_or_not = SUCCESS;
                            break;
                        }
                        
                        result =  RemoteDiag_Uds_Serv_List[REMOTEDIAG_UDS_19H2SERV].ServFun(request_channel,\
                        pid,rid,requeset_subfun,response_data,&response_data_len,old_ver);
                        if(0xFFFFFFFF != remotediag_uds_code)
				        { 
                             if(0 == result)
                             {
							     foton_diag_rsp_data.diag_ecu_info[i].ok_or_not = SUCCESS;
						     }
						     else
						     {
                                if(uds_l_result() == 0x04)
                                {
                                    remotediag_uds_code = 0x02;
                                }
								 remotediag_nrc_code[i] = remotediag_uds_code;
							     foton_diag_rsp_data.diag_ecu_info[i].ok_or_not = FAIL;
						     }
							 memcpy(foton_ecu_sev19h2_rsp[i].dtc_data,response_data,response_data_len);
							 foton_ecu_sev19h2_rsp[i].dtc_data_len = response_data_len;
							 //printf("11  response_data_len(0x%x)  response_data[0] = 0x%x\r\n",response_data_len,response_data[0]);
                             break; 
					    }
						else
						{
						    if(0x59 == remotediag_rsp_sid)
					        {
                                foton_diag_rsp_data.diag_ecu_info[i].ok_or_not = FAIL;
						        remotediag_nrc_code[i] = 0x02;
                                log_e(LOG_FOTON,"remotediag_nrc_code 0x02");
							    break;
						     }
						     else
						     {
                                 foton_diag_rsp_data.diag_ecu_info[i].ok_or_not = FAIL;
						         remotediag_nrc_code[i] = 0;
					 	     }
                             log_e(LOG_FOTON,"remotediag_uds_code %d",remotediag_uds_code);
						}
						foton_diag_rsp_data.diag_ecu_info[i].ok_or_not = FAIL;
						remotediag_uds_code = 0;
				    }
					
				}
				else if(0x04 == foton_ecu_sev19h4[i].sev_sub)
				{
				  // foton_diag_rsp_data.diag_sev = 0x04;
				  //  foton_ecu_sev19h4_rsp[i].dtc_number = 1;
				    foton_ecu_sev19h4_rsp[i].dtc_number = foton_ecu_sev19h4[i].dtc_number;
					foton_diag_rsp_data.diag_sev_sub = 0x04;
                    for(m = 0 ;m<foton_ecu_sev19h4_rsp[i].dtc_number;m++)
                    {
					    requeset_subfun[0] = foton_ecu_sev19h4[i].sev_sub ;
					    requeset_subfun[1] = foton_ecu_sev19h4[i].dtc_1904_rq[m].dtc[0];
	                    requeset_subfun[2] = foton_ecu_sev19h4[i].dtc_1904_rq[m].dtc[1];
				     	requeset_subfun[3] = foton_ecu_sev19h4[i].dtc_1904_rq[m].dtc[2];
                        if(VCU_BLOCK == foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id)//VCU
                    	{
                            requeset_subfun[4] = 0x01;
                    	}
                        else 
                        {
                            requeset_subfun[4] = 0xFF;
                        }
					    remotediag_uds_code = 0;	
					    remotediag_rsp_sid = 0;
				        for(j = 0;j < 3;j++)
				        {
                            result =  RemoteDiag_Uds_Serv_List[REMOTEDIAG_UDS_19h4SERV].ServFun(request_channel,\
                            pid,rid,requeset_subfun,response_data,&response_data_len,old_ver);
                            log_o(LOG_FOTON,"data[0] = 0x%x   data[1] = 0x%x  len = 0x%x\r\n",response_data[0],response_data[1],response_data_len);
					
	                        if(0xFFFFFFFF != remotediag_uds_code)
				            { 
	                             if(0 == result)
	                             {
							         //foton_diag_rsp_data.diag_ecu_info[i].ok_or_not = SUCCESS;
							         foton_ecu_sev19h4_rsp[i].sev19h4_data[m].ok_or_not = SUCCESS;
						         }
						         else
						         {
                                    if(uds_l_result() == 0x04)
                                    {
                                        remotediag_uds_code = 0x02;
                                    }
								     remotediag_nrc_code[i] = remotediag_uds_code;
							        // foton_diag_rsp_data.diag_ecu_info[i].ok_or_not = FAIL;
							         foton_ecu_sev19h4_rsp[i].sev19h4_data[m].nrc_code= remotediag_uds_code; 
							         foton_ecu_sev19h4_rsp[i].sev19h4_data[m].ok_or_not = FAIL;
						         }
							     foton_ecu_sev19h4_rsp[i].sev19h4_data[m].freeeze_data_len = response_data_len; 
							     memcpy(foton_ecu_sev19h4_rsp[i].sev19h4_data[m].freeeze_data,response_data,response_data_len);
                                 log_hex_dump(LOG_FOTON, foton_ecu_sev19h4_rsp[i].sev19h4_data[m].freeeze_data, foton_ecu_sev19h4_rsp[i].sev19h4_data[m].freeeze_data_len);
	                             break;
					         }
						     else
						     {
	                            if(0x59 == remotediag_rsp_sid)
					            {
                                    foton_ecu_sev19h4_rsp[i].sev19h4_data[m].ok_or_not = FAIL;
						            //remotediag_nrc_code[i] = 0x02;
									foton_ecu_sev19h4_rsp[i].sev19h4_data[m].nrc_code = 0x02;
							        break;
						        }
						        else
						        {
                                    foton_ecu_sev19h4_rsp[i].sev19h4_data[m].ok_or_not = FAIL;
						            //remotediag_nrc_code[i] = 0;
						            foton_ecu_sev19h4_rsp[i].sev19h4_data[m].nrc_code = 0;
					 	        }
						    }
						    foton_ecu_sev19h4_rsp[i].sev19h4_data[m].ok_or_not = FAIL;
							remotediag_uds_code = 0;	
					    }
                    }
				}
		    break;
		    case DIAG_SRV_22:
				foton_ecu_sev22_rsp[i].did_number = foton_ecu_sev22[i].did_total_number;
				foton_ecu_sev22_rsp[i].diag_sev_type = foton_ecu_sev22[i].diag_sev_type;
				foton_ecu_sev22_rsp[i].hold_time = foton_ecu_sev22[i].diag_sev_time;
				if(1 == foton_ecu_sev22[i].diag_sev_type)
				{
                   remotediag_status = REMOTEDIAG_22_DATA_STEAM;
				   return 0;
				}
				for(m = 0;m < foton_ecu_sev22_rsp[i].did_number;m++)
				{
					requeset_subfun[0] = foton_ecu_sev22[i].did_22_rq[m].DID[0];
					requeset_subfun[1] = foton_ecu_sev22[i].did_22_rq[m].DID[1];
					remotediag_uds_code = 0;	
					remotediag_rsp_sid = 0;
			        for(j = 0;j < 3;j++)
					{
                        result =  RemoteDiag_Uds_Serv_List[REMOTEDIAG_UDS_22SERV].ServFun(request_channel,\
                        pid,rid,requeset_subfun,response_data,&response_data_len,old_ver);
	                    if(0xFFFFFFFF != remotediag_uds_code)
	                    {
	                        if(0 == result)
	                        {
						       // foton_diag_rsp_data.diag_ecu_info[i].ok_or_not = SUCCESS;
								foton_ecu_sev22_rsp[i].sev22_data[m].ok_or_not = SUCCESS;
							}
							else
							{    
                                if(uds_l_result() == 0x04)
                                {
                                    remotediag_uds_code = 0x02;
                                }
							   // remotediag_nrc_code[i] = remotediag_uds_code;
						       // foton_diag_rsp_data.diag_ecu_info[i].ok_or_not = FAIL;
						       	foton_ecu_sev22_rsp[i].sev22_data[m].ok_or_not = FAIL;
							    foton_ecu_sev22_rsp[i].sev22_data[m].nrc_code= remotediag_uds_code; 
							}
							memcpy(foton_ecu_sev22_rsp[i].sev22_data[m].did_data,response_data,response_data_len);
							foton_ecu_sev22_rsp[i].sev22_data[m].did_data_len = response_data_len;
	                        break; 
						
						}
						else
						{
						    if(0x62 == remotediag_rsp_sid)
					        {
                                foton_ecu_sev22_rsp[i].sev22_data[m].ok_or_not = FAIL;
						        foton_ecu_sev22_rsp[i].sev22_data[m].nrc_code = 0x02;
							    break;
						    }
						    else
						    {
                                foton_ecu_sev22_rsp[i].sev22_data[m].ok_or_not = FAIL;
						        foton_ecu_sev22_rsp[i].sev22_data[m].nrc_code = 0;
					 	    }
					   }
					   foton_ecu_sev22_rsp[i].sev22_data[m].ok_or_not = FAIL;
					   remotediag_uds_code = 0;
			        }
				}
		    break;
        }
		foton_diag_rsp_data.diag_ecu_info[i].ecu_seq_number = i+1;
		if(diag_sev==DIAG_SRV_14||(diag_sev==DIAG_SRV_22&&foton_ecu_sev22_rsp[i].diag_sev_type==0x00))
		{
			foton_diag_rsp_data.packet_seq_number= 0x01;
			foton_diag_rsp_data.packet_total_number=0x01;
			count=1;
		}
		else
		{
			foton_diag_rsp_data.packet_seq_number = i+1;
		}
		foton_diag_rsp_data.diag_ecu_info[i].ecu_id = foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id;
		foton_diag_rsp_data.diag_ecu_info[i].ecu_canid =  foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_canid;
		
    }
	if(count!=1)
	{
		foton_diag_rsp_data.packet_total_number = i;
	}
    foton_diag_rsp_data.ecu_total_number = ecu_total_number;
	foton_diag_rsp_data.diag_sev = diag_sev;
	
	remotediag_status = REMOTEDIAG_FINISH;
	return 0; 
}

int ft_remotediag_uds_hanle_22(unsigned int cnt)
{
    unsigned char ecu_total_number = 0;
	unsigned char i = 0,w = 0,j = 0;
	unsigned char diag_sev = 0;
    unsigned char request_channel = 0;
	unsigned int pid = 0;
	unsigned int rid = 0;
	unsigned char m = 0;
	unsigned char requeset_subfun[64] = {0};
    int result = 0;
	unsigned char count = 0;
	char response_data[1024];
	int response_data_len = 0;
	unsigned char nrc_match_success = 0;
    unsigned char old_ver = 0;
	static unsigned char diag_success_cnt = 0;
    ecu_total_number = foton_diag_rq_data.ecu_total_number;
    log_i(LOG_FOTON,"ecu_total_number = %02x\r\n",ecu_total_number);
	if(cnt == 0)
	{
		diag_success_cnt = 0;
	}
    for(i = 0;i < ecu_total_number;i++)
    {
        diag_sev = foton_diag_rq_data.foton_diag_ecu_seq[i].diag_sev;
        log_i(LOG_FOTON,"diag_sev = %d\r\n",diag_sev);
        // request_channel = foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_canid >> 31;
        log_i(LOG_FOTON,"request_channel = %d\r\n",request_channel);
        log_i(LOG_FOTON,"ecu_id = %d\r\n",foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id);
        if(foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id == VCU_BLOCK || \
            foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id == BMS_BLOCK || \
            foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id == MCU_BLOCK || \
            foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id == TBOX_BLOCK)
        {
            pid = remotediag_block_info_old[foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id].req_canid;
            rid = remotediag_block_info_old[foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id].resp_canid;
			request_channel = remotediag_block_info_old[foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id].can_port;
            old_ver = 0;
        }
        else if(foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id == DEFINE_BLOCK)
        {
            rid = remotediag_find_ecu_resp_canid(foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_canid);
            if(rid)
            {
                pid = foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_canid ;
				request_channel = remotediag_find_ecu_resp_canport(foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_canid);
            }
            else
            {
                log_e(LOG_FOTON,"response canid for the ecu could not be found!");
                pid = 0;
				request_channel = 0;
            }
            old_ver = 1;
        }

        switch(diag_sev)
   	    {
		    case DIAG_SRV_22:
				foton_ecu_sev22_rsp[i].did_number = foton_ecu_sev22[i].did_total_number;
				foton_ecu_sev22_rsp[i].diag_sev_type = foton_ecu_sev22[i].diag_sev_type;
				foton_ecu_sev22_rsp[i].hold_time = foton_ecu_sev22[i].diag_sev_time;
				for(m = 0;m < foton_ecu_sev22_rsp[i].did_number;m++)
				{
					if(foton_ecu_sev22_rsp[i].sev22_data[m].ok_or_not == SUCCESS)
					{
						continue; // 读数据流每个ECU后之后跟一个DID此处会直接跳出本次for循环
					}
					requeset_subfun[0] = foton_ecu_sev22[i].did_22_rq[m].DID[0];
					requeset_subfun[1] = foton_ecu_sev22[i].did_22_rq[m].DID[1];
                    log_i(LOG_FOTON,"22 serv requeset_subfun[0]  (0x%x)\r\n",requeset_subfun[0]);
                    log_i(LOG_FOTON,"22 serv requeset_subfun[1]  (0x%x)\r\n",requeset_subfun[1]);
					remotediag_uds_code = 0;	
					remotediag_rsp_sid = 0;
					if(0 != foton_ecu_sev22[i].diag_sev_time)
					{
                    	result =  RemoteDiag_Uds_Serv_List[REMOTEDIAG_UDS_22SERV].ServFun(request_channel,\
                    	pid,rid,requeset_subfun,response_data,&response_data_len,old_ver);
                    	if(0xFFFFFFFF != remotediag_uds_code)
                    	{
                        	if(0 == result)
                        	{
								foton_ecu_sev22_rsp[i].sev22_data[m].ok_or_not = SUCCESS;
								memcpy(foton_ecu_sev22_rsp[i].sev22_data[m].did_data,response_data,response_data_len);
								foton_ecu_sev22_rsp[i].sev22_data[m].did_data_len = response_data_len;
								
								foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data[0] = 0x62;
								foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data[1] = response_data_len;
								memcpy(foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data+2,response_data,response_data_len);

								foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data_len_ds = 2+response_data_len;
								diag_success_cnt++;
							}
							else
							{    
						       	foton_ecu_sev22_rsp[i].sev22_data[m].ok_or_not = FAIL;
                                if(uds_l_result() == 0x04)
                                {
                                    remotediag_uds_code = 0x02;
                                }
								nrc_match_success = 0;
					            for(w = 0;w<11;w++)
					            {
                                    if(remotediag_uds_code == nrc_table[w])
                                    {
                                        nrc_match_success = 1;
						            }
					            } 
							    foton_ecu_sev22_rsp[i].sev22_data[m].nrc_code= remotediag_uds_code; 

								foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data[0] = 0x0;
								foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data[1] = 0x01;
								if(1 == nrc_match_success)
								{
								    foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data[2] = remotediag_uds_code;
								}
								else if(0 == nrc_match_success)
								{
								     foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data[2] = 0x10;
								}
									
								
								foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data_len_ds = 3;
							}
						}
						else
						{
						    if(0x62 == remotediag_rsp_sid)
					        {
                                foton_ecu_sev22_rsp[i].sev22_data[m].ok_or_not = FAIL;
						        foton_ecu_sev22_rsp[i].sev22_data[m].nrc_code = 0x02;
						    }
						    else
						    {
                                foton_ecu_sev22_rsp[i].sev22_data[m].ok_or_not = FAIL;
						        foton_ecu_sev22_rsp[i].sev22_data[m].nrc_code = 0;
					 	    }
							 
							 foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data[0] = 0x0;
							 foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data[1] = 0x01;
							 foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data[2] = 0;;
							 
							 foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data_len_ds = 3;
						}

					}
					else
					{
                        for(j = 0;j < 3;j++)
					    {
                            result =  RemoteDiag_Uds_Serv_List[REMOTEDIAG_UDS_22SERV].ServFun(request_channel,\
                            pid,rid,requeset_subfun,response_data,&response_data_len,old_ver);
	                      if(0xFFFFFFFF != remotediag_uds_code)
	                      {
	                        if(0 == result)
	                        {
								foton_ecu_sev22_rsp[i].sev22_data[m].ok_or_not = SUCCESS;
							}
							else
							{    
                               if(uds_l_result() == 0x04)
                               {
                                   remotediag_uds_code = 0x02;
                               }
							   // remotediag_nrc_code[i] = remotediag_uds_code;
						       // foton_diag_rsp_data.diag_ecu_info[i].ok_or_not = FAIL;
						       	foton_ecu_sev22_rsp[i].sev22_data[m].ok_or_not = FAIL;
							    foton_ecu_sev22_rsp[i].sev22_data[m].nrc_code= remotediag_uds_code; 
								log_i(LOG_FOTON,"22srv remotediag_uds_code : %d",remotediag_uds_code);
							}
							memcpy(foton_ecu_sev22_rsp[i].sev22_data[m].did_data,response_data,response_data_len);
							foton_ecu_sev22_rsp[i].sev22_data[m].did_data_len = response_data_len;
	                        break; 
						
						  }
						  else
						  {
							if(0x62 == remotediag_rsp_sid)
					        {
						        foton_ecu_sev22_rsp[i].sev22_data[m].nrc_code = 0x02;
								foton_ecu_sev22_rsp[i].sev22_data[m].ok_or_not = FAIL;
								break; 
						    }
						    else
						    {

						        foton_ecu_sev22_rsp[i].sev22_data[m].nrc_code = 0;
								foton_ecu_sev22_rsp[i].sev22_data[m].ok_or_not = FAIL;
					 	    }
					 	  }
					      remotediag_uds_code = 0;
			            }
						if(SUCCESS == foton_ecu_sev22_rsp[i].sev22_data[m].ok_or_not)
						{
						    foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data[0] = 0x62;
							foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data[1] = response_data_len;
                            memcpy(foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data+2,response_data,response_data_len);

							foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data_len_ds = 2+response_data_len;
						}
						else
						{
						     foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data[0] = 0x0;
							 foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data[1] = 0x01;
							
							 nrc_match_success = 0;
					            for(w = 0;w<11;w++)
					            {
                                    if(remotediag_uds_code == nrc_table[w])
                                    {
                                        nrc_match_success = 1;
						            }
					            } 
							if(1 == nrc_match_success)
							{
								foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data[2] = remotediag_uds_code;;

							}
							else
							{
								foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data[2] = 0x10;;

							}
							 foton_sev22_ds[cnt].foton_ecu_sev22_rsp_2[i].sev22_data[m].did_data_len_ds = 3;

						}
						
					}
				}
		    break;
        }
		foton_diag_rsp_data.diag_ecu_info[i].ecu_seq_number = i+1;
		if(diag_sev==DIAG_SRV_14||(diag_sev==DIAG_SRV_22&&foton_ecu_sev22_rsp[i].diag_sev_type==0x00))
		{
			foton_diag_rsp_data.packet_seq_number= 0x01;
			foton_diag_rsp_data.packet_total_number=0x01;
			count=1;
		}
		else
		{
			foton_diag_rsp_data.packet_seq_number = i+1;
		}
		foton_diag_rsp_data.diag_ecu_info[i].ecu_id = foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id;
		foton_diag_rsp_data.diag_ecu_info[i].ecu_canid =  foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_canid;
		
    }
	if(count!=1)
	{
		foton_diag_rsp_data.packet_total_number = i;
	}
    foton_diag_rsp_data.ecu_total_number = ecu_total_number;
	foton_diag_rsp_data.diag_sev = diag_sev;
	
	return diag_success_cnt; 

}

//static unsigned char remotediag_read_uds_cnt = 0;
static unsigned long long check_time = 0;
static unsigned char first_enter_flag = 0;

//zuohao Mave a var here,which defined in fota before.
unsigned char g_remote_diag_charge_flag;
void test_charge_remote_diag()
{
   remotediag_status = REMOTEDIAG_START;
}

void ft_remotediag_handle_main()
{
	unsigned char diag_sev_duration = 0;
	static unsigned remotediag_22srv_diag_status = UNFINISHED;
	unsigned int remotediag_22srv_did_number = 0;
	unsigned char i = 0;
    if(remotediag_get_kl15() == 1 \
           && (poweron_get_diag_state() < POWERON_DIAG_OVER))
    {
        return;
    }
    switch(remotediag_status)
   	{
        case REMOTEDIAG_IDLE:
		break;
		case REMOTEDIAG_START:
	        if(((1 == remotediag_get_kl15())&&(0 == g_remote_diag_charge_flag))||(1 == g_remote_diag_charge_flag))//charge conditon add
	        {
	            log_i(LOG_FOTON,"igon(%d) charge(%d)",remotediag_get_kl15(),g_remote_diag_charge_flag);
	            remotediag_report_type = 0;
                ft_remotediag_uds_hanle();
			}
			else//report
			{
			    log_i(LOG_FOTON,"igon(%d) charge(%d)",remotediag_get_kl15(),g_remote_diag_charge_flag);
			    remotediag_report_type = 1;
			    preremotediag_nrc_code  = NRC_CAR_CONDITION_NO_SUPPORT;
                remotediag_status = REMOTEDIAG_REPORT_NRF;
			}
			
		break;
		case REMOTEDIAG_22_DATA_STEAM:
			for(i = 0; i < foton_diag_rq_data.ecu_total_number ; i++)
			{
				remotediag_22srv_did_number += foton_ecu_sev22[i].did_total_number;
			}
			log_i(LOG_FOTON,"remotediag_22srv_did_number:%d",remotediag_22srv_did_number);
			diag_sev_duration = (foton_ecu_sev22[0].diag_sev_time <= REMOTEDIAG_DURATION_MAX) ? foton_ecu_sev22[0].diag_sev_time : REMOTEDIAG_DURATION_MAX;
            if(0 == diag_sev_duration)
            {
                read_cnt_22 = 0;
                ft_remotediag_uds_hanle_22(read_cnt_22); //read once
                read_cnt_22 = read_cnt_22 + 1;
                remotediag_status = REMOTEDIAG_FINISH;
            }
            else
            {
                if( check_time == 0 || tm_get_time() - check_time >= 500 )
                {
                    if(first_enter_flag == 0)
                    {
                        read_cnt_22 = 0;
                        first_enter_flag = 1;
                    }
                    if(remotediag_22srv_diag_status == UNFINISHED && read_cnt_22 < diag_sev_duration*2)
                    {
						// 每诊断成功一个DID函数返回值则会加一
                        if(ft_remotediag_uds_hanle_22(read_cnt_22) == remotediag_22srv_did_number)
						{
							remotediag_22srv_diag_status = FINISHED;
						}
						read_cnt_22++;
						check_time = tm_get_time();
                    }
                    else
                    {
                        remotediag_status = REMOTEDIAG_FINISH;
						remotediag_22srv_diag_status = UNFINISHED;
                    }
                }
            }
#if 0

            if(tm_get_time() - check_time >= 500)
            {
                if( 0 == foton_ecu_sev22[0].diag_sev_time )
                {
                    read_cnt_22 = 0;
                    ft_remotediag_uds_hanle_22(read_cnt_22); //read once
                    read_cnt_22 = read_cnt_22 + 1;
                    remotediag_status = REMOTEDIAG_FINISH;
                    check_time = 0;
                }
                else
                {
                    if(first_enter_flag == 0)
                    {
                        read_cnt_22 = 0;
                        first_enter_flag = 1;
                    }
                    if(read_cnt_22 < foton_ecu_sev22[0].diag_sev_time*2)
                    {
                        ft_remotediag_uds_hanle_22(read_cnt_22);
                        read_cnt_22++;
                    }
                    else
                    {
                        remotediag_status = REMOTEDIAG_FINISH;
                        check_time = 0;
                    }
                }
            }

			remotediag_read_uds_cnt++;
			if(remotediag_read_uds_cnt>2)
			{
			   remotediag_read_uds_cnt = 0;
			   if(0 == foton_ecu_sev22[0].diag_sev_time)
			   {
			       read_cnt_22 = 0;
                   ft_remotediag_uds_hanle_22(read_cnt_22); //read once
                   read_cnt_22 = read_cnt_22 + 1; 
                   remotediag_status = REMOTEDIAG_FINISH;
			   }
			   else
			   {
			       if(first_enter_flag == 0)
			       {
                        check_time = tm_get_time();
						first_enter_flag = 1;
						read_cnt_22 = 0;
				   }
                   #if 1
                   if(read_cnt_22 < foton_ecu_sev22[0].diag_sev_time*2)
                   {
                       log_e(LOG_FOTON,"diag sev time %d %d %d",foton_ecu_sev22[0].diag_sev_time,foton_ecu_sev22[0].diag_sev_time*2,read_cnt_22);
				       ft_remotediag_uds_hanle_22(read_cnt_22);
	                   read_cnt_22 = read_cnt_22 + 1;
                   }
                   else
                   {
                       remotediag_status = REMOTEDIAG_FINISH;
                   }
                   #else
			       if((tm_get_time() - check_time)< foton_ecu_sev22[0].diag_sev_time*1000)
			       {
                        log_e(LOG_FOTON,"diag sev time %d %d",foton_ecu_sev22[0].diag_sev_time,foton_ecu_sev22[0].diag_sev_time/2);
				       ft_remotediag_uds_hanle_22(read_cnt_22);
	                   read_cnt_22 = read_cnt_22 + 1; 
			       }
				   else
				   {
				       remotediag_status = REMOTEDIAG_FINISH;
				   }
                   #endif

			   }
			   
			}
#endif
		break;
		case REMOTEDIAG_FINISH:
			  first_enter_flag = 0;
              check_time = 0;
			  remotediag_status = REMOTEDIAG_REPORT;
		break;
		case REMOTEDIAG_REPORT_FINISH:
			  remotediag_status = REMOTEDIAG_IDLE;
			  read_cnt_22 = 0;
		break;
		default:
		break;

    }
}





/**************************remote diag request and ack  start********************/


int ft_hand_remotediag_request_ack(ft_stat_t *state,uint8_t *data,int len,int flow_id)
{
    uint8_t sdata[1024];
    int slen,res;
    //int plen = 0;
	RTCTIME time;
	
    slen = ft_pack_head(0x84, 0x01, sdata);  //type 0x84,

	//plen = slen;
    //slen = slen + 2;
    sdata[slen++] = 0x00;
    sdata[slen++] = 0x0F;
	
    tm_get_abstime(&time);
	sdata[slen++] = time.year - 2000;
    sdata[slen++] = time.mon;
    sdata[slen++] = time.mday;
    sdata[slen++] = time.hour;
    sdata[slen++] = time.min;
    sdata[slen++] = time.sec;

    flow_id = ft_remotediag_get_event_id();
	sdata[slen++] = flow_id >> 16;//flowid
    sdata[slen++] = flow_id >> 8;
	sdata[slen++] = flow_id;
	
    sdata[slen++] = 0x03; 
    sdata[slen++] = 0x01; 
    sdata[slen++] = 0x01; 
    sdata[slen++] = 0x01; 
    sdata[slen++] = 0x00; 
    sdata[slen++] = 0x00; 
  
    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
  
    slen++;
 
    REMOTEDIAG_LOCK();
 
    res = sock_send(state->socket, sdata, slen, NULL);
  
    protocol_dump(LOG_FOTON, "FOTON REMOTEDIAG", sdata, slen, 1);
 
    if (res < 0)
	{
		log_e(LOG_FOTON, "socket send error, reset protocol");
		ft_reset(state);
		REMOTEDIAG_UNLOCK();
		return -1;
	}
    if (res == 0)
    {
 	    log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
 
     REMOTEDIAG_UNLOCK();
  
    return 0;
}

int ft_hand_remotediag_request(uint8_t *data,int len) 
{
	unsigned char ecu_total_number = 0 ;
	
  unsigned char ecu_seq_number = 0 ;
  unsigned char ecu_id = 0 ;
  unsigned char ecu_attribute = 0;

  unsigned int ecu_canid = 0;
  unsigned short ecu_data_len = 0;
  unsigned char diag_sev = 0;

  unsigned diag_14sev_sub[3] = {0};

  unsigned char diag_19sev_sub = 0;

  unsigned char dtc_1902type = 0;

  unsigned char dtc_1904number = 0;
  unsigned char did_22number = 0;
  DTC_1904_RQ dtc_1904_rq[10];
  unsigned char freeze_record_code = 0;

  unsigned char diag_22sev_type = 0;
  unsigned char diag_22sev_time = 0;
//   DID_22_RQ did_22_rq[10];

  unsigned i = 0,j = 0;
  unsigned int offset = 0;
 offset = 2;
 ecu_total_number = ((data[offset] <= MAX_ECU_NUMBER) ? data[offset] : MAX_ECU_NUMBER);
 offset = offset +1;

 memset(&foton_diag_rq_data,0,sizeof(FOTON_REMOTEDIAG_REQUEST));
 memset(&foton_ecu_sev14,0,10*sizeof(FOTON_ECU_SEV14));
 memset(&foton_ecu_sev19h2,0,10*sizeof(FOTON_ECU_SEV19H2));
 memset(&foton_ecu_sev19h4,0,10*sizeof(FOTON_ECU_SEV19H4));
 memset(&foton_ecu_sev22,0,REMOTEDIAG_22SERV_DID_MAX*sizeof(FOTON_ECU_SEV22));
 memset(&foton_diag_rsp_data,0,sizeof(FOTON_REMOTEDIAG_RESPONE));
 //memset(&foton_ecu_sev14,0,10*sizeof(foton_ecu_sev14));
 memset(&foton_ecu_sev19h2_rsp,0,10*sizeof(FOTON_ECU_SEV19H2_RSP));
 memset(&foton_ecu_sev19h4_rsp,0,10*sizeof(FOTON_ECU_SEV19H4_RSP));
 memset(&foton_ecu_sev22_rsp,0,REMOTEDIAG_22SERV_DID_MAX*sizeof(FOTON_ECU_SEV22_RSP));
 memset(&foton_sev22_ds,0,REMOTEDIAG_DURATION_MAX_CNT*sizeof(FOTON_ECU_SEV22_RSP_22));

 
 foton_diag_rq_data.ecu_total_number = ecu_total_number;
    log_o(LOG_POWERON_DIAG,"ecu_total_number(%d)",ecu_total_number);
    for(i = 0;i < ecu_total_number;i++)
    {
    ecu_seq_number = data[offset++];
    ecu_id = data[offset++];
    ecu_attribute = data[offset++];
    ecu_canid = (((uint32_t)data[offset])<<24) + (((uint32_t)data[offset+1])<<16) + (((uint32_t)data[offset+2])<<8) + data[offset+3];
    offset = offset + 4;
    ecu_data_len = (((uint32_t)data[offset])<<8)+ data[offset+1];
    offset = offset + 2;
    diag_sev = data[offset++];
    log_i(LOG_FOTON,"ecu_id=0x%02x,ecu_canid=0x%04x,ecu_seq_number=0x%02x,diag_sev=0x%02x",ecu_id,ecu_canid,ecu_seq_number,diag_sev);
    foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_seq_number = ecu_seq_number;
    foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_id = ecu_id;
    foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_attribute = ecu_attribute;
    foton_diag_rq_data.foton_diag_ecu_seq[i].ecu_canid = ecu_canid;
    foton_diag_rq_data.foton_diag_ecu_seq[i].diag_sev = diag_sev;
    switch(diag_sev)
    {
    case DIAG_SRV_14:
    diag_14sev_sub[0] = data[offset++];
    diag_14sev_sub[1] = data[offset++];
    diag_14sev_sub[2] = data[offset++];
    foton_ecu_sev14[i].diag_14sev_sub[0] = diag_14sev_sub[0];
    foton_ecu_sev14[i].diag_14sev_sub[1] = diag_14sev_sub[1];
    foton_ecu_sev14[i].diag_14sev_sub[2] = diag_14sev_sub[2];

    break;
    case DIAG_SRV_19:
    diag_19sev_sub = data[offset++];   
    if(0x02 == diag_19sev_sub)
    {
    dtc_1902type = data[offset++];
    foton_ecu_sev19h2[i].sev_sub = diag_19sev_sub;
    foton_ecu_sev19h2[i].dtc_ypte = dtc_1902type;
    }
    else if(0x04 == diag_19sev_sub)
    {
    dtc_1904number = data[offset++];
	dtc_1904number = ((dtc_1904number <= 10) ? dtc_1904number : 10);
    for(j = 0;j < dtc_1904number;j++)
    {
       dtc_1904_rq[j].dtc[0] = data[offset++];
    dtc_1904_rq[j].dtc[1] = data[offset++];
    dtc_1904_rq[j].dtc[2] = data[offset++];

    foton_ecu_sev19h4[i].dtc_1904_rq[j].dtc[0] = dtc_1904_rq[j].dtc[0];
    foton_ecu_sev19h4[i].dtc_1904_rq[j].dtc[1] = dtc_1904_rq[j].dtc[1];
    foton_ecu_sev19h4[i].dtc_1904_rq[j].dtc[2] = dtc_1904_rq[j].dtc[2];
    }
    freeze_record_code =  data[offset++];

    foton_ecu_sev19h4[i].sev_sub = diag_19sev_sub;
    foton_ecu_sev19h4[i].dtc_number = dtc_1904number;
    foton_ecu_sev19h4[i].freeze_record_code = freeze_record_code; 
    }   

    break;
    case DIAG_SRV_22:
//    printf("diag_22sev_type(%d)\r\n",diag_22sev_type);
//    printf("diag_22sev_time(%d)\r\n",diag_22sev_time);
    diag_22sev_type =  data[offset++];
    diag_22sev_time =  data[offset++];
//    printf("len = %d\r\n",ecu_data_len);
	did_22number = (ecu_data_len - 3)/2 ;
	did_22number = ((did_22number <= REMOTEDIAG_22SERV_DID_MAX) ? did_22number : REMOTEDIAG_22SERV_DID_MAX);
    for(j = 0;j < did_22number;j++)
    {
    // did_22_rq[j].DID[0] =  data[offset++];
    // did_22_rq[j].DID[1] =  data[offset++];

    foton_ecu_sev22[i].did_22_rq[j].DID[0] = data[offset++];
    foton_ecu_sev22[i].did_22_rq[j].DID[1] = data[offset++];
    log_i(LOG_FOTON,"diag DID = 0x%02x 0x%02x",foton_ecu_sev22[i].did_22_rq[j].DID[0],foton_ecu_sev22[i].did_22_rq[j].DID[1]);
    }
    foton_ecu_sev22[i].diag_sev_type = diag_22sev_type;
    foton_ecu_sev22[i].diag_sev_time = diag_22sev_time;
    foton_ecu_sev22[i].did_total_number = did_22number;
    log_i(LOG_FOTON,"tsp diag index = %d diag_22sev_type = 0x%02x time = 0x%02x did_total_number = 0x%02x",i,diag_22sev_type,diag_22sev_time,foton_ecu_sev22[i].did_total_number);
    break;
    default:
    break;
    } 
    }

    remotediag_status = REMOTEDIAG_START;
    log_i(LOG_POWERON_DIAG,"REMOTEDIAG START!");
 
    return 0;
    // if(0 == ft_hand_remotediag_request_ack(state,data,len,flow_id))
    // {
    //     return 0;
    // }
    // else
    // {
    //     return -1;
    // }
}

int ft_handle_remotediag(ft_stat_t *state, uint8_t *data, int len)
  {
   uint16_t cust_id = 0;
   int flow_id = 0;
   uint8_t time[6] = {0};

    memcpy(time, data, 6);

   flow_id = (*(data+6) <<16) + (*(data+7)<<8) + *(data+8);

   data += 11;

   cust_id = (*data++) <<8;
   cust_id += *data++;

   log_i(LOG_FOTON,"cust_id = %x,len=%d",cust_id,len);

  switch (cust_id)
   {
    case 0x0101:
     {
      if(REMOTEDIAG_IDLE == remotediag_status)
       {
	   
	    		memcpy(remote_diag_rq_time, time, 6);
                if(ft_remotediag_tsp_msg_do_send(data,len) == 0)
                {
                    if(0 == ft_hand_remotediag_request_ack(state,data,len,flow_id))
                    {
                        log_o(LOG_FOTON,"platform request diag ack success.");
                    }
                }
                // if(0 == ft_hand_remotediag_request(state,data,len,flow_id))
                // {
                //     log_i(LOG_FOTON,"platform request diag ack succes,rmotediag start");
                //     remotediag_status = REMOTEDIAG_START;
                // }
            }
            else
            {
                memcpy(remote_diag_rq_busy_time, time, 6);
                remotediag_report_busy_type = 1;
                //remotediag_report_type = 1;
                //preremotediag_nrc_code  = NRC_BUS_BUSY;
                //remotediag_status = REMOTEDIAG_REPORT_NRF;
            }
        }
        break;
    }
    return 0;
}
/**************************remote diag request and ack  end********************/


int foton_remotediag_init(int phase)
{
    int ret = 0;

    switch (phase)
    {
	    case INIT_PHASE_INSIDE:
	        // pthread_mutex_init(&remotediag_mutex, NULL);
	     //   pthread_mutex_init(&lccmd_mutex, NULL);
	      //  list_init(&rmlst_free);
	      //  list_init(&rmlst_used);
	      ////  memset(remotediag_rpt_mem, 0, sizeof(remotediag_rpt_mem));
	      //  for (i = 0; i < ARRAY_SZ(remotediag_rpt_mem); i++)
	       // {
	           // list_add_tail(&rmlst_free, &remotediag_rpt_mem[i].link);
	      //  }
	        break;
	    case INIT_PHASE_RESTORE:
	        break;
	    case INIT_PHASE_OUTSIDE:
	        break;
	    default:
	        break;
    }

    return ret;
}


int ft_remotediag_tsp_msg_do_send(unsigned char* data , unsigned int length)
{
    TCOM_MSG_HEADER msg;
    unsigned char tembuf[1024] = {0};
    unsigned int datalen = 0;

    datalen = length;
    memcpy(tembuf, data, datalen);

    // protocol_dump(LOG_FOTON, "REMOTE DIAG DATA", data, length, 1);
    
    msg.sender = MPU_MID_FOTON;
    msg.receiver = MPU_MID_POWERON_DIAG;
    msg.msgid = FT_REMOTE_DIAG_MSG_RECV;
    msg.msglen = datalen;
    log_o(LOG_FOTON, "send remotediag_tsp_msg to poweron diag");

    tcom_send_msg(&msg, tembuf);

    return 0;
}

#endif //end of FUNC_CAR_38