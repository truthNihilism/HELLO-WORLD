#define _LARGEFILE64_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <pthread.h>
#include "error.h"
#include "log.h"
#include "protocol.h"
#include "shell.h"
#include "param.h"
#include "systime.h"
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <pthread.h>
#include <unistd.h>
#include "rtc.h"
#include "list.h"
#include "dbc.h"
#include "can.h"
#include "init.h"
#include "gl20_data.h"
#include "gl20_svt.h"
#include "status.h"
#include "emmc.h"


 
static list_t     svt_free_lst;
static list_t     svt_realtm_lst;
static list_t     svt_delay_lst;




static pthread_mutex_t  svtdat_datmtx  = PTHREAD_MUTEX_INITIALIZER;
#define SVT_DAT_LOCK()          pthread_mutex_lock(&svtdat_datmtx)
#define SVT_DAT_UNLOCK()        pthread_mutex_unlock(&svtdat_datmtx)

static pthread_mutex_t  svtcfg_datmtx  = PTHREAD_MUTEX_INITIALIZER;
#define SVT_CFG_LOCK()          pthread_mutex_lock(&svtcfg_datmtx)
#define SVT_CFG_UNLOCK()        pthread_mutex_unlock(&svtcfg_datmtx)

static pthread_mutex_t  svtcache_datmtx  = PTHREAD_MUTEX_INITIALIZER;
#define SVT_CACHE_LOCK()          pthread_mutex_lock(&svtcache_datmtx)
#define SVT_CACHE_UNLOCK()        pthread_mutex_unlock(&svtcache_datmtx)

static  MainParam Svt_MainParam = MainParam_init_default;
static  VehicleParam Svt_VehicleParam = VehicleParam_init_zero;
static  VehicleParam_TrackPoint Svt_TrackPoint = VehicleParam_TrackPoint_init_default;


svt_pack_t gl20_svt_mem[GL20_MAX_SVT_REPORT];
static uint8_t svt_buf[PACK_SVTDATA_LEN_MAX] = {0};
static uint64_t cantag_times = 0;
static uint8_t  svt_cache_size;

static int canact = 0;
static gl20_svt_msg_t Svt_CommandParam;

#define  SVT_CACHE_PATH   "/mnt/sdcard/svtcache/"

static uint8_t svt_emmc_status_ok = 0;
static pthread_mutex_t svt_emmcst_mtx  = PTHREAD_MUTEX_INITIALIZER;

#define SVT_CACHE_GRADE  5
static int svt_index_r = 0, svt_index_w = 0;

static const char svt_errmsg[128] = {"verifyres error\0"};

void svt_emmc_status_set(uint8_t st)
{
    pthread_mutex_lock(&svt_emmcst_mtx);
    svt_emmc_status_ok = st;
    pthread_mutex_unlock(&svt_emmcst_mtx);
}

uint8_t svt_emmc_status_get(void)
{
    uint8_t  tmp;
    pthread_mutex_lock(&svt_emmcst_mtx);
    tmp = svt_emmc_status_ok;
    pthread_mutex_unlock(&svt_emmcst_mtx);
    return tmp ;
}

/****************************************************************
 * function:     svtdat_write
 * description:  write data to file
 * input:        fd,file descriptor
 *               buf,
 *               len,write data len
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int svtdat_write(int fd, const uint8_t *buf, int len)
{
    int wlen = 0;
    int ret;

    while (wlen < len)
    {
        /*  if EMMC is mount OK */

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
 * function:     svtdat_read
 * description:  data  read
 * input:        fd,file descriptor
 *               len,read data len
 * output:       buf
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int svtdat_read(int fd, uint8_t *buf, int len)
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
 * function:     write_svtcommandinfo_to_emmc
 * description:  write svtcommand to emmc
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int write_svt_command_info_to_emmc(const u8* buf, u16 len)
{
    int fd;
    struct stat exstat;

    /* check if EMMC is mount OK*/
    if(emmc_st()!= EMMC_ST_OK)
    {
        ERROR("emmc is not ok");
        return -1;
    }

    /* create dir */
    if (stat(SVT_CACHE_PATH, &exstat) < 0 &&
        mkdir(SVT_CACHE_PATH, 1))
    {
        ERROR("Fail to create dir");
        return -1;
    }

    /* open file */
    if((fd = open(SVT_CACHE_PATH"command_info", O_WRONLY | O_CREAT)) <0){
        ERROR("Fail to open Command_info");
        return -1;
    }

    /* write data */
    if (svtdat_write(fd, buf, len) != len){
        ERROR("Fail to write CommandInfo");
        close(fd);
        return -1;
    }
    close(fd);
    return 0;
}

/****************************************************************
 * function:     read_svtcommandinfo_from_emmc
 * description:  read svtcommand to file
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int read_svt_command_info_from_emmc(u8* buf, u16 len)
{
    int fd;
    struct stat exstat;

    int ret = 0;
    
    /* check if EMMC is mount OK*/
    if(emmc_st()!= EMMC_ST_OK)
    {
        ERROR("emmc is not ok");
        return -1;
    }

    /* create dir */
    if (stat(SVT_CACHE_PATH, &exstat) < 0 &&
        mkdir(SVT_CACHE_PATH, 1))
    {
        ERROR("Fail to create dir");
        return -1;
    }

    /* open file */
    if((fd = open(SVT_CACHE_PATH"command_info", O_RDONLY)) < 0){
        ERROR("Fail to open command_info");
        return -1;
    }
   
    /* read data */
    ret = svtdat_read(fd, buf, len);
    close(fd);
    return ret;
}

/****************************************************************
 * function:     svt_cache_check_sum
 * description:  calculate checksum
 * input:        data,
 *               len,data len
 * output:       none
 * return:       int,checksum
 ****************************************************************/
static int svt_cache_check_sum(uint8_t *data, int len)
{
    uint8_t cs = 0;

    while (len--)
    {
        cs ^= *data++;
    }

    return cs;
}

/****************************************************************
 * function:     svt_cache_save_info
 * description:  write cache information to file
 * input:        index_r : cache read index
 *               index_w : cache write index
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
int svt_cache_save_info(int index_r, int index_w)
{
    uint8_t info[9];
    int fd;
    struct stat exstat;
    
    /* check if EMMC is mount OK*/
    if(!svt_emmc_status_get())
    {
        ERROR("emmc is not ok");
        return -1;
    }

    /* create dir */
    if (stat(SVT_CACHE_PATH, &exstat) < 0 &&
        mkdir(SVT_CACHE_PATH, 1))
    {
        ERROR("Fail to create dir, reset all index");
        svt_index_r = svt_index_w = 0;
        return -1;
    }
   
    if((fd = open(SVT_CACHE_PATH"cache_info", O_RDWR | O_CREAT)) < 0)
    {
        ERROR("Fail to open excache_info:%08x",fd);
        return -1;
    }

    memcpy(info, &index_r, 4);
    memcpy(info + 4, &index_w, 4);
    info[8] = svt_cache_check_sum(info, 8);

    if (svtdat_write(fd, info, 9) != 9)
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
 * function:     svt_cache_load_info
 * description:  load data cache information
 * input:        none
 * output:       index_r : cache read index
 *               index_w : cache write index
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int svt_cache_load_info(int *index_r, int *index_w)
{
	uint8_t info[9];
    int fd;
    struct stat exstat;

    /* create dir */
    if (stat(SVT_CACHE_PATH, &exstat) < 0 &&
        mkdir(SVT_CACHE_PATH, 1))
    {
        ERROR("Fail to create dir, reset all index");
        *index_r = *index_w = 0;
        return -1;
    }

    DEBUG("start to load excache info from file");

    if((fd = open(SVT_CACHE_PATH"cache_info", O_RDWR|O_CREAT)) < 0)
    {
        ERROR("Fail to open svtcache_info");
        *index_r = *index_w = 0;
        return -1;
    }

    if (svtdat_read(fd, info, 9) != 9 || svt_cache_check_sum(info, 8) != info[8])
    {
        ERROR("Fail to read excache_info");
        *index_r = *index_w = 0;
        close(fd);
        return -1;
    }

	memcpy(index_r, info, 4);
    memcpy(index_w, info + 4, 4);
    close(fd);
    INFOR("read svtcache_info, index_r=%d, index_w=%d", *index_r, *index_w);
    return 0;
}

/****************************************************************
 * function:     svt_cache_save_pack
 * description:  save one package data to cache file
 * input:        fd,file descriptor
 *               index,write index
 *               pack
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int 
svt_cache_save_pack(int fd, int index, svt_pack_t *pack)
{
    int64_t posi;

    int size = sizeof(svt_pack_t);
    posi = index * sizeof(svt_pack_t);
    return lseek64(fd, posi, 0) < 0 || svtdat_write(fd, (uint8_t *)pack, size) != size;
}


/****************************************************************
 * function:     svt_cache_load_pack
 * description:  load one package data from cache file
 * input:        fd,file descriptor
 *               index,read index
 *               pack
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int 
svt_cache_load_pack(int fd, int index, svt_pack_t *pack)
{
    int posi;
    int size = sizeof(svt_pack_t);
    posi = index * sizeof(svt_pack_t);
    return lseek(fd, posi, 0) < 0 || svtdat_read(fd, (uint8_t *)pack, size) != size;
}


/****************************************************************
 * function:     svt_cache_load
 * description:  load SVT_CACHE_GRADE packages data from cache file
 * input:        none
 * output:       none
 * return:       int, package cnt
 ****************************************************************/
static int 
svt_cache_load(void)
{
    int cnt = 0, fd;

    if (svt_index_r == svt_index_w)
    {
        return 0;
    }

    /* check if EMMC is mount OK,TBD */
    if(!svt_emmc_status_get())
    {
        //ERROR("emmc is not ok");
        return 0;
    }
    
    if ((fd = open(SVT_CACHE_PATH"cache_data", O_RDONLY)) < 0)
    {
        ERROR("Fail to open cache_data, reset all index");

        svt_index_r = svt_index_w;
        return 0;
    }

    while (cnt < SVT_CACHE_GRADE && svt_index_r != svt_index_w)
    {
        svt_pack_t *pack;
        list_t *node;

        if ((node = list_get_head(&svt_free_lst)) == NULL)
        {
            /* it should not be happened */
            ERROR("BIG ERROR: no enough buffer to load cache.");
            while (1);
        }

        pack = list_entry(node, svt_pack_t, link);

        if (svt_cache_load_pack(fd, svt_index_r, pack) != 0)
        {
            ERROR("read cache_data fail, index_r = %d", svt_index_r);
            ERROR("reset all index, cache will lost");
            svt_index_r = svt_index_w = 0;
            list_add_head(&svt_free_lst, node);
            break;
        }

        ERROR("read data from cache_data, index_r= %d,index_w= %d", svt_index_r,svt_index_w);

        pack->list = &svt_delay_lst;
        pack->type = 1;

        list_add_head(&svt_delay_lst, node);

		svt_index_r = (svt_index_r  < svt_cache_size) ? (svt_index_r + 1) : 0;
        //svt_index_r = (svt_index_r + 1) & (svt_cache_size - 1);
        
        cnt++;
    }

    if (cnt > 0)
    {
        INFOR("read %d data from cache_data", cnt);
        svt_cache_save_info(svt_index_r, svt_index_w);
    }

    close(fd);
    return cnt;
}


/*
保存所有队列里的数据写入EMMC
*/
int svt_cache_save_all(void)
{
    int cnt = 0, fd; 
    struct stat stat_f;

    if(!svt_emmc_status_get())
    {
        ERROR("gl20_emmc_status is not ok");
        return -1; //emmc error
    }

    /* create dir */
    if (stat(SVT_CACHE_PATH, &stat_f) < 0 &&
        mkdir(SVT_CACHE_PATH, 1))
    {
        ERROR("Fail to create dir, reset all index");
        svt_index_r = svt_index_w = 0;
        return 0;
    }

    if ((fd = open(SVT_CACHE_PATH"cache_data", O_WRONLY | O_CREAT)) < 0)
    {
        ERROR("Fail to open cache_data, reset all index");
        svt_index_r = svt_index_w = 0;
        return 0;
    }

	SVT_DAT_LOCK();

	while (!list_empty(&svt_delay_lst) || !list_empty(&svt_realtm_lst))
	{
		svt_pack_t *pack;
		list_t *node = list_get_head(&svt_delay_lst);

		if (node == NULL)
		{
			node = list_get_head(&svt_realtm_lst);
		}
		pack = list_entry(node, svt_pack_t, link);

        if (svt_cache_save_pack(fd, svt_index_w, pack) != 0)
        {
            ERROR("write cache_data fail, index=%d", svt_index_w);
            ERROR("reset all index, cache will lost");
            svt_index_r = svt_index_w = 0;
            list_add_tail(pack->list, node);
            break;
        }

        list_add_tail(&svt_free_lst, node);

		svt_index_w = (svt_index_w  < svt_cache_size) ? (svt_index_w + 1) : 0;

        if (svt_index_r == svt_index_w)
        {
            ERROR("cache_data overflow, lost index=%d", svt_index_r);
            svt_index_r =  (svt_index_r  < svt_cache_size) ? (svt_index_r +1) : 0;
        }

        cnt++;
		if(cnt % 10 == 0)
		{
			INFOR("write data to cache_data, w_index= %d, r_index= %d", svt_index_w,svt_index_r);
		}
    }

	SVT_DAT_UNLOCK();

    if (cnt > 0)
    {
        INFOR("write %d data to cache_data", cnt);
        svt_cache_save_info(svt_index_r, svt_index_w);
    }

    close(fd);
    return cnt;
}


int svt_command_load_info(void)
{
    //int ret = 0;
	gl20_svt_msg_t svt_command;
	u16 len = sizeof(svt_command);
	uint32_t svt_remaintimes = 0;

	gl20_t *_gl20 = gl20_get_gl20();


	memset(&svt_command, 0, len);
    if(read_svt_command_info_from_emmc((u8*)&svt_command, len) <= 0)
	{
		return -1;
    }

	/*无上报需求*/
	if(0 == svt_command.svtdat_rpt)
	{
		INFOR("svt_command.svtdat_rpt is 0");
		return 0;
	}
	
	/*参数问题*/
	if((get_timestamp_ms() >= svt_command.endTime)
    ||(svt_command.endTime <= svt_command.scheduledTime)
    ||(svt_command.interval == 0))
	{
		ERROR("svt_command param is error!");
		memset(&svt_command,0, sizeof(svt_command));
		write_svt_command_info_to_emmc((uint8_t*)&svt_command, sizeof(svt_command));
		return -1;
	}

	/*重新计算剩余时间*/
    if(svt_command.endTime > get_timestamp_ms())
	{
		svt_remaintimes = svt_command.endTime - get_timestamp_ms();

		if(svt_remaintimes >= SVT_TIMER_MAX)
		{
			ERROR("svt_time invalid ,svt_remaintimes over 3600s");
			memset(&svt_command,0, sizeof(svt_command));
			write_svt_command_info_to_emmc((uint8_t*)&svt_command, sizeof(svt_command));
			return -1;
		}
    }

	SVT_CFG_LOCK();
    memcpy(&Svt_CommandParam, &svt_command, len);
	SVT_CFG_UNLOCK();

	svt_command.timestamp = time_ms64();
	_gl20->state.svt_endtimestamp = svt_command.timestamp + svt_remaintimes + GL20_SVT_SLEEP_DELAYTIMES ;	//记录SVT结束时间,基于系统时间

    INFOR("startTime = %lld",Svt_CommandParam.scheduledTime);
    INFOR("endTime   = %lld ", Svt_CommandParam.endTime);
    INFOR("interval  = %d", Svt_CommandParam.interval);
    INFOR("rematimes = %ds",svt_remaintimes/1000);

	INFOR("svt_command_load_info load ok");
	return 0;
}


/*
emmc状态处理
*/
int svt_emmc_st_notify_func(uint8_t stat)
{
    static uint8_t read_enable = 1;

    if(stat == EMMC_ST_OK)
    {
        INFOR("svt emmc is ok");
        if(read_enable) 
        {
			/*获取扩展数据缓存数据读写索引*/
			SVT_CACHE_LOCK();   
			svt_cache_load_info(&svt_index_r, &svt_index_w);
			SVT_CACHE_UNLOCK(); 

			/*获取SVT配置命令信息*/
			svt_command_load_info();
            read_enable = 0;
        }
		svt_emmc_status_set(1);
    }
    else 
    {
        ERROR("svt emmc is not ok");
		svt_emmc_status_set(0);
    }
	return 0;
}


void gl20_svt_clear_report(void)
{
    int i;
    SVT_DAT_LOCK();
    for (i = 0; i < GL20_MAX_SVT_REPORT; i++)
    {
        list_add_tail(&svt_free_lst, &gl20_svt_mem[i].link);
    }
    SVT_DAT_UNLOCK();
}

void gl20_svt_data_clear(void)
{
    SVT_DAT_LOCK();
    list_init(&svt_free_lst);
    list_init(&svt_realtm_lst);
	list_init(&svt_delay_lst);
    SVT_DAT_UNLOCK();
	gl20_svt_clear_report();
	svt_index_r = svt_index_w = 0;
	svt_cache_save_info(svt_index_r, svt_index_w);
	INFOR("svt clear!!!");
}


int gl20_svt_data_init(void)
{
    list_init(&svt_free_lst);
    list_init(&svt_realtm_lst);
    list_init(&svt_delay_lst);
	svt_cache_size = 200;
    pthread_mutex_init(&svtdat_datmtx, NULL);
	pthread_mutex_init(&svtcfg_datmtx, NULL);
	pthread_mutex_init(&svtcache_datmtx, NULL);
	memset(&Svt_CommandParam,0,sizeof(Svt_CommandParam));
    gl20_svt_clear_report();
    return 0;
}

void gl20_data_svt_put_send(svt_pack_t *pack)
{
    SVT_DAT_LOCK();
    list_add_head(&svt_free_lst, &pack->link);
    SVT_DAT_UNLOCK();
}

void gl20_data_svt_put_back(svt_pack_t *pack)
{
    SVT_DAT_LOCK();
    list_add_tail(pack->list, &pack->link);
    SVT_DAT_UNLOCK();
}


svt_pack_t *gl20_svt_get_pack(void)
{
    list_t *node;

    SVT_DAT_LOCK();

    if ((node = list_get_head(&svt_realtm_lst)) == NULL)
    {
        /* if gl20_realtm_lst and gl20_delay_lst are both empty,load data from cache file */
		if (list_empty(&svt_delay_lst))
		{
			SVT_CACHE_LOCK();
			svt_cache_load();
			SVT_CACHE_UNLOCK();
		}
        node =  list_get_head(&svt_delay_lst);
    }

    SVT_DAT_UNLOCK();

    return node == NULL ? NULL : list_entry(node, svt_pack_t, link);
}


int gl20_svt_data_report(gl20_t *gl20)
{
    svt_pack_t *rpt;
    size_t plsz = 0;

    if (gl20->state.wait)
    {
        return -1;
    }

    if(gl20->state.gl20_suspend)
    {
        return 0;
    }

    if ((rpt = gl20_svt_get_pack()) != NULL)
    {
        int res;
        char pubtopic[98];

        plsz = rpt->len;
        INFOR("svt_data Len: (%d), report time: %s", plsz, RTC_STR(rpt->timestamp));
        DDUMP("SVT>>>>>>>>>>>>>up>>>>>>>>>>>>>>>", rpt->data, plsz);
        DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
        gl20->state.seq = gl20_get_packid();

        /*mqtt发布*/
        strcpy(pubtopic, "mqtt/server/topic/svt");
        res = gl20_Mqtt_Publish( pubtopic,rpt->data, plsz, 1,gl20->state.seq);
        
        if(res){
            ERROR("Mqtt_Publish SVT error,res(%d)",res);
            gl20_data_svt_put_back(rpt);
            return -1;
        }
        else{
            INFOR("socket send sucess");
            gl20_data_svt_put_send(rpt);
			gl20->state.wait = VehicleParam_ServiceId_SVT;
            gl20->state.waittime = time_ms64();
        }
    }

    return 0;
}




/*SVT trackPoint data*/
static int gl20_trackpoint_VehicleParam_set(VehicleParam_TrackPoint **des)
{
    VehicleParam_TrackPoint *pobj =  &Svt_TrackPoint;

    gl20_postion_t gpsdata;
    get_postion_info(&gpsdata,0);

	if (pobj)
	{
	    memset(pobj, 0, sizeof(VehicleParam_TrackPoint));
        
        pobj->has_systemTime = 1;
        pobj->systemTime = get_timestamp_ms();
        
        /* position */
        if(gl20_VehicleParam_Position_set(&pobj->position,0))
        {
            ERROR("GL20 VehicleParam position set error");
            return -1;
        }

        pobj->has_position = 1;
        pobj->direction = gpsdata.direction;
        pobj->has_direction = 1;
        pobj->speed = gpsdata.kms *100;
        pobj->has_speed = 1;
        pobj->has_isSVT = 1;
        pobj->isSVT = 1;
        
        *des = pobj;
	}

	return 0;
}

static int gl20_svt_VehicleParam_CommandParam_set(VehicleParam_CommandParam *des, svt_command_ack *command_ack)
{  
    VehicleParam_CommandParam *pobj = des;
    if (pobj)
    {
        pobj->has_serviceId = 1;
        pobj->serviceId = command_ack->param.serviceid;
        pobj->commandType = command_ack->param.commandtype;
        pobj->has_response = 1;
        pobj->response.result = command_ack->result;
        if(command_ack->verifyfail)
        {
        	command_ack->verifyfail = 0;
			pobj->response.errorMsg = (char*)svt_errmsg;
        }
    }  
    return 0;
}


static int gl20_svt_dat_save(uint8_t *buf, svt_command_ack *command_ack)
{    
    VehicleParam *vehiclepobj = &Svt_VehicleParam;

    /* vehicle 结构打包 */

    if (vehiclepobj)
    {
         memset(vehiclepobj, 0, sizeof(VehicleParam));
         
        /* commandParam */
        if (gl20_svt_VehicleParam_CommandParam_set(&vehiclepobj->commandParam, command_ack))
        {
            ERROR("gl20 SVT CommandParam set error");
            return -1;
        }

        if(command_ack->result == VehicleParam_Result_ING)
        {
            vehiclepobj->trackPoints_count  = 1;
            if(gl20_trackpoint_VehicleParam_set(&vehiclepobj->trackPoints))
            {
                ERROR("gl20 VehicleParam_trackpoint set error");
                return -1;
            }
        }
        
        /* TransmitData 结构打包 */
        if(gl20_pb_encode_vehicleparam(buf,PACK_SVTDATA_LEN_MAX,vehiclepobj))
        {
            ERROR("gl20 trackpoint pb_encode  error");
            return -1;
        }
    }
    return 0;
}




static int gl20_svt_data_save_all(uint8_t *buf, svt_command_ack *commandack)
{
    MainParam *msg_MainParam = &Svt_MainParam;
    svt_command_ack *svt_ack = commandack;

    gl20_pb_set_mainparam_basic(VehicleParamT, commandack->sequenceId, msg_MainParam);
    
	/* transmitData */
    if (gl20_svt_dat_save(svt_buf,svt_ack))
    {        
        ERROR("gl20 gl20_svt_dat_save error");
        return -1;
    }
    
    /*Main打包*/
    uint16_t i_u16 = sizeof(svt_buf);

    if(gl20_pb_encode(svt_buf, buf, &i_u16,msg_MainParam)){
        ERROR("main encode error");
        return -1;
    }

	return i_u16;
	
}

static void gl20_svt_pack_data_save(VehicleParam_Result  result,  svt_command_ack *commandack)
{
    int res = 0;
    svt_pack_t *rpt;
    list_t *node;

    if(!commandack)
    {
        ERROR(" ERROR:commandack is null");
        return ;
    }
    
    commandack->result = result;
	SVT_DAT_LOCK();

    if ((node = list_get_head(&svt_free_lst)) == NULL)
    {
        if ((node = list_get_head(&svt_realtm_lst)) == NULL)
        {
            /* it should not be happened */
            ERROR("BIG ERROR: no buffer to use.");
            while (1);
        }
    }
    
    rpt = list_entry(node, svt_pack_t, link);
    res =  gl20_svt_data_save_all(rpt->data,commandack);
    if( res < 0)
    {
        list_add_tail(&svt_free_lst, node);
		SVT_DAT_UNLOCK();
        ERROR(" ERROR:gl20 svt_data save realtm is failed.");
		return;
    }
    rpt->len  = res;
    rpt->list = &svt_realtm_lst;
    rpt->timestamp = can_time(cantag_times);
    list_add_tail(&svt_realtm_lst, node);
	SVT_DAT_UNLOCK();
}


static int gl20_svt_data_save_realtm(void)
{   
    gl20_svt_pack_data_save(VehicleParam_Result_ING,&Svt_CommandParam.commack);
    return 0;
}

static int gl20_svt_data_save_end(void)
{
    gl20_svt_pack_data_save(VehicleParam_Result_END,&Svt_CommandParam.commack);
    return 0;
}

static void gl20_svt_data_periodic(int intv)
{
    int period;
    static int ticks = 0;
    period = intv;
	uint64_t timestamp;

	ticks++;
    if (ticks >= period)
    {
        ticks = 0;
        gl20_svt_data_save_realtm();
		Svt_CommandParam.package_num++;
		timestamp = can_time(cantag_times);
		INFOR("save svt_data time: %s", RTC_STR(timestamp));
        INFOR("gl20 svt_data packnum = %d\r\n",Svt_CommandParam.package_num);
    }
}

static int gl20_svt_commdat_hdl(VehicleParam *msg_VehicleParam, svt_command_ack *svt_ack)
{
	int ret = 0;
    char scheduled_tmstr[20];
    VehicleParam_CommandTrigger *svt_tri =  &msg_VehicleParam->commandParam.commandTrigger;
	uint32_t svt_remaintimes = 0;
	VehicleParam_CommandTrigger Svt_Commdat;
	uint8_t  check_powervolt_ok = 0;
	uint32_t mainpower_voltage;
	uint32_t backbat_voltage;

    /* 前置条件判断
    T-Box处于running 或 listen状态；
    T-Box可以和TSP 正常通讯；
    当T-Box为蓄电池供电且蓄电池电压高于6.5V，
    或使用备用电池且电池电压高于3.7V时启动SVT*/
	mainpower_voltage = get_workvol_vol();
	backbat_voltage = get_batt_vol();

	INFOR("kl30_st: %d, KL30 VOL: %dmv",get_kl30_st(),mainpower_voltage);
	INFOR("batt VOL: %dmv",backbat_voltage);
	/*主电供电*/
	if(get_kl30_st() && (mainpower_voltage > 5000))
	{
	 	if(mainpower_voltage >= 6500)
		{
			check_powervolt_ok = 1;
		}
	}
	/*主电小于5V 判断为备用电池供电*/
	else if(mainpower_voltage <= 5000 || !get_kl30_st())
	{
		if(backbat_voltage >= 3700)
		{
			check_powervolt_ok = 1;
		}
	}

	if(!check_powervolt_ok)
	{
		ERROR("power volvalue low ");
		gl20_svt_pack_data_save(VehicleParam_Result_FAILURE, svt_ack);
		return -1;
	}

	#if 0
    if(get_workvol_vol() <= 6500  && get_batt_vol() <= 3700)
    {
        ERROR("KL30 VOL:%d mv, low ",get_workvol_vol());
        ERROR("batt VOL:%d mv, low ",get_batt_vol());
        gl20_svt_pack_data_save(VehicleParam_Result_FAILURE, svt_ack);
        return -1;
    }
	#endif
    
    memset((void *)&Svt_Commdat, 0x0, sizeof(VehicleParam_CommandTrigger));
    memcpy((void *)&Svt_Commdat, svt_tri, sizeof(VehicleParam_CommandTrigger));

	/*检查参数*/
	 if((0 == Svt_Commdat.has_scheduledTime)
	 ||	(0 == Svt_Commdat.has_endTime)
	 ||	(0 == Svt_Commdat.has_interval))
	{
	 	ERROR( "svt command param is 0");
	 	gl20_svt_pack_data_save(VehicleParam_Result_FAILURE, svt_ack);
		return -1;
	}

    /*持续时间*/
    if(Svt_Commdat.endTime > Svt_Commdat.scheduledTime)
    {
		Svt_Commdat.duration = (Svt_Commdat.endTime - Svt_Commdat.scheduledTime) ;	 //计算持续时间	
    }

    /*剩余时间*/
    if(Svt_Commdat.endTime > get_timestamp_ms())
	{
		svt_remaintimes = Svt_Commdat.endTime - get_timestamp_ms();
    }

    INFOR("startTime = %lld",Svt_Commdat.scheduledTime);
    INFOR("endTime   = %lld ", Svt_Commdat.endTime);
    INFOR("interval  = %d", Svt_Commdat.interval);
    INFOR("duration  = %ds",Svt_Commdat.duration/1000);
    INFOR("rematimes = %ds",svt_remaintimes/1000);


    /*检查时间有效性*/
    if((get_timestamp_ms() >= Svt_Commdat.endTime)
    ||(Svt_Commdat.endTime <= Svt_Commdat.scheduledTime)
    ||(Svt_Commdat.interval == 0))
    //||(Svt_Commdat.duration > SVT_TIMER_MAX)
    //||(svt_remaintimes >= SVT_ENDTIMER_MAX))
    {
        ERROR( "svt command param is error");
        gl20_svt_pack_data_save(VehicleParam_Result_FAILURE, svt_ack);
        return -1;
    }
	
    get_times_str(Svt_Commdat.scheduledTime,scheduled_tmstr,sizeof(scheduled_tmstr));
    INFOR("startTime = %s",scheduled_tmstr);

    get_times_str(Svt_Commdat.endTime,scheduled_tmstr,sizeof(scheduled_tmstr));
    INFOR("endTime   = %s",scheduled_tmstr);

    if(Svt_Commdat.has_scheduledTime && Svt_Commdat.has_endTime && Svt_Commdat.has_interval && Svt_Commdat.interval)
    {
        gl20_t *_gl20 = gl20_get_gl20();

		gl20_svt_data_clear();  //清除缓存
		gl20_svt_pack_data_save(VehicleParam_Result_ACK, svt_ack);  /*补充ACK*/
		SVT_CFG_LOCK(); 
		memset(&Svt_CommandParam,0,sizeof(Svt_CommandParam));
		strncpy(Svt_CommandParam.commack.sequenceId,svt_ack->sequenceId,SVT_SEQUENCEID_LEN);
		Svt_CommandParam.commack.param.serviceid = VehicleParam_ServiceId_SVT;
		Svt_CommandParam.commack.param.commandtype = VehicleParam_CommandType_START_SERVICE;
        Svt_CommandParam.scheduledTime = Svt_Commdat.scheduledTime;
		Svt_CommandParam.endTime = Svt_Commdat.endTime;
		Svt_CommandParam.interval = Svt_Commdat.interval;
        Svt_CommandParam.svtdat_rpt = 1;
        Svt_CommandParam.package_num = 0;
		Svt_CommandParam.timestamp = time_ms64();
		ret = write_svt_command_info_to_emmc((uint8_t*)&Svt_CommandParam, sizeof(Svt_CommandParam));
		if(ret){
			ERROR("write_svt_command_info_to_emmc error, ret: %d",ret);
		}
		_gl20->state.svt_endtimestamp = Svt_CommandParam.timestamp + svt_remaintimes + GL20_SVT_SLEEP_DELAYTIMES ;  //记录SVT结束时间,基于系统时间
		SVT_CFG_UNLOCK(); 
		
	    INFOR("systimestamp = %ld ms",Svt_CommandParam.timestamp);
        INFOR("endtimestamp = %ld ms", _gl20->state.svt_endtimestamp);
    }
    return 0;
}

static int gl20_svt_terminate_hdl(VehicleParam *msg_VehicleParam, svt_command_ack *svt_ack)
{ 	
	gl20_t *_gl20 = gl20_get_gl20();
	
	SVT_CFG_LOCK();  
	if(0 == Svt_CommandParam.svtdat_rpt)
	{
		SVT_CFG_UNLOCK();  
		ERROR( "svt not start!");
		gl20_svt_pack_data_save(VehicleParam_Result_FAILURE, svt_ack);
		return 0;
	}
	
	gl20_svt_data_clear();
	gl20_svt_pack_data_save(VehicleParam_Result_ACK, svt_ack);
	gl20_svt_pack_data_save(VehicleParam_Result_SUCCESS, svt_ack);
	Svt_CommandParam.svtdat_rpt = 0;
	_gl20->state.svt_endtimestamp = time_ms64()+ GL20_SVT_SLEEP_DELAYTIMES; //结束时间戳
	SVT_CFG_UNLOCK(); 
	INFOR("svt stop");
	return 0;
	
}



static int gl20_svtcommand_clearinfo_save(gl20_t *_gl20)
{
	int ret = 0;
	_gl20->state.svt_endtimestamp = 0;
	INFOR("svt_endtimestamp set 0");
	memset(&Svt_CommandParam,0,sizeof(Svt_CommandParam));
	ret = write_svt_command_info_to_emmc((uint8_t*)&Svt_CommandParam, sizeof(Svt_CommandParam));
	if(ret){
		ERROR("write_svt_command_info_to_emmc ERROR ret: d%",ret);
	}
	return ret;
}

int gl20_svt_rec_handle(MainParam *msg_MainParam, VehicleParam *msg_VehicleParam)
{
	int ret = 0;
    svt_command_ack common_ack; 
    //VehicleParam_CommandParam *commandparam = &msg_VehicleParam->commandParam;
    memset(&common_ack, 0x0,sizeof(svt_command_ack));   
    strncpy(common_ack.sequenceId, msg_MainParam->sequenceId,SVT_SEQUENCEID_LEN-1);
    common_ack.param.serviceid = msg_VehicleParam->commandParam.serviceId;
    common_ack.param.commandtype = msg_VehicleParam->commandParam.commandType;
    
    INFOR("receive svt command :\r\n [serviceid: %02d]\r\n [commandType: %02d]\r\n [sequenceId: %s]",\
    common_ack.param.serviceid, common_ack.param.commandtype, common_ack.sequenceId);

	/*响应ACK*/
	gl20_svt_pack_data_save(VehicleParam_Result_ACK, &common_ack);

	/*验签*/
	ret = Sign_verification(msg_VehicleParam);
	if(ret)
	{
		common_ack.verifyfail = 1;
		gl20_svt_pack_data_save(VehicleParam_Result_FAILURE, &common_ack);
		return -1;
	}
	
    if(msg_VehicleParam->commandParam.commandType == VehicleParam_CommandType_START_SERVICE)
    {
        gl20_svt_commdat_hdl(msg_VehicleParam, &common_ack);
    }
    else if(msg_VehicleParam->commandParam.commandType == VehicleParam_CommandType_TERMINATE_SERVICE) 
    {
      	gl20_svt_terminate_hdl(msg_VehicleParam, &common_ack);
    }
    return 0;
}


int gl20_svt_endup_check(gl20_t *_gl20)
{
    uint64_t remain_times = 0;
	uint64_t sys_times = 0;
	static uint64_t svtcheck_times = 0;
	static uint64_t remain_times_last = 0;

	if(!_gl20->state.svt_endtimestamp)
	{
   		 return 0;
	}

    if((svtcheck_times == 0) || (time_ms64() - svtcheck_times >= 5000 ))
    {
		svtcheck_times = time_ms64();
	    DEBUG("GL20 module allow_sleep: %d",_gl20->state.allow_sleep);
		DEBUG("GL20 module state.wait : %d",_gl20->state.wait);  
		DEBUG("GL20 svt_endtimestamp  : %ld",_gl20->state.svt_endtimestamp);
		DEBUG("GL20 currenttimestamp  : %ld",svtcheck_times);
    }

    sys_times = time_ms64();

    if(_gl20->state.svt_endtimestamp >= sys_times)
    {
        remain_times =  _gl20->state.svt_endtimestamp - sys_times;

        if(remain_times > (SVT_TIMER_MAX + 10000))
        {
			gl20_svtcommand_clearinfo_save(_gl20);
            remain_times_last = 0;
            return 0;
        }

		if((remain_times_last == 0) || (uint64_t)(remain_times_last - remain_times) >= 5000)
        {
        	INFOR("batt_vol: %d mv", get_batt_vol());
            INFOR("gl20_svt not endup, remain: %lds",(remain_times/1000));
			DEBUG("sys_curtimestamp: %ld",sys_times);
			DEBUG("svt_endtimestamp: %ld",_gl20->state.svt_endtimestamp);
            remain_times_last = remain_times;
        }

		if(_gl20->state.allow_sleep)
		{
			_gl20->state.allow_sleep  = 0;		 /*svt未结束，不允许休眠*/
			DEBUG("GL20 module allow_sleep1: %d",_gl20->state.allow_sleep);
		}
	   	return 1;
    }
	else
	{
        remain_times_last = 0;
		gl20_svtcommand_clearinfo_save(_gl20);
	}

    return 0;
}


static void gl20_svt_dumpst(void)
{
	gl20_t *_gl20 = gl20_get_gl20();
    char svt_tmstr[20];

	static uint64_t systimestamp = 0;
	if(_gl20)
	{
		systimestamp = time_ms64();
		sh_print("GL20 module allow_sleep: %d\r\n",_gl20->state.allow_sleep);
		sh_print("GL20 module state.wait : %d\r\n",_gl20->state.wait);  
		sh_print("GL20 svt_endtimestamp  : %lld\r\n",_gl20->state.svt_endtimestamp);
		sh_print("GL20 currenttimestamp  : %lld\r\n",systimestamp);
	}

	SVT_CFG_LOCK(); 
	sh_print("Svt_CommandParam.svtdat_rpt: %d\r\n",	Svt_CommandParam.svtdat_rpt);
	if(Svt_CommandParam.svtdat_rpt)
	{
    	get_times_str(Svt_CommandParam.scheduledTime,svt_tmstr,sizeof(svt_tmstr));
    	sh_print("SVT scheduledTime   = %s\r\n",svt_tmstr);
    	get_times_str(Svt_CommandParam.endTime,svt_tmstr,sizeof(svt_tmstr));
    	sh_print("SVT endTime         = %s\r\n",svt_tmstr);
		sh_print("Svt_CommandParam.interval : %d\r\n",	Svt_CommandParam.interval);
	}

	SVT_CFG_UNLOCK(); 

}



/* ------------------CAN callback------------------- */
static void
cancb_svt_data(unsigned event, long arg1, long arg2)
{
	gl20_t *_gl20 = gl20_get_gl20();
    if (event == CANEV_DATA)
    {
      
    }
    else if (event == CANEV_ACTIVE)
    {
        canact = 1;
        INFOR("CAN is active");
    }
    else if (event == CANEV_DEACTIVE)
    {
        canact = 0;
        INFOR("CAN is deactive");
    }
    else if (event == CANEV_TAG)
    {
        static uint64_t s_time = 0;
        uint64_t current_time;
        uint64_t svt_times = 0;
        current_time = *((uint64_t *)arg1);
        cantag_times = current_time;

        if (0 == s_time)
        {
            s_time = current_time;
            INFOR("s_time is 0,get uptime:%" PRIu64, s_time);
        }

        if((current_time - s_time) >= 1000) //1S
        {
            s_time = current_time;
			SVT_CFG_LOCK();  
			if((_gl20->state.svt_endtimestamp)
			&& (time_ms64() >= _gl20->state.svt_endtimestamp))
			{
				gl20_svtcommand_clearinfo_save(_gl20);
			}

			if(Svt_CommandParam.svtdat_rpt)
			{
			    svt_times =  get_timestamp_ms();
	            if(svt_times < Svt_CommandParam.scheduledTime)
	            {
	                 INFOR("current times < scheduledTime ");
	            }
	            else if(svt_times <= Svt_CommandParam.endTime)
	            {
	                 gl20_svt_data_periodic(Svt_CommandParam.interval);
	            }
	            else 
	            {
	            	Svt_CommandParam.svtdat_rpt = 0;
                 	gl20_svt_data_save_end();   //执行完毕上报 
			     	INFOR("gl20_svt_data_end");
            	}
			}
			SVT_CFG_UNLOCK();  
        }
    }
}

DECLARE_CANCB(svt_data);


static int shcmd_svtdumpst(unsigned argc, const char** argv)
{
	gl20_svt_dumpst();
    sh_leave(0, 0);
}
DECLARE_SHCMD(svtdumpst,
        "svtdumpst",
        "Usage:svtdump\n"
        "used: svtdump\n");


static int shcmd_svtclrcache(unsigned argc, const char **argv)
{
    sh_print("Clear SVT cache data\n");
    SVT_CACHE_LOCK();
    svt_index_r = 0;
    svt_index_w = 0;
    svt_cache_save_info(svt_index_r, svt_index_w);
    SVT_CACHE_UNLOCK();
    sh_leave(0);
}
DECLARE_SHCMD(svtclrcache,
    "clear SVT cahche info.",
    "Usage: svtclrcache \n");

static int shcmd_svtdumpcache(unsigned argc, const char **argv)
{
    int realtm_cnt = 0, delay_cnt = 0, free_cnt = 0;
    
    SVT_CACHE_LOCK();
    if (svt_index_w == svt_index_r)
    {
        sh_print("cache file is empty!\n");
    }
    else if (svt_index_w > svt_index_r)
    {
        sh_print("cache file package count:%d\n", svt_index_w - svt_index_r);
    }
    else if (svt_index_w < svt_index_r)
    {
        sh_print("cache file package count:%d\n", (svt_cache_size + svt_index_w - svt_index_r));
    }
    SVT_CACHE_UNLOCK();

    SVT_DAT_LOCK();
    realtm_cnt = list_count(&svt_realtm_lst);
    delay_cnt = list_count(&svt_delay_lst);
    free_cnt = list_count(&svt_free_lst);
    SVT_DAT_UNLOCK();

    sh_print(
          "The data package in local RAM:\n\trealtm_lst count:%d\n\tdelay_lst count:%d\n\tfree_lst count:%d\n\ttotal count:%d\n", \
          realtm_cnt,
          delay_cnt, 
          free_cnt,
          realtm_cnt + delay_cnt);

    sh_leave(0);
}
DECLARE_SHCMD(svtdumpcache,
    "dump SVT cache info.",
    "Usage: svtdumpcache \n");
