#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>	
#include <pthread.h>
#include <sys/time.h>
#include "com_app_def.h"
#include "init.h"
#include "log.h"
#include "list.h"
#include "can_api.h"
#include "gps_api.h"
#include "foton.h"
#include "foton_api.h"
#include "cfg_api.h"
#include "shell_api.h"
#include "timer.h"
#include "../support/protocol_038.h"
#include "dev_rw.h"
#include "dir.h"
#include "diag.h"
#include "rds.h"
#include "dev_api.h"
#include "foton_data.h"
#include "foton_queue.h"
#include "../../../include/udef_cfg_api.h"
#include "can.h"

extern ft_info_t *ft_inf;

#define FT_RPTTYPE_BIGDATA   0x0C
#define FT_RPTTYPE_BIGDATA_DELAY   0x0C

#define FT_MAX_BIGDATA_NODE       300
#define FT_CANBIGDAT_TMOUT    3*1000  /*3s*/

#define FT_BIGDATA_VERSION    CAN_BUS_DATA_OR_LC_DATA_MAJOR_VER//0x3E      //version 

#define FT_BIGDATA_ERRCODE_MAX  276

#define FT_BIGDATA_SPEED_TMOUT    	2*1000 /*2s*/    
#define FT_BIGDATA_TMOUT    		10*1000 /*10s*/   

#define FT_BIGDATA_FREQ_TMOUT    	20	/*20s*/  
#define FT_BIGDATA_ERRCODE_TMOUT	20 /*20s*/


#define FT_BIGDATA_CACHE_PATH   COM_SDCARD_DIR"/foton/"
#define FT_BIGDATA_CACHE_SIZE   (1 << 16)
#define FT_BIGDATA_CACHE_MASK   (FT_BIGDATA_CACHE_SIZE - 1)
#define FT_BIGDATA_CACHE_GRADE  6

static int ft_bigdata_index_r, ft_bigdata_index_w;
static int ft_bigdata_index_get_flag = 0;

static ft_bigdata_pack_t  ft_bigdatamem[FT_MAX_BIGDATA_NODE];
static list_t     ft_bigdata_free_lst;
static list_t     ft_bigdata_realtm_lst;	//�մ����ʵʱ����(���ͱ���)
static list_t     ft_bigdata_delay_lst;		//��������(��Ų�������)(���ͱ���)
static list_t     ft_bigdata_trans_lst;		//�ȴ�ƽ̨Ӧ��ı���

static pthread_mutex_t ft_bigdatamtx;

extern char srv_evt_enable;   

#define BIGDAT_LOCK()          pthread_mutex_lock(&ft_bigdatamtx)
#define BIGDAT_UNLOCK()        pthread_mutex_unlock(&ft_bigdatamtx)

static pthread_mutex_t ft_bigdata_amb_mtx1;
static pthread_mutex_t ft_bigdata_amb_mtx2;

#define BIGDATA_AMB_LOCK1()          pthread_mutex_lock(&ft_bigdata_amb_mtx1)
#define BIGDATA_AMB_UNLOCK1()        pthread_mutex_unlock(&ft_bigdata_amb_mtx1)

#define BIGDATA_AMB_LOCK2()          pthread_mutex_lock(&ft_bigdata_amb_mtx2)
#define BIGDATA_AMB_UNLOCK2()        pthread_mutex_unlock(&ft_bigdata_amb_mtx2)

static int charge_heat_amb_flag = 0;
static int charge_heat_amb_calc_fail_flag = 0;

static int trip_amb_flag = 0;
static int trip_amb_calc_fail_flag = 0;

static uint16_t tripintv = 0;	//�г����ݱ����ϱ����

static uint16_t no_report_data_time = 0;	//���ϱ�����ʱ��


static uint16_t averambtemperintv = 0;	//ƽ�������¶Ȳɼ�ʱ����	

static uint16_t tripaverambtemperintv = 0;	//�����ϴ��г̽���ƽ�������¶Ȳɼ�ʱ����	

int  ft_bigdata_igoff_datafinish = 1;
int  ft_bigdata_readyoff_datafinish = 1;

int  ft_bigdata_chargeoff_datafinish = 1;
int  ft_bigdata_charge_evt_flag = 0;


typedef enum
{
	node_insert_before,
    node_insert_after,
} ft_bigdata_list_insert_dir;

typedef enum
{
    FT_EVENT_DATA = 0x0001,	//�¼�������
    FT_TRIP_DATA,			//�г�����
    FT_CHARGE_DATA,			//�������	
    FT_DIST_DATA,			//�ֲ�����
    FT_FREQ_DATA,			//Ƶ��ͳ��
    FT_FAULT_DATA,			//���ϲɼ�
} FT_BIGDATA_EVENT_TYPE;

typedef enum
{
    FT_GEAR_SPEED = 0x01,		//��λ/ת�ٷֲ�
    FT_GEAR_TROQUE,				//��λ/Ť�طֲ�
    FT_SPEED_TORQUE,			//ת��/Ť�طֲ���ʱ�䣩
    FT_SPEED_POWER,				//ת��/���ʷֲ���ʱ�䣩
    FT_SPEED_INSTPOWER,			//����/˲ʱ���ʷֲ���ʱ�䣩
    FT_POWER_CTRL_TEMP,			//�������/��������������ֲ�
    FT_POWER_MOTOR_TEMP,		//�������/��������ֲ�
    FT_TROQUE_MOTOR_TEMP,		//���Ť��/��������ֲ�
    FT_POWER_BATT_TEMP,			//������ع���/������������ֲ�
    FT_POWER_DCDC_TEMP,			//DCDCģ�鹦��/DCDCģ�������ֲ�
//  FT_CUR_CHARGESOCK_TEMP ,	//������/�����������ֲ�
    FT_SPEED_DISTRB= 0x0c,		//���ٷֲ���ʱ��/��̣�
    FT_ACCPAD_DISTRB,			//����̤�忪�ȷֲ���ʱ��/��̣�
    FT_GEAR_DISTRB,				//��λ�ֲ���ʱ��/��̣�
    FT_ALTITUBE_DISTRB,			//���ηֲ���ʱ��/��̣�
} FT_BIGDATA_DISTB_TYPE;		//�ֲ�����

typedef enum
{
	FT_ST_HIGH_BEAM = 0x01,	//Զ���״̬
	FT_ST_LOW_BEAM,			//�����״̬
	FT_ST_SEAT_BELT,		//��ȫ��״̬
	FT_ST_BRAK,				//ɲ���ƶ�״̬
	FT_ST_L_GLASS_LIFTER,	//��ಣ��������״̬
	FT_ST_R_GLASS_LIFTER,	//�Ҳಣ��������״̬
	FT_ST_DRV_SIDE_DOOR,	//��ʻ�೵��״̬
	FT_ST_PASS_SIDE_DOOR,	//�˿Ͳ೵��״̬
	FT_ST_SPEAK,			//����״̬
	FT_ST_WIPER,			//���״̬
	FT_ST_GEAR,				//ʵ�ʵ�λ
}FT_BIGDATA_FREQUENCY_TYPE;

#if 0
typedef enum
{
	FT_SOC_LOW_WARN = 0x50010109,	//
	FT_MCU_RESOLVER_BREAKDOWN = 0x111,		

}FT_BIGDATA_ERRCODE_TYPE;
#endif


uint32_t bigdata_errcodeno[FT_BIGDATA_ERRCODE_MAX] =     \
{
	0x50280209,0x50290309,0x50300309,0x50180209,0x50010109,0x50310309,0x50150209,0x50100209,0x50110209,0x50120209,  \
	0x50160209,0x502F0309,0x53050109,0x501D0209,0x53040109,0x50330309,0x51550209,0x50020109,  \
	0x50030209,0x50040209,  \
	0x50050209,0x50060209,0x50070209,0x50080109,0x50090109,0x500A0309,0x500B0109,0x500C0109,0x500D0109,0x500E0209,  \
	0x500F0109,0x50130109,0x50140209,0x50170209,0x50190109,0x501A0109,0x501B0109,0x501C0109,0x501E0109,0x501F0209,  \
	0x50210209,0x50220209,0x50230109,0x50240109,0x50250109,0x50260109,0x50270109,0x502A0309,0x502B0109,0x502C0109,  \
	0x502D0309,0x502E0309,0x50320309,0x51010109,0x51030109,0x51040109,0x51050109,0x51060109,0x51070109,0x51080109,  \
	0x51090109,0x510A0109,0x510B0109,0x510C0109,0x510D0109,0x510E0109,0x510F0109,0x51100109,0x51110109,0x51120109,  \
	0x51130109,0x51140109,0x51150109,0x51160109,0x51170109,0x51180109,0x51190109,0x511A0109,0x511B0109,0x511C0109,  \
	0x511D0109,0x511E0109,0x511F0109,0x51200109,0x51210109,0x51220109,0x51230109,0x51240109,0x51250109,0x51260109,  \
	0x51270109,0x51280109,0x51290109,0x512A0109,0x512B0109,0x512C0109,0x512D0209,0x512E0209,0x512F0209,0x51300209,  \
	0x51310209,0x51320209,0x51330209,0x51340209,0x51350209,0x51360109,0x51370109,0x51380109,0x51390109,0x513A0109,  \
	0x513B0109,0x513C0109,0x513D0109,0x513E0109,0x513F0209,0x51400209,0x51410209,0x51420209,0x51430209,0x51440209,  \
	0x51450209,0x51460209,0x51470209,0x51480209,0x51490209,0x514A0209,0x514B0209,0x514C0209,0x514D0309,0x514E0309,  \
	0x514F0209,0x51500209,0x51510209,0x51520209,0x51530209,0x52020109,0x52030109,0x52040109,0x52050109,0x52060109,  \
	0x52070109,0x52080109,0x52090109,0x57070109,0x520B0109,0x57080109,0x53010109,0x53020109,0x53030109,0x53060109,  \
	0x53070209,0x53080209,0x53090209,0x530A0209,0x530B0209,0x530C0209,0x530D0209,0x530E0209,0x530F0209,0x53100209,  \
	0x53110209,0x53120209,0x53130209,0x53140209,0x53150209,0x53160209,0x53170109,0x53180209,0x53190209,0x531A0209,  \
	0x531B0309,0x531C0309,0x531D0309,0x531E0209,0x531F0209,0x53200209,0x53210209,0x53220209,0x53230209,0x53240209,  \
	0x53250209,0x53260209,0x53270309,0x53280209,0x53290209,0x532A0209,0x532B0209,0x532C0209,0x532D0209,0x532E0209,  \
	0x532F0109,0x53300209,0x53310309,0x53320209,0x53330209,0x50200109,0x53340309,     								\

	//new add
	0x50340109,0x50350109,0x50360109,0x50370109,0x50380109,0x50390109,0x503A0109,0x503B0109,0x503C0109,0x503D0109,  \
	0x503E0109,0x503F0109,0x50400109,0x50410109,0x50420109,0x50430109,0x50440109,0x50450109,0x50460109,0x50470109,  \
	0x50480109,0x50490109,0x504A0109,0x504B0109,0x504C0109,0x504D0109,0x504E0109,0x504F0109,0x50500109,0x50510109,	\
	0x50520209,0x50530209,0x50540209,0x50550309,0x50560309,0x520E0109,0x54010109,0x54020109,0x54030109,0x54040109,  \
	0x54050109,0x54060109,0x54070109,0x54080109,0x54090109,0x540A0109,0x540B0109,0x540C0109,0x540D0109,0x540E0109,  \
	0x540F0109,0x54100109,0x54110109,0x54120109,0x55010209,0x55020209,0x55030209,0x55040209,0x55050209,0x55060209,  \
	0x55070209,0x55080209,0x55090209,0x56010109,0x56020109,0x56030109,0x56040109,0x56050109,0x56060109,0x56070109,  \
	0x56080109,0x57010109,0x57020109,0x57030109,0x57040109,0x57050109,0x57060109,  									\



	0x51020109,0x51540309							\
};





/* BIGDATATIME structure */
typedef struct
{
    unsigned char     year;  /* year value - [0,4095] */
	unsigned char     mon;    /* month value - [1,12] */
	unsigned char     mday;   /* day of the month value - [1,31] */
	unsigned char     hour;   /* hour value - [0,23] */
	unsigned char     min;    /* minute value - [0,59] */
	unsigned char     sec;    /* second value - [0,59] */
} BIGDATA_TIME;



/************************������************************/
/* �ƶ����� */
typedef struct
{
	BIGDATA_TIME start_time;		//��ʼʱ��
	BIGDATA_TIME end_time;			//����ʱ��
	int start_longitude;			//��ʼ����
	int start_latitude;				//��ʼγ��
	int end_longitude;				//��������
	int end_latitude;				//����γ��
	uint16_t odo;					//�������
	uint16_t start_speed;			//��ʼ�ٶ�
	uint16_t end_speed;				//�����ٶ�
	uint8_t aver_deceleration;		//ƽ�����ٶ�
	uint16_t altitude;				//���θ߶�
}__attribute__ ((packed)) ft_brak_t;

/* ����/���� */
typedef struct
{
	char evt;						//�¼�����
	BIGDATA_TIME start_time;		//��ʼʱ��
	BIGDATA_TIME end_time;			//����ʱ��
	int start_longitude;			//��ʼ����
	int start_latitude;				//��ʼγ��
	int end_longitude;				//��������
	int end_latitude;				//����γ��
	uint16_t min_speed;				//����ٶ�
	uint16_t max_speed;				//��С�ٶ�
	uint16_t odo;					//�������
}__attribute__ ((packed)) ft_acc_decele_t;

/* ������� */
typedef struct
{
	char evt;								//��緽ʽ		0x0������   0x1�����  
	BIGDATA_TIME heat_start_time;			//��ؼ��ȿ�ʼʱ��
	BIGDATA_TIME heat_end_time;				//��ؼ��Ƚ���ʱ��
	BIGDATA_TIME charge_start_time;			//��ʼ���ʱ��
	BIGDATA_TIME charge_end_time;			//�������ʱ��
	uint16_t init_remain_energy;			//��ʼʣ������
	uint16_t term_remain_energy;			//��ֹʣ������
	uint16_t actual_charge;					//ʵ�ʳ����
	uint16_t input_power;					//�������
	uint8_t charge_effic;					//���Ч��
	uint8_t aver_amb_temp;					//ƽ�������¶�
	uint16_t max_aver_charge_curr;			//���ƽ��������
	uint8_t max_aver_charge_socket_temper;	//���������ƽ������
	uint16_t aver_fast_charge_power;		//��䶯�����ƽ������
	uint8_t aver_fast_charge_temper;		//��䶯���������
}__attribute__ ((packed)) ft_charge_t;

/* �ٹ����ܺ� */
typedef struct
{
	BIGDATA_TIME start_time;				//��ʼʱ��
	BIGDATA_TIME end_time;					//����ʱ��
	uint16_t init_remain_energy;			//��ʼʣ������
	uint16_t term_remain_energy;			//��ֹʣ������
	uint32_t init_mile;						//��ʼ���
	uint32_t term_mile;						//�������
	uint16_t hundred_km_energy;				//�ۺϰٹ����ܺ�
	uint16_t normal_time;					//������ʱ��
	uint16_t normal_energy;					//�������ܺ�
	uint16_t normal_mile;					//�����������
	uint16_t normal_hundred_km_energy;		//�����°ٹ����ܺ�
	uint16_t cold_time;						//������ʱ��
	uint16_t cold_energy;					//�������ܺ�
	uint16_t cold_mile;						//���������
	uint16_t cold_hundred_km_energy;		//����ٹ����ܺ�
	uint16_t heat_time;						//������ʱ��
	uint16_t heat_energy;					//�������ܺ�
	uint16_t heat_mile;						//���������
	uint16_t heat_hundred_km_energy;		//���Ȱٹ����ܺ�
	uint8_t aver_amb_temp;					//ƽ�������¶�
}__attribute__ ((packed)) ft_hundred_km_energy_t;

typedef struct 
{
	int32_t motor_temper;	//����¶�
	int32_t motor_ctrl_temper;//����������¶�
}ft_aver_amb_temper_t;

typedef struct		
{
	uint16_t sec;				//��ʱ��
	uint32_t mile:24;		//�����	24λ
	uint8_t tag1;
	uint8_t tag2;
	
}__attribute__ ((packed))ft_time_mile_t;		//ʱ����̽ṹ��	

typedef struct		
{
	uint16_t sec;				//��ʱ��
	uint8_t tag1;
	uint8_t tag2;
}__attribute__ ((packed))ft_time_t;		//ʱ��ṹ��	


typedef struct		
{
	uint16_t power;		//����
	uint8_t temper;		//�¶�
}__attribute__ ((packed))ft_power_temper_t;		//�����¶Ƚṹ��	

typedef struct		
{
	uint16_t torque;		//Ť��
	uint8_t temper;			//�¶�
}__attribute__ ((packed))ft_power_torque_t;		//Ť���¶Ƚṹ��	

typedef struct		
{
	uint16_t power;		//����
	uint8_t temper;		//�¶�
}__attribute__ ((packed))ft_dcdc_power_temper_t;		//dcdc�����¶Ƚṹ��	

typedef struct		
{
	uint16_t curr;		//����
	uint8_t temper;		//�¶�
}__attribute__ ((packed))ft_charge_curr_temper_t;		//������/�����������ֲ�

typedef struct		
{
	uint16_t sec;				//��ʱ��
	uint32_t mile:24;		//�����	24λ
	uint8_t tag1;	
}__attribute__ ((packed))ft_time_mile_single_t;		//ʱ����̽ṹ��	


typedef struct 
{
	uint32_t errcode;
	uint32_t errseq;
	uint32_t last_errcode;
	uint32_t errcode_cnt;
	uint32_t last_confirmed_errcode;
}ft_errcode_var_t;



typedef struct
{
	ft_time_mile_t gear_speed[9][18];			//��λת�ٷֲ�
	ft_time_mile_t gear_troque[9][20];			//��λ/Ť�طֲ�
	ft_time_t speed_troque[18][20];				//ת��/Ť�طֲ���ʱ�䣩
	ft_time_t speed_power[18][14];				//ת��/���ʷֲ���ʱ�䣩
	ft_time_t speed_instant_power[13][17];		//����/˲ʱ���ʷֲ���ʱ�䣩
	ft_power_temper_t motor_power_ctrltemper;	//�������/��������������ֲ�
	ft_power_temper_t motor_power_temper;		//�������/��������ֲ�
	ft_power_torque_t motor_torque_temper;		//���Ť��/��������ֲ�
	ft_power_temper_t batt_power_temper;		//������ع���/������������ֲ�
	ft_dcdc_power_temper_t 	dcdc_power_temper;	//DCDCģ�鹦��/DCDCģ�������ֲ�
//	ft_charge_curr_temper_t	charge_curr_temper;	//������/�����������ֲ�
	ft_time_mile_single_t speed[14];				//���ٷֲ���ʱ��/��̣�
	ft_time_mile_single_t accpad[11];				//����̤�忪�ȷֲ���ʱ��/��̣�
	ft_time_mile_single_t gear[9];					//��λ�ֲ���ʱ��/��̣�
	ft_time_mile_single_t altitudebak[9];			//���ηֲ���ʱ��/��̣�
}__attribute__ ((packed))ft_distrib_data_t;		//�ֲ�����

typedef struct
{
	float gear_speed_mile[9][18];			//��λת�ٷ����
	float gear_troque_mile[9][20];			//��λ/Ť�طֲ�
	float speed_mile[13];				//���ٷֲ���ʱ��/��̣�
	float accpad_mile[11];				//����̤�忪�ȷֲ���ʱ��/��̣�
	float gear_mile[9];					//��λ�ֲ���ʱ��/��̣�
	float altitudebak_mile[9];			//���ηֲ���ʱ��/��̣�
}__attribute__ ((packed))ft_distrib_mile_t;		//�ֲ��������


typedef struct 
{
	float motor_output_power;		//�������
	uint32_t motor_ctrl_temper;		//�������������
	float motor_output_power_2;		//�����������ĵ������
	uint32_t motor_temper;			//�������
	float motor_torque;				//���Ť��
	float batt_power;				//������ع���
	uint32_t single_cell_temper;	//�����оƽ���¶�
	float dcdc_power;				//DCDCģ�鹦��
	uint32_t dcdc_temper;			//DCDCģ�������ֲ�
//	uint32_t charge_curr;			//������
//	uint32_t charge_sock_temper;	//�������¶�
}ft_temperup_t;

typedef struct 
{
    int id;
    uint32_t temper_up_start_calc_flag;
}ft_temperup_id;


typedef struct 
{
	float charge_curr;				//������
	uint32_t charge_sock_temper;	//�������¶�
}ft_chargetemper_t;


typedef struct		
{
	uint8_t id;
	BIGDATA_TIME start_time;
	uint8_t data;
}__attribute__ ((packed))ft_frequency_data_t;		//Ƶ������ͳ��

typedef struct		
{
	uint32_t code;
	uint8_t seq;
	uint8_t time_offset;
	uint8_t state;
}__attribute__ ((packed))ft_errcode_data_t;		//���ϱ���



/* FOTON bigdata information structure */
typedef struct _ft_bigdata_info_t
{
	ft_brak_t brak_info;	
	ft_acc_decele_t  acc_decele_info;
	ft_charge_t  charge_info;
	ft_hundred_km_energy_t hundred_km_energy_info;
	ft_distrib_data_t distrib_info;
	ft_frequency_data_t frequency_info[400];
	ft_errcode_data_t errcode_info[300];
}ft_bigdata_info_t;

ft_bigdata_info_t ft_bigdata_info;

char calc_aver_amb_temper_flag = 0;

FOTON_QUEUE acc_queue;
FOTON_QUEUE dec_queue;

static void motor_temperature_event();
extern ft_bigdata_pack_t* ft_bigdata_get_unuse_node(list_t *list,ft_bigdata_list_insert_dir dir);
extern uint32_t ft_data_gpsconv(double dddmm);

uint16_t Reverse16(uint16_t value) \
	{ return (value & 0xFF00U) >> 8 | (value & 0x00FFU) << 8; }

uint32_t Reverse24(uint32_t value) \
   { return (value & 0x000000FFU) << 16 | (value & 0x00FF0000U) >> 16 | (value & 0x0000FF00U); }

uint32_t Reverse32(uint32_t value) \
   { return (value & 0x000000FFU) << 24 | (value & 0x0000FF00U) << 8 | \
   (value & 0x00FF0000U) >> 8 | (value & 0xFF000000U) >> 24; }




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
    int dstLen = srcLen/2; //??????????????3/2=1
    int srcIndex = 0;
	int bytesIndex;
    for (bytesIndex = 0; bytesIndex < dstLen; ++bytesIndex)
    {
        srcIndex = bytesIndex*2;
        byteHigh = src[srcIndex] - '0';
        byteLow = src[srcIndex+1] - '0';
        dst[bytesIndex] = (byteHigh<<4) | byteLow;
    }
 
    if (srcLen > dstLen*2) // ??????
    {
        dst[dstLen] = (src[srcLen-1]-'0') << 4;
    }
    return true;
}


static int ft_bigdata_get_dbc_data_tm_diff(int id,uint32_t time)
{
    if( id > 0)
  	{
		if (ft_get_cantag_uptime_by_mcu() <= time)
		{
			if (dbc_get_signal_last_uptime(id) > 0)
				return 0;
			else
				return 1;
		}
		else
		{
			if (ft_get_cantag_uptime_by_mcu() > dbc_get_signal_last_uptime(id) + time)
			{
		        return 1;			//��ʱ��û�յ�����
		    }
		    else 
		    {
		        return 0;		    //�б���
		    }
		}
	}
	else 
		return 1;
}


void bigdata_get_time(BIGDATA_TIME* time,RTCTIME rtctime)
{
	time->year = rtctime.year - 2000;
	time->mon = rtctime.mon;
	time->mday = rtctime.mday;
	time->hour = rtctime.hour;
	time->min = rtctime.min;
	time->sec = rtctime.sec;
}

int ft_bigdata_cache_read(int fd, uint8_t *buf, int len)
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

int ft_bigdata_cache_write(int fd, uint8_t *buf, int len)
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

static int ft_bigdata_cache_check_sum(uint8_t *data, int len)
{
    uint8_t cs = 0;

    while (len--)
    {
        cs ^= *data++;
    }

    return cs;
}


static int ft_bigdata_cache_load_info(int *index_r, int *index_w)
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

    if ((fd = open(FT_BIGDATA_CACHE_PATH"bigdata_cache_info", O_RDONLY)) < 0)
    {
        log_e(LOG_FOTON, "open cache_info fail %s",strerror(errno));
        if(errno == 2)//no file result in fail
        {
            log_e(LOG_FOTON,"create new file");
            if((fd = open( FT_BIGDATA_CACHE_PATH"bigdata_cache_info" , O_CREAT)) >= 0)
            {
                close(fd);
            }
            if((fd = open( FT_BIGDATA_CACHE_PATH"bigdata_cache_data" , O_CREAT)) >= 0)
            {
                close(fd);
            }
        }
        *index_r = *index_w = 0;
        return 1;
    }

    if (ft_bigdata_cache_read(fd, info, 9) != 9 || ft_bigdata_cache_check_sum(info, 8) != info[8])
    {
        log_e(LOG_FOTON, "read bigdata_cache_info fail %s",strerror(errno));
        *index_r = *index_w = 0;
        close(fd);
        return 2;
    }

    memcpy(index_r, info, 4);
    memcpy(index_w, info + 4, 4);
    close(fd);
    log_o(LOG_FOTON, "read bigdata_cache_info, index_r=%d, index_w=%d", *index_r, *index_w);
    return 0;
}

static int ft_bigdata_cache_save_info(int index_r, int index_w)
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

    if ((fd = open(FT_BIGDATA_CACHE_PATH"bigdata_cache_info", O_RDWR | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open bigdata_cache_info fail");
        return -1;
    }

    memcpy(info, &index_r, 4);
    memcpy(info + 4, &index_w, 4);
    info[8] = ft_bigdata_cache_check_sum(info, 8);

    if (ft_bigdata_cache_write(fd, info, 9) != 9)
    {
        log_e(LOG_FOTON, "write bigdata_cache_info fail");
        close(fd);
        return -1;
    }

    close(fd);
    log_i(LOG_FOTON, "write bigdata_cache_info, index_r=%d, index_w=%d", index_r, index_w);
    return 0;
}


static int ft_bigdata_cache_save_pack(int fd, int index, ft_bigdata_pack_t *pack)
{
    int posi = index * sizeof(ft_bigdata_pack_t), size = sizeof(ft_bigdata_pack_t);

    return lseek(fd, posi, SEEK_SET) < 0 || ft_bigdata_cache_write(fd, (uint8_t *)pack, size) != size;
}

static int ft_bigdata_cache_load_pack(int fd, int index, ft_bigdata_pack_t *pack)
{
    int posi = index * sizeof(ft_bigdata_pack_t), size = sizeof(ft_bigdata_pack_t);

    return lseek(fd, posi, SEEK_SET) < 0 || ft_bigdata_cache_read(fd, (uint8_t *)pack, size) != size;
}

static int ft_bigdata_cache_load(void)
{
    int cnt = 0, fd;
    int checkLenCnt = 0;

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    if(ft_bigdata_index_get_flag)
    {
        if(ft_bigdata_cache_load_info(&ft_bigdata_index_r, &ft_bigdata_index_w) != 0)
        {
            log_e(LOG_FOTON,"load cache_info fail");
            return 0;
        }
        else
        {
            ft_bigdata_index_get_flag = 0;
        }
    }
    
    if (ft_bigdata_index_r == ft_bigdata_index_w)
    {
        ft_bigdata_index_r = ft_bigdata_index_w = 0;
        return 0;
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_BIGDATA_CACHE_PATH"bigdata_cache_data", O_RDONLY)) < 0)
    {
        log_e(LOG_FOTON, "open bigdata_cache_data fail, reset all index");
        ft_bigdata_index_r = ft_bigdata_index_w;
        return 0;
    }

    while (cnt < FT_BIGDATA_CACHE_GRADE && ft_bigdata_index_r != ft_bigdata_index_w)
    {
        ft_bigdata_pack_t *pack;
        list_t *node;

        //DAT_LOCK();
        if ((node = list_get_first(&ft_bigdata_free_lst)) == NULL)
        {
            /* it should not be happened */
            log_e(LOG_FOTON, "BIG ERROR: no enough buffer to load bigdata_cache.");

            while (1);
        }

        //DAT_UNLOCK();

        pack = list_entry(node, ft_bigdata_pack_t, link);

        if (ft_bigdata_cache_load_pack(fd, ft_bigdata_index_r, pack) != 0)
        {
            log_e(LOG_FOTON, "read bigdata_cache_data fail, index=%d", ft_bigdata_index_r);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_bigdata_index_r = ft_bigdata_index_w = 0;
            //DAT_LOCK();
            list_insert_before(&ft_bigdata_free_lst, node);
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
                log_e(LOG_FOTON, "read cache_data fail, index=%d", ft_bigdata_index_r);
                log_e(LOG_FOTON, "reset all index, cache will lost");
                ft_bigdata_index_r = ft_bigdata_index_w = 0;
                list_insert_before(&ft_bigdata_free_lst, node);
                ft_bigdata_cache_save_info(ft_bigdata_index_r, ft_bigdata_index_w);
                close(fd);
                file_delete(FT_BIGDATA_CACHE_PATH"bigdata_cache_data");
                fd = 0;
                break;
            }
        }

        log_i(LOG_FOTON, "read data from bigdata_cache_data, index=%d", ft_bigdata_index_r);

        pack->list = &ft_bigdata_delay_lst;
        pack->type = FT_RPTTYPE_BIGDATA_DELAY;

        //DAT_LOCK();
        list_insert_before(&ft_bigdata_delay_lst, node);
        //DAT_UNLOCK();

        ft_bigdata_index_r = (ft_bigdata_index_r + 1) & FT_BIGDATA_CACHE_MASK;
        cnt++;
    }

    if (cnt > 0)
    {
        log_i(LOG_FOTON, "read %d bigdata from bigdata_cache_data", cnt);
        ft_bigdata_cache_save_info(ft_bigdata_index_r, ft_bigdata_index_w);
    }

    close(fd);
    return cnt;
}

static int ft_bigdata_cache_save(void)
{
    int cnt = 0, fd;

    if (dir_exists(FT_BIGDATA_CACHE_PATH) == 0 &&
        dir_make_path(FT_BIGDATA_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_FOTON, "open bigdata_cache path fail, reset all index");
        ft_bigdata_index_r = ft_bigdata_index_w = 0;
        return 0;
    }

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_BIGDATA_CACHE_PATH"bigdata_cache_data", O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open bigdata_cache_data fail, reset all index");
        ft_bigdata_index_r = ft_bigdata_index_w = 0;
        return 0;
    }

    while (cnt < FT_BIGDATA_CACHE_GRADE)
    {
        ft_bigdata_pack_t *pack;
        list_t *node;

        //DAT_LOCK();
        if ((node = list_get_first(&ft_bigdata_delay_lst)) == NULL &&
            (node = list_get_first(&ft_bigdata_realtm_lst)) == NULL)
        {
            /* it should not be happened */
            log_e(LOG_FOTON, "BIG ERROR: no enough data to save bigdata cache.");

            while (1);
        }

        //DAT_UNLOCK();

        pack = list_entry(node, ft_bigdata_pack_t, link);

        if (ft_bigdata_cache_save_pack(fd, ft_bigdata_index_w, pack) != 0)
        {
            log_e(LOG_FOTON, "write bigdata_cache_data fail, bigdata_index=%d", ft_bigdata_index_w);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_bigdata_index_r = ft_bigdata_index_w = 0;
            //DAT_LOCK();
            list_insert_before(pack->list, node);
            //DAT_UNLOCK();
            break;
        }

        log_i(LOG_FOTON, "write data to bigdata_cache_data, index=%d", ft_bigdata_index_w);

        //DAT_LOCK();
        list_insert_before(&ft_bigdata_free_lst, node);
        //DAT_UNLOCK();

        ft_bigdata_index_w = (ft_bigdata_index_w + 1) & FT_BIGDATA_CACHE_MASK;

        if (ft_bigdata_index_r == ft_bigdata_index_w)
        {
            log_e(LOG_FOTON, "bigdata_cache_data overflow, lost index=%d", ft_bigdata_index_r);
            ft_bigdata_index_r = (ft_bigdata_index_r + 1) & FT_BIGDATA_CACHE_MASK;
        }

        cnt++;
    }

    if (cnt > 0)
    {
        log_i(LOG_FOTON, "write %d data to bigdata_cache_data", cnt);
        ft_bigdata_cache_save_info(ft_bigdata_index_r, ft_bigdata_index_w);
    }

    close(fd);
    return cnt;
}


int ft_bigdata_cache_save_all(void)
{
    int cnt = 0, fd;

    if (dir_exists(FT_BIGDATA_CACHE_PATH) == 0 &&
        dir_make_path(FT_BIGDATA_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_FOTON, "open bigdata_cache path fail, reset all index");
        ft_bigdata_index_r = ft_bigdata_index_w = 0;
        return 0;
    }

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    if(ft_bigdata_index_get_flag)
    {
        if(ft_bigdata_cache_load_info(&ft_bigdata_index_r, &ft_bigdata_index_w) != 0)
        {
            log_e(LOG_FOTON,"load cache_info fail");
            return 0;
        }
        else
        {
            ft_bigdata_index_get_flag = 0;
        }
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_BIGDATA_CACHE_PATH"bigdata_cache_data", O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open bigdata_cache_data fail, reset all index");
        ft_bigdata_index_r = ft_bigdata_index_w = 0;
        return 0;
    }

    BIGDAT_LOCK();

    while (!list_empty(&ft_bigdata_delay_lst) || !list_empty(&ft_bigdata_realtm_lst))
    {
        ft_bigdata_pack_t *pack;
        list_t *node = list_get_first(&ft_bigdata_delay_lst);

        if (node == NULL)
        {
            node = list_get_first(&ft_bigdata_realtm_lst);
        }

        pack = list_entry(node, ft_bigdata_pack_t, link);

        if (ft_bigdata_cache_save_pack(fd, ft_bigdata_index_w, pack) != 0)
        {
            log_e(LOG_FOTON, "write bigdata_cache_data fail, index=%d", ft_bigdata_index_w);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_bigdata_index_r = ft_bigdata_index_w = 0;
            //DAT_LOCK();
            list_insert_before(pack->list, node);
            //DAT_UNLOCK();
            break;
        }

        log_i(LOG_FOTON, "write data to bigdata_cache_data, index=%d", ft_bigdata_index_w);

        //DAT_LOCK();
        list_insert_before(&ft_bigdata_free_lst, node);
        //DAT_UNLOCK();

        ft_bigdata_index_w = (ft_bigdata_index_w + 1) & FT_BIGDATA_CACHE_MASK;

        if (ft_bigdata_index_r == ft_bigdata_index_w)
        {
            log_e(LOG_FOTON, "bigdata_cache_data overflow, lost index=%d", ft_bigdata_index_r);
            ft_bigdata_index_r = (ft_bigdata_index_r + 1) & FT_BIGDATA_CACHE_MASK;
        }

        cnt++;
    }

    BIGDAT_UNLOCK();

    if (cnt > 0)
    {
        log_o(LOG_FOTON, "write %d data to bigdata_cache_data", cnt);
        ft_bigdata_cache_save_info(ft_bigdata_index_r, ft_bigdata_index_w);
    }

    close(fd);
    return cnt;
}


//������ģ�͵����ݸ�ʽ��ͷ
static int  ft_bigdata_pack_head(uint8_t *buf,uint32_t uptime)
{
	RTCTIME time;
	uint32_t len = 0;

	//�����ϱ�ʱ��
    can_get_time(uptime, &time);

    buf[len++] = time.year - 2000;
    buf[len++] = time.mon;
    buf[len++] = time.mday;
    buf[len++] = time.hour;
    buf[len++] = time.min;
    buf[len++] = time.sec;
	
	buf[len++] = FT_BIGDATA_VERSION;	//Э��汾��

	return len;

}

//������ģ�͵����ݸ�ʽ��ͷ
static int  ft_bigdata_pack_head_abstime(uint8_t *buf)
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
	
	buf[len++] = FT_BIGDATA_VERSION;	//Э��汾��

	return len;

}


static uint32_t ft_bigdata_save_brake(ft_brak_t *ft_brak_info, uint32_t uptime)
{
    uint32_t len = 0;
    
	ft_bigdata_pack_t *rpt;

	if (srv_evt_enable&(0x1<<1))
	{
		rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);


		len = ft_bigdata_pack_head(rpt->data,uptime);
		rpt->data[len++] = 1;
		rpt->data[len++] = FT_EVENT_DATA>>8;
		rpt->data[len++] = FT_EVENT_DATA;
		rpt->data[len++] = (4 + sizeof(ft_brak_t)) >> 8;
		rpt->data[len++] = 4 + sizeof(ft_brak_t);	//���������������峤��

		//��������������	
		rpt->data[len++] = 1;				//����ID����
		rpt->data[len++] = 0x1;				//����ID
		rpt->data[len++] = sizeof(ft_brak_t) >> 8;
		rpt->data[len++] = sizeof(ft_brak_t);

		rpt->len = len + sizeof(ft_brak_t);

		ft_brak_info->start_longitude = Reverse32(ft_brak_info->start_longitude);
		ft_brak_info->start_latitude = Reverse32(ft_brak_info->start_latitude);
		ft_brak_info->end_longitude = Reverse32(ft_brak_info->end_longitude);
		ft_brak_info->end_latitude = Reverse32(ft_brak_info->end_latitude);
		ft_brak_info->odo = Reverse16(ft_brak_info->odo);
		ft_brak_info->start_speed = Reverse16(ft_brak_info->start_speed);
		ft_brak_info->end_speed = Reverse16(ft_brak_info->end_speed);
		ft_brak_info->altitude = Reverse16(ft_brak_info->altitude);
		
		memcpy((rpt->data)+len ,ft_brak_info,sizeof(ft_brak_t));
	}

    return len;
}

static uint32_t ft_bigdata_save_acc_decele(ft_acc_decele_t *ft_acc_decele_info, uint32_t uptime)
{
	uint32_t len = 0;
	
	ft_bigdata_pack_t *rpt;
	
	if (srv_evt_enable&(0x1<<1))
	{
		rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);


		len = ft_bigdata_pack_head(rpt->data,uptime);
		rpt->data[len++] = 1;
		rpt->data[len++] = FT_EVENT_DATA >>8;
		rpt->data[len++] = FT_EVENT_DATA;
		rpt->data[len++] = (4 + sizeof(ft_acc_decele_t)) >> 8;
		rpt->data[len++] = 4 + sizeof(ft_acc_decele_t);	//���������������峤��

		//��������������	
		rpt->data[len++] = 1;				//����ID����
		rpt->data[len++] = 0x2;				//����ID
		rpt->data[len++] = sizeof(ft_acc_decele_t) >> 8;
		rpt->data[len++] = sizeof(ft_acc_decele_t);

		rpt->len = len + sizeof(ft_acc_decele_t);

		ft_acc_decele_info->start_longitude = Reverse32(ft_acc_decele_info->start_longitude);
		ft_acc_decele_info->start_latitude = Reverse32(ft_acc_decele_info->start_latitude);
		ft_acc_decele_info->end_longitude = Reverse32(ft_acc_decele_info->end_longitude);
		ft_acc_decele_info->end_latitude = Reverse32(ft_acc_decele_info->end_latitude);
		ft_acc_decele_info->min_speed = Reverse16(ft_acc_decele_info->min_speed);
		ft_acc_decele_info->max_speed = Reverse16(ft_acc_decele_info->max_speed);
		ft_acc_decele_info->odo = Reverse16(ft_acc_decele_info->odo);
		
		memcpy((rpt->data)+len ,ft_acc_decele_info,sizeof(ft_acc_decele_t));
	}
	return len;
}

static uint32_t ft_bigdata_save_charge(ft_charge_t *ft_charge_info, uint32_t uptime)
{
	uint32_t len = 0;
	
	ft_bigdata_pack_t *rpt;
	
	if (srv_evt_enable&(0x1<<1))
	{
		rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);


		len = ft_bigdata_pack_head(rpt->data,uptime);
		rpt->data[len++] = 1;				//���ͱ������
		rpt->data[len++] = FT_CHARGE_DATA >> 8;
		rpt->data[len++] = FT_CHARGE_DATA;	//���ͱ���
		rpt->data[len++] = (4 + sizeof(ft_charge_t)) >> 8;	//���������������峤��
		rpt->data[len++] = 4 + sizeof(ft_charge_t);


		//��������������	
		rpt->data[len++] = 1;				//����ID����
		rpt->data[len++] = 0x1;				//����ID
		rpt->data[len++] = sizeof(ft_charge_t) >> 8;
		rpt->data[len++] = sizeof(ft_charge_t);		//����ID�������峤��

		rpt->len = len + sizeof(ft_charge_t);
		
		ft_charge_info->init_remain_energy = Reverse16(ft_charge_info->init_remain_energy);
		ft_charge_info->term_remain_energy = Reverse16(ft_charge_info->term_remain_energy);
		ft_charge_info->actual_charge = Reverse16(ft_charge_info->actual_charge);
		ft_charge_info->input_power = Reverse16(ft_charge_info->input_power);
		ft_charge_info->max_aver_charge_curr = Reverse16(ft_charge_info->max_aver_charge_curr);
		ft_charge_info->aver_fast_charge_power = Reverse16(ft_charge_info->aver_fast_charge_power);
		memcpy((rpt->data)+len ,ft_charge_info,sizeof(ft_charge_t));				//�������������
			}
	return len;
}

static uint32_t ft_bigdata_save_trip(ft_hundred_km_energy_t *ft_trip_info, uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
	uint32_t len = 0;
	
	ft_bigdata_pack_t *rpt;
	
	if (srv_evt_enable&(0x1<<1))
	{
		rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);


		len = ft_bigdata_pack_head(rpt->data,uptime);
		
		rpt->data[len++] = 1;				//���ͱ������
		rpt->data[len++] = FT_TRIP_DATA >> 8;	//���ͱ���
		rpt->data[len++] = FT_TRIP_DATA;	//���ͱ���
		rpt->data[len++] = (9 + sizeof(ft_hundred_km_energy_t)) >> 8;	//���������������峤��
		rpt->data[len++] = 9 + sizeof(ft_hundred_km_energy_t);

		//�г̱��
		rpt->data[len++] = bdctriptourno[0];
		rpt->data[len++] = bdctriptourno[1];
		rpt->data[len++] = bdctriptourno[2];
		rpt->data[len++] = triptourno;
		//�г������
		rpt->data[len++] = tourserino;


		//�������������� 
		rpt->data[len++] = 1;				//����ID����
		rpt->data[len++] = 0x1; 			//����ID
		rpt->data[len++] = sizeof(ft_hundred_km_energy_t) >> 8;
		rpt->data[len++] = sizeof(ft_hundred_km_energy_t); 	//����ID�������峤��

		rpt->len = len + sizeof(ft_hundred_km_energy_t);

		ft_trip_info->init_remain_energy = Reverse16(ft_trip_info->init_remain_energy);
		ft_trip_info->term_remain_energy = Reverse16(ft_trip_info->term_remain_energy);
		ft_trip_info->init_mile = Reverse32(ft_trip_info->init_mile);
		ft_trip_info->term_mile = Reverse32(ft_trip_info->term_mile);
		ft_trip_info->hundred_km_energy = Reverse16(ft_trip_info->hundred_km_energy);
		ft_trip_info->normal_time = Reverse16(ft_trip_info->normal_time);
		ft_trip_info->normal_energy = Reverse16(ft_trip_info->normal_energy);
		ft_trip_info->normal_mile = Reverse16(ft_trip_info->normal_mile);
		ft_trip_info->normal_hundred_km_energy = Reverse16(ft_trip_info->normal_hundred_km_energy);
		ft_trip_info->cold_time = Reverse16(ft_trip_info->cold_time);
		ft_trip_info->cold_energy = Reverse16(ft_trip_info->cold_energy);
		ft_trip_info->cold_mile = Reverse16(ft_trip_info->cold_mile);
		ft_trip_info->cold_hundred_km_energy = Reverse16(ft_trip_info->cold_hundred_km_energy);
		ft_trip_info->heat_time = Reverse16(ft_trip_info->heat_time);
		ft_trip_info->heat_energy = Reverse16(ft_trip_info->heat_energy);
		ft_trip_info->heat_mile = Reverse16(ft_trip_info->heat_mile);
		ft_trip_info->heat_hundred_km_energy = Reverse16(ft_trip_info->heat_hundred_km_energy);
		
		
		memcpy((rpt->data)+len ,ft_trip_info,sizeof(ft_hundred_km_energy_t));				//�������������

	    ft_trip_info->init_remain_energy = Reverse16(ft_trip_info->init_remain_energy);
		ft_trip_info->term_remain_energy = Reverse16(ft_trip_info->term_remain_energy);
		ft_trip_info->init_mile = Reverse32(ft_trip_info->init_mile);
		ft_trip_info->term_mile = Reverse32(ft_trip_info->term_mile);
		ft_trip_info->hundred_km_energy = Reverse16(ft_trip_info->hundred_km_energy);
		ft_trip_info->normal_time = Reverse16(ft_trip_info->normal_time);
		ft_trip_info->normal_energy = Reverse16(ft_trip_info->normal_energy);
		ft_trip_info->normal_mile = Reverse16(ft_trip_info->normal_mile);
		ft_trip_info->normal_hundred_km_energy = Reverse16(ft_trip_info->normal_hundred_km_energy);
		ft_trip_info->cold_time = Reverse16(ft_trip_info->cold_time);
		ft_trip_info->cold_energy = Reverse16(ft_trip_info->cold_energy);
		ft_trip_info->cold_mile = Reverse16(ft_trip_info->cold_mile);
		ft_trip_info->cold_hundred_km_energy = Reverse16(ft_trip_info->cold_hundred_km_energy);
		ft_trip_info->heat_time = Reverse16(ft_trip_info->heat_time);
		ft_trip_info->heat_energy = Reverse16(ft_trip_info->heat_energy);
		ft_trip_info->heat_mile = Reverse16(ft_trip_info->heat_mile);
		ft_trip_info->heat_hundred_km_energy = Reverse16(ft_trip_info->heat_hundred_km_energy);
	}

	return len;
}

static uint32_t ft_bigdata_distrib_reserve(ft_distrib_data_t *ft_distrib_info)
{
	int i,j = 0;

	for (i=0; i<18; i++)
		for (j=0; j<20; j++)
		{
			ft_distrib_info->speed_troque[i][j].sec = Reverse16(ft_distrib_info->speed_troque[i][j].sec);
		}

	for (i=0; i<18; i++)
		for (j=0; j<14; j++)
		{
		//	log_i(LOG_FOTON,"ft_distrib_info->speed_power[%d][%d] = %d",i,j,ft_distrib_info->speed_power[i][j]);
			ft_distrib_info->speed_power[i][j].sec = Reverse16(ft_distrib_info->speed_power[i][j].sec);

		}

	for (i=0; i<13; i++)
		for (j=0; j<17; j++)
		{
			ft_distrib_info->speed_instant_power[i][j].sec = Reverse16(ft_distrib_info->speed_instant_power[i][j].sec);
		}

	ft_distrib_info->motor_power_ctrltemper.power = Reverse16(ft_distrib_info->motor_power_ctrltemper.power);
	ft_distrib_info->motor_power_temper.power = Reverse16(ft_distrib_info->motor_power_temper.power);
	ft_distrib_info->motor_torque_temper.torque = Reverse16(ft_distrib_info->motor_torque_temper.torque);
	ft_distrib_info->batt_power_temper.power = Reverse16(ft_distrib_info->batt_power_temper.power);
//	ft_distrib_info->charge_curr_temper.curr = Reverse16(ft_distrib_info->charge_curr_temper.curr);

	
	for (i = 0;i<13;i++)
	{
		ft_distrib_info->speed[i].sec = Reverse16(ft_distrib_info->speed[i].sec);
		ft_distrib_info->speed[i].mile = Reverse24(ft_distrib_info->speed[i].mile);
	}

	for (i = 0;i<11;i++)
	{
		ft_distrib_info->accpad[i].sec = Reverse16(ft_distrib_info->accpad[i].sec);
		ft_distrib_info->accpad[i].mile = Reverse24(ft_distrib_info->accpad[i].mile);
	}


	return 0;		
}

static uint32_t ft_bigdata_distrib_reserve_immediately(ft_distrib_data_t *ft_distrib_info)
{
	int i,j = 0;
	
	for (i=0; i<9; i++)
		for (j=0; j<18; j++)
		{
			ft_distrib_info->gear_speed[i][j].sec = Reverse16(ft_distrib_info->gear_speed[i][j].sec);
			ft_distrib_info->gear_speed[i][j].mile = Reverse24(ft_distrib_info->gear_speed[i][j].mile);
		}
	
	for (i=0; i<9; i++)
		for (j=0; j<20; j++)
		{
			ft_distrib_info->gear_troque[i][j].sec = Reverse16(ft_distrib_info->gear_troque[i][j].sec);
			ft_distrib_info->gear_troque[i][j].mile = Reverse24(ft_distrib_info->gear_troque[i][j].mile);
		}


	for (i = 0;i<9;i++)
	{
		ft_distrib_info->gear[i].sec = Reverse16(ft_distrib_info->gear[i].sec);
		ft_distrib_info->gear[i].mile = Reverse24(ft_distrib_info->gear[i].mile);
	}

	for (i = 0;i<9;i++)
	{
		ft_distrib_info->altitudebak[i].sec = Reverse16(ft_distrib_info->altitudebak[i].sec);
		ft_distrib_info->altitudebak[i].mile = Reverse24(ft_distrib_info->altitudebak[i].mile);
	}

	return 0;		
}


static uint32_t ft_bigdata_save_gear_speed(ft_distrib_data_t *ft_distrib_info,uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
	uint32_t len = 0;
	uint32_t code_len_pos,data_len_pos,data_len = 0;
	int i,j = 0;
	
	ft_bigdata_pack_t *rpt;
	rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);

	len = ft_bigdata_pack_head(rpt->data,uptime);

	rpt->data[len++] = 1;				//���ͱ������
	rpt->data[len++] = FT_DIST_DATA >> 8;	//���ͱ���
	rpt->data[len++] = FT_DIST_DATA;	//���ͱ���
	code_len_pos = len;
//	rpt->data[len++] = (9 + sizeof(ft_distrib_info->gear_speed)) >> 8;	//���������������峤��
//	rpt->data[len++] = (9 + sizeof(ft_distrib_info->gear_speed))&0xFF;
	len +=2;
	//�г̱��
	rpt->data[len++] = bdctriptourno[0];
	rpt->data[len++] = bdctriptourno[1];
	rpt->data[len++] = bdctriptourno[2];
	rpt->data[len++] = triptourno;
	//�г������
	rpt->data[len++] = tourserino;


	//�������������� 
	rpt->data[len++] = 0x1;				//����ID����
	

	rpt->data[len++] = FT_GEAR_SPEED; 			//����ID
	data_len_pos = len;
	len +=2;
//	rpt->data[len++] = sizeof(ft_distrib_info->gear_speed) >> 8;
//	rpt->data[len++] = sizeof(ft_distrib_info->gear_speed)&0xff;	//����ID�������峤��

//	rpt->len = len + sizeof(ft_distrib_info->gear_speed);

	for (i = 0;i <9; i++)
		for (j = 0; j<18;j++)
		{
			if ((ft_distrib_info->gear_speed[i][j].sec !=0)||(ft_distrib_info->gear_speed[i][j].mile !=0))
			{
				memcpy((rpt->data)+len ,&(ft_distrib_info->gear_speed[i][j]),sizeof(ft_time_mile_t));		
				len += sizeof(ft_time_mile_t);
				data_len += sizeof(ft_time_mile_t);
				
			}
		}

	rpt->data[code_len_pos++] = (9 + data_len)>> 8;
	rpt->data[code_len_pos] = (9 + data_len)&0xFF;

	rpt->data[data_len_pos++] = data_len>> 8;
	rpt->data[data_len_pos] = data_len&0xff;
	
	rpt->len = len;

	return len;
}

static uint32_t ft_bigdata_save_gear_torque(ft_distrib_data_t *ft_distrib_info,uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
	uint32_t len = 0;
	uint32_t code_len_pos,data_len_pos,data_len = 0;
	int i,j = 0;
	
	ft_bigdata_pack_t *rpt;
	rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);

	len = ft_bigdata_pack_head(rpt->data,uptime);

	rpt->data[len++] = 1;				//���ͱ������
	rpt->data[len++] = FT_DIST_DATA >> 8;	//���ͱ���
	rpt->data[len++] = FT_DIST_DATA;	//���ͱ���
	code_len_pos = len;
//	rpt->data[len++] = (9 + sizeof(ft_distrib_info->gear_troque)) >> 8;	//���������������峤��
//	rpt->data[len++] = (9 + sizeof(ft_distrib_info->gear_troque))&0xFF;
	len +=2;


	//�г̱��
	rpt->data[len++] = bdctriptourno[0];
	rpt->data[len++] = bdctriptourno[1];
	rpt->data[len++] = bdctriptourno[2];
	rpt->data[len++] = triptourno;
	//�г������
	rpt->data[len++] = tourserino;


	//�������������� 
	rpt->data[len++] = 0x1;				//����ID����
	

	rpt->data[len++] = FT_GEAR_TROQUE; 			//����ID
	data_len_pos = len;
	len +=2;
//	rpt->data[len++] = sizeof(ft_distrib_info->gear_troque) >> 8;
//	rpt->data[len++] = sizeof(ft_distrib_info->gear_troque)&0xff;	//����ID�������峤��
//	rpt->len = len + sizeof(ft_distrib_info->gear_troque);

	for (i = 0;i <9; i++)
		for (j = 0; j<20;j++)
		{
			if ((ft_distrib_info->gear_troque[i][j].sec !=0)||(ft_distrib_info->gear_troque[i][j].mile !=0))
			{
				memcpy((rpt->data)+len ,&(ft_distrib_info->gear_troque[i][j]),sizeof(ft_time_mile_t));		
				len += sizeof(ft_time_mile_t);
				data_len += sizeof(ft_time_mile_t);		
			}

		}
		
	rpt->data[code_len_pos++] = (9 + data_len)>> 8;
	rpt->data[code_len_pos] = (9 + data_len)&0xFF;
	
	rpt->data[data_len_pos++] = data_len>> 8;
	rpt->data[data_len_pos] = data_len&0xff;
	
	rpt->len = len;
	

	return len;
}

static uint32_t ft_bigdata_save_speed_torque(ft_distrib_data_t *ft_distrib_info,uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
	uint32_t len = 0;
	uint32_t code_len_pos,data_len_pos,data_len = 0;
	int i,j= 0;
	
	ft_bigdata_pack_t *rpt;
	rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);

	len = ft_bigdata_pack_head(rpt->data,uptime);

	rpt->data[len++] = 1;				//���ͱ������
	rpt->data[len++] = FT_DIST_DATA >> 8;	//���ͱ���
	rpt->data[len++] = FT_DIST_DATA;	//���ͱ���
	code_len_pos = len;
	len +=2;
//	rpt->data[len++] = (9 + sizeof(ft_distrib_info->speed_troque)) >> 8;	//���������������峤��
//	rpt->data[len++] = (9 + sizeof(ft_distrib_info->speed_troque))&0xFF;

	//�г̱��
	rpt->data[len++] = bdctriptourno[0];
	rpt->data[len++] = bdctriptourno[1];
	rpt->data[len++] = bdctriptourno[2];
	rpt->data[len++] = triptourno;
	//�г������
	rpt->data[len++] = tourserino;


	//�������������� 
	rpt->data[len++] = 0x1;				//����ID����
	

	rpt->data[len++] = FT_SPEED_TORQUE; 			//����ID
	data_len_pos = len;
	len +=2;
	//rpt->data[len++] = sizeof(ft_distrib_info->speed_troque) >> 8;
	//rpt->data[len++] = sizeof(ft_distrib_info->speed_troque)&0xff;	//����ID�������峤��

	//rpt->len = len + sizeof(ft_distrib_info->speed_troque);
	
	for (i = 0;i <18; i++)
		for (j = 0; j<20;j++)
		{
			if (ft_distrib_info->speed_troque[i][j].sec !=0)
			{
				memcpy((rpt->data)+len ,&(ft_distrib_info->speed_troque[i][j]),sizeof(ft_time_t));		
				len += sizeof(ft_time_t);
				data_len += sizeof(ft_time_t);		
			}

		}

	rpt->data[code_len_pos++] = (9 + data_len)>> 8;
	rpt->data[code_len_pos] = (9 + data_len)&0xFF;
	
	rpt->data[data_len_pos++] = data_len>> 8;
	rpt->data[data_len_pos] = data_len&0xff;

	rpt->len = len;

	return len;
}

static uint32_t ft_bigdata_save_speed_power(ft_distrib_data_t *ft_distrib_info,uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
	uint32_t len = 0;
	uint32_t code_len_pos,data_len_pos,data_len = 0;
	int i,j= 0;
	
	ft_bigdata_pack_t *rpt;
	rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);

	len = ft_bigdata_pack_head(rpt->data,uptime);

	rpt->data[len++] = 1;				//���ͱ������
	rpt->data[len++] = FT_DIST_DATA >> 8;	//���ͱ���
	rpt->data[len++] = FT_DIST_DATA;	//���ͱ���
	code_len_pos = len;
	len +=2;
	//rpt->data[len++] = (9 + sizeof(ft_distrib_info->speed_power)) >> 8;	//���������������峤��
	//rpt->data[len++] = (9 + sizeof(ft_distrib_info->speed_power))&0xFF;

	//�г̱��
	rpt->data[len++] = bdctriptourno[0];
	rpt->data[len++] = bdctriptourno[1];
	rpt->data[len++] = bdctriptourno[2];
	rpt->data[len++] = triptourno;
	//�г������
	rpt->data[len++] = tourserino;


	//�������������� 
	rpt->data[len++] = 0x1;				//����ID����
	

	rpt->data[len++] = FT_SPEED_POWER; 			//����ID
	data_len_pos = len;
	len +=2;
	//rpt->data[len++] = sizeof(ft_distrib_info->speed_power) >> 8;
	//rpt->data[len++] = sizeof(ft_distrib_info->speed_power)&0xff;	//����ID�������峤��
	//rpt->len = len + sizeof(ft_distrib_info->speed_power);
	//memcpy((rpt->data)+len ,ft_distrib_info->speed_power,sizeof(ft_distrib_info->speed_power));		

	for (i = 0;i <18; i++)
		for (j = 0; j<14;j++)
		{
			if (ft_distrib_info->speed_power[i][j].sec !=0)
			{
				memcpy((rpt->data)+len ,&(ft_distrib_info->speed_power[i][j]),sizeof(ft_time_t));		
				len += sizeof(ft_time_t);
				data_len += sizeof(ft_time_t);		
			}

		}

	rpt->data[code_len_pos++] = (9 + data_len)>> 8;
	rpt->data[code_len_pos] = (9 + data_len)&0xFF;
	
	rpt->data[data_len_pos++] = data_len>> 8;
	rpt->data[data_len_pos] = data_len&0xff;

	rpt->len = len;
	

	return len;
}

static uint32_t ft_bigdata_save_speed_instpower(ft_distrib_data_t *ft_distrib_info,uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
	uint32_t len = 0;
	uint32_t code_len_pos,data_len_pos,data_len = 0;
	int i,j= 0;
	
	ft_bigdata_pack_t *rpt;
	rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);

	len = ft_bigdata_pack_head(rpt->data,uptime);

	rpt->data[len++] = 1;				//���ͱ������
	rpt->data[len++] = FT_DIST_DATA >> 8;	//���ͱ���
	rpt->data[len++] = FT_DIST_DATA;	//���ͱ���
	code_len_pos = len;
	len +=2;
	
//	rpt->data[len++] = (9 + sizeof(ft_distrib_info->speed_instant_power)) >> 8;	//���������������峤��
//	rpt->data[len++] = (9 + sizeof(ft_distrib_info->speed_instant_power))&0xFF;

	//�г̱��
	rpt->data[len++] = bdctriptourno[0];
	rpt->data[len++] = bdctriptourno[1];
	rpt->data[len++] = bdctriptourno[2];
	rpt->data[len++] = triptourno;
	//�г������
	rpt->data[len++] = tourserino;


	//�������������� 
	rpt->data[len++] = 0x1;				//����ID����
	

	rpt->data[len++] = FT_SPEED_INSTPOWER; 			//����ID
	data_len_pos = len;
	len +=2;
	
/*	rpt->data[len++] = sizeof(ft_distrib_info->speed_instant_power) >> 8;
	rpt->data[len++] = sizeof(ft_distrib_info->speed_instant_power)&0xff;	//����ID�������峤��

	rpt->len = len + sizeof(ft_distrib_info->speed_instant_power);
	
	memcpy((rpt->data)+len ,ft_distrib_info->speed_instant_power,sizeof(ft_distrib_info->speed_instant_power));				

	len += sizeof(ft_distrib_info->speed_instant_power);
*/	
	for (i = 0;i <13; i++)
		for (j = 0; j<17;j++)
		{
			if (ft_distrib_info->speed_instant_power[i][j].sec !=0)
			{
				memcpy((rpt->data)+len ,&(ft_distrib_info->speed_instant_power[i][j]),sizeof(ft_time_t));		
				len += sizeof(ft_time_t);
				data_len += sizeof(ft_time_t);		
			}

		}

	rpt->data[code_len_pos++] = (9 + data_len)>> 8;
	rpt->data[code_len_pos] = (9 + data_len)&0xFF;
	
	rpt->data[data_len_pos++] = data_len>> 8;
	rpt->data[data_len_pos] = data_len&0xff;

	rpt->len = len;

	return len;
}

static uint32_t ft_bigdata_save_power_ctrltemp(ft_distrib_data_t *ft_distrib_info,uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
	uint32_t len = 0;
	
	ft_bigdata_pack_t *rpt;
	rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);

	len = ft_bigdata_pack_head(rpt->data,uptime);

	rpt->data[len++] = 1;				//���ͱ������
	rpt->data[len++] = FT_DIST_DATA >> 8;	//���ͱ���
	rpt->data[len++] = FT_DIST_DATA;	//���ͱ���
	rpt->data[len++] = (9 + sizeof(ft_distrib_info->motor_power_ctrltemper)) >> 8;	//���������������峤��
	rpt->data[len++] = (9 + sizeof(ft_distrib_info->motor_power_ctrltemper))&0xFF;

	//�г̱��
	rpt->data[len++] = bdctriptourno[0];
	rpt->data[len++] = bdctriptourno[1];
	rpt->data[len++] = bdctriptourno[2];
	rpt->data[len++] = triptourno;
	//�г������
	rpt->data[len++] = tourserino;


	//�������������� 
	rpt->data[len++] = 0x1;				//����ID����
	

	rpt->data[len++] = FT_POWER_CTRL_TEMP; 			//����ID
	rpt->data[len++] = sizeof(ft_distrib_info->motor_power_ctrltemper) >> 8;
	rpt->data[len++] = sizeof(ft_distrib_info->motor_power_ctrltemper)&0xff;	//����ID�������峤��

	rpt->len = len + sizeof(ft_distrib_info->motor_power_ctrltemper);
	
	memcpy((rpt->data)+len ,&(ft_distrib_info->motor_power_ctrltemper),sizeof(ft_distrib_info->motor_power_ctrltemper));				

	len += sizeof(ft_distrib_info->motor_power_ctrltemper);
	

	return len;
}

static uint32_t ft_bigdata_save_power_motortemp(ft_distrib_data_t *ft_distrib_info,uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
	uint32_t len = 0;
	
	ft_bigdata_pack_t *rpt;
	rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);

	len = ft_bigdata_pack_head(rpt->data,uptime);

	rpt->data[len++] = 1;				//���ͱ������
	rpt->data[len++] = FT_DIST_DATA >> 8;	//���ͱ���
	rpt->data[len++] = FT_DIST_DATA;	//���ͱ���
	rpt->data[len++] = (9 + sizeof(ft_distrib_info->motor_power_temper)) >> 8;	//���������������峤��
	rpt->data[len++] = (9 + sizeof(ft_distrib_info->motor_power_temper))&0xFF;

	//�г̱��
	rpt->data[len++] = bdctriptourno[0];
	rpt->data[len++] = bdctriptourno[1];
	rpt->data[len++] = bdctriptourno[2];
	rpt->data[len++] = triptourno;
	//�г������
	rpt->data[len++] = tourserino;


	//�������������� 
	rpt->data[len++] = 0x1;				//����ID����
	

	rpt->data[len++] = FT_POWER_MOTOR_TEMP; 			//����ID
	rpt->data[len++] = sizeof(ft_distrib_info->motor_power_temper) >> 8;
	rpt->data[len++] = sizeof(ft_distrib_info->motor_power_temper)&0xff;	//����ID�������峤��

	rpt->len = len + sizeof(ft_distrib_info->motor_power_temper);
	
	memcpy((rpt->data)+len ,&(ft_distrib_info->motor_power_temper),sizeof(ft_distrib_info->motor_power_temper));				

	len += sizeof(ft_distrib_info->motor_power_temper);
	

	return len;
}

static uint32_t ft_bigdata_save_torque_motortemp(ft_distrib_data_t *ft_distrib_info,uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
	uint32_t len = 0;
	
	ft_bigdata_pack_t *rpt;
	rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);

	len = ft_bigdata_pack_head(rpt->data,uptime);

	rpt->data[len++] = 1;				//���ͱ������
	rpt->data[len++] = FT_DIST_DATA >> 8;	//���ͱ���
	rpt->data[len++] = FT_DIST_DATA;	//���ͱ���
	rpt->data[len++] = (9 + sizeof(ft_distrib_info->motor_torque_temper)) >> 8;	//���������������峤��
	rpt->data[len++] = (9 + sizeof(ft_distrib_info->motor_torque_temper))&0xFF;

	//�г̱��
	rpt->data[len++] = bdctriptourno[0];
	rpt->data[len++] = bdctriptourno[1];
	rpt->data[len++] = bdctriptourno[2];
	rpt->data[len++] = triptourno;
	//�г������
	rpt->data[len++] = tourserino;


	//�������������� 
	rpt->data[len++] = 0x1;								//����ID����
	

	rpt->data[len++] = FT_TROQUE_MOTOR_TEMP; 			//����ID
	rpt->data[len++] = sizeof(ft_distrib_info->motor_torque_temper) >> 8;
	rpt->data[len++] = sizeof(ft_distrib_info->motor_torque_temper)&0xff;	//����ID�������峤��

	rpt->len = len + sizeof(ft_distrib_info->motor_torque_temper);
	
	memcpy((rpt->data)+len ,&(ft_distrib_info->motor_torque_temper),sizeof(ft_distrib_info->motor_torque_temper));				

	len += sizeof(ft_distrib_info->motor_torque_temper);
	

	return len;
}

static uint32_t ft_bigdata_save_power_batttemp(ft_distrib_data_t *ft_distrib_info,uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
	uint32_t len = 0;
	
	ft_bigdata_pack_t *rpt;
	rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);

	len = ft_bigdata_pack_head(rpt->data,uptime);

	rpt->data[len++] = 1;				//���ͱ������
	rpt->data[len++] = FT_DIST_DATA >> 8;	//���ͱ���
	rpt->data[len++] = FT_DIST_DATA;	//���ͱ���
	rpt->data[len++] = (9 + sizeof(ft_distrib_info->batt_power_temper)) >> 8;	//���������������峤��
	rpt->data[len++] = (9 + sizeof(ft_distrib_info->batt_power_temper))&0xFF;

	//�г̱��
	rpt->data[len++] = bdctriptourno[0];
	rpt->data[len++] = bdctriptourno[1];
	rpt->data[len++] = bdctriptourno[2];
	rpt->data[len++] = triptourno;
	//�г������
	rpt->data[len++] = tourserino;


	//�������������� 
	rpt->data[len++] = 0x1;				//����ID����
	

	rpt->data[len++] = FT_POWER_BATT_TEMP; 			//����ID
	rpt->data[len++] = sizeof(ft_distrib_info->batt_power_temper) >> 8;
	rpt->data[len++] = sizeof(ft_distrib_info->batt_power_temper)&0xff;	//����ID�������峤��

	rpt->len = len + sizeof(ft_distrib_info->batt_power_temper);
	
	memcpy((rpt->data)+len ,&(ft_distrib_info->batt_power_temper),sizeof(ft_distrib_info->batt_power_temper));				

	len += sizeof(ft_distrib_info->batt_power_temper);
	

	return len;
}

static uint32_t ft_bigdata_save_power_dcdctemp(ft_distrib_data_t *ft_distrib_info,uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
	uint32_t len = 0;
	
	ft_bigdata_pack_t *rpt;
	rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);

	len = ft_bigdata_pack_head(rpt->data,uptime);

	rpt->data[len++] = 1;				//���ͱ������
	rpt->data[len++] = FT_DIST_DATA >> 8;	//���ͱ���
	rpt->data[len++] = FT_DIST_DATA;	//���ͱ���
	rpt->data[len++] = (9 + sizeof(ft_distrib_info->dcdc_power_temper)) >> 8;	//���������������峤��
	rpt->data[len++] = (9 + sizeof(ft_distrib_info->dcdc_power_temper))&0xFF;

	//�г̱��
	rpt->data[len++] = bdctriptourno[0];
	rpt->data[len++] = bdctriptourno[1];
	rpt->data[len++] = bdctriptourno[2];
	rpt->data[len++] = triptourno;
	//�г������
	rpt->data[len++] = tourserino;


	//�������������� 
	rpt->data[len++] = 0x1;				//����ID����
	

	rpt->data[len++] = FT_POWER_DCDC_TEMP; 			//����ID
	rpt->data[len++] = sizeof(ft_distrib_info->dcdc_power_temper) >> 8;
	rpt->data[len++] = sizeof(ft_distrib_info->dcdc_power_temper)&0xff;	//����ID�������峤��

	rpt->len = len + sizeof(ft_distrib_info->dcdc_power_temper);
	
	memcpy((rpt->data)+len ,&(ft_distrib_info->dcdc_power_temper),sizeof(ft_distrib_info->dcdc_power_temper));				

	len += sizeof(ft_distrib_info->dcdc_power_temper);
	

	return len;
}

static uint32_t ft_bigdata_save_speed_distrb(ft_distrib_data_t *ft_distrib_info,uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
	uint32_t len = 0;
	uint32_t code_len_pos,data_len_pos,data_len = 0;
	int i = 0;
	
	ft_bigdata_pack_t *rpt;
	rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);

	len = ft_bigdata_pack_head(rpt->data,uptime);

	rpt->data[len++] = 1;				//���ͱ������
	rpt->data[len++] = FT_DIST_DATA >> 8;	//���ͱ���
	rpt->data[len++] = FT_DIST_DATA;	//���ͱ���
	code_len_pos = len;
	len +=2;
	//rpt->data[len++] = (9 + sizeof(ft_distrib_info->speed)) >> 8;	//���������������峤��
	//rpt->data[len++] = (9 + sizeof(ft_distrib_info->speed))&0xFF;

	//�г̱��
	rpt->data[len++] = bdctriptourno[0];
	rpt->data[len++] = bdctriptourno[1];
	rpt->data[len++] = bdctriptourno[2];
	rpt->data[len++] = triptourno;
	//�г������
	rpt->data[len++] = tourserino;


	//�������������� 
	rpt->data[len++] = 0x1;				//����ID����
	

	rpt->data[len++] = FT_SPEED_DISTRB; 			//����ID

	data_len_pos = len;
	len +=2;
	
/*	rpt->data[len++] = sizeof(ft_distrib_info->speed) >> 8;
	rpt->data[len++] = sizeof(ft_distrib_info->speed)&0xff;	//����ID�������峤��

	rpt->len = len + sizeof(ft_distrib_info->speed);
	
	memcpy((rpt->data)+len ,ft_distrib_info->speed,sizeof(ft_distrib_info->speed));				

	len += sizeof(ft_distrib_info->speed);
*/	
	for (i = 0;i <14; i++)
	{
		if ((ft_distrib_info->speed[i].sec !=0)||(ft_distrib_info->speed[i].mile !=0))
		{
			memcpy((rpt->data)+len ,&(ft_distrib_info->speed[i]),sizeof(ft_time_mile_single_t));		
			len += sizeof(ft_time_mile_single_t);
			data_len += sizeof(ft_time_mile_single_t);		
		}

	}

	rpt->data[code_len_pos++] = (9 + data_len)>> 8;
	rpt->data[code_len_pos] = (9 + data_len)&0xFF;
	
	rpt->data[data_len_pos++] = data_len>> 8;
	rpt->data[data_len_pos] = data_len&0xff;

	rpt->len = len;

	return len;
}

static uint32_t ft_bigdata_save_accpad_distrb(ft_distrib_data_t *ft_distrib_info,uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
	uint32_t len = 0;
	uint32_t code_len_pos,data_len_pos,data_len = 0;
	int i = 0;
	
	ft_bigdata_pack_t *rpt;
	rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);

	len = ft_bigdata_pack_head(rpt->data,uptime);

	rpt->data[len++] = 1;				//���ͱ������
	rpt->data[len++] = FT_DIST_DATA >> 8;	//���ͱ���
	rpt->data[len++] = FT_DIST_DATA;	//���ͱ���
	code_len_pos = len;
	len +=2;
//	rpt->data[len++] = (9 + sizeof(ft_distrib_info->accpad)) >> 8;	//���������������峤��
//	rpt->data[len++] = (9 + sizeof(ft_distrib_info->accpad))&0xFF;

	//�г̱��
	rpt->data[len++] = bdctriptourno[0];
	rpt->data[len++] = bdctriptourno[1];
	rpt->data[len++] = bdctriptourno[2];
	rpt->data[len++] = triptourno;
	//�г������
	rpt->data[len++] = tourserino;


	//�������������� 
	rpt->data[len++] = 0x1;				//����ID����
	

	rpt->data[len++] = FT_ACCPAD_DISTRB; 			//����ID
	data_len_pos = len;
	len +=2;
/*	rpt->data[len++] = sizeof(ft_distrib_info->accpad) >> 8;
	rpt->data[len++] = sizeof(ft_distrib_info->accpad)&0xff;	//����ID�������峤��

	rpt->len = len + sizeof(ft_distrib_info->accpad);
	
	memcpy((rpt->data)+len ,ft_distrib_info->accpad,sizeof(ft_distrib_info->accpad));				

	len += sizeof(ft_distrib_info->accpad);
*/	
	for (i = 0;i <11; i++)
	{
		if ((ft_distrib_info->accpad[i].sec !=0)||(ft_distrib_info->accpad[i].mile !=0))
		{
			memcpy((rpt->data)+len ,&(ft_distrib_info->accpad[i]),sizeof(ft_time_mile_single_t));		
			len += sizeof(ft_time_mile_single_t);
			data_len += sizeof(ft_time_mile_single_t);		
		}

	}

	rpt->data[code_len_pos++] = (9 + data_len)>> 8;
	rpt->data[code_len_pos] = (9 + data_len)&0xFF;
	
	rpt->data[data_len_pos++] = data_len>> 8;
	rpt->data[data_len_pos] = data_len&0xff;

	rpt->len = len;

	return len;
}

static uint32_t ft_bigdata_save_gear_distrb(ft_distrib_data_t *ft_distrib_info,uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
	uint32_t len = 0;
	uint32_t code_len_pos,data_len_pos,data_len = 0;
	int i = 0;
	
	ft_bigdata_pack_t *rpt;
	rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);

	len = ft_bigdata_pack_head(rpt->data,uptime);

	rpt->data[len++] = 1;				//���ͱ������
	rpt->data[len++] = FT_DIST_DATA >> 8;	//���ͱ���
	rpt->data[len++] = FT_DIST_DATA;	//���ͱ���
	code_len_pos = len;
	len +=2;
//	rpt->data[len++] = (9 + sizeof(ft_distrib_info->gear)) >> 8;	//���������������峤��
//	rpt->data[len++] = (9 + sizeof(ft_distrib_info->gear))&0xFF;

	//�г̱��
	rpt->data[len++] = bdctriptourno[0];
	rpt->data[len++] = bdctriptourno[1];
	rpt->data[len++] = bdctriptourno[2];
	rpt->data[len++] = triptourno;
	//�г������
	rpt->data[len++] = tourserino;


	//�������������� 
	rpt->data[len++] = 0x1;				//����ID����
	

	rpt->data[len++] = FT_GEAR_DISTRB; 			//����ID
	data_len_pos = len;
	len +=2;
/*	rpt->data[len++] = sizeof(ft_distrib_info->gear) >> 8;
	rpt->data[len++] = sizeof(ft_distrib_info->gear)&0xff;	//����ID�������峤��

	rpt->len = len + sizeof(ft_distrib_info->gear);
	
	memcpy((rpt->data)+len ,ft_distrib_info->gear,sizeof(ft_distrib_info->gear));				

	len += sizeof(ft_distrib_info->gear);
*/	
	for (i = 0;i <9; i++)
	{
		if ((ft_distrib_info->gear[i].sec !=0)||(ft_distrib_info->gear[i].mile !=0))
		{
			memcpy((rpt->data)+len ,&(ft_distrib_info->gear[i]),sizeof(ft_time_mile_single_t));	
 			len += sizeof(ft_time_mile_single_t);
			data_len += sizeof(ft_time_mile_single_t);		
		}

	}

	rpt->data[code_len_pos++] = (9 + data_len)>> 8;
	rpt->data[code_len_pos] = (9 + data_len)&0xFF;
	
	rpt->data[data_len_pos++] = data_len>> 8;
	rpt->data[data_len_pos] = data_len&0xff;

	rpt->len = len;

	return len;
}

static uint32_t ft_bigdata_save_altitude_distrb(ft_distrib_data_t *ft_distrib_info,uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
	uint32_t len = 0;
	uint32_t code_len_pos,data_len_pos,data_len = 0;
	int i = 0;
	
	ft_bigdata_pack_t *rpt;
	rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);

	len = ft_bigdata_pack_head(rpt->data,uptime);

	rpt->data[len++] = 1;				//���ͱ������
	rpt->data[len++] = FT_DIST_DATA >> 8;	//���ͱ���
	rpt->data[len++] = FT_DIST_DATA;	//���ͱ���
	code_len_pos = len;
	len +=2;
//	rpt->data[len++] = (9 + sizeof(ft_distrib_info->altitudebak)) >> 8;	//���������������峤��
//	rpt->data[len++] = (9 + sizeof(ft_distrib_info->altitudebak))&0xFF;

	//�г̱��
	rpt->data[len++] = bdctriptourno[0];
	rpt->data[len++] = bdctriptourno[1];
	rpt->data[len++] = bdctriptourno[2];
	rpt->data[len++] = triptourno;
	//�г������
	rpt->data[len++] = tourserino;


	//�������������� 
	rpt->data[len++] = 0x1;				//����ID����
	

	rpt->data[len++] = FT_ALTITUBE_DISTRB; 			//����ID
	data_len_pos = len;
	len +=2;
/*	rpt->data[len++] = sizeof(ft_distrib_info->altitudebak) >> 8;
	rpt->data[len++] = sizeof(ft_distrib_info->altitudebak)&0xff;	//����ID�������峤��

	rpt->len = len + sizeof(ft_distrib_info->altitudebak);
	
	memcpy((rpt->data)+len ,ft_distrib_info->altitudebak,sizeof(ft_distrib_info->altitudebak));				

	len += sizeof(ft_distrib_info->altitudebak);
*/	
	for (i = 0;i <9; i++)
	{
		if ((ft_distrib_info->altitudebak[i].sec !=0)||(ft_distrib_info->altitudebak[i].mile !=0))
		{
			memcpy((rpt->data)+len ,&(ft_distrib_info->altitudebak[i]),sizeof(ft_time_mile_single_t));		
			len += sizeof(ft_time_mile_single_t);
			data_len += sizeof(ft_time_mile_single_t);		
		}

	}

	rpt->data[code_len_pos++] = (9 + data_len)>> 8;
	rpt->data[code_len_pos] = (9 + data_len)&0xFF;
	
	rpt->data[data_len_pos++] = data_len>> 8;
	rpt->data[data_len_pos] = data_len&0xff;

	rpt->len = len;

	return len;
}


static uint32_t ft_bigdata_save_distrib(ft_distrib_data_t *ft_distrib_info, uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
	if (srv_evt_enable&(0x1<<1))
	{
		ft_bigdata_distrib_reserve(ft_distrib_info);		

		ft_bigdata_save_speed_torque(ft_distrib_info,uptime,bdctriptourno,triptourno,tourserino);
		ft_bigdata_save_speed_power(ft_distrib_info,uptime,bdctriptourno,triptourno,tourserino);
		ft_bigdata_save_speed_instpower(ft_distrib_info,uptime,bdctriptourno,triptourno,tourserino);
		ft_bigdata_save_power_ctrltemp(ft_distrib_info,uptime,bdctriptourno,triptourno,tourserino);
		ft_bigdata_save_power_motortemp(ft_distrib_info,uptime,bdctriptourno,triptourno,tourserino);
		ft_bigdata_save_torque_motortemp(ft_distrib_info,uptime,bdctriptourno,triptourno,tourserino);
		ft_bigdata_save_power_batttemp(ft_distrib_info,uptime,bdctriptourno,triptourno,tourserino);
		ft_bigdata_save_speed_distrb(ft_distrib_info,uptime,bdctriptourno,triptourno,tourserino);
		ft_bigdata_save_accpad_distrb(ft_distrib_info,uptime,bdctriptourno,triptourno,tourserino);

	    ft_bigdata_distrib_reserve(ft_distrib_info);	
	}
	
	return 0;
}

static uint32_t ft_bigdata_save_dcdc_distrib(ft_distrib_data_t *ft_distrib_info, uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
   if (srv_evt_enable&(0x1<<1))
   {
       ft_distrib_info->dcdc_power_temper.power = Reverse16(ft_distrib_info->dcdc_power_temper.power);
       
       ft_bigdata_save_power_dcdctemp(ft_distrib_info,uptime,bdctriptourno,triptourno,tourserino);
       
       ft_distrib_info->dcdc_power_temper.power = Reverse16(ft_distrib_info->dcdc_power_temper.power);
   }
 return 0;
}

static uint32_t ft_bigdata_save_distrib_immediately(ft_distrib_data_t *ft_distrib_info, uint32_t uptime,char bdctriptourno[3],int triptourno,int tourserino)
{
    if (srv_evt_enable&(0x1<<1))
    {
        ft_bigdata_distrib_reserve_immediately(ft_distrib_info);
        
        ft_bigdata_save_gear_speed(ft_distrib_info,uptime,bdctriptourno,triptourno,tourserino); 
        ft_bigdata_save_gear_torque(ft_distrib_info,uptime,bdctriptourno,triptourno,tourserino);
        ft_bigdata_save_gear_distrb(ft_distrib_info,uptime,bdctriptourno,triptourno,tourserino);
        ft_bigdata_save_altitude_distrb(ft_distrib_info,uptime,bdctriptourno,triptourno,tourserino);
        
        ft_bigdata_distrib_reserve_immediately(ft_distrib_info);
    }

	return 0;

}


static uint32_t ft_bigdata_save_frequency(ft_frequency_data_t *ft_frequency_info, int sum)
{
	uint32_t len = 0;
	int i = 0;
	
	ft_bigdata_pack_t *rpt;
	
	if (srv_evt_enable&(0x1<<1))
	{
		rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);


		len = ft_bigdata_pack_head_abstime(rpt->data);
		rpt->data[len++] = 1;				//���ͱ������
		rpt->data[len++] = FT_FREQ_DATA >> 8;
		rpt->data[len++] = FT_FREQ_DATA;	//���ͱ���
		rpt->data[len++] = (1 + sizeof(ft_frequency_data_t)*sum) >> 8;	//���������������峤��
		rpt->data[len++] = 1 + sizeof(ft_frequency_data_t)*sum;


		//��������������	
		rpt->data[len++] = sum;				//����ID����

		for (i=0; i<sum; i++)
		{	
			memcpy((rpt->data)+len ,&ft_frequency_info[i],sizeof(ft_frequency_data_t));				//Ƶ��������
			len += sizeof(ft_frequency_data_t);
		}
		
		rpt->len = len;
	}
	
	return len;
}

static uint32_t ft_bigdata_save_errcode(ft_errcode_data_t *ft_errcode_info, int state,int sum)
{
	uint32_t len = 0;
	int i = 0;
	
	ft_bigdata_pack_t *rpt;
	if (srv_evt_enable&(0x1<<2))
	{
		rpt = ft_bigdata_get_unuse_node(&ft_bigdata_realtm_lst,node_insert_before);


		len = ft_bigdata_pack_head_abstime(rpt->data);
		rpt->data[len++] = 1;							//���ͱ������
		rpt->data[len++] = FT_FAULT_DATA >> 8;
		rpt->data[len++] = FT_FAULT_DATA;				//���ͱ���
		rpt->data[len++] = (3 + sizeof(ft_errcode_data_t)*sum) >> 8;	//���������������峤��
		rpt->data[len++] = 3 + sizeof(ft_errcode_data_t)*sum;

		//�������������� 
		rpt->data[len++] = state; 			//�ϱ�״̬	
		rpt->data[len++] = sum >> 8;		//���������
		rpt->data[len++] = sum; 	

		for (i=0; i<sum; i++)
		{	
			memcpy((rpt->data)+len ,&ft_errcode_info[i],sizeof(ft_errcode_data_t));				//Ƶ��������
			len += sizeof(ft_errcode_data_t);
		}
		
		rpt->len = len;
	}
	return len;
}


ft_bigdata_pack_t* ft_bigdata_get_unuse_node(list_t *list,ft_bigdata_list_insert_dir dir)
{
    ft_bigdata_pack_t *rpt;
    list_t *node;
   
    
    if (list_empty(&ft_bigdata_free_lst) && ft_bigdata_cache_save() == 0)
    {
        log_e(LOG_FOTON, "cache data fail, oldest data will lost");
    }
    
    if ((node = list_get_first(&ft_bigdata_free_lst)) == NULL)
    {
        if ((node = list_get_first(&ft_bigdata_delay_lst)) == NULL &&
            (node = list_get_first(&ft_bigdata_realtm_lst)) == NULL)
        {
            /* it should not be happened */
            log_e(LOG_FOTON, "BIG ERROR: no buffer to use.");

            while (1);
        }
    }
    log_i(LOG_FOTON,"get unuse node");
    rpt = list_entry(node, ft_bigdata_pack_t, link);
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

	rpt->type = FT_RPTTYPE_BIGDATA;
    return rpt;
    
}


void ft_bigdata_flush_sending(void)
{
    list_t *node;

    BIGDAT_LOCK();

    while ((node = list_get_last(&ft_bigdata_trans_lst)) != NULL)
    {
        ft_bigdata_pack_t *pack = list_entry(node, ft_bigdata_pack_t, link);

        list_insert_after(pack->list, &pack->link);
    }

    BIGDAT_UNLOCK();
}

//��ʵʱ���ݴ��벹��������ȥ�������ʷ����;
void ft_bigdata_flush_realtm(void)
{
    list_t *node;

    BIGDAT_LOCK();

    while ((node = list_get_first(&ft_bigdata_realtm_lst)) != NULL)
    {
        ft_bigdata_pack_t *pack = list_entry(node, ft_bigdata_pack_t, link);
        pack->list = &ft_bigdata_delay_lst;
        pack->type = FT_RPTTYPE_BIGDATA_DELAY;
        list_insert_before(&ft_bigdata_delay_lst, &pack->link);
    }

    BIGDAT_UNLOCK();
}


//�������
static int ft_bigdata_charge()
{
	uint32_t  charge = 0;
	float  realcurr = 0;		    //ʵʱ����
	static float  charge_curr = 0;	//������
	static float  charge_vol = 0;	//����ѹ
	static float input_power = 0;   //�����ѹ
	uint32_t  heat = 0;
	static int chargeflag = 0;	    //��翪ʼ��־
	static int chargeheatcnt = 0;
	
	static int heatflag = 0;	    //���ȿ�ʼ��־

	static uint32_t charge_temper_cnt = 0;
	static uint32_t  chargetemper[8] = {0};	
	static int32_t charge_temper_id = 0;
	static uint32_t charge_temper_start_calc_flag = 0;
	
	static float  chargecurr[8] = {0};	
	static int32_t charge_curr_id = 0;
	static uint32_t charge_curr_start_calc_flag = 0;	
	
	static float aver_charge_curr = 0;
	static uint32_t charge_sock_temper = 0;

    static int calc_once_flag = 0;

    static uint64_t chargetime = 0;
    static uint32_t uptimep2 = 0;

    static uint16_t termenergy_berfore_chargeoff = 0xFFFE;						

	static float sum_fast_charge_power = 0;

	static int32_t cell_temper_start = 0;
	static int32_t cell_temper_end = 0;	
	static int32_t cell_temper_start_cnt = 0;

	charge = ft_inf->vehi.info[FT_VINF_POWER_BAT_CHARING_REQ] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_POWER_BAT_CHARING_REQ],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_POWER_BAT_CHARING_REQ]) :0x0): 0x0;
	realcurr = ft_inf->vehi.info[FT_VINF_CURRENT] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_CURRENT],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CURRENT]) :0x0): 0x0;
	heat = ft_inf->vehi.info[FT_VINF_POWER_BAT_HEAT_REQ] ?(!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_POWER_BAT_HEAT_REQ],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_POWER_BAT_HEAT_REQ]) :0x0) : 0x0;

	
	if (charge == 1)
	{
		//�жϳ�翪ʼ�������߼��ȿ�ʼ����
		if (((realcurr < -3)&& (heat != 0x01))||((realcurr < -3)&&(heat == 0x01)))
		{		
			RTCTIME timep;
			uint32_t charge_mode = 0;
			
			uint32_t uptimep1;
			

			uint32_t flash_aver_amb_temp_time = 0;
			uint32_t flash_aver_amb_temp = 0;
			struct timeval  nowtime;
			gettimeofday(&nowtime, NULL);
			
			chargeheatcnt++;            

            if (chargetime != 0)
            {
                input_power += (ft_inf->vehi.info[FT_VINF_CURRENT] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CURRENT]) : 0) * \
                    (ft_inf->vehi.info[FT_VINF_VOLTAGE] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_VOLTAGE])  : 0) * \
                    ((tm_get_time() - chargetime)/1000.0);
                
                log_i(LOG_FOTON,"input_power = %f",input_power);
                
            }

          
            chargetime = tm_get_time();
			
			if (chargeheatcnt == 1)
			{
				struct timeval  nowtime;
				uint32_t triplastendtime = 0;
                uint32_t last_charge_endtime = 0;
				uint32_t len;
                
                ft_bigdata_chargeoff_datafinish = 0;
                
				uptimep1 = ((ft_inf->vehi.info[FT_VINF_POWER_BAT_CHARING_REQ] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_POWER_BAT_CHARING_REQ]) : 0)  > (ft_inf->vehi.info[FT_VINF_CURRENT] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_CURRENT]):0)) ? \
					(ft_inf->vehi.info[FT_VINF_POWER_BAT_CHARING_REQ] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_POWER_BAT_CHARING_REQ]):0):(ft_inf->vehi.info[FT_VINF_CURRENT] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_CURRENT]) : 0);
					
				uptimep2 = (uptimep1 >(ft_inf->vehi.info[FT_VINF_CURRENT] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_CURRENT]) : 0)) ? \
					uptimep1: (ft_inf->vehi.info[FT_VINF_CURRENT] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_CURRENT]):0);
                                    
				can_get_time(uptimep2, &timep);
                
				if ((realcurr < -3)&& (heat != 0x01))  //��翪ʼ
                {            
                    bigdata_get_time(&ft_bigdata_info.charge_info.charge_start_time,timep); 				
    				log_o(LOG_FOTON, "Charge start at %d-%d-%d,%d:%d:%d",ft_bigdata_info.charge_info.charge_start_time.year,ft_bigdata_info.charge_info.charge_start_time.mon,ft_bigdata_info.charge_info.charge_start_time.mday,\
    							ft_bigdata_info.charge_info.charge_start_time.hour,ft_bigdata_info.charge_info.charge_start_time.min,ft_bigdata_info.charge_info.charge_start_time.sec);    						

                    chargeflag = 1;
                    ft_bigdata_charge_evt_flag =1;
                }
                else if((realcurr < -3)&&(heat == 0x01)) //���ȿ�ʼ
                {
                    heatflag = 1;
                    ft_bigdata_charge_evt_flag =1;
                    bigdata_get_time(&ft_bigdata_info.charge_info.heat_start_time,timep);                   
                    log_o(LOG_FOTON, "Heat start at %d-%d-%d,%d:%d:%d",ft_bigdata_info.charge_info.heat_start_time.year,ft_bigdata_info.charge_info.heat_start_time.mon,ft_bigdata_info.charge_info.heat_start_time.mday,\
                                ft_bigdata_info.charge_info.heat_start_time.hour,ft_bigdata_info.charge_info.heat_start_time.min,ft_bigdata_info.charge_info.heat_start_time.sec);       
                }
                
				charge_curr = ft_inf->vehi.info[FT_VINF_CURRENT] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CURRENT]) : 0;
				charge_vol = ft_inf->vehi.info[FT_VINF_VOLTAGE] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_VOLTAGE])  : 0;
				
				//charge_mode = ft_inf->vehi.info[FT_VINF_CHARGE_MODE] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CHARGE_MODE]) : 0xffff;
				charge_mode =ft_inf->vehi.info[FT_VINF_CHARGE_MODE] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_CHARGE_MODE],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CHARGE_MODE]) :0xfe)  : 0xfe;
				if ((charge_mode!=1)&&(charge_mode!=2))
					ft_bigdata_info.charge_info.evt = (charge_curr <= -20) ? 0x1 : 0x0;
				else
					ft_bigdata_info.charge_info.evt = (charge_mode == 1) ? 0x0 : 0x1;

                if (calc_once_flag == 0)
                {			
                    BIGDATA_AMB_LOCK1();
                                    
                    gettimeofday(&nowtime, NULL);

                    len = sizeof(uint32_t);
                    cfg_get_para(CFG_ITEM_FTBIGDATA_TRIP_ENDTIME, &triplastendtime, &len);
                    cfg_get_para(CFG_ITEM_FTBIGDATA_CHARGE_ENDTIME, &last_charge_endtime, &len);
         
                    if (((int)(nowtime.tv_sec - triplastendtime) >= averambtemperintv)||((int)(nowtime.tv_sec - last_charge_endtime) >= averambtemperintv))
                    {
                        charge_heat_amb_flag = 1;  
                    }
                    else
                    {
                        charge_heat_amb_flag = 0;
                    }

                    
                    BIGDATA_AMB_UNLOCK1();

                    
                    //ft_bigdata_info.charge_info.init_remain_energy = ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY])*100 : 0xfffe;
                    ft_bigdata_info.charge_info.init_remain_energy = ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY]) :0xfffe)  : 0xfffe;
                    log_o(LOG_FOTON, "charge evt = %d,init_remain_energy = %d,charge_vol = %f",ft_bigdata_info.charge_info.evt,ft_bigdata_info.charge_info.init_remain_energy,charge_vol);

                    calc_once_flag = 1;
                }				
	
				
			}	

			if ((ft_bigdata_info.charge_info.evt == 0x1)&&((realcurr < -3)&& (heat != 0x01)))//��俪ʼ������
			{
				int32_t temp = 0;
				
				sum_fast_charge_power += (ft_inf->vehi.info[FT_VINF_CURRENT] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CURRENT]) : 0) * \
							(ft_inf->vehi.info[FT_VINF_VOLTAGE] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_VOLTAGE])  : 0);

				temp = ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP]) : 0x0;	
				


				if ((chargeheatcnt <=60)&&(temp >= -40)&&(temp <= 70))
				{
					cell_temper_start_cnt++;
					if (cell_temper_start_cnt == 1)
						cell_temper_start = ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP]) : 0x0;  
				
				}
				else if (!cell_temper_start_cnt)
					cell_temper_start = 0xfffffffe;  
				
				
				if ((temp >= -40)&&(temp <= 70))
				{
					cell_temper_end = ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP]) : 0x0;		
				}
				#if 0 //@Lxr 20210329 removed
				else
					cell_temper_end = 0xfffffffe;  
				#endif	

							
				
			}


            if (ft_bigdata_info.charge_info.init_remain_energy == 0)
            {
				ft_bigdata_info.charge_info.init_remain_energy = ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY])*100 :0xfffe)  : 0xfffe;

            }
            
            
            if (ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY])*100 : 0)
            {
                termenergy_berfore_chargeoff  = ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY])*100 :0xfffe)  : 0xfffe;
            }
            
		
			if ((charge_temper_cnt == 10)||(charge_temper_cnt == 0))	//ÿ��10s�ɼ�һ��
			{
				int id = 0;
				id = charge_temper_id;
				uint32_t len = 0;
				len = sizeof(uint32_t);
				cfg_get_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME, &flash_aver_amb_temp_time, &len);
			
				if ((nowtime.tv_sec - flash_aver_amb_temp_time) > (7*24*3600))	//��������¶ȴ���7����Ч�Ļ�������¼��֡����
				{
					charge_temper_id--;
				}
				else
				{
					cfg_get_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER, &flash_aver_amb_temp, &len);
                    cfg_set_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME, &nowtime.tv_sec, sizeof(uint32_t));

                    if ((ft_inf->vehi.info[FT_VINF_GUN_TMP_1])&&(ft_inf->vehi.info[FT_VINF_GUN_TMP_2]))
                    {
                        int64_t tmp1,tmp2 = 0;
                        tmp1 = dbc_get_signal_rawval(ft_inf->vehi.info[FT_VINF_GUN_TMP_1]);
                        tmp2 = dbc_get_signal_rawval(ft_inf->vehi.info[FT_VINF_GUN_TMP_2]);

                        if ((tmp1 != 0xff)&&(tmp1 !=0xfe)&&(tmp2 != 0xff)&&(tmp2 !=0xfe))
                            chargetemper[id] =(dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_GUN_TMP_1])  +  \
											dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_GUN_TMP_2]) )/2 + 40 - flash_aver_amb_temp;
                        else
                            charge_temper_id--;
                        
                    }
                    else
                        charge_temper_id--;
				
						
				/*    
					  log_i(LOG_FOTON, "AAAAA flash_aver_amb_temp = %d,%d,%f,%f",flash_aver_amb_temp,chargetemper[id], dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_GUN_TMP_1]),
					  (ft_inf->vehi.info[FT_VINF_GUN_TMP_2] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_GUN_TMP_2]) : 0x0));
				*/
				}
				
				
				charge_temper_id++;		

				if(charge_temper_id == 8)
				{
					charge_temper_id = 0;
					charge_temper_start_calc_flag = 1;
				}
				

				if (charge_temper_start_calc_flag == 1)		//��ʼ����ƽ���²�
				{
					int i;
					uint32_t sum_charge_sock_temper = 0,aver_charge_sock_temper_tmp = 0;
					
					for (i = 0;i <8; i++)
					{
						sum_charge_sock_temper += chargetemper[i];
					}
					
					aver_charge_sock_temper_tmp = sum_charge_sock_temper/8;

					charge_sock_temper = (aver_charge_sock_temper_tmp > charge_sock_temper) ? aver_charge_sock_temper_tmp : charge_sock_temper;
					
				/*	
				    log_i(LOG_FOTON, "BBBBB charge_sock_temper=%d,aver_charge_sock_temper_tmp = %d,sum_charge_sock_temper = %d",\
						charge_sock_temper,aver_charge_sock_temper_tmp,sum_charge_sock_temper);
				*/
					
				}

				chargecurr[charge_curr_id++] = ft_inf->vehi.info[FT_VINF_CURRENT] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CURRENT]) : 0x0;

				if(charge_curr_id == 8)
				{
					charge_curr_id = 0;
					charge_curr_start_calc_flag = 1;
				}
				
				if (charge_curr_start_calc_flag == 1)  //��ʼ�������ƽ��������
				{
					int i;
					float sum_charge_curr = 0,aver_charge_curr_tmp = 0;
					
					for (i = 0;i <8; i++)
					{
						sum_charge_curr += chargecurr[i];
					}
					
					aver_charge_curr_tmp = sum_charge_curr/8;

					aver_charge_curr = (aver_charge_curr_tmp < aver_charge_curr) ? aver_charge_curr_tmp : aver_charge_curr;
					
				//	log_i(LOG_FOTON, "bbbb aver_charge_curr= %f,aver_charge_curr_tmp = %f,sum_charge_curr=%f",aver_charge_curr,aver_charge_curr_tmp,sum_charge_curr);
			
					
				}
				charge_temper_cnt = 0;
		
			}
			charge_temper_cnt++;
			
		}
	}
    
    if (((chargeflag == 1)&&(charge == 0))||((heatflag == 1)&&(((charge == 1)&&(realcurr < -3)&&(heat != 0x01))||(charge == 0))))//���������߼��Ƚ����Ļ�   
	{
		RTCTIME timep;
		uint32_t uptimep;
		uint32_t flash_aver_amb_temp = 0;
		uint32_t flash_aver_amb_temp_time = 0;
		uint32_t len = 0;
		struct timeval  nowtime;
		gettimeofday(&nowtime, NULL);

		uptimep = ft_inf->vehi.info[FT_VINF_POWER_BAT_CHARING_REQ] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_POWER_BAT_CHARING_REQ]) : 0;
        can_get_time(uptimep, &timep);

        
        //�С���������ҳ���������ֵ����3A�����ޡ������ȡ�����  ,˵�����Ƚ�������������              
        if ((charge == 1)&&(realcurr < -3)&&(heat != 0x01)&&(heatflag == 1))
        {
    		log_o(LOG_FOTON, "Heat end !!!,then start charge");
   		
    		bigdata_get_time(&ft_bigdata_info.charge_info.heat_end_time,timep);
            bigdata_get_time(&ft_bigdata_info.charge_info.charge_start_time,timep); 
            
    	    log_o(LOG_FOTON, "Charge start at %d-%d-%d,%d:%d:%d",ft_bigdata_info.charge_info.charge_start_time.year,ft_bigdata_info.charge_info.charge_start_time.mon,ft_bigdata_info.charge_info.charge_start_time.mday,\
    							ft_bigdata_info.charge_info.charge_start_time.hour,ft_bigdata_info.charge_info.charge_start_time.min,ft_bigdata_info.charge_info.charge_start_time.sec);    						              
    		
    		log_o(LOG_FOTON, "Heat end at %d-%d-%d,%d:%d:%d",ft_bigdata_info.charge_info.heat_end_time.year,ft_bigdata_info.charge_info.heat_end_time.mon,ft_bigdata_info.charge_info.heat_end_time.mday,\
    							ft_bigdata_info.charge_info.heat_end_time.hour,ft_bigdata_info.charge_info.heat_end_time.min,ft_bigdata_info.charge_info.heat_end_time.sec);
    		heatflag = 0;
            chargeflag = 1;
        }
        else
        {

            if ((charge == 0)&&(heatflag == 1))  //����ֱ�ӽ���,û�г��
            {
                log_o(LOG_FOTON, "Heat end !!!,No charge");
                        
                bigdata_get_time(&ft_bigdata_info.charge_info.heat_end_time,timep);
            }

            if ((chargeflag == 1)&&(charge == 0))//������
            {
                bigdata_get_time(&ft_bigdata_info.charge_info.charge_end_time,timep);
            
                cfg_set_para(CFG_ITEM_FTBIGDATA_CHARGE_ENDTIME, &nowtime.tv_sec, sizeof(uint32_t));
            
                log_o(LOG_FOTON, "Charge end at %d-%d-%d,%d:%d:%d",ft_bigdata_info.charge_info.charge_end_time.year,ft_bigdata_info.charge_info.charge_end_time.mon,ft_bigdata_info.charge_info.charge_end_time.mday,\
                                    ft_bigdata_info.charge_info.charge_end_time.hour,ft_bigdata_info.charge_info.charge_end_time.min,ft_bigdata_info.charge_info.charge_end_time.sec);                  
                        
            }

            ft_bigdata_info.charge_info.term_remain_energy = termenergy_berfore_chargeoff;

    		ft_bigdata_info.charge_info.actual_charge =  (((ft_bigdata_info.charge_info.term_remain_energy - ft_bigdata_info.charge_info.init_remain_energy) >=0)&&(ft_bigdata_info.charge_info.term_remain_energy!=0xfffe)&&(ft_bigdata_info.charge_info.init_remain_energy!=0xfffe)) ?  \
    			(ft_bigdata_info.charge_info.term_remain_energy - ft_bigdata_info.charge_info.init_remain_energy) : 0xfffe;
   
    		ft_bigdata_info.charge_info.input_power = abs((int)(input_power/36000.0)) ;  //1ǧ��?ʱ(kW?h)=3600000����(J)

            if (ft_bigdata_info.charge_info.input_power == 0)
            {
                ft_bigdata_info.charge_info.input_power = ft_bigdata_info.charge_info.actual_charge;
                
                ft_bigdata_info.charge_info.charge_effic = 0xFE;
            }
            else
			{
                ft_bigdata_info.charge_info.charge_effic = ((input_power/36000.0)&&(ft_bigdata_info.charge_info.actual_charge!=0xfffe)) ?  \
                     (( abs((int)(((float)ft_bigdata_info.charge_info.actual_charge*100)/(input_power/36000.0)) ) <= 100) ? abs((int)(((float)ft_bigdata_info.charge_info.actual_charge*100)/(input_power/36000.0))) :100):0xfe;
			}
       
    		len = sizeof(uint32_t);
    		cfg_get_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME, &flash_aver_amb_temp_time, &len);
    	
    		if ((nowtime.tv_sec - flash_aver_amb_temp_time) > (7*24*3600))
    			ft_bigdata_info.charge_info.aver_amb_temp = 0xfe;
    		else
    		{
    			cfg_get_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER, &flash_aver_amb_temp, &len);
                cfg_set_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME, &nowtime.tv_sec, sizeof(uint32_t));
    			ft_bigdata_info.charge_info.aver_amb_temp = flash_aver_amb_temp;
    		}
            
    		if (charge_temper_start_calc_flag ==1)
    		{
    			ft_bigdata_info.charge_info.max_aver_charge_socket_temper = ft_bigdata_info.charge_info.evt ? charge_sock_temper + 40 :0xff;
    		}
    		else
    		{
    			ft_bigdata_info.charge_info.max_aver_charge_socket_temper = ft_bigdata_info.charge_info.evt ? 0xfe :0xff;
    		}

    		if (charge_curr_start_calc_flag ==1)
    		{
				log_i(LOG_FOTON, "** %d aver_charge_curr %f",ft_bigdata_info.charge_info.evt ,aver_charge_curr);
				if(aver_charge_curr < 0)
				{
					ft_bigdata_info.charge_info.max_aver_charge_curr = ft_bigdata_info.charge_info.evt ? 4000 - abs((int)(aver_charge_curr*10)) :0xffff;
				}
				else
				{
					ft_bigdata_info.charge_info.max_aver_charge_curr = ft_bigdata_info.charge_info.evt ? 4000 + abs((int)(aver_charge_curr*10)) :0xffff;
				}	
				log_i(LOG_FOTON, "max  aver_charge_curr %d",ft_bigdata_info.charge_info.max_aver_charge_curr);	
    		}
    		else
    		{
    			ft_bigdata_info.charge_info.max_aver_charge_curr = ft_bigdata_info.charge_info.evt ? 0xfffe : 0xffff;
    		}

    		log_o(LOG_FOTON, "charge evt = %d,init_remain_energy = %d,charge_vol = %f,charge_curr = %f",ft_bigdata_info.charge_info.evt,ft_bigdata_info.charge_info.init_remain_energy,charge_vol,charge_curr);
    	

    		log_o(LOG_FOTON, "Charge or heat_no_charge end !!! term_remain_energy = %d,actual_charge = %d,input_power = %d,charge_effic = %d,aver_amb_temp = %d,max_aver_charge_curr = %d,max_aver_charge_socket_temper = %d",ft_bigdata_info.charge_info.term_remain_energy,ft_bigdata_info.charge_info.actual_charge,ft_bigdata_info.charge_info.input_power,\
    			ft_bigdata_info.charge_info.charge_effic,ft_bigdata_info.charge_info.aver_amb_temp,ft_bigdata_info.charge_info.max_aver_charge_curr,ft_bigdata_info.charge_info.max_aver_charge_socket_temper);


			if (ft_bigdata_info.charge_info.evt == 0x1)
			{
				ft_bigdata_info.charge_info.aver_fast_charge_power = (sum_fast_charge_power) ? abs((int)((sum_fast_charge_power*10)/(uptimep - uptimep2))): 0xfffe;

				
			   if ((cell_temper_end != 0xfffffffe)&&(cell_temper_start != 0xfffffffe))
		   			ft_bigdata_info.charge_info.aver_fast_charge_temper = ((cell_temper_end - cell_temper_start +40) >0) ? (cell_temper_end - cell_temper_start +40) : 0x0;
			   else
		   			ft_bigdata_info.charge_info.aver_fast_charge_temper = 0xfe;
			   log_o(LOG_FOTON, "ft_bigdata_info.charge_info.aver_fast_charge_power = %d,ft_bigdata_info.charge_info.aver_fast_charge_temper = %d,sum_fast_charge_power = %f,uptimep =%d, uptimep2 = %d,cell_temper_end = %d,cell_temper_start = %d",ft_bigdata_info.charge_info.aver_fast_charge_power,ft_bigdata_info.charge_info.aver_fast_charge_temper,sum_fast_charge_power,uptimep,uptimep2,cell_temper_end,cell_temper_start);
    	
			
			}
			else
			{
				ft_bigdata_info.charge_info.aver_fast_charge_power = 0xFFFF;
				ft_bigdata_info.charge_info.aver_fast_charge_temper = 0xFF;
			}


            if ((uptimep - uptimep2)/100.0  >= no_report_data_time) 
			{
                ft_bigdata_save_charge(&ft_bigdata_info.charge_info,uptimep);
			}
    		ft_bigdata_chargeoff_datafinish = 1;     
    		memset(&ft_bigdata_info.charge_info,0,sizeof(ft_charge_t));
    		charge_curr = 0;
    		charge_vol = 0;
    		
    		chargeflag = 0;	
    		chargeheatcnt = 0;
    		
    		heatflag = 0;
    			
    		aver_charge_curr = 0;
    		charge_sock_temper = 0;	
    		charge_temper_cnt = 0;
    		
    		charge_temper_start_calc_flag = 0;
    		charge_temper_id = 0;
    		memset(chargetemper,0,sizeof(chargetemper));

    		charge_curr_start_calc_flag = 0;
    		charge_curr_id = 0;
    		memset(chargecurr,0,sizeof(chargecurr));
            
    		input_power = 0;
            chargetime = 0;

            termenergy_berfore_chargeoff = 0xfffe;
			
            sum_fast_charge_power = 0;
			cell_temper_end = 0xfffffffe;
			cell_temper_start = 0;
			cell_temper_start_cnt = 0;
			uptimep2 = 0;
			
            BIGDATA_AMB_LOCK1();
            charge_heat_amb_flag = 0;
            BIGDATA_AMB_UNLOCK1();

            calc_once_flag = 0;
        }

	}

	return 0;
}


#if 1
unsigned int bigdata_carspeed_type(void)
{
    char dbcpath[256 + 1] = {0};
    unsigned int length = 256;

#ifdef FOTON_AUTO_REG
    if (0 == cfg_get_eol_para(EOL_CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#else
    if (0 == cfg_get_para(CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#endif
    {
#if 0
        if((strstr(dbcpath, "[0]") != 0) || (strstr(dbcpath, "[3]") != 0)) 
        {
            return 1;
        }
        else if(strstr(dbcpath, "[6]") != 0) 
        {
            return 2;
        }
        else
        {
            return 3;
        }
#else
        if((strstr(dbcpath, "0X32") != 0)) 
        {
            return 1;
        }
        else
        {
            return 2;
        }
#endif
    }
    return 0;
}
#endif

unsigned int bigdata_carodo_type(void)
{
    char dbcpath[256 + 1] = {0};
    unsigned int length = 256;
    
#ifdef FOTON_AUTO_REG
    if (0 == cfg_get_eol_para(EOL_CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#else
    if (0 == cfg_get_para(CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#endif
    {
		if((strstr(dbcpath, "0X32") != 0)) 
        {
            return 1;
        }
		else
        {
            return 2;
        }
    }
    return 0;
}



//�г�ͳ��
static int ft_bigdata_trip()
{
	static uint16_t tourno = 0;
	static int tourserino = 0;  //�г̱��
	static int tripflag = 0;	//�г̿�ʼ��־
	unsigned int cartype;
    unsigned int odo_cartype;

	static int triptimecnt = 0;
    static uint64_t triptime = 0;
	static uint32_t tripstarttime = 0;
	static uint32_t tripcurstarttime  = 0;
	static uint32_t triplastendtime  = 0;
	static int tripcnt = 0;
	static int crossdaytripflag = 0;	//����ʱ�Ƿ����г̱�־
	
	static char bdctriptourno[3] = {0};
    char strbdctriptournotmp[7] = {0};
    char bdctriptournotmp[3] = {0};
//	char strbdctriptourno[3] = {0};
    
    static int triptourno = 0;
    char flashbdctriptourno[4] = {0};
    char flashstrbdctriptourno[9] = {0};

	static int temper = 0;	//���±�־  0Ϊ��������1Ϊ���䣬2Ϊ����

	static uint32_t coldtime = 0;
	static uint32_t coldstartmile= 0;
	static uint32_t coldendmile= 0;
	static uint32_t coldmile= 0xFFFE;
	static uint32_t coldstartenergy= 0;
	static float coldendenergy= 0;
	static float coldenergy= 0;
	static uint32_t coldcnt = 0;
    static float sum_coldenergy = 0;


	static uint32_t heattime = 0;
	static uint32_t heatstartmile= 0;
	static uint32_t heatendmile= 0;
	static uint32_t heatmile= 0xFFFE;
	static uint32_t heatstartenergy= 0;
	static uint32_t heatendenergy= 0;
	static float heatenergy= 0;
    static int heatcnt = 0;
    static float sum_heatenergy = 0;

    static float sum_energy = 0;
	
	uint32_t  cold = 0;
	uint32_t  heat = 0;
	uint32_t  charge = 0;
	uint32_t  sig_ready = 0;
	uint32_t  len = 0;


    static uint16_t accoff_berfore_term_remain_energy =0;			    //��on��֮ǰ����ֹʣ������
	static uint32_t accoff_berfore_term_mile = 0;						//��on��֮ǰ�Ľ������

	//�ֲ�����
	uint32_t  gear = 0;
    uint8_t sft = 0;
	int32_t   motor_speed = 0;	
	uint32_t  motor_speed_serino = 0;	

	int32_t  torque = 0;	
	uint32_t  torque_serino = 0;	
	uint32_t  sppeed_torque_serino = 0;
    
	float  mcu_bus_vol = 0;
	float  mcu_bus_cur = 0;
	int32_t  motor_power = 0;	
	uint32_t  motor_power_serino = 0;	
	
	int32_t speed_serino = 0;
	int32_t speed_serino_2 = 0;
	uint32_t instant_power = 0;
	uint32_t instant_power_serino = 0;
	float output_vol = 0;
	float output_cur = 0;

	static float aver_motor_output_power = 0;
	static uint32_t aver_motor_ctrltemper = 0;
	static float aver_motor_output_power_2 = 0;
	static uint32_t aver_motor_temper = 0;
	static float aver_motor_torque = 0;
//	static float aver_batt_power = 0;
//	static uint32_t aver_cell_temper = 0;
	static uint32_t aver_dcdc_temper = 0;
	static float aver_dcdc_power = 0;
	static int32_t cell_temper_start = 0;
	static int32_t cell_temper_end = 0;	
	static int32_t cell_temper_start_cnt = 0;
	
	static ft_temperup_t  temperup[8] = {{0}};	
	static uint32_t temper_up_cnt = 0;
	static ft_temperup_id temper_up_id[9] = {{0}};	

	float  accpad = 0;
    uint32_t  accpad_serino = 0;    

	uint32_t altitudeBak = 0;
	int32_t altitude_serino = 0;
	
	float  cur_speed = 0;
	float  aver_mile = 0;
	static uint32_t last_speed = 0;

	static ft_distrib_mile_t distrib_mile;

	int i,j = 0;
    int64_t tmp = 0;
    double tm_curr = 0;
    double tm_vol = 0;

	struct tm timenow;
	static struct tm timebefore;
	static struct tm timecrossdaytrip;
	struct timeval  tv;	
	gettimeofday(&tv, NULL);
    localtime_r(&tv.tv_sec,&timenow);

    odo_cartype = bigdata_carodo_type();

	charge = ft_inf->vehi.info[FT_VINF_CHARGE] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_CHARGE],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CHARGE]) :0x0): 0x0;

	sig_ready = ft_inf->vehi.info[FT_VINF_READY] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_READY],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_READY]) :0x0): 0x0;

	//�г̿�ʼ
	if ((charge == 0)&&(sig_ready == 1))
	{
		
		uint32_t flash_aver_amb_temp_time = 0;
		static uint32_t flash_aver_amb_temp = 0;
		struct timeval  nowtime;
		int32_t temp = 0;

        cartype = bigdata_carspeed_type();
        
		gettimeofday(&nowtime, NULL);
		tripflag = 1;
		tripcnt++;
        ft_bigdata_readyoff_datafinish = 0;

		cold = ft_inf->vehi.info[FT_VINF_COOLST] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_COOLST]) : 0x0;

		heat = ft_inf->vehi.info[FT_VINF_HEATST] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_HEATST]) : 0x0;

        tm_curr = ft_inf->vehi.info[FT_VINF_CURRENT] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CURRENT]) : 0;
        tm_vol = ft_inf->vehi.info[FT_VINF_VOLTAGE] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_VOLTAGE]) : 0;
        if (1 == ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_CURRENT],2000))
        {
        	tm_curr = 0;
        }
        if (1 == ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_VOLTAGE],2000))
        {
        	tm_vol = 0;
        } 
        
        sum_energy += tm_curr * tm_vol;
		 

		if ((cold > 0)&&(temper != 2))	//���俪ʼ
		{
			temper = 1;
			coldtime ++;
			coldcnt ++;
			if (coldcnt == 1)
			{
			    if(odo_cartype == 1)
					coldstartmile = ft_inf->vehi.info[FT_VINF_ODO] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO])*10 :0xfffe)  : 0xfffe;
				    //coldstartmile = ft_inf->vehi.info[FT_VINF_ODO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO]) * 10 : 0x0;
                // else if(odo_cartype == 2)
				//     coldstartmile = ft_inf->vehi.info[FT_VINF_ODO_TWO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_TWO]) * 10 : 0x0;
                // else
				//     coldstartmile = ft_inf->vehi.info[FT_VINF_ODO_THREE] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_THREE]) * 10 : 0x0;
                
				coldstartenergy = ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY])*100 : 0x0;
				log_i(LOG_FOTON, "odo_cartype %d Colding  Start !!! coldstartmile = %d,coldstartenergy = %d",odo_cartype,coldstartmile, coldstartenergy);	
			}

            sum_coldenergy += tm_curr * tm_vol;
            
		}
		else if ((cold == 0)&&(temper == 1)) //�������
		{
            if(odo_cartype == 1)
				coldendmile = ft_inf->vehi.info[FT_VINF_ODO] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO])*10 :0xfffe)  : 0xfffe;
                //coldendmile = ft_inf->vehi.info[FT_VINF_ODO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO]) * 10 : 0x0;
            // else if(odo_cartype == 2)
            //     coldendmile = ft_inf->vehi.info[FT_VINF_ODO_TWO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_TWO]) * 10 : 0x0;
            // else
            //     coldendmile = ft_inf->vehi.info[FT_VINF_ODO_THREE] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_THREE]) * 10 : 0x0;
            
			coldendenergy = ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY])*100 : 0x0;

            if (coldcnt < no_report_data_time)
            {
                coldtime -= coldcnt;
            	log_i(LOG_FOTON, "Colding  End ,but less than 5 min !!! coldendmile = %d,coldendenergy = %d,coldmile = %d",coldendmile, coldendenergy,coldmile);	
                           		
            }
            else
            {
				if( !ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) )
				{
                coldmile += (coldendmile - coldstartmile);
				}
				else
				{
					coldmile = 0xFFFE;
				}
                
    			coldenergy += sum_coldenergy;
    			log_i(LOG_FOTON, "Colding  End !!! coldendmile = %d,coldendenergy = %d,coldmile = %d,coldenergy = %f",coldendmile, coldendenergy,coldmile,coldenergy);	
            }
            
            temper = 0;
            coldcnt =0;
            sum_coldenergy = 0;

		}

		if ((heat > 0)&&(temper != 1))	//���ȿ�ʼ
		{
			temper = 2;
			heattime ++;
			heatcnt ++;
				
			if (heatcnt == 1)
			{	
			    if(odo_cartype == 1)
                    heatstartmile = ft_inf->vehi.info[FT_VINF_ODO] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO])*10 :0xfffe)  : 0xfffe;
					//heatstartmile = ft_inf->vehi.info[FT_VINF_ODO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO]) * 10 : 0x0;
                // else if(odo_cartype == 2)
                //     heatstartmile = ft_inf->vehi.info[FT_VINF_ODO_TWO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_TWO]) * 10 : 0x0;
                // else
                //     heatstartmile = ft_inf->vehi.info[FT_VINF_ODO_THREE] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_THREE]) * 10 : 0x0;
                
				heatstartenergy = ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY])*100 : 0x0;
				log_i(LOG_FOTON, "Heat  Start !!! heatstartmile = %d,heatstartenergy = %d",heatstartmile, heatstartenergy);	
			}
            
            sum_heatenergy += tm_curr * tm_vol;

            
		}	
		else if ((heat == 0)&&(temper == 2)) //���Ƚ���
		{
			if(odo_cartype == 1)
                heatendmile = ft_inf->vehi.info[FT_VINF_ODO] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO])*10 :0xfffe)  : 0xfffe;
				//heatendmile = ft_inf->vehi.info[FT_VINF_ODO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO]) * 10 : 0x0;
            // else if(odo_cartype == 2)
            //     heatendmile = ft_inf->vehi.info[FT_VINF_ODO_TWO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_TWO]) * 10 : 0x0;
            // else
            //     heatendmile = ft_inf->vehi.info[FT_VINF_ODO_THREE] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_THREE]) * 10 : 0x0;
            
			heatendenergy = ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY])*100 : 0x0;

            if (heatcnt < no_report_data_time)
            {
                heattime -= heatcnt;
                log_i(LOG_FOTON, "Heat End !!! heatendmile = %d,heatendenergy = %d,heatmile = %d,heatenergy = %f",heatendmile, heatendenergy,heatmile,heatenergy);              
            }
            else
            {                
				if(!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT))
				{
                heatmile += (heatendmile - heatstartmile);
				} 
				else
				{
					heatmile = 0xFFFE;
				}            
    			heatenergy += sum_heatenergy;   		
                log_i(LOG_FOTON, "Heat End !!! heatendmile = %d,heatendenergy = %d,heatmile = %d,heatenergy = %f",heatendmile, heatendenergy,heatmile,heatenergy);              
    		}
			
			
			temper = 0;
            heatcnt =0;
            sum_heatenergy = 0;

		}
		
		if (tripcnt == 1)
		{
			RTCTIME timep;
			BIGDATA_TIME trip_start_time;
			uint32_t cfglen;
			char cfgtriptourno[4] = {0};
			char strcfgtriptourno[9] = {0};
            uint32_t last_charge_endtime  = 0;

			memset(&ft_bigdata_info.hundred_km_energy_info,0,sizeof(ft_hundred_km_energy_t));
			memset(&ft_bigdata_info.distrib_info,0,sizeof(ft_distrib_data_t));
			memset(&distrib_mile,0,sizeof(ft_distrib_mile_t));
			memset(bdctriptourno,0,3);
			
			tripstarttime = ft_inf->vehi.info[FT_VINF_READY] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_READY]) : 0;
			tripcurstarttime = nowtime.tv_sec;
            
			cfglen = sizeof(uint32_t);
			cfg_get_para(CFG_ITEM_FTBIGDATA_TRIP_ENDTIME, &triplastendtime, &cfglen);
            cfg_get_para(CFG_ITEM_FTBIGDATA_CHARGE_ENDTIME, &last_charge_endtime, &cfglen);

			if (((int)(tripcurstarttime - triplastendtime) >= averambtemperintv) || ((int)(tripcurstarttime - last_charge_endtime) >= averambtemperintv))
			{
				BIGDATA_AMB_LOCK2();
				trip_amb_flag = 1;	
				log_i(LOG_FOTON, "*** trip_amb_flag ***");
				BIGDATA_AMB_UNLOCK2();
			}
			
			can_get_time(tripstarttime, &timep);	
			bigdata_get_time(&trip_start_time,timep);

			cfglen = sizeof(strcfgtriptourno);
			cfg_get_para(CFG_ITEM_FTBIGDATA_TRIPTOURNO, strcfgtriptourno, &cfglen);
	
			str_to_bcd(cfgtriptourno,sizeof(cfgtriptourno),strcfgtriptourno,cfglen-1);
		
			//���cfg���汣���г̱�ŵ��ǵ���Ļ�
			if ((cfgtriptourno[0]== trip_start_time.year)&&(cfgtriptourno[1]== trip_start_time.mon)&&(cfgtriptourno[2]== trip_start_time.mday))
			{
				 tourno = cfgtriptourno[3];	
                 log_i(LOG_FOTON, "cfgtriptourno[3] = %d,tourno = %d",cfgtriptourno[3],tourno);
			}

			bdctriptourno[0] = trip_start_time.year;
			bdctriptourno[1] = trip_start_time.mon;
			bdctriptourno[2] = trip_start_time.mday;
			triptourno = tourno;	

			
			timebefore.tm_year = timenow.tm_year;
			timebefore.tm_mon = timenow.tm_mon;
			timebefore.tm_mday = timenow.tm_mday;	
			
			bigdata_get_time(&ft_bigdata_info.hundred_km_energy_info.start_time,timep);
	
			log_i(LOG_FOTON, "Trip start at %d-%d-%d,%d:%d:%d",ft_bigdata_info.hundred_km_energy_info.start_time.year,ft_bigdata_info.hundred_km_energy_info.start_time.mon,ft_bigdata_info.hundred_km_energy_info.start_time.mday,\
						ft_bigdata_info.hundred_km_energy_info.start_time.hour,ft_bigdata_info.hundred_km_energy_info.start_time.min,ft_bigdata_info.hundred_km_energy_info.start_time.sec);
			
			//ft_bigdata_info.hundred_km_energy_info.init_remain_energy = ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY])*100 : 0xfffe;
			ft_bigdata_info.hundred_km_energy_info.init_remain_energy =	ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY])*100 :0xfffe)  : 0xfffe;														    	
            if(odo_cartype == 1)
				ft_bigdata_info.hundred_km_energy_info.init_mile = ft_inf->vehi.info[FT_VINF_ODO] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO])*10 :0xfffffffe)  : 0xfffffffe;														    	
				//ft_bigdata_info.hundred_km_energy_info.init_mile = ft_inf->vehi.info[FT_VINF_ODO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO]) * 10 : 0xfffffffe;
			// else if(odo_cartype == 2)
            //     ft_bigdata_info.hundred_km_energy_info.init_mile = ft_inf->vehi.info[FT_VINF_ODO_TWO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_TWO]) * 10 : 0xfffffffe;
            // else
            //     ft_bigdata_info.hundred_km_energy_info.init_mile = ft_inf->vehi.info[FT_VINF_ODO_THREE] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_THREE]) * 10 : 0xfffffffe;
            
			log_i(LOG_FOTON, "Trip start trip_init_remain_energy = %d,trip_init_mile = %d",ft_bigdata_info.hundred_km_energy_info.init_remain_energy,ft_bigdata_info.hundred_km_energy_info.init_mile);
			
			len = sizeof(uint32_t);
			cfg_get_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME, &flash_aver_amb_temp_time, &len);


			 if ((nowtime.tv_sec - flash_aver_amb_temp_time) > (3600*24*7))
    		 {
    			 log_i(LOG_FOTON,"flash_aver_amb_temp is invalid !!");	
				 flash_aver_amb_temp = 0xfffe;
    		 }
    		 else 
    		 {
    			 cfg_get_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER, &flash_aver_amb_temp, &len);
    			 cfg_set_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME, &nowtime.tv_sec, sizeof(uint32_t));
				 //log_i(LOG_FOTON,"flash_aver_amb_temp = %d",flash_aver_amb_temp);	
    		 }

		}
		
          if (ft_bigdata_info.hundred_km_energy_info.init_mile == 0xfffffffe)
          {
            if(odo_cartype == 1)
			    ft_bigdata_info.hundred_km_energy_info.init_mile = ft_inf->vehi.info[FT_VINF_ODO] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO])*10 :0xfffffffe) : 0xfffffffe;
                //ft_bigdata_info.hundred_km_energy_info.init_mile = ft_inf->vehi.info[FT_VINF_ODO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO]) * 10 : 0xfffffffe;
            // else if(odo_cartype == 2)
            //     ft_bigdata_info.hundred_km_energy_info.init_mile = ft_inf->vehi.info[FT_VINF_ODO_TWO] ? dbc_get_signal_curr_value(
            //                       ft_inf->vehi.info[FT_VINF_ODO_TWO]) * 10 : 0xfffffffe;
            // else
            //     ft_bigdata_info.hundred_km_energy_info.init_mile = ft_inf->vehi.info[FT_VINF_ODO_THREE] ? dbc_get_signal_curr_value(
            //                       ft_inf->vehi.info[FT_VINF_ODO_THREE]) * 10 : 0xfffffffe;
          }
		  
          if (ft_bigdata_info.hundred_km_energy_info.init_remain_energy == 0xfffe)
          {
              ft_bigdata_info.hundred_km_energy_info.init_remain_energy = ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY] ? \
			                                                       (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY],FT_BIGDATA_TMOUT) ? \
			                                                       dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY])*100 :0xfffe)  : 0xfffe;
          }


        //   if ((ft_inf->vehi.info[FT_VINF_ODO] ? dbc_get_signal_curr_value(
        //           ft_inf->vehi.info[FT_VINF_ODO]) * 10 : 0) && (odo_cartype == 1))
        //   {
              accoff_berfore_term_mile = ft_inf->vehi.info[FT_VINF_ODO] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO])*10 :0xfffffffe) : 0xfffffffe;
        //  }
        //   else if ((ft_inf->vehi.info[FT_VINF_ODO_TWO] ? dbc_get_signal_curr_value(
        //             ft_inf->vehi.info[FT_VINF_ODO_TWO]) * 10 : 0) && (odo_cartype == 2))
        //     {
        //         accoff_berfore_term_mile = ft_inf->vehi.info[FT_VINF_ODO_TWO] ? dbc_get_signal_curr_value(
        //             ft_inf->vehi.info[FT_VINF_ODO_TWO]) * 10 : 0xfffffffe;
        //     }
        //     else if((ft_inf->vehi.info[FT_VINF_ODO_THREE] ? dbc_get_signal_curr_value(
        //               ft_inf->vehi.info[FT_VINF_ODO_THREE]) * 10 : 0) && (odo_cartype == 3))
        //       {
        //           accoff_berfore_term_mile = ft_inf->vehi.info[FT_VINF_ODO_THREE] ? dbc_get_signal_curr_value(
        //               ft_inf->vehi.info[FT_VINF_ODO_THREE]) * 10 : 0xfffffffe;
        //       }

                                    
        //   if (ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY] ? 
        //           dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY])*100 : 0)
        //   {
              accoff_berfore_term_remain_energy= ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY] ? \
			                                                       (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY],FT_BIGDATA_TMOUT) ? \
			                                                       dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY])*100 :0xfffe)  : 0xfffe;                         
        //  }

				  
			/****************************************************�ֲ�����***************************************************************/

    			 
    	  if (0 == ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP],2000))
    	  {
			  temp = ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP]) : 0x0;  
    	  
	    	  if ((tripcnt <=60)&&(temp > -40)&&(temp < 70))
	    	  {
	    		  cell_temper_start_cnt++;
	    		  if (cell_temper_start_cnt == 1)
	    			  cell_temper_start = ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP]) : 0x0;  
	    	  
	    	  }
	    	  else if(!cell_temper_start_cnt)
	    		  cell_temper_start = 0xfffffffe;  
		  }
		  else if(cell_temper_start_cnt == 0)
		  {
		  	 cell_temper_start = 0xfffffffe;
		  }

		  log_i(LOG_FOTON,"cell_temper_start_cnt = %d,cell_temper_start = %d",cell_temper_start_cnt,cell_temper_start);
		  

		  if ((temp > -40)&&(temp < 70))
    	  {
    		  cell_temper_end = ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP]) : 0x0;   	  
    	  }
    	  else
    		  cell_temper_end = 0xfffffffe;  
		

		motor_speed = ft_inf->motor[0].info[FT_MINF_SPEED] ? dbc_get_signal_curr_value(ft_inf->motor[0].info[FT_MINF_SPEED]) : 0x0;

        if(cartype)
		    cur_speed = ft_inf->vehi.info[FT_VINF_SPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SPEED])  : 0;
        else
		    cur_speed = ft_inf->vehi.info[FT_VINF_MSSPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_MSSPEED])  : 0;
        
		torque = ft_inf->motor[0].info[FT_MINF_TORQUE] ? dbc_get_signal_curr_value(ft_inf->motor[0].info[FT_MINF_TORQUE]): 0;


		mcu_bus_vol = ft_inf->motor[0].info[FT_MINF_VOLTAGE] ? dbc_get_signal_curr_value(ft_inf->motor[0].info[FT_MINF_VOLTAGE]): 0;
		mcu_bus_cur = ft_inf->motor[0].info[FT_MINF_CURRENT] ? dbc_get_signal_curr_value(ft_inf->motor[0].info[FT_MINF_CURRENT]): 0;
	
		motor_power = abs((int)(mcu_bus_vol * mcu_bus_cur/1000));

		output_vol = ft_inf->vehi.info[FT_VINF_VOLTAGE] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_VOLTAGE]): 0;
		output_cur = ft_inf->vehi.info[FT_VINF_CURRENT] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CURRENT]): 0;
		instant_power = abs((int)(output_vol * output_cur/1000));

		accpad = ft_inf->vehi.info[FT_VINF_ACCPAD] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ACCPAD]): 0;

        gear = ft_inf->vehi.info[FT_VINF_SHIFT] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SHIFT]) : 0x0;

        if(gear <= 255)
        {
            sft = ft_inf->vehi.shift_tbl[gear];
        }
        else
        {
            sft = 0;
        }
        switch (sft)
        {
           case 'N':
              gear = 0;
              break;

           case 'D':
              gear = 1;
              break;

           default:
              gear = 0xfffffffe;
              break;
        }
      
		if (gps_get_fix_status() == 2)			//�����λ�ɹ�
		{
			GPS_DATA gpsdata;        
			gps_get_snap(&gpsdata); 

			altitudeBak  = (uint32_t)gpsdata.altitude;		   
		}
		else
			altitudeBak = 0xfffffffe;
			
		switch (motor_speed)
		{
            case 0 ... 499:
                motor_speed_serino = 0x1;
                break;
            case 500 ... 999:
                motor_speed_serino = 0x2;
                break;
			case 1000 ... 1499:
				motor_speed_serino = 0x3;
				break;
		    case 1500 ... 1999:
	            motor_speed_serino = 0x4;
	            break;		
		    case 2000 ... 2499:
	            motor_speed_serino = 0x5;
	            break;
			case 2500 ... 2999:
	            motor_speed_serino = 0x6;
	            break;
			case 3000 ... 3499:
	            motor_speed_serino = 0x7;
	            break;
			case 3500 ... 3999:
	            motor_speed_serino = 0x8;
	            break;
		    case 4000 ... 4499:
	            motor_speed_serino = 0x9;
	            break;
		    case 4500 ... 4999:
	            motor_speed_serino = 0xa;
	            break;
			case 5000 ... 5999:
	            motor_speed_serino = 0xb;
	            break;
			case 6000 ... 6999:
	            motor_speed_serino = 0xc;
	            break;
			case 7000 ... 7999:
	            motor_speed_serino = 0xd;
	            break;
			case 8000 ... 8999:
	            motor_speed_serino = 0xe;
	            break;
			case 9000 ... 9999:
	            motor_speed_serino = 0xf;
	            break;
			case 10000 ...10999:
	            motor_speed_serino = 0x10;
	            break;


            default:
				if(motor_speed <0)
					motor_speed_serino =0x0;
				else
					motor_speed_serino = 0x11;
                break;
        }

#if 1
		switch (torque)
		{
            case 0 ... 59:
                torque_serino = 0x0;
                break;
			case 60 ... 119:
                torque_serino = 0x1;
                break;
            case 120 ... 179:
                torque_serino = 0x2;
                break;
			case 180 ... 239:
				torque_serino = 0x3;
				break;
		    case 240 ... 299:
	            torque_serino = 0x4;
	            break;		
		    case 300 ... 359:
	            torque_serino = 0x5;
	            break;
			case 360 ... 479:
	            torque_serino = 0x6;
	            break;
			case 480 ... 599:
	            torque_serino = 0x7;
	            break;
			case 600 ... 719:
	            torque_serino = 0x8;
	            break;
		    case 720 ... 839:
	            torque_serino = 0x9;
	            break;
		    case 840 ... 959:
	            torque_serino = 0xa;
	            break;
			case 960 ... 1079:
	            torque_serino = 0xb;
	            break;
			case 1080 ... 1199:
	            torque_serino = 0xc;
	            break;
			case 1200 ... 1439:
	            torque_serino = 0xd;
	            break;
			case 1440 ... 1679:
	            torque_serino = 0xe;
	            break;
			case 1680 ... 1919:
	            torque_serino = 0xf;
	            break;
			case 1920 ...2159:
	            torque_serino = 0x10;
	            break;
			case 2160 ...2399:
	            torque_serino = 0x11;
	            break;
			case 2400 ...2639:
	            torque_serino = 0x12;
	            break;

            default:
				if(torque >=2640)
					torque_serino =0x13;
				break;
        }
#endif
        switch (torque)
        {

            case -120 ... -61:
                sppeed_torque_serino = 0x1;
                break;
            case -60 ... -1:
                sppeed_torque_serino = 0x2;
                break;
            case 0 ... 59:
                sppeed_torque_serino = 0x3;
                break;
            case 60 ... 119:
                sppeed_torque_serino = 0x4;
                break;
            case 120 ... 179:
                sppeed_torque_serino = 0x5;
                break;
            case 180 ... 239:
                sppeed_torque_serino = 0x6;
                break;
            case 240 ... 299:
                sppeed_torque_serino = 0x7;
                break;      
            case 300 ... 359:
                sppeed_torque_serino = 0x8;
                break;
            case 360 ... 479:
                sppeed_torque_serino = 0x9;
                break;
            case 480 ... 599:
                sppeed_torque_serino = 0xa;
                break;
            case 600 ... 719:
                sppeed_torque_serino = 0xb;
                break;
            case 720 ... 839:
                sppeed_torque_serino = 0xc;
                break;
            case 840 ... 959:
                sppeed_torque_serino = 0xd;
                break;
            case 960 ... 1079:
                sppeed_torque_serino = 0xe;
                break;
            case 1080 ... 1199:
                sppeed_torque_serino = 0xf;
                break;
            case 1200 ... 1439:
                sppeed_torque_serino = 0x10;
                break;
            case 1440 ... 1679:
                sppeed_torque_serino = 0x11;
                break;
            case 1680 ... 1919:
                sppeed_torque_serino = 0x12;
                break;
            case 1920 ...2159:
                sppeed_torque_serino = 0x13;
                break;
            case 2160 ...2399:
                sppeed_torque_serino = 0x14;
                break;
            case 2400 ...2639:
                sppeed_torque_serino = 0x15;
                break;

            default:
                if(torque >=2640)
                    sppeed_torque_serino =0x16;
                else if (torque <-120)
                    sppeed_torque_serino =0x0;
                break;
        }

		switch (motor_power)
		{
			case 0 ... 19:
				motor_power_serino = 0x1;
				break;
			case 20 ... 39:
				motor_power_serino = 0x2;
				break;
			case 40 ... 59:
				motor_power_serino = 0x3;
				break;
			case 60 ... 79:
				motor_power_serino = 0x4;
				break;		
			case 80 ... 99:
				motor_power_serino = 0x5;
				break;
			case 100 ... 119:
				motor_power_serino = 0x6;
				break;
			case 120 ... 139:
				motor_power_serino = 0x7;
				break;
			case 140 ... 179:
				motor_power_serino = 0x8;
				break;
			case 180 ... 219:
				motor_power_serino = 0x9;
				break;
			case 220 ... 259:
				motor_power_serino = 0xa;
				break;
			case 260 ... 299:
				motor_power_serino = 0xb;
				break;
			case 300 ... 339:
				motor_power_serino = 0xc;
				break;
			case 340 ... 1000000:
				motor_power_serino = 0xd;
				break;

			default:
				if(motor_power >= 340)
					motor_power_serino = 0xd;
				else
					motor_power_serino = 0x0;
				break;
		}

		if(mcu_bus_cur < 0)
		{
			motor_power_serino = 0x0;
		}
     
		if((cur_speed>0)&&(cur_speed<=9.9999))
			speed_serino = 0x0;
		else if((cur_speed>9.9999)&&(cur_speed<=19.9999))
			speed_serino = 0x1;
        else if((cur_speed>19.9999)&&(cur_speed<=29.9999))
			speed_serino = 0x2;
        else if((cur_speed>29.9999)&&(cur_speed<=39.9999))
			speed_serino = 0x3;
        else if((cur_speed>39.9999)&&(cur_speed<=49.9999))
			speed_serino = 0x4;	
        else if((cur_speed>49.9999)&&(cur_speed<=59.9999))
			speed_serino = 0x5;
        else if((cur_speed>59.9999)&&(cur_speed<=69.9999))
			speed_serino = 0x6;
        else if((cur_speed>69.9999)&&(cur_speed<=79.9999))
			speed_serino = 0x7;
        else if((cur_speed>79.9999)&&(cur_speed<=89.9999))
			speed_serino = 0x8;
        else if((cur_speed>89.9999)&&(cur_speed<=99.9999))
			speed_serino = 0x9;
        else if((cur_speed>99.9999)&&(cur_speed<=109.9999))
			speed_serino = 0xa;
        else if((cur_speed>109.9999)&&(cur_speed<=119.9999))
			speed_serino = 0xb;
        else if(cur_speed>119.9999)
            speed_serino = 0xc;
        else if (cur_speed == 0)
            speed_serino = -1;

		if((cur_speed>0)&&(cur_speed<=9.9999))
			speed_serino_2 = 0x1;
		else if((cur_speed>9.9999)&&(cur_speed<=19.9999))
			speed_serino_2 = 0x2;
        else if((cur_speed>19.9999)&&(cur_speed<=29.9999))
			speed_serino_2 = 0x3;
        else if((cur_speed>29.9999)&&(cur_speed<=39.9999))
			speed_serino_2 = 0x4;
        else if((cur_speed>39.9999)&&(cur_speed<=49.9999))
			speed_serino_2 = 0x5;	
        else if((cur_speed>49.9999)&&(cur_speed<=59.9999))
			speed_serino_2 = 0x6;
        else if((cur_speed>59.9999)&&(cur_speed<=69.9999))
			speed_serino_2 = 0x7;
        else if((cur_speed>69.9999)&&(cur_speed<=79.9999))
			speed_serino_2 = 0x8;
        else if((cur_speed>79.9999)&&(cur_speed<=89.9999))
			speed_serino_2 = 0x9;
        else if((cur_speed>89.9999)&&(cur_speed<=99.9999))
			speed_serino_2 = 0xa;
        else if((cur_speed>99.9999)&&(cur_speed<=109.9999))
			speed_serino_2 = 0xb;
        else if((cur_speed>109.9999)&&(cur_speed<=119.9999))
			speed_serino_2 = 0xc;
        else if(cur_speed>119.9999)
            speed_serino_2 = 0xd;
        else if (cur_speed == 0)
            speed_serino_2 = 0;
        
		switch (instant_power)
		{
			case 0 ... 9:
				instant_power_serino = 0x1;
				break;
			case 10 ... 19:
				instant_power_serino = 0x2;
				break;
			case 20 ... 29:
				instant_power_serino = 0x3;
				break;
			case 30 ... 39:
				instant_power_serino = 0x4;
				break;
			case 40 ... 49:
				instant_power_serino = 0x5;
				break;	
			case 50 ... 59:
				instant_power_serino = 0x6;
				break;
			case 60 ... 69:
				instant_power_serino = 0x7;
				break;
			case 70 ... 79:
				instant_power_serino = 0x8;
				break;
			case 80 ... 89:
				instant_power_serino = 0x9;
				break;
			case 90 ... 99:
				instant_power_serino = 0xa;
				break;
			case 100 ... 109:
				instant_power_serino = 0xb;
				break;
			case 110 ... 119:
				instant_power_serino = 0xc;
				break;
			case 120 ... 129:
				instant_power_serino = 0xd;
				break;
			case 130 ... 139:
				instant_power_serino = 0xe;
				break;
			case 140 ... 149:
				instant_power_serino = 0xf;
				break;

			default:
				if(instant_power < 0)
					instant_power_serino = 0x0;
				else
					instant_power_serino = 0x10;
				break;
		}

		switch (altitudeBak)
		{
			case 500 ... 999:
				altitude_serino = 0x1;
				break;
			case 1000 ... 1499:
				altitude_serino = 0x2;
				break;
			case 1500 ... 1999:
				altitude_serino = 0x3;
				break;		
			case 2000 ... 2499:
				altitude_serino = 0x4;
				break;
			case 2500 ... 2999:
				altitude_serino = 0x5;
				break;
			case 3000 ... 3499:
				altitude_serino = 0x6;
				break;
			case 3500 ... 3999:
				altitude_serino = 0x7;
				break;

			default:
				if ((altitudeBak >= 4000)&&(altitudeBak != 0xfffffffe))
					altitude_serino = 0x8;
				else if (altitudeBak < 500)
					altitude_serino = 0x0;
				else if (altitudeBak == 0xfffffffe)
					altitude_serino = -1;
				break;
		}


		if (accpad == 0.0f) {
				accpad_serino = 0x0;
		} else if (accpad > 0.0f && accpad <= 10.0f) {
				accpad_serino = 0x1;
		} else if (accpad > 10.0f && accpad <= 20.0f) {
				accpad_serino = 0x2;
		} else if (accpad > 20.0f && accpad <= 30.0f) {
				accpad_serino = 0x3;
		} else if (accpad > 30.0f && accpad <= 40.0f) {
				accpad_serino = 0x4;
		} else if (accpad > 40.0f && accpad <= 50.0f) {
				accpad_serino = 0x5;
		} else if (accpad > 50.0f && accpad <= 60.0f) {
			accpad_serino = 0x6;
		} else if (accpad > 60.0f && accpad <= 70.0f) {
			accpad_serino = 0x7;
		} else if (accpad > 70.0f && accpad <= 80.0f) {
			accpad_serino = 0x8;
		} else if (accpad > 80.0f && accpad <= 90.0f) {
			accpad_serino = 0x9;
		} else if (accpad > 90.0f && accpad <= 100.0f) {
			accpad_serino = 0xA;
		} else {
			// 如果accpad超出范围，默认赋值0x0
			accpad_serino = 0x0;
		}      

        // switch (accpad)
		// {
		// 	case 0:
		// 		accpad_serino = 0x0;
		// 		break;
		// 	case 1 ... 10:
		// 		accpad_serino = 0x1;
		// 		break;
		// 	case 11 ... 20:
		// 		accpad_serino = 0x2;
		// 		break;
		// 	case 21 ... 30:
		// 		accpad_serino = 0x3;
		// 		break;
		// 	case 31 ... 40:
		// 		accpad_serino = 0x4;
		// 		break;
        //     case 41 ... 50:
		// 		accpad_serino = 0x5;
		// 		break;
		// 	case 51 ... 60:
		// 		accpad_serino = 0x6;
		// 		break;
		// 	case 61 ... 70:
		// 		accpad_serino = 0x7;
		// 		break;
		// 	case 71 ... 80:
		// 		accpad_serino = 0x8;
		// 		break;
		// 	case 81 ... 90:
		// 		accpad_serino = 0x9;
		// 		break;
		// 	case 91 ... 100:
		// 		accpad_serino = 0xa;
		// 		break;


		// 	default:
		// 		if(accpad > 100)
		// 			accpad_serino = 0x0;
		// 		break;
		// }

		aver_mile = (float)(cur_speed+last_speed)/3.6/2.0;
		
		if (gear != 0xfffffffe)	
        {      
    		ft_bigdata_info.distrib_info.gear_speed[gear][motor_speed_serino].sec++;	
    		distrib_mile.gear_speed_mile[gear][motor_speed_serino] += aver_mile;
    		ft_bigdata_info.distrib_info.gear_speed[gear][motor_speed_serino].mile = distrib_mile.gear_speed_mile[gear][motor_speed_serino];
        }
        
		for (i = 0;i < 9;i++)
			for (j = 0;j <18;j++)
			{
				ft_bigdata_info.distrib_info.gear_speed[i][j].tag1 = i;
				ft_bigdata_info.distrib_info.gear_speed[i][j].tag2 = j;
			}



        if (gear != 0xfffffffe)
        {
            log_i(LOG_FOTON, " aver_mile = %f,distrib_mile.gear_speed_mile[gear][motor_speed_serino] = %f,ft_bigdata_info.distrib_info.gear_speed[gear][motor_speed_serino].mile = %d",\
		        aver_mile, distrib_mile.gear_speed_mile[gear][motor_speed_serino],ft_bigdata_info.distrib_info.gear_speed[gear][motor_speed_serino].mile);
    		ft_bigdata_info.distrib_info.gear_troque[gear][torque_serino].sec++;
    		distrib_mile.gear_troque_mile[gear][torque_serino] += aver_mile;
    		ft_bigdata_info.distrib_info.gear_troque[gear][torque_serino].mile = distrib_mile.gear_troque_mile[gear][torque_serino];
        }
        else
        {
            log_i(LOG_FOTON,"gear is 0xfffffffe");
        }

		for (i = 0;i < 9;i++)
			for (j = 0;j <20;j++)
				{
					ft_bigdata_info.distrib_info.gear_troque[i][j].tag1 = i;
					ft_bigdata_info.distrib_info.gear_troque[i][j].tag2 = j;
				}
    
        if ((torque>=5)||(torque<=-5)||(motor_speed>=20)||(motor_speed<=-20))
		    ft_bigdata_info.distrib_info.speed_troque[motor_speed_serino][sppeed_torque_serino].sec++;
		
		for (i = 0;i < 18;i++)
			for (j = 0;j <20;j++)
				{
					ft_bigdata_info.distrib_info.speed_troque[i][j].tag1 = i;
					ft_bigdata_info.distrib_info.speed_troque[i][j].tag2 = j;
				}
            
        if ((motor_power>=1)||(motor_speed>=20)||(motor_speed<=-20))
		    ft_bigdata_info.distrib_info.speed_power[motor_speed_serino][motor_power_serino].sec++;
			
		for (i = 0;i < 18;i++)
			for (j = 0;j <14;j++)
				{
					ft_bigdata_info.distrib_info.speed_power[i][j].tag1 = i;
					ft_bigdata_info.distrib_info.speed_power[i][j].tag2 = j;
				}
            
        if(speed_serino >=0)
		    ft_bigdata_info.distrib_info.speed_instant_power[speed_serino][instant_power_serino].sec++;
			
		for (i = 0;i < 13;i++)
			for (j = 0;j <17;j++)
				{
					ft_bigdata_info.distrib_info.speed_instant_power[i][j].tag1 = i;
					ft_bigdata_info.distrib_info.speed_instant_power[i][j].tag2 = j;
				}

        if(speed_serino_2 >=0)
        {
    		distrib_mile.speed_mile[speed_serino_2] += aver_mile;
    		ft_bigdata_info.distrib_info.speed[speed_serino_2].mile = distrib_mile.speed_mile[speed_serino_2];
    		ft_bigdata_info.distrib_info.speed[speed_serino_2].sec++;
        }
        
		for (i = 0;i < 14;i++)
			ft_bigdata_info.distrib_info.speed[i].tag1 = i;
        
		if ((cur_speed)||(accpad))
		{
			distrib_mile.accpad_mile[accpad_serino] += aver_mile;
			ft_bigdata_info.distrib_info.accpad[accpad_serino].mile = distrib_mile.accpad_mile[accpad_serino];
			ft_bigdata_info.distrib_info.accpad[accpad_serino].sec++;
		}
		for (i = 0;i < 11;i++)
			ft_bigdata_info.distrib_info.accpad[i].tag1 = i;

		if (gear != 0xfffffffe)
        {      
    		distrib_mile.gear_mile[gear] += aver_mile;
    		ft_bigdata_info.distrib_info.gear[gear].mile = distrib_mile.gear_mile[gear];
    		ft_bigdata_info.distrib_info.gear[gear].sec++;
        }
          
		for (i = 0;i < 9;i++)
		{
		    ft_bigdata_info.distrib_info.gear[i].tag1 = i;
        }

		if (altitude_serino >=0)
		{
			distrib_mile.altitudebak_mile[altitude_serino] += aver_mile;
			ft_bigdata_info.distrib_info.altitudebak[altitude_serino].mile = distrib_mile.altitudebak_mile[altitude_serino];
			ft_bigdata_info.distrib_info.altitudebak[altitude_serino].sec++;
			for (i = 0;i < 9;i++)
				ft_bigdata_info.distrib_info.altitudebak[i].tag1 = i;
		}

		log_i(LOG_FOTON, " motor_speed = %d,cur_speed = %d,torque =%d,motor_power = %d,instant_power = %d,gear = %u,altitudeBak = %d",motor_speed, cur_speed,torque,motor_power,instant_power,gear,altitudeBak);				
	
		
		log_i(LOG_FOTON, " cur_speed = %d,last_speed = %d,motor_speed = %d,motor_speed_serino = %d",cur_speed, last_speed,motor_speed,motor_speed_serino);				

        if (gear != 0xfffffffe)
        {
    		log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.gear_speed[%d][%d].sec = %d, mile = %d",gear,motor_speed_serino,ft_bigdata_info.distrib_info.gear_speed[gear][motor_speed_serino].sec,  \
    						 ft_bigdata_info.distrib_info.gear_speed[gear][motor_speed_serino].mile);

    		log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.gear_troque[%d][%d].sec = %d, mile = %d",gear,torque_serino,ft_bigdata_info.distrib_info.gear_troque[gear][torque_serino].sec,	\
    						 ft_bigdata_info.distrib_info.gear_troque[gear][torque_serino].mile);
         }

		log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.speed_troque[%d][%d] = %d",motor_speed_serino,torque_serino, ft_bigdata_info.distrib_info.speed_troque[motor_speed_serino][torque_serino].sec);

		log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.speed_power[%d][%d] = %d",motor_speed_serino,motor_power_serino, ft_bigdata_info.distrib_info.speed_power[motor_speed_serino][motor_power_serino].sec);


        if(speed_serino >=0)
        {
    		log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.speed_instant_power[%d][%d] = %d",speed_serino,instant_power_serino, ft_bigdata_info.distrib_info.speed_instant_power[speed_serino][instant_power_serino].sec);
        }

		if(speed_serino_2 >=0)
		{
			log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.speed[%d].sec = %d, mile = %d",speed_serino_2,ft_bigdata_info.distrib_info.speed[speed_serino_2].sec,  \
    								 ft_bigdata_info.distrib_info.speed[speed_serino_2].mile);
        }
        
		log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.accpad[%d].sec = %d, mile = %d",accpad_serino,ft_bigdata_info.distrib_info.accpad[accpad_serino].sec,  \
										 ft_bigdata_info.distrib_info.accpad[accpad_serino].mile);
        if (gear != 0xfffffffe)
        {
    		log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.gear[%d].sec = %d, mile = %d",gear,ft_bigdata_info.distrib_info.gear[gear].sec,  \
    										 ft_bigdata_info.distrib_info.gear[gear].mile);
        }
		if (altitude_serino >=0)
			log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.altitudebak[%d].sec = %d, mile = %d,altitude = %d",altitude_serino,ft_bigdata_info.distrib_info.altitudebak[altitude_serino].sec,	\
												 ft_bigdata_info.distrib_info.altitudebak[altitude_serino].mile,altitudeBak);

		last_speed = cur_speed;



		
		if (flash_aver_amb_temp != 0xfffe)
		{
			if (ft_inf->motor[0].info[FT_MINF_POWER])
			{
				tmp = dbc_get_signal_rawval(ft_inf->motor[0].info[FT_MINF_POWER]);
				
				if ((tmp != 0xfffe)&&(tmp != 0xffff))
					temperup[temper_up_id[0].id++].motor_output_power = dbc_get_signal_curr_value(ft_inf->motor[0].info[FT_MINF_POWER]);
			}
			log_i(LOG_FOTON, "temperup[%d].motor_output_power = %f,value = %f,flash_aver_amb_temp = %d",(temper_up_id[0].id -1),temperup[temper_up_id[0].id -1].motor_output_power,dbc_get_signal_curr_value(ft_inf->motor[0].info[FT_MINF_POWER]),flash_aver_amb_temp);


			if (ft_inf->motor[0].info[FT_MINF_MCUTMP])
			{
				tmp = dbc_get_signal_rawval(ft_inf->motor[0].info[FT_MINF_MCUTMP]);
				
				if ((tmp != 0xfe)&&(tmp != 0xff))
					temperup[temper_up_id[1].id++].motor_ctrl_temper = ((dbc_get_signal_curr_value(ft_inf->motor[0].info[FT_MINF_MCUTMP]) + 40 - flash_aver_amb_temp) >0) ? \
					  ( dbc_get_signal_curr_value(ft_inf->motor[0].info[FT_MINF_MCUTMP]) + 40 - flash_aver_amb_temp) : 0;
				
					  log_i(LOG_FOTON, "temperup[%d].motor_ctrl_temper = %d,value = %f,flash_aver_amb_temp = %d",(temper_up_id[1].id -1),temperup[temper_up_id[1].id-1].motor_ctrl_temper,dbc_get_signal_curr_value(ft_inf->motor[0].info[FT_MINF_MCUTMP]),flash_aver_amb_temp);

			}
		}

		
		
		if (temper_up_id[0].id == 4)
		{									 
			temper_up_id[0].id = 0;
			temper_up_id[0].temper_up_start_calc_flag = 1;    
		}

		if(temper_up_id[1].id == 8)
		{									
			temper_up_id[1].id = 0;
			temper_up_id[1].temper_up_start_calc_flag = 1;	  
		}

		
	    if (temper_up_id[0].temper_up_start_calc_flag == 1)    
 	    {
 		   float sum_motor_output_power = 0,aver_motor_output_power_tmp = 0;
 		   
 		   for (i = 0;i <4; i++)
 			{
 				sum_motor_output_power += temperup[i].motor_output_power;
		   
		   		log_i(LOG_FOTON, "sbsbsbsbsb222222222   temperup[%d].motor_output_power = %f",i,temperup[i].motor_output_power);
 		   	}
 
 		   aver_motor_output_power_tmp = sum_motor_output_power/4;
 		   aver_motor_output_power = (aver_motor_output_power_tmp > aver_motor_output_power) ? aver_motor_output_power_tmp : aver_motor_output_power;
 		   ft_bigdata_info.distrib_info.motor_power_ctrltemper.power = (aver_motor_output_power +1000)/0.5; 	   
 		   
 		   log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.motor_power_ctrltemper.power = %d",ft_bigdata_info.distrib_info.motor_power_ctrltemper.power);
 	    }
	    else
	    {
		   ft_bigdata_info.distrib_info.motor_power_ctrltemper.power = 0xfffe;	
	    }

	   
	    if (temper_up_id[1].temper_up_start_calc_flag == 1) 
	    {
		   uint32_t sum_motor_ctrl_temper = 0,aver_motor_ctrl_temper_tmp = 0;
		   
		   for (i = 0;i <8; i++)
		   	{
			   sum_motor_ctrl_temper += temperup[i].motor_ctrl_temper;
			   log_i(LOG_FOTON, "temperup[%d].motor_ctrl_temper = %d sum_motor_ctrl_temper(%d)",i,temperup[i].motor_ctrl_temper,sum_motor_ctrl_temper);
		   	}
		   
		   aver_motor_ctrl_temper_tmp = sum_motor_ctrl_temper/8;
		   aver_motor_ctrltemper = (aver_motor_ctrl_temper_tmp > aver_motor_ctrltemper) ? aver_motor_ctrl_temper_tmp : aver_motor_ctrltemper;
		   log_i(LOG_FOTON, "aver_motor_ctrltemper(%d)",aver_motor_ctrltemper);			   
		   ft_bigdata_info.distrib_info.motor_power_ctrltemper.temper = aver_motor_ctrltemper +40;			   
		   
		   log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.motor_power_ctrltemper.temper = %d,sum_motor_ctrl_temper = %d",ft_bigdata_info.distrib_info.motor_power_ctrltemper.temper,sum_motor_ctrl_temper);

	    }
	    else
		   ft_bigdata_info.distrib_info.motor_power_ctrltemper.temper = 0xfe;



		if ((temper_up_cnt == 10)||(temper_up_cnt == 0))
		{	
			
			if (flash_aver_amb_temp != 0xfffe)	
			{

				if (ft_inf->motor[0].info[FT_MINF_POWER])
				{
					tmp = dbc_get_signal_rawval(ft_inf->motor[0].info[FT_MINF_POWER]);
					
					if ((tmp != 0xfffe)&&(tmp != 0xffff))
						temperup[temper_up_id[2].id++].motor_output_power_2 = dbc_get_signal_curr_value(ft_inf->motor[0].info[FT_MINF_POWER]);
						//log_i(LOG_FOTON, "temperup[%d].motor_output_power_2 = %f",temper_up_id[2].id-1,temperup[temper_up_id[2].id-1].motor_output_power_2);
			
				}				


				if (ft_inf->motor[0].info[FT_MINF_MOTTMP])
                {
                    tmp = dbc_get_signal_rawval(ft_inf->motor[0].info[FT_MINF_MOTTMP]);

                     if ((tmp != 0xfe)&&(tmp != 0xff))
                        temperup[temper_up_id[3].id++].motor_temper = (dbc_get_signal_curr_value(ft_inf->motor[0].info[FT_MINF_MOTTMP]) + 40 - flash_aver_amb_temp) >0 ? \
                                                          ( dbc_get_signal_curr_value(ft_inf->motor[0].info[FT_MINF_MOTTMP]) + 40 - flash_aver_amb_temp) : 0;                     
					log_i(LOG_FOTON, "caonima33333   temperup[%d].motor_temper = %d",temper_up_id[3].id-1,temperup[temper_up_id[3].id-1].motor_temper);
			
				}

                
                if (ft_inf->motor[0].info[FT_MINF_TORQUE])
                {
                    tmp = dbc_get_signal_rawval(ft_inf->motor[0].info[FT_MINF_TORQUE]);
                    
                    if ((tmp != 0xfffe)&&(tmp != 0xffff))
                        temperup[temper_up_id[4].id++].motor_torque = dbc_get_signal_curr_value(ft_inf->motor[0].info[FT_MINF_TORQUE]);
                }
                
			#if 0
                if ((ft_inf->vehi.info[FT_VINF_VOLTAGE])&&(ft_inf->vehi.info[FT_VINF_CURRENT]))
                {
                    int64_t tmp2 = 0;
                    tmp = dbc_get_signal_rawval(ft_inf->vehi.info[FT_VINF_VOLTAGE]);
                    tmp2 = dbc_get_signal_rawval(ft_inf->vehi.info[FT_VINF_CURRENT]);
                    
                    if ((tmp != 0xfe)&&(tmp != 0xff)&&(tmp2 != 0xfe)&&(tmp2 != 0xff))
                        temperup[temper_up_id[5].id++].batt_power =  dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_VOLTAGE])  * \
                                                                 dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CURRENT]);  
                }

                                          
                if (ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP])
                {
                    tmp = dbc_get_signal_rawval(ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP]);                
                 
                    if ((tmp != 0xfe)&&(tmp != 0xff))
                    {
                        temperup[temper_up_id[6].id++].single_cell_temper = (dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP]) + 40 - flash_aver_amb_temp) >0 ?\
                                                                 (dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SING_CELL_AVER_TMP]) + 40 - flash_aver_amb_temp) : 0;
                    }
                }
           #endif     

                if ((ft_inf->vehi.info[FT_VINF_DCDC_CUR])&&(ft_inf->vehi.info[FT_VINF_DCDC_VOL]))
                {
                    int64_t tmp2 = 0;
                    tmp = dbc_get_signal_rawval(ft_inf->vehi.info[FT_VINF_DCDC_CUR]);
                    tmp2 = dbc_get_signal_rawval(ft_inf->vehi.info[FT_VINF_DCDC_VOL]);
                    
                    if ((tmp != 0xffe)&&(tmp != 0xfff)&&(tmp2 != 0xfe)&&(tmp2 != 0xff))
                        temperup[temper_up_id[7].id++].dcdc_power =  dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_DCDC_VOL])  * \
                                                                 dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_DCDC_CUR]);  
                }

                if (ft_inf->vehi.info[FT_VINF_DCDCTMP] )
                {
                    tmp = dbc_get_signal_rawval(ft_inf->vehi.info[FT_VINF_DCDCTMP]);

                    if ((tmp != 0xfe)&&(tmp != 0xff))
                       temperup[temper_up_id[8].id++].dcdc_temper = (dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_DCDCTMP]) + 40 - flash_aver_amb_temp) >0 ?\
                                  (dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_DCDCTMP]) + 40 - flash_aver_amb_temp) : 0;
                 }

				
			 /*   
			    log_i(LOG_FOTON, "AAAAA  temperup[id].motor_ctrl_temper = %d,temperup[id].motor_temper = %d,temperup[id].motor_output_power = %f,temperup[id].motor_torque = %f,temperup[id].batt_power = %f,temperup[id].single_cell_temper = %d,temperup[id].dcdc_power = %f,temperup[id].dcdc_temper = %d",\
					,temperup[id].motor_ctrl_temper,temperup[id].motor_temper,temperup[id].motor_output_power,temperup[id].motor_torque,temperup[id].batt_power,temperup[id].single_cell_temper,temperup[id].dcdc_power,temperup[id].dcdc_temper);		
             */
			
			}

            for (i = 2;i < 9; i++)
            {
                if (temper_up_id[i].id == 8)
                {        		                    
                    temper_up_id[i].id = 0;
                    temper_up_id[i].temper_up_start_calc_flag = 1;    
                }
            }

		   if (temper_up_id[2].temper_up_start_calc_flag == 1)    
		   {
			  float sum_motor_output_power = 0,aver_motor_output_power_tmp = 0;
			  
			  for (i = 0;i <8; i++)
				{
					sum_motor_output_power += temperup[i].motor_output_power_2;
					log_i(LOG_FOTON, "sbsbsbsbsb2222222222   temperup[%d].motor_output_power_2 = %f",i,temperup[i].motor_output_power_2);
			  	}
			  aver_motor_output_power_tmp = sum_motor_output_power/8;
			  aver_motor_output_power_2 = (aver_motor_output_power_tmp > aver_motor_output_power_2) ? aver_motor_output_power_tmp : aver_motor_output_power_2;
			  ft_bigdata_info.distrib_info.motor_power_temper.power = (aver_motor_output_power_2+1000)/0.5;	  
			  
			  log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.motor_power_temper.power = %d,aver_motor_output_power_2 = %f",ft_bigdata_info.distrib_info.motor_power_temper.power,aver_motor_output_power_2);
		   }
		   else
		   {
			  ft_bigdata_info.distrib_info.motor_power_temper.power = 0xfffe;  
		   }

			
			
			if (temper_up_id[3].temper_up_start_calc_flag == 1) 
		    {
			  uint32_t sum_motor_temper = 0,aver_motor_temper_tmp = 0;
			  
			  for (i = 0;i <8; i++)
			  	{
				  sum_motor_temper += temperup[i].motor_temper;
				  log_i(LOG_FOTON, "sbsbsbsbsb333333   temperup[%d].motor_temper = %d",i,temperup[i].motor_temper);
		
			  	}
			  
			  aver_motor_temper_tmp = sum_motor_temper/8;
			  aver_motor_temper = (aver_motor_temper_tmp > aver_motor_temper) ? aver_motor_temper_tmp : aver_motor_temper;
						   
			  ft_bigdata_info.distrib_info.motor_power_temper.temper = aver_motor_temper+40;
			  ft_bigdata_info.distrib_info.motor_torque_temper.temper = aver_motor_temper+40;
			  
			  log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.motor_power_temper.temper = %d,ft_bigdata_info.distrib_info.motor_torque_temper.temper = %d",ft_bigdata_info.distrib_info.motor_power_temper.temper,ft_bigdata_info.distrib_info.motor_torque_temper.temper);
	
		    }
		    else
		    {
			  ft_bigdata_info.distrib_info.motor_power_temper.temper = 0xfe;
			  ft_bigdata_info.distrib_info.motor_torque_temper.temper = 0xfe;
		    }



            if (temper_up_id[4].temper_up_start_calc_flag == 1)	
            {
                float sum_motor_torque = 0,aver_motor_torque_tmp = 0;
                
                for (i = 0;i <8; i++)
                    sum_motor_torque += temperup[i].motor_torque;
                
                aver_motor_torque_tmp = sum_motor_torque/8;
                aver_motor_torque = (aver_motor_torque_tmp > aver_motor_torque) ? aver_motor_torque_tmp : aver_motor_torque;
			 
                ft_bigdata_info.distrib_info.motor_torque_temper.torque = aver_motor_torque+5000;	
                
				log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.motor_torque_temper.torque = %d",ft_bigdata_info.distrib_info.motor_torque_temper.torque);
            }
            else
                ft_bigdata_info.distrib_info.motor_torque_temper.torque = 0xfffe;
			
#if 0       
            if (temper_up_id[5].temper_up_start_calc_flag == 1)	
            {
                float sum_batt_power = 0,aver_batt_power_tmp = 0;
                
                for (i = 0;i <8; i++)
                    sum_batt_power += temperup[i].batt_power;
                
                aver_batt_power_tmp = sum_batt_power/8;
                aver_batt_power = (aver_batt_power_tmp > aver_batt_power) ? aver_batt_power_tmp : aver_batt_power;
                
                ft_bigdata_info.distrib_info.batt_power_temper.power = aver_batt_power/100;	
                
				log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.batt_power_temper.power = %d",ft_bigdata_info.distrib_info.batt_power_temper.power);
            }
            else
                ft_bigdata_info.distrib_info.batt_power_temper.power = 0xfffe;

            if (temper_up_id[6].temper_up_start_calc_flag == 1)	
            {
                uint32_t sum_cell_temper = 0,aver_cell_temper_tmp = 0;
                
                for (i = 0;i <8; i++)
                    sum_cell_temper += temperup[i].single_cell_temper;
                
                aver_cell_temper_tmp = sum_cell_temper/8;
                aver_cell_temper = (aver_cell_temper_tmp > aver_cell_temper) ? aver_cell_temper_tmp : aver_cell_temper;
                
                ft_bigdata_info.distrib_info.batt_power_temper.temper = aver_cell_temper+40;
                
				log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.batt_power_temper.temper = %d",ft_bigdata_info.distrib_info.batt_power_temper.temper);

            }
            else
                ft_bigdata_info.distrib_info.batt_power_temper.temper = 0xfe;
#endif
			

            if (temper_up_id[7].temper_up_start_calc_flag == 1)	
            {
                uint32_t sum_dcdc_temper = 0,aver_dcdc_temper_tmp = 0;
                
                for (i = 0;i <8; i++)
                    sum_dcdc_temper += temperup[i].dcdc_temper;
                
                aver_dcdc_temper_tmp = sum_dcdc_temper/8;
                aver_dcdc_temper = (aver_dcdc_temper_tmp > aver_dcdc_temper) ? aver_dcdc_temper_tmp : aver_dcdc_temper;
                
                ft_bigdata_info.distrib_info.dcdc_power_temper.temper = aver_dcdc_temper+40;
                
				log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.dcdc_power_temper.temper = %d",ft_bigdata_info.distrib_info.dcdc_power_temper.temper);

            }
            else
                ft_bigdata_info.distrib_info.dcdc_power_temper.temper = 0xfe;

            if (temper_up_id[8].temper_up_start_calc_flag == 1)	
            {
                float sum_dcdc_power = 0,aver_dcdc_power_tmp = 0;
                
                for (i = 0;i <8; i++)
                    sum_dcdc_power += temperup[i].dcdc_power;
                
                aver_dcdc_power_tmp = sum_dcdc_power/8;
                aver_dcdc_power = (aver_dcdc_power_tmp > aver_dcdc_power) ? aver_dcdc_power_tmp : aver_dcdc_power;
                
                ft_bigdata_info.distrib_info.dcdc_power_temper.power =  aver_dcdc_power;
                
				log_i(LOG_FOTON, "ft_bigdata_info.distrib_info.dcdc_power_temper.power = %d",ft_bigdata_info.distrib_info.dcdc_power_temper.power);

            }
            else
                ft_bigdata_info.distrib_info.dcdc_power_temper.power = 0xfffe;
            			
			temper_up_cnt = 0;
		}
		
		temper_up_cnt++;
		
	    if ((tm_get_time() - triptime)>(1000*tripintv - 100))
		{
			RTCTIME timep;
			uint32_t uptimep = 0;
			BIGDATA_TIME trip_halfhour_time;
			uint32_t coldhalfmile= 0;
			uint32_t heathalfmile= 0;
			uint32_t flash_aver_amb_temp = 0;
			uint32_t flash_aver_amb_temp_time = 0;
			struct timeval  nowtime;
			gettimeofday(&nowtime, NULL);

            triptimecnt++;

            if (triptimecnt > 1)
            {

    			uptimep = ft_inf->vehi.info[FT_VINF_READY] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_READY]) : 0;
    	
    			can_get_time(uptimep, &timep);	
    			bigdata_get_time(&trip_halfhour_time,timep);
    			
    			memset(bdctriptourno,0,3);
    			
    			if (crossdaytripflag != 1)
    			{
    				bdctriptourno[0] = trip_halfhour_time.year;
    				bdctriptourno[1] = trip_halfhour_time.mon;
    				bdctriptourno[2] = trip_halfhour_time.mday;
    				triptourno = tourno;
    			}
    			else
    			{
    				bdctriptourno[0] = timecrossdaytrip.tm_year +1900 -2000;
    				bdctriptourno[1] = timecrossdaytrip.tm_mon +1;
    				bdctriptourno[2] = timecrossdaytrip.tm_mday;
    				triptourno = tourno;	
    			}

    		
    			bigdata_get_time(&ft_bigdata_info.hundred_km_energy_info.end_time,timep);

    			log_i(LOG_FOTON, "Trip after half an hour at %d-%d-%d,%d:%d:%d",ft_bigdata_info.hundred_km_energy_info.end_time.year,ft_bigdata_info.hundred_km_energy_info.end_time.mon,ft_bigdata_info.hundred_km_energy_info.end_time.mday,\
    						ft_bigdata_info.hundred_km_energy_info.end_time.hour,ft_bigdata_info.hundred_km_energy_info.end_time.min,ft_bigdata_info.hundred_km_energy_info.end_time.sec);
    		
                ft_bigdata_info.hundred_km_energy_info.term_mile = accoff_berfore_term_mile;
                ft_bigdata_info.hundred_km_energy_info.term_remain_energy = accoff_berfore_term_remain_energy;
           
    			ft_bigdata_info.hundred_km_energy_info.hundred_km_energy = ((int)(ft_bigdata_info.hundred_km_energy_info.term_mile-ft_bigdata_info.hundred_km_energy_info.init_mile)>0 ) ? \
    				     ((float)(abs((int)((sum_energy)/36000)))*100.0/(float)(ft_bigdata_info.hundred_km_energy_info.term_mile-ft_bigdata_info.hundred_km_energy_info.init_mile)) : 0xfffe;	  
    			           		
    			log_i(LOG_FOTON,"energy consum:%f,consum/100km:%d",sum_energy,ft_bigdata_info.hundred_km_energy_info.hundred_km_energy);
    			if (temper ==1)
    			{
                    if(odo_cartype == 1)
                        coldhalfmile = ft_inf->vehi.info[FT_VINF_ODO] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO])*10 :0xfffe) : 0xfffe;
						//ft_inf->vehi.info[FT_VINF_ODO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO]) * 10 : 0xfffffffe;
                    // else if(odo_cartype == 2)
                    //     coldhalfmile = ft_inf->vehi.info[FT_VINF_ODO_TWO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_TWO]) * 10 : 0xfffffffe;
                    // else
                    //     coldhalfmile = ft_inf->vehi.info[FT_VINF_ODO_THREE] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_THREE]) * 10 : 0xfffffffe;
                    
                    if (coldcnt < no_report_data_time)
                    {
						ft_bigdata_info.hundred_km_energy_info.cold_time = coldtime - coldcnt;	
                        log_i(LOG_FOTON, "Colding  half now  ,but less than 5 min !!! coldendmile = %d,coldendenergy = %d,coldmile = %d",coldendmile, coldendenergy,coldmile);    
                                        
                    }
                    else
                    {
						if( !ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) )
						{
                        coldmile += (coldhalfmile - coldstartmile);
						}
						else
						{
							coldmile = 0xFFFE;
						}
                        coldenergy += sum_coldenergy;
						ft_bigdata_info.hundred_km_energy_info.cold_time = coldtime;	
                        log_i(LOG_FOTON, "Colding  half now !!! coldendmile = %d,coldendenergy = %d,coldmile = %d,coldenergy = %d",coldendmile, coldendenergy,coldmile,coldenergy);  
                    }

    				ft_bigdata_info.hundred_km_energy_info.cold_energy = (coldenergy!=0) ? abs((int)(coldenergy/36000)): 0xfffe;
    				//ft_bigdata_info.hundred_km_energy_info.cold_energy = abs((int)(coldenergy/36000));
    				ft_bigdata_info.hundred_km_energy_info.cold_mile = (coldmile!=0) ? coldmile: 0xfffe;		
    				ft_bigdata_info.hundred_km_energy_info.cold_hundred_km_energy = ((coldmile!= 0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.cold_energy != 0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.cold_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.cold_mile : 0xfffe;

    				ft_bigdata_info.hundred_km_energy_info.heat_time = heattime;
    				ft_bigdata_info.hundred_km_energy_info.heat_energy = (heatenergy!=0) ? abs((int)(heatenergy/36000)): 0xfffe;
    				ft_bigdata_info.hundred_km_energy_info.heat_mile = (heatmile!=0) ? heatmile: 0xfffe;
    				ft_bigdata_info.hundred_km_energy_info.heat_hundred_km_energy = ((heatmile!= 0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.heat_energy!=0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.heat_energy*100.0/(float)heatmile : 0xfffe;
    			}
    			else if (temper == 2)
    			{
                    if(odo_cartype == 1)
                        heathalfmile = ft_inf->vehi.info[FT_VINF_ODO] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO])*10 :0xfffe) : 0xfffe;
						//ft_inf->vehi.info[FT_VINF_ODO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO]) * 10 : 0xfffffffe;
                    // else if(odo_cartype == 2)
                    //     heathalfmile = ft_inf->vehi.info[FT_VINF_ODO_TWO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_TWO]) * 10 : 0xfffffffe;
                    // else
                    //     heathalfmile = ft_inf->vehi.info[FT_VINF_ODO_THREE] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_THREE]) * 10 : 0xfffffffe;
                    
  //  				heathalfenergy = ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BAT_REMAIN_ENERGY])*100 : 0xfffe;			
    		
                    if (heatcnt < no_report_data_time)
                    {
						ft_bigdata_info.hundred_km_energy_info.heat_time = heattime - heatcnt;	
                        log_i(LOG_FOTON, "Heat half now ,but less than 5 min !!! heatendmile = %d,heatendenergy = %d,heatmile = %d",heatendmile, heatendenergy,heatmile);    
                                        
                    }
                    else
                    {
						if( !ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) )
						{
                        heatmile += (heathalfmile - heatstartmile);
						}
						else
						{
							heatmile = 0xFFFE;
						}
                        heatenergy += sum_heatenergy;
						ft_bigdata_info.hundred_km_energy_info.heat_time = heattime;	
                        log_i(LOG_FOTON, "Heat half now !! heatendmile = %d,heatendenergy = %d,heatmile = %d",heatendmile, heatendenergy,heatmile);    
                    }
                    
    				ft_bigdata_info.hundred_km_energy_info.cold_time = coldtime;	
    				ft_bigdata_info.hundred_km_energy_info.cold_energy =  (coldenergy!=0) ? abs((int)(coldenergy/36000)): 0xfffe;
    				ft_bigdata_info.hundred_km_energy_info.cold_mile = (coldmile!=0) ? coldmile: 0xfffe;
    				ft_bigdata_info.hundred_km_energy_info.cold_hundred_km_energy = ((coldmile !=0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.cold_energy!=0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.cold_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.cold_mile : 0xfffe;

                 //   ft_bigdata_info.hundred_km_energy_info.heat_time = heattime;	
      				ft_bigdata_info.hundred_km_energy_info.heat_energy = (heatenergy!=0) ? abs((int)(heatenergy/36000)): 0xfffe; 
    				ft_bigdata_info.hundred_km_energy_info.heat_mile = (heatmile!=0) ? heatmile: 0xfffe;			    			
    				ft_bigdata_info.hundred_km_energy_info.heat_hundred_km_energy = ((heatmile !=0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.heat_energy != 0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.heat_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.heat_mile : 0xfffe;
    			}
    			else
    			{
    				ft_bigdata_info.hundred_km_energy_info.cold_time = coldtime;	
    				ft_bigdata_info.hundred_km_energy_info.cold_energy = (coldenergy>0) ? abs((int)(coldenergy/36000)): 0xfffe;
    				ft_bigdata_info.hundred_km_energy_info.cold_mile =  (coldmile!=0) ? coldmile: 0xfffe;
    				ft_bigdata_info.hundred_km_energy_info.cold_hundred_km_energy = ((coldmile !=0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.cold_energy != 0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.cold_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.cold_mile : 0xfffe;

    				
    				ft_bigdata_info.hundred_km_energy_info.heat_time = heattime;
    				ft_bigdata_info.hundred_km_energy_info.heat_energy = (heatenergy>0) ? abs((int)(heatenergy/36000)): 0xfffe;
    				ft_bigdata_info.hundred_km_energy_info.heat_mile = (heatmile!=0) ? heatmile: 0xfffe;
    				ft_bigdata_info.hundred_km_energy_info.heat_hundred_km_energy = ((heatmile !=0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.heat_energy != 0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.heat_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.heat_mile : 0xfffe;
    			}

    			ft_bigdata_info.hundred_km_energy_info.normal_time = (((float)(uptimep - tripstarttime)/1000.0 -heattime -coldtime)>0) ? ((float)(uptimep - tripstarttime)/1000.0 -heattime -coldtime) :0x0;
    			ft_bigdata_info.hundred_km_energy_info.normal_energy = ((abs((int)(sum_energy)) > abs((int)(coldenergy + heatenergy )))&&(ft_bigdata_info.hundred_km_energy_info.cold_energy != 0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.heat_energy != 0xfffe))? (abs((int)((sum_energy - coldenergy - heatenergy )/36000))) : 0xfffe;
    			ft_bigdata_info.hundred_km_energy_info.normal_mile = (((int)(ft_bigdata_info.hundred_km_energy_info.term_mile - ft_bigdata_info.hundred_km_energy_info.init_mile \
    							 - ft_bigdata_info.hundred_km_energy_info.heat_mile -ft_bigdata_info.hundred_km_energy_info.cold_mile)>=0)&&(ft_bigdata_info.hundred_km_energy_info.cold_mile != 0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.heat_mile!=0xfffe)) ? (ft_bigdata_info.hundred_km_energy_info.term_mile - ft_bigdata_info.hundred_km_energy_info.init_mile \
    							 - ft_bigdata_info.hundred_km_energy_info.heat_mile -ft_bigdata_info.hundred_km_energy_info.cold_mile) : 0xfffe;
    			ft_bigdata_info.hundred_km_energy_info.normal_hundred_km_energy = ((ft_bigdata_info.hundred_km_energy_info.normal_mile != 0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.normal_energy != 0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.normal_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.normal_mile : 0xfffe;

    			
    
               len = sizeof(uint32_t);
          	   cfg_get_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME, &flash_aver_amb_temp_time, &len);
               if ((nowtime.tv_sec - flash_aver_amb_temp_time) > (7*24*3600))
          			 ft_bigdata_info.hundred_km_energy_info.aver_amb_temp = 0xfe;
      		   else
      		   {
      			   cfg_get_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER, &flash_aver_amb_temp, &len);
      			   ft_bigdata_info.hundred_km_energy_info.aver_amb_temp = flash_aver_amb_temp;
                   cfg_set_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME, &nowtime.tv_sec, sizeof(uint32_t));
      		   }


			   ft_bigdata_info.distrib_info.batt_power_temper.power = tripintv ? abs((int)(sum_energy/(tripintv*100))) : 0xfffe;
			   
			   
			   if ((cell_temper_end != 0xfffffffe)&&(cell_temper_start != 0xfffffffe))
					ft_bigdata_info.distrib_info.batt_power_temper.temper = ((cell_temper_end - cell_temper_start +40) >0) ? (cell_temper_end - cell_temper_start +40) : 0x0;
			   else
					ft_bigdata_info.distrib_info.batt_power_temper.temper = 0xfe;
				   

    		  log_i(LOG_FOTON, "Trip half now bdctriptourno = %d-%d-%d-%d\ntourserino = %d\nterm_remain_energy = %d\nterm_mile = %d\nhundred_km_energy = %d\ncold_time = %d\ncold_energy = %d\ncold_mile = %d\ncold_hundred_km_energy = %d\nheat_time = %d\nheat_energy = %d\nheat_mile = %d\nheat_hundred_km_energy = %d\n\
    normal_time = %d\nnormal_energy = %d\nnormal_mile = %d\nnormal_hundred_km_energy = %d\nft_bigdata_info.hundred_km_energy_info.aver_amb_temp = %d",bdctriptourno[0],bdctriptourno[1],bdctriptourno[2],triptourno,tourserino,ft_bigdata_info.hundred_km_energy_info.term_remain_energy,ft_bigdata_info.hundred_km_energy_info.term_mile,ft_bigdata_info.hundred_km_energy_info.hundred_km_energy, \
    				ft_bigdata_info.hundred_km_energy_info.cold_time,ft_bigdata_info.hundred_km_energy_info.cold_energy,ft_bigdata_info.hundred_km_energy_info.cold_mile,ft_bigdata_info.hundred_km_energy_info.cold_hundred_km_energy,ft_bigdata_info.hundred_km_energy_info.heat_time, \
    				ft_bigdata_info.hundred_km_energy_info.heat_energy,ft_bigdata_info.hundred_km_energy_info.heat_mile,ft_bigdata_info.hundred_km_energy_info.heat_hundred_km_energy,ft_bigdata_info.hundred_km_energy_info.normal_time,ft_bigdata_info.hundred_km_energy_info.normal_energy,\
    				ft_bigdata_info.hundred_km_energy_info.normal_mile,ft_bigdata_info.hundred_km_energy_info.normal_hundred_km_energy,ft_bigdata_info.hundred_km_energy_info.aver_amb_temp);
    									
                  
                bcd_to_str(strbdctriptournotmp,bdctriptourno,sizeof(bdctriptourno));
                ft_str_to_bcd(bdctriptournotmp, strbdctriptournotmp,6);
				log_i(LOG_FOTON,"uptimep(%d) tripstarttime(%d) no_report_data_time(%d) %d !!",uptimep,tripstarttime,no_report_data_time,(uptimep - tripstarttime)/1000.0  >= no_report_data_time);
                if ((uptimep - tripstarttime)/1000.0  >= no_report_data_time)  
                {
                    ft_bigdata_save_trip(&ft_bigdata_info.hundred_km_energy_info,uptimep,bdctriptournotmp,triptourno,tourserino);

        			//�ֲ������ϱ�    		
        			ft_bigdata_save_distrib(&ft_bigdata_info.distrib_info,uptimep,bdctriptournotmp,triptourno,tourserino);
                }
				
				if ((uptimep - tripstarttime)/1000.0  >= no_report_data_time*2)  
					ft_bigdata_save_dcdc_distrib(&ft_bigdata_info.distrib_info,uptimep,bdctriptournotmp,triptourno,tourserino);

				ft_bigdata_save_distrib_immediately(&ft_bigdata_info.distrib_info,uptimep,bdctriptournotmp,triptourno,tourserino);
    			
    			tourserino++;
               
            }
            
			triptime = tm_get_time();
		}

	}

	//�г̽���
	if ((sig_ready == 0)&&(tripflag== 1))
	{

		RTCTIME timep;
		uint32_t uptimep = 0;
		BIGDATA_TIME trip_end_time;	
		uint32_t coldtripendmile= 0;
		uint32_t heattripendmile= 0;
		uint32_t flash_aver_amb_temp = 0;
		uint32_t flash_aver_amb_temp_time = 0;
		uint32_t cfglen;
		struct timeval  nowtime;
		gettimeofday(&nowtime, NULL);

		uptimep = ft_inf->vehi.info[FT_VINF_READY] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_READY]) : 0;

		cfglen = sizeof(uint32_t);
		cfg_set_para(CFG_ITEM_FTBIGDATA_TRIP_ENDTIME, &nowtime.tv_sec, cfglen);

		can_get_time(uptimep, &timep);	
		bigdata_get_time(&trip_end_time,timep);

		BIGDATA_AMB_LOCK2();
		trip_amb_flag = 0;	
		BIGDATA_AMB_UNLOCK2();

		bigdata_get_time(&ft_bigdata_info.hundred_km_energy_info.end_time,timep);
		log_o(LOG_FOTON, "Trip end at %d-%d-%d,%d:%d:%d",ft_bigdata_info.hundred_km_energy_info.end_time.year,ft_bigdata_info.hundred_km_energy_info.end_time.mon,ft_bigdata_info.hundred_km_energy_info.end_time.mday,\
						ft_bigdata_info.hundred_km_energy_info.end_time.hour,ft_bigdata_info.hundred_km_energy_info.end_time.min,ft_bigdata_info.hundred_km_energy_info.end_time.sec);
		
        ft_bigdata_info.hundred_km_energy_info.term_mile = accoff_berfore_term_mile;
        ft_bigdata_info.hundred_km_energy_info.term_remain_energy = accoff_berfore_term_remain_energy;
        
        ft_bigdata_info.hundred_km_energy_info.hundred_km_energy = ((int)(ft_bigdata_info.hundred_km_energy_info.term_mile-ft_bigdata_info.hundred_km_energy_info.init_mile)>0 ) ? \
                             ((float)(abs((int)((sum_energy)/36000)))*100.0/(float)(ft_bigdata_info.hundred_km_energy_info.term_mile-ft_bigdata_info.hundred_km_energy_info.init_mile)) : 0xfffe;     
                                    
                     

                 
		 if (temper == 1)
         {
             if(odo_cartype == 1)
                 coldtripendmile =  ft_inf->vehi.info[FT_VINF_ODO] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO])*10 :0xfffe) : 0xfffe;
			//	 ft_inf->vehi.info[FT_VINF_ODO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO]) * 10 : 0xfffffffe;
            //  else if(odo_cartype == 2)
            //      coldtripendmile = ft_inf->vehi.info[FT_VINF_ODO_TWO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_TWO]) * 10 : 0xfffffffe;
            //  else
            //      coldtripendmile = ft_inf->vehi.info[FT_VINF_ODO_THREE] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_THREE]) * 10 : 0xfffffffe;
             
            if (coldcnt < no_report_data_time)
            {
          		ft_bigdata_info.hundred_km_energy_info.cold_time = coldtime - coldcnt;    
                log_i(LOG_FOTON, "Colding	tripend now !!! ,but less than 5 min !!! coldendmile = %d,coldmile = %d",coldendmile ,coldmile);    
                                
            }
            else
            {
				if(!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT))
				{
                coldmile += (coldtripendmile - coldstartmile);
				}
				else
				{
					coldmile = 0xFFFE;
				}
                coldenergy += sum_coldenergy;
				ft_bigdata_info.hundred_km_energy_info.cold_time = coldtime;
                log_i(LOG_FOTON, "Colding	tripend now !!! coldendmile = %d,coldendenergy = %f,coldmile = %d,coldenergy = %f",coldendmile, coldendenergy,coldmile,coldenergy);  
            }

          //  ft_bigdata_info.hundred_km_energy_info.cold_time = coldtime;    
            ft_bigdata_info.hundred_km_energy_info.cold_energy = (coldenergy!=0) ? abs((int)(coldenergy/36000)): 0xfffe;
            ft_bigdata_info.hundred_km_energy_info.cold_mile = (coldmile!=0) ? coldmile: 0xfffe;   
            ft_bigdata_info.hundred_km_energy_info.cold_hundred_km_energy = ((coldmile != 0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.cold_energy != 0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.cold_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.cold_mile : 0xfffe;

            ft_bigdata_info.hundred_km_energy_info.heat_time = heattime;
            ft_bigdata_info.hundred_km_energy_info.heat_energy =  (heatenergy!=0) ? abs((int)(heatenergy/36000)): 0xfffe;
            ft_bigdata_info.hundred_km_energy_info.heat_mile = (heatmile!=0) ? heatmile: 0xfffe;
            ft_bigdata_info.hundred_km_energy_info.heat_hundred_km_energy = ((heatmile != 0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.heat_energy!=0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.heat_energy*100.0/(float)heatmile : 0xfffe;
         }
		 else if (temper == 2)
         {
             if(odo_cartype == 1)
                 heattripendmile = ft_inf->vehi.info[FT_VINF_ODO] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO])*10 :0xfffe) : 0xfffe;
				// ft_inf->vehi.info[FT_VINF_ODO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO]) * 10 : 0xfffffffe;
            //   else if(odo_cartype == 2)
            //       heattripendmile = ft_inf->vehi.info[FT_VINF_ODO_TWO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_TWO]) * 10 : 0xfffffffe;
            //   else
            //       heattripendmile = ft_inf->vehi.info[FT_VINF_ODO_THREE] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_THREE]) * 10 : 0xfffffffe;
              
            if (heatcnt < no_report_data_time)
            {
            //    heattime -= heatcnt;
				ft_bigdata_info.hundred_km_energy_info.heat_time = heattime - heatcnt; 
                log_i(LOG_FOTON, "Heat half now ,but less than 5 min !!! heatendmile = %d,heatendenergy = %d,heatmile = %d",heatendmile, heatendenergy,heatmile);    
                                
            }
            else
            {
				if(!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT))
				{
                heatmile += (heattripendmile - heatstartmile);
				}
				{
					heatmile = 0xFFFE;
				}
                heatenergy += sum_heatenergy;
				ft_bigdata_info.hundred_km_energy_info.cold_time = coldtime;
                log_i(LOG_FOTON, "Heat half now !! heatendmile = %d,heatendenergy = %d,heatmile = %d",heatendmile, heatendenergy,heatmile);    
            }
            
         //   ft_bigdata_info.hundred_km_energy_info.cold_time = coldtime;    
            ft_bigdata_info.hundred_km_energy_info.cold_energy =  (coldenergy!=0) ? abs((int)(coldenergy/36000)): 0xfffe; 
            ft_bigdata_info.hundred_km_energy_info.cold_mile =  (coldmile!=0) ? coldmile: 0xfffe;
            ft_bigdata_info.hundred_km_energy_info.cold_hundred_km_energy = ((coldmile !=0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.cold_energy!=0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.cold_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.cold_mile : 0xfffe;
            
            ft_bigdata_info.hundred_km_energy_info.heat_time = heattime;    
            ft_bigdata_info.hundred_km_energy_info.heat_energy = (heatenergy!=0) ? abs((int)(heatenergy/36000)): 0xfffe;
            ft_bigdata_info.hundred_km_energy_info.heat_mile = (heatmile!=0) ? heatmile: 0xfffe;                            
            ft_bigdata_info.hundred_km_energy_info.heat_hundred_km_energy = ((heatmile !=0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.heat_energy != 0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.heat_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.heat_mile : 0xfffe;
		 }
		 else
		 {
             ft_bigdata_info.hundred_km_energy_info.cold_time = coldtime;    
             ft_bigdata_info.hundred_km_energy_info.cold_energy = (coldenergy!=0) ? abs((int)(coldenergy/36000)): 0xfffe;
             ft_bigdata_info.hundred_km_energy_info.cold_mile = (coldmile!=0) ? coldmile: 0xfffe; 
             ft_bigdata_info.hundred_km_energy_info.cold_hundred_km_energy = ((coldmile !=0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.cold_energy != 0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.cold_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.cold_mile : 0xfffe;
             
             
             ft_bigdata_info.hundred_km_energy_info.heat_time = heattime;
             ft_bigdata_info.hundred_km_energy_info.heat_energy = (heatenergy!=0) ? abs((int)(heatenergy/36000)): 0xfffe;
             ft_bigdata_info.hundred_km_energy_info.heat_mile = (heatmile!=0) ? heatmile: 0xfffe; ;
             ft_bigdata_info.hundred_km_energy_info.heat_hundred_km_energy = ((heatmile !=0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.heat_energy != 0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.heat_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.heat_mile : 0xfffe;
		 }
	 
         log_i(LOG_FOTON," uptimep =%d,tripstarttime = %d,heattime = %d,coldtime = %d, %f,%f,%d ",uptimep,tripstarttime,heattime,coldtime,(float)(uptimep - tripstarttime)/1000.0,((float)(uptimep - tripstarttime)/1000.0 -heattime -coldtime),ft_bigdata_info.hundred_km_energy_info.normal_time);   

         ft_bigdata_info.hundred_km_energy_info.normal_time = (((float)(uptimep - tripstarttime)/1000.0 -heattime -coldtime)>0) ? ((float)(uptimep - tripstarttime)/1000.0 -heattime -coldtime) :0x0;
                     ft_bigdata_info.hundred_km_energy_info.normal_energy = ((abs((int)(sum_energy)) > abs((int)(coldenergy + heatenergy )))&&(ft_bigdata_info.hundred_km_energy_info.cold_energy != 0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.heat_energy != 0xfffe))? (abs((int)((sum_energy - coldenergy - heatenergy )/36000))) : 0xfffe;
                     ft_bigdata_info.hundred_km_energy_info.normal_mile = (((int)(ft_bigdata_info.hundred_km_energy_info.term_mile - ft_bigdata_info.hundred_km_energy_info.init_mile \
                                      - ft_bigdata_info.hundred_km_energy_info.heat_mile -ft_bigdata_info.hundred_km_energy_info.cold_mile)>=0)&&(ft_bigdata_info.hundred_km_energy_info.cold_mile != 0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.heat_mile!=0xfffe)) ? (ft_bigdata_info.hundred_km_energy_info.term_mile - ft_bigdata_info.hundred_km_energy_info.init_mile \
                                      - ft_bigdata_info.hundred_km_energy_info.heat_mile -ft_bigdata_info.hundred_km_energy_info.cold_mile) : 0xfffe;
                     ft_bigdata_info.hundred_km_energy_info.normal_hundred_km_energy = ((ft_bigdata_info.hundred_km_energy_info.normal_mile != 0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.normal_energy != 0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.normal_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.normal_mile : 0xfffe;
       
         len = sizeof(uint32_t);
    	 cfg_get_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME, &flash_aver_amb_temp_time, &len);
         if ((nowtime.tv_sec - flash_aver_amb_temp_time) > (7*24*3600))
    			 ft_bigdata_info.hundred_km_energy_info.aver_amb_temp = 0xfe;
		 else
		 {
			 cfg_get_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER, &flash_aver_amb_temp, &len);
			 ft_bigdata_info.hundred_km_energy_info.aver_amb_temp = flash_aver_amb_temp;
             cfg_set_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME, &nowtime.tv_sec, sizeof(uint32_t));
		 }
        
        
	//	 log_i(LOG_FOTON, "ft_bigdata_info.charge_info.aver_amb_temp = %d,flash_aver_amb_temp = %d",ft_bigdata_info.charge_info.aver_amb_temp,flash_aver_amb_temp);
		
		memset(bdctriptourno,0,3);


		if (crossdaytripflag != 1)
		{
			bdctriptourno[0] = trip_end_time.year;
			bdctriptourno[1] = trip_end_time.mon;
			bdctriptourno[2] = trip_end_time.mday;
			triptourno = tourno;
		}
		else
		{
			bdctriptourno[0] = timecrossdaytrip.tm_year +1900 -2000;
			bdctriptourno[1] = timecrossdaytrip.tm_mon +1;
			bdctriptourno[2] = timecrossdaytrip.tm_mday;
			triptourno = tourno;	
		}

		ft_bigdata_info.distrib_info.batt_power_temper.power = (uptimep - tripstarttime) ? abs((int)(sum_energy/(uptimep - tripstarttime))) : 0xfffe;
		
		
		if ((cell_temper_end != 0xfffffffe)&&(cell_temper_start != 0xfffffffe))
			 ft_bigdata_info.distrib_info.batt_power_temper.temper = ((cell_temper_end - cell_temper_start +40) >0) ? (cell_temper_end - cell_temper_start +40) : 0x0;
		else
			 ft_bigdata_info.distrib_info.batt_power_temper.temper = 0xfe;

		log_i(LOG_FOTON, "sum_energy = %f,cell_temper_end = %d,cell_temper_start = %d,ft_bigdata_info.distrib_info.batt_power_temper.power = %d  \
		ft_bigdata_info.distrib_info.batt_power_temper.temper = %d",sum_energy,cell_temper_end,cell_temper_start,ft_bigdata_info.distrib_info.batt_power_temper.power,  \
		ft_bigdata_info.distrib_info.batt_power_temper.temper);



		log_o(LOG_FOTON, "Trip end bdctriptourno = %d-%d-%d-%d\ntourserino = %d\nterm_remain_energy = %d\nterm_mile = %x\nhundred_km_energy = %d\ncold_time = %d\ncold_energy = %d\ncold_mile = %x\ncold_hundred_km_energy = %d\nheat_time = %d\nheat_energy = %d\nheat_mile = %x\nheat_hundred_km_energy = %d\n\
normal_time = %d\nnormal_energy = %d\nnormal_mile = %x\nnormal_hundred_km_energy = %d\nft_bigdata_info.hundred_km_energy_info.aver_amb_temp = %d",bdctriptourno[0],bdctriptourno[1],bdctriptourno[2],triptourno,tourserino,ft_bigdata_info.hundred_km_energy_info.term_remain_energy,ft_bigdata_info.hundred_km_energy_info.term_mile,ft_bigdata_info.hundred_km_energy_info.hundred_km_energy, \
				ft_bigdata_info.hundred_km_energy_info.cold_time,ft_bigdata_info.hundred_km_energy_info.cold_energy,ft_bigdata_info.hundred_km_energy_info.cold_mile,ft_bigdata_info.hundred_km_energy_info.cold_hundred_km_energy,ft_bigdata_info.hundred_km_energy_info.heat_time, \
				ft_bigdata_info.hundred_km_energy_info.heat_energy,ft_bigdata_info.hundred_km_energy_info.heat_mile,ft_bigdata_info.hundred_km_energy_info.heat_hundred_km_energy,ft_bigdata_info.hundred_km_energy_info.normal_time,ft_bigdata_info.hundred_km_energy_info.normal_energy,\
				ft_bigdata_info.hundred_km_energy_info.normal_mile,ft_bigdata_info.hundred_km_energy_info.normal_hundred_km_energy,ft_bigdata_info.hundred_km_energy_info.aver_amb_temp);
		
		
        cfglen = sizeof(bdctriptourno);
		bcd_to_str(strbdctriptournotmp,bdctriptourno,cfglen);
        ft_str_to_bcd(bdctriptournotmp, strbdctriptournotmp,6);

        //���г̿�ʼ���г̽�����ʱ��С��5min�����ϱ��ٹ����ܺĵ��������
        if ((uptimep - tripstarttime)/1000.0  >= no_report_data_time)     
        {    
            ft_bigdata_save_trip(&ft_bigdata_info.hundred_km_energy_info,uptimep,bdctriptournotmp,triptourno,tourserino);       
 	
    		//�ֲ������ϱ�					
    		ft_bigdata_save_distrib(&ft_bigdata_info.distrib_info,uptimep,bdctriptournotmp,triptourno,tourserino);
        }

		if ((uptimep - tripstarttime)/1000.0  >= no_report_data_time*2)  
			ft_bigdata_save_dcdc_distrib(&ft_bigdata_info.distrib_info,uptimep,bdctriptournotmp,triptourno,tourserino);

		ft_bigdata_save_distrib_immediately(&ft_bigdata_info.distrib_info,uptimep,bdctriptournotmp,triptourno,tourserino);
        
		ft_bigdata_readyoff_datafinish = 1;	
		tourserino = 0;	
		tourno++;
		
		if (crossdaytripflag == 1)
		{
			tourno = 0;
			crossdaytripflag = 0;
		}

		triptourno = tourno;

        
        flashbdctriptourno[0] = bdctriptourno[0];
        flashbdctriptourno[1] = bdctriptourno[1];
        flashbdctriptourno[2] = bdctriptourno[2];
        flashbdctriptourno[3] = tourno;

		cfglen = sizeof(flashbdctriptourno);
		bcd_to_str(flashstrbdctriptourno,flashbdctriptourno,cfglen);
		cfg_set_para(CFG_ITEM_FTBIGDATA_TRIPTOURNO, flashstrbdctriptourno, sizeof(flashstrbdctriptourno));

		tripflag = 0;
		tripcnt = 0;
        triptimecnt = 0;
        triptime = 0;

		coldtime = 0;
		coldenergy = 0;
		coldmile = 0;
		coldstartmile = 0;
		coldendmile = 0;
		coldstartenergy = 0;
		coldendenergy = 0;
		coldcnt = 0;
        sum_coldenergy = 0;

		heattime = 0;
		heatstartmile = 0;
		heatendmile = 0;
		heatenergy = 0;
		heatmile = 0;
		heatstartenergy = 0;
		heatendenergy = 0;
		heatcnt = 0;
        sum_heatenergy = 0;

        sum_energy = 0;
		
		temper = 0;

		last_speed = 0;

		aver_motor_output_power = 0;
		aver_motor_ctrltemper = 0;
		aver_motor_temper = 0;
		aver_motor_torque = 0;
		aver_dcdc_temper = 0;
		aver_dcdc_power = 0;

        memset(temper_up_id,0,sizeof(temper_up_id));
		temper_up_cnt = 0;
		memset(temperup,0,sizeof(ft_temperup_t)*8);

		triplastendtime = 0;
		tripcurstarttime =0;
        tripstarttime = 0;


        accoff_berfore_term_mile = 0;
        accoff_berfore_term_remain_energy = 0;

		cell_temper_start_cnt = 0;
		cell_temper_start = 0;
		cell_temper_end = 0;	

	}
	
	if((timenow.tm_mday != timebefore.tm_mday)&&(timebefore.tm_mday!=0))	//�����ϱ�һ��
	{
	
		if (tripflag== 1)
		{	
			RTCTIME timep;
			uint32_t uptimep;
			uint32_t coldcrossdaymile= 0;
			uint32_t heatcrossdaymile= 0;
			uint32_t flash_aver_amb_temp = 0;
			uint32_t flash_aver_amb_temp_time = 0;			
			
			time_t crossdaytime;
  			struct tm crossdaytimeinfo;
			time(&crossdaytime);
			localtime_r(&crossdaytime,&crossdaytimeinfo);

			struct timeval  nowtime;
			gettimeofday(&nowtime, NULL);
			
			timep.year = crossdaytimeinfo.tm_year + 1900;
		    timep.mon  = crossdaytimeinfo.tm_mon + 1;
		    timep.mday = crossdaytimeinfo.tm_mday;
		    timep.hour = crossdaytimeinfo.tm_hour;
		    timep.min  = crossdaytimeinfo.tm_min;
		    timep.sec  = crossdaytimeinfo.tm_sec;
			
			//������һ���������
			timecrossdaytrip.tm_year = timebefore.tm_year;
			timecrossdaytrip.tm_mon =  timebefore.tm_mon;
			timecrossdaytrip.tm_mday = timebefore.tm_mday;
			
			memset(bdctriptourno,0,3);
			
			bdctriptourno[0] = timecrossdaytrip.tm_year +1900 -2000;
			bdctriptourno[1] = timecrossdaytrip.tm_mon +1;
			bdctriptourno[2] = timecrossdaytrip.tm_mday;
			triptourno = tourno;	

			bigdata_get_time(&ft_bigdata_info.hundred_km_energy_info.end_time,timep);
			log_i(LOG_FOTON, "Trip crossday !!!");
			
			log_i(LOG_FOTON, "Trip crossday at %d-%d-%d,%d:%d:%d",ft_bigdata_info.hundred_km_energy_info.end_time.year,ft_bigdata_info.hundred_km_energy_info.end_time.mon,ft_bigdata_info.hundred_km_energy_info.end_time.mday,\
									ft_bigdata_info.hundred_km_energy_info.end_time.hour,ft_bigdata_info.hundred_km_energy_info.end_time.min,ft_bigdata_info.hundred_km_energy_info.end_time.sec);
					
	        ft_bigdata_info.hundred_km_energy_info.term_mile = accoff_berfore_term_mile;
            ft_bigdata_info.hundred_km_energy_info.term_remain_energy = accoff_berfore_term_remain_energy;

        
		    ft_bigdata_info.hundred_km_energy_info.hundred_km_energy = ((int)(ft_bigdata_info.hundred_km_energy_info.term_mile-ft_bigdata_info.hundred_km_energy_info.init_mile)>0 ) ? \
                         ((float)(abs((int)((sum_energy)/36000)))*100.0/(float)(ft_bigdata_info.hundred_km_energy_info.term_mile-ft_bigdata_info.hundred_km_energy_info.init_mile)) : 0xfffe;     
 
   		    if (temper == 1)
            {
                if(odo_cartype == 1)
                    coldcrossdaymile = ft_inf->vehi.info[FT_VINF_ODO] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO])*10 :0xfffe) : 0xfffe;
				//	ft_inf->vehi.info[FT_VINF_ODO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO]) * 10 : 0xfffffffe;
                // else if(odo_cartype == 2)
                //     coldcrossdaymile = ft_inf->vehi.info[FT_VINF_ODO_TWO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_TWO]) * 10 : 0xfffffffe;
                // else
                //     coldcrossdaymile = ft_inf->vehi.info[FT_VINF_ODO_THREE] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_THREE]) * 10 : 0xfffffffe;
              
               if (coldcnt < no_report_data_time)
               {
                //   coldtime -= coldcnt;
                	ft_bigdata_info.hundred_km_energy_info.cold_time = coldtime - coldcnt;  
                   log_i(LOG_FOTON, "Colding	crossday now !!! ,but less than 5 min !!! coldendmile = %d,coldmile = %d",coldendmile ,coldmile);    
                                   
               }
               else
               {
				    if( !ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) )
				    {
                   coldmile += (coldcrossdaymile - coldstartmile);
				    }
					else
					{
						coldmile = 0xFFFE;
					}
				   ft_bigdata_info.hundred_km_energy_info.cold_time = coldtime;
                   coldenergy += sum_coldenergy;
                   log_i(LOG_FOTON, "Colding	crossday now !!! coldendmile = %d,coldendenergy = %f,coldmile = %d,coldenergy = %f",coldendmile, coldendenergy,coldmile,coldenergy);  
               }
   
  
          //     ft_bigdata_info.hundred_km_energy_info.cold_time = coldtime;    
          //     ft_bigdata_info.hundred_km_energy_info.cold_energy = (coldenergy!=0) ? abs((int)(coldenergy/36000)): 0xfffe;
           	   ft_bigdata_info.hundred_km_energy_info.cold_energy = (coldenergy!=0) ? abs((int)(coldenergy/36000)): 0xfffe; 
               ft_bigdata_info.hundred_km_energy_info.cold_mile = (coldmile!=0) ? coldmile: 0xfffe;        
               ft_bigdata_info.hundred_km_energy_info.cold_hundred_km_energy = ((coldmile != 0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.cold_energy != 0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.cold_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.cold_mile : 0xfffe;

               ft_bigdata_info.hundred_km_energy_info.heat_time = heattime;
               ft_bigdata_info.hundred_km_energy_info.heat_energy = (heatenergy!=0) ? abs((int)(heatenergy/36000)): 0xfffe; 
               ft_bigdata_info.hundred_km_energy_info.heat_mile = (heatmile!=0) ? heatmile: 0xfffe;
               ft_bigdata_info.hundred_km_energy_info.heat_hundred_km_energy = ((heatmile != 0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.heat_energy!=0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.heat_energy*100.0/(float)heatmile : 0xfffe;
             }
			 else if (temper == 2)
             {
                 if(odo_cartype == 1)
                     heatcrossdaymile = ft_inf->vehi.info[FT_VINF_ODO] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO])*10 :0xfffe) : 0xfffe;
				//	 ft_inf->vehi.info[FT_VINF_ODO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO]) * 10 : 0xfffffffe;
                //  else if(odo_cartype == 2)
                //      heatcrossdaymile = ft_inf->vehi.info[FT_VINF_ODO_TWO] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_TWO]) * 10 : 0xfffffffe;
                //  else
                //      heatcrossdaymile = ft_inf->vehi.info[FT_VINF_ODO_THREE] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_THREE]) * 10 : 0xfffffffe;
               
                if (heatcnt < no_report_data_time)
                {
                 //   heattime -= heatcnt;
					ft_bigdata_info.hundred_km_energy_info.heat_time = heattime - heatcnt;   
                    log_i(LOG_FOTON, "Heat crossday now ,but less than 5 min !!! heatendmile = %d,heatendenergy = %d,heatmile = %d",heatendmile, heatendenergy,heatmile);    
                                    
                }
                else
                {
					if( !ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO],FT_BIGDATA_TMOUT) )
					{
                    heatmile += (heatcrossdaymile - heatstartmile);
					}
					else
					{
						heatmile = 0xFFFE;
					}
                    heatenergy += sum_heatenergy;
					ft_bigdata_info.hundred_km_energy_info.heat_time = heattime ;
                    log_i(LOG_FOTON, "Heat crossday now !! heatendmile = %d,heatendenergy = %d,heatmile = %d",heatendmile, heatendenergy,heatmile);    
                }
                
                ft_bigdata_info.hundred_km_energy_info.cold_time = coldtime;    
                ft_bigdata_info.hundred_km_energy_info.cold_energy = (coldenergy!=0) ? abs((int)(coldenergy/36000)): 0xfffe;  
                ft_bigdata_info.hundred_km_energy_info.cold_mile =  (coldmile!=0) ? coldmile: 0xfffe;
                ft_bigdata_info.hundred_km_energy_info.cold_hundred_km_energy = ((coldmile !=0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.cold_energy!=0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.cold_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.cold_mile : 0xfffe;
                
             //   ft_bigdata_info.hundred_km_energy_info.heat_time = heattime;    
                ft_bigdata_info.hundred_km_energy_info.heat_energy = (heatenergy!=0) ? abs((int)(heatenergy/36000)): 0xfffe;  
                ft_bigdata_info.hundred_km_energy_info.heat_mile = (heatmile!=0) ? heatmile: 0xfffe;                            
                ft_bigdata_info.hundred_km_energy_info.heat_hundred_km_energy = ((heatmile !=0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.heat_energy != 0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.heat_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.heat_mile : 0xfffe;
    		 }
			 else
			 {
                 ft_bigdata_info.hundred_km_energy_info.cold_time = coldtime;    
                 ft_bigdata_info.hundred_km_energy_info.cold_energy =  (coldenergy!=0) ? abs((int)(coldenergy/36000)): 0xfffe;
                 ft_bigdata_info.hundred_km_energy_info.cold_mile =  (coldmile!=0) ? coldmile: 0xfffe;
                 ft_bigdata_info.hundred_km_energy_info.cold_hundred_km_energy = ((coldmile !=0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.cold_energy != 0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.cold_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.cold_mile : 0xfffe;
                 
                 
                 ft_bigdata_info.hundred_km_energy_info.heat_time = heattime;
                 ft_bigdata_info.hundred_km_energy_info.heat_energy =  (heatenergy!=0) ? abs((int)(heatenergy/36000)): 0xfffe; 
                 ft_bigdata_info.hundred_km_energy_info.heat_mile = (heatmile!=0) ? heatmile: 0xfffe;
                 ft_bigdata_info.hundred_km_energy_info.heat_hundred_km_energy = ((heatmile !=0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.heat_energy != 0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.heat_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.heat_mile : 0xfffe;
			 }
	 
	         uptimep = ft_inf->vehi.info[FT_VINF_READY] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_READY]) : 0;
             
             ft_bigdata_info.hundred_km_energy_info.normal_time = (((float)(uptimep - tripstarttime)/1000.0 -heattime -coldtime)>0) ? ((float)(uptimep - tripstarttime)/1000.0 -heattime -coldtime) :0x0;
             ft_bigdata_info.hundred_km_energy_info.normal_energy = ((abs((int)(sum_energy)) > abs((int)(coldenergy + heatenergy )))&&(ft_bigdata_info.hundred_km_energy_info.cold_energy != 0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.heat_energy != 0xfffe))? (abs((int)((sum_energy - coldenergy - heatenergy )/36000))) : 0xfffe;
             ft_bigdata_info.hundred_km_energy_info.normal_mile = (((int)(ft_bigdata_info.hundred_km_energy_info.term_mile - ft_bigdata_info.hundred_km_energy_info.init_mile \
                              - ft_bigdata_info.hundred_km_energy_info.heat_mile -ft_bigdata_info.hundred_km_energy_info.cold_mile)>=0)&&(ft_bigdata_info.hundred_km_energy_info.cold_mile != 0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.heat_mile!=0xfffe)) ? (ft_bigdata_info.hundred_km_energy_info.term_mile - ft_bigdata_info.hundred_km_energy_info.init_mile \
                              - ft_bigdata_info.hundred_km_energy_info.heat_mile -ft_bigdata_info.hundred_km_energy_info.cold_mile) : 0xfffe;
             ft_bigdata_info.hundred_km_energy_info.normal_hundred_km_energy = ((ft_bigdata_info.hundred_km_energy_info.normal_mile != 0xfffe)&&(ft_bigdata_info.hundred_km_energy_info.normal_energy != 0xfffe)) ? (float)ft_bigdata_info.hundred_km_energy_info.normal_energy*100.0/(float)ft_bigdata_info.hundred_km_energy_info.normal_mile : 0xfffe;

             len = sizeof(uint32_t);
        	 cfg_get_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME, &flash_aver_amb_temp_time, &len);
             
             if ((nowtime.tv_sec - flash_aver_amb_temp_time) > (7*24*3600))
        			 ft_bigdata_info.hundred_km_energy_info.aver_amb_temp = 0xfe;
    		 else
    		 {
    			 cfg_get_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER, &flash_aver_amb_temp, &len);
    			 ft_bigdata_info.hundred_km_energy_info.aver_amb_temp = flash_aver_amb_temp;
                 cfg_set_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME, &nowtime.tv_sec, sizeof(uint32_t));
    		 }
        
			 ft_bigdata_info.distrib_info.batt_power_temper.power = (uptimep - tripstarttime) ? abs((int)(sum_energy/(uptimep - tripstarttime))) : 0xfffe;
			 
			 
			 if ((cell_temper_end != 0xfffffffe)&&(cell_temper_start != 0xfffffffe))
				  ft_bigdata_info.distrib_info.batt_power_temper.temper = ((cell_temper_end - cell_temper_start +40) >0) ? (cell_temper_end - cell_temper_start +40) : 0x0;
			 else
				  ft_bigdata_info.distrib_info.batt_power_temper.temper = 0xfe;


		     log_o(LOG_FOTON, "Trip crossday now bdctriptourno = %d-%d-%d-%d\ntourserino = %d\nterm_remain_energy = %d\nterm_mile = %d\nhundred_km_energy = %d\ncold_time = %d\ncold_energy = %d\ncold_mile = %d\ncold_hundred_km_energy = %d\nheat_time = %d\nheat_energy = %d\nheat_mile = %d\nheat_hundred_km_energy = %d\n\
normal_time = %d\nnormal_energy = %d\nnormal_mile = %d\nnormal_hundred_km_energy = %d\nft_bigdata_info.hundred_km_energy_info.aver_amb_temp = %d",bdctriptourno[0],bdctriptourno[1],bdctriptourno[2],triptourno,tourserino,ft_bigdata_info.hundred_km_energy_info.term_remain_energy,ft_bigdata_info.hundred_km_energy_info.term_mile,ft_bigdata_info.hundred_km_energy_info.hundred_km_energy, \
				ft_bigdata_info.hundred_km_energy_info.cold_time,ft_bigdata_info.hundred_km_energy_info.cold_energy,ft_bigdata_info.hundred_km_energy_info.cold_mile,ft_bigdata_info.hundred_km_energy_info.cold_hundred_km_energy,ft_bigdata_info.hundred_km_energy_info.heat_time, \
				ft_bigdata_info.hundred_km_energy_info.heat_energy,ft_bigdata_info.hundred_km_energy_info.heat_mile,ft_bigdata_info.hundred_km_energy_info.heat_hundred_km_energy,ft_bigdata_info.hundred_km_energy_info.normal_time,ft_bigdata_info.hundred_km_energy_info.normal_energy,\
				ft_bigdata_info.hundred_km_energy_info.normal_mile,ft_bigdata_info.hundred_km_energy_info.normal_hundred_km_energy,ft_bigdata_info.hundred_km_energy_info.aver_amb_temp);
	

			//����ʱҪ�ڵ������ʱ�ϱ�һ��	
			bcd_to_str(strbdctriptournotmp,bdctriptourno,sizeof(bdctriptourno));
            ft_str_to_bcd(bdctriptournotmp, strbdctriptournotmp,6);

            if ((uptimep - tripstarttime)/100.0  >= no_report_data_time)   
			{
			    ft_bigdata_save_trip(&ft_bigdata_info.hundred_km_energy_info,uptimep,bdctriptournotmp,triptourno,tourserino);			

    			//�ֲ������ϱ�			
    			ft_bigdata_save_distrib(&ft_bigdata_info.distrib_info,uptimep,bdctriptournotmp,triptourno,tourserino);
            }
			
			if ((uptimep - tripstarttime)/1000.0  >= no_report_data_time*2)  
				ft_bigdata_save_dcdc_distrib(&ft_bigdata_info.distrib_info,uptimep,bdctriptournotmp,triptourno,tourserino);			

			ft_bigdata_save_distrib_immediately(&ft_bigdata_info.distrib_info,uptimep,bdctriptournotmp,triptourno,tourserino);
			
			tourserino++;
			crossdaytripflag = 1;
            triptime = tm_get_time();



		}
		else
		{
			tourno = 0;
			tourserino = 0;		
		}			
		
		timebefore.tm_year = timenow.tm_year;
		timebefore.tm_mon = timenow.tm_mon;
		timebefore.tm_mday = timenow.tm_mday;	
	}

	return 0;
}


#if 1
/*{
	FT_ST_HIGH_BEAM = 0x01,	//Զ���״̬
	FT_ST_LOW_BEAM,			//�����״̬
	FT_ST_SEAT_BELT,		//��ȫ��״̬
	FT_ST_BRAK,				//ɲ���ƶ�״̬
	FT_ST_L_GLASS_LIFTER,	//��ಣ��������״̬
	FT_ST_R_GLASS_LIFTER,	//�Ҳಣ��������״̬
	FT_ST_DRV_SIDE_DOOR,	//��ʻ�೵��״̬
	FT_ST_PASS_SIDE_DOOR,	//�˿Ͳ೵��״̬
	FT_ST_SPEAK,			//����״̬
	FT_ST_WIPER,			//���״̬
	FT_ST_GEAR,				//ʵ�ʵ�λ
}FT_BIGDATA_FREQUENCY_TYPE;*/
static int ft_bigdata_frequency()
{
    const char fre_sw_wiper[]={0,2,3,4,1};
	static int cnt = 0;
	static int id= 0;
//	static uint32_t freq_start_time = 0;	
	
	uint32_t high_beam = 0;
	static uint32_t last_high_beam = 0;
	
	uint32_t low_beam = 0;
	static uint32_t last_low_beam = 0;
	
	uint32_t seat_belt = 0;
	static uint32_t last_seat_belt = 0;
	
	uint32_t brak = 0;
	static uint32_t last_brak = 0;

	uint32_t l_glass_lifter= 0;
	static uint32_t last_l_glass_lifter = 0;

	uint32_t r_glass_lifter= 0;
	static uint32_t last_r_glass_lifter = 0;

	uint32_t drv_side_door= 0;
	static uint32_t last_drv_side_door = 0;
	
	uint32_t pass_side_door= 0;
	static uint32_t last_pass_side_door = 0;
	
	uint32_t speak= 0;
	static uint32_t last_speak = 0;

	uint32_t wiper = 0;
	static uint32_t last_wiper = 0;
	
	uint32_t gear= 0;
	static uint32_t last_gear = 0;

    static int gear_cnt = 0;
 
    uint8_t sft = 0;

    unsigned int frequency_car_type = 0;

	uint8_t onvalue = 0;
	static uint32_t onvalue_flag = 0;	//Ϊ1�ǿ�ʼ�ϵ��־
	static uint32_t offvalue_flag = 0;	//Ϊ1�ǿ�ʼ�µ��־
#ifdef FUNC_CAR_38 
	unsigned int len = 1;
	st_get(ST_ITEM_KL15_SIG, &onvalue, &len);
#else
#endif
    //frequency_car_type = bigdata_carspeed_type();
	frequency_car_type = FT_M4_EV_VEHICLE;
    unsigned int len = 1;
	st_get(ST_ITEM_KL15_SIG, &onvalue, &len);
    //log_o(LOG_FOTON,"frequency_car_type(%u)", frequency_car_type);

	if (onvalue == 1)
	{
		high_beam = ft_inf->vehi.info[FT_VINF_HIGHBEAM] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_HIGHBEAM]) : 0xffff;
		low_beam = ft_inf->vehi.info[FT_VINF_LOWBEAM] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_LOWBEAM]) : 0xffff;
		seat_belt = ft_inf->vehi.info[FT_VINF_SEATBELT] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SEATBELT]) : 0xffff;
		brak = ft_inf->vehi.info[FT_VINF_BRKPAD] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BRKPAD]) : 0xffff;
		l_glass_lifter = ft_inf->vehi.info[FT_VINF_L_GLASSLIFT] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_L_GLASSLIFT]) : 0xffff;
		r_glass_lifter = ft_inf->vehi.info[FT_VINF_R_GLASSLIFT] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_R_GLASSLIFT]) : 0xffff;
		drv_side_door = ft_inf->vehi.info[FT_VINF_DRVDOORST] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_DRVDOORST]) : 0xffff;
		pass_side_door = ft_inf->vehi.info[FT_VINF_DRVDOORST] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_DRVDOORST]) : 0xffff;
		speak = ft_inf->vehi.info[FT_VINF_HORNST] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_HORNST]) : 0xffff;
		wiper = ft_inf->vehi.info[FT_VINF_WIPER] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_WIPER]) : 0xffff;
		gear = ft_inf->vehi.info[FT_VINF_SHIFT] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SHIFT]) : 0xffff;

        high_beam = (high_beam == 3) ? 2 : high_beam;
        low_beam =  (low_beam == 3) ? 2 : low_beam;

        //seat_belt and wiper
        switch( ft_get_cartype() )
        {
            case FT_M4_EV_VEHICLE:
            case FT_M4_FUEL_VEHICLE:
                //seat belt
                seat_belt = (seat_belt == 3) ? 2 : seat_belt;   //sigvalue -> 3:value mind not used

                //wiper
                /*canvalue : 0 1 2 3 4 0x5~E
                  upvalue  : 0 2 3 4 1  5 6  */
                if(wiper >=0 && wiper <= 4)
                {
                    wiper = fre_sw_wiper[wiper];
                }
                else if(wiper > 4 && wiper <=0xE)
                {
                    wiper = (wiper >=6) ? 6 : wiper;
                }
                else if(wiper == 0xF)
                {
                    wiper =last_wiper;
                }
            break;
            case FT_P203_EV_VEHICLE:
            {
                //seat belt
                if( seat_belt == 0 || seat_belt == 1)
                {
                    seat_belt = 2;   //invalid
                }
                else
                {
                    seat_belt -= 2;   //sigvalue -> 2:Not fasten 3:fasten
                }

                //wiper
                /*canvalue : 0 1 2 3 4 5~7
                  upvalue  : 0 3 1 2 4 5~6 */
               const char wiper_up[]={0x00,0x03,0x01,0x02,0x04,0x05,0x06};
               wiper = (wiper < 7)?wiper_up[wiper]:0x6;
            }
            break;
            case FT_V1_VEHICLE:
            case FT_P202_VEHICLE:
            case FT_K1_VEHICLE:
            case FT_VB2_EV_VEHICLE:
            {
                //seat belt
                if( seat_belt % 2 == 0)
                {
                    seat_belt = seat_belt?0:1;//sigvalue -> 0 lamp off 2:lamp on 
                }
                else
                {
                    seat_belt = 2;//invalid
                }

                //wiper
                /*canvalue : 0 1 2 3
                  upvalue  : 0 1 2 4 */
                wiper = (wiper == 3)?4:wiper;
            }
            break;
            default:
                ;//do nothing
            break;
        }
        brak = (brak == 101) ? 1 : brak;
        l_glass_lifter = (l_glass_lifter == 3) ? 2 : l_glass_lifter;
        r_glass_lifter = (r_glass_lifter == 3) ? 2 : r_glass_lifter;
        drv_side_door = (drv_side_door == 3) ? 2 : drv_side_door;
        pass_side_door = (pass_side_door == 3) ? 2 : pass_side_door;
        speak = (speak == 3) ? 2 : speak;
        gear_cnt++;

        sft = ft_inf->vehi.shift_tbl[gear];        

        switch (sft)
        {
           case 'N':
              gear = 0;
              break;

           case 'D':
              gear = 1;
              break;

           default:
              gear = 0xffffffff;
              break;
        }

        
	}
	/*
	log_i(LOG_FOTON,"\nhigh_beam = %d\nlow_beam= %d\nseat_belt = %d\nbrak = %d\nl_glass_lifter = %d\nr_glass_lifter = %d\ndrv_side_door = %d\npass_side_door = %d\nspeak = %d\nwiper = %d\ngear = %d\ncnt = %d\n",  \
		   high_beam,low_beam,seat_belt,brak,l_glass_lifter,r_glass_lifter,drv_side_door,pass_side_door,speak,wiper,gear,cnt);
    log_o(LOG_FOTON,"\nhigh_beam = %d\nlow_beam= %d\nseat_belt = %d\nbrak = %d\nl_glass_lifter = %d\nr_glass_lifter = %d\ndrv_side_door = %d\npass_side_door = %d\nspeak = %d\nwiper = %d\ngear = %d\ncnt = %d\nonvalue_flag = %u\n",  \
    high_beam,low_beam,seat_belt,brak,l_glass_lifter,r_glass_lifter,drv_side_door,pass_side_door,speak,wiper,gear,cnt, onvalue_flag);
    */
           
	if (onvalue == 0)
	{
		onvalue_flag = 0;
		offvalue_flag++;
	}
	else
	{
		onvalue_flag ++;
		offvalue_flag = 0;
        ft_bigdata_igoff_datafinish = 0;
	}
//	log_e(LOG_FOTON," onvalue = %d,onvalue_flag = %d,offvalue_flag = %d",onvalue,onvalue_flag,offvalue_flag);

	if (onvalue == 1)
	{
		if (((last_high_beam != high_beam)&&(onvalue_flag > FT_BIGDATA_FREQ_TMOUT))||((onvalue_flag == FT_BIGDATA_FREQ_TMOUT)&&(!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_HIGHBEAM],FT_BIGDATA_FREQ_TMOUT*1000))))
		{
			uint32_t uptimep = 0;
			RTCTIME timep;
			int i = id;

			time_t uptime1;
			time(&uptime1);
			
			
			ft_bigdata_info.frequency_info[i].id = FT_ST_HIGH_BEAM;
			ft_bigdata_info.frequency_info[i].data = high_beam;

			uptimep = ft_inf->vehi.info[FT_VINF_HIGHBEAM] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_HIGHBEAM]) :0;
			can_get_time(uptimep, &timep);
			bigdata_get_time(&ft_bigdata_info.frequency_info[i].start_time,timep);

			id++;
		}

		if (((last_low_beam != low_beam)&&(onvalue_flag > FT_BIGDATA_FREQ_TMOUT))||((onvalue_flag == FT_BIGDATA_FREQ_TMOUT)&&(!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_LOWBEAM],FT_BIGDATA_FREQ_TMOUT*1000))))
		{
			uint32_t uptimep = 0;
			RTCTIME timep;
			int i = id;
			
			ft_bigdata_info.frequency_info[i].id = FT_ST_LOW_BEAM;
			ft_bigdata_info.frequency_info[i].data = low_beam;

			uptimep = ft_inf->vehi.info[FT_VINF_LOWBEAM] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_LOWBEAM]) : 0;
			can_get_time(uptimep, &timep);
			bigdata_get_time(&ft_bigdata_info.frequency_info[i].start_time,timep);
			id++;
		}

		if (((last_seat_belt != seat_belt)&&(onvalue_flag > FT_BIGDATA_FREQ_TMOUT))||((onvalue_flag == FT_BIGDATA_FREQ_TMOUT)&&(!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_SEATBELT],FT_BIGDATA_FREQ_TMOUT*1000))))
		{
			uint32_t uptimep = 0;
			RTCTIME timep;
			int i = id;
			
			ft_bigdata_info.frequency_info[i].id = FT_ST_SEAT_BELT;
            
            if(frequency_car_type == 1)
            {
                if (seat_belt == 0)
    			    ft_bigdata_info.frequency_info[i].data = 1 ;
                else if (seat_belt ==1)
                    ft_bigdata_info.frequency_info[i].data = 0 ;
                else
                    ft_bigdata_info.frequency_info[i].data = seat_belt;
            }
            if(frequency_car_type == 0)
            {
                ft_bigdata_info.frequency_info[i].data = seat_belt;
            }

			uptimep =  ft_inf->vehi.info[FT_VINF_SEATBELT] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_SEATBELT]) : 0;
			can_get_time(uptimep, &timep);
			bigdata_get_time(&ft_bigdata_info.frequency_info[i].start_time,timep);
			id++;
		}

		if (((last_brak != brak)&&(onvalue_flag > FT_BIGDATA_FREQ_TMOUT))||((onvalue_flag == FT_BIGDATA_FREQ_TMOUT)&&(!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_BRKPAD],FT_BIGDATA_FREQ_TMOUT*1000))))
		{
			uint32_t uptimep = 0;
			RTCTIME timep;
			int i = id;
			
			ft_bigdata_info.frequency_info[i].id = FT_ST_BRAK;
			ft_bigdata_info.frequency_info[i].data = brak;

			uptimep = ft_inf->vehi.info[FT_VINF_BRKPAD] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_BRKPAD]) : 0;
			can_get_time(uptimep, &timep);
			bigdata_get_time(&ft_bigdata_info.frequency_info[i].start_time,timep);
			id++;
		}

		if (((last_l_glass_lifter != l_glass_lifter)&&(onvalue_flag > FT_BIGDATA_FREQ_TMOUT))||((onvalue_flag == FT_BIGDATA_FREQ_TMOUT)&&(!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_L_GLASSLIFT],FT_BIGDATA_FREQ_TMOUT*1000))))
		{
			uint32_t uptimep = 0;
			RTCTIME timep;
			int i = id;
			
			ft_bigdata_info.frequency_info[i].id = FT_ST_L_GLASS_LIFTER;
			ft_bigdata_info.frequency_info[i].data = l_glass_lifter;

			uptimep = ft_inf->vehi.info[FT_VINF_L_GLASSLIFT] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_L_GLASSLIFT]) : 0;
			can_get_time(uptimep, &timep);
			bigdata_get_time(&ft_bigdata_info.frequency_info[i].start_time,timep);
			id++;
		}

		if (((last_r_glass_lifter != r_glass_lifter)&&(onvalue_flag > FT_BIGDATA_FREQ_TMOUT))||((onvalue_flag == FT_BIGDATA_FREQ_TMOUT)&&(!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_R_GLASSLIFT],FT_BIGDATA_FREQ_TMOUT*1000))))
		{
			uint32_t uptimep = 0;
			RTCTIME timep;
			int i = id;
			
			ft_bigdata_info.frequency_info[i].id = FT_ST_R_GLASS_LIFTER;
			ft_bigdata_info.frequency_info[i].data = r_glass_lifter;

			uptimep = ft_inf->vehi.info[FT_VINF_R_GLASSLIFT] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_R_GLASSLIFT]) : 0;
			can_get_time(uptimep, &timep);
			bigdata_get_time(&ft_bigdata_info.frequency_info[i].start_time,timep);
			id++;
		}

		if (((last_drv_side_door != drv_side_door)&&(onvalue_flag > FT_BIGDATA_FREQ_TMOUT))||((onvalue_flag == FT_BIGDATA_FREQ_TMOUT)&&(!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_DRVDOORST],FT_BIGDATA_FREQ_TMOUT*1000))))
		{
			uint32_t uptimep = 0;
			RTCTIME timep;
			int i = id;
			
			ft_bigdata_info.frequency_info[i].id = FT_ST_DRV_SIDE_DOOR;
			ft_bigdata_info.frequency_info[i].data = drv_side_door;

			uptimep = ft_inf->vehi.info[FT_VINF_DRVDOORST] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_DRVDOORST]) : 0;
			can_get_time(uptimep, &timep);
			bigdata_get_time(&ft_bigdata_info.frequency_info[i].start_time,timep);
			id++;
		}

		if (((last_pass_side_door != pass_side_door)&&(onvalue_flag > FT_BIGDATA_FREQ_TMOUT))||((onvalue_flag == FT_BIGDATA_FREQ_TMOUT)&&(!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_DRVDOORST],FT_BIGDATA_FREQ_TMOUT*1000))))
		{
			uint32_t uptimep = 0;
			RTCTIME timep;
			int i = id;
			
			ft_bigdata_info.frequency_info[i].id = FT_ST_PASS_SIDE_DOOR;
			ft_bigdata_info.frequency_info[i].data = pass_side_door;

			uptimep = ft_inf->vehi.info[FT_VINF_DRVDOORST] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_DRVDOORST]) : 0;
			can_get_time(uptimep, &timep);
			bigdata_get_time(&ft_bigdata_info.frequency_info[i].start_time,timep);
			id++;
		}

		if (((last_speak != speak)&&(onvalue_flag > FT_BIGDATA_FREQ_TMOUT))||((onvalue_flag == FT_BIGDATA_FREQ_TMOUT)&&(!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_HORNST],FT_BIGDATA_FREQ_TMOUT*1000))))
		{
			uint32_t uptimep = 0;
			RTCTIME timep;
			int i = id;
			
			ft_bigdata_info.frequency_info[i].id = FT_ST_SPEAK;
			ft_bigdata_info.frequency_info[i].data = speak;

			uptimep = ft_inf->vehi.info[FT_VINF_HORNST] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_HORNST]) : 0;
			can_get_time(uptimep, &timep);
			bigdata_get_time(&ft_bigdata_info.frequency_info[i].start_time,timep);
			id++;
		}

		if (((last_wiper != wiper)&&(onvalue_flag > FT_BIGDATA_FREQ_TMOUT))||((onvalue_flag == FT_BIGDATA_FREQ_TMOUT)&&(!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_WIPER],FT_BIGDATA_FREQ_TMOUT*1000))))
		{
			uint32_t uptimep = 0;
			RTCTIME timep;
			int i = id;
			
			ft_bigdata_info.frequency_info[i].id = FT_ST_WIPER;
			ft_bigdata_info.frequency_info[i].data = wiper;

			uptimep = ft_inf->vehi.info[FT_VINF_WIPER] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_WIPER]) : 0;
			can_get_time(uptimep, &timep);
			bigdata_get_time(&ft_bigdata_info.frequency_info[i].start_time,timep);
			id++;
		}

	//	if ((gear != 0xffffffff)&&(last_gear!=0xffffffff)&&(((last_gear != gear)&&(onvalue_flag > FT_BIGDATA_FREQ_TMOUT))||((onvalue_flag == FT_BIGDATA_FREQ_TMOUT)&&(!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_SHIFT],FT_BIGDATA_FREQ_TMOUT*1000)))))
        if (((gear != 0xffffffff)&&(last_gear!=0xffffffff)&&(last_gear != gear)&&(onvalue_flag > FT_BIGDATA_FREQ_TMOUT))||((onvalue_flag == FT_BIGDATA_FREQ_TMOUT)&&(!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_SHIFT],FT_BIGDATA_FREQ_TMOUT*1000))))        
        {
			uint32_t uptimep = 0;
			RTCTIME timep;
			int i = id;

			if (gear_cnt < FT_BIGDATA_FREQ_TMOUT*1.5)          
            {
                if (gear == 0)
                {
                    last_gear = 0xffffffff;
                }
                else if (gear == 1)
                {
                    last_gear = 0;
                }
                else          
                    last_gear = 0xffffffff;

            }         
             
			
			ft_bigdata_info.frequency_info[i].id = FT_ST_GEAR;
			ft_bigdata_info.frequency_info[i].data = ((gear&0x000F)|((last_gear&0x000F) << 4));
			
		//	log_i(LOG_FOTON,"gear = %d,last_gear =%d,ft_bigdata_info.frequency_info[%d].data = %d",gear,last_gear,i,ft_bigdata_info.frequency_info[i].data);
		//	log_i(LOG_FOTON,"(gear&0x000F) = %d, last_gear&0x000F = %d",gear&0x000F,last_gear&0x000F);		

			uptimep = ft_inf->vehi.info[FT_VINF_SHIFT] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_SHIFT]) : 0;
			can_get_time(uptimep, &timep);
			bigdata_get_time(&ft_bigdata_info.frequency_info[i].start_time,timep);
			id++;
		}
	}
	
	if ((cnt == 30)||(onvalue_flag == FT_BIGDATA_FREQ_TMOUT)||(offvalue_flag == 1))		//��ʼƵ�������ϱ�
	{
		if (id || offvalue_flag == 1)	
			ft_bigdata_save_frequency(ft_bigdata_info.frequency_info,id);
        
        if (offvalue_flag == 1)   
		    ft_bigdata_igoff_datafinish = 1;
        
		memset(ft_bigdata_info.frequency_info,0,sizeof(ft_bigdata_info.frequency_info));
		
		id = 0;
		cnt = 0;
	}

	if (onvalue == 1)
	{
		cnt++;	
		last_high_beam = high_beam;
		last_low_beam = low_beam;
		last_seat_belt = seat_belt;
		last_brak = brak;
		last_l_glass_lifter = l_glass_lifter;
		last_r_glass_lifter = r_glass_lifter;
		last_drv_side_door = drv_side_door;
		last_pass_side_door = pass_side_door;
		last_speak = speak;
		last_wiper = wiper;
		last_gear = gear;
	}
	else
	{
		cnt = 0;		
		last_high_beam = 0;
		last_low_beam = 0;
		last_seat_belt = 0;
		last_brak = 0;
		last_l_glass_lifter = 0;
		last_r_glass_lifter = 0;
		last_drv_side_door = 0;
		last_pass_side_door = 0;
		last_speak = 0;
		last_wiper = 0;
		last_gear = 0;
        gear_cnt = 0;
        memset(ft_bigdata_info.frequency_info,0,sizeof(ft_bigdata_info.frequency_info));
	}	

	return 0;
}
#endif


static int ft_bigdata_errcode()
{
	static int id =0;
	
	static int cnt =0;

	static ft_errcode_var_t  ft_errcode_var[FT_BIGDATA_ERRCODE_MAX] = {{0}};
	int var = 0;
	static int save_code_flag = 0;
    int car_type = 0;
	uint32_t mcuspeed = 0;
    unsigned char did = 0;
    unsigned int length = 1;

#ifdef FOTON_AUTO_REG
	cfg_get_eol_para(EOL_CFG_ITEM_FT_UDS_VEHICLE_TYPE, &did, &length);
#else
    cfg_get_para(CFG_ITEM_FT_UDS_VEHICLE_TYPE, &did, &length);
#endif

	uint8_t onvalue = 0;
	unsigned int len = 1;
	st_get(ST_ITEM_KL15_SIG, &onvalue, &len);

	if (onvalue == 1)
	{
      //0~4
		ft_errcode_var[var++].errcode = ft_inf->warn[2][FT_WINF_BATTTEMPDIFF] ? dbc_get_signal_curr_value(ft_inf->warn[2][FT_WINF_BATTTEMPDIFF]) : 0xffff;
		ft_errcode_var[var++].errcode = ft_inf->warn[2][FT_WINF_BATTTEMPHIGH] ? dbc_get_signal_curr_value(ft_inf->warn[2][FT_WINF_BATTTEMPHIGH]) : 0xffff;
		ft_errcode_var[var++].errcode = ft_inf->warn[2][FT_WINF_BATTOVERVLT] ? dbc_get_signal_curr_value(ft_inf->warn[2][FT_WINF_BATTOVERVLT]) : 0xffff;
		ft_errcode_var[var++].errcode = ft_inf->warn[2][FT_WINF_BATTUNDERVLT] ? dbc_get_signal_curr_value(ft_inf->warn[2][FT_WINF_BATTUNDERVLT]) : 0xffff;
        ft_errcode_var[var++].errcode = ft_inf->warn[0][FT_WINF_SOCLOW] ? dbc_get_signal_curr_value(ft_inf->warn[0][FT_WINF_SOCLOW]) : 0xffff;

      //5~9
        ft_errcode_var[var++].errcode = ft_inf->warn[2][FT_WINF_BATTSIGOVERVLT] ? dbc_get_signal_curr_value(ft_inf->warn[2][FT_WINF_BATTSIGOVERVLT]) : 0xffff;
		ft_errcode_var[var++].errcode = ft_inf->warn[2][FT_WINF_BATTSIGUNDERVLT] ? dbc_get_signal_curr_value(ft_inf->warn[2][FT_WINF_BATTSIGUNDERVLT]) : 0xffff;
        car_type = ((did == 4)?(1):(0));
        ft_errcode_var[var++].errcode = ft_inf->warn[car_type][FT_WINF_SOCHIGH] ? dbc_get_signal_curr_value(ft_inf->warn[car_type][FT_WINF_SOCHIGH]) : 0xffff;
		ft_errcode_var[var++].errcode = ft_inf->warn[car_type][FT_WINF_SOCJUMP] ? dbc_get_signal_curr_value(ft_inf->warn[car_type][FT_WINF_SOCJUMP]) : 0xffff;
        ft_errcode_var[var++].errcode = ft_inf->warn[1][FT_WINF_BATTMISMATCH] ? dbc_get_signal_curr_value(ft_inf->warn[1][FT_WINF_BATTMISMATCH]) : 0xffff;

      //10 ~14
        ft_errcode_var[var++].errcode = ft_inf->warn[1][FT_WINF_BATTSIGDIFF] ? dbc_get_signal_curr_value(ft_inf->warn[1][FT_WINF_BATTSIGDIFF]) : 0xffff;
		ft_errcode_var[var++].errcode = ft_inf->warn[2][FT_WINF_INSULATION] ? dbc_get_signal_curr_value(ft_inf->warn[2][FT_WINF_INSULATION]) : 0xffff;
        //DC/DC���¹���һ��ɾ��
		//ft_errcode_var[var++].errcode = ft_inf->warn[0][FT_WINF_DCDCTEMP] ? dbc_get_signal_curr_value(ft_inf->warn[0][FT_WINF_DCDCTEMP]) : 0xffff;
        ft_errcode_var[var++].errcode = ft_inf->warn[1][FT_WINF_MOTORCTRLTEMP] ? dbc_get_signal_curr_value(ft_inf->warn[1][FT_WINF_MOTORCTRLTEMP]) : 0xffff;
        //7110��ѹ����״̬����
        car_type = ((did == 4)?(1):(0));
        ft_errcode_var[var++].errcode = ft_inf->warn[car_type][FT_WINF_HIGHVLTLOCK] ? dbc_get_signal_curr_value(ft_inf->warn[car_type][FT_WINF_HIGHVLTLOCK]) : 0xffff;
        ft_errcode_var[var++].errcode = ft_inf->warn[1][FT_WINF_MOTORTMEP] ? dbc_get_signal_curr_value(ft_inf->warn[1][FT_WINF_MOTORTMEP]) : 0xffff;

        //15~16
        car_type = ((did == 4)?(2):(0));
        ft_errcode_var[var++].errcode = ft_inf->warn[car_type][FT_WINF_BATTOVERCHARGE] ? dbc_get_signal_curr_value(ft_inf->warn[car_type][FT_WINF_BATTOVERCHARGE]) : 0xffff;
        //ft_errcode_var[var++].errcode = ft_inf->warn[1][FT_WINF_BRAK_SYS] ? dbc_get_signal_curr_value(ft_inf->warn[1][FT_WINF_BRAK_SYS]) : 0xffff;
        ft_errcode_var[var++].errcode = ft_inf->bigdata_warn[0][FT_BWINF_BREAK_SYS_FAIL] ? dbc_get_signal_curr_value(ft_inf->bigdata_warn[0][FT_BWINF_BREAK_SYS_FAIL]) : 0xffff;
        //DC/DC��ǰ״̬ ɾ��
        //ft_errcode_var[var++].errcode = ft_inf->vehi.info[FT_VINF_DCDC] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_DCDC]) : 0xffff;

        mcuspeed = ft_inf->bigdata_warn[0][FT_BWINF_MCUSPEED] ? dbc_get_signal_curr_value(ft_inf->bigdata_warn[0][FT_BWINF_MCUSPEED]) : 0xffff;
		for ( ; var < (FT_BIGDATA_ERRCODE_MAX -2); var++)
		{
			ft_errcode_var[var].errcode = ft_inf->bigdata_warn[0][var +2 -FT_XINF_WARN_MAX] ? dbc_get_signal_curr_value(ft_inf->bigdata_warn[0][var +2 -FT_XINF_WARN_MAX]) : 0xffff;
		}

		if (mcuspeed <=2)
		{
			ft_errcode_var[FT_BIGDATA_ERRCODE_MAX-2].errcode = ft_inf->warn[3][FT_WINF_HIGHVLTLOCK] ? dbc_get_signal_curr_value(ft_inf->warn[3][FT_WINF_HIGHVLTLOCK]) : 0xffff;	//�ϱ���ѹ���������ҳ���<=2km/hΪ1��
            ft_errcode_var[FT_BIGDATA_ERRCODE_MAX-1].errcode = ft_inf->warn[3][FT_WINF_HIGHVLTLOCK] ? 0 : 0xffff;
        }
        else
        {
			ft_errcode_var[FT_BIGDATA_ERRCODE_MAX-1].errcode =ft_inf->warn[3][FT_WINF_HIGHVLTLOCK] ? dbc_get_signal_curr_value(ft_inf->warn[3][FT_WINF_HIGHVLTLOCK]) : 0xffff;	//�ϱ���ѹ���������ҳ���>2km/hΪ2��
            ft_errcode_var[FT_BIGDATA_ERRCODE_MAX-2].errcode = ft_inf->warn[3][FT_WINF_HIGHVLTLOCK] ? 0 : 0xffff;
        }

		cnt++;

		for (var = 0; var<FT_BIGDATA_ERRCODE_MAX; var++)
		{
		    ft_errcode_var_t * pCode = &ft_errcode_var[var];
		    
		    /* abnormal can be considered as ZERO */
		    if(pCode->errcode == 0xfffffffe)
		    {
                pCode->errcode = 0;
		    }
		    
			if ((pCode->last_errcode == pCode->errcode) && (pCode->last_confirmed_errcode != pCode->errcode))
			{
				pCode->errcode_cnt++;
				if(pCode->errcode_cnt >= 5)
				{
                    pCode->last_confirmed_errcode = pCode->errcode;
				}
	        }
			else
				pCode->errcode_cnt = 0;
			
			pCode->last_errcode = pCode->errcode;
		}	

		if(cnt >FT_BIGDATA_ERRCODE_TMOUT)
		{
		
			for (var = 0; var < FT_BIGDATA_ERRCODE_MAX; var++)
			{
				if (ft_errcode_var[var].errcode_cnt == 5)//��ʼ�ϱ�
				{
					int i = id;		
					ft_bigdata_info.errcode_info[i].code = Reverse32(bigdata_errcodeno[var]);
					ft_bigdata_info.errcode_info[i].seq = ft_errcode_var[var].errseq++;
					ft_bigdata_info.errcode_info[i].time_offset = 5;
					ft_bigdata_info.errcode_info[i].state = ft_errcode_var[var].errcode ? 0x1 : 0x0;
						
					log_i(LOG_FOTON," errcode state changed, id = %d,var = %d,errcodeno = %x,ft_errcode_var[%d].errseq =%d",id,var,bigdata_errcodeno[var],var,ft_errcode_var[var].errseq);
					
					save_code_flag = 1;	
					
					id++;
					
				}
			}

			if (save_code_flag == 1)
			{
				ft_bigdata_save_errcode(ft_bigdata_info.errcode_info,0x1,id);	
				save_code_flag = 0;
				memset(ft_bigdata_info.errcode_info, 0 ,sizeof(ft_bigdata_info.errcode_info));
				id = 0;
			}

		}
		

		if (cnt == FT_BIGDATA_ERRCODE_TMOUT)		//��ON��֮��20sʱ�ϱ�һ�ε�ǰ�����������й�����Ϣ
		{
		
			for (var = 0; var < FT_BIGDATA_ERRCODE_MAX; var++)
			{
				if (ft_errcode_var[var].errcode == 0x1)
				{
					int i = id;		
					ft_bigdata_info.errcode_info[i].code = Reverse32(bigdata_errcodeno[var]);
					ft_bigdata_info.errcode_info[i].seq = ft_errcode_var[var].errseq++;
					ft_bigdata_info.errcode_info[i].time_offset = 5;
					ft_bigdata_info.errcode_info[i].state = 0x1;
					id++;
					log_i(LOG_FOTON," 20s after,report all effective errcode once,id = %d,var = %d,errcodeno = %x,ft_errcode_var[%d].errseq = %d",id,var,bigdata_errcodeno[var],var,ft_errcode_var[var].errseq);
					
				}
				ft_errcode_var[var].errcode_cnt = 6;
			}

			ft_bigdata_save_errcode(ft_bigdata_info.errcode_info,0x0,id);				
			memset(ft_bigdata_info.errcode_info, 0 ,sizeof(ft_bigdata_info.errcode_info));
			id = 0;	
			
		}
	}
	else
	{
		cnt = 0;
		id = 0;
		save_code_flag = 0;
		memset(ft_bigdata_info.errcode_info, 0 ,sizeof(ft_bigdata_info.errcode_info));
		memset(ft_errcode_var, 0 ,sizeof(ft_errcode_var));
	}
	return 0;
}


int ft_do_bigdata_collect(ft_stat_t *state)
{
	if (((tm_get_time() - state->ftbigdatatime)>1000 -100)&&(ft_inf))
	{
		ft_bigdata_charge();
		ft_bigdata_trip();
		ft_bigdata_frequency();
		ft_bigdata_errcode();
		
		state->ftbigdatatime = tm_get_time();
	}
	return 0;
}

#if 0
static int ft_big_data_can_cb(uint32_t event, uint32_t arg1, uint32_t arg2)
{
	if ((CAN_EVENT_DATAIN == event)&&(ft_inf))
	{
		int i;			
        unsigned int carType;
		uint8_t  barkpad = 0;
		float  accpad = 0;
		float acceleration = 0;
		float  speed = 0;
		static float last_speed = 0;
		static uint32_t last_speed_time = 0;
		static uint32_t braktime = 0;			//�ƶ��ж���Ҫ�ı�־
		static uint32_t brak_start_time = 0;	//�ƶ���ʼʱ��		
		static int brakflag = 0;
//		static int barkendflag = 0;			//����δ�ƶ������ƶ�����
		static float brak_end_speed = 0;	//�ƶ������ٶ�
		static int barkcnt = 0;
		static float sum_barkdec = 0;
		static float aver_barkdec = 0;
		static float  brak_startspeed = 0;
		
		static uint32_t accpadtime = 0;		//�������ж���Ҫ�ı�־
		static int accpadflag = 0;			//�����ٿ�ʼ��־
		static uint32_t acc_start_time = 0;	//�����ٿ�ʼʱ��
		static float acc_aver_acceleration = 0;   //������ƽ�����ٶ�
		static float acc_start_speed = 0;			//�����ٿ�ʼ�ٶ�
		static uint64_t acccnt = 0;
        static uint64_t accnt_no_start = 0;
        
		static float sum_acceleration = 0;
		
		static uint32_t deceletime = 0;				//�������ж���Ҫ�ı�־
		static int deceleflag = 0;					//�����ٿ�ʼ��־
		static uint32_t dec_start_time = 0;			//�����ٿ�ʼʱ��
		static float dec_aver_deceleration = 0;   	//������ƽ�����ٶ�
		static float dec_start_speed = 0;			//�����ٿ�ʼ�ٶ�
		static uint64_t deccnt = 0;
		static float sum_deceleration = 0;

		static int longitudeBak = 0;
	    static int latitudeBak  = 0;
		static uint16_t altitudeBak  = 0;

		static int printcnt = 0;

		static ft_aver_amb_temper_t  aver_amb_temper[20] = {{0}};	

		static uint32_t canmsgtime = 0;
		
		assert((int)arg2 > 0);
		CAN_MSG *canmsg = (CAN_MSG *) arg1;

        carType = bigdata_carspeed_type();
        //log_o(LOG_FOTON, "dbc_car_type:carType(%u)", carType);
		
		//arg2����can��������
		for(i=0; i<arg2; i++)
		{
			//if(canmsg[i].type == 'T')	//��T��ÿ���̶���10ms����һ��ʱ�䱨�ģ���C����ecu����ʵ�ʱ���
			if(((canmsg[i].type == 'C') && (canmsg[i].MsgID == 0x98FF12EF) && (carType == 1)) || ((canmsg[i].type == 'C') && (canmsg[i].MsgID == 0x520) && (carType == 0)))
			{
				barkpad = ft_inf->vehi.info[FT_VINF_BRKPAD] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_BRKPAD],FT_BIGDATA_SPEED_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BRKPAD]) :0x0): 0x0;

				accpad = ft_inf->vehi.info[FT_VINF_ACCPAD] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ACCPAD],FT_BIGDATA_SPEED_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ACCPAD]) :0x0): 0x0;

                if(carType)
                {
				    speed = ft_inf->vehi.info[FT_VINF_SPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SPEED]) :0;
                    canmsgtime = ft_inf->vehi.info[FT_VINF_SPEED] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_SPEED])  : 0;
                }
                else
                {
                    speed = ft_inf->vehi.info[FT_VINF_MSSPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_MSSPEED]) :0;
                    canmsgtime = ft_inf->vehi.info[FT_VINF_MSSPEED] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_MSSPEED])  : 0;
                }

				printcnt ++;	
	
				if ((last_speed_time !=0)&&(last_speed !=0))
					//acceleration = ((float)canmsgtime-(float)last_speed_time) ? ((speed - last_speed)/3.6)/((float)canmsgtime-(float)last_speed_time) *100.0 : 0;
                    acceleration = ((float)canmsgtime-(float)last_speed_time) ? ((speed - last_speed)/3.6)/(canmsgtime-last_speed_time) *100.0 : 0;
				else
					acceleration = 0;

				//if (printcnt == 10)
				//{
				  	//log_i(LOG_FOTON, " barkpad = %d,speed = %f,accpad = %f,acceleration = %f, canmsgtime = %d",barkpad,speed,accpad, acceleration,canmsgtime);
					//log_i(LOG_FOTON, "last_speed_time = %d,last_speed = %f, canmsg->uptime = %d",last_speed_time,last_speed, canmsg[i].uptime);				
				//}
                float last_speed_bk = last_speed;
				last_speed = speed;	
				last_speed_time = canmsgtime;
			
			
				//�ж��ƶ��ϱ�����
				if (barkpad == 0x65)
				{							
					if (speed >= 10)
					{
						if(acceleration <= -0.5)
						{
							if(braktime == 0)
                            {                        
								braktime = canmsgtime;//��¼ʱ��
                                brak_startspeed = last_speed_bk;//speed;//��¼�ٶ�

                                if (gps_get_fix_status() == 2)			//�����λ�ɹ�
        						{
        							GPS_DATA gpsdata;        
                					gps_get_snap(&gpsdata); 
        							longitudeBak =  gpsdata.is_east ?  ft_data_gpsconv(gpsdata.longitude):\
                  									(0 - ft_data_gpsconv(gpsdata.longitude));

        							latitudeBak  = gpsdata.is_north ? ft_data_gpsconv(gpsdata.latitude):\
                    							   (0 - ft_data_gpsconv(gpsdata.latitude));		

        							altitudeBak  = gpsdata.altitude;		   

        						}
        						else
        						{
        							longitudeBak = 0xfffffffe;	
        							latitudeBak = 0xfffffffe;	
        							altitudeBak = 0xfffe;			
        						}

                             }
						}
						else
						{
							braktime = 0;
						}
						
					}
					else if (speed <= 3)
					{
						braktime = 0;
                    }
				}
				else
				{
					braktime = 0;
				}
				
			//	if (printcnt ==100)
			//		log_i(LOG_FOTON, "444 braktime = %d,canmsg[i].uptime = %d",braktime,canmsgtime);


				if (((canmsgtime - braktime)>= 40)&&(braktime !=0))			//�ƶ���ʼ
				{
					RTCTIME timep;	
							
					barkcnt++;
					
					if (barkcnt == 1)
					{
						log_i(LOG_FOTON, "braking start!!!");
                        //buffix:chensk �ϱ�ƽ̨�ġ���ʼʱ�䡯Ϊ�ж�Ϊ��Ч�ƶ���ʱ����ǰ��1�루���ϱ��Ŀ�ʼʱ����ж�Ϊ��Ч�ƶ���ʱ����ǰ1s����
                        can_get_time(canmsgtime - 100, &timep);
						memset(&ft_bigdata_info.brak_info,0,sizeof(ft_brak_t));
						bigdata_get_time(&ft_bigdata_info.brak_info.start_time,timep);
                        brak_start_time = canmsgtime - 100;

                        log_i(LOG_FOTON, "brak start at %d-%d-%d,%d:%d:%d", ft_bigdata_info.brak_info.start_time.year,
                              ft_bigdata_info.brak_info.start_time.mon, ft_bigdata_info.brak_info.start_time.mday, \
                              ft_bigdata_info.brak_info.start_time.hour, ft_bigdata_info.brak_info.start_time.min,
                              ft_bigdata_info.brak_info.start_time.sec);
            						
						brakflag = 1;						
						
						ft_bigdata_info.brak_info.start_longitude = longitudeBak;
						ft_bigdata_info.brak_info.start_latitude = latitudeBak;
						ft_bigdata_info.brak_info.altitude = altitudeBak;
				//		brak_startspeed = speed;
						ft_bigdata_info.brak_info.start_speed = brak_startspeed * 10;
						log_i(LOG_FOTON, "start_longitude = %d,start_latitudeeed = %d,altitude = %d,start_speed = %d",ft_bigdata_info.brak_info.start_longitude,ft_bigdata_info.brak_info.start_latitude,
										ft_bigdata_info.brak_info.altitude,ft_bigdata_info.brak_info.start_speed);

						
					}
					sum_barkdec += acceleration;
					
				//	ft_bigdata_info.brak_info.aver_deceleration = abs((int)(barkcnt ? (sum_barkdec/barkcnt) :0));

					brak_end_speed = speed;		
						
				}
				else
BARKEND:		if (barkcnt)	//�ƶ�����
				{

					
					RTCTIME timep;				
					can_get_time(canmsgtime, &timep);
					bigdata_get_time(&ft_bigdata_info.brak_info.end_time,timep);

					log_i(LOG_FOTON, "braking end!!!");
					log_i(LOG_FOTON, "brak end at %d-%d-%d,%d:%d:%d",ft_bigdata_info.brak_info.end_time.year,ft_bigdata_info.brak_info.end_time.mon,ft_bigdata_info.brak_info.end_time.mday,\
						ft_bigdata_info.brak_info.end_time.hour,ft_bigdata_info.brak_info.end_time.min,ft_bigdata_info.brak_info.end_time.sec);
					
					
					if (gps_get_fix_status() == 2)			//�����λ�ɹ�
					{
						GPS_DATA gpsdata;        
    					gps_get_snap(&gpsdata); 
						longitudeBak =  gpsdata.is_east ?  ft_data_gpsconv(gpsdata.longitude):\
      									(0 - ft_data_gpsconv(gpsdata.longitude));

						latitudeBak  = gpsdata.is_north ? ft_data_gpsconv(gpsdata.latitude):\
        							   (0 - ft_data_gpsconv(gpsdata.latitude));		

						altitudeBak  = gpsdata.altitude;		   

					}
					else
					{
						longitudeBak = 0xfffffffe;	
						latitudeBak = 0xfffffffe;	
						altitudeBak = 0xfffe;			
					}
					
					ft_bigdata_info.brak_info.end_longitude = longitudeBak;
					ft_bigdata_info.brak_info.end_latitude = latitudeBak;
					ft_bigdata_info.brak_info.end_speed = brak_end_speed*10;

//					aver_barkdec = (barkcnt ? (sum_barkdec/(float)barkcnt) :0);  //��λm/s2

                    //���ٶ�
                    //aver_barkdec = (brak_startspeed - brak_end_speed) / (((float)canmsgtime - (float)brak_start_time)/100*3.6) ;//?
                    //log_i(LOG_FOTON, "1 brak_startspeed = %f,brak_end_speed = %f,aver_barkdec = %f time %d ",brak_startspeed,brak_end_speed,aver_barkdec,(canmsgtime -brak_start_time)/100);
                    aver_barkdec = (brak_startspeed - brak_end_speed) / ((canmsgtime -brak_start_time)/100);//km/h/s
                    log_i(LOG_FOTON, "2 brak_startspeed = %f,brak_end_speed = %f,aver_barkdec = %f time %d ",brak_startspeed,brak_end_speed,aver_barkdec,(canmsgtime -brak_start_time)/100);

					//���
					//ft_bigdata_info.brak_info.odo = ((float)canmsgtime - (float)brak_start_time)/100.0*((float)brak_startspeed/3.6 - 0.5*aver_barkdec*((float)canmsgtime - (float)brak_start_time)/100.0);
                    //log_i(LOG_FOTON,"odo calc 1 : %d",ft_bigdata_info.brak_info.odo);
                    ft_bigdata_info.brak_info.odo = (unsigned short)((((brak_startspeed + brak_end_speed) * (float)((canmsgtime -brak_start_time)/100))/(3600*2))*1000);//unit : 0.001km
                    log_i(LOG_FOTON,"odo calc 2 : %d",ft_bigdata_info.brak_info.odo);
                    
                    //ft_bigdata_info.brak_info.aver_deceleration = abs((int)(aver_barkdec * 3.6 * 10.0));
                    //ƽ�����ٶ�
                    ft_bigdata_info.brak_info.aver_deceleration = abs((int)(aver_barkdec * 10.0));

      //log_i(LOG_FOTON, "%f,%f,%f,%f",(((float)canmsgtime - (float)brak_start_time)/100),(float)brak_startspeed/3.6,0.5*aver_barkdec*((float)canmsgtime - (float)brak_start_time)/100.0,((float)brak_startspeed/3.6 + 0.5*aver_barkdec*((float)canmsgtime - (float)brak_start_time)/100.0));
      
                    log_i(LOG_FOTON,"brak end  canmsgtime = %d,brak_start_time =%d,start_speed = %d,aver_deceleration = %d,aver_barkdec=%f", canmsgtime,
                         brak_start_time, ft_bigdata_info.brak_info.start_speed, ft_bigdata_info.brak_info.aver_deceleration, aver_barkdec);
   
       			    log_i(LOG_FOTON, "brak end end_longitude = %d,end_latitude = %d,end_speed = %d,odo = %d",ft_bigdata_info.brak_info.end_longitude,ft_bigdata_info.brak_info.end_latitude,
       													ft_bigdata_info.brak_info.end_speed,ft_bigdata_info.brak_info.odo);
       					
                    //bugfix:chensk  �������ƶ�ʱ�Ľ����ٶȴ��ڻ���ڳ�ʼ�ٶȣ����������������ϱ���
                    if (ft_bigdata_info.brak_info.end_speed < ft_bigdata_info.brak_info.start_speed)
                    {
                        ft_bigdata_save_brake(&ft_bigdata_info.brak_info, canmsgtime);  //�ϱ��ƶ�����
                    }
 					
					brakflag = 0;
					sum_barkdec = 0;
					braktime = 0;
					brak_start_time = 0;
					brak_end_speed = 0;	
					barkcnt = 0;
					aver_barkdec = 0;
					brak_startspeed = 0;
				}

				

				//�жϼ���������(����̤�忪��>=30%ʱ)
				if (accpad>=30)
				{
                    acc_dec_cache_data_t  acc_dec_cache_data;	
                    
                    memset(&acc_dec_cache_data,0,sizeof(acc_dec_cache_data_t));

                    if(carType)
					    acc_dec_cache_data.speed = ft_inf->vehi.info[FT_VINF_SPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SPEED]) :0;
					else
					    acc_dec_cache_data.speed = ft_inf->vehi.info[FT_VINF_MSSPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_MSSPEED]) :0;
                    
                    if (gps_get_fix_status() == 2)			//�����λ�ɹ�
					{
						GPS_DATA gpsdata;        
    					gps_get_snap(&gpsdata); 
						longitudeBak =  gpsdata.is_east ?  ft_data_gpsconv(gpsdata.longitude):\
      									(0 - ft_data_gpsconv(gpsdata.longitude));

						latitudeBak  = gpsdata.is_north ? ft_data_gpsconv(gpsdata.latitude):\
        							   (0 - ft_data_gpsconv(gpsdata.latitude));				   
					}
					else
					{
						longitudeBak = 0xfffffffe;	
						latitudeBak = 0xfffffffe;				
					}        

                    acc_dec_cache_data.start_latitude = latitudeBak;
                    acc_dec_cache_data.start_longitude = longitudeBak;
                        
                    foton_enqueue(&acc_queue,&acc_dec_cache_data,1);

                    
                    if ((canmsgtime - accpadtime)< 200 )
                    {
                        sum_acceleration += acceleration;
                        accnt_no_start++;//���Ӽ���
                        //log_e(LOG_FOTON,"sum_acceleration %f accnt_no_start %d",sum_acceleration,accnt_no_start);
                    }
/*
                    log_i(LOG_FOTON, "111 acc_dec_cache_data.start_longitude = %d,acc_dec_cache_data.start_longitude = %d,acc_dec_cache_data.speed = %f sum_acceleration = %f acceleration = %f",\
                    acc_dec_cache_data.start_latitude,acc_dec_cache_data.start_longitude,acc_dec_cache_data.speed,sum_acceleration,acceleration);
*/
					if(accpadtime == 0)
							accpadtime = canmsgtime;
				}
				else
				{
					accpadtime = 0;
					accpadflag = 0;
                    
                    if( (canmsgtime - accpadtime)< 200 )
                    {
                        accnt_no_start = 0;
                        sum_acceleration = 0;
                    }
                    
                    foton_clear_queue(&acc_queue);
				}

				//if (printcnt == 10)
					//log_i(LOG_FOTON, "accpadtime = %d,canmsgtime = %d,accpadflag = %d",accpadtime,canmsgtime,accpadflag);
				

				if (((canmsgtime - accpadtime)>= 200)&&(accpadtime !=0))
				{		
					acc_dec_cache_data_t  acc_dec_cache_data;	
					float speed_tmp2 = 0;

                    if(carType)
					    speed_tmp2 = ft_inf->vehi.info[FT_VINF_SPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SPEED]) :0;
                    else
                        speed_tmp2 = ft_inf->vehi.info[FT_VINF_MSSPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_MSSPEED]) :0;
                    
                    memset(&acc_dec_cache_data,0,sizeof(acc_dec_cache_data_t));
                    
                    foton_dequeue(&acc_queue,&acc_dec_cache_data,1);
			//		log_i(LOG_FOTON, "222 acc_dec_cache_data.start_longitude = %d,acc_dec_cache_data.start_longitude = %d,acc_dec_cache_data.speed = %f",acc_dec_cache_data.start_latitude,acc_dec_cache_data.start_longitude,acc_dec_cache_data.speed);

                    
                    //log_o(LOG_FOTON, "speed_tmp1 = %f,speed_tmp2 = %f,acc = %f",acc_dec_cache_data.speed,speed_tmp2,((speed_tmp2 - acc_dec_cache_data.speed)/3.6/2));
					if ((((speed_tmp2 - acc_dec_cache_data.speed))/2.0 >= 4)&&(speed_tmp2))
					{
						accpadflag = 1;
                        acccnt++;
                        if (acccnt == 1)
                        {
                            RTCTIME timep;
                            log_i(LOG_FOTON, "acc start!!!");
    						memset(&ft_bigdata_info.acc_decele_info,0,sizeof(ft_acc_decele_t));
    						can_get_time(canmsgtime -200, &timep);				
    						bigdata_get_time(&ft_bigdata_info.acc_decele_info.start_time,timep);
    						acc_start_time = canmsgtime -200;
    						
    						log_i(LOG_FOTON, "acc start at %d-%d-%d,%d:%d:%d",ft_bigdata_info.acc_decele_info.start_time.year,ft_bigdata_info.acc_decele_info.start_time.mon,ft_bigdata_info.acc_decele_info.start_time.mday,\
    						ft_bigdata_info.acc_decele_info.start_time.hour,ft_bigdata_info.acc_decele_info.start_time.min,ft_bigdata_info.acc_decele_info.start_time.sec);
    					
    										
    						ft_bigdata_info.acc_decele_info.evt = 0x01; 
 					
    						ft_bigdata_info.acc_decele_info.start_latitude = acc_dec_cache_data.start_latitude;
    						ft_bigdata_info.acc_decele_info.start_longitude = acc_dec_cache_data.start_longitude;
    						acc_start_speed = acc_dec_cache_data.speed;
						
                            ft_bigdata_info.acc_decele_info.max_speed = (ft_bigdata_info.acc_decele_info.max_speed > acc_start_speed) ? ft_bigdata_info.acc_decele_info.max_speed : acc_start_speed;
                                                              
                            ft_bigdata_info.acc_decele_info.min_speed = ((ft_bigdata_info.acc_decele_info.min_speed < acc_start_speed)&&(ft_bigdata_info.acc_decele_info.min_speed != 0)) ? ft_bigdata_info.acc_decele_info.min_speed : acc_start_speed;
						
					    }
                        
					}
					else
					{
						accpadflag = 0;
                        accnt_no_start = 0;
                        sum_acceleration = 0;
					}
					
					if (printcnt == 10)
						log_i(LOG_FOTON, "speed_tmp1 = %f,speed_tmp2 = %f,acc = %f",acc_dec_cache_data.speed,speed_tmp2,((speed_tmp2 - acc_dec_cache_data.speed)/3.6/2));
				}
		
				if (accpadflag == 1)			//�����ٿ�ʼ ���ٳ���ʱ��t��2s��
				{
					
					ft_bigdata_info.acc_decele_info.max_speed = (ft_bigdata_info.acc_decele_info.max_speed > speed) ? ft_bigdata_info.acc_decele_info.max_speed : speed;
					
					ft_bigdata_info.acc_decele_info.min_speed = ((ft_bigdata_info.acc_decele_info.min_speed < speed)&&(ft_bigdata_info.acc_decele_info.min_speed != 0)) ? ft_bigdata_info.acc_decele_info.min_speed : speed;               

                    sum_acceleration += acceleration;
					acc_aver_acceleration = (acccnt+accnt_no_start) ? sum_acceleration/( acccnt + accnt_no_start ) : 0;
					
					log_i(LOG_FOTON, "acceleration = %f,sum_acceleration = %f, acc_start_speed = %f,acc_aver_acceleration = %f",acceleration,sum_acceleration,acc_start_speed,acc_aver_acceleration);
					log_i(LOG_FOTON, "accnt %d accnt_no_start %d ",acccnt,accnt_no_start);
				}
				else
ACCPADEND:		
				if (acccnt) 		 //�����ٽ���
				{
					RTCTIME timep;				
					can_get_time(canmsgtime, &timep);
					bigdata_get_time(&ft_bigdata_info.acc_decele_info.end_time,timep);
					log_i(LOG_FOTON, "acc end at %d-%d-%d,%d:%d:%d",ft_bigdata_info.acc_decele_info.end_time.year,ft_bigdata_info.acc_decele_info.end_time.mon,ft_bigdata_info.acc_decele_info.end_time.mday,\
						ft_bigdata_info.acc_decele_info.end_time.hour,ft_bigdata_info.acc_decele_info.end_time.min,ft_bigdata_info.acc_decele_info.end_time.sec);
					
					if (gps_get_fix_status() == 2)			//�����λ�ɹ�
					{
						GPS_DATA gpsdata;        
    					gps_get_snap(&gpsdata); 
						longitudeBak =  gpsdata.is_east ?  ft_data_gpsconv(gpsdata.longitude):	\
      									(0 - ft_data_gpsconv(gpsdata.longitude));

						latitudeBak  = gpsdata.is_north ? ft_data_gpsconv(gpsdata.latitude):	\
        							   (0 - ft_data_gpsconv(gpsdata.latitude));				   
					}
					else
					{
						longitudeBak = 0xfffffffe;	
						latitudeBak = 0xfffffffe;				
					}
					
					ft_bigdata_info.acc_decele_info.end_latitude = latitudeBak;
					ft_bigdata_info.acc_decele_info.end_longitude = longitudeBak;
					ft_bigdata_info.acc_decele_info.max_speed *=10;
					ft_bigdata_info.acc_decele_info.min_speed *=10;

                    if (((float)canmsgtime - (float)acc_start_time) >0)
					    ft_bigdata_info.acc_decele_info.odo = (float)((canmsgtime - acc_start_time)/100)*((float)acc_start_speed/3.6 + 0.5* acc_aver_acceleration *(float)((canmsgtime - acc_start_time)/100));
					else
                        ft_bigdata_info.acc_decele_info.odo = 0xfe;
/*
					//log_i(LOG_FOTON,"%f ,%f,%f, %f",((float)canmsgtime - (float)acc_start_time)/100,(float)acc_start_speed/3.6, (0.5*acc_aver_acceleration*((float)canmsgtime - (float)acc_start_time)/100),   \
						(((float)canmsgtime - (float)acc_start_time)/100*((float)acc_start_speed/3.6 + 0.5*acc_aver_acceleration*((float)canmsgtime - (float)acc_start_time)/100)));
					
		            //log_e(LOG_FOTON,"((float)canmsgtime - (float)acc_start_time)/100*((float)acc_start_speed/3.6 + 0.5*acc_aver_acceleration*((float)canmsgtime - (float)acc_start_time)/100)");
                    //log_e(LOG_FOTON,"(%f/100*(%f/3.6 + 0.5*%f*(%f)/100)",\
                                        (float)canmsgtime - (float)acc_start_time,(float)acc_start_speed,acc_aver_acceleration,(float)canmsgtime - (float)acc_start_time);
*/
					log_i(LOG_FOTON, "canmsgtime = %d,acc_start_time = %d, acc_start_speed = %f,acc_aver_acceleration = %f",canmsgtime,acc_start_time,acc_start_speed,acc_aver_acceleration);

                    //log_i(LOG_FOTON,"odo1 %f",(((float)canmsgtime - (float)acc_start_time)/100*((float)acc_start_speed/3.6 + 0.5*acc_aver_acceleration*((float)canmsgtime - (float)acc_start_time)/100)));
                    //log_i(LOG_FOTON,"odo2 %f",((float)((canmsgtime - acc_start_time)/100)*((float)acc_start_speed/3.6 + 0.5*acc_aver_acceleration*((float)((canmsgtime - acc_start_time)/100)))));
					log_i(LOG_FOTON, "acc evt = %d,start_longitude = %d,start_latitude = %d, end_longitude =%d,end_latitude = %d,min_speed = %d,max_speed = %d,odo = %d",ft_bigdata_info.acc_decele_info.evt,ft_bigdata_info.acc_decele_info.start_longitude,ft_bigdata_info.acc_decele_info.start_latitude,\
										ft_bigdata_info.acc_decele_info.end_longitude,ft_bigdata_info.acc_decele_info.end_latitude,ft_bigdata_info.acc_decele_info.min_speed,ft_bigdata_info.acc_decele_info.max_speed,ft_bigdata_info.acc_decele_info.odo);
				
					ft_bigdata_save_acc_decele(&ft_bigdata_info.acc_decele_info,canmsgtime);
					
					accpadflag = 0;
					acccnt = 0;
					sum_acceleration = 0;
					acc_aver_acceleration = 0;
					accpadtime = 0;
					foton_clear_queue(&acc_queue);
					acc_start_speed = 0;
					acc_start_time = 0;
                    
                    accnt_no_start = 0;
				}


				//�жϼ���������(�ƶ�״̬Ϊ1)
				if (barkpad == 0x65)
				{
                    acc_dec_cache_data_t  acc_dec_cache_data;

                    memset(&acc_dec_cache_data,0,sizeof(acc_dec_cache_data_t));

                    if(carType)
					    acc_dec_cache_data.speed = ft_inf->vehi.info[FT_VINF_SPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SPEED]) :0;
                    else
                        acc_dec_cache_data.speed = ft_inf->vehi.info[FT_VINF_MSSPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_MSSPEED]) :0;
                    
                    if (gps_get_fix_status() == 2)			//�����λ�ɹ�
					{
						GPS_DATA gpsdata;        
    					gps_get_snap(&gpsdata); 
						longitudeBak =  gpsdata.is_east ?  ft_data_gpsconv(gpsdata.longitude):\
      									(0 - ft_data_gpsconv(gpsdata.longitude));

						latitudeBak  = gpsdata.is_north ? ft_data_gpsconv(gpsdata.latitude):\
        							   (0 - ft_data_gpsconv(gpsdata.latitude));				   

					}
					else
					{
						longitudeBak = 0xfffffffe;	
						latitudeBak = 0xfffffffe;				
					}

                    acc_dec_cache_data.start_latitude = latitudeBak;
                    acc_dec_cache_data.start_longitude = longitudeBak;

                    foton_enqueue(&dec_queue,&acc_dec_cache_data,1);
                    
                    log_i(LOG_FOTON, "acc_dec_cache_data.start_longitude = %d,acc_dec_cache_data.start_longitude = %d,acc_dec_cache_data.speed = %d",acc_dec_cache_data.start_latitude,acc_dec_cache_data.start_longitude,acc_dec_cache_data.speed);                               

					if(deceletime == 0)
							deceletime = canmsgtime;
				}
				else
				{
					deceletime = 0;
					deceleflag = 0;
					foton_clear_queue(&dec_queue);
				}

				if (((canmsgtime - deceletime)>= 200)&&(deceletime !=0))
				{		
					acc_dec_cache_data_t  acc_dec_cache_data;	
					float speed_tmp2 = 0;

                    if(carType)
                        speed_tmp2 = ft_inf->vehi.info[FT_VINF_SPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SPEED]) :0;
                    else
                        speed_tmp2 = ft_inf->vehi.info[FT_VINF_MSSPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_MSSPEED]) :0;
                    
                    memset(&acc_dec_cache_data,0,sizeof(acc_dec_cache_data_t));
                  
                    foton_dequeue(&dec_queue,&acc_dec_cache_data,1);
					
					if ((((speed_tmp2 - acc_dec_cache_data.speed))/2.0 <= -6)&&(speed_tmp2))
					{
						deceleflag = 1;
                        deccnt++;
                        if (deccnt == 1)
    					{
                            RTCTIME timep;
                            memset(&ft_bigdata_info.acc_decele_info,0,sizeof(ft_acc_decele_t));
    						can_get_time(canmsgtime -200, &timep);				
    						bigdata_get_time(&ft_bigdata_info.acc_decele_info.start_time,timep);
    						dec_start_time = canmsgtime -200;
    						log_i(LOG_FOTON, "decele start!!!");

    						log_i(LOG_FOTON, "decele start at %d-%d-%d,%d:%d:%d",ft_bigdata_info.acc_decele_info.start_time.year,ft_bigdata_info.acc_decele_info.start_time.mon,ft_bigdata_info.acc_decele_info.start_time.mday,\
    						ft_bigdata_info.acc_decele_info.start_time.hour,ft_bigdata_info.acc_decele_info.start_time.min,ft_bigdata_info.acc_decele_info.start_time.sec);
    					
    						ft_bigdata_info.acc_decele_info.evt = 0x02; 
    						
                            ft_bigdata_info.acc_decele_info.start_latitude = acc_dec_cache_data.start_latitude;
    						ft_bigdata_info.acc_decele_info.start_longitude = acc_dec_cache_data.start_longitude;
    						dec_start_speed = acc_dec_cache_data.speed;
						
                            ft_bigdata_info.acc_decele_info.max_speed = (ft_bigdata_info.acc_decele_info.max_speed > dec_start_speed) ? ft_bigdata_info.acc_decele_info.max_speed : dec_start_speed;
                                                              
                            ft_bigdata_info.acc_decele_info.min_speed = ((ft_bigdata_info.acc_decele_info.min_speed < dec_start_speed)&&(ft_bigdata_info.acc_decele_info.min_speed != 0)) ? ft_bigdata_info.acc_decele_info.min_speed : dec_start_speed;
		
    						
    					}
                        
					}
					else
					{
						deceleflag = 0;
					}
				}
				
				if (deceleflag == 1)			//�����ٿ�ʼ
				{					
					
					ft_bigdata_info.acc_decele_info.max_speed = (ft_bigdata_info.acc_decele_info.max_speed > speed) ? ft_bigdata_info.acc_decele_info.max_speed : speed;
					
					ft_bigdata_info.acc_decele_info.min_speed = ((ft_bigdata_info.acc_decele_info.min_speed < speed)&&(ft_bigdata_info.acc_decele_info.min_speed != 0)) ? ft_bigdata_info.acc_decele_info.min_speed : speed;

					sum_deceleration += acceleration;
					dec_aver_deceleration = deccnt ? sum_deceleration/deccnt : 0;

					
					log_i(LOG_FOTON, "acceleration = %f,sum_deceleration = %f, dec_start_speed = %f,dec_aver_deceleration = %f",acceleration,sum_deceleration,dec_start_speed,dec_aver_deceleration);
				}
				else
DECPADEND:		if (deccnt)  //�����ٽ���
				{
					RTCTIME timep;				
					can_get_time(canmsgtime, &timep);
					bigdata_get_time(&ft_bigdata_info.acc_decele_info.end_time,timep);
					log_i(LOG_FOTON, "decele end!!!");

					log_i(LOG_FOTON, "decele end at %d-%d-%d,%d:%d:%d",ft_bigdata_info.acc_decele_info.end_time.year,ft_bigdata_info.acc_decele_info.end_time.mon,ft_bigdata_info.acc_decele_info.end_time.mday,\
						ft_bigdata_info.acc_decele_info.end_time.hour,ft_bigdata_info.acc_decele_info.end_time.min,ft_bigdata_info.acc_decele_info.end_time.sec);
					
					
					if (gps_get_fix_status() == 2)			//�����λ�ɹ�
					{
						GPS_DATA gpsdata;        
    					gps_get_snap(&gpsdata); 
						longitudeBak =  gpsdata.is_east ?  ft_data_gpsconv(gpsdata.longitude):\
      									(0 - ft_data_gpsconv(gpsdata.longitude));

						latitudeBak  = gpsdata.is_north ? ft_data_gpsconv(gpsdata.latitude):\
        							   (0 - ft_data_gpsconv(gpsdata.latitude));				   
					}
					else
					{
						longitudeBak = 0xfffffffe;	
						latitudeBak = 0xfffffffe;				
					}
						
					ft_bigdata_info.acc_decele_info.end_latitude = latitudeBak;
					ft_bigdata_info.acc_decele_info.end_longitude = longitudeBak;
					ft_bigdata_info.acc_decele_info.max_speed*=10;
					ft_bigdata_info.acc_decele_info.min_speed*=10;

					if (((float)canmsgtime - (float)dec_start_time) >0)
					    ft_bigdata_info.acc_decele_info.odo = ((float)canmsgtime - (float)dec_start_time)/100*(dec_start_speed/3.6 + 0.5*dec_aver_deceleration*((float)canmsgtime - (float)dec_start_time)/100);
					else
                        
					log_i(LOG_FOTON, "canmsgtime = %d,dec_start_time = %d, dec_start_speed = %f,dec_aver_deceleration = %f",canmsgtime,dec_start_time,dec_start_speed,dec_aver_deceleration);
				
					log_i(LOG_FOTON, "decele evt = %d,start_longitude = %d,start_latitude = %d, end_longitude =%d,end_latitude = %d,min_speed = %d,max_speed = %d,odo = %d",ft_bigdata_info.acc_decele_info.evt,ft_bigdata_info.acc_decele_info.start_longitude,ft_bigdata_info.acc_decele_info.start_latitude,\
										ft_bigdata_info.acc_decele_info.end_longitude,ft_bigdata_info.acc_decele_info.end_latitude,ft_bigdata_info.acc_decele_info.min_speed,ft_bigdata_info.acc_decele_info.max_speed,ft_bigdata_info.acc_decele_info.odo);
				
					ft_bigdata_save_acc_decele(&ft_bigdata_info.acc_decele_info,canmsgtime);
						
					deceleflag = 0;
					deccnt = 0;
					sum_deceleration = 0;
					dec_aver_deceleration = 0;
					foton_clear_queue(&dec_queue);
					deceletime = 0;
					dec_start_time = 0;
					dec_start_speed = 0;
					
				}
				
				if (printcnt == 10)
					printcnt = 0;				
			}
			else if(canmsg[i].type == 'T')		
			{
				int speed_timeout_flag = 0;

                if(carType)
				    speed_timeout_flag = ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_SPEED],FT_BIGDATA_SPEED_TMOUT);
				else
                    speed_timeout_flag = ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_MSSPEED],FT_BIGDATA_SPEED_TMOUT);
                
				if(speed_timeout_flag)   //��������ٱ��ĳ�ʱ
				{
					//if (printcnt == 100)
					//	log_i(LOG_FOTON, "speed msg recv timeout");
				
					if (brakflag == 1)
						goto BARKEND;
					
					if (accpadflag == 1)
						goto ACCPADEND;
					
					if (deceleflag == 1)
						goto DECPADEND;
				}
		
			}
				
			if((canmsg[i].type == 'C') &&(canmsg[i].MsgID == 0x223))//����¶ȱ���
			{
				static int j = 0;
				uint32_t flash_aver_amb_temp = 0;

				if ((charge_heat_amb_flag == 1)||(trip_amb_flag == 1)) 	//��������Ȼ����г̿�ʼ�����ϴ��г̽���ʱ�䲢�Ҽ��ȳ��������ڵ���5Сʱ
				{
				
					log_i(LOG_FOTON, "Recalculate aver_ami_temper now,charge_heat_amb_flag = %d,trip_amb_flag = %d",charge_heat_amb_flag,trip_amb_flag);
					
					if (j<20)
					{
						aver_amb_temper[j].motor_temper = ft_inf->motor[0].info[FT_MINF_MOTTMP] ? dbc_get_signal_curr_value(ft_inf->motor[0].info[FT_MINF_MOTTMP]): 0xffff;	
						aver_amb_temper[j].motor_ctrl_temper = ft_inf->motor[0].info[FT_MINF_MCUTMP] ? dbc_get_signal_curr_value(ft_inf->motor[0].info[FT_MINF_MCUTMP]): 0xffff;
						log_i(LOG_FOTON, " aver_amb_temper[%d].motor_temper = %d,motor_ctrl_temper = %d",j,aver_amb_temper[j].motor_temper,aver_amb_temper[j].motor_ctrl_temper);
									
						j++;
					}
					else
					{
						int m, n = 0;
							
				 		for (m =0;m<16;m++)
						{
							log_i(LOG_FOTON, " aver_amb_temper[%d].motor_temper = %d,motor_ctrl_temper = %d",m,aver_amb_temper[m].motor_temper,aver_amb_temper[m].motor_ctrl_temper);
						
							for (n=m; n<m+5; n++)
							{
								if ((abs(aver_amb_temper[n+1].motor_temper - aver_amb_temper[n].motor_temper) > 2)||(abs(aver_amb_temper[n+1].motor_ctrl_temper - aver_amb_temper[n].motor_ctrl_temper) > 2))
								{

									log_i(LOG_FOTON, " aver_amb_temper[%d].motor_temper = %d,aver_amb_temper[%d].motor_temper = %d",n+1,aver_amb_temper[n+1].motor_temper,n,aver_amb_temper[n].motor_temper);
									log_i(LOG_FOTON, " aver_amb_temper[%d].motor_ctrl_temper = %d,aver_amb_temper[%d].motor_ctrl_temper = %d",n+1,aver_amb_temper[n+1].motor_ctrl_temper,n,aver_amb_temper[n].motor_ctrl_temper);
									log_i(LOG_FOTON, "The temperature difference between 5 consecutive frames  exceed 2 du,continue to the next stitch detection");
									
									break;
								}
								
								if (n == m + 4)
								{
									struct timeval  nowtime;
			
									gettimeofday(&nowtime, NULL);
									
									log_i(LOG_FOTON, "The temperature difference between 5 consecutive frames does not exceed 2 du");
																			
									flash_aver_amb_temp = (aver_amb_temper[m].motor_temper + aver_amb_temper[m].motor_ctrl_temper)/2 +40;

									log_i(LOG_FOTON, "flash_aver_amb_temp = %d,aver_amb_temper[%d].motor_ctrl_temper = %d,motor_ctrl_temper = %d",flash_aver_amb_temp,m,aver_amb_temper[m].motor_temper,aver_amb_temper[m].motor_ctrl_temper);
									
									cfg_set_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME, &nowtime.tv_sec, sizeof(uint32_t));
									cfg_set_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER, &flash_aver_amb_temp, sizeof(uint32_t));

									if (trip_amb_flag == 1)
									{
										BIGDATA_AMB_LOCK2();
										trip_amb_calc_fail_flag = 0;	
										BIGDATA_AMB_UNLOCK2();
									}
									else if (charge_heat_amb_flag == 1)
									{
										BIGDATA_AMB_LOCK1();
										charge_heat_amb_calc_fail_flag = 0;
										BIGDATA_AMB_UNLOCK1();
									}

									goto end;
								}
							}
			
						}

						if (m == 16)
						{
							if (trip_amb_flag == 1)
							{
								BIGDATA_AMB_LOCK2();
								trip_amb_calc_fail_flag = 1;								
								BIGDATA_AMB_UNLOCK2();
							}
							else if (charge_heat_amb_flag == 1)
							{
								BIGDATA_AMB_LOCK1();
								charge_heat_amb_calc_fail_flag = 1;
								BIGDATA_AMB_UNLOCK1();
							}
						}
							
							
						end:
						memset(aver_amb_temper,0,sizeof(ft_aver_amb_temper_t)*20);
						j = 0;
						BIGDATA_AMB_LOCK1();
						charge_heat_amb_flag = 0;
								
						BIGDATA_AMB_UNLOCK1();

						BIGDATA_AMB_LOCK2();
						trip_amb_flag = 0;	
					
						BIGDATA_AMB_UNLOCK2();

					}

				}
                else
                {
                	memset(aver_amb_temper,0,sizeof(ft_aver_amb_temper_t)*20);
					j = 0;
                }
                    
					
			}	
		}
	}
	return 0;
}
#endif
unsigned int carType  = 0;
uint8_t  barkpad = 0;
float  accpad = 0;
float acceleration = 0;
float  speed = 0;
static float last_speed = 0;
static uint32_t last_speed_time = 0;
static uint32_t braktime = 0;		    //�ƶ��ж���Ҫ�ı�־	 
static uint32_t brak_start_time = 0;	//�ƶ���ʼʱ�� 	
static float brak_end_speed = 0;	    //�ƶ������ٶ�
static int barkcnt = 0;
static float sum_barkdec = 0;
static float aver_barkdec = 0;
static float  brak_startspeed = 0;
static uint32_t accpadtime = 0;		    //�������ж���Ҫ�ı�־

static uint32_t acc_start_time = 0;	    //�����ٿ�ʼʱ��
static float acc_aver_acceleration = 0; //������ƽ�����ٶ�    
static float acc_start_speed = 0;		//�����ٿ�ʼ�ٶ�	 
static uint64_t acccnt = 0;
static uint64_t accnt_no_start = 0;
static float dec_aver_deceleration = 0;   	 
static float dec_start_speed = 0;			 
static uint64_t deccnt = 0;
static float sum_deceleration = 0;

static int longitudeBak = 0;
static int latitudeBak  = 0;
static uint16_t altitudeBak  = 0;

static int printcnt = 0;

static ft_aver_amb_temper_t  aver_amb_temper[20] = {{0}};	

static uint64_t canmsgtime = 0;		static float sum_acceleration = 0;

static uint32_t deceletime = 0;				 
						
static uint32_t dec_start_time = 0;			
static int brakflag = 0;
static int accpadflag = 0;			    //�����ٿ�ʼ��־
static int deceleflag = 0;

// λ����Ϣ�ṹ��
typedef struct {
    int longitude;
    int latitude;
    uint16_t altitude;
} PositionData;

// ��ȡλ����Ϣ
static PositionData get_position_data() {
    PositionData pos = {0xfffffffe, 0xfffffffe, 0xfffe};
    if (gps_get_fix_status() == 2) {
        GPS_DATA gpsdata;
        gps_get_snap(&gpsdata);
        pos.longitude = gpsdata.is_east ? ft_data_gpsconv(gpsdata.longitude) : 
                                        (0 - ft_data_gpsconv(gpsdata.longitude));
        pos.latitude = gpsdata.is_north ? ft_data_gpsconv(gpsdata.latitude) : 
                                         (0 - ft_data_gpsconv(gpsdata.latitude));
        pos.altitude = gpsdata.altitude;
    }
    return pos;
}

static void bark_end()
{
	RTCTIME timep;				
	can_get_time(canmsgtime, &timep);
	bigdata_get_time(&ft_bigdata_info.brak_info.end_time,timep);

	log_o(LOG_FOTON, "braking end!!!");
	log_o(LOG_FOTON, "brak end at %d-%d-%d,%d:%d:%d",ft_bigdata_info.brak_info.end_time.year,ft_bigdata_info.brak_info.end_time.mon,ft_bigdata_info.brak_info.end_time.mday,\
		ft_bigdata_info.brak_info.end_time.hour,ft_bigdata_info.brak_info.end_time.min,ft_bigdata_info.brak_info.end_time.sec);

	longitudeBak = get_position_data().longitude;	
	latitudeBak = get_position_data().latitude;	
	altitudeBak = get_position_data().altitude;	
	
	ft_bigdata_info.brak_info.end_longitude = longitudeBak;
	ft_bigdata_info.brak_info.end_latitude = latitudeBak;
	ft_bigdata_info.brak_info.end_speed = brak_end_speed*10;

	//���ٶ�
	//aver_barkdec = (brak_startspeed - brak_end_speed) / (((float)canmsgtime - (float)brak_start_time)/100*3.6) ;//?
	//log_i(LOG_FOTON, "1 brak_startspeed = %f,brak_end_speed = %f,aver_barkdec = %f time %d ",brak_startspeed,brak_end_speed,aver_barkdec,(canmsgtime -brak_start_time)/100);
	aver_barkdec = (brak_startspeed - brak_end_speed) / ((canmsgtime -brak_start_time )/1000);//km/h/s
	log_o(LOG_FOTON, "2 brak_startspeed = %f,brak_end_speed = %f,aver_barkdec = %f time %d ",brak_startspeed,brak_end_speed,aver_barkdec,(canmsgtime -brak_start_time)/1000);

	//���
	//ft_bigdata_info.brak_info.odo = ((float)canmsgtime - (float)brak_start_time)/100.0*((float)brak_startspeed/3.6 - 0.5*aver_barkdec*((float)canmsgtime - (float)brak_start_time)/100.0);
	//log_i(LOG_FOTON,"odo calc 1 : %d",ft_bigdata_info.brak_info.odo);
	ft_bigdata_info.brak_info.odo = (unsigned short)((((brak_startspeed + brak_end_speed) * (float)((canmsgtime -brak_start_time )/1000))/(3600*2))*1000);//unit : 0.001km
	log_o(LOG_FOTON,"odo calc 2 : %d",ft_bigdata_info.brak_info.odo);
	
	//ft_bigdata_info.brak_info.aver_deceleration = abs((int)(aver_barkdec * 3.6 * 10.0));
	//ƽ�����ٶ�
	ft_bigdata_info.brak_info.aver_deceleration = abs((int)(aver_barkdec * 10.0));

	//log_i(LOG_FOTON, "%f,%f,%f,%f",(((float)canmsgtime - (float)brak_start_time)/100),(float)brak_startspeed/3.6,0.5*aver_barkdec*((float)canmsgtime - (float)brak_start_time)/100.0,((float)brak_startspeed/3.6 + 0.5*aver_barkdec*((float)canmsgtime - (float)brak_start_time)/100.0));

	log_o(LOG_FOTON,"brak end  canmsgtime = %d,brak_start_time =%d,start_speed = %d,aver_deceleration = %d,aver_barkdec=%f", canmsgtime,
		brak_start_time, ft_bigdata_info.brak_info.start_speed, ft_bigdata_info.brak_info.aver_deceleration, aver_barkdec);

	log_o(LOG_FOTON, "brak end end_longitude = %d,end_latitude = %d,end_speed = %d,odo = %d",ft_bigdata_info.brak_info.end_longitude,ft_bigdata_info.brak_info.end_latitude,
										ft_bigdata_info.brak_info.end_speed,ft_bigdata_info.brak_info.odo);
		
	//bugfix:chensk  �������ƶ�ʱ�Ľ����ٶȴ��ڻ���ڳ�ʼ�ٶȣ����������������ϱ���
	if (ft_bigdata_info.brak_info.end_speed < ft_bigdata_info.brak_info.start_speed)
	{
		log_o(LOG_FOTON, "up data");
		ft_bigdata_save_brake(&ft_bigdata_info.brak_info, canmsgtime);  //�ϱ��ƶ�����
	}
	
	brakflag = 0;
	sum_barkdec = 0;
	braktime = 0;
	brak_start_time = 0;
	brak_end_speed = 0;	
	barkcnt = 0;
	aver_barkdec = 0;
	brak_startspeed = 0;
}

static void bark_event(float last_speed_bk)
{
	//�ж��ƶ��ϱ�����
	if (barkpad == 0x65)
	{		
		//log_o(LOG_FOTON, "speed(%f) acceleration(%f) %d %d",speed,acceleration,speed >= 10,acceleration <= -0.5); 					
		if (speed >= 10)
		{
			if(acceleration <= -0.5)
			{
				if(braktime == 0)
				{       
					log_o(LOG_FOTON, "OK!!! %d",canmsgtime);                
					braktime = canmsgtime;          //��¼ʱ��
					brak_startspeed = last_speed_bk;//speed; 

					longitudeBak = get_position_data().longitude;	
					latitudeBak = get_position_data().latitude;	
					altitudeBak = get_position_data().altitude;			
				}
			}
			else
			{
				braktime = 0;
			}
			
		}
		else if (speed <= 3)
		{
			braktime = 0;
		}
	}
	else
	{
		braktime = 0;
	}

	if (((canmsgtime - braktime)>= 400)&&(braktime !=0))	   //�ƶ���ʼ	
	{
		RTCTIME timep;	
				
		barkcnt++;
		
		if (barkcnt == 1)
		{
			log_o(LOG_FOTON, "braking start!!!");
			//buffix:chensk �ϱ�ƽ̨�ġ���ʼʱ�䡯Ϊ�ж�Ϊ��Ч�ƶ���ʱ����ǰ��1�루���ϱ��Ŀ�ʼʱ����ж�Ϊ��Ч�ƶ���ʱ����ǰ1s����
			can_get_time(canmsgtime - 1000, &timep);
			memset(&ft_bigdata_info.brak_info,0,sizeof(ft_brak_t));
			bigdata_get_time(&ft_bigdata_info.brak_info.start_time,timep);
			brak_start_time = canmsgtime - 1000;

			log_o(LOG_FOTON, "brak start at %d-%d-%d,%d:%d:%d", ft_bigdata_info.brak_info.start_time.year,
				ft_bigdata_info.brak_info.start_time.mon, ft_bigdata_info.brak_info.start_time.mday, \
				ft_bigdata_info.brak_info.start_time.hour, ft_bigdata_info.brak_info.start_time.min,
				ft_bigdata_info.brak_info.start_time.sec);
						
			brakflag = 1;						
			
			ft_bigdata_info.brak_info.start_longitude = longitudeBak;
			ft_bigdata_info.brak_info.start_latitude = latitudeBak;
			ft_bigdata_info.brak_info.altitude = altitudeBak;
			//		brak_startspeed = speed;
			ft_bigdata_info.brak_info.start_speed = brak_startspeed * 10;
			log_o(LOG_FOTON, "start_longitude = %d,start_latitudeeed = %d,altitude = %d,start_speed = %d",ft_bigdata_info.brak_info.start_longitude,ft_bigdata_info.brak_info.start_latitude,
							ft_bigdata_info.brak_info.altitude,ft_bigdata_info.brak_info.start_speed);

			
		}
		sum_barkdec += acceleration;
		brak_end_speed = speed;		
			
	}
	else if (barkcnt)	//�ƶ�����
	{
		bark_end();
	}
}

static void Rapid_acceleration_end()
{
	RTCTIME timep;				
	can_get_time(canmsgtime, &timep);
	bigdata_get_time(&ft_bigdata_info.acc_decele_info.end_time,timep);
	log_o(LOG_FOTON, "acc end at %d-%d-%d,%d:%d:%d",ft_bigdata_info.acc_decele_info.end_time.year,ft_bigdata_info.acc_decele_info.end_time.mon,ft_bigdata_info.acc_decele_info.end_time.mday,\
		ft_bigdata_info.acc_decele_info.end_time.hour,ft_bigdata_info.acc_decele_info.end_time.min,ft_bigdata_info.acc_decele_info.end_time.sec);
	
	ft_bigdata_info.acc_decele_info.end_latitude = get_position_data().latitude;
	ft_bigdata_info.acc_decele_info.end_longitude = get_position_data().longitude;
	ft_bigdata_info.acc_decele_info.max_speed *=10;
	ft_bigdata_info.acc_decele_info.min_speed *=10;

	if (((float)canmsgtime - (float)acc_start_time) >0)
		ft_bigdata_info.acc_decele_info.odo = (float)((canmsgtime - acc_start_time)/1000)*((float)acc_start_speed/3.6 + 0.5* acc_aver_acceleration *(float)((canmsgtime - acc_start_time)/1000));
	else
		ft_bigdata_info.acc_decele_info.odo = 0xfe;
	log_o(LOG_FOTON, "canmsgtime = %lld,acc_start_time = %d, canmsgtime - acc_start_time = %lld ",canmsgtime,acc_start_time,canmsgtime - acc_start_time);
	log_o(LOG_FOTON, "canmsgtime = %d,acc_start_time = %d, acc_start_speed = %f,acc_aver_acceleration = %f",canmsgtime,acc_start_time,acc_start_speed,acc_aver_acceleration);

	//log_i(LOG_FOTON,"odo1 %f",(((float)canmsgtime - (float)acc_start_time)/100*((float)acc_start_speed/3.6 + 0.5*acc_aver_acceleration*((float)canmsgtime - (float)acc_start_time)/100)));
	//log_i(LOG_FOTON,"odo2 %f",((float)((canmsgtime - acc_start_time)/100)*((float)acc_start_speed/3.6 + 0.5*acc_aver_acceleration*((float)((canmsgtime - acc_start_time)/100)))));
	log_o(LOG_FOTON, "acc evt = %d,start_longitude = %d,start_latitude = %d, end_longitude =%d,end_latitude = %d,min_speed = %d,max_speed = %d,odo = %d",ft_bigdata_info.acc_decele_info.evt,ft_bigdata_info.acc_decele_info.start_longitude,ft_bigdata_info.acc_decele_info.start_latitude,\
						ft_bigdata_info.acc_decele_info.end_longitude,ft_bigdata_info.acc_decele_info.end_latitude,ft_bigdata_info.acc_decele_info.min_speed,ft_bigdata_info.acc_decele_info.max_speed,ft_bigdata_info.acc_decele_info.odo);

	ft_bigdata_save_acc_decele(&ft_bigdata_info.acc_decele_info,canmsgtime);
	
	accpadflag = 0;
	acccnt = 0;
	sum_acceleration = 0;
	acc_aver_acceleration = 0;
	accpadtime = 0;
	foton_clear_queue(&acc_queue);
	acc_start_speed = 0;
	acc_start_time = 0;
	
	accnt_no_start = 0;
}

static void Rapid_acceleration_event()
{
	//�жϼ���������(����̤�忪��>=30%ʱ)
	if (accpad>=30)
	{
		acc_dec_cache_data_t  acc_dec_cache_data;	
		
		memset(&acc_dec_cache_data,0,sizeof(acc_dec_cache_data_t));

		if(carType)
			acc_dec_cache_data.speed = ft_inf->vehi.info[FT_VINF_SPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SPEED]) :0;
		else
			acc_dec_cache_data.speed = ft_inf->vehi.info[FT_VINF_MSSPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_MSSPEED]) :0;		      

		acc_dec_cache_data.start_latitude = get_position_data().latitude;
		acc_dec_cache_data.start_longitude = get_position_data().longitude;
			
		foton_enqueue(&acc_queue,&acc_dec_cache_data,1);

		
		if ((canmsgtime - accpadtime)< 2000 )
		{
			sum_acceleration += acceleration;
			accnt_no_start++;//���Ӽ���
			log_e(LOG_FOTON,"sum_acceleration %f accnt_no_start %d",sum_acceleration,accnt_no_start);
		}
		if(accpadtime == 0)
		{
				accpadtime = canmsgtime;

				log_e(LOG_FOTON,"accpadtime %d ",accpadtime);
		}

	}
	else
	{
		accpadtime = 0;
		accpadflag = 0;
		
		if( (canmsgtime - accpadtime)< 2000 )
		{
			accnt_no_start = 0;
			sum_acceleration = 0;
		}
		
		foton_clear_queue(&acc_queue);
	}


	if (((canmsgtime - accpadtime)>= 2000)&&(accpadtime !=0))
	{		
		acc_dec_cache_data_t  acc_dec_cache_data;	
		float speed_tmp2 = 0;

		if(carType)
			speed_tmp2 = ft_inf->vehi.info[FT_VINF_SPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SPEED]) :0;
		else
			speed_tmp2 = ft_inf->vehi.info[FT_VINF_MSSPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_MSSPEED]) :0;
		
		memset(&acc_dec_cache_data,0,sizeof(acc_dec_cache_data_t));
		
		foton_dequeue(&acc_queue,&acc_dec_cache_data,1);
		//log_o(LOG_FOTON, "222 acc_dec_cache_data.start_longitude = %d,acc_dec_cache_data.start_longitude = %d,acc_dec_cache_data.speed = %f",acc_dec_cache_data.start_latitude,acc_dec_cache_data.start_longitude,acc_dec_cache_data.speed);

		
		//log_o(LOG_FOTON, "speed_tmp1 = %f,speed_tmp2 = %f,acc = %f",acc_dec_cache_data.speed,speed_tmp2,((speed_tmp2 - acc_dec_cache_data.speed))/2.0);
		if ((((speed_tmp2 - acc_dec_cache_data.speed))/2.0 >= 4)&&(speed_tmp2))
		{
			accpadflag = 1;
			acccnt++;
			if (acccnt == 1)
			{
				RTCTIME timep;
				log_o(LOG_FOTON, "acc start!!!");
				memset(&ft_bigdata_info.acc_decele_info,0,sizeof(ft_acc_decele_t));
				can_get_time(canmsgtime -2000, &timep);				
				bigdata_get_time(&ft_bigdata_info.acc_decele_info.start_time,timep);
				acc_start_time = canmsgtime -2000;
				
				log_o(LOG_FOTON, "acc start at %d-%d-%d,%d:%d:%d",ft_bigdata_info.acc_decele_info.start_time.year,ft_bigdata_info.acc_decele_info.start_time.mon,ft_bigdata_info.acc_decele_info.start_time.mday,\
				ft_bigdata_info.acc_decele_info.start_time.hour,ft_bigdata_info.acc_decele_info.start_time.min,ft_bigdata_info.acc_decele_info.start_time.sec);
			
								
				ft_bigdata_info.acc_decele_info.evt = 0x01; 
		
				ft_bigdata_info.acc_decele_info.start_latitude = acc_dec_cache_data.start_latitude;
				ft_bigdata_info.acc_decele_info.start_longitude = acc_dec_cache_data.start_longitude;
				acc_start_speed = acc_dec_cache_data.speed;
				log_o(LOG_FOTON, "acc_start_speed = %f,%f",acc_start_speed,ft_bigdata_info.acc_decele_info.min_speed );
				ft_bigdata_info.acc_decele_info.max_speed = (ft_bigdata_info.acc_decele_info.max_speed > acc_start_speed) ? ft_bigdata_info.acc_decele_info.max_speed : acc_start_speed;
												
				ft_bigdata_info.acc_decele_info.min_speed = ((ft_bigdata_info.acc_decele_info.min_speed < acc_start_speed)&&(ft_bigdata_info.acc_decele_info.min_speed != 0)) ? ft_bigdata_info.acc_decele_info.min_speed : acc_start_speed;
			
			}
			
		}
		else
		{
			log_e(LOG_FOTON, "speed_tmp1 = %f,speed_tmp2 = %f,acc = %f",acc_dec_cache_data.speed,speed_tmp2,((speed_tmp2 - acc_dec_cache_data.speed))/2.0);
			accpadflag = 0;
			accnt_no_start = 0;
			sum_acceleration = 0;
		}
		
		if (printcnt == 10)
			log_o(LOG_FOTON, "speed_tmp1 = %f,speed_tmp2 = %f,acc = %f",acc_dec_cache_data.speed,speed_tmp2,((speed_tmp2 - acc_dec_cache_data.speed)/3.6/2));
	}

	if (accpadflag == 1)			//�����ٿ�ʼ ���ٳ���ʱ��t��2s��
	{
		
		ft_bigdata_info.acc_decele_info.max_speed = (ft_bigdata_info.acc_decele_info.max_speed > speed) ? ft_bigdata_info.acc_decele_info.max_speed : speed;
		
		ft_bigdata_info.acc_decele_info.min_speed = ((ft_bigdata_info.acc_decele_info.min_speed < speed)&&(ft_bigdata_info.acc_decele_info.min_speed != 0)) ? ft_bigdata_info.acc_decele_info.min_speed : speed;               

		sum_acceleration += acceleration;
		acc_aver_acceleration = (acccnt+accnt_no_start) ? sum_acceleration/( acccnt + accnt_no_start ) : 0;
		
		log_i(LOG_FOTON, "acceleration = %f,sum_acceleration = %f, acc_start_speed = %f,acc_aver_acceleration = %f",acceleration,sum_acceleration,acc_start_speed,acc_aver_acceleration);
		log_o(LOG_FOTON, "accnt %d accnt_no_start %d ",acccnt,accnt_no_start);
	}
	else if (acccnt) 		 //�����ٽ���
	{
		Rapid_acceleration_end();
	}

}

static void  Rapid_deceleration_end()
{
	RTCTIME timep;				
	can_get_time(canmsgtime, &timep);
	bigdata_get_time(&ft_bigdata_info.acc_decele_info.end_time,timep);
	log_o(LOG_FOTON, "decele end!!! %lld",canmsgtime - dec_start_time);

	log_o(LOG_FOTON, "decele end at %d-%d-%d,%d:%d:%d",ft_bigdata_info.acc_decele_info.end_time.year,ft_bigdata_info.acc_decele_info.end_time.mon,ft_bigdata_info.acc_decele_info.end_time.mday,\
		ft_bigdata_info.acc_decele_info.end_time.hour,ft_bigdata_info.acc_decele_info.end_time.min,ft_bigdata_info.acc_decele_info.end_time.sec);
		
	ft_bigdata_info.acc_decele_info.end_latitude = get_position_data().latitude;
	ft_bigdata_info.acc_decele_info.end_longitude = get_position_data().longitude;
	ft_bigdata_info.acc_decele_info.max_speed*=10;
	ft_bigdata_info.acc_decele_info.min_speed*=10;

	if (((float)canmsgtime - (float)dec_start_time) >0)
		ft_bigdata_info.acc_decele_info.odo = ((float)canmsgtime - (float)dec_start_time )/1000*(dec_start_speed/3.6 + 0.5*dec_aver_deceleration*((float)canmsgtime - (float)dec_start_time )/1000);
	else
		
	log_o(LOG_FOTON, "canmsgtime = %d,dec_start_time = %d, dec_start_speed = %f,dec_aver_deceleration = %f",canmsgtime,dec_start_time,dec_start_speed,dec_aver_deceleration);

	log_o(LOG_FOTON, "decele evt = %d,start_longitude = %d,start_latitude = %d, end_longitude =%d,end_latitude = %d,min_speed = %d,max_speed = %d,odo = %d",ft_bigdata_info.acc_decele_info.evt,ft_bigdata_info.acc_decele_info.start_longitude,ft_bigdata_info.acc_decele_info.start_latitude,\
						ft_bigdata_info.acc_decele_info.end_longitude,ft_bigdata_info.acc_decele_info.end_latitude,ft_bigdata_info.acc_decele_info.min_speed,ft_bigdata_info.acc_decele_info.max_speed,ft_bigdata_info.acc_decele_info.odo);

	ft_bigdata_save_acc_decele(&ft_bigdata_info.acc_decele_info,canmsgtime);
		
	deceleflag = 0;
	deccnt = 0;
	sum_deceleration = 0;
	dec_aver_deceleration = 0;
	foton_clear_queue(&dec_queue);
	deceletime = 0;
	dec_start_time = 0;
	dec_start_speed = 0;
		
}

static void  Rapid_deceleration_event()
{
	//�жϼ���������(�ƶ�״̬Ϊ1)
	if (barkpad == 0x65)
	{
		acc_dec_cache_data_t  acc_dec_cache_data;

		memset(&acc_dec_cache_data,0,sizeof(acc_dec_cache_data_t));

		if(carType)
			acc_dec_cache_data.speed = ft_inf->vehi.info[FT_VINF_SPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SPEED]) :0;
		else
			acc_dec_cache_data.speed = ft_inf->vehi.info[FT_VINF_MSSPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_MSSPEED]) :0;
		
		acc_dec_cache_data.start_latitude = get_position_data().latitude;
		acc_dec_cache_data.start_longitude = get_position_data().longitude;

		foton_enqueue(&dec_queue,&acc_dec_cache_data,1);
		
		//log_o(LOG_FOTON, "longitude = %d,longitude = %d,acc_dec_cache_data.speed = %f",acc_dec_cache_data.start_latitude,acc_dec_cache_data.start_longitude,acc_dec_cache_data.speed);                               

		if(deceletime == 0)
				deceletime = canmsgtime;
	}
	else
	{
		deceletime = 0;
		deceleflag = 0;
		foton_clear_queue(&dec_queue);
	}

	if (((canmsgtime - deceletime)>= 2000)&&(deceletime !=0))
	{		
		acc_dec_cache_data_t  acc_dec_cache_data;	
		float speed_tmp2 = 0;

		if(carType)
			speed_tmp2 = ft_inf->vehi.info[FT_VINF_SPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SPEED]) :0;
		else
			speed_tmp2 = ft_inf->vehi.info[FT_VINF_MSSPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_MSSPEED]) :0;
		
		memset(&acc_dec_cache_data,0,sizeof(acc_dec_cache_data_t));
	
		foton_dequeue(&dec_queue,&acc_dec_cache_data,1);
		
		if ((((speed_tmp2 - acc_dec_cache_data.speed))/2.0 <= -6)&&(speed_tmp2))
		{
			deceleflag = 1;
			deccnt++;
			if (deccnt == 1)
			{
				RTCTIME timep;
				memset(&ft_bigdata_info.acc_decele_info,0,sizeof(ft_acc_decele_t));
				can_get_time(canmsgtime -2000, &timep);				
				bigdata_get_time(&ft_bigdata_info.acc_decele_info.start_time,timep);
				dec_start_time = canmsgtime -2000;
				log_o(LOG_FOTON, "decele start!!!");

				log_o(LOG_FOTON, "decele start at %d-%d-%d,%d:%d:%d",ft_bigdata_info.acc_decele_info.start_time.year,ft_bigdata_info.acc_decele_info.start_time.mon,ft_bigdata_info.acc_decele_info.start_time.mday,\
				ft_bigdata_info.acc_decele_info.start_time.hour,ft_bigdata_info.acc_decele_info.start_time.min,ft_bigdata_info.acc_decele_info.start_time.sec);
			
				ft_bigdata_info.acc_decele_info.evt = 0x02; 
				
				ft_bigdata_info.acc_decele_info.start_latitude = acc_dec_cache_data.start_latitude;
				ft_bigdata_info.acc_decele_info.start_longitude = acc_dec_cache_data.start_longitude;
				dec_start_speed = acc_dec_cache_data.speed;
			
				ft_bigdata_info.acc_decele_info.max_speed = (ft_bigdata_info.acc_decele_info.max_speed > dec_start_speed) ? ft_bigdata_info.acc_decele_info.max_speed : dec_start_speed;
												
				ft_bigdata_info.acc_decele_info.min_speed = ((ft_bigdata_info.acc_decele_info.min_speed < dec_start_speed)&&(ft_bigdata_info.acc_decele_info.min_speed != 0)) ? ft_bigdata_info.acc_decele_info.min_speed : dec_start_speed;

				
			}
			
		}
		else
		{
			deceleflag = 0;
		}
	}
	
	if (deceleflag == 1)			//�����ٿ�ʼ
	{					
		
		ft_bigdata_info.acc_decele_info.max_speed = (ft_bigdata_info.acc_decele_info.max_speed > speed) ? ft_bigdata_info.acc_decele_info.max_speed : speed;
		
		ft_bigdata_info.acc_decele_info.min_speed = ((ft_bigdata_info.acc_decele_info.min_speed < speed)&&(ft_bigdata_info.acc_decele_info.min_speed != 0)) ? ft_bigdata_info.acc_decele_info.min_speed : speed;

		sum_deceleration += acceleration;
		dec_aver_deceleration = deccnt ? sum_deceleration/deccnt : 0;

		
		log_o(LOG_FOTON, "acceleration = %f,sum_deceleration = %f, dec_start_speed = %f,dec_aver_deceleration = %f",acceleration,sum_deceleration,dec_start_speed,dec_aver_deceleration);
	}
	else if (deccnt)  //�����ٽ���
	{
		Rapid_deceleration_end();
	}
}

static void motor_temperature_event()
{
	static int j = 0;
	uint32_t flash_aver_amb_temp = 0;

	if ((charge_heat_amb_flag == 1)||(trip_amb_flag == 1)) 	//��������Ȼ����г̿�ʼ�����ϴ��г̽���ʱ�䲢�Ҽ��ȳ��������ڵ���5Сʱ
	{
		log_o(LOG_FOTON, "Recalculate aver_ami_temper now,charge_heat_amb_flag = %d,trip_amb_flag = %d",charge_heat_amb_flag,trip_amb_flag);
		if (j<20)
		{
			aver_amb_temper[j].motor_temper = ft_inf->motor[0].info[FT_MINF_MOTTMP] ? dbc_get_signal_curr_value(ft_inf->motor[0].info[FT_MINF_MOTTMP]): 0xffff;	
			aver_amb_temper[j].motor_ctrl_temper = ft_inf->motor[0].info[FT_MINF_MCUTMP] ? dbc_get_signal_curr_value(ft_inf->motor[0].info[FT_MINF_MCUTMP]): 0xffff;
			log_i(LOG_FOTON, " aver_amb_temper[%d].motor_temper = %d,motor_ctrl_temper = %d",j,aver_amb_temper[j].motor_temper,aver_amb_temper[j].motor_ctrl_temper);
						
			j++;
		}
		else
		{
			int m, n = 0;		
			for (m =0;m<16;m++)
			{
				log_i(LOG_FOTON, " aver_amb_temper[%d].motor_temper = %d,motor_ctrl_temper = %d",m,aver_amb_temper[m].motor_temper,aver_amb_temper[m].motor_ctrl_temper);
			
				for (n=m; n<m+5; n++)
				{
					if ((abs(aver_amb_temper[n+1].motor_temper - aver_amb_temper[n].motor_temper) > 2)||(abs(aver_amb_temper[n+1].motor_ctrl_temper - aver_amb_temper[n].motor_ctrl_temper) > 2))
					{

						log_o(LOG_FOTON, " aver_amb_temper[%d].motor_temper = %d,aver_amb_temper[%d].motor_temper = %d",n+1,aver_amb_temper[n+1].motor_temper,n,aver_amb_temper[n].motor_temper);
						log_o(LOG_FOTON, " aver_amb_temper[%d].motor_ctrl_temper = %d,aver_amb_temper[%d].motor_ctrl_temper = %d",n+1,aver_amb_temper[n+1].motor_ctrl_temper,n,aver_amb_temper[n].motor_ctrl_temper);
						log_o(LOG_FOTON, "The temperature difference between 5 consecutive frames  exceed 2 du,continue to the next stitch detection");
						
						break;
					}
					
					if (n == m + 4)
					{
						struct timeval  nowtime;

						gettimeofday(&nowtime, NULL);
						
						log_o(LOG_FOTON, "The temperature difference between 5 consecutive frames does not exceed 2 du");
																
						flash_aver_amb_temp = (aver_amb_temper[m].motor_temper + aver_amb_temper[m].motor_ctrl_temper)/2 +40;

						log_o(LOG_FOTON, "flash_aver_amb_temp = %d,aver_amb_temper[%d].motor_ctrl_temper = %d,motor_ctrl_temper = %d",flash_aver_amb_temp,m,aver_amb_temper[m].motor_temper,aver_amb_temper[m].motor_ctrl_temper);
						
						cfg_set_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME, &nowtime.tv_sec, sizeof(uint32_t));
						cfg_set_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER, &flash_aver_amb_temp, sizeof(uint32_t));

						if (trip_amb_flag == 1)
						{
							BIGDATA_AMB_LOCK2();
							trip_amb_calc_fail_flag = 0;	
							BIGDATA_AMB_UNLOCK2();
						}
						else if (charge_heat_amb_flag == 1)
						{
							BIGDATA_AMB_LOCK1();
							charge_heat_amb_calc_fail_flag = 0;
							BIGDATA_AMB_UNLOCK1();
						}

						goto end;
					}
				}

			}

			if (m == 16)
			{
				if (trip_amb_flag == 1)
				{
					BIGDATA_AMB_LOCK2();
					trip_amb_calc_fail_flag = 1;								
					BIGDATA_AMB_UNLOCK2();
				}
				else if (charge_heat_amb_flag == 1)
				{
					BIGDATA_AMB_LOCK1();
					charge_heat_amb_calc_fail_flag = 1;
					BIGDATA_AMB_UNLOCK1();
				}
			}
				
				
			end:
			memset(aver_amb_temper,0,sizeof(ft_aver_amb_temper_t)*20);
			j = 0;
			BIGDATA_AMB_LOCK1();
			charge_heat_amb_flag = 0;
					
			BIGDATA_AMB_UNLOCK1();

			BIGDATA_AMB_LOCK2();
			trip_amb_flag = 0;	
		
			BIGDATA_AMB_UNLOCK2();

		}

	}
	else
	{
		memset(aver_amb_temper,0,sizeof(ft_aver_amb_temper_t)*20);
		j = 0;
	}
}

static int dbccb_ft_big_data_dbc_cb(int event, long arg1, long arg2)
{
    int ret = 0;
    switch (event)
    {
        case DBC_EVENT_RELOAD:
		{

		}
			break;

        case DBC_EVENT_FINISHED:
		{

		}
            break;

        case DBC_EVENT_DEFINE:
		{

		}
            break;

        case DBC_EVENT_SURFIX:
		{

		}
            break;
        case DBC_EVENT_CANTAG:
            {
                static uint64_t s_time = 0;
				static uint64_t time_10ms = 0;
                uint64_t cur_time;
				int speed_timeout_flag = 0;

                cur_time = *((uint64_t *)arg1);
                if (0 == s_time)
                {
                    s_time = cur_time;
                    INFOR("s_time is 0,get uptime:%" PRIu64, s_time);
                }

				if (((cur_time - s_time) >= 100)) //100ms
                {
                    s_time = cur_time;

					if(bigdata_carspeed_type())
						speed_timeout_flag = ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_SPEED],FT_BIGDATA_SPEED_TMOUT);
					else
						speed_timeout_flag = ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_MSSPEED],FT_BIGDATA_SPEED_TMOUT);
					
					if(speed_timeout_flag)    //��������ٱ��ĳ�ʱ
					{
						//if (printcnt == 100)
						//	log_i(LOG_FOTON, "speed msg recv timeout");
					
						if (brakflag == 1)
							bark_end();
						
						if (accpadflag == 1)
							Rapid_acceleration_end();
						
						if (deceleflag == 1)
							Rapid_deceleration_end();
					}

					motor_temperature_event();
                }

				if (((cur_time - time_10ms) >= 10)) //10ms
                {
                    time_10ms = cur_time;
					canmsgtime = time_10ms;
                }
 
            }
            break;


        case DBC_EVENT_UPDATE:
        {
			//int i = 0;					
			const dbcsig_t *canmsg;
            canmsg = dbc_getsig((int)arg1);

			carType = bigdata_carspeed_type();
			//log_o(LOG_FOTON, "dbc_car_type:carType(%u) %x %d", carType, canmsg->message->can_id,(canmsg->message->can_id == 0x98FF12EF ||(canmsg->message->can_id == 0x214)) && (carType == 1));

			//log_o(LOG_FOTON, "id(%X) carType(%d) arg2(%lld)", canmsg->message->can_id, carType, arg2);
			//arg2����can��������
			// for(i=0; i<arg2; i++)
			// {
				if((canmsg->message->can_id == 0x98FF12EF ||(canmsg->message->can_id == 0x214 )  ||(canmsg->message->can_id == 0x212 )||(canmsg->message->can_id == 0x210 )) 
				   && (carType == 1) )
				{
					barkpad = ft_inf->vehi.info[FT_VINF_BRKPAD] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_BRKPAD],FT_BIGDATA_SPEED_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BRKPAD]) :0x0): 0x0;

					accpad = ft_inf->vehi.info[FT_VINF_ACCPAD] ? (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ACCPAD],FT_BIGDATA_SPEED_TMOUT) ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ACCPAD]) :0x0): 0x0;

					if(carType)
					{
						speed = ft_inf->vehi.info[FT_VINF_SPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SPEED]) :0;
						//canmsgtime = ft_inf->vehi.info[FT_VINF_SPEED] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_SPEED])  : 0;
					}
					else
					{
						speed = ft_inf->vehi.info[FT_VINF_MSSPEED] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_MSSPEED]) :0;
						//canmsgtime = ft_inf->vehi.info[FT_VINF_MSSPEED] ? dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_MSSPEED])  : 0;
					}

					if ((last_speed_time !=0)&&(last_speed !=0))
						acceleration = ((float)canmsgtime-(float)last_speed_time) ? ((speed - last_speed)/3.6)/(canmsgtime-last_speed_time) *1000.0 : 0;
					else
						acceleration = 0;

					//log_o(LOG_FOTON, " D(%f) time_D(%d)", ((speed - last_speed)/3.6),(canmsgtime-last_speed_time)  );
					printcnt ++;

					// if(printcnt > 5)	
					// {
					// 	printcnt = 0;
					// 	log_o(LOG_FOTON, "accpad(%f) speed(%f) acceleration(%f) canmsgtime(%d) uptime(%d)", 
					// 	accpad,
					// 	speed,
					// 	acceleration,
					// 	canmsgtime,
					// 	dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_SPEED]));
					// }

					float last_speed_bk = last_speed;
					last_speed = speed;	
					last_speed_time = canmsgtime;
					if( (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_SPEED],FT_BIGDATA_SPEED_TMOUT))  &&
					    (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ACCPAD],FT_BIGDATA_SPEED_TMOUT)))
						{
					Rapid_acceleration_event();
						}
					if( (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_SPEED],FT_BIGDATA_SPEED_TMOUT))  &&
					    (!ft_bigdata_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_BRKPAD],FT_BIGDATA_SPEED_TMOUT)))
						{
							bark_event(last_speed_bk);
					Rapid_deceleration_event();
						}
					
					if (printcnt == 10)
						printcnt = 0;				
				}
					
				if(canmsg->message->can_id == 0x223)//����¶ȱ���
				{
					//motor_temperature_event();			
				}	

			//}	
			
        }
			break;
        default:
            break;
    }

    return ret;
}
DECLARE_DBCCB(ft_big_data_dbc_cb);


static int ft_bigdata_shell_setaverambtemper(int argc, const const char **argv)
{
	uint32_t temper;

	if (argc != 1 || sscanf(argv[0], "%u", &temper) != 1)
	{
		shellprintf(" usage: ftsetaverambtemper <temper>\r\n");
		return -1;
	}

    if (cfg_set_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER, &temper, sizeof(temper)))
    {
        log_e(LOG_FOTON, "save setaverambtemper failed");
        return -1;
    }


	return 0;
}


static int ft_bigdata_shell_setaverambtempertime(int argc, const const char **argv)
{
	uint32_t time;

	if (argc != 1 || sscanf(argv[0], "%u", &time) != 1)
	{
		shellprintf(" usage: ftsetaverambtempertime <time>\r\n");
		return -1;
	}

	if (cfg_set_para(CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME, &time, sizeof(time)))
	{
		log_e(LOG_FOTON, "save setaverambtempertime failed");
		return -1;
	}


	return 0;
}

static int ft_bigdata_shell_setaverambtemperintv(int argc, const const char **argv)
{
	uint16_t intv;

	if (argc != 1 || sscanf(argv[0], "%hu", &intv) != 1)
	{
		shellprintf(" usage: ftsetaverambtemperintv <intv>\r\n");
		return -1;
	}

	if (cfg_set_para(CFG_ITEM_FTBIGDATA_AVER_AMB_INTV, &intv, sizeof(intv)))
	{
		log_e(LOG_FOTON, "save ftsetaverambtemperintv failed");
		return -1;
	}
	averambtemperintv = intv;


	return 0;
}

static int ft_bigdata_shell_settripaverambtemperintv(int argc, const const char **argv)
{
	uint16_t intv;

	if (argc != 1 || sscanf(argv[0], "%hu", &intv) != 1)
	{
		shellprintf(" usage: ftsettripaverambtemperintv <intv>\r\n");
		return -1;
	}

	if (cfg_set_para(CFG_ITEM_FTBIGDATA_TRIP_AVER_AMB_INTV, &intv, sizeof(intv)))
	{
		log_e(LOG_FOTON, "save ftsettripaverambtemperintv failed");
		return -1;
	}
	tripaverambtemperintv = intv;


	return 0;
}


static int ft_bigdata_shell_settripintv(int argc, const const char **argv)
{
	uint16_t intv;

	if (argc != 1 || sscanf(argv[0], "%hu", &intv) != 1)
	{
		shellprintf(" usage: ftsettripintv <intv>\r\n");
		return -1;
	}

	if (cfg_set_para(CFG_ITEM_FTBIGDATA_TRIPINTV, &intv, sizeof(intv)))
	{
		log_e(LOG_FOTON, "save ftsettripintv failed");
		return -1;
	}
	
	tripintv = intv;


	return 0;
}

static int ft_bigdata_shell_setnoreportdatatm(int argc, const const char **argv)
{
	uint16_t tm;

	if (argc != 1 || sscanf(argv[0], "%hu", &tm) != 1)
	{
		shellprintf(" usage: ftsetnoreportdatatm <tm>\r\n");
		return -1;
	}

	if (cfg_set_para(CFG_ITEM_FTBIGDATA_NO_REPOTR_DATA_TIME, &tm, sizeof(tm)))
	{
		log_e(LOG_FOTON, "save ftsetnoreportdatatm failed");
		return -1;
	}
	
	no_report_data_time = tm;

	return 0;
}



int ft_bigdata_init(INIT_PHASE phase)
{
    int ret = 0,i;

    switch (phase)
    {
        case INIT_PHASE_INSIDE:
			
			list_init(&ft_bigdata_realtm_lst);
            list_init(&ft_bigdata_delay_lst);
            list_init(&ft_bigdata_trans_lst);
            list_init(&ft_bigdata_free_lst);

            for (i = 0; i < FT_MAX_BIGDATA_NODE; i++)
            {
                list_insert_before(&ft_bigdata_free_lst, &ft_bigdatamem[i].link);
            }
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
            {
				uint32_t cfglen;
                int res = 0;
				if ((res =ft_bigdata_cache_load_info(&ft_bigdata_index_r, &ft_bigdata_index_w)) != 0)
                {
                    log_e(LOG_FOTON, "load cache_info fail");
                    if(res < 0)
                    {
                        ft_bigdata_index_get_flag = 1;
                    }
                }

				ret |= can_register_callback(ft_big_data_can_cb);

				ret |= shell_cmd_register("ftsetaverambtemper", ft_bigdata_shell_setaverambtemper, "set FOTON Bigdata average ambient temperature value ");
				ret |= shell_cmd_register("ftsetaverambtempertime", ft_bigdata_shell_setaverambtempertime, "set FOTON Bigdata average ambient temperature time ");

				ret |= shell_cmd_register("ftsetaverambtemperintv", ft_bigdata_shell_setaverambtemperintv, "set FOTON Bigdata average ambient temperature interval ");
				ret |= shell_cmd_register("ftsettripaverambtemperintv", ft_bigdata_shell_settripaverambtemperintv, "set FOTON Bigdata trip average ambient temperature interval ");			
				
				ret |= shell_cmd_register("ftsettripintv", ft_bigdata_shell_settripintv, "set FOTON Bigdata Trip interval ");

                ret |= shell_cmd_register("ftsetnoreportdatatm", ft_bigdata_shell_setnoreportdatatm, "set FOTON Bigdata no report data tm ");            

				cfglen = sizeof(averambtemperintv);
				cfg_get_para(CFG_ITEM_FTBIGDATA_AVER_AMB_INTV, &averambtemperintv, &cfglen);
				
				if(averambtemperintv == 0)
				{
			       	averambtemperintv = 5*3600;
					if (cfg_set_para(CFG_ITEM_FTBIGDATA_AVER_AMB_INTV, &averambtemperintv,sizeof(averambtemperintv)))
			        {
			            log_e(LOG_FOTON, "set FOTON Bigdata average ambient temperature interval failed");
			        }
				}

				cfglen = sizeof(tripaverambtemperintv);
				cfg_get_para(CFG_ITEM_FTBIGDATA_TRIP_AVER_AMB_INTV, &tripaverambtemperintv, &cfglen);
				
				if(tripaverambtemperintv == 0)
				{
					tripaverambtemperintv = 5*3600;
					if (cfg_set_para(CFG_ITEM_FTBIGDATA_TRIP_AVER_AMB_INTV, &tripaverambtemperintv,sizeof(tripaverambtemperintv)))
					{
						log_e(LOG_FOTON, "set FOTON Bigdata trip average ambient temperature interval failed");
					}
				}

				
				cfglen = sizeof(tripintv);
				cfg_get_para(CFG_ITEM_FTBIGDATA_TRIPINTV, &tripintv, &cfglen);
				
				if(tripintv == 0)
				{
			       	tripintv = 1800;
					if (cfg_set_para(CFG_ITEM_FTBIGDATA_TRIPINTV, &tripintv,sizeof(tripintv)))
			        {
			            log_e(LOG_FOTON, "set FOTON Bigdata Trip interval failed");
			        }
				}

				cfglen = sizeof(tripintv);
				cfg_get_para(CFG_ITEM_FTBIGDATA_TRIPINTV, &tripintv, &cfglen);
				
				if(no_report_data_time == 0)
				{
			       	no_report_data_time = 5*60;
					if (cfg_set_para(CFG_ITEM_FTBIGDATA_NO_REPOTR_DATA_TIME, &no_report_data_time,sizeof(no_report_data_time)))
			        {
			            log_e(LOG_FOTON, "set FOTON Bigdata no report data tm failed");
			        }
				}

				
                break;
            }
    }

    return ret;
}

void ft_bigdata_put_back(ft_bigdata_pack_t *pack)
{
    BIGDAT_LOCK();
    list_insert_after(pack->list, &pack->link);
    BIGDAT_UNLOCK();
}

void ft_bigdata_put_send(ft_bigdata_pack_t *pack)
{
    BIGDAT_LOCK();
    list_insert_before(&ft_bigdata_trans_lst, &pack->link);
    BIGDAT_UNLOCK();
}

void ft_bigdata_ack_pack(void)
{
    list_t *node;

    BIGDAT_LOCK();

    if ((node = list_get_first(&ft_bigdata_trans_lst)) != NULL)
    {
        list_insert_before(&ft_bigdata_free_lst, node);
    }

    BIGDAT_UNLOCK();
}


ft_bigdata_pack_t *ft_bigdata_get_pack(void)
{
    list_t *node;

    BIGDAT_LOCK();

    if ((node = list_get_first(&ft_bigdata_realtm_lst)) == NULL)
    {
        if( can_get_active_st() )
        {
            if (list_empty(&ft_bigdata_delay_lst))
            {
                ft_bigdata_cache_load();
            }

         //   node = ft_emerg ? list_get_last(&ft_delay_lst) : list_get_first(&ft_delay_lst);
         	node = list_get_last(&ft_bigdata_delay_lst);
         }
    }

    BIGDAT_UNLOCK();

    return node == NULL ? NULL : list_entry(node, ft_bigdata_pack_t, link);
}

int ft_bigdata_nosending(void)
{
    int ret;

    BIGDAT_LOCK();
    ret = list_empty(&ft_bigdata_trans_lst);
    BIGDAT_UNLOCK();
    return ret;
}





