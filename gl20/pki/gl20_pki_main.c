#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <pthread.h>
#include <inttypes.h>
#include <time.h>
#include "shell.h"
#include "error.h"
#include "log.h"
#include "sock.h"
#include "shell.h"
#include "systime.h"
#include "rtc.h"
#include "gl20_configpar.h"
#include "gl20_pki.h"


/****************************************************************
 * function:     pki_jitiot_p10_check
 * description:  jitiot check 
 * input:        none
 *               
 *              
 * output:       0;
 * return:       0 ok
                 other :not ok
 ****************************************************************/
static int pki_jitiot_p10_check(void)
{
	int ret = -1;
	JITIOT_STAT jitiot_status;

	/*no-pki链路*/
	if(0 == gl20_get_linktype())
	{
		return -1;
	}
	
	jitiot_status = gl20_get_p10_stat();

	switch (jitiot_status)
	{
		case JITIOT_NOINIT:
			init_jitiot_path();
				INFOR("jitiot_status :%d",jitiot_status);
			break;
		
		case JITIOT_INITSTART:
			init_p10_handle();
				INFOR("jitiot_status :%d",jitiot_status);
			break;

		case JITIOT_INITING:
				INFOR("jitiot_status :%d",jitiot_status);
			break;
		
		case JITIOT_INITOK:
			ret = pki_check_cert_update();
			break;
		
		default:
			break;
	}

    return ret;
}

static uint8_t pki_check_certfile_kl15(void)
{
	unsigned char kl15;
    static unsigned char kl15_status = 0;
	unsigned char certfile_chk = 0;
	unsigned char vin_change;
	unsigned char cert_change;
	unsigned char kl15_on = 0;

	kl15 = get_kl15_st();
    if(kl15 != kl15_status)
    {
        kl15_status = kl15;
        if(kl15_status)
        {   
			INFOR("kl15 on once");
			kl15_on = 1;
        }
    }

	vin_change = pki_get_vin_change();
	cert_change = pki_get_cert_change();
	certfile_chk = kl15_on|vin_change|cert_change;

	if(certfile_chk && kl15)
	{
		pki_certfile_valid_proc();
	}

	if(0 == kl15)
	{
		return -1;
	}

	return 0;
}

/*检查证书状态*/
int  gl20_pkicert_check_proc(void)
{
	int ret;
	ret =  pki_jitiot_p10_check()
		|| pki_check_vin_exists()
		|| pki_check_certfile_kl15(); 

	return ret;
}


