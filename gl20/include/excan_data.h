#ifndef EXCAN_DATA_H
#define EXCAN_DATA_H
#include "global.h"
#include "gl20_prot.h"
#include "can.h"
#include "pb.h"
#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include "gl20_pb_codec.h"
#include "pb_decode.h"
#include "pb_encode.h"



#define DataListMax        200   /*扩展数据最大帧数*/
#define SEQUENCEIDLENMAX   30
#define RAWCAN_DLC_MAX     64

#define EXCAN_GL20_FUNC_ENABLE     0



enum Set_enum{
    NoSet = 0,               //未设置
    ReadyToSet = 1,          //准备设置
    Seted = 2,               //设置成功
    SetFail = 3              //设置失败
};

enum CanConfigSetOrQuery_type{
    CFG_SET = 0,            //设置
    CFG_QUERY = 1,          //查询
    CFG_RET_STATE = 2       //返回状态
};


enum Vehiche_type{
    CanDataModule       = 1,    //can数据发送
    CanCfgSetOrQuery    = 2,    //扩展数据配置设置查询
    VehicheActive       = 3,    //车辆激活
    Default = 0xff
};


enum exData_respFlag{
    exData_resp_OK  = 1,         //正常下载
    exData_resp_Repeat    = 2,   //同一个文件，重新请求内容
    exData_resp_Busy   = 3,      //忙碌
    exData_resp_OTHER     = 5    //其他
};

enum exData_Type{
    EXCAN_DATA   = 0,       //EXCAN
    RAWCAN_DATA  = 1,       //RAWCAN
};





typedef struct
{
    u8 respFlag;         //实时扩展数据配置回应标志
    u8 type;             //实时扩展数据配置类型
    u8 upstate;          //上传状态
    u8 zipstate;         //压缩状态
    char dir[128];       //实时扩展数据配置目录
    char filePath[128];  //下载文件路径
    u32  startAdd;       //文件下载起始地址
    u8   startAdd_refre_flag;       //文件下载起始地址刷新标志
    u32  downSize;       //本次下载大小
    u32  totalSize;      //文件总大小
    u32  interval;       //文件总大小
    int  errorCode;      //错误码
}ExFileCfgInfo;

typedef struct
{

    int rt_ex_fd;                   //实时扩展数据文件句柄
    u32 rt_ex_file_size;            //实时扩展数据文件大小
    u32 rt_ex_no_sync_size;         //实时扩展数据未同步文件大小
    char rt_ex_file_name[128];      //实时扩展数据文件名
    double rt_ex_fd_create_time;    //实时扩展数据文件创建时间
    u32 send_time;                  //扩展数据发送时间
    u32 send_period;                //扩展数据发送周期
    u32 sample_time;                //扩展数据采样时间 ms
    u32 sample_period;              //扩展数据采样周期 ms
    u32 conn_time;                  //平台连接时间
    u32 ex_query_time;              //扩展数据查询时间
    u8  open_exdata;                //扩展数据开关
    //u16 id_n[MaxCanChannelNum];                       //扩展数据配置canid数量
    //u32 g_canids[MaxCanChannelNum][MAX_IDS_COUNT];    //扩展数据配置canid
}ExDataInfo;


typedef struct
{
    uint32_t    Canid ;
	int32_t	    Port ;
}caninfo_t;



typedef struct
{
    //u32 send_time;                    //扩展数据发送时间
    //u32 send_period;                  //扩展数据发送周期
    //u32 sample_time;                  //扩展数据采样时间 ms
    u16 sample_period;                  //扩展数据采样周期 s
    u8  open_exdata;                    //扩展数据开关
    u8  canid_count;                    //扩展数量
    char sequenceId[SEQUENCEIDLENMAX];  //命令ID
    caninfo_t caninfo[MAX_IDS_COUNT];   //扩展数据配置canid
}ExCan_Cfg_t;



/* excan data information structure */
typedef struct
{
    uint32_t  canid ;
	uint8_t	  port ;
    uint8_t	  dlc ;
    uint8_t   rcvmark;
    uint8_t   data[64];
    uint64_t  times;
}Can_Msg_t;



/* rawcan  data information structure */
typedef struct
{
    uint8_t	        fifo_index;
    uint8_t	        fifo_curinx;
    uint8_t	        canid_cntmax;
    uint8_t	        recv_flag;
    uint32_t	    rcvcnt[MAX_CANFIFO_CNT];
    Can_Msg_t       msg[MAX_CANFIFO_CNT][MAX_IDS_COUNT];
}Can_Fifo_t;

typedef struct 
{
    FILE *fp;
    unsigned char *fbuf;                  // raw data buffer
    unsigned int size;
    unsigned int used;
    unsigned char type;                  // see 
    volatile unsigned char stat;         // see 
    char path[128];
    uint64_t file_timestamp;
}ex_file_t;


#if EXCAN_GL20_FUNC_ENABLE

extern int64_t rtc_get_timestamp(void);



extern int excan_config_load_info(void);

extern int extendData_Save(gl20_t *gl20);
extern int read_excancfg_from_emmc(u8* buf, u16 len);
extern int write_excancfg_to_emmc(const u8* buf, u16 len);
extern int ex_cache_save_info(int index_r, int index_w);
extern int write_ex_error(void);
extern int excan_sequenceId_set(char *sequenceid);
extern void rtExtendData_Save(gl20_t *gl20); 
extern int rwcan_data_save(gl20_t *gl20, int maxcnt);
extern int check_rawcan_file(gl20_t *gl20);
extern int excanfifo_receive(ExCan_Cfg_t *excfg , canpdu_t *pdu);
extern int extendData_report(gl20_t *gl20);
extern void excan_data_periodic(ExCan_Cfg_t *excfg, uint64_t uptime);
extern int VehicleParam_downexfile_list(VehicleParam  *msg_VehicleParam);


#endif
extern int init_extendData(void);
extern int excan_data_init(void);
extern int excan_file_init(void);
extern int release_ptr(void* ptr);
extern int extended_data_proc(gl20_t *gl20);
extern void exfile_close(gl20_t *gl20);
extern int VehicleParam_downexfile_download_file(VehicleParam  *msg_VehicleParam);
extern int ex_mqtt_inpub_data( const unsigned char *payload, unsigned short payload_len,gl20_t *gl20);
extern void excan_emmc_status_set(uint8_t st);
extern uint8_t excan_emmc_status_get(void);
extern int excan_emmc_st_notify_func(uint8_t stat);
#endif //TBOX_EXTENDED_DATA_H
