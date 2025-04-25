#ifndef __GL20_DATA_NOTIFI_H__
#define __GL20_DATA_NOTIFI_H__
#include "VehicleParam.pb.h"


#define PACK_NOTIFI_DATA_LEN_MAX  512
#define GL20_MAX_NOTIFICATION_INFO    (VehicleParam_Notification_Reason_TBOX_PMS_CERTIFICATION_FAIL+1)

/* GEELY NOTIFICATION DATA type */
#define GL20_DATA_NOTIFICATION_INFO     0x01
#define GL20_DATA_DRIBEH_CHK_INFO       0x02
#define GL20_DATA_NOTIFICATION_AUXINFO  0x03 //辅助通道
#define GL20_DATA_NOTIFICATION_ENDINFO  0x04 //

#define GL20_MAX_DRIBEH_CHK_INFO      VehicleParam_Notification_Reason_TBOX_PMS_CERTIFICATION_FAIL

#define GL20_NOTIFICATION_THEFT      0x00  //被盗报警
#define GL20_NOTIFICATION_BATTERY    0x4D  //电池脱落告警
#define GL20_NOTIFICATION_LOWOIL     0x2F  //油量低报警
#define GL20_NOTIFICATION_LOWELC     0x30  //电量低报警 
#define GL20_NOTIFICATION_UNLOCK     0x02  //车锁未锁报警
#define GL20_ADAS_FRS_AEBS_ST  		 0x78  // 行人碰撞预警
#define GL20_ADAS_FRS_AEBS_CWARNLEVEL    0x7A  //行人碰撞报警
#define GL20_FATIGUE_WARNING_STATU   0x64  //疲劳状态反馈告警
#define GL20_LDW_TURN_OFF            0x92  //LDW功能状态
#define GL20_DMS_TURN_OFF            0x93  //DMS功能状态

#define GL20_NOTIFICATION_OVERSPEED             0x09  //超速告警
#define GL20_NOTIFICATION_OVERSPEED_EARLY       0x5C  //超速预警
#define GL20_NOTIFICATION_LOWOIL_TIRED          0x65  //疲劳驾驶告警
#define GL20_NOTIFICATION_LOWOIL_TIRED_EARLY    0x66  //疲劳驾驶预警
#define GL20_NOTIFICATION_LOWOIL_ALARM_FCW      0x14  //前向碰撞报警
#define GL20_NOTIFICATION_LOWOIL_ROAD           0x67  //道路标识超限报警
#define GL20_NOTIFICATION_LOWOIL_LEFT           0x2D  //左车道偏移告警
#define GL20_NOTIFICATION_LOWOIL_RIGHT          0x2C  //右车道偏移告警

#define GL20_DRIBEH_CHK_WHEELANGLE   0x00  // 方向盘转角位置
#define GL20_DRIBEH_CHK_LTURNLIGHT   0x01  // 左转向灯状态
#define GL20_DRIBEH_CHK_RTURNLIGHT   0x02  // 右转向灯状态
#define GL20_DRIBEH_CHK_LONGITUDACC  0x03  // 纵向加速度
#define GL20_DRIBEH_CHK_LATERALACC   0x04  // 横向加速度
#define GL20_DRIBEH_CHK_CURRENTGEAR  0x05  // 实际挡位
#define GL20_DRIBEH_CHK_WHEELVEHSPD  0x06  // 车速
//#define GL20_DRIBEH_CHK_POWERMODE    0x07  // 电源模式

#define GL20_NOTIFICATION_ALARM_PCW  0x16  // 行人碰撞报警

#define GL20_VEHICLE_TIER_CNT                0x08


#define GL20_NOTIFI_UNLOCK_TIMEOUT   (10*1000)

#define GL20_EVENT_DIR    ("/usrdata/current/data/gl20_event")
#define GL20_EVENT_BACK_DIR    ("/mnt/sdcard/gl20_event")
#define GL20_EVENT_FILE_NAME    ("/usrdata/current/data/gl20_event/gl20_event_info.txt")
#define GL20_EVENT_BACKFILE_NAME    ("/mnt/sdcard/gl20_event/gl20_event_info.txt")

#define GL20_EVENT_END 				'E'
#define GL20_EVENT_STRAT 			'S'
#define GL20_EVENT_SAVE_READY 		'R'
typedef struct _gl20_notifi_t
{
    int info[GL20_MAX_NOTIFICATION_INFO];
    int Auxinfo[GL20_MAX_NOTIFICATION_INFO];
    int endinfo[GL20_MAX_NOTIFICATION_INFO];
    int dribehchk_info[GL20_MAX_DRIBEH_CHK_INFO];
    struct _gl20_notifi_t *next;
} gl20_notifi_t;

typedef enum
{
    GL20_EVENT_TYPE_START                = 0,
    GL20_EVENT_TYPE_END                = 1,
} _GL20_EVENT_TYPE;
typedef struct _gl20_event_info_t
{
    unsigned char  is_end_event;
    union {
        unsigned short index_s;
        unsigned short index_e;
    };
    char  status;
    uint64_t   event_time;
} gl20_event_info_t;
extern gl20_notifi_t*  get_gl20_notifi_info(void);
extern gl20_event_info_t *gl20_get_event_info(void);
extern int gl20_event_info_record(int pm,unsigned event,gl20_event_info_t *gl20_event_info);

#endif
