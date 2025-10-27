#include "foton_extend.h"
#include "timer.h"
#include "log_038.h"
#include "com_app_def.h"
#include "cfg_api.h"
#include "tbox_limit.h"
#include "diag.h"
#include "dir.h"
#include "gps_api.h"
#include "dev_api.h"
#include "diag.h"
#include "pm_api.h"
#include "cfg_api.h"
#include "sock_api.h"
#include "poweron_ecu_diag.h"
#include "file.h"
#include "foton_api.h"
#include "internal_signals.h"
#include "fault_sync.h"
#include "param.h"
#include "gl_fun_config.h"

/* tire pressure monitor typedef */
typedef enum
{
    FT_TIRE_LCN_FST_LEFT_OUT = 0x0,     //第一轴左外轮
    FT_TIRE_LCN_FST_LEFT_IN,            //第一轴左内轮
    FT_TIRE_LCN_FST_RIGHT_IN,           //第一轴右内轮
    FT_TIRE_LCN_FST_RIGHT_OUT,          //第一轴右外轮

    FT_TIRE_LCN_SED_LEFT_OUT = 0x10,    //第二轴左外伦
    FT_TIRE_LCN_SED_LEFT_IN,            //第二轴左内轮
    FT_TIRE_LCN_SED_RIGHT_IN,           //第二轴右内轮
    FT_TIRE_LCN_SED_RIGHT_OUT,          //第二轴右外轮

    FT_TIRE_LCN_THD_LEFT_OUT = 0x20,    //第三轴左外伦
    FT_TIRE_LCN_THD_LEFT_IN,            //第三轴左内轮
    FT_TIRE_LCN_THD_RIGHT_IN,           //第三轴右内轮
    FT_TIRE_LCN_THD_RIGHT_OUT,          //第三轴右外轮

    FT_TIRE_LCN_FUR_LEFT_OUT = 0x30,    //第四轴左外伦
    FT_TIRE_LCN_FUR_LEFT_IN,            //第四轴左内轮
    FT_TIRE_LCN_FUR_RIGHT_IN,           //第四轴右内轮
    FT_TIRE_LCN_FUR_RIGHT_OUT,          //第四轴右外轮34
}FT_TIRE_LOCATION_ST;
typedef struct
{
    uint8_t TireLocation;
    uint8_t TirePressure;
    uint16_t TireTemperature;
    uint32_t resever;
}__attribute__ ((packed)) FT_TIRE_TPMS1_CANMSG;

typedef struct
{
    uint8_t Press;  //压力
    uint16_t Temp;  //温度
}FT_TIRE_SIGLE_INFO;

typedef struct
{
    uint8_t block_id;
    uint16_t bitmap_valid;
    uint8_t bitmap;
    uint16_t info_len;
}__attribute__ ((packed)) FT_EX_DQ_TIRE_BLOCK_INFO;//数字量数据块信息数据格

#define FT_TIRE_TEMPER_BUS_MAX                  0xFB00
#define FT_TIRE_INFOR_CANID                 0x18FEF433
#define FT_TIRE_INDEX_CALC(index)           ((index&0x0F) + ( (index&0xF0) >> 4 )*4)
#define FT_TIRE_LOCATION_MAX                ( FT_TIRE_INDEX_CALC(FT_TIRE_LCN_FUR_RIGHT_OUT) + 1)
#define FT_TIRE_LOCATION_INVLID(index)      do{ if( (index&0x0F) > 3 || ( ( ( index&0xF0 ) >> 4 ) > 3 ) ) {ERROR("index error %d",index);return -1;} }while(0)
#define FT_TIRE_TEMP_BUS_TO_PHY(bus)        (bus * 0.03125) //精度为0.03125  偏置为-273
#define FT_TIRE_8103_L5_TIRE_INFO           0x10
#define FT_TIRE_L5_INFO_BITMAP_VALID        0x01
#define FT_TIRE_REPORT_CYCLE_MAX            (10*1000)
#define BYTESWAP16(x)  ( ((uint16_t)x & 0xFF00)>>8 | ((uint16_t)x & 0x00FF)<<8)
char tire_immly_report_st = 0;//1:allow logout 0:not allow logout
static FT_TIRE_SIGLE_INFO tire_info[FT_TIRE_LOCATION_MAX];

uint32_t ft_ext_tire_press_data_pack( uint8_t* buf ,uint32_t buf_size);
/* tire pressure monitor typedef end */

static timer_t ft_self_check_timer;
static timer_t ft_remotediag_msg_send_timer;
static char ft_self_check_status = SELF_CHECK_INIT;
static SELF_CHECK_DATA_STRUCT self_check_data;
int  ft_self_check_allow_login = 0;

extern int ft_pack_head(int type, int dir, uint8_t *buf);

#if 1
#define HREAT_DIFFE             1000



//static int g_flowid = 0;
static FT_EXT_DATA_PKG_STRUCT ft_ext_data_mem[FT_MAX_EXTEND_NODE];
static int ft_ext_data_index_r;
static int ft_ext_data_index_w;
static int ft_ext_index_get_flag = 0;
static list_t ft_ext_data_free_lst;
static list_t ft_ext_data_realtm_lst;
static list_t ft_ext_data_delay_lst;
static list_t ft_ext_data_trans_lst;
static SELF_CHECK_DATA_STRUCT self_check_data;
static pthread_mutex_t ft_ext_datamtx;

#define EXT_DATA_LOCK()          pthread_mutex_lock(&ft_ext_datamtx)
#define EXT_DATA_UNLOCK()        pthread_mutex_unlock(&ft_ext_datamtx)

static int ft_ext_data_cache_save_info(int index_r, int index_w);
extern int ft_checksum(uint8_t *data, int len);
extern uint32_t ft_data_gpsconv(double dddmm);

int ft_ext_data_nosending(void)
{
    int ret;

    EXT_DATA_LOCK();
    ret = list_empty(&ft_ext_data_trans_lst);
    EXT_DATA_UNLOCK();
    return ret;
}

FT_EXT_DATA_PKG_STRUCT *ft_ext_data_get_first_pack(list_t * list)
{
    list_t *node = NULL;
    EXT_DATA_LOCK();
    node = list_get_first(list);
    EXT_DATA_UNLOCK();
    return node == NULL ? NULL : list_entry(node, FT_EXT_DATA_PKG_STRUCT, link);;
}

void ft_ext_data_put_back(FT_EXT_DATA_PKG_STRUCT *pack)
{
    EXT_DATA_LOCK();
    list_insert_after(pack->list, &pack->link);
    EXT_DATA_UNLOCK();
}

void ft_ext_data_put_send(FT_EXT_DATA_PKG_STRUCT *pack)
{
    EXT_DATA_LOCK();
    list_insert_before(&ft_ext_data_trans_lst, &pack->link);
    EXT_DATA_UNLOCK();
}

void ft_ext_data_wait_back(FT_EXT_DATA_PKG_STRUCT *pack)
{
    EXT_DATA_LOCK();
    list_insert_after(&ft_ext_data_trans_lst, &pack->link);
    EXT_DATA_UNLOCK();
}

int ft_ext_data_cache_read(int fd, uint8_t *buf, int len)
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

int ft_ext_data_cache_write(int fd, uint8_t *buf, int len)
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

static int ft_ext_data_cache_check_sum(uint8_t *data, int len)
{
    uint8_t cs = 0;

    while (len--)
    {
        cs ^= *data++;
    }
    return cs;
}

static void ft_ext_data_cache_truncate(void)
{
    int fd;

    if (dir_exists(FT_EXTEND_CACHE_PATH) == 0 &&
        dir_make_path(FT_EXTEND_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_FOTON, "open ext_data_cache path fail, reset all index");
        ft_ext_data_index_r = ft_ext_data_index_w = 0;
        return;
    }

    if ((fd = open(FT_EXTEND_CACHE_PATH"aebs_dwarn_cache_data", O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open ext_data_cache_data fail, reset all index");
        ft_ext_data_index_r = ft_ext_data_index_w = 0;
        return;
    }

    log_o(LOG_FOTON, " %s was truncated ", FT_EXTEND_CACHE_PATH"ext_data_cache_data");
    close(fd);
}
static int ft_ext_data_cache_load_info(int *index_r, int *index_w)
{
    uint8_t info[9];
    int fd;

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */
    if (DIAG_EMMC_OK != dev_diag_get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -1; //formatting
    }

    /* RF_BUG00118-yuzm end-> */
    if ((fd = open(FT_EXTEND_CACHE_PATH"ext_data_cache_info", O_RDONLY)) < 0)
    {
        log_e(LOG_FOTON, "open ext_data_cache_info fail %s",strerror(errno));
        if(errno == 2)//No file result in Fail
        {
            log_e(LOG_FOTON,"create new file");
            if((fd = open( FT_EXTEND_CACHE_PATH"ext_data_cache_info" , O_CREAT)) >= 0)
            {
                close(fd);
            }
            if((fd = open( FT_EXTEND_CACHE_PATH"ext_data_cache_data" , O_CREAT)) >= 0)
            {
                close(fd);
            }
        }
        *index_r = *index_w = 0;
        return 1;
    }

    if (ft_ext_data_cache_read(fd, info, 9) != 9 || ft_ext_data_cache_check_sum(info, 8) != info[8])
    {
        log_e(LOG_FOTON, "read ext_data_cache_info fail %s",strerror(errno));
        *index_r = *index_w = 0;
        close(fd);
        return 2;
    }

    memcpy(index_r, info, 4);
    memcpy(index_w, info + 4, 4);

    close(fd);

    /* truncate file size to zero */
    if (*index_r == *index_w)
    {
        int index = *index_r;
        ft_ext_data_cache_truncate();

        *index_r = 0;
        *index_w = 0;
        ft_ext_data_cache_save_info(0, 0);
        log_o(LOG_FOTON, " index reset done, former(%d) index_r=%d, index_w=%d", index, *index_r, *index_w);
    }
    
    log_o(LOG_FOTON, "read ext_data_cache_info, index_r=%d, index_w=%d", *index_r, *index_w);
    return 0;
}

static int ft_ext_data_cache_save_info(int index_r, int index_w)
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
    if ((fd = open(FT_EXTEND_CACHE_PATH"ext_data_cache_info", O_RDWR | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open ext_data_cache_info fail");
        return -1;
    }

    memcpy(info, &index_r, 4);
    memcpy(info + 4, &index_w, 4);
    info[8] = ft_ext_data_cache_check_sum(info, 8);

    if (ft_ext_data_cache_write(fd, info, 9) != 9)
    {
        log_e(LOG_FOTON, "write ext_data_cache_info fail");
        close(fd);
        return -1;
    }

    close(fd);
    log_o(LOG_FOTON, "write ext_data_cache_info, index_r=%d, index_w=%d", index_r, index_w);
    return 0;
}

static int ft_ext_data_cache_save_pack(int fd, int index, FT_EXT_DATA_PKG_STRUCT *pack)
{
    int posi = index * sizeof(FT_EXT_DATA_PKG_STRUCT), size = sizeof(FT_EXT_DATA_PKG_STRUCT);
    return lseek(fd, posi, SEEK_SET) < 0 || ft_ext_data_cache_write(fd, (uint8_t *)pack, size) != size;
}

static int ft_ext_data_cache_load_pack(int fd, int index, FT_EXT_DATA_PKG_STRUCT *pack)
{
    int posi = index * sizeof(FT_EXT_DATA_PKG_STRUCT), size = sizeof(FT_EXT_DATA_PKG_STRUCT);
    return lseek(fd, posi, SEEK_SET) < 0 || ft_ext_data_cache_read(fd, (uint8_t *)pack, size) != size;
}

static int ft_ext_data_cache_load(void)
{
    int cnt = 0, fd;
    int checkLenCnt = 0;

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */
    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }
    if(ft_ext_index_get_flag)
    {
        if(ft_ext_data_cache_load_info(&ft_ext_data_index_r, &ft_ext_data_index_w) != 0)
        {
            log_e(LOG_FOTON,"load cache_info fail");
            return 0;
        }
        else
        {
            ft_ext_index_get_flag = 0;
        }
    }
    
    if (ft_ext_data_index_r == ft_ext_data_index_w)
    {
        ft_ext_data_index_r = ft_ext_data_index_w = 0;
        return 0;
    }

    /* RF_BUG00118-yuzm end-> */
    if ((fd = open(FT_EXTEND_CACHE_PATH"ext_data_cache_data", O_RDONLY)) < 0)
    {
        log_e(LOG_FOTON, "open ext_data_cache_data fail, reset all index");
        ft_ext_data_index_r = ft_ext_data_index_w;
        return 0;
    }

    while (cnt < FT_EXTEND_CACHE_GRADE && ft_ext_data_index_r != ft_ext_data_index_w)
    {
        FT_EXT_DATA_PKG_STRUCT *pack;
        list_t *node;

        //DAT_LOCK();
        if ((node = list_get_first(&ft_ext_data_free_lst)) == NULL)
        {
            /* it should not be happened */
            log_e(LOG_FOTON, "BIG ERROR: no enough buffer to load aebs_dwarn_cache.");
            while (1);
        }

        //DAT_UNLOCK();
        pack = list_entry(node, FT_EXT_DATA_PKG_STRUCT, link);

        if (ft_ext_data_cache_load_pack(fd, ft_ext_data_index_r, pack) != 0)
        {
            log_e(LOG_FOTON, "read ext_data_cache_data fail, index=%d", ft_ext_data_index_r);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_ext_data_index_r = ft_ext_data_index_w = 0;
            //DAT_LOCK();
            list_insert_before(&ft_ext_data_free_lst, node);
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
                log_e(LOG_FOTON, "read cache_data fail, index=%d", ft_ext_data_index_r);
                log_e(LOG_FOTON, "reset all index, cache will lost");
                ft_ext_data_index_r = ft_ext_data_index_w = 0;
                list_insert_before(&ft_ext_data_free_lst, node);
                ft_ext_data_cache_save_info(ft_ext_data_index_r, ft_ext_data_index_w);
                close(fd);
                file_delete(FT_EXTEND_CACHE_PATH"ext_data_cache_data");
                fd = 0;
                break;
            }
        }

        log_o(LOG_FOTON, "read data from ext_data_cache_data, index=%d", ft_ext_data_index_r);

        pack->list = &ft_ext_data_delay_lst;
        pack->type = 0x0E;//FT_EXTEND_CUSTOM_UP_RESEND;

        //DAT_LOCK();
        list_insert_before(&ft_ext_data_delay_lst, node);
        //DAT_UNLOCK();

        ft_ext_data_index_r = (ft_ext_data_index_r + 1) & FT_EXTEND_CACHE_MASK;
        cnt++;
    }

    if (cnt > 0)
    {
        log_o(LOG_FOTON, "read %d ext_data from aebs_dwarn_cache_data", cnt);
        ft_ext_data_cache_save_info(ft_ext_data_index_r, ft_ext_data_index_w);
    }

    close(fd);
    return cnt;
}
static int ft_ext_data_cache_save(void)
{
    int cnt = 0, fd;

    if (dir_exists(FT_EXTEND_CACHE_PATH) == 0 &&
        dir_make_path(FT_EXTEND_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_FOTON, "open ext_data_cache path fail, reset all index");
        ft_ext_data_index_r = ft_ext_data_index_w = 0;
        return 0;
    }

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */
    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    /* RF_BUG00118-yuzm end-> */
    if ((fd = open(FT_EXTEND_CACHE_PATH"ext_data_cache_data", O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open ext_data_cache_data fail, reset all index");
        ft_ext_data_index_r = ft_ext_data_index_w = 0;
        return 0;
    }

    while (cnt < FT_EXTEND_CACHE_GRADE)
    {
        FT_EXT_DATA_PKG_STRUCT *pack;
        list_t *node;

        //DAT_LOCK();
        if ((node = list_get_first(&ft_ext_data_delay_lst)) == NULL &&
            (node = list_get_first(&ft_ext_data_realtm_lst)) == NULL)
        {
            /* it should not be happened */
            log_e(LOG_FOTON, "BIG ERROR: no enough data to save ext_data cache.");

            while (1);
        }

        //DAT_UNLOCK();
        pack = list_entry(node, FT_EXT_DATA_PKG_STRUCT, link);

        if (ft_ext_data_cache_save_pack(fd, ft_ext_data_index_w, pack) != 0)
        {
            log_e(LOG_FOTON, "write ext_data_cache_data fail, aebs_dwarn_index=%d", ft_ext_data_index_w);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_ext_data_index_r = ft_ext_data_index_w = 0;
            //DAT_LOCK();
            list_insert_before(pack->list, node);
            //DAT_UNLOCK();
            break;
        }

        log_o(LOG_FOTON, "write data to ext_data_cache_data, index=%d", ft_ext_data_index_w);

        //DAT_LOCK();
        list_insert_before(&ft_ext_data_free_lst, node);
        //DAT_UNLOCK();

        ft_ext_data_index_w = (ft_ext_data_index_w + 1) & FT_EXTEND_CACHE_MASK;

        if (ft_ext_data_index_r == ft_ext_data_index_w)
        {
            log_e(LOG_FOTON, "ext_data_cache_data overflow, lost index=%d", ft_ext_data_index_r);
            ft_ext_data_index_r = (ft_ext_data_index_r + 1) & FT_EXTEND_CACHE_MASK;
        }

        cnt++;
    }

    if (cnt > 0)
    {
        log_o(LOG_FOTON, "write %d data to ext_data_cache_data", cnt);
        ft_ext_data_cache_save_info(ft_ext_data_index_r, ft_ext_data_index_w);
    }

    close(fd);
    return cnt;
}


int ft_ext_data_cache_save_all(void)
{
    int cnt = 0, fd;

    if (dir_exists(FT_EXTEND_CACHE_PATH) == 0 &&
        dir_make_path(FT_EXTEND_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_FOTON, "open ext_data_cache path fail, reset all index");
        ft_ext_data_index_r = ft_ext_data_index_w = 0;
        return 0;
    }

    /* <-begin RF_BUG00118-yuzm-2018/05/24-format failed when open/read/write. */
    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -2; //formatting
    }

    if(ft_ext_index_get_flag)
    {
        if(ft_ext_data_cache_load_info(&ft_ext_data_index_r, &ft_ext_data_index_w) != 0)
        {
            log_e(LOG_FOTON,"load cache_info fail");
            return 0;
        }
        else
        {
            ft_ext_index_get_flag = 0;
        }
    }
    /* RF_BUG00118-yuzm end-> */
    if ((fd = open(FT_EXTEND_CACHE_PATH"ext_data_cache_data", O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, "open ext_data_cache_data fail, reset all index");
        ft_ext_data_index_r = ft_ext_data_index_w = 0;
        return 0;
    }

    EXT_DATA_LOCK();

    while (!list_empty(&ft_ext_data_delay_lst) || !list_empty(&ft_ext_data_realtm_lst))
    {
        FT_EXT_DATA_PKG_STRUCT *pack;
        list_t *node = list_get_first(&ft_ext_data_delay_lst);

        if (node == NULL)
        {
            node = list_get_first(&ft_ext_data_realtm_lst);
        }

        pack = list_entry(node, FT_EXT_DATA_PKG_STRUCT, link);

        if (ft_ext_data_cache_save_pack(fd, ft_ext_data_index_w, pack) != 0)
        {
            log_e(LOG_FOTON, "write ext_data_cache_data fail, index=%d", ft_ext_data_index_w);
            log_e(LOG_FOTON, "reset all index, cache will lost");
            ft_ext_data_index_r = ft_ext_data_index_w = 0;
            //DAT_LOCK();
            list_insert_before(pack->list, node);
            //DAT_UNLOCK();
            break;
        }

        log_o(LOG_FOTON, "write data to ext_data_cache_data, index=%d", ft_ext_data_index_w);

        //DAT_LOCK();
        list_insert_before(&ft_ext_data_free_lst, node);
        //DAT_UNLOCK();

        ft_ext_data_index_w = (ft_ext_data_index_w + 1) & FT_EXTEND_CACHE_MASK;

        if (ft_ext_data_index_r == ft_ext_data_index_w)
        {
            log_e(LOG_FOTON, "ext_data_cache_data overflow, lost index=%d", ft_ext_data_index_r);
            ft_ext_data_index_r = (ft_ext_data_index_r + 1) & FT_EXTEND_CACHE_MASK;
        }

        cnt++;
    }

    EXT_DATA_UNLOCK();

    if (cnt > 0)
    {
        log_o(LOG_FOTON, "write %d data to ext_data_cache_data", cnt);
        ft_ext_data_cache_save_info(ft_ext_data_index_r, ft_ext_data_index_w);
    }

    close(fd);
    return cnt;
}


void ft_ext_data_put_free(ft_aebs_dwarn_pack_t *rpt)
{
    EXT_DATA_LOCK();
    list_insert_before(&ft_ext_data_free_lst, &rpt->link);
    EXT_DATA_UNLOCK();
}

FT_EXT_DATA_PKG_STRUCT* ft_ext_data_get_free_node(list_t *list, int dir)
{
    FT_EXT_DATA_PKG_STRUCT *rpt;
    list_t *node;

    if (list_empty(&ft_ext_data_free_lst) && ft_ext_data_cache_save() == 0)
    {
        log_e(LOG_FOTON, "cache data fail, oldest data will lost");
    }

    if ((node = list_get_first(&ft_ext_data_free_lst)) == NULL)
    {
        if ((node = list_get_first(&ft_ext_data_delay_lst)) == NULL &&
            (node = list_get_first(&ft_ext_data_realtm_lst)) == NULL)
        {
            /* it should not be happened */
            log_e(LOG_FOTON, "BIG ERROR: no buffer to use.");
            while (1);
        }
    }
    log_i(LOG_FOTON,"get unuse node");
    rpt = list_entry(node, FT_EXT_DATA_PKG_STRUCT, link);
    memset(rpt->data,0,sizeof(rpt->data));
    rpt->list = list;
    if (node_insert_before == dir)
    {
        list_insert_before(list, node);
    }
    else
    {
        list_insert_after(list, node);
    }

    return rpt;
}
FT_EXT_DATA_PKG_STRUCT *ft_ext_data_get_pack(void)
{
    list_t *node;

    EXT_DATA_LOCK();

    if ((node = list_get_first(&ft_ext_data_realtm_lst)) == NULL)
    {
        if( can_get_active_st() )
        {
            if (list_empty(&ft_ext_data_delay_lst))
            {
                ft_ext_data_cache_load();
            }
        }
        //   node = ft_emerg ? list_get_last(&ft_delay_lst) : list_get_first(&ft_delay_lst);
        node = list_get_last(&ft_ext_data_delay_lst);
    }

    EXT_DATA_UNLOCK();

    return node == NULL ? NULL : list_entry(node, FT_EXT_DATA_PKG_STRUCT, link);;
}

#if 0
static int ft_ext_get_flowid(void)
{
    static int day = 0;
    RTCTIME time;

    tm_get_abstime(&time);
    
    if ((g_flowid++ > 0xffffff)||(day != time.mday))
    {
        g_flowid = 0;
    }
    day = time.mday;
    return g_flowid;
}
#endif

int ft_ext_pkg_header(char* data, int len)
{
    RTCTIME time;
    int tmp_flowid = 0;

    tm_get_abstime(&time);
    //tmp_flowid = ft_ext_get_flowid();
	tmp_flowid = ft_get_extend_flowid();
	
    data[len++] = time.year - 2000;
    data[len++] = time.mon;
    data[len++] = time.mday;
    data[len++] = time.hour;
    data[len++] = time.min;
    data[len++] = time.sec;

    data[len++] = tmp_flowid >>16;
    data[len++] = tmp_flowid >>8;
    data[len++] = tmp_flowid;
    
    data[len++] = FT_EXTEND_PROCTOL_VERSION;
    data[len++] = FT_EXTEND_PROCTOL_SUB_VERSION; 

    return len;
}

#endif 

#if 1
uint32_t ft_power_diag_data_do_pkg(char* buf,int length)
{
    uint32_t len = 0;
    int w_pos = 0,data_len = 0;
    FT_EXT_DATA_PKG_STRUCT *rpt;

    rpt = ft_ext_data_get_free_node(&ft_ext_data_realtm_lst,node_insert_before);
    len = ft_ext_pkg_header((char*)rpt->data,len);
    rpt->data[len++] = (TBOX2TSP_POWER_DIAG_RPT >> 8) & 0xFF;
    rpt->data[len++] = TBOX2TSP_POWER_DIAG_RPT & 0xFF;
    w_pos = len;
    len += 2;
    memcpy((rpt->data)+len ,buf , length);
    len+= length;
    data_len = len -w_pos-2;
    rpt->data[w_pos++] = data_len>>8;
    rpt->data[w_pos++] = data_len;
    rpt->len = len;
    rpt->ack = 0;
    //rpt->flowid = ft_ext_get_flowid();
	rpt->flowid = ft_get_extend_flowid();
    rpt->cust_msgid = TBOX2TSP_POWER_DIAG_RPT;
    rpt->type = FT_EXTEND_UP;
    rpt->dir = 0xFE;
    poweron_logout = 0;
    return 0;
}
#endif
uint32_t ft_lc_event_pack_report(unsigned char* buf,int length)
{
    uint32_t len = 0;
    int w_pos = 0,data_len = 0;
    FT_EXT_DATA_PKG_STRUCT *rpt;

    rpt = ft_ext_data_get_free_node(&ft_ext_data_realtm_lst,node_insert_before);
    len = ft_ext_pkg_header((char*)rpt->data,len);
    rpt->data[len++] = (TBOX2TSP_EVENT_UP_REPORT >> 8) & 0xFF;
    rpt->data[len++] = TBOX2TSP_EVENT_UP_REPORT & 0xFF;
    w_pos = len;
    len += 2;
    memcpy((rpt->data)+len ,buf , length);
    len+= length;
    data_len = len -w_pos-2;
    rpt->data[w_pos++] = data_len>>8;
    rpt->data[w_pos++] = data_len;
    rpt->len = len;
    rpt->ack = 0;
	rpt->flowid = ft_get_extend_flowid();
    rpt->cust_msgid = TBOX2TSP_EVENT_UP_REPORT;
    rpt->type = FT_EXTEND_UP;
    rpt->dir = 0xFE;
    
    return 0;
}
uint32_t ft_lc_offline_pack_report(char* buf,int length)
{
    uint32_t len = 0;
    int w_pos = 0,data_len = 0;
    FT_EXT_DATA_PKG_STRUCT *rpt;

    rpt = ft_ext_data_get_free_node(&ft_ext_data_realtm_lst,node_insert_before);
    len = ft_ext_pkg_header((char*)rpt->data,len);
    rpt->data[len++] = (TBOX2TSP_LOCK_OFFLINE_RPT >> 8) & 0xFF;
    rpt->data[len++] = TBOX2TSP_LOCK_OFFLINE_RPT & 0xFF;
    w_pos = len;
    len += 2;
    memcpy((rpt->data)+len ,buf , length);
    len+= length;
    data_len = len -w_pos-2;
    rpt->data[w_pos++] = data_len>>8;
    rpt->data[w_pos++] = data_len;
    rpt->len = len;
    rpt->ack = 0;
	rpt->flowid = ft_get_extend_flowid();
    rpt->cust_msgid = TBOX2TSP_LOCK_OFFLINE_RPT;
    rpt->type = FT_EXTEND_UP;
    rpt->dir = 0xFE;
    return 0;
}

int ft_self_check_wakeup(ft_stat_t *state)
{
    unsigned char buf[1024];
    int length = 0,plen,mlen,res,datalen;
    int flowid;
    RTCTIME pack_time;

    length = ft_pack_head(0x0E,0xFE,buf);
    plen = length;
    length += 2;
    tm_get_abstime(&pack_time);

    buf[length++] = pack_time.year - 2000;
    buf[length++] = pack_time.mon;
    buf[length++] = pack_time.mday;
    buf[length++] = pack_time.hour;
    buf[length++] = pack_time.min;
    buf[length++] = pack_time.sec;

    flowid = ft_get_extend_flowid();
    buf[length++] = flowid >> 16;
    buf[length++] = flowid >> 8;
    buf[length++] = flowid;

    buf[length++] = FT_EXTEND_PROCTOL_VERSION;
    buf[length++] = FT_EXTEND_PROCTOL_SUB_VERSION;
    buf[length++] = (TBOX2TSP_SELFCHK_RPT >> 8) & 0xFF;
    buf[length++] = TBOX2TSP_SELFCHK_RPT & 0xFF;

    mlen = length;
    length += 2;

    log_o(LOG_FOTON,"wakeup time data from ins_buf");
    memcpy(buf+length, &self_check_data.buff[0] , self_check_data.length);
    datalen = self_check_data.length;

    length += datalen;
    buf[mlen] = datalen >> 8;
    buf[mlen+1] = datalen;
    buf[plen] = (length-plen-2)>> 8;
    buf[plen+1] = (length-plen-2);
    buf[length] = ft_checksum(buf + 2, length - 2);
    length++;
    res = sock_send_ext(state->socket, buf, length, NULL);
    protocol_dump(LOG_FOTON, "FOTON_SELF_CHECK", buf, length, 1);
    
    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        ft_reset(state);
    }
    else if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
	return 0;
}

/****************************************************************
function:     ft_self_check_wakesrc
description:  warning infomation detection 
input:        void
output:       warning infomation
return:       unsinged char
****************************************************************/
unsigned char ft_self_check_warn_info()
{
    unsigned char ret = 0,power_system = 0;
    unsigned short power_voltage = 0;
    int canstatus1 = 0,canstatus2 = 0;
    unsigned long long gps_ant = 0,gps_status = 0;

    param_get_by_id_u64(PARA_CFG_GPS_ANT_ST  ,&gps_ant   );
    param_get_by_id_u64(PARA_CFG_GPS_MODLE_ST,&gps_status);

    canstatus1 = internal_sig_get_by_id(INTERN_SIG_CAN1_BUSOFF_SLOW);
    canstatus2 = internal_sig_get_by_id(INTERN_SIG_CAN2_BUSOFF_SLOW);

    log_e(LOG_FOTON,"gps_status: %llu gps_ant: %llu can1: %d can2: %d"\
                ,gps_status,gps_ant,canstatus1,canstatus2);

    if (gps_status == 2)
    {
        STBIT(ret,0);
    }
    if (gps_ant == GPSANT_OPEN)
    {
        STBIT(ret,1);
    }
    else if (gps_ant == GPSANT_SHORT)
    {
        STBIT(ret,2);
    }

    power_system = get_funconfig_value(FUNC_SYS_VOLTAGE);
    power_voltage = internal_sig_get_workvolt();

    log_i(LOG_FOTON,"BAT SYSTEM: %d  POW_VOL: %d",power_system,power_voltage);
    if ( power_system == SYS_VOLTAGE_12V ) //12V
    {
        if ( power_voltage <= (10.5*1000) && (power_voltage > 5*1000) )
        {
            STBIT(ret,3);
        }    
        else if (power_voltage <= 5*1000)
        {
            STBIT(ret,4);
        }
    }
    else if (power_system == SYS_VOLTAGE_24V)//24V
    {
        if ( power_voltage <= (21*1000) && (power_voltage > 5*1000) )
        {
            STBIT(ret,3);
        }    
        else if (power_voltage <= 5*1000)
        {
            STBIT(ret,4);
        }
    }

    if (canstatus1 || canstatus2 )
    {
        STBIT(ret,5);
    }
    log_i(LOG_FOTON,"self-check warning : 0x%02x",ret);
    return ret;
}

/****************************************************************
function:     ft_self_check_wakesrc
description:  8109 event make up pack 
input:        unsigned char* buf
output:       void
return:       buf:message digit
****************************************************************/
int ft_self_check_data_get(unsigned char* buf)
{
    unsigned char* pbuf;
    int length = 0;
    static int longitude = 0,latitude = 0;
    short speed = 0,dir = 0;
    unsigned int fix = 0;
    unsigned char gps_status = 0;
    GPS_DATA gpsdata;
    pbuf = buf;
    fix = gps_get_fix_status();

    if (fix == GPS_FIX)
    {
        gps_get_snap(&gpsdata);
        gps_status = (gpsdata.is_north ? 0 : 0x02) | (gpsdata.is_east ? 0 : 0x04);
        longitude = ft_data_gpsconv(gpsdata.longitude);
        latitude = ft_data_gpsconv(gpsdata.latitude);
        dir = (short)((gpsdata.direction)*10);
        speed = (short)((gpsdata.knots)*10);
    }
    else
    {
        gps_status = 0x01;
    }
    
    log_i(LOG_FOTON,"pack for self check");
    
    pbuf[length++] = ft_self_check_warn_info();
    pbuf[length++] = gps_status;
    pbuf[length++] = longitude >> 24;
    pbuf[length++] = longitude >> 16;
    pbuf[length++] = longitude >> 8;
    pbuf[length++] = longitude;
    pbuf[length++] = latitude >> 24;
    pbuf[length++] = latitude >> 16;
    pbuf[length++] = latitude >> 8;
    pbuf[length++] = latitude;
    pbuf[length++] = speed >> 8;
    pbuf[length++] = speed;
    pbuf[length++] = dir >> 8;
    pbuf[length++] = dir;
    
    return length;
}


int ft_self_check_period(ft_stat_t *state)
{
    
    unsigned char buf[1024];
    int length = 0xFF,plen,mlen,res,datalen;
    int flowid;
    RTCTIME pack_time;

    length = ft_pack_head(FT_EXTEND_UP,0xFE,buf);
    plen = length;
    length += 2;
    tm_get_abstime(&pack_time);

    buf[length++] = pack_time.year - 2000;
    buf[length++] = pack_time.mon;
    buf[length++] = pack_time.mday;
    buf[length++] = pack_time.hour;
    buf[length++] = pack_time.min;
    buf[length++] = pack_time.sec;

    flowid = ft_get_extend_flowid();
    buf[length++] = flowid >> 16;
    buf[length++] = flowid >> 8;
    buf[length++] = flowid;

    buf[length++] = FT_EXTEND_PROCTOL_VERSION;
    buf[length++] = FT_EXTEND_PROCTOL_SUB_VERSION;
    buf[length++] = (TBOX2TSP_SELFCHK_RPT >> 8) & 0xFF;
    buf[length++] = TBOX2TSP_SELFCHK_RPT & 0xFF;

    mlen = length;
    length += 2;

    log_i(LOG_FOTON,"data from real time");
    datalen = ft_self_check_data_get(buf+length);

    length += datalen;
    buf[mlen] = datalen >> 8;
    buf[mlen+1] = datalen;
    buf[plen] = (length-plen-2)>> 8;
    buf[plen+1] = (length-plen-2);
    buf[length] = ft_checksum(buf + 2, length - 2);
    length += 1;
    res = sock_send_ext(state->socket, buf, length, NULL);
    protocol_dump(LOG_FOTON, "FOTON_SELF_CHECK", buf, length, 1);
    
    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        ft_reset(state);
    }
    else if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
	return 0;
}

int ft_self_check_wakesrc_report_det() //å®šæ—¶å”¤é†’é™åˆ¶è¡¥å‘
{
    // IG-ON not to detction
    if( dev_get_KL15_signal() )    return 0;

    unsigned wakesrc = internal_sig_get_by_id(INTERN_SIG_IO_WKUP_SRC);
    if( wakesrc == FTEX_WAKE_SRC_RTC )// RTC wake 
    {
        return 1;
    }
    else
    {
        return 0;
    }
}

void ft_do_self_check(ft_stat_t *state)
{
    static char time = 0;
    static char last_status = SELF_CHECK_INIT;

    if (ft_self_check_status != last_status)
    {
        time = 0;
        last_status = ft_self_check_status;
    }
    else
    {
        time++;
    }
//log_i(LOG_FOTON,"self-check time :%d status: %d online: %d",time,ft_self_check_status,state->online);
    switch (ft_self_check_status)
    {
        case SELF_CHECK_INIT:
        {
            if (time >= 5)
            {
                ft_self_check_status = SELF_CHECK_WAKEUP_SRC;
            }
            break;
        }
        case SELF_CHECK_WAKEUP_SRC:
        {
            unsigned wakesrc = 0;
            wakesrc = internal_sig_get_by_id(INTERN_SIG_IO_WKUP_SRC);
            log_o(LOG_FOTON,"wake source %d",wakesrc);

            if (wakesrc == FTEX_WAKE_SRC_RTC)//定时唤醒
            {
                //保持唤醒
                //pm_set_vir_on(PM_VIRON_RSON_WAKEUP);
                //st_set_vir_on(VIRON_WAKEUP);
                //log_i(LOG_FOTON, "set virtual-line on");
                ft_self_check_status = SELF_CHECK_GPS_STATUS;
            }
            else if ((wakesrc == FTEX_WAKE_F_CHARGE ) || (wakesrc == FTEX_WAKE_S_CHARGE ))//快慢充唤醒
            {
                ft_self_check_status = SELF_CHECK_CHARGE_STATUS;
            }
            else
            {
                log_o(LOG_FOTON,"wake source is not RTC %d",wakesrc);
                ft_self_check_status = SELF_CHECK_IGNON;
            }
            break;
        }
        case SELF_CHECK_GPS_STATUS:
        {
            if ((time >= 60) || (gps_get_fix_status() == GPS_FIX))
            {
                ft_forbit_sleep_set(FORBIT_SET,FT_FORBIT_SLEEP_ENUM_GPS_STATUS);
                ft_self_check_allow_login = 1;
                state->network = 1;
                memset(&self_check_data, 0, sizeof(SELF_CHECK_DATA_STRUCT));
                self_check_data.length = ft_self_check_data_get(&self_check_data.buff[0]);
                log_o(LOG_FOTON,"time: %d,  gps status: %d", time, gps_get_fix_status());
                ft_self_check_status = SELF_CHECK_LOGIN_STATUS;
            }
            break;
        }
        case SELF_CHECK_LOGIN_STATUS:
        {
            if (((state->online) 
                && (tm_get_time() - state->heartintv >= HREAT_DIFFE) 
                && (tm_get_time() - state->heartintv <= 2*HREAT_DIFFE)) //for satify testcase
                || (time >= 60))
            {
                if (state->online)
                {
                    ft_self_check_wakeup(state);
                }

                ft_self_check_allow_login = 0;
                log_o(LOG_FOTON, "set allow-login 0");

                //清除唤醒源
                //st_clean_vir_on(VIRON_WAKEUP);
                //pm_clear_vir_on(PM_VIRON_RSON_WAKEUP);
                //log_i(LOG_FOTON, "set virtual-line off");
                ft_self_check_status = SELF_CHECK_IGNON;
            }
            break;
        }
        case SELF_CHECK_IGNON:
        {
            unsigned short power_voltage = internal_sig_get_workvolt();//工作电压
            if ( ( state->online ) && ( dev_get_KL15_signal() == 1 || ft_self_check_allow_login == 1) && ( time >= 60 ) )
            {
                ft_self_check_period(state);
                log_o(LOG_FOTON,"report self-check data, for IGNON");
                time = 0;//keep ft_self_check_status = SELF_CHECK_IGNON
                if(ft_self_check_allow_login == 1)
                {
                    ft_self_check_allow_login = 0;
                }
            }
            else if(power_voltage <= 5)
            {
                ft_self_check_allow_login = 1;
                log_o(LOG_FOTON,"power vollow(%d),set allow-login 0",power_voltage);
            }
            break;
        }
        case SELF_CHECK_CHARGE_STATUS:
        {
            int pmst = 0;
            pmst = internal_sig_get_wakesrc();
            
            if (pmst & 0x006)   //20251027 判断on和usb状态
            {
                log_o(LOG_FOTON,"wakesrc,forbit sleep");
                ft_forbit_sleep_set(FORBIT_SET,FT_FORBIT_SLEEP_ENUM_ON_USB);
            }

            if ((pmst & 0x006) == 0 && ( time >= 10 ) )//判断on和usb状态
            {
                log_o(LOG_FOTON,"no wakesrc,set sleep");
                ft_forbit_sleep_set(FORBIT_CLR,FT_FORBIT_SLEEP_ENUM_ON_USB);
                ft_self_check_allow_login = 1;
                ft_self_check_status = SELF_CHECK_IGNON;
                time = 0;
            }
            else if ((pmst & 0x300) == 0 && ( time >= 6 ) )
            {
                log_o(LOG_FOTON,"SF charge down,set allow-login 0");
                ft_self_check_allow_login = 0;
            }
            else if ((pmst & 0x300) && ( time >= 3 ) )
            {
                time = 0;
                ft_forbit_sleep_set(FORBIT_SET,FT_FORBIT_SLEEP_ENUM_CHARGE_STATUS);
                state->network = 1;
                ft_self_check_allow_login = 1;
            }
            break;
        }
        default:
        {
            break;
        }
    }
}

void ft_init_self_check(void)
{
	log_i(LOG_FOTON,"self_check init");
    ft_self_check_status = SELF_CHECK_INIT;
}

static int ft_ext_data_pack_report(uint8_t *buf, FT_EXT_DATA_PKG_STRUCT *rpt)
{
    if(rpt == NULL)
    {
        log_e(LOG_FOTON,"input rpt is NULL");
        return 0;
    }
    int len;
    len = ft_pack_head(rpt->type, rpt->dir, buf);
    buf[len++] = rpt->len >> 8;
    buf[len++] = rpt->len;
    memcpy(buf + len, rpt->data, rpt->len);
    len += rpt->len;
    buf[len] = ft_checksum(buf + 2, len - 2);
    return len + 1;
}

int ft_extend_do_send(ft_stat_t *state, FT_EXT_DATA_PKG_STRUCT *rpt)
{
    uint8_t buf[1280];
    int len = 0;
    int out_len = 0;
    int timeout,timelen;
    
    timelen = sizeof(timeout);
    cfg_get_para(CFG_ITEM_FOTON_TIMEOUT, &timeout, (unsigned int*)&timelen);
    
    len = ft_ext_data_pack_report(buf, rpt);
    out_len = sock_send_ext(state->socket, buf, len, NULL);
    protocol_dump(LOG_FOTON, "FOTON_EXTEND", buf, len, 1);
    if (out_len < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        if (NULL != rpt)
        {
            ft_ext_data_put_back(rpt);
        }
        ft_reset(state);
        return out_len;
    }
    else if (rpt->ack)
    {
            rpt->time = tm_get_time() + timeout*1000*1000;
            ft_ext_data_put_send(rpt);
    }
    else 
    {
            ft_ext_data_put_free((ft_aebs_dwarn_pack_t *)rpt);
    }
    return out_len;
}

int ft_extend_do_timeout_chk(ft_stat_t *state)
{
    int ret = 0;
    FT_EXT_DATA_PKG_STRUCT *rpt;
    if ((rpt = ft_ext_data_get_first_pack(&ft_ext_data_trans_lst)) != NULL)
    {
        if (tm_get_time() > rpt->time )
        {
            log_e(LOG_FOTON, "communication timeout ");
            if (++rpt->trys > 3)
            {
                log_e(LOG_FOTON, "reach the maximum retry times, reset protocol");
                rpt->trys = 0;
            }
            else
            {
                log_e(LOG_FOTON, "retry [%d]", rpt->trys);
                ret = ft_extend_do_send(state, rpt);
            }
        }
        else 
        {
            ft_ext_data_put_send(rpt);
        }
    }
    return ret;
}

int ft_do_ext_data_send(ft_stat_t *state)
{
    if(ft_get_sms_allow_login() == 1 || ft_self_check_wakesrc_report_det() == 1)
    {
        return 0;
    }
    FT_EXT_DATA_PKG_STRUCT *rpt;
    int res=0;
    if ((rpt = ft_ext_data_get_pack()) != NULL)/*send realtm period data*/
    {
        state->waittime = tm_get_time();
        log_i(LOG_FOTON,"foton check send pack");
        rpt->trys = 0;
        res = ft_extend_do_send(state, rpt);
    }
    return res;
}

int ft_extend_init(INIT_PHASE phase)
{
	int ret = 0,i=0;
    int res = 0;
    switch (phase)
    {

		case INIT_PHASE_INSIDE:
            list_init(&ft_ext_data_realtm_lst);
            list_init(&ft_ext_data_delay_lst);
            list_init(&ft_ext_data_trans_lst);
            list_init(&ft_ext_data_free_lst);
            for (i = 0; i < FT_MAX_EXTEND_NODE; i++)
            {
                list_insert_before(&ft_ext_data_free_lst, &ft_ext_data_mem[i].link);
            }
            break;

        case INIT_PHASE_RESTORE:

			break;
        case INIT_PHASE_OUTSIDE:

			if ((res = ft_ext_data_cache_load_info(&ft_ext_data_index_r, &ft_ext_data_index_w)) != 0)
			{
				log_e(LOG_FOTON, "load cache_info fail");
                if(res < 0)
                {
                    ft_ext_index_get_flag = 1;
                }
			}
			ret |= tm_create(TIMER_REL, FT_SELF_CHECK_TIMEOUT, MPU_MID_FOTON,&ft_self_check_timer);
            tm_start(ft_self_check_timer, 1000, TIMER_TIMEOUT_REL_PERIOD);
            ret |= tm_create(TIMER_REL, FT_REMOTE_DIAG_MSG_SEND, MPU_MID_FOTON,&ft_remotediag_msg_send_timer);
            tm_start(ft_remotediag_msg_send_timer, 300, TIMER_TIMEOUT_REL_PERIOD);
            ft_ext_tire_init();
			break;
    }
	
	return ret;

}

int ft_extend_ctrl_do_send(unsigned char* data , int length , unsigned short event_id ,unsigned char dir)
{
    int ret = 0;
    uint32_t len = 0;
    int w_pos = 0,data_len = 0;
    FT_EXT_DATA_PKG_STRUCT *rpt;

    rpt = ft_ext_data_get_free_node(&ft_ext_data_realtm_lst,node_insert_before);
    len = ft_ext_pkg_header((char*)rpt->data,len);
    rpt->data[len++] = (event_id >> 8) & 0xFF;
    rpt->data[len++] = event_id & 0xFF;
    w_pos = len;
    len += 2;
    memcpy((rpt->data)+len ,data , length);
    len+= length;
    data_len = len -w_pos-2;
    rpt->data[w_pos++] = data_len>>8;
    rpt->data[w_pos++] = data_len;
    rpt->len = len;
    rpt->ack = 0;
	rpt->flowid = ft_get_extend_flowid();
    rpt->cust_msgid = event_id;
    rpt->type = FT_EXTEND_UP;//0x0E
    rpt->dir = dir;

    return ret;
}

/* tire pressure monitor port */
char ft_ext_get_tire_immly_report_st()
{
    return tire_immly_report_st;
}

void ft_ext_set_tire_immly_report_st(char value)
{
    tire_immly_report_st = value?1:0;
}

int tirepress_mon_enable_jdg()
{
    return 0;
    //cartype invalid，vehicle not pass through the production line
    // if( ft_get_cartype() == 0xFF)
    //     return 1;
    // else
    //     return 0;
}

int ft_ext_tire_info_immly_report(ft_stat_t *state)
{
    uint8_t sdata[1024], *plen;
    int slen, ulen, res;

    memset(sdata, 0, sizeof(sdata));
    slen = ft_pack_head(FT_EXTEND_UP, FT_EXTEND_UP_COMMAND, sdata);   //应答

    plen = sdata + slen;
    slen += 2;   //预留自已消息体长度

    slen += ft_ext_tire_press_data_pack( sdata + slen , 1024 - slen);
    ulen = slen - 24;//消息头

    *plen++ = ulen >> 8;
    *plen++ = ulen;
    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;

    pthread_mutex_lock(&send_mutex);
    res = sock_send_ext(state->socket, sdata, slen, NULL);
    protocol_dump(LOG_FOTON, "FOTON TIRE INFOR", sdata, slen, 1);
    if (res < 0)
    {
        log_e(LOG_FOTON, "socket send error, reset protocol");
        ft_reset(state);
        pthread_mutex_unlock(&send_mutex);
        return -1;
    }

    if (res == 0)
    {
        log_e(LOG_FOTON, "unack list is full, send is canceled");
    }
    pthread_mutex_unlock(&send_mutex);
    return 0;
}

uint32_t ft_ext_tire_info_block_pack( uint8_t* buf ,uint32_t buf_size )
{
    if( buf_size < FT_TIRE_LOCATION_MAX*2 || !buf )
    {
        ERROR( "buf is null or buf size small %u",buf_size);
        return 0;
    }

    uint32_t pack_len = 0,index=0;
    for( index = 0 ; index < FT_TIRE_LOCATION_MAX ; index++ )
    {
        buf[pack_len++] = tire_info[index].Press;
        buf[pack_len++] = tire_info[index].Temp >> 8;
        buf[pack_len++] = tire_info[index].Temp;
    }
    return pack_len;
}

uint32_t ft_ext_tire_press_data_pack( uint8_t* buf ,uint32_t buf_size)
{
    uint8_t temp_buff[1024]= {0};
    FT_EX_DQ_TIRE_BLOCK_INFO pack_head;
    const uint32_t head_len = sizeof(FT_EX_DQ_TIRE_BLOCK_INFO);

    pack_head.block_id = FT_TIRE_8103_L5_TIRE_INFO;//0x10
    pack_head.bitmap_valid = BYTESWAP16(FT_TIRE_L5_INFO_BITMAP_VALID);
    pack_head.bitmap = 0x01;
    uint32_t tire_info = ft_ext_tire_info_block_pack(temp_buff ,sizeof(temp_buff));
    pack_head.info_len = tire_info;
    pack_head.info_len = BYTESWAP16(pack_head.info_len);

    if( tire_info == 0|| buf_size < tire_info + head_len ) 
    {
        ERROR("input size %u head info len %u , total len %u",\
                buf_size , tire_info, tire_info + head_len );
        return 0;
    }
    memcpy( buf , (uint8_t*)&pack_head , head_len);
    memcpy( buf + head_len , temp_buff , tire_info);
    return tire_info + head_len;
}

uint32_t ft_ext_tire_press_upload()
{
    //if( tirepress_mon_enable_jdg() ) return 0;
    uint8_t buff[1024] = {0};
    uint32_t buff_len = 0,tire_len = 0;

    buff[buff_len++] = 0x00;
    buff[buff_len++] = 0x01;//总包数
    buff[buff_len++] = 0x00;
    buff[buff_len++] = 0x01;//本包序号
    buff[buff_len++] = 0x01;//包内数据总数
    buff[buff_len++] = 0x01;//数据组序号
    buff[buff_len++] = 0x01;//数据组内数据块个数

    tire_len = ft_ext_tire_press_data_pack( buff+buff_len , 1024-buff_len );
    if( tire_len == 0)return 1;

    buff_len += tire_len;

    uint32_t len = 0;
    int w_pos = 0,data_len = 0;
    FT_EXT_DATA_PKG_STRUCT *rpt;

    rpt = ft_ext_data_get_free_node(&ft_ext_data_realtm_lst,node_insert_before);
    len = ft_ext_pkg_header((char*)rpt->data,len);
    rpt->data[len++] = (TBOX2TSP_CANMSG_REPORT >> 8) & 0xFF;
    rpt->data[len++] = TBOX2TSP_CANMSG_REPORT & 0xFF;
    w_pos = len;
    len += 2;
    memcpy((rpt->data)+len ,buff , buff_len);
    len+= buff_len;
    data_len = len - w_pos - 2;
    rpt->data[w_pos++] = data_len >> 8;
    rpt->data[w_pos++] = data_len;
    rpt->len = len;
    rpt->ack = 0;
    rpt->flowid = ft_get_extend_flowid();
    rpt->cust_msgid = TBOX2TSP_CANMSG_REPORT;
    rpt->type = FT_EXTEND_UP;//0x0E
    rpt->dir = FT_EXTEND_UP_COMMAND;
    INFOR("pack down ");
    return 0;
}

//解析CAN报文，存储数据
uint32_t ft_ext_tire_canmsg_analysis( uint32_t canid , uint8_t* msg)
{
    if( canid != FT_TIRE_INFOR_CANID || !msg ) return -1;
    FT_TIRE_TPMS1_CANMSG* tire_data = (FT_TIRE_TPMS1_CANMSG*)msg;
    FT_TIRE_LOCATION_INVLID( tire_data->TireLocation );
    uint32_t tire_cur_index = FT_TIRE_INDEX_CALC( tire_data->TireLocation );

    tire_info[tire_cur_index].Press = tire_data->TirePressure;
    if( tire_data->TireTemperature > FT_TIRE_TEMPER_BUS_MAX )
        tire_info[tire_cur_index].Temp = 0xFFFF;
    else
        tire_info[tire_cur_index].Temp  = (uint16_t)FT_TIRE_TEMP_BUS_TO_PHY(tire_data->TireTemperature);
    return 0;
}

int ft_ext_tire_press_canevtag( uint64_t cur_time )
{
    static uint8_t on_last = 0;
    static uint64_t last_time = 0;
    uint8_t on_cur = dev_get_KL15_signal();

    if( on_last != on_cur )
    {
        if( on_cur )//off -> on
        {
            ft_ext_set_tire_immly_report_st(0);
            last_time = cur_time;
        }
        else// on -> off
        {
            TCOM_MSG_HEADER msg;
            msg.sender   = MPU_MID_FOTON;
            msg.receiver = MPU_MID_FOTON;
            msg.msglen   = 0;
            msg.msgid    = FT_MSG_TIRE_PRESS_IMMLY_REPORT;
            tcom_send_msg(&msg, NULL);
        }
    }
    on_last = on_cur;
    if( on_cur && (cur_time - last_time) >= FT_TIRE_REPORT_CYCLE_MAX )
    {
        ft_ext_tire_press_upload();
        last_time = cur_time;
    }
    return 0;
}
void ft_ext_tire_init()
{
    memset( tire_info , 0xFF , sizeof(tire_info));
}
/* tire pressure monitor port end */


