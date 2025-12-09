#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/select.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>
#include "poweron_ecu_diag.h"
#include "init_038.h"
#include "log_038.h"
#include "tcom_api.h"
#include "../support/protocol_038.h"
#include "mid_def.h"
#include "shell_api.h"
#include "pm_api.h"
#include "timer.h"
#include "can_api.h"
#include "../../../include/uds.h"
#include "../foton/foton.h"
#include "poweron_diag.h"
#include <diag.h>
#include "../foton/foton_remotediag.h"
#include "dev.h"
#include "ModuleUDSClientClientImpl.h"
#include "diag_comm.h"
#include "param.h"
#include "cfg_api.h"

#define MAX_SIZE 	3*1024
enum
{
    POWERON_DIAG_TIMEOUT = MPU_MID_POWERON_DIAG,
    //POWERON_DIAG_DTC_CHECK,
};
extern uint32_t g_hardtype;
#ifdef FUNC_CAR_38_POWERON
#define TBOX_RESPONSE_CANID         0x78A //can response
static ECU_DIAG_PARA poweron_diag_ecu[ECU_DIAG_MAX] =
{
//	uds_ecuid  attr    can      tx(pid)     rx(rid)     fn
    {ECU_VCU, 	0,      0,      0x7E2,      0x7EA,      0x7DF},
    {ECU_BMS, 	0,      0,      0x7E1,      0x7E9,      0x7DF},
    {ECU_MCU, 	0,      0,      0x724,      0x7A4,      0x7DF}
};

static ECU_DIAG_PARA poweron_diag_ecu_92[ECU_DIAG_MAX] =
{
    {ECU_VCU, 	0,      1,      0x7E2,      0x7EA,      0x7DF},
    {ECU_BMS, 	0,      1,      0x7E1,      0x7E9,      0x7DF},
    {ECU_MCU, 	0,      1,      0x724,      0x7A4,      0x7DF}
};
#else
#define TBOX_RESPONSE_CANID         0x004A //tbox doip
static ECU_DIAG_PARA poweron_diag_ecu[ECU_DIAG_MAX] =
{
//	uds_ecuid  attr  doip（def）tx(doip)     rx(docan)    fn(doip)
    {ECU_VCU, 	0,      0,      0x1025,      0x1025,    0xE400},
    {ECU_BMS, 	0,      0,      0x07E1,      0x07E1,    0xE400},
    {ECU_MCU, 	0,      0,      0x0724,      0x0724,     0xE400}
};
static char ecu_name[ECU_DIAG_MAX][8] = {
    {"VDCU"}, //VDCU
    {"BMS"},
    {"MCU"}
};
#endif

static timer_t poweron_diag_timer;
static DIAG_ECU diag_ecu_contain[ECU_DIAG_MAX];             //被诊断ECU的信息
static char poweron_diag_state = POWERON_DIAG_NONE;         //状态相关
static POWERON_DIAG_PACK_INFO poweron_diag_pack_iteam;      //组包相关信息

char poweron_logout = 0;

int poweron_diag_code = 0;
#ifdef FUNC_CAR_38_POWERON
unsigned char poweron_rsp_sid = 0;
#endif

/*    DTC fault upload    */
//#define DTC_DATA_LENGTH       26
//static timer_t Dtc_upload_timer;
//static unsigned char dtc_data[DTC_DATA_LENGTH];

#ifndef FUNC_CAR_38_POWERON
unsigned char uds_l_result(void)
{
    return 4;
}

int uds_cli_rsrc_rls(uds_cli_req_type req)
{
    return 0;
}
#endif

int Dtc_upload_do_send(unsigned char* data , unsigned int length)
{
    TCOM_MSG_HEADER msg;
    unsigned char tembuf[1024] = {0};
    unsigned int datalen = 0;

    datalen = length;
    memcpy(tembuf, data, datalen);

    protocol_dump(LOG_POWERON_DIAG, "DTC_UPLOAD", tembuf, datalen, 1);

    msg.sender = MPU_MID_POWERON_DIAG;
    msg.receiver = MPU_MID_FOTON;
    msg.msgid = FT_POWERON_DIAG_SEND;
    msg.msglen = datalen;
    log_e(LOG_POWERON_DIAG, "send DTC upload result");

    tcom_send_msg(&msg, tembuf);

    return 0;
}

unsigned int Uds_Get_Dtc_data(unsigned char* data)
{
    unsigned char buff[256];
    unsigned int len = sizeof(buff);
    unsigned int length = 0;
    unsigned int j = 0;
    unsigned char tmp = 0;
    int ret = 0;
    if(data == NULL)
    {
        log_e(LOG_UDS,"Input data NULL");
        return 0;
    }
    memset(buff,0,sizeof(buff));
    ret = cfg_get_para(PARA_CFG_TBOX_DTC, (void *)buff, &len);
    log_o(LOG_POWERON_DIAG, "get tbox dtc ret=%d len=%d data=%X-%X-%X-%X",ret,len,buff[0],buff[1],buff[2],buff[3]);
    data[length++] = 0x19 + 0x40;   //POS_RESPOND_SID_MASK
    data[length++] = 0x02;
    data[length++] =0x01 | 0x08;    //(statusOfDTC_testfail | statusOfDTC_ConfirmedDTC);

    for (j = 0; j < 24; j++)
    {
        log_i(LOG_POWERON_DIAG, "get tbox dtc  data=%X-%X-%X-%X-%X-%X-%X-%X",buff[j*8],buff[j*8+1],buff[j*8]+2,buff[j*8+3],buff[j*8+4],buff[j*8+5],buff[j*8+6],buff[j*8+7]); 
        if(((j*8) < len) && (buff[j*8] == 0x39) && (buff[j*8+1] >= 0x30) && (buff[j*8+2] >= 0x30) && (buff[j*8+3] >= 0x30) && (buff[j*8+4] >= 0x30) && (buff[j*8+5] >= 0x30) 
            && (buff[j*8+6] >= 0x30) && ((buff[j*8+7] & 0x31) == 0x31))   //20251016
        {
            data[length++] = 0x9C;
            tmp = ((buff[j*8+2]-0x30)<<4)|(buff[j*8+3]-0x30);
            data[length++] = tmp;
            tmp = ((buff[j*8+4]-0x30)<<4)|(buff[j*8+5]-0x30);
            data[length++] = tmp;
            data[length++] = buff[j*8+7] - 0x30;    //hex
        }
    }
    log_o(LOG_POWERON_DIAG, "get tbox dtc length=%d",length);
    return length;
}


void Dtc_upload_do_pkg()
{
    unsigned char data[1024];
    unsigned char dtc[1000];
    unsigned int length = 0,dtc_len = 0;
    unsigned int can_id = TBOX_RESPONSE_CANID;
    dtc_len = Uds_Get_Dtc_data(dtc);

	data[length++] = 0x01;      //开机上报
    data[length++] = 0x00;      //上报标志:诊断信息上报

    data[length++] = 0x00;
	data[length++] = 0x01;      //总包数

    data[length++] = 0x00;
	data[length++] = 0x01;      //本包序号

    data[length++] = 0x01;      //诊断数量

    data[length++] = 0x01;      //被诊断模块序号

    data[length++] = ECU_TBOX;      //模块ID
    data[length++] = 0x00;          //属性

    data[length++] = can_id >> 24;  //CANID
    data[length++] = can_id >> 16;
    data[length++] = can_id >> 8;
    data[length++] = can_id;

    data[length++] = (dtc_len+2) >> 8;//数据长度
    data[length++] = dtc_len+2;

    data[length++] = 0x19;
    data[length++] = 0x02;

    memcpy(data + length , dtc , dtc_len);
    length += dtc_len;

    Dtc_upload_do_send(data,length);//8104上报
}

void Dtc_data_init()
{
    //memset(dtc_data , 0 , DTC_DATA_LENGTH);
    //dev_diag_dtc_current_status(dtc_data);

}

/*
void Dtc_fault_do_check()
{
    unsigned char dtc[26];
    memset(dtc , 0 , 26);
    int i = 0;

    //log_o(LOG_POWERON_DIAG,"dtc period check");

    if(!dev_get_KL15_signal())
    {
        tm_stop(Dtc_upload_timer);
        log_e(LOG_POWERON_DIAG,"Dtc period check timer stop");
        return;
    }

    dev_diag_dtc_current_status(dtc);

    for(i= 0; i < DTC_DATA_LENGTH; i++)
    {
        if(dtc_data[i] != dtc[i] && dtc[i] != 0)
        {
            log_e(LOG_POWERON_DIAG,"Dtc fault happen need upload");
            break;
        }
    }

    memcpy(dtc_data , dtc ,DTC_DATA_LENGTH);

}
*/

/*    DTC fault upload end    */


void poweron_set_diag_state(char state)
{
    if(state != poweron_diag_state)
    {
        log_o(LOG_POWERON_DIAG, "poweron diag st from %d to %d",poweron_diag_state,state);
        poweron_diag_state = state;
    }
}

char poweron_get_diag_state()
{
    return poweron_diag_state;
}

#define BLUETOOTH_OVER_TIME        50          //超时时间秒:60s
extern char ft_platform_get_bluetooth_key();
void poweron_diag_check_ign(void)
{
    static uint8_t ign_stat = 0;
    static unsigned long long bt_stat_time = 0; //bluetooth diagnose time 记录蓝牙诊断开始的时间
    static unsigned char bt_diag_finish_st = 0;  
    static unsigned  bt_diag_tick = 0;
    unsigned long long tmp = 0;
    tmp = (tm_get_time() - bt_stat_time)/1000;
    if(tmp < BLUETOOTH_OVER_TIME){
        if((ft_platform_get_bluetooth_key())&&(bt_diag_tick != tmp)){
            bt_diag_tick = tmp;
            log_o(LOG_POWERON_DIAG, "bt diag st=%d_%d diag=%d ign=%d-%d tim=%llu",get_bt_diag_st(),bt_diag_finish_st,poweron_diag_state,ign_stat,dev_get_KL15_signal(),tmp);
        }
    }
    if ((!ign_stat) && dev_get_KL15_signal())           //off ----> on
    {
        log_o(LOG_POWERON_DIAG, "The poweron diag start=%d, bt=%d",bt_stat_time, ft_platform_get_bluetooth_key());
        poweron_set_diag_state(POWERON_DIAG_NONE);
        memset(&poweron_diag_pack_iteam, 0, sizeof(POWERON_DIAG_PACK_INFO));
        tm_start(poweron_diag_timer, 500, TIMER_TIMEOUT_REL_PERIOD);
        Dtc_upload_do_pkg();    //DTC故障上报
        bt_stat_time = tm_get_time();//start time record
        bt_diag_finish_st = 1;
    }
    else if( ign_stat && (!dev_get_KL15_signal()))      //KL15 ON  ---->  OFF
    {
        set_bt_diag_st(PON_BT_DIAG_ST_DEFAULT);
        tsp_bluetooth_init();
        bt_diag_finish_st = 0;
    }
    if( bt_diag_finish_st && ( get_bt_diag_st() != PON_BT_DIAG_ST_FINISH ) &&  ( ( tm_get_time() - bt_stat_time ) <= BLUETOOTH_OVER_TIME*1000 )) //( poweron_get_diag_state() >= POWERON_DIAG_PACK ) ) //20250813
    {   //three_ecu => all_ecu => bt_diag (same time)
        if(ft_platform_get_bluetooth_key())
        {
            log_o(LOG_POWERON_DIAG, "The poweron bt st = %d",get_bt_diag_st());
            set_bt_diag_st(PON_BT_DIAG_ST_START);
            tsp_check_bluetooth_data();//检查蓝牙数据
        }
    }else{
        //log_o(LOG_POWERON_DIAG, "on diag out");
    }
    if ((bt_diag_finish_st == 1) &&( tm_get_time() - bt_stat_time ) > (BLUETOOTH_OVER_TIME+2)*1000 )//上电超过蓝牙诊断置为已完成
    {
        bt_diag_finish_st = 0;
        set_bt_diag_st(PON_BT_DIAG_ST_FINISH);
        log_o(LOG_POWERON_DIAG,"BlueTooth Diagnose finish by over!");
    }
    ign_stat = dev_get_KL15_signal();
}

#ifdef FUNC_CAR_38_POWERON
int poweron_diag_execute_1902(DIAG_ECU *ecu_info, char *response_data, int *response_len,int* uds_use_result)
{
	int ret = 0;
    int i = 0,len = 0;
    unsigned char subfun[] = {0x02, 0x09};
	unsigned char pbuf[1024] = {0};
	unsigned char sure[]={0x59,0x02};
	unsigned char deny[]={0x7F,0x19};
	//char rep = 0;
	poweron_diag_code = 0;
	poweron_rsp_sid = 0x00;
    //请求uds资源
	if((*uds_use_result = uds_cli_rsrc_req(UDS_CLI_REQ_POWERON_DIAG)) != 0)//返回非0，资源正在被占用
	{
        *uds_use_result = 1;
        log_e(LOG_POWERON_DIAG,"poweron diagnose use UDS resource fail %d",*uds_use_result);
        return ret;
    }  
	for(i = 0 ; i < DIAG_RETRY_MAX; i++ )
	{
		ret = poweron_uds_serv_19h2(ecu_info->ecu_para.ecu_canport,ecu_info->ecu_para.uds_tx_canid,ecu_info->ecu_para.uds_rx_canid,subfun,(char*)pbuf,&len);
        
		poweron_diag_code = remotediag_get_uds_code();
		poweron_rsp_sid = remotediag_get_rsp_sid();
		
		log_e(LOG_POWERON_DIAG,"diag over , ret = 0x%02x, poweron_diag_code = 0x%02x ,poweron_rsp_sid = 0x%02x, l_result = 0x%02x"\
			,ret,poweron_diag_code,poweron_rsp_sid,uds_l_result());

		if(ret == 0xFFFFFFFE)
		{
			if(poweron_diag_code == 0x00 || poweron_diag_code == 0xFFFFFFFF)
			{
				memcpy(response_data,deny,2);
				*response_len = 3;
				if(i == DIAG_RETRY_MAX-1)
				{
					response_data[2] = 0x00;
				}
			    if(uds_l_result() == 0x04)
				{
					response_data[2] = 0x02;
				}
				else
				{
					continue;
				}
				break;
			}
			else
			{
				memcpy(response_data,deny,2);
				response_data[2] = poweron_diag_code;
				break;
			}
			if(poweron_diag_code != 0x00 && poweron_diag_code != 0xFFFFFFFF)
			{
				memcpy(response_data,deny,2);
				response_data[2] = poweron_diag_code;
				break;
			}
			else if(uds_l_result() == 0x04)
			{
				poweron_rsp_sid = 0x02;
				break;
			}
		}
		else if(ret == 0x00 && poweron_rsp_sid == 0x59)
		{
			memcpy(response_data,sure,2);
			memcpy(response_data+2,pbuf,len);
			*response_len = 2 + len;
			break;
		}
		else
		{
			log_e(LOG_POWERON_DIAG,"ret value erro: 0x%02x",ret);
		}
	}
    //释放uds资源
    uds_cli_rsrc_rls(UDS_CLI_REQ_POWERON_DIAG);
	protocol_dump(LOG_POWERON_DIAG, "POWERON_UDS_DATA", (const unsigned char*)pbuf, len, 1);
	protocol_dump(LOG_POWERON_DIAG, "POWERON_res_data", (const unsigned char*)response_data, *response_len, 1);
	return ret;
}
#else
#define DIAG_TRY_MORE_TIEMS  2
#define DIAG_ERR_BASE           0X10
#define DIAG_ERR_TO_MANY        0X13
#define DIAG_ERR_INCONPLETE     0X14
int poweron_diag_execute_1902(DIAG_ECU *ecu_info, char *response_data, int *response_len,int* uds_use_result)
{
    int ret = 0;
    int id = 0; 
    int error_kind = 0;
    unsigned char data[3]={0x19,0x02,0x09};
    unsigned char deny[3]={0x7F,0x19,NRC_ECU_ACK_TIMEOUT}; //0:noAck 1:DtcOver 2:over 3:unExec 4:unCond 0x12:subfuncNoSupport
    unsigned char rxbuf[1024];
    uint32_t rxlen = sizeof(rxbuf);
    poweron_diag_code = 0;
    if(g_hardtype == HARDWARE_TYPE_P4){  //20250930
        log_i(LOG_POWERON_DIAG, "execute_1902 exist by p4");
        return -1;
    }
    id = ecu_info->ecu_para.uds_ecuid;
    ret = diag_doip_request_open_client("net3",ecu_name[id]);
    if(ret){
        error_kind = 1; //open error
    }else{
        memset(rxbuf,0,sizeof(rxbuf));
        rxlen = sizeof(rxbuf);
        ret = diag_doip_send_recv(UDS_DIAG_MODE_PHY, "net3",ecu_name[id], ecu_info->ecu_para.uds_tx_canid, data, sizeof(data),rxbuf, &rxlen,1000);
        if((ret == DOIP_OK)||(ret == DOIP_NEGATIVE_RESPONSE))
        {   //ack ok
            log_o(LOG_POWERON_DIAG,"doip 1902 ok id=%d ret:%d len=%d Data=%02X %02X %02X %02X\n",id,ret,rxlen,rxbuf[0],rxbuf[1],rxbuf[2],rxbuf[3]);
            poweron_diag_code = 0;  //TODO
            if(rxlen > *response_len){
                error_kind  = DIAG_ERR_TO_MANY;
                log_e(LOG_POWERON_DIAG,"doip 1902 over %d > %d",rxlen,*response_len);
            }else{
                if((rxlen > 7)&&((rxlen - 3) % 4)){
                        //chklen = (rxlen - 3) % 4; rxlen = rxlen - chklen;
                        log_o(LOG_POWERON_DIAG,"doip 1902 dtc id=%d len err %d last data=0x%X",id,rxlen,rxbuf[rxlen-1]);
                        error_kind  = DIAG_ERR_INCONPLETE; 
                }else{
                    memcpy(response_data,rxbuf,rxlen);
                    *response_len = rxlen;
                }
            }
            ret = 0;
        }else{
            error_kind = 2; //ack error
        }
    }
    if(error_kind)
    {   
        switch(error_kind){
            case 1: //0x11
            case 2: //0x12
                if(ecu_info->try_times < DIAG_TRY_MORE_TIEMS){
                    *uds_use_result = 1;
                    ecu_info->try_times++;
                }else{
                    error_kind |= DIAG_ERR_BASE;
                    ecu_info->try_times = 0;
                }
                deny[2] = NRC_ECU_ACK_TIMEOUT;
                log_o(LOG_POWERON_DIAG,"doip 1902 err flag=%d id=%d ret:%d try=%d len=%d Data=%02X %02X %02X",error_kind,id,ret,ecu_info->try_times,rxlen,rxbuf[0],rxbuf[1],rxbuf[2]);
                break;
            case DIAG_ERR_TO_MANY:
                deny[2] = NRC_ECU_DTC_TO_MANY;
                break;
            case DIAG_ERR_INCONPLETE:
                deny[2] = NRC_ECU_DATA_INCONPLETE;
                break;
        }
        if(error_kind >= DIAG_ERR_BASE){
            memcpy(response_data,deny,3);
            *response_len = 3;
            ret = 0;
        }
    }
    diag_doip_request_close_client("net3",ecu_name[id]);
    protocol_dump(LOG_POWERON_DIAG, "DOIP_1902_DATA", (const unsigned char*)rxbuf, rxlen, 1);
    return (ret);
}
#endif

int poweron_diag_resp_check(int ret, DIAG_ECU *ecu_diag_info, POWERON_DIAG_DATA_INFO *data, char *pbuf, int pbuf_len)
{
    log_i(LOG_POWERON_DIAG, "resp_code is 0x%02x", poweron_diag_code);
    
    ecu_diag_info->result_type = DIAG_RESP_RESULT;
    
    if (pbuf[0] == 0x59)
    {
        data->resp = SURE_RESP_RESULT;
        memcpy(data->data, pbuf, pbuf_len);
        data->data_len = pbuf_len;
    }
    else if (pbuf[0] == 0x7F)
    {
        data->resp = NONE_RESP_RESULT;
    	switch(pbuf[2])
    	{
    		case NRC_ECU_DTC_TO_MANY:
            	data->nrc = DIAG_DTC_NIMIETY;
				break;
			case NRC_ECU_ACK_TIMEOUT:
    		case NRC_ECU_DATA_INCONPLETE:
    		case NRC_BUS_BUSY:
    		case NRC_CAR_CONDITION_NO_SUPPORT:
    		case NRC_OTHER:
    		case NRC_SUBFUNCTION_NOT_SUPPORT:
    		case NRC_INCORRECT_MESSAGE_LENGTH:
    		case NRC_CONDITION_NOT_CORRECT:
    		case NRC_REQUEST_OUTOF_RANGE:
    		case NRC_SECURITYACCESS_DENIED:
    		case NRC_SERVICE_NOT_SUPPORT:
            	data->nrc = pbuf[2];
				break;
			default:
            	data->nrc = NRC_OTHER;
				break;
		}
    }
    else
    {
        log_e(LOG_POWERON_DIAG, "UDS diag resp error!!!");
        return -1;
    }
    return 0;
}

int poweron_diag_execute(POWERON_DIAG_PACK_INFO *pack, DIAG_ECU *ecu_info)
{
	int resp_code = 0;
    char pbuf[1024] = {0};
    int pbuf_len = sizeof(pbuf);
    int id = 0;
    int occupy = 0;
    if(g_hardtype == HARDWARE_TYPE_P4){  //20250930
        log_i(LOG_POWERON_DIAG, "parameter exist by p4");
        return -1;
    }
    if (pack == NULL || ecu_info == NULL)
    {
        log_e(LOG_POWERON_DIAG, "parameter exist NULL");
        return -1;
    }

	resp_code = poweron_diag_execute_1902(ecu_info, pbuf, &pbuf_len,&occupy);
    if(occupy != 0)
    {
        return -2;
    }
    pack->pack_total_num++;
    id = ecu_info->ecu_para.uds_ecuid;
    poweron_diag_resp_check(resp_code, ecu_info, &(pack->data[id]), pbuf, pbuf_len);
    ecu_info->ecu_state = ECU_DIAG_STATE_OVER;
	return 0;
}

int poweron_diag_do_send(POWERON_DIAG_PACK_INFO * diag_data)
{
    TCOM_MSG_HEADER msg;
    unsigned char tembuf[1024] = {0};
    unsigned int buflen = sizeof(tembuf);
    unsigned int datalen = 0;
    int i;

    for (i = 0; i < ECU_DIAG_MAX; i++)
    {
        if (diag_data->send_data[i].isuse == 0)
            continue;
        if (diag_data->send_data[i].length > buflen){
            log_o(LOG_POWERON_DIAG, "send diag len over %d > %d",diag_data->send_data[i].length,buflen);
            continue;
        }
        datalen = diag_data->send_data[i].length;
        memcpy(tembuf, diag_data->send_data[i].rep_data, datalen);

        protocol_dump(LOG_POWERON_DIAG, "POWERON_DIAG", tembuf, datalen, 1);

        msg.sender = MPU_MID_POWERON_DIAG;
        msg.receiver = MPU_MID_FOTON;
        msg.msgid = FT_POWERON_DIAG_SEND;
        msg.msglen = datalen;
        log_o(LOG_POWERON_DIAG, "send diag result msglen=%d",msg.msglen);

        tcom_send_msg(&msg, tembuf);
    }
    return 0;
}

int poweron_diag_set_data(POWERON_DIAG_PACK_INFO *pack, int ecu_num, DIAG_ECU ecu_diag_info, unsigned char *pbuf)
{
    int len = 0;

    unsigned char standard = ecu_diag_info.result_type;
    pack->pack_num++;

    pbuf[len++] = 1;
    pbuf[len++] = standard;
    if (standard == 0)
    {
        pbuf[len++] = pack->pack_total_num >> 8;
        pbuf[len++] = pack->pack_total_num;
        pbuf[len++] = pack->pack_num >> 8;
        pbuf[len++] = pack->pack_num;
        pbuf[len++] = 0x01;
        pbuf[len++] = 0x01;
        pbuf[len++] = ecu_diag_info.ecu_para.uds_ecuid;
        pbuf[len++] = ecu_diag_info.ecu_para.ecu_attribute;
        //CANID
        pbuf[len++] = ecu_diag_info.ecu_para.uds_rx_canid >> 24;
        pbuf[len++] = ecu_diag_info.ecu_para.uds_rx_canid >> 16;
        pbuf[len++] = ecu_diag_info.ecu_para.uds_rx_canid >> 8;
        pbuf[len++] = ecu_diag_info.ecu_para.uds_rx_canid;

        if (pack->data[ecu_num].resp == 1)
        {
            pbuf[len++] = (pack->data[ecu_num].data_len + 2) >> 8;
            pbuf[len++] = (pack->data[ecu_num].data_len + 2);
            pbuf[len++] = 0x19;
            pbuf[len++] = 0x02;
            memcpy(pbuf + len, pack->data[ecu_num].data, (pack->data[ecu_num].data_len));
            len += pack->data[ecu_num].data_len;
        }
        else
        {
            pbuf[len++] = 0x00;
            pbuf[len++] = 0x04;
            pbuf[len++] = 0x19;
            pbuf[len++] = 0x02;
            pbuf[len++] = 0x7F;
            pbuf[len++] = pack->data[ecu_num].nrc;
        }
    }
    else
    {
        pbuf[len++] = 0x7F;
        pbuf[len++] = pack->data[ecu_num].nrc;
    }
    return len;
}

int poweron_diag_do_pkg(POWERON_DIAG_PACK_INFO *pack, DIAG_ECU *ecu_diag_info)
{
    int i = 0;
    //DIAG_ECU *ecu_iteam = NULL;
    unsigned char *pbuf = NULL;

    log_i(LOG_POWERON_DIAG, "pack total num : %d", pack->pack_total_num);
    for (i = 0; i < ECU_DIAG_MAX; i++)
    {
        if (ecu_diag_info[i].ecu_state != ECU_DIAG_STATE_OVER)
        {
            continue;
        }
        pbuf = &(pack->send_data[i].rep_data[0]);
        pack->send_data[i].length = poweron_diag_set_data(pack, i, ecu_diag_info[i], pbuf);
        pack->send_data[i].isuse = 1;
    }
    return 0;
}
int poweron_diag_do_onepack_pkg(POWERON_DIAG_PACK_INFO *pack,DIAG_ECU *ecu_diag_info)
{
	int len = 0,i,j;
	int num_len ;
	int diag_num = 0;
	unsigned char pbuf[MAX_SIZE];
    unsigned char standard = ecu_diag_info->result_type;

	pbuf[len++] = 0x01;		//开机上报
    pbuf[len++] = standard;	//上报标志
    pbuf[len++]	= 0x00;
	pbuf[len++] = 0x01;		//总包数
    pbuf[len++]	= 0x00;
	pbuf[len++] = 0x01;		//本包序号
	//被诊断数量
	num_len = len++;
	for(j = 0;j < ECU_DIAG_MAX; j++)
	{
		switch(j)
		{
			case 0:
				i = ECU_MCU;
				break;
			case 1:
				i = ECU_VCU;
				break;
			case 2:
				i = ECU_BMS;
				break;
						
		}
		if(ecu_diag_info[i].ecu_state != ECU_DIAG_STATE_OVER)
		{
			continue;
		}
		diag_num++;
		pbuf[len++] = diag_num;	//被诊断模块序号
		pbuf[len++] = ecu_diag_info[i].ecu_para.uds_ecuid;//模块ID
		pbuf[len++] = ecu_diag_info[i].ecu_para.ecu_attribute;//属性
		//CANID
		pbuf[len++] = ecu_diag_info[i].ecu_para.uds_rx_canid >> 24;
        pbuf[len++] = ecu_diag_info[i].ecu_para.uds_rx_canid >> 16;
        pbuf[len++] = ecu_diag_info[i].ecu_para.uds_rx_canid >> 8;
        pbuf[len++] = ecu_diag_info[i].ecu_para.uds_rx_canid;
		//数据
		if (pack->data[i].resp == 1)
        {
            pbuf[len++] = (pack->data[i].data_len + 2) >> 8;
            pbuf[len++] = (pack->data[i].data_len + 2);
            pbuf[len++] = 0x19;
            pbuf[len++] = 0x02;			
            memcpy(pbuf + len, pack->data[i].data, (pack->data[i].data_len));
            len += pack->data[i].data_len;
        }
        else
        {
            pbuf[len++] = 0x00;
            pbuf[len++] = 0x04;
            pbuf[len++] = 0x19;
            pbuf[len++] = 0x02;
            pbuf[len++] = 0x7F;
            pbuf[len++] = pack->data[i].nrc;
        }
	}
	pbuf[num_len]= diag_num;

	pack->send_data[0].isuse = 1;
	pack->send_data[0].length = len;
	memcpy(pack->send_data[0].rep_data,pbuf, len);

	return len;
}
int poweron_diag_process(void)
{
    switch (poweron_diag_state)
    {
        case POWERON_DIAG_NONE:
            break;
			
        case POWERON_DIAG_MCU_ING:
        {
            log_o(LOG_POWERON_DIAG, "MCU start diag");
			
            if(poweron_diag_execute(&poweron_diag_pack_iteam, &diag_ecu_contain[ECU_MCU]) != 0)
            {
                break;
            }
			poweron_set_diag_state(POWERON_DIAG_MCU_OVER);
            break;
        }
		
        case POWERON_DIAG_MCU_OVER:
            break;
			
        case POWERON_DIAG_VCU_ING:
        {
            log_o(LOG_POWERON_DIAG, "VCU start diag");
            if(poweron_diag_execute(&poweron_diag_pack_iteam, &diag_ecu_contain[ECU_VCU]) != 0)
            {
                break;
            }
            poweron_set_diag_state(POWERON_DIAG_BMS_ING);
            break;
        }
		
        case POWERON_DIAG_BMS_ING:
        {
            log_o(LOG_POWERON_DIAG, "BMS start diag");
           	if(poweron_diag_execute(&poweron_diag_pack_iteam, &diag_ecu_contain[ECU_BMS]) != 0)
           	{
                break;
            }
            poweron_set_diag_state(POWERON_DIAG_PACK);
            poweron_logout = 1;
            break;
        }
        case POWERON_DIAG_PACK:
        {
            log_o(LOG_POWERON_DIAG , "diagnose stage end " );
        	poweron_diag_do_onepack_pkg(&poweron_diag_pack_iteam, diag_ecu_contain);
            //poweron_diag_do_pkg(&poweron_diag_pack_iteam, diag_ecu_contain);
            poweron_set_diag_state(POWERON_DIAG_UPLOAD);
            break;
        }
        case POWERON_DIAG_UPLOAD:
        {
            log_o(LOG_POWERON_DIAG, "send pack to ft pthread");
            poweron_diag_do_send(&poweron_diag_pack_iteam);
            poweron_set_diag_state(POWERON_DIAG_OVER);
            break;
        }
        case POWERON_DIAG_OVER:
            break;
        default:
            log_e(LOG_POWERON_DIAG, "unknow poweron_diag_state %d", poweron_diag_state);
    }
    return 0;
}

void poweron_diag_timechk_handle(void)
{
    static int time_tick = 0;
    
    time_tick++;
    
    if ( (poweron_diag_state == POWERON_DIAG_OVER) || ( (dev_get_KL15_signal() == 0) && ( poweron_diag_state < POWERON_DIAG_VCU_ING ) ) )
    {
        time_tick = 0;
        tm_stop(poweron_diag_timer);
        poweron_logout = 0;
        log_i(LOG_POWERON_DIAG, "stop poweron_diag_timer");
		return;
    }
    if (((int)time_tick) % 2 == 0)
        log_i(LOG_POWERON_DIAG, "poweron diag time seconds %d", time_tick/2);

    if ((time_tick < 12) && (ft_poweron_diag_ready_check() == 1 ))
    {
       log_e(LOG_POWERON_DIAG, "detected ready, pass MCU diag");
       poweron_set_diag_state(POWERON_DIAG_MCU_OVER);
	   diag_ecu_contain[ECU_MCU].ecu_state = ECU_DIAG_STATE_SKIP;
    }    
    else if ((time_tick == 12) && (poweron_diag_state != POWERON_DIAG_MCU_OVER))
    {
        poweron_set_diag_state(POWERON_DIAG_MCU_ING);
    }
    else if (time_tick >= 22 && (poweron_diag_state == POWERON_DIAG_MCU_OVER))
    {
        poweron_set_diag_state(POWERON_DIAG_VCU_ING);
    }

   poweron_diag_process();

}

int poweron_diag_ecu_para_init()
{
    int i = 0;

    memset(diag_ecu_contain, 0, sizeof(DIAG_ECU));

    for (i = 0; i < ECU_DIAG_MAX; i++)
    {
    #ifdef FUNC_CAR_38_POWERON
        if(dev_get_part_no() == L179400000092)
        {
            memcpy(&diag_ecu_contain[i].ecu_para, &poweron_diag_ecu_92[i], sizeof(ECU_DIAG_PARA));
        }else
    #endif
        {
            memcpy(&diag_ecu_contain[i].ecu_para, &poweron_diag_ecu[i], sizeof(ECU_DIAG_PARA));
        }
    }
    return 0;
}

int poweron_diag_init(INIT_PHASE phase)
{
    int ret = 0;

    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
			ret |= tm_create(TIMER_REL, POWERON_DIAG_TIMEOUT, MPU_MID_POWERON_DIAG, &poweron_diag_timer);
            //ret |= tm_create(TIMER_REL, POWERON_DIAG_DTC_CHECK, MPU_MID_POWERON_DIAG, &Dtc_upload_timer);
			memset(&poweron_diag_pack_iteam, 0, sizeof(POWERON_DIAG_PACK_INFO));
            poweron_diag_ecu_para_init();
            Dtc_data_init();
            tsp_bluetooth_init();
            break;

        default:
            break;
    }

    return ret;
}

static void *poweron_diag_main(void)
{
    int tcomfd;
    int ret;
    TCOM_MSG_HEADER msg;
    unsigned char msgdata[1024];

    log_o(LOG_POWERON_DIAG, "POWERON_DIAG thread running");

    if ((tcomfd = tcom_get_read_fd(MPU_MID_POWERON_DIAG)) < 0)
    {
        log_e(LOG_POWERON_DIAG, "get module pipe failed, thread exit");
        return NULL;
    }

    prctl(PR_SET_NAME, "POWERON");

    while (1)
    {
        ret = protocol_wait_msg(MPU_MID_POWERON_DIAG, tcomfd, &msg, &msgdata, 200);
        if (ret < 0)
        {
            log_e(LOG_POWERON_DIAG, "thread exit unexpectedly, error:%s", strerror(errno));
            break;
        }
        switch (msg.msgid)
        {
            case MPU_MID_MID_PWDG:
                pwdg_feed(MPU_MID_POWERON_DIAG);
                break;
            case PM_MSG_SLEEP:
            case PM_MSG_EMERGENCY:
            case PM_MSG_OFF:
            case PM_MSG_RUNNING:
                break;
            case POWERON_DIAG_TIMEOUT:
                poweron_diag_timechk_handle();
                break;
            /*
            case POWERON_DIAG_DTC_CHECK:
                Dtc_fault_do_check();
                break;*/
            case FT_REMOTE_DIAG_MSG_RECV:
            {
                ft_hand_remotediag_request((void *)&msgdata, msg.msglen);
                break;
            }
        }
        poweron_diag_check_ign();
	    ft_remotediag_handle_main();
    }
    return NULL;
}

int poweron_diag_run(void)
{
    int ret = 0;
    pthread_t tid;
    pthread_attr_t ta;

    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);

    ret = pthread_create(&tid, &ta, (void *)poweron_diag_main, NULL);
    if (ret != 0)
    {
        log_e(LOG_POWERON_DIAG, "pthread_create failed, error: %s", strerror(errno));
        return ret;
    }
    return 0;
}

