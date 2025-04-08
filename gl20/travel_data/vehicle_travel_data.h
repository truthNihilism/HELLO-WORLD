#ifndef __VEHICLE_TRAVEL_H__
#define __VEHICLE_TRAVEL_H__

#include "gl20_prot.h"
#include "gl20_data.h"


#define GL20_TIMER         (1000 * 10) //10s

#define TRAVEL_DATA_EN   0

#define VEHSPEED_IDLE_VALUE 3
#define ENGSPEED_RUNNING_VALUE 200


/* minute travel:cycle signal */
#define MIN_TRAVEL_VEHICLE_SPEED        					0x00//V1000 vehsped
#define MIN_TRAVEL_ENGINE_SPEED     		    0x01  //V1001 enginspeed
#define MIN_TRAVEL_ECONOMIC_SPEED_DURATION      0x02   //V1002 engineconspeed
#define MIN_TRAVEL_BRAKING					    0x03   //V1003 breakst

//#define MIN_TRAVEL_DATA_SFX_MAX   		    MIN_TRAVEL_VEHICLE_SPEED + 1
//#define MIN_TRAVEL_VEHICLE_RPT_REASON    		0x0C
typedef enum
{
  //  VEHICLE_SPEED = 0, //V1000 vehsped
   // ENGINE_SPEED,      //V1001 enginspeed
  //  ENGINE_ECONSPEED,  //V1002 engineconspeed
    BREAK_STA,         //V1003 breakst
}TRAVEL_MSG_TYPE;



typedef enum
{
    NO   = 0,
    YES  = 1,
}BOOL_FALG;
typedef enum
{
    IDLE_NO   = 0,
    IDLE_START,
    IDLE_END,
}IDLE_ST;

typedef enum
{
    BRAKE_PEDAL_RELEASED   = 0,
    BRAKE_PEDAL_DEPRESSED,
    BRAKE_ERROR,
    BRAKE_NOT_AVAILABLE,
}BRAKE_PEDAL_ST;

typedef enum
{
    ENGINE_SPEED_NO_ECO   = 0,
    ENGINE_SPEED_ECO,

}ENGINE_SPEED_ST;


typedef enum
{
	ACC_OFF   = 1,
	ZERO_REPORT,
	CAN_BUS_NO_DATA,
	MINUTE_DATA,
}RPT_REASON_E;


typedef struct _gl20_minute_data_st
{
	/**********iding speed*************/
	uint8_t  noidleSpeed_St;
	uint64_t noidleSpeedStartTime;
	uint32_t noidleSpeedTimesum;
	/***********************/
		uint8_t  idleSpeed_St;
	uint64_t idleSpeedStartTime;
	double idleSpeedTimesum;
	/**********eng Run time************/
	//uint32_t engRunDuration;
	uint8_t  engRunSt;
	//uint32_t engRuntimes;
	uint64_t engRunStartimes;
	double engRuntimessum;
	uint32_t engNoRuntimes;
	/**********eco eng speed*************/
	uint8_t  econengSt;
	uint64_t econengStartimes;
	double econengtimesSum;
	/**********Ave eng speed*************/
	uint32_t engSpeedSum;
	uint32_t engSpeed_cnt;
	/**********eco eng speed*************/
    uint32_t engSpeedMax;
	/**********brake time*************/
	uint8_t  brakeSt;
	uint64_t brakeStarttimes;
	double brakeDurationSum;
    double   brakeStartOdo;
	double   brakeOdoSum;
	uint32_t brakeTimes;
	/**********vehSpeedmax*************/
	uint32_t vehSpeedmax;
	/**********runFuelUsed*************/
	uint64_t runFuelUsed_Start;
	uint64_t runFuelUsedSum;
	uint64_t idleFuelUsedSum;
	uint64_t idleFuelUsed_Flag;
	uint64_t idleFuelUsed_Start;
/**********BattTotalDischgEny*************/
	uint64_t runBattTotalDischgEny_Start;
	uint64_t runBattTotalDischgEnySum;
	uint64_t idleBattTotalDischgEnySum;
	uint64_t idleBattTotalDischgEny_Flag;
	uint64_t idleBattTotalDischgEny_Start;
	/**********vehSpeedmax*************/
	uint32_t rptReason;
} gl20_minute_data_st;

typedef struct _gl20_travel_data_st
{
	double idlingTime_report ;
	double engOptTime_report ;
	/**********eco eng speed*************/
	double econengtimes_report;
	/**********Ave eng speed*************/
	uint32_t engSpeedAve_report;
	/**********eco eng speed*************/
	uint32_t engSpeedMax_report;
	/**********brake time*************/
	double   brakeDuration_report;
	double   brakeOdo_report;
	uint32_t brakeTimes_report;
	/**********vehSpeedmax*************/
	uint32_t vehSpeedmax_report;
	/**********runFuelUsed*************/

	uint64_t runFuelUsed_report;
/**********BattTotalDischgEny*************/
   uint64_t runBattTotalDischgEny_report;
	/**********vehSpeedmax*************/
	uint32_t rptReason;
} gl20_travel_data_st;







void inst_pedestrian_collision_event(uint64_t cantime);
uint32_t get_signal_PMS_BrakeSwitch(gl20_info_t *gl20_inf_ptr);
uint32_t get_signal_DHU_HR_Odometer(gl20_info_t *gl20_inf_ptr);
uint32_t get_signal_PMS_WheelBasedVehSpd(gl20_info_t *gl20_inf_ptr);
//uint32_t get_signal_PMS_PTReadyInd(gl20_info_t *gl20_inf_ptr);
//uint32_t get_signal_EMS_EngSpeed(gl20_info_t *gl20_inf_ptr);

uint32_t gl20_minute_trip_report_reason(void);
gl20_travel_data_st*  get_gl20_minute_trip_data_info(void);
int gl20_noti_vehicle_pedestrian_collision(uint64_t  cantime);


//void gl20_minute_trip_data_calculation(void);
void gl20_minute_trip_data_update(gl20_info_t *inf, uint32_t *trip_flag,uint64_t current_time);
void gl20_minute_trip_data_clear(void);
uint32_t gl20_zero_report(void);
//void gl20_minute_travel_dbc_update(gl20_info_t *inf, int id);
void gl20_minute_trip_data_calculation(gl20_info_t *inf, TRAVEL_MSG_TYPE type,uint64_t current_time);
int gl20_DrivingBehaviourStatus_minute_travelinfo_set(gl20_info_t *gbinf, VehicleParam_DrivingBehaviourStatus *pobj);
int gl20_minute_status_data_init(void);
void gl20_minute_100ms_poll(gl20_info_t *inf);
#endif

