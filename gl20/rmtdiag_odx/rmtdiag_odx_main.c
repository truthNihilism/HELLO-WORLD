//
// Created by 包伟良 on 2022/2/25.
//
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <assert.h>
//#include "ql_fs.h"
//#include "ql_api_osi.h"
//#include "autoconf.h"
#include "error.h"
#include "log.h"
#include "task.h"
#include "init.h"
#include "sock.h"
#include "protocol.h"
#include "shell.h"
#include "param.h"
#include "systime.h"
#include "dbc.h"
#include "can.h"
#include "remote_diag.h"
// #include "../remote_diag/remote_diag_proc.h"
#include "status.h"
#include "gl20_prot.h"
#include "remdiag_pb_decode.h"
#include "uds.h"
//#include "global.h"
#include "pb_decode.h"
#include "diag_comm.h"
#include <string.h>
#include "pthread.h"
#include "diag_priority.h"
#include "commonapi/ModuleUDSClientClientImpl.h"

#if 1
static pthread_mutex_t rmt_diag_odx_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define RMT_DIAG_ODX_LOCK() pthread_mutex_lock(&rmt_diag_odx_mtx)
#define RMT_DIAG_ODX_UNLOCK() pthread_mutex_unlock(&rmt_diag_odx_mtx)
pthread_mutex_t rdiag_odx_sendf_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define RDIAG_SENDF_LOCK() pthread_mutex_lock(&rdiag_odx_sendf_mtx)
#define RDIAG_SENDF_UNLOCK() pthread_mutex_unlock(&rdiag_odx_sendf_mtx)
#endif

#define NET_NUM 2
#define ECU_INFO_MAX 128

typedef struct _DiagECU { 
    char diag_ecuname[16]; /* 诊断服务配置 */
    char diag_netname[10]; /* NET节点配置 */
    uint32_t canIDSend; /* 发送canid */
    uint32_t canIDRec; /* 接受canid */
} DiagECU;

DiagECU ecu_info[ECU_INFO_MAX];
static int32_t g_repeatedTimes = 0;
/*****************************************************************
* Function: remdiag_odx_data_send
*
* Description:远程诊断 结果数据发送
*
* Parameters:
*
* Return:
* 	0           成功
* 	-1          打包失败
* 	1           无数据发送
* 	2           发送中
*
*****************************************************************/
int remdiag_result_send(gl20_t* gl20)
{
    int ret;
    uint8_t* buf = gl20->msg.buf_main;
    uint16_t buf_len = sizeof(gl20->msg.buf_main);

    if(gl20->state.wait)
    {
        return -1;
    }

    if(gl20->state.rmtdiag_send_ack_flag){
        gl20->state.rmtdiag_send_ack_flag = 0;
        MetDiag_Send_Result(MainPb_TransDataType_DiagOdx, MainPb_Result_ACK, NULL);
        task_sleep(20);
    }

    if(gl20->state.rmtdiag_send_busy_flag){
        gl20->state.rmtdiag_send_busy_flag = 0;
        MetDiag_Send_Result(MainPb_TransDataType_DiagOdx, MainPb_Result_BUSY, NULL);
        return 0;
    }

    RDIAG_SENDF_LOCK();
    /* 无数据发送标志，直接返回成功 */
    if(gl20->state.rmtdiag_send_res_flag != MtSending) {
        RDIAG_SENDF_UNLOCK();
        return 0;
    }
    RDIAG_SENDF_UNLOCK();
    /*打包失败*/
    if(remdiag_pb_encode(buf, &buf_len)){
        ERROR("remdiag_pb_encode error");
        RDIAG_SENDF_LOCK();
        gl20->state.rmtdiag_send_res_flag = MtSended;
        RDIAG_SENDF_UNLOCK();
        return -1;
    }

    DDUMP("ODX_DATA>>>>>>>>>>>>>up>>>>>>>>>>>>>>>", buf, buf_len);
    DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
    gl20->state.seq = gl20_get_packid();
    ret = gl20_Mqtt_Publish(RemDiag_Tbox, buf, buf_len,
                            1, gl20->state.seq);

    if (ret) {
        DEBUG("mqtt send error: %d", ret);
    }
    /* 发送中 */
    gl20->state.wait = DiagOdx_Result_Send;
    gl20->state.waittime = time_ms64();
    return 0;
}


/*ecu诊断服务函数
*
* Parameters:
*
* Return:
*
* 	0           诊断成功
* 	other       诊断失败
*/
int diag_ecu(char* name,char* net_name, DiagData* diagData, int netn)
{
    int ret = 0;
    udspdu_t updu_req = {.name = name};
    udspdu_t updu_res = {.name = name};
    updu_res.data = calloc(1,4095);
    updu_res.size = 4095;

    updu_req.size = diagData->request_data->size;
    updu_req.data = diagData->request_data->bytes;
    DEBUG("netn:%d,name:%s,net_name:%s",netn,name,net_name);
    IDUMP("updu_req.data:",updu_req.data,updu_req.size);

    if(diagData->response_data)
    {
        free(diagData->response_data);
        diagData->response_data = NULL;
    }

    if(remote_diag_odx_client_req(netn,name,net_name,updu_req.data,updu_req.size,updu_res.data,&updu_res.size))
    {
        ERROR("remote diag odx,ecu name(%s) request is failed! ",name);
    }
    else
    {
        if (updu_res.data){
        diagData->response_data = malloc(PB_BYTES_ARRAY_T_ALLOCSIZE(updu_res.size));
        diagData->response_data->size = updu_res.size;
        memcpy(diagData->response_data->bytes, updu_res.data, updu_res.size);
        }
    }

    if(updu_res.data != NULL)
    {
        free(updu_res.data);
    }
    
    return ret;

}

int remote_diag_odx_find_ecu_name_by_canid(int ecu_num, char *ecu_name, char *net_name, uint32_t canIDSend, uint32_t canIDRec)
{
    uint16_t diag_ecu_count = 0;

    for(diag_ecu_count = 0; diag_ecu_count < ecu_num; diag_ecu_count++)
    {
        if((ecu_info[diag_ecu_count].canIDSend == canIDSend) && (ecu_info[diag_ecu_count].canIDRec == canIDRec))
        {
            memcpy(ecu_name,ecu_info[diag_ecu_count].diag_ecuname,strlen(ecu_info[diag_ecu_count].diag_ecuname));
            memcpy(net_name,ecu_info[diag_ecu_count].diag_netname,strlen(ecu_info[diag_ecu_count].diag_netname));
            INFOR("canIDSend:%x canIDRec:%x ecuname:%s netname:%s",canIDSend,canIDRec,ecu_name,net_name);
            break;
        }
    }
    if(diag_ecu_count == ecu_num)
    {
        ERROR("no find ecu");
        return -1;
    }
    return 0;
}

/*诊断服务执行函数
*
*
* Parameters:
*
* Return:
*
* 	0           诊断执行中
*   -1          uds打开失败
*   -2          无诊断服务数据指针错误
* */
int remdiag_odx(gl20_t* gl20, int32_t* need_repeatedTimes)
{
    DiagOdx* diagOdxPb = gl20->remdiag_msg.msg_DiagOdx_proc;
//    uint32_t canIDSend = diagOdxPb->canIDSend;
//    uint32_t canIDRec = diagOdxPb->canIDRec;
    int32_t repeatedCycleTime;  //重复上传时间间隔(ms)
    uint16_t diag_data_count = 0;
    int netn = 0, ret = 0;
    char msg_error[128];
    //uint32_t diagCycleTime = 0;
    char ecu_name[16] = {0};
    char net_name[16] = {0};
    int ecu_num = 0;
    memset(msg_error, 0 ,sizeof(msg_error));

    if(diagOdxPb != NULL)
    {
        repeatedCycleTime = diagOdxPb->repeatedCycleTime;
    }
    
    if(!diagOdxPb){ return -2;}

    *need_repeatedTimes = diagOdxPb->repeatedTimes;

    /* 重复诊断次数递增，且第一次诊断无需sleep */
    if(g_repeatedTimes++ > 0){
        while(time_msec() < repeatedCycleTime){
            task_sleep(50);
        }
    }
    //diagCycleTime = time_msec();

    uint32_t canIDSend = diagOdxPb->canIDSend;
    uint32_t canIDRec = diagOdxPb->canIDRec;
    if (canIDSend >0x7ff){
        canIDSend |= 0x80000000;
    }
    if (canIDRec >0x7ff){
        canIDRec |= 0x80000000;
    }
    if(get_diag_condition_judge())
    {
        sprintf(msg_error, "Failed to open UDS client, local diagnostic online");
        ret = MetDiag_Send_Result(MainPb_TransDataType_DiagOdx, MainPb_Result_ERROR_OTHER, msg_error);
        ERROR("get_diag_condition_judge online");
        return -1;
    }
    ecu_num = remote_diag_get_ecu_num();
    int errn = remote_diag_odx_find_ecu_name_by_canid(ecu_num,ecu_name,net_name,canIDSend,canIDRec);
    if(errn){
        sprintf(msg_error, "cant find ecu from uds.conf,ch:%d, sendID:%x, recID:%x", diagOdxPb->chNum,
                diagOdxPb->canIDSend, diagOdxPb->canIDRec);
        ret = MetDiag_Send_Result(MainPb_TransDataType_DiagOdx, MainPb_Result_ERROR_OTHER, msg_error);
        
        ERROR("Get Name Error:%d; netn=%d, reqID=%lx, respID=%lx",errn, netn, diagOdxPb->canIDSend,diagOdxPb->canIDRec);
        return -1;
    }

    if (((netn = remote_diag_odx_request_set_client(ecu_name)) < 0)){
        sprintf(msg_error, "Failed to open UDS client:%s", net_name);
        ret = MetDiag_Send_Result(MainPb_TransDataType_DiagOdx, MainPb_Result_ERROR_OTHER, msg_error);
        ERROR("uds_open_client FAIL");
        return -1;
    }
    DEBUG("Get Name success:%s;netn=%d, reqID=%lx, respID=%lx",ecu_name, netn, diagOdxPb->canIDSend,diagOdxPb->canIDRec);

    for(diag_data_count = 0; diag_data_count < diagOdxPb->diag_data_count; diag_data_count++){
        if(get_diag_condition_judge()){
            ERROR("OTA online exit");
            break;
        }
        if(diag_ecu(ecu_name, net_name, &diagOdxPb->diag_data[diag_data_count], netn)){
            break;
        }
    }

    if(remote_diag_odx_request_closing(ecu_name) < 0){
    DEBUG("uds_shut_client error, net:%d", netn);
    }

    DEBUG("diag finish, num is :%d", diag_data_count);
    (void)ret;
    return 0;
}



int remote_diag_get_ecu_info(gl20_t* gl20)
{
    //int netn = 0;
    int ret = 0;
    int index = 0;
    int ecu_num = 0;
    char diag_ecu_name[16] = {0};
    char diag_net_name[16] = {0};
    uint16_t diag_ecu_count = 0;
    unsigned physID;
    unsigned respID;
    if(gl20->remdiag_msg.tk_state) return 0;
    memset(&ecu_info[0], 0, sizeof(DiagECU) * ECU_INFO_MAX);
    
    // const char *netname = "net1";
    // if (((netn = remote_diag_odx_request_set_client((char *)netname)) < 0))
    // {
    //     ERROR("uds_open_client FAIL");
    //     return -1;
    // }

    ecu_num = remote_diag_get_ecu_num();
    for(diag_ecu_count = 1; diag_ecu_count <= ecu_num; diag_ecu_count++)
    {
        index = diag_ecu_count - 1;
        ret = remote_diag_get_ecu_name_my(diag_ecu_count, diag_ecu_name);
        if(ret)
        {
            ERROR("ecu_name is null! index(%d)",diag_ecu_count);
            return -1;
        }

        ret = remote_diag_odx_get_ecu_netn_my(diag_ecu_name, strlen(diag_ecu_name), diag_net_name, &physID, &respID);
        if(ret)
        {
            ERROR("unet port is null! index(%d)",diag_ecu_count);
            return -2;
        }

        if((diag_ecu_name != NULL) && (diag_net_name != NULL) && (strlen(diag_ecu_name) > 0))
        {
            if(strlen(diag_ecu_name) < sizeof(ecu_info[index].diag_ecuname) )
            {
                memcpy(ecu_info[index].diag_ecuname,diag_ecu_name,strlen(diag_ecu_name));
                memcpy(ecu_info[index].diag_netname,diag_net_name,strlen(diag_net_name));
                INFOR("ecu_info diag_ecuname:%s,diag_netname%s",ecu_info[index].diag_ecuname,ecu_info[index].diag_netname);
                ecu_info[index].canIDSend = physID;
                ecu_info[index].canIDRec = respID;
            }

        }

        memset(diag_ecu_name,0,16);
        memset(diag_net_name,0,16);
        physID = 0;
        respID = 0;
        task_sleep(10);
    }

    // if(remote_diag_odx_request_closing((char *)netname) < 0){
    //     ERROR("uds_shut_client error, net:%d", netn);
    // }

    gl20->remdiag_msg.tk_state = 1;
    
    return 0;
}

static void task_REM_DIAG_ODX(void)
{
    gl20_t* gl20 = gl20_get_gl20();
    int32_t need_repeatedTimes = 0;
    gl20->remdiag_msg.DiagOdx_state = 0;
    gl20->remdiag_msg.tk_state = 0;
    
    while (1)
    {
        remote_diag_get_ecu_info(gl20);
        /* check PM event */
        gl20 = gl20_get_gl20();
        rmtdiag_save_diag_param();
        switch (gl20->remdiag_msg.DiagOdx_state) {
            /* 远程诊断状态为空闲， delay 500ms */
            case DiagOdx_idle:
                /* 判断是否接收到诊断命令 */
                RMT_DIAG_ODX_LOCK();
                if(gl20->remdiag_msg.msg_DiagOdx_rec){
                    /* 清空当前进行的诊断命令 */
                    pb_release(DiagOdx_fields, gl20->remdiag_msg.msg_DiagOdx_proc);
                    if(gl20->remdiag_msg.msg_DiagOdx_proc){
                        free(gl20->remdiag_msg.msg_DiagOdx_proc);
                    }

                    /* 当前诊断命令更新 */
                    gl20->remdiag_msg.msg_DiagOdx_proc = gl20->remdiag_msg.msg_DiagOdx_rec;

                    /* 接受诊断命令清空 */
                    gl20->remdiag_msg.msg_DiagOdx_rec = NULL;

                    /* 诊断状态改为诊断中 */
                    gl20->remdiag_msg.DiagOdx_state = DiagOdx_ing;
                }
                RMT_DIAG_ODX_UNLOCK();

                /*诊断发送结果标志改为发送中*/
                RDIAG_SENDF_LOCK();
                gl20->state.rmtdiag_send_res_flag = NoMtSend;
                RDIAG_SENDF_UNLOCK();

                /* delay 500ms */
                task_sleep(500);
                break;

            /* 远程诊断状态为诊断中， 执行诊断服务 */
            case DiagOdx_ing:
                /* uds初始化失败，无需继续诊断 */
                if(remdiag_odx(gl20, &need_repeatedTimes)){
                    gl20->remdiag_msg.DiagOdx_state = DiagOdx_idle;
                } else{
                    /*状态修改为诊断完成*/
                    gl20->remdiag_msg.DiagOdx_state = DiagOdx_done;
                    /*诊断发送结果标志改为发送中*/
                    RDIAG_SENDF_LOCK();
                    gl20->state.rmtdiag_send_res_flag = MtSending;
                    RDIAG_SENDF_UNLOCK();
                }

                RMT_DIAG_ODX_LOCK();
                /* 如果有新的诊断命令到来。直接结束当前命令 */
                if(gl20->remdiag_msg.msg_DiagOdx_rec){
                    /* 状态修改为空闲 */
                    gl20->remdiag_msg.DiagOdx_state = DiagOdx_idle;
                }
                RMT_DIAG_ODX_UNLOCK();
                break;

            /* 远程诊断状态为诊断完成， 发送诊断结果，修改诊断状态 */
            case DiagOdx_done:
                RDIAG_SENDF_LOCK();
                if(gl20->state.rmtdiag_send_res_flag == MtSended){
                    /* 诊断结果发送完成后，远程诊断发送状态改为无发送 */
                    gl20->state.rmtdiag_send_res_flag = NoMtSend;
                    /* 判断是否需要重复发送 */
                    if(g_repeatedTimes < need_repeatedTimes){
                        /* 诊断结果发送完成后，需要重复发送修改诊断状态为诊断中 */
                        gl20->remdiag_msg.DiagOdx_state = DiagOdx_ing;
                    } else{
                        /* 诊断结果发送完成后，无重复发送修改诊断状态为空闲 */
                        gl20->remdiag_msg.DiagOdx_state = DiagOdx_idle;
                        g_repeatedTimes = 0;
                    }
                }
                RDIAG_SENDF_UNLOCK();

                RMT_DIAG_ODX_LOCK();
                /* 如果有新的诊断命令到来。直接结束当前命令 */
                if(gl20->remdiag_msg.msg_DiagOdx_rec){
                    /* 状态修改为空闲 */
                    gl20->remdiag_msg.DiagOdx_state = DiagOdx_idle;
                }
                RMT_DIAG_ODX_UNLOCK();

                task_sleep(100);
                break;
        }
    }

}

DECLARE_TASK(REM_DIAG_ODX, TASK_TYPE_EXTERN);

static int init_REMOTE_DAIG(void)
{
    //int ret;
    INIT_INFO("This is REMOTE_DAIG module init...");
        
    ModuleUDSClient_register_client("ModuleUDSClient_REMOTE_DAIG");
    moduleUDSClient_Response_subscribe(moduleUDSClient_Response);
    return 0;
}
DECLARE_INIT(REMOTE_DAIG);


static int
shcmd_odxtest(unsigned argc, const char **argv)
{
    unsigned netn = 0;
    unsigned ecu_num = 0;

    ecu_num = remote_diag_get_ecu_num();
    sh_print("ecu_num = %u\n",ecu_num);


    sh_print("diag_condition_judge :%s\n",get_diag_condition_judge()?"allow":"not allow");

    for(int i = 0;i < ecu_num;i++)
    {
        INFOR("ecuname:%s,netname:%s,physID:%x,respID:%x",ecu_info[i].diag_ecuname,ecu_info[i].diag_netname,ecu_info[i].canIDSend,ecu_info[i].canIDRec);
        unsigned char updu_req_data[10] = {0x22,0xF1,0x95};
        int updu_req_size = 3;
        unsigned char updu_res_data[256] = {0};
        unsigned int updu_res_size = sizeof(updu_res_data);
        // EDUMP("updu_req.data:",updu_req_data,3);
        netn = remote_diag_odx_request_set_client(ecu_info[i].diag_ecuname);
        if(remote_diag_odx_client_req(netn,ecu_info[i].diag_ecuname,ecu_info[i].diag_netname,updu_req_data,updu_req_size,updu_res_data,&updu_res_size))
        {
            ERROR("remote diag odx,ecu name(%s) request is failed! ", ecu_info[i].diag_ecuname);
        }
        else
        {
            IDUMP("REP data",updu_res_data,updu_res_size);
        }
        remote_diag_odx_request_closing(ecu_info[i].diag_netname);
        usleep(10000);

    }

    sh_leave(0);
}
DECLARE_SHCMD(odxtest,
        "odx_test",
        "Usage:rmtctl_get_result\n"
        "<gl20 rmtctl_get_result\n");