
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
#include "cJSON.h"
#include "cfg_api.h"
#include "diag.h"
#include "file.h"
#include "dir.h"
#include "curl.h"

extern char * ft_getvin();
extern char * ft_geticcid();
extern void ft_data_save_reply(int result, char * timedata, unsigned int seq, unsigned short msgid);

static char newTaskCmd[1024];
static int  newTaskCmdLen;
static char oldTaskCmd[1024];
static int  oldTaskCmdLen;
static char recordBuf[2048];
static char bLoadedFromEmmc;

static void * iter;
static unsigned int g_netctl = 1;
static unsigned int fileSent = 1;
static unsigned int totalSize;
static unsigned int curIdx;
static unsigned int sumSize;
static unsigned int retryCnt;
static char curFileName[64];
static int  upload_fd;
static char kbuf[DATA_SIZE];
static pthread_mutex_t net_mtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t newwork_mtx = PTHREAD_MUTEX_INITIALIZER;

// reply and report
static int g_reply;
static int result0;
static char time0[6];
static unsigned int seq0;
static unsigned short msgid0;

static int g_report;
static int g_reportOnZero;

static int taskStateUpdated;
static int fileStateUpdated;

unsigned char net_pause_snd;

typedef struct _HTTPUP_RESPONSE {
    int  len;
    char resp[MAX_RESP_SIZE];
} HTTPUP_RESPONSE;

static HTTPUP_RESPONSE respchunk;

static int fda_parse_resultcode(char * pUri)
{
    cJSON * json;
    unsigned int ii;
    int resCode = -1;
    
    if(respchunk.len)
    {
        
        json = cJSON_Parse(respchunk.resp);
        if(json)
        {
            for(ii = 0; ii < cJSON_GetArraySize(json); ii++)
            {
                cJSON * tmpJson;
                        
                tmpJson = cJSON_GetArrayItem(json, ii);
                if((strncmp(tmpJson->string, "result", 6) == 0) && ((tmpJson->type == cJSON_String) || (tmpJson->type == cJSON_Number)))
                {
                    if(tmpJson->type == cJSON_String)
                    {
                        log_o(LOG_FDA, "[FDA] result(str): %s", tmpJson->valuestring);
                        if(sscanf(tmpJson->valuestring, "%d", &resCode) != 1){
                            log_o(LOG_FDA, "[FDA] result conversion failed");
                        }
                    }

                    if(tmpJson->type == cJSON_Number)
                    {
                        log_o(LOG_FDA, "[FDA] result(int): %d", tmpJson->valueint);
                        resCode = tmpJson->valueint;
                    }
                }

                if((strncmp(tmpJson->string, "uri", 6) == 0) && (tmpJson->type == cJSON_String))
                {
                    log_o(LOG_FDA, "[FDA] uri(str): %s", tmpJson->valuestring);
                    if(strlen(tmpJson->valuestring) > 0 && strlen(tmpJson->valuestring) < 64)
                    {
                        if(pUri){
                            strcpy(pUri, tmpJson->valuestring);
                        }
                    }
                }
            }
            cJSON_Delete(json);
        }        
    }

    return resCode;
}

static size_t fda_cb(void *data, size_t size, size_t nmemb, void *userp)
{
    size_t this_size = size * nmemb;
    HTTPUP_RESPONSE *mem = (HTTPUP_RESPONSE *)userp;

    //log_o(LOG_HTTPUP, "[FDA] fda upload resp cnt (%d)", this_size);
    if( mem && ((mem->len + this_size) <= MAX_RESP_SIZE) )
    {
        memcpy(&(mem->resp[mem->len]), data, this_size);
        mem->len += this_size;
    }

#if 0
    if(respchunk.len)
        printf("[FDA] %s", respchunk.resp);
#endif

    return this_size;
}

static unsigned int bcd2time(char * timestr)
{
    time_t rawtime;
    struct tm timenow;
    
    time(&rawtime);
    
    localtime_r(&rawtime, &timenow);    
    
    /* year */
    timenow.tm_year = (timestr[0]>>4) * 10 + (timestr[0]&0x0f) + 100;

    /* month */
    timenow.tm_mon = (timestr[1]>>4) * 10 + (timestr[1]&0x0f) - 1;
    
    /* day */
    timenow.tm_mday = (timestr[2]>>4) * 10 + (timestr[2]&0x0f);
    
    /* hour */
    timenow.tm_hour = (timestr[3]>>4) * 10 + (timestr[3]&0x0f);

    /* minute */
    timenow.tm_min = (timestr[4]>>4) * 10 + (timestr[4]&0x0f);
    
    /* second */
    timenow.tm_sec = (timestr[5]>>4) * 10 + (timestr[5]&0x0f);
    
    return mktime(&timenow);
}

static unsigned int getTimeSec(void)
{
    time_t rawtime;
    time(&rawtime);
    return rawtime;
}

static char * getCurTimeStr(void)
{
    static char strbuf[64] = {0};
    time_t rawtime = getTimeSec();
    struct tm timenow;
    
    localtime_r(&rawtime, &timenow);
    
    memset(strbuf, 0, sizeof(strbuf));
    snprintf(strbuf, sizeof(strbuf), "%02d%02d%02d_%02d%02d%02d: ", \
        (timenow.tm_year + 1900) % 100, timenow.tm_mon + 1, timenow.tm_mday, \
        timenow.tm_hour,         timenow.tm_min,     timenow.tm_sec);

    return strbuf;
}

static void hex_to_record(char * hex, int * len)
{
    int ii = 0;
    int offset = 0, inc;

    memset(recordBuf, 0, sizeof(recordBuf));
    strcpy(recordBuf, getCurTimeStr());
    offset += strlen(recordBuf);
    
    for(; ii < *len; ii++)
    {
        if(offset + 3 >= sizeof(recordBuf))
        {
            break;
        }
        
        inc = snprintf(recordBuf + offset, sizeof(recordBuf) - offset, "%02X ", *(hex + ii));
        offset += inc;
    }

    strcat(recordBuf, "\n"); offset++;
    if(len)
        *len = offset;
        
    return;
}

static int getbyte(int fd, int pos, char * data)
{
    int readlen;

    if(lseek(fd, pos, SEEK_SET) < 0)
    {
        log_e(LOG_FDA, "[FDA] lseek failed");
        return 0;
    }

    readlen = read(fd, data, 1);
    if(readlen < 0)
    {
        log_e(LOG_FDA, "[FDA] read fail");
        return 0;
    }

    return 1;
}

static char * getIdStr(char * id, int len)
{
    static char idstr[512];
    unsigned int ii, offset = 0, ret;
    
    for(ii = 0; ii < len; ii++)
    {
        ret = snprintf(idstr + offset, sizeof(idstr) - offset, "%02x ", id[ii] );
        offset += ret;
    }

    return idstr;
}

static char * getFileName(char * str)
{
    static char name[32];
    extern unsigned char fda_data_source;
    
    memset(name, 0, sizeof(name));
    if(strlen(str) > 12)
    {
        if(fda_data_source)
        {
            if(strstr(str, "_"))
            {
                memcpy(name, str, 6);
                memcpy(name + 6, str + 7, 6);
#if ENABLE_COMPRESS
                memcpy(name + 12, ".pcap.zip", 9);
#else
                memcpy(name + 12, ".asc", 4);
#endif
            }
            else
            {
                char * pZip;

                strncpy(name, str, sizeof(name) - 1);

                pZip = strstr(name, ".zip");
                if(pZip)
                {
                    memcpy(pZip, ".pcap.zip", 9);
                }
            }
        }
        else
        {
            if(strstr(str, "_"))
            {
                memcpy(name, str, 6);
                memcpy(name + 6, str + 7, 6);
                memcpy(name + 12, ".asc.zip", 8);
            }
            else
            {
                char * pZip;

                strncpy(name, str, sizeof(name) - 1);

                pZip = strstr(name, ".zip");
                if(pZip)
                {
                    memcpy(pZip, ".asc.zip", 8);
                }
            }
        }
    }

    return name;
}

static int copy_half_to_dst(char * path)
{
    char pathnew[256] = {0};
    int lineCnt = 0;
    int fd, srcfd, pos, fileLen, readpos = 0;
    char byte;
    
    strcpy(pathnew, path);
    strcat(pathnew, ".tmp");

    unlink(pathnew); /* force a clean */
    if(!rename(path, pathnew))
    {
        /* creat a new file */
        if ((fd = open(path, O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
        {
            log_e(LOG_FDA, "[FDA] open %s fail (%s)", path, strerror(errno));
            return -1;
        }

        fileLen = getfilesize(pathnew);
        if(fileLen == 0)
        {
            log_e(LOG_FDA, "[FDA] get file size %s fail (%s)", pathnew, strerror(errno));
            close(fd); 
            return -1;
        }
        
        pos = fileLen - 1;
        
        if ((srcfd = open(pathnew, O_RDWR, S_IRUSR | S_IWUSR)) < 0)
        {
            log_e(LOG_FDA, "[FDA] open %s fail (%s)", pathnew, strerror(errno));
            close(fd);
            return -1;
        }
        
        while(getbyte(srcfd, pos, &byte))
        {
            if(byte == '\n')
            {
                lineCnt++; readpos = pos + 1;
            }

            pos--;
            
            if(lineCnt >= 10 || pos == 0)
            {
                log_e(LOG_FDA, "[FDA] backtrace done lineCnt(%d)", lineCnt);
                break;
            }
        }

        pos = readpos;
        if(fileLen > pos + 10 * 1024)
        {
            pos = fileLen - 10 * 1024;
        }
        
        while(pos < fileLen)
        {
            char abyte;

            if(getbyte(srcfd, pos, &abyte))
            {
                if(write(fd, &abyte, 1) < 0)
                {
                    log_e(LOG_FDA, "[FDA] read fail");
                    break;
                }
            }
            pos++;
        }
        
        close(srcfd);
        close(fd);

        // remove tmp
        unlink(pathnew);
    }

    return 0;
}

static int save_cmdfile(void)
{
    int fd, oldLen;
    char path[256] = {0};
    char oldpath[256] = {0};
    
    sprintf(path,    "%s", FDA_CMD_PATH"current.cmd");
    sprintf(oldpath, "%s", FDA_CMD_PATH"history.cmd");

    // truncate current file and save current cmd into it
    if ((fd = open(path, O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FDA, "[FDA] truncate %s fail (%s)", path, strerror(errno));
        return -1;
    }

    oldLen = write(fd, newTaskCmd, newTaskCmdLen);
    if(oldLen != newTaskCmdLen)
    {
        log_e(LOG_FDA, "[FDA] write current cmd into %s fail", path);
        close(fd);
        return 0;
    }
    close(fd);
    
    // append last cmd into history file
    if(oldTaskCmdLen < 16)
    {
        oldTaskCmdLen = 5;
    }
    
    if ((fd = open(oldpath, O_RDWR | O_APPEND | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FDA, "[FDA] truncate %s fail (%s)", oldpath, strerror(errno));
        return -1;
    }

    oldLen = oldTaskCmdLen;
    hex_to_record(oldTaskCmd, &oldLen);
    log_o(LOG_FDA, "[FDA] writing (%s) oldLen(%u)", recordBuf, oldLen);
    
    if(write(fd, recordBuf, oldLen) < 0)
    {
        log_e(LOG_FDA, "[FDA] write %s fail", oldpath);
        close(fd);
        return 0;
    }
    
    close(fd);

    if(getfilesize(oldpath) > 2 * 1024)
    {
        copy_half_to_dst(oldpath);
    }
 
    return 1;
}

static int load_cmdfile(char * cmd, int * len)
{
    if(cmd == NULL || len == NULL)
    {
        return -1;
    }
    int fd, readlen;
    char path[256] = {0};

    sprintf(path,    "%s", FDA_CMD_PATH"current.cmd");
    if( access( path, F_OK ) == 0 )
    {
        if ((fd = open(path, O_RDWR, S_IRUSR | S_IWUSR)) < 0)
        {
            log_e(LOG_FDA, "[FDA] open %s fail (%s)", path, strerror(errno));
            return 0;
        }

        readlen = read(fd, cmd, *len);
        if(readlen < 0)
        {
            log_e(LOG_FDA, "[FDA] read %s fail", path);
            close(fd);
            return 0;
        }

        close(fd);

        if(len)
         *len = readlen;

        return 1;
    }
    else
    {
        if(len)
         *len = 0;
         
        log_o(LOG_FDA, "[FDA] file %s not exist", path);
        return 1;
    }
}

static void parse_taskid(char * id, char * len)
{
    char * cmd = newTaskCmd;
    char taskIdLen;
    
    taskIdLen = *(cmd + EXTENDED_HDR_SIZE);
    if(taskIdLen)
    {
        if(taskIdLen >= *len)
            return;
        
        memcpy(id, (char *)(cmd + EXTENDED_HDR_SIZE + 1), taskIdLen);
    }

    if(len)
    {
        *len = taskIdLen;
    }

    return;
}

static void parse_exthdr(char * rpttime, unsigned int * flowid)
{
    char * cmd = oldTaskCmd;

    memcpy(rpttime, cmd, 6);

    *flowid = 0;
    *((char *)flowid + 2) = *(cmd + 6);
    *((char *)flowid + 1) = *(cmd + 7);
    *((char *)flowid + 0) = *(cmd + 8);
}

static int get_taskid(char * id, char * len)
{
    char * cmd = oldTaskCmd;
    char taskIdLen;

    taskIdLen = *(cmd + EXTENDED_HDR_SIZE);
    if(taskIdLen)
    {
        memcpy(id, (char *)(cmd + EXTENDED_HDR_SIZE + 1), taskIdLen);
    }

    if(len)
    {
        *len = taskIdLen;
    }
    
    return 0;
}

static void save_taskcmd(void)
{
    save_cmdfile();
    memset(oldTaskCmd, 0, sizeof(oldTaskCmd));
    memcpy(oldTaskCmd, newTaskCmd, sizeof(oldTaskCmd));
    oldTaskCmdLen = newTaskCmdLen;
}

static int load_taskcmd(void)
{
    char tmpCmd[1024] = {0};
    int len = sizeof(tmpCmd);
    
    memset(oldTaskCmd, 0 ,sizeof(oldTaskCmd));
    oldTaskCmdLen = 0;
    
    if(load_cmdfile(tmpCmd, &len))
    {
        if(*(tmpCmd + EXTENDED_HDR_SIZE) > 128)
        {
            log_e(LOG_FDA, "[FDA] id too long");
            memset(oldTaskCmd, 0 ,sizeof(oldTaskCmd));
            oldTaskCmdLen = 0;
        }
        else
        {
            memcpy(oldTaskCmd, tmpCmd, sizeof(oldTaskCmd));
            oldTaskCmdLen = len;
        }
        
        return 1;
    }

    return 0;
}

static void clear_task()
{
    //memset(oldTaskCmd, 0, sizeof(oldTaskCmd));
    //memset(newTaskCmd, 0, sizeof(newTaskCmd));
    //fda_filemgr_cancel();
}

static void start_task(unsigned short dataLen)
{
    char * pData = oldTaskCmd + EXTENDED_HDR_SIZE;
    unsigned short cnt, len;
    unsigned short id;
    unsigned int ii;
    unsigned short filetype = 0;
    unsigned short comptype = 0;
    unsigned int starttime = 0, endtime = 0;

    pthread_mutex_lock(&newwork_mtx);

    fda_filemgr_cancel();
    
    *(char *)&cnt               = *(pData + 1 + *pData + 1);
    *(char *)((char *)&cnt + 1) = *(pData + 1 + *pData);
    
    pData = (pData + 1 + *pData + 2);
    for(ii = 0; ii < cnt; ii++)
    {
        *(char *)&id               = *(pData + 1);
        *(char *)((char *)&id + 1) = *(pData);
        log_o(LOG_FDA, "[FDA] id %x", id);
        pData += 2;

        switch(id)
        {
            case 1:
            {
                pData += 2;
                
                //log_o(LOG_FDA, " pData 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x", pData[0], pData[1], pData[2], pData[3], pData[4], pData[5]);
                if(bcd2time(pData) > bcd2time(pData + 6))
                {
                    log_o(LOG_FDA, "[FDA] start time bigger than endtime");
                }
                else
                {
                    starttime = bcd2time(pData);
                    endtime   = bcd2time(pData + 6);
                }

                pData += 12;
            }
            break;

            case 2:
            {
                pData += 2;
                pData += 2;
            }
            break;

            case 3:
            {
                pData += 2;
                *(char *)&filetype               = *(pData + 1);
                *(char *)((char *)&filetype + 1) = *(pData);
                pData += 2;
            }
            break;

            case 4:
            {
                pData += 2;                
                *(char *)&comptype               = *(pData + 1);
                *(char *)((char *)&comptype + 1) = *(pData);
                pData += 2;
            }
            break;

            default:
            {
                *(char *)&len               = *(pData + 1);
                *(char *)((char *)&len + 1) = *(pData);
                pData += 2;
                log_o(LOG_FDA, "[FDA] len 0x%x", len);
                pData += len;
            }
            break;
        }
    }

    log_o(LOG_FDA, "[FDA] filetype %u, comptype %u", filetype, comptype);
#if 0
    if( (filetype != 1) || (/* (comptype != 0) && */ (comptype != 1)) )
    {                
        // report with ZERO filecnt
        g_reportOnZero = 1;
    }
    else
#endif
    {
        fda_filemgr_setmask(starttime, endtime);
        if(fda_filemgr_getCnt((void *)0) == 0)
        {
            g_reportOnZero = 1;
        }
        else
        {
            taskStateUpdated = 1;
        }
    }

    iter = fda_filemgr_getIter();
    iter = 0;
    fileSent = 1;
    pthread_mutex_unlock(&newwork_mtx);
}

void save_to_local(char * buf, unsigned int len)
{
    int fd;
    char * tmppath = FDA_TMP_PATH"upload.data";
    
    if ((fd = open(tmppath, O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FDA, "[FDA] truncate %s fail (%s)", tmppath, strerror(errno));
        return;
    }
    
    if(write(fd, buf, len) != len)
    {
        log_e(LOG_FDA, "[FDA] write to %s fail (%s)", tmppath, strerror(errno));
    }

    close(fd);
}

void do_cmd_reply(int result, char * time, unsigned int seq, unsigned short msgid)
{
    log_o(LOG_FDA, "[FDA] doing cmd reply result(%u)", result);

    pthread_mutex_lock(&net_mtx);
    result0 = result;
    memcpy(time0, time, 6);
    seq0 = seq;
    msgid0 = msgid;
    
    g_reply = 1;
    pthread_mutex_unlock(&net_mtx);
}

static void do_task_report()
{
    pthread_mutex_lock(&net_mtx);
    if(!g_report)
    {
        log_o(LOG_FDA, "[FDA] doing task report on (%s)(%u)", curFileName, fda_filemgr_getUnSyncNum());
        g_report = 1;
    }
    pthread_mutex_unlock(&net_mtx);
}

int fda_net_getReply(int * pRes, char * pTime, unsigned int * pSeq, unsigned short * pId)
{
    pthread_mutex_lock(&net_mtx);
    if(g_reply)
    {
        *pRes = result0;
        memcpy(pTime, time0, 6);
        *pSeq = seq0;
        *pId = msgid0;
        
        g_reply = 0;
        pthread_mutex_unlock(&net_mtx);
        return 1;
    }
    
    pthread_mutex_unlock(&net_mtx);
    return 0;
}

int fda_net_getReport(char * rpttime, unsigned int * flowid, char * queryId, char * qIdLen)
{    
    if(!bLoadedFromEmmc)
    {
        if(fda_main_ready())
        {
            if(load_taskcmd()){
                bLoadedFromEmmc = 1;
                log_o(LOG_FDA,"[FDA] current.cmd loaded from emmc");
            }
        }
        return 0;
    }

    pthread_mutex_lock(&net_mtx);    
    if((g_report && fda_filemgr_getUnSyncNum()) || g_reportOnZero)
    {
        parse_taskid(queryId, qIdLen);
        parse_exthdr(rpttime, flowid);

        g_report = 0;
        g_reportOnZero = 0;
        log_o(LOG_FDA,"[FDA][report] get one report ... ");
        pthread_mutex_unlock(&net_mtx);
        return 1;
    }
    pthread_mutex_unlock(&net_mtx);
    return 0;
}

void fda_net_init(void)
{
    log_o(LOG_FDA, "[FDA] fda net init done");
}

void fda_net_wakeup(void)
{
    log_o(LOG_FDA, "[FDA][fdapwr] fda net wakeup");
    g_netctl = 1;
}

void fda_net_sleep(void)
{
    log_o(LOG_FDA, "[FDA][fdapwr] fda net sleep");
    g_netctl = 0;
}

void fda_net_confirmSync(void)
{
    fda_filemgr_confirmSync();
    log_o(LOG_FDA, "[FDA] remain files (%u) to be synced", fda_filemgr_getUnSyncNum());

    if(!fda_filemgr_getUnSyncNum())
    {
        fda_filemgr_saveprog();
    }
}

// handler of 0x0984 (file upload command) which is called in main-ctl thread
void fda_net_handleCmd(unsigned char * data, int len)
{
    uint8_t time[6] = {0};
    unsigned int   seqNum = 0;
    unsigned short cusMsgId, cusMsgLen = 0;
    unsigned char * pData = data;
    
    /* header of custom msg */
    memcpy(time, data, 6);
    seqNum = (*(data+6) <<16) + (*(data+7)<<8) + *(data+8);

    data += 11;
        
    cusMsgId = (*data++) <<8;
    cusMsgId += (*data++);

    log_o(LOG_FDA,"[FDA] customMsgId = 0x%x", cusMsgId);

    // wait till emmc gets ready
    if(fda_check_emmc() == RET_FAILED)
    {
        goto failed;
    }

    if(!fda_main_ready())
    {
        goto failed;
    }
    
    if(!bLoadedFromEmmc)
    {
        if(load_taskcmd()){
            bLoadedFromEmmc = 1;
            log_o(LOG_FDA,"[FDA] current.cmd loaded from emmc");
        }else{
            goto failed;
        }
    }

    if(fda_filemgr_getPendingCnt() || fda_filemgr_getUnSyncNum())
    {
        log_o(LOG_FDA," new task skipped, last task in progress, %u pending, %u rpt pending", fda_filemgr_getPendingCnt(), fda_filemgr_getUnSyncNum());
        goto failed;
    }
    
    /* body of custom msg */
    cusMsgLen = (*data++) <<8;
    cusMsgLen += (*data++);
    cusMsgLen += EXTENDED_HDR_SIZE;
    newTaskCmdLen = cusMsgLen;
    log_o(LOG_FDA,"[FDA] cusMsgLen %u", cusMsgLen);
    
    if(cusMsgLen && cusMsgLen < sizeof(newTaskCmd))
    {
        char taskid[64] = {0};
        char idLen = sizeof(taskid);
        char newid[64] = {0};
        char newidLen = sizeof(newid);

        // save to ram
        memset(newTaskCmd, 0, sizeof(newTaskCmd));
        memcpy(newTaskCmd, pData, cusMsgLen);
        parse_taskid(newid, &newidLen);

        log_o(LOG_FDA,"[FDA] newTaskCmdLen %u, newidLen %u", cusMsgLen, newidLen);
        
        if(!get_taskid(taskid, &idLen))
        {
            if(!newidLen)
            {
                log_e(LOG_FDA,"[FDA] invalid taskid");
                goto failed;
            }
            
            if(idLen == newidLen && memcmp(taskid, newid, newidLen) == 0)
            {
                log_e(LOG_FDA,"[FDA] task repetitively issued = (id:%s)", getIdStr(taskid, idLen));
                //goto failed;
            }

            log_o(LOG_FDA,"[FDA] new task issued = (id:%s)", getIdStr(newid, newidLen));
            
            // save to emmc
            clear_task();
            save_taskcmd();
            start_task(cusMsgLen);

            /* positive ack */
            log_o(LOG_FDA,"[FDA] sending ACK");
            do_cmd_reply(1, (char *)time, seqNum, cusMsgId);
            return;
        }
    }

failed:
    /* negative ack */
    log_o(LOG_FDA,"[FDA] sending NACK");
    do_cmd_reply(2, (char *)time, seqNum, cusMsgId);
    return;
}

// called in http thread
void fda_net_scanSend(void)
{
    static int logcnt0, lastCnt;
    char name[64];
    unsigned int len = sizeof(name);
    unsigned int fSize = 0;
    unsigned int taskFileCnt;
    unsigned int success = 0;
    FDA_RET ret;

    pthread_mutex_lock(&newwork_mtx);
    if(!g_netctl)
    {
        log_o(LOG_FDA,"[FDA][fdapwr] formpost %s, stop(per cmd)", curFileName);
        if(upload_fd){
            close(upload_fd);
            upload_fd = 0;
        }

        iter = 0;
        fileSent = 1;
        pthread_mutex_unlock(&newwork_mtx);
        return;
    }

    if(net_pause_snd)
    {
        pthread_mutex_unlock(&newwork_mtx);
        return;
    }
    
    if(!fda_filemgr_getReady())
    {
        pthread_mutex_unlock(&newwork_mtx);
        return;
    }
    
    if(!iter)
    {
        iter = fda_filemgr_getIter();
        taskFileCnt = fda_filemgr_getCnt(iter);
        if(!taskFileCnt)
        {
            iter = 0;
        }

        /* save progress in case reboot following */
        if(taskStateUpdated)
        {
            log_o(LOG_FDA,"[FDA] save prog (due to new task)");
            fda_filemgr_saveprog();
            taskStateUpdated = 0;
        }
        
        if(!logcnt0 || ((logcnt0 + 1) % 60 == 0))
            log_o(LOG_FDA,"[FDA] fileCnt in upload task (%u)", taskFileCnt);
            
        logcnt0++;
    }

    if(iter)
    {
        if(lastCnt != fda_filemgr_getPendingCnt())
        {
            log_o(LOG_FDA,"[FDA] fileCnt(%u) pendingCnt(%u)", fda_filemgr_getCnt(iter), fda_filemgr_getPendingCnt());
            lastCnt = fda_filemgr_getPendingCnt();
        }

        if(fileStateUpdated)
        {
            log_o(LOG_FDA,"[FDA] save prog (due to file upload)");
            fda_filemgr_saveprog();
            fileStateUpdated = 0;
        }
    }
    
    if(iter && !fda_filemgr_getPendingCnt())
    {
        if(fda_filemgr_getUnSyncNum())
        {
            fda_filemgr_saveprog();
            do_task_report();
        }
        
        iter = 0;
        fileSent = 1;
        pthread_mutex_unlock(&newwork_mtx);
        return;
    }
    
    if(iter && fileSent)
    {
        char filepath[128];
        char done = 0;
        
        ret = fda_filemgr_getnext(iter, name, len, &fSize, &done);
        if(RET_NULL == ret)
        {
            if(fda_filemgr_getCnt(iter))
            {
                log_o(LOG_FDA," ret null (reset iter)");
                iter = fda_filemgr_getIter();
            }
            
            log_o(LOG_FDA,"[FDA] ret null");
            fileSent = 1;
            pthread_mutex_unlock(&newwork_mtx);
            return;
        }
        else
        {
            log_o(LOG_FDA,"[FDA] (%04u)(%s) %s", *(unsigned int *)iter, name, done?"done":"undone");
            if(done)
            {
                log_o(LOG_FDA,"[FDA] formpost %s, next(this already done)", name);
                fileSent = 1;
                pthread_mutex_unlock(&newwork_mtx);
                return;
            }
            curIdx = 0;
            retryCnt = 0;
            sumSize = 0;
            memset(curFileName, 0, sizeof(curFileName));
            strcpy(curFileName, name);

retry:
            if(retryCnt)
            {
                log_o(LOG_FDA,"[FDA] formpost %s, retry(%u)", curFileName, retryCnt);
            }
            else
            {
                log_o(LOG_FDA,"[FDA] formpost %s, start", curFileName);
            }
            
            memset(filepath, 0, sizeof(filepath));
            sprintf(filepath, "%s/%s", FDA_DATA_PATH, curFileName);
            totalSize = getfilesize(filepath);
            fileSent = 0;
            
            if(upload_fd)
            {
                close(upload_fd);
                upload_fd = 0;
            }
            
            if ((upload_fd = open(filepath, O_RDONLY, S_IRUSR | S_IWUSR)) < 0)
            {
                log_e(LOG_FDA, "[FDA] open %s fail (%s)", filepath, strerror(errno));
                goto failout;
            }
        }
    }

    if(iter && !fileSent)
    {
        CURL *curl;
        CURLcode res;
        int rescode = -1;
        unsigned int complete = 0;
        unsigned int dataLen;
        struct curl_slist *list = NULL;
        char storageUri[128];
        
        if(!totalSize || !upload_fd){
            goto failout;
        }

        // load 32K data
        if(curIdx < totalSize / DATA_SIZE)
        {
            dataLen = DATA_SIZE;
        }
        else
        {
            dataLen = totalSize - curIdx * DATA_SIZE;
        }
        
        log_e(LOG_FDA, "[FDA] sumSize(%u) chucklen(%u) curIdx(%u)", sumSize, dataLen, curIdx );
        
        if(lseek(upload_fd, sumSize, SEEK_SET) < 0)
        {
            log_e(LOG_FDA, "[FDA] lseek failed");
            goto failout;
        }
        
        if(read(upload_fd, kbuf, DATA_SIZE) != dataLen)
        {
            log_e(LOG_FDA, "[FDA] read failed");
            goto failout;
        }

        // save to tmp file
        
        if(sumSize + dataLen >= totalSize)
        {
            complete = 1;
        }

        // http form post
        curl = curl_easy_init();
#if 0
        if(curl) {
            unsigned char httpsvr[512 + 1];
            unsigned int length = 256;
            unsigned short crc16 = 0;
            char tmp[256];
            
            memset(&respchunk, 0, sizeof(respchunk));
            memset(httpsvr, 0, sizeof(httpsvr));
            cfg_get_para(CFG_ITEM_FDA_HTTP_SERVER, httpsvr, &length);

            memset(tmp, 0, sizeof(tmp));
            sprintf(tmp, "?vin=%s&iccid=%s&fileName=%s&compressType=GZ&length=%u&totalPackage=%u&packageIndex=%u&crc=%02x%02x&version=1.2", \
                            ft_getvin(), ft_geticcid(), curFileName, totalSize, \
                            totalSize / DATA_32K + ((totalSize % DATA_32K) ? 1:0), curIdx + 1, \
                            *(char *)&crc16, *((char *)&crc16 + 1));
                            
            list = curl_slist_append(list, "Content-Type:application/form-data");
            curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);

            strcat((char *)httpsvr, tmp);
            curl_easy_setopt(curl, CURLOPT_URL, httpsvr);

            curl_easy_setopt(curl, CURLOPT_POSTFIELDS, kbuf);
            curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, dataLen);
            
            curl_easy_setopt(curl, CURLOPT_READFUNCTION, NULL);
            curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, fda_cb);
            curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void*)&respchunk);
            curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8);
            curl_easy_setopt(curl, CURLOPT_TIMEOUT, 8);
            
            res = curl_easy_perform(curl);
            /* Check for errors */ 
            if(res != CURLE_OK)
            {
                log_e(LOG_FDA, "[FDA] curl_easy_perform() failed: %s", curl_easy_strerror(res));
                curl_easy_cleanup(curl);
                curl_slist_free_all(list);
            }
            else
            {
                //log_o(LOG_FDA, " http easy perform done");
                curl_easy_cleanup(curl);
                curl_slist_free_all(list);
                memset(storageUri, 0, sizeof(storageUri));
                rescode = fda_parse_resultcode(storageUri);
            }
        }
#else
        if(curl) {
            unsigned char httpsvr[512 + 1];
            unsigned int length = 256;
            //unsigned short crc16 = 0;
            char tmp[512];
            struct curl_httppost* formpost = 0;
            struct curl_httppost* lastptr  = 0;
            
            memset(&respchunk, 0, sizeof(respchunk));
            memset(httpsvr, 0, sizeof(httpsvr));
            cfg_get_para(CFG_ITEM_FDA_HTTP_SERVER, httpsvr, &length);

            memset(tmp, 0, sizeof(tmp));
#if ENABLE_COMPRESS
            sprintf(tmp, "?vin=%s&iccid=%s&fileName=%s%s&compressType=&length=%u&totalPackage=%u&packageIndex=%u&version=1.3.1.0", \
                            ft_getvin(), ft_geticcid(), ft_getvin(), getFileName(curFileName), totalSize, \
                            totalSize / DATA_SIZE + ((totalSize % DATA_SIZE) ? 1:0), curIdx + 1);
#else
            sprintf(tmp, "?vin=%s&iccid=%s&fileName=%s%s&compressType=&length=%u&totalPackage=%u&packageIndex=%u&version=1.3.1.0", \
                            ft_getvin(), ft_geticcid(), ft_getvin(), getFileName(curFileName), totalSize, \
                            totalSize / DATA_SIZE + ((totalSize % DATA_SIZE) ? 1:0), curIdx + 1);
#endif
                            
            list = curl_slist_append(list, "Expect:");
            curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);

            save_to_local(kbuf, dataLen);
            curl_formadd(&formpost, &lastptr, CURLFORM_COPYNAME, "file", CURLFORM_FILE, FDA_TMP_PATH"upload.data", CURLFORM_CONTENTTYPE, "form-data", CURLFORM_END);
            curl_easy_setopt(curl, CURLOPT_HTTPPOST, formpost);

            strcat((char *)httpsvr, tmp);
            log_o(LOG_FDA, "[FDA] http_post to %s", httpsvr);
            curl_easy_setopt(curl, CURLOPT_URL, httpsvr);

            curl_easy_setopt(curl, CURLOPT_VERBOSE, 1L);
            //curl_easy_setopt(curl, CURLOPT_POSTFIELDS, tmp);
            //curl_easy_setopt(curl, CURLOPT_POST, 1);
            curl_easy_setopt(curl, CURLOPT_READFUNCTION, NULL);
            curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, fda_cb);
            curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void*)&respchunk);
            curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1);
            curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15);
            curl_easy_setopt(curl, CURLOPT_TIMEOUT, 35);

            res = curl_easy_perform(curl);
            /* Check for errors */ 
            if(res != CURLE_OK)
            {
                log_e(LOG_FDA, "[FDA] http_post failed: %s", curl_easy_strerror(res));
                curl_easy_cleanup(curl);
                curl_formfree(formpost);
                curl_slist_free_all(list);
                //rescode = 0;
            }
            else
            {
                log_o(LOG_FDA, "[FDA] http_post success");
                curl_easy_cleanup(curl);
                curl_formfree(formpost);
                curl_slist_free_all(list);
                memset(storageUri, 0, sizeof(storageUri));
                rescode = fda_parse_resultcode(storageUri);
            }
        }        
#endif

        // parse response code
        if(rescode == 0)
        {
            if(complete == 1){
                log_o(LOG_FDA, "[FDA] http form post complete");
                // sync url into filelist
                fda_filemgr_seturi(iter, storageUri);
                goto nextfile;
            }

            log_o(LOG_FDA,"[FDA] formpost %s, cur chunk(%u) success \n", curFileName, curIdx + 1);
            curIdx++; /* go to the next part of current file */
            retryCnt = 0;
            sumSize += dataLen;
            pthread_mutex_unlock(&newwork_mtx);
            return;
        }
        else
        {
            log_o(LOG_FDA, "[FDA] http form post failed");

            if(retryCnt++ > 100)
            {
                log_o(LOG_FDA,"[FDA] formpost %s, next(%u, retry fail)", curFileName, retryCnt);
                goto failout;
            }
            goto retry;
        }

nextfile:
        log_o(LOG_FDA,"[FDA] formpost %s, next(success)", curFileName);
        success = 1;
failout:
        if(!success)
        {
            strcat(name, "(upload fail)");
            fda_filemgr_seturi(iter, name);
        }
        
        fda_filemgr_confirm(iter);
        if(upload_fd){
            close(upload_fd);
            upload_fd = 0;
        }
        fileSent = 1;
        fileStateUpdated = 1;
        pthread_mutex_unlock(&newwork_mtx);
        return;
    }

    pthread_mutex_unlock(&newwork_mtx);
}

