#include <pthread.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <dirent.h>
#include "dir.h"
#include "shell.h"
#include "emmc.h"
#include "schedule_data.h"



static pthread_mutex_t schedule_datmtx  = PTHREAD_MUTEX_INITIALIZER;
#define SCHEDULE_DAT_LOCK()          pthread_mutex_lock(&schedule_datmtx)
#define SCHEDULE_DAT_UNLOCK()        pthread_mutex_unlock(&schedule_datmtx)


static scheduleCar_Info  schedulecar_data;
#define SCHEDULE_CACHE_PATH     "/mnt/sdcard/schedulecache/"


static const schedule_convert_Info  ScheduleConvert[] =
{
    {VehicleParam_ServiceId_SEAT_HEAT, RMT_FUNC_ID_SEATHEATON,  "SEAT_HEAT"},
    {VehicleParam_ServiceId_AIR_CONDITION,  RMT_FUNC_ID_AIRON,  "AIR_CONDITION"},
    {VehicleParam_ServiceId_WINDOW_DEFROST,  RMT_FUNC_ID_DEFOSTON,"WINDOW_DEFROST"},  
    {VehicleParam_ServiceId_SEAT_VENT, RMT_FUNC_ID_SEATVENTON,  "SEAT_VENT"}, 
};

static int schedule_convert_max = sizeof(ScheduleConvert)/sizeof(schedule_convert_Info);


/*设置预约时间*/
int set_scheduletime(uint64_t times)
{
    SCHEDULE_DAT_LOCK();
    schedulecar_data.scheduletime = times;
    SCHEDULE_DAT_UNLOCK();
    return 0;
}


/*获取预约时间*/
uint64_t get_scheduletime(void)
{
    uint64_t time = 0;
    SCHEDULE_DAT_LOCK();
    time = schedulecar_data.scheduletime;
    SCHEDULE_DAT_UNLOCK();
    return time;
}


/*设置预约状态*/
int set_scheduleSt(SCHEDULECAR_ST      st)
{
    SCHEDULE_DAT_LOCK();
    schedulecar_data.scheduleSt = st;
    SCHEDULE_DAT_UNLOCK();
    return 0;
}



/*获取预约状态*/
SCHEDULECAR_ST get_scheduleSt(void)
{
    SCHEDULECAR_ST sta;
    SCHEDULE_DAT_LOCK();
    sta  = schedulecar_data.scheduleSt;
    SCHEDULE_DAT_UNLOCK();
    return sta;
}


/*更新预约信息*/
int renew_scheduleinfo(scheduleCar_Info *scheduleinfo)
{
    SCHEDULE_DAT_LOCK();
    memcpy((void*)&schedulecar_data, (void*)scheduleinfo, sizeof(scheduleCar_Info));
    SCHEDULE_DAT_UNLOCK();
    return 0;
}

/*获取预约信息*/
scheduleCar_Info* get_scheduleinfo(void)
{   
    scheduleCar_Info *schedule = NULL;
    SCHEDULE_DAT_LOCK();
    schedule = &schedulecar_data;
    SCHEDULE_DAT_UNLOCK();
    return schedule;
}

/*设置预约ACK信息*/
int set_scheduleAck(rmtctl_command_ack *scheduack)    
{
    SCHEDULE_DAT_LOCK();
    memcpy((void*)&schedulecar_data.schedule_ack, (void*)scheduack, sizeof(rmtctl_command_ack));
    SCHEDULE_DAT_UNLOCK();
    return 0;
}

int set_schedule_executiontime(uint64_t times)
{
	SCHEDULE_DAT_LOCK();
    schedulecar_data.scheduexecutime = times;
    SCHEDULE_DAT_UNLOCK();
    return 0;
}
uint64_t get_schedule_executiontime(void)
{
    uint64_t time = 0;
	SCHEDULE_DAT_LOCK();
    time = schedulecar_data.scheduexecutime;
    SCHEDULE_DAT_UNLOCK();
    return time;
}
int set_schedule_stop(uint8_t setval)
{
	SCHEDULE_DAT_LOCK();
    schedulecar_data.schedule_stop = setval;
    SCHEDULE_DAT_UNLOCK();
    return 0;
}
uint8_t get_schedule_stop(void)
{
    uint8_t st = 0;
	SCHEDULE_DAT_LOCK();
    st = schedulecar_data.schedule_stop;
    SCHEDULE_DAT_UNLOCK();
    return st;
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
 * function:     write_scheduleCarinfo_to_emmc
 * description:  write excaninfo to file
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int write_scheduleCarinfo_to_emmc(const u8* buf, u16 len)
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
    if((fd = open(SCHEDULE_CACHE_PATH"scheduleCarinfo", O_WRONLY | O_CREAT)) <0){
        ERROR("Fail to open scheduleinfo");
        return -1;
    }

    /* write data */
    if (schedule_write(fd, buf, len) != len){
        ERROR("Fail to write scheduleCarinfo");
        close(fd);
        return -1;
    }
    close(fd);
    return 0;
}

/****************************************************************
 * function:     read_scheduleCarinfo_from_emmc
 * description:  read scheduleinfo to file
 * output:       none
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int read_scheduleCarinfo_from_emmc(u8* buf, u16 len)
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
    if((fd = open(SCHEDULE_CACHE_PATH"scheduleCarinfo", O_RDONLY)) < 0){
        ERROR("Fail to open scheduleinfo");
        return -1;
    }
   
    /* read data */
    ret = schedule_read(fd, buf, len);
    close(fd);
    return ret;
}



int rmtctl_init_schedulecarinfo(Rmtctl_Comm_Cmd           *rmtctl_param)
{
    int len = 0;

    pthread_mutex_init(&schedule_datmtx, NULL);

    SCHEDULE_DAT_LOCK();
    len = sizeof(scheduleCar_Info);
    memset((void*)&schedulecar_data, 0x0, len);
    if(read_scheduleCarinfo_from_emmc((u8*)&schedulecar_data, len) > 0)
    {
        INIT_INFO("open scheduleinfo successed");
    }
    else 
    {
        INIT_WARN("open scheduleinfo failed");
	    SCHEDULE_DAT_UNLOCK();
        return 0;
    }
    SCHEDULE_DAT_UNLOCK();

    if(get_scheduleSt()!= NO_SCHEDULE)
    {
         if( get_scheduletime()  > get_timestamp_ms())
         {
              rmtctl_param->state = RMTCTL_SCHEDULE_PROGRESS; //存在缓存指令
              if(rmtctl_param->rmtctl_ack)
              {
                 memcpy((void*)rmtctl_param->rmtctl_ack,(void*)&schedulecar_data.schedule_ack,sizeof(rmtctl_command_ack));
              }
         }
         else 
         { 
              rmtctl_scheduleCar_clear(); 
         }
    } 
    return 0;
}



int save_scheduleinfo_to_emmc(void)
{
    scheduleCar_Info *schedule_cache = get_scheduleinfo();
    if(write_scheduleCarinfo_to_emmc((uint8_t*)schedule_cache, sizeof(scheduleCar_Info)))
    {
        ERROR("write_scheduleinfo_to_emmc error");
        memset((void*)schedule_cache,0x0, sizeof(scheduleCar_Info));
        return -1;
    }
    else
    {
        INFOR("write_scheduleinfo_to_emmc ok");
    }

    return 0;
}


/*预约消息清除*/
int rmtctl_scheduleCar_clear(void)
{
    scheduleCar_Info   schedule_cancel;
    memset((void*)&schedule_cancel, 0x0,sizeof(schedule_cancel));
    renew_scheduleinfo(&schedule_cancel);
    save_scheduleinfo_to_emmc();
    return 0;
}

int rmtctl_scheduleCar_saveresult(void)
{
    save_scheduleinfo_to_emmc();
    return 0;
}
int rmtctl_cmd_ScheduleCar_commandparam(VehicleParam_ScheduleCarControl *vehicle_schedulecarcontrol, scheduleCar_Info *schedulecar)
{
    int i = 0,j = 0;
    unsigned paramlen = 0;
    uint8_t carcontrol_count = 0;
    uint8_t schedulecarparam_count = 0; 
    uint8_t *schedule_tspservid = schedulecar->tspservid;
    uint8_t *schedule_commandid = schedulecar->commandid;
    
    rmtctl_cmd_param *schedule_param = schedulecar->schedule_param;

    schedulecarparam_count = vehicle_schedulecarcontrol->scheduleCarParam_count;
    
    if(schedulecarparam_count > SCHEDULECAR_COUNT_MAX)
    {
        ERROR("scheduleCarParam_count is over %d",carcontrol_count);
        return -1;
    }

    INFOR("scheduleCarParam_count = %d", vehicle_schedulecarcontrol->scheduleCarParam_count);
    
    for(i = 0; i < schedulecarparam_count; i++)
    {
       VehicleParam_ScheduleCarParam *schedulecarparam =  &vehicle_schedulecarcontrol->scheduleCarParam[i];

        ERROR(" parameter_count is %d",schedulecarparam->parameter_count);
       if(!schedulecarparam)
       {
           ERROR("ScheduleCarParam is NULL");
           return -1;
       }

       if(schedulecarparam->has_sequenceIndex)
       {
           INFOR("sequenceIndex: %d", schedulecarparam->sequenceIndex);
       }

       INFOR("serviceId: %d,parameter_count = %d", schedulecarparam->serviceId,schedulecarparam->parameter_count);
 
       for(j = 0 ;j < schedule_convert_max; j++ )
       {
           if(ScheduleConvert[j].tspservid == schedulecarparam->serviceId)
           {
                 schedule_tspservid[i] =  ScheduleConvert[j].tspservid;
                 schedule_commandid[i] =  ScheduleConvert[j].commandid;
                 break;
           }
       }

       if(j >= schedule_convert_max)
       {
           ERROR("UNKOWN SERVICEID: %d", schedulecarparam->serviceId);
           return -1;
       }
       
       if((schedulecarparam->parameter_count))
       {
            paramlen = rmtctl_commandparam_analysis(schedulecarparam->parameter_count,schedulecarparam->parameter,&schedule_param[i]);
            if(!paramlen)
            {
                ERROR("paramlen is 0");
                return -1;
            }
       }

		if(!schedule_param[i].commonparam.duration)
		{
			schedule_param[i].commonparam.duration = SCHEDULECAR_DURATION_TIMES_S;
			schedule_param[i].paramLen += 2;
			INFOR("[%d]  duration: %d, paramlen: %d",i,schedule_param[i].commonparam.duration,schedule_param[i].paramLen);
       }
       carcontrol_count ++;
    }
    schedulecar->schedule_count = carcontrol_count;
    return 0;
}
int rmtctl_command_scheduleCar_send(Rmtctl_Comm_Cmd *rmtctl_cmd , scheduleCar_Info *schedulecar_param)
{
    int i = 0;
    uint64_t cache_schedutime = 0;            // 预约时间

    if(!schedulecar_param->schedule_count)
    {
        return -1;
    }

    rmtctl_cmd_param  command_param = {0};
    rmtctl_command_Func_Id commandid = 0;
    rmtctl_cmd_param  *param = NULL; 
    
    for(i = 0; i < schedulecar_param->schedule_count; i++)
    {    
         commandid = schedulecar_param->commandid[i] | 0x80;       //最高bit置1    区分预约命令       
         param = &schedulecar_param->schedule_param[i];
         memcpy(&command_param, param,sizeof(rmtctl_cmd_param));   //取出参数
         cache_schedutime = schedulecar_param->scheduletime;       //预约时间赋值   
         if(command_param.paramLen && cache_schedutime )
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
    }
    
    return 0;
}



int Vehicle_scheduleCarInfo_data_set(VehicleParam_ScheduleCarInfo *des)
{  
    VehicleParam_ScheduleCarInfo *pobj = des;
    scheduleCar_Info *scheduledat =  get_scheduleinfo();
    int i = 0, j = 0;

    if(pobj && scheduledat)
    {
        memset((void*)pobj, 0x0,sizeof(VehicleParam_ScheduleCarInfo));
        pobj->function = NULL;
        if(scheduledat->scheduleSt == NO_SCHEDULE)
        {
           scheduledat->schedule_count = 0;
           scheduledat->scheduletime = 0;
        }
        pobj->has_scheduleStatus = 1;
        pobj->scheduleStatus = scheduledat->scheduleSt;
        pobj->has_scheduleTime = 1;
        pobj->scheduleTime = scheduledat->scheduletime;
        pobj->function_count = scheduledat->schedule_count;
        //DEBUG("schedule_count %d",scheduledat->schedule_count);
        //DEBUG("scheduleStatus: %d, scheduleTime :%lld",pobj->scheduleStatus, pobj->scheduleTime);

        if(pobj->function_count)
        {
            if((pobj->function = (char**)calloc(pobj->function_count,sizeof(char *))) == NULL)
            {
                ERROR(" calloc pobj->function failed!!!");
                return -1;
            }
      
            for(i = 0; i< pobj->function_count; i++ )
            {
                //DEBUG(" SERVICEID[%i] %d",i,scheduledat->tspservid[i]);
                if((pobj->function[i] = (char*)calloc(SCHEDULECAR_FUNCTION_LENMAX,sizeof(char))) == NULL)
                {
                     ERROR("calloc function[%d]  failed!!!",i);
                     return -1;
                }
                memset(pobj->function[i], 0x0, SCHEDULECAR_FUNCTION_LENMAX);
                for(j = 0; j < schedule_convert_max; j++ )
                {
                    if(ScheduleConvert[j].tspservid == scheduledat->tspservid[i])
                    {
                        //DEBUG("function %s",ScheduleConvert[j].function);
                        strncpy(pobj->function[i], ScheduleConvert[j].function, SCHEDULECAR_FUNCTION_LENMAX-1);
                        //DEBUG("pobj->function %s",pobj->function[i]);
                        break;
                    }
                }
            }
        }
    }  
    return 0;
}

int gl20_pb_release_schedulecarinfo_function(VehicleParam *vehiclepobj)
{
    int i;
    if(vehiclepobj != NULL)
    {
        if(vehiclepobj->additionalVehicleStatus.drivingSafetyStatus.scheduleCarInfo.function)
        {
            for(i = 0; i < SCHEDULECAR_COUNT_MAX; i++)
            {
                if(vehiclepobj->additionalVehicleStatus.drivingSafetyStatus.scheduleCarInfo.function[i])
                {
                    free(vehiclepobj->additionalVehicleStatus.drivingSafetyStatus.scheduleCarInfo.function[i]);
                    vehiclepobj->additionalVehicleStatus.drivingSafetyStatus.scheduleCarInfo.function[i] = NULL;
                }
            }
            free(vehiclepobj->additionalVehicleStatus.drivingSafetyStatus.scheduleCarInfo.function);
            vehiclepobj->additionalVehicleStatus.drivingSafetyStatus.scheduleCarInfo.function = NULL;
        }
    }
    return 0;
}


static int rmtctl_VehicleParam_electricleveh_Status_set( VehicleParam_AdditionalVehicleStatus *des)
{
    VehicleParam_AdditionalVehicleStatus *pobj = des;
    VehicleParam_DrivingSafetyStatus *driving_safety = &pobj->drivingSafetyStatus;
    
    gl20_info_t *gl20inf = get_gl20_info();
    
    if(gl20inf == NULL)
    {
        return -1;
    }

    if (pobj)
    {
        /*additionalVehicleStatus.electricVehicleStatus*/
		if (gl20_VehicleParam_electricVehicleStatus_set(gl20inf, &pobj->electricVehicleStatus))
	    {
	        ERROR( "gl20 VehicleParam electricVehicleStatus set error");
            return -1;
	    }
        pobj->has_electricVehicleStatus = 1;

        /* additionalVehicleStatus.drivingSafetyStatus.scheduleCarInfoScheduleCarInfo */
        if(Vehicle_scheduleCarInfo_data_set(&driving_safety->scheduleCarInfo))
        {
            return -1;
        }
        
        driving_safety->has_scheduleCarInfo = 1;
        pobj->has_drivingSafetyStatus = 1;

        return 0;
    } 
    return -1;
}



int rmtctl_VehicleParam_scheduleStatus_set(VehicleParam *des)
{
    VehicleParam *pobj = des;
    gl20_info_t *gl20inf = get_gl20_info();
    int ret = 0;
    if(gl20inf == NULL)
    {
        return -1;
    }

    if (pobj)
    {
        /* temStatus */
        if (gl20_VehicleParam_temStatus_set(&pobj->temStatus))
        {
            ERROR( "gl20 VehicleParam temStatus set error");
            return -1;
        }
        pobj->has_temStatus = 1;

        /* additionalVehicleStatus */
        if (rmtctl_VehicleParam_electricleveh_Status_set(&pobj->additionalVehicleStatus))
        {
            ERROR("rmtctl_VehicleParam_AdditionalVehicleStatus_set error");
            return -1;
        }
        pobj->has_additionalVehicleStatus = 1;
    }

    return ret;
}



static int 
shcmd_schedule_dump(unsigned argc, const char **argv)
{
    uint16_t inx = 0;
	scheduleCar_Info *scheduledump = get_scheduleinfo();
    rmtctl_command_ack  *scheducmd_ack =  &scheduledump->schedule_ack;

	if(!scheduledump->scheduleSt)
	{
	   sh_print( "无预约命令");
	   return 0;
	}

    char time_str[20] = {0};
    struct tm *local_time;
    time_t scheduletime = get_scheduletime()/1000 + 28800;
    local_time = gmtime(&scheduletime);
    strftime(time_str, sizeof(time_str),"%Y-%m-%d %H:%M:%S", local_time);

	sh_print("预约状态   : %s\r\n",(scheduledump->scheduleSt == 1) ? "预约中" : (scheduledump->scheduleSt == 0) ? "无预约状态" : (scheduledump->scheduleSt == 2) ? "立即预约执行中" : "预约执行中");
	sh_print("预约时间   : %s  %lld ms\r\n",time_str, get_scheduletime());
    sh_print("TSP-sequid : %s\r\n",scheducmd_ack->sequenceId);
    sh_print("TSP-topic  : %s\r\n",scheducmd_ack->param.pubtopic);

    for (inx = 0; inx < scheduledump->schedule_count; inx++)
    {
        sh_print("预约tspservid[%d] : %d; 预约commandid[%d] : %d\r\n",inx,scheduledump->tspservid[inx],inx,scheduledump->commandid[inx]);
    }
    sh_leave(0);
}

DECLARE_SHCMD(schedule_dump,
        "excancfg",
        "Usage:schedule info\n"
        "<rmtctl schedule info\n");
static int 
shcmd_scheduleCar_cancel(unsigned argc, const char **argv)
{
    uint8_t ret = 0;
    
    rmtctl_scheduleCar_clear();

    ret = shell_scheduleCar_cancel();
    
	sh_print("取消预约备车:%d\r\n",ret);
    sh_leave(0);
}
DECLARE_SHCMD(scheduleCar_cancel,
        "schedule_cl",
        "Usage:schedule clean\n"
        "<rmtctl schedule clean\n");


