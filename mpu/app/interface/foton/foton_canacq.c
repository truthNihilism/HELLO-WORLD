#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include "timer.h"
#include "log.h"
#include "cJSON.h"
#include "curl.h"
#include "shell_api.h"
#include "cfg_api.h"
#include "foton_canacq.h"

const unsigned int ft_canacq_def_list[FOTON_CANACQ_CANID_DEF_MAX] = {
        0x08fe6e0b , 0x08fff00b , 0x0c00000b , 0x0c040b2a , 0x0c0ba021, \
        0x0cf00300 , 0x0cf00400 , 0x0cf01350 , 0x0cf02fa0 , 0x0cfe6cee, \
        0x10f007e8 , 0x10fe6f2a , 0x18a9e817 , 0x18f0010b , 0x18f00150, \
        0x18f00503 , 0x18f0090b , 0x18f01de4 , 0x18fdc40b , 0x18fe4f0b, \
        0x18fe700b , 0x18feae17 , 0x18febf0b , 0x18feca0b , 0x18feca50, \
        0x18fecaa0 , 0x18fecade , 0x18fef100 , 0x18fef121 , 0x18ff0917 , 0x18ff0a17, \
        0x18ff0cec , 0x18ff12ef , 0x18ff13ef , 0x18ff1eef , 0x18ff1fef, \
        0x18ff20ef , 0x18ff28ef , 0x18ff37ef , 0x18ff3913 , 0x18ff940b, \
        0x18ffb150 , 0x18fffdde , 0x18fffede , 0x1cebff00 , 0x1cebff50, \
        0x1cebffde , 0x1cecff00 , 0x1cecff50 , 0x1cecffde , 0x1cfec321, \
};

FOTON_CANACQ_TYPE ft_canacq_data_hold[FOTON_CANACQ_CANID_DEF_MAX];        // can data save buffer
FOTON_CANACQ_RESPONSE ft_http_data_resp;                                  // http response data save
char ft_canacq_http_send_data[FOTON_CANACQ_SEND_DATA_MAX];           // json data upload buffer
static pthread_mutex_t ft_canacq_data_lock;

static char ft_canacq_http_send_flag = 0;   // 1:data pack can report ;   0: not need to report

#define FT_CANACQ_DATA_LOCK()          pthread_mutex_lock(&ft_canacq_data_lock)
#define FT_CANACQ_DATA_UNLOCK()        pthread_mutex_unlock(&ft_canacq_data_lock)

extern char * ft_getvin();
extern char * ft_geticcid();
extern uint32_t ft_getRegState(void);

static int Canid_To_String(uint32_t canid, char *datastring)
{
    sprintf(datastring, "%X", canid);
    return 0;
}

static int Candata_To_String(const char *can_data, uint8_t datalen, char *datastring)
{
    uint8_t temp, i;
    for(i = 0; i < datalen; i++)
    {
        temp = can_data[i];
        sprintf(datastring + 2*i, "%02X", temp);
    }
    // datastring[2*datalen] = '\0';
    return 0;
}

static int ft_canacq_binary_Search( const unsigned int arr[] , int left , int right ,unsigned int target)
{
    while( left <= right)
    {
        int mid = left+(right -left)/2;
        if( arr[mid] == target )
        {
            return mid;
        }

        if( arr[mid] > target )
        {
            right = mid -1;
        }
        else
        {
            left = mid +1 ;
        }
    }
    return -1;
}

unsigned char ft_canacq_get_func_switch()
{
    unsigned char value = 0;
    unsigned int length = 1;
    
    cfg_get_para(CFG_ITEM_FT_CANACQ_FUNC_SWITCH, &value, &length);
    return (ft_getRegState() && value);
}

void ft_canacq_set_func_switch(unsigned char value)
{
    unsigned int length = 1;
    cfg_set_para(CFG_ITEM_FT_CANACQ_FUNC_SWITCH, &value, length);
}

int ft_canacq_data_record( unsigned int canid , unsigned char* data , int data_len )//refresh can data
{
    if( !ft_canacq_get_func_switch() )
    {
        return 0;
    }

    if( data == NULL || data_len > 8 )
    {
        log_e( LOG_FOTON , "input data is NULL , data_len %d" , data_len);
        return -1;
    }

    int arr_index = 0;
    arr_index = ft_canacq_binary_Search( ft_canacq_def_list , 0 , FOTON_CANACQ_CANID_DEF_MAX-1 , canid );
    if( arr_index < 0)
    {
        //log_o( LOG_FOTON , "not found 0x%08x",canid);
        return -1;
    }
    else
    {
        //log_o( LOG_FOTON , "save index %d  canid 0x%08x" , arr_index , canid );
        FT_CANACQ_DATA_LOCK();
        memcpy(ft_canacq_data_hold[arr_index].CanData , data , data_len );
        ft_canacq_data_hold[arr_index].save_time = tm_get_time();
        FT_CANACQ_DATA_UNLOCK();
    }
    return 0;
}

static char * getLocalTimeStr(void)
{
    static char ltBuf[32] = {0};
    time_t rawtime;
    struct tm timeinfo;

    time (&rawtime);
    localtime_r(&rawtime,&timeinfo);
    //printf (" Current local time and date: %s", asctime(&timeinfo));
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

static size_t ft_canacq_http_cb(void *data, size_t size, size_t nmemb, void *userp)
{
    size_t this_size = size * nmemb;
    FOTON_CANACQ_RESPONSE *mem = (FOTON_CANACQ_RESPONSE *)userp;

    log_o(LOG_FOTON, "canacq http data cnt %d", this_size);
    if( mem && ((mem->len + this_size) <= FOTON_CANACQ_RESP_DATA_MAX) )
    {
        memcpy(&(mem->resp[mem->len]), data, this_size);
        mem->len += this_size;
    }
    return this_size;
}

int ft_canacq_postCanData(  )//数据上报
{
    if( ft_canacq_http_send_flag && ( ft_get_logint_st() == 1 ) )
    {
        ft_canacq_http_send_flag = 0;;
    }
    else
    {
        return 0;
    }

    CURLcode res;
    CURL *curl = curl_easy_init();
    struct curl_slist *list = NULL;

    char verServer[256 + 1];
    unsigned int  length = 256;

    memset(verServer, 0, sizeof(verServer));
    cfg_get_para(CFG_ITEM_FT_CANACQ_HTTP_SERVER, verServer, &length);//server url

    if( strlen(verServer) == 0)
    {
        memcpy(verServer, FT_HTTP_CANACQ_DATA_SRV_DEFAULT, strlen(FT_HTTP_CANACQ_DATA_SRV_DEFAULT));
        cfg_set_by_id(CFG_ITEM_FT_CANACQ_HTTP_SERVER, verServer, 256, 0);
    }

    if( curl )
    {
        char vin[64]= {0};
        char iccid[64]= {0};
        char curTime[64]= {0};
        char tmp[64]= {0};

        sprintf(vin, "%s", ft_getvin());
        snprintf(iccid, 20 + 1, "%s", ft_geticcid());

        memset(tmp, 0, sizeof(tmp));
        sprintf(tmp, "?vin=%s", vin);
        strcat((char *)verServer, tmp);
        
        memset(tmp, 0, sizeof(tmp));
        sprintf(tmp, "&iccid=%s&version=1.1", iccid);
        strcat((char *)verServer, tmp);

        log_o(LOG_FOTON, " data post start (%s)", verServer);

        memset(&ft_http_data_resp, 0, sizeof(ft_http_data_resp));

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
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, strlen(ft_canacq_http_send_data));
        /* pass in a pointer to the data - libcurl will not copy */
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, ft_canacq_http_send_data);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, ft_canacq_http_cb);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&ft_http_data_resp);

        printf(" %s \r\n" , ft_canacq_http_send_data);
        res = curl_easy_perform(curl);
        /* Check for errors */ 
        if(res != CURLE_OK)
        {
            log_e(LOG_FOTON, "curl_easy_perform() failed: %s", curl_easy_strerror(res));
            log_o(LOG_FOTON, " data post end , server resp:\n %.1024s", ft_http_data_resp.resp);
            curl_easy_cleanup(curl);
            curl_slist_free_all(list);
            return -1;
        }
        else
        {
            log_o(LOG_FOTON, " data post end , server resp:\n %.1024s", ft_http_data_resp.resp);
        }
        /* always cleanup */ 

        curl_easy_cleanup(curl);
        /* free slist */ 
        curl_slist_free_all(list);
    }
    else
    {
        log_e( LOG_FOTON ,"canacq curl_easy_init fail");
    }
    return 0;
}

int ft_canacq_data_pack_json()
{

    if( !ft_canacq_get_func_switch() )
    {
        return 0;
    }

    cJSON *root,*item_array,*msg;
    char canidstr[10], candatastr[20];
    unsigned char can_save_data[8];
    char time[20] = "";
    char version[10]= "";
    int i =0;
    unsigned long long save_time = 0;

    root = cJSON_CreateObject();
    if( root == NULL )
    {
        log_e( LOG_FOTON , "can acq root create fail");
        return -1;
    }

    item_array = cJSON_CreateArray();
    if( item_array == NULL )
    {
        log_e( LOG_FOTON , "can acq item_array create fail");
        cJSON_Delete(root);
        return -1;
    }

    sprintf(time, "%s", getLocalTimeStr());
    cJSON_AddStringToObject(root, "collectTime", (const char*)time);
    cJSON_AddStringToObject(root, "configVersion", (const char*)version );

    for( i = 0 ; i < FOTON_CANACQ_CANID_DEF_MAX ; i++ )
    {
        FT_CANACQ_DATA_LOCK();
        save_time = tm_get_time() - ft_canacq_data_hold[i].save_time;
        if( save_time > FOTON_CANACQ_CAN_SIG_TIMEOUT_MAX )
        {
            FT_CANACQ_DATA_UNLOCK();
            continue;
        }
        memcpy(can_save_data , ft_canacq_data_hold[i].CanData , 8 );
        FT_CANACQ_DATA_UNLOCK();

        msg = cJSON_CreateObject();
        if( msg == NULL)
        {
            log_e( LOG_FOTON , "can acq msg create fail 0x%08x", ft_canacq_def_list[i] );
            continue;
        }

        Canid_To_String( ft_canacq_def_list[i] , canidstr);
        Candata_To_String((const char*)can_save_data, 8, candatastr);

        cJSON_AddNumberToObject(msg, "timeOffset", save_time );
        cJSON_AddStringToObject(msg, "canId", canidstr);
        cJSON_AddStringToObject(msg, "value", candatastr);
        cJSON_AddItemToArray(item_array, msg);

    }

    cJSON_AddItemToObject(root, "items", item_array);
    char* json_data = cJSON_Print(root);

    memset( ft_canacq_http_send_data , 0 , FOTON_CANACQ_SEND_DATA_MAX);
    strcpy( ft_canacq_http_send_data , json_data);
    log_o( LOG_FOTON , "create canacq json len : %d  create time %s" , strlen(ft_canacq_http_send_data) ,time);
    cJSON_Delete(root);
    free(json_data);

    ft_canacq_http_send_flag = 1;

    return 0;
}

static int ft_canacq_shell_set_data_server(int argc, const const char **argv)
{
    unsigned char url[256 + 1];
    
    if (argc != 1)
    {
        shellprintf(" usage: canacqsev <url>\r\n");
        return -1;
    }

    if (strlen(argv[0]) < 8)
    {
        shellprintf(" error: url too short\r\n");
        return -1;
    }

    memset(url, 0, sizeof(url));
    memcpy(url, argv[0], strlen(argv[0]));
    cfg_set_by_id(CFG_ITEM_FT_CANACQ_HTTP_SERVER, url, 256, 0);

    return 0;
}

static int ft_canacq_shell_switch(int argc, const const char **argv)
{
    if (argc != 1)
    {
        shellprintf(" usage: canacqset 0/1\r\n");
        return -1;
    }

    int value = atoi(argv[0]);
    shellprintf(" canacq set switch %d\r\n",value);
    ft_canacq_set_func_switch( ( value?1:0 ));
    return 0;
}


int ft_canacq_add_init()
{
    int ret = 0;
    memset( ft_canacq_data_hold , 0 , FOTON_CANACQ_CANID_DEF_MAX * sizeof(FOTON_CANACQ_TYPE) );
    ret |= pthread_mutex_init(&ft_canacq_data_lock, NULL);
    ret |= shell_cmd_register("canacqhttpset", ft_canacq_shell_set_data_server, "");
    ret |= shell_cmd_register("canacqset", ft_canacq_shell_switch, "set canacq function enable");

    return ret;
}
