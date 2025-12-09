#ifndef __FOTON_SPE_EVENT_H__
#define __FOTON_SPE_EVENT_H__

#include "can_api.h"
#include "zlib.h"

//#define FUNC_DEBUG_SPE    //j_test             

//图号
#define CARTYPE_NONE               0    //none
#define CARTYPE_P038               1    //P179400000038 <<通讯协议企业标准_新能源（终端和平台）>>
#define CARTYPE_P001               2    //P179400000001 <<4G_T-box（010D）通讯协议__P203_评审稿.xlsx>>
#define CARTYPE_L5                 3    //L579400000001
#define CARTYPE_P4                 4    //L579400000001
//图号(程序定义):
#define FT_SPE_CFG_CARTYPE          CARTYPE_L5   //config car type
#define FT_SPE_CARTYPE_IS_L5        (FT_SPE_CFG_CARTYPE == CARTYPE_L5)
#define FT_SPE_CARTYPE_IS_VALID     (FT_SPE_CARTYPE_IS_L5)

#if FT_SPE_CARTYPE_IS_VALID
//DBC类型       
#define DBC_TYPE_0                 0               //dbc[0] P038轻卡
#define DBC_TYPE_1                 1               //dbc[1] P038 V1
#define DBC_TYPE_2                 2               //dbc[2] P038 P202
#define DBC_TYPE_3                 3               //dbc[3] P038轻卡
#define DBC_TYPE_4                 4               //dbc[4] P038 K1
#define DBC_TYPE_6                 6               //dbc[6] P038皮卡
#define DBC_TYPE_14                14              //dbc[14] P001皮卡
#define DBC_TYPE_27                27              //dbc[27] P001皮卡
#define DBC_TYPE_31                31              //dbc[31] P001皮卡
#define DBC_TYPE_40                40              //dbc[40] P038 VB2
#define DBC_TYPE_50                50              //dbc[50] L5
#define DBC_TYPE_51                51              //dbc[51] P4混动
#define DBC_TYPE_AUTO              0xFF             //P038
#define DBC_TYPE_UNKNOWN           DBC_TYPE_AUTO

//功能定义:

//功能处理
#define dynformat       ".zip"
#define dynfileformat   "%s_%d%02d%02d_%d_%u.asc.zip"
#define dynopen         gzopen
#define dynwrite        gzwrite
#define dynclose        gzclose

//参数长度
#define FT_SPE_DOWN_SWITCH_SIZE             12      //BYTE[12] (bit:0 close 1:open)

//定义时间等
#define FT_SPE_DISP_FREQ                    300
//change stage
#define FT_SPE_TIME_CHANGE_BEFORE_HAPPEN    0
#define FT_SPE_TIME_CHANGE_AFTER_HAPPEN     1

#define FT_SPE_EVENT_XS_BUF                 10          //buf size of Second
#define FT_SPE_EVENT_DATA_SECOND            10          //前后X秒(unit:s)
#define FT_SPE_EVENT_DATA_TIMEMS            10000       //前后X秒(unit:ms)
#define FT_SPE_EVENT_UNHAPPEN_CONF_TIMEMS   1           //unit:ms[10000]    //20241202
#define FT_SPE_REGULAR_BEFORE_HAPPEN_TIMEMS 5000        //RegularDrivingData 前5秒
#define FT_SPE_REGULAR_AFTER_HAPPEN_TIMEMS  10000       //RegularDrivingData 后10秒
#define FT_SPE_REGULAR_BEFORE_HAPPEN_TIMES  5           //RegularDrivingData 前5秒
#define FT_SPE_REGULAR_AFTER_HAPPEN_TIMES   10          //RegularDrivingData 后10秒
#define FT_SPE_REGULAR_DELAY_WRITE_TIMES    24          //30-(5+1)
#define FT_SPE_EVENT_DATA_MAX_SECOND        600         //unit:s [10min]  
#define FT_SPE_EVENT_DATA_MAX_SIZE          209715200   //unit:byte [200M] (IF CAN NOT CONNECT TO TSP)
#define FT_SPE_EVENT_NAME_SIZE              64
#define FOTON_CFG_EVENT_MAX                 10
#define FOTON_CFG_EVENT_SIGNAL_MAX          4

//本地事件ID
#if FT_SPE_CARTYPE_IS_L5
    #define	FT_SPE_EVENT_ID_TCUSYSTEM 		    0               //TCU系统故障(11:0x400)
    #define	FT_SPE_EVENT_ID_STEERING            1               //转向系统故障 (30:0x20000000)
    #define	FT_SPE_EVENT_ID_VEHICTR 		    2               //整车控制器故障(32:0x80000000)
    #define	FT_SPE_EVENT_ID_BATSYS 		        3               //电池系统故障(33:0x100000000)
    #define	FT_SPE_EVENT_ID_VEHICHARG 		    4               //车载充电系统故障(34:0x200000000)
    #define	FT_SPE_EVENT_ID_DCCONVERSION 		5               //直流直流转换系统故障(35:0x400000000)
    #define	FT_SPE_EVENT_ID_ELECAIRCOMPRE 	    6               //电动空压机故障(37:0x1000000000)
    #define FT_SPE_EVENT_ID_EPBDYNAMICPARK      7               //EPB动态驻车激活(50:0x2000000000000)
    #define	FT_SPE_EVENT_ID_HAZARDWARNING 		8               //(MCU)危险告警(53:0x10000000000000)
    #define FT_SPE_EVENT_ID_REGULARDRIVING      9               //常规行驶数据(62:0x2000000000000000)
    #define FT_SPE_EVENT_ID_MAX                 10              //动态配置0个
#endif //FT_SPE_CARTYPE_IS_L5

//各事件对应采集CANID(1.数据采集取决于平台配置开关 2.数据保存取决于事件产生)
#if FT_SPE_CARTYPE_IS_L5
    //dbc[50]---------------------------------------------------------
    //CANID对应的事件
    #define CASE_ID_TCUSYSTEM       case 0x1F0: case 0x1F1: case 0x225: case 0x214: case 0x211: case 0x29F: case 0x1F3: 
    #define CASE_ID_STEERING        case 0xCFF0013: case 0x18FECA13: case 0x18FEE6EE:
    #define CASE_ID_VEHICTR
    #define CASE_ID_BATSYS
    #define CASE_ID_VEHICHARG
    #define CASE_ID_DCCONVERSION
    #define CASE_ID_ELECAIRCOMPRE
    #define CASE_ID_EPBDYNAMICPARK
    #define CASE_ID_HAZARDWARNING
    #define CASE_ID_REGULARDRIVING
    //CANID对应的多事件掩码(采集条件开关:switchmask  事件发生开关:eventmask)
    #define FT_EVENT_JUDG50_0(MASK,ID,FLAG)      if(MASK & (ft_spe_event_id_map[ID])) FLAG=1;
    //#define FT_EVENT_JUDG50_1(MASK,FLAG)         if(MASK & (0xC000)) FLAG=1;//5/6
#endif

//默认事件及动态事件
typedef enum FT_SPE_EVENT_TYPE
{
    FT_SPE_EVENT_TYPE_DEFAULT   = 0x00, //Default (all event)
    FT_SPE_EVENT_TYPE_CFG       = 0x01, //config (config by platform)
    FT_SPE_EVENT_TYPE_MAX, 
}FT_SPE_EVENT_TYPE_ENUM;

//发生值
typedef enum FT_SPE_EVENT_HAPPEN_tag
{
    FT_SPE_EVENT_UNHAPPEN   = 0x00, 
    FT_SPE_EVENT_HAPPEN     = 0x01,
}ft_spe_event_happen_enum;

//_01_ 事件条件判断_流程处理
typedef enum FT_SPE_EVENT_STATE
{
    FT_SPE_EVENT_ST_UNKNOWN     = 0,    //unknown (未知)
    FT_SPE_EVENT_ST_UNHAPPEN    = 1,    //not happen (没发生)
    FT_SPE_EVENT_ST_HAPPEN      = 2,    //just happen (刚发生)
    FT_SPE_EVENT_ST_WRITE_FILE  = 3,    //data write to file (写文件)
    FT_SPE_EVENT_ST_FINIISH     = 4,    //event deal finish (处理完成)
    FT_SPE_EVENT_ST_CLOSE       = 5,    //close check event (关闭事件)
    FT_SPE_EVENT_ST_MAX,
}FT_SPE_EVENT_STATE_ENUM;

//事件获取的前提条件（开关/有CAN数据/点火）
typedef enum FT_SPE_EVENT_COND_ERR_MASK
{
    FT_SPE_EVENT_CONDERR_MASK_NONE      = 0X00,     //NORMAL
    FT_SPE_EVENT_CONDERR_MASK_SWITCH    = 0X01,     //TSP config switch (1:invalid 0:valid)
    FT_SPE_EVENT_CONDERR_MASK_CAN       = 0X02,     //RX CAN (1:OFF  0:ON)
    FT_SPE_EVENT_CONDERR_MASK_IGNITE    = 0X04,     //ACC ON (1:OFF  0:ON)
}FT_SPE_EVENT_COND_ERR_MASK_ENUME;
#define FT_DYN_EVENT_COND_ERR_MASK_VALID        0X06    //dyn config event mask
#define FT_SPE_EVENT_COND_ERR_MASK_VALID        0X07    //Default event mask
  
//各事件触发条件判断函数
typedef unsigned int(*pfn_spe_event)(unsigned int event_type, unsigned int event_id);
//各事件触发条件信号获取函数
typedef uint64_t (*pfn_get_event_signal_value)(int id);
//各事件触发条件信号(浮点)获取函数
typedef double (*pfn_get_event_signal_double_value)(int id);

//事件条件及处理结构体
typedef struct {
    pfn_spe_event eventcheck;       //point to the function of event check
    uint64_t tsustain;              //the time of event sustain(unit:ms)
    uint32_t ustate;                //the state ref FT_SPE_EVENT_STATE
    uint64_t tstate;                //the time of state (unit:ms)
} FT_SPE_EVENT_INFO;

//DLC压缩
#define DLC_VALUE_MAX		15      //0~0X0F
#define DLC_MAP_SIZE_MAX	64      //0~64
#define CAN_MSG_TAG         0X5     //reserve

//CAN结构压缩
//CAN_MSG (uptime unit:100HZ=10ms ) (miscUptime 16bit_tick for 100HZ=>1S)  (uptime + miscUptime/50000)*10/1000=>S 
typedef struct
{
    union{
        uint8_t tag : 4;    //tag:CAN_MSG_TAG
        uint8_t DLC : 4;    //DLC:8=>8 9=>12 A=>16 B=>20 C=>24 D=>32 E=>48 F=>64
    };
    uint32_t uptime;    //uptime[16]+miscUptime[16] (65535*10/1000=10min)
    union{
        uint32_t MsgID;
        struct{
            uint32_t msgid : 29;
            uint32_t port  : 2;
            uint32_t fdf : 1;
        };
    };
    uint8_t Data[0];             //CAN/CANFD data
} __attribute__((packed)) CAN_sMSG;
#define CAN_MSG_BASESIZE        9       //(offsetof(CAN_sMSG,Data))
#define CAN_MSG_NORMALSIZE      20      //CAN_MSG_BASESIZE + 8 = 17（20）

//每秒获取CAN数据缓冲(循环队列写入位置)   FT_SPE_EVENT_XS_BUF
#define FT_SPE_MAX_MSG_SIZE         100000  //save can msg size(5000/s) (5000*CAN_MSG_NORMALSIZE)
#define CAN_MSG_FREESIZE            100        
//CAN缓冲数据信息
typedef struct {
    uint8_t  msg[FT_SPE_MAX_MSG_SIZE+CAN_MSG_FREESIZE]; //CAN_MSG => CAN_sMSG   
    uint32_t msgin;    //msgin offset
    uint32_t msgout;   //msgout offset
    uint64_t cntin;    //count of frame in
    uint64_t msgover;  //count of frame in
} FT_SPE_CANMSG;   

//_02_ 事件发生CAN数据处理
typedef enum FT_SPE_EVENT_DATASTATE
{
    FT_SPE_EVENT_DATASTATE_NONE       = 0,      //没事件
    FT_SPE_EVENT_DATASTATE_FAIL       = 1,      //出错
    FT_SPE_EVENT_DATASTATE_HAPPEN     = 2,      //刚发生
    FT_SPE_EVENT_DATASTATE_GETMSG     = 3,      //发生中
    FT_SPE_EVENT_DATASTATE_TIMEOVER   = 4,      //超过10分钟
    FT_SPE_EVENT_DATASTATE_TIMEFINISH = 5,      //X秒倒计时到0
    FT_SPE_EVENT_DATASTATE_OVER       = 6,      //结束保存(后X秒到)
    FT_SPE_EVENT_DATASTATE_MAX,
}FT_SPE_EVENT_DATASTATE_ENUM;
typedef struct {
    unsigned int ustate;            //the state ref FT_SPE_EVENT_DATASTATE
    uint64_t tstate;                //the time of state (unit:s)
    CAN_MSG * pcanmsg;              //the event correspond to collected can message buffer
    unsigned int start_index;       //can message buffer start index (happen)
    unsigned int end_index;         //can message buffer start index (happen)
    unsigned int cur_index;         //can message buffer current get index(save)
} FT_SPE_EVENT_DATA;

//处理事件数据保存文件: 
#define FEV_FILE_PATH       "/mnt/sdcard/spe/"        //spe event path
#define FEV_DATAFILE_PATH   "/mnt/sdcard/spe/tmp/"    //.gz current file and upload.data
#define FEV_GZFILE_PATH     "/mnt/sdcard/spe/data/"   //.gz up to tsp 200M (EventRecord and data files)
typedef struct {
    gzFile gzfp;                            //the file of gz
    uint64_t switchmask;                    //the plat mask of event switch //0xF00F
    uint64_t condmask;                      //the condition of event happen
    uint64_t eventmask;                     //the plat mask of event happen
    uint64_t maskdeal;                      //the local id mask of event happen for deal
    uint64_t eventidmask;                   //the local id mask of event happen
    char fpath[COM_APP_MAX_PATH_LEN];       //FEV_DATAFILE_PATH (current gz)
    char gzname[COM_APP_MAX_PATH_LEN];      //*.gz (current gz)
    char gzOkName[COM_APP_MAX_PATH_LEN];    //gz file name (finish)  
    float lastTime;                         //time ms
    unsigned int precantime;                //(unit:10ms)from mcu
    unsigned int newid;                     //the newest id
    unsigned int data_second;               //happen get (30s) count
    unsigned int data_maxsecond;            //max second (10min) count
    uint64_t     limitsize;                 //200M
    unsigned int msgcnt;                    //add CAN_MSG count for limit 200m
    unsigned int filetotal;                 //gz file total           
    unsigned int filemax;                   //gz file max
    unsigned int fileseq;                   //1-65535
    unsigned int filenumber;                //0 - N
} FT_SPE_EVENT_FILE;

//_03_ 事件产生的zip文件http上传(统计事件上传)
typedef enum FT_SPE_EVENT_UPSTATE
{
    FT_SPE_EVENT_UPSTATE_INIT   = 0,
    FT_SPE_EVENT_UPSTATE_FAIL   = 1,
    FT_SPE_EVENT_UPSTATE_READY  = 2,
    FT_SPE_EVENT_UPSTATE_SEND   = 3,
    FT_SPE_EVENT_UPSTATE_FINISH = 4,
    FT_SPE_EVENT_UPSTATE_MAX,
}FT_SPE_EVENT_UPSTATE_ENUM;
#define SPE_DATA_32K          (32 * 1024)
#define SPE_MAX_RESP_SIZE     (2 * 1024)
typedef struct {
    int upload_fd;                          //file fd
    unsigned int tupstate;                  //tick of state
    unsigned int upstate;                   //file up state
    unsigned int totalSize;                 //total size
    unsigned int curIdx;                    //current index
    unsigned int sumSize;                   //sum size
    unsigned int retryCnt;                  //retry count
} FT_SPE_EVENT_UPLOAD;

typedef struct
{
  unsigned int pathlen;//当前正在传输的文件名字的长度
  char filepath[COM_APP_MAX_PATH_LEN];//当前正在传输的文件名字
  unsigned int curIdx;//已经传输的包数
}FT_SPE_HTTPUP_INFO;

//压缩zip文件记录
#define FT_ZIP_PATH_COUNT       10
typedef struct {
    unsigned int file_size[FT_ZIP_PATH_COUNT];
    char file_name[FT_ZIP_PATH_COUNT][COM_APP_MAX_PATH_LEN];
    unsigned int path_in;
    unsigned int path_out;
    unsigned int path_count;
    unsigned int fileupload;                //gz file upload already
    unsigned int result;                    //0:ok   1:error
    unsigned char uri[COM_APP_MAX_PATH_LEN];
}FT_SPE_ZIP_FILE;

#define FT_EVENT_STATISTICS_COUNT   2
#define FT_EVENT_STATISTICS_SIZE    512
typedef struct {
    char statbuf[FT_EVENT_STATISTICS_COUNT][FT_EVENT_STATISTICS_SIZE];
    unsigned int stat_in;
    unsigned int stat_out;
    unsigned int path_count;
}FT_SPE_STATISTICS;

#define FT_SPE_MAX_UPZIP_RES_SIZE   (1 * 1024)
typedef struct FT_SPE_UPZIP_RESPONSE_TAG {
    int  len;
    char resp[FT_SPE_MAX_UPZIP_RES_SIZE];
}FT_SPE_UPZIP_RESPONSE;

#define FT_SPE_MAX_STATIS_RES_SIZE   (1 * 1024)
typedef struct FT_SPE_STATIS_RESPONSE_TAG {
    int  len;
    char resp[FT_SPE_MAX_STATIS_RES_SIZE];
}FT_SPE_STATIS_RESPONSE;

//功能接口函数
int ft_specific_event_init(INIT_PHASE phase);
void ft_specific_event_deal_main(void);
uint64_t ft_specific_event_get_switch(void);
int ft_specific_event_set_switch(const unsigned char * data, int len);
void ft_specific_set_cartype(unsigned char type);

#else
#define ft_specific_event_init(PHASE)   0
#define ft_specific_event_deal_main()
#define ft_specific_event_get_switch()  0
#define ft_specific_event_set_switch(data,len)
#define ft_specific_set_cartype(type)
#endif  //FT_SPE_CARTYPE_IS_VALID

#endif  //__FOTON_SPE_EVENT_H__