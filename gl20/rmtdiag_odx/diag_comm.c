#include "ModuleUDSClientClientImpl.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "log.h"
#include "shell.h"
#include "remote_diag.h"
#include <semaphore.h>
#include <time.h>
#include <pthread.h>

static pthread_mutex_t  gl20_diag  = PTHREAD_MUTEX_INITIALIZER;
#define GL20_DIAG_LOCK()          pthread_mutex_lock(&gl20_diag)
#define GL20_DIAG_UNLOCK()        pthread_mutex_unlock(&gl20_diag)

#define DIAG_CLIENT_RES_TIMEOUT    150

UDSClient_request_t Response;
static sem_t gl20_sem_diag;
void moduleUDSClient_Response(const uint8_t *res, uint32_t *res_len)
{
    memset(&Response, 0, sizeof(UDSClient_request_t));
    memcpy(&Response.hdr,res,sizeof(UDSClient_request_hdr_t));
    Response.data = NULL;

    DEBUG("pid_name:%s",Response.hdr.pid_name);
    DEBUG("ecu_name:%s",Response.hdr.ecu_name);

    if(Response.hdr.res < 0){
        ERROR("Respone_UDSDiag.res:%d",Response.hdr.res); 
    }

    if(Response.hdr.data_size){
        #if !REQ_DATA_SIZE
        Response.data =calloc(1,Response.hdr.data_size);
        #endif
        memcpy(Response.data,res+sizeof(UDSClient_request_hdr_t),Response.hdr.data_size);
        WDUMP("Respone_data",Response.data,Response.hdr.data_size);
        
    }
    // if(Response.data){
    //     free(Response.data);
    // }
    //if(Response.hdr.res != -5) sem_post(&gl20_sem_diag);
    sem_post(&gl20_sem_diag);

}

int GetUDSClient_Response_data(uint8_t *res)
{
    if(res == NULL)
    {
        ERROR("res calloc fail");  
        return -1;
    }
    GL20_DIAG_LOCK();
    memcpy(res,&Response.hdr,sizeof(UDSClient_request_hdr_t));
    if(Response.hdr.data_size)
    {
        memcpy(res+sizeof(UDSClient_request_hdr_t),Response.data,+Response.hdr.data_size);
    }
    GL20_DIAG_UNLOCK();
    return 0;
}




/********************************************************************/
// 功能：诊断通信接口
// 输入: nodetype : 0：DoCan 1:Doip（注意Doip诊断请求和响应只能用异步接口）
//       req_type :诊断通信接口请求类型
//       req_data:请求数据
//       req_len:请求数据长度
//       res：通信接口响应数据
//       res_max_len:响应最大缓存长度
// 返回：返回通信结果
/********************************************************************/
#if 0
int diag_comm(UDSClient_request_hdr_t req_header,
                     uint8_t *req_data,
                     UDSClient_request_t *res,
                     uint32_t res_max_len)
{
    ERROR_CHECK(res != NULL,return -1,"res == NULL");
    uint8_t *req_buf = calloc(1,sizeof(UDSClient_request_hdr_t)+req_header.data_size);
    if(req_buf == NULL){
        ERROR("req_buf calloc fail");
        return -1;
    }
    uint8_t *res_buf = calloc(1,sizeof(UDSClient_request_hdr_t)+res_max_len);
    if(res_buf == NULL){
        ERROR("req_buf calloc fail");
        if(req_buf!=NULL){
            free(req_buf);
        }
        return -1;
    }
    uint32_t res_len = sizeof(UDSClient_request_hdr_t)+res_max_len;
    
    memcpy(req_buf,(uint8_t *)&req_header,sizeof(UDSClient_request_hdr_t));
    memcpy(req_buf+sizeof(UDSClient_request_hdr_t),req_data,req_header.data_size);
    //DDUMP("req_buf",req_buf,sizeof(UDSClient_request_hdr_t) + req_header.data_size);
    if(!moduleUDSClient_RequestDiag_Block_Call((uint8_t*)req_buf,sizeof(UDSClient_request_hdr_t) + req_header.data_size,res_max_len,(uint8_t *)res_buf,&res_len))
    {
        DEBUG("res_len:%u",res_len);
        //DDUMP("res_buf",res_buf,res_len);
        memcpy(res,res_buf,sizeof(UDSClient_request_hdr_t));
        if(res->hdr.data_size){
            res->data = calloc(1,res->hdr.data_size);
            if(res->data == NULL){
                ERROR("res->data calloc fail");
                if(req_buf!=NULL)free(req_buf);
                if(res_buf!=NULL)free(res_buf);
                return -1;
            }
        }
        DEBUG("res->hdr.data_size:%u",res->hdr.data_size);
        if(res->hdr.data_size)memcpy(res->data,res_buf+sizeof(UDSClient_request_hdr_t),res->hdr.data_size);
    }
    if(req_buf!=NULL)free(req_buf);
    if(res_buf!=NULL)free(res_buf);
    return res->hdr.res;
}
#else
int diag_comm(UDSClient_request_hdr_t req_header,  
              uint8_t *req_data,  
              UDSClient_request_t *res,  
              uint32_t res_max_len)  
{  
    ERROR_CHECK(res != NULL, return -1, "res == NULL");  
    uint8_t res_buf_async[4096] = {0};
    uint8_t *req_buf = calloc(1, sizeof(UDSClient_request_hdr_t) + req_header.data_size);  
    if (req_buf == NULL) {  
        ERROR("req_buf calloc fail");  
        return -1;  
    }  
  
    uint8_t *res_buf = calloc(1, sizeof(UDSClient_request_hdr_t) + res_max_len);  
    if (res_buf == NULL) {  
        ERROR("res_buf calloc fail");  
        free(req_buf);  
        return -1;  
    }  
  
    uint32_t res_len = sizeof(UDSClient_request_hdr_t) + res_max_len;  
  
    memcpy(req_buf, (uint8_t *)&req_header, sizeof(UDSClient_request_hdr_t));  
    memcpy(req_buf + sizeof(UDSClient_request_hdr_t), req_data, req_header.data_size); 

    int ret = 0;
    struct timespec time; 
    sem_init(&gl20_sem_diag,0,0);
    GL20_DIAG_LOCK();
    Response.hdr.res = 1;//每次申请前赋一个初始值
    GL20_DIAG_UNLOCK();
    if (!moduleUDSClient_RequestDiag_Block_Call((uint8_t*)req_buf, sizeof(UDSClient_request_hdr_t) + req_header.data_size,  
                                               res_max_len, (uint8_t *)res_buf, &res_len))  
    {  
        if((req_header.type == UDSCLIENT_REQ_DATA) && (strncmp(req_header.ecu_name,UDS_NODE_NAME_TBOX,strlen(UDS_NODE_NAME_TBOX)) != 0))
        {
            clock_gettime(CLOCK_REALTIME, &time);
            if(Response.hdr.res == 1)
            {
                time.tv_sec  += DIAG_CLIENT_RES_TIMEOUT/1000;
                time.tv_nsec += (DIAG_CLIENT_RES_TIMEOUT % 1000) * 1000000;
                ret = sem_timedwait(&gl20_sem_diag, &time);
                if (ret != 0) 
                {
                    ERROR("client time out %u ms",DIAG_CLIENT_RES_TIMEOUT);
                    return -1;
                }
            } 
            while((Response.hdr.res == -5))/*0x78或者初始值*/
            {
                time.tv_sec += 5;
                ret = sem_timedwait(&gl20_sem_diag, &time);
                if (ret != 0) ERROR("sem_timedwait 5s timeout, Response.hdr.res:%d\n",Response.hdr.res);
                GetUDSClient_Response_data(res_buf_async);
            }

            if(memcmp(res_buf_async + 1,req_header.pid_name,sizeof(PID_NAME_SIZE)))
            {
                ERROR("pid name inconsistent");
                return -1; 
            }
            if(memcmp(res_buf_async + 65,req_header.ecu_name,sizeof(ECU_NAME_SIZE)))
            {
                ERROR("ecu name inconsistent"); 
                return -1;
            }

            memcpy(res, res_buf_async, sizeof(UDSClient_request_hdr_t));
            if (res->hdr.data_size) 
            {  
                res->data = calloc(1, res->hdr.data_size);  
                if (res->data == NULL) 
                {  
                    ERROR("res->data calloc fail");  
                    free(req_buf);  
                    free(res_buf);  
                    return -1;  
                }  
                memcpy(res->data, (res_buf_async) + sizeof(UDSClient_request_hdr_t), res->hdr.data_size);
                //WARNN("res->hdr.data_size:%d",res->hdr.data_size);
                //IDUMP("res->data",res->data,res->hdr.data_size); 
            }
            GL20_DIAG_LOCK();
            if(Response.data) free(Response.data);
            Response.hdr.res = 0;
            GL20_DIAG_UNLOCK();
        }
        else
        {
            DEBUG("res_len:%u", res_len);  
            memcpy(res, res_buf, sizeof(UDSClient_request_hdr_t)); 
            if (res->hdr.data_size) 
            {  
                res->data = calloc(1, res->hdr.data_size);  
                if (res->data == NULL) 
                {  
                    ERROR("res->data calloc fail");  
                    free(req_buf);  
                    free(res_buf);  
                    return -1;  
                }  
                memcpy(res->data, res_buf + sizeof(UDSClient_request_hdr_t), res->hdr.data_size);
            }  
        }
    }  
  
    free(req_buf);  
    free(res_buf); // 直接调用 free 而无需检查 NULL  
  
    return res->hdr.res;  
}
#endif



int remote_diag_get_ecu_name_my(unsigned char index, char *name)
{
    int ret  = 0;
    UDSClient_request_t res;
    UDSClient_request_hdr_t req_header;
    memset(&req_header,0,sizeof(req_header));
    memset(&res,0,sizeof(res));

    req_header.nodetype = UDS_NODE_TYPE_CAN;
    req_header.type = UDSCLIENT_REQ_ALL_ECU_NAME;
    req_header.data_size = 1;
    ret = diag_comm(req_header,&index,&res,sizeof(UDSClient_request_hdr_t)+ECU_NAME_SIZE);
    if(ret == 0){
        if(res.data != NULL){
            strncpy(name,(char *)res.data,res.hdr.data_size);
            DEBUG("name:%s",name); 
        }
    }
    if(res.data != NULL)free(res.data);
    return ret;
}


int remote_diag_get_ecu_netn_my(char *ecu_name,uint8_t ecu_name_len,char *netn_name)
{
    int ret  = 0;
    ERROR_CHECK(ecu_name!=NULL,return -1,"ecu_name == NULL");
    UDSClient_request_t res;
    UDSClient_request_hdr_t req_header;
    memset(&req_header,0,sizeof(req_header));
    memset(&res,0,sizeof(res));
    
    req_header.nodetype = UDS_NODE_TYPE_CAN;
    req_header.type = UDSCLIENT_REQ_NETN_NAME;
    req_header.data_size = 0;
    if(sizeof(req_header.ecu_name) >= ecu_name_len)strncpy(req_header.ecu_name,ecu_name,ecu_name_len);
    
    ret = diag_comm(req_header,NULL,&res,sizeof(UDSClient_request_hdr_t)+NETN_NAME_SIZE);
    if(ret == 0){
        memcpy(netn_name,(char *)res.hdr.net_name,strlen((char *)res.hdr.net_name));
        DEBUG("ECU name:%s netn_name:%s",ecu_name,netn_name); 
    }
    if(res.data != NULL)free(res.data);
    return ret;
}


uint8_t remote_diag_get_ecu_num(void)
{
    int ret  = 0;
    uint8_t ecu_num  = 0;
    UDSClient_request_t res;
    UDSClient_request_hdr_t req_header;
    memset(&req_header,0,sizeof(req_header));
    memset(&res,0,sizeof(res));
    
    req_header.nodetype = UDS_NODE_TYPE_CAN;
    req_header.type = UDSCLIENT_REQ_ALL_ECU_NAME;
    req_header.data_size = 0;
    ret = diag_comm(req_header,NULL,&res,sizeof(UDSClient_request_hdr_t)+1);
    if(ret == 0){
        if(res.data!=NULL){
            ecu_num = res.data[0];
            WARNN("ECU number: %u",ecu_num); 
        }
    }
    if(res.data != NULL)
    {
        free(res.data);
        res.data = NULL;
    }
    return ecu_num;
}


/*发送设置 MCU UDS client端参数 */
int remote_diag_request_set_client(remote_diag_state_t *state)
{
    int ret = 0;
    UDSClient_request_t res;
    UDSClient_request_hdr_t req_header;
    memset(&req_header,0,sizeof(req_header));
    memset(&res,0,sizeof(res));
    remote_diag_request_t *request = &(state->request_arr.remote_diag_request[state->current_cmd_no]);
    //remote_diag_response_t *response = &(state->response_arr.remote_diag_response[state->current_cmd_no]);
    res.hdr.res = -1;
    req_header.nodetype = UDS_NODE_TYPE_CAN;
    req_header.type = UDSCLIENT_REQ_OPEN;
    ERROR_CHECK(sizeof(req_header.pid_name) > strlen(PID_NAME_RMTDIA),return -3,
                    "PID_NAME_RMTDIA size(%u) too long!",strlen(PID_NAME_RMTDIA));
    memcpy(req_header.pid_name,PID_NAME_RMTDIA ,strlen(PID_NAME_RMTDIA));
    ERROR_CHECK(sizeof(req_header.net_name) > strlen(request->ecu_unet),return -3,
                    "request->ecu_unet(%s) size(%u) too long!",request->ecu_unet,strlen(request->ecu_unet));
    strcpy(req_header.ecu_name,request->ecu_name);
    DEBUG("req_header.ecu_name : %s",req_header.ecu_name);
    req_header.data_size = 0;
    ret = diag_comm(req_header,NULL,&res,sizeof(UDSClient_request_hdr_t));
    if(ret == ERROR_OK){
        state->current_cmd_state = REMOTE_DIAG_CMD_OPENING;
    }
    if(res.data != NULL)free(res.data);
    return ret;
}


/*****************************************************************************
* 函数名称: remotediag_client_diag
* 函数描述: 远程诊断作客户端诊断，这里调用uds协议栈诊断，并解析出uds应用层响应
* 输入参数: 无
* 输出参数: 无
* 返回参数: ret "0"-uds协议栈诊断正常，"-1"-uds协议栈诊断异常，这里统一认为超时
*****************************************************************************/
int remote_diag_client_req(int netid,char *name,char *net_name,unsigned char *data,unsigned int size ,
                                    unsigned char *res_buf,unsigned int *rsize)
{
    int ret = 0;
    UDSClient_request_t res;
    UDSClient_request_hdr_t req_header;
    memset(&req_header,0,sizeof(req_header));
    memset(&res,0,sizeof(res));
    req_header.nodetype = UDS_NODE_TYPE_CAN;
    req_header.type = UDSCLIENT_REQ_DATA ;
    
    ERROR_CHECK(sizeof(req_header.pid_name) > strlen(PID_NAME_RMTDIA),return -3,
                "PID_NAME_RMTDIA size(%u) too long!",strlen(PID_NAME_RMTDIA));
    memcpy(req_header.pid_name,PID_NAME_RMTDIA ,strlen(PID_NAME_RMTDIA));

    ERROR_CHECK(sizeof(req_header.ecu_name) > strlen(name),return -3,
                "ecu_name size(%u) too long!",strlen(PID_NAME_RMTDIA));
    memcpy(req_header.ecu_name,name ,strlen(name));
    memcpy(req_header.net_name,net_name,strlen(net_name));
    req_header.data_size = size;
    DEBUG("remote_diag_client_req:%s",req_header.ecu_name);

    ret = diag_comm(req_header,data,&res,sizeof(UDSClient_request_hdr_t)+REQUEST_MAX_LEN);
    if(ret == ERROR_OK){
        if(res.data != NULL){
            if(*rsize >= res.hdr.data_size){
                memcpy(res_buf,res.data,res.hdr.data_size); 
                *rsize = res.hdr.data_size;
                WARNN("rsize:%u",*rsize);
                IDUMP("res_buf",res_buf,res.hdr.data_size); 
            }
        }
    }
    if(res.data != NULL)free(res.data);
    return ret;
}


int remote_diag_request_closing(remote_diag_state_t *state)
{   
    int ret = 0;
    UDSClient_request_t res;
    UDSClient_request_hdr_t req_header;
    memset(&req_header,0,sizeof(req_header));
    memset(&res,0,sizeof(res));

    remote_diag_request_t *request = &(state->request_arr.remote_diag_request[state->current_cmd_no]);

    req_header.res = -1;
    req_header.nodetype = UDS_NODE_TYPE_CAN;
    req_header.type = UDSCLIENT_REQ_CLOSE;

    ERROR_CHECK(sizeof(req_header.pid_name) > strlen(PID_NAME_RMTDIA),return -3,
                "PID_NAME_RMTDIA size(%u) too long!",strlen(PID_NAME_RMTDIA));
    memcpy(req_header.pid_name,PID_NAME_RMTDIA ,strlen(PID_NAME_RMTDIA));

    ERROR_CHECK(sizeof(req_header.net_name) > strlen(request->ecu_unet),return -3,
                    "request->ecu_unet(%s) size(%u) too long!",request->ecu_unet,strlen(request->ecu_unet));
    strcpy(req_header.net_name,request->ecu_unet);
    DEBUG("req_header.net_name : %s",req_header.net_name);
    strcpy(req_header.ecu_name,request->ecu_name);
    DEBUG("req_header.ecu_name : %s",req_header.ecu_name);

    req_header.data_size = 0;
    ret = diag_comm(req_header,NULL,&res,sizeof(UDSClient_request_hdr_t));
    if(ret == ERROR_OK){
        state->current_cmd_state = REMOTE_DIAG_CMD_ClOSING;/* 更新当前诊断状态为 REMOTE_DIAG_CMD_ClOSING */
        DEBUG("uds_shut_client,netid:%d\r\n", state->netid);
    }
    if(res.data != NULL)free(res.data);
    return ret;
}

int remote_diag_odx_get_ecu_netn_my(char *ecu_name,uint8_t ecu_name_len,char *netn_name,unsigned *physID,unsigned *respID)
{
    int ret  = 0;
    ERROR_CHECK(ecu_name!=NULL,return -1,"ecu_name == NULL");
    UDSClient_request_t res;
    UDSClient_request_hdr_t req_header;
    memset(&req_header,0,sizeof(req_header));
    memset(&res,0,sizeof(res));
    
    req_header.nodetype = UDS_NODE_TYPE_CAN;
    req_header.type = UDSCLIENT_REQ_NETN_NAME;
    req_header.data_size = 0;
    if(sizeof(req_header.ecu_name) >= ecu_name_len)strncpy(req_header.ecu_name,ecu_name,ecu_name_len);
    
    ret = diag_comm(req_header,NULL,&res,sizeof(UDSClient_request_hdr_t)+NETN_NAME_SIZE);
    if(ret == 0)
    {
        *physID = res.hdr.physid;
        *respID = res.hdr.respid;
        memcpy(netn_name,(char *)res.hdr.net_name,strlen((char *)res.hdr.net_name));
        DEBUG("ECU name:%s physID:%X respID:%X",ecu_name,*physID,*respID); 
    }
    if(res.data != NULL)
    {
        free(res.data);
        res.data = NULL;
    }
    return ret;
}

// int remote_diag_odx_find_ecu_name_by_canid(int ecu_num, char *ecu_name, uint32_t canIDSend, uint32_t canIDRec)
// {
//     int ret = 0;
//     char diag_ecu_name[16] = {0};
//     uint16_t diag_ecu_count = 0;
//     unsigned physID;
//     unsigned respID;
    
//     DEBUG("canIDSend:%x canIDRec:%x ecu_num:%d",canIDSend,canIDRec,ecu_num);
//     for(diag_ecu_count = 1; diag_ecu_count <= ecu_num; diag_ecu_count++)
//     {
//         ret = remote_diag_get_ecu_name_my(diag_ecu_count, diag_ecu_name);
//         if(ret)
//         {
//             ERROR("ecu_name is null! index(%d)",diag_ecu_count);
//             return -1;
//         }

//         ret = remote_diag_odx_get_ecu_netn_my(diag_ecu_name, strlen(diag_ecu_name), &physID, &respID);
//         if(ret)
//         {
//             ERROR("unet port  is null! index(%d)",diag_ecu_count);
//             return -2;
//         }

//         if((physID == canIDSend) && (respID == canIDRec))
//         {
//             ERROR("canIDSend:%x canIDRec:%x",canIDSend,canIDRec);
//             ERROR("physID:%x physID:%x",canIDSend,canIDRec);
//             memcpy(ecu_name,diag_ecu_name,strlen(diag_ecu_name));
//             break;
//         }
//         memset(diag_ecu_name,0,16);
//         physID = 0;
//         respID = 0;
//     }
//     return 0;
// }


/*发送设置 MCU UDS client端参数 */
int remote_diag_odx_request_set_client(char *ecu_name)
{
    int ret = 0;
    UDSClient_request_t res;
    UDSClient_request_hdr_t req_header;
    memset(&req_header,0,sizeof(req_header));
    memset(&res,0,sizeof(res));
    //remote_diag_request_t *request = &(state->request_arr.remote_diag_request[state->current_cmd_no]);
    //remote_diag_response_t *response = &(state->response_arr.remote_diag_response[state->current_cmd_no]);
    res.hdr.res = -1;
    req_header.nodetype = UDS_NODE_TYPE_CAN;
    req_header.type = UDSCLIENT_REQ_OPEN;
    ERROR_CHECK(sizeof(req_header.pid_name) > strlen(PID_NAME_RMTDIA_ODX),return -3,
                    "PID_NAME_RMTDIA size(%u) too long!",strlen(PID_NAME_RMTDIA_ODX));
    memcpy(req_header.pid_name,PID_NAME_RMTDIA_ODX ,strlen(PID_NAME_RMTDIA_ODX));
    // ERROR_CHECK(sizeof(req_header.net_name) <= strlen(request->ecu_unet),return -3,
    //                 "request->ecu_unet(%s) size(%u) too long!",request->ecu_unet,strlen(request->ecu_unet));
    strcpy(req_header.ecu_name,ecu_name);
    DEBUG("req_header.ecu_name : %s",req_header.ecu_name);
    req_header.data_size = 0;
    ret = diag_comm(req_header,NULL,&res,sizeof(UDSClient_request_hdr_t));
    if(ret == ERROR_OK){
        //state->current_cmd_state = REMOTE_DIAG_CMD_OPENING;
    }
    if(res.data != NULL)
    {
        free(res.data);
        res.data = NULL;
    }
    return ret;
}

int remote_diag_odx_request_closing(char *ecu_name)
{   
    int ret = 0;
    UDSClient_request_t res;
    UDSClient_request_hdr_t req_header;
    memset(&req_header,0,sizeof(req_header));
    memset(&res,0,sizeof(res));

    //remote_diag_request_t *request = &(state->request_arr.remote_diag_request[state->current_cmd_no]);

    req_header.res = -1;
    req_header.nodetype = UDS_NODE_TYPE_CAN;
    req_header.type = UDSCLIENT_REQ_CLOSE;

    ERROR_CHECK(sizeof(req_header.pid_name) > strlen(PID_NAME_RMTDIA_ODX),return -3,
                "PID_NAME_RMTDIA size(%u) too long!",strlen(PID_NAME_RMTDIA_ODX));
    memcpy(req_header.pid_name,PID_NAME_RMTDIA_ODX ,strlen(PID_NAME_RMTDIA_ODX));

    // ERROR_CHECK(sizeof(req_header.net_name) <= strlen(request->ecu_unet),return -3,
    //                 "request->ecu_unet(%s) size(%u) too long!",request->ecu_unet,strlen(request->ecu_unet));
    strcpy(req_header.ecu_name,ecu_name);
    DEBUG("req_header.ecu_name : %s",req_header.net_name);

    req_header.data_size = 0;
    ret = diag_comm(req_header,NULL,&res,sizeof(UDSClient_request_hdr_t));
    if(ret == ERROR_OK){
        //state->current_cmd_state = REMOTE_DIAG_CMD_ClOSING;/* 更新当前诊断状态为 REMOTE_DIAG_CMD_ClOSING */
        //INFOR("uds_shut_client,netid:%d\r\n", ret);
    }
    if(res.data != NULL)
    {
        free(res.data);
        res.data = NULL;
    }
    return ret;
}

/*****************************************************************************
* 函数名称: remotediag_client_diag
* 函数描述: 远程诊断作客户端诊断，这里调用uds协议栈诊断，并解析出uds应用层响应
* 输入参数: 无
* 输出参数: 无
* 返回参数: ret "0"-uds协议栈诊断正常，"-1"-uds协议栈诊断异常，这里统一认为超时
*****************************************************************************/
int remote_diag_odx_client_req(int netid,char *name,char *net_name,unsigned char *data,unsigned int size ,
                                    unsigned char *res_buf,unsigned int *rsize)
{
    int ret = 0;
    UDSClient_request_t res;
    UDSClient_request_hdr_t req_header;
    memset(&req_header,0,sizeof(req_header));
    memset(&res,0,sizeof(res));
    req_header.nodetype = UDS_NODE_TYPE_CAN;
    req_header.type = UDSCLIENT_REQ_DATA ;
    
    ERROR_CHECK(sizeof(req_header.pid_name) > strlen(PID_NAME_RMTDIA_ODX),return -3,
                "PID_NAME_RMTDIA size(%u) too long!",strlen(PID_NAME_RMTDIA_ODX));
    memcpy(req_header.pid_name,PID_NAME_RMTDIA_ODX ,strlen(PID_NAME_RMTDIA_ODX));
    
    ERROR_CHECK(sizeof(req_header.ecu_name) > strlen(name),return -3,
                "ecu_name size(%u) too long!",strlen(name));
    memcpy(req_header.ecu_name,name ,strlen(name));
    ERROR_CHECK(sizeof(req_header.net_name) > strlen(net_name),return -3,
                "net_name size(%u) too long!",strlen(net_name));
    memcpy(req_header.net_name,net_name ,strlen(net_name));
    req_header.data_size = size;
    INFOR("remote_diag_client_req:%s",req_header.ecu_name);

    ret = diag_comm(req_header,data,&res,sizeof(UDSClient_request_hdr_t)+REQUEST_MAX_LEN);
    if(ret == ERROR_OK){
        if(res.data != NULL){
            if((*rsize) >= res.hdr.data_size){
                memcpy(res_buf,res.data,res.hdr.data_size); 
                *rsize = res.hdr.data_size;
                WARNN("rsize:%u",*rsize);
                IDUMP("res_buf",res_buf,res.hdr.data_size); 
            }
        }
    }
    if(res.data != NULL)
    {
        free(res.data);
        res.data = NULL;
    }
    return ret;
}


static int shcmd_rmtdiag(unsigned argc, const char **argv)
{   
    int type = 0;
    int index = 0;
    int res = 0;
    
    if(argc >= 1)
    {
        sscanf(argv[0],"%d",&type);
        if(type == 1){
           int num = remote_diag_get_ecu_num();
           sh_print("num : %d\n", num);
        }
        else if (type == 2)
        {
            char name[32]="";
            sscanf(argv[1],"%d",&index);
            res = remote_diag_get_ecu_name_my(index,name);
            sh_print("res : %d\n", res);
            if(res == 0){
                sh_print("name:%s\n",name);
            }
        }
        else if(type == 3){
            char ecu_name[32]="";
            char net_name[32]="";
            strcpy(ecu_name,argv[1]);
            res = remote_diag_get_ecu_netn_my(ecu_name,strlen(ecu_name)+1,net_name);
            sh_print("res : %d\n", res);
            if(res == 0){
                sh_print("net_name:%s\n",net_name);
            }
        }
        else if(type == 4){
            char ecu_name[32]="";
            char net_name[32]="";
            strcpy(ecu_name,argv[1]);
            res = remote_diag_get_ecu_netn_my(ecu_name,strlen(ecu_name)+1,net_name);
            sh_print("res : %d\n", res);
            if(res == 0){
                sh_print("net_name:%s\n",net_name);
            }
        }
    }
	sh_leave(0);

    return 0; 
}

DECLARE_SHCMD(rmtdiag,
    "rmt_diag ",
    "Usage: rmt_diag <type>\n");