#include "tts.h"
#include "gl20_prot.h"
#include "can.h"
#include "xpc.h"

static TTS_t g_t2s_status;

TTS_t *get_tts_status()
{
    return &g_t2s_status;
}

void text2speech_mfree(void) {
    for (size_t i = 0; i < g_t2s_status.recvVehi.CommonInteractiveInfo.data_count; i++) {
        if (g_t2s_status.recvVehi.CommonInteractiveInfo.data[i] != NULL) {
            free(g_t2s_status.recvVehi.CommonInteractiveInfo.data[i]);
            g_t2s_status.recvVehi.CommonInteractiveInfo.data[i] = NULL;
            INFOR("[line: %d] ================", __LINE__);
        }
    }

    if (g_t2s_status.recvVehi.CommonInteractiveInfo.data != NULL) {
        free(g_t2s_status.recvVehi.CommonInteractiveInfo.data);
        g_t2s_status.recvVehi.CommonInteractiveInfo.data = NULL;
        INFOR("[line: %d] ================", __LINE__);
    }
    
    if (g_t2s_status.recvVehi.CommonInteractiveInfo.targetCanId != NULL) {
        free(g_t2s_status.recvVehi.CommonInteractiveInfo.targetCanId);
        g_t2s_status.recvVehi.CommonInteractiveInfo.targetCanId = NULL;
        INFOR("[line: %d] ================", __LINE__);
    }
    
    if (g_t2s_status.recvMain.sequenceId != NULL) {
        free(g_t2s_status.recvMain.sequenceId);
        g_t2s_status.recvMain.sequenceId = NULL;
        INFOR("[line: %d] ================", __LINE__);
    }

    memset(&g_t2s_status, 0, sizeof(struct TTS_t));
}

int text2speech_response_res(const MainParam *recvMain, int res) {
    gl20_t *gl20_ptr = gl20_get_gl20();
    MainParam *respMain = &gl20_ptr->msg.msg_MainParam;
    VehicleParam *respVeh = &gl20_ptr->msg.msg_VehicleParam;

    memset(respMain, 0, sizeof(MainParam));
    memset(respVeh, 0, sizeof(VehicleParam));
    //memset(gl20.msg.sequenceId, 0, sizeof(gl20.msg.sequenceId));
    //strncpy(gl20.msg.sequenceId, recvMain->sequenceId, sizeof(gl20.msg.sequenceId) - 1);
    gl20_ptr->msg.timestamp = recvMain->timestamp;
    INFOR("sequenceId: %s", g_t2s_status.recvMain.sequenceId);
    gl20_pb_set_mainparam_basic(VehicleParamT, g_t2s_status.recvMain.sequenceId, respMain);
    gl20_pb_set_mainparam_oem(respMain);

    INFOR("MMI TTS response: %x", g_t2s_status.mmi_t2s_rsp);
    respVeh->commandParam.response.parameters = (VehicleParam_Parameter *)calloc(1, sizeof(VehicleParam_Parameter));
    ERROR_CHECK(respVeh->commandParam.response.parameters != NULL, return -1, "[line: %d] calloc", __LINE__);
    respVeh->commandParam.response.parameters[0].key = (char *)calloc(1, 64);
    ERROR_CHECK(respVeh->commandParam.response.parameters[0].key != NULL, return -1, "[line: %d] calloc", __LINE__);

    respVeh->commandParam.response.parameters_count = 1;
    respVeh->commandParam.has_serviceId = 1;
    respVeh->commandParam.has_messageTTL = 1;
    respVeh->commandParam.messageTTL = 720;
    respVeh->commandParam.has_response =1;
    respVeh->commandParam.response.has_errorCode = 1;
    respVeh->commandParam.response.parameters[0].has_intVal = 1;
    respVeh->commandParam.response.parameters[0].intVal = 1;
    
    switch (res) {
        case MMI_TTS_RESP_SUCC:
            respVeh->commandParam.serviceId = VehicleParam_ServiceId_GENERAL_CONTROL;
            respVeh->commandParam.commandType = VehicleParam_CommandType_EXECUTION_ACTION;
            respVeh->commandParam.response.result = VehicleParam_Result_SUCCESS;
            //respVeh->commandParam.response.errorCode = MMI_TTS_RESP_SUCC;
            respVeh->commandParam.response.parameters[0].intVal = 0; /* 第三方ecu执行成功 */
            strcpy(respVeh->commandParam.response.parameters[0].key, "succCode");
        break;

        case MMI_TTS_RESP_RECV:
            respVeh->commandParam.serviceId = VehicleParam_ServiceId_GENERAL_CONTROL;
            respVeh->commandParam.commandType = VehicleParam_CommandType_EXECUTION_ACTION;
            respVeh->commandParam.response.result = VehicleParam_Result_SUCCESS;
            //respVeh->commandParam.response.errorCode = MMI_TTS_RESP_RECV;
            respVeh->commandParam.response.parameters[0].intVal = 2; /* 第三方ecu接收指令成功 */
            strcpy(respVeh->commandParam.response.parameters[0].key, "succCode");
        break;

        case MMI_TTS_RESP_FAIL:
        case MMI_TTS_RESP_INVAILD:
            respVeh->commandParam.serviceId = VehicleParam_ServiceId_VEH_INSPECTION;
            respVeh->commandParam.commandType = VehicleParam_CommandType_REQUEST_DATA;
            respVeh->commandParam.response.result = VehicleParam_Result_FAILURE;
            //respVeh->commandParam.response.errorCode = MMI_TTS_RESP_FAIL;
            respVeh->commandParam.response.parameters[0].intVal = 1; /* 第三方ecu执行失败 */
            strcpy(respVeh->commandParam.response.parameters[0].key, "succCode");
        break;
        
        default:
            respVeh->commandParam.serviceId = VehicleParam_ServiceId_VEH_INSPECTION;
            respVeh->commandParam.commandType = VehicleParam_CommandType_REQUEST_DATA;
            respVeh->commandParam.response.result = VehicleParam_Result_FAILURE;
            //respVeh->commandParam.response.errorCode = MMI_TTS_RESP_FAIL;
            respVeh->commandParam.response.parameters[0].intVal = 1; /* 第三方ecu执行失败 */
            strcpy(respVeh->commandParam.response.parameters[0].key, "succCode"); 
        break;
    }

    gl20_pb_encode_vehicleparam(gl20_ptr->msg.buf_veh, sizeof(gl20_ptr->msg.buf_veh), respVeh);

    unsigned short len = sizeof(gl20_ptr->msg.buf_main);
    int ret = gl20_pb_encode(gl20_ptr->msg.buf_veh, gl20_ptr->msg.buf_main, &len, respMain);

    /* free respVeh->commandParam.response.parameters */
    if (respVeh->commandParam.response.parameters[0].key != NULL) {
        free(respVeh->commandParam.response.parameters[0].key);
        respVeh->commandParam.response.parameters[0].key = NULL;
    }

    if (respVeh->commandParam.response.parameters != NULL) {
        free(respVeh->commandParam.response.parameters);
        respVeh->commandParam.response.parameters = NULL;
    }
    
    ERROR_CHECK(ret == 0, return -1, "[line: %d] encode failure", __LINE__);
    gl20_ptr->state.seq = gl20_get_packid();
    ret = gl20_Mqtt_Publish(GeneralControl_Tbox_Topic, gl20_ptr->msg.buf_main, len, 1, gl20_ptr->state.seq);
    ERROR_CHECK(ret == 0, return -1, "[line: %d] MQTT publish failure, ret = %d", __LINE__, ret);
    return 0;
}

int text2speech_ack_set_pack(MainParam *p_msg_MainParam, gl20_t *gl20)
{
    int ret = 0;
    uint16_t len;
    gl20_pb_set_mainparam_basic(VehicleParamT,gl20->msg.sequenceId, p_msg_MainParam);
    gl20_pb_set_mainparam_oem(p_msg_MainParam);

    VehicleParam *vehiclepobj = &gl20->msg.msg_VehicleParam;

    if (vehiclepobj)
    {
        memset(vehiclepobj, 0, sizeof(VehicleParam));
        /* commandParam */
        if (gl20_VehicleParam_CommandParam_set(&vehiclepobj->commandParam,
            VehicleParam_ServiceId_GENERAL_CONTROL,
            VehicleParam_CommandType_EXECUTION_ACTION,
            VehicleParam_Result_ACK))
        {
            ERROR("gl20 tts ack CommandParam set error");
            return -1;
        }
         /* basicParam */
        vehiclepobj->basicParam.vehicleType = VehicleParam_VehicleType_COMMERCIAL_CAR;
        vehiclepobj->basicParam.IsEV = 1;
        vehiclepobj->has_basicParam = 1;
        ret = gl20_pb_encode_vehicleparam(gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh),vehiclepobj);
        if(ret)
        {
            ERROR("gl20 tts ack error");
            return ret;
        }
    }
    
    /*Main打包*/
    len = sizeof(gl20->msg.buf_main);
    
    if(gl20_pb_encode( gl20->msg.buf_veh, gl20->msg.buf_main, &len,p_msg_MainParam)){
        ERROR("main encode error");
        return -1;
    }

    return len;
}

int text2speech_response_ack(const MainParam *recvMain) {
     char pubtopic[200]={0};
     int res = 0;
     unsigned time, msec;
     gl20_t *gl20_ptr = gl20_get_gl20();
     MainParam *p_msg_MainParam = &gl20_ptr->msg.msg_MainParam;

     memset(gl20_ptr->msg.sequenceId, 0, sizeof(gl20_ptr->msg.sequenceId));
     strcpy(gl20_ptr->msg.sequenceId, recvMain->sequenceId);
     gl20_ptr->msg.timestamp = recvMain->timestamp;

     strcpy(pubtopic, "mqtt/server/topic/general_control");
     res = text2speech_ack_set_pack(p_msg_MainParam, gl20_ptr);
     if(res < 0)
     {
         ERROR("gl20 tts ack error");
         return 1;
     }
     
     rtc_gettime(&time, &msec);
     DEBUG("gl20 tts ack time : %04u-%02u-%02u  %02u:%02u:%02u", \
                                               RTC_YEAR(time) + 2000, \
                                               RTC_MON(time), \
                                               RTC_DAY(time), \
                                               RTC_HOUR(time), \
                                               RTC_MIN(time), \
                                               RTC_SEC(time));

     {
      
         gl20_ptr->state.seq = gl20_get_packid();
         /*mqtt发布*/
         res = gl20_Mqtt_Publish( pubtopic,gl20_ptr->msg.buf_main, res, 1,gl20_ptr->state.seq);
         if (res == 0)
         {
             DEBUG( "configpar ack socket send sucess");
         }
         else
         {
             ERROR( "socket send error, reset protocol");
         }
     }
    return res;
}

int text2speech_do(const VehicleParam *recvVeh) {
    int ret = 0, retv = 0;
    mpu_can_bc_msg_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.pdu.port = 0;
    msg.pdu.msid = g_t2s_status.msgid;
    if (msg.pdu.msid == LR23_24TBOX_VoiceInfor_ID) {
        msg.pdu.edl = 1;
    }
    if (msg.pdu.msid == N72_TBOX_VoiceInfor_ID) {
        msg.pdu.brs = 1;
    }
    msg.pdu.size = 8;
    msg.fast_cycle = 50;
    msg.fast_reption = 1;
    msg.send_type = MSG_SENDTYPE_EVENT;
    
    size_t frame_count = recvVeh->CommonInteractiveInfo.data_count;
    INFOR("framecount: %u", frame_count);
    INFOR("targetCanid: %s", recvVeh->CommonInteractiveInfo.targetCanId);
    INFOR("frequency: %d", recvVeh->CommonInteractiveInfo.frequency);
    INFOR("needSendTimes: %d", recvVeh->CommonInteractiveInfo.needSendTimes);
    INFOR("intervalTime: %d", recvVeh->CommonInteractiveInfo.intervalTime);
    for (size_t i = 0; i < frame_count; i++) {
        memcpy(msg.pdu.da08, recvVeh->CommonInteractiveInfo.data[i]->bytes, 8);
        IDUMP("text2speech_do", msg.pdu.da08, 8);
        ret = xpc_call("CAN_SEND_MSG", &retv, "%u%*p%u", BC_MSG_REG_MSG, sizeof(msg), &msg, sizeof(msg));
        if (ret || retv) {
            ERROR("[line: %d] CAN send failure, ret = %d, retv = %d", __LINE__, ret, retv);
            break;
        }
        task_sleep(50);
    }
    if (!ret && !retv) return 0;
    return -1;
}

void text2speech_prev(const MainParam *recvMain, VehicleParam *recvVehi) {
    if (TTS_Step_Idle != g_t2s_status.step) {
        INFOR("tts doing ...");
        return;
    }
    
    INFOR("enter TTS");
    INFOR("commandType: %d", recvVehi->commandParam.commandType);
    memset(&g_t2s_status, 0, sizeof(struct TTS_t));
#if 0
    g_t2s_status.msgid = LR23_24TBOX_VoiceInfor_ID;
    g_t2s_status.vehi_type = get_funconfig_value(FUNC_VEHICLE_TYPE);

    INFOR("vehi_type = 0x%X", g_t2s_status.vehi_type);
    switch (g_t2s_status.vehi_type) {
        case FUNC_VEHTYPE_LR24_METH_EXTEN:
        case FUNC_VEHTYPE_LR23_METH_EXTEN:
        case FUNC_VEHTYPE_LE25_LREV:  //LE25纯电智卡
        case FUNC_VEHTYPE_LRVAN_LREV: //轻卡智VAN
            g_t2s_status.msgid = LR23_24TBOX_VoiceInfor_ID;
        break;

        case FUNC_VEHTYPE_N72_EV_HUILIAN:
            g_t2s_status.msgid = N72_TBOX_VoiceInfor_ID;
        break;
        
        default: 
            ERROR("unkown vehi_type = 0x%X", g_t2s_status.vehi_type);
            return;
        break;
    }
#else 
    get_config_veh_func_info(VEH_FUNC_INFO_TTS, &g_t2s_status.msgid, sizeof(g_t2s_status.msgid));
    INFOR("msgid: %x", g_t2s_status.msgid);
#endif
    memcpy(&g_t2s_status.recvMain, recvMain, sizeof(MainParam));
    memcpy(&g_t2s_status.recvVehi, recvVehi, sizeof(VehicleParam));

    g_t2s_status.recvMain.sequenceId = strdup(recvMain->sequenceId);
    g_t2s_status.recvVehi.CommonInteractiveInfo.targetCanId = strdup(recvVehi->CommonInteractiveInfo.targetCanId);

    g_t2s_status.recvVehi.CommonInteractiveInfo.data_count = recvVehi->CommonInteractiveInfo.data_count;

    g_t2s_status.recvVehi.CommonInteractiveInfo.data = 
        (pb_bytes_array_t **)malloc(sizeof(pb_bytes_array_t *) * recvVehi->CommonInteractiveInfo.data_count);
    for (size_t i = 0; i < recvVehi->CommonInteractiveInfo.data_count; i++) {
        g_t2s_status.recvVehi.CommonInteractiveInfo.data[i] = 
                (pb_bytes_array_t *)calloc(1, PB_BYTES_ARRAY_T_ALLOCSIZE(recvVehi->CommonInteractiveInfo.data[i]->size));

        g_t2s_status.recvVehi.CommonInteractiveInfo.data[i]->size = recvVehi->CommonInteractiveInfo.data[i]->size;

        memcpy(g_t2s_status.recvVehi.CommonInteractiveInfo.data[i]->bytes, 
                recvVehi->CommonInteractiveInfo.data[i]->bytes, recvVehi->CommonInteractiveInfo.data[i]->size);
    }

    text2speech_response_ack(recvMain);

    g_t2s_status.step = TTS_Step_RspAck;
    g_t2s_status.mmi_t2s_rsp = 0;
}

void text2speech_process() {
    switch (g_t2s_status.step) {
        case TTS_Step_Idle:
        break;

        case TTS_Step_RspAck:
            if (g_t2s_status.snd_trys++ < 3) {
                text2speech_do(&g_t2s_status.recvVehi);
                g_t2s_status.timeout = time_ms64() + 500;
                g_t2s_status.step = TTS_Step_WaitMMIRsp;
                INFOR("[line: %d] trys = %d", __LINE__, g_t2s_status.snd_trys);
            } else {
                ERROR("[line: %d] trys = %d", __LINE__, g_t2s_status.snd_trys);
                g_t2s_status.step = TTS_Step_Err;
                text2speech_response_res(&g_t2s_status.recvMain, MMI_TTS_RESP_FAIL);
            }
        break;

        case TTS_Step_WaitMMIRsp:
            if (g_t2s_status.mmi_t2s_rsp & (1 <<MMI_TTS_RESP_RECV)) {
                g_t2s_status.step = TTS_Step_WaitRes;
                text2speech_response_res(&g_t2s_status.recvMain, MMI_TTS_RESP_RECV);
                g_t2s_status.timeout = time_ms64() + 45000;
            }
            else if (g_t2s_status.mmi_t2s_rsp & (1 <<MMI_TTS_RESP_SUCC)) {
                g_t2s_status.step = TTS_Step_Succ;
                text2speech_response_res(&g_t2s_status.recvMain, MMI_TTS_RESP_SUCC);
            }
            else if (g_t2s_status.mmi_t2s_rsp & (1 << MMI_TTS_RESP_FAIL)) {
                g_t2s_status.step = TTS_Step_Err;
                text2speech_response_res(&g_t2s_status.recvMain, MMI_TTS_RESP_FAIL);
            }
            else if (time_left64(g_t2s_status.timeout) == 0) {
                g_t2s_status.step = TTS_Step_RspAck;
            }
            else {}
        break;

        case TTS_Step_WaitRes:
            if (g_t2s_status.mmi_t2s_rsp & (1 <<MMI_TTS_RESP_SUCC)) {
                g_t2s_status.step = TTS_Step_Succ;
                text2speech_response_res(&g_t2s_status.recvMain, MMI_TTS_RESP_SUCC);
            }
            else if (g_t2s_status.mmi_t2s_rsp & (1 <<MMI_TTS_RESP_FAIL)) {
                g_t2s_status.step = TTS_Step_Err;
                text2speech_response_res(&g_t2s_status.recvMain, MMI_TTS_RESP_FAIL);
            }
            else if (time_left64(g_t2s_status.timeout) == 0) {
                ERROR("timeout");
                g_t2s_status.step = TTS_Step_Err;
                text2speech_response_res(&g_t2s_status.recvMain, MMI_TTS_RESP_FAIL);
            }
            else {}
        break;
        
        case TTS_Step_Succ:
        case TTS_Step_Err:
            
            text2speech_mfree();
            g_t2s_status.mmi_t2s_rsp = 0;
            g_t2s_status.step = TTS_Step_Idle;
        break;
        
        default:
        break;
    }
}


