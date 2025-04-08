#ifndef __GL20_SVT_H__
#define __GL20_SVT_H__

#include "global.h"
#include "gl20_prot.h"
#include "gl20_pki.h"

#define SVT_TIMER_MAX (60*60*1000)
#define SVT_ENDTIMER_MAX  (65*60*1000)

#define SVT_VALID_TIMES  (1704038400000)  //ms

#define SVT_SEQUENCEID_LEN   (30)
#define SVT_TOPIC_LEN        (128)
#define PACK_SVTDATA_LEN_MAX (512)

#define GL20_MAX_SVT_REPORT    200    /*按照功能规范要求 保留200条缓存数据*/




#define GL20_SVT_SLEEP_DELAYTIMES   (3000)   /*根据TSP上报延迟休眠时间 ms*/

typedef struct _svt_commmand_param_t
{
    VehicleParam_ServiceId serviceid;;
    VehicleParam_CommandType commandtype;
    char pubtopic[SVT_TOPIC_LEN];
}svt_command_param;



typedef struct _svt_command_ack_t
{
    char sequenceId[SVT_SEQUENCEID_LEN];
    svt_command_param     param;
    VehicleParam_Result   result;
	uint8_t verifyfail;
}svt_command_ack;


typedef struct
{
    uint8_t  data[PACK_SVTDATA_LEN_MAX];
    uint32_t len;
    uint32_t seq;
    uint32_t type;
    uint64_t timestamp;
    list_t *list;
    list_t  link;
}svt_pack_t;


typedef struct
{
  int svtdat_rpt;
  int package_num ;
  int64_t scheduledTime;
  int64_t endTime; 
  int32_t interval; 
  uint64_t timestamp;
  svt_command_ack commack;
}gl20_svt_msg_t;



extern int  gl20_svt_data_init(void);
extern int  gl20_svt_rec_handle(MainParam *msg_MainParam, VehicleParam *msg_VehicleParam);
extern int  gl20_svt_do_report(gl20_t *gl20);
extern int gl20_svt_endup_check(gl20_t *gl20);
extern int gl20_svt_clear(void);
extern int svt_emmc_st_notify_func(uint8_t stat);
extern int svt_cache_save_all(void);

#endif

