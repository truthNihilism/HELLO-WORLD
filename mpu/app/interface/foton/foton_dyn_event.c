/* foton_dyn_event.c 
 * (0) tbox check config table exist 			(上电检测是否有配置文件)
 * (1) tbox goto error state if ack error       (tbox解析tsp的ACK异常)
 * (2) tbox no config table						(无配置表，不处理事件解析)
 * (3) tbox have config table, up dynamic event by old file	(有配置且按配置表采集上报数据)
 * (4) tbox upload version to tsp				(上报版本号,若无测上传版本号为0)
 * (5) tsp down new json file if version is old (如不匹配下发新的配置表,result 0:有新配置表,1:未关联,则删除配置表,2:表一致)
 * (6) tbox save table to tmp file 				(保存到临时文件)
 * (7) tbox up new json file version			(上报保存的临时文件新版本号)
 * (8) tsp ack new json file version OK  		(平台应答新版本号)
 * (9) tbox update current table and backup		(更新旧配置表及备份区(tmp->old tmp->back)及参数 )
 * (10) current is newest table,dynamic event check. (已经同步到新配置表，按新配置表采集上报数据,若无配置表则停止)
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>	
#include <pthread.h>
#include <sys/time.h>
#include <limits.h>   
#include <dirent.h>
#include <sys/stat.h> 
#include "log_038.h"
#include "init_038.h"
#include "cfg_api.h"
#include "udef_cfg_api.h"
#include "dev_api.h"
#include "foton_dyn_event.h"
#include "foton_spe_event.h"
#include "can_api.h"
#include "cJSON.h" 
#include "curl.h"
#include "at.h"
#include "file_038.h"

#if FOTON_DYNAMIC_EVENT
 
extern bool file_exists(const char *path);
extern void file_delete(const char *path);
extern int dir_make_path(const char *path, mode_t mode, bool is_file);
extern char * ft_getvin();
extern char * ft_getLocalTimeStr(void);
extern unsigned short ft_spe_disp_freq;
#define DYN_TRACE    (ft_spe_disp_freq == 5)    //5s

int ft_dyn_loadVerTable(unsigned int vary);

#define SPE_DYN_SRV          "http://gate.itink.com.cn:8280/v1/gate/configSpecialAlarmVersion"   //FT_SPE_DYN_SRV
#define SPE_DYN_TEST_SRV     "http://49.4.86.35:8282/v1/gate/configSpecialAlarmVersion"

#define FT_DYN_NO_CFG_VER_LEN        2      //VER
#define FT_DYN_NO_CFG_TIME_LEN      18      //TIME

const char ft_dyn_no_cfg_ver_tag[FT_DYN_NO_CFG_VER_LEN] = {"0"};  //version
const char ft_dyn_no_cfg_time_tag[FT_DYN_NO_CFG_TIME_LEN] = {"00-00-00 00:00:00"};  //YY-MM-DD hh:mm:ss

#define ft_dyn_cfg_valid(cfg)       ((cfg[0]!='0')&&(cfg[0]!=0))
const char ft_dyn_no_ver_format[] = "{\"configSpecialAlarmVersion\":\"0\",\"updateTime\":\"00-00-00 00:00:00\"}";
const char ft_dyn_ver_format[] =  "{\"configSpecialAlarmVersion\":\"%s\", \"updateTime\":\"%s\"}";


FT_DYN_VER_INFO ft_dynver;
Resp_dynCfg_Struct resp_dynCfg_Table;   //load file
Resp_dynCfg_Struct resp_dynCfg_tmpTable;//get file
static char dyn_down_configSpecialAlarmVersion[DYN_VER_SIZE];   //特定报警配置表版本号 [String]  
static char dyn_down_updateTime[DYN_TIME_SIZE];                 //更新时间 [String]

static char g_cfgTbl[MAX_DYN_TBL_SIZE];
static uint64_t ft_dyn_cur_tickms = 0;                      //tickms

static FT_DYN_RESPONSE chunk;

static unsigned int ft_dyn_event_count = 0;
static unsigned int ft_dyn_canid_count = 0;     //all canid count
static FT_DYN_MAP_INFO  ft_dynmap[DYN_RULES_SIZE * DYN_SIGNAL_SIZE];    //10*4
static FT_DYN_DBC_INFO  ft_dyndbc[DYN_RULES_SIZE * DYN_SIGNAL_SIZE];    //10*4
static FT_DYN_COND_INFO  ft_dyncond[DYN_RULES_SIZE];                    //10
static unsigned int  ft_dyn_happen_mask = 0;
static unsigned int  ft_dyn_KL15_state = FT_KL15_ST_ENUM_INVALID;    // 0:off 1:on 2:invalid 
static unsigned int  ft_dyn_start_second = 0;
//static char ft_dyn_cur_vin[18] = {"00000000000000000"};

unsigned int ft_dyn_get_event_count(void)
{
    return(ft_dyn_event_count);
}

unsigned int ft_dyn_get_all_happen_mask(void)
{
    return(ft_dyn_happen_mask);
}

uint64_t ft_dyn_get_happen_mask(unsigned int id)
{
    if(id < DYN_RULES_SIZE){
        return(ft_dyncond[id].happen_mask);
    }
    return 0;
}

uint64_t ft_dyn_get_curmask(unsigned int id)
{
    if(id < DYN_RULES_SIZE){
        return(ft_dyncond[id].cur_mask);
    }
    return 0;
}

/*
 * special event update state
 * @event_type: ref FT_SPE_EVENT_TYPE_ENUM
 * @event_id:   ref ft_spe_event_happen_enum
 * @state:      new state
 */
int ft_dyn_get_KL15_state(void)
{
    return(ft_dyn_KL15_state);
}

unsigned int  ft_dyn_event_check_happen(unsigned int eventid)
{
    unsigned int ret = FT_SPE_EVENT_UNHAPPEN;
    if(eventid < DYN_RULES_SIZE){
        ret = ft_dyncond[eventid].happenflag ? FT_SPE_EVENT_HAPPEN : FT_SPE_EVENT_UNHAPPEN;
    }
    return ret;
}



unsigned int ft_dyn_event_checking(void)
{
    return(ft_dynver.ustate == FT_DYN_VER_ST_CHECK);
}

int ft_dyn_get_event_name(unsigned int eventid, char* buf, unsigned int buflen)
{
    unsigned int len = 0;
    if((eventid < DYN_RULES_SIZE) && (buflen >= DYN_ALARMID_SIZE)){
        len = strlen(resp_dynCfg_Table.dyncfgtbl.rules[eventid].alarmId);
        if(len){
            strcpy(buf,resp_dynCfg_Table.dyncfgtbl.rules[eventid].alarmId);
        }else{
            log_i(LOG_FOTON, " dyn eventid no name",eventid);
        }
    }
    return(len);
}

const char * ft_dyn_get_event_pname(unsigned int eventid)
{
    if(eventid < DYN_RULES_SIZE){ 
        return (const char*)resp_dynCfg_Table.dyncfgtbl.rules[eventid].alarmId;
    }
    return(NULL);
}



/*
 * special event update state
 * @event_type: ref FT_SPE_EVENT_TYPE_ENUM
 * @event_id:   ref ft_spe_event_happen_enum
 * @state:      new state
 */
static int ft_dyn_ver_set_state(unsigned int state)
{
    if(ft_dynver.ustate != state)
    {
        log_o(LOG_FOTON, "event dyn from %d to %d",ft_dynver.ustate,state);
        ft_dynver.ustate = state;
        ft_dynver.tstate = 0;
    }
    return(0);
}

static unsigned int ft_dyn_get_state(void)
{
    return(ft_dynver.ustate);
}

static unsigned int ft_dyn_set_resp_result(unsigned char result)
{
    if((result <= FT_DYN_RES_SAME) && (result != ft_dynver.result)){
        log_o(LOG_FOTON, "event dyn resp result %d to %d",ft_dynver.result,result);
        ft_dynver.result = result;
    }
    return(0);
}

/*
 * _1_ up version to tsp
 */

static size_t ft_dyn_cb(void *data, size_t size, size_t nmemb, void *userp)
{
    size_t this_size = size * nmemb;
    FT_DYN_RESPONSE *mem = (FT_DYN_RESPONSE *)userp;

    log_i(LOG_FOTON, " dyn data cnt %d", this_size);
    if( mem && ((mem->len + this_size) <= MAX_DYN_TBL_SIZE) )
    {
        memcpy(&(mem->resp[mem->len]), data, this_size);
        mem->len += this_size;
    }

    return this_size;
}


static int ft_dyn_parse_signals_json(cJSON *pjson, AlarmSignal_Struct *AlarmSignals)
{
    cJSON *root, *psub;
    uint32_t value = 0;
    
    root = pjson;
    /* Parse can message canid */
    psub = cJSON_GetObjectItem(root, "request");
    if(psub != NULL)
    {
        AlarmSignals->request = 0;
        if((psub->type == cJSON_Number)||(psub->type == cJSON_False)||(psub->type == cJSON_True))
        {
            bool request = 0;
            if(psub->type == cJSON_Number){
                request = psub->valueint;
            }
            else if(psub->type == cJSON_False){
                request = 0;
            }
            else if(psub->type == cJSON_True){
                request = 1;
            }
            log_o(LOG_FOTON, "dyn Signals request = %d",request);
            AlarmSignals->request = request ? 1 : 0;
        }
        else
        {
            log_e(LOG_FOTON, "dyn Signals request type error");
            return -1;
        }
    }
    else
    {
        log_e(LOG_FOTON, "dyn Signals request parse error");
        return -1;
    }

    if(AlarmSignals->request)
    {
        psub = cJSON_GetObjectItem(root, "requestId");
        if(psub != NULL)
        {
            if(psub->type == cJSON_String){
                if(sscanf(psub->valuestring, "%X", &value)){
                    AlarmSignals->requestId = value;
                }else{
                    AlarmSignals->requestId = 0;
                }
                log_o(LOG_FOTON, "dyn Signals requestId %s (0x%X)",psub->valuestring,value);
            }else{
                log_e(LOG_FOTON, "dyn Signals requestId error type");
                return -1;
            }
        }
        else
        {
            log_e(LOG_FOTON, "dyn Signals requestId parse error!");
            return -1;
        }

        psub = cJSON_GetObjectItem(root, "responseId");
        if(psub != NULL)
        {
            if(psub->type == cJSON_String){
                if(sscanf(psub->valuestring, "%X", &value)){
                    AlarmSignals->responseId = value;
                }else{
                    AlarmSignals->responseId = 0;
                }
                log_o(LOG_FOTON, "dyn Signals responseId %s (0x%X)",psub->valuestring,value);
            }else{
                log_e(LOG_FOTON, "dyn Signals responseId error type");
                return -1;
            }
        }
        else
        {
            log_e(LOG_FOTON, "dyn Signals responseId parse error!");
            return -1;
        }

        psub = cJSON_GetObjectItem(root, "requestDid");
        if(psub != NULL)
        {
            if(psub->type == cJSON_String){
                if(sscanf(psub->valuestring, "%X", &value)){
                    AlarmSignals->requestDid = value;
                }else{
                    AlarmSignals->requestDid = 0;
                }
                log_o(LOG_FOTON, "dyn Signals requestDid %s (0x%X)",psub->valuestring,value);
            }else{
                log_e(LOG_FOTON, "dyn Signals requestDid error type");
                return -1;
            }
        }
        else
        {
            log_e(LOG_FOTON, "dyn Signals requestDid parse error!");
            return -1;
        }
    }
    else
    {
        psub = cJSON_GetObjectItem(root, "canId");
        if(psub != NULL)
        {
            if(psub->type == cJSON_String){
                if(sscanf(psub->valuestring, "%X", &value)){
                    AlarmSignals->canId = value;
                }else{
                    AlarmSignals->canId = 0;
                }
                log_o(LOG_FOTON, "dyn Signals canId %s (0x%X)",psub->valuestring,value);
            }else{
                log_e(LOG_FOTON, "dyn Signals canId error type");
                return -1;
            }
        }
        else
        {
            log_e(LOG_FOTON, "dyn Signals canId parse error!");
            return -1;
        }
    }

    psub = cJSON_GetObjectItem(root, "codeRule");
    if(psub != NULL)
    {
        if(psub->type == cJSON_Number){ 
            AlarmSignals->codeRule = psub->valueint;
        }else{
            AlarmSignals->codeRule = 0;
            log_e(LOG_FOTON, "dyn Signals codeRule error type");
            return -1;
        }
        log_o(LOG_FOTON, "dyn Signals codeRule %d",AlarmSignals->codeRule);
    }
    else
    {
        log_e(LOG_FOTON, "dyn Signals codeRule parse error!");
        return -1;
    }

    psub = cJSON_GetObjectItem(root, "startBit");
    if(psub != NULL)
    {
        if(psub->type == cJSON_Number){
            AlarmSignals->startBit = psub->valueint;
        }else{
            AlarmSignals->startBit = 0;
            log_e(LOG_FOTON, "dyn Signals startBit error type");
            return -1;
        }
        log_o(LOG_FOTON, "dyn Signals startBit %d",AlarmSignals->startBit);
    }
    else
    {
        log_e(LOG_FOTON, "dyn Signals startBit parse error!");
        return -1;
    }

    psub = cJSON_GetObjectItem(root, "length");
    if(psub != NULL)
    {
        if(psub->type == cJSON_Number){
            AlarmSignals->length = psub->valueint;
        }else{
            AlarmSignals->length = 0;
            log_e(LOG_FOTON, "dyn Signals length error type");
            return -1;
        }
        log_o(LOG_FOTON, "dyn Signals length %d",AlarmSignals->length);
        if((AlarmSignals->length == 0)||(AlarmSignals->length > 64)){
            log_e(LOG_FOTON, "dyn Signals length error");//TODO
        }
    }
    else
    {
        log_e(LOG_FOTON, "dyn Signals length parse error!");
        return -1;
    }

    psub = cJSON_GetObjectItem(root, "alarmValue");
    if(psub != NULL)
    {
        if(psub->type == cJSON_Number){
            AlarmSignals->alarmValue = psub->valueint;
        }else{
            AlarmSignals->alarmValue = 0;
            log_e(LOG_FOTON, "dyn Signals alarmValue error type");
            return -1;
        }
        log_o(LOG_FOTON, "dyn Signals alarmValue %d",AlarmSignals->alarmValue);
    }
    else
    {
        log_e(LOG_FOTON, "dyn Signals alarmValue parse error!");
        return -1;
    }

    psub = cJSON_GetObjectItem(root, "alarmDuration");
    if(psub != NULL)
    {
        if(psub->type == cJSON_Number){
            AlarmSignals->alarmDuration = psub->valueint;
        }else{
            AlarmSignals->alarmDuration = 0;
            log_e(LOG_FOTON, "dyn Signals alarmDuration error type");
            return -1;
        }
        log_o(LOG_FOTON, "dyn Signals alarmDuration %d",AlarmSignals->alarmDuration);
    }
    else
    {
        log_e(LOG_FOTON, "dyn Signals alarmDuration parse error!");
        return -1;
    }
    return 0;
}

static int ft_dyn_parse_config_table_rules_item_json(cJSON *pjson, Rule_Struct *Ruleinfo)
{
    cJSON *root, *psub, *pssub;
    uint32_t i;
    root = pjson;
    psub = cJSON_GetObjectItem(root, "alarmId");
    if(psub != NULL)
    {
        if(psub->type == cJSON_String){
            i = strlen(psub->valuestring);
            if(i >=  DYN_ALARMID_SIZE)
            {
                i = DYN_ALARMID_SIZE - 1;
            }
            if(i && (i < sizeof(Ruleinfo->alarmId)))
            {
                strcpy(Ruleinfo->alarmId, psub->valuestring);
            }
            Ruleinfo->alarmId[i] = '\0';
            log_o(LOG_FOTON, "dyn alarmId len:%d data:%s",i,Ruleinfo->alarmId);
        }
        else{
            log_e(LOG_FOTON, "dyn alarmId type error");
        }
    }
    else
    {
        log_e(LOG_FOTON, "dyn config table alarmId error!");
        return -1;
    }

    psub = cJSON_GetObjectItem(root, "relationShip");
    if(psub != NULL)
    {
        uint32_t relationShip = FT_DYN_SHIP_AND;
        if(psub->type == cJSON_Number){
            relationShip = psub->valueint;
            log_o(LOG_FOTON, "dyn config table relationShip = %d",relationShip);
        }
        else
        {
            log_e(LOG_FOTON, "dyn config table relationShip type error!");
            return -1;
        }
        if(relationShip > 1)
        {
            relationShip = DYN_TIME_DEFAULT;
            log_o(LOG_FOTON, "dyn relationShip:%d to %d", relationShip,DYN_TIME_DEFAULT);
        }
        Ruleinfo->relationShip = (uint8_t)relationShip;
        log_o(LOG_FOTON, "dyn relationShip:%d", Ruleinfo->relationShip);
    }
    else
    {
        log_e(LOG_FOTON, "dyn config table relationShip error!");
        return -1;
    }

    psub = cJSON_GetObjectItem(root, "time");
    if(psub != NULL)
    {
        uint32_t time = 0;
        if(psub->type == cJSON_Number){
            time = psub->valueint;
            log_o(LOG_FOTON, "dyn config table time = %d",time);
        }
        else
        {
            log_e(LOG_FOTON, "dyn config table time type error!");
            return -1;
        }
        if(time > 30)
        {
            time = DYN_TIME_DEFAULT;
            log_o(LOG_FOTON, "dyn time:%d to %d", time,DYN_TIME_DEFAULT);
        }
        Ruleinfo->time = time;
        log_o(LOG_FOTON, "dyn time:%d", Ruleinfo->time);
    }
    else
    {
        log_e(LOG_FOTON, "dyn config table time error!");
        return -1;
    }

    psub = cJSON_GetObjectItem(root, "alarmSignals");
    if(psub != NULL)
    {
        Ruleinfo->signalCount = cJSON_GetArraySize(psub);
        log_o(LOG_FOTON, "Total alarmSignals count:%d", Ruleinfo->signalCount);
        if(Ruleinfo->signalCount < 1)
        {
            log_e(LOG_FOTON, "dyn No alarmSignals data!");
            return -1;
        }
        else if(Ruleinfo->signalCount > 4)
        {
            log_e(LOG_FOTON, "dyn alarmSignals count %d to %d",Ruleinfo->signalCount,DYN_SIGNAL_SIZE);
            Ruleinfo->signalCount = DYN_SIGNAL_SIZE;
        }
        for(i = 0; i < Ruleinfo->signalCount; i++)
        {
            pssub = cJSON_GetArrayItem(psub, i);
            if(pssub != NULL)
            {
                if(ft_dyn_parse_signals_json(pssub, &(Ruleinfo->alarmSignals[i])) == -1)
                {
                    log_e(LOG_FOTON, "CAN message %d parse error!", i);
                    return -1;
                }
            }
            else
            {
                log_e(LOG_FOTON, "config table can message file error!");
                return -1;
            }
        }
    }
    else
    {
        log_e(LOG_FOTON, "CAN message data error!");
        return -1;
    }

    return 0;
}

static int ft_dyn_parse_config_table_json(cJSON *pjson, dynConfig_Struct *conftbl)
{
    uint32_t i = 0;
    cJSON *root, *subroot, *ssubroot, *psub;
    root = pjson;
    if(root != NULL)
    {
        log_o(LOG_FOTON, "dync config table arraysize(%d)", cJSON_GetArraySize(root));
        psub = cJSON_GetArrayItem(root, 0);
        if(psub)
            log_o(LOG_FOTON, "dyn config table array 0(%s)", psub->string);
        psub = cJSON_GetArrayItem(root, 1);
        if(psub)
            log_o(LOG_FOTON, "dyn config table array 1(%s)", psub->string);
        psub = cJSON_GetArrayItem(root, 2);
        if(psub)
            log_o(LOG_FOTON, "dyn config table array 2(%s)", psub->string);
        
        /* Parse config table version */
        subroot = cJSON_GetObjectItem(root, "configSpecialAlarmVersion");
        if(subroot != NULL)
        { 
            i = strlen(subroot->valuestring);
            if(i >= DYN_VER_SIZE)
            {
                i = DYN_VER_SIZE - 1;
            }
            if(i && (i < sizeof(conftbl->configSpecialAlarmVersion)))
            {
                strcpy(conftbl->configSpecialAlarmVersion, subroot->valuestring);
            }
            conftbl->configSpecialAlarmVersion[i] = '\0';
            log_o(LOG_FOTON, "dyn config table configVersion:%s", conftbl->configSpecialAlarmVersion);
        }
        else
        {
            log_e(LOG_FOTON, "dyn config table configVersion error!");
            return -1;
        }

        /* Parse config table update time */
        subroot = cJSON_GetObjectItem(root, "updateTime");
        if(subroot != NULL)
        {
            i = strlen(subroot->valuestring);
            if(i >= DYN_TIME_SIZE)
            {
                i = DYN_TIME_SIZE - 1;
            }
            if(i && (i < sizeof(conftbl->updateTime)))
            {
                strcpy(conftbl->updateTime, subroot->valuestring);
            }
            conftbl->updateTime[i] = '\0';
            log_o(LOG_FOTON, "dyn config table updateTime:%s", conftbl->updateTime);
        }
        else
        {
            log_e(LOG_FOTON, "dyn config table updateTime error!");
            return -1;
        }

        subroot = cJSON_GetObjectItem(root, "rules");
        if(psub != NULL)
        {
            conftbl->ruleCount = cJSON_GetArraySize(subroot);
            if(conftbl->ruleCount < 1)
            {
                log_e(LOG_FOTON, "dyn config table has no rules data!");
                return -1;
            }
            else if(conftbl->ruleCount > DYN_RULES_SIZE)
            {
                log_o(LOG_FOTON, "dyn config table rules count %d to %d",conftbl->ruleCount,DYN_RULES_SIZE);
                conftbl->ruleCount = DYN_RULES_SIZE;
            }
            log_o(LOG_FOTON, "dyn config table rules count = %d",conftbl->ruleCount);
            for(i = 0; i < conftbl->ruleCount; i++)
            {
                /* Parse config table rules */
                ssubroot = cJSON_GetArrayItem(subroot, i);
                if(ssubroot != NULL)
                {
                    if(ft_dyn_parse_config_table_rules_item_json(ssubroot, &(conftbl->rules[i])) == -1)
                    {
                        log_e(LOG_FOTON, "dyn config table parse rules error!");
                        return -1;
                    }
                }
                else
                {
                    log_e(LOG_FOTON, "dyn config table rules error!");
                    return -1;
                }
            }
        }
        else
        {
            log_e(LOG_FOTON, "dyn config table rules error!");
            return -1;
        }
    }
    else
    {
        log_e(LOG_FOTON, "config table file error!");
        return -1;
    }
    // if(root)
    //     cJSON_Delete(root);
    return 0;
}

int ft_dyn_parse_response_with_cfgtbl_json(const char *databuf, Resp_dynCfg_Struct *repcfg)
{
    cJSON      *root, *subroot;
    root = cJSON_Parse( databuf );
    if( root != NULL)
    {
        /* Parse response result */
        subroot = cJSON_GetObjectItem(root, "result");
        if(subroot != NULL)
        {
            repcfg->result = subroot->valueint;
            log_o(LOG_FOTON, "dyn get platform response:%d", repcfg->result);
            if((repcfg->result == FT_DYN_RES_SAME)||(repcfg->result == FT_DYN_RES_NO_CFG)){
                return(repcfg->result);
            }
        }
        else
        {
            log_e(LOG_FOTON, "dyn Response result error!");
            if(root)
                cJSON_Delete(root);
            return -1;
        }

        /* Parse config table */
        subroot = cJSON_GetObjectItem(root, "table");
        if(subroot != NULL)
        {
            if(ft_dyn_parse_config_table_json(subroot, &(repcfg->dyncfgtbl)) == -1)
            {
                log_e(LOG_FOTON, "dyn Response config table parse fail!");
                if(root)
                    cJSON_Delete(root);
                return -2;
            }
        }
        else
        {
            log_e(LOG_FOTON, "dyn Response config table error!");
            if(root)
                cJSON_Delete(root);
            return -3;
        }
    }
    else
    {
        log_e(LOG_FOTON, "dyn Response parse fail!");
        return -4;
    }

    if(root)
        cJSON_Delete(root);
    
    return (FT_DYN_RES_HAVE);
}


static int ft_dyn_saveCfgTbl(char * verStr)
{
    int fd;
    int wlen = 0, len = strlen(verStr);
    
    if(len > MAX_DYN_TBL_SIZE)
    {
        log_e(LOG_FOTON, " dyn cfgtbl size too large");
        return -1;
    }
    if(access(DYN_TBL_SAVE_PATH, F_OK) != 0)
    {
        mkdir(DYN_TBL_SAVE_PATH, 0777);
        log_i(LOG_FOTON, "dyn new path:%s",DYN_TBL_SAVE_PATH);
    }

    if ((fd = open(DYN_TBL_DOWN_FILE, O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_FOTON, " dyn open %s fail", DYN_TBL_DOWN_FILE);
        return -1;
    }

    while (wlen < len)
    {
        if (DIAG_EMMC_OK != get_emmc_status())
        {
            log_e(LOG_FOTON, " emmc status error");
            return -2;
        }

        int code = write(fd, verStr + wlen, len - wlen);

        if (code < 0)
        {
            if (EINTR == errno)
            {
                continue;
            }

            return -1;
        }

        if (code == 0)
        {
            break;
        }

        wlen += code;
    }
    log_o(LOG_FOTON, "dyn cfgtbl saved %s",DYN_TBL_DOWN_FILE);
	return 0;
}


static int ft_dyn_delCfgTbl(int reasion)
{
    int i = 0;
    int j = 0;
    char verBuf[DYN_UPDATE_VER_SIZE + 1];
    char upTimeBuf[DYN_TIME_SIZE + 1];
    unsigned int len = DYN_UPDATE_VER_SIZE;
    if(reasion != FT_DYN_RENEW_CFG)
    {
        ft_dynver.hasTbl = 0;
        memset(verBuf, 0, sizeof(verBuf));
        cfg_get_para(CFG_ITEM_DYN_UPDATE_VERSION, verBuf,  &len);
        if(ft_dyn_cfg_valid(verBuf)){
            memset(verBuf, 0, sizeof(verBuf));
            memcpy(verBuf,ft_dyn_no_cfg_ver_tag,sizeof(ft_dyn_no_cfg_ver_tag));
            cfg_set_by_id(CFG_ITEM_DYN_UPDATE_VERSION, verBuf, DYN_UPDATE_VER_SIZE, 0);
            memset(upTimeBuf, 0, sizeof(upTimeBuf));
            memcpy(upTimeBuf,ft_dyn_no_cfg_time_tag,sizeof(ft_dyn_no_cfg_time_tag));
            cfg_set_by_id(CFG_ITEM_DYN_UPDATE_TIME, upTimeBuf, DYN_TIME_SIZE, 0);
            log_o(LOG_FOTON, " cfgtbl deleted by %d",reasion);
        }
        if (file_exists(DYN_TBL_SAVE_FILE)){
            file_delete(DYN_TBL_SAVE_FILE);
        }
        if (file_exists(DYN_TBL_DOWN_FILE)){
            file_delete(DYN_TBL_DOWN_FILE);
        }
    }
    ft_dyn_event_count = 0;
    ft_dyn_canid_count = 0;
	ft_dyn_happen_mask = 0;
    memset(&ft_dynmap,0,sizeof(ft_dynmap));
    memset(&ft_dyndbc,0,sizeof(ft_dyndbc));
    memset(&ft_dyncond,0,sizeof(ft_dyncond));
    for(i = 0; i < DYN_RULES_SIZE; i++)
    {
        for(j = 0; j < DYN_SIGNAL_SIZE; j++){
            ft_dynmap[i*DYN_SIGNAL_SIZE+j].canid = 0;
            ft_dynmap[i*DYN_SIGNAL_SIZE+j].index = i*DYN_SIGNAL_SIZE+j;
        }
    }
	log_o(LOG_FOTON, " cfgtbl clear sync by %d",reasion);
	return 0;
}

static void ft_dyn_ver_cb(void * arg)
{
    int ret = 0;
    cJSON * json = NULL;
    FT_DYN_RESPONSE * pRes = (FT_DYN_RESPONSE *)arg;
    if(pRes->len)
    {
        log_o(LOG_FOTON, "dyn resp size %d (%s)", pRes->len, pRes->resp);
        json = cJSON_Parse(pRes->resp);
        if(json)
        {

            ret = ft_dyn_parse_response_with_cfgtbl_json(pRes->resp, &resp_dynCfg_tmpTable);
            log_o(LOG_FOTON, "dyn resp ret=%d",ret);
            if(ret < 0)
            {
                ft_dyn_ver_set_state(FT_DYN_VER_ACK_ERROR);
                log_e(LOG_FOTON, "cur response json error!");
            }else{
                ft_dyn_set_resp_result(ret);
                if(ret == FT_DYN_RES_SAME)
                {
                    switch(ft_dyn_get_state()){
                        case FT_DYN_VER_ST_UP: 
                            ft_dyn_ver_set_state(FT_DYN_VER_ST_FINIISH);
                            break;
                        case FT_DYN_VER_ST_REUP: 
                            ft_dyn_ver_set_state(FT_DYN_VER_ST_RENEW);
                            break;
                    }
                }
                else if(ret == FT_DYN_RES_HAVE)
                {
                    switch(ft_dyn_get_state()){
                        case FT_DYN_VER_ST_UP:
                            ft_dyn_ver_set_state(FT_DYN_VER_ST_UP_ACK);
                            break;
                        case FT_DYN_VER_ST_REUP:
                            ft_dyn_ver_set_state(FT_DYN_VER_ST_REUP_ACK);
                            break;
                    }
                    ret = ft_dyn_saveCfgTbl(pRes->resp);
                    if(ret == 0){
                        switch(ft_dyn_get_state()){
                        case FT_DYN_VER_ST_UP_ACK: 
                            memcpy(dyn_down_configSpecialAlarmVersion,resp_dynCfg_tmpTable.dyncfgtbl.configSpecialAlarmVersion,DYN_VER_SIZE);
                            memcpy(dyn_down_updateTime,resp_dynCfg_tmpTable.dyncfgtbl.updateTime,DYN_TIME_SIZE);
                            ft_dyn_ver_set_state(FT_DYN_VER_ST_SAVE);
                            break;
                        case FT_DYN_VER_ST_REUP_ACK:
                            if((strcmp(dyn_down_configSpecialAlarmVersion,resp_dynCfg_tmpTable.dyncfgtbl.configSpecialAlarmVersion) == 0)&& \
                                (strcmp(dyn_down_updateTime,resp_dynCfg_tmpTable.dyncfgtbl.updateTime) == 0))
                            {
                                ft_dyn_ver_set_state(FT_DYN_VER_ST_RENEW);
                            }else{
                                ft_dyn_ver_set_state(FT_DYN_VER_ACK_ERROR);
                            }
                            break;
                        }
                    }
                }
                else if(ret == FT_DYN_RES_NO_CFG)
                {
                    ft_dyn_delCfgTbl(FT_DYN_RM_BY_TSP_NO_CFG);
                    ft_dyn_ver_set_state(FT_DYN_VER_ST_NONE);
                }
            }
            cJSON_Delete(json);
        }
    }
    else{
        ft_dyn_ver_set_state(FT_DYN_VER_ACK_ERROR);
    }
}

int  ft_dyn_upload_version(int tableflag,DYN_UPLOAD_VER_CB cb)
{	
	static unsigned int verPostCnt = 0;
    static char buf[256] = {0};
    CURLcode res = CURLE_OK;		//2.5.3.1上报版本号			
    CURL *curl = curl_easy_init();
    struct curl_slist *list = NULL;
    char verServer[DYN_SERVER_SIZE + 1];
    unsigned int  length = DYN_SERVER_SIZE;
    char vin[64]= {0};
    char iccid[64]= {0};
    char curTime[64]= {0};
    char tmp[64]= {0};
	memset(buf,0,sizeof(buf));
	if(tableflag == DYN_CHECK_NO_TABLE){
		memcpy(buf,ft_dyn_no_ver_format,strlen(ft_dyn_no_ver_format));
	}else if(tableflag == DYN_CHECK_HAS_TABLE){
		sprintf(buf, ft_dyn_ver_format, ft_dynver.verBuf, ft_dynver.upTimeBuf);
	}else if(tableflag == DYN_CHECK_HAS_DOWN_TABLE){
		sprintf(buf, ft_dyn_ver_format, dyn_down_configSpecialAlarmVersion, dyn_down_updateTime);
	}
    if(curl) {
        
        memset(verServer, 0, sizeof(verServer));
        cfg_get_para(CFG_ITEM_SPE_CFG_DYN_SERVER, verServer, &length);
        if( strlen(verServer) == 0)
        {
            memcpy(verServer, SPE_DYN_SRV, strlen(SPE_DYN_SRV));
            cfg_set_by_id(CFG_ITEM_SPE_CFG_DYN_SERVER, verServer, DYN_SERVER_SIZE, 0);
        }

        sprintf(vin, "%s", ft_getvin());
        at_get_iccid(iccid);

        memset(tmp, 0, sizeof(tmp));
        sprintf(tmp, "?vin=%s", vin);
        strcat((char *)verServer, tmp);
        
        memset(tmp, 0, sizeof(tmp));
        if(tableflag){
            sprintf(tmp, "&iccid=%s&version=2.1", iccid);
        }else{
            sprintf(tmp, "&iccid=%s&version=1.1", iccid);
        }
        strcat((char *)verServer, tmp);
        
        log_o(LOG_FOTON, "dyn ver post start (%u) (%s)", ++verPostCnt, verServer);

        memset(&chunk, 0, sizeof(chunk));
        
        list = curl_slist_append(list, "Content-Type: application/json");
        list = curl_slist_append(list, "Accept:");

        /* vehicle identity */
        sprintf(curTime, "DateTime:%s", ft_getLocalTimeStr());
        log_i(LOG_FOTON, "dyn datetime (%s)", curTime);

        list = curl_slist_append(list, "ProtocolVersion:1.0.0.0");
        list = curl_slist_append(list, curTime);
        
        res |= curl_easy_setopt(curl, CURLOPT_URL, verServer);
        
        res |= curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);

        res |= curl_easy_setopt(curl, CURLOPT_USERAGENT, "intest4g/0.1");

        res |= curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8); 

        res |= curl_easy_setopt(curl, CURLOPT_TIMEOUT, 8);

        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1); //20251126

        /* size of the POST data */
        res |= curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, strlen(buf));

        /* pass in a pointer to the data - libcurl will not copy */
        res |= curl_easy_setopt(curl, CURLOPT_POSTFIELDS, buf);

        log_o(LOG_FOTON, "dyn cfg table: %s", buf);
        
        res |= curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, ft_dyn_cb);
        
        res |= curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);
        if(res != CURLE_OK)
        {
            log_e(LOG_HTTPUP, "ft_dyn_upload_version curl_easy_setopt() failed %d: %s", res, curl_easy_strerror(res));            
            res = -1;
        }
        res = curl_easy_perform(curl);
        /* Check for errors */ 
        if(res != CURLE_OK)
        {
            log_e(LOG_FOTON, "curl_easy_perform() failed: %s", curl_easy_strerror(res));
            curl_easy_cleanup(curl);
            if(list)    //20250120
            {
            curl_slist_free_all(list);
            }
            return -1;
        }
        else
        {
            log_o(LOG_FOTON, " http easy perform done");
        }

        if(cb){
            (*cb)(&chunk);
        }
        
        /* always cleanup */ 
        curl_easy_cleanup(curl);

        /* then cleanup the formpost chain */ 
        //curl_formfree(formpost);

        /* free slist */ 
        if(list)    //20250120
        {
        curl_slist_free_all(list);
        }

        log_o(LOG_FOTON, " ver post end   (%u)", verPostCnt);
    }
    log_o(LOG_FOTON, " dyn ver res=%d", res);
    return (res);
}

#if 1
static int ft_dyn_qsort(void)
{
    static FT_DYN_MAP_INFO  ft_dynmap_back[DYN_RULES_SIZE * DYN_SIGNAL_SIZE];    //10*4
    unsigned int i = 0;
    unsigned int j = 0;
    unsigned int index = 0xFF;
    unsigned int canid = 0;
    if(ft_dyn_canid_count == 0)
    {
        return -1;
    }
    memset(ft_dynmap_back,0,sizeof(ft_dynmap_back));
    memcpy(ft_dynmap_back,ft_dynmap,sizeof(ft_dynmap));
    for(i = 0; i < ft_dyn_canid_count; i++)
    {
        canid = 0;
        index = 0xFF;
        for(j = 0; j < ft_dyn_canid_count; j++)
        {   
            if((ft_dynmap[j].canid >= canid)&&(ft_dynmap[j].index != 0xFF))
            {   //find max canid (not set tag)
                canid = ft_dynmap[j].canid;
                index = j;
            }
        }
        if(index != 0xFF)
        {   //save max canid to max index
            ft_dynmap_back[ft_dyn_canid_count - 1 - i].canid = ft_dynmap[index].canid;
            ft_dynmap_back[ft_dyn_canid_count - 1 - i].index = index;
            ft_dynmap[index].index = 0xFF;  //set tag
        }
    }
    memcpy(ft_dynmap,ft_dynmap_back,sizeof(ft_dynmap));
    return(0);
}
#else
static int ft_dyn_compare_canid(const void *mapinfo1, const void *mapinfo2) {
    if(mapinfo1 && mapinfo2){
        FT_DYN_MAP_INFO *map1 = (FT_DYN_MAP_INFO *)mapinfo1;
        FT_DYN_MAP_INFO *map2 = (FT_DYN_MAP_INFO *)mapinfo2;
        return map1->canid - map2->canid;
    }else{
        log_e(LOG_FOTON, "compare_canid fail");
    }
    return 0;
}
#endif

/*
 * Binary lookup function to find canid
 * @data: map data buf
 * @size: map data buf size
 * @targetCanid : find canid
    return the first index of map data buf,or -1 if it does not exist
 */
static int ft_dyn_binary_search_first_occurrence(FT_DYN_MAP_INFO *data, int size, int targetCanid) {
    int left = 0;
    int right = size - 1;
    int result = -1;
    while (left <= right) {
        int mid = left + (right - left) / 2;
        if (data[mid].canid == targetCanid) {
            result = mid;
            right = mid - 1;
        } else if (data[mid].canid < targetCanid) {
            left = mid + 1;
        } else {
            right = mid - 1;
        }
    }
    return result;
}

/*
 * Finds all data array subscripts in an ordered array with a canid value of targetCanid
 * @data: map data buf
 * @size: map data buf size
 * @targetCanid : find canid
 *   return count if find,or -1 if it does not find
 */
static int ft_dyn_find_by_canid_value(FT_DYN_MAP_INFO *data, uint32_t size, uint32_t targetCanid,int *firstindex) {
    int currentIndex = 0;
    int indexCount = 0;
    int firstOccurrence = ft_dyn_binary_search_first_occurrence(data, size, targetCanid);
    if (firstOccurrence != -1) {
        // Start at the first occurrence and scan right until the canid value changes
        currentIndex = firstOccurrence;
        *firstindex = firstOccurrence;
        while (currentIndex < size && data[currentIndex].canid == targetCanid) {
            indexCount++;
            currentIndex++;
        }
        #ifdef FUNC_DEBUG_DYN
        log_o(LOG_FOTON, "dyn first=%d count%d",*firstindex,indexCount);
        #endif
    }else{
        #ifdef FUNC_DEBUG_DYN
        log_o(LOG_FOTON, "dyn firstOccurrence=%d",firstOccurrence);
        #endif
        return -1;
    }
    return indexCount;
}

static int ft_dyn_fill_parse_sig(void)
{
    unsigned int i = 0;
    unsigned int j = 0;
    unsigned int k = 0;
    uint64_t m = 1ULL;
    unsigned int codeRule = 0;
    unsigned int startBit = 0;
    unsigned int startBitback = 0;
    unsigned int length = 0;
    unsigned int changebit = 0;
    unsigned int newbyte = 0;
    unsigned int bytecount = 0;
    int bitcount = 0;
    unsigned int count = 0;     //event count
    unsigned int sigcount = 0;  //signal count
    unsigned int sigcountvacancy = 0;  //signal count vacancy for DYN_SIGNAL_SIZE
    uint64_t happen_mask = 0ULL;
    uint64_t bitmask = 0ULL;
    uint64_t sigmask = 0ULL;
    uint64_t alarmValue = 0ULL;
    uint64_t sigvalue = 0ULL;
    count = resp_dynCfg_Table.dyncfgtbl.ruleCount;
    if((count == 0)||(count > DYN_RULES_SIZE)){
        log_i(LOG_FOTON, "dyn ruleCount error:%d",count);
        return(-1);
    }
    log_o(LOG_FOTON, "dyn ruleCount:%d",count);
    ft_dyn_event_count = count;
    ft_dyn_canid_count = 0;
    for(i = 0; i < count; i++)//sort
    {
        happen_mask = 0;
        ft_dyn_canid_count += sigcountvacancy;
        sigcount = resp_dynCfg_Table.dyncfgtbl.rules[i].signalCount;
        ft_dyn_canid_count += sigcount;
        sigcountvacancy = DYN_SIGNAL_SIZE - sigcount;
        log_o(LOG_FOTON, "dyn ruleCount_%d signalCount:%d canidcount=%d vacancy=%d",i,sigcount,ft_dyn_canid_count,sigcountvacancy);
        for(j = 0; j < sigcount; j++){ 
            //map:
            ft_dynmap[i*DYN_SIGNAL_SIZE+j].canid = resp_dynCfg_Table.dyncfgtbl.rules[i].alarmSignals[j].canId;
            //ft_dynmap[i*DYN_SIGNAL_SIZE+j].index = i*DYN_SIGNAL_SIZE+j;
            #ifdef FUNC_DEBUG_DYN
            log_o(LOG_FOTON, "dyn parse j=%d off=%d canid=%X index=%x",j,i*DYN_SIGNAL_SIZE+j,ft_dynmap[i*DYN_SIGNAL_SIZE+j].canid,ft_dynmap[i*DYN_SIGNAL_SIZE+j].index);
            #endif
            //dbc:
            if(resp_dynCfg_Table.dyncfgtbl.rules[i].alarmSignals[j].request == 0){  //canid
                codeRule = resp_dynCfg_Table.dyncfgtbl.rules[i].alarmSignals[j].codeRule;
                startBit = resp_dynCfg_Table.dyncfgtbl.rules[i].alarmSignals[j].startBit;
                length = resp_dynCfg_Table.dyncfgtbl.rules[i].alarmSignals[j].length;
                alarmValue = resp_dynCfg_Table.dyncfgtbl.rules[i].alarmSignals[j].alarmValue;
                startBitback = startBit;
                if((length == 0)||(length > 64)){
                    log_e(LOG_FOTON, "dyn param event%d sig%d error startBit=%d length=%d",i,j,startBit,length);
                    continue;
                }
                switch(codeRule){
                    case FT_DYN_CODERULE_INTEL:
                        //sigmask
                        m = 1ULL;
                        sigmask = 0ULL;
                        bitmask = m << startBit;
                        log_i(LOG_FOTON, "dyn 0 start=%d,bitmask=%llX",startBit,bitmask);
                        for(k = 0; k < length; k++){
                            sigmask |= bitmask;
                            bitmask = bitmask << 1;
                            //log_i(LOG_FOTON, "dyn sigmask=%llx,bitmask=%llX",sigmask,bitmask);
                        }
                        //sigvalue:
                        sigvalue = 0ULL;
                        bitmask = 0x01;
                        changebit = 0;
                        for(k = 0; k < 64; k++){
                            if(sigmask & bitmask){                      //1.find in mask
                                if(alarmValue&(m << changebit)){        //2.check value_bit in mask
                                    log_i(LOG_FOTON, "dyn k00=%llX bit=%d chang=%llx mask=%llX-%llX",alarmValue,changebit,m << changebit,sigmask,bitmask);
                                    sigvalue |= bitmask;
                                }
                                changebit++; 
                            }
                            bitmask = bitmask << 1;                     //3.next value_bit
                            //log_i(LOG_FOTON, "dyn k0=%d sigvalue=0x%X,bitmask=%llX,changebit=%d bitmask=%llx alarmValue=%llX",k,sigvalue,bitmask,changebit,bitmask,alarmValue);
                        }
                        break;
                    case FT_DYN_CODERULE_MOTLSB:    //LSB to MSB
                        sigmask = 0ULL;
                        log_o(LOG_FOTON, "dyn k2 start=%d,length=%d",startBit,length);
                        if(startBit + length > 8){
                            unsigned int curfreebit = 0; 
                            unsigned int curleftbit = 0;
                            unsigned int curmorebit = 0;
                            unsigned int curbyte = 0;
                            curbyte = ((startBit + 8) / 8);
                            curfreebit = curbyte * 8 - startBit;   //cur byte may fill bits
                            if(length <= curfreebit){
                                log_o(LOG_FOTON,"dyn MOTLSB1:%d %d\r\n",startBit,startBit + length - 1);
                                startBit += length - 1;
                            }else{
                                curleftbit = length - curfreebit;
                                bytecount = curleftbit / 8;
                                curmorebit = curleftbit % 8;
                                if(curmorebit){
                                    startBit = (curbyte - 1 - bytecount - 1) * 8 + curmorebit - 1;
                                }else{
                                    startBit = (curbyte - bytecount) * 8 - 1;
                                }
                                log_i(LOG_FOTON,"dyn MOTLSB2:free=%d,left=%d,byte=%d-%d,more=%d,start=%d\r\n",curfreebit,curleftbit,curbyte,bytecount,curmorebit,startBit);
                            }
                        }else{
                            startBit = startBit + length - 1;
                        }
                        log_o(LOG_FOTON, "dyn MOTLSB startBit:%d to %d",startBitback,startBit);
                        //break;    //LSB to MSB 
                    case FT_DYN_CODERULE_MOTMSB:
                        //sigmask:
                        sigmask = 0ULL;
                        m = 1ULL;
                        bitmask = m << startBit;
                        bitcount = startBit % 8;
                        newbyte = 0;
                        log_o(LOG_FOTON, "dyn 2 start=%d,bitmask=%llX,bitcount=%d,sigmask=%llX",startBit,bitmask,bitcount,sigmask);
                        for(k = 0; k < length; k++){
                            sigmask |= bitmask;
                            bitmask = bitmask >> 1;
                            bitcount = bitcount - 1;
                            log_i(LOG_FOTON, "dyn s=%d,k:%d,L:%d,sm:%llX,bm:%llX",startBit,k,length,sigmask,bitmask);
                            if(bitcount < 0){
                                bitcount = 7;
                                newbyte += 1;
                                changebit = (((startBit + newbyte * 8) / 8) + 1) * 8 - 1;
                                bitmask = m << changebit;
                            }
                            //log_i(LOG_FOTON, "dyn bc=%d,nb=%d,cb=%d,bm:%llX",bitcount,newbyte,changebit,bitmask);
                        }
                        //sigvalue:
                        newbyte = 0;
                        m = 1ULL;
                        bitcount = startBit % 8;
                        sigvalue = 0ULL;
                        bitmask = m << bitcount; //from head to tail     
                        changebit = length;
                        for(k = 0; k < 64; k++){
                            if(sigmask & bitmask){
                                if(alarmValue&(m << (changebit-1))){//high bit to low
                                    log_i(LOG_FOTON, "dyn k10=%llX bit=%d chang=%llX mask=%llX-%llX",alarmValue,changebit,m << (changebit-1),sigmask,bitmask);
                                    sigvalue |= bitmask;
                                }
                                if(changebit){
                                    changebit--;
                                }else{
                                    break;
                                }
                            }
                            bitcount = bitcount - 1;
                            if(bitcount < 0){
                                bitcount = 7;
                                newbyte++;
                                if(newbyte >= 8){
                                    newbyte = 0;
                                }
                                bitmask = m << ( 7 + newbyte * 8);//bytexHigh
                            }else{
                                bitmask = bitmask >> 1;
                            }
                            log_i(LOG_FOTON, "dyn k1=%d sigmask=0x%llX,bitmask=%llX,sigvalue=0x%llX,changebit=%d,alarmValue=%llX",k,sigmask,bitmask,sigvalue,changebit,alarmValue);
                        }
                        break;
                }
                ft_dyndbc[i*DYN_SIGNAL_SIZE+j].canid = resp_dynCfg_Table.dyncfgtbl.rules[i].alarmSignals[j].canId;
                ft_dyndbc[i*DYN_SIGNAL_SIZE+j].sigmask = sigmask;
                ft_dyndbc[i*DYN_SIGNAL_SIZE+j].sigvalue = sigvalue;
                ft_dyndbc[i*DYN_SIGNAL_SIZE+j].bitmask = m << ft_dynmap[i*DYN_SIGNAL_SIZE+j].index;
                ft_dyndbc[i*DYN_SIGNAL_SIZE+j].nbitmask = ~ft_dyndbc[i*DYN_SIGNAL_SIZE+j].bitmask;
                happen_mask |= ft_dyndbc[i*DYN_SIGNAL_SIZE+j].bitmask;
                //#ifdef FUNC_DEBUG_DYN
                log_i(LOG_FOTON, "dyn rule=%d start=%d len=%d,sigmask=%llX",codeRule,startBit,length,sigmask);
                log_i(LOG_FOTON, "dyn canid=0x%X sigvalue=0x%llX bitmask=%llX(%llX),happenmask=%llX",ft_dyndbc[i*DYN_SIGNAL_SIZE+j].canid,\
                    ft_dyndbc[i*DYN_SIGNAL_SIZE+j].sigvalue,ft_dyndbc[i*DYN_SIGNAL_SIZE+j].bitmask,ft_dyndbc[i*DYN_SIGNAL_SIZE+j].nbitmask,happen_mask);
                //#endif
            }
        }
        //cond:
        ft_dyncond[i].happen_mask = happen_mask;
        ft_dyncond[i].cur_mask = 0;
        ft_dyncond[i].bak_mask = 0;
        ft_dyncond[i].relationShip = resp_dynCfg_Table.dyncfgtbl.rules[i].relationShip;
        ft_dyncond[i].time = resp_dynCfg_Table.dyncfgtbl.rules[i].time;
        ft_dyncond[i].happenflag = 0;
        log_o(LOG_FOTON, "dyn %d happen_mask=%llX relat=%d time=%d",i,happen_mask,ft_dyncond[i].relationShip,ft_dyncond[i].time);
    }
    if(DYN_TRACE)
    {
        for(i = 0; i < DYN_RULES_SIZE*DYN_SIGNAL_SIZE; i++){
            log_i(LOG_FOTON, "ft_dynmap sort0[%d]=%X index=%d",i,ft_dynmap[i].canid,ft_dynmap[i].index);
        }
    }
#if 1
    ft_dyn_qsort();
#else
    qsort(ft_dynmap, ft_dyn_canid_count, sizeof(FT_DYN_MAP_INFO), ft_dyn_compare_canid);
#endif
    //#ifdef FUNC_DEBUG_DYN
    for(i = 0; i < DYN_RULES_SIZE*DYN_SIGNAL_SIZE; i++){
        log_i(LOG_FOTON, "ft_dynmap sort1[%d]=%X index=%d",i,ft_dynmap[i].canid,ft_dynmap[i].index);
    }
    //#endif
	return 0;
}

/*
 * check condition (scan and check from 30s buf)
 * @msg : rx msg
 *   return -1 not doing,or 0 doing
 */
int ft_dyn_check_event(CAN_sMSG * msg)
{	
    uint64_t candata64 = 0;
    uint64_t maskvalue = 0;
    uint64_t maskall = 0;
    int firstindex = -1;
    uint32_t endindex = 0;
    uint32_t index = 0;
    uint32_t eventindex = 0;
    int cnt = 0;
    uint32_t i = 0;
    uint64_t m = 1ULL;
    //int changeflag = -1;
    if(ft_dynver.ustate < FT_DYN_VER_ST_CHECK)
    {
        return -1;
    }
	if(msg){
        cnt = ft_dyn_find_by_canid_value(ft_dynmap,ft_dyn_canid_count,msg->msgid,&firstindex);//DYN_RULES_SIZE*DYN_SIGNAL_SIZE
        //#ifdef FUNC_DEBUG_DYN
        if(DYN_TRACE)
        {
            log_i(LOG_FOTON, "dyn find cnt=%d(%d) first=%d canid=%X data=%llX",cnt,ft_dyn_canid_count,firstindex,msg->msgid,msg->data64);
        }
        //#endif
        if(cnt < 0){
            #ifdef FUNC_DEBUG_DYN
            log_i(LOG_FOTON, "dyn cnt=%d",cnt);
            #endif
        }
        if((cnt >= 0)&&(firstindex >= 0))
        {
            candata64 = msg->data64;
            i = firstindex;
            endindex = firstindex + cnt;
            #ifdef FUNC_DEBUG_DYN
            log_i(LOG_FOTON, "dyn first=%d cnt=%d,end=%d canid=%X",firstindex,cnt,endindex,msg->msgid);
            #endif
            do{
                //changeflag = -1;
                index = ft_dynmap[i].index;
                if(msg->msgid != ft_dyndbc[index].canid){
                    continue;
                }
                eventindex = index >> 2; //4condition=>1event
                maskvalue = ft_dyndbc[index].sigmask & candata64;
        #if 1 //20250108
                if(maskvalue == ft_dyndbc[index].sigvalue){
                    ft_dyncond[eventindex].cur_mask |= ft_dyndbc[index].bitmask;
                }else{
                    ft_dyncond[eventindex].cur_mask &= ft_dyndbc[index].nbitmask;
                }

                if(ft_dyncond[eventindex].bak_mask != ft_dyncond[eventindex].cur_mask){
                    ft_dyncond[eventindex].bak_mask = ft_dyncond[eventindex].cur_mask;
                    maskall = ft_dyncond[eventindex].happen_mask & ft_dyncond[eventindex].cur_mask;
                    if((((ft_dyncond[eventindex].relationShip==FT_DYN_SHIP_AND)&&(maskall == ft_dyncond[eventindex].happen_mask))|| \
                            ((ft_dyncond[eventindex].relationShip==FT_DYN_SHIP_OR) && maskall)))
                    {   //maybe happen (check by relationShip)
                        //#ifdef FUNC_DEBUG_DYN
                        log_i(LOG_FOTON, "dyn %d event happenflag1 happen=%llX cur=%llX all=%llX",eventindex,ft_dyncond[eventindex].happen_mask,ft_dyncond[eventindex].cur_mask,maskall);
                        //#endif
                        ft_dyncond[eventindex].happenflag = 1;
                        ft_dyn_happen_mask |= m << eventindex;
                    }else if((((ft_dyncond[eventindex].relationShip==FT_DYN_SHIP_AND)&&(maskall != ft_dyncond[eventindex].happen_mask))|| \
                            ((ft_dyncond[eventindex].relationShip==FT_DYN_SHIP_OR)&&(maskall == 0))))
                    {   //maybe unhappen (check by relationShip)
                        //#ifdef FUNC_DEBUG_DYN
                        log_i(LOG_FOTON, "dyn %d event happenflag0 happen=%llX cur=%llX all=%llX",eventindex,ft_dyncond[eventindex].happen_mask,ft_dyncond[eventindex].cur_mask,maskall);
                        //#endif
                        ft_dyncond[eventindex].happenflag = 0;
                        ft_dyn_happen_mask &= ~(1<< eventindex);
                    }
                    log_i(LOG_FOTON, "dynflag %d-ID%X mask=%llX sig=%llX cur=%llX(%llX)",index,msg->msgid,maskvalue,ft_dyndbc[index].sigvalue,\
                        ft_dyndbc[index].bitmask,ft_dyncond[eventindex].cur_mask);
                }
        #else
                if((ft_dyncond[eventindex].happenflag == 0) && (maskvalue == ft_dyndbc[index].sigvalue)){
                    ft_dyncond[eventindex].cur_mask |= ft_dyndbc[index].bitmask;
                    if(ft_dyncond[eventindex].bak_mask != ft_dyncond[eventindex].cur_mask){
                        ft_dyncond[eventindex].bak_mask = ft_dyncond[eventindex].cur_mask;
                        changeflag = 1;//maybe happen
                        log_i(LOG_FOTON, "dynflag1 %d-ID%X mask=%llX sig=%llX cur=%llX(%llX)",index,msg->msgid,maskvalue,ft_dyndbc[index].sigvalue,\
                            ft_dyndbc[index].bitmask,ft_dyncond[eventindex].cur_mask);
                    }
                }else if(ft_dyncond[eventindex].happenflag && (maskvalue != ft_dyndbc[index].sigvalue)){
                    ft_dyncond[eventindex].cur_mask &= ft_dyndbc[index].nbitmask;
                    if(ft_dyncond[eventindex].bak_mask != ft_dyncond[eventindex].cur_mask){
                        ft_dyncond[eventindex].bak_mask = ft_dyncond[eventindex].cur_mask;
                        changeflag = 0; //maybe unhappen
                        log_i(LOG_FOTON, "dynflag0 %d-ID%X mask=%llX sig=%llX cur=%llX(%llX)",index,msg->msgid,maskvalue,ft_dyndbc[index].sigvalue,\
                            ft_dyndbc[index].bitmask,ft_dyncond[eventindex].cur_mask);
                    }
                }
                #ifdef FUNC_DEBUG_DYN
                log_i(LOG_FOTON, "dyn-flag=%d_%d mask=%llX date=%llX Val=%llX(%llX)",changeflag,ft_dyncond[eventindex].happenflag,\
                    ft_dyndbc[index].sigmask,candata64,ft_dyndbc[index].sigvalue,maskvalue);
                #endif

                if(changeflag >= 0){
                    maskall = ft_dyncond[eventindex].happen_mask & ft_dyncond[eventindex].cur_mask;
                    if((changeflag == 1)&&(ft_dyncond[eventindex].happenflag == 0)&& \
                            (((ft_dyncond[eventindex].relationShip==FT_DYN_SHIP_AND)&&(maskall == ft_dyncond[eventindex].happen_mask))|| \
                            ((ft_dyncond[eventindex].relationShip==FT_DYN_SHIP_OR) && maskall)))
                    {   //maybe happen (check by relationShip)
                        //#ifdef FUNC_DEBUG_DYN
                        log_i(LOG_FOTON, "dyn %d event happenflag1 happen=%llX cur=%llX all=%llX",eventindex,ft_dyncond[eventindex].happen_mask,ft_dyncond[eventindex].cur_mask,maskall);
                        //#endif
                        ft_dyncond[eventindex].happenflag = 1;
                        ft_dyn_happen_mask |= m << eventindex;
                    }else if((changeflag == 0)&&(ft_dyncond[eventindex].happenflag == 1)&& \
                            (((ft_dyncond[eventindex].relationShip==FT_DYN_SHIP_AND)&&(maskall != ft_dyncond[eventindex].happen_mask))|| \
                            ((ft_dyncond[eventindex].relationShip==FT_DYN_SHIP_OR)&&(maskall == 0))))
                    {   //maybe unhappen (check by relationShip)
                        //#ifdef FUNC_DEBUG_DYN
                        log_i(LOG_FOTON, "dyn %d event happenflag0 happen=%llX cur=%llX all=%llX",eventindex,ft_dyncond[eventindex].happen_mask,ft_dyncond[eventindex].cur_mask,maskall);
                        //#endif
                        ft_dyncond[eventindex].happenflag = 0;
                        ft_dyn_happen_mask &= ~(1<< eventindex);
                    }
                }
        #endif
                i += 1;
                #ifdef FUNC_DEBUG_DYN
                log_i(LOG_FOTON, "dyn flag=%d mask=%llX & %llX = %llX relation=%d",ft_dyncond[eventindex].happenflag,\
                    ft_dyncond[eventindex].happen_mask,ft_dyncond[eventindex].cur_mask,maskall,ft_dyncond[eventindex].relationShip);
                #endif
            }while(i < endindex);
        }
    }
	return 0;
}

static int ft_dyn_cmd_version(int argc, const const char **argv)
{
    unsigned char url[DYN_UPDATE_VER_SIZE + 1];
    if (argc != 1)
    {
        shellprintf(" usage: dynver <url>\r\n");
        return -1;
    }
    memset(url, 0, sizeof(url));    //clear at first
    if (strlen(argv[0]) == 0)
    {
        shellprintf(" clear dyn version\r\n");
    }
    else
    {
        memcpy(url, argv[0], strlen(argv[0]));
        shellprintf(" set dyn version:%s\r\n",url);
    }
    cfg_set_by_id(CFG_ITEM_DYN_UPDATE_VERSION, (void *)url, DYN_UPDATE_VER_SIZE, 0);
    return 0;
}

//json file(ft_dynver) compare cfg file
static unsigned int ft_dyn_variation(void)
{
    char verBuf[DYN_UPDATE_VER_SIZE + 1];
    unsigned int  dataLen = DYN_UPDATE_VER_SIZE;    
    char upTimeBuf[DYN_TIME_SIZE + 1];
    
    memset(verBuf, 0, sizeof(verBuf));
    memset(upTimeBuf, 0, sizeof(upTimeBuf));
    cfg_get_para(CFG_ITEM_DYN_UPDATE_VERSION, verBuf,  &dataLen);
    dataLen = DYN_TIME_SIZE;
    cfg_get_para(CFG_ITEM_DYN_UPDATE_TIME, upTimeBuf,  &dataLen);

    if( !ft_dynver.hasTbl )
    {
        log_o(LOG_FOTON, " cfgtbl DYN_CFG_TBL_INVALID");
        return DYN_CFG_TBL_INVALID;
    }
    
    if((dataLen==0) || (strlen(verBuf) == 0) || (strlen(upTimeBuf) == 0)){
        log_o(LOG_FOTON, " cfgtbl DYN_CFG_NEWLY_OBTAINED");
        ft_dynver.hasTbl = 0;
        return DYN_CFG_NEWLY_OBTAINED;
    }

    log_o(LOG_FOTON, " cfgtbl g_verbuf(%s), g_uptimebuf(%s) verbuf(%s), uptimebuf(%s) ", ft_dynver.verBuf, ft_dynver.upTimeBuf, verBuf, upTimeBuf );
    if( (strcmp(ft_dynver.verBuf, verBuf) == 0) && (strcmp(ft_dynver.upTimeBuf, upTimeBuf) == 0))
    {
        log_o(LOG_FOTON, " cfgtbl DYN_CFG_SAME_AS_LAST");
        return DYN_CFG_SAME_AS_LAST;
    }
    else
    {
        log_o(LOG_FOTON, " cfgtbl DYN_CFG_DIFF_SINCE_LAST");
        return DYN_CFG_DIFF_SINCE_LAST;
    } 
    return (DYN_CFG_TBL_INVALID);
}



//get info to ft_dynver from json file
int ft_dyn_checkCfgTbl(void)
{
    char verBuf[DYN_UPDATE_VER_SIZE + 1];
    char upTimeBuf[DYN_TIME_SIZE + 1];
    unsigned int  dataLen = DYN_UPDATE_VER_SIZE;
    unsigned char hasTbl = 0;
    unsigned char hasCfg = 0;
    int ret = -1;
    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "dyn emmc status error");
        return -1;
    }
    memset(verBuf, 0, sizeof(verBuf));
    cfg_get_para(CFG_ITEM_DYN_UPDATE_VERSION, verBuf,  &dataLen);
    dataLen = DYN_TIME_SIZE;
    memset(upTimeBuf, 0, sizeof(upTimeBuf));
    cfg_get_para(CFG_ITEM_DYN_UPDATE_TIME, upTimeBuf,  &dataLen);
    if(ft_dyn_cfg_valid(verBuf)){
        hasCfg = 1;
        log_o(LOG_FOTON, " cfgtbl check valid, verBuf(%s) ret=%d", verBuf, ret); 
    }else{
        hasCfg = 0;
        log_o(LOG_FOTON, " cfgtbl check invalid, V=%X ret=%d", verBuf[0], ret);
    }
    if (file_exists(DYN_TBL_SAVE_FILE)){
        hasTbl = 1;
    }else{
        hasTbl = 0;
    }
    if((hasCfg == 0)||(hasTbl == 0))
    {
        //ft_dyn_ver_set_state(FT_DYN_VER_ST_NONE);
        log_o(LOG_FOTON, "dyn del cfgtbl by %d %d",hasCfg,hasTbl);
        ft_dyn_delCfgTbl(FT_DYN_RM_BY_CFG_TALBE);
        return(0);
    }
    ret = 0;
    ft_dynver.hasTbl = 1;
    //ft_dyn_ver_set_state(FT_DYN_VER_ST_HAVE);
    memset(ft_dynver.upTimeBuf, 0, sizeof(ft_dynver.upTimeBuf));
    memset(ft_dynver.verBuf, 0, sizeof(ft_dynver.verBuf));
    memcpy(ft_dynver.verBuf,verBuf,strlen(verBuf));
    memcpy(ft_dynver.upTimeBuf,upTimeBuf,strlen(upTimeBuf));
    if(ft_dyn_loadVerTable(DYN_CFG_GET_SETUP) > 0){ //load json file
        ft_dynver.cfgTblReady = 1;
        if((0 == strncmp(ft_dynver.verBuf,resp_dynCfg_Table.dyncfgtbl.configSpecialAlarmVersion,strlen(ft_dynver.verBuf)))
            &&(0 == strncmp(ft_dynver.upTimeBuf,resp_dynCfg_Table.dyncfgtbl.updateTime,strlen(ft_dynver.upTimeBuf)))){
            ft_dynver.uploadstate = 1;      //cfg same as tablefile
        }else{      
            ft_dynver.uploadstate = 0;
        }
    }
    else{
        ft_dynver.cfgTblReady = 0;
    }
    log_o(LOG_FOTON, "dyn uploadstate=%d cfgTblReady=%d",ft_dynver.uploadstate,ft_dynver.cfgTblReady);
    return (ret);
}


static int ft_dyn_pushVerTable(const char *databuf, unsigned int vary)
{
    int ret;
    log_o(LOG_FOTON, "dy get config table:%s", databuf);
    if(vary == DYN_CFG_TBL_INVALID)
    {
        log_e(LOG_FOTON, "dyn config table is invalid!");
        return -1;
    }
    /* Parse config table */
    ret = ft_dyn_parse_response_with_cfgtbl_json(databuf, &resp_dynCfg_Table);
    log_o(LOG_FOTON, "dyn response json ret=%d",ret);
    if(ret < 0)
    {
        log_e(LOG_FOTON, "response json error!");
        return -1;
    }

   if((vary == DYN_CFG_NEWLY_OBTAINED) || (vary == DYN_CFG_DIFF_SINCE_LAST))
   {
        /* delete all hisdata in ram and emmc */
        file_delete(DYN_TBL_DOWN_FILE);
   }
    return 0;
}


int ft_dyn_loadVerTable(unsigned int vary)
{
    int ret, fd;
    int rlen = 0;
    log_o(LOG_FOTON, "dyn push cfgtbl");
    if (file_exists(DYN_TBL_SAVE_FILE))
    {
        if ((fd = open(DYN_TBL_SAVE_FILE, O_RDONLY)) >= 0)
        {
            memset(g_cfgTbl, 0, sizeof(g_cfgTbl));
            
            while (rlen < sizeof(g_cfgTbl))
            {
                if (DIAG_EMMC_OK != get_emmc_status())
                {
                    log_e(LOG_FOTON, "emmc status error");
                    
                    close(fd);
                    return -2; //formatting
                }

                ret = read(fd, g_cfgTbl + rlen, sizeof(g_cfgTbl) - rlen);
                
                if (ret < 0)
                {
                    if (EINTR == errno)
                    {
                        continue;
                    }

                    close(fd);
                    return -1;
                }

                if (ret == 0)
                {
                    break;
                }

                rlen += ret;
            }
            /* pre-check of the config file */
            if(strstr(g_cfgTbl, "alarmId") && strstr(g_cfgTbl, "alarmSignals")){
                log_o(LOG_FOTON, "dyn pushVerTabl vary=%d rlen=%d",vary,rlen);
                ft_dyn_pushVerTable(g_cfgTbl, vary);
            }else{
                log_o(LOG_FOTON, " cfg table has no 'alarmId alarmSignals', so can cap won't be started");
                rlen = 0;
            }
            close(fd);
            return rlen;
        }
    }
    return (rlen);
}

int ft_dyn_update_On1HZ(void)
{
    unsigned char onvalue = 0;
    unsigned int i = 0;
    i = sizeof(onvalue);
    if(0 == st_get(ST_ITEM_KL15_SIG, &onvalue, &i)){
        if(onvalue){
            if(ft_dyn_KL15_state != FT_KL15_ST_ENUM_ON)
                ft_dyn_KL15_state = FT_KL15_ST_ENUM_ON;
        }
        else{
            if(ft_dyn_KL15_state != FT_KL15_ST_ENUM_OFF){
                ft_dyn_KL15_state = FT_KL15_ST_ENUM_OFF;
            }
            ft_dynver.result = FT_DYN_RES_INVALID;          //need sync
            ft_dyn_ver_set_state(FT_DYN_VER_ST_UNKNOWN);
        }
    }
    return(0);
}

/*
 * _5_ dynamic event deal main
 * call per 200ms 5Hz
 */
void ft_dyn_event_deal_main(void)
{
    static uint64_t tick1HZ = 0;
    int second_flag = 0;
    int ret = 0;
	unsigned int res = 0;
    ft_dyn_cur_tickms = tm_get_time();
    if((ft_dyn_cur_tickms - tick1HZ) >= 1000)
    {        
        tick1HZ = ft_dyn_cur_tickms;
        second_flag = 1;
        ft_dyn_update_On1HZ();
    }
    if(ft_dyn_start_second < 0xFFFFFFFF){
        ft_dyn_start_second++;
    }
    if(ft_dynver.tstate < 0xFFFFFFFF)
    {
        ft_dynver.tstate ++;
    }
    switch(ft_dynver.ustate)
    {
        case FT_DYN_VER_ST_UNKNOWN:     //unknown (未知)
            if(second_flag && (ft_dyn_start_second >= DYN_START_20S)&&(ft_dyn_get_KL15_state()==FT_KL15_ST_ENUM_ON)){
                ret = ft_dyn_checkCfgTbl();
                if(ret == 0){
                    res = ft_dyn_variation();
                    if(res == DYN_CFG_TBL_INVALID){
                        ft_dyn_ver_set_state(FT_DYN_VER_ST_NONE);
                    }
                    else{
                        ft_dyn_ver_set_state(FT_DYN_VER_ST_HAVE);
                    }
                }
            }
            break;
		case FT_DYN_VER_ACK_ERROR:	    //tps ack error (tsp应答出错)
            if(ft_dynver.tstate == 1){
                if (file_exists(DYN_TBL_DOWN_FILE)){
                    file_delete(DYN_TBL_DOWN_FILE);
                }
                if(resp_dynCfg_Table.dyncfgtbl.ruleCount){
                    ft_dyn_ver_set_state(FT_DYN_VER_ST_FINIISH);
                }
            }else if(ft_dynver.tstate >= DYN_UP_FREQ_5S){
                if(ft_dynver.hasTbl){
                    ft_dyn_ver_set_state(FT_DYN_VER_ST_HAVE);
                }else{
                    ft_dyn_ver_set_state(FT_DYN_VER_ST_NONE);
                }
            }
			break;
        case FT_DYN_VER_ST_NONE:        //check no cfg at setup (上电检测无配置版本)
            if(ft_dynver.result != FT_DYN_RES_NO_CFG){
                if(second_flag){
                    ft_dyn_ver_set_state(FT_DYN_VER_ST_UP);
                    ft_dyn_upload_version(DYN_CHECK_NO_TABLE,ft_dyn_ver_cb);
                }
            }
            /*else{
                if(ft_dynver.tstate > DYN_CHECK_VIN_FREQ_5S){
                    ft_dynver.tstate = 0;
                    if(0 == memcmp(ft_getvin(),ft_dyn_cur_vin,17)){
                        log_i(LOG_FOTON, "dyn vin same");
                    }else{
                        log_i(LOG_FOTON, "dyn vin diff %d",ft_dynver.result);
                        ft_dynver.result = 0;
                    }
                }
            }*/
            break;
        case FT_DYN_VER_ST_HAVE:        //check have cfg at setup(上电检测有配置版本)
            if(second_flag){
                ft_dyn_ver_set_state(FT_DYN_VER_ST_UP);
                ft_dyn_upload_version(DYN_CHECK_HAS_TABLE,ft_dyn_ver_cb);
            }
            break;
        case FT_DYN_VER_ST_UP:          //up version at setup (上电上传版本号,无则传0)
            if(ft_dynver.tstate >= 25){
                ft_dyn_ver_set_state(FT_DYN_VER_ACK_ERROR);
            }
            break;
        case FT_DYN_VER_ST_UP_ACK:      //rx ack verson (收到版本应答)
            break;
        case FT_DYN_VER_ST_SAVE:        //save return new version(若有返回新版本则保存)
            ft_dyn_ver_set_state(FT_DYN_VER_ST_REUP);
            ft_dyn_upload_version(DYN_CHECK_HAS_DOWN_TABLE,ft_dyn_ver_cb);
            break;
        case FT_DYN_VER_ST_REUP:        //renew version if new (若有新版本则再上传新版本)
            break;
        case FT_DYN_VER_ST_REUP_ACK:    //rx ack verson (收到新版本应答)
            break;   
        case FT_DYN_VER_ST_RENEW:       //renew version and backup(更新到最新文件进行备份)
            if((strcmp(dyn_down_configSpecialAlarmVersion,ft_dynver.verBuf) == 0)&& \
                (strcmp(dyn_down_updateTime,ft_dynver.upTimeBuf) == 0))
            {
                //ft_dyn_ver_set_state(FT_DYN_VER_ST_FINIISH);
                log_o(LOG_FOTON, "dyn cfgtbl same");
            }
            //else if (file_exists(DYN_TBL_DOWN_FILE))
            {
                ret = file_copy(DYN_TBL_DOWN_FILE,DYN_TBL_SAVE_FILE);
                if(ret == 0){
                    cfg_set_by_id(CFG_ITEM_DYN_UPDATE_VERSION, (void *)dyn_down_configSpecialAlarmVersion, DYN_UPDATE_VER_SIZE, 0);
                    cfg_set_by_id(CFG_ITEM_DYN_UPDATE_TIME, (void *)dyn_down_updateTime, DYN_TIME_SIZE, 0);
                    ft_dyn_loadVerTable(DYN_CFG_DIFF_SINCE_LAST);
                }
                log_o(LOG_FOTON, "dyn cfgtbl save %d ver=%s time=%s",ret,dyn_down_configSpecialAlarmVersion,dyn_down_updateTime);
                ft_dyn_delCfgTbl(FT_DYN_RENEW_CFG);//20250107
                ft_dyn_ver_set_state(FT_DYN_VER_ST_FINIISH);
            }
            break;
        case FT_DYN_VER_ST_FINIISH:     //version deal finish (版本匹配处理完成) 
			if(ft_dyn_fill_parse_sig() == 0){
                ft_dyn_ver_set_state(FT_DYN_VER_ST_CHECK);
            }else{
                ft_dyn_ver_set_state(FT_DYN_VER_ACK_ERROR);
            }
            break;
        case FT_DYN_VER_ST_CHECK:       //event check (事件检测)
            break;
    }
}

static int ft_dyn_test(int argc, const const char **argv)
{
	uint16_t intv = 0;
    unsigned char url[256 + 1];
	if (argc != 1 || sscanf(argv[0], "%hu", &intv) != 1)
	{
		shellprintf(" usage: dyntest <intv>\r\n");
		return -1;
	}
    shellprintf("dyn test:%d\r\n",intv);
    memset(url, 0, sizeof(url));
    switch(intv)
    {
        case 0:
            cfg_set_by_id(CFG_ITEM_DYN_UPDATE_VERSION, (void *)url, DYN_UPDATE_VER_SIZE, 0);
            break;
        case 1: 
            memcpy(url, "1", strlen("1"));
            cfg_set_by_id(CFG_ITEM_DYN_UPDATE_VERSION, url, 256, 0);
            break; 
        case 2:
            cfg_set_by_id(CFG_ITEM_DYN_UPDATE_TIME, (void *)url, DYN_UPDATE_VER_SIZE, 0);
            break;
        case 3: 
            memcpy(url, "97-01-01 00:00:00", strlen("97-01-01 00:00:00"));
            cfg_set_by_id(CFG_ITEM_DYN_UPDATE_TIME, url, 256, 0);
            break; 
        case 4:
            memcpy(url, SPE_DYN_TEST_SRV, strlen(SPE_DYN_TEST_SRV));
            cfg_set_by_id(CFG_ITEM_SPE_CFG_DYN_SERVER, url, 256, 0);
            break;
        case 5:    
            ft_dyn_loadVerTable(DYN_CFG_GET_SETUP);
            break;
        case 6:
            ft_dyn_delCfgTbl(FT_DYN_RM_BY_TEST);
            break;
    }
    return 0;
}

int ft_dyn_event_init(INIT_PHASE phase)
{
    int ret = 0;
    int i = 0;
    int j = 0;
    switch (phase)
    {
		case INIT_PHASE_INSIDE:
            break;
        case INIT_PHASE_RESTORE:
			break;
        case INIT_PHASE_OUTSIDE:
            memset(&ft_dynver,0,sizeof(ft_dynver)); 
            memset(&resp_dynCfg_Table,0,sizeof(resp_dynCfg_Table));
            memset(g_cfgTbl,0,sizeof(g_cfgTbl));
            memset(&ft_dynmap,0,sizeof(ft_dynmap));
            memset(&ft_dyndbc,0,sizeof(ft_dyndbc));
            memset(&ft_dyncond,0,sizeof(ft_dyncond));
            for(i = 0; i < DYN_RULES_SIZE; i++){
                for(j = 0; j < DYN_SIGNAL_SIZE; j++){
                    ft_dynmap[i*DYN_SIGNAL_SIZE+j].canid = 0;
                    ft_dynmap[i*DYN_SIGNAL_SIZE+j].index = i*DYN_SIGNAL_SIZE+j;
                }
            }
            ret |= shell_cmd_register("dynver", ft_dyn_cmd_version, "set dyn version");
            ret |= shell_cmd_register("dyntest", ft_dyn_test, "set dyn test");
            break;
    }
    return(ret);
}

#endif //end of FOTON_DYNAMIC_EVENT 