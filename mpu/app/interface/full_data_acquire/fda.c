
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

extern bool dev_is_time_syn(void);

#define FULLDATA_ACQUIRE_TMO0  (8 * 100)
#define FULLDATA_ACQUIRE_TMO1  (10 * 60 * 100)
#define FULLDATA_ACQUIRE_TMO2  (5 * 10)

static FDA_STATE fdaState = FDA_STATE_IDLE;

static RAM_FILE ramfiles[RAM_FILE_CNT];
static int      curIdx;
static pthread_mutex_t fda_mutex = PTHREAD_MUTEX_INITIALIZER;

static int emmcfd;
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

static int write_tmpfile(RAM_FILE * rf, char * msg, unsigned int len)
{
    memcpy(rf->ramData + rf->ramDataLen, msg, len);
    return 0;
}

static int append_emmcfile(char * data, int len)
{
    RAM_FILE * rf = &ramfiles[curIdx];
    int fd;
    
    if(!emmcfd)
    {
        if ((fd = open(rf->filePath, O_RDWR, S_IRUSR | S_IWUSR)) < 0)
        {
            log_e(LOG_FDA, " open %s fail (%s)", rf->filePath, strerror(errno));
            return -1;
        }
        emmcfd = fd;
    }

    if(emmcfd)
    {
        if(write(emmcfd, data, len) != len)
        {
            log_e(LOG_FDA, " write to %s fail (%s)", rf->filePath, strerror(errno));
            return -2;
        }
    }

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
        log_e(LOG_FDA, " stat on %s fail", path);
        close(fd);
        return 0;
    }

    close(fd);
    return fileState.st_size;
}

FDA_RET fda_check_emmc(void)
{
    if (DIAG_EMMC_OK != dev_diag_get_emmc_status())
    {
        return RET_FAILED;
    }

    return RET_SUCCESS;
}

static int move_to_emmcfile(RAM_FILE * rf)
{
    unsigned int dataLen = rf->ramDataLen;
    
    if( (dataLen > RAM_BUF_MAXLEN) || (dataLen == 0) )
    {
        log_e(LOG_FDA, " dataLen beyond size restriction");
        return -1;
    }

    return append_emmcfile((char *)rf->ramData, dataLen);
}

static int truncate_tmpfile(RAM_FILE * rf)
{
    return 0;
}

static int truncate_emmcfile(RAM_FILE * rf)
{
    int fd;
    int ret;
    
    if(emmcfd)
    {
        close(emmcfd); emmcfd = 0;
    }

    if (!file_exists(rf->filePath))
    {
        ret = dir_make_path(rf->filePath, S_IRUSR | S_IWUSR | S_IXUSR, true);
        if (ret != 0)
        {
            log_e(LOG_FDA, " %s create failed", rf->filePath);
            return -1;
        }
    }
    
    if ((fd = open(rf->filePath, O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FDA, " truncate %s fail (%s)", rf->filePath, strerror(errno));
        return -1;
    }
    close(fd);
    
    return 0;
}

static void tidy_buf(void)
{
    RAM_FILE * rf = &ramfiles[curIdx];
    
    if(rf->ramDataLen && rf->fileDataLen)
    {
        if(!move_to_emmcfile(rf))
        {
            rf->fileDataLen += rf->ramDataLen;
            log_o(LOG_FDA, " emmc len after data move %u (tidied %u bytes)", rf->fileDataLen, rf->ramDataLen);
        }
        else
        {
            log_o(LOG_FDA, " emmc tidy failed");
            writeFail = 1;
        }

        truncate_tmpfile(rf);
        rf->ramDataLen = 0;
    }
}

static void commit_to_compressor(void)
{
    RAM_FILE * rf = &ramfiles[curIdx];
    
    pthread_mutex_lock(&fda_mutex);
    
    if(emmcfd){
        close(emmcfd); emmcfd = 0;
    }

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
        log_e(LOG_FDA, " last ramfile buffer was not dumped, so force a reset on it");
    }
    
    truncate_tmpfile(rf); rf->ramDataLen = 0;
    truncate_emmcfile(rf); rf->fileDataLen = 0;
    rf->startTime = 0;
    rf->startUpTime = 0;
    rf->duration = 0;
    rf->state = RFSTATE_IDLE;
    
    pthread_mutex_unlock(&fda_mutex);
}

static void local_start(void)
{
    RAM_FILE * rf = &ramfiles[curIdx];

    if(rf->startTime || rf->startUpTime)
    {
        log_e(LOG_FDA, " repetitive start ...");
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
        log_e(LOG_FDA, " stopping without start ...");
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
        case COMP_EVT_START:
        {
            log_o(LOG_FDA, " fda compress started");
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
                    log_e(LOG_FDA, " ramfile being written to can not be released");
                    pthread_mutex_unlock(&fda_mutex);
                    return;
                }
                rf->state = RFSTATE_IDLE;
                pthread_mutex_unlock(&fda_mutex);
            }
            log_o(LOG_FDA, " fda compress done (gCanLostCnt:%u)", gCanLostCnt);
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
    
    file = popen(" df | grep \"/media/sdcard\"", "r");
    if (!file)
    {
        log_e(LOG_FDA, "df failed , error:%s", strerror(errno));
        return 0;
    }

    memset(pBuf, 0, sizeof(pBuf));
    fread(pBuf, 1, sizeof(pBuf), file);
    pclose(file);

    if(strstr(pBuf, "/media/sdcard"))
    {
        log_o(LOG_FDA, " emmc.state, found media sdcard");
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

    strcpy(ramfiles[0].ramfilePath, "/media/ram/fda0ram.tmp");
    strcpy(ramfiles[1].ramfilePath, "/media/ram/fda1ram.tmp");
    
    strcpy(ramfiles[0].filePath, FDA_TMP_PATH"fda0emmc.tmp");
    strcpy(ramfiles[1].filePath, FDA_TMP_PATH"fda1emmc.tmp");
    
    return;
}

void fda_candata_inject(CAN_MSG * msg, unsigned int len)
{
    RAM_FILE * rf = &ramfiles[curIdx];
    static int printctrl;
    
    if(msg->type == 'C' || msg->type == 'O')
    {
        if((rf->state != RFSTATE_DUMPING) && len)
        {
            if(g_buf_full)
            {
                if(printctrl){
                    log_e(LOG_FDA, " buf starting to overflow");
                    printctrl = 0;
                }
                return;
            }
            
            if(rf->ramDataLen + len > RAM_BUF_MAXLEN - sizeof(CAN_MSG))
            {
                write_tmpfile(rf, (char *)msg, len);
                rf->ramDataLen += len;

                if(!move_to_emmcfile(rf))
                {
                    rf->fileDataLen += rf->ramDataLen;
                }
                else
                {
                    writeFail = 1;
                }
                
                truncate_tmpfile(rf);
                rf->ramDataLen = 0;

                if(rf->fileDataLen > 40 * 1024 * 1024)
                {
                    log_o(LOG_FDA, " emmc buf file size beyond 40M");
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
            log_o(LOG_FDA, " drop msg due to no buf available");
        }
    }
}

FDA_RET fda_candata_stoplogic(CAN_MSG * msg, unsigned int len)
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
                log_o(LOG_FDA, " emmc.state seems ok ...");
            }
            else
            {
                log_o(LOG_FDA, " emmc.state seems bad ...");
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
                log_o(LOG_FDA, " emmc.state confirm ok ...");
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
                    log_o(LOG_FDA, " emmc.state fault for 15 mins, reset 4G ...");
                    pm_send_evt(MPU_MID_DEV, PM_EVT_RESTART_4G_REQ);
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
    
    if(msg->type == 'C')
    {
        if(++frmCnt > 2)
        {
            unsigned int curUptime = ft_get_cantag_uptime();

            if(curUptime < lastUptime)
            {
                log_e(LOG_FDA, " ms time wrapped");
                startUptime -= (lastUptime - curUptime);
                wraptimediff += (lastUptime - curUptime);
            }
            
            lastUptime = curUptime;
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
            log_o(LOG_FDA, " idle to start");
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

                    log_o(LOG_FDA, " spawn a new file (due to full)");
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
                    log_o(LOG_FDA, " spawn a new file(due to 8sec, then stop)");
                }
                else if((ft_get_cantag_uptime() >= startUptime + FULLDATA_ACQUIRE_TMO1) && (minimum_size()))
                {
                    local_stop();
                    tidy_buf();
                    commit_to_compressor();
                    local_start();
                    
                    // start new acquire
                    startUptime = ft_get_cantag_uptime();

                    log_o(LOG_FDA, " spawn a new file(due to period)");
                }
            }
            else
            {
                if(msg->type == 'C' && g_buf_full)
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
                log_o(LOG_FDA, " stop to start");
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

