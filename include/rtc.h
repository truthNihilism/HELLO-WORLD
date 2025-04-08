#ifndef __RTC_H__
#define __RTC_H__

#include <assert.h>
#include <stdio.h>

#define RTC_TZ_LOCAL        8
#define RTC_TZ_UTC          0
#define RTC_TZ_BEIJING      8


typedef struct {
    unsigned char  year;
    unsigned char  month;
    unsigned char  day;
    unsigned char  hour;
    unsigned char  minute;
    unsigned char  second;
    unsigned short msec;
} rtctm_t;

enum {    
    RTC_ORIG_NONE,
    RTC_ORIG_BACKUP,
    RTC_ORIG_NETWORK,
    RTC_ORIG_GNSS,
    RTC_ORIG_MANUAL,
    RTC_ORIG_INVAL,
};

#define RTC_YEAR(_t)        ((_t) >> 26)
#define RTC_MON(_t)         (((_t) >> 22) & 15)
#define RTC_DAY(_t)         (((_t) >> 17) & 31)
#define RTC_HOUR(_t)        (((_t) >> 12) & 31)
#define RTC_MIN(_t)         (((_t) >> 6) & 63)
#define RTC_SEC(_t)         ((_t) & 63)
#define RTC_MAKE(_yy, _mm, _dd, _h, _m, _s) \
    ((((_yy) & 63) << 26) | (((_mm) & 15) << 22) | (((_dd) & 31) << 17) | \
    (((_h) & 31) << 12) | (((_m) & 63) << 6) | ((_s) & 63))
#define RTC_STR(_t) (\
{\
    char __s[32];\
    unsigned __t = _t;\
    sprintf(__s, "%u-%02u-%02u %02u:%02u:%02u", RTC_YEAR(__t) + 2000, RTC_MON(__t),\
        RTC_DAY(__t), RTC_HOUR(__t), RTC_MIN(__t), RTC_SEC(__t));\
    __s;\
})

#define RTC_TIME_STR(_t) (\
{\
    char __s[32];\
    unsigned __t = _t;\
    sprintf(__s, "%02u:%02u:%02u", RTC_HOUR(__t), RTC_MIN(__t), RTC_SEC(__t));\
    __s;\
})

#define RTC_DATE_STR(_t) (\
{\
    char __s[32];\
    unsigned __t = _t;\
    sprintf(__s, "%u-%02u-%02u", RTC_YEAR(__t) + 2000, RTC_MON(__t), RTC_DAY(__t));\
    __s;\
})



extern unsigned rtc_time2sec(unsigned time);
extern unsigned rtc_sec2time(unsigned secs);
extern int rtc_settime(unsigned origin, unsigned time, int tzone, unsigned toler);
extern int rtc_gettime(unsigned *time, unsigned *msec);
extern int64_t get_timestamp_ms(void);


#define RTC_ORIG(_res)      ((_res) >> 16)
#define RTC_CCNT(_res)      ((_res) & 0xffff)
#define RTC_NAME(_res)      (\
{\
    static const char *__name[] = {"MANUL", "GNSS", "TSP","NETWORK", "BACKUP", "NONE"};\
    int __orig = RTC_ORIG(_res);\
    assert(__orig <= RTC_ORIG_NONE);\
    __name[__orig];\
})

#endif

