#ifndef __FOTA_SDK_H__
#define __FOTA_SDK_H__

#include <stdint.h>

typedef enum
{
    FOTA_ECODE_OK = 0,      // 成功
    FOTA_ECODE_FAILED,      // 失败
    FOTA_ECODE_PARAERROR,   // 参数错误
    FOTA_ECODE_NOT_SUPPORT, // 当前操作、设置不支持
} FOTA_ECODE_E;

typedef struct
{
    uint8_t type;     // 进度或结果标识 1:安装进度, 2:安装结果
    uint8_t progress; // 安装进度百分比 仅type = 1时有效, 0—100
    uint8_t result;   // 仅type = 2时有效：0:安装成功 其它:安装失败(可以设置为错误码，具体错误码定义可由TBOX端给出)
} FOTA_TBOX_UPG_PROGRESS_T;

typedef enum
{
    FOTA_TRIGGER_POWER_ON = 0,   // 车辆上电ON
    FOTA_TRIGGER_POWER_OFF = 1,  // 车辆下电OFF
    FOTA_TRIGGER_GOTO_SLEEP = 2, // TBOX进入休眠
    FOTA_TRIGGER_HMI = 3,        // 车辆断主电或重新写入VIN
    FOTA_TRIGGER_TSP = 4,        // TSP推送OTA任务
    FOTA_TRIGGER_RTC = 5,        // 定时器唤醒
} FOTA_TRIGGER_TYPE_E;

typedef struct
{
    FOTA_TRIGGER_TYPE_E type; // 触发类型
    uint8_t  arg[4096];       // 触发参数
    uint32_t arg_len;         // 触发参数长度
} FOTA_TRIGGER_T;

typedef struct
{
    char ver[64];    // 版本号
    uint8_t ver_len; // 版本号长度
} FOTA_VER_T;

typedef struct
{
    uint8_t port;     // CAN通道 1: CAN1, 2: CAN2
    uint8_t brs;      // CAN FD使能标识 0: CAN, 1: CAN FD
    uint8_t edl;      // 扩展帧标识 0: 标准帧, 1: 扩展帧
    uint8_t dlc;      // CAN报文长度
    uint32_t id;      // CAN报文ID
    uint8_t data[64]; // CAN报文数据
} FOTA_CAN_MESSAGE_T;

typedef struct
{
    char vin[32];    // 车辆VIN
    uint8_t vin_len; // 车辆VIN长度
} FOTA_CAR_VIN_T;

typedef struct
{
    char sn[32];    // 车辆SN
    uint8_t sn_len; // 车辆SN长度
} FOTA_CAR_SN_T;

typedef enum
{
    FOTA_CAR_TYPE_L5 = 0x32,      // L5车型
    FOTA_CAR_TYPE_UNKNOWN = 0xFF, // 未知类型
} FOTA_CAR_TYPE_E;

typedef struct
{
    char name[64];         // 名称
    char partno[64];       // 图号
    char supplier[64];     // 供应商代码
    char system_hwver[64]; // 主机厂硬件版本号
    char system_swver[64]; // 主机厂软件版本号
    char vendor_hwver[64]; // 供应商硬件版本号
    char vendor_swver[64]; // 供应商软件版本号
} FOTA_TBOX_INFO_T;

typedef struct
{
    char mpu_ver[64]; // MPU 版本号
    char mcu_ver[64]; // MCU 版本号
    char fw_ver[64];  // 固件版本号
} FOTA_TBOX_VER_T;

typedef enum
{
    TSP_STATUS_LOGIN_OUT = 0, // 登出
    TSP_STATUS_LOGIN_IN = 1,  // 登入
} FOTA_TSP_STATUS_E;

typedef struct
{
    uint16_t id;         // OTA自定义消息ID
    uint8_t  data[4096]; // OTA消息数据
    uint32_t data_len;   // OTA消息数据长度
} FOTA_OTA_STATE_T;

typedef struct
{
    char path[128];   // 文件路径
    uint8_t path_len; // 文件路径长度
} FOTA_TBOX_PKG_PATH_T;

typedef enum
{
    POWER_STATE_OFF = 1, // OFF电
    POWER_STATE_ON,      // ON电
} FOTA_POWER_STATE_E;

typedef enum
{
    VEHI_UNLOCK = 0, // 解锁
    VEHI_LOCK,       // 锁车
} FOTA_VEHI_LOCK_STATE_E;

typedef enum
{
    CAR_SIGNAL_GET_VOID = 0,            // void
    CAR_SIGNAL_GET_POWER_STATE = 1,     // 车辆电源状态
    CAR_SIGNAL_GET_SPEED = 2,           // 车速
    CAR_SIGNAL_GET_GEAR = 3,            // 档位
    CAR_SIGNAL_GET_HANDBRAKE = 4,       // 手刹状态
    CAR_SIGNAL_GET_ENGINE_SPEED = 5,    // 发动机状态
    CAR_SIGNAL_GET_HIGH_VOL_STATE = 6,  // 高压状态
    CAR_SIGNAL_GET_CHARGE_STATE = 7,    // 车辆充电状态
    CAR_SIGNAL_GET_BATTERY_VOLTAGE = 8, // 蓄电池电压
    CAR_SIGNAL_GET_BATTERY_SOC = 9,     // 动力电池SOC
    CAR_SIGNAL_GET_AMB_TEMP = 10,       // 环境温度
    CAR_SIGNAL_GET_VEHI_LOCK = 11,      // 锁车状态
    CAR_SIGNAL_GET_MAX_NUM,
} FOTA_CAR_SIG_TYPE_GET_E;

typedef struct
{
    FOTA_CAR_SIG_TYPE_GET_E signal_type; // 需要获取的信号类型
    double signal_value;                 // 信号值
} FOTA_CAR_SIG_GET_T;

typedef enum
{
    CAR_SIGNAL_SET_VOID = 0,       // void
    CAR_SIGNAL_SET_OTA_REMOTE = 1, // 远程升级模式
    CAR_SIGNAL_SET_MAX_NUM,
} FOTA_CAR_SIG_TYPE_SET_E;

typedef struct
{
    FOTA_CAR_SIG_TYPE_SET_E signal_type; // 需要设置的信号类型
    double signal_value;                 // 信号值
} FOTA_CAR_SIG_SET_T;

typedef enum
{
    WAKE_CAR_CMD_POST = 0, // 释放整车，允许整车进入休眠
    WAKE_CAR_CMD_WAKE,     // 唤醒整车，并维持整车唤醒状态
} FOTA_WAKE_CAR_CMD_E;

typedef enum
{
    SLEEP_CMD_FORBID = 0, // 禁止休眠(维持唤醒状态)
    SLEEP_CMD_ALLOW,      // 允许休眠
} FOTA_SLEEP_CMD_E;

typedef enum
{
    TBOX_MODE_IDLE = 0,        // 空闲模式
    TBOX_MODE_OTA_BRUSH = 1,   // OTA刷写模式
    TBOX_MODE_OTA_ECU_VER = 2, // OTA读版本模式
    TBOX_MODE_RMD_CTRL = 3,    // 远控模式
    TBOX_MODE_RMD_DIAG = 4,    // 远程诊断模式
} FOTA_TBOX_MODE_E;

typedef enum
{
    TBOX_NET_TYPE_PRIVATE_NET = 0, // 私网
    TBOX_NET_TYPE_PUBLIC_NET,      // 公网
} FOTA_TBOX_NET_TYPE_E;

typedef struct
{
    FOTA_TBOX_NET_TYPE_E type; // TBOX网络类型
    char name[64];             // TBOX网络名称
} FOTA_TBOX_NET_INTF_T;

typedef struct
{
    char cipher_flie[256];    // 加密文件路径
    unsigned char key[64];    // 加密密钥
    char plain_flie[256 + 4]; // 解密文件路径
} FOTA_INV_CIPHER_FILE_T;

typedef struct
{
    char path[256]; // 验签路径
    char fpkg[256]; // 验签包路径
} FOTA_PKG_PKI_VERIFY_T;

typedef struct
{
    uint8_t key_par[16]; // 密钥参数
    uint8_t seed[64];    // 种子
    uint8_t seed_size;   // 种子长度
    uint8_t key[16];     // 密钥
} FOTA_AES_128_CMAC_T;

typedef enum
{
    FOTA_HMI_TYPE_MP5_10 = 0x01, // MP5 10寸屏
    FOTA_HMI_TYPE_MP5_12 = 0x02, // MP5 12寸屏
} FOTA_HMI_TYPE_E;

typedef struct
{
    FOTA_ECODE_E (*fota_tbox_get_car_vin)(FOTA_CAR_VIN_T *vin_info);                             // 获取车辆VIN
    FOTA_ECODE_E (*fota_tbox_get_car_sn)(FOTA_CAR_SN_T *sn_info);                                // 获取车辆SN
    FOTA_ECODE_E (*fota_tbox_get_car_type)(FOTA_CAR_TYPE_E *car_type);                           // 获取车型
    FOTA_ECODE_E (*fota_tbox_get_tbox_info)(FOTA_TBOX_INFO_T *tbox_info);                        // 获取TBOX信息
    FOTA_ECODE_E (*fota_tbox_get_tbox_ver)(FOTA_TBOX_VER_T *tbox_ver);                           // 获取TBOX内部版本号
    FOTA_ECODE_E (*fota_tbox_get_tsp_status)(FOTA_TSP_STATUS_E *tsp_status);                     // 获取TSP连接状态
    FOTA_ECODE_E (*fota_tbox_post_ota_state)(FOTA_OTA_STATE_T *ota_state);                       // 向TSP平台上报OTA任务状态
    FOTA_ECODE_E (*fota_tbox_self_upg)(FOTA_TBOX_PKG_PATH_T *file_path);                         // TBOX自升级触发
    FOTA_ECODE_E (*fota_tbox_get_power_state)(FOTA_POWER_STATE_E *state);                        // 获取车辆电源状态
    FOTA_ECODE_E (*fota_tbox_set_power_state)(FOTA_POWER_STATE_E state);                         // 设置车辆电源状态
    FOTA_ECODE_E (*fota_tbox_get_car_state_by_signal)(FOTA_CAR_SIG_GET_T *signal, uint8_t nums); // 车辆总线信号获取
    FOTA_ECODE_E (*fota_tbox_set_car_state_by_signal)(FOTA_CAR_SIG_SET_T *signal, uint8_t nums); // 车辆总线信号设置
    FOTA_ECODE_E (*fota_tbox_send_can_message)(FOTA_CAN_MESSAGE_T *can_msg, uint32_t nums);      // 车辆总线原始报文发送
    FOTA_ECODE_E (*fota_tbox_set_timer)(uint64_t unix_time);                                     // 设置预约时间
    FOTA_ECODE_E (*fota_tbox_set_wake_car)(FOTA_WAKE_CAR_CMD_E mode);                            // 唤醒整车
    FOTA_ECODE_E (*fota_tbox_set_sleep)(FOTA_SLEEP_CMD_E cmd);                                   // 设置TBOX休眠状态
    FOTA_ECODE_E (*fota_tbox_set_tbox_mode)(FOTA_TBOX_MODE_E mode);                              // 设置TBOXOTA模式
    FOTA_ECODE_E (*fota_tbox_get_tbox_mode)(FOTA_TBOX_MODE_E *mode);                             // 获取TBOX当前工作模式
    FOTA_ECODE_E (*fota_tbox_set_ota_tmout)(uint32_t tmout);                                     // 更新TBOX端OTA状态维持时间
    FOTA_ECODE_E (*fota_tbox_get_net_intf_name)(FOTA_TBOX_NET_INTF_T *net_intf);                 // 获取TBOX公网/私网名称
    FOTA_ECODE_E (*fota_tbox_inv_cipher_file)(FOTA_INV_CIPHER_FILE_T *inv_cipher);               // 升级包解密
    FOTA_ECODE_E (*fota_tbox_pkg_pki_verify)(FOTA_PKG_PKI_VERIFY_T *pki_verify);                 // 升级包验签
    FOTA_ECODE_E (*fota_tbox_aes_128_cmac)(FOTA_AES_128_CMAC_T *cmac);                           // AES128算法
    FOTA_ECODE_E (*fota_tbox_get_hmi_type)(FOTA_HMI_TYPE_E *hmi_type);                           // 获取HMI标定类型
} FOTA_FUNC_T;

/*************************************************************************
 * function     : fota_tbox_func_cb_register
 * description  : TBOX功能回调函数注册接口
 * param         (FOTA_FUNC_T *)   func           实现接口指针列表
 * return        (FOTA_ECODE_E)    FOTA_ECODE_OK: success  other: faild
 *************************************************************************/
FOTA_ECODE_E fota_tbox_func_cb_register(FOTA_FUNC_T *func);

/*************************************************************************
 * function     : fota_tbox_post_upg_progress
 * description  : TBOX升级进度推送
 * param         (FOTA_TBOX_UPG_PROGRESS_T *)   info           升级进度信息
 * return        (FOTA_ECODE_E)                 FOTA_ECODE_OK: success  other: faild
 *************************************************************************/
FOTA_ECODE_E fota_tbox_post_upg_progress(FOTA_TBOX_UPG_PROGRESS_T *info);

/*************************************************************************
 * function     : fota_tbox_trigger
 * description  : 车辆触发事件推送
 * param         (FOTA_TRIGGER_T *)   trigger        触发事件信息
 * return        (FOTA_ECODE_E)       FOTA_ECODE_OK: success  other: faild
 *************************************************************************/
FOTA_ECODE_E fota_tbox_trigger(FOTA_TRIGGER_T *trigger);

/*************************************************************************
 * function     : fota_tbox_get_lib_ver
 * description  : 读取SO库版本
 * param         (FOTA_VER_T *)   lib_ver        代理库版本号信息
 * return        (FOTA_ECODE_E)   FOTA_ECODE_OK: success  other: faild
 *************************************************************************/
FOTA_ECODE_E fota_tbox_get_lib_ver(FOTA_VER_T *lib_ver);

/*************************************************************************
 * function     : fota_tbox_get_ota_ver
 * description  : 读取OTA版本
 * param         (FOTA_VER_T *)   ota_ver        OTA APP版本号信息
 * return        (FOTA_ECODE_E)   FOTA_ECODE_OK: success  other: faild
 *************************************************************************/
FOTA_ECODE_E fota_tbox_get_ota_ver(FOTA_VER_T *ota_ver);

/*************************************************************************
 * function     : fota_tbox_post_can_message
 * description  : 总线原始报文推送
 * param         (FOTA_CAN_MESSAGE_T *)   can_msg        报文数据结构体
 * param         (uint32_t)               nums           推送的报文个数
 * return        (FOTA_ECODE_E)           FOTA_ECODE_OK: success  other: faild
 *************************************************************************/
FOTA_ECODE_E fota_tbox_post_can_message(FOTA_CAN_MESSAGE_T *can_msg, uint32_t nums);

#endif