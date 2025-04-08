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

#define FOTA_CUST_PROT_MAJ_VER         4
#define FOTA_CUST_PROT_RVS_VER         8

#define FOTA_CUST_MSGID_VEHI_INFO      0x879F
#define FOTA_CUST_MSGID_TASK_NTFY      0x079E
#define FOTA_CUST_MSGID_UPGST_RPT      0x8788

#define FOTA_ECU_PID_NAME              1
#define FOTA_ECU_PID_FLASH             2
#define FOTA_ECU_PID_PARTNO            3
#define FOTA_ECU_PID_SUPPLIER          4
#define FOTA_ECU_PID_HWVER             5
#define FOTA_ECU_PID_SWVER             6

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
extern int fota_upgrade_report(ft_stat_t *state);
