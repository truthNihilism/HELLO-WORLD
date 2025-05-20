/****************************************************************
 file:         gps_dev.h
 description:  the header file of gps device definition
 date:         2016/11/17
 author        liuzhongwen
 ****************************************************************/

#ifndef __GPS_DEV_H__
#define __GPS_DEV_H__

#include "init.h"
#include <time.h>

#define GPS_NMEA_PORT   "/dev/smd7"
#define GPS_UART_PORT   "/dev/ttyHSL1"

typedef struct gps_dev
{
    int dev_fd;
    timer_t data_timer;
    timer_t cfg_timer;
    timer_t gntype_timer;
    unsigned char cfg_step;
    unsigned char reset_num;//type is extend GPS ,record reset times
} GPS_DEV, *PGPS_DEV;

typedef enum
{
    NOT_SLEEP = 0,
    IS_SLEEP = 1
}SLEEP_STATUS;

typedef enum
{
    GPS_OLD_HW_VER = 0,
    GPS_NEW_HW_VER_ATGM332U,    //hardware support ATGM332U
}GPS_HW_VER_TYPE;

int gps_dev_init(INIT_PHASE phase);
int gps_dev_open(void);
int gps_dev_close(void);
int gps_dev_get_fd(void);
void gps_dev_send(unsigned char *data, unsigned int len);
void gps_dev_recv(int is_sleep);
void gps_dev_timeout(unsigned int time_id);
void gps_set_fix_status(unsigned int status);
void gps_dev_reset(void);
void gps_dev_ubx_init(void);
timer_t gps_dev_get_gntype_timer(void);
void gps_dev_extenal_upgrade();

#endif
