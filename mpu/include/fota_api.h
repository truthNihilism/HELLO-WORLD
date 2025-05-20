#ifndef __FOTA_API_H
#define __FOTA_API_H
#include <stdint.h>
/*
enum
{
    FOTA_EVENT_FINISH,
    FOTA_EVENT_PROCESS,
    FOTA_EVENT_ERROR,
};
*/

enum
{
    FOTA_EVENT_FINISH,
    FOTA_EVENT_UPGFAIL,
    FOTA_EVENT_WAIT_DOWN,
    FOTA_EVENT_DOWN_FINISH,
    FOTA_EVENT_WAIT_PROG,
    FOTA_EVENT_DOWNING,
    FOTA_EVENT_DOWN_FAIL,
    FOTA_EVENT_PRECONDITION_FAIL,
    FOTA_EVENT_PROGING,
    FOTA_EVENT_DECRYPT_FAIL,
    FOTA_EVENT_ROLLFAIL,
    FOTA_EVENT_PROCESS,
    FOTA_EVENT_ERROR,
    FOTA_EVENT_MAX,
       
};

enum
{
    FOTA_STAT_NOREQ,
    FOTA_STAT_DOWNLOAD,
    FOTA_STAT_UPGRADE,
    FOTA_STAT_FINISH,
};


typedef struct
{
    char name[64];
    char supplier[64];
    char partno[64];
    char swver[64];
    char hwver[64];
} foton_ecu_info_t;


//aodpc 扩展了枚举类型
typedef enum
{
    FOTA_STATUS_IDLE = 1,
	FOTA_STATUS_REQ,
    FOTA_STATUS_REQ_WAIT_RSP,
	FOTA_STATUS_REQ_ACK,
	FOTA_STATUS_REQ_NACK,
	FOTA_STATUS_REQ_TIMEOUT,
	FOTA_STATUS_PRECONDITON_CHECK,
    FOTA_STATUS_PRECONDITON_CHECK_SUCCESS,
	FOTA_STATUS_PRECONDITON_CHECK_FAIL,
	FOTA_STATUS_PRECONDITON_CHECK_AGAIN,
    FOTA_STATUS_UPGRADE_CONTINUE,
	FOTA_STATUS_UPGRADE_START,
	FOTA_STATUS_UPGRADE_SUCCESS,
	FOTA_STATUS_ROLLBACK_SUCCESS,
	FOTA_STATUS_ROLLBACK_FAIL,
	FOTA_STATUS_QUERY_FEEDBACK,
	FOTA_STATUS_UPGRADE_FAILED_END,
}FOTA_STATUS_CAN;

typedef enum
{
    FOTA_STATUS_REPORT_IDLE,
	FOTA_STATUS_REPORT_OTATASK,
	FOTA_STATUS_REPORT_DOWNING,
	FOTA_STATUS_REPORT_DOWN_FINSH,
	FOTA_STATUS_REPORT_DOWN_FAIL,
	FOTA_STATUS_REPORT_CHECK_UNZIP_FAIL,
	FOTA_STATUS_REPORT_HMI_TIMEOUT,
	FOTA_STATUS_REPORT_HMI_CONFIRM,
	FOTA_STATUS_REPORT_HMI_DISCONFIRM,
	FOTA_STATUS_REPORT_PRECONDITION,
	FOTA_STATUS_REPORT_UPGRADEING,
	FOTA_STATUS_REPORT_UPGRADE_SUCCESS,
	FOTA_STATUS_REPORT_ROLLBACK_SUCCESS,
	FOTA_STATUS_REPORT_ROLLBACK_FAIL,
	FOTA_STATUS_REPORT_MD5_OK,
	FOTA_STATUS_REPORT_BOSKEY_FAIL,
	FOTA_STATUS_REPORT_UPGRADE_FAILED,
	FOTA_STATUS_REPORT_TASK_FINISH,
}FOTA_STATUS_REPORT;

extern FOTA_STATUS_CAN fota_status_can_manager;

typedef struct
{
	unsigned char AK[256];
	unsigned char SK[256];
	unsigned char ASK[256];
}OBS_KEY;
typedef struct
{
	unsigned char bucket[64];
	unsigned char req_path[256];
    unsigned char kucket[256];
	unsigned char tbox_id[128];
}OBS_PATH;

typedef struct
{
    unsigned char ecu_system_name[16];
	unsigned char system_supplier_Identifier[6];
	unsigned char ecu_hw_verison_len;
	unsigned char ecu_hw_verison[20];
	unsigned char ecu_current_sw_verison_len;
	unsigned char ecu_current_sw_verison[20];
	unsigned char ecu_target_sw_verison_len;
	unsigned char ecu_target_sw_verison[20];
}ECU_TSP_RCV_VER_INFO;
//aodpc 添加类型定义
typedef struct
{
    unsigned char diag_sev;
	unsigned char error_code[2];
	unsigned char sev_subfun[4];
}OTA_UPG_ERROR_CODE;
//aodpc 添加类型定义
typedef struct
{
	unsigned char ota_total_upg_status;
	unsigned char ota_total_upg_proccess;
	unsigned char ota_current_ecu_name[16];
	unsigned char ota_current_upg_status;
	unsigned char ota_current_upg_proccess;
	unsigned char ota_error_code_number;
    OTA_UPG_ERROR_CODE ota_upg_error_code[20];
}OTA_UPG_ST_REP;
//aodpc 添加类型定义
typedef struct
{
    unsigned char ota_task_number_len;
	unsigned char ota_task_number[40];
	unsigned char upgrade_check_code[3];
	unsigned char upgrade_start_year;
	unsigned char upgrade_start_mon;
	unsigned char upgrade_start_day;
	unsigned char upgrade_end_year;
	unsigned char upgrade_end_mon;
	unsigned char upgrade_end_day;
	unsigned char certificate_is_exist;
	unsigned int  upgrade_pkg_size;
	unsigned char upgrade_total_ecu;
	unsigned char md5[16];
	unsigned char obs_key_err;
	unsigned char obs_key_err_try;
	uint64_t obs_key_err_stime;
    OBS_KEY obs_key;
	OBS_PATH obs_path;
}ECU_TSP_RCV_TASK_INFO;
/* from fota_ctrl.c */
extern int fota_curl_req(const char *url, uint8_t *md5, const char *func);
extern int fota_obs_key_err_retry_download(void);
extern int fota_obs_key_err_retry_chk_tmo(void);
extern int fota_upg_prog(void);
extern int fota_upg_prog_reset(void);

extern int foton_get_ecu_info(foton_ecu_info_t *inf, int max);

/* from fota_main.c */
extern int fota_init(int phase);
extern int fota_run(void);
extern int fota_request(const char *fzip, int (*cb)(int, int));
extern int fota_request_again(const char *fzip, int (*cb)(int, int));
extern int fota_upg_task_exists(void);

#endif
