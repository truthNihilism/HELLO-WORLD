#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>	
#include <pthread.h>
#include <sys/time.h>
#include <limits.h>        /* for CHAR_BIT */
#include "com_app_def.h"
#include "init.h"
#include "log.h"
#include "list.h"
#include "can_api.h"
#include "gps_api.h"
#include "foton.h"
#include "foton_api.h"
#include "cfg_api.h"
#include "udef_cfg_api.h"
#include "shell_api.h"
#include "timer.h"
#include "../support/protocol_038.h"
#include "dev_rw.h"
#include "dir.h"
#include "diag.h"
#include "rds.h"
#include "dev_api.h"
#include "foton_data.h"
#include "../pki/pki.h"
#include "foton_spe_event.h"
#ifdef FUNC_CAR_38
#include "../fota/fota.h"
#endif
#include "fota_prot.h"
#include "dev.h"
#include "bcd.h"
#include "internal_signals.h"
#include "poweron_ecu_diag.h"
#include "../lcctrl/lcctrl_req.h"
#include "inst_se.h"

extern ft_info_t *ft_inf;

#define FT_RPTTYPE_AEBS_DWARN           0x0E
#define FT_RPTTYPE_AEBS_DWARN_DELAY     0x0E

#define FT_MAX_AEBS_DWARN_NODE          500
#define FT_AEBS_DWARN_TMOUT             800  /*0.8s*/
#define FT_AEBS_DWARN_PACK_TMOUT        1500  /*1.5s*/

#define FT_AEBS_DWARN_VERSION           CUSTOM_EXTENSION_MAJOR_VER     //Э�����汾��
#define FT_AEBS_DWARN_MAJOR_REVERSION   CUSTOM_EXTENSION_MINOR_VER     //Э���޶��汾��

#define FT_AEBS_DWARN_CACHE_PATH        COM_SDCARD_DIR"/foton/"
#define FT_AEBS_DWARN_CACHE_SIZE        (1 << 16)
#define FT_AEBS_DWARN_CACHE_MASK        (FT_AEBS_DWARN_CACHE_SIZE - 1)
#define FT_AEBS_DWARN_CACHE_GRADE       6

#define FT_BITMAP_EXTRA_OFFSET          1

//#define FT_GEN_INFO_BITMAP_MAX          24   //bitmap length
#define FT_GEN_INFO_BITMAP_MAX          ((FT_GEN_INFO_BIT_NUM_TOTAL+7)/8)     //bitmap length  26*8=208
//#define FT_GEN_INFO_BIT_NUM_TOTAL       188  //protocol bitmap vaild number
#define FT_GEN_INFO_BIT_NUM_TOTAL       201  //protocol bitmap vaild number

#define FT_GEN_INFOR_SETBIT(bitmap,index)   \
            ((bitmap)[(index) / 8] |= (1U << ((index) % 8)))
#define FT_GEN_INFOR_SIGN_TIMECHECK(sign,time_max)  \
            ( sign && (!ft_infocollect_get_dbc_data_tm_diff(sign,time_max)))
#define FT_GEN_INFOR_U8_SIGNVALUE_GET(sign,Res,offset)         \
            ( (sign)?(uint8_t)((dbc_get_signal_curr_value(sign)+offset)*Res):0)
#define FT_GEN_INFOR_U16_SIGNVALUE_GET(sign,Res,offset)         \
            ( (sign)?Reverse16((uint16_t)((dbc_get_signal_curr_value(sign)+offset)*Res)):0)
#define FT_GEN_INFOR_U32_SIGNVALUE_GET(sign,Res,offset)         \
            ( (sign)?Reverse32((uint32_t)((dbc_get_signal_curr_value(sign)+offset)*Res)):0)
#define FT_GEN_INFOR_CPYINBUFF(buf,para,len)    do {\
            memcpy(buf + len , &para , sizeof(para));\
            len+=sizeof(para);\
    }while(0)

#define FT_GEN_INTO_OFFSET              0

#define FT_GEN_INFO_DATA_MIGRATION      ( 3 + FT_GEN_INFO_BITMAP_MAX)

static int ft_aebs_dwarn_index_r, ft_aebs_dwarn_index_w;
static int ft_aebs_index_get_flag = 0;

static ft_aebs_dwarn_pack_t  ft_aebs_dwarnmem[FT_MAX_AEBS_DWARN_NODE];
list_t     ft_aebs_dwarn_free_lst;
list_t     ft_aebs_dwarn_realtm_lst;	
list_t     ft_aebs_dwarn_delay_lst;	
list_t     ft_aebs_dwarn_trans_lst;	//�ȴ�ƽ̨Ӧ��ı���	


#define SET_TERMPARA			0x0401
#define QUERY_TERMPARA			0x0402
#define QUERY_SPECIAL_TERMPARA	0x0403
#define FT_INFOCOLLECT_TMOUT    1000 /*1s*/
#define STBIT(a,b)				(a |= (1<<b))
#define CLBIT(a,b)				(a &= ~(1<<b)) 

#define SWAP_SHORT(x)   ((((short)x) >> 8) | (((short)x) << 8))
#define GET_RAW(suffix) (ft_inf->aebs_dwarn[suffix] ? dbc_getsig(ft_inf->aebs_dwarn[suffix])->bus_val : 0)

typedef struct 
{
    uint8_t  block_id;          //数据块ID
    uint16_t bitmap_sig_bit;    //位图有效位
}__attribute__ ((packed))data_block_info_t;

typedef struct 
{
    uint8_t data_group_snum;
    uint8_t data_block_num;
    data_block_info_t data_block_info;
}__attribute__ ((packed))data_group_info_t;

typedef struct 
{
    uint16_t pkg_total_snum;
    uint16_t pkg_num;
    uint8_t data_group_total_num;
    data_group_info_t data_group_info; 
}__attribute__ ((packed))candata_collect_report_t;


extern ft_info_t *ft_inf;
extern uint16_t Reverse16(uint16_t value);
extern uint32_t Reverse32(uint32_t value);
extern int ft_pack_head(int type, int dir, uint8_t *buf);
extern int ft_checksum(uint8_t *data, int len);
extern unsigned int bigdata_adapted_cartype(void);
extern int szitrus_check_self_result(void);
extern int get_pki_enable();
extern int ft_aeb_confirm_wait(int cust_msgid, int flowid);

static pthread_mutex_t ft_aebs_dwarnmtx;

#define AEBS_DWARN_LOCK()          pthread_mutex_lock(&ft_aebs_dwarnmtx)
#define AEBS_DWARN_UNLOCK()        pthread_mutex_unlock(&ft_aebs_dwarnmtx)
	
int evt_report_enable = 0;      //�¼��ϱ�����

char srv_evt_enable = 0;

static uint64_t ft_aebs_flowid; /* the highest byte is used for DAY, the lowest three bytes are used for flow id */
static uint8_t  aebs_lastday;
static uint8_t  flowid_changed;

typedef enum
{
	node_insert_before,
    node_insert_after,
} ft_aebs_dwarn_list_insert_dir;


/* AEBS_DWARN_TIME structure */
typedef struct
{
    unsigned char     year;  /* year value - [0,4095] */
	unsigned char     mon;    /* month value - [1,12] */
	unsigned char     mday;   /* day of the month value - [1,31] */
	unsigned char     hour;   /* hour value - [0,23] */
	unsigned char     min;    /* minute value - [0,59] */
	unsigned char     sec;    /* second value - [0,59] */
} AEBS_DWARN_TIME;



#define BITMASK(b) (1 << ((b) % CHAR_BIT))
#define BITSLOT(b) ((b) / CHAR_BIT)
#define BITSET(a, b) ((a)[BITSLOT(b)] |= BITMASK(b))
#define BITCLEAR(a, b) ((a)[BITSLOT(b)] &= ~BITMASK(b))
#define BITTEST(a, b) ((a)[BITSLOT(b)] & BITMASK(b))
#define BITNSLOTS(nb) ((nb + CHAR_BIT - 1) / CHAR_BIT)


typedef struct
{
    uint8_t aebs_status         :4;
    uint8_t r_side_alarm        :2;
    uint8_t l_side_alarm        :2;
}__attribute__ ((packed))aebs_alarm_t;

typedef struct
{
    uint8_t ldw_status          :4;
    uint8_t reserve1            :4;
}__attribute__ ((packed))LDW_t;

typedef struct
{
    uint8_t aebs_enable_1          :2;
    uint8_t aebs_enable_2          :2;
    uint8_t reserve1               :4;
}__attribute__ ((packed))aebs_enable_t;

typedef struct
{
    uint8_t EBI_mode       :2;
    uint8_t XBR_prior      :2;
    uint8_t XBR_ctrl       :2;
    uint8_t reserve1       :2;
}__attribute__ ((packed))EBI_XBR_t;

typedef struct
{
    uint8_t aebs_cur_status         :4;
    uint8_t r_side_cur_alarm        :2;
    uint8_t l_side_cur_alarm        :2;
}__attribute__ ((packed))cur_aebs_alarm_t;

typedef struct
{
    uint8_t ldw_lamp            :2;
    uint8_t fcw_lamp            :2;
    uint8_t ldws_enable         :2;
    uint8_t reserve1            :2;
}__attribute__ ((packed))LDWFCW_t;

typedef struct
{
    uint8_t aebs_active_status        :2;
    uint8_t aebs_work_stutus        :2;
    uint8_t esp_st_1        :2;
    uint8_t esp_st_2        :2;
}__attribute__ ((packed))aebs_esp_t;

typedef struct
{
    uint8_t transmiss_reve_switch       :2;
    uint8_t XBR_st                      :2;
    uint8_t XBR_ctrl                    :4;
}__attribute__ ((packed))MISS_XBR_t;

typedef struct
{
    uint8_t foot_brake                    :2;
    uint8_t park_brake_lamp_1             :2;
    uint8_t park_brake_lamp_2             :2;
    uint8_t curse_exit_req_1              :2;
}__attribute__ ((packed))brake_curse_t;

typedef struct
{
    uint8_t curse_exit_req_2                :2;
    uint8_t trail_aebs_work_st             :2;
    uint8_t trail_aebs_connect_st             :2;
    uint8_t trail_connect_st                :2;
}__attribute__ ((packed))trail_st_t;

typedef struct
{
    uint8_t turn_lamp                :4;
    uint8_t danger_lamp             :2;
    uint8_t fan_lamp             :2;
}__attribute__ ((packed))lamp_st_t;

typedef struct
{
    uint8_t wrap_st                   :4;
    uint8_t resv_switch_1             :2;
    uint8_t resv_switch_2             :2;
}__attribute__ ((packed))wrap_resv_t;

typedef struct
{
    uint16_t dece_req_1[25*20];    
    EBI_XBR_t ebi_xbr_1[25*20];
    uint16_t dece_req_2[25*20];
    EBI_XBR_t ebi_xbr_2[25*20];
    
    uint8_t dece_req_1_bit[25*20];
    uint8_t EBI_mode_1_bit[25*20];   
    uint8_t XBR_prior_1_bit[25*20];  
    uint8_t XBR_ctrl_1_bit[25*20];  
    uint8_t dece_req_2_bit[25*20];
    uint8_t EBI_mode_2_bit[25*20];   
    uint8_t XBR_prior_2_bit[25*20];  
    uint8_t XBR_ctrl_2_bit[25*20]; 

    uint16_t steer_wheel_angle[25*20];
    uint8_t steer_wheel_angle_bit[25*20]; 
    uint16_t yaw_rate[25*20];
    uint8_t yaw_rate_bit[25*20]; 

    uint16_t late_acceler[25*20];
    uint8_t late_acceler_bit[25*20]; 
    uint8_t Long_acceler[25*20];
    uint8_t Long_acceler_bit[25*20]; 
    uint8_t drv_req_torque_percent[25*20];
    uint8_t drv_req_torque_percent_bit[25*20]; 
    int w_pos;
}aebs_dwarn_cache_40_t;


typedef struct
{
    aebs_alarm_t  aebs_alarm[10 *20];    
    uint8_t aebs_status_bit[10*20];
    uint8_t r_side_alarm_bit[10*20];
    uint8_t l_side_alarm_bit[10*20];
    aebs_enable_t aebs_enable[10*20];
    uint8_t aebs_enable_1_bit[10*20];
    uint8_t aebs_enable_2_bit[10*20];
    uint16_t front_axle_speed[10*20];
    uint8_t front_axle_speed_bit[10*20];
    uint16_t toc_speed[10*20];
    uint8_t toc_speed_bit[10*20];
    uint8_t gas_pedal[10*20];
    uint8_t gas_pedal_bit[10*20];
    int w_pos;
}aebs_dwarn_cache_100_t;

typedef struct
{
    uint8_t front_car_speed[5*20]; 
    uint8_t front_car_speed_bit[5*20];
    uint8_t front_car_dist[5 *20];
    uint8_t front_car_dist_bit[5*20];
    LDW_t   LDW_status[5*20];
    uint8_t ldw_status_bit[5*20];
    cur_aebs_alarm_t cur_aebs_alarm[5*20];  
    uint8_t aebs_cur_status_bit[5*20];  
    uint8_t r_side_cur_alarm_bit[5*20];  
    uint8_t l_side_cur_alarm_bit[5*20]; 
    uint8_t front_major_car_dist[5*20];
    uint8_t front_major_car_dist_bit[5*20];
    uint8_t front_major_car_speed[5*20];
    uint8_t front_major_car_speed_bit[5*20];
    LDWFCW_t ldw_fcw[5*20];
    uint8_t ldw_lamp_bit[5*20];
    uint8_t fcw_lamp_bit[5*20];
    uint8_t ldws_enable_bit[5*20];
    uint8_t relative_speed[5*20];
    uint8_t relative_speed_bit[5*20];
    uint8_t brake_position[5*20];
    uint8_t brake_position_bit[5*20];
    aebs_esp_t aebs_esp[5*20];
    uint8_t aebs_active_status_bit[5*20];
    uint8_t aebs_work_stutus_bit[5*20];
    uint8_t esp_st_1_bit[5*20];
    uint8_t esp_st_2_bit[5*20];
    MISS_XBR_t miss_xbr[5*20];
    uint8_t transmiss_reve_switch_bit[5*20];
    uint8_t XBR_st_bit[5*20];
    uint8_t XBR_ctrl_bit[5*20];
    uint8_t xbr_accle_limit[5*20];
    uint8_t xbr_accle_limit_bit[5*20];
    brake_curse_t brake_curse[5*20];
    uint8_t foot_brake_bit[5*20];
    uint8_t park_brake_lamp_1_bit[5*20];
    uint8_t park_brake_lamp_2_bit[5*20];
    uint8_t curse_exit_req_1_bit[5*20];
    trail_st_t trail_st[5*20];
    uint8_t curse_exit_req_2_bit[5*20];
    uint8_t trail_aebs_work_st_bit[5*20];
    uint8_t trail_aebs_connect_st_bit[5*20];
    uint8_t trail_connect_st_bit[5*20];
    uint8_t cur_gear[5*20];
    uint8_t cur_gear_bit[5*20];
    wrap_resv_t wrap_resv[5*20]; 
    uint8_t wrap_st_bit[5*20]; 
    uint8_t resv_switch_1_bit[5*20]; 
    uint8_t resv_switch_2_bit[5*20]; 
    int w_pos;
}aebs_dwarn_cache_200_t;

typedef struct
{
    uint8_t sec[20];
    uint8_t min[20];
    uint8_t hour[20];
    uint8_t mon[20];
    uint8_t day[20];
    uint8_t year[20];
    uint8_t local_min_offset[20];
    uint8_t local_hour_offset[20];

    lamp_st_t lamp_st[20];
    uint8_t turn_lamp_bit[20];
    uint8_t danger_lamp_bit[20];
    uint8_t fan_lamp_bit[20];

    int w_pos;

}aebs_dwarn_cache_1000_t;

typedef struct
{
    aebs_dwarn_cache_40_t aebs_dwarn_cache_40;
    aebs_dwarn_cache_100_t aebs_dwarn_cache_100;
    aebs_dwarn_cache_200_t aebs_dwarn_cache_200;
    aebs_dwarn_cache_1000_t aebs_dwarn_cache_1000;
}ft_aebs_content_cache_t;


typedef struct
{
    uint8_t sec;
    uint8_t min;
    uint8_t hour;
    uint8_t mon;
    uint8_t day;
    uint8_t year;
    uint8_t local_min_offset;
    uint8_t local_hour_offset;
    aebs_alarm_t  aebs_alarm[10];    
    uint8_t front_car_speed[5];
    uint8_t front_car_dist[5];
    LDW_t   LDW_status[5];
    aebs_enable_t aebs_enable[10];      /* byte 33 */
    uint16_t dece_req_1[25];            /* byte 43 */
    EBI_XBR_t ebi_xbr_1[25];            /* byte 93 */
    uint16_t dece_req_2[25];            /* byte 118 */
    EBI_XBR_t ebi_xbr_2[25];            /* byte 168 */
    cur_aebs_alarm_t cur_aebs_alarm[5]; /* byte 193 */
    uint8_t front_major_car_dist[5];    /* byte 198 */
    uint8_t front_major_car_speed[5];   /* byte 203 */
    LDWFCW_t ldw_fcw[5];                /* byte 208 */
    uint8_t relative_speed[5];          /* byte 213 */
    uint8_t brake_position[5];          /* byte 218 */
    aebs_esp_t aebs_esp[5];             /* byte 223 */
    uint16_t front_axle_speed[10];      /* byte 228 */
    MISS_XBR_t miss_xbr[5];             /* byte 248 */
    uint8_t xbr_accle_limit[5];         /* byte 253 */
    brake_curse_t brake_curse[5];       /* byte 258 */
    trail_st_t trail_st[5];             /* byte 263 */
    uint16_t toc_speed[10];
    uint16_t steer_wheel_angle[25];
    uint16_t yaw_rate[25];
    uint16_t late_acceler[25];
    uint8_t Long_acceler[25];
    uint8_t drv_req_torque_percent[25];
    uint8_t gas_pedal[10];
    uint8_t cur_gear[5];
    lamp_st_t lamp_st;
    wrap_resv_t wrap_resv[5];           /* byte 504 */
}__attribute__ ((packed))ft_aebs_content_t;


static uint16_t sec_bit = 0;
static uint16_t min_bit = 1;
static uint16_t hour_bit = 2;
static uint16_t mon_bit = 3;
static uint16_t day_bit = 4;
static uint16_t year_bit = 5;
static uint16_t local_min_offset_bit = 6;
static uint16_t local_hour_offset_bit = 7;
static uint16_t aebs_status_bit = 8;     //3
static uint16_t r_side_alarm_bit = 9;    //3      
static uint16_t l_side_alarm_bit =10;    //3
static uint16_t front_car_speed_bit = 38;  //1      
static uint16_t front_car_dist_bit = 43;    //1

static uint16_t ldw_status_bit = 48;     //2

static uint16_t aebs_enable_1_bit = 58;//3
static uint16_t aebs_enable_2_bit = 59;//3

static uint16_t dece_req_bit_1 = 88;   //1
static uint16_t EBI_mod_bit_1 = 113;   //4
static uint16_t XBR_prior_bit_1 = 114;     //4
static uint16_t XBR_ctrl_bit_1 = 115;      //4

static uint16_t dece_req_bit_2 = 213;   //1
static uint16_t EBI_mod_bit_2 = 238;   //4
static uint16_t XBR_prior_bit_2 = 239;     //4
static uint16_t XBR_ctrl_bit_2 = 240;      //4


static uint16_t aebs_cur_status_bit =338 ;   //3
static uint16_t r_side_cur_alarm_bit =339;
static uint16_t l_side_cur_alarm_bit =340; 

static uint16_t front_major_car_dist_bit = 353;  //1
static uint16_t front_major_car_speed_bit =358;  //1

static uint16_t ldw_lamp_bit = 363;//4
static uint16_t fcw_lamp_bit = 364;
static uint16_t ldws_enable_bit = 365;

static uint16_t relative_speed_bit = 383;    //1

static uint16_t brake_position_bit = 388;    //1

static uint16_t aebs_active_status_bit = 393;    //4
static uint16_t aebs_work_stutus_bit = 394;
static uint16_t esp_st_1_bit = 395;
static uint16_t esp_st_2_bit = 396;

static uint16_t front_axle_speed_bit = 413;  //1

static uint16_t transmiss_reve_switch_bit = 423; //3
static uint16_t XBR_st_bit = 424;
static uint16_t XBR_ctrl_bit_3 = 425;

static uint16_t xbr_accle_limit_bit = 438;//1

static uint16_t foot_brake_bit = 443;            //4
static uint16_t park_brake_lamp_1_bit = 444;
static uint16_t park_brake_lamp_2_bit =445;
static uint16_t curse_exit_req_1_bit =446;

static uint16_t curse_exit_req_2_bit = 463;      //4
static uint16_t trail_aebs_work_st_bit = 464;
static uint16_t trail_aebs_connect_st_bit = 465;
static uint16_t trail_connect_st_bit = 466;

static uint16_t toc_speed_bit = 483;//1

static uint16_t steer_wheel_angle_bit = 493;//1

static uint16_t yaw_rate_bit = 518;//1

static uint16_t late_acceler_bit = 543;

static uint16_t Long_acceler_bit = 568;

static uint16_t drv_req_torque_percent_bit = 593;

static uint16_t gas_pedal_bit = 618;

static uint16_t cur_gear_bit = 628;

static uint16_t turn_lamp_bit = 633;     //3
static uint16_t danger_lamp_bit = 634;
static uint16_t fan_lamp_bit =635;

static uint16_t wrap_st_bit = 636;   //3
static uint16_t resv_switch_bit_1 = 637;
static uint16_t resv_switch_bit_2 =638;



extern int ft_aebs_dwarn_confirm_wait(int cust_msgid, int flowid);
extern ft_aebs_dwarn_pack_t *ft_aebs_dwarn_get_first_pack(list_t * list);
extern void ft_aebs_dwarn_ack_pack(list_t *node);
extern void ft_aebs_dwarn_wait_back(ft_aebs_dwarn_pack_t *pack);
static int ft_aebs_dwarn_shell_list_node_cnt(int argc , const const char **argv);
static int ft_aebs_dwarn_cache_save_info(int index_r, int index_w);

static int ft_shell_setevtable(int argc, const const char **argv);
int ft_aebs_dwarn_datafinish =1;


ft_aebs_content_cache_t  ft_aebs_content_cache;

//static int evt_end_flag = 0;
//static int triger_time = 0;

typedef struct
{
   char bitmap[82]; 
   ft_aebs_content_t ft_aebs_dwarn_data;
} __attribute__ ((packed))ft_aebs_dwarn_data_t;



#define FOTON_AEBS_DWARN_BUFF_MAXSIZE (20)

typedef struct
{
    int head;
    int tail;
    ft_aebs_dwarn_data_t buf[FOTON_AEBS_DWARN_BUFF_MAXSIZE];
} FOTON_AEBS_DWARN_QUEUE, *P_FOTON_AEBS_DWARN_QUEUE;


static void _foton_aebs_dwarn_init_queue_(P_FOTON_AEBS_DWARN_QUEUE q)
{
    if (NULL == q)
    {
        return;
    }

    q->head = 0;
    q->tail = 0;
    memset(q->buf, 0, FOTON_AEBS_DWARN_BUFF_MAXSIZE*sizeof(ft_aebs_dwarn_data_t));
    return;
}

bool foton_aebs_dwarn_queue_is_empty(P_FOTON_AEBS_DWARN_QUEUE q)
{
    if (NULL == q)
    {
        return false;
    }

    if (q->head == q->tail)
    {
        return true;
    }
    else
    {
        return false;
    }
}

bool foton_aebs_dwarn_queue_is_full(P_FOTON_AEBS_DWARN_QUEUE q)
{
    if (NULL == q)
    {
        return false;
    }

    if (q->head == (q->tail + 1) % FOTON_AEBS_DWARN_BUFF_MAXSIZE)
    {
        return true;
    }
    else
    {
        return false;
    }
}

#if 0
bool foton_aebs_dwarn_enqueue(P_FOTON_AEBS_DWARN_QUEUE q, ft_aebs_dwarn_data_t* data, int num)
{
    if (NULL == q)
    {
        return false;
    }

    if (true == foton_aebs_dwarn_queue_is_full(q))
    {
        return false;
    }
    else
    {
	//	q->buf[q->tail] = data;
	    memcpy(&q->buf[q->tail],data,sizeof(ft_aebs_dwarn_data_t));
        q->tail = (q->tail + num) % FOTON_AEBS_DWARN_BUFF_MAXSIZE;
        return true;
    }
}
#endif

bool foton_aebs_dwarn_enqueue(P_FOTON_AEBS_DWARN_QUEUE q, ft_aebs_dwarn_data_t* data, int num)
{
    if (NULL == q)
    {
        return false;
    }

    if (q->head == (q->tail + num) % FOTON_AEBS_DWARN_BUFF_MAXSIZE)
    {
        q->head = (q->head + num) % FOTON_AEBS_DWARN_BUFF_MAXSIZE;

    }

    memcpy(&q->buf[q->tail],data,sizeof(ft_aebs_dwarn_data_t));
    q->tail = (q->tail + num) % FOTON_AEBS_DWARN_BUFF_MAXSIZE;
    return true;
   
}

bool foton_aebs_dwarn_dequeue(P_FOTON_AEBS_DWARN_QUEUE q, ft_aebs_dwarn_data_t* data, int num)
{
    if (NULL == q)
    {
        return false;
    }

    if (true == foton_aebs_dwarn_queue_is_empty(q))
    {
        return false;
    }
    else
    {
      //  *data = q->buf[q->head];
        memcpy(data,&q->buf[q->head],sizeof(ft_aebs_dwarn_data_t));
        q->head = (q->head + num) % FOTON_AEBS_DWARN_BUFF_MAXSIZE;
        return true;
    }
}

void foton_aebs_dwarn_clear_queue(P_FOTON_AEBS_DWARN_QUEUE q)
{
    _foton_aebs_dwarn_init_queue_(q);
}

int foton_aebs_dwarn_queue_get_len(P_FOTON_AEBS_DWARN_QUEUE q)
{
    if (NULL == q)
    {
        return false;
    }

    if (q->tail >= q->head)
    {
        return (q->tail - q->head);
    }
    else
    {
        return (q->tail - q->head + FOTON_AEBS_DWARN_BUFF_MAXSIZE);
    }
}

FOTON_AEBS_DWARN_QUEUE aebs_dwarn_queue;
//int aebs_dwarn_queue_work_flag = 0;

void foton_aebs_dwarn_init_queue(void)
{
    _foton_aebs_dwarn_init_queue_(&aebs_dwarn_queue);
}




extern ft_aebs_dwarn_pack_t* ft_aebs_dwarn_get_unuse_node(list_t *list,ft_aebs_dwarn_list_insert_dir dir);




#if 0

static int bcd_to_str(char *str,char *BCD,int BCD_length)
  {
      if(BCD==0 || BCD_length==0)
          return -1;
      int i,j;
      for(i=0,j=0;i<BCD_length;i++,j+=2)
     {
		 //str[j]= (BCD[i]>>4) > 9 ? (BCD[i]>>4)-10+'A' : (BCD[i]>>4)+'0';
        // str[j+1]=(BCD[i] & 0x0F) >9 ? (BCD[i] & 0x0F)-10+'A' : (BCD[i] & 0x0F)+'0';
		str[j]= BCD[i]/10 +'0';
		str[j+1] = BCD[i]%10 +'0'; 
     }
     str[j]='\0';
     return 0;
 }

static int str_to_bcd(char *dst, int destLen ,char *src, int srcLen)
{
    unsigned char byteHigh = 0x00;
    unsigned char byteLow = 0x00;
    int srcIndex = srcLen;
	int bytesIndex;
	
    for (bytesIndex = destLen-1; bytesIndex >= (destLen*2-srcLen)/2; bytesIndex--)
    {
        byteLow = src[--srcIndex] - '0';
        byteHigh = src[--srcIndex] - '0';
      //  dst[bytesIndex] = (byteHigh<<4) | byteLow;
        dst[bytesIndex] = byteHigh*10+ byteLow;
    }

    return 1;
}


bool ft_str_to_bcd( char *dst, char *src, int srcLen)
{
    unsigned char byteHigh = 0x00;
    unsigned char byteLow = 0x00;
    int dstLen = srcLen/2; 
    int srcIndex = 0;
	int bytesIndex;
    for (bytesIndex = 0; bytesIndex < dstLen; ++bytesIndex)
    {
        srcIndex = bytesIndex*2;
        byteHigh = src[srcIndex] - '0';
        byteLow = src[srcIndex+1] - '0';
        dst[bytesIndex] = (byteHigh<<4) | byteLow;
    }
    if (srcLen > dstLen*2) 
    {
        dst[dstLen] = (src[srcLen-1]-'0') << 4;
    }
    return true;
}
#endif


uint8_t decimal_to_bcd(uint8_t decimal) \
    { return (decimal + (decimal/10)*6);}

#if 0
void ft_aebs_dwarn_get_time(uint8_t *     buf)
{
    RTCTIME time;
    memset(&time, 0, sizeof(RTCTIME));
    tm_get_abstime(&time);

    if((time.year < 2001) || (!dev_is_time_syn()))
    {
        buf[0] = 0;
        buf[1] = 0;
        buf[2] = 0;
        buf[3] = 0;
        buf[4] = 0;
        buf[5] = 0;
    }
    else  
    {
        buf[0] = decimal_to_bcd(time.year - 2000);
    
    buf[1] = decimal_to_bcd(time.mon);
    buf[2] = decimal_to_bcd(time.mday);
    buf[3] = decimal_to_bcd(time.hour);
    buf[4] = decimal_to_bcd(time.min);
    buf[5] = decimal_to_bcd(time.sec);
    }
    log_i(LOG_FOTON, "get time: %d-%d-%d %d:%d:%d",
          time.year, time.mon, time.mday, time.hour, time.min, time.sec);
    
}
#endif

uint16_t reverse16(uint16_t value) \
	{ return (value & 0xFF00U) >> 8 | (value & 0x00FFU) << 8; }

uint32_t reverse24(uint32_t value) \
   { return (value & 0x000000FFU) << 16 | (value & 0x00FF0000U) >> 16 | (value & 0x0000FF00U); }

uint32_t reverse32(uint32_t value) \
   { return (value & 0x000000FFU) << 24 | (value & 0x0000FF00U) << 8 | \
   (value & 0x00FF0000U) >> 8 | (value & 0xFF000000U) >> 24; }

typedef struct
{
    uint64_t last_uptime;
    uint64_t tm_uptime;
    uint8_t  alive;
} id_runtime_info;

static id_runtime_info id_info[FT_AEINF_Trail_AEBS_ENABLE_ST + 1];

static id_runtime_info * get_id_runtime_info(int id, uint32_t threshold)
{
    if(!ft_inf->aebs_dwarn[id])
        return (id_runtime_info *)NULL;
    
    if(dbc_get_signal_last_uptime(ft_inf->aebs_dwarn[id]) != id_info[id].last_uptime)
    {
        id_info[id].alive = 1;
        id_info[id].last_uptime = dbc_get_signal_last_uptime(ft_inf->aebs_dwarn[id]);
        id_info[id].tm_uptime = tm_get_time();

        if(id == FT_AEINF_AEBS_ST)
        {
            //log_o(LOG_FOTON,"[dm1] --- last_uptime  %llu, tm_uptime  %llu (alive)", id_info[id].last_uptime, id_info[id].tm_uptime);
        }
    }
    else
    {
        if(tm_get_time() > id_info[id].tm_uptime + threshold)
        {
            id_info[id].alive = 0;
        }

        if(id == FT_AEINF_AEBS_ST)
        {
            //log_o(LOG_FOTON,"[dm1] --- last_uptime  %llu, tm_uptime  %llu (not alive, curTm:%llu)", id_info[id].last_uptime, id_info[id].tm_uptime, tm_get_time());
        }
    }

    return &id_info[id];
}

static int ft_aebs_dwarn_get_dbc_data_tm_diff(int id,uint32_t time)
{
#if 0
		if (tm_get_time() <= time)
		{
			if (dbc_get_signal_last_uptime(id) > 0)
				return 0;
			else
				return 1;
		}
		else
		{
			if ((tm_get_time() - dbc_get_signal_last_uptime(id)) > time)
			{
		        return 1;
		    }
		    else 
		    {
		        return 0;
		    }
		}
#else
        id_runtime_info * pIdInfo;

        if(!ft_inf)
            return 1;
        
        if(id > FT_AEINF_Trail_AEBS_ENABLE_ST)
        {
            log_o(LOG_FOTON,"[dm1] id exceed range %d", id);
            return 1;
        }
        
        pIdInfo = get_id_runtime_info(id, time);
        if(pIdInfo && pIdInfo->alive)
        {
            return 0; /* alive */
        }

        return 1; /* gone */
#endif
}


void aebs_dwarn_get_time(AEBS_DWARN_TIME* time,RTCTIME rtctime)
{
	time->year = rtctime.year - 2000;
	time->mon = rtctime.mon;
	time->mday = rtctime.mday;
	time->hour = rtctime.hour;
	time->min = rtctime.min;
	time->sec = rtctime.sec;
}

//������ģ�͵����ݸ�ʽ��ͷ
static int  ft_aebs_dwarn_pack_head_abstime(uint8_t *buf,int flowid)
{
	RTCTIME time;
	uint32_t len = 0;

	//�����ϱ�ʱ��
//    can_get_time(uptime, &time);
	tm_get_abstime(&time);

    buf[len++] = time.year - 2000;
    buf[len++] = time.mon;
    buf[len++] = time.mday;
    buf[len++] = time.hour;
    buf[len++] = time.min;
    buf[len++] = time.sec;

    buf[len++] = flowid >>16;
    buf[len++] = flowid >>8;
    buf[len++] = flowid;
    
	buf[len++] = FT_AEBS_DWARN_VERSION;	//Э�����汾��
    buf[len++] = FT_AEBS_DWARN_MAJOR_REVERSION; 

	return len;

}

static int ft_aebs_content_cache_data_pack(ft_aebs_dwarn_data_t  ft_aebs_dwarn_data_array[4])
{
    int i = 0;
    int r_pos = 0;

    r_pos = ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos;


    for (i = 39;i >=0 ;i--)
    {            
        r_pos = (r_pos -1 +200)%200;

        ft_aebs_dwarn_data_array[i/10].ft_aebs_dwarn_data.aebs_alarm[i%10].aebs_status = ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_alarm[r_pos].aebs_status;
        ft_aebs_dwarn_data_array[i/10].ft_aebs_dwarn_data.aebs_alarm[i%10].r_side_alarm = ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_alarm[r_pos].r_side_alarm;
        ft_aebs_dwarn_data_array[i/10].ft_aebs_dwarn_data.aebs_alarm[i%10].l_side_alarm = ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_alarm[r_pos].l_side_alarm;
       
        ft_aebs_dwarn_data_array[i/10].ft_aebs_dwarn_data.aebs_enable[i%10].aebs_enable_1 = ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_enable[r_pos].aebs_enable_1;
        ft_aebs_dwarn_data_array[i/10].ft_aebs_dwarn_data.aebs_enable[i%10].aebs_enable_2 = ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_enable[r_pos].aebs_enable_2;
     //   ft_aebs_dwarn_data_array[i/10].ft_aebs_dwarn_data.aebs_enable[i%10].reserve1 = ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_enable[r_pos].reserve1;
        ft_aebs_dwarn_data_array[i/10].ft_aebs_dwarn_data.aebs_enable[i%10].reserve1 = 0xF;

        ft_aebs_dwarn_data_array[i/10].ft_aebs_dwarn_data.front_axle_speed[i%10] = ft_aebs_content_cache.aebs_dwarn_cache_100.front_axle_speed[r_pos];
        
        ft_aebs_dwarn_data_array[i/10].ft_aebs_dwarn_data.toc_speed[i%10] = ft_aebs_content_cache.aebs_dwarn_cache_100.toc_speed[r_pos];

        ft_aebs_dwarn_data_array[i/10].ft_aebs_dwarn_data.gas_pedal[i%10] = ft_aebs_content_cache.aebs_dwarn_cache_100.gas_pedal[r_pos];
        
        if (ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_status_bit[r_pos])
            BITSET(ft_aebs_dwarn_data_array[i/10].bitmap, aebs_status_bit +3*(i%10));
        else
            BITCLEAR(ft_aebs_dwarn_data_array[i/10].bitmap, aebs_status_bit +3*(i%10));

        if (ft_aebs_content_cache.aebs_dwarn_cache_100.r_side_alarm_bit[r_pos])
            BITSET(ft_aebs_dwarn_data_array[i/10].bitmap, r_side_alarm_bit +3*(i%10));
        else
            BITCLEAR(ft_aebs_dwarn_data_array[i/10].bitmap, r_side_alarm_bit +3*(i%10));

        if (ft_aebs_content_cache.aebs_dwarn_cache_100.l_side_alarm_bit[r_pos])
            BITSET(ft_aebs_dwarn_data_array[i/10].bitmap, l_side_alarm_bit +3*(i%10));
        else
            BITCLEAR(ft_aebs_dwarn_data_array[i/10].bitmap, l_side_alarm_bit +3*(i%10));

        if (ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_enable_1_bit[r_pos])
            BITSET(ft_aebs_dwarn_data_array[i/10].bitmap, aebs_enable_1_bit +3*(i%10));   
        else
             BITCLEAR(ft_aebs_dwarn_data_array[i/10].bitmap, aebs_enable_1_bit +3*(i%10));
     

        if (ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_enable_2_bit[r_pos])
            BITSET(ft_aebs_dwarn_data_array[i/10].bitmap, aebs_enable_2_bit +3*(i%10));
        else
            BITCLEAR(ft_aebs_dwarn_data_array[i/10].bitmap, aebs_enable_2_bit +3*(i%10));
        

        if (ft_aebs_content_cache.aebs_dwarn_cache_100.front_axle_speed_bit[r_pos])
            BITSET(ft_aebs_dwarn_data_array[i/10].bitmap, front_axle_speed_bit +(i%10));
        else
            BITCLEAR(ft_aebs_dwarn_data_array[i/10].bitmap, front_axle_speed_bit +(i%10));

        if (ft_aebs_content_cache.aebs_dwarn_cache_100.toc_speed_bit[r_pos])
            BITSET(ft_aebs_dwarn_data_array[i/10].bitmap, toc_speed_bit +(i%10));
        else
            BITCLEAR(ft_aebs_dwarn_data_array[i/10].bitmap, toc_speed_bit +(i%10));

        if (ft_aebs_content_cache.aebs_dwarn_cache_100.gas_pedal_bit[r_pos])
            BITSET(ft_aebs_dwarn_data_array[i/10].bitmap, gas_pedal_bit +(i%10));
        else
            BITCLEAR(ft_aebs_dwarn_data_array[i/10].bitmap, gas_pedal_bit +(i%10));
        
        
    }
    
   ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos = r_pos;  

   r_pos = ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos;

   for (i = 19;i >=0 ;i--)
   {
       r_pos = (r_pos -1 +100)%100;

       
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.front_car_speed[i%5] = ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_speed[r_pos];
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.front_car_dist[i%5] = ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_dist[r_pos];
       
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.LDW_status[i%5].ldw_status = ft_aebs_content_cache.aebs_dwarn_cache_200.LDW_status[r_pos].ldw_status;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.LDW_status[i%5].reserve1 = 0xF;

       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.cur_aebs_alarm[i%5].aebs_cur_status = ft_aebs_content_cache.aebs_dwarn_cache_200.cur_aebs_alarm[r_pos].aebs_cur_status;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.cur_aebs_alarm[i%5].r_side_cur_alarm = ft_aebs_content_cache.aebs_dwarn_cache_200.cur_aebs_alarm[r_pos].r_side_cur_alarm;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.cur_aebs_alarm[i%5].l_side_cur_alarm = ft_aebs_content_cache.aebs_dwarn_cache_200.cur_aebs_alarm[r_pos].l_side_cur_alarm;
                     

       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.front_major_car_dist[i%5] = ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_dist[r_pos];
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.front_major_car_speed[i%5] = ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_speed[r_pos];
       
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.ldw_fcw[i%5].ldw_lamp = ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_fcw[r_pos].ldw_lamp;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.ldw_fcw[i%5].fcw_lamp = ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_fcw[r_pos].fcw_lamp;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.ldw_fcw[i%5].ldws_enable = ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_fcw[r_pos].ldws_enable;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.ldw_fcw[i%5].reserve1 = 3;

       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.relative_speed[i%5] = ft_aebs_content_cache.aebs_dwarn_cache_200.relative_speed[r_pos];
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.brake_position[i%5] = ft_aebs_content_cache.aebs_dwarn_cache_200.brake_position[r_pos];
       
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.aebs_esp[i%5].aebs_active_status = ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[r_pos].aebs_active_status;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.aebs_esp[i%5].aebs_work_stutus = ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[r_pos].aebs_work_stutus;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.aebs_esp[i%5].esp_st_1 = ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[r_pos].esp_st_1;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.aebs_esp[i%5].esp_st_2 = ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[r_pos].esp_st_2;
       
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.miss_xbr[i%5].transmiss_reve_switch = ft_aebs_content_cache.aebs_dwarn_cache_200.miss_xbr[r_pos].transmiss_reve_switch;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.miss_xbr[i%5].XBR_st = ft_aebs_content_cache.aebs_dwarn_cache_200.miss_xbr[r_pos].XBR_st;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.miss_xbr[i%5].XBR_ctrl = ft_aebs_content_cache.aebs_dwarn_cache_200.miss_xbr[r_pos].XBR_ctrl;

       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.xbr_accle_limit[i%5] = ft_aebs_content_cache.aebs_dwarn_cache_200.xbr_accle_limit[r_pos];
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.xbr_accle_limit[i%5] = ft_aebs_content_cache.aebs_dwarn_cache_200.xbr_accle_limit[r_pos];
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.xbr_accle_limit[i%5] = ft_aebs_content_cache.aebs_dwarn_cache_200.xbr_accle_limit[r_pos];
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.xbr_accle_limit[i%5] = ft_aebs_content_cache.aebs_dwarn_cache_200.xbr_accle_limit[r_pos];


       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.brake_curse[i%5].foot_brake = ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[r_pos].foot_brake;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.brake_curse[i%5].park_brake_lamp_1 = ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[r_pos].park_brake_lamp_1;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.brake_curse[i%5].park_brake_lamp_2 = ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[r_pos].park_brake_lamp_2;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.brake_curse[i%5].curse_exit_req_1 = ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[r_pos].curse_exit_req_1;
       
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.trail_st[i%5].curse_exit_req_2 = ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[r_pos].curse_exit_req_2;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.trail_st[i%5].trail_aebs_work_st = ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[r_pos].trail_aebs_work_st;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.trail_st[i%5].trail_aebs_connect_st = ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[r_pos].trail_aebs_connect_st;
        ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.trail_st[i%5].trail_connect_st = ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[r_pos].trail_connect_st;
         

       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.cur_gear[i%5] = ft_aebs_content_cache.aebs_dwarn_cache_200.cur_gear[r_pos];
       
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.wrap_resv[i%5].wrap_st = ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_resv[r_pos].wrap_st;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.wrap_resv[i%5].resv_switch_1 = ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_resv[r_pos].resv_switch_1;
       ft_aebs_dwarn_data_array[i/5].ft_aebs_dwarn_data.wrap_resv[i%5].resv_switch_2 = ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_resv[r_pos].resv_switch_2;
     
  
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_speed_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, front_car_speed_bit +(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, front_car_speed_bit +(i%5));

       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_dist_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, front_car_dist_bit +(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, front_car_dist_bit +(i%5));
       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_status_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, ldw_status_bit +2*(i%5));     
       else   
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, ldw_status_bit +2*(i%5));
       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_cur_status_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, aebs_cur_status_bit +3*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, aebs_cur_status_bit +3*(i%5));

       if (ft_aebs_content_cache.aebs_dwarn_cache_200.r_side_cur_alarm_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, r_side_cur_alarm_bit +3*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, r_side_cur_alarm_bit +3*(i%5));

       if (ft_aebs_content_cache.aebs_dwarn_cache_200.l_side_cur_alarm_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, l_side_cur_alarm_bit +3*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, l_side_cur_alarm_bit +3*(i%5));

       if (ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_dist_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, front_major_car_dist_bit +(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, front_major_car_dist_bit +(i%5));  
       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_speed_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, front_major_car_speed_bit +(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, front_major_car_speed_bit +(i%5));

       if (ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_lamp_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, ldw_lamp_bit +4*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, ldw_lamp_bit +4*(i%5));

       if (ft_aebs_content_cache.aebs_dwarn_cache_200.fcw_lamp_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, fcw_lamp_bit +4*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, fcw_lamp_bit +4*(i%5));
       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.ldws_enable_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, ldws_enable_bit +4*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, ldws_enable_bit +4*(i%5));

       if (ft_aebs_content_cache.aebs_dwarn_cache_200.relative_speed_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, relative_speed_bit +(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, relative_speed_bit +(i%5));

       if (ft_aebs_content_cache.aebs_dwarn_cache_200.brake_position_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, brake_position_bit +(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, brake_position_bit +(i%5));

       if (ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_active_status_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, aebs_active_status_bit +4*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, aebs_active_status_bit +4*(i%5));



       if (ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_work_stutus_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, aebs_work_stutus_bit +4*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, aebs_work_stutus_bit +4*(i%5));
       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.esp_st_1_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, esp_st_1_bit +4*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, esp_st_1_bit +4*(i%5));

       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.esp_st_2_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, esp_st_2_bit +4*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, esp_st_2_bit +4*(i%5));

       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.transmiss_reve_switch_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, transmiss_reve_switch_bit +3*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, transmiss_reve_switch_bit +3*(i%5));

       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.XBR_st_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, XBR_st_bit +3*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, XBR_st_bit +3*(i%5));

       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.XBR_ctrl_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, XBR_ctrl_bit_3 +3*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, XBR_ctrl_bit_3 +3*(i%5));

       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.xbr_accle_limit_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, xbr_accle_limit_bit +(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, xbr_accle_limit_bit +(i%5));
  
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.foot_brake_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, foot_brake_bit +4*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, foot_brake_bit +4*(i%5));

       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.park_brake_lamp_1_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, park_brake_lamp_1_bit +4*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, park_brake_lamp_1_bit +4*(i%5));

       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.park_brake_lamp_2_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, park_brake_lamp_2_bit +4*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, park_brake_lamp_2_bit +4*(i%5));
       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.curse_exit_req_1_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, curse_exit_req_1_bit +4*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, curse_exit_req_1_bit +4*(i%5));
       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.curse_exit_req_2_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, curse_exit_req_2_bit +4*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, curse_exit_req_2_bit +4*(i%5));
       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.trail_aebs_work_st_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, trail_aebs_work_st_bit +4*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, trail_aebs_work_st_bit +4*(i%5));
       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.trail_aebs_connect_st_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, trail_aebs_connect_st_bit +4*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, trail_aebs_connect_st_bit +4*(i%5));
       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.trail_connect_st_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, trail_connect_st_bit +4*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, trail_connect_st_bit +4*(i%5));
       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.cur_gear_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, cur_gear_bit + (i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, cur_gear_bit +(i%5));
       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_st_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, wrap_st_bit +3*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, wrap_st_bit +3*(i%5));           

       if (ft_aebs_content_cache.aebs_dwarn_cache_200.resv_switch_1_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, resv_switch_bit_1 +3*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, resv_switch_bit_1 +3*(i%5));
       
       if (ft_aebs_content_cache.aebs_dwarn_cache_200.resv_switch_2_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/5].bitmap, resv_switch_bit_2 +3*(i%5));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/5].bitmap, resv_switch_bit_2 +3*(i%5));    

   }
   ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos = r_pos;  


   r_pos = ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos;

   for (i = 99;i >=0 ;i--)
   {
       r_pos = (r_pos -1 +500)%500;

       ft_aebs_dwarn_data_array[i/25].ft_aebs_dwarn_data.dece_req_1[i%25] = ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_1[r_pos];
       ft_aebs_dwarn_data_array[i/25].ft_aebs_dwarn_data.ebi_xbr_1[i%25].EBI_mode = ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_1[r_pos].EBI_mode;
       ft_aebs_dwarn_data_array[i/25].ft_aebs_dwarn_data.ebi_xbr_1[i%25].XBR_prior = ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_1[r_pos].XBR_prior;
       ft_aebs_dwarn_data_array[i/25].ft_aebs_dwarn_data.ebi_xbr_1[i%25].XBR_ctrl = ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_1[r_pos].XBR_ctrl;
       ft_aebs_dwarn_data_array[i/25].ft_aebs_dwarn_data.ebi_xbr_1[i%25].reserve1 = 3;
              
       ft_aebs_dwarn_data_array[i/25].ft_aebs_dwarn_data.dece_req_2[i%25] = ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_2[r_pos];
              
       ft_aebs_dwarn_data_array[i/25].ft_aebs_dwarn_data.ebi_xbr_2[i%25].EBI_mode = ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_2[r_pos].EBI_mode;
       ft_aebs_dwarn_data_array[i/25].ft_aebs_dwarn_data.ebi_xbr_2[i%25].XBR_prior = ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_2[r_pos].XBR_prior;
       ft_aebs_dwarn_data_array[i/25].ft_aebs_dwarn_data.ebi_xbr_2[i%25].XBR_ctrl = ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_2[r_pos].XBR_ctrl;
       ft_aebs_dwarn_data_array[i/25].ft_aebs_dwarn_data.ebi_xbr_2[i%25].reserve1 = 3;
               
       ft_aebs_dwarn_data_array[i/25].ft_aebs_dwarn_data.steer_wheel_angle[i%25] = ft_aebs_content_cache.aebs_dwarn_cache_40.steer_wheel_angle[r_pos];
              
       ft_aebs_dwarn_data_array[i/25].ft_aebs_dwarn_data.yaw_rate[i%25] = ft_aebs_content_cache.aebs_dwarn_cache_40.yaw_rate[r_pos];
              
       ft_aebs_dwarn_data_array[i/25].ft_aebs_dwarn_data.late_acceler[i%25] = ft_aebs_content_cache.aebs_dwarn_cache_40.late_acceler[r_pos];
              
       ft_aebs_dwarn_data_array[i/25].ft_aebs_dwarn_data.Long_acceler[i%25] = ft_aebs_content_cache.aebs_dwarn_cache_40.Long_acceler[r_pos];
           
       ft_aebs_dwarn_data_array[i/25].ft_aebs_dwarn_data.drv_req_torque_percent[i%25] = ft_aebs_content_cache.aebs_dwarn_cache_40.drv_req_torque_percent[r_pos];        


       if (ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_1_bit[r_pos])   
           BITSET(ft_aebs_dwarn_data_array[i/25].bitmap, dece_req_bit_1 +(i%25));
         
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/25].bitmap, dece_req_bit_1 +(i%25));  
     
      // log_i(LOG_FOTON,"ft_aebs_dwarn_data_array[%d].ft_aebs_dwarn_data.dece_req_1[%d] = %d",i/25,i%25,ft_aebs_dwarn_data_array[i/25].ft_aebs_dwarn_data.dece_req_1[i%25]);       
   

       if (ft_aebs_content_cache.aebs_dwarn_cache_40.EBI_mode_1_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/25].bitmap, EBI_mod_bit_1 +4*(i%25));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/25].bitmap, EBI_mod_bit_1 +4*(i%25));  

       if (ft_aebs_content_cache.aebs_dwarn_cache_40.XBR_prior_1_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/25].bitmap, XBR_prior_bit_1 + 4*(i%25));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/25].bitmap, XBR_prior_bit_1 +4*(i%25));  

       if (ft_aebs_content_cache.aebs_dwarn_cache_40.XBR_ctrl_1_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/25].bitmap, XBR_ctrl_bit_1 + 4*(i%25));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/25].bitmap, XBR_ctrl_bit_1 + 4*(i%25));       

       if (ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_2_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/25].bitmap, dece_req_bit_2 +(i%25));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/25].bitmap, dece_req_bit_2 +(i%25));  

       if (ft_aebs_content_cache.aebs_dwarn_cache_40.EBI_mode_2_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/25].bitmap, EBI_mod_bit_2 +4*(i%25));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/25].bitmap, EBI_mod_bit_2 +4*(i%25));  

       if (ft_aebs_content_cache.aebs_dwarn_cache_40.XBR_prior_2_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/25].bitmap, XBR_prior_bit_2 + 4*(i%25));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/25].bitmap, XBR_prior_bit_2 +4*(i%25));  

       if (ft_aebs_content_cache.aebs_dwarn_cache_40.XBR_ctrl_2_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/25].bitmap, XBR_ctrl_bit_2 + 4*(i%25));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/25].bitmap, XBR_ctrl_bit_2 + 4*(i%25));

       if (ft_aebs_content_cache.aebs_dwarn_cache_40.steer_wheel_angle_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/25].bitmap, steer_wheel_angle_bit + (i%25));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/25].bitmap, steer_wheel_angle_bit + (i%25));       

       if (ft_aebs_content_cache.aebs_dwarn_cache_40.yaw_rate_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/25].bitmap, yaw_rate_bit + (i%25));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/25].bitmap, yaw_rate_bit + (i%25)); 
       
       if (ft_aebs_content_cache.aebs_dwarn_cache_40.late_acceler_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/25].bitmap, late_acceler_bit + (i%25));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/25].bitmap, late_acceler_bit + (i%25));   
       
       if (ft_aebs_content_cache.aebs_dwarn_cache_40.Long_acceler_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/25].bitmap, Long_acceler_bit + (i%25));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/25].bitmap, Long_acceler_bit + (i%25)); 
       
       if (ft_aebs_content_cache.aebs_dwarn_cache_40.drv_req_torque_percent_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i/25].bitmap, drv_req_torque_percent_bit + (i%25));
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i/25].bitmap, drv_req_torque_percent_bit + (i%25));       

   }

   ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos = r_pos;  


   r_pos = ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos;

   for (i = 3;i >=0 ;i--)
   {
       r_pos = (r_pos -1 +20)%20;


       ft_aebs_dwarn_data_array[i].ft_aebs_dwarn_data.sec = ft_aebs_content_cache.aebs_dwarn_cache_1000.sec[r_pos];
       ft_aebs_dwarn_data_array[i].ft_aebs_dwarn_data.min = ft_aebs_content_cache.aebs_dwarn_cache_1000.min[r_pos];
       ft_aebs_dwarn_data_array[i].ft_aebs_dwarn_data.hour = ft_aebs_content_cache.aebs_dwarn_cache_1000.hour[r_pos];
       ft_aebs_dwarn_data_array[i].ft_aebs_dwarn_data.mon = ft_aebs_content_cache.aebs_dwarn_cache_1000.mon[r_pos];
       ft_aebs_dwarn_data_array[i].ft_aebs_dwarn_data.day = ft_aebs_content_cache.aebs_dwarn_cache_1000.day[r_pos];
       ft_aebs_dwarn_data_array[i].ft_aebs_dwarn_data.year = ft_aebs_content_cache.aebs_dwarn_cache_1000.year[r_pos];
       ft_aebs_dwarn_data_array[i].ft_aebs_dwarn_data.local_min_offset = ft_aebs_content_cache.aebs_dwarn_cache_1000.local_min_offset[r_pos];
       ft_aebs_dwarn_data_array[i].ft_aebs_dwarn_data.local_hour_offset = ft_aebs_content_cache.aebs_dwarn_cache_1000.local_hour_offset[r_pos];
       
       ft_aebs_dwarn_data_array[i].ft_aebs_dwarn_data.lamp_st.turn_lamp = ft_aebs_content_cache.aebs_dwarn_cache_1000.lamp_st[r_pos].turn_lamp;
       ft_aebs_dwarn_data_array[i].ft_aebs_dwarn_data.lamp_st.danger_lamp = ft_aebs_content_cache.aebs_dwarn_cache_1000.lamp_st[r_pos].danger_lamp;
       ft_aebs_dwarn_data_array[i].ft_aebs_dwarn_data.lamp_st.fan_lamp = ft_aebs_content_cache.aebs_dwarn_cache_1000.lamp_st[r_pos].fan_lamp;


       BITSET(ft_aebs_dwarn_data_array[i].bitmap, sec_bit);
       BITSET(ft_aebs_dwarn_data_array[i].bitmap, min_bit);
       BITSET(ft_aebs_dwarn_data_array[i].bitmap, hour_bit);
       BITSET(ft_aebs_dwarn_data_array[i].bitmap, mon_bit);
       BITSET(ft_aebs_dwarn_data_array[i].bitmap, day_bit);
       BITSET(ft_aebs_dwarn_data_array[i].bitmap, year_bit);
       BITSET(ft_aebs_dwarn_data_array[i].bitmap, local_min_offset_bit); 
       BITSET(ft_aebs_dwarn_data_array[i].bitmap, local_hour_offset_bit);    


       if (ft_aebs_content_cache.aebs_dwarn_cache_1000.turn_lamp_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i].bitmap, turn_lamp_bit);
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i].bitmap, turn_lamp_bit); 
       
       if (ft_aebs_content_cache.aebs_dwarn_cache_1000.danger_lamp_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i].bitmap, danger_lamp_bit);
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i].bitmap, danger_lamp_bit);    

       if (ft_aebs_content_cache.aebs_dwarn_cache_1000.fan_lamp_bit[r_pos])
           BITSET(ft_aebs_dwarn_data_array[i].bitmap, fan_lamp_bit);
       else
           BITCLEAR(ft_aebs_dwarn_data_array[i].bitmap, fan_lamp_bit);   
   

   }

   ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos = r_pos;  

   return 0;
}


static uint32_t ft_aebs_dwarn_8301(ft_aebs_dwarn_data_t *ft_aebs_dwarn_data, uint32_t num, int seq, int flowid)
{
	uint32_t len = 0;
	RTCTIME time;
	ft_aebs_dwarn_pack_t *rpt;

	AEBS_DWARN_LOCK();
	rpt = ft_aebs_dwarn_get_unuse_node(&ft_aebs_dwarn_realtm_lst,node_insert_before);

	len = ft_aebs_dwarn_pack_head_abstime(rpt->data,flowid);
	
	rpt->data[len++] = 0x83;
    rpt->data[len++] = 0x01;                //�Զ�����ϢID
    
	rpt->data[len++] = (14 + sizeof(ft_aebs_dwarn_data_t)) >> 8;	//�Զ�����Ϣ�峤��
	rpt->data[len++] = (14 + sizeof(ft_aebs_dwarn_data_t))&0xFF;


	//�¼�������Ϣ�����ݸ�ʽ

	tm_get_abstime(&time);
    rpt->data[len++] = decimal_to_bcd(time.year - 2000);
    rpt->data[len++] = decimal_to_bcd(time.mon);
    rpt->data[len++] = decimal_to_bcd(time.mday);
    rpt->data[len++] = decimal_to_bcd(time.hour);
    rpt->data[len++] = decimal_to_bcd(time.min);
    rpt->data[len++] = decimal_to_bcd(time.sec);

    rpt->data[len++] = 0x0;             //�¼�ID
    rpt->data[len++] = 0x1; 


    
	rpt->data[len++] = num;				//�����¼���Ϣ�ܰ���
	rpt->data[len++] = 1;				//������Ϣ���ݿ����

    rpt->data[len++] = (2+ sizeof(ft_aebs_dwarn_data_t)) >>8;//���ݿ鳤��
    rpt->data[len++] = (2+ sizeof(ft_aebs_dwarn_data_t))&0xFF;

    rpt->data[len++] = seq >>8;//���ݿ����
    rpt->data[len++] = seq;

#if 0
    //���ݿ�����
	


	for (i = 0;i<25;i++)
    {   
	    ft_aebs_dwarn_data->ft_aebs_dwarn_data.dece_req_1[i] = reverse16(ft_aebs_dwarn_data->ft_aebs_dwarn_data.dece_req_1[i]);
        ft_aebs_dwarn_data->ft_aebs_dwarn_data.dece_req_2[i] = reverse16(ft_aebs_dwarn_data->ft_aebs_dwarn_data.dece_req_2[i]);
        ft_aebs_dwarn_data->ft_aebs_dwarn_data.steer_wheel_angle[i] = reverse16(ft_aebs_dwarn_data->ft_aebs_dwarn_data.steer_wheel_angle[i]);
        ft_aebs_dwarn_data->ft_aebs_dwarn_data.yaw_rate[i] = reverse16(ft_aebs_dwarn_data->ft_aebs_dwarn_data.yaw_rate[i]);
        ft_aebs_dwarn_data->ft_aebs_dwarn_data.late_acceler[i] = reverse16(ft_aebs_dwarn_data->ft_aebs_dwarn_data.late_acceler[i]);
    }  
  

	for (i = 0;i<10;i++)
    {   
	    ft_aebs_dwarn_data->ft_aebs_dwarn_data.front_axle_speed[i] = reverse16(ft_aebs_dwarn_data->ft_aebs_dwarn_data.front_axle_speed[i]);
        ft_aebs_dwarn_data->ft_aebs_dwarn_data.toc_speed[i] = reverse16(ft_aebs_dwarn_data->ft_aebs_dwarn_data.toc_speed[i]);
    }
#endif
    
	memcpy((rpt->data)+len ,ft_aebs_dwarn_data,sizeof(ft_aebs_dwarn_data_t));				

    rpt->len = len + sizeof(ft_aebs_dwarn_data_t);
    
    rpt->ack = 0;
    rpt->flowid = flowid;
    rpt->cust_msgid = 0x8301;
    rpt->dir = 0xFE;

    AEBS_DWARN_UNLOCK();
	return len;
}

int ft_handle_custcom_cmd(ft_stat_t *state, uint8_t *data, int len)
{    
    uint16_t cust_id = 0;
    int flow_id = 0;
    uint8_t time[6] = {0};

    AEBS_DWARN_LOCK();
    memcpy(time, data, 6);
    flow_id = (*(data+6) <<16) + (*(data+7)<<8) + *(data+8);

    data += 11;

    cust_id = (*data++) <<8;
    cust_id += *data++;

    log_e(LOG_FOTON,"cust_id = %x",cust_id);
    
    ft_aebs_dwarn_confirm_wait(cust_id, flow_id);
    ft_aeb_confirm_wait(cust_id, flow_id);
    
    switch (cust_id)
    {
        case 0x0302:
            {
              uint8_t  evt_num ,i= 0;
              
          	  ft_aebs_dwarn_pack_t *rpt;
              data+=2;
              
              evt_num = *data++;

              for (i = 0;i<evt_num;i++)
              {
                  uint16_t evt_id = 0;
                  
                  evt_id = (*data++) <<8;
                  evt_id += *data++;
                    
                  switch (evt_id)
                  {
                      case 0x1:
                      {
                          uint32_t cfglen = 0;
                          evt_report_enable =  *data++;
                          cfglen = sizeof(evt_report_enable);
				          cfg_set_para(CFG_ITEM_EVENT_REPOTR_ENABLE, &evt_report_enable, cfglen);
                          break;
                      }
                      
                      default:
                          data++;  
                          break;
                  }
              }
             
                
         	  rpt = ft_aebs_dwarn_get_unuse_node(&ft_aebs_dwarn_realtm_lst,node_insert_before);
 
         	//len = ft_aebs_dwarn_pack_head_abstime(rpt->data,flow_id);
         	
         	  memcpy(rpt->data, time, 6);
              len = 6;
              rpt->data[len++] = flow_id >>16;
              rpt->data[len++] = flow_id >>8;
              rpt->data[len++] = flow_id;
              rpt->data[len++] = FT_AEBS_DWARN_VERSION;	//Э�����汾��
              rpt->data[len++] = FT_AEBS_DWARN_MAJOR_REVERSION; 
         	  rpt->data[len++] = 0x03;
              rpt->data[len++] = 0x02;                //�Զ�����ϢID
             
         	  rpt->data[len++] = 0x0;   
              rpt->data[len++] = 0x0;
              
              rpt->len = len;
              rpt->ack = 0;
              rpt->flowid = flow_id;
              rpt->cust_msgid = 0x0302;
              rpt->dir = 1;
              rpt->type = 0x84;
            }
            break;
        default:
            AEBS_DWARN_UNLOCK();
            return -1;
    }

    AEBS_DWARN_UNLOCK();
    return 0;
}


int ft_aebs_dwarn_cache_read(int fd, uint8_t *buf, int len)
{
    int rlen = 0;

    while (rlen < len)
    {
        /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

        if (DIAG_EMMC_OK != get_emmc_status())
        {
            log_e(LOG_FOTON, "emmc status error");
            return -2; //formatting
        }

        /* RF_BUG00118-yuzm end-> */

        int ret = read(fd, buf + rlen, len - rlen);

        if (ret < 0)
        {
            if (EINTR == errno)
            {
                continue;
            }

            return -1;
        }

        if (ret == 0)
        {
            break;
        }

        rlen += ret;
    }

    return rlen;
}

int ft_aebs_dwarn_cache_write(int fd, uint8_t *buf, int len)
{
    int wlen = 0;

    while (wlen < len)
    {
        /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

        if (DIAG_EMMC_OK != get_emmc_status())
        {
            log_e(LOG_FOTON, "emmc status error");
            return -2; //formatting
        }

        /* RF_BUG00118-yuzm end-> */

        int ret = write(fd, buf + wlen, len - wlen);

        if (ret < 0)
        {
            if (EINTR == errno)
            {
                continue;
            }

            return -1;
        }

        if (ret == 0)
        {
            break;
        }

        wlen += ret;
    }

    return wlen;
}

static int ft_aebs_dwarn_cache_check_sum(uint8_t *data, int len)
{
    uint8_t cs = 0;

    while (len--)
    {
        cs ^= *data++;
    }

    return cs;
}

static void ft_aebs_dwarn_cache_truncate(void)
{
    int fd;

    if (dir_exists(FT_AEBS_DWARN_CACHE_PATH) == 0 &&
        dir_make_path(FT_AEBS_DWARN_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_FOTON, "open aebs_dwarn_cache path fail, reset all index");
        ft_aebs_dwarn_index_r = ft_aebs_dwarn_index_w = 0;
        return;
    }

    if ((fd = open(FT_AEBS_DWARN_CACHE_PATH"aebs_dwarn_cache_data", O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open aebs_dwarn_cache_data fail, reset all index");
        ft_aebs_dwarn_index_r = ft_aebs_dwarn_index_w = 0;
        return;
    }

    log_o(LOG_FOTON, " %s was truncated ", FT_AEBS_DWARN_CACHE_PATH"aebs_dwarn_cache_data");
    close(fd);
}

static int ft_aebs_dwarn_cache_load_info(int *index_r, int *index_w)
{
    uint8_t info[9];
    int fd;

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != dev_diag_get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -1; //formatting
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_AEBS_DWARN_CACHE_PATH"aebs_dwarn_cache_info", O_RDONLY)) < 0)
    {
        log_e(LOG_FOTON, "open ext_data_cache_info fail :  %s",strerror(errno));
        if(errno == 2)//No file result in fail
        {
            log_e(LOG_FOTON,"create new file");
            if((fd = open( FT_AEBS_DWARN_CACHE_PATH"aebs_dwarn_cache_info" , O_CREAT)) >= 0)
            {
                close(fd);
            }
            if((fd = open( FT_AEBS_DWARN_CACHE_PATH"aebs_dwarn_cache_data" , O_CREAT)) >= 0)
            {
                close(fd);
            }
        }
        *index_r = *index_w = 0;
        return 1;
    }

    if (ft_aebs_dwarn_cache_read(fd, info, 9) != 9 || ft_aebs_dwarn_cache_check_sum(info, 8) != info[8])
    {
        log_e(LOG_FOTON, "read aebs_dwarn_cache_info fail %s",strerror(errno));
        *index_r = *index_w = 0;
        close(fd);
        return 2;
    }

    memcpy(index_r, info, 4);
    memcpy(index_w, info + 4, 4);

    close(fd);

    /* truncate file size to zero */
    if(*index_r == *index_w)
    {
        int index = *index_r;
        ft_aebs_dwarn_cache_truncate();

        *index_r = 0;
        *index_w = 0;
        ft_aebs_dwarn_cache_save_info(0, 0);
        log_o(LOG_FOTON, " index reset done, former(%d) index_r=%d, index_w=%d", index, *index_r, *index_w);
    }
    
    log_o(LOG_FOTON, "read aebs_dwarn_cache_info, index_r=%d, index_w=%d", *index_r, *index_w);
    return 0;
}

static int ft_aebs_dwarn_cache_save_info(int index_r, int index_w)
{
    uint8_t info[9];
    int fd;

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_AEBS_DWARN_CACHE_PATH"aebs_dwarn_cache_info", O_RDWR | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open aebs_dwarn_cache_info fail");
        return -1;
    }

    memcpy(info, &index_r, 4);
    memcpy(info + 4, &index_w, 4);
    info[8] = ft_aebs_dwarn_cache_check_sum(info, 8);

    if (ft_aebs_dwarn_cache_write(fd, info, 9) != 9)
    {
        log_e(LOG_FOTON, "write aebs_dwarn_cache_info fail");
        close(fd);
        return -1;
    }

    close(fd);
    log_i(LOG_FOTON, "write aebs_dwarn_cache_info, index_r=%d, index_w=%d", index_r, index_w);
    return 0;
}


static int ft_aebs_dwarn_cache_save_pack(int fd, int index, ft_aebs_dwarn_pack_t *pack)
{
    int posi = index * sizeof(ft_aebs_dwarn_pack_t), size = sizeof(ft_aebs_dwarn_pack_t);

    return lseek(fd, posi, SEEK_SET) < 0 || ft_aebs_dwarn_cache_write(fd, (uint8_t *)pack, size) != size;
}

static int ft_aebs_dwarn_cache_load_pack(int fd, int index, ft_aebs_dwarn_pack_t *pack)
{
    int posi = index * sizeof(ft_aebs_dwarn_pack_t), size = sizeof(ft_aebs_dwarn_pack_t);

    return lseek(fd, posi, SEEK_SET) < 0 || ft_aebs_dwarn_cache_read(fd, (uint8_t *)pack, size) != size;
}

static int ft_aebs_dwarn_cache_load(void)
{
    int cnt = 0, fd;
    int checkLenCnt = 0;

    if (ft_aebs_dwarn_index_r == ft_aebs_dwarn_index_w)
    {
        ft_aebs_dwarn_index_r = ft_aebs_dwarn_index_w = 0;
        return 0;
    }

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }
    if(ft_aebs_index_get_flag)
    {
        if(ft_aebs_dwarn_cache_load_info(&ft_aebs_dwarn_index_r, &ft_aebs_dwarn_index_w) != 0)
        {
            log_e(LOG_FOTON,"load cache_info fail");
            return 0;
        }
        else
        {
            ft_aebs_index_get_flag = 0;
        }
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_AEBS_DWARN_CACHE_PATH"aebs_dwarn_cache_data", O_RDONLY)) < 0)
    {
        log_e(LOG_FOTON, "open aebs_dwarn_cache_data fail, reset all index");
        ft_aebs_dwarn_index_r = ft_aebs_dwarn_index_w;
        return 0;
    }

    while (cnt < FT_AEBS_DWARN_CACHE_GRADE && ft_aebs_dwarn_index_r != ft_aebs_dwarn_index_w)
    {
        ft_aebs_dwarn_pack_t *pack;
        list_t *node;

        //DAT_LOCK();
        if ((node = list_get_first(&ft_aebs_dwarn_free_lst)) == NULL)
        {
            /* it should not be happened */
            log_e(LOG_FOTON, "BIG ERROR: no enough buffer to load aebs_dwarn_cache.");

            while (1);
        }

        //DAT_UNLOCK();

        pack = list_entry(node, ft_aebs_dwarn_pack_t, link);

        if (ft_aebs_dwarn_cache_load_pack(fd, ft_aebs_dwarn_index_r, pack) != 0)
        {
            log_e(LOG_FOTON, "read aebs_dwarn_cache_data fail, index=%d", ft_aebs_dwarn_index_r);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_aebs_dwarn_index_r = ft_aebs_dwarn_index_w = 0;
            //DAT_LOCK();
            list_insert_before(&ft_aebs_dwarn_free_lst, node);
            //DAT_UNLOCK();
            break;
        }
        if((pack->len < 10) || (pack->len > sizeof(pack->data)))
        {
            checkLenCnt++;
            log_e(LOG_FOTON, "get data from cache_data, pack->len=%d", pack->len);
            if(checkLenCnt >= 3)
            {
                checkLenCnt = 0;
                log_e(LOG_FOTON, "read cache_data fail, index=%d", ft_aebs_dwarn_index_r);
                log_e(LOG_FOTON, "reset all index, cache will lost");
                ft_aebs_dwarn_index_r = ft_aebs_dwarn_index_w = 0;
                list_insert_before(&ft_aebs_dwarn_free_lst, node);
                ft_aebs_dwarn_cache_save_info(ft_aebs_dwarn_index_r, ft_aebs_dwarn_index_w);
                close(fd);
                file_delete(FT_AEBS_DWARN_CACHE_PATH"aebs_dwarn_cache_data");
                fd = 0;
                break;
            }
        }

        log_i(LOG_FOTON, "read data from aebs_dwarn_cache_data, index=%d", ft_aebs_dwarn_index_r);

        pack->list = &ft_aebs_dwarn_delay_lst;
        pack->type = FT_RPTTYPE_AEBS_DWARN_DELAY;

        //DAT_LOCK();
        list_insert_before(&ft_aebs_dwarn_delay_lst, node);
        //DAT_UNLOCK();

        ft_aebs_dwarn_index_r = (ft_aebs_dwarn_index_r + 1) & FT_AEBS_DWARN_CACHE_MASK;
        cnt++;
    }

    if (cnt > 0)
    {
        log_i(LOG_FOTON, "read %d aebs_dwarn from aebs_dwarn_cache_data", cnt);
        ft_aebs_dwarn_cache_save_info(ft_aebs_dwarn_index_r, ft_aebs_dwarn_index_w);
    }

    close(fd);
    return cnt;
}

static int ft_aebs_dwarn_cache_save(void)
{
    int cnt = 0, fd;

    if (dir_exists(FT_AEBS_DWARN_CACHE_PATH) == 0 &&
        dir_make_path(FT_AEBS_DWARN_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_FOTON, "open aebs_dwarn_cache path fail, reset all index");
        ft_aebs_dwarn_index_r = ft_aebs_dwarn_index_w = 0;
        return 0;
    }

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_AEBS_DWARN_CACHE_PATH"aebs_dwarn_cache_data", O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open aebs_dwarn_cache_data fail, reset all index");
        ft_aebs_dwarn_index_r = ft_aebs_dwarn_index_w = 0;
        return 0;
    }

    while (cnt < FT_AEBS_DWARN_CACHE_GRADE)
    {
        ft_aebs_dwarn_pack_t *pack;
        list_t *node;

        if ((node = list_get_first(&ft_aebs_dwarn_delay_lst)) == NULL &&
            (node = list_get_first(&ft_aebs_dwarn_realtm_lst)) == NULL)
        {
            /* it should not be happened */
            log_e(LOG_FOTON, "BIG ERROR: no enough data to save aebs_dwarn cache.");

            while (1);
        }

        pack = list_entry(node, ft_aebs_dwarn_pack_t, link);

        if (ft_aebs_dwarn_cache_save_pack(fd, ft_aebs_dwarn_index_w, pack) != 0)
        {
            log_e(LOG_FOTON, "write aebs_dwarn_cache_data fail, aebs_dwarn_index=%d", ft_aebs_dwarn_index_w);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_aebs_dwarn_index_r = ft_aebs_dwarn_index_w = 0;
            list_insert_before(pack->list, node);
            break;
        }

        log_i(LOG_FOTON, "write data to aebs_dwarn_cache_data, index=%d", ft_aebs_dwarn_index_w);

        list_insert_before(&ft_aebs_dwarn_free_lst, node);

        ft_aebs_dwarn_index_w = (ft_aebs_dwarn_index_w + 1) & FT_AEBS_DWARN_CACHE_MASK;

        if (ft_aebs_dwarn_index_r == ft_aebs_dwarn_index_w)
        {
            log_e(LOG_FOTON, "aebs_dwarn_cache_data overflow, lost index=%d", ft_aebs_dwarn_index_r);
            ft_aebs_dwarn_index_r = (ft_aebs_dwarn_index_r + 1) & FT_AEBS_DWARN_CACHE_MASK;
        }

        cnt++;
    }

    if (cnt > 0)
    {
        log_i(LOG_FOTON, "write %d data to aebs_dwarn_cache_data", cnt);
        ft_aebs_dwarn_cache_save_info(ft_aebs_dwarn_index_r, ft_aebs_dwarn_index_w);
    }

    close(fd);
    return cnt;
}


int ft_aebs_dwarn_cache_save_all(void)
{
    int cnt = 0, fd;

    if (dir_exists(FT_AEBS_DWARN_CACHE_PATH) == 0 &&
        dir_make_path(FT_AEBS_DWARN_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_FOTON, "open aebs_dwarn_cache path fail, reset all index");
        ft_aebs_dwarn_index_r = ft_aebs_dwarn_index_w = 0;
        return 0;
    }

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    if(ft_aebs_index_get_flag)
    {
        if(ft_aebs_dwarn_cache_load_info(&ft_aebs_dwarn_index_r, &ft_aebs_dwarn_index_w) != 0)
        {
            log_e(LOG_FOTON,"load cache_info fail");
            return 0;
        }
        else
        {
            ft_aebs_index_get_flag = 0;
        }
    }
    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_AEBS_DWARN_CACHE_PATH"aebs_dwarn_cache_data", O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open aebs_dwarn_cache_data fail, reset all index");
        ft_aebs_dwarn_index_r = ft_aebs_dwarn_index_w = 0;
        return 0;
    }

    AEBS_DWARN_LOCK();

    while (!list_empty(&ft_aebs_dwarn_delay_lst) || !list_empty(&ft_aebs_dwarn_realtm_lst))
    {
        ft_aebs_dwarn_pack_t *pack;
        list_t *node = list_get_first(&ft_aebs_dwarn_delay_lst);

        if (node == NULL)
        {
            node = list_get_first(&ft_aebs_dwarn_realtm_lst);
        }

        pack = list_entry(node, ft_aebs_dwarn_pack_t, link);

        if (ft_aebs_dwarn_cache_save_pack(fd, ft_aebs_dwarn_index_w, pack) != 0)
        {
            log_e(LOG_FOTON, "write aebs_dwarn_cache_data fail, index=%d", ft_aebs_dwarn_index_w);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_aebs_dwarn_index_r = ft_aebs_dwarn_index_w = 0;
            list_insert_before(pack->list, node);
            break;
        }

        log_i(LOG_FOTON, "write data to aebs_dwarn_cache_data, index=%d", ft_aebs_dwarn_index_w);
        
        list_insert_before(&ft_aebs_dwarn_free_lst, node);

        ft_aebs_dwarn_index_w = (ft_aebs_dwarn_index_w + 1) & FT_AEBS_DWARN_CACHE_MASK;

        if (ft_aebs_dwarn_index_r == ft_aebs_dwarn_index_w)
        {
            log_e(LOG_FOTON, "aebs_dwarn_cache_data overflow, lost index=%d", ft_aebs_dwarn_index_r);
            ft_aebs_dwarn_index_r = (ft_aebs_dwarn_index_r + 1) & FT_AEBS_DWARN_CACHE_MASK;
        }

        cnt++;
    }

    AEBS_DWARN_UNLOCK();

    if (cnt > 0)
    {
        log_o(LOG_FOTON, "write %d data to aebs_dwarn_cache_data", cnt);
        ft_aebs_dwarn_cache_save_info(ft_aebs_dwarn_index_r, ft_aebs_dwarn_index_w);
    }

    close(fd);
    return cnt;
}

int ft_aebs_dwarn_get_event_id(void)
{
    RTCTIME time;
	tm_get_abstime(&time);

    if((ft_aebs_flowid > 0xffffff - 1) || (aebs_lastday != time.mday))
    {
        ft_aebs_flowid = 0;
    }
    aebs_lastday = time.mday;
    
    return ft_aebs_flowid++;
}

void ft_aebs_dwarn_put_free(ft_aebs_dwarn_pack_t *rpt)
{
    
    AEBS_DWARN_LOCK();
    
    list_insert_before(&ft_aebs_dwarn_free_lst, &rpt->link);
    
    AEBS_DWARN_UNLOCK();
}

int ft_aebs_dwarn_confirm_wait(int cust_msgid, int flowid)
{  
    ft_aebs_dwarn_pack_t *rpt, *first_node_addr;
    
    if (NULL != (rpt = ft_aebs_dwarn_get_first_pack(&ft_aebs_dwarn_trans_lst)) )
    {
        log_i(LOG_FOTON,"find node (cust_msgid[%X],flowid[%d])", cust_msgid, flowid );
        
        first_node_addr = rpt;
        
        do
        {  
            log_i(LOG_FOTON,"find node (cust_msgid[%d/%d],flowid[%d/%d]) ",
                                    cust_msgid,      rpt->cust_msgid,
                                    flowid,     rpt->flowid);
            
            if (cust_msgid == rpt->cust_msgid &&  flowid == rpt->flowid )
            {              
                log_i(LOG_FOTON,"find node (cust_msgid[%d],flowid[%d]) and delet",
                                cust_msgid, flowid );
                
                ft_aebs_dwarn_ack_pack(&rpt->link);
                return 0; 
            }
            ft_aebs_dwarn_put_send(rpt);
            rpt = ft_aebs_dwarn_get_first_pack(&ft_aebs_dwarn_trans_lst);
        }
        while (first_node_addr != rpt);
        /*����һ�֣���Ҫ�˳�,����ؽڵ�*/
        ft_aebs_dwarn_wait_back(rpt);
    }
    return 1;
}


ft_aebs_dwarn_pack_t* ft_aebs_dwarn_get_unuse_node(list_t *list,ft_aebs_dwarn_list_insert_dir dir)
{
    ft_aebs_dwarn_pack_t *rpt;
    list_t *node;
   
    
    if (list_empty(&ft_aebs_dwarn_free_lst) && ft_aebs_dwarn_cache_save() == 0)
    {
        log_e(LOG_FOTON, "cache data fail, oldest data will lost");
    }
    
    if ((node = list_get_first(&ft_aebs_dwarn_free_lst)) == NULL)
    {
        if ((node = list_get_first(&ft_aebs_dwarn_delay_lst)) == NULL &&
            (node = list_get_first(&ft_aebs_dwarn_realtm_lst)) == NULL)
        {
            /* it should not be happened */
            log_e(LOG_FOTON, "BIG ERROR: no buffer to use.");

            while (1);
        }
    }
    log_i(LOG_FOTON,"get unuse node");
    rpt = list_entry(node, ft_aebs_dwarn_pack_t, link);
    memset(rpt->data,0,sizeof(rpt->data));
    rpt->list = list;
	if(node_insert_before == dir)
	{
		list_insert_before(list, node);
	}
    else
 	{
		list_insert_after(list, node);
	}

	rpt->type = FT_RPTTYPE_AEBS_DWARN;
    return rpt;
    
}


void ft_aebs_dwarn_flush_sending(void)
{
    list_t *node;

    AEBS_DWARN_LOCK();

    while ((node = list_get_last(&ft_aebs_dwarn_trans_lst)) != NULL)
    {
        ft_aebs_dwarn_pack_t *pack = list_entry(node, ft_aebs_dwarn_pack_t, link);

        list_insert_after(pack->list, &pack->link);
    }

    AEBS_DWARN_UNLOCK();
}


void ft_aebs_dwarn_flush_realtm(void)
{
    list_t *node;

    AEBS_DWARN_LOCK();

    while ((node = list_get_first(&ft_aebs_dwarn_realtm_lst)) != NULL)
    {
        ft_aebs_dwarn_pack_t *pack = list_entry(node, ft_aebs_dwarn_pack_t, link);
        pack->list = &ft_aebs_dwarn_delay_lst;
        pack->type = FT_RPTTYPE_AEBS_DWARN_DELAY;
        list_insert_before(&ft_aebs_dwarn_delay_lst, &pack->link);
    }

    AEBS_DWARN_UNLOCK();
}

int ft_aebs_dwarn_trigger(int * isTimeOut)
{
#if 0
    static unsigned long long lastUptime;
    
    uint8_t aebs_status = 0;
    uint8_t r_side_alarm = 0;
    uint8_t l_side_alarm = 0;

    uint8_t aebs_status_tmo = 0;
    uint8_t r_side_alarm_tmo = 0;
    uint8_t l_side_alarm_tmo = 0;

    aebs_status = 0x0;
    if(ft_inf && ft_inf->aebs_dwarn[FT_AEINF_AEBS_ST]){
        if(!ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_AEBS_ST,FT_AEBS_DWARN_TMOUT)){
            aebs_status = dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ST]);    
        }else{
            aebs_status_tmo = 1;
        }
    }

    r_side_alarm = 0x0;
    if(ft_inf && ft_inf->aebs_dwarn[FT_AEINF_R_SIDE_ALARM]){
        if(!ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_R_SIDE_ALARM,FT_AEBS_DWARN_TMOUT)){
            r_side_alarm = dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_R_SIDE_ALARM]);    
        }else{
            r_side_alarm_tmo = 1;
        }
    }

    l_side_alarm = 0x0;
    if(ft_inf && ft_inf->aebs_dwarn[FT_AEINF_L_SIDE_ALARM]){
        if(!ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_L_SIDE_ALARM,FT_AEBS_DWARN_TMOUT)){
            l_side_alarm = dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_L_SIDE_ALARM]);    
        }else{
            l_side_alarm_tmo = 1;
        }
    }

    if(isTimeOut)
        *isTimeOut = 0;
    
    if (((aebs_status >= 0x5) && (aebs_status <= 0xB))||(r_side_alarm == 0x1)||(l_side_alarm == 0x1)){
        lastUptime = tm_get_time();
        return 1;
    }else{
        if(aebs_status_tmo && r_side_alarm_tmo && l_side_alarm_tmo){
            if(isTimeOut)
                *isTimeOut = 1;

            return 0;
        }

        /* should time wrap, do time correction */
        if(tm_get_time() < lastUptime){
            lastUptime = tm_get_time();
        }
        
        /* delay 800 ms */
        if(!lastUptime || (tm_get_time() > lastUptime + 800)){
            return 0;
        }
        
        return 1;
    }
#else
    return 0;
#endif
}

int ft_aebs_dwarn_trigger_end()
{
    return ft_aebs_dwarn_trigger(NULL);
}

#if 0
int ft_aebs_dwarn_can_cb(void)
{
    static ft_aebs_dwarn_data_t ft_aebs_dwarn_data;
    static int evt_end_time;
    static int delay_ticks;
    static long counter;
    static int isTimeOut;
    int sigTimeOut;
    
    if ( evt_report_enable && ft_inf )
	{               
        //����ϱ�
        {
            /*aebs�����ϱ�*/
            if (!evt_end_time)
            {
                if(ft_aebs_dwarn_trigger(&sigTimeOut)){
                    if(!triger_time || (triger_time%100 == 0)){
                        log_o(LOG_FOTON,"[aebs] triggering %u ... ", triger_time / 100);
                    }
                    
                    triger_time++;
                    
                    if(triger_time == 1){
                        delay_ticks = 99;
                        counter = 0;
                    }
                }else if(triger_time){
                    log_o(LOG_FOTON,"[aebs] triggering na ... ");
                    
                    evt_end_flag = 1;
                    if(sigTimeOut)
                        isTimeOut = 1;
                    else
                        isTimeOut = 0;
                }
            }

            if ( evt_end_flag || (triger_time >= 5*100) )
            {
                int expected = 1;

                if(triger_time >= 100){
                    expected = triger_time / 100;
                }

                if(expected > 5)
                    expected = 5;

                evt_end_flag = 1;

                if(delay_ticks && (foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue) >= expected)){
                    log_o(LOG_FOTON,"[aebs] triggering reset delay_ticks ... get_len %d, expected %d", foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue), expected);
                    delay_ticks = 0;
                }
                
                if(delay_ticks){
                    evt_end_time = 1;
                    delay_ticks--;
                    log_o(LOG_FOTON,"[aebs] counter %d, delay_ticks %d, get_len %d", counter, delay_ticks, foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue));
                    goto increment;
                }
                
                evt_end_time++;

                if ((evt_end_time == 2) || (evt_end_time%100 == 0))
                    log_o(LOG_FOTON,"[aebs] triger_time %d, evt_end_time %d, queue_len %d, counter %d",triger_time,evt_end_time,foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue),counter);                                      
     
                if (evt_end_time  == 5*101)  /*aebs��ʼ�����ϱ�*/
                {
                    ft_aebs_dwarn_data_t ft_aebs_dwarn_data_tmp;
                    ft_aebs_dwarn_data_t  ft_aebs_dwarn_data_array[4];
                    int i,seq = 0;
                    
                    ft_aebs_dwarn_datafinish = 0;

                    memset(ft_aebs_dwarn_data_array,0,sizeof(ft_aebs_dwarn_data_t)*4);

                    log_o(LOG_FOTON,"[aebs] reporting, triger_time %d (expected 4+%d+5, actual 4+%d), queue_len %d, counter %d, istmo %d", \
                    triger_time, expected, foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue), foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue), counter, isTimeOut);
                    
                    ft_aebs_content_cache_data_pack(ft_aebs_dwarn_data_array);

                    for (i = 0; i < 4; i++)
                    {
                        log_o(LOG_FOTON,"[aebs] seq %u (dwarn history data)", seq);

                        #if 0
                        for (j=0;j<82;j++)
                        {
                            log_i(LOG_FOTON,"ft_aebs_dwarn_data_array[%d].bitmap[%d] = %x",i,j,ft_aebs_dwarn_data_array[i].bitmap[j]);                 
                        }
                        #endif
                        ft_aebs_dwarn_8301(&ft_aebs_dwarn_data_array[i], 9 + expected, seq++, ft_aebs_dwarn_get_event_id());
                    }

                    while (foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue) < (5 + expected)){
                         foton_aebs_dwarn_enqueue(&aebs_dwarn_queue,&ft_aebs_dwarn_data,1);
                         log_o(LOG_FOTON,"[aebs] enqueue to len %d", foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue));
                    }

                    while ((seq != 9 + expected) && (foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue)))
                    {
                        ft_aebs_content_t * pWarn = &ft_aebs_dwarn_data_tmp.ft_aebs_dwarn_data;
                        
                        log_o(LOG_FOTON,"[aebs] seq %u (get_len %d)", seq, foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue));
                        
                        memset(&ft_aebs_dwarn_data_tmp,0,sizeof(ft_aebs_dwarn_data_tmp)); 
                        foton_aebs_dwarn_dequeue(&aebs_dwarn_queue,&ft_aebs_dwarn_data_tmp,1);    
                        
                        log_o(LOG_FOTON,"[aebs] dequeue %d-%d-%d  %d:%d:%d, left len %d ", \
                        pWarn->year + 1985,pWarn->mon,pWarn->day/4,pWarn->hour,pWarn->min,pWarn->sec/4,foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue));
                        
                        ft_aebs_dwarn_8301(&ft_aebs_dwarn_data_tmp, 9 + expected, seq++, ft_aebs_dwarn_get_event_id());                    
                    }

                    ft_aebs_dwarn_datafinish = 1;
                    foton_aebs_dwarn_clear_queue(&aebs_dwarn_queue);
                    triger_time = 0;  
                    seq = 0;
                }
                else if (evt_end_time >10*100)
                {
                    evt_end_time = 0;   
                    evt_end_flag = 0;
                    triger_time = 0;  
                    counter = 0;
                    flowid_changed = 1;
                    log_o(LOG_FOTON,"[aebs] triggering end.");
                }                                                     
            }       
                                     
        }

increment:
        counter++;
        
        
        if (counter%4 == 0) //40ms�ɼ�
        {
            if (triger_time)
            {
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_DEC_REQ_1 ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, dece_req_bit_1 +(counter/4 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.dece_req_1[counter/4 -1] = 0xFFFF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, dece_req_bit_1 +(counter/4 -1));                        
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.dece_req_1[counter/4 -1] = SWAP_SHORT(GET_RAW(FT_AEINF_DEC_REQ_1));
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_EBI_1 ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, EBI_mod_bit_1 +4*(counter/4 -1));                         
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_1[counter/4 -1].EBI_mode = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, EBI_mod_bit_1 +4*(counter/4 -1));   
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_1[counter/4 -1].EBI_mode = ft_inf->aebs_dwarn[FT_AEINF_EBI_1] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_EBI_1]) :0;
                }                        

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_XBR_PIOR_1 ,FT_AEBS_DWARN_TMOUT))
                {
                     BITCLEAR(ft_aebs_dwarn_data.bitmap, XBR_prior_bit_1+4*(counter/4 -1));  
                     ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_1[counter/4 -1].XBR_prior = 0x3;    
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, XBR_prior_bit_1+4*(counter/4 -1));   
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_1[counter/4 -1].XBR_prior = ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_1] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_1]) :0;
                }                    

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_XBR_CTRL_1 ,FT_AEBS_DWARN_TMOUT))
                {   
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, XBR_ctrl_bit_1+4*(counter/4 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_1[counter/4 -1].XBR_ctrl = 0x3; 
                }
                else
                {                       
                    BITSET(ft_aebs_dwarn_data.bitmap, XBR_ctrl_bit_1+4*(counter/4 -1));   
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_1[counter/4 -1].XBR_ctrl = ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_1] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_1]) :0;
                }
                
        
                ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_1[counter/4 -1].reserve1 = 0x3;

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_DEC_REQ_2 ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, dece_req_bit_2 +(counter/4 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.dece_req_2[counter/4 -1] =0xFFFF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, dece_req_bit_2  +(counter/4 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.dece_req_2[counter/4 -1] = SWAP_SHORT(GET_RAW(FT_AEINF_DEC_REQ_2));
              
                }


                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_EBI_2 ,FT_AEBS_DWARN_TMOUT))
                {
                   BITCLEAR(ft_aebs_dwarn_data.bitmap, EBI_mod_bit_2 +4*(counter/4 -1)); 
                   ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_2[counter/4 -1].EBI_mode = 0x3;                       
                }
                else
                {  
                   BITSET(ft_aebs_dwarn_data.bitmap, EBI_mod_bit_2 +4*(counter/4 -1)); 
                   ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_2[counter/4 -1].EBI_mode = ft_inf->aebs_dwarn[FT_AEINF_EBI_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_EBI_2]) :0;
               
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_XBR_PIOR_2 ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, XBR_prior_bit_2+4*(counter/4 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_2[counter/4 -1].XBR_prior = 0x3;
                }    
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, XBR_prior_bit_2+4*(counter/4 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_2[counter/4 -1].XBR_prior = ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_2]) :0;
                
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_XBR_CTRL_2 ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, XBR_ctrl_bit_2+4*(counter/4 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_2[counter/4 -1].XBR_ctrl = 0x3;
                    
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, XBR_ctrl_bit_2+4*(counter/4 -1));                              
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_2[counter/4 -1].XBR_ctrl = ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_2]) :0;
                }

                ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_2[counter/4 -1].reserve1 = 0x3;

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_SteerWheelAngle ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, steer_wheel_angle_bit+(counter/4 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.steer_wheel_angle[counter/4 -1] = 0xFFFF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, steer_wheel_angle_bit+(counter/4 -1));                         
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.steer_wheel_angle[counter/4 -1] = SWAP_SHORT(GET_RAW(FT_AEINF_SteerWheelAngle));
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_YawRate ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, yaw_rate_bit+(counter/4 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.yaw_rate[counter/4 -1] = 0xFFFF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, yaw_rate_bit+(counter/4 -1));                             
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.yaw_rate[counter/4 -1] = SWAP_SHORT(GET_RAW(FT_AEINF_YawRate));
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_LateralAccele ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, late_acceler_bit+(counter/4 -1));                              
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.late_acceler[counter/4 -1] =0xFFFF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, late_acceler_bit+(counter/4 -1));                  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.late_acceler[counter/4 -1] = SWAP_SHORT(GET_RAW(FT_AEINF_LateralAccele));
                }
                    
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_LongAccele ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, Long_acceler_bit+(counter/4 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.Long_acceler[counter/4 -1] = 0xFF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, Long_acceler_bit+(counter/4 -1));  
                    
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.Long_acceler[counter/4 -1] = GET_RAW(FT_AEINF_LongAccele);
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_DrvPercentTorque ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, drv_req_torque_percent_bit+(counter/4 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.drv_req_torque_percent[counter/4 -1] = 0xFF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, drv_req_torque_percent_bit+(counter/4 -1));  
                    
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.drv_req_torque_percent[counter/4 -1] = GET_RAW(FT_AEINF_DrvPercentTorque);
                }
            }
            else
            {
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_DEC_REQ_1 ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0xFFFF;
                //    log_i(LOG_FOTON,"dece_req_1 11111111111111 %x",ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos]);
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = SWAP_SHORT(GET_RAW(FT_AEINF_DEC_REQ_1));  

                  //  log_i(LOG_FOTON,"dece_req_1 22222222 %d",ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos]);
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_EBI_2 ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.EBI_mode_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].EBI_mode = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.EBI_mode_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].EBI_mode = ft_inf->aebs_dwarn[FT_AEINF_EBI_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_EBI_2]) :0;  
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_XBR_PIOR_2 ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.XBR_prior_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].XBR_prior = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.XBR_prior_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].XBR_prior = ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_2]) :0;  
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_XBR_CTRL_2 ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.XBR_ctrl_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].XBR_ctrl = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.XBR_ctrl_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].XBR_ctrl = ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_2]) :0;  
                }


                ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].reserve1 = 0x3;


                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_DEC_REQ_2 ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_2[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0xFFFF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_2[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = SWAP_SHORT(GET_RAW(FT_AEINF_DEC_REQ_2));  
                }


                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_EBI_2 ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.EBI_mode_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_2[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].EBI_mode = 0x3;
                //    log_i(LOG_FOTON,"EBI_mode 1111111111111111111\n");
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.EBI_mode_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_2[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].EBI_mode = ft_inf->aebs_dwarn[FT_AEINF_EBI_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_EBI_2]) :0;  
                //    log_i(LOG_FOTON,"EBI_mode 2222222222 ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_2[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].EBI_mode =%d\n",ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_2[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].EBI_mode);
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_XBR_PIOR_2 ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.XBR_prior_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_2[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].XBR_prior = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.XBR_prior_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_2[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].XBR_prior = ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_2]) :0;  
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_XBR_CTRL_2 ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.XBR_ctrl_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_2[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].XBR_ctrl = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.XBR_ctrl_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_2[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].XBR_ctrl = ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_2]) :0;  
                }


                ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_2[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].reserve1 = 0x3;
             
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_SteerWheelAngle ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.steer_wheel_angle_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.steer_wheel_angle[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0xFFFF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.steer_wheel_angle_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.steer_wheel_angle[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = SWAP_SHORT(GET_RAW(FT_AEINF_SteerWheelAngle));  
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_YawRate ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.yaw_rate_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.yaw_rate[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0xFFFF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.yaw_rate_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.yaw_rate[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = SWAP_SHORT(GET_RAW(FT_AEINF_YawRate));
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_LateralAccele ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.late_acceler_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.late_acceler[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0xFFFF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.late_acceler_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.late_acceler[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = SWAP_SHORT(GET_RAW(FT_AEINF_LateralAccele));  
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_LongAccele ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.Long_acceler_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.Long_acceler[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0xFF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.Long_acceler_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.Long_acceler[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = GET_RAW(FT_AEINF_LongAccele);
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_DrvPercentTorque ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.drv_req_torque_percent_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.drv_req_torque_percent[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0xFF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_40.drv_req_torque_percent_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_40.drv_req_torque_percent[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = GET_RAW(FT_AEINF_DrvPercentTorque);  
                }


                ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos = (ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos +1)%500;

                
            }
            
        }

        if (counter%10  == 0) //100ms�ɼ�
        {
       //     log_i(LOG_FOTON,"counter/10 =%d,%lld",counter/10,tm_get_time()); 

            if (triger_time)
            {
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_AEBS_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, aebs_status_bit +3*(counter/10 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_alarm[counter/10 -1].aebs_status = 0xF;
          //          log_i(LOG_FOTON,"11111 ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_alarm[%d -1].aebs_status = %d",counter/10,ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_alarm[counter/10 -1].aebs_status); 
                }                
                else
                {                     
                    BITSET(ft_aebs_dwarn_data.bitmap, aebs_status_bit +3*(counter/10 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_alarm[counter/10 -1].aebs_status = ft_inf->aebs_dwarn[FT_AEINF_AEBS_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ST]) :0;                    
          //          log_i(LOG_FOTON,"22222 ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_alarm[%d -1].aebs_status = %d",counter/10,ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_alarm[counter/10 -1].aebs_status); 
                }   

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_R_SIDE_ALARM ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, r_side_alarm_bit +3*(counter/10 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_alarm[counter/10 -1].r_side_alarm = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, r_side_alarm_bit +3*(counter/10 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_alarm[counter/10 -1].r_side_alarm = ft_inf->aebs_dwarn[FT_AEINF_R_SIDE_ALARM] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_R_SIDE_ALARM]) :0;                                         
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_L_SIDE_ALARM ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, l_side_alarm_bit +3*(counter/10 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_alarm[counter/10 -1].l_side_alarm = 0x3;
                }
                
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, l_side_alarm_bit +3*(counter/10 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_alarm[counter/10 -1].l_side_alarm = ft_inf->aebs_dwarn[FT_AEINF_L_SIDE_ALARM] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_L_SIDE_ALARM]) :0;                                        
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_AEBS_ENABLE_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, aebs_enable_1_bit +3*(counter/10 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_enable[counter/10 -1].aebs_enable_1 = 0x3;
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_enable[counter/10 -1].reserve1 =0xF;
                }  
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, aebs_enable_1_bit +3*(counter/10 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_enable[counter/10 -1].aebs_enable_1 = ft_inf->aebs_dwarn[FT_AEINF_AEBS_ENABLE_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ENABLE_ST]) :0;                    
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_enable[counter/10 -1].reserve1 =0xF;
                }  

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_Trail_AEBS_ENABLE_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, aebs_enable_2_bit +3*(counter/10 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_enable[counter/10 -1].aebs_enable_2 = 0x3;
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_enable[counter/10 -1].reserve1 =0xF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, aebs_enable_2_bit +3*(counter/10 -1));                             
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_enable[counter/10 -1].aebs_enable_2 = ft_inf->aebs_dwarn[FT_AEINF_Trail_AEBS_ENABLE_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_AEBS_ENABLE_ST]) :0;                    
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_enable[counter/10 -1].reserve1 =0xF;
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_F_AXLE_SPEED ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, front_axle_speed_bit +(counter/10 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_axle_speed[counter/10 -1] = 0xFFFF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, front_axle_speed_bit +(counter/10 -1));  
                    
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_axle_speed[counter/10 -1] = ft_inf->aebs_dwarn[FT_AEINF_F_AXLE_SPEED] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_F_AXLE_SPEED]) :0;                    
                }     

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_TG_Speed ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, toc_speed_bit +(counter/10 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.toc_speed[counter/10 -1] = 0xFFFF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, toc_speed_bit +(counter/10 -1)); 
                    
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.toc_speed[counter/10 -1] = SWAP_SHORT(GET_RAW(FT_AEINF_TG_Speed));
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_Accel_PedalPos1 ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, gas_pedal_bit +(counter/10 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.gas_pedal[counter/10 -1] = 0xFF;
                }  
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, gas_pedal_bit +(counter/10 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.gas_pedal[counter/10 -1] = GET_RAW(FT_AEINF_Accel_PedalPos1);
                }

            }
            else
            {
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_AEBS_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_status_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].aebs_status = 0xF;
                }                
                else
                {                                                   
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_status_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].aebs_status = ft_inf->aebs_dwarn[FT_AEINF_AEBS_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ST]) :0;   
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_R_SIDE_ALARM ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_100.r_side_alarm_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].r_side_alarm = 0x3;
                    
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_100.r_side_alarm_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].r_side_alarm = ft_inf->aebs_dwarn[FT_AEINF_R_SIDE_ALARM] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_R_SIDE_ALARM]) :0;                    
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_L_SIDE_ALARM ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_100.l_side_alarm_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].l_side_alarm = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_100.l_side_alarm_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].l_side_alarm = ft_inf->aebs_dwarn[FT_AEINF_L_SIDE_ALARM] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_L_SIDE_ALARM]) :0;  
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_AEBS_ENABLE_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_enable_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_enable[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].aebs_enable_1 = 0x3;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_enable[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].reserve1 = 0xF;
                //    log_i(LOG_FOTON,"aebs_enable_1_bit 11111111111111111111");
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_enable_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_enable[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].aebs_enable_1 = ft_inf->aebs_dwarn[FT_AEINF_AEBS_ENABLE_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ENABLE_ST]) :0;  
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_enable[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].reserve1 = 0xF;
                    //    log_i(LOG_FOTON,"aebs_enable_1_bit 2222222222");
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_Trail_AEBS_ENABLE_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_enable_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_enable[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].aebs_enable_2 = 0x3;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_enable[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].reserve1 = 0xF;
                //    log_i(LOG_FOTON,"aebs_enable_2_bit 11111111111111111111");
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_enable_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_enable[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].aebs_enable_2 = ft_inf->aebs_dwarn[FT_AEINF_AEBS_ENABLE_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ENABLE_ST]) :0;  
                    ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_enable[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].reserve1 = 0xF;
                    //   log_i(LOG_FOTON,"aebs_enable_2_bit 22222222222222");
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_F_AXLE_SPEED ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_100.front_axle_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.front_axle_speed[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0xFFFF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_100.front_axle_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.front_axle_speed[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_F_AXLE_SPEED] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_F_AXLE_SPEED]) :0;  
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_TG_Speed ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_100.toc_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.toc_speed[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0xFFFF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_100.toc_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.toc_speed[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = SWAP_SHORT(GET_RAW(FT_AEINF_TG_Speed));
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_Accel_PedalPos1 ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_100.gas_pedal_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.gas_pedal[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0xFF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_100.gas_pedal_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_100.gas_pedal[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = GET_RAW(FT_AEINF_Accel_PedalPos1);  
                }

                
                ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos = (ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos +1)%200;

            }
        }

        if (counter%20 == 0) //200ms�ɼ�
        {            
            if (triger_time)
            {
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_FRONT_CAR_SPEED ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, front_car_speed_bit +(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_car_speed[counter/20 -1] =0xFF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, front_car_speed_bit +(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_car_speed[counter/20 -1] = ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_SPEED] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_SPEED]) :0;                                                                 
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_FRONT_CAR_DIST ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, front_car_dist_bit +(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_car_dist[counter/20 -1] = 0xFF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, front_car_dist_bit +(counter/20 -1)); 
                    
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_car_dist[counter/20 -1] = ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_DIST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_DIST]) :0;                    
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_LDW_SYS_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, ldw_status_bit +2*(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.LDW_status[counter/20 -1].ldw_status = 0xF;
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.LDW_status[counter/20 -1].reserve1 = 0xF;
                }  
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, ldw_status_bit +2*(counter/20 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.LDW_status[counter/20 -1].ldw_status = ft_inf->aebs_dwarn[FT_AEINF_LDW_SYS_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LDW_SYS_ST]) :0;                    
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.LDW_status[counter/20 -1].reserve1 = 0xF;
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_SYS_CUR_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, aebs_cur_status_bit +3*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.cur_aebs_alarm[counter/20 -1].aebs_cur_status = 0xF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, aebs_cur_status_bit +3*(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.cur_aebs_alarm[counter/20 -1].aebs_cur_status = ft_inf->aebs_dwarn[FT_AEINF_SYS_CUR_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_SYS_CUR_ST]) :0;                                            
                }  

                 
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_LD_R_SIDE ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, r_side_cur_alarm_bit +3*(counter/20 -1));   
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.cur_aebs_alarm[counter/20 -1].r_side_cur_alarm = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, r_side_cur_alarm_bit +3*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.cur_aebs_alarm[counter/20 -1].r_side_cur_alarm = ft_inf->aebs_dwarn[FT_AEINF_LD_R_SIDE] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LD_R_SIDE]) :0;                    
                
                }
                                            
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_LD_L_SIDE ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, l_side_cur_alarm_bit +3*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.cur_aebs_alarm[counter/20 -1].l_side_cur_alarm = 0x3;
                }  
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, l_side_cur_alarm_bit +3*(counter/20 -1)); 
                    
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.cur_aebs_alarm[counter/20 -1].l_side_cur_alarm = ft_inf->aebs_dwarn[FT_AEINF_LD_L_SIDE] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LD_L_SIDE]) :0;                    
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_MDIST_F ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, front_major_car_dist_bit +(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_major_car_dist[counter/20 -1] = 0xFF;
                } 
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, front_major_car_dist_bit +(counter/20 -1));
                    
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_major_car_dist[counter/20 -1] = ft_inf->aebs_dwarn[FT_AEINF_MDIST_F] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_MDIST_F]) :0;                    
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_MREL_SPEED_F ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, front_major_car_speed_bit +(counter/20 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_major_car_speed[counter/20 -1] = 0xFF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, front_major_car_speed_bit +(counter/20 -1));                           
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_major_car_speed[counter/20 -1] = GET_RAW(FT_AEINF_MREL_SPEED_F);
                }


                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_LDW_LAMP ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, ldw_lamp_bit +4*(counter/20 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.ldw_fcw[counter/20 -1].ldw_lamp = 0x3;
                }
                else
                { 
                    BITSET(ft_aebs_dwarn_data.bitmap, ldw_lamp_bit +4*(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.ldw_fcw[counter/20 -1].ldw_lamp = ft_inf->aebs_dwarn[FT_AEINF_LDW_LAMP] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LDW_LAMP]) :0;                    
               
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_FCW_LAMP ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, fcw_lamp_bit +4*(counter/20 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.ldw_fcw[counter/20 -1].fcw_lamp = 0x3;
                } 
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, fcw_lamp_bit +4*(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.ldw_fcw[counter/20 -1].fcw_lamp = ft_inf->aebs_dwarn[FT_AEINF_FCW_LAMP] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_FCW_LAMP]) :0;                                          
                }  
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_LDW_ENABLE_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, ldws_enable_bit +4*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.ldw_fcw[counter/20 -1].ldws_enable = 0x3;
                }  
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, ldws_enable_bit +4*(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.ldw_fcw[counter/20 -1].ldws_enable = ft_inf->aebs_dwarn[FT_AEINF_LDW_ENABLE_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LDW_ENABLE_ST]) :0;                    
               
                }

                ft_aebs_dwarn_data.ft_aebs_dwarn_data.ldw_fcw[counter/20 -1].reserve1 = 0x3;


                if ((ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_TG_Speed ,FT_AEBS_DWARN_TMOUT)) || (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_FRONT_CAR_SPEED ,FT_AEBS_DWARN_TMOUT)))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, relative_speed_bit +(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.relative_speed[counter/20 -1] = 0xFF;
                }   
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, relative_speed_bit +(counter/20 -1));                          
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.relative_speed[counter/20 -1] = abs((int)(ft_inf->aebs_dwarn[FT_AEINF_TG_Speed] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_TG_Speed]) :0) - (int)(ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_SPEED] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_SPEED]) :0));                    
                } 
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_BRAKE_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, brake_position_bit +(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_position[counter/20 -1] = 0xFF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, brake_position_bit +(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_position[counter/20 -1] = GET_RAW(FT_AEINF_BRAKE_ST);                                             
                
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_AEBS_ACTIVE_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, aebs_active_status_bit +4*(counter/20 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_esp[counter/20 -1].aebs_active_status = 0x3;
                } 
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, aebs_active_status_bit +4*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_esp[counter/20 -1].aebs_active_status = ft_inf->aebs_dwarn[FT_AEINF_AEBS_ACTIVE_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ACTIVE_ST]) :0;                                             
               
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_AEBS_FO ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, aebs_work_stutus_bit +4*(counter/20 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_esp[counter/20 -1].aebs_work_stutus = 0x3;
                } 
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, aebs_work_stutus_bit +4*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_esp[counter/20 -1].aebs_work_stutus = ft_inf->aebs_dwarn[FT_AEINF_AEBS_FO] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_AEBS_FO]) :0;                                             
               
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_ESP1 ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, esp_st_1_bit +4*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_esp[counter/20 -1].esp_st_1 = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, esp_st_1_bit +4*(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_esp[counter/20 -1].esp_st_1 = ft_inf->aebs_dwarn[FT_AEINF_ESP1] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_ESP1]) :0;                                             
               
                } 
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_ESP2 ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, esp_st_2_bit +4*(counter/20 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_esp[counter/20 -1].esp_st_2 = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, esp_st_2_bit +4*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_esp[counter/20 -1].esp_st_2 = ft_inf->aebs_dwarn[FT_AEINF_ESP2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_ESP2]) :0;                                             
                
                }
            

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_ReverseSw ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, transmiss_reve_switch_bit +3*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.miss_xbr[counter/20 -1].transmiss_reve_switch = 0x3;
                }  
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, transmiss_reve_switch_bit +3*(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.miss_xbr[counter/20 -1].transmiss_reve_switch = ft_inf->aebs_dwarn[FT_AEINF_ReverseSw] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_ReverseSw]) :0;                                              
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_XBR_SYS_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, XBR_st_bit +3*(counter/20 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.miss_xbr[counter/20 -1].XBR_st = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, XBR_st_bit +3*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.miss_xbr[counter/20 -1].XBR_st = ft_inf->aebs_dwarn[FT_AEINF_XBR_SYS_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_SYS_ST]) :0;                                             
               
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_XBR_CTRL_3 ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, XBR_ctrl_bit_3 +3*(counter/20 -1));   
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.miss_xbr[counter/20 -1].XBR_ctrl = 0xF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, XBR_ctrl_bit_3 +3*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.miss_xbr[counter/20 -1].XBR_ctrl = ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_3] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_3]) :0;                                             
                
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_XBR_ACCLE_LIMIT ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, xbr_accle_limit_bit +(counter/20 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.xbr_accle_limit[counter/20 -1] = 0xFF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, xbr_accle_limit_bit +(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.xbr_accle_limit[counter/20 -1] = GET_RAW(FT_AEINF_XBR_ACCLE_LIMIT);
                
                }

                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_BRAKE_SWITCH ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, foot_brake_bit +4*(counter/20 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_curse[counter/20 -1].foot_brake = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, foot_brake_bit +4*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_curse[counter/20 -1].foot_brake = ft_inf->aebs_dwarn[FT_AEINF_BRAKE_SWITCH] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_BRAKE_SWITCH]) :0;                                             
               
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_PARK_BRAKE_LAMP ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, park_brake_lamp_1_bit +4*(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_curse[counter/20 -1].park_brake_lamp_1 = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, park_brake_lamp_1_bit +4*(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_curse[counter/20 -1].park_brake_lamp_1 = ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP]) :0;                                                                
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_PARK_BRAKE_LAMP ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, park_brake_lamp_2_bit +4*(counter/20 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_curse[counter/20 -1].park_brake_lamp_2 = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, park_brake_lamp_2_bit +4*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_curse[counter/20 -1].park_brake_lamp_2 = ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP]) :0;                                                               
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_CURSE_OUT_1 ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, curse_exit_req_1_bit +4*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_curse[counter/20 -1].curse_exit_req_1 = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, curse_exit_req_1_bit +4*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_curse[counter/20 -1].curse_exit_req_1 = ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_1] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_1]) :0;                                                            
                }


                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_CURSE_OUT_2 ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, curse_exit_req_2_bit +4*(counter/20 -1));   
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.trail_st[counter/20 -1].curse_exit_req_2 = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, curse_exit_req_2_bit +4*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.trail_st[counter/20 -1].curse_exit_req_2 = ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_2]) :0;                                             
                
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_Trail_ABS_FO ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, trail_aebs_work_st_bit +4*(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.trail_st[counter/20 -1].trail_aebs_work_st = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, trail_aebs_work_st_bit +4*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.trail_st[counter/20 -1].trail_aebs_work_st = ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_FO] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_FO]) :0;                                             
                
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_Trail_ABS_CON_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, trail_aebs_connect_st_bit +4*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.trail_st[counter/20 -1].trail_aebs_connect_st = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, trail_aebs_connect_st_bit +4*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.trail_st[counter/20 -1].trail_aebs_connect_st = ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_CON_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_CON_ST]) :0;                                                                 
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_Trail_CON_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, trail_connect_st_bit +4*(counter/20 -1));   
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.trail_st[counter/20 -1].trail_connect_st = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, trail_connect_st_bit +4*(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.trail_st[counter/20 -1].trail_connect_st = ft_inf->aebs_dwarn[FT_AEINF_Trail_CON_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_CON_ST]) :0;                                                                      
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_CurrentGear ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, cur_gear_bit +(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.cur_gear[counter/20 -1] = 0xFF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, cur_gear_bit +(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.cur_gear[counter/20 -1] = GET_RAW(FT_AEINF_CurrentGear);
               
                }
                

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_WiperSw_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, wrap_st_bit +3*(counter/20 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.wrap_resv[counter/20 -1].wrap_st = 0xF;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, wrap_st_bit +3*(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.wrap_resv[counter/20 -1].wrap_st = ft_inf->aebs_dwarn[FT_AEINF_WiperSw_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_WiperSw_ST]) :0;                                             
                
                } 

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_Trail_ReverseSw_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, resv_switch_bit_1 +3*(counter/20 -1));
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.wrap_resv[counter/20 -1].resv_switch_1 = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, resv_switch_bit_1 +3*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.wrap_resv[counter/20 -1].resv_switch_1 = ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw_ST]) :0;                                                    
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_Trail_ReverseSw2_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, resv_switch_bit_2 +3*(counter/20 -1));  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.wrap_resv[counter/20 -1].resv_switch_2 = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, resv_switch_bit_2 +3*(counter/20 -1)); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.wrap_resv[counter/20 -1].resv_switch_2 = ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw2_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw2_ST]) :0;                                                                
                }           
            }
            else
            {                       
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_FRONT_CAR_SPEED ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_speed[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0xFF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_speed[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_SPEED] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_SPEED]) :0;  
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_FRONT_CAR_DIST ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_dist_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_dist[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0xFF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_dist_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_dist[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_DIST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_DIST]) :0;  
                }


                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_LDW_SYS_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_status_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.LDW_status[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].ldw_status = 0xF;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.LDW_status[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].reserve1 = 0xF;
               //     log_i(LOG_FOTON,"11111 ldw_status reserve1 = %d",ft_aebs_content_cache.aebs_dwarn_cache_200.LDW_status[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].reserve1);
                                  

                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_status_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.LDW_status[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].ldw_status = ft_inf->aebs_dwarn[FT_AEINF_LDW_SYS_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LDW_SYS_ST]) :0;  
                    ft_aebs_content_cache.aebs_dwarn_cache_200.LDW_status[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].reserve1 = 0xF;
                 //   log_i(LOG_FOTON,"22222 ldw_status reserve1 = %d",ft_aebs_content_cache.aebs_dwarn_cache_200.LDW_status[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].reserve1);
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_SYS_CUR_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_cur_status_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.cur_aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].aebs_cur_status = 0xF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_cur_status_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.cur_aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].aebs_cur_status = ft_inf->aebs_dwarn[FT_AEINF_SYS_CUR_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_SYS_CUR_ST]) :0;  
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_LD_R_SIDE ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.r_side_cur_alarm_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.cur_aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].r_side_cur_alarm = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.r_side_cur_alarm_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.cur_aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].r_side_cur_alarm = ft_inf->aebs_dwarn[FT_AEINF_LD_R_SIDE] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LD_R_SIDE]) :0;  
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_LD_L_SIDE ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.l_side_cur_alarm_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.cur_aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].l_side_cur_alarm = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.l_side_cur_alarm_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.cur_aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].l_side_cur_alarm = ft_inf->aebs_dwarn[FT_AEINF_LD_L_SIDE] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LD_L_SIDE]) :0;  
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_MDIST_F ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_dist_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_dist[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0xFF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_dist_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_dist[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_MDIST_F] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_MDIST_F]) :0;  
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_MREL_SPEED_F ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_speed[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0xFF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_speed[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = GET_RAW(FT_AEINF_MREL_SPEED_F);
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_LDW_LAMP ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_fcw[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].ldw_lamp = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_fcw[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].ldw_lamp = ft_inf->aebs_dwarn[FT_AEINF_LDW_LAMP] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LDW_LAMP]) :0;  
                }    
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_FCW_LAMP ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.fcw_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_fcw[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].fcw_lamp = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.fcw_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_fcw[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].fcw_lamp = ft_inf->aebs_dwarn[FT_AEINF_FCW_LAMP] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_FCW_LAMP]) :0;  
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_LDW_ENABLE_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.ldws_enable_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_fcw[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].ldws_enable = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.ldws_enable_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_fcw[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].ldws_enable = ft_inf->aebs_dwarn[FT_AEINF_LDW_ENABLE_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LDW_ENABLE_ST]) :0;  
                }
                
            
                ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_fcw[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].reserve1 = 0x3;
                                           
                    
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_TG_Speed ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.relative_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.relative_speed[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0xFF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.relative_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.relative_speed[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_TG_Speed] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_TG_Speed]) :0;  
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_BRAKE_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.brake_position_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.brake_position[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0xFF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.brake_position_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.brake_position[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = GET_RAW(FT_AEINF_BRAKE_ST);
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_AEBS_ACTIVE_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_active_status_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].aebs_active_status = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_active_status_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].aebs_active_status = ft_inf->aebs_dwarn[FT_AEINF_AEBS_ACTIVE_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ACTIVE_ST]) :0;  
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_AEBS_FO ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_work_stutus_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].aebs_work_stutus = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_work_stutus_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].aebs_work_stutus = ft_inf->aebs_dwarn[FT_AEINF_AEBS_FO] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_AEBS_FO]) :0;  
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_ESP1 ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.esp_st_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].esp_st_1 = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.esp_st_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].esp_st_1 = ft_inf->aebs_dwarn[FT_AEINF_ESP1] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_ESP1]) :0;  
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_ESP2 ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.esp_st_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].esp_st_2 = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.esp_st_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].esp_st_2 = ft_inf->aebs_dwarn[FT_AEINF_ESP2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_ESP2]) :0;  
                }  


                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_ReverseSw ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.transmiss_reve_switch_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.miss_xbr[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].transmiss_reve_switch = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.transmiss_reve_switch_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.miss_xbr[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].transmiss_reve_switch = ft_inf->aebs_dwarn[FT_AEINF_ReverseSw] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_ReverseSw]) :0;  
                }  
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_XBR_SYS_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.XBR_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.miss_xbr[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].XBR_st = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.XBR_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.miss_xbr[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].XBR_st = ft_inf->aebs_dwarn[FT_AEINF_XBR_SYS_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_SYS_ST]) :0;  
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_XBR_CTRL_3 ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.XBR_ctrl_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.miss_xbr[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].XBR_ctrl = 0xF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.XBR_ctrl_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.miss_xbr[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].XBR_ctrl = ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_3] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_3]) :0;  
                }  
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_XBR_ACCLE_LIMIT ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.xbr_accle_limit_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.xbr_accle_limit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0xFF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.xbr_accle_limit_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.xbr_accle_limit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = GET_RAW(FT_AEINF_XBR_ACCLE_LIMIT);
                }

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_BRAKE_SWITCH ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.foot_brake_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].foot_brake = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.foot_brake_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].foot_brake = ft_inf->aebs_dwarn[FT_AEINF_BRAKE_SWITCH] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_BRAKE_SWITCH]) :0;  
                } 

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_PARK_BRAKE_LAMP ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.park_brake_lamp_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].park_brake_lamp_1 = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.park_brake_lamp_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].park_brake_lamp_1 = ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP]) :0;  
                }   
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_PARK_BRAKE_LAMP ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.park_brake_lamp_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].park_brake_lamp_2 = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.park_brake_lamp_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].park_brake_lamp_2 = ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP]) :0;  
                } 

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_CURSE_OUT_1 ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.curse_exit_req_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].curse_exit_req_1 = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.curse_exit_req_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].curse_exit_req_1 = ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_1] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_1]) :0;  
                }   

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_CURSE_OUT_2 ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.curse_exit_req_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].curse_exit_req_2 = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.curse_exit_req_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].curse_exit_req_2 = ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_2]) :0;  
                } 
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_Trail_ABS_FO ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.trail_aebs_work_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].trail_aebs_work_st = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.trail_aebs_work_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].trail_aebs_work_st = ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_FO] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_FO]) :0;  
                } 

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_Trail_ABS_CON_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.trail_aebs_connect_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].trail_aebs_connect_st = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.trail_aebs_connect_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].trail_aebs_connect_st = ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_CON_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_CON_ST]) :0;  
                } 
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_Trail_CON_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.trail_connect_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].trail_connect_st = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.trail_connect_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].trail_connect_st = ft_inf->aebs_dwarn[FT_AEINF_Trail_CON_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_CON_ST]) :0;  
                } 

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_CurrentGear ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.cur_gear_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.cur_gear[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0xFF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.cur_gear_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.cur_gear[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = GET_RAW(FT_AEINF_CurrentGear);
                } 

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_WiperSw_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_resv[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].wrap_st = 0xF;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_resv[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].wrap_st = ft_inf->aebs_dwarn[FT_AEINF_WiperSw_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_WiperSw_ST]) :0;  
                }        

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_Trail_ReverseSw_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.resv_switch_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_resv[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].resv_switch_1 = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.resv_switch_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_resv[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].resv_switch_1 = ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw_ST]) :0;  
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_Trail_ReverseSw2_ST ,FT_AEBS_DWARN_TMOUT))
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.resv_switch_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_resv[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].resv_switch_2 = 0x3;
                }
                else
                {
                    ft_aebs_content_cache.aebs_dwarn_cache_200.resv_switch_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                    ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_resv[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].resv_switch_2 = ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw2_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw2_ST]) :0;  
                }

                
                ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos = (ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos +1)%100;

            }

        }

        if (counter == 100)       //1s����ϱ�һ��
        {
            if (triger_time)
            {
                RTCTIME time;

                BITSET(ft_aebs_dwarn_data.bitmap, sec_bit);
                BITSET(ft_aebs_dwarn_data.bitmap, min_bit);
                BITSET(ft_aebs_dwarn_data.bitmap, hour_bit);
                BITSET(ft_aebs_dwarn_data.bitmap, mon_bit);
                BITSET(ft_aebs_dwarn_data.bitmap, day_bit);
                BITSET(ft_aebs_dwarn_data.bitmap, year_bit);
                BITSET(ft_aebs_dwarn_data.bitmap, local_min_offset_bit); 
                BITSET(ft_aebs_dwarn_data.bitmap, local_hour_offset_bit);     
                
                tm_get_abstime(&time);  
                ft_aebs_dwarn_data.ft_aebs_dwarn_data.sec = time.sec*4;                   
                ft_aebs_dwarn_data.ft_aebs_dwarn_data.min = time.min;
                ft_aebs_dwarn_data.ft_aebs_dwarn_data.hour = time.hour;
                ft_aebs_dwarn_data.ft_aebs_dwarn_data.mon = time.mon;
                ft_aebs_dwarn_data.ft_aebs_dwarn_data.day = time.mday*4;
                ft_aebs_dwarn_data.ft_aebs_dwarn_data.year = time.year - 1985;
                ft_aebs_dwarn_data.ft_aebs_dwarn_data.local_min_offset = 125;
                ft_aebs_dwarn_data.ft_aebs_dwarn_data.local_hour_offset = 125;

                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_TurnLightSW ,FT_AEBS_DWARN_PACK_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, turn_lamp_bit);  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.lamp_st.turn_lamp =0xF; 
                }
                else  
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, turn_lamp_bit);   
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.lamp_st.turn_lamp =  ft_inf->aebs_dwarn[FT_AEINF_TurnLightSW] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_TurnLightSW]) :0;
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_HazardSw ,FT_AEBS_DWARN_PACK_TMOUT))
                {    
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, danger_lamp_bit);  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.lamp_st.danger_lamp = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, danger_lamp_bit); 
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.lamp_st.danger_lamp =  ft_inf->aebs_dwarn[FT_AEINF_HazardSw] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_HazardSw]) :0;
                }
                
                if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_Trail_FAN_SW ,FT_AEBS_DWARN_PACK_TMOUT))
                {
                    BITCLEAR(ft_aebs_dwarn_data.bitmap, fan_lamp_bit);  
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.lamp_st.fan_lamp = 0x3;
                }
                else
                {
                    BITSET(ft_aebs_dwarn_data.bitmap, fan_lamp_bit);                           
                    ft_aebs_dwarn_data.ft_aebs_dwarn_data.lamp_st.fan_lamp =  ft_inf->aebs_dwarn[FT_AEINF_Trail_FAN_SW] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_FAN_SW]) :0;
                }
                
                
                foton_aebs_dwarn_enqueue(&aebs_dwarn_queue,&ft_aebs_dwarn_data,1); 
                log_o(LOG_FOTON,"[aebs] counter %d, delay_ticks %d, enqueue one, total len %d", counter, delay_ticks, foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue));

                memset(&ft_aebs_dwarn_data,0,sizeof(ft_aebs_dwarn_data));  
                memset(&ft_aebs_dwarn_data.ft_aebs_dwarn_data,0xFF,sizeof(ft_aebs_content_t));  


                } 
                else
                {
                    RTCTIME time;
                    tm_get_abstime(&time);  
                    ft_aebs_content_cache.aebs_dwarn_cache_1000.sec[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos] = time.sec*4;                   
                    ft_aebs_content_cache.aebs_dwarn_cache_1000.min[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos] = time.min;
                    ft_aebs_content_cache.aebs_dwarn_cache_1000.hour[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos] = time.hour;
                    ft_aebs_content_cache.aebs_dwarn_cache_1000.mon[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos] = time.mon;
                    ft_aebs_content_cache.aebs_dwarn_cache_1000.day[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos] = time.mday*4;
                    ft_aebs_content_cache.aebs_dwarn_cache_1000.year[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos] = time.year - 1985;
                    ft_aebs_content_cache.aebs_dwarn_cache_1000.local_min_offset[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos]  = 125;
                    ft_aebs_content_cache.aebs_dwarn_cache_1000.local_hour_offset[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos]  = 125;


                    if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_TurnLightSW ,FT_AEBS_DWARN_PACK_TMOUT))
                    {
                        ft_aebs_content_cache.aebs_dwarn_cache_1000.turn_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos] = 0x0;
                        ft_aebs_content_cache.aebs_dwarn_cache_1000.lamp_st[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos].turn_lamp = 0xF;
                    }
                    else
                    {
                        ft_aebs_content_cache.aebs_dwarn_cache_1000.turn_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos] = 0x1;
                        ft_aebs_content_cache.aebs_dwarn_cache_1000.lamp_st[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos].turn_lamp = ft_inf->aebs_dwarn[FT_AEINF_TurnLightSW] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_TurnLightSW]) :0;  
                    }

                    if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_HazardSw ,FT_AEBS_DWARN_PACK_TMOUT))
                    {
                        ft_aebs_content_cache.aebs_dwarn_cache_1000.danger_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos] = 0x0;
                        ft_aebs_content_cache.aebs_dwarn_cache_1000.lamp_st[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos].danger_lamp = 0x3;
                    }
                    else
                    {
                        ft_aebs_content_cache.aebs_dwarn_cache_1000.danger_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos] = 0x1;
                        ft_aebs_content_cache.aebs_dwarn_cache_1000.lamp_st[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos].danger_lamp = ft_inf->aebs_dwarn[FT_AEINF_HazardSw] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_HazardSw]) :0;  
                    }
                    
                    if (ft_aebs_dwarn_get_dbc_data_tm_diff(FT_AEINF_Trail_FAN_SW ,FT_AEBS_DWARN_PACK_TMOUT))
                    {
                        ft_aebs_content_cache.aebs_dwarn_cache_1000.fan_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos] = 0x0;
                        ft_aebs_content_cache.aebs_dwarn_cache_1000.lamp_st[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos].fan_lamp = 0x3;
                    }
                    else
                    {
                        ft_aebs_content_cache.aebs_dwarn_cache_1000.fan_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos] = 0x1;
                        ft_aebs_content_cache.aebs_dwarn_cache_1000.lamp_st[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos].fan_lamp = ft_inf->aebs_dwarn[FT_AEINF_Trail_FAN_SW] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_FAN_SW]) :0;  
                    }

                    ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos = (ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos+1)%20;

                }
            
            
     
        }

        if (counter == 100)
            counter = 0;

	}
	return 0;
}
#endif

int ft_aebs_dwarn_init(INIT_PHASE phase)
{
    int ret = 0,i;
    int result = 0;
    pthread_mutexattr_t mutex_attr;
    
    switch (phase)
    {
        case INIT_PHASE_INSIDE:
			
			list_init(&ft_aebs_dwarn_realtm_lst);
            list_init(&ft_aebs_dwarn_delay_lst);
            list_init(&ft_aebs_dwarn_trans_lst);
            list_init(&ft_aebs_dwarn_free_lst);

            for (i = 0; i < FT_MAX_AEBS_DWARN_NODE; i++)
            {
                list_insert_before(&ft_aebs_dwarn_free_lst, &ft_aebs_dwarnmem[i].link);
            }
            foton_aebs_dwarn_init_queue();
            
            memset(&ft_aebs_content_cache,0,sizeof(ft_aebs_content_cache));

            result |= pthread_mutexattr_init(&mutex_attr);
            result |= pthread_mutexattr_settype(&mutex_attr, PTHREAD_MUTEX_RECURSIVE);
            result |= pthread_mutex_init(&ft_aebs_dwarnmtx, &mutex_attr);
            log_o(LOG_FOTON, " ft_aebs_dwarnmtx creation %s", result?"fail":"success");
            
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
            {				
                uint32_t cfglen;
                int res = 0;
                if (( res = ft_aebs_dwarn_cache_load_info(&ft_aebs_dwarn_index_r, &ft_aebs_dwarn_index_w)) != 0)
                {
                    log_e(LOG_FOTON, "load cache_info fail");
                    if(res < 0)
                    {
                        ft_aebs_index_get_flag = 1;
                    }
                }

                cfglen = sizeof(ft_aebs_flowid);
                ret |= cfg_get_para(CFG_ITEM_AEBS_TSP_FLOWID, &ft_aebs_flowid, &cfglen);
                aebs_lastday = ft_aebs_flowid >> 56;
                ft_aebs_flowid = ft_aebs_flowid & 0x00ffffff;

                printf(" loaded: aebs flow id (0x%hhx) (0x%llx)\n", aebs_lastday, ft_aebs_flowid );
                
                //ret |= can_register_callback(ft_aebs_dwarn_can_cb);
                ret |= shell_cmd_register("ftsetevtable", ft_shell_setevtable, "set FOTON evt able");
                ret |= shell_cmd_register("ftaebslistcnt", ft_aebs_dwarn_shell_list_node_cnt, "ftaebs show list node counter");

                cfglen = sizeof(evt_report_enable);
                cfg_get_para(CFG_ITEM_EVENT_REPOTR_ENABLE, &evt_report_enable, &cfglen);

                break;
            }
    }

    return ret;
}

void ft_aebs_dwarn_put_back(ft_aebs_dwarn_pack_t *pack)
{
    AEBS_DWARN_LOCK();
    list_insert_after(pack->list, &pack->link);
    AEBS_DWARN_UNLOCK();
}

void ft_aebs_dwarn_put_send(ft_aebs_dwarn_pack_t *pack)
{
    AEBS_DWARN_LOCK();
    list_insert_before(&ft_aebs_dwarn_trans_lst, &pack->link);
    AEBS_DWARN_UNLOCK();
}

void ft_aebs_dwarn_wait_back(ft_aebs_dwarn_pack_t *pack)
{
    AEBS_DWARN_LOCK();
    list_insert_after(&ft_aebs_dwarn_trans_lst, &pack->link);
    AEBS_DWARN_UNLOCK();
}

ft_aebs_dwarn_pack_t *ft_aebs_dwarn_get_first_pack(list_t * list)
{
    list_t *node = NULL;
    AEBS_DWARN_LOCK();
    node = list_get_first(list);
    AEBS_DWARN_UNLOCK();
    return node == NULL ? NULL : list_entry(node, ft_aebs_dwarn_pack_t, link);;
}

ft_aebs_dwarn_pack_t *ft_aebs_dwarn_get_last_pack(list_t * list)
{
    list_t *node = NULL;
    AEBS_DWARN_LOCK();

    node =  list_get_last(list);

    AEBS_DWARN_UNLOCK();
    return node == NULL ? NULL : list_entry(node, ft_aebs_dwarn_pack_t, link);
}


void ft_aebs_dwarn_ack_pack(list_t *node)
{
    AEBS_DWARN_LOCK();

    if (node != NULL)
    {
        list_insert_before(&ft_aebs_dwarn_free_lst, node);
    }

    AEBS_DWARN_UNLOCK();
}


ft_aebs_dwarn_pack_t *ft_aebs_dwarn_get_pack(void)
{
    list_t *node;

    AEBS_DWARN_LOCK();

    if ((node = list_get_first(&ft_aebs_dwarn_realtm_lst)) == NULL)
    {
        if( can_get_active_st() )
        {
            if (list_empty(&ft_aebs_dwarn_delay_lst))
            {
                ft_aebs_dwarn_cache_load();
            }

            //node = ft_emerg ? list_get_last(&ft_delay_lst) : list_get_first(&ft_delay_lst);
            node = list_get_first(&ft_aebs_dwarn_delay_lst);
        }
    }

    AEBS_DWARN_UNLOCK();

    if(flowid_changed && (node == NULL))
    {
        uint64_t flowid = (uint64_t)aebs_lastday << 56;

        flowid += ft_aebs_flowid;
        if(cfg_set_para(CFG_ITEM_AEBS_TSP_FLOWID, (void *)&flowid, sizeof(flowid))){
            log_e(LOG_FOTON, " aebs flow id (0x%llx) written back failed", flowid);
        }else{
            log_o(LOG_FOTON, " aebs flow id (0x%llx) written back success", flowid);
        }

        flowid_changed = 0;
    }

    return node == NULL ? NULL : list_entry(node, ft_aebs_dwarn_pack_t, link);;
}

void ft_aebs_dwarn_print_node_cnt(void)
{
    log_o(LOG_FOTON," trans list count %d",list_count(&ft_aebs_dwarn_trans_lst));
    log_o(LOG_FOTON," free list count %d",list_count(&ft_aebs_dwarn_free_lst));
    log_o(LOG_FOTON," realtm list count %d",list_count(&ft_aebs_dwarn_realtm_lst));
    log_o(LOG_FOTON," delay list count %d",list_count(&ft_aebs_dwarn_delay_lst));
}


static int ft_aebs_dwarn_shell_list_node_cnt(int argc , const const char **argv)
{
    AEBS_DWARN_LOCK();
    ft_aebs_dwarn_print_node_cnt();
    AEBS_DWARN_UNLOCK();
    return 0;
}


int ft_aebs_dwarn_nosending(void)
{
    int ret;

    AEBS_DWARN_LOCK();
    ret = list_empty(&ft_aebs_dwarn_trans_lst);
    AEBS_DWARN_UNLOCK();
    return ret;
}


static int ft_shell_setevtable(int argc, const const char **argv)
{
    int evt_able;

    if (argc != 1 || sscanf(argv[0], "%d", &evt_able) != 1)
    {
        shellprintf(" usage: ftsetevtable <evt_able>\r\n");
        return -1;
    }

    cfg_set_para(CFG_ITEM_EVENT_REPOTR_ENABLE, &evt_able, sizeof(evt_able));
    evt_report_enable = evt_able;                   
    return 0;
}

static int ft_get_event_flowid(void)
{
    static int cont = 0;
    RTCTIME time;
    static int day = 0;
	tm_get_abstime(&time);
    
    if ((cont++ > 0xffffff)||(day != time.mday))
    {
        cont = 0;
    }
    day = time.mday;
    return cont;
}
int ft_get_extend_flowid(void)
{
	return ft_get_event_flowid();
}



int get_car_type(void)
{
    char dbcpath[256 + 1] = {0};
    unsigned int length = 256;

#ifdef FOTON_AUTO_REG
    if (0 == cfg_get_eol_para(EOL_CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#else
    if (0 == cfg_get_para(CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#endif
    {
        if(strstr(dbcpath, "[3]") != 0) 
        {
            return 3;
        }

        if(strstr(dbcpath, "[0]") != 0) 
        {
            return 0;
        }
    }
    
    return -1;
}
/*written  by cbd begin*/
static int ft_infocollect_get_dbc_data_tm_diff(int id,uint32_t time)
{
    if( id > 0)
  	{
		if (ft_get_tm_time() <= time) // tm_get_time
		{
			if (dbc_get_signal_last_uptime(id) > 0)
				return 0;
			else
				return 1;
		}
		else
		{
			if ((ft_get_tm_time() - dbc_get_signal_last_uptime(id)) > time)
			{
		        return 1;			//超时，没收到报文
		    }
		    else 
		    {
		        return 0;		    //有报文
		    }
		}
	}
	else 
		return 1;
}
/*written  by cbd end*/
extern int foton_dm1_sa_pack( unsigned int ecu , unsigned char* buff , unsigned int buff_len);
static int ft_general_info_report(ft_stat_t *state,int current_charge_time, int charge)
{
    if( !ft_inf ) return -1;

    uint8_t sdata[1024] = {0};  //cbd: 这个是一个1024字节的数组并且全部初始化为 0，用来存放要上报的原始报文
    unsigned char Byte_t =0;
    unsigned short Word_t=0;
    unsigned int Dword_t=0;
    uint8_t* bitmap = NULL;
    unsigned int slen = 0 , w_pos = 0 ,ex_pos = 0;//cbd: 这个slen 是代表着要上报的原始报文的长度
    int flowid = ft_get_event_flowid();
    slen = ft_aebs_dwarn_pack_head_abstime(sdata,flowid);

    sdata[slen++] = 0x81;  //cbd: 8103是 CAN数据采集上传 的这个id
    sdata[slen++] = 0x03;

    w_pos = slen;
    slen += 2;

    candata_collect_report_t general_info_rpt;
    general_info_rpt.pkg_total_snum = 1;
    general_info_rpt.pkg_total_snum = Reverse16(general_info_rpt.pkg_total_snum);
    general_info_rpt.pkg_num = 1;
    general_info_rpt.pkg_num = Reverse16(general_info_rpt.pkg_num);
    general_info_rpt.data_group_total_num = 1;
    general_info_rpt.data_group_info.data_group_snum = 1;
    general_info_rpt.data_group_info.data_block_num  = 1;
    general_info_rpt.data_group_info.data_block_info.block_id = 0x1; //cbd:
    general_info_rpt.data_group_info.data_block_info.bitmap_sig_bit = FT_GEN_INFO_BIT_NUM_TOTAL;  //cbd：FT_GEN_INFO_BIT_NUM_TOTAL 这个是直接赋值的，对应bitmapLength的值
    general_info_rpt.data_group_info.data_block_info.bitmap_sig_bit = Reverse16(general_info_rpt.data_group_info.data_block_info.bitmap_sig_bit);
    memcpy(sdata+slen,&general_info_rpt,sizeof(candata_collect_report_t));
    slen += sizeof(candata_collect_report_t);

    //bitmap infor
    bitmap = sdata + slen;
    slen += FT_GEN_INFO_BITMAP_MAX;   //这个地方出的问题，24 * 8 =192 刚好上报最大是192

    //CAN data infor length
    ex_pos = slen;
    slen += 2;
    /*written  by cbd begin*/
    //Sign data infor start
    if( charge == 0x01 )//cbd: charge == 0x01 是“正在充电”的判断，正在充电需要上报位图0，1，2对应的信号
    {
        if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->aebs_dwarn[FT_DATA_REMAIN_CHARGE_TIME],FT_INFOCOLLECT_TMOUT))
        {
            FT_GEN_INFOR_SETBIT( bitmap , 0 );
            Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->aebs_dwarn[FT_DATA_REMAIN_CHARGE_TIME],1,0);
            FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
           log_o(LOG_FOTON," bit 0 %d",Word_t);
        }
        if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->aebs_dwarn[FT_DATA_REMAIN_RUN_MILA],FT_INFOCOLLECT_TMOUT))
        {
            FT_GEN_INFOR_SETBIT( bitmap , 1 );
            Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->aebs_dwarn[FT_DATA_REMAIN_RUN_MILA],1,0);
            FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
           log_o(LOG_FOTON," bit 1 %d",Word_t);
        }
        if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_Pure_electric_remaining_driving_range],FT_INFOCOLLECT_TMOUT) )
        {
        FT_GEN_INFOR_SETBIT( bitmap , 1 );//剩余可行驶里程
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_Pure_electric_remaining_driving_range],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
        log_o(LOG_FOTON," bit 1 %d",Word_t);
        }
        FT_GEN_INFOR_SETBIT( bitmap , 2 );
        Word_t = Reverse16((uint16_t)current_charge_time/60);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 2 %d",Word_t);
    }
    else
    {
        if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->aebs_dwarn[FT_DATA_REMAIN_RUN_MILA],FT_INFOCOLLECT_TMOUT))
        {
            FT_GEN_INFOR_SETBIT( bitmap , 1 );
            Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->aebs_dwarn[FT_DATA_REMAIN_RUN_MILA],1,0);
            FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
           log_o(LOG_FOTON," bit 1 %d",Word_t);
        }
        if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_Pure_electric_remaining_driving_range],FT_INFOCOLLECT_TMOUT) )
        {
        FT_GEN_INFOR_SETBIT( bitmap , 1 );//剩余可行驶里程
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_Pure_electric_remaining_driving_range],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
        log_o(LOG_FOTON," bit 1 %d",Word_t);
        }
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY],FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 3 );
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY],100,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 3 %d",Word_t);
    }
      
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_READY_SIGNAL],FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 4 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_READY_SIGNAL],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 4 0x18FF12EF %d",Byte_t);
    }
    /*
    else if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_READY_2],FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 4 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_READY_2],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);      
    }
        //该信号对应的报文是需要乘用车上报的
    */
    else if(FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_READY],FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 4 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_READY],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 4 0x214 %d",Byte_t);
    }
    /*written  by cbd end*/

    if( FT_GEN_INFOR_SIGN_TIMECHECK( ft_inf->vehi.info[FT_VINF_VBUS_VCU4_N_AverageConsumedPower] , FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 5 );
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_VBUS_VCU4_N_AverageConsumedPower],10,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 5 %d",Word_t);
    }

    /*written  by cbd begin*/
        if( FT_GEN_INFOR_SIGN_TIMECHECK( ft_inf->aebs_dwarn[FT_DATA_ENERGY_PER_100KM] , FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 5 );//百公里电耗
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->aebs_dwarn[FT_DATA_ENERGY_PER_100KM],10,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 5 %d",Word_t);
    }

    /*written  by cbd end*/
    /*written  by cbd begin*/
    // hydrogen SOC
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->aebs_dwarn[FT_DATA_HYDROGEN_SOC],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 6 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->aebs_dwarn[FT_DATA_HYDROGEN_SOC],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 6 %d",Byte_t);
    }


    // fuel cell running power
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->aebs_dwarn[FT_DATA_FC_RUNNING_POWER],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 7 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->aebs_dwarn[FT_DATA_FC_RUNNING_POWER],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 7 %d",Byte_t);
    }

    // fuel cell setting power
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->aebs_dwarn[FT_DATA_FC_SETTING_POWER],FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 8 );
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->aebs_dwarn[FT_DATA_FC_SETTING_POWER],10,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 8 %d",Word_t);
    }
    //fuel cell work status code
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->aebs_dwarn[FT_DATA_FC_WORKST_CODE],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 9 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->aebs_dwarn[FT_DATA_FC_WORKST_CODE],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 9 %d",Byte_t);
    }
    // fuel cell fault rank
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->aebs_dwarn[FT_DATA_FC_FAULT_RANK],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 10 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->aebs_dwarn[FT_DATA_FC_FAULT_RANK],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 10 %d",Byte_t);
    }
    // fuel cell negative pole insulation resistance
                                         //  等价于  ft_inf->vehi.info[FT_VINF_BAT_NEG_RESIST]
                                         //说一个信号可以定义到不同的宏组当中，因为可能要用于多个功能
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->aebs_dwarn[FT_DATA_FC_NP_INS_RESISTANCE],FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 11 );
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->aebs_dwarn[FT_DATA_FC_NP_INS_RESISTANCE],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 11 %d",Word_t);
    }
    //添加调试打印
    if (ft_inf->aebs_dwarn[FT_DATA_FC_NP_INS_RESISTANCE]==0)
    {
        log_o(LOG_FOTON," bit  11 ft_inf->aebs_dwarn[FT_DATA_FC_NP_INS_RESISTANCE] 等于 0");
    }
    else 
    {
        log_o(LOG_FOTON," bit  11 ft_inf->aebs_dwarn[FT_DATA_FC_NP_INS_RESISTANCE] 不等于 0");        
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_BAT_HEALTH_STATE],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 12 );//动力电池健康状态（SOH）对应0x531
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BAT_HEALTH_STATE],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 12 (0x531) %d",Byte_t);
    }
    else if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->aebs_dwarn[FT_DATA_PWR_BAT_HEALTH_STATE],FT_INFOCOLLECT_TMOUT) )
   
    {
        FT_GEN_INFOR_SETBIT( bitmap , 12 );//动力电池健康状态 SOH 对应0x534
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->aebs_dwarn[FT_DATA_PWR_BAT_HEALTH_STATE],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 12 (0x534) %d",Byte_t);  
    }    
    
  // 制动能量回收挡位
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_ENERGY_REGEN_RANK_2],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 13 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_ENERGY_REGEN_RANK_2],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 13 %d",Byte_t); 
    }
    else if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->aebs_dwarn[FT_DATA_ENERGY_REGEN_RANK],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 13 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->aebs_dwarn[FT_DATA_ENERGY_REGEN_RANK],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 13 %d",Byte_t); 
    }
    // EBI开关状态 EBI Switch
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->aebs_dwarn[FT_DATA_EBI_SWITCH_STATE],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 14 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->aebs_dwarn[FT_DATA_EBI_SWITCH_STATE],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        //添加调试打印
       // (uint8_t)((dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_EBI_SWITCH_STATE])+0)*1)
       log_o(LOG_FOTON," bit 14 %d",Byte_t); 
    }
    //能量回收标志位 Energy Regeneration State
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->aebs_dwarn[FT_DATA_ENERGY_REGEN_STATE],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 15 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->aebs_dwarn[FT_DATA_ENERGY_REGEN_STATE],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 15 %d",Byte_t); 
    }
    //动力电池系统最大可用能量 Power Battery Max Available Energy
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->aebs_dwarn[FT_DATA_PB_MAX_AVAIL_ENERGY],FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 16 );
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->aebs_dwarn[FT_DATA_PB_MAX_AVAIL_ENERGY],100,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 16 %d",Word_t); 
    }
    //动力电池当前充电类型
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_CHARGE_MODE],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 17 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_CHARGE_MODE],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 17 %d",Byte_t); 
    }
    //电池累积充电电量
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_BMS_TOTAL_CHG_PWR],FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 18 );
        Dword_t = FT_GEN_INFOR_U32_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_BMS_TOTAL_CHG_PWR],0.1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Dword_t ,slen);
       // printf("ptintf函数的打印 bit 18 %u\n",Dword_t);  测试过了这个printf和log_o结果一样
       log_o(LOG_FOTON," bit 18 %u",Dword_t);       
    }
    //电池累积放电电量
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_BMS_TOTAL_DISCHG_PWR],FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 19 );
        Dword_t = FT_GEN_INFOR_U32_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_BMS_TOTAL_DISCHG_PWR],0.1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Dword_t ,slen);
       // printf("ptintf函数的打印 bit 19 %u\n",Dword_t);
       log_o(LOG_FOTON," bit 19 %u",Dword_t);  
    }
    //充放电枪连接状态
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_EX_CHRAGE_GUN_CONECTST],FT_INFOCOLLECT_TMOUT))//0x320
    {
        FT_GEN_INFOR_SETBIT( bitmap , 20 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_EX_CHRAGE_GUN_CONECTST],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 20 %d",Byte_t);  
    }
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_BAT_HEATST],FT_INFOCOLLECT_TMOUT))//0x312
    {
        FT_GEN_INFOR_SETBIT( bitmap , 21 ); //动力电池充电加热状态
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_BAT_HEATST],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 21 %d",Byte_t);  
        
        if( ft_inf->extern_info[FT_DATA_EX_POWER_BAT_HEAT_DUR_DRI] )
        {
            FT_GEN_INFOR_SETBIT( bitmap , 22 ); //动力电池行车加热状态
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_EX_POWER_BAT_HEAT_DUR_DRI],1,0);
            FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
           log_o(LOG_FOTON," bit 22 %d",Byte_t);  
        }
        if( ft_inf->extern_info[FT_DATA_EX_FASt_CHG_CABLE_CONST])
        {
            FT_GEN_INFOR_SETBIT( bitmap , 23 ); //快充充电线连接状态
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_EX_FASt_CHG_CABLE_CONST],1,0);
            FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
           log_o(LOG_FOTON," bit 23 %d",Byte_t);  
        }
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_DCDC_CUR],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 24 );//DCDC输出端电流
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_DCDC_CUR],10,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 24 %d",Word_t);  
    }
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_DCDC_VOL],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 25 );//DCDC输出端电压
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_DCDC_VOL],5,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 25 %d",Byte_t);  
    }


    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->trigger_info[FT_CTRL_MechKey_St],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 27 );//机械开、闭锁信号
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->trigger_info[FT_CTRL_MechKey_St],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 27 %d",Byte_t); 
    }
/*
        if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_DRIVER_DOOR_LOCK_STATE],FT_INFOCOLLECT_TMOUT*30) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 27 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_DRIVER_DOOR_LOCK_STATE],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
    }
*/

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_DOOROPENSW],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 28 );//门碰开关
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_DOOROPENSW],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 28 %d",Byte_t);
    }
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 29 );//SOE1(大电量)
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY],20,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 29 %d",Word_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_EX_SOE2], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 30 );//动力电池可用能量（SOE2）
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_EX_SOE2], 100, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 30 %d",Word_t);
    }
// 添加调试
#if 0
        if(ft_inf->extern_info[FT_DATA_EX_SOE2]== 0)
        {
         log_o(LOG_FOTON," bit 30,extern_info[FT_DATA_EX_SOE2] 值为零的出错的",Word_t);
        }
        else if ((!ft_infocollect_get_dbc_data_tm_diff(ft_inf->extern_info[0x85],1000)) != 1  )
        {

             log_o(LOG_FOTON,"bit 30, ft_infocollect_get_dbc_data_tm_diff 函数返回值不为0出错的",Word_t);

        }
#endif

     if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_ACCM_CMPSROPVOL],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 31 );//空调压缩机工作电压
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_ACCM_CMPSROPVOL],0.25,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 31 %d",Byte_t);
    }

    

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_ACCM_CMPSROPRNT],FT_INFOCOLLECT_TMOUT) )
    { 
        FT_GEN_INFOR_SETBIT( bitmap , 32 );//空调压缩机工作电流1 0x18FFBD58
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_ACCM_CMPSROPRNT],10,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 32 %d",Byte_t);
    }


    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_AC_COMPRESSOR_CURRENT],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 32 );//空调压缩机工作电流2  0x311
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_AC_COMPRESSOR_CURRENT],10,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 32 %d",Byte_t);
    }


    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_ACCM_CMPSRSTS],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 33 );//空调压缩机工作状态
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_ACCM_CMPSRSTS],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 33 %d",Byte_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_VCU_VEHWEIGHT],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 34 );//VCU检测车重模式 0x212
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_VCU_VEHWEIGHT],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 34 %d",Byte_t);
    }


    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->trigger_info[FT_CTRL_PEPS_POWERMODE],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 36 );//低压电源状态 VDCU_0x102500EF
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->trigger_info[FT_CTRL_PEPS_POWERMODE],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 36 %d",Byte_t);
    }

/*
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_Pure_electric_remaining_driving_range],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 37 );//纯电剩余可行驶里程  
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_Pure_electric_remaining_driving_range],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 37 %d",Word_t);
    }
*/
    
    /*written  by cbd end*/
    if( FT_GEN_INFOR_SIGN_TIMECHECK( ft_inf->vehi.info[FT_VINF_LIBMS_VOL] , FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 39 );//蓄电池电压
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_VOL],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 39 %d",Byte_t);
    }

    /*written  by cbd begin*/

     // 快充枪插座温度 1 2 号
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_GUN_TMP_1], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 42 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_GUN_TMP_1], 1, 40);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 42 1号快充枪插座温度 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_GUN_TMP_2], 1, 40);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 42 2号快充枪插座温度%d",Byte_t);
    }
    
    // DCDC温度
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_DCDCTMP], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 43 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_DCDCTMP], 1, 40);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 43 %d",Byte_t);
    }

    // 制动踏板开度
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_BRAKE_PEDAL_POS], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 48 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BRAKE_PEDAL_POS], 2.5, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 48 %d",Byte_t);
    }

    // MCU使能命令
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_MCU_ENABLE_COMMAND_210], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 51 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MCU_ENABLE_COMMAND_210], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 51 MCU使能命令210 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_Active_DISCHARGE_COMMAND_210], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 51 主动放电指令210 %d",Byte_t);
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_TMSOLL_COMMAND_210], 2, 1500);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 51 驱动电机目标转矩指令210 %d",Word_t);
    }

    // MCU使能命令211
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_MCU_ENABLE_COMMAND_211], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 52 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MCU_ENABLE_COMMAND_211], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 52 MCU使能命令211 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_Active_DISCHARGE_COMMAND_211], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 52 主动放电指令211 %d",Byte_t);
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_TMSOLL_COMMAND_211], 2, 10000);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 52 驱动电机目标转矩指令211 %d",Byte_t);
    }
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_MOTOR_WORKMODE_COMMAND], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 53 );//驱动电机工作模式命令
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MOTOR_WORKMODE_COMMAND], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 53 %d",Byte_t);
    }
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_CRUISE_FLAG], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 54 );//巡航标志位
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_CRUISE_FLAG], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 54 %d",Byte_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_HILLSTART_ASSIST_ENABLE], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 55 );//坡起辅助功能使能指令
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_HILLSTART_ASSIST_ENABLE], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 55 %d",Byte_t);
    }
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_DRIVE_MODE], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 56 );//驾驶模式
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_DRIVE_MODE], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 56 %d",Byte_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_VCU_VEHWEIGHT], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 57 );//VCU检测车重
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_VCU_VEHWEIGHT], 10, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 57 %d",Word_t);
    }
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_VCU_FAULT_LEVEL], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 58 );//VCU故障处理等级
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_VCU_FAULT_LEVEL], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 58 %d",Byte_t);
    }
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_BATTERY_VOLTAGE2], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 59 );//蓄电池电压2
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BATTERY_VOLTAGE2], 100, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 59 %d",Word_t);
    }

     if (ft_inf->extern_info[FT_DATA_BATTERY_VOLTAGE2]==0)
    {
        log_o(LOG_FOTON," bit 59  ft_inf->extern_info[FT_DATA_BATTERY_VOLTAGE2] 等于0");
    }
    else 
    {
        log_o(LOG_FOTON," bit 59  ft_inf->extern_info[FT_DATA_BATTERY_VOLTAGE2] 不等于0");
    }


    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_VCU_FAULT_LEVEL], FT_INFOCOLLECT_TMOUT ) )//0x214  WG1027
    {
        FT_GEN_INFOR_SETBIT( bitmap , 60 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_VCU_FAULT_LEVEL], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 60 %d",Byte_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_MOTOR_INLET_TEMP], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 61 );//电机进水口温度
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MOTOR_INLET_TEMP], 1, 40);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 61 %d",Byte_t);
    }
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_BATTHEAT_ACTIST], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 62 );//预约加热功能当前状态
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BATTHEAT_ACTIST], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 62 %d",Byte_t);
    }
    

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_VEHICLE_STATE], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 63 );//整车State状态（状态机编码）
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_VEHICLE_STATE], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 63 %d",Word_t);
    }
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->bigdata_warn[0][FT_BWINF_MCUSPEED], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 64 );//MCU车速
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->bigdata_warn[0][FT_BWINF_MCUSPEED], 256 , 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 64 %d",Word_t);
    }
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_MCU_LOWV_WAKEUP_CMD], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 65 );//MCU低压唤醒指令
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MCU_LOWV_WAKEUP_CMD], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 65 %d",Byte_t);
    }
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_BMS_LOWV_WAKEUP_CMD], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 66 );//BMS低压唤醒指令
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BMS_LOWV_WAKEUP_CMD], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 66 %d",Byte_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_OBC_LOWV_WAKEUP_CMD], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 67 );//OBC低压唤醒指令
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_OBC_LOWV_WAKEUP_CMD], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 67 %d",Byte_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_REMOTE_WAKEUP_SIG], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 68 );//远程唤醒信号
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_REMOTE_WAKEUP_SIG], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 68 %d",Byte_t);
    }
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_DCDC_LOWV_WAKEUP_CMD], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 69 );//DCDC低压唤醒指令
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_DCDC_LOWV_WAKEUP_CMD], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 69 %d",Byte_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_ON_WAKEUP_STATE], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 70 );//ON挡唤醒信号状态
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_ON_WAKEUP_STATE], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 70 %d",Byte_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_FASTCHARGE_WAKEUP_STATE], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 71 );//快充唤醒信号状态
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_FASTCHARGE_WAKEUP_STATE], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 71 %d",Byte_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_AIRBAG_CRASH_FLAG], FT_INFOCOLLECT_TMOUT  ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 72 );//气囊碰撞标志位
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_AIRBAG_CRASH_FLAG], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 72 %d",Byte_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_CANACTIVE_STOPST], FT_INFOCOLLECT_TMOUT  ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 73 );//请求CAN激活报文停止信号
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_CANACTIVE_STOPST], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 73 %d",Byte_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_SLOWCHARGE_WAKEUP_STATE], FT_INFOCOLLECT_TMOUT  ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 74 );//慢充唤醒信号状态
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_SLOWCHARGE_WAKEUP_STATE], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 74 %d",Byte_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_VEHICLE_MODE], FT_INFOCOLLECT_TMOUT  ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 75 );//整车模式
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_VEHICLE_MODE], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 75 %d",Byte_t);
    }

    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_TRANSMISSION_MODE1], FT_INFOCOLLECT_TMOUT  ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 76 );//Transmission Mode 1
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_TRANSMISSION_MODE1], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 76 %d",Byte_t);
    }
    
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_TRANSMISSION_MODE2], FT_INFOCOLLECT_TMOUT  ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 77 );// Transmission Mode 2
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_TRANSMISSION_MODE2], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 77 %d",Byte_t);
    }


     
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_OBC_WORK_COMMAND], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 78 );// 车载充电机工作指令
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_OBC_WORK_COMMAND], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 78 %d",Byte_t);
    }
    

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_FUELCELL_START_SIG], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 79 ); // 燃料电池启动信号
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_FUELCELL_START_SIG], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 79 %d",Byte_t);
    }
    
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_PTC_POWER], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 80 );// PTC 功率值
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_PTC_POWER], 0.02 , 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 80 %d",Byte_t);
    }
    
   
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_FAN_DCAC_ENABLE_CMD], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 81 ); // 风扇DCAC使能命令
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_FAN_DCAC_ENABLE_CMD], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 81 %d",Byte_t);
    }
    
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_DCDC_ENABLE_CMD], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 82 );// DC/DC使能指令
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_DCDC_ENABLE_CMD], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 82 %d",Byte_t);
    }
    
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_VACUUMPUMP_ENABLE], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 83 );// 真空泵使能
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_VACUUMPUMP_ENABLE], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 83 %d",Byte_t);
    }
    
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_BRAKE_DCAC_ENABLE_CMD], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 84 );// 制动DCAC使能命令
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BRAKE_DCAC_ENABLE_CMD], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 84 %d",Byte_t);
    }
    
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_STEER_DCAC_ENABLE_CMD], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 85 );// 转向DCAC使能命令
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_STEER_DCAC_ENABLE_CMD], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 85 %d",Byte_t);
    }
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_RADIATOR_OUTLET_TEMP], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 86 );//散热器出口温度
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_RADIATOR_OUTLET_TEMP], 10, 40);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 86 %d",Word_t);
    }
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_MOTOR_OUTLET_TEMP], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 87 );//电机出水温度
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MOTOR_OUTLET_TEMP], 1, 40);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 87 %d",Byte_t);
    }
    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_MOTOR_INLET_TEMP2], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 88 );//电机进水温度
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MOTOR_INLET_TEMP2], 1, 40);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 88 %d",Byte_t);
    }
    
    //0x512
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_BATTERY_INLET_TEMP], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 89 );//动力电池入水口温度值
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BATTERY_INLET_TEMP], 1, 40);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 89 %d",Byte_t);
    }

    //0x512
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_COOL_REQ_INPUT], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 90 );//制冷请求输入
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_COOL_REQ_INPUT], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 90 %d",Byte_t);
    }

    //0x512
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_HEAT_REQ_INPUT], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 91 );//制热请求输入
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_HEAT_REQ_INPUT], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 91 %d",Byte_t);
    }

    //0x512
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_HANDBRAKE], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 92 );//手刹开关状态
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_HANDBRAKE], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 92 %d",Byte_t);
    }

    //0x220
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_MOTOR_WORKMODE_220], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 93 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MOTOR_WORKMODE_220], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 93 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MCU_TERMINAL_FAULT_LEVEL_220], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 93 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MOTOR_SYS_FAULT_LEVEL_220], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 93 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MCU_ENABLE_STATE_220], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 93 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MCU_ACTIVE_DISCHARGE_STATE_220], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 93 %d",Byte_t);
    }

    //0x225
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_MCU_TERMINAL_FAULT_LEVEL_225], FT_INFOCOLLECT_TMOUT ) )
    {
        //MCU上报终端故障等级225
        FT_GEN_INFOR_SETBIT( bitmap , 94 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MCU_TERMINAL_FAULT_LEVEL_225], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 94 %d",Byte_t);
        //驱动电机系统故障等级225
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MOTOR_SYS_FAULT_LEVEL_225], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 94 %d",Byte_t);
        //驱动电机当前转速225
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->motor[2].info[FT_MINF_SPEED], 1, 20000);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 94 %d",Word_t);
    }
        //调试打印
    if (ft_inf->motor[2].info[FT_MINF_SPEED]==0)
    {
        log_o(LOG_FOTON," bit 94  ft_inf->motor[2].info[FT_MINF_SPEED] 等于0");
    }
    else 
    {
        log_o(LOG_FOTON," bit 94  ft_inf->motor[2].info[FT_MINF_SPEED] 不等于0");
    }

    // 驱动电机2当前状态 0x226
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_MOTOR2_STATE], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 95 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MOTOR2_STATE], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 95 %d",Byte_t);
        //MCU2上报终端故障等级
        if( ft_inf->extern_info[FT_DATA_MCU2_TERMINAL_FAULT_LEVEL] )
        {
            FT_GEN_INFOR_SETBIT( bitmap , 96 );
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MCU2_TERMINAL_FAULT_LEVEL], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
           log_o(LOG_FOTON," bit 96 %d",Byte_t);
        }

        //驱动电机2系统故障等级
        if( ft_inf->extern_info[FT_DATA_MOTOR2_SYS_FAULT_LEVEL] )
        {
            FT_GEN_INFOR_SETBIT( bitmap , 97 );
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MOTOR2_SYS_FAULT_LEVEL], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
           log_o(LOG_FOTON," bit 97 %d",Byte_t);
        }
    }

    //驱动电机相电流（有效值） 0x221
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_MOTOR_PHASE_CURRENT], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 98 );
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MOTOR_PHASE_CURRENT], 100, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 98 %d",Word_t);
    }
    
    //FT_MINF_POWER驱动电机输出功率 0x222
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->motor[0].info[FT_MINF_POWER], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 99 );
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->motor[0].info[FT_MINF_POWER], 2, 1000);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 99 %d",Word_t);
    }
    //驱动电机2输出功率 0x228
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_MOTOR2_OUTPUT_POWER], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 100 );
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MOTOR2_OUTPUT_POWER], 2, 1000);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 100 %d",Word_t);
    }


      //id轴电流 0x224
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_ID_AXIS_CURRENT], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 101 );
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_ID_AXIS_CURRENT], 10, 1500);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 101 %d",Word_t);
    }

    // iq 轴电流 0x224 
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_IQ_AXIS_CURRENT], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 102 );
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_IQ_AXIS_CURRENT], 10, 1500);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 102 %d",Word_t);
    }
    
    // 驱动电机总数 0x229
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_MOTOR_COUNT], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 103 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MOTOR_COUNT], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 103 %d",Byte_t);
    }
    
    // 动力电池负端继电器当前状态 0x230
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_BAT_NEG_RELAY_STATE], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 104 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BAT_NEG_RELAY_STATE], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 104 %d",Byte_t);
    }
    
    // 动力电池故障灯状态 0x230
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_BAT_FAULT_LAMP_STATE], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 105 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BAT_FAULT_LAMP_STATE], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 105 %d",Byte_t);
    }

    // BMS故障等级 0x230
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_BMS_FAULT_LEVEL], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 106 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BMS_FAULT_LEVEL], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 106 %d",Byte_t);
    }
    
    // BMS上报终端故障等级 0x230
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_BMS_TERMINAL_FAULT_LEVEL], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 107 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BMS_TERMINAL_FAULT_LEVEL], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 107 %d",Byte_t);
    }
    
    // 动力电池加热继电器当前状态 0x230
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_BAT_HEAT_RELAY_STATE], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 108 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BAT_HEAT_RELAY_STATE], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 108 %d",Byte_t);
    }
    
    // 高压下电请求（快/慢充专用） 0x230
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_HV_POWERDOWN_REQ], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 109 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_HV_POWERDOWN_REQ], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 109 %d",Byte_t);
    }
    


    // 电芯最高温度 0x232
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_CELL_MAX_TEMP], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 110 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_CELL_MAX_TEMP], 1, 40);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 110 %d",Byte_t);
    }
    
    // 电芯最低温度 0x232
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_CELL_MIN_TEMP], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 111 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_CELL_MIN_TEMP], 1, 40);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 111 %d",Byte_t);
    }
    
    // 最低温度探针ID 0x232
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_CELL_MIN_TEMP_PROBE_ID], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 112 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_CELL_MIN_TEMP_PROBE_ID], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 112 %d",Byte_t);
    }
    
    // 电池单体最高温度探针编号 0x232
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_CELL_MAX_TEMP_PROBE_ID], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 113 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_CELL_MAX_TEMP_PROBE_ID], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 113 %d",Byte_t);
    }
    

    // 单体电芯平均温度 0x234
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 114 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP], 1, 40);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 114 %d",Byte_t);
    }
    
    // 最大放电功率 0x235
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_MAX_DISCHARGE_POWER], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 115 );
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MAX_DISCHARGE_POWER],10,0 );
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 115 %d",Word_t);
    }
    
    // 最大持续再生制动功率 0x235
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_MAX_REGEN_POWER_CONT], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT(bitmap, 116);
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MAX_REGEN_POWER_CONT], 10, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Word_t, slen);
       log_o(LOG_FOTON," bit 116 %d",Word_t);
    }
    
    // 最大瞬时再生制动功率 0x235
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_MAX_REGEN_POWER_INST], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT(bitmap, 117);
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MAX_REGEN_POWER_INST], 10, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Word_t, slen);
       log_o(LOG_FOTON," bit 117 %d",Word_t);
    }
    
    // 液体加热模式请求 0x241
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_LIQUID_HEAT_MODE_REQ], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT(bitmap, 118);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_LIQUID_HEAT_MODE_REQ], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
       log_o(LOG_FOTON," bit 118 %d",Byte_t);
    }
    
    // 0x312
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_POWER_BAT_HEAT_REQ], FT_INFOCOLLECT_TMOUT ) )
    {
        //动力电池加热请求
        FT_GEN_INFOR_SETBIT(bitmap, 119);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_POWER_BAT_HEAT_REQ], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
       log_o(LOG_FOTON," bit 119 %d",Byte_t);
        //动力电池充电请求
        if( ft_inf->vehi.info[FT_VINF_POWER_BAT_CHARING_REQ] )
        {
            FT_GEN_INFOR_SETBIT(bitmap, 120);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_POWER_BAT_CHARING_REQ], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 120 %d",Byte_t);
        }
        //动力电池允许最大充电电流
        if( ft_inf->extern_info[FT_DATA_BAT_MAX_CHARGE_CURRENT] )
        {
            FT_GEN_INFOR_SETBIT(bitmap, 121);
            Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BAT_MAX_CHARGE_CURRENT], 10, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Word_t, slen);
           log_o(LOG_FOTON," bit 121 %d",Word_t);
        }
    }

    // 项目代号
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_PROJECT_CODE], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT(bitmap, 122);
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_PROJECT_CODE], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Word_t, slen);
       log_o(LOG_FOTON," bit 122 %d",Word_t);

        // 软件开发序号
        if( ft_inf->extern_info[FT_DATA_SW_DEV_SEQ] )
        {
            FT_GEN_INFOR_SETBIT(bitmap, 123);
            Dword_t = FT_GEN_INFOR_U32_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_SW_DEV_SEQ], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Dword_t, slen);
           log_o(LOG_FOTON," bit 123 %d",Dword_t);

        }
        // 软件版本号
        if( ft_inf->extern_info[FT_DATA_SW_VERSION] )
        {
            FT_GEN_INFOR_SETBIT(bitmap, 124);
            Dword_t = FT_GEN_INFOR_U32_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_SW_VERSION], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Dword_t, slen);
           log_o(LOG_FOTON," bit 124 %d",Dword_t);
        }
    }

    // CC2故障报警 0x535
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->bigdata_warn[0][FT_BWINF_CC2FAIL], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT(bitmap, 125);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->bigdata_warn[0][FT_BWINF_CC2FAIL], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
       log_o(LOG_FOTON," bit 125 %d",Byte_t);
    }

    // 0x320
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_CHARGER_DC_CURRENT], FT_INFOCOLLECT_TMOUT ) )
    {
        //充电机直流电流
        FT_GEN_INFOR_SETBIT(bitmap, 126);
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_CHARGER_DC_CURRENT], 100, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Word_t, slen);
       log_o(LOG_FOTON," bit 126 %d",Byte_t);
        //充电机直流电压
        if( ft_inf->extern_info[FT_DATA_CHARGER_DC_VOLTAGE] )
        {
            FT_GEN_INFOR_SETBIT(bitmap, 127);
            Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_CHARGER_DC_VOLTAGE], 50, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Word_t, slen);
           log_o(LOG_FOTON," bit 127 %d",Word_t);
        }
        
        //OBC故障等级
        if( ft_inf->extern_info[FT_DATA_OBC_FAULT_LEVEL] )
        {
            FT_GEN_INFOR_SETBIT(bitmap, 128);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_OBC_FAULT_LEVEL], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 128 %d",Byte_t);
        }
    }
    
    // 车载充电机当前状态 0x321
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_OBC_STATE], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT(bitmap, 129);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_OBC_STATE], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
       log_o(LOG_FOTON," bit 129 %d",Byte_t);
    }
    
    //0x511
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_HW_VERSION], FT_INFOCOLLECT_TMOUT ) )
    {
        // 硬件版本
        FT_GEN_INFOR_SETBIT(bitmap, 130);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_HW_VERSION], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
       log_o(LOG_FOTON," bit 130 %d",Byte_t);
        // 程序生成年月
        if( ft_inf->extern_info[FT_DATA_PROD_YEAR_MONTH])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 131);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_PROD_YEAR_MONTH], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 131 %d",Byte_t);
        }
        // 程序生成日 0x551
        if( ft_inf->extern_info[FT_DATA_PROD_DAY])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 132);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_PROD_DAY], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 132 %d",Byte_t);
        }
    }
    
    //  0x371
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_HVDCDC_OUTPUT_VOLTAGE], FT_INFOCOLLECT_TMOUT ) )
    {
        //高压DCDC输出电压
        FT_GEN_INFOR_SETBIT(bitmap, 133);
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_HVDCDC_OUTPUT_VOLTAGE], 10, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Word_t, slen);
       log_o(LOG_FOTON," bit 133 %d",Word_t);
        //高压DCDC输出电流
        if( ft_inf->extern_info[FT_DATA_HVDCDC_OUTPUT_CURRENT] )
        {
            FT_GEN_INFOR_SETBIT(bitmap, 134);
            Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_HVDCDC_OUTPUT_CURRENT], 10, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Word_t, slen);
           log_o(LOG_FOTON," bit 134 %d",Word_t);
        }
    }

    //可加载功率 0x373
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_LOADABLE_POWER],FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT(bitmap, 135);
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_LOADABLE_POWER], 10, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Word_t, slen);
       log_o(LOG_FOTON," bit 135 可加载功率 %d",Word_t);
    }
    //_____________________________________________________________________
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->fuelcell.temp[0], FT_INFOCOLLECT_TMOUT ) )//0x390
    {
        // 燃料电池入堆水温 
        FT_GEN_INFOR_SETBIT(bitmap, 136);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->fuelcell.temp[0], 1, 40);
        FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
       log_o(LOG_FOTON," bit 136 燃料电池入堆水温 %d",Byte_t);
        // 燃料电池出堆水温
        if(ft_inf->fuelcell.temp[1])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 137);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->fuelcell.temp[1], 1, 40);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 137 燃料电池出堆水温 %d",Byte_t);
        }
        // 燃料电池空气流量计检测温度
        if(ft_inf->fuelcell.temp[2])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 138);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->fuelcell.temp[2], 1, 40);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 138 燃料电池空气流量计检测温度 %d",Byte_t);
        }
        //燃料电池冷却风扇1目标占空比
        if(ft_inf->extern_info[FT_DATA_FC_FAN1_DUTY_390])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 139);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_FC_FAN1_DUTY_390], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 139 燃料电池冷却风扇1目标占空比390 %d",Byte_t);   
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_FC_FAN2_DUTY_390], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 139 燃料电池冷却风扇2目标占空比390 %d",Byte_t);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_FC_FAN3_DUTY_390], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 139 燃料电池冷却风扇3目标占空比390 %d",Byte_t);
        }
    }
     //横线中间部分的偏移量CAN矩阵和通信协议有冲突，先放到这里，目前写的是按照矩阵来的。
    //_____________________________________________________________________
    
    // 燃料电池冷却风扇
        if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_FC_FAN1_DUTY_38B], FT_INFOCOLLECT_TMOUT ) )
        {
            FT_GEN_INFOR_SETBIT(bitmap, 140);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_FC_FAN1_DUTY_38B], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 140 燃料电池冷却风扇1目标占空比38B %d",Byte_t);
        
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_FC_FAN2_DUTY_38B], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 140 燃料电池冷却风扇2目标占空比38B %d",Byte_t);
        
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_FC_FAN3_DUTY_38B], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 140 燃料电池冷却风扇3目标占空比38B %d",Byte_t);
        }

        if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_HYDROGEN_REMAIN], FT_INFOCOLLECT_TMOUT ) )// 氢气剩余量 0x391
        {
            FT_GEN_INFOR_SETBIT(bitmap, 141);
            Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_HYDROGEN_REMAIN], 100, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Word_t, slen);
           log_o(LOG_FOTON," bit 141 %d",Word_t);
        }
    

    //0x452
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_BAT_CODE_17], FT_INFOCOLLECT_TMOUT ) )
    {
        // 电池编码左数第17位
        FT_GEN_INFOR_SETBIT(bitmap, 142);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BAT_CODE_17], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
       log_o(LOG_FOTON," bit 142 %d",Byte_t);

        if(ft_inf->extern_info[FT_DATA_BAT_CODE_18])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 143);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BAT_CODE_18], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 143 %d",Byte_t);
        }
        
        
        if(ft_inf->extern_info[FT_DATA_BAT_CODE_19])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 144);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BAT_CODE_19], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 144 %d",Byte_t);
        }
        
        if(ft_inf->extern_info[FT_DATA_BAT_CODE_20])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 145);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BAT_CODE_20], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 145 %d",Byte_t);
        }
        
        if(ft_inf->extern_info[FT_DATA_BAT_CODE_21])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 146);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BAT_CODE_21], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 146 %d",Byte_t);
        }
        
        if(ft_inf->extern_info[FT_DATA_BAT_CODE_22])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 147);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BAT_CODE_22], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 147 %d",Byte_t);
        }
        
        if(ft_inf->extern_info[FT_DATA_BAT_CODE_23])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 148);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BAT_CODE_23], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 148 %d",Byte_t);
        }
        
        if(ft_inf->extern_info[FT_DATA_BAT_CODE_24])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 149);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_BAT_CODE_24], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 149 %d",Byte_t);
        }
    }


    // 0x1F0
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_CURRENT_GEAR], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT(bitmap, 150);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_CURRENT_GEAR], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
       log_o(LOG_FOTON," bit 150 %d",Byte_t);
        // 档位状态
        if( ft_inf->extern_info[FT_DATA_GEAR_STATE] )
        {
            FT_GEN_INFOR_SETBIT(bitmap, 151);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_GEAR_STATE], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 151 %d",Byte_t);
        }
        // 变速箱故障等级
        if(ft_inf->extern_info[FT_DATA_TCU_FAULT_LEVEL])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 152);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_TCU_FAULT_LEVEL], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 152 %d",Byte_t);
        }
        // 换挡请求
        if(ft_inf->extern_info[FT_DATA_SHIFT_REQUEST])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 153);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_SHIFT_REQUEST], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 153 %d",Byte_t);
        }
        //自学习状态
        if(ft_inf->extern_info[FT_DATA_SELF_LEARN_STATE])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 154);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_SELF_LEARN_STATE], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 154 %d",Byte_t);
        }
        //输出轴转速
        if(ft_inf->extern_info[FT_DATA_OUTPUT_SHAFT_SPEED])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 155);
            Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_OUTPUT_SHAFT_SPEED],4,8000);
            FT_GEN_INFOR_CPYINBUFF(sdata, Word_t, slen);
           log_o(LOG_FOTON," bit 155 %d",Word_t);
        }
        if(ft_inf->extern_info[FT_DATA_HILL_SENSOR_FAULT])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 156);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_HILL_SENSOR_FAULT], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 156 %d",Byte_t);
        }
    }

    // 0x1F1
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_TCU_MODE], FT_INFOCOLLECT_TMOUT ) )
    {
        // TCU控制模式
        FT_GEN_INFOR_SETBIT(bitmap, 157);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_TCU_MODE], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
       log_o(LOG_FOTON," bit 157 %d",Byte_t);
        // 坡度信号信息
        if( ft_inf->extern_info[FT_DATA_SLOPE_SIGNAL_INFO] )
        {
            FT_GEN_INFOR_SETBIT(bitmap, 158);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_SLOPE_SIGNAL_INFO], 1, 50);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 158 %d",Byte_t);
        }
        //TCU检测车重
        if(ft_inf->extern_info[FT_DATA_TCU_VEHWEIGHT])
        {
            FT_GEN_INFOR_SETBIT(bitmap, 159);
            Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_TCU_VEHWEIGHT], 1, 0);
            FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
           log_o(LOG_FOTON," bit 159 %d",Byte_t);
        }
    }

    // 取力器状态 0x1F2
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_PTO_STATE], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT(bitmap, 160);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_PTO_STATE], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
       log_o(LOG_FOTON," bit 160 取力器状态 %d",Byte_t);
    }
    /*written  by cbd end*/

    // if( FT_GEN_INFOR_SIGN_TIMECHECK( ft_inf->vehi.info[FT_VINF_BATY_THERMAL_WARN_STM] , FT_INFOCOLLECT_TMOUT ) )//调整到数变
    // {
    //     FT_GEN_INFOR_SETBIT( bitmap , 161 );
    //     Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_BATY_THERMAL_WARN_STM],1,0);
    //     FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
    // }

    //FT_GEN_INFOR_SETBIT( bitmap , 162 );
    //Byte_t = (internal_sig_get_by_id(INTERN_SIG_WAKESRC) & INTERN_WAKESRC_PW_BIT)? 1:0;
    //FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);

    // if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_SLIPPERY_ROAD_WARN_STM], FT_INFOCOLLECT_TMOUT))//调整到数变
    // {
    //     FT_GEN_INFOR_SETBIT( bitmap , 163 );
    //     Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_SLIPPERY_ROAD_WARN_STM],1,0);
    //     FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
    // }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_LIBMS_CHA_REQ],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 164 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_CHA_REQ],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 164 蓄电池补电请求 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_FAU_STA],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 164 蓄电池故障状态 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_RECHARGE_STA],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 164 蓄电池低压锂电池补电状态 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_VOL],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 164 蓄电池电压 %d",Byte_t);

        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_CUR],10,2500);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 164 蓄电池电流 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_SOC],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 164 蓄电池SOC %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_TEMP],1,40);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 164 蓄电池温度 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_SOH],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 164 蓄电池SOH %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_COUNTER],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 164 蓄电池计数器 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_RMTALM_REQ],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 164 蓄电池远程报警请求 %d",Byte_t);
    }
    /*written  by cbd begin*/
     //GPS远程预锁机 0x1CF18007
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_GPS_REMOTE_PRE_LOCK_EQUIP], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT(bitmap, 166);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_GPS_REMOTE_PRE_LOCK_EQUIP], 1 , 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
       log_o(LOG_FOTON," bit 166 GPS远程预锁机 %d",Byte_t);
    }
	else if(FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_GPS_REMOTE_PRE_LOCK_EQUIP1], FT_INFOCOLLECT_TMOUT ) )
	{
        FT_GEN_INFOR_SETBIT(bitmap, 166);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_GPS_REMOTE_PRE_LOCK_EQUIP1], 1 , 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
       log_o(LOG_FOTON," bit 166 GPS远程预锁机CAN1 %d",Byte_t);
	}

    //车辆名称 0x1CF83007
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_VEHICLE_TYPE], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT(bitmap, 167);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_VEHICLE_TYPE], 1 , 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
       log_o(LOG_FOTON," bit 167 车辆名称 %d",Byte_t);
    }
	else if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_VEHICLE_TYPE1], FT_INFOCOLLECT_TMOUT ) )
    {
        FT_GEN_INFOR_SETBIT(bitmap, 167);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_VEHICLE_TYPE1], 1 , 0);
        FT_GEN_INFOR_CPYINBUFF(sdata, Byte_t, slen);
       log_o(LOG_FOTON," bit 167 车辆名称CAN1 %d",Byte_t);
    }
    /*written  by cbd end*/

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_LIBMS_T1],FT_INFOCOLLECT_TMOUT) )
    {
        FT_GEN_INFOR_SETBIT( bitmap , 165 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_T1],1,50);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 165 蓄电池电芯温度1 %d",Byte_t);

        FT_GEN_INFOR_SETBIT( bitmap , 168 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_T2],1,50);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 蓄电池电芯温度2 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_T_MOS],1,50);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 MOS温度 %d",Byte_t);

        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_V_Out],10,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 168 输出外部电压 %d",Word_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_AlarmLowVolt],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 电压过低报警 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_AlarmHighVolt],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 电压过高报警 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_AlarmChgOverCur],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 充电过流故障预警 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_AlarmDischgOverCur],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 放电过流故障报警 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_AlarmChgHighTemp],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 充电高温报警 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_AlarmDischgHighTemp],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 放电高温报警 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_State_ChgMOS],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 充电MOS状态 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_State_DischgMOS],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 放电MOS状态 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_State_HeatMOS],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 加热MOS状态 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_State_HeaterLoop],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 加热回路状态 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_AlarmLowVol_Total],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 总电压低报警 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_AlarmChgLowTemp],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 充电温度低报警 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_AlarmDisChgLowTemp],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 放电温度低报警 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_AlarmHighVol_Total],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 总电压高报警 %d",Byte_t);
        
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_AlarmMOSOverTemp],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 MOS温度高报警 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_AlarmHeat_OverCtrl],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 加热回路控制失效 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_FaultChgMOS],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 充电MOS故障 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_FarltDisChgMOS],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 放电MOS故障 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_Fault_HeatMOS],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 加热MOS故障 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_State_Work],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 168 系统工作状态 %d",Byte_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_LIBMS_V1],FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 169 );
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_V1],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 169 1号单体电压 %d",Word_t);
        Word_t =  FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_V2],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 169 2号单体电压 %d",Word_t);
        Word_t =  FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_V3],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 169 3号单体电压 %d",Word_t);
        Word_t =  FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_V4],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 169 4号单体电压 %d",Word_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK( ft_inf->vehi.info[FT_VINF_LIBMS_V5] , FT_INFOCOLLECT_TMOUT ))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 170 );
        Word_t =  FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_V5],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 170 5号单体电压 %d",Word_t);
        Word_t =  FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_V6],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 170 6号单体电压 %d",Word_t);
        Word_t =  FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_V7],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 170 7号单体电压 %d",Word_t);
        Word_t =  FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_V8],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 170 8号单体电压 %d",Word_t);
    }

    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_LIBMS_AlarmDarkCur_ERR] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 171 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET( ft_inf->vehi.info[FT_VINF_LIBMS_AlarmDarkCur_ERR], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 171 静态电流异常提醒 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_LIBMS_AlarmPWR_OFF],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 171 断电保护提醒 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_AlarmLowSOC],1,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 171 SOC低报警%d",Byte_t);
    }
 
    /*written  by cbd begin*/
    /* 
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_VOLTAGE] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 178 );
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET( ft_inf->vehi.info[FT_VINF_VOLTAGE], 10, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 178 动力电池内部总电压V1 %d",Word_t);
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_CURRENT],10,3000);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 178  动力电池充/放电电流 %d",Word_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->aebs_dwarn[FT_DATA_BMS_SINGLE_CHE_PWD] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 179 );//已充电能量(单次)
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET( ft_inf->aebs_dwarn[FT_DATA_BMS_SINGLE_CHE_PWD], 10, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 179 %d",Word_t);
    }
 
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VIN_Lithium_BATTERIES_RECHARGE_STA] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 180 );//低压蓄电池补电状态- LiBMS电池
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET( ft_inf->vehi.info[FT_VIN_Lithium_BATTERIES_RECHARGE_STA], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 180 %d",Byte_t);
    }
*/  
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_VOLTAGE] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 178 );
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET( ft_inf->vehi.info[FT_VINF_VOLTAGE], 10, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 178 动力电池内部总电压V1 %d", Word_t);
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_CURRENT], 10, 3000);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 178 动力电池充/放电电流 %d", Word_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->aebs_dwarn[FT_DATA_BMS_SINGLE_CHE_PWD] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 179 );//已充电能量(单次)
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET( ft_inf->aebs_dwarn[FT_DATA_BMS_SINGLE_CHE_PWD], 10, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 179 %d", Word_t);
    }
	
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_LI_BAT_ST] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 180 );//锂电池低压蓄电池补电状态
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET( ft_inf->vehi.info[FT_VINF_LI_BAT_ST], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 180 %d", Byte_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_VDCU_BAT_ST] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 181 );//铅酸电池低压蓄电池补电状态
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET( ft_inf->vehi.info[FT_VINF_VDCU_BAT_ST], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
       log_o(LOG_FOTON," bit 181 %d", Byte_t);
    }
	
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_Vehicle_Power_consumption] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 182 );
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET( ft_inf->vehi.info[FT_VINF_Vehicle_Power_consumption], 10, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 182 2 整车耗电量 %d",Word_t);
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_EngRecovery_Power_accumulation],10,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 182 2 能量回收电量%u %f",Word_t, (dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_EngRecovery_Power_accumulation])));
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_Driving_Power_consumption] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 183 );
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET( ft_inf->vehi.info[FT_VINF_Driving_Power_consumption], 10, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 183 1 %d",Word_t);
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_Appliance_Power_consumption],10,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 183 2 %d",Word_t);
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_TM_Power_consumption],10,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 183 3 %d %f",Word_t, (dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_TM_Power_consumption])));
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_V2X_Power_consumption],10,0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
       log_o(LOG_FOTON," bit 183 4 %d",Word_t);
       log_o(LOG_FOTON," bit bitmap[22] %x",bitmap[22]);
    }
/*
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_N_TEMPFL] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 188 );
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET( ft_inf->vehi.info[FT_VINF_N_TEMPFL], 1, 60);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET( ft_inf->vehi.info[FT_VINF_N_TEMPFR], 1, 60);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET( ft_inf->vehi.info[FT_VINF_N_TEMPRL], 1, 60);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET( ft_inf->vehi.info[FT_VINF_N_TEMPRR], 1, 60);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET( ft_inf->vehi.info[FT_VINF_N_PRESSUREFL], 1/2.75, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET( ft_inf->vehi.info[FT_VINF_N_PRESSUREFR], 1/2.75, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET( ft_inf->vehi.info[FT_VINF_N_PRESSURERL], 1/2.75, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET( ft_inf->vehi.info[FT_VINF_N_PRESSURERR], 1/2.75, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
    }
*/
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_Fast_Charge_BMS_Charger_Handshake_Status] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 190 ); //快充BMS与快充桩握手状态
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET( ft_inf->extern_info[FT_DATA_Fast_Charge_BMS_Charger_Handshake_Status], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
           //调试
        log_o(LOG_FOTON," bit 190 1 %d",Byte_t);

        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_Timed_heating_mode],1,0);//定时加热状态
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        log_o(LOG_FOTON," bit 190 2 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_Liquid_Cooling_Heating_System_Mode_Request],1,0);//液冷/液热系统工作模式请求
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        log_o(LOG_FOTON," bit 190 3 %d",Byte_t);     
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_Max_Allow_Power_Batt_Charge_Terminal_Vol],50,0);//动力电池允许最高充电端电压
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
        log_o(LOG_FOTON," bit 190 4 %d",Byte_t);        
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_Fast_Charge_BMS_Station_Param_Config_Stat],1,0); //快充BMS与快充桩参数配置状态
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        log_o(LOG_FOTON," bit 190 5 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_Scheduled_heating_request],1,0);//定时加热请求
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        log_o(LOG_FOTON," bit 190 6 %d",Byte_t);
    }



    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->motor[FT_MINF_STATE >> 8].info[FT_MINF_STATE & 0xff] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 191 ); //驱动电机当前状态225
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET( ft_inf->motor[FT_MINF_STATE >> 8].info[FT_MINF_STATE & 0xff], 1, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        log_o(LOG_FOTON," bit 191 1 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_Drive_Motor_Current_working_mode_225],1,0);//驱动电机当前工作模式225
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        log_o(LOG_FOTON," bit 191 2 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MCU_control_response_mode_225],1,0);//MCU控制响应模式225
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        log_o(LOG_FOTON," bit 191 3 %d",Byte_t);       
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->motor[FT_MINF_TORQUE >> 8].info[FT_MINF_TORQUE & 0xff],2,10000);//驱动电机当前转矩225
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
        log_o(LOG_FOTON," bit 191 4 %d",Word_t);         
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_MCU_enable_status],1,0); //MCU使能状态（对VCU使能MCU的反馈）225
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        log_o(LOG_FOTON," bit 191 5 %d",Byte_t);
    }

  
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_Oil_pump_motor_speed] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 193 ); //油泵电机转速
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET( ft_inf->extern_info[FT_DATA_Oil_pump_motor_speed], 0.5, 0);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
        log_o(LOG_FOTON," bit 193 1 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_Electric_oil_pump_fault_code],1,0);//电动油泵故障码
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        log_o(LOG_FOTON," bit 193 2 %d",Byte_t);
    }

    
    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_DC_Busbar_Actual_Current_Value] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 194 ); //直流母线电流实际测量值
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET( ft_inf->extern_info[FT_DATA_DC_Busbar_Actual_Current_Value], 10, 1000);
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
        log_o(LOG_FOTON," bit 194 %d",Byte_t);
    }


    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->motor[FT_MINF_MCUTMP >> 8].info[FT_MINF_MCUTMP & 0xff] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 195 ); //驱动电机控制器IGBT温度
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->motor[FT_MINF_MCUTMP >> 8].info[FT_MINF_MCUTMP & 0xff],1,40);
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        log_o(LOG_FOTON," bit 195 1 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->motor[FT_MINF_MOTTMP >> 8].info[FT_MINF_MOTTMP & 0xff],1,40);//驱动电机温度
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        log_o(LOG_FOTON," bit 195 2 %d",Byte_t);
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_Initial_rotation_angle],1,0);//旋变初始角度
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
        log_o(LOG_FOTON," bit 195 3 %d",Word_t);
    }

    

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_Max_driv_torque_of_the_motor] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 196 ); //驱动电机最大驱动转矩
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_Max_driv_torque_of_the_motor],2,1500);//驱动电机最大驱动转矩
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
        log_o(LOG_FOTON," bit 196 1 %d",Word_t);
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_Max_break_torque_of_the_motor],2,1500);//驱动电机最大制动转矩
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
        log_o(LOG_FOTON," bit 196 2 %d",Word_t);
    }

    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_MINF_VOLTAGE] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 197 ); //直流母线电压
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->motor[FT_MINF_VOLTAGE >> 8].info[FT_MINF_VOLTAGE & 0xff] ,10,0);//直流母线电压
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
        log_o(LOG_FOTON," bit 197 1 %d",Word_t);
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->motor[FT_MINF_CURRENT >> 8].info[FT_MINF_CURRENT & 0xff],10,1000);//直流母线电流
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
        log_o(LOG_FOTON," bit 197 2 %d",Word_t);
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_Huichuan_Fault_Code],1,0);//汇川故障码
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
        log_o(LOG_FOTON," bit 197 3 %d",Word_t);
    }


    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->vehi.info[FT_VINF_SHIFT] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 198 ); //策略档位信号
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->vehi.info[FT_VINF_SHIFT],1,0);//策略档位信号
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        log_o(LOG_FOTON," bit 198  %d",Byte_t);
    }


    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_DC_DC_input_terminal_voltage] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 199 ); //DC/DC输入端电压
        Word_t = FT_GEN_INFOR_U16_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_DC_DC_input_terminal_voltage],10,0);//DC/DC输入端电压
        FT_GEN_INFOR_CPYINBUFF(sdata , Word_t ,slen);
        log_o(LOG_FOTON," bit 199  %d",Word_t);
    }


    if( FT_GEN_INFOR_SIGN_TIMECHECK(ft_inf->extern_info[FT_DATA_Project_Number] , FT_INFOCOLLECT_TMOUT))
    {
        FT_GEN_INFOR_SETBIT( bitmap , 200 ); //项目号
        Dword_t = FT_GEN_INFOR_U32_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_Project_Number],1,0);//项目号
        FT_GEN_INFOR_CPYINBUFF(sdata , Dword_t ,slen);
        log_o(LOG_FOTON," bit 200  1 %d",Dword_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_supplier_code],1,0);//供应商代码
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        log_o(LOG_FOTON," bit 200  2 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_software_code_year],1,0);//软件代码-年
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        log_o(LOG_FOTON," bit 200  3 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_software_code_month],1,0);//软件代码-月
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        log_o(LOG_FOTON," bit 200  4 %d",Byte_t);
        Byte_t = FT_GEN_INFOR_U8_SIGNVALUE_GET(ft_inf->extern_info[FT_DATA_software_code_day],1,0);//软件代码-日
        FT_GEN_INFOR_CPYINBUFF(sdata , Byte_t ,slen);
        log_o(LOG_FOTON," bit 200  5 %d",Byte_t);
    }
    int temp_ceshi=8848;
    if( !(temp_ceshi=foton_dm1_sa_pack( 0x33 ,sdata+slen , 28)) )//0x18FECA33   sa = 0x33   参数3是28是因为172-177位图的信号值占用28字节的空间,
                                                   //172-177位图的信号这里打包了，DBC当中不用写这个ID为0x18FECA33 报文的
    {                                               //这里的sdata+slen参数代表着对于sdata这个数组当前数据填充到的位置，28是填充这几个信号值所需的字节数/偏移量
        log_o(LOG_FOTON," bit foton_dm1_sa_pack 返回值为 %d",temp_ceshi); 
        FT_GEN_INFOR_SETBIT( bitmap , 172 );
        FT_GEN_INFOR_SETBIT( bitmap , 173 );
        FT_GEN_INFOR_SETBIT( bitmap , 174 );
        FT_GEN_INFOR_SETBIT( bitmap , 175 );
        FT_GEN_INFOR_SETBIT( bitmap , 176 );
        FT_GEN_INFOR_SETBIT( bitmap , 177 );
        FT_GEN_INFOR_SETBIT( bitmap , 178 );
        log_o(LOG_FOTON," bit 172-178 set");
        slen += 28; //slen 是要上报的数据的长度
    }
    log_o(LOG_FOTON," bit foton_dm1_sa_pack 返回值为 %d",temp_ceshi); 
    
    sdata[ex_pos] = (slen - ex_pos - 2 ) >> 8;
    sdata[ex_pos+1] = (slen - ex_pos - 2 );

    uint16_t ulen = slen - 15;
    sdata[w_pos++] = ulen >> 8;
    sdata[w_pos++] = ulen;
    AEBS_DWARN_LOCK();
    ft_aebs_dwarn_pack_t *rpt;    //cbd:这个是一个结构体
    rpt = ft_aebs_dwarn_get_unuse_node(&ft_aebs_dwarn_realtm_lst,node_insert_before);
    memcpy(rpt->data,sdata,slen);
    rpt->len = slen;
    rpt->ack = 0;
    rpt->flowid = flowid;
    rpt->cust_msgid = FT_CANDATA_REPORT_MSGID;
    rpt->dir = 0xFE;
    AEBS_DWARN_UNLOCK();

    return 0;
}

extern uint8_t ft_get_chg_confirmed_state(void);
extern void ft_reset_chg_confirmed_state(void);

int ft_charge_info_collect_report(ft_stat_t *state)
{
    static int current_charge_time = 0; /* seconds */
    static int charge = 0;

    if(!ft_inf)
    {
        return -1;
    }

    charge = ft_inf->vehi.info[FT_VINF_CHARGE] ? 
    (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_CHARGE],FT_INFOCOLLECT_TMOUT) ? ft_get_chg_confirmed_state() :0x0): 0x0;

    if(charge == 0x01)
    {
        current_charge_time += 10;
    }
    else
    {
        current_charge_time = 0;
    }
    ft_general_info_report(state, current_charge_time, charge);
    return 0;
}

static uint32_t ft_aebs_dwarn_8401(int flowid)
{
    uint32_t len = 0;
    uint32_t param_count = 0;
    uint32_t param_cnt_offset = 0;
    int w_pos = 0,data_len = 0;
    ft_aebs_dwarn_pack_t *rpt;

    char tmpbuffer[256] = {0};
    unsigned int length = 0;
    unsigned int i,j,k,m;
    unsigned char i_bcd[FT_PTF_CONFIG_WORD_LENGTH] = {0};
    unsigned int  i_bcd_len;

    uint32_t cfglen = 1;
    uint8_t  ccs_switch = 0, v2g_switch = 0;
    char plat[FT_PTF_CONFIG_WORD_LENGTH];
    memset(plat , 0 ,FT_PTF_CONFIG_WORD_LENGTH );
    unsigned int plat_len = FT_PTF_CONFIG_WORD_LENGTH;
    AEBS_DWARN_LOCK();
    rpt = ft_aebs_dwarn_get_unuse_node(&ft_aebs_dwarn_realtm_lst,node_insert_before);
    len = ft_aebs_dwarn_pack_head_abstime(rpt->data,flowid);

    rpt->data[len++] = 0x84;
    rpt->data[len++] = 0x01;                //�?定义消息ID

    w_pos = len;
    len += 2;
    param_cnt_offset = len;
    rpt->data[len++] = param_count;  //参数总数
    data_len ++;

    //0xF002
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x02;  
    memset(tmpbuffer,0,sizeof(tmpbuffer));
    i = sizeof(tmpbuffer); 
    cfg_get_para(PARA_CFG_ID_FTZK_SW_VERSION, &tmpbuffer, &i);
    i = strlen(tmpbuffer);
    rpt->data[len++] = i;
    strcpy((char *)(rpt->data+len), tmpbuffer);
    len += i;
    data_len += ( 3 + i);
    log_i(LOG_FOTON,"F002 i=%d data=%s",i,tmpbuffer);

    //0xF003
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x03;  
    memset(tmpbuffer,0,sizeof(tmpbuffer));
    i = sizeof(tmpbuffer); 
    cfg_get_para(PARA_CFG_ID_FTZK_HW_VERSION, &tmpbuffer, &i);
    i = strlen(tmpbuffer);
    rpt->data[len++] = i;
    strcpy((char *)(rpt->data+len), tmpbuffer);
    len += i;
    data_len += ( 3 + i);
    log_i(LOG_FOTON,"F003 i=%d data=%s",i,tmpbuffer);

    cfg_get_para(CFG_ITEM_CCS_FUNC_SWITCH, &ccs_switch, &cfglen);
    //0xF00A
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x0A;
    rpt->data[len++] = 1;
    rpt->data[len++] = ccs_switch & 0x01;
    data_len += 4;
    log_o(LOG_FOTON," 8401 reporting ccs_switch %u ,flowid %d", ccs_switch, flowid);
	
    //0xF00B
    param_count++;
    rpt->data[len++] = 0xF0;    
    rpt->data[len++] = 0x0B;  
    memset(tmpbuffer,0,sizeof(tmpbuffer));
    i = sizeof(tmpbuffer);  
    j = file_exists(XML_CFG_BUS_FILE);
    k = cfg_get_para(CFG_ITEM_XML_FILE_VERSION, (void *)tmpbuffer, &i);
    i = strlen(tmpbuffer);
    if((i >= 61) && j && (k == 0))  //VIN[17]+TERMID[12]+XMLVER[32] [20241106]
    {   //CarXMLVersion //nzj [CARXML_STEP1:up_0x8401_0xF00B]
        log_o(LOG_FOTON, "cfg get xml version length:%d data:%X",i,tmpbuffer[60]);
            length = 32;
            rpt->data[len++] = length;
        for(m = 0; m < i-length; m++)
        {
            if(((tmpbuffer[m+length]=='.')&&(tmpbuffer[m+1+length]=='x')&&(tmpbuffer[m+2+length]=='m'))&&(tmpbuffer[m+3+length]=='l')){
                break;
            }
        }
        log_o(LOG_FOTON, "cfg get xml m=%d",m);
        memcpy(&rpt->data[len],&tmpbuffer[m],length);
            len += length;
            data_len += (3 + length);
    }else{
        length = 1;    //1/32
        rpt->data[len++] = length;
        memset(&rpt->data[len],0x30,length);
        len += length;
        data_len += 3 + length;
        log_e(LOG_FOTON, "get xml version fail,strlen=%d,exitst=%d,getparam=%d,len=%d",i,j,k,length);
    }
	
	//0xF00C
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x0C;  
    rpt->data[len++] = FT_PTF_CONFIG_WORD_LENGTH;     //platform length 80
    memset(tmpbuffer,0,sizeof(tmpbuffer));
    plat_len = FT_PTF_CONFIG_WORD_LENGTH;
    cfg_get_eol_para ( EOL_CFG_ITEM_PLATFORM_CAHR , tmpbuffer , &plat_len);
    str2hex(tmpbuffer,plat_len*2,(unsigned char*)plat,FT_PTF_CONFIG_WORD_LENGTH);
    log_o(LOG_FOTON, "L5_F003 [0]=%X [9]=%X [79]=%X",plat[0],plat[9],plat[79]);
    memcpy((rpt->data)+len , plat , FT_PTF_CONFIG_WORD_LENGTH );
    len+=FT_PTF_CONFIG_WORD_LENGTH; 
    data_len+=(3+FT_PTF_CONFIG_WORD_LENGTH);

    //0xF00D
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x0D;
    i = gps_atgm_get_hwinfo( plat, 20);
    rpt->data[len++] = i;
    memcpy( (rpt->data)+len , plat , i);
    len += i;
    data_len += (3 + i);

    //0xF00E
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x0E;
    i = gps_atgm_get_serial( plat, 20);

    i_bcd_len = i/2+i%2;
    string2bcd( plat ,i , i_bcd , i_bcd_len);

    rpt->data[len++] = i_bcd_len;
    memcpy( (rpt->data)+len , i_bcd , i_bcd_len);
    len += i_bcd_len;
    data_len += (3 + i_bcd_len);

    //0xF00F
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x0F;  
    rpt->data[len++] = FT_SPE_DOWN_SWITCH_SIZE;
    i = FT_SPE_DOWN_SWITCH_SIZE;
    cfg_get_para(CFG_ITEM_SPE_EVENT_SWITCH, tmpbuffer , &i);
    memcpy((rpt->data)+len , tmpbuffer , FT_SPE_DOWN_SWITCH_SIZE );
    len+=FT_SPE_DOWN_SWITCH_SIZE; 
    data_len+=(3+FT_SPE_DOWN_SWITCH_SIZE);


    //0xF010
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x10;  
    rpt->data[len++] = 1; 
    rpt->data[len++] = 0x09;

    data_len+=(3+1);

    //0xF011
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x11;  
    rpt->data[len++] = 1; 
    rpt->data[len++] = 1; 
    data_len+=(3+1);
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x12;
    len+=tsp_get_data_bluetooth( (rpt->data)+len,BT_KEY_HWDEVICESN);
    data_len = 2 + len; 
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x13;
    len+=tsp_get_data_bluetooth( (rpt->data)+len,BT_KEY_SEARCHNUMBER);
    data_len = 2 + len; 
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x14;
    len+=tsp_get_data_bluetooth( (rpt->data)+len,BT_KEY_BLEMACADDRESS);
    data_len = 2 + len; 
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x15;
    len+=tsp_get_data_bluetooth( (rpt->data)+len,BT_KEY_DKSECUNITLD);
    data_len = 2 + len; 
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x16;
    len+=tsp_get_data_bluetooth( (rpt->data)+len,BT_KEY_PUBKEY);
    data_len = 2 + len; 

    // //安全芯片 ID
    // param_count++;
    // rpt->data[len++] = 0xF0;
    // rpt->data[len++] = 0x15;
    // rpt->data[len++] = inst_se_get_seid_len();
    // len+=inst_se_get_seid( (rpt->data)+len );
    // data_len = 2 + len; 

    // //公钥
    // param_count++;
    // rpt->data[len++] = 0xF0;
    // rpt->data[len++] = 0x16;
    // rpt->data[len++] = inst_se_get_pubkey_len();
    // len+=inst_se_get_pubkey( (rpt->data)+len);
    // data_len = 2 + len; 

    //0xF017
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x17;
    rpt->data[len++] = 1;   //1 byte
    rpt->data[len++] = 0x32; //ft_get_cartype();
	data_len+=(3+1);
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x1E;
    rpt->data[len++] = 1;   //1 byte
    cfg_get_para(CFG_ITEM_V2G_SWITCH, &v2g_switch, &cfglen);
    rpt->data[len++] = v2g_switch & 0x01;
	data_len+=(3+1);

    rpt->data[param_cnt_offset] = param_count;  //renew
	rpt->data[w_pos++] = data_len>>8;
	rpt->data[w_pos++] = data_len;

	rpt->len = len;

	rpt->ack = 0;
	rpt->flowid = flowid;
	rpt->cust_msgid = 0x8401;
	rpt->dir = 0xFE;

    AEBS_DWARN_UNLOCK();

	return 0;
}

// 获取SDK版本 返回值为 SDK 版本长度
unsigned int get_SDK_version(unsigned char * buf, unsigned int *slen)
{
  unsigned int version_inf_len = 0 ;
  char ver[1024] = {0};
  *slen = 0;
  if(ioTSecuSrv_version(ver) == 0)
  {
    version_inf_len = strlen(ver);
    //printf("\033[32m PKI >> ioTSecuSrv get version buf is:%s ,len is: %d\033[0m \n",ver,version_inf_len);
    memcpy(buf,ver,version_inf_len);
    *slen = version_inf_len;
    return version_inf_len;
  }else{
    log_e(LOG_FOTON, "get ioTSecuSrvversion failed !!!");
    return 0;
  }
}
// 获取证书编号 返回值为 证书编号长度 
unsigned int get_certificate_serial_number(unsigned char * buf, unsigned int *slen)
{
  unsigned int serial_number_len = 40;
  char serial_number[256] = {"\"serialnumber\""};
  char tmpbuf[1024] = {0};
  char * tmp = NULL;
  *slen = 0;
  if(ioTSecuSrv_get_cert_info(tmpbuf) != 0)
  {
    tmp = strstr(tmpbuf,serial_number);
    memcpy(serial_number,(tmp+strlen(serial_number)+2),serial_number_len);

    printf("\033[32m PKI >> get certificate serial number buf is:\n %s \033[0m \n",serial_number);
    memcpy(buf,serial_number,serial_number_len);
    *slen = serial_number_len;
  
    return serial_number_len;
  }else{
    return 0;
  }
}
// 获取证书名称SN_VIN
unsigned int get_certificate_vin(unsigned char * buf, unsigned int *slen)
{
  unsigned int sn_len = 0 ,vin_len = 0, sn_vin_len = 0;
  *slen = 0;
  char dev_sn[64] = {0} ;
  char dev_vin[128] = {0} ;
  char tmpbuf[256] = {0} ;

  sn_len = sizeof(dev_sn);   
  vin_len = sizeof(dev_vin);
  cfg_get_eol_para(EOL_CFG_ITEM_FT_DEV_SN, dev_sn, &sn_len);
  cfg_get_eol_para(EOL_CFG_ITEM_FOTON_VIN, dev_vin, &vin_len);

  sprintf(tmpbuf,"%s-%s",dev_sn,dev_vin);

  sn_vin_len = strlen(tmpbuf);
  
  memcpy(buf,tmpbuf,sn_vin_len);
  *slen = sn_vin_len;
  return sn_vin_len;
}

int get_certstatus(void)
{
  int err = 0;
  switch (ioTSecuSrv_certStatus())
  {
    case 0x00:
      err = 0x00;
      break;

    case 0x5D:
      err = 0x01;
      break;

    case 0x4F:
      err = 0x02;
      break;

    case 0x5C:
      err = 0x03;
      break;  

    case 0x60:
      err = 0x04;
      break;     

    case 0x61:
      err = 0x05;
      break;

    case 0x62:
      err = 0x06;
      break;

    case 0x63:
      err = 0x07;
      break;

    case 0x65:
      err = 0x08;
      break;

    case 0x66:
      err = 0x09;
      break;

    case 0x67:
      err = 0x0A;
      break;

    case 0x68:
      err = 0x0B;
      break;

    default:
      break;
  } 
  return err;
}
int ft_get_certtime(RTCTIME * effective_date ,RTCTIME * expiry_date )
{
  char buf[1024] = {0} , date_from[256] = {"\"date_from\""} , date_to[256] = {"\"date_to\""} ;
  char * tmp = NULL;
  unsigned int year = 0,mon = 0,mday = 0,hour = 0,min = 0,sec = 0;
  if(ioTSecuSrv_get_cert_info(buf) != 0)
  {
    printf("\033[32m PKI >> ioTsecuSrv_get_certtime buf is:\n %s \033[0m \n",buf);
    tmp = strstr(buf,date_from);
    memcpy(date_from,(tmp+strlen(date_from)+2),19);
    sscanf(date_from,"%u-%u-%u %u:%u:%u",&year,&mon,&mday,&hour,&min,&sec);
    effective_date->year = year;
    effective_date->mon = mon;
    effective_date->mday = mday;
    effective_date->hour = hour;
    effective_date->min = min;
    effective_date->sec = sec;
  
    tmp = strstr(buf,date_to);
    memcpy(date_to,(tmp+strlen(date_to)+2),19);
    sscanf(date_to,"%u-%u-%u %u:%u:%u",&year,&mon,&mday,&hour,&min,&sec);
    if(year <= effective_date->year)
    {
      expiry_date->year = effective_date->year + 20;
      expiry_date->mon = effective_date->mon ;
      expiry_date->mday = effective_date->mday ;
      expiry_date->hour = effective_date->hour ;
      expiry_date->min = effective_date->min ;
      expiry_date->sec = effective_date->sec ;
    }
    else
    {
      expiry_date->year = year;
      expiry_date->mon = mon;
      expiry_date->mday = mday;
      expiry_date->hour = hour;
      expiry_date->min = min;
      expiry_date->sec = sec;
    }
    return 0;
  }else{
    return -1;
  }
}

// 获取安全证书信息数据
int foton_get_security_certificate_information(unsigned char * buf, unsigned int *slen)
{
  unsigned int pos = 0 ,string_len = 0 , tmp = 0;
  RTCTIME effective_date, expiry_date ;

  buf[pos++] = 0x01 ; // 终�??安全 SDK �?�? 暂时�?有天威SDK
  buf[pos++] = 0x00 ; // 天威SDK 

  tmp = pos;
  pos++; // SDK 版本长度
  buf[tmp] = get_SDK_version(buf + pos , &string_len);  // 获取SDK版本
  if(buf[tmp] == 0)
  {
    log_e(LOG_FOTON, "ioTSecuSrv get version is failed !!!");
    return -1;
  }
  pos += string_len;
  buf[pos++] = (szitrus_check_self_result()==0)?1:0 ; //SDK 状�?  1:正常 0:不�?�常
  buf[pos++] = (get_pki_enable()&0x01) ; //SDK �?用状�? 平台�?设置
  buf[pos++] = 0x01 ; //证书张数  暂时�?有一�?

  // 证书信息 
  buf[pos++] = 0x01 ; //证书所有�? 0x01 : TBOX

  buf[pos++] = 0x00; //证书序号
  buf[pos++] = 0x01;

  buf[pos++] = 0x00 ; // 证书类型
  buf[pos++] = 0x10 ;
  buf[pos++] = 0x01 ; //适用车型

  tmp = pos;
  pos++; //证书编号长度 

  buf[tmp] = get_certificate_serial_number(buf + pos , &string_len);     //证书编号 随机40byte
  if(buf[tmp] == 0)
  {
    log_e(LOG_FOTON, "ioTSecuSrv get certificate serial number is failed !!!");
    return -1;
  }
  pos += string_len;

  tmp = pos;
  pos++; //证书名称长度

  buf[tmp] = get_certificate_vin(buf + pos , &string_len); //证书名称SN_VIN
  pos += string_len;

  buf[pos++] = 0x01 ; //证书版本 0x01: v3
  buf[pos++] = 0x01 ; //�?持算�? 0xFF：无效值；0x01：SM2�?0x02：RSA2048
  buf[pos++] = get_certstatus() ; //证书�?检状�? 0x00:正常
  
  if(ft_get_certtime(&effective_date,&expiry_date) == 0)
  {
    //证书生效日期
    buf[pos++] = decimal_to_bcd(effective_date.year/100);
    buf[pos++] = decimal_to_bcd(effective_date.year%100);
    buf[pos++] = decimal_to_bcd(effective_date.mon);
    buf[pos++] = decimal_to_bcd(effective_date.mday);
    //证书失效日期
    buf[pos++] = decimal_to_bcd(expiry_date.year/100);
    buf[pos++] = decimal_to_bcd(expiry_date.year%100);
    buf[pos++] = decimal_to_bcd(expiry_date.mon);
    buf[pos++] = decimal_to_bcd(expiry_date.mday);
  }
  else
  {
    log_e(LOG_FOTON, "ioTSecuSrv get cert info is failed !!!");
    return -1;
  }

  *slen = pos;
  return 0;
}

uint32_t ft_aebs_dwarn_0A80(void)
{
	uint32_t len = 0,slen = 0,ret = 0, w_pos = 0;
	ft_aebs_dwarn_pack_t *rpt;
    unsigned char buf[1024]= {0};
    int flowid = ft_get_event_flowid();
    
    ret =foton_get_security_certificate_information(buf,&slen);
    if(0 != ret)
    {
        log_e(LOG_FOTON, "0A80 get security certificate information failed!");
        //AEBS_DWARN_UNLOCK();
        return -1;
    }

	AEBS_DWARN_LOCK();
	rpt = ft_aebs_dwarn_get_unuse_node(&ft_aebs_dwarn_realtm_lst,node_insert_before);

	len = ft_aebs_dwarn_pack_head_abstime(rpt->data,flowid);
	
	rpt->data[len++] = 0x0A;
	rpt->data[len++] = 0x80;

    w_pos = len;
	len += 2;

    memcpy(rpt->data + len , buf , slen);
    len += slen;

	rpt->data[w_pos++] = slen>>8;
	rpt->data[w_pos++] = slen;

	rpt->len = len;

	rpt->ack = 0;
	rpt->flowid = flowid;
	rpt->cust_msgid = 0x0A80;
	rpt->dir = 0xFE;

    AEBS_DWARN_UNLOCK();
	return 0;
}

int ft_terminal_para_report_judge(ft_stat_t *state)
{
    static int login_flag = 1;

	if(state->online == 1 && login_flag == 1 && (( dev_get_KL15_signal() && (get_bt_diag_st() == PON_BT_DIAG_ST_FINISH)) || ft_get_chg_state()))
	{
		ft_aebs_dwarn_8401(ft_get_event_flowid());
		login_flag = 0;
	}

	if(state->online == 0)
	{
		login_flag = 1;
	}
	
	return 0;
}

static int ft_handle_set_termpara(ft_stat_t *state, uint8_t *data,uint8_t *time,int flow_id)
{
	int i;
	unsigned int paranum = 0,paralen = 0;
	uint16_t paraid = 0;  
	uint8_t sdata[1024] = {0};
	int slen = 0;
	ft_aebs_dwarn_pack_t *rpt;

	AEBS_DWARN_LOCK();
	rpt = ft_aebs_dwarn_get_unuse_node(&ft_aebs_dwarn_realtm_lst,node_insert_before);

	memcpy(sdata+slen,time,6);
	slen += 6;

	sdata[slen++] = flow_id>>16;
	sdata[slen++] = flow_id>>8;
	sdata[slen++] = flow_id;

	sdata[slen++] = CUSTOM_EXTENSION_MAJOR_VER;
	sdata[slen++] = CUSTOM_EXTENSION_MINOR_VER;
	sdata[slen++] = 0x04;
	sdata[slen++] = 0x01;
	sdata[slen++] = 0;
	sdata[slen++] = 0;

	paranum = *data++;                  

	for(i = 0; i < paranum; i++)
	{
		paraid = 0;
		
		paraid |= (uint16_t)*data++ << 8;
		
		paraid |= (uint16_t)*data++;

		log_o(LOG_FOTON,"paraid:%x",paraid);
		
		paralen = *data++;   //parameter length

		switch(paraid)
		{
			case 0xF001:
			{
				uint8_t trans_can_msg_func_control = 0;//Terminal can forwarding function control
				trans_can_msg_func_control = *data++;
				if(trans_can_msg_func_control == 1)
				{
					STBIT(srv_evt_enable,0);
				}
				else
				{
					CLBIT(srv_evt_enable,0);
				}
				
				cfg_set_para(CFG_ITEM_TRANS_CANMSG_FUNCCONTROL,&trans_can_msg_func_control,paralen);
			}	
			break;
			case 0xF004:
			{
				uint8_t bigdata_func_control = 0;//New energy big data function control
				bigdata_func_control = *data++;

				if(!bigdata_adapted_cartype())
				{
                    bigdata_func_control = 0;
				}
				
				if(bigdata_func_control == 1)
				{
					STBIT(srv_evt_enable,1);
				}
				else
				{
					CLBIT(srv_evt_enable,1);
				}
						
				cfg_set_para(CFG_ITEM_BIGDATA_FUNCCONTROL,&bigdata_func_control,paralen);
			}
			break;
			case 0xF005:
			{
				uint8_t faultcode_coll_func_control = 0;//新能源故障码采集功能控制
				faultcode_coll_func_control = *data++;
				if(faultcode_coll_func_control == 1)
				{
					STBIT(srv_evt_enable,2);
				}
				else
				{
					CLBIT(srv_evt_enable,2);
				}
				
				cfg_set_para(CFG_ITEM_FAULTCODE_COLL_FUNCCONTROL,&faultcode_coll_func_control,paralen);
			}
			break;
			case 0xF006:
			{
				uint8_t fda_func_control = 0; /* toggle switch of FDA function  */
				fda_func_control = *data++;
				if(fda_func_control == 1)
				{
					STBIT(srv_evt_enable,3);
				}
				else
				{
					CLBIT(srv_evt_enable,3);
				}
				cfg_set_para(CFG_ITEM_FDA_FUNCCONTROL,&fda_func_control,paralen);
			}
			break;
            case 0xF007:
            {

            }
            break;
            case 0xF008:
            {
                uint8_t ft_pki_sdk_control = 0;
                uint8_t ft_pki_sdk_old_control = 0;
                unsigned int cfglen =0;
                ft_pki_sdk_control = *data++;
                
                cfglen = 1;
				cfg_get_para(CFG_PKI_ENABLE,&ft_pki_sdk_old_control,&cfglen);
                log_o(LOG_FOTON,"ft_pki_sdk_control : 0x%02x   old control st : 0x%02x",ft_pki_sdk_control,ft_pki_sdk_old_control);
                cfg_set_para(CFG_PKI_ENABLE,&ft_pki_sdk_control,1);
                set_pki_enable(ft_pki_sdk_control);
                set_tsp_port_by_pki_enable();
            }
            break;
            case 0xF009:
            {

            }
            break;
#ifdef FOTON_CCS
            case 0xF00A:
            {
                extern uint32_t g_ccsOnOff;
                uint8_t onoff;
                
                onoff = *data++;
                if(onoff == 1)
                {
                    g_ccsOnOff = 1;
                }
                else
                {
                    g_ccsOnOff = 2;
                }
                
                log_o(LOG_FOTON," ccs func switch is set to %u", onoff);
            }
            break;
#endif

            case 0xF00F:
            {
                unsigned char cfgdata[FT_SPE_DOWN_SWITCH_SIZE];
                uint64_t cur_switch = ft_specific_event_get_switch();
                memcpy(cfgdata,data,sizeof(cfgdata));//[0]LowByte
                cfg_set_para(CFG_ITEM_SPE_EVENT_SWITCH,cfgdata,sizeof(cfgdata));
                ft_specific_event_set_switch(cfgdata,sizeof(cfgdata));
                data += sizeof(cfgdata);
                log_o(LOG_FOTON,"ft spe down switch %llX to %llX: 0x%02x",cur_switch,ft_specific_event_get_switch());
            }
            break;
            case 0xF01E:
            {
                uint8_t ft_v2g_switch = 0;
                ft_v2g_switch = *data++;
                cfg_set_para(CFG_ITEM_V2G_SWITCH,&ft_v2g_switch,1);
                rmtctl_set_v2gsrc_send_handle(ft_v2g_switch);  //广播v2g开关信号
                log_o(LOG_FOTON,"ft_v2g_switch : 0x%02x",ft_v2g_switch);
            }
            break;

			default:
			break;
		}
	}

	memcpy(rpt->data,sdata,slen);
	rpt->len = slen;

	rpt->len = slen;
	rpt->ack = 0;
	rpt->flowid = flow_id;
	rpt->cust_msgid = 0x0401;
	rpt->dir = 1;
	rpt->type = 0x84;

    AEBS_DWARN_UNLOCK();
	return 0;
}

static int ft_handle_query_termpara(ft_stat_t *state, uint8_t *data,uint8_t *time,int flow_id)
{
	uint8_t sdata[1024] = {0};
	int slen = 0,ulen;
	uint8_t *tlen = NULL;
	uint32_t cfglen;
	uint8_t trans_can_msg_func_control = 0;
	char ftzk_hw_ver[15];
	char ftzk_sw_ver[15];
	uint8_t bigdata_func_control = 0;
	uint8_t faultcode_coll_func_control = 0;
    uint8_t ccs_switch = 0;
	ft_aebs_dwarn_pack_t *rpt;

	AEBS_DWARN_LOCK();
    memset(ftzk_hw_ver,0,sizeof(ftzk_hw_ver));
	memset(ftzk_sw_ver,0,sizeof(ftzk_sw_ver));
	rpt = ft_aebs_dwarn_get_unuse_node(&ft_aebs_dwarn_realtm_lst,node_insert_before);

	memcpy(sdata+slen,time,6);
	slen += 6;

	sdata[slen++] = flow_id>>16;
	sdata[slen++] = flow_id>>8;
	sdata[slen++] = flow_id;

	sdata[slen++] = CUSTOM_EXTENSION_MAJOR_VER;
	sdata[slen++] = CUSTOM_EXTENSION_MINOR_VER;
	sdata[slen++] = 0x04;
	sdata[slen++] = 0x02;
	
	tlen = sdata + slen;
	slen += 2;   //预留�?定义消息体长�?
	
	sdata[slen++] = 0x5;

	cfglen = 1;
	cfg_get_para(CFG_ITEM_TRANS_CANMSG_FUNCCONTROL,&trans_can_msg_func_control,&cfglen);
	sdata[slen++] = 0xF0;
	sdata[slen++] = 0x01;
	sdata[slen++] = 0x01;
	sdata[slen++] = trans_can_msg_func_control;

	cfglen = sizeof(ftzk_hw_ver)-1;
	cfg_get_para(CFG_ITEM_FTZK_SW_VERSION,ftzk_hw_ver,&cfglen);
	sdata[slen++] = 0xF0;
	sdata[slen++] = 0x02;
	sdata[slen++] = 0x5;
	memcpy(sdata+slen,ftzk_hw_ver,5);
	slen += 5;

	cfglen = sizeof(ftzk_sw_ver)-1;
	cfg_get_para(CFG_ITEM_FTZK_HW_VERSION,ftzk_sw_ver,&cfglen);
	sdata[slen++] = 0xF0;
	sdata[slen++] = 0x03;
	sdata[slen++] = 0x5;
	memcpy(sdata+slen,ftzk_sw_ver,5);
	slen += 5;

	cfglen = 1;
	cfg_get_para(CFG_ITEM_BIGDATA_FUNCCONTROL,&bigdata_func_control,&cfglen);
	sdata[slen++] = 0xF0;
	sdata[slen++] = 0x04;
	sdata[slen++] = 0x01;
	sdata[slen++] = bigdata_func_control;

	cfglen = 1;
	cfg_get_para(CFG_ITEM_FAULTCODE_COLL_FUNCCONTROL,&faultcode_coll_func_control,&cfglen);
	sdata[slen++] = 0xF0;
	sdata[slen++] = 0x05;
	sdata[slen++] = 0x01;
	sdata[slen++] = faultcode_coll_func_control;

    cfglen = 1;
	sdata[slen++] = 0xF0;
	sdata[slen++] = 0x06;
	sdata[slen++] = 0x01;
	sdata[slen++] = (srv_evt_enable & 0x08) >> 3;

    cfglen = 1;
    cfg_get_para(CFG_ITEM_CCS_FUNC_SWITCH, &ccs_switch, &cfglen);
    sdata[slen++] = 0xF0;
    sdata[slen++] = 0x0A;
    sdata[slen++] = 0x01;
    sdata[slen++] = ccs_switch;

	ulen = slen - 15;
	*tlen++ = ulen >> 8;
	*tlen++ = ulen;
	
	memcpy(rpt->data,sdata,slen);
	rpt->len = slen;

	rpt->len = slen;
	rpt->ack = 0;
	rpt->flowid = flow_id;
	rpt->cust_msgid = 0x0402;
	rpt->dir = 1;
	rpt->type = 0x84;

    AEBS_DWARN_UNLOCK();
	return 0;
}

static int ft_handle_query_special_termpara(ft_stat_t *state, uint8_t *data,uint8_t *time,int flow_id)
{
	uint8_t sdata[1024] = {0};
	int slen = 0,ulen,i,paranum = 0;
	uint8_t *tlen = NULL;
	uint32_t cfglen;
	uint16_t paraid = 0;
	uint8_t trans_can_msg_func_control = 0;
	char ftzk_hw_ver[15];
	char ftzk_sw_ver[15];
	uint8_t bigdata_func_control = 0;
	uint8_t faultcode_coll_func_control = 0;
    uint8_t pki_sdk_enable = 0;
    uint8_t ccs_switch = 0;
	ft_aebs_dwarn_pack_t *rpt;

	AEBS_DWARN_LOCK();
	
	memset(ftzk_hw_ver,0,sizeof(ftzk_hw_ver));
	memset(ftzk_sw_ver,0,sizeof(ftzk_sw_ver));
	rpt = ft_aebs_dwarn_get_unuse_node(&ft_aebs_dwarn_realtm_lst,node_insert_before);

	memcpy(sdata+slen,time,6);
	slen += 6;

	sdata[slen++] = flow_id>>16;
	sdata[slen++] = flow_id>>8;
	sdata[slen++] = flow_id;

	sdata[slen++] = CUSTOM_EXTENSION_MAJOR_VER;
	sdata[slen++] = CUSTOM_EXTENSION_MINOR_VER;
	sdata[slen++] = 0x04;
	sdata[slen++] = 0x03;
	
	tlen = sdata + slen;
	slen += 2;   //预留�?定义消息体长�?

	paranum = *data++;                    
	sdata[slen++] = paranum;

	for(i = 0; i < paranum; i++)
	{
		paraid = 0;
		
		paraid |= (uint16_t)*data++ << 8;
		
		paraid |= (uint16_t)*data++;

		switch(paraid)
		{
			case 0xF001:
			{
				cfglen = 1;
				cfg_get_para(CFG_ITEM_TRANS_CANMSG_FUNCCONTROL,&trans_can_msg_func_control,&cfglen);
				sdata[slen++] = 0xF0;
				sdata[slen++] = 0x01;
				sdata[slen++] = 0x01;
				sdata[slen++] = trans_can_msg_func_control;
			}
			break;
			case 0xF002:
			{
				cfglen = sizeof(ftzk_hw_ver)-1;
				sdata[slen++] = 0xF0;
				sdata[slen++] = 0x02;
				cfg_get_para(CFG_ITEM_FTZK_SW_VERSION,ftzk_hw_ver,&cfglen);
				sdata[slen++] = 5;
				memcpy(sdata+slen,ftzk_hw_ver,5);
				slen += 5;
	
			}
			break;
			case 0xF003:
			{
				cfglen = sizeof(ftzk_sw_ver)-1;
				cfg_get_para(CFG_ITEM_FTZK_HW_VERSION,ftzk_sw_ver,&cfglen);
				sdata[slen++] = 0xF0;
				sdata[slen++] = 0x03;
				sdata[slen++] = 5;
				memcpy(sdata+slen,ftzk_sw_ver,5);
				slen += 5;
			}
			break;
			case 0xF004:
			{
				cfglen = 1;
				cfg_get_para(CFG_ITEM_BIGDATA_FUNCCONTROL,&bigdata_func_control,&cfglen);
				sdata[slen++] = 0xF0;
				sdata[slen++] = 0x04;
				sdata[slen++] = 0x01;
				sdata[slen++] = bigdata_func_control;
			}
			break;
			case 0xF005:
			{
				cfglen = 1;
				cfg_get_para(CFG_ITEM_FAULTCODE_COLL_FUNCCONTROL,&faultcode_coll_func_control,&cfglen);
				sdata[slen++] = 0xF0;
				sdata[slen++] = 0x05;
				sdata[slen++] = 0x01;
				sdata[slen++] = faultcode_coll_func_control;
			}
			break;
			case 0xF006:
			{
				cfglen = 1;
				//cfg_get_para(CFG_ITEM_FDA_FUNCCONTROL,&fda_func_control,&cfglen);
				sdata[slen++] = 0xF0;
				sdata[slen++] = 0x06;
				sdata[slen++] = 0x01;
				sdata[slen++] = (srv_evt_enable & 0x08) >> 3;
			}
			break;
            case 0xF008:
            {
				cfglen = 1;
				cfg_get_para(CFG_PKI_ENABLE,&pki_sdk_enable,&cfglen);
				sdata[slen++] = 0xF0;
				sdata[slen++] = 0x08;
				sdata[slen++] = 0x01;
				sdata[slen++] = pki_sdk_enable & 0x01;
            }
            break;

            case 0xF00A:
            {
                cfglen = 1;
                cfg_get_para(CFG_ITEM_CCS_FUNC_SWITCH, &ccs_switch, &cfglen);
                sdata[slen++] = 0xF0;
                sdata[slen++] = 0x0A;
                sdata[slen++] = 0x01;
                sdata[slen++] = ccs_switch & 0x01;
            }
            break;
            
            case 0xF00F:
            {
                unsigned char cfgdata[FT_SPE_DOWN_SWITCH_SIZE];
                unsigned int len = sizeof(cfgdata);
                cfg_get_para(CFG_ITEM_SPE_EVENT_SWITCH,cfgdata,&len);
                ft_specific_event_set_switch(cfgdata,sizeof(cfgdata));
                sdata[slen++] = 0xF0;
				sdata[slen++] = 0x0F;
				sdata[slen++] = FT_SPE_DOWN_SWITCH_SIZE;
                memcpy(&sdata[slen],cfgdata,sizeof(cfgdata));
                slen += sizeof(cfgdata);
            }
            break;
            
            default:
                break;
        }

	}
	
	ulen = slen - 15;
	*tlen++ = ulen >> 8;
	*tlen++ = ulen;

	memcpy(rpt->data,sdata,slen);
	rpt->len = slen;

	rpt->len = slen;
	rpt->ack = 0;
	rpt->flowid = flow_id;
	rpt->cust_msgid = 0x0403;
	rpt->dir = 1;
	rpt->type = 0x84;

	AEBS_DWARN_UNLOCK();
	return 0;
}

int ft_handle_terminal_manage(ft_stat_t *state, uint8_t *data, int len)
{
	uint16_t cust_id = 0;
    int flow_id = 0;
    uint8_t time[6] = {0};
	
    memcpy(time, data, 6);
    flow_id = (*(data+6) <<16) + (*(data+7)<<8) + *(data+8);

    data += 11;
        
    cust_id = (*data++) <<8;
    cust_id += *data++;

    log_o(LOG_FOTON,"cust_id = %x",cust_id);
	
	switch (cust_id)
    {
		case SET_TERMPARA://0x0401
        {
			data += 2;
			ft_handle_set_termpara(state,data,time,flow_id);
		}
		break;
		case QUERY_TERMPARA://0x0402
		{
			data += 2;
			ft_handle_query_termpara(state,data,time,flow_id);
		}
		break;
		case QUERY_SPECIAL_TERMPARA://0x0403
		{
			data += 2;
			ft_handle_query_special_termpara(state,data,time,flow_id);
		}
		break;

		default:
			log_e(LOG_FOTON,"cust_id invalid");
			break;
	 }

	return 0;
}

