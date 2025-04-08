#ifndef __CANFIFO_H__
#define __CANFIFO_H__
#include "FIFO.h"
#include "global.h"

#define  MaxCanChannelNum   3    //can通道数,todo 目前与平台规定不区分通道号

/*
 * 接收CAN数据流List。
 */
typedef  struct{
    u8 Flag;            //bit0:启用，BIT1~bit2:0,接收全部，1掩码过滤，2ID过滤，3未定义
    u16 MASK_OR_ID_CNT;
    u32 MASK_OR_ID[MAX_IDS_COUNT];
    u8  DATA[MAX_IDS_COUNT][Can_Data_BufSize];             //采样数据
    u8  val_flag[MAX_IDS_COUNT];            //采样数据
//    NodeTime tm[MAX_IDS_COUNT];     //秒时间
//    u16 tm_ms[MAX_IDS_COUNT];      //毫秒时间
//    u32 sample_time;                //扩展数据采样时间 ms
    FIFOClass * CanFIFOObject;
} FIFOClassList;

/*  */

extern FIFOClassList CANFIFOList[CANFIFONUM((MaxCanChannelNum-1), MaxFifoTypeNum)];

//////////////////////////////////////////////////////////////////
extern FIFOClass exTcpFifoObj;
extern FIFOClass exCanFifoObj;
extern FIFOClass exCanLocalFifoObj;
extern int32 CANFIFO_AddNode(FIFOClass * CanFIFOObject, u8 flag,  u8 IDs_CNT,  u32 *IDs, u8 FifoListNum);
extern int32 CANFIFO_DeleteNode(FIFOClass * CanFIFOObject);
#endif
