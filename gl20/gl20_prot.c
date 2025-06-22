#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <stdint.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include "param.h"
#include <arpa/inet.h>
#include <signal.h>
#include "error.h"
#include "log.h"
#include "task.h"
#include "init.h"
#include "sock.h"
#include "protocol.h"
#include "shell.h"
#include "systime.h"
#include "rtc.h"
#include "can.h"
#include "file.h"
#include "gl20_prot.h"
#include "dbc.h"
#include "xpc.h"
#include "gl_fun_config.h"
#include "gl20_active.h"
#include "gl20_pb_codec.h"
#include "gl20_data.h"
#include "gl20_configpar.h"
#include "gl20_search.h"
#include "gl20_svt.h"
#include "gl20_remote_diag.h"
#include "gl20_carlock.h"
#include "excan_data.h"
#include "gl20_rmtctl.h"
#include "rmtctl_data.h"
#include "gl20_pki.h"
#include "in_nslookup.h"
#include "gl20_file_proc.h"
#include "gl20_ConfigCode.h"
#include "gl20_xcall.h"
#include "gl20_trip.h"
#include "ble_key.h"
#include "gl20_selfdiag.h"
#include "remdiag_pb_decode.h"
#include "mqtt/mqtt_sock.h"
#include "commonapi/ModulePMClientImpl.h"
#include "lifetime/lifetime_chk.h"
#include "pwdg.h"
#include "gl20_data_notifi.h"
#include "gl20_idps_server.h"
#include "diag_priority.h"
#include "gl20_pki.h"
#include "tts.h"
#include "carlock/gl20_carlock_auth.h"

#define MQTT_CLIENT_IDENTITY        "quectel_01"
#define MQTT_CLIENT_USER            "geely"
#define MQTT_CLIENT_PASS            "Geely2019"
#define GL20_MQTT_ACTIME         80
#define GL20_CLIENTLD_LEN        64
#define GL20_FORCESLEEPTIME      180*1000

#define GL20_NSLOOKUP_EN 0

static gl20_prot_t prot;
static gl20_t gl20;
static uint16_t dbc_reload = 0;


static pthread_mutex_t gl20_st_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define GL20_ST_LOCK()    pthread_mutex_lock(&gl20_st_mtx)
#define GL20_ST_UNLOCK()  pthread_mutex_unlock(&gl20_st_mtx)


static pthread_mutex_t pm_st_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define PM_ST_LOCK()    pthread_mutex_lock(&pm_st_mtx)
#define PM_ST_UNLOCK()  pthread_mutex_unlock(&pm_st_mtx)

static pthread_mutex_t gl20_queue_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define GL20_QUEUE_LOCK()    pthread_mutex_lock(&gl20_queue_mtx)
#define GL20_QUEUE_UNLOCK()  pthread_mutex_unlock(&gl20_queue_mtx)

static inst_tlsd_t  TLS_dat;

//DECLARE_SOCK(GL20MQTT, SOF_TCP | SOF_SYNC, 2);
//DECLARE_SOCK(GL20MQTT, SOCK_TYPE_TLS,NULL,SOCK_APNID_PRIVATE);
DECLARE_SOCK(GL20MQTT, SOCK_TYPE_TLS,NULL,SOCK_APNID_PRIVATE);


#define GL20_APN_CHN  NET_APN_1 //NET_APN_2
#define GL20MQTTSOCK  SOCK(GL20MQTT)

#define GL20_QUEUE_NUM_MAX 5
#define QUEUE_MSG_LEN_MAX (256)

typedef struct _qcom_msg_t
{
    unsigned char   fid;        /* the fid of receiver */
    unsigned int    msgid;      /* message id */
    unsigned char   msglen;     /* message body length */
    unsigned char   seq;        /* message seq */
    unsigned char   msg[QUEUE_MSG_LEN_MAX];
} qcom_msg_t;


typedef struct _qcom_queue_t
{   
    uint32_t qcom_in;
    uint32_t qcom_out;
    qcom_msg_t qcom_buf[GL20_QUEUE_NUM_MAX];
} qcom_queue_t;


static qcom_queue_t gl20_queue;

//static nmcomapi_msg_t  gl20_nm_state_info;
comapi_nminfo_t  gl20_netinfo;
#if GL20_NSLOOKUP_EN 
static nslookup_stat_t nslookup_stat;
#endif

void moduleUpgrade_state_subscribe_gl20_callback(const uint8_t *data, uint32_t *data_len)
{
    IDUMP("out_info",data,sizeof(data_len));
}

uint16_t gl20_get_packid(void )
{
    static uint16_t geelypb_packid = 0;
    geelypb_packid++;
    if (!geelypb_packid)
    {
        geelypb_packid = 1;
    }
    return geelypb_packid;
}

uint64_t gl20_get_sms_wakeup_time(void )
{
    return gl20.state.sms_wakeup_time;
}
void gl20_clear_sms_wakeup_time(void )
{
    gl20.state.sms_wakeup_time = 0;
}


gl20_prot_t *gl20_get_prot_ptr(void)
{
    return &prot;
}

gl20_t *gl20_get_gl20(void)
{
    return &gl20;
}


/*获取低电压阈值 mv */
uint32_t  gl20_get_Lowvol_threshold(void)
{
   uint32_t vol_threshold = 0;

   vol_threshold = (prot.recharge_vol*0.1)*1000 ; //精度0.1v 转成mv
   
   return vol_threshold;
}

/*获取智能补电阈值 mv */
uint32_t  gl20_get_intechargvol_threshold(void)
{
   uint32_t vol_threshold = 0;

   vol_threshold = (prot.intecharg_vol*0.1)*1000 ; //精度0.1v 转成mv
   
   return vol_threshold;
}

/*链路类型*/
uint8_t gl20_get_linktype(void)
{
    return prot.link_type;
}


/*emmc状态*/
uint8_t gl20_get_emmcst(void)
{
    return gl20.state.emmc_status;
}

/*链路类型*/
uint8_t gl20_set_linktype(uint8_t type)
{
    int ret = 0;
	if(prot.link_type != type)
	{  
        INFOR("linktype : %d",type);
        if(param_set_by_id_u64(PARA_CFG_GL20_LINKTYPE,type, 1))
        {
            INIT_WARN("Fail to set link_type configfile");
            ret = -1;
        }
	}
	return ret;
}


/*
emmc状态处理
*/
static int  gl20_check_emmc_st_proc(gl20_state_t *state)
{
	/*确认EMMC状态*/
    uint8_t emmcSt = 0;

	/*调用一次emmc检查*/
	emmcSt = emmc_st();
	INFOR("emmc_status check once, emmcSt: %d",emmcSt);
	
	if(state->emmc_status != emmcSt)
	{
	    /*更新状态*/
		ERROR("emmc_status change!!!, emmcSt: %d, last_emmcSt: %d",emmcSt,state->emmc_status);
	    state->emmc_status = emmcSt;
	}
	
	/*分别调用相关emmc_st接口*/
	gl20_emmc_st_notify_func(emmcSt);
	excan_emmc_st_notify_func(emmcSt);
	svt_emmc_st_notify_func(emmcSt);
	return 0;
}


int gl20_qcom_put_queue(uint8_t fid,uint32_t msgid,
    uint8_t* msg,uint8_t size,uint8_t seq)
{
    qcom_msg_t    qcom_msg;
    qcom_msg_t   *qcom_fifo = NULL;
	int ret = 0;

    if(QUEUE_MSG_LEN_MAX < size)
    {
        ERROR("gl20 qcom msg size(%u) is too long!",size);
        return -1;
    }
    
    if(!msg)
    {
        ERROR("gl20 qcom msg  is null!");
        return -2;
    }
	
	memset(&qcom_msg, 0, sizeof(qcom_msg));
    qcom_msg.fid = fid;
    qcom_msg.msgid = msgid;
    qcom_msg.seq = seq;
    qcom_msg.msglen = size;
    memcpy(qcom_msg.msg, msg, size);

    GL20_QUEUE_LOCK();
	qcom_fifo = &gl20_queue.qcom_buf[gl20_queue.qcom_in % GL20_QUEUE_NUM_MAX];
    memcpy(qcom_fifo,&qcom_msg,sizeof(qcom_msg));
    gl20_queue.qcom_in++;
	if(gl20_queue.qcom_in == gl20_queue.qcom_out)
	{
		gl20_queue.qcom_out++;
		ret = -1;
	} 
	GL20_QUEUE_UNLOCK();

	if(ret)
	{
	   ERROR( "gl20_queue fifo is full, delete the last one");
	}
   
    //DEBUG( "gl20_queue qcom_in = %d, qcom_out = %d", gl20_queue.qcom_in, gl20_queue.qcom_out);
    return 0;
}


static int gl20_qcom_get_queue(void)
{
    qcom_msg_t out_qcom_msg;

    while(gl20_queue.qcom_out != gl20_queue.qcom_in)
    {   
        GL20_QUEUE_LOCK();
        memcpy((void*)&out_qcom_msg, (void*)&gl20_queue.qcom_buf[gl20_queue.qcom_out%GL20_QUEUE_NUM_MAX],sizeof(out_qcom_msg));
        gl20_queue.qcom_out++;
        GL20_QUEUE_UNLOCK();
        
        //DEBUG( "qcom_out = %d", gl20_queue.qcom_out);
        if(out_qcom_msg.fid == GL20_MSG_FID_CARLOCK)
        {
            gl20_carlock_qcom_msg_decode(out_qcom_msg.msgid, out_qcom_msg.msg, out_qcom_msg.msglen, out_qcom_msg.seq);
        }
        else if(out_qcom_msg.fid == GL20_MSG_FID_UPLDFILE)
        {
            gl20_upload_file_handler(out_qcom_msg.msgid, (char*)out_qcom_msg.msg);
        }
		else if(out_qcom_msg.fid == GL20_MSG_FID_EMMCST_NOTIFY)
        {
            gl20_check_emmc_st_proc(&gl20.state);
        }
    }
    return 0;
}


 void
gl20_reset(gl20_t *gl20)
{
	ERROR("gl20_reset start!");
	signal(SIGPIPE, SIG_IGN);
    mqtt_client_disconnect(prot.mqtt_cli);
	ERROR("mqtt_client_disconnect ok!");
    gl20->state.wait = 0;
    if(gl20->state.online )
    {
        param_set_by_id_u64(PARA_CFG_GL20_ONLINE, 0,1);
    }
    gl20->state.online = 0;
    idps_tspstatus_update(gl20);
    gl20->state.subscribe_done = 0;
    gl20->state.subscribe_num = 0;
    gl20->state.waittime = 0;
    gl20_data_timeout_pack();
    gl20_carlock_ack_timeout_pack();
    inst_gl20_set_authenres(0);
    gl20_set_req_auth(0);
    #if PACK_IDPS_FUNC_EN 
   if(IDPS_STATE_REPORT_IDLE != idps_report_status_get())idps_report_status_set(IDPS_STATE_REPORT_FAILED);
   #endif
    return;
}

static void
gl20_show_status(gl20_t *gl20)
{
    unsigned cert_plat = 0; //默认正式平台
    if(param_get_by_id_u32(PARA_CFG_GL20_CERT_PLAT,&cert_plat))
    {
        sh_print("Fail to get cert_plat ");
    }

    sh_print("------GEELY TSP2.0 status------\r\n");
    sh_print("  vin              : %s\n", prot.vin);
    sh_print("  iccid            : %s\n", prot.iccid);
    sh_print("  net state        : %s\n", gl20->state.network ? "ok" : "no net");
    sh_print("  mqtt st          : %s\n", (prot.state == MQTT_STAT_OPENNED) ? "connected" : "disconnect");
    sh_print("  server           : %s\n", gl20->state.online ? "connected" : "unconnected");
	sh_print("  mqtt ip          : %s\n", prot.ip);
    sh_print("  mqtt url(no pki) : %s:%d\r\n",prot.url,prot.port);
    sh_print("  mqtt url(single) : %s:%d\r\n",prot.singl_url,prot.singl_port);
    sh_print("  mqtt url(double) : %s:%d\r\n",prot.double_url,prot.double_port);
    sh_print("  mqtt user        : %s\n", prot.user);
    sh_print("  mqtt password    : %s\n", prot.password);
	sh_print("  gl20_active      : %s\n", gl20->state.active_flag ? "actived" : "unactive");
    sh_print("  gl20_link_type   : %d \n", prot.link_type);
    sh_print("  gl20_cert_plat   : %s \n", cert_plat == 0 ? "plat_develop" : "plat_test");
    sh_print("  gl20_rptintv     : %u s\n", gl20_get_datintv());
    sh_print("  gl20_timeout     : %u ms\n", gl20->state.timeout);

    sh_print("  gl20_oemsn       : %s \n", prot.oemsn);  
    sh_print("  gl20_upgrade_url : %s \n", prot.upgrade_url);
    sh_print("  gl20_config_byte : %s \n", prot.config_byte); 
    sh_print("  gl20_eskcode     : %s \n", prot.eskcode); 
    sh_print("  recharge_vol     : %d 0.1V \n", prot.recharge_vol);
    sh_print("  allow sleep      : %d \n",  gl20->state.allow_sleep);
    sh_print("  proximityUnlock  : %d\n", gl20_get_digitalkey_proxUnlock());
    sh_print("  leftLock         : %d\n", gl20_get_digitalkey_leftlock());  
    sh_print("  selfdiag         : %x\n", gl20_get_selfdiag_msg());
	sh_print("  cert_fileSt      : %s\n", check_certfile_status() == 0 ? "ok" : "error"); 
    sh_print("  cert_VaildSt     : %s\n", gl20_get_cert_VaildSt() == 0 ? "vaild ok" : gl20_get_cert_VaildSt() == CERT_THRESHOLD ? "threshold"  : gl20_get_cert_VaildSt() == CERT_CANCELLA ?  "cancella" :  gl20_get_cert_VaildSt() == CERT_LOST ? "cert lost " : "other_st");
    sh_print("  emmc_St          : %s\n", gl20->state.emmc_status == 0 ? "emmc ok" : gl20->state.emmc_status == EMMC_ST_UNKNOWN ?  "emmc unknow"  : " emmc not ok" );
    sh_print("  sn               : %s\n", prot.sn);
    sh_print("  barcode          : %s\n", prot.barcode);
    sh_print("  part_number      : %s\n", prot.part_number);
    sh_print("  HARDNO           : %s\n", gl20->state.hw_version);
    sh_print("  SOFTNO           : %s\n", gl20->state.sw_version);
}


static int
shcmd_gl20stat(unsigned argc, const char **argv)
{
    sh_print("show GEELY TSP2.0 status shell CMD\n");

    GL20_ST_LOCK();
    gl20_show_status(&gl20);
    GL20_ST_UNLOCK();
    sh_leave(0);
}
DECLARE_SHCMD(gl20stat,
        "show GEELY TSP2.0 status.",
        "Usage: gl20stat.\n");

#if 0
void gl20_ota_upgrade_rec_handle(VehicleParam *p_msg_VehicleParam)
{
    uint8_t ret = 0;
    int ota_tpye;

    char ota_msg[64]={0};
//    VehicleParam_CommandParam *commandparam = &p_msg_VehicleParam->commandParam;

    ota_tpye = p_msg_VehicleParam->ota.Type;
	INFOR("receive OTA_UPGRADE , ota_type = %d , ota_msg[taskid]:%s", ota_tpye, ota_msg);
    if (fun_ota!=NULL) 
    {
        ret = fun_ota(ota_msg,ota_tpye);
    }
  	INFOR("update_app_status_to_ota ret = %d",ret);  
//    return ret;
}
#endif

/*****************************************************************
* Function: gl20_Mqtt_Publish
*
* Description:mqtt发布消息函数,完成向mqtt服务器的消息推送
*
* Parameters:
*   topic           [in]    所要发布消息的主题名称.
*   payload         [in]    有效载荷,包含将被发布的应用消息
*   payload_length  [in]    有效载荷的长度
*   qos             [in]    QoS质量等级
*   packid          [in]    发布数据包的序号
*
* Return:
* 	0           成功
*	other       错误码
*
*****************************************************************/
int gl20_Mqtt_Publish(  char *topic, const void *payload,  unsigned short payload_length, unsigned char qos,uint16_t packid)
{
    int ret;
    
    if(prot.req_disconnect)
    {
        ERROR("mqtt session abnormal req disconnect!");
        return -1;
    }

   // qos = 2;  //修改所有消息发布等级
    ret = mqtt_client_publish(prot.mqtt_cli, topic, 0, qos, 
                    packid, (uint8_t*)payload, payload_length);
    if(ret == 0){
        DEBUG("mqtt client publish send sucess");
    }
    else {
        prot.req_disconnect = 1;
        ERROR("mqtt publish abnormal, req disconnect!");
    }
    return ret;
}
/*****************************************************************
* Function: rem_diag_pb_parseMessage
*
* Description:基于odx远程诊断消息解析
*
* Parameters:
*   buf             [in]    接受msg
*   buf_len         [in]    接受msg长度
*
* Return:
* 	0           成功
*	-1          MainPb 解析失败
*	-2          DiagOdx 解析失败
*	-3          诊断忙碌中
*****************************************************************/
int rem_diag_pb_parseMessage(const char* buf, uint16_t buf_len,gl20_t *gl20)
{
    int ret = 0;
    ERROR("rem_diag_pb_parseMessage\n");
    ret = remdiag_pb_decode(&gl20->remdiag_msg, buf, buf_len);
    if(ret == -1){
        ERROR("MQTT remote diagnostic MainPb decode fail!");
    } else if(ret == -2){
        ERROR("MQTT remote diagnostic DiagOdx decode fail!");
    }else if(ret == -3){
        ERROR("remote diagnostic busy!");
    }

    return ret;
}


int gl20_pb_parseMessage(const char* buf, uint16_t buf_len,gl20_t *gl20)
{
    int ret = 0;
    MainParam *p_msg_MainParam = &gl20->msg.msg_MainParam_rec;
    VehicleParam *p_msg_VehicleParam = &gl20->msg.msg_VehicleParam_rec;

    if(!p_msg_MainParam || !p_msg_VehicleParam)
    {
        ERROR("gl20  p_msg_MainParam  or p_msg_VehicleParam is NULL");
        return -1;
    }

    memset(p_msg_MainParam, 0, sizeof(MainParam));
    memset(p_msg_VehicleParam, 0, sizeof(VehicleParam));
    memset(gl20->msg.buf_veh,0,sizeof(gl20->msg.buf_veh));
    DDUMP("GL20 mqtt rx:",buf,buf_len);

    if(gl20_pb_decode(&gl20->msg,(const  char*)buf,buf_len)){
		if(p_msg_MainParam->transmitData.type == VSOCT)
		{
			INFOR("GL20 IDPS DOWNSTREAM MESSAGE\r\n");  
            #if PACK_IDPS_FUNC_EN 
			if(gl20_idps_rec_handle(gl20))
			{
	       		ERROR("gl20_idps handle fail");
	    	}
			else
				return ret;
            #endif
			
		}
        ERROR("MQTT input data decode fail!");
        ret = -1;
        goto exit;
    }
    #if 0
    gl20_prot_t *prot = gl20_get_prot_ptr();
   /*判断是否是本车vin，否就不需要处理该数据*/
    if(memcmp(p_msg_MainParam->vin, prot->vin, 17)){
        ERROR("MainParam decode VIN failed: %s\n", p_msg_MainParam->vin);
        return -1;
    }
    #endif

    switch(p_msg_VehicleParam->commandParam.serviceId){
        case VehicleParam_ServiceId_VEHICLE_ACTIVATE:
            gl20_active_get_rec_info(gl20);
        break;
        #if EXCAN_GL20_FUNC_ENABLE
        case VehicleParam_ServiceId_UP_CAN_SET:
        case VehicleParam_ServiceId_UP_CAN_QUERY:
		#endif
        case VehicleParam_ServiceId_UP_EX_FILE_CFG:
             ex_mqtt_inpub_data((const unsigned char*)buf, buf_len, gl20);
        break; 
        
        case VehicleParam_ServiceId_FENCE_WARN:{
             INFOR("gl20 receive fence warn msg\n\r");
            }
        break;

        case VehicleParam_ServiceId_CONFIGURATION_DATA_UPDATE:{
            INFOR("GL20 received configuration cmd\r\n");
            if(gl20_configpar_ack(p_msg_MainParam, gl20))
            {
                ERROR("gl20_configpar_ack fail");
            }
            if (gl20_configpar_rec_handle(p_msg_VehicleParam))
            {
                ERROR("gl20 configuration par parse fail");
            }
            if(gl20_configpar_do_report(p_msg_MainParam, gl20))
            { 
                ERROR("gl20  configuration par report fail");
            }
        }
        break;
     
        case VehicleParam_ServiceId_VEHICLE_SEARCH:{
            INFOR("GL20 received vehicle_search cmd\r\n");
            int retv = 0;
            const unsigned snd[2] = {MPU_VEHICLE_SEARCH,120000};
            if (gl20->state.sms_wakeup){
                INFOR("_cmd_type = %d\n", MPU_VEHICLE_SEARCH);
                errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", MPU_VEHICLE_SEARCH, sizeof(snd), snd, sizeof(snd));
                if (errno || retv) {
                    ERROR("Xpc err, errno(%d), retv(%d)", errno, retv);
                }
            }
            if(gl20_search_ack(p_msg_MainParam,gl20)){
                ERROR("gl20_search_ack fail");
            }
            if (gl20_search_report(p_msg_MainParam,gl20)){
                ERROR("gl20_search_report fail");
            }
        }
        break;
        
        case VehicleParam_ServiceId_REMOTE_DIAGNOSTICS:{
            DEBUG("GL20 received remote diag\r\n");
            // gl20_remote_diag_rec_handle(p_msg_MainParam->sequenceId);
        }
        break;
        
        case VehicleParam_ServiceId_GENERAI_LOCK_SPEED:{
            INFOR("GL20 received car lock cmd\r\n");
            gl20_carlock_rec_handle(p_msg_VehicleParam,p_msg_MainParam);
        }
		break;
        
		case VehicleParam_ServiceId_REQUEST_CERT:
        case VehicleParam_ServiceId_REQUEST_CERT_ACK:
		case VehicleParam_ServiceId_REQUEST_AUTH:
            if(gl20_req_cert_parse(p_msg_VehicleParam))
            {
                ERROR("geelypb pki fail");
            }
            else{
                DEBUG("geelypb recv pki ok");
            }
			break;
		case VehicleParam_ServiceId_AUTHENTICATION:
            if (gl20_authentication_parse(p_msg_VehicleParam))
            {
                ERROR("geelypb pki authentication fail");
            }
            else {
			gl20->state.waittime = 0;
            DEBUG("geelypb recv authentication ok");
            }
			break;
        case VehicleParam_ServiceId_OTA_UPGRADE:
            {
               //gl20_ota_upgrade_rec_handle(p_msg_VehicleParam);
                DEBUG("GL20 received ota upgrade cmd\r\n");                    
            }
            break;
        
        case VehicleParam_ServiceId_SVT:
            {     
                INFOR("GL20 received SVT cmd\r\n");  
                gl20_svt_rec_handle(p_msg_MainParam,p_msg_VehicleParam);     
            }
            break;
        
        case VehicleParam_ServiceId_DIGITAL_KEY:
            {     
                gl20_digital_key_rec_handle(gl20);                  
            }
            break;

        case VehicleParam_ServiceId_VEH_INSPECTION:
            {         
                INFOR("GL20 received vehi inspection cmd\r\n");
                if(gl20_vehi_inspection_rec_ack(p_msg_MainParam,gl20))
                {
                    INFOR("vehi inspection report ack error, break");
                    break;
                }

                //gl20_vehi_inspection_rec_report(p_msg_MainParam,gl20);

            }
            break;
        case VehicleParam_ServiceId_UPLOAD_LOG:
            {     
                INFOR("GL20 UPLOAD_LOG cmd\r\n");                    
            }
            break;
        case VehicleParam_ServiceId_GENERAL_CONTROL:
            text2speech_prev(p_msg_MainParam, p_msg_VehicleParam);
            break;
        default:
             ret = gl20_rmtctl_rec_handle(gl20,p_msg_MainParam,p_msg_VehicleParam);
        break;
    }
    exit:
    gl20_pb_release(p_msg_MainParam, p_msg_VehicleParam);
    return ret;
}

static int gl20_mqtt_pubdone(gl20_t *gl20,uint16_t packid)
{
    DEBUG("receive publish gl20 data ack,packid:%hu,seq:%hu",packid,gl20->state.seq);
    if (packid == gl20->state.seq)
    {
        if (gl20->state.wait == VehicleParam_ServiceId_SCHEDULE_STATUS)
        {
    		gl20->state.wait = 0;
    		gl20_data_ack_pack();
        }
		else if (gl20->state.wait == VehicleParam_ServiceId_VEHICLE_ACTIVATE)
		{
			gl20->state.wait = 0;
		}
        else if (gl20->state.wait == VehicleParam_ServiceId_GB)
        {
            gl20->state.wait = 0;
        }
		else if (gl20->state.wait == VehicleParam_ServiceId_UP_EX_DATA)
        {
            gl20->state.exdata_send_flag = MtSended;
            gl20->state.wait = 0;
        }
        else if (gl20->state.wait == VehicleParam_ServiceId_UP_CAN_QUERY)
        {
            gl20->state.exdata_retState_flag = MtSended;
            gl20->state.wait = 0;
        }
        else if (gl20->state.wait == VehicleParam_ServiceId_UP_CAN_SET)
        {
            gl20->state.exdata_setState_flag = MtSended;
            gl20->state.wait = 0;
        }			
        else if (gl20->state.wait == VehicleParam_ServiceId_REMOTE_DIAGNOSTICS)
    	{
    		gl20->state.wait = 0;
    	}
        else if (gl20->state.wait == VehicleParam_ServiceId_LOCK_DOOR)
    	{
    		gl20->state.wait = 0;
    	}
        else if (gl20->state.wait == VehicleParam_ServiceId_GENERAI_LOCK_SPEED)
    	{
    		gl20->state.wait = 0;
            gl20_carlock_ack_ack_pack();
    	}
        else if (gl20->state.wait == VehicleParam_ServiceId_TRIGGER_STATUS)
    	{
    		gl20->state.wait = 0;
    	}
        else if (gl20->state.wait == VehicleParam_ServiceId_NOTIFICATION)
    	{
    		gl20->state.wait = 0;
            gl20->state.retry = 0;
            gl20_data_notification_ack_pack();
    	}
        else if (gl20->state.wait == VehicleParam_ServiceId_SVT)
    	{
    		gl20->state.wait = 0;
    	}
        else if (gl20->state.wait == VehicleParam_ServiceId_DIGITAL_KEY)
    	{
    		gl20->state.wait = 0;
    	}
        else if (gl20->state.wait == VehicleParam_ServiceId_TRIP)
    	{
    		gl20->state.wait = 0;
    	}
        else if (gl20->state.wait == VehicleParam_ServiceId_X_CALL)
    	{
    		gl20->state.wait = 0;
    	}
        else if(gl20->state.wait == VehicleParam_ServiceId_REQUEST_CERT)
        {
            gl20->state.waittime = 0;
        }
        else if (gl20->state.wait == VehicleParam_ServiceId_REQUEST_CERT_ACK) 
        {
            gl20->state.waittime = 0;
        }
        else if (gl20->state.wait == VehicleParam_ServiceId_AUTHENTICATION) 
        {
            gl20->state.waittime = 0;
        }
        else if (gl20->state.wait == VehicleParam_ServiceId_REQUEST_AUTH) 
        {
            gl20->state.waittime = 0;
        }
        else if (gl20->state.wait == VehicleParam_ServiceId_TBOX_SELF_DIAGNOSTIC) 
        {
            gl20->state.waittime = 0;
            
        }
        else if (gl20->state.wait == VehicleParam_ServiceId_VEH_INSPECTION) 
        {
            gl20->state.waittime = 0;
            gl20_veh_inspection_setlen();
 
        }
        else if (gl20->state.wait == DiagOdx_Result_Send)
        {
            pthread_mutex_lock(&rdiag_odx_sendf_mtx);
            gl20->state.rmtdiag_send_res_flag = MtSended;
            pthread_mutex_unlock(&rdiag_odx_sendf_mtx);
            gl20->state.wait = 0;
        }
		else if (gl20->state.wait == VehicleParam_ServiceId_IDPS_UPSTREAM_MESSAGE) 
        {
            gl20->state.wait = 0;
			gl20->state.waittime = 0;
			DEBUG("VehicleParam_ServiceId_IDPS_UPSTREAM_MESSAGE success!");
             #if PACK_IDPS_FUNC_EN 
			idps_report_status_set(IDPS_STATE_REPORT_SUCCESS);
            #endif
		}
		else if(gl20->state.wait == VehicleParam_ServiceId_POWER_STATUS)
		{
			gl20->state.wait = 0;
			gl20->state.waittime = 0;
		}
    }

    return 0;
}
static int gl20_mqtt_input_cb(void* usr, int event, void *argv1, void *argv2)
{
    gl20_t *gl20 = (gl20_t*)usr;
    uint8_t *rxbuf = (uint8_t *)argv2;
    uint16_t *packid = (uint16_t *)argv1;
    char t_topic[128];
    
    switch(event)
    {
        case MQTT_EVENT_PUBDONE:  /* publish done */
			gl20_mqtt_pubdone(gl20,*packid );
            DEBUG("receive publish ack");
            break;

        case MQTT_EVENT_SUBDONE:  /*subscribe message receive*/
            DEBUG("receive subscribe ack :[%d] %d",*packid ,*rxbuf);

            if (1 == *rxbuf)
            {
                DEBUG( "sublish message to server seccess");
                gl20->state.subscribe_done = gl20->state.subscribe_num;
            }
            break;
            
        case MQTT_EVENT_UNSUBDONE:
             gl20->state.subscribe_done = 0;
            break;
        
        case MQTT_EVENT_MESSAGE:
            INFOR("REC TOPIC:%s", (char*)argv1);
            DEBUG("receive  mqtt event msggage");
            memset(t_topic, 0, sizeof(t_topic));
            memset(gl20->msg.tsptopic, 0x0,TOPICLEN_MAX);
            strncpy(gl20->msg.tsptopic,argv1,TOPICLEN_MAX-1);
            sprintf(t_topic, RemDiag_Tsp, prot.vin);
            if(memcmp(argv1, t_topic, strlen(t_topic)) == 0){
               if(rem_diag_pb_parseMessage((const  char*)rxbuf,prot.mqtt_cli->msg.len,gl20)){
               }
            }
            //res = parseMessage(state, rxbuf);
           else if(gl20_pb_parseMessage((const  char*)rxbuf,prot.mqtt_cli->msg.len,gl20))
           {
               ERROR("GL20 mqtt rec topic msg error! \n\r");
           }
           break;
        default:
             DEBUG("receive unknow mqtt event msggage");
        break;
    }
    return 0;
}
#if GL20_NSLOOKUP_EN 

static int net_st_pri_route(char *ip)
{   
    uint32_t msg_len = 0;
    comapi_netrouteset_t  route_set;
    memset((void *)&route_set, 0x0,sizeof(route_set));

    route_set.header.msgid = NMCOMAPI_MSG_TYPE_SET_ROUTE;
    route_set.header.msglen = sizeof(comapi_netrouteset_t);
    route_set.header.check = 0;
    route_set.apnid = GL20_APN_CHN;
    if(sizeof(route_set.ip) <= strlen(ip)) return -1;
    strcpy(route_set.ip ,ip);
   
    msg_len = sizeof(route_set);
    
    INFOR("set route ip :%s", route_set.ip);
    if(moduleModemNetDial_comdata_sendrecv_call((uint8_t*)&route_set, sizeof(route_set), (uint8_t*)&route_set,&msg_len))
    {
        ERROR("Fail to get_modem_nm_state_call");
        return -1;
    }
    INFOR("set route ip ok");
    return 0;
}

static void gl20_url_nslookup_cb(int evt, int fid,char *par,void *argv)
{
    if((!par) || (!argv))
    {
        ERROR("par is null!");
        return;
    }
    
    nslookup_stat_t  *_nslookup_stat = (nslookup_stat_t *)argv;
    
    switch (evt)
    {
        case IN_NSLOOKUP_FAIL:
        {  
			if(FID_NSLOOKUP_PKI == fid)
			{
				INFOR("pki nslookup fail!");  
				if(_nslookup_stat->state == INT_NSLOOKUP_BUSY)
				{
					_nslookup_stat->state = INT_NSLOOKUP_NONE;
					_nslookup_stat->retrytimer = time_msec() + 1*60*1000;
				}
			}
            else if(FID_NSLOOKUP_TSP == fid)
			{
				INFOR("pki nslookup fail!");  
				if(_nslookup_stat->state == INT_NSLOOKUP_BUSY)
				{
					_nslookup_stat->state = INT_NSLOOKUP_NONE;
					_nslookup_stat->retrytimer = time_msec() + 1*60*1000;
				}
			} 
            else if(FID_NSLOOKUP_TEST == fid)
			{
				INFOR("test nslookup fail!");  
				if(_nslookup_stat->state == INT_NSLOOKUP_BUSY)
				{
					_nslookup_stat->state = INT_NSLOOKUP_NONE;
					_nslookup_stat->retrytimer = time_msec() + 1*60*1000;
				}
			}
            break;
        }
        case IN_NSLOOKUP_OK:
        {
            INFOR(" nslookup OK! fid :%u,ip:%s",fid,par);

			if(FID_NSLOOKUP_PKI == fid)
			{
				if((_nslookup_stat->state == INT_NSLOOKUP_BUSY)
				&& (strlen(par) < sizeof(_nslookup_stat->ip)))
				{
					_nslookup_stat->state = INT_NSLOOKUP_DONE;
					strcpy(_nslookup_stat->ip,par);
					net_st_pri_route(_nslookup_stat->ip);
					//nm_priv_url_route_set(_nslookup_stat->ip);
				}
			}
			else if(FID_NSLOOKUP_TSP == fid)
			{
				if((_nslookup_stat->state == INT_NSLOOKUP_BUSY)
				&& (strlen(par) < sizeof(_nslookup_stat->ip)))
				{
					_nslookup_stat->state = INT_NSLOOKUP_DONE;
					strcpy(_nslookup_stat->ip,par);
                    net_st_pri_route(_nslookup_stat->ip);
					//nm_priv_url_route_set(_nslookup_stat->ip);
				}
			}
            else if(FID_NSLOOKUP_TEST == fid)
			{
                 INFOR(" _nslookup_stat->state:%u,ip len:%u",_nslookup_stat->state,sizeof(_nslookup_stat->ip));
				if((_nslookup_stat->state == INT_NSLOOKUP_BUSY)
				&& (strlen(par) < sizeof(_nslookup_stat->ip)))
				{
					_nslookup_stat->state = INT_NSLOOKUP_DONE;
					strcpy(_nslookup_stat->ip,par);
                    net_st_pri_route(_nslookup_stat->ip);
				}
			}
            break;
        }
        
        default:
        break;
    }

    return;
}

int gl20_url_nslookup(int apn,char *state,char *url,int fid,unsigned int retrytimer,nslookup_stat_t *nslookup_st)
{
    in_nslookup_req_t in_nslookup_req;

    memset(&in_nslookup_req,0,sizeof(in_nslookup_req));

    if(apn > 1)
    {
        return -1;
    }
    
    if(*state < INT_NSLOOKUP_DONE)
    { 
        strcpy(in_nslookup_req.url,url);

        if(apn == 0)
        {
            //net_st_get_iface_pri_dns(apn,in_nslookup_req.dns,sizeof(in_nslookup_req.dns));
            strcpy(in_nslookup_req.dns, gl20_netinfo.info.apn.pri_dns_addr);
            
        }
        else 
        {
            //net_st_get_iface_sec_dns(apn,in_nslookup_req.dns,sizeof(in_nslookup_req.dns));
            strcpy(in_nslookup_req.dns, gl20_netinfo.info.apn.pri_dns_addr);
        }

        in_nslookup_req.retry_times  = 2;
        in_nslookup_req.timeinv  = retrytimer; 
        in_nslookup_req.nm_device  = apn;
        in_nslookup_req.fid  = fid;
        in_nslookup_req.callback  = (void*)gl20_url_nslookup_cb;
        in_nslookup_req.argv  = (void*)nslookup_st;
        ERROR("nslookup:url :%s,dns:%s",in_nslookup_req.url,in_nslookup_req.dns);
        if(!in_nslookup_request(&in_nslookup_req))
        {
             *state = INT_NSLOOKUP_BUSY;
        }
        else 
        {
            ERROR("nslookup is failed");
        }
    }

    return 0;
}


#endif



#if 1
static int  net_GetIpAddresByURL(NET_APN_TYPE apnid, const char *url,char *ip,unsigned ip_len)
{
    ERROR_CHECK((apnid < NET_APN_MAX && url != NULL), return -1, "Invaild param");
    INFOR("URL: %s", url);
    comapi_net_add_auto_iproutelist_t net_s;
    comapi_net_url_to_ip_t net_r;
    
    uint32_t out_data_len;
    memset(&net_r, 0, sizeof(net_r));
    memset(&net_s, 0, sizeof(net_s));
    net_s.header.msgid = NMCOMAPI_MSG_TYPE_ADD_AUTO_IPROUTELIST;
    net_s.header.msglen = sizeof(net_s);
    
    if(inet_addr(url) != INADDR_NONE)
    {
        INFOR("src string is ip:%s!",url);
        if(ip_len > strlen(url))
        {
            memcpy(ip,url,strlen(url));
            net_s.type = NET_IP;
        }
        else return -4;
    }
    else net_s.type = NET_URL;

    net_s.apnid = apnid;
    ERROR_CHECK(sizeof(net_s.msg) > strlen(url), return -1, "Err: not enough space");
    strcpy(net_s.msg, url);
    out_data_len = sizeof(net_r);
    INFOR("nslookup Net url:%s",net_s.msg);
    ERROR_CHECK(moduleModemNetDial_comdata_sendrecv_call((uint8_t *)&net_s, sizeof(net_s), \
    (uint8_t *)&net_r,&out_data_len) == 0, return -1, "Get Net ip failed");
    
    if(net_r.header.recv)
    {
        INFOR("net_r->header.recv:%u",net_r.header.recv);
        return -2;
    }
    if(net_s.type != NET_IP)
    {
        INFOR("Get Net ip:%s",net_r.ip);
        if(strlen(net_r.ip) >= ip_len)return -2;
        strcpy(ip, net_r.ip);
    }
    
    return 0;
}

#endif

static int gl20_doublelink_ssl(mqtt_client_t *mqc)
{
	CERT_STATUS certvalid = CERT_UNKOWN;
    inst_sock_t  *sock = mqc->sock;
    unsigned  cert_plat = 0; //默认正式平台

    memset(&TLS_dat,0,sizeof(TLS_dat));  
    if(param_get_by_id_u32(PARA_CFG_GL20_CERT_PLAT,&cert_plat))
    {
        ERROR("Fail to get cert_plat ");
    }

    /*根证书路径选择*/
    if (file_exists(COM_APP_CLICA_FILE))
    {
    }
    else if(file_exists(COM_PRE_CLICA_FILE))
    {
    }
	else if(((!cert_plat) && file_exists(COM_RDPRE_CLICA_FILE)) ||
    ((cert_plat) && file_exists(COM_RDPRE_CLICA_FILE_UAT)))
    //if(file_exists(COM_RDPRE_CLICA_FILE))
    {
    }
    else
    {
        ERROR("ca.pem not exist!!!");
        return -1;
    }
	
    /* 申请证书成功后,使用申请后的证书连接平台 检查有效性*/
	certvalid = pki_certfile_valid_check();
	if(certvalid == CERT_UNKOWN){
		ERROR("VaildSt: %d",certvalid);
		return -1;
	}
	else if(certvalid > CERT_THRESHOLD)
	{
		ERROR("VaildSt: %d",certvalid);
	}
	else if(certvalid <= CERT_THRESHOLD)
	{
		TLS_dat.rca = COM_APP_CLICA_FILE;
		TLS_dat.crt = COM_APP_CLIENT_FILE;
		TLS_dat.key = COM_APP_CLIKEY_FILE;
		TLS_dat.type = DOUBLE_PKI_CONN;
		sock->tdat = &TLS_dat;
		INFOR("use issue SSL ok");
		return 0;
	}
		
    /* 首次申请证书,使用预置证书连接平台 */
	if(file_exists(COM_PRE_CLICA_FILE) &&
       file_exists(COM_PRE_CLIENT_FILE) &&
       file_exists(COM_PRE_CLIKEY_FILE))
    {
    	TLS_dat.rca = COM_PRE_CLICA_FILE;
        TLS_dat.crt = COM_PRE_CLIENT_FILE;
        TLS_dat.key = COM_PRE_CLIKEY_FILE;
        TLS_dat.type = DOUBLE_PKI_CONN;
        sock->tdat = &TLS_dat;
        INFOR("use preset SSL ok");
    }
    else if(cert_plat)	
    {
        if(file_exists(COM_RDPRE_CLICA_FILE_UAT)&&
		 file_exists(COM_RDPRE_CLIENT_FILE_UAT) &&
         file_exists(COM_RDPRE_CLIKEY_FILE_UAT))
        {
            TLS_dat.rca = COM_RDPRE_CLICA_FILE_UAT;
            TLS_dat.crt = COM_RDPRE_CLIENT_FILE_UAT;
            TLS_dat.key = COM_RDPRE_CLIKEY_FILE_UAT;
            TLS_dat.type = DOUBLE_PKI_CONN;
            sock->tdat = &TLS_dat;
            INFOR("use test plat preset RDSSL ok");
        }
    } 
    /* 使用预置证书连接平台 */
	else if(file_exists(COM_RDPRE_CLICA_FILE)&&
		 file_exists(COM_RDPRE_CLIENT_FILE) &&
         file_exists(COM_RDPRE_CLIKEY_FILE))
    {
        TLS_dat.rca = COM_RDPRE_CLICA_FILE;
        TLS_dat.crt = COM_RDPRE_CLIENT_FILE;
        TLS_dat.key = COM_RDPRE_CLIKEY_FILE;
        TLS_dat.type = DOUBLE_PKI_CONN;
        sock->tdat = &TLS_dat;
        INFOR("use preset RDSSL ok");
    }
    else 
	{   
        ERROR("no cert-key file!!!");
        return -1;
    }     
    INFOR("gl20_doublelink_ssl ok");
    return 0;
}


static int gl20_singlelink_ssl(mqtt_client_t *mqc)
{
    inst_sock_t  *sock = mqc->sock;
    //INFOR("gl20_singlelink_ssl init");
    unsigned cert_plat = 0; //默认正式平台
    if(param_get_by_id_u32(PARA_CFG_GL20_CERT_PLAT,&cert_plat))
    {
        ERROR("Fail to get cert_plat ");
    }
    /* 申请证书成功后,使用申请后的证书连接平台 */
    memset(&TLS_dat,0,sizeof(TLS_dat));  
    if (file_exists(COM_APP_CLICA_FILE))
    {
        TLS_dat.rca = COM_APP_CLICA_FILE;
    }
    else if(file_exists(COM_PRE_CLICA_FILE))
    {
        TLS_dat.rca = COM_PRE_CLICA_FILE;
    }
    else if((!cert_plat) && file_exists(COM_RDPRE_CLICA_FILE))
    {
        TLS_dat.rca = COM_RDPRE_CLICA_FILE;
    }
    else if((cert_plat) && file_exists(COM_RDPRE_CLICA_FILE_UAT))
    {
         TLS_dat.rca = COM_RDPRE_CLICA_FILE_UAT;
    }
	else{
        ERROR("ca.pem not exist!!!");
		return -1;
	}
    
    TLS_dat.crt = NULL;
    TLS_dat.key = NULL;
    TLS_dat.type = SINGLE_PKI_CONN;
    sock->tdat = &TLS_dat;
    INFOR("gl20_singlelink_ssl ok rca: %s",TLS_dat.rca);
    return 0;
}

static int gl20_nopki(mqtt_client_t *mqc)
{
    inst_sock_t  *sock = mqc->sock;
    //INFOR("gl20_NOPKI init");
    memset(&TLS_dat,0,sizeof(TLS_dat));  
    TLS_dat.rca = NULL;
    TLS_dat.crt = NULL;
    TLS_dat.key = NULL;
    TLS_dat.type = NO_PKI_CONN;
    sock->tdat = &TLS_dat;
    INFOR("gl20_NOPKI OK");
    return 0;
}


static int  gl20_mqtt_stat_closed(gl20_t          *gl20)
{
    static uint64_t time = 0;
    char ClientId[GL20_CLIENTLD_LEN] = {0};
    char url[256] = {0};
    uint16_t port = 0;
    char IP[256] = {0};
    int ret = 0;
    if(socks_status(GL20MQTTSOCK) == SOCK_STAT_CLOSED)
    {
        if (time == 0 || time_ms64() - time >  gl20->state.sockintv)
        {
            if(gl20->state.sockintv <= 10*1000){
                gl20->state.sockintv += 500;
            }

            memset(ClientId, 0x0, GL20_CLIENTLD_LEN);
            snprintf(ClientId,GL20_CLIENTLD_LEN, "INT_%s",prot.vin);
			INFOR("gl20_mqtt_stat_closed");
			
            if(prot.link_type == DOUBLE_PKI)   //双向链路
            {
                strcpy(url,prot.double_url);
                port =  prot.double_port;
                ret = gl20_doublelink_ssl(prot.mqtt_cli);
            }
            else if(prot.link_type == SIGNLE_PKI)  //单向链路
            {
                strcpy(url,prot.singl_url);
                port =  prot.singl_port; 
                ret = gl20_singlelink_ssl(prot.mqtt_cli);
            }
            else if(prot.link_type == NO_PPKI)          //NO-PKI
            {
                strcpy(url,prot.url);
                port =  prot.port;
                ret = gl20_nopki(prot.mqtt_cli);
            }

			if(ret){
				time = time_ms64();
				gl20->state.sockintv = 500;
				return -1;
			}

            #if GL20_NSLOOKUP_EN
                if(nslookup_stat.state == INT_NSLOOKUP_NONE)
                {   
                    memset((void *)&nslookup_stat, 0x0, sizeof(nslookup_stat));
                    strcpy(nslookup_stat.url,prot.url);
                    gl20_url_nslookup(GL20_APN_CHN, &nslookup_stat.state,nslookup_stat.url, FID_NSLOOKUP_TSP, 20000,&nslookup_stat);
                }
                
                if(strlen(nslookup_stat.ip) < 4)
                {
                    time = time_ms64(); 
                    return -1;
                }
            #endif

            // param_get_by_id_string(PARA_CFG_NET_APN2_IFACE,(char *)gl20->state.net_iface,sizeof(gl20->state.net_iface));
                
            // if(sizeof(GL20MQTTSOCK->ifrn_name) > strlen(gl20->state.net_iface))
            //     strcpy(GL20MQTTSOCK->ifrn_name,gl20->state.net_iface);
            // else memset(GL20MQTTSOCK->ifrn_name,0,sizeof(GL20MQTTSOCK->ifrn_name));
            
            INFOR("MQTT user:%s", prot.user);
            INFOR("MQTT password:%s", prot.password);
            INFOR("MQTT connet ID:%s", ClientId);
            INFOR("GL20_APN_CHN:%u,MQTT url:%s:%"SCNu32,  GL20_APN_CHN,url,port);
			memset(prot.ip, 0, sizeof(prot.ip));
            if(net_GetIpAddresByURL(GL20_APN_CHN,(const char*)url,IP,sizeof(IP)))
            {
                time = time_ms64(); 
                return -1;
            }
            INFOR("MQTT ip:%s",  IP);
			strcpy(prot.ip, IP);
            ret = mqtt_client_connect(prot.mqtt_cli, IP, port,
                     ClientId, prot.user, prot.password, GL20_MQTT_ACTIME, true);      
            if (0 != ret)
            {
                ERROR("MQTT connect result %d", ret); 
                if (-2 == ret )
                {
                    prot.req_disconnect = 1;
                }
                prot.state = 0; 
                time = time_ms64(); 
                return ret;
            }
            time = time_ms64(); 
        }

  }
  else if(socks_status(GL20MQTTSOCK) == SOCK_STAT_OPENED)
  {
       prot.req_disconnect = 1;
  }
    return -1;

}
        

static int  gl20_mqtt_stat_opend(gl20_t          *gl20_stat)
{
    static uint64_t  subtime = 0;
    uint16_t pickid = 0;
    CERT_STATUS validst = CERT_UNKOWN;

    if (gl20_stat->state.online == 0)
    {
        gl20_stat->state.online = 1;
        idps_tspstatus_update(gl20_stat);
        subtime = 0;
        param_set_by_id_u64(PARA_CFG_GL20_ONLINE, 1, 1);
        gl20_stat->state.sockintv = 0;
    }

    if (gl20_stat->state.subscribe_done == 3)
    {
        return 0;
    }
    
    if(gl20_stat->state.subscribe_done == gl20_stat->state.subscribe_num)
    {
        subtime = 0;
    }

    if(time_ms64() < 20*1000)
    {
         return 0 ;   
    }
    
    if ((subtime == 0 ||time_ms64() - subtime > 30*1000))
    {
		{
		    char t_topic[256] = {0};
            char *subtopics[1] = {t_topic};
            int   subqos = 1;
		    pickid = gl20_get_packid();

            switch (gl20_stat->state.subscribe_done) 
            {
                case 0:
                sprintf(t_topic, SubTopc_Tsp, prot.vin);
                if(mqtt_client_subscribe(prot.mqtt_cli, 1, pickid, subtopics, &subqos)){
                    ERROR("subscribe topic error");
                }
                        else {
                        INFOR( "subscribe topic(%s) send ok",t_topic);
                        gl20_stat->state.subscribe_num = 1;
                }
                break;
                        
                case 1:
                sprintf(t_topic, SubTopc_Tsp_ExData, prot.vin);
                if(mqtt_client_subscribe(prot.mqtt_cli, 1, pickid, subtopics, &subqos)){
                    ERROR("subscribe topic error");
                }
                        else {
                        INFOR( "subscribe topic(%s) send ok",t_topic);
                        gl20_stat->state.subscribe_num = 2;
                }
                break;
                        
                case 2:
                sprintf(t_topic, RemDiag_Tsp, prot.vin);
                if(mqtt_client_subscribe(prot.mqtt_cli, 1, pickid, subtopics, &subqos)){
                    ERROR("subscribe topic error");
                }
                else {
                    INFOR( "subscribe topic(%s) send ok",t_topic);
        			if(gl20_get_linktype() == DOUBLE_PKI)
                    {   
                    	validst = gl20_get_cert_VaildSt();
                        if(validst == CERT_VAILD || validst == CERT_THRESHOLD)
                        {
							gl20_set_req_auth(1);
							gl20_stat->state.waittime = 0;
                        }
						else{
							ERROR( "cert_file valid_st：%d",validst);
						}
        			}
                    gl20_stat->state.subscribe_num = 3;                          
                }
                break;
            }

            #if 0 
            sprintf(t_topic, ExDataLocalUpCfg_Tsp, prot.vin);
            if(mqtt_client_subscribe(prot.mqtt_cli, 1, pickid, subtopics, &subqos)){
                ERROR("subscribe topic error");
            }
            else INFOR( "subscribe topic(%s) send ok",t_topic);
            /* sub fence_warn */
            sprintf(t_topic, "mqtt/tbox/%s/topic/fence_warn", prot.vin);
            if(mqtt_client_subscribe(prot.mqtt_cli, 1, pickid, subtopics, &subqos)){
                ERROR("subscribe topic error");
            }
            else INFOR( "subscribe topic(%s) send ok",t_topic);
            /* sub vehicle_search */
            sprintf(t_topic, "mqtt/tbox/%s/topic/vehicle_search", prot.vin);
            if(mqtt_client_subscribe(prot.mqtt_cli, 1, pickid, subtopics, &subqos)){
                ERROR("subscribe topic error");
            }
            else INFOR( "subscribe topic(%s) send ok",t_topic);
            /* sub configuration_data_update */
            sprintf(t_topic, "mqtt/tbox/%s/topic/configuration_data_update", prot.vin);
            if(mqtt_client_subscribe(prot.mqtt_cli, 1, pickid, subtopics, &subqos)){
                ERROR("subscribe topic error");
            }
            else INFOR( "subscribe topic(%s) send ok",t_topic);
            /* lock speed */
            sprintf(t_topic, "mqtt/tbox/%s/topic/lock_speed", prot.vin);
            if(mqtt_client_subscribe(prot.mqtt_cli, 1, pickid, subtopics, &subqos)){
                ERROR("subscribe topic error");
            }
            else INFOR( "subscribe topic(%s) send ok",t_topic);
            #endif
		}
        subtime = time_ms64();
    }

    return -1;
}



static uint8_t gl20_check_KL15(void)
{
    static unsigned char kl15_status = 0;

    if(get_kl15_st() != kl15_status)
    {
        kl15_status = get_kl15_st();
        if(kl15_status)
        {   
            gl20_set_digitalkey_rpt_reset();
        }
    }
    
    gl20_check_inspection();

    return 0;
}

int gl20_vin_is_valid(void)
{
    return (17 == strlen(prot.vin)) ? 0 : -1;
}
int gl20_link_diag_init()
{
    uint64_t status =  (GL20_APN_CHN << 4);
    if (!prot.url[1] || !prot.port)
    {
        status |= NM_DEACTIVE;
        param_set_by_id_u64(PARA_CFG_TSP_LINK01_STATUS_NET_DIAG, status , 1);
        DEBUG("network:%u,url:%s,port:%u!",gl20.state.network,prot.url,prot.port);
        return -2;
    }

    status |= NM_ACTIVE;
    param_set_by_id_u64(PARA_CFG_TSP_LINK01_STATUS_NET_DIAG, status , 1);
    return 0;
}


void gl20_get_tsp20_spec_val()
{
    param_get_by_id_u32(PARA_CFG_GL20_SOC,&gl20.state.value_soc);
    param_get_by_id_u32(PARA_CFG_GL20_SOH,&gl20.state.value_soh);
    param_get_by_id_u32(PARA_CFG_GL20_BATTERY_LEVEL,&gl20.state.battery_level);
    param_get_by_id_u32(PARA_CFG_GL20_DTE_BATTERY,&gl20.state.dte_battery);
    param_get_by_id_u32(PARA_CFG_GL20_DTE_FUEL,&gl20.state.dte_fuel);
    param_get_by_id_u32(PARA_CFG_GL20_FUEL_LEVEL,&gl20.state.fuel_level);
}


void gl20_set_tsp20_spec_val()
{
    param_set_by_id_u64(PARA_CFG_GL20_SOC,(uint64_t)gl20.state.value_soc,0);
    param_set_by_id_u64(PARA_CFG_GL20_SOH,(uint64_t)gl20.state.value_soh,0);
    param_set_by_id_u64(PARA_CFG_GL20_BATTERY_LEVEL,(uint64_t)gl20.state.battery_level,0);
    param_set_by_id_u64(PARA_CFG_GL20_DTE_BATTERY,(uint64_t)gl20.state.dte_battery,0);
    param_set_by_id_u64(PARA_CFG_GL20_DTE_FUEL,(uint64_t)gl20.state.dte_fuel,0);
    param_set_by_id_u64(PARA_CFG_GL20_FUEL_LEVEL,(uint64_t)gl20.state.fuel_level,0);
}


int gl20_link_diag(gl20_t *gl20,unsigned pm_st)
{
    static unsigned char last_st;
    static unsigned diag_time,diag_cfn_cnt;
    static unsigned char st = 0;
    //平台状态参数：apn 高四位,status 低四位（0：deactive,1:active,2:recall,3:cfun,4:reboot）

    //if(!gl20->state.network || !prot.url[1] || !prot.port)
    if(!prot.url[1] || !prot.port || gl20_vin_is_valid()) 
    {
        DEBUG("network:%u,url:%s,port:%u!",gl20->state.network,prot.url,prot.port);
        return -2;
    }

    if(pm_st)
    { //pm sleep ,clean st
        diag_time = 0;
        last_st = 0;
        return 0;
    }

    if(gl20->state.online)
    {
        st = NM_ACTIVE;
        diag_time = 0;
		diag_cfn_cnt = 0;
    }
    else if(!diag_time)
    {
        diag_time = time_msec() + 4*60*1000;
		INFOR("Gl20 set diag_time");
    }
    else if(!time_left(diag_time))
    {
        diag_cfn_cnt ++;
        if(diag_cfn_cnt <= 3)
        {
            st = NM_RECALL;   
			diag_time = time_msec() + 4*60*1000;
			INFOR("Gl20 set link status NM_RECALL");
        }
        else if( diag_cfn_cnt <=6 )
		{
			st = NM_CFUN;
			diag_time = time_msec() + 10*60*1000;
			INFOR("Gl20 set link status NM_CFUN");
        }
		else
		{
			st = NM_REBOOT;
			diag_time = time_msec() + 10*60*1000;
			INFOR("Gl20 set link status NM_REBOOT");
		}
    }

    if(st == last_st){return 0;}
    last_st = st;
    uint64_t status =  (GL20_APN_CHN << 4) | (st & 0x0f );
    return param_set_by_id_u64(PARA_CFG_TSP_LINK01_STATUS_NET_DIAG, status ,1);
}

static int gl20_do_checksock(gl20_t *gl20)
{
   int res = 0;

    if (!prot.port || 
        !prot.url[1] ||
        !prot.user[1] ||
        !prot.password[1])
	{
        return -1;
    }

	/*检测证书处理*/
	gl20_pkicert_check_proc();

	if(strlen(prot.vin) != 17)
	{
		return -1;
	}

	gl20_check_KL15();

    if(!gl20->state.network)
    {
        return -1;
    }

    if(!prot.mqtt_cli)
    {
       ERROR( "prot.mqtt_cli is NULL");
       return -1;
    }

    prot.state = mqtt_client_status(prot.mqtt_cli);
    
    switch (prot.state)
    {
        case MQTT_STAT_CLOSED:
            res = gl20_mqtt_stat_closed(gl20);
            break;
        case MQTT_STAT_NEWCONN:
            res = -1;
            break;
        case MQTT_STAT_WAITSOCK:
            res = -1;
            break;
        case MQTT_STAT_WAITTING:
            res = -1;
            break;
        case MQTT_STAT_OPENNED:
            res = gl20_mqtt_stat_opend(gl20);
            break;
        case MQTT_STAT_ERROR:
            ERROR( "mqtt state error");
            prot.req_disconnect = 1;
            res = -1;
            break; 
            
        default:
            break;
    }
 
    return res;
}


static int gl20_do_wait(gl20_t *gl20)
{
    if (!gl20->state.wait)
    {
        return 0;
    }
    
    if ((time_ms64() - gl20->state.waittime) >= gl20->state.timeout) //平台超时
    {
        if (gl20->state.wait == VehicleParam_ServiceId_VEHICLE_ACTIVATE)
        {
            ERROR("login time out,retry later");
        }
        else if (gl20->state.wait == VehicleParam_ServiceId_SCHEDULE_STATUS)
        {
            gl20_data_timeout_pack();
            ERROR("report schedule status,ack time out!");
        }
        else if (gl20->state.wait == VehicleParam_ServiceId_GB)
        {
           // gl20_gb_timeout_pack();
            ERROR("report gl20 gb32960 data,ack time out!");
        }
        /*定时扩展数据超时*/
        else if (gl20->state.wait == VehicleParam_ServiceId_UP_EX_DATA)
        {
            // gl20_gb_timeout_pack();
            ERROR("report gl20 extend data,ack time out!");
        }
        /*扩展数据查询状态回复超时*/
        else if (gl20->state.wait == VehicleParam_ServiceId_UP_CAN_QUERY)
        {
            // gl20_gb_timeout_pack();
            ERROR("report gl20 Query extend state,ack time out!");
        }
            /*扩展数据查询状态回复超时*/
        else if (gl20->state.wait == VehicleParam_ServiceId_UP_CAN_SET)
        {
            // gl20_gb_timeout_pack();
            ERROR("report gl20 set extend state,ack time out!");
        }
		else if (gl20->state.wait == VehicleParam_ServiceId_GENERAI_LOCK_SPEED)
        {
            gl20_carlock_ack_timeout_pack();
            ERROR("report car lock ack,ack time out!");
        }
        else if (gl20->state.wait == DiagOdx_Result_Send)
        {
            ERROR("report DiagOdx Result ack,ack time out!");
        }
        else if (gl20->state.wait == VehicleParam_ServiceId_NOTIFICATION)
        {
            gl20->state.retry++;
            ERROR("report notification ,ack time out! %u",gl20->state.retry);
            if(gl20->state.retry > 3)
            {
                gl20_data_notification_timeout_pack();
            }
            else gl20_notification_report(gl20);
            
        }
        else if (gl20->state.wait == VehicleParam_ServiceId_SVT)  
        {
            ERROR("report SVT  ,ack time out!");
        }
        else if (gl20->state.wait == VehicleParam_ServiceId_DIGITAL_KEY) 
        {
            ERROR("report digital_key,ack time out!");
        }
        else if (gl20->state.wait == VehicleParam_ServiceId_LOCK_DOOR) 
        {
            ERROR("report lock door,ack time out!");
        }
        else if(gl20->state.wait == VehicleParam_ServiceId_REQUEST_CERT_ACK)
        {
            gl20->state.waittime = 0;
            ERROR("report cert ack timeout!");
        }
		else if(gl20->state.wait == VehicleParam_ServiceId_IDPS_UPSTREAM_MESSAGE)
        {
            gl20->state.waittime = 0;
            ERROR("report idps ack timeout!");
             #if PACK_IDPS_FUNC_EN 
			idps_report_status_set(IDPS_STATE_REPORT_TIMEOUT);
            #endif
        }
        gl20->state.wait = 0;
        
        return 0;
    }
    
    return -1;
}


static int gl20_emmc_status_reset(void)
{
	gl20.state.emmc_hascheck = 0;
	//gl20.state.emmc_status = EMMC_ST_UNKNOWN;
	gl20_emmc_status_set(0);
	excan_emmc_status_set(0);
	return 0;
}


static int gl20_handle_sleep(void *argv)
{
    gl20_reset(&gl20);
    gl20_set_tsp20_spec_val();
    exfile_close(&gl20);
    //gl20_check_delet_file();
    return 0;
}

static int gl20_handle_poweroff(void *argv)
{
    exfile_close(&gl20);
    gl20_set_tsp20_spec_val();
    gl20_event_info_record(1,0,NULL);
	gl20_cache_save_all();
	svt_cache_save_all();
    return 0;
}


static int gl20_get_nm_st(gl20_state_t *state)  
{   
    uint32_t msg_len = 0;
    comapi_nminfo_get_t   nm_info;
    comapi_nminfo_t  out_info;

    memset((void*)&nm_info, 0x0, sizeof(nm_info));
    memset((void*)&out_info, 0x0, sizeof(out_info));
    nm_info.header.msgid = NMCOMAPI_MSG_NETINFO_GET;
    nm_info.header.msglen = sizeof(nm_info);
    nm_info.apn = GL20_APN_CHN;
    msg_len = sizeof(out_info) +1;

    memset(&out_info,0x0, sizeof(out_info));
    if(moduleModemNetDial_comdata_sendrecv_call((uint8_t*)&nm_info,  sizeof(nm_info), (uint8_t*)&out_info,&msg_len))
    {
        ERROR("Fail to get_modem_nm_state_call");
        return -1;
    }    

    if(msg_len != sizeof(comapi_nminfo_t))
    {
        ERROR("Fail to get_modem_nm_state ,msg_len %u",msg_len);
        return -2;
    }

    DEBUG("netSt:%d apn:%s dev:%s, pri_dns:%s,sec_dns:%s",out_info.info.apn.state,out_info.info.apn.apn,
    out_info.info.apn.interface,out_info.info.apn.pri_dns_addr,out_info.info.apn.sec_dns_addr);

    DEBUG("sim state :%u, ICCID:%s, imei:%s, imsi:%s,  sim_num:%s",out_info.info.sim.state, 
    out_info.info.sim.iccid,out_info.info.sim.imsi, out_info.info.sim.imei,out_info.info.sim.sim_num);

    state->network = out_info.info.apn.state;
    idps_netstatus_update(state);
    memcpy(&gl20_netinfo,&out_info,sizeof(out_info));
    if(sizeof(prot.iccid) >= strlen(out_info.info.sim.iccid))
    strcpy(prot.iccid,out_info.info.sim.iccid);
    return 0;
}

int gl20_xpc_send_msg(MPU_CMD_TYPE_ENUM cmd_type, uint8_t *data, unsigned size)
{
   int retv = 0;
   unsigned _cmd_type = 0;

    if(_cmd_type >= MPU_CMD_MAX)
    {
        ERROR("cmd_typ(%u) is error!",cmd_type);
    }

   _cmd_type = cmd_type;

   IDUMP("xpc_send_msg",data,size);
   INFOR("_cmd_type = %d\n", _cmd_type);

   errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", _cmd_type,size, (void*)data, size);

   if(errno || retv)
   {
      ERROR("error :%d,retv = %d \n", errno, retv);
      return -1;
   }

   return 0;
}

/*emmc状态回调*/
static int gl20_emmc_status_callback(uint8_t  status)
{
    uint8_t emmc_sta;
	int ret = 0;

    if(status >= EMMC_ST_MAX)
    {
        ERROR("gl20_emmc_status_callback status error");
        return -1;
    }

    emmc_sta = status;
	ret = gl20_qcom_put_queue(GL20_MSG_FID_EMMCST_NOTIFY, 0, &emmc_sta,sizeof(emmc_sta),1);
	if(ret)
	{
		ERROR("gl20_emmc_status_callback error");
	}
    return ret;
}

static int gl20_emmc_check(gl20_state_t *state)  
{
	/*重启或者每次唤醒均执行一次EMMC状态检查*/
    if(!state->emmc_hascheck)
    {
       state->emmc_hascheck = 1;
	   gl20_check_emmc_st_proc(state);
    }
	return 0;
}

static void gl20_status_task(void)
{
    static unsigned time_5s = 0;
    static unsigned time_1s = 0;

    if(!time_left(time_1s))
    {
        time_1s = time_msec() + 1000;  
		/*emmc_st*/
		gl20_emmc_check(&gl20.state);
        /* update gnss info */
        gl20_get_gnss_info();
        /* Synchronize info to mcu*/
		Synchronize_messages_proc();
        /* p10 info */
        inst_get_p10_data();
    }  
	
	if(!time_left(time_5s))
    {  
        time_5s = time_msec() + 5000;  
        /* update network status */
        gl20_get_nm_st(&gl20.state); 
    }  
}

static uint8_t pm_pmst = 1;
int thr_get_pm_st(void)
{
    int st;
    PM_ST_LOCK();
    st = pm_pmst;
    PM_ST_UNLOCK();
    return st;
}

void modulePM_Pm_state_subscribe_cb_func(const uint8_t *data,uint32_t *data_len)
{
    static uint8_t last_mode = PM_MS_WKUP;
    PM_STRUCT info;

    memcpy((char *)&info, (char *)data, *data_len);
	if((info.sleep_mode != last_mode) && (info.sleep_mode == PM_MS_WKUP))
		pwdg_food(gl20.state.pwdg_id,GL20_PWDG_TIMEOUT_MAX);
    PM_ST_LOCK();
    pm_pmst = info.sleep_mode;
    PM_ST_UNLOCK();
    if(info.sleep_mode == last_mode)
    {
        return;
    }
    WARNN("modulePM_Pm_state_subscribe_cb_func,sleep_mode:%d",info.sleep_mode);
   
    last_mode = info.sleep_mode;
}


static void pm_st_check(gl20_t *_gl20)
{
    PM_STRUCT info;
    static uint8_t last_pmst = 0;
    if(pm_pmst == PM_M_REQSLEEP
	|| pm_pmst == PM_M_REQPOWEROFF)
	{
		if(gl20_svt_endup_check(_gl20)) 
	    {
	        strcpy((char *)info.pname,"gl20");
	        info.sleep_mode = PM_MS_WKUP;
	        modulePM_set_pm_state_call((uint8_t *)&info,sizeof(PM_STRUCT));
		}
    }
	
	gl20_terminal_powerst_check(_gl20,thr_get_pm_st());

    switch(pm_pmst)
    {
        case PM_MS_WKUP:
        {
            if(last_pmst == pm_pmst)break;
            INFOR("GL20 module is wakeup...");
            _gl20->state.allow_sleep = 0;
            #if GL20_NSLOOKUP_EN
            nslookup_stat.state = INT_NSLOOKUP_NONE;
            #endif
            gl20_set_confitem_flag(1);
            Synchronize_messages_reset();
            gl20_emmc_status_reset();
			gl20_get_tsp20_spec_val();
            cancb_normal_mode();
        }  
        break;
        case PM_M_POWEROFFIND:
        case PM_M_REQREBOOT:
            if(last_pmst == pm_pmst)break;
			if(time_ms64() < _gl20->state.rpttime) return;
            INFOR("GL20 module go to poweroff... ");
            {
                _gl20->state.allow_sleep = 1;
				gl20_reset(&gl20);
				gl20_handle_poweroff(NULL);  /*暂时调用*/
            }
			INFOR("GL20 module poweroff ok... ");
        break;
        case PM_M_REQPOWEROFF:
        {
			if(_gl20->state.svt_endtimestamp)
			{
			   break;
			}
            #if 0
            if(_gl20->state.wait)
            {
                INFOR("wait report accomplish!");
            }
            else _gl20->state.allow_sleep = 1;
            #endif
			if(last_pmst == pm_pmst)break;
            INFOR("GL20 module poweroff req...");
			gl20_handle_poweroff(NULL);
        }
        break;
        case PM_M_REQSLEEP:
        {
            if(last_pmst == pm_pmst)break;
            INFOR("GL20 module req sleep... ");
			#if 0
            if(_gl20->state.forcesleep_timestamp == 0){
                _gl20->state.forcesleep_timestamp = time_ms64()+GL20_FORCESLEEPTIME;
                WARNN("GL20 force sleep timeset :%llu",_gl20->state.forcesleep_timestamp);
            }
			#endif
        }
        break;
        case PM_M_SLEEPIND:
            if(last_pmst == pm_pmst)break;
			if(time_ms64() < _gl20->state.rpttime) return;
            _gl20->state.allow_sleep = 1;
			gl20_handle_sleep(_gl20);
			gl20_event_info_record(1,0,NULL);
            cancb_sleep_mode();
            INFOR("GL20 module going to sleep...");
        break;
    }

    last_pmst = pm_pmst;
}

static int
paramcb_gl20par(unsigned int paramid, paramer_struct *arg1, unsigned int arg2)
{
    uint8_t active_reset = 0;
    //INFOR("paramcb_gl20par :paramid =%d ", paramid);
    if(!arg1)
    {
        ERROR("gl20par callback arg1 is null !");
        return -1;
    }

    paramer_struct *gl20_param = arg1;

    switch(paramid)    
    {
        case PARA_CFG_GL20_VIN:
            if(strlen((char*)gl20_param->val_s) != 17)break;
            if(strcmp(prot.vin,(char*)gl20_param->val_s))
            {
                strcpy(prot.vin,(char*)gl20_param->val_s);
				gl20_set_pkivin(prot.vin);
                Synchronize_messages_vincode();
                GL20_ST_LOCK();
                gl20_reset(&gl20);
                GL20_ST_UNLOCK();
                active_reset = 1;
            }
            break;
            
        case PARA_CFG_GL20_URL:
            if(strlen((char*)gl20_param->val_s) >= sizeof(prot.url))break;
            if(strcmp(prot.url,(char*)gl20_param->val_s))
            {
                strcpy(prot.url,(char*)gl20_param->val_s);
                GL20_ST_LOCK();
                gl20_reset(&gl20);
                GL20_ST_UNLOCK();
                active_reset = 1;
            }
            break;
            
        case PARA_CFG_GL20_PORT:
            if(prot.port != gl20_param->val_u)
            {
                prot.port = gl20_param->val_u;
                GL20_ST_LOCK();
                gl20_reset(&gl20);
                GL20_ST_UNLOCK();
                active_reset = 1;
            }
            break;
            
        case PARA_CFG_GL20_SINGLE_URL:
            if(strlen((char*)gl20_param->val_s) >= sizeof(prot.singl_url))break;
            if(strcmp(prot.singl_url,(char*)gl20_param->val_s))
            {
                strcpy(prot.singl_url,(char*)gl20_param->val_s);
                GL20_ST_LOCK();
                gl20_reset(&gl20);
                GL20_ST_UNLOCK();
                active_reset = 1;
            }
            break;
            
        case PARA_CFG_GL20_SINGLE_PORT:
            if(prot.singl_port != gl20_param->val_u)
            {
                prot.singl_port = gl20_param->val_u;
                GL20_ST_LOCK();
                gl20_reset(&gl20);
                GL20_ST_UNLOCK();
                active_reset = 1;
            }
            break;
            
        case PARA_CFG_GL20_DOUBLE_URL:
            if(strlen((char*)gl20_param->val_s) >= sizeof(prot.double_url))break;
            if(strcmp(prot.double_url,(char*)gl20_param->val_s))
            {
                strcpy(prot.double_url,(char*)gl20_param->val_s);
                GL20_ST_LOCK();
                gl20_reset(&gl20);
                GL20_ST_UNLOCK();
                active_reset = 1;   
            }
            break;
            
        case PARA_CFG_GL20_DOUBLE_PORT:
            if(prot.double_port != gl20_param->val_u)
            {
                prot.double_port = gl20_param->val_u;
                GL20_ST_LOCK();
                gl20_reset(&gl20);
                GL20_ST_UNLOCK();
                active_reset = 1;  
            }
            break;

        case PARA_CFG_GL20_USR:
            if(strlen((char*)gl20_param->val_s) >= sizeof(prot.user))break;
            if(strcmp(prot.user,(char*)gl20_param->val_s))
            {
                strcpy(prot.user,(char*)gl20_param->val_s);
                GL20_ST_LOCK();
                gl20_reset(&gl20);
                GL20_ST_UNLOCK();
            }
            break;

        case PARA_CFG_GL20_PSWD:
            if(strlen((char*)gl20_param->val_s) >= sizeof(prot.password))break;
            if(strcmp(prot.password,(char*)gl20_param->val_s))
            {
                strcpy(prot.password,(char*)gl20_param->val_s);
                GL20_ST_LOCK();
                gl20_reset(&gl20);
                GL20_ST_UNLOCK();
            }
            break;

        case PARA_CFG_GL20_LINKTYPE:
            if(prot.link_type != gl20_param->val_u)
            {
                ERROR("GL20 link_type renew... ");
                prot.link_type = gl20_param->val_u;
                GL20_ST_LOCK();
                gl20_reset(&gl20);
                GL20_ST_UNLOCK();
                active_reset = 1;  
            }
            break;
			
        case PARA_CFG_BARCODE:
        if(strlen((char*)gl20_param->val_s) >= sizeof(prot.barcode))break;
            if(strcmp(prot.barcode,(char*)gl20_param->val_s))
            {
                strcpy(prot.barcode,(char*)gl20_param->val_s);
                GL20_ST_LOCK();
                gl20_reset(&gl20);
                gl20_get_oemsn_from_barcode();
                GL20_ST_UNLOCK();
                active_reset = 1;
            }
        break;
        
        case PARA_CFG_DBC_PATH:
             dbc_reload = 1;
        break;
        
        case PARA_CFG_GL20_UPGRADE_URL:
            strcpy(prot.upgrade_url,(char*)gl20_param->val_s);
        break;
            
        case PARA_CFG_GL20_CONFIG_BYTE:     
             if(strcmp(prot.config_byte,(char*)gl20_param->val_s))
             {
                INFOR("GL20 config_byte renew... ");
                strcpy(prot.config_byte,(char*)gl20_param->val_s);
                Synchronize_messages_configbyte_once(SYNC_PARCHGE);
              }
        break;

        case PARA_CFG_GL20_RECHARGE_VOLVAL:     
        if(prot.recharge_vol != gl20_param->val_u)
            {
                INFOR("GL20 recharge_vol renew... ");
                prot.recharge_vol = gl20_param->val_u;
                Synchronize_messages_rechargevol();
            }
        break;
        case PARA_CFG_GL20_INTECHARG_VOLVAL:
        if(prot.intecharg_vol != gl20_param->val_u)
            {
                INFOR("GL20 intecharg_vol renew... ");
                prot.intecharg_vol = gl20_param->val_u;
                Synchronize_messages_intechargvol();
            }
        break;
       case PARA_CFG_GL20_WRT_SK:     
           if(strcmp(prot.eskcode,(char*)gl20_param->val_s))
           {
                INFOR("GL20 eskcode renew... ");
                strcpy(prot.eskcode,(char*)gl20_param->val_s);
                Synchronize_messages_eskcode();
           }
       break;

       case PARA_CFG_PKI_CERT_REQ:     
           {
                INFOR("GL20 pki_cert_req renew");
                inst_gl20_set_req_cert((uint8_t)gl20_param->val_u);
           }
       break;

       case PARA_CFG_PKI_P10_REQ:     
           {
                INFOR("GL20 pki_p10_req renew");
                gl20_set_req_p10_flag((uint8_t)gl20_param->val_u);
           }
       break;     

       case PARA_CFG_GL20_ACTIVE_FLAG:     
           if(gl20.state.active_flag != gl20_param->val_u)
           {
               ERROR("GL20 active_flag renew... ");
               gl20.state.active_flag = gl20_param->val_u;
           }
       break;  
       case PARA_CFG_FACTORY_MODEL:
           {
                gl20.state.factory_mode = gl20_param->val_u;
                INFOR("factory mode: %hhu",gl20.state.factory_mode);
                
           }
       break;

       case PARA_CFG_BCALL_STATE:
           {
                if(gl20.state.bcall_st != gl20_param->val_u)
                {
                     gl20_xcall_set(X_BCALL,gl20_param->val_u);
                     gl20.state.bcall_st = gl20_param->val_u;
                }    
           }
       break;

       case PARA_CFG_ECALL_STATE:
           {
                if(gl20.state.ecall_st != gl20_param->val_u)
                {
                     gl20_xcall_set(X_ECALL,gl20_param->val_u);
                     gl20.state.ecall_st = gl20_param->val_u;
                }     
           }
       break;

       case PARA_CFG_ICALL_STATE:
           {
                if(gl20.state.icall_st != gl20_param->val_u)
                {
                     gl20_xcall_set(X_ICALL,gl20_param->val_u);
                     gl20.state.icall_st = gl20_param->val_u;
                }        
           }
       break;

       case PARAM_ID_NET_SMS_WAKEUP:
           {
                gl20.state.sms_wakeup = gl20_param->val_u;
                INFOR("sms wakeup event: %hhu",gl20.state.sms_wakeup);
                if(gl20.state.sms_wakeup)
                {
                    gl20.state.sms_wakeup_time = time_ms64();
                    // gl20_trigger_status_save_realtm(current_time);
                }
            }
        break;
        case PARA_CFG_NET_APN2_ACT:
        {
            if(gl20.state.network != gl20_param->val_u)
            {
                gl20.state.network = gl20_param->val_u;  
                INFOR("g20 network:%u", gl20.state.network);  
                // GL20_ST_LOCK();
                // gl20_reset(&gl20);
                // GL20_ST_UNLOCK();
            }
        }
        break;
        case PARA_CFG_NET_APN2_IFACE:
        {
            if(strcmp(gl20.state.net_iface,(char*)gl20_param->val_s))
            {
                INFOR("gl20 net_iface:%s, new net_iface:%s",gl20.state.net_iface,gl20_param->val_s);
                strcpy(gl20.state.net_iface,(char*)gl20_param->val_s);
                GL20_ST_LOCK();
                gl20_reset(&gl20);
                GL20_ST_UNLOCK();
            }
        }
        break;

	    case PARA_CFG_EMMC_ST:
	    {
			if(gl20.state.emmc_status != (uint8_t)gl20_param->val_u)
			{
	            INFOR("gl20 emmc_st:%d, new emmc_st:%llu",gl20.state.emmc_status,gl20_param->val_u);
	            gl20_emmc_status_callback((uint8_t)gl20_param->val_u);
			}
	    }
		break;
        case PARA_CFG_DID_ECU_SW_VER:
	    {
            INFOR("gl20 sw_version:%d, new val_s:%d",gl20.state.sw_version,gl20_param->val_s);
            if(sizeof(gl20.state.sw_version) > strlen((char*)gl20_param->val_s))
            {
                memset(gl20.state.sw_version,0,sizeof(gl20.state.sw_version));
                strcpy(gl20.state.sw_version,(char*)gl20_param->val_s);
            }
	    }
		break;
        case PARA_CFG_DID_ECU_HW_VER:
	    {
            INFOR("gl20 hw_version:%d, new val_s:%d",gl20.state.hw_version,gl20_param->val_s);
            if(sizeof(gl20.state.hw_version) > strlen((char*)gl20_param->val_s))
            {
                memset(gl20.state.sw_version,0,sizeof(gl20.state.sw_version));
                strcpy(gl20.state.hw_version,(char*)gl20_param->val_s);
            }
	    }
		break;
        case PARA_CFG_SN:
	    {
            INFOR("sn:%d, new val_s:%d",prot.sn,gl20_param->val_s);
            if(sizeof(prot.sn) > strlen((char*)gl20_param->val_s))
            {
                memset(prot.sn,0,sizeof(prot.sn));
                strcpy(prot.sn,(char*)gl20_param->val_s);
            }
	    }
		break;
        case PARA_CFG_PART_NUMBER:
	    {
            INFOR("part_number:%d, new val_s:%d",prot.part_number,gl20_param->val_s);
            if(sizeof(prot.part_number) > strlen((char*)gl20_param->val_s))
            {
                memset(prot.part_number,0,sizeof(prot.part_number));
                strcpy(prot.part_number,(char*)gl20_param->val_s);
            }
	    }
		break;
        case PARAM_OTA_MODE:
	    {
            INFOR("ota running mode:%u",gl20_param->val_u);
            set_ota_running_mode((uint8_t)gl20_param->val_u);
	    }
		break;

	   case PARA_CFG_GL20_CERT_PLAT:
	   {
            ERROR("GL20 plat_type renew: %u",gl20_param->val_u);
			gl20_set_certplat((uint8_t)gl20_param->val_u);
	   }
	   break;

       default:
       break;
    }

    if(active_reset)  //VIN/BARCODE/LINK变动后需重新激活
    {
        if(param_set_by_id_u64(PARA_CFG_GL20_ACTIVE_FLAG, NoActive,0))
        {
              ERROR("gl20 set active flag is error !");
        }
        gl20.state.active_flag = 0;
    }
    idps_status_update(paramid,arg1);
    return 0;
}
DECLARE_PARAMCB(gl20par);


void gl20_set_can_st(unsigned st)
{
    GL20_ST_LOCK();
    gl20.state.can_active = st;
    GL20_ST_UNLOCK();
}

static int pwdg_food_check(unsigned int event)
{
    PM_ST_LOCK();

    if(pm_pmst == PM_MS_WKUP) 
    {
        PM_ST_UNLOCK();
        return 1;
    }
    else
    {
        PM_ST_UNLOCK();
        return 0;
    } 
}


static void task_GL20(void)
{
    int res = 0;
    char dbcpath[256]={0};
    inst_mqttsock_funPtr_t mqttsock ={
        .socks_open = socks_open,
        .socks_close = socks_close,
        .socks_recv = socks_recv,
        .socks_send = socks_send,
        .socks_status = socks_status
    };

    
   // char pwdg_taskname[]="task_GL20";
    gl20.state.pwdg_id = pwdg_register_callback(pwdg_food_check,"task_GL20 ");

    if(!param_get_by_id_string(PARA_CFG_DBC_PATH, dbcpath,sizeof(dbcpath)))
    {
        init_dbc(dbcpath);
    }
	
    mqttsock_funPter_register(mqttsock);

    task_sleep(500);
    
    if( NULL == (prot.mqtt_cli = mqtt_client_create(GL20MQTTSOCK,  gl20_mqtt_input_cb, &gl20)))
    {
        ERROR("create mqtt client failed, thread exit");
        return;
    }
    param_get_by_id_string(PARA_CFG_NET_APN2_IFACE,(char *)gl20.state.net_iface,sizeof(gl20.state.net_iface));
    gl20_get_tsp20_spec_val();
    gl20_link_diag_init();
    while (1)
    {
        task_sleep(100);
        //GL20_ST_UNLOCK();
        
        if(dbc_reload){
            if(!param_get_by_id_string(PARA_CFG_DBC_PATH,dbcpath,sizeof(dbcpath))){
                reload_dbc(dbcpath);
                dbc_reload = 0;
            }
        }
        
        gl20_status_task();   //1s       
        gl20_qcom_get_queue();
        gl20_link_diag(&gl20,gl20.state.allow_sleep);
        if(prot.req_disconnect) /*An event requested reset gl20  */
        {
            prot.req_disconnect = 0;
            gl20_reset(&gl20);
            ERROR("The MQTT is disconnected!");
        }
		GL20_ST_LOCK();
		/* check PM event */  
        pm_st_check(&gl20);
        pwdg_food(gl20.state.pwdg_id,GL20_PWDG_TIMEOUT_MAX);
        #if 0
        if(gl20.state.forcesleep_timestamp && (!time_left64(gl20.state.forcesleep_timestamp))&&(!gl20.state.allow_sleep)
           && ((!gl20.state.svt_endtimestamp))){
            WARNN("GL20 force sleep");
            gl20.state.allow_sleep = 1;
        }
		#endif
        if(gl20.state.allow_sleep)
        {
            static unsigned cnt;
            if(cnt ++ == 100){
				cnt = 0;	
				ERROR("gl20 allow_sleep is 1!");
			}

            gl20.state.allow_sleep = !gl20.state.can_active;
            GL20_ST_UNLOCK();
            continue;
        }

        res = gl20_do_checksock(&gl20)
		   || gl20_req_cert_report(&gl20)
		   || gl20_req_cert_ack_report(&gl20)
           || gl20_req_auth_report(&gl20)
           || gl20_authentication_report(&gl20)    
           || gl20_do_wait(&gl20)
           || gl20_do_active(&gl20) 
           || gl20_powerst_report(&gl20)
           || gl20_carlock_report(&gl20)
           || rmtctl_data_pack_report(&gl20)
           || remdiag_result_send(&gl20)
           || gl20_digital_key_data_report(&gl20)  
           || gl20_do_data_report(&gl20)
        // || gl20_remote_diag_report(&gl20)
           || gl20_notification_report(&gl20)
           || gl20_svt_data_report(&gl20)
           || extended_data_proc(&gl20)
           || gl20_xcall_report(&gl20)
           || gl20_trip_report(&gl20)
           || gl20_veh_inspection_report(&gl20)
           || gl20_selfdiag_report(&gl20)
           || gl20_idps_vsoc_report(&gl20);
        (void)res;
        text2speech_process();
        GL20_ST_UNLOCK();
        /*锁车命令认证执行检查*/
        carlcok_command_execute_check();
        gl20_carlock_timer();
        #if EXCAN_GL20_FUNC_ENABLE
        /*扩展数据实时采集保存*/
        rtExtendData_Save(&gl20);
        #endif
        /*远控命令处理*/
        rmtctl_mainfunc_proc();

        lifetime_event_report();
        set_power_mode();

    }
}
DECLARE_TASK(GL20, TASK_TYPE_EXTERN);

static int init_gl20_para(void)
{
    int ret = 0;
    memset(&gl20,0,sizeof(gl20_t));
    memset(&prot,0,sizeof(gl20_prot_t));
    
    if(param_get_by_id_u8(PARA_CFG_GL20_ACTIVE_FLAG, &gl20.state.active_flag))
    {
        INIT_WARN("Fail to get active flag from configfile");
        ret = -1;
    }

    if(param_get_by_id_string(PARA_CFG_GL20_VIN,prot.vin, sizeof(prot.vin) - 1))
    {
        INIT_WARN("Fail to get VIN from configfile");
        ret = -1;
    }
    
    if (param_get_by_id_string(PARA_CFG_GL20_URL,prot.url, sizeof(prot.url) - 1))
    {
        INIT_WARN("Fail to get url from configfile"); 
        ret = -1;
    }

    if(param_get_by_id_u16(PARA_CFG_GL20_PORT,&prot.port))
    {
        INIT_WARN("Fail to get port ");
        ret = -1;
    }

    if (param_get_by_id_string(PARA_CFG_GL20_SINGLE_URL,prot.singl_url, sizeof(prot.singl_url) - 1))
    {
        INIT_WARN("Fail to get singl url from configfile"); 
        ret = -1;
    }

    if(param_get_by_id_u16(PARA_CFG_GL20_SINGLE_PORT,&prot.singl_port))
    {
        INIT_WARN("Fail to get singl port ");
        ret = -1;
    }

    
    if (param_get_by_id_string(PARA_CFG_GL20_DOUBLE_URL,prot.double_url, sizeof(prot.double_url) - 1))
    {
        INIT_WARN("Fail to get double url from configfile"); 
        ret = -1;
    }

    if(param_get_by_id_u16(PARA_CFG_GL20_DOUBLE_PORT,&prot.double_port))
    {
        INIT_WARN("Fail to get double port ");
        ret = -1;
    }

    if (param_get_by_id_string(PARA_CFG_GL20_USR,prot.user, sizeof(prot.user) - 1))
    {
        INIT_WARN("Fail to get gl20 user"); 
        ret = -1;
    }

    if (param_get_by_id_string(PARA_CFG_GL20_PSWD,prot.password, sizeof(prot.password) - 1))
    {
        INIT_WARN("Fail to get gl20 password"); 
        ret = -1;
    }

    if(param_get_by_id_u16(PARA_CFG_GL20_MQTT_TMOUT, &gl20.state.timeout))
    {
        INIT_WARN("Fail to get state.timeout");
      
        ret = -1;
    }

    if(gl20.state.timeout != 5000)
    {
        gl20.state.timeout = 5000;
    }


    if (param_get_by_id_string(PARA_CFG_BARCODE,  prot.barcode, sizeof(prot.barcode) - 1))
    {
        INIT_WARN("Fail to get gl20 barcode"); 
        ret = -1;
    }
    else 
    {
       gl20_get_oemsn_from_barcode();
    }

    param_set_by_id_u64(PARA_CFG_GL20_ONLINE, 0,1);
    
    if(param_get_by_id_string(PARA_CFG_GL20_CONFIG_BYTE,prot.config_byte,sizeof(prot.config_byte) - 1))
    {
        INIT_WARN("Fail to get config_byte from configfile");
        ret = -1;
    }

    if(param_get_by_id_string(PARA_CFG_GL20_UPGRADE_URL,prot.upgrade_url,sizeof(prot.upgrade_url) - 1))
    {
        INIT_WARN("Fail to get upgrade_url from configfile");
        ret = -1;
    }

    if(param_get_by_id_u8(PARA_CFG_GL20_LINKTYPE,&prot.link_type))
    {
        INIT_WARN("Fail to get link_type configfile");
        ret = -1;
    }

    if(param_get_by_id_u32(PARA_CFG_GL20_RECHARGE_VOLVAL,&prot.recharge_vol))
    {
        INIT_WARN("Fail to get recharge_vol");
        ret = -1;
    }

    if(param_get_by_id_u32(PARA_CFG_GL20_INTECHARG_VOLVAL,&prot.intecharg_vol))
    {
        INIT_WARN("Fail to get intecharg_vol");
        ret = -1;
    }

    if(param_get_by_id_u16(PARA_CFG_GL20_RPT_INTERVAL,&prot.rpt_interval))
    {
        INIT_WARN("Fail to get rpt_interval");
        ret = -1;
    }
    else
    {
        gl20_set_datintv(prot.rpt_interval);
    }

    if(param_get_by_id_u8(PARA_CFG_GL20_DIGITALKEY_CONF,&prot.digitalkey_conf))
    {
        INIT_WARN("Fail to get digiyalkey_conf");
        ret = -1;
    }
    else
    {
        gl20_set_digitalkey_confifg(prot.digitalkey_conf);
    }

    if(param_get_by_id_string(PARA_CFG_GL20_WRT_SK,prot.eskcode,sizeof(prot.eskcode)))
    {
        INIT_WARN("Fail to get eskcode");
        ret = -1;
    }

    if(param_get_by_id_u8(PARA_CFG_FACTORY_MODEL,&gl20.state.factory_mode))
    {
        INIT_WARN("Fail to get factory_mode");
        ret = -1;
    }

    INIT_INFO("get factory_mode :%u",gl20.state.factory_mode);
    if(param_get_by_id_u8(PARAM_ID_NET_SMS_WAKEUP,&gl20.state.sms_wakeup))
    {
        INIT_WARN("Fail to get sms_wakeup");
        ret = -1;
    }
    INIT_INFO("get sms_wakeup:%u",gl20.state.sms_wakeup);

	gl20.state.emmc_status = emmc_st();
    INIT_INFO("get emmc_status:%u",gl20.state.emmc_status);

    if(param_get_by_id_string(PARA_CFG_DID_ECU_HW_VER,gl20.state.hw_version,sizeof(gl20.state.hw_version)))
    {
        INIT_WARN("Fail to get ECU_HW_VER");
        ret = -1;
    }

    INFOR("gl20 hw_version:%s",gl20.state.sw_version);

    if(param_get_by_id_string(PARA_CFG_DID_ECU_SW_VER,gl20.state.sw_version,sizeof(gl20.state.sw_version)))
    {
        INIT_WARN("Fail to get ECU_SW_VER");
        ret = -1;
    }

    INFOR("gl20 sw_version:%s",gl20.state.sw_version);

    if(param_get_by_id_string(PARA_CFG_SN, prot.sn, sizeof(prot.sn) - 1))
    {
        INIT_WARN("Fail to get sn");
        ret = -1;
    }

    if(param_get_by_id_string(PARA_CFG_PART_NUMBER, prot.part_number, sizeof(prot.part_number) - 1))
    {
        INIT_WARN("Fail to get part_number");
        ret = -1;
    }


    return ret;
}

void default_gl20_init(void)
{
    strcpy(prot.vin,"INTESTTESTG300001");
    //strcpy(prot.apn,"zwjlsc03.clfu.njm2mapn");
    //strcpy(prot.password,"Geely2019");
    //strcpy(prot.user,"geely");
    //strcpy(prot.url,"mqtt://gcvtsp-mqtt-nopki.test.geely.com:40003");
    strcpy(prot.url,"gcvtsp-mqtt-nopki.geely.com");
    prot.port = 40003;
    strcpy(prot.user,"geely");
    strcpy(prot.password,"Geely@$2019");
    gl20.state.active_flag = 0;
    //strcpy(prot.vin,"INTESTTESTT3R2001");
    strcpy(prot.barcode,"000000009900078007270062M7K999");
    gl20.state.timeout = 10000;
    gl20_get_oemsn_from_barcode();
}

static int init_GL20(void)
{
    int ret = 0;
    PM_STRUCT info;
    unsigned int len = 0;
    INIT_INFO("This is GL20 module init...");
	signal(SIGPIPE, SIG_IGN);
    paramcb_resigster((paramcb_t *)PARAMCB_NODE(gl20par),1);
    param_register_client();
    
    ret |= moduleModemNetDial_register_client("ModuleModemNM_Client_GL20");

    ret |= moduleGNSS_register_client("ModuleGNSS_Client_GL20");

    ret |= moduleUpgrade_register_client("moduleUpgrade_Client_GL20");
    ret |= moduleUpgrade_UpgradeChange_subscribe(moduleUpgrade_state_subscribe_gl20_callback);
    ret |= modulePM_register_client("ModulePM_register_GL20");
    ret |= modulePM_Pm_state_subscribe(modulePM_Pm_state_subscribe_cb_func);
    INIT_INFO("This is GL20 module init..3.");

    /* data mutex init */
    ret |= pthread_mutex_init(&gl20_st_mtx, NULL); 
    ret |= pthread_mutex_init(&gl20_queue_mtx, NULL);

    init_gl20_para();
    ret |= gl20_data_init();
    ret |= init_extendData();
    // ret |= gl20_remote_diag_init();
    ret |= gl20_carlock_init();
    ret |= gl20_pki_init();
    ret |= gl20_svt_data_init();
    ret |= gl20_selfdiag_data_init();
    ret |= rmtctl_data_init();
     #if PACK_IDPS_FUNC_EN 
    ret |= gl20_idps_data_init();
    #endif

    //sync pm status
    memset(&info, 0, sizeof(PM_STRUCT));
    len = sizeof(PM_STRUCT);
    modulePM_get_pm_state_call((uint8_t *)&info, &len);
    pm_pmst = info.sleep_mode;
    
    return ret;
}
DECLARE_INIT(GL20);

int get_factory_mode(void)
{
    return gl20.state.factory_mode;
}
/* set suspend shell CMD */

static int
shcmd_gl20_suspend_set(unsigned argc, const char **argv)
{
     uint16_t setval;
     sh_print("set gl20_suspend cmd\n");
     if (argc != 1)
     {
         sh_leave(-1, " argument number (%u) fail\n",argc);
     }
     
     if (sscanf(argv[0], "%hu", &setval) != 1)
     {
         sh_leave(-2, "Invalid argument '%s'\n", argv[0]);
     }
     gl20.state.gl20_suspend =(uint8_t)setval;
     sh_print("gl20_suspend = %u\n",gl20.state.gl20_suspend);
     sh_leave(0);
}
DECLARE_SHCMD(gl20_suspend_set,
        "set suspend",
        "Usage:suspend\n"
        "<gl20 suspend\n");
extern void inst_log_level_set(unsigned level);
/* set suspend shell CMD */

static int
shcmd_gl20_mqtt_dbg(unsigned argc, const char **argv)
{
     sh_print("mqtt_dbg cmd\n");
     inst_log_level_set(LOGLV_DEBUG);
     sh_leave(0);
}
DECLARE_SHCMD(gl20_mqtt_dbg,
        "set suspend",
        "Usage:suspend\n"
        "<gl20 suspend\n");

/* set vin shell CMD */		
#if GL20_NSLOOKUP_EN
static nslookup_stat_t nslookup_st_test;
static int shcmd_tspnslookup(unsigned argc, const char** argv)
{
    if (argc != 1) {
        sh_leave(-1, "Invaild param\n");
    }

    memset((void *)&nslookup_st_test, 0x0, sizeof(nslookup_st_test));
    strcpy(nslookup_st_test.url,argv[0]);
    gl20_url_nslookup(GL20_APN_CHN, &nslookup_st_test.state,nslookup_st_test.url, FID_NSLOOKUP_TEST, 20000,&nslookup_st_test);
    sh_leave(0, 0);
}
DECLARE_SHCMD(tspnslookup, "TSP URL nslookup", "used: url <exe:www.baidu.com>");

#endif

static int shcmd_tspnslookup(unsigned argc, const char** argv)
{
    unsigned apn_ch1 =0;
    if (argc > 2) {
        sh_leave(-1, "Invaild param\n");
    }
    char IP[256] = {0};
    if(argc == 2)
    {
        if (sscanf(argv[1], "%u", &apn_ch1) != 1)
        {
            sh_print(" error: \"%s\" is a invalid apn_ch1\r\n", argv[1]);
            return -1;
        }
    }
    else apn_ch1 = GL20_APN_CHN;

    if(!net_GetIpAddresByURL(apn_ch1,(const char*)argv[0],IP,sizeof(IP)))
    {
         INFOR("ip:%s",  IP);
    }
    sh_leave(0, 0);
}
DECLARE_SHCMD(tspnslookup,
        "TSP URL nslookup",
        "Usage:tspnslookup\n"
        "used: url <exe:www.baidu.com>\n");


static int shcmd_otacansnd(unsigned argc, const char** argv)
{
    INFOR("ota can send");
    unsigned p = strtoul(argv[0], NULL, 10);
    unsigned d = strtoul(argv[1], NULL, 16);
    unsigned c = strtoul(argv[2], NULL, 10);
    unsigned char m[8] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07};
    INFOR("port: %u, id: %X, c: %u, size: %u", p, d, c, sizeof(m));
    int ret = 0, retv = 0;
    ret = xpc_call("ota_can_send", &retv, "%u%u%u%*p%u", p, d, c, sizeof(m), m, sizeof(m));
    if (ret || retv) {
        ERROR("ret = %d, retv = %d", ret, retv);
    }
    
    sh_leave(0);
}
DECLARE_SHCMD(otacansnd,
    "",
    ""
    "");

static int shcmd_tts(unsigned argc, const char** argv)
{
    if (argc != 3) sh_leave(-1, "invaild param\n");
    unsigned char mesg[8] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    mesg[7] = strtoul(argv[2], NULL, 16);
    mpu_can_bc_msg_t msg;
    msg.cycle = 0;
    msg.pdu.port = strtoul(argv[0], NULL, 10);
    msg.pdu.msid = strtoul(argv[1], NULL, 16);
    msg.pdu.size = 8;
    memcpy(msg.pdu.da08, mesg, sizeof(mesg));
    msg.pdu.edl = 1;
    msg.fast_reption = 1;
    msg.fast_cycle = 50;
    msg.send_type = MSG_SENDTYPE_EVENT;
    int ret, retv;
    ret = xpc_call("CAN_SEND_MSG", &retv, "%u%*p%u", BC_MSG_REG_MSG, sizeof(msg), &msg, sizeof(msg));
    INFOR("ret = %d, retv = %d", ret, retv);
    sh_leave(0);
}
DECLARE_SHCMD(tts,
    "",
    ""
    "");


