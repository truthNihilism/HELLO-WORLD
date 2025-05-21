/*
 * @Author: your name
 * @Date: 2021-10-08 20:38:13
 * @LastEditTime: 2022-04-12 15:26:38
 * @LastEditors: Please set LastEditors
 * @Description: In User Settings Edit
 * @FilePath: \ft_nek1_ota_in_tbox_app\app\interface\fota\fota_prot.c
 */

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/time.h>
#include "com_app_def.h"
#include "init.h"
#include "log.h"
#include "list.h"
#include "can_api.h"
#include "cfg_api.h"
#include "shell_api.h"
#include "timer.h"
#include "tcom_api.h"
#include "gb32960_api.h"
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
#include "fota_upgst_dat.h"
#include "fota_param.h"
#include "fota_log.h"
#include "bcd.h"
#include "file.h"

#define PROT_CONTRL                    0x82
#define FOTA_CUST_FLOWID_MAX          (0xFFFFFF)
#define FOTA_CUST_FLOWID_MASK         (0xF000000)

enum FOTA_TASK_TYPE
{
    FOTA_TASK_RSV = 0,        //reserve
    FOTA_TASK_CANCEL = 1,     //cancel upgrade
    FOTA_TASK_UPGRADE = 2,    //upgrade
    FOTA_TASK_SET_OBSKEY = 3, //platform set obs-key
    FOTA_TASK_INVALID = 0xFF, //invalid
};

extern unsigned char ecu_upgrade_finish_report_ecu_info_flag;
extern int ft_ftp_request(fota_ftp_param_t* ftpparam);
extern int ft_pack_head(int type, int dir, uint8_t *buf);
extern int ft_checksum(uint8_t *data, int len);
extern void fota_upgxmlst_pack_gen_put(uint16_t state, uint8_t prog);
extern int fota_load_bus_file(unsigned int filetype, char *fpath, bus_inf_t *bus);
extern int fota_load_fota_bus_file(unsigned int filetype, const char *fpath, item_info_t *item_info);

#define FOTA_ECUINFO_RPT_TIME_IS_ON             (35)
#define FOTA_ECUINFO_LIST_SIZE                  (3)
//#define FOTA_ECUINFO_TEST_PARA

typedef struct
{
    uint8_t  used;
    uint8_t  retry;
    uint32_t flowid;
    uint64_t rpttime;
    uint64_t tick; //reget the ecuinfo data time after the time is valid
    uint16_t tmpos;
    uint16_t len;
    uint8_t  data[8192];
} fota_ecuinfo_rpt_t;

static fota_ecuinfo_rpt_t fota_ecuinfo_list[FOTA_ECUINFO_LIST_SIZE];

static pthread_mutex_t       ecuinfo_mtx;
#define ecuinfo_lock()       pthread_mutex_lock(&ecuinfo_mtx)
#define ecuinfo_unlock()     pthread_mutex_unlock(&ecuinfo_mtx)
#define ecuinfo_trylock()    pthread_mutex_trylock(&ecuinfo_mtx)

uint8_t dec_to_bcd(uint8_t decimal);
int fota_get_monitor_time(uint64_t offset, RTCTIME *time);
int fota_vehiinfo_gen(uint8_t *data, int size, uint16_t *tmpos);
static int fota_uptst_test(int argc, const char **argv);
static void fota_upg_task_show(int argc, const char **argv);

 void fota_str_to_hex(uint8_t *str, int len, uint8_t *hex)
{
    int h1 = 0, h2 = 0;
    int i;

    for (i = 0; i < len; i=i+2)
    {

      if(str[i]>='0' && str[i]<='9') h1=str[i]-'0';
      else if(str[i]>='A' && str[i]<='Z') h1=str[i]-'A'+0x0A;
      else if(str[i]>='a' && str[i]<='z') h1=str[i]-'a'+0x0a; 
        
	 if(str[i+ 1]>='0' && str[i+1]<='9') h2=str[i+1]-'0';
     else if(str[ i+1]>='A' && str[i+1]<='Z') h2=str[ i+1]-'A'+0x0A;
	 else if(str[i+1]>='a' && str[i+1]<='z') h2=str[i+1]-'a'+0x0a; 

      hex[i/2] = h1 * 16 + h2;
    }
}

void fota_hex_to_str(uint8_t *hex, int len, uint8_t *str)
{
    int i;
    int s1 = 0, s2 = 0;

    for (i = 0; i < len; i++)
    {
        s1 = (hex[i] >> 4) & 0x0F;
        s2 = hex[i] & 0x0F;

        if (s1 >= 0 && s1 <= 9) s1 += '0';
        else if(s1 >= 0x0A && s1 <= 0x0F) s1 += 0x37;

        if (s2 >= 0 && s2 <= 9) s2 += '0';
        else if(s2 >= 0x0A && s2 <= 0x0F) s2 += 0x37;

        *str++ = s1;
        *str++ = s2;
    }
}

int fota_ecuinfo_init(int phase)
{
    int ret = 0;

    switch (phase)
    {
	    case INIT_PHASE_INSIDE:
            pthread_mutex_init(&ecuinfo_mtx, NULL);

            ecuinfo_lock();
            memset(&fota_ecuinfo_list, 0x00, sizeof(fota_ecuinfo_list));
            ecuinfo_unlock();
            break;
	    case INIT_PHASE_RESTORE:
	        break;
	    case INIT_PHASE_OUTSIDE:
	        break;
	    default:
	        break;
    }

    return ret;
}

static uint32_t fota_vehi_info_flowid = 0;
static uint32_t fota_vehi_info_flag = 0;
static uint8_t  fota_vehi_info_rpt_cnt = 0;
static uint64_t fota_vehi_info_rpt_stime = 0;
uint8_t fota_vehi_ecu_info_flag = 0;    /* ecu信息读取上报标志，0：未读取，1：已读取完毕，2：已上传完成 */
uint64_t fota_read_vehi_info_time = 0;  /* 开始读取ECU信息的时间 */
fota_upg_task_t fota_upg_task;
int fota_upg_task_tsp_cancel = 0;
fota_ftp_param_t fota_upg_xml = { 
    .tasktype = FOTA_TASK_UPGRADE,
    .filetype = FOTA_UP_FILE_TYPE_XML,
    .tasknolen = 0,
    .otast = OTA_ST_INVALID,
    .totalprog = 0,
    .ftp_host = "ftp.intestcar.com",    //intest ftp test
    .ftp_port = "21",
    .ftp_user = "intestzr",
    .ftp_pswd = "fwU1y3PqPjsq",
    .ftp_path = "/FOTON/nzj/xml/INTEST029RB518658E41901212196218667EF1E207F5B07B31C1D3B296387.xml",
    .ftp_fpath = XML_CFG_BUS_DOWN, 
};

char *fota_taskst_str[] = {
    "IDLE",
    "DOWN_ING",
    "DOWN_SUC",
    "WAIT_ON",
    "WAIT_AUTH",
    "CHK_PRECOND",
    "UPGRADE",
};

char *fota_taskst_str_get(int st)
{
    if (st < 0)
    {
        return fota_taskst_str[fota_upg_task.taskst];
    }
    else
    {
        return fota_taskst_str[st];
    }
}

int fota_upg_task_taskst_set(int st, int show)
{
    fota_info("set taskst %s --> %s", fota_taskst_str_get(-1), fota_taskst_str_get(st));
    fota_upg_task.taskst = st;
    fota_para_recv_save(show);
    return 0;
}

int fota_upg_task_taskst_get(void)
{
    return fota_upg_task.taskst;
}

int fota_upg_task_upgcnt_add(int cnt)
{
    fota_info("set upgcnt %d --> %d", fota_upg_task.upgcnt, fota_upg_task.upgcnt + cnt);
    fota_upg_task.upgcnt += cnt;
    fota_para_recv_save(0);
    return 0;
}

int fota_upg_task_upgcnt_set(int cnt)
{
    fota_info("set upgcnt %d --> %d", fota_upg_task.upgcnt, cnt);
    fota_upg_task.upgcnt = cnt;
    return 0;
}

int fota_upg_task_upgcnt_get(void)
{
    return fota_upg_task.upgcnt;
}

int fota_upg_task_mp5upgreqcnt_add(int cnt)
{
    fota_info("set mp5upgreqcnt %d --> %d", fota_upg_task.mp5upgreqcnt, fota_upg_task.mp5upgreqcnt + cnt);
    fota_upg_task.mp5upgreqcnt += cnt;
    fota_para_recv_save(0);
    return 0;
}

int fota_upg_task_mp5upgreqcnt_set(int cnt)
{
    fota_info("set mp5upgreqcnt %d --> %d", fota_upg_task.mp5upgreqcnt, cnt);
    fota_upg_task.mp5upgreqcnt = cnt;
    return 0;
}

int fota_upg_task_mp5upgreqcnt_get(void)
{
    return fota_upg_task.mp5upgreqcnt;
}

int fota_upg_task_part_para_init(void)
{
    fota_upg_task_upgcnt_set(0);
    fota_upg_task_mp5upgreqcnt_set(0);
    return 0;
}

/**
 * @brief fota upgrade task exists
 * 
 * @return 0:not exists 1:exists
 */
int fota_upg_task_exists(void)
{
    return (fota_upg_task.taskst >= FOTA_TASKST_WAIT_ON) ? 1 : 0;
}

int fota_upg_task_is_expired(void)
{
    RTCTIME abs_time;
    uint16_t exp_year = 0;
    uint8_t  exp_mon = 0;
    uint8_t  exp_day = 0;
    static int task_expired = 0;

    if (!fota_upg_task_taskst_get())
    {
        if (task_expired) fota_info("fota task expired to not expired");
        task_expired = 0;
        return 0;
    }

    exp_year = bcd2bin_2dit(fota_upg_task.indate[3]) + 2000;
    exp_mon = bcd2bin_2dit(fota_upg_task.indate[4]);
    exp_day = bcd2bin_2dit(fota_upg_task.indate[5]);
#if 0
    struct tm tm_exp, tm_cur;
    time_t utc_exp, utc_cur;

    tm_get_abstime(&abs_time);
    tm_cur.tm_year = abs_time.year;
    tm_cur.tm_mon = abs_time.mon;
    tm_cur.tm_mday = abs_time.mday;
    tm_cur.tm_hour = abs_time.hour;
    tm_cur.tm_min = abs_time.min;
    tm_cur.tm_sec = abs_time.sec;

    tm_exp.tm_year = exp_year;
    tm_exp.tm_mon = exp_mon;
    tm_exp.tm_mday = exp_day;
    tm_exp.tm_hour = 23;
    tm_exp.tm_min = 59;
    tm_exp.tm_sec = 59;

    utc_cur = mktime(&tm_cur);
    utc_exp = mktime(&tm_exp);
    if (utc_cur > 0 && utc_exp > 0 && utc_cur > utc_exp)
    {
        fota_info("fota upg task is expired, time cur:%d-%02d-%02d exp:%d-%02d-%02d",
              abs_time.year, abs_time.mon, abs_time.mday, exp_year, exp_mon, exp_day);
        return 1;
    }
#else
    tm_get_abstime(&abs_time);
    if (abs_time.year > exp_year || (abs_time.mon > exp_mon && abs_time.year >= exp_year) ||
        (abs_time.mday > exp_day && abs_time.mon >= exp_mon && abs_time.year >= exp_year))
    {
        if (!task_expired)
        {
            fota_info("fota upg task is expired, time cur:%d-%02d-%02d exp:%d-%02d-%02d",
                  abs_time.year, abs_time.mon, abs_time.mday, exp_year, exp_mon, exp_day);
        }
        task_expired = 1;
        return 1;
    }
#endif
    if (task_expired) fota_info("fota task expired to not expired");
    task_expired = 0;

    return 0;
}

//0:on is no exist  1:on exist
unsigned char  fota_get_on_sig(const char *str)
{
	static uint32_t status_kl15 = 0xFF;
    static uint8_t  status_kl15_last = 0;

	status_kl15 <<= 1;
	status_kl15 |= dev_get_KL15_signal();
	if((status_kl15 & 0x03) == 0)
	{
        if (status_kl15_last)
        {
            fota_error("fota check kl15 on to off call by %s", str);
        }
        status_kl15_last = 0;
        return 0;
	}
	else
	{
        if (!status_kl15_last)
        {
            fota_error("fota check kl15 off to on call by %s", str);
        }
        status_kl15_last = 1;
		return 1;
	}
}

/**
 * @brief check power and kl15 is ok
 * 
 * @return int 0:not ok, 1:ok
 */
int fota_power_kl15_is_ok(void)
{
    int vol = dev_get_power_voltage();
    int kl15 = fota_get_on_sig(__FUNCTION__);
    if (vol < 11500 || !kl15)
    {
        fota_info("vol:%d, kl15:%d", vol, kl15);
        return 0;
    }
    else
    {
        return 1;
    }
}

char *fota_get_date_str(char *date_str, int len, int *ptr_min)
{
    RTCTIME abs_time;

    tm_get_abstime(&abs_time);
    snprintf(date_str, len - 1, "%04d-%02d-%02d %02d:%02d:%02d",
             abs_time.year, abs_time.mon, abs_time.mday, abs_time.hour, abs_time.min, abs_time.sec);
    if (NULL == ptr_min)
    {
        return date_str;
    }
    *ptr_min = abs_time.min;
    return date_str;
}

int fotaft_cust_ext_flowid(void)
{
    static int msgid = 0;
    static int day = 0;
    RTCTIME time;

    tm_get_abstime(&time);

    if ((msgid++ > 0xffffff) || (day != time.mday))
    {
        msgid = 0;
    }
    day = time.mday;

    return msgid;
}

void fota_vehi_info_rpt_trig(const char *str)
{
    fota_info("ecuinf rpt trigger byt %s", str);
    fota_vehi_info_flag = 1;
    fota_vehi_info_rpt_cnt = 0;
    fota_vehi_info_rpt_stime = tm_get_systick();
}

void fota_vehi_info_rpt_chk(void)
{
    static uint64_t stime = 0;
    static uint8_t kl15_st = 0;
    uint8_t kl15_cur;
    char ctm[32] = {0};

    kl15_cur = fota_get_on_sig(__FUNCTION__);
    if (kl15_st == 0 && kl15_cur == 1)
    {
        stime = tm_get_systick();
        fota_info("kl15 off to on, ecu info upload after the %d s[%s]", FOTA_ECUINFO_RPT_TIME_IS_ON,
              fota_get_date_str(ctm, sizeof(ctm), NULL));
    }
    kl15_st = kl15_cur;
    if (kl15_cur == 0 || fota_upg_task_taskst_get())
    {
        if (stime)
        {
            fota_info("ecu info rpt chk abort because of %s",
                      (!kl15_cur) ? "kl15 off" : fota_taskst_str_get(-1));
        }
        stime = 0;
    }
#if 0
    if (stime && tm_get_systick() >= stime + FOTA_ECUINFO_RPT_TIME_IS_ON * 1000)
    {
        stime = 0;
        fota_vehi_info_rpt_cnt = 0;
        fota_vehi_info_rpt_stime = tm_get_systick();
        fota_vehi_info_flag = 1;
        ecuinfo_lock();
        memset(&fota_ecuinfo_list, 0x00, sizeof(fota_ecuinfo_list));
        ecuinfo_unlock();
        fota_info("kl15 off to on lasted %d s, then ecu info upload", FOTA_ECUINFO_RPT_TIME_IS_ON);
    }
#endif

    if(fota_vehi_ecu_info_flag == 1 && (tm_get_systick() >= (fota_read_vehi_info_time+35*1000)))
    {
        stime = 0;
        fota_vehi_info_rpt_cnt = 0;
        fota_vehi_info_rpt_stime = tm_get_systick();
        fota_vehi_info_flag = 1;
        ecuinfo_lock();
        memset(&fota_ecuinfo_list, 0x00, sizeof(fota_ecuinfo_list));
        ecuinfo_unlock();
        fota_vehi_ecu_info_flag = 2;
        fota_info("foton_update_ecu_info up finish");
    }

    if (fota_vehi_info_flag && tm_get_systick() >= fota_vehi_info_rpt_stime + 2 * 1000)
    {
        fota_ecuinfo_rpt_t *rpt = NULL;
        fota_info("fota vehi info need report, rpt cnt:%d[%s]", fota_vehi_info_rpt_cnt + 1,
              fota_get_date_str(ctm, sizeof(ctm), NULL));
        ecuinfo_lock();
        rpt = fota_ecuinfo_list + fota_vehi_info_rpt_cnt;
        memset(rpt, 0, sizeof(fota_ecuinfo_rpt_t));
        rpt->used = 1;
        rpt->tick = tm_get_systick();
        rpt->len = fota_vehiinfo_gen(rpt->data, sizeof(rpt->data), &rpt->tmpos);
        ecuinfo_unlock();
        fota_vehi_info_rpt_cnt++;
        fota_vehi_info_rpt_stime = tm_get_systick();
        if (fota_vehi_info_rpt_cnt >= FOTA_ECUINFO_LIST_SIZE)
        {
            fota_vehi_info_rpt_cnt = 0;
            fota_vehi_info_flag = 0;
        }
    }
}

int fota_ecuinfo_gen(uint8_t *buff, uint8_t *cnt)
{
    int len = 0, i;
    unsigned int ecucnt = 0;
    int fota_ecu_cnt = 0;
    foton_ecu_info_t fota_ecu_info[FOTA_MAX_ECU];
#ifndef FOTA_ECUINFO_TEST_PARA
    unsigned int tmplen = 0;
    char tmpbuf[64];
#endif

    //param num
    buff[len++] = 6;
    //1:name
    buff[len++] = FOTA_ECU_PID_NAME;
    buff[len++] = strlen(SYSTEM_NAME);
    memcpy(buff + len, SYSTEM_NAME, strlen(SYSTEM_NAME));
    len += strlen(SYSTEM_NAME);
    //2:whether tbox supports brushing the ECU
    buff[len++] = FOTA_ECU_PID_FLASH;
    buff[len++] = 1;
    buff[len++] = 0x01; //0x00:no suppot,0x01:suppot,0xff:invalid
    //3:Drawing no
#ifndef FOTA_ECUINFO_TEST_PARA
    tmplen = 14;
    memset(tmpbuf, 0, sizeof(tmpbuf));
#ifdef FOTON_AUTO_REG
    cfg_get_eol_para(EOL_CFG_ITEM_PART_NUM, tmpbuf, &tmplen);
#else
    cfg_get_para(CFG_ITEM_PART_NUM, tmpbuf, (unsigned int *)&tmplen);
#endif
    buff[len++] = FOTA_ECU_PID_PARTNO;
    buff[len++] = 13;
    memcpy(buff + len, tmpbuf, 13);
    len += 13;
#else
    buff[len++] = FOTA_ECU_PID_PARTNO;
    buff[len++] = strlen("P179400000001");
    memcpy(buff + len, "P179400000001", strlen("P179400000001"));
    len += strlen("P179400000001");
#endif
    //4:supplier code
#ifndef FOTA_ECUINFO_TEST_PARA
    tmplen = 5;
    memset(tmpbuf, 0, sizeof(tmpbuf));
#ifdef FOTON_AUTO_REG
    cfg_get_eol_para(EOL_CFG_ITEM_SUPPLIER_CODE, tmpbuf, &tmplen);
#else
    memcpy(tmpbuf, SUPPLIER_CODE, tmplen);
#endif
    buff[len++] = FOTA_ECU_PID_SUPPLIER;
    buff[len++] = 5;
    memcpy(buff + len, tmpbuf, 5);
    len += 5;
#else
    buff[len++] = FOTA_ECU_PID_SUPPLIER;
    buff[len++] = strlen("A6878");
    memcpy(buff + len, "A6878", strlen("A6878"));
    len += strlen("A6878");
#endif
    //TODO 5: hw version
#ifndef FOTA_ECUINFO_TEST_PARA
    tmplen = 17;
    memset(tmpbuf, 0, sizeof(tmpbuf));
    cfg_get_para(CFG_ITEM_FTEOL_HW_VERSION, tmpbuf, &tmplen);
    buff[len++] = FOTA_ECU_PID_HWVER;
    buff[len++] = 17;
    memcpy(buff + len, tmpbuf, 17);
    len += 17;
#else
    buff[len++] = FOTA_ECU_PID_HWVER;
    buff[len++] = strlen("P1794A6878H001002");
    memcpy(buff + len, "P1794A6878H001002", strlen("P1794A6878H001002"));
    len += strlen("P1794A6878H001002");
#endif
    //TODO 6:sw version
#ifndef FOTA_ECUINFO_TEST_PARA
    tmplen = 17;
    memset(tmpbuf, 0, sizeof(tmpbuf));
    cfg_get_para(CFG_ITEM_FTEOL_SW_VERSION, tmpbuf, &tmplen);
    buff[len++] = FOTA_ECU_PID_SWVER;
    buff[len++] = 17;
    memcpy(buff + len, tmpbuf, 17);
    len += 17;
#else
    buff[len++] = FOTA_ECU_PID_SWVER;
    buff[len++] = strlen("P1794A6878S001002");
    memcpy(buff + len, "P1794A6878S001002", strlen("P1794A6878S001002"));
    len += strlen("P1794A6878S001002");
#endif
    ecucnt++;

    fota_ecu_cnt = foton_get_ecu_info(fota_ecu_info, FOTA_MAX_ECU);
    fota_info("fota get ecu info cnt:%d", fota_ecu_cnt);

    //TODO ecu info wait set
    for (i = 0; i < fota_ecu_cnt; i++)
    {
        //param num
        buff[len++] = 6;
        //1:name
        buff[len++] = FOTA_ECU_PID_NAME;
        buff[len++] = strlen(fota_ecu_info[i].name);
        memcpy(buff + len, fota_ecu_info[i].name, strlen(fota_ecu_info[i].name));
        len += strlen(fota_ecu_info[i].name);
        //2:whether tbox supports brushing the ECU
        buff[len++] = FOTA_ECU_PID_FLASH;
        buff[len++] = 1;
        buff[len++] = 0x01; //0x00:no suppot,0x01:suppot,0xff:invalid
        //3:Drawing no
        buff[len++] = FOTA_ECU_PID_PARTNO;
        buff[len++] = strlen(fota_ecu_info[i].partno);
        memcpy(buff + len, fota_ecu_info[i].partno, strlen(fota_ecu_info[i].partno));
        len += strlen(fota_ecu_info[i].partno);
        //4:supplier code
        buff[len++] = FOTA_ECU_PID_SUPPLIER;
        buff[len++] = strlen(fota_ecu_info[i].supplier);
        memcpy(buff + len, fota_ecu_info[i].supplier, strlen(fota_ecu_info[i].supplier));
        len += strlen(fota_ecu_info[i].supplier);
        //TODO 5: hw version
        buff[len++] = FOTA_ECU_PID_HWVER;
        buff[len++] = strlen(fota_ecu_info[i].hwver);
        memcpy(buff + len, fota_ecu_info[i].hwver, strlen(fota_ecu_info[i].hwver));
        len += strlen(fota_ecu_info[i].hwver);
        //TODO 6:sw version
        buff[len++] = FOTA_ECU_PID_SWVER;
        buff[len++] = strlen(fota_ecu_info[i].swver);
        memcpy(buff + len, fota_ecu_info[i].swver, strlen(fota_ecu_info[i].swver));
        len += strlen(fota_ecu_info[i].swver);
        ecucnt++;
    }

    *cnt = ecucnt;

    return len;
}

int fota_vehiinfo_gen(uint8_t *data, int size, uint16_t *tmpos)
{
    int len = 0;
    RTCTIME time;

    tm_get_abstime(&time);
    data[len++] = 1; //OTA type:OTA 3.0
    *tmpos = len;
    data[len++] = BYTE2BCD(time.year - 2000); //BCD time
    data[len++] = BYTE2BCD(time.mon);
    data[len++] = BYTE2BCD(time.mday);
    data[len++] = BYTE2BCD(time.hour);
    data[len++] = BYTE2BCD(time.min);
    data[len++] = BYTE2BCD(time.sec);
    //TODO hmi type?
    // data[len++] = 1; //hmi type;0:bubiaoji,1:yibiao,2:duomeiti,3:wu hmi,FF:unknow
    data[len++] = fota_hmi_type_to_tsp;
    fota_info("fota_hmi_priority.result:%d, hmi type:%d", fota_hmi_priority.result, data[len - 1]);
    data[len++] = fota_vehi_type;
    fota_info("vehicle type:0x%02X", fota_vehi_type);

    len += (1 + fota_ecuinfo_gen(data + len + 1, data + len));

    return len;
}

int fota_vehi_info_dtime_valid_chk(fota_ecuinfo_rpt_t *rpt)
{
    RTCTIME time;

    memset(&time, 0, sizeof(RTCTIME));
    tm_get_abstime(&time);
    if ((time.year < 2001) || (dev_syn_time_src() == UNSET_TIME))
    {
        return 1;
    }

    if (!rpt->data[rpt->tmpos])
    {
        uint8_t *buf = rpt->data + rpt->tmpos;
        memset(&time, 0, sizeof(RTCTIME));
        fota_get_monitor_time(rpt->tick, &time);
        buf[0] = dec_to_bcd(time.year - 2000);
        buf[1] = dec_to_bcd(time.mon);
        buf[2] = dec_to_bcd(time.mday);
        buf[3] = dec_to_bcd(time.hour);
        buf[4] = dec_to_bcd(time.min);
        buf[5] = dec_to_bcd(time.sec);
        fota_info("fota vehi info data time is invalid, re-calibrate");
    }

    return 0;
}

//A request is reported within 1 minute after the terminal is powered on.
int fota_vehi_info_report(ft_stat_t *state)
{
    int res = 0, i;
    int len = 0, len1 = 0, len2 = 0;
    uint8_t data[FOTA_ECU_VER_REPORT_MAX];
    RTCTIME time;
    fota_ecuinfo_rpt_t *rpt = NULL;

    if (ecuinfo_trylock())
    {
        return 1;
    }

    //TODO
    for (i = 0; i < FOTA_ECUINFO_LIST_SIZE; i++)
    {
        if (fota_ecuinfo_list[i].used)
        {
            rpt = fota_ecuinfo_list + i;
            break;
        }
    }

    if(!rpt)
    {
        ecuinfo_unlock();
        return 0;
    }

    //TODO fota_vehi_info_dtime_valid_chk
    if(fota_vehi_info_dtime_valid_chk(rpt))
    {
        ecuinfo_unlock();
        return 2;
    }

    memset(data, 0, sizeof(data));

    len1 = ft_pack_head(0x0E, 0xFE, data);
    len = len1 + 2;

    tm_get_abstime(&time);
    data[len++] = time.year - 2000;
    data[len++] = time.mon;
    data[len++] = time.mday;
    data[len++] = time.hour;
    data[len++] = time.min;
    data[len++] = time.sec;

    fota_vehi_info_flowid = fotaft_cust_ext_flowid();
    data[len++] = fota_vehi_info_flowid >> 16;
    data[len++] = fota_vehi_info_flowid >> 8;
    data[len++] = fota_vehi_info_flowid;

    data[len++] = FOTA_CUST_PROT_MAJ_VER;
    data[len++] = FOTA_CUST_PROT_RVS_VER;
    //[CARXML_STEP2:up_0x879F]
    data[len++] = FOTA_CUST_MSGID_VEHI_INFO >> 8;
    data[len++] = FOTA_CUST_MSGID_VEHI_INFO & 0xFF;
    len2 = len;
    len += 2;

    if(rpt->len > FOTA_ECU_VER_REPORT_MAX)
    {
        fota_error("ECU ver info updata len: %d ", rpt->len + len);
        return 0;
    }
    memcpy(data + len, rpt->data, rpt->len);
    len += rpt->len;

    data[len2]     = (len - len2 - 2) >> 8;
    data[len2 + 1] = len - len2 - 2;

    data[len1]     = (len - len1 - 2) >> 8;
    data[len1 + 1] = len - len1 - 2;

    data[len] = ft_checksum(data + 2, len - 2);
    len++;

    res = sock_send(state->socket, data, len, NULL);

    fota_dump("FOTA vehi info", data, len, 1);

    if (res < 0)
    {
        fota_info("socket send error, reset protocol");

        ft_reset(state);
        ecuinfo_unlock();
        return -1;
    }
    else if (res == 0)
    {
        fota_info("unack list is full, send is canceled");
    }
    else
    {
        //TODO Retry sending if not successful
        fota_info("fota vehi info send succeed");
    }

    memset(rpt, 0, sizeof(fota_ecuinfo_rpt_t));

    ecuinfo_unlock();

    return 0;
}

int fota_tsp_general_reply(ft_stat_t *state, int dir, uint8_t *data, int len)
{
    int res = 0;
    uint8_t sdata[1024];
    int slen, tmp;

    slen = ft_pack_head(0x84, dir, sdata);
    tmp = slen;

    slen += 2;
    memcpy(sdata + slen, data, 13);
    slen += 13;
    sdata[slen++] = 0;
    sdata[slen++] = 0;

    sdata[tmp] = (slen - tmp - 2) >> 8;
    sdata[tmp + 1] = slen - tmp - 2;

    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;

    res = sock_send(state->socket, sdata, len, NULL);

    fota_dump("fota general reply", sdata, slen, 1);

    if (res < 0)
    {
        fota_info("socket send error, reset protocol");

        ft_reset(state);
        return -1;
    }
    else if (res == 0)
    {
        fota_info("unack list is full, send is canceled");
    }
    else
    {
        //TODO Retry sending if not successful
        fota_info("fota general reply send succeed");
    }

    return res;
}


static int fota_ftpxml_test(int argc, const char **argv)
{
    char filenamebuf[128];
    memset(filenamebuf,0,sizeof(filenamebuf));
    if (0 == argc)
    {
        shellprintf(" error:fotaftpxml error!\r\n");
        shellprintf(" usage: fotaftpxml [option]\r\n");
        shellprintf("    option: 1  - ftp get xml file\r\n");
        shellprintf("            0  - delete tbox xml file\r\n");
        return SHELL_INVALID_PARAMETER;
    }else if(1 == argc){
        //fota_info("ftp xml cmd = 0x%X",argv[0][0]);
        if (argv[0][0] == '0')
        {
            filenamebuf[0] = '0';
            cfg_set_by_id(CFG_ITEM_XML_FILE_VERSION, filenamebuf, sizeof(filenamebuf), 0);
            shellprintf("XML_FILE_VERSION clear\r\n");
        }
        else if (argv[0][0] == '1')
        {
            ft_ftp_request(&fota_upg_xml);
        }
     }else if(2 == argc){
        if((argv[0][0] == '1')&&(strlen(argv[1]) < sizeof(filenamebuf))){
            strcpy(filenamebuf,argv[1]);
            cfg_set_by_id(CFG_ITEM_XML_FILE_VERSION, filenamebuf, sizeof(filenamebuf), 0);
            shellprintf("XML_FILE_VERSION set\r\n");
        }
    }
    return 0;
}

int fota_ftpxml_check_result(void)
{
    char *filename = NULL;
    char *lastSlash = NULL;
    fota_info("fota ftpxml check result");
    if(!file_exists(XML_CFG_BUS_DOWN))
    {
        fota_info("ftp xml file not exist");
        return(-1);
    }
    lastSlash = strrchr(fota_upg_xml.ftp_path, '/');
    if(lastSlash != NULL)
    {
        filename = lastSlash + 1;
        fota_info("ftp xml file name = %s",filename);
    }
    if(filename)
    {
        int rs = 0;
         if(file_exists(XML_CFG_BUS_DOWN)){
            char filenamebuf[CAR_XML_VER_LEN];
            rs = file_copy(XML_CFG_BUS_DOWN,XML_CFG_BUS_FILE);
            rs |= file_copy(XML_CFG_BUS_DOWN,XML_BACK_CFG_BUS_FILE);
            if(rs == 0){
                memset(filenamebuf,0,sizeof(filenamebuf));
                memcpy(filenamebuf,filename,strlen(filename));
                fota_info("cfg set xml ver=%s",filenamebuf);   
                if(cfg_set_by_id(CFG_ITEM_XML_FILE_VERSION, filenamebuf, sizeof(filenamebuf), 0))
                {
                    rs = -1;
                    fota_error("cfg set xml version failed");
                    if(file_exists(XML_CFG_BUS_FILE)){
                        unlink(XML_CFG_BUS_FILE);
                        fota_info("delete xml");
                    }
                    if(file_exists(XML_BACK_CFG_BUS_FILE)){
                        unlink(XML_BACK_CFG_BUS_FILE);
                        fota_info("delete xml back");
                    }
                }
                else    //[CARXML_STEP6:repeat_0x879F_up_version]
                {   
                    if((fota_upg_xml.ftp_fpath) && (chmod(fota_upg_xml.ftp_fpath, 0777) == 0))
                    {
                        fota_info("cfg set xml mode ok");
                    }
                }
            }
        }else{
            rs = -1;
        }
        fota_info("cfg set xml rs=%d",rs);
        if(rs == 0){
            item_info_t info[FOTA_MAX_ECU];
            fota_upgxmlst_pack_gen_put(OTA_ST_DOWN_SUC,100);
            rs = fota_load_fota_bus_file(XML_BUS_FILE_INTER, XML_CFG_BUS_DOWN, info);
            if(rs == 0){
                fota_upgxmlst_pack_gen_put(OTA_ST_PKG_VRFY_SUC,100);
                ecu_upgrade_finish_report_ecu_info_flag = FOTA_DOWN_FILE_TYPE_XML;
            }else{
                fota_upgxmlst_pack_gen_put(OTA_ST_FTP_FILE_ERR,100);
            }
            fota_info("report ecu info again by upgrade xml flag=%d rs=%d",ecu_upgrade_finish_report_ecu_info_flag,rs);
        }else{
            fota_upgxmlst_pack_gen_put(OTA_ST_FTP_FILE_ERR,100);
        }
    }
    if(file_exists(XML_CFG_BUS_DOWN)){
        unlink(XML_CFG_BUS_DOWN);
        fota_info("delete xml down");
    }
    return 0;
}

int fota_upg_task_notify(ft_stat_t *state, uint8_t *data, int len)
{
    int res = 0, parcnt = 0;
    uint8_t  *pdat = data + 15;
    // uint32_t flowid = (*(data + 6) << 16) + (*(data + 7) << 8) + *(data + 8);
    // uint16_t cust_msgid = (*(data + 11) << 8) + *(data + 12);
    fota_upg_task_t task;
    fota_ftp_param_t ftpparam;
    uint32_t xml_mask = 0;
    // fota_dump("fota task data:", data, len, 1);
    if (pdat[1] == FOTA_DOWN_FILE_TYPE_OTA)
    {
        memcpy(&task, &fota_upg_task, sizeof(task));
        task.ecucnt = 0;
        task.tasktype = *pdat++;
        fota_info("fota task     tasktype:%d", task.tasktype);
        task.filetype = *pdat++;
        fota_info("fota task     filetype:%d", task.filetype);
        task.tasknolen = *pdat++;
        fota_info("fota task    tasknolen:%d", task.tasknolen);
        if (task.tasknolen > sizeof(task.taskno))
        {
            fota_info("fota task no len(%d) error", task.tasknolen);
            res = -1;
            goto task_exit;
        }
        memcpy(task.taskno, pdat, task.tasknolen);
        pdat += task.tasknolen;
        fota_info("fota task       taskno:%s", task.taskno);
        if (task.tasktype != FOTA_TASK_UPGRADE)
        {
            task.tasknolen = fota_upg_task.tasknolen;
            strcpy((char *)task.taskno, (const char *)fota_upg_task.taskno);
        }
        parcnt = *pdat++;
        fota_info("fota task       parcnt:%d", parcnt);

        if (parcnt)
        {
            int i, parlen, tmp, parid;
            uint8_t tmpstr[256];
            for (i = 0; i < parcnt && !res; i++)
            {
                memset(tmpstr, 0, sizeof(tmpstr));
                parid = *pdat++;
                parlen = *pdat++;
                fota_info("fota task        parid:%d, parlen:%d", parid, parlen);
                switch (parid)
                {
                    case 1:
                    {
                        task.chkcodelen = parlen;
                        if (task.chkcodelen >= sizeof(task.chkcode))
                        {
                            fota_info("fota upgrade check code length(%d) error", task.chkcodelen);
                            task.chkcodelen = sizeof(task.chkcode) - 1;
                            res = -1;
                        }
                        memcpy(task.chkcode, pdat, task.chkcodelen);
                        fota_hex_to_str(task.chkcode, task.chkcodelen, tmpstr);
                        fota_info("fota task      chkcode:%s", tmpstr);
                    }
                    break;
                    case 2:
                    {
                        //example:http://obs.cn-north-1.myhuaweicloud.com;foton-ota-test;cd3bcd1749504f5a9de412f0cbb2196a/77b8afd488e14a1a9b2070d2f3937390;
                        memcpy(task.url, pdat, parlen >= sizeof(task.url) ? sizeof(task.url) - 1 : parlen);
                        fota_info("fota task          url:%s", task.url);
                        if (3 != sscanf((const char *)task.url, "http://%[^;];%[^;];%[^;]",
                                        task.obs_addr.req_path, task.obs_addr.bucket, task.obs_addr.kucket) && 
                            3 != sscanf((const char *)task.url, "https://%[^;];%[^;];%[^;]",
                                        task.obs_addr.req_path, task.obs_addr.bucket, task.obs_addr.kucket))
                        {
                            fota_info("fota parse url parid[%d] failed", parid);
                            res = -1;
                        }
                        else
                        {
                            uint8_t tbox_vin[32] = {0};
                            uint8_t tbox_sn[32] = {0};
                            ft_uds_did_get_vin(tbox_vin,sizeof(tbox_vin));
                            ft_uds_did_get_terminal_sn(tbox_sn, sizeof(tbox_sn));
                            sprintf((char *)task.obs_addr.tbox_id, "%s-%s", tbox_vin, tbox_sn);
                            sprintf((char *)task.obs_addr.kucket, "%s/%s", task.obs_addr.kucket, task.obs_addr.tbox_id);
                            snprintf((char *)task.obs_addr.obsurl, sizeof(task.obs_addr.obsurl), "%s://%s.%s/%s",
                                    (!strncmp((const char *)task.url, "https", 5)) ? "https" : "http",
                                    task.obs_addr.bucket,
                                    task.obs_addr.req_path,
                                    task.obs_addr.kucket);
                            fota_info("fota task obs  tbox_id:%s", task.obs_addr.tbox_id);
                            fota_info("fota task obs req_path:%s", task.obs_addr.req_path);
                            fota_info("fota task obs   bucket:%s", task.obs_addr.bucket);
                            fota_info("fota task obs   kucket:%s", task.obs_addr.kucket);
                            fota_info("fota task obs   obsurl:%s", task.obs_addr.obsurl);
                        }
                    }
                    break;
                    case 3:
                    {
                        tmp = parlen;
                        // if (tmp > 32)
                        // {
                        //     fota_info("fota upgrade md5 length(%d) error", tmp);
                        //     tmp = 32;
                        // }
                        // memcpy(task.md5, pdat, tmp);
                        // fota_str_to_hex(task.md5, tmp, task.md5hex);
                        if (tmp > 16)
                        {
                            fota_info("fota upgrade md5 length(%d) error", tmp);
                            tmp = 16;
                        }
                        memcpy(task.md5hex, pdat, tmp);
                        fota_hex_to_str(task.md5hex, tmp, tmpstr);
                        memset(task.md5, 0, sizeof(task.md5));
                        memcpy(task.md5, tmpstr, 32);
                        fota_info("fota task          md5:%s", tmpstr);
                    }
                    break;
                    case 4:
                    {
                        fota_hex_to_str(pdat, 4, tmpstr);
                        task.pkgsize = (pdat[0] << 24) | (pdat[1] << 16) | (pdat[2] << 8) | pdat[3];
                        fota_info("fota task      pkgsize:%s(%d)", tmpstr, task.pkgsize);
                    }
                    break;
                    case 5:
                    {
                        task.cert = *pdat;
                        fota_info("fota task         cert:%d", task.cert);
                    }
                    break;
                    case 6:
                    {
                        int pi = 0;
                        tmp = 0;
                        fota_hex_to_str(pdat, 6, tmpstr);
                        fota_info("fota task       indate:%s", tmpstr);
                        task.indate[tmp++] = pdat[pi++];
                        task.indate[tmp++] = pdat[pi++];
                        task.indate[tmp++] = pdat[pi++];
                        task.indate[tmp++] = pdat[pi++];
                        task.indate[tmp++] = pdat[pi++];
                        task.indate[tmp++] = pdat[pi++];
                    }
                    break;
                    case 7:
                    {
                        char tmpbuf[512] = {0};
                        memcpy(tmpbuf, pdat, parlen);
                        fota_info("fota task    ecuinf[%d]:%s", task.ecucnt, tmpbuf);
                        if (6 == sscanf((const char *)tmpbuf, "%[^;];%[^;];%[^;];%[^;];%[^;];%s",
                                        task.ecuinf[task.ecucnt].name, task.ecuinf[task.ecucnt].partno,
                                        task.ecuinf[task.ecucnt].supplier, task.ecuinf[task.ecucnt].hwver,
                                        task.ecuinf[task.ecucnt].curswver, task.ecuinf[task.ecucnt].tarswver))
                        {
                            task.ecucnt++;
                        }
                        else
                        {
                            fota_info("fota parse ecuinf parid[%d] failed", parid);
                            res = -1;
                        }
                    }
                    break;
                    case 8:
                    {
                        char tmpbuf[512] = {0};
                        memcpy(tmpbuf, pdat, parlen);
                        fota_info("fota task    ecuinf[%d]:%s", task.ecucnt, tmpbuf);
                        if (6 == sscanf((const char *)tmpbuf, "%[^;];%[^;];%[^;];%[^;];%[^;];%s",
                                        task.ecuinf[task.ecucnt].name, task.ecuinf[task.ecucnt].partno,
                                        task.ecuinf[task.ecucnt].supplier, task.ecuinf[task.ecucnt].hwver,
                                        task.ecuinf[task.ecucnt].curswver, task.ecuinf[task.ecucnt].tarswver))
                        {
                            task.ecucnt++;
                        }
                        else
                        {
                            fota_info("fota parse ecuinf parid[%d] failed", parid);
                            res = -1;
                        }
                    }
                    break;
                    case 9:
                    {
                        char tmpbuf[512] = {0};
                        memcpy(tmpbuf, pdat, parlen);
                        fota_info("fota task    ecuinf[%d]:%s", task.ecucnt, tmpbuf);
                        if (6 == sscanf((const char *)tmpbuf, "%[^;];%[^;];%[^;];%[^;];%[^;];%s",
                                        task.ecuinf[task.ecucnt].name, task.ecuinf[task.ecucnt].partno,
                                        task.ecuinf[task.ecucnt].supplier, task.ecuinf[task.ecucnt].hwver,
                                        task.ecuinf[task.ecucnt].curswver, task.ecuinf[task.ecucnt].tarswver))
                        {
                            task.ecucnt++;
                        }
                        else
                        {
                            fota_info("fota parse ecuinf parid[%d] failed", parid);
                            res = -1;
                        }
                    }
                    break;
                    case 10:
                    {
                        char tmpbuf[512] = {0};
                        memcpy(tmpbuf, pdat, parlen);
                        fota_info("fota task    ecuinf[%d]:%s", task.ecucnt, tmpbuf);
                        if (6 == sscanf((const char *)tmpbuf, "%[^;];%[^;];%[^;];%[^;];%[^;];%s",
                                        task.ecuinf[task.ecucnt].name, task.ecuinf[task.ecucnt].partno,
                                        task.ecuinf[task.ecucnt].supplier, task.ecuinf[task.ecucnt].hwver,
                                        task.ecuinf[task.ecucnt].curswver, task.ecuinf[task.ecucnt].tarswver))
                        {
                            task.ecucnt++;
                        }
                        else
                        {
                            fota_info("fota parse ecuinf parid[%d] failed", parid);
                            res = -1;
                        }
                    }
                    break;
                    case 11:
                    {
                        char tmpbuf[512] = {0};
                        memcpy(tmpbuf, pdat, parlen);
                        fota_info("fota task    ecuinf[%d]:%s", task.ecucnt, tmpbuf);
                        if (6 == sscanf((const char *)tmpbuf, "%[^;];%[^;];%[^;];%[^;];%[^;];%s",
                                        task.ecuinf[task.ecucnt].name, task.ecuinf[task.ecucnt].partno,
                                        task.ecuinf[task.ecucnt].supplier, task.ecuinf[task.ecucnt].hwver,
                                        task.ecuinf[task.ecucnt].curswver, task.ecuinf[task.ecucnt].tarswver))
                        {
                            task.ecucnt++;
                        }
                        else
                        {
                            fota_info("fota parse ecuinf parid[%d] failed", parid);
                            res = -1;
                        }
                    }
                    break;
                    case 12:
                    {
                        char tmpbuf[512] = {0};
                        memcpy(tmpbuf, pdat, parlen);
                        fota_info("fota task       obskey:%s", tmpbuf);
                        if (3 != sscanf(tmpbuf, "%[^;];%[^;];%[^;]", task.obsak, task.obssk, task.obsask))
                        {
                            fota_info("fota parse obakey parid[%d] failed", parid);
                            res = -1;
                        }
                    }
                    break;

                    default:
                        fota_info("fota upg task parid[%d] unknown", parid);
                        res = -1;
                        break;
                }
                pdat += parlen;
                fota_info("\r\n");
            }
        }

        if (!res)
        {
            if (task.tasktype == FOTA_TASK_CANCEL)
            {
                if (!fota_upg_task.taskst)
                {
                    fota_info("fota task notify tasktype[%d] is cancel, but upg task is idle", task.tasktype);
                    goto task_exit;
                }
                if (fota_upg_task_taskst_get() >= FOTA_TASKST_UPGRADE ||
                    strcmp((const char *)task.taskno, (const char *)fota_upg_task.taskno))
                {
                    fota_info("fota task notify tasktype[%d] is cancel, but upg task isn't idle or taskno isn't match",
                                task.tasktype);
                    goto task_exit;
                }
                fota_upg_task_tsp_cancel = 1;
                fota_info("fota task notify tasktype[%d] is cancel", task.tasktype);
                //TODO wait process
            }
            else if (task.tasktype == FOTA_TASK_UPGRADE)
            {
                fota_info("fota task notify tasktype[%d] is upgrade", task.tasktype);
                if (fota_upg_task.taskst)
                {
                    fota_info("fota upg task is busy, taskst[%d]", fota_upg_task.taskst);
                    goto task_exit;
                }
                fota_upgst_fail_file_del();
                memcpy(&fota_upg_task, &task, sizeof(fota_upg_task));
                fota_upgst_set_ecu_num(0xFF, 0xFF);
                fota_upg_task_part_para_init();
                fota_upgst_rpt_recv_ntfy();
                fota_upg_task_taskst_set(FOTA_TASKST_DOWN_ING, 1);
                fota_file_down_obs_key_err_reset(1);
                fota_file_down_task_set(0, __FUNCTION__);
            }
            else if (task.tasktype == FOTA_TASK_SET_OBSKEY)
            {
                strcpy((char *)fota_upg_task.obsak, (char *)task.obsak);
                strcpy((char *)fota_upg_task.obssk, (char *)task.obssk);
                strcpy((char *)fota_upg_task.obsask, (char *)task.obsask);
                fota_para_recv_save(1);
                if (FOTA_TASKST_IDLE != fota_upg_task.taskst)
                {
                    fota_upgst_rpt_obskey_rcvd();
                    if (FOTA_TASKST_DOWN_ING == fota_upg_task.taskst || FOTA_TASKST_DOWN_SUC == fota_upg_task.taskst)
                    {
                        fota_file_down_task_set(0, __FUNCTION__);
                    }
                }
                fota_info("fota task notify tasktype[%d] is set obskey", task.tasktype);
            }
            else
            {
                fota_info("fota task notify tasktype[%d] is invalid", task.tasktype);
            }
        }
    }
    else if (pdat[1] == FOTA_DOWN_FILE_TYPE_XML)
    {
        xml_mask = 0;
        memcpy(&ftpparam,&fota_upg_xml,sizeof(ftpparam));
        ftpparam.tasktype = *pdat++;
        fota_info("xml task     tasktype:%d", ftpparam.tasktype);
        ftpparam.filetype = *pdat++;
        fota_info("xml task     filetype:%d", ftpparam.filetype);
        ftpparam.tasknolen = *pdat++;
        fota_info("xml task    tasknolen:%d", ftpparam.tasknolen);
        if (ftpparam.tasknolen > sizeof(ftpparam.taskno))
        {
            fota_info("xml task no len(%d) error", ftpparam.tasknolen);
            res = -1;
            goto task_exit;
        }
        memcpy(ftpparam.taskno, pdat, ftpparam.tasknolen);
        pdat += ftpparam.tasknolen;
        fota_info("xml task       taskno:%s", ftpparam.taskno);
        parcnt = *pdat++;
        fota_info("xml task       parcnt:%d", parcnt);
        if (parcnt)
        {
            int i = 0;
            int j = 0;
            int  parlen, parid;
            char tmpbuf[256] = {0};
            for (j = 0; j < parcnt && !res; j++)
            {
                parid = *pdat++;
                parlen = *pdat++;
                fota_info("xml task parid:%d, parlen:%d", parid, parlen);
                memset(tmpbuf,0,sizeof(tmpbuf));        //20241023
                memcpy(tmpbuf, pdat, parlen);
                i = strlen(tmpbuf);
                switch (parid)
                {
                    case FOTA_PARAM_ID_DOWN_METHOD:     //20241023
                    {
                        if(i)
                        {
                            fota_info("down method:%d",tmpbuf[0]);
                        }
                    }
                    break;
                    case FOTA_PARAM_ID_FTP_HOST:
                    {   //ftp_host
                        fota_info("xml task ftp_host:%s",tmpbuf);
                        if ( (i > 1) && (i < sizeof(ftpparam.ftp_host)))
                        {
                            memset(ftpparam.ftp_host,0,sizeof(ftpparam.ftp_host));
                            strcpy((char *)ftpparam.ftp_host,tmpbuf);
                            xml_mask |= 1 << FOTA_PARAM_ID_FTP_HOST;
                        }
                        else
                        {
                            fota_info("fota parse ftp_host parid[%d] failed", parid);
                            res = -1;
                        }
                    }
                    break;
                    case FOTA_PARAM_ID_FTP_PORT:   
                    {   //ftp_port
                        fota_info("xml task ftp_port:%s",tmpbuf);
                        if ( (i > 1) && (i < sizeof(ftpparam.ftp_port)))
                        {
                            memset(ftpparam.ftp_port,0,sizeof(ftpparam.ftp_port));
                            strcpy((char *)ftpparam.ftp_port,tmpbuf);
                            xml_mask |= 1 << FOTA_PARAM_ID_FTP_PORT;
                        }
                        else
                        {
                            fota_info("fota parse ftp_port[%d] failed", parid);
                            res = -1;
                        }
                    }
                    break;
                    case FOTA_PARAM_ID_FTP_USER:  
                    {   //ftp_user 
                        fota_info("xml task ftp_user:%s",tmpbuf);
                        if ( (i > 1) && (i < sizeof(ftpparam.ftp_user)))
                        {
                            memset(ftpparam.ftp_user,0,sizeof(ftpparam.ftp_user));
                            strcpy((char *)ftpparam.ftp_user,tmpbuf);
                            xml_mask |= 1 << FOTA_PARAM_ID_FTP_USER;
                        }
                        else
                        {
                            fota_info("fota parse ftp_user parid[%d] failed", parid);
                            res = -1;
                        }
                    }
                    break;
                    case FOTA_PARAM_ID_FTP_PSWD:   
                    {   //ftp_pswd
                        fota_info("xml task ftp_pswd:%s",tmpbuf);
                        if ( (i > 1) && (i < sizeof(ftpparam.ftp_pswd)))
                        {
                            memset(ftpparam.ftp_pswd,0,sizeof(ftpparam.ftp_pswd));
                            strcpy((char *)ftpparam.ftp_pswd,tmpbuf);
                            xml_mask |= 1 << FOTA_PARAM_ID_FTP_PSWD;
                        }
                        else
                        {
                            fota_info("fota parse ftp_pswd parid[%d] failed", parid);
                            res = -1;
                        }
                    }
                    break;
                    case FOTA_PARAM_ID_FTP_PATH:    
                    {   //ftp_path
                        fota_info("xml task ftp_path:%s,i=%d,savelen=%d", tmpbuf,i);
                        if ( (i >= 61) && (i < sizeof(ftpparam.ftp_path)))
                        {   //VIN[17]+TERMID[12]+XMLVER[32] [20241106]
                            memset(ftpparam.ftp_path,0,sizeof(ftpparam.ftp_path));
                            xml_mask |= 1 << FOTA_PARAM_ID_FTP_PATH;
                            strcpy((char *)ftpparam.ftp_path,tmpbuf);
                        }
                        else
                        {
                            fota_info("fota parse ftp_path parid[%d] failed", parid);
                            res = -1;
                        }
                    }
                    break;

                    default:
                        fota_info("fota upg task parid[%d] unknown len=%d", parid,i);
                        break;
                }
                pdat += parlen;
                fota_info("\r\n");
            }
            fota_info("fota upg type=%d(%d),xml mask=%X(%X)",ftpparam.tasktype,FOTA_TASK_UPGRADE,xml_mask,FOTA_PARAM_FTP_MASK);
        }
        if((ftpparam.tasktype == FOTA_TASK_UPGRADE)&&((xml_mask & FOTA_PARAM_FTP_MASK) == FOTA_PARAM_FTP_MASK)) 
        {   //[CARXML_STEP5:fetch_ftp_file]
            if(file_exists(XML_CFG_BUS_DOWN))
            {
                unlink(XML_CFG_BUS_DOWN);
                fota_info("delete xml at first");
            }
            memcpy(&fota_upg_xml,&ftpparam,sizeof(ftpparam));
            ft_ftp_request(&fota_upg_xml);
        }
    }
task_exit:
    fota_tsp_general_reply(state, res ? 0x02 : 0x01, data, len);
    fota_info("tsp general reply res=%d len=%d file=%d task=%d",res,len,ftpparam.filetype,ftpparam.tasktype);
    if((ftpparam.tasktype == FOTA_TASK_UPGRADE)&&((xml_mask & FOTA_PARAM_FTP_MASK) != FOTA_PARAM_FTP_MASK)){
        fota_upgxmlst_pack_gen_put(OTA_ST_FTP_DOWN_ERR,0);
        fota_info("xml ftp param erro=%X",xml_mask);
    }
    return res;
}

#define FOTA_UPGST_LIST_SIZE                     (10)
#define FOTA_RPT_ACK_TMO                         (3)

typedef struct
{
    uint8_t  used;
    uint8_t  retry;
    uint32_t flowid;
    uint64_t rpttime;
    uint64_t tick; //reget the upgst data time after the time is valid
    int (*ack_proc)(int);
    fota_upgst_t data;
} fota_upgst_rpt_t;

static fota_upgst_rpt_t fota_upgst_list[FOTA_UPGST_LIST_SIZE];
static uint8_t upgst_put_idx = 0;
static uint8_t upgst_get_idx = 0;

static pthread_mutex_t     upgst_mtx;
#define upgst_lock()       pthread_mutex_lock(&upgst_mtx)
#define upgst_unlock()     pthread_mutex_unlock(&upgst_mtx)
#define upgst_trylock()    pthread_mutex_trylock(&upgst_mtx)

/*********************** fota upgrade faile state proc when power off or power on ****************/
#define FOTA_UPGST_FAIL_FILE   FOTA_TASK_DIR "/fota_upgst_fail.txt"
static int fota_upgst_fail_used = 0;
static fota_upgst_t fota_upgst_fail;

void fota_upgst_fail_init(void)
{
    fota_upgst_fail_used = 0;
    memset(&fota_upgst_fail, 0, sizeof(fota_upgst_fail));
}

int fota_upgst_fail_ack(int ack)
{
    fota_info("fota upgst fail data send succeed beacuse ack:%d", ack);
    fota_upgst_fail_init();

    return 0;
}

void fota_upgst_fail_set(fota_upgst_t *data)
{
    if (!fota_power_kl15_is_ok())
    {
        fota_upgst_t upgst;
        memset(&upgst, 0, sizeof(upgst));
        memcpy(&upgst, data, sizeof(upgst));
        upgst.filetype = 1;
        fota_get_bcd_time(upgst.time);
        upgst.tasknolen = fota_upg_task.tasknolen;
        if (upgst.tasknolen)
        {
            memcpy(upgst.taskno, fota_upg_task.taskno, upgst.tasknolen);
        }

        memcpy(&fota_upgst_fail, &upgst, sizeof(fota_upgst_fail));
        fota_upgst_fail_used = 1;
    }
    //直接存储，在收到升级状态的应答时若状态列表为空则删除
    fota_upgst_fail_save();
}

void fota_upgst_fail_file_del(void)
{
    if (file_exists(FOTA_UPGST_FAIL_FILE))
    {
        file_delete(FOTA_UPGST_FAIL_FILE);
    }
}

void fota_upgst_fail_save(void)
{
    FILE *fp;

    if (fota_upgst_fail_used)
    {
        if ((fp = fopen(FOTA_UPGST_FAIL_FILE, "w+")))
        {
            if (1 == fwrite(&fota_upgst_fail, sizeof(fota_upgst_fail), 1, fp))
            {
                fota_upgst_fail_used = 0;
            }
            fflush(fp);
            fclose(fp);
            fota_info("fota upgst fail file write %s", fota_upgst_fail_used ? "failed" : "succeed");
        }
        else
        {
            fota_error("fota upgst fail file open failed.%s", FOTA_UPGST_FAIL_FILE);
        }
    }
}

void fota_upgst_fail_read(void)
{
    struct stat file_info;
    FILE *fp;

    if (file_exists(FOTA_UPGST_FAIL_FILE))
    {
        memset(&file_info, 0, sizeof(file_info));
        if (stat(FOTA_UPGST_FAIL_FILE, &file_info) == 0 && file_info.st_size == sizeof(fota_upgst_t))
        {
            if ((fp = fopen(FOTA_UPGST_FAIL_FILE, "a+")))
            {
                if (1 != fread(&fota_upgst_fail, sizeof(fota_upgst_fail), 1, fp))
                {
                    fota_error("file(%s) read failed", FOTA_UPGST_FAIL_FILE);
                }
                else
                {
                    fota_info("file(%s) read succeed", FOTA_UPGST_FAIL_FILE);
                    fota_upgst_fail_used = 1;
                    fota_upgst_data_put(&fota_upgst_fail, fota_upgst_fail_ack);
                }
                fclose(fp);
            }
        }
        else
        {
            fota_error("file(%s) is exist but file size error(%d,%d)", FOTA_UPGST_FAIL_FILE, file_info.st_size, sizeof(fota_upgst_t));
            file_delete(FOTA_UPGST_FAIL_FILE);
        }
    }
    else
    {
        fota_error("file(%s) isn't exist", FOTA_UPGST_FAIL_FILE);
    }
}

/*********************** fota upgrade faile state proc when power off or power on ****************/

int fota_upgst_general_ack(int ack)
{
    fota_info("fota upgst general ack proc beacuse ack:%d", ack);
    return 0;
}

int fota_upgst_init(int phase)
{
    int ret = 0;

    switch (phase)
    {
	    case INIT_PHASE_INSIDE:
            pthread_mutex_init(&upgst_mtx, NULL);

            upgst_lock();
            upgst_put_idx = 0;
            upgst_get_idx = 0;
            memset(&fota_upgst_list, 0x00, sizeof(fota_upgst_list));
            fota_upgst_fail_init();
            upgst_unlock();
            fota_upgst_data_init();
            break;
	    case INIT_PHASE_RESTORE:
	        break;
	    case INIT_PHASE_OUTSIDE:
            fota_upgst_fail_read();
            fota_self_upgst_read();
            fota_info("init---->load upst file");
            ret |= shell_cmd_register("fotaupgst", fota_uptst_test, "fota upgst test");
            ret |= shell_cmd_register("fotaupginf", fota_upg_task_show, "fota upg task info show");
            ret |= shell_cmd_register("fotaftpxml", fota_ftpxml_test, "fota ftp get xml test");
	        break;
	    default:
	        break;
    }

    return ret;
}

static int fota_upgst_used_cnt(void)
{
    int cnt = 0;

    if (upgst_put_idx == upgst_get_idx)
    {
        cnt = fota_upgst_list[upgst_get_idx].used ? FOTA_UPGST_LIST_SIZE : 0;
    }
    else
    {
        cnt = (FOTA_UPGST_LIST_SIZE + upgst_put_idx - upgst_get_idx) % FOTA_UPGST_LIST_SIZE;
    }

    return cnt;
}

static int fota_upgst_get_put_idx(void)
{
    int cnt = fota_upgst_used_cnt();
    int flowid = fota_upgst_list[upgst_get_idx].flowid;

    if (cnt == FOTA_UPGST_LIST_SIZE)
    {
        if (flowid > FOTA_CUST_FLOWID_MAX)
        {
            fota_info("upgst is full, data[%d] is wait ack, flowid[0x%06X]", upgst_get_idx, flowid & FOTA_CUST_FLOWID_MAX);
        }
        else
        {
            fota_info("upgst is full, data[%d] is not report", upgst_get_idx);
        }
        fota_info("upgst is full, data[%d] is discarded", upgst_get_idx);
        upgst_get_idx = (upgst_get_idx + 1) % FOTA_UPGST_LIST_SIZE;
    }

    return upgst_put_idx;
}

void fota_upgst_put_show(fota_upgst_t *pdata)
{
    int len = 0;
    uint8_t data[1024] = {0};

    data[len++] = pdata->filetype;
    data[len++] = pdata->time[0];
    data[len++] = pdata->time[1];
    data[len++] = pdata->time[2];
    data[len++] = pdata->time[3];
    data[len++] = pdata->time[4];
    data[len++] = pdata->time[5];
    //pdata->tasknolen = 14; //Fixed length 14 in P203
    data[len++] = pdata->tasknolen;
    fota_info("fota task num len:%d", pdata->tasknolen);
    fota_info("fota task num  is:%s", pdata->taskno);
    if (pdata->tasknolen)
    {
        memcpy(data + len, pdata->taskno, pdata->tasknolen);
        len += pdata->tasknolen;
    }
    data[len++] = pdata->otast >> 8;
    data[len++] = pdata->otast;
    data[len++] = pdata->totalprog;
    data[len++] = pdata->ecucnt[0];
    data[len++] = pdata->ecucnt[1];
    data[len++] = pdata->ecunamelen;
    if (pdata->ecunamelen)
    {
        memcpy(data + len, pdata->ecuname, pdata->ecunamelen);
        len += pdata->ecunamelen;
    }
    data[len++] = pdata->ecust;
    data[len++] = pdata->ecuprog;
    data[len++] = pdata->errcnt;
    fota_info("fota upgst errcnt:%d", pdata->errcnt);
    if (pdata->errcnt)
    {
        memcpy(data + len, pdata->errcode, pdata->errcnt * 7);
        len += pdata->errcnt * 7;
    }

    fota_dump("upg data put:", data, len, 1);
}

int fota_upgst_data_put(fota_upgst_t *data, int (*ack_proc)(int))
{
    int ret = 0;
    int cnt = 0;

    upgst_lock();

    cnt = fota_upgst_used_cnt();
    fota_info("fota upgst data cnt:%d", cnt);
    fota_info("upgst_get_idx:%d, upgst_put_idx:%d", upgst_get_idx, upgst_put_idx);
    upgst_put_idx = fota_upgst_get_put_idx();
    memset(fota_upgst_list + upgst_put_idx, 0, sizeof(fota_upgst_t));
    memcpy(&fota_upgst_list[upgst_put_idx].data, data, sizeof(fota_upgst_t));

    fota_error("name     : %s",data->ecuname);
    fota_error("otast    : %02X",data->otast);
    fota_error("ecust    : %02X",data->ecust);
    fota_error("errcnt   : %02X",data->errcnt);
    fota_error("ecucnt[0]: %02X",data->ecucnt[0]);
    fota_error("ecucnt[1]: %02X",data->ecucnt[1]);
    fota_error("ecuprog  : %d",data->ecuprog);
    fota_error("totalprog: %d",data->totalprog);
    fota_upgst_list[upgst_put_idx].used = 1;
    fota_upgst_list[upgst_put_idx].ack_proc = ack_proc ? ack_proc : fota_upgst_general_ack;
    if (!data->time[0])
    {
        fota_info("fota upgst list[%d] time is 0", upgst_put_idx);
        fota_upgst_list[upgst_put_idx].tick = tm_get_systick();
    }
    fota_info("put upgst data to list[%d] succeed", upgst_put_idx);
    fota_upgst_put_show(&fota_upgst_list[upgst_put_idx].data);
    upgst_put_idx = (upgst_put_idx + 1) % FOTA_UPGST_LIST_SIZE;
    fota_info("upgst_get_idx:%d, upgst_put_idx:%d", upgst_get_idx, upgst_put_idx);

    upgst_unlock();

    return ret;
}

uint8_t dec_to_bcd(uint8_t decimal)
{
    return (decimal + (decimal / 10) * 6);
}

void fota_get_bcd_time(uint8_t *buf)
{
    RTCTIME time;

    memset(&time, 0, sizeof(RTCTIME));
    tm_get_abstime(&time);

    if ((time.year < 2001) || (dev_syn_time_src() == UNSET_TIME))
    {
        buf[0] = 0;
        buf[1] = 0;
        buf[2] = 0;
        buf[3] = 0;
        buf[4] = 0;
        buf[5] = 0;
    }
    else
    {
        buf[0] = dec_to_bcd(time.year - 2000);
        buf[1] = dec_to_bcd(time.mon);
        buf[2] = dec_to_bcd(time.mday);
        buf[3] = dec_to_bcd(time.hour);
        buf[4] = dec_to_bcd(time.min);
        buf[5] = dec_to_bcd(time.sec);
    }
    fota_info("get time: %d-%d-%d %d:%d:%d", time.year, time.mon, time.mday, time.hour, time.min, time.sec);
}

int fota_upgst_pack_gen_put(fota_upgst_t *data, const char *func)
{
    fota_upgst_t upgst;
    fota_info("put upgst data by %s", func);

    memset(&upgst, 0, sizeof(upgst));
    memcpy(&upgst, data, sizeof(upgst));
    data->errcnt = 0;
    upgst.filetype = 1;
    fota_get_bcd_time(upgst.time);
    upgst.tasknolen = fota_upg_task.tasknolen;
    if (upgst.tasknolen)
    {
        memcpy(upgst.taskno, fota_upg_task.taskno, upgst.tasknolen);
    }

    return fota_upgst_data_put(&upgst, NULL);
}


int fota_xmlst_pack_gen_put(fota_ftp_param_t *ftpst, const char *func)
{   //[CARXML_STEP5.3:ack_ftp_result pack]
    fota_upgst_t upgst;
    if(ftpst == NULL)
    {
        fota_info("ftpst error");
        return -1;
    }
    fota_info("put ftpxml data by %s, len=%d", func,ftpst->tasknolen);
    memset(&upgst, 0, sizeof(upgst));
    upgst.filetype = ftpst->filetype;
    fota_get_bcd_time(upgst.time);
    upgst.tasknolen = ftpst->tasknolen;
    if(upgst.tasknolen)
    {
        memcpy(upgst.taskno,ftpst->taskno,sizeof(upgst.taskno));
    }
    upgst.otast = ftpst->otast;
    upgst.totalprog = ftpst->totalprog;
    upgst.ecust = 0xFF;
    upgst.ecuprog = 0xFF;
    return fota_upgst_data_put(&upgst, NULL);
}


int fota_get_monitor_time(uint64_t offset, RTCTIME *time)
{
    struct tm timenow;
    uint64_t ctick = tm_get_systick();
    struct timeval tv;
    struct timezone tz;

    if (NULL == time)
    {
        fota_info("invalid time pointer");
        return -1;
    }

    gettimeofday(&tv, &tz);
    //tv.tv_sec += 8 * 3600;
    tv.tv_sec -= (((ctick > offset) ? (ctick - offset) : 0) / 1000);
    localtime_r(&tv.tv_sec, &timenow);

    time->msec = tv.tv_usec / 1000;
    time->sec = timenow.tm_sec;
    time->min = timenow.tm_min;
    time->hour = timenow.tm_hour;
    time->mday = timenow.tm_mday;
    time->mon = timenow.tm_mon + 1;
    time->year = timenow.tm_year + 1900;

    return 0;
}

int fota_upgst_dtime_valid_chk(void)
{
    RTCTIME time;

    if (!fota_upgst_used_cnt())
    {
        return 0;
    }

    memset(&time, 0, sizeof(RTCTIME));
    tm_get_abstime(&time);
    if ((time.year < 2001) || (dev_syn_time_src() == UNSET_TIME))
    {
        return 1;
    }

    if (fota_upgst_list[upgst_get_idx].used)
    {
        if (fota_upgst_list[upgst_get_idx].flowid <= FOTA_CUST_FLOWID_MAX)
        {
            if(!fota_upgst_list[upgst_get_idx].data.time[0])
            {
                uint8_t *buf = fota_upgst_list[upgst_get_idx].data.time;
                memset(&time, 0, sizeof(RTCTIME));
                fota_get_monitor_time(fota_upgst_list[upgst_get_idx].tick, &time);
                buf[0] = dec_to_bcd(time.year - 2000);
                buf[1] = dec_to_bcd(time.mon);
                buf[2] = dec_to_bcd(time.mday);
                buf[3] = dec_to_bcd(time.hour);
                buf[4] = dec_to_bcd(time.min);
                buf[5] = dec_to_bcd(time.sec);
                fota_error("fota_upgst_list[%d] data time is invalid, re-calibrate", upgst_get_idx);
            }
        }
    }

    return 0;
}

void fota_upgst_tsp_ack(uint32_t flowid)
{
    int ret = 1;

    upgst_lock();

    if(fota_upgst_list[upgst_get_idx].used)
    {
        if (fota_upgst_list[upgst_get_idx].flowid > FOTA_CUST_FLOWID_MAX)
        {
            if ((fota_upgst_list[upgst_get_idx].flowid & FOTA_CUST_FLOWID_MAX) == flowid)
            {
                fota_info("fota wait upgst data[%d] is discarded because ack is succeed by flowid[0x%06X]", upgst_get_idx, flowid);
                if (fota_upgst_list[upgst_get_idx].ack_proc)
                {
                    fota_upgst_list[upgst_get_idx].ack_proc(0);
                }
                memset(fota_upgst_list + upgst_get_idx, 0, sizeof(fota_upgst_rpt_t));
                upgst_get_idx = (upgst_get_idx + 1) % FOTA_UPGST_LIST_SIZE;
                ret = fota_upgst_used_cnt();
                fota_info("fota wait upgst data need report cnt:%d", ret);
                if (!ret)
                {
                    fota_upgst_fail_file_del();
                }
                ret = 0;
            }
        }
    }

    upgst_unlock();

    if (ret)
    {
        fota_info("unknow flowid:0x%06X", flowid);
    }
}

static int fota_upgst_wait_chk(ft_stat_t *state)
{
    int ret = 0;
    uint64_t ctime = tm_get_systick();

    if (upgst_trylock())
    {
        return 1;
    }

    if (fota_upgst_list[upgst_get_idx].used)
    {
        if (fota_upgst_list[upgst_get_idx].flowid > FOTA_CUST_FLOWID_MAX)
        {
            if (ctime > fota_upgst_list[upgst_get_idx].rpttime + FOTA_RPT_ACK_TMO * 1000)
            {
                fota_info("fota wait upgst data[%d] ack[0x%06X] is timeout",
                      upgst_get_idx, fota_upgst_list[upgst_get_idx].flowid);
                if (fota_upgst_list[upgst_get_idx].retry >= 0)
                {
                    fota_info("fota wait upgst data[%d] is discarded because try[%d]", upgst_get_idx,
                          fota_upgst_list[upgst_get_idx].retry);
                    if (fota_upgst_list[upgst_get_idx].ack_proc)
                    {
                        fota_upgst_list[upgst_get_idx].ack_proc(1);
                    }
                    memset(fota_upgst_list + upgst_get_idx, 0, sizeof(fota_upgst_rpt_t));
                    upgst_get_idx = (upgst_get_idx + 1) % FOTA_UPGST_LIST_SIZE;
                    fota_info("upgst_get_idx:%d, upgst_put_idx:%d", upgst_get_idx, upgst_put_idx);
                }
                else
                {
                    fota_upgst_list[upgst_get_idx].retry++;
                    fota_info("fota wait upgst data[%d] retry[%d]", upgst_get_idx,
                          fota_upgst_list[upgst_get_idx].retry);
                }
            }
        }
    }

    upgst_unlock();

    return ret;
}

static int fota_upgst_rpt(ft_stat_t *state)
{
    int ret = 0;
    int len = 0, len1 = 0, len2 = 0;
    uint8_t data[1024];
    uint32_t flowid;
    RTCTIME time;
    fota_upgst_rpt_t *rpt = NULL;
    fota_upgst_t *pdata = NULL;

    if (upgst_trylock())
    {
        return 11;
    }

    if(fota_upgst_dtime_valid_chk())
    {
        upgst_unlock();
        return 12;
    }

    if (fota_upgst_list[upgst_get_idx].used)
    {
        if (fota_upgst_list[upgst_get_idx].flowid <= FOTA_CUST_FLOWID_MAX)
        {
            rpt = fota_upgst_list + upgst_get_idx;
            pdata = &fota_upgst_list[upgst_get_idx].data;
            memset(data, 0, sizeof(data));
            fota_info("upgst_get_idx:%d, upgst_put_idx:%d", upgst_get_idx, upgst_put_idx);

            len1 = ft_pack_head(0x0E, 0xFE, data);
            len = len1 + 2;

            //time
            tm_get_abstime(&time);
            data[len++] = time.year - 2000;
            data[len++] = time.mon;
            data[len++] = time.mday;
            data[len++] = time.hour;
            data[len++] = time.min;
            data[len++] = time.sec;

            //msg flow id
            flowid = fotaft_cust_ext_flowid();
            data[len++] = flowid >> 16;
            data[len++] = flowid >> 8;
            data[len++] = flowid;

            //major version number
            data[len++] = FOTA_CUST_PROT_MAJ_VER;
            //revised version number
            data[len++] = FOTA_CUST_PROT_RVS_VER;
            //[CARXML_STEP4:up_0x8788]
            //custom message ID
            data[len++] = FOTA_CUST_MSGID_UPGST_RPT >> 8;
            data[len++] = FOTA_CUST_MSGID_UPGST_RPT & 0xFF;
            len2 = len;
            len += 2;

            data[len++] = pdata->filetype;
            data[len++] = pdata->time[0];
            data[len++] = pdata->time[1];
            data[len++] = pdata->time[2];
            data[len++] = pdata->time[3];
            data[len++] = pdata->time[4];
            data[len++] = pdata->time[5];
            //pdata->tasknolen = 14; //Fixed length 14 in P203
            data[len++] = pdata->tasknolen;
            fota_info("fota task num len:%d", pdata->tasknolen);
            fota_info("fota task num  is:%s", pdata->taskno);
            if (pdata->tasknolen)
            {
                memcpy(data + len, pdata->taskno, pdata->tasknolen);
                len += pdata->tasknolen;
            }
            data[len++] = pdata->otast >> 8;
            data[len++] = pdata->otast;
            data[len++] = pdata->totalprog;
            data[len++] = pdata->ecucnt[0];
            data[len++] = pdata->ecucnt[1];
            data[len++] = pdata->ecunamelen;
            if (pdata->ecunamelen)
            {
                memcpy(data + len, pdata->ecuname, pdata->ecunamelen);
                len += pdata->ecunamelen;
            }
            data[len++] = pdata->ecust;
            data[len++] = pdata->ecuprog;
            data[len++] = pdata->errcnt;
            fota_info("fota upgst errcnt:%d", pdata->errcnt);
            if (pdata->errcnt)
            {
                memcpy(data + len, pdata->errcode, pdata->errcnt * 7);
                len += pdata->errcnt * 7;
            }

            data[len2] = (len - len2 - 2) >> 8;
            data[len2 + 1] = len - len2 - 2;

            data[len1] = (len - len1 - 2) >> 8;
            data[len1 + 1] = len - len1 - 2;

            // fota_dump("fota custom upgst data[8788]", data + len2 + 2, len - len2 - 2, 1);

            data[len] = ft_checksum(data + 2, len - 2);
            len++;

            ret = sock_send(state->socket, data, len, NULL);

            fota_dump("fota upgst data rpt", data, len, 1);

            if (ret < 0)
            {
                fota_info("socket send error, reset protocol");

                ft_reset(state);
            }
            else if (ret == 0)
            {
                fota_info("unack list is full, send is canceled");
            }
            else
            {
                //TODO Retry sending if not successful
                fota_info("fota upgst send succeed");
                rpt->rpttime = tm_get_systick();
                rpt->flowid = FOTA_CUST_FLOWID_MASK | flowid;
                fota_info("fota request report upgst data[%d], flowid:0x%06X", upgst_get_idx, rpt->flowid);
                // memset(fota_upgst_list + upgst_get_idx, 0, sizeof(fota_upgst_rpt_t));
                // upgst_get_idx = (upgst_get_idx + 1) % FOTA_UPGST_LIST_SIZE;
            }
        }
    }

    upgst_unlock();

    return ret;
}

int fota_tsp_recv_proc(ft_stat_t *state, uint8_t *data, int len, int ack)
{
    int ret = 0;
    uint32_t cust_flowid = (*(data + 6) << 16) + (*(data + 7) << 8) + *(data + 8);
    uint16_t cust_msgid = (*(data + 11) << 8) + *(data + 12);

    switch (cust_msgid)
    {
    case FOTA_CUST_MSGID_TASK_NTFY:
    {   // [CARXML_STEP3:down_0x079E]
        fota_info("fota recv an cmd data for upgrade task info");
        fota_upg_task_notify(state, data, len);
    }
    break;

    case FOTA_CUST_MSGID_VEHI_INFO:
    {
        if (ack == 0x01 && fota_vehi_info_flowid == cust_flowid)
        {
            fota_info("fota vehi info report succeed! ack:0x%02X cmd:0x%06X flowid:0x%06X",
                  ack, cust_msgid, cust_flowid);
        }
        else
        {
            fota_info("fota vehi info report succeed! ack:0x%02X cmd:0x%06X flowid:0x%06X",
                  ack, cust_msgid, cust_flowid);
        }
    }
    break;

    case FOTA_CUST_MSGID_UPGST_RPT:
    {
        if (ack == 0x01)
        {
            fota_upgst_tsp_ack(cust_flowid);
        }
        else
        {
            fota_info("fota vehi info report failed! ack is 0x%02X", ack);
        }
    }
    break;

    default:
        break;
    }

    return ret;
}

int fota_upgrade_report(ft_stat_t *state)
{
    int ret[4] = {0};

    if ((ret[0] = fota_vehi_info_report(state)) ||
        (ret[1] = fota_upgst_wait_chk(state)) ||
        (ret[2] = fota_upgst_rpt(state)))
    {
        static uint64_t tick = 0;

        if (tm_get_systick() >= tick + 3000)
        {
            tick = tm_get_systick();
            fota_info("fota upgrade error:%d, %d, %d", ret[0], ret[1], ret[2]);
        }
    }

    return (ret[0] < 0 || ret[2] < 0) ? -1 : 0;
}

static int fota_uptst_test(int argc, const char **argv)
{
    fota_upgst_t upgst;

    memset(&upgst, 0, sizeof(upgst));
    upgst.otast = 0x0A;
    upgst.totalprog = 100;
    upgst.ecucnt[0] = 1;
    upgst.ecucnt[1] = 1;
    upgst.ecunamelen = strlen("E4F20TC12CN6");
    strcpy((char *)upgst.ecuname, "E4F20TC12CN6");
    upgst.ecust = 1;
    upgst.ecuprog = 100;
    upgst.errcnt = 0;
    fota_upg_task.tasknolen = strlen("84858183-b0a0-4110-bb3d-f18833ad80d7");
    strcpy((char *)fota_upg_task.taskno, "84858183-b0a0-4110-bb3d-f18833ad80d7");
    fota_upgst_pack_gen_put(&upgst, __FUNCTION__);

    return 0;
}

static void fota_upg_task_show(int argc, const char **argv)
{
    int i;
    uint8_t tmpstr[256];

    shellprintf("     fota_upg_task:\r\n");
    shellprintf("            taskst:%d\r\n", fota_upg_task.taskst);
    shellprintf("          tasktype:%d\r\n", fota_upg_task.tasktype);
    shellprintf("          filetype:%d\r\n", fota_upg_task.filetype);
    shellprintf("            taskno:%s\r\n", fota_upg_task.taskno);
    memset(tmpstr, 0, sizeof(tmpstr));
    fota_hex_to_str(fota_upg_task.chkcode, fota_upg_task.chkcodelen, tmpstr);
    shellprintf("           chkcode:%s\r\n", tmpstr);
    shellprintf("               url:%s\r\n", fota_upg_task.url);
    shellprintf("               md5:%s\r\n", fota_upg_task.md5);
    shellprintf("             pkgsz:%d\r\n", fota_upg_task.pkgsize);
    shellprintf("              cert:%d\r\n", fota_upg_task.cert);
    memset(tmpstr, 0, sizeof(tmpstr));
    fota_hex_to_str(fota_upg_task.indate, 6, tmpstr);
    shellprintf("            indate:%s\r\n", tmpstr);
    shellprintf("             obsak:%s\r\n", fota_upg_task.obsak);
    shellprintf("             obsak:%s\r\n", fota_upg_task.obssk);
    shellprintf("            obsask:%s\r\n", fota_upg_task.obsask);
    shellprintf("            bucket:%s\r\n", fota_upg_task.obs_addr.bucket);
    shellprintf("           reqpath:%s\r\n", fota_upg_task.obs_addr.req_path);
    shellprintf("            kucket:%s\r\n", fota_upg_task.obs_addr.kucket);
    shellprintf("            tboxid:%s\r\n", fota_upg_task.obs_addr.tbox_id);
    shellprintf("       obs_key_err:%d\r\n", fota_upg_task.obs_key_err);
    shellprintf("   obs_key_err_try:%d\r\n", fota_upg_task.obs_key_err_try);
    shellprintf(" obs_key_err_stime:%llu\r\n", fota_upg_task.obs_key_err_stime);

    shellprintf("            ecucnt:%d\r\n", fota_upg_task.ecucnt);
    for (i = 0; i < fota_upg_task.ecucnt; i++)
    {
        shellprintf("            ecu[%d]:\r\n", i);
        shellprintf("              name:%s\r\n", fota_upg_task.ecuinf[i].name);
        shellprintf("            partno:%s\r\n", fota_upg_task.ecuinf[i].partno);
        shellprintf("          supplier:%s\r\n", fota_upg_task.ecuinf[i].supplier);
        shellprintf("             hwver:%s\r\n", fota_upg_task.ecuinf[i].hwver);
        shellprintf("          curswver:%s\r\n", fota_upg_task.ecuinf[i].curswver);
        shellprintf("          tarswver:%s\r\n", fota_upg_task.ecuinf[i].tarswver);
    }
}

int fota_prot_init(int phase)
{
    int ret = 0;

    ret |= fota_upgst_init(phase);
    ret |= fota_ecuinfo_init(phase);

    return ret;
}

/*
static void *fota_st_chk_main(void)
{
    fota_info("fota st chk thread running");

    prctl(PR_SET_NAME, "FOTA_ST_CHK");

    while (1)
    {
        fota_vehi_info_rpt_chk();

        usleep(200 * 1000);
    }

    return NULL;
}

int fota_st_chk_run(void)
{
    int ret = 0;
    pthread_t tid;
    pthread_attr_t ta;

    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);

    ret = pthread_create(&tid, &ta, (void *)fota_st_chk_main, NULL);

    if (ret != 0)
    {
        fota_info("pthread_create failed, error: %s", strerror(errno));
        return ret;
    }

    return 0;
}
*/
