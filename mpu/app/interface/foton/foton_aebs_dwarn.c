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
#include "poweron_ecu_diag.h"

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

#if FOTON_FIRMWARE_INTB
    #define FT_GEN_INFO_BITMAP_MAX          5                       //bitmap length 3 byte
    #define FT_GEN_INFO_BIT_NUM             35   //(0x3+0x3+0x6+0x6)       //protocol bitmap vaild number
    #define FT_GEN_INTO_OFFSET              0
#elif FOTON_FIRMWARE_AMT
    #define FT_GEN_INFO_BITMAP_MAX          4                       //bitmap length 4 byte
    #define FT_GEN_INFO_BIT_NUM             32                      //protocol bitmap vaild number
    #define FT_GEN_INTO_OFFSET              1
#endif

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


typedef struct 
{
	uint8_t  block_id;
	uint16_t bitmap_sig_bit;
	uint8_t  bitmap_info;
	uint16_t candata_info_len;
	uint16_t candata_rpt_signal[3];
	uint16_t soe;
	uint8_t  readySig;
	uint16_t PwrConsume;
	uint8_t  hydrogenSoc;
	uint8_t  fcRunningPower;
	uint16_t fcSettingPower;
	uint8_t  fcWorkstCode;
	uint8_t  fcFaultRank;
	uint16_t fcNpResistance;
	uint8_t  soh;
    uint8_t  energyRegenRank;
    uint8_t  ebiSwitch;
    uint8_t  energyRegenState;
    uint16_t pbMaxAvailEnergy;
	uint8_t  pbCurChgType;
	uint8_t  mechLatch;
	uint8_t DoorTouch;
	uint8_t  ACCM_CmpsrOpVol; 
	uint8_t  ACCM_CmpsrOpCrnt; 
	uint8_t  ACCM_CmpsrSts;  
	uint8_t  VCU_St_VehWeight; 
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
extern int ft_pack_head(int type, int dir, uint8_t *buf);
extern int ft_checksum(uint8_t *data, int len);
extern unsigned int bigdata_adapted_cartype(void);
extern int szitrus_check_self_result(void);
extern int get_pki_enable();

static pthread_mutex_t ft_aebs_dwarnmtx;

#define AEBS_DWARN_LOCK()          pthread_mutex_lock(&ft_aebs_dwarnmtx)
#define AEBS_DWARN_UNLOCK()        pthread_mutex_unlock(&ft_aebs_dwarnmtx)
	
int evt_report_enable = 0;      //�¼��ϱ�����

char srv_evt_enable = 0;   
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
    aebs_enable_t aebs_enable[10];
    uint16_t dece_req_1[25];
    EBI_XBR_t ebi_xbr_1[25];
    uint16_t dece_req_2[25];
    EBI_XBR_t ebi_xbr_2[25];
    cur_aebs_alarm_t cur_aebs_alarm[5];  
    uint8_t front_major_car_dist[5];
    uint8_t front_major_car_speed[5];
    LDWFCW_t ldw_fcw[5];
    uint8_t relative_speed[5];
    uint8_t brake_position[5];
    aebs_esp_t aebs_esp[5];
    uint16_t front_axle_speed[10];
    MISS_XBR_t miss_xbr[5];
    uint8_t xbr_accle_limit[5];
    brake_curse_t brake_curse[5];
    trail_st_t trail_st[5];
    uint16_t toc_speed[10];
    uint16_t steer_wheel_angle[25];
    uint16_t yaw_rate[25];
    uint16_t late_acceler[25];
    uint8_t Long_acceler[25];
    uint8_t drv_req_torque_percent[25];
    uint8_t gas_pedal[10];
    uint8_t cur_gear[5];
    lamp_st_t lamp_st;
    wrap_resv_t wrap_resv[5];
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

static int evt_end_flag = 0;
static int triger_time = 0;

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


static int ft_aebs_dwarn_get_dbc_data_tm_diff(int id,uint32_t time)
{
    if( id > 0)
  	{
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
		        return 0;	//�б���
		    }
		}
	}
	else 
		return 1;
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

int ft_aebs_dwarn_trigger()
{
    uint8_t aebs_status = 0;
    uint8_t r_side_alarm = 0;
    uint8_t l_side_alarm = 0;   

    aebs_status = ft_inf->aebs_dwarn[FT_AEINF_AEBS_ST]  ? (!ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ST],FT_AEBS_DWARN_TMOUT * 2) ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ST]) :0x0): 0x0;
    r_side_alarm = ft_inf->aebs_dwarn[FT_AEINF_R_SIDE_ALARM] ? (!ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_R_SIDE_ALARM],FT_AEBS_DWARN_TMOUT * 2) ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_R_SIDE_ALARM]) :0x0) :0x0;                 
    l_side_alarm = ft_inf->aebs_dwarn[FT_AEINF_L_SIDE_ALARM] ? (!ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_L_SIDE_ALARM],FT_AEBS_DWARN_TMOUT * 2) ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_L_SIDE_ALARM]) :0x0) :0x0;                   

   if (((aebs_status >= 0x5) && (aebs_status <= 0xB))||(r_side_alarm == 0x1)||(l_side_alarm == 0x1))
        return 1;
   else   
        return 0;     
   
}

int ft_aebs_dwarn_trigger_end()
{
    static int last_end_flag = 0;
    unsigned int compenstate = 0; // compenstate one second
    
    if(last_end_flag == 0 && evt_end_flag)
    {
        if((triger_time >= 495) && (triger_time < 550))
        {
            log_i(LOG_FOTON,"compenstate once ++");
            compenstate = 1;
        }
        log_i(LOG_FOTON,"compenstate trigger time %u", triger_time);
    }
    last_end_flag = evt_end_flag;

    if (compenstate)
    {
        log_i(LOG_FOTON,"compenstate once --");
        compenstate = 0;
        return 1;
    }
    else if (evt_end_flag)
        return 0;
    else if (ft_aebs_dwarn_trigger())
        return 1;
    else
        return 0;
}

static int ft_aebs_dwarn_can_cb(uint32_t event, uint32_t arg1, uint32_t arg2)
{
	if ((CAN_EVENT_DATAIN == event)&&(ft_inf))
	{
		int i;			
        
		static long counter = 0;

        static ft_aebs_dwarn_data_t ft_aebs_dwarn_data;
		
		assert((int)arg2 > 0);
		CAN_MSG *canmsg = (CAN_MSG *) arg1;
		
		for(i=0; i<arg2; i++)
		{
			if (evt_report_enable)	
            {   

            
#if 1
                if (canmsg->type == 'T' )	
                {                    
                    //����ϱ�
                    {
                        
                        static int evt_end_time = 0;
 
                        /*aebs�����ϱ�*/                      
                      
                        if (!evt_end_time)
                        {
                            if (ft_aebs_dwarn_trigger())
                            {      
                                triger_time ++;       
 
                                if (triger_time == 1)
                                    counter =0;
                                
                                if ((triger_time%100 == 0))
                                    log_i(LOG_FOTON,"aebs dwarn triger!!!");
                                
                            }
                            else if (triger_time)
                            {
                                evt_end_flag = 1;
                            }
                        }
                 
                        if ((evt_end_flag)||(triger_time >=5*100))        
                        {
                            evt_end_time++;
                            evt_end_flag =1;
 
                            
                            if ((evt_end_time%100 == 0))
                                log_i(LOG_FOTON,"1111 triger_time =%d,evt_end_time = %d,queue_len = %d!!!",triger_time,evt_end_time,foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue));                                      
                 
                            if (evt_end_time  == 5*101)  /*aebs��ʼ�����ϱ�*/ 
                            {
                                ft_aebs_dwarn_data_t ft_aebs_dwarn_data_tmp;
                                ft_aebs_dwarn_data_t  ft_aebs_dwarn_data_array[4];
                                int i,seq = 0;
                                
                                ft_aebs_dwarn_datafinish = 0;

                                memset(ft_aebs_dwarn_data_array,0,sizeof(ft_aebs_dwarn_data_t)*4);
                                 
 
                                log_i(LOG_FOTON,"aebs dwarn is now reporting,triger_time = %d ,queue_len =%d!!!",triger_time,foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue));
                                
                                ft_aebs_content_cache_data_pack(ft_aebs_dwarn_data_array);

                               
 
                                for (i = 0; i <4; i++)
                                {
                                    
                                    log_i(LOG_FOTON,"aebs dwarn history data ,triger_time = %d",triger_time);

                                    #if 0
                                    for (j=0;j<82;j++)
                                    {
                                        log_i(LOG_FOTON,"ft_aebs_dwarn_data_array[%d].bitmap[%d] = %x",i,j,ft_aebs_dwarn_data_array[i].bitmap[j]);                 
                                    }
                                    #endif
                                    ft_aebs_dwarn_8301(&ft_aebs_dwarn_data_array[i],9+(int)((float)triger_time/100.0+0.8),seq++,ft_aebs_dwarn_get_event_id());                     

                                }
                             
                    //           while (foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue) > 5+(int)((float)triger_time/100.0 +0.9999))
                    //           foton_aebs_dwarn_dequeue(&aebs_dwarn_queue,&ft_aebs_dwarn_data_tmp,1); 
                     //           log_i(LOG_FOTON,"22222 queue_len =%d!!! real = %d",foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue),(5+(int)((float)triger_time/100.0 +0.8))); 
 
                                while (foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue) < (5+(int)((float)triger_time/100.0 +0.8)))
                                     foton_aebs_dwarn_enqueue(&aebs_dwarn_queue,&ft_aebs_dwarn_data,1);                                 
                                
                                while ((seq != 9+(int)((float)triger_time/100.0+0.8))&&(foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue)))
                                {
                                    log_i(LOG_FOTON,"foton_aebs_dwarn_queue_get_len = %d",foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue));
                                    memset(&ft_aebs_dwarn_data_tmp,0,sizeof(ft_aebs_dwarn_data_tmp)); 
                                    foton_aebs_dwarn_dequeue(&aebs_dwarn_queue,&ft_aebs_dwarn_data_tmp,1);    
                                    
                                    log_i(LOG_FOTON,"foton_aebs_dwarn_dequeue %d-%d-%d  %d:%d:%d ",ft_aebs_dwarn_data_tmp.ft_aebs_dwarn_data.year,
                                        ft_aebs_dwarn_data_tmp.ft_aebs_dwarn_data.mon,
                                        ft_aebs_dwarn_data_tmp.ft_aebs_dwarn_data.day,
                                        ft_aebs_dwarn_data_tmp.ft_aebs_dwarn_data.hour,
                                        ft_aebs_dwarn_data_tmp.ft_aebs_dwarn_data.min,
                                        ft_aebs_dwarn_data_tmp.ft_aebs_dwarn_data.sec);
                                    
                                    ft_aebs_dwarn_8301(&ft_aebs_dwarn_data_tmp,9+(int)((float)triger_time/100.0 + 0.8),seq++,ft_aebs_dwarn_get_event_id());                    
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
                                log_i(LOG_FOTON,"aebs dwarn triger end !!! ");
                            }                                                     
                        }       
                                                 
                    }

                    counter++;
                    
                    
                    if (counter%4 == 0) //40ms�ɼ�
                    {
                        if (triger_time)
                        {
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_DEC_REQ_1] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, dece_req_bit_1 +(counter/4 -1));                         
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.dece_req_1[counter/4 -1] = 0xFFFF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, dece_req_bit_1 +(counter/4 -1));                        
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.dece_req_1[counter/4 -1] = ft_inf->aebs_dwarn[FT_AEINF_DEC_REQ_1] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_DEC_REQ_1]) :0;
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_EBI_1] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, EBI_mod_bit_1 +4*(counter/4 -1));                         
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_1[counter/4 -1].EBI_mode = 0x3;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, EBI_mod_bit_1 +4*(counter/4 -1));   
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_1[counter/4 -1].EBI_mode = ft_inf->aebs_dwarn[FT_AEINF_EBI_1] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_EBI_1]) :0;
                            }                        

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_1] ,FT_AEBS_DWARN_TMOUT))
                            {
                                 BITCLEAR(ft_aebs_dwarn_data.bitmap, XBR_prior_bit_1+4*(counter/4 -1));  
                                 ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_1[counter/4 -1].XBR_prior = 0x3;    
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, XBR_prior_bit_1+4*(counter/4 -1));   
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_1[counter/4 -1].XBR_prior = ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_1] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_1]) :0;
                            }                    

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_1] ,FT_AEBS_DWARN_TMOUT))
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

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_DEC_REQ_2] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, dece_req_bit_2 +(counter/4 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.dece_req_2[counter/4 -1] =0xFFFF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, dece_req_bit_2  +(counter/4 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.dece_req_2[counter/4 -1] = ft_inf->aebs_dwarn[FT_AEINF_DEC_REQ_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_DEC_REQ_2]) :0;
                          
                            }


                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_EBI_2] ,FT_AEBS_DWARN_TMOUT))
                            {
                               BITCLEAR(ft_aebs_dwarn_data.bitmap, EBI_mod_bit_2 +4*(counter/4 -1)); 
                               ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_2[counter/4 -1].EBI_mode = 0x3;                       
                            }
                            else
                            {  
                               BITSET(ft_aebs_dwarn_data.bitmap, EBI_mod_bit_2 +4*(counter/4 -1)); 
                               ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_2[counter/4 -1].EBI_mode = ft_inf->aebs_dwarn[FT_AEINF_EBI_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_EBI_2]) :0;
                           
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_2] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, XBR_prior_bit_2+4*(counter/4 -1));  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_2[counter/4 -1].XBR_prior = 0x3;
                            }    
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, XBR_prior_bit_2+4*(counter/4 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.ebi_xbr_2[counter/4 -1].XBR_prior = ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_2]) :0;
                            
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_2] ,FT_AEBS_DWARN_TMOUT))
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

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_SteerWheelAngle] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, steer_wheel_angle_bit+(counter/4 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.steer_wheel_angle[counter/4 -1] = 0xFFFF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, steer_wheel_angle_bit+(counter/4 -1));                         
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.steer_wheel_angle[counter/4 -1] = ft_inf->aebs_dwarn[FT_AEINF_SteerWheelAngle] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_SteerWheelAngle]) :0;
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_YawRate] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, yaw_rate_bit+(counter/4 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.yaw_rate[counter/4 -1] = 0xFFFF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, yaw_rate_bit+(counter/4 -1));                             
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.yaw_rate[counter/4 -1] = ft_inf->aebs_dwarn[FT_AEINF_YawRate] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_YawRate]) :0;
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_LateralAccele] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, late_acceler_bit+(counter/4 -1));                              
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.late_acceler[counter/4 -1] =0xFFFF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, late_acceler_bit+(counter/4 -1));                  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.late_acceler[counter/4 -1] = ft_inf->aebs_dwarn[FT_AEINF_LateralAccele] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LateralAccele]) :0;
                            }
                                
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_LongAccele] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, Long_acceler_bit+(counter/4 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.Long_acceler[counter/4 -1] = 0xFF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, Long_acceler_bit+(counter/4 -1));  
                                
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.Long_acceler[counter/4 -1] = ft_inf->aebs_dwarn[FT_AEINF_LongAccele] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LongAccele]) :0;
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_DrvPercentTorque] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, drv_req_torque_percent_bit+(counter/4 -1));  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.drv_req_torque_percent[counter/4 -1] = 0xFF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, drv_req_torque_percent_bit+(counter/4 -1));  
                                
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.drv_req_torque_percent[counter/4 -1] = ft_inf->aebs_dwarn[FT_AEINF_DrvPercentTorque] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_DrvPercentTorque]) :0;
                            }
                        }
                        else
                        {
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_DEC_REQ_1] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0xFFFF;
                            //    log_i(LOG_FOTON,"dece_req_1 11111111111111 %x",ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos]);
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_DEC_REQ_1] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_DEC_REQ_1]) :0;  
            
                              //  log_i(LOG_FOTON,"dece_req_1 22222222 %d",ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos]);
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_EBI_2] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.EBI_mode_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].EBI_mode = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.EBI_mode_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].EBI_mode = ft_inf->aebs_dwarn[FT_AEINF_EBI_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_EBI_2]) :0;  
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_2] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.XBR_prior_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].XBR_prior = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.XBR_prior_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_1[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].XBR_prior = ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_2]) :0;  
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_2] ,FT_AEBS_DWARN_TMOUT))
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


                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_DEC_REQ_2] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_2[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0xFFFF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.dece_req_2[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_DEC_REQ_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_DEC_REQ_2]) :0;  
                            }


                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_EBI_2] ,FT_AEBS_DWARN_TMOUT))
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
   
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_2] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.XBR_prior_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_2[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].XBR_prior = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.XBR_prior_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.ebi_xbr_2[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos].XBR_prior = ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_PIOR_2]) :0;  
                            }
   
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_2] ,FT_AEBS_DWARN_TMOUT))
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
                         
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_SteerWheelAngle] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.steer_wheel_angle_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.steer_wheel_angle[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0xFFFF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.steer_wheel_angle_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.steer_wheel_angle[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_SteerWheelAngle] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_SteerWheelAngle]) :0;  
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_YawRate] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.yaw_rate_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.yaw_rate[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0xFFFF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.yaw_rate_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.yaw_rate[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_YawRate] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_YawRate]) :0;  
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_LateralAccele] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.late_acceler_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.late_acceler[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0xFFFF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.late_acceler_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.late_acceler[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_LateralAccele] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LateralAccele]) :0;  
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_LongAccele] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.Long_acceler_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.Long_acceler[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0xFF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.Long_acceler_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.Long_acceler[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_LongAccele] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LongAccele]) :0;  
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_DrvPercentTorque] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.drv_req_torque_percent_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.drv_req_torque_percent[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0xFF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_40.drv_req_torque_percent_bit[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_40.Long_acceler[ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_DrvPercentTorque] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_DrvPercentTorque]) :0;  
                            }


                            ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos = (ft_aebs_content_cache.aebs_dwarn_cache_40.w_pos +1)%500;

                            
                        }
                        
                    }

                    if (counter%10  == 0) //100ms�ɼ�
                    {
                   //     log_i(LOG_FOTON,"counter/10 =%d,%lld",counter/10,tm_get_time()); 

                        if (triger_time)
                        {
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ST] ,FT_AEBS_DWARN_TMOUT))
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

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_R_SIDE_ALARM] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, r_side_alarm_bit +3*(counter/10 -1));  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_alarm[counter/10 -1].r_side_alarm = 0x3;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, r_side_alarm_bit +3*(counter/10 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_alarm[counter/10 -1].r_side_alarm = ft_inf->aebs_dwarn[FT_AEINF_R_SIDE_ALARM] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_R_SIDE_ALARM]) :0;                                         
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_L_SIDE_ALARM] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, l_side_alarm_bit +3*(counter/10 -1));  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_alarm[counter/10 -1].l_side_alarm = 0x3;
                            }
                            
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, l_side_alarm_bit +3*(counter/10 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_alarm[counter/10 -1].l_side_alarm = ft_inf->aebs_dwarn[FT_AEINF_L_SIDE_ALARM] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_L_SIDE_ALARM]) :0;                                        
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ENABLE_ST] ,FT_AEBS_DWARN_TMOUT))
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

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_Trail_AEBS_ENABLE_ST] ,FT_AEBS_DWARN_TMOUT))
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

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_F_AXLE_SPEED] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, front_axle_speed_bit +(counter/10 -1));  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_axle_speed[counter/10 -1] = 0xFFFF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, front_axle_speed_bit +(counter/10 -1));  
                                
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_axle_speed[counter/10 -1] = ft_inf->aebs_dwarn[FT_AEINF_F_AXLE_SPEED] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_F_AXLE_SPEED]) :0;                    
                            }     

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_TG_Speed] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, toc_speed_bit +(counter/10 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.toc_speed[counter/10 -1] = 0xFFFF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, toc_speed_bit +(counter/10 -1)); 
                                
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.toc_speed[counter/10 -1] = ft_inf->aebs_dwarn[FT_AEINF_TG_Speed] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_TG_Speed]) :0;                    
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_Accel_PedalPos1] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, gas_pedal_bit +(counter/10 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.gas_pedal[counter/10 -1] = 0xFF;
                            }  
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, gas_pedal_bit +(counter/10 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.gas_pedal[counter/10 -1] = ft_inf->aebs_dwarn[FT_AEINF_Accel_PedalPos1] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Accel_PedalPos1]) :0;                             
                            }

                        }
                        else
                        {
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_status_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].aebs_status = 0xF;
                            }                
                            else
                            {                                                   
                                ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_status_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].aebs_status = ft_inf->aebs_dwarn[FT_AEINF_AEBS_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ST]) :0;   
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_R_SIDE_ALARM] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_100.r_side_alarm_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].r_side_alarm = 0x3;
                                
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_100.r_side_alarm_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].r_side_alarm = ft_inf->aebs_dwarn[FT_AEINF_R_SIDE_ALARM] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_R_SIDE_ALARM]) :0;                    
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_L_SIDE_ALARM] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_100.l_side_alarm_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].l_side_alarm = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_100.l_side_alarm_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_100.aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos].l_side_alarm = ft_inf->aebs_dwarn[FT_AEINF_L_SIDE_ALARM] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_L_SIDE_ALARM]) :0;  
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ENABLE_ST] ,FT_AEBS_DWARN_TMOUT))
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

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_Trail_AEBS_ENABLE_ST] ,FT_AEBS_DWARN_TMOUT))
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
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_F_AXLE_SPEED] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_100.front_axle_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_100.front_axle_speed[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0xFFFF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_100.front_axle_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_100.front_axle_speed[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_F_AXLE_SPEED] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_F_AXLE_SPEED]) :0;  
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_TG_Speed] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_100.toc_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_100.toc_speed[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0xFFFF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_100.toc_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_100.toc_speed[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_TG_Speed] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_TG_Speed]) :0;  
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_Accel_PedalPos1] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_100.gas_pedal_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_100.gas_pedal[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0xFF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_100.gas_pedal_bit[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_100.gas_pedal[ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_Accel_PedalPos1] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Accel_PedalPos1]) :0;  
                            }

                            
                            ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos = (ft_aebs_content_cache.aebs_dwarn_cache_100.w_pos +1)%200;

                        }
                    }

                    if (counter%20 == 0) //200ms�ɼ�
                    {            
                        if (triger_time)
                        {
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_SPEED] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, front_car_speed_bit +(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_car_speed[counter/20 -1] =0xFF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, front_car_speed_bit +(counter/20 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_car_speed[counter/20 -1] = ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_SPEED] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_SPEED]) :0;                                                                 
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_DIST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, front_car_dist_bit +(counter/20 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_car_dist[counter/20 -1] = 0xFF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, front_car_dist_bit +(counter/20 -1)); 
                                
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_car_dist[counter/20 -1] = ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_DIST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_DIST]) :0;                    
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_LDW_SYS_ST] ,FT_AEBS_DWARN_TMOUT))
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

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_SYS_CUR_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, aebs_cur_status_bit +3*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.cur_aebs_alarm[counter/20 -1].aebs_cur_status = 0xF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, aebs_cur_status_bit +3*(counter/20 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.cur_aebs_alarm[counter/20 -1].aebs_cur_status = ft_inf->aebs_dwarn[FT_AEINF_SYS_CUR_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_SYS_CUR_ST]) :0;                                            
                            }  

                             
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_LD_R_SIDE] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, r_side_cur_alarm_bit +3*(counter/20 -1));   
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.cur_aebs_alarm[counter/20 -1].r_side_cur_alarm = 0x3;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, r_side_cur_alarm_bit +3*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.cur_aebs_alarm[counter/20 -1].r_side_cur_alarm = ft_inf->aebs_dwarn[FT_AEINF_LD_R_SIDE] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LD_R_SIDE]) :0;                    
                            
                            }
                                                        
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_LD_L_SIDE] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, l_side_cur_alarm_bit +3*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.cur_aebs_alarm[counter/20 -1].l_side_cur_alarm = 0x3;
                            }  
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, l_side_cur_alarm_bit +3*(counter/20 -1)); 
                                
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.cur_aebs_alarm[counter/20 -1].l_side_cur_alarm = ft_inf->aebs_dwarn[FT_AEINF_LD_L_SIDE] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LD_L_SIDE]) :0;                    
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_MDIST_F] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, front_major_car_dist_bit +(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_major_car_dist[counter/20 -1] = 0xFF;
                            } 
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, front_major_car_dist_bit +(counter/20 -1));
                                
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_major_car_dist[counter/20 -1] = ft_inf->aebs_dwarn[FT_AEINF_MDIST_F] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_MDIST_F]) :0;                    
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_MREL_SPEED_F] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, front_major_car_speed_bit +(counter/20 -1));  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_major_car_speed[counter/20 -1] = 0xFF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, front_major_car_speed_bit +(counter/20 -1));                           
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.front_major_car_speed[counter/20 -1] = ft_inf->aebs_dwarn[FT_AEINF_MREL_SPEED_F] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_MREL_SPEED_F]) :0;                    
                            }


                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_LDW_LAMP] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, ldw_lamp_bit +4*(counter/20 -1));  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.ldw_fcw[counter/20 -1].ldw_lamp = 0x3;
                            }
                            else
                            { 
                                BITSET(ft_aebs_dwarn_data.bitmap, ldw_lamp_bit +4*(counter/20 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.ldw_fcw[counter/20 -1].ldw_lamp = ft_inf->aebs_dwarn[FT_AEINF_LDW_LAMP] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LDW_LAMP]) :0;                    
                           
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_FCW_LAMP] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, fcw_lamp_bit +4*(counter/20 -1));  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.ldw_fcw[counter/20 -1].fcw_lamp = 0x3;
                            } 
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, fcw_lamp_bit +4*(counter/20 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.ldw_fcw[counter/20 -1].fcw_lamp = ft_inf->aebs_dwarn[FT_AEINF_FCW_LAMP] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_FCW_LAMP]) :0;                                          
                            }  
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_LDW_ENABLE_ST] ,FT_AEBS_DWARN_TMOUT))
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


                            if ((ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_TG_Speed] ,FT_AEBS_DWARN_TMOUT)) || (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_SPEED] ,FT_AEBS_DWARN_TMOUT)))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, relative_speed_bit +(counter/20 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.relative_speed[counter/20 -1] = 0xFF;
                            }   
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, relative_speed_bit +(counter/20 -1));                          
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.relative_speed[counter/20 -1] = abs((int)(ft_inf->aebs_dwarn[FT_AEINF_TG_Speed] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_TG_Speed]) :0) - (int)(ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_SPEED] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_SPEED]) :0));                    
                            } 
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_BRAKE_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, brake_position_bit +(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_position[counter/20 -1] = 0xFF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, brake_position_bit +(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_position[counter/20 -1] = ft_inf->aebs_dwarn[FT_AEINF_BRAKE_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_BRAKE_ST]) :0;                                             
                            
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ACTIVE_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, aebs_active_status_bit +4*(counter/20 -1));  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_esp[counter/20 -1].aebs_active_status = 0x3;
                            } 
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, aebs_active_status_bit +4*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_esp[counter/20 -1].aebs_active_status = ft_inf->aebs_dwarn[FT_AEINF_AEBS_ACTIVE_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ACTIVE_ST]) :0;                                             
                           
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_AEBS_FO] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, aebs_work_stutus_bit +4*(counter/20 -1));  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_esp[counter/20 -1].aebs_work_stutus = 0x3;
                            } 
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, aebs_work_stutus_bit +4*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_esp[counter/20 -1].aebs_work_stutus = ft_inf->aebs_dwarn[FT_AEINF_AEBS_FO] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_AEBS_FO]) :0;                                             
                           
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_ESP1] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, esp_st_1_bit +4*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_esp[counter/20 -1].esp_st_1 = 0x3;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, esp_st_1_bit +4*(counter/20 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_esp[counter/20 -1].esp_st_1 = ft_inf->aebs_dwarn[FT_AEINF_ESP1] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_ESP1]) :0;                                             
                           
                            } 
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_ESP2] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, esp_st_2_bit +4*(counter/20 -1));  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_esp[counter/20 -1].esp_st_2 = 0x3;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, esp_st_2_bit +4*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_esp[counter/20 -1].esp_st_2 = ft_inf->aebs_dwarn[FT_AEINF_ESP2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_ESP2]) :0;                                             
                            
                            }
                        

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_ReverseSw] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, transmiss_reve_switch_bit +3*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.miss_xbr[counter/20 -1].transmiss_reve_switch = 0x3;
                            }  
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, transmiss_reve_switch_bit +3*(counter/20 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.miss_xbr[counter/20 -1].transmiss_reve_switch = ft_inf->aebs_dwarn[FT_AEINF_ReverseSw] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_ReverseSw]) :0;                                              
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_XBR_SYS_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, XBR_st_bit +3*(counter/20 -1));  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.miss_xbr[counter/20 -1].XBR_st = 0x3;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, XBR_st_bit +3*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.miss_xbr[counter/20 -1].XBR_st = ft_inf->aebs_dwarn[FT_AEINF_XBR_SYS_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_SYS_ST]) :0;                                             
                           
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_3] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, XBR_ctrl_bit_3 +3*(counter/20 -1));   
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.miss_xbr[counter/20 -1].XBR_ctrl = 0xF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, XBR_ctrl_bit_3 +3*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.miss_xbr[counter/20 -1].XBR_ctrl = ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_3] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_3]) :0;                                             
                            
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_XBR_ACCLE_LIMIT] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, xbr_accle_limit_bit +(counter/20 -1));  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.xbr_accle_limit[counter/20 -1] = 0xFF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, xbr_accle_limit_bit +(counter/20 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.xbr_accle_limit[counter/20 -1] = ft_inf->aebs_dwarn[FT_AEINF_XBR_ACCLE_LIMIT] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_ACCLE_LIMIT]) :0;                                             
                            
                            }

                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_BRAKE_SWITCH] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, foot_brake_bit +4*(counter/20 -1));  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_curse[counter/20 -1].foot_brake = 0x3;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, foot_brake_bit +4*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_curse[counter/20 -1].foot_brake = ft_inf->aebs_dwarn[FT_AEINF_BRAKE_SWITCH] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_BRAKE_SWITCH]) :0;                                             
                           
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, park_brake_lamp_1_bit +4*(counter/20 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_curse[counter/20 -1].park_brake_lamp_1 = 0x3;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, park_brake_lamp_1_bit +4*(counter/20 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_curse[counter/20 -1].park_brake_lamp_1 = ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP]) :0;                                                                
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, park_brake_lamp_2_bit +4*(counter/20 -1));  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_curse[counter/20 -1].park_brake_lamp_2 = 0x3;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, park_brake_lamp_2_bit +4*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_curse[counter/20 -1].park_brake_lamp_2 = ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP]) :0;                                                               
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_1] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, curse_exit_req_1_bit +4*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_curse[counter/20 -1].curse_exit_req_1 = 0x3;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, curse_exit_req_1_bit +4*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.brake_curse[counter/20 -1].curse_exit_req_1 = ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_1] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_1]) :0;                                                            
                            }


                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_2] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, curse_exit_req_2_bit +4*(counter/20 -1));   
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.trail_st[counter/20 -1].curse_exit_req_2 = 0x3;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, curse_exit_req_2_bit +4*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.trail_st[counter/20 -1].curse_exit_req_2 = ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_2]) :0;                                             
                            
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_FO] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, trail_aebs_work_st_bit +4*(counter/20 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.trail_st[counter/20 -1].trail_aebs_work_st = 0x3;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, trail_aebs_work_st_bit +4*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.trail_st[counter/20 -1].trail_aebs_work_st = ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_FO] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_FO]) :0;                                             
                            
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_CON_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, trail_aebs_connect_st_bit +4*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.trail_st[counter/20 -1].trail_aebs_connect_st = 0x3;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, trail_aebs_connect_st_bit +4*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.trail_st[counter/20 -1].trail_aebs_connect_st = ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_CON_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_CON_ST]) :0;                                                                 
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_Trail_CON_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, trail_connect_st_bit +4*(counter/20 -1));   
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.trail_st[counter/20 -1].trail_connect_st = 0x3;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, trail_connect_st_bit +4*(counter/20 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.trail_st[counter/20 -1].trail_connect_st = ft_inf->aebs_dwarn[FT_AEINF_Trail_CON_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_CON_ST]) :0;                                                                      
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_CurrentGear] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, cur_gear_bit +(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.cur_gear[counter/20 -1] = 0xFF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, cur_gear_bit +(counter/20 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.cur_gear[counter/20 -1] = ft_inf->aebs_dwarn[FT_AEINF_CurrentGear] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_CurrentGear]) :0;                                             
                           
                            }
                            

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_WiperSw_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, wrap_st_bit +3*(counter/20 -1));  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.wrap_resv[counter/20 -1].wrap_st = 0xF;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, wrap_st_bit +3*(counter/20 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.wrap_resv[counter/20 -1].wrap_st = ft_inf->aebs_dwarn[FT_AEINF_WiperSw_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_WiperSw_ST]) :0;                                             
                            
                            } 

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, resv_switch_bit_1 +3*(counter/20 -1));
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.wrap_resv[counter/20 -1].resv_switch_1 = 0x3;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, resv_switch_bit_1 +3*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.wrap_resv[counter/20 -1].resv_switch_1 = ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw_ST]) :0;                                                    
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, resv_switch_bit_2 +3*(counter/20 -1));  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.wrap_resv[counter/20 -1].resv_switch_2 = 0x3;
                           //     log_i(LOG_FOTON,"FT_AEINF_Trail_ReverseSw_ST timout,%llu,%d",tm_get_time(), ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw_ST]);
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, resv_switch_bit_2 +3*(counter/20 -1)); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.wrap_resv[counter/20 -1].resv_switch_2 = ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw_ST]) :0;                                                                
                          //      log_i(LOG_FOTON,"FT_AEINF_Trail_ReverseSw_ST =%d",ft_aebs_dwarn_data.ft_aebs_dwarn_data.wrap_resv[counter/20 -1].resv_switch_2);
                            }           
                        }
                        else
                        {                       
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_SPEED] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_speed[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0xFF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_speed[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_SPEED] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_SPEED]) :0;  
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_DIST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_dist_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_dist[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0xFF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_dist_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.front_car_dist[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_DIST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_FRONT_CAR_DIST]) :0;  
                            }


                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_LDW_SYS_ST] ,FT_AEBS_DWARN_TMOUT))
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
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_SYS_CUR_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_cur_status_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.cur_aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].aebs_cur_status = 0xF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_cur_status_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.cur_aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].aebs_cur_status = ft_inf->aebs_dwarn[FT_AEINF_SYS_CUR_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_SYS_CUR_ST]) :0;  
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_LD_R_SIDE] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.r_side_cur_alarm_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.cur_aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].r_side_cur_alarm = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.r_side_cur_alarm_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.cur_aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].r_side_cur_alarm = ft_inf->aebs_dwarn[FT_AEINF_LD_R_SIDE] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LD_R_SIDE]) :0;  
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_LD_L_SIDE] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.l_side_cur_alarm_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.cur_aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].l_side_cur_alarm = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.l_side_cur_alarm_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.cur_aebs_alarm[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].l_side_cur_alarm = ft_inf->aebs_dwarn[FT_AEINF_LD_L_SIDE] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LD_L_SIDE]) :0;  
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_MDIST_F] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_dist_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_dist[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0xFF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_dist_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_dist[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_MDIST_F] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_MDIST_F]) :0;  
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_MREL_SPEED_F] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_speed[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0xFF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.front_major_car_speed[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_MREL_SPEED_F] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_MREL_SPEED_F]) :0;  
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_LDW_LAMP] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_fcw[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].ldw_lamp = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_fcw[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].ldw_lamp = ft_inf->aebs_dwarn[FT_AEINF_LDW_LAMP] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_LDW_LAMP]) :0;  
                            }    
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_FCW_LAMP] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.fcw_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_fcw[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].fcw_lamp = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.fcw_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.ldw_fcw[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].fcw_lamp = ft_inf->aebs_dwarn[FT_AEINF_FCW_LAMP] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_FCW_LAMP]) :0;  
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_LDW_ENABLE_ST] ,FT_AEBS_DWARN_TMOUT))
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
                                                       
                                
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_TG_Speed] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.relative_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.relative_speed[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0xFF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.relative_speed_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.relative_speed[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_TG_Speed] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_TG_Speed]) :0;  
                            }
 
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_BRAKE_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.brake_position_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.brake_position[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0xFF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.brake_position_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.brake_position[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_BRAKE_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_BRAKE_ST]) :0;  
                            }
 
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ACTIVE_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_active_status_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].aebs_active_status = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_active_status_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].aebs_active_status = ft_inf->aebs_dwarn[FT_AEINF_AEBS_ACTIVE_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_AEBS_ACTIVE_ST]) :0;  
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_AEBS_FO] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_work_stutus_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].aebs_work_stutus = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_work_stutus_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].aebs_work_stutus = ft_inf->aebs_dwarn[FT_AEINF_AEBS_FO] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_AEBS_FO]) :0;  
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_ESP1] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.esp_st_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].esp_st_1 = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.esp_st_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].esp_st_1 = ft_inf->aebs_dwarn[FT_AEINF_ESP1] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_ESP1]) :0;  
                            }
 
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_ESP2] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.esp_st_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].esp_st_2 = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.esp_st_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.aebs_esp[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].esp_st_2 = ft_inf->aebs_dwarn[FT_AEINF_ESP2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_ESP2]) :0;  
                            }  


                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_ReverseSw] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.transmiss_reve_switch_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.miss_xbr[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].transmiss_reve_switch = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.transmiss_reve_switch_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.miss_xbr[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].transmiss_reve_switch = ft_inf->aebs_dwarn[FT_AEINF_ReverseSw] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_ReverseSw]) :0;  
                            }  
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_XBR_SYS_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.XBR_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.miss_xbr[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].XBR_st = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.XBR_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.miss_xbr[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].XBR_st = ft_inf->aebs_dwarn[FT_AEINF_XBR_SYS_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_SYS_ST]) :0;  
                            }

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_3] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.XBR_ctrl_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.miss_xbr[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].XBR_ctrl = 0xF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.XBR_ctrl_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.miss_xbr[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].XBR_ctrl = ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_3] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_CTRL_3]) :0;  
                            }  
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_XBR_ACCLE_LIMIT] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.xbr_accle_limit_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.xbr_accle_limit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0xFF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.xbr_accle_limit_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.xbr_accle_limit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_XBR_ACCLE_LIMIT] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_XBR_ACCLE_LIMIT]) :0;  
                            } 

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_BRAKE_SWITCH] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.foot_brake_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].foot_brake = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.foot_brake_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].foot_brake = ft_inf->aebs_dwarn[FT_AEINF_BRAKE_SWITCH] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_BRAKE_SWITCH]) :0;  
                            } 

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.park_brake_lamp_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].park_brake_lamp_1 = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.park_brake_lamp_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].park_brake_lamp_1 = ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP]) :0;  
                            }   
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.park_brake_lamp_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].park_brake_lamp_2 = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.park_brake_lamp_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].park_brake_lamp_2 = ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_PARK_BRAKE_LAMP]) :0;  
                            } 

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_1] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.curse_exit_req_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].curse_exit_req_1 = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.curse_exit_req_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.brake_curse[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].curse_exit_req_1 = ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_1] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_1]) :0;  
                            }   

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_2] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.curse_exit_req_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].curse_exit_req_2 = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.curse_exit_req_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].curse_exit_req_2 = ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_2] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_CURSE_OUT_2]) :0;  
                            } 
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_FO] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.trail_aebs_work_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].trail_aebs_work_st = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.trail_aebs_work_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].trail_aebs_work_st = ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_FO] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_FO]) :0;  
                            } 

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_CON_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.trail_aebs_connect_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].trail_aebs_connect_st = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.trail_aebs_connect_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].trail_aebs_connect_st = ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_CON_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_ABS_CON_ST]) :0;  
                            } 
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_Trail_CON_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.trail_connect_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].trail_connect_st = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.trail_connect_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.trail_st[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].trail_connect_st = ft_inf->aebs_dwarn[FT_AEINF_Trail_CON_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_CON_ST]) :0;  
                            } 

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_CurrentGear] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.cur_gear_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.cur_gear[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0xFF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.cur_gear_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.cur_gear[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = ft_inf->aebs_dwarn[FT_AEINF_CurrentGear] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_CurrentGear]) :0;  
                            } 

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_WiperSw_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_resv[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].wrap_st = 0xF;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_st_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_resv[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].wrap_st = ft_inf->aebs_dwarn[FT_AEINF_WiperSw_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_WiperSw_ST]) :0;  
                            }        

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.resv_switch_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_resv[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].resv_switch_1 = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.resv_switch_1_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_resv[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].resv_switch_1 = ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw_ST]) :0;  
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw_ST] ,FT_AEBS_DWARN_TMOUT))
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.resv_switch_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x0;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_resv[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].resv_switch_2 = 0x3;
                            }
                            else
                            {
                                ft_aebs_content_cache.aebs_dwarn_cache_200.resv_switch_2_bit[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos] = 0x1;
                                ft_aebs_content_cache.aebs_dwarn_cache_200.wrap_resv[ft_aebs_content_cache.aebs_dwarn_cache_200.w_pos].resv_switch_2 = ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw_ST] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_Trail_ReverseSw_ST]) :0;  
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

                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_TurnLightSW] ,FT_AEBS_DWARN_PACK_TMOUT))
                            {
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, turn_lamp_bit);  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.lamp_st.turn_lamp =0xF; 
                            }
                            else  
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, turn_lamp_bit);   
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.lamp_st.turn_lamp =  ft_inf->aebs_dwarn[FT_AEINF_TurnLightSW] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_TurnLightSW]) :0;
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_HazardSw] ,FT_AEBS_DWARN_PACK_TMOUT))
                            {    
                                BITCLEAR(ft_aebs_dwarn_data.bitmap, danger_lamp_bit);  
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.lamp_st.danger_lamp = 0x3;
                            }
                            else
                            {
                                BITSET(ft_aebs_dwarn_data.bitmap, danger_lamp_bit); 
                                ft_aebs_dwarn_data.ft_aebs_dwarn_data.lamp_st.danger_lamp =  ft_inf->aebs_dwarn[FT_AEINF_HazardSw] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_HazardSw]) :0;
                            }
                            
                            if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_Trail_FAN_SW] ,FT_AEBS_DWARN_PACK_TMOUT))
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
#if 0
                                log_i(LOG_FOTON,"foton_aebs_dwarn_enqueue %d-%d-%d  %d:%d:%d queue_len = %d, ",ft_aebs_dwarn_data.ft_aebs_dwarn_data.year,
                                      ft_aebs_dwarn_data.ft_aebs_dwarn_data.mon,
                                      ft_aebs_dwarn_data.ft_aebs_dwarn_data.day,
                                      ft_aebs_dwarn_data.ft_aebs_dwarn_data.hour,
                                      ft_aebs_dwarn_data.ft_aebs_dwarn_data.min,
                                      ft_aebs_dwarn_data.ft_aebs_dwarn_data.sec,foton_aebs_dwarn_queue_get_len(&aebs_dwarn_queue)
                                      );
                        //    log_i(LOG_FOTON,"22222 ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_alarm[9].aebs_status = %d",ft_aebs_dwarn_data.ft_aebs_dwarn_data.aebs_alarm[9].aebs_status); 

#endif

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


                                if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_TurnLightSW] ,FT_AEBS_DWARN_PACK_TMOUT))
                                {
                                    ft_aebs_content_cache.aebs_dwarn_cache_1000.turn_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos] = 0x0;
                                    ft_aebs_content_cache.aebs_dwarn_cache_1000.lamp_st[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos].turn_lamp = 0xF;
                                }
                                else
                                {
                                    ft_aebs_content_cache.aebs_dwarn_cache_1000.turn_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos] = 0x1;
                                    ft_aebs_content_cache.aebs_dwarn_cache_1000.lamp_st[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos].turn_lamp = ft_inf->aebs_dwarn[FT_AEINF_TurnLightSW] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_TurnLightSW]) :0;  
                                }

                                if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_HazardSw] ,FT_AEBS_DWARN_PACK_TMOUT))
                                {
                                    ft_aebs_content_cache.aebs_dwarn_cache_1000.danger_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos] = 0x0;
                                    ft_aebs_content_cache.aebs_dwarn_cache_1000.lamp_st[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos].danger_lamp = 0x3;
                                }
                                else
                                {
                                    ft_aebs_content_cache.aebs_dwarn_cache_1000.danger_lamp_bit[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos] = 0x1;
                                    ft_aebs_content_cache.aebs_dwarn_cache_1000.lamp_st[ft_aebs_content_cache.aebs_dwarn_cache_1000.w_pos].danger_lamp = ft_inf->aebs_dwarn[FT_AEINF_HazardSw] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_AEINF_HazardSw]) :0;  
                                }
                                
                                if (ft_aebs_dwarn_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_AEINF_Trail_FAN_SW] ,FT_AEBS_DWARN_PACK_TMOUT))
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
                #endif
             }
				canmsg++;
		}
	}
	return 0;
}

int ft_aebs_dwarn_init(INIT_PHASE phase)
{
    int ret = 0,i;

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

				ret |= can_register_callback(ft_aebs_dwarn_can_cb);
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

static int ft_infocollect_get_dbc_data_tm_diff(int id,uint32_t time)
{
    if( id > 0)
  	{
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
		        return 1;			//超时，没收到报文
		    }
		    else 
		    {
		        return 0;		    //有报�?
		    }
		}
	}
	else 
		return 1;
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

static int ft_general_info_report(ft_stat_t *state,int current_charge_time, int charge)
{
	uint8_t sdata[1024] = {0};
	uint8_t bitmapHB = 0; /* the second byte of bitmap */
	uint8_t bitmap3B = 0; /* the third byte of bitmap */
    uint8_t bitmap4B = 0; /* the fourth byte of bitmap */
    uint8_t bitmap5B = 0; /* the five byte of bitmap */

	int slen = 0,ulen = 0, extLen = 0, dbInfoOffset = 0;
	int flowid = 0;
	int data_cnt = 0;
	int w_pos;
	candata_collect_report_t general_info_rpt;
	data_block_info_t * pInfo = &general_info_rpt.data_group_info.data_block_info;
	int cartype = get_car_type();
	
	memset(&general_info_rpt,0,sizeof(general_info_rpt));

	AEBS_DWARN_LOCK();
	ft_aebs_dwarn_pack_t *rpt;
	rpt = ft_aebs_dwarn_get_unuse_node(&ft_aebs_dwarn_realtm_lst,node_insert_before);

	flowid = ft_get_event_flowid();
	slen = ft_aebs_dwarn_pack_head_abstime(sdata,flowid);
	
	sdata[slen++] = 0x81;
	sdata[slen++] = 0x03;

	w_pos = slen;
	slen += 2;   //预留�?定义消息体长�?

	if(!ft_inf)
	{
	    AEBS_DWARN_UNLOCK();
		return -1;
	}

	general_info_rpt.pkg_total_snum = 1;
	general_info_rpt.pkg_total_snum = Reverse16(general_info_rpt.pkg_total_snum);
	general_info_rpt.pkg_num = 1;
	general_info_rpt.pkg_num = Reverse16(general_info_rpt.pkg_num);
	general_info_rpt.data_group_total_num = 1;
	memcpy(sdata+slen,&general_info_rpt,5);
	slen += 5;
	
	general_info_rpt.data_group_info.data_group_snum = 1;
	general_info_rpt.data_group_info.data_block_num = 1;
	memcpy(sdata+slen,&general_info_rpt.data_group_info,2);
	slen += 2;
	
	general_info_rpt.data_group_info.data_block_info.block_id = 0x1;

#if 0
	if(cartype == 3){
	    general_info_rpt.data_group_info.data_block_info.bitmap_sig_bit = 0x3 + 0x3 + 0x6;
	}else{
        general_info_rpt.data_group_info.data_block_info.bitmap_sig_bit = 0x3 + 0x3;
	}
#endif
	general_info_rpt.data_group_info.data_block_info.bitmap_sig_bit = FT_GEN_INFO_BIT_NUM;
	general_info_rpt.data_group_info.data_block_info.bitmap_sig_bit = Reverse16(general_info_rpt.data_group_info.data_block_info.bitmap_sig_bit);

    dbInfoOffset = slen;
    
	if(charge == 0x01)
	{
		if(ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_REMAIN_CHARGE_TIME],FT_INFOCOLLECT_TMOUT))
		{
			CLBIT(general_info_rpt.data_group_info.data_block_info.bitmap_info,0); 
		}
		else
		{
			STBIT(general_info_rpt.data_group_info.data_block_info.bitmap_info,0);	
			general_info_rpt.data_group_info.data_block_info.candata_info_len += 2;
			general_info_rpt.data_group_info.data_block_info.candata_rpt_signal[data_cnt] = ft_inf->aebs_dwarn[FT_DATA_REMAIN_CHARGE_TIME] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_REMAIN_CHARGE_TIME]) : 0x0;
			general_info_rpt.data_group_info.data_block_info.candata_rpt_signal[data_cnt] = Reverse16(general_info_rpt.data_group_info.data_block_info.candata_rpt_signal[data_cnt]);
			data_cnt++;
			
		}

		if(ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_REMAIN_RUN_MILA],FT_INFOCOLLECT_TMOUT))
		{
			CLBIT(general_info_rpt.data_group_info.data_block_info.bitmap_info,1); 
		}
		else
		{
			STBIT(general_info_rpt.data_group_info.data_block_info.bitmap_info,1);	
			general_info_rpt.data_group_info.data_block_info.candata_info_len += 2;
			general_info_rpt.data_group_info.data_block_info.candata_rpt_signal[data_cnt] = ft_inf->aebs_dwarn[FT_DATA_REMAIN_RUN_MILA] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_REMAIN_RUN_MILA]) : 0x0;
			general_info_rpt.data_group_info.data_block_info.candata_rpt_signal[data_cnt] = Reverse16(general_info_rpt.data_group_info.data_block_info.candata_rpt_signal[data_cnt]);
			data_cnt++;
		}
		
		STBIT(general_info_rpt.data_group_info.data_block_info.bitmap_info,2);
		general_info_rpt.data_group_info.data_block_info.candata_info_len += 2;
		general_info_rpt.data_group_info.data_block_info.candata_rpt_signal[data_cnt] += current_charge_time/60;
		general_info_rpt.data_group_info.data_block_info.candata_rpt_signal[data_cnt] = Reverse16(general_info_rpt.data_group_info.data_block_info.candata_rpt_signal[data_cnt]);
		data_cnt++;
		
		//general_info_rpt.data_group_info.data_block_info.candata_info_len = Reverse16(general_info_rpt.data_group_info.data_block_info.candata_info_len);
		memcpy(sdata+slen,&general_info_rpt.data_group_info.data_block_info,6);
		slen += FT_GEN_INFO_DATA_MIGRATION;
		
		memcpy(sdata+slen,general_info_rpt.data_group_info.data_block_info.candata_rpt_signal,data_cnt*2);
		slen += data_cnt*2;
	}	
	else
	{
		if(ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_REMAIN_RUN_MILA],FT_INFOCOLLECT_TMOUT))
		{
			CLBIT(general_info_rpt.data_group_info.data_block_info.bitmap_info,1); 
		}
		else
		{
			STBIT(general_info_rpt.data_group_info.data_block_info.bitmap_info,1);
			general_info_rpt.data_group_info.data_block_info.candata_info_len += 2;
			general_info_rpt.data_group_info.data_block_info.candata_rpt_signal[data_cnt] = ft_inf->aebs_dwarn[FT_DATA_REMAIN_RUN_MILA] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_REMAIN_RUN_MILA]) : 0x0;
			general_info_rpt.data_group_info.data_block_info.candata_rpt_signal[data_cnt] = Reverse16(general_info_rpt.data_group_info.data_block_info.candata_rpt_signal[data_cnt]);
			data_cnt++;
			
		}
		//general_info_rpt.data_group_info.data_block_info.candata_info_len = Reverse16(general_info_rpt.data_group_info.data_block_info.candata_info_len);
		memcpy(sdata+slen,&general_info_rpt.data_group_info.data_block_info,6);
		slen += FT_GEN_INFO_DATA_MIGRATION;

		memcpy(sdata+slen,general_info_rpt.data_group_info.data_block_info.candata_rpt_signal,data_cnt*2);
		slen += data_cnt*2;
	}

    // clear bits
    CLBIT(pInfo->bitmap_info, 3);
    CLBIT(pInfo->bitmap_info, 4);
    CLBIT(pInfo->bitmap_info, 5);

    CLBIT(pInfo->bitmap_info,  6);
    CLBIT(pInfo->bitmap_info,  7);
    CLBIT(bitmapHB, 0);
    CLBIT(bitmapHB, 1);
    CLBIT(bitmapHB, 2);
    CLBIT(bitmapHB, 3);
    
    CLBIT(bitmapHB, 4); /* SOH */
    CLBIT(bitmapHB, 5); /* Energy Regeneration Rank */
    CLBIT(bitmapHB, 6); /* EBI Switch */
    CLBIT(bitmapHB, 7); /* Energy Regeneration State */
    CLBIT(bitmap3B, 0); /* Power Battery Max Available Energy */
    CLBIT(bitmap3B, 1); /* Power Battery Current Charging Type */
    CLBIT(bitmap4B, 7); 
    CLBIT(bitmap5B, 0); 
    CLBIT(bitmap5B, 1); 
    CLBIT(bitmap5B, 2); 
    
    
    // SOE, bit4
    if(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY],FT_INFOCOLLECT_TMOUT)))
    {
        STBIT(pInfo->bitmap_info, 3);
        pInfo->soe = Reverse16((uint16_t)(dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY]) * 100));

        memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->soe, 2);
        extLen += 2;
    }

    // ready signal, bit5
    if(ft_inf->vehi.info[FT_VINF_READY] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_READY],FT_INFOCOLLECT_TMOUT)))
    {
        STBIT(pInfo->bitmap_info, 4);
        pInfo->readySig = (uint8_t)(dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_READY]));
        
        memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->readySig, 1);
        extLen += 1;
    }

    // power cosumption per hundred kilometers, bit6
    if(ft_inf->aebs_dwarn[FT_DATA_ENERGY_PER_100KM] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_ENERGY_PER_100KM],FT_INFOCOLLECT_TMOUT)))
    {
        STBIT(pInfo->bitmap_info, 5);
        pInfo->PwrConsume = Reverse16((uint16_t)(dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_ENERGY_PER_100KM]) * 10));

        memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->PwrConsume, 2);
        extLen += 2;
    }

    if(cartype == 3)
    {
        // hydrogen SOC
        if(ft_inf->aebs_dwarn[FT_DATA_HYDROGEN_SOC] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_HYDROGEN_SOC],FT_INFOCOLLECT_TMOUT)))
        {
            STBIT(pInfo->bitmap_info, 6);
            pInfo->hydrogenSoc = (uint8_t)(dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_HYDROGEN_SOC]));
            memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->hydrogenSoc, 1);
            extLen += 1;
        }

        // fuel cell running power
        if(ft_inf->aebs_dwarn[FT_DATA_FC_RUNNING_POWER] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_FC_RUNNING_POWER],FT_INFOCOLLECT_TMOUT)))
        {
            STBIT(pInfo->bitmap_info, 7);
            pInfo->fcRunningPower = (uint8_t)(dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_FC_RUNNING_POWER]));
            memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->fcRunningPower, 1);
            extLen += 1;
        }

        // fuel cell setting power
        if(ft_inf->aebs_dwarn[FT_DATA_FC_SETTING_POWER] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_FC_SETTING_POWER],FT_INFOCOLLECT_TMOUT)))
        {
            STBIT(bitmapHB, 0);
            pInfo->fcSettingPower = Reverse16((uint16_t)(dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_FC_SETTING_POWER]) * 10));
            memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->fcSettingPower, 2);
            extLen += 2;
        }

        // fuel cell work status code
        if(ft_inf->aebs_dwarn[FT_DATA_FC_WORKST_CODE] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_FC_WORKST_CODE],FT_INFOCOLLECT_TMOUT)))
        {
            STBIT(bitmapHB, 1);
            pInfo->fcWorkstCode = (uint8_t)(dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_FC_WORKST_CODE]));
            memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->fcWorkstCode, 1);
            extLen += 1;
        }

        // fuel cell fault rank
        if(ft_inf->aebs_dwarn[FT_DATA_FC_FAULT_RANK] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_FC_FAULT_RANK],FT_INFOCOLLECT_TMOUT)))
        {
            STBIT(bitmapHB, 2);
            pInfo->fcFaultRank = (uint8_t)(dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_FC_FAULT_RANK]));
            memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->fcFaultRank, 1);
            extLen += 1;
        }

        // fuel cell negative pole insulation resistance
        if(ft_inf->aebs_dwarn[FT_DATA_FC_NP_INS_RESISTANCE] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_FC_NP_INS_RESISTANCE],FT_INFOCOLLECT_TMOUT)))
        {
            STBIT(bitmapHB, 3);
            pInfo->fcNpResistance = Reverse16((uint16_t)(dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_FC_NP_INS_RESISTANCE])));
            memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->fcNpResistance, 2);
            extLen += 2;
        }
    }

    if(ft_inf->aebs_dwarn[FT_DATA_PWR_BAT_HEALTH_STATE] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_PWR_BAT_HEALTH_STATE],FT_INFOCOLLECT_TMOUT * 30)))
    {
        STBIT(bitmapHB, 4);
        pInfo->soh = (uint8_t)(dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_PWR_BAT_HEALTH_STATE]));
        memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->soh, 1);
        extLen += 1;
    }
    
    if((cartype == 0) || (cartype == 3))
    {
        if(ft_inf->aebs_dwarn[FT_DATA_ENERGY_REGEN_RANK] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_ENERGY_REGEN_RANK],FT_INFOCOLLECT_TMOUT * 30)))
        {
            STBIT(bitmapHB, 5);
            pInfo->energyRegenRank = (uint8_t)(dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_ENERGY_REGEN_RANK]));
            memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->energyRegenRank, 1);
            extLen += 1;
        }

        if(ft_inf->aebs_dwarn[FT_DATA_EBI_SWITCH_STATE] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_EBI_SWITCH_STATE],FT_INFOCOLLECT_TMOUT * 30)))
        {
            STBIT(bitmapHB, 6);
            pInfo->ebiSwitch = (uint8_t)(dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_EBI_SWITCH_STATE]));
            memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->ebiSwitch, 1);
            extLen += 1;
        }
    }

    if(!((cartype == 0) || (cartype == 3)))
    {
        if(ft_inf->aebs_dwarn[FT_DATA_ENERGY_REGEN_STATE] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_ENERGY_REGEN_STATE],FT_INFOCOLLECT_TMOUT * 30)))
        {
            STBIT(bitmapHB, 7);
            pInfo->energyRegenState = (uint8_t)(dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_ENERGY_REGEN_STATE]));
            memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->energyRegenState, 1);
            extLen += 1;
        }
    }

    if(ft_inf->aebs_dwarn[FT_DATA_PB_MAX_AVAIL_ENERGY] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_PB_MAX_AVAIL_ENERGY],FT_INFOCOLLECT_TMOUT * 30)))
    {
        STBIT(bitmap3B, 0);
        pInfo->pbMaxAvailEnergy = Reverse16((uint16_t)(dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_PB_MAX_AVAIL_ENERGY]) * 100));
        memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->pbMaxAvailEnergy, 2);
        extLen += 2;
    }
    
    if(ft_inf->vehi.info[FT_VINF_CHARGE_MODE] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_CHARGE_MODE],FT_INFOCOLLECT_TMOUT * 30)))
    {
        STBIT(bitmap3B, 1);
        pInfo->pbCurChgType = (uint8_t)(dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CHARGE_MODE]));
        memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->pbCurChgType, 1);
        extLen += 1;
    }
    //log_buf_dump(LOG_FOTON ," >>>> ", sdata, slen;

    #if FOTON_FIRMWARE_AMT
    if( (cartype == 0) || (cartype == 3) )
    {
        if(ft_inf->vehi.info[FT_VINF_DRIVER_DOOR_LOCK_STATE] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_DRIVER_DOOR_LOCK_STATE],FT_INFOCOLLECT_TMOUT * 30)))
        {
            STBIT(bitmap4B, 3);
            //log_o(LOG_FOTON ,"set 4bbit 4");
            pInfo->mechLatch = (uint8_t)(dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_DRIVER_DOOR_LOCK_STATE]));
            memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->mechLatch, 1);
            extLen += 1;
        }
        
        if(ft_inf->vehi.info[FT_VINF_DOOROPENSW] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_DOOROPENSW],FT_INFOCOLLECT_TMOUT * 30)))
        {
            STBIT(bitmap4B, 4);
            //log_o(LOG_FOTON ,"set 4bbit 5");
            pInfo->DoorTouch = (uint8_t)(dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_DOOROPENSW]));
            memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->DoorTouch, 1);
            extLen += 1;
        }
    }
    #endif

    if( (cartype == 0) || (cartype == 3) )
    {
        if(ft_inf->vehi.info[FT_VINF_ACCM_CMPSROPVOL] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ACCM_CMPSROPVOL],FT_INFOCOLLECT_TMOUT * 30)))
        {
            STBIT(bitmap4B, 7);
            pInfo->ACCM_CmpsrOpVol = (uint8_t)((dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ACCM_CMPSROPVOL]))/4);
            memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->ACCM_CmpsrOpVol, 1);
            extLen += 1;
        }
        if(ft_inf->vehi.info[FT_VINF_ACCM_CMPSROPRNT] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ACCM_CMPSROPRNT],FT_INFOCOLLECT_TMOUT * 30)))
        {
            STBIT(bitmap5B, 0);
            pInfo->ACCM_CmpsrOpCrnt = (uint8_t)(dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ACCM_CMPSROPRNT]) * 10);
            memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->ACCM_CmpsrOpCrnt, 1);
            extLen += 1;
        }
        if(ft_inf->vehi.info[FT_VINF_ACCM_CMPSRSTS] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ACCM_CMPSRSTS],FT_INFOCOLLECT_TMOUT * 30)))
        {
            STBIT(bitmap5B, 1);
            pInfo->ACCM_CmpsrSts = (uint8_t)(dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ACCM_CMPSRSTS]));
            memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->ACCM_CmpsrSts, 1);
            extLen += 1;
        }
        if(ft_inf->vehi.info[FT_VINF_VCU_VEHWEIGHT] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_VCU_VEHWEIGHT],FT_INFOCOLLECT_TMOUT * 30)))
        {
            STBIT(bitmap5B, 2);
            pInfo->VCU_St_VehWeight = (uint8_t)(dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_VCU_VEHWEIGHT]));
            memcpy(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen, &pInfo->VCU_St_VehWeight, 1);
            extLen += 1;
        }
    }
    // update len begin
    pInfo->candata_info_len += extLen;
    pInfo->candata_info_len = Reverse16(pInfo->candata_info_len);

#if 0
    if(cartype == 3){
        uint8_t * pData = (uint8_t *)(sdata + dbInfoOffset + 6 + data_cnt * 2 + extLen);
        int bytes = 0;
        
        memcpy(sdata + dbInfoOffset, &pInfo->block_id , 3);
        //*(sdata + dbInfoOffset + 3) = bitmapHB; /* high byte of bitmap */
        *(sdata + dbInfoOffset + 3) = pInfo->bitmap_info; /* high byte of bitmap */
        
        /* shift all bytes in data section to the right by one byte */
        while(bytes < (data_cnt * 2 + extLen))
        {
            *(pData - bytes) = *(pData - bytes - 1);
            bytes++;
        }

        memcpy(sdata + dbInfoOffset + 4, &pInfo->bitmap_info, 3);
        *(sdata + dbInfoOffset + 4) = bitmapHB;
        
        extLen += 1;
    }else{
        memcpy(sdata + dbInfoOffset, &pInfo->block_id , 6);
    }
#else
    uint8_t * pData = (uint8_t *)(sdata + dbInfoOffset + FT_GEN_INFO_DATA_MIGRATION + data_cnt * 2 + extLen);
    int bytes = 0;
    
    memcpy(sdata + dbInfoOffset, &pInfo->block_id , 3);
    //*(sdata + dbInfoOffset + 3) = bitmapHB; /* high byte of bitmap */
    *(sdata + dbInfoOffset + 3) = pInfo->bitmap_info; /* first byte of bitmap */
    
    /* 
       *  shift all bytes in data section to the right by one byte if bitmap got two bytes, meanwhile FT_BITMAP_EXTRA_OFFSET should be 0 
       *  by two bytes if bitmap got three bytes, meanwhile FT_BITMAP_EXTRA_OFFSET should be 1 
       *  by three bytes if bitmap got three bytes, meanwhile FT_BITMAP_EXTRA_OFFSET should be 2  etc
       */
    while(bytes < (data_cnt * 2 + extLen))
    {
        *(pData - bytes + FT_BITMAP_EXTRA_OFFSET) = *(pData - bytes - 1);
        bytes++;
    }

    memcpy(sdata + dbInfoOffset + 4 + FT_BITMAP_EXTRA_OFFSET + FT_GEN_INTO_OFFSET , &pInfo->bitmap_info, 3);
    *(sdata + dbInfoOffset + 4) = bitmapHB;
    *(sdata + dbInfoOffset + 5) = bitmap3B;
    *(sdata + dbInfoOffset + 6) = bitmap4B;
    *(sdata + dbInfoOffset + 7) = bitmap5B;

    extLen += (1 + FT_BITMAP_EXTRA_OFFSET );
#endif
    slen += (extLen);
    // update len end
    
	ulen = slen - 15;
	sdata[w_pos++] = ulen>>8;
	sdata[w_pos++] = ulen;

	memcpy(rpt->data,sdata,slen);
	
	rpt->len = slen;

	rpt->ack = 0;
	rpt->flowid = flowid;
	rpt->cust_msgid = 0x8103;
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
    uint8_t  ccs_switch = 0;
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
#if 1
    memset(tmpbuffer,0,sizeof(tmpbuffer));
    i = sizeof(tmpbuffer); 
    cfg_get_para(PARA_CFG_ID_FTZK_SW_VERSION, &tmpbuffer, &i);
    i = strlen(tmpbuffer);
    rpt->data[len++] = i;
    strcpy((char *)(rpt->data+len), tmpbuffer);
    len += i;
    data_len += ( 3 + i);
    log_i(LOG_FOTON,"F002 i=%d data=%s",i,tmpbuffer);
#else
    rpt->data[len++] = strlen(FTZK_SW_VERSION); //固件
    #if FOTON_FIRMWARE_INTB && defined(FUNC_CAR_38)
    if(dev_get_part_no() == L179400000092)
    {
        strcpy((char *)(rpt->data+len), FTZK_SW_VERSION_92);
    }else
    #endif
    {
        strcpy((char *)(rpt->data+len), FTZK_SW_VERSION);
    }
    len+=strlen(FTZK_SW_VERSION);
    data_len+=(3+strlen(FTZK_SW_VERSION));
#endif

    //0xF003
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x03;  
#if 1
    memset(tmpbuffer,0,sizeof(tmpbuffer));
    i = sizeof(tmpbuffer); 
    cfg_get_para(PARA_CFG_ID_FTZK_HW_VERSION, &tmpbuffer, &i);
    i = strlen(tmpbuffer);
    rpt->data[len++] = i;
    strcpy((char *)(rpt->data+len), tmpbuffer);
    len += i;
    data_len += ( 3 + i);
    log_i(LOG_FOTON,"F003 i=%d data=%s",i,tmpbuffer);
#else
    rpt->data[len++] = strlen(FTZK_HW_VERSION);     //�?�?
    #ifdef FUNC_CAR_38
    if(dev_get_part_no() == L179400000092)
    {
        strcpy((char *)(rpt->data+len), FTZK_HW_VERSION_92);
    }else
    #endif
    {
        strcpy((char *)(rpt->data+len), FTZK_HW_VERSION);
    }
    len+=strlen(FTZK_HW_VERSION); 
    data_len+=(3+strlen(FTZK_HW_VERSION));
#endif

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
    i = gps_atgm_get_hwinfo( plat, FT_PTF_CONFIG_WORD_LENGTH);
    rpt->data[len++] = i;
    memcpy( (rpt->data)+len , plat , i);
    len += i;
    data_len += (3 + i);

    //0xF00E
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x0E;
    i = gps_atgm_get_serial( plat, FT_PTF_CONFIG_WORD_LENGTH);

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
    if (ft_get_cartype() == FT_M4_EV_VEHICLE || ft_get_cartype() == FT_M4_FUEL_VEHICLE )
    {
        rpt->data[len++] = 0x04;
    }
    else{
        rpt->data[len++] = 0x00;
    }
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

    //0xF017
    param_count++;
    rpt->data[len++] = 0xF0;
    rpt->data[len++] = 0x17;
    rpt->data[len++] = 1;   //1 byte
    rpt->data[len++] = ft_get_cartype();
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
#ifdef FUNC_CAR_38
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
  }else
#endif
  {
    log_e(LOG_FOTON, "get ioTSecuSrvversion failed !!!");
    return 0;
  }
}
// 获取证书编号 返回值为 证书编号长度 
unsigned int get_certificate_serial_number(unsigned char * buf, unsigned int *slen)
{
#ifdef FUNC_CAR_38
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
  }else
#endif
  {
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
  cfg_get_eol_para(EOL_CFG_ITEM_SN_NUM, dev_sn, &sn_len);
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
#ifdef FUNC_CAR_38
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
#endif
  return err;
}
int ft_get_certtime(RTCTIME * effective_date ,RTCTIME * expiry_date )
{
#ifdef FUNC_CAR_38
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
  }else
#endif
  {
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
#ifdef FUNC_CAR_38
  buf[pos++] = (szitrus_check_self_result()==0)?1:0 ; //SDK 状�?  1:正常 0:不�?�常
#else
    buf[pos++] = 0;
#endif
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
        AEBS_DWARN_UNLOCK();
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

	if(state->online == 1 && login_flag == 1 && ( dev_get_KL15_signal() || ft_get_chg_state()) )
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
	uint8_t fda_func_control = 0;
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
	cfg_get_para(CFG_ITEM_FDA_FUNCCONTROL,&fda_func_control,&cfglen);
	sdata[slen++] = 0xF0;
	sdata[slen++] = 0x06;
	sdata[slen++] = 0x01;
	sdata[slen++] = fda_func_control;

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
	uint8_t fda_func_control = 0;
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
				cfg_get_para(CFG_ITEM_FDA_FUNCCONTROL,&fda_func_control,&cfglen);
				sdata[slen++] = 0xF0;
				sdata[slen++] = 0x06;
				sdata[slen++] = 0x01;
				sdata[slen++] = fda_func_control;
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

