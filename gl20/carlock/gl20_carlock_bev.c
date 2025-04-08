#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "shell.h"
#include "param.h"
#include "systime.h"
#include "rtc.h"
#include "AES128.h"
#include "can.h"
#include "dbc.h"
#include "gl20_carlock.h"
#include "gl20_carlock_bev.h"
#include "gl20_data.h"
#include "gl_fun_config.h"
#include "gl20_carlock_auth.h"

static uint8_t pms_resp_result_cnt = 0;


AES_U8  pbexpKey[4 * Nc * (Nr + 1)];
AES_U8  pbkey[16] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, //输入16字节（128位）密钥
                   0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f
                  };

static unsigned char gl20_carlk_bev_autu_cmd = 0xff;

static unsigned char pms_can_carkss;

void set_pms_can_carkss(unsigned char tmp)
{
    pms_can_carkss = tmp;
}


static void gl20_carlock_bev_send_limit_speed_done(unsigned char errn,void *arcv)
{
    gl20_carlock_t *gl20_carlock = (gl20_carlock_t *)arcv;
    
    if(gl20_carlock == NULL)
    {
       ERROR("error: msg is NULL\r\n");
       return;
    }
   
    if(!errn)
    {  //发送成功
        if(!gl20_carlock->wait_resp)
        {
            INFOR("gl20 car lock limit command is OK");
            //gl20_carlock_set_ack(PB_CARLK_ACK_COMMAND_STORE,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
            gl20_carlock->step = PB_CARLOCK_STEP_WAITRES;//等待PMS响应限速状态成功
            gl20_carlock->usr_timer = CARLOCK_BEV_LIMIT_SPEED_CMD_T + time_msec();
            gl20_carlk_set_wait_resp(gl20_carlock->cmd,CARLK_WAIT_RESP_CYCLE_TIMES);
        }
    }
    else
    {//发送失败
        if((!gl20_carlock->wait_resp)
            && (gl20_carlock->cantx.repeat == 0))
        {
            INFOR("gl20 car lock limit command send  is fail");
            gl20_carlock->usr_timer = 0;
            gl20_carlock_set_ack(PB_CARLK_ACK_LIMIT_FAIL,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
            gl20_carlock->step = PB_CARLOCK_STEP_IDLE;//
        }
    }
    return;
}

unsigned char gl20_carlock_bev_get_cmd_sigle(gl20_carlock_t *gl20_carlock)
{

    if (gl20_carlock->cmd == CARLOCK_COMMAND_ACTIVE)
    {
        return 0xF7;
    }
    else if (gl20_carlock->cmd == CARLOCK_COMMAND_INACTIVE)
    {
        return 0xF3;
    }
    else if (gl20_carlock->cmd == CARLOCK_COMMAND_ACTIVERM)
    {
        return 0xDF;
    }
    else if (gl20_carlock->cmd == CARLOCK_COMMAND_INACTIVERM)
    {
        return 0xCF;
    }
    else if (gl20_carlock->cmd == CARLOCK_COMMAND_LOCK)
    {
        return 0x35;
    }
    else if (gl20_carlock->cmd == CARLOCK_COMMAND_UNLOCK)
    {
        return 0xF4;
    }
    else if (gl20_carlock->cmd == CARLOCK_COMMAND_CHARGELOCK)
    {
        return 0x75;
    }

    return gl20_carlk_bev_autu_cmd;
}

int gl20_carlock_bev_send_limit_speed(gl20_carlock_t *gl20_carlock)
{
//    int ret = -1;
    /* 切换步骤 */
    unsigned limit_msgid = 0;
    unsigned char carlock_port = 0xF;
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_RESP_MSGID,&limit_msgid,sizeof(limit_msgid));
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_PORT,&carlock_port,sizeof(carlock_port));

    gl20_carlock->step = PB_CARLOCK_STEP_WAITLIMIT;
    memset(&gl20_carlock->cantx.pdu, 0x00, sizeof(gl20_carlock->cantx.pdu));

    gl20_carlock->cantx.pdu.size = 8;
    gl20_carlock->cantx.repeat = CARLOCK_BEV_AUTH_CANTX_TIMES;
    gl20_carlock->cantx.cycle = CARLOCK_BEV_AUTH_CANTX_T;
    gl20_carlock->cantx.timeout = gl20_carlock->cantx.cycle + time_msec();
    gl20_carlock->cantx.pdu.port = carlock_port;
    gl20_carlock->cantx.pdu.id = limit_msgid & 0x1fffffff;
    gl20_carlock->cantx.pdu.brs = limit_msgid & 0x40000000 ? 1 : 0;
    gl20_carlock->cantx.pdu.edl = limit_msgid & 0x80000000 ? 1 : 0;
    gl20_carlock->cantx.pdu.repeat = 1;
    memset(&gl20_carlock->cantx.pdu.da08[1],0xFF,7);
    
    if (gl20_carlock->cmd == CARLOCK_COMMAND_LIMIT0)
    {
        gl20_carlock->cantx.pdu.da08[0]  = 3;//锁车结果反馈invalid
        gl20_carlock->cantx.pdu.da08[0] |= 0;//限速0设置
    }
    else if (gl20_carlock->cmd == CARLOCK_COMMAND_LIMIT5)
    {
        gl20_carlock->cantx.pdu.da08[0]  = 3;//锁车结果反馈invalid
        gl20_carlock->cantx.pdu.da08[0] |= 1 << 2;//限速5设置
    }
    else if (gl20_carlock->cmd == CARLOCK_COMMAND_LIMIT10)
    {
        gl20_carlock->cantx.pdu.da08[0]  = 3;//锁车结果反馈invalid
        gl20_carlock->cantx.pdu.da08[0] |= 2 << 2;//限速10设置
    }
    else if (gl20_carlock->cmd == CARLOCK_COMMAND_LIMIT20)
    {
        gl20_carlock->cantx.pdu.da08[0]  = 3;//锁车结果反馈invalid
        gl20_carlock->cantx.pdu.da08[0] |= 3 << 2;//限速20设置
    }

    gl20_carlock->cantx.done = gl20_carlock_bev_send_limit_speed_done;
    gl20_carlock_cantx(gl20_carlock);
    
    return 0;
}
int gl20_carlock_bev_send_auth_req_seed(gl20_carlock_t *gl20_carlock)
{
    unsigned ctrl_msgid = 0;
    unsigned char carlock_port = 0xf;
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_PORT,&carlock_port,sizeof(carlock_port));
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_CTRL_MSGID,&ctrl_msgid,sizeof(ctrl_msgid));
    //int ret = -1;
    /* 切换步骤 */
    gl20_carlock->step = PB_CARLOCK_STEP_AUTH_REQ_SEED;
    //1000ms内未收到应答,再次发送认证请求，最多发送3T；
    gl20_carlock->auth_reseq_timer = CARLOCK_BEV_REPEAT_AUTH_T  + time_msec();
    
    memset(&gl20_carlock->cantx.pdu, 0x00, sizeof(gl20_carlock->cantx.pdu));
    gl20_carlock->cantx.done = NULL;
    gl20_carlock->cantx.pdu.size = 8;
    gl20_carlock->cantx.repeat = CARLOCK_BEV_AUTH_CANTX_TIMES;
    gl20_carlock->cantx.cycle = CARLOCK_BEV_AUTH_CANTX_T;
    gl20_carlock->cantx.timeout = gl20_carlock->cantx.cycle + time_msec();
    gl20_carlock->cantx.pdu.port = carlock_port;
    gl20_carlock->cantx.pdu.id = ctrl_msgid & 0x1fffffff;
    gl20_carlock->cantx.pdu.brs = ctrl_msgid & 0x40000000 ? 1 : 0;
    gl20_carlock->cantx.pdu.edl = ctrl_msgid & 0x80000000 ? 1 : 0;
    gl20_carlock->cantx.pdu.repeat = 1;
    memset(&gl20_carlock->cantx.pdu.da08[1],0xAA,7);

    gl20_carlock->cantx.pdu.da08[0] = gl20_carlock_bev_get_cmd_sigle(gl20_carlock);
    
    gl20_carlock_cantx(gl20_carlock);
    
    return 0;
}

int gl20_carlock_bev_send_auth_key(gl20_carlock_t *gl20_carlock,uint8_t* msg,uint8_t size)
{
    //int ret = -1;
    char in[16];
    char out[16];
    unsigned ctrl_msgid = 0;
    unsigned char carlock_port = 0xf;
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_PORT,&carlock_port,sizeof(carlock_port));
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_CTRL_MSGID,&ctrl_msgid,sizeof(ctrl_msgid));
    gl20_carlock->cantx.done = NULL;
    memset(&gl20_carlock->cantx, 0x00, sizeof(gl20_carlock->cantx));
    gl20_carlock->cantx.pdu.size = 8;
    gl20_carlock->cantx.repeat = CARLOCK_BEV_AUTH_CANTX_TIMES;
    gl20_carlock->cantx.cycle = CARLOCK_BEV_AUTH_CANTX_T;
    gl20_carlock->cantx.timeout = gl20_carlock->cantx.cycle + time_msec();
    gl20_carlock->cantx.pdu.port = carlock_port;
    gl20_carlock->cantx.pdu.id = ctrl_msgid & 0x1fffffff;
    gl20_carlock->cantx.pdu.brs = ctrl_msgid & 0x40000000 ? 1 : 0;
    gl20_carlock->cantx.pdu.edl = ctrl_msgid & 0x80000000 ? 1 : 0;
    gl20_carlock->cantx.pdu.repeat = 1;
    /* encryption the seed */
    memset(in, 0, sizeof(in));
    memset(out, 0, sizeof(out));
    if(size < 7)
    {
        ERROR("msg size(%u) error!",size);
        return -1;
    }
    memcpy(in, &msg[1], 7);
    IDUMP("car lock auth msg seed:",in,7);
    AES_ExpandKey(pbkey, pbexpKey);
    AES_Encrypt((unsigned char *)in, pbexpKey, (unsigned char *)out);
    gl20_carlock->cantx.pdu.da08[0] = gl20_carlk_bev_autu_cmd;
    memcpy(&gl20_carlock->cantx.pdu.da08[1], out, 7);
     /* 切换步骤 */
    
    if(gl20_carlock->step == PB_CARLOCK_STEP_AUTH_REQ_SEED)
    {
        gl20_carlock->step = PB_CARLOCK_STEP_AUTH_WAIT;
        gl20_carlock->cantx.pdu.da08[0] = gl20_carlock_bev_get_cmd_sigle(gl20_carlock);
    }
    
    
    gl20_carlock_cantx(gl20_carlock);
    INFOR("gl20_carlock->step(%u)!",gl20_carlock->step);
    
    return 0;
}


#if EMS_BEV_AVOID_RM
void gl20_carlock_bev_rm_ack(gl20_carlock_t *gl20_carlock)
{
    //int ret = 0;
    unsigned char carlock_port = 0xf;
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_PORT,&carlock_port,sizeof(carlock_port));
    memset(&gl20_carlock->cantx, 0x00, sizeof(gl20_carlock->cantx));
    gl20_carlock->cantx.done = NULL;
    gl20_carlock->cantx.pdu.size = 8;
    gl20_carlock->cantx.repeat = 3;
    gl20_carlock->cantx.cycle = CARLOCK_CANTX_TIMEOUT + time_msec();
    gl20_carlock->cantx.timeout = gl20_carlock->cantx.cycle + time_msec();
    gl20_carlock->cantx.pdu.port = carlock_port;
    gl20_carlock->cantx.pdu.msid = CANID_TBOX_BEV_AVOID_RM;
    // gl20_carlock->cantx.pdu.brs = 1;
    gl20_carlock->cantx.pdu.da08[0] = 0x59;
    gl20_carlock->cantx.pdu.da08[1] = 0x4E;
    gl20_carlock->cantx.pdu.da08[2] = 0x44;
    gl20_carlock->cantx.pdu.da08[3] = 0x4C;
    gl20_carlock->cantx.pdu.da08[4] = 0x5F;
    gl20_carlock->cantx.pdu.da08[5] = 0x42;
    gl20_carlock->cantx.pdu.da08[6] = 0x4D;
    gl20_carlock->cantx.pdu.da08[7] = 0x31;

    gl20_carlock_cantx(gl20_carlock);
}
#endif

static int gl20_carlock_bev_deal_wait_resp(gl20_carlock_t *gl20_carlock,unsigned char resp)
{
    int ret = resp;
    unsigned char ack = 0;

    gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
    
    switch (gl20_carlock->wait_resp)
    {
        case CARLOCK_COMMAND_LOCK:
        {
            ack = ret ? PB_CARLK_ACK_LOCK_OK : PB_CARLK_ACK_LOCK_FAIL;
            gl20_carlk_set_wait_resp(0,0);
            gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
            break;
        }
        case CARLOCK_COMMAND_CHARGELOCK: 
        {
            INFOR("gl20 carlock locked by charge %s",ret ? "Succeed" : "Fail");
            ack = ret ? PB_CARLK_ACK_LOCK_OK : PB_CARLK_ACK_LOCK_FAIL;
            gl20_carlk_set_wait_resp(0,0);
            gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
            break;
        }  
        case CARLOCK_COMMAND_UNLOCK: 
        {
            ack = ret ? PB_CARLK_ACK_UNLOCK_OK : PB_CARLK_ACK_UNLOCK_FAIL;
            gl20_carlk_set_wait_resp(0,0);
            gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
            break;
        }
        case CARLOCK_COMMAND_LIMIT0: 
        {
            INFOR("gl20 carlock lock by limit0 ok");
            gl20_carlk_set_wait_resp(0,0);
			gl20_carlock->cantx.repeat = 0;
            gl20_carlock->timeout = 0;
            ack = ret ? PB_CARLK_ACK_LIMIT_OK : PB_CARLK_ACK_LIMIT_FAIL;
            gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
            break;
        }  
        case CARLOCK_COMMAND_LIMIT5: 
        {
            INFOR("gl20 carlock lock by limit5 ok");
            gl20_carlk_set_wait_resp(0,0);
			gl20_carlock->cantx.repeat = 0;
            gl20_carlock->timeout = 0;
            ack = ret ? PB_CARLK_ACK_LIMIT_OK : PB_CARLK_ACK_LIMIT_FAIL;
            gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
            break;
        }
        case CARLOCK_COMMAND_LIMIT10: 
        {
            INFOR("gl20 carlock lock by limit10 ok");
            gl20_carlk_set_wait_resp(0,0);
			gl20_carlock->cantx.repeat = 0;
            gl20_carlock->timeout = 0;
            ack = ret ? PB_CARLK_ACK_LIMIT_OK : PB_CARLK_ACK_LIMIT_FAIL;
            gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
            break;
        }
        case CARLOCK_COMMAND_LIMIT20: 
        {
            INFOR("gl20 carlock lock by limit20 ok");
            gl20_carlk_set_wait_resp(0,0);
			gl20_carlock->cantx.repeat = 0;
            gl20_carlock->timeout = 0;
            ack = ret ? PB_CARLK_ACK_LIMIT_OK : PB_CARLK_ACK_LIMIT_FAIL;
            gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
            break;
        }
        default:break;
    }

    return 0;
}
static int gl20_carlock_bev_pms_executelockresults(gl20_carlock_t *gl20_carlock,uint8_t* msg,uint8_t size)
{
    int ret = -1;
    //解锁/锁车/充电锁车执行结果反馈,EMS发送执行结果，

    if((msg[0] & 0x03) == 0x01)
    {//0x1: Succeed
        ret = 1;
    }
    else 
    {//0x0: Fail
        ret = 0;
    }
 //测试发现，PMS未回复 0x1: Succeed;
    gl20_carlock_bev_deal_wait_resp(gl20_carlock,ret);

    return 0;
}
static int gl20_carlock_bev_rslt_ack_to_pms(gl20_carlock_t *gl20_carlock)
{
    //解锁/锁车/充电锁车执行结果反馈,在下个上电周期或者条件满足时EMS发送10帧执行结果，需要TBOX给出应答后PMS停止发送。
      //实车可能EMS没有判断TBOX是否应答，连续发送10帧后默认tbox接收到了
    // pms_resp_result_cnt++;
    unsigned limit_msgid = 0;
    unsigned char carlock_port = 0xf;
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_PORT,&carlock_port,sizeof(carlock_port));
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_RESP_MSGID,&limit_msgid,sizeof(limit_msgid));

    memset(&gl20_carlock->cantx, 0x00, sizeof(gl20_carlock->cantx));
    gl20_carlock->cantx.pdu.size = 8;
    gl20_carlock->cantx.repeat = 1;
    // gl20_carlock->cantx.cycle = 100;
    // gl20_carlock->cantx.timeout = gl20_carlock->cantx.cycle + time_msec();
    gl20_carlock->cantx.pdu.port = carlock_port;
    gl20_carlock->cantx.pdu.id = limit_msgid & 0x1fffffff;
    gl20_carlock->cantx.pdu.brs = limit_msgid & 0x40000000 ? 1 : 0;
    gl20_carlock->cantx.pdu.edl = limit_msgid & 0x80000000 ? 1 : 0;
    gl20_carlock->cantx.pdu.da08[0] = 0xFD;
    gl20_carlock->cantx.pdu.repeat = 10;
    gl20_carlock->cantx.pdu.cycle = 100;
    DEBUG("gl20_carlock_bev_rslt_ack_to_pms");
    gl20_carlock_cantx(gl20_carlock);
    
    return 0;
}

void carlock_auth_ack_action_v16(unsigned char cmd_rst,gl20_carlock_t *gl20_carlock)
{
    unsigned char ack = 0;
    if(gl20_carlock->cmd == CARLOCK_COMMAND_ACTIVE)
    {
        ack = cmd_rst ? PB_CARLK_ACK_ACTIVE_OK : PB_CARLK_ACK_ACTIVE_FAIL;
        gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
        gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
    }
    else if(gl20_carlock->cmd == CARLOCK_COMMAND_INACTIVE)
    {
        gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
        ack = cmd_rst ? PB_CARLK_ACK_INACITVE_OK : PB_CARLK_ACK_INACITVE_FAIL;
        gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
    }
    else if(gl20_carlock->cmd == CARLOCK_COMMAND_ACTIVERM)
    {
        gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
        ack = cmd_rst ? PB_CARLK_ACK_ACTIVERM_OK : PB_CARLK_ACK_ACTIVERM_FAIL;
        gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
    }
    else if(gl20_carlock->cmd == CARLOCK_COMMAND_INACTIVERM)
    {
        gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
        ack = cmd_rst ? PB_CARLK_ACK_INACTIVERM_OK : PB_CARLK_ACK_INACTIVERM_FAIL;
        gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
    }
    else if(gl20_carlock->cmd == CARLOCK_COMMAND_LOCK)
    {
        INFOR("gl20 car lock command is OK");
        ack = cmd_rst ? PB_CARLK_ACK_COMMAND_STORE : PB_CARLK_ACK_LOCK_FAIL;
        gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
        if(ack == PB_CARLK_ACK_COMMAND_STORE)
        {
            gl20_carlock->step = PB_CARLOCK_STEP_WAITRES;//等待下次上电周期，EMS响应锁车状态成功
            gl20_carlk_set_wait_resp(CARLOCK_COMMAND_LOCK,CARLK_WAIT_RESP_CYCLE_TIMES);
        } 
        // gl20_carlock_set_ack(PB_CARLK_ACK_COMMAND_STORE,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
        // gl20_carlock->step = PB_CARLOCK_STEP_WAITRES;//等待下次上电周期，EMS响应锁车状态成功
        // gl20_carlk_set_wait_resp(CARLOCK_COMMAND_LOCK,CARLK_WAIT_RESP_CYCLE_TIMES);
    }
    else if(gl20_carlock->cmd == CARLOCK_COMMAND_CHARGELOCK)
    {
        INFOR("gl20 car charge lock command is OK");
        ack = cmd_rst ? PB_CARLK_ACK_COMMAND_STORE : PB_CARLK_ACK_LOCK_FAIL;
        gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
        if(ack == PB_CARLK_ACK_COMMAND_STORE)
        {
            gl20_carlock->step = PB_CARLOCK_STEP_WAITRES;//等待下次上电周期，EMS响应锁车状态成功
            gl20_carlk_set_wait_resp(CARLOCK_COMMAND_CHARGELOCK,CARLK_WAIT_RESP_CYCLE_TIMES);
        }
        // gl20_carlock_set_ack(PB_CARLK_ACK_COMMAND_STORE,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
        // gl20_carlock->step = PB_CARLOCK_STEP_WAITRES;//等待下次上电周期，EMS响应锁车状态成功
        // gl20_carlk_set_wait_resp(CARLOCK_COMMAND_CHARGELOCK,CARLK_WAIT_RESP_CYCLE_TIMES);
    }
    else if(gl20_carlock->cmd == CARLOCK_COMMAND_UNLOCK)
    {
        INFOR("gl20 car  unlock command is OK");
        ack = cmd_rst ? PB_CARLK_ACK_COMMAND_STORE : PB_CARLK_ACK_UNLOCK_FAIL;
        gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
        if(ack == PB_CARLK_ACK_COMMAND_STORE)
        {
            gl20_carlock->step = PB_CARLOCK_STEP_WAITRES;//等待下次上电周期，EMS响应锁车状态成功
            gl20_carlk_set_wait_resp(CARLOCK_COMMAND_UNLOCK,CARLK_WAIT_RESP_CYCLE_TIMES);
        }
        // gl20_carlock_set_ack(PB_CARLK_ACK_COMMAND_STORE,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
        // gl20_carlock->step = PB_CARLOCK_STEP_WAITRES;//等待下次上电周期，EMS响应锁车状态成功
        // gl20_carlk_set_wait_resp(CARLOCK_COMMAND_UNLOCK,CARLK_WAIT_RESP_CYCLE_TIMES);
    }
    else
    {
        ERROR("gl20 car  unlock command(%u) is unknow",gl20_carlock->cmd);
    }
}


void carlock_auth_ack_action_v22(unsigned char cmd_rst,gl20_carlock_t *gl20_carlock)
{
    unsigned char ack = 0;
    if(gl20_carlock->cmd == CARLOCK_COMMAND_ACTIVE)
    {
        ack = cmd_rst ? PB_CARLK_ACK_ACTIVE_OK : PB_CARLK_ACK_ACTIVE_FAIL;
        gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
        gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
    }
    else if(gl20_carlock->cmd == CARLOCK_COMMAND_INACTIVE)
    {
        gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
        ack = cmd_rst ? PB_CARLK_ACK_INACITVE_OK : PB_CARLK_ACK_INACITVE_FAIL;
        gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
    }
    else if(gl20_carlock->cmd == CARLOCK_COMMAND_ACTIVERM)
    {
        gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
        ack = cmd_rst ? PB_CARLK_ACK_ACTIVERM_OK : PB_CARLK_ACK_ACTIVERM_FAIL;
        gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
    }
    else if(gl20_carlock->cmd == CARLOCK_COMMAND_INACTIVERM)
    {
        gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
        ack = cmd_rst ? PB_CARLK_ACK_INACTIVERM_OK : PB_CARLK_ACK_INACTIVERM_FAIL;
        gl20_carlock_set_ack(ack,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
    }
    else if(gl20_carlock->cmd == CARLOCK_COMMAND_LOCK)
    {
        INFOR("gl20 car lock command is OK");
        gl20_carlock->step = PB_CARLOCK_STEP_HANDSHAKE_OK;
        gl20_carlock->on_timer =  time_msec() + 2*1000 ;
    }
    else if(gl20_carlock->cmd == CARLOCK_COMMAND_CHARGELOCK)
    {
        INFOR("gl20 car charge lock command is OK");
        gl20_carlock->step = PB_CARLOCK_STEP_HANDSHAKE_OK;
        gl20_carlock->on_timer =  time_msec() + 6*1000 ;
    }
    else if(gl20_carlock->cmd == CARLOCK_COMMAND_UNLOCK)
    {
        INFOR("gl20 car  unlock command is OK");
        gl20_carlock->step = PB_CARLOCK_STEP_HANDSHAKE_OK;
        gl20_carlock->on_timer =  time_msec() + 6*1000 ;
    }
    else
    {
        ERROR("gl20 car unlock command(%u) is unknow",gl20_carlock->cmd);
    }
}



int gl20_carlock_bev_auth_ack(gl20_carlock_t *gl20_carlock,uint8_t* msg,uint8_t size)
{
    unsigned char auth_rst = 0;
    unsigned char cmd_rst = 0;

    unsigned carlock_version = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_VERSION,&carlock_version,sizeof(carlock_version));

    if(size < 1)
    {
        ERROR("msg size(%u) is error!",size);
        return -1;
    }

    auth_rst = (msg[0] & 0x03);
    cmd_rst = ((msg[0] >> 2) & 0x03);
    
    if(cmd_rst == 0x3)
    { //0x3: Invalid
        ERROR("PMS_ExecuteLockVehResults is Invalid!! ");
        cmd_rst = 0x0; //0x0: Fail
    }

    
    if(auth_rst == 1)
    {
        INFOR("car lock auth success!");
        gl20_carlock->st.engine_disconnect = 0; //清除设备拆除状态
        
        if(gl20_carlock->step == PB_CARLOCK_STEP_AUTH_WAIT)
        {
            if(carlock_version == CARLOCK_VERSION_JL22)
            {
                carlock_auth_ack_action_v22(cmd_rst,gl20_carlock);
            }
            else
            {
                carlock_auth_ack_action_v16(cmd_rst,gl20_carlock);
            }  
        }
        
        /**流程完成，复位timer**/
        gl20_carlock_reset_timer(gl20_carlock);
    }
    else
    { /*认证失败*/
        ERROR("Authentication failure!");
        gl20_carlock_set_ack(PB_CARLK_ACK_AUTH_FAIL,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
        /**流程完成，复位timer**/
        gl20_carlock_reset_timer(gl20_carlock);
        switch (auth_rst)
        {
            case 0:
                //命令认证失败
                ERROR("Authentication failure!");
                break;

            case 2:
                //与设备通信异常
                ERROR("communication error!");
                break;

            case 3:
                //设备应答超时
                ERROR("communication timeout!");
                break;

            default:
                //命令认证失败
                ERROR("Authentication failure**!");
                break;
        }
        
    }
    
    return 0;
}

void gl20_carlock_bev_repeat_auth(gl20_carlock_t *gl20_carlock)
{
    if((gl20_carlock->step == PB_CARLOCK_STEP_AUTH_WAIT)
         || (gl20_carlock->step == PB_CARLOCK_STEP_AUTH_REQ_SEED))
    {
        gl20_carlock->step = PB_CARLOCK_STEP_AUTH_REQ_SEED;
        gl20_carlock_bev_send_auth_req_seed(gl20_carlock);
    }
}

void gl20_carlock_bev_limit_cmd_timeout(gl20_carlock_t *gl20_carlock)
{
    if(gl20_carlock->step == PB_CARLOCK_STEP_WAITRES)
    {
         INFOR("carlock limit cmd timeout");
         gl20_carlock->step = PB_CARLOCK_STEP_IDLE;   
         gl20_carlock_bev_deal_wait_resp(gl20_carlock,0);   
    }
}

#if 0
int gl20_carlock_bev_cache_cmd_execute(gl20_carlock_t *gl20_carlock)
{
    //在on档上电10秒后，执行on档off期间缓存的指令
    if((gl20_carlock->valid_cmd ) && (gl20_carlock->step == PB_CARLOCK_STEP_IDLE))
    { 
        gl20_carlock->valid_cmd = 0;
        gl20_carlock->auth_repeat = CARLOCK_BEV_REPEAT_AUTH_TIMES;
        gl20_carlock_bev_send_auth_req_seed(gl20_carlock);
        return 0;
    }
    else if(!gl20_carlock->valid_cmd )
    {
        return 0;
    }
    
    return -1;
}
#endif

int gl20_carlock_bev_pre_cond_chk(gl20_carlock_t *gl20_carlock,unsigned char command,char *sequenceId,uint8_t size)
{
    int ret = 0;
    
    if ((gl20_carlock->step != PB_CARLOCK_STEP_IDLE)
             || (gl20_carlock->wait_resp))
    {
        ERROR("gl20 carlock state(%u) is not idle!,cmd exit !",gl20_carlock->step);
        gl20_carlock_set_ack(PB_CARLK_ACK_PRE_NOT_END,sequenceId,size);
        return -1;
    }


    if(!gl20_carlock->on)
    {
        gl20_carlock_set_ack(PB_CARLK_ACK_COND_NOT,sequenceId,size);
        ERROR("KL15 is not ON!Cmd execution failure!");
        return -1;
    }

    switch(command)
    {
        case CARLOCK_COMMAND_ACTIVE:
        {//激活锁车功能
             if(gl20_carlock->st.active)
            {
                ERROR("carlock was active !,ACTIVE cmd exit !");
                ret = -1;
            }
        }
        break;
        case CARLOCK_COMMAND_INACTIVE:
        {//关闭锁车功能
            if(!gl20_carlock->st.active)
            {
                ERROR("carlock is no active ,please active!INACTIVE cmd exit!");
                ret = -1;
            }
            else if(gl20_carlock->st.locked_command 
                    || gl20_carlock->st.locked_charge
                    || gl20_carlock->st.locked_default)
            {
                ERROR("carlock is loacked ,please unlock!INACTIVE cmd exit!");
                ret = -1;
            }
        }
        break;
        case CARLOCK_COMMAND_CHARGELOCK://充电锁车
        case CARLOCK_COMMAND_LOCK://常规锁车
        {
            if(!gl20_carlock->st.active)
            {
                ERROR("carlock is no active ,please active! LOCK cmd exit!");
                ret = -1;
            }
            else if(gl20_carlock->st.locked_command 
                    || gl20_carlock->st.locked_charge
                    || gl20_carlock->st.locked_default)
            {
                ERROR("carlock is loacked ! LOCK cmd exit!");
                ret = -1;
            }
        }
        
        break;
        case CARLOCK_COMMAND_UNLOCK://解锁
        {
            if((!gl20_carlock->st.active)
                && (!gl20_carlock->st.lock_default_active))
            {
                ERROR("carlock is no active !UNLOCK cmd exit!");
                ret = -1;
            }
            else if(!gl20_carlock->st.locked_command 
                    && !gl20_carlock->st.locked_charge
                    && !gl20_carlock->st.locked_default)
            {
                ERROR("carlock is unloacked !UNLOCK cmd exit!");
                ret = -1;
            }
        }
        break;
        case CARLOCK_COMMAND_ACTIVERM://激活防拆功能
        {
            if(gl20_carlock->st.lock_default_active)
            {
                ERROR("carlock default is active !ACTIVERM cmd exit!");
                ret = -1;
            }
        }
        break;
        case CARLOCK_COMMAND_INACTIVERM://关闭防拆功能
        {
            if(!gl20_carlock->st.lock_default_active)
            {
                ERROR("carlock default is no active ! INACTIVERM cmd exit!");
                ret = -1;
            }
            else if(gl20_carlock->st.locked_command 
                    || gl20_carlock->st.locked_charge
                    || gl20_carlock->st.locked_default)
            {
                ERROR("carlock is loacked !INACTIVERM cmd exit!");
                ret = -1;
            }
        }
        break;
        
        default:
            ERROR("carlock  other cmd!");
        break;
    }

    if(ret)
    {
        gl20_carlock_set_ack(PB_CARLK_ACK_STATE_NOT,sequenceId,size);
        return -1;
    }


    #if 0
    if(!gl20_carlock->on)
    {
        //if(gl20_carlock->valid_cmd == 0)
        {/*若上一次上电周期未缓存指令，则允许在下电期间缓存最后一次下发的指令*/
            // gl20_carlock->cmd  = command;
            // gl20_carlock->valid_cmd = 1; //在此期间，支持命令刷新
            //gl20_carlock_set_sequenceId(sequenceId,size);
            gl20_carlock_set_ack(PB_CARLK_ACK_STATE_NOT,sequenceId,size);
            // ERROR("KL15 is not ON!,cmd is cache !");
            ERROR("KL15 is not ON!Cmd execution failure!");
        }
        #if 0
        else
        {/*若上一次上电周期缓存了指令，则不允许接收新的指令*/
            ERROR("KL15 is not ON!,cmd exit !");
            gl20_carlock_set_ack(PB_CARLK_ACK_COND_NOT,sequenceId,size);
        }
        #endif
        return -1;
    }
    else gl20_carlock->valid_cmd = 0;
    #endif
    
    return 0;
}


int gl20_carlock_bev_rec_handle(gl20_carlock_t *gl20_carlock,unsigned char command,char *sequenceId,uint8_t size)
{
    unsigned carlock_version = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_VERSION,&carlock_version,sizeof(carlock_version));
    if(command == CARLOCK_COMMAND_ACTIVE || 
       command == CARLOCK_COMMAND_INACTIVE ||
       command == CARLOCK_COMMAND_LOCK ||
       command == CARLOCK_COMMAND_UNLOCK ||
       command == CARLOCK_COMMAND_ACTIVERM ||
       command == CARLOCK_COMMAND_CHARGELOCK ||
       command == CARLOCK_COMMAND_INACTIVERM)
    {
        if(carlock_version == CARLOCK_VERSION_JL16)
        {
            if (gl20_carlock_bev_pre_cond_chk(gl20_carlock,command,sequenceId, size))
            {
                return -1;
            }
        }
        else
        {
            if( (command == CARLOCK_COMMAND_LOCK ) || (command == CARLOCK_COMMAND_UNLOCK ))
            {
                if(gl20_carlock->step == PB_CARLOCK_STEP_WAITRES)
                {
                    if(command == gl20_carlock->cmd)
                    {
                        gl20_carlock_set_ack(PB_CARLK_ACK_CMD_COVER,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));//上个命令中止；
                        INFOR("last  same, last same cover");
                    }
                    else
                    {
                        gl20_carlock_set_ack(PB_CARLK_ACK_CMD_SUSPEND,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));//上个命令中止；
                        gl20_carlock_reset_timer(gl20_carlock);
                        gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
                        gl20_carlk_set_wait_resp(0,0);
                        INFOR("cmd diff, last cmd stop, start this cmd");
                    }
                }
            }

        }
        gl20_carlock->cmd = command;
        /* 切换步骤 */
        // gl20_carlock->auth_repeat = CARLOCK_BEV_REPEAT_AUTH_TIMES;
        // gl20_carlock->timeout = CARLOCK_BEV_AUTH_TIMEOUT_TIMER + time_msec();
        
        gl20_carlk_save_sequenceId(sequenceId,size);
        // gl20_carlock_bev_send_auth_req_seed(gl20_carlock);
        set_carlock_cmd_send_status(NEED_SEND);
    }
    /*限速配置*/
    else if (command == CARLOCK_COMMAND_LIMIT0 ||
      command == CARLOCK_COMMAND_LIMIT5 ||
      command == CARLOCK_COMMAND_LIMIT10 ||
      command == CARLOCK_COMMAND_LIMIT20)
    {
        if(carlock_version == CARLOCK_VERSION_JL16)
        {
            if (gl20_carlock_bev_pre_cond_chk(gl20_carlock,command,sequenceId, size))
            {
                return -1;
            }
        }
        else
        {
            if( ((gl20_carlock->cmd == CARLOCK_COMMAND_LOCK ) || (gl20_carlock->cmd  == CARLOCK_COMMAND_UNLOCK )) &&  (gl20_carlock->step == PB_CARLOCK_STEP_WAITRES))
            {
                gl20_carlock_set_ack(PB_CARLK_ACK_LAST_CMD_NOT_FIN,sequenceId,strlen(sequenceId));
                INFOR("last cmd not finish return, continue last cmd");
                return -1;
            }
            else
            {
                gl20_carlock_reset_timer(gl20_carlock);
                gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
                gl20_carlk_set_wait_resp(0,0);
                INFOR("start cmd non lcok cmd");
            }
        }
        gl20_carlk_save_sequenceId(sequenceId,size);
        gl20_carlock->cmd = command;
        gl20_carlock_bev_send_limit_speed(gl20_carlock);
    }
    /*复位tbox锁车流程*/
    else if (command == CARLOCK_COMMAND_RESET)
    {
        gl20_carlock_reset_timer(gl20_carlock);
        gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
        gl20_carlk_set_wait_resp(0,0);
        gl20_carlock_set_ack(PB_CARLK_ACK_RESET,sequenceId,size);
        return -1;
    }
    else
    {
        ERROR("gl20 carlock unknown cmd(%u)",command);
        gl20_carlock_set_ack(PB_CARLK_ACK_UNKNOWN_CMD,sequenceId, size);
        return -1;
    }
    
    return 0;
}


int gl20_carlock_bev_qcom_msg_decode(uint32_t msgid,
    uint8_t* msg,uint8_t size,uint8_t seq,gl20_carlock_t *gl20_carlock)
{
    int ret =0;
    //int mcu_handshake_is = 0;
    
    if((!msg) || (size == 0))
    {
        ERROR("gl20_carlock_bev_qcom_msg_decode msg is error!");
        return -1;
    }
    unsigned auth_msgid = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_AUTH_MSGID,&auth_msgid,sizeof(auth_msgid));
    unsigned carlock_on_msgid = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_ON_MSGID,&carlock_on_msgid,sizeof(carlock_on_msgid));
    unsigned pmslockResp_msgid = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_PMSLOCKRESP_MSGID,&pmslockResp_msgid,sizeof(pmslockResp_msgid));

    if(msgid == (auth_msgid & 0x1fffffff))
    {
    //     DEBUG("gl20_carlock->step(%u)!",gl20_carlock->step);
        if(gl20_carlock->step == PB_CARLOCK_STEP_AUTH_REQ_SEED)
        {//接收到seed,对数据进行加密后发送给PMS
            INFOR("get car lock auth seed msg id(0x%x)", msgid);
            IDUMP("car lock auth seed msg:",msg, size);
            gl20_carlock_bev_send_auth_key(gl20_carlock,msg,size);
        }
        else if(gl20_carlock->step == PB_CARLOCK_STEP_AUTH_WAIT)
        {//接收到认证结果
            INFOR("get car lock auth result msg id(0x%x)", msgid);
            IDUMP("car lock auth result msg:",msg, size);
            gl20_carlock_bev_auth_ack(gl20_carlock,msg,size);
        }
    }
    else if(msgid == (carlock_on_msgid & 0x1fffffff))
    {
        if(msg[0])
        {
            INFOR("carlock rx pms on msg is ON");
            
            if(gl20_carlock->wait_resp_cycle_on > 0)
            {
                gl20_carlock->wait_resp_cycle_on --;
                
                if(gl20_carlock->wait_resp_cycle_on == 0)
                {  
                    //经过3次上电周期仍然没有接收到指令执行结果反馈，则认为执行失败
                    gl20_carlock_bev_deal_wait_resp(gl20_carlock,0);
                }
                else
                {
                    gl20_carlk_set_wait_resp(gl20_carlock->wait_resp,gl20_carlock->wait_resp_cycle_on);
                }
            }
        }
        else
        {
            INFOR("carlock rx pms on msg is Off");
            gl20_carlock_reset_timer(gl20_carlock);
            // gl20_carlock->on_timer = 0;
        }
    }
    #if EMS_BEV_AVOID_RM
    else if(msgid == (CANID_EMS_BEV_AVOID_RM & 0x1fffffff))
    {
        gl20_carlock_bev_rm_ack(gl20_carlock);
    }
    #endif
    else if(msgid == (pmslockResp_msgid & 0x1fffffff))
    {    
         //解锁/锁车/充电锁车执行结果反馈,在下个上电周期或者条件满足时EMS发送10帧执行结果
         gl20_carlock_bev_rslt_ack_to_pms(gl20_carlock);
    }

    return ret;
}

void carlock_VehExecutedSts_v22(gl20_carlock_t *gl20_carlock)
{
    
    if(gl20_carlock->step == PB_CARLOCK_STEP_HANDSHAKE_OK)
    {
        if(gl20_carlock->cmd == CARLOCK_COMMAND_LOCK)
        {
            if(gl20_carlock->st.lock_execut_sts == 0x01)
            {
                INFOR("recv PMS ExecutedSts lock store");
                gl20_carlock_set_ack(PB_CARLK_ACK_COMMAND_STORE,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
                gl20_carlock->step = PB_CARLOCK_STEP_WAITRES;//等待下次上电周期，EMS响应锁车状态成功
                gl20_carlock->on_timer = 0;
                gl20_carlk_set_wait_resp(CARLOCK_COMMAND_LOCK,CARLK_WAIT_RESP_CYCLE_TIMES);
            }
            else if(gl20_carlock->st.lock_execut_sts == 0x00)
            {
                INFOR("recv PMS ExecutedSts lock fail ");
                gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
                gl20_carlock_set_ack(PB_CARLK_ACK_LOCK_FAIL,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
                gl20_carlock->on_timer = 0;
            }
            else if(gl20_carlock->st.lock_execut_sts == 0x02)
            {
                INFOR("recv PMS ExecutedSts lock success ");
                gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
                gl20_carlock_set_ack(PB_CARLK_ACK_LOCK_OK,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
                gl20_carlock->on_timer = 0;
            }
            else
            {
                //do nothing
            }
            // else if(gl20_carlock->st.lock_execut_sts == 0x00)
            // {
            //     INFOR("recv PMS ExecutedSts lock fail ");
            //     gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
            //     gl20_carlock_set_ack(PB_CARLK_ACK_LOCK_FAIL,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
            //     gl20_carlock->on_timer = 0;
            // }
            // else if(gl20_carlock->st.lock_execut_sts == 0x02)
            // {
            //     INFOR("recv PMS ExecutedSts lock success ");
            //     gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
            //     gl20_carlock_set_ack(PB_CARLK_ACK_UNLOCK_OK,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
            //     gl20_carlock->on_timer = 0;
            // }
            // else if((gl20_carlock->on_timer > 0) && (!time_left(gl20_carlock->on_timer)))
            // {
            //     INFOR("on timeout lock fail ");
            //     gl20_carlock->step = PB_CARLOCK_STEP_GETEXCUTRESTS_ERROR;
            // }

        }

        if(gl20_carlock->cmd == CARLOCK_COMMAND_UNLOCK)
        {
            if(gl20_carlock->st.lock_execut_sts == 0x04)
            {
                INFOR("recv PMS ExecutedSts unlock store");
                gl20_carlock_set_ack(PB_CARLK_ACK_COMMAND_STORE,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
                gl20_carlock->step = PB_CARLOCK_STEP_WAITRES;//等待下次上电周期，EMS响应锁车状态成功
                gl20_carlock->on_timer = 0;
                gl20_carlk_set_wait_resp(CARLOCK_COMMAND_UNLOCK,CARLK_WAIT_RESP_CYCLE_TIMES);
            }
            else if(gl20_carlock->st.lock_execut_sts == 0x03)
            {
                INFOR("recv PMS ExecutedSts unlock fail ");
                gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
                gl20_carlock_set_ack(PB_CARLK_ACK_UNLOCK_FAIL,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
                gl20_carlock->on_timer = 0;
            }
            else if(gl20_carlock->st.lock_execut_sts == 0x05)
            {
                INFOR("recv PMS ExecutedSts unlock success ");
                gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
                gl20_carlock_set_ack(PB_CARLK_ACK_UNLOCK_OK,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
                gl20_carlock->on_timer = 0;
            }
            else
            {
                //do nothing
            }
            // else if(gl20_carlock->st.lock_execut_sts == 0x03)
            // {
            //     INFOR("recv PMS ExecutedSts unlock fail ");
            //     gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
            //     gl20_carlock_set_ack(PB_CARLK_ACK_UNLOCK_FAIL,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
            //     gl20_carlock->on_timer = 0;
            // }
            // else if(gl20_carlock->st.lock_execut_sts == 0x05)
            // {
            //     INFOR("recv PMS ExecutedSts unlock success ");
            //     gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
            //     gl20_carlock_set_ack(PB_CARLK_ACK_UNLOCK_OK,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
            //     gl20_carlock->on_timer = 0;
            // }
            // else if((gl20_carlock->on_timer > 0) && (!time_left(gl20_carlock->on_timer)))
            // {
            //     INFOR("on timeout unlock fail ");
            //     gl20_carlock->step = PB_CARLOCK_STEP_GETEXCUTRESTS_ERROR;
            // }
            
        }

    }

    if(gl20_carlock->step == PB_CARLOCK_STEP_WAITRES)
    {
        if(gl20_carlock->cmd == CARLOCK_COMMAND_LOCK)
        {
             if(gl20_carlock->st.lock_execut_sts == 0x00)
            {
                INFOR("recv PMS ExecutedSts lock fail ");
                gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
                gl20_carlock_set_ack(PB_CARLK_ACK_LOCK_FAIL,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
                gl20_carlock->on_timer = 0;
            }
            else if(gl20_carlock->st.lock_execut_sts == 0x02)
            {
                INFOR("recv PMS ExecutedSts lock success ");
                gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
                gl20_carlock_set_ack(PB_CARLK_ACK_LOCK_OK,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
                gl20_carlock->on_timer = 0;
            }
            else
            {
                //do nothing
            }

        }

        if(gl20_carlock->cmd == CARLOCK_COMMAND_UNLOCK)
        {
            if(gl20_carlock->st.lock_execut_sts == 0x03)
            {
                INFOR("recv PMS ExecutedSts unlock fail ");
                gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
                gl20_carlock_set_ack(PB_CARLK_ACK_UNLOCK_FAIL,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
                gl20_carlock->on_timer = 0;
            }
            else if(gl20_carlock->st.lock_execut_sts == 0x05)
            {
                INFOR("recv PMS ExecutedSts unlock success ");
                gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
                gl20_carlock_set_ack(PB_CARLK_ACK_UNLOCK_OK,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
                gl20_carlock->on_timer = 0;
            }
            else
            {
                //do nothing
            }
            
        }

    }

    if((gl20_carlock->on_timer > 0) && (!time_left(gl20_carlock->on_timer)))
    {
        INFOR("recv pms executedsts timeout!");
        gl20_carlock->on_timer = 0; 
        gl20_carlock_reset_timer(gl20_carlock);
        gl20_carlock->step = PB_CARLOCK_STEP_IDLE;
        gl20_carlk_set_wait_resp(0,0);
        gl20_carlock_set_ack(PB_CARLK_ACK_PMS_TIMEOUT,gl20_carlock->sequenceId,strlen(gl20_carlock->sequenceId));
    }
}


int gl20_carlock_bev_rx_pms_st(canpdu_t *pdu,gl20_carlock_t *gl20_carlock)
{
    unsigned carlock_version = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_VERSION,&carlock_version,sizeof(carlock_version));

    if(pdu->size < 2 )
    {
        ERROR("gl20 carlock rx_pms_st size(%u) is error!",pdu->size);
    }
    
    gl20_carlock->st.engine_disconnect = 0; //清除设备拆除状态
    
    if(((pdu->da08[0] >> 2) & 0x03) == 0x01)
    {/* 车辆远程锁车功能是否激活 */
        gl20_carlock->st.active = 1;
    }
    else gl20_carlock->st.active = 0;
    
    if((pdu->da08[0] & 0x03) == 0x01)
    {/* 车辆锁车状态 */
        gl20_carlock->st.locked = 1;
    }
    else gl20_carlock->st.locked = 0;

    if(((pdu->da08[0] >> 4) & 0x03) == 0x01)
    {/* 防拆功能是否激活 */
        gl20_carlock->st.lock_default_active = 1;
    }
    else gl20_carlock->st.lock_default_active = 0;
    
#if 1 //需要实车匹配，查看此状态是否符合如下判断
    if((((pdu->da08[0] >> 6) & 0x03) == 0x00)
        && (gl20_carlock->st.locked))
    {/* 锁车类型 0x0: 常规锁车*/
        gl20_carlock->st.locked_command = 1;
    }
    else gl20_carlock->st.locked_command = 0;
    
    if((((pdu->da08[0] >> 6) & 0x03) == 0x01)
        && (gl20_carlock->st.locked))
    {/* 锁车类型 0x1: 充电锁车*/
        gl20_carlock->st.locked_charge = 1;
    }
    else gl20_carlock->st.locked_charge = 0;

    if((((pdu->da08[0] >> 6) & 0x03) == 0x03)
        && (gl20_carlock->st.locked))
    {/* 锁车类型 0x3: 防拆锁车*/
        gl20_carlock->st.locked_default = 1;
    }
    else gl20_carlock->st.locked_default = 0;

    if((pdu->da08[1] & 0x07) < 0x04)
    {/* 限速配置结果 0x0: 0 km/h*/

        gl20_carlock->st.limit_speed = (pdu->da08[1] & 0x07);
        switch(gl20_carlock->wait_resp)
        {
            case CARLOCK_COMMAND_LIMIT0:
                if(gl20_carlock->st.limit_speed == 0)
                {
                     gl20_carlock_bev_deal_wait_resp(gl20_carlock,1);   
                }
            break;
             case CARLOCK_COMMAND_LIMIT5:
                if(gl20_carlock->st.limit_speed == 1)
                {
                     gl20_carlock_bev_deal_wait_resp(gl20_carlock,1);   
                }
            break;
             case CARLOCK_COMMAND_LIMIT10:
                if(gl20_carlock->st.limit_speed == 2)
                {
                     gl20_carlock_bev_deal_wait_resp(gl20_carlock,1);   
                }
            break;
             case CARLOCK_COMMAND_LIMIT20:
                if(gl20_carlock->st.limit_speed == 3)
                {
                     gl20_carlock_bev_deal_wait_resp(gl20_carlock,1);   
                }
            break;
            case CARLOCK_COMMAND_LOCK:
                if(gl20_carlock->st.locked == 1)
                {
                    if((carlock_version == CARLOCK_VERSION_JL16) || (carlock_version == CARLOCK_VERSION_JL20))
                    {
                        INFOR("CARLOCK STATUS:%d",gl20_carlock->st.locked);
                        gl20_carlock_bev_deal_wait_resp(gl20_carlock,1);
                    }
                }
            break;
            case CARLOCK_COMMAND_UNLOCK:
                if(gl20_carlock->st.locked == 0)
                {
                    if((carlock_version == CARLOCK_VERSION_JL16) || (carlock_version == CARLOCK_VERSION_JL20))
                    {
                        INFOR("UNLOCK STATUS:%d",gl20_carlock->st.locked);
                        gl20_carlock_bev_deal_wait_resp(gl20_carlock,1);
                    }
                }
            break;
            case CARLOCK_COMMAND_CHARGELOCK:
                if((gl20_carlock->st.locked == 1) && (gl20_carlock->st.locked_charge == 1))
                {
                    if((carlock_version == CARLOCK_VERSION_JL16) || (carlock_version == CARLOCK_VERSION_JL20))
                    {
                        INFOR("CHARGELOCK STATUS:%d",gl20_carlock->st.locked);
                        gl20_carlock_bev_deal_wait_resp(gl20_carlock,1);
                    }
                }
            break;
            default:break;

        }
            
    }

    gl20_carlock->st.lock_execut_sts = (pdu->da08[1] & 0xE0) >> 5;
    if((carlock_version == CARLOCK_VERSION_JL22))
    {
        carlock_VehExecutedSts_v22 ( gl20_carlock);
    }

 
#endif
    return 0;
}

/* 握手相关 */
void gl20_carlock_bev_rcv_on(canpdu_t *pdu,gl20_carlock_t *gl20_carlock)
{
    uint8_t on_current;
    unsigned carlock_on_msgid = 0;
    unsigned carlock_version = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_VERSION,&carlock_version,sizeof(carlock_version));
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_ON_MSGID,&carlock_on_msgid,sizeof(carlock_on_msgid));
    carlock_on_msgid &= 0x1fffffff;

    if(((get_funconfig_value(FUNC_VEHICLE_TYPE) == FUNC_VEHTYPE_VE21_L4_EV) ||
        (get_funconfig_value(FUNC_VEHICLE_TYPE) == FUNC_VEHTYPE_N72_EV_H) ||
        (get_funconfig_value(FUNC_VEHICLE_TYPE) == FUNC_VEHTYPE_N72_EV_HUILIAN))
       && (carlock_on_msgid == VE21_CARLK_ON_MSGID))
    { //VE21 信号 0x162
        on_current = (pdu->da08[3] >> 2) & 0x01;
    }
    else if((carlock_on_msgid == G3_CARLK_ON_MSGID))
    {
        on_current = (pdu->da08[5] >> 2) & 0x07;
        if((on_current == 2) || (on_current == 3))
        {
            on_current = 1;  
        }
        else on_current = 0;  
    }
    else if(carlock_on_msgid == 0x313)
    { 
        on_current = (pdu->da08[6] >> 2) & 0x03;
    }
    else if(carlock_on_msgid == (LR0X_CARLK_ON_MSGID & 0x1fffffff))
    {
        on_current = (pdu->da08[6] >> 2) & 0x03;
    }
    else
    {
        on_current = gl20_data_get_ptready();
    }
    // ERROR("carlock_on_msgid : %08x,on_current(%u),gl20_carlock->on(%u)",carlock_on_msgid,on_current,gl20_carlock->on);       
    if (gl20_carlock->on == 0 && on_current == 1)
    {
        if(gl20_qcom_put_queue(GL20_MSG_FID_CARLOCK,(pdu->msid & (0x7fffffff)),
        &on_current,1,1))
        {
            ERROR("gl20_qcom_put_queue put is failed");       
        }
        else
        {   
            gl20_carlock->on = 1;   //上ON电
            INFOR("gl20 carlock : PMS_IgniteSts is ON");
            
            if(carlock_version == CARLOCK_VERSION_JL22)
            {
                if(gl20_carlock->step == PB_CARLOCK_STEP_WAITRES) 
                {
                    gl20_carlock->on_timer =  time_msec() + 6*1000 ;
                }  
            }

        }
    }

    if (gl20_carlock->on  == 1 && on_current != 1)
    {
        #if 0
        if(gl20_qcom_put_queue(GL20_MSG_FID_CARLOCK,CARLK_BEV_EMS_ON_MSGID,(char*)&on_current,1,1))
        {
            ERROR("gl20_qcom_put_queue put is failed");       
        }
        else
        #endif
        {
            gl20_carlock->on = 0;
            pms_resp_result_cnt = 0;
            gl20_carlock_reset_timer(gl20_carlock);
            // gl20_carlock->on_timer = 0;
            INFOR("gl20 carlock :PMS_IgniteSts is OFF");
        }
    }
}


static void decode_charge_st(canpdu_t *pdu,gl20_carlock_t *gl20_carlock)
{
    uint8_t charge_st;
    static uint8_t charge_sta;
 // 1：CS_STOPCHARGE，停车充电
// 2：CS_RUNCHARGE，运行充电
// 3：CS_NOCHARGE，未充电
// 4：CS_CHARGEFINISH，充电完成
// /6：CS_ABNORMAL，异常
    //charge_st = (pdu->da08[0] >> 4) & 0x0f;
    charge_st = gl20_data_get_charge_st();
    if((charge_sta == 1) && (charge_st == 2))
    {
        INFOR("start charging!");
        charge_sta = 1;
    }
     if((charge_sta == 1) && ((charge_st == 3) || (charge_st == 4) || (charge_st == 6)))
     {
        INFOR("charge end!");
        charge_sta = 0;
        if(gl20_carlock->wait_resp == CARLOCK_COMMAND_CHARGELOCK)//充电结束后，仍未锁车，则过滤掉指令上报失败
        {
            gl20_carlock_bev_deal_wait_resp(gl20_carlock,0);
        }
     }
}



int gl20_carlock_bev_can_cb(canpdu_t *pdu, gl20_carlock_t *gl20_carlock)
{
    int ret =0;
    uint32_t msid = pdu->msid & (0x1fffffff);
    unsigned char carlock_port = 0xf;
    unsigned char index = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_PORT,&carlock_port,sizeof(carlock_port));
    get_config_veh_func_info(VEH_FUNC_INFO_INDEX,&index,sizeof(index));
    // if(pdu->port != G3_CARLK_BEV_CAN_PORT) return -1;
    //INFOR("port(%d),pdu->msid(0x%x),msid(0x%x)",pdu->port,pdu->msid,pdu->msid & (0x7fffffff));
    unsigned auth_msgid = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_AUTH_MSGID,&auth_msgid,sizeof(auth_msgid));
    unsigned carlock_on_msgid = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_ON_MSGID,&carlock_on_msgid,sizeof(carlock_on_msgid));
    unsigned pmslockResp_msgid = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_PMSLOCKRESP_MSGID,&pmslockResp_msgid,sizeof(pmslockResp_msgid));
    unsigned pmslockinfor_msgid = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_CARLOCK_PMSLOCKINFOR_MSGID,&pmslockinfor_msgid,sizeof(pmslockinfor_msgid));
    if(msid == (auth_msgid & 0x1fffffff) && pdu->port == carlock_port)
    {
        // IDUMP("car lock auth msg:",pdu->da08, pdu->size);
        ret = gl20_qcom_put_queue(GL20_MSG_FID_CARLOCK,msid,
        pdu->da08,pdu->size,1);
    }
    else if(msid == (pmslockinfor_msgid & 0x1fffffff) && pdu->port == carlock_port )
    {
        if(pms_can_carkss <=10 ) pms_can_carkss ++;
        if(pms_can_carkss > 10)
        {
            //DDUMP("car lock pms_st msg:",pdu->da08,pdu->size);
            gl20_carlock_bev_rx_pms_st(pdu,gl20_carlock);
        }


    }
    else if(msid == (carlock_on_msgid & 0x1fffffff))
    {
        if((index == FUNC_VEHTYPE_LR24_METH_EXTEN || index == FUNC_VEHTYPE_LR23_METH_EXTEN \
        || index == FUNC_VEHTYPE_L2LE5C_LREV) )
        {
            if(pdu->port == CAN_PORT1)
            {
                gl20_carlock_bev_rcv_on(pdu,gl20_carlock);
            }
        }
        else
        {
            if(pdu->port == carlock_port)
            {
                gl20_carlock_bev_rcv_on(pdu,gl20_carlock);
            }
        }
        
    }
    else if(msid == (pmslockResp_msgid & 0x1fffffff) && pdu->port == carlock_port )
    {
        //解锁/锁车/充电锁车执行结果反馈,在下个上电周期或者条件满足时EMS发送10帧执行结果
        gl20_carlock_bev_pms_executelockresults(gl20_carlock,pdu->da08,pdu->size);
        
        if(pms_resp_result_cnt < 1)//所以为了减小tbox信道，只处理2次这条报文
        {
            pms_resp_result_cnt++;
            ret = gl20_qcom_put_queue(GL20_MSG_FID_CARLOCK,msid,
                    pdu->da08,pdu->size,1);
        }

    }
    else if(msid == (gl20_data_get_charge_st_msgid() & 0x1fffffff))
    {
        if((index == FUNC_VEHTYPE_LR24_METH_EXTEN || index == FUNC_VEHTYPE_LR23_METH_EXTEN \
        || index == FUNC_VEHTYPE_L2LE5C_LREV) )
        {
            if(pdu->port == CAN_PORT1)
            {
                decode_charge_st(pdu,gl20_carlock);   
            }
        }
        else
        {
            if(pdu->port == carlock_port)
            {
                decode_charge_st(pdu,gl20_carlock);   
            }
        }
    }

    return ret;
}



