#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include "com_app_def.h"
#include "log_038.h"
#include "list.h"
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
#include "foton_queue.h"
#include "sock_api.h"
#include "udef_cfg_api.h"
#include "gb32960_api.h"
#ifdef FOTON_FULLDATA_ACQ
#include "fda.h"
#endif

#include "can.h"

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
#define FT_MAX_REPORT       2000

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
static list_t     ft_free_lst;
static list_t     ft_realtm_lst;
static list_t     ft_delay_lst;
static list_t     ft_trans_lst;
static list_t     ft_can_sample_lst;
static list_t    *ft_errlst_head;
static int        ft_warnflag;
static int        ft_pendflag;

int 	          ft_is_allow_login = 0;
extern int 	      ft_allow_sleep;

static pthread_mutex_t ft_errmtx;
static pthread_mutex_t ft_datmtx;
static uint16_t ft_datintv;

static int ft_index_r, ft_index_w;
#ifdef FOTON_ZONED_DATA
extern void zd_init(void);
extern void zd_state_shift(void);
#endif
#if defined(FOTON_ZONED_DATA) || defined(FOTON_FULLDATA_ACQ)
static uint32_t g_uptime;
#endif

uint64_t cantag_times;


static uint32_t canid_whitelist[FT_CAN_WHITELIST_NUM] = {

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

static int warn_code[3 * 4][FT_CUSTOM_MAX_WARN_INFO] = {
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
#define GROUP_SIZE(inf)     RDUP_DIV((inf)->batt.cell_cnt, 200)


#define FT_CACHE_PATH   COM_SDCARD_DIR"/foton/"
#define FT_CACHE_SIZE   (1 << 16)
#define FT_CACHE_MASK   (FT_CACHE_SIZE - 1)
#define FT_CACHE_GRADE  6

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
            
            if((tm_get_time() - dbc_get_signal_from_id(sigId)->last_uptime) < FT_CANDAT_TMOUT)
            {
                if(dbc_get_signal_from_id(ftinf->vehi.info[sigId])->value == 0xfffffffe)
                {
                    return 0xfffffffe;
                }

                return (dbc_get_signal_from_id(ftinf->vehi.info[sigId])->value * factor);
            }
            else
            { 
                if(!lastTime)
                {
                    lastTime = dbc_get_signal_from_id(sigId)->last_uptime;
                    msgIdAlive = sigId;
                }
                else
                {
                    if(dbc_get_signal_from_id(sigId)->last_uptime > lastTime)
                    {
                        lastTime = dbc_get_signal_from_id(sigId)->last_uptime;
                        msgIdAlive = sigId;
                    }
                }
            }
        }
    }

    if(!iddef)
    {
        return 0xffffffff; /* return INVALID */
    }

    if(msgIdAlive)
    {
        return (dbc_get_signal_from_id(ftinf->vehi.info[msgIdAlive])->value * factor); /* all signals with valid id timed out */
    }

    log_e(LOG_FOTON, " impossible to get here");
    return 0;
}

static int ft_vehi_info_get_int(ft_info_t *ftinf, int factor, int id0, int id1)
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
    unsigned long long change = 0;

    if ((ft_inf != NULL) && (sig = dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_READY])) != NULL)
    {
        sign_value = sig->value;
        change = sig->last_uptime;
    }
    else
    {
        log_e(LOG_POWERON_DIAG, "FT_VINF_READY is not exist");
        return 0;
    }

    log_i(LOG_POWERON_DIAG,"ready 0x13: %d %lld ",sign_value,change);

    if (sign_value && ((tm_get_time() -change) <= FT_CANDAT_TMOUT))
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

        if (DIAG_EMMC_OK != dev_diag_get_emmc_status())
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

        if (DIAG_EMMC_OK != dev_diag_get_emmc_status())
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

    if (DIAG_EMMC_OK != dev_diag_get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    /* RF_BUG00118-yuzm end-> */

    if ((fd = open(FT_CACHE_PATH"cache_info", O_RDONLY)) < 0)
    {
        log_e(LOG_FOTON, "open cache_info fail");
        *index_r = *index_w = 0;
        return -1;
    }

    if (ft_cache_read(fd, info, 9) != 9 || ft_cache_check_sum(info, 8) != info[8])
    {
        log_e(LOG_FOTON, "read cache_info fail");
        *index_r = *index_w = 0;
        close(fd);
        return -1;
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

    if (DIAG_EMMC_OK != dev_diag_get_emmc_status())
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

    if (ft_index_r == ft_index_w)
    {
        return 0;
    }

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */

    if (DIAG_EMMC_OK != dev_diag_get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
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

    if (DIAG_EMMC_OK != dev_diag_get_emmc_status())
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

    if (DIAG_EMMC_OK != dev_diag_get_emmc_status())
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
        log_i(LOG_FOTON, "write %d data to cache_data", cnt);
        ft_cache_save_info(ft_index_r, ft_index_w);
    }

    close(fd);
    return cnt;
}

static uint32_t ft_data_save_vehi(ft_info_t *ftinf, uint8_t *buf)
{
    uint32_t len = 0, tmp;
    double val;
    static char odo_flag = 0;

    /* data type : vehicle information */
    buf[len++] = FT_DATA_VEHIINFO;

    /* vehicle state */
    if (ftinf->vehi.info[FT_VINF_STATE])
    {
        tmp = dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_STATE])->value;
		if (ftinf->vehi.info[FT_VINF_VCU_FAULT_LEVEL] && dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_VCU_FAULT_LEVEL])->value == 3)
			buf[len++] = 0xfe;
		else
        buf[len++] = ftinf->vehi.state_tbl[tmp] ? ftinf->vehi.state_tbl[tmp] : 0xfe;
    }
    else
    {
        buf[len++] = 0xff;
    }

    /* charge state */
    if (ftinf->vehi.info[FT_VINF_CHARGE])
    {
        tmp = dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_CHARGE])->value;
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
        
        tmp = dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_VEHIMODE])->value;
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
    tmp = ft_vehi_info_get_int(ft_inf, 10, FT_VINF_SPEED, FT_VINF_MSSPEED);
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* odograph, scale 0.1km */
    if(ftinf->vehi.info[FT_VINF_ODO] == 0 && ftinf->vehi.info[FT_VINF_ODO_1] == 0)
    {
        tmp = 0xffffffff;
    }
    else if(ftinf->vehi.info[FT_VINF_ODO] && ftinf->vehi.info[FT_VINF_ODO_1] == 0)
    {
        val = dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_ODO])->value;
        tmp = val;
        odo_flag = FT_VINF_ODO;
    }
    else if(ftinf->vehi.info[FT_VINF_ODO] == 0 && ftinf->vehi.info[FT_VINF_ODO_1])
    {
        val = dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_ODO_1])->value;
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
                    val = dbc_get_signal_from_id(ftinf->vehi.info[odo_flag])->value;
                }
            }
            else
            {
                val = dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_ODO])->value;
                tmp = val;
                odo_flag = FT_VINF_ODO;
            }
        }
        else
        {
            val = dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_ODO_1])->value;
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
    }
    else
    {
        tmp = ft_get_odo_back_value();
    }

    buf[len++] = tmp >> 24;
    buf[len++] = tmp >> 16;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* total voltage, scale 0.1V */
    tmp = ftinf->vehi.info[FT_VINF_VOLTAGE] ?
    ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_VOLTAGE])->value == 0xfffffffe) ? \
         0xfffe : dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_VOLTAGE])->value * 10 ): 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* total CURRENT, scale 0.1A, offset -1000A */
    tmp = ftinf->vehi.info[FT_VINF_CURRENT] ?
    ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_CURRENT])->value == 0xfffffffe) ? \
        0xfffe :  (dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_CURRENT])->value * 10 + 10000)) : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* total SOC */
    tmp = ftinf->vehi.info[FT_VINF_SOC] ?
    ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_SOC])->value == 0xfffffffe) ? \
         0xfe : dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_SOC])->value) : 0xff;
    buf[len++] = tmp;

    /* DCDC state */
    if (ftinf->vehi.info[FT_VINF_DCDC])
    {
        tmp = dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_DCDC])->value;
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

        tmp = dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_SHIFT])->value;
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
            if (dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_DRVIND])->value > 0)
            {
                tmp |= 0x20;
            }
        }
        else if (ftinf->vehi.info[FT_VINF_ACCPEDALST])
        {
            if (dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_ACCPEDALST])->value > 0)
            {
                tmp |= 0x20;
            }
        }

        if (ftinf->vehi.info[FT_VINF_BRKIND])
        {
            if (dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_BRKIND])->value > 0)
            {
                tmp |= 0x10;
            }
        }
        else if (ftinf->vehi.info[FT_VINF_BRKPAD])
        {
            if (dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_BRKPAD])->value > 0)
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

    /* insulation resistance, scale 1k */
    tmp = ftinf->vehi.info[FT_VINF_INSULAT] ?
    ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_INSULAT])->value == 0xfffffffe) ? \
         0xfffe : dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_INSULAT])->value) : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* accelate pad value */
    if(!ftinf->vehi.info[FT_VINF_ACCPAD1])
    {
        tmp = ftinf->vehi.info[FT_VINF_ACCPAD] ?
        ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_ACCPAD])->value == 0xfffffffe) ? \
             0xfe : dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_ACCPAD])->value) : 0xff;
    }
    else
    {
        if(ft_fuelcell_get_dbc_data_tm_diff(ftinf->vehi.info[FT_VINF_ACCPAD1], 3000) == 0xfffffffe)
        {
            tmp = ftinf->vehi.info[FT_VINF_ACCPAD] ?
            ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_ACCPAD])->value == 0xfffffffe) ? \
                 0xfe : dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_ACCPAD])->value) : 0xff;
        }
        else
        {
            tmp = ftinf->vehi.info[FT_VINF_ACCPAD1] ?
            ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_ACCPAD1])->value == 0xfffffffe) ? \
                 0xfe : dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_ACCPAD1])->value) : 0xff;
        }
    }
    buf[len++] = tmp;

    /* break pad value */
    tmp = ftinf->vehi.info[FT_VINF_BRKPAD] ?
    ((dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_BRKPAD])->value == 0xfffffffe) ? \
         0xfe : dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_BRKPAD])->value) : 0xff;
    buf[len++] = tmp;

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
        tmp = dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_ODO])->value * 10;
    }
    else if(ft_inf->vehi.info[FT_VINF_ODO] == 0 && ft_inf->vehi.info[FT_VINF_ODO_1])
    {
        tmp = dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_ODO_1])->value  * 10;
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
                tmp = dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_ODO])->value * 10;
            }
        }
        else
        {
            tmp = dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_ODO_1])->value * 10;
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
    uint32_t len = 0, tmp, i, cells;
    static uint32_t start = 0;

    buf[len++] = FT_DATA_BATTVOLT;
    buf[len++] = 1;
    buf[len++] = 1;

    /* packet voltage, scale 0.1V */
    tmp = ftinf->batt.voltage ?
    ((dbc_get_signal_from_id(ftinf->batt.voltage)->value == 0xfffffffe) ? \
         0xfffe : dbc_get_signal_from_id(ftinf->batt.voltage)->value * 10) : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* packet current, scale 0.1A, offset -1000A */
    tmp = ftinf->batt.current ?
    ((dbc_get_signal_from_id(ftinf->batt.current)->value == 0xfffffffe) ? \
         0xfffe : (dbc_get_signal_from_id(ftinf->batt.current)->value * 10 + 10000)) : 0xffff;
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
        tmp = ftinf->batt.cell[i]?
            (dbc_get_signal_from_id(ftinf->batt.cell[i])->value == 65535 ? 0xffff :
            (dbc_get_signal_from_id(ftinf->batt.cell[i])->value == 0xfffffffe? 0xfffe:
			dbc_get_signal_from_id(ftinf->batt.cell[i])->value * 1000) ): 0xffff ;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
    }

    start = (start + cells) % ftinf->batt.cell_cnt;

    return len;
}
uint32_t ft_data_save_cells(uint8_t *buf)
{
    return ft_data_save_cell(ft_inf, buf);
}

static uint32_t ft_data_save_temp(ft_info_t *ftinf, uint8_t *buf)
{
    uint32_t len = 0, i;

    buf[len++] = FT_DATA_BATTTEMP;
    buf[len++] = 1;
    buf[len++] = 1;

    /* total temp count */
    buf[len++] = ftinf->batt.temp_cnt >> 8;
    buf[len++] = ftinf->batt.temp_cnt;

    for (i = 0; i < ftinf->batt.temp_cnt; i++)
    {
        buf[len++] = ftinf->batt.temp[i]?
			((dbc_get_signal_from_id(ftinf->batt.temp[i])->value == 0xfffffffe) ? \
			0xfe : (uint8_t)(dbc_get_signal_from_id(ftinf->batt.temp[i])->value + 40)):0xff;
    }

    return len;
}
uint32_t ft_data_save_temps(uint8_t* buf)
{
    return ft_data_save_temp(ft_inf, buf);
}

static uint32_t ft_data_save_motor(ft_info_t *ftinf, uint8_t *buf)
{
    uint32_t len = 0, i, tmp, backup;

    buf[len++] = FT_DATA_MOTORINFO; ftinf->motor_cnt = 1; //foton_dynainfo_getval(ftinf, 0, FT_MINF_MCUNUM);
    buf[len++] = ftinf->motor_cnt;

    for (i = 0; i < ftinf->motor_cnt; i++)
    {
        /* motor number */
        //buf[len++] = i + 1;
        buf[len++] = foton_dynainfo_getval(ftinf, i, FT_MINF_MCUSEQ);

        /* motor state */
        backup = i; i = 0;
        if (ftinf->motor[i].info[FT_MINF_STATE])
        {
			uint32_t value_tmp = 0;
            //tmp = dbc_get_signal_from_id(ftinf->motor[i].info[FT_MINF_STATE])->value;
            tmp = foton_dynainfo_getval(ftinf, 0, FT_MINF_STATE);
			value_tmp = (ftinf->vehi.info[FT_VINF_STATE]) ? dbc_get_signal_from_id(ftinf->vehi.info[FT_VINF_STATE])->value:0xff;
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
        i = backup;

        /* MCU temperature */
        tmp = ftinf->motor[i].info[FT_MINF_MCUTMP] ?
        ((foton_dynainfo_getval(ftinf, i, FT_MINF_MCUTMP) == 0xfffffffe) ? \
             0xfe : (foton_dynainfo_getval(ftinf, i, FT_MINF_MCUTMP) + 40)) : 0xff;
        buf[len++] = tmp;

        /* motor speed, offset -20000rpm */
        tmp = ftinf->motor[i].info[FT_MINF_SPEED] ?
        ((foton_dynainfo_getval(ftinf, i, FT_MINF_SPEED) == 0xfffffffe) ? \
             0xfffe : (foton_dynainfo_getval(ftinf, i, FT_MINF_SPEED) + 20000)) : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;

        /* motor torque, scale 0.1Nm, offset -2000Nm */
        tmp = ftinf->motor[i].info[FT_MINF_TORQUE] ?
        ((foton_dynainfo_getval(ftinf, i, FT_MINF_TORQUE) == 0xfffffffe) ? \
            0xfffe : (foton_dynainfo_getval(ftinf, i, FT_MINF_TORQUE) * 10 + 20000)) : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;

        /* motor temperature */
        tmp = ftinf->motor[i].info[FT_MINF_MOTTMP] ?
        ((foton_dynainfo_getval(ftinf, i, FT_MINF_MOTTMP) == 0xfffffffe) ? \
             0xfe : (foton_dynainfo_getval(ftinf, i, FT_MINF_MOTTMP) + 40)) : 0xff;
        buf[len++] = tmp;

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
		if (tm_get_time() <= time)
		{
			if (dbc_get_signal_from_id(id)->last_uptime > 0)
				return 0;
			else
				return 1;
		}
		else
		{
			if ((tm_get_time() - dbc_get_signal_from_id(id)->last_uptime) > time)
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
        if(strstr(dbcpath, "[3]") != 0)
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
uint32_t ft_cell_temp_number(uint8_t *buf)
{
    uint32_t tmp,j,i,len = 0;
    
    tmp = ft_inf->fuelcell.info[FT_FCINF_TOTAL] ? \
    (dbc_get_signal_from_id(ft_inf->fuelcell.info[FT_FCINF_TOTAL])->value) : 0x00;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;
    j = tmp;
    for(i = 0;i < j; i++)
    {
        /*highest temperature of hydrogen system  */
        tmp = ft_inf->fuelcell.temp[i] ? 
        ((dbc_get_signal_from_id(ft_inf->fuelcell.temp[i])->value == 0xfffffffe) ? \
           0xfe : (dbc_get_signal_from_id(ft_inf->fuelcell.temp[i])->value + 40)) : 0xff;
        buf[len++] = tmp;
    }
    return len;
}

static uint32_t ft_data_save_fuelcell(ft_info_t *ftinf, uint8_t *buf)
{
    uint32_t len = 0, tmp = 0,i,j;
    
    /* data type : fuel cell information */
    buf[len++] = 0x03;

    /* fuel cell voltage value */
    tmp = ftinf->fuelcell.info[FT_FCINF_VOLTAGE] ? 
    ((dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_VOLTAGE])->value == 0xfffffffe) ? \
         0xfffe : dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_VOLTAGE])->value*10) : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* fuel cell current value */
    tmp = ftinf->fuelcell.info[FT_FCINF_CURRENT] ?
    ((dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_CURRENT])->value == 0xfffffffe) ? \
         0xfffe : dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_CURRENT])->value*10) : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;    
    
    /* fuel cell consumption rate */
    tmp = ftinf->fuelcell.info[FT_FCINF_RATE] ? 
    ((dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_RATE])->value == 0xfffffffe) ? \
         0xfffe : dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_RATE])->value*100) : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* fuel cell temperature needle number */
    tmp = ftinf->fuelcell.info[FT_FCINF_TOTAL] ? \
    (dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_TOTAL])->value) : 0x00;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;
    //buf[len++] = ftinf->fuelcell.temp_cnt >> 8;
    //buf[len++] = ftinf->fuelcell.temp_cnt;

    j = tmp;
    //for(i = 0;i < ftinf->fuelcell.temp_cnt; i++)
    for(i = 0;i < j; i++)
    {
        /*highest temperature of hydrogen system  */
        tmp = ftinf->fuelcell.temp[i] ? 
        ((dbc_get_signal_from_id(ftinf->fuelcell.temp[i])->value == 0xfffffffe) ? \
           0xfe : (dbc_get_signal_from_id(ftinf->fuelcell.temp[i])->value + 40)) : 0xff;
        buf[len++] = tmp;
    }
    
    /* highest temperature of hydrogen system  */
    tmp = ftinf->fuelcell.info[FT_FCINF_MAXTEMP] ? 
    ((dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_MAXTEMP])->value == 0xfffffffe) ? \
           0xfffe : (dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_MAXTEMP])->value *10 + 400)) : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /*the ID of highest temperature of hydrogen system  */
    tmp = ftinf->fuelcell.info[FT_FCINF_MAXTEMPID] ? 
    ((dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_MAXTEMPID])->value == 0xfffffffe) ? \
         0xfe : dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_MAXTEMPID])->value) : 0xff;
    buf[len++] = tmp;

    /* highest hydrogen rate  */
    tmp = ftinf->fuelcell.info[FT_FCINF_MAXCCTT] ?
    ((dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_MAXCCTT])->value == 0xfffffffe) ? \
         0xfffe : dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_MAXCCTT])->value ) : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* the ID of highest hydrogen rate  */
    tmp = ftinf->fuelcell.info[FT_FCINF_MAXCCTTID] ? 
    ((dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_MAXCCTTID])->value == 0xfffffffe) ? \
         0xfe : dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_MAXCCTTID])->value) : 0xff;
    buf[len++] = tmp;

    /*highest pressure of hydrogen system  */
    tmp = ftinf->fuelcell.info[FT_FCINF_MAXPRES] ? 
    ((dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_MAXPRES])->value == 0xfffffffe) ? \
         0xfffe : dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_MAXPRES])->value*10) : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /*the ID of highest pressure of hydrogen system  */
    tmp = ftinf->fuelcell.info[FT_FCINF_MAXPRESID] ? 
    ((dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_MAXPRESID])->value == 0xfffffffe) ? \
         0xfe : dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_MAXPRESID])->value) : 0xff;
    buf[len++] = tmp;

    /* High voltage DCDC state */
    if (ftinf->fuelcell.info[FT_FCINF_HVDCDC])
    {
        tmp = dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_HVDCDC])->value;
        buf[len++] = ftinf->fuelcell.hvdcdc[tmp] ? ftinf->fuelcell.hvdcdc[tmp] : 0xfe;
    }
    else
    {
        buf[len++] = 0xff;
    }

    return len;
}

static uint32_t ft_data_save_extr(ft_info_t *ftinf, uint8_t *buf)
{
    uint32_t len = 0, i=0, tmpv =0, tmpi =0;
    uint32_t maxvid = 0, maxtid = 0, minvid = 0, mintid = 0;
    double maxv =0, maxt =0, minv =0, mint =0;
    static uint32_t packnum = 0;

    maxvid = maxtid = minvid = mintid = 1;
    maxv = minv = ftinf->batt.cell_cnt > 0 ? dbc_get_signal_from_id(ftinf->batt.cell[0])->value : 0;
    maxt = mint = ftinf->batt.temp_cnt > 0 ? dbc_get_signal_from_id(ftinf->batt.temp[0])->value : 0;

    for (i = 0; i < ftinf->batt.cell_cnt; i++)
    {
        double value = dbc_get_signal_from_id(ftinf->batt.cell[i])->value;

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
        double value = dbc_get_signal_from_id(ftinf->batt.temp[i])->value;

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
        maxvid = dbc_get_signal_from_id(ftinf->extr[FT_XINF_MAXVCID])->value;
    }

    if (ftinf->extr[FT_XINF_MAXV])
    {
        maxv = dbc_get_signal_from_id(ftinf->extr[FT_XINF_MAXV])->value;
    }

    if (ftinf->extr[FT_XINF_MAXTCID])
    {
        maxtid = dbc_get_signal_from_id(ftinf->extr[FT_XINF_MAXTCID])->value;
    }

    if (ftinf->extr[FT_XINF_MAXT])
    {
        maxt = dbc_get_signal_from_id(ftinf->extr[FT_XINF_MAXT])->value;
    }

    if (ftinf->extr[FT_XINF_MINVCID])
    {
        minvid = dbc_get_signal_from_id(ftinf->extr[FT_XINF_MINVCID])->value;
    }

    if (ftinf->extr[FT_XINF_MINV])
    {
        minv = dbc_get_signal_from_id(ftinf->extr[FT_XINF_MINV])->value;
    }

    if (ftinf->extr[FT_XINF_MINTCID])
    {
        mintid = dbc_get_signal_from_id(ftinf->extr[FT_XINF_MINTCID])->value;
    }

    if (ftinf->extr[FT_XINF_MINT])
    {
        mint = dbc_get_signal_from_id(ftinf->extr[FT_XINF_MINT])->value;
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
    
    for (i = 0; i < 3; i++)
    {
        for (j = 0; j < 32; j++)
        {
            if (ftinf->warn[i][j] && 
            ((dbc_get_signal_from_id(ftinf->warn[i][j])->value && (dbc_get_signal_from_id(ftinf->warn[i][j])->value != 0xfffffffe)) || 
            (ftinf->warn[3][j] && 
            (dbc_get_signal_from_id(ftinf->warn[3][j])->value && (dbc_get_signal_from_id(ftinf->warn[3][j])->value != 0xfffffffe)))))
            // index 3,as a relevance channel,if the is two canid used for on warning
            {
                warnbit |= 1 << j;
                warnlvl  = i + 1;
                if(warnlvl > maxWarnlvl)
                {
                    maxWarnlvl = warnlvl;
                }
            }
        }
    }

    if (ftinf->warntest)
    {
        warnbit |= 1;
        warnlvl  = 3;
    }

    buf[len++] = FT_DATA_WARNNING;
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
                
                if(sigId && dbc_get_signal_from_id(sigId)->value && (dbc_get_signal_from_id(sigId)->value != 0xfffffffe))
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
        tmp = dbc_get_signal_from_id(ftinf->engin.info[FT_EINF_STATE])->value;
        buf[len++] = ftinf->engin.state_tbl[tmp] ? ftinf->engin.state_tbl[tmp] : 0xff;
    }
    else
    {
        buf[len++] = 0xff;
    }

    /* engine speed, scale 1rpm */
    tmp = ftinf->engin.info[FT_EINF_SPEED] ?
          dbc_get_signal_from_id(ftinf->engin.info[FT_EINF_SPEED])->value : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* fule rate, scale 0.01L/100km */
    tmp = ftinf->engin.info[FT_EINF_FUELRATE] ?
          dbc_get_signal_from_id(ftinf->engin.info[FT_EINF_FUELRATE])->value * 100 : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    return len;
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
    if (gps_get_fix_status() == 2)
    {
        gps_get_snap(&gpsdata);
        longitudeBak = ft_data_gpsconv(gpsdata.longitude);
        latitudeBak  = ft_data_gpsconv(gpsdata.latitude);
        buf[len++]   = (gpsdata.is_north ? 0 : 0x02) | (gpsdata.is_east ? 0 : 0x04);
    }
    else
    {
        buf[len++] = 0x01;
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
static uint32_t ft_data_fuelcell_data(ft_info_t *ftinf, uint8_t *buf)
{
    unsigned int full_Cartype = 0,full_SigSta[5];
    uint32_t len = 0, tmp = 0,i,j;
    static uint32_t last_a = 0, last_b = 0, last_c = 10000, last_d = 0, last_e = 10000;
    static unsigned int cnt[5] = {0};

    full_Cartype = fuelcell_carstype();
    if(full_Cartype)
    {
        buf[len++] = 0x30;
        buf[len++] = 0x00;
        buf[len++] = 0x09;

        for(j = FT_FCINF_STACKTEMP; j <= FT_FCINF_HCPCUR; j++)
        {
            if(ft_fuelcell_get_dbc_data_tm_diff(ftinf->fuelcell.info[j], FT_FUELCELL_TMOUT) != 0xfffffffe)
            {
                full_SigSta[j-FT_FCINF_STACKTEMP] = 1;
                cnt[j-FT_FCINF_STACKTEMP] = 0;
            }
            else
                full_SigSta[j-FT_FCINF_STACKTEMP] = 0;
        }
        
        /* stack temperature */ //A
        if(full_SigSta[0] == 1)
        {
            tmp = ftinf->fuelcell.info[FT_FCINF_STACKTEMP] ? 
            ((ft_fuelcell_get_dbc_data_tm_diff(ftinf->fuelcell.info[FT_FCINF_STACKTEMP], FT_FUELCELL_TMOUT) == 0xfffffffe) ? \
            0 : (dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_STACKTEMP])->value  == 0xfffffffe ? \
            0xfe : dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_STACKTEMP])->value + 40)) : 0xff;
            buf[len++] = tmp;
            last_a = tmp;
        }
        else
        {
            cnt[0]++;
            buf[len++] = last_a;
            if(cnt[0] > 30)
            {
                last_a = 0;
            }
        }

        /* AIR COMPRESSOR VOLTAGE */ //B
        if(full_SigSta[1] == 1)
        {
            tmp = ftinf->fuelcell.info[FT_FCINF_AIRVOL] ? 
            ((ft_fuelcell_get_dbc_data_tm_diff(ftinf->fuelcell.info[FT_FCINF_AIRVOL], FT_FUELCELL_TMOUT) == 0xfffffffe) ? \
            0 : (dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_AIRVOL])->value  == 0xfffffffe ? \
            0xfffe : dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_AIRVOL])->value * 10)) : 0xffff;
            buf[len++] = tmp >> 8;
            buf[len++] = tmp;
            last_b = tmp;
        }
        else
        {
            cnt[1]++;
            buf[len++] = last_b >> 8;
            buf[len++] = last_b;
            if(cnt[1] > 30)
            {
                last_b = 0;
            }
        }

        /* AIR COMPRESSOR CURRENT */ //C
        if(full_SigSta[2] == 1)
        {
            tmp = ftinf->fuelcell.info[FT_FCINF_AIRCUR] ? 
            ((ft_fuelcell_get_dbc_data_tm_diff(ftinf->fuelcell.info[FT_FCINF_AIRCUR], FT_FUELCELL_TMOUT) == 0xfffffffe) ? \
            10000 : (dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_AIRCUR])->value  == 0xfffffffe ? \
            0xfffe : dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_AIRCUR])->value * 10 + 10000)) : 0xffff;
            buf[len++] = tmp >> 8;
            buf[len++] = tmp;
            last_c = tmp;
        }
        else
        {
            cnt[2]++;
            buf[len++] = last_c >> 8;
            buf[len++] = last_c;
            if(cnt[2] > 30)
            {
                last_c = 10000;
            }
        }

        /* hydrogen criculating pump voltage */ //D
        if(full_SigSta[3] == 1)
        {
            tmp = ftinf->fuelcell.info[FT_FCINF_HCPVOL] ? 
            ((ft_fuelcell_get_dbc_data_tm_diff(ftinf->fuelcell.info[FT_FCINF_HCPVOL], FT_FUELCELL_TMOUT) == 0xfffffffe) ? \
            0 : (dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_HCPVOL])->value  == 0xfffffffe ? \
            0xfffe : dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_HCPVOL])->value * 10)) : 0xffff;
            buf[len++] = tmp >> 8;
            buf[len++] = tmp;
            last_d = tmp;
        }
        else
        {
            cnt[3]++;
            buf[len++] = last_d >> 8;
            buf[len++] = last_d;
            if(cnt[3] > 30)
            {
                last_d = 0;
            }
        }

        /* hydrogen criculating pump current */ //E
        if(full_SigSta[4] == 1)
        {
            tmp = ftinf->fuelcell.info[FT_FCINF_HCPCUR] ? 
            ((ft_fuelcell_get_dbc_data_tm_diff(ftinf->fuelcell.info[FT_FCINF_HCPCUR], FT_FUELCELL_TMOUT) == 0xfffffffe) ? \
            10000 : (dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_HCPCUR])->value  == 0xfffffffe ? \
            0xfffe : dbc_get_signal_from_id(ftinf->fuelcell.info[FT_FCINF_HCPCUR])->value * 10 + 10000)) : 0xffff;
            buf[len++] = tmp >> 8;
            buf[len++] = tmp;
            last_e = tmp;
        }
        else
        {
            cnt[4]++;
            buf[len++] = last_e >> 8;
            buf[len++] = last_e;
            if(cnt[4] > 30)
            {
                last_e = 10000;
            }
        }
    }
    return len;
}

static uint32_t ft_data_save_all(ft_info_t *ftinf, uint8_t *buf, uint32_t uptime,uint8_t* gb_data,uint32_t* gb_len,uint32_t gb_flag)
{
    uint32_t len = 0,fuel_data = 0;
    RTCTIME time;

    can_get_time(uptime, &time);

    buf[len++] = time.year - 2000;
    buf[len++] = time.mon;
    buf[len++] = time.mday;
    buf[len++] = time.hour;
    buf[len++] = time.min;
    buf[len++] = time.sec;
    printf(" --- %02x, %02x, %02x, %02x, %02x, %02x \n", time.year - 2000, time.mon, time.mday, time.hour, time.min, time.sec);

    len += ft_data_save_vehi(ftinf, buf + len);

    if (ftinf->vehi.vehi_type == FT_VEHITYPE_ELECT ||
        ftinf->vehi.vehi_type == FT_VEHITYPE_HYBIRD)
    {
        uint8_t  fuelcell;
        uint32_t paralen = sizeof(fuelcell);

        len += ft_data_save_motor(ftinf, buf + len);
        if(0 == cfg_get_para(CFG_ITEM_FUELCELL, &fuelcell, &paralen) && fuelcell)
        {
            len += ft_data_save_fuelcell(ftinf, buf + len);
            fuel_data = 1;
        }
        len += ft_data_save_cell(ftinf, buf + len);
        len += ft_data_save_temp(ftinf, buf + len);
        len += ft_data_save_extr(ftinf, buf + len);
    }

    if (ftinf->vehi.vehi_type == FT_VEHITYPE_GASFUEL ||
        ftinf->vehi.vehi_type == FT_VEHITYPE_HYBIRD)
    {
        len += ft_data_save_engin(ftinf, buf + len);
    }

    len += ft_data_save_gps(ftinf, buf + len);
    len += ft_data_save_warn(ftinf, buf + len);

    if(fuel_data == 1)
    {
        len +=ft_data_fuelcell_data(ftinf, buf + len);
    }
    if(gb_flag && gb_data != NULL && gb_len != NULL)
    {
        memcpy(gb_data,buf,len);
        *gb_len = len;
    }
	
    return len;
}

unsigned char ft_warn_exist = 0;

void ft_data_syn_link(unsigned char* data,unsigned int length,unsigned int req)
{
#if 0
    gb_zk_data_in(data,length,req);
    gb_0_zk_data_in(data,length,req);
    gb_1_zk_data_in(data,length,req);
#endif
}
static void ft_data_save_realtm(ft_info_t *ftinf, uint32_t uptime)
{
    int i;

    uint8_t link_data[1024];
    uint32_t link_length = 0;

    DAT_LOCK();

    for (i = 0; i < GROUP_SIZE(ftinf); i++)
    {
        ft_pack_t *rpt;
        list_t *node;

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
    uint8_t link_data[1024];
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

static int ft_data_parse_surfix(ft_info_t *ftinf, int sigid, const char *sfx)
{
    uint32_t gbtype, gbindex;

    assert(sigid > 0 && sfx != NULL);

    if (2 != sscanf(sfx, "G%1x%3x", &gbtype, &gbindex))
    {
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
            if ((gbindex >> 8) >= FT_MAX_MOTOR)
            {
                log_e(LOG_FOTON, "motor ID over %d! ", gbindex >> 8);
                break;
            }

            if ((gbindex & 0xff) >= FT_MAX_MOTOR_INFO)
            {
                log_e(LOG_FOTON, "motor info over %d! ", gbindex & 0xff);
                break;
            }

            ftinf->motor[gbindex >> 8].info[gbindex & 0xff] = sigid;

            if ((gbindex >> 8) + 1 > ftinf->motor_cnt)
            {
                ftinf->motor_cnt = (gbindex >> 8) + 1;
            }

            break;
            
        case FT_DATA_FUELCELL:
        {
            if(FT_FCINF_CURRENT == gbindex)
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
                if ((gbindex & 0xf) >= FT_FCINF_MAX)
                {
                    log_e(LOG_FOTON, "fuel cell info over %d! ", gbindex & 0xf);
                    break;
                }
                ftinf->fuelcell.info[gbindex & 0xf] = sigid;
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

            break;

        case FT_DATA_BATTTEMP:
            if ((gbindex >> 8) >= 1)
            {
                log_e(LOG_FOTON, "battery number over %d! ", gbindex >> 8);
            }
            else if ((gbindex & 0xff) >= FT_MAX_PACK_TEMP)
            {
                log_e(LOG_FOTON, "battery temperature count over %d! ", gbindex & 0xff);
            }
            else if (ftinf->batt.temp[gbindex & 0xff] == 0)
            {
                ftinf->batt.temp[gbindex & 0xff] = sigid;
                ftinf->batt.temp_cnt++;
                ftinf->adapter[FT_ADAPT_TEMPS].def_val++;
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

    if (ret != 0)
    {
        log_o(LOG_FOTON, "get adaptive cfg failed, ret:0x%08x", ret);
        memset(value, 0, sizeof(value));
        ret = rds_update_once(RDS_ADAPTIVE_CFG, (unsigned char *) value, sizeof(value));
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
            else
            {
                ft_inf->batt.temp_cnt = 
                    value[i] > ft_inf->adapter[i].def_val ? ft_inf->adapter[i].def_val : value[i];
            }
        }
        else
        {
            ft_inf->adapter[i].flg = FT_INITIAL;
        }
    }
}

static void ft_adapt_value_check(int sigid)
{
	uint32_t temp_val;
	if (!ft_inf)
    {
        return;
    }

    RTCTIME *time;
    int i, ret, is_save = 0;
	if(sigid > 0)
    	 temp_val = (uint32_t)dbc_get_signal_value(sigid);
	else
		return;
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
                    else        // FT_ADAPT_TEMPS
                    {
                        ft_inf->batt.temp_cnt = ft_inf->adapter[i].cfg_val = temp_val;
                    }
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
                else     // FT_ADAPT_TEMPS
                {
                    ft_inf->batt.temp_cnt = ft_inf->adapter[i].cfg_val = temp_value;
                }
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

static void ft_shell_adapt_show(int argc, const char **argv)
{
    int i;
    RTCTIME *time;
    dbc_lock();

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
        foton_dynainfo_dumpall(ft_inf);
    }
    dbc_unlock();
}

static int L5_cancat;
static void ft_data_periodic(ft_info_t *ftinf, int intv, uint32_t uptime);
static int ft_get_dbc_data_tm_diff(int id);

static int dbccb_ft_data_dbc_cb(int event, long arg1, long arg2)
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
                        dbc_set_signal_flag(ft_inf->warn[2][i], ft_warnflag);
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
            if (ft_inf &&
                dbc_test_signal_flag((int)arg1, ft_warnflag, 0) &&
                (dbc_get_signal_lastval((int)arg1) == 0 || dbc_get_signal_lastval((int)arg1) == 0xfffffffe) &&
                dbc_get_signal_value((int)arg1) != 0 &&
                dbc_get_signal_value((int)arg1) != 0xfffffffe)
            {
                log_e(LOG_FOTON, "warnning triggered (%d)(%lf)(%lf)", dbc_test_signal_flag((int)arg1, ft_warnflag, 0), dbc_get_signal_lastval((int)arg1), dbc_get_signal_value((int)arg1));
                ft_inf->warntrig = 1;
            }

            ft_adapt_value_check((int)arg1);
            break;

        case DBC_EVENT_CANTAG:
            {
                static uint64_t s_time = 0;
                uint64_t cur_time;
                uint8_t  oneSec = 0;
                int i;

                cur_time = *((uint64_t *)arg1);
                if (0 == s_time)
                {
                    s_time = cur_time;
                    INFOR("s_time is 0,get uptime:%" PRIu64, s_time);
                }
                // INFOR("canact:%u,g6_inf:%p,current_time:%llu,s_time:%llu!",canact,g6_inf,current_time,s_time);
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
                	uint8_t onvalue; 
					unsigned int len = 1;

				    st_get(ST_ITEM_KL15_SIG, &onvalue, &len);
                    //ERROR(" uptime:%llu, on:%u ", s_time, onvalue);
                    
					if((((0 == ft_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_CHARGE]))
                        && (0 < dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_CHARGE])->value))
                        || onvalue ) && L5_cancat)
					{
						ft_is_allow_login = 1;
						ft_allow_sleep = 0;
						ft_data_periodic(ft_inf, ft_datintv, s_time);
					}
					else
					{
						ft_is_allow_login = 0;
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
                }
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

#if 0
    if(foton_dynainfo_determined() <= 0)
    {
        log_e(LOG_FOTON, " skip (due to foton_dynainfo not determined)");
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
    else if((tm_get_time() - dbc_get_signal_from_id(id)->last_uptime) > FT_CANDAT_TMOUT)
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
        if(0 < dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_CHARGE])->value)
        {
            return 1;
        }
    }
    return 0;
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

                    return tcom_send_msg(&msg, &network);
                    
                    ERROR(" L5 cell network state:%u", network);
                    break;
                }
            }
            break;

        case CANEV_DEACTIVE:
            L5_cancat = 0;
			//ft_is_allow_login = 0;
            ft_data_clear_error();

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
                CAN_MSG tagMsg;
                uint64_t cur_time;

                cur_time = *((uint64_t *)arg1);
                cantag_times = cur_time;
            }
            break;
            
        case CANEV_DATA:
            {
 #if 0
                static int counter = 0;
                int i;
                CAN_MSG *msg = (CAN_MSG *)arg1;

                while ( ft_inf && arg2--)
                {
#if defined(FOTON_ZONED_DATA) || defined(FOTON_FULLDATA_ACQ)
                    if(msg->msgid == 0x18FF12EF && msg->port == 1){
                        //printf("(%u,%02x,%02x)\n", msg->uptime, msg->Data[1], msg->Data[7]);
                    }

                    if (msg->type == 'T'){
                        g_uptime = msg->uptime;
#ifdef FOTON_ZONED_DATA
                        zd_state_shift();
#endif
                    }
#endif

#ifdef FOTON_FULLDATA_ACQ
                    if (msg->type == 'T' || msg->type == 'C' || msg->type == 'O'){
                        if(fda_candata_stoplogic(msg, sizeof(CAN_MSG)) == RET_ACCEPT){
                            fda_candata_inject(msg, sizeof(CAN_MSG));
                        }
                    }
#endif

                    if (msg->type == 'T' && ++counter == 100)
                    {
                    	uint8_t onvalue; 
						unsigned int len = 1;
                        counter = 0;

					    st_get(ST_ITEM_KL15_SIG, &onvalue, &len);

						if(onvalue)
						{
                            foton_dynainfo_switchON();
                            foton_dynainfo_chk(ft_inf);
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

						if((((0 == ft_get_dbc_data_tm_diff(ft_inf->vehi.info[FT_VINF_CHARGE]))
                            && (0 < dbc_get_signal_from_id(ft_inf->vehi.info[FT_VINF_CHARGE])->value))
                            || onvalue )&& L5_cancat )
						{
							ft_is_allow_login = 1;
							ft_allow_sleep = 0;
							ft_data_periodic(ft_inf, ft_datintv, msg->uptime);
						}
						else
						{
							ft_is_allow_login = 0;
							//continue;
//							log_e(LOG_FOTON, "aaa");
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
//                          log_e(LOG_FOTON, "aaa try lock %d",i-1);
						}
						
                        
                    }
                    else
                    {
                        if((msg->type == 'C') && (msg->port == 1))
                        {
                        	for(i = 0;i < FT_CAN_WHITELIST_NUM; i++ )
                        	{
                        		if(msg->MsgID == canid_whitelist[i])
                        		{
                        			can_sample_run(msg);
									break;
                        		}
                        	}   
                        }
                        if (msg->type == 'C')
                        {
                            #if 0
                            if (msg->MsgID == 0x213) //0x18FFDF17
                            {
                                uint8_t charge_flag = 0;
                                extern unsigned char g_remote_diag_charge_flag;
                                charge_flag = (msg->Data[7] & 0xC0) >> 6;
                                if ((1 == charge_flag) || (3 == charge_flag))
                                {
                                    if (g_remote_diag_charge_flag != 1)
                                    {
                                        g_remote_diag_charge_flag = 1;
                                    }
                                }
                                else
                                {
                                    if (g_remote_diag_charge_flag != 0)
                                    {
                                        g_remote_diag_charge_flag = 0;
                                    }
                                }
                            }
                            #endif
                            
                            //add for ft_battcode
                            ft_set_battcode(msg);
                        }
                        if((msg->type == 'C') && (msg->port == 2))
                        {
                            if(msg->msgid == 0x18FEC1EE || msg->MsgID == 0x431\
                                  || msg->MsgID == 0x470 || msg->MsgID == 0x331)
                            {
                                uint8_t onvalue;
                                unsigned int len = 1;
                                st_get(ST_ITEM_KL15_SIG, &onvalue, &len);
                                if(onvalue)
                                {
                                    ft_set_odo_flag(1);
                                }
                            }
                        }

                    }

                    msg++;
                }
#endif
                break;
            }

        default:
            break;
    }

    return;
}

DECLARE_CANCB(ft_data_can_cb);


#include "foton_disp.h"

static int ft_shell_dumpgb(int argc, const char **argv)
{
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
                shellprintf(" [�����Ϣ-%d]\r\n", i + 1);
                ft_disp_minf(&ft_inf->motor[i]);
            }

            shellprintf(" [ȼ�ϵ����Ϣ]\r\n");
            ft_disp_finf(&ft_inf->fuelcell);

            shellprintf(" [�����Ϣ]\r\n");
            ft_disp_binf(&ft_inf->batt);
            shellprintf(" [��ֵ��Ϣ]  (���ȫ��δ���壬�����ն˼���)\r\n");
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
    return 0;
}

static int ft_shell_dumpgbcustom(int argc, const char **argv)
{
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
    if (1 != argc || 1 != sscanf(argv[0],"%s",buf))
    {
        shellprintf(" usage: smssend xxxxxx\r\n");
        return -1;
    }
    return ft_send_sms(buf , strlen((const char *)buf),0);
}



static int ft_shell_testwarning(int argc, const const char **argv)
{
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

                if (ft_cache_load_info(&ft_index_r, &ft_index_w) != 0)
                {
                    log_e(LOG_FOTON, "load cache_info fail");
                }

                ft_warnflag = dbc_request_flag();
                //ret |= dbc_register_callback(ft_data_dbc_cb);
                //ret |= can_register_callback(ft_data_can_cb);
                ret |= shell_cmd_register("ftdump", ft_shell_dumpgb, "show FOTON signals information");
                ret |= shell_cmd_register("ftdumpcustom", ft_shell_dumpgbcustom, "show FOTON custom fault");
                ret |= shell_cmd_register("ftsetintv", ft_shell_setintv, "set FOTON report period");
                ret |= shell_cmd_register("fttestwarn", ft_shell_testwarning, "test FOTON warnning");
                ret |= shell_cmd_register_ex("ftadp", NULL, ft_shell_adapt_show, "show FOTON adaptive variable");
                //ret |= shell_cmd_register_ex("smssend",NULL,ft_shell_sms_send,"short message send test");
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
        if (list_empty(&ft_delay_lst))
        {
            ft_cache_load();
        }

        node = ft_emerg ? list_get_last(&ft_delay_lst) : list_get_first(&ft_delay_lst);
    }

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
void can_sample_data_pack(uint8_t i, int pack_num, int file_pack_num, int file_pack_remain,int can_data_len,ft_stat_t *state)
{
    int j;
    int len=0;
    uint8_t buf[20000];
    int res;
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
                    res = socks_send(state->socket, buf, len, NULL);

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
#endif

#if defined(FOTON_ZONED_DATA) || defined(FOTON_FULLDATA_ACQ)
uint32_t ft_get_cantag_uptime(void)
{
    return g_uptime;
}
#endif


