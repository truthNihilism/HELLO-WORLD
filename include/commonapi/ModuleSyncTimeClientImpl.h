#ifndef ModuleSyncTime_CLIENTIMPL_HPP_
#define ModuleSyncTime_CLIENTIMPL_HPP_

#ifdef __cplusplus
extern "C" {
#endif

#include <inttypes.h>

typedef struct 
{
    int sec;    /* second value - [0,59] */
    int min;    /* minute value - [0,59] */
    int hour;   /* hour value - [0,23] */
    int mday;   /* day of the month value - [1,31] */
    int mon;    /* month value - [1,12] */
    int year;   /* year value - [0,4095] */
}DATETIME;

typedef enum
{
    UTC = 0,
    CST,
}TIMEZONE;


typedef struct
{
    DATETIME datetime;
    TIMEZONE timezone;
    char timesource[128];
}SYNCTIME;

typedef void (*moduleSyncTime_synctime_state_subscribe_cb_f)(const uint8_t *data, uint32_t *data_len);

int32_t moduleSyncTime_register_client(char *client_name);
int32_t moduleSyncTime_get_synctime_state_call(uint8_t *data, uint32_t *data_len);
int32_t moduleSyncTime_set_synctime_state_call(uint8_t *data, uint32_t data_len);
int32_t moduleSyncTime_synctime_state_subscribe(moduleSyncTime_synctime_state_subscribe_cb_f cb);

#ifdef __cplusplus
}
#endif

#endif // ModuleSyncTime_CLIENTIMPL_HPP_