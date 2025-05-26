#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <stdio.h>
#include <stdbool.h>
#include <sys/types.h>
#include <assert.h>
#include <ctype.h>
#include "dev_api.h"
#include "can_api.h"
#include "scom_msg_def.h"
#include "gps_api.h"
#include "emmc.h"
#include "foton.h"
#include "dev.h"

//-----------------------------------------------//dev
int st_get(ST_DEF_ITEM_ID id, unsigned char *data, unsigned int *len)
{
    switch(id)
    {
        case ST_ITEM_KL15_SIG:
        {
            #if 0
            //gl20_data_get_power_st
            unsigned tmp = POWER_OFF;    
            if (trip_inf && trip_inf->info[TRIP_POWERMODE])
            {
                tmp =  dbc_getsig(trip_inf->info[TRIP_POWERMODE])->curr_val;
            }
            
            return tmp;
            #else
            if(data)
            {
                *data = 1;
            }
            #endif
        }
        break;

        default:
        break;
    }

    return 0;
}

int st_set(ST_DEF_ITEM_ID id, unsigned char *data, unsigned int len)
{

    return 0;
}

uint16_t dev_get_power_voltage(void)
{
	//TODO
    return 1;
}

uint8_t  dev_get_KL15_signal(void)
{
	//TODO
    return 1;
}

uint8_t  dev_get_KL75_signal(void)
{
	//TODO
    return 0;
}

uint8_t dev_get_slow_chg_signal(void)
{
	//TODO
    return 0;
}

uint8_t dev_get_quick_chg_signal(void)
{
	//TODO
    return 0;
}

uint16_t dev_get_wakeup_src(void)
{
	//TODO
    return 0;
}

void dbc_set_signal_flag(int id, int flags)
{
	//TODO
}

//-----------------------------------------------dbc
void dbc_clr_signal_flag(int id, int flags)
{
	//TODO
}

int dbc_test_signal_flag(int id, int flags, int and)
{
	//TODO
    return 0;
}
double dbc_get_signal_lastval(int id)
{
    return 0;
}
int dbc_request_flag(void)
{
    return 0;
}
int dbc_register_callback(can_cb_t cb)
{
    return 0;
}
//-----------------------------------------------scom
int scom_tl_send_frame(unsigned char msg_type, unsigned char frame_type,
                       unsigned short frame_no,
                       unsigned char *data, unsigned int len)
{

    return 0;
}

int scom_forward_msg(unsigned short receiver, unsigned int msg_id, unsigned char *msg,
                     unsigned int len)
{
    return 0;
}              

int scom_tl_reg_proc_fun(SCOM_TL_CHAN chn, scom_msg_proc_fun proc_fun)
{
    return 0;
}
//-----------------------------------------------gps
GNSS_DATA glDataPosition;
static pthread_mutex_t gps_info_mtx = PTHREAD_MUTEX_INITIALIZER;
void gl_data_update_gnss(GNSS_DATA *gnss_info_p)
{
    if(!gnss_info_p)return;

    pthread_mutex_lock(&gps_info_mtx);
    memcpy((char *)&glDataPosition, (char *)gnss_info_p, sizeof(GNSS_DATA));
    pthread_mutex_unlock(&gps_info_mtx);
    return;
}
unsigned int gps_get_fix_status(void)
{
#if 0
    unsigned int status;

    pthread_mutex_lock(&gps_dev_mutex);
    status = gps_fix_status;
    pthread_mutex_unlock(&gps_dev_mutex);

    return status;
#else
    if(glDataPosition.isValid)
    {
        return GPS_FIX;
    }

    return GPS_UNFIX;
#endif
}
void gps_get_snap(GPS_DATA *gps_data)
{
    pthread_mutex_lock(&gps_info_mtx);
    if(glDataPosition.isValid)
    {
        gps_data->is_east = glDataPosition.is_east;
        gps_data->is_north = glDataPosition.is_north;
        gps_data->longitude = glDataPosition.longitude;
        gps_data->latitude = glDataPosition.latitude;
        gps_data->altitude = 0;
        gps_data->knots = glDataPosition.knots;
        gps_data->direction = glDataPosition.direction;
    }
    pthread_mutex_unlock(&gps_info_mtx);
}



//-----------------------------------------------diag
int dev_diag_get_emmc_status(void)
{
    uint8_t emmcSt = emmc_st();

    if( emmcSt == EMMC_ST_OK )
    {
        return DIAG_EMMC_OK;
    }

    return DIAG_EMMC_UNKNOWN;
}

DEV_PART_NO dev_get_part_no(void)
{
    return 0;
}

void pwdg_feed(unsigned short mid)
{
#ifdef FUNC_CAR_38
    if ((mid < MPU_MIN_MID) || (mid > MPU_MAX_MID))
    {
        log_e(LOG_MID, "para error, mid:0x%04x", mid);
        return;
    }

    pthread_mutex_lock(&wdg_mutex);
    wdg_food = wdg_food | (1 << MID_TO_INDEX(mid));
    pthread_mutex_unlock(&wdg_mutex);
#endif
}

int tsp_get_data_bluetooth(unsigned char*buff,unsigned int did)
{
#if 1
    unsigned char buf_len = 0;   //len size
    buff[0] = buf_len;
    //TODO
    return(1+buf_len);
#else
    if(buff == NULL)
    {
        log_e(LOG_POWERON_DIAG,"Input Buff Error");
        return -1;
    }

    if(did < BT_KEY_HWDEVICESN || did >= BT_KEY_DID_MAX)
    {
        log_e(LOG_POWERON_DIAG,"invalid did 0x%04x",did);
        return -1;
    }

    int i = did - 0x4001;
    unsigned char length = 0;
    const unsigned char len_table[BT_KEY_DIAG_NUM] ={0, 0, 0, 0, 0, 0}; //constant length

    length = bluetooth_table[i].diag_length?(bluetooth_table[i].diag_length):len_table[i];
    buff[0] = length;
    if(buff[0])
    {
    	memcpy(buff+1 , bluetooth_table[i].diag_data , length);
    }
    length+=1;

    log_i(LOG_POWERON_DIAG , "did 0x%04x length %d" ,did,length);
    return length;
#endif
}
//-----------------------------------------------can
static int64_t rtc_get_second(void)
{
    unsigned time_s, time_ms;
    int64_t timestamp_s;

    rtc_gettime(&time_s, &time_ms);
    timestamp_s = rtc_time2sec(time_s) + UnixSec_20000101;
    return timestamp_s;
}

int can_get_time(uint32_t uptime, RTCTIME *time)
{
    uint32_t lbase;
    struct tm *ltime;
    lbase = rtc_get_second();
    ltime = localtime((time_t *)&lbase);
    time->year = ltime->tm_year + 1900;
    time->mon  = ltime->tm_mon + 1;
    time->mday = ltime->tm_mday;
    time->hour = ltime->tm_hour;
    time->min  = ltime->tm_min;
    time->sec  = ltime->tm_sec;

    return 0;
}

int gps_atgm_get_serial(char* buff,int buff_len)
{
    //TODO
    return 0;
}

int gps_atgm_get_hwinfo( char* buff ,int buff_len )
{
    //TODO
    return 0;
}


//贴片SIM卡号码，例如：BCD码“01 23 45 67 89 01 23”表示手机号码“1234567890123”
int string2bcd(char *strDigitData, int strDigitDataLen, unsigned char *pcBCDBuf, int iBCDBufLen)
{
    int  iPosFlag = 0;

    if (strDigitData==NULL || pcBCDBuf==NULL)
    {
        printf("String2BCD: strDigitData==NULL || pcBCDBuf==NULL!\n");
        return -1;
    }
	
    if (strDigitDataLen > 2 * iBCDBufLen)
    {
        printf("String2BCD: strDigitDataLen(%d) > 2 * iBCDBufLen(%d)!\n", strDigitDataLen, iBCDBufLen);
        return -1;
    }

	//12345  strDigitDataLen=5     iPosFlag=4        01 23 45
	//123456 strDigitDataLen=6     iPosFlag=5        12 34 56
    for (iPosFlag = strDigitDataLen-1; iPosFlag >= 0 ; iPosFlag-=2)
    {
        if (!isdigit(strDigitData[iPosFlag]))
        {
            printf("String2BCD: strDigitData[%d] is not digit!\n", iPosFlag);
            return -2;
        }

		if ((iPosFlag - 1 < 0))
	   	{
		   pcBCDBuf[iPosFlag / 2] = strDigitData[iPosFlag] - '0';
		   break;
	   	}

		
        pcBCDBuf[iPosFlag / 2] = strDigitData[iPosFlag-1] - '0';
		pcBCDBuf[iPosFlag / 2] <<= 4;

   
        if (!isdigit(strDigitData[iPosFlag]))
        {
            printf("String2BCD: isdigit(strDigitData[%d] is not digit!\n", iPosFlag);
            return -2;
        }
        pcBCDBuf[iPosFlag / 2] += strDigitData[iPosFlag] - '0';
		
    }
    
    return 0;
}
