
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>
#include <pthread.h>
#include <sys/stat.h>
#include "can_api.h"
#include "can.h"

#define ENABLE_COMPRESS    (1)
#define RAM_FILE_CNT       (2)

#define RAM_BUF_MAXLEN     (22 * 2000)
#define RAM_BUF_CNT        (6 * 2)

#define FILE_NAME_NAMELEN  (64)

#define FDA_TMP_PATH       "/mnt/sdcard/fda/tmp/"
#define FDA_ZIP_PATH       "/mnt/sdcard/fda/zip/"
#define FDA_DATA_PATH      "/mnt/sdcard/fda/data/"
#define FDA_CMD_PATH       "/mnt/sdcard/fda/cmd/"
#define FDA_PROGRESS_PATH  "/mnt/sdcard/fda/progress/" 

#define MAX_FILEITEM_NUM  (1000)
#define MAX_DATA_DIR_SIZE (2ul * 1024ul * 1024ul * 1024ul)
#if ENABLE_COMPRESS
#define MIN_REMOVE_SIZE   (50  * 1024 * 1024)
#define MAX_ONE_FILE_SIZE (30  * 1024 * 1024)
#else
#define MIN_REMOVE_SIZE   (200  * 1024 * 1024)
#define MAX_ONE_FILE_SIZE (150  * 1024 * 1024)
#endif

#define DATA_128K         (128 * 1024)
#define DATA_SIZE         (DATA_128K)

#define MAX_RESP_SIZE     (2 * 1024)
#define EXTENDED_HDR_SIZE (6 + 3 + 1 + 1 + 2 + 2)

#define SINGLE_UDP_MAX_LEN (4096)
#define PCAN_HEADER_LEN    (16)
#define PCAN_HDR_OFFSET    (16)

typedef enum _FDA_RET
{
    RET_SUCCESS,
    RET_FAILED,
    RET_ACCEPT,
    RET_DROP,
    RET_NULL
}FDA_RET;

/* state of the can source */
typedef enum _FDA_STATE
{
    FDA_STATE_IDLE,
    FDA_STATE_STARTED,
    FDA_STATE_STOPPED
}FDA_STATE;

/* state of the each buffer of the can source */
typedef enum _RAMFILE_STATE
{
    RFSTATE_IDLE,
    RFSTATE_SAVING,
    RFSTATE_DUMPING
}RAMFILE_STATE;

typedef enum _COMPRESSOR_EVT
{
    COMP_EVT_PROGRESS,
    COMP_EVT_START,
    COMP_EVT_TIDYUP,
    COMP_EVT_DONE,
    COMP_EVT_COMPRESS
}COMPRESSOR_EVT;

typedef struct _RAM_FILE
{
    RAMFILE_STATE state;

    unsigned int startTime;   // time seconds
    unsigned int startUpTime; // sys tick
    unsigned int duration;

    unsigned int  ramDataLen;          /* buf data len before zip */

    unsigned char last_rd;             /* memorize last used rd */
    
    unsigned char rd0_writing;         /* ram data 0, being written into */
    unsigned int  rd0_len;             /* ram data 0, current data length */
    unsigned char rd0[RAM_BUF_MAXLEN * RAM_BUF_CNT]; /* ram data 0, can data buf */
    
    unsigned char rd1_writing;         /* ram data 1, being written into */
    unsigned int  rd1_len;             /* ram data 1, current data length */
    unsigned char rd1[RAM_BUF_MAXLEN * RAM_BUF_CNT]; /* ram data 1, can data buf */
    
    unsigned int fileDataLen;          /* total length before zip */
    char filePath[FILE_NAME_NAMELEN];

    struct gzFile_s * zipfile;
    unsigned int errCnt;
}RAM_FILE;

typedef void (*FDA_CALLBACK)(COMPRESSOR_EVT, void * p);

/* control logic */
void fda_init(void);

FDA_RET fda_candata_stoplogic(uint8_t type);

void fda_candata_inject(canpdu_t * pdu, unsigned int len);

int fda_main_ready(void);

unsigned int getfilesize(char * path);

FDA_RET fda_check_emmc(void);

void fda_module_turnon(void);

void fda_module_turnoff(void);

/* compressor */
void fda_compressor_start(void);

void fda_compressor_stop(void);

int fda_compressor_init(void);

int fda_compressor_commit(RAM_FILE * rf);

int fda_compressor_busy(void);

void fda_compressor_regcallback(FDA_CALLBACK cb);

/* filemgr */
void fda_filemgr_init(void);

void fda_periodic_check(void);

FDA_RET fda_filemgr_request(unsigned int reqSize);

FDA_RET fda_filemgr_remove(unsigned int rmSize);

FDA_RET fda_filemgr_add(char * pFilePath);

FDA_RET fda_filemgr_setmask(unsigned int starttime, unsigned int endtime);

FDA_RET fda_filemgr_cancel(void);

void fda_filemgr_dumpfiles(void);

unsigned int fda_filemgr_getCnt(void * iter);

unsigned int fda_filemgr_getPendingCnt(void);

unsigned int fda_filemgr_getUnSyncNum(void);

void * fda_filemgr_getIter(void);

FDA_RET fda_filemgr_getnext(void * pIter, char * name, int len, unsigned int * fileSize, char * pTransDone);

FDA_RET fda_filemgr_confirm(void * pIter);

FDA_RET fda_filemgr_confirmSync(void);

FDA_RET fda_filemgr_seturi(void * pIter, char * uri);

FDA_RET fda_filemgr_getReport(char * buf, int * size, int * pFileCnt);

int fda_filemgr_getReady(void);

void fda_filemgr_wakeup(void);

void fda_filemgr_sleep(void);

void fda_filemgr_saveprog(void);

/* formatter */
int fda_asc_formatter(RAM_FILE * rf, char * src, char * dst);

/* network */
void fda_net_init(void);

void fda_net_wakeup(void);

void fda_net_sleep(void);

void fda_net_handleCmd(unsigned char * data, int len);

void fda_net_scanSend(void);

int fda_net_getReply(int * pRes, char * pTime, unsigned int * pSeq, unsigned short * pId);

int fda_net_getReport(char * rpttime, unsigned int * flowid, char * queryId, char * qIdLen);

void fda_net_confirmSync(void);

int fda_udp_run(void);

