#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/times.h>
#include "../support/protocol_038.h"
#include "com_app_def.h"
#include "mid_def.h"
#include "init.h"
#include "log.h"
#include "shell_api.h"
#include "tcom_api.h"
#include "fota.h"
#include "xml.h"
#include "minizip.h"
#include "fota_api.h"
#include "pm_api.h"
#include "fota_foton.h"
#include "aes_e.h"
#include "dev_api.h"
#include "fota_api.h"
#include "fota_log.h"
#include "dir.h"
#include "file.h"
#include "fota_prot.h"
#include "fota_upgst_dat.h"
#include "fota_param.h"
#include "limits.h"

#define PowerDrop_SaveSt_PATH "/mnt/sdcard/fota/PowerDrop_record.txt"
#define Hmi_priority_filePath "/mnt/sdcard/fota/Hmi_priority.txt"
int get_hmi_rsp = 0;//得到hmi响应标识
/**
 * 0x00:M4_0 light truck pure electric
 * 0x03:M4_3 light truck hydrogen fuel
 * 0x01:V1   light truck pure electric 
 * 0x04:K1   pure electric 
*/
uint32_t fota_vehi_type = 0x04;
uint8_t  fota_ota_ui_type = FOTA_OTA_UI_RSV;
uint8_t  fota_hmi_type_to_tsp = 0xFF;

unsigned char ecu_upgrade_finish_report_ecu_info_flag = FOTA_DOWN_FILE_TYPE_NONE;
extern int get_tsp_connect_status(void);

enum
{
    FOTA_MSG_TEST = MPU_MID_FOTA,
    FOTA_MSG_UPGRADE,
    FOTA_MSG_UPGRADE_CONTINUE,
    FOTA_MSG_SEND_TASK_IC,
    FOTA_MSG_PRECONDITION_CHECK,
    FOTA_MSG_TEST36,
};

typedef struct
{
    char fota_root[256];
    int (*fota_cb)(int, int);
} fota_msg_t;

fota_hmi_priority_t fota_hmi_priority;
extern unsigned long long tm_get_systick(void);
extern unsigned char tbox_selfupgrade_flag;
//static unsigned char aes_key[16]={0};
extern int fota_upg_task_expired_check(void);
extern int fota_upg_task_cancel_chk(void);

extern int rollback_flag;

volatile unsigned char fota_condition_flag[8] = {0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02};
volatile unsigned long long g_fota_precondition_flag[8] = {0x00} ;

static pthread_mutex_t fota_condition_mtx = PTHREAD_MUTEX_INITIALIZER;
#define FOTA_CONDITION_LOCK()     pthread_mutex_lock(&fota_condition_mtx)
#define FOTA_CONDITION_UNLOCK()   pthread_mutex_unlock(&fota_condition_mtx)
unsigned char test_decrypt_test = 0;

unsigned char hmi_check_st=0;
static unsigned int hmi_feedback_MsgID = 0xFFFFFFFF;
extern unsigned char hmi_priority_checkover;
//unsigned char fota_precondition_fail_flag = 0;
int fota_precondition_check(void);
//extern int fota_report_ota_status(int evt);
void check_hmi_priority(void);
int fota_hmi_brief_info(void);
unsigned short remoteDiag_get_supply_volt(void);

extern uint8_t fota_vehi_ecu_info_flag;
extern uint64_t fota_read_vehi_info_time;
 
unsigned char  fota_skip_pre_test = 0;
FOTA_STATUS_CAN fota_status_can_manager;
static pthread_mutex_t fota_status_mtx = PTHREAD_MUTEX_INITIALIZER;
#define FOTA_IC_STATUS_LOCK()     pthread_mutex_lock(&fota_status_mtx)
#define FOTA_IC_STATUS_UNLOCK()   pthread_mutex_unlock(&fota_status_mtx)
/**
 * current condition state;[0]:reserved
 * [1]:car speed;[2]:P gear;[3]:disconnect high vol;[4]:not chargeing
 * [5]:handbradk ON;[6]:engine speed;[7]:KL15 is ON;[8]:battery voltage normal
*/
volatile unsigned char g_ota_precondition[10] = {2};

unsigned char tbox_upgrade_continue = 0;

extern char *fota_st_str[];
void fota_hmi_upgrade_status_set(int status)
{
    FOTA_IC_STATUS_LOCK();
	fota_info("set fota_status_can_manager %s --> %s", fota_st_str[fota_status_can_manager], fota_st_str[status]);
	fota_info("hmi_feedback_MsgID is:%#x", hmi_feedback_MsgID);
    fota_status_can_manager = status;
	FOTA_IC_STATUS_UNLOCK();
}
int fota_ic_upgrade_status_get(void)
{
   int status;
   FOTA_IC_STATUS_LOCK();
   status = fota_status_can_manager;
   FOTA_IC_STATUS_UNLOCK();
   return status;
}

unsigned char  fota_get_condition_flag(unsigned char index)
{
    unsigned char value;
	FOTA_CONDITION_LOCK();
    value = fota_condition_flag[index];
	FOTA_CONDITION_UNLOCK();
    return value;
}
void fota_set_condition_flag(unsigned char index,unsigned char value)
{
   
	FOTA_CONDITION_LOCK();
    fota_condition_flag[index] = value;
	FOTA_CONDITION_UNLOCK();
}

int fota_request_low_precondition(const char *fzip, int (*cb)(int, int))
{
    TCOM_MSG_HEADER msg;

    msg.msgid    = FOTA_MSG_PRECONDITION_CHECK;
    msg.msglen   = 0;
    msg.sender   = MPU_MID_FOTA;
    msg.receiver = MPU_MID_FOTA;
    if (tcom_send_msg(&msg, NULL) != 0)
    {
        shellprintf(" error: send tcom message fail\r\n");
        return -2;
    }
	fota_info("send precondition check msg");
    return 0;   
}

int fota_request_start_task_to_ic(fota_t *fota)
{
	if (0) //Silent upgrade
	{
		fota_info("fota task is silent upgrade");
	}
	else //standard upgrade
	{
		fota_info("download decrypt finish");
		fota_hmi_brief_info();
		fota_hmi_can_st_last_reset();
		fota_hmi_upgrade_status_set(FOTA_STATUS_REQ);
	}
	return 0;
}

static int fota_zip_file_head_id_chk(const char *path)
{
	int zipfileheadid = 0;

	//Check whether the first four bytes are fixed 0x04034B50 (file header identifier). If not, an OBS-key error occurs
	if (fota_file_read(path, &zipfileheadid, sizeof(zipfileheadid)) || zipfileheadid != 0x04034B50)
	{
		//obs_key error
		fota_error("zipfileheadid:0x%08X for %s", zipfileheadid, path);
		fota_error("The decompressed ZIP file fails to be read or the file header ID does not match(0x04034B50).");
		fota_file_down_obs_key_err(0x44);
		return -1;
	}
	//  fota_info("zipfileheadid:0x%08X", zipfileheadid);

	return 0;
}

int fota_getcwd(char *buf, size_t size)
{
    if (buf == NULL || size <= 0)
    {
        fota_error("Invalid arguments: buf=%p, size=%d", buf, size);
        return -1;
    }

    if (getcwd(buf, size) == NULL)
    {
        fota_error("getcwd failed: %s (errno=%d)", strerror(errno), errno);
        return -1;
    }

    fota_info("cwd path: %s", buf);
    return 0;
}

int fota_chdir(const char *path)
{
    if (path == NULL)
    {
        fota_error("Invalid argument: path is NULL");
        return -1;
    }

    if (chdir(path) != 0)
    {
        fota_error("chdir to %s failed: %s (errno=%d)", path, strerror(errno), errno);
        return -1;
    }

    fota_info("chdir to %s", path);
    return 0;
}

static int fota_unzip_start_task(const char *fzip, fota_t *fota, int *obskeyerr, int (*cb)(int, int))
{
    char path[256];
	const char *p = fzip + strlen(fzip) - 4;
	int  res = 0;
    char finv[256 + 4];
	int i = 0,j = 0;
	int ecu_info_is_match = 1;
	int ecu_tarswver_is_match = 1;
	foton_ecu_info_t foton_ecu_info[FOTA_MAX_ECU];
	foton_ecu_info_t tbxinfo;
	int foton_ecu_info_cnt = 0;
	char *pstr = NULL;
	int pidx = 0;
    char cwd_path[PATH_MAX] = {0};

	sleep(1);
	if (strlen(fzip) < 5 || strcmp(p, ".zip") != 0)
    {
        fota_error("fota file must be a .zip file");
        res = -1;
		return res;
    }
    else if (p - fzip >= sizeof(path))
    {
        fota_error("path name \"%.*s\" is too long", p - fzip, fzip);
        res = -1;
		return res;
    }
    else
    {
 #if 1
		memset((void*)foton_ecu_info, 0, sizeof(foton_ecu_info));
        memset((void*)&tbxinfo, 0, sizeof(tbxinfo));
        //1:解密--解压--验签--解压
        /**
         * @brief 说明
         * 0(no pki):ask解密--解压--得到fotareq目录下的升级包信息
         * 1(is pki):ask解密--解压--得到一个含升级包文件和签名文件的目录--调用pki验签接口使用签名文件对升级包文件验签--
         *           解压--得到fotareq目录下的升级包信息
         */
		int pkg_pki_verify = (!(strncmp((const char *)fota_upg_task.obs_addr.obsurl, "https", 5))) ? 1 : 0;
        strcpy(finv, fzip);
        strcat(finv, ".inv");
        system("rm -rf " FOTA_REQ_ROOT);
        fota_info("rm -rf %s finish", FOTA_REQ_ROOT);
        system("rm -rf " FOTA_REQ_ROOT_PKI);
        fota_info("rm -rf %s finish", FOTA_REQ_ROOT_PKI);
        fota_info("fota pkg_pki_verify:%d", pkg_pki_verify);
		//if(1 != InvCipherFile((char *)fzip, aes_key, finv))
		if(1 != InvCipherFile((char *)fzip, fota_upg_task.obsask, finv))
		{
			fota_error("file decrypt fail");
			fota_file_down_obs_key_err(0x44);
			*obskeyerr = 1;
			res = -1;
			return res;
		}  
        strncpy(path, fzip, p - fzip);
        path[p - fzip] = 0;
#endif
		 //if (miniunz(finv, path) != 0) || fota_load(path, fota) != 0)
		if (fota_zip_file_head_id_chk(finv))
		{
			*obskeyerr = 1;
			return -1;
		}

		fota_getcwd(cwd_path, sizeof(cwd_path));
		if (miniunz(finv, pkg_pki_verify ? FOTA_REQ_ROOT_PKI : path) != 0)
        {
			fota_error("unzip fota file \"%s\" fail", finv);
			res = -1;
			fota_upgst_rpt_pkg_not_usable((uint8_t *)"\xFF\x02\x12\xFF\xFF\xFF\xFF", 1);
            fota_chdir(cwd_path);
			return res;
		}
        fota_chdir(cwd_path);

		if (pkg_pki_verify == 1) 
		{
            char fpkg[256] = {0};
            if (!fota_pkg_pki_verify(FOTA_REQ_ROOT_PKI, fpkg))
            {
                fota_error("fota task pkg pki sign verify succeed");
				memset(cwd_path, 0 ,sizeof(cwd_path));
				fota_getcwd(cwd_path, sizeof(cwd_path));
                if (miniunz(fpkg, path) != 0)
                {
                    fota_error("unzip fota file \"%s\" fail", fpkg);
                    res = -1;
                    fota_upgst_rpt_pkg_not_usable((uint8_t *)"\xFF\x02\x12\xFF\xFF\xFF\xFF", 1);
					fota_chdir(cwd_path);
                    return res;
                }
                else
                {
					fota_chdir(cwd_path);
                    fota_info("unzip fota file \"%s\" succeed", fpkg);
                }
            }
            else
            {
                fota_error("fota task pkg pki sign verify failed");
                res = -1;
                fota_upgst_rpt_pkg_not_usable((uint8_t *)"\xFF\x02\x12\xFF\xFF\xFF\xFF", 1);
                return res;
            }			
		}
		
		if(fota_load(path, fota) != 0)
		{
			fota_error("load fota file \"%s\" fail", finv);
			res =  -1;		
			return res;
        }

		//Read the ECU information once and then compare
		res = foton_update_ecu_info();
		if (res == 0xA5) // KL15 OFF
		{
			fota_error("foton update ecu info end with KL15 OFF");
			return res;
		}

		foton_ecu_info_cnt = foton_get_ecu_info(foton_ecu_info, FOTA_MAX_ECU);
		// ecu_info_is_match = foton_ecu_info_cnt > 0 ? 1 : 0;
		fota_info("fota get ecu info cnt:%d, fota xml ecu cnt:%d, fota_upg_task.ecucnt:%d",
                  foton_ecu_info_cnt, fota->ecu_cnt, fota_upg_task.ecucnt);
		for (i = 0; i < fota->ecu_cnt && ecu_info_is_match && ecu_tarswver_is_match; i++)
		{
			ecu_info_is_match = 0;
			ecu_tarswver_is_match = 0;

            if(strcmp((const char*)fota->ecu[i].name, "TBOX") == 0)
            {
                if(fota_get_tbox_info((void*)&tbxinfo))
                {
                    fota_error("Get tbox info error!!!");
                }
                else
                {
                    fota_info("fota ecu[%s]'s present!", fota->ecu[i].name);
                    if (strcmp((const char *)fota->ecu[i].supplyid, (const char *)tbxinfo.supplier))
                    {
                        fota_error("fota ecu[%s]'s supplyid is not match. xml:%s, read:%s ", fota->ecu[i].name,fota->ecu[i].supplyid,tbxinfo.supplier);
                    }
                    else if (strcmp((const char *)fota->ecu[i].hw_ver, (const char *)tbxinfo.hwver))
                    {
                        fota_error("fota ecu[%s]'s hw_ver is not match xml:%s, read:%s ", fota->ecu[i].name,fota->ecu[i].hw_ver, tbxinfo.hwver);
                    }
                    else if (strcmp((const char *)fota->ecu[i].partno, (const char *)tbxinfo.partno))
                    {
                        fota_error("fota ecu[%s]'s partno is not match xml:%s, read:%s ", fota->ecu[i].name, fota->ecu[i].partno, tbxinfo.partno);
                    }
                    else if (strcmp((const char *)fota->ecu[i].src.ver, (const char *)tbxinfo.swver))
                    {
                        // if(rollback_flag != 0)
                        // {
                        //     ecu_info_is_match = 1;
                        //     fota_error("fota ecu[%s]'s curswver is not match,but not not support rollback!", fota->ecu[i].name);
                        // }       
                        fota_error("fota ecu[%s]'s sw_ver is not match. xml:%s, read:%s ", fota->ecu[i].name, fota->ecu[i].src.ver, tbxinfo.swver);
                    }
                    else
                    {
                        ecu_info_is_match = 1 << 0 | 1 << 1;
                    }

                    for (j = 0; j < fota_upg_task.ecucnt; j++)
                    {
                        if (!strcmp("TBOX", (const char *)fota_upg_task.ecuinf[j].name))
                        {
                            if (strcmp((const char *)fota->ecu[i].tar.ver, (const char *)fota_upg_task.ecuinf[j].tarswver))
                            {
                                fota_error("fota ecu[%s]'s tarswver is not match", fota->ecu[i].name);
                            }
                            else
                            {
                                ecu_tarswver_is_match = 1;
                            }
                            break;
                        }
                    }

                }
                
                continue;
            }

			// 查找xml和UDS读取的ecu名称，找到后匹配图号、厂商ID、硬件版本号、软件版本号
			for (j = 0; j < foton_ecu_info_cnt; j++)
			{
				if (!strcmp((const char *)fota->ecu[i].name, (const char *)foton_ecu_info[j].name))
				{
					fota_info("fota ecu[%s]'s present!", fota->ecu[i].name);
					if (strcmp((const char *)fota->ecu[i].partno, (const char *)foton_ecu_info[j].partno))
					{
						fota_error("fota ecu[%s]'s partno is not match.<%s> <%s>", fota->ecu[i].name, fota->ecu[i].partno, foton_ecu_info[j].partno);
					}
					else if (strcmp((const char *)fota->ecu[i].supplyid, (const char *)foton_ecu_info[j].supplier))
					{
						fota_error("fota ecu[%s]'s supplyid is not match.<%s> <%s>", fota->ecu[i].name, fota->ecu[i].supplyid, foton_ecu_info[j].supplier);
					}
					else
					{
						if (strcmp((const char *)fota->ecu[i].hw_ver, (const char *)foton_ecu_info[j].hwver))
						{
							fota_error("src.hwver %s, ecu.hwver %s", fota->ecu[i].hw_ver, foton_ecu_info[j].hwver);
							if ((pstr = strchr((const char *)foton_ecu_info[j].hwver, '*')) != NULL)
							{
								pidx = (int)(pstr - foton_ecu_info[j].hwver);
								if (pidx > 0 && pidx < strlen((const char *)foton_ecu_info[j].hwver))
								{
									if (strncmp((const char *)fota->ecu[i].hw_ver, (const char *)foton_ecu_info[j].hwver, pidx) == 0 ||
										strcmp((const char *)fota->ecu[i].hw_ver, (const char *)foton_ecu_info[j].hwver + pidx + 1) == 0)
									{
										fota_error("re-check hwver again success");
										ecu_info_is_match |= 1 << 0;
									}
								}
								else if (pidx == 0)
								{
									if (strcmp((const char *)fota->ecu[i].hw_ver, (const char *)foton_ecu_info[j].hwver + 1) == 0)
									{
										fota_error("re-check hwver again success");
										ecu_info_is_match |= 1 << 0;
									}
								}
							}

							if (!(ecu_info_is_match & (1 << 0)))
							{
								fota_error("fota ecu[%s]'s hwver is not match.<%s> <%s>", fota->ecu[i].name, fota->ecu[i].hw_ver, foton_ecu_info[j].hwver);
							}
						}
						else
						{
							ecu_info_is_match |= 1 << 0;
						}

						// 只有在硬件版本号匹配的情况下才继续检查软件版本号
						if (ecu_info_is_match & (1 << 0))
						{
							if (rollback_flag != 0)
							{
								ecu_info_is_match |= 1 << 1;
								fota_error("fota ecu[%s] is not support rollback, no need to check swver", fota->ecu[i].name);
							}
							else
							{
								if (strcmp((const char *)fota->ecu[i].src.ver, (const char *)foton_ecu_info[j].swver))
								{
									fota_error("src.swver %s, ecu.swver %s", fota->ecu[i].src.ver, foton_ecu_info[j].swver);
									if ((pstr = strchr((const char *)foton_ecu_info[j].swver, '*')) != NULL)
									{
										pidx = (int)(pstr - foton_ecu_info[j].swver);
										if (pidx > 0 && pidx < strlen((const char *)foton_ecu_info[j].swver))
										{
											if (strncmp((const char *)fota->ecu[i].src.ver, (const char *)foton_ecu_info[j].swver, pidx) == 0 ||
												strcmp((const char *)fota->ecu[i].src.ver, (const char *)foton_ecu_info[j].swver + pidx + 1) == 0)
											{
												fota_error("re-check swver again success");
												ecu_info_is_match |= 1 << 1;
											}
										}
										else if (pidx == 0)
										{
											if (strcmp((const char *)fota->ecu[i].src.ver, (const char *)foton_ecu_info[j].swver + 1) == 0)
											{
												fota_error("re-check swver again success");
												ecu_info_is_match |= 1 << 1;
											}
										}
									}

									if (ecu_info_is_match != (1 << 0 | 1 << 1))
									{
										fota_error("fota ecu[%s]'s swver is not match.<%s> <%s>", fota->ecu[i].name, fota->ecu[i].src.ver, foton_ecu_info[j].swver);
									}
								}
								else
								{
									ecu_info_is_match |= 1 << 1;
								}
							}
						}
					}
					break;
				}
			}

            // 查找xml和平台下发任务的ecu名称，找到后匹配目标软件版本号
            ecu_tarswver_is_match = 0;
            for (j = 0; j < fota_upg_task.ecucnt; j++)
            {
                if (!strcmp((const char *)fota->ecu[i].name, (const char *)fota_upg_task.ecuinf[j].name))
                {
                    if (strcmp((const char *)fota->ecu[i].tar.ver, (const char *)fota_upg_task.ecuinf[j].tarswver))
                    {
                        fota_error("fota ecu[%s]'s tarswver is not match", fota->ecu[i].name);
                    }
                    else
                    {
                        ecu_tarswver_is_match = 1;
                    }
                    break;
                }
            }
		}

		if (ecu_info_is_match != (1 << 0 | 1 << 1))
		{
			fota_error("ecu present nums :%d", i);
			fota_error("there is some unknown ECU");
			fota_upgst_rpt_pkg_not_usable((uint8_t *)"\xFF\x02\x13\xFF\xFF\xFF\xFF", 1);
			return -1;
		}

        if (!ecu_tarswver_is_match)
		{
			fota_error("ecu present nums :%d", i);
			fota_error("ECU's target version is not expected");
			fota_upgst_rpt_pkg_not_usable((uint8_t *)"\xFF\x02\x14\xFF\xFF\xFF\xFF", 1);
			return -1;
		}
	}
	fota_info("successful exit! res:%d", res);
	return res;
}

/**
 * 1.The UDS error code is recorded only when the ECU is writing data
 * 2.The UDS requests that do not need to be answered do not record error codes
 * 3.after the failure of pre-programming or programming stage,
 *   the error code will not be recorded in the post-programming stage
*/
unsigned char fota_ecu_uds_err_code = 0;
extern unsigned char fota_precondition_start_flag;
extern unsigned char fota_send_hu_upgrade_result_flag;

void fota_precondition_status_reset(void)
{
   unsigned char i = 0;
   for(i = 0;i < 8;i++)
   {
      // fota_condition_flag[i] = 0x02;
	   fota_set_condition_flag(i,0x02);
	   g_fota_precondition_flag[i] = 0x00;
   }

}

int fota_do_continue(fota_t *fota, int (*cb)(int, int))
{
    int res = 0;
	int total = 0;

    if (fota_load(FOTA_REQ_ROOT, fota) != 0)
    {
        fota_error("load fota file \"%s\" fail", FOTA_REQ_ROOT);
        res = -1;
        fota_send_hu_upgrade_result_flag = 3;
        goto exit;
    }
    fota->callback = cb;

	/*TBOX继续升级设置升级进度为70%*/
	fota_info("TBOX upg continue, set progress 70. ");
	total = fota_upgst_totalprog();
	fota_info("total progress:%d", total);
	if (total < 0) total = 0;
    if (total > 90) total = 90;
    fota_set_tbox_precent(fota, 70, total);
	usleep(2*1000*1000);

    //Read the ECU information once and then compare
	fota_upgst_period_rpt_set(1);
	fota_info("fota_upgst_period_rpt_set 1");
    foton_update_ecu_info();
    res = fota_excute_continue(fota);
	fota_upgst_period_rpt_set(0);
	fota_info("fota_upgst_period_rpt_set 0");

exit:
    if (cb)
        cb(res ? FOTA_EVENT_ERROR : FOTA_EVENT_FINISH, 0);

    if (res == 0)
    {
        // fota_status_can_manager = FOTA_STATUS_UPGRADE_SUCCESS;
        fota_hmi_upgrade_status_set(FOTA_STATUS_UPGRADE_SUCCESS);
    }
    else if (res == -1)
    {
        if (fota_send_hu_upgrade_result_flag == 2)
        {
            fota_hmi_upgrade_status_set(FOTA_STATUS_ROLLBACK_SUCCESS);
        }
        else
        {
            fota_hmi_upgrade_status_set(FOTA_STATUS_ROLLBACK_FAIL);
        }
    }
	/*等待升级结果上报后再进行清空上报结构体*/
	usleep(10*1000*1000);		
	fota_upgst_data_init();
    ecu_upgrade_finish_report_ecu_info_flag = FOTA_DOWN_FILE_TYPE_OTA;
    tbox_selfupgrade_flag = 0;
    // fota_upgst_errcode_reset();

    return res;
}

static int fota_do_request(const char *fzip, fota_t *fota, int (*cb)(int, int))
{
   // char path[256];
    int  res = 0;

	fota_upgst_errcode_reset();
	//fota_report_ota_status(FOTA_EVENT_PROGING);//report ota platform upgradeing
	fota_info("FOTA_EVENT_PROGING");
	fota_ecu_uds_err_code = 1;
	if (!fota_uds_rsrc_req(10))
	{
		fota_info("fota_upgst_period_rpt_set 1");
        fota_upgst_period_rpt_set(1);
		res = fota_excute(fota, cb);
        fota_info("fota_upgst_period_rpt_set 0");
        fota_upgst_period_rpt_set(0);
		fota_uds_rsrc_rls();
	}
	else
	{
		fota_error("fota uds resource request failed");
		res = -1;
		fota_send_hu_upgrade_result_flag = 2;
	}
	fota_ecu_uds_err_code = 0;
	fota_precondition_status_reset();
	fota_precondition_start_flag = 0;
    if (cb && (tbox_selfupgrade_flag == 0))
    {
        cb(res ? FOTA_EVENT_ERROR : FOTA_EVENT_FINISH, 0);
		if(res == 0)
		{
           // fota_status_can_manager = FOTA_STATUS_UPGRADE_SUCCESS;
		  	fota_hmi_upgrade_status_set(FOTA_STATUS_UPGRADE_SUCCESS);
		}
		else if(res == -1)
		{
            if(fota_send_hu_upgrade_result_flag == 2)
            {
				fota_hmi_upgrade_status_set(FOTA_STATUS_ROLLBACK_SUCCESS);
            }
			else
			{
				fota_hmi_upgrade_status_set(FOTA_STATUS_ROLLBACK_FAIL);
			}
		}
        ecu_upgrade_finish_report_ecu_info_flag = FOTA_DOWN_FILE_TYPE_OTA;
    }
	// fota_upgst_errcode_reset();

    return res;
}

static int fota_test_report(int evt, int par)
{
    static unsigned long long time = 0;
    
    if (evt == FOTA_EVENT_PROCESS && tm_get_systick() - time >= 2000)
    {
        time = tm_get_systick();
        fota_info("FOTA work process: %d%%", par);
    }
	if (evt == FOTA_EVENT_PROCESS)
	{
		extern int ecu_percent;
		fota_upgst_set_prog(ecu_percent, par);
	}
    return 0;
}

static int fota_sleep;

static int fota_sleep_handler(PM_EVT_ID id)
{
    return fota_sleep;
}

unsigned char ecu_selfupgrade_readversion = 0;
void tbox_self_upgrade_report(void)
{
	ecu_selfupgrade_readversion = 1;
}
#if 1
unsigned char  fota_get_on_signal(void)//0:on is no exist  1:on exist
{
	static uint32_t status_kl15 = 0xFF;

	status_kl15 <<= 1;
	status_kl15 |= dev_get_KL15_signal();
	if((status_kl15 & 0x03) == 0)
	{
		return 0;
	}
	else
	{
		return 1;
	}
}
#endif

extern unsigned char fota_precondition_cnt;
extern FOTA_PRECONDITION_INFO fota_precondition_info[8];

unsigned short remotefota_get_supply_volt(void)
{
    return dev_get_power_voltage();
}

void precondition_not_report(unsigned char code)
{
	if(code == 0x01)
	{
		fota_error("speed is not 0");
		fota_upgst_errcode_set((uint8_t *)"\xFF\x02\x33\xFF\xFF\xFF\xFF");
	}
	
	if(code == 0x02)
	{
		fota_error("not p type");
		fota_upgst_errcode_set((uint8_t *)"\xFF\x02\x35\xFF\xFF\xFF\xFF");
	}

	if(code == 0x03)
	{
		fota_info("high voltage not disconnected");
		fota_upgst_errcode_set((uint8_t *)"\xFF\x02\x39\xFF\xFF\xFF\xFF");
	}
	
	if(code == 0x04)
	{
		fota_info("the vehicle is charging");
		fota_upgst_errcode_set((uint8_t *)"\xFF\x02\x40\xFF\xFF\xFF\xFF");
	}

	if(code == 0x05)
	{
	
		fota_error("The handbrake is not pulled up");
		fota_upgst_errcode_set((uint8_t *)"\xFF\x02\x32\xFF\xFF\xFF\xFF");
	}

	if (code == 0x06)
	{
		fota_error("Engine on");
		fota_upgst_errcode_set((uint8_t *)"\xFF\x02\x34\xFF\xFF\xFF\xFF");
	}
}

int fota_pre_send_msg_condition_check()
{
	int ret = 0;
	int state = 0;
	uint64_t tick = tm_get_systick();

	if(fota_skip_pre_test == 1)
    {
      return 0;
    }

    do
    {
        state = get_tsp_connect_status();
        fota_info("tsp connect state: %d", state);
        if (state == 1)
        {
            break;
        }
        usleep(100 * 1000);
    } while (tm_get_systick() - tick <= 10 * 1000);

	if(state != 1)
	{
		fota_error("connect tsp failed! flag: %d", state);
		ret = -1;
	}	

	if(g_ota_precondition[1] != 1)
	{
		fota_error("car speed is not ok!");
		ret = -1;
	}

	if(g_ota_precondition[3] != 1)
	{
		fota_error("hv status is not ok!");
		ret = -1;
	}

	fota_error("pre send msg condition check %s", ret ? "failed" : "success");
	return ret;
}

#if 1
int fota_precondition_check(void)
{
   unsigned char i=0;
   unsigned char ret = 0;

   fota_upgst_errcode_reset();
   if(fota_skip_pre_test == 1)
   {
      return 0;
   }
   if(1 != fota_get_on_signal())
   {
       fota_error("on is no exist,precondition is no pass");
	   g_ota_precondition[7] = 0;
	   fota_upgst_errcode_set((uint8_t *)"\xFF\x02\x31\xFF\xFF\xFF\xFF");
      // return 1;
   }
   else
   {
      g_ota_precondition[7] = 1;
   }
   if(remotefota_get_supply_volt() < 11750)
   {
       fota_error("batt volt < 11.75V,precondition is no pass");
	   fota_upgst_errcode_set((uint8_t *)"\xFF\x02\x36\xFF\xFF\xFF\xFF");
	   g_ota_precondition[8] = 0;
   }
   else
   {
       g_ota_precondition[8] = 1;
   }

   fota_info("fota_precondition_cnt:%d, fota_precondition_start_flag:%d",
			 fota_precondition_cnt, fota_precondition_start_flag);
	usleep(1*1000*1000);
   for(i=0;i<fota_precondition_cnt;i++)
   {
     if(g_ota_precondition[fota_precondition_info[i].u8Number] != 1)
     {
           fota_error("g_ota_precondition[%d](%d)",fota_precondition_info[i].u8Number,g_ota_precondition[fota_precondition_info[i].u8Number]);
		   precondition_not_report(fota_precondition_info[i].u8Number);
		   ret = 1;
	 }
   }
    return ret;
}
#endif

//Start to receive accelerator pedal signal sign, whether to wait timeout to be determined
int fota_brake_auth_upg = 0;
extern int wait_hmi_flag;
extern unsigned long long statr_send_hmi;

#if 0
void fota_precondition_check_time(void)
{
   unsigned char i = 0;
   #if 1
   for(i = 0;i<fota_precondition_cnt;i++)
   {
	   if(fota_get_condition_flag(i) == 1)
	   {
		   if((tm_get_systick() - g_fota_precondition_flag[i]) > 3*1000)
		   {
              fota_set_condition_flag(i,0);
			  fota_info("timeout reset fota_condition_flag[%d]",i);
		   }
		   	
	   }

   }
   #endif
   ;
}
#endif
#if 1
static int keep_send_ic(void)
{
    TCOM_MSG_HEADER msg;

    msg.msgid    = FOTA_MSG_SEND_TASK_IC;
    msg.msglen   = 0;
    msg.sender   = MPU_MID_FOTA;
    msg.receiver = MPU_MID_FOTA;
    if (tcom_send_msg(&msg, NULL) != 0)
    {
        shellprintf(" error: send tcom message fail\r\n");
        return -2;
    }
    return 0;
}

#endif
int fota_get_time_test(void)
{
    struct tm ptr;
    time_t lt;
    char str[100]={0};
    lt=time(NULL);
    //ptr=localtime(&lt);
    localtime_r(&lt , &ptr);
    strftime(str,100,"%a, %e %h %Y",&ptr);
    int hour = ptr.tm_hour;
    if(hour<8){
        hour = hour+24-8;
    }
    else{
        hour -=8;
    }
	fota_info("hour:%d min: %d secend:%d",hour,ptr.tm_min,ptr.tm_sec);
	return 0;
}

void fota_show_version(void)
{
    unsigned char version[64] = {0};

    upg_get_mcu_run_ver(version, sizeof(version));
	fota_info("MPU version: %s", COM_APP_SYS_VER);
	fota_info("MCU version: %s", version);
	fota_info("OTA version: %s", OTA_APP_SYS_VER);
}

extern int fota_request_start_send_task(const char *fzip, int (*cb)(int, int));
static int fota_upg_task_need_load = 1;
static void *fota_main(void)
{
    int tcomfd;
	// int last_ig_state = 2;
	int last_ig = 2;
	int kl15_off_to_on_evt = 0;
	int upg_kl15_off2on_printf = 0;
	uint64_t kl15_off_to_on_time = 0;
	int fota_upg_req_send_flag = 0;
    fota_info("FOTA test thread running");
    prctl(PR_SET_NAME, "FOTA");

    if ((tcomfd = tcom_get_read_fd(MPU_MID_FOTA)) < 0)
    {
        fota_error("get tcom pipe fail, thread exit");
        return NULL;
    }


    while (1)
    {
        TCOM_MSG_HEADER msg;
        fota_msg_t msgdata;
        int res;
        static fota_t fota;
		fota_upg_req_send_flag = 0;
		memset(&msgdata,0,sizeof(fota_msg_t));
        res = protocol_wait_msg(MPU_MID_FOTA, tcomfd, &msg, &msgdata, 200);

        if (res < 0)
        {
            fota_error("unexpectedly error: %s, thread exit", strerror(errno));
            break;
        }

        switch (msg.msgid)
        {
            case PM_MSG_SLEEP:
            case PM_MSG_EMERGENCY:
            case PM_MSG_OFF:
				fota_info("get PM_MSG_SLEEP|EMG|OFF message:%u", msg.msgid);
				fota_upgst_fail_save();
				fota_log_loop_suspend();
				fota_sleep = 1;
                break;

            case PM_MSG_RUNNING:
				fota_log_loop_resume();
				fota_info("get test PM_MSG_RUNNING message");
                fota_sleep = 0;
                break;
            case FOTA_MSG_UPGRADE:
                fota_info("get test message: %s", msgdata.fota_root);
				fota_upg_task_taskst_set(FOTA_TASKST_UPGRADE, 0);
				fota_do_request(msgdata.fota_root, &fota, msgdata.fota_cb);
                break;
            case FOTA_MSG_UPGRADE_CONTINUE:
                fota_info("get tbox continue upgrade message");
				fota_do_continue(&fota, msgdata.fota_cb);
                break;
            case FOTA_MSG_SEND_TASK_IC:
                fota_info("get send task message: %s", msgdata.fota_root);
				res = 0;
				int ret = fota_unzip_start_task(msgdata.fota_root, &fota, &res, msgdata.fota_cb);
				if (ret == 0xA5) // KL15 OFF
				{
					fota_error("fota pkg vrfy failed, %s", "KL15 OFF");
					break;
				}
				else if (ret != 0) 
				{
					fota_error("fota unzip failed, %s", res ? "obs-key error" : "pkg not usable");
					if (!res)
					{
						fota_upgst_rpt_task_end();
    				    task_file_delete();
					}
					break;
				}
				else
				{
					fota_upg_task_need_load = 0;
					fota_upgst_rpt_pkg_vrfy_suc();
					//change taskst and save
					fota_upg_task_taskst_set(FOTA_TASKST_WAIT_ON, 0);
					fota_info("wait kl15 off ot on, after task down, unzip and load succeed!");
				}

				last_ig = 2;
				while(1)
				{
					if(fota_get_on_signal() == 0)
					{
						if (last_ig == 2)
						{
							fota_info("wait kl15 off succeed after task down, unzip and load succeed!");
							fota_upgst_fail_save();
							fota_log_loop_suspend();
							fota_sleep = 1;
						}
						last_ig = 0;
					}
					if((last_ig == 0)&&(fota_get_on_signal()==1))
					{
						fota_log_loop_resume();
						fota_sleep = 0;
						fota_info("wait kl15 off ot on succeed after task down, unzip and load succeed!");
						/*等待上ON电前置条件检查*/
						if(fota_pre_send_msg_condition_check())
						{
							fota_error("send msg to hmi precondition failed, don't send msg to hmi");
							last_ig = 2;
							continue;
						}
						fota_info("start send msg to hmi!");
						if (hmi_feedback_MsgID == HMI_FEEDBACK_ID_M4_BRAKE || hmi_feedback_MsgID == HMI_FEEDBACK_ID_M4_BRAKE)
						{
							fota_info("The authorized upgrade mode is the accelerator pedal");
							fota_brake_auth_upg = 1;
							break;
						}
						fota_request_start_task_to_ic(&fota);
						fota_upg_req_send_flag = 1;

						last_ig = 2;
            			break;
					}
					if (fota_upg_task_expired_check() == 1 ||
						fota_upg_task_cancel_chk() == 1 ||
						fota_upg_task_taskst_get() == FOTA_TASKST_CHK_PRECOND)
					{
						break;
					}
					usleep(50 * 1000);
				}
			 #if 0
					if(unzip_done_flag != 0)
					{
						fota_info("keep ig on ! no push!\n");
						keep_send_ic();
					}
			#endif
             break;
			 #if 1
			case FOTA_MSG_PRECONDITION_CHECK:
                fota_info("get test message precondition"); 
				if (fota_load(FOTA_REQ_ROOT, &fota) == 0)
				{
					// fota_upg_task_taskst_set(FOTA_TASKST_CHK_PRECOND, 0);
					if(1 == fota_precondition_check())//precondition no pass
					{
						fota_info("FOTA_EVENT_PRECONDITON NO PASS");
						//fota_status_can_manager = FOTA_STATUS_PRECONDITON_CHECK_FAIL;
						fota_hmi_upgrade_status_set(FOTA_STATUS_PRECONDITON_CHECK_FAIL);
						fota_upgst_rpt_cond_not_met();
						fota_upgst_errcode_reset();
						
					} 
					else//pass
					{
						fota_info("FOTA_EVENT_PRECONDITON PASS");
						//fota_status_can_manager = FOTA_STATUS_PRECONDITON_CHECK_SUCCESS;
						fota_hmi_upgrade_status_set(FOTA_STATUS_PRECONDITON_CHECK_SUCCESS);
					}
				}
				else
				{
					fota_info("FOTA_EVENT_PRECONDITON LOAD FAIL");
					fota_hmi_upgrade_status_set(FOTA_STATUS_PRECONDITON_CHECK_FAIL);	
					fota_upgst_rpt_cond_not_met();
					fota_upgst_errcode_reset();
				}	
             	break;
			 #endif
            case FOTA_MSG_TEST:
                fota_info("get test message: %s", msgdata.fota_root);
                if (fota_load(msgdata.fota_root, &fota) == 0)
                {
					int tst_res = 0;
                    fota_show(&fota);
                    // fota_show_bus(&fota);
					fota_show_item(&fota);
					fota_upgst_errcode_reset();
					fota_upgst_set_ecu_num(0, fota.ecu_cnt);
					fota_upgst_rpt_upg_ecu_start();
					fota_info("fota_upgst_period_rpt_set 1");
					fota_upgst_period_rpt_set(1);
					fota_ecu_uds_err_code = 1;
					if (!fota_uds_rsrc_req(10))
					{
						tst_res = fota_excute(&fota, fota_test_report);
						fota_uds_rsrc_rls();
					}
					else
					{
						tst_res = -1;
						fota_error("fota uds resource request failed");
					}
					fota_ecu_uds_err_code = 0;
					fota_upgst_errcode_reset();
					fota_info("fota_upgst_period_rpt_set 0");
					fota_upgst_period_rpt_set(0);
					if (tst_res)
					{
						fota_upgst_rpt_upg_fail();
					}
					else
					{
						fota_upgst_rpt_upg_suc();
					}
					fota_upgst_rpt_task_end();
    			    task_file_delete();
					fota_upgst_data_init();
					fota_info("fota upg test res(%d) %s", tst_res, tst_res ? "failed" : "succeed");
					ecu_upgrade_finish_report_ecu_info_flag = FOTA_DOWN_FILE_TYPE_OTA;
                }
                break;
		     case MPU_MID_MID_PWDG:
                pwdg_feed(MPU_MID_FOTA);
                break;
            default:
				{
					static uint8_t kl15_st_last = 0;
					uint8_t kl15_st_cur = fota_get_on_signal();
					if (kl15_st_last != kl15_st_cur)
					{
						fota_info("fota check kl15 %s sleep:%d", kl15_st_cur ? "off to on" : "on to off", fota_sleep);
						if (!kl15_st_cur)
						{
							kl15_off_to_on_evt = 0;
						}
						else
						{
							kl15_off_to_on_evt = 1;
							upg_kl15_off2on_printf = 1;
							kl15_off_to_on_time = tm_get_systick();
							fota_show_version();
						}
					}
					kl15_st_last = kl15_st_cur;
				}
				if (!fota_sleep)
                {
                    static uint64_t info_uptime = 0;
					static uint8_t kl15_st_last = 0;
					uint8_t kl15_st_cur = fota_get_on_signal();
					info_uptime = (!kl15_st_last && kl15_st_cur) ? tm_get_systick() : (kl15_st_cur ? info_uptime : 0);
					kl15_st_last = kl15_st_cur;
					if (info_uptime && (tm_get_systick() > info_uptime + 60 * 1000))
					{
						fota_info("foton_update_ecu_info start called by kl15 off to on, after 60s");
						if (fota_upg_task_taskst_get())
						{
							if (fota_upg_task_taskst_get() == FOTA_TASKST_DOWN_SUC)
							{
								fota_info("continue to pkg vrfy by kl15 off to on, taskst:%s", fota_taskst_str_get(-1));
								fota_request_start_send_task(FOTA_REQ_FILE, fota_upg_cb);
							}
							else
							{
								fota_info("foton_update_ecu_info end called by kl15 off to on, taskst:%s", fota_taskst_str_get(-1));
							}
						}
						else
						{
							fota_read_vehi_info_time = tm_get_systick();
							if (!foton_update_ecu_info())
							{
        	                    fota_vehi_ecu_info_flag = 1;
							}
							fota_info("foton_update_ecu_info end called by kl15 off to on");
						}
                        info_uptime = 0;
					}
					if(ecu_upgrade_finish_report_ecu_info_flag)
					{
						foton_update_ecu_info();
						if(ecu_upgrade_finish_report_ecu_info_flag == FOTA_DOWN_FILE_TYPE_OTA)
						{
							fota_info("foton_update_ecu_info end called by ecu upgrade finish");
						}
						else if(ecu_upgrade_finish_report_ecu_info_flag == FOTA_DOWN_FILE_TYPE_XML)
						{
							fota_info("foton_update_ecu_info end called by carxmlversion upgrade finish");
						}
						ecu_upgrade_finish_report_ecu_info_flag = FOTA_DOWN_FILE_TYPE_NONE;
						fota_vehi_info_rpt_trig("ecu upgrade finish");
						info_uptime = 0;
					}
                }
				if (kl15_off_to_on_evt)
				{
					if(!fota_get_on_signal())
					{
						kl15_off_to_on_evt = 0;
						fota_error("fota get off to on, but kl15 change to off");
					}
					else if (upg_kl15_off2on_printf)
					{
						upg_kl15_off2on_printf = 0;
						fota_info("fota_taskst:%d tsp_connect_flag:%d mp5upgreqcnt:%d upgcnt:%d",
								  fota_upg_task_taskst_get(), get_tsp_connect_status(), fota_upg_task_mp5upgreqcnt_get(),
								  fota_upg_task_upgcnt_get());
					}
				}
				if (tm_get_systick() > kl15_off_to_on_time + 60000 && kl15_off_to_on_evt)
				{
					kl15_off_to_on_evt = 0;
					fota_info("fota_taskst:%d tsp_connect_flag:%d mp5upgreqcnt:%d upgcnt:%d",
							  fota_upg_task_taskst_get(), get_tsp_connect_status(), fota_upg_task_mp5upgreqcnt_get(),
							  fota_upg_task_upgcnt_get());
					fota_error("kl15 off to on 60s timeout but not send msg to hmi");
				}
				if (fota_upg_req_send_flag)
				{
					kl15_off_to_on_evt = 0;
				}
                if (get_tsp_connect_status() == 1 && tbox_upgrade_continue && tbox_selfupgrade_flag && fota_get_on_signal())
                {
					fota_info("tbox upgrade continue");
                    tbox_upgrade_continue = 0;
                    fota_hmi_upgrade_status_set(FOTA_STATUS_UPGRADE_CONTINUE);
                }
				/**
				 * 升级重试：包含初次升级，以及初次升级失败后的3次大循环
				 * 初次升级：重新上ON后一直未授权，IC需要一直发送，MP5只发送3次（MP5能主动查询是否有升级任务）
				 * 3次大循环：初次升级失败后，可以最多尝试3次升级请求，3次都升级失败则任务结束并删除
				 */
				if (get_tsp_connect_status() == 1 && kl15_off_to_on_evt &&
					fota_upg_task_taskst_get() >= FOTA_TASKST_WAIT_ON &&
					(fota_ota_ui_type == FOTA_OTA_UI_IC ||
					(fota_ota_ui_type == FOTA_OTA_UI_MP5 && fota_upg_task_mp5upgreqcnt_get() < 3)))
				{
					char path[256] = {0};
					kl15_off_to_on_evt = 0;
					fota_info("start send msg to hmi! ota_ui_type:%d\n", fota_ota_ui_type);
					strcpy(path, FOTA_REQ_ROOT);
					if (fota_upg_task_need_load && fota_load(path, &fota) != 0)
					{
						fota_error("fota load fail for task xml, when cold start");
						fota_error("fota task pkg not usable, when cold start");
						fota_upgst_rpt_task_end();
				        task_file_delete();
					}
					else
					{
						if (fota_upg_task_need_load)
						{
							fota_upg_task_need_load = 0;
							fota_info("fota load succeed, when cold start");
						}
                        if (tbox_selfupgrade_flag)
                        {
							// fota_info("tbox selfupgrade flag");
                            // fota_hmi_upgrade_status_set(FOTA_STATUS_UPGRADE_CONTINUE);
                        }
                        else
                        {
							if(!fota_pre_send_msg_condition_check())
							{
								fota_request_start_task_to_ic(&fota);
								if(fota_ota_ui_type == FOTA_OTA_UI_MP5)
                            	{
                                	fota_upg_task_mp5upgreqcnt_add(1);
                                	fota_para_recv_save(0);
                            	}
							}
							else
							{
								fota_error("send msg to hmi precondition failed, don't send msg to hmi");
							}
                        }
					}
				}
				
				if(wait_hmi_flag == 1 && get_hmi_rsp == 0 && tm_get_systick() - statr_send_hmi > 1000 * 90)
				{
					fota_error("hmi connect fail!!!");
					fota_upgst_rpt_hmi_no_rsp((uint8_t *)"\xFF\x02\x21\xFF\xFF\xFF\xFF", 1);
					fota_status_can_manager = FOTA_STATUS_IDLE;
					wait_hmi_flag = 0;
					fota_hmi_can_st_last_reset();
				}
		}
		fota_upg_task_cancel_chk();
		fota_upg_task_expired_check();
		{
			static uint64_t tick = 0;

			if (tm_get_systick() >= tick + 5000)
			{
				tick = tm_get_systick();
				fota_debug("fota task main info");
			}
		}
		//fota_precondition_check_time();
		
    }
    
    return NULL;
}
int fota_request_start_send_task(const char *fzip, int (*cb)(int, int))
{
    TCOM_MSG_HEADER msg;
    fota_msg_t fota_msg;
    
    msg.msgid    = FOTA_MSG_SEND_TASK_IC;
    msg.msglen   = sizeof(fota_msg);
    msg.sender   = MPU_MID_FOTA;
    msg.receiver = MPU_MID_FOTA;

	fota_info("start send ic");

    if (strlen(fzip) >= sizeof(fota_msg.fota_root))
    {
        fota_error("file name \"%s\" is too long", fzip);
        return -1;
    }
    
    strcpy(fota_msg.fota_root, fzip);
    fota_msg.fota_cb = cb;
    
    if (tcom_send_msg(&msg, &fota_msg) != 0)
    {
        fota_error("send tcom message fail");
        return -1;
    }

    return 0;    
}

int fota_request_again(const char *fzip, int (*cb)(int, int))
{
    TCOM_MSG_HEADER msg;
    fota_msg_t fota_msg;

    msg.msgid    = FOTA_MSG_UPGRADE_CONTINUE;
    msg.msglen   = sizeof(fota_msg);
    msg.sender   = MPU_MID_FOTA;
    msg.receiver = MPU_MID_FOTA;

    if (strlen(fzip) >= sizeof(fota_msg.fota_root))
    {
        fota_error("file name \"%s\" is too long", fzip);
        return -1;
    }

    strcpy(fota_msg.fota_root, fzip);
    fota_msg.fota_cb = cb;

    if (tcom_send_msg(&msg, &fota_msg) != 0)
    {
        fota_error("send tcom message fail");
        return -1;
    }

    return 0;
}

int fota_request(const char *fzip, int (*cb)(int, int))
{
    TCOM_MSG_HEADER msg;
    fota_msg_t fota_msg;
    
    msg.msgid    = FOTA_MSG_UPGRADE;
    msg.msglen   = sizeof(fota_msg);
    msg.sender   = MPU_MID_FOTA;
    msg.receiver = MPU_MID_FOTA;

    if (strlen(fzip) >= sizeof(fota_msg.fota_root))
    {
        fota_error("file name \"%s\" is too long", fzip);
        return -1;
    }
    
    strcpy(fota_msg.fota_root, fzip);
    fota_msg.fota_cb = cb;
    
    if (tcom_send_msg(&msg, &fota_msg) != 0)
    {
        fota_error( "send tcom message fail");
        return -1;
    }

    return 0;    
}

static int fota_test_hex(int argc, const char **argv)
{
  //  static fota_img_t img;
   // static ud_ImgLtf_t pImg;
    if (argc != 1)
    {
        shellprintf(" usage: hextst <path>\r\n");
        return -1;
    }

   // fota_load_hex(argv[0], &pImg);
   // fota_show_img(&pImg);
    return 0;
}

static int fota_test_ecm_hex(int argc, const char **argv)
{
	ud_ImgLtf_t img;
	extern void fota_ecm_seg_proc(ud_ImgLtf_t *pImg);
	if (argc != 1)
	{
		shellprintf(" usage: ecmhextst <path>\r\n");
		return -1;
	}

	if (ud_Img_LoadHexToFile(argv[0], &img))
	{
		shellprintf("load %s failed", argv[0]);
	}
	else
	{
		shellprintf("load %s succeed", argv[0]);
		fota_ecm_seg_proc(&img);
	}
	return 0;
}

static int fota_test(int argc, const char **argv)
{
    TCOM_MSG_HEADER msg;
    
    if (argc != 1)
    {
        shellprintf(" usage: fotatst <fota root path>\r\n");
        return -1;
    }

    if (strlen(argv[0]) > 255)
    {
        shellprintf(" error: path \"%s\" is too long\r\n");
        return -1;
    }

    msg.msgid    = FOTA_MSG_TEST;
    msg.msglen   = strlen(argv[0]) + 1;
    msg.sender   = MPU_MID_FOTA;
    msg.receiver = MPU_MID_FOTA;
    
    if (tcom_send_msg(&msg, argv[0]) != 0)
    {
        shellprintf(" error: send tcom message fail\r\n");
        return -2;
    }
    
    return 0;
}
static int fota_unzip(int argc, const char **argv)
{   
    if (argc < 1)
    {
        shellprintf(" usage: unzip <zip file> [extractdir]\r\n");
        return -1;
    }

    return miniunz(argv[0], argc > 1 ? argv[1] : NULL);
}

static int fota_foton_info(int argc, const char **argv)
{
    foton_ecu_info_t ecu_i[FOTA_MAX_ECU];
    int i, cnt = foton_get_ecu_info(ecu_i, FOTA_MAX_ECU);

    if (!cnt)
    {
        shellprintf(" can't get ECU information\r\n");
    }

    for (i = 0; i < cnt; i++)
    {
        shellprintf(" ECU %d\r\n", i+1);
        shellprintf("  name       : %s\r\n", ecu_i[i].name);
        shellprintf("  HW version : %s\r\n", ecu_i[i].hwver);
        shellprintf("  SW version : %s\r\n", ecu_i[i].swver);
        shellprintf("  supplier   : %s\r\n", ecu_i[i].supplier);
        shellprintf("  part No.   : %s\r\n", ecu_i[i].partno);
    }
    
    return 0;
}
#if 0
extern void hu_fota_send_upgrade_req(void);

static int fota_hu_test(int argc, const char **argv)
{
    shellprintf("ecu upgrade request\r\n");
	hu_fota_send_upgrade_req();
	 return 0;
}
#endif
/****************************************************************
function:     fota_can_callback
description:  fota can message dealer function
input:        event:can recieve 
              arg1:can message 
              arg2:can message cnt
output:       none
return:       0
****************************************************************/
extern unsigned char fota_precondition_start_flag;
#if 0
static unsigned char fota_precondition_discren(char datavalue,char sign,int actualvalue)
{
  if(sign == 'A' )
  {
      if(actualvalue == datavalue)
      {
          return 1;
	  }
	  else
	  {
          return 0;
	  }
  }
  else  if(sign == 'B' )
  {
      if(actualvalue != datavalue)
      {
          return 1;
	  }
	  else
	  {
          return 0;
	  }
  }
   else  if(sign == 'C' )
  {
      if(actualvalue > datavalue)
      {
          return 1;
	  }
	  else
	  {
          return 0;
	  }

  }
   else  if(sign == 'D' )
  {
      if(actualvalue < datavalue)
      {
           return 1;
	  }
	  else
	  {
           return 0;
	  }
  } 
   else  if(sign == 'E' )
	{
		if(actualvalue >= datavalue)
		{
             return 1;
		}
		else
		{
             return 0;
		}
	}
    else  if(sign == 'F' )
	{
		if(actualvalue <= datavalue)
		{
             return 1;
		}
		else
		{
             return 0;
		}
	}
	else
	{
        return 0;
	}
}
#endif

typedef struct
{
	union
	{
		uint32_t precond[6];
		struct
		{
			uint32_t rsv;			//reserve
			uint32_t car_speed;		//0:pass(speed is 0)
			uint32_t car_gear;		//2:pass(P gear)
			uint32_t car_hv;		//1:pass(Vehicle disconnect high voltage)
			uint32_t car_chrg;		//0:pass(vehicle is not charged)
			uint32_t car_handbrake; //1:pass(handbrake is pulled up)
		} __attribute__((packed));
	};
} fota_precond_t;

static char *precond_name[] = {
    "null",
    "car_speed",
    "car_gear",
    "car_hv",
    "car_chrg",
    "car_handbrake"
};

int fota_vehi_type_read(const char *func)
{
	int ret = 0;
	unsigned char type[4] = {0};
	ft_uds_did_get_vehicle_type(type, 1);
	ret = (fota_vehi_type == type[0]) ? 0 : 1;
	fota_vehi_type = type[0];
	fota_info("fota read vehi type:0x%02X(%s), call by %s", fota_vehi_type, func, ret ? "change" : "unchange");
	return ret;
}

static int fota_precond_parse_m4(fota_precond_t *car_precond, CAN_MSG *canmsg)
{
	int ret = 0;

	if (canmsg->msgid == 0x0CFE6CEE)
	{
		car_precond->car_speed = (canmsg->Data[7] << 8) | canmsg->Data[6];
		car_precond->car_speed = car_precond->car_speed == 0 ? 1 : 0;
		ret = 0x01 << 1;
	}
	else if (canmsg->msgid == 0x18FF12EF)
	{
		car_precond->car_speed = (canmsg->Data[1] << 8) | canmsg->Data[0];
		car_precond->car_speed = car_precond->car_speed == 0 ? 1 : 0;
		ret = 0x01 << 1;
	}
	else if (canmsg->msgid == 0x212)
	{
		car_precond->car_gear = (canmsg->Data[4] >> 2) & 0x07;
		car_precond->car_gear = car_precond->car_gear == 2 ? 1 : 0;
		ret = 0x01 << 2;
	}
	else if (canmsg->msgid == 0x18FF13EF)
	{
		car_precond->car_hv = (canmsg->Data[5] >> 6) & 0x01;
		car_precond->car_hv = car_precond->car_hv == 1 ? 1 : 0;
		ret = 0x01 << 3;
	}
	else if (canmsg->msgid == 0x213)
	{
		car_precond->car_chrg = (canmsg->Data[7] >> 6) & 0x03;
		car_precond->car_chrg = car_precond->car_chrg == 0 ? 1 : 0;
		ret = 0x01 << 4;
	}
	else if (canmsg->msgid == 0x18FEF121)
	{
		car_precond->car_handbrake = (canmsg->Data[0] >> 2) & 0x03;
		car_precond->car_handbrake = car_precond->car_handbrake == 1 ? 1 : 0;
		ret = 0x01 << 5;
	}

	return ret;
}

static int fota_precond_parse_k1_v1(fota_precond_t *car_precond, CAN_MSG *canmsg)
{
	int ret = 0;

	if (canmsg->msgid == 0x431)
	{
		car_precond->car_speed = ((canmsg->Data[4] & 0x07) << 13) | (canmsg->Data[5] << 5) | ((canmsg->Data[6] >> 3) & 0x1F);
		car_precond->car_speed = car_precond->car_speed == 0 ? 1 : 0;
		car_precond->car_handbrake = canmsg->Data[0] & 0x01;
		car_precond->car_handbrake = car_precond->car_handbrake == 1 ? 1 : 0;
		ret = (0x01 << 1) | (0x01 << 5);
	}
	else if (canmsg->msgid == 0x520)
	{
		car_precond->car_speed = (canmsg->Data[0] << 8) | canmsg->Data[1];
		car_precond->car_speed = car_precond->car_speed == 0 ? 1 : 0;
		ret = 0x01 << 1;
	}
	else if (canmsg->msgid == 0x212)
	{
		car_precond->car_gear = (canmsg->Data[4] >> 2) & 0x07;
		car_precond->car_gear = car_precond->car_gear == 2 ? 1 : 0;
		ret = 0x01 << 2;
	}
	else if (canmsg->msgid == 0x521)
	{
		car_precond->car_hv = (canmsg->Data[5] >> 6) & 0x01;
		car_precond->car_hv = car_precond->car_hv == 1 ? 1 : 0;
		ret = 0x01 << 3;
	}
	else if (canmsg->msgid == 0x213)
	{
		car_precond->car_chrg = (canmsg->Data[7] >> 6) & 0x03;
		car_precond->car_chrg = car_precond->car_chrg == 0 ? 1 : 0;
		ret = 0x01 << 4;
	}
	else if (canmsg->msgid == 0x431)
	{
		car_precond->car_handbrake = canmsg->Data[0] & 0x01;
		car_precond->car_handbrake = car_precond->car_handbrake == 1 ? 1 : 0;
		ret = 0x01 << 5;
	}

	return ret;
}

static void fota_hmi_support_parse_m4(CAN_MSG *canmsg)
{
	//MP5(Audio)
	if (HMI_SPRT_ID_M4_MP5 == canmsg->msgid)
	{
		fota_hmi_priority.MP5_Support_hmi = (canmsg->Data[6] >> 7) & 0x01;
	}
	//IC
	else if (HMI_SPRT_ID_M4_IC == canmsg->msgid)
	{
		fota_hmi_priority.IC_Support_hmi = (canmsg->Data[7] >> 7) & 0x01;
	}
	// //VDR
	// else if (HMI_SPRT_ID_M4_VDR == canmsg->msgid)
	// {
	// 	fota_hmi_priority.VDR_Support_hmi = canmsg->Data[0] & 0x01;
	// }
	// //ACC pedal
	// else if (HMI_SPRT_ID_M4_BRAKE == canmsg->msgid)
	// {
	// 	fota_hmi_priority.brake_Support_hmi = 1;
	// }
}

static void fota_hmi_support_parse_k1_v1(CAN_MSG *canmsg)
{
	//MP5(Audio)
	if (HMI_SPRT_ID_K1V1_MP5 == canmsg->msgid)
	{
		fota_hmi_priority.MP5_Support_hmi = canmsg->Data[0] & 0x01;
	}
	//IC
	else if (HMI_SPRT_ID_K1V1_IC == canmsg->msgid)
	{
		fota_hmi_priority.IC_Support_hmi = canmsg->Data[0] & 0x01;
	}
	// //VDR
	// else if (HMI_SPRT_ID_K1V1_VDR == canmsg->msgid)
	// {
	// 	fota_hmi_priority.VDR_Support_hmi = canmsg->Data[0] & 0x01;
	// }
	// //ACC pedal
	// else if (HMI_SPRT_ID_K1V1_BRAKE == canmsg->msgid)
	// {
	// 	fota_hmi_priority.brake_Support_hmi = 1;
	// }
}

static int fota_can_callback(unsigned int event, unsigned int arg1, unsigned int arg2)
{
	fota_precond_t car_precond;

	memset(&car_precond, 0, sizeof(car_precond));

	if (CAN_EVENT_DATAIN == event)
	{
		int i, idx, k;
		assert((int)arg2 > 0);
		CAN_MSG *canmsg = (CAN_MSG *)arg1;
		for (i = 0; i < arg2; i++)
		{
			idx = 0;
			if (canmsg[i].type == 'C')
			{
				if (fota_vehi_type == 0x00 || fota_vehi_type == 0x03)
				{
					idx = fota_precond_parse_m4(&car_precond, &canmsg[i]);
					fota_hmi_support_parse_m4(&canmsg[i]);
				}
				else if (fota_vehi_type == 0x01 || fota_vehi_type == 0x04)
				{
					idx = fota_precond_parse_k1_v1(&car_precond, &canmsg[i]);
					fota_hmi_support_parse_k1_v1(&canmsg[i]);
				}
				else
				{
					idx = fota_precond_parse_k1_v1(&car_precond, &canmsg[i]);
					fota_hmi_support_parse_k1_v1(&canmsg[i]);
				}
				for (k = 1; k <= 5; k++)
				{
					if ((idx >> k) & 0x01)
					{
						if (car_precond.precond[k])
						{
							if (1 != g_ota_precondition[k])
							{
								g_ota_precondition[k] = 1;
								fota_info("%s pass", precond_name[k]);
							}
						}
						else
						{
							if (0 != g_ota_precondition[k])
							{
								g_ota_precondition[k] = 0;
								fota_error("%s no pass", precond_name[k]);
							}
						}
					}
					/*大循环重试升级时未收到的前置条件报文信号默认满足*/
					else
					{
						if(fota_upg_task_upgcnt_get() > 0)
						{
							g_ota_precondition[k] = 1;
						}
					}
				}
			}
		}
	}

	return 0;
}
static int fota_hmican_callback(unsigned int event, unsigned int arg1, unsigned int arg2)
{
	unsigned char HMI_OTA_CommandFeedbackByUI;			//0;disaccpt	1:accpt  2:no option
	unsigned char HMI_OTA_IfConditionNotOKFeedbackByUI; //0:contiun 1:exit  2:reserved
	unsigned char HMI_WRONG_FLAG;
	if (CAN_EVENT_DATAIN == event)
	{
		int i;
		assert((int)arg2 > 0);
		CAN_MSG *canmsg = (CAN_MSG *)arg1;
		for (i = 0; i < arg2; i++)
		{
			if (canmsg[i].type == 'C')
			{
				if (canmsg[i].msgid == hmi_feedback_MsgID &&
					(hmi_feedback_MsgID == HMI_FEEDBACK_ID_K1V1_BRAKE || hmi_feedback_MsgID == HMI_FEEDBACK_ID_M4_BRAKE))
				{
					if (canmsg[i].Data[1])
					{
						static uint64_t lastPrintTime = 0;
						uint64_t currentTime = tm_get_systick();

						if (currentTime >= lastPrintTime + 5000)
						{
							fota_info("start brake for hmi upg!");
							lastPrintTime = currentTime;
						}
						
						if (fota_brake_auth_upg == 1)
						{
							// fota_hmi_upgrade_status_set(FOTA_STATUS_REQ_ACK);
							fota_upgst_rpt_hmi_confirm();
							fota_brake_auth_upg = 0;
						}
					}
				}
				else
				{
					if (canmsg[i].msgid == hmi_feedback_MsgID)
					{
						// fota_info("hmican recv msgid:0x%08X", canmsg[i].msgid);
						HMI_OTA_CommandFeedbackByUI = canmsg[i].Data[0] & 0x03;
						HMI_OTA_IfConditionNotOKFeedbackByUI = (canmsg[i].Data[0] >> 2) & 0x03;
						HMI_WRONG_FLAG = (canmsg[i].Data[0] >> 6) & 0x03;

						switch (fota_status_can_manager)
						{
						case FOTA_STATUS_IDLE:
							break;
						case FOTA_STATUS_REQ:
							break;
						case FOTA_STATUS_REQ_WAIT_RSP:
							if (HMI_OTA_CommandFeedbackByUI == 0x01) // 1:accpt
							{
								fota_error("zd ic accpt request");
								fota_upgst_rpt_hmi_confirm();
								get_hmi_rsp = 1;
								wait_hmi_flag = 0;
								fota_hmi_upgrade_status_set(FOTA_STATUS_REQ_ACK);
							}
							else if (HMI_OTA_CommandFeedbackByUI == 0x00)
							{
								fota_error("zd ic disaccpt request");
								fota_hmi_upgrade_status_set(FOTA_STATUS_REQ_NACK);
								fota_upgst_rpt_hmi_refused();
								get_hmi_rsp = 1;
								wait_hmi_flag = 0;
							}
							else if (HMI_OTA_CommandFeedbackByUI == 0x02)
							{
								fota_error("zd ic timeout");
								fota_hmi_upgrade_status_set(FOTA_STATUS_REQ_TIMEOUT);
								fota_upgst_rpt_hmi_no_rsp((uint8_t *)"\xFF\x02\x22\xFF\xFF\xFF\xFF", 1);
								get_hmi_rsp = 1;
								wait_hmi_flag = 0;
							}
							else if (HMI_OTA_CommandFeedbackByUI == 0x03 && HMI_WRONG_FLAG != 0x03)
							{
								fota_error("zd ic get msg");
								// get_hmi_rsp = 1;
								// wait_hmi_flag = 0;
							}
							else if (HMI_OTA_CommandFeedbackByUI == 0x03 && HMI_WRONG_FLAG == 0x03)
							{
								fota_error("zd ic get unkown meg");
								fota_hmi_upgrade_status_set(FOTA_STATUS_REQ_NACK);
								fota_upgst_rpt_hmi_no_rsp((uint8_t *)"\xFF\x02\x23\xFF\xFF\xFF\xFF", 1);
								get_hmi_rsp = 1;
								wait_hmi_flag = 0;
							}
							break;

						case FOTA_STATUS_REQ_ACK:
							break;
						case FOTA_STATUS_REQ_NACK:
							break;
						case FOTA_STATUS_REQ_TIMEOUT:
							break;

						case FOTA_STATUS_PRECONDITON_CHECK:
							if (HMI_OTA_IfConditionNotOKFeedbackByUI == 0) //precondition
							{
								fota_error("zd ic again check precondition");
								fota_upgst_rpt_hmi_confirm();
								fota_hmi_upgrade_status_set(FOTA_STATUS_PRECONDITON_CHECK_AGAIN);
							}
							else if (HMI_OTA_IfConditionNotOKFeedbackByUI == 1) //no BIJIAO
							{
								fota_error("zd ic again check precondition");
								fota_upgst_rpt_hmi_refused();
								fota_hmi_upgrade_status_set(FOTA_STATUS_IDLE);
							}
							else if (HMI_WRONG_FLAG == 0x03)
							{
								fota_error("zd ic get unkown meg");
								fota_hmi_upgrade_status_set(FOTA_STATUS_REQ_NACK);
								fota_upgst_rpt_hmi_no_rsp((uint8_t *)"\xFF\x02\x23\xFF\xFF\xFF\xFF", 1);
							}

							break;
						case FOTA_STATUS_PRECONDITON_CHECK_SUCCESS:
							break;
						case FOTA_STATUS_PRECONDITON_CHECK_FAIL:
							break;
						case FOTA_STATUS_PRECONDITON_CHECK_AGAIN:
							break;
						case FOTA_STATUS_UPGRADE_START:
							break;
                        case FOTA_STATUS_UPGRADE_CONTINUE:
                            break;
						case FOTA_STATUS_UPGRADE_SUCCESS:
							break;
						case FOTA_STATUS_ROLLBACK_SUCCESS:
							break;
						case FOTA_STATUS_ROLLBACK_FAIL:
							break;
						case FOTA_STATUS_QUERY_FEEDBACK:
							break;
						case FOTA_STATUS_UPGRADE_FAILED_END:
							break;
						}
					}
					//Users active query the upgrade
					if (canmsg[i].msgid == HMI_FEEDBACK_ID_M4_MP5 || canmsg[i].msgid == HMI_FEEDBACK_ID_K1V1_MP5)
					{
						if (((canmsg[i].Data[0] >> 4) & 0x03) == 0x01)
						{
							fota_info("fota hmi query feedback");
							fota_hmi_upgrade_status_set(FOTA_STATUS_QUERY_FEEDBACK);
						}
					}
				}
			}
		}
	}

	// fota_status_can_manager = FOTA_STATUS_REQ;
	return 0;
}

extern void uds_enable_session_maintenance(void);
extern void uds_disable_session_maintenance(void);

static int fota_3e80_test(int argc, const char **argv)
{
 fota_info("test 3e 80");
 uds_enable_session_maintenance();
return 0;
}
static int fota_3e80_test_stop(int argc, const char **argv)
{
 fota_info("test 3e 80 stop");
 uds_disable_session_maintenance();
return 0;
}

extern int32_t ud_Img_LoadS19ToFile(const char *fpath, ud_ImgLtf_t *img, uint8_t wsize);
static ud_ImgLtf_t pImg_test ;

static int fota_load_file_test(int argc, const char **argv)
{
  const char test_file[] = "/mnt/sdcard/fota/111.s19";

  fota_info("file test start");
  ud_Img_LoadS19ToFile(test_file,&pImg_test,0);
   return 0;
}

extern int dir_copy_path(const char *src_path, const char *dst_path);
extern void file_delete(const char *path);

static int test_dir_file(int argc, const char **argv)
{
   int mode = 0;
   if (argc != 2)
    {
        shellprintf(" usage: test_dir_file <fota root path>\r\n");
        return -1;
    }

    if (strlen(argv[0]) > 255)
    {
        shellprintf(" error: path \"%s\" is too long\r\n");
        return -1;
    }
	mode =argv[0][0];
	if( mode == '1')//dir copy
	{
       dir_copy_path(argv[1],"/mnt/sdcard/fota_back/");
	}
	else if( mode == '2')//file delet
	{
        file_delete(argv[1]);
	}
	else
	{
        shellprintf("mode = %d\r\n",mode);
	}

  
   return 0;
}
#if 0
extern  void printf_hu_fota_data(unsigned char cmd,int data_len,unsigned char *buff);

static int test_hu_fota_printf(int argc, const char **argv)
{
  //unsigned char  cmd;
  //int date_len;
  unsigned char buff[] = {0x0D,0x05,0x2A,0x21,0x00,0x00,0x21,0x0D,0x0A};
   //cmd = 0x42;
   
  printf_hu_fota_data(0x42,0,buff);

  shellprintf("wxw 112112\r\n");
   return 0;
}
#endif

extern unsigned char ecu_version_compare;
static int preupgrade_compare(int argc, const char **argv)
{
    shellprintf("test skip pre upgrade version match\r\n");
    ecu_version_compare = 1;
    return 0;
}

static int show_hmi_priority(int argc, const char **argv)
{
	shellprintf("show_hmi_priority:%d\r\n",fota_hmi_priority.result);
	return 0;
}

extern void test_security(void);
void test_igofon(void)
{
	unsigned char igstate = fota_get_on_signal();
	shellprintf("test ig :%d  sssssss\r\n",igstate);
}

int fota_precond_test(int argc, const char **argv)
{
    int tmp = 0;

    if (argc != 1 || sscanf(argv[0], "%u", (unsigned int*)&tmp) != 1)
    {
        shellprintf(" usage: precondtst <flag>\r\n");
        return -1;
    }
    shellprintf("fota_skip_pre_test:%d-->%d\n", fota_skip_pre_test, tmp);
    fota_skip_pre_test = tmp;

	return 0;
}

void fota_hmi_feedback_msgid_set(const char *func)
{
	fota_info("called by %s", func);
	if (fota_hmi_priority.result & 0x01) // MP5
	{
		hmi_feedback_MsgID = (fota_vehi_type == 0x00 || fota_vehi_type == 0x03) ? HMI_FEEDBACK_ID_M4_MP5 : HMI_FEEDBACK_ID_K1V1_MP5;
		fota_info("set hmi_feedback_MsgID is MP5[%#x]", hmi_feedback_MsgID);
		fota_ota_ui_type = FOTA_OTA_UI_MP5;
		fota_hmi_type_to_tsp = FOTA_HMI2TSP_MP5;
	}
	else if (fota_hmi_priority.result & 0x02) // IC
	{
		hmi_feedback_MsgID = (fota_vehi_type == 0x00 || fota_vehi_type == 0x03) ? HMI_FEEDBACK_ID_M4_IC : HMI_FEEDBACK_ID_K1V1_IC;
		fota_info("set hmi_feedback_MsgID is IC[%#x]", hmi_feedback_MsgID);
		fota_ota_ui_type = FOTA_OTA_UI_IC;
		fota_hmi_type_to_tsp = FOTA_HMI2TSP_IC;
	}
	else if (fota_hmi_priority.result & 0x04) //VDR
	{
		hmi_feedback_MsgID = (fota_vehi_type == 0x00 || fota_vehi_type == 0x03) ? HMI_FEEDBACK_ID_M4_VDR : HMI_FEEDBACK_ID_K1V1_VDR;
		fota_info("set hmi_feedback_MsgID is VDR[%#x]", hmi_feedback_MsgID);
		fota_ota_ui_type = FOTA_OTA_UI_VDR;
		fota_hmi_type_to_tsp = FOTA_HMI2TSP_VDR;
	}
	else if (fota_hmi_priority.result == 0x08)
	{
		hmi_feedback_MsgID = (fota_vehi_type == 0x00 || fota_vehi_type == 0x03) ? HMI_FEEDBACK_ID_M4_BRAKE : HMI_FEEDBACK_ID_K1V1_BRAKE;
		fota_info("set hmi_feedback_MsgID is BRAKE[%#x]", hmi_feedback_MsgID);
		fota_ota_ui_type = FOTA_OTA_UI_RSV;
		fota_hmi_type_to_tsp = FOTA_HMI2TSP_ACCPEDAL;
	}
	else
	{
		fota_hmi_priority.result = 0x10;
		hmi_feedback_MsgID = 0xFF;
		fota_info("set hmi_feedback_MsgID is UNK[%#x]", hmi_feedback_MsgID);
		fota_ota_ui_type = FOTA_OTA_UI_RSV;
		fota_hmi_type_to_tsp = FOTA_HMI2TSP_NOHMO;
	}
}

void fota_recali_by_vehi_type_read(const char *func)
{
	if (fota_vehi_type_read(func))
	{
		fota_hmi_feedback_msgid_set(func);
	}
}

static int fota_task_exists_test_flag = 0;
int fota_task_exists_test_set(int argc, const char **argv)
{
	int flag = 0;

	if (argc != 1)
	{
		shellprintf(" usage: tasktstset <0/1>\r\n");
		return -1;
	}

	flag = (!strcmp(argv[0], "0")) ? 0 : 1;

	shellprintf("fota_task_exists_test_flag set %d -> %d\r\n", fota_task_exists_test_flag, flag);
	fota_task_exists_test_flag = flag;

	return 0;
}

int fota_hmi_brief_info(void)
{
    fota_info("fota_vehi_type:0x%X\r\n", fota_vehi_type);
    fota_info("hmi result    :%#x(0x01[MP5] | 0x02[IC] | 0x04[VDR] | 0x08[BRAKE] | 0x10[UNK])\r\n", fota_hmi_priority.result);
    fota_info("hmi_fb_msgid  :%#x\r\n", hmi_feedback_MsgID);
    fota_info("ota_ui_type   :%d(0:IC,1:MP5,2:VDR,3:rsv)\r\n", fota_ota_ui_type);
    fota_info("hmi_to_tsp    :%d(0:VDR,1:IC,2:MP5,3:no HMI,4:brake,0xff:unknown)\r\n", fota_hmi_type_to_tsp);
    return 0;
}

int fota_hmi_priority_file_delete(int argc, const char** argv)
{
	file_delete(Hmi_priority_filePath);
	file_delete(FOTA_HMI_PRI_FILE);
	shellprintf("delete hmi priority file. ");

	return 0;
}

int fota_main_show_version(int argc, const char** argv)
{
	shellprintf("--------------------------------------------------------start--------------------------------------------------------\r\n");
	fota_show_version();
	shellprintf("---------------------------------------------------------end---------------------------------------------------------\r\n");
	
	return 0;
}

int fota_parse_xml_test(int argc, const char **argv)
{
	int ret = 0, i = 0;
	item_info_t item_info[FOTA_MAX_ECU];
	memset(item_info, 0, sizeof(item_info));

	if (argc != 0)
	{
		shellprintf("usage: xmltst\r\n");
		return -1;
	}

	ret = fota_load_fota_bus(item_info);
	if (ret)
	{
		fota_error("load: \"%s\" failed", argv[0]);
	}
	else
	{
		for (i = 0; i < FOTA_MAX_ECU && item_info[i].port; i++)
		{
        	shellprintf(" ITEM[%d]\r\n", i + 1);
			shellprintf("     pid          : %X\r\n", item_info[i].pid);
			shellprintf("     rid          : %X\r\n", item_info[i].rid);
			shellprintf("     fid          : %X\r\n", item_info[i].fid);
			shellprintf("     port         : %d\r\n", item_info[i].port);
			shellprintf("     partno_did   : %X\r\n", item_info[i].partno_did);
			shellprintf("     name_did     : %X\r\n", item_info[i].name_did);
			shellprintf("     supply_did   : %X\r\n", item_info[i].supply_did);
			shellprintf("     system_hw_did: %X\r\n", item_info[i].system_hw_did);
			shellprintf("     vendor_hw_did: %X\r\n", item_info[i].vendor_hw_did);
			shellprintf("     system_sw_did: %X\r\n", item_info[i].system_sw_did);
			shellprintf("     vendor_sw_did: %X\r\n", item_info[i].vendor_sw_did);
		}
	}
	return ret;
}

int fota_hmi_info(int argc, const char **argv)
{
	shellprintf("fota_vehi_type:0x%X\r\n", fota_vehi_type);
	shellprintf("MP5_sprt_hmi  :%d\r\n", fota_hmi_priority.MP5_Support_hmi);
	shellprintf("IC_sprt_hmi   :%d\r\n", fota_hmi_priority.IC_Support_hmi);
	shellprintf("VDR_sprt_hmi  :%d\r\n", fota_hmi_priority.VDR_Support_hmi);
	shellprintf("BRK_sprt_hmi  :%d\r\n", fota_hmi_priority.brake_Support_hmi);
	shellprintf("result        :%#x(0x01[MP5] | 0x02[IC] | 0x04[VDR] | 0x08[BRAKE] | 0x10[UNK])\r\n", fota_hmi_priority.result);
	shellprintf("id_req        :%#x\r\n", (fota_vehi_type == 0x00 || fota_vehi_type == 0x03) ? HMI_TBOX_OTA_ID_M4 : HMI_TBOX_OTA_ID_K1V1);
	shellprintf("id_fb_mp5     :%#x\r\n", (fota_vehi_type == 0x00 || fota_vehi_type == 0x03) ? HMI_FEEDBACK_ID_M4_MP5 : HMI_FEEDBACK_ID_K1V1_MP5);
	shellprintf("id_fb_ic      :%#x\r\n", (fota_vehi_type == 0x00 || fota_vehi_type == 0x03) ? HMI_FEEDBACK_ID_M4_IC : HMI_FEEDBACK_ID_K1V1_IC);
	shellprintf("id_fb_vdr     :%#x\r\n", (fota_vehi_type == 0x00 || fota_vehi_type == 0x03) ? HMI_FEEDBACK_ID_M4_VDR : HMI_FEEDBACK_ID_K1V1_VDR);
	shellprintf("id_fb_brk     :%#x\r\n", (fota_vehi_type == 0x00 || fota_vehi_type == 0x03) ? HMI_FEEDBACK_ID_M4_BRAKE : HMI_FEEDBACK_ID_K1V1_BRAKE);
	shellprintf("id_fb_unk     :%#x\r\n", 0xFF);
	shellprintf("hmi_fb_msgid  :%#x\r\n", hmi_feedback_MsgID);
	shellprintf("ota_ui_type   :%d(0:IC,1:MP5,2:VDR,3:no HMI)\r\n", fota_ota_ui_type);
	shellprintf("hmi_to_tsp    :%d(0:VDR,1:IC,2:MP5,3:no HMI,4..0xff:rsv)\r\n", fota_hmi_type_to_tsp);
	shellprintf("\r\n");

	shellprintf("hmi support parse   MP5, canid:%#8x\r\n", (fota_vehi_type == 0x00 || fota_vehi_type == 0x03) ? HMI_SPRT_ID_M4_MP5 : HMI_SPRT_ID_K1V1_MP5);
	shellprintf("hmi support parse    IC, canid:%#8x\r\n", (fota_vehi_type == 0x00 || fota_vehi_type == 0x03) ? HMI_SPRT_ID_M4_IC : HMI_SPRT_ID_K1V1_IC);
	shellprintf("hmi support parse   VDR, canid:%#8x\r\n", (fota_vehi_type == 0x00 || fota_vehi_type == 0x03) ? HMI_SPRT_ID_M4_VDR : HMI_SPRT_ID_K1V1_VDR);
	shellprintf("hmi support parse   BRK, canid:%#8x\r\n", (fota_vehi_type == 0x00 || fota_vehi_type == 0x03) ? HMI_SPRT_ID_M4_BRAKE : HMI_SPRT_ID_K1V1_BRAKE);
	shellprintf("\r\n");

	return 0;
}


int fota_shell_hmi_auth(int argc, const char **argv)
{

    if(argc < 1)
    {
        shellprintf("Para error! Usage: hmiauth <0/1>");
        return -1;
    }

    int cmd = argv[0][0] - '0';

    if (cmd == 0x01) // 1:accpt
    {
        shellprintf("shell ic accpt request\n");
        fota_upgst_rpt_hmi_confirm();
        get_hmi_rsp = 1;
        wait_hmi_flag = 0;
        fota_hmi_upgrade_status_set(FOTA_STATUS_REQ_ACK);
    }
    else if (cmd == 0x00)
    {
        shellprintf("shell ic disaccpt request\n");
        fota_hmi_upgrade_status_set(FOTA_STATUS_REQ_NACK);
        fota_upgst_rpt_hmi_refused();
        get_hmi_rsp = 1;
        wait_hmi_flag = 0;
    }
    else
    {
        shellprintf("Unknown cmd: %d ,%s\n", cmd, argv[0]);
    }

    return 0;
}

int fota_shell_task_end(int argc, const char** argv)
{
    extern void fota_upgst_rpt_task_end(void);
    shellprintf("Shell end fota task!!!\n");
	task_file_delete();
    fota_upgst_rpt_task_end();
	// fota_upgst_rpt_tsp_cancel();
	fota_upgst_data_init();
    return 0;
}

static int fota_task_dir_chk_mk(void)
{
	if (!dir_exists(FOTA_TASK_DIR))
	{
		int ret = 0;
		ret = dir_make_path(FOTA_TASK_DIR, S_IRUSR | S_IWUSR | S_IXUSR, 0);
		if (0 != ret)
		{
			fota_error("dir(%s) created failed, ret:%d", FOTA_TASK_DIR, ret);
		}
		else
		{
			fota_info("dir(%s) created succeed", FOTA_TASK_DIR);
		}
	}

	if (!dir_exists(FOTA_BACK_DIR))
	{
		int ret = 0;
		ret = dir_make_path(FOTA_BACK_DIR, S_IRUSR | S_IWUSR | S_IXUSR, 0);
		if (0 != ret)
		{
			fota_error("dir(%s) created failed, ret:%d", FOTA_BACK_DIR, ret);
		}
		else
		{
			fota_info("dir(%s) created succeed", FOTA_BACK_DIR);
		}
	}

	return 0;
}

int fota_init(int phase)
{
    int ret = 0;
	unsigned int len;

    ret |= xml_init(phase);
    
    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
			fota_log_loop_init();
			fota_task_dir_chk_mk();
			fota_task_para_init();
			fota_para_read_set();
			fota_file_down_para_init();
			fota_file_down_task_poweron_chk();
			fota_vehi_type_read(__FUNCTION__);
			// fota_log_init();
			if (file_exists(Hmi_priority_filePath))
			{
				len = sizeof(fota_hmi_priority.result);
				ret = file_read(Hmi_priority_filePath, (unsigned char *)&(fota_hmi_priority.result), &len);
				if (ret != 0)
				{
					fota_hmi_priority.result = 0;
					fota_error("read priority file fail");
					hmi_check_st = 1;
				}
				else
				{
					hmi_priority_checkover = 1;
					fota_error("read priority file succeed, result:%d", fota_hmi_priority.result);
				}
			}
			else
			{
				if(file_exists(FOTA_HMI_PRI_FILE))
				{
					len = sizeof(fota_hmi_priority.result);
					ret = file_read(FOTA_HMI_PRI_FILE, (unsigned char *)&(fota_hmi_priority.result), &len);
					if (ret != 0)
					{
						fota_hmi_priority.result = 0;
						fota_error("read backup priority file fail");
						hmi_check_st = 1;
					}
					else
					{
						hmi_priority_checkover = 1;
						fota_error("read backup priority file succeed, result:%d", fota_hmi_priority.result);
					}
				}
				else
				{
					hmi_check_st = 1; // force check priority
					fota_error("%s not exist", Hmi_priority_filePath);
				}
			}
			fota_hmi_priority.result = hmi_check_st == 1 ? 0x02 : fota_hmi_priority.result;
			fota_hmi_feedback_msgid_set(__FUNCTION__);
            ret |= pm_reg_handler(MPU_MID_FOTA, fota_sleep_handler);
            ret |= can_register_callback(fota_can_callback);
			ret |= can_register_callback(fota_hmican_callback);
            ret |= shell_cmd_register("hextst", fota_test_hex, "test Hex");
			ret |= shell_cmd_register("ecmhextst", fota_test_ecm_hex, "test ECM Hex");
            ret |= shell_cmd_register("fotatst", fota_test, "test FOTA");
            ret |= shell_cmd_register("unzip", fota_unzip,  "unzip .zip file");
            ret |= shell_cmd_register("fotonecui", fota_foton_info,  "get foton ECU information");
			ret |= shell_cmd_register("test_3e80", fota_3e80_test,  "get foton ECU information");
			ret |= shell_cmd_register("test_3e80_stop", fota_3e80_test_stop,  "get foton ECU information");
			ret |= shell_cmd_register("test_file", fota_load_file_test,  "get foton ECU information");
			ret |= shell_cmd_register("test_dir_file", test_dir_file,  "get foton ECU information");
			ret |= shell_cmd_register("test_preupgrade_compare", preupgrade_compare,  "get foton ECU information");
			ret |= shell_cmd_register("show_hmi_priority", show_hmi_priority,  "get foton ECU information");
			ret |= shell_cmd_register("testifogoff", test_igofon,  "get foton ECU information");
			ret |= shell_cmd_register("keepsnedic", keep_send_ic,  "get foton ECU information");
			ret |= shell_cmd_register("testsec", test_security,  "get foton ECU information");
			ret |= shell_cmd_register("fotagettime", fota_get_time_test,  "get foton ECU information");
			ret |= shell_cmd_register("precondtst", fota_precond_test,  "set fota precondition skip");
			ret |= shell_cmd_register("ecuinfset", ecu_info_set,  "set fota ecu info");
			ret |= shell_cmd_register("loglpcnt", fota_log_loop_test_cnt,  "set fota log loop test cnt");
			ret |= shell_cmd_register("tasktstset", fota_task_exists_test_set,  "fota_task_exists_test_flag set");
			ret |= shell_cmd_register("hmiinfo", fota_hmi_info,  "hmi information show");
			ret |= shell_cmd_register("hmiauth", fota_shell_hmi_auth, "set hmi update auth");
        	ret |= shell_cmd_register("otaend", fota_shell_task_end, "set ota task end, send to tsp");
			ret |= shell_cmd_register("hmifiledelete", fota_hmi_priority_file_delete, "delete hmi priority file");
			ret |= shell_cmd_register("otaver", fota_main_show_version, "show ota version");
			ret |= shell_cmd_register("xmlparse", fota_parse_xml_test, "parse xml");
			//ret |= shell_cmd_register("test_dir_rm_file", test_dir_rm_file,  "get foton ECU information");
			//ret |= shell_cmd_register("test_eol_file", test_eol_file,  "get foton ECU information");
			//ret |= shell_cmd_register("test_hu_fota_printf", test_hu_fota_printf,  "test");
	    //	ret |= shell_cmd_register("fotahutest", fota_hu_test,  "get foton ECU information");
		//	ret |= shell_cmd_register("fota_pre_test", fota_pre_test,  "get foton ECU information");
		//	ret |= shell_cmd_register("fota_start_test", fota_start_test,  "get foton ECU information");
            //ret |= shell_cmd_register("fotonunzip", fota_foton_unzip,  "test unzip");
            //ret |= shell_cmd_register("file_test", file_test_option,  "file option test");
            //ret |= shell_cmd_register("file_struct", file_struct_study,  "file option test");
          //  ret |= shell_cmd_register("fotaecuitest", fota_ecui_test,  "get foton ECU information");
 
            break;
    }

	ret |= fota_prot_init(phase);

    return ret;
}

#define INIT_FUNC(f) int (* const _initfn_##f)(void) __attribute__((unused, section(".appinit"))) = f

int test(void)
{
    printf("\n----------initialize function call----------\n");
    return 0;
}
INIT_FUNC(test);

int fota_upg_task_cancel_chk(void)
{
	if (fota_status_can_manager != FOTA_STATUS_UPGRADE_START && fota_upg_task_tsp_cancel == 1)
	{
		if (fota_file_down_task_is_busy())
		{
			fota_error("tsp file delete but file down is downloading");
			fota_file_down_task_cancel();
			fota_upg_task_tsp_cancel = 0;
			return 0;
		}
		fota_upg_task_abort(1, "tsp file delete!");
		fota_upg_task_tsp_cancel = 0;
		return 1;
	}
	return 0;
}

static void *fota_st_chk_main(void)
{
    fota_info("fota st chk thread running");

    prctl(PR_SET_NAME, "FOTA_ST_CHK");

    while (1)
    {
		fota_vehi_info_rpt_chk();
		check_hmi_priority();
		fota_file_down_chk();
		fota_upgst_period_rpt_chk();
		fota_log_loop_test();

        usleep(200 * 1000);
    }
	return NULL;
}

static int fota_st_chk_run(void)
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

int fota_run(void)
{
    int ret = 0;
    pthread_t tid;
    pthread_attr_t ta;

   // int (*testfun)(void) = appinit_s;
    
  //  testfun();
  //  appinit_s();
    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);

    ret = pthread_create(&tid, &ta, (void *)fota_main, NULL);

    if (ret != 0)
    {
        fota_error("create thread fail: %s", strerror(errno));
        return ret;
    }

	ret |= fota_hu_run();
	ret |= fota_st_chk_run();

    return ret;
}
void printf_hu_fota_data(unsigned char cmd,int data_len,unsigned char *buff)
{
    int size = 0,i = 0;
	char buf[1028];
	
    if((cmd >= 0x41)&&(cmd<= 0x47))
	{
         size += sprintf(buf + size, "\r\n");
         for(i=0;i < data_len + 9 ;i++)
         {
             size += sprintf(buf + size," %02x",buff[i]);
	     }
		 size = sprintf(buf + size, "\r\n");
	     fota_info("  %s  ", buf);
	}
   
}



unsigned char check_powerdrop_st(void)
{
	unsigned short Power_voltage;
	unsigned int len=1;
	unsigned char ret=0;
	unsigned char buff[10]={0};
	if (file_exists(PowerDrop_SaveSt_PATH))
	{
		ret = file_read(PowerDrop_SaveSt_PATH,buff,&len);
		if (ret == 0 && buff[0] == '1')
		{
			return 1;
		}
		else
		{
			return 0;
		}
	}
	Power_voltage = dev_get_power_voltage();
	if (Power_voltage <= 5 * 1000)
	{
		if (!file_exists(PowerDrop_SaveSt_PATH))
		{
			ret = file_write_atomic(PowerDrop_SaveSt_PATH,(unsigned char *)"1", \
				 strlen("1"), S_IRUSR | S_IWUSR | S_IXUSR);
		}
		return 1;
	}
	else
	{
		return 0;
	}
}

void hmi_priority_file_backup(void)
{
	if(file_exists(FOTA_HMI_PRI_FILE))
	{
		file_delete(FOTA_HMI_PRI_FILE);
	}

	if(file_copy(Hmi_priority_filePath,FOTA_HMI_PRI_FILE))
	{
		fota_error("hmi priority file backup failed");
	}
}

extern int get_vin_write_flag(void);
extern void set_vin_write_flag(bool flag);
void check_hmi_priority(void)
{
	static unsigned char cnt=0,ret=0,last_on_st=0;
	unsigned char curr_on_st = fota_get_on_signal();
	uint16_t power_vol = 0;
	static int power_drop2on_chk_cnt = 0;

	if (last_on_st == 0 && curr_on_st) //on recover
	{
		power_drop2on_chk_cnt = 3;
		fota_info("kl15 off to on! power_drop2on_chk_cnt:%d", power_drop2on_chk_cnt);
		fota_vehi_type_read(__FUNCTION__);
	}
	else if (last_on_st && !curr_on_st)
	{
		if (hmi_check_st)
		{
			fota_info("hmi priority abort because kl15 on to off");
			fota_info("powerdrop_st:%d, power_vol:%d, power_drop2on_chk_cnt:%d, vin_write_flag:%d, hmi_check_st:%d",
					  ret, power_vol, power_drop2on_chk_cnt, get_vin_write_flag(), hmi_check_st);
		}
		fota_info("kl15 on to off! power_drop2on_chk_cnt:%d", power_drop2on_chk_cnt);
		power_drop2on_chk_cnt = 0;
		hmi_check_st = 0;
		cnt = 0;
	}
	last_on_st = curr_on_st;

	if ((++cnt)%5 == 0)
	{
		ret = check_powerdrop_st();
		if (power_drop2on_chk_cnt > 0)
		{
			power_drop2on_chk_cnt--;
			power_vol = dev_get_power_voltage();
			fota_info("kl15 off to on! powerdrop_st:%d, power_vol:%d, power_drop2on_chk_cnt:%d, vin_write_flag:%d",
					  ret, power_vol, power_drop2on_chk_cnt, get_vin_write_flag());
			if ((ret == 1 && power_vol >= 11500) || get_vin_write_flag() == true) //powerdroped and power on or vin write
			{
				fota_info("hmi check requirement ok,wait 30s!");
				hmi_check_st = 1;
				power_drop2on_chk_cnt = 0;
				cnt=0;
			}
			else if (ret == 1)
			{
				power_drop2on_chk_cnt++;
			}
		}
		if (fota_task_exists_test_flag || fota_upg_task_taskst_get())
		{
			if (hmi_check_st)
			{
				fota_info("hmi priority abort because task exists");
				fota_info("powerdrop_st:%d, power_vol:%d, power_drop2on_chk_cnt:%d, hmi_check_st:%d, hmi_priority_checkover:%d",
						  ret, power_vol, power_drop2on_chk_cnt, hmi_check_st, hmi_priority_checkover);
			}
			hmi_priority_checkover = 1;
			power_drop2on_chk_cnt = 0;
			hmi_check_st = 0;
			cnt = 0;
		}
		if (hmi_check_st == 1)
		{
			if (cnt == 150)
			{
				fota_info("wait 30s,time out");
				fota_info("fota_hmi_priority.MP5_Support_hmi:%d", fota_hmi_priority.MP5_Support_hmi);
				fota_info("fota_hmi_priority.IC_Support_hmi:%d", fota_hmi_priority.IC_Support_hmi);
				fota_info("fota_hmi_priority.VDR_Support_hmi:%d", fota_hmi_priority.VDR_Support_hmi);
				fota_info("fota_hmi_priority.brake_Support_hmi:%d", fota_hmi_priority.brake_Support_hmi);
				// hmi_check_st = 0;
				// hmi_priority_checkover = 1;
				// return;
				if (fota_hmi_priority.MP5_Support_hmi)
				{
					fota_hmi_priority.result = 0x01;
				}
				else if (fota_hmi_priority.IC_Support_hmi)
				{
					fota_hmi_priority.result = 0x02;
				}
				/*不再上报刹车油门及部标机标定结果*/
				// else if (fota_hmi_priority.VDR_Support_hmi)
				// {
				// 	fota_hmi_priority.result = 0x04;
				// }
				// else if(fota_hmi_priority.brake_Support_hmi)
				// {
				// 	fota_hmi_priority.result = 0x08;
				// }
				else
				{
					fota_hmi_priority.result = 0x10;
				}
				hmi_priority_checkover = 1;
				fota_hmi_feedback_msgid_set(__FUNCTION__);
				fota_info("wait 30s,time out,hmi feedback MsgID:0x%x",hmi_feedback_MsgID);
				ret = file_write_atomic(Hmi_priority_filePath,(unsigned char *)&(fota_hmi_priority.result),
				 1, S_IRUSR | S_IWUSR | S_IXUSR);
				if (ret != 0)
				{
					fota_error("write priority fail");
				}
				hmi_priority_file_backup();
				hmi_check_st=0;
				set_vin_write_flag(false);
				file_delete(PowerDrop_SaveSt_PATH);
			}
		}
		if (cnt == 255)
			cnt = 0;
	}
}

int fota_upg_task_abort(int iscancel, const char *str)
{
	task_file_delete();
	fota_info("%s", str);
	fota_status_can_manager = FOTA_STATUS_IDLE;
	if (iscancel)
	{
		fota_upgst_rpt_tsp_cancel();
	}
	fota_upgst_rpt_task_end();

	return 0;
}

int fota_upg_task_expired_check(void)
{
	static int task_busy_flag = 0;

	if (fota_status_can_manager != FOTA_STATUS_UPGRADE_START && fota_upg_task_is_expired())
	{
		if (fota_file_down_task_is_busy())
		{
			if (!task_busy_flag)
				fota_error("task over time file delete but file down is downloading");
			task_busy_flag = 1;
			fota_file_down_task_cancel();
			return 1;
		}
		fota_upg_task_abort(0, "task over time file delete!");
		task_busy_flag = 0;
		return 1;
	}
	task_busy_flag = 0;

	return 0;
}

