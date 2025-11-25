#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <stdbool.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <pthread.h>
#include <inttypes.h>
#include "predef.h"
#include "init.h"
#include "lock.h"
#include "systime.h"
#include "error.h"
#include "log.h"
#include "shell.h"
#include "can.h"
#include "param.h"
#include "sock.h"
#include "gb32960.h"
#include "emmc.h"
#include "rtc.h"
#include "gb_disp.h"
#include "dir.h"
#include "systime.h"
#include "commonapi/ModuleGNSSClientImpl.h"
#include "cfg_api.h"
#include "gps_api.h"
#include "can_api.h"
#include "dbc.h"

/* GB32960 information structure */
typedef struct _gb_info_t
{
    gb_vehi_t vehi;
    gb_motor_t motor[GB_MAX_MOTOR];
    uint32_t motor_cnt;
    gb_fuelcell_t fuelcell;
    gb_engin_t engin;
    gb_batt_t batt;
    unsigned warn[4][GB_MAX_WARN_INFO]; //index 3,as a relevance channel
    unsigned extr[GB_MAX_EXTR_INFO];
    unsigned define [GB_MAX_DIFINE];
    uint64_t timestamps;
    int trigmsg;
    int warnlev;
    //int extr_sigid;
    int warntrig;
    int warntest;
    char bat_code[64];
    struct _gb_info_t *next;
} gb_info_t;

static gb_info_t gb_infmem[2] = {{.next = &gb_infmem[1]}, {.next = &gb_infmem[0]}};
static gb_info_t *gb_inf = NULL;
static gb_pack_t gb_datamem[GB_MAX_REPORT];
// static gb_pack_t gb_errmem[(GB_MAX_PACK_CELL + 199) / 200 * 30];
static gb_pack_t gb_errmem[30];
static list_t gb_free_lst;
static list_t gb_realtm_lst;
static list_t gb_delay_lst;
static list_t gb_trans_lst;
static list_t *gb_errlst_head = NULL;
static int gb_pendflag;
static uint16_t gb_datintv;
static uint8_t gb_dat_save;
static uint8_t gearpos_tbl_use_flag = 0;

// /*  */
// static struct
// {
//     int isValid;
//     uint32_t longitude;
//     uint32_t latitude;
//     uint32_t isNorth;
//     uint32_t isEast;
// } gbDataPosition = {0};

/* tmp define,in protocol.h file */
#define RDUP_DIV2(v, d) (((v) + (d)-1) / (d))

#define GROUP_SIZE(inf) (get_gb_version() == GB_VERSION_2025 ? 1 : RDUP_DIV2((inf)->batt.cell_cnt, 200))


static pthread_mutex_t gb_errmtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t gb_datmtx = PTHREAD_MUTEX_INITIALIZER;
#define ERR_LOCK()      pthread_mutex_lock(&gb_errmtx)
#define ERR_UNLOCK()    pthread_mutex_unlock(&gb_errmtx)
#define DAT_LOCK()      pthread_mutex_lock(&gb_datmtx)
#define DAT_UNLOCK()    pthread_mutex_unlock(&gb_datmtx)


#define GB_CACHE_PATH "/mnt/sdcard/gbcache/"
#define GB_CACHE_GRADE  5
static unsigned int gb_index_r = 0, gb_index_w = 0;
uint32_t gb_cache_size = 0;

static pthread_mutex_t gb_cache_mtx = PTHREAD_MUTEX_INITIALIZER;
static uint8_t gb_index_get_flag = 1;
#define CACHE_LOCK()      pthread_mutex_lock(&gb_cache_mtx)
#define CACHE_UNLOCK()    pthread_mutex_unlock(&gb_cache_mtx)
static uint8_t gb_save_dat = 0;
static uint8_t  gb_rptflag = 0;

static int canact = 0;

extern uint32_t ft_data_save_motors(uint8_t *buf);
extern uint32_t ft_data_save_cells(uint8_t *buf);
extern uint32_t ft_data_save_temps(uint8_t* buf);
extern uint32_t ft_cell_temp_number(uint8_t *buf);
extern uint32_t ft_sign_data_save(uint8_t* buf,uint32_t buf_len,uint8_t* inbuf);

DECLARE_DBCFLAG(gb_warn);

int 
gb_data_dbc_is_load(void)
{
    return (NULL == gb_inf) ? 0 : 1;
}

int gb_set_wake_stamptimes(void)
{
    if(gb_inf)
	{
    	gb_inf->timestamps = time_msec();
	    INFOR("set wakeup times: %lld",gb_inf->timestamps);
    }
	return 0;
}


/****************************************************************
 * function:     gb_cache_check_sum
 * description:  calculate checksum
 * input:        data,
 *               len,data len
 * output:       none
 * return:       int,checksum
 ****************************************************************/
static int gb_cache_check_sum(uint8_t *data, int len)
{
    uint8_t cs = 0;

    while (len--)
    {
        cs ^= *data++;
    }

    return cs;
}

/****************************************************************
 * function:     gb_cache_read
 * description:  data cache read
 * input:        fd,file descriptor
 *               len,read data len
 * output:       buf
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int gb_cache_read(int fd, uint8_t *buf, int len)
{
    int rlen = 0;
    int ret;

    while (rlen < len)
    {
    #if 0
        if (dev_diag_emmc_get_format_flag())
        {
            return -2; //formatting
        }
    #endif

        //int ret = read(fd, buf + rlen, len - rlen);
        ret = read(fd, buf + rlen, len - rlen);
        if (ret < 0)
        {
            ERROR("Fail to read:%d",ret);
            return -1;
        }

        if (0 == ret)
        {
            break;
        }

        rlen += ret;
    }

    return rlen;
}

/****************************************************************
 * function:     gb_cache_load_info
 * description:  load data cache information
 * input:        none
 * output:       index_r : cache read index
 *               index_w : cache write index
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int 
gb_cache_load_info(unsigned int *index_r,unsigned int *index_w)
{

    uint8_t info[9];
    int fd;

    DEBUG("start to load cache info from file");

    if(gb_get_emmc_status() != EMMC_ST_OK)
    {
        DEBUG("emmc status error!");
        return -1;
    }
    
    if(!dir_exists(GB_CACHE_PATH))
    {
        INFOR("xcall dir not exists,create dir");
        if(dir_make_path(GB_CACHE_PATH, S_IRUSR | S_IWUSR | S_IXUSR, false))
        {
            ERROR("Fail to create dir:%s",GB_CACHE_PATH);
            return -1;
        }
    }

    if((fd = open(GB_CACHE_PATH"cache_info", O_RDONLY,0644)) <= 0)
    {
        ERROR("Fail to open cache_info");
        *index_r = *index_w = 0;
        return 0;
    }

    if (gb_cache_read(fd, info, 9) != 9 || gb_cache_check_sum(info, 8) != info[8])
    {
        ERROR("Fail to read cache_info");
        *index_r = *index_w = 0;
        close(fd);
        return 0;
    }

    memcpy(index_r, info, 4);
    memcpy(index_w, info + 4, 4);
    close(fd);
    INFOR("read cache_info, index_r=%d, index_w=%d", *index_r, *index_w);
    return 0;
}

/****************************************************************
 * function:     gb_cache_write
 * description:  write data to cache
 * input:        fd,file descriptor
 *               buf,
 *               len,write data len
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int 
gb_cache_write(int fd, uint8_t *buf, int len)
{
    int wlen = 0;
    int ret;

    while (wlen < len)
    {
        /* test if EMMC is mount OK锟斤拷 TBD */
        
        ret = write(fd, buf + wlen, len - wlen);
        if (ret < 0)
        {
            ERROR("Fail to write:%08x",ret);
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

/****************************************************************
 * function:     gb_cache_save_info
 * description:  write cache information to file
 * input:        index_r : cache read index
 *               index_w : cache write index
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int 
gb_cache_save_info(int index_r, int index_w)
{
    uint8_t info[9];
    int fd;
 
    /* check if EMMC is mpunt OK,TBD */
 
    if((fd = open(GB_CACHE_PATH"cache_info", O_WRONLY | O_CREAT,0644)) <= 0)
    {
        ERROR("Fail to open cache_info:%08x",fd);
        return -1;
    }

    memcpy(info, &index_r, 4);
    memcpy(info + 4, &index_w, 4);
    info[8] = gb_cache_check_sum(info, 8);

    if (gb_cache_write(fd, info, 9) != 9)
    {
        ERROR("Fail to write cache_info");
        close(fd);
        return -1;
    }

    close(fd);
    DEBUG("write cache_info, index_r=%d, index_w=%d", index_r, index_w);
    return 0;
}

/****************************************************************
 * function:     gb_cache_save_pack
 * description:  save one package data to cache file
 * input:        fd,file descriptor
 *               index,write index
 *               pack
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int 
gb_cache_save_pack(int fd, int index, gb_pack_t *pack)
{
    int posi;
    int size = sizeof(gb_pack_t);
    posi = index * sizeof(gb_pack_t);
    return lseek(fd, posi, 0) < 0 || gb_cache_write(fd, (uint8_t *)pack, size) != size;
}

/****************************************************************
 * function:     gb_cache_load_pack
 * description:  load one package data from cache file
 * input:        fd,file descriptor
 *               index,read index
 *               pack
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int 
gb_cache_load_pack(int fd, int index, gb_pack_t *pack)
{
    int posi;
    int size = sizeof(gb_pack_t);
    posi = index * sizeof(gb_pack_t);
    return lseek(fd, posi, 0) < 0 || gb_cache_read(fd, (uint8_t *)pack, size) != size;
}

/****************************************************************
 * function:     gb_cache_load
 * description:  load GB_CACHE_GRADE packages data from cache file
 * input:        none
 * output:       none
 * return:       int, package cnt
 ****************************************************************/
static int 
gb_cache_load(void)
{
    int cnt = 0, fd;
    if(gb_get_emmc_status() != EMMC_ST_OK)
    {
        DEBUG("emmc status error!");
        return -1;
    }

    if (gb_index_r == gb_index_w)
    {
        return 0;
    }

    /* check if EMMC is mount OK,TBD */

    if ((fd = open(GB_CACHE_PATH"cache_data", O_RDONLY,0644)) <= 0)
    {
        ERROR("Fail to open cache_data, reset all index");

        gb_index_r = gb_index_w;
        return 0;
    }

    while (cnt < GB_CACHE_GRADE && gb_index_r != gb_index_w)
    {
        gb_pack_t *pack;
        list_t *node;

        if ((node = list_get_head(&gb_free_lst)) == NULL)
        {
            /* it should not be happened */
            ERROR("BIG ERROR: no enough buffer to load cache.");

            while (1);
        }

        pack = list_entry(node, gb_pack_t, link);

        if (gb_cache_load_pack(fd, gb_index_r, pack) != 0)
        {
            ERROR("read cache_data fail, index=%d", gb_index_r);
            ERROR("reset all index, cache will lost");
            gb_index_r = gb_index_w = 0;

            list_add_head(&gb_free_lst, node);

            break;
        }

        ERROR("read data from cache_data, index_r=%d,index_w=%d", gb_index_r,gb_index_w);

        pack->list = &gb_delay_lst;
        pack->type = GB_RPTTYPE_DELAY;

        list_add_head(&gb_delay_lst, node);

        gb_index_r = (gb_index_r + 1) & (gb_cache_size - 1);
        cnt++;
    }

    if (cnt > 0)
    {
        INFOR("read %d data from cache_data", cnt);
        gb_cache_save_info(gb_index_r, gb_index_w);
    }

    close(fd);
    return cnt;
}

/****************************************************************
 * function:     gb_cache_save
 * description:  save GB_CACHE_GRADE packages data to cache file
 * input:        none
 * output:       none
 * return:       int, package cnt
 ****************************************************************/
static int 
gb_cache_save(void)
{
    int cnt = 0, fd;
    struct stat stat_f;

    /* create dir */
    if (stat(GB_CACHE_PATH, &stat_f) < 0 &&
        mkdir(GB_CACHE_PATH, 0755))
    {
        ERROR("Fail to create dir, reset all index");
        gb_index_r = gb_index_w = 0;
        return 0;
    }

    /* check if EMMC is mount OK,TBD */

    if ((fd = open(GB_CACHE_PATH"cache_data", O_WRONLY | O_CREAT,0644)) <= 0)
    {
        ERROR("Fail to open cache_data, reset all index");
        gb_index_r = gb_index_w = 0;
        return 0;
    }

    while (cnt < GB_CACHE_GRADE)
    {
        gb_pack_t *pack;
        list_t *node;

        if ((node = list_get_head(&gb_delay_lst)) == NULL &&
            (node = list_get_head(&gb_realtm_lst)) == NULL)
        {
            /* it should not be happened */
            ERROR("BIG ERROR: no enough data to save cache.");

            while (1);
        }

        pack = list_entry(node, gb_pack_t, link);

        if (gb_cache_save_pack(fd, gb_index_w, pack) != 0)
        {
            ERROR("write cache_data fail, index=%d", gb_index_w);
            ERROR("reset all index, cache will lost");
            gb_index_r = gb_index_w = 0;

            list_add_head(pack->list, node);

            break;
        }

        list_add_head(&gb_free_lst, node);

        gb_index_w = (gb_index_w + 1) & (gb_cache_size - 1);
        
        // INFOR("write index:%d", gb_index_w);

        if (gb_index_r == gb_index_w)
        {
            ERROR("cache_data overflow, lost index=%d", gb_index_r);
            gb_index_r = (gb_index_r + 1) & (gb_cache_size - 1);
        }

        cnt++;
    }

    if (cnt > 0)
    {
        DEBUG("write %d data to cache_data", cnt);
        gb_cache_save_info(gb_index_r, gb_index_w);
    }

    close(fd);
    
    return cnt;
}

/****************************************************************
 * function:     inspe_gb_cache_save_all
 * description:  save all data (gb_delay_lst,gb_realtm_lst) packages data to cache file
 * input:        none
 * output:       none
 * return:       int, package cnt
 ****************************************************************/
int inspe_gb_cache_save_all(void)
{
    int cnt = 0, fd;
    struct stat stat_f;
    
    if (!gb_data_dbc_is_load())
    {
        return 0;
    }
    if(gb_get_emmc_status() != EMMC_ST_OK)
    {
        DEBUG("emmc status error!");
        return -1;
    }
    if(gb_index_get_flag)
    {
        if (gb_cache_load_info(&gb_index_r, &gb_index_w) != 0)
        {
            ERROR( "load cache_info fail");
            return 0;
        }
        else gb_index_get_flag = 0;
    }

    if (stat(GB_CACHE_PATH, &stat_f) < 0 &&
        mkdir(GB_CACHE_PATH, 0755))
    {
        ERROR("Fail to create dir, reset all index");
        gb_index_r = gb_index_w = 0;
        return 0;
    }

    /* TODO:check if EMMC is mount OK */

    if ((fd = open(GB_CACHE_PATH"cache_data", O_WRONLY | O_CREAT,0644)) <= 0)
    {
        ERROR("Fail to open cache_data, reset all index");
        gb_index_r = gb_index_w = 0;
        return 0;
    }

    DAT_LOCK();

    while (!list_empty(&gb_delay_lst) || !list_empty(&gb_realtm_lst))
    {
        gb_pack_t *pack;
        list_t *node = list_get_head(&gb_delay_lst);

        if (node == NULL)
        {
            node = list_get_head(&gb_realtm_lst);
        }

        pack = list_entry(node, gb_pack_t, link);

        if (gb_cache_save_pack(fd, gb_index_w, pack) != 0)
        {
            ERROR("write cache_data fail, index=%d", gb_index_w);
            ERROR("reset all index, cache will lost");
            gb_index_r = gb_index_w = 0;

            list_add_head(pack->list, node);

            break;
        }

        DEBUG("write data to cache_data, index=%d", gb_index_w);

        list_add_head(&gb_free_lst, node);

        gb_index_w = (gb_index_w + 1) & (gb_cache_size - 1);

        if (gb_index_r == gb_index_w)
        {
            ERROR("cache_data overflow, lost index=%d", gb_index_r);
            gb_index_r = (gb_index_r + 1) & (gb_cache_size - 1);
        }
        cnt++;

    }

    DAT_UNLOCK();

    if (cnt > 0)
    {
        DEBUG("write %d data to cache_data", cnt);
        gb_cache_save_info(gb_index_r, gb_index_w);
    }

    close(fd);
    return cnt;
}

static int
shcmd_cachesize(unsigned      argc, const char **argv)
{
    int grade,res;

    unsigned int size[7] = {1048576, 131072, 65536, 32768, 4096, 2048, 512};//20 17 16 15 12 11 9

    if (argc != 1 || sscanf(argv[0], "%d", &grade) != 1)
    {
        sh_print(" usage: gbsetcachesize <0:1048576 1:131072 2:65536 3:32768 4:4096 5:2048 6:512>\r\n");
        sh_leave(-1, "para error");
    }

    if (grade < 0 || grade > 6)
    {
        sh_print("input error,the cache size grade must be 0-6\r\n");
        sh_leave(-2, "para error");
    }

    CACHE_LOCK();
    gb_cache_size = size[grade];
    
    if((res = param_set_by_id_u64(GB_CFG_CACHSIZE,(uint64_t)gb_cache_size,0)))
    {
        ERROR("Fail to save para to file:%d",res);
    }
    CACHE_UNLOCK();

    sh_print(" ok\n");
    sh_leave(0);
}
DECLARE_SHCMD(cachesize,
    "set GB32960 cachesize.",
    "Usage: cachesize <option>\n"
    "<option> must be one of below:\n"
    "   0   - 1048576\n"
    "   1   - 131072\n"
    "   2   - 65536\n"
    "   3   - 32768\n"
    "   4   - 4096\n"
    "   5   - 2048\n"
    "   6   - 512\n");

static int init_GB_DATA(void)
{
    int ret = 0;
    unsigned temp;

    /* report interval init */
    gb_datintv = 10;

    /* gb data list init */
    if (!gb_inf)
    {
        list_init(&gb_realtm_lst);
        list_init(&gb_delay_lst);
        list_init(&gb_trans_lst);
        list_init(&gb_free_lst);
    }

    /* para init */
    temp = param_get_by_id_u16(GB_CFG_INSPECTION_DATAINTV, &gb_datintv);
    if (temp)
    {
        INIT_WARN("Fail to get gb_datintv par:%08x", temp);
    }
    INIT_WARN("get gb_datintv par:%u", gb_datintv);

    temp = param_get_by_id_u32(GB_CFG_CACHSIZE, &gb_cache_size);
    if (temp)
        INIT_WARN("Fail to get gb32960_cachesize par:%08x", temp);

    /* load data cache infomation */
    CACHE_LOCK();
    if (gb_cache_load_info(&gb_index_r, &gb_index_w) != 0)
    {
        INIT_WARN("load cache_info fail");
        gb_index_get_flag = 1;
    }
    else gb_index_get_flag = 0;
    param_get_by_id_u32(GB_CFG_CACHSIZE, &gb_cache_size);
	if(gb_cache_size < (1<<17))gb_cache_size = (1<<17);
    INIT_INFO(" gb_cache_size:%d\n",gb_cache_size);
    CACHE_UNLOCK();
    gb_dat_save = 1;
    INIT_WARN("get gb_dat_save par:%u", gb_dat_save);
    return ret;
}
DECLARE_INIT(GB_DATA);
static void _gb_data_parse_define(gb_info_t *gbinf, const char *str)
{
    assert(str != NULL);

    /* vehicle type */
    {
        unsigned int vtype;

        if (1 == sscanf(str, "BA_ \"IN_VEHITYPE\" %2x", &vtype) &&
            (vtype == GB_VEHITYPE_ELECT || vtype == GB_VEHITYPE_GASFUEL || GB_VEHITYPE_HYBIRD))
        {
            gbinf->vehi.vehi_type = vtype;
            return;
        }
    }

    /* engine state */
    {
        unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_ENGINESTATE_%2x\" %2x", &index, &state))
        {
            gbinf->engin.state_tbl[index] = state;
            return;
        }
    }

    /* vehicle state */
    {
        unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_VEHISTATE_%2x\" %2x", &index, &state))
        {
            gbinf->vehi.state_tbl[index] = state;
            return;
        }
    }

    /* vehicle mode */
    {
        unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_VEHIMODE_%2x\" %2x", &index, &state))
        {
            gbinf->vehi.mode_tbl[index] = state;
            return;
        }
    }

    /* charge state */
    {
        unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_CHGSTATE_%2x\" %2x", &index, &state))
        {
            gbinf->vehi.charge_tbl[index] = state;
            return;
        }
    }

    /* DC-DC state */
    {
        unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_DCDCSTATE_%2x\" %2x", &index, &state))
        {
            gbinf->vehi.dcdc_tbl[index] = state;
            return;
        }
    }

    /* High voltage DC-DC state */
    {
        unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_HVDCDCSTATE_%2x\" %2x", &index, &state))
        {
            gbinf->fuelcell.hvdcdc[index] = state;
            return;
        }
    }

    /* shift state */
    {
        char shift;
        unsigned int index;

        if (2 == sscanf(str, "BA_ \"IN_SHIFT_%2x\" %c", &index, &shift))
        {
            gbinf->vehi.shift_tbl[index] = shift;
            gearpos_tbl_use_flag = 1;
            return;
        }
    }

    /* motor state */
    {
        unsigned int state, index, motor;

        if (3 == sscanf(str, "BA_ \"IN_MOTSTATE%u_%2x\" %2x", &motor, &index, &state) &&
            motor < GB_MAX_MOTOR)
        {
            gbinf->motor[motor].state_tbl[index] = state;
            return;
        }
    }

        /* break state */
    {
        unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_BREAKSTATE_%2x\" %2x", &index, &state))
        {
            gbinf->vehi.break_tbl[index] = state;
            return;
        }
    }
}

static int _gb_data_parse_surfix(gb_info_t *gbinf, int sigid, const char *sfx)
{
    unsigned int gbtype, gbindex;

    assert(sigid >= 0 && sfx != NULL);

    if (2 != sscanf(sfx, "G%1x%3x", &gbtype, &gbindex))
    {
        return 0;
    }

    // ERROR("gbtype %d ,gbindex %d! ",gbtype, gbindex);
    switch (gbtype)
    {
    case GB_DATA_VEHIINFO:
        if (gbindex >= GB_MAX_VEHI_INFO)
        {
            ERROR("vehicle info over %d! ", gbindex);
            break;
        }
        
        gbinf->vehi.info[gbindex] = sigid;
        //INFOR("********sfx:%-8s gbindex:%02u sigid:%03u", sfx, gbindex, sigid);
        break;

    case GB_DATA_MOTORINFO:
        // if ((gbindex >> 8) >= GB_MAX_MOTOR)
        // {
        //     ERROR("motor ID over %d! ", gbindex >> 8);
        //     break;
        // }

        if ((gbindex & 0xff) >= GB_MAX_MOTOR_INFO)
        {
            ERROR("motor info over %d! ", gbindex & 0xff);
            break;
        }

        gbinf->motor[gbindex >> 8].info[gbindex & 0xff] = sigid;

        if ((gbindex >> 8) > GB_MAX_MOTOR)//组合判断信号
        {
            break;
        }
        if ((gbindex >> 8) + 1 > gbinf->motor_cnt)
        {
            gbinf->motor_cnt = (gbindex >> 8) + 1;
        }

        break;

    case GB_DATA_FUELCELL:
        if (gbindex >= GB_FCINF_TEMPTAB)
        {
            gbinf->fuelcell.temp_cnt++;
            gbinf->fuelcell.temp[gbindex - GB_FCINF_TEMPTAB] = sigid;
        }
        else
        {
            if ((gbindex & 0xf) >= GB_FCINF_MAX)
            {
                ERROR("fuel cell info over %d! ", gbindex & 0xf);
                break;
            }

            gbinf->fuelcell.info[gbindex & 0xf] = sigid;
        }

        break;

    case GB_DATA_ENGINEINFO:
        if (gbindex >= GB_MAX_ENGIN_INFO)
        {
            ERROR("engine info over %d! ", gbindex);
            break;
        }

        gbinf->engin.info[gbindex] = sigid;
        break;

    case GB_DATA_EXTREMA:
        if (gbindex >= GB_MAX_EXTR_INFO)
        {
            ERROR("extrema info over %d! ", gbindex);
            break;
        }

        gbinf->extr[gbindex] = sigid;
        break;

    case GB_DATA_WARNNING:
        if ((gbindex >> 8) >= 4)
        {
            ERROR("warnning level over %d! ", gbindex >> 8);
            break;
        }

        if ((gbindex & 0xff) >= GB_MAX_WARN_INFO)
        {
            ERROR("warnning number over %d! ", gbindex & 0xff);
            break;
        }

        gbinf->warn[gbindex >> 8][gbindex & 0xff] = sigid;
        break;

    case GB_DATA_BATTVOLT:
        if ((gbindex >> 10) >= 1)
        {
            ERROR("battery number over %u! ", gbindex >> 10);
        }
        else if ((gbindex & 0x3ff) == 0x3fe)
        {
            gbinf->batt.voltage = sigid;
        }
        else if ((gbindex & 0x3ff) == 0x3ff)
        {
            gbinf->batt.current = sigid;
        }
        else if ((gbindex & 0x3ff) >= GB_MAX_PACK_CELL)
        {
            ERROR("battery cells count over %u! ", gbindex & 0x3ff);
        }
        else if (gbinf->batt.cell[gbindex & 0x3ff] == 0xffffffff)
        {
            gbinf->batt.cell[gbindex & 0x3ff] = sigid;
            gbinf->batt.cell_cnt++;
            //INFOR("battery cells count %u! ", gbinf->batt.cell_cnt);
        }

        break;

    case GB_DATA_BATTTEMP:
        if ((gbindex >> 8) >= 1)
        {
            ERROR("battery number over %d! ", gbindex >> 8);
        }
        else if ((gbindex & 0x1ff) >= GB_MAX_PACK_TEMP)
        {
            ERROR("battery temperature count over %d! ", gbindex & 0x1ff);
        }
        else if (gbinf->batt.temp[gbindex & 0x1ff] == 0xffffffff)
        {
            gbinf->batt.temp[gbindex & 0x1ff] = sigid;
            gbinf->batt.temp_cnt++;
            //INFOR("battery temperature count %u! ", gbinf->batt.temp_cnt);
        }

        break;

    case GB_DATA_DEFINED:
         if ((gbindex >> 10) >= 1)
        {
            ERROR("battery number over %u! ", gbindex >> 10);
        }
        else if ((gbindex & 0x3ff) >= GB_MAX_DIFINE)
        {
            ERROR("define count over %u! ", gbindex & 0x3ff);
        }
        else if (gbinf->define[gbindex & 0x3ff] == 0xffffffff)
        {
            gbinf->define[gbindex & 0x3ff] = sigid;
        }
        break;

    default:
        INFOR("unkonwn type %s", sfx);
        break;
    }

    return 5 | CFG_DBC_MSG_USE_FLAG;
}


uint32_t gb_data_bat_code(gb_info_t *gbinf)
{
	uint32_t len = 0,i =0,temp =0;
	len = gbinf->define[GB_DIFINE_103] ?
        dbc_getsig(gbinf->define[GB_DIFINE_103])->curr_val : 0xffff;
 
    if (20 == len)
    {
        temp = GB_DIFINE_103 + 1;
   		for(i = 0; i< 20;i++)
   		{
   			gbinf->bat_code[i] = gbinf->define[temp] ?
            dbc_getsig(gbinf->define[temp])->curr_val : 0;
			temp++;
   		}

        if(strlen(gbinf->bat_code) == 20)
        {
            gb_set_battcode(gbinf->bat_code);
        }  
    }

    return 0;
}

void inspe_gb_data_clear_report(void)
{
    int i;

    DAT_LOCK();
    list_init(&gb_realtm_lst);
    list_init(&gb_delay_lst);
    list_init(&gb_trans_lst);
    list_init(&gb_free_lst);

    for (i = 0; i < GB_MAX_REPORT; i++)
    {
        list_add_head(&gb_free_lst, &gb_datamem[i].link);
    }

    DAT_UNLOCK();
}

void inspe_gb_data_flush_realtm(void)
{
    list_t *node;

    DAT_LOCK();

    while ((node = list_get_head(&gb_realtm_lst)) != NULL)
    {
        gb_pack_t *pack = list_entry(node, gb_pack_t, link);
        pack->list = &gb_delay_lst;
        pack->type = GB_RPTTYPE_DELAY;
        list_add_tail(&gb_delay_lst, &pack->link);
    }

    DAT_UNLOCK();
}

static void 
gb_data_flush_error(void)
{
    list_t tmplst;

    list_init(&tmplst);
    ERR_LOCK();

    if (gb_errlst_head == NULL)
    {
        ERR_UNLOCK();
        return;
    }
    int index = 0;
    while (list_entry(gb_errlst_head->prev, gb_pack_t, link)->len)
    {
        index++;
        if(index >= GB_MAX_REPORT)
        {
            ERROR("errpack over(%d)",GB_MAX_REPORT);
            return; // 防止报警包超过GB_MAX_REPORT，GB上报卡死，正常情况不会处理
        }
        list_t *node;
        gb_pack_t *rpt, *err;

        /* gb_free_lst no space */
        CACHE_LOCK();
        if (list_empty(&gb_free_lst) && gb_cache_save() == 0)
        {
            ERROR("save cache data fail, oldest data will lost");
        }
        CACHE_UNLOCK();

        DAT_LOCK();
        if ((node = list_get_head(&gb_free_lst)) == NULL)
        {
            ERROR("report buffer is full, discard the oldest one");
            if ((node = list_get_head(&gb_delay_lst)) == NULL &&
                (node = list_get_head(&gb_realtm_lst)) == NULL)
            {
                /* it should not be happened */
                ERROR("BIG ERROR: no buffer to use.");
                while (1);
            }
        }

        DAT_UNLOCK();

        gb_errlst_head = gb_errlst_head->prev;
        err = list_entry(gb_errlst_head, gb_pack_t, link);
        rpt = list_entry(node, gb_pack_t, link);
        memcpy(rpt, err, sizeof(gb_pack_t));
        err->len = 0;
        rpt->list = &gb_delay_lst;
        rpt->type = GB_RPTTYPE_DELAY;
        list_add_head(&tmplst, node);
    }

    ERR_UNLOCK();

    if (!list_empty(&tmplst))
    {
        DAT_LOCK();
        /* append error data to delay list */
        tmplst.next->prev = gb_delay_lst.prev;
        gb_delay_lst.prev->next = tmplst.next;
        tmplst.prev->next = &gb_delay_lst;
        gb_delay_lst.prev = tmplst.prev;
        DAT_UNLOCK();
    }
}

void inspe_gb_data_clear_error(void)
{
    list_t *node;

    ERR_LOCK();

    if ((node = gb_errlst_head) == NULL)
    {
        ERR_UNLOCK();
        return;
    }
    do
    {
        list_entry(node, gb_pack_t, link)->len = 0;
        node = node->next;
    } while (node != gb_errlst_head);

    ERR_UNLOCK();
}

int inspe_gb_data_nosending(void)
{
    int ret;
    DAT_LOCK();
    ret = list_empty(&gb_trans_lst);
    DAT_UNLOCK();
    return ret;
}

static int gb_emerg;

static void gb_data_emergence(int set)
{
    DAT_LOCK();
    gb_emerg = set;
    DAT_UNLOCK();
}

static uint16_t save_index = 0;
gb_pack_t * inspe_gb_data_get_pack(void)
{
    list_t *node;

    DAT_LOCK();
    if ((node = list_get_head(&gb_realtm_lst)) == NULL)
    {
        /* if gb_realtm_lst and gb_delay_lst are both empty,load data from cache file */
        if (list_empty(&gb_delay_lst))
        {
            CACHE_LOCK();
            gb_cache_load();
            CACHE_UNLOCK();
        }
        node = gb_emerg ? list_get_tail(&gb_delay_lst) : list_get_head(&gb_delay_lst);
    }
    if(save_index)
        save_index--;
    DAT_UNLOCK();
    return node == NULL ? NULL : list_entry(node, gb_pack_t, link);
}

void inspe_gb_data_ack_pack(void)
{
    list_t *node;
    DAT_LOCK();

    if ((node = list_get_head(&gb_trans_lst)) != NULL)
    {
        list_add_tail(&gb_free_lst, node);
    }
    DAT_UNLOCK();
}

/* just for test */
void gb_data_put_to_free(gb_pack_t *pack)
{
    DAT_LOCK();
    list_add_tail(&gb_free_lst, &pack->link);
    DAT_UNLOCK();
}

void inspe_gb_data_put_back(gb_pack_t *pack)
{
    DAT_LOCK();
    list_add_head(pack->list, &pack->link);
    DAT_UNLOCK();
}

void inspe_gb_data_put_send(gb_pack_t *pack)
{
    DAT_LOCK();
    list_add_tail(&gb_trans_lst, &pack->link);
    DAT_UNLOCK();
}
void gb_data_timeout_pack(void)
{
    list_t *node;

   DAT_LOCK();

    if ((node = list_get_head(&gb_trans_lst)) != NULL)
    {
        list_add_head(&gb_realtm_lst, node);
    }

    DAT_UNLOCK();
}


static uint32_t
_gb_data_save_vehi(gb_info_t *gbinf, uint8_t *buf)
{
    uint32_t len = 0, tmp;

    /* data type : vehicle information */
    buf[len++] = GB_DATA_VEHIINFO;
    
    /* vehicle state */
    if (gbinf->vehi.info[GB_VINF_STATE])
    {
        tmp = dbc_get_signal_curr_value(gbinf->vehi.info[GB_VINF_STATE]);
        buf[len++] = gbinf->vehi.state_tbl[tmp] ? gbinf->vehi.state_tbl[tmp] : 0xff;
    }
    else
    {
        buf[len++] = 0xff;
    }

    /* charge state */
    if (gbinf->vehi.info[GB_VINF_CHARGE])
    {
        tmp = dbc_get_signal_curr_value(gbinf->vehi.info[GB_VINF_CHARGE]);
        buf[len++] = gbinf->vehi.charge_tbl[tmp] ? gbinf->vehi.charge_tbl[tmp] : 0xff;
    }
    else
    {
        buf[len++] = 0xff;
    }


    /* vehicle type */
    if (0xffffffff != gbinf->vehi.info[GB_VINF_VEHIMODE])
    {
        tmp = dbc_getsig(gbinf->vehi.info[GB_VINF_VEHIMODE])->curr_val;
        buf[len++] = gbinf->vehi.mode_tbl[tmp] ? gbinf->vehi.mode_tbl[tmp] : 0xff;
    }
    else
    {
        buf[len++] = gbinf->vehi.vehi_type;
    }

    /* vehicle speed, scale 0.1km/h */
    tmp = (0xffffffff != gbinf->vehi.info[GB_VINF_SPEED]) ? dbc_getsig(gbinf->vehi.info[GB_VINF_SPEED])->curr_val * 10 : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* odograph, scale 0.1km */
    tmp = (0xffffffff != gbinf->vehi.info[GB_VINF_ODO]) ? dbc_getsig(gbinf->vehi.info[GB_VINF_ODO])->curr_val * 10 : 0xffffffff;
    buf[len++] = tmp >> 24;
    buf[len++] = tmp >> 16;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* total voltage, scale 0.1V */
    tmp = (0xffffffff != gbinf->vehi.info[GB_VINF_VOLTAGE]) ? dbc_getsig(gbinf->vehi.info[GB_VINF_VOLTAGE])->curr_val * 10 : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* total voltage, scale 0.1V, offset -1000A */
    tmp = (0xffffffff != gbinf->vehi.info[GB_VINF_CURRENT]) ? dbc_getsig(gbinf->vehi.info[GB_VINF_CURRENT])->curr_val * 10 + 10000 : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* total SOC */
    tmp = (0xffffffff != gbinf->vehi.info[GB_VINF_SOC]) ? dbc_getsig(gbinf->vehi.info[GB_VINF_SOC])->curr_val : 0xff;
    buf[len++] = tmp;

    /* DCDC state */
    if (0xffffffff != gbinf->vehi.info[GB_VINF_DCDC])
    {
        tmp = dbc_getsig(gbinf->vehi.info[GB_VINF_DCDC])->curr_val;
        buf[len++] = gbinf->vehi.dcdc_tbl[tmp] ? gbinf->vehi.dcdc_tbl[tmp] : 0xff;
    }
    else
    {
        buf[len++] = 0xff;
    }

    /* shift state */
    if (0xffffffff != gbinf->vehi.info[GB_VINF_SHIFT])
    {
        uint8_t sft;

        tmp = dbc_getsig(gbinf->vehi.info[GB_VINF_SHIFT])->curr_val;
        sft = gbinf->vehi.shift_tbl[tmp];

        switch (sft)
        {
        case '1' ... '6':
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

        if (0xffffffff != gbinf->vehi.info[GB_VINF_DRVIND])
        {
            if (dbc_getsig(gbinf->vehi.info[GB_VINF_DRVIND])->curr_val > 0)
            {
                tmp |= 0x20;
            }
        }
        else if (0xffffffff != gbinf->vehi.info[GB_VINF_ACCPAD])
        {
            if (dbc_getsig(gbinf->vehi.info[GB_VINF_ACCPAD])->curr_val > 0)
            {
                tmp |= 0x20;
            }
        }

        if (0xffffffff != gbinf->vehi.info[GB_VINF_BRKIND])
        {
            if (dbc_getsig(gbinf->vehi.info[GB_VINF_BRKIND])->curr_val > 0)
            {
                tmp |= 0x10;
            }
        }
        else if (0xffffffff != gbinf->vehi.info[GB_VINF_BRKPAD])
        {
            if (dbc_getsig(gbinf->vehi.info[GB_VINF_BRKPAD])->curr_val > 0)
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
    tmp = (0xffffffff != gbinf->vehi.info[GB_VINF_INSULAT]) ? MIN((double)dbc_getsig(gbinf->vehi.info[GB_VINF_INSULAT])->curr_val, (double)60000) : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    if(get_gb_version() == GB_VERSION_2016)
    {
        /* accelate pad value */
        tmp = (0xffffffff != gbinf->vehi.info[GB_VINF_ACCPAD]) ? dbc_getsig(gbinf->vehi.info[GB_VINF_ACCPAD])->curr_val : 0xff;
        buf[len++] = tmp;

        /* break pad value */
            /* break pad value */
        if (0xffffffff != gbinf->vehi.info[GB_VINF_BRKPAD])
        {
            if(dbc_getsigmax(gbinf->vehi.info[GB_VINF_BRKPAD]) < 100)
            {
                tmp = dbc_getsig(gbinf->vehi.info[GB_VINF_BRKPAD])->curr_val;
                if(tmp < sizeof(gbinf->vehi.break_tbl))tmp = gbinf->vehi.break_tbl[tmp];
                else   tmp = 0xff; 
            }
            else 
            {
                tmp = (0xffffffff != gbinf->vehi.info[GB_VINF_BRKPAD]) ? dbc_getsig(gbinf->vehi.info[GB_VINF_BRKPAD])->curr_val : 0xff;
            }
        }
        else
        {
            tmp = 0xff;
        }

        buf[len++] = tmp;

    }

    return len;
}

static uint32_t
gb_data_save_motor(gb_info_t *gbinf, uint8_t *buf)
{
    uint32_t len = 0, i, tmp;

    buf[len++] = GB_DATA_MOTORINFO;
    buf[len++] = gbinf->motor_cnt;

    for (i = 0; i < gbinf->motor_cnt; i++)
    {
        /* motor number */
        buf[len++] = i + 1;

        /* motor state */
        if (0xffffffff != gbinf->motor[i].info[GB_MINF_STATE])
        {
            tmp = dbc_getsig(gbinf->motor[i].info[GB_MINF_STATE])->curr_val;
            buf[len++] = gbinf->motor[i].state_tbl[tmp] ? gbinf->motor[i].state_tbl[tmp] : 0xff;
        }
        else
        {
            buf[len++] = 0xff;
        }

        /* MCU temperature */
        tmp = (0xffffffff != gbinf->motor[i].info[GB_MINF_MCUTMP]) ? dbc_getsig(gbinf->motor[i].info[GB_MINF_MCUTMP])->curr_val + 40 : 0xff;
        buf[len++] = tmp;

        /* motor speed, offset -20000rpm */
        tmp = (0xffffffff != gbinf->motor[i].info[GB_MINF_SPEED]) ? dbc_getsig(gbinf->motor[i].info[GB_MINF_SPEED])->curr_val + 20000 : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;

        /* motor torque, scale 0.1Nm, offset -2000Nm */
        tmp = (0xffffffff != gbinf->motor[i].info[GB_MINF_TORQUE]) ? dbc_getsig(gbinf->motor[i].info[GB_MINF_TORQUE])->curr_val * 10 + 20000 : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;

        /* motor temperature */
        tmp = (0xffffffff != gbinf->motor[i].info[GB_MINF_MOTTMP]) ? dbc_getsig(gbinf->motor[i].info[GB_MINF_MOTTMP])->curr_val + 40 : 0xff;
        buf[len++] = tmp;

        /* motor voltage, scale 0.1V*/
        tmp = (0xffffffff != gbinf->motor[i].info[GB_MINF_VOLTAGE]) ? dbc_getsig(gbinf->motor[i].info[GB_MINF_VOLTAGE])->curr_val * 10 : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;

        /* motor current, scale 0.1A, offset -1000A */
        tmp = (0xffffffff != gbinf->motor[i].info[GB_MINF_CURRENT]) ? dbc_getsig(gbinf->motor[i].info[GB_MINF_CURRENT])->curr_val * 10 + 10000 : 0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
    }

    return len;
}

static uint32_t
gb_data_save_fuelcell(gb_info_t *gbinf, uint8_t *buf)
{
    uint32_t len = 0, tmp, i;

    /* data type : fuel cell information */
    buf[len++] = 0x03;

    /* fuel cell voltage value */
    tmp = (0xffffffff != gbinf->fuelcell.info[GB_FCINF_VOLTAGE]) ? dbc_getsig(gbinf->fuelcell.info[GB_FCINF_VOLTAGE])->curr_val * 10 : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* fuel cell current value */
    tmp = (0xffffffff != gbinf->fuelcell.info[GB_FCINF_CURRENT]) ? dbc_getsig(gbinf->fuelcell.info[GB_FCINF_CURRENT])->curr_val * 10 : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* fuel cell consumption rate */
    tmp = (0xffffffff != gbinf->fuelcell.info[GB_FCINF_RATE]) ? dbc_getsig(gbinf->fuelcell.info[GB_FCINF_RATE])->curr_val * 100 : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* fuel cell temperature needle number */
    buf[len++] = gbinf->fuelcell.temp_cnt >> 8;
    buf[len++] = gbinf->fuelcell.temp_cnt;

    for (i = 0; i < gbinf->fuelcell.temp_cnt; i++)
    {
        /*highest temperature of hydrogen system  */
        tmp = (0xffffffff != gbinf->fuelcell.temp[i]) ? (dbc_getsig(gbinf->fuelcell.temp[i])->curr_val + 40) : 0xff;
        buf[len++] = tmp;
    }

    /* highest temperature of hydrogen system  */
    tmp = (0xffffffff != gbinf->fuelcell.info[GB_FCINF_MAXTEMP]) ? (dbc_getsig(gbinf->fuelcell.info[GB_FCINF_MAXTEMP])->curr_val * 10 + 400) : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /*the ID of highest temperature of hydrogen system  */
    tmp = (0xffffffff != gbinf->fuelcell.info[GB_FCINF_MAXTEMPID]) ? dbc_getsig(gbinf->fuelcell.info[GB_FCINF_MAXTEMPID])->curr_val : 0xff;
    buf[len++] = tmp;

    /* highest hydrogen rate  */
    tmp = (0xffffffff != gbinf->fuelcell.info[GB_FCINF_MAXCCTT]) ? dbc_getsig(gbinf->fuelcell.info[GB_FCINF_MAXCCTT])->curr_val * 10 : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* the ID of highest hydrogen rate  */
    tmp = (0xffffffff != gbinf->fuelcell.info[GB_FCINF_MAXCCTTID]) ? dbc_getsig(gbinf->fuelcell.info[GB_FCINF_MAXCCTTID])->curr_val : 0xff;
    buf[len++] = tmp;

    /*highest pressure of hydrogen system  */
    tmp = (0xffffffff != gbinf->fuelcell.info[GB_FCINF_MAXPRES]) ? dbc_getsig(gbinf->fuelcell.info[GB_FCINF_MAXPRES])->curr_val * 10 : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /*the ID of highest pressure of hydrogen system  */
    tmp = (0xffffffff != gbinf->fuelcell.info[GB_FCINF_MAXPRESID]) ? dbc_getsig(gbinf->fuelcell.info[GB_FCINF_MAXPRESID])->curr_val : 0xff;
    buf[len++] = tmp;

    /* High voltage DCDC state */
    if (0xffffffff != gbinf->fuelcell.info[GB_FCINF_HVDCDC])
    {
        tmp = dbc_getsig(gbinf->fuelcell.info[GB_FCINF_HVDCDC])->curr_val;
        buf[len++] = gbinf->fuelcell.hvdcdc[tmp] ? gbinf->fuelcell.hvdcdc[tmp] : 0xff;
    }
    else
    {
        buf[len++] = 0xff;
    }

    return len;
}

static uint32_t
gb_data_save_cell(gb_info_t *gbinf, uint8_t *buf)
{
    uint32_t len = 0, tmp, i, cells;
    static uint32_t start = 0;

    buf[len++] = GB_DATA_BATTVOLT;
    buf[len++] = 1;
    buf[len++] = 1;

    /* packet voltage, scale 0.1V */
    tmp = gbinf->batt.voltage ?
          dbc_get_signal_curr_value(gbinf->batt.voltage) * 10 : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* packet current, scale 0.1A, offset -1000A */
    tmp = gbinf->batt.current ?
          dbc_get_signal_curr_value(gbinf->batt.current) * 10 + 10000 : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    /* total cell count */
    buf[len++] = gbinf->batt.cell_cnt >> 8;
    buf[len++] = gbinf->batt.cell_cnt;

    /* start cell of current frame */
    buf[len++] = (start + 1) >> 8;
    buf[len++] = (start + 1);

    /* cell count of current frame */
    cells = MIN(gbinf->batt.cell_cnt - start, 200);
    buf[len++] = cells;

    for (i = start; i < start + cells; i++)
    {
        tmp = gbinf->batt.cell[i] ?
            (dbc_get_signal_curr_value(gbinf->batt.cell[i]) == 65535? 0xffff:
              dbc_get_signal_curr_value(gbinf->batt.cell[i]) * 1000 ):0xffff;
        buf[len++] = tmp >> 8;
        buf[len++] = tmp;
    }

    start = (start + cells) % gbinf->batt.cell_cnt;

    return len;
}

static uint32_t
gb_data_save_temp(gb_info_t *gbinf, uint8_t *buf)
{
    uint32_t len = 0, i;

    buf[len++] = GB_DATA_BATTTEMP;
    buf[len++] = 1;
    buf[len++] = 1;

    /* total temp count */
    buf[len++] = gbinf->batt.temp_cnt >> 8;
    buf[len++] = gbinf->batt.temp_cnt;

    for (i = 0; i < gbinf->batt.temp_cnt; i++)
    {
        buf[len++] = gbinf->batt.temp[i]?
			(uint8_t)(dbc_get_signal_curr_value(gbinf->batt.temp[i]) + 40):0xff;
    }

    return len;
}

static uint32_t
gb_data_save_extr(gb_info_t *gbinf, uint8_t *buf)
{
    uint32_t len = 0, i, tmpv, tmpi;
    uint32_t maxvid = 0, maxtid = 0, minvid = 0, mintid = 0;
    double maxv, maxt, minv, mint;
    static uint32_t packnum = 0;

    maxvid = maxtid = minvid = mintid = 1;
    maxv = minv = gbinf->batt.cell_cnt > 0 ? dbc_get_signal_curr_value(gbinf->batt.cell[0]) : 0;
    maxt = mint = gbinf->batt.temp_cnt > 0 ? dbc_get_signal_curr_value(gbinf->batt.temp[0]) : 0;

    for (i = 0; i < gbinf->batt.cell_cnt; i++)
    {
        double value = dbc_get_signal_curr_value(gbinf->batt.cell[i]);

        if (value > 15)
        {
            continue;
        }

        if (minv > 15 || value < minv)
        {
            minv   = value;
            minvid = i + 1;
        }

        if (maxv > 15 || value > maxv)
        {
            maxv   = value;
            maxvid = i + 1;
        }
    }

    for (i = 0; i < gbinf->batt.temp_cnt; i++)
    {
        double value = dbc_get_signal_curr_value(gbinf->batt.temp[i]);

        if (value > 210)
        {
            continue;
        }

        if (mint > 210 || value < mint)
        {
            mint   = value;
            mintid = i + 1;
        }

        if (maxt > 210 || value > maxt)
        {
            maxt   = value;
            maxtid = i + 1;
        }
    }

    if (gbinf->extr[GB_XINF_MAXVCID])
    {
        maxvid = dbc_get_signal_curr_value(gbinf->extr[GB_XINF_MAXVCID]);
    }

    if (gbinf->extr[GB_XINF_MAXV])
    {
        maxv = dbc_get_signal_curr_value(gbinf->extr[GB_XINF_MAXV]);
    }

    if (gbinf->extr[GB_XINF_MAXTCID])
    {
        maxtid = dbc_get_signal_curr_value(gbinf->extr[GB_XINF_MAXTCID]);
    }

    if (gbinf->extr[GB_XINF_MAXT])
    {
        maxt = dbc_get_signal_curr_value(gbinf->extr[GB_XINF_MAXT]);
    }

    if (gbinf->extr[GB_XINF_MINVCID])
    {
        minvid = dbc_get_signal_curr_value(gbinf->extr[GB_XINF_MINVCID]);
    }

    if (gbinf->extr[GB_XINF_MINV])
    {
        minv = dbc_get_signal_curr_value(gbinf->extr[GB_XINF_MINV]);
    }

    if (gbinf->extr[GB_XINF_MINTCID])
    {
        mintid = dbc_get_signal_curr_value(gbinf->extr[GB_XINF_MINTCID]);
    }

    if (gbinf->extr[GB_XINF_MINT])
    {
        mint = dbc_get_signal_curr_value(gbinf->extr[GB_XINF_MINT]);
    }

    buf[len++] = GB_DATA_EXTREMA;

    buf[len++] = 1;

    if (maxvid > (packnum + 1) * 200)
    {
        tmpi = 200;
        tmpv = 0xffff;
    }
    else if (maxvid > packnum * 200)
    {
        tmpi = maxvid - packnum * 200;
        tmpv = maxv * 1000;
    }
    else
    {
        tmpi = 0;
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
        tmpv = minv * 1000;
    }
    else
    {
        tmpi = 0;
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

    packnum = (packnum + 1) % GROUP_SIZE(gbinf);

    return len;
}

static uint32_t
gb_data_save_engin(gb_info_t *gbinf, uint8_t *buf)
{
    uint32_t len = 0, tmp;

    /* data type : engine information */
    buf[len++] = GB_DATA_ENGINEINFO;

    /* engine state */
    if (0xffffffff != gbinf->engin.info[GB_EINF_STATE])
    {
        tmp = dbc_getsig(gbinf->engin.info[GB_EINF_STATE])->curr_val;
        buf[len++] = gbinf->engin.state_tbl[tmp] ? gbinf->engin.state_tbl[tmp] : 0xff;
    }
    else if(0xffffffff != gbinf->engin.info[GB_EINF_SPEED])
    {
        if(dbc_getsig(gbinf->engin.info[GB_EINF_SPEED])->curr_val > 200)
        { //吉利G3项目组于祥珍、张强、孙红图表明，车型发动机厂家不统一，发动机状态不一致，要求使用发动机转速大于200转即上报发动机启动状态，20230825邮件
            buf[len++] = 0x01;  
        }
        else buf[len++] = 0x02;
    }
    else
    {
        buf[len++] = 0xff;
    }

    /* engine speed, scale 1rpm */
    tmp = (0xffffffff != gbinf->engin.info[GB_EINF_SPEED]) ? dbc_getsig(gbinf->engin.info[GB_EINF_SPEED])->curr_val : 0xffff;
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

        /* fule rate, scale 0.01L/100km */
    if (0xffffffff != gbinf->engin.info[GB_EINF_FUELRATE])
    {
        if(strstr(dbc_getsig(gbinf->engin.info[GB_EINF_FUELRATE])->unit,"km/L"))
        {
            tmp = (100.0/(dbc_getsig(gbinf->engin.info[GB_EINF_FUELRATE])->curr_val)) * 100 ;   //0.001 L/100km  
        }
        else tmp = dbc_getsig(gbinf->engin.info[GB_EINF_FUELRATE])->curr_val * 100;   
    }
    else
    {
        tmp = 0xffff;
    }
    buf[len++] = tmp >> 8;
    buf[len++] = tmp;

    return len;
}

/* Convert dddmm.mmmm(double) To ddd.dd+(double)*/
static uint32_t gb_data_gpsconv(double dddmm)
{
    int deg;
    double min;

    deg = dddmm / 100.0;
    min = dddmm - deg * 100;

    return (uint32_t)((deg + min / 60 + 0.5E-6) * 1000000);
}

static uint32_t _gb_data_save_gps(gb_info_t *gbinf, uint8_t *buf)
{
    uint32_t len = 0;
    GPS_DATA gpsdata;

    static uint32_t  longitudeBak = 0;
    static uint32_t  latitudeBak  = 0;

    /* data type : location data */
    buf[len++] = GB_DATA_LOCATION;

    /* status bits */
    /* bit-0: 0-A,1-V */
    /* bit-1: 0-N,1-S */
    /* bit-2: 0-E,1-W */
    if (gps_get_fix_status() == 2)
    {
        gps_get_snap(&gpsdata);
        longitudeBak = gb_data_gpsconv(gpsdata.longitude);
        latitudeBak  = gb_data_gpsconv(gpsdata.latitude);
        buf[len++]   = (gpsdata.is_north ? 0 : 0x02) | (gpsdata.is_east ? 0 : 0x04);
    }
    else
    {
        buf[len++] = 0x01;
    }

    if(get_gb_version() == GB_VERSION_2025)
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
static uint32_t _gb_data_save_warn(gb_info_t *gbinf, uint8_t *buf)
{
    uint32_t len = 0, i, j, warnbit = 0, warnlvl = 0;
    uint32_t maxWarnlvl = 0;

    if(get_gb_version() == GB_VERSION_2025)
    {
        buf[len++] = GB_DATA_WARNNING_2025;
    }
    else
    {
        buf[len++] = GB_DATA_WARNNING;
    }

    // 用于存储通用报警故障等级列表
    uint8_t general_warn_list[28 * 2] = {0}; // 截至燃料电池电堆超温报警,最大28个故障，每个2字节
    uint8_t general_warn_count = 0;
    
    for (i = 0; i < 3; i++)
    {
        for (j = 0; j < 32; j++)
        {
            if ((gbinf->warn[i][j] != 0xffffffff) && 
            ((dbc_get_signal_curr_value(gbinf->warn[i][j]) && (dbc_get_signal_curr_value(gbinf->warn[i][j]) != 0xfffffffe)) || 
            ((gbinf->warn[3][j] != 0xffffffff) && 
            (dbc_get_signal_curr_value(gbinf->warn[3][j]) && (dbc_get_signal_curr_value(gbinf->warn[3][j]) != 0xfffffffe)))))
            // index 3,as a relevance channel,if the is two canid used for on warning
            {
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

                // 记录通用报警故障到列表
                if (general_warn_count < 28) {
                    general_warn_list[general_warn_count * 2] = j;     // 报警标志位序号
                    general_warn_list[general_warn_count * 2 + 1] = warnlvl; // 报警等级
                    general_warn_count++;
                }
            }
        }
    }

    if (gbinf->warntest)
    {
        warnbit |= 1;
        warnlvl  = 3;
        // 测试模式下也添加到通用报警列表
        if (general_warn_count < 28) {
            general_warn_list[general_warn_count * 2] = 0;     // 报警标志位序号
            general_warn_list[general_warn_count * 2 + 1] = 3; // 报警等级
            general_warn_count++;
        }
    }

    buf[len++] = maxWarnlvl;
    buf[len++] = warnbit >> 24;
    buf[len++] = warnbit >> 16;
    buf[len++] = warnbit >> 8;
    buf[len++] = warnbit;

    buf[len++] = 0;     /* battery fault */
    buf[len++] = 0;     /* motor fault */
    buf[len++] = 0;     /* engin fault */
    buf[len++] = 0;     /* other fault */

    if(get_gb_version() == GB_VERSION_2025)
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

static uint32_t
gb_data_save_all(gb_info_t *gbinf, uint8_t *buf, uint64_t uptime)
{
    uint32_t len = 0;
    uint8_t *signbuf = NULL;
    // uint32_t fuel_data = 0;

    RTCTIME time;

    can_get_time(uptime, &time);
    signbuf = buf +len;

    buf[len++] = time.year - 2000;
    buf[len++] = time.mon;
    buf[len++] = time.mday;
    buf[len++] = time.hour;
    buf[len++] = time.min;
    buf[len++] = time.sec;

    len += _gb_data_save_vehi(gbinf, buf + len);

    if (gbinf->vehi.vehi_type == GB_VEHITYPE_ELECT ||
        gbinf->vehi.vehi_type == GB_VEHITYPE_HYBIRD)
    {   
        uint8_t fuelcell;
        uint32_t paralen = sizeof(fuelcell);
        //len += gb_data_save_motor(gbinf, buf + len);
        len += ft_data_save_motors(buf + len);
        if(0 == cfg_get_para(CFG_ITEM_FUELCELL, &fuelcell, &paralen) && fuelcell)
        {
            len += gb_data_save_fuelcell(gbinf, buf + len);
            // fuel_data = 1;
        }
        
        if(get_gb_version() == GB_VERSION_2016)  //2025国标版本，取消极值数据；
        {
            len += gb_data_save_cell(gbinf, buf + len);
            len += gb_data_save_temp(gbinf, buf + len);
            len += gb_data_save_extr(gbinf, buf + len);
        } else {
            len += ft_data_save_cells(buf + len);
            len += ft_data_save_temps(buf + len);
        }
    }

    if (gbinf->vehi.vehi_type == GB_VEHITYPE_GASFUEL ||
        gbinf->vehi.vehi_type == GB_VEHITYPE_HYBIRD)
    {
        len += gb_data_save_engin(gbinf, buf + len);
    }

    len += _gb_data_save_gps(gbinf, buf + len);
    len += _gb_data_save_warn(gbinf, buf + len);

    if(get_gb_version() == GB_VERSION_2025)
    {
        len += ft_sign_data_save(buf + len, len, signbuf);
    }

    return len;
}

static void
gb_data_save_error(gb_info_t *gbinf, uint64_t uptime)
{
    int i;

    //unsigned time = can_time(uptime); //TBD
    // DEBUG("GB32960 save error data,can time: %s", RTC_STR(time));
    
    ERR_LOCK();
    for (i = 0; i < GROUP_SIZE(gbinf); i++)
    {
        gb_pack_t *rpt = list_entry(gb_errlst_head, gb_pack_t, link);
    
        rpt->len = gb_data_save_all(gbinf, rpt->data, uptime);
        rpt->seq = i + 1;
        gb_errlst_head = gb_errlst_head->next;
    }
    ERR_UNLOCK();

}

static void
gb_data_save_realtm(gb_info_t *gbinf, uint64_t uptime)
{
    int i;

    // unsigned time = can_time(uptime); //TBD
     
    DAT_LOCK();
    
    for (i = 0; i < GROUP_SIZE(gbinf); i++)
    {
        gb_pack_t *rpt;
        list_t *node;
        WARNN("gb_data_save_realtm,save_index:%d",save_index);
        save_index++;

        // dumpcache_show();
        CACHE_LOCK();
        if (list_empty(&gb_free_lst) && gb_cache_save() == 0)
        {
            ERROR("save cache data fail, oldest data will lost");
        }
        CACHE_UNLOCK();

        if ((node = list_get_head(&gb_free_lst)) == NULL)
        {
            INFOR("data buf overflow,early will be deleted");
            if ((node = list_get_head(&gb_delay_lst)) == NULL &&
                (node = list_get_head(&gb_realtm_lst)) == NULL)
            {
                /* it should not be happened */
                ERROR("BIG ERROR: no buffer to use.");
                while (1);
            }
        }

        rpt = list_entry(node, gb_pack_t, link);
        rpt->len = gb_data_save_all(gbinf, rpt->data, uptime);
        rpt->seq = i + 1;
        rpt->list = &gb_realtm_lst;
        rpt->type = GB_RPTTYPE_REALTM;
        list_add_tail(&gb_realtm_lst, node);
    }

    DAT_UNLOCK();
}

void gb_savedat_set(uint8_t dat)
{
    DAT_LOCK();
    gb_save_dat = dat;
    DAT_UNLOCK();
}

uint8_t gb_savedat_get(void)
{
    uint8_t  tmp;
    DAT_LOCK();
    tmp = gb_save_dat;
    DAT_UNLOCK();
    return tmp ;
}

int gb_rptflag_set(void)
{
	gb_rptflag = 1;
	ERROR("set gb_rptflag 1");
	return 0;
}

static void
gb_data_periodic(gb_info_t *gbinf, int intv, uint64_t uptime)
{
    int period;
    static int ticks = 0, times = 0, triger = 0;

    if (gbinf && gbinf->warntrig)
    {
        unsigned time;
        gbinf->warntrig = 0;
        times = 30 + 1;

        if (gb_pendflag)
        {
            inspe_gb_data_flush_realtm();
            gb_data_flush_error();
        }
        else
        {
            triger = 1;
        }

        time = can_time(uptime); 
        ERROR("level 3 error start: %" PRIu64 ", %02d/%02d/%02d, %02d:%02d:%02d",
              uptime, RTC_YEAR(time), RTC_MON(time), RTC_DAY(time), RTC_HOUR(time), RTC_MIN(time), RTC_SEC(time));
    }

    ticks++;
    
    if ((times == 0) || (--times == 0))
    {
        gb_data_save_error(gbinf, uptime); 
        period = intv;
    }
    else
    {
        period = 1;
    }

    if(gb_rptflag)	
	{
		gb_rptflag = 0;
		ticks = period;
	}
    
    if (ticks >= period)
    {
        ticks = 0;
        gb_data_save_realtm(gbinf, uptime);
        if (triger)
        {
            triger = 0;
            gb_data_flush_error();
        }
    }
}

static int gb_data_noreport(void)
{
    int ret;

    DAT_LOCK();
    ret = list_empty(&gb_realtm_lst) && list_empty(&gb_delay_lst);
    DAT_UNLOCK();
    return ret;
}

void inspe_gb_data_flush_sending(void)
{
    list_t *node;

    DAT_LOCK();

    while ((node = list_get_tail(&gb_trans_lst)) != NULL)
    {
        gb_pack_t *pack = list_entry(node, gb_pack_t, link);

        list_add_head(pack->list, &pack->link);
    }

    DAT_UNLOCK();
}

void inspe_gb_data_set_intv(uint16_t intv)
{
    gb_datintv = intv;
}

int inspe_gb_data_get_intv(void)
{
    return gb_datintv;
}

void inspe_gb_data_set_pendflag(int flag)
{
    gb_pendflag = flag;
}

/*3级报警信息检查*/
static uint8_t gb_warnlev3_trig_check(gb_info_t *gbinf)
{
    int i = 0;
    uint32_t warninfo = 0; //报警信息
    for(i = 0; i < GB_MAX_WARN_INFO ; i++)
    {
        if((0xffffffff != gbinf->warn[2][i]) && (dbc_getsig(gbinf->warn[2][i])->curr_val))
		{
		   	warninfo |= 1 << i;
		}
    }

	gbinf->trigmsg = warninfo;

    /*满足三级触发条件 满足最高报警等级及报警信息bit置位*/
	if(gbinf->trigmsg > (1 << GB_WARN_ERRLEVEL))
	{
		ERROR("glinf->trigmsg: %08x",gbinf->trigmsg);
		return 1;    
	}
    
    return 0;
}


/* ------------------CAN callback------------------- */
static void
cancb_gb_data(unsigned event, long arg1, long arg2)
{
    if (event == CANEV_DATA)
    {
        // canpdu_t *pdu = CAN_ARGV_PDU(arg1);
        // for (int i = 0; i < arg2; i++, pdu = CAN_NEXT_PDU(pdu))
        // {
        // }
       // INFOR("CAN is updata");
    }
    else if (event == CANEV_ACTIVE)
    {
        canact = 1;
        INFOR("CAN is active");
    }
    else if (event == CANEV_DEACTIVE)
    {
        canact = 0;
        inspe_gb_data_clear_error();
        ERROR("CAN is deactive");
    }
    else if (event == CANEV_TAG)
    {

    }
    return;
}
DECLARE_CANCB(gb_data);

// void
// gb_data_update_gnss(GNSS_DATA *gnss_info_p)
// {
//     if(!gnss_info_p)return;

//     pthread_mutex_lock(&gps_info_mtx);
//     if (0 != (gbDataPosition.isValid = ((gnss_info_p->isValid) ? 1 : 0)))
//     {
//         DEBUG("gnss_state_info.longitude:%lf",gnss_info_p->longitude);
//         DEBUG("gnss_state_info.latitude :%lf",gnss_info_p->latitude);
//     }

//     if((gnss_info_p->longitude) && (gnss_info_p->latitude))
//     {
//         gbDataPosition.longitude = gb_data_gpsconv(gnss_info_p->longitude);
//         gbDataPosition.latitude  = gb_data_gpsconv(gnss_info_p->latitude);
//         gbDataPosition.isNorth   = (gnss_info_p->latitude > 0) ? 1 : 0;
//         gbDataPosition.isEast    = (gnss_info_p->longitude > 0) ? 1 : 0;
//     }
//     pthread_mutex_unlock(&gps_info_mtx);
//     return;
// }

static void 
gb_data_gbinf_init(gb_info_t *inf)
{
    assert(inf);

    int i;
    
    gb_info_t * tmp = inf->next;

    /* clear */
    memset(inf,0,sizeof(gb_info_t));
    inf->next = tmp;

    /* set default value */
    inf->vehi.vehi_type = GB_VEHITYPE_ELECT;

    /* batt infor */
    inf->batt.voltage = 0xffffffff;
    inf->batt.current = 0xffffffff;
    memset(inf->batt.cell,0xff,sizeof(inf->batt.cell));
    memset(inf->batt.temp,0xff,sizeof(inf->batt.temp));

    /* motor infor */
    for(i = 0;i<GB_MAX_MOTOR;i++)
    {
        memset(inf->motor[i].info,0xff,sizeof(inf->motor[i].info));
    }

    /* vehi infor */
    memset(inf->vehi.info,0xff,sizeof(inf->vehi.info));

    /* fuelcell infor*/
    memset(inf->fuelcell.info,0xff,sizeof(inf->fuelcell.info));
    memset(inf->fuelcell.temp,0xff,sizeof(inf->fuelcell.temp));

    /* engine infor */
    memset(inf->engin.info,0xff,sizeof(inf->engin.info));

    /* warn infor */
    memset(inf->warn,0xff,sizeof(inf->warn));
    //memset(inf->warn_sigid,0xff,sizeof(inf->warn_sigid));

    /* extr infor */
    memset(inf->extr,0xff,sizeof(inf->extr));
    
}

static int gb_error_data_reset()
{
    int i = 0;
    
    ERR_LOCK();
    if (GROUP_SIZE(gb_inf) > 0)
    {
        gb_errlst_head = &gb_errmem[0].link;
        list_init(gb_errlst_head);
        for (i = 1; i < GROUP_SIZE(gb_inf) * 30; i++)
        {
            gb_errmem[i].len = 0;
            gb_errmem[i].type = GB_RPTTYPE_DELAY;
            gb_errmem[i].list = &gb_delay_lst;
            list_add_tail(gb_errlst_head, &gb_errmem[i].link);
        }
    }
    else
    {
        gb_errlst_head = NULL;
    }
    ERR_UNLOCK();
    return 0;
}

// static int gb_data_change_battmp_cnt(gb_info_t *gbinf)
// {
//     unsigned int cell = 0, temp = 0;

//     batt_info_get_cell_temp_cnt(&cell, &temp);
// //    INFOR("cell cnt:%d, temp cnt:%d", cell, temp);
//     if(cell && temp)
//     {
//         if(cell != gbinf->batt.cell_cnt || temp != gbinf->batt.temp_cnt)
//         {
//             gbinf->batt.cell_cnt = cell;
//             gbinf->batt.temp_cnt = temp;

//             /* 单体数量发生了变化，重新初始化3级报警相关数据 */
//             INFOR("Battery count has changed,reset the error data list!");
//             gb_error_data_reset();
//         }
//     }

//     return 0;
// }

void ft_set_insp_warnflag(void)
{
    gb_inf->warntrig = 1;
}

/* ------------------DBC callback------------------- */

static int dbccb_gb_data(int event, long arg1, long arg2)
{
    static gb_info_t *gb_rld = NULL;
    int ret = 0;

    switch (event)
    {
    case DBC_EVENT_RELOAD:
    {
        INFOR("GB32960 module recv DBC_EVENT_RELOAD event");
        if (gb_inf) gb_rld = gb_inf->next;
        else gb_rld = gb_infmem;
        gearpos_tbl_use_flag = 0;
        gb_data_gbinf_init(gb_rld);
        break;
    }

    case DBC_EVENT_SURFIX:
        INFOR("recv DBC_EVENT_SURFIX event");
        ret = _gb_data_parse_surfix(gb_rld, (int)arg1, (const char *)arg2);
        break;

    case DBC_EVENT_DEFINE:
        INFOR("recv DBC_EVENT_DEFINE event");
        _gb_data_parse_define(gb_rld, (const char *)arg1);
        break;

    case DBC_EVENT_FINISHED:
        INFOR("GB32960 module recv DBCEV_FINISHED event");
        if (arg1 == 0)
        {
            int i;

            for (i = 0; i < gb_rld->batt.cell_cnt && gb_rld->batt.cell[i]; i++) {}
            if (i < gb_rld->batt.cell_cnt)
            {
                ERROR("battery cell defined in dbc is not incorrect");
                break;
            }

            for (i = 0; i < gb_rld->batt.temp_cnt && gb_rld->batt.temp[i]; i++) {}
            if (i < gb_rld->batt.temp_cnt)
            {
                ERROR("temperature defined in dbc is not incorrect");
                break;
            }

            gb_inf = gb_rld;
            for (i = 0; i < GB_MAX_WARN_INFO; i++)
            {
                if (gb_inf->warn[2][i] != 0xffffffff)
                {
                    dbc_setflag(gb_inf->warn[2][i], DBC_FLAG(gb_warn));
                }
            }

            ERR_LOCK();
            if (GROUP_SIZE(gb_inf) > 0)
            {
                gb_errlst_head = &gb_errmem[0].link;
                list_init(gb_errlst_head);
                for (i = 1; i < GROUP_SIZE(gb_inf) * 30; i++)
                {
                    gb_errmem[i].len = 0;
                    gb_errmem[i].type = GB_RPTTYPE_DELAY;
                    gb_errmem[i].list = &gb_delay_lst;
                    list_add_tail(gb_errlst_head, &gb_errmem[i].link);
                }
            }
            else
            {
                gb_errlst_head = NULL;
            }
            ERR_UNLOCK();

            inspe_gb_data_clear_report();
            INFOR("DBC load OK");
        }
        break;

    case DBC_EVENT_UPDATE:
        {
            const dbcsig_t *sig;
            if (gb_inf && dbc_tstflag((int)arg1, DBC_FLAG(gb_warn), 0))
            {
                sig = dbc_getsig((int)arg1);
                if ((sig->last_val == 0) && (sig->curr_val != 0) && (gb_warnlev3_trig_check(gb_inf)))
                {
                    ERROR("GB32960 warnning triggered");
                    gb_inf->warntrig = 1;
                }
            }
            break;
        }

    case DBC_EVENT_CANTAG: //p1:uptime(uint64_t*)
        {
            static uint64_t s_time = 0;
            uint64_t current_time;
            current_time = *((uint64_t *)arg1);
            if (0 == s_time)
            {
                s_time = current_time;
                INFOR("s_time is 0,get uptime:%lld", s_time);
            }
            if(gb_handle_control())break;
            // INFOR("-------%d %d %p %lld %lld",gb_savedat_get(),canact,(gb_inf),current_time,s_time );
            if (gb_savedat_get() && canact && gb_inf && ((current_time - s_time) >= 1000)) //1S
            {
                INFOR("=============dataintv %d",gb_datintv);
                s_time = current_time;
                /* save data */
                DEBUG("gb_dat_save: %u", gb_dat_save);
                if(gb_dat_save && get_gb_version())
                {
                    gb_data_periodic(gb_inf, gb_datintv, s_time);
                }
            }
        }
        break;
    default:
        break;
    }
    return ret;
}
DECLARE_DBCCB(gb_data);

static int
shcmd_errtrig(unsigned argc, const char **argv)
{
    uint16_t on;
    sh_print("GB32960 strigger error shell CMD\n");
    if (argc != 1)
    {
        sh_leave(-1, "Invalid argument '%s'\n", argv[1]);
    }

    if (sscanf(argv[0], "%hu", &on) != 1)
    {
        sh_leave(-2, "Invalid argument '%s'\n", argv[0]);
    };

    if (gb_inf)
    {
        if (!gb_inf->warntest && on)
        {
            gb_inf->warntrig = 1;
        }

        gb_inf->warntest = on;
    }
    sh_leave(0);
}
DECLARE_SHCMD(errtrig,
    "Trigger GB32960 error.",
    "Usage: errtrig <option>\n"
    "[option] could be one of below:\n"
    "   0   - Cancle trigger error\n"
    "   1   - Trigger error\n");


static int shcmd_clrcache(unsigned argc, const char **argv)
{
    sh_print("Clear GB32960 cache data\n");
    CACHE_LOCK();
    gb_index_r = 0;
    gb_index_w = 0;
    gb_cache_save_info(gb_index_r, gb_index_w);
    CACHE_UNLOCK();
    sh_leave(0);
}
DECLARE_SHCMD(clrcache,
    "clear GB32960 cahche info.",
    "Usage: clrcache \n");


static int shcmd_dumpcache(unsigned argc, const char **argv)
{
    int realtm_cnt = 0, delay_cnt = 0, free_cnt = 0 ,trans_cnt = 0;
    
    CACHE_LOCK();
    if (gb_index_w == gb_index_r)
    {
        sh_print("cache file is empty!\n");
    }
    else if (gb_index_w > gb_index_r)
    {
        sh_print("cache file package count:%d\n", gb_index_w - gb_index_r);
    }
    else if (gb_index_w < gb_index_r)
    {
        sh_print("cache file package count:%d\n", (gb_cache_size + gb_index_w - gb_index_r));
    }
    CACHE_UNLOCK();

    DAT_LOCK();
    realtm_cnt = list_count(&gb_realtm_lst);
    delay_cnt = list_count(&gb_delay_lst);
    free_cnt = list_count(&gb_free_lst);
    trans_cnt = list_count(&gb_trans_lst);
    DAT_UNLOCK();

    sh_print(
          "The data package in local RAM:\n\trealtm_lst count:%d\n\tdelay_lst count:%d\n\tfree_lst count:%d\n\ttrans_lst count:%d\n\ttotal count:%d\n", \
          realtm_cnt,
          delay_cnt, 
          free_cnt,
          trans_cnt,
          realtm_cnt + delay_cnt + trans_cnt);

    sh_leave(0);
}
DECLARE_SHCMD(dumpcache,
    "dump GB32960 cache info.",
    "Usage: dumpcache \n");


static int shcmd_gbsetintv(unsigned argc, const char **argv)
{
    uint16_t intv;
    sh_print("GB32960 set report data period shell CMD\n");
    if (argc != 1)
    {
        sh_leave(-1, "Invalid argument '%s'", argv[1]);
    }

    if (sscanf(argv[0], "%hu", &intv) != 1)
    {
        sh_leave(-2, "Invalid argument '%s'", argv[0]);
    }

    if (intv < 1 || intv > 100)
    {
        sh_leave(-3, "Invalid range '%u'", intv);
    }
    gb_datintv = intv;
    param_set_by_id_u64(GB_CFG_INSPECTION_DATAINTV, (uint64_t)gb_datintv,0);

    sh_leave(0);
}
DECLARE_SHCMD(gbsetintv,
    "set GB32960 data report period.",
    "Usage: gbsetintv <intv>\n"
    "<intv>:range is [1-100] \n");

static int shcmd_gbdatasave(unsigned argc, const char **argv)
{
    uint16_t intv;
    sh_print("set GB32960 data save enable.\n");
    if (argc != 1)
    {
        sh_leave(-1, "Invalid argument '%s'", argv[1]);
    }

    if (sscanf(argv[0], "%hu", &intv) != 1)
    {
        sh_leave(-2, "Invalid argument '%s'", argv[0]);
    }

    if (intv < 1 || intv > 100)
    {
        sh_leave(-3, "Invalid range '%u'", intv);
    }
    gb_dat_save = intv;
    param_set_by_id_u64(GB_CFG_DATSAVE, gb_dat_save,0);
    sh_print(" gb_dat_save:%d\r\n",gb_dat_save);
    sh_leave(0);

}
DECLARE_SHCMD(gbdatasave,
    "set GB32960 data save enable.",
    "Usage: gbdatasave <intv>\n"
    "<gbdatasave>:range is [0-1] \n");

static int shcmd_gbcachesize(unsigned argc, const char **argv)
{
    uint32_t intv;
    sh_print("set GB32960 data save enable.(需要设置2的幂次方,否则缓存大小判断失效)\n");
    if (argc != 1)
    {
        sh_leave(-1, "Invalid argument '%s'", argv[1]);
    }

    if (sscanf(argv[0], "%u", &intv) != 1)
    {
        sh_leave(-2, "Invalid argument '%s'", argv[0]);
    }

    gb_cache_size = intv;
    param_set_by_id_u64(GB_CFG_CACHSIZE, gb_cache_size,0);
    sh_leave(0);
}
DECLARE_SHCMD(gbcachesize,
    "set GB32960 data cache size",
    "Usage: gbcachesize <size>\n"
    "size is 2^n\n"
    "<gbcachesize>:range is [0-0xfffffffffffff] \n");


    

static int shcmd_gbdump(unsigned argc, const char **argv)
{
	sh_print("********************** shcmd_gbdump************************\n");

    if (gb_inf == NULL)
    {
        sh_print(" dbc file is not loaded\r\n");
    }
    else
    {
        sh_print(" [整体数据]\r\n");
        gb_disp_vinf(&gb_inf->vehi);

        if(gb_inf->vehi.vehi_type == GB_VEHITYPE_HYBIRD)
        // if(gb_inf->vehi.vehi_type == GB_VEHITYPE_ELECT)
        {
            int i;

            for (i = 0; i < gb_inf->motor_cnt; i++)
            {
                sh_print(" [电机数据 %d]\r\n", i + 1);
                gb_disp_minf(&gb_inf->motor[i]);
            }

            sh_print(" [燃油数据]\r\n");
            gb_disp_finf(&gb_inf->fuelcell);

            sh_print(" [电池数据]\r\n");
            gb_disp_binf(&gb_inf->batt);
            sh_print(" [极值数据]  \r\n");
            gb_disp_xinf(gb_inf->extr);
        }

        if(gb_inf->vehi.vehi_type == GB_VEHITYPE_HYBIRD)
        // if(gb_inf->vehi.vehi_type == GB_VEHITYPE_ELECT)
        {
            sh_print(" [发动机数据]\r\n");
            gb_disp_einf(&gb_inf->engin);
        }

        sh_print(" [报警数据-1\r\n");
        gb_disp_winf(gb_inf->warn[0]);
        sh_print(" [报警数据-2\r\n");
        gb_disp_winf(gb_inf->warn[1]);
        sh_print(" [报警数据-3\r\n");
        gb_disp_winf(gb_inf->warn[2]);
    }

	sh_leave(0);
}

DECLARE_SHCMD(gbdump,
    "show GB32960 signals information.",
    "Usage: gbdump\n");

static int shcmd_gbcanact(unsigned argc, const char **argv)
{
    int canflag;
    sh_print("set GB32960 can st.\n");
    if (argc != 1)
    {
        sh_leave(-1, "Invalid argument '%s'", argv[1]);
    }

    if (sscanf(argv[0], "%d", &canflag) != 1)
    {
        sh_leave(-2, "Invalid argument '%s'", argv[0]);
    }

    if (canflag < 0 || canflag > 5)
    {
        sh_leave(-3, "Invalid range '%d'", canflag);
    }
    canact = canflag;
    gb32960_can_st(canact);
    sh_print(" OK\r\n");
    sh_leave(0);

}
DECLARE_SHCMD(gbcanact,
    "set GB32960 data send enable.",
    "Usage: gbcanact <0/1>\n"
    "<gbdatasave>:simulate can active is 1,can deactive is 0\n");

