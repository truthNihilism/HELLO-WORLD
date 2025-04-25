#include <pthread.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <dirent.h>
#include "dir.h"
#include "shell.h"
#include "emmc.h"
#include "schedule_charge.h"



static pthread_mutex_t schedulechr_datmtx  = PTHREAD_MUTEX_INITIALIZER;
#define SCHEDULECHR_DAT_LOCK()          pthread_mutex_lock(&schedulechr_datmtx)
#define SCHEDULECHR_DAT_UNLOCK()        pthread_mutex_unlock(&schedulechr_datmtx)


static scheduleChr_Info  schedulechr_data;
#define SCHEDULE_CACHE_PATH     "/mnt/sdcard/schedulecache/"


/*设置预约时间*/
int set_scheduleChrtime(uint64_t times)
{
    SCHEDULECHR_DAT_LOCK();
    schedulechr_data.scheduletime = times;
    SCHEDULECHR_DAT_UNLOCK();
    return 0;
}


/*获取预约时间*/
uint64_t get_scheduleChrtime(void)
{
    uint64_t time = 0;
    SCHEDULECHR_DAT_LOCK();
    time = schedulechr_data.scheduletime;
    SCHEDULECHR_DAT_UNLOCK();
    return time;
}


/*设置预约状态*/
int set_scheduleChrSt(SCHEDULECHR_ST       st)
{
    SCHEDULECHR_DAT_LOCK();
    schedulechr_data.scheduleSt = st;
    SCHEDULECHR_DAT_UNLOCK();
    return 0;
}


/*获取预约状态*/
SCHEDULECHR_ST get_scheduleChrSt(void)
{
    SCHEDULECHR_ST sta;
    SCHEDULECHR_DAT_LOCK();
    sta  = schedulechr_data.scheduleSt;
    SCHEDULECHR_DAT_UNLOCK();
    return sta;
}

/*获取预约重复状态*/
uint8_t get_scheduleChrRpeat(void)
{
    uint8_t  repeat;
    SCHEDULECHR_DAT_LOCK();
    repeat  = schedulechr_data.scheduleRepeat;
    SCHEDULECHR_DAT_UNLOCK();
    return repeat;
}



/*更新预约信息*/
int renew_scheduleChrinfo(scheduleChr_Info *scheduleinfo)
{
    SCHEDULECHR_DAT_LOCK();
    memcpy((void*)&schedulechr_data, (void*)scheduleinfo, sizeof(scheduleChr_Info));
    SCHEDULECHR_DAT_UNLOCK();
    return 0;
}

/*获取预约信息*/
scheduleChr_Info* get_scheduleChrinfo(void)
{   
    scheduleChr_Info *schedule = NULL;
    SCHEDULECHR_DAT_LOCK();
    schedule = &schedulechr_data;
    SCHEDULECHR_DAT_UNLOCK();
    return schedule;
}

/*设置预约ACK信息*/
int set_scheduleChrAck(rmtctl_command_ack *scheduack)    
{
    SCHEDULECHR_DAT_LOCK();
    memcpy((void*)&schedulechr_data.schedule_ack, (void*)scheduack, sizeof(rmtctl_command_ack));
    SCHEDULECHR_DAT_UNLOCK();
    return 0;
}


/****************************************************************
 * function:     schedule_write
 * description:  write data to file
 * input:        fd,file descriptor
 *               buf,
 *               len,write data len
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int schedule_write(int fd, const uint8_t *buf, int len)
{
    int wlen = 0;
    int ret;

    while (wlen < len)
    {
        /*  if EMMC is mount OK�� TBD */

        ret = write(fd, buf + wlen, len - wlen);
        if (ret < 0)
        {
            ERROR("Fail to write:%08x",ret);
            return -1;
        }

        if (ret == 0)
        {
            break;
        }

        wlen += ret;
    }
    return wlen;
}

/****************************************************************
 * function:     schedule_read
 * description:  data  read
 * input:        fd,file descriptor
 *               len,read data len
 * output:       buf
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int schedule_read(int fd, uint8_t *buf, int len)
{
    int rlen = 0;
    int ret;

    while (rlen < len)
    {
        ret = read(fd, buf + rlen, len - rlen);
        if (ret < 0)
        {
            ERROR("Fail to read:%d",ret);
            return -1;
        }

        if (0 == ret)
        {
            break;
        }

        rlen += ret;
    }

    return rlen;
}



/****************************************************************
 * function:     write_scheduleChr_to_emmc
 * description:  write excaninfo to file
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int write_scheduleChr_to_emmc(const u8* buf, u16 len)
{
    int fd;
    struct stat exstat;

    /* check if EMMC is mount OK*/
    if(emmc_st()!= EMMC_ST_OK)
    {
        ERROR("emmc is not ok");
        return -1;
    }

    /* create dir */
    if (stat(SCHEDULE_CACHE_PATH, &exstat) < 0 &&
        mkdir(SCHEDULE_CACHE_PATH, 1))
    {
        ERROR("Fail to create dir");
        return -1;
    }

    /* open file */
    if((fd = open(SCHEDULE_CACHE_PATH"scheduleChrinfo", O_WRONLY | O_CREAT)) <0){
        ERROR("Fail to open scheduleinfo");
        return -1;
    }

    /* write data */
    if (schedule_write(fd, buf, len) != len){
        ERROR("Fail to write scheduleChrinfo");
        close(fd);
        return -1;
    }
    close(fd);
    return 0;
}

/****************************************************************
 * function:     read_scheduleChr_from_emmc
 * description:  read scheduleinfo to file
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int read_scheduleChr_from_emmc(u8* buf, u16 len)
{
    int fd;
    struct stat exstat;

    int ret = 0;
    
    /* check if EMMC is mount OK*/
    if(emmc_st()!= EMMC_ST_OK)
    {
        ERROR("emmc is not ok");
        return -1;
    }

    /* create dir */
    if (stat(SCHEDULE_CACHE_PATH, &exstat) < 0 &&
        mkdir(SCHEDULE_CACHE_PATH, 1))
    {
        ERROR("Fail to create dir");
        return -1;
    }

    /* open file */
    if((fd = open(SCHEDULE_CACHE_PATH"scheduleChrinfo", O_RDONLY)) < 0){
        ERROR("Fail to open scheduleChrinfo");
        return -1;
    }
   
    /* read data */
    ret = schedule_read(fd, buf, len);
    close(fd);
    return ret;
}



int rmtctl_init_schedulechrinfo(Rmtctl_Comm_Cmd           *rmtctl_param)
{
    int len = 0;

    pthread_mutex_init(&schedulechr_datmtx, NULL);

    SCHEDULECHR_DAT_LOCK();
    len = sizeof(scheduleChr_Info);
    memset((void*)&schedulechr_data, 0x0, len);
    if(read_scheduleChr_from_emmc((u8*)&schedulechr_data, len) > 0)
    {
        INIT_INFO("open schedulechr successed");
    }
    else 
    {
        INIT_WARN("open schedulechr failed");
	    SCHEDULECHR_DAT_UNLOCK();
        return 0;
    }
    SCHEDULECHR_DAT_UNLOCK();

    if(get_scheduleChrSt()!= NO_CHRSCHEDULE)
    {
         if( get_scheduleChrtime()  > get_timestamp_ms())
         {
              rmtctl_param->state = RMTCTL_SCHEDULE_PROGRESS; //存在缓存指令
              if(rmtctl_param->rmtctl_ack)
              {
                 memcpy((void*)rmtctl_param->rmtctl_ack,(void*)&schedulechr_data.schedule_ack,sizeof(rmtctl_command_ack));
              }
         }
         else   /*预约命令已过期*/
         { 
              rmtctl_scheduleChr_clear(); 
         }
    } 
    return 0;
}



int save_schedulechr_to_emmc(void)
{
    scheduleChr_Info *schedule_cache = get_scheduleChrinfo();
    if(write_scheduleChr_to_emmc((uint8_t*)schedule_cache, sizeof(scheduleChr_Info)))
    {
        ERROR("write_schedulechr_to_emmc error");
        memset((void*)schedule_cache,0x0, sizeof(scheduleChr_Info));
        return -1;
    }
    else
    {
        INFOR("write_schedulechr_to_emmc ok");
    }

    return 0;
}


/*预约充电取消*/
int rmtctl_scheduleChr_cancel(void)
{
    scheduleChr_Info   scheduleChr_cancel;
    memset((void*)&scheduleChr_cancel, 0x0,sizeof(scheduleChr_cancel));
    renew_scheduleChrinfo(&scheduleChr_cancel);
    save_schedulechr_to_emmc();
    return 0;
}



/*预约消息清除*/
int rmtctl_scheduleChr_clear(void)
{
    scheduleChr_Info   scheduleChr_dat;    
    memset((void*)&scheduleChr_dat, 0x0,sizeof(scheduleChr_dat));
    scheduleChr_dat.scheduleRepeat = schedulechr_data.scheduleRepeat;//保留重复预约标识
    renew_scheduleChrinfo(&scheduleChr_dat);
    save_schedulechr_to_emmc();
    return 0;
}

/*预约充电参数*/
int rmtctl_cmd_scheduchrparam(VehicleParam_CommandParam *commandparam, rmtctl_cmd_param *param)
{
    if(!commandparam || (!commandparam->has_commandTrigger))
    {
        INFOR("no commandTrigger");
        return 0;
    }

    VehicleParam_CommandTrigger *commandtrigger = &commandparam->commandTrigger;

    if(commandtrigger->has_scheduledTime)
    {
        param->commonparam.schedutime = commandtrigger->scheduledTime;
    }

    if(commandtrigger->has_duration)
    {
        param->commonparam.duration = commandtrigger->duration;
    }

    if(commandtrigger->has_recurrentOperation)
    {
        param->commonparam.repeat = commandtrigger->recurrentOperation;
    }

    param->paramLen = sizeof(param);
    INFOR("scheduledTime :%lld , duration :%d, recurrentOperation :%d",commandtrigger->scheduledTime,commandtrigger->duration,commandtrigger->recurrentOperation);
    return 0;
}



int rmtctl_command_scheduleChr_send(Rmtctl_Comm_Cmd *rmtctl_cmd , scheduleChr_Info *schedulechr_param)
{
    int i = 0;
    uint64_t cache_schedutime = 0;            // 预约时间

    rmtctl_cmd_param  command_param = {0};
    rmtctl_command_Func_Id commandid = 0;
    rmtctl_cmd_param  *param = NULL; 
  
    commandid = RMT_FUNC_ID_CHARGEON | 0x80;                  //最高bit置1    区分预约命令       
    param = &schedulechr_param->schedule_param;
    memcpy(&command_param, param,sizeof(rmtctl_cmd_param));   //取出参数
    cache_schedutime = schedulechr_param->scheduletime;       //预约时间赋值   
    if(command_param.paramLen && cache_schedutime)
    {
        INFOR("commandid : %02x,scheduledtime = %lld",commandid, cache_schedutime);          //时间需处理
        command_param.commonparam.schedutime = ((cache_schedutime/1000)-UnixSec_2000_RMT);
    }

    INFOR("commandid[%d] = %02x, schedutime = %lld", i,commandid&0x7F, command_param.commonparam.schedutime);
    if(rmtctl_command_send_handle(commandid, command_param, rmtctl_cmd->rmtctl_ack))
    {
       ERROR("rmtctl_command_send_handle ERROR ,commandid = %02x", commandid);
       return -1;
    }

    return 0;
}




static int 
shcmd_schedulechr_dump(unsigned argc, const char **argv)
{
	scheduleChr_Info *scheduledump = get_scheduleChrinfo();
    rmtctl_command_ack  *scheducmd_ack =  &scheduledump->schedule_ack;

	if(!scheduledump->scheduleSt)
	{
	   sh_print( "无预约充电命令");
	   return 0;
	}

    char time_str[20] = {0};
    struct tm *local_time;
    time_t scheduletime = get_scheduleChrtime()/1000 + 28800;
    local_time = gmtime(&scheduletime);
    strftime(time_str, sizeof(time_str),"%Y-%m-%d %H:%M:%S", local_time);

	sh_print("预约充电状态   : %s\r\n",(scheduledump->scheduleSt == 1) ? "预约中" : (scheduledump->scheduleSt == 0) ? "无预约状态" : (scheduledump->scheduleSt == 2) ? "充电预约执行中" : "预约执行中");
	sh_print("预约充电时间   : %s  %lld ms\r\n",time_str, get_scheduleChrtime());
    sh_print("重复预约充电   : %d\r\n",get_scheduleChrRpeat());
    sh_print("TSP-sequid     : %s\r\n",scheducmd_ack->sequenceId);
    sh_print("TSP-topic      : %s\r\n",scheducmd_ack->param.pubtopic);

    sh_leave(0);
}
DECLARE_SHCMD(schedulechr_dump,
        "excancfg",
        "Usage:schedule info\n"
        "<rmtctl schedule info\n");


static int 
shcmd_scheduleChr_cancel(unsigned argc, const char **argv)
{
    uint8_t ret = 0;
    
    rmtctl_scheduleChr_cancel();

    ret = shell_scheduleChr_cancel();
    
	sh_print("取消预约充电:%d\r\n",ret);
    sh_leave(0);
}

DECLARE_SHCMD(scheduleChr_cancel,
        "schedule_cl",
        "Usage:schedule clean\n"
        "<rmtctl schedule cancel\n");


