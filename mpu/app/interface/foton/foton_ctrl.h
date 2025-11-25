#ifndef __FOTON_CTRL_H_
#define __FOTON_CTRL_H_

#include "foton.h"
#include <stdint.h>
#include "../lcctrl/lcctrl.h"

#define TSP_CMD_NUM                     3
#define FT_CTRL_CMD_ISSUE_TIMEOUT       (10*1000)
#define FT_CTRL_PACK_DATA_LENGTH        1024
#define FT_CTRL_RANDOM_TIMEOUT          (10*1000)

#define FT_CTRL_CMD_TTMEOUT_MAX         (2*60*1000)
#define FT_CFG_ITEM_BATTERY_LEN         23

#define FT_CTRL_UP_ANSWER               FT_EXTEND_UP_ANSWER
#define FT_CTRL_UP_COMMAND              FT_EXTEND_UP_COMMAND

typedef enum
{
    INST_LCCTRL_MASK_UNUSE = 0,
    INST_LCCTRL_MASK_USE,
}INST_FT_CTRL_MASK_ST;

typedef enum                            //TSP with TBOX communication message id
{
    TSPTOTBOX_CONTROL_CMD_NEW        = 0x06A1,   //平台请求远程控制新协议 --下行
    TBOXTOTSP_CONTROL_RESULT_NEW     = 0x86A1,   //终端反馈控制状态新协议 --上行
}FT_LCCTRL_TSP_MSG_ID;

typedef enum                        //0x85A0 control instruction status
{
    FT_CTRL_CMD_VALID               = 0x00,     //请求有效
    FT_CTRL_CMD_UNKNOWN             = 0x01,     //ָ指令未知
    FT_CTRL_CMD_REQ_NO_OVERTIME     = 0x02,     //ͬ同一模块指令请求间隔时间小于 10 秒
    FT_CTRL_CMD_REVERS              = 0x03,     //预留
}FT_CTRL_CMD_STATE;

//foton远程控制命令
typedef struct
{
    uint8_t parid03;  //控制参数ID
    uint8_t parid03len; //控制参数长度
    uint8_t ordertime[2];//控制参数-预约加热出行时间
    uint8_t parid04;  //控制参数ID
    uint8_t parid04len; //控制参数长度
    uint8_t orderheat_reset;//预约加热功能重复设置
    uint8_t parid0B;  //控制参数ID
    uint8_t parid0Blen; //控制参数长度
    uint8_t endtime[2];   //控制参数结束时间
    uint8_t parid07;  //控制参数ID
    uint8_t parid07len; //控制参数长度
    uint8_t v2g_soc;   //soc
    uint8_t parid0C;  //控制参数ID
    uint8_t parid0Clen; //控制参数长度
    uint8_t FullCharge_Flag;//直至充满
    uint8_t holdparid01;    //参数ID 0x01
    uint8_t holdparid01len; //参数长度
    uint8_t holdparid02;    //参数ID 0x01
    uint8_t holdparid02len; //参数长度    
    uint8_t holdparid06;    //参数ID 0x06
    uint8_t holdparid06len; //参数长度
    uint8_t holdparid09;    //参数ID 0x09
    uint8_t holdparid09len; //参数长度

    uint8_t defrostparid05;    //打冷参数ID 0x05
    uint8_t defrostparid05len; //打冷参数长度
    uint8_t defrost;            //除霜开关 1：开，2：关

    uint16_t holdtime;      //持续时间 单位:s
    uint8_t airmode;        //空调模式 1：开启前除霜，2：开启AUTO，3：开启Hi，4：开启Low，5:一键除霜，6:极速制热，7:极速制冷，8：座舱清洁  
    int8_t temp;            //设定温度
    uint8_t gear;           //档位
}ctrl_parameter_t; //控制参数

typedef struct
{
    uint8_t mask;       //表示掩码
    uint8_t flowid[6];//time 流水号数组，通常用于表示时间
    uint64_t timestamp;//表示时间戳

    uint8_t tasknolen;  /*任务编号长度*/
    uint8_t taskno[64]; /*任务编号*/
    uint16_t ctrl_cmd;   //表示控制命令 0x00F0/OX00F1
    uint8_t ctrl_cmd_ex; //表示控制子指令
    uint8_t cmd_status;  //控制命令状态，1=执行中，0=未执行
    uint8_t ctrl_parno;//控制参数个数
    ctrl_parameter_t ctrl_parameter;   //控制参数 
}FT_LCCTRLNEW_ST; //foton远程控制命令新

typedef struct  
{
    uint8_t tasknolen;  /*任务编号长度*/
    uint8_t taskno[64]; /*任务编号*/
    uint8_t flowid[6];  //自定义消息时间
    uint8_t cmd_st;     //远程控制指令执行状态
    uint16_t ident_st;  //远程控制指令执行错误码    
}__attribute__ ((packed))FT_CTRL_MSG_86A1;
/* message struction type end */

extern int ft_lcctrl_init( INIT_PHASE phase );
extern void ft_lcctrl_check_enrcy_resp(  ft_stat_t *state );
extern void ft_lcctrl_set_id_key_resp(unsigned char num );
extern int ft_lcctrl_battheat_result_send( ft_stat_t *state, tsp_ctrl_msg* cmd);
extern int ft_lcctrl_cold_result_send( ft_stat_t *state, tsp_ctrl_msg* cmd);
extern int ft_lcctrl_charge_keepwarm_result_send( ft_stat_t *state, tsp_ctrl_msg* cmd);
extern int ft_lcctrl_new_result_send( ft_stat_t *state, tsp_ctrl_msg* cmd);

/* extern function list */
extern int Inst_ft_lcctrl_recv_proc( FT_LCCTRL_TSP_MSG_ID msgid,unsigned char* data,int length);
extern int Inst_ft_lcctrl_init( INIT_PHASE phase );
extern int Inst_ft_lcctrl_result_send( ft_stat_t *state, tsp_ctrl_msg* cmd);
extern void Inst_ft_random_timeout();
extern void Inst_ft_ctrl_mask_set(unsigned char cmd , unsigned char set);
extern void foton_lcctrl_msg_report(ft_stat_t *state);
extern FT_LCCTRLNEW_ST* ft_lcctrl_get_ctrlcmd(unsigned char cmd);
extern int foton_lcctrl_result_st_check();
/* function list end */

#endif
