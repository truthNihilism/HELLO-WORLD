/*
 * @Author: your name
 * @Date: 2021-10-22 11:12:25
 * @LastEditTime: 2021-11-23 17:45:59
 * @LastEditors: Please set LastEditors
 * @Description: In User Settings Edit
 * @FilePath: \ft_nek1_ota_in_tbox_app\app\interface\fota\fota_upgst_dat.h
 */

#include "../foton/foton.h"

#define UPGST_ERRCODE_MAX_NUM     (16)
#define UPGST_ERRCODE_SIZE        (7 * UPGST_ERRCODE_MAX_NUM)

extern uint8_t fota_upgst_errcode_cnt;
extern uint8_t fota_upgst_errcode[UPGST_ERRCODE_SIZE];

extern int fota_self_upgst_read(void);
extern int fota_self_upgst_save(void);
extern int fota_self_upgst_backup(void);
extern void fota_self_upgst_del_file(void);
extern void fota_upgst_data_init(void);
extern void fota_upgst_errcode_reset(void);
extern void fota_upgst_errcode_set(uint8_t *errcode);
extern void fota_upgst_set_prog(int ecuprog, int totalprog);
extern int  fota_upgst_totalprog(void);
extern void fota_upgst_set_ecu_num(int suc, int total);
extern void fota_upgst_set_otast_upging(void);
extern void fota_upgst_set_ecust(int ecust);
extern void fota_upgst_set_ecu_name(char *name, int len);
extern void fota_upgst_rpt_recv_ntfy(void);
extern void fota_upgst_rpt_downloading(int prog, uint8_t *errcode, int errcnt);
extern void fota_upgst_rpt_downloadsuc(void);
extern void fota_upgst_rpt_downloadfail(uint8_t *errcode, int errcnt);
extern void fota_upgst_rpt_pkg_not_usable(uint8_t *errcode, int errcnt);
extern void fota_upgst_rpt_hmi_no_rsp(uint8_t *errcode, int errcnt);
extern void fota_upgst_rpt_hmi_confirm(void);
extern void fota_upgst_rpt_hmi_refused(void);
extern void fota_upgst_rpt_cond_not_met(void);
extern void fota_upgst_rpt_upg_ecu_start(void);
extern void fota_upgst_rpt_ecu_upgsuc(void);
extern void fota_upgst_rpt_ecu_rollsuc(void);
extern void fota_upgst_rpt_upg_suc(void);
extern void fota_upgst_rpt_roll_suc(void);
extern void fota_upgst_rpt_upg_fail(void);
extern void fota_upgst_rpt_ver_not_match(void);
extern void fota_upgst_rpt_pkg_vrfy_suc(void);
extern void fota_upgst_rpt_obs_key_err(uint8_t *errcode, int errcnt);
extern void fota_upgst_rpt_tsp_cancel(void);
extern void fota_upgst_rpt_obskey_rcvd(void);
extern void fota_upgst_rpt_task_end(void);
extern void fota_upgst_rpt_errcode(uint8_t *errcode, int errcnt);
extern void fota_upgst_period_rpt_set(int flag);
extern void fota_upgst_period_rpt_chk(void);
