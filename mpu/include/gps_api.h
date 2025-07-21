/****************************************************************
file:         gps_api.h
description:  the header file of ser_api definition
date:         2016/9/22
author        jinjun
****************************************************************/

#ifndef __GPS_API_H__
#define __GPS_API_H__

#include "mid_def.h"
#include "init.h"

/* GNSS Type */
typedef enum GPS_TYPE
{
    GNSS_EXTERNAL = 0,
    GNSS_4G_MODULE,
} GPS_TYPE;

#define  GNSS_TYPE_SEL  1
#define  GNSS_UPLOAD_SATELLITE_NUM_MAX      4

#if     GNSS_TYPE_SEL
    #define GNSS_TYPE    GNSS_4G_MODULE
#else
    #define GNSS_TYPE    GNSS_EXTERNAL
#endif

typedef enum GPS_ERROR_CODE
{
    GPS_INIT_FAILED = (MPU_MID_GPS << 16) | 0x01,
    GPS_OPEN_FAILED,
    GPS_INVALID_MSG,
    GPS_INVALID_CS,
    GPS_INVALID_PARAMETER,
    GPS_CREATE_TIMER_FAILED,
    GPS_GET_DISTANCE_FAILED,
    GPS_INVALID_DISTANCE_LEN,
} GPS_ERROR_CODE;

#define GPS_TIMEOUT_4S                  (4000)           // 4S
#define GPS_LOSS_LOCK_TIMEOUT           (300000)         // 300S

#define GPS_GNTYPE_TIMEOUT_5S           (5000)

typedef enum GPS_MSG_ID
{
    GPS_MSG_ID_TIMER = MPU_MID_GPS,
    GPS_MSG_ID_DATA_TIMER,
    GPS_MSG_ID_CFG_TIMER,
    GPS_MSG_ID_GNTYPE_TIMER,        //gps type
    GPS_MSG_ID_DEV_HW_EVENT,
    GPS_MSG_ID_DEV_EXT_UPG,
} GPS_MSG_ID;

/* GPS status */
typedef enum
{
    GPS_UNCONNECTED = 0,
    GPS_UNFIX,
    GPS_FIX,
    GPS_ERROR
} GPS_FIX_STATUS;

/* gps call back event */
enum
{
    GPS_EVENT_DATAIN = 1,    //p1:gps data(unsigned char*), p2:gps data length
    GPS_EVENT_GPGSA,
};

// typedef struct
// {
//     unsigned char slte_num;
//     unsigned char cn_val;
// }GspSatelliteInfo;

typedef struct
{
    unsigned int date;
    double time;
    double longitude;		//经度
    unsigned int is_east;	//经度半球E(东经)或W(西经)
    double latitude;		//纬度
    unsigned int is_north;	//纬度半球N(北半球)或S(南半球)
    double direction;					//地面航向(000.0~359.9度，以真北为参考基准，前面的0也将被传输)
    double magnetic_north_direction;
    double knots;       // 1kn = 1 mile/h = 1.852 km/h 地面速率(000.0~999.9节，前面的0也将被传输)
    double kms;         // 1km/h = 0.5399kn		车速
    unsigned int stateUsed;			//用于定位的卫星数
    unsigned int visisatellitenum;		//可视卫星总数
    double msl;					//水平位置因子 水平精确度 
    double altitude;			//高度
    double hdop;				//HDOP水平精度因子
	double vdop;				//VDOP垂直精度因子
    double declination;			//地磁方向
    GspSatelliteInfo slte_list[GNSS_UPLOAD_SATELLITE_NUM_MAX];  //记录4个卫星的cn值用于实时数据上报
} GPS_DATA;

typedef void (*gps_cb_t)(unsigned int, unsigned int, unsigned int);

/* initiaze gps module */
int gps_init(INIT_PHASE phase);
/* startup gps module */
int gps_run(void);
unsigned int gps_get_fix_status(void);
double gps_get_speed(void);
void gps_reset_distance(void);
long long gps_get_distance(void);
void gps_get_snap(GPS_DATA *gps_data);
int gps_reg_callback(gps_cb_t cb);

void gps_get_origin_data(unsigned char *gpsdata,int gpsdata_len);
int hu_pack_gps_data(unsigned char *recv_buf,unsigned recv_cnt);
void gps_get_origin_data_ev(unsigned char *gpsdata,int gpsdata_len);
int gps_origin_data_save_rmc(unsigned char* rmc , int length);
int gps_origin_data_save_gsa(unsigned char* gsa , int length);

extern int get_gps_data_valid( unsigned int* longitude , unsigned int* latitude );
extern int gps_data_struct_back(GPS_DATA* gpsdata , int len );
extern int gpsdata_save_to_falsh();

extern int gps_hu_send_time_det();
extern int hu_get_gps_fd();

extern GPS_TYPE gps_get_gnss_type(void);
extern void gps_set_gnss_type(GPS_TYPE type);
extern void gps_change_by_gntype( unsigned char hw_v);
extern int gps_dev_get_external_ant(void);
extern void gps_dev_extenal_info_check();

extern int gps_atgm_get_serial(char* buff,int buff_len);
extern int gps_atgm_get_hwinfo( char* buff ,int buff_len );
extern unsigned int gps_pack_signal_strength_data(unsigned char* buf);
#endif /* !__GPS_API_H__ */

