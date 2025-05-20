/*
 * @Author: your name
 * @Date: 2021-11-18 20:25:46
 * @LastEditTime: 2022-06-16 19:31:56
 * @LastEditors: zuohao zuohao@intest.cn
 * @Description: In User Settings Edit
 * @FilePath: \ft_nek1_ota_in_tbox_app\app\interface\fota\fota_file_task.c
 */

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include "log_038.h"
#include "timer.h"
#include "fota_api.h"
#include "http.h"
#include "cfg_api.h"
#include "fota.h"
#include "fota_log.h"
#include "udef_cfg_api.h"
#include "file.h"
#include "fota_prot.h"
#include "fota_upgst_dat.h"
#include "obs.h"
#include "dir.h"
#include "fota_param.h"

extern int fota_request_start_send_task(const char *fzip, int (*cb)(int, int));
extern void fota_hmi_upgrade_status_set(int status);

/******************************** set by tsp or shell ****************/
static int fota_file_down_task_isbusy = 0;
static int fota_file_down_task_iscancel = 0;
static int fota_file_down_task_isrange = 0;
/**
 * 0:nothing to rpt,init value,set to 0 when first down(exp:tsp notify or down by cold start)
 * 0:rpt err 0203 when connect tmo(2min),then change to 1 for down slow(6H) chk
 * 1:rpt err 0202 when down too slow,then change to 2 for down tmo 24H chk
 * 2:rpt err 0204 when down over 24H,then change to 3,nothing to do
*/
static uint8_t fota_file_down_task_tmo_rpt_st = 0;
static uint64_t fota_file_down_task_stm = 0;
static uint8_t ffdtstm[6] = {0};
/******************************** set by tsp or shell ****************/
static fota_file_t fota_file_down;
static pthread_mutex_t file_down_mtx;
static int fota_total_upg_prog = 0;

#define FOTA_FILE_DOWN_CNNCT_TMO           (1000 * 60 * 2 * 1)
#define FOTA_FILE_DOWN_SLOW_TMO            (1000 * 60 * 10 * 1) //case is 6H
#define FOTA_FILE_DOWN_24H_TMO             (1000 * 60 * 15 * 1) //case is 24H

#define file_down_lock()      pthread_mutex_lock(&file_down_mtx)
#define file_down_unlock()    pthread_mutex_unlock(&file_down_mtx)
#define file_down_trylock()   pthread_mutex_trylock(&file_down_mtx)

extern int fota_curl_down_req(fota_file_t *info, void (*callback)(int, int, char*));
extern int ecu_percent;

void task_file_delete(void)
{
	file_delete(FOTA_REQ_FILE);
	file_delete(FOTA_REQ_FILE_INV);
    system("rm -rf " FOTA_REQ_ROOT);
    fota_error("delete task over time!");
}

/**
 * The total progress during the rollback is fixed to the value during the upgrade
 * Total upgrade progress callback function
 * Platform to cancel the task or Kl15 off return a non-zero value, to be implemented
 * return:0:succeed,else:error(upgrade will The upgrade will terminate)
 */
int fota_upg_cb(int evt, int par)
{
    switch (evt)
    {
    case FOTA_EVENT_PROCESS:
        fota_total_upg_prog = par;
        fota_upgst_set_prog(ecu_percent, fota_total_upg_prog);
        break;
    case FOTA_EVENT_ERROR:
        break;
    case FOTA_EVENT_FINISH:
    default:
        break;
    }

    return 0;
}

int fota_upg_prog(void)
{
    int percent = 0xFF;

    percent = fota_total_upg_prog;

    return percent;
}

int fota_upg_prog_reset(void)
{
    fota_total_upg_prog = 0;
    return 0;
}

int fota_file_down_para_init(void)
{
    int ret = 0;

    pthread_mutex_init(&file_down_mtx , NULL);
    memset(&fota_file_down, 0, sizeof(fota_file_down));

    ret |= shell_cmd_register("obscurldown", obs_curl_down_test,  "fota obs curl download");
    ret |= shell_cmd_register("obskeyset", obs_key_set,  "fota obs ak sk ask set");
    ret |= shell_cmd_register("taskcancel", fota_task_cancel_tst,  "fota upg task cancel test");
    ret |= shell_cmd_register("downinf", fota_file_down_info,  "fota upg task info");

    return ret;
}

//down task clean;down ok,md5 err,obskey err then call
int fota_file_down_task_reset(void)
{
    fota_file_down_task_isbusy = 0;
    fota_file_down_task_iscancel = 0;
    fota_file_down_task_isrange = 0;

    return 0;
}

/**
 * tsp notify upgrade,shellcmd,tsp set obskey(after rpt obskey err),then call
 * isrange:tsp notify upgrade,shellcmd,then set 0,other set 1
*/
int fota_file_down_task_set(int isrange, const char *func)
{
    file_down_lock();

    fota_info("fota file down task set by %s", func);
    fota_info("fota file down task_used:%d dload_st:%d", fota_file_down.task_used, fota_file_down.dload_st);

    fota_file_down_task_isbusy = 1;
    fota_file_down_task_isrange = isrange;
    //tsp's upgrade task or shellcmd
    if (!isrange)
    {
        fota_file_down_task_tmo_rpt_st = 0;
        fota_file_down_task_stm = tm_get_systick();
        RTCTIME abs_time;
        tm_get_abstime(&abs_time);
        ffdtstm[0] = abs_time.year - 2000;
        ffdtstm[1] = abs_time.mon;
        ffdtstm[2] = abs_time.mday;
        ffdtstm[3] = abs_time.hour;
        ffdtstm[4] = abs_time.min;
        ffdtstm[5] = abs_time.sec;
    }

    file_down_unlock();

    return 0;
}

//TODO To add:check whether the download needs to be retried after power-on
int fota_file_down_task_poweron_chk(void)
{
    if (FOTA_TASKST_DOWN_ING == fota_upg_task_taskst_get())
    {
        fota_file_down_task_set(0, __FUNCTION__);
    }

    return 0;
}

//tsp cancel task,if down is busy,the download module handles the task cancel
int fota_file_down_task_is_busy(void)
{
    return fota_file_down_task_isbusy;
}

//Apply layer conditions to curl calls
int fota_file_down_task_is_cancel(void)
{
    return fota_file_down_task_iscancel;
}

//tsp cancel task,if down is busy,enable cancel,the download module handles the task cancel
int fota_file_down_task_cancel(void)
{
    fota_file_down_task_iscancel = 1;
    return 0;
}

int fota_file_down_obs_key_err_reset(int cleantry)
{
    fota_upg_task.obs_key_err = 0;
    fota_upg_task.obs_key_err_try = cleantry ? 0 : fota_upg_task.obs_key_err_try;

    return 0;
}

/********************************for down callback called********************************/
void fota_file_down_prog_update(int arg1)
{
    fota_upgst_rpt_downloading(arg1, (uint8_t *)"\xFF", 0);
}

void fota_file_down_obs_key_err(int arg1)
{
    uint8_t errcode[8];
    memset(errcode, 0xFF, sizeof(errcode));
    errcode[1] = 0x02;
    errcode[2] = arg1;
    fota_upgst_rpt_obs_key_err(errcode, 1);
    fota_upg_task.obs_key_err = 1;
    fota_upg_task.obs_key_err_try += 1;
    fota_upg_task.obs_key_err_stime = tm_get_systick();
    if (fota_upg_task.obs_key_err_try > 3)
    {
        fota_info("FOTA stop retry obs key error because of retry[3]");
        fota_file_down_obs_key_err_reset(1);
        fota_upgst_rpt_task_end();
        task_file_delete();
    }
}

void fota_file_down_complete_rpt(void)
{
    fota_upgst_rpt_downloadsuc();
}

void fota_file_down_md5_err_rpt(void)
{
    uint8_t errcode[8];
    memset(errcode, 0xFF, sizeof(errcode));
    errcode[1] = 0x02;
    errcode[2] = 0x11;
    fota_upgst_rpt_pkg_not_usable(errcode, 1);
    fota_upgst_rpt_task_end();
    task_file_delete();
}

void fota_file_down_cnct_tmo_rpt(void)
{
    fota_upgst_rpt_downloadfail((uint8_t *)"\xFF\x02\x03\xFF\xFF\xFF\xFF", 1);
}

void fota_file_down_slow_rpt(void)
{
    fota_upgst_rpt_downloadfail((uint8_t *)"\xFF\x02\x02\xFF\xFF\xFF\xFF", 1);
}

void fota_file_down_24h_tmo(void)
{
    fota_upgst_rpt_downloadfail((uint8_t *)"\xFF\x02\x04\xFF\xFF\xFF\xFF", 1);
}

/********************************for down callback called********************************/

int fota_task_dir_make(void)
{
    int ret = 0;

    if (!dir_exists(FOTA_TASK_DIR))
    {
        ret = dir_make_path(FOTA_TASK_DIR, S_IRUSR | S_IWUSR | S_IXUSR, false);
        if (ret != 0)
        {
            fota_error("make fota path error(%d):%s", ret, FOTA_TASK_DIR);
            return -1;
        }
    }

    return 0;
}

int fota_task_pkg_del(void)
{
    dir_remove_path(FOTA_REQ_ROOT);
    file_delete(FOTA_REQ_FILE);
    file_delete(FOTA_REQ_FILE_INV);
    fota_info("fota upgrade zip and inv delete finish");

    return 0;
}

static void fota_file_down_cb(int evt, int arg1, char *arg2)
{
    uint8_t md5[16];
    static uint64_t last_evt_pct_tm = 0;
    static int last_prog = -1;

    if (last_prog == -1)
    {
        last_evt_pct_tm = tm_get_systick();
    }

    file_down_lock();

    switch (evt)
    {
    case CURL_EVT_PCT:
        fota_file_down.dload_prog = arg1;
        fota_file_down.dload_st = FOTA_DOWN_ING;
        if (fota_file_down.dload_prog == 100 ||
            (fota_file_down.dload_prog == 0 && last_prog == -1) ||
            (fota_file_down.dload_prog >= fota_file_down.tmp_prog + 5))
        {
            last_prog = arg1;
            fota_file_down.tmp_prog = arg1;
            fota_info("fota pkg file download process(%d%%)", fota_file_down.tmp_prog);
        }
        if (tm_get_systick() >= last_evt_pct_tm + 5000)
        {
            last_evt_pct_tm = tm_get_systick();
            fota_file_down_prog_update(arg1);
        }
        break;
    case CURL_EVT_PCT_SUSPEND:
        fota_info("fota pkg file download process");
        break;
    case CURL_EVT_FAIL_RETRY:
        fota_file_down.dload_st = FOTA_DOWN_RETRY;
        fota_error("fota pkg file download fail retry, failed info(%s)", arg2);
        if (fota_file_down_task_is_cancel())
        {
            fota_error("fota pkg file download is cancel");
        }
        else if (!fota_file_down_task_tmo_rpt_st &&
            tm_get_systick() >= fota_file_down_task_stm + FOTA_FILE_DOWN_CNNCT_TMO)
        {
            fota_error("fota pkg file download connect timeout");
            fota_file_down_cnct_tmo_rpt();
            fota_file_down_task_tmo_rpt_st = 1;
        }
        break;
    case CURL_EVT_FAIL_INF:
        fota_file_down.dload_st = FOTA_DOWN_FAILED;
        fota_error("fota pkg file download fail inf, failed info(%s)", arg2);
        if (fota_file_down_task_is_cancel())
        {
            fota_error("fota pkg file download is cancel");
        }
        else if (fota_file_down_task_tmo_rpt_st == 1 &&
            tm_get_systick() >= fota_file_down_task_stm + FOTA_FILE_DOWN_SLOW_TMO)
        {
            fota_error("fota pkg file download slow or intermittent");
            fota_file_down_slow_rpt();
            fota_file_down_task_tmo_rpt_st = 2;
        }
        else if (fota_file_down_task_tmo_rpt_st == 2 &&
                 tm_get_systick() >= fota_file_down_task_stm + FOTA_FILE_DOWN_24H_TMO)
        {
            fota_error("fota pkg file download 24h over");
            fota_file_down_24h_tmo();
            fota_file_down_task_tmo_rpt_st = 3;
        }
        break;
    case CURL_EVT_FAIL_OBS_KEY:
        fota_file_down.dload_st = FOTA_DOWN_OBS_KEY_ERR;
        fota_error("fota pkg file download end, obs-key error(%d), failed info(%s)", arg1, arg2);
        fota_file_down_obs_key_err(arg1);
        //clean down chk,tsp set obskey then set part of the para
        fota_file_down_task_reset();
        break;
    case CURL_EVT_FAIL_END:
        fota_file_down.dload_st = FOTA_DOWN_FAILED;
        break;
    case CURL_EVT_OK:
        fota_info("fota pkg file download complete, then start md5 verification");
        fota_file_down.dload_prog = 100;
        fota_file_down.dload_st = FOTA_DOWN_SUCCEED;
        fota_file_down_complete_rpt();
        fota_file_down_task_reset();
        fota_info("fota pkg file size:%d(%s)", file_size(fota_file_down.tbox_file_path), fota_file_down.tbox_file_path);
        if (file_md5(fota_file_down.tbox_file_path, md5))
        {
            fota_error("fota calculate MD5 fail of file(%s)", fota_file_down.tbox_file_path);
            fota_file_down_md5_err_rpt();
        }
        else if (memcmp(md5, fota_file_down.md5, 16))
        {
            fota_error("MD5 is not matched of file(%s)", fota_file_down.tbox_file_path);
            fota_dump("tsp md5", fota_file_down.md5, 16, 0);
            fota_dump("cli md5", md5, 16, 0);
            fota_file_down_md5_err_rpt();
        }
        else
        {
            fota_info("MD5 of file is matched");
            //clean down chk,tsp set obskey then set part of the para(maybe)
            fota_upg_task_taskst_set(FOTA_TASKST_DOWN_SUC, 0);
            fota_info("Upgrade package verification successfully pushed upgrade task");
            fota_request_start_send_task(FOTA_REQ_FILE, fota_upg_cb);
        }

        break;
    case CURL_EVT_APP_TASK_CLEAN:
        last_prog = -1;
        fota_info("fota pkg file download task clean, then clean because of[%s]", arg2);
        memset(&fota_file_down, 0, sizeof(fota_file_down));
        break;
    default:
        break;
    }

    file_down_unlock();
}

int fota_curl_get_auth(char *auth, char *date)
{
    fota_info("          fota_upg_task.obsak:%s", fota_upg_task.obsak);
    fota_info("          fota_upg_task.obssk:%s", fota_upg_task.obssk);
    fota_info("fota_upg_task.obs_addr.bucket:%s", fota_upg_task.obs_addr.bucket);
    fota_info("fota_upg_task.obs_addr.kucket:%s", fota_upg_task.obs_addr.kucket);
    return obs_make_auth((char *)fota_upg_task.obsak,
                         (char *)fota_upg_task.obssk,
                         (char *)fota_upg_task.obs_addr.bucket,
                         (char *)fota_upg_task.obs_addr.kucket,
                         auth,
                         date);
}

int fota_file_down_chk(void)
{
    int ret = 0;
    //char obs_url[512] = {0};
    static unsigned char last_on_st = 0;
    unsigned char curr_on_st = fota_get_on_sig(__FUNCTION__);

    if (last_on_st == 0 && curr_on_st) // on recover
    {
        fota_info("kl15 off to on! fota_file_down_task_tmo_rpt_st:%d", fota_file_down_task_tmo_rpt_st);
        fota_file_down_task_tmo_rpt_st = 0;
    }
    else if (last_on_st && !curr_on_st)
    {
        fota_info("kl15 on to off! fota_file_down_task_tmo_rpt_st:%d", fota_file_down_task_tmo_rpt_st);
    }
    last_on_st = curr_on_st;

    if (!curr_on_st)
    {
        return -2;
    }

    if (file_down_trylock())
    {
        return 1;
    }

    if (fota_file_down_task_isbusy)
    {
        if (!fota_file_down.task_used)
        {
            if (fota_file_down_task_iscancel)
            {
                fota_info("fota pkg file download task clean");
                fota_file_down_task_reset();
                fota_upg_task_abort(1, "upt task cancel by tsp");
                file_down_unlock();
                return 0;
            }

            if (FOTA_TASKST_DOWN_SUC == fota_upg_task_taskst_get())
            {
                uint8_t md5[16];

                if (file_md5(FOTA_REQ_FILE, md5))
                {
                    fota_error("fota calculate MD5 fail of file(%s)", FOTA_REQ_FILE);
                    fota_upg_task_taskst_set(FOTA_TASKST_DOWN_ING, 0);
                }
                else if (memcmp(md5, fota_upg_task.md5hex, 16))
                {
                    fota_error("MD5 is not matched of file(%s)", FOTA_REQ_FILE);
                    fota_dump("tsp md5", fota_upg_task.md5hex, 16, 0);
                    fota_dump("cli md5", md5, 16, 0);
                    fota_upg_task_taskst_set(FOTA_TASKST_DOWN_ING, 0);
                }
                else
                {
                    fota_info("MD5 of file is matched");
                    fota_info("Upgrade package verification successfully pushed upgrade task");
                    fota_file_down_task_reset();
                    fota_request_start_send_task(FOTA_REQ_FILE, fota_upg_cb);
                    file_down_unlock();
                    return 0;
                }
            }

            char obs_url[256] = {0};
            sprintf(obs_url, "https://%s.%s/%s",
                     fota_upg_task.obs_addr.bucket,
                     fota_upg_task.obs_addr.req_path,
                     fota_upg_task.obs_addr.kucket);
            //fota_info("fota obs url:%s", fota_upg_task.obs_addr.obsurl);
            fota_info("fota obs url:%s", obs_url);

            fota_file_down.task_used = 1;
            fota_file_down.isrange = fota_file_down_task_isrange;
            fota_file_down.delay = fota_file_down_task_isrange ? 5 : 0;
            memcpy(fota_file_down.md5, fota_upg_task.md5hex, 16);
            //snprintf(fota_file_down.tsp_file_path, sizeof(fota_file_down.tsp_file_path), "%s", fota_upg_task.obs_addr.obsurl);
            snprintf(fota_file_down.tsp_file_path, sizeof(fota_file_down.tsp_file_path), "%s", obs_url);
            strcpy(fota_file_down.tbox_file_path, FOTA_REQ_FILE);

            fota_task_dir_make();
            if (!fota_file_down_task_isrange)
            {
                fota_task_pkg_del();
                fota_file_down_task_isrange = 1;
            }

            fota_file_down_prog_update(0);
            if (fota_curl_down_req(&fota_file_down, fota_file_down_cb) != 0)
            {
                fota_error("request download from \"%s\" fail", fota_file_down.tsp_file_path);
                file_down_unlock();
                fota_file_down_cb(CURL_EVT_APP_TASK_CLEAN, 0, "fota_curl_down_req");
                return -1;
            }
        }
    }

    file_down_unlock();

    return ret;
}

int obs_curl_down_test(int argc, const char **argv)
{
    uint8_t tbox_vin[32] = {0};
    uint8_t tbox_sn[32] = {0};
    const char kucket[] = "3ca2b45a391044a98d5da29098c7b118/fe016aa84ef741468f0621a691b637a6";
    const char bucket[256] = "foton-ota-test";
    const char reqpath[256] = "obs.cn-north-1.myhuaweicloud.com";
    unsigned char md5[] = "54d59d7b1f12240de62b8ef89d30b7cd";

    strcpy((char *)fota_upg_task.obsak, "Q7GHFFSCNN3HQFDQFARR");
    strcpy((char *)fota_upg_task.obssk, "ouhIY8H1Swl4Bjhv6Dk8Wau5sxLQU9HeVdnBgWho");

    strcpy((char *)fota_upg_task.obs_addr.bucket, bucket);
    strcpy((char *)fota_upg_task.obs_addr.req_path, reqpath);
    ft_uds_did_get_vin(tbox_vin, sizeof(tbox_vin));
    ft_uds_did_get_terminal_sn(tbox_sn, sizeof(tbox_sn));
    sprintf((char *)fota_upg_task.obs_addr.tbox_id, "%s-%s", tbox_vin, tbox_sn);
    if (argc == 3)
    {
        shellprintf("shell set md5[%d]:%s\n", strlen(argv[0]), argv[0]);
        shellprintf("shell set ask[%d]:%s\n", strlen(argv[1]), argv[1]);
        shellprintf("shell set kucket[%d]:%s\n", strlen(argv[2]), argv[2]);
        strncpy((char *)md5, argv[0], 32);
        strcpy((char *)fota_upg_task.obsask, argv[1]);
        strcpy((char *)fota_upg_task.obs_addr.kucket, argv[2]);
        sprintf((char *)fota_upg_task.obs_addr.kucket, "%s/%s", fota_upg_task.obs_addr.kucket, fota_upg_task.obs_addr.tbox_id);
    }
    else
    {
        strcpy((char *)fota_upg_task.obsask, "4ZPg7kmYSDOGwH4d");
        sprintf((char *)fota_upg_task.obs_addr.tbox_id, "%s-%s", tbox_vin, tbox_sn);
        strcpy((char *)fota_upg_task.obs_addr.kucket, kucket);
        sprintf((char *)fota_upg_task.obs_addr.kucket, "%s/%s", fota_upg_task.obs_addr.kucket, fota_upg_task.obs_addr.tbox_id);
    }
    memcpy(fota_upg_task.md5, md5, 32);
    fota_str_to_hex(fota_upg_task.md5, 32, fota_upg_task.md5hex);
    fota_upg_task_taskst_set(FOTA_TASKST_DOWN_ING, 0);
    fota_file_down_task_set(0, __FUNCTION__);
    shellprintf("obscurldown perform end\r\n");
    return 0;
}

int obs_key_set(int argc, const char **argv)
{
    if (argc != 3)
    {
        shellprintf(" usage: obskeyset <ak> <sk> <ask>. set obskey. <NULL> or <null> is clean current para\r\n");
        return -1;
    }
    //obsak
    if (!strcmp(argv[0], "NULL") || !strcmp(argv[0], "null"))
    {
        shellprintf("fota obskey ak  clean\r\n");
        memset(fota_upg_task.obsak, 0, sizeof(fota_upg_task.obsak));
        memset(fota_task_para.obsak, 0, sizeof(fota_task_para.obsak));
    }
    else
    {
        shellprintf("fota obskey ak  set:%s\r\n", argv[0]);
        snprintf((char *)fota_upg_task.obsak, sizeof(fota_upg_task.obsak), "%s", argv[0]);
        snprintf((char *)fota_task_para.obsak, sizeof(fota_task_para.obsak), "%s", argv[0]);
    }
    //obssk
    if (!strcmp(argv[1], "NULL") || !strcmp(argv[1], "null"))
    {
        shellprintf("fota obskey sk  clean\r\n");
        memset(fota_upg_task.obssk, 0, sizeof(fota_upg_task.obssk));
        memset(fota_task_para.obssk, 0, sizeof(fota_task_para.obssk));
    }
    else
    {
        shellprintf("fota obskey sk  set:%s\r\n", argv[1]);
        snprintf((char *)fota_upg_task.obssk, sizeof(fota_upg_task.obssk), "%s", argv[1]);
        snprintf((char *)fota_task_para.obssk, sizeof(fota_task_para.obssk), "%s", argv[1]);
    }
    //obsask
    if (!strcmp(argv[2], "NULL") || !strcmp(argv[2], "null"))
    {
        shellprintf("fota obskey ask clean\r\n");
        memset(fota_upg_task.obsask, 0, sizeof(fota_upg_task.obsask));
        memset(fota_task_para.obsask, 0, sizeof(fota_task_para.obsask));
    }
    else
    {
        shellprintf("fota obskey ask set:%s\r\n", argv[2]);
        snprintf((char *)fota_upg_task.obsask, sizeof(fota_upg_task.obsask), "%s", argv[2]);
        snprintf((char *)fota_task_para.obsask, sizeof(fota_task_para.obsask), "%s", argv[2]);
    }
    fota_para_recv_save(1);

    return 0;
}

int fota_task_cancel_tst(int argc, const char **argv)
{
    shellprintf("shell cmd cancel task\r\n");
    fota_upg_task_tsp_cancel = 1;

    return 0;
}

int fota_file_down_info(int argc, const char **argv)
{
    shellprintf("----------------------------------------------------------------\r\n");
    shellprintf("fota_file_down_task_isbusy:%d\r\n", fota_file_down_task_isbusy);
    shellprintf("fota_file_down_task_iscancel:%d\r\n", fota_file_down_task_iscancel);
    shellprintf("fota_file_down_task_isrange:%d\r\n", fota_file_down_task_isrange);
    shellprintf("fota_file_down_task_tmo_rpt_st:%d\r\n", fota_file_down_task_tmo_rpt_st);
    shellprintf("fota_file_down_task_stm:%llu[20%02d-%02d-%02d %02d:%02d:%02d]\r\n",
                fota_file_down_task_stm, ffdtstm[0], ffdtstm[1], ffdtstm[2], ffdtstm[3], ffdtstm[4], ffdtstm[5]);
    shellprintf("fota_file_down.task_used:%d\r\n", fota_file_down.task_used);
    shellprintf("fota_file_down.dload_st:%d\r\n", fota_file_down.dload_st);
    shellprintf("----------------------------------------------------------------\r\n");

    return 0;
}
