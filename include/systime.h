#ifndef __SYSTIME_H__
#define __SYSTIME_H__
#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "predef.h"
#include <sys/time.h>

#define time_diff(_t1, _t2) (\
{\
    typeof(_t1) __t1 = (_t1); typeof(_t2) __t2 = (_t2);\
    (void)(&__t1 == &__t2); (int)(__t1 - __t2);\
})

#define time_above(_t1, _t2)        (time_diff(_t1, _t2) > 0)
#define time_below(_t1, _t2)        (time_diff(_t1, _t2) < 0)
#define time_left(_tm)              (MAX(time_diff(_tm, time_msec()), 0))
#define time_left64(_tm)            (MAX(time_diff(_tm, time_ms64()), 0))


/* RTCTIME structure */
typedef struct
{
    unsigned short    msec;   /* micro second value - [0,999] */
    unsigned char     sec;    /* second value - [0,59] */
    unsigned char     min;    /* minute value - [0,59] */
    unsigned char     hour;   /* hour value - [0,23] */
    unsigned char     mday;   /* day of the month value - [1,31] */
    unsigned char     mon;    /* month value - [1,12] */
    unsigned char     week;  /* unsed */
    unsigned short    year;  /* year value - [0,4095] */
} RTCTIME;

/* time is formated as bytes */
typedef struct
{
    unsigned int  sec: 6;
    unsigned int  min: 6;
    unsigned int  hour: 5;
    unsigned int  mday: 5;
    unsigned int  mon: 4;
    unsigned int  year: 6;
    unsigned char msec: 8;
} BYTESTIME;

#define RTC_YEAR(_t)        ((_t) >> 26)
#define RTC_MON(_t)         (((_t) >> 22) & 15)
#define RTC_DAY(_t)         (((_t) >> 17) & 31)
#define RTC_HOUR(_t)        (((_t) >> 12) & 31)
#define RTC_MIN(_t)         (((_t) >> 6) & 63)
#define RTC_SEC(_t)         ((_t) & 63)


extern int tm_get_abstime(RTCTIME *abstime);

extern unsigned time_msec(void);
extern uint64_t time_ms64(void);
extern void time_sleep(unsigned ms);

#ifdef __cplusplus
}
#endif
#endif
