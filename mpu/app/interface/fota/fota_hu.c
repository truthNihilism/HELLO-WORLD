/*
 * @Author: your name
 * @Date: 2021-10-20 10:56:02
 * @LastEditTime: 2022-04-12 16:01:38
 * @LastEditors: Please set LastEditors
 * @Description: In User Settings Edit
 * @FilePath: \ft_nek1_ota_in_tbox_app\app\interface\fota\fota_hu.c
 */

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/time.h>
#include "com_app_def.h"
#include "init.h"
#include "log_038.h"
#include "list.h"
#include "can_api.h"
#include "cfg_api.h"
#include "shell_api.h"
#include "timer.h"
#include "tcom_api.h"
#include "sock_api.h"
#include "../support/protocol_038.h"
#include "pm_api.h"
#include "at.h"
#include "dev_time.h"
#include "../foton/foton.h"
#include "fota_prot.h"
#include "tbox_limit.h"
#include "udef_cfg_api.h"
#include "dev_api.h"
#include "dev_time.h"
#include "fota_api.h"
#include "scom_msg_def.h"
#include "scom_api.h"
#include "fota.h"
#include "fota_foton.h"
#include "fota_log.h"
#include "file.h"
#include "fota_upgst_dat.h"
#include "dev.h"

int wait_hmi_flag = 0;
unsigned long long statr_send_hmi = 0xffffffffffffffff;
static unsigned char last_fota_status_can_manager = 0;

typedef struct
{
    union
    {
        uint8_t data[8];
        uint64_t val;
        struct
        {
            uint8_t ota_cmd : 1; /* byte0-bit0;0:no req,1:req */
            uint8_t ota_prog_bar : 7; /* byte0-bit1-7;0--100,0xFF:invalid */
            /**
             * ota_conc_xx;
             * 0:cond is not ok;1:cond is ok
             * 2:reserved,3:not available(default),(2,3 same below for cond)
            */
            uint8_t ota_cond_st : 2; /* byte1-bit0-1;0:not ok,1:ok */
            uint8_t ota_cond_ig : 2; /* byte1-bit2-3;0:no IG on,1:IG on */
            uint8_t ota_cond_spd : 2; /* byte1-bit4-5;0:speed is not 0,1:speed is 0 */
            uint8_t ota_cond_gear : 2; /* byte1-bit6-7;0:gear is not P gear,1:gear is P gear */
            uint8_t ota_cond_hv : 2; /* byte2-bit0-1;0:not ready,1:ready */
            uint8_t ota_cond_chrg : 2; /* byte2-bit0-1;0:is not chrg,1:is chrg */
            uint8_t ota_cond_hdbrk : 2; /* byte2-bit0-1;0:not set,1:set */
            uint8_t ota_cond_engspd : 2; /* byte2-bit0-1;0:engspeed is not 0,1:engspeed is 0 */
            uint8_t ota_st : 3; /* byte3-bit0-bit2;0:failed,1:suc,2:rb suc,3:normal ota,4:silent ota,7:not available */
            uint8_t ota_qry_fb : 2; /* byte3-bit3-4;0:no ota task,1:has ota task,2:rsv,3:not available */
            uint8_t ota_ui_type : 2; /* byte3-bit5-6;0:IC,1:MP5,2:VDR,3:rsv */
            uint8_t ota_rsv1 : 1; /* byte3-bit7;not used */
            uint8_t ota_cond_batvol : 2; /* byte4-bit0-1;0:batvol is not normal,1:batvol is normal */
        } __attribute__((packed));
    };
} fota_hmi_ota_msg_t;

char *fota_st_str[] = {
    "NULL",
    "IDLE",
	"REQ",
    "REQ_WAIT_RSP",
	"REQ_ACK",
	"REQ_NACK",
	"REQ_TIMEOUT",
	"PRECONDITON_CHECK",
    "PRECONDITON_CHECK_SUCCESS",
	"PRECONDITON_CHECK_FAIL",
	"PRECONDITON_CHECK_AGAIN",
    "UPGRADE_CONTINUE",
	"UPGRADE_START",
	"UPGRADE_SUCCESS",
	"ROLLBACK_SUCCESS",
	"ROLLBACK_FAIL",
	"QUERY_FEEDBACK",
	"UPGRADE_FAILED_END",
};

extern int fota_request_low_precondition(const char *fzip, int (*cb)(int, int));

static unsigned char fota_report_bar_cnt = 1;
extern int fota_ic_upgrade_status_get(void);
int fota_can_cansend_ic(unsigned char *can_data, unsigned int times, int val);
extern FOTA_PRECONDITION_INFO fota_precondition_info[8];
// extern FOTA_STATUS_CAN fota_status_can_manager;
extern unsigned char fota_precondition_cnt;
extern volatile unsigned char g_ota_precondition[10];
extern int ecu_percent;      //发送进度
extern int ecu_load_size;    //ECU下载进度
extern int get_hmi_rsp;      //hmi响应标志

extern int cgw_percent;
extern int cgw_upg_time;
extern int total_upgtime;

static int hmi_send_cgw_prog_flag = 0;
static int hmi_install_cgw_flag = 0;
void hmi_install_cgw_flag_set(int flag)
{
    hmi_install_cgw_flag = flag;
    hmi_send_cgw_prog_flag = flag ? 3 : 0;
}

void fota_hmi_can_st_last_reset(void)
{
    last_fota_status_can_manager = FOTA_STATUS_IDLE;
}

void hu_fota_start_upgrade(void)
{
    fota_info("123");
	fota_upg_task_taskst_set(FOTA_TASKST_CHK_PRECOND, 0);
    fota_request_low_precondition(FOTA_REQ_FILE, fota_upg_cb);
}

void task_finish_report(void)
{
    fota_info("task finish report!");
    fota_upgst_rpt_task_end();
}

int fota_can_cansend(unsigned char *can_data, int port, unsigned int id, unsigned int times, int val)
{
	typedef struct
	   {
		   unsigned char rtype; /* see also CAN_REPORT_TYPE */
		   unsigned char ftype; /* see also CAN_FRAME_TYPE */
		   unsigned char port;
		   unsigned char dlc;
		   unsigned int id;
		   unsigned char data[8];
		   unsigned int val;
		   unsigned int times;
	   } CAN_REPORT_CFG;
	
	static	CAN_REPORT_CFG cfg;

    memset(&cfg, 0, sizeof(cfg));

    cfg.ftype = id > 0x7DF ? 1 : 0;
    cfg.rtype = 1;
    cfg.port = port;
    cfg.dlc = 8;
    cfg.id = id;
    cfg.times = times;
    cfg.val = val;
    memcpy(cfg.data,can_data , sizeof(cfg.data));

    return scom_tl_send_frame(SCOM_TL_CMD_CAN_SEND_CFG, SCOM_TL_SINGLE_FRAME, 0,
                              (unsigned char *) &cfg, sizeof(cfg));
}

int fota_can_cansend_ic(unsigned char *can_data, unsigned int times, int val)
{
    typedef struct
    {
        unsigned char rtype; /* see also CAN_REPORT_TYPE */
        unsigned char ftype; /* see also CAN_FRAME_TYPE */
        unsigned char port;
        unsigned char dlc;
        unsigned int id;
        unsigned char data[8];
        unsigned int val;
        unsigned int times;
    } CAN_REPORT_CFG;
    static CAN_REPORT_CFG cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.ftype = (fota_vehi_type == 0x00 || fota_vehi_type == 0x03) ? 1 : 0;
    cfg.rtype = 1;
    if (dev_get_part_no() == L179400000092)
    {
        cfg.port = 1;
    }
    else
    {
        cfg.port = (fota_vehi_type == 0x00 || fota_vehi_type == 0x03) ? 1 : 0;
    }
    cfg.dlc = 8;
    cfg.id = (fota_vehi_type == 0x00 || fota_vehi_type == 0x03) ? HMI_TBOX_OTA_ID_M4 : HMI_TBOX_OTA_ID_K1V1;
    cfg.times = times;
    cfg.val = val;
    memcpy(cfg.data, can_data, sizeof(cfg.data));
    return scom_tl_send_frame(SCOM_TL_CMD_CAN_SEND_CFG, SCOM_TL_SINGLE_FRAME, 0,
                              (unsigned char *)&cfg, sizeof(cfg));
}

unsigned char hmi_priority_checkover = 0;
int fota_can_manager_send(void)
{
    fota_hmi_ota_msg_t otamsg;
    int fota_upg_percent = 0;
    unsigned char i = 0, j = 0;
    int Timescale = 0;
    static uint64_t time_tick = 0;

    {
        static uint64_t tick = 0;
        if (last_fota_status_can_manager != fota_status_can_manager)
        {
            tick = tm_get_systick();
            fota_info("fota_status_can_manager %s --> %s", fota_st_str[last_fota_status_can_manager], fota_st_str[fota_status_can_manager]);
        }

        if (tm_get_systick() >= tick + 5000 && fota_upg_task_taskst_get())
        {
            tick = tm_get_systick();
            fota_info("fota_status_can_manager:%s", fota_st_str[fota_status_can_manager]);
        }
    }

    memset(&otamsg, 0xFF, sizeof(otamsg));
    otamsg.ota_cmd = 0; //By default, there is no upgrade request

    switch (fota_status_can_manager)
    {
    case FOTA_STATUS_IDLE:
        if (hmi_priority_checkover == 1)
        {
            if (last_fota_status_can_manager != FOTA_STATUS_IDLE)
            {
                otamsg.ota_cmd = 0;
                fota_can_cansend_ic(otamsg.data, 1, 200);
            }
            last_fota_status_can_manager = FOTA_STATUS_IDLE;
        }
        break;
    case FOTA_STATUS_REQ:
        get_hmi_rsp = 0;
        wait_hmi_flag = 1;
        statr_send_hmi = tm_get_systick();
        if (last_fota_status_can_manager != FOTA_STATUS_REQ)
        {
            fota_info("FOTA_STATUS_REQ send start, cgw_upg_time:%d, fota_ota_ui_type:%d", cgw_upg_time, fota_ota_ui_type);
            fota_info("cgw_upg_time:%d, cgw_percent:%d", cgw_upg_time, cgw_percent);
            otamsg.ota_cmd = 1;
            otamsg.ota_ui_type = fota_ota_ui_type;
            fota_can_cansend_ic(otamsg.data, 1, 200);
            fota_status_can_manager = FOTA_STATUS_REQ_WAIT_RSP;
            fota_info("FOTA_STATUS_REQ send   end, cgw_upg_time:%d", cgw_upg_time);
        }
        last_fota_status_can_manager = FOTA_STATUS_REQ;
        break;
    case FOTA_STATUS_REQ_WAIT_RSP:
        if (tm_get_systick() >= time_tick + 1000)
        {
            time_tick = tm_get_systick();
            fota_info("wait hmi rsp! flag %d", wait_hmi_flag);
            if (get_hmi_rsp != 1)
            {
                otamsg.ota_cmd = 1;
                otamsg.ota_ui_type = fota_ota_ui_type;
                fota_can_cansend_ic(otamsg.data, 1, 200);
                fota_info("cgw_upg_time:%d, cgw_percent:%d, fota_ota_ui_type:%d", cgw_upg_time, cgw_percent, fota_ota_ui_type);
                fota_info("get hmi rsp flag %d", get_hmi_rsp);
            }
            if (last_fota_status_can_manager != FOTA_STATUS_REQ_WAIT_RSP)
            {
                ;
            }
            last_fota_status_can_manager = FOTA_STATUS_REQ_WAIT_RSP;
        }
        break;
    case FOTA_STATUS_REQ_ACK:

        if (last_fota_status_can_manager != FOTA_STATUS_REQ_ACK)
        {
            fota_info("start predection check!");
            hu_fota_start_upgrade();
        }
        last_fota_status_can_manager = FOTA_STATUS_REQ_ACK;
        break;
    case FOTA_STATUS_REQ_NACK:
        if (last_fota_status_can_manager != FOTA_STATUS_REQ_NACK)
        {
            otamsg.ota_cmd = 0;
            fota_can_cansend_ic(otamsg.data, 1, 200);
            fota_status_can_manager = FOTA_STATUS_IDLE;
        }
        last_fota_status_can_manager = FOTA_STATUS_REQ_NACK;
        break;
    case FOTA_STATUS_REQ_TIMEOUT:
        if (last_fota_status_can_manager != FOTA_STATUS_REQ_TIMEOUT)
        {
            // fota_info("user option timeout,so go to idle\r\n");
            fota_status_can_manager = FOTA_STATUS_IDLE;
        }
        last_fota_status_can_manager = FOTA_STATUS_REQ_TIMEOUT;
        break;
    case FOTA_STATUS_PRECONDITON_CHECK:
        if (last_fota_status_can_manager != FOTA_STATUS_PRECONDITON_CHECK)
        {
            ;
        }
        last_fota_status_can_manager = FOTA_STATUS_PRECONDITON_CHECK;
        break;
    case FOTA_STATUS_PRECONDITON_CHECK_SUCCESS:
        if (last_fota_status_can_manager != FOTA_STATUS_PRECONDITON_CHECK_SUCCESS)
        {
            for (j = 0; j < 3; j++)
            {
                otamsg.ota_cond_st = 1;
                otamsg.ota_cond_ig = 1;
                otamsg.ota_cond_spd = 1;
                otamsg.ota_cond_gear = 1;
                otamsg.ota_cond_hv = 0;
                otamsg.ota_cond_chrg = 0;
                otamsg.ota_cond_hdbrk = 1;
                otamsg.ota_cond_engspd = 3;
                otamsg.ota_ui_type = fota_ota_ui_type;
                otamsg.ota_cond_batvol = 1;
                fota_can_cansend_ic(otamsg.data, 1, 200);
                sleep(1);
            }
            ecu_percent = 0;
            ecu_load_size = 0;
            fota_upg_prog_reset();
            fota_request(FOTA_REQ_FILE, fota_upg_cb);
            fota_status_can_manager = FOTA_STATUS_UPGRADE_START;
            // fota_upgst_rpt_upg_ecu_start();
        }
        last_fota_status_can_manager = FOTA_STATUS_PRECONDITON_CHECK_SUCCESS;
        break;
    case FOTA_STATUS_PRECONDITON_CHECK_FAIL:
        otamsg.ota_cond_st = 1;
        otamsg.ota_cond_ig = 1;
        otamsg.ota_cond_spd = 1;
        otamsg.ota_cond_gear = 1;
        otamsg.ota_cond_hv = 0;
        otamsg.ota_cond_chrg = 0;
        otamsg.ota_cond_hdbrk = 1;
        otamsg.ota_cond_engspd = 3;
        otamsg.ota_ui_type = fota_ota_ui_type;
        otamsg.ota_cond_batvol = 1;

        if (last_fota_status_can_manager != FOTA_STATUS_PRECONDITON_CHECK_FAIL)
        {
            if (g_ota_precondition[7] != 1)
            {
                otamsg.ota_cond_st = 0;
                otamsg.ota_cond_ig = 0;
                fota_info("fota_precondition_cnt:%d, g_ota_precondition[7] not ok", fota_precondition_cnt);
            }
            if (g_ota_precondition[8] != 1)
            {
                otamsg.ota_cond_st = 0;
                otamsg.ota_cond_batvol = 0;
                fota_info("fota_precondition_cnt:%d, g_ota_precondition[8] not ok", fota_precondition_cnt);
            }
            for (i = 0; i < fota_precondition_cnt; i++)
            {
                if (g_ota_precondition[fota_precondition_info[i].u8Number] != 1)
                {
                    otamsg.ota_cond_st = 0;
                    fota_info("fota_precondition_cnt:%d, g_ota_precondition[%d] not ok", fota_precondition_cnt,
                              fota_precondition_info[i].u8Number);
                    if (fota_precondition_info[i].u8Number == 1)
                    {
                        //car speed
                        otamsg.ota_cond_spd = 0;
                    }
                    else if (fota_precondition_info[i].u8Number == 2)
                    {
                        //P gear
                        otamsg.ota_cond_gear = 0;
                    }
                    else if (fota_precondition_info[i].u8Number == 3)
                    {
                        //high volt
                        otamsg.ota_cond_hv = 1;
                    }
                    else if (fota_precondition_info[i].u8Number == 4)
                    {
                        //charge
                        otamsg.ota_cond_chrg = 1;
                    }
                    else if (fota_precondition_info[i].u8Number == 5)
                    {
                        //handbrake
                        otamsg.ota_cond_hdbrk = 0;
                    }
                    else if (fota_precondition_info[i].u8Number == 6)
                    {
                        //Engine flameout
                        otamsg.ota_cond_engspd = 0;
                    }
                    else if (fota_precondition_info[i].u8Number == 7)
                    {
                        //IG ON
                        otamsg.ota_cond_ig = 0;
                    }
                    else if (fota_precondition_info[i].u8Number == 8)
                    {
                        //Battery voltage
                        otamsg.ota_cond_batvol = 0;
                    }
                }
            }
            for (j = 0; j < 3; j++)
            {
                fota_can_cansend_ic(otamsg.data, 1, 200);
                sleep(1);
            }
            fota_status_can_manager = FOTA_STATUS_PRECONDITON_CHECK;
        }
        last_fota_status_can_manager = FOTA_STATUS_PRECONDITON_CHECK_FAIL;
        break;
    case FOTA_STATUS_PRECONDITON_CHECK_AGAIN:
        if (last_fota_status_can_manager != FOTA_STATUS_PRECONDITON_CHECK_AGAIN)
        {
            hu_fota_start_upgrade();
        }
        last_fota_status_can_manager = FOTA_STATUS_PRECONDITON_CHECK_AGAIN;
        break;
    case FOTA_STATUS_UPGRADE_CONTINUE:
        if (last_fota_status_can_manager != FOTA_STATUS_UPGRADE_CONTINUE)
        {
            ecu_percent = 60;
            fota_upg_cb(FOTA_EVENT_PROCESS, 60);
            fota_request_again(FOTA_REQ_FILE, fota_upg_cb);
            fota_status_can_manager = FOTA_STATUS_UPGRADE_START;
        }
        last_fota_status_can_manager = FOTA_STATUS_UPGRADE_CONTINUE;
        break;
    case FOTA_STATUS_UPGRADE_START:
        if (tm_get_systick() >= time_tick + 1000)
        {
            time_tick = tm_get_systick();
            // if((fota_report_bar_cnt-1) % 1 == 0)
            if (!hmi_install_cgw_flag)
            {
                fota_upg_percent = fota_upg_prog();
                if ((fota_upg_percent > 100) || (fota_upg_percent < 0))
                {
                    fota_upg_percent = 100;
                }
#if 0
                if (ota_current_upg_ecu_number != 0)
                {
                    prograss = 100 / ota_current_upg_ecu_number;
                }
#endif
                fota_upgst_set_prog(ecu_percent, fota_upg_percent);
                fota_info("total pragrass = %d, total_upgtime = %d", fota_upg_percent, total_upgtime);
                fota_info("ecu_percent = %d, fota_upg_percent=%d", ecu_percent, fota_upg_percent);
                otamsg.ota_prog_bar = fota_upg_percent;
                otamsg.ota_ui_type = fota_ota_ui_type;
                otamsg.ota_st = 3;
                fota_can_cansend_ic(otamsg.data, 1, 200);
                fota_report_bar_cnt = 1;
            }
            else
            {
                if (hmi_send_cgw_prog_flag)
                {
                    int i;
                    fota_info("total_upgtime:%d cgw_upg_time:%d, cgw_percent:%d", total_upgtime, cgw_upg_time, cgw_percent);
                    if (cgw_upg_time && cgw_percent)
                    {
                        fota_upg_percent = fota_upg_prog();
                        if ((fota_upg_percent > 100) || (fota_upg_percent < 0))
                        {
                            fota_upg_percent = 100;
                        }
                        Timescale = (cgw_upg_time * 60) / cgw_percent;
                        otamsg.ota_prog_bar = fota_upg_percent;
                        otamsg.ota_ui_type = fota_ota_ui_type;
                        fota_info("Timescale:%d", Timescale);
                        for (i = 0; i < 3; i++)
                        {
                            fota_can_cansend_ic(otamsg.data, 1, 200);
                            sleep(1);
                        }
                    }
                    // hmi_send_cgw_prog_flag = 0;
                }
            }
            // fota_report_bar_cnt++;
            last_fota_status_can_manager = FOTA_STATUS_UPGRADE_START;
        }
        break;
    case FOTA_STATUS_UPGRADE_SUCCESS:
        if (last_fota_status_can_manager != FOTA_STATUS_UPGRADE_SUCCESS)
        {
            otamsg.ota_st = 1;
            otamsg.ota_ui_type = fota_ota_ui_type;
            fota_can_cansend_ic(otamsg.data, 3, 200);
        }
        sleep(1);
        fota_info("upg success report!");
        last_fota_status_can_manager = FOTA_STATUS_UPGRADE_SUCCESS;
        fota_upgst_rpt_upg_suc();
        fota_info("upg success report! 1");
        task_finish_report();
        task_file_delete();
        fota_status_can_manager = FOTA_STATUS_IDLE;
        break;
    case FOTA_STATUS_UPGRADE_FAILED_END:
        if (last_fota_status_can_manager != FOTA_STATUS_UPGRADE_FAILED_END)
        {
            otamsg.ota_st = 1;
            otamsg.ota_ui_type = fota_ota_ui_type;
            fota_can_cansend_ic(otamsg.data, 3, 200);
        }
        sleep(1);
        fota_info("upg failed report!");
        fota_upgst_rpt_upg_fail();
        last_fota_status_can_manager = FOTA_STATUS_UPGRADE_FAILED_END;
        fota_info("upg failed report! 1");
        //The ECU that does not support rollback fails to be upgraded.
        //In this case, the task cannot be finished and a major loop needs to be executed.
        fota_upg_task_upgcnt_add(1);
        fota_info("the roll back flag :%d", fota_upg_task_upgcnt_get());
        fota_upg_task_taskst_set(FOTA_TASKST_WAIT_AUTH, 1);
        if (fota_upg_task_upgcnt_get() >= 4)
        {
            task_finish_report();
            task_file_delete();
        }
        fota_status_can_manager = FOTA_STATUS_IDLE;
        break;
    case FOTA_STATUS_ROLLBACK_SUCCESS:
        if (last_fota_status_can_manager != FOTA_STATUS_ROLLBACK_SUCCESS)
        {
            otamsg.ota_st = 2;
            otamsg.ota_ui_type = fota_ota_ui_type;
            fota_can_cansend_ic(otamsg.data, 0, 200);
        }
        sleep(1);
        fota_info("roll back success report!");
        last_fota_status_can_manager = FOTA_STATUS_ROLLBACK_SUCCESS;
        fota_upgst_rpt_roll_suc();
        fota_info("roll back success report! 1");
        task_finish_report();
        task_file_delete();
        fota_status_can_manager = FOTA_STATUS_IDLE;
        break;
    case FOTA_STATUS_ROLLBACK_FAIL:
        if (last_fota_status_can_manager != FOTA_STATUS_ROLLBACK_FAIL)
        {
            otamsg.ota_st = 0;
            otamsg.ota_ui_type = fota_ota_ui_type;
            fota_can_cansend_ic(otamsg.data, 0, 200);
        }
        sleep(1);
        fota_info("roll back fail report!");
        last_fota_status_can_manager = FOTA_STATUS_ROLLBACK_FAIL;
        fota_upgst_rpt_upg_fail();
        fota_info("roll back fail report! 1");
        fota_upg_task_upgcnt_add(1);
        fota_info("the roll back flag :%d", fota_upg_task_upgcnt_get());
        fota_upg_task_taskst_set(FOTA_TASKST_WAIT_AUTH, 1);
        if (fota_upg_task_upgcnt_get() >= 4)
        {
            task_finish_report();
            task_file_delete();
        }
        fota_status_can_manager = FOTA_STATUS_IDLE;
        break;
    case FOTA_STATUS_QUERY_FEEDBACK:
    {
        // if (last_fota_status_can_manager != FOTA_STATUS_QUERY_FEEDBACK)
        // {
            if (file_exists(FOTA_REQ_FILE)) // exist task
            {
                otamsg.ota_cmd = 1;
                otamsg.ota_ui_type = fota_ota_ui_type;
                otamsg.ota_qry_fb = 1;
                fota_can_cansend_ic(otamsg.data, 0, 200);
                fota_status_can_manager = FOTA_STATUS_REQ_WAIT_RSP;
            }
            else // no task
            {
                otamsg.ota_cmd = 0;
                otamsg.ota_ui_type = fota_ota_ui_type;
                otamsg.ota_qry_fb = 0;
                fota_can_cansend_ic(otamsg.data, 0, 200);
                fota_status_can_manager = FOTA_STATUS_IDLE;
            }
        // }
        last_fota_status_can_manager = FOTA_STATUS_QUERY_FEEDBACK;
    }
    break;
    }
    return 0;
}

static void *fota_hu_main(void)
{
    fota_info("fota hu thread running");

    prctl(PR_SET_NAME, "FOTA_HU");

    while (1)
    {
        fota_can_manager_send();

        usleep(200 * 1000);
    }
    return NULL;
}

int fota_hu_run(void)
{
    int ret = 0;
    pthread_t tid;
    pthread_attr_t ta;

    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);

    ret = pthread_create(&tid, &ta, (void *)fota_hu_main, NULL);

    if (ret != 0)
    {
        fota_info("create thread fail: %s", strerror(errno));
        return ret;
    }

    return 0;
}
