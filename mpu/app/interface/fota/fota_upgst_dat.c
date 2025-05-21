/*
 * @Author: your name
 * @Date: 2021-10-22 11:10:12
 * @LastEditTime: 2022-04-12 16:02:06
 * @LastEditors: Please set LastEditors
 * @Description: In User Settings Edit
 * @FilePath: \ft_nek1_ota_in_tbox_app\app\interface\fota\fota_upgst_dat.c
 */

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/time.h>
#include "init.h"
#include "log.h"
#include "list.h"
#include "shell_api.h"
#include "timer.h"
#include "../support/protocol_038.h"
#include "dev_time.h"
#include "../foton/foton.h"
#include "fota_prot.h"
#include "tbox_limit.h"
#include "udef_cfg_api.h"
#include "dev_api.h"
#include "dev_time.h"
#include "fota_api.h"
#include "fota_upgst_dat.h"
#include "fota_param.h"
#include "fota_log.h"
#include "file.h"


enum ECU_STATE
{
    ECU_ST_UPG_ING = 0x00,  //In the upgrade
    ECU_ST_UPG_SUC = 0x01,  //Upgrade success
    ECU_ST_ROLL_SUC = 0x02, //Roll back the success
    ECU_ST_UPG_FAIL = 0x03, //Upgrade failed
    ECU_ST_INVALID = 0xFF,  //invalid
};

uint8_t fota_upgst_errcode_cnt;
uint8_t fota_upgst_errcode[UPGST_ERRCODE_SIZE];
static fota_upgst_t fota_upgst_data;
static uint8_t upgst_period_rpt = 0;
static uint64_t upgst_period_rpt_tm = 0;

extern unsigned char tbox_selfupgrade_flag;
extern unsigned char tbox_upgrade_continue;

#define FOTA_SELF_UPGST_FILE   FOTA_TASK_DIR "/fota_self_upgst.txt"

int fota_self_upgst_read(void)
{
    struct stat file_info;
    fota_upgst_t upgst;
    FILE *fp;
    int ret = -1;
    fota_info("fota_self_upgst_read");
    if (file_exists(FOTA_SELF_UPGST_FILE))
    {
        memset(&file_info, 0, sizeof(file_info));
        if (stat(FOTA_SELF_UPGST_FILE, &file_info) == 0 && file_info.st_size == sizeof(fota_upgst_t))
        {
            if ((fp = fopen(FOTA_SELF_UPGST_FILE, "a+")))
            {
                if (1 != fread(&upgst, sizeof(upgst), 1, fp))
                {
                    fota_error("file(%s) read failed", FOTA_SELF_UPGST_FILE);
                }
                else
                {
                    fota_info("file(%s) read succeed", FOTA_SELF_UPGST_FILE);
                    if (upgst.otast == 0x09 && upgst.ecust == 0 && !strcmp((const char *)upgst.ecuname, "TBOX"))
                    {
                        memcpy(&fota_upgst_data, &upgst, sizeof(fota_upgst_t));
                        tbox_selfupgrade_flag = 1;
                        tbox_upgrade_continue = 1;
                        fota_info("reload upgst succeed");
                        ret = 0;
                    }
                    else
                    {
                        fota_error("file(%s) isn't tbox self upg file", FOTA_SELF_UPGST_FILE);
                    }
                }
                fclose(fp);
            }
        }
        else
        {
            fota_error("file(%s) is exist but file size error(%d,%d)", FOTA_SELF_UPGST_FILE, file_info.st_size, sizeof(fota_upgst_t));
            file_delete(FOTA_SELF_UPGST_FILE);
        }
    }
    else
    {   
        if (file_exists(BACKUP_UPGST_FILE))
        {
            memset(&file_info, 0, sizeof(file_info));
            if (stat(BACKUP_UPGST_FILE, &file_info) == 0 && file_info.st_size == sizeof(fota_upgst_t))
            {
                if ((fp = fopen(BACKUP_UPGST_FILE, "a+")))
                {
                    if (1 != fread(&upgst, sizeof(upgst), 1, fp))
                    {
                        fota_error("file(%s) read failed", BACKUP_UPGST_FILE);
                    }
                    else
                    {
                        fota_info("file(%s) read succeed", BACKUP_UPGST_FILE);
                        if (upgst.otast == 0x09 && upgst.ecust == 0 && !strcmp((const char *)upgst.ecuname, "TBOX"))
                        {
                            memcpy(&fota_upgst_data, &upgst, sizeof(fota_upgst_t));
                            tbox_selfupgrade_flag = 1;
                            tbox_upgrade_continue = 1;
                            fota_info("reload upgst succeed");
                            ret = 0;
                        }
                        else
                        {
                            fota_error("file(%s) isn't tbox self upg file", BACKUP_UPGST_FILE);
                        }
                    }
                    fclose(fp);
                }
            }
            else
            {
                fota_error("file(%s) is exist but file size error(%d,%d)", BACKUP_UPGST_FILE, file_info.st_size, sizeof(fota_upgst_t));
                file_delete(BACKUP_UPGST_FILE);
            }
        }
        else
        {
            fota_error("file(%s) isn't exist", FOTA_SELF_UPGST_FILE);
        }
    }
    return ret;
}

int fota_self_upgst_save(void)
{
    FILE *fp;
    int ret;

    if ((fp = fopen(FOTA_SELF_UPGST_FILE, "w+")))
    {
        ret = fwrite(&fota_upgst_data, sizeof(fota_upgst_data), 1, fp);
        fflush(fp);
        fclose(fp);
        if (ret == 1)
        {
            fota_info("fota upgst file write succeed");
            ret = 0;
        }
        else
        { 
            fota_info("fota upgst file write failed");
            ret = -2;
        }
    }
    else
    {
        fota_error("fota upgst file open failed.%s", FOTA_SELF_UPGST_FILE);
        ret = -1;
    }
    return ret;
}

int fota_self_upgst_backup(void)
{
    int ret = 0;

    if(file_exists(BACKUP_UPGST_FILE))
    {
        file_delete(BACKUP_UPGST_FILE);
    }

    ret = file_copy(FOTA_SELF_UPGST_FILE,BACKUP_UPGST_FILE);
    if(ret != 0)
    {
        fota_error("backup upgst file failed,ret:%d", ret);
    }

    return ret;
}

void fota_self_upgst_del_file(void)
{
    fota_info("fota_self_upgst_del_file");
    file_delete(FOTA_SELF_UPGST_FILE);
    file_delete(BACKUP_UPGST_FILE);
}

void fota_upgst_data_init(void)
{
    memset(&fota_upgst_data, 0, sizeof(fota_upgst_data));
    fota_upgst_data.filetype = 1;
}

void fota_upgst_errcode_reset(void)
{
    fota_upgst_errcode_cnt = 0;
    memset(fota_upgst_errcode, 0xFF, sizeof(fota_upgst_errcode));
}

void fota_upgst_errcode_set(uint8_t *errcode)
{
    fota_info("fota_upgst_errcode_cnt:%d", fota_upgst_errcode_cnt);
    if (fota_upgst_errcode_cnt >= UPGST_ERRCODE_MAX_NUM)
    {
        fota_dump("upgst errcode is full", errcode, 7, 1);
        return;
    }
    if (fota_upgst_errcode_cnt && 0 == memcmp(errcode, fota_upgst_errcode + (fota_upgst_errcode_cnt - 1) * 7, 7))
    {
        fota_info("the current error code is the same as the previous one");
        return;
    }
    memset(fota_upgst_errcode + fota_upgst_errcode_cnt * 7, 0xFF, 7);
    memcpy(fota_upgst_errcode + fota_upgst_errcode_cnt * 7, errcode, 7);
    fota_upgst_errcode_cnt++;
}

void fota_upgst_set_prog(int ecuprog, int totalprog)
{
    if (ecuprog >= 0)
    {
        fota_upgst_data.ecuprog = ecuprog;
    }
    if (totalprog >= 0)
    {
        fota_upgst_data.totalprog = totalprog;
    }
}

int fota_upgst_totalprog(void)
{
    return fota_upgst_data.totalprog;
}

void fota_upgst_set_ecu_num(int suc, int total)
{
    fota_upgst_data.ecucnt[0] = suc;
    fota_upgst_data.ecucnt[1] = total;
}

void fota_upgst_set_otast_upging(void)
{
    fota_upgst_data.otast = OTA_ST_UPG_ECU_ING;
}

void fota_upgst_set_ecust(int ecust)
{
    fota_upgst_data.ecust = ecust;
}

void fota_upgst_set_ecu_name(char *name, int len)
{
    memset(fota_upgst_data.ecuname, 0 , sizeof(fota_upgst_data.ecuname));
    len = len >= sizeof(fota_upgst_data.ecuname) ? sizeof(fota_upgst_data.ecuname) - 1 : len;
    fota_upgst_data.ecunamelen = len;
    memcpy(fota_upgst_data.ecuname, name, len);
}

void fota_upgst_rpt_recv_ntfy(void)
{
    fota_upgst_errcode_reset();
    fota_upgst_data.otast = OTA_ST_RCV_NTFY;
    fota_upgst_data.totalprog = 0;
    fota_upgst_data.ecust = 0xFF;
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
}

//ota state:0x01;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_downloading(int prog, uint8_t *errcode, int errcnt)
{
    fota_upgst_data.otast = OTA_ST_DOWN_ING;
    fota_upgst_data.totalprog = prog;
    // fota_upgst_data.ecucnt[0] = 0; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecucnt[1] = 1; //set by fota_upgst_set_ecu_num
    fota_upgst_data.ecunamelen = 0;
    fota_upgst_data.ecust = 0xFF;
    fota_upgst_data.ecuprog = 0x00;
    fota_upgst_data.errcnt = errcnt;
    memcpy(fota_upgst_data.errcode, errcode, errcnt * 7);
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
}

//ota state:0x02;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_downloadsuc(void)
{
    fota_upgst_data.otast = OTA_ST_DOWN_SUC;
    fota_upgst_data.totalprog = 100;
    // fota_upgst_data.ecucnt[0] = 0; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecucnt[1] = 1; //set by fota_upgst_set_ecu_num
    fota_upgst_data.ecunamelen = 0;
    fota_upgst_data.ecust = 0xFF;
    fota_upgst_data.ecuprog = 0x00;
    fota_upgst_data.errcnt = 0;
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
}

//ota state:0x03;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_downloadfail(uint8_t *errcode, int errcnt)
{
    fota_upgst_data.otast = OTA_ST_DOWN_FAIL;
    // fota_upgst_data.totalprog = prog; //previous value
    // fota_upgst_data.ecucnt[0] = 0; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecucnt[1] = 1; //set by fota_upgst_set_ecu_num
    fota_upgst_data.ecunamelen = 0;
    fota_upgst_data.ecust = 0xFF;
    fota_upgst_data.ecuprog = 0x00;
    fota_upgst_data.errcnt = errcnt;
    memcpy(fota_upgst_data.errcode, errcode, errcnt * 7);
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
}

//ota state:0x04;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_pkg_not_usable(uint8_t *errcode, int errcnt)
{
    fota_upgst_data.otast = OTA_ST_PKG_NOT_USABLE;
    fota_upgst_data.totalprog = 100;
    fota_upgst_data.ecunamelen = 0;
    fota_upgst_data.ecust = 0xFF;
    fota_upgst_data.ecuprog = 0x00;
    fota_upgst_data.errcnt = errcnt;
    memcpy(fota_upgst_data.errcode, errcode, 7 * errcnt);
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
}

//ota state:0x05;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_hmi_no_rsp(uint8_t *errcode, int errcnt)
{
    fota_upgst_data.otast = OTA_ST_HMI_NO_RSP;
    fota_upgst_data.totalprog = 0;
    fota_upgst_data.ecunamelen = 0;
    fota_upgst_data.ecust = 0xFF;
    fota_upgst_data.ecuprog = 0;
    fota_upgst_data.errcnt = errcnt;
    memcpy(fota_upgst_data.errcode, errcode, 7 * errcnt);
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
}

//ota state:0x06;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_hmi_confirm(void)
{
    fota_upgst_data.otast = OTA_ST_HMI_CONFIRM;
    fota_upgst_data.totalprog = 0;
    fota_upgst_data.ecunamelen = 0;
    fota_upgst_data.ecust = 0xFF;
    fota_upgst_data.ecuprog = 0;
    fota_upgst_data.errcnt = 0;
    // memcpy(fota_upgst_data.errcode, fota_upgst_errcode, 7 * errcnt);
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
}

//ota state:0x07;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_hmi_refused(void)
{
    fota_upgst_data.otast = OTA_ST_HMI_REFUSED;
    fota_upgst_data.totalprog = 0;
    fota_upgst_data.ecunamelen = 0;
    fota_upgst_data.ecust = 0xFF;
    fota_upgst_data.ecuprog = 0;
    fota_upgst_data.errcnt = 0;
    // memcpy(fota_upgst_data.errcode, fota_upgst_errcode, 7 * errcnt);
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
}

//ota state:0x08;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_cond_not_met(void)
{
    fota_upgst_data.otast = OTA_ST_COND_NOT_MET;
    // fota_upgst_data.totalprog = prog; //previous value
    // fota_upgst_data.ecucnt[0] = 0; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecucnt[1] = 1; //set by fota_upgst_set_ecu_num
    fota_upgst_data.ecunamelen = 0;
    fota_upgst_data.ecust = 0xFF;
    fota_upgst_data.ecuprog = 0x00;
    fota_upgst_data.errcnt = fota_upgst_errcode_cnt;
    memcpy(fota_upgst_data.errcode, fota_upgst_errcode, fota_upgst_errcode_cnt * 7);
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
    // fota_upgst_errcode_reset();
}

//ota state:0x09;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_upg_ecu_start(void)
{
    fota_upgst_data.otast = OTA_ST_UPG_ECU_ING;
    fota_upgst_data.totalprog = 0;
    // fota_upgst_data.ecucnt[0] = 0; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecucnt[1] = 1; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecunamelen = 0;
    fota_upgst_data.ecust = 0;
    fota_upgst_data.ecuprog = 0x00;
    fota_upgst_data.errcnt = 0;
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
}

//ota state:0x09;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_ecu_upgsuc(void)
{
    // fota_upgst_data.otast = OTA_ST_UPG_FAIL; //previous value
    // fota_upgst_data.totalprog = 100; //previous value
    // fota_upgst_data.ecucnt[0] = 0; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecucnt[1] = 1; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecunamelen = 0; //set by fota_upgst_set_ecu_name
    fota_upgst_data.ecust = 0x01;
    fota_upgst_data.ecuprog = 100;
    fota_upgst_data.errcnt = 0;
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
}

//ota state:0x09;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_ecu_rollsuc(void)
{
    // fota_upgst_data.otast = OTA_ST_UPG_FAIL; //previous value
    // fota_upgst_data.totalprog = 100; //previous value
    // fota_upgst_data.ecucnt[0] = 0; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecucnt[1] = 1; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecunamelen = 0; //set by fota_upgst_set_ecu_name
    fota_upgst_data.ecust = 0x02;
    fota_upgst_data.ecuprog = 100; //previous value
    fota_upgst_data.errcnt = 0;
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
}

//ota state:0x0A;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_upg_suc(void)
{
    fota_upgst_data.otast = OTA_ST_UPG_SUC;
    fota_upgst_data.totalprog = 100; //previous value
    // fota_upgst_data.ecucnt[0] = 0; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecucnt[1] = 1; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecunamelen = 0; //set by fota_upgst_set_ecu_name
    fota_upgst_data.ecust = 0x01;
    fota_upgst_data.ecuprog = 100; //previous value
    fota_upgst_data.errcnt = 0;
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
    fota_upgst_fail_set(&fota_upgst_data);
}

//ota state:0x0B;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_roll_suc(void)
{
    fota_upgst_data.otast = OTA_ST_ROLL_SUC;
    fota_upgst_data.totalprog = 100; //previous value
    // fota_upgst_data.ecucnt[0] = 0; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecucnt[1] = 1; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecunamelen = 0; //TODOset by fota_upgst_set_ecu_name
    fota_upgst_data.ecust = 0x02;
    fota_upgst_data.ecuprog = 100; //previous value
    fota_upgst_data.errcnt = 0;
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
    fota_upgst_fail_set(&fota_upgst_data);
}

//ota state:0x0C;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_upg_fail(void)
{
    fota_upgst_data.otast = OTA_ST_UPG_FAIL;
    // fota_upgst_data.totalprog = 100; //previous value
    // fota_upgst_data.ecucnt[0] = 0; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecucnt[1] = 1; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecunamelen = 0; //set by fota_upgst_set_ecu_name
    fota_upgst_data.ecust = 0x03;
    // fota_upgst_data.ecuprog = 0xFF; //previous value
    fota_upgst_data.errcnt = fota_upgst_errcode_cnt;
    memcpy(fota_upgst_data.errcode, fota_upgst_errcode, fota_upgst_errcode_cnt * 7);
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
    fota_upgst_fail_set(&fota_upgst_data);
    // fota_upgst_errcode_reset();
}

//ota state:0x0C;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_ver_not_match(void)
{
    fota_upgst_data.otast = OTA_ST_UPG_FAIL;
    // fota_upgst_data.totalprog = 100; //previous value
    // fota_upgst_data.ecucnt[0] = 0; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecucnt[1] = 1; //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecunamelen = 0; //set by fota_upgst_set_ecu_name
    fota_upgst_data.ecust = 0x03;
    fota_upgst_data.ecuprog = 100; //previous value
    fota_upgst_data.errcnt = 1;
    memcpy(fota_upgst_data.errcode, "\xFF\x02\x51\xFF\xFF\xFF\xFF", 7);
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
    fota_upgst_data.errcnt = 0;
    fota_upgst_errcode_reset();
}

//ota state:0x0D;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_pkg_vrfy_suc(void)
{
    fota_upgst_data.otast = OTA_ST_PKG_VRFY_SUC;
    fota_upgst_data.totalprog = 100;
    // fota_upgst_data.ecucnt[0] = 0;  //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecucnt[1] = 0;  //set by fota_upgst_set_ecu_num
    fota_upgst_data.ecunamelen = 0; //The ECU has not been upgraded
    fota_upgst_data.ecust = 0xFF;
    fota_upgst_data.ecuprog = 0x00;
    fota_upgst_data.errcnt = 0;
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
}

//ota state:0x0E;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_obs_key_err(uint8_t *errcode, int errcnt)
{
    fota_upgst_data.otast = OTA_ST_OBS_KEY_ERR;
    fota_upgst_data.totalprog = 0;
    // fota_upgst_data.ecucnt[0] = 0;  //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecucnt[1] = 1;  //set by fota_upgst_set_ecu_num
    fota_upgst_data.ecunamelen = 0; //The ECU has not been upgraded
    fota_upgst_data.ecust = 0xFF;
    fota_upgst_data.ecuprog = 0x00;
    fota_upgst_data.errcnt = errcnt;
    memcpy(fota_upgst_data.errcode, errcode, 7 * errcnt);
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
}

//ota state:0x0E;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_tsp_cancel(void)
{
    fota_upgst_data.otast = OTA_ST_TASK_CANCEL;
    // fota_upgst_data.totalprog = 0;
    // fota_upgst_data.ecucnt[0] = 0;  //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecucnt[1] = 1;  //set by fota_upgst_set_ecu_num
    fota_upgst_data.ecunamelen = 0; //The ECU has not been upgraded
    fota_upgst_data.ecust = 0xFF;
    fota_upgst_data.ecuprog = 0x00;
    fota_upgst_data.errcnt = 0;
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
}

//ota state:0xFE;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_obskey_rcvd(void)
{
    fota_upgst_data.otast = OTA_ST_OBS_KEY_RCVD;
    // fota_upgst_data.totalprog = 100; //previous value
    // fota_upgst_data.ecucnt[0] = 0;  //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecucnt[1] = 1;  //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecunamelen = 0; //previous value
    // fota_upgst_data.ecust = 0xFF; //previous value
    // fota_upgst_data.ecuprog = 0xFF; //previous value
    fota_upgst_data.errcnt = 0;
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
}

//ota state:0xFE;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_task_end(void)
{
    fota_upg_task_part_para_init();
    fota_upg_task_taskst_set(FOTA_TASKST_IDLE, 0);
    fota_upgst_data.otast = OTA_ST_UPG_TASK_END;
    // fota_upgst_data.totalprog = 100; //previous value
    // fota_upgst_data.ecucnt[0] = 0;  //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecucnt[1] = 1;  //set by fota_upgst_set_ecu_num
    // fota_upgst_data.ecunamelen = 0; //previous value
    // fota_upgst_data.ecust = 0xFF; //previous value
    // fota_upgst_data.ecuprog = 0xFF; //previous value
    fota_upgst_data.errcnt = 0;
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
    fota_upgst_fail_set(&fota_upgst_data);
}

//ota state:previous value;Start from item number 5 of the upgrade status data
void fota_upgst_rpt_errcode(uint8_t *errcode, int errcnt)
{
    fota_upgst_data.errcnt = errcnt;
    memcpy(fota_upgst_data.errcode, errcode, 7 * errcnt);
    fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
}

void fota_upgst_period_rpt_set(int flag)
{
    upgst_period_rpt_tm = tm_get_systick();
    upgst_period_rpt = flag;
}

void fota_upgst_period_rpt_chk(void)
{
    uint64_t tm = tm_get_systick();

    if (upgst_period_rpt && tm > (upgst_period_rpt_tm + 5000))
    {
        upgst_period_rpt_tm = tm;
        fota_upgst_pack_gen_put(&fota_upgst_data, __FUNCTION__);
    }
}
