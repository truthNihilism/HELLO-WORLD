#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#include <inttypes.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include "error.h"
#include "log.h"
#include "protocol.h"
#include "shell.h"
#include "param.h"
#include "systime.h"
#include "emmc.h"
#include "file.h"
#include <pthread.h>
#include <unistd.h>
#include "rtc.h"
#include "list.h"
#include "dbc.h"
#include "can.h"
#include "init.h"
#include "gl20_prot.h"
#include "gl20_configpar.h"
#include "status.h"
#include "gl20_data.h"
#include "gl_fun_config.h"
#include "gl20_data_notifi.h"
#include "vehicle_travel_data.h"

gl20_minute_data_st minute_data = {0};
gl20_travel_data_st current_minute_data = {0};
static uint64_t last_charge_capacity = 0;

DECLARE_DBCFLAG(gl20_travel_data);

gl20_travel_data_st*  get_gl20_minute_trip_data_info(void)
{
     return &current_minute_data;
}

int gl20_travel_data_allow_flag(void)
{
	if((gl20_data_get_ptready()) || (gl20_data_get_engspeed() > ENGSPEED_RUNNING_VALUE))
	{
		return 1;
	}

	return 0;
}

unsigned gl20_data_travel_engspeed(gl20_info_t *gl20_inf)
{  
	unsigned tmp = 0;
    if(!gl20_inf)return 0;
    if(gl20_inf->travel.info[MIN_TRAVEL_ENGINE_SPEED])
    {
        tmp = (unsigned)dbc_getsig(gl20_inf->travel.info[MIN_TRAVEL_ENGINE_SPEED])->curr_val;
    }
    
    return tmp;
}

#if 0
/*******************************************************************************
 * @brief 		get_PMSBrakeSwtich_signal
 * @function    A5001  
 * @author      Dev@wind
 * @date        2024-03-20-09-23-36
 * @param       void
*******************************************************************************/
uint32_t get_signal_PMS_BrakeSwitch(gl20_info_t *gl20_inf_ptr)
{
    return dbc_getsig(gl20_inf_ptr->drvbehaviour.info[GL20_DRVBEHAVIOUR_IFBRAKEPED])->curr_val;   
}


/*******************************************************************************
 * @brief 		get_signal_DHUHROdometer
 * @function    A2017  
 * @author      Dev@wind
 * @date        2024-03-20-09-23-36
 * @param       void
*******************************************************************************/
uint32_t get_signal_DHU_HR_Odometer(gl20_info_t *gl20_inf_ptr)
{
    return dbc_getsig(gl20_inf_ptr->mainten.info[GL20_MAINTENANCE_ODO])->curr_val * 10;   
}

/*******************************************************************************
 * @brief 		get_signal_DHUHROdometer
 * @function    V0000  
 * @author      Dev@wind
 * @date        2024-03-20-09-23-36
 * @param       void
*******************************************************************************/
uint32_t get_signal_PMS_WheelBasedVehSpd(gl20_info_t *gl20_inf_ptr)
{
    return dbc_getsig(gl20_inf_ptr->vehicle.info[GL20_VINF_SPEED])->curr_val * 100;   
}

/*******************************************************************************
 * @brief 		get_signal_DHUHROdometer
 * @function    V0000  
 * @author      Dev@wind
 * @date        2024-03-20-09-23-36
 * @param       void
*******************************************************************************/
#endif


void gl20_minute_trip_data_clear(void)
{
	memset(&minute_data,0,sizeof(gl20_minute_data_st));
	minute_data.rptReason = MINUTE_DATA;
	last_charge_capacity = 0;
	return ;
}
int gl20_minute_status_data_init(void)
{
    gl20_minute_trip_data_clear();
    return 0;
}
uint32_t gl20_zero_report(void)
{
	RTCTIME time;
	static uint8_t lastday = 0;
	static uint8_t lastVue = 0;
	//uint8_t flag = 0;
//	tmp = gl20_data_get_ptready();
	tm_get_abstime(&time);
	DEBUG("INTEST:day:hour:min:sec %u:%u :%u :%u",time.mday,time.hour,time.min,time.sec);
	//GL20_DAT_LOCK();
	if (  time.hour == 0x0 
		&& time.min == 0x0  
//		&& time.sec == 0x0
		&& time.mday != lastday)
	{
		/*零点上报*/	
		minute_data.rptReason = ZERO_REPORT;
		lastday = time.mday ;	
		INFOR("ZERO_REPORT");
		return 1;
	}
	DEBUG("ACC_OFF_REPORT :%d,%u",lastVue,gl20_travel_data_allow_flag());

	if(gl20_travel_data_allow_flag())
	{
		lastVue = 1;
	}
	else if(lastVue == 1 )
	{
		minute_data.rptReason = ACC_OFF;
		INFOR("ACC_OFF_REPORT");
		lastVue = 0;
		return 1;
	}

	//GL20_DAT_UNLOCK();
	return 0;
}

void gl20_minute_trip_data_calculation(gl20_info_t *inf, TRAVEL_MSG_TYPE type,uint64_t current_time)
{

    if(!inf)
    {
         return ;
    }
	uint8_t   veh_st = 0;

	if(gl20_travel_data_allow_flag())
	{
		veh_st = 1;
	}

	double val = dbc_getsig(inf->travel.info[type])->curr_val; //取得当前信号值
    uint64_t tm_times = current_time;

	//INFOR("Entry gl20_minute_trip_data_calculation! type = %d,val = %lf",type,val);
	
    /*vehicle_speed reltead */
    if(inf->travel.info[MIN_TRAVEL_VEHICLE_SPEED])
    {
		val = dbc_getsig(inf->travel.info[MIN_TRAVEL_VEHICLE_SPEED])->curr_val; //取得当前信号值
        /*计算最大车速*/
		if(val > minute_data.vehSpeedmax)
		{
			minute_data.vehSpeedmax = val;
		}

		if(veh_st)
		{
			/*计算非怠速运转时长*/
			if(val < VEHSPEED_IDLE_VALUE)  //speed < 3
			{
				/*计算此次累积怠速时长*/
				if(minute_data.noidleSpeed_St)
				{
					minute_data.noidleSpeed_St = 0;
					if(tm_times < minute_data.noidleSpeedStartTime) minute_data.noidleSpeedStartTime = tm_times;
					minute_data.noidleSpeedTimesum += tm_times - minute_data.noidleSpeedStartTime;
					DEBUG("minute_data.noidleSpeedTimesum = %u",minute_data.noidleSpeedTimesum);
					minute_data.noidleSpeedStartTime = 0;
				}
				/*怠速开始：置怠速油耗开始标志*/
				if(!minute_data.idleFuelUsed_Flag)
				{
					minute_data.idleFuelUsed_Flag = 1;/*油耗：怠速开始标志*/
					if (inf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])
					{
						/*取怠速开始时候的油耗值*/
						minute_data.idleFuelUsed_Start = dbc_getsig(inf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])->curr_val*1000;
					}
				}
				/*怠速开始：置怠速电耗开始标志*/
				if(!minute_data.idleBattTotalDischgEny_Flag)
				{
					minute_data.idleBattTotalDischgEny_Flag = 1;
					if (inf->elevehicle.info[GL20_ELEVEHICLE_BATTTOTALDISENY])
					{
						minute_data.idleBattTotalDischgEny_Start = dbc_getsig(inf->elevehicle.info[GL20_ELEVEHICLE_BATTTOTALDISENY])->curr_val*1000;
					}
				}
			}
			else 
			{
				/*计算此次累积非怠速时长*/
				if(!minute_data.noidleSpeed_St)
				{
					minute_data.noidleSpeed_St = 1;
					minute_data.noidleSpeedStartTime = tm_times;
				}

				if(!minute_data.runFuelUsed_Start)
				{
					if (inf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])
					{
						minute_data.runFuelUsed_Start = dbc_getsig(inf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])->curr_val*1000;
					}
				}
				if(!minute_data.runBattTotalDischgEny_Start)
				{
					if (inf->elevehicle.info[GL20_ELEVEHICLE_BATTTOTALDISENY])
					{
						minute_data.runBattTotalDischgEny_Start = dbc_getsig(inf->elevehicle.info[GL20_ELEVEHICLE_BATTTOTALDISENY])->curr_val*1000;
					}
				}
				/*怠速结束:清怠速油耗标志*/
				if(minute_data.idleFuelUsed_Flag)
				{
					unsigned long long FuelUsed_total = 0; //取得当前信号值;
					if (inf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])
					{
						FuelUsed_total = dbc_getsig(inf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])->curr_val*1000;
						minute_data.idleFuelUsedSum += FuelUsed_total - minute_data.idleFuelUsed_Start;
						minute_data.idleFuelUsed_Start = 0;
					}
					minute_data.idleFuelUsed_Flag = 0; /*怠速油耗开始标志清零*/
				}
				/*怠速结束:清怠速电耗标志*/
				if(minute_data.idleBattTotalDischgEny_Flag)
				{
					unsigned long long BattTotalDischgEny_total = 0; //取得当前信号值;
					if (inf->elevehicle.info[GL20_ELEVEHICLE_BATTTOTALDISENY])
					{
						BattTotalDischgEny_total = dbc_getsig(inf->elevehicle.info[GL20_ELEVEHICLE_BATTTOTALDISENY])->curr_val*1000;
						minute_data.idleBattTotalDischgEnySum += BattTotalDischgEny_total - minute_data.idleBattTotalDischgEny_Start;
						minute_data.idleBattTotalDischgEny_Start = 0;
					}
					minute_data.idleBattTotalDischgEny_Flag = 0;
				}
		
			}
		}
		else 
		{
		    #if 0
			/*计算此次累积非怠速时长*/
			if(!minute_data.idleSpeed_St)
			{
				minute_data.idleSpeed_St = 1;
				minute_data.idleSpeedStartTime = tm_times;
			}
			#endif

			if(!minute_data.runFuelUsed_Start)
			{
				if (inf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])
				{
					minute_data.runFuelUsed_Start = dbc_getsig(inf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])->curr_val*1000;
				}
			}

			if(!minute_data.runBattTotalDischgEny_Start)
			{
				if (inf->elevehicle.info[GL20_ELEVEHICLE_BATTTOTALDISENY])
				{
					minute_data.runBattTotalDischgEny_Start = dbc_getsig(inf->elevehicle.info[GL20_ELEVEHICLE_BATTTOTALDISENY])->curr_val*1000;
				}
			}
	
			minute_data.noidleSpeedStartTime = tm_times;
			minute_data.idleFuelUsed_Flag = 0;
			minute_data.idleBattTotalDischgEny_Flag = 0;
			minute_data.noidleSpeed_St = 0;
		}
    }
	
	/*engine_speed reltead */
	if(inf->travel.info[MIN_TRAVEL_ENGINE_SPEED])
	{
		val = dbc_getsig(inf->travel.info[MIN_TRAVEL_ENGINE_SPEED])->curr_val; //取得当前信号值
		//if(veh_st)
		{
			/*engine_speed_max*/
			if(val > minute_data.engSpeedMax)
			{
				minute_data.engSpeedMax = val;
			}
			
			/*engine running total times*/
			if(val >= ENGSPEED_RUNNING_VALUE)   //EMS_EngSpeed >= 200 p/min
			{
			    if(!minute_data.engRunSt)
			    {
				minute_data.engRunSt = 1;
				minute_data.engRunStartimes = tm_times;
			    }
			}
			else 
			{
				if(minute_data.engRunSt)
				{
					minute_data.engRunSt = 0;
					if(tm_times > minute_data.engRunStartimes)
					minute_data.engRuntimessum += (tm_times - minute_data.engRunStartimes);
					minute_data.engRunStartimes = 0;
				}
			}
		}
	}
	
	/*engine_econspeed reltead */
	if(inf->travel.info[MIN_TRAVEL_ECONOMIC_SPEED_DURATION])
	{
		val = dbc_getsig(inf->travel.info[MIN_TRAVEL_ECONOMIC_SPEED_DURATION])->curr_val; //取得当前信号值
		if(val == ENGINE_SPEED_NO_ECO)   //当1100≥转速物理值≥1400转/min ,不经济时
		{
			/*计算此次经济转速时长*/
		    if(minute_data.econengSt)
			{
			    minute_data.econengSt = 0;
				if(tm_times > minute_data.econengStartimes) 
		    	minute_data.econengtimesSum += (tm_times - minute_data.econengStartimes);
				DEBUG("minute_data.econengtimesSum = %lf",minute_data.econengtimesSum);
				minute_data.econengStartimes = 0;
		    }
		}
		else 
		{
		    if(!minute_data.econengSt)
			{
			    minute_data.econengSt = 1;
            	minute_data.econengStartimes = tm_times;
			}
		}
	}
	/*break reltead */
	if(inf->travel.info[MIN_TRAVEL_BRAKING])
    {
		val = dbc_getsig(inf->travel.info[MIN_TRAVEL_BRAKING])->curr_val; //取得当前信号值
         double vehodo = gl20_data_get_vehicle_odo() *1000 ;
		 if(veh_st)
		 {
			 /*break st*/
			if(val == 0x01)
			{
				minute_data.brakeSt = 1;
				minute_data.brakeStarttimes = tm_times;
				minute_data.brakeStartOdo = vehodo ;
				minute_data.brakeTimes++;
				DEBUG("vehodo: %lf ,times: %u",vehodo,minute_data.brakeTimes);
			}
			else 
			{
				if(minute_data.brakeSt)
				{
					minute_data.brakeSt = 0;
					if(tm_times > minute_data.brakeStarttimes)
					minute_data.brakeDurationSum += tm_times - minute_data.brakeStarttimes;
					DEBUG("minute_data.brakeDurationSum = %lf",minute_data.brakeDurationSum);
					if(vehodo > minute_data.brakeStartOdo)
					minute_data.brakeOdoSum += vehodo - minute_data.brakeStartOdo;
					DEBUG("minute_data.brakeOdoSum = %lf", minute_data.brakeOdoSum);
				}
			}
		 }
		 else 
		{
			if(minute_data.brakeSt)
			{
				minute_data.brakeSt = 0;
				if(tm_times > minute_data.brakeStarttimes) 
				minute_data.brakeDurationSum += tm_times - minute_data.brakeStarttimes;
				DEBUG("minute_data.brakeDurationSum = %lf",minute_data.brakeDurationSum);
				if(vehodo > minute_data.brakeStartOdo) 
				minute_data.brakeOdoSum += vehodo - minute_data.brakeStartOdo;
				DEBUG("minute_data.brakeOdoSum = %lf", minute_data.brakeOdoSum);
			}
		}
    }

}





static uint8_t gl20_minute_candata_timeout(TRAVEL_MSG_TYPE type)
{ 
    int id = 0;
	gl20_info_t *travel_inf = get_gl20_info();
   	if(type > MIN_TRAVEL_BRAKING || !travel_inf || travel_inf->travel.info[type])
   	{
   		return 0;
    }

    id = travel_inf->travel.info[type];
    if( id && ((get_gl20_cantag() - dbc_getsig(id)->message->time64 ) >= 2000))
    {
         return 1;
    }

    return 0;
}

void gl20_minute_trip_data_timeout(void)
{
	uint64_t tm_times = 0;
	uint64_t tm_usedtimes = 0;
	
	if(!get_gl20_info())
	{
		return ;
	}

	tm_times = time_ms64();
	
	if(gl20_minute_candata_timeout(MIN_TRAVEL_VEHICLE_SPEED))
	{
	    if(minute_data.noidleSpeed_St )
		{
		    tm_usedtimes = tm_times - minute_data.noidleSpeedStartTime;
			minute_data.noidleSpeedTimesum +=  (tm_usedtimes > 2000) ? tm_usedtimes - 2000 : 0; 
			minute_data.noidleSpeedStartTime =  0;
			minute_data.noidleSpeed_St = 0;
	    }
		//minute_data.vehSpeedmax = 0;
	}

	if( gl20_minute_candata_timeout(MIN_TRAVEL_ENGINE_SPEED))
	{
	    if(minute_data.engRunSt)
		{
		    tm_usedtimes = tm_times - minute_data.engRunStartimes;
			minute_data.engRuntimessum += (tm_usedtimes > 2000) ? tm_usedtimes - 2000 : 0; 
			minute_data.engRunStartimes =  0;							
			minute_data.engRunSt = 0;
	    }
		
		//minute_data.engSpeedMax = 0;
	}

	if(gl20_minute_candata_timeout(MIN_TRAVEL_ECONOMIC_SPEED_DURATION))
	{
	    if(minute_data.econengSt)
		{
		    tm_usedtimes = tm_times - minute_data.econengStartimes;
			minute_data.econengtimesSum +=  (tm_usedtimes > 2000) ? tm_usedtimes - 2000 : 0; 
			minute_data.econengStartimes =  0;
			minute_data.econengSt = 0;
	    }
	}

	if( gl20_minute_candata_timeout(MIN_TRAVEL_BRAKING))
	{  //break odo
	    if(minute_data.brakeSt )
		{
			double vehodo = gl20_data_get_vehicle_odo() * 1000;
			tm_usedtimes = tm_times - minute_data.brakeStarttimes ;
			minute_data.brakeDurationSum +=  (tm_usedtimes > 2000 ) ?  tm_usedtimes - 2000 : 0; 
			minute_data.brakeStarttimes =  0;
			minute_data.brakeSt = 0;
			minute_data.brakeOdoSum  +=  vehodo - minute_data.brakeStartOdo; 
			DEBUG("minute_data.brakeOdoSum = %lf", minute_data.brakeOdoSum);
	    }
	}

	if( gl20_minute_candata_timeout(MIN_TRAVEL_BRAKING))
	{  //break odo
	    if(minute_data.brakeSt )
		{
			double vehodo = gl20_data_get_vehicle_odo() * 1000;
			minute_data.brakeDurationSum +=  tm_times -minute_data.brakeStarttimes - 2000; 
			minute_data.brakeStarttimes =  0;
			minute_data.brakeSt = 0;
			minute_data.brakeOdoSum  +=  vehodo - minute_data.brakeStartOdo; 
			DEBUG("minute_data.brakeOdoSum = %lf", minute_data.brakeOdoSum);
	    }
	}

	
}

void gl20_minute_100ms_poll(gl20_info_t *inf)
{
	uint32_t enginspeed = 0;
	if((gl20_travel_data_allow_flag()) && ((inf->travel.info[MIN_TRAVEL_ENGINE_SPEED])))
    {
		enginspeed = gl20_data_travel_engspeed(inf);
	    minute_data.engSpeedSum += enginspeed;
		minute_data.engSpeed_cnt++;
		gl20_minute_trip_data_timeout();
    }
}

void gl20_minute_trip_data_update(gl20_info_t *inf, uint32_t *trip_flag,uint64_t current_time)
{
	static uint8_t cnt = 0;
	static uint8_t poweron_cnt = 0;
    static uint64_t last_fuel = 0;
	static uint64_t last_batt = 0;
	int runBattTotalDischgEnySum = 0;
	int runFuelUsedSum = 0;
	uint64_t tm_times = 0;
	uint8_t   veh_st = 0;
	uint32_t  usedtimes = 0;
	cnt ++;

	if(inf == NULL)
	{
		ERROR("gl20_minute_trip_data_update: inf ptr is nuLL");
		return ;
	}

	if(gl20_travel_data_allow_flag())
	{
		veh_st = 1;
	}
	if(veh_st)
	{// Accumulated vehicle poweron time
		poweron_cnt++;
	}
	/*0.1s提取一个样本*/

	*trip_flag =  gl20_zero_report();
		/*信号超时处理*/
	

    /* 10s调用或者 秒级调用*/
   	if(cnt == 10 || (*trip_flag))
	{	
	   
		tm_times = current_time;

		if(minute_data.noidleSpeed_St) //veh running st
		{
			if(tm_times >  minute_data.noidleSpeedStartTime) 
			minute_data.noidleSpeedTimesum +=  tm_times -minute_data.noidleSpeedStartTime; /*重新标记一个时间*/
			minute_data.noidleSpeedStartTime =  tm_times;
		}

		if(minute_data.brakeSt)
		{
		    double vehodo = gl20_data_get_vehicle_odo() * 1000;
			if(tm_times >  minute_data.brakeStarttimes)  
			minute_data.brakeDurationSum += tm_times - minute_data.brakeStarttimes;
			minute_data.brakeStarttimes =  tm_times;                             /*重新标记一个时间*/
			if(vehodo > minute_data.brakeStartOdo)
			minute_data.brakeOdoSum  +=  vehodo - minute_data.brakeStartOdo; 
			minute_data.brakeStartOdo = vehodo;
 			DEBUG("minute_data.brakeOdoSum = %lf", minute_data.brakeOdoSum);
		}
		
		if(minute_data.engRunSt)
		{
			if(tm_times >  minute_data.engRunStartimes)  
			minute_data.engRuntimessum += tm_times - minute_data.engRunStartimes;
			minute_data.engRunStartimes =  tm_times;                             /*重新标记一个时间*/
		}
		INFOR("[test] engRuntimessum = %llu,tm_times = %llu,engRunStartimes= %llu",minute_data.engRuntimessum,tm_times,minute_data.engRunStartimes);
		if(minute_data.econengSt)
		{
			if(tm_times >  minute_data.econengStartimes)  
			minute_data.econengtimesSum +=  tm_times -minute_data.econengStartimes; 
			minute_data.econengStartimes =	tm_times;
		}

        
		current_minute_data.vehSpeedmax_report = minute_data.vehSpeedmax;
	    if(!minute_data.vehSpeedmax && !gl20_minute_candata_timeout(MIN_TRAVEL_VEHICLE_SPEED))
        {
			minute_data.vehSpeedmax = gl20_data_get_vehicle_speed();
        }
		else minute_data.vehSpeedmax = 0;

		/*计算发动机未运行时间*/
		usedtimes = cnt  *1000 ;
		if(usedtimes >= minute_data.engRuntimessum && minute_data.engRuntimessum > 0)
		{
			minute_data.engNoRuntimes = usedtimes -minute_data.engRuntimessum;
			minute_data.engNoRuntimes =  minute_data.engNoRuntimes < 100 ? 0 : minute_data.engNoRuntimes;
		}
		minute_data.noidleSpeedTimesum = minute_data.noidleSpeedTimesum < 100 ? 0 : minute_data.noidleSpeedTimesum;
		INFOR("usedtimes:%u,minute_data.engNoRuntimes:%u,minute_data.noidleSpeedTimesum = %u",usedtimes,minute_data.engNoRuntimes,minute_data.noidleSpeedTimesum);
		usedtimes  =  poweron_cnt *1000 ;
		/*计算发动机怠速时s间： 总时间 - 非怠速时间- 发送机未运行时间*/
        if(usedtimes >= minute_data.noidleSpeedTimesum)
		{
			if(usedtimes >  (minute_data.noidleSpeedTimesum + minute_data.engNoRuntimes))  
			minute_data.idleSpeedTimesum = (usedtimes - minute_data.noidleSpeedTimesum - minute_data.engNoRuntimes);
        }

		current_minute_data.idlingTime_report =   (minute_data.idleSpeedTimesum / 1000) > 10 ? 10 : (minute_data.idleSpeedTimesum / 1000); /*算出怠速时长*/
		//current_minute_data.vehSpeedmax = minute_data.vehSpeedmax;
		current_minute_data.brakeDuration_report = (minute_data.brakeDurationSum / 1000) > 10 ? 10 :  (minute_data.brakeDurationSum / 1000);
		current_minute_data.brakeOdo_report = minute_data.brakeOdoSum;
		current_minute_data.brakeTimes_report = minute_data.brakeTimes;
		current_minute_data.engOptTime_report = (minute_data.engRuntimessum / 1000) > 10 ? 10 :(minute_data.engRuntimessum / 1000);		
		minute_data.engRuntimessum = 0;
		current_minute_data.engSpeedMax_report = minute_data.engSpeedMax;
		if(!minute_data.engSpeedMax && !gl20_minute_candata_timeout(MIN_TRAVEL_ENGINE_SPEED))
        {
			minute_data.engSpeedMax = gl20_data_travel_engspeed(inf);
        }
		else minute_data.engSpeedMax = 0;

		current_minute_data.econengtimes_report = (minute_data.econengtimesSum / 1000) > 10 ? 10 :((minute_data.econengtimesSum / 1000));
		if(minute_data.engSpeed_cnt > 0)
		{
			current_minute_data.engSpeedAve_report = minute_data.engSpeedSum / minute_data.engSpeed_cnt;   /*取n个样本*/
		}
		else 
		{
			current_minute_data.engSpeedAve_report = 0;
		}
		/*场景一：既有怠速又有行车 行车油耗 = 当前油耗 - 怠速油耗*/
		/*场景二：一直行车 行车油耗 = 当前油耗 - 上轮10s尾开始油耗*/
		/*场景三：一直怠速 */
		if ((inf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED]))
		{
			uint64_t data64 = dbc_getsig(inf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])->curr_val*1000;
			#if 0
			if(minute_data.runFuelUsed_Start == 0)
			{
				minute_data.runFuelUsed_Start = data64;
			}
			#endif
			if(data64 >= minute_data.runFuelUsed_Start)
			{
				/*如果怠速油耗值等于0且未怠速：说明是一直行车状态，直接减去上轮10s尾开始油耗*/
				if((minute_data.idleFuelUsedSum == 0) && (minute_data.idleFuelUsed_Flag == NO))
				{
					if(data64 >=  minute_data.runFuelUsed_Start)
					{
						minute_data.runFuelUsedSum = data64 - minute_data.runFuelUsed_Start;
					}
					else
					{
						minute_data.runFuelUsedSum = 0;
					}
				}
				else if((minute_data.idleFuelUsedSum == 0) && (minute_data.idleFuelUsed_Flag == YES))
				{
					/*怠速油耗累加值为0，且怠速标志为1，说明本轮车辆一直都是怠速态，则行车油耗为0*/
					minute_data.runFuelUsedSum = 0;
				}
				else
				{
					/*既有怠速又有行车*/
					if(last_fuel == 0)
					{
						minute_data.runFuelUsedSum = 0;
					}
					else
					{
						runFuelUsedSum = (data64 - last_fuel) - minute_data.idleFuelUsedSum;
						minute_data.runFuelUsedSum = runFuelUsedSum <= 0 ?  0 : runFuelUsedSum;
					}
				}
			}
			INFOR("[TEST]:runFuelUsedSum(%llu),data64(%llu),runFuelUsed_Start(%llu),idleFuelUsedSum = %llu,last_fuel(%llu)",
									minute_data.runFuelUsedSum,
									data64,minute_data.runFuelUsed_Start,
									minute_data.idleFuelUsedSum,
									last_fuel);	
			last_fuel = data64;
			minute_data.runFuelUsed_Start = data64;
		}
		current_minute_data.runFuelUsed_report = minute_data.runFuelUsedSum;
		minute_data.runFuelUsedSum = 0;

		/*场景一：既有怠速又有行车 */
		/*场景二：一直行车 */
		/*场景三：一直怠速 */
		int64_t increment = 0;
		uint64_t vue = 0;
		if (inf->elevehicle.info[GL20_ELEVEHICLE_ACCUMULATEDCHGCAP])
		{
			vue= dbc_getsig(inf->elevehicle.info[GL20_ELEVEHICLE_ACCUMULATEDCHGCAP])->curr_val*1000;
			INFOR("vue = %llu",vue);
			if(last_charge_capacity == 0)
			{
				last_charge_capacity = vue;
			}
			if(vue > last_charge_capacity)
			{
				increment= vue - last_charge_capacity;
				last_charge_capacity = vue;
			}
		}
		if (inf->elevehicle.info[GL20_ELEVEHICLE_BATTTOTALDISENY])
		{
			uint64_t data64 = dbc_getsig(inf->elevehicle.info[GL20_ELEVEHICLE_BATTTOTALDISENY])->curr_val*1000;
			#if 0
			if(minute_data.runBattTotalDischgEny_Start == 0)
			{
				minute_data.runBattTotalDischgEny_Start = data64;
			}
			#endif
			if(data64 >= minute_data.runBattTotalDischgEny_Start)
			{
				/*如果怠速电耗值等于0且未怠速：说明是一直行车状态，直接减去上轮10s尾开始电耗*/
				if((minute_data.idleBattTotalDischgEnySum == 0) && (minute_data.idleBattTotalDischgEny_Flag == NO))
				{
					runBattTotalDischgEnySum = data64 - minute_data.runBattTotalDischgEny_Start - increment;
					minute_data.runBattTotalDischgEnySum = (runBattTotalDischgEnySum <= 0) ? 0 : runBattTotalDischgEnySum;
				}
				else if((minute_data.idleBattTotalDischgEnySum == 0) && (minute_data.idleBattTotalDischgEny_Flag == YES))
				{
					minute_data.runBattTotalDischgEnySum = 0;
				}
				else
				{
					if(last_batt == 0)
					{
						minute_data.runBattTotalDischgEnySum = 0;
					}
					else
					{
				    runBattTotalDischgEnySum = (data64 - last_batt) - minute_data.idleBattTotalDischgEnySum - increment;
					INFOR("data64 = %llu,last_batt = %llu,idleBattTotalDischgEnySum = %llu,increment = %lld",data64,last_batt,minute_data.idleBattTotalDischgEnySum,increment);
					minute_data.runBattTotalDischgEnySum = runBattTotalDischgEnySum <= 0 ?  0 : runBattTotalDischgEnySum;
					}
				}
			}
			else
			{
				INFOR("LYF:minute_data.runBattTotalDischgEnySum = %lld,increment = %lld",minute_data.runBattTotalDischgEnySum,increment);
			}
			minute_data.runBattTotalDischgEny_Start = data64;
			last_batt = data64;
			INFOR("[TEST]:runBattTotalDischgEnySum(%lld),data64(%llu),idleBattTotalDischgEny_Start(%llu),increment(%lld),idleBattTotalDischgEnySum(%llu),last_batt(%llu)",
												minute_data.runBattTotalDischgEnySum,data64,
												minute_data.idleBattTotalDischgEny_Start,
												increment,
												minute_data.idleBattTotalDischgEnySum,
												last_batt);
		}
		current_minute_data.runBattTotalDischgEny_report = minute_data.runBattTotalDischgEnySum;
		minute_data.runBattTotalDischgEnySum = 0;

		current_minute_data.rptReason = minute_data.rptReason;
		//minute_data.rptReason = MINUTE_DATA;
		minute_data.engSpeed_cnt = 0;	
		minute_data.noidleSpeedTimesum = 0;
		minute_data.brakeDurationSum = 0;
		minute_data.brakeOdoSum = 0;
		minute_data.brakeTimes = 0;
		minute_data.engSpeedSum = 0;
		minute_data.econengtimesSum = 0;
		minute_data.engRuntimessum = 0;
		minute_data.idleFuelUsedSum = 0;
		minute_data.idleBattTotalDischgEnySum = 0;
		minute_data.idleSpeedTimesum = 0;
		minute_data.engNoRuntimes = 0;
		cnt = 0;
		poweron_cnt = 0;
		//memset(&minute_data,0,sizeof(gl20_minute_data_st));
	}	
	
}




int gl20_DrivingBehaviourStatus_minute_travelinfo_set(gl20_info_t *gbinf, VehicleParam_DrivingBehaviourStatus *pobj)
{
	int32_t tmp = 0;

	gl20_travel_data_st *gl20_minute_ptr = get_gl20_minute_trip_data_info();
   
    
	if(NULL == gl20_minute_ptr)
	{
		return 0;
	}

	if((gl20_travel_data_allow_flag()) || (minute_data.rptReason != MINUTE_DATA))
	{
		if(VEH_ENERGY_TYPE_METH == get_funconfig_value(FUNC_VEHENGRY_TYPE))
		{
			/* economicEngineSpeedDuration 经济转速时长，单位:秒；精度0.1*/
			if(gbinf->travel.info[MIN_TRAVEL_ENGINE_SPEED])
			{
				pobj->has_economicEngineSpeedDuration = 1;
				tmp = gl20_minute_ptr->econengtimes_report *10; 
				DEBUG("economicEngineSpeedDuration tmp = %d",tmp);
				pobj->economicEngineSpeedDuration = tmp;
			}

			/* avgEngineSpeed 单位:转/min；精度0.1*/
			if(gbinf->travel.info[MIN_TRAVEL_ENGINE_SPEED])
			{
				pobj->has_avgEngineSpeed = 1;
				tmp = gl20_minute_ptr->engSpeedAve_report * 10;
				DEBUG("engSpeedAve tmp = %d",tmp);
				pobj->avgEngineSpeed = tmp;
			}

			/* maxEngineSpeed 单位:转/min；精度0.1*/
			if(gbinf->travel.info[MIN_TRAVEL_ENGINE_SPEED])
			{
				pobj->has_maxEngineSpeed = 1;
				tmp = gl20_minute_ptr->engSpeedMax_report * 10;
				DEBUG("maxEngineSpeed tmp = %d",tmp);
				pobj->maxEngineSpeed = tmp;
			}
		}
		/* brakeDuration 刹车时间，单位:秒；精度0.1*/
		{
			pobj->has_brakeDuration = 1;
			tmp = gl20_minute_ptr->brakeDuration_report * 10;
			DEBUG("brakeDuration tmp = %d",tmp);
			pobj->brakeDuration = tmp ;
		}
		
		/* brakeDistance 单位:m；精度0.1*/
		{
			pobj->has_brakeDistance = 1;
			tmp = gl20_minute_ptr->brakeOdo_report * 10;
			DEBUG("brakeDistance tmp = %d",tmp);
			pobj->brakeDistance = tmp ;
		}
		
		/* brakeTimes */
		{
			pobj->has_brakeTimes = 1;
			tmp = gl20_minute_ptr->brakeTimes_report;
			DEBUG("brakeTimes tmp = %d",tmp);
			pobj->brakeTimes = tmp;
		}

		/* maxSpeed 车速最高速度，单位km/h,精度0.01*/
		{
			pobj->has_maxSpeed = 1;
			tmp = gl20_minute_ptr->vehSpeedmax_report * 100;
			DEBUG("maxVehSpeed tmp = %d",tmp);
			pobj->maxSpeed = tmp;
		}


		#if 1
		/* engOptTime */
		if(gbinf->travel.info[MIN_TRAVEL_ENGINE_SPEED])
		{
			pobj->has_recentCycleEngineRunningTime = 1;
			tmp = gl20_minute_ptr->engOptTime_report * 10;
			INFOR("engineRunningTotaltTime tmp = %d",tmp);
			pobj->recentCycleEngineRunningTime = tmp;
		}
		#endif
		/* drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])  */
		if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])
		{
			pobj->has_minuteEngTotalFuelUsed = 1;
			tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])->curr_val * 1000;
			DEBUG("minuteEngTotalFuelUsed  = %d",tmp);
			pobj->minuteEngTotalFuelUsed = tmp;
		}
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_BATTTOTALDISENY])
		{
			pobj->has_minuteBattTotalDischgEny = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_BATTTOTALDISENY])->curr_val * 1000;
			DEBUG("minuteBattTotalDischgEny  = %d",tmp);
			pobj->minuteBattTotalDischgEny = tmp ;
		}
		if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED]  && gl20_minute_ptr)
		{
			pobj->has_drivingFuelConsumption = 1;
			DEBUG("runFuelUsed_report  = %llu",gl20_minute_ptr->runFuelUsed_report);
			pobj->drivingFuelConsumption = gl20_minute_ptr->runFuelUsed_report;
		}

		/* if ((inf->elevehicle.info[GL20_ELEVEHICLE_ACCUMULATEDCHGCAP])  */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_BATTTOTALDISENY] && gl20_minute_ptr)
		{
			pobj->has_drivingElectricityConsumption = 1;
			DEBUG("runBattTotalDischgEny_report  = %llu",gl20_minute_ptr->runBattTotalDischgEny_report);
			pobj->drivingElectricityConsumption = gl20_minute_ptr->runBattTotalDischgEny_report;
		}
		/* tripReason */
		{
			pobj->has_tripReason = 1;
			tmp = gl20_minute_ptr->rptReason;
			if(minute_data.rptReason != MINUTE_DATA)
			{
				INFOR("rptReason tmp = %d,rptReason:%d",tmp,minute_data.rptReason);
			}
			pobj->tripReason = minute_data.rptReason;
			minute_data.rptReason = MINUTE_DATA;
		}
	}
	return 0;
}


