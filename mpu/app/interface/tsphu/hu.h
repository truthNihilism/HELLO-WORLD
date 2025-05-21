#ifndef __HU_H__
#define __HU_H__
#include "../support/protocol_038.h"
#include "list.h"
#include "tsphu_api.h"
#include "timer.h"
#include "at_api.h"
#include "audio.h"

//错误响应原因代码
#define HU_ERR_CHECKSUM         0x01			//: Checksum 校验错(发送方收到此响应后，可根据指令的重要程度重新发送最后一次发送的指令)
#define HU_ERR_UNKNOWN          0x02			//命令字无法识别（超出命令集范围）
#define HU_ERR_DENIED           0x03			//当前状态不能执行该指令
#define HU_ERR_TIMEOUT          0x04            //重发超时
#define HU_ERR_RESET            0x05

//hu命令类型
#define HU_CMD_TYPE_NONE        0
#define HU_CMD_TYPE_PERIOD      1				//周期上报
#define HU_CMD_TYPE_NEEDACK     2				//需要应答
#define HU_CMD_TYPE_RANDOM      3
#define HU_CMD_TYPE__CONDITION_PERIOD      4

#define HU_CMD_ACKERROR         0x01			//错误响应

#define HU_MAX_RETRY       			3
#define HU_ACK_TIMEOUT   			150
#define HU__INTERACTION_TIMEOUT  	500



#define HU_CMD_STATION_INFO     			0x10	

#define HU_CMD_NOTICE_DOCALL 	    		0x20			//hu通知t-box拨打、挂断,接通各类call
#define HU_CMD_CALL_STATUS_INQUIRE  	    0x21			//hu向t-box主动发送通话状态查询报文
#define HU_CMD_CALL_STATUS_FEEDBACK    		0x22			//tbox主动反馈通话状态
#define HU_CMD_HEART   						0x2a			//心跳
#define HU_CMD_DIALPAD_NUM  				0x2b			//拨号键盘数字项
#define HU_CMD_DIALPAD_SYMBOL   			0x2c			//拨号键盘符号项

#define HU_CMD_ACTIVE_STATUS_QUERY  		0x25			//tbox激活状态查询
#define HU_CMD_GPS_INFO   					0x26			//gps
#define HU_CMD_SWITCH_NOTICE   				0x27			//HU 开关机通知
#define HU_CMD_SIGNAL_LEVEL					0x28			//信号强度
#define HU_CMD_BASE_STATION_INFO			0x29			//当前基站信息
#define HU_CMD_INQUIRE_VIN                  0x2d            //查询当前VIN


#define HU_CMD_UPGRADE_REQUEST			    0x41
#define HU_CMD_UPGRADE_COMFIRM			    0x42
#define HU_CMD_USER_UPGRADE_COMFIRM			0x43
#define HU_CMD_UPGRADE_PROGRESS			    0x44
#define HU_CMD_UPGRADE_RESULT			    0x45
#define HU_CMD_ROLLBACK_RESULT			    0x46
#define HU_CMD_SILENT_UPGRADE			    0x47



//#define HU_CMD_SIGNAL_LEVEL     0x40
#define HU_CMD_XCALL            0x50
#define HU_CMD_HU_STATUS        0x51
#define HU_CMD_XCALL_CTL        0x52
#define HU_CMD_MUTE             0x53
#define HU_CMD_XCALL_QUERY      0x54
//#define HU_CMD_GPS_INFO         0x70
#define HU_CMD_UPG_STATUS       0x80
#define HU_CMD_TBOX_INFO        0x90			//HU查询t-box信息
#define HU_CMD_DATA_FLOW        0xa0
#define HU_CMD_NET_STATUS       0xb0

#define HU_CMD_FOTA_DLD_REQUEST     0x41		//下载请求
#define HU_CMD_FOTA_DLD_PROCESS     0x42		//下载进度
#define HU_CMD_FOTA_DLD_FINISH      0x43		//下载结果（OTA 升级）
#define HU_CMD_FOTA_DLD_CONFIRM     0x44		//下载授权
#define HU_CMD_FOTA_DLD_RESTART     0x46		//重新下载
#define HU_CMD_FOTA_UPD_REQUEST     0x47		//用户主动升级
#define HU_CMD_FOTA_UPD_PROCESS     0x49		//升级进度
#define HU_CMD_FOTA_UPD_FINISH      0x4A		//升级结果
#define HU_CMD_FOTA_UPD_WARN        0x4B		//升级提醒
#define HU_CMD_FOTA_ROLLUPD_FINISH  0x4C		//回滚结果


pthread_mutex_t hu_datmtx;

#define DAT_LOCK()          pthread_mutex_lock(&hu_datmtx)
#define DAT_UNLOCK()        pthread_mutex_unlock(&hu_datmtx)

#define RECREATE_INTERVAL                   5000

//HU TIMER
typedef enum
{
    TIMER_HU_RECREATE    =  MPU_MID_TIMER,
} enum_hu_timer;


enum
{
    EVENT_IDLE,
    EVENT_GETDATA,
    EVENT_SENDDATA,
    EVENT_CALLINCOMING,
    EVENT_NOTICE_INCOMING,
    EVENT_RECEIVE,
    EVENT_RESPONSE,
    EVENT_CRASH,
    EVENT_ECALL,
    EVENT_ICALL,
    EVENT_SOSCALL,
    EVENT_BACKRTM,
    EVENT_BACKDELAY,
    EVENT_FREENODE,
};

typedef enum
{
	HU_CHECKSUM_ERR = 0x1,		//checksum校验失败
    HU_CMD_ERR,					//命令字无法识别
    HU_STATUS_ERR,				//当前状态不能执行该指令
} hu_socket_errno;


#define HU_MAX_SEND_LEN         512
#define HU_MAX_CMD_NUM          64

#define MAX_HU_NUM               1

#if FOTON_FIRMWARE_INTB
#define HU_SERVER_PORT         2888
#elif FOTON_FIRMWARE_AMT
#define HU_SERVER_PORT         28888
#endif

#define HU_DATA_LEN            200//2048
#define HU_GPS_SNED_DATA_LEN    8192//2048 6KB

#define HU_CHECK_INTERVAL 1000

typedef union
{
    uint8_t raw[HU_MAX_SEND_LEN];
    struct
    {
        uint8_t dle;		//0Dh	header
        uint8_t som;		//05h   header
        uint8_t dom;		//46h: T-BOX 发出到 HU     2Ah: HU 发出到 T-BOX
        uint8_t cmd;        //指令字（值）
        uint8_t len_m;		//数据长度（0 – 65535） 高8位
        uint8_t len;		//数据长度（0 – 65535） 低8位
        uint8_t dat[HU_DATA_LEN];//数据
        uint8_t rsv1[3];
    };

    struct
    {
        uint8_t  rsv2[3];
        uint8_t  cshead[0];
    };
} hu_pack_t;

typedef struct
{
    uint8_t  data[HU_DATA_LEN];			//body
    int len;
    uint8_t cmd;		
    int evt;
    int dir; 		//01 上行,00 下行			
    int ack;		//ack=1需要车机的响应
    int denyack;
	uint64_t time;		//ack响应时间
	uint8_t trys;
    list_t *list;
    list_t  link;
} hu_data_t;		

typedef union//use GPS data send
{
    uint8_t raw[HU_GPS_SNED_DATA_LEN];
    struct
    {
        uint8_t dle;		//0Dh	header
        uint8_t som;		//05h   header
        uint8_t dom;		//46h: T-BOX 发出�?HU     2Ah: HU 发出�?T-BOX
        uint8_t cmd;        //指令字（值）
        uint8_t len_m;		//数据长度�? �?65535�?�?�?
        uint8_t len;		//数据长度�? �?65535�?�?�?
        uint8_t dat[HU_GPS_SNED_DATA_LEN];//数据
        uint8_t rsv1[3];
    };

    struct
    {
        uint8_t  rsv2[3];
        uint8_t  cshead[0];
    };
} hu_pack_GPS_t;


typedef struct//use GPS data send
{
    uint8_t  data[HU_GPS_SNED_DATA_LEN];//body
    int len;
    uint8_t cmd;		
    int evt;
    int dir; 		//01 up 00 down
    int ack;		//ack=1 need HU response
    int denyack;
	uint64_t time;		//ack响应时间
	uint8_t trys;
    list_t *list;
    list_t  link;
} hu_data_GPS_t;


typedef struct
{
    int socket;
    int network;
//    hu_cmd_t *wait;         // t-box发送给hu的需要应答的报文 
    uint64_t hbtime;

	/*接收到的数据包*/
	hu_pack_t rpak;
	uint8_t *rpos;	//rpack数据包的指针
    int glen;		//每次recv的长度
    int need;
    int stat;	//case 步骤
    int rlen;	//获取数据的总长度
	
} hu_stat_t;



typedef struct
{
	int cmd;			
    int dir;			//01 上行hu->tbox     ,00 下行tbox->hu
    int ack;			//ack=1 代表t-box主动发过去的报文需要应答                      单指车机的响应 ,t-box的响应值为0
    int did[12];
    int rdid[8];
	int uptype;			//报文上行类型 ，hu->tbox
	int dwtype;			//报文下行类型 ，tbox->hu
	uint32_t period;	//周期上报时间
	uint64_t sendtm;   //指令发送时间
    int (*msg_proc)(int evt, int evt_id,hu_pack_t *pack,void *para,int *fp);
} hu_subfunc_t;



typedef enum
{
	node_insert_before,
    node_insert_after,
} hu_list_insert_dir;






typedef struct
{
    int  cmd;
    int  uptype;		//tbox->hu
    int  dwtype;		//hu->t-box
    int  (*send_proc)(hu_pack_t *pack);				//如果hu发过来的消息需要应答就处理
    int  (*recv_proc)(hu_pack_t *pack);				//处理hu发过来的信息
    void (*done_proc)(int error);
    uint32_t period;
    uint32_t timeout;								//响应超时时间
    uint64_t sendtm;    
} hu_cmd_t;

typedef struct
{
    int callevt;									//呼叫事件		
    union
    {
        char callnum[32];
        int  callsta;
    };
} hu_xcall_t;

extern int hu_xcall_init(int phase);

extern void hu_xcall_event_proc(hu_xcall_t *call);
extern int hu_xcall_start(int type);
extern int hu_xcall_hangup(void);

extern int hu_common_init(int phase);
extern int hu_register_cmd(hu_cmd_t *cmd);
extern int hu_fota_init(int phase);

extern void hu_xcall_trigger();
extern void hu_xcall_handle(unsigned int type);

#define CALL_ERR_DENIED         1
#define CALL_ERR_ONLINE         2
#define CALL_ERR_OFFLINE        3        


#define CALL_EVENT_CALLIN       1			//呼入
#define CALL_EVENT_CALLFAIL     2			//呼叫失败
#define CALL_EVENT_ONLINE       3			//呼叫成功
#define CALL_EVENT_HUNGUP       4			//挂断

static inline int at_make_call(char *num)
{
	//每次打电话之前都重新配置一下音频配置寄存器
	audio_close();
	audio_open();

	makecall(num);
    return 0;
}

static inline int at_vts_call(char* dialpadnum)
{
    vtscall(dialpadnum);
    return 0;
}


static inline int at_hang_call(void)
{
    disconnectcall();
    return 0;
}


static inline int at_answer_call(void)
{
	answercall();
	return 0;
}

static inline int at_divert_call(void)
{
	divertcall();
	return 0;
}


extern hu_subfunc_t hu_func_tbl[HU_MAX_CMD_NUM];


extern list_t     hu_free_lst;
extern list_t     hu_realtm_lst;
extern list_t     hu_delay_lst;
extern list_t     hu_trans_lst;
extern list_t     hu_recv_lst;

extern hu_stat_t gps_state; 
extern int gps_fd; 



extern void hu_data_init_list(void);
extern hu_subfunc_t* hu_find_function(int cmd);

extern int hu_data_init(INIT_PHASE phase);
extern int hu_fota_init(INIT_PHASE phase);
extern int hu_get_event_id(void);
extern void hu_data_ack_pack(list_t *node);
extern void hu_data_put_back(hu_data_t *pack);
extern void hu_data_put_send(hu_data_t *pack);
extern void hu_data_wait_back(hu_data_t *pack);
extern void hu_data_put_free(hu_data_t *rpt);
extern hu_data_t *hu_data_get_first_pack(list_t * list);
extern hu_data_t *hu_data_get_send_pack(void);
extern hu_data_t *hu_data_get_last_pack(list_t * list);
extern hu_data_t *hu_get_unuse_node(list_t *list,hu_list_insert_dir dir);
extern void hu_print_node_cnt(void);
extern int hu_register_func(hu_subfunc_t *func);
extern void hu_xcall_handle_msg_from_tsp(unsigned int type);
extern void hu_xcall_handle_callstart_from_tsp(unsigned int type);
//extern void hu_ota_handle_msg_from_tsp(unsigned int type,unsigned int ecu_no);
extern int hu_do_send(hu_stat_t *state, hu_pack_t *pack,hu_data_t *rpt);
extern void hu_reset(hu_stat_t *state);
extern int hu_do_GPS_send(hu_stat_t *state, hu_pack_GPS_t *pack);


#endif
