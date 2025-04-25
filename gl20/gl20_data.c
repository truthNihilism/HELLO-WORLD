
#define _LARGEFILE64_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#include <inttypes.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include "error.h"
#include "log.h"
#include "protocol.h"
#include "shell.h"
#include "param.h"
#include "systime.h"
#include "emmc.h"
#include "file.h"
#include <pthread.h>
#include <unistd.h>
#include "rtc.h"
#include "list.h"
#include "dbc.h"
#include "can.h"
#include "init.h"
#include "gl20_prot.h"
#include "gl20_configpar.h"
#include "gl20_carlock.h"
#include "status.h"
#include "gl20_data.h"
#include "gl_fun_config.h"
#include "ble_key.h"
#include "rmtctl/schedule_charge.h"
#include "travel_data/vehicle_travel_data.h"
#include "gl20_idps_server.h"
#include "tts.h"

static gl20_info_t  gl20_infmem[2] = {{.next = &gl20_infmem[1]}, {.next = &gl20_infmem[0]}};
static gl20_info_t *gl20_inf = NULL;
static uint16_t gl20_datintv = 0;
static uint8_t  gl20_confitem_flag;

static list_t     gl20_realtm_lst;
static list_t     gl20_trans_lst;
static list_t     gl20_free_lst;
static list_t     gl20_delay_lst;
static int canact = 0;
// static uint64_t cantag_time64 = 0;

static pthread_mutex_t gl20_datmtx  = PTHREAD_MUTEX_INITIALIZER;
#define GL20_DAT_LOCK()          pthread_mutex_lock(&gl20_datmtx)
#define GL20_DAT_UNLOCK()        pthread_mutex_unlock(&gl20_datmtx)

#define GL20_CACHE_PATH "/mnt/sdcard/gl20cache/"

#define GL20_CACHE_GRADE  5
static int gl20_index_r = 0, gl20_index_w = 0;
unsigned int gl20_cache_size = 0;
#define GL20_CHARGE_MODE_SLOW  7 //慢充
#define GL20_CHARGE_MODE_FAST  5 //快充
#define GL20_CHARGE_MODE_FAILED  0xFF //无效
static pthread_mutex_t gl20_cache_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define GL20_CACHE_LOCK()          pthread_mutex_lock(&gl20_cache_mtx)
#define GL20_CACHE_UNLOCK()        pthread_mutex_unlock(&gl20_cache_mtx)
static uint8_t gl20_emmc_status_ok = 0;
static pthread_mutex_t gl20_emmcst_mtx  = PTHREAD_MUTEX_INITIALIZER;
DECLARE_DBCFLAG(gl20_mcustatus);
DECLARE_DBCFLAG(gl20_vehstat_param);
/* report packets parameter */
#define GL20_MAX_REPORT       100
static gl20_pack_t  gl20_datamem[GL20_MAX_REPORT];
#define GL20_DEFAUT_LATITUDE  30.303408 //异常场景默认纬度
#define GL20_DEFAUT_LONGITUDE  120.59506 //异常场景默认经度
#define GL20_DEFAUT_ALTITUDE  5 //异常场景默认高度
static uint64_t gl20_can_tag = 0;

static volatile GNSS_DATA gnss_state_info;
static pthread_mutex_t gps_info_mtx = PTHREAD_MUTEX_INITIALIZER;
#define GL20_WHEEL_COUNT  8

static uint8_t canreset = 0;

typedef enum
{
    GL20_RGEAR_SWITCHOFF = 0,
    GL20_RGEAR_SWITCHON,
} gl20_Rgear_switch_t;
    

static VehicleParam Vmsg_VehicleParam = VehicleParam_init_zero;
static MainParam Vmsg_MainParam = MainParam_init_default;
static gl20_postion_t   gl20DataPosition;


const gl20_tyredata_t TPMSdata_TAB[] =
{
    {GLPB_WHEEL_011, 11,  0x17},   //0
    {GLPB_WHEEL_111, 111, 0x19},   //1
    {GLPB_WHEEL_022, 22,  0x26},   //2
    {GLPB_WHEEL_021, 21,  0x27},   //3
    {GLPB_WHEEL_121, 121, 0x29},   //4
    {GLPB_WHEEL_122, 122, 0x2A},   //5
    {GLPB_WHEEL_032, 32,  0x36},   //6
    {GLPB_WHEEL_031, 31,  0x37},   //7
    {GLPB_WHEEL_131, 131, 0x39},   //8
    {GLPB_WHEEL_132, 132, 0x3A},   //9
};


static uint8_t veh_buf[PACK_DATA_LEN_MAX] = {0};


uint64_t  get_gl20_cantag(void)
{
     return gl20_can_tag;
}

gl20_info_t*  get_gl20_info(void)
{
     return gl20_inf;
}

int get_postion_info(gl20_postion_t* postion_t,unsigned char filter)
{
    if((!get_location_report_en()) && (!filter))
    {//To locate and not leave the vehicle according to regulatory requirements
    //     memset(postion_t,0,sizeof(gl20_postion_t));
    //     return 0;
    }

    pthread_mutex_lock(&gps_info_mtx);
    memcpy(postion_t,&gl20DataPosition,sizeof(gl20_postion_t));
    pthread_mutex_unlock(&gps_info_mtx);

	return 0;
}


void gl20_set_confitem_flag(unsigned char flag)
{
    gl20_confitem_flag = flag;
}

void gl20_set_datintv(uint16_t intv)
{
    gl20_datintv = intv;
}

uint16_t gl20_get_datintv(void)
{
    return gl20_datintv ;
}

uint32_t gl20_get_canact_st(void)
{
   return canact;
}
void gl20_emmc_status_set(uint8_t st)
{
    pthread_mutex_lock(&gl20_emmcst_mtx);
    gl20_emmc_status_ok = st;
    pthread_mutex_unlock(&gl20_emmcst_mtx);
}

uint8_t gl20_emmc_status_get(void)
{
    uint8_t  tmp;
    pthread_mutex_lock(&gl20_emmcst_mtx);
    tmp = gl20_emmc_status_ok;
    pthread_mutex_unlock(&gl20_emmcst_mtx);
    return tmp ;
}


uint32_t gl20_get_mcustat(MCU_STAT_TYPE type)
{
   uint32_t value = 0;

   if(type > MCU_STAT_MAX )
   {
       ERROR(" type over :%d", type);
       return 0;
   }
   
   if (gl20_inf && gl20_inf->mcustat.info[type])
   {
       value = dbc_getsig(gl20_inf->mcustat.info[type])->hold_val;
   }
   return value;
}

void gl20_data_clear_report(void)
{
    int i;

    GL20_DAT_LOCK();
    list_init(&gl20_realtm_lst);
    list_init(&gl20_trans_lst);
    list_init(&gl20_free_lst);
    list_init(&gl20_delay_lst);
    for (i = 0; i < GL20_MAX_REPORT; i++)
    {
        list_add_head(&gl20_free_lst, &gl20_datamem[i].link);
    }
    INFOR("gl20_data_clear_report");
    GL20_DAT_UNLOCK();
}

/* Convert dddmm.mmmm(double) To ddd.dd+(double)*/
static uint32_t 
gl20_data_gpsconv(double dddmm)
{
    int deg;
    double min;
    deg = dddmm / 100.0;
    min = dddmm - deg * 100;
    return (uint32_t)((deg + min / 60 + 0.5E-6) * 1000000);
}




void
gl20_data_update_gnss(GNSS_DATA *gnss_info_p)
{
    if(!gnss_info_p)return;
    pthread_mutex_lock(&gps_info_mtx);
    if (0 != (gl20DataPosition.isValid = ((gnss_info_p->isValid) ? 1 : 0)))
    {
        //DEBUG("gnss_state_info.longitude:%lf",gnss_state_info.longitude);
        //DEBUG("gnss_state_info.latitude :%lf",gnss_state_info.latitude);
        //DEBUG("gnss_state_info.altitude :%lf",gnss_state_info.altitude);
    }

    gl20DataPosition.longitude = gl20_data_gpsconv(gnss_info_p->longitude);
    gl20DataPosition.latitude  = gl20_data_gpsconv(gnss_info_p->latitude);
    gl20DataPosition.altitude  = gnss_info_p->msl;
    gl20DataPosition.direction = gnss_info_p->direction;
    gl20DataPosition.isNorth   = (gnss_info_p->latitude > 0) ? 1 : 0;
    gl20DataPosition.isEast    = (gnss_info_p->longitude > 0) ? 1 : 0;
    gl20DataPosition.kms       =  gnss_info_p->kms ;
	gl20DataPosition.stateUsed = gnss_info_p->stateUsed;
    if(gl20DataPosition.longitude == 0 && gl20DataPosition.latitude == 0){
        ERROR("gnss longitude and latitude =0");
    }

    pthread_mutex_unlock(&gps_info_mtx);
}

int gl20_get_gnss_info(void)
{
    int ret = 0;
    uint32_t size = 0;
    GNSS_DATA gnss_data ;
    size = sizeof(gnss_data);
    memset((void*)&gnss_data, 0x0, size);
    ret = moduleGNSS_get_gnss_state_call((uint8_t *)&gnss_data, &size);
    if(ret)
    {
        ERROR("gnss state call error,ret = %d",ret);
        return -1;
    }
    memcpy((void*)&gnss_state_info, (void*)&gnss_data, size);
    gl20_data_update_gnss(&gnss_data);
    idps_gpsstatus_update(&gnss_data);
    return 0;
}
/****************************************************************
 * function:     gl20_cache_check_sum
 * description:  calculate checksum
 * input:        data,
 *               len,data len
 * output:       none
 * return:       int,checksum
 ****************************************************************/
static int gl20_cache_check_sum(uint8_t *data, int len)
{
    uint8_t cs = 0;

    while (len--)
    {
        cs ^= *data++;
    }

    return cs;
}

/****************************************************************
 * function:     gl20_cache_read
 * description:  data cache read
 * input:        fd,file descriptor
 *               len,read data len
 * output:       buf
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
int gl20_cache_read(int fd, uint8_t *buf, int len)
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
 * function:     gl20_cache_write
 * description:  write data to cache
 * input:        fd,file descriptor
 *               buf,
 *               len,write data len
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
int 
gl20_cache_write(int fd, uint8_t *buf, int len)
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
 * function:     gl20_cache_save_info
 * description:  write cache information to file
 * input:        index_r : cache read index
 *               index_w : cache write index
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int 
gl20_cache_save_info(int index_r, int index_w)
{
    uint8_t info[9];
    int fd;
 
    /* check if EMMC is mpunt OK,TBD */
    if(!gl20_emmc_status_get())
    {
        ERROR("emmc is not ok");
        return 0;
    }

    if((fd = open(GL20_CACHE_PATH"cache_info", O_WRONLY | O_CREAT)) < 0)
    {
        ERROR("Fail to open cache_info:%08x",fd);
        return -1;
    }

    memcpy(info, &index_r, 4);
    memcpy(info + 4, &index_w, 4);
    info[8] = gl20_cache_check_sum(info, 8);

    if (gl20_cache_write(fd, info, 9) != 9)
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
 * function:     gl20_cache_save_pack
 * description:  save one package data to cache file
 * input:        fd,file descriptor
 *               index,write index
 *               pack
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int 
gl20_cache_save_pack(int fd, int index, gl20_pack_t *pack)
{
    int64_t posi;

    int size = sizeof(gl20_pack_t);
    posi = index * sizeof(gl20_pack_t);
    return lseek64(fd, posi, 0) < 0 || gl20_cache_write(fd, (uint8_t *)pack, size) != size;
}

static int 
gl20_data_cache_save(void)
{
    int cnt = 0, fd;
    struct stat stat_f;

    if(!gl20_emmc_status_get())
    {
        ERROR("emmc is not ok");
        return 0;
    }

    /* create dir */
    if (stat(GL20_CACHE_PATH, &stat_f) < 0 &&
        mkdir(GL20_CACHE_PATH, 1))
    {
        ERROR("Fail to create dir, reset all index");
        gl20_index_r = gl20_index_w = 0;
        return 0;
    }

    /* check if EMMC is mount OK,TBD */

    if ((fd = open(GL20_CACHE_PATH"cache_data", O_WRONLY | O_CREAT)) < 0)
    {
        ERROR("Fail to open cache_data, reset all index");
        gl20_index_r = gl20_index_w = 0;
        return 0;
    }

    while (cnt < GL20_CACHE_GRADE)
    {
        gl20_pack_t *pack;
        list_t *node;

        if ((node = list_get_head(&gl20_realtm_lst)) == NULL)
        {
            /* it should not be happened */
            ERROR("BIG ERROR: no enough data to save cache.");

            while (1);
        }

        pack = list_entry(node, gl20_pack_t, link);

        if (gl20_cache_save_pack(fd, gl20_index_w, pack) != 0)
        {
            ERROR("write cache_data fail, index=%d", gl20_index_w);
            ERROR("reset all index, cache will lost");
            gl20_index_r = gl20_index_w = 0;

            list_add_head(pack->list, node);

            break;
        }

        list_add_head(&gl20_free_lst, node);

        gl20_index_w = (gl20_index_w + 1) & (gl20_cache_size - 1);
        
        INFOR("write index:%d", gl20_index_w);

        if (gl20_index_r == gl20_index_w)
        {
            ERROR("cache_data overflow, lost index=%d", gl20_index_r);
            gl20_index_r = (gl20_index_r + 1) & (gl20_cache_size - 1);
        }

        cnt++;
    }

    if (cnt > 0)
    {
        INFOR("write %d data to cache_data", cnt);
        gl20_cache_save_info(gl20_index_r, gl20_index_w);
    }

    close(fd);
    
    return cnt;
}
/****************************************************************
 * function:     gl20_cache_load_pack
 * description:  load one package data from cache file
 * input:        fd,file descriptor
 *               index,read index
 *               pack
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int 
gl20_cache_load_pack(int fd, int index, gl20_pack_t *pack)
{
    int posi;
    int size = sizeof(gl20_pack_t);
    posi = index * sizeof(gl20_pack_t);
    return lseek(fd, posi, 0) < 0 || gl20_cache_read(fd, (uint8_t *)pack, size) != size;
}

/****************************************************************
 * function:     gl20_cache_load
 * description:  load GB_CACHE_GRADE packages data from cache file
 * input:        none
 * output:       none
 * return:       int, package cnt
 ****************************************************************/
static int 
gl20_cache_load(void)
{
    int cnt = 0, fd;

    if (gl20_index_r == gl20_index_w)
    {
        return 0;
    }

    /* check if EMMC is mount OK,TBD */
    if(!gl20_emmc_status_get())
    {
        //ERROR("emmc is not ok");
        return 0;
    }
    
    if ((fd = open(GL20_CACHE_PATH"cache_data", O_RDONLY)) < 0)
    {
        ERROR("Fail to open cache_data, reset all index");

        gl20_index_r = gl20_index_w;
        return 0;
    }

    while (cnt < GL20_CACHE_GRADE && gl20_index_r != gl20_index_w)
    {
        gl20_pack_t *pack;
        list_t *node;

        if ((node = list_get_head(&gl20_free_lst)) == NULL)
        {
            /* it should not be happened */
            ERROR("BIG ERROR: no enough buffer to load cache.");

            while (1);
        }

        pack = list_entry(node, gl20_pack_t, link);

        if (gl20_cache_load_pack(fd, gl20_index_r, pack) != 0)
        {
            ERROR("read cache_data fail, index=%d", gl20_index_r);
            ERROR("reset all index, cache will lost");
            gl20_index_r = gl20_index_w = 0;

            list_add_head(&gl20_free_lst, node);

            break;
        }

        ERROR("read data from cache_data, index_r= %d,index_w= %d", gl20_index_r,gl20_index_w);

        pack->list = &gl20_delay_lst;
        //pack->type = DATA_SCHEDULE;

        list_add_head(&gl20_delay_lst, node);

        gl20_index_r = (gl20_index_r + 1) & (gl20_cache_size - 1);
        cnt++;
    }

    if (cnt > 0)
    {
        INFOR("read %d data from cache_data", cnt);
        gl20_cache_save_info(gl20_index_r, gl20_index_w);
    }

    close(fd);
    return cnt;
}


static int 
gl20_cache_load_info(int *index_r, int *index_w)
{
    uint8_t info[9];
    int fd;
    struct stat stat_f;
    DEBUG("start to load cache info from file");

    #if 0
    if(emmc_st()!= EMMC_ST_OK)
    {
        ERROR("emmc is not ok");
        return 0;
    }
    #endif
	
    if (stat(GL20_CACHE_PATH, &stat_f) < 0 &&
        mkdir(GL20_CACHE_PATH, 0755))
    {
        ERROR("Fail to create dir, reset all index");
        *index_r = *index_w = 0;
        return -1;
    }
    if((fd = open(GL20_CACHE_PATH"cache_info", O_RDWR|O_CREAT,0644)) <0)
    {
        ERROR("Fail to open gl20 cache_info:%s",ERRSTR);
        *index_r = *index_w = 0;
        return -1;
    }
    if (gl20_cache_read(fd, info, 9) != 9 || gl20_cache_check_sum(info, 8) != info[8])
    {
        ERROR("Fail to read cache_info");
        *index_r = *index_w = 0;
        close(fd);
        return -1;
    }
    memcpy(index_r, info, 4);
    memcpy(index_w, info + 4, 4);
    close(fd);
    INFOR("read gl20 cache_info, index_r=%d, index_w=%d", *index_r, *index_w);
    return 0;
}



static int gl20_data_parse_surfix(gl20_info_t *gl20inf, int sigid, const char *sfx)
{
     unsigned int gltype, glindex;
    int ret = 0;

    assert(sigid >= 0 && sfx != NULL);

    //INFOR("sfx = :%s, sigid =%d\r\n",sfx, sigid);

    if (2 != sscanf(sfx, "C%1x%3x", &gltype, &glindex))
    {
        //ret = 0;
    }
    else
    {
        switch (gltype)
        {
            case GL20_INFO_MCUSTA_INFO:
                if (glindex >= GL20_INFO_MCUSTA_MAX_INFO)
                {
                    ERROR("MCU STAT info over %d! ", glindex);
                    break;
                }
                gl20inf->mcustat.info[glindex] = sigid;
                break;
            case GL20_INFO_XCALL_INFO:
            if (glindex >= GL20_INFO_VEH_STATUS_PARAM_MAX)
            {
                ERROR("vehicle info over %d! ", glindex);
                break;
            }
            
            gl20inf->stat_param.info[glindex] = sigid;
            INFOR("vehicle info index %d,sigid:%d! ", glindex,sigid);
           // dbc_setflag(sigid, DBC_FLAG(candbc_veh));
            break;    
                default :
                break;
        }
        ret = 5;
    }
    

    if (2 != sscanf(sfx, "V%1x%3x", &gltype, &glindex))
    {
       // ret = 0;
    }
	else
    {
        //INFOR("sfx = :%s, gltype = %d,glindex =%d \r\n", sfx,gltype,glindex);
        switch (gltype)
        {
            case GL20_DATA_VEHICLE_INFO:
				if (glindex >= GL20_MAX_VEHICLE_INFO)
				{
				    ERROR("vehicle info over %d! ", glindex);
                    break;
				}

				gl20inf->vehicle.info[glindex] = sigid;
                break;

		 	case GL20_TRAVEL_DATA_INFO:
				if (glindex >= MIN_TRAVEL_DATA_SFX_MAX)
				{
					ERROR("travel info over %d! ", glindex);
					break;
				}
				gl20inf->travel.info[glindex] = sigid;
                break;
            case GL20_OEMMSD_DATA_INFO:
				if (glindex >= MIN_OEMMSD_DATA_SFX_MAX)
				{
					ERROR("OEMMSD info over %d! ", glindex);
					break;
				}
				gl20inf->oemmsd.info[glindex] = sigid;
				break;
            default:
              break;
        }
        ret = 5;
    }
    
    if (2 != sscanf(sfx, "A%1x%3x", &gltype, &glindex))
    {
        //ret = 0;
    }
    else
    {
        switch (gltype)
        {
        
            case GL20_DATA_DRIVSAFE_INFO:
                if (glindex >= GL20_MAX_DRIVESAFE_INFO)
                {
                    ERROR("drivsafe info over %d! ", glindex);
                    break;
                }
                gl20inf->driveSafe.info[glindex] = sigid;
                break;
                
            case GL20_DATA_MAINTEN_INFO:
                if (glindex >= GL20_MAX_MAINTEN_INFO)
                {
                    ERROR("mainten info over %d! ", glindex);
                    break;
                }

                gl20inf->mainten.info[glindex] = sigid;
                break;
                
            case GL20_DATA_RUNNING_INFO:
                if (glindex >= GL20_MAX_RUNNING_INFO)
                {
                    ERROR("running info over %d! ", glindex);
                    break;
                }

                gl20inf->running.info[glindex] = sigid;
                break;
                
            case GL20_DATA_CLIMATE_INFO:
                if (glindex >= GL20_MAX_CLIMATE_INFO)
                {
                    ERROR("climate info over %d! ", glindex);
                    break;
                }

                gl20inf->climat.info[glindex] = sigid;
                break;
                
            case GL20_DATA_DRVBEHAVIOUR_INFO:
                if (glindex >= GL20_MAX_DRVBEHAVIOUR_INFO)
                {
                    ERROR("dribehaviour info over %d! ", glindex);
                    break;
                }
                gl20inf->drvbehaviour.info[glindex] = sigid;
                break;
                
            case GL20_DATA_ELECTRICVEHICLE_INFO:
                if (glindex >= GL20_MAX_ELEVEHICLE_INFO)
                {
                    ERROR("electricvehicle info over %d! ", glindex);
                    break;
                }

                gl20inf->elevehicle.info[glindex] = sigid;
                break;
            case GL20_DATA_ELE_MCU_INFO:
                if (glindex >= GL20_ELEVEHICLE_MCU_MAX)
                {
                    ERROR("electricvehicle mcu info over %d! ", glindex);
                    break;
                }

                gl20inf->elevehicle.mcu_info[glindex] = sigid;
                break;    
            case GL20_DATA_DMSDATA_INFO:
                if (glindex >= GL20_MAX_DMSDATA_INFO)
                {
                    ERROR("dmsdata info over %d! ", glindex);
                    break;
                }

                gl20inf->dmsdata.info[glindex] = sigid;
                break;
                
            case GL20_DATA_TPMSDATA_INFO:
                if (glindex >= GL20_MAX_TPMSDATA_INFO)
                {
                    ERROR("tpmsdata info over %d! ", glindex);
                    break;
                }

                gl20inf->tpmsdata.info[glindex] = sigid;
                gl20inf->tpmsdata.bufno[gl20inf->tpmsdata.cnt++] = glindex;//按顺序记录index
                if (glindex % GL20_VEHICLE_TIER_CNT == 1)
                {
                    gl20inf->tpmsdata.index [glindex / GL20_VEHICLE_TIER_CNT] = 1 ;
                    gl20inf->tpmsdata.tyrenum++;
                }
                break;

            case GL20_DATA_LOCKSPEED_INFO:
                if (glindex >= GL20_MAX_LOCKSPEED_INFO)
                {
                    ERROR("lockspeed info over %d! ", glindex);
                    break;
                }
                gl20inf->lockspeed.info[glindex] = sigid;
                break;
                
            default:
              break;

        }

        ret = 5;
    }

    if ((2 == sscanf(sfx, "D%1x%3x", &gltype, &glindex)))
    {
        switch (gltype)
        {
            case 0x01:
                if(glindex < GL20_INFO_REMOTE_DIAG_MAX_INFO)
                {
                    gl20inf->remote_sig.info[glindex] = sigid;
                }
                
                break;

            default :
                break;
        }
            
        ret = 5;
    }


    if (2 != sscanf(sfx, "Y%1x%3x", &gltype, &glindex))
    {
       // ret = 0;
    }
	else
    {
        switch (gltype)
        {
            case GL20_DATA_INSPECTION_INFO:
				if (glindex >= GL20_VEH_INSPECTION_MAX_NUM)
				{
				    ERROR("inspection info over %d! ", glindex);
                    break;
				}

				gl20inf->inspection.info[glindex] = sigid;
                break;
        
            case GL20_DATA_INSPECTION_DIAG_INFO:
                if (glindex >= GL20_VEH_INSPECTION_DIAG_MAX_NUM)
                {
                    ERROR("inspection diagnosticfault info over %d! ", glindex);
                    break;
                }

                gl20inf->inspection_diag.info[glindex] = sigid;
                break;

            default:
                break;
        }
        ret = 5;
    }

    if (2 != sscanf(sfx, "Z%1x%3x", &gltype, &glindex))
    {
        //ret = 0;
    }
    else
    {
        switch (gltype)
        {
            case GL20_TTS_MMI_SHOW_APP:
                if (glindex >= GL20_MAX_TTS_DATA_INFO)
                {
                    ERROR("TTS info over %d! ", glindex);
                    break;
                }
                
                if(glindex == GL20_TTS_MMI_RESP_STATUS )
                {
                    gl20inf->t2s.info[glindex] = sigid;
                }
                
                break;

            break;    
                default :
                break;
        }
        ret = 5;
    }


    if (2 != sscanf(sfx, "T%1x%3x", &gltype, &glindex))
    {
       // ret = 0;
    }
	else
    {
        //INFOR("sfx = :%s, gltype = %d,glindex =%d \r\n", sfx,gltype,glindex);
        switch (gltype)
        {
            case GL20_DATA_TRIGGER_INFO:
				if (glindex >= GL20_MAX_TRIGGER_INFO)
				{
				    ERROR("TRIGGERT info over %d! ", glindex);
                    break;
				}
				gl20inf->trigger.info[glindex] = sigid;
                break;
        }
        ret = 5;
    }

    return ret |  CFG_DBC_MSG_USE_FLAG;
}


static void gl20_data_parse_vehicleinfo_define(gl20_info_t *gl20inf, const char *str)
{
    /* speed valid */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_SPEEDVALID_%2x\" %2x", &index, &state))
        {
            gl20inf->vehicle.speedvlt_tbl[index] = state;
            return;
        }
    }

    /* charge */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_2CHGSTATE_%2x\" %2x", &index, &state))
        {
            gl20inf->vehicle.chargests_tbl[index] = state;
            return;
        }
    }

	/* engine state */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_2ENGINESTATE_%2x\" %2x", &index, &state))
        {
            gl20inf->vehicle.engsts_tbl[index] = state;
            return;
        }
    }
    
    /* eng block */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_ENGBLCSTATE_%2x\" %2x", &index, &state))
        {
            gl20inf->vehicle.engblocksts_tbl[index] = state;
            return;
        }
    }

    /* key state */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_KEYSTATE_%2x\" %2x", &index, &state))
        {
            gl20inf->vehicle.keysts_tbl[index] = state;
            return;
        }
    }

    /* power mode */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_VEHPOWERMODE_%2x\" %2x", &index, &state))
        {
            gl20inf->vehicle.powermode_tbl[index] = state;
            return;
        }
    }
}

static void gl20_data_parse_drisafe_define(gl20_info_t *gl20inf, const char *str)
{

    /* srs status */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_SRSSTATE_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.srsstate_tbl[index] = state;
            return;
        }
    }

    /* alarm */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_ALARM_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.alarm_tbl[index] = state;
            return;
        }
    }

    /* doorOpenStatusDriver */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_DDOOR_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.ddoor_tbl[index] = state;
            return;
        }
    }

    /* doorOpenStatusPassenger */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_PDOOR_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.pdoor_tbl[index] = state;
            return;
        }
    }

    /* doorOpenStatusDriverRear */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_DRDOOR_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.drdoor_tbl[index] = state;
            return;
        }
    }

    /* doorOpenStatusPassengerRear */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_PRDOOR_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.prdoor_tbl[index] = state;
            return;
        }
    }

    /* doorLockStatusDriver */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_DLKDOOR_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.dlkdoor_tbl[index] = state;
            return;
        }
    }

    /* doorLockStatusPassenger */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_PLKDOOR_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.plkdoor_tbl[index] = state;
            return;
        }
    }

    /* doorLockStatusDriverRear */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_DRLKDOOR_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.drlkdoor_tbl[index] = state;
            return;
        }
    }

    /* doorLockStatusPassengerRear */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_PRLKDOOR_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.prlkdoor_tbl[index] = state;
            return;
        }
    }

    /* trunkOpenStatus */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_TRUNKSTATE_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.trunkstate_tbl[index] = state;
            return;
        }
    }

    /* engineHoodOpenStatus */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_ENGHOODSTATE_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.enghood_tbl[index] = state;
            return;
        }
    }

    /* centralLockingStatus */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_CENTLKSTATE_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.centlksts_tbl[index] = state;
            return;
        }
    }

    /* seatBeltStatusDriver */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_DSEATBELTSTATE_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.dseatbelt_tbl[index] = state;
            return;
        }
    }

    /* handbrakestatus */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_HANDBRAKESTS_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.handbrakests_tbl[index] = state;
            return;
        }
    }

    /* electricParkBrakeStatus */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_EPBSTATE_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.epb_tbl[index] = state;
            return;
        }
    }

    /* electricParkBrakeStatusValidity */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_EPBVSTATE_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.epbv_tbl[index] = state;
            return;
        }
    }

    /* bulbStatus */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_BULBSTATE_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.bulbstate_tbl[index] = state;
            return;
        }
    }

    /* rideStatusThirdLeft */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_THIRDLRSTATE_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.thirdL_ride_tbl[index] = state;
            return;
        }
    }

    /* rideStatusThirdMid */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_THIRDMRSTATE_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.thirdM_ride_tbl[index] = state;
            return;
        }
    }

    /* rideStatusThirdRight */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_THIRDRRSTATE_%2x\" %2x", &index, &state))
        {
            gl20inf->driveSafe.thirdR_ride_tbl[index] = state;
            return;
        }
    }
    
    return;
}

static void gl20_data_parse_mainten_define(gl20_info_t *gl20inf, const char *str)
{
    /* tyreTempStatusDriver */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_TYRETEMPD_%2x\" %2x", &index, &state))
        {
            gl20inf->mainten.tyretempd_tbl[index] = state;
            return;
        }
    }
	
    /* tyreTempStatusPassenger */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_TYRETEMPP_%2x\" %2x", &index, &state))
        {
            gl20inf->mainten.tyretempp_tbl[index] = state;
            return;
        }
    }
	
    /* tyreTempStatusDriverRear */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_TYRETEMPDR_%2x\" %2x", &index, &state))
        {
            gl20inf->mainten.tyretempdr_tbl[index] = state;
            return;
        }
    }
	
    /* tyreTempStatusPassengerRear */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_TYRETEMPPR_%2x\" %2x", &index, &state))
        {
            gl20inf->mainten.tyretemppr_tbl[index] = state;
            return;
        }
    }
	
    /* tyrePressureStatusDriver */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_TYREPRESD_%2x\" %2x", &index, &state))
        {
            gl20inf->mainten.tyreprespr_tbl[index] = state;
            return;
        }
    }
	
    /* tyrePressureStatusPassenger */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_TYREPRESP_%2x\" %2x", &index, &state))
        {
            gl20inf->mainten.tyrepresp_tbl[index] = state;
            return;
        }
    }
	
    /* tyrePressureStatusDriverRear */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_TYREPRESDR_%2x\" %2x", &index, &state))
        {
            gl20inf->mainten.tyrepresdr_tbl[index] = state;
            return;
        }
    }
	
    /* tyrePressureStatusPassengerRear */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_TYREPRESPR_%2x\" %2x", &index, &state))
        {
            gl20inf->mainten.tyreprespr_tbl[index] = state;
            return;
        }
    }	
	
    /* tyrePreWarningDriver */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_TYREWARND_%2x\" %2x", &index, &state))
        {
            gl20inf->mainten.tyreprewarnd_tbl[index] = state;
            return;
        }
    }	
	
    /* tyrePreWarningPassenger */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_TYREWARNP_%2x\" %2x", &index, &state))
        {
            gl20inf->mainten.tyreprewarnp_tbl[index] = state;
            return;
        }
    }	
	
    /* tyrePreWarningDriverRear */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_TYREWARNDR_%2x\" %2x", &index, &state))
        {
            gl20inf->mainten.tyreprewarndr_tbl[index] = state;
            return;
        }
    }	
	
    /* tyrePreWarningPassengerRear */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_TYREWARNPR_%2x\" %2x", &index, &state))
        {
            gl20inf->mainten.tyreprewarnpr_tbl[index] = state;
            return;
        }
    }	
	
    /* serviceWarningStatus */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_SERVWARNSTATE_%2x\" %2x", &index, &state))
        {
            gl20inf->mainten.servwarn_tbl[index] = state;
            return;
        }
    }
    return;
}

static void gl20_data_parse_running_define(gl20_info_t *gl20inf, const char *str)
{	
	
    /* engineOilPressureWarning */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_OILPRESWARN_%2x\" %2x", &index, &state))
        {
            gl20inf->running.oilpreswarn_tbl[index] = state;
            return;
        }
    }
	return;
}

static void gl20_data_parse_climate_define(gl20_info_t *gl20inf, const char *str)
{
    /* winStatusDriverValidity */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_WINSTDV_%2x\" %2x", &index, &state))
        {
            gl20inf->climat.winstdv_tbl[index] = state;
            return;
        }
    }
	
    /* winStatusPassengerValidity */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_WINSTPV_%2x\" %2x", &index, &state))
        {
            gl20inf->climat.winstpv_tbl[index] = state;
            return;
        }
    }
	
    /* winStatusDriverRearValidity */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_WINSTDRV_%2x\" %2x", &index, &state))
        {
            gl20inf->climat.winstdrv_tbl[index] = state;
            return;
        }
    }
	
    /* winStatusPassengerRearValidity */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_WINSTPRV_%2x\" %2x", &index, &state))
        {
            gl20inf->climat.winstprv_tbl[index] = state;
            return;
        }
    }
	
    /* ventilateStatus */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_VENTSTS_%2x\" %2x", &index, &state))
        {
            gl20inf->climat.ventst_tbl[index] = state;
            return;
        }
    }
	
    /* exteriorTempValidity */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_EXTTEMPV_%2x\" %2x", &index, &state))
        {
            gl20inf->climat.exttempv_tbl[index] = state;
            return;
        }
    }
	
    /* preClimateActive */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_PRECLIMACTIVE_%2x\" %2x", &index, &state))
        {
            gl20inf->climat.preclimactive_tbl[index] = state;
            return;
        }
    }
	
    /* airCleanSts */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_AIRCLEANSTS_%2x\" %2x", &index, &state))
        {
            gl20inf->climat.aircleansts_tbl[index] = state;
            return;
        }
    }
	
    /* drvHeatSts */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_DRVHEATSTS_%2x\" %2x", &index, &state))
        {
            gl20inf->climat.drvheatsts_tbl[index] = state;
            return;
        }
    }
	
    /* drvVentSts */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_DRVVENTSTS_%2x\" %2x", &index, &state))
        {
            gl20inf->climat.drvventsts_tbl[index] = state;
            return;
        }
    }

    /* defrostStatus */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_DEFROSTSTS_%2x\" %2x", &index, &state))
        {
            gl20inf->climat.defroststs_tbl[index] = state;
            return;
        }
    }
	return;
}

static void gl20_data_parse_drvbehaviour_define(gl20_info_t *gl20inf, const char *str)
{
    /* cruiseControlStatus */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_CCSTS_%2x\" %2x", &index, &state))
        {
            gl20inf->drvbehaviour.ccsts_tbl[index] = state;
            return;
        }
    }
    
    /* transmissionGearPosition */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_GEARPOS_%2x\" %2x", &index, &state))
        {
            gl20inf->drvbehaviour.gearpos_tbl[index] = state;
            gl20inf->drvbehaviour.gearpos_tbl_use_flag = 1;
            return;
        }
    }

    /* accStatus */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_ACCSTATUS_%2x\" %2x", &index, &state))
        {
            gl20inf->drvbehaviour.acc_tbl[index] = state;
            return;
        }
    }

     /* accStatus */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_FRSADASFRSAEBS_%2x\" %2x", &index, &state))
        {
            gl20inf->drvbehaviour.collision_tbl[index] = state;
            return;
        }
    }
    /* accStatus */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_FRSAEBSCWARNLEVEL_%2x\" %2x", &index, &state))
        {
            gl20inf->drvbehaviour.CWarnLlevel_tbl[index] = state;
            return;
        }
    }
    /*brakePedalDepressedValidity*/
    {
        unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_BRAKEVALIDITY_%2x\" %2x", &index, &state))
        {
            gl20inf->drvbehaviour.BrakeValidity_tbl[index] = state;
            return;
        }
       }

    return;
}

static void gl20_data_parse_elevehicle_define(gl20_info_t *gl20inf, const char *str)
{
    /* isCharging */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_ISCHARGE_%2x\" %2x", &index, &state))
        {
            gl20inf->elevehicle.ifcharg_tbl[index] = state;
            return;
        }
    }
	
    /* isPluggedIn */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_ISPLUGGEDIN_%2x\" %2x", &index, &state))
        {
            gl20inf->elevehicle.pluggedin_tbl[index] = state;
            return;
        }
    }

    /* chargeLightStatus */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_CHARGELIGHTSTS_%2x\" %2x", &index, &state))
        {
            gl20inf->elevehicle.chargelight_tbl[index] = state;
            return;
        }
    }
	
    /* statusOfChargerConnection */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_SOCCONECT_%2x\" %2x", &index, &state))
        {
            gl20inf->elevehicle.socconect_tbl[index] = state;
            return;
        }
    }

    #if 0
    /* chargerState */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_CHARGEST_%2x\" %2x", &index, &state))
        {
            gl20inf->elevehicle.charest_tbl[index] = state;
            return;
        }
    }
    #endif
	
    /* emsHVRBSError */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_EMSHVRBSERR_%2x\" %2x", &index, &state))
        {
            gl20inf->elevehicle.emshvrbserr_tbl[index] = state;
            return;
        }
    }
	
    /* emsRBSModeDisplay */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_EMSRBSMODE_%2x\" %2x", &index, &state))
        {
            gl20inf->elevehicle.rbsmode_tbl[index] = state;
            return;
        }
    }
	
    /* emsOVPActive */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_EMSOVPACTIVE_%2x\" %2x", &index, &state))
        {
            gl20inf->elevehicle.emsovpactive_tbl[index] = state;
            return;
        }
    }
	
    /* chargeHvSts */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_CHARGEHVSTS_%2x\" %2x", &index, &state))
        {
            gl20inf->elevehicle.chargehvsts_tbl[index] = state;
            return;
        }
    }
	
    /* ptReady */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_PTREADY_%2x\" %2x", &index, &state))
        {
            gl20inf->elevehicle.ptready_tbl[index] = state;
            return;
        }
    }
	
    /* bookChargeSts */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_BOOKCHARGESTS_%2x\" %2x", &index, &state))
        {
            gl20inf->elevehicle.bookchargests_tbl[index] = state;
            return;
        }
    }
	
    /* chargeType */
    {
         unsigned int state, index;

        if (2 == sscanf(str, "BA_ \"IN_CHARGETYPE_%2x\" %2x", &index, &state))
        {
            gl20inf->elevehicle.chargetype_tbl[index] = state;
            return;
        }
    }
	return;
}


static void gl20_data_parse_define(gl20_info_t *gl20inf, const char *str)
{
    assert(str != NULL);

    gl20_data_parse_vehicleinfo_define(gl20inf, str);
    gl20_data_parse_drisafe_define(gl20inf, str);
	gl20_data_parse_mainten_define(gl20inf, str);
	gl20_data_parse_running_define(gl20inf, str);
	gl20_data_parse_climate_define(gl20inf, str);
	gl20_data_parse_drvbehaviour_define(gl20inf, str);
	gl20_data_parse_elevehicle_define(gl20inf, str);
}


#if 0
/* Convert dddmm.mmmm(double) To ddd.dd+(double)*/
static uint32_t gl20_data_gpsconv(double dddmm)
{
    int deg;
    double min;

    deg = dddmm / 100.0;
    min = dddmm - deg * 100;

    return (uint32_t)((deg + min / 60 + 0.5E-6) * 1000000);
}
#endif

int gl20_VehicleParam_Position_set(VehicleParam_Position *des,unsigned char filter)
{
    VehicleParam_Position *pobj = des;
	static uint32_t  longitudeBak = 0;
    static uint32_t  latitudeBak  = 0;
    static uint32_t  altitudeBak  = 0;

    if (pobj)
    {
        gl20_postion_t postion_temp;
        get_postion_info(&postion_temp,filter);
        longitudeBak = postion_temp.longitude;
        latitudeBak  = postion_temp.latitude;
        altitudeBak  = postion_temp.altitude;
		if (postion_temp.isValid)
	    {
            pobj->posCanBeTrusted = 1;
            pobj->posState = 1;
	    }
        else 
        {
            pobj->posCanBeTrusted = 0;
            pobj->posState = 0;
        }

        if((!get_location_report_en()) && (!filter))
        {
            pobj->latitude = 0;
            pobj->longitude = 0;
            pobj->altitude = 0;
        }
        else
        {
            //兜底处理，当数据都为0的时候，默认上报：30.303408，120.59506
            if(latitudeBak == 0 && longitudeBak == 0){
                latitudeBak = gl20_data_gpsconv(GL20_DEFAUT_LATITUDE);
                longitudeBak = gl20_data_gpsconv(GL20_DEFAUT_LONGITUDE);
                altitudeBak  = GL20_DEFAUT_ALTITUDE;
            }
            pobj->latitude = latitudeBak;
            pobj->longitude = longitudeBak;
            pobj->altitude = altitudeBak*10;
        }
		pobj->has_direction = 1;
        pobj->direction = postion_temp.direction;
		pobj->has_posCanBeTrusted = 1;
        pobj->has_posState = 1;
        pobj->locationSwitch = get_location_report_en();
        pobj->has_locationSwitch = 1;
        pobj->coordinate = VehicleParam_Position_Coordinate_WGS84;
    } 

    //DEBUG("isValid:%d",postion_temp.isValid);
    //DEBUG("longitude:%d",postion_temp.longitude);
    //DEBUG("latitude :%d",postion_temp.latitude);
    return 0;
}


static uint8_t get_gps_satellites_value(void)
{
	gl20_postion_t postion_dat;
	get_postion_info(&postion_dat,0);
	return postion_dat.stateUsed;
}

/*
LEVEL 0: (-∞,11) || (31,+∞)
LEVEL 1: [11,14) 
LEVEL 2: [14,18) 
LEVEL 3: [18,23) 
LEVEL 4: [23,26) 
LEVEL 5: (26,31] 
*/
static uint8_t get_signalStrength_value(void)
{
	uint8_t csq_val = 0xff;
	uint8_t csq_lev = 0;
	if (param_get_by_id_u8(PARA_CFG_NET_SINGAL_LEVEL, &csq_lev))
	{
		ERROR("Fail to get signal_level"); 
		return csq_val;
	}

	if(csq_lev == CSQ_NONE)csq_val = 0;
	else if(csq_lev == CSQ_POOR)csq_val = 11;
    else if(csq_lev == CSQ_MODERATE)csq_val = 14;
    else if(csq_lev == CSQ_GOOD)csq_val = 18;
    else if(csq_lev == CSQ_GREAT)csq_val = 23;
	else if(csq_lev == CSQ_EXCELL)csq_val = 26;
	return csq_val;

}

int gl20_VehicleParam_temStatus_set(VehicleParam_TEMStatus *des)
{
    VehicleParam_TEMStatus *pobj = des;
    uint8_t nettype = 5;
	uint8_t power_mode;

	if(get_kl30_st() && (get_workvol_vol() > 5000)){
		power_mode = VehicleParam_PowerSource_MAINBATTERY;
	}
	else{
		power_mode = VehicleParam_PowerSource_BACKUPBATTERY;
	}

    if (pobj)
    {
        pobj->powerSource = power_mode;
		pobj->powerMode = get_gl20_powerst();
		pobj->has_healthStatus = 1;
		pobj->healthStatus =  VehicleParam_HealthStatus_HEALT_STATUS_OK;

		pobj->backupBattery.has_voltage = 1;
		/*TSP单位0.1v mv转成0.1v*/
		pobj->backupBattery.voltage = get_batt_vol() / 100; 
		pobj->has_backupBattery = 1;

		pobj->has_platform =  1;
		pobj->platform =  get_funconfig_value(FUNC_LOCK_TYPE) ? 2 : 1;
        
		pobj->has_model =  1;
		pobj->model =  get_funconfig_value(FUNC_VEHICLE_TYPE) ;
 
		pobj->has_lockType =  1;
		pobj->lockType =  get_funconfig_value(FUNC_LOCK_TYPE);

        if (param_get_by_id_u8(PARA_CFG_GL20_NETTYPE, &nettype))
        {
            ERROR("Fail to get nettype configfile"); 
        }
        switch (nettype)
        {
            case SIM_NETWORK_TYPE_2G:
                pobj->networkAccessStatus = VehicleParam_NetworkAccessStatus_NETWORK_2G;
                break;
            case SIM_NETWORK_TYPE_3G:
                pobj->networkAccessStatus = VehicleParam_NetworkAccessStatus_NETWORK_3G;
                break;
            case SIM_NETWORK_TYPE_4G:
                pobj->networkAccessStatus = VehicleParam_NetworkAccessStatus_NETWORK_4G;
                break;
            case SIM_NETWORK_TYPE_5G:
                pobj->networkAccessStatus = VehicleParam_NetworkAccessStatus_NETWORK_5G;
                break; 
            default:
                pobj->networkAccessStatus = VehicleParam_NetworkAccessStatus_NETWORK_5G;
                ERROR( "net type: unknown");
                break;
        }
		
		pobj->satellites = get_gps_satellites_value();
		pobj->has_satellites = 1;

		pobj->signalStrength = get_signalStrength_value();
		pobj->has_signalStrength = 1;

        return 0;
    } 
    
    return -1;
}



int gl20_VehicleParam_oemmsd_set(VehicleParam_OEMMSD *des)
{
    VehicleParam_OEMMSD *pobj = des;
    uint32_t tmp = 0;
    
    if (pobj)
    {
        if(!gl20_inf)
        {
            ERROR("gl20_inf is NULL");
            return -1;
        }
        
        if(gl20_VehicleParam_Position_set(&pobj->position,0))
        {
            ERROR("GL20  VehicleParam position set error");
            return -1;
        }

        gl20_postion_t postion_temp;
        get_postion_info(&postion_temp,0);

        pobj->has_direction = 1;
		pobj->direction = postion_temp.direction;

		/* speed */
		pobj->has_speed = 1;
		tmp = gl20_inf->vehicle.info[GL20_VINF_SPEED] ?
                  dbc_getsig(gl20_inf->vehicle.info[GL20_VINF_SPEED])->curr_val * 100 : 0xffff;
		pobj->speed = tmp;
        
        pobj->has_speedValidity = 1;
		/* speedValidity */
        if (gl20_inf->vehicle.info[GL20_VINF_SPEEDVLT])
        {
            tmp = dbc_getsig(gl20_inf->vehicle.info[GL20_VINF_SPEEDVLT])->ltsp_val;
            pobj->speedValidity = gl20_inf->vehicle.speedvlt_tbl[tmp] ? gl20_inf->vehicle.speedvlt_tbl[tmp] : 0;
        }
        else
        {
            pobj->speedValidity = 0;
        }
        /*numberOfPassengers*/
        pobj->has_numberOfPassengers = 1;
        tmp = 0;
        for (int i = 0;i < MIN_OEMMSD_DATA_SFX_MAX - 1;i++)
        {
            if (gl20_inf->oemmsd.info[i+1] && dbc_getsig(gl20_inf->oemmsd.info[i+1])->curr_val)
            {
                tmp++;
            }
        }
        pobj->numberOfPassengers = tmp;
        return 0;
    } 
    
    return -1;
}


int gl20_VehicleParam_DrivingSafetyStatus_set(gl20_info_t *gbinf, VehicleParam_DrivingSafetyStatus *des)
{
    VehicleParam_DrivingSafetyStatus *pobj = des;
	int32_t tmp;

	if (pobj)
	{
		/* srsStatus */        
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SRSSTS])
        {
            pobj->has_srsStatus = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SRSSTS])->ltsp_val;
            pobj->srsStatus = (tmp == 0xff) ? VehicleParam_SrsStatus_NO_SRS_INFO : VehicleParam_SrsStatus_SRS_DEPLOYED;
        }
        
		/* vehicleAlarm */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_ALARM])
        {
            pobj->has_vehicleAlarm = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_ALARM])->curr_val;
            pobj->vehicleAlarm = tmp;
        }
        
		/* doorOpenStatusDriver */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DDOOR])
        {
            pobj->has_doorOpenStatusDriver = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DDOOR])->ltsp_val;
            pobj->doorOpenStatusDriver = tmp;
        }
		
		/* doorOpenStatusPassenger */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PDOOR])
        {
            pobj->has_doorOpenStatusPassenger = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PDOOR])->ltsp_val;
            pobj->doorOpenStatusPassenger = tmp;
        }
		
		/* doorOpenStatusDriverRear */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DRDOOR])
        {
            pobj->has_doorOpenStatusDriverRear = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DRDOOR])->ltsp_val;
            pobj->doorOpenStatusDriverRear = tmp;
        }
		
		/* doorOpenStatusPassengerRear */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PRDOOR])
        {
            pobj->has_doorOpenStatusPassengerRear = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PRDOOR])->ltsp_val;
            pobj->doorOpenStatusPassengerRear = tmp;
        }
		 
		/* doorLockStatusDriver */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DLKDOOR])
        {
            pobj->has_doorLockStatusDriver = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DLKDOOR])->ltsp_val;
            pobj->doorLockStatusDriver = tmp;
        }
        
		/* doorLockStatusPassenger */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PLKDOOR])
        {
            pobj->has_doorLockStatusPassenger = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PLKDOOR])->ltsp_val;
            pobj->doorLockStatusPassenger = tmp;
        }
		
		/* doorLockStatusDriverRear */
		if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DRLKDOOR])
		{
		    pobj->has_doorLockStatusDriverRear = 1;
		    tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DRLKDOOR])->ltsp_val;
		    pobj->doorLockStatusDriverRear = gbinf->driveSafe.drlkdoor_tbl[tmp] ? gbinf->driveSafe.drlkdoor_tbl[tmp] : 0;
        }

		/* doorLockStatusPassengerRear */
		if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PRLKDOOR])
		{
		    pobj->has_doorLockStatusPassengerRear = 1;
		    tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PRLKDOOR])->ltsp_val;
		    pobj->doorLockStatusPassengerRear = gbinf->driveSafe.prlkdoor_tbl[tmp] ? gbinf->driveSafe.prlkdoor_tbl[tmp] : 0;
        }

		/* trunkOpenStatus */
		if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_TRUNKSTS])
		{
		    pobj->has_trunkOpenStatus = 1;
		    tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_TRUNKSTS])->ltsp_val;
		    pobj->trunkOpenStatus = gbinf->driveSafe.trunkstate_tbl[tmp] ? gbinf->driveSafe.trunkstate_tbl[tmp] : 0;
        }

		/* engineHoodOpenStatus */
		if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_ENGHOODSTS])
		{
		    pobj->has_engineHoodOpenStatus = 1;
		    tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_ENGHOODSTS])->ltsp_val;
		    pobj->engineHoodOpenStatus = gbinf->driveSafe.enghood_tbl[tmp] ? gbinf->driveSafe.enghood_tbl[tmp] : 0;
        }
        

        /* centrallockingstatus */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_CENTLKSTS])
        {
            pobj->has_centralLockingStatus = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_CENTLKSTS])->ltsp_val;
            pobj->centralLockingStatus = tmp;
        }
		
		/* seatBeltStatusDriver */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSD])
        {
		    pobj->has_seatBeltStatusDriver = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSD])->ltsp_val;
            pobj->seatBeltStatusDriver = gbinf->driveSafe.dseatbelt_tbl[tmp] ? gbinf->driveSafe.dseatbelt_tbl[tmp] : 0;
        }

		/* seatBeltStatusPassenger */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSP])
        {
		    pobj->has_seatBeltStatusPassenger = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSP])->ltsp_val;
            pobj->seatBeltStatusPassenger = gbinf->driveSafe.dseatbelt_tbl[tmp] ? gbinf->driveSafe.dseatbelt_tbl[tmp] : 0;
        }
        
		/* seatBeltStatusDriverRear */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSDR])
        {
		    pobj->has_seatBeltStatusDriverRear = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSDR])->ltsp_val;
            pobj->seatBeltStatusDriverRear = gbinf->driveSafe.dseatbelt_tbl[tmp] ? gbinf->driveSafe.dseatbelt_tbl[tmp] : 0;
        }
        
		/* seatBeltStatusPassengerRear */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSPR])
        {
		    pobj->has_seatBeltStatusPassengerRear = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSPR])->ltsp_val;
            pobj->seatBeltStatusPassengerRear = gbinf->driveSafe.dseatbelt_tbl[tmp] ? gbinf->driveSafe.dseatbelt_tbl[tmp] : 0;
        }
        
		/* handbrakestatus */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_HANDBRAKESTS])
        {
            pobj->has_handBrakeStatus = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_HANDBRAKESTS])->ltsp_val; 
            pobj->handBrakeStatus = gbinf->driveSafe.handbrakests_tbl[tmp] ? gbinf->driveSafe.handbrakests_tbl[tmp] : 0;
        }
        
		/* electricParkBrakeStatus */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_ELEPBS])
        {
            pobj->has_electricParkBrakeStatus = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_ELEPBS])->ltsp_val;
            pobj->electricParkBrakeStatus = gbinf->driveSafe.epb_tbl[tmp] ? gbinf->driveSafe.epb_tbl[tmp] : 0;
        }
        
		/* electricParkBrakeStatusValidity */
		if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_ELEPBSVALID])
		{
		    pobj->has_electricParkBrakeStatusValidity = 1;
		    tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_ELEPBSVALID])->ltsp_val;
		    pobj->electricParkBrakeStatusValidity = gbinf->driveSafe.epbv_tbl[tmp] ? gbinf->driveSafe.epbv_tbl[tmp] : 0;
        }
        
		/* bulbStatus */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_BULBSTS])
        {
            pobj->has_bulbStatus = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_BULBSTS])->ltsp_val;
		    //pobj->bulbStatus = gbinf->driveSafe.bulbstate_tbl[tmp] ? gbinf->driveSafe.bulbstate_tbl[tmp] : 0;
            pobj->bulbStatus = tmp;
        }
        
		/* tfstatus */

        {
            //TF卡状态
            //0: TF卡正常;     1: TF卡损坏; 2: TF卡已满; 3: TF卡未插卡;
            //11: TF卡格式异常; 12: TF卡写入数据异常; 13: TF卡读取数据异常
            int32_t stat[] = { 0x0,0x3,0xb,0x03,0x03,0x2,0x3};
            pobj->has_tfStatus = 1;
            //tmp = emmc_st();
			tmp = gl20_get_emmcst();
            pobj->tfStatus = (tmp < EMMC_ST_MAX) ?  stat[tmp] : 0xb;
        }
        
		/* ridestatusdriver */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_RDSTS])
        {
            pobj->has_rideStatusDriver = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_RDSTS])->ltsp_val;
            pobj->rideStatusDriver = tmp;
        }
        
		/* ridestatuspassenger */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_RPSTS])
        {
            pobj->has_rideStatusPassenger = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_RPSTS])->ltsp_val;
            pobj->rideStatusPassenger = tmp;
        }
        
		/* ridestatuspassenger */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_RSLSTS])
        {
            pobj->has_rideStatusSecondLef = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_RSLSTS])->ltsp_val;
            pobj->rideStatusSecondLef = tmp;
        }
        
		/* ridestatussecondright */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_RSRSTS])
        {
            pobj->has_rideStatusSecondRight = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_RSRSTS])->ltsp_val;
            pobj->rideStatusSecondRight = tmp;
        }
        
		/* ridestatusthirdleft */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_RTLSTS])
        {
            pobj->has_rideStatusThirdLeft = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_RTLSTS])->ltsp_val;
            pobj->rideStatusThirdLeft = tmp;
        }
        
		/* ridestatusthirdmid */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_RTMSTS])
        {
            pobj->has_rideStatusThirdMid = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_RTMSTS])->ltsp_val;
            pobj->rideStatusThirdMid = tmp;
        }
        
		/* ridestatusthirdright */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_RTRSTS])
        {
            pobj->has_rideStatusThirdRight = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_RTRSTS])->ltsp_val;
            pobj->rideStatusThirdRight = tmp;
        }
		
        /* deadweight */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DEADWEIGHT])  /*换算单位 kg,精度 0.1*/
        {
            pobj->has_deadweight= 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DEADWEIGHT])->ltsp_val*10 ;
            pobj->deadweight = tmp;
        }
		
        /* alcoholconcentration mg/100ml,精度 0.1 */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_ALCOHOL])
        {
            pobj->has_alcoholConcentration = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_ALCOHOL])->ltsp_val * 10;
            pobj->alcoholConcentration = tmp;
        }
        /* pmsWeight */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PMSWEIGHT])  /*换算单位 kg,精度 0.1*/
        {
            pobj->has_pmsWeight = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PMSWEIGHT])->ltsp_val*10 ;
            pobj->pmsWeight = tmp;
        }

        /* scheduleCarInfo */
        if(Vehicle_scheduleCarInfo_data_set(&pobj->scheduleCarInfo))
        {
            return -1;
        }
        pobj->has_scheduleCarInfo = 1;
	}
	return 0;
	
}


int gl20_VehicleParam_DrivingSafetyStatus_seatBeltStatus_set(gl20_info_t *gbinf, VehicleParam_DrivingSafetyStatus *des)
{
    VehicleParam_DrivingSafetyStatus *pobj = des;
	int32_t tmp;

	if (pobj)
	{
		/* seatBeltStatusDriver */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSD])
        {
		    pobj->has_seatBeltStatusDriver = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSD])->ltsp_val;
            pobj->seatBeltStatusDriver = gbinf->driveSafe.dseatbelt_tbl[tmp] ? gbinf->driveSafe.dseatbelt_tbl[tmp] : 0;
        }

		/* seatBeltStatusPassenger */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSP])
        {
		    pobj->has_seatBeltStatusPassenger = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSP])->ltsp_val;
            pobj->seatBeltStatusPassenger = gbinf->driveSafe.dseatbelt_tbl[tmp] ? gbinf->driveSafe.dseatbelt_tbl[tmp] : 0;
        }
        
		/* seatBeltStatusDriverRear */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSDR])
        {
		    pobj->has_seatBeltStatusDriverRear = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSDR])->ltsp_val;
            pobj->seatBeltStatusDriverRear = gbinf->driveSafe.dseatbelt_tbl[tmp] ? gbinf->driveSafe.dseatbelt_tbl[tmp] : 0;
        }
        
		/* seatBeltStatusPassengerRear */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSPR])
        {
		    pobj->has_seatBeltStatusPassengerRear = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSPR])->ltsp_val;
            pobj->seatBeltStatusPassengerRear = gbinf->driveSafe.dseatbelt_tbl[tmp] ? gbinf->driveSafe.dseatbelt_tbl[tmp] : 0;
        }
	}
	return 0;
	
}


int gl20_VehicleParam_DoorLockStatus_set(gl20_info_t *gbinf, VehicleParam_DrivingSafetyStatus *des)
{
    VehicleParam_DrivingSafetyStatus *pobj = des;
	int32_t tmp;

	if (pobj)
	{
		/* doorOpenStatusDriver */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DDOOR])
        {
            pobj->has_doorOpenStatusDriver = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DDOOR])->ltsp_val;
            pobj->doorOpenStatusDriver = tmp;
        }
		
		/* doorOpenStatusPassenger */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PDOOR])
        {
            pobj->has_doorOpenStatusPassenger = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PDOOR])->ltsp_val;
            pobj->doorOpenStatusPassenger = tmp;
        }
		
		/* doorOpenStatusDriverRear */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DRDOOR])
        {
            pobj->has_doorOpenStatusDriverRear = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DRDOOR])->ltsp_val;
            pobj->doorOpenStatusDriverRear = tmp;
        }
		
		/* doorOpenStatusPassengerRear */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PRDOOR])
        {
            pobj->has_doorOpenStatusPassengerRear = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PRDOOR])->ltsp_val;
            pobj->doorOpenStatusPassengerRear = tmp;
        }
		 
		/* doorLockStatusDriver */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DLKDOOR])
        {
            pobj->has_doorLockStatusDriver = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DLKDOOR])->ltsp_val;
            pobj->doorLockStatusDriver = tmp;
        }
        
		/* doorLockStatusPassenger */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PLKDOOR])
        {
            pobj->has_doorLockStatusPassenger = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PLKDOOR])->ltsp_val;
            pobj->doorLockStatusPassenger = tmp;
        }
		
		/* doorLockStatusDriverRear */
		if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DRLKDOOR])
		{
		    pobj->has_doorLockStatusDriverRear = 1;
		    tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DRLKDOOR])->ltsp_val;
		    pobj->doorLockStatusDriverRear = gbinf->driveSafe.drlkdoor_tbl[tmp] ? gbinf->driveSafe.drlkdoor_tbl[tmp] : 0;
        }

		/* doorLockStatusPassengerRear */
		if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PRLKDOOR])
		{
		    pobj->has_doorLockStatusPassengerRear = 1;
		    tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PRLKDOOR])->ltsp_val;
		    pobj->doorLockStatusPassengerRear = gbinf->driveSafe.prlkdoor_tbl[tmp] ? gbinf->driveSafe.prlkdoor_tbl[tmp] : 0;
        }

        /* centrallockingstatus */
        if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_CENTLKSTS])
        {
            pobj->has_centralLockingStatus = 1;
            tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_CENTLKSTS])->ltsp_val;
            pobj->centralLockingStatus = tmp;
        }
		
	}
	return 0;
	
}


int gl20_mainBatteryStatus_set(gl20_info_t *gbinf, VehicleParam_BatteryStatus *des)
{
    gl20_t *gl20 = gl20_get_gl20();
    VehicleParam_BatteryStatus *pobj = des;
    int32_t tmp;

	if (pobj)
	{
		pobj->has_stateOfCharge = 1;
	    pobj->stateOfCharge = VehicleParam_StateOfCharge_NORMAL;

        /* state0fCharge */
        if (gbinf->mainten.info[GL20_MAINTENANCE_STATECHARGE])
        {   
            pobj->has_stateOfCharge = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_STATECHARGE])->ltsp_val;
            pobj->stateOfCharge = tmp;
        }

        /* chargeLevel */
        if (gbinf->mainten.info[GL20_MAINTENANCE_MAINCHRLEV])
        {   
            pobj->has_chargeLevel = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_MAINCHRLEV])->ltsp_val;
            pobj->chargeLevel = tmp;
        }
        
        /* stateOfHealth */
        if (gbinf->mainten.info[GL20_MAINTENANCE_MAINHEALTH])
        {   
            pobj->has_stateOfHealth = 1;
            if(dbc_getsig(gbinf->elevehicle.info[GL20_MAINTENANCE_MAINHEALTH])->message->time64)
            {
                gl20->state.value_soh = dbc_getsig(gbinf->elevehicle.info[GL20_MAINTENANCE_MAINHEALTH])->ltsp_val ;
            } 
            pobj->stateOfHealth = gl20->state.value_soh;
        }
        
        /* voltage */
        if (gbinf->mainten.info[GL20_MAINTENANCE_MAINVOLT])
        {   
            pobj->has_voltage = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_MAINVOLT])->ltsp_val *10;
            pobj->voltage = tmp;
        }
	}
	
	return 0;
}

int gl20_flexibleMaintenance_set(gl20_info_t *gbinf, VehicleParam_FlexibleMaintenance *des)
{
    VehicleParam_FlexibleMaintenance *pobj = des;
    int32_t tmp;

    if (pobj)
	{
        pobj->brakePadWear_count = GL20_WHEEL_COUNT;
        pobj->brakePadWear = (VehicleParam_FlexibleMaintenance_BrakePadWear *)malloc(sizeof(VehicleParam_FlexibleMaintenance_BrakePadWear) * pobj->brakePadWear_count);
        if (pobj->brakePadWear == NULL)
	    {
	        ERROR("malloc VehicleParam flexibleMaintenance brakePadWear is failed!");
	        return -1;
	    }
        memset(pobj->brakePadWear,0, sizeof(VehicleParam_FlexibleMaintenance_BrakePadWear) * pobj->brakePadWear_count);
        
        for(int i = 0; i < pobj->brakePadWear_count; i++)
        {
            if(gbinf->mainten.info[(GL20_MAINTENANCE_BLRFALW + i)])
            {
                pobj->brakePadWear[i].has_location = 1;
                pobj->brakePadWear[i].location = i+1;
                pobj->brakePadWear[i].has_attritionValue = 1;
                tmp = dbc_getsig(gbinf->mainten.info[(GL20_MAINTENANCE_BLRFALW + i)])->ltsp_val;
                pobj->brakePadWear[i].attritionValue = tmp;
            }
        }

        if(gbinf->mainten.info[(GL20_MAINTENANCE_AIRDRCARLIFEREMAIN)])
        {
            pobj->has_airDrCarLifeRemain = 1;
            pobj->airDrCarLifeRemain = dbc_getsig(gbinf->mainten.info[(GL20_MAINTENANCE_AIRDRCARLIFEREMAIN)])->ltsp_val;
        }
        
	}
	
	return 0;
}

int gl20_pb_release_AdditionalVehicleStatus_flexibleMaintenance(VehicleParam *vehiclepobj)
{
    if(vehiclepobj != NULL)
    {
        if(vehiclepobj->additionalVehicleStatus.maintenanceStatus.flexibleMaintenance.brakePadWear)
        {
            free(vehiclepobj->additionalVehicleStatus.maintenanceStatus.flexibleMaintenance.brakePadWear);
        }
    }

    return 0;
}

int gl20_VehicleParam_maintenanceStatus_set(gl20_info_t *gbinf, VehicleParam_MaintenanceStatus *des)
{
    VehicleParam_MaintenanceStatus *pobj = des;
	int32_t tmp;

    if (pobj)
    {
		/* mainBatteryStatus */
		if (gl20_mainBatteryStatus_set(gbinf, &pobj->mainBatteryStatus))
		{
		    ERROR( "gl20 VehicleParam mainBatteryStatus set error");
            return -1;
		}
        pobj->has_mainBatteryStatus = 1;
        
		/* tyreTempStatusDriver */
        if (gbinf->mainten.info[GL20_MAINTENANCE_TRTEMSTSD])
        {
            pobj->has_tyreTempStatusDriver = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRTEMSTSD])->ltsp_val;
            pobj->tyreTempStatusDriver = tmp;
        }
        
		/* tyreTempStatusPassenger */
        if (gbinf->mainten.info[GL20_MAINTENANCE_TRTEMSTSP])
        {
            pobj->has_tyreTempStatusPassenger = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRTEMSTSP])->ltsp_val;
            pobj->tyreTempStatusPassenger = tmp;
        }
		
		/* tyreTempStatusDriverRear */
        if (gbinf->mainten.info[GL20_MAINTENANCE_TRTEMSTSDR])
        {
            pobj->has_tyreTempStatusDriverRear = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRTEMSTSDR])->ltsp_val;
            pobj->tyreTempStatusDriverRear = tmp;
        }
			
		/* tyreTempStatusPassengerRear */
        if (gbinf->mainten.info[GL20_MAINTENANCE_TRTEMSTSPR])
        {
            pobj->has_tyreTempStatusPassengerRear = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRTEMSTSPR])->ltsp_val;
            pobj->tyreTempStatusPassengerRear = tmp;
        }
		
		/* tyrePressureStatusDriver */
        if (gbinf->mainten.info[GL20_MAINTENANCE_TRPRESTSD])
        {
            pobj->has_tyrePressureStatusDriver = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRPRESTSD])->ltsp_val;
            pobj->tyrePressureStatusDriver = tmp;
        }
		
		/* tyrePressureStatusPassenger */
        if (gbinf->mainten.info[GL20_MAINTENANCE_TRPRESTSP])
        {
            pobj->has_tyrePressureStatusPassenger= 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRPRESTSP])->ltsp_val;
            pobj->tyrePressureStatusPassenger = tmp;
        }
		
		/* tyrePressureStatusDriverRear */
        if (gbinf->mainten.info[GL20_MAINTENANCE_TRPRESTSDR])
        {
            pobj->has_tyrePressureStatusDriverRear = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRPRESTSDR])->ltsp_val;
            pobj->tyrePressureStatusDriverRear = tmp;
        }	
		/* tyrePressureStatusPassengerRear */
        if (gbinf->mainten.info[GL20_MAINTENANCE_TRPRESTSPR])
        {
            pobj->has_tyrePressureStatusPassengerRear = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRPRESTSPR])->ltsp_val;
            pobj->tyrePressureStatusPassengerRear = tmp;
        }
		
		/* tyrePreWarningDriver */
        if (gbinf->mainten.info[GL20_MAINTENANCE_TRPREWARND])
        {
		    pobj->has_tyrePreWarningDriver = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRPREWARND])->ltsp_val;
		    pobj->tyrePreWarningDriver = gbinf->mainten.tyreprewarnd_tbl[tmp] ? gbinf->mainten.tyreprewarnd_tbl[tmp] : 0;
        }
		
		/* tyrePreWarningPassenger */
        if (gbinf->mainten.info[GL20_MAINTENANCE_TRPREWARNP])
        {
		    pobj->has_tyrePreWarningPassenger = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRPREWARNP])->ltsp_val;
		    pobj->tyrePreWarningPassenger = gbinf->mainten.tyreprewarnp_tbl[tmp] ? gbinf->mainten.tyreprewarnp_tbl[tmp] : 0;
        }
		
		/* tyrePreWarningDriverRear */
        if (gbinf->mainten.info[GL20_MAINTENANCE_TRPREWARNDR])
        {
		    pobj->has_tyrePreWarningDriverRear = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRPREWARNDR])->ltsp_val;
		    pobj->tyrePreWarningDriverRear = gbinf->mainten.tyreprewarndr_tbl[tmp] ? gbinf->mainten.tyreprewarndr_tbl[tmp] : 0;
        }
		
		/* tyrePreWarningPassengerRear */
        if (gbinf->mainten.info[GL20_MAINTENANCE_TRPREWARNPR])
        {
		    pobj->has_tyrePreWarningPassengerRear = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRPREWARNPR])->ltsp_val;
		    pobj->tyrePreWarningPassengerRear = gbinf->mainten.tyreprewarnpr_tbl[tmp] ? gbinf->mainten.tyreprewarnpr_tbl[tmp] : 0;
        }

		/* tyreValueDriver */
        if (gbinf->mainten.info[GL20_MAINTENANCE_TRVALD])
        {
            pobj->has_tyreValueDriver = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRVALD])->ltsp_val*4/10;
            pobj->tyreValueDriver = tmp;
        }
		
		/* tyreValuePassenger */
        if (gbinf->mainten.info[GL20_MAINTENANCE_TRVALP])
        {
            pobj->has_tyreValuePassenger = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRVALP])->ltsp_val*4/10;
            pobj->tyreValuePassenger = tmp;
        }
		
		/* tyreValueDriverRear */
        if (gbinf->mainten.info[GL20_MAINTENANCE_TRVALDR])
        {
            pobj->has_tyreValueDriverRear = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRVALDR])->ltsp_val*4/10;
            pobj->tyreValueDriverRear = tmp;
        }
		
		/* tyreValuePassengerRear */
        if (gbinf->mainten.info[GL20_MAINTENANCE_TRVALPR])
        {
            pobj->has_tyreValuePassengerRear = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRVALPR])->ltsp_val*4/10;
            pobj->tyreValuePassengerRear = tmp;
        }
		
		/* engineHrsToService */
        if (gbinf->mainten.info[GL20_MAINTENANCE_TIMETOMAINT])
        {
            pobj->has_engineHrsToService = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TIMETOMAINT])->ltsp_val;
            pobj->engineHrsToService = tmp;
        }
		
		/* distanceToService */
        if (gbinf->mainten.info[GL20_MAINTENANCE_DISTOSERV])
        {
            pobj->has_distanceToService = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_DISTOSERV])->ltsp_val;
            pobj->distanceToService =  tmp;  //单位1KM
        }
		
		/* daystoservice */
        if (gbinf->mainten.info[GL20_MAINTENANCE_DAYTOSERVICE])
        {
            pobj->has_daysToService = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_DAYTOSERVICE])->ltsp_val;
            pobj->daysToService = tmp;
        }
		
		/* serviceWarningStatus */
        if (gbinf->mainten.info[GL20_MAINTENANCE_SERVWARNSTS])
        {
            pobj->has_serviceWarningStatus = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_SERVWARNSTS])->ltsp_val;
            pobj->serviceWarningStatus = tmp;
        }
		
		/* serviceWarningTrigger */
        if (gbinf->mainten.info[GL20_MAINTENANCE_SERVWARNTRI])
        {
            pobj->has_serviceWarningTrigger = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_SERVWARNTRI])->ltsp_val;
            pobj->serviceWarningTrigger = tmp;
        }
		
		/* odo  总里程数，精度0.1KM*/
        if (gbinf->mainten.info[GL20_MAINTENANCE_ODO])
        {
            pobj->has_odometer = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_ODO])->ltsp_val *10;
            pobj->odometer = tmp;
        }

		/* brakefluidlevelstatus */
        if (gbinf->mainten.info[GL20_MAINTENANCE_BRKFLSTS])
        {
            pobj->has_brakeFluidLevelStatus = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_BRKFLSTS])->ltsp_val;
            pobj->brakeFluidLevelStatus = tmp;
        }
        
		/* washerfluidlevelstatus */
        if (gbinf->mainten.info[GL20_MAINTENANCE_WSFLSTS])
        {
            pobj->has_washerFluidLevelStatus = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_WSFLSTS])->ltsp_val;
            pobj->washerFluidLevelStatus = tmp;
        }

        /*batteryVolt 单位 MV*/
        if(gbinf->mcustat.info[MCU_STAT_WORK_VOL])
        {
            pobj->has_batteryVolt = 1;
            tmp = dbc_getsig(gbinf->mcustat.info[MCU_STAT_WORK_VOL])->ltsp_val;
            pobj->batteryVolt = tmp;
        }

        /* flexibleMaintenance */
		if (gl20_flexibleMaintenance_set(gbinf, &pobj->flexibleMaintenance))
		{
		    ERROR( "gl20 VehicleParam flexibleMaintenance set error");
            return -1;
		}
        pobj->has_flexibleMaintenance = 1;

        /*extenderRemainTime*/
        if(gbinf->mainten.info[GL20_MAINTENANCE_EXTENDERREMAINTYME])
        {
            pobj->has_extenderRemainTime = 1;
            tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_EXTENDERREMAINTYME])->ltsp_val;
            pobj->extenderRemainTime = tmp;
        }
    }

	return 0;
	
}

int gl20_VehicleParam_runningStatus_set(gl20_info_t *gbinf, VehicleParam_RunningStatus *des)
{
    VehicleParam_RunningStatus *pobj = des;
	int32_t tmp;
	#if TRAVEL_DATA_EN
	gl20_travel_data_st *gl20_minute_ptr = get_gl20_minute_trip_data_info();
	#endif
	if (pobj)
	{
        /* engineOilPressureWarning 0.1ml */
		if (gbinf->running.info[GL20_RUNNING_ENGOILLEV])
		{
		    pobj->has_engineOilLevelStatus = 1;
		    tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_ENGOILLEV])->ltsp_val * 10;
		    pobj->engineOilLevelStatus = tmp;
		}
        /* engineOilTemperature 0.1度 */
        if (gbinf->running.info[GL20_RUNNING_ENGOILTEMP])
        {
            pobj->has_engineOilTemperature = 1;
            tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_ENGOILTEMP])->ltsp_val * 10;
            pobj->engineOilTemperature = tmp;
        }
        /* engineOilPressureWarning */
        if (gbinf->running.info[GL20_RUNNING_ENGOILPREWARN])
        {
            pobj->has_engineOilPressureWarning = 1;
            tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_ENGOILPREWARN])->ltsp_val;
            pobj->engineOilPressureWarning = tmp;
        }
        /* engineCoolantTemperature */
        if (gbinf->running.info[GL20_RUNNING_ENGCOOLTEMPER])
        {
            pobj->has_engineCoolantTemperature = 1;
            tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_ENGCOOLTEMPER])->ltsp_val * 10;
            pobj->engineCoolantTemperature = tmp;
        }
        /* enginecoolanttemperaturevalidity */
        if (gbinf->running.info[GL20_RUNNING_ENGCOOLTEMPVL])
        {
            pobj->has_engineCoolantTemperatureValidity = 1;
            tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_ENGCOOLTEMPVL])->ltsp_val;
            pobj->engineCoolantTemperatureValidity = tmp;
        }
        /* enginecoolantlevelstatus */
        if (gbinf->running.info[GL20_RUNNING_ENGCOOLLEVSTS])
        {
            pobj->has_engineCoolantLevelStatus = 1;
            tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_ENGCOOLLEVSTS])->ltsp_val;
            pobj->engineCoolantLevelStatus = tmp;
        }

		/* fuelLevel */
		if (gbinf->running.info[GL20_RUNNING_FUELLEV])
		{
		    pobj->has_fuelLevel = 1;
		    tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_FUELLEV])->ltsp_val * 10;
		    pobj->fuelLevel = tmp;
		}

		/* fuellevelstatus */
		if (gbinf->running.info[GL20_RUNNING_FUELLEVSTS])
		{
		    pobj->has_fuelLevelStatus = 1;
		    tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_FUELLEVSTS])->ltsp_val;
		    pobj->fuelLevelStatus = tmp;
		}

		/* aveFuelConsumption */
		if (gbinf->running.info[GL20_RUNNING_AVEFUEL])
		{
		    pobj->has_aveFuelConsumption = 1;
		    tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_AVEFUEL])->ltsp_val * 10;
		    pobj->aveFuelConsumption = tmp;
		}

		/* avefuelconsumptioninlatestdrivingcycle */
		if (gbinf->running.info[GL20_RUNNING_AVEFUELDC])
		{
		    pobj->has_aveFuelConsumptionInLatestDrivingCycle = 1;
		    tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_AVEFUELDC])->ltsp_val * 10;
		    pobj->aveFuelConsumptionInLatestDrivingCycle = tmp;
		}
        
		/* avgSpeed */
        if (gbinf->running.info[GL20_RUNNING_AVGSPEED])
        {
            pobj->has_avgSpeed = 1;
            tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_AVGSPEED])->ltsp_val * 100;
    		pobj->avgSpeed = tmp;
        }
		
		/* tripMeter1 */
        if (gbinf->running.info[GL20_RUNNING_TRIPMETER1])
        {
            pobj->has_tripMeter1 = 1;
            tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_TRIPMETER1])->ltsp_val * 10;
    		pobj->tripMeter1 = tmp;
        }
		
		/* tripMeter2 */
        if (gbinf->running.info[GL20_RUNNING_TRIPMETER2])
        {
            pobj->has_tripMeter2 = 1;
            tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_TRIPMETER2])->ltsp_val * 10;
    		pobj->tripMeter2 = tmp;
        }
		
		/* fuelPercentage */
		if (gbinf->running.info[GL20_RUNNING_FUELPERCENT])
		{
		    pobj->has_fuelPercentage = 1;
		    tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_FUELPERCENT])->ltsp_val;
		    pobj->fuelPercentage = tmp;
		}

        /* gasLevel */
        if (gbinf->running.info[GL20_RUNNING_RESIDUALGAS])
        {
            pobj->has_gasLevel = 1;
            tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_RESIDUALGAS])->ltsp_val;
            pobj->gasLevel = tmp;
        }

        /* gasLevel2 */
        if (gbinf->running.info[GL20_RUNNING_RESIDUALGAS2])
        {
            pobj->has_gasLevel2 = 1;
            tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_RESIDUALGAS2])->ltsp_val;
            pobj->gasLevel2 = tmp;
        }

        /* tankFillingCapacity */
        if (gbinf->running.info[GL20_RUNNING_TANKFILLCAPACITY])
        {
            pobj->has_tankFillingCapacity = 1;
            tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_TANKFILLCAPACITY])->ltsp_val;
            pobj->tankFillingCapacity = tmp;
        }

        /* engin_oilpressure */
        if (gbinf->running.info[GL20_RUNNING_ENGIN_OILPRESSURE])
        {
            pobj->has_engineOilPressureValue = 1;
            tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_ENGIN_OILPRESSURE])->ltsp_val;
            pobj->engineOilPressureValue = tmp;
        }

        /* emsTotalFuelGas */
        if (gbinf->running.info[GL20_RUNNING_EMSTOTALFUELGAS])
        {
            pobj->has_emsTotalFuelGas = 1;
            tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_EMSTOTALFUELGAS])->ltsp_val;
            pobj->emsTotalFuelGas = tmp;
        }

        /* fuelLevel2 */
        if (gbinf->running.info[GL20_RUNNING_FUELLEV2])
        {
            pobj->has_fuelLevel2 = 1;
            tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_FUELLEV2])->ltsp_val*10;
            pobj->fuelLevel2 = tmp;
        }

        /* fuelPercentage2 */
        if (gbinf->running.info[GL20_RUNNING_FUELPERCENT2])
        {
            pobj->has_fuelPercentage2 = 1;
            tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_FUELPERCENT2])->ltsp_val;
            pobj->fuelPercentage2 = tmp;
        }

		#if TRAVEL_DATA_EN
		/* idlingTime*/
		if(gl20_minute_ptr)
        {
            pobj->has_idlingTime = 1;
            tmp = gl20_minute_ptr->idlingTime_report *10;
			DEBUG("idlingTime tmp = %d",tmp);
            pobj->idlingTime = tmp;
        }
        #endif
        /*suspensionInfo*/
        pobj->suspensionInfo_count = 0;
        for (int j = 0; j < GL20_MAX_SUSPENSION_INFO; j++)
        {
            if (gbinf->running.info[GL20_RUNNING_SUSPENSION + (j << 1)])
            {
                if ((pobj->suspensionInfo = (VehicleParam_SuspensionInfo*)realloc(pobj->suspensionInfo, (pobj->suspensionInfo_count + 1) * sizeof(VehicleParam_SuspensionInfo))) == NULL)
                {
                    ERROR( "gl20 calloc VehicleParam_SuspensionInfo is failed");
                    return -1;
                }
                // int i = pobj->suspensionInfo_count;
                // pobj->suspensionInfo[i].has_locationId = 1;
                pobj->suspensionInfo[j].locationId = j + 1;
                if (gbinf->running.info[GL20_RUNNING_SUSPENSION +  (j << 1)])
                {
                    pobj->suspensionInfo[j].has_height = 1;
                    tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_SUSPENSION +  (j << 1)])->curr_val * 10 + 800;
                    pobj->suspensionInfo[j].height = tmp;
                }

                if(gbinf->running.info[GL20_RUNNING_SUSPENSION +  (j << 1)] + 1)
                {
                    pobj->suspensionInfo[j].has_carriesWeight = 1;
                    tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_SUSPENSION +  (j << 1) + 1])->curr_val;
                    pobj->suspensionInfo[j].carriesWeight = tmp;
                }
                pobj->suspensionInfo_count++;
            }
        }
    }

	return 0;
}

int gl20_pb_release_suspensionInfo_ptr(VehicleParam_RunningStatus *des)
{
     VehicleParam_RunningStatus *pobj = des;
    
    if(pobj)
    {
        // for (int j = 0; j < pobj->suspensionInfo_count; j++)
        // {
        //     if(des->suspensionInfo[i])free(des->suspensionInfo[i]);
        // }
        if(pobj->suspensionInfo)free(pobj->suspensionInfo );
    }

    return 0;
}
int gl20_VehicleParam_climateStatus_set(gl20_info_t* gbinf, VehicleParam_ClimateStatus* des)
{
	VehicleParam_ClimateStatus *pobj = des;
	uint32_t tmp;
	
	if (pobj)
	{
        /* winstatusdriver */
        if (gbinf->climat.info[GL20_CLIMATE_WINSTSDRIV])
        {
            pobj->has_winStatusDriver = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINSTSDRIV])->ltsp_val;
            pobj->winStatusDriver = tmp;
        }

        /* winstatusdrivervalidity */
        if (gbinf->climat.info[GL20_CLIMATE_WINSTSDVALI])
        {
            pobj->has_winStatusDriverValidity = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINSTSDVALI])->ltsp_val;
            pobj->winStatusDriverValidity = tmp;
        }
		
        /* winstatuspassenger */
        if (gbinf->climat.info[GL20_CLIMATE_WINSTSPASS])
        {
            pobj->has_winStatusPassenger = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINSTSPASS])->ltsp_val;
            pobj->winStatusPassenger = tmp;
        }
		
        /* winstatuspassengervalidity */
        if (gbinf->climat.info[GL20_CLIMATE_WINSTSPVALI])
        {
            pobj->has_winStatusPassengerValidity = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINSTSPVALI])->ltsp_val;
            pobj->winStatusPassengerValidity = tmp;
        }

        /* winstatusdriverrear */
        if (gbinf->climat.info[GL20_CLIMATE_WINSTSDRIVR])
        {
            pobj->has_winStatusDriverRear = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINSTSDRIVR])->ltsp_val;
            pobj->winStatusDriverRear = tmp;
        }

        /* winstatusdriverrearvalidity */
        if (gbinf->climat.info[GL20_CLIMATE_WINSTSDRVALI])
        {
            pobj->has_winStatusDriverRearValidity = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINSTSDRVALI])->ltsp_val;
            pobj->winStatusDriverRearValidity = tmp;
        }
		
        /* winstatusdriverrear */
        if (gbinf->climat.info[GL20_CLIMATE_WINSTSPASSR])
        {
            pobj->has_winStatusPassengerRear = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINSTSPASSR])->ltsp_val;
            pobj->winStatusPassengerRear = tmp;
        }
		
        /* winstatuspassengerrearvalidity */
        if (gbinf->climat.info[GL20_CLIMATE_WINSTSPRVALI])
        {
            pobj->has_winStatusPassengerRearValidity = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINSTSPRVALI])->ltsp_val;
            pobj->winStatusPassengerRearValidity = tmp;
        }
		
        /* sunroofopenstatus */
        if (gbinf->climat.info[GL20_CLIMATE_SUNROOFOPENSTS])
        {
            pobj->has_sunroofOpenStatus = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_SUNROOFOPENSTS])->ltsp_val;
            pobj->sunroofOpenStatus = tmp;
        }
		
        /* sunroofopenstatusvalidity */
        if (gbinf->climat.info[GL20_CLIMATE_SUNROOFOPENVALI])
        {
            pobj->has_sunroofOpenStatusValidity = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_SUNROOFOPENVALI])->ltsp_val;
            pobj->sunroofOpenStatusValidity = tmp;
        }
		
        /* ventilatestatus */
        if (gbinf->climat.info[GL20_CLIMATE_VENTSTS])
        {
            pobj->has_ventilateStatus = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_VENTSTS])->ltsp_val;
            pobj->ventilateStatus = tmp;
        }
		
        /* winposdriver */
        if (gbinf->climat.info[GL20_CLIMATE_WINPOSD])
        {
            pobj->has_winPosDriver = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINPOSD])->ltsp_val;
            pobj->winPosDriver = tmp;
        }
		
        /* winpospassenger */
        if (gbinf->climat.info[GL20_CLIMATE_WINPOSP])
        {
            pobj->has_winPosPassenger = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINPOSP])->ltsp_val;
            pobj->winPosPassenger = tmp;
        }
		
        /* winposdriverrear */
        if (gbinf->climat.info[GL20_CLIMATE_WINPOSDR])
        {
            pobj->has_winPosDriverRear = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINPOSDR])->ltsp_val;
            pobj->winPosDriverRear = tmp;
        }
		
        /* winpospassengerrear */
        if (gbinf->climat.info[GL20_CLIMATE_WINPOSPR])
        {
            pobj->has_winPosPassengerRear = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINPOSPR])->ltsp_val;
            pobj->winPosPassengerRear = tmp;
        }
		
        /* interiortemp */
        if (gbinf->climat.info[GL20_CLIMATE_INTTEMP])
        {
            pobj->has_interiorTemp = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_INTTEMP])->ltsp_val * 2 + 40 * 2;
            pobj->interiorTemp = tmp;
        }
		
        /* exteriortemp */
        if (gbinf->climat.info[GL20_CLIMATE_EXTTEMP])
        {
            pobj->has_exteriorTemp = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_EXTTEMP])->ltsp_val * 2 + 40 * 2;
            pobj->exteriorTemp = tmp;
        }
		
        /* exteriortempvalidity */
        if (gbinf->climat.info[GL20_CLIMATE_EXTTEMPVALI])
        {
            pobj->has_exteriorTempValidity = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_EXTTEMPVALI])->ltsp_val;
            pobj->exteriorTempValidity = tmp;
        }
		
        /* preclimateactive */
        if (gbinf->climat.info[GL20_CLIMATE_PRECLIMATEACTIVE])
        {
            pobj->has_preClimateActive = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_PRECLIMATEACTIVE])->ltsp_val;
            pobj->preClimateActive = tmp;
        }

        /* aircleansts */
        if (gbinf->climat.info[GL20_CLIMATE_AIRCLEANSTS])   /*TSP 协议 0：开启 1：关闭*/
        {
            pobj->has_airCleanSts = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_AIRCLEANSTS])->ltsp_val;
		    pobj->airCleanSts = gbinf->climat.aircleansts_tbl[tmp];
        }

        /* winclosereminder */
        if (gbinf->climat.info[GL20_CLIMATE_WINCLOSEREMINDER])
        {
            pobj->has_winCloseReminder = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINCLOSEREMINDER])->ltsp_val;
            pobj->winCloseReminder = tmp;
        }

        /* drvheatsts */
        if (gbinf->climat.info[GL20_CLIMATE_DRVHEATSTS])
        {
            pobj->has_drvHeatSts = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_DRVHEATSTS])->ltsp_val;
            pobj->drvHeatSts = tmp;
        }

        /* passheatingsts */
        if (gbinf->climat.info[GL20_CLIMATE_PASSHEATINGSTS])
        {
            pobj->has_passHeatingSts = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_PASSHEATINGSTS])->ltsp_val;
            pobj->passHeatingSts = tmp;
        }

        /* rlheatingsts */
        if (gbinf->climat.info[GL20_CLIMATE_RLHEATINGSTS])
        {
            pobj->has_rlHeatingSts = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_RLHEATINGSTS])->ltsp_val;
            pobj->rlHeatingSts = tmp;
        }

        /* rrheatingsts */
        if (gbinf->climat.info[GL20_CLIMATE_RRHEATINGSTS])
        {
            pobj->has_rrHeatingSts = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_RRHEATINGSTS])->ltsp_val;
            pobj->rrHeatingSts = tmp;
        }

        /* drvventsts */
        if (gbinf->climat.info[GL20_CLIMATE_DRVVENTSTS])
        {
            pobj->has_drvVentSts = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_DRVVENTSTS])->ltsp_val;
            pobj->drvVentSts =  gbinf->climat.drvventsts_tbl[tmp];
        }

        /* passventsts */
        if (gbinf->climat.info[GL20_CLIMATE_PASSVENTSTS])
        {
            pobj->has_passVentSts = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_PASSVENTSTS])->ltsp_val;
            pobj->passVentSts =  gbinf->climat.drvventsts_tbl[tmp];
        }

        /* rrventsts */
        if (gbinf->climat.info[GL20_CLIMATE_RRVENTSTS])
        {
            pobj->has_rrVentSts = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_RRVENTSTS])->ltsp_val;
            pobj->rrVentSts =  gbinf->climat.drvventsts_tbl[tmp];
        }

        /* rlventsts */
        if (gbinf->climat.info[GL20_CLIMATE_RLVENTSTS])
        {
            pobj->has_rlVentSts = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_RLVENTSTS])->ltsp_val;
            pobj->rlVentSts =  gbinf->climat.drvventsts_tbl[tmp];
        }

        /* airQualityMonSts */
        if (gbinf->climat.info[GL20_CLIMATE_AIRQUALITYST])
        {
            pobj->has_airQualityMonSts = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_AIRQUALITYST])->ltsp_val;
            pobj->airQualityMonSts = tmp;
        }

        /* co2ConcentrationSts */
        if (gbinf->climat.info[GL20_CLIMATE_CO2CONCENTST])
        {
            pobj->has_co2ConcentrationSts = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_CO2CONCENTST])->ltsp_val;
            pobj->co2ConcentrationSts = tmp;
        }

        /* defrostStatus */
        if (gbinf->climat.info[GL20_CLIMATE_DEFROSTS])
        {
            pobj->has_defrostStatus = 1;
            tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_DEFROSTS])->ltsp_val;
            pobj->defrostStatus = gbinf->climat.defroststs_tbl[tmp];
        }

        /* proximityUnlock */
        {
            pobj->has_proximityUnlock = 1;
            tmp = gl20_get_digitalkey_proxUnlock(); 
            pobj->proximityUnlock = tmp;
        }

        /* leftLock */
        {
            pobj->has_leftLock = 1;
            tmp = gl20_get_digitalkey_leftlock(); 
            pobj->leftLock = tmp;
        }

	}

	return 0;
}

int gl20_VehicleParam_drivingBehaviourStatus_set(gl20_info_t *gbinf, VehicleParam_DrivingBehaviourStatus *des)
{
    VehicleParam_DrivingBehaviourStatus *pobj = des;
	int32_t tmp;

	if (pobj)
	{
		/* brakePedalDepressed */
        /* 0x0:Brake pedal is not being pressed 0x1:Brake pedal is being pressed
           0x2:Error  0x3:Not available */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_IFBRAKEPED])
        {
            pobj->has_brakePedalDepressed = 1;

            if(dbc_getsigmax(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_IFBRAKEPED]) < 100)
            {
                tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_IFBRAKEPED])->ltsp_val;
                pobj->brakePedalDepressed = tmp;
            }
            else 
            { 
                tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_IFBRAKEPED])->ltsp_val;
                pobj->brakePedalDepressed = tmp > 0 ? 1 : 0; 
            }
        }
		
		/* brakePedalDepressedValidity */
		if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_BRAKEPEDV])
		{
		    pobj->has_brakePedalDepressedValidity = 1;
		    tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_BRAKEPEDV])->ltsp_val;
		    pobj->brakePedalDepressedValidity = gbinf->drvbehaviour.BrakeValidity_tbl[tmp];;
		}
		
		/* engineSpeed */
		if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGSPEED])
		{
		    pobj->has_engineSpeed = 1;
		    tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGSPEED])->ltsp_val * 4;//0.25
		    pobj->engineSpeed = tmp;
		}

		/* engineSpeedValidity */
		if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGSPEEDV])
		{
		    pobj->has_engineSpeedValidity = 1;
		    tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGSPEEDV])->ltsp_val;
		    pobj->engineSpeedValidity = tmp;
		}
		
		/* cruisecontrolstatus */
		if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_CCSTS])
		{
		    pobj->has_cruiseControlStatus = 1;
		    tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_CCSTS])->ltsp_val;
		    pobj->cruiseControlStatus =  gbinf->drvbehaviour.ccsts_tbl[tmp];
		}

       /* transmissionGearPosition */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_GEARPOS])
        {
            int32_t temp;
            uint8_t gear = 1; //p挡
            pobj->has_transmissionGearPosition = 1;
            temp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_GEARPOS])->ltsp_val;
            //INFOR("transmissionGearPosition %d",gbinf->drvbehaviour.gearpos_tbl_use_flag);
            if(!gbinf->drvbehaviour.gearpos_tbl_use_flag)
            {           
                if (temp > 0)
                {
                    gear = 0x04;    //前进挡
                }
                else if(temp < 0) 
                {
                    gear = 0x02;  //倒挡
                }
                else 
                {
                    gear = 0x03;  //空挡
                }
                //DEBUG("gl20 GearPosition temp = %d, gear = %d",temp, gear);
                pobj->transmissionGearPosition = gear;
            }
            else
            {
                pobj->transmissionGearPosition = gbinf->drvbehaviour.gearpos_tbl[temp];
            }


    	}


		/* accStatus */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ACCST])
        {
            pobj->has_accStatus = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ACCST])->ltsp_val;
            pobj->accStatus = tmp;
        }

        /* engineTotalFuelUsed 单位 0.01L */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])
        {
            pobj->has_engineTotalFuelUsed = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])->ltsp_val *100 ;
            pobj->engineTotalFuelUsed = tmp;
        }

        /* acceleratorPedalOpening */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_PEDALOPENING])
        {
            float data;
            pobj->has_acceleratorPedalOpening = 1;
            data = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_PEDALOPENING])->ltsp_val;
            pobj->acceleratorPedalOpening = data;
        }

        /* brakePedalPosition */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_BREAKPEDAL])
        {
            pobj->has_brakePedalPosition = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_BREAKPEDAL])->ltsp_val;
            pobj->brakePedalPosition = tmp;
        }

        /* clutchStatus */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_CLUTCHST])
        {
            pobj->has_clutchStatus = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_CLUTCHST])->ltsp_val;
            pobj->clutchStatus = tmp;
        }

        /* steeringWheelAngle */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_WHEELANGLE])
        {
            pobj->has_steeringWheelAngle = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_WHEELANGLE])->ltsp_val;
            pobj->steeringWheelAngle = tmp;
        }

        /* ureaConsumption */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_CONSUMPTION])
        {
            pobj->has_ureaConsumption = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_CONSUMPTION])->ltsp_val;
            pobj->ureaConsumption = tmp;
        }

        /* actualEngPerTrq */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGPERTRQ])
        {
            pobj->has_actualEngPerTrq = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGPERTRQ])->ltsp_val + 125;
            pobj->actualEngPerTrq = tmp;
        }

        /* nominalFrictionPercentTrq */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FRICTIONTRQ])
        {
            pobj->has_nominalFrictionPercentTrq = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FRICTIONTRQ])->ltsp_val + 125;
            pobj->nominalFrictionPercentTrq = tmp;
        }

        /* ACCMode */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ACCMODE])
        {
            pobj->has_ACCMode = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ACCMODE])->ltsp_val;
            pobj->ACCMode = tmp;
        }

        /* avgMethanolConsumption */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_METHANOLCON])
        {
            pobj->has_avgMethanolConsumption = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_METHANOLCON])->ltsp_val * 10;
            pobj->avgMethanolConsumption = tmp;
        }

        /* engineFuelConsumptionRate */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGINEFUELCON])
        {
            pobj->has_engineFuelConsumptionRate = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGINEFUELCON])->ltsp_val * 20;
            pobj->engineFuelConsumptionRate = tmp;
        }

        /* engineInstantaneousFuelEconomy */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGINEFUELECON])
        {
            pobj->has_engineInstantaneousFuelEconomy = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGINEFUELECON])->ltsp_val * 20;
            pobj->engineInstantaneousFuelEconomy = tmp;
        }

        /* wiperStatus */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_WIPERSTATUS])
        {
            pobj->has_wiperStatus = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_WIPERSTATUS])->ltsp_val;
            pobj->wiperStatus = tmp;
        }

        /* lowBeamStatus */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_LOWBEAMSTATUS])
        {
            pobj->has_lowBeamStatus = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_LOWBEAMSTATUS])->ltsp_val;
            pobj->lowBeamStatus = tmp;
        }

        /* highBeamStatus */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_HIGHBEAMSTATUS])
        {
            pobj->has_highBeamStatus = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_HIGHBEAMSTATUS])->ltsp_val;
            pobj->highBeamStatus = tmp;
        }

        /* rangeExtenderSts */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_RANGEEXTENDERSTS])
        {
            pobj->has_rangeExtenderSts = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_RANGEEXTENDERSTS])->ltsp_val;
            pobj->rangeExtenderSts = tmp;
        }

        /* instrumentScreenSts */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_INSTRUMENTSCREENSTS])
        {
            pobj->has_instrumentScreenSts = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_INSTRUMENTSCREENSTS])->ltsp_val;
            pobj->instrumentScreenSts = tmp;
        }

        /* instrumentScreenSts */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_INSTRUMENTSCREENSTS])
        {
            pobj->has_instrumentScreenSts = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_INSTRUMENTSCREENSTS])->ltsp_val;
            pobj->instrumentScreenSts = tmp;
        }
		
		/* engineTotalMethanolUsed */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])
        {
            pobj->has_engineTotalMethanolUsed = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])->ltsp_val * 10;
            pobj->engineTotalMethanolUsed = tmp;
        }
        
        /* engineTotalHours */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGINETOTALHOURS])
        {
            pobj->has_engineTotalHours = 1;
            int64_t int64_tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGINETOTALHOURS])->ltsp_val * 36000;
            pobj->engineTotalHours = int64_tmp;
        }

        /* cruiseControlSwitchStatus */
        if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_CRUISECONTROLSWITCHSTATUS])
        {
            pobj->has_cruiseControlSwitchStatus = 1;
            tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_CRUISECONTROLSWITCHSTATUS])->ltsp_val;
            pobj->cruiseControlSwitchStatus = tmp;
        }
		
        /* alarmInfo */
        // pobj->alarmInfo_count = 0;
        // gl20_DrivingBehaviourStatus_alarmInfo_set(gbinf,pobj);
		/* minute trip */
		#if TRAVEL_DATA_EN
		gl20_DrivingBehaviourStatus_minute_travelinfo_set(gbinf,pobj);
		#endif
    }

	return 0;
}
int gl20_pb_release_AdditionalVehicleStatus_electricVehicleStatus(VehicleParam *vehiclepobj)
{
    if(vehiclepobj != NULL)
    {
        if(vehiclepobj->additionalVehicleStatus.electricVehicleStatus.mcuInfo)
            free(vehiclepobj->additionalVehicleStatus.electricVehicleStatus.mcuInfo);
        
    }

    return 0;
}

int gl20_VehicleParam_electricVehicleStatus_set(gl20_info_t *gbinf, VehicleParam_ElectricVehicleStatus *des)
{
    gl20_t *gl20 = gl20_get_gl20();
    VehicleParam_ElectricVehicleStatus *pobj = des;
	int32_t tmp;
    unsigned index = 0;
	if (pobj)
	{
		/* isCharging */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_IFCHARGE])
		{
		    pobj->has_isCharging = 1;
		    tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_IFCHARGE])->ltsp_val;
		    pobj->isCharging = gbinf->elevehicle.ifcharg_tbl[tmp] ? gbinf->elevehicle.ifcharg_tbl[tmp] : 0;
		}

		/* isPluggedIn */
        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN] || gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_1]\
        ||gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_2] )
        {
            pobj->has_isPluggedIn = 1;
            if(dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN])->curr_val == 1){
                tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN])->curr_val;
            }else if(dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_1])->curr_val == 1){
                tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_1])->curr_val;
            }else if(dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_2])->curr_val == 1){
                tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_2])->curr_val;
            }else if(dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_1])->curr_val == 2){
                tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_1])->curr_val;
            }
            else{
                tmp = 0;
            }    
            pobj->isPluggedIn = tmp;
        }
		
		/* chargeLightStatus */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGELIGHT])
		{
		    pobj->has_chargeLightStatus = 1;
		    tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGELIGHT])->ltsp_val;
		    pobj->chargeLightStatus = gbinf->elevehicle.chargelight_tbl[tmp] ? gbinf->elevehicle.chargelight_tbl[tmp] : 0;
		}
        
		/* realstateofcharge */
        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_SOC1])
        {
            pobj->has_realStateOfCharge = 1;
            tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_SOC1])->ltsp_val * 10;
            pobj->realStateOfCharge = tmp;
        }
		/* averageStateOfCharge */
        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_AVESOC])
        {
            pobj->has_averageStateOfCharge = 1;
            if(dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_AVESOC])->message->time64)
            {
                gl20->state.value_soc = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_AVESOC])->ltsp_val *10;
            } 
            pobj->averageStateOfCharge = gl20->state.value_soc;
        }
		
		/* stateOfHealth */
        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_SOH])
        {
            pobj->has_stateOfHealth = 1;
            if(dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_SOH])->message->time64)
            {
                gl20->state.value_soh = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_SOH])->ltsp_val ;
            } 
            pobj->stateOfHealth = gl20->state.value_soh;
        }
		
		/* realstateofhealth */
        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_REALSOH])
        {
            pobj->has_realStateOfHealth = 1;
            tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_REALSOH])->ltsp_val;
            pobj->realStateOfHealth = tmp;
        }
		
		/* chargeLevel */
        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGELEV])
        {
            pobj->has_chargeLevel = 1;
            if(dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGELEV])->message->time64)
            {
                gl20->state.battery_level = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGELEV])->ltsp_val *10;
            } 
            pobj->chargeLevel = gl20->state.battery_level;
        }
		
		
		/* timeToFullyCharged 单位秒*/
        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_TIMTOFULLCHARGE])
        {
            pobj->has_timeToFullyCharged = 1;
            tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_TIMTOFULLCHARGE])->ltsp_val;
            pobj->timeToFullyCharged = tmp * 60;
        }
		
		/* statusOfChargerConnection */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_SOCCONNECT])
		{
		    pobj->has_statusOfChargerConnection = 1;
		    tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_SOCCONNECT])->ltsp_val;
		    pobj->statusOfChargerConnection = gbinf->elevehicle.socconect_tbl[tmp] ? gbinf->elevehicle.socconect_tbl[tmp] : 0;
		}

		/* chargergunState */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGERGUNST])
		{
		    pobj->has_chargerState = 1;
		    tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGERGUNST])->ltsp_val;
		    pobj->chargerState = 3;
  
		}
        
		/* distanceToEmptyOnBatteryOnly */
        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_DISTTOEMPTYBAT])
        {
            pobj->has_distanceToEmptyOnBatteryOnly = 1;
            if(dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_DISTTOEMPTYBAT])->message->time64)
            {
                gl20->state.dte_battery = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_DISTTOEMPTYBAT])->ltsp_val ;
            } 
            pobj->distanceToEmptyOnBatteryOnly = gl20->state.dte_battery;

        }
		/* ems48vsoc */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_EMS48VSOC])
		{
		    pobj->has_ems48VSOC = 1;
		    tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_EMS48VSOC])->ltsp_val;
		    pobj->ems48VSOC = tmp;
		}
		/* emsHVRBSError */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSHVRBSERR])
		{
		    pobj->has_emsHVRBSError = 1;
		    tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSHVRBSERR])->ltsp_val;
		    pobj->emsHVRBSError = gbinf->elevehicle.emshvrbserr_tbl[tmp] ? gbinf->elevehicle.emshvrbserr_tbl[tmp] : 0;
		}

		/* emsRBSModeDisplay */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSRBSMODEL])
		{
		    pobj->has_emsRBSModeDisplay = 1;
		    tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSRBSMODEL])->ltsp_val;
		    pobj->emsRBSModeDisplay = gbinf->elevehicle.rbsmode_tbl[tmp] ? gbinf->elevehicle.rbsmode_tbl[tmp] : 0;
		}

		/* emsOVPActive */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSOVPACTIVE])
		{
		    pobj->has_emsOVPActive = 1;
		    tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSOVPACTIVE])->ltsp_val;
		    pobj->emsOVPActive = gbinf->elevehicle.emsovpactive_tbl[tmp] ? gbinf->elevehicle.emsovpactive_tbl[tmp] : 0;
		}

		/* ems48vPackTemp1 */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSPACKTEMP1])
		{
		    pobj->has_ems48vPackTemp1 = 1;
		    tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSPACKTEMP1])->ltsp_val;
		    pobj->ems48vPackTemp1 = tmp *10 ;
		}
        
		/* ems48vPackTemp2 */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSPACKTEMP2])
		{
		    pobj->has_ems48vPackTemp2 = 1;
		    tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSPACKTEMP2])->ltsp_val;
		    pobj->ems48vPackTemp2 = tmp *10;
		}

		/* chargeHvSts */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGEHVSTS])
		{
		    pobj->has_chargeHvSts = 1;
		    tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGEHVSTS])->ltsp_val;
		    pobj->chargeHvSts = gbinf->elevehicle.chargehvsts_tbl[tmp] ? gbinf->elevehicle.chargehvsts_tbl[tmp] : 0xff;
		}

		/* ptReady */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_PTREADY])
		{
		    pobj->has_ptReady = 1;
		    tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PTREADY])->ltsp_val;
		    pobj->ptReady = gbinf->elevehicle.ptready_tbl[tmp] ? gbinf->elevehicle.ptready_tbl[tmp] : 0x0;
            //DEBUG("gl20 VehicleParam tmp = %d, ptReady = %d",tmp, pobj->ptReady);
		}
		
		/* averPowerConsumption */
        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_AVERPOWERCONSUMPT])
        {
            pobj->has_averPowerConsumption = 1;
            tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_AVERPOWERCONSUMPT])->ltsp_val * 10 + 999;
            pobj->averPowerConsumption = tmp;
        }
		
		/* bookChargeSts */
		//if (gbinf->elevehicle.info[GL20_ELEVEHICLE_BOOKCHARGESTS])
		{
		    pobj->has_bookChargeSts = 1;
		    //tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_BOOKCHARGESTS])->curr_val;
		    pobj->bookChargeSts = get_scheduleChrSt();
		}
        
		/* bookChargeStartTime */
		if (get_scheduleChrtime())
		{
		    pobj->has_bookChargeStartTime = 1;
		    pobj->bookChargeStartTime = get_scheduleChrtime();
		}

		/* bookChargeEndTime */
		//if (get_scheduleChrtime())
		{
		//    pobj->has_bookChargeStartTime = 1;
		//    pobj->bookChargeStartTime = get_scheduleChrtime();
		}

		get_config_veh_func_info(VEH_FUNC_INFO_INDEX,&index,sizeof(index));
        if((index == FUNC_VEHTYPE_N72_EV_H)|| (index == FUNC_VEHTYPE_N72_EV_HUILIAN)\
        ||(index == FUNC_VEHTYPE_N72_EV_HAIWAI)|| (index == FUNC_VEHTYPE_VR21_METH_EXTEN)){
            /* chargeType */
            pobj->has_chargeType = 1;
            //GL20_ELEVEHICLE_CHARGETYPE上报1表示快充，GL20_LEVEHICLE_PLUGGEDIN_1上报1表示慢充
            //两者都为1上报无效
            if (gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGETYPE] ||gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_1])
            {
                if(dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGETYPE])->curr_val == 1\
                && dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_1])->curr_val == 1){
                    tmp = GL20_CHARGE_MODE_FAILED;//无效
                }else if(dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGETYPE])->curr_val == 1){
                    tmp = GL20_CHARGE_MODE_FAST;//快充
                }else if(dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_1])->curr_val == 1){
                    tmp = GL20_CHARGE_MODE_SLOW;//慢充
                }else {
                    tmp = GL20_CHARGE_MODE_FAILED;//无效
                }              
		        pobj->chargeType = tmp;
		    }
        }else {
            if (gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGETYPE])
            {
                pobj->has_chargeType = 1;
                if(dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGETYPE])->curr_val == 1){
                    tmp = GL20_CHARGE_MODE_FAST;//快充
                }else if(dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGETYPE])->curr_val == 2){
                    tmp = GL20_CHARGE_MODE_SLOW;//慢充
                }else {
                    tmp = GL20_CHARGE_MODE_FAILED;//无效
                }              
                pobj->chargeType = tmp;
            }
        }	

        if (pobj->isCharging)
        {
            pobj->has_chargeCurrent = 1;
            tmp = gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGECURRENT] ?
              dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGECURRENT])->ltsp_val * 10 : 0;
            pobj->chargeCurrent = tmp;

            pobj->has_chargVoltage = 1;
            tmp = gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGEVOLTAGE] ?
              dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGEVOLTAGE])->ltsp_val * 10 : 0;
            pobj->chargVoltage = tmp;
        }

		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGETIMES])
        {
            pobj->has_cumulativeChargTimes = 1;
            tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGETIMES])->ltsp_val;
            pobj->cumulativeChargTimes = tmp;
        }
        
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_DISCHARGEST])
        {
            pobj->has_externalDischargeState = 1;
            tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_DISCHARGEST])->ltsp_val;
		    pobj->externalDischargeState = gbinf->elevehicle.dischargest_tbl[tmp] ? gbinf->elevehicle.dischargest_tbl[tmp] : 0xff;

        }

        #if 0
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_ENABLEPOWERST])
        {
            pobj->has_enablePowerStatus = 1;
            tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_ENABLEPOWERST])->curr_val;
		    pobj->enablePowerStatus = gbinf->elevehicle.enpowerst_tbl[tmp] ? gbinf->elevehicle.enpowerst_tbl[tmp] : 0xff;
        }
        #endif
        
        /*是否开启禁止上高压功能*/
        {
             static uint8_t sta[] = {0x02,0x00,0x01};
             pobj->has_enablePowerStatus = 1;
             tmp = get_funconfig_value(FUNC_RMTCTL_POWER_SWITCH);
             pobj->enablePowerStatus = sta[tmp];
        }

        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_REMOTEPEADY])
        {
            pobj->has_remoteReady = 1;
            tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_REMOTEPEADY])->ltsp_val;
		    pobj->remoteReady = gbinf->elevehicle.remoteready_tbl[tmp] ? gbinf->elevehicle.remoteready_tbl[tmp] : 0xff;
        }

        /*是否重复预约充电*/
        if (get_scheduleChrRpeat())
        {
            pobj->has_recurrentOperationChg = 1;
            tmp = (get_scheduleChrRpeat() == CHRSCHEDULE_DOUBLE ) ? 1 : 0;
            pobj->recurrentOperationChg =  tmp;
            INFOR("gl20 scheduleChr repeat tmp = %d",tmp);
        }

        /* ems48vsoc 新增电池组2*/ 
        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_EMS48VSOC2])
        {
            pobj->has_ems48VSOC2 = 1;
            tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_EMS48VSOC2])->ltsp_val;
            pobj->ems48VSOC2 = tmp;
        }

        /* BMSOutputCurrent */ 
        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_BMSOUTPUTC])
        {
            pobj->has_BMSOutputCurrent = 1;
            tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_BMSOUTPUTC])->ltsp_val * 20 + 1600;
            pobj->BMSOutputCurrent = tmp;
        }

        /* BMSOutputVoltage*/ 
        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_BMSOUTPUTV])
        {
            pobj->has_BMSOutputVoltage = 1;
            tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_BMSOUTPUTV])->ltsp_val * 20;
            pobj->BMSOutputVoltage = tmp;
        }

        /* BMSOutputCurrentS*/ 
        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_BMSOUTPUTCS])
        {
            pobj->has_BMSOutputCurrentS = 1;
            tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_BMSOUTPUTCS])->ltsp_val;
            pobj->BMSOutputCurrentS = tmp;
        }

        /* BMSOutputVoltageS*/ 
        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_BMSOUTPUTVS])
        {
            pobj->has_BMSOutputVoltageS = 1;
            tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_BMSOUTPUTVS])->ltsp_val * 2;
            pobj->BMSOutputVoltageS = tmp;
        }

        /* MCUPower*/ 
        if (gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1POWER])
        {
            pobj->has_MCUPower = 1;
            tmp = dbc_getsig(gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1POWER])->ltsp_val * 10 + 1000;
            pobj->MCUPower = tmp;
        }

        /* MCUActTrq*/ 
        if (gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1ACTTRQ])
        {
            pobj->has_MCUActTrq = 1;
            tmp = dbc_getsig(gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1ACTTRQ])->ltsp_val + 32000;
            pobj->MCUActTrq = tmp;
        }

        /* MCUSpeed*/ 
        if (gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1SPEED])
        {
            pobj->has_MCUSpeed = 1;
            tmp = dbc_getsig(gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1SPEED])->ltsp_val * 2 +16000;
            pobj->MCUSpeed = tmp;
        }

        /* powerMode*/ 
        if (gbinf->vehicle.info[GL20_VINF_POWERMODE])
        {
            pobj->has_powerMode = 1;
            tmp = dbc_getsig(gbinf->vehicle.info[GL20_VINF_POWERMODE])->ltsp_val;
		    pobj->powerMode = gbinf->vehicle.powermode_tbl[tmp] ? gbinf->vehicle.powermode_tbl[tmp] : 0x0;
        }

        /* battTotalDischgEny*/ 
        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_BATTTOTALDISENY])
        {
            pobj->has_battTotalDischgEny = 1;
            tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_BATTTOTALDISENY])->ltsp_val*1000;
            pobj->battTotalDischgEny = tmp;
        }

        /* accumulatedChargeCapacity*/ 
        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_ACCUMULATEDCHGCAP])
        {
            pobj->has_accumulatedChargeCapacity = 1;
            tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_ACCUMULATEDCHGCAP])->ltsp_val*1000;
            pobj->accumulatedChargeCapacity = tmp;
        }

        pobj->mcuInfo_count = 0;
        for(int j = 0; j < ((GL20_ELEVEHICLE_MCU_MAX / 0x10) + 1); j++)
        {
            if(gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1POWER + (0x10 * j)])
            {
                if ((pobj->mcuInfo = (VehicleParam_McuInfo*) realloc(pobj->mcuInfo, (pobj->mcuInfo_count + 1)*sizeof(VehicleParam_McuInfo))) == NULL)
                {
                    ERROR( "gl20 calloc VehicleParam_McuInfo is failed");
                    return -1;
                }
                int i = pobj->mcuInfo_count;   
                pobj->mcuInfo[i].has_locationId = 1;
                pobj->mcuInfo[i].locationId = j+1;
                /* MCUPower*/ 
                if (gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1POWER + (0x10 * j)])
                {
                    pobj->mcuInfo[i].has_MCUPower = 1;
                    tmp = dbc_getsig(gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1POWER + (0x10 * j)])->ltsp_val * 10;
                    pobj->mcuInfo[i].MCUPower = tmp;
                }

                /* MCUActTrq*/ 
                if (gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1ACTTRQ + (0x10 * j)])
                {
                    pobj->mcuInfo[i].has_MCUActTrq = 1;
                    tmp = dbc_getsig(gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1ACTTRQ + (0x10 * j)])->ltsp_val;
                    pobj->mcuInfo[i].MCUActTrq = tmp;
                }

                /* MCUSpeed*/ 
                if (gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1SPEED + (0x10 * j)])
                {
                    pobj->mcuInfo[i].has_MCUSpeed = 1;
                    tmp = dbc_getsig(gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1SPEED + (0x10 * j)])->ltsp_val * 2;
                    pobj->mcuInfo[i].MCUSpeed = tmp;
                }

                pobj->mcuInfo_count ++; 
            }
        }
	}

	return 0;
}
int gl20_VehicleParam_dmsdata_set(gl20_info_t *gbinf, VehicleParam_DMSData *des)
{
    VehicleParam_DMSData *pobj = des;
    uint32_t tmp;

	if (pobj)
	{
        /* fatiguewarningstatus */
        pobj->has_fatigueWarningStatus = 1;
        tmp = gbinf->dmsdata.info[GL20_DMSDATA_TIREDDRIVESTS] ?
              dbc_getsig(gbinf->dmsdata.info[GL20_DMSDATA_TIREDDRIVESTS])->ltsp_val : 0xff;
        pobj->fatigueWarningStatus = tmp;
        
        /* unsafeactwarningstatus */
        pobj->has_unsafeactWarningStatus = 1;
        tmp = gbinf->dmsdata.info[GL20_DMSDATA_UNSAFEDRIVESTS] ?
              dbc_getsig(gbinf->dmsdata.info[GL20_DMSDATA_UNSAFEDRIVESTS])->ltsp_val : 0xff;
        pobj->unsafeactWarningStatus = tmp;
	}

	return 0;
}


static int gl20_VehicleParam_tiredata_set(gl20_info_t *gbinf, VehicleParam_TPMSData *des, int index)
{
    VehicleParam_TPMSData *tyrepobj = des;

    int tyredata_index = 0;
	if (tyrepobj)
	{
        if (!gbinf->tpmsdata.tyrenum)
        {
            ERROR( "gl20 VehicleParam tpmsdata tyrenum error, need to correct dbc");
            return -1;
        }

        if(index >= GLPB_WHEEL_MAX)
        {
           ERROR( "index is over ");
           return -1;
        }
         
        memset(tyrepobj, 0x0,sizeof(VehicleParam_TPMSData));

        tyrepobj->tireLocationNO = TPMSdata_TAB[index].tireNO;
        
        tyrepobj->has_tireWheelLocationID = 1;
        tyrepobj->tireWheelLocationID = TPMSdata_TAB[index].wheelID;

        tyredata_index = 8 * index;
        if (gbinf->tpmsdata.info[GL20_TPMSDATA_tirepress + tyredata_index])
        {
            tyrepobj->has_tirePressure = 1;
            tyrepobj->tirePressure = dbc_getsig(gbinf->tpmsdata.info[GL20_TPMSDATA_tirepress + tyredata_index])->ltsp_val;
        }

        if (gbinf->tpmsdata.info[GL20_TPMSDATA_tiretemp + tyredata_index])
        {
            tyrepobj->has_tireTemp = 1;
            tyrepobj->tireTemp = dbc_getsig(gbinf->tpmsdata.info[GL20_TPMSDATA_tiretemp + tyredata_index])->ltsp_val;
        }

        if (gbinf->tpmsdata.info[GL20_TPMSDATA_tirepressloss + tyredata_index])
        {
            tyrepobj->has_tirePressLoss = 1;
            tyrepobj->tirePressLoss = dbc_getsig(gbinf->tpmsdata.info[GL20_TPMSDATA_tirepressloss + tyredata_index])->ltsp_val;
        }

        if (gbinf->tpmsdata.info[GL20_TPMSDATA_tirepresswarn + tyredata_index])
        {
            tyrepobj->has_tirePreWarning = 1;
            tyrepobj->tirePreWarning = dbc_getsig(gbinf->tpmsdata.info[GL20_TPMSDATA_tirepresswarn + tyredata_index])->ltsp_val;
        }  

	}

	return 0;
}

int gl20_VehicleParam_tpmsdata_tirePreWarning_set(gl20_info_t *gbinf,VehicleParam_TPMSData **des)
{
    int32_t tirePreWarning;
    VehicleParam_TPMSData *pobj = NULL;
    if (gbinf->tpmsdata.info[GL20_TPMSDATA_tirepresswarn])
    {
        tirePreWarning = dbc_getsig(gbinf->tpmsdata.info[GL20_TPMSDATA_tirepresswarn ])->ltsp_val;
        if ((pobj  = (VehicleParam_TPMSData*) calloc(1 , sizeof(VehicleParam_TPMSData))) == NULL)
        {
             ERROR( "gl20 calloc tpms is failed");
             return -1;
        }
        memset(pobj, 0, sizeof(VehicleParam_TPMSData));

        pobj->has_tirePreWarning = 1;
        if(tirePreWarning)
        {
            pobj->tirePreWarning = 1;
        }
        else
        {
            pobj->tirePreWarning = 0;
        }
        *des = pobj;

        return 1;
    }

    return 0;
}

int gl20_VehicleParam_tpmsdata_set(gl20_info_t *gbinf, VehicleParam_TPMSData **des)
{
    int tyrenum = 0; //轮胎数量
    int i;
    int index;
    VehicleParam_TPMSData *pobj = NULL;

    //DEBUG("tirenum:%d",gbinf->tpmsdata.cnt);
    get_config_veh_func_info(VEH_FUNC_INFO_INDEX,&index,sizeof(index));
    if((index == FUNC_VEHTYPE_N72_EV_H)|| (index == FUNC_VEHTYPE_N72_EV_HUILIAN)\
        ||(index == FUNC_VEHTYPE_N72_EV_HAIWAI))
    {
        return gl20_VehicleParam_tpmsdata_tirePreWarning_set(gbinf,des);
    }
    //tyrenum = gbinf->tpmsdata.tyrenum;
    //if(!tyrenum  || tyrenum > GLPB_WHEEL_MAX)
    //{
    //    return 0;
    //}
  
    if ((pobj  = (VehicleParam_TPMSData*) calloc( GLPB_WHEEL_MAX, sizeof(VehicleParam_TPMSData))) == NULL)
    {
         ERROR( "gl20 calloc tpms is failed");
         return -1;
    }
    memset(pobj, 0, sizeof(VehicleParam_TPMSData) * GLPB_WHEEL_MAX);
    for (i = 0; i < GLPB_WHEEL_MAX; i++)
    {    
         if (gbinf->tpmsdata.index[i])
         {
            memset(pobj + tyrenum, 0, sizeof(VehicleParam_TPMSData));
            if (gl20_VehicleParam_tiredata_set(gbinf, pobj + tyrenum, i))
            {
                ERROR( "gl20_VehicleParam_tiredata_set error");
                return -1;
            }
            tyrenum ++;
         }
    }
     #if 0
     for (i = 0; i < tyrenum; i++)
     {
        INFOR( "ID[%d] = %d",i,pobj[i].tireWheelLocationID);
        INFOR( "tireTemp[%d] = %d",i,pobj[i].tireTemp);
        INFOR( "tirePressure[%d] = %d",i,pobj[i].tirePressure);
        INFOR( "tirePressLoss[%d = %d",i,pobj[i].tirePressLoss);
     }
     #endif
     
    *des = pobj;
    return tyrenum;

}

int gl20_VehicleParam_generallockspeedstatus_set(gl20_info_t *gbinf, VehicleParam_GeneralLockSpeedStatus *des)
{
    VehicleParam_GeneralLockSpeedStatus *pobj = des;
    gl20_carlock_t* carlock_ptr = gl20_carlk_get_carlock_ptr();
    unsigned tmp;
    
	if (pobj)
	{
	    /*configure*/
        if (gbinf->lockspeed.info[GL20_DRIVSAFEINF_LOCKSPEED])
        {
            tmp = dbc_getsig(gbinf->lockspeed.info[GL20_DRIVSAFEINF_LOCKSPEED])->curr_val ;
            if(tmp==0) pobj->configure = 0x01;
            else if(tmp == 1 ) pobj->configure = 0x02;
            else if(tmp == 2 ) pobj->configure = 0x03;
            else pobj->configure = 0x00;        
        }
        else
        {
            pobj->configure = 0x00; 
        }

        /*tamperFunctionStatus*/
        //carlkst = (pb_carlock_ptr->carlkstat >> pb_carlk_lkstrm_bit) & 0x03;
        if(carlock_ptr->st.engine_disconnect)
        {  //0x11:设备拆除
            pobj->tamperFunctionStatus  = 0x11;
        }
        else if(carlock_ptr->st.lock_default_active)
        {  //0x10:防拆功能开启
            pobj->tamperFunctionStatus  = 0x10;
        }
        else pobj->tamperFunctionStatus  = 0x00;  //0x00:防拆功能关闭


        /*lockFunctionStatus*/
        if(!carlock_ptr->st.active)
        {  //0x00:锁车功能关闭
            pobj->lockFunctionStatus  = 0x00;
        }
        else if(carlock_ptr->st.locked)
        {  //0x11:车辆被锁定
            pobj->lockFunctionStatus  = 0x11;
        }
        else pobj->lockFunctionStatus  = 0x10; //0x10:车辆未被锁定
    }

	return 0;
}


int gl20_VehicleParam_AdditionalVehicleStatus_set( VehicleParam_AdditionalVehicleStatus *des)
{
    VehicleParam_AdditionalVehicleStatus *pobj = des;
    int tpmsnum = 0;
    gl20_info_t *gbinf = gl20_inf;
    
    if(gbinf == NULL)
    {
        return -1;
    }

    if (pobj)
    {
        /*驾驶安全信息*/
        if(gl20_VehicleParam_DrivingSafetyStatus_set(gbinf, &pobj->drivingSafetyStatus))
	    {
	        ERROR( "gl20 VehicleParam DrivingSafetyStatus set error");
            return -1;
	    }
        pobj->has_drivingSafetyStatus = 1;

        /*保养信息*/
		if (gl20_VehicleParam_maintenanceStatus_set(gbinf, &pobj->maintenanceStatus))
	    {
	        ERROR( "gl20 VehicleParam maintenanceStatus set error");
            return -1;
	    }
        pobj->has_maintenanceStatus = 1;

        /*行驶安全信息 */
		if (gl20_VehicleParam_runningStatus_set(gbinf, &pobj->runningStatus))
	    {
	        ERROR( "gl20 VehicleParam runningStatus set error");
            return -1;
	    }
        pobj->has_runningStatus = 1;
        
        /*环境信息*/
		if (gl20_VehicleParam_climateStatus_set(gbinf, &pobj->climateStatus))
	    {
	        ERROR( "gl20 VehicleParam climateStatus set error");
            return -1;
	    }
        pobj->has_climateStatus = 1;

        /*驾驶行为信息*/
		if (gl20_VehicleParam_drivingBehaviourStatus_set(gbinf, &pobj->drivingBehaviourStatus))
	    {
	        ERROR( "gl20 VehicleParam drivingBehaviourStatus set error");
            return -1;
	    }
         pobj->has_drivingBehaviourStatus = 1;
        
        #if 0
		if (pb_gl_VehicleParam__pollutionStatus_set(gbinf, &pobj->pollutionStatus))
	    {
	        ERROR( "geelypb VehicleParam pollutionStatus set error");
            return -1;
	    }
        #endif
        
         pobj->has_pollutionStatus = 0;
        
        /*电动汽车信息*/
		if (gl20_VehicleParam_electricVehicleStatus_set(gbinf, &pobj->electricVehicleStatus))
	    {
	        ERROR( "gl20 VehicleParam electricVehicleStatus set error");
            return -1;
	    }
        pobj->has_electricVehicleStatus = 1;
        
        /*DMS数据信息*/
		if(gl20_VehicleParam_dmsdata_set(gbinf, &pobj->dmsData))
	    {
	        ERROR( "gl20 VehicleParam dmsdata set error");
            return -1;
	    }
        pobj->has_dmsData = 1;
        
        /*商用轮胎信息*/
        if((tpmsnum = gl20_VehicleParam_tpmsdata_set(gbinf, &pobj->tpmsData)) < 0)
        {
            ERROR( "gl20 VehicleParam tpmsdata set error");
            return -1;
        }
        pobj->tpmsData_count = tpmsnum;  
        
        /*限速信息*/
		if (gl20_VehicleParam_generallockspeedstatus_set(gbinf, &pobj->generalLockSpeedStatus))
	    {
	        ERROR( "geelypb VehicleParam generallockspeedstatus set error");
            return -1;
	    }
        pobj->has_generalLockSpeedStatus = 1;
        
        #if 0
        pobj->has_generalLockSpeedStatus = 1;
        //if (pb_gl_VehicleParam__temporaryUnlockCode_set(gbinf, &pobj->temporaryunlockcode))
	    {
	        ERROR( "geelypb VehicleParam temporaryunlockcode set error");
            return -1;
	    }
	    
		if (keynum > 0)
		{
		    int i;
		    if ((pobj->signals = (VehicleParam__GenericVehicleSignal**) calloc(keynum, sizeof(VehicleParam__GenericVehicleSignal*))) == NULL)
		    {
		        return -1;
		    }
			for (i = 0, pobj->n_signals = 0; i < keynum; i++, pobj->n_signals++)
			{
			    if (pb_gl_VehicleParam__singnals_set(gbinf, pobj->signals + i))
			    {
			         ERROR( "geelypb VehicleParam electricVehicleStatus set error");
                     return -1;
			    }
			}
		}
        #endif

		return 0;
    } 
    return -1;
}


int gl20_pb_release_VehicleParam_tpmsData(VehicleParam *vehiclepobj)
{
    
    if(vehiclepobj != NULL)
    {
        if(vehiclepobj->additionalVehicleStatus.tpmsData)
	    {
            free(vehiclepobj->additionalVehicleStatus.tpmsData);
	    }
    }
    
    return 0;
}


int gl20_data_transmit_para_set(gl20_info_t *gl20inf, uint8_t *buf)
{    
    gl20_t *gl20 = gl20_get_gl20();
    VehicleParam *vehiclepobj = &Vmsg_VehicleParam;
	uint32_t tmp;
    int ret = -1;
    /* vehicle 结构打包 */

    if (vehiclepobj)
    {
         memset(vehiclepobj, 0, sizeof(VehicleParam));
        /* commandParam */

		uint8_t serviceid  = (gl20inf->datatype == DATA_SCHEDULE) ? VehicleParam_ServiceId_SCHEDULE_STATUS : VehicleParam_ServiceId_TRIGGER_STATUS;
        if (gl20_VehicleParam_CommandParam_set(&vehiclepobj->commandParam,
            serviceid,
            VehicleParam_CommandType_TRIGGER_UPSTEAM,
            0))
        {
            ERROR("gl20 transmitData CommandParam set error");
            return -1;
        }
        
        vehiclepobj->commandParam.has_response = 0;
            
        /* basicParam */
        vehiclepobj->basicParam.vehicleType = VehicleParam_VehicleType_COMMERCIAL_CAR;
        vehiclepobj->basicParam.IsEV = 1;
        vehiclepobj->has_basicParam = 1;
        
		/* speed */
        if(gl20inf->vehicle.info[GL20_VINF_SPEED])
        {
            vehiclepobj->has_speed = 1;
		    tmp = dbc_getsig(gl20inf->vehicle.info[GL20_VINF_SPEED])->curr_val * 100;
		    vehiclepobj->speed = tmp;
        }

		/* speedValidity */
        if (gl20inf->vehicle.info[GL20_VINF_SPEEDVLT])
        {
            vehiclepobj->has_speedValidity = 1;
            tmp = dbc_getsig(gl20inf->vehicle.info[GL20_VINF_SPEEDVLT])->curr_val;
            vehiclepobj->speedValidity = gl20inf->vehicle.speedvlt_tbl[tmp] ? gl20inf->vehicle.speedvlt_tbl[tmp] : 0;
        }

		/* distanceToEmpty */
        if (gl20inf->vehicle.info[GL20_VINF_DISTCTOEM])
        {
            vehiclepobj->has_distanceToEmpty = 1;
    		tmp = dbc_getsig(gl20inf->vehicle.info[GL20_VINF_DISTCTOEM])->ltsp_val;

            if(dbc_getsig(gl20inf->vehicle.info[GL20_VINF_DISTCTOEM])->message->time64)
            {
                gl20->state.dte_fuel = dbc_getsig(gl20inf->vehicle.info[GL20_VINF_DISTCTOEM])->ltsp_val ;
            } 
            vehiclepobj->distanceToEmpty = gl20->state.dte_fuel;

        }
		/* position */
		if (gl20_VehicleParam_Position_set(&vehiclepobj->position,0))
        {
            ERROR("gl20 VehicleParam position set error");
            return -1;
        }
        vehiclepobj->has_position = 1;
		/* direction */
        gl20_postion_t postion_temp;
        get_postion_info(&postion_temp,0);
		vehiclepobj->has_direction = 1;
		vehiclepobj->direction = postion_temp.direction;
        
		/* engineStatus */
		if (gl20inf->vehicle.info[GL20_VINF_ENGSTS])
		{
		    vehiclepobj->has_engineStatus = 1;
		    tmp = dbc_getsig(gl20inf->vehicle.info[GL20_VINF_ENGSTS])->ltsp_val;
		    vehiclepobj->engineStatus = gl20inf->vehicle.engsts_tbl[tmp] ? gl20inf->vehicle.engsts_tbl[tmp] : 3;
            //DEBUG("gl20 tmp = %d, engineStatus = %d",tmp,vehiclepobj->engineStatus);
		}

		/* engineBlockedStatus */
		if (gl20inf->vehicle.info[GL20_VINF_ENGBLOCKSTS])
		{
		    vehiclepobj->has_engineBlockedStatus = 1;
		    tmp = dbc_getsig(gl20inf->vehicle.info[GL20_VINF_ENGBLOCKSTS])->ltsp_val;
		    vehiclepobj->engineBlockedStatus = gl20inf->vehicle.engblocksts_tbl[tmp] ? gl20inf->vehicle.engblocksts_tbl[tmp] : 0;
		}

		/* chargeStatus */
		if (gl20inf->vehicle.info[GL20_VINF_CHARGESTS])
		{
		    vehiclepobj->has_chargeStatus = 1;
		    tmp = dbc_getsig(gl20inf->vehicle.info[GL20_VINF_CHARGESTS])->curr_val;
		    vehiclepobj->chargeStatus = gl20inf->vehicle.chargests_tbl[tmp] ? gl20inf->vehicle.chargests_tbl[tmp] : 3;
		}
        
		/* keyStatus */
		if (gl20inf->vehicle.info[GL20_VINF_KEYSTS])
		{
		    vehiclepobj->has_keyStatus = 1;
		    tmp = dbc_getsig(gl20inf->vehicle.info[GL20_VINF_KEYSTS])->ltsp_val;
		    vehiclepobj->keyStatus = gl20inf->vehicle.keysts_tbl[tmp] ;
		}

		/* temStatus */
		if (gl20_VehicleParam_temStatus_set(&vehiclepobj->temStatus))
		{
		    ERROR( "geelypb VehicleParam temStatus set error");
            return -1;
		}
        vehiclepobj->has_temStatus = 1;

		/* configuration  只需上报一次*/
        if ((DATA_SCHEDULE == gl20inf->datatype) && gl20_confitem_flag)
        {
            if (gl20_pb_get_config_pack(&vehiclepobj->configuration))
            {
                ERROR("gl20 transmitData configuration set error");
                ret =  -1;
                goto exit;
            }
            gl20_confitem_flag = 0;
            vehiclepobj->has_configuration = 1;
        }
  
		/* additionalVehicleStatus */
		if (gl20_VehicleParam_AdditionalVehicleStatus_set(&vehiclepobj->additionalVehicleStatus))
        {
            ERROR("gl20 VehicleParam position set error");
            ret =  -1;
            goto exit;
        }
        vehiclepobj->has_additionalVehicleStatus = 1;
        
        /* TransmitData 结构打包 */
        ret = gl20_pb_encode_vehicleparam(buf,PACK_DATA_LEN_MAX,vehiclepobj);
      
    }
    
exit:
    
    gl20_pb_release_configuration(&vehiclepobj->configuration);
    gl20_pb_release_VehicleParam_tpmsData(vehiclepobj);
    gl20_pb_release_schedulecarinfo_function(vehiclepobj);
    gl20_pb_release_AdditionalVehicleStatus_flexibleMaintenance(vehiclepobj);
    gl20_pb_release_AdditionalVehicleStatus_electricVehicleStatus(vehiclepobj);
    gl20_pb_release_DrivingBehaviourStatus_alarmInfo(vehiclepobj);
    gl20_pb_release_suspensionInfo_ptr(&vehiclepobj->additionalVehicleStatus.runningStatus);
    return ret;
}

int gl20_data_get_sequenceId(char *input, int in_len)
{
    int64_t timestamp = 0;
	static int64_t oldtimestamp = 0;
	static uint32_t serialnum = 0;

    if((NULL == input) || (in_len < SEQUENCEID_LEN_MIN))
    {
        return -1;
    }
    memset(input, 0, in_len);

    timestamp = get_timestamp_ms();
	
	/*ms更新，自增序号清零*/
	if(oldtimestamp != timestamp)
	{
		oldtimestamp = timestamp;
		serialnum = 0;
	}
	
	/*T-Box端sequenceId生成规则:13位精确到毫秒的时间戳+6位每毫秒内从零开始的自增序号拼接而成*/
    snprintf(input, in_len,"%013lld%06d",timestamp,serialnum++);


    return 0;
}

static int gl20_data_save_all(gl20_info_t *gl20inf, uint8_t *buf, uint64_t uptime)
{
    MainParam *msg_MainParam = &Vmsg_MainParam;
    static char  sequenceId[20] = {0};

    gl20_data_get_sequenceId(sequenceId, sizeof(sequenceId));
    gl20_pb_set_mainparam_basic(VehicleParamT, sequenceId, msg_MainParam);
    gl20_pb_set_mainparam_oem(msg_MainParam);

	/* transmitData */
    if (gl20_data_transmit_para_set(gl20inf,veh_buf))
    {        
        ERROR("gl20 transmit_data set error");
        return -1;
    }
    
    /*Main打包*/
    uint16_t i_u16 = PACK_DATA_LEN_MAX;

    if(gl20_pb_encode(veh_buf, buf, &i_u16,msg_MainParam)){
        ERROR("main encode error");
        return -1;
    }

	return i_u16;
}

/*
保存所有队列里的数据写入EMMC
*/
int gl20_cache_save_all(void)
{
    int cnt = 0, fd; 
    struct stat stat_f;

    /* 判断到DBC文件未加载完成，直接返回 */
    if (!gl20_inf)
    {
        ERROR("gl20_inf is NULL");
        return -1;
    }

    if(!gl20_emmc_status_get())
    {
        ERROR("gl20_emmc_status is not ok");
        return -1; //emmc error
    }

    /* create dir */
    if (stat(GL20_CACHE_PATH, &stat_f) < 0 &&
        mkdir(GL20_CACHE_PATH, 1))
    {
        ERROR("Fail to create dir, reset all index");
        gl20_index_r = gl20_index_w = 0;
        return 0;
    }

    if ((fd = open(GL20_CACHE_PATH"cache_data", O_WRONLY | O_CREAT)) < 0)
    {
        ERROR("Fail to open cache_data, reset all index");
        gl20_index_r = gl20_index_w = 0;
        return 0;
    }

	GL20_DAT_LOCK();

    while (!list_empty(&gl20_delay_lst) || !list_empty(&gl20_realtm_lst))
    {
        gl20_pack_t *pack;
        list_t *node = list_get_head(&gl20_delay_lst);

        if (node == NULL)
        {
            node = list_get_head(&gl20_realtm_lst);
        }
        pack = list_entry(node, gl20_pack_t, link);

        if (gl20_cache_save_pack(fd, gl20_index_w, pack) != 0)
        {
            ERROR("write cache_data fail, index=%d", gl20_index_w);
            ERROR("reset all index, cache will lost");
            gl20_index_r = gl20_index_w = 0;
            list_add_tail(pack->list, node);
            break;
        }

        list_add_tail(&gl20_free_lst, node);

        gl20_index_w = (gl20_index_w + 1) & (gl20_cache_size - 1);

        if (gl20_index_r == gl20_index_w)
        {
            ERROR("cache_data overflow, lost index=%d", gl20_index_r);
            gl20_index_r = (gl20_index_r + 1) & (gl20_cache_size - 1);
        }

        cnt++;
		if(cnt % 10 == 0)
		{
			INFOR("write data to cache_data, w_index= %d, r_index= %d", gl20_index_w,gl20_index_r);
		}
    }

	GL20_DAT_UNLOCK();

    if (cnt > 0)
    {
        INFOR("write %d data to cache_data", cnt);
        gl20_cache_save_info(gl20_index_r, gl20_index_w);
    }

    close(fd);
    return cnt;
}


static void gl20_data_save_realtm(gl20_info_t *inf, uint64_t uptime)
{
    int res = 0;
    gl20_pack_t *rpt;
    list_t *node;
    GL20_DAT_LOCK();

    GL20_CACHE_LOCK();
    if (list_empty(&gl20_free_lst) && gl20_data_cache_save() == 0)
    {
        ERROR("save cache data fail, oldest data will lost");
    }
    GL20_CACHE_UNLOCK();
        
    if ((node = list_get_head(&gl20_free_lst)) == NULL)
    {
        if ((node = list_get_head(&gl20_delay_lst)) == NULL &&
			(node = list_get_head(&gl20_realtm_lst)) == NULL)
        {
            /* it should not be happened */
            ERROR("BIG ERROR: no buffer to use.");
            while (1);
        }
    }
    
    rpt = list_entry(node, gl20_pack_t, link);
    rpt->timestamp =  can_time(uptime);
    res = gl20_data_save_all(inf, rpt->data, uptime);
    
    if( res < 0)
    {
        list_add_tail(&gl20_free_lst, node);
        GL20_DAT_UNLOCK();
        ERROR(" ERROR:gl20 Vehicle Param save all is failed.");
        return ;
    }
	
	rpt->len  = res;
	rpt->type = inf->datatype;
    rpt->list = &gl20_realtm_lst;
    list_add_tail(&gl20_realtm_lst, node);

    GL20_DAT_UNLOCK();
}


gl20_pack_t *
gl20_data_get_pack(void)
{
    list_t *node;

    GL20_DAT_LOCK();
    if ((node = list_get_head(&gl20_trans_lst)) != NULL)
    {
        ERROR("WARNING gl20_trans_lst is not release!");
        list_add_head(&gl20_realtm_lst, node);
    }
    
    if ((node = list_get_head(&gl20_realtm_lst)) == NULL)
    {
        /* if gl20_realtm_lst and gl20_delay_lst are both empty,load data from cache file */
        if (list_empty(&gl20_delay_lst))
        {
            GL20_CACHE_LOCK();
            gl20_cache_load();
            GL20_CACHE_UNLOCK();
        }
        node =  list_get_head(&gl20_delay_lst);
    }
    GL20_DAT_UNLOCK();
    return node == NULL ? NULL : list_entry(node, gl20_pack_t, link);
}
void gl20_data_put_send(gl20_pack_t *pack)
{
    GL20_DAT_LOCK();
    list_add_head(&gl20_trans_lst, &pack->link);
    GL20_DAT_UNLOCK();
}

void gl20_data_put_back(gl20_pack_t *pack)
{
    GL20_DAT_LOCK();
    list_add_tail(pack->list, &pack->link);
    GL20_DAT_UNLOCK();
}

void gl20_data_ack_pack(void)
{
    list_t *node;

    GL20_DAT_LOCK();

    if ((node = list_get_head(&gl20_trans_lst)) != NULL)
    {
        list_add_head(&gl20_free_lst, node);
    }

    GL20_DAT_UNLOCK();
}

void gl20_data_timeout_pack(void)
{
    list_t *node;

   GL20_DAT_LOCK();

    if ((node = list_get_head(&gl20_trans_lst)) != NULL)
    {
        list_add_head(&gl20_realtm_lst, node);
    }

    GL20_DAT_UNLOCK();
}

static void gl20_data_periodic(gl20_info_t *inf, int intv, uint64_t uptime)
{
    int period;
    static int ticks = 0;
    static int package_num = 0;
    uint32_t gl20_zeroflag = 0;
    period = intv;

	if(canreset)
	{
		canreset = 0;
		ticks = 0;
	}
	ticks++;
	if(inf->trigger.triflag)
	{
		inf->trigger.triflag = 0;
		inf->datatype = DATA_TRIGGER;
		gl20_data_save_realtm(inf, uptime);
	}
	#if TRAVEL_DATA_EN
	gl20_minute_trip_data_update(gl20_inf,&gl20_zeroflag,uptime);
	#endif
    if ((ticks >= period) || gl20_zeroflag)
    {
        ticks = 0;
		inf->datatype = DATA_SCHEDULE;
        gl20_data_save_realtm(inf, uptime);
        package_num++;
        INFOR("gl20_data_save_realtm num = %d\r\n",package_num);
    }
}

static void veicle_trigger_data_updata(gl20_info_t *gl20inf, int arg1)
{
   if (gl20inf && dbc_tstflag((int)arg1, DBC_FLAG(gl20_trigger), 0))
   {
		const dbcsig_t *sig;
		sig = dbc_getsig((int)arg1);
		if(sig)
		{
			ERROR("TRIGGER STATUS: %s,last_val= %lf,curr_val= %lf",sig->name,sig->last_val,sig->curr_val);
			if ((sig->last_val != sig->hold_val))
			{
			   gl20inf->trigger.triflag = 1;
			}
		}
	}

}


static void veicle_tts_data_updata(gl20_info_t *gl20inf, int arg1)
{
   if (gl20inf)
   {
		const dbcsig_t *sig; 
		if(arg1 == gl20inf->t2s.info[GL20_TTS_MMI_RESP_STATUS])
		{
            sig = dbc_getsig((int)arg1);
    		if(sig)
    		{
    			if (sig->curr_val != sig->last_val)
    			{
    			    INFOR("name: %s, curval: %d, lastval: %d", sig->name, (int)(sig->curr_val), (int)(sig->last_val));
    			    if ((int)(sig->curr_val) < 3) {
    			        get_tts_status()->mmi_t2s_rsp |= (1 << (int)(sig->curr_val));
    			    }
    			}
    		}
	    }
    }

}


/* ------------------CAN callback------------------- */
static void
cancb_gl20_data(unsigned event, long arg1, long arg2)
{
    
    if (event == CANEV_DATA)
    {
        canpdu_t *pdu = CAN_ARGV_PDU(arg1);
        for(int i = 0; i < arg2; i++, pdu = CAN_NEXT_PDU(pdu))
        {
            //不区分can通道，填写0
          //  if(pdu->msid  == 0x39f)
            //{
                 //INFOR("CAN is gps",pdu->msid,);
           // }
           // pdu->msid &= 0x7fffffff;
            //INFOR("pdu->msid(0x%x),pdu->time(%u)",pdu->msid,pdu->time);
            //unsigned timestamp = can_time(pdu->time);
            //INFOR("timestamp(%u)",timestamp);
            //INFOR("CAN is MSDID %u",pdu->msid);
        }
      
    }
    else if (event == CANEV_ACTIVE)
    {
        canact = 1;
		canreset = 1;
        gl20_set_can_st(canact);
        INFOR("CAN is active");
    }
    else if (event == CANEV_DEACTIVE)
    {
        canact = 0;
        gl20_set_can_st(canact);
        INFOR("CAN is deactive");
		gl20_minute_trip_data_clear();
    }
    else
    {
        //do nothing
    }
    return;
}
DECLARE_CANCB(gl20_data);
DECLARE_DBCFLAG(gl20_trigger);


/* ------------------DBC callback------------------- */

static int
dbccb_gl20_data(int event, long arg1, long arg2)
{
    static gl20_info_t *gl20_rld = NULL;
    int ret = 0;

    switch (event)
    {
        case DBC_EVENT_RELOAD:
            {
                 //INFOR("GL20 module recv DBC_EVENT_RELOAD event");
                 gl20_info_t *next;
                 //gl20_rld = gl20_infmem;
                 gl20_rld = gl20_inf == NULL ? gl20_infmem : gl20_inf->next;
                 next = gl20_rld->next;
                 memset(gl20_rld, 0, sizeof(gl20_info_t));
                 gl20_rld->next = next;
                 gl20_rld->drvbehaviour.gearpos_tbl_use_flag = 0;
                 break;
            }

        case DBC_EVENT_SURFIX:
            if(gl20_rld)
            {
               //INFOR("GL20 module recv DBC_EVENT_SURFIX event"); 
              ret = gl20_data_parse_surfix(gl20_rld, (int)arg1, (const char *)arg2);
            }
            break;
            
        case DBC_EVENT_DEFINE:
            if (gl20_rld)
            {
                //INFOR("GL20 module recv DBCEV_DEFINE event");
                gl20_data_parse_define(gl20_rld, (const char *)arg1);
            }
            break;
     
        case DBC_EVENT_FINISHED:
            if (arg1 == 0)
            {
                if (gl20_rld)
                {
                    gl20_inf = gl20_rld;
                    gl20_data_clear_report();
                    gl20_rld = NULL;
                    INFOR("GL20 module gl20_inf:%p",gl20_inf);

                    int i = 0;
                    for(i = 0;i < GL20_INFO_MCUSTA_MAX_INFO;i++)
                    {
                        if(gl20_inf->mcustat.info[i] != 0)
                        {
                            dbc_setflag(gl20_inf->mcustat.info[i], DBC_FLAG(gl20_mcustatus));
                        }
                    }

                    for(i = 0;i < GL20_INFO_VEH_STATUS_PARAM_MAX;i++)
                    {
                        if(gl20_inf->stat_param.info[i] != 0)
                        {
                            dbc_setflag(gl20_inf->stat_param.info[i], DBC_FLAG(gl20_vehstat_param));
                        }
                    }
					for (i = 0; i < MIN_TRAVEL_DATA_SFX_MAX; i++)
					{
						if (gl20_inf->travel.info[i] != 0)
						{
							dbc_setflag(gl20_inf->travel.info[i], DBC_FLAG(gl20_travel_data));
						}
					}

					for (i = 0; i < GL20_MAX_TRIGGER_INFO; i++)
					{
						if (gl20_inf->trigger.info[i] != 0)
						{
							dbc_setflag(gl20_inf->trigger.info[i], DBC_FLAG(gl20_trigger));
						}
					}  
                }
                INFOR("GL20 module recv DBC_EVENT_FINISHED event");
            }
            break;
 
        case DBC_EVENT_CANTAG: //p1:uptime(uint64_t*)
            {
                //INFOR("GL20 module recv DBC_EVENT_CANTAG event:%llu",*((uint64_t *)arg1));
                static uint64_t s_time = 0;
                uint64_t current_time;
                current_time = *((uint64_t *)arg1);
                gl20_can_tag = current_time;
                if (0 == s_time)
                {
                    s_time = current_time;
                    INFOR("s_time is 0,get uptime:%" PRIu64, s_time);
                }
                //INFOR("canact :%u,gl20_inf %p ,current_time - s_time = %llu", canact,gl20_inf,current_time - s_time);
                if(canact && gl20_inf)
				{
                    gl20_veh_inspection_save(gl20_inf);
					#if TRAVEL_DATA_EN
                   	gl20_minute_100ms_poll(gl20_inf);
                    #endif
                    gl20_minute_trip_data_calculation(gl20_inf , 0,current_time);
				}
                if (((current_time - s_time) >= 1000)) //1S
                {
                    s_time = current_time;

					/* schedule、trigger data */
                    if(canact && gl20_inf)
                    {
                        gl20_data_periodic(gl20_inf, gl20_datintv, s_time);
                    }
                }
            }
            break;
        case DBC_EVENT_UPDATE:
            {
                extern void can_data_inf_updata(gl20_info_t *gl20inf,int arg1);
                can_data_inf_updata(gl20_inf,arg1);
               // gl20_minute_travel_dbc_update(gl20_inf, arg1);
				veicle_trigger_data_updata(gl20_inf,arg1);
				veicle_tts_data_updata(gl20_inf,arg1);
        }
        break;
        default:
            break;
    }
    return ret;
}

DECLARE_DBCCB(gl20_data);

int gl20_do_data_report(gl20_t *gl20)
{
    gl20_pack_t *rpt;
    size_t plsz = 0;

    if (gl20->state.wait)
    {
        return -1;
    }

    if(gl20->state.gl20_suspend)
    {
         return 0;
    }
    
    if ((rpt = gl20_data_get_pack()) != NULL)
    {
        int res;
        char pubtopic[98] ={0};

        plsz = rpt->len;
        INFOR("gl20 vehicle data type: %d, Len: (%d),report time: %s",rpt->type,plsz,RTC_STR(rpt->timestamp));
	    DDUMP("GL20>>>>>>>>>>>>>up>>>>>>>>>>>>>>>", rpt->data, plsz);
        DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
        gl20->state.seq = gl20_get_packid();
		
		/*mqtt发布*/
		switch (rpt->type)
		{
			case DATA_SCHEDULE:
				strcpy(pubtopic, "mqtt/server/topic/schedule_status");
				break;
			case DATA_TRIGGER:
				strcpy(pubtopic, "mqtt/server/topic/trigger_status");
				break;
			default:
				ERROR(">>>>>>>>>>>>>datatype error>>>>>>>>>>>>>>>>");
				break;
		}

        res = gl20_Mqtt_Publish(pubtopic,rpt->data, plsz, 1,gl20->state.seq);
        
        if(res){
            ERROR("Mqtt_Publish schedule_status error,res(%d)",res);
            gl20_data_put_back(rpt);
            return -1;
        }
        else{
            DEBUG("socket send sucess");
            gl20_data_put_send(rpt);
			gl20->state.wait = VehicleParam_ServiceId_SCHEDULE_STATUS;
            gl20->state.waittime = time_ms64();
        }
    }

    return 0;
    
}

unsigned gl20_data_get_vehicle_speed(void)
{
    if((gl20_inf) && (gl20_inf->vehicle.info[GL20_VINF_SPEED]))
    {
        unsigned  tmp = (unsigned)dbc_getsig(gl20_inf->vehicle.info[GL20_VINF_SPEED])->curr_val;
        return tmp;
    }
    else return 0;
}

double gl20_data_get_vehicle_odo(void)
{
    if((gl20_inf) && (gl20_inf->mainten.info[GL20_MAINTENANCE_ODO]))
    {
        double  tmp = (double)dbc_getsig(gl20_inf->mainten.info[GL20_MAINTENANCE_ODO])->hold_val;
        return tmp;
    }
    else return 0;
}

unsigned gl20_data_get_charge_st(void)
{
    /* 1：CS_STOPCHARGE，停车充电; 2：CS_RUNCHARGE，运行充电;
    3：CS_NOCHARGE，未充电; 4：CS_CHARGEFINISH，充电完成*/
    if((gl20_inf) && (gl20_inf->vehicle.info[GL20_VINF_CHARGESTS]))
    {
        unsigned  tmp = dbc_getsig(gl20_inf->vehicle.info[GL20_VINF_CHARGESTS])->ltsp_val;
        return gl20_inf->vehicle.chargests_tbl[tmp] ? gl20_inf->vehicle.chargests_tbl[tmp] : 3;
    }
    else return 3;
}

unsigned gl20_data_get_proximityUnlock_st(void)
{
    /*0x0:No request; 0x1:OFF; 0x2:ON; 0x3:reserve 事件性报文*/
    if((gl20_inf) && (gl20_inf->climat.info[GL20_CLIMATE_PROXIMITYUNLOCK]))
    {
        unsigned  tmp = (unsigned)dbc_getsig(gl20_inf->climat.info[GL20_CLIMATE_PROXIMITYUNLOCK])->hold_val;
        return tmp;
    }
    else return 0;
}

unsigned gl20_data_get_leftLock_st(void)
{
    /*0x0:No request; 0x1:OFF; 0x2:ON; 0x3:reserve 事件性报文*/
    if((gl20_inf) && (gl20_inf->climat.info[GL20_CLIMATE_LEFTLOCK]))
    {
        unsigned  tmp = (unsigned)dbc_getsig(gl20_inf->climat.info[GL20_CLIMATE_LEFTLOCK])->hold_val;
        return tmp;
    }
    else return 0;
}

unsigned gl20_data_get_Door1Lock_st(void)
{
    /*0x0:Unlock; 0x1:Lock; 0x2:Error; 0x3:Invalid 主驾车门门锁*/
    if((gl20_inf) && (gl20_inf->driveSafe.info[GL20_DRIVSAFEINF_DLKDOOR]))
    {
        unsigned  tmp = (unsigned)dbc_getsig(gl20_inf->driveSafe.info[GL20_DRIVSAFEINF_DLKDOOR])->hold_val;
        return tmp;
    }
    else return 3;
}

unsigned gl20_data_get_Door2Lock_st(void)
{
    /*0x0:Unlock; 0x1:Lock; 0x2:Error; 0x3:Invalid 副驾车门门锁*/
    if((gl20_inf) && (gl20_inf->driveSafe.info[GL20_DRIVSAFEINF_PLKDOOR]))
    {
        unsigned  tmp = (unsigned)dbc_getsig(gl20_inf->driveSafe.info[GL20_DRIVSAFEINF_PLKDOOR])->hold_val;
        return tmp;
    }
    else return 3;
}

unsigned gl20_data_get_ptready(void)
{  
	unsigned tmp = 0;
    if(!gl20_inf)return 0;
    tmp = (unsigned)dbc_getsig(gl20_inf->elevehicle.info[GL20_ELEVEHICLE_PTREADY])->curr_val;
    return gl20_inf->elevehicle.ptready_tbl[tmp] ? gl20_inf->elevehicle.ptready_tbl[tmp] : 0x0;
}


unsigned gl20_data_get_engspeed(void)
{  
	unsigned tmp = 0;
    if(!gl20_inf)return 0;
    if (gl20_inf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGSPEED])
    {
         tmp = (unsigned)dbc_getsig(gl20_inf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGSPEED])->curr_val;
    }
    return tmp;
}

unsigned gl20_data_get_charge_st_msgid(void)
{
    if(!gl20_inf)return 0;
    return  gl20_inf->vehicle.info[GL20_VINF_CHARGESTS] ?
                  dbc_getmsgcan_id(gl20_inf->vehicle.info[GL20_VINF_CHARGESTS]) : 0;
}
unsigned gl20_data_get_remote_sig(void)
{
    if(!gl20_inf)return 0;
    return  gl20_inf->remote_sig.info[GL20_INFO_CGW_Diag_INFO] ?
                  dbc_getsig(gl20_inf->remote_sig.info[GL20_INFO_CGW_Diag_INFO])->curr_val: 0;
}


int gl20_emmc_st_notify_func(uint8_t stat)
{
    static uint8_t read_enable = 1;

    if(stat == EMMC_ST_OK )
    {
        INFOR("gl20 emmc is ok");
        if(read_enable)
        {
			GL20_CACHE_LOCK();
		    gl20_cache_load_info(&gl20_index_r, &gl20_index_w);
			GL20_CACHE_UNLOCK(); 

            read_enable = 0;
        }
        gl20_emmc_status_set(1);
    }
    else 
    {
        ERROR("gl20 emmc is not ok");
        gl20_emmc_status_set(0);
    }
	return 0;
}



int gl20_data_init(void)
{
    int ret = 0;
    gl20_infmem[0].next = gl20_infmem + 1;
    gl20_infmem[1].next = gl20_infmem;
    gl20_inf = NULL;
    gl20_cache_size = (1 << 18);

    gl20_datintv = (!gl20_datintv) ? 10 : gl20_datintv;

    ret |= pthread_mutex_init(&gl20_datmtx, NULL);
    ret |= pthread_mutex_init(&gl20_cache_mtx, NULL);
	ret |= pthread_mutex_init(&gl20_emmcst_mtx,NULL);
    ret |= gl20_notification_data_init();
	ret |= gl20_minute_status_data_init();
	ret |= gl20_powerst_data_init();
    // ret |= gl20_funconfig_data_init();
    
    gl20_set_confitem_flag(1);
    gl20_data_clear_report();
	gl20_emmc_status_set(0);

    if(!ret)INIT_INFO("gl20 data init ok");
    return ret;
}


void set_power_mode(void)
{
    gl20_info_t *gl20_info = get_gl20_info(); 
    static unsigned flag = 0;
    if ((gl20_info == NULL) || !gl20_info->elevehicle.info[GL20_ELEVEHICLE_CHARGEHVSTS])
    {
        return;
    }

    int32_t tmp = dbc_getsig(gl20_info->elevehicle.info[GL20_ELEVEHICLE_CHARGEHVSTS])->curr_val;
    if (flag != tmp)
    {
        flag = tmp;
        if (!param_set_by_id_u64(PARAM_POWER_MODE, (uint64_t)gl20_info->elevehicle.chargehvsts_tbl[tmp]-1, 1))
        {
            INFOR("DHU_ECALL trip:(%lf)",tmp);
        }
        else 
        {
            ERROR("DHU_ECALL triggered");
        }
    }
}


static int shcmd_gl20clrcache(unsigned argc, const char **argv)
{
    sh_print("Clear GL20 cache data\n");
    GL20_CACHE_LOCK();
    gl20_index_r = 0;
    gl20_index_w = 0;
    gl20_cache_save_info(gl20_index_r, gl20_index_w);
    GL20_CACHE_UNLOCK();
    sh_leave(0);
}
DECLARE_SHCMD(gl20clrcache,
    "clear GL20 cahche info.",
    "Usage: gl20clrcache \n");

static int shcmd_gl20dumpcache(unsigned argc, const char **argv)
{
    int realtm_cnt = 0, delay_cnt = 0, free_cnt = 0 ,trans_cnt = 0;
    
    GL20_CACHE_LOCK();
    if (gl20_index_w == gl20_index_r)
    {
        sh_print("cache file is empty!\n");
    }
    else if (gl20_index_w > gl20_index_r)
    {
        sh_print("cache file package count:%d\n", gl20_index_w - gl20_index_r);
    }
    else if (gl20_index_w < gl20_index_r)
    {
        sh_print("cache file package count:%d\n", (gl20_cache_size + gl20_index_w - gl20_index_r));
    }
    GL20_CACHE_UNLOCK();

    GL20_DAT_LOCK();
    realtm_cnt = list_count(&gl20_realtm_lst);
    delay_cnt = list_count(&gl20_delay_lst);
    free_cnt = list_count(&gl20_free_lst);
    trans_cnt = list_count(&gl20_trans_lst);
    GL20_DAT_UNLOCK();

    sh_print(
          "The data package in local RAM:\n\trealtm_lst count:%d\n\tdelay_lst count:%d\n\tfree_lst count:%d\n\ttrans_lst count:%d\n\ttotal count:%d\n", \
          realtm_cnt,
          delay_cnt, 
          free_cnt,
          trans_cnt,
          realtm_cnt + delay_cnt + trans_cnt);

    sh_leave(0);
}
DECLARE_SHCMD(gl20dumpcache,
    "dump GL20 cache info.",
    "Usage: gl20dumpcache \n");



static void gl20_data_time_show(void)
{
    unsigned time_s, time_ms;
    unsigned timestamp;
    int64_t timestamp_s;
    int64_t timestamp_ms;
	int64_t linux_ms;

	/*取相对时间戳 单位:S*/
	timestamp =  can_time(gl20_can_tag);
	sh_print(" can_timestamp: %d, time: %s\r\n",timestamp,RTC_STR(timestamp));
	
	/*取相对时间戳 s、ms*/
	rtc_gettime(&time_s, &time_ms);
	sh_print(" rtc_gettime_s: %d, time: %s, time_ms: %d\r\n",time_s,RTC_STR(time_s),time_ms);

	/*取得绝对时间戳 单位:S*/
	timestamp_s = rtc_time2sec(time_s) + UnixSec_20000101;
	sh_print(" abtimestamp_s: %"PRId64" S\r\n",timestamp_s);
	
	/*取得绝对时间戳 单位:MS*/
 	timestamp_ms = (1000 * timestamp_s) + (time_ms % 1000);
	sh_print("abtimestamp_ms: %"PRId64" MS\r\n",timestamp_ms);

	linux_ms= get_timestamp_ms();
	sh_print("      linux_ms: %"PRId64" MS\r\n",linux_ms );
}


static int shcmd_gl20showtime(unsigned argc, const char **argv)
{
    sh_print("gl20showtime\n");
    gl20_data_time_show();
    sh_leave(0);
}
DECLARE_SHCMD(gl20showtime,
    "gl20 show time",
    "Usage: gl20time \n");


static void gl20_trigger_test(void)
{
	if(gl20_inf)
	{
		gl20_inf->trigger.triflag = 1;
		sh_print("trigger_status set 1\n");
	}
    return;
}


static int
shcmd_trigger_status_test(unsigned argc, const char **argv)
{
     sh_print("trigger_status test\n");
     gl20_trigger_test();
     sh_leave(0);
}

DECLARE_SHCMD(trigger_status_test,
        "set trigger",
        "Usage:trigger status\n"
        "<gl20 trigger status\n");
