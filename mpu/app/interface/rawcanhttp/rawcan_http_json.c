#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include <pthread.h>
#include <string.h>
#include "rawcan_http_api.h"
#include "log.h"
#include "cJSON.h"
#include "timer.h"
#include "can_api.h"

/**************************************************************************
 function:     Uptime_To_String
 description:  parse can message data in json file
 input:        pjson               Pointer to a cjson structure
 output:       canchannelinfo      Pointer to a can message info structure
 return:       0                   success
               others              failed
 **************************************************************************/
static int Uptime_To_String(uint32_t uptime, char *timestring)
{
    RTCTIME localtime;
    uint8_t temp;

    can_get_time(uptime, &localtime);

    /* year */
    // log_o(LOG_RAWCANHTTP, "time year:%d", localtime.year);
    temp = (uint8_t)(localtime.year % 100);
    sprintf(timestring, "%02d", temp);

    /* month */
    // log_o(LOG_RAWCANHTTP, "time month:%d", localtime.mon);
    temp = localtime.mon;
    sprintf(timestring+2, "-%02d", temp);

    /* month day */
    // log_o(LOG_RAWCANHTTP, "time month day:%d", localtime.mday);
    temp = localtime.mday;
    sprintf(timestring+5, "-%02d", temp);

    /* hour */
    // log_o(LOG_RAWCANHTTP, "time hour:%d", localtime.hour);
    temp = localtime.hour;
    sprintf(timestring+8, " %02d", temp);

    /* minitue */
    // log_o(LOG_RAWCANHTTP, "time min:%d", localtime.min);
    temp = localtime.min;
    sprintf(timestring+11, ":%02d", temp);

    /* second */
    // log_o(LOG_RAWCANHTTP, "time seconds:%d", localtime.sec);
    temp = localtime.sec;
    sprintf(timestring+14, ":%02d", temp);

    // timestring[12] = '\0';

    return 0;
}

/**************************************************************************
 function:     Can_Data_To_String
 description:  parse can message data in json file
 input:        pjson               Pointer to a cjson structure
 output:       canchannelinfo      Pointer to a can message info structure
 return:       0                   success
               others              failed
 **************************************************************************/
static int Can_Data_To_String(const char *can_data, uint8_t datalen, char *datastring)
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

/**************************************************************************
 function:     Can_ID_To_String
 description:  parse can message data in json file
 input:        pjson               Pointer to a cjson structure
 output:       canchannelinfo      Pointer to a can message info structure
 return:       0                   success
               others              failed
 **************************************************************************/
static int Can_ID_To_String(uint32_t canid, char *datastring)
{
    sprintf(datastring, "%X", canid);

    return 0;
}


/*--------------------------------config table json parse start--------------------------------*/
/**************************************************************************
 function:     parse_config_table_can_msg_json
 description:  parse can message data in json file
 input:        pjson               Pointer to a cjson structure
 output:       canchannelinfo      Pointer to a can message info structure
 return:       0                   success
               others              failed
 **************************************************************************/
static int parse_config_table_can_msg_json(cJSON *pjson, ConfigTbl_Json_Canmsg_Structure *can_msg)
{
    cJSON *pcanmsg, *psub;
    int value = 0;
    
    pcanmsg = pjson;
    /* Parse can message canid */
    psub = cJSON_GetObjectItem(pcanmsg, "canId");
    if(psub != NULL)
    {
        // log_o(LOG_RAWCANHTTP, "canid:%s", psub->valuestring);
        sscanf(psub->valuestring + 2, "%08X", &(can_msg->canid));
        // log_o(LOG_RAWCANHTTP, "CANID:0X%08X", can_msg->canid);
    }
    else
    {
        log_e(LOG_RAWCANHTTP, "canId parse error!");
        return -1;
    }

    /* Parse can message cycle upload period */
    psub = cJSON_GetObjectItem(pcanmsg, "collectCycle");
    if(psub != NULL)
    {
        if(sscanf(psub->valuestring, "%d", &value)){
            can_msg->upload_period = value/10;
            //log_o(LOG_RAWCANHTTP, "CAN msg (%x) sample period:%d(ms) success", can_msg->canid, can_msg->upload_period*10);
        }else{
            can_msg->upload_period = 10000/10;
            //log_o(LOG_RAWCANHTTP, "CAN msg (%x) sample period:%d(ms) default", can_msg->canid, can_msg->upload_period*10);
        }
    }
    else
    {
        log_e(LOG_RAWCANHTTP, "CAN message period (collectCycle) parse error!");
        return -1;
    }

    return 0;
}

/**************************************************************************
 function:     parse_config_table_can_item_json
 description:  parse can channel data in json file
 input:        pjson               Pointer to a cjson structure
 output:       canchannelinfo      Pointer to a can channel info structure
 return:       0                   success
               others              failed
 **************************************************************************/
static int parse_config_table_can_item_json(cJSON *pjson, ConfigTbl_Json_Canchannel_Structure *canchannelinfo)
{
    cJSON *pcanchannel, *psub, *pssub;
    uint16_t i;
    int canport;

    pcanchannel = pjson;

    /* Parse CAN channel */
    psub = cJSON_GetObjectItem(pcanchannel, "tunnelId");
    if(psub != NULL)
    {
        sscanf(psub->valuestring, "%d", &canport);
        canchannelinfo->canport = (uint8_t)canport;
        // canchannelinfo->canport = psub->valueint;
        log_o(LOG_RAWCANHTTP, "CAN channel(tunnelId):%d!", canchannelinfo->canport);
    }
    else
    {
        log_e(LOG_RAWCANHTTP, "CAN channel data file error!");
        return -1;
    }

    /* Parse CAN message array data */
    psub = cJSON_GetObjectItem(pcanchannel, "canItems");
    if(psub != NULL)
    {
        canchannelinfo->can_item_counter = cJSON_GetArraySize(psub);
        log_o(LOG_RAWCANHTTP, "Total configed canid:%d", canchannelinfo->can_item_counter);
        if(canchannelinfo->can_item_counter <= 0)
        {
            log_e(LOG_RAWCANHTTP, "No CAN channel data!");
            return -1;
        }

        for(i = 0; i < canchannelinfo->can_item_counter; i++)
        {
            /* Parse CAN message data */
            pssub = cJSON_GetArrayItem(psub, i);
            if(pssub != NULL)
            {
                if(parse_config_table_can_msg_json(pssub, &(canchannelinfo->can_item[i])) == -1)
                {
                    log_e(LOG_RAWCANHTTP, "CAN message %d parse error!", i);
                    return -1;
                }
            }
            else
            {
                log_e(LOG_RAWCANHTTP, "config table can message file error!");
                return -1;
            }
        }
    }
    else
    {
        log_e(LOG_RAWCANHTTP, "CAN message data error!");
        return -1;
    }

    return 0;
}

/******************************************************************
 function:     parse_config_table_json
 description:  parse config table in json file entry
 input:        databuf        input json file data buffer
 output:       conftbl        Pointer to the config table structure
 return:       0              success
               others         failed
 *******************************************************************/
static int parse_config_table_json(cJSON *pjson, ConfigTbl_Json_Structure *conftbl)
{
    uint8_t    i;
    cJSON      *root, *subroot, *ssubroot, *pSub, *ppSub;

    // root = cJSON_Parse(databuf);
    root = pjson;
    if(root != NULL)
    {
        log_o(LOG_RAWCANHTTP, "config table arraysize(%d)", cJSON_GetArraySize(root));
        pSub = cJSON_GetArrayItem(root, 0);
        if(pSub)
            log_o(LOG_RAWCANHTTP, "config table array 0(%s)", pSub->string);
        pSub = cJSON_GetArrayItem(root, 1);
        if(pSub)
            log_o(LOG_RAWCANHTTP, "config table array 1(%s)", pSub->string);
        pSub = cJSON_GetArrayItem(root, 2);
        if(pSub)
            log_o(LOG_RAWCANHTTP, "config table array 2(%s)", pSub->string);
        
        /* Parse config table version */
        subroot = cJSON_GetObjectItem(root, "configVersion");
        if(subroot != NULL)
        {
            strncpy(conftbl->tableversion, subroot->valuestring, CAN_CFG_TBL_VER_NAME_MAX);
            log_o(LOG_RAWCANHTTP, "config table configVersion:%s", conftbl->tableversion);
        }
        else
        {
            log_e(LOG_RAWCANHTTP, "config table configVersion error!");
            return -1;
        }

        /* Parse config table update time */
        subroot = cJSON_GetObjectItem(root, "updateTime");
        if(subroot != NULL)
        {
            strncpy(conftbl->updatetime, subroot->valuestring, CAN_CFG_TBL_TIME_MAX);
            log_o(LOG_RAWCANHTTP, "config table updateTime:%s", conftbl->updatetime);
        }
        else
        {
            log_e(LOG_RAWCANHTTP, "config table updateTime error!");
            return -1;
        }

        pSub = cJSON_GetObjectItem(root, "cycles");
        if(pSub == NULL)
        {
            log_e(LOG_RAWCANHTTP, "config table 'cycles' section doesn't exist!");
            return -1;
        }

        ppSub = cJSON_GetArrayItem(pSub, 0);
        if(ppSub == NULL)
        {
            log_e(LOG_RAWCANHTTP, "config table 'cycles' section has no array content!");
            return -1;
        }
        
        /* Parse config table report period */
        pSub = cJSON_GetObjectItem(ppSub, "reportCycle");
        if(pSub != NULL)
        {
            uint32_t reportcycle = 0;
            sscanf(pSub->valuestring, "%u", &reportcycle);
            if(reportcycle < 5000){
                log_o(LOG_RAWCANHTTP, " reportCycle is forced to 5000ms as it has minimal restriction.");
                reportcycle = 5000;
            }
            
            conftbl->upload_period = reportcycle/10;
            log_o(LOG_RAWCANHTTP, "config table reportCycle:%d(ms)", conftbl->upload_period*10);
        }
        else
        {
            log_e(LOG_RAWCANHTTP, "config table reportCycle error!");
            return -1;
        }
            
        /* Parse config table can channel data */
        subroot = cJSON_GetObjectItem(ppSub, "items");
        if(subroot != NULL)
        {            
            conftbl->can_channel_counter = cJSON_GetArraySize(subroot);
            if(conftbl->can_channel_counter <= 0)
            {
                log_e(LOG_RAWCANHTTP, "config table has no can data!");
                return -1;
            }

            for(i = 0; i < conftbl->can_channel_counter; i++)
            {
                /* Parse config table can message data */
                ssubroot = cJSON_GetArrayItem(subroot, i);
                if(ssubroot != NULL)
                {
                    if(parse_config_table_can_item_json(ssubroot, &(conftbl->can_channel[i])) == -1)
                    {
                        log_e(LOG_RAWCANHTTP, "config table parse can channel data error!");
                        return -1;
                    }
                }
                else
                {
                    log_e(LOG_RAWCANHTTP, "config table can channel data error!");
                    return -1;
                }
            }
        }
        else
        {
            log_e(LOG_RAWCANHTTP, "config table reportingcycle error!");
            return -1;
        }
    }
    else
    {
        log_e(LOG_RAWCANHTTP, "config table file error!");
        return -1;
    }

    // if(root)
    //     cJSON_Delete(root);

    return 0;
}
/*---------------------------------config table json parse end---------------------------------*/



/*--------------------------------response json parse start--------------------------------*/
/******************************************************************
 function:     parse_response_json
 description:  parse platform response in json file entry
 input:        databuf        input json file data buffer
 output:       conftbl        Pointer to the response structure
 return:       0              success
               others         failed
 ******************************************************************/
int parse_response_json(const char *databuf, Response_Json_Structure *response)
{
    cJSON      *root, *subroot;

    root = cJSON_Parse(databuf);
    if( root != NULL)
    {
        /* Parse response result */
        subroot = cJSON_GetObjectItem(root, "result");
        if(subroot != NULL)
        {
            response->result = subroot->valueint;
            log_o(LOG_RAWCANHTTP, "get platform response:%d", response->result);
        }
        else
        {
            log_e(LOG_RAWCANHTTP, "Response result error!");
            cJSON_Delete(root);
            return -1;
        }
    }
    else
    {
        log_e(LOG_RAWCANHTTP, "Response parse fail!");
        return -1;
    }

    if(root)
        cJSON_Delete(root);
    
    return 0;
}

/**********************************************************************************
 function:     parse_response_with_cfgtbl_json
 description:  parse platform response and config table in json file entry
 input:        databuf        input json file data buffer
 output:       reswithcfg     Pointer to the response with config table structure
 return:       0              success
               others         failed
 *********************************************************************************/
int parse_response_with_cfgtbl_json(const char *databuf, Response_With_Cfgtbl_Json_Structure *reswithcfg)
{
    cJSON      *root, *subroot;

    root = cJSON_Parse( databuf );
    if( root != NULL)
    {
        /* Parse response result */
        subroot = cJSON_GetObjectItem(root, "result");
        if(subroot != NULL)
        {
            reswithcfg->result = subroot->valueint;
            log_o(LOG_RAWCANHTTP, "get platform response:%d", reswithcfg->result);
        }
        else
        {
            log_e(LOG_RAWCANHTTP, "Response result error!");
            if(root)
                cJSON_Delete(root);
            return -1;
        }

        /* Parse config table */
        subroot = cJSON_GetObjectItem(root, "table");
        if(subroot != NULL)
        {
            if(parse_config_table_json(subroot, &(reswithcfg->cfgtbl)) == -1)
            {
                log_e(LOG_RAWCANHTTP, "Response config table parse fail!");
                if(root)
                    cJSON_Delete(root);
                return -1;
            }
        }
        else
        {
            log_e(LOG_RAWCANHTTP, "Response config table error!");
            if(root)
                cJSON_Delete(root);
            return -1;
        }
    }
    else
    {
        log_e(LOG_RAWCANHTTP, "Response parse fail!");
        return -1;
    }

    if(root)
        cJSON_Delete(root);
    
    return 0;
}
/*---------------------------------response json parse end---------------------------------*/



/*---------------------------------report data json start---------------------------------*/
/**********************************************************************************
 function:     Version_Info_Pack
 description:  pack current version and updatetime infomation to json buffer
 input:        version        version information string
               updatetime     config table update time string
 output:       databuf        pack information into json buffer
 return:       0              success
               others         failed
 *********************************************************************************/
int Version_Info_Pack(char *databuf, const char *version, const char *updatetime)
{
    cJSON *root = NULL;
    char *payload = NULL;
    
    root = cJSON_CreateObject();

    if(root == NULL)
    {
        log_e(LOG_RAWCANHTTP, "version report json create fail!");
        return -1;
    }

    cJSON_AddStringToObject(root, "tableversion", version);
    cJSON_AddStringToObject(root, "updatetime", updatetime);

    payload = cJSON_Print(root);
    if(payload == NULL)
    {
        log_e(LOG_RAWCANHTTP, "version report buffer create fail!");
        cJSON_Delete(root);
        return -1;
    }

    strcpy(databuf, payload);

    cJSON_Delete(root);
    free(payload);

    return 0;
}

/**********************************************************************************
 function:     Raw_CANmsg_Data_Json_Init
 description:  create Json object for report data
 input:        none 
 output:       root           pointer to json root object
               item_array     pointer to json array object
 return:       0              success
               others         failed
 *********************************************************************************/
static int Raw_CANmsg_Data_Json_Init(cJSON **root, cJSON **item_array)
{
    *root = cJSON_CreateObject();

    if(*root == NULL)
    {
        log_e(LOG_RAWCANHTTP, "version report json create fail!");
        return -1;
    }

    *item_array = cJSON_CreateArray();
    if(*item_array == NULL)
    {
        log_e(LOG_RAWCANHTTP, "version report json array create fail!");
        cJSON_Delete(*root);
        return -1;
    }

    return 0;
}

/**********************************************************************************
 function:     Raw_CANmsg_Data_Add_Acquisitiondatetime
 description:  add acquisitiondatetime to json object
 input:        root           report json file object
               time           acquisition date time
 output:       none
 return:       0              success
               others         failed
 *********************************************************************************/
static int Raw_CANmsg_Data_Add_Acquisitiondatetime(cJSON *root, const char *time)
{
    if(root == NULL)
    {
        log_e(LOG_RAWCANHTTP, "input json pointer error!");
        return -1;
    }

    if(time == NULL)
    {
        log_e(LOG_RAWCANHTTP, "input time error");
        return -1;
    }

    cJSON_AddStringToObject(root, "collectTime", time);

    return 0;
}

/**********************************************************************************
 function:     Raw_CANmsg_Data_Add_Tableversion
 description:  add config table version to json object
 input:        root           report json file object
               version        config table version
 output:       none
 return:       0              success
               others         failed
 *********************************************************************************/
static int Raw_CANmsg_Data_Add_Tableversion(cJSON *root, const char *version)
{
    if(root == NULL)
    {
        log_e(LOG_RAWCANHTTP, "input json pointer error!");
        return -1;
    }

    if(version == NULL)
    {
        log_e(LOG_RAWCANHTTP, "input time error");
        return -1;
    }

    cJSON_AddStringToObject(root, "configVersion", version);

    return 0;
}

/**********************************************************************************
 function:     Raw_CANmsg_Data_Add_Updatetime
 description:  add config table update time to json object
 input:        root           report json file object
               updatetime     config table update time
 output:       none
 return:       0              success
               others         failed
 *********************************************************************************/
__attribute__((unused)) static int Raw_CANmsg_Data_Add_Updatetime(cJSON *root, const char *updatetime)
{
    if(root == NULL)
    {
        log_e(LOG_RAWCANHTTP, "input json pointer error!");
        return -1;
    }

    if(updatetime == NULL)
    {
        log_e(LOG_RAWCANHTTP, "input time error");
        return -1;
    }

    cJSON_AddStringToObject(root, "updateTime", updatetime);

    return 0;
}

/**********************************************************************************
 function:     Raw_CANmsg_Pack_Header_Init
 description:  add config table update time to json object
 input:        root           report json file object
               updatetime     config table update time
 output:       none
 return:       0              success
               others         failed
 *********************************************************************************/
int Raw_CANmsg_Pack_Header_Init(Pack_Info_Structure *pack_info, uint32_t basetime)
{
    char tempbuf[64];

    // pthread_mutex_lock(&pack_info->flag_mutex);
    // pack_info->json_root_init_flag = 0;
    // pthread_mutex_unlock(&pack_info->flag_mutex);
    // log_o(LOG_RAWCANHTTP, "CAN package json init header.");

    if(Raw_CANmsg_Data_Json_Init(&(pack_info->root), &(pack_info->item_array)) == -1)
    {
        log_e(LOG_RAWCANHTTP, "Make report package header init json pointer error!");
        return -1;
    }

    Uptime_To_String(pack_info->pack_base_time, tempbuf);
    // log_o(LOG_RAWCANHTTP, "acq time:%d, %s",pack_info->pack_base_time,  tempbuf);
    // log_o(LOG_RAWCANHTTP, "uptime:%d, string:%s", pack_info->pack_base_time, tempbuf);
    if(Raw_CANmsg_Data_Add_Acquisitiondatetime(pack_info->root, tempbuf) == -1)
    {
        log_e(LOG_RAWCANHTTP, "Make report package header add acq time error!");
        cJSON_Delete(pack_info->root);
        return -1;
    }

    if(Raw_CANmsg_Data_Add_Tableversion(pack_info->root, pack_info->cfg_tbl_version) == -1)
    {
        log_e(LOG_RAWCANHTTP, "Make report package header add table version error!");
        cJSON_Delete(pack_info->root);
        return -1;
    }

#if 0
    if(Raw_CANmsg_Data_Add_Updatetime(pack_info->root, pack_info->cfg_tbl_update_time) == -1)
    {
        log_e(LOG_RAWCANHTTP, "Make report package header add config table updatetime error!");
        cJSON_Delete(pack_info->root);
        return -1;
    }
#endif

    // pack_info->pack_base_time = basetime;
    // log_o(LOG_RAWCANHTTP, "Pack basetime:%d", pack_info->pack_base_time);

    pthread_mutex_lock(&pack_info->flag_mutex);
    pack_info->json_root_init_flag = 1;
    pthread_mutex_unlock(&pack_info->flag_mutex);

    return 0;
}

/*********************************************************************************
 function:     Raw_CANmsg_Data_Add_Canmsg
 description:  add can message to json array object
 input:        item_array     report json file array object
               timeoffset     can message time offset from acquisition time
               canid          can message CANID
               candata        can message data
 output:       none
 return:       0              success
               others         failed
 *********************************************************************************/
int Raw_CANmsg_Data_Add_Canmsg(Pack_Info_Structure *pack_info, uint32_t timeoffset, uint32_t canid, const char *candata)
{
    cJSON *msg;
    char canidstr[10], candatastr[20];

    // log_o(LOG_RAWCANHTTP, "add can msg to json canid:0X%08X, timeoffset:%d", canid, timeoffset);

    if(pack_info->item_array == NULL)
    {
        log_e(LOG_RAWCANHTTP, "input json item array error!");
        return -1;
    }

    msg = cJSON_CreateObject();
    if(msg == NULL)
    {
        log_e(LOG_RAWCANHTTP, "create can message obj error!");
        return -1;
    }

    canid = canid & 0x7FFFFFFF;
    Can_ID_To_String(canid, canidstr);
    Can_Data_To_String(candata, 8, candatastr);

    cJSON_AddNumberToObject(msg, "timeOffset", timeoffset);
    cJSON_AddStringToObject(msg, "canId", canidstr);
    cJSON_AddStringToObject(msg, "value", candatastr);

    cJSON_AddItemToArray(pack_info->item_array, msg);

    return 0;
}

/**********************************************************************************
 function:     Raw_CANmsg_Data_Pack
 description:  pack report json object to data buffer
 input:        root           report json file object
               item_array     report json file array object
 output:       databuf        buffer contain serialize json data
 return:       0              success
               others         failed
 *********************************************************************************/
int Raw_CANmsg_Data_Pack(Pack_Info_Structure *pack_info, char *databuf)
{
    char *payload = NULL;

    if(pack_info->root == NULL)
    {
        log_e(LOG_RAWCANHTTP, "input json root error!");
        return -1;
    }

    if(pack_info->item_array == NULL)
    {
        log_e(LOG_RAWCANHTTP, "input json item array error!");
        return -1;
    }

    if(databuf == NULL)
    {
        log_e(LOG_RAWCANHTTP, "output buffer is null!");
        return -1;
    }

    cJSON_AddItemToObject(pack_info->root, "items", pack_info->item_array);
    payload = cJSON_Print(pack_info->root);
    if(payload == NULL)
    {
        log_e(LOG_RAWCANHTTP, "version report buffer create fail!");
        return -1;
    }

    log_o(LOG_RAWCANHTTP, "packed len:%d data:\n%.512s", strlen(payload), payload);

    strcpy(databuf, payload);

    // log_o(LOG_RAWCANHTTP, "pack json datalen:%d\ndata:%s", strlen(databuf), databuf);

    pthread_mutex_lock(&pack_info->flag_mutex);
    pack_info->json_root_init_flag = 0;
    pthread_mutex_unlock(&pack_info->flag_mutex);

    cJSON_Delete(pack_info->root);
    free(payload);

    return 0;
}

/**********************************************************************************
 function:     Raw_CANmsg_Data_Pack_destroy
 description:  delete json root object
 input:        root           pointer to json root object
 output:       none
 return:       0              success
               others         failed
 *********************************************************************************/
int Raw_CANmsg_Data_Pack_destroy(Pack_Info_Structure *pack_info)
{
    if(pack_info == NULL)
    {
        log_e(LOG_RAWCANHTTP, "input information pointer is null!");
        return -1;
    }

    if(pack_info->root == NULL)
    {
        log_e(LOG_RAWCANHTTP, "input cjson pointer is null!");

        pthread_mutex_lock(&pack_info->flag_mutex);
        pack_info->json_root_init_flag = 0;
        pthread_mutex_unlock(&pack_info->flag_mutex);

        return -1;
    }

    // cJSON_Delete(pack_info->root);

    pthread_mutex_lock(&pack_info->flag_mutex);
    pack_info->json_root_init_flag = 0;
    pthread_mutex_unlock(&pack_info->flag_mutex);

    return 0;
}
/*----------------------------------report data json end----------------------------------*/

