#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
//#include "ql_api_dev.h"
//#include "ql_api_datacall.h"

#include "error.h"
#include "log.h"
#include "protocol.h"
#include "shell.h"
#include "param.h"
#include "systime.h"
#include "rtc.h"
#include "pb_encode.h"
#include "gl20_pb_codec.h"
#include "pb_decode.h"
#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include "VehInspection.pb.h"
//#include "extended_data.h"
//#include "ql_api_sim.h"
//#include "rtc.h"

#include "gl20_prot.h"


char ICCID[21];
char IMSI[16];
char MSISDN[16];
char IMEI[32];

int gl20_string_op_set(char **des, const char *buf, int len)
{
    char *pobj = (char*) malloc(len + 1);

    if (pobj)
    {
        memset(pobj,0,len + 1);
        strncpy(pobj, buf, len);
        pobj[len] = '\0';
        *des = pobj;

        return 0;
    }
    
    return -1;
}


/*
 * gl20 proto 打包
 * param:
 *      transmitData_type:传输数据类型
 *      serverID: 服务类型
 * */
int gl20_pb_set_mainparam_basic(uint8_t transmitData_type, char *sequenceId, MainParam *msg_MainParam)
{
    int64_t timestamp = 0;
    memset(msg_MainParam, 0, sizeof(MainParam));
    msg_MainParam->sequenceId = sequenceId;
	gl20_prot_t *prot = gl20_get_prot_ptr();
    msg_MainParam->vin = prot->vin;
    
    timestamp = get_timestamp_ms();
    msg_MainParam->timestamp =  timestamp;
    msg_MainParam->protocolVersion = Tsp20ProtocolVersion;
    msg_MainParam->creatorId = MainParam_CreatorId_CI_TEM;
    msg_MainParam->transmitData.type = transmitData_type;

    return 0;
}


int gl20_pb_encode( uint8_t *transm_data, uint8_t *main_buf, uint16_t *mainbuf_len, MainParam *msg_MainParam)
{
    unsigned len = transm_data[0] * 256 + transm_data[1];

    if(len >=  *mainbuf_len)
    {
       ERROR("buf_len:%d , < data_len :%d", *mainbuf_len, len);
       return -1;
    }
    
    msg_MainParam->transmitData.data = malloc(PB_BYTES_ARRAY_T_ALLOCSIZE(len));
    msg_MainParam->transmitData.data->size = len;
    memcpy(msg_MainParam->transmitData.data->bytes, &transm_data[2], len);

    /* Create a stream that will write to our buffer. */
    pb_ostream_t stream = pb_ostream_from_buffer(main_buf, *mainbuf_len);

    /* Now we are ready to encode the message! */
    bool status = pb_encode(&stream, MainParam_fields, msg_MainParam);
    *mainbuf_len = stream.bytes_written;

    if(msg_MainParam->transmitData.data){ free(msg_MainParam->transmitData.data); }
    /* Then just check for any errors.. */
    if (!status)
    {
        //DEBUG_GL("Encoding failed: %s\n", PB_GET_ERROR(&stream));
        return -1;
    }
    return 0;
}

int gl20_pb_encode_vehicleparam( uint8_t *buf_veh, uint16_t buf_len,VehicleParam *msg_VehicleParam)
{
    /* Create a stream that will write to our buffer. */
    pb_ostream_t ostream = pb_ostream_from_buffer(buf_veh + 2,
                                                  buf_len - 2);

    /* Now we are ready to encode the message! */
    bool status = pb_encode(&ostream, VehicleParam_fields, msg_VehicleParam);

    /* Then just check for any errors.. */
    if (!status)
    {
        ERROR("Encoding failed: %s\n", PB_GET_ERROR(&ostream));
        return -1;
    }

        /*数组前2字节表示长度，后续回调函数需要跟据这个长度将数组数据写入到main 层的protobuf*/
    buf_veh[0] = (ostream.bytes_written & 0xff00) >> 8;
    buf_veh[1] = ostream.bytes_written & 0xff;
    return 0;
}

#if 0
int gl20_get_calloc(char *des,  int len)
{
    char *pobj = (char*) malloc( len);

    if (pobj)
    {
        des = pobj;

        return 0;
    }

    return -1;
}
#endif


int gl20_release_oem_ptr(MainParam *msg_MainParam )
{
   // if(msg_MainParam->sim.ICCID)free(msg_MainParam->sim.ICCID);
   // if(msg_MainParam->sim.ICCID)free(msg_MainParam->sim.ICCID);
    //if(msg_MainParam->sim.MSISDN)free(msg_MainParam->sim.MSISDN);
    //if(msg_MainParam->temoem.IMEI)free(msg_MainParam->temoem.IMEI);
    return 0;
}


#if 0
int gl20_pb_set_mainparam_sim(MainParam_SIM *des)
{
    char ICCID[21];
    char IMSI[16];
    char MSISDN[16];
    
    MainParam_SIM *pobj = des;

    if (pobj)
    {
        //if(ql_sim_get_iccid(0, ICCID, sizeof(ICCID)))
        {
            ERROR("gl20 get SIM iccid error");
            return -1;
        }
        else 
        {
             if(gl20_string_op_set(&pobj->ICCID,ICCID,sizeof(ICCID)))
            {
                ERROR("gl20 set SIM IMSI error");
                return -1;
            }
        }
        
        if(ql_sim_get_imsi(0, IMSI, sizeof(IMSI)))
        {
            ERROR("gl20 get SIM IMSI error");
            return -1;
        }
        else 
        {
             if(gl20_string_op_set(&pobj->IMSI,IMSI,sizeof(IMSI)))
            {
                ERROR("gl20 set SIM IMSI error");
                return -1;
            }
        }
        if(ql_sim_get_phonenumber(0, MSISDN, sizeof(MSISDN)))
        {
            ERROR("gl20 get SIM MSISDN error");
            return -1;
        }
        else 
        {
             if(gl20_string_op_set(&pobj->MSISDN,MSISDN,sizeof(MSISDN)))
            {
                ERROR("gl20 set SIM MSISDN error");
                return -1;
            }
        }
    }
    return 0;
}
#endif


int gl20_pb_set_mainparam_oem(MainParam *msg_MainParam)
{
    int ret = 0;

    /*车辆激活，需要提供 :
     * mainParam.TEMOEM
     * mainParam.SIM
     */
    gl20_prot_t *prot = gl20_get_prot_ptr();
    msg_MainParam->has_temoem = true;
    msg_MainParam->temoem.OEMCode = prot->barcode;

    //INFOR("pemcode:%s", msg_MainParam->temoem.OEMCode);
    /*TODO TEST*/
    msg_MainParam->temoem.OEMBatchNum = prot->oemsn;
    msg_MainParam->temoem.OEMSN = prot->oemsn;
    
    //INFOR("oemsn:%s", msg_MainParam->temoem.OEMSN);
    /*TODO TEST*/
    msg_MainParam->temoem.GeelyPartsNum = GeelyPartsNum_Def;
    msg_MainParam->temoem.GeelyOEMNum = OEMCode_Def;
    msg_MainParam->temoem.GeelyBatchNum = OEMCode_Def;
    msg_MainParam->temoem.HWVersion = gl20_get_gl20()->state.hw_version;
    msg_MainParam->temoem.SWVersion = gl20_get_gl20()->state.sw_version;

    memset(IMEI,0x0 ,sizeof(IMEI));
    memset(IMSI,0x0 ,sizeof(IMSI));
    memset(ICCID,0x0 ,sizeof(ICCID));
    memset(MSISDN,0x0 ,sizeof(MSISDN));

    strcpy(IMEI, gl20_netinfo.info.sim.imei);
    strcpy(IMSI, gl20_netinfo.info.sim.imsi);
    strcpy(ICCID, gl20_netinfo.info.sim.iccid);
    strcpy(MSISDN, gl20_netinfo.info.sim.sim_num);

    msg_MainParam->temoem.IMEI = IMEI;
    msg_MainParam->sim.ICCID = ICCID;
    msg_MainParam->sim.IMSI = IMSI;
    msg_MainParam->sim.MSISDN = MSISDN;

    //INFOR("IMEI:%s",  msg_MainParam->temoem.IMEI);
    //INFOR("ICCID:%s", msg_MainParam->sim.ICCID);
    //INFOR("IMSI:%s",  msg_MainParam->sim.IMSI);
    //INFOR("MSISDN:%s",msg_MainParam->sim.MSISDN);

    msg_MainParam->has_sim = true; 
    
    return ret;
    
}

int gl20_pb_decode(gl20_msg_t *gl20_msg,const char* buf, uint16_t buf_len)
{
    bool status;
    uint8_t *buf_veh = gl20_msg->buf_veh;
    MainParam *p_msg_MainParam = &gl20_msg->msg_MainParam_rec;
    VehicleParam *p_msg_VehicleParam = &gl20_msg->msg_VehicleParam_rec;

    /* Create a stream that reads from the buffer. */
    pb_istream_t stream = pb_istream_from_buffer((const pb_byte_t *)buf, buf_len);

   // p_msg_MainParam->transmitData.data.funcs.decode = read_bytes;
   // p_msg_MainParam->transmitData.data.arg = buf_veh;
    /* Now we are ready to decode the message. */
    status = pb_decode(&stream, MainParam_fields, p_msg_MainParam);

    /* Then just check for any errors.. */
    if (!status){
        ERROR("MainParam decode failed: %s\n", PB_GET_ERROR(&stream));
        return -1;
    }

    memcpy(buf_veh, p_msg_MainParam->transmitData.data->bytes, p_msg_MainParam->transmitData.data->size);
     /*获取mainparam 信息*/
    stream = pb_istream_from_buffer((const pb_byte_t *)buf_veh,
            p_msg_MainParam->transmitData.data->size);

    /* Now we are ready to decode the message. */
    status = pb_decode(&stream, VehicleParam_fields, p_msg_VehicleParam);

    /* Then just check for any errors.. */
    if (!status){
        if (!strstr(gl20_msg->tsptopic, "idps_downstream_message"))
        {
            ERROR("VehicleParam decode failed: %s\n", PB_GET_ERROR(&stream));
        }
        return -1;
    }
    
    
    return 0;
}
int gl20_pb_release(MainParam *msg_MainParam,VehicleParam *msg_VehicleParam)
{
    if(msg_VehicleParam){
        pb_release(VehicleParam_fields, msg_VehicleParam);
       // msg_VehicleParam = NULL;
    }

    if(msg_MainParam){
        pb_release(MainParam_fields, msg_MainParam);
       // msg_MainParam = NULL;
    }
    return 1;
}


int gl20_VehicleParam_CommandParam_fail_set(VehicleParam_CommandParam *des, uint8_t serviceid, uint8_t commandtype, uint8_t response,uint32_t errorCode,char *errorMsg)
{  
    VehicleParam_CommandParam *pobj = des ;
    if (pobj)
    {
        pobj->has_serviceId = 1;
        pobj->serviceId = serviceid;

        pobj->commandType = commandtype;
		pobj->has_messageTTL = 1;
        pobj->messageTTL = 720;

        if (response)
        {
            pobj->has_response = 1;
            pobj->response.result = response;
            pobj->response.has_errorCode = 1;
            pobj->response.errorCode = errorCode;
            if ((pobj->response.errorMsg = (char*) calloc(1, strlen(errorMsg) + 1)) == NULL)
			{
				ERROR( "gl20 calloc pobj->response.errorMsg is failed");
				return -1;
			} 
            INFOR("succed**********"); 
            strcpy(pobj->response.errorMsg,errorMsg); 
        }
    }  
    return 0;
}



int gl20_VehicleParam_CommandParam_set(VehicleParam_CommandParam *des, uint8_t serviceid, uint8_t commandtype, uint8_t response)
{  
    
    VehicleParam_CommandParam *pobj = des ;

    if (pobj)
    {
        pobj->has_serviceId = 1;
        pobj->serviceId = serviceid;

        pobj->commandType = commandtype;
		pobj->has_messageTTL = 1;
        pobj->messageTTL = 720;

        if (response)
        {
            pobj->has_response = 1;
            pobj->response.result = response;
        }
    }  
    return 0;
}

