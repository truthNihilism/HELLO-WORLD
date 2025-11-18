#include "ModuleUDSClientClientImpl.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "log_038.h"
//#include "log.h"
#include "shell.h"
#include "../../interface/rmtdiag/diag_comm.h"
#include <semaphore.h>
#include <time.h>
#include <pthread.h>
#include <stdbool.h>
#include "error.h"
#include "../../../include/gl_fun_config.h"

#ifdef DOIP_SYN_REQ
/* 所有doip通道相关参数信息 */
static DOIP_CHLCFG_T doip_sys;
/* doip缓存数据操作互斥锁 */
static pthread_mutex_t _chemtx = PTHREAD_MUTEX_INITIALIZER;
/* doip通道参数操作互斥锁 */
static pthread_mutex_t _cfgmtx = PTHREAD_MUTEX_INITIALIZER;

/*************************************************************************
 * function     : doip_cache_is_full
 * description  : 判断doip通道参数缓存区是否存满
 * return        (bool)     true: 缓存区满      false:缓存区未满
 *************************************************************************/
static inline bool doip_cache_is_full()
{
    return (bool)(((doip_sys.put + 1) % OTA_DOIP_MAX_CHL_CACHE_NUMS) == doip_sys.get);
}

/*************************************************************************
 * function     : ota_doip_put_che_dat
 * description  : 缓存doip通道接收数据
 * param         (doip_usr_dat_t*) rsp_data    Doip响应数据
 * return        (int)  0: success  other:faild
 *************************************************************************/
static int ota_doip_put_che_dat(const doip_usr_dat_t *rsp_data)
{
    int ret = 0;
    pthread_mutex_lock(&_chemtx);
    if (doip_cache_is_full())
    {
        log_e(LOG_FOTON, "Doip chnnel 0 (ip: %s) cache overflow!\n", doip_sys.ip);
        ret = -1;
    }
    else
    {
        memset((void *)&doip_sys.cache[doip_sys.put], 0, OTA_DOIP_MAX_USRDAT_SZIE);
        doip_sys.cache[doip_sys.put] = *rsp_data;
        doip_sys.put = (doip_sys.put + 1) % OTA_DOIP_MAX_CHL_CACHE_NUMS;
    }
    pthread_mutex_unlock(&_chemtx);
    return ret;
}
#endif //DOIP_SYN_REQ

static pthread_mutex_t  diag_mutex  = PTHREAD_MUTEX_INITIALIZER;
#define DIAG_MUTEX_LOCK()          pthread_mutex_lock(&diag_mutex)
#define DIAG_MUTEX_UNLOCK()        pthread_mutex_unlock(&diag_mutex)

#define DIAG_CLIENT_RES_TIMEOUT     150     //150ms
#define RESPONSE_MAX_LEN            (4096)
#define REQ_PID_NAME                "tb_tsp"  //PID_NAME_RMTDIA 

UDSClient_request_t Response;
static sem_t diag_sem;

extern uint32_t g_hardtype;
void moduleUDSClient_Response(const uint8_t *res, uint32_t *res_len)
{
    //#ifdef DOIP_SYN_REQ
    if(g_hardtype != HARDWARE_TYPE_P4){
        if(!res || !(*res_len))
        {
            log_e(LOG_FOTON, "ota uds some para is error. res=%p, reslen=%d\n", res, *res_len);
            goto __Exit;
        }

        if ((doip_sys.wait_pid == 0) && (doip_sys.sem == NULL))
        {
            log_i(LOG_FOTON, "no semaphore to post(%p) or invalid wait wait_pid(%#X), recv exit!!!\n", doip_sys.sem, doip_sys.wait_pid);
            goto __Exit;
        }

        UDSClient_request_t *buf = (UDSClient_request_t *)res;

        if(!buf->data || !buf->hdr.data_size)
        {
            log_e(LOG_FOTON, "ota uds some para is error. buf.data=%p, data_size=%d\n", buf->data, buf->hdr.data_size);
            log_e(LOG_FOTON, "buf ecu_name:%s physid:%#x physid:%#x\n", buf->hdr.ecu_name, buf->hdr.physid, buf->hdr.respid);
            goto __Exit;
        }

        DDUMP("req_buf",buf->data, buf->hdr.data_size);

        doip_usr_dat_t usrdat;
        memset((void *)&usrdat, 0, sizeof(doip_usr_dat_t));

        usrdat.pid = buf->hdr.physid;
        usrdat.rid = buf->hdr.respid;
        int udslen = buf->hdr.data_size;

        if((doip_sys.wait_pid != usrdat.pid) && (usrdat.pid))   //TODO check usrdat.pid
        {
            log_e(LOG_FOTON, "diag doip req'ta[%#x] and rsp'sa[%#x] is not match when phy req\n", doip_sys.wait_pid, usrdat.pid);
            goto __Exit;
        }
        else if ((buf->data[0] == 0x7F) && (buf->data[2] == 0x78))
        {
            log_e(LOG_FOTON, "diag doip rsp is pending\n");
            pthread_mutex_lock(&_cfgmtx);
            doip_sys.pending = DOIP_REQ_PENDING;
            pthread_mutex_unlock(&_cfgmtx);
            goto __Exit;
        }
        else
        {
            if (udslen > OTA_DOIP_MAX_USRDAT_SZIE)
            {
                log_e(LOG_FOTON, "recv uds data length too long. udslen=%d, max=%d\n", udslen, OTA_DOIP_MAX_USRDAT_SZIE);
                goto __PostExit;
            }
            memcpy((void *)usrdat.dat, (const void *)buf->data, (usrdat.dlc = udslen));
            goto __SaveExit;
        }
        __SaveExit:
            ota_doip_put_che_dat(&usrdat);
        __PostExit:
            pthread_mutex_lock(&_cfgmtx);
            if (doip_sys.sem)
                sem_post(doip_sys.sem);
            pthread_mutex_unlock(&_cfgmtx);
        __Exit:
            return;
    }
    else if(g_hardtype == HARDWARE_TYPE_P4)
    {
        ERROR_CHECK(res && res_len, return, "Invaild param");
        memset(&Response, 0, sizeof(UDSClient_request_t));
        memcpy(&Response.hdr,res,sizeof(UDSClient_request_hdr_t));
        #if !REQ_DATA_SIZE
        Response.data = NULL;
        #endif
        DEBUG("res pid_name:%s",Response.hdr.pid_name);
        DEBUG("res ecu_name:%s",Response.hdr.ecu_name);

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
        //#if !REQ_DATA_SIZE
        // if(Response.data){
        //     free(Response.data);
        // }
        //if(Response.hdr.res != -5) sem_post(&diag_sem);
        //#endif
        sem_post(&diag_sem);
    }
}

int GetUDSClient_Response_data(uint8_t *res)
{
    if(res == NULL)
    {
        ERROR("res calloc fail");  
        return -1;
    }
    DIAG_MUTEX_LOCK();
    memcpy(res,&Response.hdr,sizeof(UDSClient_request_hdr_t));
    if(Response.hdr.data_size)
    {
        memcpy(res+sizeof(UDSClient_request_hdr_t),Response.data,+Response.hdr.data_size);
    }
    DIAG_MUTEX_UNLOCK();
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
        free(req_buf);  
        ERROR("res_buf calloc fail");
        return -1;  
    }  
    uint32_t res_len = sizeof(UDSClient_request_hdr_t) + res_max_len;  
  
    memcpy(req_buf, (uint8_t *)&req_header, sizeof(UDSClient_request_hdr_t));  
    memcpy(req_buf + sizeof(UDSClient_request_hdr_t), req_data, req_header.data_size); 
    DDUMP("req_buf",req_buf,sizeof(UDSClient_request_hdr_t) + req_header.data_size);

    int ret = 0;
    struct timespec time; 
    sem_init(&diag_sem,0,0);
    DIAG_MUTEX_LOCK();
    Response.hdr.res = 1;//每次申请前赋一个初始值
    DIAG_MUTEX_UNLOCK();
    log_i(LOG_FOTON, "doip nodetype = %d type=%d",req_header.nodetype,req_header.type);
    if((req_header.nodetype == UDS_NODE_TYPE_IP) && (req_header.type == UDSCLIENT_REQ_DATA))
    {
        UDSClient_request_t uds_req;
        memset(&uds_req, 0, sizeof(uds_req));
        memcpy((void *)&uds_req.hdr,(void *)&req_header,sizeof(UDSClient_request_hdr_t));
        #if !REQ_DATA_SIZE
        uds_req.data = res_buf_async;
        #endif
        memcpy(uds_req.data,req_data,req_header.data_size);
        
        ret = moduleUDSClient_RequestDiag_Async_Call((uint8_t *)&uds_req, sizeof(UDSClient_request_t));
        res->hdr.res = ret;
        log_e(LOG_FOTON, "doip nodetype = %d type=%d data=%x-%x-%x- ret=%d",req_header.nodetype,req_header.type,uds_req.data[0],uds_req.data[1],uds_req.data[2],ret);
    }
    else if (!moduleUDSClient_RequestDiag_Block_Call((uint8_t*)req_buf, sizeof(UDSClient_request_hdr_t) + req_header.data_size,  
                                               res_max_len, (uint8_t *)res_buf, &res_len))  
    {  
        if((req_header.type == UDSCLIENT_REQ_DATA) && (strncmp(req_header.ecu_name,UDS_NODE_NAME_TBOX,strlen(UDS_NODE_NAME_TBOX)) != 0))
        {
            clock_gettime(CLOCK_REALTIME, &time);
            /*if(Response.hdr.res == 1)
            {
                time.tv_sec  += DIAG_CLIENT_RES_TIMEOUT/1000;
                time.tv_nsec += (DIAG_CLIENT_RES_TIMEOUT % 1000) * 1000000;
                ret = sem_timedwait(&diag_sem, &time);
                if (ret != 0) 
                {
                    ERROR("client time out %u ms",DIAG_CLIENT_RES_TIMEOUT);
                    return -1;
                }
            }*/ 
            while((Response.hdr.res == -5) || (Response.hdr.res == 1))/*0x78或者初始值*/
            {
                time.tv_sec += 5;
                ret = sem_timedwait(&diag_sem, &time);
                if (ret != 0) ERROR("sem_timedwait 5s timeout, Response.hdr.res:%d\n",Response.hdr.res);
                GetUDSClient_Response_data(res_buf_async);
            }

            if(memcmp(res_buf_async + 1,req_header.pid_name,sizeof(PID_NAME_SIZE)))
            {
                ERROR("pid name inconsistent,%s,%s",&res_buf_async[1],req_header.pid_name);
                return -1;
            }
            if(memcmp(res_buf_async + 65,req_header.ecu_name,sizeof(ECU_NAME_SIZE)))
            {
                ERROR("ecu name inconsistent,%s,%s",&res_buf_async[65],req_header.ecu_name); 
                return -1;
            }
            memcpy(res, res_buf_async, sizeof(UDSClient_request_hdr_t));
            if (res->hdr.data_size) 
            {  
            #if !REQ_DATA_SIZE
                res->data = calloc(1, res->hdr.data_size);  
                if (res->data == NULL) 
                {  
                    ERROR("res->data calloc fail");  
                    free(req_buf);  
                    free(res_buf);  
                    return -1;  
                }  
            #endif
                memcpy(res->data, (res_buf_async) + sizeof(UDSClient_request_hdr_t), res->hdr.data_size);
                WARNN("res->hdr.data_size:%d",res->hdr.data_size);
                IDUMP("res->data",res->data,res->hdr.data_size); 
            }
            DIAG_MUTEX_LOCK();
            #if !REQ_DATA_SIZE
            if(Response.data) free(Response.data);
            #endif
            Response.hdr.res = 0;
            DIAG_MUTEX_UNLOCK();
        }
        else
        {
            DEBUG("res_len:%u", res_len);  
            DDUMP("res_buf",res_buf,res_len);
            memcpy(res, res_buf, sizeof(UDSClient_request_hdr_t)); 
            if (res->hdr.data_size) 
            {  
            #if !REQ_DATA_SIZE
                res->data = calloc(1, res->hdr.data_size);  
                if (res->data == NULL) 
                {  
                    ERROR("res->data calloc fail");  
                    if(req_buf!=NULL){
                        free(req_buf);  
                    }
                    if(res_buf!=NULL){
                        free(res_buf);
                    }  
                    return -1;  
                } 
            #endif
                WARNN("res->hdr.data_size:%u",res->hdr.data_size);
                if(res->hdr.data_size){ 
                    memcpy(res->data, res_buf + sizeof(UDSClient_request_hdr_t), res->hdr.data_size);
                }
            }  
        }
    }else{
        log_e(LOG_FOTON, "RequestDiag fail");
    }  
    if(req_buf!=NULL){
        free(req_buf);  
    }
    if(res_buf!=NULL){
        free(res_buf); // 直接调用 free 而无需检查 NULL  
    }
    return res->hdr.res;  
}


int diag_can_get_ecu_name_my(unsigned char index, char *name)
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
    #if !REQ_DATA_SIZE
    if(res.data != NULL)free(res.data);
    #endif
    return ret;
}



int remote_diag_doip_get_ecu_netn_my(char *ecu_name,uint8_t ecu_name_len,char *netn_name)
{
    int ret  = 0;
    ERROR_CHECK(ecu_name!=NULL,return -1,"ecu_name == NULL");
    UDSClient_request_t res;
    UDSClient_request_hdr_t req_header;
    memset(&req_header,0,sizeof(req_header));
    memset(&res,0,sizeof(res));
    
    req_header.nodetype = UDS_NODE_TYPE_IP;
    req_header.type = UDSCLIENT_REQ_NETN_NAME;
    req_header.data_size = 0;
    if(sizeof(req_header.ecu_name) >= ecu_name_len)strncpy(req_header.ecu_name,ecu_name,ecu_name_len);
    
    ret = diag_comm(req_header,NULL,&res,sizeof(UDSClient_request_hdr_t)+NETN_NAME_SIZE);
    if(ret == 0){
        memcpy(netn_name,(char *)res.hdr.net_name,strlen((char *)res.hdr.net_name));
        DEBUG("ECU name:%s netn_name:%s",ecu_name,netn_name); 
    }
    #if !REQ_DATA_SIZE
    if(res.data != NULL)free(res.data);
    #endif
    return ret;
}


uint8_t diag_can_get_ecu_num(void)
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
    #if !REQ_DATA_SIZE
    if(res.data != NULL)
    {
        free(res.data);
        res.data = NULL;
    }
    #endif
    return ecu_num;
}



/*****************************************************************************
* 函数名称: diag_can_client_req
* 函数描述: 远程诊断作客户端诊断，这里调用uds协议栈诊断，并解析出uds应用层响应
* 输入参数: 无
* 输出参数: 无
* 返回参数: ret "0"-uds协议栈诊断正常，"-1"-uds协议栈诊断异常，这里统一认为超时
*****************************************************************************/
int diag_can_client_req(int netid,char *name,char *net_name,unsigned char *data,unsigned int size ,
                                    unsigned char *res_buf,unsigned int *rsize)
{
    int ret = 0;
    UDSClient_request_t res;
    UDSClient_request_hdr_t req_header;
    memset(&req_header,0,sizeof(req_header));
    memset(&res,0,sizeof(res));
    req_header.nodetype = UDS_NODE_TYPE_CAN;
    req_header.type = UDSCLIENT_REQ_DATA ;
    
    ERROR_CHECK(sizeof(req_header.pid_name) > strlen(REQ_PID_NAME),return -3,
                "REQ_PID_NAME size(%u) too long!",strlen(REQ_PID_NAME));
    memcpy(req_header.pid_name,REQ_PID_NAME ,strlen(REQ_PID_NAME));

    ERROR_CHECK(sizeof(req_header.ecu_name) > strlen(name),return -3,
                "ecu_name size(%u) too long!",strlen(REQ_PID_NAME));
    memcpy(req_header.ecu_name,name ,strlen(name));
    memcpy(req_header.net_name,net_name,strlen(net_name));
    req_header.data_size = size;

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
    #if !REQ_DATA_SIZE
    if(res.data != NULL)
    {
        free(res.data);
        res.data = NULL;    //20250606
    }
    #endif
    return ret;
}


int diag_can_get_ecu_netn_my(char *ecu_name,uint8_t ecu_name_len,char *netn_name,unsigned *physID,unsigned *respID)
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
        if(physID!=NULL){
            *physID = res.hdr.physid;
        }
        if(respID!=NULL){
            *respID = res.hdr.respid;
        }
        memcpy(netn_name,(char *)res.hdr.net_name,strlen((char *)res.hdr.net_name));
        DEBUG("ECU name:%s",ecu_name); 
        if((physID!=NULL) && (respID!=NULL)){
            DEBUG("physID:%X respID:%X",*physID,*respID);
        }
        
    }
    #if !REQ_DATA_SIZE
    if(res.data != NULL)
    {
        free(res.data);
        res.data = NULL;    //20250606
    }
    #endif
    return ret;
}


/*发送设置 MCU UDS client端参数 */
int diag_can_request_set_client(char *ecu_name)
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
    ERROR_CHECK(sizeof(req_header.pid_name) > strlen(REQ_PID_NAME),return -3,
                    "REQ_PID_NAME size(%u) too long!",strlen(REQ_PID_NAME));
    memcpy(req_header.pid_name,REQ_PID_NAME ,strlen(REQ_PID_NAME));
    // ERROR_CHECK(sizeof(req_header.net_name) <= strlen(request->ecu_unet),return -3,
    //                 "request->ecu_unet(%s) size(%u) too long!",request->ecu_unet,strlen(request->ecu_unet));
    strcpy(req_header.ecu_name,ecu_name);
    DEBUG("req_header.ecu_name : %s",req_header.ecu_name);
    req_header.data_size = 0;
    ret = diag_comm(req_header,NULL,&res,sizeof(UDSClient_request_hdr_t));
    if(ret == ERROR_OK){
        //state->current_cmd_state = REMOTE_DIAG_CMD_OPENING;
    }
    #if !REQ_DATA_SIZE
    if(res.data != NULL)
    {
        free(res.data);
        //res.data = NULL;
    }
    #endif
    return ret;
}

int diag_can_request_close(char *ecu_name)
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

    ERROR_CHECK(sizeof(req_header.pid_name) > strlen(REQ_PID_NAME),return -3,
                "REQ_PID_NAME size(%u) too long!",strlen(REQ_PID_NAME));
    memcpy(req_header.pid_name,REQ_PID_NAME ,strlen(REQ_PID_NAME));

    strcpy(req_header.ecu_name,ecu_name);
    DEBUG("req_header.ecu_name : %s",req_header.net_name);

    req_header.data_size = 0;
    ret = diag_comm(req_header,NULL,&res,sizeof(UDSClient_request_hdr_t));
    if(ret == ERROR_OK){
        //state->current_cmd_state = REMOTE_DIAG_CMD_ClOSING;/* 更新当前诊断状态为 REMOTE_DIAG_CMD_ClOSING */
        //INFOR("uds_shut_client,netid:%d\r\n", ret);
    }
    #if !REQ_DATA_SIZE
    if(res.data != NULL)
    {
        free(res.data);
        //res.data = NULL;
    }
    #endif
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
        sh_print("type : %d\n", type);
        if(type == 1){
           int num = diag_can_get_ecu_num();
           sh_print("num : %d\n", num);
        }
        else if (type == 2) //2 1
        {
            char name[32]="";
            sscanf(argv[1],"%d",&index);//1 2 3
            res = diag_can_get_ecu_name_my(index,name);
            sh_print("res : %d\n", res);
            if(res == 0){
                sh_print("name:%s\n",name);
            }
        }
        else if(type == 3){ //3 VCU
            char ecu_name[32]="";   //VCU ABS
            char net_name[32]="";
            strcpy(ecu_name,argv[1]);
            res = diag_can_get_ecu_netn_my(ecu_name,strlen(ecu_name)+1,net_name,NULL,NULL);
            sh_print("res : %d\n", res);
            if(res == 0){
                sh_print("net_name:%s\n",net_name);
            }
        }
        else if(type == 4){ //4 VDCU
            char ecu_name[32]="";
            char net_name[32]="";
            strcpy(ecu_name,argv[1]);
            res = remote_diag_doip_get_ecu_netn_my(ecu_name,strlen(ecu_name)+1,net_name);
            sh_print("res : %d\n", res);
            if(res == 0){
                sh_print("net_name:%s\n",net_name);
            }
        }
        else if(type == 5){
            int ret = 0;
            char net_name[32]="net3";
            char ecu_name[32]="VDCU";
            ret = diag_doip_request_open_client(net_name,ecu_name);
            sh_print("doip open ret:%d\n",ret);
        }
        else if(type == 6){
            int ret = 0;
            char net_name[32]="net3";
            char ecu_name[32]="VDCU";
            unsigned char data[3]={0x22,0x40,0x01};
            ret = diag_doip_client_req(UDS_DIAG_MODE_PHY, net_name, ecu_name, data, sizeof(data));
            sh_print("doip req ret:%d\n",ret);
        }
        else if(type == 7){
            int ret = 0;
            char net_name[32]="net3";
            char ecu_name[32]="VDCU";
            unsigned char data[3]={0x22,0x40,0x02};
            ret = diag_doip_client_req(UDS_DIAG_MODE_PHY, net_name, ecu_name, data, sizeof(data));
            sh_print("doip req ret:%d\n",ret);
        }
        else if(type == 8){
            int ret = 0;
            char net_name[32]="net3";
            char ecu_name[32]="VDCU";
            unsigned char data[3]={0x22,0x40,0x06};
            unsigned char rxbuf[136]={0};
            uint32_t rxlen = sizeof(rxbuf);
            ret = diag_doip_send_recv(UDS_DIAG_MODE_PHY, net_name, ecu_name, 0x0001, data, sizeof(data),rxbuf,&rxlen,5000);
            sh_print("doip req recv ret:%d len=%d Data=%02X %02X %02X %02X\n",ret,rxlen,rxbuf[0],rxbuf[1],rxbuf[2],rxbuf[3]);
        }
        else if(type == 9){
            int ret = 0;
            char net_name[32]="net3";
            char ecu_name[32]="VDCU";
            ret = diag_doip_request_close_client(net_name,ecu_name);
            sh_print("doip close ret:%d\n",ret);
        }
        else if(type == 10){
            int ret = 0;
            int netid = 0;
            char net_name[32]="net2";
            char ecu_name[32]="DKM";
            unsigned physID = 0x752;
            unsigned respID = 0x75A;
            unsigned char data[3]={0x22,0x40,0x01};//4001:40 4002:38 4003:12 4004:8 4006:130
            unsigned char buf[128]={0x22,0x40,0x01};//response buf[0]=0x62:
            unsigned len = sizeof(buf);
            ret = diag_can_get_ecu_netn_my(ecu_name,strlen(ecu_name),net_name,&physID,&respID);
            sh_print("docan req ret0=%d\n",ret);
            ret |= diag_can_request_set_client(ecu_name);
            sh_print("docan req ret1=%d\n",ret);
            ret |= diag_can_client_req(netid,ecu_name,net_name,data,sizeof(data),buf,&len);
            sh_print("docan req ret2=%d\n",ret);
            ret |= diag_can_request_close(ecu_name);
            sh_print("docan req ret=%d,phy=0x%X,resp=0x%X, len=%d data=%02X %02X\n",ret,physID,respID,len,buf[0],buf[1]);
        }
    }
	sh_leave(0);

    return 0; 
}

DECLARE_SHCMD(rmtdiag,
    "rmt_diag ",
    "Usage: rmt_diag <type>\n");

//----------------------------------------------------doip interface----------------------------
int diag_doip_request_open_client(char *net_name, char *ecu_name)
{
    int ret = 0;
    static char namefirst = 0X30;
    UDSClient_request_t res;
    UDSClient_request_hdr_t req_header;
    memset(&req_header,0,sizeof(req_header));
    memset(&res,0,sizeof(res));
    //remote_diag_request_t *request = &(state->request_arr.remote_diag_request[state->current_cmd_no]);
    //remote_diag_response_t *response = &(state->response_arr.remote_diag_response[state->current_cmd_no]);
    res.hdr.res = -1;
    req_header.nodetype = UDS_NODE_TYPE_IP;
    req_header.type = UDSCLIENT_REQ_OPEN;
    ERROR_CHECK(sizeof(req_header.pid_name) > strlen(REQ_PID_NAME),return -3,
                    "REQ_PID_NAME size(%u) too long!",strlen(REQ_PID_NAME));
    memcpy(req_header.pid_name,REQ_PID_NAME ,strlen(REQ_PID_NAME));
    // ERROR_CHECK(sizeof(req_header.net_name) <= strlen(request->ecu_unet),return -3,
    //                 "request->ecu_unet(%s) size(%u) too long!",request->ecu_unet,strlen(request->ecu_unet));
    strcpy(req_header.net_name,net_name);
    strcpy(req_header.ecu_name,ecu_name);
    log_o(LOG_FOTON, "req_header.ecu_name : %s",req_header.ecu_name);
    req_header.data_size = 0;
    ret = diag_comm(req_header,NULL,&res,sizeof(UDSClient_request_hdr_t));
    if(ret == ERROR_OK){
        //state->current_cmd_state = REMOTE_DIAG_CMD_OPENING;
        #ifdef DOIP_SYN_REQ
        if(!ret) doip_sys.linkst |= REMOTE_DIAG_CMD_OPENING;
        #endif
    }else{
        if(ecu_name && (namefirst != ecu_name[0])){
            namefirst = ecu_name[0];
            log_e(LOG_FOTON, " req_header.ecu_name = %s open fail ret=%d",req_header.ecu_name,ret);
        }
    }
    #if !REQ_DATA_SIZE
    if(res.data != NULL)
    {
        free(res.data);
        //res.data = NULL;
    }
    #endif
    return ret;
}

int diag_doip_request_close_client(char *net_name, char *ecu_name)
{
    int ret = 0;
    UDSClient_request_t res;
    UDSClient_request_hdr_t req_header;
    memset(&req_header,0,sizeof(req_header));
    memset(&res,0,sizeof(res));
    //remote_diag_request_t *request = &(state->request_arr.remote_diag_request[state->current_cmd_no]);
    //remote_diag_response_t *response = &(state->response_arr.remote_diag_response[state->current_cmd_no]);
    res.hdr.res = -1;
    req_header.nodetype = UDS_NODE_TYPE_IP;
    req_header.type = UDSCLIENT_REQ_CLOSE;
    ERROR_CHECK(sizeof(req_header.pid_name) > strlen(REQ_PID_NAME),return -3,
                    "REQ_PID_NAME size(%u) too long!",strlen(REQ_PID_NAME));
    memcpy(req_header.pid_name,REQ_PID_NAME ,strlen(REQ_PID_NAME));
    // ERROR_CHECK(sizeof(req_header.net_name) <= strlen(request->ecu_unet),return -3,
    //                 "request->ecu_unet(%s) size(%u) too long!",request->ecu_unet,strlen(request->ecu_unet));
    strcpy(req_header.net_name,net_name);
    strcpy(req_header.ecu_name,ecu_name);
    log_o(LOG_FOTON, "req_header.ecu_name : %s",req_header.ecu_name);
    req_header.data_size = 0;
    ret = diag_comm(req_header,NULL,&res,sizeof(UDSClient_request_hdr_t));
    if(ret == ERROR_OK){
        //state->current_cmd_state = REMOTE_DIAG_CMD_ClOSING;
        #ifdef DOIP_SYN_REQ
        if(!ret) doip_sys.linkst |= REMOTE_DIAG_CMD_ClOSING;
        #endif
    }else{
        log_e(LOG_FOTON, " req_header.ecu_name = %s close fail ret=%d",req_header.ecu_name,ret);
    }
    #if !REQ_DATA_SIZE
    if(res.data != NULL)
    {
        free(res.data);
        //res.data = NULL;
    }
    #endif
    return ret;
}


/*****************************************************************************
* 函数名称: diag_doip_client_req
* 函数描述: 远程诊断作客户端诊断，这里调用uds doip协议栈诊断
* 输入参数: reqmode:[0:phy 1:fun] net_name:网络名称 ecu_name:ECU名称 data:uds数据如10 03 size:uds数据长度
* 输出参数: 0:成功 其它:异常
* 返回参数: ret "0"-uds协议栈诊断正常，"-1"-uds协议栈诊断异常，这里统一认为超时
*****************************************************************************/
int diag_doip_client_req(unsigned char reqmode, char *net_name, char *ecu_name, unsigned char *data, unsigned int size)
{
#if 1
    int ret = 0;
    UDSClient_request_t res;
    static UDSClient_request_t uds_req;
    memset(&uds_req,0,sizeof(uds_req));
    memset(&res,0,sizeof(res));
    uds_req.hdr.nodetype = UDS_NODE_TYPE_IP;
    uds_req.hdr.type = UDSCLIENT_REQ_DATA ;
    ERROR_CHECK(sizeof(uds_req.hdr.pid_name) > strlen(REQ_PID_NAME),return -3,
                "PID_NAME_RMTDIA size(%u) too long!",strlen(REQ_PID_NAME));
    memcpy(uds_req.hdr.pid_name,REQ_PID_NAME ,strlen(REQ_PID_NAME));
    ERROR_CHECK(sizeof(uds_req.hdr.net_name) > strlen(net_name),return -3,
                "net_name size(%u) too long!",strlen(net_name));
    memcpy(uds_req.hdr.net_name,net_name ,strlen(net_name));
    ERROR_CHECK(sizeof(uds_req.hdr.ecu_name) > strlen(ecu_name),return -3,
                "ecu_name size(%u) too long!",strlen(ecu_name));
    memcpy(uds_req.hdr.ecu_name,ecu_name ,strlen(ecu_name));
    ERROR_CHECK(data != NULL,return -3,"data == NULL size=%d",size);
    uds_req.hdr.req_mode = reqmode;
    uds_req.hdr.data_size = size;
    #if !REQ_DATA_SIZE
    uds_req.data = calloc(1,sizeof(UDSClient_request_hdr_t)+uds_req.hdr.data_size);
    #endif
    memcpy(uds_req.data,data,size);
    log_o(LOG_FOTON, "diag doip client req:%s",uds_req.hdr.ecu_name);
    ret = moduleUDSClient_RequestDiag_Async_Call((uint8_t *)&uds_req, sizeof(UDSClient_request_t));
    if(ret == ERROR_OK){
        log_o(LOG_FOTON, "uds_req.hdr.ecu_name = %s doip req ok",uds_req.hdr.ecu_name);
    }else{
        log_e(LOG_FOTON, "uds_req.hdr.ecu_name = %s doip req fail ret=%d",uds_req.hdr.ecu_name,ret);
    }
    #if !REQ_DATA_SIZE
    if(res.data != NULL)
    {
        free(res.data);
        res.data = NULL;
    }
    if(uds_req.data != NULL)
    {
        free(uds_req.data);
    }
    #endif
    return ret;
#else
    int ret = 0;
    UDSClient_request_t res;
    UDSClient_request_hdr_t req_header;
    memset(&req_header,0,sizeof(req_header));
    memset(&res,0,sizeof(res));
    req_header.nodetype = UDS_NODE_TYPE_IP;
    req_header.type = UDSCLIENT_REQ_DATA ;
    ERROR_CHECK(sizeof(req_header.pid_name) > strlen(REQ_PID_NAME),return -3,
                "PID_NAME_RMTDIA size(%u) too long!",strlen(REQ_PID_NAME));
    memcpy(req_header.pid_name,REQ_PID_NAME ,strlen(REQ_PID_NAME));
    ERROR_CHECK(sizeof(req_header.net_name) > strlen(net_name),return -3,
                "net_name size(%u) too long!",strlen(net_name));
    memcpy(req_header.net_name,net_name ,strlen(net_name));
    ERROR_CHECK(sizeof(req_header.ecu_name) > strlen(ecu_name),return -3,
                "ecu_name size(%u) too long!",strlen(ecu_name));
    memcpy(req_header.ecu_name,ecu_name ,strlen(ecu_name));
    ERROR_CHECK(data != NULL,return -3,"data == NULL size=%d",size);
    req_header.req_mode = reqmode;
    req_header.data_size = size;
    INFOR("diag doip client req:%s",req_header.ecu_name);

    ret = diag_comm(req_header,data,&res,sizeof(UDSClient_request_hdr_t)+REQUEST_MAX_LEN);
    if(ret == ERROR_OK){
        log_o(LOG_FOTON, "req_header.ecu_name = %s doip req ok",req_header.ecu_name);
    }else{
        log_e(LOG_FOTON, "req_header.ecu_name = %s doip req fail ret=%d",req_header.ecu_name,ret);
    }
    #if !REQ_DATA_SIZE
    if(res.data != NULL)
    {
        free(res.data);
        res.data = NULL;
    }
    #endif
    return ret;
#endif
}

#ifdef DOIP_SYN_REQ
/************************************************************************* 
 * function     : doip_get_tmout
 * description  : 计算超时时间
 * param         (timespec) *ts
 * param         (uint32_t) tmo  超时时间 单位毫秒
 * return        (*)
*************************************************************************/
static void doip_get_tmout(struct timespec *ts, uint32_t tmo)
{                                                  
    clock_gettime(CLOCK_REALTIME, ts);             
    long secs = tmo/1000;                           
    tmo = tmo%1000;                                 
    tmo = tmo*1000*1000 + ts->tv_nsec;               
    long add = tmo / (1000*1000*1000);              
    ts->tv_sec += (add + secs);                      
    ts->tv_nsec = tmo%(1000*1000*1000);              
}

/*************************************************************************
 * function     : doip_cache_is_empty
 * description  : 判断doip通道参数缓存区是否为空
 * return        (bool)     true: 缓存区空      false:缓存区非空
 *************************************************************************/
static inline bool doip_cache_is_empty()
{
    return (bool)(doip_sys.put == doip_sys.get);
}


/*************************************************************************
 * function     : ota_doip_get_che_dat
 * description  : 获取Doip通道缓存数据
 * param         (doip_usr_dat_t*) rsp_data    Doip响应数据
 * return        (int)  0: success  -1: faild, no data
 *************************************************************************/
static int ota_doip_get_che_dat(doip_usr_dat_t *rsp_data)
{
    int ret = 0;
    pthread_mutex_lock(&_chemtx);
    if (doip_cache_is_empty())
    {
        ret = -1;
    }
    else
    {
        *rsp_data = doip_sys.cache[doip_sys.get];
        doip_sys.get = (doip_sys.get + 1) % OTA_DOIP_MAX_CHL_CACHE_NUMS;
    }
    pthread_mutex_unlock(&_chemtx);
    return ret;
}

/*************************************************************************
 * function     : ota_doip_data_reset
 * description  : doip通道数据重置,在每次发送doip诊断请求前需要重置缓存区
 * return        (int)  0: success  other:faild
 *************************************************************************/
static int ota_doip_data_reset()
{
    pthread_mutex_lock(&_chemtx);
    doip_sys.get = doip_sys.put = 0;
    memset((void *)&doip_sys.cache, 0, sizeof(doip_usr_dat_t) * OTA_DOIP_MAX_CHL_CACHE_NUMS);
    pthread_mutex_unlock(&_chemtx);
    return 0;
}


/*************************************************************************
 * function     : ota_doip_send
 * description  : doip诊断异步请求接口
 * param         (uint8_t) mode           诊断模式
 *                                          1： 功能寻址
 *                                          0： 物理寻址
 * param         (char*) net_name         网络名称
 * param         (char*) ecu_name         ECU名称
 * param         (uint32_t) target_adr    目标逻辑地址
 * param         (uint8_t*) data          请求数据
 * param         (uint32_t) len           请求数据长度
 * return        (DOIP_ERR_EM)  DOIP_OK： success  other: faild
 *************************************************************************/
DOIP_ERR_EM ota_doip_send(uint8_t mode, char *net_name, char *ecu_name, uint32_t target_adr,
                          unsigned char *txbuf, uint32_t txlen)
{
    int ret = DOIP_OK;
    UDSClient_request_t uds_req;
    if((txbuf==NULL)||((txlen==0)||(txlen > REQ_DATA_SIZE)))
    {
        log_e(LOG_FOTON, "doip send param err:txlen=%d",txlen);
    }
    pthread_mutex_lock(&_cfgmtx);
    doip_sys.wait_pid = target_adr;
    doip_sys.sem = NULL;
    doip_sys.pending = DOIP_REQ_NO_PENDING;
    pthread_mutex_unlock(&_cfgmtx);

    ota_doip_data_reset();

    log_i(LOG_FOTON, "doip send to %04X:%s\n", target_adr, doip_sys.ip);

    memset(&uds_req, 0, sizeof(uds_req));

    ERROR_CHECK(sizeof(uds_req.hdr.net_name) > strlen(net_name),return -3,
                "net_name size(%u) too long!",strlen(net_name));
    memcpy(uds_req.hdr.net_name,net_name ,strlen(net_name));
    ERROR_CHECK(sizeof(uds_req.hdr.ecu_name) > strlen(ecu_name),return -3,
                "ecu_name size(%u) too long!",strlen(ecu_name));
    memcpy(uds_req.hdr.ecu_name,ecu_name ,strlen(ecu_name));
    ERROR_CHECK(sizeof(uds_req.hdr.pid_name) > strlen(REQ_PID_NAME),return -3,
                "PID_NAME_RMTDIA size(%u) too long!",strlen(REQ_PID_NAME));
    memcpy(uds_req.hdr.pid_name,REQ_PID_NAME ,strlen(REQ_PID_NAME));

    uds_req.hdr.type = UDSCLIENT_REQ_DATA;
    uds_req.hdr.nodetype = UDS_NODE_TYPE_IP;
    uds_req.hdr.req_mode = mode;
    uds_req.hdr.data_size = txlen;
    memcpy(uds_req.data, txbuf, txlen);

    ret = moduleUDSClient_RequestDiag_Async_Call((uint8_t *)&uds_req, sizeof(UDSClient_request_t));
    if (ret)
    {
        log_e(LOG_FOTON, "doip send api faild. ret=%#X\n", ret);
        ret = DOIP_ERROR;
    }

    return ret;
}

static uint64_t time_msec64(void)
{
    struct timespec now;
    clock_gettime(CLOCK_BOOTTIME, &now);
    return (uint64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

void time_sleep(unsigned ms)
{
    struct timespec time;

    time.tv_sec  = ms / 1000;
    time.tv_nsec = ms % 1000 * 1000000;
    while (nanosleep(&time, &time) < 0 && errno == EINTR);
}

/*************************************************************************
 * function     : ota_doip_recv
 * description  : 异步接收doip诊断数据接口
 * param         (uint32_t*) target_adr         目标逻辑地址
 * param         (uint8_t*) rxbuf               响应数据
 * param         (uint32_t*) rxlen              响应数据长度
 * param         (uint32_t) tmo                 超时时间,单位ms
 * return        (DOIP_ERR_EM)  DOIP_OK： success  other: faild
 *************************************************************************/
DOIP_ERR_EM ota_doip_recv(uint32_t *target_adr,
                          uint8_t *rxbuf, uint32_t *rxlen,
                          uint32_t tmo)
{
    int ret = DOIP_OK;
    doip_usr_dat_t rsp;
    uint32_t maxsie = *rxlen;
    uint8_t pending = 0;
    uint64_t uptime = 0;
    
    *rxlen = 0;
    memset((void*)&rsp, 0, sizeof(doip_usr_dat_t));
    log_e(LOG_FOTON, "doip recv target=%04X\n", *target_adr);

__ReWait:
    uptime = time_msec64() + tmo;
    
    do
    {
        ret = ota_doip_get_che_dat(&rsp);
        if (ret)
            time_sleep(5);
        else
        {
            log_i(LOG_FOTON, "rsp.rid = %04X\n", rsp.rid);
            if (*target_adr == rsp.rid)
            {
                if (rsp.dlc < 1)
                {
                    log_e(LOG_FOTON, "diag doip rsp error len = %d\n", rsp.dlc);
                    ret = DOIP_RESPONSE_ERROR;
                    goto __Exit;
                }

                if (rsp.dat[0] == 0x7F)
                {
                    //WDUMP("nrc dat", rsp.dat, rsp.dlc <= 20 ? rsp.dlc : 20);
                    log_e(LOG_FOTON, "diag doip negative response code:%02X\n", rsp.dat[2]);
                    ret = DOIP_NEGATIVE_RESPONSE;
                    goto __Exit;
                }

                *rxlen = (rsp.dlc > maxsie) ? maxsie: rsp.dlc;
                *target_adr = rsp.rid;
                memcpy((void *)rxbuf, (const void *)rsp.dat, *rxlen);
                goto __Exit;
            }
        }
    } while (time_msec64() < uptime);

    if (ret < 0)
    {
        pthread_mutex_lock(&_cfgmtx);
        pending = doip_sys.pending;
        if(doip_sys.pending) 
        {
            doip_sys.pending = DOIP_REQ_NO_PENDING;
        }
        pthread_mutex_unlock(&_cfgmtx);

        if(pending == DOIP_REQ_PENDING)
        {
            /* 接收到78后的等待时间为P6*Client,规范中为7000ms, 考虑到通信延迟，暂时设置为8000ms */
            tmo = (tmo < 8000) ? 8000: tmo; 
            log_e(LOG_FOTON, "diag doip response 78 , re-wait it...tmo=%u\n", tmo);
            goto __ReWait;
        }

        log_e(LOG_FOTON, "diag doip timeout\n");
        ret = DOIP_TIMEOUT;
        goto __Exit;
    }

__Exit:
    pthread_mutex_lock(&_cfgmtx);
    doip_sys.sem = NULL;
    doip_sys.wait_pid = 0;
    pthread_mutex_unlock(&_cfgmtx);
    return ret;
}

/*************************************************************************
 * function     : diag_doip_send_recv
 * description  : doip诊断同步请求接口
 * param          (uint8_t) mode                诊断模式
 *                                              1： 功能寻址
 *                                              0： 物理寻址
 * param         (char*) net_name               网络名称
 * param         (char*) ecu_name               ECU名称
 * param         (uint16_t) target_adr          目标逻辑地址
 * param         (unsigned char*) txbuf         发送数据
 * param         (uint32_t) txlen               发送数据长度
 * param         (unsigned char*) rxbuf         接收数据
 * param         (uint32_t*) rxlen              接收数据长度
 * param         (uint32_t) tmo                 超时时间,单位ms
 * return        (DOIP_ERR_EM)  DOIP_OK： success  other: faild
 *************************************************************************/
DOIP_ERR_EM diag_doip_send_recv(uint8_t mode, char *net_name, char *ecu_name, 
                               uint32_t target_adr, unsigned char *txbuf, 
                               uint32_t txlen, unsigned char *rxbuf, 
                               uint32_t *rxlen, uint32_t tmo)
{
    int ret = DOIP_OK;
    sem_t doip_sem_req;
    doip_usr_dat_t rsp;
    UDSClient_request_t uds_req;
    uint32_t maxsize = *rxlen;
    uint8_t pending = 0;
    struct timespec ts;
    if((txbuf==NULL)||((txlen==0)||(txlen > REQ_DATA_SIZE)))
    {
        log_e(LOG_FOTON, "doip send recv param err:txlen=%d",txlen);
    }
    *rxlen = 0;
    memset((void*)&rsp, 0, sizeof(doip_usr_dat_t));

    pthread_mutex_lock(&_cfgmtx);

    sem_init((doip_sys.sem = &doip_sem_req), 0, 0);
    doip_sys.wait_pid = target_adr;
    doip_sys.pending = DOIP_REQ_NO_PENDING;
    pthread_mutex_unlock(&_cfgmtx);

    ota_doip_data_reset();

    log_e(LOG_FOTON, "doip send to %04X:%s, len=%d\n", target_adr, doip_sys.ip, txlen);

    memset(&uds_req, 0, sizeof(uds_req));
    ERROR_CHECK(sizeof(uds_req.hdr.net_name) > strlen(net_name),return -3,
                "net_name size(%u) too long!",strlen(net_name));
    memcpy(uds_req.hdr.net_name,net_name ,strlen(net_name));
    ERROR_CHECK(sizeof(uds_req.hdr.ecu_name) > strlen(ecu_name),return -3,
                "ecu_name size(%u) too long!",strlen(ecu_name));
    memcpy(uds_req.hdr.ecu_name,ecu_name ,strlen(ecu_name));

    ERROR_CHECK(sizeof(uds_req.hdr.pid_name) > strlen(REQ_PID_NAME),return -3,
                "PID_NAME_RMTDIA size(%u) too long!",strlen(REQ_PID_NAME));
    memcpy(uds_req.hdr.pid_name,REQ_PID_NAME ,strlen(REQ_PID_NAME));

    uds_req.hdr.type = UDSCLIENT_REQ_DATA;
    uds_req.hdr.nodetype = UDS_NODE_TYPE_IP;
    uds_req.hdr.req_mode = mode;
    uds_req.hdr.physid = target_adr;    //20250929
    uds_req.hdr.data_size = txlen;
    memcpy(uds_req.data, txbuf, txlen);
    
    if((ret = moduleUDSClient_RequestDiag_Async_Call((uint8_t *)&uds_req, sizeof(UDSClient_request_t))))
    {
        log_e(LOG_FOTON, "doip send api faild. ret=%#X\n", ret);
        ret = DOIP_ERROR;
        goto __Exit;
    }
    
__ReWait:
    doip_get_tmout(&ts, tmo);
    do
    {
        ret = sem_timedwait(doip_sys.sem, &ts);
    } while ((ret < 0) && (errno == EINTR));

    if (ret < 0)
    {
        pthread_mutex_lock(&_cfgmtx);
        pending = doip_sys.pending;
        if(doip_sys.pending) 
        {
            doip_sys.pending = DOIP_REQ_NO_PENDING;
        }
        pthread_mutex_unlock(&_cfgmtx);
        if(pending == DOIP_REQ_PENDING)
        {
            /* 接收到78后的等待时间规范中为5000ms */
            tmo = (tmo < (5000-DIAG_CLIENT_RES_TIMEOUT)) ? (5000-DIAG_CLIENT_RES_TIMEOUT): tmo; //20250804
            log_e(LOG_FOTON, "diag doip response 78 , re-wait it...tmo=%u\n", tmo);
            goto __ReWait;
        }
        log_e(LOG_FOTON, "diag doip timeout\n");
        ret = DOIP_TIMEOUT;
        goto __Exit;
    }

    if (ota_doip_get_che_dat(&rsp))
    {
        log_e(LOG_FOTON, "diag doip rsp error\n");
        ret = DOIP_RESPONSE_ERROR;
        goto __Exit;
    }

    if (rsp.dlc < 1)
    {
        log_e(LOG_FOTON, "diag doip rsp error len = %d\n", rsp.dlc);
        ret = DOIP_RESPONSE_ERROR;
        goto __Exit;
    }

    if (rsp.dat[0] == 0x7F)
    {
        //WDUMP("nrc dat", rsp.dat, rsp.dlc <= 20 ? rsp.dlc : 20);
        log_o(LOG_FOTON, "diag doip negative response code:%02X\n", rsp.dat[2]);
        ret = DOIP_NEGATIVE_RESPONSE;
        goto __SaveExit;
    }
    
    if ((rsp.dat[0] != (txbuf[0] + 0x40)))
    {
        //WDUMP("ota_doip_tda", txbuf, txlen);
        //WDUMP("ota_doip_rda", rsp.dat, rsp.dlc <= 20 ? rsp.dlc : 20);
        log_e(LOG_FOTON, "diag doip req&rsp not match,[%02X:%02X]\n", txbuf[0], rsp.dat[0]);
        ret = DOIP_RESPONSE_ERROR;
        goto __Exit;
    }

    
__SaveExit:
    *rxlen = (rsp.dlc > maxsize) ? maxsize: rsp.dlc;
    memcpy((void*)rxbuf, (const void*)rsp.dat, *rxlen);

__Exit:
    pthread_mutex_lock(&_cfgmtx);
    sem_destroy(doip_sys.sem);
    doip_sys.sem = NULL;
    doip_sys.wait_pid = 0;
    pthread_mutex_unlock(&_cfgmtx);
    return ret;
}

/************************************************************************* 
 * function     : diag_doip_link_status
 * description  : 获取链路状态
 * return        (int)
*************************************************************************/
int diag_doip_link_status()
{
    return doip_sys.linkst;
}
#endif //DOIP_SYN_REQ

//----------------------------------------------------doip interface----------------------------