#include "com_app_def.h"
#include "tcom_api.h"
#include "pm_api.h"
#include "timer.h"
#include <stdlib.h>



extern void pm_ring_wakeup(void);

#define MEM_INFO_FILE "/proc/meminfo"
#define TBOX_APP_RESET_TIMER      (3 * 24 * 60 * 60 * 1000)                 // 3 �춨ʱ����
#define MEM_CHECK_INTV (20 * 1000)                 // 20S

//#define SYS_MEM_FREE_LIMIT      (unsigned int)(10 * 1024) // 10MB
//#define SYS_MEM_AVAILABLE_LIMIT (unsigned int)(45 * 1024) // 45MB

#define APP_MEM_SIZE_GRADE_1 (unsigned int)(38 * 1024) // 38MB
#define APP_MEM_SIZE_GRADE_2 (unsigned int)(46* 1024) // 46MB

#define APP_VMDATA_SIZE_GRADE_1 (unsigned int)(550 * 1024) // 400MB
#define APP_VMDATA_SIZE_GRADE_2 (unsigned int)(660 * 1024) // 660MB

static unsigned char msgbuf[TCOM_MAX_MSG_LEN];
static unsigned long long mem_check_time = 0;

static int reset_flag = 0;
static int pkill_flag = 0;
static int tbox_app_timer_reset_flag = 0;
unsigned tbox_app_reset_time = TBOX_APP_RESET_TIMER;

typedef struct
{
    unsigned int MemFree;
    unsigned int MemAvailable;
}sys_info_t;

typedef struct
{
    uint32_t malloc_size_Mb;
    uint8_t vmrss_tset_flag;
}appmemm_test_t;

static appmemm_test_t appmemm_test;

static sys_info_t sys_mem_info;

/**
 * @brief Get the system meminfo
 *
 * @param sys_mem
 * @return int :0,success other,error
 */
static int get_sys_meminfo(sys_info_t *sys_mem)
{
    FILE *fp = NULL;
    char str_line[128];
    int ret = 0;
    unsigned int find_flag = 0;

    if(NULL == sys_mem)
    {
        log_e(LOG_MEMM,"Para error!");
        return -1;
    }

    if ((fp = fopen(MEM_INFO_FILE, "r")) == NULL)
    {
        log_e(LOG_MEMM, "Fail to open file '%s' : %s", MEM_INFO_FILE, strerror(errno));
        return -2;
    }

    while (NULL != fgets(str_line, sizeof(str_line), fp))
    {
        if (strstr(str_line,"MemFree:") != NULL)
        {
            if (sscanf(str_line, "%*s %d", (int*)&sys_mem->MemFree) != 1)
            {
                log_e(LOG_MEMM, "Fail to get MemFree:%s", str_line);
                ret = -3;
                break;
            }
            else
            {
                find_flag |= (1<<0);
            }
        }
        else if (strstr(str_line,"MemAvailable:") != NULL)
        {
            if (sscanf(str_line, "%*s %d", (int*)&sys_mem->MemAvailable) != 1)
            {
                log_e(LOG_MEMM, "Fail to get MemAvailable:%s", str_line);
                ret = -4;
                break;
            }
            else
            {
                find_flag |= (1<<1);
            }
        }
    }

    if(!find_flag)
    {
        ret = -5;//not find
    }

    fclose(fp);
    return ret;
}

/**
 * @brief Get the process mem size object
 *
 * @param pid
 * @return unsigned int : <0,error others:used mem size
 */
static unsigned int get_process_mem_size(pid_t pid,unsigned int *vmrss,unsigned int *vmdata)
{
    FILE *fp = NULL;
    char tmp_file_name[64];
    char str_line[128];
    unsigned int ret = 0;

    if (0 == pid)
    {
        log_e(LOG_MEMM, "Para error");
        return -1;
    }

    memset(tmp_file_name, 0, sizeof(tmp_file_name));
    sprintf(tmp_file_name, "/proc/%d/status", pid);

    if ((fp = fopen(tmp_file_name, "r")) == NULL)
    {
        log_e(LOG_MEMM, "Fail to open file '%s' : %s", tmp_file_name, strerror(errno));
        return -2;
    }

    while (NULL != fgets(str_line, sizeof(str_line), fp))
    {
        if (strstr(str_line, "VmRSS:") != NULL)
        {
            if (sscanf(str_line, "%*s %d", (int*)vmrss) != 1)
            {
                log_e(LOG_MEMM, "Fail to get vmrss:%s", str_line);
                ret = -3;
            }
        }

        if (strstr(str_line, "VmData:") != NULL)
        {
            if (sscanf(str_line, "%*s %d", (int*)vmdata) != 1)
            {
                log_e(LOG_MEMM, "Fail to get VmData:%s", str_line);
                ret = -3;
            }

            break;
        }
    }

    fclose(fp);

    return ret;
}

static int tbox_app_pkill_timer(void)
{
    static unsigned long long sys_runtime = 0;
    if(sys_runtime == 0)
    {
        sys_runtime = tm_get_time();
    }
    else if (((tm_get_time() - sys_runtime > tbox_app_reset_time)) && !tbox_app_timer_reset_flag)
    {
        log_o(LOG_MEMM, "system time run %u",sys_runtime);
        tbox_app_timer_reset_flag = 1; //���ñ�ǣ��ȴ�����ʱӦ������
    }
    log_i(LOG_MEMM, "tm_get_time:%llu sys_runtime:%llu tm_get_time - sys_runtime:%llu",tm_get_time(),sys_runtime,tm_get_time() - sys_runtime);
    return 0;
}
static int mem_check(void)
{
    pid_t pid;
//    unsigned int mem_size;
    unsigned int vmrss, vmdata;

    if ((0 == mem_check_time) || (tm_get_time() - mem_check_time > MEM_CHECK_INTV))
    {
        /* Get system memory info */
        if(get_sys_meminfo(&sys_mem_info))
        {
            log_e(LOG_MEMM, "Fail to get system mem info");
            return -1;
        }

        log_i(LOG_MEMM,"******* System MemFree:%u, MemAvailable:%u *********",sys_mem_info.MemFree,sys_mem_info.MemAvailable);
        /* Get tbox_app memory used */
        pid = getpid();
        if (get_process_mem_size(pid,&vmrss,&vmdata) < 0)
        {
            log_e(LOG_MEMM, "Fail to get mem size");
            return -2;
        }

        /* Do the processing according to the memory usage */
        if ((vmrss < APP_MEM_SIZE_GRADE_1) &&  (vmdata < APP_VMDATA_SIZE_GRADE_1))
        {
            log_i(LOG_MEMM, "*************NORMAL:tbox_app.bin mem :vmrss(%u),vmdata(%u)***************", vmrss,vmdata);
            reset_flag = 0;
        }
        else if((vmrss >= APP_MEM_SIZE_GRADE_2) ||  (vmdata >= APP_VMDATA_SIZE_GRADE_2))
        {
            log_e(LOG_MEMM, "*************BIG ERROR:tbox_app.bin mem is larger than [vmrss %u : %u] , [vmdata %u : %u]***************", \
                            APP_MEM_SIZE_GRADE_2, vmrss, APP_VMDATA_SIZE_GRADE_2, vmdata);
            exit(EXIT_FAILURE); //直接退�?
        }
        else
        {
            log_e(LOG_MEMM, "*************ERROR:tbox_app.bin mem is larger than [vmrss %u : %u] , [vmdata %u : %u]***************", \
                            APP_MEM_SIZE_GRADE_1, vmrss, APP_VMDATA_SIZE_GRADE_1, vmdata);
            reset_flag = 1; //设置标记，等待休眠时应用重启
        }


        mem_check_time = tm_get_time();
    }
    return 0;
}

static void *memm_main(void)
{
    int tcomfd;
    fd_set fds;
    TCOM_MSG_HEADER msgheader;
    int ret;
    struct timeval tv;
    static unsigned int sleepreq = 0;
    log_o(LOG_MEMM, "MEMM thread running");

    prctl(PR_SET_NAME, "MEMM");

    if ((tcomfd = tcom_get_read_fd(MPU_MID_MEMM)) < 0)
    {
        log_e(LOG_MEMM, "Get module pipe failed, thread exit");
        return NULL;
    }

    while (1)
    {
        FD_ZERO(&fds);
        FD_SET(tcomfd, &fds);
        tv.tv_sec = 200 / 1000;
        tv.tv_usec = (200 % 1000) * 1000;

        if((sleepreq) && (reset_flag || tbox_app_timer_reset_flag))
        {
            if(sleepreq >= 5)
            {
                log_e(LOG_MEMM,"********** EXIT_FAILURE TBOX_APP ************");
                usleep(1000*1000);//1S
                exit(EXIT_FAILURE); //直接退�?
            }

            sleepreq++;
            usleep(5000*1000);//5S
        }

        tbox_app_pkill_timer();
        ret = select(tcomfd + 1, &fds, NULL, NULL, &tv);
        if (ret > 0)
        {
            if(FD_ISSET(tcomfd, &fds))
            {
                if (0 == tcom_recv_msg(MPU_MID_MEMM, &msgheader, msgbuf))
                {
                    switch (msgheader.msgid)
                    {
                    case PM_MSG_EMERGENCY:
                        log_i(LOG_MEMM, "recv PM_MSG_EMERGENCY msg");
                    case PM_MSG_SLEEP:
                        sleepreq = 1;
                        log_o(LOG_MEMM, "recv PM_MSG_SLEEP msg");
                        if (( (tbox_app_timer_reset_flag) || (reset_flag) ) && !pkill_flag)
                        {
                            /* 1、拉RING线，把MCU拉起来，让TBOX进入正常工作状�?*/
                            log_o(LOG_MEMM, "pm_wakeup_high");
                            pm_ring_wakeup();
                            log_e(LOG_MEMM,"********** memm hold ring line ************");

                            /* 2、等待一段时间，等TBOX进入正常工作状�?*/
                            usleep(2000*1000);//2S
                            log_e(LOG_MEMM,"********** memm usleep end ************");
                            /* 3、发送kill消息，让PM捕获后进行重�?*/
                            system("pkill tbox_app.bin");

                            log_e(LOG_MEMM,"********** memm pkill tbox_app.bin end ************");
                            pkill_flag = 1; //pkill 动作只执行一�?
                        }

                        break;

                    case PM_MSG_RUNNING:
                        sleepreq = 0;
                        log_o(LOG_MEMM, "recv PM_MSG_RUNNING msg");
                        break;
                    case PM_MSG_RING_WAKEUP:
                    //    log_o(LOG_MEMM, "recv PM_MSG_RING_WAKEUP msg");
                    //    break;
                    case PM_MSG_RTC_WAKEUP:
                        sleepreq = 0;
                        log_o(LOG_MEMM, "recv PM_MSG_RTC_WAKEUP msg");
                        break;

                    case MPU_MID_MID_PWDG:
                        pwdg_feed(MPU_MID_MEMM);
                        break;
                    default:
                        break;
                    }
                }
            }
        }
        else if (0 == ret) /* timeout */
        {
            continue; /* continue to monitor the incomging data */
        }
        else
        {
            log_e(LOG_MEMM, "Failed to select, err=%s ", strerror(errno));
            if (EINTR == errno) /* interrupted by signal */
            {
                continue;
            }
            break; /* thread exit abnormally */
        }

        mem_check();
    }
    return NULL;
}

int memm_run(void)
{
    int ret = 0;
    pthread_t tid;
    pthread_attr_t ta;

    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);

    ret = pthread_create(&tid, &ta, (void *)memm_main, NULL);

    if (ret != 0)
    {
        log_e(LOG_MEMM, "pthread_create failed, error: %s", strerror(errno));
        return ret;
    }
    return 0;
}


static int memm_allow_sleep_handler(PM_EVT_ID id)
{
    return !reset_flag;//如果有重启标记，不允许休眠，等待重启
}



static void Memory_Leak_test()
{
    unsigned int i = 0;
    int *ptr = NULL;

    if(appmemm_test.malloc_size_Mb)
    {

        log_e(LOG_MEMM, "appmemm_test.malloc_size = Mb: %u", appmemm_test.malloc_size_Mb);

        for(i = 0; i <= appmemm_test.malloc_size_Mb; i++)
        {
            ptr =(int *)malloc(1024*1024);
            if(ptr != NULL)
            {
                //memcpy(p,src,strlen(src)+1);
                if(appmemm_test.vmrss_tset_flag)
				    memset(ptr, 0x55, 1024*1024);
            }
			else
			{
               log_e(LOG_MEMM, "malloc error");
               appmemm_test.malloc_size_Mb = 0;
			   return ;
			}
        }
       // system("pkill tbox_app.bin");
    }

    appmemm_test.malloc_size_Mb = 0;
    appmemm_test.vmrss_tset_flag = 0;
}


//BUG测试，内存泄�
static int Memory_Leak_shell(int argc, const const char **argv)
{
    if (argc != 2)
    {
        shellprintf("appmemtest <1-1000 Mb> <0:vmdata ; 1:vmrss>");
        return 0;
    }

    if (sscanf(argv[0], "%u", &appmemm_test.malloc_size_Mb) != 1)
    {
        shellprintf("Invalid argument '%s'", argv[0]);
    }

    if (sscanf(argv[1], "%hhu", &appmemm_test.vmrss_tset_flag) != 1)
    {
        shellprintf("Invalid argument '%s'", argv[1]);
    }

    Memory_Leak_test();

    return 0;
}

static int mpuResetShell(int argc, const const char **argv)
{
    unsigned curtime =0 ;
    if (argc != 1 )
    {
        shellprintf("   \r\n");
        return -1;
    }
    sscanf(argv[0],"%u",&curtime);
    tbox_app_reset_time = curtime;
    return 0;
}
int memm_init(INIT_PHASE phase)
{
    int ret = 0;
    switch (phase)
    {
    case INIT_PHASE_INSIDE:
        break;

    case INIT_PHASE_RESTORE:
        break;

    case INIT_PHASE_OUTSIDE:
        ret |= pm_reg_handler(MPU_MID_MEMM, memm_allow_sleep_handler);
	    ret |= shell_cmd_register("memory", Memory_Leak_shell, "memory set ");
        ret |= shell_cmd_register("reboottimer", mpuResetShell, "set mpu reboot time,test!");
        break;
    }
    return ret;
}
