#ifndef __GPS_ATGM_H_
#define __GPS_ATGM_H_

#include "init.h"
#include <sys/types.h>

#define GPS_ATGM3320U_UART_PORT      "/dev/ttyHSL1"

#define Head           0xDB
#define END             0xDE
#define KeyConvert  0xDC
#define KeyMaskBit  0x10

#define maxPackageSize  1024
#define ifClk   16369000
#define OPEN_FILE_NAME  "/mnt/sdcard/atgm/AT9800.ubf"

#define CAS_AGPS_SERVER         "www.gnss-aide.com"
#define CAS_AGPS_PORT           2621
#define USER_NAME               "fengyihuan2@hzzkw.com"
#define PASS_WORD               "zkw12345"
#define time_get_diff(a, b)     ((a >= b) ? (a - b) : (0xffffffff -(b - a)))
#define online_update       "$PCAS20*03\r\n"
#define Ack_update             "$PCAS30,3*1D\r\n"

typedef enum
{
    ATGM_CAS_04_BD = 0,
    
}ATGM_CAS_04_TYPE;

typedef int (*msg_decode)(unsigned char*);
typedef int (*msg_send)(unsigned char*,int);

enum UPDATE_STAT            // 升级状态
{
    STAT_ABORT=0,           // 中止
    STAT_TIMEOUT,           // 超时
    STAT_NORMAL_EXIT,       // 正常退出
    STAT_NORMAL,            // 正常状态
    STAT_REQUEST_UPDATE,    // 请求升级
    STAT_REQUEST_BAUDRATE,  // 请求波特率
    STAT_CHANGE_BAUDRATE,   // 改变波特率
    STAT_SETUP_PARAM,       // 设置升级参数
    STAT_TRANSFER_DATA,     // 传输数据
    STAT_TRANSFER_DATA_OK,  // 传输数据反馈
    STAT_WAITFOR_DATAFINISH,    // 等待数据完成反馈
    STAT_DATA_SUCEED,       // 数据传输成功
    STAT_REBOOT,            // 重启
    STAT_FINISHED,          // 升级结束
    STAT_VERSION_ERROR,     // 版本号错误
    STAT_EXIT,              // 退出升级
    STAT_ERROR              // 升级出错
};

typedef enum{
    ephemeris=0,
    full
}AGPS_mode;

enum CODE_TYPE          // 代码类型
{
    UnkownCode=0,       // 未知类型
    GnssCode,           // gnss导航代码
    UpdateCode,         // 自举代码
    WorkParam           // 工作参数
};

enum Firmware_status
{
    Support_upgrade=0,
    type_error,
    length_error,
    cmd_error
};

#pragma pack(1)
typedef struct         // 代码信息结构
{
    u_int32_t version;       // 版本号
    u_int32_t versionBar;    // 版本号取反
    u_int32_t codeId;        // 代码ID
    u_int32_t codeIdBar;     // 代码ID取反
    char chName[16];    // 名称
    u_int32_t bootloaderFlag[2]; // bootloader标志
    u_int32_t ifFrequency;   // 中频频率
    u_int32_t bpAddress;     // 断点地址
    u_int32_t infoBaudRate;  // 输出信息波特率
}Code_INFO;

#pragma pack(1)
typedef struct   // 设置升级参数消息
{
    u_int8_t keyBegin;     // 起始字符
    u_int16_t length;      // 消息长度
    u_int8_t deviceId;     // 设备id
    u_int8_t cmdType;      // 命令类型
    u_int16_t codeType;    // 代码类型
    u_int32_t codeLength;    // 代码长度
    u_int32_t stAddr;        // 起始地址
    u_int8_t chksum;       // 校验和
    u_int8_t keyEnd;       // 结束字符
}ATBUP_SETPARAM0;

#pragma pack(1)
typedef struct   // 设置升级消息反馈
{
    u_int8_t keyBegin;     // 起始字符
    u_int16_t length;      // 消息长度
    u_int8_t deviceId;     // 设备id
    u_int8_t cmdType;      // 命令类型
    u_int16_t maxPk;       // 最大包长度
    u_int8_t ack;          // ack
    u_int8_t chksum;       // 校验和
    u_int8_t keyEnd;       // 结束字符
}ATBUP_SETPARAM1;

#pragma pack(1)
typedef struct 
{
    u_int8_t keyBegin;     // 起始字符
    u_int16_t length;      // 消息长度
    u_int8_t deviceId;     // 设备id
    u_int8_t cmdType;      // 命令类型
    u_int16_t TotalPk;      //数据在总数
    u_int16_t PkNo;         //第x帧
    u_int16_t PkSize;       //包大小
    u_int8_t PkData[1024];      //固件数据
    u_int8_t chksum;       // 校验和
    u_int8_t keyEnd;       // 结束字符
}Send_firmware_data;
 

#pragma pack(1)
typedef struct   // 设置升级消息反馈
{
    u_int8_t keyBegin;     // 起始字符
    u_int16_t length;      // 消息长度
    u_int8_t deviceId;     // 设备id
    u_int8_t cmdType;      // 命令类型
    u_int16_t PkNo;       // 最大包长度
    u_int8_t ack;          // ack
    u_int8_t chksum;       // 校验和
    u_int8_t keyEnd;       // 结束字符
}Recieve_Upgread_Ack;

#pragma pack(1)
typedef struct   // 设置reboot消息反馈
{
    u_int8_t keyBegin;     // 起始字符
    u_int16_t length;      // 消息长度
    u_int8_t deviceId;     // 设备id
    u_int8_t cmdType;      // 命令类型
    u_int8_t ack;          // ack
    u_int8_t chksum;       // 校验和
    u_int8_t keyEnd;       // 结束字符
}ACK_Data_8;

#pragma pack(1)
typedef struct          // UBF头结构
{
    char casicFlag[2];  // AT
    u_int32_t codeSize;      // 代码长度
    u_int32_t stAddr;        // st地址
    u_int32_t cs;            // cs
    u_int16_t codeType;    // 代码类型
    char chModuleName[16];      // 模块名称
    char chCodeVersion[16];     // 模块版本
    char srcName[128];          // 源路径
    char dateTime[64];          // 生成日期
}UBF_Head;

typedef enum
{
    AGTM_FWARE_VER    = 0 ,
    AGTM_HWARE_TYPE   = 1 ,
    AGTM_WAKE_TYPE    = 2 ,
    ATGM_RECV_SIGNEL  = 4,
    ATGM_CHIP_INFO    = 6,
}AGTM_CAS06_REQ;

typedef enum
{
    CASTXT_CAS00  = 0,
    CASTXT_CAS01 ,
    CASTXT_CAS02 ,
    CASTXT_CAS03 ,
    CASTXT_CAS04 ,
    CASTXT_CAS05 ,
    CASTXT_CAS06 ,
    CASTXT_CAS10 = 10,
    CASTXT_CAS11 ,
    CASTXT_CAS12 ,
    CASTXT_CAS15 = 15,
    CASTXT_CAS20 = 20,
}AGTM_CASTXT_ID;

/* GPS Ant status */
enum
{
    GPSANT_UNKNOW = 0,
    GPSANT_OK,
    GPSANT_SHORT,
    GPSANT_OPEN
};

typedef enum
{
    AGTM_GPS_ANT_UNKNOW = 0,
    AGTM_GPS_ANT_OK,
    AGTM_GPS_ANT_SHORT,
    AGTM_GPS_ANT_OPEN,
}AGTM_GPS_ANT_ST;

typedef struct
{
    char fun_name[3];
    msg_decode func;
}GPS_ATGM_CUS_ST;

typedef struct
{
    int fd;             //设备开启的文件描述符
    int ant;         //天线状态
    char hwinfo[ 20 ];    //硬件型号
    char serial[ 20 ];    //序列号
    msg_send cas_send_func; //串口数据发送接口
}GPS_ATGM_DEV_ST;

extern int gps_atgm_dev_init();
extern int gps_atgm_dev_open();
extern void gps_atgm_reset();
extern int gps_atgm_decode_txt(unsigned char *buf);
extern void gps_atgm_dev_set_fd( int fd );
extern int gps_atgm_ant_get();

extern int gps_atgm_get_serial(char* buff,int buff_len);
extern int gps_atgm_get_hwinfo( char* buff ,int buff_len );

extern int gps_atgm_msg_castxt_06( unsigned int para);
extern int gps_atgm_msg_castxt_04( int type );
extern int gps_atgm_msg_castxt_02( unsigned int para );

int atgm_update(int ttyfd);
int Get_AGPS_info(int tty,AGPS_mode mode);

#endif
