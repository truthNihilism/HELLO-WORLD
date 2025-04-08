//
// Created by Weiliang.Bao on 2021/7/21.
//


#ifndef VDR_DEV_H
#define VDR_DEV_H

#include "global.h"
#include "log.h"
static u8 SysDataInit = 0;

static ByteOrder_ENUM SYSDataType = MSB_LAST;

typedef union
{
    u8 buf[2];
    u16 data;
}DATATypeTmp;

//获得系统大小端
ByteOrder_ENUM GetSYSDataType()
{
    if(SysDataInit == 0)
    {
        DATATypeTmp tmp;
        tmp.data = 1;
        if(tmp.buf[1] == 1)
        {
            SYSDataType = MSB_FIRST;
        }
        else
        {
            SYSDataType = MSB_LAST;
        }
        SysDataInit = 1;
    }
    return SYSDataType;
}

u16 convertU16(u16 data, ByteOrder_ENUM datatype)
{
    u16 tmp = 0;
    if(GetSYSDataType() == datatype)
    {
        tmp = data;
    }
    else
    {
        ((u8*)&tmp)[0] = ((u8*)&data)[1];
        ((u8*)&tmp)[1] = ((u8*)&data)[0];
    }
    return tmp;
}

u32 convertU32(u32 data, ByteOrder_ENUM datatype)
{
    u32 tmp = 0;
    if(GetSYSDataType() == datatype)
    {
        tmp = data;
    }
    else
    {
        ((u8*)&tmp)[0] = ((u8*)&data)[3];
        ((u8*)&tmp)[1] = ((u8*)&data)[2];
        ((u8*)&tmp)[2] = ((u8*)&data)[1];
        ((u8*)&tmp)[3] = ((u8*)&data)[0];
    }
    return tmp;
}

u16 convertU16_2_Motol(u16 data)
{
    return convertU16(data, MSB_FIRST);
}

u32 convertU32_2_Motol(u32 data)
{
    return convertU32(data, MSB_FIRST);
}

u8 bcc_check ( u8* data, u16 len )
{
    u8 res = data[0];
    int i;

    for ( i = 1; i < len; i++ )
    {
        res ^= data[i];
    }

    return res;
}

u32 getTickTime1s(u32 lastTimeS)
{
    u32 now_s;
    now_s = (u32)(time_ms64() / 1000);
    return (now_s - lastTimeS + 0xffffffff) / 0xffffffff;
}

u32 getTickTime1ms(u32 lastTimeMS)   /*0-1000000ms*/
{
    u32 now_ms;
    now_ms = time_msec();
    return (now_ms - lastTimeMS + 0xffffffff) % 0xffffffff;
}

int getTimeData(NodeTime* t_date, u16* tm_ms)
{
    u32 time_s, time_ms;
    rtc_gettime(&time_s, &time_ms);
    *tm_ms = time_ms;
    t_date->year = RTC_YEAR(time_s);
    t_date->month = RTC_MON(time_s);
    t_date->day = RTC_DAY(time_s);
    t_date->hour = RTC_HOUR(time_s);
    t_date->min = RTC_MIN(time_s);
    t_date->sec = RTC_SEC(time_s);
    return 0;
}


int gl_fwrite(void *ptr, unsigned size, unsigned nmemb, int fd)
{
    int wlen = 0;
    int ret;
    u32 len = size * nmemb;

    while (wlen < len)
    {
        /* test if EMMC is mount OK， TBD */
        ret = write(fd, ptr + wlen, len - wlen);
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

int gl_fread(void *ptr, unsigned size, unsigned nmemb, int fd)
{
    int rlen = 0;
    int ret;
    int len = size * nmemb;

    while (rlen < len)
    {
        ret = read(fd, ptr + rlen, len - rlen);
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




#endif
