
#ifndef __HTTP_UPLOADER_H__
#define __HTTP_UPLOADER_H__

#define MAX_VER_TBL_SIZE   (64 * 1024)
#define MAX_ONE_SHOT_SIZE  (100 * 1024)
#define VER_TBL_SAVE_PATH  "/usrapp/current/data/image/httpcancap.cfg"

typedef enum _USR_DEF_EVT
{
    USR_EVT_1S_TMO = 10,
    USR_EVT_10S_TMO,
    USR_EVT_VER_RET_0,  /* chk  phase: vehicle class has table configured */
    USR_EVT_VER_RET_1,  /* chk  phase: vehicle class has no table configured */
    USR_EVT_VER_RET_2,  /* chk  phase: local table matches what is on server */
    USR_EVT_VER_RET_3,  /* data phase: unknown error */
    USR_EVT_VER_RET_4,  /* data phase: upload success */
    USR_EVT_VER_RET_5,  /* data phase: upload data malformatted */
    USR_EVT_VER_RET_NA,
    USR_EVT_HASTBL,
    USR_EVT_HASNOTBL,
    USR_EVT_STORAGE_READY,
    USR_EVT_UPLOAD_SUCCESS,
    USR_EVT_UPLOAD_NAK,
    USR_EVT_UPLOAD_TMO
} USR_DEF_EVT;

typedef enum _HTTPUPLOADER_CB_EVT
{
    CB_EVT_STORAGE_READY = 0,
    CB_EVT_VERTBL_LOADED,         /* version table loaded from local storage */
    CB_EVT_VERTBL_POST_BEGIN,
    CB_EVT_VERTBL_POST_SUCCESS,   /* ret code should be further examined by caller */
    CB_EVT_VERTBL_POST_NAK,
    CB_EVT_VERTBL_POST_TMO,
    CB_EVT_CANDATA_POST_BEGIN,
    CB_EVT_CANDATA_POST_SUCCESS,
    CB_EVT_CANDATA_POST_NAK,
    CB_EVT_CANDATA_POST_TMO
} HTTPUPLOADER_CB_EVT;

typedef struct _HTTPUP_RESPONSE {
    int  len;
    char resp[MAX_VER_TBL_SIZE];
} HTTPUP_RESPONSE;

typedef void (*HTTPUPLOADER_USER_CB)(HTTPUPLOADER_CB_EVT evt, void * arg);

void httpuploader_send_evt(USR_DEF_EVT evt);

int httpuploader_store_checkReady(HTTPUPLOADER_USER_CB cb);

int httpuploader_store_checkVerTbl(HTTPUPLOADER_USER_CB cb);

int httpuploader_store_delVerTbl(void);

int httpuploader_store_saveVerTbl(char * verStr);

int httpuploader_store_pushVerTable(void);

int httpuploader_store_startCanCap(void);

int httpuploader_store_stopCanCap(void);

int httpuploader_store_getCanData(void);

int httpuploader_store_confirmCanCap(void);

int httpuploader_initNetwork(void);

int httpuploader_postCanData(HTTPUPLOADER_USER_CB cb);

int httpuploader_postEmptyTable(HTTPUPLOADER_USER_CB cb);

int httpuploader_postVerTable(HTTPUPLOADER_USER_CB cb);

unsigned char * httpuploader_store_getVersion(void);

unsigned char * httpuploader_store_getUpTime(void);

extern int cfg_set_by_id(CFG_PARA_ITEM_ID id, void *data, unsigned int len, unsigned char silent);

int httpuploader_init(INIT_PHASE phase);

#endif
