#ifndef __GL20_PROT_H__
#define __GL20_PROT_H__


#include "../mqtt/mqtt_client.h"
#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include "VehInspection.pb.h"
#include "gl20_ConfigCode.h"
#include "DiagOdx.pb.h"
#include "HeartBeat.pb.h"
#include "Login.pb.h"
#include "main.pb.h"
#include "param.h"
#include "commonapi/ModuleModemNetDialClientImpl.h"


#define DiagOdx_Result_Send  0x0300     /* 远程诊断结果发送等待状态 */
#define VehicleParam_ServiceId_GB       0xff

#define UnixSec_20000101         946656000l //20000101 0时刻的时间戳
#define Tsp20ProtocolVersion     186
#define CreatorIPAddress         "10.210.2.22"

#define GL20_ACTIVE_INTV         (1000 * 30) //30s


#define OEMCode_Def             "ITST"
#define OEMSN_Def               ""
//#define OEMBatchNum_Def         "intest_G3"
#define GeelyPartsNum_Def       "ITST"
//#define SWVersion_Def           "006007"
//#define HWVersion_Def           "0800"

#define LR23_24TBOX_VoiceInfor_ID       0x18FAF09F
#define N72_TBOX_VoiceInfor_ID          0x1FF
#define MMI_TTSResp_ID                  0x18FFD741

#define TOPICLEN_MAX       128
#define CERT_FAIL_BACK            1  //cert file backup config

#define ActiveTopic_Tbox         "mqtt/server/topic/vehicle_activate"
#define ActiveTopic_Tsp          "mqtt/tbox/%s/topic/vehicle_activate"
/*由于平台代码原因，新定义的扩展数据topic会导致原TSP2.0返回错误，所以将上一层topic修改掉*/
#define ExDataSetTopic_Tbox      "mqtt/server/topic_extend/up_can_set"
#define ExDataSetTopic_Tsp       "mqtt/tbox/%s/topic_extend/up_can_set"
#define ExDataQueryTopic_Tbox    "mqtt/server/topic_extend/up_can_query"
#define ExDataQueryTopic_Tsp     "mqtt/tbox/%s/topic_extend/up_can_query"
#define ExDataLocalUpCfg_Tbox    "mqtt/server/%s/topic_extend/up_ex_file_cfg"
#define ExDataLocalUpCfg_Tsp     "mqtt/tbox/%s/topic_extend/up_ex_file_cfg"
#define ExDataLocalUp_Tbox       "mqtt/server/%s/topic_extend/up_ex_file_tsm"
#define ExDataSendTopic_Tbox     "mqtt/server/topic_extend/up_ex_data"
#define SubTopc_Tsp              "mqtt/tbox/%s/topic/#"
#define SubTopc_Tbox             "mqtt/server/topic/#"
#define SubTopc_Tsp_ExData       "mqtt/tbox/%s/topic_extend/#"
#define SubTopc_Tbox_ExData      "mqtt/server/topic_extend/#"

/*远程诊断Tbox发送主题*/
#define RemDiag_Tbox                "mqtt/server/topic_diag/remote_diagodx"
/*远程诊断TSP发送主题*/
#define RemDiag_Tsp                 "mqtt/tbox/%s/topic_diag/remote_diagodx"

#define GeneralControl_Tsp_Topic    "mqtt/tbox/%s/topic/general_control"
#define GeneralControl_Tbox_Topic   "mqtt/server/topic/general_control"

#define RequestCertTopic_Tbox       "mqtt/server/topic/request_cert"
#define RequestCertTopic_Tsp        "mqtt/tbox/%s/topic/request_cert"
#define RequestCertTopicack_Tbox    "mqtt/server/topic/request_cert_ack"
#define RequestCertTopicack_Tsp     "mqtt/tbox/%s/topic/request_cert_ack"
#define RequestAuthTopic_Tbox       "mqtt/server/topic/request_auth"
#define RequestAuthTopic_Tsp        "mqtt/tbox/%s/topic/request_auth"
#define AuthenticationTopic_Tbox    "mqtt/server/topic/authentication"
#define AuthenticationTopic_Tsp     "mqtt/tbox/%s/topic/authentication"
#define GL20_PWDG_TIMEOUT_MAX 60000 * 5
#define Vsoc_Idps_Tsp     			"mqtt/tbox/%s/topic/idps_downstream_message"


enum TransmitData_type{
    VehicleParamT   = 1,            //VehicleParam 数据类型
    GB32960T        = 2,            //新能源国标 GB32960源数据
    JT808T          = 3,             //JT 808 源数据
    EyParamT		= 4,			//易易换电数据类型
    VSOCT			= 5,			//VSOC
};


typedef enum{
    NO_PPKI = 0,                   // 无PKI
    DOUBLE_PKI = 1,                // 双向PKI认证
    SIGNLE_PKI  = 2,               // 单向PKI认证
}LINK_TYPE;



typedef struct 
{
    char     url[256];
	char     ip[32];
    uint16_t      port;
    char     singl_url[256];
    uint16_t singl_port;
    char     double_url[256];
    uint16_t    double_port;
    char     user[32];
    char     password[32];
    char     vin[18];
    char     barcode[31];
    char     oemsn[15];
    mqtt_client_t  *mqtt_cli;
    uint8_t state;
    uint8_t req_disconnect;
    char    config_byte[64];
    char    upgrade_url[256];
    uint8_t link_type;
    uint32_t recharge_vol;
    uint32_t intecharg_vol;
    uint16_t rpt_interval;
    uint8_t  digitalkey_conf;
    char  iccid[21];
    char  eskcode[33];
    char sn[9];
    char part_number[11];
} gl20_prot_t;
#define SOCK_MAX_IFRNLEN 32
typedef struct
{
    /* protocol status */
    uint8_t online;
    int network;
    uint16_t wait;
    uint16_t retry;
    uint16_t seq;
    uint8_t subscribe_done;
    uint8_t subscribe_num;
    uint64_t waittime;
	uint64_t rpttime;
    uint16_t sockintv;
    /* static status */
    uint16_t timeout;
    uint8_t  active_flag;
	uint32_t rt_exdata_file_num;    //实时扩展数据文件号
    uint8_t  exdata_send_flag;      //定时扩展数据发送标志
    uint8_t  exdata_retState_flag;  //扩展数据返回查询状态发送标志
    uint8_t  exdata_setState_flag;  //扩展数据返回设置状态发送标志
    uint8_t  rmtdiag_send_res_flag;  //远程诊断发送结果标志
    uint8_t  rmtdiag_send_ack_flag;  //远程诊断发送结果标志
    uint8_t  rmtdiag_send_busy_flag;  //远程诊断发送结果标志
    uint8_t  notification_done_flag;  //事件通知发送完成标志
    uint8_t  gl20_suspend;
    uint64_t digital_key_time;
    uint8_t allow_sleep;
    uint8_t can_active;
    uint64_t forcesleep_timestamp;
	uint64_t svt_endtimestamp;      //远程追踪结束时间戳
    uint8_t  factory_mode;
    uint8_t  sms_wakeup;
    uint64_t  sms_wakeup_time;
    uint8_t  bcall_st;
    uint8_t  ecall_st;
    uint8_t  icall_st;
	uint8_t  emmc_status;
	uint8_t  emmc_hascheck;
    uint8_t pwdg_id;
	uint32_t value_soh;
    uint32_t value_soc;
    uint32_t battery_level;
    uint32_t dte_battery;
    uint32_t dte_fuel;
    uint32_t fuel_level;
    char sw_version[32];
    char hw_version[32];
    char net_iface[SOCK_MAX_IFRNLEN];

} gl20_state_t;


typedef struct
{
    MainParam msg_MainParam ;
    VehicleParam msg_VehicleParam ;
    MainParam msg_MainParam_rec ;
    VehicleParam msg_VehicleParam_rec ;
    uint16_t  buf_veh_len;      // 必须放在buf_veh前,不连续会发生错误
    uint8_t buf_veh[1024*4];    //扩展数据200条can报文时，长度为3420
    uint8_t buf_main[1024*4];   //扩展数据200条can报文时，长度为3420
    char sequenceId[30];        //扩展数据发送的序列号
    char sequenceId_exdata_up[30];  //定时扩展数据上报的序列号
    char tsptopic[TOPICLEN_MAX];
    uint64_t timestamp;
} gl20_msg_t;

typedef enum{
    DiagOdx_idle = 0,               // 空闲
    DiagOdx_ing  = 1,               // 诊断中
    DiagOdx_done = 2                // 诊断完成
}DiagOdx_enum;

typedef struct
{
    MainPb msg_MainPb_rec ;
    MainPb msg_MainPb ;
    DiagOdx *msg_DiagOdx_rec ;
    DiagOdx *msg_DiagOdx_proc ;
    DiagOdx_enum DiagOdx_state;
    HeartBeat msg_HeartBeat ;
    Login msg_Login ;
    unsigned char tk_state ;
}remdiag_msg_t;



typedef struct
{
    gl20_state_t state;
    gl20_msg_t msg;
    remdiag_msg_t remdiag_msg;
    unsigned int filesize;
} gl20_t;


enum Active_enum{
    NoActive = 0,               //
    ReadyToActive = 1,          //
    Actived = 2                 //
    
};

enum MtSend_enum{
    NoMtSend = 0,           // mqtt无发送
    MtSending = 1,          // mqtt 发送ing
    MtSended = 2            // mqtt 发送完成
};
    
typedef enum
{
    GL20_MSG_FID_MQTT_CON = 1,
    GL20_MSG_FID_CARLOCK,
    GL20_MSG_FID_UPLDFILE,
    GL20_MSG_FID_EMMCST_NOTIFY,
    GL20_MSG_FID_MAX,
} GL20_QCOM_MSG_FID;

extern comapi_nminfo_t  gl20_netinfo;


#if 1
// extern ql_mutex_t rmt_diag_odx_mtx;
// #define RMT_DIAG_ODX_LOCK() ql_rtos_mutex_lock(rmt_diag_odx_mtx, QL_WAIT_FOREVER)
// #define RMT_DIAG_ODX_UNLOCK() ql_rtos_mutex_unlock(rmt_diag_odx_mtx)
extern pthread_mutex_t rdiag_odx_sendf_mtx;
// #define RDIAG_SENDF_LOCK() ql_rtos_mutex_lock(rdiag_odx_sendf_mtx, QL_WAIT_FOREVER)
// #define RDIAG_SENDF_UNLOCK() ql_rtos_mutex_unlock(rdiag_odx_sendf_mtx)
#endif

gl20_prot_t *gl20_get_prot_ptr(void);
gl20_t *gl20_get_gl20(void);

uint16_t gl20_get_packid(void );
int gl20_Mqtt_Publish(  char *topic, const void *payload,  unsigned short payload_length, unsigned char qos,uint16_t packid);
int rem_diag_pb_parseMessage(const char* buf, uint16_t buf_len,gl20_t *gl20);
int gl20_pb_parseMessage(const char* buf, uint16_t buf_len,gl20_t *gl20);
int gl20_qcom_put_queue(uint8_t fid,uint32_t msgid,
    uint8_t* msg,uint8_t size,uint8_t seq);
int gl20_do_data_report(gl20_t *gl20);
extern int gl20_notification_report(gl20_t *gl20);
extern void gl20_data_notification_timeout_pack(void);
extern void gl20_data_notification_ack_pack(void);
extern int gl20_xpc_send_msg(MPU_CMD_TYPE_ENUM cmd_type, uint8_t *data, unsigned size);
extern uint32_t  gl20_get_Lowvol_threshold(void);
extern uint32_t  gl20_get_intechargvol_threshold(void);
extern  void gl20_reset(gl20_t *gl20);
extern uint8_t gl20_set_linktype(uint8_t type);
extern uint8_t gl20_get_linktype(void);
extern int get_factory_mode(void);
extern void gl20_check_delet_file(void);
extern void gl20_veh_inspection_setlen(void);
extern uint8_t gl20_get_emmcst(void);
extern uint64_t gl20_get_sms_wakeup_time(void);
extern void gl20_clear_sms_wakeup_time(void);
void gl20_set_can_st(unsigned st);
extern int gl20_terminal_powerst_check(gl20_t *_gl20,uint8_t _powerst);
extern int gl20_powerst_report(gl20_t *gl20);
extern uint8_t  get_gl20_powerst(void);

#endif
