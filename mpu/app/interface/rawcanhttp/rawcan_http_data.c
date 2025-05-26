#include <dirent.h>
#include <stdint.h>
#include "rawcan_http_api.h"
#include "log.h"
#include "can_api.h"
#include "cJSON.h"
#include "dir.h"
#include "diag.h"
#include "tcom_api.h"

extern bool dev_is_time_syn(void);

static volatile uint64_t report_pack_sequence_no;                                     /* current pack sequence no */
static volatile uint64_t report_send_sequence_no;                                     /* current send sequence no */
static uint8_t package_index;                                                /* current package index */
static Raw_Can_Package_Structure Pack_Packages[RAW_CAN_PACKAGES_MAX*2];      /* Ram buffer for pack packages */
static Raw_Can_Package_Structure Emmc_Packages[RAW_CAN_PACKAGES_MAX];        /* Ram buffer for send packages */
static Can_Message_Data_Group_Data Raw_Can_data[CAN_GROUP_COUNTER_MAX];      /* CAN group information */
static Pack_Info_Structure pack_info;                                        /* CAN package information */

static uint8_t emmc_packages_havedata_flag = 0;

static volatile uint64_t http_emmc_write_seq_min;                                     /* package minimum sequence number stored in emmc  */
static volatile uint64_t http_emmc_write_seq_max;                                     /* package maximum sequence number stored in emmc */

static pthread_mutex_t pack_seqno_mutex;
static pthread_mutex_t send_seqno_mutex;
static pthread_mutex_t emmc_min_seqno_mutex;
static pthread_mutex_t emmc_max_seqno_mutex;
static pthread_mutex_t emmc_havedata_flag_mutex;

/* CANID range table for groups */
static CanID_Range_Structure canid_range_table[CAN_GROUP_COUNTER_MAX] = {
    {0x200, 0x4FF},
    {0x500, 0x57F},
    {0x580, 0x5FF},
    {0x600, 0x67F},
    {0x680, 0x6FF},
    {0x18F00000, 0xFFFFFFFF}

    // {0x400, 0x463},
    // {0x464, 0x4C7},
    // {0x4C8, 0x52B},
    // {0x52C, 0x58F},
    // {0x590, 0x5F3},
    // {0x5F4, 0x657},
    // {0x658, 0x6BB},
    // {0x6BC, 0x71F},
    // {0x720, 0x783},
    // {0x784, 0x7E7}
};

/*---------------------CANID group related functions definition---------------------*/
/******************************************************************
 function:     Element_Switch
 description:  switch two element in array
 input:        elementA       pointer to one of the element
               elementB       pointer to another element
 output:       none
 return:       0              success
               others         failed
 *******************************************************************/
static int Element_Switch(Can_Message_Data_Structure *elementA, Can_Message_Data_Structure *elementB)
{
    Can_Message_Data_Structure elementTemp;

    if((elementA == NULL) || (elementB == NULL))
    {
        log_e(LOG_RAWCANHTTP, "Element switch input error!");
        return -1;
    }

    elementTemp = *elementA;
    *elementA = *elementB;
    *elementB = elementTemp;

    return 0;
}

/******************************************************************
 function:     Group_Sort
 description:  sort the group according to canid from low to high
 input:        none
 output:       none
 return:       0              success
               others         failed
 *******************************************************************/
static int Group_Sort(void)
{
    uint8_t i, j, k, sorted;

    for(i = 0; i < CAN_GROUP_COUNTER_MAX; i++)
    {
        if(Raw_Can_data[i].canid_counter <= 0)
            continue;

        for(j = 0; j < Raw_Can_data[i].canid_counter - 1; j++)
        {
            sorted = 1;
            for(k = 0; k < Raw_Can_data[i].canid_counter - 1 - j; k ++)
            {
                if(Raw_Can_data[i].can_message[k].canid > Raw_Can_data[i].can_message[k+1].canid)
                {
                    if(Element_Switch(&(Raw_Can_data[i].can_message[k]), &(Raw_Can_data[i].can_message[k+1])) == -1)
                    {
                        log_e(LOG_RAWCANHTTP, "Sort error! return.");
                        return -1;
                    }
                    sorted = 0;
                }
            }
            if(sorted == 1)
            break;
        }
    }

    return 0;
}

/*******************************************************************
 function:     Register_Get_GroupID
 description:  get group id when register can message
 input:        canid          can id that need to register
 output:       none
 return:       nonnegative    success
               negative       failed
 *******************************************************************/
static int8_t Register_Get_GroupID(uint32_t canid)
{
    uint8_t i;

    for(i = 0; i < CAN_GROUP_COUNTER_MAX; i++)
    {
        if((canid >= canid_range_table[i].canid_min) && (canid <= canid_range_table[i].canid_max))
            return i;
    }

    return (int8_t)(-1);
}

/******************************************************************
 function:     Get_Group_ID
 description:  get group id after register
 input:        canid          can id that need to search in groups
 output:       none
 return:       nonnegative    success
               negative       failed
 *******************************************************************/
static int Get_Group_ID(uint32_t canid)
{
    uint8_t i;

    for(i = 0; i < CAN_GROUP_COUNTER_MAX; i++)
    {
        if(Raw_Can_data[i].canid_counter > 0)
        {
            if((canid >= Raw_Can_data[i].canid_min) && (canid <= Raw_Can_data[i].canid_max))
                return (int)i;
        }
    }

    return -1;
}

/******************************************************************
 function:     Get_Index_In_Group
 description:  get index in specifical group according to can id
 input:        canid          can id that need to search
               group_id       specifical group id
 output:       none
 return:       nonnegative    success
               negative       failed
 *******************************************************************/
static int Get_Index_In_Group(uint8_t group_id, uint32_t canid)
{
    uint8_t low, mid, high;

    low  = 0;
    high = Raw_Can_data[group_id].canid_counter - 1;

    while(low <= high)
    {
        mid = (low + high) / 2;

        if(canid == Raw_Can_data[group_id].can_message[mid].canid)
            return (int)mid;
        else if(canid > Raw_Can_data[group_id].can_message[mid].canid)
            low = mid + 1;
        else
            high = mid - 1;
    }

    return -1;
}

/******************************************************************
 function:     Caninfo_Register
 description:  register specifical can id in groups
 input:        caninfo        can message information that contains
                              id and sample period
 output:       none
 return:       0              success
               others         failed
 *******************************************************************/
static int Caninfo_Register(ConfigTbl_Json_Canmsg_Structure *caninfo)
{
    int8_t group_id;
    uint8_t i;
    Can_Message_Data_Structure *pNode;

    group_id = Register_Get_GroupID(caninfo->canid);

    if((group_id == -1) || (group_id >= CAN_GROUP_COUNTER_MAX))
    {
        log_e(LOG_RAWCANHTTP, "CANID:0X%08X out of range. Register fail!", caninfo->canid);
        return -1;
    }

    if(Raw_Can_data[group_id].canid_counter >= CAN_ID_COUNTER_PER_GROUP_MAX)
    {
        log_e(LOG_RAWCANHTTP, "Can id is overflow in gourp %d", group_id);
        return -1;
    }

    for(i = 0; i < Raw_Can_data[group_id].canid_counter; i++)
    {
        if(caninfo->canid == Raw_Can_data[group_id].can_message[i].canid)
        {
            log_e(LOG_RAWCANHTTP, "CANID:0X%08X repeated in group:%d",caninfo->canid, group_id);
            return -1;
        }
    }

    pNode = &Raw_Can_data[group_id].can_message[Raw_Can_data[group_id].canid_counter];
    pNode->canid = caninfo->canid;
    pNode->last_pack_time = 0;
    pNode->pack_period = caninfo->upload_period;
    pNode->index = Raw_Can_data[group_id].canid_counter;

    Raw_Can_data[group_id].canid_counter++;

    if((Raw_Can_data[group_id].canid_min == 0) || (Raw_Can_data[group_id].canid_min > caninfo->canid))
        Raw_Can_data[group_id].canid_min = caninfo->canid;

    if((Raw_Can_data[group_id].canid_max == 0) || (Raw_Can_data[group_id].canid_max < caninfo->canid))
        Raw_Can_data[group_id].canid_max = caninfo->canid;

    return 0;
}

/******************************************************************
 function:     Canid_Group_List_Deinit
 description:  deinit all registed canid in group
 input:        none
 output:       none
 return:       0              success
               others         failed
 *******************************************************************/
static int Canid_Group_List_Deinit(void)
{
    uint8_t i;

    for(i = 0; i < CAN_GROUP_COUNTER_MAX; i++)
    {
        memset(&Raw_Can_data[i], 0, sizeof(Can_Message_Data_Group_Data));
    }

    return 0;
}

/******************************************************************
 function:     Update_Canid_Group_List
 description:  update canid group list information
 input:        cfgtbl         config table information
 output:       none
 return:       0              success
               others         failed
 *******************************************************************/
int Update_Canid_Group_List(ConfigTbl_Json_Structure *cfgtbl)
{
    uint8_t i;
    uint16_t j;

    if(cfgtbl == NULL)
    {
        log_e(LOG_RAWCANHTTP, "config table is NULL");
        return -1;
    }

    Canid_Group_List_Deinit();

    for(i = 0; i < cfgtbl->can_channel_counter; i++)
    {
        for(j = 0; j < cfgtbl->can_channel[i].can_item_counter; j++)
            Caninfo_Register(&(cfgtbl->can_channel[i].can_item[j]));
    }

    Group_Sort();

    return 0;
}

/*---------------------CAN sample related functions definition---------------------*/
/************************************************************************
 function:     Package_Clear
 description:  clear package data
 input:        none
 output:       none
 return:       none
 ************************************************************************/
// static void Package_Clear(Raw_Can_Package_Structure *databuf)
// {
//     memset(databuf, 0, sizeof(Raw_Can_Package_Structure));
// }

/************************************************************************
 function:     Can_Msg_Sample_Check
 description:  get group id and group index with specific canid
 input:        canid          can id that need to search
 output:       GrpId          pointer to variable store group id
               indexInGrp     pointer to variable store index in group
 return:       0              found
               others         not found
 ************************************************************************/
static int Can_Msg_Sample_Check(uint32_t canid, uint8_t *GrpId, uint8_t *indexInGrp)
{
    int group_id, index;

    if((GrpId == NULL) || (indexInGrp == NULL))
    {
        log_e(LOG_RAWCANHTTP, "input pointer is NULL");
        return -1;
    }

    group_id = Get_Group_ID(canid);
    if((group_id < 0) || (group_id >= CAN_GROUP_COUNTER_MAX))
        return -1;
    
    index = Get_Index_In_Group(group_id, canid);
    if(index < 0)
        return -1;

    *GrpId = (uint8_t)group_id;
    *indexInGrp = (uint8_t)index;

    return 0;
}

static void CanMsg_Sample_Once(uint32_t curUptime, uint32_t lastReportUptime)
{
    uint8_t i, j;
    uint32_t time_offset;

    for(i = 0; i < CAN_GROUP_COUNTER_MAX; i++)
    {
        for(j = 0; j < Raw_Can_data[i].canid_counter; j++)
        {
            Can_Message_Data_Structure * pMsg = &Raw_Can_data[i].can_message[j];

            if(!pMsg->last_pack_time)
                pMsg->last_pack_time = lastReportUptime;
                
            if( pMsg->canid && pMsg->pack_period )
            {
                if(pMsg->msg_uptime + pack_info.upload_period /* pMsg->pack_period */ > lastReportUptime) /* to see if specific can id has timed out */
                {
                    if(curUptime >= pMsg->last_pack_time + pMsg->pack_period)
                    {                        
                        if(pack_info.json_root_init_flag == 0)
                        {
                            pack_info.pack_base_time = lastReportUptime;
                            if(Raw_CANmsg_Pack_Header_Init(&pack_info, curUptime) != 0)
                            {
                                log_e(LOG_RAWCANHTTP, "Package header init failed!");
                                return;
                            }
                        }

                        time_offset = (curUptime - pack_info.pack_base_time) * 10;
                        if(Raw_CANmsg_Data_Add_Canmsg(&pack_info, time_offset, pMsg->canid, (const char *)pMsg->msg_data) == 0)
                        {
                            pack_info.msg_counter += 1;
                        }
                        else
                        {
                            log_e(LOG_RAWCANHTTP, "add json can message failed.");
                        }
                        pMsg->last_pack_time += ((curUptime - pMsg->last_pack_time) / pMsg->pack_period) * pMsg->pack_period;
                    }
                }
                else
                {
                    pMsg->last_pack_time = lastReportUptime;
                }
            }
        }
    }
}

/******************************************************************
 function:     Raw_Can_Sample
 description:  sample raw can message
 input:        msg            raw can message structure
 output:       none
 return:       0              success
               others         failed
 *******************************************************************/
static int Raw_Can_Sample(CAN_MSG *msg)
{
    static uint32_t tMsgUptime, tMsgUptimeLast, cMsgUptime, reportUptime;
    uint8_t group_id, indexInGrp;

    if(!dev_is_time_syn())
        return -1;
        
    if(msg->type == 'T')
    {
        tMsgUptimeLast = tMsgUptime;
        tMsgUptime = msg->uptime;
        if(tMsgUptime < tMsgUptimeLast)
        {
            /* uptime maybe overflowed */
            tMsgUptime = tMsgUptimeLast = msg->uptime;
            cMsgUptime = 0;
            reportUptime = 0;
        }

        if(!reportUptime)
            reportUptime = tMsgUptime;
        
        /* do a sample */
        CanMsg_Sample_Once(tMsgUptime, reportUptime); /* The second param is last report time */
        
        /* do a report */
        if(tMsgUptime >= reportUptime + pack_info.upload_period)
        {
            if(!pack_info.json_root_init_flag)
            {
                // generate a hearbeat report
                if(pack_info.json_root_init_flag == 0)
                {
                    pack_info.pack_base_time = reportUptime;
                    if(Raw_CANmsg_Pack_Header_Init(&pack_info, tMsgUptime) != 0)
                    {
                        log_e(LOG_RAWCANHTTP, "Package header init failed!");
                        reportUptime = tMsgUptime;
                        return -1;
                    }
                }

                log_o(LOG_RAWCANHTTP, " heart beat, %u, (%u,%u,diff:%u)", pack_info.upload_period, reportUptime, tMsgUptime, tMsgUptime - reportUptime);
                reportUptime = tMsgUptime;
                return 0;
            }
            else
            {
                // generate a regular report
                log_o(LOG_RAWCANHTTP, " normal report, %u, (%u,%u,diff:%u)", pack_info.upload_period, reportUptime, tMsgUptime, tMsgUptime - reportUptime);
                reportUptime = tMsgUptime;
                return 0;
            }
        }
    }
    else if(msg->type == 'C')
    {
        if(Can_Msg_Sample_Check((msg->MsgID & 0x7FFFFFFF), &group_id, &indexInGrp) == -1)
        {
            return -1;
        }
        cMsgUptime = msg->uptime;

        /* store can frame */
        memcpy(Raw_Can_data[group_id].can_message[indexInGrp].msg_data, msg->Data, 8);
        Raw_Can_data[group_id].can_message[indexInGrp].msg_uptime = cMsgUptime;
    }
    else
    {
        // do nothing
    }

    return -1;
}

/******************************************************************
 function:     Raw_Can_Data_cb
 description:  can datain callback
 input:        event          can datain event
               arg1           can message structure(event : CAN_EVENT_DATAIN)
               arg2           can message counter
 output:       none
 return:       0              success
               others         failed
 *******************************************************************/
 static long long count1 = 0;
static long long count2 = 0;

int shell_show_count1(int argc,const char **argv)
{
    log_o(LOG_RAWCANHTTP,"count1 = %lld",count1);
    return 0;
}
int shell_set_count1(int argc,const char **argv)
{
    count1 = 0;
    return 0;
}
int shell_show_count2(int argc,const char **argv)
{
    log_o(LOG_RAWCANHTTP,"count2 = %lld",count2);
    return 0;
}
int shell_set_count2(int argc,const char **argv)
{
    count2 = 0;
    return 0;
}

int Raw_Can_Data_cb(uint32_t event, uint32_t arg1, uint32_t arg2)
{
    CAN_MSG *canmsg;
    uint32_t i;
    
    if(event == CAN_EVENT_DATAIN)
    {
        assert((int)arg2 > 0);
        canmsg = (CAN_MSG *)arg1;
        count1 += arg2;
        for(i=0; i<arg2; i++)
        {
            if(((canmsg[i].type == 'C') || (canmsg[i].type == 'T')) && (Get_Can_Acquire_Start() == 1))
            {
                count2++;
                
                if(Raw_Can_Sample(&canmsg[i]) != 0)
                {
                    continue;
                }
            }

            if((pack_info.json_root_init_flag == 1) && 
               ((canmsg[i].uptime - pack_info.pack_base_time >= pack_info.upload_period) ||
               (pack_info.msg_counter >= CAN_MESSAGE_COUNTER_PER_PACK_MAX)))
            {
                package_index = (uint8_t)(report_pack_sequence_no % (RAW_CAN_PACKAGES_MAX*2));
                if(Raw_CANmsg_Data_Pack(&pack_info, Pack_Packages[package_index].json_package) == 0)
                {
                    log_o(LOG_RAWCANHTTP, "pack message seqno:%lld", report_pack_sequence_no);
                    pack_info.msg_counter = 0;
                    Pack_Packages[package_index].datalen = strlen(Pack_Packages[package_index].json_package);
                    Pack_Packages[package_index].dataSeqNo = report_pack_sequence_no;
                    Set_Cur_Pack_Seq_No(report_pack_sequence_no + 1);
                }
            }
            
            if((Get_Can_Acquire_Start() == 0) && (pack_info.json_root_init_flag == 1))
            {
                package_index = (uint8_t)(report_pack_sequence_no % (RAW_CAN_PACKAGES_MAX*2));
                if(Raw_CANmsg_Data_Pack(&pack_info, Pack_Packages[package_index].json_package) == 0)
                {
                    log_o(LOG_RAWCANHTTP, "pack last message seqno:%lld", report_pack_sequence_no);
                    pack_info.msg_counter = 0;
                    Pack_Packages[package_index].datalen = strlen(Pack_Packages[package_index].json_package);
                    Pack_Packages[package_index].dataSeqNo = report_pack_sequence_no;
                    Set_Cur_Pack_Seq_No(report_pack_sequence_no + 1);
                }
                Raw_CANmsg_Data_Pack_destroy(&pack_info);
                Flush_All_Package_To_Emmc();
            }
        }
    }

    return 0;
}

/*---------------------Pack information related functions definition---------------------*/
/******************************************************************
 function:     Update_Pack_Info
 description:  update information for json pack
 input:        cfg_tbl        config table
 output:       none
 return:       0              success
               others         failed
 *******************************************************************/
int Pack_Info_Update(ConfigTbl_Json_Structure *cfg_tbl)
{
    if(cfg_tbl == NULL)
    {
        log_e(LOG_RAWCANHTTP, "config table is NULL!");
        return -1;
    }

    memset(&pack_info, 0, sizeof(Pack_Info_Structure));

    pack_info.upload_period = cfg_tbl->upload_period;
    strncpy(pack_info.cfg_tbl_version, cfg_tbl->tableversion, CAN_CFG_TBL_VER_NAME_MAX);
    strncpy(pack_info.cfg_tbl_update_time, cfg_tbl->updatetime, CAN_CFG_TBL_TIME_MAX);
    
    return 0;
}

/******************************************************************
 function:     Update_Pack_Info
 description:  update information for json pack
 input:        cfg_tbl        config table
 output:       none
 return:       0              success
               others         failed
 *******************************************************************/
void Pack_Info_Deninit(void)
{
    memset(&pack_info, 0, sizeof(Pack_Info_Structure));
}

/*---------------------Package sequence number related functions definition---------------------*/
/******************************************************************
 function:     Set_Pack_Seq_No
 description:  set current pack sequence no
 input:        set_number     current sequence no
 output:       none
 return:       none
 *******************************************************************/
void Set_Cur_Pack_Seq_No(uint64_t set_number)
{
    pthread_mutex_lock(&pack_seqno_mutex);
    report_pack_sequence_no = set_number;
    pthread_mutex_unlock(&pack_seqno_mutex);
}

/******************************************************************
 function:     Get_Pack_Seq_No
 description:  set current pack sequence no
 input:        none
 output:       none
 return:       nonnegative    sequence no
               others         failed
 *******************************************************************/
uint64_t Get_Cur_Pack_Seq_No(void)
{
    return report_pack_sequence_no;
}

/******************************************************************
 function:     Set_Cur_Send_Seq_No
 description:  set current pack sequence no
 input:        set_number     current sequence no
 output:       none
 return:       none
 *******************************************************************/
void Set_Cur_Send_Seq_No(uint64_t set_number)
{
    log_e(LOG_RAWCANHTTP, "set send seq to %d", set_number);
    pthread_mutex_lock(&send_seqno_mutex);
    report_send_sequence_no = set_number;
    pthread_mutex_unlock(&send_seqno_mutex);
}

/******************************************************************
 function:     Get_Cur_Send_Seq_No
 description:  set current pack sequence no
 input:        none
 output:       none
 return:       nonnegative    sequence no
               others         failed
 *******************************************************************/
uint64_t Get_Cur_Send_Seq_No(void)
{
    return report_send_sequence_no;
}

/*---------------------Storage related functions definition---------------------*/
/***************************************************************************
 function:     Comp_Seqno_With_Filename
 description:  delete package file in emmc
 input:        none
 output:       none
 return:       0              success
               others         failed
 ***************************************************************************/
// static int Comp_Seqno_With_Filename(uint64_t seqno, const char *filename)
// {
//     uint64_t seq_min, seq_max;

//     sscanf(filename, "%lld_%lld", &seq_min, &seq_max);

//     if(seqno > seq_max)
//         return 0;
//     else
//         return -1;
// }

/***************************************************************************
 function:     Delete_Packages_File_In_Emmc
 description:  delete package file in emmc if max seqno in file name 
               is smaller than the given seqno
 input:        none
 output:       none
 return:       0              success
               others         failed
 ***************************************************************************/
int Delete_Packages_File_In_Emmc(uint32_t seqno)
{
    DIR *dir;
    struct dirent *ptr;
    char abs_file_path[64];
    uint64_t seq_min, seq_max;

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_RAWCANHTTP, "emmc status error");
        return -1;
    }

    if ((dir=opendir(HTTP_DATA_EMMC_PATH)) == NULL)
    {
        perror("Open dir error...");
        return -1;
    }
 
    while ((ptr=readdir(dir)) != NULL)
    {
        if(strcmp(ptr->d_name,".")==0 || strcmp(ptr->d_name,"..")==0)
            continue;

        if(ptr->d_type == 8)
        {
            sscanf(ptr->d_name, "%lld_%lld", (long long* )&seq_min, (long long* )&seq_max);

            if(seqno > seq_max)
            {
                sprintf(abs_file_path, "%s%s",HTTP_DATA_EMMC_PATH, ptr->d_name);
                remove(abs_file_path);
                log_o(LOG_RAWCANHTTP, "Delete file:%s", abs_file_path);
                Set_Emmc_Seq_Min(seq_max + 1);
            }
            // if(Comp_Seqno_With_Filename(report_send_sequence_no, ptr->d_name) == 0)
            // {
            //     sprintf(abs_file_path, "%s%s",HTTP_DATA_EMMC_PATH, ptr->d_name);
            //     remove(abs_file_path);
            //     Set_Emmc_Seq_Min(seqno);
            // }
        }
    }

    closedir(dir);
    return 0;
}

/***************************************************************************
 function:     Delete_All_Http_File
 description:  delete all package files in emmc
 input:        none
 output:       none
 return:       0              success
               others         failed
 ***************************************************************************/
int Delete_All_Http_File(void)
{
    DIR *dir;
    struct dirent *ptr;
    char abs_file_path[64];

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -1;
    }

    if ((dir=opendir(HTTP_DATA_EMMC_PATH)) == NULL)
    {
        perror("Open dir error...");
        return -1;
    }
 
    while ((ptr=readdir(dir)) != NULL)
    {
        if(strcmp(ptr->d_name,".")==0 || strcmp(ptr->d_name,"..")==0)
            continue;

        if(ptr->d_type == 8)
        {
            sprintf(abs_file_path, "%s%s",HTTP_DATA_EMMC_PATH, ptr->d_name);
            remove(abs_file_path);
        }
    }

    closedir(dir);
    return 0;
}

/***************************************************************************
 function:     Write_Single_Package
 description:  Write 1 package to Emmc
 input:        fd             filedescript of the open file
               index          index of the ten packages
               data           pointer to the package to be written
 output:       none
 return:       0              success
               others         failed
 ***************************************************************************/
static int Write_Single_Package(int fd, uint8_t index, const Raw_Can_Package_Structure *data)
{
    int posi, size, wlen = 0, ret;
    uint8_t *buf;

    posi = index * sizeof(Raw_Can_Package_Structure);
    size = sizeof(Raw_Can_Package_Structure);

    lseek(fd, posi, SEEK_SET);

    buf = (uint8_t *)data;
    while(wlen < size)
    {
        ret = write(fd, buf + wlen, size - wlen);

        if (ret < 0)
        {
            if (EINTR == errno)
            {
                continue;
            }

            return -1;
        }

        if (ret == 0)
        {
            break;
        }

        wlen += ret;
    }

    return 0;
}
/***************************************************************************
 function:     Write_Packages_To_Emmc
 description:  Write 10 packages to Emmc as a new file
 input:        seqno          package sequence no(current pack sequence no)
               counter        packages to be writed counter
 output:       none
 return:       0              success
               others         failed
 ***************************************************************************/
int Write_Packages_To_Emmc(uint64_t seqno, uint8_t counter)
{
    int fd, i, packindex;
    char file_name[64];
    uint64_t tempseq;

    log_o(LOG_RAWCANHTTP, "start seq:%lld, counter:%d", seqno, counter);
    if((seqno != 0) && (seqno <= http_emmc_write_seq_max))
    {
        log_e(LOG_RAWCANHTTP, "http data save error:sequence number already exist!");
        return -1;
    }

    if(counter <= 0)
    {
        log_e(LOG_RAWCANHTTP, "input data counter is blow 0!");
        return -1;
    }

    if (dir_exists(HTTP_DATA_EMMC_PATH) == 0 &&
        dir_make_path(HTTP_DATA_EMMC_PATH, S_IRUSR | S_IWUSR, false) != 0)
    {
        log_e(LOG_RAWCANHTTP, "open http data path:%s fail", HTTP_DATA_EMMC_PATH);
        return -1;
    }

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_RAWCANHTTP, "emmc status error");
        return -1;
    }

    if((seqno + counter - 1) >= report_pack_sequence_no)
        sprintf(file_name, "%s%lld_%lld", HTTP_DATA_EMMC_PATH,(long long) seqno,(long long) (report_pack_sequence_no - 1));
    else
        sprintf(file_name, "%s%lld_%lld", HTTP_DATA_EMMC_PATH,(long long) seqno,(long long) (seqno + counter - 1));

    if ((fd = open(file_name , O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_RAWCANHTTP, "open http data file:%s failed!", file_name);
        return -1;
    }

    for(i = 0; i < counter; i++)
    {
        tempseq = seqno + i;
        packindex = (uint8_t)(tempseq%(RAW_CAN_PACKAGES_MAX*2));
        if(tempseq != Pack_Packages[packindex].dataSeqNo)
        {
            log_e(LOG_RAWCANHTTP, "current seqno error packindex:%d, write seq:%lld, buffer seq:%lld!",packindex, tempseq, Pack_Packages[packindex].dataSeqNo);
            if(i == 0)
                remove(file_name);
            close(fd);
            return -1;
        }
        // log_o(LOG_RAWCANHTTP, "sequence no in buffer:%lld", Pack_Packages[packindex].dataSeqNo);
        if(Write_Single_Package(fd, i, &Pack_Packages[packindex]) != 0)
        {
            log_e(LOG_RAWCANHTTP, "Write packages error, return");
            if(i == 0)
                remove(file_name);
            close(fd);
            return -1;
        }

        Set_Emmc_Seq_Max(tempseq);
    }

    close(fd);

    // if(http_emmc_write_seq_min == 0)
    //     Set_Emmc_Seq_Min(seqno);
    
    // Set_Emmc_Seq_Max(seqno + counter - 1);
    log_o(LOG_RAWCANHTTP, "Seq number max in emmc:%lld", http_emmc_write_seq_max);

    return 0;
}

/***************************************************************************
 function:     Flush_All_Package_To_Emmc
 description:  Write all packages to Emmc as a new file
 input:        seqno          package sequence no(current pack sequence no)
               counter        packages to be writed counter
 output:       none
 return:       0              success
               others         failed
 ***************************************************************************/
int Flush_All_Package_To_Emmc(void)
{
    if((report_send_sequence_no <= http_emmc_write_seq_max) && (http_emmc_write_seq_max != 0))
        Write_Packages_To_Emmc(http_emmc_write_seq_max + 1, (report_pack_sequence_no - http_emmc_write_seq_max));
    else
        Write_Packages_To_Emmc(report_send_sequence_no, (report_pack_sequence_no - report_send_sequence_no));
    // if(http_emmc_write_seq_max < report_send_sequence_no)
    //     http_emmc_write_seq_max = report_send_sequence_no - 1;

    // if(http_emmc_write_seq_max == report_pack_sequence_no)
    //     return 0;
    // else
    //     if(http_emmc_write_seq_max == 0)
    //         Write_Packages_To_Emmc(http_emmc_write_seq_max, report_pack_sequence_no);
    //     else
    //         Write_Packages_To_Emmc(http_emmc_write_seq_max + 1, (report_pack_sequence_no - http_emmc_write_seq_max - 1));
    
    return 0;
}

/***************************************************************************
 function:     Get_File_From_Seqno
 description:  compare sequence no with file name
 input:        seqno          sequence number to be compared
 output:       filename       http saved file name
 return:       0              success
               others         failed
 ***************************************************************************/
static int Get_File_From_Seqno(uint64_t seqno, const char *filename)
{
    uint64_t seq_min, seq_max;

    sscanf(filename, "%lld_%lld", (long long*)&seq_min, (long long*)&seq_max);

    if(seq_min > seq_max)
    {
        log_e(LOG_RAWCANHTTP, "file error:");
        return -1;
    }

    if((seqno >= seq_min) && (seqno <= seq_max))
        return (int)(seq_max - seq_min + 1);
    else
        return -1;
}

/***************************************************************************
 function:     Read_Single_Package
 description:  read package file from emmc to rambuffer
 input:        fd             filedescript to opened target file
               index          index of element in array file
               data           pointer to specific rambuffer
 output:       none
 return:       0              success
               others         failed
 ***************************************************************************/
static int Read_Single_Package(int fd, uint8_t index, Raw_Can_Package_Structure *data)
{
    int posi, size, rlen = 0, ret;
    uint8_t *buf;

    posi = index * sizeof(Raw_Can_Package_Structure);
    size = sizeof(Raw_Can_Package_Structure);

    lseek(fd, posi, SEEK_SET);

    buf = (uint8_t *)data;
    while(rlen < size)
    {
        ret = read(fd, buf + rlen, size - rlen);

        if (ret < 0)
        {
            if (EINTR == errno)
            {
                continue;
            }

            return -1;
        }

        if (ret == 0)
        {
            break;
        }

        rlen += ret;
    }

    return 0;
}

/***************************************************************************
 function:     Get_Packages_From_Emmc
 description:  read package file from emmc to rambuffer2
 input:        none
 output:       none
 return:       0              success
               others         failed
 ***************************************************************************/
int Get_Packages_From_Emmc(void)
{
    DIR *dir;
    struct dirent *ptr;
    uint8_t found = 0, i;
    char abs_file_path[64];
    int fd, counter;

    if (DIAG_EMMC_OK != get_emmc_status())
    {
        log_e(LOG_FOTON, "emmc status error");
        return -1;
    }

    if ((dir=opendir(HTTP_DATA_EMMC_PATH)) == NULL)
    {
        perror("Open dir error...");
        return -1;
    }
 
    while ((ptr=readdir(dir)) != NULL)
    {
        if(strcmp(ptr->d_name,".")==0 || strcmp(ptr->d_name,"..")==0)
            continue;

        if(ptr->d_type == 8)
        {
            counter = Get_File_From_Seqno(report_send_sequence_no, ptr->d_name);
            if(counter > 0)
            {
                found = 1;
                break;
            }
        }
    }

    if(found == 0)
    {
        log_e(LOG_RAWCANHTTP, "Can't find file contain send sequence number.");
        closedir(dir);
        return -1;
    }

    sprintf(abs_file_path, "%s%s", HTTP_DATA_EMMC_PATH, ptr->d_name);

    if ((fd = open(abs_file_path, O_RDONLY)) < 0)
    {
        log_e(LOG_RAWCANHTTP, "open http saved file failed");
        closedir(dir);
        return -1;
    }

    for(i = 0; i < counter; i++)
    {
        if(Read_Single_Package(fd, i, &Emmc_Packages[i]) != 0)
        {
            log_e(LOG_RAWCANHTTP, "read packages error, return");
            close(fd);
            closedir(dir);
            return -1;
        }
    }

    pthread_mutex_lock(&emmc_havedata_flag_mutex);
    emmc_packages_havedata_flag = 1;
    pthread_mutex_unlock(&emmc_havedata_flag_mutex);

    close(fd);
    closedir(dir);
    return 0;
}

/***************************************************************************
 function:     Get_One_Package
 description:  get one package from rambuffer(1/2)
 input:        seqno          send package number
               ram_type       rambuffer1/rambuffer2
 output:       databuf        databuf for package data
 return:       0              success
               others         failed
 ***************************************************************************/
int Get_One_Package_From_Ram(uint64_t seqno, Raw_Can_Package_Structure *databuf, uint8_t ram_type)
{
    uint8_t i;
    uint8_t packindex;

    if(ram_type == 0)
    {
        packindex = (uint8_t)(seqno%(RAW_CAN_PACKAGES_MAX*2));
        if( Pack_Packages[packindex].dataSeqNo != seqno )
            return -1;
        // else if(Pack_Packages[packindex].useable_flag != 1)
        //     return -1;
        else
        {
            if(Pack_Packages[packindex].datalen == 0)
                return -1;
            
            databuf->dataSeqNo = Pack_Packages[packindex].dataSeqNo;
            databuf->datalen = Pack_Packages[packindex].datalen;
            memcpy(databuf->json_package, Pack_Packages[packindex].json_package, databuf->datalen+1);
            return 0;
        }
    }
    else
    {
        for(i = 0; i < RAW_CAN_PACKAGES_MAX; i++)
        {
            if(Emmc_Packages[i].dataSeqNo == seqno)
            {
                if(Emmc_Packages[i].datalen == 0)
                    return -1;
                
                databuf->dataSeqNo = Emmc_Packages[i].dataSeqNo;
                databuf->datalen = Emmc_Packages[i].datalen;
                memcpy(databuf->json_package, Emmc_Packages[i].json_package, databuf->datalen+1);
                return 0;
            }
        }

        return -1;
    }
}
// char * Get_One_Package_From_Ram(uint64_t seqno, uint8_t ram_type)
// {
//     uint8_t i;
//     uint8_t packindex;

//     if(ram_type == 0)
//     {
//         packindex = (uint8_t)(seqno%(RAW_CAN_PACKAGES_MAX*2));
//         if( Pack_Packages[packindex].dataSeqNo != seqno )
//             return NULL;
//         // else if(Pack_Packages[packindex].useable_flag != 1)
//         //     return -1;
//         else
//             return Pack_Packages[packindex].json_package;
//     }
//     else
//     {
//         for(i = 0; i < RAW_CAN_PACKAGES_MAX; i++)
//         {
//             if(Emmc_Packages[i].dataSeqNo == seqno)
//                 return Emmc_Packages[i].json_package;
//         }

//         return NULL;
//     }
// }

/***************************************************************************
 function:     Pack_Packages_Ram_Deinit
 description:  clear all packages in Pack_Packages list
 input:        none
 output:       none
 return:       0              success
               others         failed
 ***************************************************************************/
int Pack_Packages_Ram_Deinit(void)
{
    uint8_t i;

    for(i = 0; i < (RAW_CAN_PACKAGES_MAX*2); i++)
        memset(&Pack_Packages[i], 0, sizeof(Raw_Can_Package_Structure));

    return 0;
}

/***************************************************************************
 function:     Emmc_Packages_Ram_Deinit
 description:  clear all packages in Emmc_Packages list
 input:        none
 output:       none
 return:       0              success
               others         failed
 ***************************************************************************/
int Emmc_Packages_Ram_Deinit(void)
{
    uint8_t i;

    for(i = 0; i < RAW_CAN_PACKAGES_MAX; i++)
        memset(&Emmc_Packages[i], 0, sizeof(Raw_Can_Package_Structure));
    
    pthread_mutex_lock(&emmc_havedata_flag_mutex);
    emmc_packages_havedata_flag = 0;
    pthread_mutex_unlock(&emmc_havedata_flag_mutex);
    return 0;
}

/***************************************************************************
 function:     Emmc_Packages_Ram_Refresh
 description:  clear all packages in Emmc_Packages list
 input:        none
 output:       none
 return:       0              success
               others         failed
 ***************************************************************************/
int Check_Emmc_Packages_Ram_Refresh(void)
{
    uint8_t i;

    if((report_send_sequence_no == 0) && (emmc_packages_havedata_flag == 0) )
    {
        log_o(LOG_RAWCANHTTP, "read from emmc");
        return 0;
    }

    /* current rambuffer2 not all sent */
    for(i = 0; i < RAW_CAN_PACKAGES_MAX; i++)
    {
        log_o(LOG_RAWCANHTTP, "compare seq emmc:%lld, sen seq:%lld",Emmc_Packages[i].dataSeqNo, report_send_sequence_no);
        if(Emmc_Packages[i].dataSeqNo >= report_send_sequence_no)
            return -1;
    }

    return 0;
}

/**********************************************************************************
 function:     Set_Emmc_Seq_min
 description:  set emmc stored packages minimum number
 input:        seqno          sequence number to be set to http_emmc_write_seq_min
 output:       none
 return:       none
 **********************************************************************************/
void Set_Emmc_Seq_Min(uint64_t seqno)
{
    log_e(LOG_RAWCANHTTP, "set emmc min seq to %d", seqno);
    pthread_mutex_lock(&emmc_min_seqno_mutex);
    http_emmc_write_seq_min = seqno;
    pthread_mutex_unlock(&emmc_min_seqno_mutex);
}

/**********************************************************************************
 function:     Get_Emmc_Seq_Min
 description:  get emmc stored packages minimum number
 input:        none
 output:       none
 return:       nonnegative    http_emmc_write_seq_min
               negative       failed
 **********************************************************************************/
uint64_t Get_Emmc_Seq_Min(void)
{
    return http_emmc_write_seq_min;
}

/**********************************************************************************
 function:     Set_Emmc_Seq_Max
 description:  set emmc stored packages maximum number
 input:        seqno          sequence number to be set to http_emmc_write_seq_max
 output:       none
 return:       0              success
               others         failed
 **********************************************************************************/
void Set_Emmc_Seq_Max(uint64_t seqno)
{
    pthread_mutex_lock(&emmc_max_seqno_mutex);
    http_emmc_write_seq_max = seqno;
    pthread_mutex_unlock(&emmc_max_seqno_mutex);
}

/**********************************************************************************
 function:     Get_Emmc_Seq_Max
 description:  get emmc stored packages maximum number
 input:        none
 output:       none
 return:       nonnegative    http_emmc_write_seq_max
               negative       failed
 **********************************************************************************/
uint64_t Get_Emmc_Seq_Max(void)
{
    return http_emmc_write_seq_max;
}

/**********************************************************************************
 function:     Mutex_Init_All
 description:  Init all pthread mutex
 input:        none
 output:       none
 return:       none
 **********************************************************************************/
void Mutex_Init_All(void)
{
    pthread_mutex_init(&pack_info.flag_mutex, NULL);
    pthread_mutex_init(&pack_seqno_mutex, NULL);
    pthread_mutex_init(&send_seqno_mutex, NULL);
    pthread_mutex_init(&emmc_min_seqno_mutex, NULL);
    pthread_mutex_init(&emmc_max_seqno_mutex, NULL);
    pthread_mutex_init(&emmc_havedata_flag_mutex, NULL);
}

/**********************************************************************************
 function:     find_min_seqno_in_pack_ram
 description:  get the minimum sequence number in package ram buffer
 input:        none
 output:       none
 return:       nonegative              success
               others                  failed
 **********************************************************************************/
uint64_t find_min_seqno_in_pack_ram(void)
{
    uint64_t seqno = 0;
    uint8_t i;

    seqno = Pack_Packages[0].dataSeqNo;
    for(i = 1; i < RAW_CAN_PACKAGES_MAX*2; i++)
    {
        if(seqno > Pack_Packages[i].dataSeqNo)
            seqno = Pack_Packages[i].dataSeqNo;
    }

    return seqno;
}

/**********************************************************************************
 function:     find_max_seqno_in_pack_ram
 description:  get the maximum sequence number in package ram buffer
 input:        none
 output:       none
 return:       nonegative              success
               others                  failed
 **********************************************************************************/
uint64_t find_max_seqno_in_pack_ram(void)
{
    uint64_t seqno = 0;
    uint8_t i;

    seqno = Pack_Packages[0].dataSeqNo;
    for(i = 1; i < RAW_CAN_PACKAGES_MAX*2; i++)
    {
        if(seqno < Pack_Packages[i].dataSeqNo)
            seqno = Pack_Packages[i].dataSeqNo;
    }

    return seqno;
}

/**********************************************************************************
 function:     find_min_seqno_in_emmc_ram
 description:  get the minimum sequence number in emmc ram buffer
 input:        none
 output:       none
 return:       nonegative              success
               others                  failed
 **********************************************************************************/
uint64_t find_min_seqno_in_emmc_ram(void)
{
    uint64_t seqno = 0;
    uint8_t i;

    seqno = Emmc_Packages[0].dataSeqNo;
    for(i = 1; i < RAW_CAN_PACKAGES_MAX; i++)
    {
        if(seqno > Emmc_Packages[i].dataSeqNo)
            seqno = Emmc_Packages[i].dataSeqNo;
    }

    return seqno;
}

/**********************************************************************************
 function:     find_max_seqno_in_emmc_ram
 description:  get the maximum sequence number in emmc ram buffer
 input:        none
 output:       none
 return:       nonegative              success
               others                  failed
 **********************************************************************************/
uint64_t find_max_seqno_in_emmc_ram(void)
{
    uint64_t seqno = 0;
    uint8_t i;

    seqno = Emmc_Packages[0].dataSeqNo;
    for(i = 1; i < RAW_CAN_PACKAGES_MAX; i++)
    {
        if(seqno < Emmc_Packages[i].dataSeqNo)
            seqno = Emmc_Packages[i].dataSeqNo;
    }

    return seqno;
}


/**********************************************************************************
 function:     rawcan_http_shell_printGrouplist
 description:  print current sorted CANID group information
 input:        none
 output:       none
 return:       none
 **********************************************************************************/
void rawcan_http_shell_printGrouplist(void)
{
    uint8_t i,j;

    for(i = 0; i < CAN_GROUP_COUNTER_MAX; i++)
    {
        if(Raw_Can_data[i].canid_counter > 0)
        for(j = 0; j < Raw_Can_data[i].canid_counter; j++)
        {
            shell_cmd_print("Group ID:%d, Group index:%d, CANID:0X%08X\n", i, j, Raw_Can_data[i].can_message[j].canid);
        }
        shell_cmd_print("\n");
    }

}

/**********************************************************************************
 function:     rawcan_http_shell_printpackinfo
 description:  print current pack information
 input:        none
 output:       none
 return:       none
 **********************************************************************************/
void rawcan_http_shell_printpackinfo(void)
{
    shell_cmd_print("Pack info config table version   :%s\n",pack_info.cfg_tbl_version);
    shell_cmd_print("Pack info config table updatetime:%s\n",pack_info.cfg_tbl_version);
    shell_cmd_print("Pack info upload period          :%d(ms)\n",pack_info.upload_period);
    shell_cmd_print("Pack info current basetime       :%d(ms)\n",pack_info.pack_base_time);
    shell_cmd_print("Pack info current msg counter    :%d\n",pack_info.msg_counter);
}
