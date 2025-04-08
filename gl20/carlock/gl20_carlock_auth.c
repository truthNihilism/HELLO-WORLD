#include "gl20_carlock_auth.h"
#include "gl20_carlock_bev.h"
#include "gl20_ConfigCode.h"
#include "xpc.h"
#include "shell.h"
#include "status.h"
#include <pthread.h>

static unsigned char carlock_cmd_send = NEED_DEFAULT;

static pthread_mutex_t gl20_carlock_auth_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define GL20_CARLOCK_AUTH_LOCK()          pthread_mutex_lock(&gl20_carlock_auth_mtx)
#define GL20_CARLOCK_AUTH_UNLOCK()        pthread_mutex_unlock(&gl20_carlock_auth_mtx)

void carlcok_command_execute_check(void)
{
    static unsigned char cnt = 0;
    gl20_carlock_t *gl20_carlock = NULL;
    gl20_carlock = gl20_carlk_get_carlock_ptr();
    if(gl20_carlock)
    {
        if(get_carlock_cmd_send_status() == NEED_SEND)
        {
            gl20_carlock->step = PB_CARLOCK_STEP_WAITMCURES;
            if(carlock_command_send_handle(gl20_carlock,CARLOCK_BEV_AUTH_TIMEOUT_TIMER))
            {
                cnt++;
                if(cnt == 3)
                {
                    gl20_carlock_set_ack(PB_CARLK_ACK_AUTH_TIMEOUT,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
                    gl20_carlock_reset_timer(gl20_carlock);
                    cnt = 0;
                    set_carlock_cmd_send_status(NOT_NEED);
                }
            }
            else
            {
                cnt = 0;
                set_carlock_cmd_send_status(NOT_NEED);
            }
            
        }
    }
}


int carlock_command_send_handle(gl20_carlock_t *gl20_carlock,unsigned timeout)
{
    int retv = 0;
    unsigned code = 0;
    xpc_carlock_msg_t carlock_msg;
    memset(&carlock_msg,0x00,sizeof(xpc_carlock_msg_t));
    carlock_msg.cmd = gl20_carlock->cmd;
    carlock_msg.timeout = timeout;
    carlock_msg.sender = MPU_SEND_CARLOCKMSG;
    code = MPU_CMD_CARLOCK;
    // IDUMP("CARLOCK CMD SEND:",&carlock_msg,sizeof(xpc_carlock_msg_t));
    errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, (unsigned)sizeof(xpc_carlock_msg_t), (void*)&carlock_msg, sizeof(xpc_carlock_msg_t));

    if(errno || retv)
    {
        ERROR("xpc_call carlock_cmd = %d : error :%d,retv = %d \n",carlock_msg.cmd, errno, retv);
        return -1;
    }

    return 0;
}

// int gl20_carlockcmd_send_mcu(gl20_carlock_t *gl20_carlock,unsigned timeout)
// {
//     int cnt = 3;
//     int ret = 0;
//     ERROR("send carlock cmd to mcu!");
//     while(cnt)
//     {
//         ret = carlock_command_send_handle(gl20_carlock,timeout);
//         if(ret)
//         {
//             cnt--;
//         }
//         else
//         {
//             break;
//         }
//     }

//     if(cnt)
//     {
//         return 0;
//     }
//     else
//     {
//         return -1;
//     }
// }

void *carlock_get_execute_result(void *arg)
{
    int retv = 0;
    int ret = 0;
    int cnt = 3;
    int size = sizeof(xpc_carlock_msg_t);
    unsigned char msg[2] = {0};
    unsigned char msg_size = 2;
    xpc_carlock_msg_t *carlock_msg = NULL;
    gl20_carlock_t *gl20_carlock = NULL;
    char data[size];
    memset(data,0,size);
    gl20_carlock = gl20_carlk_get_carlock_ptr();
    if(gl20_carlock != NULL)
    {
        while(cnt)
        {
            ret = xpc_call("carlock_get_result", &retv, "%*po%u",(unsigned)sizeof(data),(void *)data,(unsigned)sizeof(data));
            if(ret)
            {
                cnt--;
            }
            else
            {
                break;
            }
        }
        
        if(ret)
        {
            ERROR("carlock get result error :%d\n", ret);
            gl20_carlock_set_ack(PB_CARLK_ACK_AUTH_TIMEOUT,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
            gl20_carlock_reset_timer(gl20_carlock);
            return 0;
        }
        if((unsigned)sizeof(data) == size)
        {
            carlock_msg =  (xpc_carlock_msg_t *)data; 
        }
        else
        {
            ERROR("size:%d,data_size:%d\n",size,(unsigned)sizeof(data));
            return 0;
        }
        if(carlock_msg->sender == MCU_SEND_CARLOCKMSG)
        {
            switch(carlock_msg->pms_exec_sta)
            {
                case PMS_RESPONSE_TIMEOUT:
                    ERROR("gl20 carlock waiting auth is timeout!");
                    gl20_carlock_set_ack(PB_CARLK_ACK_AUTH_TIMEOUT,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
                    gl20_carlock_reset_timer(gl20_carlock);
                    break;
                case PMS_RESPONSE_SUCCESS:
                    msg[0] = carlock_msg->ack;
                    gl20_carlock->step = carlock_msg->step;
                    gl20_carlock_bev_auth_ack(gl20_carlock,msg,msg_size);
                    // if(funconfig_vehtype_get_carlock_version() == CARLOCK_VERSION_JL16)
                    // {
                    //     gl20_carlock_bev_auth_ack(gl20_carlock,msg,msg_size);
                    // }
                    // else if(funconfig_vehtype_get_carlock_version() == CARLOCK_VERSION_JL19)
                    // {
                    //     gl20_carlock_v19_auth_ack(gl20_carlock,msg,msg_size);
                    // }
                    break;
                case PMS_RESPONSE_FAIL:

                    break;
                default:
                    break;
            }
        }
    }
    
    return 0;
}

void set_carlock_cmd_send_status(unsigned char st)
{
    GL20_CARLOCK_AUTH_LOCK();
    carlock_cmd_send = st;
    GL20_CARLOCK_AUTH_UNLOCK();
}

unsigned char get_carlock_cmd_send_status(void)
{
    unsigned char st = 0;
    GL20_CARLOCK_AUTH_LOCK();
    st = carlock_cmd_send;
    GL20_CARLOCK_AUTH_UNLOCK();
    return st;
}