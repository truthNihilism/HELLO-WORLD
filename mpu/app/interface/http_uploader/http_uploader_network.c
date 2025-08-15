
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

#include "http_uploader_api.h"
#include "http_uploader.h"

#include "curl.h"

static unsigned int verPostCnt;
static unsigned int dataPostCnt;
static HTTPUP_RESPONSE chunk;

char * outgoBuf;
unsigned long long dataChunkId;

/*
    version table test stub:
    
    {
       "tableversion":"M4-EV",
       "updatetime":"210303235900",
       "reportingcycle":"30000",
       "items":[
          {
             "cantunnelid":"1",
             "canitems":[
                {
                   "canid":"0x329",
                   "acquisitioncycle":"50"
                },
                {
                   "canid":"0x",
                   "acquisitioncycle":"150"
                }
             ]
          }
       ]
    }
    
*/

extern char * ft_getvin();
extern char * ft_geticcid();

static char * getLocalTimeStr(void)
{
    static char ltBuf[32] = {0};
    time_t rawtime;
    struct tm timeinfo ;

    time (&rawtime);
    //timeinfo = localtime (&rawtime);
    localtime_r(&rawtime,&timeinfo);
    printf (" Current local time and date: %s", asctime(&timeinfo));

    if(timeinfo.tm_year > 30)
    {
        snprintf(ltBuf, sizeof(ltBuf), "%02d-%02d-%02d %02d:%02d:%02d", \
        (timeinfo.tm_year + 1900) % 100, timeinfo.tm_mon + 1, timeinfo.tm_mday, \
         timeinfo.tm_hour,         timeinfo.tm_min,     timeinfo.tm_sec);

        return ltBuf;
    }
    else
    {
        return "00-00-00 00:00:00";
    }
}

int httpuploader_initNetwork(void)
{
    curl_global_init(CURL_GLOBAL_ALL);
    log_o(LOG_HTTPUP, " http global init done");

    return 0;
}

static size_t http_cb(void *data, size_t size, size_t nmemb, void *userp)
{
    size_t this_size = size * nmemb;
    HTTPUP_RESPONSE *mem = (HTTPUP_RESPONSE *)userp;

    log_i(LOG_HTTPUP, " data cnt %d", this_size);
    if( mem && ((mem->len + this_size) <= MAX_VER_TBL_SIZE) )
    {
        memcpy(&(mem->resp[mem->len]), data, this_size);
        mem->len += this_size;
    }

    return this_size;
}

int httpuploader_postEmptyTable(HTTPUPLOADER_USER_CB cb)
{
    CURLcode res;
    CURL *curl = curl_easy_init();
    struct curl_slist *list = NULL;
    
    static const char data[]= "{"
       "\"configVersion\":\"0\","
       "\"updateTime\":\"00-00-00 00:00:00\""
    "}";

    if(curl) {
        unsigned char verServer[256 + 1];
        unsigned int  length = 256;
        char vin[64]= {0};
        char iccid[64]= {0};
        char curTime[64]= {0};
        char tmp[64]= {0};
        
        memset(verServer, 0, sizeof(verServer));
        cfg_get_para(CFG_ITEM_FT_HTTP_POST_VERTBL_SERVER, verServer, &length);

        sprintf(vin, "%s", ft_getvin());
        snprintf(iccid, 20 + 1, "%s", ft_geticcid());

        memset(tmp, 0, sizeof(tmp));
        sprintf(tmp, "?vin=%s", vin);
        strcat((char *)verServer, tmp);
        
        memset(tmp, 0, sizeof(tmp));
        sprintf(tmp, "&iccid=%s&version=1.1", iccid);
        strcat((char *)verServer, tmp);
        
        log_o(LOG_HTTPUP, " ver post start (%u) (%s)", ++verPostCnt, verServer);

        memset(&chunk, 0, sizeof(chunk));
        
        list = curl_slist_append(list, "Content-Type: application/json");
        list = curl_slist_append(list, "Accept:");

        /* vehicle identity */
        sprintf(curTime, "DateTime:%s", getLocalTimeStr());
        log_i(LOG_HTTPUP, " datetime (%s)", curTime);

        list = curl_slist_append(list, "ProtocolVersion:1.0.0.0");
        list = curl_slist_append(list, curTime);
        
        curl_easy_setopt(curl, CURLOPT_URL, verServer);
        
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);

        curl_easy_setopt(curl, CURLOPT_USERAGENT, "intest4g/0.1");

        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8); 

        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 8); 
        
        /* size of the POST data */
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, strlen(data));

        /* pass in a pointer to the data - libcurl will not copy */
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, data);

        log_o(LOG_HTTPUP, " cfg table: %s", data);
        
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, http_cb);
        
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);

        res = curl_easy_perform(curl);
        /* Check for errors */ 
        if(res != CURLE_OK)
        {
            log_e(LOG_HTTPUP, "curl_easy_perform() failed: %s", curl_easy_strerror(res));
            curl_easy_cleanup(curl);
            curl_slist_free_all(list);
            return -1;
        }
        else
        {
            log_o(LOG_HTTPUP, " http easy perform done");
        }

        if(cb){
            (*cb)(CB_EVT_VERTBL_POST_SUCCESS, &chunk);
        }
        
        /* always cleanup */ 
        curl_easy_cleanup(curl);

        /* then cleanup the formpost chain */ 
        //curl_formfree(formpost);

        /* free slist */ 
        curl_slist_free_all(list);

        log_o(LOG_HTTPUP, " ver post end   (%u)", verPostCnt);
    }

    return 0;
}

int httpuploader_postVerTable(HTTPUPLOADER_USER_CB cb)
{
    CURLcode res;
    CURL *curl = curl_easy_init();
    struct curl_slist *list = NULL;
    char buf[256] = {0};
    
    static const char data[]= "{"
       "\"configVersion\":\"%s\","
       "\"updateTime\":\"%s\""
    "}";

    if(curl) {
        unsigned char verServer[256 + 1];
        unsigned int  length = 256;
        char vin[64]= {0};
        char iccid[64]= {0};
        char curTime[64]= {0};
        char tmp[64]= {0};
        
        memset(verServer, 0, sizeof(verServer));
        cfg_get_para(CFG_ITEM_FT_HTTP_POST_VERTBL_SERVER, verServer, &length);

        sprintf(vin, "%s", ft_getvin());
        snprintf(iccid, 20 + 1, "%s", ft_geticcid());

        memset(tmp, 0, sizeof(tmp));
        sprintf(tmp, "?vin=%s", vin);
        strcat((char *)verServer, tmp);
        
        memset(tmp, 0, sizeof(tmp));
        sprintf(tmp, "&iccid=%s&version=1.1", iccid);
        strcat((char *)verServer, tmp);
        
        log_o(LOG_HTTPUP, " ver post start (%u) (%s)", ++verPostCnt, verServer);

        memset(&chunk, 0, sizeof(chunk));
        
        list = curl_slist_append(list, "Content-Type: application/json");
        list = curl_slist_append(list, "Accept:");

        /* vehicle identity */
        sprintf(curTime, "DateTime:%s", getLocalTimeStr());
        log_o(LOG_HTTPUP, " datetime (%s)", curTime);

        list = curl_slist_append(list, "ProtocolVersion:1.0.0.0");
        list = curl_slist_append(list, curTime);
        
        curl_easy_setopt(curl, CURLOPT_URL, verServer);
        
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);

        curl_easy_setopt(curl, CURLOPT_USERAGENT, "intest4g/0.1");

        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8); 

        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 8); 

        sprintf(buf, data, httpuploader_store_getVersion(), httpuploader_store_getUpTime());
        
        /* size of the POST data */
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, strlen(buf));

        /* pass in a pointer to the data - libcurl will not copy */
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, buf);

        log_o(LOG_HTTPUP, " cfg table: %s", buf);

        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, http_cb);
        
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);

        res = curl_easy_perform(curl);
        /* Check for errors */ 
        if(res != CURLE_OK)
        {
            log_e(LOG_HTTPUP, "curl_easy_perform() failed: %s", curl_easy_strerror(res));
            curl_easy_cleanup(curl);
            curl_slist_free_all(list);
            return -1;
        }
        else
        {
            log_o(LOG_HTTPUP, " http easy perform done");
        }

        if(cb){
            (*cb)(CB_EVT_VERTBL_POST_SUCCESS, &chunk);
        }
        
        /* always cleanup */ 
        curl_easy_cleanup(curl);

        /* then cleanup the formpost chain */ 
        //curl_formfree(formpost);

        /* free slist */ 
        curl_slist_free_all(list);

        log_o(LOG_HTTPUP, " ver post end   (%u)", verPostCnt);
    }

    return 0;
}

int httpuploader_postCanData(HTTPUPLOADER_USER_CB cb)
{
    CURLcode res;
    CURL *curl = curl_easy_init();
    struct curl_slist *list = NULL;

    if(curl && dataChunkId && outgoBuf) {
        unsigned char verServer[256 + 1];
        unsigned int  length = 256;
        char vin[64]= {0};
        char iccid[64]= {0};
        char curTime[64]= {0};
        char tmp[64]= {0};
        
        memset(verServer, 0, sizeof(verServer));
        cfg_get_para(CFG_ITEM_FT_HTTP_POST_DATA_SERVER, verServer, &length);

        sprintf(vin, "%s", ft_getvin());
        snprintf(iccid, 20 + 1, "%s", ft_geticcid());

        memset(tmp, 0, sizeof(tmp));
        sprintf(tmp, "?vin=%s", vin);
        strcat((char *)verServer, tmp);
        
        memset(tmp, 0, sizeof(tmp));
        sprintf(tmp, "&iccid=%s&version=1.1", iccid);
        strcat((char *)verServer, tmp);
        
        log_o(LOG_HTTPUP, " data post start (%u) (%s)", ++dataPostCnt, verServer);

        memset(&chunk, 0, sizeof(chunk));
        
        list = curl_slist_append(list, "Content-Type: application/json");
        list = curl_slist_append(list, "Accept:");

        /* vehicle identity */
        sprintf(curTime, "DateTime:%s", getLocalTimeStr());

        list = curl_slist_append(list, "ProtocolVersion:1.0.0.0");
        list = curl_slist_append(list, curTime);
        
        curl_easy_setopt(curl, CURLOPT_URL, verServer);
        
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);

        curl_easy_setopt(curl, CURLOPT_USERAGENT, "intest4g/0.1");

        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8); 

        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 8); 
        
        /* size of the POST data */
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, strlen(outgoBuf));

        /* pass in a pointer to the data - libcurl will not copy */
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, outgoBuf);

        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, http_cb);
        
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);

        res = curl_easy_perform(curl);
        /* Check for errors */ 
        if(res != CURLE_OK)
        {
            log_e(LOG_HTTPUP, "curl_easy_perform() failed: %s", curl_easy_strerror(res));
            curl_easy_cleanup(curl);
            curl_slist_free_all(list);
            return -1;
        }
        else
        {
            log_o(LOG_HTTPUP, " data post end (%u), server resp:\n %.1024s", dataPostCnt, chunk.resp);
        }

        if(cb){
            (*cb)(CB_EVT_VERTBL_POST_SUCCESS, &chunk);
        }
        
        /* always cleanup */ 
        curl_easy_cleanup(curl);

        /* free slist */ 
        curl_slist_free_all(list);
    }
    return 0;
}


