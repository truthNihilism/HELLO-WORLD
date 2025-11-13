
#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <pthread.h>
#include "qep_port.h"

#include "log_038.h"
#include "nm_api.h"
#include "pm_api.h"
#include "tcom_api.h"
#include "shell_api.h"
#include "dev_api.h"
#include "can_api.h"
#include "timer.h"
#include "cfg_api.h"
#include "cJSON.h"

#include "http_uploader_api.h"
#include "http_uploader.h"
#include "../foton/foton_canacq.h"
#ifdef FOTON_FULLDATA_ACQ
#include "fda.h"
#endif

#ifdef FOTON_ZONED_DATA
#include "../zoneddata/zd.h"
unsigned int g_zd_sleep = 0;
extern unsigned int g_readyCnt;
extern void zd_set_mode(int mode);
#endif

#define printf(s) do{}while(0)
#define NEXT_HTTPREQ_DELAY (9)

#define STBIT(a,b)  (a |= (1<<b))
#define CLBIT(a,b)  (a &= ~(1<<b))

extern bool dev_is_time_syn(void);

extern uint32_t ft_getRegState(void);

extern char srv_evt_enable;

typedef struct {
    /* protected: */
    QHsm super;

    /* private: */
    uint8_t loopcnt;
    uint8_t igchkcnt;
    uint8_t chgchkcnt;
    uint8_t uploadchkcnt;

    /* storage */
    uint8_t storageReady;  /* wait till emmc ready */
    uint8_t verTblReady;   /* wait till version table loaded */
    uint8_t hasTbl;
    uint8_t capturing;     /* can sampling */
    
    /* http version table check against http server */
    uint8_t chk_ontheway;  /* one http request was sending or sent and result from server was expected */
    uint8_t chk_timedOut;  /* one http request was sent and there was no response from server for quite a while */
    uint8_t chk_resulttrig;
    uint8_t chk_delay;
    uint8_t chk_consecutive;
    
    /* http can data upload to http server */
    uint8_t ontheway;  /* one http request was sending or sent and result from server was expected */
    uint8_t timedOut;  /* one http request was sent and there was no response from server for quite a while */
    uint8_t resulttrig;
    uint8_t delay;
    uint8_t consecutive;
    uint8_t onemore;
    uint8_t uploadstate;
    uint8_t printreducer;
} QHsmHttpUploader;

QHsmHttpUploader uploader;

static QState uploader_initial(QHsmHttpUploader * const me, void const * const par);

/* first level states */
static QState uploader_idle(QHsmHttpUploader * const me, QEvt const * const e);
static QState uploader_working(QHsmHttpUploader * const me, QEvt const * const e);
static QState uploader_sendlast(QHsmHttpUploader * const me, QEvt const * const e);
static QState uploader_off(QHsmHttpUploader * const me, QEvt const * const e);

/* sub states of 'working' */
static QState uploader_reqver(QHsmHttpUploader * const me, QEvt const * const e);
static QState uploader_stopchk(QHsmHttpUploader * const me, QEvt const * const e);
static QState uploader_upload(QHsmHttpUploader * const me, QEvt const * const e);

typedef struct {
    int aaa;
} httpup_stat_t;

typedef union
{
    int network;
    int socket;
    QEvt evt;
} httpup_msg_t;

typedef enum
{
    HTTP_UPLOADER_MSG_NETWORK = MPU_MID_HTTP_UPLODER,
    HTTP_UPLOADER_MSG_STATUS,
    HTTP_UPLOADER_MSG_1S_TMO,
    HTTP_UPLOADER_MSG_QHSM_EVT
} HTTP_UPLOADER_MSG_TYPE;

extern int protocol_wait_msg(uint16_t mid, int pipe, TCOM_MSG_HEADER *msg, void *msgdata, int timeout);
extern int  ft_get_chg_state(void);
static int  http_uploader_allow_sleep = 1;
static timer_t chktimer;

static unsigned int getIGON(void)
{
    uint8_t onvalue; 
    unsigned int len = 1;
            
    st_get(ST_ITEM_KL15_SIG, &onvalue, &len);
    return (unsigned int)onvalue;
}

static unsigned int getCHGON(void)
{
    return ft_get_chg_state();
}

static void uploader_evt_cb(HTTPUPLOADER_CB_EVT evt, void * arg)
{
    switch(evt)
    {
        case CB_EVT_STORAGE_READY:{
            httpuploader_send_evt(USR_EVT_STORAGE_READY);
        }
        break;
        
        case CB_EVT_VERTBL_LOADED:{
            unsigned int hasTbl = *(unsigned int *)arg;

            if(hasTbl)
            {
                httpuploader_send_evt(USR_EVT_HASTBL);
            }
            else
            {
                httpuploader_send_evt(USR_EVT_HASNOTBL);
            }
        }
        break;

        case CB_EVT_VERTBL_POST_SUCCESS:{
            HTTPUP_RESPONSE * pRes = (HTTPUP_RESPONSE *)arg;
            cJSON * json;
            
            if(pRes->len)
            {
                log_o(LOG_HTTPUP, "http resp size %d (%s)", pRes->len, pRes->resp);
                json = cJSON_Parse(pRes->resp);
                if(json)
                {
                    unsigned int ii, jj;
                    unsigned int resCode = USR_EVT_VER_RET_NA - USR_EVT_VER_RET_0;
                    unsigned int verTbl = 0;
                    unsigned int upTime = 0;
                    
                    char *json_str = cJSON_Print(json);
                    if (json_str) {
                                log_o(LOG_HTTPUP,"%s\n", json_str);
                                free(json_str);
                        }
                    log_o(LOG_HTTPUP, "array size(%d) %s", cJSON_GetArraySize(json), cJSON_Print(json));
                    for(ii = 0; ii < cJSON_GetArraySize(json); ii++)
                    {
                        cJSON * tmpJson;
                        
                        tmpJson = cJSON_GetArrayItem(json, ii);
                        log_o(LOG_HTTPUP, "tmpJson->string(%s)",tmpJson->string);
                        if((strncmp(tmpJson->string, "result", 6) == 0) && ((tmpJson->type == cJSON_String) || (tmpJson->type == cJSON_Number)))
                        {
                            if(tmpJson->type == cJSON_String)
                            {
                                log_o(LOG_HTTPUP, "result(str): %s", tmpJson->valuestring);
                                if(sscanf(tmpJson->valuestring, "%u", &resCode) != 1){
                                    log_o(LOG_HTTPUP, "result conversion failed");
                                    break;
                                }
                            }

                            if(tmpJson->type == cJSON_Number)
                            {
                                log_i(LOG_HTTPUP, "result(int): %d", tmpJson->valueint);
                                resCode = tmpJson->valueint;
                            }
                            
                            if(resCode >= (USR_EVT_VER_RET_NA - USR_EVT_VER_RET_0))
                            {
                                log_e(LOG_HTTPUP, "invalid resCode %d", resCode);
                                break;
                            }
                            
                            /* post event of rescode */
                            if(resCode || uploader.uploadstate){
                                log_i(LOG_HTTPUP, "send evt %d (0:12 1:13 2:14 3:15 4:16 5:17)", resCode + USR_EVT_VER_RET_0);
                                httpuploader_send_evt(resCode + USR_EVT_VER_RET_0);
                            }
                        }

                        if((!resCode) && (strncmp(tmpJson->string, "table", 5) == 0) && (tmpJson->type == cJSON_Object))
                        {
                            cJSON * subJson;
                            log_o(LOG_HTTPUP, "table: size(%d) %s", cJSON_GetArraySize(tmpJson), cJSON_Print(tmpJson));

                            //subJson = tmpJson->child;
                            subJson = tmpJson;
                            log_o(LOG_HTTPUP, "sub  : %s", cJSON_Print(subJson));
                            for(jj = 0; jj < cJSON_GetArraySize(subJson); jj++)
                            {
                                cJSON * bottomJson;
                                bottomJson = cJSON_GetArrayItem(subJson, jj);
                                if(((strncasecmp(bottomJson->string, "configVersion", 12) == 0) ||  \
                                     (strncasecmp(bottomJson->string, "tableversion", 12) == 0)) &&  \
                                     (bottomJson->type == cJSON_String))
                                {
                                    unsigned char dataBuf[64 + 1];
                                    
                                    log_o(LOG_HTTPUP, "configVersion: %s", bottomJson->valuestring);

                                    memset(dataBuf, 0, sizeof(dataBuf));
                                    strncpy((char *)dataBuf, bottomJson->valuestring, sizeof(dataBuf) - 1);
                                    
                                    cfg_set_by_id(CFG_ITEM_FT_HTTP_POST_TBLVERSION,  dataBuf, 64, 1);
                                    verTbl = 1;
                                }

                                if((strncasecmp(bottomJson->string, "updateTime", 10) == 0) && (bottomJson->type == cJSON_String))
                                {
                                    unsigned char dataBuf[32 + 1];
                                    
                                    log_o(LOG_HTTPUP, "updateTime: %s", bottomJson->valuestring);

                                    memset(dataBuf, 0, sizeof(dataBuf));
                                    strncpy((char *)dataBuf, bottomJson->valuestring, sizeof(dataBuf) - 1);
                                    
                                    cfg_set_by_id(CFG_ITEM_FT_HTTP_POST_UPDATETIME,  dataBuf, 32, 0);
                                    upTime = 1;
                                }

#ifdef FOTON_ZONED_DATA
                                if((strncmp(bottomJson->string, "params", 6) == 0) && (bottomJson->type == cJSON_Object))
                                {
                                    cJSON * item;
                                    unsigned int val = 0;
                                    item = cJSON_GetObjectItem(bottomJson, "CY_REPORT");
                                    
                                    log_o(LOG_HTTPUP, "CY_REPORT: %s", item->valuestring);

                                    sscanf(item->valuestring, "%u", &val);
                                    if(val > 3)
                                    {
                                        val = 0;
                                    }

                                    zd_set_mode(val);
                                }
#endif
                            }

                            if((verTbl == 1) && (upTime == 1) && (httpuploader_store_saveVerTbl(pRes->resp) == 0))
                            {
                                unsigned char has = 1;
                                
                                /* change hasTbl to 1 */
                                cfg_set_by_id(CFG_ITEM_FT_HTTP_POST_HASTBL, &has, 1, 0);
                                uploader.hasTbl = 1;

                                log_o(LOG_HTTPUP, "send evt %d (0:12 1:13 2:14) has tbl", resCode + USR_EVT_VER_RET_0);
                                /* post event of rescode */
                                httpuploader_send_evt(resCode + USR_EVT_VER_RET_0);
                            }
                            else
                            {
                                log_o(LOG_HTTPUP, "send evt %d (0:12 1:13 2:14)", resCode + USR_EVT_VER_RET_0);
                                /* post event of rescode */
                                httpuploader_send_evt(resCode + USR_EVT_VER_RET_0);
                            }
                        }
                    }
                    /* Parse to get result code, and parse to get version table if result code equals to ZERO */
                    cJSON_Delete(json);
                }
            }
        }
        break;
        
        default:
        break;
    }
}

void Q_onAssert(char_t const * const module, int_t const location)
{
    log_o(LOG_HTTPUP, "[assert] %s, %d", module, location);
}

void HttpUploaderHsm_ctor(QHsmHttpUploader * me, QStateHandler initial) {    
    QHsm_ctor(&me->super, initial);
}

static QState uploader_initial(QHsmHttpUploader * const me, void const * const par) {
    (void)par; /* unused parameter */
    
    return Q_TRAN(&uploader_idle);
}

static QState uploader_idle(QHsmHttpUploader * const me, QEvt const * const e) {
    QState status_ = Q_HANDLED();
    switch (e->sig) {
        case Q_ENTRY_SIG: {
            printf("[idle] ENTRY;\r\n");
            status_ = Q_HANDLED();
            break;
        }

        case Q_EXIT_SIG: {
            printf("[idle] EXIT;\r\n");
            status_ = Q_HANDLED();

            me->igchkcnt = 0;
            me->chgchkcnt= 0;
            break;
        }
		
        case Q_INIT_SIG: {
            printf("[idle] INIT;\r\n");
			status_ = Q_HANDLED(); //status_ = Q_UNHANDLED();
            break;
        }

        case USR_EVT_1S_TMO: {
            // log_o(LOG_HTTPUP, "[idle] igchkcnt  %d", me->igchkcnt);
            // log_o(LOG_HTTPUP, "[idle] chgchkcnt %d", me->chgchkcnt);
            
            if(getIGON())
            {
                if((++me->igchkcnt) >= 3)
    			{
                    status_ = Q_TRAN(&uploader_working);
    			}
            }
            else
            {
                me->igchkcnt = 0;
            }

            if(getCHGON())
            {
                if((++me->chgchkcnt) >= 3)
    			{
                    status_ = Q_TRAN(&uploader_working);
    			}
            }
            else
            {
                me->chgchkcnt = 0;
            }
			
            break;
        }

        default: {
            status_ = Q_SUPER(&QHsm_top);
            break;
        }
    }
    return status_;
}

static QState uploader_working(QHsmHttpUploader * const me, QEvt const * const e) {
    QState status_ = Q_HANDLED();
	if(e)
	{
	    switch (e->sig) {
	        case Q_ENTRY_SIG: {
	            printf("[working] ENTRY;\r\n");
	            status_ = Q_HANDLED();

	            me->igchkcnt = 0;
                me->chgchkcnt= 0;

                http_uploader_allow_sleep = 0;
	            break;
	        }

	        case Q_EXIT_SIG: {
	            printf("[working] EXIT;\r\n");
	            status_ = Q_HANDLED();
	            break;
	        }
			
	        case Q_INIT_SIG: {
	            printf("[working] INIT;\r\n");
	            status_ = Q_TRAN(&uploader_reqver);
	            break;
	        }

            case USR_EVT_1S_TMO: {               
                if( !getIGON() && !getCHGON() )
                {
                    log_o(LOG_HTTPUP, "[working] igchkcnt  %d", me->igchkcnt);
                    if((++me->igchkcnt) >= 3)
        			{
                        status_ = Q_TRAN(&uploader_sendlast);
        			}
                }
                else
                {
                    me->igchkcnt = 0;
                }
    			
                break;
            }
	        
	        default: {
	            status_ = Q_SUPER(&QHsm_top);
	            break;
	        }
	    }
	}
    return status_;
}

static QState uploader_sendlast(QHsmHttpUploader * const me, QEvt const * const e) {
    QState status_ = Q_HANDLED();
	if(e)
	{
	    switch (e->sig) {
	        case Q_ENTRY_SIG: {
	            printf("[sendlast] ENTRY;\r\n");
	            status_ = Q_HANDLED();

	            me->uploadchkcnt = 0;
	            break;
	        }

	        case Q_EXIT_SIG: {
	            printf("[sendlast] EXIT;\r\n");
	            status_ = Q_HANDLED();
	            break;
	        }
			
	        case Q_INIT_SIG: {
	            printf("[sendlast] INIT;\r\n");
	            status_ = Q_HANDLED();
	            break;
	        }

            case USR_EVT_1S_TMO: {
                /* check last send status */
                if(!me->ontheway)
                {
                    log_o(LOG_HTTPUP, " go off state (due to no work to do)");
                    if((me->onemore) && (httpuploader_store_getCanData() == 0))
                    {
                        me->onemore = 0;
                        me->ontheway = 1;
                        me->uploadchkcnt = 0;
                        
                        log_o(LOG_HTTPUP, " post last candata to server");
                        httpuploader_postCanData(&uploader_evt_cb);
                    }
                    else
                    {
                        log_i(LOG_HTTPUP, " no local data");
                        status_ = Q_TRAN(&uploader_off);
                    }
                    break;
                }
                
                if((++me->uploadchkcnt) >= 20)
    			{
    			    log_o(LOG_HTTPUP, " go off state (due to post timedout)");
    			    me->ontheway = 0;
                    status_ = Q_TRAN(&uploader_off);
    			}
			
                break;
            }

            case USR_EVT_VER_RET_4: {
	            printf("[sendlast] USR_EVT_VER_RET_4;\r\n");

                me->ontheway = 0;
                httpuploader_store_confirmCanCap();
                
                if(!me->onemore)
                {
                    status_ = Q_TRAN(&uploader_off);
                }
	            break;
	        }

	        case USR_EVT_VER_RET_3:
	        {
	            printf("[sendlast] USR_EVT_VER_RET_3;\r\n");

	            me->ontheway = 0;
                status_ = Q_TRAN(&uploader_off);

                if(!me->onemore)
                {
                    status_ = Q_TRAN(&uploader_off);
                }
	            break;
	        }

	        case USR_EVT_VER_RET_5:
	        {
	            printf("[sendlast] USR_EVT_VER_RET_5;\r\n");

	            me->ontheway = 0;
                status_ = Q_TRAN(&uploader_off);

                if(!me->onemore)
                {
                    status_ = Q_TRAN(&uploader_off);
                }
	            break;
	        }
	        
            case USR_EVT_UPLOAD_SUCCESS: {
            	log_o(LOG_HTTPUP, " go off state (due to upload success)");
                status_ = Q_TRAN(&uploader_off);
	            break;
	        }

	        case USR_EVT_UPLOAD_NAK: {
	            log_o(LOG_HTTPUP, " go off state (due to upload nak)");
                status_ = Q_TRAN(&uploader_off);
	            break;
	        }

	        case USR_EVT_UPLOAD_TMO: {
	            log_o(LOG_HTTPUP, " go off state (due to upload tmo)");
                status_ = Q_TRAN(&uploader_off);
	            break;
	        }
	        
	        default: {
	            status_ = Q_SUPER(&QHsm_top);
	            break;
	        }
	    }
	}
    return status_;
}

static QState uploader_off(QHsmHttpUploader * const me, QEvt const * const e) {
    QState status_ = Q_HANDLED();
	if(e)
	{
	    switch (e->sig) {
	        case Q_ENTRY_SIG: {
	            printf("[off] ENTRY;\r\n");
	            status_ = Q_HANDLED();

	            me->igchkcnt = 0;
	            me->chgchkcnt= 0;

	            http_uploader_allow_sleep = 1;
	            break;
	        }

	        case Q_EXIT_SIG: {
	            printf("[off] EXIT;\r\n");
	            status_ = Q_HANDLED();

	            http_uploader_allow_sleep = 0;
	            break;
	        }
			
	        case Q_INIT_SIG: {
	            printf("[off] INIT;\r\n");
	            status_ = Q_HANDLED();
	            break;
	        }

            case USR_EVT_1S_TMO: {                
                if(getIGON())
                {
                    log_o(LOG_HTTPUP, "[off] igchkcnt  %d", me->igchkcnt);
                    if((++me->igchkcnt) >= 3)
        			{
                        status_ = Q_TRAN(&uploader_working);
        			}
                }
                else
                {
                    me->igchkcnt = 0;
                }

                if(getCHGON())
                {
                    log_o(LOG_HTTPUP, "[off] chgchkcnt %d", me->chgchkcnt);
                    if((++me->chgchkcnt) >= 3)
        			{
                        status_ = Q_TRAN(&uploader_working);
        			}
                }
                else
                {
                    me->chgchkcnt = 0;
                }
    			
                break;
            }
        
	        default: {
	            status_ = Q_SUPER(&QHsm_top);
	            break;
	        }
	    }
	}
    return status_;
}

static QState uploader_reqver(QHsmHttpUploader * const me, QEvt const * const e) {
    QState status_ = Q_UNHANDLED();
	if(e)
	{
        log_o(LOG_HTTPUP, " e->sig(%d)", e->sig);
	    switch (e->sig) {
	        case Q_ENTRY_SIG: {
	            printf("[reqver] ENTRY;\r\n");
	            status_ = Q_HANDLED();

                me->chk_ontheway = 0;
                me->hasTbl = 0;
                me->chk_consecutive = 0;
                
                me->storageReady = 0;
                me->verTblReady = 0;
                
	            break;
	        }

	        case Q_EXIT_SIG: {
	            printf("[reqver] EXIT;\r\n");
	            status_ = Q_HANDLED();
	            break;
	        }
			
	        case Q_INIT_SIG: {
	            printf("[reqver] INIT;\r\n");
	            status_ = Q_HANDLED();
	            break;
	        }

            case USR_EVT_1S_TMO: {
                printf("[reqver] 1s tick\r\n");
                
                if(!me->storageReady)
                {
                    httpuploader_store_checkReady(&uploader_evt_cb);
                    break;
                }

                if(!me->verTblReady)
                {
                    httpuploader_store_checkVerTbl(&uploader_evt_cb);
                    break;
                }
                
                if(me->chk_delay)
                    me->chk_delay--;
                    
                if((!me->chk_delay) && (!me->chk_ontheway))
                {
                    me->chk_ontheway = 1;
                    me->chk_timedOut = 0;
                    me->chk_resulttrig = 0;
                    
                    log_o(LOG_HTTPUP, " post ver table start hasTbl(%d)", me->hasTbl);
                    if(me->hasTbl)
                    {
                        // post table with version and update time
                        httpuploader_postVerTable(&uploader_evt_cb);
                    }
                    else
                    {
                        // post table with empty content
                        httpuploader_postEmptyTable(&uploader_evt_cb);
                    }
                }
                    
                if(me->chk_ontheway)
                {
                    if(me->chk_resulttrig++ > 20)
                    {
                        me->chk_ontheway = 0;
                        me->chk_timedOut = 1;
                        me->chk_delay = NEXT_HTTPREQ_DELAY;
                        log_i(LOG_HTTPUP, " post ver table timed out");
                    }
                }
	            break;
	        }
	        
	        case USR_EVT_10S_TMO: {
	            printf("[reqver] USR_EVT_10S_TMO;\r\n");
            	
	            break;
	        }

            case USR_EVT_VER_RET_0: {
	            printf("[reqver] USR_EVT_VER_RET_0;\r\n");

	            me->chk_ontheway = 0;
                me->chk_timedOut = 0;
                me->chk_delay = NEXT_HTTPREQ_DELAY;
                
                if(++me->chk_consecutive > 2)
                {
                    status_ = Q_TRAN(&uploader_stopchk);
                }
            	log_o(LOG_HTTPUP, " consecutive %u", me->chk_consecutive);
            	
	            break;
	        }

	        case USR_EVT_VER_RET_1: {
	            printf("[reqver] USR_EVT_VER_RET_1;\r\n");

	            me->chk_ontheway = 0;
                me->chk_timedOut = 0;
                me->chk_delay = NEXT_HTTPREQ_DELAY;
                me->chk_consecutive = 0;
                
            	if(me->hasTbl)
            	{
                    httpuploader_store_delVerTbl();
                    me->hasTbl = 0;
            	}
            	else
            	{
#ifdef FOTON_ZONED_DATA
                    
                    zd_set_mode(3);
#endif
                    status_ = Q_TRAN(&uploader_stopchk);
            	}
            	
	            break;
	        }

	        case USR_EVT_VER_RET_2: {
	            printf("[reqver] USR_EVT_VER_RET_2;\r\n");

	            me->chk_ontheway = 0;
                me->chk_timedOut = 0;
                me->chk_delay = NEXT_HTTPREQ_DELAY;
                me->chk_consecutive = 0;
                
            	if(me->hasTbl)
            	{
                    status_ = Q_TRAN(&uploader_upload);
            	}
            	else
            	{
                    status_ = Q_TRAN(&uploader_stopchk);
            	}
            	
	            break;
	        }

	        case USR_EVT_STORAGE_READY:{
	            printf("[reqver] USR_EVT_STORAGE_READY;\r\n");
	            me->storageReady = 1;
	            break;
	        }

	        case USR_EVT_HASTBL:{
	            printf("[reqver] USR_EVT_HASTBL;\r\n");
	            me->verTblReady = 1;
	            me->hasTbl = 1;
                log_o(LOG_HTTPUP, "hasTbl(%d)",me->hasTbl);
                break;
	        }

	        case USR_EVT_HASNOTBL:{
	            printf("[reqver] USR_EVT_HASNOTBL;\r\n");
	            me->verTblReady = 1;
	            me->hasTbl = 0;
                log_o(LOG_HTTPUP, "USR_EVT_HASNOTBL");
                break;
	        }
	        
	        default: {
	            status_ = Q_SUPER(&uploader_working);
	            break;
	        }
	    }
	}
    return status_;
}

static QState uploader_stopchk(QHsmHttpUploader * const me, QEvt const * const e) {
    QState status_ = Q_UNHANDLED();
	if(e)
	{
	    switch (e->sig) {
	        case Q_ENTRY_SIG: {
	            printf("[stopchk] ENTRY;\r\n");
	            status_ = Q_HANDLED();
	            break;
	        }

	        case Q_EXIT_SIG: {
	            printf("[stopchk] EXIT;\r\n");
	            status_ = Q_HANDLED();
	            break;
	        }
			
	        case Q_INIT_SIG: {
	            printf("[stopchk] INIT;\r\n");
	            status_ = Q_HANDLED();
	            break;
	        }

	        default: {
	            status_ = Q_SUPER(&uploader_working);
	            break;
	        }
	    }
	}
    return status_;
}

static QState uploader_upload(QHsmHttpUploader * const me, QEvt const * const e) {
    QState status_ = Q_UNHANDLED();
	if(e)
	{
	    switch (e->sig) {
	        case Q_ENTRY_SIG: {
	            printf("[upload] ENTRY;\r\n");

                if(httpuploader_store_pushVerTable()){
                    me->consecutive = 0;
                    me->capturing = 0;
                    me->uploadstate = 1;
                }else{
                    me->consecutive = 0;
                    me->capturing = 0;
                    me->uploadstate = 0;
                }
                
                status_ = Q_HANDLED();
	            break;
	        }

	        case Q_EXIT_SIG: {
	            printf("[upload] EXIT;\r\n");

	            httpuploader_store_stopCanCap();
	            me->onemore = 1;
	            me->uploadstate = 0;
	            
	            status_ = Q_HANDLED();
	            break;
	        }
			
	        case Q_INIT_SIG: {
	            printf("[upload] INIT;\r\n");
	            status_ = Q_HANDLED();
	            break;
	        }

            case USR_EVT_1S_TMO: {
                if(!me->capturing)
                {
                    httpuploader_store_startCanCap();
                    me->capturing = 1;
                }
                
                if(me->delay)
                    me->delay--;
                    
                if((!me->delay) && (!me->ontheway))
                {
                    if(httpuploader_store_getCanData() == 0)
                    {
                        me->ontheway = 1;
                        me->timedOut = 0;
                        me->resulttrig = 0;
                        
                        log_i(LOG_HTTPUP, " http post candata to server");
                        httpuploader_postCanData(&uploader_evt_cb);
                    }
                    else
                    {
                        log_i(LOG_HTTPUP, " no local data");
                    }
                }
                    
                if(me->ontheway)
                {
                    if(me->resulttrig++ > 20)
                    {
                        me->ontheway = 0;
                        me->timedOut = 1;
                        me->delay = 3;
                        log_o(LOG_HTTPUP, " http post candata to server timed out");
                    }
                }
	            break;
	        }

            case USR_EVT_VER_RET_0:
            case USR_EVT_VER_RET_4: {
	            printf("[upload] USR_EVT_VER_RET_0 or 4;\r\n");
	            me->ontheway = 0;
                me->timedOut = 0;
                me->delay = 1;
                me->consecutive = 0;

                log_o(LOG_HTTPUP, " confirm can data (due to success upload)");
	            httpuploader_store_confirmCanCap();
                status_ = Q_HANDLED();
	            break;
	        }

	        case USR_EVT_VER_RET_3: {
	            printf("[upload] USR_EVT_VER_RET_3;\r\n");
                me->ontheway = 0;
                me->timedOut = 0;
                me->delay = 3;
	            me->consecutive++;
	            if(me->consecutive > 2)
	            {
	                log_o(LOG_HTTPUP, " confirm can data (due to consecutive evt 3)");
                    httpuploader_store_confirmCanCap();
                    me->consecutive = 0;
	            }
	            
                status_ = Q_HANDLED();
	            break;
	        }

	        case USR_EVT_VER_RET_5: {
	            printf("[upload] USR_EVT_VER_RET_5;\r\n");
	            me->ontheway = 0;
                me->timedOut = 0;
                me->delay = 3;
                me->consecutive++;
                if(me->consecutive > 2)
	            {
	                log_o(LOG_HTTPUP, " confirm can data (due to consecutive evt 5)");
                    httpuploader_store_confirmCanCap();
                    me->consecutive = 0;
	            }
	            
                status_ = Q_HANDLED();
	            break;
	        }
	        
            case USR_EVT_UPLOAD_SUCCESS: {
	            printf("[upload] USR_EVT_UPLOAD_SUCCESS;\r\n");
            	me->ontheway = 0;
                me->timedOut = 0;
                me->delay = 0;
	            break;
	        }

	        case USR_EVT_UPLOAD_NAK: {
	            printf("[upload] USR_EVT_UPLOAD_NAK;\r\n");
            	
	            break;
	        }

	        case USR_EVT_UPLOAD_TMO: {
	            printf("[upload] USR_EVT_UPLOAD_TMO;\r\n");
            	
	            break;
	        }
	        
	        default: {
	            status_ = Q_SUPER(&uploader_working);
	            break;
	        }
	    }
	}
    return status_;
}
#if 0
static int httpuploader_nm_callback(NET_TYPE type, NM_STATE_MSG nmmsg)
{
    TCOM_MSG_HEADER msg;
    int network;

    if (NM_PUBLIC_NET != type)
    {
        return 0;
    }

    switch (nmmsg)
    {
        case NM_REG_MSG_CONNECTED:
            network = 1;
            break;

        case NM_REG_MSG_DISCONNECTED:
            network = 0;
            break;

        default:
            return -1;
    }

    msg.msgid    = HTTP_UPLOADER_MSG_NETWORK;
    msg.sender   = MPU_MID_HTTP_UPLODER;
    msg.receiver = MPU_MID_HTTP_UPLODER;
    msg.msglen   = sizeof(network);

    return tcom_send_msg(&msg, &network);
}

static int httpuploader_data_can_cb(uint32_t event, uint32_t arg1, uint32_t arg2)
{
    switch (event)
    {
        case CAN_EVENT_ACTIVE:
            //canact = 1;
            break;

        case CAN_EVENT_SLEEP:
        case CAN_EVENT_TIMEOUT:
            //canact = 0;
            break;

        case CAN_EVENT_DATAIN:
            {
                break;
            }

        default:
            break;
    }

    return 0;
}
#endif
void httpuploader_send_evt(USR_DEF_EVT evt)
{
    TCOM_MSG_HEADER msg;
    QEvt e;

    e.sig = evt;
    msg.msgid    = HTTP_UPLOADER_MSG_QHSM_EVT;
    msg.sender   = MPU_MID_HTTP_UPLODER;
    msg.receiver = MPU_MID_HTTP_UPLODER;
    msg.msglen   = sizeof(QEvt);

    tcom_send_msg(&msg, &e);
}

static void httpuploader_show_status(httpup_stat_t *state)
{
    shellprintf(" HttpUploader status\r\n");
    #if 0
    shellprintf("  can         : %s\r\n", state->can ? "active" : "inactive");
    shellprintf("  network     : %s\r\n", state->network ? "on" : "off");
    shellprintf("  socket      : %s\r\n", sock_strstat(sock_status_ext(state->socket)));
    shellprintf("  server      : %s\r\n", state->online ? "connected" : "unconnected");
    shellprintf("  suspend     : %s\r\n", state->suspend ? "yes" : "no");
    shellprintf("  log out     : %s\r\n", state->login ? "no" : "yes");

    shellprintf("  server url  : %s : %u\r\n", gb_addr.url, gb_addr.port);
    shellprintf("  vin         : %s\r\n", gb_vin);


    shellprintf("  rpt period  : %u s\r\n", gb_data_get_intv());
    shellprintf("  srv timeout : %u s\r\n", gb_timeout);
    shellprintf("  reg period  : %u s\r\n", gb_regintv);
    shellprintf("  reg seq     : %u\r\n", gb_regseq);
    shellprintf("  fix iccid   : %s\r\n", gb_iccid);
    shellprintf("  batt code   : %s\r\n", gb_battcode);
    #endif
}

#ifdef FOTON_ZONED_DATA
extern unsigned int g_startsplit;
extern void zd_net_confirm_str(void);
extern void zd_net_get_str(char * pBuf, unsigned int * pLen);
extern int zd_http_json_post(char * str, unsigned int slen, unsigned int server);
extern void zd_net_get_evtstr(char * pBuf, unsigned int * pLen);
extern void zd_net_confirm_evtstr(void);
extern char * zd_get_timestr(unsigned int sec);
extern unsigned int zd_get_timesec(void);
#endif

static void *httpuploader_main(void)
{
    int tcomfd;

    log_o(LOG_HTTPUP, "http_uploader thread running");

    prctl(PR_SET_NAME, "httpuploader");

    if ((tcomfd = tcom_get_read_fd(MPU_MID_HTTP_UPLODER)) < 0)
    {
        log_e(LOG_HTTPUP, "get module pipe failed, thread exit");
        return NULL;
    }

    if (tm_create(TIMER_REL, HTTP_UPLOADER_MSG_1S_TMO, MPU_MID_HTTP_UPLODER, &chktimer))
    {
        log_e(LOG_HTTPUP, "create timer fail, thread exit");
        return NULL;
    }

    tm_start(chktimer, 1000, TIMER_TIMEOUT_REL_PERIOD);
    
    while (1)
    {
        TCOM_MSG_HEADER msg;
        httpup_msg_t msgdata;
        httpup_stat_t state;
        int res;

        res = protocol_wait_msg(MPU_MID_HTTP_UPLODER, tcomfd, &msg, &msgdata, 200);

        if (res < 0)
        {
            log_e(LOG_HTTPUP, "thread exit unexpectedly, error:%s", strerror(errno));
            break;
        }

        switch (msg.msgid)
        {
            case HTTP_UPLOADER_MSG_NETWORK:
                log_i(LOG_HTTPUP, "get NETWORK message: %d", msgdata.network);
#if 0
                if (state.network != msgdata.network)
                {
                    gb_reset(&state);
                    state.network = msgdata.network;
                }
#endif
                break;

            case PM_MSG_EMERGENCY:
            case PM_MSG_SLEEP:
#ifdef FOTON_FULLDATA_ACQ
                fda_module_turnoff();
#endif
#ifdef FOTON_ZONED_DATA
                g_readyCnt = 0;
                g_zd_sleep = 1;
                log_o(LOG_HTTPUP, " [pwr] rcv power down event");
#endif
                break;

            case PM_MSG_RUNNING:
#ifdef FOTON_FULLDATA_ACQ
                fda_module_turnon();
#endif
#ifdef FOTON_ZONED_DATA
                g_zd_sleep = 0;
                log_o(LOG_HTTPUP, " [pwr] rcv power up   event");
#endif
                break;
            case PM_MSG_OFF:
#ifdef FOTON_FULLDATA_ACQ
                fda_module_turnoff();
#endif
#ifdef FOTON_ZONED_DATA
                g_readyCnt = 0;
                g_zd_sleep = 1;
                log_o(LOG_HTTPUP, " [pwr] rcv power off  event");
#endif
                break;

            case HTTP_UPLOADER_MSG_STATUS:
                log_i(LOG_HTTPUP, "get STATUS message");
                httpuploader_show_status(&state);
                break;

            case HTTP_UPLOADER_MSG_1S_TMO:
                {
                    QEvt e;
#ifdef FOTON_ZONED_DATA                    
                    static char sbuf[512 * 1024];
                    unsigned int sbufLen;
                    static unsigned long long lastSentTime;
                    unsigned int criticalCnt;
#endif
                    int aaaa;
                    unsigned int lenn = 4;
                    cfg_get_para(CFG_ITEM_ZD_REPORT_MODE, &aaaa, &lenn);
                    // log_o(LOG_HTTPUP, "reg:(%d) timesyn(%d) zd_sleep(%d) aaaa(%d)",ft_getRegState(),dev_is_time_syn(),g_zd_sleep,aaaa);
                    if(!ft_getRegState())
                    {
                        log_o(LOG_HTTPUP, "reg:%d",ft_getRegState());
                        break;
                    }
                    
                    // wait till time synced
                    if(!dev_is_time_syn())
                    {
                        log_o(LOG_HTTPUP, "time_syn:%d",dev_is_time_syn());
                        break;
                    }

                    if(g_zd_sleep)
                    {
                        log_o(LOG_HTTPUP, "g_zd_sleep:%d",g_zd_sleep);
                        break;
                    }
                    
                    e.sig = USR_EVT_1S_TMO;
                    QHsm_dispatch_((QHsm *)&uploader, &e);

#ifdef FOTON_ZONED_DATA
                    if(tm_get_time() < lastSentTime)
                    {
                        lastSentTime = tm_get_time();
                    }

                    /* critical section */
                    zd_load_para((void *)&criticalCnt, ZD_PARA_CRITICAL_CNT); criticalCnt++;
                    zd_save_para((void *)&criticalCnt, ZD_PARA_CRITICAL_CNT);
                    if(criticalCnt > 3)
                    {
                        if(criticalCnt == 4)
                        {
                            log_o(LOG_HTTPUP, " delete all files (due to consecutive reboot)");
                            zd_del_all();
                        }

                        criticalCnt = 0;
                        zd_save_para((void *)&criticalCnt, ZD_PARA_CRITICAL_CNT);
                    }
                    
                    if(g_readyCnt && (tm_get_time() > lastSentTime + 5000))
                    {
                        {
                            sbufLen = sizeof(sbuf);
                            zd_net_get_str(sbuf, &sbufLen);

                            if(zd_http_json_post(sbuf, sbufLen, 0) != -1){
                                zd_net_confirm_str();
                            }

                            if(sbufLen){
                                lastSentTime = tm_get_time();
                                log_o(LOG_HTTPUP, " delay five second (due to statistic reported)");
                            }
                        }

                        {
                            sbufLen = sizeof(sbuf);
                            zd_net_get_evtstr(sbuf, &sbufLen);
                            
                            if(zd_http_json_post(sbuf, sbufLen, 1) != -1){
                                zd_net_confirm_evtstr();
                            }

                            if(sbufLen){
                                lastSentTime = tm_get_time();
                                log_o(LOG_HTTPUP, " delay five second (due to event reported)");
                            }
                        }
                    }

                    /* critical section */
                    criticalCnt = 0;
                    zd_save_para((void *)&criticalCnt, ZD_PARA_CRITICAL_CNT);
#endif
#ifdef FOTON_FULLDATA_ACQ
                    fda_net_scanSend();
#endif
                }
                break;

            case HTTP_UPLOADER_MSG_QHSM_EVT:
                {
                    QEvt e;
                    memcpy(&e, &msgdata.evt, sizeof(QEvt));
                    log_i(LOG_HTTPUP, "evt: %d", e.sig);
                    QHsm_dispatch_((QHsm *)&uploader, &e);
                }
                break;
                
            case MPU_MID_MID_PWDG:
                pwdg_feed(MPU_MID_HTTP_UPLODER);
                break;
        }

        #if _FOTON_CANACQ_FUNC_ENABLE
        if(ft_getRegState())
        {
            ft_canacq_postCanData( );
        }
        #endif

        usleep(500);
    }

    return NULL;
}

int httpuploader_allow_sleep_handler(PM_EVT_ID id)
{
#ifdef FOTON_FULLDATA_ACQ
    return (http_uploader_allow_sleep && !fda_compressor_busy());
#else
    return http_uploader_allow_sleep;
#endif
}

int httpuploader_allow_sleep_get(void)
{
    return http_uploader_allow_sleep;
}

static int httpuploader_shell_status(int argc, const const char **argv)
{
    TCOM_MSG_HEADER msg;

    msg.msgid    = HTTP_UPLOADER_MSG_STATUS;
    msg.sender   = MPU_MID_HTTP_UPLODER;
    msg.receiver = MPU_MID_HTTP_UPLODER;
    msg.msglen   = 0;

    return tcom_send_msg(&msg, NULL);
}

static int httpuploader_version_server(int argc, const const char **argv)
{
    unsigned char url[256 + 1];
    
    if (argc != 1)
    {
        shellprintf(" usage: hvs <url>\r\n");
        return -1;
    }

    if (strlen(argv[0]) < 8)
    {
        shellprintf(" error: url too short\r\n");
        return -1;
    }

    memset(url, 0, sizeof(url));
    memcpy(url, argv[0], strlen(argv[0]));
    cfg_set_by_id(CFG_ITEM_FT_HTTP_POST_VERTBL_SERVER, url, 256, 0);
    
    return 0;
}

static int httpuploader_data_server(int argc, const const char **argv)
{
    unsigned char url[256 + 1];
    
    if (argc != 1)
    {
        shellprintf(" usage: hds <url>\r\n");
        return -1;
    }

    if (strlen(argv[0]) < 8)
    {
        shellprintf(" error: url too short\r\n");
        return -1;
    }

    memset(url, 0, sizeof(url));
    memcpy(url, argv[0], strlen(argv[0]));
    cfg_set_by_id(CFG_ITEM_FT_HTTP_POST_DATA_SERVER, url, 256, 0);
    
    return 0;
}

#define HTTPUPLOADER_VERTBL_SRV "http://ptsv2.com/t/eastage/post"
#define HTTPUPLOADER_DATA_SRV   "http://ptsv2.com/t/eastage/post" 

static int httpuploader_clr_vertbl(int argc, const const char **argv)
{
    //unsigned char url[256 + 1];
    unsigned char dataBuf[64 + 1];
    unsigned char hasTbl;
    
    if (argc != 1)
    {
        shellprintf(" usage: hclr \r\n");
        return -1;
    }
    
#if 0
    memset(url, 0, sizeof(url));
    memcpy(url, HTTPUPLOADER_VERTBL_SRV, strlen(HTTPUPLOADER_VERTBL_SRV));
    cfg_set_by_id(CFG_ITEM_FT_HTTP_POST_VERTBL_SERVER, url, 256, 1);
    
    memset(url, 0, sizeof(url));
    memcpy(url, HTTPUPLOADER_DATA_SRV, strlen(HTTPUPLOADER_DATA_SRV));
    cfg_set_by_id(CFG_ITEM_FT_HTTP_POST_DATA_SERVER, url, 256, 1);
#endif
    
    memset(dataBuf, 0, sizeof(dataBuf));
    cfg_set_by_id(CFG_ITEM_FT_HTTP_POST_TBLVERSION,  dataBuf, 64, 1);
    cfg_set_by_id(CFG_ITEM_FT_HTTP_POST_UPDATETIME,  dataBuf, 32, 1);
    
    cfg_set_by_id(CFG_ITEM_FT_HTTP_POST_HASTBL, &hasTbl, sizeof(hasTbl), 0);

    shellprintf(" hclr done\r\n");
    
    return 0;
}

#ifdef FOTON_ZONED_DATA
static int zd_main_server(int argc, const const char **argv)
{
    unsigned char url[256 + 1];
    
    if (argc != 1)
    {
        shellprintf(" usage: zdms <url>\r\n");
        return -1;
    }

    if (strlen(argv[0]) < 8)
    {
        shellprintf(" error: url too short\r\n");
        return -1;
    }

    memset(url, 0, sizeof(url));
    memcpy(url, argv[0], strlen(argv[0]));
    cfg_set_by_id(CFG_ITEM_ZD_HTTP_MAIN_SERVER, url, 256, 0);
    
    return 0;
}

static int zd_event_server(int argc, const const char **argv)
{
    unsigned char url[256 + 1];
    
    if (argc != 1)
    {
        shellprintf(" usage: zdes <url>\r\n");
        return -1;
    }

    if (strlen(argv[0]) < 8)
    {
        shellprintf(" error: url too short\r\n");
        return -1;
    }

    memset(url, 0, sizeof(url));
    memcpy(url, argv[0], strlen(argv[0]));
    cfg_set_by_id(CFG_ITEM_ZD_HTTP_EVT_SERVER, url, 256, 0);
    
    return 0;
}

static int zd_options(int argc, const const char **argv)
{
    unsigned int type = 0;
    unsigned int val = 0;
    unsigned int cfglen = 4;
     
    if (!argc || sscanf(argv[0], "%u", &type) != 1)
    {
        shellprintf(" usage: zdopt <type>\r\n");
        return -1;
    }

    if (sscanf(argv[1], "%u", &val) != 1)
    {
        shellprintf(" usage: zdopt <type>\r\n");
        return -1;
    }

    switch(type)
    {
        case 0:
        {
            cfg_set_para(CFG_ITEM_ZD_REPORT_MODE, (unsigned char *)&val, cfglen);
            val = 0;
            cfg_set_para(CFG_ITEM_ZD_REPORT_SETTIME, (unsigned char *)&val, cfglen);
            cfg_set_para(CFG_ITEM_ZD_REPORT_LASTTIME, (unsigned char *)&val, cfglen);
            g_startsplit = 1;
        }
        break;

        case 1:
        {
            char eod0[20] = {0};
            
            if(!val)
                val = zd_get_timesec();
            cfg_set_para(CFG_ITEM_ZD_REPORT_SETTIME, (unsigned char *)&val, cfglen);

            strcpy(eod0, zd_get_timestr(val));
            log_o(LOG_HTTPUP, " settime: %u, %s\r\n", val, eod0);
        }
        break;

        case 2:
        {
            cfg_set_para(CFG_ITEM_ZD_REPORT_LASTTIME, (unsigned char *)&val, cfglen);
        }
        break;

        default:
        break;
    }

    return 0;
}
#endif

#ifdef FOTON_FULLDATA_ACQ
#define START_DAY0 (0x12)
#define STOP_DAY0  (0x12)
#define START_DAY1 (0x13)
#define STOP_DAY1  (0x13)
extern unsigned char fda_chunk_dbg;
extern unsigned char fda_data_source;
extern unsigned char fda_udp_dbg;
extern unsigned char fda_perf_dbg;

static int shcmd_fda(unsigned argc, const char **argv)
{
    unsigned int type = 0;
    
    if (!argc || sscanf(argv[0], "%u", &type) != 1)
    {
        sh_leave(-1, " usage: fda <type>\r\n");
    }

    switch(type)
    {
        case 0:
        {
            unsigned char testcmd[] = {0x21,0x12,0x07,0x11,0x01,0x59,0x01,0x02,0x03,0x04,0x00,0x09,0x84,0x00,0x34, \
            0x5,0x01,0x02,0x03,0x04,0x05,0x00,0x02, \
            0xC2,0xC1,0x00,0x12,0x21,0x12,START_DAY0,0x10,0x10,0x59,0x21,0x12,STOP_DAY0,0x10,0x20,0x59,0x00,0x00,0x00,0x00,0x00,0x00, \
            0xC2,0xC1,0x00,0x12,0x21,0x12,START_DAY1,0x12,0x10,0x59,0x21,0x12,STOP_DAY1,0x12,0x20,0x59,0x00,0x00,0x00,0x00,0x00,0x00};
            /* 8 + 22 + 22 = 0x34 */
            
            fda_net_handleCmd(testcmd, sizeof(testcmd));
        }
        break;

        case 1:
        {
            unsigned char testcmd[] = {0x21,0x12,0x07,0x11,0x01,0x59,0x01,0x02,0x03,0x04,0x00,0x09,0x84,0x00,0x34, \
            0x5,0x02,0x02,0x03,0x04,0x05,0x00,0x02, \
            0xC2,0xC1,0x00,0x12,0x21,0x12,START_DAY0,0x10,0x10,0x59,0x21,0x12,STOP_DAY0,0x10,0x20,0x59,0x00,0x00,0x00,0x00,0x00,0x00, \
            0xC2,0xC1,0x00,0x12,0x21,0x12,START_DAY1,0x12,0x10,0x59,0x21,0x12,STOP_DAY1,0x12,0x20,0x59,0x00,0x00,0x00,0x00,0x00,0x00};
            /* 8 + 22 + 22 = 0x34 */
            
            fda_net_handleCmd(testcmd, sizeof(testcmd));
        }
        break;

        case 2:
        {
            unsigned char url[256 + 1];
    
            if (argc != 2)
            {
                sh_leave(-1, " usage: fda <type> <para>\r\n");
            }

            if (strlen(argv[1]) < 8)
            {
                sh_leave(-1, " error: url too short\r\n");
            }

            sh_print(" argv[1] %s\r\n", argv[1]);
            memset(url, 0, sizeof(url));
            memcpy(url, argv[1], strlen(argv[1]));
            sh_print(" url %s\r\n", url);
            
            //cfg_set_by_id(CFG_ITEM_FDA_HTTP_SERVER, (void *)url, 256, 0);
            cfg_set_para(CFG_ITEM_FDA_HTTP_SERVER, (void *)url, strlen((const char *)url));
        }
        break;

        case 3:
        {
            if (argc != 2){
                sh_print(" usage: fda <type> <para>\r\n");
                return -1;
            }
            
            unsigned int dbg = 0;
            if (sscanf(argv[1], "%u", &dbg) != 1){
                sh_print(" usage: fda <type> <para>\r\n");
                return -1;
            }

            if(dbg == 2){
                fda_perf_dbg = dbg;
            }else{
                fda_chunk_dbg = dbg;
                if(dbg == 0){
                    fda_perf_dbg = 0;
                }
            }
            
            sh_print(" fda_chunk_dbg %u fda_perf_dbg %u\r\n", fda_chunk_dbg, fda_perf_dbg);
        }
        break;

        case 4:
        {
            if (argc != 2){
                sh_print(" usage: fda <type> <para>\r\n");
                return -1;
            }
            
            unsigned int dbg = 0;
            if (sscanf(argv[1], "%u", &dbg) != 1){
                sh_print(" usage: fda <type> <para>\r\n");
                return -1;
            }
            
            fda_udp_dbg = dbg;
            sh_print(" fda_udp_dbg %u\r\n", fda_udp_dbg);
        }
        break;

        case 5:
        {
            if (argc != 2){
                sh_print(" usage: fda <type> <para>\r\n");
                return -1;
            }
            
            unsigned int dbg = 0;
            if (sscanf(argv[1], "%u", &dbg) != 1){
                sh_print(" usage: fda <type> <para>\r\n");
                return -1;
            }
            
            fda_data_source = dbg;
            sh_print(" fda_data_source %u\r\n", fda_data_source);
        }
        break;
        
        case 6:
        {
            uint8_t fda_func_control;
            
            if (argc != 2){
                sh_print(" usage: fda <type> <para>\r\n");
                return -1;
            }
            
            unsigned int dbg = 0;
            if (sscanf(argv[1], "%u", &dbg) != 1){
                sh_print(" usage: fda <type> <para>\r\n");
                return -1;
            }

			if(dbg){
				STBIT(srv_evt_enable,3);
				fda_func_control = 1;
			}else{
				CLBIT(srv_evt_enable,3);
				fda_func_control = 0;
			}
			
			cfg_set_para(CFG_ITEM_FDA_FUNCCONTROL, &fda_func_control, 1);
            sh_print(" fda func ctrl %u\r\n", fda_func_control);
        }
        break;

        case 7:
        {
            uint8_t  fda_func_control;
            uint32_t len = 1;
            cfg_get_para(CFG_ITEM_FDA_FUNCCONTROL, &fda_func_control, &len);
            sh_print(" fda func switch is (%u) and its ram copy is (%u) \r\n", fda_func_control, srv_evt_enable & 0x08);
        }
        break;

        case 8:
        {
            extern unsigned char net_pause_snd;
            
            if (argc != 2){
                sh_print(" usage: fda <type> <para>\r\n");
                return -1;
            }
            
            unsigned int pause = 0;
            if (sscanf(argv[1], "%u", &pause) != 1){
                sh_print(" usage: fda <type> <para>\r\n");
                return -1;
            }
            
            net_pause_snd = pause;
            sh_print(" net_pause_snd %u\r\n", net_pause_snd);
        }
        break;
        
        default:
        break;
    }

    return 0;
}

DECLARE_SHCMD(fda, "fda", "Usage:fda <subfunc> <param>\n");
#endif

static int httpuploader_post_evt(int argc, const const char **argv)
{
    unsigned int event = 0;

    if (argc != 1 || sscanf(argv[0], "%u", &event) != 1)
    {
        shellprintf(" usage: hevt <evt>\r\n");
        return -1;
    }
    
    httpuploader_send_evt(event);
    return 0;
}

int httpuploader_init(INIT_PHASE phase)
{
    int ret = 0;

    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
            httpuploader_initNetwork();
            
            /* explicitly construct the HSM */
            HttpUploaderHsm_ctor(&uploader, (QStateHandler)&uploader_initial);
            
            /* initial transition */
            QHsm_init_((QHsm *)&uploader, 0);

#ifdef FOTON_FULLDATA_ACQ      
            fda_init();
#endif

            //ret |= pm_reg_handler(MPU_MID_HTTP_UPLODER, httpuploader_allow_sleep_handler);
            ret |= shell_cmd_register("upstat", httpuploader_shell_status,      "show httpuploader status");
            ret |= shell_cmd_register("hvs",    httpuploader_version_server,    "http version server");
            ret |= shell_cmd_register("hds",    httpuploader_data_server,       "http data server");
            ret |= shell_cmd_register("hclr",   httpuploader_clr_vertbl,        "clear version table");
            ret |= shell_cmd_register("hevt",   httpuploader_post_evt,          "manual post evt");

#ifdef FOTON_ZONED_DATA
            ret |= shell_cmd_register("zdms",   zd_main_server,    "zoneddata main server");
            ret |= shell_cmd_register("zdes",   zd_event_server,   "zoneddata event server");
            ret |= shell_cmd_register("zdopt",  zd_options,        "zoneddata options");
#endif

            //ret |= dbc_register_callback(&httpuploader_data_dbc_cb)
            //ret |= can_register_callback(&httpuploader_data_can_cb);
            //ret |= nm_register_status_changed(httpuploader_nm_callback);
            break;
    }

    return ret;
}

int httpuploader_run(void)
{
    int ret = 0;
    pthread_t tid;
    pthread_attr_t ta;

    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);

    ret = pthread_create(&tid, &ta, (void *)httpuploader_main, NULL);

    if (ret != 0)
    {
        log_e(LOG_HTTPUP, "pthread_create failed, error: %s", strerror(errno));
        return ret;
    }

    return 0;
}


