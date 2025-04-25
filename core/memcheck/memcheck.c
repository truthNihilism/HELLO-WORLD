#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>
#include "log.h"
#include <pthread.h>
#include <systime.h>
#include "file.h"
#include "app_mem.h"
#include "commonapi/ModulePMClientImpl.h"


#define MEM_CHECK_INTV (30 * 1000)                 // 30S
#define APP_MEM_SIZE_GRADE_1 (unsigned int)(20 * 1024) // 20MB
#define APP_MEM_SIZE_GRADE_2 (unsigned int)(30 * 1024) // 30MB

#define APP_MEM_CHECK_ERROR_TIMER (10 * 60 * 1000)     

int memory_check_init(void)
{
    const memcheck_param_t param ={
        MEM_CHECK_INTV,
        APP_MEM_SIZE_GRADE_1,
        APP_MEM_SIZE_GRADE_2,
        0,
        0
    };

    memcheck_init(param);
    return 0;
}

int app_memcheck_proc(void)
{
    static int app_level = 0;
    static uint64_t checktime_L1 = 0,checktime_L2 = 0;
   
    app_level = appmem_check();

    if(app_level == 1){
        if(checktime_L1 == 0)checktime_L1 = time_ms64() + APP_MEM_CHECK_ERROR_TIMER;
        if(!time_left64(checktime_L1)){
            return app_level;
        }
    }
    else if(app_level == 2){
        if(checktime_L2 == 0)checktime_L2 = time_ms64() + APP_MEM_CHECK_ERROR_TIMER;
        if(!time_left64(checktime_L2)){
            checktime_L2 = time_ms64() + APP_MEM_CHECK_ERROR_TIMER;
            
            ERROR("app vmrss too big,application reboot");
            sleep(2);
            exit(EXIT_FAILURE); 
        }
    }
    else
    {
        checktime_L1 = 0;
        checktime_L2 = 0;
    }
    
    return 0;
}

extern int thr_get_pm_st(void);

static void task_APPMEMM(void)
{
   unsigned app_memory_out_levle = 0;
   memory_check_init();
   while(1){
        time_sleep(2000);
        if ((PM_M_SLEEPIND != thr_get_pm_st()))
        {
            app_memory_out_levle = app_memcheck_proc();
        }
        else if(app_memory_out_levle)
        {
            ERROR("go to sleep,app vmrss too big,application reboot");
            sleep(2);
            exit(EXIT_FAILURE); 
        }
   }
}
DECLARE_TASK(APPMEMM,TASK_TYPE_EXTERN);
