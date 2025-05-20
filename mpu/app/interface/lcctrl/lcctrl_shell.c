#include "lcctrl_api.h"
#include "log.h"
#include "lcctrl_shell.h"
#include "lcctrl_sm.h"
#include "shell_api.h"
#include <string.h>
#include <stdlib.h> 
#include "timer.h"
#include <tcom_api.h>
#include <cfg_api.h>
#include "lcctrl.h"
#include "dev_api.h"

/*
    1、修改平台应答位
    2、清空id + 密钥
*/
/****************************************************************
function:     lcctrl_shell_set_tsp_resp
description:  shell set control platfrom response id&key upload
input:        0 no respnose ; 1 response
output:       none
return:       0
****************************************************************/
static int lcctrl_shell_set_tsp_resp (int argc, const char **argv )//shell指令修改平台密钥上报
{
    if( argc != 1)
    {
        shellprintf("Input parameter number unvalid \r\n");
        shellprintf("cmd: settspctrlup <0/1> \r\n");
        return 0;
    }
    
    unsigned char type = 0;
    unsigned int length = 1;
    
    sscanf(argv[0], "%x", (unsigned int*)&type);
    shellprintf("type  %x , %d ,%c \r\n",type,type,type);
    if ( cfg_set_para(CFG_ITEM_ID_KEY_PLATFROM_RESPONSE, &type, length) == 0 )
    {
        shellprintf("set OK \r\n");
    }
    else 
    {
        shellprintf("set fail \r\n");
    }
    
    return 0;
}

/****************************************************************
function:     lcctrl_shell_set_tsp_resp
description:  shell set control platfrom response id&key upload
input:        0 no respnose ; 1 response
output:       none
return:       0
****************************************************************/

static int lcctrl_shell_cmd_test (int argc, const char **argv )
{
    if ( argc != 3)
    {
        shellprintf("Input parameter number unvalid \r\n");
        shellprintf("cmd: lcctrl <cmd> <para> <cmd_ex>\r\n");
        return 0;
    }
    TCOM_MSG_HEADER msg;
    tsp_ctrl_msg send;


    unsigned char flowid[6] = {0x11,0x12,0x13,0x14,0x15,0x16};
    unsigned char cmd = 0 , para = 0 , cmd_ex = 0;
    memset( &send , 0 , sizeof(tsp_ctrl_msg) );

    sscanf(argv[0], "%x %x %x", (unsigned int*)&cmd , (unsigned int*)&para , (unsigned int*)&cmd_ex);
    
    shellprintf("Set parameter , cmd %x , para %d , cmd_ex %c \r\n",cmd,para,cmd_ex);

    send.ctrlid = cmd;                         //ID
    send.other_para.ctrlpara = para;           //参数
    send.other_para.ctrlopt = cmd_ex;          //子命令
    
    memcpy( send.flowid , flowid , sizeof(flowid));
    
    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_LCCTRL;
    msg.msgid    = LCCTRL_MSG_CTRLCMD;
    msg.msglen   = sizeof(tsp_ctrl_msg);

    if (tcom_send_msg(&msg, &send))
    {
        shellprintf("lcctrl tcom send fail\r\n");
        return -1;
    }
    shellprintf("shell send success\r\n");
    return 0;
}

int lcctrl_shell_can_send_test(int argc, const char **argv)
{
    if ( argc != 1 )
    {
        shellprintf("Input parameter number unvalid \r\n");
        shellprintf("cmd: ctrlsendtest <type>[1:single frame  2:multiframe]\r\n");
        return 0;
    }
    unsigned char type = 0;

    int stype = 0x61;
    unsigned char buf[4] = {0x01,0x02,0x03,0x04};
    
    sscanf(argv[0] , "%x" , (unsigned int*)&type);
    shellprintf("type 0x%x\r\n",type);
    switch( type )
    {
        case 1:
            crtl_id_send(LCCTRL_CAN_TYP_EVENT, LCCTRL_WAKE, &stype);
            break;
        case 2:
            ctrl_bcm_encrypt_send1(LCCTRL_CAN_TYP_MIX, buf, LCCTRL_CMD ,&stype);
            break;
        default:
            break;
    }
    shellprintf("shell can send test over\r\n");
    return 0;
}

int lcctrl_shell_init(INIT_PHASE phase)
{
    int ret = 0;

    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
                ret |= shell_cmd_register_ex("settspctrlup", NULL , lcctrl_shell_set_tsp_resp ,"lcctrl set ID KEY platform response");
                ret |= shell_cmd_register_ex("lcctrltest", NULL , lcctrl_shell_cmd_test ,"lcctrl test command send to lcctrl module");
                ret |= shell_cmd_register_ex("ctrlsendtest", NULL , lcctrl_shell_can_send_test ,"lcctrl can send test");
            break;
    }

    return ret;
}

