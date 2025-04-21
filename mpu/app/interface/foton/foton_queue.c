/****************************************************************
 file:         foton_queue.h
 description:  the header file of log_queue definition
 date:         2020/4/26
 author        liguang
 ****************************************************************/
#include <string.h>
#include <assert.h>
#include "foton_queue.h"

/****************************************************************
 function:     _foton_init_queue_
 description:  init queue
 input:        
 output:       none
 return:       none
 ****************************************************************/
 #if 1
static void _foton_init_queue_(P_FOTON_QUEUE q)
{
    if (NULL == q)
    {
        return;
    }

    q->head = 0;
    q->tail = 0;
    memset(q->buf, 0, FOTON_BUFF_MAXSIZE*sizeof(acc_dec_cache_data_t));
    return;
}
#endif
/****************************************************************
 function:     foton_queue_is_empty
 description:  whether the queue is empty
 input:        P_LOG_QUEUE q
 output:       none
 return:       false indicates is not empty;
 true indicates is empty
 ****************************************************************/
bool foton_queue_is_empty(P_FOTON_QUEUE q)
{
    if (NULL == q)
    {
        return false;
    }

    if (q->head == q->tail)
    {
        return true;
    }
    else
    {
        return false;
    }
}

/****************************************************************
 function:     foton_queue_is_full
 description:  whether the queue is full
 input:        P_LOG_QUEUE q
 output:       none
 return:       false indicates is not full;
 true indicates is full
 ****************************************************************/
bool foton_queue_is_full(P_FOTON_QUEUE q)
{
    if (NULL == q)
    {
        return false;
    }

    if (q->head == (q->tail + 1))
    {
        return true;
    }
    else
    {
        return false;
    }
}

/****************************************************************
 function:     foton_enqueue
 description:  push log_msg to queue
 input:        P_LOG_QUEUE q
 const 
 output:       none
 return:       false indicates failed;
 true indicates successful
 ****************************************************************/
bool foton_enqueue(P_FOTON_QUEUE q, acc_dec_cache_data_t *data, int num)
{
#if 0
    if (NULL == q)
    {
        return false;
    }

    if (true == foton_queue_is_full(q))
    {
        return false;
    }
    else
    {
		//q->buf[q->tail] = data;
		memcpy(&(q->buf[q->tail]),data,sizeof(acc_dec_cache_data_t));
        q->tail = (q->tail + num) % FOTON_BUFF_MAXSIZE;
        return true;
    }
#endif
}

/****************************************************************
 function:     foton_dequeue
 description:  pull cmd from queue
 input:        P_LOG_QUEUE q

 output:       none
 return:       false indicates failed;
 true indicates successful
 ****************************************************************/
bool foton_dequeue(P_FOTON_QUEUE q, acc_dec_cache_data_t *data, int num)
{
#if 0
    if (NULL == q)
    {
        return false;
    }

    if (true == foton_queue_is_empty(q))
    {
        return false;
    }
    else
    {
       // *data = q->buf[q->head];
        memcpy(data,&(q->buf[q->head]),sizeof(acc_dec_cache_data_t));
        q->head = (q->head + num) % FOTON_BUFF_MAXSIZE;
        return true;
    }
#endif
}


/****************************************************************
 function:     foton_clear_queue
 description:  clean queue by q
 input:        P_AT_QUEUE q
 output:       none
 return:       none
 ****************************************************************/
void foton_clear_queue(P_FOTON_QUEUE q)
{
    //_foton_init_queue_(q);
}

/****************************************************************
 function:     foton_queue_get_len
 description:  get the length of queue
 input:        P_AT_QUEUE q
 output:       none
 return:       int
 ****************************************************************/
int foton_queue_get_len(P_FOTON_QUEUE q)
{
    if (NULL == q)
    {
        return false;
    }

    if (q->tail >= q->head)
    {
        return (q->tail - q->head);
    }
    else
    {
        return (q->tail - q->head + FOTON_BUFF_MAXSIZE);
    }
}

/****************************************************************
 function:     foton_init_queue
 description:  init the two queue
 input:        none
 output:       none
 return:       none
 ****************************************************************/
void foton_init_queue(void)
{
#if 0
    _foton_init_queue_(&acc_queue);
	_foton_init_queue_(&dec_queue);
#endif
}

