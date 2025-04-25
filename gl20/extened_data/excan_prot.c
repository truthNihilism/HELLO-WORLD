#include <pthread.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <dirent.h>
#include "dir.h"
#include "CANFIFO.h"
#include "init.h"
#include "can.h"
#include "error.h"
#include "param.h"
#include "shell.h"
#include "excan_data.h"
#include "excan_file.h"
#include "emmc.h"


ExDataInfo ex_data_info = {0};
#if EXCAN_GL20_FUNC_ENABLE
static int g_RetState_flag = 0; /*查询扩展数据状态标志*/
static VehicleParam_QueryPar g_QueryPar = {0}; /*查询扩展数据状态参数*/
static int g_SetState_flag = 0; /*设置扩展数据状态标志*/
static char g_SetState_err_msg[64] = {0};   /*设置扩展数据状态错误消息*/
static int canact = 0;
#endif
static char g20_need_ack = 0;        /*2.0平台是否需要ack*/

static ExCan_Cfg_t  ExCanConfig;



CANFIFO_Node CanFrame[MAX_CANFIFO_Nodes_COUNT];

static pthread_mutex_t  exconfig_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define EXCONFIG_LOCK() pthread_mutex_lock(&exconfig_mtx)
#define EXCONFIG_UNLOCK() pthread_mutex_unlock(&exconfig_mtx)

#if EXCAN_GL20_FUNC_ENABLE

static int exData_Resp_Send(unsigned serviceId, unsigned resp,gl20_t *gl20);

int excan_config_load_info(void)
{
    int ret = 0;
	ExCan_Cfg_t exconfig;
	u16 len = sizeof(exconfig);
	memset(&exconfig, 0, sizeof(exconfig));
    ret = read_excancfg_from_emmc((u8*)&exconfig, len);
    if(ret)
	{
		ERROR("ex_config load  fail");
		return -1;
    }
	
	EXCONFIG_UNLOCK();
    memcpy(&ExCanConfig, &exconfig, len);
	EXCONFIG_UNLOCK();
	
	excan_sequenceId_set(ExCanConfig.sequenceId);
	INFOR("excanconfig load ok");
	
	return 0;
}
#endif

int set_excan_file_path(char *path)
{
    int len = 0;
    len = strlen(RT_EX_CACHE_PATH);
    memset(ex_data_info.rt_ex_file_name,0,128);   
    sscanf(path+len,"%14s[0~9]",ex_data_info.rt_ex_file_name);  /*提取文件名*/
    strcat(ex_data_info.rt_ex_file_name, ".asc");
    return 0;
}



char *get_excan_file_name(void)
{
    return ex_data_info.rt_ex_file_name;
}

#if EXCAN_GL20_FUNC_ENABLE
/*
 *  返回扩展数据查询配置
 * */
static int extendData_QueryResp(gl20_t *gl20)
{
    u16 id_n = 0;
    u16 i_u16 = 0;
    int ret;
    
    VehicleParam_CanSerialData t_canids[MAX_IDS_COUNT];

    /*查询发送成功，清空状态查询回复标志*/
    if(gl20->state.exdata_retState_flag == MtSended){
        INFOR("===============send mqtt exdata query success");
        /*状态回复标志清空*/
        g_RetState_flag = 0;
        gl20->state.exdata_retState_flag = NoMtSend;
    }

    /*状态回复标志判断*/
    if(!g_RetState_flag) 
    { 
        return 0; 
    }
    
    /*发送间隔判断*/
    if(time_ms64() - ex_data_info.ex_query_time >= gl20->state.timeout)
    { 
        g_RetState_flag = 0;
        return 0;
    }

    VehicleParam *p_msg_VehicleParam = &gl20->msg.msg_VehicleParam;
    MainParam *p_msg_MainParam =  &gl20->msg.msg_MainParam;
    
    /*ack 发送, 根据需要发送ack*/
    if(g20_need_ack){
        g20_need_ack = 0;
        INFOR("===============ready to send mqtt exdata query ack");
        if(exData_Resp_Send(VehicleParam_ServiceId_UP_CAN_QUERY, VehicleParam_Result_ACK,gl20)){
            ERROR("===============Send exdata query ack error");
            return -1;
        }
        INFOR("===============Send exdata query ack success");
        task_sleep(10);
    }

    INFOR("===============ready to Send exdata query");
    /*初始化结构体msg_VehicleParam*/
    memset(p_msg_VehicleParam, 0, sizeof(VehicleParam));
    /*CommandParam 命令的类型设置， 执行动作*/
    p_msg_VehicleParam->commandParam.commandType = VehicleParam_CommandType_EXECUTION_ACTION;
    /*CommandParam 服务ID设置, canid查询*/
    p_msg_VehicleParam->commandParam.has_serviceId = true;
    p_msg_VehicleParam->commandParam.serviceId = VehicleParam_ServiceId_UP_CAN_QUERY;
    /*CommandParam response result设置, resp*/
    p_msg_VehicleParam->commandParam.has_response = true;
    p_msg_VehicleParam->commandParam.response.result = VehicleParam_Result_SUCCESS;
    /*配置查询设置*/
    p_msg_VehicleParam->has_canConfigSetOrQuery = true;
    
    VehicleParam_CanConfigSetOrQuery *canconfigquery =  &p_msg_VehicleParam->canConfigSetOrQuery;

    
    /*required  int32  type  */
    canconfigquery->type = CFG_RET_STATE;

    EXCONFIG_LOCK();
    /*optional bool open_exdataCAN上报功能状态*/
    if(g_QueryPar.QueryCanOpenCAN){
        canconfigquery->has_canOpenCAN = true;
        canconfigquery->canOpenCAN = ExCanConfig.open_exdata;
    }

    /*optional  int32  cycleTime  配置采样时间, 协议中时间单位为S*/
    if(g_QueryPar.QueryCycleTime){
        canconfigquery->has_cycleTime = true;
        canconfigquery->cycleTime = ExCanConfig.sample_period ;
    }

    /*  canSerial  配置扩展数据过滤id*/
    if(g_QueryPar.QueryCanSerial)
    {
        canconfigquery->canSerial  = t_canids;  //提供写入地址
        canconfigquery->canSerial_count = ExCanConfig.canid_count;
        for(id_n = 0; id_n < ExCanConfig.canid_count ; id_n++)
        {
           canconfigquery->canSerial[id_n].canSerial = ExCanConfig.caninfo[id_n].Canid;
           canconfigquery->canSerial[id_n].channel = ExCanConfig.caninfo[id_n].Port;
           DEBUG("excan_data.candata[%02d].canid is 0x%08x, port :%d", id_n,ExCanConfig.caninfo[id_n].Canid,ExCanConfig.caninfo[id_n].Port);
        }
    }
    EXCONFIG_UNLOCK();
    if(gl20_pb_encode_vehicleparam(gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh),p_msg_VehicleParam))
    {
        ERROR("Encoding vehicleparam failed");
        return -1;
    }

    gl20_pb_set_mainparam_basic(VehicleParamT,gl20->msg.sequenceId, p_msg_MainParam);

    /*Main打包*/
    i_u16 = sizeof(gl20->msg.buf_main);
    if(gl20_pb_encode( gl20->msg.buf_veh, gl20->msg.buf_main, &i_u16,p_msg_MainParam)){
        ERROR("main encode error");
        return -1;
    }

    gl20->state.seq = gl20_get_packid();
    /*mqtt发布*/
    ret = gl20_Mqtt_Publish( ExDataQueryTopic_Tbox, gl20->msg.buf_main, i_u16,
                         1, gl20->state.seq);

    gl20->state.wait = VehicleParam_ServiceId_UP_CAN_QUERY;
    gl20->state.waittime = time_ms64();
    gl20->state.exdata_retState_flag = MtSending;

    if (ret) {
        ERROR("mqtt send error: %d", ret);
        return -1;
    }
    else {
    }
    return -1;
}

/*
 *  response result回复发送
 *  param:
 *      serviceId:      服务ID
 *      resp:           回复结果
 * */
static int exData_Resp_Send(unsigned serviceId, unsigned resp, gl20_t *gl20)
{
    u16 i_u16;
    int ret;
    u8 qos = 0;

    VehicleParam *p_msg_VehicleParam = &gl20->msg.msg_VehicleParam;

    MainParam *p_msg_MainParam =  &gl20->msg.msg_MainParam;


    /*初始化结构体msg_VehicleParam*/
    memset(p_msg_VehicleParam, 0, sizeof(VehicleParam));
    /*CommandParam 命令的类型设置， 执行动作*/
    p_msg_VehicleParam->commandParam.commandType = VehicleParam_CommandType_EXECUTION_ACTION;
    /*CommandParam 服务ID设置, canid设置*/
    p_msg_VehicleParam->commandParam.has_serviceId = true;
    p_msg_VehicleParam->commandParam.serviceId = serviceId;
    /*CommandParam response result设置, resp*/
    p_msg_VehicleParam->commandParam.has_response = true;
    p_msg_VehicleParam->commandParam.response.result = resp;
    /*配置失败，需要添加错误消息*/
    if(resp == VehicleParam_Result_FAILURE){
        /*CommandParam response errorMsg设置, */
        p_msg_VehicleParam->commandParam.response.errorMsg = g_SetState_err_msg;
    }

    if(gl20_pb_encode_vehicleparam(gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh),p_msg_VehicleParam))
    {
        ERROR("Encoding vehicleparam failed");
        return -1;
    }

    gl20_pb_set_mainparam_basic(VehicleParamT,gl20->msg.sequenceId, p_msg_MainParam);

    /*Main打包*/
    i_u16 = sizeof(gl20->msg.buf_main);
    if(gl20_pb_encode( gl20->msg.buf_veh, gl20->msg.buf_main, &i_u16,p_msg_MainParam)){
        ERROR("main encode error");
        return -1;
    }

    if(resp != VehicleParam_Result_ACK){
        gl20->state.seq = gl20_get_packid();
        qos = 1;
    }

    /*mqtt发布, 服务id决定topic*/
    if(serviceId == VehicleParam_ServiceId_UP_CAN_SET){
        ret = gl20_Mqtt_Publish( ExDataSetTopic_Tbox, gl20->msg.buf_main, i_u16,
                             qos, gl20->state.seq);
    }
    else if(serviceId == VehicleParam_ServiceId_UP_CAN_QUERY){
        ret = gl20_Mqtt_Publish( ExDataQueryTopic_Tbox, gl20->msg.buf_main, i_u16,
                             qos, gl20->state.seq);
    }
    else{
        ERROR("unknow serverid: %d", serviceId);
        return -1;
    }

    if (ret) {
        ERROR("mqtt send error: %d", ret);
        return -1;
    }
    else {
    }

    return 0;
}
#endif
#if EXCAN_GL20_FUNC_ENABLE
/*
 *  返回扩展数据设置配置回复
 * */
static int extendData_SetResp(gl20_t *gl20)
{
    /*回复发送成功*/
    if(gl20->state.exdata_setState_flag == MtSended){
        INFOR("===============send mqtt exdata set response success");
        /*状态回复标志清空*/
        g_SetState_flag = NoSet;
        gl20->state.exdata_setState_flag = NoMtSend;
    }
    /*状态回复标志判断*/
    if(!g_SetState_flag){ return 0; }
    /*ack 发送, 根据需要发送ack*/
    if(g20_need_ack){
        g20_need_ack = 0;
        INFOR("===============ready to send mqtt exdata set ack");
        if(exData_Resp_Send(VehicleParam_ServiceId_UP_CAN_SET, VehicleParam_Result_ACK,gl20)){
            ERROR("===============Send exdata set ack error");
            return -1;
        }
        INFOR("===============Send exdata set ack success");
        task_sleep(10);
    }

    INFOR("===============ready to send mqtt exdata set response");
    /*配置结果 发送*/
    if(g_SetState_flag == Seted){
        if(exData_Resp_Send(VehicleParam_ServiceId_UP_CAN_SET, VehicleParam_Result_SUCCESS,gl20)){
            ERROR("Send exdata set respons error");
            return -1;
        }
    }
    else if(g_SetState_flag == SetFail){
        if(exData_Resp_Send(VehicleParam_ServiceId_UP_CAN_SET, VehicleParam_Result_FAILURE,gl20)){
            ERROR("Send exdata set respons error");
            return -1;
        }
    } else{
        INFOR("===============unknow extend data set state, %d", g_SetState_flag);
        return 0;
    }
    gl20->state.wait = VehicleParam_ServiceId_UP_CAN_SET;
    gl20->state.waittime = time_ms64();
    gl20->state.exdata_setState_flag = MtSending;
    return 1;
}


static int VehicleParam_excan_set(gl20_t *gl20)
{
    u16 id_n;
    u16 id_m;
    u8  channel;
    ExCan_Cfg_t  excanset ;
    
    VehicleParam *p_msg_VehicleParam = &gl20->msg.msg_VehicleParam_rec;
    MainParam *p_msg_MainParam = &gl20->msg.msg_MainParam_rec;

    if(!p_msg_VehicleParam  || !p_msg_MainParam)
    {
         ERROR("msg_MainParam or msg_VehicleParam is NULL");
         return -1;
    }
    
    /*判断设置成员是否存在，不存在则错误*/
    if(!p_msg_VehicleParam->has_canConfigSetOrQuery) {
        ERROR("error, UP_CAN_SET have no canConfigSetOrQuery");
        return -1;
    }

    VehicleParam_CanConfigSetOrQuery *canconfigset = &p_msg_VehicleParam->canConfigSetOrQuery;

    /*扩展数据设置查询类型检测，不正确则错误*/
    if(canconfigset->type != CFG_SET){
        ERROR("error, UP_CAN_SET canConfigSetOrQuery type error");
        return -1;
    }
    
    memset(gl20->msg.sequenceId, 0, sizeof(gl20->msg.sequenceId));
    memcpy(gl20->msg.sequenceId, p_msg_MainParam->sequenceId, sizeof(gl20->msg.sequenceId));
    //strcpy(gl20->msg.sequenceId_exdata_up, gl20->msg.sequenceId);

    /*清空配置*/
    memset((void*)&excanset, 0, sizeof(excanset));
    
    /*获取扩展数据sequenceId*/
    strcpy(excanset.sequenceId, gl20->msg.sequenceId);  
    /*设置配置标志*/
    g_SetState_flag = ReadyToSet;

    /*获取扩展数据过滤总id数量*/
    id_n = canconfigset->canSerial_count;
    id_n = id_n <= MAX_IDS_COUNT? id_n: MAX_IDS_COUNT;
    
    INFOR("id_n:%d", id_n);

    /*获取各通道扩展数据过滤id*/
    for(id_m = 0; id_m < id_n; id_m++){
         /*获取通道号*/
        channel = canconfigset->canSerial[id_m].channel;
        if(channel >= MaxCanChannelNum){
            g_SetState_flag = SetFail;
            sprintf(g_SetState_err_msg, "%s,its:%d, max:%d", "channel error", channel, MaxCanChannelNum - 1);
            return 0;
        }
        excanset.caninfo[id_m].Canid =  canconfigset->canSerial[id_m].canSerial;
        excanset.caninfo[id_m].Port  =  canconfigset->canSerial[id_m].channel; 
        INFOR("excan_data.candata[%02d].canid : 0x%08x, port :%d", id_m,excanset.caninfo[id_m].Canid,excanset.caninfo[id_m].Port);
    }
    /*扩展数据打开开关清0*/
    excanset.canid_count = id_n;

    /*判断打开状态*/
    if(!canconfigset->has_canOpenCAN){
        ERROR("ex cfg set has no canOpenCAN, its error");
        g_SetState_flag = SetFail;
        sprintf(g_SetState_err_msg, "%s", "canOpenCAN was miss");
        return -1;
    }

    excanset.open_exdata = canconfigset->canOpenCAN;
    /*扩展数据打开开关赋值*/
    INFOR("canOpenCAN:%s", excanset.open_exdata? "open":"close");

    if(!canconfigset->has_cycleTime) {
        ERROR("ex cfg set has no cycleTime, its error");
        sprintf(g_SetState_err_msg, "%s", "cycleTime was miss");
        g_SetState_flag = SetFail;
        return -1;
    }

    /*获取采样时间, 协议中时间单位为S*/
    excanset.sample_period = canconfigset->cycleTime;

    /*发送周期暂时跟采样周期一致*/
    INFOR("sample period :%d(ms)", excanset.sample_period);
    
    #if 0
    /*清除过滤器*/
    CANFIFO_DeleteNode(&exCanLocalFifoObj);
    /*如果扩展数据配置打开*/
    if(p_msg_VehicleParam->canConfigSetOrQuery.canOpenCAN){
        /*配置扩展数据过滤器*/
        for(id_m = 0; id_m < MaxCanChannelNum; id_m++) {
            CANFIFO_AddNode(&exCanLocalFifoObj, Filt_List,  ex_data_info.id_n[i_u16],
                            ex_data_info.g_canids[i_u16], CANFIFONUM(i_u16, Can_extend_data));
        }
    }
    /*如果扩展数据配置关闭*/
    else{
        /*关闭扩展数据过滤器*/
        for(i_u16 = 0; i_u16 < MaxCanChannelNum; i_u16++){
            CANFIFO_AddNode(&exCanLocalFifoObj, Filt_Type_null,  ex_data_info.id_n[i_u16],
                            ex_data_info.g_canids[i_u16], CANFIFONUM(i_u16, Can_extend_data));
        }
    }
    #endif
    EXCONFIG_LOCK();
    memcpy((void*)&ExCanConfig,(void*)&excanset,sizeof(excanset));
    excan_sequenceId_set(excanset.sequenceId);
    EXCONFIG_UNLOCK();

    /*新任务下发，老任务文件关闭*/
    exfile_close(gl20);

    if(write_excancfg_to_emmc((uint8_t*)&excanset, sizeof(excanset)))
    {
        ERROR("write_excaninfo_to_emmc error");
    }
    else
    {
        INFOR("write_excaninfo_to_emmc ok");
    }

    /*设置配置标志*/
    g_SetState_flag = Seted;
    return 0;

}


/*
 * function:     VehicleParam_excan_query
 * description:  扩展数据退出函数
 * return:       int
 * */
static int VehicleParam_excan_query(gl20_t *gl20)
{
    VehicleParam *p_msg_VehicleParam = &gl20->msg.msg_VehicleParam_rec;
    MainParam *p_msg_MainParam = &gl20->msg.msg_MainParam_rec;
    
    if(!p_msg_VehicleParam  || !p_msg_MainParam)
    {
         ERROR("msg_MainParam or msg_VehicleParam is NULL");
         return -1;
    }

    /*判断设置成员是否存在，不存在则错误*/
    if(!p_msg_VehicleParam->has_canConfigSetOrQuery) {
        ERROR("error, UP_CAN_QUERY have no canConfigSetOrQuery");
        return -1;
    }
    //*扩展数据设置查询类型检测，不正确则错误*/
    if(p_msg_VehicleParam->canConfigSetOrQuery.type != CFG_QUERY){
        ERROR("error, UP_CAN_QUERY canConfigSetOrQuery type error");
        return -1;
    }
    /*扩展数据设置查询参数检测*/
    memset(&g_QueryPar, 0, sizeof(VehicleParam_QueryPar));
    if(p_msg_VehicleParam->canConfigSetOrQuery.has_queryPar){
        memcpy(&g_QueryPar, &p_msg_VehicleParam->canConfigSetOrQuery.queryPar, sizeof(VehicleParam_QueryPar));
    }

    memset(gl20->msg.sequenceId, 0, sizeof(gl20->msg.sequenceId));
    memcpy(gl20->msg.sequenceId, p_msg_MainParam->sequenceId, strlen(p_msg_MainParam->sequenceId));
    g_RetState_flag = 1;
    ex_data_info.ex_query_time = time_ms64();

    return 0;
}

#endif

/*****************************************************************
* Function: get_rec_info
*
* Description:获取接受数据信息
*
* Parameters:
* buf           [in]    扩展数据配置protobuf数据流
* buf_len       [in]    长度
* Return:
*   0:       获取信息正常
*   -1:      获取信息异常
*****************************************************************/
static int get_rec_info(gl20_t *gl20)
{
    VehicleParam *p_msg_VehicleParam = &gl20->msg.msg_VehicleParam_rec;

    g20_need_ack = 0;
    if(p_msg_VehicleParam->commandParam.has_ackRequired && p_msg_VehicleParam->commandParam.ackRequired){
        g20_need_ack = 1;
    }
    /*判断服务号*/
    switch(p_msg_VehicleParam->commandParam.serviceId)
    {
        #if EXCAN_GL20_FUNC_ENABLE
            case VehicleParam_ServiceId_UP_CAN_SET:
                VehicleParam_excan_set(gl20);   /*扩展数据设置服务*/
            break;

            case VehicleParam_ServiceId_UP_CAN_QUERY:
                VehicleParam_excan_query(gl20); /*扩展数据查询服务*/
            break;
        #endif
        case VehicleParam_ServiceId_UP_EX_FILE_CFG: 
             VehicleParam_Exfile_cfg(gl20);  /*扩展数据文件配置*/
        break;

        default:
        break;
    }

    return 0;
}




int ex_mqtt_inpub_data( const unsigned char *payload, unsigned short payload_len, gl20_t *gl20)
{
    
    VehicleParam *p_msg_VehicleParam = &gl20->msg.msg_VehicleParam_rec;
    INFOR("receive excan cmd, serverid:%d",p_msg_VehicleParam->commandParam.serviceId);
    get_rec_info(gl20);
    return 0;
}



#if 0
int ex_handle_sleep(void)
{
    /*保存定时扩展数据信息*/
    ex_cache_save_info(ex_data_info.ex_index_r, ex_data_info.ex_index_w);
    /*关闭保存实时扩展数据文件*/
    if(ex_data_info.rt_ex_fd){
        close(ex_data_info.rt_ex_fd);
        ex_data_info.rt_ex_fd = -1;
    }
    return 0;
}

int ex_handle_poweroff(void)
{
    // send_logout;
    // wait_logout_res;
    /*保存定时扩展数据信息*/
    ex_cache_save_info(ex_data_info.ex_index_r, ex_data_info.ex_index_w);
    /*关闭保存实时扩展数据文件*/
    if(ex_data_info.rt_ex_fd){
        close(ex_data_info.rt_ex_fd);
        ex_data_info.rt_ex_fd = -1;
    }
    return 0;
}
#endif

#if EXCAN_GL20_FUNC_ENABLE
static void
cancb_excanrcv(unsigned event, long arg1, long arg2)
{
    if (event == CANEV_DATA){
        canpdu_t *pdu = CAN_ARGV_PDU(arg1);
        for(int i = 0; i < arg2; i++, pdu = CAN_NEXT_PDU(pdu)){
            //不区分can通道，填写0
           EXCONFIG_LOCK();
           excanfifo_receive(&ExCanConfig, pdu);
           EXCONFIG_UNLOCK();
        }
    }
    else if(event == CANEV_TAG)
    {
        static uint64_t s_time = 0;
        uint64_t current_time;
        current_time = *((uint64_t *)arg1);
        if (0 == s_time)
        {
            s_time = current_time;
        }

        if (canact  && ((current_time - s_time) >= 1000)) //1S
        {
            s_time = current_time;
            EXCONFIG_LOCK();
            excan_data_periodic(&ExCanConfig,s_time); 
            EXCONFIG_UNLOCK();
        }
    }
    else if (event == CANEV_ACTIVE)
    {
        canact = 1;
        INFOR("CAN is active");
    }
    else if (event == CANEV_DEACTIVE)
    {
        canact = 0;
        INFOR("CAN is deactive");
        sync();   //文件刷写
    }

}

DECLARE_CANCB(excanrcv);


void rtExtendData_Save(gl20_t *gl20)
{
	static u64 times = 0;
    static int tick = 0;
    if(canact && (time_msec() - times >= 1000))
    {
        int period, exopen, exmax;
        times = time_msec();
        tick ++;
        EXCONFIG_LOCK();
        period = ExCanConfig.sample_period;
        exopen = ExCanConfig.open_exdata; 
        exmax = ExCanConfig.canid_count;
        EXCONFIG_UNLOCK();

        if(exopen && tick >= period)
        {   
             tick = 0;
             check_rawcan_file(gl20);
             rwcan_data_save(gl20, exmax);
        }
    }
}

#endif


int init_extendData(void)
{
    INIT_INFO("This is extendData module init...v1.0");
    pthread_mutex_init(&exconfig_mtx, NULL);
	memset(&ExCanConfig, 0, sizeof(ExCanConfig));
	excan_data_init();
    excan_file_init();

    return 0;
}


int extended_data_proc(gl20_t *gl20)
{
    int ret = 0;
    #if EXCAN_GL20_FUNC_ENABLE
        static u32 fileZip_timeMS = 0;

        if(getTickTime1ms(fileZip_timeMS) >= 10*1000){
            fileZip_timeMS = getTickTime1ms(0);
            exfile_zip_proc();
        }

        /*扩展数据发送*/
        ret |= extendData_report(gl20);
        /*扩展数据配置查询回复*/
        ret |= extendData_QueryResp(gl20);
        /*扩展数据配置设置回复*/
        ret |= extendData_SetResp(gl20);
    #endif

    /*本地扩展数据文件查询回复*/
     ret |= locExFile_cfgResp(gl20);
    return ret;

}


/* set suspend shell CMD */
static int 
shcmd_excancfg(unsigned argc, const char **argv)
{
    uint16_t inx = 0;
	ExCan_Cfg_t *canconfig = &ExCanConfig;
    caninfo_t *canmsg = NULL;

	if(!canconfig->open_exdata)
	{
	   INFOR( "excan no open ");
	   return 0;
	}
	sh_print("sequenceId : %s\r\n",canconfig->sequenceId);
	sh_print("[inx---canid---port]\r\n");

    for (inx = 0; inx < canconfig->canid_count; inx++)
    {
		canmsg = &canconfig->caninfo[inx];
        if(canmsg->Canid >= 0x7FF)
        sh_print("%03d--0x%08X--%02d\r\n",
			inx + 1, canmsg->Canid, canmsg->Port);
        else 
        sh_print("%03d--0x%03X--%02d\r\n",
			inx + 1, canmsg->Canid, canmsg->Port);
    }
    sh_leave(0);
}

DECLARE_SHCMD(excancfg,
        "excancfg",
        "Usage:excancfg\n"
        "<gl20 excancfg\n");
