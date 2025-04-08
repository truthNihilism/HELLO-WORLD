///////////////////////////////////////////////////////////////////////////////////////////////////////
//FIFO定义
///////////////////////////////////////////////////////////////////////////////////////////////////////
#include "FIFO.h"
int32 FIFO_Output(FIFO*fifo, u8*data)
{
	if(fifo == NULL)
	{
		return FIFO_NULL;
	}
	if(fifo->data == NULL)
	{
		return FIFO_DATA_NULL;
	}
	if(fifo->tail == fifo->head)
	{
		return FIFO_NULL;
	}
	memcpy(data, fifo->data+fifo->NodeSize*fifo->head, fifo->NodeSize);
	fifo->head = (fifo->head+1)%fifo->maxCnt;

	return ERROR_OK;
}

int32 FIFO_Input(FIFO*fifo, u8*data)
{
	if(fifo == NULL)
	{
		return FIFO_NULL;
	}
	if(fifo->data == NULL)
	{
		return FIFO_DATA_NULL;
	}
	if(((fifo->tail + 1) % fifo->maxCnt) == fifo->head )
	{
		return FIFO_FULL;
	}
	memcpy(fifo->data+fifo->NodeSize*fifo->tail, data, fifo->NodeSize);
	fifo->tail = (fifo->tail+1)%fifo->maxCnt;
	return ERROR_OK;
}

/*
 * param:
 *         delflag:是否删除node
 *
 * */
int32 FIFO_OutputEx(FIFO*fifo, u8*data, u32 *len, u8 delflag)
{
    u32 head = 0;
	u32 count = 0;
	u32 AllCount = 0;
	if(fifo == NULL)
	{
		return FIFO_NULL;
	}
	if(fifo->data == NULL)
	{
		return FIFO_DATA_NULL;
	}
	if(fifo->tail == fifo->head)
	{
		return FIFO_NULL;
	}
    head = fifo->head;
	AllCount = (fifo->maxCnt + fifo->tail -fifo->head)%fifo->maxCnt;
	if(AllCount < len[0])
	{
		len[0] = AllCount;
	}
	if(fifo->tail < fifo->head)
	{
		count = fifo->maxCnt - fifo->head;
		if(len[0] <= count)
		{
			memcpy(data, fifo->data+fifo->NodeSize*fifo->head, fifo->NodeSize*len[0]);
			fifo->head = (fifo->head+len[0])%fifo->maxCnt;
			if(!delflag) fifo->head = head;
			count = len[0];
			return ERROR_OK;
		}
		else
		{
			memcpy(data, fifo->data+fifo->NodeSize*fifo->head, fifo->NodeSize*count);
			fifo->head = 0;
		}
	}

	memcpy(data+fifo->NodeSize*count, fifo->data+fifo->NodeSize*fifo->head, fifo->NodeSize*(len[0]-count));
	fifo->head = (fifo->head+len[0]-count)%fifo->maxCnt;
    if(!delflag) fifo->head = head;
	return ERROR_OK;
}

int32 FIFO_InputEx(FIFO*fifo, u8*data, u32 *len)
{
	u32 count = 0;
	u32 AllCount = 0;
	if(fifo == NULL)
	{
		return FIFO_NULL;
	}
	if(fifo->data == NULL)
	{
		return FIFO_DATA_NULL;
	}
	if((fifo->tail+1)%fifo->maxCnt == fifo->head )
	{
		return FIFO_FULL;
	}
	AllCount = (fifo->maxCnt + fifo->tail -fifo->head)%fifo->maxCnt;
    AllCount = fifo->maxCnt - AllCount - 1;
	if(AllCount < len[0])
	{
		len[0] = AllCount;
	}

	if(fifo->tail >= fifo->head)
	{
		count = fifo->maxCnt - fifo->tail;
		if(fifo->head == 0)
		{
			count--;
		}
		if(len[0] <= count)
		{
			memcpy(fifo->data+fifo->NodeSize*fifo->tail, data, fifo->NodeSize*len[0]);
			fifo->tail = (fifo->tail+len[0])%fifo->maxCnt;
			count = len[0];
			return ERROR_OK;
		}
		else
		{
			memcpy(fifo->data+fifo->NodeSize*fifo->tail, data, fifo->NodeSize*count);
			fifo->tail = 0;
		}

	}
	memcpy(fifo->data+fifo->NodeSize*fifo->tail, data+fifo->NodeSize*count, fifo->NodeSize*(len[0]-count));
	fifo->tail = (fifo->tail+len[0]-count)%fifo->maxCnt;
	return ERROR_OK;
}

u32 FIFO_GetCount(FIFO*fifo)
{
	int32 count = 0;
	if(fifo == NULL)
	{
		return count;
	}
	if(fifo->data == NULL)
	{
		return count;
	}
	count = (fifo->maxCnt + fifo->tail -fifo->head)%fifo->maxCnt;
	return count;
}

void FIFO_Clear(FIFO*fifo)
{
	fifo->tail = fifo->head = 0;
}

