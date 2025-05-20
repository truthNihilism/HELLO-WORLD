#include "dev_api.h"
#include "timer.h"
#include "log.h"
#include <pthread.h>
#include "diag.h"
#include "pm_api.h"
#include "dir.h"
#include "file.h"
#include "scom_api.h"
#include "../scom/scom_tl.h"
#include "foton_api.h"

static pthread_mutex_t emmc_status_mutex;
static pthread_mutex_t emmc_regtbl_mutex;
static EMMC_REG_TBL emmc_tbl;

static DIAG_EMMC_STATUS current_emmc_status = 0;

static int emmc_flag = 0 ;

void dev_emmc_init(INIT_PHASE phase)
{

    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            pthread_mutex_init(&emmc_status_mutex, NULL);
            pthread_mutex_init(&emmc_regtbl_mutex, NULL);
            set_emmc_status(DIAG_EMMC_UNKNOWN);
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
            break;

        default:
        break;
    }

}


/****************************************************************
 function:     get_emmc_status()
 description:  get emmc_status
 input:        none
 output:       none
 return:       none
 *****************************************************************/
DIAG_EMMC_STATUS get_emmc_status(void)
{
    DIAG_EMMC_STATUS status = 0;
    pthread_mutex_lock(&emmc_status_mutex);
    status = current_emmc_status;
    pthread_mutex_unlock(&emmc_status_mutex);
    return status;
}


/****************************************************************
 function:     set_emmc_status()
 description:
 input:        none
 output:       none
 return:       none
 *****************************************************************/
void set_emmc_status(DIAG_EMMC_STATUS status)
{
    pthread_mutex_lock(&emmc_status_mutex);
    current_emmc_status = status;
    pthread_mutex_unlock(&emmc_status_mutex);
}

/****************************************************************
function:     emmc status_notify_changed
description:  if emmc status is changed,this function will be called
input:        nm_status_changed callback
output:       none
return:       0 indicates success;
              others indicates failed
****************************************************************/
int emmc_status_notify_changed(DIAG_EMMC_STATUS            status)
{
    int i, ret;

    for (i = 0 ; i < emmc_tbl.used_num; i++)
    {
        ret = emmc_tbl.changed[i](status);

        if (ret != 0)
        {
            log_e(LOG_DEV, "send emmc changed msg failed,ret:%d", ret);
            return -1;
        }
    }
    return 0;
}

/****************************************************************
function:     emmc_register_status_changed
description:  if emmc status is changed,notify callback
input:        emmc_status_changed callback
output:       none
return:       0 indicates success;
              others indicates failed
****************************************************************/
int emmc_register_status_changed(emmc_status_changed             callback)
{
    /* the paramerter is invalid */
    if (NULL == callback)
    {
        log_e(LOG_NM, "callback is NULL");
        return DEV_INVALID_PARA;
    }

    pthread_mutex_lock(&emmc_regtbl_mutex);

    if (emmc_tbl.used_num >= EMMC_MAX_REG_TBL)
    {
        pthread_mutex_unlock(&emmc_regtbl_mutex);
        log_e(LOG_DEV, "emmc register table overflow");
        return -1;
    }

    emmc_tbl.changed[emmc_tbl.used_num] = callback;
    emmc_tbl.used_num++;
    pthread_mutex_unlock(&emmc_regtbl_mutex);
    return 0;
}


/****************************************************************
 function:     dev_set_umount_flag
 description:  set umount
 input:        none
 output:       none
 return:       none
 *****************************************************************/
void dev_set_umount_flag(void)
{
    pthread_mutex_lock(&emmc_status_mutex);
    emmc_flag = 1;
    pthread_mutex_unlock(&emmc_status_mutex);
}
/****************************************************************
 function:     dev_set_mount_flag
 description:  set mount
 input:        none
 output:       none
 return:       none
 *****************************************************************/
void dev_set_mount_flag(void)
{
    pthread_mutex_lock(&emmc_status_mutex);
    emmc_flag = 0;
    pthread_mutex_unlock(&emmc_status_mutex);
}

int dev_get_mount_enable(void)
{
    int res = 0;

    pthread_mutex_lock(&emmc_status_mutex);
    res = emmc_flag;
    pthread_mutex_unlock(&emmc_status_mutex);

    return res;

}

/****************************************************************
 function:     dev_diag_emmc
 description:  remount emmc
 input:        none
 output:       none
 return:       none
 *****************************************************************/
void dev_diag_emmc(void)
{
    int ret, emmc_status;
    FILE *ptream;
    RTCTIME abstime;
    static unsigned long long err_time = 0;
	static unsigned char emmc_tick = 0;
	static unsigned char umount_tick = 0;

    if (dev_diag_emmc_get_format_flag())
    {
        log_o(LOG_DEV, "emmc is formatting!!!!");
        return;
    }
    pthread_mutex_lock(&emmc_status_mutex);
    emmc_status = dev_diag_get_emmc_status();

    if(emmc_status != current_emmc_status)
    {
        log_o(LOG_DEV, "emmc status is changed!!!");
        current_emmc_status = emmc_status;
        emmc_status_notify_changed(emmc_status);
        if(emmc_status != DIAG_EMMC_OK)
        {
            log_reset_precondition_disk();
        }
    }

    /* maybe driver not load */
    if((DIAG_EMMC_NOT_EXIST == emmc_status) && ( scom_tl_get_state() >= SCOM_TL_STATE_IDLE ) )
    {
        log_e(LOG_DEV, "emmc driver is loaded failed!");
        log_o(LOG_DEV, "echo 1 !!!");
        system("echo 1 > /sys/devices/7864900.sdhci/mmc_host/mmc1/clk_scaling/enable_emmc");
        if( 0 == err_time )
        {
            err_time = tm_get_time();
        }

        if( tm_get_time() - err_time > DIAG_EMMC_MAX_FAULT_TIME )
        {
            pm_send_evt(MPU_MID_DEV, PM_EVT_RESTART_4G_REQ);
            err_time = 0;
            log_o(LOG_DEV, "emmc is fault for a long time, reset 4G....");
            pthread_mutex_unlock(&emmc_status_mutex);
            return;
        }
    }
    else if (DIAG_EMMC_NOT_FORMAT == emmc_status)
    {
         log_e(LOG_DEV, "emmc not format!");
         err_time = 0;
         log_o(LOG_DEV, "echo 0 !!!");
         //system("echo 0 > /sys/devices/7864900.sdhci/mmc_host/mmc1/clk_scaling/enable_emmc");
         pthread_mutex_unlock(&emmc_status_mutex);
         return;
    }
    /* mount ponit not exist */
    else if (DIAG_EMMC_UMOUNT_POINT_NOT_EXIST == emmc_status)
    {
        err_time = 0;
        ret = dir_make_path(COM_SDCARD_DIR, S_IRUSR | S_IWUSR | S_IXUSR, false);

        if (0 != ret)
        {
            log_e(LOG_DEV, "create mount point failed, ret:%08x", ret);
            pthread_mutex_unlock(&emmc_status_mutex);
            return;
        }

        log_o(LOG_DEV, "create mount point OK!!!!");
    }
    else
    {
        err_time = 0;
    }

    /* umount */
    if (DIAG_EMMC_UMOUNT == dev_diag_get_emmc_status() && emmc_flag == 0)
    {
    	umount_tick++;
		if( umount_tick  < 15 )
		{
			log_e( LOG_DEV , "umount tick %d",umount_tick);
			pthread_mutex_unlock(&emmc_status_mutex);
			return;
		}


		if( !file_exists("/tmp/sleep") )  
		{
			//file_create("/tmp/sleep" , 0644);
		}
		
		if( umount_tick < 20 )
		{
			log_e( LOG_DEV , "umount tick %d",umount_tick);
			pthread_mutex_unlock(&emmc_status_mutex);
			return;
		}

        tm_get_abstime(&abstime);
		
		if( file_exists("/tmp/mount_flag") )
		{
			pthread_mutex_unlock(&emmc_status_mutex);
			return;
		}
		
		file_create("/tmp/mount_flag",0644);
		
        log_o(LOG_DEV, "mount emmc,date:%u.%u.%u %u:%u:%u",
              abstime.year, abstime.mon, abstime.mday,
              abstime.hour, abstime.min, abstime.sec);
        ptream = popen("mount /dev/mmcblk0p1 /mnt/sdcard/", "r");

        if (!ptream)
        {
            log_e(LOG_DEV, "mount emmc failed:%s", strerror(errno));
            pthread_mutex_unlock(&emmc_status_mutex);			
			file_delete("/tmp/mount_flag");
			file_delete("/tmp/sleep");
			return;
        }

        pclose(ptream);		
		file_delete("/tmp/mount_flag");
		file_delete("/tmp/sleep");
		
        log_o(LOG_DEV, "remount eMMC OK!!!!");
        log_o(LOG_DEV, "echo 2 !!!");
        system("echo 2 > /sys/devices/7864900.sdhci/mmc_host/mmc1/clk_scaling/enable_emmc");
    }

	if( DIAG_EMMC_OK == dev_diag_get_emmc_status() )
	{
		umount_tick = 0;
		if( emmc_tick == 0 || emmc_tick == 20 )
		{
			log_i( LOG_DEV , " diage mmc ok , echo 2");
			system("echo 2 > /sys/devices/7864900.sdhci/mmc_host/mmc1/clk_scaling/enable_emmc");//停止内核轮训检测emmc，由应用来进行检测
			if( emmc_tick  >= 20 )
			{
				emmc_tick = 0;
			}
		}
		emmc_tick++;		
	}

    pthread_mutex_unlock(&emmc_status_mutex);
}

