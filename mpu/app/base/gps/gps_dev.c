/****************************************************************
 file:         gps_dev.c
 description:  the header file of ota upgrade manager implemention
 date:         2016/12/01
 author        Wuhan Intest Electronic Technology,Co.,Ltd,
 liuzhongwen
 ****************************************************************/
#include <termios.h>
#include "com_app_def.h"
#include "mid_def.h"
#include "log.h"
#include "ubx_cfg.h"
#include "gps_api.h"
#include "gps_dev.h"
#include "gps_decode.h"
#include "timer.h"
#include "ql_uart.h"
#include "dev_rw.h"
#include "pm_api.h"
#include "gpio.h"
#include "shell_api.h"
#include "at_api.h"
#include "cfg_api.h"
#include "gps_atgm.h"
#include "tcom_api.h"

static GPS_DEV gps_dev;
static unsigned char gps_fix_status = GPS_UNCONNECTED;
static pthread_mutex_t gps_dev_mutex;
static pthread_mutex_t gps_origin_data_mutex;

/* gps type */
static GPS_TYPE m_gps_type = GNSS_EXTERNAL;

typedef struct
{
    char gpsdata[7192];
    int len;
}gps_origin_data_t;

/**************************************/
typedef struct
{
    char gpsrmc[300];
    int len;
}gps_origin_data_rmc_t;

typedef struct
{
    char gpsgsa[300];
    int len;
}gps_origin_data_gsa_t;

gps_origin_data_rmc_t gps_origin_data_rmc;
gps_origin_data_gsa_t gps_origin_data_gsa;

int gps_origin_data_save_rmc(unsigned char* rmc , int length)
{
    char RMC[300]={0};
    #if 0
    if(sizeof(RMC) <= strlen(RMC))
    {
        log_e(LOG_GPS,"GPSSTR len error: %u", strlen(RMC));
        memset(RMC,0,sizeof(RMC));
        return;
    }
    #endif
    if((strlen((const char *)rmc) + 2) > 300 )
    {
        log_e( LOG_TSPHU , "gsa data len %d",strlen((const char *)rmc));
        return -1;
    }
    strcat(RMC,(const char *)rmc);
    strcat(RMC,"\r\n");
    //log_i( LOG_TSPHU , "RMC ->  %s",RMC);
    //log_hex_dump(LOG_TSPHU, (unsigned char*)RMC, strlen((const char*)RMC));
    memset( &gps_origin_data_rmc , 0 , sizeof(gps_origin_data_rmc_t));
    gps_origin_data_rmc.len = strlen(RMC);
    memcpy( gps_origin_data_rmc.gpsrmc , RMC ,gps_origin_data_rmc.len);
    
    return 0;
}

int gps_origin_data_save_gsa(unsigned char* gsa , int length)
{
    char GSA[300] = {0};
    #if 0
    if(sizeof(GSV) <= strlen(GSV))
    {
        log_e(LOG_GPS,"GPSSTR len error: %u", strlen((const char*)GSV));
        memset(GSV,0,sizeof(GSV));
        return;
    }
    #endif

    if((strlen((const char *)gsa) + 2) > 300 )
    {
        log_e( LOG_TSPHU , "gsa data len %d",strlen((const char *)gsa));
        return -1;
    }

    strcat(GSA,(const char *)gsa);
    strcat(GSA,"\r\n");

    //log_i( LOG_TSPHU , "gsv ->  %s",GSV);
    //log_hex_dump(LOG_TSPHU, (unsigned char*)GSA, strlen((const char*)GSA));
    memset( &gps_origin_data_gsa , 0 , sizeof(gps_origin_data_gsa_t));
    gps_origin_data_gsa.len = strlen((const char*)GSA);
    memcpy( gps_origin_data_gsa.gpsgsa , GSA ,gps_origin_data_gsa.len);

    return 0;
}

/**************************************/

gps_origin_data_t gps_origin_data;

static unsigned char ubx_init_tbl[] =
{
    UBX_CFG_RATE_1HZ,
    UBX_CFG_NAV5,
    UBX_CFG_MSG_GSV_OFF,
    UBX_CFG_MSG_GSA_OFF,
    //UBX_CFG_MSG_GLL_OFF,  // don't disable gngll, avoid the bug of UART2 receiving data exception.
    UBX_CFG_MSG_VTG_OFF,
};

/****************************************************************
 function:       gps_sleep_available
 description:    check at module can enter into sleep mode
 input:          none
 output:         none
 return:         1 indicates module can sleep
                 0 indicates module can not sleep
 *****************************************************************/
int gps_sleep_available(PM_EVT_ID id)
{
    return 1;
}


int gps_dev_hw_change(CFG_PARA_ITEM_ID id, unsigned char *old_para, unsigned char *new_para, unsigned int len)
{
    if( new_para == NULL || old_para == NULL )
    {
        return -1;
    }

    TCOM_MSG_HEADER msg;

    if( CFG_ITEM_GPS_HARDWARE_STATUS != id )
    {
        log_e( LOG_GPS , "error ID : %d" , id);
        return 0;
    }

    if( *old_para == *new_para )
    {
        log_o(LOG_GPS, "dev hw ver not changed!");
        return 0;
    }
    else
    {
        log_o(LOG_GPS, "dev hw ver is changed!");
    }

    msg.msgid    = GPS_MSG_ID_DEV_HW_EVENT;
    msg.sender   = MPU_MID_GPS;
    msg.receiver = MPU_MID_GPS;
    msg.msglen = sizeof(unsigned char);
    unsigned char hw = *new_para;

    return tcom_send_msg(&msg, &hw);
}

void gps_set_gnss_type(GPS_TYPE type)
{
    m_gps_type = type;
}

GPS_TYPE gps_get_gnss_type(void)
{
    return m_gps_type;
}

void gps_change_by_gntype ( unsigned char hw_v )
{
    int ret = 0;
    int gn_type = 0;

    switch( hw_v )
    {
        case 0:
            gn_type = GNSS_4G_MODULE;
        break;
        case 1:
            gn_type = GNSS_EXTERNAL;
        break;
        default:
            return;
    }

    log_e( LOG_GPS , "close old gnss type ");
    gps_dev_close();
    gps_set_gnss_type(gn_type);

    ret = gps_dev_open();
    if (ret != 0)
    {
        log_e(LOG_GPS, "open gps device failed");
        return;
    }
    log_e(LOG_GPS, "gps change to type :%d ok",gn_type);
}

/****************************************************************
 function:     gps_dev_init
 description:  initiaze gps device
 input:        none
 output:       none
 return:       0 indicates success;
 others indicates failed
 *****************************************************************/
int gps_dev_init(INIT_PHASE phase)
{
    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            pthread_mutex_init(&gps_dev_mutex, NULL);
            gpio_init(GPIO_GPS_RESET);
            //gpio_set_level( GPIO_GPS_RESET , PINLEVEL_HIGH );
            gpio_set_level(GPIO_GPS_RESET, PINLEVEL_HIGH);
            usleep(100000);
            gpio_set_level(GPIO_GPS_RESET, PINLEVEL_LOW);
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
            if (0 != pm_reg_handler(MPU_MID_GPS, gps_sleep_available))
            {
                log_e(LOG_GPS, "pm_reg_handler failed!");
                return GPS_INIT_FAILED;
            }

            if (0 != tm_create(TIMER_REL, GPS_MSG_ID_DATA_TIMER, MPU_MID_GPS, &gps_dev.data_timer))
            {
                log_e(LOG_GPS, "create gps data failed!");
                return GPS_CREATE_TIMER_FAILED;
            }

            if (0 != tm_create(TIMER_REL, GPS_MSG_ID_CFG_TIMER, MPU_MID_GPS, &gps_dev.cfg_timer))
            {
                log_e(LOG_GPS, "create gps cfg failed!");
                return GPS_CREATE_TIMER_FAILED;
            }

            //create gps type timer
            if (0 != tm_create(TIMER_REL, GPS_MSG_ID_GNTYPE_TIMER, MPU_MID_GPS, &gps_dev.gntype_timer))
            {
                log_e(LOG_GPS, "create gps gntype_timer failed!");
                return GPS_CREATE_TIMER_FAILED;
            }

            gps_atgm_dev_init();
            cfg_register(CFG_ITEM_GPS_HARDWARE_STATUS, gps_dev_hw_change);
            break;

        default:
            break;
    }

    return 0;
}

/****************************************************************
 function:     gps_dev_open
 description:  open gps device
 input:        none
 output:       none
 return:       0 indicates success;
 others indicates failed
 *****************************************************************/
int gps_dev_open(void)
{
    log_o(LOG_GPS, "open gps device %u", gps_get_gnss_type());

    if (GNSS_EXTERNAL == gps_get_gnss_type())
    {
        gps_dev.dev_fd = Ql_UART_Open(GPS_UART_PORT, 115200, FC_NONE);
        if( gps_dev.dev_fd > 0 )
        {
            gps_atgm_dev_set_fd ( gps_dev.dev_fd ) ;
        }
    }
    else if (GNSS_4G_MODULE == gps_get_gnss_type())
    {
        gps_dev.dev_fd = open(GPS_NMEA_PORT, O_RDWR | O_NONBLOCK | O_NOCTTY);
    }

    if (gps_dev.dev_fd < 0)
    {
        log_e(LOG_GPS, "open gps device %u error", gps_get_gnss_type());
        return GPS_OPEN_FAILED;
    }

    return 0;
}

/****************************************************************
 function:     gps_dev_close
 description:  close gps device
 input:        none
 output:       none
 return:       0 indicates success;
               others indicates failed
 *****************************************************************/
int gps_dev_close(void)
{
    log_o(LOG_GPS, "close gps device %u", gps_get_gnss_type());

    if (GNSS_EXTERNAL == gps_get_gnss_type())
    {
        if (gps_dev.dev_fd >= 0)
        {
            close(gps_dev.dev_fd);
            gps_dev.dev_fd = -1;
            gps_dev.cfg_step = 0;
            tm_stop(gps_dev.data_timer);
            gps_atgm_dev_set_fd ( gps_dev.dev_fd ) ;
        }
    }
    else if (GNSS_4G_MODULE == gps_get_gnss_type())
    {
        if( gps_dev.dev_fd >= 0 )
        {
            close(gps_dev.dev_fd);
            gps_dev.dev_fd = -1;
            tm_stop(gps_dev.data_timer);
        }
    }

    return 0;
}

/****************************************************************
 function:     gps_dev_reset
 description:  reset gps device
 input:        none
 output:       none
 return:       none
 *****************************************************************/
void gps_dev_reset(void)
{
    if ( GNSS_EXTERNAL == gps_get_gnss_type() )
    {
        gps_dev.reset_num++;
        gpio_set_level(GPIO_GPS_RESET, PINLEVEL_HIGH);
        usleep(100000);
        gpio_set_level(GPIO_GPS_RESET, PINLEVEL_LOW);
        //Set_GPS_RESET_level();
        gps_dev.cfg_step = 0;
        
        if (0 != tm_start(gps_dev.cfg_timer, 1000, TIMER_TIMEOUT_REL_ONCE))
        {
            log_e(LOG_GPS, "start GPS_MSG_ID_CFG_TIMER error");
        }

        if( gps_dev.reset_num == 10)//if extedn
        {
            if (0 != tm_start(gps_dev.gntype_timer, GPS_GNTYPE_TIMEOUT_5S, TIMER_TIMEOUT_REL_ONCE))
            {
                log_e(LOG_GPS, "start GPS_MSG_ID_CFG_TIMER error");
            }
        }

        log_o(LOG_GPS, "reset ubx gps");

    }
    else if( GNSS_4G_MODULE == gps_get_gnss_type() )
    {
        at_disable_gps();
        at_enable_gps();
        log_o(LOG_GPS, "reset inner gps");
    }
}

/****************************************************************
 function:     gps_dev_ubx_init
 description:  ublox gps init
 input:        none
 output:       none
 return:       none
 *****************************************************************/
void gps_dev_ubx_init(void)
{
    UBX_CFG_ID id;

    if (gps_dev.cfg_step < sizeof(ubx_init_tbl))
    {
        id = ubx_init_tbl[gps_dev.cfg_step];
        log_buf_dump(LOG_GPS, "ubx_cfg", ubx_tbl[id].cmd, ubx_tbl[id].len);
        dev_write(gps_dev.dev_fd, ubx_tbl[id].cmd, ubx_tbl[id].len);
        gps_dev.cfg_step++;

        if (0 != tm_start(gps_dev.cfg_timer, UBX_CFG_INIT_TIMEOUT, TIMER_TIMEOUT_REL_ONCE))
        {
            log_e(LOG_GPS, "start GPS_MSG_ID_CFG_TIMER error");
            gps_dev.cfg_step = 0;
        }
    }
    else
    {
        gps_dev.cfg_step = 0;
        tm_stop(gps_dev.cfg_timer);
    }
}

/****************************************************************
 function:     gps_timeout
 description:  process timeout messages
 input:        unsigned int time_id, timeout msgid
 output:       none
 return:       none
 ****************************************************************/
void gps_dev_timeout(unsigned int time_id)
{
    switch (time_id)
    {
        case GPS_MSG_ID_DATA_TIMER:
            log_e(LOG_GPS, "GPS data timer is timeout!");
            gps_dev_reset();
            gps_set_fix_status(GPS_ERROR);

            if (0 != tm_start(gps_dev.data_timer, GPS_TIMEOUT_4S, TIMER_TIMEOUT_REL_ONCE))
            {
                log_e(LOG_GPS, "start GPS_MSG_ID_TIMER error");
                return;
            }

            break;

        case GPS_MSG_ID_CFG_TIMER:
            gps_dev_ubx_init();
            break;
        case GPS_MSG_ID_GNTYPE_TIMER:
            log_o( LOG_GPS , "GPS_MSG_ID_GNTYPE_TIMER gps type change" );
            //gps_change_to_ingn();
            break;
        default:
            log_e(LOG_GPS, "timeid unknown:%d!", time_id);
            break;
    }
}

void gps_dev_send(unsigned char *data, unsigned int len)
{
    dev_write(gps_dev.dev_fd, data, len);

    if (GNSS_EXTERNAL == GNSS_TYPE)
    {
        tcflush(gps_dev.dev_fd, TCIOFLUSH);
    }
}

/***************************************************************
 function:     gps_recv
 description:  receive the raw gps data
 input:        none
 output:       none
 return:       none
 ****************************************************************/
void gps_dev_recv(int is_sleep)
{
    int recv_cnt;
    int i, j;
    static int last_recv_cnt = 0;
    static char recv_buf[8192];
    static char msg[512];

    recv_cnt = read(gps_dev.dev_fd, recv_buf + last_recv_cnt, sizeof(recv_buf) - last_recv_cnt);
    if (recv_cnt < 0)
    {
        log_e(LOG_GPS, "get data from gps serial error! %d", recv_cnt);
        return;
    }

    #if 0
    pthread_mutex_lock(&gps_origin_data_mutex);	
    //memset(&gps_origin_data, 0, sizeof(gps_origin_data));

    if (gps_origin_data.len + recv_cnt < sizeof(gps_origin_data.gpsdata))
        memcpy(gps_origin_data.gpsdata+gps_origin_data.len,recv_buf+ last_recv_cnt,recv_cnt);
    else
    {
        memcpy(gps_origin_data.gpsdata,recv_buf+ last_recv_cnt,recv_cnt);
        gps_origin_data.len = 0;
    }
    gps_origin_data.len += recv_cnt;
    pthread_mutex_unlock(&gps_origin_data_mutex);
    #endif

    //log_i(LOG_GPS, "tm_get_time() = %lld,gps received cnt:%d,last_cnt:%d,recv_buf = %s",tm_get_time(), recv_cnt, last_recv_cnt,recv_buf);
    log_hex_dump(LOG_GPS, (unsigned char *)(recv_buf + last_recv_cnt), recv_cnt);
    j = 0;

    gps_dev.reset_num = 0;

    for (i = 0; i < recv_cnt + last_recv_cnt; i++)
    {
        if ((0 != i) && ('\r' == recv_buf[i - 1]) && ('\n' == recv_buf[i]))
        {
            if (0 != j)
            {
                msg[j - 1] = '\0';
            }

            gps_decode((unsigned char *) msg);

            if ((!is_sleep) && (0 != tm_start(gps_dev.data_timer, GPS_TIMEOUT_4S, TIMER_TIMEOUT_REL_ONCE)))
            {
                log_e(LOG_GPS, "start GPS_MSG_ID_TIMER error");
                return;
            }

            j = 0;
            memset(msg, 0, sizeof(msg));
        }
        else
        {
            if ('\0' != recv_buf[i])
            {
                msg[j++] = recv_buf[i];
            }
            else
            {
                log_i(LOG_GPS, "ignore NUL at [%d]", i);
            }
        }
    }

    last_recv_cnt = j;
    memset(recv_buf, 0, sizeof(recv_buf));

    if (j > 0)
    {
        memcpy(recv_buf, msg, j);
    }
}

/****************************************************************
 function:     gps_dev_get_fd
 description:  get gps ant status
 input:        none
 output:       none
 return:       fd;
 *****************************************************************/
int gps_dev_get_fd(void)
{
    return gps_dev.dev_fd;
}

/****************************************************************
 function:     gps_get_fix_status
 description:  get gps status
 input:        0 indicates unconnected;
 1 indicates unfix;
 2 indicates fix;
 3 indicates error;
 output:       none
 return:       none
 *****************************************************************/
void gps_set_fix_status(unsigned int status)
{
    pthread_mutex_lock(&gps_dev_mutex);
    gps_fix_status = status;
    pthread_mutex_unlock(&gps_dev_mutex);
}

/****************************************************************
 function:     gps_get_fix_status
 description:  get gps status
 input:        none
 output:       none
 return:       0 indicates unconnected;
 1 indicates unfix;
 2 indicates fix;
 3 indicates error;
 *****************************************************************/
unsigned int gps_get_fix_status(void)
{
    unsigned int status;

    pthread_mutex_lock(&gps_dev_mutex);
    status = gps_fix_status;
    pthread_mutex_unlock(&gps_dev_mutex);

    return status;
}


/****************************************************************
 function:     gps_get_origin_data
 description:  get the gps info
 input:        none
 output:       
 return:       none
 *****************************************************************/
void gps_get_origin_data(unsigned char *gpsdata,int gpsdata_len)
{
    pthread_mutex_lock(&gps_origin_data_mutex);
	
    if( gpsdata_len < gps_origin_data.len )
    {
        log_e(LOG_GPS, "ERROR: gps origin data too big...");
        pthread_mutex_unlock(&gps_origin_data_mutex);
        return;
    }

	if(gps_origin_data.len < sizeof(gps_origin_data.gpsdata))
   	{
   		memcpy(gpsdata, gps_origin_data.gpsdata, gps_origin_data.len);	
		gpsdata[gps_origin_data.len] = '\0';
	}
	
	memset(&gps_origin_data, 0, sizeof(gps_origin_data));
    pthread_mutex_unlock(&gps_origin_data_mutex);
}

int hu_pack_gps_data(unsigned char *recv_buf,unsigned recv_cnt)
{
    char gpsdata[7192] = {0};
    unsigned int length = recv_cnt;
    #if 0
    if(sizeof(gpsdata) <= strlen(gpsdata))
    {
        log_e(LOG_GPS,"GPSSTR len error: %u", strlen(gpsdata));
        memset(gpsdata,0,sizeof(gpsdata));
        return;
    }
    #endif
    if((strlen((const char *)recv_buf) + 2) > (sizeof(gpsdata) - strlen(gpsdata)))
    {
        return -1;
    }
    
    strcat(gpsdata,(const char *)recv_buf);
    strcat(gpsdata,"\r\n");
    length+=2;

    //log_i( LOG_TSPHU , "gsv ->  %s",gpsdata);
    //log_hex_dump(LOG_TSPHU, (unsigned char*)gpsdata, length);

    pthread_mutex_lock(&gps_origin_data_mutex);
    if (gps_origin_data.len + length < sizeof(gps_origin_data.gpsdata))
        memcpy(gps_origin_data.gpsdata+gps_origin_data.len,gpsdata,length);
    else
    {
        log_e(LOG_GPS, "gps_origin_data lenth overflow,!gps_origin_data.len %d,recv_cnt %d.",gps_origin_data.len, length);
        memset(&gps_origin_data, 0, sizeof(gps_origin_data));
        memcpy(gps_origin_data.gpsdata,gpsdata,length);
    }
    gps_origin_data.len += length;
    pthread_mutex_unlock(&gps_origin_data_mutex);
    return 0;
}

void gps_get_origin_data_ev(unsigned char *gpsdata,int gpsdata_len)
{
    pthread_mutex_lock(&gps_origin_data_mutex);
	
    if( gpsdata_len < (gps_origin_data.len + gps_origin_data_gsa.len + gps_origin_data_rmc.len) )
    {
        log_e(LOG_GPS, "ERROR: gps origin data too big...");
        pthread_mutex_unlock(&gps_origin_data_mutex);
        return;
    }

    if(gps_origin_data.len < sizeof(gps_origin_data.gpsdata) )
    {
        memcpy(gpsdata, gps_origin_data.gpsdata, gps_origin_data.len);
        gpsdata[gps_origin_data.len] = '\0';
    }

    if( gps_origin_data_rmc.len < sizeof(gps_origin_data_rmc.gpsrmc))
    {
        memcpy( gpsdata+gps_origin_data.len , gps_origin_data_rmc.gpsrmc, gps_origin_data_rmc.len);
        gpsdata[gps_origin_data.len + gps_origin_data_rmc.len] = '\0';
    }

    if( gps_origin_data_gsa.len < sizeof(gps_origin_data_gsa.gpsgsa) )
    {
        memcpy(gpsdata+gps_origin_data.len+gps_origin_data_rmc.len, gps_origin_data_gsa.gpsgsa, gps_origin_data_gsa.len);
        gpsdata[gps_origin_data.len + gps_origin_data_gsa.len + gps_origin_data_rmc.len] = '\0';
    }
    
    memset(&gps_origin_data, 0, sizeof(gps_origin_data));
    pthread_mutex_unlock(&gps_origin_data_mutex);
}

timer_t gps_dev_get_gntype_timer(void)
{
    return gps_dev.gntype_timer;
}

int gps_dev_get_external_ant(void)
{
    return gps_atgm_ant_get();
}

void gps_dev_extenal_info_check()
{
    if( gps_get_gnss_type() == GNSS_EXTERNAL)
    {
        gps_atgm_msg_castxt_06( AGTM_FWARE_VER );
        gps_atgm_msg_castxt_06( AGTM_HWARE_TYPE );
        gps_atgm_msg_castxt_04(ATGM_CAS_04_BD);
    }
}

void gps_dev_extenal_upgrade()
{
    tm_stop(gps_dev.data_timer);

    if (atgm_update( gps_dev.dev_fd ) < 0)
    {
        gpio_set_level(GPIO_GPS_RESET, PINLEVEL_HIGH);
        usleep(100000);
        gpio_set_level(GPIO_GPS_RESET, PINLEVEL_LOW);
    }

    if (0 != tm_start(gps_dev.data_timer, GPS_TIMEOUT_4S, TIMER_TIMEOUT_REL_ONCE))
    {
        log_e(LOG_GPS, "start GPS_MSG_ID_CFG_TIMER error");
    }
    log_o( LOG_GPS , " upgrade dont");
}