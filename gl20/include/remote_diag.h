#ifndef __REMOTE_DIAG_H__
#define __REMOTE_DIAG_H__

#define DIAG_REQUEST_LEN 7
#define DIAG_RESPONSE_LEN 256
#define ECU_NAME_LEN		(10)
#define DIAG_ECU_NUM		(80)

#define PID_NAME_RMTDIA  "pid_name_rmtdig"
#define PID_NAME_RMTDIA_ODX  "pid_name_rmtdig_odx"
typedef int (*rmt_diag_out_cb)(void *state);

typedef enum
{
	DIAG_HOLD_IDLE = 0,
	DIAG_HOLDING,
} DIAG_HOLDTYPE;


/* 远程诊断命令发起来源 */
typedef enum
{
    REMOTE_DIAG_SHELL = 0,
    REMOTE_DIAG_GL20,
    REMOTE_DIAG_FOTA,
} REMOTE_DIAG_FID_TYPE;

/* 远程诊断触发原因 */
typedef enum
{
    REMOTE_DIAG_OF_ON,/*ON档上电1min后上报一次*/
    REMOTE_DIAG_OF_CYCLE,/* 每60min上报一次 */
    REMOTE_DIAG_OF_TSP,/* 平台请求诊断 */
    REMOTE_DIAG_OF_WARNING,/* WARNING MESSAGE触发上报 */
} REMOTE_DIAG_REPORT_REASON;

typedef enum
{
    REMOTE_DIAG_OK = 0,
    REMOTE_DIAG_ERROR_PAR_INVALID,//参数错误
    REMOTE_DIAG_ERROR_WAKEUP_TMO, //唤醒车辆超时
    REMOTE_DIAG_ERROR_SECUR_TMO,  //安全认证超时
    REMOTE_DIAG_ERROR_INSIDE,     //内部错误，如通信错误
    REMOTE_DIAG_ERROR_CONDITION,  //条件不满足
    REMOTE_DIAG_ERROR_EX_FAIL,    //执行失败
} remote_diag_error_t;

/* 远程诊断服务请求type */
typedef enum
{
    REMOTE_DIAG_READ_DTC = 0,//读DTC
    REMOTE_DIAG_READ_HW,//读did硬件版本
    REMOTE_DIAG_READ_SW,//读did软件版本
    REMOTE_DIAG_READ_CW,//读did软件版本
    REMOTE_DIAG_SERVICE_NUM,
} REMOTE_DIAG_SERVICE_TYPE;
/* 单条远程诊断命令执行结果 */
typedef enum
{
    REMOTE_DIAG_CMD_RESULT_NRC,
    REMOTE_DIAG_CMD_RESULT_OK,/*已正确结束*/
} REMOTE_DIAG_CMD_RESULT_TYPE;

/* 单条远程诊断命令执行状态 */
typedef enum
{
    REMOTE_DIAG_CMD_NOT_START = 0,//未开始
    REMOTE_DIAG_CMD_OPENING,/* 已发送配置命令，等待响应*/
    REMOTE_DIAG_CMD_SESSION_CONTROL_DONE,/* 会话控制 切换会话完成*/
    REMOTE_DIAG_CMD_DIAGNOSING,/* 已发送诊断请求，等待诊断响应*/
    REMOTE_DIAG_CMD_ClOSING,/* 已发送关闭请求，等待响应*/
    REMOTE_DIAG_CMD_NUM,/* 远程诊断命令状态数 */
} REMOTE_DIAG_CMD_STATE_TYPE;


/* 远程诊断命令执行状态 */
typedef enum
{
    REMOTE_DIAG_IDLE = 0,//未开始
    REMOTE_DIAG_EXECUTING,//执行中
    REMOTE_DIAG_FINISHED,//执行完成，并已将远程诊断结果发送出去
} REMOTE_DIAG_STATE_TYPE;
typedef struct
{
//    unsigned int baud;
//    unsigned int port;
//    unsigned int request_id;
//    unsigned int response_id;
    char	ecu_name[ECU_NAME_LEN];
    char    ecu_unet[6];
    //REMOTE_DIAG_ECUTYPE ecu_type;
    unsigned int diag_request_len[REMOTE_DIAG_SERVICE_NUM];
    unsigned char level;
    unsigned char session;
    unsigned char svr_num;
    unsigned char diag_request[REMOTE_DIAG_SERVICE_NUM][DIAG_REQUEST_LEN];/*UDS msg*/
} remote_diag_request_t;

typedef struct
{
    remote_diag_request_t remote_diag_request[DIAG_ECU_NUM];
    int request_no;
} remote_diag_request_arr_t;
typedef struct
{
    //unsigned int request_id;
    //unsigned int response_id;
    char	*ecu_name;
    unsigned char diag_response[REMOTE_DIAG_SERVICE_NUM][DIAG_RESPONSE_LEN];/*UDS msg*/
    unsigned int diag_response_len[REMOTE_DIAG_SERVICE_NUM];
    REMOTE_DIAG_CMD_RESULT_TYPE result_type;
} remote_diag_response_t;

typedef struct
{
    remote_diag_response_t remote_diag_response[DIAG_ECU_NUM];
    int response_no;

} remote_diag_response_arr_t;
typedef struct
{
    int netid;
    /* 远程诊断请求 */
    remote_diag_request_arr_t request_arr;

    /* 远程诊断响应 */
    remote_diag_response_arr_t response_arr;

    /* 当前诊断命令序号，用于接收响应处理 */
    int current_cmd_no;

    /* 当前诊断命令状态 */
    REMOTE_DIAG_CMD_STATE_TYPE current_cmd_state;

    /* 当前远程诊断模块状态 */
    REMOTE_DIAG_STATE_TYPE st;

    /* 当前远程诊断触发原因 */
    REMOTE_DIAG_REPORT_REASON fid;
    DIAG_HOLDTYPE hold_st;
    /* 当前远程诊断acksequenceId */
    char       acksequenceId[20];
} remote_diag_state_t;

typedef struct
{
    uint8_t fid;
    char cmd[16];
    uint8_t cmd_len;
    char       acksequenceId[20];
} remote_diag_req_t;

extern int remote_diag_req_put_queue(int type,char* diag_cmd,int diag_msg_len,char* acksequenceId);
extern unsigned char remote_diag_get_ecu_num(void);
extern int remote_diag_register_ver_out_cb(rmt_diag_out_cb callback);
extern int remote_diag_register_out_cb(rmt_diag_out_cb callback);
extern int remote_diag_get_ecu_name(unsigned char index, char *name,unsigned char len);
extern int remote_diag_get_ecu_netn(unsigned char index,char *netn_name,unsigned char len);

#endif 

