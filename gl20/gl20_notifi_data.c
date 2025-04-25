#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <pthread.h>
#include "error.h"
#include "log.h"
#include "protocol.h"
#include "shell.h"
#include "param.h"
#include "systime.h"
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <pthread.h>
#include <unistd.h>
#include "rtc.h"
#include "list.h"
#include "dbc.h"
#include "can.h"
#include "init.h"
#include "gl20_data.h"
#include "gl20_prot.h"
#include "status.h"
#include "gl20_data_notifi.h"
#include "drivebehavior/dri_beh.h"
#include "travel_data/vehicle_travel_data.h"
#include "file.h"
#include "dir.h"
#include "emmc.h"

#define Notification_Reason_MAX         GL20_MAX_NOTIFICATION_INFO
#define GL20_MAX_NOTIFICATION_REPORT    200
static const char NOTIFI_KEY[16] = {"type"};
static int FATIGUE_WARNING_STATU_intVal = 0;
#define UNDER_VOLTAGE_12V_MIN  9500  //mv
#define UNDER_VOLTAGE_24V_MIN  18500  //mv
#define BATTLOW_VOL_MIN        5000 // mv
static uint64_t  cantag_times = 0;

typedef struct
{
    uint8_t  data[PACK_NOTIFI_DATA_LEN_MAX];
    uint32_t len;
    uint64_t timestamp;
    uint8_t  reason;
    list_t *list;
    list_t  link;
} gl20_notification_pack_t;


static pthread_mutex_t gl20_event_info_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define GL20_EVENT_INFO_LOCK()    pthread_mutex_lock(&gl20_event_info_mtx)
#define GL20_EVENT_INFO_UNLOCK()  pthread_mutex_unlock(&gl20_event_info_mtx)
static pthread_mutex_t gl20_event_file_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define GL20_EVENT_FILE_LOCK()    pthread_mutex_lock(&gl20_event_file_mtx)
#define GL20_EVENT_FILE_UNLOCK()  pthread_mutex_unlock(&gl20_event_file_mtx)
gl20_event_info_t gl20_event_info[GL20_MAX_NOTIFICATION_INFO];
static list_t     gl20_notification_free_lst;
static list_t     gl20_notification_real_lst;
static list_t     gl20_notification_trans_lst;

static pthread_mutex_t gl20_notifi_datmtx  = PTHREAD_MUTEX_INITIALIZER;
#define GL20_NOTIFI_LOCK()          pthread_mutex_lock(&gl20_notifi_datmtx)
#define GL20_NOTIFI_UNLOCK()        pthread_mutex_unlock(&gl20_notifi_datmtx)


static  MainParam Notification_MainParam = MainParam_init_default;
static VehicleParam Notification_VehicleParam = VehicleParam_init_zero;

static int canact = 0;
static gl20_notifi_t *notifi_inf = NULL;/*TSP2.0上报信息结构体指针*/
static gl20_notifi_t  notifi_infmem[2] = {{.next = &notifi_infmem[1]}, {.next = &notifi_infmem[0]}};
static int notifi_flag = 0;

static int notifi_reason[Notification_Reason_MAX] = {0};
gl20_notification_pack_t gl20_notification_mem[GL20_MAX_NOTIFICATION_REPORT];
static uint8_t notification_buf[PACK_NOTIFI_DATA_LEN_MAX] = {0};


gl20_notifi_t*  get_gl20_notifi_info(void)
{
     return notifi_inf;
}


/*文件路径检查*/
int check_dir_gl20_event(void)
{
    int ret = 0;
	/*GL20_EVENT_DIR 文件夹不存在就创建*/
    if(!dir_exists(GL20_EVENT_DIR))
    {
    	INFOR("event dir not exists,create dir");
        if(dir_make_path(GL20_EVENT_DIR, S_IRUSR | S_IWUSR | S_IXUSR, false))
        {
            ERROR("Fail to create dir:%s",GL20_EVENT_FILE_NAME);
            ret = -1;
        }
    }
    return ret;
}
/*备份文件夹创建*/
int check_dir_gl20_event_backup(void)
{
    int ret = 0;
	/*创建备份文件夹*/
    if((emmc_st() == EMMC_ST_OK))
    {
    	if(!dir_exists(GL20_EVENT_BACK_DIR))
    	{
			/*创建事件备份文件夹*/
			INFOR("event backup dir not exists,create dir");
			if(dir_make_path(GL20_EVENT_BACK_DIR, S_IRUSR | S_IWUSR | S_IXUSR, false))
			{
				ERROR("Fail to create backup dir:%s",GL20_EVENT_BACK_DIR);
				ret = -1;
			}
			else  
			{
				INFOR("Create event bakcup dir success!");
			}
    	}
		else
		{
			INFOR("event backup dir is exists!");
    	}
    }
    else 
    {
    	/*emmc异常*/
        ERROR("Emmc status is error,fail to create dir %s",GL20_EVENT_BACK_DIR);
		ret = -1;
    }
    return ret;
}
/*写文件定义*/
int 
gl20_event_info_write(int fd, char *buf, int len)
{
    int wlen = 0;
    int ret;
    while (wlen < len)
    {
        /* test if EMMC is mount OKï¿½ï¿½ TBD */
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
#define GL20_EVENT_INFO_LINE_LEN 64
/*写文件*/
int gl20_event_info_record_set(int fd,unsigned event,gl20_event_info_t *gl20_event_info)
{
	//RTCTIME time;
	//char  rtc_time[26] = "0";
	char  status = GL20_EVENT_END;
	char  valid = 'A';
	char  data[1024] = {0};
	memset(data,0x30,sizeof(data));
	unsigned char is_end_event = gl20_event_info[event].is_end_event;
	unsigned short event_index = event+1;
	unsigned short index_se = gl20_event_info[event].index_s;
	if(gl20_event_info[event].status == 0) status = GL20_EVENT_END;
	else status = gl20_event_info[event].status;
	uint64_t   event_time = gl20_event_info[event].event_time; 
	sprintf(data,"%c;%hu;%hhu;%hu;%c;%llu",valid,event_index,is_end_event,index_se,status,event_time);
	#if 0
	tm_get_abstime(&time);
    INFOR("time:%d %d %d %d %d %d %d",time.year, time.mon, time.mday, time.hour, time.min, time.sec, time.msec);
    snprintf(rtc_time, 26,"%04d-%02d-%02d %02d:%02d:%02d",time.year, time.mon, time.mday, time.hour, time.min, time.sec);
    fprintf(fp,"%s;%s\r\n",  data,rtc_time);
	#endif
	INFOR("event info data = %s",data);
	data[strlen(data)] = ';';
	data[GL20_EVENT_INFO_LINE_LEN - 2] = '\r';
	data[GL20_EVENT_INFO_LINE_LEN - 1] = '\n';
	data[GL20_EVENT_INFO_LINE_LEN] = 0;	
	/*确定事件ID，确定字节偏移量*/
	int posi = (event) * GL20_EVENT_INFO_LINE_LEN;
	lseek(fd,posi,0);
	if (gl20_event_info_write(fd, data, strlen(data)) != strlen(data))
	{
		ERROR("Fail to write cache_info");
		return -1;
	}
	return 0;
}
/*事件文件初始化*/
int gl20_event_info_record_init(gl20_event_info_t *gl20_event_info)
{
    //RTCTIME time;
	static int fd = -1;
	int i = 0;
	int ret = 0;
	/*入参检查*/
    if(gl20_event_info == NULL)
    {
        ERROR("data is null.)");
        return -1;
    }

	/*主文件夹创建*/
    if(check_dir_gl20_event())
    {
        return -2;
    }
	/*打开文件*/

    if(((fd = open(GL20_EVENT_FILE_NAME, O_WRONLY | O_CREAT)) < 0))
    {
        ERROR("Fail to open cache_info:%08x",fd);
        return -1;
    }
	
	/*初始化写文件*/
	for(i = 0;i < GL20_MAX_NOTIFICATION_INFO -1 ;i++)
	{
	    ret = gl20_event_info_record_set(fd,i,gl20_event_info);
		if(ret < 0) break;		
	}
	/*关闭文件*/
    close(fd);
    fsync(fd);
    if(check_dir_gl20_event_backup())
    {
        return -1;
    }
	//system("cat /usrdata/current/data/gl20_event/gl20_event_info.txt");
	file_copy(GL20_EVENT_BACKFILE_NAME,GL20_EVENT_FILE_NAME);
    return 0;
}

/*事件记录*/
int gl20_event_info_record(int pm,unsigned event,gl20_event_info_t *gl20_event_info)
{
    //RTCTIME time;
    char data[1024] = {0};
	static int fd = -1;
	if(pm)
	{
		close(fd);
		fsync(fd);
		fd = -1;
        if(check_dir_gl20_event_backup())
        {
            return -1;
        }
		file_copy(GL20_EVENT_BACKFILE_NAME,GL20_EVENT_FILE_NAME);
		return 0;
	}

    if((gl20_event_info == NULL) || (strlen(data) > 1024))
    {
        ERROR("data is null or (strlen(data) > 1024)");
        return -1;
    }
    if(check_dir_gl20_event())
    {
        return -2;
    }
	if(fd <= 0)
	{
		if(((fd = open(GL20_EVENT_FILE_NAME, O_WRONLY | O_CREAT)) < 0))
		{
			ERROR("Fail to open cache_info:%08x",fd);
			return -1;
		}
	}
	gl20_event_info_record_set(fd,event,gl20_event_info);
    return 0;
}
int gl20_event_info_file_read(gl20_event_info_t *gl20_event_info)
{
    char line[1024] = {0};
	/*入参校验*/
    if(gl20_event_info == NULL)
    {
        ERROR("data is null");
        return -1;
    }
    GL20_EVENT_FILE_LOCK();
	/*-1 ：创建目录失败;1：创建目录成功；目录存在返回0*/

    if(check_dir_gl20_event())
    {
        GL20_EVENT_FILE_UNLOCK();
        return -2;
    }

    if(file_exists(GL20_EVENT_FILE_NAME) != true)
    {
        INFOR("flie(%s) is exit,need creat!",GL20_EVENT_FILE_NAME);
        if(file_exist(GL20_EVENT_BACKFILE_NAME) == true)
    	{
			file_copy(GL20_EVENT_FILE_NAME,GL20_EVENT_BACKFILE_NAME);
		}
    }

	FILE* fp = fopen(GL20_EVENT_FILE_NAME, "r");  
    if( fp == NULL)
    {
        ERROR("open gl20_event_info file fail");
		/*先从备份文件中找到文件*/
    	if(file_exist(GL20_EVENT_BACKFILE_NAME))
    	{
			file_copy(GL20_EVENT_FILE_NAME,GL20_EVENT_BACKFILE_NAME);
			fp = fopen(GL20_EVENT_FILE_NAME, "r");
			if(fp == NULL)
			{
				ERROR("Failed to open the copied file!");
				GL20_EVENT_FILE_UNLOCK();
	        	return -3;
			}
		}
		else
		{
            if(file_create(GL20_EVENT_FILE_NAME,0644) > 0)
            {
                ERROR("Creat gl20_event_info.txt file success");
                GL20_EVENT_FILE_UNLOCK();
                return 0;
            }
            ERROR("Creat gl20_event_info.txt file failed");
            GL20_EVENT_FILE_UNLOCK();
            return -3;
		}	
    }
    else 
    {
        INFOR("open gl20_event_info file success");
    }
	/*之前写的有文件，就遍历*/
    int line_num = 0;
    while (fgets(line, sizeof(line), fp))
	{
        line_num++;
		if( line[0] != 'A' )
		{
			memset(line,0,strlen(line));
			continue;
		}
        else
        {
            char valid;
            unsigned char is_end_event;
            unsigned short event_index;
            unsigned short index_se;
            char  status;
            uint64_t   event_time;
		   /*取出文件行内容*/
            int ret = sscanf(line,"%c;%hu;%hhu;%hu;%c;%llu",&valid,&event_index,&is_end_event,&index_se,&status,&event_time);
            if( ret < 6 )
            {
                ERROR("event list para error!line_num:%u, %s",line_num,line);
                fclose(fp);
                GL20_EVENT_FILE_UNLOCK();
                return -4;
            }
            else 
            {
                INFOR("valid:%s,event_index:%hu,is_end_event:%hhu,index_se:%hu,status:%s,%llu",&valid,event_index,is_end_event,index_se,&status,event_time);
                if(event_index != line_num)
                {
                    ERROR("event list para error! %s",line);
                }
                else 
                {
                	 /*文件行读成功后，状态赋值*/
                     gl20_event_info[line_num-1].status = status;   
                     gl20_event_info[line_num-1].event_time = event_time;   
                }
            }
        }
		memset(line,0,strlen(line));
	}
    fclose(fp);
    GL20_EVENT_FILE_UNLOCK();
    return 0;
}
/*开始、结束事件关系绑定*/
int gl20_event_info_wr(
    unsigned short event,unsigned char  is_end_event,
    unsigned short index,
    char  status,
    unsigned   event_time
)
{
	event = event -1;
    gl20_event_info[event].is_end_event = is_end_event; //开始事件是 0，结束事件是1
    gl20_event_info[event].index_s = index;	//结束事件id			
    gl20_event_info[event].status = status; //初始值为 0
    gl20_event_info[event].event_time = event_time;
    return 0;
}
/*事件信息初始化：将开始事件、结束事件对应起来*/
int gl20_event_info_init(void)
{
    int i;
    GL20_EVENT_INFO_LOCK();
	/*初始化：先清了一次结构体*/
    for(i = 0;i < GL20_MAX_NOTIFICATION_INFO;i++)
    {
        memset(&gl20_event_info[i],0,sizeof(gl20_event_info_t));
    }
	/*1、接打电话告警及结束*/
    gl20_event_info_wr(VehicleParam_Notification_Reason_INCOMING_CALL_ALARM,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_INCOMING_CALL_ALARM_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_INCOMING_CALL_ALARM_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_INCOMING_CALL_ALARM,0,0);    
	/*2、抽烟告警及结束*/
    gl20_event_info_wr(VehicleParam_Notification_Reason_SMOKING_ALARM,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_SMOKING_ALARM_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_SMOKING_ALARM_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_SMOKING_ALARM,0,0); 
	/*3、频繁低头告警及结束*/
    gl20_event_info_wr(VehicleParam_Notification_Reason_FREQ_BOW_OF_HEAD_ALARM,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_FREQ_BOW_OF_HEAD_ALARM_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_FREQ_BOW_OF_HEAD_ALARM_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_FREQ_BOW_OF_HEAD_ALARM,0,0); 
	/*4、左顾右盼告警及结束*/
    gl20_event_info_wr(VehicleParam_Notification_Reason_ABNORMAL_POSTURE_ALARM,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_ABNORMAL_POSTURE_ALARM_EDN,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_ABNORMAL_POSTURE_ALARM_EDN,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_ABNORMAL_POSTURE_ALARM,0,0); 
	/*5、打哈欠告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_YAWN_ALARM,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_YAWN_ALARM_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_YAWN_ALARM_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_YAWN_ALARM,0,0); 
	/*6、玩手机告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_CHECK_PHONE_ALARM,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_CHECK_PHONE_ALARM_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_CHECK_PHONE_ALARM_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_CHECK_PHONE_ALARM,0,0); 
	/*7、困倦/疲劳态告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_FATIGUE_WARNING_STATUS,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_FATIGUE_WARNING_STATUS_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_FATIGUE_WARNING_STATUS_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_FATIGUE_WARNING_STATUS,0,0); 
	/*8、疲劳监测摄像头被遮挡告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_VDR_OCCLUSION_ALARM,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_VDR_OCCLUSION_ALARM_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_VDR_OCCLUSION_ALARM_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_VDR_OCCLUSION_ALARM,0,0); 
	/*9、超速预警告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_OVERSPEED_EARLY_WARNING,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_OVERSPEED_EARLY_WARNING_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_OVERSPEED_EARLY_WARNING_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_OVERSPEED_EARLY_WARNING,0,0); 
	/*10、超速告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_OVERSPEED,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_OVERSPEED_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_OVERSPEED_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_OVERSPEED,0,0); 
	/*11、4H连续驾驶疲劳预警告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_CONTINUOUS_4H_DRIVING_FATIGUE_PRE_WARNING,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_CONTINUOUS_4H_DRIVING_FATIGUE_PRE_WARNING_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_CONTINUOUS_4H_DRIVING_FATIGUE_PRE_WARNING_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_CONTINUOUS_4H_DRIVING_FATIGUE_PRE_WARNING,0,0); 
	/*12、4H连续驾驶疲劳告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_CONTINUOUS_4H_DRIVING_FATIGUE_WARNING,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_CONTINUOUS_4H_DRIVING_FATIGUE_WARNING_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_CONTINUOUS_4H_DRIVING_FATIGUE_WARNING_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_CONTINUOUS_4H_DRIVING_FATIGUE_WARNING,0,0); 
	/*13、前向碰撞告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_FORWARD_COLLISION_ALARM,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_FORWARD_COLLISION_ALARM_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_FORWARD_COLLISION_ALARM_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_FORWARD_COLLISION_ALARM,0,0); 
	/*14、行人碰撞告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM,0,0); 
	/*15、道路标识超限告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_ROAD_SIGN_OVERLOAD_ALARM,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_ROAD_SIGN_OVERLOAD_ALARM_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_ROAD_SIGN_OVERLOAD_ALARM_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_ROAD_SIGN_OVERLOAD_ALARM,0,0); 
	/*16、左车道偏移告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_LEFT_LANE_DEPARTURE_ALARM,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_LEFT_LANE_DEPARTURE_ALARM_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_LEFT_LANE_DEPARTURE_ALARM_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_LEFT_LANE_DEPARTURE_ALARM,0,0); 
	/*17、右车道偏移告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_RIGHT_LANE_DEPARTURE_ALARM,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_RIGHT_LANE_DEPARTURE_ALARM_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_RIGHT_LANE_DEPARTURE_ALARM_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_RIGHT_LANE_DEPARTURE_ALARM,0,0); 
	/*18、ACC功能状态告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_ACC_FUNC_ON,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_ACC_FUNC_OFF,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_ACC_FUNC_OFF,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_ACC_FUNC_ON,0,0); 
	gl20_event_info_wr(VehicleParam_Notification_Reason_LEFT_TURN_SIGNAL_ON,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_LEFT_TURN_SIGNAL_OFF,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_LEFT_TURN_SIGNAL_OFF,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_LEFT_TURN_SIGNAL_ON,0,0); 
	/*20、右转向状态告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_RIGHT_TURN_SIGNAL_ON,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_RIGHT_TURN_SIGNAL_OFF,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_RIGHT_TURN_SIGNAL_OFF,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_RIGHT_TURN_SIGNAL_ON,0,0); 
	/*21、右转向状态告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_RIGHT_TURN_SIGNAL_ON,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_RIGHT_TURN_SIGNAL_OFF,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_RIGHT_TURN_SIGNAL_OFF,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_RIGHT_TURN_SIGNAL_ON,0,0); 
	/*22、unsafe告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_UNSAFE,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_UNSAFE_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_UNSAFE_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_UNSAFE,0,0); 
	/*23、疲劳驾驶预警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_TIRED_DRIVING_EARLY_WARNING,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_TIRED_DRIVING_EARLY_WARNING_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_TIRED_DRIVING_EARLY_WARNING_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_TIRED_DRIVING_EARLY_WARNING,0,0); 
	/*24、gnss错误告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_GNSS_MODULE_ERR,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_GNSS_MODULE_ERR_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_GNSS_MODULE_ERR_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_GNSS_MODULE_ERR,0,0);
	/*25、胎压告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_TIRE_PRESSURE_ALARM,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_TIRE_PRESSURE_ALARM_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_TIRE_PRESSURE_ALARM_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_TIRE_PRESSURE_ALARM,0,0); 
    /*26、疲劳驾驶告警及结束*/
	gl20_event_info_wr(VehicleParam_Notification_Reason_TIRED_DRIVING,
        GL20_EVENT_TYPE_START, VehicleParam_Notification_Reason_TIRED_DRIVING_END,0,0);
    gl20_event_info_wr(VehicleParam_Notification_Reason_TIRED_DRIVING_END,
        GL20_EVENT_TYPE_END, VehicleParam_Notification_Reason_TIRED_DRIVING,0,0);
	/*读文件*/
    if(!gl20_event_info_file_read(gl20_event_info))
    { 	 /***new file ,frist write to data **/
		 gl20_event_info_record_init(gl20_event_info);
    }    
	GL20_EVENT_INFO_UNLOCK();
    return 0;  
}
/*上报成功时调该接口*/
int gl20_event_info_save_file(unsigned event,uint64_t timestamp)
{
    if((event > GL20_MAX_NOTIFICATION_INFO) && (event == 0))
    {
        ERROR("event index(%u) overflow(%u)!",event,GL20_MAX_NOTIFICATION_INFO);
        return -1;
    }
    event = event - 1;
     GL20_EVENT_INFO_LOCK();
    gl20_event_info[event].event_time = timestamp;
    if(gl20_event_info[event].is_end_event == GL20_EVENT_TYPE_START)
    {
        if(gl20_event_info[event].status != GL20_EVENT_STRAT)
        {
            gl20_event_info[event].status = GL20_EVENT_STRAT;
            gl20_event_info_record(0,event,gl20_event_info);
        }
        if((gl20_event_info[event].index_e) 
        && (gl20_event_info[event].index_e < GL20_MAX_NOTIFICATION_INFO)
        &&(gl20_event_info[gl20_event_info[event].index_e - 1].is_end_event == GL20_EVENT_TYPE_END))
        {
            if(gl20_event_info[gl20_event_info[event].index_e - 1].status  != GL20_EVENT_STRAT)
            {
                gl20_event_info[gl20_event_info[event].index_e - 1].status  = GL20_EVENT_STRAT;
                gl20_event_info_record(0,gl20_event_info[event].index_e - 1,gl20_event_info);
            }
        }
    }
    else 
    {
        if(gl20_event_info[event].status != GL20_EVENT_END)
        {
            gl20_event_info[event].status = GL20_EVENT_END;
            /*save to file*/
            gl20_event_info_record(0,event,gl20_event_info);
        }
        if((gl20_event_info[event].index_s) 
        && (gl20_event_info[event].index_s < GL20_MAX_NOTIFICATION_INFO)
        &&(gl20_event_info[gl20_event_info[event].index_s - 1].is_end_event == GL20_EVENT_TYPE_START))
        {
            if(gl20_event_info[gl20_event_info[event].index_s -1].status  != GL20_EVENT_END)
            {
                gl20_event_info[gl20_event_info[event].index_s -1].status  = GL20_EVENT_END;
                gl20_event_info_record(0,gl20_event_info[event].index_s - 1,gl20_event_info);
            }
        }
    }
    GL20_EVENT_INFO_UNLOCK();
    return 0;  
}
/*10s 轮询检查一次结束事件，防止重启或者刚上电未上报成功*/
int gl20_event_info_check_end_event(int event,int *notifi_trip,gl20_notifi_t *notifi_dbcinf, uint64_t s_time)
{
    int i = event;
	i = i-1;
    GL20_EVENT_INFO_LOCK();
    if(gl20_event_info[i].is_end_event == GL20_EVENT_TYPE_END)
    {
        if(!notifi_dbcinf || !notifi_dbcinf->endinfo[i]) 
        {
            GL20_EVENT_INFO_UNLOCK();
            return 0;  
        }
        else if(gl20_event_info[i].status == GL20_EVENT_STRAT)
        {
            unsigned cur_val = dbc_getsig(notifi_dbcinf->endinfo[i])->curr_val;				
			uint64_t pdutime = dbc_getsig(notifi_dbcinf->endinfo[i])->message->time64;
            if((!cur_val) && (pdutime))
            {		
            	/**EVENT TRIP END***/
               // notifi_trip[i+1] = 1;
                gl20_notification_save_realtm(event, s_time);
				gl20_event_info[i].status = GL20_EVENT_SAVE_READY;
                INFOR("end event(%d) trip!",i+1);
            }
        }
    }
    GL20_EVENT_INFO_UNLOCK();
    return 0;  
}


static void gl20_notification_clear_report(void)
{
    int i;
    GL20_NOTIFI_LOCK();
    list_init(&gl20_notification_free_lst);
    list_init(&gl20_notification_real_lst);
    list_init(&gl20_notification_trans_lst);
    for (i = 0; i < GL20_MAX_NOTIFICATION_REPORT; i++)
    {
        list_add_tail(&gl20_notification_free_lst, &gl20_notification_mem[i].link);
    }
    GL20_NOTIFI_UNLOCK();
}


int gl20_notification_data_init(void)
{
    pthread_mutex_init(&gl20_notifi_datmtx, NULL);
    memset(notifi_reason,0x0,sizeof(notifi_reason));
    gl20_notification_clear_report();
    gl20_event_info_init();
    return 0;
}


void gl20_data_notification_ack_pack(void)
{
    list_t *node;
    GL20_NOTIFI_LOCK();

    if ((node = list_get_head(&gl20_notification_trans_lst)) != NULL)
    {
        gl20_notification_pack_t *rpt;
        rpt = list_entry(node, gl20_notification_pack_t, link);
		INFOR("rpt->reason:%u,rpt->timestamp:%llu",rpt->reason,rpt->timestamp);
        gl20_event_info_save_file(rpt->reason,rpt->timestamp );
        list_add_tail(&gl20_notification_free_lst, node);
    }
    GL20_NOTIFI_UNLOCK();
}
void gl20_data_notification_timeout_pack(void)
{
    list_t *node;
   GL20_NOTIFI_LOCK();
    if ((node = list_get_head(&gl20_notification_trans_lst)) != NULL)
    {
        list_add_head(&gl20_notification_real_lst, node);
    }
    GL20_NOTIFI_UNLOCK();
}
static void gl20_data_notification_put_send(gl20_notification_pack_t *pack)
{
    GL20_NOTIFI_LOCK();
    list_add_head(&gl20_notification_trans_lst, &pack->link);
    GL20_NOTIFI_UNLOCK();
}

static void gl20_data_notification_put_back(gl20_notification_pack_t *pack)
{
    GL20_NOTIFI_LOCK();
    list_add_tail(pack->list, &pack->link);
    GL20_NOTIFI_UNLOCK();

}

static gl20_notification_pack_t *gl20_notification_get_pack(void)
{
    list_t *node;

    GL20_NOTIFI_LOCK();
    node = list_get_head(&gl20_notification_real_lst);
    GL20_NOTIFI_UNLOCK();


    return node == NULL ? NULL : list_entry(node, gl20_notification_pack_t, link);
}

int gl20_notification_report(gl20_t *gl20)
{
    gl20_notification_pack_t *rpt;
    size_t plsz = 0;

    if(gl20->state.wait == VehicleParam_ServiceId_NOTIFICATION)
    {
        INFOR("retry send %u.",gl20->state.retry);
    }
    else if (gl20->state.wait)
    {
        return -1;
    }
    else gl20->state.retry = 0;
    
    if ((rpt = gl20_notification_get_pack()) != NULL)
    {
        int res;
        char pubtopic[98];

        plsz = rpt->len;
        INFOR("notifi  [reason :%d], data Len: (%d),report time: %s",rpt->reason, plsz,RTC_STR(rpt->timestamp));
        DDUMP("NOTIFICATION>>>>>>>>>>>>>up>>>>>>>>>>>>>>>", rpt->data, plsz);
        DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
        gl20->state.seq = gl20_get_packid();

        /*mqtt发布*/
        strcpy(pubtopic, "mqtt/server/topic/notification");
        res = gl20_Mqtt_Publish( pubtopic,rpt->data, plsz, 1,gl20->state.seq);
        
        if(res){
            ERROR("Mqtt_Publish notification error,res(%d)",res);
            gl20_data_notification_put_back(rpt);
            return -1;
        }
        else{
            INFOR("socket send sucess");
            gl20_data_notification_put_send(rpt);
			gl20->state.wait = VehicleParam_ServiceId_NOTIFICATION;
            gl20->state.waittime = time_ms64();
        }
    }

    return 0;
}

static int gl20_notification_VehicleParam_CommandParam_set(VehicleParam_CommandParam *des)
{  
    VehicleParam_CommandParam *pobj = des;

    if (pobj)
    {
        pobj->has_serviceId = 1;
        pobj->serviceId = VehicleParam_ServiceId_NOTIFICATION;
        pobj->commandType = VehicleParam_CommandType_TRIGGER_UPSTEAM;
        pobj->has_messageTTL = 1;
        pobj->messageTTL = 720;
    }  
    return 0;
}


static int gl20_notification_VehicleParam_notification_set(VehicleParam_Notification *des, VehicleParam_Notification_Reason  reason)
{
    VehicleParam_Notification *pobj = des;

    if (pobj)
    {
        pobj->reason = reason;
        pobj->timestamp = get_timestamp_ms();
    } 

    return 0;
}

static int gl20_VehicleParam_notifi_parameters_set(VehicleParam_Parameter *des)
{
    VehicleParam_Parameter *pobj = des;

    if (pobj)
    {
        if(gl20_string_op_set(&pobj->key, NOTIFI_KEY, strlen(NOTIFI_KEY)))
        {
             return -1;
        }
        if (FATIGUE_WARNING_STATU_intVal)
        {
            pobj->has_intVal = 1;
            pobj->intVal = FATIGUE_WARNING_STATU_intVal;
        }
        
    }

    return 0;
}

static int gl20_VehicleParam_Notification_Reason_sift(VehicleParam_Notification_Reason  reason)
{
    int flag = 0;
    /*1.85协议中上报相关位置时做事件区分,文档中标出了需要始终上报位置的事件,除标出部分,其余受远程定位开关限制上报*/
    if((reason == VehicleParam_Notification_Reason_OVERSPEED)
    || (reason == VehicleParam_Notification_Reason_RIGHT_LANE_DEPARTURE_ALARM)
    || (reason == VehicleParam_Notification_Reason_LEFT_LANE_DEPARTURE_ALARM)
    || (reason == VehicleParam_Notification_Reason_GNSS_MODULE_ERR)
    || ((reason >= VehicleParam_Notification_Reason_OVERSPEED_EARLY_WARNING) && (reason <= VehicleParam_Notification_Reason_ROAD_SIGN_OVERLOAD_ALARM))
    || ((reason >= VehicleParam_Notification_Reason_INCOMING_CALL_ALARM_END) && (reason <= VehicleParam_Notification_Reason_LEFT_LANE_DEPARTURE_ALARM_END))
    || ((reason >= VehicleParam_Notification_Reason_TIRED_DRIVING_EARLY_WARNING_END) && (reason <= VehicleParam_Notification_Reason_TBOX_PMS_CERTIFICATION_FAIL)))
    {
        flag = 1;
    }

    return flag;
}


static int gl20_notification_transmit_data_set(uint8_t *buf, VehicleParam_Notification_Reason  reason)
{
    int ret = 0;
    int flag = 0;
    VehicleParam *notification_VehicleParam = &Notification_VehicleParam;
    VehicleParam_AdditionalVehicleStatus* pobj = &notification_VehicleParam->additionalVehicleStatus;
    VehicleParam_Notification *notification = &notification_VehicleParam->notification;
    // VehicleParam_Parameter* parameter = &notification->parameters;
    gl20_info_t *info = get_gl20_info();
    if(!info )
    {
        ERROR( "info is NULL");
        return -1;
    }

    if(notification_VehicleParam)
    {
        memset(notification_VehicleParam,0,sizeof(VehicleParam));
        
        /* commandParam */
        if (gl20_notification_VehicleParam_CommandParam_set(&notification_VehicleParam->commandParam))
        {
            ERROR("gl20 notification CommandParam set error");
            return -1;
        }

        /* position */
		if(reason == VehicleParam_Notification_Reason_CERT_SAVE_FAILED)
		{

		}
		else
		{
	        flag = gl20_VehicleParam_Notification_Reason_sift(reason);
	        if (gl20_VehicleParam_Position_set(&notification_VehicleParam->position,flag))
	        {
	            ERROR("gl20 notification VehicleParam position set error");
	            return -1;
	        }
	        notification_VehicleParam->has_position = 1;
		}

        /* speed */
        if((reason >= VehicleParam_Notification_Reason_ALARM_LDW ) 
        && (reason <= VehicleParam_Notification_Reason_ALARM_LKA ))
        {
            uint32_t tmp = 0;
            notification_VehicleParam->has_speed = 1;
            tmp = gl20_data_get_vehicle_speed();
            notification_VehicleParam->speed = tmp *100; //速度精度，参考实时数据
        }

        /* temStatus */
        if(reason <= VehicleParam_Notification_Reason_ALARM_LKA && reason != VehicleParam_Notification_Reason_CERT_SAVE_FAILED )
        {
            if (gl20_VehicleParam_temStatus_set(&notification_VehicleParam->temStatus))
            {
                ERROR( "geelypb notification VehicleParam temStatus set error");
                return -1;
            }
            notification_VehicleParam->has_temStatus = 1;
        }

        if(reason == VehicleParam_Notification_Reason_NO_SEATBELT)
        {
            /*安全带信息 */
            if(gl20_VehicleParam_DrivingSafetyStatus_seatBeltStatus_set(info, &pobj->drivingSafetyStatus))
            {
                ERROR( "gl20_VehicleParam_DrivingSafetyStatus_seatBeltStatus_set error");
                ret =  -1;
                goto exit;
            }
            pobj->has_drivingSafetyStatus = 1;
            notification_VehicleParam->has_additionalVehicleStatus = 1;
        }
        /* 门-窗等信息 */
        else if((reason == VehicleParam_Notification_Reason_THEFT)
        || (reason == VehicleParam_Notification_Reason_UNLOCK))
        {
            /*驾驶安全信息*/
            if(gl20_VehicleParam_DrivingSafetyStatus_set(info, &pobj->drivingSafetyStatus))
    	    {
    	        ERROR( "gl20 VehicleParam DrivingSafetyStatus set error");
                ret =  -1;
                goto exit;
    	    }
            pobj->has_drivingSafetyStatus = 1;

            /*环境信息*/
    		if (gl20_VehicleParam_climateStatus_set(info, &pobj->climateStatus))
    	    {
    	        ERROR( "gl20 VehicleParam climateStatus set error");
                ret =  -1;
                goto exit;
    	    }
            pobj->has_climateStatus = 1;
            notification_VehicleParam->has_additionalVehicleStatus = 1;
        }

        /* 保养信息 */
       if(reason == VehicleParam_Notification_Reason_SUPPLY)
        {
            /*保养*/
    		if (gl20_VehicleParam_maintenanceStatus_set(info, &pobj->maintenanceStatus))
    	    {
    	        ERROR( "gl20 VehicleParam maintenanceStatus set error");
                 ret =  -1;
                 goto exit;
    	    }
            pobj->has_maintenanceStatus = 1;
            notification_VehicleParam->has_additionalVehicleStatus = 1;
        }
        
         /* 疲劳状态反馈 */
       if(reason == VehicleParam_Notification_Reason_FATIGUE_WARNING_STATUS)
       {
           if (gl20_VehicleParam_notifi_parameters_set(&notification->parameters))
            {
                ERROR( "geelypb notification VehicleParam notification set error");
            }
            notification->has_parameters = 1;

       }

       
       /* notification reason */
        if (gl20_notification_VehicleParam_notification_set(&notification_VehicleParam->notification, reason))
        {
            ERROR( "geelypb notification VehicleParam notification set error");
            ret =  -1;
            goto exit;
        }
        notification_VehicleParam->has_notification = 1;

        ret = gl20_pb_encode_vehicleparam(buf,PACK_NOTIFI_DATA_LEN_MAX,notification_VehicleParam);
    }

exit:
     gl20_pb_release_VehicleParam_tpmsData(notification_VehicleParam);
     gl20_pb_release_schedulecarinfo_function(notification_VehicleParam);
     gl20_pb_release_AdditionalVehicleStatus_flexibleMaintenance(notification_VehicleParam);
     return ret;
}

static int gl20_notification_save_all(uint8_t *buf, VehicleParam_Notification_Reason  reason)
{
    MainParam *notification_MainParam = &Notification_MainParam;
    uint16_t i_u16 = 0;
    char sequenceId[20] = {0};
    
    memset(notification_MainParam, 0, sizeof(MainParam));
    gl20_data_get_sequenceId(sequenceId, sizeof(sequenceId));
    
    gl20_pb_set_mainparam_basic(VehicleParamT, sequenceId, notification_MainParam);
    gl20_pb_set_mainparam_oem(notification_MainParam);

	/* notifi transmitData */
    if (gl20_notification_transmit_data_set(notification_buf, reason))
    {
        ERROR("gl20 notification transmit_data set error");
        return -1;
    }

    i_u16 = sizeof(notification_buf);
    
    if(gl20_pb_encode(notification_buf, buf, &i_u16,notification_MainParam))
    {
        ERROR("main encode error");
        return -1;
    }

	return i_u16;
}



void gl20_notification_save_realtm(VehicleParam_Notification_Reason  reason, uint64_t uptime)
{
    int res = 0;
    gl20_notification_pack_t *rpt;
    list_t *node;

    if(!reason || reason > VehicleParam_Notification_Reason_TBOX_PMS_CERTIFICATION_FAIL)
    {
        ERROR("reason is invaild");
        return ;
    }

    if(!uptime)
    {
       uptime = cantag_times;
    }

    INFOR("NOTIFI reason : %d", reason);

    GL20_NOTIFI_LOCK();
    if ((node = list_get_head(&gl20_notification_free_lst)) == NULL)
    {
        if (((node = list_get_head(&gl20_notification_real_lst)) == NULL) 
         && ((node = list_get_head(&gl20_notification_trans_lst)) == NULL))
        {
            /* it should not be happened */
            ERROR("BIG ERROR: no buffer to use.");
            while (1);
        }
		else
		{
			/*避免覆盖*/
			rpt = list_entry(node, gl20_notification_pack_t, link);
			if(rpt->reason < GL20_MAX_NOTIFICATION_INFO)
			{
				/*当前本地已经存储reason状态是已保存状态*/
				if(gl20_event_info[rpt->reason].status == GL20_EVENT_SAVE_READY)
				{
					gl20_event_info[rpt->reason].status = GL20_EVENT_STRAT;
				}
			}
        }
    }
    
    rpt = list_entry(node, gl20_notification_pack_t, link);
    res = gl20_notification_save_all(rpt->data, reason);
    if( res < 0)
    {
        list_add_tail(&gl20_notification_free_lst, node);
        GL20_NOTIFI_UNLOCK();
        ERROR(" ERROR:gl20 notification save realtm is failed.");
        return;
    }
    rpt->len  = res;
    rpt->list = &gl20_notification_real_lst;
    rpt->timestamp = can_time(uptime); 
    rpt->reason = reason;
    list_add_tail(&gl20_notification_real_lst, node);
    GL20_NOTIFI_UNLOCK();
}


/*TBOX防拆报警*/
static int gl20_noti_tbox_demolished_func(uint64_t cantime)
{
    uint32_t voltage = 0;
	static uint8_t demolished_flag = 0;
	static int demolished_lowtick = 0;
	static int demolished_uptick = 0;
    voltage = get_workvol_vol();

    if(!get_kl30_st() && (voltage <= 5*1000))
    {
         demolished_lowtick ++;
		 demolished_uptick = 0;
		 if((demolished_lowtick >= 10) && (demolished_flag == 0))
         {
             ERROR( "voltage is low : %d mv",voltage);
             demolished_flag = 1; //确认已被拔出
		     ERROR( "no tbox is confirm ");
         	 gl20_notification_save_realtm(VehicleParam_Notification_Reason_NO_TBOX, cantime);
		 }
    }
	else if(voltage >= 8*1000)
	{
    	 demolished_uptick++;
    	 demolished_lowtick = 0;
         if(demolished_uptick && demolished_flag)
         {
             demolished_flag  = 0; //清除标记
         }
	}
    return 0;
}



/*油量低报警*/
static int gl20_noti_lowoli_func(uint64_t cantime)
{
    uint8_t oil_val = 0;
    static uint8_t oil_notifi = 0;
    /*
    读取当前剩余燃油：
    ①　甲醇P2车型：CHZC_FuelLevel2（物理值＜20，进行油量低报警）；
    ②　增程车型：CHZC_FuelLevel3（物理值＜20，进行油电量低报警）；
    */

    /* oil_val */
    if(notifi_inf && notifi_inf->info[GL20_NOTIFICATION_LOWOIL])
    {
        oil_val = dbc_getsig(notifi_inf->info[GL20_NOTIFICATION_LOWOIL])->hold_val;

        if(!oil_val)
        {
           return 0;
        }

        if((oil_val < 20))
        {
            if(!oil_notifi)
            {
                oil_notifi = 0x01; //标识发生了油量低报警
                ERROR( "oil low confirm,oil_val :%d ",oil_val);
         	    gl20_notification_save_realtm(VehicleParam_Notification_Reason_LOW_LEVEL_OIL, cantime);
            }
        }
        else if(oil_notifi)
        {
             oil_notifi = 0;
        }
    }

   return 0;
}


/*电量低报警*/
static int gl20_noti_lowpower_func(uint64_t cantime)
{
    uint8_t low_elec = 0;
    static uint8_t lowelec_notifi = 0;
    /*
     ①　换电车型：BMS_BattSOC_S（物理值＜20%，进行电量低报警）；
     ②　非换电车型：BMS_BattSOC（物理值＜20%，进行电量低报警）；
    */

    /* VEH_LOW_ELECENGRY */
    if(notifi_inf && notifi_inf->info[GL20_NOTIFICATION_LOWELC])
    {
        low_elec = dbc_getsig(notifi_inf->info[GL20_NOTIFICATION_LOWELC])->hold_val;

        if(!low_elec)
        {
           return 0;
        }

        if(low_elec < 20)
        {
            if(!lowelec_notifi)
            {
                lowelec_notifi = 0x01; //标识发生了低电量事件
                ERROR( "low elec confirm,low_elec :%d ",low_elec);
         	    gl20_notification_save_realtm(VehicleParam_Notification_Reason_VEH_BATTERY_LOW_ALARM, cantime);
            }
        }
        else if(lowelec_notifi)
        {
             lowelec_notifi = 0;
        }
    }

   return 0;
}


/*蓄电池电压低报警*/
static int gl20_noti_Battlowvol_func(uint64_t  cantime)
{
    uint32_t Battvoltage = 0;
    uint32_t battvol_threshold = 0;
    static uint8_t Battlowvol_notifi = 0;
	static int lowvol_tick = 0;
    static int upvol_tick = 0;

    battvol_threshold = gl20_get_Lowvol_threshold(); //获取低电压阈值
    Battvoltage = get_workvol_vol();

    if(!battvol_threshold || !Battvoltage)
    {
        return -1;
    }

    /*kl30主电断开后, 此蓄电池电压值会接近于0，需要排除此情况*/
    if(!get_kl30_st())
    {
        DEBUG( "kl30 is unplugged  kl30_st :%d !!! ",  get_kl30_st());
        return -1;
    }
    
    if((Battvoltage < battvol_threshold) && (Battvoltage >= BATTLOW_VOL_MIN))
    {
         lowvol_tick ++;
		 upvol_tick = 0;
		 if((lowvol_tick >= 300) && (Battlowvol_notifi == 0))
		 {
		     Battlowvol_notifi = 1; //确认蓄电池电压低
             ERROR( "battery voltage is: %d mv, battvol_threshold :%d mv",Battvoltage,battvol_threshold);
		     ERROR( "battery low voltage is confirm ");
         	 gl20_notification_save_realtm(VehicleParam_Notification_Reason_BATTERY_LOW_VOLTAGE_WARNING, cantime);
		 }
    }
	else if((Battvoltage >= battvol_threshold + 1000)||(Battvoltage < BATTLOW_VOL_MIN))
	{
	   upvol_tick++;
	   lowvol_tick = 0;
       if(upvol_tick && Battlowvol_notifi)
       {
           Battlowvol_notifi  = 0; //清除标记
       }
	}
    return 0;
}


/*
车锁未锁提醒:
T-BOX在电源OFF：接收到信号CZC_CenCtrlBlkReqSrc==0x4||0x5代表
车辆发生遥控闭锁或蓝牙钥匙闭锁，T-BOX等待10s后读取车锁状态，
若存在任一车门未锁
*/
static int gl20_noti_vehicle_unlock_func(uint64_t  cantime)
{
    uint8_t lockctrl_cmd = 0;
    uint8_t lockctrl_cmdaux = 0;
    static uint8_t unlock_notifi = 0;
    unsigned door1lock_st = 0;
    unsigned door2lock_st = 0;
    static uint64_t lockcmd_times = 0;
    
    /* VEH UNLOCK */
    if(!notifi_inf || !notifi_inf->info[GL20_NOTIFICATION_UNLOCK] || !notifi_inf->Auxinfo[GL20_NOTIFICATION_UNLOCK]) 
    {
       return 0;
    }

    /*电源OFF状态*/
    if(gl20_data_get_power_st() != POWER_OFF)
    {
        if(unlock_notifi) unlock_notifi = 0;
        if(lockcmd_times) lockcmd_times = 0;
        return 0;
    }

    /*一个OFF周期只触发一次事件上报*/
    if(unlock_notifi)
    {
        return 0;
    }
    
    lockctrl_cmd = dbc_getsig(notifi_inf->info[GL20_NOTIFICATION_UNLOCK])->curr_val;
    lockctrl_cmdaux = dbc_getsig(notifi_inf->Auxinfo[GL20_NOTIFICATION_UNLOCK])->curr_val;
    if(lockctrl_cmd == 0x01 || lockctrl_cmdaux == 0x02)
    {
        lockcmd_times = lockcmd_times ? lockcmd_times : time_msec();
    }

    /*未发生落锁命令*/
    if(!lockcmd_times) 
    {
       return 0;
    }

    if(time_msec() <= (lockcmd_times + GL20_NOTIFI_UNLOCK_TIMEOUT))
    {
        door1lock_st = gl20_data_get_Door1Lock_st();  //检查主驾车锁状态
        door2lock_st = gl20_data_get_Door2Lock_st();  //检查副驾车锁状态
        if(door1lock_st == LOCK && door2lock_st == LOCK)
        {
            INFOR( "vehicle door is locked");
            lockcmd_times = 0;      //计时清零   
            return 0;
        }
    }
    else
    {
        lockcmd_times = 0;          //计时清零
        if(!unlock_notifi)          //一个OFF周期只触发一次事件上报
        {
            unlock_notifi = 0x01;   //标识发生了车锁未锁事件
            ERROR( "vehicle door unlock is confirm");
            gl20_notification_save_realtm(VehicleParam_Notification_Reason_UNLOCK, cantime);
        }
    }
    return 0;
}

static uint8_t get_ADAS_FRS_AEBS_ST(void)
{
    uint8_t tmp = 0;
    gl20_notifi_t* notifi_ptr = get_gl20_notifi_info();
    if(notifi_ptr && notifi_ptr->info[GL20_ADAS_FRS_AEBS_ST])
    {
       tmp = dbc_getsig(notifi_ptr->info[GL20_ADAS_FRS_AEBS_ST])->curr_val;
    }
    return tmp;
}
static uint8_t get_ADAS_FRS_AEBS_CWARNLEVEL(void)
{
    uint8_t tmp = 0;
    gl20_notifi_t* notifi_ptr = get_gl20_notifi_info();
    if(notifi_ptr && notifi_ptr->dribehchk_info[GL20_ADAS_FRS_AEBS_CWARNLEVEL])
    {
       tmp = dbc_getsig(notifi_ptr->dribehchk_info[GL20_ADAS_FRS_AEBS_CWARNLEVEL])->curr_val;
    }
    return tmp;
}

static uint64_t get_ADAS_FRS_AEBS_CWARNLEVEL_pduTime(void)
{
    uint64_t pdutime = 0;
    gl20_notifi_t* notifi_ptr = get_gl20_notifi_info();
    if(notifi_ptr && notifi_ptr->dribehchk_info[GL20_ADAS_FRS_AEBS_CWARNLEVEL])
    {
       pdutime = dbc_getsig(notifi_ptr->dribehchk_info[GL20_ADAS_FRS_AEBS_CWARNLEVEL])->message->time64;
    }
    return pdutime;
}

#if 1
/*行人碰撞报警*/
int gl20_noti_vehicle_pedestrian_collision(uint64_t  cantime)
{
    uint8_t autoEmcBrake = 0;
	uint8_t pdCrashWarn = 0;
	uint8_t sts = 0;
    uint64_t pdutime = 0;
	uint8_t aebsVaule = get_ADAS_FRS_AEBS_ST();	
	uint8_t cwarnLevelVaule = get_ADAS_FRS_AEBS_CWARNLEVEL();
	gl20_info_t* info = get_gl20_info();

	/*指针判空*/
	if(NULL == info)
	{
		return 0;
	}

	/*获取GL20_ADAS_FRS_AEBS_ST信号*/
	if (aebsVaule)
	{
		autoEmcBrake = info->drvbehaviour.collision_tbl[aebsVaule];
	}

	/*获取GL20_ADAS_FRS_AEBS_CWARNLEVEL信号*/
    if (cwarnLevelVaule)
	{
		pdCrashWarn = info->drvbehaviour.CWarnLlevel_tbl[cwarnLevelVaule];
        pdutime = get_ADAS_FRS_AEBS_CWARNLEVEL_pduTime();
	}
	
	sts = (autoEmcBrake != 0) && (pdCrashWarn != 0);
	//sts_lsat = ((FRS_AEBS_ST_Last != 0) && (AEBS_CWARNLEVEL_Last != 0));
	//if (!sts_lsat && sts)
    if((gl20_event_info[VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM - 1].status != GL20_EVENT_STRAT)
    && (gl20_event_info[VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM - 1].status != GL20_EVENT_SAVE_READY)
    && sts)
    {
    	gl20_event_info[VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM -1].status = GL20_EVENT_SAVE_READY;
		gl20_notification_save_realtm(VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM, cantime);
        INFOR("start event(%d) FRS_AEBS_CWarnLlevel trip!",VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM);
	}
    else if((gl20_event_info[VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM_END - 1].status == GL20_EVENT_STRAT)
    && (!sts) && (pdutime))
    {
        /**EVENT TRIP END***/
        gl20_notification_save_realtm(VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM_END, cantime);
        gl20_event_info[VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM_END -1].status = GL20_EVENT_SAVE_READY;
        INFOR("end event(%d) FRS_AEBS_CWarnLlevel trip!",VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM_END);
    }

    return 0;
}
#else
/*行人碰撞报警*/
int gl20_noti_vehicle_pedestrian_collision(uint64_t  cantime)
{
    uint8_t autoEmcBrake = 0;
	uint8_t pdCrashWarn = 0;
	uint8_t sts = 0;
	gl20_notifi_t* notifi_ptr = get_gl20_notifi_info();
	gl20_info_t* info = get_gl20_info();
	int32_t tmp;
    uint64_t pdutime = 0;

	/*指针判空*/
    if(!notifi_ptr || !notifi_ptr->info[GL20_ADAS_FRS_AEBS_ST]
				   || !notifi_ptr->endinfo[GL20_NOTIFICATION_UNLOCK]
				   || !notifi_ptr->endinfo[GL20_NOTIFICATION_UNLOCK]) 
    {
       return 0;
    }
	
	if (dbc_getsig(notifi_ptr->info[GL20_ADAS_FRS_AEBS_ST]))
	{
		tmp = dbc_getsig(notifi_ptr->info[GL20_ADAS_FRS_AEBS_ST])->curr_val;
		autoEmcBrake = info->drvbehaviour.collision_tbl[tmp];
	}
    if (dbc_getsig(notifi_ptr->dribehchk_info[GL20_ADAS_FRS_AEBS_CWARNLEVEL]))
	{
		tmp = dbc_getsig(notifi_ptr->dribehchk_info[GL20_ADAS_FRS_AEBS_CWARNLEVEL])->curr_val;
		pdCrashWarn = info->drvbehaviour.CWarnLlevel_tbl[tmp];
        pdutime = dbc_getsig(notifi_ptr->dribehchk_info[GL20_ADAS_FRS_AEBS_CWARNLEVEL])->message->time64;
	}
	sts = (autoEmcBrake != 0) && (pdCrashWarn != 0);
	//sts_lsat = ((FRS_AEBS_ST_Last != 0) && (AEBS_CWARNLEVEL_Last != 0));
	//if (!sts_lsat && sts)
    if((gl20_event_info[VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM - 1].status != GL20_EVENT_STRAT)
    && (gl20_event_info[VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM - 1].status != GL20_EVENT_SAVE_READY)
    && sts)
    {
    	gl20_event_info[VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM -1].status = GL20_EVENT_SAVE_READY;
		gl20_notification_save_realtm(VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM, cantime);
        INFOR("start event(%d) FRS_AEBS_CWarnLlevel trip!",VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM);
	}
    else if((gl20_event_info[VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM_END - 1].status == GL20_EVENT_STRAT)
    && (!sts) && (pdutime))
    {
        /**EVENT TRIP END***/
        gl20_notification_save_realtm(VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM_END, cantime);
        gl20_event_info[VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM_END -1].status = GL20_EVENT_SAVE_READY;
        INFOR("end event(%d) FRS_AEBS_CWarnLlevel trip!",VehicleParam_Notification_Reason_PEDESTRIAN_COLLISION_ALARM_END);
    }

    return 0;
}
#endif


int gl20_noti_vehicle_tire_pressure_alarm(uint64_t  cantime)
{
    int tyrenum = 0;
    int tyredata_index = 0;
    uint16_t sts = 0;
	static uint16_t sts_lsat = 0;
	gl20_info_t* info = get_gl20_info();
    int32_t tmp;

	/*指针判空*/
	if(NULL == info)
	{
		return 0;
	}
	
    tyrenum = info->tpmsdata.tyrenum;
    for(int i = 0;i < tyrenum;i++)
    {
        tyredata_index = i * GL20_VEHICLE_TIER_CNT;
        if (info->tpmsdata.info[GL20_TPMSDATA_tirepresswarn + tyredata_index])
        {
            tmp = dbc_getsig(info->tpmsdata.info[GL20_TPMSDATA_tirepresswarn + tyredata_index])->curr_val;
			tmp =  (tmp == 0x1 || tmp == 0x2) ? 1 : 0;
            sts |= (tmp << i);

		}


	}

	/*sts_lsat = 0，sts = 1，当前*/
    if ((sts > 0)&&  (sts_lsat != (sts|sts_lsat)))  
	{
        gl20_notification_save_realtm(VehicleParam_Notification_Reason_TIRE_PRESSURE_ALARM, cantime);
	}
	else if (!sts && sts_lsat )
	{
        gl20_notification_save_realtm(VehicleParam_Notification_Reason_TIRE_PRESSURE_ALARM_END, cantime);
	}
    sts_lsat = sts;
	return 0;
}

//被盗报警
int gl20_noti_vehicle_theft(uint64_t  cantime)
{
    uint8_t theft_val = 0;
    static uint8_t theft_notifi = 0;

    /* theft_val */
    if (notifi_inf && notifi_inf->info[GL20_NOTIFICATION_THEFT])
    {
        theft_val = dbc_getsig(notifi_inf->info[GL20_NOTIFICATION_THEFT])->hold_val;

        if(theft_val == 4 )
        {
            if(!theft_notifi && !get_kl15_st())
            {
                theft_notifi = 0x01; //标识发生了防盗报警
                ERROR( "oil low confirm,theft_val :%d ",theft_val);
         	    gl20_notification_save_realtm(VehicleParam_Notification_Reason_THEFT, cantime);
            }
        }
        else if(theft_notifi)
        {
             theft_notifi = 0;
        }
    }
    return 0;
}

//LDW功能状态,（当功能开关从开启->关闭状态,触发LDW功能状态告警）
int gl20_noti_vehicle_LDW(uint64_t  cantime)
{
    uint8_t ldw_val = 0;
    static uint8_t ldw_val_last = 0;

    /* ldw_val */
    if (notifi_inf && notifi_inf->info[GL20_LDW_TURN_OFF])
    {
        ldw_val = dbc_getsig(notifi_inf->info[GL20_LDW_TURN_OFF])->hold_val;
        if(ldw_val == 0 && ldw_val_last == 1)
        {
            ERROR( "ldw_val confirm,ldw_val :%d ",ldw_val);
            gl20_notification_save_realtm(VehicleParam_Notification_Reason_LDW_TURN_OFF, cantime);
        }
        ldw_val_last = ldw_val;
    }
    return 0;
}

//DMS功能状态（当功能开关从开启->关闭状态,触发DMS功能状态告警）
int gl20_noti_vehicle_DMS(uint64_t  cantime)
{
    uint8_t fatigue_val = 0;
    static uint8_t fatigue_val_last = 0;
    uint8_t danger_val = 0;
    static uint8_t danger_val_last = 0;

    if (notifi_inf && notifi_inf->info[GL20_DMS_TURN_OFF])
    {
        fatigue_val = dbc_getsig(notifi_inf->info[GL20_DMS_TURN_OFF])->hold_val;

        if(fatigue_val == 1 && fatigue_val_last == 2)
        {
            ERROR( "fatigue_val confirm,ldw_val :%d ",fatigue_val);
            gl20_notification_save_realtm(VehicleParam_Notification_Reason_DMS_TURN_OFF, cantime);
        }
        fatigue_val_last = fatigue_val;
    }

    if (notifi_inf && notifi_inf->Auxinfo[GL20_DMS_TURN_OFF])
    {
        danger_val = dbc_getsig(notifi_inf->Auxinfo[GL20_DMS_TURN_OFF])->hold_val;

        if(danger_val == 1 && danger_val_last == 2)
        {
            ERROR( "danger_val confirm,ldw_val :%d ",danger_val);
            gl20_notification_save_realtm(VehicleParam_Notification_Reason_DMS_TURN_OFF, cantime);
        }
        danger_val_last = danger_val;
    }

    return 0;
}

//电池脱落告警
int gl20_noti_vehicle_battery(uint64_t  cantime)
{
    uint8_t battery_val = 0;
    static uint8_t battery_notifi = 0;
    static uint8_t kl15_st_last = 0;
    static bool kl15_loop = true;
    if(!get_kl15_st() && kl15_st_last)
    {
        kl15_loop = true;
    }
    /* battery_val */
    if(notifi_inf && notifi_inf->info[GL20_NOTIFICATION_BATTERY])
    {
        battery_val = dbc_getsig(notifi_inf->info[GL20_NOTIFICATION_BATTERY])->hold_val;

        if((battery_val == 1))
        {
            if(!battery_notifi  && kl15_loop)
            {
                kl15_loop = false;
                battery_notifi = 0x01; //标识电池脱落告警
                ERROR( "oil low confirm,battery_val :%d ",battery_val);
         	    gl20_notification_save_realtm(VehicleParam_Notification_Reason_BATTERY_FALL_OFF, cantime);
            }
        }
        else if(battery_notifi)
        {
            battery_notifi = 0;
        }
    }
    kl15_st_last = get_kl15_st();
    return 0;
}

static void gl20_notifi_data_multi_fun(uint64_t stime)
{
    // 驾驶行为(ve21)
    unsigned func_en = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_DRI_BEHVIOR,&func_en,sizeof(func_en));
    if(func_en == DRI_BEHVIOR_LR0X)
    {
        gl20_noti_accelerate(0);
        gl20_noti_decelerate(0);
    }
    else if(func_en == DRI_BEHVIOR_N72)
    {
        inst_get_status_RapdidlyAccelerate_N72(stime);
        inst_get_status_SharpBend_N72(stime);
        inst_get_status_CoastinNeutral_N72(stime);
    }
    gl20_noti_lowoli_func(stime);
    gl20_noti_lowpower_func(stime);
    gl20_noti_vehicle_unlock_func(stime);
}

static int gl20_notifi_data_parse_surfix(gl20_notifi_t *notinf, int sigid, const char *sfx)
{
    unsigned int gltype, glindex;
    int ret = 0;

    assert(sigid >= 0 && sfx != NULL);

    if (2 != sscanf(sfx, "N%1x%3x", &gltype, &glindex))
    {
       // ret = 0;
    }
	else
    {
        switch (gltype)
        {
            case GL20_DATA_NOTIFICATION_INFO:
				if (glindex >= GL20_MAX_NOTIFICATION_INFO)
				{
				    ERROR("notification info over %d! ", glindex);
                    break;
				}
				notinf->info[glindex] = sigid;
            break;
                
            case GL20_DATA_DRIBEH_CHK_INFO:
                if (glindex >= GL20_MAX_DRIBEH_CHK_INFO)
				{
				    ERROR("dribeh info over %d! ", glindex);
                    break;
				}
				notinf->dribehchk_info[glindex] = sigid;
            break;

            case GL20_DATA_NOTIFICATION_AUXINFO:
                if (glindex >= GL20_MAX_NOTIFICATION_INFO)
                {
                    ERROR("notification info  %d! ", glindex);
                    break;
                }
                notinf->Auxinfo[glindex] = sigid;
            break;
            case GL20_DATA_NOTIFICATION_ENDINFO:
                if (glindex >= GL20_MAX_NOTIFICATION_INFO)
                {
                    ERROR("notification info  %d! ", glindex);
                    break;
                }
                notinf->endinfo[glindex] = sigid;
            break;
        }
        ret = 5;
    }
    return ret | CFG_DBC_MSG_USE_FLAG;
}



/* ------------------CAN callback------------------- */
static void
cancb_notifi_data(unsigned event, long arg1, long arg2)
{
    
    if (event == CANEV_DATA)
    {
      
    }
    else if (event == CANEV_ACTIVE)
    {
        canact = 1;
        INFOR("CAN is active");
    }
    else if (event == CANEV_DEACTIVE)
    {
        canact = 0;
        memset(notifi_reason, 0x0, sizeof(notifi_reason));
        if (get_kl15_st())
            gl20_notification_save_realtm(VehicleParam_Notification_Reason_CAN_NO_DATA, 0);
        INFOR("CAN is deactive");
    }
    else
    {
        //do nothing
    }
    return;
}
DECLARE_CANCB(notifi_data);


static int get_notifi_reason(gl20_notifi_t *inf, int id)
{
    uint8_t i = 0,reason = 0;
    
    for (i = 0; i < GL20_MAX_NOTIFICATION_INFO; i++)
    {
        if ((inf->info[i] && inf->info[i] == id)  //匹配通道值
        || (inf->Auxinfo[i] && inf->Auxinfo[i]  == id)
        || (inf->endinfo[i] && inf->endinfo[i]  == id))
        {
            reason = i + 1;
			break;
        }
    }
    return reason;
}

/*GNSS 模块发生故障报警*/
static int gl20_noti_tbox_gnss_modulErr_func(uint64_t cantime)
{
    uint32_t status = 0;
	static uint8_t demolished_flag = 0;
	static int demolished_lowtick = 0;
	//static int demolished_uptick = 0;
    param_get_by_id_u32(PARA_CFG_GPS_MODULE_STATE,&status);

    if(status)
    {
         demolished_lowtick ++;
		 //demolished_uptick = 0;
		 if((demolished_lowtick >= 10) && (demolished_flag == 0))
		 {
		     demolished_flag = 1; //确认open
		     ERROR( "gnss module error is confirm ");
         	 gl20_notification_save_realtm(VehicleParam_Notification_Reason_GNSS_MODULE_ERR, cantime);
		 }
    }
	else if((gl20_event_info[VehicleParam_Notification_Reason_GNSS_MODULE_ERR_END - 1].status == GL20_EVENT_STRAT))
    {
        demolished_lowtick = 0;
        demolished_flag = 0;
        gl20_notification_save_realtm(VehicleParam_Notification_Reason_GNSS_MODULE_ERR_END, cantime);
        gl20_event_info[VehicleParam_Notification_Reason_GNSS_MODULE_ERR_END - 1].status = GL20_EVENT_SAVE_READY;
        INFOR("gnss module error end event(%d) trip!",VehicleParam_Notification_Reason_GNSS_MODULE_ERR_END); 
    }

    return 0;
}
typedef enum __ANT_ST_TYPE
{
    ANT_ST_NORMAL= 0,
    ANT_ST_UNKNOWN,
    ANT_ST_SHORT,
    ANT_ST_OPEN,
    ANT_ST_MAX,
}ANT_ST_TYPE;
/*GNSS 天线未接或被剪断*/
static int gl20_noti_tbox_gnss_AntOpen_func(uint64_t cantime)
{
    uint32_t status = 0;
	static uint8_t demolished_flag = 0;
	static int demolished_lowtick = 0;
	static int demolished_uptick = 0;
    status = get_gpsant_st();

    if(status == ANT_ST_OPEN)
    {
         demolished_lowtick ++;
		 demolished_uptick = 0;
		 if((demolished_lowtick >= 10) && (demolished_flag == 0))
		 {
		     demolished_flag = 1; //确认open
		     ERROR( "gnss ant open is confirm ");
         	 gl20_notification_save_realtm(VehicleParam_Notification_Reason_GNSS_ANTENNA_NOT_CONNECTED_OR_CUT_OFF, cantime);
		 }
    }
	else 
	{
    	 demolished_uptick++;
    	 demolished_lowtick = 0;
         if((demolished_uptick > 5) && demolished_flag)
         {
             demolished_flag  = 0; //清除标记
         }
	}
    return 0;
}
/*GNSS 天线短路*/
static int gl20_noti_tbox_gnss_AntShort_func(uint64_t cantime)
{
    uint32_t status = 0;
	static uint8_t demolished_flag = 0;
	static int demolished_lowtick = 0;
	static int demolished_uptick = 0;
    status = get_gpsant_st();

    if(status == ANT_ST_SHORT)
    {
         demolished_lowtick ++;
		 demolished_uptick = 0;
		 if((demolished_lowtick >= 10) && (demolished_flag == 0))
		 {
		     demolished_flag = 1; //确认open
		     ERROR( "gnss ant short is confirm ");
         	 gl20_notification_save_realtm(VehicleParam_Notification_Reason_GNSS_ANTENNA_SHORT_CIRCUIT, cantime);
		 }
    }
	else 
	{
    	 demolished_uptick++;
    	 demolished_lowtick = 0;
         if((demolished_uptick > 5) && demolished_flag)
         {
             demolished_flag  = 0; //清除标记
         }
	}
    return 0;
}
#if 0
/*终端主电源欠压报警*/
static int gl20_noti_tbox_under_voltage_func(uint64_t cantime)
{
   uint32_t Battvoltage = 0;
    uint32_t battvol_threshold = 0;
    static uint8_t Battlowvol_notifi = 0;
	static int lowvol_tick = 0;
    static int upvol_tick = 0;
    // if (get_funconfig_value(FUNC_SYS_VOLTAGE) == SYS_VOLTAGE_12V) battvol_threshold = UNDER_VOLTAGE_12V_MIN; //获取低电压阈值
    // else if (get_funconfig_value(FUNC_SYS_VOLTAGE) == SYS_VOLTAGE_24V) battvol_threshold = UNDER_VOLTAGE_24V_MIN; //获取低电压阈值
    battvol_threshold = gl20_get_Lowvol_threshold(); //获取低电压阈值
    Battvoltage = get_workvol_vol();

    if(!battvol_threshold || !Battvoltage)
    {
        return -1;
    }

    /*kl30主电断开后, 此蓄电池电压值会接近于0，需要排除此情况*/
    if(!get_kl30_st())
    {
        DEBUG( "kl30 is unplugged  kl30_st :%d !!! ",  get_kl30_st());
        return -1;
    }
    
    if(Battvoltage < battvol_threshold)
    {
         lowvol_tick ++;
		 upvol_tick = 0;
		 if((lowvol_tick >= 10) && (Battlowvol_notifi == 0))
		 {
		     Battlowvol_notifi = 1; //确认蓄电池电压低
             ERROR( "battery voltage is: %d mv, battvol_threshold :%d mv",Battvoltage,battvol_threshold);
		     ERROR( "battery low voltage is confirm ");
         	 gl20_notification_save_realtm(VehicleParam_Notification_Reason_TBOX_MAIN_POWER_SUPPLY_UNDER_VOLTAGE, cantime);
		 }
    }
	else if(Battvoltage >= battvol_threshold + 1000)
	{
	   upvol_tick++;
	   lowvol_tick = 0;
       if(upvol_tick && Battlowvol_notifi)
       {
           Battlowvol_notifi  = 0; //清除标记
       }
	}
    return 0;
}
#endif
/*终端主电源掉电报警*/
static int gl20_noti_tbox_undervoltage_func(uint64_t cantime)
{
    uint32_t voltage = 0;
	static uint8_t demolished_flag = 0;
	static int demolished_lowtick = 0;
	static int demolished_uptick = 0;
    voltage = get_workvol_vol();

    if(!get_kl30_st() && (voltage <= 5*1000))
    {
         demolished_lowtick ++;
		 demolished_uptick = 0;
		 if((demolished_lowtick >= 10) && (demolished_flag == 0))
         {
             ERROR( "voltage is low : %d mv",voltage);
             demolished_flag = 1; //确认已被拔出
		     ERROR( "no tbox is confirm ");
         	 gl20_notification_save_realtm(VehicleParam_Notification_Reason_TBOX_MAIN_POWER_SUPPLY_UNDERVOLTAGE, cantime);
		 }
    }
	else if(voltage >= 8*1000)
	{
    	 demolished_uptick++;
    	 demolished_lowtick = 0;
         if(demolished_uptick && demolished_flag)
         {
             demolished_flag  = 0; //清除标记
         }
	}
    return 0;
}


/* ------------------DBC callback------------------- */

DECLARE_DBCFLAG(gl20_notifi);
DECLARE_DBCFLAG(gl20_notifi_end);
static int
dbccb_notifi_data(int event, long arg1, long arg2)
{
    static gl20_notifi_t *notifi_rld = NULL;
    int ret = 0, i = 0;
    //uint8_t flag = 0;
    static uint64_t check_time = 0;
    static uint64_t vol_check_time = 0;

    switch (event)
    {
        case DBC_EVENT_RELOAD:
        {
             gl20_notifi_t *next;
             notifi_rld = notifi_inf == NULL ? notifi_infmem : notifi_inf->next;
             next = notifi_rld->next;
             memset(notifi_rld, 0, sizeof(gl20_notifi_t));
             notifi_rld->next = next;
             break;
        }

        case DBC_EVENT_SURFIX:

            if(notifi_rld)
            {
              ret = gl20_notifi_data_parse_surfix(notifi_rld, (int)arg1, (const char *)arg2);
            }
            break;
            
        case DBC_EVENT_DEFINE:
            if (notifi_rld)
            {
                //INFOR("GL20 module recv DBCEV_DEFINE event");
                //gl20_data_parse_define(trigger_rld, (const char *)arg1);
            }
            break;
     
        case DBC_EVENT_FINISHED:
            if (arg1 == 0)
            {
                if (notifi_rld)
                {
                    notifi_inf = notifi_rld;
                    gl20_notification_clear_report();
                    notifi_rld = NULL;
                    for (i = 0; i < GL20_MAX_NOTIFICATION_INFO; i++)
                    {
                        if (i == GL20_NOTIFICATION_THEFT
                        || i == GL20_NOTIFICATION_BATTERY
                        || i == GL20_NOTIFICATION_LOWOIL
                        || i == GL20_NOTIFICATION_LOWELC
                        || i == GL20_NOTIFICATION_UNLOCK
                        || i == GL20_LDW_TURN_OFF
                        || i == GL20_DMS_TURN_OFF
                        || i == GL20_ADAS_FRS_AEBS_CWARNLEVEL) /*过滤,此类信号不参与触发*/
                        {
                            continue;
                        }

                        if (notifi_inf->info[i] )   //添加通道
                        {
                            dbc_setflag(notifi_inf->info[i], DBC_FLAG(gl20_notifi));
                        }
                        
                        if(notifi_inf->Auxinfo[i])  //添加辅助通道
                        {
                            dbc_setflag(notifi_inf->Auxinfo[i], DBC_FLAG(gl20_notifi));
                        }
                        if(notifi_inf->endinfo[i])  //添加结束通道
                        {
                            dbc_setflag(notifi_inf->endinfo[i], DBC_FLAG(gl20_notifi_end));
                        }
                    }				
                }
                INFOR("Notification module recv DBC_EVENT_FINISHED event");
            }
            break;

        case DBC_EVENT_UPDATE:
            {
                const dbcsig_t *sig;
                uint8_t reason = 0;
                if (notifi_inf && dbc_tstflag((int)arg1, DBC_FLAG(gl20_notifi), 0))
                {
                    sig = dbc_getsig((int)arg1);

                    DEBUG("START:name: %s, last_val= %lf,hold_val= %lf",sig->name, sig->last_val,sig->hold_val);
                    if ((sig->last_val == 0) && (sig->hold_val != 0))
                    {
                        // if(gl20_event_info[reason-1].status != GL20_EVENT_STRAT)
                         {
                        notifi_flag = 1;
                        reason = get_notifi_reason(notifi_inf, (int)arg1); 
                        notifi_reason[reason] = 1;  //记录发生事件
                        ERROR("Notification happened!!!, REASON = %d",reason);
                         }
                    }
                    else
                    {/*Clean event status*/
                    }
                    if (reason == VehicleParam_Notification_Reason_FATIGUE_WARNING_STATUS)
                    {
                        FATIGUE_WARNING_STATU_intVal = sig->hold_val;
                    }
                }
                else if (notifi_inf && dbc_tstflag((int)arg1, DBC_FLAG(gl20_notifi_end), 0))
                {
                    sig = dbc_getsig((int)arg1);
                    DEBUG("END:name: %s, last_val= %lf,hold_val= %lf",sig->name, sig->last_val,sig->hold_val);
                    if ((sig->last_val != 0) && (sig->hold_val == 0))
                    {
                         {
                            notifi_flag = 1;
                            reason = get_notifi_reason(notifi_inf, (int)arg1);     
                            notifi_reason[reason] = 1;  //记录结束事件
                            ERROR("Notification end event!!!, REASON = %d",reason);
                         }
                    }
                }
				// 驾驶行为
                inst_get_status_TurnWithoutTurnSignal(0);
                inst_get_status_RapdidlyAccelerate(0);
                inst_get_status_SharpBend(0);
                inst_get_status_CoastinNeutral(0);
                gl20_noti_vehicle_pedestrian_collision(0);
                gl20_noti_vehicle_tire_pressure_alarm(0);
                gl20_noti_vehicle_theft(0);
                gl20_noti_vehicle_battery(0);
                gl20_noti_vehicle_LDW(0);
                gl20_noti_vehicle_DMS(0);
                break;
            }

        case DBC_EVENT_CANTAG: //p1:uptime(uint64_t*)
            {
                static uint64_t s_time = 0;
                uint64_t current_time;
                int i = 0;
                current_time = *((uint64_t *)arg1);
                if (0 == s_time)
                {
                    s_time = current_time;
                    INFOR("s_time is 0,get uptime:%" PRIu64, s_time);
                }

                cantag_times = current_time;
                if(notifi_inf && (current_time - check_time ) >= 100)
                {
                    check_time = current_time;
                    gl20_noti_tbox_demolished_func(check_time);
                    // gl20_noti_Battlowvol_func(check_time);
                    gl20_noti_tbox_gnss_modulErr_func(check_time);		
                    gl20_noti_tbox_gnss_AntOpen_func(check_time);		
                    gl20_noti_tbox_gnss_AntShort_func(check_time);
                    gl20_noti_tbox_undervoltage_func(check_time);
                }

                if(notifi_inf && (current_time - vol_check_time ) >= 1000)
                {
                    vol_check_time = current_time;
                    gl20_noti_Battlowvol_func(vol_check_time);
                }

                if (canact && notifi_inf && ((current_time - s_time) >= 1000)) //1000ms
                {
                    s_time = current_time;
                    /* save data */
                    static unsigned cnt_end = 0;
                    cnt_end++;
                    if((notifi_flag) || (cnt_end >= 10))
                    {
                        for(i = 1; i < Notification_Reason_MAX; i++)
                        {
                            if(notifi_reason[i])
                            {
                                notifi_reason[i] = 0;  //1s内只产生1次事件通知，可产生多种事件通知
                                gl20_notification_save_realtm(i, s_time);
                            }
                            else if(cnt_end >= 10)
                            {
                                /*10s 轮训检查一次结束事件，防止重启或者刚上电未上报成功*/
                                gl20_event_info_check_end_event(i,notifi_reason,notifi_inf, s_time);    
                            }
                        }
                        if(cnt_end >= 10)cnt_end = 0;
                        notifi_flag = 0;
                    }
                    
                    gl20_notifi_data_multi_fun(s_time);
                }
            }
            break;
        default:
            break;
    }
    return ret;
}
DECLARE_DBCCB(notifi_data);


/* set suspend shell CMD */

static int
shcmd_gl20_notifi_test(unsigned argc, const char **argv)
{
     uint16_t reason;
     sh_print("set gl20_suspend cmd\n");
     if (argc != 1)
     {
         sh_leave(-1, " argument number (%u) fail\n",argc);
     }
     
     if (sscanf(argv[0], "%hu", &reason) != 1)
     {
         sh_leave(-2, "Invalid argument '%s'\n", argv[0]);
     }
     gl20_notification_save_realtm(reason,0);
     sh_print("set reason:%d\n",reason);
     sh_leave(0);
}

DECLARE_SHCMD(gl20_notifi_test,
        "set notification",
        "Usage:notification\n"
        "<gl20 notification\n");
