#ifndef __RAWCAN_HTTP_API_H__
#define __RAWCAN_HTTP_API_H__
#include <stdint.h>
#include <pthread.h>
#include "mid_def.h"
#include "init.h"
#include "cJSON.h"

#define ENABLE_RAWCAN        (0)
#define HTTP_DATA_EMMC_PATH  COM_SDCARD_DIR"/http/"

/*Platform------------------------------------------------------------------------->>>TBox*/
/***********Configure table Json related data structure definition start*******************/
#define CAN_CHANNEL_MAX                  (2)             /* CAN channel number */
#define CAN_ITEM_COUNTER_MAX             (500)           /* CAN message max number per channel */
#define CAN_CFG_TBL_VER_NAME_MAX         (64)            /* Config table version name max length */
#define CAN_CFG_TBL_TIME_MAX             (32)            /* Config table update time string length */
#define CAN_MESSAGE_DATA_MAX             (16)            /* CAN data hex to string length */
#define CAN_MESSAGE_UPLOAD_ONCE_MAX      (1024)          /* CAN message reported max counter once */
#define CAN_MESSAGE_COUNTER_PER_PACK_MAX (1200)          /* CAN message max counter per package */

#define CAN_ID_COUNTER_PER_GROUP_MAX     (100)           /* CAN message counter per group */
#define CAN_GROUP_COUNTER_MAX            (6)             /* Max number of group */

#define RAW_CAN_PACKAGES_MAX             (10)            /* Raw can json packages max counter */
#define RAW_CAN_JSON_DATA_LENGTH_MAX     (100 * 1024)    /* Max length for each package */

#define CAN_PACKGES_PER_FILE             (10)            /* Packages in one file */

typedef enum{
    VARY_NEWLY_OBTAINED,
    VARY_DIFF_SINCELAST,
    VARY_SAME_ASLAST,
    VARY_TBL_INVALID
} VER_TBL_VARIATION;

/* CAN message structure definition */
typedef struct{
    uint32_t               canid;           /* CANID need upload */
    uint32_t               upload_period;   /* CAN message upload period */
} ConfigTbl_Json_Canmsg_Structure;

/* CAN channel structure definition */
typedef struct{
    uint8_t                          canport;                         /* CAN port NO. */
    uint16_t                         can_item_counter;                /* total message counter in current can port */
    ConfigTbl_Json_Canmsg_Structure  can_item[CAN_ITEM_COUNTER_MAX];  /* message structure */
} ConfigTbl_Json_Canchannel_Structure;

/* CAN upload config table structure definition */
typedef struct{
    char                                  tableversion[CAN_CFG_TBL_VER_NAME_MAX];         /* Config table version */
    char                                  updatetime[CAN_CFG_TBL_TIME_MAX];               /* Config table updatetime string */
    uint32_t                              upload_period;                                  /* Config table upload period */
    uint8_t                               can_channel_counter;                            /* Total CAN channel counter */
    ConfigTbl_Json_Canchannel_Structure   can_channel[CAN_CHANNEL_MAX];                   /* Config table can channel structure */
} ConfigTbl_Json_Structure;
/*************Configure table Json related data structure definition end*******************/

/***********Platform response data Json related data structure definition start*******************/
typedef struct{
    uint8_t               result;                             /* Response code */
} Response_Json_Structure;
/*************Platform response data Json related data structure definition end*******************/

/***********Platform response with config table data Json related data structure definition start*******************/
typedef struct{
    uint8_t                     result;                       /* Response code */
    ConfigTbl_Json_Structure    cfgtbl;                       /* Config table structure */
} Response_With_Cfgtbl_Json_Structure;
/*************Platform response with config table data Json related data structure definition end*******************/



/*TBox------------------------------------------------------------------------->>>Platform*/
/***********Report config info Json related data structure definition start*******************/
/* Report config information data structure */
typedef struct{
    char              tableversion[CAN_CFG_TBL_VER_NAME_MAX];         /* Config table version */
    char              updatetime[CAN_CFG_TBL_TIME_MAX];               /* Config table updatetime string */
} Report_Version_Info_Structure;
/*************Report config info Json related data structure definition end*******************/

/***********Report data Json related data structure definition start*******************/
// typedef struct{
//     uint32_t                       timeoffset;                       /* Time offset from acquisition date time ms */
//     uint32_t                       canid;                            /* TBox received CANID need report */
// //    char                           candata[CAN_MESSAGE_DATA_MAX];    /* CAN message data hex to string without 0x prefix */
// } Can_Message_Data_Structure;

// typedef struct{
//     char                          acquisitiondatetime[CAN_CFG_TBL_TIME_MAX];    /* Time string start acquisite can message */
//     char                          tableversion[CAN_CFG_TBL_VER_NAME_MAX];       /* Config table version */
//     char                          updatetime[CAN_CFG_TBL_TIME_MAX];             /* Config table updatetime string */
//     uint8_t                       msg_counter;                                  /* Report total message counter */
//     Can_Message_Data_Structure    canmsg[CAN_MESSAGE_UPLOAD_ONCE_MAX];          /* Report can message */
// } Can_Message_Report_Data_Structure;
/************Report data Json related data structure definition end********************/



/***********Internal can message data structure definition start*******************/
typedef struct{
    uint32_t                      canid;                                    /* CAN Message ID */
    uint32_t                      last_pack_time;                           /* last report pack time */
    uint32_t                      pack_period;                              /* pack period */
    uint8_t                       index;                                    /* CANID index in current group */
//    uint8_t                       useable_flag;                             /* Set to 1 if reveive current id's can message */
//    uint8_t                       msg_data[8];                              /* CAN message data */
} Can_Message_Data_Structure;

typedef struct{
    int8_t                        group_id;                                     /* CANID sort group id */
    uint32_t                      canid_min;                                    /* The minimum canid in current group */
    uint32_t                      canid_max;                                    /* The maximum canid in current group */
    uint32_t                      canid_counter;                                /* Total can message counter in current group */
    Can_Message_Data_Structure    can_message[CAN_ID_COUNTER_PER_GROUP_MAX];    /* Can message in current group */
} Can_Message_Data_Group_Data;

typedef struct{
    uint32_t                      canid_min;                                     /* CANID range minimum canid */
    uint32_t                      canid_max;                                     /* CANID range maximum canid */
} CanID_Range_Structure;
/*************Internal can message data structure definition end*******************/

/*******************************Packed data structure definition start****************************************/
typedef struct{
//    uint8_t                       useable_flag;                                 /* useable flag 1-ready   0-not ready*/
    uint64_t                      dataSeqNo;                                    /* package sequence no */
    uint32_t                      datalen;                                      /* package buffer data length */
    char                          json_package[RAW_CAN_JSON_DATA_LENGTH_MAX];   /* buffer for json package */
} Raw_Can_Package_Structure;

typedef struct{
    pthread_mutex_t               flag_mutex;                                   /* mutex for json root init flag */
    uint8_t                       json_root_init_flag;                          /* pack json root pointer init flag */
    uint32_t                      pack_base_time;                               /* start pack as base time */
    uint32_t                      upload_period;                                /* report period */
    uint32_t                      msg_counter;                                  /* total messages in current package */
    char                          cfg_tbl_update_time[CAN_CFG_TBL_TIME_MAX];    /* config table update time */
    char                          cfg_tbl_version[CAN_CFG_TBL_VER_NAME_MAX];    /* config table version */
    cJSON                         *root, *item_array;                           /* json root and array pointer */
} Pack_Info_Structure;
/********************************Packed data structure definition end*****************************************/


/* Related functions definition */

/* Platform response json file parse functions definition */
extern int parse_response_json(const char *databuf, Response_Json_Structure *response);
extern int parse_response_with_cfgtbl_json(const char *databuf, Response_With_Cfgtbl_Json_Structure *reswithcfg);

/* TBox report json file pack functions definition */
extern int Version_Info_Pack(char *databuf, const char *version, const char *updatetime);
extern int Raw_CANmsg_Data_Add_Canmsg(Pack_Info_Structure *pack_info, uint32_t timeoffset, uint32_t canid, const char *candata);
extern int Raw_CANmsg_Data_Pack(Pack_Info_Structure *pack_info, char *databuf);
extern int Raw_CANmsg_Pack_Header_Init(Pack_Info_Structure *pack_info, uint32_t basetime);
extern int Raw_CANmsg_Data_Pack_destroy(Pack_Info_Structure *pack_info);

/* Raw can sample start/stop related functions definition */
extern void startCanCap(void);
extern void stopCanCap(void);
extern int pushVerTable(const char *databuf, VER_TBL_VARIATION vary);
extern int delOneShot(uint64_t delSeqNo);
extern int getOneShot(char **databuffer, uint64_t *packSeqNo);
extern uint8_t Get_Can_Acquire_Start(void);

/* Pack package sequence number related functions definition */
extern void Set_Cur_Pack_Seq_No(uint64_t set_number);
extern uint64_t Get_Cur_Pack_Seq_No(void);

/* Send package sequence number related functions definition */
extern void Set_Cur_Send_Seq_No(uint64_t set_number);
extern uint64_t Get_Cur_Send_Seq_No(void);

/* Storage related functions definition */
extern int Delete_Packages_File_In_Emmc(uint32_t seqno);
extern int Delete_All_Http_File(void);
extern int Write_Packages_To_Emmc(uint64_t seqno, uint8_t counter);
extern int Flush_All_Package_To_Emmc(void);
extern int Get_Packages_From_Emmc(void);
extern void Set_Emmc_Seq_Min(uint64_t seqno);
extern uint64_t Get_Emmc_Seq_Min(void);
extern void Set_Emmc_Seq_Max(uint64_t seqno);
extern uint64_t Get_Emmc_Seq_Max(void);
extern int Check_Emmc_Packages_Ram_Refresh(void);

/* Ram buffer related functions definition */
extern int Get_One_Package_From_Ram(uint64_t seqno, Raw_Can_Package_Structure *databuf, uint8_t ram_type);
// extern char * Get_One_Package_From_Ram(uint64_t seqno, uint8_t ram_type);
extern int Pack_Packages_Ram_Deinit(void);
extern int Emmc_Packages_Ram_Deinit(void);

/* Pack information related functions definition */
extern void Pack_Info_Deninit(void);
extern int Pack_Info_Update(ConfigTbl_Json_Structure *cfg_tbl);

extern void Mutex_Init_All(void);

extern uint64_t find_min_seqno_in_pack_ram(void);
extern uint64_t find_max_seqno_in_pack_ram(void);
extern uint64_t find_min_seqno_in_emmc_ram(void);
extern uint64_t find_max_seqno_in_emmc_ram(void);

/* CANID group related functions definition */
extern int Update_Canid_Group_List(ConfigTbl_Json_Structure *cfgtbl);

/* Can data in callback function */
extern int Raw_Can_Data_cb(uint32_t event, uint32_t arg1, uint32_t arg2);

/* pthread related functions definition */
extern int rawcan_http_init(INIT_PHASE phase);
extern int rawcan_http_run(void);

/* Debug related functions definition */
extern void rawcan_http_shell_printGrouplist(void);
extern void rawcan_http_shell_printpackinfo(void);

#endif /* __RAWCAN_HTTP_API_H__ */
