
#include <stdio.h>
#include "com_app_def.h"
#include "log.h"
#include "tcom_api.h"
#include "shell_api.h"
#include "cfg_api.h"
#include "gps_api.h"
#include "can_api.h"
#include "pm_api.h"
#include "nm_api.h"
#include "at.h"
#include "scom.h"
#include "dev.h"
#include "assist.h"
#include "sock_api.h"
#include "gb32960_api.h"
#include "foton_api.h"
#include "dsu_api.h"
#include "uds.h"
#include "fct.h"
#include "timer.h"
#include "file.h"
#include "ftp_api.h"
#include "fota_api.h"
#include "http_uploader_api.h"
#include "rawcan_http_api.h"
#ifdef FOTON_AUTO_REG
#include "udef_cfg_api.h"
#endif
#include "poweron_ecu_diag.h"

#if 0   //FUNC_CAR_38

int main(int argc , char **argv)
{
    int ret;
    int i, j;
    typedef int (*module_init_fn)(INIT_PHASE phase);
    typedef int (*module_run_fn)(void);

    prctl(PR_SET_NAME, "MAIN");
    static module_init_fn init_tbl[] =
    {
        tcom_init,
        scom_init,
		#ifdef FOTON_AUTO_REG
		udef_cfg_init,
		#endif
        cfg_init,
        gps_init,
        can_init,
        shell_init,
        nm_init,
        at_init,
        dev_init,
        pm_init,
        sock_init,
        ftp_init,
        assist_init,
        gb_init,
        ft_init,
        dsu_init,
        uds_init,
        fct_init,
        fota_init,
        nevlink0_init,
        nevlink1_init,
        httpuploader_init,
        rawcan_http_init,
        poweron_diag_init
    };

    static module_run_fn run_tbl[] =
    {
        tcom_run,
        scom_run,
        cfg_run,
        gps_run,
        can_run,
        shell_run,
        nm_run,
        at_run,
        dev_run,
        pm_run,
        assist_run,
        gb_run,
        ft_run,
        dsu_run,
        uds_run,
        fct_run,
        fota_run,
        nevlink0_run,
        nevlink1_run,
        httpuploader_run,
        rawcan_http_run,
        poweron_diag_run
    };

    log_init();
    tm_set_base(tm_get_systick());

    for (j = 0; j < INIT_PHASE_COUNT; j++)
    {
        for (i = 0; i < sizeof(init_tbl) / sizeof(module_init_fn); i++)
        {
            if(init_tbl[i]){
                ret = (init_tbl[i])(j);
                if (ret != 0)
                {
                    log_e(LOG_MAIN, "module(%u) init in phase(%u) failed,ret:%#X",  i, j, ret);
                    return -1;
                }
                log_o(LOG_MAIN, "module(%u) init in phase(%u) successfully", i, j);
            }
        }
    }

    for (i = 0; i < sizeof(run_tbl) / sizeof(module_run_fn); i++)
    {
        if(run_tbl[i]){
            ret = (run_tbl[i])();
            if (ret != 0)
            {
                log_e(LOG_MAIN, "module(%u) startup failed,ret:%#X",  i, ret);
                return -1;
            }
            log_o(LOG_MAIN, "module(%u) startup successfully", i);
        }
    }

    while (1)
    {
        sleep(0xffffffff);
    }

    return 0;
}

#endif //endof if 0