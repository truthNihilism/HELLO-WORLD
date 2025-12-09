#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include "com_app_def.h"
#include "can.h"
#include "dbc.h"
#include "init_038.h"
#include "log_038.h"
#include "list_038.h"
#include "can_api.h"
#include "gps_api.h"
#include "foton.h"
#include "foton_api.h"
#include "cfg_api.h"
#include "shell_api.h"
#include "timer.h"
#include "../support/protocol_038.h"
#include "dev_rw.h"
#include "dir.h"
#include "diag.h"
#include "rds.h"
#include "dev_api.h"
#include "foton_data.h"
#include "foton_hf_data.h"
#include "foton_queue.h"
#include "sock_api.h"
#include "udef_cfg_api.h"
#include "gb32960_api.h"
#ifdef FOTON_FULLDATA_ACQ
#include "fda.h"
#endif
#include "fault_sync.h"
#include "../lcctrl/lcctrl_req.h"
#include "lcctrl_api.h"
#include "foton_canacq.h"
#include "foton_extend.h"
#include "foton_ctrl.h"
#include "dev.h"
#include "foton_disp.h"
#include "internal_signals.h"
#include "../zoneddata/zd.h"
#include "inst_se.h"
#if FOTON_CCS
#include "ccs.h"
#include "J1939tp.h"
#endif
#ifdef FOTON_GB32960_INSPECTION
#include "../../../../gb/gb32960.h"
#endif

/* vehicle type */
/* vehicle information index */
/* motor information index */

/* fuel cell information index */

/* engine information index */
/* extremum index */
/* battery information index */

/* FOTON data type */

/* report data type */
#define FT_RPTTYPE_REALTM   0x02
#define FT_RPTTYPE_DELAY    0x03
/* report packets parameter */
#define FT_MAX_REPORT       350 // 1500

#define FT_ADAPT_TIMEOUT    10000  // 10S

#define FT_CANDAT_TMOUT    3*1000  /*3s*/

#define FT_FUELCELL_TMOUT  3*1000  //3s
/* battery information adapt structure */

/* battery information structure */

/* motor information structure */

/* vehicle information structure */

/* fuel cell information structure */

/* engine information structure */

/* FOTON information structure */

static ft_info_t  ft_infmem[2];
ft_info_t *ft_inf;
static ft_pack_t  ft_datamem[FT_MAX_REPORT];
static ft_pack_t  ft_errmem[(FT_MAX_PACK_CELL + 199) / 200 * 30];
// static ft_pack_t  ft_errmem[30];
static list_t     ft_free_lst;
static list_t     ft_realtm_lst;
static list_t     ft_delay_lst;
static list_t     ft_trans_lst;
static list_t     ft_can_sample_lst;
static list_t    *ft_errlst_head;
static int        ft_warnflag;
static int        ft_pendflag;
static int        ft_triggerflag;  //新增远控变化上报标识
static int        ft_isallow_triggerflag = 0;  //远控数据变化上报标识
int 	          ft_is_allow_login = 0;//ft链路主要控制登出的标志，设置0表示允许登出平台
extern int 	      ft_allow_sleep;
extern uint32_t ft_forbid_sleep_set(int flag, int who);
extern uint32_t g_hardtype;

DECLARE_DBCFLAG(ft_warn);
DECLARE_DBCFLAG(ft_adapt);
//DECLARE_DBCFLAG(ft_triggerflag);

static pthread_mutex_t ft_errmtx;
static pthread_mutex_t ft_datmtx;
static uint16_t ft_datintv;

static int ft_index_r, ft_index_w;
static int ft_index_get_flag = 0;

static uint8_t stableChgState;

volatile uint64_t ft_can_tag;

static uint64_t ignon_time = 0;//上电时间戳

#ifdef FOTON_ZONED_DATA
extern void zd_init(void);
extern void zd_state_shift(void);
#endif
#if defined(FOTON_ZONED_DATA) || defined(FOTON_FULLDATA_ACQ)
extern unsigned char fda_data_source;
static uint32_t g_uptime;
#endif
#ifdef FOTON_DRIVE_BEHAVIOR
extern void drb_tick(void);
extern void drb_set_onstate(uint32_t state);
static uint64_t g_drb_uptime;
#endif

#ifdef FOTON_AEBS_DWARN
extern int  ft_aeb_can_cb(void);
extern void ft_aeb_canfd_inject(canpdu_t * pdu);
#endif

#ifdef FOTON_DM1
extern int J1939_can_callback(canpdu_t * canmsg);
extern int J1939_can_callback_t(void);
extern int ft_dm1_can_cb(void);
#endif

#ifdef FUNC_CAR_38
    #define SIG_LAST_UPTIME(sig)  ((sig))
#else
    #define SIG_LAST_UPTIME(sig)  ((sig)->message->time64)
#endif

__attribute__((unused)) static uint32_t canid_whitelist[FT_CAN_WHITELIST_NUM] = {

	0x210,0x212,0x213,0x214,0x215,0x218,0x220,0x221,0x222,0x223,0x224,0x230,0x231,0x232,0x233,0x234,
	0x235,0x236,0x311,0x312,0x320,0x321,0x322,0x323,0x350,0x351,0x410,0x411,0x412,0x420,0x422,0x450,
	0x451,0x452,0x4E0,0x4E1,0x4E2,0x4E3,0x4E4,0x4E5,0x4E6,0x4E7,0x4E8,0x510,0x511,0x512,0x514,0x520,
	0x521,0x530,0x531,0x532,0x533,0x534,0x535,0x538,0x540,0x541,0x543,0x544,0x545,0x550,0x551,0x560,
	0x562,0x570,0x571,0x572,0x573,0x574,0x575,0x576,0x577,0x578,0x579,0x57A,0x57B,0x57C,0x57D,0x57E,
	0x57F,0x580,0x581,0x582,0x583,0x584,0x585,0x586,0x587,0x588,0x589,0x58A,0x58B,0x58C,0x58D,0x58E,
	0x58F,0x590,0x591,0x592,0x593,0x594,0x595,0x596,0x597,0x598,0x599,0x59A,0x59B,0x59C,0x59D,0x59E,
	0x59F,0x57A,0x5A1,0x5A2,0x5A3,0x5A4,0x5A5,0x5A6,0x5A7,0x5A8,0x5A9,0x5AA,0x5AB,0x5AC,0x5AD,0x5AE,
	0x5AF,0x5B0,0x5B1,0x5B2,0x5B3,0x5B4,0x5B5,0x5B6,0x5B7,0x5B8,0x5B9,0x5BA,0x5BB,0x5BC,0x5BD,0x5BE,
	0x5BF,0x5C0,0x5C1,0x5C2,0x5C3,0x5C4,0x5C5,0x5C6,0x5C7,0x5C8,0x5C9,0x5CA,0x5CB,0x5CC,0x5CD,0x5CE,
	0x5CF,0x5D0,0x5D1,0x5D2,0x5D3,0x5D4,0x5D5,0x5D6,0x5D7,0x5D8,0x5D9,0x5DA,0x5DB,0x5DC,0x5DD,0x5DE,
	0x5DF,0x5E0,0x5E1,0x5E2,0x5E3,0x5E4,0x5E5,0x5E6,0x5E7,0x5E8,0x5E9,0x5EA,0x5EB,0x5EC,0x5ED,0x5EE,
	0x5EF,0x5F0,0x5F1,0x5F2,0x5F3,0x5F4,0x5F5,0x5F6,0x5F7,0x5F8,0x5F9,0x5FA,0x5FB,0x5FC,0x5FD,0x5FE,
	0x5FF,0x600,0x601,0x602,0x603,0x604,0x605,0x606,0x607,0x608,0x609,0x60A,0x60B,0x60C,0x60D,0x60E,
	0x60F,0x610,0x611,0x612,0x613,0x614,0x615,0x616,0x617,0x618,0x619,0x61A,0x61B,0x61C,0x61D,0x61E,
	0x61F,0x620,0x621,0x622,0x623,0x624,0x625,0x626,0x627,0x628,0x629,0x62A,0x62B,0x62C,0x62D,0x62E,
	0x62F,0x630,0x631,0x632,0x633,0x634,0x635,0x636,0x637,0x638,0x639,0x63A,0x63B,0x63C,0x63D,0x63E,
	0x63F,0x640,0x641,0x642,0x643,0x644,0x645,0x646,0x647,0x648,0x649,0x64A,0x64B,0x64C,0x64D,0x64E,
	0x64F,0x650,0x651,0x652,0x653,0x654,0x655,0x656,0x657,0x658,0x659,0x65A,0x65B,0x65C,0x65D,0x65E,
	0x65F,0x660,0x661,0x662,0x663,0x664,0x665,0x666,0x667,0x668,0x669,0x66A,0x66B,0x66C,0x66D,0x66E,
	0x66F,0x670,0x671,0x672,0x673,0x674,0x675,0x676,0x677,0x678,0x679,0x67A,0x67B,0x67C,0x67D,0x67E,
	0x67F,0x680,0x681,0x682,0x683,0x684,0x685,0x686,0x687,0x688,0x689,0x68A,0x68B,0x68C,0x68D,0x68E,
	0x68F,0x690,0x691,0x692,0x693,0x694,0x695,0x696,0x697,0x698,0x699,0x69A,0x69B,0x69C,0x69D,0x69E,
	0x69F
};

static int warn_code[3 * 4][FT_CUSTOM_MAX_WARN_INFO] __attribute__((unused)) = {
    /* rechargeable devices */
    /*  0               1                 2                 3                 4                 5                 6                 7                 8                 9  */
    {0x00000000, 0x00000000, 0x09010140, 0x00000000, 0x00000000, 0x40020109, 0x40030209, 0x09010440, 0x00000000, 0x09010640, \
     0x00000000, 0x09010840, 0x09010940, 0x09010A40, 0x00000000, 0x09010C40, 0x09010D40, 0x09010E40, 0x09010F40, 0x09011040, \
     0x09011140, 0x09011240, 0x09011721, 0x00000000, 0x09011440, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, \
     0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, \
     0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000},
    /*  0               1                 2                 3                 4                 5                 6                 7                 8                 9  */
    {0x09020610, 0x00000000, 0x00000000, 0x10030209, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x09020540, 0x00000000, \
     0x09020740, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, \
     0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, \
     0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, \
     0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000},
    /*  0               1                 2                 3                 4                 5                 6                 7                 8                 9  */
    {0x00000000, 0x09030710, 0x00000000, 0x00000000, 0x09030410, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, \
     0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x09030B40, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, \
     0x00000000, 0x00000000, 0x00000000, 0x09031340, 0x00000000, 0x09031540, 0x00000000, 0x00000000, 0x00000000, 0x00000000, \
     0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, \
     0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000},

    /* electric motor */
    /*  0               1                 2                 3                 4                 5                 6                 7                 8                 9  */
    {0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, \
     0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, \
     0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, \
     0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, \
     0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000},
    /*  0               1                 2                 3                 4                 5                 6                 7                 8                 9  */
    {0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, \
     0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x41120209, 0x00000000, 0x09021541, 0x00000000, \
     0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x09022041, \
     0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, \
     0x09022B41, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000},
    /*  0               1                 2                 3                 4                 5                 6                 7                 8                 9  */
    {0x09030141, 0x09030241, 0x09030341, 0x09030441, 0x09030541, 0x09030641, 0x09030741, 0x09030841, 0x09030941, 0x09030A41, \
     0x09030B41, 0x09030C41, 0x09030D41, 0x09030E41, 0x09030F41, 0x09031041, 0x09031141, 0x09031341, 0x09031441, 0x09031641, \
     0x09031741, 0x09031841, 0x09031941, 0x09031A41, 0x09031B41, 0x09031C41, 0x09031D41, 0x09031E41, 0x09031F41, 0x00000000, \
     0x09032141, 0x09032241, 0x09032341, 0x09032441, 0x09032541, 0x09032641, 0x09032741, 0x09032841, 0x09032941, 0x09032A41, \
     0x00000000, 0x09032C41, 0x09032D41, 0x412E0309, 0x09032F41, 0x09033041, 0x09033141, 0x09033241, 0x00000000, 0x00000000},

    /* engine */
    {0},
    {0},
    {0},

    /* misc */
    {0},
    {0},
    {0}
};

#define ERR_LOCK()          pthread_mutex_lock(&ft_errmtx)
#define ERR_UNLOCK()        pthread_mutex_unlock(&ft_errmtx)
#define DAT_LOCK()          pthread_mutex_lock(&ft_datmtx)
#define DAT_UNLOCK()        pthread_mutex_unlock(&ft_datmtx)
// #define GROUP_SIZE(inf)     RDUP_DIV((inf)->batt.cell_cnt, 200)
#define GROUP_SIZE(inf) (get_gb_report_version() == GB_VERSION_2025 ? 1 : RDUP_DIV((inf)->batt.cell_cnt, 200))

#define FT_CACHE_PATH   COM_SDCARD_DIR"/foton/"
#define FT_CACHE_SIZE   (1 << 16)
#define FT_CACHE_MASK   (FT_CACHE_SIZE - 1)
#define FT_CACHE_GRADE  6

extern uint16_t Reverse16(uint16_t value);
extern int ft_lcctrl_do_send ( unsigned char type , unsigned char* data , int length , unsigned short event_id ,unsigned char dir );


uint64_t ft_get_cantag_uptime_by_mcu(void)
{
    return ft_can_tag;
}

#ifdef FUNC_CAR_38
/* add platform start */
platfrom_st ft_platform;
#else //L5
unsigned char ft_platform[FT_PTF_CONFIG_WORD_LENGTH] = {0};
#endif

uint64_t ft_get_tm_time()
{
    return ft_can_tag;
}

//L5 读取蓝牙钥匙状态（Byte9，Bit6）
//P4 读取蓝牙钥匙状态（Byte16，Bit3）
char ft_platform_get_bluetooth_key(void)
{
    char ret = 0;
    if(g_hardtype == HARDWARE_TYPE_L5){
        ret = ft_platform[FT_PTF_CONFIG_WORD_L5_BT_BYTE_OFFSET] & FT_PTF_CONFIG_WORD_L5_BT_BITMASK ? 1 : 0;
    }else if(g_hardtype == HARDWARE_TYPE_P4) {
        ret = ft_platform[FT_PTF_CONFIG_WORD_P4_BT_BYTE_OFFSET] & FT_PTF_CONFIG_WORD_P4_BT_BITMASK ? 1 : 0;
    }
    return ret;
}

// 读取车窗状态（Byte9，Bit3-2，2位） 支持：车窗为0x3：防夹+一键升降（全车）
char ft_platform_get_window()
{
    unsigned char val = ft_platform[WINDOW_BYTE_INDEX] & WINDOW_MASK;
    return (char)(val >> 2);  // 右移2位，低2位有效
}

// 读取空调状态（Byte43，Bit4-2，3位） 支持：空调为0x0
char ft_platform_get_ac()
{
    unsigned char val = ft_platform[AC_BYTE_INDEX] & AC_MASK;
    return (char)(val >> 2);  // 右移2位，低3位有效
}

// 读取远程打冷状态（Byte53，Bit7） 支持：冷藏车0x1
char ft_platform_get_remote_cool()
{
    return (ft_platform[REMOTE_COOL_BYTE_INDEX] & REMOTE_COOL_MASK) ? 1 : 0;
}

char ft_platform_get_seat_heat()
{
    return (ft_platform[SEAT_HEAT_BYTE_INDEX] & SEAT_HEAT_MASK) ? 1 : 0;
}

// 读取方向盘状态（Byte35，Bit4-3，2位） 支持：方向盘为0x1：多功能方向盘（带加热功能）
char ft_platform_get_steering()
{
    unsigned char val = ft_platform[STEERING_BYTE_INDEX] & STEERING_MASK;
    return (char)(val >> 3);  // 右移3位，低2位有效
}

char ft_platform_get_V2G()
{
    return (ft_platform[V2G_BYTE_INDEX] & V2G_MASK) ? 1 : 0;
}
int ft_platform_init()
{
#ifdef FUNC_CAR_38
    // unsigned int len = FT_PTF_CONFIG_WORD_LENGTH;
    // memset(&ft_platform, 0 ,sizeof(platfrom_st));
    // cfg_get_eol_para(EOL_CFG_ITEM_PLATFORM_CAHR,&ft_platform,&len);
    // log_o ( LOG_FOTON , "get battery type %d",ft_platform_get_battery_preheat());
#else //L5
    char bufstr[FT_PTF_CONFIG_WORD_LENGTH*2];
    unsigned char bufhex[FT_PTF_CONFIG_WORD_LENGTH];
    unsigned int len = FT_PTF_CONFIG_WORD_LENGTH;
    memset(ft_platform,0,sizeof(ft_platform));
    cfg_get_eol_para(EOL_CFG_ITEM_PLATFORM_CAHR,bufstr,&len);
    str2hex(bufstr,sizeof(bufstr),bufhex,sizeof(bufhex));
    memcpy(ft_platform,bufhex,FT_PTF_CONFIG_WORD_LENGTH);
    log_o ( LOG_FOTON , "get bt func:%d L5BT=%X,P4BT=%X",ft_platform_get_bluetooth_key(),ft_platform[FT_PTF_CONFIG_WORD_L5_BT_BYTE_OFFSET],ft_platform[FT_PTF_CONFIG_WORD_P4_BT_BYTE_OFFSET]);
#endif
    return 0;
}
/* add platform end*/


static int ft_fuelcell_get_dbc_data_tm_diff(int id,uint32_t time);

static int data_mux_get(ft_info_t *ftinf, int factor, int * pId, int cnt)
{
    int ii;
    int iddef = 0;
    int msgIdAlive = 0;
    unsigned long long lastTime = 0;
    
    for(ii = 0; ii < cnt; ii++)
    {
        int sigId = *(pId + ii);
        
        if(ftinf->vehi.info[sigId])
        {
            iddef = 1;
            
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(sigId)) < FT_CANDAT_TMOUT)
            {
                if(dbc_get_signal_curr_value(ftinf->vehi.info[sigId]) == 0xfffffffe)
                {
                    return 0xfffffffe;
                }

                return (dbc_get_signal_curr_value(ftinf->vehi.info[sigId]) * factor);
            }
            else
            { 
                if(!lastTime)
                {
                    lastTime = dbc_get_signal_last_uptime(sigId);
                    msgIdAlive = sigId;
                }
                else
                {
                    if(dbc_get_signal_last_uptime(sigId) > lastTime)
                    {
                        lastTime = dbc_get_signal_last_uptime(sigId);
                        msgIdAlive = sigId;
                    }
                }
            }
        }
    }

    if(!iddef)
    {
        return 0xfffffffe; /* return INVALID */
    }

    if(msgIdAlive)
    {
        return (dbc_get_signal_curr_value(ftinf->vehi.info[msgIdAlive]) * factor); /* all signals with valid id timed out */
    }

    log_e(LOG_FOTON, " impossible to get here");
    return 0;
}

__attribute__((unused))static int ft_vehi_info_get_int(ft_info_t *ftinf, int factor, int id0, int id1)
{
    int ids[2];

    ids[0] = id0;
    ids[1] = id1;
    
    return data_mux_get(ftinf, factor, ids, 2);
}

/****************************************************************
function:     ft_elec_diag_ready_check
description: check at present ready exist 
input:        void
output:       ready exist
return:       int
****************************************************************/
int ft_poweron_diag_ready_check()
{
    const dbc_sig_t *sig = NULL;
    int sign_value = 0;

    if ((ft_inf != NULL) && (sig = dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_READY_2])) != NULL)
    {
        sign_value = sig->curr_val;
    }
    else
    {
        log_e(LOG_POWERON_DIAG, "FT_VINF_READY is not exist");
        return 0;
    }

    log_i(LOG_POWERON_DIAG,"ready value: %d",sign_value);

    if (sign_value && ((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_READY_2])) <= FT_CANDAT_TMOUT))
    {
        return 1;
    }
    else
    {
        return 0;
    }

}

int ft_cache_read(int fd, uint8_t *buf, int len)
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

int ft_cache_write(int fd, uint8_t *buf, int len)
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

static int ft_cache_check_sum(uint8_t *data, int len)
{
    uint8_t cs = 0;

    while (len--)
    {
        cs ^= *data++;
    }

    return cs;
}


static int ft_cache_load_info(int *index_r, int *index_w)
{
    uint8_t info[9];
    int fd;

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -1; //formatting
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_CACHE_PATH"cache_info", O_RDONLY)) < 0)
    {
        log_e(LOG_FOTON, "open cache_info fail : %s",strerror(errno));
        if(errno == 2)//No file result in fail
        {
            log_e(LOG_FOTON,"create new file");
            if((fd = open( FT_CACHE_PATH"cache_info" , O_CREAT)) >= 0)
            {
                close(fd);
            }
            if((fd = open( FT_CACHE_PATH"cache_data" , O_CREAT)) >= 0)
            {
                close(fd);
            }
        }
        *index_r = *index_w = 0;
        return 1;
    }

    if (ft_cache_read(fd, info, 9) != 9 || ft_cache_check_sum(info, 8) != info[8])
    {
        log_e(LOG_FOTON, "read cache_info fail %s",strerror(errno));
        *index_r = *index_w = 0;
        close(fd);
        return 2;
    }

    memcpy(index_r, info, 4);
    memcpy(index_w, info + 4, 4);
    close(fd);
    log_o(LOG_FOTON, "read cache_info, index_r=%d, index_w=%d", *index_r, *index_w);
    return 0;
}

static int ft_cache_save_info(int index_r, int index_w)
{
    uint8_t info[9];
    int fd;

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_CACHE_PATH"cache_info", O_RDWR | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open cache_info fail");
        return -1;
    }

    memcpy(info, &index_r, 4);
    memcpy(info + 4, &index_w, 4);
    info[8] = ft_cache_check_sum(info, 8);

    if (ft_cache_write(fd, info, 9) != 9)
    {
        log_e(LOG_FOTON, "write cache_info fail");
        close(fd);
        return -1;
    }

    close(fd);
    log_i(LOG_FOTON, "write cache_info, index_r=%d, index_w=%d", index_r, index_w);
    return 0;
}


static int ft_cache_save_pack(int fd, int index, ft_pack_t *pack)
{
    int posi = index * sizeof(ft_pack_t), size = sizeof(ft_pack_t);

    return lseek(fd, posi, SEEK_SET) < 0 || ft_cache_write(fd, (uint8_t *)pack, size) != size;
}

static int ft_cache_load_pack(int fd, int index, ft_pack_t *pack)
{
    int posi = index * sizeof(ft_pack_t), size = sizeof(ft_pack_t);

    return lseek(fd, posi, SEEK_SET) < 0 || ft_cache_read(fd, (uint8_t *)pack, size) != size;
}

static int ft_cache_load(void)
{
    int cnt = 0, fd;
    int checkLenCnt = 0;
    
    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }
    if(ft_index_get_flag)
    {
        if(ft_cache_load_info(&ft_index_r, &ft_index_w) != 0)
        {
            log_e(LOG_FOTON,"load cache_info fail");
            return 0;
        }
        else
        {
            ft_index_get_flag = 0;
        }
    }
    
    if (ft_index_r == ft_index_w)
    {
        return 0;
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_CACHE_PATH"cache_data", O_RDONLY)) < 0)
    {
        log_e(LOG_FOTON, "open cache_data fail, reset all index");
        ft_index_r = ft_index_w;
        return 0;
    }

    while (cnt < FT_CACHE_GRADE && ft_index_r != ft_index_w)
    {
        ft_pack_t *pack;
        list_t *node;

        //DAT_LOCK();
        if ((node = list_get_first(&ft_free_lst)) == NULL)
        {
            /* it should not be happened */
            log_e(LOG_FOTON, "BIG ERROR: no enough buffer to load cache.");

            while (1);
        }

        //DAT_UNLOCK();

        pack = list_entry(node, ft_pack_t, link);

        if (ft_cache_load_pack(fd, ft_index_r, pack) != 0)
        {
            log_e(LOG_FOTON, "read cache_data fail, index=%d", ft_index_r);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_index_r = ft_index_w = 0;
            //DAT_LOCK();
            list_insert_before(&ft_free_lst, node);
            //DAT_UNLOCK();
            break;
        }
        if((pack->len < 10) || (pack->len > sizeof(pack->data)))
        {
            checkLenCnt++;
            log_e(LOG_FOTON, "get data from cache_data, pack->len=%d", pack->len);
            if(checkLenCnt >= 3)
            {
                checkLenCnt = 0;
                log_e(LOG_FOTON, "read cache_data fail, index=%d", ft_index_r);
                log_e(LOG_FOTON, "reset all index, cache will lost");
                ft_index_r = ft_index_w = 0;
                list_insert_before(&ft_free_lst, node);
                ft_cache_save_info(ft_index_r, ft_index_w);
                close(fd);
                file_delete(FT_CACHE_PATH"cache_data");
                fd = 0;
                break;
            }
        }

        log_i(LOG_FOTON, "read data from cache_data, index=%d", ft_index_r);

        pack->list = &ft_delay_lst;
        pack->type = FT_RPTTYPE_DELAY;

        //DAT_LOCK();
        list_insert_before(&ft_delay_lst, node);
        //DAT_UNLOCK();

        ft_index_r = (ft_index_r + 1) & FT_CACHE_MASK;
        cnt++;
    }

    if (cnt > 0)
    {
        log_i(LOG_FOTON, "read %d data from cache_data", cnt);
        ft_cache_save_info(ft_index_r, ft_index_w);
    }

    close(fd);
    return cnt;
}

static int ft_cache_save(void)
{
    int cnt = 0, fd;

    if (dir_exists(FT_CACHE_PATH) == 0 &&
        dir_make_path(FT_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_FOTON, "open cache path fail, reset all index");
        ft_index_r = ft_index_w = 0;
        return 0;
    }

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_CACHE_PATH"cache_data", O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open cache_data fail, reset all index");
        ft_index_r = ft_index_w = 0;
        return 0;
    }

    while (cnt < FT_CACHE_GRADE)
    {
        ft_pack_t *pack;
        list_t *node;

        //DAT_LOCK();
        if ((node = list_get_first(&ft_delay_lst)) == NULL &&
            (node = list_get_first(&ft_realtm_lst)) == NULL)
        {
            /* it should not be happened */
            log_e(LOG_FOTON, "BIG ERROR: no enough data to save cache.");

            while (1);
        }

        //DAT_UNLOCK();

        pack = list_entry(node, ft_pack_t, link);

        if (ft_cache_save_pack(fd, ft_index_w, pack) != 0)
        {
            log_e(LOG_FOTON, "write cache_data fail, index=%d", ft_index_w);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_index_r = ft_index_w = 0;
            //DAT_LOCK();
            list_insert_before(pack->list, node);
            //DAT_UNLOCK();
            break;
        }

        log_i(LOG_FOTON, "write data to cache_data, index=%d", ft_index_w);

        //DAT_LOCK();
        list_insert_before(&ft_free_lst, node);
        //DAT_UNLOCK();

        ft_index_w = (ft_index_w + 1) & FT_CACHE_MASK;

        if (ft_index_r == ft_index_w)
        {
            log_e(LOG_FOTON, "cache_data overflow, lost index=%d", ft_index_r);
            ft_index_r = (ft_index_r + 1) & FT_CACHE_MASK;
        }

        cnt++;
    }

    if (cnt > 0)
    {
        log_i(LOG_FOTON, "write %d data to cache_data", cnt);
        ft_cache_save_info(ft_index_r, ft_index_w);
    }

    close(fd);
    return cnt;
}

int ft_cache_save_all(void)
{
    int cnt = 0, fd;

    if (dir_exists(FT_CACHE_PATH) == 0 &&
        dir_make_path(FT_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_FOTON, "open cache path fail, reset all index");
        ft_index_r = ft_index_w = 0;
        return 0;
    }

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    if(ft_index_get_flag)
    {
        if(ft_cache_load_info(&ft_index_r, &ft_index_w) != 0)
        {
            log_e(LOG_FOTON,"load cache_info fail");
            return 0;
        }
        else
        {
            ft_index_get_flag = 0;
        }
    }
    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_CACHE_PATH"cache_data", O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open cache_data fail, reset all index");
        ft_index_r = ft_index_w = 0;
        return 0;
    }

    DAT_LOCK();

    while (!list_empty(&ft_delay_lst) || !list_empty(&ft_realtm_lst))
    {
        ft_pack_t *pack;
        list_t *node = list_get_first(&ft_delay_lst);

        if (node == NULL)
        {
            node = list_get_first(&ft_realtm_lst);
        }

        pack = list_entry(node, ft_pack_t, link);

        if (ft_cache_save_pack(fd, ft_index_w, pack) != 0)
        {
            log_e(LOG_FOTON, "write cache_data fail, index=%d", ft_index_w);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_index_r = ft_index_w = 0;
            //DAT_LOCK();
            list_insert_before(pack->list, node);
            //DAT_UNLOCK();
            break;
        }

        log_i(LOG_FOTON, "write data to cache_data, index=%d", ft_index_w);

        //DAT_LOCK();
        list_insert_before(&ft_free_lst, node);
        //DAT_UNLOCK();

        ft_index_w = (ft_index_w + 1) & FT_CACHE_MASK;

        if (ft_index_r == ft_index_w)
        {
            log_e(LOG_FOTON, "cache_data overflow, lost index=%d", ft_index_r);
            ft_index_r = (ft_index_r + 1) & FT_CACHE_MASK;
        }

        cnt++;
    }

    DAT_UNLOCK();

    if (cnt > 0)
    {
        log_o(LOG_FOTON, "write %d data to cache_data", cnt);
        ft_cache_save_info(ft_index_r, ft_index_w);
    }

    close(fd);
    return cnt;
}

static uint32_t ft_data_save_vehi(ft_info_t *ftinf, uint8_t *buf)
{
    uint32_t len = 0, tmp;
    double val;
    //static char odo_flag = 0;
    // unsigned char cartype = ft_get_cartype();
    unsigned char car_speed_suffix = 0;
    unsigned char car_odo_suffix = 0;

    /* data type : vehicle information */
    buf[len++] = FT_DATA_VEHIINFO;

    /* vehicle state */
    if (ftinf->vehi.info[FT_VINF_STATE])
    {
        tmp = dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_STATE]);
        if (get_gb_report_version() == GB_VERSION_2025)
        {
            buf[len++] = ftinf->vehi.state_tbl[tmp] ? ftinf->vehi.state_tbl[tmp] : 0xfe;
        } else {
            if (ftinf->vehi.info[FT_VINF_VCU_FAULT_LEVEL] && dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_VCU_FAULT_LEVEL]) == 3)
                buf[len++] = 0xfe;
            else
            buf[len++] = ftinf->vehi.state_tbl[tmp] ? ftinf->vehi.state_tbl[tmp] : 0xfe;
        }   
    }
    else
    {
        buf[len++] = 0xff;
    }

    /* charge state */
    if (ftinf->vehi.info[FT_VINF_CHARGE])
    {
        tmp = dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_CHARGE]);
        buf[len++] = ftinf->vehi.charge_tbl[tmp] ? ftinf->vehi.charge_tbl[tmp] : 0xfe;
    }
    else
    {
        buf[len++] = 0xff;
    }

    /* vehicle type */
    if (ftinf->vehi.info[FT_VINF_VEHIMODE])
    {
        uint8_t vehimode;
        
        tmp = dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_VEHIMODE]);
        buf[len++] = ftinf->vehi.mode_tbl[tmp] ? ftinf->vehi.mode_tbl[tmp] : 0xfe;
        vehimode = ftinf->vehi.mode_tbl[tmp] ? ftinf->vehi.mode_tbl[tmp] : FT_VEHITYPE_ELECT;
        if(ftinf->vehi.vehi_type != vehimode)
        {
            ftinf->vehi.vehi_type = vehimode;
            log_o(LOG_FOTON, " vehimode was set to %u", vehimode);
        }
    }
    else
    {
        buf[len++] = ftinf->vehi.vehi_type;
    }

    /* vehicle speed, scale 0.1km/h */
    //tmp = ft_vehi_info_get_int(ft_inf, 10, FT_VINF_SPEED, FT_VINF_MSSPEED);
    //car_speed_suffix = (cartype == FT_M4_EV_VEHICLE || cartype == FT_M4_FUEL_VEHICLE)?(FT_VINF_SPEED_REAL_TIME_DATA):(FT_VINF_SPEED);
    // switch( cartype )
    // {
    //     case FT_M4_EV_VEHICLE:
    //     case FT_M4_FUEL_VEHICLE:
            car_speed_suffix = FT_VINF_SPEED_REAL_TIME_DATA;
        // break;
        // case FT_V1_VEHICLE:
        // case FT_P202_VEHICLE:
        // case FT_K1_VEHICLE:
        // case FT_P203_EV_VEHICLE:
        //     car_speed_suffix = FT_VINF_SPEED;
        // break;
        // case FT_VB2_EV_VEHICLE:
        //     car_speed_suffix = FT_VINF_SPEED_ICM;
        // break;
    // }

    tmp = (ftinf->vehi.info[car_speed_suffix])?\
            ((dbc_get_signal_from_id(ftinf->vehi.info[car_speed_suffix])->invalid)? 0xFFFE: dbc_get_signal_curr_value(ftinf->vehi.info[car_speed_suffix]) * 10):0xfffffffe;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* odograph, scale 0.1km */
    
    /*K0R51 odo canid
        cartype    canid        suffix
           K1      0x331        1003
           M4_0    0x18FEC1EE   1003
           M4_3    0x18FEC1EE   1003
           P202    0x331        1039
           P203    0x331        1037
           V1:     0x331        1003
    */
    // switch( cartype )
    // {
    //     case FT_M4_EV_VEHICLE:
    //     case FT_M4_FUEL_VEHICLE:
    //     case FT_V1_VEHICLE:
    //     case FT_K1_VEHICLE:
             car_odo_suffix = FT_VINF_ODO;
    //     break;
    //     case FT_P202_VEHICLE:
    //         car_odo_suffix = FT_VINF_ODO_1;
    //     break;
    //     case FT_P203_EV_VEHICLE:
    //         car_odo_suffix = FT_VINF_ODO_THREE;
    //     break;
    //     case FT_VB2_EV_VEHICLE:
    //         car_odo_suffix = FT_VING_ODO_ICM;
    //     break;
    // }


    if ( ftinf->vehi.info[car_odo_suffix] != 0 )
    {
        val = (dbc_get_signal_from_id(ftinf->vehi.info[car_odo_suffix])->invalid) ? 
            0xfffffffe : dbc_get_signal_curr_value(ftinf->vehi.info[car_odo_suffix]);
        // val = dbc_get_signal_curr_value(ftinf->vehi.info[car_odo_suffix]);
        tmp = val;
    }
    else
    {
        tmp = 0xffffffff;
    }
    
    if(tmp != 0xffffffff && tmp != 0xfffffffe)
    {
        tmp = val * 10.0f;
    }

    if(ft_get_odo_flag())
    {
        if(tmp != 0xffffffff && tmp != 0xfffffffe && tmp != 0)
        {
            ft_set_odo_back_value(tmp);
        }
        else if( tmp == 0)
        {
            tmp = ft_get_odo_back_value();
        }
    }
    else
    {
        tmp = ft_get_odo_back_value();
    }

    buf[len++] = tmp >> 24;
    buf[len++] = tmp >> 16;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

#if 0
    if(ftinf->vehi.info[FT_VINF_ODO] == 0 && ftinf->vehi.info[FT_VINF_ODO_1] == 0)
    {
        tmp = 0xffffffff;
    }
    else if(ftinf->vehi.info[FT_VINF_ODO] && ftinf->vehi.info[FT_VINF_ODO_1] == 0)
    {
        val = dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_ODO]);
        tmp = val;
        odo_flag = FT_VINF_ODO;
    }
    else if(ftinf->vehi.info[FT_VINF_ODO] == 0 && ftinf->vehi.info[FT_VINF_ODO_1])
    {
        val = dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_ODO_1]);
        tmp = val;
        odo_flag = FT_VINF_ODO_1;
    }
    else
    {
        if(ft_fuelcell_get_dbc_data_tm_diff(ftinf->vehi.info[FT_VINF_ODO_1], 3000) == 0xfffffffe)
        {
            if(ft_fuelcell_get_dbc_data_tm_diff(ftinf->vehi.info[FT_VINF_ODO], 3000) == 0xfffffffe)
            {
                if(odo_flag == 0)
                {
                    tmp = 0xfffffffe;
                }
                else
                {
                    val = dbc_get_signal_curr_value(ftinf->vehi.info[(unsigned char)odo_flag]);
                }
            }
            else
            {
                val = dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_ODO]);
                tmp = val;
                odo_flag = FT_VINF_ODO;
            }
        }
        else
        {
            val = dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_ODO_1]);
            tmp = val;
            odo_flag = FT_VINF_ODO_1;
        }
    }

    if(tmp != 0xffffffff && tmp != 0xfffffffe)
    {
        tmp = val * 10.0f;
    }
    
    if(ft_get_odo_flag())
    {
        if(tmp != 0xffffffff && tmp != 0xfffffffe && tmp != 0)
        {
            ft_set_odo_back_value(tmp);
        }
        else if( tmp == 0)
        {
            tmp = ft_get_odo_back_value();
        }
    }
    else
    {
        tmp = ft_get_odo_back_value();
    }

    buf[len++] = tmp >> 24;
    buf[len++] = tmp >> 16;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;
#endif

    /* total voltage, scale 0.1V */
    tmp = ftinf->vehi.info[FT_VINF_VOLTAGE] ?
    ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_VOLTAGE])->invalid) ? \
         0xfffe : dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_VOLTAGE]) * 10 ): 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* total CURRENT, scale 0.1A, offset -1000A */
    if (get_gb_report_version() == GB_VERSION_2025)
    {
        tmp = ftinf->vehi.info[FT_VINF_CURRENT] ?
        ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_CURRENT])->invalid) ? \
            (dev_get_part_no()==L179400000092?0xffff:0xfffe) :  (dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_CURRENT]) * 10 + 30000)) : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
    } else {
        tmp = ftinf->vehi.info[FT_VINF_CURRENT] ?
        ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_CURRENT])->invalid) ? \
            (dev_get_part_no()==L179400000092?0xffff:0xfffe) :  (dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_CURRENT]) * 10 + 10000)) : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
    }
    
    /* total SOC */
    tmp = ftinf->vehi.info[FT_VINF_SOC] ?
    ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_SOC])->invalid) ? \
         0xfe : dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_SOC])) : 0xff;
    if( tmp == 0)
        tmp = ft_get_soc_back_value();
    else if( tmp != 0 && tmp != 0xff && tmp != 0xfe )
        ft_set_soc_back_value( tmp );
    buf[len++] = tmp;

    /* DCDC state */
    if (ftinf->vehi.info[FT_VINF_DCDC])
    {
        tmp = dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_DCDC]);
        buf[len++] = ftinf->vehi.dcdc_tbl[tmp] ? ftinf->vehi.dcdc_tbl[tmp] : 0xfe;
    }
    else
    {
        buf[len++] = 0xff;
    }

    /* shift state */
    if (ftinf->vehi.info[FT_VINF_SHIFT])
    {
        uint8_t sft;

        tmp = dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_SHIFT]);
        sft = ftinf->vehi.shift_tbl[tmp];

        switch (sft)
        {
            case '1'...'6':
                tmp = sft - '0';
                break;

            case 'R':
                tmp = 13;
                break;

            case 'D':
                tmp = 14;
                break;

            case 'P':
                tmp = 15;
                break;

            default:
                tmp = 0;
                break;
        }

        if (ftinf->vehi.info[FT_VINF_DRVIND])
        {
            if (dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_DRVIND]) > 0)
            {
                tmp |= 0x20;
            }
        }
        else if (ftinf->vehi.info[FT_VINF_ACCPEDALST])
        {
            if (dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_ACCPEDALST]) > 0)
            {
                tmp |= 0x20;
            }
        }

        if (ftinf->vehi.info[FT_VINF_BRKIND])
        {
            if (dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_BRKIND]) > 0)
            {
                tmp |= 0x10;
            }
        }
        else if (ftinf->vehi.info[FT_VINF_BRKPAD])
        {
            if (dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_BRKPAD]) > 0)
            {
                tmp |= 0x10;
            }
        }

        buf[len++] = tmp;
    }
    else
    {
        buf[len++] = 0xff;
    }

    if (get_gb_report_version() == GB_VERSION_2025)
    {
        /* insulation resistance, scale 1k */
        tmp = ftinf->vehi.info[FT_VINF_INSULAT] ?
        ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_INSULAT])->invalid) ? \
            0xfffe : dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_INSULAT])) : 0xffff;
        uint32_t tmp2 = ftinf->vehi.info[FT_VINF_BAT_NEG_RESIST] ?
            ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_BAT_NEG_RESIST])->invalid) ? \
                0xfffe : dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_BAT_NEG_RESIST])) : 0xffff;
        if (tmp2 < tmp)//取正极对地和负极对地绝缘电阻较小值
        {
            tmp = tmp2;
        }
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
    } else {
        /* insulation resistance, scale 1k */
        tmp = ftinf->vehi.info[FT_VINF_INSULAT] ?
        ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_INSULAT])->invalid) ? \
            0xfffe : dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_INSULAT])) : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
    }

    if (get_gb_report_version() == GB_VERSION_2025)
    {
        //
    } else {
        /* accelate pad value */
        if(!ftinf->vehi.info[FT_VINF_ACCPAD1])
        {
            tmp = ftinf->vehi.info[FT_VINF_ACCPAD] ?
            ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_ACCPAD])->invalid) ? \
                0xfe : dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_ACCPAD])) : 0xff;
        }
        else
        {
            if(ft_fuelcell_get_dbc_data_tm_diff(ftinf->vehi.info[FT_VINF_ACCPAD1], 3000) == 0xfffffffe)
            {
                tmp = ftinf->vehi.info[FT_VINF_ACCPAD] ?
                ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_ACCPAD])->invalid) ? \
                    0xfe : dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_ACCPAD])) : 0xff;
            }
            else
            {
                tmp = ftinf->vehi.info[FT_VINF_ACCPAD1] ?
                ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_ACCPAD1])->invalid) ? \
                    0xfe : dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_ACCPAD1])) : 0xff;
            }
        }
        buf[len++] = tmp;

        /* break pad value */
        tmp = ftinf->vehi.info[FT_VINF_BRKPAD] ?
        ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_BRKPAD])->invalid) ? \
            0xfe : dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_BRKPAD])) : 0xff;
        buf[len++] = tmp;
    }

    return len;
}

typedef enum {
    ASSIST_TYPE_NONE       = 0x0,   // 000: 无
    ASSIST_TYPE_CELL       = 0x1,   // 001: 基站定位
    ASSIST_TYPE_INS        = 0x2,   // 010: 惯导定位 (二进制010 = 十六进制0x2)
    ASSIST_TYPE_RTK        = 0x3,   // 011: RTK
    ASSIST_TYPE_CAN        = 0x4,   // 100: CAN总线
} ASSIST_TYPE_e;

uint32_t ft_gps_st_data_save(uint8_t* buf)
{
    uint32_t tmp = 0,len = 0;  
    uint8_t module_info = 0;
    char hwinfo[20] = {0};
    param_get_by_id_string(PARA_CFG_ID_GPS_HW_VERINFO, hwinfo,sizeof(hwinfo));
    param_get_by_id_u32(PARA_CFG_GPS_ANT_ST, &tmp);

    buf[len++] = 0x83;
    buf[len++] = 0x00;
    buf[len++] = 0x03;
	buf[len++] = REAL_TIME_INFO_UPDATE_PRO_VER;
    switch (tmp)
    {
        case GPSANT_UNKNOW://uknow
            tmp = 3;
            break;
        case GPSANT_OK://OK
            tmp = 0;
            break;
        case GPSANT_SHORT://short
            tmp = 2;
            break;
        case GPSANT_OPEN://open
            tmp = 1;
            break;
        default:
            break;
    }

    buf[len++] = tmp;
    
    // V7.3 add - 构建定位模组信息字节
    // Bit0: 定位模组形态 (0:内置, 1:外置)
    uint8_t module_form = 1;  // 外置
    module_info |= (module_form & 0x01);
    
    // Bit1: 定位模组类别 (0:单北斗, 1:GNSS)
    uint8_t module_type = 0;  // 单北斗
    module_info |= ((module_type & 0x01) << 1);

    uint8_t module_spec = 0;  // 默认单频
    uint8_t assist_type = ASSIST_TYPE_NONE;  // 默认无辅助定位 
    if (strstr(hwinfo, "ATGM332U-F8S") != NULL) {
        module_spec = 1;          // 双频
        assist_type = ASSIST_TYPE_INS;   // 惯性制导
    } else {
        module_spec = 0;
        assist_type = ASSIST_TYPE_NONE;
    }

    // Bit2: 定位模组规格 (0:单频, 1:双频)
    module_info |= ((module_spec & 0x01) << 2);
    
    // Bit3-5: 辅助定位类别 (000:无 001:基站定位 010:惯导定位 011:RTK 100:CAN总线)
    module_info |= ((assist_type & 0x07) << 3);
    
    // Bit6-7: 预留位
    module_info |= (0x00 << 6);
    
    buf[len++] = module_info;

    return len;
}

uint8_t sign_type = 0;//0:无签名  1:SM2签名

uint32_t ft_sign_data_save(uint8_t* buf,uint32_t buf_len,uint8_t* inbuf)
{
    uint32_t len = 0;  
    unsigned int sig_len = 64;
    unsigned char signature[64] = {0},r_value[32] = {0},s_value[32] = {0};// 提取R值和S值

    buf[len++] = 0xFF;

    //签名类型
    buf[len++] = 0x01;//SM2

    // log_e(LOG_FOTON, "len %d",len);

    if((0 == inst_se_get_sm2_sign_with_za(inbuf, buf_len, signature, &sig_len)) && (64 == sig_len))
    {
        memcpy(r_value, signature, 32);      // 前32字节是R值
        memcpy(s_value, signature + 32, 32); // 后32字节是S值

        uint32_t R_len = 32;//签名R值长度
        buf[len++] = R_len >> 8;
        buf[len++] = R_len;

        memcpy(buf +len, r_value, R_len);//签名R值
        len += R_len;

        uint32_t S_len = 32;//签名S值长度
        buf[len++] = S_len >> 8;
        buf[len++] = S_len;
        
        memcpy(buf +len, s_value, S_len);//签名S值
        len += S_len;
    }
    else
    {
        uint32_t R_len = 0;//签名R值长度
        buf[len++] = R_len >> 8;
        buf[len++] = R_len;
        uint32_t S_len = 0;//签名S值长度
        buf[len++] = S_len >> 8;
        buf[len++] = S_len;
        ERROR("get sm2 sign error!");
    }

    // log_e(LOG_FOTON, "len %d",len);
    // IDUMP("0xff",buf,len);

    return len;
}

uint32_t ft_odo_data_save(uint8_t* buf)
{
    uint32_t tmp = 0,len = 0;
    
    if(ft_inf->vehi.info[FT_VINF_ODO] == 0 && ft_inf->vehi.info[FT_VINF_ODO_1] == 0)
    {
        tmp = 0xffffffff;
    }
    else if(ft_inf->vehi.info[FT_VINF_ODO] && ft_inf->vehi.info[FT_VINF_ODO_1] == 0)
    {
        tmp = dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO]) * 10;
    }
    else if(ft_inf->vehi.info[FT_VINF_ODO] == 0 && ft_inf->vehi.info[FT_VINF_ODO_1])
    {
        tmp = dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_1])  * 10;
    }
    else
    {
        if(ft_fuelcell_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO_1], 3000) == 0xfffffffe)
        {
            if(ft_fuelcell_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ODO], 3000) == 0xfffffffe)
            {
                tmp = 0xfffffffe;
            }
            else
            {
                tmp = dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO]) * 10;
            }
        }
        else
        {
            tmp = dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ODO_1]) * 10;
        }
    }
    if(ft_get_odo_flag())
    {
        if(tmp != 0xffffffff && tmp != 0xfffffffe && tmp != 0)
            ft_set_odo_back_value(tmp);
    }
    else
    {
        tmp = ft_get_odo_back_value();
    }
    buf[len++] = tmp >> 24;
    buf[len++] = tmp >> 16;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;
    
    return len;

}

static uint32_t ft_data_save_cell(ft_info_t *ftinf, uint8_t *buf)
{
    uint32_t len = 0, tmp, cells;
    int i,j;
    static uint32_t start = 0;

    if (get_gb_report_version() == GB_VERSION_2025)
    {
        buf[len++] = FT_INFO_TYPE_BATTVOLT;
        /* 动力蓄电池包个数 */
        buf[len++] = ftinf->batt.batt_packnum;
        
        for (i = 0; i < ftinf->batt.batt_packnum; i++)
        {
            /* 包号 */
            tmp = ftinf->batt.batt_pack[i].batt_packno;
            buf[len++] = tmp;

            /* packet voltage, scale 0.1V */
            tmp = ftinf->batt.batt_pack[i].voltage;
            buf[len++] = tmp >> 8;
            buf[len++] = tmp;

            /* packet current, scale 0.1A, offset -1000A */
            tmp = ftinf->batt.batt_pack[i].current;
            buf[len++] = tmp >> 8;
            buf[len++] = tmp;

            /* 最小并联单元总数 */
            tmp = ftinf->batt.batt_pack[i].cell_cnt;
            buf[len++] = tmp >> 8;
            buf[len++] = tmp;

            /* 本帧最小并联单元电压 */
            for ( j = 0; j < ftinf->batt.batt_pack[i].cell_cnt; j++)
            {
                tmp = ftinf->batt.batt_pack[i].cell_volt[j];
                buf[len++] = tmp >> 8;
                buf[len++] = tmp;
            }
        }
    } else {//2016
        buf[len++] = FT_DATA_BATTVOLT;
        buf[len++] = 1;
        buf[len++] = 1;

        /* packet voltage, scale 0.1V */
        tmp = ftinf->batt.voltage ?
        ((dbc_get_signal_from_id(ftinf->batt.voltage)->invalid) ? \
            0xfffe : dbc_get_signal_curr_value(ftinf->batt.voltage) * 10) : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;

        /* packet current, scale 0.1A, offset -1000A */
        tmp = ftinf->batt.current ?
        ((dbc_get_signal_from_id(ftinf->batt.current)->invalid) ? \
            0xfffe : (dbc_get_signal_curr_value(ftinf->batt.current) * 10 + 10000)) : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;

        /* total cell count */
        buf[len++] = ftinf->batt.cell_cnt >> 8;
        buf[len++] = ftinf->batt.cell_cnt;

        /* start cell of current frame */
        buf[len++] = (start + 1) >> 8;
        buf[len++] = (start + 1);

        /* cell count of current frame */
        cells = MIN(ftinf->batt.cell_cnt - start, 200);
        buf[len++] = cells;

        for (i = start; i < start + cells; i++)
        {
            // tmp = ftinf->batt.cell[i]?
            //     (dbc_get_signal_curr_value(ftinf->batt.cell[i]) == 65535 ? 0xffff :
            //     (dbc_get_signal_from_id(ftinf->batt.cell[i])->invalid? 0xfffe:
            //     ((foton_dynainfo_getaccuracy() == 2)?(dbc_get_signal_curr_value(ftinf->batt.cell[i]) * 100):
            //     (dbc_get_signal_curr_value(ftinf->batt.cell[i]) * 1000))) ): 0xffff ;
            if (ftinf->batt.cell[i] == 0) {
                tmp = 0xffff;
            } else {
                uint16_t curr_value = dbc_get_signal_curr_value(ftinf->batt.cell[i]);
                
                if (curr_value == 65535) {
                    tmp = 0xffff;
                } else if (dbc_get_signal_from_id(ftinf->batt.cell[i])->invalid) {
                    tmp = 0xfffe;
                } else {
                    if (foton_dynainfo_getaccuracy() == 2) {
                        tmp = curr_value * 100;
                    } else {
                        tmp = curr_value * 1000;
                    }
                }
            }
            buf[len++] = tmp >> 8;
            buf[len++] = tmp;
        }

        start = (start + cells) % ftinf->batt.cell_cnt;
    }

    return len;
}
uint32_t ft_data_save_cells(uint8_t *buf)
{
    return ft_data_save_cell(ft_inf, buf);
}

static uint32_t ft_data_save_temp(ft_info_t *ftinf, uint8_t *buf)
{
    uint32_t len = 0, tmp;
    int i,j;

    if (get_gb_report_version() == GB_VERSION_2025)
    {
        buf[len++] = FT_INFO_TYPE_BATTTEMP;

        /* 动力蓄电池包个数 */
        buf[len++] = ftinf->batt.batt_packnum;

        for (i = 0; i < ftinf->batt.batt_packnum; i++)
        {
            /* 包号 */
            tmp = ftinf->batt.batt_pack[i].batt_packno;
            buf[len++] = tmp;

            /* 动力蓄电池包温度探针个数 */
            tmp = ftinf->batt.batt_pack[i].temp_cnt;
            buf[len++] = tmp >> 8;
            buf[len++] = tmp;

            /* 本帧最小并联单元电压 */
            for ( j = 0; j < ftinf->batt.batt_pack[i].temp_cnt; j++)
            {
                buf[len++] = ftinf->batt.batt_pack[i].point_temp[j];
            }
        }
    } else {//2016
        buf[len++] = FT_DATA_BATTTEMP;
        buf[len++] = 1;
        buf[len++] = 1;

        /* total temp count */
        buf[len++] = ftinf->batt.temp_cnt >> 8;
        buf[len++] = ftinf->batt.temp_cnt;

        for (i = 0; i < ftinf->batt.temp_cnt; i++)
        {
            buf[len++] = ftinf->batt.temp[i]?
                ((dbc_get_signal_from_id(ftinf->batt.temp[i])->invalid) ? \
                0xfe : (uint8_t)(dbc_get_signal_curr_value(ftinf->batt.temp[i]) + 40)):0xff;
        }
    }

    return len;
}
uint32_t ft_data_save_temps(uint8_t* buf)
{
    return ft_data_save_temp(ft_inf, buf);
}

static uint32_t ft_data_save_motor(ft_info_t *ftinf, uint8_t *buf)
{
    uint32_t len = 0, i, tmp;

    buf[len++] = FT_DATA_MOTORINFO; ftinf->motor_cnt = foton_dynainfo_getval(ftinf, 0, FT_MINF_MCUNUM);
    buf[len++] = ftinf->motor_cnt;

    for (i = 0; i < ftinf->motor_cnt; i++)
    {
        /* motor number */
        //buf[len++] = i + 1;

        if (ftinf->motor[i].info[FT_MINF_MCUSEQ])
        {
            buf[len++] = foton_dynainfo_getval(ftinf, i, FT_MINF_MCUSEQ);
        } else {
            buf[len++] = 0xff;
        }
        
        if (get_gb_report_version() == GB_VERSION_2025)
        {
            /* motor state */
            if (ftinf->motor[i].info[FT_MINF_STATE])
            {
                if (i == 1)//驱动电机2
                {
                    uint32_t value_tmp = 0;
                    tmp = foton_dynainfo_getval(ftinf, 1, FT_MINF_STATE);//信号1
                    value_tmp = (ftinf->vehi.info[FT_VINF_STATE]) ? dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_STATE]):0xff;//信号2
                    // DEBUG("motor %d %d",tmp,value_tmp);
                    if ((value_tmp == 0)||(value_tmp == 1))
                        buf[len++] = 3;
                    else				
                    buf[len++] = ftinf->motor[i].state_tbl[tmp] ?
                                ftinf->motor[i].state_tbl[tmp] : 0xfe;
                }
                else//驱动电机1或其他
                {
                    uint32_t value_tmp = 0;
                    tmp = foton_dynainfo_getval(ftinf, 0, FT_MINF_STATE);
                    value_tmp = (ftinf->vehi.info[FT_VINF_STATE]) ? dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_STATE]):0xff;
                    if ((value_tmp == 0)||(value_tmp == 1))
                        buf[len++] = 3;
                    else				
                    buf[len++] = ftinf->motor[i].state_tbl[tmp] ?
                                ftinf->motor[i].state_tbl[tmp] : 0xfe;
                }
            }
            else
            {
                buf[len++] = 0xff;
            }
        } else {
            if (ftinf->motor[0].info[FT_MINF_STATE])//16电机状态仅单电机
            {
                uint32_t value_tmp = 0;
                tmp = foton_dynainfo_getval(ftinf, 0, FT_MINF_STATE);
                value_tmp = (ftinf->vehi.info[FT_VINF_STATE]) ? dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_STATE]):0xff;
                if ((value_tmp == 0)||(value_tmp == 1))
                    buf[len++] = 3;
                else				
                buf[len++] = ftinf->motor[i].state_tbl[tmp] ?
                            ftinf->motor[i].state_tbl[tmp] : 0xfe;
            }
            else
            {
                buf[len++] = 0xff;
            }
        }

        if (ftinf->motor[i].info[FT_MINF_MCUTMP])
        {
            /* MCU temperature */
            tmp = ftinf->motor[i].info[FT_MINF_MCUTMP] ?
            ((foton_dynainfo_getval(ftinf, i, FT_MINF_MCUTMP) == 0xfffffffe) ? \
                0xfe : (foton_dynainfo_getval(ftinf, i, FT_MINF_MCUTMP) + 40)) : 0xff;
            buf[len++] = tmp;
        } else {
            buf[len++] = 0xff;
        }

        if (get_gb_report_version() == GB_VERSION_2025)
        {
            if (ftinf->motor[i].info[FT_MINF_SPEED])//驱动电机转速
            {
                /* motor speed, offset -20000rpm */
                tmp = ftinf->motor[i].info[FT_MINF_SPEED] ?
                ((foton_dynainfo_getval(ftinf, i, FT_MINF_SPEED) == 0xfffffffe) ? \
                    0xfffe : (foton_dynainfo_getval(ftinf, i, FT_MINF_SPEED) + 32000)) : 0xffff;
                buf[len++] = tmp >> 8;
                buf[len++] = tmp;
            } else {
                buf[len++] = 0xff;
                buf[len++] = 0xff;
            }

            if (ftinf->motor[i].info[FT_MINF_TORQUE])
            {
                /* motor torque, scale 0.1Nm, offset -2000Nm */
                tmp = ftinf->motor[i].info[FT_MINF_TORQUE] ?
                ((foton_dynainfo_getval(ftinf, i, FT_MINF_TORQUE) == 0xfffffffe) ? \
                    0xfffffffe : (foton_dynainfo_getval(ftinf, i, FT_MINF_TORQUE) * 10 + 200000)) : 0xffffffff;
                buf[len++] = tmp >> 24;
                buf[len++] = tmp >> 16;
                buf[len++] = tmp >> 8;
                buf[len++] = tmp;
            } else {
                buf[len++] = 0xff;
                buf[len++] = 0xff;
                buf[len++] = 0xff;
                buf[len++] = 0xff;
            }
        } else {
            if (ftinf->motor[i].info[FT_MINF_SPEED])//驱动电机转速
            {
                /* motor speed, offset -20000rpm */
                tmp = ftinf->motor[i].info[FT_MINF_SPEED] ?
                ((foton_dynainfo_getval(ftinf, i, FT_MINF_SPEED) == 0xfffffffe) ? \
                    0xfffe : (foton_dynainfo_getval(ftinf, i, FT_MINF_SPEED) + 20000)) : 0xffff;
                buf[len++] = tmp >> 8;
                buf[len++] = tmp;
            } else {
                buf[len++] = 0xff;
                buf[len++] = 0xff;
            }

            if (ftinf->motor[i].info[FT_MINF_TORQUE])
            {
                /* motor torque, scale 0.1Nm, offset -2000Nm */
                tmp = ftinf->motor[i].info[FT_MINF_TORQUE] ?
                ((foton_dynainfo_getval(ftinf, i, FT_MINF_TORQUE) == 0xfffffffe) ? \
                    0xfffffffe : (foton_dynainfo_getval(ftinf, i, FT_MINF_TORQUE) * 10 + 20000)) : 0xffffffff;
                buf[len++] = tmp >> 8;
                buf[len++] = tmp;
            } else {
                buf[len++] = 0xff;
                buf[len++] = 0xff;
            }
        }

        if (ftinf->motor[i].info[FT_MINF_MOTTMP])
        {
            /* motor temperature */
            tmp = ftinf->motor[i].info[FT_MINF_MOTTMP] ?
            ((foton_dynainfo_getval(ftinf, i, FT_MINF_MOTTMP) == 0xfffffffe) ? \
                0xfe : (foton_dynainfo_getval(ftinf, i, FT_MINF_MOTTMP) + 40)) : 0xff;
            buf[len++] = tmp;
        } else {
            buf[len++] = 0xff;
        }

        if (get_gb_report_version() == GB_VERSION_2025)
        {
            //
        } else {
            /* motor voltage, scale 0.1V*/
            tmp = ftinf->motor[i].info[FT_MINF_VOLTAGE] ?
            ((foton_dynainfo_getval(ftinf, i, FT_MINF_VOLTAGE) == 0xfffffffe) ? \
                0xfffe : foton_dynainfo_getval(ftinf, i, FT_MINF_VOLTAGE) * 10) : 0xffff;
            buf[len++] = tmp >> 8;
            buf[len++] = tmp;

            /* motor current, scale 0.1A, offset -1000A */
            tmp = ftinf->motor[i].info[FT_MINF_CURRENT] ?
            ((foton_dynainfo_getval(ftinf, i, FT_MINF_CURRENT) == 0xfffffffe) ? \
                0xfffe : foton_dynainfo_getval(ftinf, i, FT_MINF_CURRENT) * 10 + 10000) : 0xffff;

            buf[len++] = tmp >> 8;
            buf[len++] = tmp;
        }
    }

    return len;
}

uint32_t ft_data_save_motors(uint8_t *buf)
{
    return ft_data_save_motor(ft_inf, buf);
}

static int ft_fuelcell_get_dbc_data_tm_diff(int id,uint32_t time)
{
    if( id > 0)
  	{
		if (ft_get_tm_time() <= time)
		{
			if (dbc_get_signal_last_uptime(id) > 0)
				return 0;
			else
				return 1;
		}
		else
		{
			if ((ft_get_tm_time() - dbc_get_signal_last_uptime(id)) > time)
			{
		        return 0xfffffffe;			
		    }
		    else 
		    {
		        return 0;
		    }
		}
	}
	else 
		return 1;
}

unsigned int fuelcell_carstype(void)
{
    char dbcpath[256 + 1] = {0};
    unsigned int length = 256;

#ifdef FOTON_AUTO_REG
    if (0 == cfg_get_eol_para(EOL_CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#else
    if (0 == cfg_get_para(CFG_ITEM_DBC_PATH, (void *)dbcpath, &length))
#endif
    {
        if(strstr(dbcpath, "P4") != 0)
        {
            return 1;
        }
        else
        {
            return 0;
        }
    }
    return 0;
}

#if 1
uint32_t ft_cell_temp_number(uint8_t *buf) //gb32960-2016
{
    uint32_t tmp,j,i,len = 0;
    
    tmp = ft_inf->fuelcell.info[FT_FCINF_TOTAL] ? \
    (dbc_get_signal_curr_value(ft_inf->fuelcell.info[FT_FCINF_TOTAL])) : 0x00;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;
    j = tmp;
    for(i = 0;i < j; i++)
    {
        /*highest temperature of hydrogen system  */
        tmp = ft_inf->fuelcell.temp[i] ? 
        ((dbc_get_signal_curr_value(ft_inf->fuelcell.temp[i]) == 0xfffffffe) ? \
           0xfe : (dbc_get_signal_curr_value(ft_inf->fuelcell.temp[i]) + 40)) : 0xff;
        buf[len++] = tmp;
    }
    return len;
}
#endif

static uint32_t ft_data_save_fuelcell(ft_info_t *ftinf, uint8_t *buf)
{
    uint32_t len = 0, tmp = 0;
    
    /* data type : fuel cell information */
    buf[len++] = 0x03;

    /* 氢系统中最高温度 */
    tmp = ftinf->fuelcell.info[FT_FCINF_HMS_386_HydrSysHighestTemp] ? 
    ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_HMS_386_HydrSysHighestTemp]) == 0xfffffffe) ? \
         0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_HMS_386_HydrSysHighestTemp])+40) : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* 氢系统中最高温度探针代号 */
    tmp = ftinf->fuelcell.info[FT_FCINF_HMS_386_HydrSysHighestTempNum] ?
    ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_HMS_386_HydrSysHighestTempNum]) == 0xfffffffe) ? \
         0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_HMS_386_HydrSysHighestTempNum])) : 0xffff;
    buf[len++] = tmp;    
    
    /* 氢气最高浓度 */
    tmp = ftinf->fuelcell.info[FT_FCINF_HMS_386_HydrSysHighestConc] ? 
    ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_HMS_386_HydrSysHighestConc]) == 0xfffffffe) ? \
         0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_HMS_386_HydrSysHighestConc])) : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* 氢气最高浓度传感器代号 */
    tmp = ftinf->fuelcell.info[FT_FCINF_HMS_386_HydrSysHighestConcNum] ? 
    ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_HMS_386_HydrSysHighestConcNum]) == 0xfffffffe) ? \
         0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_HMS_386_HydrSysHighestConcNum])) : 0xffff;
    buf[len++] = tmp;
    
    /* 氢气最高压力  */
    tmp = ftinf->fuelcell.info[FT_FCINF_HMS_385_HydrMaxPr] ? 
    ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_HMS_385_HydrMaxPr]) == 0xfffffffe) ? \
           0xfffe : (dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_HMS_385_HydrMaxPr]) *10)) : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* 氢气最高压力传感器代号  */
    tmp = ftinf->fuelcell.info[FT_FCINF_HMS_385_HydrMaxPrCode] ? 
    ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_HMS_385_HydrMaxPrCode]) == 0xfffffffe) ? \
         0xfe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_HMS_385_HydrMaxPrCode])) : 0xff;
    buf[len++] = tmp;

    /* 高压DC/DC状态  */
    tmp = ftinf->fuelcell.info[FT_FCINF_FCU_378_DCDCHVSt] ?
    ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_378_DCDCHVSt]) == 0xfffffffe) ? \
         0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_378_DCDCHVSt]) ) : 0xffff;
    if (tmp == 0) { //关闭
        tmp = 0x2;
    } else if (tmp == 1) { //工作
        tmp = 0x1;
    } else {
        tmp = 0xff;
    }
    buf[len++] = tmp;

    /*剩余氢量百分比  */
    tmp = ftinf->fuelcell.info[FT_FCINF_HMS_391_pct_SOC] ? 
    ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_HMS_391_pct_SOC]) == 0xfffffffe) ? \
         0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_HMS_391_pct_SOC])) : 0xffff;
    buf[len++] = tmp;

    /* 高压DC/DC控制器温度 */
    tmp = ftinf->fuelcell.info[FT_FCINF_FCU_371_DCDCHVTemp] ? 
    ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_371_DCDCHVTemp]) == 0xfffffffe) ? \
         0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_371_DCDCHVTemp])+40) : 0xffff;
    buf[len++] = tmp;

    return len;
}

static uint32_t ft_data_save_extr(ft_info_t *ftinf, uint8_t *buf)
{
    uint32_t len = 0, i=0, tmpv =0, tmpi =0;
    uint32_t maxvid = 0, maxtid = 0, minvid = 0, mintid = 0;
    double maxv =0, maxt =0, minv =0, mint =0;
    static uint32_t packnum = 0;

    maxvid = maxtid = minvid = mintid = 1;
    maxv = minv = ftinf->batt.cell_cnt > 0 ? dbc_get_signal_curr_value(ftinf->batt.cell[0]) : 0;
    maxt = mint = ftinf->batt.temp_cnt > 0 ? dbc_get_signal_curr_value(ftinf->batt.temp[0]) : 0;

    for (i = 0; i < ftinf->batt.cell_cnt; i++)
    {
        double value = dbc_get_signal_curr_value(ftinf->batt.cell[i]);

        if (value > 5)
        {
            continue;
        }

        if (minv > 5 || value < minv)
        {
            minv   = value;
            minvid = i + 1;
        }

        if (maxv > 5 || value > maxv)
        {
            maxv   = value;
            maxvid = i + 1;
        }
    }

    for (i = 0; i < ftinf->batt.temp_cnt; i++)
    {
        double value = dbc_get_signal_curr_value(ftinf->batt.temp[i]);

        if (value > 125)
        {
            continue;
        }

        if (mint > 125 || value < mint)
        {
            mint   = value;
            mintid = i + 1;
        }

        if (maxt > 125 || value > maxt)
        {
            maxt   = value;
            maxtid = i + 1;
        }
    }

    if (ftinf->extr[FT_XINF_MAXVCID])
    {
        maxvid = dbc_get_signal_curr_value(ftinf->extr[FT_XINF_MAXVCID]);
    }

    if (ftinf->extr[FT_XINF_MAXV])
    {
        maxv = dbc_get_signal_curr_value(ftinf->extr[FT_XINF_MAXV]);
    }

    if (ftinf->extr[FT_XINF_MAXTCID])
    {
        maxtid = dbc_get_signal_curr_value(ftinf->extr[FT_XINF_MAXTCID]);
    }

    if (ftinf->extr[FT_XINF_MAXT])
    {
        maxt = dbc_get_signal_curr_value(ftinf->extr[FT_XINF_MAXT]);
    }

    if (ftinf->extr[FT_XINF_MINVCID])
    {
        minvid = dbc_get_signal_curr_value(ftinf->extr[FT_XINF_MINVCID]);
    }

    if (ftinf->extr[FT_XINF_MINV])
    {
        minv = dbc_get_signal_curr_value(ftinf->extr[FT_XINF_MINV]);
    }

    if (ftinf->extr[FT_XINF_MINTCID])
    {
        mintid = dbc_get_signal_curr_value(ftinf->extr[FT_XINF_MINTCID]);
    }

    if (ftinf->extr[FT_XINF_MINT])
    {
        mint = dbc_get_signal_curr_value(ftinf->extr[FT_XINF_MINT]);
    }

    buf[len++] = FT_DATA_EXTREMA;

    buf[len++] = 1;

    if (maxvid > (packnum + 1) * 200)
    {
        tmpi = 200;
        tmpv = 0xffff;
    }
    else if (maxvid > packnum * 200)
    {
        tmpi = maxvid - packnum * 200;
        if(maxv >5)
        {
            tmpv = maxv;
        }
        else
        {
            tmpv = maxv * 1000;
        }
    }
    else
    {
        tmpi = 1;
       tmpv = 0xffff;
    }

    buf[len++] = tmpi;
    buf[len++] = tmpv >> 8;
    buf[len++] = tmpv;

    buf[len++] = 1;

    if (minvid > (packnum + 1) * 200)
    {
        tmpi = 200;
        tmpv = 0xffff;
    }
    else if (minvid > packnum * 200)
    {
        tmpi = minvid - packnum * 200;
        if(minv > 5)
        {
            tmpv = minv;
        }
        else
        {
            tmpv = minv * 1000;
        }

    }
    else
    {
         tmpi = 1;
        tmpv = 0xffff;
    }

    buf[len++] = tmpi;
    buf[len++] = tmpv >> 8;
    buf[len++] = tmpv;

    buf[len++] = 1;
    buf[len++] = maxtid;
    buf[len++] = maxt + 40;
    buf[len++] = 1;
    buf[len++] = mintid;
    buf[len++] = mint + 40;

    packnum = (packnum + 1) % GROUP_SIZE(ftinf);

    return len;
}

static uint32_t ft_data_save_warn(ft_info_t *ftinf, uint8_t *buf)
{
    uint32_t len = 0, i, j, warnbit = 0, warnlvl = 0;
    uint32_t maxWarnlvl = 0;

    // 用于存储通用报警故障等级列表
    uint8_t general_warn_list[28 * 2] = {0}; // 截至燃料电池电堆超温报警,最大28个故障，每个2字节
    uint8_t general_warn_count = 0;
    
    for (i = 0; i < 3; i++)
    {
        for (j = 0; j < 32; j++)
        {
            if (ftinf->warn[i][j] && 
            ((dbc_get_signal_curr_value(ftinf->warn[i][j]) && (dbc_get_signal_curr_value(ftinf->warn[i][j]) != 0xfffffffe)) || 
            (ftinf->warn[3][j] && 
            (dbc_get_signal_curr_value(ftinf->warn[3][j]) && (dbc_get_signal_curr_value(ftinf->warn[3][j]) != 0xfffffffe)))))
            // index 3,as a relevance channel,if the is two canid used for on warning
            {
                if (j == 0x0D && ((tm_get_time() - ignon_time) < FT_POWERON_SELF_TIME))//上电12s再判断制动报警
                {
                    if (get_gb_report_version() == GB_VERSION_2025) {
                        continue;
                    }
                }
                
                warnbit |= 1 << j;
                warnlvl  = i + 1;
                if (j == 0x17)//可充电储能装置热事件报警
                {
                    // ERROR("lv4 warnning triggered");
                    maxWarnlvl = 4;
                    warnlvl = 4;
                }
                if(warnlvl > maxWarnlvl)
                {
                    maxWarnlvl = warnlvl;
                } 

                if (get_gb_report_version() == GB_VERSION_2025)
                {
                    // 记录通用报警故障到列表
                    if (general_warn_count < 28) {
                        general_warn_list[general_warn_count * 2] = j;     // 报警标志位序号
                        general_warn_list[general_warn_count * 2 + 1] = warnlvl; // 报警等级
                        general_warn_count++;
                    }
                } else {
                    //
                }
            }
        }
    }

    if (ftinf->warntest)
    {
        warnbit |= 1;
        warnlvl  = 3;
        if (get_gb_report_version() == GB_VERSION_2025)
        {
            // 测试模式下也添加到通用报警列表
            if (general_warn_count < 28) {
                general_warn_list[general_warn_count * 2] = 0;     // 报警标志位序号
                general_warn_list[general_warn_count * 2 + 1] = 3; // 报警等级
                general_warn_count++;
            }
        }
    }

    if (get_gb_report_version() == GB_VERSION_2025)
    {
        buf[len++] = FT_INFO_TYPE_WARNNING;
    } else {
        buf[len++] = FT_DATA_WARNNING;
    }
    
    buf[len++] = maxWarnlvl;
    buf[len++] = warnbit >> 24;
    buf[len++] = warnbit >> 16;
    buf[len++] = warnbit >> 8;
    buf[len++] = warnbit;

#if 1
    buf[len++] = 0;     /* battery fault */
    buf[len++] = 0;     /* motor fault */
    buf[len++] = 0;     /* engin fault */
    buf[len++] = 0;     /* other fault */
#else
    for(subsys = 0; subsys < 4; subsys++)
    {
        uint32_t sumIdx = len; len++;
        buf[sumIdx] = 0;
        
        for (i = 0; i < 3; i++)
        {
            for (j = 0; j < FT_CUSTOM_MAX_WARN_INFO; j++)
            {
                int sigId = ftinf->warn_custom[subsys * 3 + i][j];
                int code = warn_code[subsys * 3 + i][j];
                
                if(sigId && dbc_get_signal_curr_value(sigId) && (dbc_get_signal_curr_value(sigId) != 0xfffffffe))
                {
                    if(i + 1 > warnlvl)
                    {
                        warnlvl  = i + 1;
                    }
                    
                    buf[sumIdx]++;
                    buf[len++] = code >> 24;
                    buf[len++] = code >> 16;
                    buf[len++] = code >> 8;
                    buf[len++] = code;
                }
            }
        }
    }

    // update warn level
    buf[warnlvlIdx] = warnlvl;
#endif

    if (get_gb_report_version() == GB_VERSION_2025)
    {
        /* 通用报警故障总数 */
        buf[len++] = general_warn_count;  // N5个通用报警总个数
        /* 通用报警故障等级列表 */
        if (general_warn_count > 0) {
            memcpy(&buf[len], general_warn_list, general_warn_count * 2);
            len += general_warn_count * 2;
        }
    }

    return len;
}

static uint32_t ft_data_save_engin(ft_info_t *ftinf, uint8_t *buf)
{
    uint32_t len = 0, tmp;

    /* data type : engine information */
    buf[len++] = FT_DATA_ENGINEINFO;

    /* engine state */
    if (ftinf->engin.info[FT_EINF_STATE])
    {
        tmp = dbc_get_signal_curr_value(ftinf->engin.info[FT_EINF_STATE]);
        buf[len++] = ftinf->engin.state_tbl[tmp] ? ftinf->engin.state_tbl[tmp] : 0xff;
    }
    else
    {
        buf[len++] = 0xff;
    }

    /* engine speed, scale 1rpm */
    tmp = ftinf->engin.info[FT_EINF_SPEED] ?
          dbc_get_signal_curr_value(ftinf->engin.info[FT_EINF_SPEED]) : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* fule rate, scale 0.01L/100km */
    tmp = ftinf->engin.info[FT_EINF_FUELRATE] ?
          dbc_get_signal_curr_value(ftinf->engin.info[FT_EINF_FUELRATE]) * 100 : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    return len;
}

static int ft_infocollect_get_dbc_data_tm_diff(int id,uint32_t time)
{
    if( id > 0)
  	{
		if (ft_get_tm_time() <= time) // tm_get_time
		{
			if (dbc_get_signal_last_uptime(id) > 0)
				return 0;
			else
				return 1;
		}
		else
		{
			if ((ft_get_tm_time() - dbc_get_signal_last_uptime(id)) > time)
			{
		        return 1;			//超时，没收到报文
		    }
		    else 
		    {
		        return 0;		    //有报文
		    }
		}
	}
	else 
		return 1;
}
//远控变化上报
extern int get_car_type(void);

#define SET_BIT_IN_MAP(sig, bitpos) do{    \
    if(ft_inf && ft_inf->trigger_info[sig] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[sig],FT_INFOCOLLECT_TMOUT*10))){ \
        STBIT(bitmap_info[bitpos / 8], bitpos % 8); \
        pInfo->candata_info_len++; \
    }}while(0);

#define STUFF_BYTE(sig, bitpos) do{    \
    if (ISBITSET(bitmap_info[bitpos / 8], bitpos % 8)){ \
        if(len + 1 <= sizeof(buf)){ \
            buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[sig]); \
        }else{ \
            log_e(LOG_FOTON, " data change report buf overflow !!! buf size %u, now len %u", sizeof(buf), len); \
        } \
    }}while(0);

static uint32_t ft_data_ctrl_change_report(ft_info_t *ftinf, uint8_t timingheat_staus, uint8_t timingheat_value)
{
    uint32_t len = 0;
    uint8_t buf[128]={0};

    candata_change_report_t general_info_rpt;
	candata_block_info_t * pInfo = &general_info_rpt.data_group_info.data_block_info;
	memset(&general_info_rpt,0,sizeof(general_info_rpt));

    general_info_rpt.pkg_total_snum = 1;
	general_info_rpt.pkg_total_snum = Reverse16(general_info_rpt.pkg_total_snum);
	general_info_rpt.pkg_num = 1;
	general_info_rpt.pkg_num = Reverse16(general_info_rpt.pkg_num);
	general_info_rpt.data_group_total_num = 1;
    memcpy(buf, &general_info_rpt, 5);
	len += 5;
	
	general_info_rpt.data_group_info.data_group_snum = 1;
	general_info_rpt.data_group_info.data_block_num = 1;
	memcpy(buf+len,&general_info_rpt.data_group_info,2);
	len += 2;
	
    //此处需要按照格式拼接buf
	pInfo->block_id = 0x5;//数据块id=变化上报
    buf[len++] = pInfo->block_id;

    pInfo->bitmap_sig_bit =0x77;// --L5位图十进制119 
    pInfo->bitmap_sig_bit = Reverse16(pInfo->bitmap_sig_bit);
    memcpy(buf+len, &pInfo->bitmap_sig_bit, 2);
    len += 2;

    //清除pInfo->bitmap_info中的第0-5位的标志位。
    // pInfo->bitmap_info = 0;

    // uint8_t  pbitmap_info1 = 0, pbitmap_info2 = 0,  pbitmap_info3 = 0;       //位图信息
    /*pbitmap_info1*/
    uint8_t bitmap_info[CTRL_CHANGE_BITMAP_INFO_COUNT] = {0};
    /*pbitmap_info2*/
    int32_t bit = 0;
    //int byte_index = bit / 8;
    //int bit_index = bit % 8;

    //司机门锁状态
    if(ft_inf->trigger_info[FT_CTRL_BD1_ST_DDLOCK] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_BD1_ST_DDLOCK],FT_INFOCOLLECT_TMOUT*10)))
    {   bit = 1;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }

    //控制器开关状态
    if(ft_inf->trigger_info[FT_CTRL_CLM2_ST_ACSYSTEM] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_CLM2_ST_ACSYSTEM],FT_INFOCOLLECT_TMOUT*10)))
    {   bit = 2;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }

    //动力电池加热状态
    if(ft_inf->trigger_info[FT_CTRL_CHAREPORT_BATTHEART_ST] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_CHAREPORT_BATTHEART_ST],FT_INFOCOLLECT_TMOUT*10)))
    {   bit = 4;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }
   
    //司机门状态
    if(ft_inf->trigger_info[FT_CTRL_VDCU_OpenStatusofDoor_Drvr] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VDCU_OpenStatusofDoor_Drvr],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 7;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }
     //副司机门状态
    if(ft_inf->trigger_info[FT_CTRL_VDCU_OpenStatusofDoor_Pass] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VDCU_OpenStatusofDoor_Pass],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 8;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    } 

    //后背门状态
    if(ft_inf->trigger_info[FT_CTRL_BD1_ST_RLDAJARORBDAJAR] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_BD1_ST_RLDAJARORBDAJAR],FT_INFOCOLLECT_TMOUT*10)))
    {   bit = 9;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }

    //侧滑门状态
    if(ft_inf->trigger_info[FT_CTRL_BD1_ST_RRDAJARORSSDAJAR] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_BD1_ST_RRDAJARORSSDAJAR],FT_INFOCOLLECT_TMOUT*10)))
    {   bit = 10;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }

    //引擎盖状态
    if(ft_inf->trigger_info[FT_CTRL_BCM1_ST_HOODAJAR] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_BCM1_ST_HOODAJAR],FT_INFOCOLLECT_TMOUT*10)))
    {   bit = 11;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }

    //位置灯状态
    if(ft_inf->trigger_info[FT_CTRL_LA1_ST_POSLAMP] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_LA1_ST_POSLAMP],FT_INFOCOLLECT_TMOUT*10)))
    {   bit = 12;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }

    //除霜状态
    if(ft_inf->trigger_info[FT_CTRL_VCU_DEFROST_STA] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VCU_DEFROST_STA],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 14;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }

    //冷机启动状态/运转状态
    if(ft_inf->trigger_info[FT_CTRL_VCU_OPERATE_STA] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VCU_OPERATE_STA],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 15;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }

    //备电状态
    if(ft_inf->trigger_info[FT_CTRL_VCU_STANDBY_STA] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VCU_STANDBY_STA],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 17;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }
    //制冷加温运行状态--L5改为冷机故障状态
    if(ft_inf->trigger_info[FT_CTRL_VCU_COLD_FAULT_STA] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VCU_COLD_FAULT_STA],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 18;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }

    //充电保温功能开关状态
    if(ft_inf->trigger_info[FT_CTRL_VBUS_CHARGING_KEEPWARM_SWITCH_STA] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VBUS_CHARGING_KEEPWARM_SWITCH_STA],FT_INFOCOLLECT_TMOUT*10))) 
    {   
        bit = 22;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }
    //动力电池充电保温状态
    if(ft_inf->trigger_info[FT_CTRL_VBUS_CHARGING_KEEPWARM_STA] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VBUS_CHARGING_KEEPWARM_STA],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 26;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }
    //门锁 包含主副驾
    if(ft_inf->trigger_info[FT_CTRL_VDCU_LockStatusofDoor_Drvr] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VDCU_LockStatusofDoor_Drvr],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 27;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len += 2;
    }

    //门锁 包含主副驾
    if(ft_inf->trigger_info[FT_CTRL_VBUS_VCU4_St_DISCHARGE_STA] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VBUS_VCU4_St_DISCHARGE_STA],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 28;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }
    //用户设定温度显示
    if(ft_inf->trigger_info[FT_CTRL_VDCU_ACTempLevelDisp] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VDCU_ACTempLevelDisp],FT_INFOCOLLECT_TMOUT*10))) 
    {
        for (bit = 38; bit <= 44; bit++) 
        {
            STBIT(bitmap_info[bit / 8], bit % 8);
        }
        pInfo->candata_info_len += 7;
    }

    //主驾座椅加热状态
    if(ft_inf->trigger_info[FT_CTRL_VDCU_DrSeatHeatSts] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VDCU_DrSeatHeatSts],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 45;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len++;
    }

    //预约直流充电功能开关状态反馈
    if(ft_inf->trigger_info[FT_CTRL_VBUS_DCChgByApSwtFb] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VBUS_DCChgByApSwtFb],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 47;
        STBIT(bitmap_info[bit / 8], bit % 8);
        bit = 48;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len += 2;
    }
    //充电线连接状态
    if(ft_inf->trigger_info[FT_CTRL_VDCU_St_ChargerLine] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VDCU_St_ChargerLine],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 49;
        STBIT(bitmap_info[bit / 8], bit % 8);
        bit = 50;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len += 2;
    } 
    //直流充电停止开关反馈
    //方向盘加热PWM输出状态
    if(ft_inf->trigger_info[FT_CTRL_VDCU_SWH_St_Heat] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VDCU_SWH_St_Heat],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 52;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len++;
    }
    //位置灯控制请求
    if(ft_inf->trigger_info[FT_CTRL_VDCU_SPosnLigjtReq] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VDCU_SPosnLigjtReq],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 53;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len++;
    }
    //后视镜加热状态
    if(ft_inf->trigger_info[FT_CTRL_VDCU_RearviewHeatSts] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VDCU_RearviewHeatSts],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 56;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len++;
    }
    //模式状态
    if(ft_inf->trigger_info[FT_CTRL_VCU_MODE_STA] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VCU_MODE_STA],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 57;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len++;
    }
    //外部灯光巡检控制状态
    if(ft_inf->trigger_info[FT_CTRL_VBUS_ExtLightInspectionCtrl] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VBUS_ExtLightInspectionCtrl],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 58;
        STBIT(bitmap_info[bit / 8], bit % 8);
        bit = 59;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len += 2;
    } 
    //寻车电喇叭请求
    if(ft_inf->trigger_info[FT_CTRL_VDCU_SearchingCarElectricHorReq] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VDCU_SearchingCarElectricHorReq],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 60;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len++;
    }

    bit = 61;
    STBIT(bitmap_info[bit / 8], bit % 8);
    pInfo->candata_info_len++;

    //前除霜
    if(ft_inf->trigger_info[FT_CTRL_CLM2_ST_FRONTDEFROST] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_CLM2_ST_FRONTDEFROST],FT_INFOCOLLECT_TMOUT*10)))
    {   bit = 62;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }

    //自动模式
    if(ft_inf->trigger_info[FT_CTRL_CLM2_ST_AUTO] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_CLM2_ST_AUTO],FT_INFOCOLLECT_TMOUT*10)))
    {   bit = 63;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }

    //温度设置_左侧
    if(ft_inf->trigger_info[FT_CTRL_CLM2_ST_SETTEMPAUTOMATICAC_L] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_CLM2_ST_SETTEMPAUTOMATICAC_L],FT_INFOCOLLECT_TMOUT*10)))
    {   bit = 64;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len++;
    }

    if(ft_inf->trigger_info[FT_CTRL_VBUS_VCU21_StopACDcDischargingSwtFb] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VBUS_VCU21_StopACDcDischargingSwtFb],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 72;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len++;
    }
    if(ft_inf->trigger_info[FT_CTRL_VBUS_StopDCChargingSwtFb] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_VBUS_StopDCChargingSwtFb],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 73;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len++;
    }

    for (int i = FT_CTRL_EHB_St_FluidLevel; i <= FT_CTRL_FrontOperatorWiperSwt; i++) 
    {
        if (ft_inf->trigger_info[i] && !ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[i], FT_INFOCOLLECT_TMOUT * 10)) 
        {
            bit = i+31;
            STBIT(bitmap_info[bit / 8], bit % 8);
            pInfo->candata_info_len++;
            log_o( LOG_FOTON , "i:%d bit:%d info_len:%d",i,bit,pInfo->candata_info_len );
        }
    }    

    if(ft_inf->trigger_info[FT_CTRL_BATY_THERMAL_WARN_STM] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_BATY_THERMAL_WARN_STM],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 115;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len++;
    }

    if(ft_inf->trigger_info[FT_CTRL_SLIPPERY_ROAD_WARN_STM] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_SLIPPERY_ROAD_WARN_STM],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 116;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len++;
    }

    if(ft_inf->trigger_info[FT_CTRL_BATTERY_CHG_WRN] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[FT_CTRL_BATTERY_CHG_WRN],FT_INFOCOLLECT_TMOUT*10))) 
    {
        bit = 117;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len++;
    }
    
    SET_BIT_IN_MAP(FT_CTRL_VDCU_MIRROR_SWTICH_STS, 118);
    #if 0
    for (int i = FT_CTRL_BW1_SM_ST_STATE; i <= FT_CTRL_LA1_ST_HAZARDWARNING; i++) 
    {
        if (ft_inf->trigger_info[i] && !ft_infocollect_get_dbc_data_tm_diff(ft_inf->trigger_info[i], FT_INFOCOLLECT_TMOUT * 10)) 
        {
            bit = i+23;
            STBIT(bitmap_info[bit / 8], bit % 8);
            pInfo->candata_info_len++;
            log_o( LOG_FOTON , "i:%d bit:%d info_len:%d",i,bit,pInfo->candata_info_len );
        }
    }   
    #endif
    
    //位图0x38 协议要求位图采用小端
    for (int i = 0; i < CTRL_CHANGE_BITMAP_INFO_COUNT; i++) {
        buf[len++] = bitmap_info[i];
    }

    pInfo->candata_info_len = Reverse16(pInfo->candata_info_len); //can数据信息长度
    memcpy(buf+len, &pInfo->candata_info_len, 2);
    len += 2; 

    bit = 1;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_BD1_ST_DDLOCK]);
    }
    bit = 2;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_CLM2_ST_ACSYSTEM]);
    }
    ///动力电池加热状态
    bit = 4;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_CHAREPORT_BATTHEART_ST]);
    }
    bit = 7;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_OpenStatusofDoor_Drvr]);
    }
    bit = 8;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_OpenStatusofDoor_Pass]);
    }
    bit = 9;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_BD1_ST_RLDAJARORBDAJAR]);
    }  
    bit = 10;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_BD1_ST_RRDAJARORSSDAJAR]);
    } 
    bit = 11;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_BCM1_ST_HOODAJAR]);
    }  
    bit = 12;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_LA1_ST_POSLAMP]);
    }  
    bit = 14;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VCU_DEFROST_STA]);
    }
    bit = 15;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VCU_OPERATE_STA]);
    }
    bit = 17;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VCU_STANDBY_STA]);
    }
    bit = 18;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VCU_COLD_FAULT_STA]);
    }
    bit = 22;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VBUS_CHARGING_KEEPWARM_SWITCH_STA]);
    }
    bit = 26;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VBUS_CHARGING_KEEPWARM_STA]);
    }
    bit = 27; //2 byte
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_LockStatusofDoor_Drvr]);
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_LockStatusofDoor_Pass]);
    }
    bit = 28;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    { 
        log_i( LOG_FOTON , "** value:(%f)",dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VBUS_VCU4_St_DISCHARGE_STA]));  
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VBUS_VCU4_St_DISCHARGE_STA]);
    }
    bit = 38;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_ACTempLevelDisp]);
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_ACOnOffDisp]);
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_ACFrontDefrostDisp]);
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_ACBlowerLevelDisp]);
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_ACCycleMotorDisp]);
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_ACMaxDisp]);
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_AC_HeatingMaxSts]);
    }
    bit = 45;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_DrSeatHeatSts]);
    }
    bit = 47;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VBUS_DCChgByApSwtFb]);
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VBUS_DCChgByApStartFb]);
    }
    bit = 49;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_St_ChargerLine]);
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_St_ChargerIndicator]);
    }
    bit = 52;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_SWH_St_Heat]);
    }
    bit = 53;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_SPosnLigjtReq]);
    }
    bit = 56;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_RearviewHeatSts]);
    }
    bit = 57;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VCU_MODE_STA]);
    }
    bit = 58;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VBUS_ExtLightInspectionCtrl]);
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VBUS_SearchVehLiCtrlSts]);
    }
    bit = 60;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VDCU_SearchingCarElectricHorReq]);
    }
    bit = 61;
    if( ISBITSET(bitmap_info[bit / 8], bit % 8) )
    {
        buf[len++] = (internal_sig_get_by_id(INTERN_SIG_WAKESRC) & INTERN_WAKESRC_PW_BIT)? 1:0;
    }
    bit = 62;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_CLM2_ST_FRONTDEFROST]);
    }
    bit = 63;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_CLM2_ST_AUTO]);
    }
    bit = 64;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_CLM2_ST_SETTEMPAUTOMATICAC_L]);
    }
    bit = 72;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VBUS_VCU21_StopACDcDischargingSwtFb]);
    }
    bit = 73;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_VBUS_StopDCChargingSwtFb]);
    }  

    for (int i = FT_CTRL_EHB_St_FluidLevel; i <= FT_CTRL_FrontOperatorWiperSwt; i++) {
        bit = i+31;

        if (ISBITSET(bitmap_info[bit / 8], bit % 8)) {
            buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[i]);
            log_i( LOG_FOTON , "** i:%d bit:%d value:(%f) %d",i,bit,dbc_get_signal_curr_value(ftinf->trigger_info[i]), buf[len]);
        }
    }

    bit = 115;//动力电池热失控预警
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_BATY_THERMAL_WARN_STM]);
    }  
    bit = 116;//车辆溜坡报警信号
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_SLIPPERY_ROAD_WARN_STM]);
    }
    bit = 117;//铅酸电池低电量远程报警信号
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {   
        log_e( LOG_FOTON ," battert low %d \n",(uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_BATTERY_CHG_WRN]));
        buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[FT_CTRL_BATTERY_CHG_WRN]);
    }
    
    STUFF_BYTE(FT_CTRL_VDCU_MIRROR_SWTICH_STS, 118);
    
    log_e( LOG_FOTON ," change data report \n");
    #if 0
    for (int i = FT_CTRL_BW1_SM_ST_STATE; i <= FT_CTRL_LA1_ST_HAZARDWARNING; i++) 
    {
        bit = i+23;

        if (ISBITSET(bitmap_info[bit / 8], bit % 8)) {
            buf[len++] = (uint8_t)dbc_get_signal_curr_value(ftinf->trigger_info[i]);
            log_i( LOG_FOTON , "** i:%d bit:%d value:(%f) %d",i,bit,dbc_get_signal_curr_value(ftinf->trigger_info[i]), buf[len]);
        }
    }    
    #endif
    ft_lcctrl_do_send( FT_EXTEND_UP ,(unsigned char*)buf , len, FT_CANDATA_REPORT_MSGID , FT_EXTEND_UP_COMMAND );
    return len;
}

int ft_data_removal_powerrBattery_check()
{
    static unsigned char last_status = 0xff;
    static uint64_t status_time = 0;//信号变化时间
    unsigned char current_status = (internal_sig_get_by_id(INTERN_SIG_WAKESRC) & INTERN_WAKESRC_PW_BIT)? 1:0;
    int ret = 0;

    if (last_status != current_status) {
        if (status_time == 0)
        {
            status_time = tm_get_time();
        }
        if (tm_get_time() - status_time >= 1500)//防止信号抖动
        {
            status_time = 0;
            if (last_status != 0xff)
            {
                log_e(LOG_FOTON, "PowerBattery removal change check %d last %d", current_status, last_status);
                ft_data_ctrl_change_report(ft_inf, 0, 0);
                ret = 1;
            }
            last_status = current_status;
        }
    } else {
        status_time = 0;
    }

    return ret;
}

//单次远控变化上报
void ft_data_ctrl_onechange_report(uint8_t timingheat_staus, uint8_t timingheat_value)
{
    ft_data_ctrl_change_report(ft_inf, timingheat_staus, timingheat_value);
    return;
}
//远控周期上报 5s
uint32_t ft_data_ctrl_cycle_report(ft_info_t *ftinf)
{
    uint32_t len = 0;
    int8_t buf[128]={0};
    int32_t bit = 0;

    candata_change_report_t general_info_rpt;
	candata_block_info_t * pInfo = &general_info_rpt.data_group_info.data_block_info;
//	int cartype = get_car_type(); //获取车辆类型 此处需要关联车型和车型配置字，车型符合才开启此功能
	memset(&general_info_rpt,0,sizeof(general_info_rpt));

    general_info_rpt.pkg_total_snum = 1;
	general_info_rpt.pkg_total_snum = Reverse16(general_info_rpt.pkg_total_snum);
	general_info_rpt.pkg_num = 1;
	general_info_rpt.pkg_num = Reverse16(general_info_rpt.pkg_num);
	general_info_rpt.data_group_total_num = 1;
    memcpy(buf, &general_info_rpt, 5);
	len += 5;
	
	general_info_rpt.data_group_info.data_group_snum = 1;
	general_info_rpt.data_group_info.data_block_num = 1;
	memcpy(buf+len,&general_info_rpt.data_group_info,2);
	len += 2;
	
	pInfo->block_id = 0x6;//数据块id=变化上报
    buf[len++] = pInfo->block_id;

    pInfo->bitmap_sig_bit = 0x12; //十进制18
    pInfo->bitmap_sig_bit = Reverse16(pInfo->bitmap_sig_bit);
    memcpy(buf+len, &pInfo->bitmap_sig_bit, 2);
    len += 2;

    //清除pInfo->bitmap_info中的第0-4位的标志位。
    uint8_t bitmap_info[CTRL_CYCLE_BITMAP_INFO_COUNT] = {0};
    //pInfo->bitmap_info = 0;
    //司机门窗位置
    if(ft_inf->cycle_info[FT_CTRL_VCU_WinPsn_Drvr] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->cycle_info[FT_CTRL_VCU_WinPsn_Drvr],FT_INFOCOLLECT_TMOUT*10)))
    {
        bit = 0;
        STBIT(bitmap_info[bit/8], bit%8);
        bit = 1;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len += 2;
    }
    // if(ft_inf->cycle_info[FT_CTRL_VCU_WinPsn_Pass] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->cycle_info[FT_CTRL_VCU_WinPsn_Pass],FT_INFOCOLLECT_TMOUT*10)))
    // {
    //     STBIT(bitmap_info[0], 1);
    //     pInfo->candata_info_len++;
    // }
    STBIT(bitmap_info[2/8], 2%8);
    STBIT(bitmap_info[3/8], 3%8);
    STBIT(bitmap_info[4/8], 4%8);
    pInfo->candata_info_len += 3;

    if(ft_inf->cycle_info[FT_CTRL_VCU_TEMP_VAL] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->cycle_info[FT_CTRL_VCU_TEMP_VAL],FT_INFOCOLLECT_TMOUT*10)))
    {
        bit = 5;
        STBIT(bitmap_info[bit/8], bit%8);
        bit = 6;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len += 2;
    }
    if(ft_inf->cycle_info[FT_CTRL_VBUS_VCU20_V2GSwtFb] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->cycle_info[FT_CTRL_VBUS_VCU20_V2GSwtFb],FT_INFOCOLLECT_TMOUT*10)))
    {
        bit = 7;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len += 5;
    }
    if(ft_inf->cycle_info[FT_CTRL_VBUS_VCU22_N_DischgPower] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->cycle_info[FT_CTRL_VBUS_VCU22_N_DischgPower],FT_INFOCOLLECT_TMOUT*10)))
    {
        bit = 8;
        STBIT(bitmap_info[bit/8], bit%8);
        pInfo->candata_info_len += 2;
    }
    //STBIT(bitmap_info[1], 1);
    STBIT(bitmap_info[9/8], 9%8);
    pInfo->candata_info_len += 1;
    
    if(ft_inf->cycle_info[FT_CTRL_VCU_DCChgByApReplicationSetFb] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->cycle_info[FT_CTRL_VCU_DCChgByApReplicationSetFb],FT_INFOCOLLECT_TMOUT*10)))
    {
        for (bit = 10; bit <= 14; bit++) 
        {
            STBIT(bitmap_info[bit / 8], bit % 8);
        }
        pInfo->candata_info_len += 5;
    }
    STBIT(bitmap_info[15 / 8], 15 % 8);
    pInfo->candata_info_len += 5;

    if(ft_inf->cycle_info[FT_CTRL_VBUS_VCU21_V2GAppointmentSwtFb] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->cycle_info[FT_CTRL_VBUS_VCU21_V2GAppointmentSwtFb],FT_INFOCOLLECT_TMOUT*10)))
    {
        bit = 17;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len += 1;
    }
    #if 0
    if(ft_inf->cycle_info[FT_CTRL_BW1_WLM_LR_ST_POSITION] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->cycle_info[FT_CTRL_BW1_WLM_LR_ST_POSITION],FT_INFOCOLLECT_TMOUT*10)))
    {
        bit = 18;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len += 1;
    }

    if(ft_inf->cycle_info[FT_CTRL_BW1_WLM_RR_ST_POSITION] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->cycle_info[FT_CTRL_BW1_WLM_RR_ST_POSITION],FT_INFOCOLLECT_TMOUT*10)))
    {
        bit = 19;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len += 1;
    }

    if(ft_inf->cycle_info[FT_CTRL_BD1_RM_ST_POSITION] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->cycle_info[FT_CTRL_BD1_RM_ST_POSITION],FT_INFOCOLLECT_TMOUT*10)))
    {
        bit = 20;
        STBIT(bitmap_info[bit / 8], bit % 8);
        pInfo->candata_info_len += 1;
    }
    #endif
    buf[len++] = bitmap_info[0];    //位图0x38 实际0x1C
    buf[len++] = bitmap_info[1];
    buf[len++] = bitmap_info[2];

    pInfo->candata_info_len = Reverse16(pInfo->candata_info_len); //can数据信息长度
    memcpy(buf+len, &pInfo->candata_info_len, 2);
    len += 2; 
    bit = 0;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {
        buf[len++] = dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_VCU_WinPsn_Drvr]);
        buf[len++] =  dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_VCU_WinPsn_Pass]);
    }
    FT_LCCTRLNEW_ST *re_cmd_heart = ft_lcctrl_get_ctrlcmd(FT_CTRL_OPEN_BATTERY_HEAT);
    if (re_cmd_heart != NULL)
    {
        buf[len++] = re_cmd_heart->ctrl_parameter.ordertime[1]; //分钟
        buf[len++] = re_cmd_heart->ctrl_parameter.ordertime[0];//小时
        buf[len++] = re_cmd_heart->ctrl_parameter.orderheat_reset;
    }else
    {
        buf[len++] = 0x3F; 
        buf[len++] = 0x1F;
        buf[len++] = 0x00;
    }

    bit = 5;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {
        buf[len++] = ftinf->cycle_info[FT_CTRL_VCU_TEMP_VAL] ? (dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_VCU_TEMP_VAL]) +40) : 0xff;
        buf[len++] = ftinf->cycle_info[FT_CTRL_VCU_TEMP_INVAL] ? (dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_VCU_TEMP_INVAL]) +40) : 0xff;
    }
    bit = 7;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {
        buf[len++] = dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_VBUS_VCU20_V2GSwtFb]);
        buf[len++] = dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_VBUS_VCU20_V2GByApntmntMinuteStart]);
        buf[len++] = dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_VBUS_VCU20_V2GDischargeCut_offSOC]);
        buf[len++] = dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_VBUS_VCU20_V2GExpectedSOCForVehicleUse]);
        buf[len++] = dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_VBUS_VCU20_V2GByApntmntHourStart]);
    }
    //对外放电功率 word
    bit = 8;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {
        uint32_t tmp;
        tmp = dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_VBUS_VCU22_N_DischgPower]) * 10;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
    }
    //动力电池预约加热功能设置状态反馈 --待定
    buf[len++] = re_cmd_heart ? 0x02: 0x01;


    bit = 10;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {
        buf[len++] = dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_VCU_DCChgByApReplicationSetFb]);
        buf[len++] = dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_VCU_DCChgByApHourStartFb]);
        buf[len++] = dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_VCU_DCChgByApMinuteStartFb]);
        buf[len++] = dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_VCU_LDCChgByApHourEndFb]);
        buf[len++] = dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_VCU_DCChgByApMinuteEndFb]);
    }
    //预约直流充电设置--待定
    FT_LCCTRLNEW_ST *re_cmd_charg = ft_lcctrl_get_ctrlcmd(FT_CTRL_OPEN_SCHEDULED_CHARGING);
    if (re_cmd_charg != NULL)
    {
        buf[len++] = re_cmd_charg->ctrl_parameter.orderheat_reset;
        buf[len++] = re_cmd_charg->ctrl_parameter.ordertime[0];//小时
        buf[len++] = re_cmd_charg->ctrl_parameter.ordertime[1]; //分钟
        buf[len++] = re_cmd_charg->ctrl_parameter.endtime[0]; //小时
        buf[len++] = re_cmd_charg->ctrl_parameter.endtime[1]; //分钟
    }else
    {
        buf[len++] = 0x00;
        buf[len++] = 0x1F;
        buf[len++] = 0x3F; 
        buf[len++] = 0x1F;
        buf[len++] = 0x3F;
    }
    bit = 17;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {
        buf[len++] = ftinf->cycle_info[FT_CTRL_VBUS_VCU21_V2GAppointmentSwtFb] ? (dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_VBUS_VCU21_V2GAppointmentSwtFb]) +40) : 0xff;
    }
    #if 0
    bit = 18;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {
        buf[len++] = ftinf->cycle_info[FT_CTRL_BW1_WLM_LR_ST_POSITION] ? (dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_BW1_WLM_LR_ST_POSITION])) : 0xff;
    }
    bit = 19;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {
        buf[len++] = ftinf->cycle_info[FT_CTRL_BW1_WLM_RR_ST_POSITION] ? (dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_BW1_WLM_RR_ST_POSITION])) : 0xff;
    }
    bit = 20;
    if (ISBITSET(bitmap_info[bit / 8], bit % 8))
    {
        buf[len++] = ftinf->cycle_info[FT_CTRL_BD1_RM_ST_POSITION] ? (dbc_get_signal_curr_value(ftinf->cycle_info[FT_CTRL_BD1_RM_ST_POSITION])) : 0xff;
    }
    #endif
    ft_lcctrl_do_send( FT_EXTEND_UP ,(unsigned char*)buf , len, FT_CANDATA_REPORT_MSGID , FT_EXTEND_UP_COMMAND );
    return 0;
}

/* Convert dddmm.mmmm(double) To ddd.dd+(double)*/
uint32_t ft_data_gpsconv(double dddmm)
{
    int deg;
    double min;

    deg = dddmm / 100.0;
    min = dddmm - deg * 100;

    return (uint32_t)((deg + min / 60 + 0.5E-6) * 1000000);
}

//单次远控周期上报 5s
void ft_data_ctrl_onecycle_report(void)
{
    ft_data_ctrl_cycle_report(ft_inf);
    return;
}

static uint32_t ft_data_save_gps(ft_info_t *ftinf, uint8_t *buf)
{
    uint32_t len = 0;
    GPS_DATA gpsdata;

    static uint32_t  longitudeBak = 0;
    static uint32_t  latitudeBak  = 0;

    /* data type : location data */
    buf[len++] = FT_DATA_LOCATION;

    /* status bits */
    /* bit-0: 0-A,1-V */
    /* bit-1: 0-N,1-S */
    /* bit-2: 0-E,1-W */

    gps_get_snap(&gpsdata);
    longitudeBak = ft_data_gpsconv(gpsdata.longitude);
    latitudeBak  = ft_data_gpsconv(gpsdata.latitude);
    
    if (gps_get_fix_status() == 2)
    {
        //gps_get_snap(&gpsdata);
        //longitudeBak = ft_data_gpsconv(gpsdata.longitude);
        //latitudeBak  = ft_data_gpsconv(gpsdata.latitude);
        buf[len++]   = (gpsdata.is_north ? 0 : 0x02) | (gpsdata.is_east ? 0 : 0x04);
    }
    else
    {
        double gps_longitudeBak = 0;
        double gps_latitudeBak = 0;
        param_get_by_id_double(PARA_CFG_ID_LASTCHG_LAT,&gps_latitudeBak);
        param_get_by_id_double(PARA_CFG_ID_LASTCHG_LON,&gps_longitudeBak);
        longitudeBak = ft_data_gpsconv(gps_longitudeBak);
        latitudeBak  = ft_data_gpsconv(gps_latitudeBak);
        buf[len++] = 0x01;
    }

    if (get_gb_report_version() == GB_VERSION_2025)
    {
        buf[len++] = 0x1;//坐标系
    }

    /* longitude */
    buf[len++] = longitudeBak >> 24;
    buf[len++] = longitudeBak >> 16;
    buf[len++] = longitudeBak >> 8;
    buf[len++] = longitudeBak;
    /* latitude */
    buf[len++] = latitudeBak >> 24;
    buf[len++] = latitudeBak >> 16;
    buf[len++] = latitudeBak >> 8;
    buf[len++] = latitudeBak;

    return len;
}
#if 0
//高频周期上报 1s
uint32_t ft_hfdata_ctrl_cycle_report(ft_info_t *ftinf)
{
    uint32_t len = 0, tmp;
    uint8_t buf[128]={0};
    candata_change_report_t general_info_rpt;
	candata_block_info_t * pInfo = &general_info_rpt.data_group_info.data_block_info;
	if (get_car_type() < 0)
    {
        return -1;
    }
	memset(&general_info_rpt,0,sizeof(general_info_rpt));
    general_info_rpt.pkg_total_snum = 1;
	general_info_rpt.pkg_total_snum = Reverse16(general_info_rpt.pkg_total_snum);
	general_info_rpt.pkg_num = 1;
	general_info_rpt.pkg_num = Reverse16(general_info_rpt.pkg_num);
	general_info_rpt.data_group_total_num = 1;
    memcpy(buf, &general_info_rpt, 5);
	len += 5;
	general_info_rpt.data_group_info.data_group_snum = 1;
	general_info_rpt.data_group_info.data_block_num = 1;
	memcpy(buf+len,&general_info_rpt.data_group_info,2);
	len += 2;
	pInfo->block_id = 0x3;//数据块id=高频1s周期上报
    buf[len++] = pInfo->block_id;
    pInfo->bitmap_sig_bit = 0x22;   //高频位图有效位(表示位图的长度) 34(0x22)
    pInfo->bitmap_sig_bit = Reverse16(pInfo->bitmap_sig_bit);
    memcpy(buf+len, &pInfo->bitmap_sig_bit, 2);
    len += 2;
    CLBIT(pInfo->bitmap_info, 0);
    CLBIT(pInfo->bitmap_info, 1);
    CLBIT(pInfo->bitmap_info, 2); //制动踏板状态
    CLBIT(pInfo->bitmap_info, 3);
    CLBIT(pInfo->bitmap_info, 4);
    CLBIT(pInfo->bitmap_info, 5); //车辆状态 GB beg
    CLBIT(pInfo->bitmap_info, 6); //充电状态
    CLBIT(pInfo->bitmap_info, 7); //运行模式
    uint8_t  pbitmap_info1 = 0, pbitmap_info2 = 0, pbitmap_info3 = 0, pbitmap_info4 = 0;       //位图信息
    CLBIT(pbitmap_info1, 0);
    CLBIT(pbitmap_info1, 1);
    CLBIT(pbitmap_info1, 2);
    CLBIT(pbitmap_info1, 3);
    CLBIT(pbitmap_info1, 4);
    CLBIT(pbitmap_info1, 5); //绝缘电阻 GB end
    CLBIT(pbitmap_info1, 6); //定位状态
    CLBIT(pbitmap_info1, 7); //经度
    CLBIT(pbitmap_info2, 0); //纬度
    CLBIT(pbitmap_info2, 1); //方向 -定位
    CLBIT(pbitmap_info2, 2); //启动电瓶电压
    CLBIT(pbitmap_info2, 3); //主驾安全带未系信号
    CLBIT(pbitmap_info2, 4); //百公里电耗/巡航状态/剩余可行驶里程
    CLBIT(pbitmap_info2, 5); //充电线连接状态
    CLBIT(pbitmap_info2, 6); //动力电池系统最大可用容量
    CLBIT(pbitmap_info2, 7); //巡航目标车速
    /*pbitmap_info3*/
    CLBIT(pbitmap_info3, 0); //制冷请求/制热请求
    CLBIT(pbitmap_info3, 1); //电池累积充电电量
    CLBIT(pbitmap_info3, 2); //电池累积放电电量
    CLBIT(pbitmap_info3, 3); //瞬时电耗
    CLBIT(pbitmap_info3, 4); //动力电池健康状态（SOH）/已充电能量(单次)
    CLBIT(pbitmap_info3, 5); //高低压互锁故障
    CLBIT(pbitmap_info3, 6); //DC/DC过温故障二级
    CLBIT(pbitmap_info3, 7); //DCDC故障等级

    /*pbitmap_info4*/
    CLBIT(pbitmap_info4, 0); //驱动电机过温故障_3级
    CLBIT(pbitmap_info4, 1); //SOC过高报警/SOC跳变报警..绝缘故障二级

    //制动踏板状态
    if(ft_inf->vehi.info[FT_VINF_BRKPAD] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_BRKPAD],FT_INFOCOLLECT_TMOUT*10)))
    {
        STBIT(pInfo->bitmap_info, 2);
        pInfo->candata_info_len++;
    }
    if(ft_inf->vehi.info[FT_VINF_STATE] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_STATE],FT_INFOCOLLECT_TMOUT*10)))
    {
        STBIT(pInfo->bitmap_info, 5);
        pInfo->candata_info_len++;
    }

    if(ft_inf->vehi.info[FT_VINF_CHARGE] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_CHARGE],FT_INFOCOLLECT_TMOUT*10)))
    {
        STBIT(pInfo->bitmap_info, 6);
        pInfo->candata_info_len++;
    }

    if(ft_inf->vehi.info[FT_VINF_VEHIMODE] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_VEHIMODE],FT_INFOCOLLECT_TMOUT*10)))
    {
        STBIT(pInfo->bitmap_info, 7);
        pInfo->candata_info_len++;
    }
    if (ft_inf->vehi.info[FT_VINF_ODO])
    {
        STBIT(pbitmap_info1, 0);
        pInfo->candata_info_len += 4;
    }

    if(ft_inf->vehi.info[FT_VINF_VOLTAGE] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_VOLTAGE],FT_INFOCOLLECT_TMOUT*10)))
    {
        STBIT(pbitmap_info1, 1);
        pInfo->candata_info_len += 2;
    }

    if(ft_inf->vehi.info[FT_VINF_CURRENT] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_CURRENT],FT_INFOCOLLECT_TMOUT*10)))
    {
        STBIT(pbitmap_info1, 2);
        pInfo->candata_info_len += 2;
    }

    if(ft_inf->vehi.info[FT_VINF_SOC] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_SOC],FT_INFOCOLLECT_TMOUT*10)))
    {
        STBIT(pbitmap_info1, 3);
        pInfo->candata_info_len++;
    }

    if(ft_inf->vehi.info[FT_VINF_DCDC] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_DCDC],FT_INFOCOLLECT_TMOUT*10)))
    {
        STBIT(pbitmap_info1, 4);
        pInfo->candata_info_len++;
    }

    if(ft_inf->vehi.info[FT_VINF_CURRENT] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_CURRENT],FT_INFOCOLLECT_TMOUT*10)))
    {
        STBIT(pbitmap_info1, 5);
        pInfo->candata_info_len += 2;
    }

    //定位信息/方向
    STBIT(pbitmap_info1, 6);
    STBIT(pbitmap_info1, 7);
    STBIT(pbitmap_info2, 0);
    STBIT(pbitmap_info2, 1);
    pInfo->candata_info_len += 11;

    //启动电瓶电压mv
    STBIT(pbitmap_info2, 2);
    pInfo->candata_info_len += 2;

    if(ft_inf->vehi.info[FT_VINF_SEATBELT] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_SEATBELT],FT_INFOCOLLECT_TMOUT*10)))
    {
        STBIT(pbitmap_info2, 3);
        pInfo->candata_info_len++;
    }

    if((ft_inf->aebs_dwarn[FT_DATA_ENERGY_PER_100KM] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_ENERGY_PER_100KM],FT_INFOCOLLECT_TMOUT*10))) || \
        (ft_inf->aebs_dwarn[FT_DATA_VBUS_VCU_ST_CRUISE] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_VBUS_VCU_ST_CRUISE],FT_INFOCOLLECT_TMOUT*10)))|| \
        (ft_inf->aebs_dwarn[FT_DATA_REMAIN_RUN_MILA] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_REMAIN_RUN_MILA],FT_INFOCOLLECT_TMOUT*10))))
    {
        STBIT(pbitmap_info2, 4);
        pInfo->candata_info_len += 9;
    }

    if(ft_inf->aebs_dwarn[FT_DATA_VBUS_VCU_ST_CHARGERLINE] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_VBUS_VCU_ST_CHARGERLINE],FT_INFOCOLLECT_TMOUT*10)))
    {
        STBIT(pbitmap_info2, 5);
        pInfo->candata_info_len++;
    }

    if(ft_inf->aebs_dwarn[FT_DATA_PB_MAX_AVAIL_ENERGY] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_PB_MAX_AVAIL_ENERGY],FT_INFOCOLLECT_TMOUT*10))) //周期1s
    {
        STBIT(pbitmap_info2, 6);
         pInfo->candata_info_len += 2;
    }

    if(ft_inf->aebs_dwarn[FT_DATA_VBUS_VCU_CRUISESPEED] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_VBUS_VCU_CRUISESPEED],FT_INFOCOLLECT_TMOUT*10)))
    {
        STBIT(pbitmap_info2, 7);
        pInfo->candata_info_len++;
    }

    if((ft_inf->vehi.info[FT_VINF_ECC_COMP_REQ] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_ECC_COMP_REQ],FT_INFOCOLLECT_TMOUT*10))) || \
        (ft_inf->vehi.info[FT_VINF_VECC_WPTC_REQ] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_VECC_WPTC_REQ],FT_INFOCOLLECT_TMOUT*10))) )
    {
        STBIT(pbitmap_info3, 0);
        pInfo->candata_info_len += 2;
    }

    if(ft_inf->vehi.info[FT_VINF_BMS_TOTAL_CHG_PWR] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_BMS_TOTAL_CHG_PWR],FT_INFOCOLLECT_TMOUT*10 )))//周期5s
    {
        STBIT(pbitmap_info3, 1);
        pInfo->candata_info_len += 4;
    }

    if(ft_inf->vehi.info[FT_VINF_BMS_TOTAL_DISCHG_PWR] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_BMS_TOTAL_DISCHG_PWR],FT_INFOCOLLECT_TMOUT*10)))//周期5s
    {
        STBIT(pbitmap_info3, 2);
        pInfo->candata_info_len += 4;
    }

    if(ft_inf->vehi.info[FT_VINF_VCU_INSTANT_CONSUMED_POWER] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_VCU_INSTANT_CONSUMED_POWER],FT_INFOCOLLECT_TMOUT*10)))
    {
        STBIT(pbitmap_info3, 3);
        pInfo->candata_info_len += 2;
    }

    if((ft_inf->aebs_dwarn[FT_DATA_PWR_BAT_HEALTH_STATE] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_PWR_BAT_HEALTH_STATE],FT_INFOCOLLECT_TMOUT*10))) || \
    (ft_inf->aebs_dwarn[FT_DATA_BMS_SINGLE_CHE_PWD] && (!ft_infocollect_get_dbc_data_tm_diff(ft_inf->aebs_dwarn[FT_DATA_BMS_SINGLE_CHE_PWD],FT_INFOCOLLECT_TMOUT*10))) ) //周期1s
    {
        STBIT(pbitmap_info3, 4);
        pInfo->candata_info_len += 3;
    }

    STBIT(pbitmap_info3, 5);
    STBIT(pbitmap_info3, 6);
    STBIT(pbitmap_info3, 7);
    STBIT(pbitmap_info4, 0);
    STBIT(pbitmap_info4, 1);
    pInfo->candata_info_len += 17;

    buf[len++] = pInfo->bitmap_info;    //位图第一位 协议要求位图采用小端
    buf[len++] = pbitmap_info1;         //位图第二位
    buf[len++] = pbitmap_info2;         //位图第三位
    buf[len++] = pbitmap_info3;         //位图第四位
    buf[len++] = pbitmap_info4;         //位图第五位

    pInfo->candata_info_len = Reverse16(pInfo->candata_info_len); //can数据信息长度
    memcpy(buf+len, &pInfo->candata_info_len, 2);
    len += 2;  

    /* break pad value */
    if (ISBITSET(pInfo->bitmap_info, 2))
    {
     //   buf[len++] = (int8_t)(((int)(dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_BRKPAD])))); 
        tmp = ftinf->vehi.info[FT_VINF_BRKPAD] ? (dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_BRKPAD]) ? 0x01:0x00 ): 0xff;
        buf[len++] = tmp;
    }
    

    /* vehicle state */
    if (ISBITSET(pInfo->bitmap_info, 5))
    {
        tmp = dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_STATE]);
        buf[len++] = ftinf->vehi.state_tbl[tmp] ? ftinf->vehi.state_tbl[tmp] : 0xff;
    }

    /* charge state */
    if (ISBITSET(pInfo->bitmap_info, 6))
    {
        tmp = dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_CHARGE]);
        buf[len++] = ftinf->vehi.charge_tbl[tmp] ? ftinf->vehi.charge_tbl[tmp] : 0xff;
    }

    /* vehicle type */
    if (ISBITSET(pInfo->bitmap_info, 7))
    {
        tmp = dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_VEHIMODE]);
        buf[len++] = ftinf->vehi.mode_tbl[tmp] ? ftinf->vehi.mode_tbl[tmp] : 0xff;
    }

    if (ISBITSET(pbitmap_info1, 0))
    {
        /* odograph, scale 0.1km */
        len += ft_odo_data_save(buf + len);
    }

    /* total voltage, scale 0.1V */
    if (ISBITSET(pbitmap_info1, 1))
    {
        tmp = ftinf->vehi.info[FT_VINF_VOLTAGE] ?
            dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_VOLTAGE]) * 10 : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
    }

    /* total voltage, scale 0.1V, offset -1000A */
    if (ISBITSET(pbitmap_info1, 2))
    {
        tmp = ftinf->vehi.info[FT_VINF_CURRENT] ?
            dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_CURRENT]) * 10 + 10000 : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
    }

    /* total SOC */
    if (ISBITSET(pbitmap_info1, 3))
    {
        tmp = ftinf->vehi.info[FT_VINF_SOC] ?
            dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_SOC]) : 0xff;
        buf[len++] = tmp;
    }

    /* DCDC state */
    if (ISBITSET(pbitmap_info1, 4))
    {
        tmp = dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_DCDC]);
        buf[len++] = ftinf->vehi.dcdc_tbl[tmp] ? ftinf->vehi.dcdc_tbl[tmp] : 0xff;
    }

    /* insulation resistance, scale 1k */
    if (ISBITSET(pbitmap_info1, 5))
    {
        tmp = ftinf->vehi.info[FT_VINF_INSULAT] ?
            MIN(dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_INSULAT]), 60000) : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
    }
    //定位信息
    len += ft_data_save_gps(ftinf, (uint8_t*)(buf + len));//05
    //方向
    uint16_t dir = 0;
    GPS_DATA gpsdata;
    gps_get_snap(&gpsdata);
    if (gps_get_fix_status() == 2)
    {
        dir = (uint16_t)((gpsdata.direction)*10);
    }
    buf[len++] = dir >> 8;
    buf[len++] = dir;

    //启动电瓶电压mv
    unsigned short power_voltage = 0;
    unsigned int length;
    length = sizeof(power_voltage);
    st_get(ST_ITEM_POW_VOLTAGE,(unsigned char*)&power_voltage,&length);
    buf[len++] = power_voltage >> 8;
    buf[len++] = power_voltage;

    //安全带状态
    if (ISBITSET(pbitmap_info2, 3))
    {
        tmp = ft_inf->vehi.info[FT_VINF_SEATBELT] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SEATBELT]) : 0xff;
        buf[len++] = tmp;
    }
    /* bit20*/
    //百公里电耗/巡航状态/剩余可行驶里程
    if (ISBITSET(pbitmap_info2, 4))
    {
        tmp = ft_inf->aebs_dwarn[FT_DATA_ENERGY_PER_100KM] ? (dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_ENERGY_PER_100KM]) * 10) : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
        
        tmp = ft_inf->aebs_dwarn[FT_DATA_VBUS_VCU_ST_CRUISE] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_VBUS_VCU_ST_CRUISE]) : 0xff;
        buf[len++] = tmp;
        
        tmp = ft_inf->aebs_dwarn[FT_DATA_REMAIN_RUN_MILA] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_REMAIN_RUN_MILA]) : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
    }

    /* bit21*/
    //充电线连接状态
    if (ISBITSET(pbitmap_info2, 5))
    {
        tmp = ft_inf->aebs_dwarn[FT_DATA_VBUS_VCU_ST_CHARGERLINE] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_VBUS_VCU_ST_CHARGERLINE]) : 0xff;
        buf[len++] = tmp;
    }

    //动力电池系统最大可用能量
    if (ISBITSET(pbitmap_info2, 6))
    {
        tmp = ft_inf->aebs_dwarn[FT_DATA_PB_MAX_AVAIL_ENERGY] ? (dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_PB_MAX_AVAIL_ENERGY]) * 100): 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
    }
    //巡航目标车速
    if (ISBITSET(pbitmap_info2, 7))
    {
        tmp = ft_inf->aebs_dwarn[FT_DATA_VBUS_VCU_CRUISESPEED] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_VBUS_VCU_CRUISESPEED]) : 0xff;
        buf[len++] = tmp;
    }

     /* bit24*/
    //制冷请求/制热请求
    if (ISBITSET(pbitmap_info3, 0))
    {
        tmp = ft_inf->vehi.info[FT_VINF_ECC_COMP_REQ] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ECC_COMP_REQ]) : 0xff;
        buf[len++] = tmp;
        tmp = ft_inf->vehi.info[FT_VINF_VECC_WPTC_REQ] ? dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_VECC_WPTC_REQ]) : 0xff;
        buf[len++] = tmp;
    }

    //电池累积充电电量
    if (ISBITSET(pbitmap_info3, 1))
    {
        tmp = ft_inf->vehi.info[FT_VINF_BMS_TOTAL_CHG_PWR] ? (dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BMS_TOTAL_CHG_PWR]) /10) : 0xffffff;
        buf[len++] = tmp >> 24;
        buf[len++] = tmp >> 16;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
    }
    //电池累积放电电量
    if (ISBITSET(pbitmap_info3, 2))
    {
        tmp = ft_inf->vehi.info[FT_VINF_BMS_TOTAL_DISCHG_PWR] ? (dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BMS_TOTAL_DISCHG_PWR]) /10) : 0xfffff;
        buf[len++] = tmp >> 24;
        buf[len++] = tmp >> 16;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
    }
    //瞬时电耗
    if (ISBITSET(pbitmap_info3, 3))
    {
        tmp = ft_inf->vehi.info[FT_VINF_VCU_INSTANT_CONSUMED_POWER] ? (dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_VCU_INSTANT_CONSUMED_POWER]) *10 + 3000) : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
    }
    //bit28
    //动力电池健康状态/已充电能量(单次)
    if (ISBITSET(pbitmap_info3, 4))
    {
        tmp = ft_inf->aebs_dwarn[FT_DATA_PWR_BAT_HEALTH_STATE] ? dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_PWR_BAT_HEALTH_STATE]) : 0xff;
        buf[len++] = tmp;

        tmp = ft_inf->aebs_dwarn[FT_DATA_BMS_SINGLE_CHE_PWD] ? (dbc_get_signal_curr_value(ft_inf->aebs_dwarn[FT_DATA_BMS_SINGLE_CHE_PWD]) *10) : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
    }

    //故障类
    //高压互锁状态报警1_WG7310
    tmp =ft_inf->warn[3][FT_WINF_HIGHVLTLOCK] ? dbc_get_signal_curr_value(ft_inf->warn[3][FT_WINF_HIGHVLTLOCK]) : 0xff;	
    buf[len++] = tmp;

    //DC温度报警_WG700C
    tmp =ft_inf->warn[0][FT_WINF_DCDCTEMP] ? dbc_get_signal_curr_value(ft_inf->warn[0][FT_WINF_DCDCTEMP]) : 0xff;	
    buf[len++] = tmp;

    //DC-DC状态报警_WG710E
    tmp =ft_inf->warn[1][FT_WINF_DCDCSTATUS] ? dbc_get_signal_curr_value(ft_inf->warn[1][FT_WINF_DCDCSTATUS]) : 0xff;	
    buf[len++] = tmp;

    //驱动电机温度报警_WG7111
    tmp =ft_inf->warn[1][FT_WINF_MOTORTMEP] ? dbc_get_signal_curr_value(ft_inf->warn[1][FT_WINF_MOTORTMEP]) : 0xff;	
    buf[len++] = tmp;

    //bit33
    //SOC过高报警_WG7007
    tmp =ft_inf->warn[0][FT_WINF_SOCHIGH] ? dbc_get_signal_curr_value(ft_inf->warn[0][FT_WINF_SOCHIGH]) : 0xff;	
    buf[len++] = tmp;

    //SOC跳变报警_WG7008
    tmp =ft_inf->warn[0][FT_WINF_SOCJUMP] ? dbc_get_signal_curr_value(ft_inf->warn[0][FT_WINF_SOCJUMP]) : 0xff;	
    buf[len++] = tmp;

    //可充电储能系统不匹配报警_WG7109
    tmp =ft_inf->warn[1][FT_WINF_BATTMISMATCH] ? dbc_get_signal_curr_value(ft_inf->warn[1][FT_WINF_BATTMISMATCH]) : 0xff;	
    buf[len++] = tmp;

    //车载储能装置类型过充_WG7012
    tmp =ft_inf->warn[0][FT_WINF_BATTOVERCHARGE] ? dbc_get_signal_curr_value(ft_inf->warn[0][FT_WINF_BATTOVERCHARGE]) : 0xff;	
    buf[len++] = tmp;

    //单体电池过压报警_WG7205
    tmp =ft_inf->warn[2][FT_WINF_BATTSIGOVERVLT] ? dbc_get_signal_curr_value(ft_inf->warn[2][FT_WINF_BATTSIGOVERVLT]) : 0xff;	
    buf[len++] = tmp;

    //单体电池欠压报警_WG7206
    tmp =ft_inf->warn[2][FT_WINF_BATTSIGUNDERVLT] ? dbc_get_signal_curr_value(ft_inf->warn[2][FT_WINF_BATTSIGUNDERVLT]) : 0xff;	
    buf[len++] = tmp;

    //电池单体一致性差报警_WG710A
    tmp =ft_inf->warn[1][FT_WINF_BATTSIGDIFF] ? dbc_get_signal_curr_value(ft_inf->warn[1][FT_WINF_BATTSIGDIFF]) : 0xff;	
    buf[len++] = tmp;

    //车载储能装置类型过压报警_WG7202
    tmp =ft_inf->warn[2][FT_WINF_BATTOVERVLT] ? dbc_get_signal_curr_value(ft_inf->warn[2][FT_WINF_BATTOVERVLT]) : 0xff;	
    buf[len++] = tmp;

    //车载储能装置类型欠压报警_WG7203
    tmp =ft_inf->warn[2][FT_WINF_BATTUNDERVLT] ? dbc_get_signal_curr_value(ft_inf->warn[2][FT_WINF_BATTUNDERVLT]) : 0xff;	
    buf[len++] = tmp;


    //电池高温报警_WG7201
    tmp =ft_inf->warn[2][FT_WINF_BATTTEMPHIGH] ? dbc_get_signal_curr_value(ft_inf->warn[2][FT_WINF_BATTTEMPHIGH]) : 0xff;	
    buf[len++] = tmp;

    //温度差异报警_WG7200
    tmp =ft_inf->warn[2][FT_WINF_BATTTEMPDIFF] ? dbc_get_signal_curr_value(ft_inf->warn[2][FT_WINF_BATTTEMPDIFF]) : 0xff;	
    buf[len++] = tmp;

    //SOC低报警_WG7004
    tmp =ft_inf->warn[0][FT_WINF_SOCLOW] ? dbc_get_signal_curr_value(ft_inf->warn[0][FT_WINF_SOCLOW]) : 0xff;	
    buf[len++] = tmp;

    //绝缘报警_WG720B
    tmp =ft_inf->warn[2][FT_WINF_INSULATION] ? dbc_get_signal_curr_value(ft_inf->warn[2][FT_WINF_INSULATION]) : 0xff;	
    buf[len++] = tmp;

    ft_hfdata_do_send( FT_EXTEND_UP ,(unsigned char*)buf , len, FT_CANDATA_REPORT_MSGID , FT_EXTEND_UP_COMMAND );
    return 0;
}
#endif
static uint32_t ft_data_fuelcell_data(ft_info_t *ftinf, uint8_t *buf)
{
    unsigned int full_Cartype = 0;
    uint32_t len = 0, tmp = 0;
    static uint32_t fuel_cellcnt = 0,collout_cnt = 0;
    int i;

    full_Cartype = fuelcell_carstype();
    if(full_Cartype)
    {
        buf[len++] = 0x30;

        /* 燃料电池电堆个数 */ //
        fuel_cellcnt = ftinf->fuelcell.info[FT_FCINF_FCU_376_FuelCellStack_SUM] ?
        (dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_376_FuelCellStack_SUM])) : 0xff;
        buf[len++] = fuel_cellcnt;  

        for (i = 0; i < fuel_cellcnt; i++)//[1,2]
        {
            buf[len++] = i+1;//燃料电池电堆序号

            /* 燃料电池电堆电压 */ //B
            if (i == 0) {
                tmp = ftinf->fuelcell.info[FT_FCINF_FCU_378_FCVolt] ?
                ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_378_FCVolt]) == 0xfffffffe) ? \
                    0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_378_FCVolt]) *10) : 0xffff;
            } else {
                tmp = ftinf->fuelcell.info[FT_FCINF_FCU_382_FCVolt] ?
                ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_382_FCVolt]) == 0xfffffffe) ? \
                    0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_382_FCVolt]) *10) : 0xffff;
            }
            buf[len++] = tmp >> 8;
            buf[len++] = tmp;

            /* 燃料电池电堆电流 */ 
            if (i == 0) {
                tmp = ftinf->fuelcell.info[FT_FCINF_FCU_378_FCCurr] ?
                ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_378_FCCurr]) == 0xfffffffe) ? \
                    0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_378_FCCurr]) *10) : 0xffff;
            } else {
                tmp = ftinf->fuelcell.info[FT_FCINF_FCU_382_FCCurr] ?
                ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_382_FCCurr]) == 0xfffffffe) ? \
                    0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_382_FCCurr]) *10) : 0xffff;
            }
            buf[len++] = tmp >> 8;
            buf[len++] = tmp;

            /* 氢气入口压力 */ 
            if (i == 0) {
                tmp = ftinf->fuelcell.info[FT_FCINF_FCU_55A_FCFCStack1_H2InletPre] ?
                ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_55A_FCFCStack1_H2InletPre]) == 0xfffffffe) ? \
                    0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_55A_FCFCStack1_H2InletPre]) *10 +1000) : 0xffff;
            } else {
                tmp = ftinf->fuelcell.info[FT_FCINF_FCU_55B_FCFCStack2_H2InletPre] ?
                ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_55B_FCFCStack2_H2InletPre]) == 0xfffffffe) ? \
                    0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_55B_FCFCStack2_H2InletPre]) *10 +1000) : 0xffff;
            }
            buf[len++] = tmp >> 8;
            buf[len++] = tmp;

            /* 空气入口压力 */ 
            if (i == 0) {
                tmp = ftinf->fuelcell.info[FT_FCINF_FCU_55A_FCFCStack1_AirInletPre] ?
                ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_55A_FCFCStack1_AirInletPre]) == 0xfffffffe) ? \
                    0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_55A_FCFCStack1_AirInletPre]) *10 +1000) : 0xffff;
            } else {
                tmp = ftinf->fuelcell.info[FT_FCINF_FCU_55B_FCFCStack2_AirInletPre] ?
                ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_55B_FCFCStack2_AirInletPre]) == 0xfffffffe) ? \
                    0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_55B_FCFCStack2_AirInletPre]) *10 +1000) : 0xffff;
            }
            buf[len++] = tmp >> 8;
            buf[len++] = tmp;

            /* 空气入口温度 */ 
            if (i == 0) {
                tmp = ftinf->fuelcell.info[FT_FCINF_FCU_55A_FCFCStack1_AirInletTemp] ?
                ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_55A_FCFCStack1_AirInletTemp]) == 0xfffffffe) ? \
                    0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_55A_FCFCStack1_AirInletTemp]) +40) : 0xffff;
            } else {
                tmp = ftinf->fuelcell.info[FT_FCINF_FCU_55B_FCFCStack2_AirInletTemp] ?
                ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_55B_FCFCStack2_AirInletTemp]) == 0xfffffffe) ? \
                    0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_55B_FCFCStack2_AirInletTemp]) +40) : 0xffff;
            }
            buf[len++] = tmp;

            /* 冷却水出水口温度探针总数 */ 
            if (i == 0) {
                collout_cnt = ftinf->fuelcell.info[FT_FCINF_FCU_55A_FCFCStack1_TempProbeNum] ?
                ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_55A_FCFCStack1_TempProbeNum]) == 0xfffffffe) ? \
                    0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_55A_FCFCStack1_TempProbeNum])) : 0xffff;
            } else {
                collout_cnt = ftinf->fuelcell.info[FT_FCINF_FCU_55B_FCFCStack2_TempProbeNum] ?
                ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_55B_FCFCStack2_TempProbeNum]) == 0xfffffffe) ? \
                    0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_55B_FCFCStack2_TempProbeNum])) : 0xffff;
            }
            collout_cnt = 1;
            buf[len++] = collout_cnt >> 8;
            buf[len++] = collout_cnt;

            /* 冷却水出水口温度 */ 
            if (i == 0) {
                tmp = ftinf->fuelcell.info[FT_FCINF_FCU_390_FCOutStack_WaterTemp] ?
                ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_390_FCOutStack_WaterTemp]) == 0xfffffffe) ? \
                    0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_390_FCOutStack_WaterTemp])) : 0xffff;
            } else {
                tmp = ftinf->fuelcell.info[FT_FCINF_FCU_397_FCStack2_OutWaterTemp1] ?
                ((dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_397_FCStack2_OutWaterTemp1]) == 0xfffffffe) ? \
                    0xfffe : dbc_get_signal_curr_value(ftinf->fuelcell.info[FT_FCINF_FCU_397_FCStack2_OutWaterTemp1])) : 0xffff;
            }
            buf[len++] = tmp;
        }
    }
    return len;
}

unsigned int gps_pack_signal_strength_data(unsigned char* buf)
{
    unsigned int len = 0,i=0;
    unsigned char gps_stateusd = 0;
    GPS_DATA gps_snp;
    gps_get_snap(&gps_snp);

    if( !gps_snp.stateUsed ) // if statUsed == 0
        gps_stateusd = ( gps_snp.visisatellitenum < 4 )?(gps_snp.visisatellitenum):(4);
    else
        gps_stateusd = gps_snp.stateUsed;

    buf[len++] = gps_snp.visisatellitenum;

    buf[len++] = gps_stateusd;//( gps_snp.stateUsed == 0)? 4 : gps_snp.stateUsed ;
    for( i=0; i < GNSS_UPLOAD_SATELLITE_NUM_MAX ;i++)
    {
        buf[len++] = gps_snp.slte_list[i].slte_num;
        buf[len++] = gps_snp.slte_list[i].cn_val;
    }
    return len;
}

uint32_t ft_data_gps_signal_strength( uint8_t *buf )
{
    uint32_t buf_len = 0,sig_data_len = 0,len_offset = 0;

    buf[buf_len++] = FT_DATA_GNSS_SIGN_STR;
    len_offset = buf_len;

    buf_len += 2;
    buf[buf_len++] = REAL_TIME_INFO_UPDATE_PRO_VER;//defualt version 8
    sig_data_len = gps_pack_signal_strength_data( buf + buf_len);

    buf[len_offset++] = (sig_data_len & 0xF0) >> 8;
    buf[len_offset++] = sig_data_len & 0x0F;
    buf_len += sig_data_len;

    return buf_len;
}

static uint32_t ft_data_save_all(ft_info_t *ftinf, uint8_t *buf, uint32_t uptime,uint8_t* gb_data,uint32_t* gb_len,uint32_t gb_flag)
{
    uint32_t len = 0,fuel_data = 0;
    RTCTIME time;
    can_get_time(uptime, &time);

    uint8_t *signbuf = NULL;
    signbuf = buf +len;

    buf[len++] = time.year - 2000;
    buf[len++] = time.mon;
    buf[len++] = time.mday;
    buf[len++] = time.hour;
    buf[len++] = time.min;
    buf[len++] = time.sec;

    len += ft_data_save_vehi(ftinf, buf + len);//01

    if (ftinf->vehi.vehi_type == FT_VEHITYPE_ELECT || ftinf->vehi.vehi_type == FT_VEHITYPE_HYBIRD)
    {
        uint8_t  fuelcell;
        uint32_t paralen = sizeof(fuelcell);
        len += ft_data_save_motor(ftinf, buf + len);//02
        if(0 == cfg_get_para(CFG_ITEM_FUELCELL, &fuelcell, &paralen) && fuelcell)
        {
            len += ft_data_save_fuelcell(ftinf, buf + len);//03
            fuel_data = 1;
        }
    }
    if (ftinf->vehi.vehi_type == FT_VEHITYPE_GASFUEL || ftinf->vehi.vehi_type == FT_VEHITYPE_HYBIRD)
    {
        if (get_gb_report_version() != GB_VERSION_2025)
        {
            len += ft_data_save_engin(ftinf, buf + len);//04
        }
    }
    len += ft_data_save_gps(ftinf, buf + len);//05

    if (get_gb_report_version() == GB_VERSION_2025)
    {
        //
    } else {
        if (ftinf->vehi.vehi_type == FT_VEHITYPE_ELECT || ftinf->vehi.vehi_type == FT_VEHITYPE_HYBIRD)
        {
            len += ft_data_save_extr(ftinf, buf + len);//06
        }
    }

    len += ft_data_save_warn(ftinf, buf + len);//06

    if (ftinf->vehi.vehi_type == FT_VEHITYPE_ELECT || ftinf->vehi.vehi_type == FT_VEHITYPE_HYBIRD)
    {
        len += ft_data_save_cell(ftinf, buf + len);//07
        len += ft_data_save_temp(ftinf, buf + len);//08
    }
    
    //custom extension
    if(fuel_data == 1)
    {
        len +=ft_data_fuelcell_data(ftinf, buf + len);//30
    }

    if(gb_flag && gb_data != NULL && gb_len != NULL)
    {
        memcpy(gb_data,buf,len);
        *gb_len = len;
    }

    if (get_gb_report_version() == GB_VERSION_2025)
    {
        len += ft_sign_data_save(buf + len, len, signbuf);
    } else {
        len += ft_gps_st_data_save(buf + len);//0x83
        len += ft_data_gps_signal_strength( buf + len );//0xED
    }

    return len;
}

unsigned char ft_warn_exist = 0;

void ft_data_syn_link(unsigned char* data,unsigned int length,unsigned int req)
{
    gb_zk_data_in(data,length,req);
    gb_0_zk_data_in(data,length,req);
    gb_1_zk_data_in(data,length,req);
}

uint16_t save_index = 0;
static void ft_data_save_realtm(ft_info_t *ftinf, uint32_t uptime)
{
    int i;

    uint8_t link_data[3072];
    uint32_t link_length = 0;

    DAT_LOCK();

    for (i = 0; i < GROUP_SIZE(ftinf); i++)
    {
        ft_pack_t *rpt;
        list_t *node;
        WARNN("ft_data_save_realtm,save_index:%d",save_index);
        save_index++;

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
        rpt->len  = ft_data_save_all(ftinf, rpt->data, uptime,link_data,&link_length,1);
        rpt->seq  = i + 1;
        rpt->list = &ft_realtm_lst;
        rpt->type = FT_RPTTYPE_REALTM;

        //sync data to other links when LEVEL 3 alarm
        if(ft_warn_exist)
        {
            ft_data_syn_link(link_data,link_length,rpt->seq);
        }
        
        list_insert_before(&ft_realtm_lst, node);
    }

    DAT_UNLOCK();
}

static void ft_data_save_error(ft_info_t *ftinf, uint32_t uptime)
{
    int i;
    uint8_t link_data[3072];
    uint32_t link_length = 0;

    ERR_LOCK();

    for (i = 0; i < GROUP_SIZE(ftinf); i++)
    {
        ft_pack_t *rpt = list_entry(ft_errlst_head, ft_pack_t, link);

        rpt->len  = ft_data_save_all(ftinf, rpt->data, uptime,link_data,&link_length,1);
        rpt->seq  = i + 1;

        //protocol_dump(LOG_GB32960,"FT_DATA",rpt->data,rpt->len,1);
        ft_data_syn_link(link_data,link_length,rpt->seq);
        
        ft_errlst_head = ft_errlst_head->next;
    }

    ERR_UNLOCK();
}

static void ft_data_flush_error(void)
{
    list_t tmplst;

    list_init(&tmplst);
    ERR_LOCK();

    if (ft_errlst_head == NULL)
    {
        ERR_UNLOCK();
        return;
    }

    while (list_entry(ft_errlst_head->prev, ft_pack_t, link)->len)
    {
        list_t *node;
        ft_pack_t *rpt, *err;

        DAT_LOCK();

        if ((node = list_get_first(&ft_free_lst)) == NULL)
        {
            log_e(LOG_FOTON, "report buffer is full, discard the oldest one");

            if ((node = list_get_first(&ft_delay_lst)) == NULL &&
                (node = list_get_first(&ft_realtm_lst)) == NULL)
            {
                /* it should not be happened */
                log_e(LOG_FOTON, "BIG ERROR: no buffer to use.");

                while (1);
            }
        }

        DAT_UNLOCK();

        ft_errlst_head = ft_errlst_head->prev;
        err = list_entry(ft_errlst_head, ft_pack_t, link);
        rpt = list_entry(node, ft_pack_t, link);
        memcpy(rpt, err, sizeof(ft_pack_t));
        err->len  = 0;
        rpt->list = &ft_delay_lst;
        rpt->type = FT_RPTTYPE_DELAY;
        list_insert_after(&tmplst, node);
    }

    ERR_UNLOCK();

    if (!list_empty(&tmplst))
    {
        DAT_LOCK();
        /* append error data to delay list */
        tmplst.next->prev = ft_delay_lst.prev;
        ft_delay_lst.prev->next = tmplst.next;
        tmplst.prev->next = &ft_delay_lst;
        ft_delay_lst.prev = tmplst.prev;
        DAT_UNLOCK();
    }
}

void ft_data_flush_sending(void)
{
    list_t *node;

    DAT_LOCK();

    while ((node = list_get_last(&ft_trans_lst)) != NULL)
    {
        ft_pack_t *pack = list_entry(node, ft_pack_t, link);

        list_insert_after(pack->list, &pack->link);
    }

    DAT_UNLOCK();
}

void ft_data_flush_realtm(void)
{
    list_t *node;

    DAT_LOCK();

    while ((node = list_get_first(&ft_realtm_lst)) != NULL)
    {
        ft_pack_t *pack = list_entry(node, ft_pack_t, link);
        pack->list = &ft_delay_lst;
        pack->type = FT_RPTTYPE_DELAY;
        list_insert_before(&ft_delay_lst, &pack->link);
    }

    DAT_UNLOCK();
}

void ft_data_clear_report(void)
{
    int i;

    DAT_LOCK();
    list_init(&ft_realtm_lst);
    list_init(&ft_delay_lst);
    list_init(&ft_trans_lst);
    list_init(&ft_free_lst);

    for (i = 0; i < FT_MAX_REPORT; i++)
    {
        list_insert_before(&ft_free_lst, &ft_datamem[i].link);
    }

    DAT_UNLOCK();
}

void ft_data_clear_error(void)
{
    list_t *node;

    ERR_LOCK();

    if ((node = ft_errlst_head) == NULL)
    {
        ERR_UNLOCK();
        return;
    }

    do
    {
        list_entry(node, ft_pack_t, link)->len = 0;
        node = node->next;
    }
    while (node != ft_errlst_head);

    ERR_UNLOCK();
}

static void ft_data_parse_define(ft_info_t *ftinf, const char *str)
{
    assert(str != NULL);

    /* vehicle type */
    {
        uint32_t vtype;

        if (1 == sscanf(str, "BA_ \"IN_VEHITYPE\" %2x", &vtype) &&
            (vtype == FT_VEHITYPE_ELECT || vtype == FT_VEHITYPE_GASFUEL || FT_VEHITYPE_HYBIRD))
        {
            ftinf->vehi.vehi_type = vtype;
            return;
        }
    }

    /* engine state */
    {
        uint32_t state, index;

        if (2 == sscanf(str, "BA_ \"IN_ENGINESTATE_%2x\" %2x", &index, &state))
        {
            ftinf->engin.state_tbl[index] = state;
            return;
        }
    }

    /* vehicle state */
    {
        uint32_t state, index;

        if (2 == sscanf(str, "BA_ \"IN_VEHISTATE_%2x\" %2x", &index, &state))
        {
            ftinf->vehi.state_tbl[index] = state;
            return;
        }
    }

    /* vehicle mode */
    {
        uint32_t state, index;

        if (2 == sscanf(str, "BA_ \"IN_VEHIMODE_%2x\" %2x", &index, &state))
        {
            ftinf->vehi.mode_tbl[index] = state;
            return;
        }
    }

    /* charge state */
    {
        uint32_t state, index;

        if (2 == sscanf(str, "BA_ \"IN_CHGSTATE_%2x\" %2x", &index, &state))
        {
            ftinf->vehi.charge_tbl[index] = state;
            return;
        }
    }

    /* DC-DC state */
    {
        uint32_t state, index;

        if (2 == sscanf(str, "BA_ \"IN_DCDCSTATE_%2x\" %2x", &index, &state))
        {
            ftinf->vehi.dcdc_tbl[index] = state;
            return;
        }
    }

    /* High voltage DC-DC state */
    {
        uint32_t state, index;

        if (2 == sscanf(str, "BA_ \"IN_HVDCDCSTATE_%2x\" %2x", &index, &state))
        {
            ftinf->fuelcell.hvdcdc[index] = state;
            return;
        }
    }

    /* shift state */
    {
        char shift;
        uint32_t index;

        if (2 == sscanf(str, "BA_ \"IN_SHIFT_%2x\" %c", &index, &shift))
        {
            ftinf->vehi.shift_tbl[index] = shift;
            return;
        }
    }

    /* motor state */
    {
        uint32_t state, index, motor;

        if (3 == sscanf(str, "BA_ \"IN_MOTSTATE%u_%2x\" %2x", &motor, &index, &state) &&
            motor < FT_MAX_MOTOR)
        {
            ftinf->motor[motor].state_tbl[index] = state;
            return;
        }
    }
}

static int ft_data_parse_surfix_T(ft_info_t *ftinf, int sigid, const char *sfx)
{
    uint32_t gbtype, gbindex;

    assert(sigid > 0 && sfx != NULL);

    if (2 != sscanf(sfx, "T%1x%3x", &gbtype, &gbindex))
    {
        return 0;
    }

    switch (gbtype)
    {
        case FT_DATA_CHAREPORT:
            if (gbindex >= FT_MAX_CHAREPORT_INFO)
            {
                log_e(LOG_FOTON, "extrema info over %d! ", gbindex);
                break;
            }

            ftinf->trigger_info[gbindex] = sigid;
            break;
        case FT_DATA_EXTERN:
            if (gbindex >= FT_MAX_EXTERN_INFO)
            {
                log_e(LOG_FOTON, "extrema info over %d! ", gbindex);
                break;
            }
            ftinf->extern_info[gbindex] = sigid;
            break;    
        case FT_DATA_CYCLEEPORT:
            if (gbindex >= FT_MAX_CYCLE_INFO)
            {
                log_e(LOG_FOTON, "extrema info over %d! ", gbindex);
                break;
            }

            ftinf->cycle_info[gbindex] = sigid;     
            break;    
        default:
            log_e(LOG_FOTON, "unkonwn type %s", sfx);
            break;
    }

    return 5;

}

static int ft_data_parse_surfix(ft_info_t *ftinf, int sigid, const char *sfx)
{
    uint32_t gbtype, gbindex;

    assert(sigid > 0 && sfx != NULL);

    if (2 != sscanf(sfx, "G%1x%3x", &gbtype, &gbindex))
    {
        ft_data_parse_surfix_T(ftinf, (int)sigid, (const char *)sfx);
        if (2 == sscanf(sfx, "H%1x%3x", &gbtype, &gbindex))
        {
            return ft_data_parse_internal(ftinf, sigid, sfx);
        }
        
        return 0;
    }
    
    switch (gbtype)
    {
        case FT_DATA_VEHIINFO:
            if (gbindex >= FT_MAX_VEHI_INFO)
            {
                log_e(LOG_FOTON, "vehicle info over %d! ", gbindex);
                break;
            }

            ftinf->vehi.info[gbindex] = sigid;
            break;

        case FT_DATA_MOTORINFO:
            // if ((gbindex >> 8) >= FT_MAX_MOTOR)
            // {
            //     log_e(LOG_FOTON, "motor ID over %d! ", gbindex >> 8);
            //     break;
            // }

            // 0-8表示对应电机，大于8为组合判断信号

            if ((gbindex & 0xff) >= FT_MAX_MOTOR_INFO)
            {
                log_e(LOG_FOTON, "motor info over %d! ", gbindex & 0xff);
                break;
            }

            ftinf->motor[gbindex >> 8].info[gbindex & 0xff] = sigid;

            // log_e(LOG_FOTON, "motor info[] %d %d %d",gbindex >> 8, gbindex & 0xff,sigid);
            if ((gbindex >> 8) > FT_MAX_MOTOR)//组合判断信号
            {
                break;
            }
            
            if ((gbindex >> 8) + 1 > ftinf->motor_cnt)
            {
                ftinf->motor_cnt = (gbindex >> 8) + 1;
            }

            break;
            
        case FT_DATA_FUELCELL:
        {
            if(FT_FCINF_FCU_376_FuelCellStack_SUM == gbindex)
            {
            	unsigned char flag = 0;
            	unsigned int  len = sizeof(flag);
				cfg_get_para(CFG_ITEM_FUELCELL, &flag, &len);
				if(!flag)
				{
					flag = 1;
					cfg_set_para(CFG_ITEM_FUELCELL, &flag, sizeof(flag));
				}
            }

            if(gbindex >= FT_FCINF_TEMPTAB)
            {
                ftinf->fuelcell.temp_cnt++;
                ftinf->fuelcell.temp[gbindex-FT_FCINF_TEMPTAB] = sigid;
            }
            else
            {
                if ((gbindex & 0xff) >= FT_FCINF_MAX)
                {
                    log_e(LOG_FOTON, "fuel cell info over %d! ", gbindex);
                    break;
                }
                ftinf->fuelcell.info[gbindex & 0xff] = sigid;
            }
            break;
        }

        case FT_DATA_ENGINEINFO:
            if (gbindex >= FT_MAX_ENGIN_INFO)
            {
                log_e(LOG_FOTON, "engine info over %d! ", gbindex);
                break;
            }

            ftinf->engin.info[gbindex] = sigid;
            break;

        case FT_DATA_EXTREMA:
            if (gbindex >= FT_MAX_EXTR_INFO)
            {
                log_e(LOG_FOTON, "extrema info over %d! ", gbindex);
                break;
            }

            ftinf->extr[gbindex] = sigid;
            break;

        case FT_DATA_WARNNING:
            if ((gbindex >> 8) >= 4)
            {
                log_e(LOG_FOTON, "warnning level over %d! ", gbindex >> 8);
                break;
            }

            if ((gbindex & 0xff) >= FT_MAX_WARN_INFO)
            {
                log_e(LOG_FOTON, "warnning number over %d! ", gbindex & 0xff);
                break;
            }

            ftinf->warn[gbindex >> 8][gbindex & 0xff] = sigid;
            break;

        case FT_DATA_BATTVOLT:
            if (get_gb_report_version() == GB_VERSION_2025)
            {
                if ((gbindex >> 10) >= 1)
                {
                    log_e(LOG_FOTON, "battery number over %u! ", gbindex >> 10);
                    break;
                }
                if (gbindex >= FT_BATT_MAX)
                {
                    log_e(LOG_FOTON, "battery cells count over %s! ", sfx);
                    break;
                }

                ftinf->batt.info[gbindex] = sigid;
            } else {
                if ((gbindex >> 10) >= 1)
                {
                    log_e(LOG_FOTON, "battery number over %u! ", gbindex >> 10);
                }
                else if ((gbindex & 0x3ff) == 0x3fe)
                {
                    ftinf->batt.voltage = sigid;
                }
                else if ((gbindex & 0x3ff) == 0x3ff)
                {
                    ftinf->batt.current = sigid;
                }
                else if ((gbindex & 0x3ff) >= FT_MAX_PACK_CELL)
                {
                    log_e(LOG_FOTON, "battery cells count over %u! ", gbindex & 0x3ff);
                }
                else if (ftinf->batt.cell[gbindex & 0x3ff] == 0)
                {
                    ftinf->batt.cell[gbindex & 0x3ff] = sigid;
                    ftinf->batt.cell_cnt++;
                    ftinf->adapter[FT_ADAPT_CELLS].def_val++;
                }
            }

            break;

        case FT_DATA_BATTTEMP:
            if (get_gb_report_version() == GB_VERSION_2025)
            {
                if ((gbindex >> 9) >= 1)
                {
                    log_e(LOG_FOTON, "battery number over %d! ", gbindex >> 8);
                    break;
                }
                else if ((gbindex & 0xff) >= FT_MAX_BTTT_TEMP)
                {
                    log_e(LOG_FOTON, "battery temperature count over %s! ", sfx);
                    break;
                }
                else if (ftinf->batt.temp_25[gbindex & 0xff] == 0)
                {
                    ftinf->batt.temp_25[gbindex & 0xff] = sigid;
                }
            } else {

                if ((gbindex >> 8) >= 1)
                {
                    log_e(LOG_FOTON, "battery number over %d! ", gbindex >> 8);
                }
                else if ((gbindex & 0xff) >= FT_MAX_PACK_TEMP_2016)
                {
                    log_e(LOG_FOTON, "battery temperature count over %d! ", gbindex & 0xff);
                }
                else if (ftinf->batt.temp[gbindex & 0xff] == 0)
                {
                    ftinf->batt.temp[gbindex & 0xff] = sigid;
                    ftinf->batt.temp_cnt++;
                    ftinf->adapter[FT_ADAPT_TEMPS].def_val++;
                }
            }

            break;

        case FT_DATA_VIRTUAL:
            log_i(LOG_FOTON, "get virtual channe %s", sfx);
            break;

        case FT_DATA_CUSTOM_WARN:
            {
                char subsys = ((gbindex >> 8) & 0x0C) >> 2;
                char level  = (gbindex >> 8) & 0x03;
                unsigned int idx = gbindex & 0xff;
                
                if (level >= 3)
                {
                    log_e(LOG_FOTON, "custom warning level (%d) invalid!", level);
                    break;
                }

                if (idx >= FT_CUSTOM_MAX_WARN_INFO)
                {
                    log_e(LOG_FOTON, "custom warning number (0x%x) overflow! ", idx);
                    break;
                }

                ftinf->warn_custom[subsys * 3 + level][idx] = sigid;
                //log_o(LOG_FOTON, "subsys %d, lvl %d, idx %d, sigid %d", subsys, level, idx, sigid);
            }
            break;
            
        case FT_DATA_ADAPTATION:
            if (gbindex == FT_TOTAL_CELLS)
            {
                ftinf->adapter[FT_ADAPT_CELLS].sig = sigid;
            }
            else if (gbindex == FT_TOTAL_TEMPS)
            {
                ftinf->adapter[FT_ADAPT_TEMPS].sig = sigid;
            }
            else
            {
                log_e(LOG_FOTON, "get data adaptation %s,unused", sfx);
            }

            break;
			#if 0
		case FT_BIGDATA_DATA_WARNNING:
            if ((gbindex >> 8) >= 4)
            {
                log_e(LOG_FOTON, "bigdata warnning level over %d! ", gbindex >> 8);
                break;
            }
            if ((gbindex & 0xff) >= FT_BIGDATA_MAX_WARN_INFO)
            {
                log_e(LOG_FOTON, "bigdata warnning number over %d! ", gbindex & 0xff);
                break;
            }
            ftinf->bigdata_warn[gbindex >> 8][gbindex & 0xff] = sigid;
            break;
  			#endif
		case FT_BIGDATA_DATA_WARNNING:
			if (gbindex>= FT_BIGDATA_MAX_WARN_INFO)
			{
				log_e(LOG_FOTON, "bigdata warnning number over %d! ", gbindex);
				break;
			}
			ftinf->bigdata_warn[0][gbindex] = sigid;
			break;
        case FT_DATA_AEBS_DWARN:
            if (gbindex >= FT_AEINF_MAX)
            {
                log_e(LOG_FOTON, "aebs dwarn info over %d! ", gbindex);
                break;
            }
            ftinf->aebs_dwarn[gbindex] = sigid;
            break;

        default:
            log_e(LOG_FOTON, "unkonwn type %s", sfx);
            break;
    }

    return 5;
}

uint32_t ft_get_cell_cnt(void)
{
	return ft_inf->batt.cell_cnt;
}

uint32_t ft_get_temp_cnt(void)
{
	return ft_inf->batt.temp_cnt;
}



static void ft_adapt_init(void)
{
    if (!ft_inf)
    {
        return;
    }

    char ver[COM_APP_VER_LEN];
    unsigned int value[FT_ADAPT_MAX];
    unsigned int len = sizeof(value);
    int i, ret;
    RTCTIME *time;
    ret = rds_get(RDS_ADAPTIVE_CFG, (unsigned char *) value, &len, ver);
    // ret = cfg_get_para(FT_RDS_ADAPTIVE_CFG, value, &len);

    if (ret != 0)
    {
        log_o(LOG_FOTON, "get adaptive cfg failed, ret:0x%08x", ret);
        memset(value, 0, sizeof(value));
        ret = rds_update_once(RDS_ADAPTIVE_CFG, (unsigned char *) value, sizeof(value));
        // ret = cfg_set_para(FT_RDS_ADAPTIVE_CFG, value, sizeof(value));
        log_o(LOG_FOTON, "init adaptive cfg, ret:0x%08x", ret);
    }

    for (i = 0; i < FT_ADAPT_MAX; i++)
    {
        if (value[i])
        {
            ft_inf->adapter[i].flg = FT_VALID;
            ft_inf->adapter[i].cur_val = ft_inf->adapter[i].cfg_val 
                = value[i] > ft_inf->adapter[i].def_val ? ft_inf->adapter[i].def_val : value[i];
            ft_inf->adapter[i].tick = tm_get_time();
            tm_get_abstime(&ft_inf->adapter[i].time);
            time = &ft_inf->adapter[i].time;
            log_e(LOG_FOTON, "adapter[%d] from config value=%u", i, value[i]);
            log_e(LOG_FOTON, "uptick=%llu, time:%04d/%02d/%02d %02d:%02d:%02d", ft_inf->adapter[i].tick,
                  time->year, time->mon, time->mday, time->hour, time->min, time->sec);

            if (FT_ADAPT_CELLS == i)
            {
                ft_inf->batt.cell_cnt = 
                    value[i] > ft_inf->adapter[i].def_val ? ft_inf->adapter[i].def_val : value[i];
            }
            else if(FT_ADAPT_TEMPS == i)
            {
                ft_inf->batt.temp_cnt = 
                    value[i] > ft_inf->adapter[i].def_val ? ft_inf->adapter[i].def_val : value[i];
            }
            // else if(FT_ADAPT_BATTSYS == i)
            // {
            //     ft_inf->batt.batt_sys_cnt = value[i];
            // }
            // else if(FT_ADAPT_BATTPACK == i)
            // {
            //     ft_inf->batt.batt_packnum = value[i];
            // }
        }
        else
        {
            ft_inf->adapter[i].flg = FT_INITIAL;
        }
    }
    log_o(LOG_FOTON,"FOTON adapt init cell cnt %d , temp cnt %d",ft_inf->batt.cell_cnt,ft_inf->batt.temp_cnt);
}

static void ft_adapt_value_check(int sigid)
{
	uint32_t temp_val = 0;
	if (!ft_inf)
    {
        return;
    }

    RTCTIME *time;
    int i, ret, is_save = 0;
	if(sigid > 0){
        const dbcsig_t *sig;
        sig = dbc_getsig((int)sigid);
        if(sig){
			temp_val = sig->curr_val;
		}
    }else{
        return;
    }
		
    unsigned int value[FT_ADAPT_MAX];

    for (i = 0; i < FT_ADAPT_MAX; i++)
    {
        if (0 != ft_inf->adapter[i].sig && sigid == ft_inf->adapter[i].sig)
        {
             if (i == FT_ADAPT_CELLS && (temp_val > ft_inf->adapter[i].def_val )
                    && (temp_val & 0x00ff) < ft_inf->adapter[i].def_val )
             {
                 log_o(LOG_FOTON, "cells number adapt %d(%d)!", 
                        temp_val&0x00ff, temp_val);
                 temp_val = temp_val & 0x00ff;
             }
            if (temp_val == 0)
            {
                ft_inf->adapter[i].flg = FT_ERR_CONFUSED;
                log_e(LOG_FOTON, "adapter[%d] ERR_CONFUSED!", i);
            }
            else if (temp_val > ft_inf->adapter[i].def_val)
            {
                ft_inf->adapter[i].flg = FT_ERR_OVERFLOW;
                log_e(LOG_FOTON, "adapter[%d] ERR_OVERFLOW, value=%u!", i, temp_val);
            }
            else
            {
                if (ft_inf->adapter[i].flg == FT_INITIAL)
                {
                    ft_inf->adapter[i].tick = tm_get_time();
                    tm_get_abstime(&ft_inf->adapter[i].time);
                    ft_inf->adapter[i].flg = FT_VALID;
                    time = &ft_inf->adapter[i].time;
                    log_e(LOG_FOTON, "adapter[%d] first adaptation value=%u", i, temp_val);
                    log_e(LOG_FOTON, "uptick=%llu, time:%04d/%02d/%02d %02d:%02d:%02d", ft_inf->adapter[i].tick,
                          time->year, time->mon, time->mday, time->hour, time->min, time->sec);
                    is_save = 1;

                    if (FT_ADAPT_CELLS == i)
                    {
                        ft_inf->batt.cell_cnt = ft_inf->adapter[i].cfg_val = temp_val;
                    }
                    else if(FT_ADAPT_TEMPS == i)
                    {
                        ft_inf->batt.temp_cnt = ft_inf->adapter[i].cfg_val = temp_val;
                    }
                    // else if(FT_ADAPT_BATTSYS == i)
                    // {
                    //     ft_inf->batt.batt_sys_cnt = ft_inf->adapter[i].cfg_val = temp_val;
                    // }
                    // else if(FT_ADAPT_BATTPACK == i)
                    // {
                    //     ft_inf->batt.batt_packnum = ft_inf->adapter[i].cfg_val = temp_val;
                    // }
                }
                else
                {
                    if (temp_val != ft_inf->adapter[i].cur_val)
                    {
                        ft_inf->adapter[i].flg = FT_CHANGED;
                        ft_inf->adapter[i].tick = tm_get_time();
                        tm_get_abstime(&ft_inf->adapter[i].time);
                        ft_inf->adapter[i].chg_cnt++;
                        time = &ft_inf->adapter[i].time;
                        log_e(LOG_FOTON, "adapter[%d] changed value=%u", i, temp_val);
                        log_e(LOG_FOTON, "uptick=%llu, time:%04d/%02d/%02d %02d:%02d:%02d", ft_inf->adapter[i].tick,
                              time->year, time->mon, time->mday, time->hour, time->min, time->sec);
                    }
                }
            }

            ft_inf->adapter[i].cur_val = temp_val;
        }
    }

    if (is_save)
    {
        for (i = 0; i < FT_ADAPT_MAX; i++)
        {
            value[i] = ft_inf->adapter[i].cfg_val;
        }

        ret = rds_update_once(RDS_ADAPTIVE_CFG, (unsigned char *) value, sizeof(value));
        log_e(LOG_FOTON, "save adaptive cfg, ret:0x%08x", ret);
    }
}

static void ft_adapt_timeout_check(void)
{
    int i, ret, is_save = 0;
    uint32_t temp_value;
    RTCTIME *time;
    unsigned int value[FT_ADAPT_MAX];

    for (i = 0; i < FT_ADAPT_MAX; i++)
    {
        if (ft_inf->adapter[i].flg == FT_CHANGED)
        {
            if (tm_get_time() - ft_inf->adapter[i].tick > FT_ADAPT_TIMEOUT)
            {
                temp_value = ft_inf->adapter[i].cur_val;
                ft_inf->adapter[i].tick = tm_get_time();
                tm_get_abstime(&ft_inf->adapter[i].time);
                ft_inf->adapter[i].flg = FT_VALID;
                time = &ft_inf->adapter[i].time;
                log_e(LOG_FOTON, "adapter[%d] take effect value=%u", i, temp_value);
                log_e(LOG_FOTON, "uptick=%llu, time:%04d/%02d/%02d %02d:%02d:%02d", ft_inf->adapter[i].tick,
                      time->year, time->mon, time->mday, time->hour, time->min, time->sec);
                is_save = 1;

                if (FT_ADAPT_CELLS == i)
                {
                    ft_inf->batt.cell_cnt = ft_inf->adapter[i].cfg_val = temp_value;
                }
                else if(FT_ADAPT_TEMPS == i)
                {
                    ft_inf->batt.temp_cnt = ft_inf->adapter[i].cfg_val = temp_value;
                }
                // else if(FT_ADAPT_BATTSYS == i)
                // {
                //     ft_inf->batt.batt_sys_cnt = ft_inf->adapter[i].cfg_val = temp_value;
                // }
                // else if(FT_ADAPT_BATTPACK == i)
                // {
                //     ft_inf->batt.batt_packnum = ft_inf->adapter[i].cfg_val = temp_value;
                // }
            }
        }

    }

    if (is_save)
    {
        for (i = 0; i < FT_ADAPT_MAX; i++)
        {
            value[i] = ft_inf->adapter[i].cfg_val;
        }

        ret = rds_update_once(RDS_ADAPTIVE_CFG, (unsigned char *) value, sizeof(value));
        log_e(LOG_FOTON, "save adaptive cfg, ret:0x%08x", ret);
    }
}

static int shcmd_adaptshow(unsigned argc, const char** argv)
{
    int i;
    RTCTIME *time;
    // dbc_lock();
    if (ft_inf == NULL)
    {
        shellprintf(" dbc file is not loaded\r\n");
    }
    else
    {
        for (i = 0; i < FT_ADAPT_MAX; i++)
        {
            time = &ft_inf->adapter[i].time;
            shellprintf(" adapter[%d]:stat=%02d,rpt_val=%03u,cur_val=%03u,def_val=%03u,cfg_val=%03u,chg=%u\r\n",
                        i, ft_inf->adapter[i].flg, i ? ft_inf->batt.temp_cnt : ft_inf->batt.cell_cnt,
                        ft_inf->adapter[i].cur_val, ft_inf->adapter[i].def_val, ft_inf->adapter[i].cfg_val,
                        ft_inf->adapter[i].chg_cnt);
            shellprintf(" \tuptick=%llu,time:%04d/%02d/%02d %02d:%02d:%02d\r\n",
                        ft_inf->adapter[i].tick,
                        time->year, time->mon, time->mday, time->hour, time->min, time->sec);
        }
    }

    if(ft_inf)
    {
        shellprintf(" ignon_time:%llu\r\n",ignon_time);
        foton_dynainfo_dumpall(ft_inf);
    }

    return 0;
}
DECLARE_SHCMD(adaptshow, "adaptshow", "Usage:adaptshow\n");

#ifdef FUNC_CAR_38
static int ft_data_dbc_cb(uint32_t event, uint32_t arg1, uint32_t arg2)
{
    static ft_info_t *ft_rld = NULL;
    int ret = 0;
    int i;

    switch (event)
    {
        case DBC_EVENT_RELOAD:
            {
                ft_info_t *next;
                
                ft_rld = ft_inf == NULL ? ft_infmem : ft_inf->next;
                next = ft_rld->next;
                memset(ft_rld, 0, sizeof(ft_info_t));
                ft_rld->next = next;
                ft_rld->vehi.vehi_type = FT_VEHITYPE_ELECT;

                log_o(LOG_FOTON, " foton_dynainfo_reset (due to dbc reload)");
                foton_dynainfo_reset();
                break;
            }

        case DBC_EVENT_FINISHED:
            if (ft_rld && arg1 == 0)
            {
                int subsys;
                
				for (i = 0; i < ft_rld->batt.cell_cnt && ft_rld->batt.cell[i]; i++);

				if (i < ft_rld->batt.cell_cnt)
				{
					log_e(LOG_FOTON, "battery cell defined in dbc is not incorrect");
					break;
				}

				for (i = 0; i < ft_rld->batt.temp_cnt && ft_rld->batt.temp[i]; i++);

				if (i < ft_rld->batt.temp_cnt)
				{
					log_e(LOG_FOTON, "temperature defined in dbc is not incorrect");
					break;
				}
				
                ft_inf = ft_rld;
                ft_adapt_init();

                for (i = 0; i < FT_MAX_WARN_INFO; i++)
                {
                    if (ft_inf->warn[2][i] != 0)
                    {
                        #ifdef FUNC_CAR_38_DBC
                        dbc_set_signal_flag(ft_inf->warn[2][i], ft_warnflag);
                        #endif
                    }
                }

                for(subsys = 0; subsys < 4; subsys++)
                {
                    for (i = 0; i < FT_CUSTOM_MAX_WARN_INFO; i++)
                    {
                        if (ft_inf->warn_custom[subsys * 3 + 2][i] != 0)
                        {
                            #ifdef FUNC_CAR_38_DBC
                            dbc_set_signal_flag(ft_inf->warn_custom[subsys * 3 + 2][i], ft_warnflag);
                            #endif
                        }
                    }
                }

                for (i = 0; i < FT_MAX_CHAREPORT_INFO; i++)
                {
                    if (ft_inf->trigger_info[i] != 0)
                    {
                        ////根据给定的信号ID，将指定信号的标志位设置为1
                        #ifdef FUNC_CAR_38_DBC
                        dbc_set_signal_flag(ft_inf->trigger_info[i], ft_triggerflag);
                        #endif
                    }
                }

                #ifdef FUNC_CAR_38_DBC
                ERR_LOCK();

                if (GROUP_SIZE(ft_inf) > 0)
                {
                    ft_errlst_head = &ft_errmem[0].link;
                    list_init(ft_errlst_head);

                    for (i = 1; i < GROUP_SIZE(ft_inf) * 30; i++)
                    {
                        ft_errmem[i].len  = 0;
                        ft_errmem[i].type = FT_RPTTYPE_DELAY;
                        ft_errmem[i].list = &ft_delay_lst;
                        list_insert_before(ft_errlst_head, &ft_errmem[i].link);
                    }
                }
                else
                {
                    ft_errlst_head = NULL;
                }

                ERR_UNLOCK();
                
                /* tag charge signal */
                dbc_set_signal_flag(ft_inf->vehi.info[FT_VINF_CHARGE], FIXED_CHG_BIT_MASK);
                log_o(LOG_FOTON, "[chgsig] set bit for chg signal");
                //ft_data_clear_report();
                #endif 
            }

            ft_rld = NULL;
            break;

        case DBC_EVENT_DEFINE:
            if (ft_rld)
            {
                ft_data_parse_define(ft_rld, (const char *)arg1);
            }

            break;

        case DBC_EVENT_SURFIX:
            if (ft_rld)
            {
                ret = ft_data_parse_surfix(ft_rld, (int)arg1, (const char *)arg2);
                if(ret == 0)
                {
                    ft_data_parse_surfix_T(ft_rld, (int)arg1, (const char *)arg2);
                }
            }

            break;

        case DBC_EVENT_UPDATE:

            if (ft_inf && dbc_test_signal_flag((int)arg1, ft_triggerflag, 0))
            {
                ft_isallow_triggerflag= 1;
            }
            break;

        case DBC_EVENT_CHG:
            {
                if (ft_inf)
                {
                    static uint8_t s_lastChgState, s_sameStateCnt;
                    uint8_t charge = dbc_get_signal_value((int)arg1);
                    
                    /* hysterisis */
                    if(s_lastChgState == charge)
                    {
                        if(s_sameStateCnt < 3){
                            s_sameStateCnt++;
                            //log_o(LOG_FOTON, "[chgsig] inc to %u", s_sameStateCnt);
                        }
                        
                        if(s_sameStateCnt == 2)
                        {
                            if(charge == 0x01)
                    		{
                    			stableChgState = 1; /* charging */
                    		}
                    		else
                    		{
                    			stableChgState = 0; /* not charging */
                    		}
                    		//log_o(LOG_FOTON, "[chgsig] cnf to %u (1:charging 0:not)", stableChgState);
                        }
                    }
                    else
                    {
                        s_lastChgState = charge;
                        s_sameStateCnt = 0;
                        //log_o(LOG_FOTON, "[chgsig] rst to %u", s_sameStateCnt);
                    }
                }
            }
            break;
       
        default:
            break;
    }

    return ret;
}
 #endif
 
uint8_t ft_get_chg_confirmed_state(void)
{
    return stableChgState;
}

void ft_reset_chg_confirmed_state(void)
{
    stableChgState = 0;
}

/*3级报警信息检查*/
static uint8_t ft_warnlev3_trig_check(ft_info_t *ftinf)
{
    int i = 0;
    uint32_t warninfo = 0; //报警信息
    for(i = 0; i < FT_MAX_WARN_INFO ; i++)
    {
        if((0 != ftinf->warn[2][i]) && (dbc_getsig(ftinf->warn[2][i])->curr_val))
		{
		   	warninfo |= 1 << i;
		}
    }

	// ftinf->trigmsg = warninfo;

    // /*满足三级触发条件 满足最高报警等级及报警信息bit置位*/
	// if(ftinf->trigmsg > (1 << GB_WARN_ERRLEVEL))
	// {
	// 	ERROR("glinf->trigmsg: %08x",ftinf->trigmsg);
	// 	return 1;    
	// }
    
    ERROR("warninfo: %08x",warninfo);
    if (warninfo)
    {
        return 1;
    }
    
    return 0;
}

static int L5_cancat;
static void ft_data_periodic(ft_info_t *ftinf, int intv, uint32_t uptime);
static int ft_get_dbc_data_tm_diff(int id);
extern int ft_charge_info_collect_report(ft_stat_t *state);

#define dbc_set_signal_flag dbc_setflag
#define dbc_test_signal_flag dbc_tstflag

static int dbccb_ft_data_dbc_cb(int event, long arg1, long arg2)
{
    static ft_info_t *ft_rld = NULL;
    static int infoCount = 0;
    static int cycleCount = 0;
    int ret = 0;
    int i;

    switch (event)
    {
        case DBC_EVENT_RELOAD:
            {
                ft_info_t *next;
                
                ft_rld = ft_inf == NULL ? ft_infmem : ft_inf->next;
                next = ft_rld->next;
                memset(ft_rld, 0, sizeof(ft_info_t));
                ft_rld->next = next;
                ft_rld->vehi.vehi_type = FT_VEHITYPE_ELECT;

                log_o(LOG_FOTON, " foton_dynainfo_reset (due to dbc reload)");
                foton_dynainfo_reset();
                break;
            }

        case DBC_EVENT_FINISHED:
            if (ft_rld && arg1 == 0)
            {
                int subsys;
                
				for (i = 0; i < ft_rld->batt.cell_cnt && ft_rld->batt.cell[i]; i++);

				if (i < ft_rld->batt.cell_cnt)
				{
					log_e(LOG_FOTON, "battery cell defined in dbc is not incorrect");
					break;
				}

				for (i = 0; i < ft_rld->batt.temp_cnt && ft_rld->batt.temp[i]; i++);

				if (i < ft_rld->batt.temp_cnt)
				{
					log_e(LOG_FOTON, "temperature defined in dbc is not incorrect");
					break;
				}
				
                ft_inf = ft_rld;
                ft_adapt_init();

                for (i = 0; i < FT_MAX_WARN_INFO; i++)
                {
                    if (ft_inf->warn[2][i] != 0)
                    {
                        // log_e(LOG_FOTON, "warn %d",ft_inf->warn[2][i]);
                        dbc_setflag(ft_inf->warn[2][i], DBC_FLAG(ft_warn));
                    }
                }

                for (i = 0; i < FT_ADAPT_MAX; i++)
                {
                    if (ft_inf->adapter[i].sig != 0)
                    {
                        dbc_setflag(ft_inf->adapter[i].sig, DBC_FLAG(ft_adapt));
                    }
                }

                for(subsys = 0; subsys < 4; subsys++)
                {
                    for (i = 0; i < FT_CUSTOM_MAX_WARN_INFO; i++)
                    {
                        if (ft_inf->warn_custom[subsys * 3 + 2][i] != 0)
                        {
                            dbc_set_signal_flag(ft_inf->warn_custom[subsys * 3 + 2][i], ft_warnflag);
                        }
                    }
                }

                //设置远控触发信号标志位
                for (i = 0; i < FT_MAX_CHAREPORT_INFO; i++)
                {
                    if (ft_inf->trigger_info[i] != 0)
                    {
                        ////根据给定的信号ID，将指定信号的标志位设置为1
                        dbc_set_signal_flag(ft_inf->trigger_info[i], ft_triggerflag);
                    }
                }
//待修改：标定后填
                ERR_LOCK();

                if (GROUP_SIZE(ft_inf) > 0)
                {
                    ft_errlst_head = &ft_errmem[0].link;
                    list_init(ft_errlst_head);

                    for (i = 1; i < GROUP_SIZE(ft_inf) * 30; i++)
                    {
                        ft_errmem[i].len  = 0;
                        ft_errmem[i].type = FT_RPTTYPE_DELAY;
                        ft_errmem[i].list = &ft_delay_lst;
                        list_insert_before(ft_errlst_head, &ft_errmem[i].link);
                    }
                }
                else
                {
                    ft_errlst_head = NULL;
                }

                ERR_UNLOCK();
                //ft_data_clear_report();
                ft_init_batt_info(ft_inf);
                INFOR("DBC load OK");
            }

            ft_rld = NULL;
            break;

        case DBC_EVENT_DEFINE:
            if (ft_rld)
            {
                ft_data_parse_define(ft_rld, (const char *)arg1);
            }

            break;

        case DBC_EVENT_SURFIX:
            if (ft_rld)
            {
                ret = ft_data_parse_surfix(ft_rld, (int)arg1, (const char *)arg2);
            }

            break;

        case DBC_EVENT_UPDATE:
            {
                const dbcsig_t *sig;
                if (ft_inf && dbc_tstflag((int)arg1, DBC_FLAG(ft_warn), 0))
                {
                    sig = dbc_getsig((int)arg1);
                    if ((sig->last_val == 0) && (sig->curr_val != 0) && (ft_warnlev3_trig_check(ft_inf)))
                    {
                        ERROR("warnning triggered (%lf)(%lf)",sig->last_val,sig->curr_val);
                        ft_inf->warntrig = 1;
                        #ifdef FOTON_GB32960_INSPECTION
                        ft_set_insp_warnflag();
                        #endif
                    }
                }

                if (ft_inf && dbc_tstflag((int)arg1, DBC_FLAG(ft_adapt), 0))
                {
                    if (get_gb_report_version() == GB_VERSION_2025)
                    {
                    } else {
                        ft_adapt_value_check((int)arg1);
                        if (ft_inf->adapter[FT_ADAPT_CELLS].flg == FT_CHANGED)
                        {
                            INFOR("cell_cnt change");
                            ERR_LOCK();

                            if (GROUP_SIZE(ft_inf) > 0)
                            {
                                ft_errlst_head = &ft_errmem[0].link;
                                list_init(ft_errlst_head);

                                for (i = 1; i < GROUP_SIZE(ft_inf) * 30; i++)
                                {
                                    ft_errmem[i].len  = 0;
                                    ft_errmem[i].type = FT_RPTTYPE_DELAY;
                                    ft_errmem[i].list = &ft_delay_lst;
                                    list_insert_before(ft_errlst_head, &ft_errmem[i].link);
                                }
                            }
                            else
                            {
                                ft_errlst_head = NULL;
                            }

                            ERR_UNLOCK();
                        }
                    }      
                }
            }
            if (ft_inf && dbc_test_signal_flag((int)arg1, ft_triggerflag, 0))
            {
                ft_isallow_triggerflag = 1;
            }

            break;

        case DBC_EVENT_CANTAG:
            {
#ifdef FOTON_DRIVE_BEHAVIOR
                static uint32_t tagCnt;
#endif
                static uint64_t s_time = 0;
                // //static uint8_t on_last = 0;
                uint64_t cur_time;
                uint8_t  oneSec = 0;
                uint8_t onvalue = internal_sig_get_by_id(INTERN_SIG_ON);
                int pmst = internal_sig_get_wakesrc();
                int i;
            #ifdef FOTON_EMC_CHECK
                static uint64_t s_time_back = 0;
                static uint64_t s_time_10Hz = 0;
                if(!L5_cancat){
                    if(s_time_back != s_time){
                        s_time_back = s_time;
                        s_time_10Hz = 0;
                    }
                    if(++s_time_10Hz >= 10){
                        s_time_10Hz = 0;
						ft_is_allow_login = 1;
						//ft_forbid_sleep_set(FORBID_SET,FT_FORBID_SLEEP_ID_CAN);
						ft_data_periodic(ft_inf, ft_datintv, s_time);
                    }
                }
            #endif
                cur_time = *((uint64_t *)arg1);
                if (0 == s_time)
                {
                    s_time = cur_time;
                    INFOR("s_time is 0,get uptime:%" PRIu64, s_time);
                }

                ft_can_tag = cur_time;
        
                
                //printf(" canact:%u, s_time:%llu!", L5_cancat, s_time);
#ifdef FOTON_ZONED_DATA
                g_uptime = cur_time;
                zd_state_shift();
#endif        

#ifdef FOTON_AEBS_DWARN
                //ft_aebs_dwarn_can_cb();
                ft_aeb_can_cb();
#endif

#ifdef FOTON_DRIVE_BEHAVIOR
                g_drb_uptime = cur_time;
                if (L5_cancat && ft_inf){
                    if((tagCnt++ % 10) == 0){
                        drb_tick();
                    }
                }
#endif

#ifdef FOTON_FULLDATA_ACQ
                g_uptime = cur_time;
                if(!fda_data_source){
                    fda_candata_stoplogic('T');
                }
#endif
                if ((cur_time - s_time) >= 1000)
                {
                    static uint64_t charge_wake = 0; 
                    if (pmst & 0x300)//有硬线信号时无CAN也登入
                    {
                        if (charge_wake == 0)
                        {
                            charge_wake = tm_get_time();
                        }
                        if (tm_get_time() - charge_wake >= 3000)//防止mcu引脚抖动
                        {
                            charge_wake = tm_get_time();
                            INFOR("charge wakesrc on %d" ,pmst);
                            ft_is_allow_login = 1;
                            SET_FT_ALLOW_SLEEP(0);
                            // get_ft_state_st()->network = 1;
                            ft_forbid_sleep_set(FORBID_SET,FT_FORBID_SLEEP_ID_CHARGE_STATUS);
                        }
                    } 
                    
                    if ((charge_wake) && ((pmst & 0x300) == 0))//关闭登入源
                    {
                        ERROR("charge wakesrc off 0x%x",pmst);
                        charge_wake = 0;
                        ft_is_allow_login = 0;
                        ft_forbid_sleep_set(FORBID_CLR,FT_FORBID_SLEEP_ID_CHARGE_STATUS);
                    }

                    //当短信唤醒时，检测到on和充电硬线，退出短信唤醒
                    if(ft_get_sms_allow_login() && (onvalue || (internal_sig_get_wakesrc() & 0x300) ))//delete canact condition
                    {
                        log_o(LOG_FOTON,"ft sms clean %d 0x%x",onvalue,(internal_sig_get_wakesrc() & 0x300));
                        ft_set_sms_allow_login(0);
                    }
                }

                if (L5_cancat && ft_inf && ((cur_time - s_time) >= 1000)) //1S
                {
                    s_time = cur_time;
                    oneSec = 1;

                    #if 0
                    /* save data */
                    if( g6_data_get_engspeed(g6_inf) )
                    {
                        DEBUG("begin pack g6 data!");
                        g6_data_periodic(g6_inf, g6_datintv, s_time);
                    }
                    g6_active_get_engspeed(g6_inf);
                    #endif
                }
          
                if (ft_inf && oneSec)
                {

#ifdef FOTON_DRIVE_BEHAVIOR
                    drb_set_onstate(onvalue);
#endif
                    ft_ext_tire_press_canevtag( cur_time );//胎压监测
#ifdef FOTON_DM1
                    J1939_can_callback_t();
                    ft_dm1_can_cb();
#endif

                    if(onvalue)
                    {
                        //foton_dynainfo_switchON();
                        foton_dynainfo_chk(ft_inf);

                        if(dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_ODO]))
                        {
                            if(dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_ODO]))
                            {
                                ft_set_odo_flag(1);
                            }
                        }
                        
                        if (ignon_time == 0) {
                            ignon_time = tm_get_time();
                        }
                    } 
                    
                    if (onvalue == 0) {
                        ignon_time = 0;
                    } 

                    if(((((0 == ft_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_CHARGE]))
                        && (((int)dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CHARGE]) & 0x1) == 1))  //充电报文信号值为1或3
                        || (0 == ft_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_SOC]))       //0x230未停发
                        || (0 == ft_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_CURRENT]))   //0x231未停发
                        || onvalue || (pmst & 0x300)) && L5_cancat) || ft_warn_exist)          //IGNON 或 3级报警未完全发送 或 存在硬线信号
                    {
                        ft_is_allow_login = 1;
                        SET_FT_ALLOW_SLEEP(0);
                        //ft_forbid_sleep_set(FORBID_SET,FT_FORBID_SLEEP_ID_DATA_PERRIOD);   //20251027
                        // get_ft_state_st()->network = 1;
                        ft_data_periodic(ft_inf, ft_datintv, s_time);
                    }
                    else
                    {
                        static int first_enter = 0;
                        static uint64_t last_false_time = 0;
                        if( internal_sig_NM_LogStCheck() )
                        {
                            ft_is_allow_login = 1;
                            //ft_forbid_sleep_set(FORBID_SET,FT_FORBID_SLEEP_ID_NM);
                            // get_ft_state_st()->network = 1;
                            SET_FT_ALLOW_SLEEP(0);
                            first_enter = 1;
                            last_false_time = 0;
                        }
                        else
                        {
                            if (first_enter) {
                                INFOR("internal_sig_NM_LogStCheck() = %d", internal_sig_get_NMState());
                                first_enter = 0;
                            }
                            // 如果是第一次进入false状态，记录时间
                            if (last_false_time == 0) {
                                last_false_time = tm_get_time();
                            } else {
                                if (tm_get_time() - last_false_time >= 2000) {
                                    ft_is_allow_login = 0;
                                }
                                // 如果不到2秒，保持ft_is_allow_login不变
                            }
                        }
                        if((i = can_sample_send_st()) != 0)
                        {
                            cb_foton_lock(i-1);
                            if(can_sample_try_lock(i-1) == 0)
                            {
                                can_sample_task[i-1].send_flag = 1;
                                can_sample_unlock(i-1);
                            }
                            cb_foton_unlock(i-1);
                        }
                        ft_set_odo_flag(0);
                    }
                    if( ft_is_allow_login && ++infoCount == 10)
                    {
                        ft_charge_info_collect_report( get_ft_state_st());
                        infoCount = 0;
                    }
                
                    //远控变化数据上报
                    if (ft_isallow_triggerflag)
                    {
                        ft_data_ctrl_change_report(ft_inf, 0 ,0);
                        ft_isallow_triggerflag = 0;
                    }

                    //周期数据上报-上电期间和预约加热期间--新增充电期间上报20250611
                    if (ft_is_allow_login && ++cycleCount == 5)
                    {
                        ft_data_ctrl_cycle_report(ft_inf);
                        cycleCount = 0;
                    }
                    //高频数据周期上报, 周期1s-上电和充电期间上报
                    // if(( ((0 == ft_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_CHARGE])) && (0 < dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_CHARGE])->curr_val))
                    //         || onvalue) && L5_cancat )
                    // {
                    //     ft_hfdata_ctrl_cycle_report(ft_inf);
                    // }

                }
                // on_last = onvalue;
            }
            break;

        default:
            break;
    }

    return ret | CFG_DBC_MSG_USE_FLAG;
}
DECLARE_DBCCB(ft_data_dbc_cb);


static void ft_data_periodic(ft_info_t *ftinf, int intv, uint32_t uptime)
{
    int period;
    static int ticks = 0, times = 0, triger = 0;

    ft_adapt_timeout_check();
    
#ifdef FUNC_CAR_38
    if(foton_dynainfo_determined() <= 0)
    {
        log_i(LOG_FOTON, " skip (due to foton_dynainfo not determined)");
        return;
    }
#endif 

    if (ftinf->warntrig)
    {
        RTCTIME time;

        ftinf->warntrig = 0;
        times = 30 + 1;
        
        ft_warn_exist = 1;

        if (ft_pendflag)
        {
            ft_data_flush_realtm();
            ft_data_flush_error();
        }
        else
        {
            triger = 1;
        }

        can_get_time(uptime, &time);
        log_e(LOG_FOTON, "level 3 error start: %u, %02d/%02d/%02d, %02d:%02d:%02d",
              uptime, time.year, time.mon, time.mday, time.hour, time.min, time.sec);
    }

    ticks++;

    if (times == 0)
    {
        ft_data_save_error(ftinf, uptime);
        period = intv;
        ft_warn_exist = 0;//30s data report end
    }
    else if (--times == 0)
    {
        period = intv;
        ft_data_save_error(ftinf, uptime);
    }
    else
    {
        period = 1;
    }

    if (ticks >= period)
    {
        ticks = 0;
        ft_data_save_realtm(ftinf, uptime);

        if (triger)
        {
            triger = 0;
            ft_data_flush_error();
        }
    }
}
static int ft_get_dbc_data_tm_diff(int id)
{
   
    if (NULL == dbc_get_signal_from_id(id) )
    {
        return 1;
    }
    else if((ft_get_tm_time() - dbc_get_signal_last_uptime(id)) > FT_CANDAT_TMOUT)
    {
        return 1;
    }
    else 
    {
        return 0;
    }
}

int ft_get_chg_state(void)
{
    if(!ft_inf)
        return 0;

    if(0 == ft_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_CHARGE]))
    {
        if(0 < dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CHARGE]))
        {
            return 1;
        }
    }
    return 0;
}

extern ft_stat_t state;
//extern int ft_charge_info_collect_report(ft_stat_t *state);
extern int ft_total_elec_offset_std( ft_info_t *ftinf , unsigned int elec);
void lcctrl_vin_change_can_cb(uint32_t msid , uint8_t* da08, uint8_t size);

static int faultState;

static void dumpAllData(long arg1, long arg2)
{
    canpdu_t * pdu = CAN_ARGV_PDU(arg1);

    printf(" dd>");
    for(int i = 0; i < arg2; i++, pdu = CAN_NEXT_PDU(pdu))
    {
        if(pdu->msid == 0x213){
            int ii;
            
            printf(" %x", pdu->msid);
            for(ii = 0; ii < 20; ii++)
                printf(" %02x", ((char *)pdu)[ii]);

            printf(" \n");
        }
    }
    printf(" d< \n");
}

static void cancb_ft_data_can_cb(uint32_t event, long arg1, long arg2)
{
    switch (event)
    {
        case CANEV_ACTIVE:
            L5_cancat = 1;
            {
                TCOM_MSG_HEADER msg;

                msg.sender   = MPU_MID_FOTON;
                msg.receiver = MPU_MID_FOTON;
                msg.msglen   = 0;
                msg.msgid    = FT_MSG_CANON;
                tcom_send_msg(&msg, NULL);
                {
                    TCOM_MSG_HEADER msg;
                    int network = 1;
                    msg.msgid    = FT_MSG_NETWORK;
                    msg.sender   = MPU_MID_FOTON;
                    msg.receiver = MPU_MID_FOTON;
                    msg.msglen   = sizeof(network);

                    /*return*/ tcom_send_msg(&msg, &network);
                    ERROR(" L5 cell network state:%u", network);
                    break;
                }
            }
            break;
        case CANEV_DEACTIVE:
            L5_cancat = 0;
			//ft_is_allow_login = 0;
            ft_data_clear_error();
            ft_batt_info_clear(ft_inf);//下电清除部分电池信息
            {
                TCOM_MSG_HEADER msg;

                msg.sender   = MPU_MID_FOTON;
                msg.receiver = MPU_MID_FOTON;
                msg.msglen   = 0;
                msg.msgid    = FT_MSG_CANOFF;
                tcom_send_msg(&msg, NULL);
            }
            break;
        case CANEV_TAG:
            {
                static uint64_t s_time = 0;
                uint64_t current_time;
                current_time = *((uint64_t *)arg1);

                if (0 == s_time)
                {
                    s_time = current_time;
                    INFOR("foton s_time is 0,get uptime:%" PRIu64, s_time);
                }

                if((current_time - s_time) >= 1000) //1S
                {
                    s_time = current_time;
                    uint8_t onvalue; 
                    unsigned int len = 1;

#ifdef FOTON_CCS
                    #include "ccs.h"
                    #include "J1939tp.h"
                    extern uint32_t g_ccsNewTbl, g_ccsTblLen, g_ccsOnOff, g_ccsTblClr;
                    extern uint8_t  g_ccsTbl[];

                    if(g_ccsOnOff)
                    {
                        ccs_tsp_func_onoff(g_ccsOnOff);
                        g_ccsOnOff = 0;
                    }

                    if(g_ccsTblClr)
                    {
                        ccs_tsp_tbl_clear();
                        g_ccsTblClr = 0;
                    }
                    
                    if(g_ccsNewTbl)
                    {
                        ccs_tbl_parse(g_ccsTbl, g_ccsTblLen);
                        g_ccsNewTbl = 0;
                    }

                    if(ccs_tbl_get_pending())
                    {
                        ccs_tsp_tbl_renew();
                    }

                    j1939tp_inject_tick();
                    
                    ccs_sample_tick();
#endif

                    st_get(ST_ITEM_KL15_SIG, &onvalue, &len);

                    if(onvalue)
                    {
                        foton_dynainfo_switchON();
                        // foton_dynainfo_chk(ft_inf);
                    }
                    else
                    {
                        foton_dynainfo_switchOFF();
                        if(foton_dynainfo_determined() <= 0)
                        {
                            if(foton_dynainfo_getSwitch())
                                log_o(LOG_FOTON, " foton_dynainfo_reset (due to not finish)");
                            
                            foton_dynainfo_reset();
                        }
                    }  
                }
                break;
            }
        case CANEV_DATA:
            {
                //static int counter = 0;
                canpdu_t * pdu = CAN_ARGV_PDU(arg1);

                faultState = 0;
                for(int i = 0; i < arg2; i++, pdu = CAN_NEXT_PDU(pdu)){
                    if (pdu->port == 1 && ft_batt_can_fitter(pdu->msid)) {
                        ft_check_batt_signal(ft_inf,pdu->msid);
                    }
                    if ((get_gb_report_version() != GB_VERSION_2025) && (pdu->port == 1))
                    {
                        ft_set_battcode(pdu->msid,pdu->da08);
                    }
                    ft_ext_tire_canmsg_analysis( (pdu->msid)&CAN_DEFINE_FLAG ,pdu->da08 );
                    lcctrl_vin_change_can_cb((pdu->msid)&CAN_DEFINE_FLAG ,pdu->da08, pdu->size); // 请求车辆id和密钥的响应处理，记录到lcctrl_res_data

#ifdef FOTON_AEBS_DWARN
                    if(pdu->ide){
                        ft_aeb_canfd_inject(pdu);
                    }
#endif

#ifdef FOTON_DM1                
                    J1939_can_callback(pdu);
#endif

#ifdef FOTON_FULLDATA_ACQ
                    //if (msg->type == 'T' || msg->type == 'C' || msg->type == 'O'){
                    if(!fda_data_source){
                        if(fda_candata_stoplogic('C') == RET_ACCEPT){
                            if(pdu->size <= 8){
                                fda_candata_inject(pdu, pdu->size);
                            }
                        }
                    }
                    //}
#endif

#ifdef FOTON_CCS
                    if(pdu->ide && pdu->size == 8){
                        CAN_MSG msg;
                        
                        msg.MsgID = pdu->msid;
                        msg.dlc = pdu->size;
                        msg.port = pdu->port + 1;
                        memcpy(msg.Data, pdu->da08, pdu->size);
                        
                        j1939tp_inject_canframe(&msg);
                    }
                    
                    ccs_sample_inject(pdu);
#endif
                }

                if(faultState)
                    dumpAllData(arg1, arg2);
                
                while ( ft_inf && arg2--)
                {

                }
                break;
            }

        default:
            break;
    }

    return;
}
DECLARE_CANCB(ft_data_can_cb);
//#endif //end of FUNC_CAR_38

static int ft_shell_dumpgb(int argc, const char **argv)
{
#ifdef FUNC_CAR_38
    dbc_lock();

    if (ft_inf == NULL)
    {
        shellprintf(" dbc file is not loaded\r\n");
    }
    else
    {
        shellprintf(" [������Ϣ]\r\n");
        ft_disp_vinf(&ft_inf->vehi);

        if (ft_inf->vehi.vehi_type == FT_VEHITYPE_ELECT ||
            ft_inf->vehi.vehi_type == FT_VEHITYPE_HYBIRD)
        {
            int i;

            for (i = 0; i < ft_inf->motor_cnt; i++)
            {
                shellprintf(" [������?%d]\r\n", i + 1);
                ft_disp_minf(&ft_inf->motor[i]);
            }

            shellprintf(" [ȼ�ϵ����Ϣ]\r\n");
            ft_disp_finf(&ft_inf->fuelcell);

            shellprintf(" [�����Ϣ]\r\n");
            ft_disp_binf(&ft_inf->batt);
            shellprintf(" [��ֵ��Ϣ]  (���ȫ��δ���壬�����ն˼���?\r\n");
            ft_disp_xinf(ft_inf->extr);
        }

        if (ft_inf->vehi.vehi_type == FT_VEHITYPE_GASFUEL ||
            ft_inf->vehi.vehi_type == FT_VEHITYPE_HYBIRD)
        {
            shellprintf(" [��������Ϣ]\r\n");
            ft_disp_einf(&ft_inf->engin);
        }

        shellprintf(" [������Ϣ-1��]\r\n");
        ft_disp_winf(ft_inf->warn[0]);
        shellprintf(" [������Ϣ-2��]\r\n");
        ft_disp_winf(ft_inf->warn[1]);
        shellprintf(" [������Ϣ-3��]\r\n");
        ft_disp_winf(ft_inf->warn[2]);
    }

    dbc_unlock();
#endif
    return 0;
}

static int ft_shell_dumpgbcustom(int argc, const char **argv)
{
#ifdef FUNC_CAR_38can_cb
    dbc_lock();

    if (ft_inf == NULL)
    {
        shellprintf(" dbc file is not loaded\r\n");
    }
    else
    {
        shellprintf(" [�û��Զ��屨��]\r\n");
        ft_disp_custom_winf(ft_inf->warn_custom);
    }

    dbc_unlock();
#endif
    return 0;
}

static int ft_shell_setintv(int argc, const const char **argv)
{
    uint16_t intv;

    if (argc != 1 || sscanf(argv[0], "%hu", &intv) != 1)
    {
        shellprintf(" usage: gbsetintv <interval seconds>\r\n");
        return -1;
    }

    if (intv == 0)
    {
        shellprintf(" error: data interval can't be 0\r\n");
        return -1;
    }

    if (ft_set_datintv(intv))
    {
        shellprintf(" error: call FOTON API failed\r\n");
        return -2;
    }

    return 0;
}

static int ft_shell_sms_send(int argc, const char **argv)
{
    uint8_t buf[100] = {0};
    if (1 != argc || 1 != sscanf(argv[0],"%99s",buf))
    {
        shellprintf(" usage: smssend xxxxxx\r\n");
        return -1;
    }
    return ft_send_sms(buf , strlen((const char *)buf),0);
}



static int ft_shell_testwarning(int argc, const const char **argv)
{
#ifdef FUNC_CAR_38
    int on;

    if (argc != 1 || sscanf(argv[0], "%d", &on) != 1)
    {
        shellprintf(" usage: gbtestwarn <0/1>\r\n");
        return -1;
    }

    dbc_lock();

    if (ft_inf)
    {
        if (!ft_inf->warntest && on)
        {
            ft_inf->warntrig = 1;
        }

        ft_inf->warntest = on;
    }

    dbc_unlock();
#endif
    return 0;
}

static int ft_shell_liscnt(int argc, const const char **argv)
{
    log_i(LOG_FOTON, "ft_free_lst[%d]",list_count(&ft_free_lst));
    log_i(LOG_FOTON, "ft_realtm_lst[%d]",list_count(&ft_realtm_lst));
    log_i(LOG_FOTON, "ft_delay_lst[%d]",list_count(&ft_delay_lst));
    log_i(LOG_FOTON, "ft_trans_lst[%d]",list_count(&ft_trans_lst));
    log_i(LOG_FOTON, "ft_can_sample_lst[%d]",list_count(&ft_can_sample_lst));
    return 0;
}

int ft_data_init(INIT_PHASE phase)
{
    int ret = 0, i;

    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            memset(ft_infmem,0,sizeof(ft_infmem));  //nzj
            ft_infmem[0].next = ft_infmem + 1;
            ft_infmem[1].next = ft_infmem;
            ft_inf = NULL;
            ft_errlst_head = NULL;
            ft_datintv = 10;

            list_init(&ft_realtm_lst);
            list_init(&ft_delay_lst);
            list_init(&ft_trans_lst);
            list_init(&ft_free_lst);
            list_init(&ft_can_sample_lst);

            for (i = 0; i < FT_MAX_REPORT; i++)
            {
                list_insert_before(&ft_free_lst, &ft_datamem[i].link);
            }

			foton_init_queue();
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
            {
                uint32_t cfglen;
                int res = 0;
                if ( (res = ft_cache_load_info(&ft_index_r, &ft_index_w)) != 0)
                {
                    log_e(LOG_FOTON, "load cache_info fail");
                    if(res < 0)
                    {
                        ft_index_get_flag = 1;
                    }
                }

                ft_warnflag = dbc_request_flag();
                ft_triggerflag  = dbc_request_flag(); 
            #ifdef FUNC_CAR_38
                ret |= dbc_register_callback(ft_data_dbc_cb);
                ret |= can_register_callback(ft_data_can_cb);
            #endif
                ret |= shell_cmd_register("ftdump", ft_shell_dumpgb, "show FOTON signals information");
                ret |= shell_cmd_register("ftdumpcustom", ft_shell_dumpgbcustom, "show FOTON custom fault");
                ret |= shell_cmd_register("ftsetintv", ft_shell_setintv, "set FOTON report period");
                ret |= shell_cmd_register("fttestwarn", ft_shell_testwarning, "test FOTON warnning");
                // ret |= shell_cmd_register_ex("ftadp", NULL, ft_shell_adapt_show, "show FOTON adaptive variable");
                ret |= shell_cmd_register_ex("smssend",NULL,ft_shell_sms_send,"short message send test");
                ret |= pthread_mutex_init(&ft_errmtx, NULL);
                ret |= pthread_mutex_init(&ft_datmtx, NULL);
                ret |= pthread_mutex_init(&can_queue_mutex1, NULL);
                ret |= pthread_mutex_init(&can_queue_mutex2, NULL);
                ret |= pthread_mutex_init(&can_queue_mutex3, NULL);
                ret |= pthread_mutex_init(&can_sample_mutex1, NULL);
                ret |= pthread_mutex_init(&can_sample_mutex2, NULL);
                ret |= pthread_mutex_init(&can_sample_mutex3, NULL);
                ret |= pthread_mutex_init(&can_queue_tmp_mutex1, NULL);
                ret |= pthread_mutex_init(&can_queue_tmp_mutex2, NULL);
                ret |= pthread_mutex_init(&can_queue_tmp_mutex3, NULL);
                ret |= pthread_mutex_init(&cb_foton_mutex1, NULL);
                ret |= pthread_mutex_init(&cb_foton_mutex2, NULL);
                ret |= pthread_mutex_init(&cb_foton_mutex3, NULL);
                ret |= pthread_mutex_init(&send_mutex, NULL);
                ret |= pthread_mutex_init(&can_sample_task0_write_emmc_and_send_mutex, NULL);
                ret |= pthread_mutex_init(&can_sample_task1_write_emmc_and_send_mutex, NULL);
                ret |= pthread_mutex_init(&can_sample_task2_write_emmc_and_send_mutex, NULL);
				
                ret |= shell_cmd_register("lstcnt", ft_shell_liscnt, "list count");

                cfglen = sizeof(ft_datintv);
                ret |= cfg_get_para(CFG_ITEM_FOTON_INTERVAL, &ft_datintv, &cfglen);
#ifdef FOTON_ZONED_DATA      
                zd_init();
#endif
                break;
            }
    }

    return ret;
}


void ft_data_put_back(ft_pack_t *pack)
{
    DAT_LOCK();
    list_insert_after(pack->list, &pack->link);
    DAT_UNLOCK();
}

void ft_data_put_send(ft_pack_t *pack)
{
    DAT_LOCK();
    list_insert_before(&ft_trans_lst, &pack->link);
    DAT_UNLOCK();
}

void ft_data_ack_pack(void)
{
    list_t *node;

    DAT_LOCK();

    if ((node = list_get_first(&ft_trans_lst)) != NULL)
    {
        list_insert_before(&ft_free_lst, node);
    }

    DAT_UNLOCK();
}

static int ft_emerg;

void ft_data_emergence(int set)
{
    DAT_LOCK();
    ft_emerg = set;
    DAT_UNLOCK();
}

ft_pack_t *ft_data_get_pack(void)
{
    list_t *node;

    DAT_LOCK();

    if (((node = list_get_first(&ft_realtm_lst)) == NULL) && ((node = list_get_first(&ft_can_sample_lst)) == NULL))
    {
        if( can_get_active_st() )
        {
            if (list_empty(&ft_delay_lst))
            {
                ft_cache_load();
            }

            node = ft_emerg ? list_get_last(&ft_delay_lst) : list_get_first(&ft_delay_lst);
        }
    }
    if(save_index)
        save_index--;
    DAT_UNLOCK();

    return node == NULL ? NULL : list_entry(node, ft_pack_t, link);;
}

int ft_data_nosending(void)
{
    int ret;

    DAT_LOCK();
    ret = list_empty(&ft_trans_lst);
    DAT_UNLOCK();
    return ret;
}

int ft_data_noreport(void)
{
    int ret;

    DAT_LOCK();
    ret = list_empty(&ft_realtm_lst) && list_empty(&ft_delay_lst);
    DAT_UNLOCK();
    return ret;
}

void ft_data_set_intv(uint16_t intv)
{
    ft_datintv = intv;
}

int ft_data_get_intv(void)
{
    return ft_datintv;
}

void ft_data_set_pendflag(int flag)
{
    ft_pendflag = flag;
}

#if 0
void can_sample_data_pack(uint8_t i, int pack_num, int file_pack_num, int file_pack_remain,int can_data_len)
{
    int j;
    for (j = 0; j < pack_num; j++)
    {
        ft_pack_t *rpt;
        list_t *node;

//        log_e(LOG_FOTON, "start %lld",tm_get_time());
        DAT_LOCK();
#if 0
        if (list_empty(&ft_free_lst) && ft_cache_save() == 0)
        {
            log_e(LOG_FOTON, "cache data fail, oldest data will lost");
        }
#endif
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

        DAT_UNLOCK();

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
        DAT_LOCK();
        if(rpt->len)
        {
            rpt->seq  = j + 1;
            rpt->list = &ft_realtm_lst;
            rpt->type = FT_RPTTYPE_CAN_SAMPLE;
            list_insert_before(&ft_can_sample_lst, node);
        }
        else
        {
            list_insert_before(&ft_free_lst, node);
        }
                    
        DAT_UNLOCK();

//        log_e(LOG_FOTON, "stop %lld",tm_get_time());
    }
                
    delete_can_sample_task(i);
    log_i(LOG_FOTON, "can_sample_task %d over",i);
    log_i(LOG_FOTON, "can_sample_task[%d] head[%d] tail[%d]",i,can_sample_task[i].can_sample_queue.head,can_sample_task[i].can_sample_queue.tail);
}
#endif

void can_sample_data_pack(uint8_t i, int pack_num, int file_pack_num, int file_pack_remain,int can_data_len,ft_stat_t *state)
{
    int j;
    int len=0;
    uint8_t buf[20000];
    int res = 0;
    struct timeval tv;

    for (j = 0; j < pack_num; j++)
    {
        if(can_sample_task[i].can_sample_type == FT_CAN_SAMPLE_MULTI_ID)
        {
            len  = can_sample_data_save_multi(pack_num,j+1,can_data_len,buf,i);
        }
        else
        {
            if(can_sample_task[i].can_sample_type == FT_CAN_SAMPLE_ALL_ID)
            {
                len = can_sample_data_save_all(pack_num,j+1,can_data_len,&file_pack_num,&file_pack_remain,buf,i);
            }
        }

        if(len)
        {   
            do
            {
                tv.tv_sec  = 0;
                tv.tv_usec = 400000;
                select(0, NULL, NULL, NULL, &tv);
                log_i(LOG_FOTON, "task%d send len %d subpack %d,",i,len,j+1);
                if(can_sock_check(state->socket) == 0)
                {
                    pthread_mutex_lock(&send_mutex);
                    res = sock_send_ext(state->socket, buf, len, NULL);

                    if (res < 0)
                    {
                        log_e(LOG_FOTON, "socket send error, reset protocol");
                        ft_reset(state);
                        can_sample_tmp_clear_queue(&can_sample_all_tmp_buf[i]);
                        can_sample_clear_queue(&can_sample_task[i].can_sample_queue);
                        pthread_mutex_unlock(&send_mutex);
                        break;
                    }

                    if (res == 0)
                    {
                        log_i(LOG_FOTON, "task%d unack list is full, send is canceled",i);
                    }
                    pthread_mutex_unlock(&send_mutex);
                }
                else
                {
                    log_e(LOG_FOTON, "task%d sock is error",i);
                    res = -1;
                    break;
                }
                
            }         
            while(len && (res == 0));
        }
        if(res < 0)
        {
            log_e(LOG_FOTON, "sock is error,delete task%d",i);
            break;
        }
    }
                
    delete_can_sample_task(i);
    log_i(LOG_FOTON, "can_sample_task %d over",i);
    log_i(LOG_FOTON, "can_sample_task[%d] head[%d] tail[%d]",i,can_sample_task[i].can_sample_queue.head,can_sample_task[i].can_sample_queue.tail);
}

int ft_check_vinf_charge_status()
{
    if( ft_inf == NULL )
    {
        log_e( LOG_FOTON , " ft_inf is NULL" );
        return -1;
    }
    if( !(ft_inf->vehi.info[FT_VINF_CHARGE]) )
    {
        log_e( LOG_FOTON , " FT_VINF_CHARGE is NULL" );
        return -1;
    }
    if( 0 == ft_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_CHARGE]))
    {
        return dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CHARGE]);
    }
    else
    {
        return -1;
    }
}

static int check_window_status(int ctrl_type)
{
    uint64_t now = ft_get_tm_time();

    // 获取主驾和副驾车窗开度值
    int win_drvr_val = (int)dbc_get_signal_curr_value(ft_inf->cycle_info[FT_CTRL_VCU_WinPsn_Drvr]);
    int win_pass_val = (int)dbc_get_signal_curr_value(ft_inf->cycle_info[FT_CTRL_VCU_WinPsn_Pass]);

    // 获取主驾和副驾车窗信号更新时间差
    uint64_t drvr_diff = now - dbc_get_signal_last_uptime(ft_inf->cycle_info[FT_CTRL_VCU_WinPsn_Drvr]);
    uint64_t pass_diff = now - dbc_get_signal_last_uptime(ft_inf->cycle_info[FT_CTRL_VCU_WinPsn_Pass]);

    // 定义开度范围
    int low = 0, high = 0;

    switch(ctrl_type)
    {
        case CTRL_WINDOWN:      // 0% ~ 5%
            low = 0;
            high = 5;
            break;
        case CTRL_WINDOWN_25:   // 20% ~ 30%
            low = 20;
            high = 30;
            break;
        case CTRL_WINDOWN_50:   // 45% ~ 55%
            low = 45;
            high = 55;
            break;
        case CTRL_WINDOWN_100:  // 95% ~ 100%
            low = 95;
            high = 100;
            break;
        default:
            INFOR("win_drvr_val win_pass_val default");
            return CHECK_NG_CAN_TIMEOUT; // 未知类型直接返回错误
    }

    // 判断信号更新时间是否超时
    if (drvr_diff > 500 || pass_diff > 500)
    {
        INFOR("drvr_diff:%f pass_diff:%f",drvr_diff,pass_diff);
        return CHECK_NG_CAN_TIMEOUT;
    }

    // 判断车窗开度是否在范围内，且等于锁车结果
    if ((win_drvr_val >= low && win_drvr_val <= high) &&
        (win_pass_val >= low && win_pass_val <= high))
    {
        return CHECK_OK;
    }
    else
    {
        INFOR("win_drvr_val:%d win_pass_val:%d",win_drvr_val,win_pass_val);
        return CHECK_NG_CAN_TIMEOUT;
    }
}
int Inst_lcctrl_check_air_mode_sult(int airmode)
{
    if ( !(ft_inf->trigger_info[FT_CTRL_VDCU_ACFrontDefrostDisp])      ||
         !(ft_inf->trigger_info[FT_CTRL_VDCU_AC_HeatingMaxSts]) ||
         !(ft_inf->trigger_info[FT_CTRL_VDCU_ACMaxDisp]) ||
         !(ft_inf->trigger_info[FT_CTRL_VDCU_ACBlowerLevelDisp]) ||
         !(ft_inf->trigger_info[FT_CTRL_VDCU_ACCycleMotorDisp]) ) 
    {
        log_e(LOG_FOTON,"index not included in the dbc");
        return CHECK_ERROR;
    }
    switch (airmode)
    {
        case 0x01: //开启前除霜
                if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VDCU_ACFrontDefrostDisp]) <= 500) \
                    && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VDCU_ACFrontDefrostDisp]) == 0x02)))
                {
                    log_o(LOG_LCCTRL, "ACFront OK");
                    return CHECK_OK;
                }
                else
                {
                    return CHECK_NG_CAN_TIMEOUT;
                }
                break;
        case 0x06://极速制热
                if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VDCU_AC_HeatingMaxSts]) <= 500) \
                    && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VDCU_AC_HeatingMaxSts]) == 0x02)))
                {
                    log_o(LOG_LCCTRL, "HeatingMax OK");
                    return CHECK_OK;
                }
                else
                {
                    return CHECK_NG_CAN_TIMEOUT;
                }
                break;
        case 0x07://极速制冷
                if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VDCU_ACMaxDisp]) <= 500) \
                    && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VDCU_ACMaxDisp]) == 0x02)))
                {
                    log_o(LOG_LCCTRL, "ACMaxDisp OK");
                    return CHECK_OK;
                }
                else
                {
                    return CHECK_NG_CAN_TIMEOUT;
                }
                break;  
        case 0x08://座舱清洁
                if(((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VDCU_ACBlowerLevelDisp]) <= 500) \
                    && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VDCU_ACBlowerLevelDisp]) == 0x08))) && 
                    ((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VDCU_ACCycleMotorDisp]) <= 500) \
                    && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VDCU_ACCycleMotorDisp]) == 0x02))))
                 {
                    log_o(LOG_LCCTRL, "clear OK");
                    return CHECK_OK;
                }
                else
                {
                    return CHECK_NG_CAN_TIMEOUT;
                }
                break;  
        default:
            break;
    }
    return CHECK_ERROR;
}
int Inst_lcctrl_check_status_after_cmd(int* typ, unsigned char* target_result)
{
    if( ft_inf == NULL )
    {
        log_e(LOG_FOTON,"dbc not loaded or format error!");
        return CHECK_ERROR;
    }

 //   int car_type = lcctrl_vehicle_check();// 1: L5   0:other
    unsigned char vehi_result = *target_result;

    if ( !(ft_inf->trigger_info[FT_CTRL_VDCU_LockStatusofDoor_Drvr])      ||
         !(ft_inf->trigger_info[FT_CTRL_VDCU_SearchingCarElectricHorReq]) ||
         !(ft_inf->trigger_info[FT_CTRL_VBUS_SearchVehLiCtrlSts]) ||
         !(ft_inf->trigger_info[FT_CTRL_VBUS_ExtLightInspectionCtrl]) ||
         !(ft_inf->trigger_info[FT_CTRL_VDCU_ACTempLevelDisp]) ||
         !(ft_inf->cycle_info[FT_CTRL_VCU_WinPsn_Drvr]))
    {
        log_e(LOG_FOTON,"index not included in the dbc");
        return CHECK_ERROR;
    }

    //log_e(LOG_FOTON,"typ %d car_type %d *result:%d",*typ,car_type,*target_result);
    switch( *typ )
    {
        case CTRL_UNLOCK_VEHI:
        case CTRL_LOCK_VEHI:
            /* 
                signal value meaning
                0x0:off;0x1:lock;0x2:unlock;0x3:not used
            */
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VDCU_LockStatusofDoor_Drvr]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VDCU_LockStatusofDoor_Drvr])) == vehi_result))
            {
                return CHECK_OK;
            }
            else
            {
                return CHECK_NG_NOT_TIMEOUT;
            }
            break;
        case CTRL_WINDOWN: 
        case CTRL_WINDOWN_25://车窗开度状态在8%-12%
        case CTRL_WINDOWN_50:
        case CTRL_WINDOWN_100:
            return check_window_status(*typ);

        case CTRL_SEEK_VEHI_HORN:
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VDCU_SearchingCarElectricHorReq]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VDCU_SearchingCarElectricHorReq])) == vehi_result))
                    {
                        return CHECK_OK;
                    }
            else
            {
                return CHECK_NG_CAN_TIMEOUT;
            }
            break;
        
        case CTRL_SEEK_VEHI_LIGHT:
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VBUS_SearchVehLiCtrlSts]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VBUS_SearchVehLiCtrlSts])) == vehi_result))
            {
                return CHECK_OK;
            }
                else
                {
                    return CHECK_NG_CAN_TIMEOUT;
            }
            break;
        case CTRL_SEEK_VEHI_LIGHTCHK:
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VBUS_ExtLightInspectionCtrl]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VBUS_ExtLightInspectionCtrl])) == vehi_result))
            {
                return CHECK_OK;
            }
            else
            {
                return CHECK_NG_CAN_TIMEOUT;
            }
            break;
            
        case CTRL_OPEN_AIR_CONDITIIONER:
        {
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VDCU_ACTempLevelDisp]) <= 500) \
	                && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VDCU_ACTempLevelDisp])) == vehi_result))
            {
                return CHECK_OK;
            }
            else
            {
                return CHECK_NG_CAN_TIMEOUT;
            }
            break;
        }
        case CTRL_CLOSE_AIR_CONDITIONER:
        {
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VDCU_ACOnOffDisp]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VDCU_ACOnOffDisp])) == vehi_result))
            {
                return CHECK_OK;
            }
            else
            {
                return CHECK_NG_CAN_TIMEOUT;
            }
            break;
        }
        case CTRL_OPEN_SEAT_HEATING:
        case CTRL_CLOSE_SEAT_HEATING:
        {
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VDCU_DrSeatHeatSts]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VDCU_DrSeatHeatSts])) == vehi_result))
            {
                return CHECK_OK;
            }
            else
            {
                return CHECK_NG_CAN_TIMEOUT;
            }
            break;
        }
        case CTRL_OPEN_STEERING_WHEEL_HEATING:
        case CTRL_CLOSE_STEERING_WHEEL_HEATING:
        {
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VDCU_SWH_St_Heat]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VDCU_SWH_St_Heat])) == vehi_result))
            {
                return CHECK_OK;
            }
            else
            {
                return CHECK_NG_CAN_TIMEOUT;
            }
            break;
        }
        case CTRL_OPEN_MIRROR_HEATING:
        case CTRL_CLOSE_MIRROR_HEATING:
        {
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VDCU_RearviewHeatSts]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VDCU_RearviewHeatSts])) == vehi_result))
            {
                return CHECK_OK;
            }
            else
            {
                return CHECK_NG_CAN_TIMEOUT;
            }
            break;
        }

        default:
            break;
    }
    return CHECK_ERROR;
}


uint8_t lcctrl_check_chargeorv2gstatus_after_cmd(int* typ, unsigned char* target_result, tsp_ctrl_msg* tsp_cmd)
        {
    unsigned char vehi_result = *target_result;

	if(ft_inf == NULL)
            {
		log_e(LOG_FOTON,"dbc not loaded or format error!");
		return -1;
            }

	if( !(ft_inf->trigger_info[FT_CTRL_VBUS_DCChgByApSwtFb]) ||
        !(ft_inf->cycle_info[FT_CTRL_VCU_DCChgByApReplicationSetFb]) ||
        !(ft_inf->cycle_info[FT_CTRL_VCU_DCChgByApHourStartFb]) ||
        !(ft_inf->cycle_info[FT_CTRL_VCU_DCChgByApMinuteStartFb]) ||
        !(ft_inf->cycle_info[FT_CTRL_VCU_LDCChgByApHourEndFb]) ||
        !(ft_inf->cycle_info[FT_CTRL_VCU_DCChgByApMinuteEndFb]) ||
        !(ft_inf->trigger_info[FT_CTRL_VBUS_VCU21_ImmediatStartChargngFb]) ||
        !(ft_inf->trigger_info[FT_CTRL_VBUS_StopDCChargingSwtFb]) ||
        !(ft_inf->trigger_info[FT_CTRL_VBUS_CHARGING_KEEPWARM_SWITCH_STA]) ||
        !(ft_inf->cycle_info[FT_CTRL_VBUS_VCU20_V2GSwtFb]) ||
        !(ft_inf->cycle_info[FT_CTRL_VBUS_VCU21_V2GAppointmentSwtFb]) ||
        !(ft_inf->trigger_info[FT_CTRL_VBUS_VCU21_StopACDcDischargingSwtFb]) )
            {
		log_e(LOG_FOTON,"index not included in the dbc");
		return -1;
            }

	switch(*typ)
        {
        case CTRL_OPEN_SCHEDULED_CHARGING:   //预约充电
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VBUS_DCChgByApSwtFb]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VBUS_DCChgByApSwtFb])) == vehi_result) \
                && (ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->cycle_info[FT_CTRL_VCU_DCChgByApReplicationSetFb]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->cycle_info[FT_CTRL_VCU_DCChgByApReplicationSetFb])) == tsp_cmd->other_para.orderRes) \
                && (ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->cycle_info[FT_CTRL_VCU_DCChgByApHourStartFb]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->cycle_info[FT_CTRL_VCU_DCChgByApHourStartFb])) == tsp_cmd->other_para.ordertime[0]) \
                && (ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->cycle_info[FT_CTRL_VCU_DCChgByApMinuteStartFb]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->cycle_info[FT_CTRL_VCU_DCChgByApMinuteStartFb])) == tsp_cmd->other_para.ordertime[1]) \
                && (ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->cycle_info[FT_CTRL_VCU_LDCChgByApHourEndFb]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->cycle_info[FT_CTRL_VCU_LDCChgByApHourEndFb])) == tsp_cmd->other_para.endtime[0]) \
                && (ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->cycle_info[FT_CTRL_VCU_DCChgByApMinuteEndFb]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->cycle_info[FT_CTRL_VCU_DCChgByApMinuteEndFb])) == tsp_cmd->other_para.endtime[1]))
            {
                return CHECK_OK;
            }
            else
            {
                return CHECK_NG_NOT_TIMEOUT;
            }
            break;
        case CTRL_CLOSE_SCHEDULED_CHARGING:
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VBUS_DCChgByApSwtFb]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VBUS_DCChgByApSwtFb])) == vehi_result))
            {
                return CHECK_OK;
            }
            else
            {
                return CHECK_NG_NOT_TIMEOUT;
            }
            break;
        case CTRL_OPEN_INSTANT_CHARGING:      //立即充电
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VBUS_VCU21_ImmediatStartChargngFb]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VBUS_VCU21_ImmediatStartChargngFb])) == vehi_result))
            {
                return CHECK_OK;
            }
            else
            {
                return CHECK_NG_NOT_TIMEOUT;
            }
            break;
        case CTRL_CLOSE_INSTANT_CHARGING: //此处进判断是否为0x1,  总线值：0x1：充电已停止 0x2：已接收充电停止请求
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VBUS_StopDCChargingSwtFb]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VBUS_StopDCChargingSwtFb])) == vehi_result))
            {
                return CHECK_OK;
            }
            else
            {
                return CHECK_NG_NOT_TIMEOUT;
            }
            break;
        case CTRL_OPEN_CHARGE_KEEPWARM:     //充电保温开启
        case CTRL_CLOSE_CHARGE_KEEPWARM:
           if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VBUS_CHARGING_KEEPWARM_SWITCH_STA]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VBUS_CHARGING_KEEPWARM_SWITCH_STA])) == vehi_result))
            {
                return CHECK_OK;
            }
            else
            {
                return CHECK_NG_NOT_TIMEOUT;
            }
            break;
        
        case CTRL_OPEN_V2G:      //V2G
        case CTRL_CLOSE_V2G:
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->cycle_info[FT_CTRL_VBUS_VCU20_V2GSwtFb]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->cycle_info[FT_CTRL_VBUS_VCU20_V2GSwtFb])) == vehi_result))
            {
                return CHECK_OK;
            }
            else
            {
                return CHECK_NG_NOT_TIMEOUT;
            }
            break;
        case CTRL_OPEN_SCHEDULED_V2G: //预约用车开启
        case CTRL_CLOSE_SCHEDULEDE_V2G:
           if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->cycle_info[FT_CTRL_VBUS_VCU21_V2GAppointmentSwtFb]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->cycle_info[FT_CTRL_VBUS_VCU21_V2GAppointmentSwtFb])) == vehi_result))
            {
                return CHECK_OK;
            }
            else
            {
                return CHECK_NG_NOT_TIMEOUT;
            }
            break;
        case CTRL_CLOSE_DISCHARGE:    //关闭对外放电 此处进判断是否为0x1,  总线值： 0x1：放电已停止 0x2：已接收放电停止请求
           if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VBUS_VCU21_StopACDcDischargingSwtFb]) <= 500) \
                && ((int)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VBUS_VCU21_StopACDcDischargingSwtFb])) == vehi_result))
            {
                return CHECK_OK;
            }
            else
            {
                return CHECK_NG_NOT_TIMEOUT;
            }
            break;
        default:
            log_e(LOG_FOTON, "unkonwn type %d", *typ);
            break;
    }
	return FT_CTRL_ERROR_NONE;
}

int Inst_ft_check_lcctrl_resp_hande_result(double* result , unsigned int timeout)
{
    if( !ft_inf->cycle_info[FT_CTRL_PEPS_HAND_RESP_RESULT])// info[FT_VINF_BCM_HAND_RESP_RESULT] )
    {
        log_e(LOG_FOTON , "index not included in the dbc" );
        return 0;
    }
    unsigned int time_cha = ft_get_tm_time() - (dbc_get_signal_last_uptime(ft_inf->cycle_info[FT_CTRL_PEPS_HAND_RESP_RESULT])) ;
    if( time_cha <= timeout )
    {
        *result = (dbc_get_signal_curr_value(ft_inf->cycle_info[FT_CTRL_PEPS_HAND_RESP_RESULT]));
        return 1;
    }
    
    return 0;
}

//检查握手结果--商用车
int Inst_ft_check_lcctrl_M_resp_hande_result(double* result, unsigned int timeout)
{
    if( !ft_inf->cycle_info[FT_CTRL_PEPS_HAND_RESP_RESULT] )
    {
        log_e(LOG_FOTON , "index not included in the dbc" );
        return 0;
    }
    //计算当前时间与ft_inf对应信号的上次更新时间的差值，是否超时
    unsigned int time_cha = ft_get_tm_time() - (dbc_get_signal_last_uptime(ft_inf->cycle_info[FT_CTRL_PEPS_HAND_RESP_RESULT]));
    if( time_cha <= timeout )
    {
        *result = (dbc_get_signal_curr_value(ft_inf->cycle_info[FT_CTRL_PEPS_HAND_RESP_RESULT]));
        log_o(LOG_FOTON , "peps hand resp result:%17.6lf",*result);
        return 1;
    }
    return 0;
}

int Inst_ft_ctrl_nm_check(void)
{
    if( ft_inf == NULL || (!ft_inf->vehi.info[FT_VINF_RIGHT_LIGHT_STATE]) )
    {
        log_e(LOG_FOTON,"index not included in the dbc");
        return -1;
    }

    if( ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->vehi.info[FT_VINF_RIGHT_LIGHT_STATE]) <= 2200)//5100)
    {
        return CHECK_OK;
    }
#ifdef FUNC_CAR_38
    ctrl_nm_mcu(1);
#endif
    return CHECK_NG_TIMEOUT;
}

#if defined(FOTON_ZONED_DATA) || defined(FOTON_FULLDATA_ACQ)
uint32_t ft_get_cantag_uptime(void)
{
    return g_uptime;
}
#endif

#if defined(FOTON_DRIVE_BEHAVIOR)
uint64_t ft_drb_get_cantag_uptime(void)
{
    return g_drb_uptime;
}
#endif

static unsigned char ft_doorlock_report_st = 0;

void ft_set_doorlock_rep_st( unsigned char value )
{
    ft_doorlock_report_st = value;
}

unsigned char ft_get_doorlock_rep_st()
{
    return ft_doorlock_report_st;
}

/* one second detection once */
int ft_doorlock_st_det ()
{
#ifdef FUNC_CAR_38
    static unsigned char dlc_st_last = 0xFF ;
    static unsigned char drp_st_last = 0xFF ;
    static unsigned long long start_time = 0;
    unsigned char dlc_sig_value = 0;
    unsigned char drp_sig_value = 0;
    unsigned char chge_num = 0;

    uint8_t onvalue; 
    unsigned int len = 1;


    st_get(ST_ITEM_KL15_SIG, &onvalue, &len);

    //signal undefined
    if( ( ft_inf == NULL ) || \
            !(ft_inf->vehi.info[FT_VINF_DRIVER_DOOR_LOCK_STATE]) || \
            !(ft_inf->vehi.info[FT_VINF_DOOROPENSW]) || \
            !( ft_inf->vehi.info[FT_VINF_CHARGE] ) )
    {
        //log_e( LOG_FOTON , "dbc not loaded or format error!");
        return 0;
    }

    if( onvalue || 
        ((0 == ft_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_CHARGE])) \
                        && (0 < dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CHARGE])) ) )
    {
        ft_set_doorlock_rep_st(0);
        start_time = 0;
        if( st_get_vir_on(VIRON_DOORLOCK_WAKEUP) )
        {
            log_o( LOG_FOTON , " clean vir on doorlock wakeup " );
            st_clean_vir_on(VIRON_DOORLOCK_WAKEUP);
        }
        return 0;
    }

    //log_o( LOG_FOTON , "do door lock tick" );

    //start tick
    if( (start_time != 0) && ((tm_get_time() - start_time) > 3*60*1000) )//time check
    {
        log_e( LOG_FOTON , "door lock change 3 minte timeout ");
        //3 minte
        start_time = 0;
        ft_set_doorlock_rep_st(0);//clean report status
        st_clean_vir_on(VIRON_DOORLOCK_WAKEUP);
    }

    if( (ft_get_dbc_data_tm_diff( ft_inf->vehi.info[FT_VINF_DRIVER_DOOR_LOCK_STATE] )) == 0 )
    {
        dlc_sig_value = dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_DRIVER_DOOR_LOCK_STATE]);

        if( dlc_st_last == 0xFF)
        {
            log_o( LOG_FOTON ," Door lock state is default");
        }
        else if ( dlc_st_last != dlc_sig_value )
        {
            log_o( LOG_FOTON ," Door lock state is change , old %d --> new %d",dlc_st_last , dlc_sig_value);
            chge_num++;
        }
        dlc_st_last = dlc_sig_value;
    }

    if ( (ft_get_dbc_data_tm_diff( ft_inf->vehi.info[FT_VINF_DOOROPENSW] )) == 0 )
    {
        drp_sig_value = dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_DOOROPENSW]);

        if( drp_st_last == 0xFF)
        {
            log_o( LOG_FOTON ," Door open sw state is default");
        }
        else if( drp_st_last != drp_sig_value)
        {
            log_o( LOG_FOTON ," Door open sw state is change , old %d --> new %d",drp_st_last , drp_sig_value );
            chge_num++;
        }
        drp_st_last = drp_sig_value;
    }

    if( chge_num > 0)
    {
        start_time = tm_get_time();
        ft_set_doorlock_rep_st(1);
        st_set_vir_on(VIRON_DOORLOCK_WAKEUP);
    }
#endif
    return 0;
}

//检查控制器的网络管理是否超时
int ft_nm_check(double* result , unsigned int timeout)
{
    if (ft_inf->trigger_info[FT_CTRL_PEPS_POWERMODE] == 0)
    {
        log_e(LOG_FOTON, "trigger_info index %d not defined in DBC file", FT_CTRL_PEPS_POWERMODE);
        return -1;
    }

    if(ft_get_tm_time() - (dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_PEPS_POWERMODE])) > timeout)
	{
		return -1;
	}

	*result = (dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_PEPS_POWERMODE]));

	return 0;
}

int ft_check_local_event_status(void)
{
    if ((uint8_t)(dbc_get_signal_curr_value(ft_inf->cycle_info[FT_CTRL_VDCU_Local_event]) == 0x01))
    {
        return FT_CTRL_ERROR_LOCAL_WORKING_MODE;
    }
    return FT_CTRL_ERROR_NONE;
}
//检查手刹
int ft_check_parking_status(void)
{
    if ((uint8_t)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_ParkingBrakeSwitch]) == 0x00))
    {
        return FT_CTRL_ERROR_HANDBRAKE_RELEASED;
    }
    return FT_CTRL_ERROR_NONE;
}
int ft_check_operate_status(void)
{
    if ((uint8_t)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VCU_OPERATE_STA]) != 0x02))
    {
        return FT_CTRL_ERROR_COLD_MACHINE_NOT_STARTED;
    }
    return FT_CTRL_ERROR_NONE;
}


//命令执行阶段打冷开启     0x18FFE1C2 冷机启动状态(0x2)，温度设置值
//命令执行阶段远程调控温度 0x18FFE1C2 温度设置值
//命令执行阶段远程除霜     0x18FFE1C2 除霜执行结果(0x2)
//命令执行阶段打冷关闭     0x18FFE1C2 冷机启动状态(0x1)

/*0xff: invalid; other: singal value;*/
uint8_t lcctrl_check_coldstatus_after_cmd(int* typ,  tsp_ctrl_msg* ctrl_ptr)
{
    int8_t temp = ctrl_ptr->other_para.temp;
#if 0
    int8_t defrost = ctrl_ptr->other_para.defrost; // 1：开，2：关
	unsigned int timeout_wait = (unsigned int)ctrl_cmd_type[sm->typ].timeout * 1000;
	if(tm_get_time() - sm->start_time >= timeout_wait)
	{
		return CHECK_NG_TIMEOUT;
	}
#endif

	if(ft_inf == NULL)
	{
		log_e(LOG_FOTON,"dbc not loaded or format error!");
		return -1;
	}

	if(!(ft_inf->trigger_info [FT_CTRL_VCU_OPERATE_STA]) || \
		!(ft_inf->trigger_info[FT_CTRL_VCU_DEFROST_STA]) || \
		!(ft_inf->cycle_info[FT_CTRL_VCU_TEMP_VAL]))
	{
		log_e(LOG_FOTON,"index not included in the dbc");
		return -1;
	}

	switch(*typ)
	{
		case CTRL_OPEN_COLD_MACHINE:
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VCU_OPERATE_STA]) <= 1000) \
            && ((uint8_t)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VCU_OPERATE_STA]) == 0x2)))
            {
                ;
            }
            else
            {
                return FT_CTRL_ERROR_COLD_MACHINE_START_FAILED;
            }

            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->cycle_info[FT_CTRL_VCU_TEMP_VAL]) <= 1000) \
            && ((int)(dbc_get_signal_curr_value(ft_inf->cycle_info[FT_CTRL_VCU_TEMP_VAL]) == (int)temp)))
            //if((int)dbc_get_signal_value(ft_inf->cold_info[FT_CTRL_VCU_TEMP_VAL]) != (int)temp)
            {
                return FT_CTRL_ERROR_NONE;
            }
            else
            {
                return FT_CTRL_ERROR_TEMPERATURE_SET_FAILED;
            }
            break;

		case CTRL_CLOSE_COLD_MACHINE:
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VCU_OPERATE_STA]) <= 1000) \
            && ((uint8_t)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VCU_OPERATE_STA]) == 0x1)))        
          //  if((uint8_t)dbc_get_signal_value(ft_inf->trigger_info[FT_CTRL_VCU_OPERATE_STA]) != 0x1)
            {
                return FT_CTRL_ERROR_NONE;
            }
            else
            {
                return FT_CTRL_ERROR_COLD_MACHINE_START_FAILED;
            }
            break;

		case CTRL_MANUAL_DEFROST:
            if((ft_get_tm_time() - dbc_get_signal_last_uptime(ft_inf->trigger_info[FT_CTRL_VCU_DEFROST_STA]) <= 1000) \
            && ((uint8_t)(dbc_get_signal_curr_value(ft_inf->trigger_info[FT_CTRL_VCU_DEFROST_STA]) == 0x2)))        
            //if((uint8_t)dbc_get_signal_value(ft_inf->trigger_info[FT_CTRL_VCU_DEFROST_STA]) != 0x2)
            {
                return FT_CTRL_ERROR_NONE;
            }
            else
            {
                return FT_CTRL_ERROR_MANUAL_DEFROST_START_FAILED;
            }


			break;
			
		default:
            log_e(LOG_FOTON, "unkonwn type %d", *typ);
			break;
	}
	
	return FT_CTRL_ERROR_NONE;
}

// double get_vehi_speed(void)//车速
// {
//     if (!ft_inf->vehi.info[0])
//     {
//         return 0xffffffff;
//     }
    
//     return dbc_get_signal_curr_value(ft_inf->vehi.info[0]);
// }

double get_vehi_GEAR(void)//档位
{
    if (!ft_inf->vehi.info[FT_VINF_SHIFT])
    {
        return 0xffffffff;
    }
    
    return dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SHIFT]);
}

double get_vehi_charge(void)//充电状态
{
    if (!ft_inf->vehi.info[FT_VINF_CHARGE])
    {
        return 0xffffffff;
    }

    return dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CHARGE]);
}

double get_OTA_VehicleSpeed(void)//车速
{
    if (!ft_inf->vehi.info[FT_VINF_OTA_VehicleSpeed])
    {
        return 0xffffffff;
    }

    return dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_OTA_VehicleSpeed]);
}

double get_OTA_HVConnect_st(void)//高压连接状态
{
    if (!ft_inf->vehi.info[FT_VINF_OTA_HVConnect])
    {
        return 0xffffffff;
    }

    return dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_OTA_HVConnect]);
}

double get_OTA_ParkingBrake(void)//手刹状态
{
    if (!ft_inf->vehi.info[FT_VINF_OTA_ParkingBrakeSwitch])
    {
        return 0xffffffff;
    }

    return dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_OTA_ParkingBrakeSwitch]);
}

double get_OTA_CabAntitheftSts(void)//车身防盗状态
{
    if (!ft_inf->vehi.info[FT_VINF_CabAntitheftSts])
    {
        return 0xffffffff;
    }

    return dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_CabAntitheftSts]);
}

double get_OTA_AmbAirT(void)//环境温度
{
    if (!ft_inf->vehi.info[FT_VINF_AmbAirT])
    {
        return 0xffffffff;
    }

    return dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_AmbAirT]);
}

double get_OTA_SOC(void)//动力电池soc
{
    if (!ft_inf->vehi.info[FT_VINF_SOC])
    {
        return 0xffffffff;
    }

    return dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_SOC]);
}

double get_RDS_sdk_Gears(void)//档位状态
{
    if (!ft_inf->vehi.info[FT_VINF_VBUS_VCU4_St_Gears])
    {
        return 0xffffffff;
    }

    return dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_VBUS_VCU4_St_Gears]);
}

double get_RDS_sdk_VBUS_SOC(void)//动力电池剩余电量
{
    if (!ft_inf->vehi.info[FT_VINF_VBUS_VCU5_N_SOC])
    {
        return 0xffffffff;
    }

    return dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_VBUS_VCU5_N_SOC]);
}

double get_RDS_sdk_DCVolt(void)//动力电池总电压
{
    if (!ft_inf->vehi.info[FT_VINF_VBUS_VCU5_N_DCVoltage])
    {
        return 0xffffffff;
    }

    return dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_VBUS_VCU5_N_DCVoltage]);
}

double get_RDS_sdk_RemoteDiagAuthnResult(void)//远程诊断授权结果
{
    if (!ft_inf->vehi.info[FT_VINF_IVI_RemoteDiagAuthnResult])
    {
        return 0xffffffff;
    }

    return dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_IVI_RemoteDiagAuthnResult]);
}

int ft_get_accpad(double *data)//加速踏板行程值
{
    *data = 0;
    if (ft_inf && ft_inf->vehi.info[FT_VINF_ACCPAD])
    {
        *data = dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_ACCPAD]);
        return 0;
    }
    return 1;
}
int ft_get_brkpad(double *data)//制动踏板状态
{
    *data = 0;
    if (ft_inf && ft_inf->vehi.info[FT_VINF_BRKPAD])
    {
        *data = dbc_get_signal_curr_value(ft_inf->vehi.info[FT_VINF_BRKPAD]);
        return 0;
    }
    return 1;
}
int ft_get_VCU_speed(double *data)//0x214车速C101
{
    *data = 0;
    if (ft_inf && ft_inf->bigdata_warn[0][FT_BWINF_MCUSPEED])
    {
        *data = dbc_get_signal_curr_value(ft_inf->bigdata_warn[0][FT_BWINF_MCUSPEED]);
        return 0;
    }
    return 1;
}

int ft_get_motor_speed(double *data)//0x220 G2002
{
    *data = 0;
    if (ft_inf && ft_inf->motor[0].info[FT_MINF_SPEED])
    {
        *data = dbc_get_signal_curr_value( ft_inf->motor[0].info[FT_MINF_SPEED] );
        return 0;
    }
    return 1;
}

static int shcmd_showbatt(unsigned argc, const char** argv)
{
    if(1 == argc){
        if (argv[0][0] == '0'){
            ft_print_batt_debug_info(ft_inf,0);
        }else if (argv[0][0] == '1'){
            ft_print_batt_debug_info(ft_inf,1);
        }else if (argv[0][0] == '2'){
            ft_print_batt_debug_info(ft_inf,2);
        }else if (argv[0][0] == '3'){
            ft_print_batt_debug_info(ft_inf,3);
        }else if (argv[0][0] == '4'){
            ft_print_batt_basic_info(ft_inf);
        }else{
            shellprintf("unknown parameter:%s\r\n",argv[0]);
        }
    } else {
        shellprintf(" error:showbatt error!(%d)\r\n",argc);
        shellprintf(" usage: showbatt [num]\r\n");
        return SHELL_INVALID_PARAMETER;
    }
    shellprintf("cmd execute completed\r\n");
    return 0;
}
DECLARE_SHCMD(showbatt, "showbatt", "Usage:showbatt <num>\n");