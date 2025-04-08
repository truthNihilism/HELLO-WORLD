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
#include "status.h"
#include <pthread.h>
#include "gl20_pb_codec.h"
#include "gl20_carlock.h"
#include "gl20_carlock_bev.h"
#include "gl20_carlock_auth.h"

#define GL20_CARLOCK_PARAMETER_KEY   "commandResponse"    
#define CARLCK_ACK_LIST_MAX 5
static gl20_carlock_ack_t gl20_carlock_ack[CARLCK_ACK_LIST_MAX];
static gl20_carlock_t gl20_carlock;


static pthread_mutex_t gl20_carlock_ack_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define GL20_CARLOCK_ACK_LOCK()          pthread_mutex_lock(&gl20_carlock_ack_mtx)
#define GL20_CARLOCK_ACK_UNLOCK()        pthread_mutex_unlock(&gl20_carlock_ack_mtx)

static pthread_mutex_t gl20_carlock_st_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define GL20_CARLOCK_ST_LOCK()          pthread_mutex_lock(&gl20_carlock_st_mtx)
#define GL20_CARLOCK_ST_UNLOCK()        pthread_mutex_unlock(&gl20_carlock_st_mtx)



#if 0
static ql_mutex_t gl20_carlock_ack_mtx;
#define GL20_CARLOCK_ACK_LOCK() ql_rtos_mutex_lock(gl20_carlock_ack_mtx, QL_WAIT_FOREVER)
#define GL20_CARLOCK_ACK_UNLOCK() ql_rtos_mutex_unlock(gl20_carlock_ack_mtx)

static ql_mutex_t gl20_carlock_st_mtx;
#define GL20_CARLOCK_ST_LOCK() ql_rtos_mutex_lock(gl20_carlock_st_mtx, QL_WAIT_FOREVER)
#define GL20_CARLOCK_ST_UNLOCK() ql_rtos_mutex_unlock(gl20_carlock_st_mtx)
#endif

static list_t     gl20_carlock_ack_free_lst;
static list_t     gl20_carlock_ack_real_lst;
static list_t     gl20_carlock_ack_trans_lst;
void gl20_carlk_set_vtype(uint8_t value)
{

    
}
gl20_carlock_t* gl20_carlk_get_carlock_ptr(void)
{
    return &gl20_carlock;
    
}

void gl20_carlk_set_wait_resp(uint8_t cmd,uint8_t wait_times)
{
    
    gl20_carlock.wait_resp = cmd;
    if(cmd != CARLOCK_COMMAND_CHARGELOCK)
    {
        gl20_carlock.wait_resp_cycle_on = wait_times;
        
    }
    INFOR("car lock set response result wait flag(%u),wait_times(%u)!",cmd,wait_times);
    if(param_set_by_id_u64(PARA_CFG_GL20_CARLOCK_WAIT_RESP,cmd,0) || param_set_by_id_u64(PARA_CFG_GL20_CARLOCK_WAIT_TIMES,wait_times,0))
    {
        ERROR("Fail to save car lock set response result wait flag to configfile");
    }
}

void gl20_carlk_save_sequenceId(char *sequenceId,uint8_t size)
{
    
    if(sizeof(gl20_carlock.sequenceId) < size)
    {
        ERROR("rx sequenceId size(%u) > gl20_carlock->sequenceId size(%u)",size,sizeof(gl20_carlock.sequenceId));
        memcpy(gl20_carlock.sequenceId,sequenceId,sizeof(gl20_carlock.sequenceId));
    }
    else memcpy(gl20_carlock.sequenceId,sequenceId,size);
    
    INFOR("car lock rx tsp2.0 sequenceId(%s)!",sequenceId);
    if(param_set_by_id_string(PARA_CFG_GL20_CARLOCK_SEQID,sequenceId,0))
    {
        ERROR("Fail to save gl20 carlock sequenceId to cfg file");
    }
}

void gl20_carlock_debug_ack(uint8_t ack)
{
    switch(ack)
    {
        case PB_CARLK_ACK_ACTIVE_OK :
        {
            INFOR("car lock set response result:active success!"); break;
        }
        case PB_CARLK_ACK_INACITVE_OK :
        {
            INFOR("car lock set response result:inactive success!"); break;
        }
        case PB_CARLK_ACK_LOCK_OK :
        {
            INFOR("car lock set response result:loced success!"); break;
        }
        case PB_CARLK_ACK_UNLOCK_OK :
        {
            INFOR("car lock set response result:unlocked success!"); break;
        }
        case PB_CARLK_ACK_ACTIVERM_OK :
        {
            INFOR("car lock set response result:Anti dismantle active success!"); break;
        }
        case PB_CARLK_ACK_INACTIVERM_OK :
        {
            INFOR("car lock set response result:Anti dismantle inactive success!"); break;
        }
        case PB_CARLK_ACK_LIMIT_OK :
        {
            INFOR("car lock set response result:limit speed success!"); break;
        }
        case PB_CARLK_ACK_ACTIVE_FAIL :
        {
            INFOR("car lock set response result:active failure!"); break;
        }
        case PB_CARLK_ACK_INACITVE_FAIL :
        {
            INFOR("car lock set response result:inactive failure!"); break;
        }
        case PB_CARLK_ACK_LOCK_FAIL :
        {
            INFOR("car lock set response result:loced failure!"); break;
        }
        case PB_CARLK_ACK_UNLOCK_FAIL :
        {
            INFOR("car lock set response result:unlocked failure!"); break;
        }
        case PB_CARLK_ACK_ACTIVERM_FAIL :
        {
            INFOR("car lock set response result:Anti dismantle active failure!"); break;
        }
        case PB_CARLK_ACK_INACTIVERM_FAIL :
        {
            INFOR("car lock set response result:Anti dismantle inactive failure!"); break;
        }
        case PB_CARLK_ACK_LIMIT_FAIL :
        {
            INFOR("car lock set response result:limit speed failure!"); break;
        }
        case PB_CARLK_ACK_COMMAND_STORE :
        {
            INFOR("car lock set response result:command store!"); break;
        }
        case PB_CARLK_ACK_STATE_NOT :
        {
            INFOR("car lock set response result: Condition not met!"); break;
        }
        default: 
        {
            INFOR("car lock set response result:other ack(%u)!",ack); break;
        }
    }

}
void gl20_carlock_debug_cmd(uint8_t cmd)
{
    switch(cmd)
    {
        case CARLOCK_COMMAND_ACTIVE :
        {
            INFOR("rx tsp2.0 car lock cmd(%02X): ACTIVE !",cmd); break;
        }
        case CARLOCK_COMMAND_INACTIVE :
        {
            INFOR("rx tsp2.0 car lock cmd(%02X): INACTIVE !",cmd); break;
        }
        case CARLOCK_COMMAND_LOCK :
        {
            INFOR("rx tsp2.0 car lock cmd(%02X): LOCK !",cmd); break;
        }
        case CARLOCK_COMMAND_UNLOCK :
        {
            INFOR("rx tsp2.0 car lock cmd(%02X): UNLOCK !",cmd); break;
        }
        case CARLOCK_COMMAND_ACTIVERM :
        {
            INFOR("rx tsp2.0 car lock cmd(%02X): Anti_Dismantle ACTIVE !",cmd); break;
        }
        case CARLOCK_COMMAND_INACTIVERM :
        {
            INFOR("rx tsp2.0 car lock cmd(%02X):  Anti_Dismantle INACTIVE !",cmd); break;
        }
        case CARLOCK_COMMAND_CHARGELOCK :
        {
            INFOR("rx tsp2.0 car lock cmd(%02X): CHARGE LOCK !",cmd); break;
        }
        case CARLOCK_COMMAND_HIGHVOLLOCK :
        {
            INFOR("rx tsp2.0 car lock cmd(%02X): HIGHVOL LOCK !",cmd); break;
        }
        case CARLOCK_COMMAND_RESET :
        {
            INFOR("rx tsp2.0 car lock cmd(%02X): RESET !",cmd); break;
        }
        case CARLOCK_COMMAND_LIMIT0 :
        {
            INFOR("rx tsp2.0 car lock cmd(%02X): LIMIT0!",cmd); break;
        }
        case CARLOCK_COMMAND_LIMIT5 :
        {
            INFOR("rx tsp2.0 car lock cmd(%02X): LIMIT5!",cmd); break;
        }
        case CARLOCK_COMMAND_LIMIT10 :
        {
            INFOR("rx tsp2.0 car lock cmd(%02X): LIMIT10!",cmd); break;
        }
        case CARLOCK_COMMAND_LIMIT20 :
        {
            INFOR("rx tsp2.0 car lock cmd(%02X): LIMIT20!",cmd); break;
        }
        default: 
        {
            ERROR("rx tsp2.0 car lock cmd:other cmd(%02x)!",cmd); break;
        }
    }

}
void gl20_carlock_set_ack(uint8_t ack,char* sequenceId,uint8_t size)
{
    gl20_carlock_ack_t *rpt;
    list_t *node;

    GL20_CARLOCK_ACK_LOCK();
       if ((node = list_get_head(&gl20_carlock_ack_free_lst)) == NULL)
    {
        if ((node = list_get_head(&gl20_carlock_ack_real_lst)) == NULL)
        {
            /* it should not be happened */
            ERROR("BIG ERROR: no buffer to use.");
            while (1);
        }
    }
    
    rpt = list_entry(node, gl20_carlock_ack_t, link);
       
    if((!sequenceId) || (size > sizeof(rpt->sequenceId)))
    {
        ERROR("sequenceId is null or size is error");
        GL20_CARLOCK_ACK_UNLOCK();
        return;
    }
    
    memcpy(rpt->sequenceId,sequenceId,size);
    rpt->ack = ack;
    rpt->list = &gl20_carlock_ack_real_lst;
    list_add_tail(&gl20_carlock_ack_real_lst, node);
    GL20_CARLOCK_ACK_UNLOCK();
    
    gl20_carlock_debug_ack(ack);
}
gl20_carlock_ack_t *
gl20_carlock_get_ack_pack(void)
{
    list_t *node;

    GL20_CARLOCK_ACK_LOCK();
    if ((node = list_get_head(&gl20_carlock_ack_trans_lst)) != NULL)
    {
        ERROR("WARNING gl20_trans_lst is not release!");
        list_add_head(&gl20_carlock_ack_real_lst, node);
    }
    
    if ((node = list_get_head(&gl20_carlock_ack_real_lst)) == NULL)
    {
        /* if gl20_realtm_lst and gl20_delay_lst are both empty,load data from cache file */
        
    }
    GL20_CARLOCK_ACK_UNLOCK();
    return node == NULL ? NULL : list_entry(node, gl20_carlock_ack_t, link);
}


void gl20_carlock_reset_timer(gl20_carlock_t *gl20_carlock)
{
    gl20_carlock->timeout = 0;
    gl20_carlock->auth_repeat = 0;
    gl20_carlock->auth_reseq_timer = 0;
    memset(&gl20_carlock->cantx, 0x00, sizeof(gl20_carlock->cantx));
    
    if((gl20_carlock->step != PB_CARLOCK_STEP_HANDSHAKE_OK)\
    && (gl20_carlock->step != PB_CARLOCK_STEP_WAITRES))
    {
        gl20_carlock->step =PB_CARLOCK_STEP_IDLE;
    }
    INFOR("gl20 carlock reset timer!");
}
#if 0
void gl20_carlock_cantx(gl20_carlock_t *gl20_carlock)
{
    int ret = 0;
    if(gl20_carlock->cantx.repeat > 0)
    {
        ret = can_send(gl20_carlock->cantx.pdu.port,gl20_carlock->cantx.pdu.msid,
            gl20_carlock->cantx.pdu.da08,gl20_carlock->cantx.pdu.size);
        if(ret)
        {
            ERROR("gl20 carlock send can msg is fail!,ret = %d", ret);
            gl20_carlock->cantx.timeout = CARLOCK_CANTX_TIMEOUT + time_msec();
            gl20_carlock->cantx.repeat--; //发送失败也要递减发送计数！！！！
            if(gl20_carlock->cantx.done != NULL)
            {
                gl20_carlock->cantx.done(-1,(void*)gl20_carlock);
            }
        }
        else
        {
            INFOR("car lock send can msg brs(%u) id(0x%x)",gl20_carlock->cantx.pdu.brs,gl20_carlock->cantx.pdu.id);
            IDUMP("car lock send can msg:",gl20_carlock->cantx.pdu.da08,gl20_carlock->cantx.pdu.size);
            gl20_carlock->cantx.timeout = gl20_carlock->cantx.cycle + time_msec();
            gl20_carlock->cantx.repeat--;
            if(gl20_carlock->cantx.done != NULL)
            {
                gl20_carlock->cantx.done(0,(void*)gl20_carlock);
            }
        }
    }
}
#else 
void gl20_carlock_cantx(gl20_carlock_t *gl20_carlock)
{
    int ret = 0;
    if(gl20_carlock->cantx.repeat > 0)
    {
        mpu_can_bc_msg_t can_bc_msg;
        memset(&can_bc_msg,0,sizeof(can_bc_msg));
        can_bc_msg.pdu.msid = gl20_carlock->cantx.pdu.msid;
        can_bc_msg.pdu.size = gl20_carlock->cantx.pdu.size;
        can_bc_msg.pdu.port = gl20_carlock->cantx.pdu.port;
        memcpy(can_bc_msg.pdu.da08,gl20_carlock->cantx.pdu.da08,gl20_carlock->cantx.pdu.size);

        can_bc_msg.send_type = MSG_SENDTYPE_EVENT;
        can_bc_msg.fast_reption = gl20_carlock->cantx.pdu.repeat;
        can_bc_msg.fast_cycle = gl20_carlock->cantx.pdu.cycle;
        ret = can_bc_updata_msg(BC_MSG_REG_MSG,(const void *)&can_bc_msg ,sizeof(can_bc_msg));
        if(ret)
        {
            gl20_carlock->cantx.timeout = CARLOCK_CANTX_TIMEOUT + time_msec();
            gl20_carlock->cantx.repeat--; //发送失败也要递减发送计数！！！！
            if(gl20_carlock->cantx.done != NULL)
            {
                gl20_carlock->cantx.done(-1,(void*)gl20_carlock);
            }

            ERROR("gl20 carlock send can msg is fail! can id(0x%x),ret:(%d).Err: %s, errno(%d)\n",gl20_carlock->cantx.pdu.id,ret, strerror(errno), errno);
        }
        else
        {
            gl20_carlock->cantx.timeout = gl20_carlock->cantx.cycle + time_msec();
            gl20_carlock->cantx.repeat --;
            if(gl20_carlock->cantx.done != NULL)
            {
                gl20_carlock->cantx.done(0,(void*)gl20_carlock);
            }

            INFOR("car lock send can msg brs(%u) id(0x%x)",gl20_carlock->cantx.pdu.brs,gl20_carlock->cantx.pdu.id);
            IDUMP("car lock send can msg:",gl20_carlock->cantx.pdu.da08,gl20_carlock->cantx.pdu.size);
        }   
    }
}

#endif

void gl20_carlock_repeat_cantx(gl20_carlock_t *gl20_carlock)
{
    if((gl20_carlock->cantx.repeat > 0)
        && (!time_left(gl20_carlock->cantx.timeout)))
    {
        INFOR("gl20_carlock_repeat_cantx CAN SEND");
        gl20_carlock_cantx(gl20_carlock);
    }
}


void gl20_carlock_timeout(gl20_carlock_t *gl20_carlock)
{
    if((gl20_carlock->timeout > 0)
        && (!time_left(gl20_carlock->timeout)))
    {
        INFOR("gl20 carlock ex timeout!");
        
        
        switch(gl20_carlock->step)
        {
            case PB_CARLOCK_STEP_AUTH_REQ_SEED:
            case PB_CARLOCK_STEP_AUTH_WAIT:
            
            {//认证超时
                ERROR("gl20 carlock waiting auth is timeout!");
                gl20_carlock_set_ack(PB_CARLK_ACK_AUTH_TIMEOUT,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
            }
            break;
            default:

            break;
        }
        gl20_carlock_reset_timer(gl20_carlock);
    }
}

void gl20_carlock_repeat_auth(gl20_carlock_t *gl20_carlock)
{
    if((gl20_carlock->auth_repeat)
        && (gl20_carlock->auth_reseq_timer > 0)
        && (!time_left(gl20_carlock->auth_reseq_timer)))
    {
        gl20_carlock->auth_repeat --;
        INFOR("car lock repeat auth request!");
        gl20_carlock_bev_repeat_auth(gl20_carlock);
    }

    if((gl20_carlock->auth_repeat == 0) /**/
        && (gl20_carlock->auth_reseq_timer > 0)
        && (!time_left(gl20_carlock->auth_reseq_timer)))
    {
      /*重新认证请求多次，认证请求均超时无响应，则返回平台设备拆除状态*/
        if(gl20_carlock->step == PB_CARLOCK_STEP_HANDSHAKE_REQ_SEED)
        {
            gl20_carlock->st.engine_disconnect = 1;
        }
        else if((gl20_carlock->step == PB_CARLOCK_STEP_AUTH_REQ_SEED) || (gl20_carlock->step == PB_CARLOCK_STEP_AUTH_WAIT))
        {/*重新认证请求多次，认证请求均超时无响应，则返回平台认证超时错误*/
            gl20_carlock_set_ack(PB_CARLK_ACK_AUTH_TIMEOUT,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
        }
        gl20_carlock_reset_timer(gl20_carlock);
    }
}

#if 0
void gl20_carlock_on_timer(gl20_carlock_t *gl20_carlock)
{
    if((gl20_carlock->on_timer > 0)
        && (!time_left(gl20_carlock->on_timer)))
    {//在on档上电n秒后，执行on档off期间缓存的指令或其它业务
        INFOR("car lock on timer out %u!",gl20_carlock->on_timer);
        if(!gl20_carlock_bev_cache_cmd_execute(gl20_carlock))
        {
            gl20_carlock->on_timer = 0;
        }   
        
    }
}
#endif

void gl20_carlock_usr_timer(gl20_carlock_t *gl20_carlock)
{
    if((gl20_carlock->usr_timer > 0)
        && (!time_left(gl20_carlock->usr_timer)))
    {//执行例如限速配置指令下发或者其它业务的超时处理
        INFOR("car lock usr timer out %u!",gl20_carlock->usr_timer);
        gl20_carlock_bev_limit_cmd_timeout(gl20_carlock);
        gl20_carlock->usr_timer = 0;  
        
    }
}

int gl20_carlock_timer(void)
{
    GL20_CARLOCK_ST_LOCK();
    gl20_carlock_timeout(&gl20_carlock);
    gl20_carlock_repeat_cantx(&gl20_carlock);
    gl20_carlock_repeat_auth(&gl20_carlock);
    // gl20_carlock_on_timer(&gl20_carlock);
    gl20_carlock_usr_timer(&gl20_carlock);
    GL20_CARLOCK_ST_UNLOCK();
    return 0;
}


int gl20_carlock_qcom_msg_decode(uint32_t msgid,
    uint8_t* msg,uint8_t size, uint8_t seq)
{
    //GL20_CARLOCK_ST_LOCK();
    return gl20_carlock_bev_qcom_msg_decode(msgid,msg,size,seq,&gl20_carlock);
    //GL20_CARLOCK_ST_UNLOCK();
    // return 0;
}

    

/* ------------------CAN callback------------------- */
static void
cancb_gl20_carlockcan(unsigned event, long arg1, long arg2)
{
    static unsigned char val = 0;   
    if (event == CANEV_DATA)
    {
        canpdu_t *pdu = CAN_ARGV_PDU(arg1);
        for(int i = 0; i < arg2; i++, pdu = CAN_NEXT_PDU(pdu)){
            //请不要在这里加锁，gl20_carlock状态在cansend的时可能会阻塞50ms,
            gl20_carlock_bev_can_cb(pdu,&gl20_carlock);
            
        }
    }
    else if (event == CANEV_ACTIVE)
    {
        //canact = 1;
        //INFOR("CAN is active");
    }
    else if (event == CANEV_DEACTIVE)
    {
        //canact = 0;
        set_pms_can_carkss(0);
        //ERROR("CAN is deactive");
    }
    else if (event == CANEV_TAG)
    {
        if(!arg2)return;
        canpdu_t *pdu = CAN_ARGV_PDU(arg2);
        if(pdu->msid == 0xFFFFFFFF)
        {
            if(val != get_carlock_result_st())
            {
                val = get_carlock_result_st();
                if(val)
                {
                    // IDUMP("recv data: ",pdu->da08,pdu->size) ;
                    // INFOR("recv data RESULT:%d ",val) ;
                    XPCCALL_Thread_Create(carlock_get_execute_result);
                }
                INFOR("recv data RESULT:%d ",val) ;
            }
        }
    }
    else
    {
        //do nothing
    }
    return;
}
DECLARE_CANCB(gl20_carlockcan);

void gl20_carlock_rec_handle(VehicleParam *p_msg_VehicleParam,MainParam *p_msg_MainParam)
{
    uint8_t i;
    VehicleParam_CommandParam *commandparam = &p_msg_VehicleParam->commandParam;
    VehicleParam_Parameter *item = NULL;
    
    for (i = 0; i < commandparam->parameters_count; i++)
    {
        item = &commandparam->parameters[i];

        if (item != NULL)
        {
            gl20_carlock_debug_cmd((uint8_t)item->intVal);
            GL20_CARLOCK_ST_LOCK();
            gl20_carlock_bev_rec_handle(&gl20_carlock,item->intVal,p_msg_MainParam->sequenceId,strlen(p_msg_MainParam->sequenceId));
            GL20_CARLOCK_ST_UNLOCK();
        }
    }
}


static int gl20_carlock_response_set(VehicleParam_Response *des,VehicleParam_Parameter *veh_Parameter,gl20_carlock_ack_t *ack)
{
    VehicleParam_Response *pobj = des;

    if (pobj)
    {
        if (ack->ack == PB_CARLK_ACK_ACTIVE_OK ||
            ack->ack == PB_CARLK_ACK_INACITVE_OK ||
            ack->ack == PB_CARLK_ACK_LOCK_OK ||
            ack->ack == PB_CARLK_ACK_UNLOCK_OK ||
            ack->ack == PB_CARLK_ACK_ACTIVERM_OK ||
            ack->ack == PB_CARLK_ACK_INACTIVERM_OK ||
            ack->ack == PB_CARLK_ACK_LIMIT_OK ||
            ack->ack == PB_CARLK_ACK_RESET)
        {
            
            pobj->result = VehicleParam_Result_SUCCESS;
            INFOR("car lock response tsp20,VehicleParam_Result_SUCCESS(%u) ",pobj->result);
        }
        else if (ack->ack == PB_CARLK_ACK_COMMAND_STORE)
        {
            pobj->result = VehicleParam_Result_ING;
            INFOR("car lock response tsp20,VehicleParam_Result_ING(%u) ",pobj->result);
        }
        else
        {
            pobj->result = VehicleParam_Result_FAILURE;
            INFOR("car lock response tsp20,VehicleParam_Result_FAILURE(%u) ",pobj->result);
        }
        
        {
            pobj->parameters = veh_Parameter;
            
            if(pobj->parameters == NULL)
		    {
		        ERROR("malloc parameters failed");
		        return -1;
		    }
            
            memset(pobj->parameters,0,sizeof(VehicleParam_Parameter));
            pobj->parameters_count = 1;
            pobj->parameters->key = GL20_CARLOCK_PARAMETER_KEY;
            pobj->parameters->has_intVal = 1;
            pobj->parameters->intVal = ack->ack;
            INFOR("car lock %s tsp20,ack(%02X) ",pobj->parameters->key,pobj->parameters->intVal);
        }
    }   
    return 0;
}

static int gl20_carlock_CommandParam_set(VehicleParam_CommandParam *des,VehicleParam_Parameter *veh_Parameter,gl20_carlock_ack_t *ack)
{  
    VehicleParam_CommandParam *pobj = des;
    
    if (pobj)
    {
        if (gl20_VehicleParam_CommandParam_set(pobj,
            VehicleParam_ServiceId_GENERAI_LOCK_SPEED,
            VehicleParam_CommandType_EXECUTION_ACTION,
            1))
        {
            ERROR("gl20 transmitData CommandParam set error");
            return -1;
        }
            
        if (gl20_carlock_response_set(&pobj->response,veh_Parameter,ack))
        {
            ERROR("gl20 vehicleParam CommandParam response set error");
            return -1;
        }
        
        pobj->has_response = 1;
    }   
    return 0;
}
int gl20_carlock_transmit_data_set(VehicleParam *p_msg_VehicleParam,uint8_t *buf_veh,uint16_t buf_len,gl20_carlock_ack_t *ack)
{
    int ret = 0;
    VehicleParam_Parameter vhe_Parameter;
    
	if (p_msg_VehicleParam)
    {
        memset(p_msg_VehicleParam,0,sizeof(VehicleParam));
        /* commandParam */
        if (gl20_carlock_CommandParam_set(&p_msg_VehicleParam->commandParam,&vhe_Parameter,ack))
        {
            ERROR("geelypb transmitData CommandParam set error");
            return -1;
        }
        
        /* basicParam */
        p_msg_VehicleParam->basicParam.vehicleType = VehicleParam_VehicleType_COMMERCIAL_CAR;
        p_msg_VehicleParam->basicParam.IsEV = 1;
        p_msg_VehicleParam->has_basicParam = 1;

         /* TransmitData 结构打包 */
        ret = gl20_pb_encode_vehicleparam(buf_veh,buf_len,p_msg_VehicleParam);
         
        return ret;
	}
	
	return -1;
}
int gl20_carlock_set_pack(gl20_t *gl20,gl20_carlock_ack_t *ack)
{
    uint16_t len;
    MainParam *p_msg_MainParam = &gl20->msg.msg_MainParam;
    
    memset(p_msg_MainParam,0,sizeof(MainParam));

    gl20_pb_set_mainparam_basic(VehicleParamT,ack->sequenceId, p_msg_MainParam);

    if (gl20_carlock_transmit_data_set(&gl20->msg.msg_VehicleParam,gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh),ack))
    {        
        ERROR("gl20 main transmit_data set error");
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
void gl20_carlock_ack_put_send(gl20_carlock_ack_t *pack)
{
    GL20_CARLOCK_ACK_LOCK();
    list_add_head(&gl20_carlock_ack_trans_lst, &pack->link);
    GL20_CARLOCK_ACK_UNLOCK();
}

void gl20_carlock_ack_put_back(gl20_carlock_ack_t *pack)
{
    GL20_CARLOCK_ACK_LOCK();
    list_add_tail(pack->list, &pack->link);
    GL20_CARLOCK_ACK_UNLOCK();
}

void gl20_carlock_ack_ack_pack(void)
{
    list_t *node;

    GL20_CARLOCK_ACK_LOCK();

    if ((node = list_get_head(&gl20_carlock_ack_trans_lst)) != NULL)
    {
        list_add_head(&gl20_carlock_ack_free_lst, node);
    }

    GL20_CARLOCK_ACK_UNLOCK();
}
void gl20_carlock_ack_timeout_pack(void)
{
    list_t *node;

   GL20_CARLOCK_ACK_LOCK();

    if ((node = list_get_head(&gl20_carlock_ack_trans_lst)) != NULL)
    {
        list_add_head(&gl20_carlock_ack_real_lst, node);
    }

    GL20_CARLOCK_ACK_UNLOCK();
}

int gl20_carlock_report(gl20_t *gl20)
{
    gl20_carlock_ack_t *rpt;
    
    if(gl20->state.wait)
    {
        return -1;
    }
    
    if ((rpt = gl20_carlock_get_ack_pack()) != NULL)
    {
        int res;
        char pubtopic[64];
        unsigned time, msec;
        int plsz = 0;
        plsz = gl20_carlock_set_pack(gl20,rpt);
        if(plsz > 0)
        {
            rtc_gettime(&time, &msec);
            DEBUG("gl20 car lock report time,time: %s", RTC_STR(time));

    	    DDUMP("CARLOCK>>>>>>>>>>>>>up>>>>>>>>>>>>>>>", gl20->msg.buf_main, plsz);
            DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
            gl20->state.seq = gl20_get_packid();

            /*mqtt发布*/
            strcpy(pubtopic, "mqtt/server/topic/lock_speed");
            res = gl20_Mqtt_Publish( pubtopic,gl20->msg.buf_main, plsz, 1,gl20->state.seq);
            
            
            if(res){
                ERROR("Mqtt_Publish schedule_status error,res(%d)",res);
                gl20_carlock_ack_put_back(rpt);
                return -1;
            }
            else{
                DEBUG("socket send sucess");
                gl20_carlock_ack_put_send(rpt);
    			gl20->state.wait = VehicleParam_ServiceId_GENERAI_LOCK_SPEED;
                gl20->state.waittime = time_ms64();

            }
        }
    }
    return 0;
    
}

    
int gl20_carlock_init(void)
{
    int ret = 0,i;
    memset(&gl20_carlock_ack,0,sizeof(gl20_carlock_ack));
    memset(&gl20_carlock,0,sizeof(gl20_carlock));
    list_init(&gl20_carlock_ack_free_lst);
    list_init(&gl20_carlock_ack_real_lst);
    list_init(&gl20_carlock_ack_trans_lst);
    for (i = 0; i < CARLCK_ACK_LIST_MAX; i++)
    {
        list_add_head(&gl20_carlock_ack_free_lst, &gl20_carlock_ack[i].link);
    }

    ret |= pthread_mutex_init(&gl20_carlock_ack_mtx, NULL);
    ret |= pthread_mutex_init(&gl20_carlock_st_mtx, NULL);


   
    if (param_get_by_id_u8(PARA_CFG_GL20_CARLOCK_WAIT_RESP,&gl20_carlock.wait_resp))
    {
        INIT_WARN("Fail to get carlock/wait_resp from configfile");
        ret = -1;
    }

    if (param_get_by_id_u8(PARA_CFG_GL20_CARLOCK_WAIT_TIMES,&gl20_carlock.wait_resp_cycle_on))
    {
        INIT_WARN("Fail to get carlock/wait_times from configfile");
        ret = -1;
    }
             
    if(param_get_by_id_string(PARA_CFG_GL20_CARLOCK_SEQID, gl20_carlock.sequenceId,sizeof(gl20_carlock.sequenceId) - 1))
    {
        INIT_WARN( "Fail to get car lock sequenceId  from configfile\n");
        ret = -1;
    }
    
    return ret;
}


void gl20_carlock_test(uint16_t cmd)
{
    char buf[10] = {0x01};
    
    gl20_carlock_bev_rec_handle(&gl20_carlock,cmd,buf,strlen(buf));
}



static int
shcmd_carlock(unsigned argc, const char **argv)
{
    uint16_t cmd;
    sh_print("set carlock cmd.\n");
    if (argc != 1)
    {
        sh_leave(-1, " argument number (%u) fail\n",argc);
    }

    if (sscanf(argv[0], "%hu", &cmd) != 1)
    {
        sh_leave(-2, "Invalid argument '%s'\n", argv[0]);
    }
    if(cmd == 0)
    {
        sh_print("step :%u\n",gl20_carlock.step);
        sh_print("wait_resp :%u\n",gl20_carlock.wait_resp);
        sh_print("PT ON state:%s\n",gl20_carlock.on ? "ON":"OFF");
        sh_print("carlock is active:%s\n",gl20_carlock.st.active ? "yes":"no");
        sh_print("locked_default is active:%s\n",gl20_carlock.st.lock_default_active ? "yes":"no");
        sh_print("locked  :%s \n",gl20_carlock.st.locked ? "yes":"no");
        sh_print("locked default :%s \n",gl20_carlock.st.locked_default? "yes":"no");
        sh_print("locked_command :%s \n",gl20_carlock.st.locked_command? "yes":"no");
        sh_print("locked_charge :%s \n",gl20_carlock.st.locked_charge? "yes":"no");
        sh_print("engine_disconnect:%s \n",gl20_carlock.st.engine_disconnect ? "yes":"no");
    
    }
    else gl20_carlock_test(cmd);

    sh_leave(0);
}

DECLARE_SHCMD(carlock,
    "set carlock cmd.",
    "Usage: carlock <cmd>\n");