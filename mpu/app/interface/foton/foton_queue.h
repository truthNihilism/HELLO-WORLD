/****************************************************************
 file:         foton_queue.h
 description:  the header file of log_queue definition
 date:         2020/4/26
 author        liguang
 ****************************************************************/
#ifndef __FOTON_QUEUE_H__
#define __FOTON_QUEUE_H__
#include <stdbool.h>

#define FOTON_BUFF_MAXSIZE (500)

//typedef unsigned int uint32_t;

typedef struct
{
	int start_longitude;			//开始经度
	int start_latitude;				//开始纬度
    float speed;
}acc_dec_cache_data_t;
typedef struct
{
    int head;
    int tail;
    acc_dec_cache_data_t buf[FOTON_BUFF_MAXSIZE];
} FOTON_QUEUE, *P_FOTON_QUEUE;

void foton_init_queue(void);

bool foton_is_full(P_FOTON_QUEUE q);
bool foton_is_empty(P_FOTON_QUEUE q);

void foton_clear_queue(P_FOTON_QUEUE q);
int foton_queue_get_len(P_FOTON_QUEUE q);

bool foton_dequeue(P_FOTON_QUEUE q, acc_dec_cache_data_t* data, int num);
bool foton_enqueue(P_FOTON_QUEUE q, acc_dec_cache_data_t* data, int num);

extern void foton_init_queue(void);


extern FOTON_QUEUE acc_queue;
extern FOTON_QUEUE dec_queue;


#endif  /*!__FOTON_QUEUE_H__*/

