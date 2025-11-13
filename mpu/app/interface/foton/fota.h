#ifndef __FOTA_H__
#define __FOTA_H__

#include "can.h"
#include "com_app_def.h"
#include "pm_api.h"


#define UPDATE_FILE_PATH      ("/mnt/sdcard/update_dir/upgradefile.zip")

#define    L5_VEHI_TYPE                     (0B00110010) //L5配置
#define    SET_TIMEOUT_TIMES                (1800)  //1800秒
#define    READVIN_TIMES                    (20*1000) //20秒
#define    FOTA_ECU_VER_REPORT_MAX          (9216) //版本信息上报最大字节
#define    FOTA_ECUINFO_LIST_SIZE           (3) //版本信息数据包缓存数量
#define    SYNC_PROG_TIMES                    (2*1000) //2秒
#define    START_SYNCPROG_TIMES               (3*1000) //3秒
#define    OTA_UPG_TIME                     (30*60*1000)//30分钟 OTA预估时间

// typedef struct _upgradeState_t {
//     int status;
//     int progressBar;
//     int errCode;
//     char name[32];
//     char errInfo[64];
// } UPG_upgradeState_t;//获取升级进度使用

typedef unsigned int update_status;
typedef unsigned int update_progress;
typedef unsigned int update_errcode;
typedef char update_name;
typedef char update_errmesg;
typedef struct {
    update_status pre_state;
    update_status cur_state;
    update_progress progress;
    update_errcode ecode;
    update_name name[32];
    update_errmesg mesg[128];
} update_info;


// typedef enum {
//     UPG_SUCC,
//     UPG_ING,
//     UPG_ERR,
// }UPG_ST;

typedef enum {
    UPDATE_IDLE,
    UPDATE_ING,
    UPDATE_REBOOT,
    UPDATE_FAIL,
    UPDATE_SUCC,
} update_status_e;

typedef struct
{
    uint8_t  used;
    // uint8_t  retry;
    // uint32_t flowid;
    // uint64_t rpttime;
    // uint64_t tick; //reget the ecuinfo data time after the time is valid
    // uint16_t tmpos;
    uint16_t len;
    uint8_t  data[8192];
} fota_ecuinfo_rpt_t;//存储fota待上报的版本信息

typedef struct
{
    int fota_allow_sleep;//是否允许休眠
    uint8_t wakecar_mode;//整车唤醒状态
    uint8_t otamode;//OTA模式
    uint32_t  timeout;//OTA超时时间(秒)
    uint64_t  ota_starttime;//开始升级时间戳(ms)
    uint16_t  reqfail_porg_num;//请求升级进度失败次数
    uint64_t  ota_wake_unix_time;//预约唤醒时间
} fota_status_t;

// 模式位掩码
#define MODE_IDLE      (0x00)      // 空闲模式
#define MODE_RMD_CTRL      (1 << 0)    // 远程控制     (bit 0)
#define MODE_OTA_BRUSH     (1 << 1)    // OTA刷写      (bit 1)  
#define MODE_OTA_ECU_VER   (1 << 2)    // OTA 读版本   (bit 2)
#define MODE_RMD_DIAG      (1 << 3)    // 远程诊断     (bit 3)


extern fota_ecuinfo_rpt_t fota_ecuinfo_list[FOTA_ECUINFO_LIST_SIZE];


extern void manual_trigger(int type); //PM事件通知FOTA
extern int fota_task_trigger(uint8_t *data, int len);//OTA任务通知FOTA库

extern int fota_allow_sleep_st(PM_EVT_ID id);
extern int fota_can_fitter(uint32_t id);
extern int get_ota_mode(void);
extern int set_rmd_ctrl_mode(unsigned char set_mode);


#endif