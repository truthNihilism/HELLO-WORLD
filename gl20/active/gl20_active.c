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
#include "../param.h"
#include "systime.h"
#include "rtc.h"
#include "unistd.h"
#include "pb_encode.h"
#include "pb_decode.h"
#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include "gl20_pb_codec.h"
#include "gl20_prot.h"
//#include "extended_data.h"
#include "gl20_pki.h"

#define plateNum_Def            "ZA123456"


int gl20_active_get_rec_info(gl20_t *gl20)
{
    VehicleParam *p_msg_VehicleParam = &gl20->msg.msg_VehicleParam_rec;
     /*判断设备是否处于激活状态*/
    if(gl20->state.wait == VehicleParam_ServiceId_VEHICLE_ACTIVATE) {
        /*判断回应是否存在*/
        if(p_msg_VehicleParam->commandParam.has_response){
            /*回应成功*/
            if (p_msg_VehicleParam->commandParam.response.result == VehicleParam_Result_SUCCESS) {
                INFOR("Receive active respons success");
                INFOR("state.wait:%d", gl20->state.wait);
                gl20->state.waittime = 0;
                gl20->state.wait = 0;
                gl20->state.active_flag = ReadyToActive;
            } else {
                ERROR("Receive active respons fail");
            }
        } else{
            ERROR("error, active respons has no response");
            gl20->state.waittime = 0;
            gl20->state.wait = 0;
        }
    }

    return 0;
}

static int
gl20_check_active_pre_con(void)
{
   // unsigned time, msec;
    RTCTIME act_time;
    tm_get_abstime(&act_time);
    
    //rtc_gettime(&time, &msec);

    //if (RTC_YEAR(time) < 21)
    //    return -2;
    if(act_time.year < 2023)
    {
        return -2;
    }

    return 0;
}

int gl20_pack_active(gl20_t *gl20)
{
    uint16_t i_u16;
    int ret;
    //char       sequenceId[20];
    //unsigned time_s, time_ms;
    //struct timeval  tv;

    VehicleParam *p_msg_VehicleParam = &gl20->msg.msg_VehicleParam;
    MainParam *p_msg_MainParam =  &gl20->msg.msg_MainParam;

    /*初始化结构体msg_VehicleParam*/
    memset(p_msg_VehicleParam, 0, sizeof(VehicleParam));
    memset(p_msg_MainParam, 0, sizeof(MainParam));
    /*CommandParam 命令的类型设置， 请求数据*/
    p_msg_VehicleParam->commandParam.commandType = VehicleParam_CommandType_REQUEST_DATA;
    /*CommandParam 服务ID设置, 车辆激活*/
    p_msg_VehicleParam->commandParam.has_serviceId = true;
    p_msg_VehicleParam->commandParam.serviceId = VehicleParam_ServiceId_VEHICLE_ACTIVATE;
    /*basicParam todo测试，数据先默认*/
    p_msg_VehicleParam->has_basicParam = true;
    p_msg_VehicleParam->basicParam.plateNum = plateNum_Def;
    /*TODO 测试默认乘公车*/
    p_msg_VehicleParam->basicParam.vehicleType = VehicleParam_VehicleType_PASSENGER_CAR;
    /*todo 测试默认电动车*/
    p_msg_VehicleParam->basicParam.IsEV = true;


    if(gl20_pb_encode_vehicleparam(gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh), p_msg_VehicleParam))
    {
        ERROR("Encoding vehicleparam failed");
    }

    gl20_data_get_sequenceId(gl20->msg.sequenceId, sizeof(gl20->msg.sequenceId));

    gl20_pb_set_mainparam_basic(VehicleParamT,gl20->msg.sequenceId, p_msg_MainParam);

    if(gl20_pb_set_mainparam_oem(p_msg_MainParam))
    {
        ERROR("gl20_pb_set_mainparam_oem error");
        return -1;
    }
    /*Main打包*/
    i_u16 = sizeof(gl20->msg.buf_main);

    if(gl20_pb_encode( gl20->msg.buf_veh, gl20->msg.buf_main, &i_u16,p_msg_MainParam)){
        ERROR("main encode error");
        return -1;
    }
    
    DEBUG(">>>>>>>>>>>>>>>>>>>>GL20 SEND ACTIVE REQ MQTT MSG>>>>>>>>>>>>>>>>>>>>");
    DDUMP(">>>>>>>>>>>>>up>>>>>>>>>>>>>>>",gl20->msg.buf_main,i_u16);
    DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");

//    gl20->state.seq = gl20_get_packid();
    /*mqtt发布， 激活平台有回复， 所以qos = 0 即可，无需packid*/
    ret = gl20_Mqtt_Publish( ActiveTopic_Tbox, gl20->msg.buf_main, i_u16,
                         0, 0);
    if (ret) {

        ERROR("mqtt send error: %d, reset protocol", ret);
        return -1;
    }
    else {
        DEBUG("mqtt send vehivle active success");
    }

    return 0;
}


int gl20_do_active(gl20_t *gl20)
{
    int ret;
    unsigned time, msec;
    gl20_prot_t *actprot = NULL;
    if((gl20_get_linktype()) && (!inst_gl20_get_authenres())) //身份认证不通过，不上报数据；
    {
        return -1;
    }
    
    /* 判断是否已经成功执行过active */
    if (gl20->state.active_flag == Actived) { return 0; }
    /*在mqtt接受回调中，写入参数到文件会失败，所以不在回调中改参数*/
    else if(gl20->state.active_flag == ReadyToActive){
        if(param_set_by_id_u64(PARA_CFG_GL20_ACTIVE_FLAG, Actived,0))
        {
            ERROR("Fail to save active flag to cfg file");
        } else{
            gl20->state.active_flag = Actived;
            //param_sync("gl");
            INFOR("Active is succeed");
            return 0;
        }
        return 0;
    }

    if ((ret = gl20_check_active_pre_con()))
    {
        ERROR("Preconditions not OK:%d", ret);
        return -1;
    }

    actprot = gl20_get_prot_ptr();

    if(actprot && (strlen(actprot->iccid) < 20)) 
    {
        ERROR("ICCID not OK");
        return -1;
    }
  
     /* 判断时间，发送active数据包 */
    if (gl20->state.waittime == 0 || time_ms64() - gl20->state.waittime > GL20_ACTIVE_INTV)
    {
        rtc_gettime(&time, &msec);
        INFOR("Start to active time : %04u-%02u-%02u  %02u:%02u:%02u", \
                                              RTC_YEAR(time) + 2000, \
                                              RTC_MON(time), \
                                              RTC_DAY(time), \
                                              RTC_HOUR(time), \
                                              RTC_MIN(time), \
                                              RTC_SEC(time));

        if(gl20_pack_active(gl20)){
            ERROR("tsp2.0 active fail...");
        }
        else{
            gl20->state.wait = VehicleParam_ServiceId_VEHICLE_ACTIVATE;
            gl20->state.waittime = time_ms64();
        }
    }

    /* 返回-1，后边流程不执行 */  

    
    return -1;
}
             

