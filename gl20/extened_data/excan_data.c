#include <pthread.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <dirent.h>
#include "dir.h"
#include "CANFIFO.h"
#include "init.h"
#include "can.h"
#include "error.h"
#include "param.h"
#include "shell.h"
#include "excan_data.h"
#include "excan_file.h"
#include "list.h"
#include "emmc.h"
#include "gl_fun_config.h"

//ExDataInfo ex_data_info = {0};
//ExFileCfgInfo g_ex_file_cfg = {0};

//static char zip_file_name[128];
//static int g_RetState_flag = 0; /*查询扩展数据状态标志*/
//static VehicleParam_QueryPar g_QueryPar = {0}; /*查询扩展数据状态参数*/
//static int g_SetState_flag = 0; /*设置扩展数据状态标志*/
//static char g_SetState_err_msg[64] = {0};   /*设置扩展数据状态错误消息*/

//static char g20_need_ack = 0;        /*2.0平台是否需要ack*/

#if EXCAN_GL20_FUNC_ENABLE

#define EX_CACHE_GRADE  5

static int ex_index_r = 0;
static int ex_index_w = 0;
static int ex_cache_fd = -1;
static u32 ex_cache_maxsize;
static int excan_packnum = 0;

static int excan_suspend = 0;

static  ex_file_t exfile;

static uint8_t excan_emmc_status_ok = 0;
static pthread_mutex_t excan_emmcst_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define PACK_EXCAN_DATA_LEN_MAX  8192

static char excan_sequenceId[SEQUENCEIDLENMAX] = {0}; //命令ID


typedef struct
{
    uint8_t  data[PACK_EXCAN_DATA_LEN_MAX];
    uint32_t len;
    uint64_t timestamp;
    list_t *list;
    list_t  link;
} excan_pack_t;


#define EXCAN_REPORT_MAX    100
static list_t     excan_free_lst;
static list_t     excan_real_lst;


static pthread_mutex_t excan_datmtx  = PTHREAD_MUTEX_INITIALIZER;
#define EXCAN_DAT_LOCK()          pthread_mutex_lock(&excan_datmtx)
#define EXCAN_DAT_UNLOCK()        pthread_mutex_unlock(&excan_datmtx)

pthread_mutex_t  excan_cachemtx  = PTHREAD_MUTEX_INITIALIZER;
#define EXACN_CACHE_LOCK()     pthread_mutex_lock(&excan_cachemtx)
#define EXACN_CACHE_UNLOCK()   pthread_mutex_unlock(&excan_cachemtx)


static pthread_mutex_t rwcan_datmtx  = PTHREAD_MUTEX_INITIALIZER;
#define RWCAN_DAT_LOCK()          pthread_mutex_lock(&rwcan_datmtx)
#define RWCAN_DAT_UNLOCK()        pthread_mutex_unlock(&rwcan_datmtx)




static MainParam Excan_MainParam = MainParam_init_default;
static VehicleParam Excan_VehicleParam = VehicleParam_init_zero;
excan_pack_t   excan_datmem[EXCAN_REPORT_MAX];
static uint8_t excan_datbuf[PACK_EXCAN_DATA_LEN_MAX] = {0};


static Can_Fifo_t  ExCanFifo;
static Can_Fifo_t  RwcanFifo;



static int excan_data_cache_load(void);
static int ex_cache_load_info(int *index_r, int *index_w);
static int exconfig_file_backup(char *srcpath, char *bakpath);




int64_t rtc_get_timestamp(void)
{
    unsigned time_s, time_ms;
    int64_t timestamp_s;
    int64_t timestamp_ms;

    rtc_gettime(&time_s, &time_ms);
    timestamp_s = rtc_time2sec(time_s) + UnixSec_20000101;
    timestamp_ms = 1000 * timestamp_s + (time_ms % 1000);
    return timestamp_ms;
}

int64_t get_can_timestamp(uint16_t can_ms)
{
    unsigned time_s, time_ms;
    int64_t timestamp_s;
    int64_t timestamp_ms;

    rtc_gettime(&time_s, &time_ms);
    timestamp_s = rtc_time2sec(time_s) + UnixSec_20000101;
    timestamp_ms = 1000 * timestamp_s + (can_ms % 1000);
    return timestamp_ms;
}


int excan_sequenceId_set(char *sequenceid)
{
    if(sequenceid && strlen(sequenceid) < SEQUENCEIDLENMAX)
    {
         memset(excan_sequenceId, 0x0 ,sizeof(excan_sequenceId)) ;
         strcpy(excan_sequenceId,sequenceid);
    }
   
    return 0;
}


int excan_data_init(void)
{
    int i = 0;
    list_init(&excan_free_lst);
    list_init(&excan_real_lst);
    memset((void*)&exfile,0x0,sizeof( exfile));
    pthread_mutex_init(&excan_datmtx, NULL);
    pthread_mutex_init(&excan_cachemtx, NULL);  
    pthread_mutex_init(&rwcan_datmtx, NULL);  
    pthread_mutex_init(&excan_emmcst_mtx, NULL);
    memset((void*)&ExCanFifo, 0x0 ,sizeof(ExCanFifo)) ;
    memset((void*)&RwcanFifo, 0x0 ,sizeof(RwcanFifo)) ;
	excan_emmc_status_set(0);

    EXCAN_DAT_LOCK();

    for (i = 0; i < EXCAN_REPORT_MAX; i++)
    {
        list_add_tail(&excan_free_lst, &excan_datmem[i].link);
    }
    EXCAN_DAT_UNLOCK();

    /*参数获取*/
    if(param_get_by_id_u32(PARA_CFG_GL20_EXCAN_FILE_SIZE, &ex_cache_maxsize))
    {
        ERROR("Fail to get active flag from configfile");
    }
   
    return 0;
}


void excan_data_put_send(excan_pack_t *pack)
{
    EXCAN_DAT_LOCK();
    list_add_head(&excan_free_lst, &pack->link);
    EXCAN_DAT_UNLOCK();
}

void excan_data_put_back(excan_pack_t *pack)
{
    EXCAN_DAT_LOCK();
    list_add_tail(pack->list, &pack->link);
    EXCAN_DAT_UNLOCK();

}

excan_pack_t *excan_data_get_pack(void)
{
    list_t *node;

    EXCAN_DAT_LOCK();
    if ((node = list_get_head(&excan_real_lst)) == NULL)
    {
        /* if gl20_realtm_lst and gl20_delay_lst are both empty,load data from cache file */
        {
            EXACN_CACHE_LOCK();
            excan_data_cache_load();
            EXACN_CACHE_UNLOCK();
        }
        node =  list_get_head(&excan_real_lst);
    }
    EXCAN_DAT_UNLOCK();
    return node == NULL ? NULL : list_entry(node, excan_pack_t, link);
  
}



/****************************************************************
 * function:     exdata_write
 * description:  write data to file
 * input:        fd,file descriptor
 *               buf,
 *               len,write data len
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int exdata_write(int fd, const uint8_t *buf, int len)
{
    int wlen = 0;
    int ret;

    while (wlen < len)
    {
        /* test_geely if EMMC is mount OK�� TBD */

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
 * function:     exdata_read
 * description:  data  read
 * input:        fd,file descriptor
 *               len,read data len
 * output:       buf
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int exdata_read(int fd, uint8_t *buf, int len)
{
    int rlen = 0;
    int ret;

    while (rlen < len)
    {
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
 * function:     write_excaninfo_from_flash
 * description:  write excaninfo to file
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
int write_excancfg_to_emmc(const u8* buf, u16 len)
{
    int fd;
    struct stat exstat;

    /* check if EMMC is mount OK*/
    if(!excan_emmc_status_get())
    {
        ERROR("emmc is not ok");
        return -1;
    }

    /* create dir */
    if (stat(EX_CACHE_PATH, &exstat) < 0 &&
        mkdir(EX_CACHE_PATH, 1))
    {
        ERROR("Fail to create dir");
        return -1;
    }

    /* open file */
    if((fd = open(EX_CACHE_PATH"config", O_WRONLY | O_CREAT)) <0){
        ERROR("Fail to open exdata_config");
        return -1;
    }

    /* write data */
    if (exdata_write(fd, buf, len) != len){
        ERROR("Fail to write exdata_config");
        close(fd);
        return -1;
    }
    close(fd);
    return 0;
}

/****************************************************************
 * function:     read_excancfg_from_emmc
 * description:  read excaninfo to file
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
int read_excancfg_from_emmc(u8* buf, u16 len)
{
    int fd;
    struct stat exstat;
    int ret = 0;
    
    /* check if EMMC is mount OK*/
	#if 0
    if(emmc_st()!= EMMC_ST_OK)
    {
        ERROR("emmc is not ok");
        return -1;
    }
	#endif

    /* create dir */
    if (stat(EX_CACHE_PATH, &exstat) < 0 &&
        mkdir(EX_CACHE_PATH, 1))
    {
        ERROR("Fail to create dir");
        return -1;
    }

    /* open file */
    if((fd = open(EX_CACHE_PATH"config", O_RDONLY)) < 0){
        ERROR("Fail to open exdata_config");
        return -1;
    }
   
    /* read data */
    ret = exdata_read(fd, buf, len);

	if(ret <= 0)
	{
		ERROR("Fail to read exdata_config");		
		close(fd);
		return -1;
	}
	
    close(fd);
    return 0;
}

/****************************************************************
 * function:     ex_cache_check_sum
 * description:  calculate checksum
 * input:        data,
 *               len,data len
 * output:       none
 * return:       int,checksum
 ****************************************************************/
static int ex_cache_check_sum(uint8_t *data, int len)
{
    uint8_t cs = 0;

    while (len--)
    {
        cs ^= *data++;
    }

    return cs;
}

/****************************************************************
 * function:     ex_cache_save_info
 * description:  write cache information to file
 * input:        index_r : cache read index
 *               index_w : cache write index
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
int ex_cache_save_info(int index_r, int index_w)
{
    uint8_t info[9];
    int fd;
    struct stat exstat;
    
    /* check if EMMC is mount OK*/
    if(!excan_emmc_status_get())
    {
        ERROR("emmc is not ok");
        return -1;
    }

    /* create dir */
    if (stat(EX_CACHE_PATH, &exstat) < 0 &&
        mkdir(EX_CACHE_PATH, 1))
    {
        ERROR("Fail to create dir, reset all index");
        ex_index_r = ex_index_w = 0;
        return -1;
    }
   
    if((fd = open(EX_CACHE_PATH"cache_info", O_RDWR | O_CREAT)) < 0)
    {
        ERROR("Fail to open excache_info:%08x",fd);
        return -1;
    }

    memcpy(info, &index_r, 4);
    memcpy(info + 4, &index_w, 4);
    info[8] = ex_cache_check_sum(info, 8);

    if (exdata_write(fd, info, 9) != 9)
    {
        ERROR("Fail to write cache_info");
        close(fd);
        return -1;
    }

    close(fd);
    INFOR("write cache_info, index_r=%d, index_w=%d", index_r, index_w);
    return 0;
}

/****************************************************************
 * function:     ex_cache_load_info
 * description:  load data cache information
 * input:        none
 * output:       index_r : cache read index
 *               index_w : cache write index
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int ex_cache_load_info(int *index_r, int *index_w)
{

    uint8_t info[9];
    int fd;
    struct stat exstat;

    /* create dir */
    if (stat(EX_CACHE_PATH, &exstat) < 0 &&
        mkdir(EX_CACHE_PATH, 1))
    {
        ERROR("Fail to create dir, reset all index");
        *index_r = *index_w = 0;
        return -1;
    }

    DEBUG("start to load excache info from file");

    if((fd = open(EX_CACHE_PATH"cache_info", O_RDWR|O_CREAT)) <0)
    {
        ERROR("Fail to open excache_info");
        *index_r = *index_w = 0;
        return -1;
    }

    if (exdata_read(fd, info, 9) != 9 || ex_cache_check_sum(info, 8) != info[8])
    {
        ERROR("Fail to read excache_info");
        *index_r = *index_w = 0;
        close(fd);
        return -1;
    }

    memcpy(index_r, info, 4);
    memcpy(index_w, info + 4, 4);
    close(fd);
    INFOR("read excache_info, index_r=%d, index_w=%d", *index_r, *index_w);
    return 0;
}


int write_ex_error(void)
{
    struct stat exstat;

    /* check if EMMC is mount OK*/
    if(!excan_emmc_status_get())
    {
        ERROR("emmc is not ok");
        return -1;
    }

    ERROR("write_exdata_error");
    /* create dir */
    if (stat(EX_CACHE_PATH, &exstat) < 0 &&
        mkdir(EX_CACHE_PATH, 1))
    {
        ERROR("Fail to create dir, reset all index");
        ex_index_r = ex_index_w = 0;
        return -1;
    }
    close(ex_cache_fd);
    ex_cache_fd = -1;
    ex_index_r = ex_index_w = 0;
    if((ex_cache_fd = open(EX_CACHE_PATH"cache_data", O_RDWR | O_CREAT)) <0){
        ex_index_r = ex_index_w = 0;
        ERROR("Fail to open cache_data, reset all index");
    }
    ex_cache_save_info(ex_index_r, ex_index_w);
    return 0;
}



/****************************************************************
 * function:     ex_cache_read
 * description:  ex_cache read
 * input:        fd,file descriptor
 *               len,read data len
 * output:       buf
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
int ex_cache_read(int fd, uint8_t *buf, int len)
{
    int rlen = 0;
    int ret;

    while (rlen < len)
    {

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
 * function:     ex_cache_write
 * description:  write data to cache
 * input:        fd,file descriptor
 *               buf,
 *               len,write data len
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
int 
ex_cache_write(int fd, uint8_t *buf, int len)
{
    int wlen = 0;
    int ret;

    while (wlen < len)
    {
        /* test if EMMC is mount OKï¿½ï¿½ TBD */
        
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
 * function:     ex_cache_save_pack
 * description:  save one package data to cache file
 * input:        fd,file descriptor
 *               index,write index
 *               pack
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int 
ex_cache_save_pack(int fd, int index, excan_pack_t *pack)
{
    int posi;
    int size = sizeof(excan_pack_t);
    posi = index * sizeof(excan_pack_t);
    return lseek(fd, posi, 0) < 0 || ex_cache_write(fd, (uint8_t *)pack, size) != size;
}


/****************************************************************
 * function:     excan_data_cache_save
 * description:  save one package data to cache file
 * input:        fd,file descriptor
 *               index,write index
 *               pack
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int 
excan_data_cache_save(void)
{
    int cnt = 0, fd;
    struct stat stat_f;

    if(!excan_emmc_status_get())
    {
        ERROR("emmc is not ok");
        return 0;
    }

    /* create dir */
    if (stat(EX_CACHE_PATH, &stat_f) < 0 &&
        mkdir(EX_CACHE_PATH, 1))
    {
        ERROR("Fail to create dir, reset all index");
        ex_index_r = ex_index_w = 0;
        return 0;
    }

    /* check if EMMC is mount OK,TBD */

    if ((fd = open(EX_CACHE_PATH"cache_data", O_WRONLY | O_CREAT)) < 0)
    {
        ERROR("Fail to open cache_data, reset all index");
        ex_index_r = ex_index_w = 0;
        return 0;
    }

    while (cnt < EX_CACHE_GRADE)
    {
        excan_pack_t *pack;
        list_t *node;

        if ((node = list_get_head(&excan_real_lst)) == NULL)
        {
            /* it should not be happened */
            ERROR("BIG ERROR: no enough data to save cache.");
            while (1);
        }

        pack = list_entry(node, excan_pack_t, link);

        if (ex_cache_save_pack(fd, ex_index_w, pack) != 0)
        {
            ERROR("write cache_data fail, index=%d", ex_index_w);
            ERROR("reset all index, cache will lost");
            ex_index_r = ex_index_w = 0;

            list_add_head(pack->list, node);
            break;
        }

        list_add_head(&excan_free_lst, node);

        ex_index_w = (ex_index_w + 1) & (ex_cache_maxsize - 1);
        
        INFOR("write index:%d", ex_index_w);

        if (ex_index_r == ex_index_w)
        {
            ERROR("cache_data overflow, lost index=%d", ex_index_r);
            ex_index_r = (ex_index_r + 1) & (ex_cache_maxsize - 1);
        }

        cnt++;
    }

    if (cnt > 0)
    {
        INFOR("write %d data to cache_data", cnt);
        ex_cache_save_info(ex_index_r, ex_index_w);
    }

    close(fd);
    
    return cnt;
}
/****************************************************************
 * function:     ex_cache_load_pack
 * description:  load one package data from cache file
 * input:        fd,file descriptor
 *               index,read index
 *               pack
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int 
ex_cache_load_pack(int fd, int index, excan_pack_t *pack)
{
    int posi;
    int size = sizeof(excan_pack_t);
    posi = index * sizeof(excan_pack_t);
    return lseek(fd, posi, 0) < 0 || ex_cache_read(fd, (uint8_t *)pack, size) != size;
}

/****************************************************************
 * function:     ex_cache_load
 * description:  load EX_CACHE_GRADE packages data from cache file
 * input:        none
 * output:       none
 * return:       int, package cnt
 ****************************************************************/
static int 
excan_data_cache_load(void)
{
    int cnt = 0, fd;

    if (ex_index_r == ex_index_w)
    {
        return 0;
    }

    /* check if EMMC is mount OK,TBD */
    if(!excan_emmc_status_get())
    {
        //ERROR("emmc is not ok");
        return 0;
    }
    
    if ((fd = open(EX_CACHE_PATH"cache_data", O_RDONLY)) < 0)
    {
        ERROR("Fail to open cache_data, reset all index");

        ex_index_r = ex_index_w;
        return 0;
    }

    while (cnt < EX_CACHE_GRADE && ex_index_r != ex_index_w)
    {
        excan_pack_t *pack;
        list_t *node;

        if ((node = list_get_head(&excan_free_lst)) == NULL)
        {
            /* it should not be happened */
            ERROR("BIG ERROR: no enough buffer to load cache.");

            while (1);
        }

        pack = list_entry(node, excan_pack_t, link);

        if (ex_cache_load_pack(fd, ex_index_r, pack) != 0)
        {
            ERROR("read cache_data fail, index=%d", ex_index_r);
            ERROR("reset all index, cache will lost");
            ex_index_r = ex_index_w = 0;
            list_add_head(&excan_free_lst, node);

            break;
        }

        ERROR("read data from cache_data, index_r= %d,index_w= %d", ex_index_r,ex_index_w);

        pack->list = &excan_real_lst;

        list_add_head(&excan_real_lst, node);

        ex_index_r = (ex_index_r + 1) & (ex_cache_maxsize - 1);
        cnt++;
    }

    if (cnt > 0)
    {
        INFOR("read %d data from cache_data", cnt);
        ex_cache_save_info(ex_index_r, ex_index_w);
    }

    close(fd);
    return cnt;
}


/*
 * function:     ex_data_exit
 * description:  扩展数据退出函数
 * return:       int
 * */
int ex_data_exit(void)
{
    //if(ex_data_info.ex_fd > 0){
    //    close(ex_data_info.ex_fd);
    //}

    if(ex_cache_fd > 0){
        close(ex_cache_fd);
    }
    return 0;
}

#if EXCAN_GL20_FUNC_ENABLE
int extendData_report(gl20_t *gl20)
{
    excan_pack_t *rpt;
    size_t plsz = 0;

    if (gl20->state.wait)
    {
        return -1;
    }

    if(excan_suspend)
    {
        return -1;
    }
    
    if ((rpt = excan_data_get_pack()) != NULL)
    {
        int res;
        char pubtopic[98];
        plsz = rpt->len;
        INFOR("excan data Len: (%d),report time: %s",plsz,RTC_STR(rpt->timestamp));
        DDUMP("EXCANDATA>>>>>>>>>>>>>up>>>>>>>>>>>>>>>", rpt->data, plsz);
        DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
        gl20->state.seq = gl20_get_packid();

        /*mqtt发布*/
        strcpy(pubtopic, ExDataSendTopic_Tbox);
        res = gl20_Mqtt_Publish( pubtopic,rpt->data, plsz, 1,gl20->state.seq);
        
        if(res){
            ERROR("Mqtt_Publish excan data error,res(%d)",res);
            excan_data_put_back(rpt);
            return -1;
        }
        else{
            INFOR("socket send sucess");
            excan_data_put_send(rpt);
			gl20->state.wait = VehicleParam_ServiceId_UP_EX_DATA;
            gl20->state.waittime = time_ms64();
        }
    }

    return 0;
}
#endif
int excandata_VehicleParam_CommandParam_set(VehicleParam_CommandParam *des)
{  
    VehicleParam_CommandParam *pobj = des;

    if (pobj)
    {
        pobj->has_serviceId = 1;
        pobj->serviceId = VehicleParam_ServiceId_UP_EX_DATA;
        pobj->commandType = VehicleParam_CommandType_EXECUTION_ACTION;
    }  
    return 0;
}



int excandata_VehicleParam_canDataModel_set(VehicleParam_CanDataModel *des,  uint32_t cntmax)
{
    VehicleParam_CanDataModel *pobj = des;
    int i = 0,fifo_inx = 0,len = 0;
    int dataCount = 0;
    int listCount = 0;
    int cyclecnt = 0;

    fifo_inx = ExCanFifo.fifo_curinx;
    dataCount = ExCanFifo.rcvcnt[fifo_inx];

    if (pobj  && dataCount)
    {
    
        pobj->has_vehicleTypeID  = 1;
        pobj->vehicleTypeID = get_funconfig_value(FUNC_VEHICLE_TYPE);

       /*time时间, 年-月-日-时-分-秒, 一共6个字节*/
       pobj->time = malloc(PB_BYTES_ARRAY_T_ALLOCSIZE(6));
       if(pobj->time)
       {
          unsigned time, msec;
          rtc_gettime(&time, &msec);
          pobj->time->size = 6;
          pobj->time->bytes[len++] = RTC_YEAR(time)+2000;
          pobj->time->bytes[len++] = RTC_MON(time);
          pobj->time->bytes[len++] = RTC_DAY(time);
          pobj->time->bytes[len++] = RTC_HOUR(time);
          pobj->time->bytes[len++] = RTC_MIN(time);
          pobj->time->bytes[len++] = RTC_SEC(time);
       }

       dataCount = (dataCount <=  MAX_CANFIFO_Nodes_COUNT) ? dataCount : MAX_CANFIFO_Nodes_COUNT; 

       //DEBUG( "cur_inx = %d, dataCount = %d ", fifo_inx,dataCount);
       pobj->canDataList = malloc(sizeof(VehicleParam_CanDataModel_CanDataList) * dataCount);
       if(!pobj->canDataList){
           ERROR("malloc canDataList failed, dataCount:%d", dataCount);
           return  -1;
       }
       memset(pobj->canDataList, 0, sizeof(VehicleParam_CanDataModel_CanDataList) * dataCount);

       /*can数据赋值*/
       cyclecnt = dataCount;

       for(i = 0; i < cntmax && cyclecnt; i++){
        
           Can_Msg_t *exmsg = &ExCanFifo.msg[fifo_inx][i];
           
           if(exmsg->rcvmark){  
            //有接收到新报文
               exmsg->rcvmark = 0;
               cyclecnt--;
               pobj->canDataList[listCount].canSerial = exmsg->canid;
               pobj->canDataList[listCount].channel = exmsg->port;
               pobj->canDataList[listCount].canDataBlock = malloc(PB_BYTES_ARRAY_T_ALLOCSIZE(exmsg->dlc));
               if(pobj->canDataList[listCount].canDataBlock){
                   pobj->canDataList[listCount].canDataBlock->size = exmsg->dlc;
                   memcpy(pobj->canDataList[listCount].canDataBlock->bytes, exmsg->data, exmsg->dlc);
                   //DEBUG( "canid : 0x%08X ,dlc : %d }\r\n", exmsg->canid,exmsg->dlc);
                   //IDUMP("CANDATA: ",exmsg->data,exmsg->dlc) ;
               }
               else{
                   ERROR("malloc canDataBlock failed");
               }
               listCount++; 
           }
       }
       ExCanFifo.rcvcnt[fifo_inx] = 0;
       pobj->canDataList_count = listCount;
    } 
    return 0;
}


static int excandata_transmit_data_set(uint8_t *buf,uint32_t cntmax)
{
    VehicleParam *excandata_VehicleParam = &Excan_VehicleParam;
    int i = 0;

    if(excandata_VehicleParam)
    {
        memset(excandata_VehicleParam,0,sizeof(VehicleParam));
        
        /* commandParam */
        if (excandata_VehicleParam_CommandParam_set(&excandata_VehicleParam->commandParam))
        {
            ERROR("excandat CommandParam set error");
            return -1;
        }

        /* canDataModel */
        if (excandata_VehicleParam_canDataModel_set(&excandata_VehicleParam->canDataModel, cntmax))
        {
            ERROR("excandat VehicleParam canDataModel set error");
             goto exit;
        }
        excandata_VehicleParam->has_canDataModel = 1;
        
        if(gl20_pb_encode_vehicleparam(buf,PACK_EXCAN_DATA_LEN_MAX,excandata_VehicleParam))
        {
            ERROR("excan VehicleParam encode failed");
            goto exit;
        }
    }
#if 0
exit:/*动态空间释放*/
    release_ptr(excandata_VehicleParam->canDataModel.time);
    if(excandata_VehicleParam->canDataModel.canDataList){
        for(i = 0; i < excandata_VehicleParam->canDataModel.canDataList_count; i++){
            release_ptr(excandata_VehicleParam->canDataModel.canDataList[i].canDataBlock);
        }
        release_ptr(excandata_VehicleParam->canDataModel.canDataList);
    }
#else
exit:/*动态空间释放*/
    release_ptr(excandata_VehicleParam->canDataModel.time);
	excandata_VehicleParam->canDataModel.time = NULL;
    if(excandata_VehicleParam->canDataModel.canDataList){
        for(i = 0; i < excandata_VehicleParam->canDataModel.canDataList_count; i++){
            release_ptr(excandata_VehicleParam->canDataModel.canDataList[i].canDataBlock);
			excandata_VehicleParam->canDataModel.canDataList[i].canDataBlock = NULL;
        }
        release_ptr(excandata_VehicleParam->canDataModel.canDataList);
    }
#endif
    return 0;
}

static int excandata_save_all(uint8_t *buf, uint32_t cntmax)
{
    MainParam *excan_MainParam = &Excan_MainParam;
    uint16_t i_u16 = 0;
    memset(excan_MainParam, 0, sizeof(MainParam));

    gl20_pb_set_mainparam_basic(VehicleParamT, excan_sequenceId, excan_MainParam);

	/* excandata transmitData */
    if (excandata_transmit_data_set(excan_datbuf, cntmax))
    {
        ERROR("excandata transmit_data set error");
        return -1;
    }

    i_u16 = sizeof(excan_datbuf);
    
    if(gl20_pb_encode(excan_datbuf, buf, &i_u16,excan_MainParam))
    {
        ERROR("main encode error");
        return -1;
    }

	return i_u16;
}



static int excandata_save_realtm(uint32_t cntmax, uint64_t uptime)
{
    int res = 0;
    excan_pack_t *rpt;
    list_t *node;
    EXCAN_DAT_LOCK();
    
    //DEBUG( "ExCanFifo.recv_flag %d \r\n",ExCanFifo.recv_flag);

    if(!ExCanFifo.recv_flag)
    {    
        EXCAN_DAT_UNLOCK();
        return -1;
    }

    ExCanFifo.fifo_curinx = ExCanFifo.fifo_index;

    //DEBUG( "recv_flag = %d, cur_index = %d, fifo_index = %d \r\n",ExCanFifo.recv_flag, ExCanFifo.fifo_curinx, ExCanFifo.fifo_index);
    
    ExCanFifo.fifo_index = (ExCanFifo.fifo_index + 1) % MAX_CANFIFO_CNT;   //指向第2个缓存
    ExCanFifo.recv_flag = 0;  //清零

    EXACN_CACHE_LOCK();
    if (list_empty(&excan_free_lst) && excan_data_cache_save() == 0)
    {
        ERROR("save cache data fail, oldest data will lost");
    }
    EXACN_CACHE_UNLOCK();
        
    if ((node = list_get_head(&excan_free_lst)) == NULL)
    {
        if ((node = list_get_head(&excan_real_lst)) == NULL)
        {
            /* it should not be happened */
            ERROR("BIG ERROR: no buffer to use.");
            while (1);
        }
    }
    
    rpt = list_entry(node, excan_pack_t, link);
    res = excandata_save_all(rpt->data, cntmax);
    if( res < 0)
    {
        list_add_tail(&excan_real_lst, node);
        EXCAN_DAT_UNLOCK();
        ERROR(" ERROR:Excandata save realtm is failed.");
        return -1;
    }
    rpt->len  = res;
    rpt->list = &excan_real_lst;
    rpt->timestamp = can_time(uptime);
    list_add_tail(&excan_real_lst, node);
    EXCAN_DAT_UNLOCK();
    return 0;
}



void excan_data_periodic(ExCan_Cfg_t *excfg, uint64_t uptime)
{
    int period, exopen, exmax,ret = 0;
    static int ticks = 0;
    period = excfg->sample_period;
    exopen = excfg->open_exdata;
    
	ticks++;
    //DEBUG("period = %d,exopen = %d,ticks = %d\r\n",period,exopen,ticks);

    if (exopen && (ticks >= period))
    {
        ticks = 0;
        exmax = excfg->canid_count;
        //DEBUG("exmax = %d\r\n",exmax);
        ret = excandata_save_realtm(exmax,uptime);
        if(!ret){
            excan_packnum++;
            DEBUG("excan_data packnum = %d\r\n",excan_packnum);
        }
    }
}



static int canfifo_data_save(int type, int idx, canpdu_t *pdu)
{
   uint8_t index = 0;
   Can_Fifo_t *fifo = NULL;
   Can_Msg_t *exmsg = NULL;
   //uint64_t times = 0;
   fifo = (type == EXCAN_DATA) ? &ExCanFifo : &RwcanFifo;
   index = fifo->fifo_index;
   exmsg = &fifo->msg[index][idx];
   //times = can_time(pdu->time);
   
   //DEBUG("type = %d, idx = %d, recv_flag = %d,rcvmark = %d",type,idx,fifo->recv_flag,exmsg->rcvmark);
   //DEBUG("pdu->time = %lld",pdu->time);
   //DEBUG("canfifo_data_save time: %s", RTC_STR(times));
   if(idx >= MAX_IDS_COUNT )
   {
       ERROR("idx over");
       return 0;
   }

   if(pdu && pdu->size <= RAWCAN_DLC_MAX)
   {
       exmsg->canid = pdu->msid& 0x7FFFFFFF;
       exmsg->port =  pdu->port;
       exmsg->dlc =   pdu->size;
       exmsg->times = get_timestamp_ms(); 
       memcpy(exmsg->data,pdu->da08,pdu->size);
      
       if(!exmsg->rcvmark)
       {
           exmsg->rcvmark = 1;
           fifo->rcvcnt[index]++;
       }

       if(fifo->rcvcnt[index] && !fifo->recv_flag)
       {
          fifo->recv_flag = 1;
       }
   }

   return 0;

}


int excanfifo_receive(ExCan_Cfg_t *excfg , canpdu_t *pdu)
{
   int idx = 0;
   u32 can_id = 0;
   can_id = pdu->msid & 0x7fffffff;
   //can_channel =  pdu->port;

   for(idx = 0; idx < excfg->canid_count; idx++)
   {
       //if(can_id == excfg->caninfo[i].Canid && can_channel == excfg->caninfo[i].Port)
       if(can_id == excfg->caninfo[idx].Canid)
       {
            EXCAN_DAT_LOCK();
            canfifo_data_save(EXCAN_DATA,idx,pdu);
            EXCAN_DAT_UNLOCK();
            
            RWCAN_DAT_LOCK();
            canfifo_data_save(RAWCAN_DATA,idx, pdu);
            RWCAN_DAT_UNLOCK();
            break;
       }
   }
   return 0;
}


/*
 *  实时扩展数据文件关闭检测，为空则删除，不占用文件数
 * */
int check_rawcan_file(gl20_t *gl20)
{    
    int filesize = 0;
    if(!strlen(exfile.path) || !exfile.fp) return 0;

    DEBUG("filesize :%d ",gl20->filesize);
    if(gl20->filesize < RtExDataMaxSize)  return 0;
    
    if((filesize = file_size(exfile.path)) >= RtExDataMaxSize)
    {
        ERROR("file:%s is too large ",exfile.path);
        exfile_close(gl20);
    }
    
    INFOR("exfile_size :%d ",filesize);
    return 0;
}


/*
 *  保存原始CAN报文到文件中
 * */
static int save_rawcan_to_emmc(gl20_t *gl20, uint32_t Countmax)
{
    FILE *fp = NULL;
    u32 inx = 0,tlen = 0,len = 0,dlen = 0;
    u32 count = 0;
    u8  fifo_id = 0;
    char t_str[512];
    char t_path[128];
    char *t_dat = NULL;
    Can_Msg_t  *canmsg = NULL;
    fifo_id =  RwcanFifo.fifo_curinx;
    count =  RwcanFifo.rcvcnt[fifo_id];
    gl20_prot_t *prot = NULL;

    fp = exfile.fp;

    if(fp ==  NULL)
    {
        unsigned time, msec;
        rtc_gettime(&time, &msec);
        exfile.file_timestamp = rtc_get_timestamp();
        DEBUG("open file file_timestamp :%lld",exfile.file_timestamp);
        strcpy(t_path, RT_EX_CACHE_PATH);
        sprintf(t_path + strlen(t_path), "%04d%02d%02d%02d%02d%02d.asc",
                RTC_YEAR(time)+2000,
                RTC_MON(time),
                RTC_DAY(time),
                RTC_HOUR(time),
                RTC_MIN(time),
                RTC_SEC(time));

        if(rwcan_open_file(t_path, &fp))
        {
             ERROR("Fail to open file \"%s\"", t_path);
             return 0;
        }
        gl20->filesize = 0;
        char head_str[1024] = {0};
        prot = gl20_get_prot_ptr();

        /* write file head */
        sprintf(head_str, "vin:%s\r\ndate  %04d-%02d-%02d %02d:%02d:%02d\r\nTime offset (in Milliseconds)\r\n   '|'       Bus \r\n   '|'       '|' Type \r\n   '|'       '|' '|'  Message ID (hex)   \r\n   '|'       '|' '|'    '|'     Message data (hex) \r\n   '|'       '|' '|'    '|'           '|' \r\n---'+'-------'+'-'+'----'+'-----------'+' -- -- -- -- -- --\r\n",
                 prot->vin,
                 RTC_YEAR(time)+2000,
                 RTC_MON(time),
                 RTC_DAY(time),
                 RTC_HOUR(time),
                 RTC_MIN(time),
                 RTC_SEC(time));             
         strcpy(head_str + strlen(head_str), "base hex timestamps absolute\r\ninternal events logged\r\n//version 9.0.0\r\n");
         if (EOF == fputs(head_str, fp))
         {
             ERROR("Fail to wite file");             
             fclose(fp);
             return 0;
         }        

        exfile.fp = fp;
        gl20->filesize += strlen(head_str);
        memset(exfile.path,0x0,sizeof(exfile.path));
        strcpy(exfile.path,t_path);
        DEBUG("open file ok,file_name :%s",exfile.path);
    }

    for(inx = 0; inx < Countmax && count; inx++)
    {
          canmsg = &RwcanFifo.msg[fifo_id][inx];
          if(canmsg->rcvmark && canmsg->dlc  <= RAWCAN_DLC_MAX)
          {
               //DEBUG("inx = %d ,count = %d",inx,count);
               canmsg->rcvmark = 0;
               len = dlen = 0;
               memset(t_str, 0 , sizeof(t_str));
               if(canmsg->canid > 0x7FF)
               {
                   sprintf(t_str, "%lld %d Rx d %d %08X",canmsg->times, canmsg->port + 1,canmsg->dlc,canmsg->canid);
               }
               else 
               {
                   sprintf(t_str, "%lld %d Rx d %d %03X",canmsg->times, canmsg->port + 1,canmsg->dlc,canmsg->canid);
               }
               dlen = strlen(t_str);  
               t_str[dlen++] = ' ';
               t_str[dlen++] = ' ';       /*增加三个空格*/
               t_str[dlen++] = ' ';
               t_dat = t_str + dlen;
               for(tlen = 0; tlen < canmsg->dlc; tlen++)  /*非固定长度*/
               {
                  len = (3*tlen);
                  sprintf(t_dat + len,"%02X ",canmsg->data[tlen]);
               }
               len = 3*tlen;
               t_dat[len++] = '\n';        /*换行符*/   
               t_dat[len++] = '\0';        /*结束符*/ 
               //DEBUG("t_str :%s ",t_str); 
               if(EOF == fputs(t_str, fp))
               {
                   ERROR("Fail to wite file,can data lost");
                   return 1;
               }
               gl20->filesize += strlen(t_str);
               count--;
          }
      
   }
   RwcanFifo.rcvcnt[fifo_id] = 0;
   return 0;
}


/*
 * 实时扩展数据保存
 * */
int rwcan_data_save(gl20_t *gl20, int maxcnt)
{
    if(!excan_emmc_status_get())
    {
        return -1;
    }

    RWCAN_DAT_LOCK();
    /*如果采集到实时扩展数据，存入文件*/
    if(RwcanFifo.recv_flag)
    {
        RwcanFifo.fifo_curinx =  RwcanFifo.fifo_index;
        RwcanFifo.fifo_index =  (RwcanFifo.fifo_index + 1) % MAX_CANFIFO_CNT;   //指向第2个缓存;
        ExCanFifo.recv_flag = 0;                                                //清零
        save_rawcan_to_emmc(gl20, maxcnt);                                
    }
    RWCAN_DAT_UNLOCK();
    return 0;
}


static int file_comp(const char *file1, const char *file2)
{
    uint8_t md5_1[16] = {0}; 
    uint8_t md5_2[16] = {0};

    return file_getmd5(file1, md5_1) || file_getmd5(file2, md5_2) || memcmp(md5_1, md5_2, 16);
}


static int file_exconfig_path_check(char *path)
{
    if(path == NULL)
    {
        ERROR("exconfig check path is NULL\n");
        return -1;
    }
    if(!dir_exists(path))
    {
        return -1;
    }
    return 0;
}

static int file_exconfig_file_check(char *path, char *filename)
{
    char pfile[64] = {0};
    if(path == NULL)
    {
        ERROR("exconfig check path is NULL\n");
        return -1;
    }
    if(filename == NULL)
    {
        ERROR("exconfig check filename is NULL\n");
        return -1;
    }
    if(sizeof(pfile) < (strlen(path) + strlen(filename)))
    {
        ERROR("exconfig check file lengnth error\n");
        return -1;
    }
    strcpy(pfile,path);
    strcat(pfile,filename);
    if(!file_exist(pfile))
    {
        ERROR("exconfig check file:%s not exist\n",pfile);
        return -1;
    }

    if(!file_size(pfile))
    {
        ERROR("file(%s) exconfig check file size is 0\n",pfile);
        return -1;
    }
    return 0;
}

static int file_exconfig_file_sync(char *src, char *dst, char *filename)
{
    char path_s[64] = {0};
    char path_d[64] = {0};
    int err_cnt = 0;
    int ret = 0;
    if(src == NULL || dst == NULL || filename == NULL)
    {
        ERROR("param is NULL\n");
        return -1;
    }
    if(sizeof(path_s) <(strlen(src) + strlen(filename)) 
    || sizeof(path_d) <(strlen(dst) + strlen(filename)))
    {
        ERROR("param length error\n");
        return -1;
    }
    
    strcpy(path_s,src);  //获取路径
    if(file_exconfig_file_check(path_s,filename)< 0)
    {
        ERROR("file(%s) of src is no exist!!!\n",filename);
        return -1;
    }
    strcat(path_s,filename);  //获取源文件名
    
    strcpy(path_d,dst);       //获取备份路径 
    strcat(path_d,filename);  //获取备份文件名
    if(file_comp(path_d,path_s))
    {
        do
        {
            ret = file_copy(path_d,path_s);
            ret = file_comp(path_d,path_s);
            err_cnt++;
        } while(ret && err_cnt <= 3);
    }
    
    if(!err_cnt)
    {
        INFOR("file(%s) MD5 is same\n",path_s);
    }
    else if(err_cnt <= 3)
    {
        INFOR("file(%s) bk successud!!!\n",path_s);
    }
    else 
    {
        ERROR("copy file fail :%s", path_d);  
        return -1;
    }
    return 0;
}


static int exconfig_file_backup(char *srcpath, char *bakpath)
{
	const char filename[32] = {"config"};

    if(srcpath == NULL || bakpath == NULL)
    {
        ERROR("path(bakpath) is NULL!\n");
        return -1;
    }
    
    if(file_exconfig_path_check(srcpath) < 0)
    {
        ERROR("path(%s) is no exits!!!\n",srcpath);
        if (dir_make_path(srcpath, S_IRUSR | S_IWUSR | S_IXUSR, false))
        {
            ERROR("Fail to create dir:%s", srcpath);    // 创建指定路径
        }
        return -1;
    }

    if(file_exconfig_path_check(bakpath) < 0)
    {
        if (dir_make_path(bakpath, S_IRUSR | S_IWUSR | S_IXUSR, false))
        {
            ERROR("Fail to create dir:%s", bakpath);    // 创建指定路径
            return -1;
        }
    }

    char *file_name = (char *)filename;

    if(file_exconfig_file_sync(srcpath,bakpath,file_name) < 0)
    {
        ERROR("path(%s%s) is write error!!!\n",srcpath,(const char *)filename);
    }
    
    return 0;
}


static int shcmd_excandumpcache(unsigned argc, const char **argv)
{
    int realtm_cnt = 0, free_cnt = 0;
    
    EXACN_CACHE_LOCK();
    if (ex_index_w == ex_index_r)
    {
        sh_print("cache file is empty!\n");
    }
    else if (ex_index_w > ex_index_r)
    {
        sh_print("cache file package count:%d\n", ex_index_w - ex_index_r);
    }
    else if (ex_index_w < ex_index_r)
    {
        sh_print("cache file package count:%d\n", (ex_cache_maxsize + ex_index_w - ex_index_r));
    }
    EXACN_CACHE_UNLOCK();

    EXCAN_DAT_LOCK();
    realtm_cnt = list_count(&excan_real_lst);
    free_cnt = list_count(&excan_free_lst);
    EXCAN_DAT_UNLOCK();

    sh_print(
          "The data package in local RAM:\n\trealtm_lst count:%d\n\tfree_lst count:%d\n\ttotal count:%d\n", \
          realtm_cnt,
          free_cnt,
          realtm_cnt);
    sh_leave(0);
}
DECLARE_SHCMD(excandumpcache,
    "dump excan cache info.",
    "Usage: excandumpcache \n");


/* set suspend shell CMD */

static int
shcmd_excan_suspend_set(unsigned argc, const char **argv)
{
     uint16_t setval;
     sh_print("excan_suspend_set\n");
     if (argc != 1)
     {
         sh_leave(-1, " argument number (%u) fail\n",argc);
     }
     
     if (sscanf(argv[0], "%hu", &setval) != 1)
     {
         sh_leave(-2, "Invalid argument '%s'\n", argv[0]);
     }
     excan_suspend =(uint8_t)setval;
     sh_print("excan_suspend = %u\n",excan_suspend);
     sh_leave(0);
}

DECLARE_SHCMD(excan_suspend_set,
        "set suspend",
        "Usage:suspend\n"
        "<gl20 suspend\n");


#else
static uint8_t excan_emmc_status_ok = 0;
static pthread_mutex_t excan_emmcst_mtx  = PTHREAD_MUTEX_INITIALIZER;
int excan_data_init(void)
{
    pthread_mutex_init(&excan_emmcst_mtx, NULL);
	excan_emmc_status_set(0);
    return 0;
}
#endif

#if 1
//释放内存
int release_ptr(void* ptr)
{
    if(ptr){
        free(ptr);
        //ptr = NULL;
    }
    return 0;
}
#else
//释放内存
int release_ptr(void** ptr)
{
    if(ptr && *ptr){
        free(*ptr);
        *ptr = NULL;
    }
    return 0;
}
#endif

/*关闭ex_file文件*/
void exfile_close(gl20_t *gl20)
{
    #if EXCAN_GL20_FUNC_ENABLE
    if(exfile.fp)
    {
        fclose(exfile.fp);  //关闭文件
        exfile.path[0] = '\0';
        exfile.fp = NULL;    
    }
    gl20->filesize = 0;
    #endif
}


void excan_emmc_status_set(uint8_t st)
{
    pthread_mutex_lock(&excan_emmcst_mtx);
    excan_emmc_status_ok = st;
    pthread_mutex_unlock(&excan_emmcst_mtx);
}

uint8_t excan_emmc_status_get(void)
{
    uint8_t  tmp;
    pthread_mutex_lock(&excan_emmcst_mtx);
    tmp = excan_emmc_status_ok;
    pthread_mutex_unlock(&excan_emmcst_mtx);
    return tmp ;
}

/*
emmc状态处理
*/
int excan_emmc_st_notify_func(uint8_t stat)
{
    if(stat == EMMC_ST_OK )
    {
        INFOR("excan emmc is ok");
        #if EXCAN_GL20_FUNC_ENABLE
        static uint8_t read_enable = 1;
		/*exconfig配置文件备份*/
		exconfig_file_backup(EX_CACHE_PATH,EX_CONFIG_BK_PATH);
		exconfig_file_backup(EX_CONFIG_BK_PATH,EX_CACHE_PATH);

        if(read_enable) 
        {
			/*获取扩展数据缓存数据读写索引*/
			EXACN_CACHE_LOCK();    
			ex_cache_load_info(&ex_index_r, &ex_index_w);
			EXACN_CACHE_UNLOCK();	 

			/*获取扩展数据配置信息*/
			excan_config_load_info();
            read_enable = 0;
        }
        #endif
        excan_emmc_status_set(1);
    }
    else 
    {
        ERROR("excan emmc is not ok");
        excan_emmc_status_set(0);
    }
	return 0;
}