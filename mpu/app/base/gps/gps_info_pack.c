#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <pthread.h>
#include "com_app_def.h"
#include "rds.h"
#include "timer.h"
#include "gps_api.h"
#include "gps_decode.h"
#include "gps_dev.h"
#include "dev_time.h"
#include "dir.h"
#include "shell_api.h"
#include "../dev/dev_mcu_para.h"
#include "gps_info_pack.h"

#define GPS_CACHE_PATH "/mnt/sdcard/gpscache/"

unsigned char load_success_flag = 0;
static uint8_t gps_emmc_status_ok = 0;
static pthread_mutex_t gps_emmcmtx = PTHREAD_MUTEX_INITIALIZER;
#define GPSEMMC_LOCK()          pthread_mutex_lock(&gps_emmcmtx)
#define GPSEMMC_UNLOCK()        pthread_mutex_unlock(&gps_emmcmtx)
static pthread_mutex_t gps_savemtx = PTHREAD_MUTEX_INITIALIZER;
#define GPSDAT_LOCK()          pthread_mutex_lock(&gps_savemtx)
#define GPSDAT_UNLOCK()        pthread_mutex_unlock(&gps_savemtx)


void gps_emmc_status_set(uint8_t st)
{
    GPSEMMC_LOCK();
    gps_emmc_status_ok = st;
    GPSEMMC_UNLOCK();
}

uint8_t gps_emmc_status_get(void)
{
    uint8_t  tmp;
    GPSEMMC_LOCK();
    tmp = gps_emmc_status_ok;
    GPSEMMC_UNLOCK();
    return tmp ;
}

static uint32_t get_gpsconv(double dddmm)
{
    int deg;
    double min;

    deg = dddmm / 100.0;
    min = dddmm - deg * 100;

    return (uint32_t)((deg + min / 60 + 0.5E-6) * 1000000);
}

int gps_emmc_status_callback(DIAG_EMMC_STATUS status)
{
    if(status > DIAG_EMMC_FORMATTING)
    {
          return -1;
    }
    if(status == DIAG_EMMC_OK )
    {
         gps_emmc_status_set(1);
        if(2 != gps_get_fix_status())
        {
            GPS_DATA gps_info;
            uint8_t buff[128];
            unsigned short len = sizeof(buff);
            uint32_t  longitudeBak = 0;
            uint32_t  latitudeBak  = 0;
            if( gps_cache_load_data(buff,&len))
            {
                log_i(LOG_GPS,"load gps data failed!");
            }
            else
            {
                memcpy(&gps_info,buff,len);
                gps_update_snap_by_rmc(&gps_info);
                longitudeBak = get_gpsconv(gps_info.longitude);
                latitudeBak = get_gpsconv(gps_info.latitude);
                log_o(LOG_GPS,"save_gps_to_flash longitudeBak = %d",longitudeBak);
                log_o(LOG_GPS,"save_gps_to_flash latitudeBak = %d",latitudeBak);
                load_success_flag = 1;
            }
        }
        else
        {
            load_success_flag = 1;
        }
        
        log_o(LOG_GPS, "gps emmc is ok");
    }
    else 
    {
        log_o(LOG_GPS, "gps emmc is not ok");
        gps_emmc_status_set(0);
    }
    return 0;
}

/****************************************************************
 * function:     gps_cache_check_sum
 * description:  calculate checksum
 * input:        data,
 *               len,data len
 * output:       none
 * return:       int,checksum
 ****************************************************************/
static int gps_cache_check_sum(uint8_t *data, int len)
{
    uint8_t cs = 0;

    while (len--)
    {
        cs ^= *data++;
    }

    return cs;
}

/****************************************************************
 * function:     gps_cache_read
 * description:  data cache read
 * input:        fd,file descriptor
 *               len,read data len
 * output:       buf
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
int gps_cache_read(int fd, uint8_t *buf, int len)
{
    int rlen = 0;

    while (rlen < len)
    {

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
/****************************************************************
 * function:     gps_cache_load_data
 * description:  load data cache information
 * input:        none
 * output:       gps_data: gps data struct
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
int gps_cache_load_data(uint8_t * data , unsigned short *data_len)
{
    int fd;
    uint8_t buff[256];
    unsigned int buff_len = 3 + sizeof(GPS_DATA);

    
    if(load_success_flag)
    {
        log_i(LOG_GPS, "gps_cache_load_data load_success_flag is 1.");
        return -1;
    }

    if(!gps_emmc_status_get())
    {
        log_o(LOG_GPS, "gps_emmc_status is not ok");
        return 1;
    }

    if(!dir_exists(GPS_CACHE_PATH))
    {
        log_o(LOG_GPS,"gps cache dir not exists!");
        return -1;
    }

    GPSDAT_LOCK();
    if ((fd = open(GPS_CACHE_PATH"gps_data", O_RDONLY)) < 0)
    {
        log_o(LOG_GPS,"open cache_info fail");
        GPSDAT_UNLOCK();
        return -2;
    }

    if (gps_cache_read(fd, buff, buff_len) != buff_len )
    {
        log_o(LOG_GPS,"read cache_info fail");
        close(fd);
        GPSDAT_UNLOCK();
        return -3;
    }

    * data_len = ((buff[0] << 8) | buff[1]);
    if(buff[2] == gps_cache_check_sum( buff+3 , (* data_len) ))
    {
        memcpy(data,buff+3,(* data_len));
    }
    else
    {
        log_o(LOG_GPS,"read gps cache file data crc verify failed!");
    }

    load_success_flag = 1;
    close(fd);
    //log_e(LOG_GPS,"read gps cache file success!");
    GPSDAT_UNLOCK();
    return 0;
}

/****************************************************************
 * function:     gps_cache_write
 * description:  write data to cache
 * input:        fd,file descriptor
 *               buf,
 *               len,write data len
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int gps_cache_write(int fd, uint8_t *buf, int len)
{
    int wlen = 0;

    while (wlen < len)
    {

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


/****************************************************************
 * function:     gps_cache_save
 * description:  save gps packages data to cache file
 * input:        gps_data: gps data struct
 *               len :struct data len
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
int gps_cache_save(uint8_t * data,unsigned short len)
{
    int fd;
    uint8_t buff[256];
    unsigned int buff_len = 0;
    if(!gps_emmc_status_get())
    {
        log_i(LOG_GPS, "gps_emmc_status is not ok");
        return 1;
    }
    /* create dir */
    if (dir_exists(GPS_CACHE_PATH) == 0 &&
        dir_make_path(GPS_CACHE_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_o(LOG_GPS,"open gps cache path fail, reset");
        return -1;
    }

    GPSDAT_LOCK();
    if ((fd = open(GPS_CACHE_PATH"gps_data", O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_o(LOG_GPS,"open gps cache_data fail, reset");
        GPSDAT_UNLOCK();
        return -2;
    }

    buff[buff_len++] = len >> 8;
    buff[buff_len++] = len ;
    buff[buff_len++] = gps_cache_check_sum(data , len) ;

    if((data == NULL) || (!memcmp(buff+buff_len,data,sizeof(GPS_DATA)))||
    ((sizeof(buff)-buff_len) < len))
    {
        log_o(LOG_GPS,"can not memcpy,memcpy memory error");
        GPSDAT_UNLOCK();
        return -4;
    }

    memcpy(buff+buff_len,data,len);
    buff_len += len;

    if (gps_cache_write(fd, buff, buff_len) != buff_len)
    {
        log_o(LOG_GPS,"write cache_info fail");
        close(fd);
        GPSDAT_UNLOCK();
        return -3;
    }

    close(fd);
    GPSDAT_UNLOCK();
    return 0;
}


unsigned int get_gps_data(unsigned char *buf , unsigned char res)
{
    uint32_t len = 0;
    GPS_DATA gpsdata;
    uint32_t  longitudeBak = 0;
    uint32_t  latitudeBak  = 0;
    uint8_t buff[128];
    unsigned short lon = sizeof(buff);

    gps_get_snap(&gpsdata);

    if(gps_get_fix_status() == 2)                                                   //æœ‰æ•ˆå®šä½
    {
        buf[len++]   = (gpsdata.is_north ? 0 : 0x02) | (gpsdata.is_east ? 0 : 0x04);
    }
    else                                                        //æ— æ•ˆå®šä½
    {
         if((gpsdata.longitude != 0) && (gpsdata.latitude != 0))
         {

         }
         else if(!gps_cache_load_data(buff,&lon))//æœ¬åœ°ç»çº¬åº¦ä¸º0ï¼Œä»ŽEMMCä¸­è¯»å–GPSæ•°æ®
         {
             memcpy(&gpsdata,buff,lon);
             gps_update_snap_by_rmc(&gpsdata);      //æ•°æ®æœ‰æ•ˆè·Ÿæ–°åˆ°å®žæ—¶æ•°æ®gps_snapä¸?
         }

        if((res) && ((gpsdata.longitude != 0) && (gpsdata.latitude != 0)))
        { //å¤–éƒ¨ä¸šåŠ¡éœ€è¦å¼ºåˆ¶ä¸ŠæŠ¥å®šä½æœ‰æ•ˆçŠ¶æ€ï¼Œ    
            buf[len++]   = (gpsdata.is_north ? 0 : 0x02) | (gpsdata.is_east ? 0 : 0x04);
        }
        else
        {
            buf[len++]   = 0x1;
        }
    }
    
    if((gpsdata.longitude != 0) && (gpsdata.latitude != 0))
    {
        longitudeBak = get_gpsconv(gpsdata.longitude);
        latitudeBak = get_gpsconv(gpsdata.latitude);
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

int get_gps_data_valid( unsigned int* longitude , unsigned int* latitude )
{
    if( longitude == NULL || latitude == NULL)
    {
        log_e( LOG_FOTON , "Input parameter is NULL");
        return 1;
    }

    if ( *longitude != 0 && *latitude != 0)
    {
        return 1;
    }
    
    GPS_DATA gpsdata;
    uint8_t buff[128];
    unsigned short lon = sizeof(buff);
    if ( !gps_cache_load_data(buff,&lon))
    {
        memcpy(&gpsdata,buff,lon);
        gps_update_snap_by_rmc(&gpsdata);
        if ( gpsdata.latitude != 0 && gpsdata.longitude != 0)
        {
            *longitude = gpsdata.longitude;
            *latitude = gpsdata.latitude;
        }
    }
    return 0;
}

int gps_data_struct_back(GPS_DATA* gpsdata , int len )
{
    if( gpsdata == NULL || len < sizeof(GPS_DATA))
    {
        log_e( LOG_GPS , "Input Gpsdata is NULL or len invlid : %d" , len);
        return -1;
    }
    uint8_t buff[128];
    unsigned short lon = sizeof(buff);
    if (!gps_cache_load_data(buff,&lon))
    {
        memcpy(gpsdata,buff,lon);
        gps_update_snap_by_rmc(gpsdata);
    }
    return 0;
}

int gpsdata_save_to_falsh()
{
    GPS_DATA gpsinfo;
    uint32_t  longitudeBak = 0;
    uint32_t  latitudeBak  = 0;
    unsigned int ret = 0;

    gps_get_snap(&gpsinfo);
    longitudeBak = get_gpsconv(gpsinfo.longitude);
    latitudeBak = get_gpsconv(gpsinfo.latitude);
    if((longitudeBak == 0) && (latitudeBak == 0))
    {
        log_o(LOG_GPS,"no gpsinfo when power off");
    }
    else
    {       
        ret = gps_cache_save((uint8_t *)&gpsinfo,sizeof(GPS_DATA));
        if(ret)
        {
            log_o(LOG_GPS,"power off save gpsinfo error");
            return -1;
        }
        log_o(LOG_GPS,"save_gps_to_flash longitudeBak = %d",longitudeBak);
        log_o(LOG_GPS,"save_gps_to_flash latitudeBak = %d",latitudeBak);
    }
    return 0;
}

