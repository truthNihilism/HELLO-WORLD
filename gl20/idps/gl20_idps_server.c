#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <inttypes.h>
#include <pthread.h>
#include <dlfcn.h>
#include "gl20_prot.h"
#include "gl20_idps_server.h"
#include "gl20_pb_codec.h"
#include "rtc.h"
#include "systime.h"
#include "unistd.h"
#include "pb_encode.h"
#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include "ModuleIDPSServiceImpl.h"
#include "log.h"
#include "shell.h"
#include "sock.h"
#include "gl20_prot.h"
#include "task.h"
#include "init.h"
#include "gl20_idps_server.h"
#include "can.h"
#include "ModuleGNSSClientImpl.h"
#include "gl20_data.h"
#if 1
//static uint8_t 	  search_flag = 0;								/*the flag of searching vehicle info about vin and sn*/
static uint64_t  vsoc_send_tm = 0;
int8_t dlopen_res = -1;
static uint8_t    report_status = 0;								/**/
static uint8_t    req_status = 0;
static list_t     gl20_idps_real_lst;							/*Real time linked list of IDPS data*/
static list_t     gl20_idps_free_lst;							/*idps data*/
#define IDPS_LIST_NUM 3
static pthread_mutex_t       gl20_idps_mutex;					/*IDPS mutex definition*/
#define GL20_IDPS_LOCK()     pthread_mutex_lock(&gl20_idps_mutex)
#define GL20_IDPS_UNLOCK()   pthread_mutex_unlock(&gl20_idps_mutex)
static pthread_mutex_t       gl20_idps_data_mutex;
#define GL20_IDPS_DATA_LOCK()     pthread_mutex_lock(&gl20_idps_data_mutex)
#define GL20_IDPS_DATA_UNLOCK()   pthread_mutex_unlock(&gl20_idps_data_mutex)

static pthread_mutex_t       gl20_idps_report_mutex;
#define GL20_IDPS_REPORT_LOCK()     pthread_mutex_lock(&gl20_idps_report_mutex)
#define GL20_IDPS_REPORT_UNLOCK()   pthread_mutex_unlock(&gl20_idps_report_mutex)

static pthread_mutex_t       gl20_idps_status_mutex;
#define GL20_IDPS_STATUS_LOCK()     pthread_mutex_lock(&gl20_idps_status_mutex)
#define GL20_IDPS_STATUS_UNLOCK()   pthread_mutex_unlock(&gl20_idps_status_mutex)

static  MainParam Idps_MainParam = MainParam_init_default;		/*Idps main parameter initialization*/
gl20_idps_pack_t gl20_idps_mem[IDPS_LIST_NUM];
typedef void (*CANIDS_AlertRecvCallBack_handler)(uint32_t canId, uint8_t dataLen, uint8_t* data);
CANIDS_AlertRecvCallBack_handler CANIDS_AlertRecvCallBack_func = NULL; 
/*open libcanidsAlert.so*/
void *libcanids = NULL;
int8_t dlopen_canids()
{
        libcanids = dlopen("/usr/lib/catarc/libcanidsAlert.so", RTLD_LAZY);
        if (!libcanids)
        {
                printf("CANIDSALERTLOG!:dlopen libcanidsAlert.so failed(%s).\n", dlerror());
                return -1;
        }
        CANIDS_AlertRecvCallBack_func = (CANIDS_AlertRecvCallBack_handler) dlsym(libcanids, "CANIDS_AlertRecvCallBack");
        if (!CANIDS_AlertRecvCallBack_func)
        {
                printf("CANIDSALERTLOG!:load support module with func [%s] failed.\n", "CANIDS_AlertRecvCallBack");
                return -2;
        }
        return 0;
}

/*******************************************************************************
 * @brief 		idps_statusinfo_init
 * @function    idps_statusinfo_init  
 * @author      Dev@wind
 * @date        2024-03-20-09-23-36
 * @param       void
*******************************************************************************/
static 	idps_status_info_t statusinf;

void idps_statusinfo_init(void)
{
    uint8_t status = 0;
	memset(&statusinf,0,sizeof(idps_status_info_t));
    GL20_IDPS_STATUS_LOCK();
    if(!param_get_by_id_u8(PARA_CFG_USB,&status)){
        statusinf.usb_status = status;
    }
    if(!param_get_by_id_u8(PARA_CFG_ADB,&status)){
        statusinf.adb_status = status;
    }
    if(!param_get_by_id_u8(PARA_CFG_NET_APN2_ACT,&status)){
        statusinf.net_connect = status;
    }
    if(!param_get_by_id_u8(PARA_CFG_AP_CONNSTS,&status)){
        statusinf.wifi_apstaus = status;
    }
    if(!param_get_by_id_u8(PARA_CFG_STA_CONNSTS,&status)){
        statusinf.wifi_status = status;
    }
    if(!param_get_by_id_u8(PARA_CFG_BLECONNECT,&status)){
        statusinf.ble_status = status;
    }
	GL20_IDPS_STATUS_UNLOCK();
}

void idps_status_update(unsigned int paramid, paramer_struct *arg1)
{
    ERROR_CHECK(arg1,return,"arg1 == NULL");
    paramer_struct *idps_param = arg1;
	switch (paramid)
	{
		case PARA_CFG_USB:
            GL20_IDPS_STATUS_LOCK();
            statusinf.usb_status = idps_param->val_u ;
            GL20_IDPS_STATUS_UNLOCK();
			break;
        case PARA_CFG_ADB:
            GL20_IDPS_STATUS_LOCK();
            statusinf.adb_status = idps_param->val_u ;
            GL20_IDPS_STATUS_UNLOCK();
			break;
        case PARA_CFG_NET_APN2_ACT:
            GL20_IDPS_STATUS_LOCK();
            statusinf.net_connect = idps_param->val_u ;
            GL20_IDPS_STATUS_UNLOCK();
            break;
        case PARA_CFG_AP_CONNSTS:
            GL20_IDPS_STATUS_LOCK();
            statusinf.wifi_apstaus = idps_param->val_u ;
            GL20_IDPS_STATUS_UNLOCK();
            break;
        case PARA_CFG_STA_CONNSTS:
            GL20_IDPS_STATUS_LOCK();
            statusinf.wifi_status = idps_param->val_u ;
            GL20_IDPS_STATUS_UNLOCK();
            break;
        case PARA_CFG_BLECONNECT:
            GL20_IDPS_STATUS_LOCK();
            statusinf.ble_status = idps_param->val_u ;
            GL20_IDPS_STATUS_UNLOCK();
            break;
        default:
            break;
	}
}

void idps_gpsstatus_update(GNSS_DATA *gpsdata)
{
    GL20_IDPS_STATUS_LOCK();
    statusinf.gps_valid = gpsdata->isValid;
    statusinf.gps_latitude = gpsdata->latitude;
    statusinf.gps_longitude = gpsdata->longitude;
    GL20_IDPS_STATUS_UNLOCK();
}
void idps_tspstatus_update(gl20_t *stat)
{   
    GL20_IDPS_STATUS_LOCK();
    statusinf.tsp_connect = stat->state.online;
    GL20_IDPS_STATUS_UNLOCK();
}
void idps_netstatus_update(gl20_state_t *stat)
{   
    GL20_IDPS_STATUS_LOCK();
    statusinf.net_connect = stat->network;
    GL20_IDPS_STATUS_UNLOCK();
}
/*******************************************************************************
 * @brief 		gl20_idps_status_clear_report
 * @function    Updata struct list node  
 * @author      Dev@wind
 * @date        2024-03-20-09-23-36
 * @param       void
*******************************************************************************/
void gl20_idps_status_clear_report(void)
{
    int i;
    GL20_IDPS_DATA_LOCK();
    list_init(&gl20_idps_free_lst);
    list_init(&gl20_idps_real_lst);
    for (i = 0; i < IDPS_LIST_NUM; i++)
    {
        list_add_tail(&gl20_idps_free_lst, &gl20_idps_mem[i].link);
    }
    GL20_IDPS_DATA_UNLOCK();

	INFOR("IDPS list init succuss！");
}

/*******************************************************************************
 * @brief 		gl20_idps_data_init
 * @function    Struct node list init 
 * @author      Dev@wind
 * @date        2024-03-20-09-23-36
 * @param       void
*******************************************************************************/
int gl20_idps_data_init(void)
{
    list_init(&gl20_idps_free_lst);
    list_init(&gl20_idps_real_lst);
    pthread_mutex_init(&gl20_idps_mutex, NULL);
	pthread_mutex_init(&gl20_idps_data_mutex, NULL);
	pthread_mutex_init(&gl20_idps_report_mutex, NULL);
    gl20_idps_status_clear_report();
    return 0;
}


/*******************************************************************************
 * @brief 		gl20_idps_get_pack
 * @function    Get idps list node address
 * @author      Dev@wind
 * @date        2024-03-20-09-23-36
 * @param       void
*******************************************************************************/
static gl20_idps_pack_t *gl20_idps_get_pack(void)
{
	/*Variable definition and initialization*/
    list_t *node;				/*Struct NODE pointer*/

	/*Lock*/
    GL20_IDPS_DATA_LOCK();

	/*Get the chain header node*/
    node = list_get_head(&gl20_idps_real_lst);

	/*Unlock*/
    GL20_IDPS_DATA_UNLOCK();

	/*Return structure address*/
    return node == NULL ? NULL : list_entry(node, gl20_idps_pack_t, link);
}

void gl20_idps_data_free(gl20_idps_pack_t *pack)
{
    GL20_IDPS_DATA_LOCK();
    if(pack)list_add_tail(&gl20_idps_free_lst, &pack->link);
    GL20_IDPS_DATA_UNLOCK();
}

/*******************************************************************************
 * @brief 		idps_req_status_get
 * @function    Set request handling status
 * @author      Dev@wind
 * @date        2024-03-20-09-23-36
 * @param       status: enum: IDLE and HANDLING
*******************************************************************************/
void idps_report_status_set(uint32_t status)
{
	GL20_IDPS_REPORT_LOCK();
	report_status = status;
	GL20_IDPS_REPORT_UNLOCK();
}


/*******************************************************************************
 * @brief 		idps_req_status_get
 * @function    Get request handling status
 * @author      Dev@wind
 * @date        2024-03-20-09-23-36
 * @param       void
*******************************************************************************/
uint32_t idps_report_status_get(void)
{
	int status = 0;
	
	GL20_IDPS_REPORT_LOCK();
	status = report_status;
	GL20_IDPS_REPORT_UNLOCK();

	return status;	
}

/*******************************************************************************
 * @brief 		gl20_idps_vsoc_report
 * @function    The data packet requested by IDPS is reported to the TSP2.0 platform
 * @author      Dev@wind
 * @date        2024-03-20-09-23-36
 * @param       gl20：Tsp2.0 data reporting structure pointer
*******************************************************************************/
int gl20_idps_vsoc_report(gl20_t *gl20)
{
	/*Variable definition and initialization*/
    gl20_idps_pack_t *rpt;				/*IDPS data reporting structure pointer*/
    size_t plsz = 0;					/**/
	int res = 0;						/*Return value*/
    char pubtopic[98] = {0};			/*MQTT topic*/

	/*Retrieve IDPS data nodes from a linked list*/
    if ((rpt = gl20_idps_get_pack()) != NULL)
    {
    	/*Reported data length*/
        plsz = rpt->len;
        DEBUG("IDPS vsoc request data Len: (%d),report time: %s",plsz,RTC_STR(rpt->timestamp));
        DDUMP("IDPS vsoc request data>>>>>>>>>>>>>up>>>>>>>>>>>>>>>", rpt->data, plsz);
		DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");

		/*The sequence of IDPS packets*/
        gl20->state.seq = gl20_get_packid();

        /*Mqtt release*/
        strcpy(pubtopic, "mqtt/server/topic/idps_upstream_message");
        res = gl20_Mqtt_Publish( pubtopic,rpt->data, plsz, 1,gl20->state.seq);

		/*Message release status judgment: Success 0; Failure: -1*/
        if(res)
		{
            ERROR("Mqtt_Publish notification error,res(%d)",res);
			gl20_idps_data_free(rpt);
			idps_report_status_set(IDPS_STATE_REPORT_FAILED);
            //gl20_idps_put_back(rpt);
            return -1;
        }
        else
		{
            DEBUG("socket send sucess");
			idps_report_status_set(IDPS_STATE_REPORT_SENDING);
            //gl20_idps_put_send(rpt);		
			gl20->state.wait = VehicleParam_ServiceId_IDPS_UPSTREAM_MESSAGE;
            gl20->state.waittime = time_ms64();
			gl20_idps_data_free(rpt);
        }
    }
	else
	{
		;
	}

    return 0;
}

/*******************************************************************************
 * @brief static int gl20_idps_save_all(uint8_t *buf)
 *        IDPS client requests real-time save
 * @author      Dev@wind
 * @date        2024-03-20-09-23-36
 * @param       
*******************************************************************************/
static int gl20_idps_save_all(uint8_t *buf, idps_req_info_t *req)
{
	/*Variable definition and initialization*/
  	MainParam *idps_MainParam = &Idps_MainParam;		/*Main parameters*/
    uint16_t buf_len = PACK_IDPS_DATA_LEN_MAX;							/*length*/
    //unsigned time, msec;								/*Time, millisecond time*/
    char sequenceId[20] = {0};							/*Number*/
	uint8_t  src_buff[PACK_IDPS_DATA_LEN_MAX + 256] = {0};
	
	/*ID number requested from TSP2.0 platform*/
    memset(idps_MainParam, 0, sizeof(MainParam));
	memset(src_buff, 0, sizeof(src_buff));
	
    gl20_data_get_sequenceId(sequenceId, sizeof(sequenceId));
    
	/*Main parameters: Fill in request ID, VIN, timestamp, protocol version, creator IP address, etc*/
    gl20_pb_set_mainparam_basic(VSOCT, sequenceId, idps_MainParam);
    gl20_pb_set_mainparam_oem(idps_MainParam);

	src_buff[0] = req->len >> 8;
	src_buff[1] = req->len;
	if(req->len > PACK_IDPS_DATA_LEN_MAX)
	{
		WARNN("req->len = %u",req->len);
		req->len = PACK_IDPS_DATA_LEN_MAX;
	}
	memcpy(&src_buff[2],req->data,req->len);
	
	/*Main parameter packaging*/
    if(gl20_pb_encode(src_buff, buf, &buf_len,idps_MainParam))
    {
        ERROR("idps main encode error");
        return IDPS_ERR_UNKNOWN;
    }

    return buf_len;
}


/*******************************************************************************
 * @brief void gl20_idps_save_realtm(uint64_t uptime)
 * @function      IDPS client requests real-time save
 * @author      Dev@wind
 * @date        2024-03-20-09-23-36
 * @param       req：idps client req
*******************************************************************************/
int gl20_idps_save_realtm(idps_req_info_t *req)
{
	/*Variable definition and initialization*/
    int res = 0;						/*Call return value*/
    gl20_idps_pack_t *rpt = NULL;		/*Local linked list structure pointer*/
    list_t *node;						/*struct Node pointer*/

	/*Set state*/

	/*Lock*/
    GL20_IDPS_DATA_LOCK();

	/*Get local storage nodes*/
    if ((node = list_get_head(&gl20_idps_free_lst)) == NULL)
    {
    	/*Get real-time sending nodes*/
        if ((node = list_get_head(&gl20_idps_real_lst)) == NULL)
        {
            /* it should not be happened */
            ERROR("BIG ERROR: no buffer to use.");
			GL20_IDPS_DATA_UNLOCK();
			gl20_idps_status_clear_report();
           // while (1);
		   return IDPS_STATE_BUSY;
        }
    }

	/*Get node pointers*/
    rpt = list_entry(node, gl20_idps_pack_t, link);

	/*Save IDPS-VSOC request*/
	res = gl20_idps_save_all(rpt->data,req);
    if( res < 0)
    {
    	/*Failure handling: tail insertion local*/
        //list_add_tail(&gl20_idps_free_lst, node);
		gl20_idps_data_free(rpt);
		/*Unlock*/
        GL20_IDPS_DATA_UNLOCK();
        ERROR(" ERROR:gl20 idps save realtm is failed.");
        return res;
    }	
	else
	{
		/*SUCCUESS*/
	    rpt->len  = res;
	    rpt->list = &gl20_idps_real_lst;
	    rpt->timestamp = get_timestamp_ms();
		DEBUG(" success:gl20 idps save realtm is sucess.");
	}


	/*Insert Node*/
    list_add_tail(&gl20_idps_real_lst, node);

	/*Unlock*/
    GL20_IDPS_DATA_UNLOCK();

	return IDPS_ERR_SUCCESS;
}

/*******************************************************************************
 * @brief 		gl20_idps_rec_handle
 * @function 	Receive TSP2.O platform topic message service         
 * @author      Dev@wind
 * @date        2024-03-20-09-23-
 * @ param		gl20_t: Entered ginseng
*******************************************************************************/
int gl20_idps_rec_handle(gl20_t *gl20)
{
    MainParam *msg_mainparam = &gl20->msg.msg_MainParam_rec;
	pb_bytes_array_t *recv_vsoc = msg_mainparam->transmitData.data;
	idps_response_t resp = {0};
	
	if(!msg_mainparam )
    {
        ERROR("gl20 idps msg_mainparam is NULL");
        return -1;
    }

	memset(&resp,0,sizeof(idps_response_t));
	DEBUG("GL20 idps tsp cmd !"); 

    resp.header.len = msg_mainparam->transmitData.data->size;

    if(!resp.header.len || resp.header.len > 2048 )
    {
        ERROR("len is error ");
        return -1;
    }

	/*IDPS TSP2.0 platform command padding*/
    memset(resp.data, 0x0,sizeof(resp.data));
    memcpy(resp.data,recv_vsoc->bytes, resp.header.len);
	resp.header.type = IDPS_TYPE_PLAT;
	resp.header.result = IDPS_ERR_SUCCESS;

	/*Broadcast to IDPS client*/
	INST_SEND_MSG_idps( &resp );
	
    return 0; 
}

/*******************************************************************************
 * @brief int32_t ModuleIDPS_Request_handle(const uint8_t *req, uint32_t req_len)
 * @function 	IDPS client vehicle query response      
 *        
 * @author      Dev@wind
 * @date        2024-03-20-09-23-36
 * @param       res
 * @param       res_len
*******************************************************************************/
int idps_search_response(void)
{
	/*Variable definition and initialization*/
	char data[128] = {0};
	char oemsn[15] = {0};
	gl20_prot_t *prot = NULL;
	int i = 0,j = 0;
	idps_response_t *response = (idps_response_t *) malloc (sizeof(idps_response_t));

	/*Malloc check*/
	if(response == NULL)
	{
		ERROR("GL20 malloc idps_search_response failed!");
		return IDPS_ERR_UNKNOWN;
	}

	/*Get gl20_prot_t address*/
	prot = gl20_get_prot_ptr();

	memset(data,0,sizeof(data));
	memset(oemsn,0,sizeof(oemsn));
	memset(response,0,sizeof(idps_response_t));
	
	if((prot->vin != NULL) && (strlen(prot->vin) == 17))
	{
		/*Get vin*/
		strcpy(data,prot->vin);
	}
	else
	{
		for(i = 0; i < 17;i++)
		{
			data[i] = 0xff;
		}
	}

	if((prot->oemsn != NULL) && (strlen(prot->oemsn) == 14))
	{
		/*Get oemsn*/
		strcpy(oemsn,prot->oemsn);
		
	}
	else
	{
		for(j = 0; j < 14;j++)
		{
			oemsn[j] = 0xff;
		}
	}
	strcat(data,oemsn);

	response->header.type = IDPS_TYPE_VEHINFO;
	response->header.result = IDPS_ERR_SUCCESS;
	response->header.len = strlen(data); 
	memcpy(response->data,data,response->header.len);
	
	INST_SEND_MSG_idps( response );

	free(response);
	
	return 0;
}

/*******************************************************************************
 * @brief int idps_stausinf_response(void)
 * @function 	IDPS client status response      
 *        
 * @author      Dev@wind
 * @date        2024-03-20-09-23-36
 * @param       res
 * @param       res_len
*******************************************************************************/
int idps_stausinf_response(void)
{
	idps_response_t response;
	memset(&response,0,sizeof(response));

	response.header.type = IDPS_TYPE_STATUSINF;
	response.header.len = sizeof(idps_status_info_t);
	memcpy(response.data,&statusinf,response.header.len);
	INST_SEND_MSG_idps(&response);
	return 0;
}

/*******************************************************************************
 * @brief int idps_canmsg_response(idps_canmsg_info_t *pdu)
 * @function 	IDPS client status response      
 *        
 * @author      Dev@wind
 * @date        2024-03-20-09-23-36
 * @param       res
 * @param       res_len
*******************************************************************************/
void *idps_canmsg(void *arg)
{
	ERROR_CHECK(arg,return NULL,"arg is null");
	idps_canmsg_info_t *pdu = (idps_canmsg_info_t *)arg;
	idps_response_t response;
	memset(&response,0,sizeof(response));

	response.header.type = IDPS_TYPE_CANMSG;
	response.header.len = sizeof(idps_canmsg_info_t);
	DEBUG("idps_canmsg_response msid:%X,size:%u",pdu->msid,pdu->size);
	DDUMP("canmsg_data:",pdu->da08,pdu->size);
	memcpy(response.data,pdu,response.header.len);
	INST_SEND_MSG_idps(&response);
	return NULL;
}
static idps_canmsg_info_t idpspdu;
static void idps_canmsg_response(canpdu_t *pdu)
{
    DEBUG("idps_canmsg_response");
	idpspdu.msid = pdu->msid;
	idpspdu.port = pdu->port;
	idpspdu.size = pdu->size;
	idpspdu.invalid = pdu->invalid;
	idpspdu.state = pdu->state;
	idpspdu.time = pdu->time;
	memcpy(idpspdu.da08,pdu->da08,pdu->size);
    pthread_t thread;
    pthread_create(&thread,NULL,idps_canmsg,&idpspdu);
    pthread_detach(thread);
}

static void cancb_IDPS(unsigned event, long arg1, long arg2)
{
    if (event == CANEV_DATA)
    {
        canpdu_t *pdu = CAN_ARGV_PDU(arg1);
        for(int i = 0; i < arg2; i++, pdu = CAN_NEXT_PDU(pdu)){
            //请不要在这里加锁，gl20_carlock状态在cansend的时可能会阻塞50ms,
           	if(pdu->msid != IDPS_CANMSG_ID)continue; 
			idps_canmsg_response(pdu);
        }
    }
}
DECLARE_CANCB(IDPS);

/*******************************************************************************
 * @brief 		ModuleIDPS_Request_handle
 * @function    The MoudleIDPS server will call this interface to transfer data through input
 * 		        parameters when there is data available.
 *              You need to register this interface ModuleIDPP_Request_register first 
 * 		        (ModuleIDPP_Request_handle)
 * @author      Dev@wind
 * @date        2024-03-20-09-23-36
 * @param1      req: client req
 * @param       res_len: 
*******************************************************************************/
int32_t ModuleIDPS_Request_Handle(const uint8_t *req, uint32_t req_len)
{
	ERROR_CHECK(req!=NULL,return IDPS_ERR_DATALEN,"ModuleIDPS client request is NULL");
	/*Cannot add blocking interface, there is a timeout of 20ms*/
	/*Variable definition and initialization*/
	idps_request_t *msg = (idps_request_t *)req;
	int errCode = IDPS_ERR_SUCCESS;/*IDPS interaction protocol parsing request*/
	idps_req_info_t *gl20_req = calloc(1,sizeof(idps_req_info_t));		/*IDPS client request*/
	ERROR_CHECK(gl20_req,return IDPS_ERR_UNKNOWN,"GL20 malloc  idps_req_info_t failed!");
    INFOR("ModuleIDPS_Request_handle type:%u,req_len:%u,req_datalen:%u",msg->header.type,req_len,msg->header.len);
	
	GL20_IDPS_LOCK();
	/*Cast to pointer of type idps_msg_t*/
	DDUMP("req data: ",msg->data,msg->header.len);
	if(msg->header.len > 0)
	{
		memcpy(gl20_req->data,msg->data,msg->header.len);
	}
	
	/*Accessing data fields*/

	gl20_req->len = msg->header.len;
	DEBUG("req_status(%x),report_status(%x)",req_status,report_status);
	/*Parsing client request types*/
	if((IDPS_STATE_REPORT_IDLE == idps_report_status_get())
	 && (req_status == IDPS_STATE_IDLE))
	{
		switch (msg->header.type)
	    {
	        case IDPS_TYPE_VSOC:
				/*The request has restored!*/
				errCode = gl20_idps_save_realtm(gl20_req);
				req_status = IDPS_STATE_VSOC_SENDING;
				/*Set local status vsoc request*/
				vsoc_send_tm = time_ms64() + 30000; 
	            break;

			case IDPS_TYPE_VEHINFO:
				/*Vehicle request*/
				req_status = IDPS_STATE_SCH_SENDING;
	            break;
			case IDPS_TYPE_STATUSINF:
				req_status = IDPS_STATE_STATUSINF_SENDING;
                break;
			 default:
	            break;
	    }
	}
	else
	{
		errCode = IDPS_ERR_SERVER_BUSY;
		WARNN("GL20_IDPS is busy!");
	}

	free(gl20_req);
	GL20_IDPS_UNLOCK();
    return errCode;
}


/*******************************************************************************
 * @brief 		INST_SEND_MSG_idps
 * @function 	Server broadcast interface         
 * @author      Dev@wind
 * @date        2024-03-20-09-23-
 * @ param		resp: respnse struct
*******************************************************************************/
int INST_SEND_MSG_idps(idps_response_t *resp)
{
	/*define variable and their initialization*/
	int err_code = IDPS_ERR_SUCCESS;
	idps_response_t *response = (idps_response_t *)malloc(sizeof(idps_response_t));

	/*Malloc check*/
	if(response == NULL)
	{
		ERROR("Malloc idps_response_t failed!");
		return IDPS_ERR_UNKNOWN;
	}
	/*parameter check*/
	if(resp == NULL)
	{
		ERROR("ModuleIDPS client request param is abnormal!");
		err_code = IDPS_ERR_DATALEN;
		if(response != NULL)
			free(response);
		return err_code;
	}
	
	/*Fill in the IDPS protocol header*/
	response->header.len = resp->header.len ;
	if(resp->header.len > 0)
		memcpy(response->data,resp->data,response->header.len);
	response->header.type = resp->header.type;
	response->header.result = resp->header.result;
	
	/*Adjust the broadcasting interface to broadcast the platform response*/
	DDUMP("ModuleIDPS_Response",(const uint8_t *)response,sizeof(response->header)+response->header.len);
	ModuleIDPS_Response_broadcast((const uint8_t *)response,sizeof(response->header)+response->header.len); /* 发送请求数据到服务端 */       

	free(response);
	return err_code;
}



/*******************************************************************************
 * @brief 		INST_SEND_MSG_idps
 * @function 	Server broadcast interface         
 * @author      Dev@wind
 * @date        2024-03-20-09-23-
 * @ param		resp: respnse struct
*******************************************************************************/
int idps_server_send(idps_response_t *resp,IDPS_STATUS_REQ status)
{
	/*define variable and their initialization*/
	idps_response_t *response = (idps_response_t *)malloc(sizeof(idps_response_t));
	int err_code = IDPS_ERR_SUCCESS;
		
	/*parameter check*/
	if(resp == NULL)
	{
		ERROR("ModuleIDPS client request param is abnormal!");
		err_code = IDPS_ERR_DATALEN;
		if(response != NULL)
			free(response);
		return err_code;
	}

	response->header.result = status;
	response->header.len = 0;
	response->header.type = IDPS_TYPE_VSOC;
	INST_SEND_MSG_idps( response );
	
	free(response);
	return err_code;
}

static int shcmd_testvsoc(unsigned argc, const char **argv)
{
	idps_req_info_t *gl20_req = (idps_req_info_t *)malloc(sizeof(idps_response_t));		

	sh_print("test idps server report cmd\n");

	memcpy(gl20_req->data,"lyftest123",strlen((char *)gl20_req->data));
	gl20_req->len = strlen((char *)gl20_req->data);
	
    gl20_idps_save_realtm( gl20_req );
	
	free(gl20_req);
    sh_leave(0);
}

DECLARE_SHCMD(testvsoc,
			"test",
			"Usage: testvsoc\n");

static int shcmd_idpstest(unsigned argc, const char **argv)
{
    int ret = 0;
    sscanf(argv[0],"%d",&ret);
    switch (ret)
    {
        case IDPS_TYPE_VEHINFO:
            /*Vehicle request*/
            req_status = IDPS_STATE_SCH_SENDING;
            break;
        case IDPS_TYPE_STATUSINF:
            req_status = IDPS_STATE_STATUSINF_SENDING;
            break;
        default:
            sh_leave(-1,"unsuport type:%d\n",ret);
            break;
    }
    sh_leave(0);
}

DECLARE_SHCMD(idpstest,
			"idpstest",
			"Usage: idpstest <type>\n");


int idps_server_init(void)
{
	/*init idps server*/
    idps_statusinfo_init();
	ModuleIDPS_register_server(); /* register idps server */
	ModuleIDPS_Request_register(ModuleIDPS_Request_Handle);/*register idps server handle service*/
	dlopen_res = dlopen_canids();
	INFOR("Gl20 idps_server_init finished!");
	return 0;
}

/*******************************************************************************
 * @brief 		task_idps_server
 * @function 	idps server task           
 * @author      Dev@wind
 * @date        2024-03-20-09-23-
*******************************************************************************/
static void task_idps_server(void)
{
   	idps_server_init();
	idps_response_t resp = {0};
	int status = 0;
	
	while(1)
    {
		GL20_IDPS_LOCK();
		switch(req_status)
		{	
			 case IDPS_STATE_SCH_SENDING:
				/*The request has restored!*/
				idps_search_response();
				req_status = IDPS_STATE_IDLE;
	            break;
			 case IDPS_STATE_VSOC_SENDING:
				/*The request has restored!*/
				if(!time_left64(vsoc_send_tm)){vsoc_send_tm = 0;req_status = IDPS_STATE_IDLE; }
	            break;
			case IDPS_STATE_STATUSINF_SENDING:
				idps_stausinf_response();
				req_status = IDPS_STATE_IDLE;
				break;
		}
		switch(idps_report_status_get())
		{
			 case IDPS_STATE_REPORT_SUCCESS:
				/*The request has restored!*/
				status = IDPS_ERR_SUCCESS;
				idps_server_send(&resp,status);
			    idps_report_status_set(IDPS_STATE_REPORT_IDLE);
				req_status = IDPS_STATE_IDLE;
	            break;

			case IDPS_STATE_REPORT_TIMEOUT:
				/*Vehicle request*/
				status = IDPS_ERR_TSP_TIMEOUT;
				idps_server_send(&resp,status);
				idps_report_status_set(IDPS_STATE_REPORT_IDLE);
				req_status = IDPS_STATE_IDLE;
	            break;
				
			case IDPS_STATE_REPORT_FAILED:
				/*Vehicle request*/
				status = IDPS_STATE_TIMEOUT;
				idps_server_send(&resp,status);
				idps_report_status_set(IDPS_STATE_REPORT_IDLE);
				req_status = IDPS_STATE_IDLE;
	            break;
			 default:
	            break;
		}
		GL20_IDPS_UNLOCK();
		/*clear status of server*/
        usleep(100*1000);
    }
}

DECLARE_TASK(idps_server, TASK_TYPE_EXTERN);


static void
cancb_can_ids(unsigned event, long arg1, long arg2)
{
	uint32_t canIDS = 0x6E7;
	gl20_t *gl20 = gl20_get_gl20();

	/*tbox即将休眠，关闭libcanidsAlert.so库的句柄*/
	if(gl20->state.allow_sleep)
	{
		if (libcanids != NULL) 
		{
		    dlclose(libcanids);
		    libcanids = NULL;
		    CANIDS_AlertRecvCallBack_func = NULL; 
		}
		return ;
	}
	if (event == CANEV_DATA)
    {
        canpdu_t *pdu = CAN_ARGV_PDU(arg1);
        for(int i = 0; i < arg2; i++, pdu = CAN_NEXT_PDU(pdu))
		{	               
		    if(pdu->msid == canIDS)
		    {
				if(dlopen_res == 0) 
				{ 
			        CANIDS_AlertRecvCallBack_func(canIDS, 8, pdu->da08);
					INFOR("GL20 idps CANIDS send to libcanidsAlert.so");
			    } 
				else 
				{
			        printf("CANIDSALERTLOG!:dlopen failed.\n");
			    }
			}
        }
    }
    else if (event == CANEV_ACTIVE)
    {
    }
    else if (event == CANEV_DEACTIVE)
    {
    }
    else
    {
    }
    return;
}
DECLARE_CANCB(can_ids);
#endif
