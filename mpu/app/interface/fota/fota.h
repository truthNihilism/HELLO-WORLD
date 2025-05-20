#ifndef __FOTA_H__
#define __FOTA_H__
#include "stdint.h"
#include "can_api.h"
#include "fota_api.h"
#include "fota_foton.h"

// 字符串化宏
#define STR_HELPER(x) #x
#define STR(x) STR_HELPER(x)

#if FOTON_FIRMWARE_AMT
#define OTA_APP_FW_VER          AMT
#elif FOTON_FIRMWARE_INTB
#define OTA_APP_FW_VER          INTB
#endif
#define OTA_APP_MAIN_VER        "OTA_EV_"STR(OTA_APP_FW_VER)"_7.0.0"
#define OTA_APP_SYS_VER 		(OTA_APP_MAIN_VER "\\" __DATE__ "\\" __TIME__)

#define FOTA_TASK_DIR           COM_SDCARD_DIR "/fota"
#define FOTA_BACK_DIR           COM_USRDATA_DIR "/fota/backup"
#define FOTA_REQ_ROOT           FOTA_TASK_DIR "/fotareq"
#define FOTA_REQ_ROOT_PKI       FOTA_TASK_DIR "/fotareqpki"
#define FOTA_REQ_FILE           FOTA_REQ_ROOT ".zip"
#define FOTA_REQ_FILE_INV       FOTA_REQ_FILE ".inv"
#define FOTA_PRECOND_FILE       FOTA_TASK_DIR "/fota_precondition_record.txt"
#define XML_BACK_BUS_FILE       FOTA_TASK_DIR "/bus_info.xml"
#define BACKUP_UPGST_FILE       FOTA_BACK_DIR "/fota_self_upgst.txt"
#define FOTA_HMI_PRI_FILE       FOTA_BACK_DIR "/Hmi_priority.txt"
#if FOTON_FIRMWARE_AMT
#define XML_BUS_FILE            "/oemapp/ota/bus_info.xml"
#elif FOTON_FIRMWARE_INTB
#define  XML_BUS_FILE           "/usrapp/current/data/image/bus_info.xml"
#endif
#define XML_CFG_BUS_FILE       "/usrapp/current/data/image/cfg_bus_info.xml"
#define XML_BACK_CFG_BUS_FILE  "/usrdata/current/data/image/cfg_bus_info.xml"
#define XML_CFG_BUS_DOWN       "/usrdata/current/data/image/cfg_bus_info_down.xml"

typedef enum
{
    XML_BUS_FILE_INTER = 0,
    XML_BUS_FILE_CFG = 1,
} FOTA_XML_BUS_FILE_TYPE;

#define FOTA_MAX_BUS        5
#define FOTA_MAX_ECU        64
#define FOTA_MAX_REL_VER    4
#define FOTA_MAX_KEY_PAR    4
#define FOTA_MAX_CON_PAR    8
#define FOTA_MAX_ECUNAME    16


#define NRC_DOWNLOAD_AUTHENTICATTION_FAIL  0x0201
#define NRC_DOWNLOAD_INTRRUPTED            0x0202
#define NRC_DOWNLOAD_DO_NOT_LINK           0x0203
#define NRC_DOWNLOAD_TIMOUT                0x0204

#define NRC_PKG_CHECK_FAIL                0x0211
#define NRC_PKG_UNZIP_FAIL                0x0212
#define NRC_PKG_ECU_INFO_DISACCORD        0x0213
#define NRC_PKG_ECU_INFO_UNEXPECTED       0x0214

#define NRC_HMI_NO_RESPONSE               0x0221
#define NRC_HMI_INTRRUPTED                0x0222
#define NRC_HMI_INVALID                   0x0223
#define NRC_HMI_EXCEED_LIMIT              0x0224
#define NRC_CONDITION_ON                  0x0231
#define NRC_CONDITION_HANDBRAKE           0x0232
#define NRC_CONDITION_SPEED               0x0233
#define NRC_CONDITION_REVOLUTION          0x0234
#define NRC_CONDITION_GEAR                0x0235
#define NRC_CONDITION_BATT                0x0235
#define NRC_ECU_NOACK                     0x0241
#define NRC_OBS_NOCHECK_KEY               0x0242
#define NRC_OBS_KEY_EXPIRE                0x0243
#define NRC_OBS_DATA_EXPIRE               0x0244
#define NRC_ECU_NO_CORRESPONED            0x0250
#define NRC_VERSION_NOMATCH               0x0251
#define UD_IMG_SEG_MAX 128
#define UD_IMG_SIZE_MAX 4096    /* unit: KB */

#define UD_IMG_TEMPFILE_PATH_MAX 260
#define UD_IMG_TEMPFILE_SUFFIX  ".tmp"

typedef enum
{
    FOTA_OTA_UI_IC = 0,
    FOTA_OTA_UI_MP5 = 1,
    FOTA_OTA_UI_VDR = 2,
    FOTA_OTA_UI_RSV = 3,
} FOTA_OTA_UI_T;

typedef enum
{
    FOTA_HMI2TSP_VDR = 0,
    FOTA_HMI2TSP_IC = 1,
    FOTA_HMI2TSP_MP5 = 2,
    FOTA_HMI2TSP_NOHMO = 3,
    FOTA_HMI2TSP_ACCPEDAL = 4,
    FOTA_HMI2TSP_RSV = 0xFF,
} FOTA_HMI2TSP_T;

/**
 * tbox send upg req,condition state,progress...,CAN ID
*/
typedef enum
{
    HMI_TBOX_OTA_ID_M4 = 0x18FFDE4A,
    HMI_TBOX_OTA_ID_K1V1 = 0x3A5,
} FOTA_HMI_TBOX_OTA_CAN_ID;

/**
 * Authorization Upgrade Feedback
 * The UI feedback when the upgrade conditions are not met
 * Upgrade Task Query
*/
typedef enum
{
    HMI_FEEDBACK_ID_M4_MP5 = 0x18FFDF97,
    HMI_FEEDBACK_ID_M4_IC = 0x18FFDF17,
    HMI_FEEDBACK_ID_M4_VDR = 0x18FFDF4A,
    HMI_FEEDBACK_ID_M4_BRAKE = 0x210, //MotorolaLSB 15|8;byte1
    HMI_FEEDBACK_ID_K1V1_MP5 = 0x3A7,
    HMI_FEEDBACK_ID_K1V1_IC = 0x3A2,
    HMI_FEEDBACK_ID_K1V1_VDR = 0x3A9,
    HMI_FEEDBACK_ID_K1V1_BRAKE = 0x210, //MotorolaLSB 15|8;byte1
} FOTA_HMI_FEEDBACK_CAN_ID;

typedef enum
{
    HMI_SPRT_ID_M4_MP5 = 0x18FF3197,
    HMI_SPRT_ID_M4_IC = 0x18FF0917,
    HMI_SPRT_ID_M4_VDR = 0x18FFFB4A,
    HMI_SPRT_ID_M4_BRAKE = 0x210,
    HMI_SPRT_ID_K1V1_MP5 = 0x5A5,
    HMI_SPRT_ID_K1V1_IC = 0x5A7,
    HMI_SPRT_ID_K1V1_VDR = 0x5A9,
    HMI_SPRT_ID_K1V1_BRAKE = 0x210,
} FOTA_HMI_SUPPORT_CAN_ID;

typedef enum
{
    CURL_EVT_OK = 0,
    CURL_EVT_PCT,
    CURL_EVT_PCT_SUSPEND,
    CURL_EVT_FAIL_RETRY,
    CURL_EVT_FAIL_NO,
    CURL_EVT_FAIL_LFPATH,
    CURL_EVT_FAIL_INF,
    CURL_EVT_FAIL_END,
    CURL_EVT_FAIL_OBS_KEY,
    CURL_EVT_APP_TASK_CLEAN,
    CURL_EVT_MAX,
} fota_curl_rst_t;

typedef enum
{
    FOTA_DOWN_IDLE = 0,
    FOTA_DOWN_ING,
    FOTA_DOWN_SUCCEED,
    FOTA_DOWN_OBS_KEY_ERR,
    FOTA_DOWN_RETRY,
    FOTA_DOWN_FAILED,
} fota_down_st_t;

typedef struct
{
    uint8_t  task_used;
    /* 0:idle 1:downloading 2:download succeed 3:download failed */
    uint8_t  dload_st;
    uint8_t  isrange;
    uint8_t  dload_prog;
    uint8_t  tmp_prog;
    uint8_t  delay;
    uint8_t  md5[16];
    char tsp_file_path[256];
    char tbox_file_path[256];
} fota_file_t;

extern void task_file_delete(void);
extern int fota_upg_task_abort(int iscancel, const char *str);
extern int fota_upg_cb(int evt, int par);
extern int fota_upg_prog(void);
extern int fota_upg_prog_reset(void);
extern int fota_file_down_para_init(void);
extern int fota_file_down_task_reset(void);
extern int fota_file_down_task_set(int isrange, const char *func);
extern int fota_file_down_task_poweron_chk(void);
extern int fota_file_down_task_is_busy(void);
extern int fota_file_down_task_is_cancel(void);
extern int fota_file_down_task_cancel(void);
extern int fota_file_down_obs_key_err_reset(int cleantry);
/********************************for down callback called********************************/
extern void fota_file_down_obs_key_err(int arg1);
/********************************for down callback called********************************/
extern int fota_task_dir_make(void);
extern int fota_task_pkg_del(void);
extern int fota_curl_get_auth(char *auth, char *date);
extern int fota_file_down_chk(void);
extern int obs_curl_down_test(int argc, const char **argv);
extern int obs_key_set(int argc, const char **argv);
extern int fota_task_cancel_tst(int argc, const char **argv);
extern int fota_file_down_info(int argc, const char **argv);

extern int ft_uds_did_get_vin(unsigned char *did, unsigned int len);
extern int ft_uds_did_get_terminal_sn(unsigned char *did, unsigned int len);
extern int ft_uds_did_get_vehicle_type(unsigned char *did, unsigned int len);

/* Max. sections in image */
#define IMAGE_MAX_SECT  128
/* Max. image size, in KB */
#define IMAGE_MAX_SIZE  1024*8

#define FOR_EACH_IMGSECT(sect, pImg, cond) \
    for (sect = (pImg)->segs; (cond) && sect->size && sect < (pImg)->segs + IMAGE_MAX_SECT; sect++)

typedef struct
{
    uint32_t base;
    uint32_t size;
    uint8_t *data;
} img_sect_t;

typedef struct
{
    img_sect_t sect[IMAGE_MAX_SECT];    
    uint8_t buff[IMAGE_MAX_SIZE * 1024];
} fota_img_t;

typedef struct
{
    uint32_t base;
    uint32_t size;
    uint32_t offset;
}ud_ImgSegLtf_t;

typedef struct
{
    ud_ImgSegLtf_t segs[UD_IMG_SEG_MAX];    
    char tmpfpath[UD_IMG_TEMPFILE_PATH_MAX];
    uint32_t crc32;
}ud_ImgLtf_t;        /*Image "Load To File"*/




typedef struct
{
    char name[FOTA_MAX_ECUNAME];
    int  pid;
    int  rid;
} ecu_inf_t;

typedef struct
{
    int port;
    int baud;
    int fid;    
    ecu_inf_t ecu[FOTA_MAX_ECU];    
} bus_inf_t;

typedef struct
{
    int pid;           // 物理ID
    int rid;           // 响应ID
    int fid;           // 功能ID
    int port;          // CAN通道
    int partno_did;    // 零部件号DID
    int name_did;      // ECU名称DID
    int supply_did;    // 供应商编号DID
    int system_hw_did; // 主机厂硬件版本号DID
    int system_sw_did; // 主机厂软件版本号DID
    int vendor_hw_did; // 供应商硬件版本号DID
    int vendor_sw_did; // 供应商软件版本号DID
} item_info_t;

typedef struct
{
    int port;
    int baud;
    int fid;
    int pid;
    int rid;
} ecu_uds_inf_t;

typedef struct _fota_ver fota_ver_t;
typedef struct _fota_ecu fota_ecu_t;
typedef struct _fota     fota_t;

struct _fota_ver
{
    char ver[32];
    char fpath[128];
    int  (*img_load)(const char *fpath, ud_ImgLtf_t *pImg, ...);
    int  (*img_calc)(const char *fpath);
    uint32_t img_attr;
    fota_ecu_t *ecu;
};

struct _fota_ecu
{
    char name[FOTA_MAX_ECUNAME];
    char oem_name[32];
    char supplyid[32];
    char hw_ver[32];
    char partno[32];
    fota_ver_t src; //Original version used rollback
    fota_ver_t tar; //target version used update
    fota_ver_t rel[FOTA_MAX_REL_VER]; //related version used update
    fota_ver_t drv; //driver file used update(rollback maybe used)
    ecu_uds_inf_t uds_id;
    int  key_par[FOTA_MAX_KEY_PAR];
    int  key_lvl;    
    fota_t *fota;
    int  rback;
	char upgtime[2];
    int upgtype;
};

struct _fota
{
    char name[32];
    char vehi[32];
    char desc[32];
    char ver[32];
    char root[256];
    int  (*callback)(int evt, int par);
    int  (*security)(uint8_t *seed, int *par, uint8_t *key, int ksz,char select_ecu);
    int  (*erase)(uint32_t base, int size,char select_ecu);
    int  (*check[3])(char select_ecu);    
    int  (*hwver)(uint8_t *buff, int size, int system_did, int vendor_did);
    int  (*swver)(uint8_t *buff, int size, int system_did, int vendor_did);
    const char* (*verstr)(uint8_t *buff, int size);
    int  curr, total,hex_size[FOTA_MAX_ECU];
    bus_inf_t  bus[FOTA_MAX_BUS];
    int ecu_cnt;
    fota_ecu_t ecu[FOTA_MAX_ECU];
    item_info_t item[FOTA_MAX_ECU];
};
#if 1
typedef struct 
{
    /**
     * conditions required for the upgrade;numerical range:1--8,set from xml
     * 1:car speed;2:P gear;3:disconnect high vol;4:not chargeing
     * 5:handbradk ON;6:engine speed;7:KL15 is ON;8:battery voltage normal
    */
    unsigned char  u8Number;
}FOTA_PRECONDITION_INFO;
#endif

extern fota_hmi_priority_t fota_hmi_priority;
extern uint32_t fota_vehi_type;
extern uint8_t  fota_ota_ui_type;
extern uint8_t  fota_hmi_type_to_tsp;

extern void fota_hmi_can_st_last_reset(void);
extern int fota_hu_run(void);

extern int fota_load(char *root, fota_t *fota);
extern void fota_show(fota_t *fota);
extern void fota_show_bus(fota_t *fota);
extern void fota_show_item(fota_t *fota);
extern int fota_excute(fota_t *fota, int (*cb)(int, int));
extern int fota_excute_continue(fota_t *fota);
extern void fota_set_tbox_precent(fota_t *fota, int progress, int total);

extern int fota_uds_rsrc_req(int tmo);
extern int fota_uds_rsrc_rls(void);
extern int fota_uds_open(int port, uint32_t fid, uint32_t rid, uint32_t pid, uint8_t FillValue);
extern int fota_uds_open_check(void);
extern void fota_uds_close(void);
extern int fota_uds_request(int bc, int sid, int sub, uint8_t *data, int len, int timeout);
extern int fota_uds_result(uint8_t *buf, int siz);
extern int fota_uds_req_download(uint32_t base, int size,char select_ecu);
extern int fota_uds_trans_data(uint8_t *data, int size);
extern int fota_uds_trans_data_file(FILE *pDataFile, uint32_t Offset, int size);
extern int fota_uds_trans_data_0xFF(int size);

extern int fota_uds_trans_exit(void);

extern int fota_calc_bin(const char *fpath);
extern int fota_calc_s19(const char *fpath);
extern int fota_calc_hex(const char *fpath);
extern int fota_load_bin(const char *fpath, fota_img_t *img, uint32_t base);
extern int fota_load_s19(const char *fpath, fota_img_t *img, int wsize);
extern int32_t ud_Img_LoadS19ToFile(const char *fpath, ud_ImgLtf_t *img, uint8_t wsize);

extern int fota_load_hex(const char *fpath, fota_img_t *img);
extern int32_t ud_Img_LoadHexToFile(const char *fpath, ud_ImgLtf_t *img);

extern void fota_show_img(ud_ImgLtf_t *pImg, int cnt);
extern int fota_load_bus(bus_inf_t *bus);
extern int fota_load_fota_bus(item_info_t *ecu_info);

/********************************for sign verify called********************************/
extern int fota_sha256(const char *path, uint8_t *sha256hex);
extern int fota_sign_verify(const char *signpath, uint8_t *pkgsha256hex);
extern int fota_pkg_sign_verify(const char *signpath, const char *pkgpath);
extern int fota_dir_file_read(const char *path, char *tbl, int tblsz, int tblno);
extern int fota_upgpkg_sign_file_find(const char *path, char *pkg, char *sign);
extern int fota_pkg_pki_verify(const char *path, char *pkgpath);

extern int fota_sha256_test(int argc, const char **argv);
extern int fota_sign_load(int argc, const char **argv);
extern int fota_dfr_test(int argc, const char **argv);

extern int fota_sign_verify_init(void);
/********************************for sign verify called********************************/

#endif
