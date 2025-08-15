
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>
#include "dir.h"
#include "file.h"
#include "dev_api.h"
#include "fda.h"

extern char * ft_geticcid();

static char * getTimeStrSpaced(unsigned int sec)
{
    static char strbuf[64] = {0};
    time_t rawtime = sec;
    struct tm timenow;
    
    localtime_r(&rawtime, &timenow);
    
    memset(strbuf, 0, sizeof(strbuf));
    snprintf(strbuf, sizeof(strbuf), "%02d%02d%02d_%02d%02d%02d", \
        (timenow.tm_year + 1900) % 100, timenow.tm_mon + 1, timenow.tm_mday, \
        timenow.tm_hour,         timenow.tm_min,     timenow.tm_sec);

    return strbuf;
}

static char * getAscTimeStr(unsigned int sec)
{
    static char ascStrbuf[64] = {0};
    time_t rawtime = sec;
    struct tm timenow;
    
    localtime_r(&rawtime, &timenow);
    
    memset(ascStrbuf, 0, sizeof(ascStrbuf));
    snprintf(ascStrbuf, sizeof(ascStrbuf), "%02d/%02d/%02d/%02d/%02d/%02d", \
        (timenow.tm_year + 1900) % 100, timenow.tm_mon + 1, timenow.tm_mday, \
        timenow.tm_hour,         timenow.tm_min,     timenow.tm_sec);

    return ascStrbuf;
}

static char * getDir(CAN_MSG * msg)
{
    if(msg->type == 'O')
    {
        return "Tx";
    }

    return "Rx";
}

int fda_asc_formatter(RAM_FILE * rf, char * src, char * dst)
{
    int srcfd, dstfd, ret = -1;
    CAN_MSG msg;
    char line[256];
    char data[128];
    unsigned int srcSize = getfilesize(src);
    unsigned int uptime = 0;
    unsigned int upper = 0;
    unsigned int lastupper = 0;
    unsigned int base = 0;
    unsigned int rstCnt = 0;
    float lower = 0;
    float second;
    
    if((srcSize % sizeof(msg)) != 0)
    {
        log_e(LOG_FDA, "[FDA] file size err (%u)", srcSize);
        return -1;
    }
    
    if ((srcfd = open(src, O_RDWR, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FDA, "[FDA] open %s fail (%s)", src, strerror(errno));
        return -1;
    }

    if ((dstfd = open(dst, O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FDA, "[FDA] open %s fail (%s)", dst, strerror(errno));
        close(srcfd);
        return -1;
    }

    // create header part
    snprintf(line, sizeof(line) - 1, "//intest tbox:time(%s), %0*u, cnt(%u)\n//iccid:%s\ndate %s\nbase hex timestamps absolute\n", \
    getTimeStrSpaced(rf->startTime), 10, rf->startUpTime, rf->fileDataLen/sizeof(CAN_MSG), ft_geticcid(), \
    getAscTimeStr(rf->startTime));
    
    if(write(dstfd, (char *)line, strlen(line)) != strlen(line))
    {
        log_e(LOG_FDA, "[FDA] write %s fail", line);
        goto err;
    }
    
    // body part
    while(srcSize)
    {
        int ii;
        
        if(read(srcfd, (char *)&msg, sizeof(msg)) != sizeof(msg))
        {
            log_e(LOG_FDA, "[FDA] read %s fail", src);
            goto err;
        }

       
        // miscUptime: 49999 480000
        //snprintf(line, sizeof(line) - 1, "%0*u %0*u %01u %01u %08x", 10, msg.uptime, 10, msg.miscUptime, msg.port, msg.exten, msg.msgid);
        if(!uptime)
        {
            uptime = msg.uptime;
        }

        if(msg.uptime + base >= uptime)
        {
            upper = (msg.uptime + base - uptime) * 10 + lastupper;
        }
        else
        {
            log_e(LOG_FDA, "[FDA] ms time wrapped (timeline reset, %u)", rstCnt++);
            base = uptime - msg.uptime;
            lastupper = upper;
        }

        if(msg.miscUptime <= 50000)
        {
            lower = ( /*50000 - */ msg.miscUptime) * 10.0f / 50000;
        }
        else
        {
            log_e(LOG_FDA, "[FDA] subms time wrapped");
            goto err;
        }

        second = (((float)upper + lower) / 1000);

        // 0180898988 0000040204  0.038041 1 1 00000210 11 22 33 44 55 66 77 88
        // snprintf(line, sizeof(line) - 1, "%0*u %0*u %9.6f %01u %01u %08x", 10, msg.uptime, 10, msg.miscUptime, second, msg.port, msg.exten, msg.msgid);

        if(msg.exten)
        {
            snprintf(line, sizeof(line) - 1, "%0.6f %01u %xx %s d %u", second, msg.port, msg.msgid, getDir(&msg), msg.len);
        }
        else
        {
            snprintf(line, sizeof(line) - 1, "%0.6f %01u %x %s d %u", second, msg.port, msg.msgid, getDir(&msg), msg.len);
        }
        
        for(ii = 0; ii < msg.len; ii++)
        {
            memset(data, 0, sizeof(data));
            snprintf(data, sizeof(data) - 1, " %02x", msg.Data[ii]);
            strcat(line, data);
        }
        strcat(line, "\n");

        if(write(dstfd, (char *)line, strlen(line)) != strlen(line))
        {
            log_e(LOG_FDA, "[FDA] write %s fail", line);
            goto err;
        }
        srcSize -= sizeof(msg);
    }

    ret = 0;
err:
    close(srcfd);
    close(dstfd);

#if 0
    // truncate src file to zero size
    if ((srcfd = open(src, O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FDA, "[FDA] truncate %s fail (%s)", src, strerror(errno));
    }
    close(srcfd);
#endif

    return ret;
}

