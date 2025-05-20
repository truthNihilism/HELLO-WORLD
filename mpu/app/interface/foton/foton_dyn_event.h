#ifndef __FOTON_DYNAMIC_EVENT_H__
#define __FOTON_DYNAMIC_EVENT_H__

#if FOTON_FIRMWARE_AMT
#define FOTON_DYNAMIC_EVENT     0               //tsp dynamic down event cfg file
#else
#define FOTON_DYNAMIC_EVENT     1               //tsp dynamic down event cfg file
#endif

//#define FUNC_DEBUG_DYN  //j_test

//dyn param size
#define DYN_VER_SIZE            64              //UPDATE VERSION BUF SIZE
#define DYN_TIME_SIZE           32              //UPDATE TIME BUF SIZE 
#define DYN_UPDATE_VER_SIZE     128             //UPDATE VERSION AND TIME BUF SIZE    
#define DYN_SERVER_SIZE         256             //SERVER SIZE 
#define DYN_ALARMID_SIZE        64              //ALARM ID BUF SIZE
#define DYN_RULES_SIZE          10              //RULES COUNT
#define DYN_SIGNAL_SIZE         4               //Alarm Signal COUNT
#define MAX_DYN_TBL_SIZE        (16 * 1024)

#define DYN_TBL_SAVE_PATH       "/usrdata/current/data/image/dyn"
#define DYN_TBL_SAVE_FILE       "/usrdata/current/data/image/dyn/dynamic.json"
#define DYN_TBL_DOWN_FILE       "/usrdata/current/data/image/dyn/dynamic_down.json"

            
typedef enum FT_KL15_STATE_TAG
{
    FT_KL15_ST_ENUM_OFF     = 0,
    FT_KL15_ST_ENUM_ON      = 1,
    FT_KL15_ST_ENUM_INVALID = 2,
}FT_KL15_STATE_ENUM;

#define DYN_STATE_1S            5                       //5HZ
#define DYN_START_20S           (20*DYN_STATE_1S)        
#define DYN_UP_FREQ_5S          (5*DYN_STATE_1S)
#define DYN_CHECK_VIN_FREQ_5S   (5*DYN_STATE_1S)

typedef void (*DYN_UPLOAD_VER_CB)(void * arg);

typedef struct FT_DYN_RESPONSE_TAG {
    int  len;
    char resp[MAX_DYN_TBL_SIZE];
} FT_DYN_RESPONSE;

//codeRule
#define FT_DYN_CODERULE_INTEL       0   //0:Intel
#define FT_DYN_CODERULE_MOTMSB      1   //1:Motorola Msb
#define FT_DYN_CODERULE_MOTLSB      2   //2:Motorola Lsb

// 定义结构体来映射JSON数据  
typedef struct {  
    uint8_t request;                                //是否需要请求[Boolean]                                                   
    uint32_t requestId;                             //请求CANID [String] 
    uint32_t responseId;                            //应答CANID [String]  
    uint32_t requestDid;                            //请求DID   [String] 
    uint32_t canId;                                 //信号CANID [String]  仅当request为false时有效
    uint8_t codeRule;                               //编码格式  [short]  
    uint32_t startBit;                              //开始位    [Integer]  
    uint32_t length;                                //信号长度  [Integer]  
    uint32_t alarmValue;                            //报警值    [Integer]  
    uint32_t alarmDuration;                         //报警值持续时间 [Integer]  
} AlarmSignal_Struct;  

#define DYN_RELATIONSHIP_DEFAULT    1
#define DYN_TIME_DEFAULT            30
typedef struct {  
    char alarmId[DYN_ALARMID_SIZE];                 //报警标识 "ABSFAULT"  [string] 
    uint8_t relationShip;                           //且/或 0：且，1：或 [byte]
    uint32_t time;                                  //报警前后记录数据时间 单位：秒 [Integer]  
    AlarmSignal_Struct alarmSignals[DYN_SIGNAL_SIZE];//数据集合，报文集合 最多有4个alarmSignals [List<object>]
    uint8_t signalCount;                            // 实际alarmSignals的数量  
} Rule_Struct;  
  
typedef struct {  
    char configSpecialAlarmVersion[DYN_VER_SIZE];   //特定报警配置表版本号 [String]  
    char updateTime[DYN_TIME_SIZE];                 //更新时间 [String]  
    Rule_Struct rules[DYN_RULES_SIZE];              //特定报警规则集合[List<object>] 最多有10个rules  
    int ruleCount;                                  //实际rules的数量  
} dynConfig_Struct;  

typedef struct{ //响应码(0：车辆有新配置表下发；1：车辆未关联配置表；2、配置表一致，无新配置表)
    uint8_t result;                                 //响应码 FT_DYN_RESULT_ENUM [Short]
    dynConfig_Struct dyncfgtbl;                     //配置表(响应码为0，返回配置表) [Object]
} Resp_dynCfg_Struct;


#define DYN_CFG_GET_SETUP       0       //上电读取
#define DYN_CFG_TBL_INVALID     1       //无效
#define DYN_CFG_NEWLY_OBTAINED  2       //新得到的
#define DYN_CFG_DIFF_SINCE_LAST 3       //与上次不同
#define DYN_CFG_SAME_AS_LAST    4       //相同 

#define DYN_CHECK_NO_TABLE            0       //NO TABLE
#define DYN_CHECK_HAS_TABLE           1       //HAVE TABLE
#define DYN_CHECK_HAS_DOWN_TABLE      2       //HAVE TABLE DOWN

typedef enum FT_DYN_RESULT
{
    FT_DYN_RES_HAVE       = 0,    //0:车辆有新配置表下发
    FT_DYN_RES_NO_CFG     = 1,    //1:车辆未关联配置表
    FT_DYN_RES_SAME       = 2,    //2:配置表一致，无新配置表
    FT_DYN_RES_INVALID    = 0xFF, //0xFF:未知
}FT_DYN_RESULT_ENUM;

typedef enum FT_DYN_RM_CFG_REASON
{
    FT_DYN_RM_BY_TEST       = 0,    //TEST
    FT_DYN_RM_BY_TSP_NO_CFG = 1,    //TSP NO CFG
    FT_DYN_RM_BY_CFG_TALBE  = 2,    //CFG OR TABLE ERROR
    FT_DYN_RENEW_CFG        = 3,    //CFG UPDATE 
}FT_DYN_RM_CFG_REASON_ENUM;


typedef enum FT_DYN_RELATIONSHIP
{
    FT_DYN_SHIP_AND       = 0,    //0:且
    FT_DYN_SHIP_OR        = 1,    //1:或
}FT_DYN_RELATIONSHIP_ENUM;

//_1_ 处理状态 (state=5:deal event)
typedef enum FT_DYN_VER_STATE
{
    FT_DYN_VER_ST_UNKNOWN       = 0,    //unknown (未知)
	FT_DYN_VER_ACK_ERROR        = 1,    //tps ack error (tsp应答出错)
    FT_DYN_VER_ST_NONE          = 2,    //check no cfg at setup (上电检测无配置版本)
    FT_DYN_VER_ST_HAVE          = 3,    //check have cfg at setup(上电检测有配置版本)
    FT_DYN_VER_ST_UP            = 4,    //up version at setup (上电上传版本号,无则传0)
    FT_DYN_VER_ST_UP_ACK        = 5,    //rx ack verson (收到版本应答)
    FT_DYN_VER_ST_SAVE          = 6,    //save return new version(若有返回新版本则保存)
    FT_DYN_VER_ST_REUP          = 7,    //renew version if new (若有新版本则再上传新版本)
    FT_DYN_VER_ST_REUP_ACK      = 8,    //rx ack verson (收到新版本应答)
    FT_DYN_VER_ST_RENEW         = 9,    //renew version and backup(更新到最新文件进行备份)
    FT_DYN_VER_ST_FINIISH       = 10,   //version deal finish (版本匹配处理完成) 
	FT_DYN_VER_ST_CHECK			= 11,	//event check (事件检测)
}FT_DYN_VER_STATE_ENUM;


typedef struct {
    unsigned int ustate;            //the state ref FT_SPE_EVENT_STATE
    uint64_t tstate;                //the time of state (unit:ms)
    char verBuf[DYN_VER_SIZE + 1];
    char upTimeBuf[DYN_TIME_SIZE + 1];
    unsigned char hasTbl;
    unsigned char cfgTblReady;
    unsigned char result;           //FT_DYN_RESULT_ENUM
    unsigned char consecutive;
    unsigned char capturing;
    unsigned char uploadstate;  
} FT_DYN_VER_INFO;

//(1) rxcanid => map.canid(map.index) 
//(2) dbc[index].bitmask => cond[index/4].cur_mask|dbc[index].bitmask 
//(3) cond[index/4].happen_mask & cond[index/4].cur_mask
//check_step_1
typedef struct {
    uint32_t canid;         //sort canid
    uint8_t index;          //[0-39]
} FT_DYN_MAP_INFO;
//check_step_2
typedef struct {            //[0-39]
    uint32_t canid;         //canid 
    uint64_t sigmask;       //can signal mask 
    uint64_t sigvalue;      //can signal value
    uint64_t bitmask;       //sign happen set bit mask
    uint64_t nbitmask;      //sign unhappen not set bit mask
} FT_DYN_DBC_INFO;
//check_step_3
typedef struct {            //[0-9] DYN_RULES_SIZE  (index/4)
    uint64_t happen_mask;   //event happen mask  (sum of bitmask)
    uint64_t cur_mask;      //cur mask (come from bitmask cond[index/4]|bitmask)
    uint64_t bak_mask;      //bak mask
    uint8_t relationShip;   //且/或 0：且，1：或 [byte]
    uint8_t time;           //unit:second default:30s
    uint8_t happenflag;
} FT_DYN_COND_INFO;


#if FOTON_DYNAMIC_EVENT
int ft_dyn_event_init(INIT_PHASE phase);
void ft_dyn_event_deal_main(void);
unsigned int ft_dyn_get_event_count(void);
unsigned int ft_dyn_event_checking(void);
#else
#define ft_dyn_event_init(PHASE)    0
#define ft_dyn_event_deal_main()   
#define ft_dyn_get_event_count()    0
#define ft_dyn_event_checking()     0
#endif

#endif //__FOTON_DYNAMIC_EVENT_H__