#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "shell.h"
#include "init.h"
#include "param.h"
#include "systime.h"
#include "rtc.h"
#include "can.h"
#include "dbc.h"
#include "xpc.h"
#include <pthread.h>
#include "gl20_pb_codec.h"
#include "gl20_data.h"
#include "gl20_ConfigCode.h"
#include "ble_key.h"
#include "commonapi/ModuleUpgradeClientImpl.h"



#define GL20_DIGITAL_KEY_INTV      (1000 * 5) //5s
#define GL20_DIGITAL_KEY_RPTTIMES  (3)        //3次


static  MainParam Digital_key_MainParam = MainParam_init_default;
static VehicleParam Digital_key_VehicleParam = VehicleParam_init_zero;

static int canact = 0;
static uint8_t cmdtype = 0;
static DIGITAL_KEY_CONFIG  blekey_config = {0};
static BLE_DIGITAL_INFO      sdk_digital_key = {0};
static DIGITAL_KEY_RPT_INFO  digital_key_rpt = {0};
static char blekey_buf[Digital_Key_MAX_LEN] = {0};


/*digital_key_config*/
#define GL20_DIGITAL_KEY_CONF_CAN_PORT     0
#define GL20_DIGITAL_KEY_CONF_CAN_MSGID    0x39F
static int gl20_digitalkey_conf_can_cb(canpdu_t *pdu);


void gl20_set_digitalkey_confifg(uint8_t config)
{
    blekey_config.data = config;
} 

uint8_t gl20_get_digitalkey_leftlock(void)
{
    return  blekey_config.leftLock;
} 

uint8_t gl20_get_digitalkey_proxUnlock(void)
{
     return  blekey_config.proximityUnlock;
} 



void gl20_set_digitalkey_rpt_reset(void)
{
    if(digital_key_rpt.rptticks > GL20_DIGITAL_KEY_RPTTIMES)
    {
        digital_key_rpt.rptticks = 0;
        ERROR( "DIGITAL_KEY report has tree times");
    }
} 


void *gl20_digital_key_res(void *arg)
{
    int retv = 0;
    //unsigned code = 1;
    char data[520];
    int ret = 0;
    memset(data,0,sizeof(data));

    GenData_OutParam out_data;
    
    ret = xpc_call("ble_get_result", &retv, "%*po%u",(unsigned)sizeof(data),(void *)data,(unsigned)sizeof(data));
    
    if(ret || retv)
    {
        ERROR("ble_get_result :%d ,retv = %d\n", ret, retv);
        return 0;
    }
    memset((void *)&out_data,0x0, sizeof(out_data));
    memcpy((void *)&out_data, data, sizeof(out_data));
    IDUMP("data: ",data, sizeof(data)) ;

    if(out_data.result)
    {
       ERROR("result = %08x, cmd = %d", out_data.result, out_data.cmd) ;
    }

    if(out_data.cmd == SDK_Iwall_GenReqFillingData)
    {
          cmdtype = SDK_CMD_REMOTECAN;    /*标识灌装业务*/
    } 

    if(out_data.cmd == SDK_Iwall_RptTspData || out_data.cmd == SDK_Iwall_GenReqFillingData)  /*数据上报*/
    {
       if(!out_data.result)
       {
           INFOR("outdatalen = % d", out_data.outdatalen) ;
           IDUMP("BLE_KEY data: ",out_data.outdata, out_data.outdatalen) ;
           memset((void*)&sdk_digital_key, 0x0,sizeof(sdk_digital_key)); 
           sdk_digital_key.outdatalen = out_data.outdatalen;
           memcpy(sdk_digital_key.outdata,out_data.outdata,out_data.outdatalen);
           memset((void*)&digital_key_rpt, 0x0, sizeof(digital_key_rpt));
           digital_key_rpt.datflag = 1;
           digital_key_rpt.rptticks = 0;
       }
    }
    else if(out_data.cmd == SDK_Iwall_ParseTspData) /*结果上报*/
    {
       if(cmdtype == SDK_CMD_REMOTECAN)
       {
           cmdtype = 0;              
           sdk_digital_key.outdatalen = 0;     //清除灌装数据标识、数据
           if(!out_data.result)
           {
               INFOR("灌装成功：result = %08x", out_data.result) ;
               gl20_notification_save_realtm(VehicleParam_Notification_Reason_DIGITAL_KEY_FILLING_SUCCESS,0);
           }
           else 
           {
               ERROR("灌装失败：result = %08x", out_data.result) ;
               gl20_notification_save_realtm(VehicleParam_Notification_Reason_DIGITAL_KEY_FILLING_FAIL,0);
           }
           return 0;
       }
       else 
       {
           if(out_data.result)   //错误码填充上报
           {
                memset((void*)&digital_key_rpt, 0x0, sizeof(digital_key_rpt));
                memset((void*)&sdk_digital_key, 0x0, sizeof(sdk_digital_key));
                digital_key_rpt.errflag = 1;
                digital_key_rpt.errorcode = out_data.result;
                ERROR("error_code = %08x", out_data.result) ;
          }
       }
    }
    return 0;
}

   

/* ------------------CAN callback------------------- */
static void
cancb_gl20_digital_key_can(unsigned event, long arg1, long arg2)
{
    static int val = 0;
    if (event == CANEV_DATA)
    {
        canpdu_t *pdu = CAN_ARGV_PDU(arg1);
        for(int i = 0; i < arg2; i++, pdu = CAN_NEXT_PDU(pdu)){
            gl20_digitalkey_conf_can_cb(pdu);
        }

    }
    else if (event == CANEV_ACTIVE)
    {
        canact = 1;
        //INFOR("CAN is active");
    }
    else if (event == CANEV_DEACTIVE)
    {
        canact = 0;
        //ERROR("CAN is deactive");
    }
    else if(event == CANEV_TAG)
    {   
        if(!arg2)return;
        canpdu_t *pdu = CAN_ARGV_PDU(arg2);
        if(pdu->msid == 0xFFFFFFFF)
        {
            if(val != pdu->da08[12])
            {
                 val = pdu->da08[12];
                 if(pdu->da08[12] >= SDK_Iwall_RptTspData && pdu->da08[12] <= SDK_Iwall_GenReqFillingData)
                 {
                    IDUMP("recv data: ",pdu->da08,pdu->size) ;
                    ERROR("recv data RESULT:%d ",pdu->da08[12]) ;
                    XPCCALL_Thread_Create(gl20_digital_key_res);
                 }
             }
        }
        //do nothing
    }
    return;
}
DECLARE_CANCB(gl20_digital_key_can);

static int gl20_digital_key_response_set(VehicleParam_Response *des, uint32_t errorcode)
{
    int i;
    VehicleParam_Response *pobj = des;

    char errmsg[32] = {0};

    const char response_key[][16] =
    {
       "messageCode",
       "messageDesc"
    };

    if (pobj)
    {
        pobj->result = VehicleParam_Result_FAILURE;

        pobj->parameters = (VehicleParam_Parameter*) calloc(2, sizeof(VehicleParam_Parameter));
        
        if (pobj->parameters == NULL)
		{
		    ERROR("malloc parameters failed");
		    return -1;
		}
        memset(pobj->parameters, 0, 2 * sizeof(VehicleParam_Parameter));
   
        for (i = 0, pobj->parameters_count = 0; i < 2;  i++)
		{
		    pobj->parameters_count++;
            if(&pobj->parameters[i] == NULL)
            {
                ERROR("malloc parameters failed");
                return -1;
            }
            if(gl20_string_op_set(&pobj->parameters[i].key,response_key[i],strlen(response_key[i])))
            {
                ERROR("digital_key_response key set error");
                return -1;
            }

            if(i == 0)
            {
                snprintf(errmsg,sizeof(errmsg), "%08x", errorcode);
                if(gl20_string_op_set(&pobj->parameters[i].stringVal,errmsg,strlen(errmsg)))
                {
                    ERROR("digital_key_response stringVal set error");
                    return -1;
                }
                INFOR("key = %s,errmsg = %s",pobj->parameters[i].key,pobj->parameters[i].stringVal);
            }
		}

    }   
    return 0;
}



static int gl20_digital_key_CommandParam_set(VehicleParam_CommandParam *des,VehicleParam_Parameter *veh_Parameter)
{  
    VehicleParam_CommandParam *pobj = des;
    uint32_t errorcode = 0;

    if (pobj)
    {
        if (gl20_VehicleParam_CommandParam_set(pobj,
            VehicleParam_ServiceId_DIGITAL_KEY,
            VehicleParam_CommandType_REQUEST_DATA,
            0))
        {
            ERROR("gl20 digital_key CommandParam set error");
            return -1;
        }

        if(digital_key_rpt.datflag)
        {
            pobj->has_ackRequired = 1;    
            pobj->ackRequired = true;  
        }
        else if(digital_key_rpt.errflag)
        {  
            errorcode = digital_key_rpt.errorcode;
            memset((void*)&digital_key_rpt ,0x0 ,sizeof(digital_key_rpt));
            if(gl20_digital_key_response_set(&pobj->response, errorcode))
            {
                ERROR("gl20 digital_key response set error");
                return -1;
            }
            pobj->has_response = 1; 
        }

    }   
    return 0;
}


/*digital_key data*/
static int gl20_digital_key_VehicleParam_set(pb_bytes_array_t **des)
{
    pb_bytes_array_t *pobj = NULL;

    if(digital_key_rpt.datflag)
    {
        if(!sdk_digital_key.outdatalen)
        {
             ERROR("sdk_digital_key len is 0");
             return -1;
        }

        //IDUMP("digital_key: ",sdk_digital_key.outdata,sdk_digital_key.outdatalen) ;
        pobj = malloc(PB_BYTES_ARRAY_T_ALLOCSIZE(sdk_digital_key.outdatalen));

    	if (pobj )
    	{
           pobj->size = sdk_digital_key.outdatalen;
           memcpy(pobj->bytes, sdk_digital_key.outdata, pobj->size);
           *des = pobj;
        }
    }
	return 0;
}

static int gl20_digital_key_data_release(VehicleParam  *Vehicle_msg)
{
    VehicleParam_Response  *response = NULL;
    VehicleParam_Parameter *parameter = NULL;
    int i = 0;
    
    if(!Vehicle_msg) 
    {
        return -1;
    }
  
    if(Vehicle_msg->digitalKey)
    {
        free(Vehicle_msg->digitalKey);   //释放内存空间
        Vehicle_msg->digitalKey = NULL;
        INFOR("free digitalKey");
    }
    
    response = &Vehicle_msg->commandParam.response;
    if(response->parameters)
    {
        for(i = 0 ;i < response->parameters_count; i++)
        {
           parameter = &response->parameters[i];
           if(parameter->key)  free(parameter->key);
           if(parameter->stringVal)  free(parameter->stringVal);
        }
        free(response->parameters);       //释放内存空间
        INFOR("free parameters");
    }
    return 0;  
}

static int gl20_digital_key_data_set(VehicleParam *p_msg_VehicleParam, uint8_t *buf_veh, uint16_t buf_len)
{
    int ret = 0;
    VehicleParam_Parameter vhe_Parameter;

	if (p_msg_VehicleParam)
    {
        memset(p_msg_VehicleParam,0,sizeof(VehicleParam));
        
        /* commandParam */
        if (gl20_digital_key_CommandParam_set(&p_msg_VehicleParam->commandParam, &vhe_Parameter))
        {
            ERROR("geelypb digital_key_CommandParam set error");
            ret =  -1;
            goto exit;
        }
        
        /*digital_key data*/
        if(gl20_digital_key_VehicleParam_set(&p_msg_VehicleParam->digitalKey))
        {
            ERROR("geelypb digital_key_VehicleParam set error");
            ret =  -1;
            goto exit;
        }
        
         /* TransmitData 结构打包 */
        ret = gl20_pb_encode_vehicleparam(buf_veh,buf_len,p_msg_VehicleParam);
	}
    
exit:
    gl20_digital_key_data_release(p_msg_VehicleParam);
    return ret;	
}


int gl20_digital_key_set_pack(gl20_t *gl20)
{
    uint16_t len;
    MainParam *p_msg_MainParam = &Digital_key_MainParam;
    memset(p_msg_MainParam,0,sizeof(MainParam));

    gl20_data_get_sequenceId(gl20->msg.sequenceId, sizeof(gl20->msg.sequenceId));
    gl20_pb_set_mainparam_basic(VehicleParamT,gl20->msg.sequenceId, p_msg_MainParam);
    gl20_pb_set_mainparam_oem(p_msg_MainParam);

    if (gl20_digital_key_data_set(&Digital_key_VehicleParam,gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh)))
    {        
        ERROR("gl20 digital_key_data set error");
        return -1;
    }

        /*Main打包*/
    len = sizeof(gl20->msg.buf_main);
    
    if(gl20_pb_encode(gl20->msg.buf_veh, gl20->msg.buf_main, &len,p_msg_MainParam)){
        ERROR("main encode error");
        return -1;
    }

    return len;
    
}



/*
防止 TBOX-》 TSP 上传失败约定:
TBOX 连续失败三次后，下次上电
继续重传； TBOX 超时失败时间为 5s
*/
int gl20_digital_key_data_report(gl20_t *gl20)
{
    char pubtopic[200] = {0};
    unsigned time, msec;
    int res;

    if(digital_key_rpt.rptflag == 0)
    {
         return 0;
    }

    if(digital_key_rpt.rptticks >= GL20_DIGITAL_KEY_RPTTIMES)
    {
         return 0;
    }

    if (digital_key_rpt.rpttimes == 0 || time_ms64() - digital_key_rpt.rpttimes > GL20_DIGITAL_KEY_INTV)
    {
        strcpy(pubtopic, "mqtt/server/topic/digital_key");
        
        res = gl20_digital_key_set_pack(gl20);
        if (res  < 0)
        {
            ERROR("gl20 digital_key set pack error");
            return 1;
        }

        rtc_gettime(&time, &msec);
        INFOR("gl20 digital_key report time : %04u-%02u-%02u  %02u:%02u:%02u", \
                                                  RTC_YEAR(time)+2000, \
                                                  RTC_MON(time), \
                                                  RTC_DAY(time), \
                                                  RTC_HOUR(time), \
                                                  RTC_MIN(time), \
                                                  RTC_SEC(time));
        DEBUG("Mqtt_Publish Len: (%d)",res);
    	DDUMP( "DIGITAL_KEY>>>>>>>>>>>>>up>>>>>>>>>>>>>>>",gl20->msg.buf_main,res);
        DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
        gl20->state.seq = gl20_get_packid();
        /*mqtt发布*/
        res = gl20_Mqtt_Publish( pubtopic,gl20->msg.buf_main, res, 1,gl20->state.seq);
        if (res == 0)
        {
            gl20->state.wait = VehicleParam_ServiceId_DIGITAL_KEY;
            gl20->state.waittime =  time_ms64();
            digital_key_rpt.rpttimes =  time_ms64();
            if(digital_key_rpt.datflag)
            {
                digital_key_rpt.rptticks++;
            }
            DEBUG( "DIGITAL_KEY report socket send sucess");
        }
        else
        {
            ERROR( "socket send error, reset protocol");
            return -1;
        }
    }

    return 0;
}



static int gl20_digital_key_ack_set_pack(MainParam *p_msg_MainParam, gl20_t *gl20)
{

    uint16_t len;

    gl20_pb_set_mainparam_basic(VehicleParamT,gl20->msg.sequenceId, p_msg_MainParam);

    VehicleParam *vehiclepobj = &gl20->msg.msg_VehicleParam;

    memset(vehiclepobj, 0, sizeof(VehicleParam));

    /* commandParam */
    if (gl20_VehicleParam_CommandParam_set(&vehiclepobj->commandParam,
        VehicleParam_ServiceId_DIGITAL_KEY,
        VehicleParam_CommandType_REQUEST_DATA,
        VehicleParam_Result_ACK))
    {
        ERROR("gl20 digital_key ack error");
        return -1;
    }

     /* basicParam */
    vehiclepobj->basicParam.vehicleType = VehicleParam_VehicleType_COMMERCIAL_CAR;
    vehiclepobj->basicParam.IsEV = 1;
    vehiclepobj->has_basicParam = 1;

    if(gl20_pb_encode_vehicleparam(gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh),vehiclepobj))
    {
        ERROR("gl20 digital_key_upgrade encode_vehicleparam error");
        return -1;
    }

    /*Main打包*/
    len = sizeof(gl20->msg.buf_main);
    
    if(gl20_pb_encode( gl20->msg.buf_veh, gl20->msg.buf_main, &len,p_msg_MainParam)){
        ERROR("main encode error");
        return -1;
    }

    return len;

}


int gl20_digital_key_ack(gl20_t *gl20)
 {
     char pubtopic[200];
     int res = 0;
     unsigned time, msec;

     MainParam *p_msg_MainParam = &gl20->msg.msg_MainParam_rec; //接收信息
     MainParam *msg_MainParam = &gl20->msg.msg_MainParam;

     memset(gl20->msg.sequenceId, 0, sizeof(gl20->msg.sequenceId));
     strcpy(gl20->msg.sequenceId, p_msg_MainParam->sequenceId);
     
     gl20->msg.timestamp = p_msg_MainParam->timestamp;

     strcpy(pubtopic, "mqtt/server/topic/digital_key");
     res = gl20_digital_key_ack_set_pack(msg_MainParam, gl20);
     if(res < 0)
     {
         ERROR("gl20 digital_key_ack error");
         return 1;
     }
     
     rtc_gettime(&time, &msec);
     DEBUG("glpb digital_key_ack time : %04u-%02u-%02u  %02u:%02u:%02u", \
                                               RTC_YEAR(time) + 2000, \
                                               RTC_MON(time), \
                                               RTC_DAY(time), \
                                               RTC_HOUR(time), \
                                               RTC_MIN(time), \
                                               RTC_SEC(time));

 //  if (datAckStat == DAT_ACK)
     {      
         DDUMP( "GL20 digital_key ack>>>>>>>>>>>>>up>>>>>>>>>>>>>>>",gl20->msg.buf_main,res);
         DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
         gl20->state.seq = gl20_get_packid();
         /*mqtt发布*/
         res = gl20_Mqtt_Publish( pubtopic,gl20->msg.buf_main, res, 1,gl20->state.seq);
         if (res == 0)
         {
             gl20->state.wait = VehicleParam_ServiceId_DIGITAL_KEY;
             gl20->state.waittime = time_ms64();
             DEBUG( "digital_key_ack send sucess");
         }
         else
         {
             ERROR( "socket send error, reset protocol");
         }
     }
    
     return res;
 }

static int digital_key_send_handle(uint8_t *dat, uint16_t len)
{
   int retv = 0;
   unsigned code = 0;

   code = MPU_CMD_BLESDK;

   IDUMP("data: ",dat, len) ;
   
   errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, len, (void*)dat, len);

   if(errno || retv)
   {
      ERROR("xpc_call digital_key_send = %d : error :%d,retv = %d\n",code, errno, retv);
      return -1;
   }
   
   //IDUMP("digital_key: ",dat, len) ;

   INFOR("xpc_call digital_key_send ok, cmd = %d, error :%d,retv = %d\n",code, errno, retv);

   return 0;

}

static int gl20_digital_key_upgrade(VehicleParam *msg_vehicleparam)
{
    int len = 0;
    if(!msg_vehicleparam->digitalKey)
    { 
        ERROR("gl20 msg_vehicleparam->digitalKey is NULL");
        return -1;
    }

    st_BLESDK_Command_Type ble_key; 

    memset((void*)&ble_key, 0x0,sizeof(ble_key));

    pb_bytes_array_t *digitalKey = msg_vehicleparam->digitalKey;

    DEBUG("receive digital_key size = %d",digitalKey->size);
    IDUMP("digital_key: ",digitalKey->bytes,digitalKey->size) ;

    memset(blekey_buf,0x0,sizeof(blekey_buf));
    len = digitalKey->size;
    
    snprintf(blekey_buf,Digital_Key_MAX_LEN,"%s",digitalKey->bytes);

    DEBUG("blekey_buf = %s",blekey_buf);

    strncpy((char*)ble_key.buf,blekey_buf,Digital_Key_MAX_LEN);
    ble_key.cmd = SDK_CMD_TSP_RESPONSE_DATA;
    ble_key.buflen = len;
    
    len = sizeof(ble_key);
    digital_key_send_handle((uint8_t*)&ble_key,len);

    return 0;
    
}



static int gl20_digital_key_http_response(VehicleParam *msg_vehicleparam)
{
    int len = 0;

    if(!msg_vehicleparam->digitalKey)
    { 
        ERROR("gl20 msg_vehicleparam->digitalKey is NULL");
        return -1;
    }

    pb_bytes_array_t *recv_digitalKey = msg_vehicleparam->digitalKey;
    len = recv_digitalKey->size;
    DEBUG("receive http_data len = %d",len);
    IDUMP("rcv http_data: ",recv_digitalKey->bytes,len) ;

    if(!len || len > Digital_Key_MAX_LEN )
    {
        ERROR("len is error ");
        return -1;
    }

    st_BLESDK_Command_Type ble_key; 
    memset((void*)&ble_key, 0x0,sizeof(ble_key));
    memcpy(ble_key.buf,recv_digitalKey->bytes, len);
    ble_key.cmd = SDK_CMD_TSP_RESPONSE_DATA;
    ble_key.buflen = len;

    len = sizeof(ble_key);
    digital_key_send_handle((uint8_t*)&ble_key,len);
    return 0;
    
}


static void gl20_digital_key_failure(VehicleParam_CommandParam *CommandParam)
{
      int i = 0;
      VehicleParam_Response *Response = &CommandParam->response;
      VehicleParam_Parameter *Parameter = NULL;

      if(!Response->parameters_count)
      {
          ERROR("no parameter");
          return ;
      }

      for(i = 0; i < Response->parameters_count; i++)
      {
          Parameter = &Response->parameters[i];

          if(strcmp(Parameter->key,"messageCode") == 0)
          {
             ERROR("errorcode = %s",Parameter->stringVal);
          }
          else if(strcmp(Parameter->key,"messageDesc") == 0)
          {
             ERROR("DESC = %s",Parameter->stringVal);
          }
      }
       
}


int gl20_digital_key_generate(int32_t intval, char *stringval, int boolval)
{
    //DEBUG("stringval = %s",stringval);
    st_BLESDK_Command_Type blecmd; 
    memset((void*)&blecmd, 0x0,sizeof(blecmd));
    blecmd.cmd = SDK_CMD_REMOTECAN;
    blecmd.buflen = 0;
    digital_key_send_handle((uint8_t*)&blecmd,sizeof(blecmd));
    return 0;
    
}

int get_digital_key_status(unsigned char *val, unsigned int *len)
{
    /*
    0：灌装成功（密钥生成成功）
    1：灌装成功（密钥生成失败）
    2：灌装失败 
    3：未灌装）
    */
    DEBUG("digital_key_status");
    st_BLESDK_Command_Type blecmd; 
    memset((void*)&blecmd, 0x0,sizeof(blecmd));
    blecmd.cmd = SDK_CMD_GETCANSTS;
    blecmd.buflen = 0;
    unsigned code = 0;
    int retv = 0;
    int cmdlen = 0;
    
    code = MPU_CMD_BLESDK;
    cmdlen = sizeof(blecmd);
    errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, cmdlen, (void*)&blecmd, cmdlen);
    
    if(errno || retv)
    {
       ERROR("xpc_call digital_key_send = %d : error :%d,retv = %d\n",code, errno, retv);
    }

    *len = sizeof(retv);
    memcpy(val, (void*)&retv, *len);
   
    INFOR("xpc_call digital_key_status : %d\n",retv);
    return 0;
}


int gl20_digital_key_replace(int32_t intval, char *stringval, int boolval)
{
    st_BLESDK_Command_Type blecmd; 
    memset((void*)&blecmd, 0x0,sizeof(blecmd));
    blecmd.cmd = SDK_CMD_SALECHANGEPART;
    blecmd.buflen = 0;
    unsigned code = 0;
    int retv = 0;
    int cmdlen = 0;
    
    code = MPU_CMD_BLESDK;
    cmdlen = sizeof(blecmd);
    errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, cmdlen, (void*)&blecmd, cmdlen);
    
    if(errno || retv)
    {
       ERROR("xpc_call digital_key_replace = %d : error :%d,retv = %d\n",code, errno, retv);
    }

    INFOR("xpc_call digital_key_replace, cmd = %d, retv = %d\n",code, retv);
    return 0;
}




int gl20_digital_key_rec_handle(gl20_t *gl20)
{
    MainParam *msg_mainparam = &gl20->msg.msg_MainParam_rec;
    VehicleParam *msg_vehicleparam = &gl20->msg.msg_VehicleParam_rec;

    if(!msg_mainparam || !msg_vehicleparam)
    {
        ERROR("gl20 digital_key msg_mainparam  or msg_vehicle is NULL");
        return -1;
    }

    VehicleParam_CommandParam *commandparam = &msg_vehicleparam->commandParam;;
    VehicleParam_ServiceId  ServiceId = commandparam->serviceId;
    VehicleParam_CommandType CommandType = commandparam->commandType;
    VehicleParam_Result Result = commandparam->response.result;

    DEBUG("receive digital_key msggage, sequenceid= %s",msg_mainparam->sequenceId);
    DEBUG("receive digital_key msggage,ServiceId = %d, CommandType= %d,Result = %d",ServiceId,CommandType,Result);

    if(ServiceId == VehicleParam_ServiceId_DIGITAL_KEY)
    {
        if(commandparam->ackRequired)
        {  
             DEBUG("GL20 received DIGITAL_KEY update\r\n"); 
             gl20_digital_key_ack(gl20);
             gl20_digital_key_upgrade(msg_vehicleparam);
        }
        else if(Result == VehicleParam_Result_ACK)
        {
             DEBUG("GL20 received DIGITAL_KEY ACK\r\n"); 
             digital_key_rpt.rptflag = 0;
             digital_key_rpt.rptticks = 0;
             sdk_digital_key.outdatalen = 0;
        }
        else if(Result == VehicleParam_Result_SUCCESS)
        {
             DEBUG("GL20 received DIGITAL_KEY SUCCESS\r\n"); 
             gl20_digital_key_http_response(msg_vehicleparam);
        }
        else if(Result == VehicleParam_Result_FAILURE)
        {
             DEBUG("GL20 received DIGITAL_KEY FAILURE\r\n"); 
             digital_key_rpt.rptflag = 0;
             gl20_digital_key_failure(commandparam);
        }
    }
    return 0;
    
}




static int gl20_digital_key_upgrade_test(void)
{
    int len = 0;

    st_BLESDK_Command_Type ble_key; 

    memset((void*)&ble_key, 0x0,sizeof(ble_key));

    char blekey[] = {"eyJwdXNoQ29udGVudCI6ImV5SnRaWE56WVdkbFNXUWlPaUl5TURJek1EZ3lNakV3TlRnd05EVTFORFEzT1Rnek55SXNJbU52YlcxaGJtUlVlWEJsSWpveUxDSjBhVzFsYzNSaGJYQWlPaUl5TURJekxUQTRMVEl5SURFd09qVTRPakEwSWl3aWRtbHVJam9pU1U1VVJWTlVWRVZUVkVjek1EQXdNREVpTENKa2EwbGtJam9pTkRkalpUUm1PRFkxT1RZeVpHVmpZamxtWVdKbE9HVTFNVFptTmpOaE9EWWlMQ0psZUhCcGNtVlVhVzFsSWpvaU1qQXlNeTB3TmkweU5TQXhOem93TWpvd01DSjkiLCJzaWduYXR1cmVBbGciOiJIbWFjU0hBMjU2Iiwic2lnbmF0dXJlVmFsdWUiOiJoSlZ6cTVQdURlc3k0ZHVvRXJHTGx2RUY4VXdSQ2FoOCsrYUJUemJJMndrPSJ9"};
        
    len = strlen(blekey);
    sh_print("len = %d, blekey = %s\r\n",len,blekey); 
    strncpy((char*)ble_key.buf,blekey,Digital_Key_MAX_LEN);
    ble_key.cmd = SDK_CMD_TSP_RESPONSE_DATA;
    ble_key.buflen = len;
    
    len = sizeof(ble_key);
    digital_key_send_handle((uint8_t*)&ble_key,len);

    return 0;
    
}



//同步远离落锁left_lock
uint8_t Synchronize_left_lock_mcu(void )
{
     if(blekey_config.leftlock_sync_ok)
     {
        return 0;
     }
     
     st_BLESDK_Command_Type blecmd; 
     memset(&blecmd, 0x0,sizeof(blecmd));
     blecmd.cmd = SDK_CMD_BLE_DOORLCOK_CFG;
     blecmd.buflen = 1;
     blecmd.buf[0] = blekey_config.leftLock;
     unsigned code = 0;
     int retv = 0;
     int cmdlen = 0;
     
     code = MPU_CMD_BLESDK;
     cmdlen = sizeof(blecmd);
     errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, cmdlen, (void*)&blecmd, cmdlen);
     
     if(errno || retv)
     {
        ERROR("xpc_call left_lock = %d : error :%d,retv = %d\n",code, errno, retv);
        return 0;
     }
     
     blekey_config.leftlock_sync_ok = 1;
     
     INFOR("xpc_call left_lock, cmd = %d, retv = %d\n",code, retv);
     INFOR("sync left_lock OK\n");

     return 0;
} 


//同步靠近解锁 proximity_unlock
uint8_t Synchronize_proximity_unlock_mcu(void )
{
     unsigned code = 0;
     int retv = 0;
     int cmdlen = 0;

     if(blekey_config.proxiunlock_sync_ok)
     {
        return 0;
     }
     
     st_BLESDK_Command_Type blecmd; 
     memset(&blecmd, 0x0,sizeof(blecmd));
     blecmd.cmd = SDK_CMD_BLE_DOORUNLCOK_CFG;
     blecmd.buflen = 1;
     blecmd.buf[0] = blekey_config.proximityUnlock;

     code = MPU_CMD_BLESDK;
     cmdlen = sizeof(blecmd);
     errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, cmdlen, (void*)&blecmd, cmdlen);
     
     if(errno || retv)
     {
        ERROR("xpc_call dk_proximity_unlock = %d : error :%d,retv = %d\n",code, errno, retv);
        return 0;
     }
     
     blekey_config.proxiunlock_sync_ok = 1;
     
     INFOR("xpc_call dk_proximity_unlock, cmd = %d, retv = %d\n",code, retv);
     INFOR("sync proximity_unlock OK\n");
     return 0;
} 


int gl20_dk_left_lock(int32_t intval, char *stringval, int boolval)
{
    DEBUG("dk_left_lock :%d",intval);

    if(intval > 1)
    {
        ERROR( " intval value error ");
        return -1;
    }

    if(blekey_config.leftLock != intval)  //产生变化
    {
         blekey_config.leftlock_sync_ok = 0;
         blekey_config.leftLock = intval; //远离闭锁配置
         ERROR( "left_lock renew = %d",blekey_config.leftLock);
         param_set_by_id_u64(PARA_CFG_GL20_DIGITALKEY_CONF,blekey_config.data,0); //保存配置
    }

    return 0;
}

int gl20_dk_proximity_unlock(int32_t intval, char *stringval, int boolval) 
{
    DEBUG("dk_proximity_unlock :%d",intval);

    if(intval > 1)
    {
        ERROR( " intval value error ");
        return -1;
    }

    if(blekey_config.proximityUnlock != intval)  //产生变化
    {
         blekey_config.proxiunlock_sync_ok = 0;
         blekey_config.proximityUnlock = intval; //靠近解锁配置
         ERROR( "proximity_lock renew = %d",blekey_config.proximityUnlock);
         param_set_by_id_u64(PARA_CFG_GL20_DIGITALKEY_CONF,blekey_config.data,0); //保存配置
    }

    return 0;
}


static int gl20_digitalkey_conf_can_cb(canpdu_t *pdu)
{
    int ret =0;
    uint32_t msid = pdu->msid & (0x7fffffff);
    uint8_t conf_val = 0;
    uint8_t tab[] = {0x0,0x0,0x1,0x0}; /*转换值*/

    if(msid != GL20_DIGITAL_KEY_CONF_CAN_MSGID) return -1;
    if(pdu->port != GL20_DIGITAL_KEY_CONF_CAN_PORT) return -1;
    
    //INFOR("port(%d),pdu->msid(0x%x)",pdu->port,pdu->msid);

    /*离车自动落锁设置*/
    conf_val = (pdu->da08[0] >> 2) & 0x03;

    if(conf_val == ON || conf_val == OFF) 
    {
        gl20_dk_left_lock(tab[conf_val], NULL,0);
    }

    /*靠近自动解锁设置*/
    conf_val = (pdu->da08[0] >> 4) & 0x03;
    if(conf_val == ON || conf_val == OFF) 
    {
        gl20_dk_proximity_unlock(tab[conf_val], NULL,0);
    }

    return ret;
}






/* set suspend shell CMD */


static int
shcmd_digital_key_test(unsigned argc, const char **argv)
{
     sh_print("digital_key_rptflag set 1\n");
     digital_key_rpt.datflag = 1;
     sh_leave(0);
}
DECLARE_SHCMD(digital_key_test,
        "digital_key_rpt",
        "Usage:digital_key_rpt\n"
        "<gl20 digital_key_rpt\n");
/* set suspend shell CMD */


static int
shcmd_digital_key_upgrade(unsigned argc, const char **argv)
{    
     sh_print("digital_key_upgrade: %s\n",blekey_buf);
     gl20_digital_key_upgrade_test();
     sh_leave(0);
}
DECLARE_SHCMD(digital_key_upgrade,
        "digital_key_upgrade",
        "Usage:digital_key_upgrade\n"
        "<gl20 digital_key_upgrade\n");

static int 
shcmd_xpccall(unsigned argc, const char **argv)
{
    unsigned code = 0;
    uint8_t data[64];
    if (argc < 2)
    {
        sh_leave(-1, "Invalid argument '%s'", argv[1]);
    }

    if (sscanf(argv[0], "%u", &code) != 1)
    {
        sh_leave(-2, "Invalid argument '%s'", argv[1]);
    }
    memset(data,0,sizeof(data));
    sscanf(argv[1], "%hhu", data);
    IDUMP("data",data,(unsigned)sizeof(data));

    int retv;
    errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code,(unsigned)sizeof(data), data, strlen((char*)data));
    sh_print("xpc_call remote_cmd: %d\n", errno);
    if (errno)
        retv = -1;

    sh_leave(0);
}
DECLARE_SHCMD(xpccall,
    "xpccall .",
    "Usage: xpc_call argv[0]<code>,argv[1]<data>\n");




