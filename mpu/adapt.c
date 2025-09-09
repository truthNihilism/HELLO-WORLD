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
#include "internal_signals.h"
static uint32_t  dbc_usrflags;
//-----------------------------------------------//dev
int st_get(ST_DEF_ITEM_ID id, unsigned char *data, unsigned int *len)
{
    switch(id)
    {
        case ST_ITEM_KL15_SIG:
        {
            if(data)
            {
                *data = internal_sig_get_on();
            }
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
    return internal_sig_get_on();
}

uint8_t  dev_get_KL75_signal(void)
{
    return internal_sig_get_acc();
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
    uint32_t ret = (uint32_t)dbc_usrflags + 1;
    dbc_usrflags |=  ret;
    return ret;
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
    // for(int i=0; i < GNSS_UPLOAD_SATELLITE_NUM_MAX ;i++)
    // {
    //     INFOR("(%d),%d,%d",i,gnss_info_p->slte_list[i].slte_num,gnss_info_p->slte_list[i].cn_val);
    // }
    memcpy((char *)&glDataPosition, (char *)gnss_info_p, sizeof(GNSS_DATA));
    // INFOR("visnum:%d cn:%d slte:%d",glDataPosition.visisatellitenum,glDataPosition.slte_list[0].cn_val,glDataPosition.slte_list[0].slte_num);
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
        gps_data->visisatellitenum = glDataPosition.visisatellitenum;
        // memcpy(gps_data->slte_list,glDataPosition.slte_list,sizeof(glDataPosition.slte_list));
        for(int i=0; i < GNSS_UPLOAD_SATELLITE_NUM_MAX ;i++)
        {
            // INFOR("GNSS-1 (%d),%d,%d",i,glDataPosition.slte_list[i].slte_num,glDataPosition.slte_list[i].cn_val);
            gps_data->slte_list[i].slte_num = glDataPosition.slte_list[i].slte_num;
            gps_data->slte_list[i].cn_val = glDataPosition.slte_list[i].cn_val;
        }
        gps_data->stateUsed = glDataPosition.stateUsed;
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
    char ft_part_no[14];
    param_get_by_id_string(PARA_CFG_PART_NUMBER, ft_part_no, sizeof(ft_part_no));
    if(0 == strncmp(ft_part_no,"L579400000001",strlen("L579400000001"))){
        return L579400000001;
    }
    return L579400000001;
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

#ifdef FOTON_POWERON_DIAG
void uds_hold_client(int en){}
int uds_clr_client(void){return 0;}
void dev_diag_dtc_current_status(unsigned char* buf){}
#else
int tsp_get_data_bluetooth(unsigned char*buff,unsigned int did){return 1;}
#endif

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

int gps_atgm_get_hwinfo( char* buff ,int buff_len )
{
    int info_len = 0;
    if( buff == NULL)
    {
        return 0;
    }
    char gps_hwinfo[20];
    memset(gps_hwinfo, 0, sizeof(gps_hwinfo));
    if(param_get_by_id_string(PARA_CFG_ID_GPS_HW_VERINFO, gps_hwinfo, sizeof(gps_hwinfo) - 1))
    {
        WARNN("Fail to get gps_hwinfo from configfile");
        return -1;
    }
    info_len = strlen( gps_hwinfo );

    memcpy( buff , gps_hwinfo , info_len );

    return info_len;
}

int gps_atgm_get_serial(char* buff,int buff_len)
{
    int info_len = 0;
    char gps_hwserial[20];

    if( buff == NULL)
    {
        return 0;
    }

    memset(gps_hwserial, 0, sizeof(gps_hwserial));
    if(param_get_by_id_string(PARA_CFG_ID_GPS_HW_SERIAL, gps_hwserial, sizeof(gps_hwserial) - 1))
    {
        WARNN("Fail to get gps_hwserial from configfile");
        return -1;
    }
    info_len = strlen( gps_hwserial );

    memcpy( buff , gps_hwserial , info_len );

    return info_len;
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
