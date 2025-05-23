#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include "foton.h"
#include "log_038.h"
#include "cfg_api.h"
#include "tcom_api.h"
#include "at_api.h"
#include "gb32960_api.h"
#include "shell_api.h"
#include "pm_api.h"
#ifdef FUNC_CAR_38
#include "ft_uds_tbox_rule.h"
#endif
#include "foton_api.h"
#ifdef FOTON_AUTO_REG
#include "udef_cfg_api.h"
#endif
#include <pthread.h>
#include "can_api.h"
#include "bcd.h" 
#include<sys/time.h>
#include "com_app_def.h"
#include "diag.h"
#include "dir.h"
#include "file.h"
#include "sock_api.h"

#define CAN_SAMPLE_CACHE_PATH   COM_SDCARD_DIR"/can_sample/"
//#define CAN_SAMPLE_CACHE_SIZE   (1 << 16)
//#define CAN_SAMPLE_CACHE_MASK   (FT_CACHE_SIZE - 1)
#define CAN_SAMPLE_CACHE_GRADE  100
#define ALL_CAN_SAMPLE_QUEUE_LIMIT 2000

#define CAN_BUS_DATA_REPORT_MAJOR_VER   CAN_BUS_DATA_OR_LC_DATA_MAJOR_VER
#define CAN_BUS_DATA_REPORT_MINOR_VER   CAN_BUS_DATA_OR_LC_DATA_MINOR_VER

WRITE_DATA_EMMC_STATUS can_sample_task0_write_emmc_and_send=WRITE_DATA_EMMC_NOTHING;
WRITE_DATA_EMMC_STATUS can_sample_task1_write_emmc_and_send=WRITE_DATA_EMMC_NOTHING;
WRITE_DATA_EMMC_STATUS can_sample_task2_write_emmc_and_send=WRITE_DATA_EMMC_NOTHING;

CAN_SAMPLE_FN can_sample_send[3]={0};

//pthread_mutex_t can_queue_mutex, can_sample_mutex, can_queue_tmp_mutex;
#if 1
pthread_mutex_t can_queue_mutex1,can_sample_mutex1,can_queue_tmp_mutex1;
pthread_mutex_t can_queue_mutex2,can_sample_mutex2,can_queue_tmp_mutex2;
pthread_mutex_t can_queue_mutex3,can_sample_mutex3,can_queue_tmp_mutex3;
pthread_mutex_t cb_foton_mutex1,cb_foton_mutex2,cb_foton_mutex3;
pthread_mutex_t can_sample_task0_write_emmc_and_send_mutex,can_sample_task1_write_emmc_and_send_mutex,can_sample_task2_write_emmc_and_send_mutex;

pthread_mutex_t send_mutex;

void can_sample_lock(uint8_t i)
{
    switch(i)
    {
        case 0:
            pthread_mutex_lock(&can_sample_mutex1);
            break;
        case 1:
            pthread_mutex_lock(&can_sample_mutex2);
            break;
        case 2:
            pthread_mutex_lock(&can_sample_mutex3);
            break;
        default:
            break;
    }
}

int can_sample_try_lock(uint8_t i)
{
    int ret;
    switch(i)
    {
        case 0:
            ret = pthread_mutex_trylock(&can_sample_mutex1);
            break;
        case 1:
            ret = pthread_mutex_trylock(&can_sample_mutex2);
            break;
        case 2:
            ret = pthread_mutex_trylock(&can_sample_mutex3);
            break;
        default:
            ret = -1;
            break;
    }
    return ret;
}

void can_sample_unlock(uint8_t i)
{
    switch(i)
    {
        case 0:
            pthread_mutex_unlock(&can_sample_mutex1);
            break;
        case 1:
            pthread_mutex_unlock(&can_sample_mutex2);
            break;
        case 2:
            pthread_mutex_unlock(&can_sample_mutex3);
            break;
        default:
            break;
    }
}

void can_queue_lock(uint8_t i)
{
    switch(i)
    {
        case 0:
            pthread_mutex_lock(&can_queue_mutex1);
            break;
        case 1:
            pthread_mutex_lock(&can_queue_mutex2);
            break;
        case 2:
            pthread_mutex_lock(&can_queue_mutex3);
            break;
        default:
            break;
    }
}

void can_queue_unlock(uint8_t i)
{
    switch(i)
    {
        case 0:
            pthread_mutex_unlock(&can_queue_mutex1);
            break;
        case 1:
            pthread_mutex_unlock(&can_queue_mutex2);
            break;
        case 2:
            pthread_mutex_unlock(&can_queue_mutex3);
            break;
        default:
            break;
    }
}

void can_queue_tmp_lock(uint8_t i)
{
    switch(i)
    {
        case 0:
            pthread_mutex_lock(&can_queue_tmp_mutex1);
            break;
        case 1:
            pthread_mutex_lock(&can_queue_tmp_mutex2);
            break;
        case 2:
            pthread_mutex_lock(&can_queue_tmp_mutex3);
            break;
        default:
            break;
    }
}

void can_queue_tmp_unlock(uint8_t i)
{
    switch(i)
    {
        case 0:
            pthread_mutex_unlock(&can_queue_tmp_mutex1);
            break;
        case 1:
            pthread_mutex_unlock(&can_queue_tmp_mutex2);
            break;
        case 2:
            pthread_mutex_unlock(&can_queue_tmp_mutex3);
            break;
        default:
            break;
    }
}

void cb_foton_lock(uint8_t i)
{
    switch(i)
    {
        case 0:
            pthread_mutex_lock(&cb_foton_mutex1);
            break;
        case 1:
            pthread_mutex_lock(&cb_foton_mutex2);
            break;
        case 2:
            pthread_mutex_lock(&cb_foton_mutex3);
            break;
        default:
            break;
    }
}

void cb_foton_unlock(uint8_t i)
{
    switch(i)
    {
        case 0:
            pthread_mutex_unlock(&cb_foton_mutex1);
            break;
        case 1:
            pthread_mutex_unlock(&cb_foton_mutex2);
            break;
        case 2:
            pthread_mutex_unlock(&cb_foton_mutex3);
            break;
        default:
            break;
    }
}

#endif

can_task_sample_t can_sample_task[CAN_TASK_NUM] =
{
    {FT_CAN_SAMPLE_INVALID, CAN_SAMPLE_INVALID, {0}, 0, 0, 0, {{0,0,0}}, 0, {0,0}, 0, 0, {0,0,{{0,{0}}}}, 0, {0}, 0, 0, {0}},
};

CAN_RX_QUEUE can_sample_all_tmp_buf[3];

bool can_sample_tmp_dequeue(P_CAN_RX_QUEUE q, CAN_RX_STR *rsq, uint8_t i);
int can_sample_queue_tmp_get_len(P_CAN_RX_QUEUE q, uint8_t i);
static int can_sample_cache_load(uint8_t i, uint16_t num, uint8_t *buf, int *len);

int insert_can_sample_task(ft_can_sample_para_set_t can_sample_para_set ,uint8_t *task_num)
{
    int ret = 0;
    uint8_t i,j,k;
    
    for(i=0;i<CAN_TASK_NUM;i++)
    {
        cb_foton_lock(i);
        if(can_sample_try_lock(i) == 0)
        {
            if(can_sample_task[i].can_sample_type == FT_CAN_SAMPLE_INVALID)
            {
                if(can_sample_para_set.can_sample_type == FT_CAN_SAMPLE_MULTI_ID)
                {
                    can_sample_task[i].can_sample_type = can_sample_para_set.can_sample_type;
                    can_sample_task[i].can_sample_channel = can_sample_para_set.sample_channel;
                    memcpy(can_sample_task[i].can_start_time, can_sample_para_set.can_start_time, 6);
                    can_sample_task[i].id_num = can_sample_para_set.can_sample_id_num;
                    for(j=0;j<can_sample_task[i].id_num;j++)
                    {
                        can_sample_task[i].can_sample_id_count[j].id = can_sample_para_set.can_sample_id[j];
                        can_sample_task[i].can_sample_id_count[j].total_count = can_sample_para_set.can_sample_count_each_id;
                        can_sample_task[i].can_sample_id_count[j].recv_count = 0;
                    }
                }
                else
                {
                    if(can_sample_para_set.can_sample_type == FT_CAN_SAMPLE_ALL_ID)
                    {
                        can_sample_task[i].can_sample_type = can_sample_para_set.can_sample_type;
                        can_sample_task[i].can_sample_channel = can_sample_para_set.sample_channel;
                        memcpy(can_sample_task[i].can_start_time, can_sample_para_set.can_start_time, 6);
                        can_sample_task[i].total_time = can_sample_para_set.can_sample_total_time;
                        can_sample_task[i].can_sample_all_flag = 1;
                        log_i(LOG_FOTON, "can_sample_task[%d] total_time[%d]",i,can_sample_task[i].total_time);
                    } 
                }
                
                if(tm_start(can_sample_task[i].timeout_fd, CAN_SAMPLE_TIME, TIMER_TIMEOUT_REL_PERIOD))
                {
                    log_e(LOG_FOTON, "start %dst can sample task timer failed");
                    can_sample_task[i].can_sample_type = FT_CAN_SAMPLE_INVALID;
                    ret = -2;
                }
                
                log_i(LOG_FOTON, "can_sample_task[%d] can_sample_type[%d], can_sample_channel[%d]",i,can_sample_para_set.can_sample_type,can_sample_task[i].can_sample_channel);
                log_i(LOG_FOTON, "can_sample_task[%d] can_start_time %d-%d-%d %d:%d:%d",i,can_sample_task[i].can_start_time[0],can_sample_task[i].can_start_time[1],can_sample_task[i].can_start_time[2],can_sample_task[i].can_start_time[3],can_sample_task[i].can_start_time[4],can_sample_task[i].can_start_time[5]);
                log_i(LOG_FOTON, "can_sample_task[%d] id_num[%d]",i,can_sample_task[i].id_num);
                for(k=0;k<can_sample_task[i].id_num;k++)
                {
                    log_i(LOG_FOTON, "can_sample_task[%d] id[%#x] count[%d]",i,can_sample_task[i].can_sample_id_count[k].id,can_sample_task[i].can_sample_id_count[k].total_count);
                }
    //            can_sample_unlock(i);
                can_sample_unlock(i);
                cb_foton_unlock(i);
                break;
            }
            can_sample_unlock(i);
        }
//        can_sample_unlock(i);
        cb_foton_unlock(i);
    }
    
    if(i == CAN_TASK_NUM)
    {
        ret = -1;
    }

    if(ret == 0)
    {
        *task_num = i;
    }

    return ret;
}

int delete_can_sample_task(uint8_t ret)
{
    if((ret < 0) || (ret >= CAN_TASK_NUM))
    {
//        log_e(LOG_FOTON,"can_task_num is exceed limit");
        return -1;
    }
//    pthread_mutex_lock(&can_sample_mutex);
    
    can_sample_task[ret].can_sample_type = FT_CAN_SAMPLE_INVALID;
    can_sample_task[ret].can_sample_all_flag = 0;
    can_sample_task[ret].first_send_flag = 0;
    can_sample_task[ret].send_flag = 0;
    can_sample_task[ret].id_num = 0;
//    tm_stop(can_sample_task[ret].timeout_fd);
    file_delete(can_sample_task[ret].file_name);
    memset(can_sample_task[ret].file_name,0,sizeof(can_sample_task[ret].file_name));
    can_sample_task[ret].w_index = 0;
    can_sample_task[ret].r_index = 0;
    set_task_write_emmc_and_send_status(ret,WRITE_DATA_EMMC_NOTHING);
//    pthread_mutex_unlock(&can_sample_mutex);
    
    return 0;
}

void can_sample_init_queue(P_CAN_RX_QUEUE q)
{
    if (NULL == q)
    {
        return;
    }

    q->head = 0;
    q->tail = 0;
    memset(q->can_info, 0, sizeof(CAN_RX_STR) * CAN_BUF_MAX);
    return;
}

bool can_sample_is_empty(P_CAN_RX_QUEUE q, uint8_t i)
{
    if (NULL == q)
    {
        return false;
    }

//    pthread_mutex_lock(&can_queue_mutex);
    can_queue_lock(i);

    if (q->head == q->tail)
    {
//        pthread_mutex_unlock(&can_queue_mutex);
        can_queue_unlock(i);
        return true;
    }
    else
    {
//        pthread_mutex_unlock(&can_queue_mutex);
        can_queue_unlock(i);
        return false;
    }
}

bool can_sample_is_full(P_CAN_RX_QUEUE q, uint8_t i)
{
    if (NULL == q)
    {
        return false;
    }

//    pthread_mutex_lock(&can_queue_mutex);
    can_queue_lock(i);
    if (q->head == (q->tail + 1) % CAN_BUF_MAX)
    {
//        pthread_mutex_unlock(&can_queue_mutex);
        can_queue_unlock(i);
        return true;
    }
    else
    {
//        pthread_mutex_unlock(&can_queue_mutex);
        can_queue_unlock(i);
        return false;
    }
}

bool can_sample_enqueue(P_CAN_RX_QUEUE q, CAN_RX_STR *rsq, uint8_t i)
{
    if (NULL == q || NULL == rsq)
    {
        return false;
    }

    if (true == can_sample_is_full(q,i))
    {
        return false;
    }
    else
    {
//        pthread_mutex_lock(&can_queue_mutex);
        can_queue_lock(i);
        memcpy(&q->can_info[q->tail], rsq, sizeof(CAN_RX_STR));
        q->tail = (q->tail + 1) % CAN_BUF_MAX;
//        pthread_mutex_unlock(&can_queue_mutex);
        can_queue_unlock(i);
        return true;
    }
}

bool can_sample_dequeue(P_CAN_RX_QUEUE q, CAN_RX_STR *rsq, uint8_t i)
{
    if (NULL == q || NULL == rsq)
    {
        return false;
    }

    if (true == can_sample_is_empty(q,i))
    {
        return false;
    }
    else
    {
//        pthread_mutex_lock(&can_queue_mutex);
        can_queue_lock(i);
        memcpy(rsq, &q->can_info[q->head],sizeof(CAN_RX_STR));
        q->head = (q->head + 1) % CAN_BUF_MAX;
//        pthread_mutex_unlock(&can_queue_mutex);
        can_queue_unlock(i);
        return true;
    }
}

void can_sample_clear_queue(P_CAN_RX_QUEUE q)
{
    can_sample_init_queue(q);
}

int can_sample_queue_get_len(P_CAN_RX_QUEUE q, uint8_t i)
{
    int len = 0;
    if (NULL == q)
    {
        return 0;
    }

//    pthread_mutex_lock(&can_queue_mutex);
    can_queue_lock(i);
    
    if (q->tail >= q->head)
    {
        len = (q->tail - q->head);
    }
    else
    {
        len = (q->tail - q->head + CAN_BUF_MAX);
    }
	
//    pthread_mutex_unlock(&can_queue_mutex);
    can_queue_unlock(i);

    return len;
}

int can_sample_st(void)
{
    int i;
    
    for(i=0;i<CAN_TASK_NUM;i++)
    {
//        can_sample_lock(i);
        cb_foton_lock(i);
        if(can_sample_try_lock(i) == 0)
        {
            if(can_sample_task[i].can_sample_type != FT_CAN_SAMPLE_INVALID)
            {
                can_sample_unlock(i);
                cb_foton_unlock(i);
                break;
            }
            can_sample_unlock(i);
            cb_foton_unlock(i);
            continue;
        }
        cb_foton_unlock(i);
        return 1;
    }

    if(i == CAN_TASK_NUM)
    {
        return 0;
    }

    return 1;
}

int can_sample_send_st(void)
{
    int i;
//    pthread_mutex_lock(&can_sample_mutex);
    
    for(i=0;i<CAN_TASK_NUM;i++)
    {
        cb_foton_lock(i);
        if(can_sample_try_lock(i) == 0)
        {
            if((can_sample_task[i].can_sample_type != FT_CAN_SAMPLE_INVALID) && (can_sample_task[i].send_flag == 0))
            {
                can_sample_unlock(i);
                cb_foton_unlock(i);
                break;
            }
            can_sample_unlock(i);
            cb_foton_unlock(i);
            continue;
        }
        cb_foton_unlock(i);
    }

    if(i == CAN_TASK_NUM)
    {
//        pthread_mutex_unlock(&can_sample_mutex);
        return 0;
    }
    
//    pthread_mutex_unlock(&can_sample_mutex);

    return i+1;
}

uint32_t can_sample_data_save_multi(int total_pack_num, int pack_num, int can_data_len, uint8_t *buf, uint8_t task_num)
{
    uint32_t len = 0;
    RTCTIME time;
//    uint8_t ret;
    unsigned int i;
    CAN_RX_STR rsq;
    unsigned int send_data_max;
    int cs;

    len = can_sample_pack_head(0x0D,0xFE,buf);

    buf[len++] = 0;
    buf[len++] = 0;

    tm_get_abstime(&time);
//    ret = bin2bcd_time(&time,buf);
    buf[len++] = time.year - 2000;
    buf[len++] = time.mon;
    buf[len++] = time.mday;
    buf[len++] = time.hour;
    buf[len++] = time.min;
    buf[len++] = time.sec;

//    log_i(LOG_FOTON, "can_sample_data_time %d-%d-%d %d:%d:%d",buf[0],buf[1],buf[2],buf[3],buf[4],buf[5]);


//    len += 6;

    memcpy(&buf[len], &can_sample_task[task_num].can_start_time, 6);

    len +=6;

    buf[len++] = CAN_BUS_DATA_REPORT_MAJOR_VER;
    buf[len++] = CAN_BUS_DATA_REPORT_MINOR_VER;

    buf[len++] = (total_pack_num >> 8) & 0xFF;

    buf[len++] = total_pack_num & 0xFF;

    buf[len++] = (pack_num >> 8) & 0xFF;

    buf[len++] = pack_num & 0xFF;
        
    buf[len++] = can_sample_task[task_num].can_sample_type;
//    log_i(LOG_FOTON, "the %dst task can data type is %s",task_num,(can_sample_task[task_num].can_sample_type - 1) ? "all" : "multi");

    buf[len++] = can_sample_task[task_num].can_sample_channel;
//    log_i(LOG_FOTON, "the %dst task can data type is %d",task_num,can_sample_task[task_num].can_sample_channel);

    buf[len++] = (can_data_len >> 16) & 0xFF;

    buf[len++] = (can_data_len >> 8) & 0xFF;

    buf[len++] = can_data_len & 0xFF;

    send_data_max = ((can_data_len - CAN_SAMPLE_NUM_IN_PACK * (pack_num - 1)) > CAN_SAMPLE_NUM_IN_PACK) ? CAN_SAMPLE_NUM_IN_PACK : (can_data_len - CAN_SAMPLE_NUM_IN_PACK * (pack_num - 1));

    buf[len++] = (send_data_max >> 8) & 0xFF;

    buf[len++] = send_data_max & 0xFF;

    send_data_max = ((can_data_len - CAN_SAMPLE_NUM_IN_PACK * (pack_num - 1)) > CAN_SAMPLE_NUM_IN_PACK) ? CAN_SAMPLE_NUM_IN_PACK : (can_data_len - CAN_SAMPLE_NUM_IN_PACK * (pack_num - 1));

    for(i=0;i<send_data_max;i++)
    {
        if(can_sample_dequeue(&can_sample_task[task_num].can_sample_queue, &rsq, task_num) == true)
        {
            buf[len++] = (rsq.id >> 24) & 0xFF;
            buf[len++] = (rsq.id >> 16) & 0xFF;
            buf[len++] = (rsq.id >> 8) & 0xFF;
            buf[len++] = rsq.id & 0xFF;
            memcpy(&buf[len],rsq.data,8);
            len += 8;
        }
        else
        {
            log_e(LOG_FOTON, "the %dst task can data dequeue failed");
        }
    }

    buf[22] = (len - 24) >> 8;
    buf[23] = (len - 24);

    cs = can_sample_checksum(buf, len);
    buf[len++] = cs;

//    protocol_dump(LOG_FOTON, "can sample", buf, len, 1);
    
    return len;
}

uint32_t can_sample_data_save_all(int total_pack_num, int pack_num, int can_data_len, int *file_pack_num, int *file_pack_remain, uint8_t *buf, uint8_t task_num)
{
    int len = 0;
    RTCTIME time;
//    uint8_t ret;
    unsigned int i;
    CAN_RX_STR rsq;
    unsigned int send_data_max;
    int lenth;
    int tmp;
    int cs;

    len = can_sample_pack_head(0x0D,0xFE,buf);

    buf[len++] = 0;
    buf[len++] = 0;
    
    tm_get_abstime(&time);

    buf[len++] = time.year - 2000;
    buf[len++] = time.mon;
    buf[len++] = time.mday;
    buf[len++] = time.hour;
    buf[len++] = time.min;
    buf[len++] = time.sec;

//    log_i(LOG_FOTON, "can_sample_data_time %d-%d-%d %d:%d:%d",buf[0],buf[1],buf[2],buf[3],buf[4],buf[5]);


//    len += 6;

    memcpy(&buf[len], &can_sample_task[task_num].can_start_time, 6);

    len +=6;

    buf[len++] = CAN_BUS_DATA_REPORT_MAJOR_VER;
    buf[len++] = CAN_BUS_DATA_REPORT_MINOR_VER;

    buf[len++] = (total_pack_num >> 8) & 0xFF;

    buf[len++] = total_pack_num & 0xFF;

    buf[len++] = (pack_num >> 8) & 0xFF;

    buf[len++] = pack_num & 0xFF;
    
    buf[len++] = can_sample_task[task_num].can_sample_type;
//    log_i(LOG_FOTON, "the %dst task can data type is %s",task_num,(can_sample_task[task_num].can_sample_type - 1) ? "all" : "multi");

    buf[len++] = can_sample_task[task_num].can_sample_channel;
//    log_i(LOG_FOTON, "the %dst task can data type is %d",task_num,can_sample_task[task_num].can_sample_channel);

    buf[len++] = (can_data_len >> 16) & 0xFF;

    buf[len++] = (can_data_len >> 8) & 0xFF;

    buf[len++] = can_data_len & 0xFF;

    send_data_max = ((can_data_len - CAN_SAMPLE_NUM_IN_PACK * (pack_num - 1)) > CAN_SAMPLE_NUM_IN_PACK) ? CAN_SAMPLE_NUM_IN_PACK : (can_data_len - CAN_SAMPLE_NUM_IN_PACK * (pack_num - 1));

    buf[len++] = (send_data_max >> 8) & 0xFF;

    buf[len++] = send_data_max & 0xFF;
    
//    log_e(LOG_FOTON, "file_pack_num %d , *file_pack_remain %d",*file_pack_num,*file_pack_remain);

    if((*file_pack_num) > 0)
    {
        if(can_sample_cache_load(task_num,CAN_SAMPLE_NUM_IN_PACK,&buf[len], &lenth) != CAN_SAMPLE_NUM_IN_PACK)
        {
            log_e(LOG_FOTON, "aaa get %d frame from EMMC failed",CAN_SAMPLE_NUM_IN_PACK);
            return 0;
        }
        *file_pack_num = *file_pack_num - 1;
        len += lenth;
    }
    else
    {
//        send_data_max = ((can_data_len - CAN_SAMPLE_NUM_IN_PACK * (pack_num - 1)) > CAN_SAMPLE_NUM_IN_PACK) ? CAN_SAMPLE_NUM_IN_PACK : (can_data_len - CAN_SAMPLE_NUM_IN_PACK * (pack_num - 1));
        if((*file_pack_remain)>0)
        {
            tmp = can_sample_cache_load(task_num,*file_pack_remain,&buf[len], &lenth);
            if(tmp != (*file_pack_remain))
            {
                log_e(LOG_FOTON, "bbb get %d frame from EMMC failed %d",*file_pack_remain,tmp);
                return 0;
            }
            *file_pack_remain = 0;
            len += lenth;
        }
        else
        {
            tmp = 0;
        }
        tmp = send_data_max-tmp;
//        log_e(LOG_FOTON, "send_data_max %d tmp %d",send_data_max,tmp);
        for(i=0;i<tmp;i++)
        {
//            log_e(LOG_FOTON, "i %d",i);
            if(can_sample_dequeue(&can_sample_task[task_num].can_sample_queue, &rsq, task_num) == true)
            {
                buf[len++] = (rsq.id >> 24) & 0xFF;
                buf[len++] = (rsq.id >> 16) & 0xFF;
                buf[len++] = (rsq.id >> 8) & 0xFF;
                buf[len++] = rsq.id & 0xFF;
                memcpy(&buf[len],rsq.data,8);
                len += 8;
            }
            else
            {
                if(can_sample_tmp_dequeue(&can_sample_all_tmp_buf[task_num], &rsq, task_num) == true)
                {
                    buf[len++] = (rsq.id >> 24) & 0xFF;
                    buf[len++] = (rsq.id >> 16) & 0xFF;
                    buf[len++] = (rsq.id >> 8) & 0xFF;
                    buf[len++] = rsq.id & 0xFF;
                    memcpy(&buf[len],rsq.data,8);
                    len += 8;
                }
                else
                {
                    log_e(LOG_FOTON, "the %dst task can data dequeue failed",task_num);
                    return 0;
                }
            }
        }
    }

    buf[22] = (len - 24) >> 8;
    buf[23] = (len - 24);
//    log_i(LOG_FOTON,"len %d",len);
    cs = can_sample_checksum(buf, len);
//    log_i(LOG_FOTON,"cs %d",cs);
    buf[len++] = cs;

//    protocol_dump(LOG_FOTON, "can sample", buf, len, 1);
    
    return len;
}

int can_sample_creat_timer(void)
{
	int ret=0;
#ifdef FUNC_CAR_38
	uint8_t i;
	for(i=0;i<CAN_TASK_NUM;i++)
	{
		ret |= tm_create(TIMER_REL, can_sample_task[i].timer_name, MPU_MID_FOTON, &can_sample_task[i].timeout_fd);
	}
#endif
	return ret;
}

void can_sample_timeout(unsigned int msgid)
{
	uint8_t i;
	for(i=0;i<CAN_TASK_NUM;i++)
	{
//        can_sample_lock(i);
        if(msgid == can_sample_task[i].timer_name)
		{
			log_e(LOG_FOTON, "can_sample_timeout [%dst task],[%d-%d-%d %d:%d:%d],[%s]",i,can_sample_task[i].can_start_time[0],can_sample_task[i].can_start_time[1],can_sample_task[i].can_start_time[2],can_sample_task[i].can_start_time[3],can_sample_task[i].can_start_time[4],can_sample_task[i].can_start_time[5],(can_sample_task[i].can_sample_type - 1) ? "all" : "multi");
			tm_stop(can_sample_task[i].timeout_fd);
            can_sample_task[i].send_flag = 1;
//            delete_can_sample_task(i);
		}
//        can_sample_unlock(i);
	}
}


int can_sample_cache_read(int fd, uint8_t *buf, int len)
{
    int rlen = 0;

    while (rlen < len)
    {
        /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

        if (DIAG_EMMC_OK != get_emmc_status())
        {
            log_e(LOG_FOTON, "emmc status error");
            return -2; //formatting
        }

        /* RF_BUG00118-yuzm end-> */

        int ret = read(fd, buf + rlen, len - rlen);

        if (ret < 0)
        {
            if (EINTR == errno)
            {
                continue;
            }

            return -1;
        }

        if (ret == 0)
        {
            break;
        }

        rlen += ret;
    }

    return rlen;
}

int can_sample_cache_write(int fd, uint8_t *buf, int len)
{
    int wlen = 0;

    while (wlen < len)
    {
        /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

        if (DIAG_EMMC_OK != get_emmc_status())
        {
            log_e(LOG_FOTON, "emmc status error");
            return -2; //formatting
        }

        /* RF_BUG00118-yuzm end-> */

        int ret = write(fd, buf + wlen, len - wlen);

        if (ret < 0)
        {
            if (EINTR == errno)
            {
                continue;
            }

            return -1;
        }

        if (ret == 0)
        {
            break;
        }

        wlen += ret;
    }

    return wlen;
}

static int can_sample_cache_save_pack(int fd, int index, CAN_RX_STR *pack)
{
    int posi = index * sizeof(CAN_RX_STR), size = sizeof(CAN_RX_STR);

    return lseek(fd, posi, SEEK_SET) < 0 || can_sample_cache_write(fd, (uint8_t *)pack, size) != size;
}

static int can_sample_cache_load_pack(int fd, int index, CAN_RX_STR *pack)
{
    int posi = index * sizeof(CAN_RX_STR), size = sizeof(CAN_RX_STR);

    return lseek(fd, posi, SEEK_SET) < 0 || can_sample_cache_read(fd, (uint8_t *)pack, size) != size;
}

static int can_sample_cache_load(uint8_t i, uint16_t num, uint8_t *buf, int *lenth)
{
    int cnt = 0, fd;
    int len = 0;

    if (can_sample_task[i].r_index == can_sample_task[i].w_index)
    {
        return 0;
    }

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(can_sample_task[i].file_name, O_RDONLY)) < 0)
    {
        log_e(LOG_FOTON, "open cache_data fail, reset all index%s",can_sample_task[i].file_name);
        can_sample_task[i].r_index = can_sample_task[i].w_index;
        return 0;
    }

    while ((cnt < num) && (can_sample_task[i].r_index != can_sample_task[i].w_index))
    {
        CAN_RX_STR pack;

        if (can_sample_cache_load_pack(fd, can_sample_task[i].r_index, &pack) != 0)
        {
            log_e(LOG_FOTON, "read cache_data fail, index=%d", can_sample_task[i].r_index);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            can_sample_task[i].r_index = can_sample_task[i].w_index = 0;
            break;
        }

//        log_i(LOG_FOTON, "read data from cache_data, index=%d", can_sample_task[i].r_index);

        can_sample_task[i].r_index = (can_sample_task[i].r_index + 1);
        buf[cnt*12+0] = (pack.id >> 24) & 0xFF;
        buf[cnt*12+1] = (pack.id >> 16) & 0xFF;
        buf[cnt*12+2] = (pack.id >> 8) & 0xFF;
        buf[cnt*12+3] = pack.id & 0xFF;
        memcpy(&buf[len+4],pack.data,8);
        len += 12;
        cnt++;
    }
    *lenth = len;
#if 0
    if (cnt > 0)
    {
        log_i(LOG_FOTON, "read %d data from cache_data", cnt);
        ft_cache_save_info(ft_index_r, ft_index_w);
    }
#endif
    close(fd);
    return cnt;
}

static int can_sample_cache_save(uint8_t i)
{
    int cnt = 0, fd;

    if (dir_exists(CAN_SAMPLE_CACHE_PATH) == 0 &&
        dir_make_path(CAN_SAMPLE_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_FOTON, "open can sample cache path fail, reset all index");
        can_sample_task[i].r_index = can_sample_task[i].w_index = 0;
        return 0;
    }

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(can_sample_task[i].file_name, O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open cache_data fail, reset all index");
        can_sample_task[i].r_index = can_sample_task[i].w_index = 0;
        return 0;
    }
//    log_i(LOG_FOTON,"aaaaaa");
    while ((can_sample_queue_tmp_get_len(&can_sample_all_tmp_buf[i],i)) && (cnt < (100*CAN_SAMPLE_CACHE_GRADE)))
    {
        CAN_RX_STR pack;

        if(can_sample_tmp_dequeue(&can_sample_all_tmp_buf[i], &pack, i) == false)
        {
            log_e(LOG_FOTON, "dequeue can sample buf failed");
            break;
        }
        
        if (can_sample_cache_save_pack(fd, can_sample_task[i].w_index, &pack) != 0)
        {
            log_e(LOG_FOTON, "write cache_data fail, index=%d", can_sample_task[i].w_index);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            can_sample_task[i].r_index = can_sample_task[i].w_index = 0;
            break;
        }

//        log_i(LOG_FOTON, "write data to cache_data, index=%d", can_sample_task[i].w_index);

        can_sample_task[i].w_index = (can_sample_task[i].w_index + 1);
#if 0
        if (ft_index_r == ft_index_w)
        {
            log_e(LOG_FOTON, "cache_data overflow, lost index=%d", ft_index_r);
            ft_index_r = (ft_index_r + 1);
        }
#endif
        cnt++;
    }
#if 0
    if (cnt > 0)
    {
        log_i(LOG_FOTON, "write %d data to cache_data", cnt);
        ft_cache_save_info(ft_index_r, ft_index_w);
    }
#endif
//    log_i(LOG_FOTON, "tmp_buf %d h %d t%d",i,can_sample_all_tmp_buf[i].head,can_sample_all_tmp_buf[i].tail);
//    log_i(LOG_FOTON,"bbb,%d",tm_get_time());
    close(fd);
    return cnt;
}

int can_sample_cache_save_all(uint8_t i)
{
    int cnt = 0, fd;

    if (dir_exists(CAN_SAMPLE_CACHE_PATH) == 0 &&
        dir_make_path(CAN_SAMPLE_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_FOTON, "open cache path fail, reset all index");
        can_sample_task[i].r_index = can_sample_task[i].w_index = 0;
        return 0;
    }

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(can_sample_task[i].file_name, O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open cache_data fail, reset all index");
        can_sample_task[i].r_index = can_sample_task[i].w_index = 0;
        return 0;
    }

    while (can_sample_queue_tmp_get_len(&can_sample_all_tmp_buf[i],i) > 0)
    {
        CAN_RX_STR pack;

        if(can_sample_tmp_dequeue(&can_sample_all_tmp_buf[i], &pack, i) == false)
        {
            log_e(LOG_FOTON, "dequeue can sample buf failed");
            break;
        }

        if (can_sample_cache_save_pack(fd, can_sample_task[i].w_index, &pack) != 0)
        {
            log_e(LOG_FOTON, "write cache_data fail, index=%d", can_sample_task[i].w_index);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            can_sample_task[i].r_index = can_sample_task[i].w_index = 0;
            break;
        }

//        log_i(LOG_FOTON, "write data to cache_data, index=%d", can_sample_task[i].w_index);

        can_sample_task[i].w_index = (can_sample_task[i].w_index + 1);
#if 0
        if (ft_index_r == ft_index_w)
        {
            log_e(LOG_FOTON, "cache_data overflow, lost index=%d", ft_index_r);
            ft_index_r = (ft_index_r + 1) & FT_CACHE_MASK;
        }
#endif
        cnt++;
    }
#if 0
    if (cnt > 0)
    {
        log_i(LOG_FOTON, "write %d data to cache_data", cnt);
        ft_cache_save_info(ft_index_r, ft_index_w);
    }
#endif
    close(fd);
    return cnt;
}

void all_can_sample_st(void)
{
    uint8_t i;
    struct timeval tv_now;
//    pthread_mutex_lock(&can_sample_mutex);

    for(i=0;i<CAN_TASK_NUM;i++)
    {
        cb_foton_lock(i);
//        log_e(LOG_FOTON, "bbb try lock %d",i);
        if(can_sample_try_lock(i) == 0)
        {
            if((can_sample_task[i].can_sample_type == FT_CAN_SAMPLE_ALL_ID) && (can_sample_task[i].send_flag == 0) && (can_sample_task[i].can_sample_all_flag == 0))
            {
                gettimeofday(&tv_now, NULL);
                
                if(tv_now.tv_sec - can_sample_task[i].tv_now.tv_sec >= can_sample_task[i].total_time)
                {
                    log_i(LOG_FOTON, "ALL ID time is enough,[%d] [%d]",tv_now.tv_sec,can_sample_task[i].tv_now.tv_sec);
                    log_i(LOG_FOTON, "can_sample_task %dst total_time[%d]",i,can_sample_task[i].total_time);
                    can_sample_task[i].send_flag = 1;
                    if(can_sample_queue_tmp_get_len(&can_sample_all_tmp_buf[i], i) > 0)
                    {
//                        log_i(LOG_FOTON, "hhhhh%d",i);
                        can_sample_unlock(i);
                        cb_foton_unlock(i);
#if 0
                        if(get_task_write_emmc_and_send_status(i) == WRITE_DATA_EMMC_NOTHING)
                        {
                            set_task_write_emmc_and_send_status(i,WRITE_DATA_EMMC_FINISH);
                        }
#endif
//                        can_sample_cache_save_all(i);
                        continue;
                    }
                    else
                    {
                        can_sample_unlock(i);
                        cb_foton_unlock(i);
//                        can_sample_cache_save_all(i);
                        continue;
                    }
                }
                else
                {
                    if(can_sample_queue_tmp_get_len(&can_sample_all_tmp_buf[i], i) >= CAN_SAMPLE_CACHE_GRADE)
                    {
//                        log_i(LOG_FOTON, "iiiii%d",i);
                        can_sample_unlock(i);
                        cb_foton_unlock(i);
//                        can_sample_cache_save(i);
                        if(get_task_write_emmc_and_send_status(i) == WRITE_DATA_EMMC_NOTHING)
                        {
                            set_task_write_emmc_and_send_status(i,WRITE_DATA_EMMC_NONE_FINISH);
                        }
                        continue;
                    }
                    else
                    {
                        can_sample_unlock(i);
                    }
                }
            }
            else
            {
                can_sample_unlock(i);
            }
        }
        cb_foton_unlock(i);
//        log_e(LOG_FOTON, "bbb try unlock %d",i);
    }
    
//    pthread_mutex_unlock(&can_sample_mutex);
}

int curl_timestamp_ultoa(unsigned long value, char *string, int radix)
{
	char tmp[33] = {0};
	char *tp = tmp;
	int i;
	
	if (radix > 36 || radix <= 1)
	{
		return -1;
	}
	
	if(value != 0)
	{
		while(value)
		{
			i = value % radix;
			value = value / radix;
			if (i < 10)
				*tp++ = i +'0';
			else
				*tp++ = i + 'a' - 10;
		}
	
		while(tp > tmp)
		{
			*string++ = *(--tp);
		}
	}
	else
	{
		*string++ = '0';
	}
	
	*string = 0;
	
	return 0;
}

void can_sample_tmp_init_queue(P_CAN_RX_QUEUE q)
{
    if (NULL == q)
    {
        return;
    }

    q->head = 0;
    q->tail = 0;
    memset(q->can_info, 0, sizeof(CAN_RX_STR) * CAN_BUF_MAX);
    return;
}

bool can_sample_tmp_is_empty(P_CAN_RX_QUEUE q, uint8_t i)
{
    if (NULL == q)
    {
        return false;
    }

//    pthread_mutex_lock(&can_queue_tmp_mutex);
    can_queue_tmp_lock(i);

    if (q->head == q->tail)
    {
//        pthread_mutex_unlock(&can_queue_tmp_mutex);
        can_queue_tmp_unlock(i);
        return true;
    }
    else
    {
//        pthread_mutex_unlock(&can_queue_tmp_mutex);
        can_queue_tmp_unlock(i);
        return false;
    }
}

bool can_sample_tmp_is_full(P_CAN_RX_QUEUE q, uint8_t i)
{
    if (NULL == q)
    {
        return false;
    }

//    pthread_mutex_lock(&can_queue_tmp_mutex);
    can_queue_tmp_lock(i);
    if (q->head == (q->tail + 1) % CAN_BUF_MAX)
    {
//        pthread_mutex_unlock(&can_queue_tmp_mutex);
        can_queue_tmp_unlock(i);
        return true;
    }
    else
    {
//        pthread_mutex_unlock(&can_queue_tmp_mutex);
        can_queue_tmp_unlock(i);
        return false;
    }
}

bool can_sample_tmp_enqueue(P_CAN_RX_QUEUE q, CAN_RX_STR *rsq, uint8_t i)
{
    if (NULL == q || NULL == rsq)
    {
        return false;
    }

    if (true == can_sample_tmp_is_full(q,i))
    {
        return false;
    }
    else
    {
//        pthread_mutex_lock(&can_queue_tmp_mutex);
        can_queue_tmp_lock(i);
        memcpy(&q->can_info[q->tail], rsq, sizeof(CAN_RX_STR));
        q->tail = (q->tail + 1) % CAN_BUF_MAX;
//        pthread_mutex_unlock(&can_queue_tmp_mutex);
        can_queue_tmp_unlock(i);
        return true;
    }
}

bool can_sample_tmp_dequeue(P_CAN_RX_QUEUE q, CAN_RX_STR *rsq, uint8_t i)
{
    if (NULL == q || NULL == rsq)
    {
        return false;
    }

    if (true == can_sample_tmp_is_empty(q,i))
    {
        return false;
    }
    else
    {
//        pthread_mutex_lock(&can_queue_tmp_mutex);
        can_queue_tmp_lock(i);
        memcpy(rsq, &q->can_info[q->head],sizeof(CAN_RX_STR));
        q->head = (q->head + 1) % CAN_BUF_MAX;
//        pthread_mutex_unlock(&can_queue_tmp_mutex);
        can_queue_tmp_unlock(i);
        return true;
    }
}

void can_sample_tmp_clear_queue(P_CAN_RX_QUEUE q)
{
    can_sample_init_queue(q);
}

int can_sample_queue_tmp_get_len(P_CAN_RX_QUEUE q, uint8_t i)
{
    int len = 0;
    if (NULL == q)
    {
        return 0;
    }

//    pthread_mutex_lock(&can_queue_tmp_mutex);
    can_queue_tmp_lock(i);
    if (q->tail >= q->head)
    {
        len = (q->tail - q->head);
    }
    else
    {
        len = (q->tail - q->head + CAN_BUF_MAX);
    }
	can_queue_tmp_unlock(i);
//    pthread_mutex_unlock(&can_queue_tmp_mutex);

    return len;
}

bool can_sample_process(P_CAN_RX_QUEUE q, CAN_MSG *msg, uint8_t task_num)
{
	CAN_RX_STR rsq;
	uint32_t tmp;
    int i,j,k=0;
    
	if(q == NULL || msg == NULL || ((task_num < 0) || (task_num >= CAN_TASK_NUM)))
	{
        log_e(LOG_FOTON, "input para is wrong");
        return false;
	}
#if 1	
	rsq.id = (msg->MsgID & 0x1FFFFFFF);
//    log_i(LOG_FOTON, "rsq.id %#x",rsq.id);
	
	if(rsq.id > 0x7ff)
	{
		tmp = EXTENDED_FRAME;
		rsq.id |= tmp << 29;
	}
	else
	{
		tmp = STANDARD_FRAME;
		rsq.id |= tmp << 29;
	}
//	log_i(LOG_FOTON, "rsq.id %#x",rsq.id);
	switch(msg->port)
	{
		case 1:
			{
				tmp = 0;
//                rsq.can_data_channel = 1;
				rsq.id |= tmp << 30;
			}
			break;
		case 2:
			{
				tmp = 1;
//                rsq.can_data_channel = 2;
				rsq.id |= tmp << 30;
			}
			break;
		case 3:
			break;
		case 4:
			break;
	}
//	log_i(LOG_FOTON, "rsq.id %#x",rsq.id);
	memcpy(rsq.data,msg->Data,sizeof(rsq.data));

    if((can_sample_task[task_num].can_sample_type == FT_CAN_SAMPLE_MULTI_ID) && can_sample_task[task_num].send_flag == 0)
    {
        for(j=0;j<can_sample_task[task_num].id_num;j++)
        {
        	if(((msg->MsgID & 0x1FFFFFFF) == can_sample_task[task_num].can_sample_id_count[j].id) && ((((can_sample_task[task_num].can_sample_channel >> (msg->port - 1)) & 0x01)) == 0x01) && (can_sample_task[task_num].can_sample_id_count[j].recv_count < can_sample_task[task_num].can_sample_id_count[j].total_count))
        	{
                if(can_sample_enqueue(&can_sample_task[task_num].can_sample_queue,&rsq,task_num) == 0)
    	        {
                    log_e(LOG_FOTON, "can_sample_queue is full");
                    return false;
                }
//                log_i(LOG_FOTON, "insert one can message to queue");
                can_sample_task[task_num].can_sample_id_count[j].recv_count++;
//                log_i(LOG_FOTON, "recv_count %d",can_sample_task[task_num].can_sample_id_count[j].recv_count);
//                log_i(LOG_FOTON, "can_sample_task[%d] head[%d] tail[%d]",task_num,can_sample_task[task_num].can_sample_queue.head,can_sample_task[task_num].can_sample_queue.tail);
            }
        }

        for(i=0;i<can_sample_task[task_num].id_num;i++)
        {
            if(can_sample_task[task_num].can_sample_id_count[i].recv_count < can_sample_task[task_num].can_sample_id_count[i].total_count)
            {
                break;
            }
            k++;
        }
        if(k == can_sample_task[task_num].id_num)
        {
            can_sample_task[task_num].send_flag = 1;
            log_i(LOG_FOTON, "MULTI ID every id is enough");
            log_i(LOG_FOTON, "can_sample_task[%d] head[%d] tail[%d]",task_num,can_sample_task[task_num].can_sample_queue.head,can_sample_task[task_num].can_sample_queue.tail);
        }
        else
        {
            k = 0;
        }
    }
    else
    {
        if((can_sample_task[task_num].can_sample_type == FT_CAN_SAMPLE_ALL_ID) && can_sample_task[task_num].send_flag == 0)
        {
            if(((can_sample_task[task_num].can_sample_channel >> (msg->port - 1)) & 0x01) == 0x01)
            {
                if(can_sample_task[task_num].can_sample_all_flag == 1)
                {
                    can_sample_task[task_num].can_sample_all_flag = 0;
                    #ifdef FUNC_CAR_38
                    gettimeofday(&can_sample_task[task_num].tv_now, NULL);
                    #endif
                    log_i(LOG_FOTON, "can_sample_task %dst,start time[%d]",task_num,can_sample_task[task_num].tv_now.tv_sec);
                }
                if(can_sample_queue_get_len(&can_sample_task[task_num].can_sample_queue,task_num) >= ALL_CAN_SAMPLE_QUEUE_LIMIT)
                {
                    if((can_sample_task[task_num].w_index == 0) && (strlen(can_sample_task[task_num].file_name) == 0))
                    {
//                        log_i(LOG_FOTON, "can_sample_queue is reach limit and creat file");
                        struct timeval timestamp;
                        char stringVal[32]={0};
                        gettimeofday(&timestamp, NULL);
                        curl_timestamp_ultoa(timestamp.tv_sec,stringVal,10);
                        strcat(can_sample_task[task_num].file_name, CAN_SAMPLE_CACHE_PATH);
                        strcat(can_sample_task[task_num].file_name,can_sample_task[task_num].file_name_header);
                        strcat(can_sample_task[task_num].file_name,stringVal);
//                        log_i(LOG_FOTON, "can_sample_task[%d].file_name is %s",task_num,can_sample_task[task_num].file_name);
                    }
                    for(i=0;i<CAN_SAMPLE_CACHE_GRADE;i++)
                    {
                        CAN_RX_STR tmp;
                        if(can_sample_dequeue(&can_sample_task[task_num].can_sample_queue,&tmp,task_num))
                        {
                            if(can_sample_tmp_enqueue(&can_sample_all_tmp_buf[task_num],&tmp,task_num) == false)
                            {
                                log_e(LOG_FOTON, "can_sample_all_tmp_buf[%d] dequeue failed",task_num);
                                break;
                            }
                        }
                        else
                        {
                            log_e(LOG_FOTON, "can_sample_task[%d] dequeue failed",task_num);
                            break;
                        }
                    }
                    if(i != CAN_SAMPLE_CACHE_GRADE)
                    {
                        log_e(LOG_FOTON, "can_sample_task[%d] dequeue and copy to can_sample_all_tmp_buf[%d] failed",task_num,task_num);
                    }
                }
                if(can_sample_enqueue(&can_sample_task[task_num].can_sample_queue,&rsq,task_num) == 0)
                {
                    log_e(LOG_FOTON, "can_sample_queue is full");
                    return false;
            	}
//                log_i(LOG_FOTON, "can_sample_task[%d] head[%d] tail[%d]",task_num,can_sample_task[task_num].can_sample_queue.head,can_sample_task[task_num].can_sample_queue.tail);
            }
        }
    }
#endif	
	return true;
}

void can_sample_run(CAN_MSG *msg)
{
    int i;
    for(i=0;i<CAN_TASK_NUM;i++)
    {
        cb_foton_lock(i);
        if(can_sample_try_lock(i) == 0)
        {

            if(can_sample_task[i].can_sample_type == FT_CAN_SAMPLE_INVALID)
        	{
                can_sample_unlock(i);
                cb_foton_unlock(i);
                continue;
        	}
        }
        else
        {
//            log_i(LOG_FOTON, "try lock task %dst failed",i);
            cb_foton_unlock(i);
            continue;
        }
        
//        log_i(LOG_FOTON, "the %dst task",i);
        
        can_sample_process(&can_sample_task[i].can_sample_queue, msg, i);
        
        
//        log_i(LOG_FOTON, "aaaaa");
        can_sample_unlock(i);
        cb_foton_unlock(i);
    }
}

void *can_sample_send_task0(ft_stat_t *state)
{
    int pack_num;
    int file_pack_num=0;
    int file_pack_remain=0;
    int can_data_len;
    WRITE_DATA_EMMC_STATUS tmp;
    struct timeval tv;
    log_i(LOG_FOTON, "creat can_sample_send_task0");
    while(1)
    {
        tv.tv_sec  = 0;
        tv.tv_usec = 50000;
        select(0, NULL, NULL, NULL, &tv);
        tmp = get_task_write_emmc_and_send_status(0);
		if(state->can2_flag == 1)
		{
			tmp = WRITE_DATA_EMMC_FINISH_AND_SEND;
			state->can2_flag = 0;
		}
        switch(tmp)
        {
            case WRITE_DATA_EMMC_NOTHING:
                break;
            case WRITE_DATA_EMMC_NONE_FINISH:
                set_task_write_emmc_and_send_status(0,WRITE_DATA_EMMC_NOTHING);
                can_sample_cache_save(0);
                break;
#if 0
            case WRITE_DATA_EMMC_FINISH:
                set_task_write_emmc_and_send_status(0,WRITE_DATA_EMMC_NOTHING);
                can_sample_cache_save_all(0);
                break;
#endif
            case WRITE_DATA_EMMC_FINISH_AND_SEND:
                {
                    if(can_sample_queue_tmp_get_len(&can_sample_all_tmp_buf[0], 0) > 0)
                    {
                        log_i(LOG_FOTON, "can_sample_send_task0 save all data");
                        can_sample_cache_save_all(0);
                    }

                    log_i(LOG_FOTON, "can_sample_send_task0 start send");

                    tm_stop(can_sample_task[0].timeout_fd);

                    can_sample_lock(0);
                    
                    if((can_sample_task[0].can_sample_type == FT_CAN_SAMPLE_ALL_ID) && (can_sample_task[0].w_index > 0))
                    {
                        file_pack_num = (can_sample_task[0].w_index + CAN_SAMPLE_NUM_IN_PACK -1)/ CAN_SAMPLE_NUM_IN_PACK - 1;
                        if(file_pack_num == 0)
                        {
                            file_pack_remain = can_sample_task[0].w_index;
                        }
                        else
                        {
                            file_pack_remain = can_sample_task[0].w_index - file_pack_num * CAN_SAMPLE_NUM_IN_PACK;
                        }
                            log_i(LOG_FOTON, "file_pack_num = %d, file_pack_remain = %d",file_pack_num,file_pack_remain);
                    }
                                
                    pack_num = (can_sample_queue_get_len(&can_sample_task[0].can_sample_queue, 0) + can_sample_task[0].w_index + CAN_SAMPLE_NUM_IN_PACK -1)/ CAN_SAMPLE_NUM_IN_PACK;
                    if(pack_num == 0)
                    {
                        pack_num = 1;
                    }
                    log_i(LOG_FOTON, "pack_num = %d",pack_num);

                    can_data_len = can_sample_queue_get_len(&can_sample_task[0].can_sample_queue, 0) + can_sample_task[0].w_index;
                    log_i(LOG_FOTON, "the 0st task queue len %d",can_data_len);

                    log_i(LOG_FOTON, "can_sample_task 0st head[%d] tail[%d]",can_sample_task[0].can_sample_queue.head,can_sample_task[0].can_sample_queue.tail);
                    log_i(LOG_FOTON, "can_sample_task 1st head[%d] tail[%d]",can_sample_task[1].can_sample_queue.head,can_sample_task[1].can_sample_queue.tail);
                    log_i(LOG_FOTON, "can_sample_task 2st head[%d] tail[%d]",can_sample_task[2].can_sample_queue.head,can_sample_task[2].can_sample_queue.tail);
                    log_i(LOG_FOTON, "can_sample_all_tmp_buf 0st head[%d] tail[%d]",can_sample_all_tmp_buf[0].head,can_sample_all_tmp_buf[0].tail);
                    log_i(LOG_FOTON, "can_sample_all_tmp_buf 1st head[%d] tail[%d]",can_sample_all_tmp_buf[1].head,can_sample_all_tmp_buf[1].tail);
                    log_i(LOG_FOTON, "can_sample_all_tmp_buf 2st head[%d] tail[%d]",can_sample_all_tmp_buf[2].head,can_sample_all_tmp_buf[2].tail);
                    log_i(LOG_FOTON, "can_sample_task 0st file head[%d] tail[%d]",can_sample_task[0].r_index,can_sample_task[0].w_index);

                    can_sample_data_pack(0,pack_num,file_pack_num,file_pack_remain,can_data_len,state);
                    
                    can_sample_unlock(0);
                    return NULL;
                }
                break;
            default:
                break;
        }
   }
}

void *can_sample_send_task1(ft_stat_t *state)
{
    int pack_num;
    int file_pack_num=0;
    int file_pack_remain=0;
    int can_data_len;
    WRITE_DATA_EMMC_STATUS tmp;
    struct timeval tv;
    log_i(LOG_FOTON, "creat can_sample_send_task1");
    while(1)
    {
        tv.tv_sec  = 0;
        tv.tv_usec = 50000;
        select(0, NULL, NULL, NULL, &tv);
        tmp = get_task_write_emmc_and_send_status(1);
		if(state->can2_flag == 1)
		{
			tmp = WRITE_DATA_EMMC_FINISH_AND_SEND;
			state->can2_flag = 0;
		}
        switch(tmp)
        {
            case WRITE_DATA_EMMC_NOTHING:
                break;
            case WRITE_DATA_EMMC_NONE_FINISH:
                set_task_write_emmc_and_send_status(1,WRITE_DATA_EMMC_NOTHING);
                can_sample_cache_save(1);
                break;
#if 0
            case WRITE_DATA_EMMC_FINISH:
                set_task_write_emmc_and_send_status(1,WRITE_DATA_EMMC_NOTHING);
                can_sample_cache_save_all(1);
                break;
#endif
            case WRITE_DATA_EMMC_FINISH_AND_SEND:
                {
                    if(can_sample_queue_tmp_get_len(&can_sample_all_tmp_buf[1], 1) > 0)
                    {
                        log_i(LOG_FOTON, "can_sample_send_task1 save all data");
                        can_sample_cache_save_all(1);
                    }

                    log_i(LOG_FOTON, "can_sample_send_task1 start send");

                    tm_stop(can_sample_task[1].timeout_fd);

                    can_sample_lock(1);
                    
                    if((can_sample_task[1].can_sample_type == FT_CAN_SAMPLE_ALL_ID) && (can_sample_task[1].w_index > 0))
                    {
                        file_pack_num = (can_sample_task[1].w_index + CAN_SAMPLE_NUM_IN_PACK -1)/ CAN_SAMPLE_NUM_IN_PACK - 1;
                        if(file_pack_num == 0)
                        {
                            file_pack_remain = can_sample_task[1].w_index;
                        }
                        else
                        {
                            file_pack_remain = can_sample_task[1].w_index - file_pack_num * CAN_SAMPLE_NUM_IN_PACK;
                        }
                            log_i(LOG_FOTON, "file_pack_num = %d, file_pack_remain = %d",file_pack_num,file_pack_remain);
                    }
                                
                    pack_num = (can_sample_queue_get_len(&can_sample_task[1].can_sample_queue, 1) + can_sample_task[1].w_index + CAN_SAMPLE_NUM_IN_PACK -1)/ CAN_SAMPLE_NUM_IN_PACK;
                    if(pack_num == 0)
                    {
                        pack_num = 1;
                    }
                    log_i(LOG_FOTON, "pack_num = %d",pack_num);

                    can_data_len = can_sample_queue_get_len(&can_sample_task[1].can_sample_queue, 1) + can_sample_task[1].w_index;
                    log_i(LOG_FOTON, "the 1st task queue len %d",can_data_len);

                    log_i(LOG_FOTON, "can_sample_task 0st head[%d] tail[%d]",can_sample_task[0].can_sample_queue.head,can_sample_task[0].can_sample_queue.tail);
                    log_i(LOG_FOTON, "can_sample_task 1st head[%d] tail[%d]",can_sample_task[1].can_sample_queue.head,can_sample_task[1].can_sample_queue.tail);
                    log_i(LOG_FOTON, "can_sample_task 2st head[%d] tail[%d]",can_sample_task[2].can_sample_queue.head,can_sample_task[2].can_sample_queue.tail);
                    log_i(LOG_FOTON, "can_sample_all_tmp_buf 0st head[%d] tail[%d]",can_sample_all_tmp_buf[0].head,can_sample_all_tmp_buf[0].tail);
                    log_i(LOG_FOTON, "can_sample_all_tmp_buf 1st head[%d] tail[%d]",can_sample_all_tmp_buf[1].head,can_sample_all_tmp_buf[1].tail);
                    log_i(LOG_FOTON, "can_sample_all_tmp_buf 2st head[%d] tail[%d]",can_sample_all_tmp_buf[2].head,can_sample_all_tmp_buf[2].tail);
                    log_i(LOG_FOTON, "can_sample_task 0st file head[%d] tail[%d]",can_sample_task[0].r_index,can_sample_task[0].w_index);

                    can_sample_data_pack(1,pack_num,file_pack_num,file_pack_remain,can_data_len,state);
                    
                    can_sample_unlock(1);
                    return NULL;
                }
                break;
            default:
                break;
        }
   }
}

void *can_sample_send_task2(ft_stat_t *state)
{
    int pack_num;
    int file_pack_num=0;
    int file_pack_remain=0;
    int can_data_len;
    WRITE_DATA_EMMC_STATUS tmp;
    struct timeval tv;
    log_i(LOG_FOTON, "creat can_sample_send_task2");
    while(1)
    {
        tv.tv_sec  = 0;
        tv.tv_usec = 50000;
        select(0, NULL, NULL, NULL, &tv);
        tmp = get_task_write_emmc_and_send_status(2);
		if(state->can2_flag == 1)
		{
			tmp = WRITE_DATA_EMMC_FINISH_AND_SEND;
			state->can2_flag = 0;
		}
        switch(tmp)
        {
            case WRITE_DATA_EMMC_NOTHING:
                break;
            case WRITE_DATA_EMMC_NONE_FINISH:
                set_task_write_emmc_and_send_status(2,WRITE_DATA_EMMC_NOTHING);
                can_sample_cache_save(2);
                break;
#if 0
            case WRITE_DATA_EMMC_FINISH:
                set_task_write_emmc_and_send_status(2,WRITE_DATA_EMMC_NOTHING);
                can_sample_cache_save_all(2);
                break;
#endif
            case WRITE_DATA_EMMC_FINISH_AND_SEND:
                {
                    if(can_sample_queue_tmp_get_len(&can_sample_all_tmp_buf[2], 2) > 0)
                    {
                        log_i(LOG_FOTON, "can_sample_send_task2 save all data");
                        can_sample_cache_save_all(2);
                    }

                    log_i(LOG_FOTON, "can_sample_send_task2 start send");

                    tm_stop(can_sample_task[2].timeout_fd);

                    can_sample_lock(2);
                    
                    if((can_sample_task[2].can_sample_type == FT_CAN_SAMPLE_ALL_ID) && (can_sample_task[2].w_index > 0))
                    {
                        file_pack_num = (can_sample_task[2].w_index + CAN_SAMPLE_NUM_IN_PACK -1)/ CAN_SAMPLE_NUM_IN_PACK - 1;
                        if(file_pack_num == 0)
                        {
                            file_pack_remain = can_sample_task[2].w_index;
                        }
                        else
                        {
                            file_pack_remain = can_sample_task[2].w_index - file_pack_num * CAN_SAMPLE_NUM_IN_PACK;
                        }
                            log_i(LOG_FOTON, "file_pack_num = %d, file_pack_remain = %d",file_pack_num,file_pack_remain);
                    }
                                
                    pack_num = (can_sample_queue_get_len(&can_sample_task[2].can_sample_queue, 2) + can_sample_task[2].w_index + CAN_SAMPLE_NUM_IN_PACK -1)/ CAN_SAMPLE_NUM_IN_PACK;
                    if(pack_num == 0)
                    {
                        pack_num = 1;
                    }
                    log_i(LOG_FOTON, "pack_num = %d",pack_num);

                    can_data_len = can_sample_queue_get_len(&can_sample_task[2].can_sample_queue, 2) + can_sample_task[2].w_index;
                    log_i(LOG_FOTON, "the 2st task queue len %d",can_data_len);

                    log_i(LOG_FOTON, "can_sample_task 0st head[%d] tail[%d]",can_sample_task[0].can_sample_queue.head,can_sample_task[0].can_sample_queue.tail);
                    log_i(LOG_FOTON, "can_sample_task 1st head[%d] tail[%d]",can_sample_task[1].can_sample_queue.head,can_sample_task[1].can_sample_queue.tail);
                    log_i(LOG_FOTON, "can_sample_task 2st head[%d] tail[%d]",can_sample_task[2].can_sample_queue.head,can_sample_task[2].can_sample_queue.tail);
                    log_i(LOG_FOTON, "can_sample_all_tmp_buf 0st head[%d] tail[%d]",can_sample_all_tmp_buf[0].head,can_sample_all_tmp_buf[0].tail);
                    log_i(LOG_FOTON, "can_sample_all_tmp_buf 1st head[%d] tail[%d]",can_sample_all_tmp_buf[1].head,can_sample_all_tmp_buf[1].tail);
                    log_i(LOG_FOTON, "can_sample_all_tmp_buf 2st head[%d] tail[%d]",can_sample_all_tmp_buf[2].head,can_sample_all_tmp_buf[2].tail);
                    log_i(LOG_FOTON, "can_sample_task 0st file head[%d] tail[%d]",can_sample_task[0].r_index,can_sample_task[0].w_index);

                    can_sample_data_pack(2,pack_num,file_pack_num,file_pack_remain,can_data_len,state);
                    
                    can_sample_unlock(2);
                    return NULL;
                }
                break;
            default:
                break;
        }
   }
}

#if 0
void *can_sample_send_task0(void)
{
    int pack_num;
    int file_pack_num=0;
    int file_pack_remain=0;
    int can_data_len;
    
    log_i(LOG_FOTON, "this is can_sample_send_task0");

    can_sample_lock(0);
    
    if((can_sample_task[0].can_sample_type == FT_CAN_SAMPLE_ALL_ID) && (can_sample_task[0].w_index > 0))
    {
        file_pack_num = (can_sample_task[0].w_index + CAN_SAMPLE_NUM_IN_PACK -1)/ CAN_SAMPLE_NUM_IN_PACK - 1;
        if(file_pack_num == 0)
        {
            file_pack_remain = can_sample_task[0].w_index;
        }
        else
        {
            file_pack_remain = can_sample_task[0].w_index - file_pack_num * CAN_SAMPLE_NUM_IN_PACK;
        }
            log_i(LOG_FOTON, "file_pack_num = %d, file_pack_remain = %d",file_pack_num,file_pack_remain);
    }
                
    pack_num = (can_sample_queue_get_len(&can_sample_task[0].can_sample_queue, 0) + can_sample_task[0].w_index + CAN_SAMPLE_NUM_IN_PACK -1)/ CAN_SAMPLE_NUM_IN_PACK;
    if(pack_num == 0)
    {
        pack_num = 1;
    }
    log_i(LOG_FOTON, "pack_num = %d",pack_num);

    can_data_len = can_sample_queue_get_len(&can_sample_task[0].can_sample_queue, 0) + can_sample_task[0].w_index;
    log_i(LOG_FOTON, "the 0st task queue len %d",can_data_len);

    log_i(LOG_FOTON, "can_sample_task 0st head[%d] tail[%d]",can_sample_task[0].can_sample_queue.head,can_sample_task[0].can_sample_queue.tail);
    log_i(LOG_FOTON, "can_sample_task 1st head[%d] tail[%d]",can_sample_task[1].can_sample_queue.head,can_sample_task[1].can_sample_queue.tail);
    log_i(LOG_FOTON, "can_sample_task 2st head[%d] tail[%d]",can_sample_task[2].can_sample_queue.head,can_sample_task[2].can_sample_queue.tail);
    log_i(LOG_FOTON, "can_sample_all_tmp_buf 0st head[%d] tail[%d]",can_sample_all_tmp_buf[0].head,can_sample_all_tmp_buf[0].tail);
    log_i(LOG_FOTON, "can_sample_all_tmp_buf 1st head[%d] tail[%d]",can_sample_all_tmp_buf[1].head,can_sample_all_tmp_buf[1].tail);
    log_i(LOG_FOTON, "can_sample_all_tmp_buf 2st head[%d] tail[%d]",can_sample_all_tmp_buf[2].head,can_sample_all_tmp_buf[2].tail);
    log_i(LOG_FOTON, "can_sample_task 0st file head[%d] tail[%d]",can_sample_task[0].r_index,can_sample_task[0].w_index);

    can_sample_data_pack(0,pack_num,file_pack_num,file_pack_remain,can_data_len);
    
    can_sample_unlock(0);
    return NULL;
}

void *can_sample_send_task1(void)
{
    int pack_num;
    int file_pack_num=0;
    int file_pack_remain=0;
    int can_data_len;
    
    log_i(LOG_FOTON, "this is can_sample_send_task1");

    can_sample_lock(1);
    
    if((can_sample_task[1].can_sample_type == FT_CAN_SAMPLE_ALL_ID) && (can_sample_task[1].w_index > 0))
    {
        file_pack_num = (can_sample_task[1].w_index + CAN_SAMPLE_NUM_IN_PACK -1)/ CAN_SAMPLE_NUM_IN_PACK - 1;
        if(file_pack_num == 0)
        {
            file_pack_remain = can_sample_task[1].w_index;
        }
        else
        {
            file_pack_remain = can_sample_task[1].w_index - file_pack_num * CAN_SAMPLE_NUM_IN_PACK;
        }
            log_i(LOG_FOTON, "file_pack_num = %d, file_pack_remain = %d",file_pack_num,file_pack_remain);
    }
                
    pack_num = (can_sample_queue_get_len(&can_sample_task[1].can_sample_queue, 1) + can_sample_task[1].w_index + CAN_SAMPLE_NUM_IN_PACK -1)/ CAN_SAMPLE_NUM_IN_PACK;
    if(pack_num == 0)
    {
        pack_num = 1;
    }
    log_i(LOG_FOTON, "pack_num = %d",pack_num);

    can_data_len = can_sample_queue_get_len(&can_sample_task[1].can_sample_queue, 1) + can_sample_task[1].w_index;
    log_i(LOG_FOTON, "the 1st task queue len %d",can_data_len);

    can_sample_data_pack(1,pack_num,file_pack_num,file_pack_remain,can_data_len);
    
    can_sample_unlock(1);
    return NULL;
}

void *can_sample_send_task2(void)
{
    int pack_num;
    int file_pack_num=0;
    int file_pack_remain=0;
    int can_data_len;
    
    log_i(LOG_FOTON, "this is can_sample_send_task2");

    can_sample_lock(2);
    
    if((can_sample_task[2].can_sample_type == FT_CAN_SAMPLE_ALL_ID) && (can_sample_task[2].w_index > 0))
    {
        file_pack_num = (can_sample_task[2].w_index + CAN_SAMPLE_NUM_IN_PACK -1)/ CAN_SAMPLE_NUM_IN_PACK - 1;
        if(file_pack_num == 0)
        {
            file_pack_remain = can_sample_task[2].w_index;
        }
        else
        {
            file_pack_remain = can_sample_task[2].w_index - file_pack_num * CAN_SAMPLE_NUM_IN_PACK;
        }
            log_i(LOG_FOTON, "file_pack_num = %d, file_pack_remain = %d",file_pack_num,file_pack_remain);
    }
                
    pack_num = (can_sample_queue_get_len(&can_sample_task[2].can_sample_queue, 2) + can_sample_task[2].w_index + CAN_SAMPLE_NUM_IN_PACK -1)/ CAN_SAMPLE_NUM_IN_PACK;
    if(pack_num == 0)
    {
        pack_num = 1;
    }
    log_i(LOG_FOTON, "pack_num = %d",pack_num);

    can_data_len = can_sample_queue_get_len(&can_sample_task[2].can_sample_queue, 2) + can_sample_task[2].w_index;
    log_i(LOG_FOTON, "the 2st task queue len %d",can_data_len);

    can_sample_data_pack(2,pack_num,file_pack_num,file_pack_remain,can_data_len);
    
    can_sample_unlock(2);
    return NULL;
}
#endif
void can_sample_data_send(ft_stat_t *state)
{
#ifdef FUNC_CAR_38_ADD
    if(ft_get_sms_allow_login() == 1 || ft_self_check_wakesrc_report_det() == 1 )
    {
        return;
    }
    uint8_t i;
//    unsigned char buf[1024];
//    int ret = 0;
    
    for(i=0;i<CAN_TASK_NUM;i++)
    {
//        log_i(LOG_FOTON, "the %dst task send data aaa",i);
//        pthread_mutex_lock(&can_sample_mutex);
        cb_foton_lock(i);
        if(can_sample_try_lock(i) == 0)
        {
            if((can_sample_task[i].send_flag == 1) && (can_sample_task[i].first_send_flag == 0) && get_task_write_emmc_and_send_status(i) == WRITE_DATA_EMMC_NOTHING)
            {
                log_i(LOG_FOTON, "the %dst task send data",i);
                can_sample_task[i].first_send_flag = 1;
//                can_sample_task[i].send_flag = 0;

                set_task_write_emmc_and_send_status(i,WRITE_DATA_EMMC_FINISH_AND_SEND);

#if 0
                
                if((can_sample_task[i].can_sample_type == FT_CAN_SAMPLE_ALL_ID) && (can_sample_task[i].w_index > 0))
                {
                    file_pack_num = (can_sample_task[i].w_index + CAN_SAMPLE_NUM_IN_PACK -1)/ CAN_SAMPLE_NUM_IN_PACK - 1;
                    if(file_pack_num == 0)
                    {
                        file_pack_remain = can_sample_task[i].w_index;
                    }
                    else
                    {
                        file_pack_remain = can_sample_task[i].w_index - file_pack_num * CAN_SAMPLE_NUM_IN_PACK;
                    }
                    log_i(LOG_FOTON, "file_pack_num = %d, file_pack_remain = %d",file_pack_num,file_pack_remain);
                }
                
                pack_num = (can_sample_queue_get_len(&can_sample_task[i].can_sample_queue, i) + can_sample_task[i].w_index + CAN_SAMPLE_NUM_IN_PACK -1)/ CAN_SAMPLE_NUM_IN_PACK;
                if(pack_num == 0)
                {
                    pack_num = 1;
                }
                log_i(LOG_FOTON, "pack_num = %d",pack_num);

                can_data_len = can_sample_queue_get_len(&can_sample_task[i].can_sample_queue, i) + can_sample_task[i].w_index;
                log_i(LOG_FOTON, "the %dst task queue len %d",i,can_data_len);
#endif
#if 0
                for (j = 0; j < pack_num; j++)
                {
                    ft_pack_t *rpt;
                    list_t *node;

                    log_e(LOG_FOTON, "start %lld",tm_get_time());
                    DAT_LOCK();

                    if (list_empty(&ft_free_lst) && ft_cache_save() == 0)
                    {
                        log_e(LOG_FOTON, "cache data fail, oldest data will lost");
                    }

                    if ((node = list_get_first(&ft_free_lst)) == NULL)
                    {
                        if ((node = list_get_first(&ft_delay_lst)) == NULL &&
                            (node = list_get_first(&ft_realtm_lst)) == NULL)
                        {
                            /* it should not be happened */
                            log_e(LOG_FOTON, "BIG ERROR: no buffer to use.");

                            while (1);
                        }
                    }

                    rpt = list_entry(node, ft_pack_t, link);
                    if(can_sample_task[i].can_sample_type == FT_CAN_SAMPLE_MULTI_ID)
                    {
                        rpt->len  = can_sample_data_save_multi(pack_num,j+1,can_data_len,rpt->data,i);
                    }
                    else
                    {
                        if(can_sample_task[i].can_sample_type == FT_CAN_SAMPLE_ALL_ID)
                        {
                            rpt->len  = can_sample_data_save_all(pack_num,j+1,can_data_len,&file_pack_num,&file_pack_remain,rpt->data,i);
                        }
                    }
                    if(rpt->len)
                    {
                        rpt->seq  = j + 1;
                        rpt->list = &ft_realtm_lst;
                        rpt->type = FT_RPTTYPE_CAN_SAMPLE;
                        list_insert_before(&ft_realtm_lst, node);
                    }
                    else
                    {
                        list_insert_before(&ft_free_lst, node);
                    }
                    
                    DAT_UNLOCK();

                    log_e(LOG_FOTON, "stop %lld",tm_get_time());
                }
                
                delete_can_sample_task(i);
                log_i(LOG_FOTON, "can_sample_task %d over",i);
                log_i(LOG_FOTON, "can_sample_task[%d] head[%d] tail[%d]",i,can_sample_task[i].can_sample_queue.head,can_sample_task[i].can_sample_queue.tail);
#endif
    //            pthread_mutex_unlock(&can_sample_mutex);
                can_sample_unlock(i);
                cb_foton_unlock(i);
            }
            else
            {
    //            pthread_mutex_unlock(&can_sample_mutex);
                can_sample_unlock(i);
                cb_foton_unlock(i);
            }
        }
        else
        {
            cb_foton_unlock(i);
        }
    }
#endif
}

void set_task_write_emmc_and_send_status(uint8_t task_num,WRITE_DATA_EMMC_STATUS ret)
{
    switch(task_num)
    {
        case 0:
            pthread_mutex_lock(&can_sample_task0_write_emmc_and_send_mutex);
            can_sample_task0_write_emmc_and_send = ret;
            pthread_mutex_unlock(&can_sample_task0_write_emmc_and_send_mutex);
            break;
        case 1:
            pthread_mutex_lock(&can_sample_task1_write_emmc_and_send_mutex);
            can_sample_task1_write_emmc_and_send = ret;
            pthread_mutex_unlock(&can_sample_task1_write_emmc_and_send_mutex);
            break;
        case 2:
            pthread_mutex_lock(&can_sample_task2_write_emmc_and_send_mutex);
            can_sample_task2_write_emmc_and_send = ret;
            pthread_mutex_unlock(&can_sample_task2_write_emmc_and_send_mutex);
            break;
        default:
            break;
    }
}

WRITE_DATA_EMMC_STATUS get_task_write_emmc_and_send_status(uint8_t task_num)
{
    WRITE_DATA_EMMC_STATUS tmp=WRITE_DATA_EMMC_NOTHING;
    switch(task_num)
    {
        case 0:
            pthread_mutex_lock(&can_sample_task0_write_emmc_and_send_mutex);
            tmp = can_sample_task0_write_emmc_and_send;
            pthread_mutex_unlock(&can_sample_task0_write_emmc_and_send_mutex);
            break;
        case 1:
            pthread_mutex_lock(&can_sample_task1_write_emmc_and_send_mutex);
            tmp = can_sample_task1_write_emmc_and_send;
            pthread_mutex_unlock(&can_sample_task1_write_emmc_and_send_mutex);
            break;
        case 2:
            pthread_mutex_lock(&can_sample_task2_write_emmc_and_send_mutex);
            tmp = can_sample_task2_write_emmc_and_send;
            pthread_mutex_unlock(&can_sample_task2_write_emmc_and_send_mutex);
            break;
        default:
            break;
    }
    return tmp;
}

