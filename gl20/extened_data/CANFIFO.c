#include "CANFIFO.h"
//#include "ql_api_osi.h"
#include "log.h"

//透传用到得FIFO
///////////////////////////////////////////////////////////////////////////////////////////////////////
//CANFIFO定义
///////////////////////////////////////////////////////////////////////////////////////////////////////

FIFOClassList CANFIFOList[CANFIFONUM(MaxCanChannelNum - 1, MaxFifoTypeNum)];

static CANFIFO_Node CANFIFO_Nodes[MAX_CANFIFO_Nodes_COUNT];

static FIFO CANFIFO = {
		.NodeSize = sizeof(CANFIFO_Node),
		.data     = CANFIFO_Nodes,
		.head     = 0,
		.tail     = 0,
		.maxCnt   = MAX_CANFIFO_Nodes_COUNT
};

static inline int32 CANFIFO_Output(u8*data)
{
	return FIFO_Output(&CANFIFO, (u8*)data);
}
static inline int32 CANFIFO_Input(u8*data)
{
	return FIFO_Input(&CANFIFO, (u8*)data);
}
static inline int32 CANFIFO_OutputEx(u8*data, u32*len, u8 delflag)
{
	return FIFO_OutputEx(&CANFIFO, (u8*)data, len, delflag);
}
static inline int32 CANFIFO_InputEx(u8*data, u32*len)
{
	return FIFO_InputEx(&CANFIFO, (u8*)data, len);
}
static inline void CANFIFO_Clear(void)
{
	FIFO_Clear(&CANFIFO);
}

static inline u32 CANFIFO_GetCount(void)
{
	return FIFO_GetCount(&CANFIFO);
}

/* 扩展数据can fifo */
FIFOClass exCanFifoObj=
{
		.Clear    = CANFIFO_Clear,
		.GetCount = CANFIFO_GetCount,
		.Input    = CANFIFO_Input,
		.OutPut   = CANFIFO_Output,
		.InputEx  = CANFIFO_InputEx,
		.OutPutEx = CANFIFO_OutputEx
};


//////////////////////////ExtentDataTcpFIFO/////////////////////////////////////////
static CANFIFO_Node TcpCANFIFO_Nodes[MAX_CANFIFO_Nodes_COUNT * 2];

static FIFO ExtentDataTcpFIFO = {
        .NodeSize = sizeof(CANFIFO_Node),
        .data     = TcpCANFIFO_Nodes,
        .head     = 0,
        .tail     = 0,
        .maxCnt   = MAX_CANFIFO_Nodes_COUNT * 2
};

static inline int32 TcpCANFIFO_Output(u8*data)
{
    return FIFO_Output(&ExtentDataTcpFIFO, (u8*)data);
}
static inline int32 TcpCANFIFO_Input(u8*data)
{
    return FIFO_Input(&ExtentDataTcpFIFO, (u8*)data);

}
static inline int32 TcpCANFIFO_OutputEx(u8*data, u32*len, u8 delflag)
{
    return FIFO_OutputEx(&ExtentDataTcpFIFO, (u8*)data, len, delflag);
}
static inline int32 TcpCANFIFO_InputEx(u8*data, u32*len)
{
    return FIFO_InputEx(&ExtentDataTcpFIFO, (u8*)data, len);
}
static inline void TcpCANFIFO_Clear(void)
{
    FIFO_Clear(&ExtentDataTcpFIFO);
}

static inline u32 TcpCANFIFO_GetCount(void)
{
    return FIFO_GetCount(&ExtentDataTcpFIFO);
}

FIFOClass exTcpFifoObj=
{
        .Clear    = TcpCANFIFO_Clear,
        .GetCount = TcpCANFIFO_GetCount,
        .Input    = TcpCANFIFO_Input,
        .OutPut   = TcpCANFIFO_Output,
        .InputEx  = TcpCANFIFO_InputEx,
        .OutPutEx = TcpCANFIFO_OutputEx
};


//////////////////////////ExtentDataLOCALFIFO/////////////////////////////////////////
static CANFIFO_Node LOCALCANFIFO_Nodes[MAX_CANFIFO_Nodes_COUNT * 2];

static FIFO ExtentDataLocalFIFO = {
        .NodeSize = sizeof(CANFIFO_Node),
        .data     = LOCALCANFIFO_Nodes,
        .head     = 0,
        .tail     = 0,
        .maxCnt   = MAX_CANFIFO_Nodes_COUNT * 2
};

static inline int32 LocalCANFIFO_Output(u8*data)
{
    return FIFO_Output(&ExtentDataLocalFIFO, (u8*)data);
}
static inline int32 LocalCANFIFO_Input(u8*data)
{
    return FIFO_Input(&ExtentDataLocalFIFO, (u8*)data);

}
static inline int32 LocalCANFIFO_OutputEx(u8*data, u32*len, u8 delflag)
{
    return FIFO_OutputEx(&ExtentDataLocalFIFO, (u8*)data, len, delflag);
}
static inline int32 LocalCANFIFO_InputEx(u8*data, u32*len)
{
    return FIFO_InputEx(&ExtentDataLocalFIFO, (u8*)data, len);
}
static inline void LocalCANFIFO_Clear(void)
{
    FIFO_Clear(&ExtentDataLocalFIFO);
}

static inline u32 LocalCANFIFO_GetCount(void)
{
    return FIFO_GetCount(&ExtentDataLocalFIFO);
}
FIFOClass exCanLocalFifoObj=
{
        .Clear    = LocalCANFIFO_Clear,
        .GetCount = LocalCANFIFO_GetCount,
        .Input    = LocalCANFIFO_Input,
        .OutPut   = LocalCANFIFO_Output,
        .InputEx  = LocalCANFIFO_InputEx,
        .OutPutEx = LocalCANFIFO_OutputEx
};

/*
 * CAN Receive FIFO List节点滤波设置。
 * param:
 *      CanFIFOObject:fifo地址
 *      flag:0,关闭 1,接收全部，2掩码过滤，3ID过滤
 *      IDs_CNT: can id数量
 *      IDS: can id数组
 *      FifoListNum: 根据不同通道，不同的使用类型来区分不同的fifo，但是目前不区分通道，且只有1个类型
 */
int32 CANFIFO_AddNode(FIFOClass * CanFIFOObject, u8 flag,  u8 IDs_CNT,  u32 *IDs, u8 FifoListNum)
{
    int j;
    if(IDs_CNT > MAX_IDS_COUNT)
    {
        return false;
    }

    if(flag != Filt_Type_null)
        CANFIFOList[FifoListNum].CanFIFOObject = CanFIFOObject;

    if(flag != Filt_Type_null)
    {
        if(flag == Filt_Mask)
        {
            CANFIFOList[FifoListNum].MASK_OR_ID_CNT = 2;
            IDs_CNT = 2;
        }
        else if(flag == Filt_List)
        {
            CANFIFOList[FifoListNum].MASK_OR_ID_CNT = IDs_CNT;
        }
        if(IDs != NULL)
        {
            for(j = 0; j < MAX_IDS_COUNT && j< IDs_CNT; j++)
            {
                CANFIFOList[FifoListNum].MASK_OR_ID[j] = IDs[j];
                INFOR("ch:%d, MASK_OR_ID: [%08x], j:%03d", FifoListNum, CANFIFOList[FifoListNum].MASK_OR_ID[j], j);
                //INFOR("ch:%d, MASK_OR_ID[%03d: %08x], ", FifoListNum, j,CANFIFOList[FifoListNum].MASK_OR_ID[j], );
            }
        }
    }

    CANFIFOList[FifoListNum].Flag = flag; /* 已配置。 */


    return ERROR_OK;
}

/*
 *
 *
 */
int32 CANFIFO_DeleteNode(FIFOClass * CanFIFOObject)
{
    int i;
    for(i = 0; i < CANFIFONUM(MaxCanChannelNum, MaxFifoTypeNum); i++)
    {
        if(CANFIFOList[i].CanFIFOObject == CanFIFOObject)
        {
            CANFIFOList[i].Flag = 0;
            CANFIFOList[i].MASK_OR_ID_CNT = 0;
            break;
        }
    }

    return ERROR_OK;
}
