#ifndef __FOTON_H__
#define __FOTON_H__

#include "mid_def.h"
#include "list_038.h"
#include "init_038.h"
#include "../support/protocol_038.h"
#include <time.h>
#include <pthread.h>
#include "can_api.h"

#define FORBIT_CLR	0
#define FORBIT_SET	1

typedef enum
{
    FT_FORBIT_SLEEP_ENUM_CAN = 0,
    FT_FORBIT_SLEEP_ENUM_DATA_PERRIOD,
    FT_FORBIT_SLEEP_ENUM_NM,
    FT_FORBIT_SLEEP_ENUM_GPS_STATUS,
    FT_FORBIT_SLEEP_ENUM_ON_USB,
    FT_FORBIT_SLEEP_ENUM_CHARGE_STATUS,
    FT_FORBIT_SLEEP_ENUM_SMS_LOGOUT,
    FT_FORBIT_SLEEP_ENUM_SHELL_MESSAGE,
    FT_FORBIT_SLEEP_ENUM_SMS_WAKE,
    FT_FORBIT_SLEEP_ENUM_LCCTRL_BATTHEAT,
    FT_FORBIT_SLEEP_ENUM_MAX
} FT_FORBIT_SLEEP_ENUM;

#define FT_FORBIT_SLEEP_TIMEOUT_CAN				    5
#define FT_FORBIT_SLEEP_TIMEOUT_DATA_PERRIOD		10
#define FT_FORBIT_SLEEP_TIMEOUT_NM       		    10
#define FT_FORBIT_SLEEP_TIMEOUT_GPS_STATUS		    10
#define FT_FORBIT_SLEEP_TIMEOUT_ON_USB			    10
#define FT_FORBIT_SLEEP_TIMEOUT_CHARGE_STATUS	    10
#define FT_FORBIT_SLEEP_TIMEOUT_SMS_LOGOUT	        10
#define FT_FORBIT_SLEEP_TIMEOUT_SHELL_MESSAGE	    10
#define FT_FORBIT_SLEEP_TIMEOUT_SMS_WAKE			10
#define FT_FORBIT_SLEEP_TIMEOUT_LCCTRL_BATTHEAT     10

typedef enum
{
    FT_MSG_SOCKET = MPU_MID_FOTON,
    FT_MSG_CANON,
    FT_MSG_CANOFF,
    FT_MSG_TIMER,
    FT_MSG_SUSPEND,
    FT_MSG_RESUME,
    FT_MSG_ERRON,
    FT_MSG_ERROFF,
    FT_MSG_CONFIG,
    FT_MSG_NETWORK,
    FT_MSG_STATUS,
    FT_MSG_FTP,
    FT_CAN_SAMPLE_TASK0,
    FT_CAN_SAMPLE_TASK1,
    FT_CAN_SAMPLE_TASK2,
    FT_MESSAGE_WAKEUP,
    FT_MESSAGE_TSP_SHELL,
    FT_SELF_CHECK_TIMEOUT,
    FT_POWERON_DIAG_SEND,
    FT_MSG_CTRL_RANDOM_TIMEOUT,
    FT_MSG_LCCTRL_SEND_ID_TSP,
    FT_MSG_LCCTRL_SEND_TSP_ID,
    FT_MSG_DOORLOCK_REP_TICK,
    FT_MSG_XML,
	FT_REMOTE_DIAG_MSG_RECV,
    FT_REMOTE_DIAG_MSG_SEND,
    FT_MSG_LCCTRL_NEW_RESULT, 
    FT_MSG_LCCTRL_BATTHEAT_RESULT,
    FT_MSG_LCCTRL_COLD_RESULT, 
    FT_MSG_LCCTRL_CHARGE_KEEPWARM_RESULT,     //充电保温结果
    AT_MSG_WAKETIMER_RESET,                   //收到mcu端信息重置唤醒实车
    FT_MSG_TIRE_PRESS_IMMLY_REPORT,
    FT_MSG_J1939_FLT,
} FT_MSG_TYPE;

typedef enum
{
    FT_UPG_UNKNOW = 0,
    FT_UPG_PKG,
    FT_UPG_FW,
} FT_UPG_TYPE;

typedef enum
{
    FT_VIN      = 0x80,
    FT_TID      = 0x81,
    FT_SIM      = 0x82,
    FT_DTN      = 0x83,
    FT_ST       = 0x84,
    FT_DEV_TYPE = 0x85, 
    FT_DEV_SN   = 0x86,
    FT_TYPE     = 0x87,
    FT_FN       = 0x88,
    FT_ICCID    = 0x89,
    FT_PORT     = 0x8A,     //福田平台端口号序号
    GB1_TSP_STS     = 0x8B,
    GB1_TSP_URLLEN  = 0x8C,
    GB1_TSP_URL     = 0x8D,
    GB1_PORT        = 0x8E,
    GB2_TSP_STS     = 0x90,
    GB2_TSP_URLLEN  = 0x91,
    GB2_TSP_URL     = 0x92,
    GB2_PORT        = 0x93,
    GB3_TSP_STS     = 0x94,
    GB3_TSP_URLLEN  = 0x95,
    GB3_TSP_URL     = 0x96,
    GB3_PORT        = 0x97,
    FT_NUM,
    //以下是终端参数查询扩展协议
    // FT_SW_VER   = 0x90,
    // FT_HW_VER   = 0x91,
    // FT_DBC_PATH = 0x92,
    // FT_SN       = 0x93,
    // FT_PRO_MODE = 0x94,
    // FT_POWER    = 0x95,
    // FT_CELL_CNT = 0x96,
    // FT_TEMP_CNT = 0x97,
    FT_INNUFUNC = 0x98,
    FT_AUTOREG  = 0x99,
    FT_HEART    = 0x9a,
    FT_REG_RELY = 0x9b,
    FT_SEC_LINK_F = 0x9c,
    FT_SEC_LINK = 0x9d,   
    FT_VEHICLE_TYPE = 0x9e,   
    FT_EXTENT_NUM,
} FT_REGISTER;

typedef struct
{
    uint8_t  data[1024];
    uint32_t len;
    uint32_t seq;
    uint32_t type;
    list_t *list;
    list_t  link;
} ft_pack_t;

typedef enum
{
    FT_CAN_SAMPLE_INVALID = 0,
    FT_CAN_SAMPLE_MULTI_ID,
    FT_CAN_SAMPLE_ALL_ID,
}FT_CAN_SAMPLE_TYPE;

typedef enum
{
    WRITE_DATA_EMMC_NOTHING,
    WRITE_DATA_EMMC_NONE_FINISH,
    WRITE_DATA_EMMC_FINISH,
    WRITE_DATA_EMMC_FINISH_AND_SEND,
}WRITE_DATA_EMMC_STATUS;

typedef enum
{
    FT_CAN_FREE = 0,
    FT_CAN1,
    FT_CAN2,
    FT_CAN3,
    FT_CAN4,
}FT_CAN_DATA_CHANNEL;

typedef enum 
{
    CAN_SAMPLE_INVALID = 0,
    CAN_SAMPLE_CAN1,
	CAN_SAMPLE_CAN2,
	CAN_SAMPLE_CAN2CAN1,
	CAN_SAMPLE_CAN3,
	CAN_SAMPLE_CAN3CAN1,
	CAN_SAMPLE_CAN3CAN2,
	CAN_SAMPLE_CAN3CAN2CAN1,
	CAN_SAMPLE_CAN4,
	CAN_SAMPLE_CAN4CAN1,
	CAN_SAMPLE_CAN4CAN2,
	CAN_SAMPLE_CAN4CAN2CAN1,
	CAN_SAMPLE_CAN4CAN3,
	CAN_SAMPLE_CAN4CAN3CAN1,
	CAN_SAMPLE_CAN4CAN3CAN2,
	CAN_SAMPLE_CAN4CAN3CAN2CAN1,
} CAN_SAMPLE_CHANNEL;

typedef enum
{
	STANDARD_FRAME = 0,
	EXTENDED_FRAME,
}FRAME_TYPE;
		
#define FT_SET_CAN_SAMPLE_ID_NUM 10
#define CAN_BUF_MAX    10000
#define CAN_TASK_NUM   3
#define CAN_SAMPLE_NUM_IN_PACK   800
#define CAN_SAMPLE_TIME 5*60*1000
#define FT_RPTTYPE_CAN_SAMPLE 0x0D

typedef struct
{
    uint8_t can_start_time[6];
    FT_CAN_SAMPLE_TYPE can_sample_type;
    union
    {
        unsigned char sample_channel;
        struct
        {
            unsigned char can1_sample_enable : 1;
            unsigned char can2_sample_enable : 1;
            unsigned char can3_sample_enable : 1;
            unsigned char can4_sample_enable : 1;
            unsigned char reserved : 4;
        };
    };
    uint8_t can_sample_id_num;
    uint32_t can_sample_id[FT_SET_CAN_SAMPLE_ID_NUM];
    union
    {
        uint8_t can_sample_count_each_id;
        uint8_t can_sample_total_time;
    };
}__attribute__ ((packed)) ft_can_sample_para_set_t;

typedef struct
{
    uint32_t id;
    uint8_t total_count;
    uint8_t recv_count;
} __attribute__ ((packed)) can_sample_id_count_t;

typedef struct
{
    unsigned int id;
//	FT_CAN_DATA_CHANNEL can_data_channel;
	unsigned char data[8];
}__attribute__ ((packed))CAN_RX_STR;

typedef struct
{
	int head;
    int tail;
    CAN_RX_STR can_info[CAN_BUF_MAX];
}__attribute__ ((packed))CAN_RX_QUEUE, *P_CAN_RX_QUEUE;

typedef struct 
{
    FT_CAN_SAMPLE_TYPE can_sample_type;
    CAN_SAMPLE_CHANNEL can_sample_channel;
    uint8_t can_start_time[6];
	timer_t timeout_fd;
    unsigned short timer_name;
	uint8_t id_num;
    can_sample_id_count_t can_sample_id_count[FT_SET_CAN_SAMPLE_ID_NUM];
	uint8_t total_time;
	struct timeval tv_now;
	uint8_t send_flag;
    uint8_t first_send_flag;
    CAN_RX_QUEUE can_sample_queue;
//    CAN_RX_QUEUE can_sample_tmp_queue;
    uint8_t can_sample_all_flag;
    char file_name[100];
    uint32_t w_index;
    uint32_t r_index;
    char file_name_header[6];
} __attribute__ ((packed)) can_task_sample_t;

//extern pthread_mutex_t can_queue_mutex, can_sample_mutex, can_queue_tmp_mutex;
extern pthread_mutex_t can_queue_mutex1,can_sample_mutex1,can_queue_tmp_mutex1;
extern pthread_mutex_t can_queue_mutex2,can_sample_mutex2,can_queue_tmp_mutex2;
extern pthread_mutex_t can_queue_mutex3,can_sample_mutex3,can_queue_tmp_mutex3;
extern pthread_mutex_t cb_foton_mutex1,cb_foton_mutex2,cb_foton_mutex3;
extern can_task_sample_t can_sample_task[CAN_TASK_NUM];
extern CAN_RX_QUEUE can_sample_all_tmp_buf[3];
extern pthread_mutex_t can_sample_task0_write_emmc_and_send_mutex,can_sample_task1_write_emmc_and_send_mutex,can_sample_task2_write_emmc_and_send_mutex;
extern svr_addr_t ft_addr;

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
typedef struct
{
    int online;
    int wait;
    int socket;
    int retry;
    uint64_t waittime;
    uint8_t rcvbuf[1024];
    int rcvlen;
    int rcvstep;
    int datalen;
    int login;
	int regist;
    int allowlogout;
    int suspend;
    int caltime;
    int cantime;
    int can;
    int network;
    int errtrig;
    int ftptrans;
    int upgtype;
    uint64_t ftpuptime;
	uint64_t ftbigdatatime;
    uint64_t ft_aebs_dwarn_time;
	uint8_t can2_flag;
	unsigned long long heartintv;
    gl20_prot_t prot;
} ft_stat_t;
typedef struct
{
    uint8_t  data[10240];
    uint32_t len;
    uint32_t seq;
    uint32_t type;			//命令标志
    list_t *list;
    list_t  link;
} ft_bigdata_pack_t;
typedef struct
{
    uint8_t  data[1024];
    uint32_t len;
    int     cust_msgid;       
    uint32_t seq;
    uint32_t type;	
    int ack;
    int dir;           
    uint64_t time;		
    uint8_t trys;
    int flowid; 
    list_t *list;
    list_t  link;
} ft_aebs_dwarn_pack_t;

typedef struct
{
    uint8_t  data[1024];
    uint32_t len;
    int      cust_msgid;       
    uint32_t seq;
    uint32_t type;	
    int ack;
    int dir;           
    uint64_t time;		
    uint8_t trys;
    int flowid; 
    list_t *list;
    list_t  link;
} ft_dm1_pack_t;

//used to configuration word resolution//配置字格式化读取
#define FT_PTF_CONFIG_WORD_LENGTH       80

#ifdef FUNC_CAR_38
typedef struct
{
    union
    {
        unsigned char data[FT_PTF_CONFIG_WORD_LENGTH];
        struct
        {
            //byte 0
            unsigned char FCW               : 1 ;//前车碰撞预警
            unsigned char LDW               : 1 ;//车道偏离报警
            unsigned char AEB               : 1 ;//自动紧急制动
            unsigned char LKA               : 1 ;//车道保持
            unsigned char ACC               : 1 ;//自适应巡航
            unsigned char SLIF              : 1 ;//限速提醒
            unsigned char SLI               : 1 ;//车速交通标志识别
            unsigned char IHBC              : 1 ;//智能远光灯

            //byte 1
            unsigned char PWC               : 1 ;//行人碰撞预警
            unsigned char ADDW              : 1 ;//ADDW
            unsigned char LCA               : 1 ;//并线辅助
            unsigned char SDA               : 1 ;//安全距离报警
            unsigned char DVR               : 1 ;//DVR
            unsigned char DMS               : 1 ;//驾驶员疲劳监测
            unsigned char AVM               : 1 ;//360环视
            unsigned char BSD               : 1 ;//盲点监测

            //byte 2
            unsigned char BCM_type          : 1 ;//BCM类型
            unsigned char TCU               : 1 ;//变速器控制单元
            unsigned char bras_sys_type     : 1 ;//制动系统类型
            unsigned char bra_sys_vender    : 2 ;//制动系统厂家
            unsigned char ESC               : 1 ;//电子稳定控制
            unsigned char ISA               : 1 ;//ISA
            unsigned char EPB               : 1 ;//EPB

            //byte 3
            unsigned char reserved_3        : 1 ;//Reserved
            unsigned char EAS               : 1 ;//ECAS
            unsigned char EHB               : 1 ;//EHB
            unsigned char av_enter          : 2 ;//影音娱乐
            unsigned char MOIS              : 1 ;//MOIS
            unsigned char BSIS              : 1 ;//BSIS
            unsigned char DDAW              : 1 ;//DDAW

            //byte 4
            unsigned char Anti_Pinch        : 2 ;//车窗防夹
            unsigned char auto_lamp         : 1 ;//自动大灯
            unsigned char auto_windscreen   : 1 ;//自动雨刮
            unsigned char PEPS              : 2 ;//PEPS
            unsigned char reserved_4        : 1 ;//reserved
            unsigned char corn_lamp         : 1 ;//转弯灯

            //byte 5
            unsigned char daytime_lamp      : 1 ;//昼行灯
            unsigned char reserved_5_2      : 1 ;//reserved
            unsigned char eng_anti          : 1 ;//发动机防盗
            unsigned char bak_radar         : 2 ;//倒车雷达
            unsigned char reserved_5_1      : 1 ;//reserved

            //byte 6
            unsigned char front_fog_lamp    : 1 ;//前雾灯
            unsigned char defst_rear_mirror : 1 ;//后视镜除霜
            unsigned char bluetooth_key     : 1 ;//蓝牙钥匙6-2
            unsigned char rear_com_lamp     : 1 ;//后组合灯
            unsigned char front_turn_lamp   : 1 ;//前转向灯
            unsigned char reserved_6_1      : 3 ;//reserved

            //byte 7
            unsigned char gateway           : 2 ;//网关
            unsigned char r_l_rudder        : 1 ;//左右舵
            unsigned char auto_speech       : 1 ;//语音识别
            unsigned char navigation        : 1 ;//导航
            unsigned char reserved_7_1      : 3 ;//reserved

            //byte 8
            unsigned char reserved_8;

            //byte 9
            unsigned char logo_lamp         : 2 ;//logo 灯
            unsigned char TPMS              : 2 ;//左右舵
            unsigned char ARS               : 1 ;//ARS
            unsigned char remote_cool       : 1 ;//远程打冷
            unsigned char battery_preheat   : 1 ;//远程电池预热
            unsigned char battery_recharge  : 1 ;//低压蓄电池智能补电

            //byte 10
            unsigned char reserved_10       : 6 ;//reserved
            unsigned char lamp_form         : 1 ;//前转向灯和昼行灯形式
            unsigned char EHP               : 1 ;//EHP电动液压泵助力

            //byte 11
            unsigned char dyna_type         : 3 ;//动力类型
            unsigned char reserved_11       : 1 ;//reserved
            unsigned char charge_keepwarm   : 1 ;//充电保温11-4
            unsigned char timing_preheat    : 1 ;//定时加热11-5
            unsigned char tbox              : 2 ;//tbox

            //byte 12
            unsigned char wheel_type;           //轮胎型号

            //byte 13
            unsigned char reserved_13;

            //byte 14
            unsigned char reserved_14;

            //byte 15
            unsigned char reserved_15;

            //byte 16
            unsigned char reserved_16;

            //byte 17
            unsigned char veh_brand         : 5 ;//车辆品牌
            unsigned char PTO_type          : 3 ;//PTO类型

            //byte 18
            unsigned char container_width   : 5 ;//货箱内部宽度
            unsigned char reserved_18       : 3 ;//reserved

            //byte 19
            unsigned char cab_form          : 5 ;//驾驶室型式
            unsigned char reserved_19       : 3 ;//reserved

            //byte 20
            unsigned char country;              //国家/地区

            //byte 21
            unsigned char cartype_plat;         //车型平台

            //byte 22
            unsigned char copliot_safe      : 1 ;//副驾安全带预紧功能
            unsigned char driver_safe       : 1 ;//主驾安全带预紧功能
            unsigned char right_rfont_SRS   : 1 ;//右侧安全气囊
            unsigned char left_front_SRS    : 1 ;//左侧安全气囊
            unsigned char wheel_base        : 4 ;//轴距

            //byte 23
            unsigned char veh_use           : 6 ;//车辆用途
            unsigned char veh_type          : 2 ;//车辆类型
        }pt_M4L;
    };
}__attribute__ ((packed))platfrom_st;
#else //L5
#define FT_PTF_CONFIG_WORD_BT_BYTE_OFFSET   9
#define FT_PTF_CONFIG_WORD_BT_BITMASK       0X40    //bit6  蓝牙钥匙 [ 0x0：not configured 0x1：configured]
// 车窗（Byte9，Bit3-2）2位
#define WINDOW_BYTE_INDEX 9
#define WINDOW_MASK 0x0C  // 0b0000 1100 (bit3=8, bit2=4)

// 空调（Byte43，Bit4-2）3位
#define AC_BYTE_INDEX 43
#define AC_MASK 0x1C  // 0b0001 1100 (bit4=16, bit3=8, bit2=4)

// 远程打冷（Byte53，Bit7）
#define REMOTE_COOL_BYTE_INDEX 53
#define REMOTE_COOL_MASK 0x80  // 0b1000 0000

// 主驾座椅加热（Byte11，Bit0）
#define SEAT_HEAT_BYTE_INDEX 11
#define SEAT_HEAT_MASK 0x01  // 0b0000 0001

// 方向盘（Byte35，Bit4-3）2位
#define STEERING_BYTE_INDEX 35
#define STEERING_MASK 0x18  // 0b0001 1000 (bit4=16, bit3=8)

//V2G（Byte26，Bit4）的定义
#define V2G_BYTE_INDEX 26
#define V2G_MASK 0x10  // 0b00010000
#endif

extern int ft_platform_init();

extern list_t     ft_aebs_dwarn_free_lst;
extern list_t     ft_aebs_dwarn_realtm_lst;
extern list_t     ft_aebs_dwarn_delay_lst;
extern list_t     ft_aebs_dwarn_trans_lst;
extern list_t     ft_aebs_dwarn_recv_lst;
extern void ft_aebs_dwarn_put_back(ft_aebs_dwarn_pack_t *rpt);
extern void ft_aebs_dwarn_put_send(ft_aebs_dwarn_pack_t *rpt);
extern void ft_aebs_dwarn_ack_pack(list_t *node);
extern void ft_aebs_dwarn_flush_sending(void);
extern void ft_aebs_dwarn_flush_realtm(void);
extern int ft_aebs_dwarn_init(INIT_PHASE phase);
extern ft_aebs_dwarn_pack_t *ft_aebs_dwarn_get_pack(void);
extern int ft_aebs_dwarn_nosending(void);
extern int ft_aebs_dwarn_cache_save_all(void);
extern void ft_aebs_dwarn_put_free(ft_aebs_dwarn_pack_t *rpt);
extern ft_aebs_dwarn_pack_t *ft_aebs_dwarn_get_first_pack(list_t * list);
extern int ft_handle_custcom_cmd(ft_stat_t *state, uint8_t *data, int len);
extern int ft_aebs_dwarn_trigger(int *);
extern int ft_aebs_dwarn_trigger_end();

extern int ft_handle_lock(ft_stat_t *state, uint8_t *data, int len);
extern int ft_handle_remotediag(ft_stat_t *state, uint8_t *data, int len);

typedef void * (*CAN_SAMPLE_FN)(ft_stat_t *state);
extern CAN_SAMPLE_FN can_sample_send[3];
extern pthread_mutex_t send_mutex;

extern void ft_data_put_back(ft_pack_t *rpt);
extern void ft_bigdata_put_back(ft_bigdata_pack_t *rpt);
extern void ft_data_put_send(ft_pack_t *rpt);
extern void ft_bigdata_put_send(ft_bigdata_pack_t *rpt);
extern void ft_data_ack_pack(void);
extern void ft_bigdata_ack_pack(void);
extern void ft_data_flush_sending(void);
extern void ft_bigdata_flush_sending(void);
extern void ft_data_flush_realtm(void);
extern void ft_bigdata_flush_realtm(void);
extern void ft_data_clear_report(void);
extern void ft_data_clear_error(void);
extern int ft_data_init(INIT_PHASE phase);
extern int ft_bigdata_init(INIT_PHASE phase);
extern ft_pack_t *ft_data_get_pack(void);
extern ft_bigdata_pack_t *ft_bigdata_get_pack(void);
extern void ft_data_emergence(int set);
extern int ft_data_nosending(void);
extern int ft_bigdata_nosending(void);
extern int ft_data_noreport(void);
extern void ft_data_set_intv(uint16_t intv);
extern int ft_data_get_intv(void);
extern void ft_data_set_pendflag(int flag);
extern int ft_cache_save_all(void);
extern int ft_bigdata_cache_save_all(void);
extern int ft_do_bigdata_collect(ft_stat_t *state);
extern int ft_do_sms(uint8_t *buf, int len);
extern int ft_send_sms(uint8_t *data , uint8_t len,uint8_t flag);
extern int insert_can_sample_task(ft_can_sample_para_set_t can_sample_para_set,uint8_t *task_num);
extern int delete_can_sample_task(uint8_t ret);
extern void can_sample_run(CAN_MSG *msg);
extern int ft_do_receive_test(uint8_t *rcvbuf);
extern int ft_shell_rcv_register(int argc, const char **argv);
extern void can_sample_clear_queue(P_CAN_RX_QUEUE q);
extern void can_sample_run(CAN_MSG *msg);
extern void can_sample_data_send(ft_stat_t *state);
extern int can_sample_creat_timer(void);
extern void can_sample_timeout(unsigned int msgid);
extern void all_can_sample_st(void);
extern uint32_t can_sample_data_save_multi(int total_pack_num, int pack_num, int can_data_len, uint8_t *buf, uint8_t task_num);
extern int can_sample_queue_get_len(P_CAN_RX_QUEUE q, uint8_t i);
extern int can_sample_st(void);
extern int can_sample_send_st(void);
extern int curl_timestamp_ultoa(unsigned long value, char *string, int radix);
extern void can_sample_tmp_clear_queue(P_CAN_RX_QUEUE q);
extern uint32_t can_sample_data_save_all(int total_pack_num, int pack_num, int can_data_len, int *file_pack_num, int *file_pack_remain, uint8_t *buf, uint8_t task_num);
extern void can_sample_lock(uint8_t i);
extern void can_sample_unlock(uint8_t i);
extern void can_queue_lock(uint8_t i);
extern void can_queue_unlock(uint8_t i);
extern void can_queue_tmp_lock(uint8_t i);
extern void can_queue_tmp_unlock(uint8_t i);
extern void cb_foton_lock(uint8_t i);
extern void cb_foton_unlock(uint8_t i);
extern int can_sample_try_lock(uint8_t i);
extern void *can_sample_send_task0(ft_stat_t *state);
extern void *can_sample_send_task1(ft_stat_t *state);
extern void *can_sample_send_task2(ft_stat_t *state);
extern void can_sample_data_pack(uint8_t i, int pack_num, int file_pack_num, int file_pack_remain,int can_data_len,ft_stat_t *state);
extern int can_sample_pack_head(int type, int dir, uint8_t *buf);
extern int can_sample_checksum(uint8_t *data, int len);
extern void ft_reset(ft_stat_t *state);
extern void set_task_write_emmc_and_send_status(uint8_t task_num,WRITE_DATA_EMMC_STATUS ret);
extern WRITE_DATA_EMMC_STATUS get_task_write_emmc_and_send_status(uint8_t task_num);
extern void ft_emergency_unlock_main(ft_stat_t *state);
extern void ft_remotediag_handle_main();
extern void ft_remotediag_report(ft_stat_t *state);
extern int ft_get_extend_flowid(void);
extern int poweron_uds_serv_19h2(int port,int ecu_pid,int ecu_rid,unsigned char *subfun,char *response_data,int *response_len);
extern int remotediag_get_uds_code();
extern unsigned char remotediag_get_rsp_sid();
extern int ft_poweron_diag_ready_check();
extern int ft_set_battcode(CAN_MSG *msg);

extern void ft_set_odo_flag(int value);
extern int ft_get_odo_flag();
extern void ft_set_odo_back_value(unsigned int value);
extern unsigned int ft_get_odo_back_value();
extern void ft_odo_save();

extern int ft_checksum(uint8_t *data, int len);
int ft_pack_head(int type, int dir, uint8_t *buf);

extern int ft_self_check_wakesrc_report_det();
extern int ft_dm1_cache_save_all(void);
extern int ft_get_logint_st();
int ft_config_ioTSecuSrv(void);
extern gl20_prot_t *gl20_get_prot_ptr(void);
uint64_t ft_get_cantag_uptime_by_mcu(void);

extern ft_stat_t* get_ft_state_st();
#endif
