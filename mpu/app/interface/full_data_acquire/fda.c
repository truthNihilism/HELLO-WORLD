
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
#include "diag.h"
#include "pm_api.h"
#include "zlib.h"
#include "timer.h"

extern bool dev_is_time_syn(void);
extern char * ft_getvin();
extern char * ft_geticcid();

extern char srv_evt_enable;
//extern unsigned char fda_chunk_dbg;
unsigned char fda_chunk_dbg = 1;

#define FULLDATA_ACQUIRE_TMO0  (8 * 1000)
#define FULLDATA_ACQUIRE_TMO1  (10 * 60 * 1000)
#define FULLDATA_ACQUIRE_TMO2  (5 * 100)

#define STBIT(a,b)				(a |= (1<<b))
#define CLBIT(a,b)				(a &= ~(1<<b))

static FDA_STATE fdaState = FDA_STATE_IDLE;

static RAM_FILE ramfiles[RAM_FILE_CNT];
static int      curIdx;
static pthread_mutex_t fda_mutex = PTHREAD_MUTEX_INITIALIZER;

static int g_buf_full;
static unsigned int wraptimediff;

static unsigned int gCanLostCnt;
static unsigned int mainReady;
static unsigned int writeFail;
static unsigned int bootUpChk = 1;

extern uint32_t ft_get_cantag_uptime(void);

static unsigned int getTimeSec(void)
{
    time_t rawtime;
    time(&rawtime);
    return rawtime;
}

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

static int write_tmpfile(RAM_FILE * rf, char * msg, unsigned int len)
{
    pthread_mutex_lock(&fda_mutex);
    if(!(rf->rd0_writing) && !(rf->rd1_writing))
    {
        rf->rd0_writing = 1;
        rf->last_rd = 1;
    }

    if(rf->rd0_writing)
    {
        if((rf->rd0_len + len) <= (RAM_BUF_MAXLEN * RAM_BUF_CNT))
        {
            memcpy(rf->rd0 + rf->rd0_len, msg, len);
            rf->rd0_len += len;
        }
        else
        {
            if(fda_chunk_dbg)
                printf(" [CHUNK] rf,%u write exceeds rd0 len (%u,%u,%u,%u)", rf - &ramfiles[0], rf->rd0_writing, rf->rd0_len, rf->rd1_writing, rf->rd1_len);
        }
        
        pthread_mutex_unlock(&fda_mutex);
        return 0;
    }

    if(rf->rd1_writing)
    {
        if((rf->rd1_len + len) <= (RAM_BUF_MAXLEN * RAM_BUF_CNT))
        {
            memcpy(rf->rd1 + rf->rd1_len, msg, len);
            rf->rd1_len += len;
        }
        else
        {
            if(fda_chunk_dbg)
                printf(" [CHUNK] rf,%u write exceeds rd1 len (%u,%u,%u,%u)", rf - &ramfiles[0], rf->rd0_writing, rf->rd0_len, rf->rd1_writing, rf->rd1_len);
        }
        
        pthread_mutex_unlock(&fda_mutex);
        return 0;
    }
    pthread_mutex_unlock(&fda_mutex);
    
    return 0;
}

unsigned int getfilesize(char * path)
{
    struct stat fileState;
    int fd;
    
    if((fd = open(path, O_RDONLY, S_IRUSR | S_IWUSR)) < 0)
    {
        //log_e(LOG_ZONEDDATA, " open %s fail", path);
        return 0;
    }

    memset(&fileState, 0, sizeof(fileState));
    if(fstat(fd, &fileState) < 0)
    {
        log_e(LOG_FDA, " [FDA] stat on %s fail", path);
        close(fd);
        return 0;
    }

    close(fd);
    return fileState.st_size;
}

FDA_RET fda_check_emmc(void)
{
    if (DIAG_EMMC_OK != get_emmc_status())
    {
        return RET_FAILED;
    }

    return RET_SUCCESS;
}

static int move_to_emmcfile(RAM_FILE * rf, unsigned char force)
{
#if 0
    unsigned int dataLen = rf->ramDataLen;
    
    if( (dataLen > RAM_BUF_MAXLEN) || (dataLen == 0) )
    {
        log_e(LOG_FDA, "[FDA] dataLen beyond size restriction");
        return -1;
    }

    return append_emmcfile((char *)rf->ramData, dataLen);
#else
    pthread_mutex_lock(&fda_mutex);
    if(rf->last_rd == 1)
    {
        if((rf->rd0_len >= RAM_BUF_MAXLEN * RAM_BUF_CNT) || force)
        {
            /* commit chunk of rd0 to compressor */
            rf->rd0_writing = 0;

            if(!force)
            {
                if(rf->rd1_writing)
                {
                    if(fda_chunk_dbg)
                        log_e(LOG_FDA, "[CHUNK] rf,%u rd1 being written to while switching to it ", rf - &ramfiles[0]);
                }
                else
                {
                    if(rf->rd1_len)
                    {
                        if(fda_chunk_dbg)
                            log_e(LOG_FDA, "[CHUNK] rf,%u rd1 data not consumed (%u,%u,%u,%u)", rf - &ramfiles[0], rf->rd0_writing, rf->rd0_len, rf->rd1_writing, rf->rd1_len);
                    }
                    else
                    {
                        if(fda_chunk_dbg)
                            log_o(LOG_FDA, "[CHUNK] rf,%u rd1 data consumed (%u,%u,%u,%u)", rf - &ramfiles[0], rf->rd0_writing, rf->rd0_len, rf->rd1_writing, rf->rd1_len);
                    }
                }

                rf->rd1_writing = 1;
                rf->rd1_len = 0;
                rf->last_rd = 2;
            }
            else
            {
                if(fda_chunk_dbg)
                    log_o(LOG_FDA, "[CHUNK] rf,%u rd0 committed without switching to rd1 (%u,%u,%u,%u)", rf - &ramfiles[0], rf->rd0_writing, rf->rd0_len, rf->rd1_writing, rf->rd1_len);
            }
        }
    }
    else if(rf->last_rd == 2)
    {
        if((rf->rd1_len >= RAM_BUF_MAXLEN * RAM_BUF_CNT) || force)
        {
            /* commit chunk of rd1 to compressor */
            rf->rd1_writing = 0;

            if(!force)
            {
                if(rf->rd0_writing)
                {
                    if(fda_chunk_dbg)
                        log_e(LOG_FDA, "[CHUNK] rf,%u rd0 being written to while switching to it ", rf - &ramfiles[0]);
                }
                else
                {
                    if(rf->rd0_len)
                    {
                        if(fda_chunk_dbg)
                            log_e(LOG_FDA, "[CHUNK] rf,%u rd0 data not consumed (%u,%u,%u,%u)", rf - &ramfiles[0], rf->rd0_writing, rf->rd0_len, rf->rd1_writing, rf->rd1_len);
                    }
                    else
                    {
                        if(fda_chunk_dbg)
                            log_o(LOG_FDA, " [CHUNK] rf,%u rd0 data consumed (%u,%u,%u,%u)", rf - &ramfiles[0], rf->rd0_writing, rf->rd0_len, rf->rd1_writing, rf->rd1_len);
                    }
                }
                
                rf->rd0_writing = 1;
                rf->rd0_len = 0;
                rf->last_rd = 1;
            }
            else
            {
                if(fda_chunk_dbg)
                    log_o(LOG_FDA, " [CHUNK] rf,%u rd1 committed without switching to rd0 (%u,%u,%u,%u)", rf - &ramfiles[0], rf->rd0_writing, rf->rd0_len, rf->rd1_writing, rf->rd1_len);
            }
        }
    }
    else
    {
        // do nothing
    }
    pthread_mutex_unlock(&fda_mutex);

    return 0;
#endif
}

static int truncate_tmpfile(RAM_FILE * rf)
{
    if(rf)
    {
        rf->rd0_len = 0;
        rf->rd0_writing = 0;

        rf->rd1_len = 0;
        rf->rd1_writing = 0;
    }
    
    return 0;
}

static int truncate_emmcfile(RAM_FILE * rf)
{
    int fd;
    int ret;

    if (!file_exists(rf->filePath))
    {
        ret = dir_make_path(rf->filePath, S_IRUSR | S_IWUSR | S_IXUSR, true);
        if (ret != 0)
        {
            log_e(LOG_FDA, "[FDA] %s create failed", rf->filePath);
            return -1;
        }
    }
    
    if ((fd = open(rf->filePath, O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FDA, "[FDA] truncate %s fail (%s)", rf->filePath, strerror(errno));
        return -1;
    }
    close(fd);

    rf->errCnt = 0;
    
    return 0;
}

static void tidy_buf(void)
{
    RAM_FILE * rf = &ramfiles[curIdx];
    
    if(rf->ramDataLen && rf->fileDataLen)
    {
        if(!move_to_emmcfile(rf, 1))
        {
            rf->fileDataLen += rf->ramDataLen;
            log_o(LOG_FDA, " [CHUNK] emmc len after data move %u (tidied %u bytes)", rf->fileDataLen, rf->ramDataLen);
        }
        else
        {
            log_o(LOG_FDA, " [CHUNK] emmc tidy failed");
            writeFail = 1;
        }

        //truncate_tmpfile(rf);
        rf->ramDataLen = 0;
    }
}

static void commit_to_compressor(void)
{
    RAM_FILE * rf = &ramfiles[curIdx];
    
    pthread_mutex_lock(&fda_mutex);
    
    if(!fda_compressor_busy())
    {
        rf->state = RFSTATE_DUMPING;
        fda_compressor_commit(rf);
    
        //  move to other buffer
        log_o(LOG_FDA, " [buf] move to the next");
        curIdx = (curIdx + 1) % RAM_FILE_CNT;
    }
    else
    {
        log_o(LOG_FDA, " [buf] stay on the same");
    }
    
    rf = &ramfiles[curIdx];
    log_o(LOG_FDA, " [buf] saving candata on 0x%x", (unsigned int)rf);
    
    if(rf->state != RFSTATE_IDLE)
    {
        log_e(LOG_FDA, "[FDA] last ramfile buffer was not dumped, so force a reset on it");
    }
    
    //truncate_tmpfile(rf);
    rf->ramDataLen = 0;
    truncate_emmcfile(rf); rf->fileDataLen = 0;
    rf->startTime = 0;
    rf->startUpTime = 0;
    rf->duration = 0;
    rf->state = RFSTATE_IDLE;
    
    pthread_mutex_unlock(&fda_mutex);
}

static unsigned int uptime = 0;
static int base = 0;
static unsigned int lastupper = 0;
static unsigned int upper = 0;
static void asc_formatter(unsigned char * pData, unsigned int len, struct gzFile_s * pZip, unsigned int * pErrCnt)
{
    CAN_MSG msg;
    char line[256];
    char data[16];
    unsigned int ii, jj;  
    unsigned int rstCnt = 0;
    unsigned int errCnt = 0;
    float lower = 0;
    float second;

    for(ii = 0; ii < len / sizeof(CAN_MSG); ii++)
    {
        memcpy(&msg, pData + ii * sizeof(CAN_MSG), sizeof(CAN_MSG));
        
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
            errCnt++;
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
        
        for(jj = 0; jj < msg.len; jj++)
        {
            memset(data, 0, sizeof(data));
            snprintf(data, sizeof(data) - 1, " %02x", msg.Data[jj]);
            strcat(line, data);
        }
        strcat(line, "\n");

        if(ii % ((RAM_BUF_MAXLEN * RAM_BUF_CNT / sizeof(CAN_MSG)) / 10) == 0)
        {
            usleep(500);
        }
        
        if(pZip && (gzwrite(pZip, (char *)line, strlen(line)) != strlen(line)))
        {
            errCnt++;
        }
    }
err:
    if(pErrCnt)
    {
        (*pErrCnt) = (*pErrCnt) + errCnt;
    }
}

static void chunk_compress(void)
{
    unsigned char ii;
    char line[256];
    unsigned long long tickMS_in = tm_get_time();
    unsigned long long tickMS_out;
    static unsigned long long tickMS_last;

    if(!(srv_evt_enable & 0x08) || (!mainReady))
        return;
    
    for(ii = 0; ii < RAM_FILE_CNT; ii++)
    {
        RAM_FILE * rf = &ramfiles[ii];

        if(!tickMS_last || (tickMS_in > tickMS_last + 1000))
        {
            if(fda_chunk_dbg)
                log_o(LOG_FDA, " [CHUNK] period,%u (rd0, %u, %u) (rd1, %u, %u) \n", ii, rf->rd0_writing, rf->rd0_len, rf->rd1_writing, rf->rd1_len);

            if(ii == 1)
                tickMS_last = tickMS_in;
        }
    }
    
    for(ii = 0; ii < RAM_FILE_CNT; ii++)
    {
        RAM_FILE * rf = &ramfiles[ii];
        
        if((!rf->rd0_writing && rf->rd0_len) || (!rf->rd1_writing && rf->rd1_len))
        {
            if(fda_chunk_dbg)
                log_o(LOG_FDA, " [CHUNK] ii,%u (rd0, %u, %u) (rd1, %u, %u) \n", ii, rf->rd0_writing, rf->rd0_len, rf->rd1_writing, rf->rd1_len);
            
            if(!rf->zipfile)
            {
                truncate_emmcfile(rf);
                rf->zipfile = gzopen(rf->filePath, "wb");

                pthread_mutex_unlock(&fda_mutex);
                // create header part
                snprintf(line, sizeof(line) - 1, "//intest tbox:time(%s), %0*u, vin(%s)\n//iccid:%s\ndate %s\nbase hex timestamps absolute\n", \
                getTimeStrSpaced(rf->startTime), 10, rf->startUpTime, ft_getvin(), ft_geticcid(), \
                getAscTimeStr(rf->startTime));

                if(rf->zipfile && (gzwrite(rf->zipfile, (char *)line, strlen(line)) != strlen(line)))
                {
                    rf->errCnt++;
                }
                pthread_mutex_lock(&fda_mutex);
            }
            
            if(!rf->rd0_writing && rf->rd0_len)
            {
                pthread_mutex_unlock(&fda_mutex);
                if(rf->zipfile)
                {
                    asc_formatter(rf->rd0, rf->rd0_len, rf->zipfile, &rf->errCnt);
                }
                pthread_mutex_lock(&fda_mutex);
                rf->rd0_len = 0;

                tickMS_out = tm_get_time();
                if(fda_chunk_dbg){
                    log_o(LOG_FDA, " [CHUNK] ii,%u (rd0, %u, %u) (rd1, %u, %u) rd0 zipped. (timediff: %llu)\n", ii, \
                    rf->rd0_writing, rf->rd0_len, rf->rd1_writing, rf->rd1_len, tickMS_out - tickMS_in);
                }
            }

            if(!rf->rd1_writing && rf->rd1_len)
            {
                pthread_mutex_unlock(&fda_mutex);
                if(rf->zipfile)
                {
                    asc_formatter(rf->rd1, rf->rd1_len, rf->zipfile, &rf->errCnt);
                }
                pthread_mutex_lock(&fda_mutex);
                rf->rd1_len = 0;

                tickMS_out = tm_get_time();
                if(fda_chunk_dbg){
                    log_o(LOG_FDA, " [CHUNK] ii,%u (rd0, %u, %u) (rd1, %u, %u) rd1 zipped. (timediff: %llu)\n", ii, \
                    rf->rd0_writing, rf->rd0_len, rf->rd1_writing, rf->rd1_len, tickMS_out - tickMS_in);
                }
            }
        }
    }
}

static void local_start(void)
{
    RAM_FILE * rf = &ramfiles[curIdx];

    if(rf->startTime || rf->startUpTime)
    {
        log_e(LOG_FDA, "[FDA] repetitive start ...");
    }

    truncate_tmpfile(rf); rf->ramDataLen = 0;
    truncate_emmcfile(rf); rf->fileDataLen = 0;
            
    rf->startTime = getTimeSec();
    rf->startUpTime = ft_get_cantag_uptime();
    rf->duration = 0;

    rf->state = RFSTATE_IDLE;

    g_buf_full = 0;
    wraptimediff = 0;
}

static void local_stop(void)
{
    RAM_FILE * rf = &ramfiles[curIdx];

    if(!rf->startTime || !rf->startUpTime)
    {
        log_e(LOG_FDA, "[FDA] stopping without start ...");
        return;
    }

    if(wraptimediff + ft_get_cantag_uptime() > rf->startUpTime)
    {
        rf->duration = (wraptimediff + ft_get_cantag_uptime() - rf->startUpTime) / 100;
    }
}

static void local_cb(COMPRESSOR_EVT evt, void * p)
{
    switch(evt)
    {
        case COMP_EVT_TIDYUP:
        case COMP_EVT_COMPRESS:
        {
            pthread_mutex_lock(&fda_mutex);
            chunk_compress();
            pthread_mutex_unlock(&fda_mutex);
        }
        break;

        case COMP_EVT_START:
        {
            log_o(LOG_FDA, " [CHUNK] fda file archiving started (doing a flush)");
            RAM_FILE * rf = (RAM_FILE *)p;
            pthread_mutex_lock(&fda_mutex);
            chunk_compress();
            if(rf)
            {
                gzclose(rf->zipfile);
                rf->zipfile = NULL;
            }

            uptime = 0;
            base = 0;
            lastupper = 0;
            upper = 0;
            
            pthread_mutex_unlock(&fda_mutex);
        }
        break;
        
        case COMP_EVT_DONE:
        {
            if(p)
            {
                pthread_mutex_lock(&fda_mutex);
                RAM_FILE * rf = (RAM_FILE *)p;
                if(rf == &ramfiles[curIdx])
                {
                    log_e(LOG_FDA, "[FDA] ramfile being written to can not be released");
                    pthread_mutex_unlock(&fda_mutex);
                    return;
                }

                rf->state = RFSTATE_IDLE;
                pthread_mutex_unlock(&fda_mutex);
            }
            log_o(LOG_FDA, " [CHUNK] fda compress done (gCanLostCnt:%u)", gCanLostCnt);
        }
        break;
        
        default:
        break;
    }
}

static int minimum_size(void)
{
    RAM_FILE * rf = &ramfiles[curIdx];

    if(rf->fileDataLen >= 2000 * 22)
    {
        return 1;
    }
    
    return 0;
}

static int media_sdcard_exist(void)
{
    FILE * file;
    char   pBuf[256] = {0};
    
    file = popen(" df | grep \"/mnt/sdcard\"", "r");
    if (!file)
    {
        log_e(LOG_FDA, "[FDA] df failed , error:%s", strerror(errno));
        return 0;
    }

    memset(pBuf, 0, sizeof(pBuf));
    fread(pBuf, 1, sizeof(pBuf), file);
    pclose(file);

    if(strstr(pBuf, "/mnt/sdcard"))
    {
        log_o(LOG_FDA, "[FDA] emmc.state, found media sdcard");
        return 1;
    }
    else
    {
        return 0;
    }
}

void fda_module_turnon(void)
{
    fda_net_wakeup();
    fda_filemgr_wakeup();
}

void fda_module_turnoff(void)
{
    fda_net_sleep();
    fda_filemgr_sleep();

    mainReady = 0;
    bootUpChk = 1;
}

void fda_init(void)
{
    int ii = 0;

    fda_filemgr_init();
    fda_compressor_init();
    fda_compressor_regcallback(&local_cb);
    fda_net_init();
    
    for(; ii < RAM_FILE_CNT; ii++)
    {
        memset(&ramfiles[ii], 0, sizeof(RAM_FILE)); 
    }
    curIdx = 0;
    
    strcpy(ramfiles[0].filePath, FDA_TMP_PATH"fda0emmc.tmp");
    strcpy(ramfiles[1].filePath, FDA_TMP_PATH"fda1emmc.tmp");

    STBIT(srv_evt_enable,3);
    
    printf(" [L5_STARTUP] fda_init done \n");
    return;
}

void fda_candata_inject(canpdu_t * pdu, unsigned int len)
{
    RAM_FILE * rf = &ramfiles[curIdx];
    static int printctrl;
    CAN_MSG canMsg;
    CAN_MSG * msg = &canMsg;

    memset(msg->Data, 0, 8);
    memcpy(msg->Data, pdu->da08, pdu->size);
    msg->type = 'C';
    msg->uptime = pdu->time;
    msg->miscUptime = 0;
    msg->len = pdu->size;
    msg->port = pdu->port;
    msg->MsgID = pdu->msid;
    len = sizeof(CAN_MSG);

    if(msg->type == 'C' || msg->type == 'O')
    {
        if((rf->state != RFSTATE_DUMPING) && len)
        {
            if(g_buf_full)
            {
                if(printctrl){
                    log_e(LOG_FDA, "[FDA] buf starting to overflow");
                    printctrl = 0;
                }
                return;
            }
            
            if(rf->ramDataLen + len > RAM_BUF_MAXLEN - sizeof(CAN_MSG))
            {
                write_tmpfile(rf, (char *)msg, len);
                rf->ramDataLen += len;

                if(!move_to_emmcfile(rf, 0))
                {
                    rf->fileDataLen += rf->ramDataLen;
                }
                else
                {
                    writeFail = 1;
                }
                
                //truncate_tmpfile(rf);
                rf->ramDataLen = 0;

                if(rf->fileDataLen > 40 * 1024 * 1024)
                {
                    log_o(LOG_FDA, "[FDA] emmc buf file size beyond 40M");
                    g_buf_full = 1;
                    printctrl = 1;
                }
            }
            else
            {
                write_tmpfile(rf, (char *)msg, len);
                rf->ramDataLen += len;
            }
            
            // commit to temp file
            rf->state = RFSTATE_SAVING;
        }
        else
        {
            log_o(LOG_FDA, "[FDA] drop msg due to no buf available");
        }
    }
}

FDA_RET fda_candata_stoplogic(uint8_t type)
{
    static unsigned int lastUptime;
    static unsigned int startUptime;
    static unsigned int frmCnt;
    static unsigned long long gChkStateTime;
    static unsigned int bChecking;

    if(writeFail || bootUpChk)
    {
        if( !bChecking )
        {
            if((fda_check_emmc() == RET_SUCCESS) && (media_sdcard_exist()))
            {
                log_o(LOG_FDA, "[FDA] emmc.state seems ok ...");
            }
            else
            {
                log_o(LOG_FDA, "[FDA] emmc.state seems bad ...");
            }
            bChecking = 1;
            gChkStateTime = tm_get_time();
            mainReady = 0;
            return RET_DROP;
        }
        else if( bChecking && (tm_get_time() > gChkStateTime + 1000) )
        {
            if((fda_check_emmc() == RET_SUCCESS) && (media_sdcard_exist()))
            {
                log_o(LOG_FDA, "[FDA] emmc.state confirm ok ...");
                bChecking = 0;
                writeFail = 0;
                bootUpChk = 0;
            }
            else
            {
                bChecking++;
                gChkStateTime = tm_get_time();
                if(bChecking > 15 * 60) /* 15 mins timeout */
                {
                    log_o(LOG_FDA, "[FDA] emmc.state fault for 15 mins, reset 4G ...");
                    //pm_send_evt(MPU_MID_DEV, PM_EVT_RESTART_4G_REQ);
                }
                return RET_DROP;
            }
        }
        else
        {
            return RET_DROP;
        }
    }
    
    if(!mainReady)
    {
        if(!dev_is_time_syn()) /* wait till time synced */
        {
            return RET_DROP;
        }

        if (!file_exists(FDA_TMP_PATH))
        {
            dir_make_path(FDA_TMP_PATH, S_IRUSR | S_IWUSR | S_IXUSR, false);
        }

        if (!file_exists(FDA_DATA_PATH))
        {
            dir_make_path(FDA_DATA_PATH, S_IRUSR | S_IWUSR | S_IXUSR, false);
        }

        if (!file_exists(FDA_CMD_PATH))
        {
            dir_make_path(FDA_CMD_PATH, S_IRUSR | S_IWUSR | S_IXUSR, false);
        }

        if (!file_exists(FDA_PROGRESS_PATH))
        {
            dir_make_path(FDA_PROGRESS_PATH, S_IRUSR | S_IWUSR | S_IXUSR, false);
        }
    }
    mainReady = 1;
    
    if(type == 'C')
    {
        if(++frmCnt > 2)
        {
            unsigned int curUptime = ft_get_cantag_uptime();
            
            if(curUptime < lastUptime)
            {
                log_e(LOG_FDA, "[FDA] ms time wrapped");
                startUptime -= (lastUptime - curUptime);
                wraptimediff += (lastUptime - curUptime);
            }

            if(srv_evt_enable & 0x08){
                lastUptime = curUptime;
            }
            //log_o(LOG_FDA, " msgid 0x%x, data0:%x, data1:%x", msg->msgid, msg->Data[0], msg->Data[1]);
        }
    }
    
    if(fdaState == FDA_STATE_IDLE)
    {
        if(lastUptime && (ft_get_cantag_uptime() <= lastUptime + FULLDATA_ACQUIRE_TMO2))
        {
            // signal start of compressor
            fda_compressor_start();
            local_start();
            startUptime = ft_get_cantag_uptime();

            fdaState = FDA_STATE_STARTED;
            log_o(LOG_FDA, "[FDA] idle to start");
        }
    }
    else
    {
        if(fdaState == FDA_STATE_STARTED)
        {
            if(fda_compressor_busy() == 0)
            {
                if(g_buf_full)
                {
                    local_stop();
                    tidy_buf();
                    commit_to_compressor();
                    local_start();
                    
                    // start new acquire
                    startUptime = ft_get_cantag_uptime();

                    log_o(LOG_FDA, "[FDA] spawn a new file (due to full)");
                    g_buf_full = 0;
                }
                else if(ft_get_cantag_uptime() >= lastUptime + FULLDATA_ACQUIRE_TMO0)
                {
                    local_stop();
                    tidy_buf();
                    commit_to_compressor();
                    
                    // signal stop of compressor
                    fda_compressor_stop();
                    
                    fdaState = FDA_STATE_STOPPED;
                    log_o(LOG_FDA, "[FDA] spawn a new file(due to 8sec, then stop)");
                }
                else if((ft_get_cantag_uptime() >= startUptime + FULLDATA_ACQUIRE_TMO1) && (minimum_size()))
                {
                    local_stop();
                    tidy_buf();
                    commit_to_compressor();
                    local_start();
                    
                    // start new acquire
                    startUptime = ft_get_cantag_uptime();

                    log_o(LOG_FDA, "[FDA] spawn a new file(due to period)");
                }
            }
            else
            {
                if(type == 'C' && g_buf_full)
                {
                    gCanLostCnt++;
                }
            }
        }
        else
        {
            if(ft_get_cantag_uptime() <= lastUptime + FULLDATA_ACQUIRE_TMO2)
            {
                // signal start of compressor
                fda_compressor_start();
                local_start();
                
                startUptime = ft_get_cantag_uptime();
                
                fdaState = FDA_STATE_STARTED;
                log_o(LOG_FDA, "[FDA] stop to start");
            }
        }
    }
 
    if(fdaState == FDA_STATE_STARTED)
    {
        return RET_ACCEPT;
    }

    return RET_DROP;
}

int fda_main_ready(void)
{
    return mainReady;
}

