/*
 * @Author: your name
 * @Date: 2021-10-08 20:40:00
 * @LastEditTime: 2022-04-12 11:46:08
 * @LastEditors: Please set LastEditors
 * @Description: In User Settings Edit
 * @FilePath: \ft_nek1_ota_in_tbox_app\app\interface\fota\fota_prot.h
 */

#include "../foton/foton.h"
#include "fota_upgst_dat.h"
#include "fota.h"
#include "com_app_def.h"

#define FOTA_CUST_PROT_MAJ_VER         CUSTOM_EXTENSION_MAJOR_VER
#define FOTA_CUST_PROT_RVS_VER         CUSTOM_EXTENSION_MINOR_VER

#define FOTA_CUST_MSGID_VEHI_INFO      0x879F
#define FOTA_CUST_MSGID_TASK_NTFY      0x079E
#define FOTA_CUST_MSGID_UPGST_RPT      0x8788

#define FOTA_ECU_PID_NAME              1
#define FOTA_ECU_PID_FLASH             2
#define FOTA_ECU_PID_PARTNO            3
#define FOTA_ECU_PID_SUPPLIER          4
#define FOTA_ECU_PID_HWVER             5
#define FOTA_ECU_PID_SWVER             6

#define FOTA_ECU_VER_REPORT_MAX        9216

//big-endian
typedef struct
{
    union
    {
        uint8_t rawbuf[1024];         /* raw data of packet */
        /* for frame view */
        struct
        {
            /* frame head */
            uint8_t  otatype;                     /* ota type */
            uint8_t  tmbcd[6];                    /* data report time */
            uint8_t  hmitype;                     /* hmi type */
            uint8_t  vehitype;                    /* vehi type */
            uint8_t  ecucnt;                      /* ecu cnt */
            uint8_t  ecuinf[1000];                /* user data */
        } __attribute__((packed));
    };

    int rawlen;                                   /* raw data lenght */
} fota_vehi_inf_t;

//big-endian,upside
typedef struct
{
    union
    {
        uint8_t rawbuf[1088];                     /* raw data of packet */
        /* for cust frame view */
        struct
        {
            /* frame head */
            uint8_t  time[6];                     /* data report time */
            uint8_t  flowid[3];                   /* msg flow id */
            uint8_t  majver;                      /* major version number */
            uint8_t  rvsver;                      /* revised version number */
            uint8_t  custmsgid[2];                /* custom message ID */
            uint16_t usrlen;                      /* user data len */
            uint8_t  usrdat[1024];                /* user data */
        } __attribute__((packed));
    };

    int rawlen;                                   /* raw data lenght */
} fota_pack_t;

//big-endian,downside
typedef struct
{
    uint8_t name[64];
    uint8_t partno[64];
    uint8_t supplier[64];
    uint8_t hwver[64];
    uint8_t curswver[64];
    uint8_t tarswver[64];
} fota_tsp_ecu_inf_t;

typedef struct
{
    uint8_t bucket[64];
    uint8_t req_path[256];
    uint8_t kucket[256];
    uint8_t tbox_id[128];
    uint8_t obsurl[256];
} fota_obs_addr_t;

typedef enum
{
    FOTA_TASKST_IDLE = 0,
    FOTA_TASKST_DOWN_ING = 1,
    FOTA_TASKST_DOWN_SUC = 2,
    FOTA_TASKST_WAIT_ON = 3,
    FOTA_TASKST_WAIT_AUTH = 4,
    FOTA_TASKST_CHK_PRECOND = 5,
    FOTA_TASKST_UPGRADE = 6,
} fota_task_st_t;

typedef enum 
{
    FOTA_PARAM_ID_NONE = 0,
    FOTA_PARAM_ID_OTA_CHECKSUM = 1,
    FOTA_PARAM_ID_DOWN_METHOD = 5,
    FOTA_PARAM_ID_FTP_HOST = 13, 
    FOTA_PARAM_ID_FTP_PORT = 14,
    FOTA_PARAM_ID_FTP_USER = 15,
    FOTA_PARAM_ID_FTP_PSWD = 16,
    FOTA_PARAM_ID_FTP_PATH = 17,
    FOTA_PARAM_ID_MAX,
} fota_param_id_t;
#define FOTA_PARAM_FTP_MASK  0X03E000

enum OTA_STATE
{
    OTA_ST_RCV_NTFY = 0x00,       //Received OTA notification
    OTA_ST_DOWN_ING = 0x01,       //In the download
    OTA_ST_DOWN_SUC = 0x02,       //Download successful
    OTA_ST_DOWN_FAIL = 0x03,      //Download failed
    OTA_ST_PKG_NOT_USABLE = 0x04, //Download package is not usable (verification failure, decompression failure)
    OTA_ST_HMI_NO_RSP = 0x05,     //HMI no response
    OTA_ST_HMI_CONFIRM = 0x06,    //HMI confirm the upgrade
    OTA_ST_HMI_REFUSED = 0x07,    //HMI refused to upgrade
    OTA_ST_COND_NOT_MET = 0x08,   //The upgrade condition is not met
    OTA_ST_UPG_ECU_ING = 0x09,    //Upgrade in the ECU
    OTA_ST_UPG_SUC = 0x0A,        //Upgrade successful
    OTA_ST_ROLL_SUC = 0x0B,       //Roll back the success
    OTA_ST_UPG_FAIL = 0x0C,       //Upgrade failed
    OTA_ST_PKG_VRFY_SUC = 0x0D,   //The downloaded package is verified successfully
    OTA_ST_OBS_KEY_ERR = 0x0E,    //OBS-KEY ERROR
    OTA_ST_FTP_ADDR_ERR = 0x50,   //FTP address invalid
    OTA_ST_FTP_DOWN_ERR = 0x51,   //FTP download fail
    OTA_ST_FTP_FILE_ERR = 0x52,   //FTP file invalid
    OTA_ST_TASK_CANCEL = 0xD0,    //task canceled
    OTA_ST_OBS_KEY_RCVD = 0xE0,   //OBS-KEY received
    OTA_ST_UPG_TASK_END = 0xFE,   //Upgrade Task End
    OTA_ST_INVALID = 0xFF,        //invalid
};

typedef enum
{
    FOTA_DOWN_FILE_TYPE_NONE = 0,    //none
    FOTA_DOWN_FILE_TYPE_OTA = 5,     //OTA3.0
    FOTA_DOWN_FILE_TYPE_XML = 22,    //VERSION INFO XML
} fota_task_down_file_type_t;        //down 0x079E 

typedef enum   
{
    FOTA_UP_FILE_TYPE_NONE = 0,    //none
    FOTA_UP_FILE_TYPE_OTA = 1,     //OTA3.0
    FOTA_UP_FILE_TYPE_XML = 2,     //VERSION INFO XML
} fota_task_up_file_type_t;        //up 0x8788

#define CAR_XML_VER_LEN             128
typedef struct    
{
    uint8_t  tasktype;                    /* task type,1:cancel,2:upgrade,3:issued obs,FF:invalid */
    uint8_t  filetype;                    /* file type (0x079E=>5:OTA3.0 22:XmlFile) (0x8788=>1:OTA3.0 2:XmlFile)*/
    uint8_t  time[6];                     /* data report time,BCD */
    uint8_t  tasknolen;                   /* task no length */
    uint8_t  taskno[64];                  /* task no */
    uint16_t otast;                       /* OTA status */
    uint8_t totalprog;                    /* download or upgrade total progress */
    char ftp_host[64];
    char ftp_port[8];
    char ftp_user[32];
    char ftp_pswd[32];
    char ftp_path[CAR_XML_VER_LEN];     //ftp server file path
    char ftp_fpath[256];                //tbox save file path
} fota_ftp_param_t;                     //the same as ftpreq_t

//big-endian,downside
typedef struct
{
    /**
     * 0:idle,1:downloading,2:download suc
     * 3:wait power on again,4:wait auth,5:check precondtion
     * 6:upgrade(contain upgrading|upgrade fail|rollbacking|rollback fail)
    */
    uint8_t  taskst;                      /* task state */
    // Upgrade times: one initial upgrade and three major cycles
    uint8_t  upgcnt;
    // No of upgrade requests when HMI is MP5. No more requests after 3 times. The MP5 can proactively query tasks
    uint8_t  mp5upgreqcnt;
    uint8_t  tasktype;                    /* task type,1:cancel,2:upgrade,3:issued obs,FF:invalid */
    uint8_t  filetype;                    /* file type:5:OTA3.0 */
    uint8_t  tasknolen;                   /* task no length */
    uint8_t  taskno[64];                  /* task no */
    uint8_t  chkcodelen;                  /* upgrade check code length */
    uint8_t  chkcode[64];                 /* id1,upgrade check code */
    uint8_t  url[256];                    /* id2,upgrade package download address */
    uint8_t  md5[33];                     /* id3,upgrade package md5 */
    uint8_t  md5hex[16];                  /* id3,upgrade package md5 */
    uint32_t pkgsize;                     /* id4,upgrade package */
    uint8_t  cert;                        /* id5,download mode,0:no cert,1:has cert */
    uint8_t  indate[6];                   /* id6,upgrade start and end date,start:BCD[0-2],end:BCD[3-5],(YY-MM-DD) */
    //uint8_t  obskey[256];                 /* id12,OBS-KEY,(AK;SK;ASK;) */
    uint8_t  obsak[64];                   /* id12,OBS-KEY,(AK;SK;ASK;) */
    uint8_t  obssk[64];
    uint8_t  obsask[64];
    uint8_t  ecucnt;                      /* ecuinf count */
    fota_tsp_ecu_inf_t ecuinf[FOTA_MAX_ECU];         /* id7.8.9.10.11 */
    fota_obs_addr_t obs_addr;             /* OBS parameters related to the download address */
    uint8_t  obs_key_err;                 /* OBS-key error during download */
    uint8_t  obs_key_err_try;             /* Number of retries after OBS-key error during download */
    uint64_t obs_key_err_stime;           /* OBS-key error start time during download */
} fota_upg_task_t;

//big-endian,upside
typedef struct
{
    uint8_t  filetype;                    /* file type:1:OTA3.0 */
    uint8_t  time[6];                     /* data report time,BCD */
    uint8_t  tasknolen;                   /* task no length */
    uint8_t  taskno[64];                  /* task no */
    uint16_t otast;                       /* OTA status */
    //The total progress during the rollback is fixed to the value during the upgrade
    uint8_t  totalprog;                   /* download or upgrade total progress */
    uint8_t  ecucnt[2];                   /* ecu flash count,byte0:completed,byte1:total count */
    uint8_t  ecunamelen;                  /* ecu name length */
    uint8_t  ecuname[64];                 /* ecu name */
    uint8_t  ecust;                       /* ecu status */
    uint8_t  ecuprog;                     /* current ecu upgrade progress */
    uint8_t  errcnt;                      /* error no count */
    uint8_t  errcode[UPGST_ERRCODE_SIZE];                 /* error code,7*N */
} fota_upgst_t;

extern fota_upg_task_t fota_upg_task;
extern int fota_upg_task_tsp_cancel;

extern char *fota_taskst_str_get(int st);
extern int fota_upg_task_taskst_set(int st, int show);
extern int fota_upg_task_taskst_get(void);
extern int fota_upg_task_upgcnt_add(int cnt);
extern int fota_upg_task_upgcnt_set(int cnt);
extern int fota_upg_task_upgcnt_get(void);
extern int fota_upg_task_mp5upgreqcnt_add(int cnt);
extern int fota_upg_task_mp5upgreqcnt_set(int cnt);
extern int fota_upg_task_mp5upgreqcnt_get(void);
extern int fota_upg_task_part_para_init(void);
extern int fota_upg_task_is_expired(void);
extern unsigned char  fota_get_on_sig(const char *str);
extern int fota_power_kl15_is_ok(void);
extern char *fota_get_date_str(char *date_str, int len, int *ptr_min);
extern void fota_str_to_hex(uint8_t *str, int len, uint8_t *hex);
extern void fota_hex_to_str(uint8_t *hex, int len, uint8_t *str);

extern int fota_prot_init(int phase);
extern void fota_vehi_info_rpt_trig(const char *str);
extern void fota_vehi_info_rpt_chk(void);
extern int fota_tsp_recv_proc(ft_stat_t *state, uint8_t *data, int len, int ack);
extern void fota_upgst_fail_set(fota_upgst_t *upgst);
extern void fota_upgst_fail_file_del(void);
extern void fota_upgst_fail_save(void);
extern void fota_upgst_fail_read(void);
extern int fota_upgst_data_put(fota_upgst_t *data, int (*ack_proc)(int));
extern void fota_get_bcd_time(uint8_t *buf);
extern int fota_upgst_pack_gen_put(fota_upgst_t *data, const char *func);
extern int fota_xmlst_pack_gen_put(fota_ftp_param_t *ftpst, const char *func);
extern int fota_upgrade_report(ft_stat_t *state);
