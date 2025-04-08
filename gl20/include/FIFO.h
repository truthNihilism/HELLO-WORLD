#ifndef __FIFO_H__
#define __FIFO_H__

#include "global.h"

#define CANFIFONUM(channel, fifotype)    ( (channel) * MaxFifoTypeNum + fifotype)

typedef struct
{
	u32 head;
	u32 tail;
	u32 maxCnt;
	u32 NodeSize;
	void* data;
}FIFO;

typedef int32 (*FIFOInputOutData)(u8*);
typedef int32 (*FIFOInputDataEx)(u8*, u32*);
typedef int32 (*FIFOOutputDataEx)(u8*, u32*, u8);
typedef void (*FIFOClear)(void);
typedef u32 (*FIFOGetCount)(void);
typedef struct
{
	FIFOClear Clear;
	FIFOGetCount GetCount;
	FIFOInputOutData Input;
	FIFOInputOutData OutPut;
    FIFOInputDataEx InputEx;
    FIFOOutputDataEx OutPutEx;
}FIFOClass;

extern void FIFO_Clear(FIFO*fifo);
extern int32 FIFO_Input(FIFO*fifo, u8*data);
extern int32 FIFO_Output(FIFO*fifo, u8*data);
extern int32 FIFO_OutputEx(FIFO*fifo, u8*data, u32 *len, u8 delflag);
extern int32 FIFO_InputEx(FIFO*fifo, u8*data, u32 *len);
extern u32 FIFO_GetCount(FIFO*fifo);
#endif
