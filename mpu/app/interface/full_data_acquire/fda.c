
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/time.h>
#include <dirent.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <linux/if_packet.h>
#include <net/ethernet.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <poll.h>
#include "dir.h"
#include "file.h"
#include "dev_api.h"
#include "fda.h"
#include "diag.h"
#include "pm_api.h"
#include "zlib.h"
#include "timer.h"
#include "predef.h"

extern bool dev_is_time_syn(void);
extern char * ft_getvin();
extern char * ft_geticcid();

extern char srv_evt_enable;

extern uint32_t g_hardtype;

//extern unsigned char fda_chunk_dbg;
unsigned char fda_chunk_dbg = 0;
unsigned char fda_data_source = 1; /* 0: can (default)   1: udp */
unsigned char fda_udp_dbg = 0;

#define PARSE_WITHOUT_VLAN     (1)
#define FULLDATA_ACQUIRE_TMO0  (8 * 1000)
#define FULLDATA_ACQUIRE_TMO1  (10 * 60 * 1000)
#define FULLDATA_ACQUIRE_TMO2  (5 * 100)

#define STBIT(a,b)				(a |= (1<<b))
#define CLBIT(a,b)				(a &= ~(1<<b))

#define BIN2CHAR(ch) (((ch) > ' ' && (ch) <= '~') ? (ch) : '.')

static void fill_dword(char * pDst, uint32_t data)
{
    pDst[3] = ((data >> 24) & 0x000000ff);
    pDst[2] = ((data >> 16) & 0x000000ff);
    pDst[1] = ((data >> 8) & 0x000000ff);
    pDst[0] = ((data ) & 0x000000ff);
}

static void fill_word(char * pDst, uint32_t data)
{
    pDst[1] = ((data >> 8) & 0x000000ff);
    pDst[0] = ((data ) & 0x000000ff);
}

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

static unsigned int gNoDataCnt;
static unsigned int g_counter;

extern uint32_t ft_get_cantag_uptime(void);

static void dump_hex_bytes(unsigned char *buf, int len, const char *funcname, int line)
{
    char membuf[1024] = {0};
    unsigned char *ptr = (unsigned char *) buf;
    char *ibuf = membuf;
    int i, j;
    int len1, len2;

    printf("DUMPHEX: func %s, line %d, len %d\r\n", funcname, line, len);
    len1 = len / 16 * 16;
    len2 = len % 16;
    ibuf[0] = 0;

    for (i = 0; i < len1; i += 16)
    {
        ibuf = membuf;
        sprintf(ibuf, "0x%08X  ", (int) buf + i);
        ibuf += 12;

        for (j = 0; j < 16; j++)
        {
            sprintf(ibuf, "%02X ", ptr[j]);
            ibuf += 3;
        }

        sprintf(ibuf, "  ");
        ibuf += 2;

        for (j = 0; j < 16; j++)
        {
            sprintf(ibuf, "%c", BIN2CHAR(ptr[j]));
            ibuf++;
        }

        sprintf(ibuf, "\r\n");
        printf("%s", membuf);
        ptr += 16;
    }

    if (len2 == 0)
    {
        return;
    }

    ibuf = membuf;
    sprintf(ibuf, "0x%08X  ", (int) buf + ((len >> 4) << 4));
    ibuf += 12;

    for (i = 0; i < len2; i++)
    {
        sprintf(ibuf, "%02X ", ptr[i]);
        ibuf += 3;
    }

    for (i = len2; i < 16; i++)
    {
        sprintf(ibuf, "   ");
        ibuf += 3;
    }

    sprintf(ibuf, "  ");
    ibuf += 2;

    for (i = 0; i < len2; i++)
    {
        sprintf(ibuf, "%c", BIN2CHAR(ptr[i]));
        ibuf += 1;
    }

    sprintf(ibuf, "\r\n");

    printf("%s\r\n", membuf);
}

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

static char * getDir(canpdu_t * msg)
{
    if(msg->dir == 1)
    {
        return "Tx";
    }

    return "Rx";
}

static uint8_t getDLC(uint8_t size)
{
    if(size == 64){
        return 0xF;
    }else if(size == 48){
        return 0xE;
    }else if(size == 32){
        return 0xD;
    }else if(size == 24){
        return 0xC;
    }else if(size == 20){
        return 0xB;
    }else if(size == 16){
        return 0xA;
    }else if(size == 12){
        return 0x9;
    }else{
        return size;
    }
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
                printf(" [CHUNK] rf,%u write exceeds rd0 len (%u,%u,%u,%u)\n", rf - &ramfiles[0], rf->rd0_writing, rf->rd0_len, rf->rd1_writing, rf->rd1_len);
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
                printf(" [CHUNK] rf,%u write exceeds rd1 len (%u,%u,%u,%u)\n", rf - &ramfiles[0], rf->rd0_writing, rf->rd0_len, rf->rd1_writing, rf->rd1_len);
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
        if(rf->rd0_len || force)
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
        if(rf->rd1_len || force)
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

static void pcap_formatter(unsigned char * pData, unsigned int len, struct gzFile_s * pZip, unsigned int * pErrCnt)
{
    unsigned int ii;
    unsigned int errCnt = 0;
    unsigned int leftLen = len;

    //dump_hex_bytes(pData, 512, __FUNCTION__, __LINE__);
    
    for(ii = 0; leftLen && (ii < ROUND_DIV(len,(unsigned int)SINGLE_UDP_MAX_LEN)); ii++)
    {
        unsigned int thisLen = (leftLen < SINGLE_UDP_MAX_LEN) ? leftLen : SINGLE_UDP_MAX_LEN;
        
        if(ii % ((RAM_BUF_MAXLEN * RAM_BUF_CNT / sizeof(CAN_MSG)) / 10) == 0)
        {
            usleep(500);
        }
        
        if(pZip && (gzwrite(pZip, (char *)pData, thisLen) != thisLen))
        {
            errCnt++;
        }

        if(leftLen >= SINGLE_UDP_MAX_LEN){
            pData += SINGLE_UDP_MAX_LEN;
            leftLen -= SINGLE_UDP_MAX_LEN;
        }
    }

    if(pErrCnt)
    {
        (*pErrCnt) += errCnt;
    }
}

static unsigned int uptime = 0;
static int base = 0;
static int lastUS = 0;
static void asc_formatter(unsigned char * pData, unsigned int len, struct gzFile_s * pZip, unsigned int * pErrCnt)
{
    unsigned int ii, jj, usedLen = 0, us;  
    unsigned int rstCnt = 0;
    unsigned int errCnt = 0;
    char line[512];
    char data[16];
    canpdu_t *  pdu;
    canpdu_64_t frame;

    for(ii = 0; usedLen < len; ii++)
    {        
        if(((uint32_t)pData & 7) == 0){
            pdu = (canpdu_t *)pData;
        }else{
            memcpy((char *)&frame, pData, sizeof(canpdu_t) + 64);
            pdu = (canpdu_t *)&frame;
        }

        pData += (sizeof(canpdu_t) + pdu->size);
        usedLen += (sizeof(canpdu_t) + pdu->size);
        
        // miscUptime: 49999 480000
        //snprintf(line, sizeof(line) - 1, "%0*u %0*u %01u %01u %08x", 10, msg.uptime, 10, msg.miscUptime, msg.port, msg.exten, msg.msgid);
        if(!uptime)
        {
            uptime = pdu->rts;
        }

        if(pdu->rts >= uptime)
        {
            us = pdu->rts + base - uptime;
            lastUS = us;
        }
        else
        {
            log_e(LOG_FDA, "[FDA] us time wrapped (timeline reset, %u) lastUS 0x%x, curUS 0x%x", rstCnt++, lastUS, pdu->rts);

            us = lastUS + pdu->rts;
            base = us;
            uptime = pdu->rts;
        }

        // 0180898988 0000040204  0.038041 1 1 00000210 11 22 33 44 55 66 77 88
        // snprintf(line, sizeof(line) - 1, "%0*u %0*u %9.6f %01u %01u %08x", 10, msg.uptime, 10, msg.miscUptime, second, msg.port, msg.exten, msg.msgid);
        if(pdu->fdf){
            if(pdu->ide){
                snprintf(line, sizeof(line) - 1, "%u.%06u CANFD   %01u %s        %08Xx                                   %d  0  %01X %u", \
                us / (1000 * 1000), us % (1000 * 1000), pdu->port, getDir(pdu),  pdu->msid, (pdu->size > 8)?0:1, getDLC(pdu->size), pdu->size);
            }else{
                snprintf(line, sizeof(line) - 1, "%u.%06u CANFD   %01u %s        %03Xh                                   %d  0  %01X %u", \
                us / (1000 * 1000), us % (1000 * 1000), pdu->port, getDir(pdu),  pdu->msid, (pdu->size > 8)?0:1, getDLC(pdu->size), pdu->size);
            }
        }else{
            if(pdu->ide){
                snprintf(line, sizeof(line) - 1, "%u.%06u %01u %xx %s d %u", us / (1000 * 1000), us % (1000 * 1000), pdu->port, pdu->msid & 0x1fffffff, getDir(pdu), pdu->size);
            }else{
                snprintf(line, sizeof(line) - 1, "%u.%06u %01u %x %s d %u", us / (1000 * 1000), us % (1000 * 1000), pdu->port, pdu->msid, getDir(pdu), pdu->size);
            }
        }

        for(jj = 0; jj < pdu->size; jj++)
        {
            int size;
            
            //memset(data, 0, sizeof(data));
            size = snprintf(data, sizeof(data) - 1, " %02x", pdu->da08[jj]);
            data[size] = 0;
            strcat(line, data);
        }

        if(pdu->fdf)
        {
            int size;
            char numStr[128];
            
            size = snprintf(numStr, sizeof(numStr) - 1, "    0  0   %u 0 0 0 0 0", ++g_counter);
            numStr[size] = 0;
            strcat(line, numStr);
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
                if(fda_data_source){
                    // create header part for pcap
                    fill_dword(line,      0xA1B2C3D4); /* magic number with microsecond selected */
                    fill_word (line + 4,  0x2); /* major version 2 */
                    fill_word (line + 6,  0x4); /* minor version 4 */
                    fill_dword(line + 8 , 0x0); /* reserved */
                    fill_dword(line + 12, 0x0); /* reserved */
                    fill_dword(line + 16, 65535); /* snaplen */
                    fill_word (line + 20, 0x0001); /* FCS and F */
                    fill_word (line + 22, 0x0000); /* LinkType */
                    if(rf->zipfile && (gzwrite(rf->zipfile, (char *)line, 24) != 24))
                    {
                        rf->errCnt++;
                    }
                }else{
                    // create header part for asc
                    snprintf(line, sizeof(line) - 1, "//intest tbox:time(%s), %0*u, vin(%s)\n//iccid:%s\ndate %s\nbase hex timestamps absolute\n", \
                    getTimeStrSpaced(rf->startTime), 10, rf->startUpTime, ft_getvin(), ft_geticcid(), \
                    getAscTimeStr(rf->startTime));
                    if(rf->zipfile && (gzwrite(rf->zipfile, (char *)line, strlen(line)) != strlen(line)))
                    {
                        rf->errCnt++;
                    }
                    g_counter = 0;
                }
                pthread_mutex_lock(&fda_mutex);
            }
            
            if(!rf->rd0_writing && rf->rd0_len)
            {
                pthread_mutex_unlock(&fda_mutex);
                if(rf->zipfile)
                {
                    if(fda_data_source){
                        pcap_formatter(rf->rd0, rf->rd0_len, rf->zipfile, &rf->errCnt);
                    }else{
                        asc_formatter(rf->rd0, rf->rd0_len, rf->zipfile, &rf->errCnt);
                    }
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
                    if(fda_data_source){
                        pcap_formatter(rf->rd1, rf->rd1_len, rf->zipfile, &rf->errCnt);
                    }else{
                        asc_formatter(rf->rd1, rf->rd1_len, rf->zipfile, &rf->errCnt);
                    }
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
        rf->duration = (wraptimediff + ft_get_cantag_uptime() - rf->startUpTime) / 1000;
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
            lastUS = 0;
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

    if(g_hardtype == 0x33){
        fda_data_source = 0;
    }

    fda_filemgr_init();
    fda_compressor_init();
    fda_compressor_regcallback(&local_cb);
    fda_net_init();
    fda_udp_run();
    
    for(; ii < RAM_FILE_CNT; ii++)
    {
        memset(&ramfiles[ii], 0, sizeof(RAM_FILE)); 
    }
    curIdx = 0;
    
    strcpy(ramfiles[0].filePath, FDA_TMP_PATH"fda0emmc.tmp");
    strcpy(ramfiles[1].filePath, FDA_TMP_PATH"fda1emmc.tmp");
    
    printf(" [L5_STARTUP] fda_init done (data src: %s)\n", fda_data_source ? "udp" : "can");
    return;
}

void fda_candata_inject(canpdu_t * pdu, unsigned int len)
{
    RAM_FILE * rf = &ramfiles[curIdx];
    static int printctrl;
    static char maxPrintCnt;

    if(pdu->size == 0 || pdu->size > 64){
        if(maxPrintCnt <= 2){
            log_e(LOG_FDA, "[FDA] injecting invalid can frame, id 0x%x, size %u", pdu->msid, pdu->size);
            maxPrintCnt++;
        }
        
        return;
    }
    maxPrintCnt = 0;
    
    len = sizeof(canpdu_t) + pdu->size;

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
        
        if(rf->ramDataLen + len > RAM_BUF_MAXLEN - (sizeof(canpdu_t) + 64))
        {
            write_tmpfile(rf, (char *)pdu, len);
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
            write_tmpfile(rf, (char *)pdu, len);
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

void fda_udpdata_inject(char * msg, uint32_t len)
{
    RAM_FILE * rf = &ramfiles[curIdx];
    static int printctrl;

    if((rf->state != RFSTATE_DUMPING) && len)
    {
        uint32_t captured_len;
        uint32_t original_len;
        struct timeval tv;
            
        if(g_buf_full)
        {
            if(printctrl){
                log_e(LOG_FDA, "[FDA] buf starting to overflow");
                printctrl = 0;
            }
            return;
        }

        gettimeofday(&tv, NULL);
        //log_o(LOG_FDA, "[FDA] fda_udpdata_inject size %u + 16, sec %u us %u, %u, %u", len, tv.tv_sec, tv.tv_usec, rf->ramDataLen + len, RAM_BUF_MAXLEN - SINGLE_UDP_MAX_LEN);
        
        msg -= PCAP_HEADER_LEN;
        captured_len = len;
        original_len = len;
        fill_dword(msg,      tv.tv_sec);
        fill_dword(msg + 4,  tv.tv_usec);
        fill_dword(msg + 8,  captured_len);
        fill_dword(msg + 12, original_len);

        //dump_hex_bytes(msg, len, __FUNCTION__, __LINE__);
        len += PCAP_HEADER_LEN;
        
        if(rf->ramDataLen + len > RAM_BUF_MAXLEN - SINGLE_UDP_MAX_LEN)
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
    
    if((type == 'C') || (type == 'U'))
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
            log_o(LOG_FDA, "[FDA] idle to start (data source %s)", fda_data_source ? "udp":"can");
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
                if((type == 'C' || type == 'U') && g_buf_full)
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

#define MSGID 0xFFFF8100

#if PARSE_WITHOUT_VLAN
/* NO VLAN TAG */
#define GET_PACK_LEN(x) ((src[42 - 4] << 8) + src[43 - 4] + 38 - 4)
static char udp_pack[SINGLE_UDP_MAX_LEN + PCAP_HEADER_LEN];
static char udp_buf_array[SINGLE_UDP_MAX_LEN * 2 + PCAP_HEADER_LEN];
static char udp_frac_buf_array[SINGLE_UDP_MAX_LEN * 3 + PCAP_HEADER_LEN];
#else
/* VLAN TAGGED */
#define GET_PACK_LEN(x) ((src[42] << 8) + src[43] + 38)
static char udp_buf_array[SINGLE_UDP_MAX_LEN * 4 * 16 + PCAP_HEADER_LEN];
static char udp_frac_buf_array[SINGLE_UDP_MAX_LEN * 4 * 32 + PCAP_HEADER_LEN];
#endif

static char * udp_buf = udp_buf_array + PCAP_HDR_OFFSET;
static char * udp_frac_buf = udp_frac_buf_array + PCAP_HDR_OFFSET;
static uint32_t frac_len;
static pthread_t fda_udp_tid;
static long long get_tick(void)
{
    struct timespec spec;
    long long ms;
    
    clock_gettime(CLOCK_REALTIME, &spec);
    ms = spec.tv_sec * 1000 + spec.tv_nsec / 1000000;
    
    return  ms;
}

static void deposit_someip_fraction(char * pFrac, uint32_t fracLen)
{
    if(!fracLen){
        if(fda_udp_dbg) printf("[sbuf] deposit return\n");
        return;
    }
    
    if((pFrac >= udp_frac_buf) && (pFrac < (udp_frac_buf + SINGLE_UDP_MAX_LEN * 3)))
    {
        if(fda_udp_dbg) printf("[sbuf] reposition %d bytes onto frac buf start with frac_len %u\n", fracLen, frac_len);
        /* reposition at the beginning of the buf */
        memcpy(udp_frac_buf, pFrac, fracLen);
        frac_len = fracLen;
    }
    else
    {
        if((frac_len + fracLen) <= SINGLE_UDP_MAX_LEN * 3){
            if(fda_udp_dbg) printf("[sbuf] deposit %d bytes into frac buf with frac_len %d\n", fracLen, frac_len);
            memcpy(udp_frac_buf + frac_len, pFrac, fracLen);
            frac_len += fracLen;
        }else{
            log_e(LOG_FDA, "[FDA][sbuf] frac buf overflow, frac_len %u, thisLen %u", frac_len, fracLen);
        }
    }
    
    return;
}

static uint8_t get_someip_packet(char ** pSrc, uint32_t ** pSrcLen, char ** pPack, uint32_t * pPackLen)
{
    if(fda_udp_dbg) printf("[sbuf] get_someip_packet in,  *pSrc 0x%x, srcLen %u \n", *pSrc, *(*pSrcLen));
    
    if(frac_len && (*pSrc == udp_buf))
    {
        deposit_someip_fraction(*pSrc, *(*pSrcLen));
        *pSrc = udp_frac_buf;
        *pSrcLen = &frac_len;
    }

    if(fda_udp_dbg) printf("[sbuf] get_someip_packet 0x%x (udp_buf 0x%x, udp_frac_buf 0x%x)\n", *pSrc, udp_buf, udp_frac_buf);
    
    while(*(*pSrcLen) > 46){
        uint32_t skipLen = 1;
        char * src = *pSrc;

        /* match dest port 50002 and src port 500001, dest IP 172.16.5.74 and UDP and EthType 0x8100 or 0x0800 */
#if PARSE_WITHOUT_VLAN
        if( src[12] == 0x08 && src[13] == 0x00 && \
            src[23] == 0x11 && src[30] == 0xac && src[31] == 0x10 && src[32] == 0x05 && src[33] == 0x4a && \
            src[34] == 0xc3 && src[35] == 0x51 && src[36] == 0xc3 && src[37] == 0x52)
#else
        if( src[12] == 0x81 && src[13] == 0x00 && \
            src[27] == 0x11 && src[34] == 0xac && src[35] == 0x10 && src[36] == 0x05 && src[37] == 0x4a && \
            src[38] == 0xc3 && src[39] == 0x51 && src[40] == 0xc3 && src[41] == 0x52)
#endif
        {
            if(GET_PACK_LEN(src) <= (*(*pSrcLen))){
                *pPack = src;
                *pPackLen = GET_PACK_LEN(src);
                skipLen = GET_PACK_LEN(src);
            }else{
                if(GET_PACK_LEN(src) > SINGLE_UDP_MAX_LEN){
                    /* if Length in the SOMEIP header is too larget, then skip the header */
                    (*pSrc) += 46;
                    (*(*pSrcLen)) -= 46;
                    *pPack = 0;
                    *pPackLen = 0;
                    if(fda_udp_dbg) printf("[sbuf] skip header 46 bytes, due to len(%u) in hdr too large\n", GET_PACK_LEN(src));
                    return 1;
                }
                return 0;
            }
        }
        
        (*pSrc) += skipLen;
        (*(*pSrcLen)) -= skipLen;

        if(skipLen > 1){
            if(fda_udp_dbg) printf("[sbuf] pack 0x%x, pLen %u(0x%x), 0x%02x 0x%02x 0x%02x 0x%02x, leftLen %u\n", \
            *pPack, *pPackLen, *pPackLen, (*pPack)[0], (*pPack)[1], (*pPack)[2], (*pPack)[3], *(*pSrcLen));
            return 1;
        }
    }

    return 0;
}

void * udp_source(void) {
    int sockfd;
    struct sockaddr_in client_addr;
    socklen_t addr_len = sizeof(client_addr);
    int port = 50002;
    long long lastMs = get_tick();
    int recvBytes = 0;
    int influx_spd;
    int flags;
    uint64_t recvSum = 0;

#if 1
    ssize_t recv_len;
    struct sockaddr_ll sll;
    char * if_name = "eth0.5";

    sockfd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
    if (sockfd < 0) {
        log_e(LOG_FDA, "[FDA] udp socket create fail");
        return 0;
    }

    // Prepare the sockaddr_ll structure for binding
    memset(&sll, 0, sizeof(sll));
    sll.sll_family = AF_PACKET;
    sll.sll_protocol = htons(ETH_P_ALL);
    sll.sll_ifindex = if_nametoindex(if_name);
    if(sll.sll_ifindex == 0){
        log_e(LOG_FDA, "[FDA] if_nametoindex fail");
        close(sockfd);
        return 0;
    }

    // Bind the socket to the specified interface
    if (bind(sockfd, (struct sockaddr *)&sll, sizeof(sll)) < 0) {
        log_e(LOG_FDA, "[FDA] bind fail");
        close(sockfd);
        return 0;
    }

    flags = fcntl(sockfd, F_GETFL, 0);
    if (flags == -1) {
        close(sockfd);
        log_e(LOG_FDA, "[FDA] udp socket get flag failed");
        return 0;
    }
    
    if (fcntl(sockfd, F_SETFL, flags | O_NONBLOCK) == -1) {
        close(sockfd);
        log_e(LOG_FDA, "[FDA] udp socket set nonblock failed");
        return 0;
    }

    log_o(LOG_FDA, "[FDA] udp receiver started, bind on dst port %d success", port);
    
    while (1) {
        char * cur, * packet;
        uint32_t * pLen, packLen;

        if(!(srv_evt_enable & 0x08)){
            sleep(1);
            continue;
        }
        
        recv_len = recvfrom(sockfd, udp_buf, SINGLE_UDP_MAX_LEN * 2, 0, (struct sockaddr *)&client_addr, &addr_len);
        if (recv_len <= 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                if((gNoDataCnt++ % (60 * 100)) == 0){
                    log_o(LOG_FDA, "[FDA] udp socket recv no data now, total %llu (%llu M) bytes recvd", recvSum, recvSum / (1024 * 1024));
                }
            }else{
                log_o(LOG_FDA, "[FDA] udp socket recv fail, %d, %s", recv_len, strerror(errno));
            }
            
            fda_candata_stoplogic('T');
            usleep(10 * 1000);
            continue;
        }

        /* measure byte rate every 60 second */
        recvBytes += recv_len;
        recvSum += recv_len;
        if(get_tick() > lastMs + (60 * 1000))
        {
            influx_spd = recvBytes;
            recvBytes = 0;
            log_o(LOG_FDA, " recv %d bytes from %s:%d (influx: %d Bps)\n", recv_len, inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port), influx_spd / 60);
            lastMs = get_tick();
        }

        /* someip packet parse and inject */
        cur = udp_buf;
        pLen = (uint32_t *)&recv_len;
        packet = NULL;
        packLen = 0;
        if(fda_udp_dbg) printf("\n[sbuf] --- udp received %u \n", recv_len);
        
        while(get_someip_packet(&cur, &pLen, &packet, &packLen)){
            if(packet && packLen){
                if(fda_candata_stoplogic('U') == RET_ACCEPT){
                    //dump_hex_bytes(packet, 64, __FUNCTION__, __LINE__);
                    if(packLen + 4 <= SINGLE_UDP_MAX_LEN){
                        char * pPack = udp_pack + PCAP_HEADER_LEN;
                        memcpy(pPack, packet, 12);
                        pPack[12] = 0x81;
                        pPack[13] = 0x00;
                        pPack[14] = 0x20;
                        pPack[15] = 0x05;
                        memcpy(pPack + 16, packet + 12, packLen - 12);
                        fda_udpdata_inject(pPack, packLen + 4);
                    }
                }
            }
            
            if(fda_udp_dbg) printf("[sbuf] --- loop leftLen %u \n", *pLen);
        };

        if(fda_udp_dbg) printf("[sbuf] --- deposit_someip_fraction %u \n", *pLen);
        deposit_someip_fraction(cur, *pLen);
    }

    close(sockfd);
#else
    struct sockaddr_ll sll;
    char * if_name = "eth0";
    int version = TPACKET_V3;
    struct tpacket_req3 req;
    size_t total_size;
    uint8_t * ring;
    struct pollfd pfd;
    
    sockfd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
    if (sockfd < 0) {
        log_e(LOG_FDA, "[FDA] udp socket create fail");
        return 0;
    }

    if (setsockopt(sockfd, SOL_PACKET, PACKET_VERSION, &version, sizeof(version)) == -1) {
        log_e(LOG_FDA, "[FDA] setsockopt PACKET_VERSION fail");
        return 0;
    }

    // ring buffer parameters
    req.tp_block_size = 4096 * 4;     // Must be a multiple of PAGE_SIZE
    req.tp_block_nr = 16;             // Number of blocks
    req.tp_frame_size = 4096;         // Size of each frame
    req.tp_frame_nr = (req.tp_block_size * req.tp_block_nr) / req.tp_frame_size;
    req.tp_retire_blk_tov = 100;    // Block timeout in milliseconds
    req.tp_feature_req_word = 0;    // Optional features
    if (setsockopt(sockfd, SOL_PACKET, PACKET_RX_RING, &req, sizeof(req)) == -1){
        log_e(LOG_FDA, "[FDA] setsockopt PACKET_RX_RING fail");
        return 0;
    }

    total_size = req.tp_block_size * req.tp_block_nr;
    ring = mmap(NULL, total_size, PROT_READ | PROT_WRITE, MAP_SHARED, sockfd, 0);
    if (ring == MAP_FAILED) {
        log_e(LOG_FDA, "[FDA] mmap fail");
        return 0;
    }

    // Prepare the sockaddr_ll structure for binding
    memset(&sll, 0, sizeof(sll));
    sll.sll_family = AF_PACKET;
    sll.sll_protocol = htons(ETH_P_ALL);
    sll.sll_ifindex = if_nametoindex(if_name);
    if(sll.sll_ifindex == 0){
        log_e(LOG_FDA, "[FDA] if_nametoindex fail");
        close(sockfd);
        return 0;
    }

    // Bind the socket to the specified interface
    if (bind(sockfd, (struct sockaddr *)&sll, sizeof(sll)) < 0) {
        log_e(LOG_FDA, "[FDA] bind fail");
        close(sockfd);
        return 0;
    }

    flags = fcntl(sockfd, F_GETFL, 0);
    if (flags == -1) {
        close(sockfd);
        log_e(LOG_FDA, "[FDA] udp socket get flag failed");
        return 0;
    }
    
    if (fcntl(sockfd, F_SETFL, flags | O_NONBLOCK) == -1) {
        close(sockfd);
        log_e(LOG_FDA, "[FDA] udp socket set nonblock failed");
        return 0;
    }

    log_o(LOG_FDA, "[FDA] udp receiver started, bind on dst port %d success", port);
    
    while (1) {
        char * cur, * packet;
        uint32_t * pLen, packLen;
        unsigned char *current_block;
        struct tpacket_block_desc *pbd;
        struct tpacket3_hdr *ppd;
        unsigned char *frame_ptr;
        uint32_t block_num;
        uint32_t bytes = 0;
        
        if(!(srv_evt_enable & 0x08)){
            sleep(1);
            continue;
        }
        
        pfd.fd = sockfd;
        pfd.events = POLLIN | POLLRDNORM;
        pfd.revents = 0;
        int ret = poll(&pfd, 1, 500);
        if(ret <= 0){
            if((gNoDataCnt++ % (60 * 100)) == 0){
                log_o(LOG_FDA, "[FDA] udp socket recv no data now, total %llu (%llu M) bytes recvd", recvSum, recvSum / (1024 * 1024));
            }
            
            fda_candata_stoplogic('T');
            usleep(10 * 1000);
            continue;
        }

        for(block_num = 0; block_num < req.tp_block_nr; block_num++){
            pbd = (struct block_desc *)(ring + req.tp_block_size * block_num);

            if ((pbd->hdr.bh1.block_status & TP_STATUS_USER) == 1){
                int num_pkts = pbd->hdr.bh1.num_pkts, i;
                struct tpacket3_hdr *ppd;

                printf(" block_num %u num_pkts %u pbd %x\n", block_num, num_pkts, pbd);
                ppd = (struct tpacket3_hdr *) ((uint8_t *) pbd + pbd->hdr.bh1.offset_to_first_pkt);
                for (i = 0; i < num_pkts; ++i) {
                    //dump_hex_bytes((unsigned char *)ppd + ppd->tp_mac, 64, __FUNCTION__, __LINE__);

                    if (ppd->tp_status & TP_STATUS_VLAN_VALID) {
                        // The raw TCI value (VLAN ID + PCP) is in host byte order
                        uint16_t tci = ppd->hv1.tp_vlan_tci;

                        // The VLAN ID is bits 0-11 of the TCI
                        uint16_t vlan_id = tci & 0x0FFF;

                        printf(" vlan id %x, tci %x snaplen %u, tp_mac %u\n", vlan_id, tci, ppd->tp_snaplen, ppd->tp_mac);

                        // Optional: Reconstruct the 802.1Q header in the payload
                        // You would prepend the 4-byte tag to the data if required for forwarding/processing

                        if(vlan_id == 5){
                            memcpy(udp_buf + bytes, (unsigned char *)ppd + ppd->tp_mac, 12);
                            udp_buf[bytes + 12] = 0x81;
                            udp_buf[bytes + 13] = 0x00;
                            udp_buf[bytes + 14] = tci >> 8;
                            udp_buf[bytes + 15] = tci;
                            memcpy(udp_buf + bytes + 16, (unsigned char *)ppd + ppd->tp_mac + 12, ppd->tp_snaplen - 12);

                            //dump_hex_bytes((unsigned char *)udp_buf + bytes, 64, __FUNCTION__, __LINE__);

                            bytes += (ppd->tp_snaplen + 4);
                            ppd = (struct tpacket3_hdr *) ((uint8_t *) ppd + ppd->tp_next_offset);
                        }
                    }
                }
                
                pbd->hdr.bh1.block_status = TP_STATUS_KERNEL;
            }
        }

        /* measure byte rate every 60 second */
        recvBytes += bytes;
        recvSum += bytes;
        if(get_tick() > lastMs + (60 * 1000))
        {
            influx_spd = recvBytes;
            recvBytes = 0;
            log_o(LOG_FDA, " recv %d bytes from %s:%d (influx: %d Bps)\n", bytes, inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port), influx_spd / 60);
            lastMs = get_tick();
        }

        /* someip packet parse and inject */
        cur = udp_buf;
        pLen = (uint32_t *)&bytes;
        packet = NULL;
        packLen = 0;
        if(fda_udp_dbg) printf("\n[sbuf] --- udp received %u \n", bytes);

        while(get_someip_packet(&cur, &pLen, &packet, &packLen)){
            if(packet && packLen){
                if(fda_candata_stoplogic('U') == RET_ACCEPT){
                    dump_hex_bytes(packet, 32, __FUNCTION__, __LINE__);
                    fda_udpdata_inject(packet, packLen);
                }
            }
            
            if(fda_udp_dbg) printf("[sbuf] --- loop leftLen %u \n", *pLen);
        };
        
        if(fda_udp_dbg) printf("[sbuf] --- deposit_someip_fraction %u \n", *pLen);
        deposit_someip_fraction(cur, *pLen);
    }

    close(sockfd);
#endif
    return 0;
}

int fda_udp_run(void)
{
    int ret;
    pthread_attr_t ta;

    if(fda_data_source){
        pthread_attr_init(&ta);
        pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);

        ret = pthread_create(&fda_udp_tid, &ta, (void *)udp_source, NULL);
        if (ret != 0){
            log_e(LOG_FDA, "fda_udp_run failed, error:%s", strerror(errno));
            return -1;
        }
    }

    return 0;
}

