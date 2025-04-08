//
// Created by Weiliang.Bao on 2021/7/21.
//

#ifndef TBOX_GLOBAL_H
#define TBOX_GLOBAL_H

#include <string.h>
#include "systime.h"
#include "rtc.h"
#include "task.h"
#include "file.h"




typedef signed char         int8;
typedef short  int          int16;
typedef signed int          int32;
typedef unsigned char		u8;
typedef unsigned short int  u16;
#define UnixX64
#ifndef UnixX64
typedef unsigned long int   u32;
#else
typedef unsigned  int   u32;
#endif

typedef unsigned long long   u64;
#define false   0
#define true    1
#define FALSE   0
#define TRUE    1

#ifndef NULL
#define NULL 0
#endif


//宏定义
#define ERROR_OK 0

//#define  MAX_IDS_COUNT              200             /*id 列表过滤最大过滤个数*/
//#define  MAX_CANFIFO_Nodes_COUNT    MAX_IDS_COUNT   /*CAN fifo缓冲*/
//#define  IWDZ_TMP_CNT                    (2)

#define  MAX_IDS_COUNT              200             /*id 列表过滤最大过滤个数*/
#define  MAX_CANFIFO_Nodes_COUNT    MAX_IDS_COUNT   /*CAN fifo缓冲*/
#define  MAX_CANFIFO_CNT            (2)


typedef enum
{
    MSB_LAST = 0,				//   INTEL
    MSB_FIRST = 1,				//   MOTOROLA
} ByteOrder_ENUM;

typedef enum
{
    FIFO_FULL      = -1,
    FIFO_EMPTY     = -2,
    FIFO_DATA_NULL = -3,
    FIFO_NULL      = -4,
} FIFO_STATE_ENUM;

#define  MaxFifoTypeNum             1               //FIFO类型数
typedef enum
{
    Can_extend_data = 0,           //扩展数据保存类型
}Can_Fifo_Type_ENUM;

typedef enum
{
    Filt_Type_null = 0,
    Filt_AcceptAll = 1, // 接受全部
    Filt_Mask = 2,		//掩码过滤
    Filt_List = 3		//列表过滤
}Filt_Type_ENUM;

typedef struct
{
    u8 year;
    u8 month;
    u8 day;
    u8 hour;
    u8 min;
    u8 sec;
}NodeTime;


#define  Can_Data_BufSize           8                /*CAN报文data最大长度*/
typedef struct
{
    u32 ID;         //CANID
    NodeTime tm;    //采集秒时间
    u16 tm_ms:10,   //毫秒时间
        len:4,      //数据长度
        channelNum:2;  //CAN通道
    u8 data[Can_Data_BufSize];     //数据
}CANFIFO_Node;


u16 convertU16_2_Motol(u16 data);
u32 convertU32_2_Motol(u32 data);
u8 bcc_check ( u8* data, u16 len );
//全部变量外部声明
extern u16 convertU16_2_Motol(u16 data);
extern u32 convertU32_2_Motol(u32 data);
extern u16 convertU16_2_Intel(u16 data);
extern u32 convertU32_2_Intel(u32 data);
extern int getTimeData(NodeTime* t_date, u16* tm_ms);
extern u8 bcc_check ( u8* data, u16 len );
extern u32 getTickTime1s(u32 lastTimeS);
extern u32 getTickTime1ms(u32 lastTimeMS);
extern int gl_fwrite(void *ptr, unsigned size, unsigned nmemb, int fd);
extern int gl_fread(void *ptr, unsigned size, unsigned nmemb, int fd);


#endif //TBOX_GLOBAL_H
