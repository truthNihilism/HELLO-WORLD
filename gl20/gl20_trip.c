#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "error.h"
#include "log.h"
#include "list.h"
#include "dbc.h"
#include "can.h"
#include "gl20_pb_codec.h"
#include "gl20_configpar.h"
#include "gl20_trip.h"
#include "shell.h"
#include "rtc.h"

#define PACK_TRIP_DATA_LEN_MAX 512

static int trip_rpt = 0;

static  MainParam Trip_MainParam = MainParam_init_default;
static VehicleParam Trip_VehicleParam = VehicleParam_init_zero;
static uint8_t trip_buf[PACK_TRIP_DATA_LEN_MAX] = {0};

static trip_info_t  trip_infmem[2] = {{.next = &trip_infmem[1]}, {.next = &trip_infmem[0]}};
static trip_info_t  *trip_inf = NULL;
static int canact = 0;
static trip_msg_t   trip_data;

void trip_data_reset(void)
{
   memset((void*)&trip_data, 0x0,sizeof(trip_msg_t));
}

static uint32_t get_trip_speed(void)
{
    /*记录行程车速*/
    uint32_t speed = 0;
    if(trip_inf && trip_inf->info[TRIP_VINF_SPEED]){
    speed = dbc_getsig(trip_inf->info[TRIP_VINF_SPEED])->curr_val;
    }
    return speed; 
}

static int gl20_trip_parse_surfix(trip_info_t *trip, int sigid, const char *sfx)
{
    unsigned int gltype, glindex;
    int ret = 0;

    assert(sigid >= 0 && sfx != NULL);

    //INFOR("sfx = :%s, sigid =%d\r\n",sfx, sigid);

    if (2 != sscanf(sfx, "R%1x%3x", &gltype, &glindex))
    {
       // ret = 0;
    }
    else
    {
        //INFOR("sfx = :%s, gltype = %d,glindex =%d \r\n", sfx,gltype,glindex);
        switch (gltype)
        {
            case GL20_TRIP_DATA_INFO:
                if (glindex >= GL20_MAX_TRIP_INFO)
                {
                    ERROR("trip info over %d! ", glindex);
                    break;
                }

                trip->info[glindex] = sigid;
                break;

                default :
                break;
        }
        ret = 5;
    }
    
    return ret | CFG_DBC_MSG_USE_FLAG;
}

/* ------------------CAN callback------------------- */
static void
cancb_trip_candata(unsigned event, long arg1, long arg2)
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
        trip_data_reset();
        INFOR("CAN is deactive");
    }
    else
    {
        //do nothing
    }
    return;
}
DECLARE_CANCB(trip_candata);

static int gl20_hand_trip_idletime(void)    
{
    uint32_t idle_times = 0;

    if(trip_data.trip_sts != TRIP_START)
    {
        return 0;
    }
    
    trip_data.speed = get_trip_speed();

    if((trip_data.idleSt != IDLE_START)
     && (trip_data.speed == 0)
     && (trip_data.pwr_sts == POWER_ON))
    {
        trip_data.idleSt = IDLE_START;                //怠速开始
        trip_data.idleStartTime = get_timestamp_ms(); //怠速开始时间
        trip_data.idleEndTime = 0;                    //怠速结束时间清零
        INFOR("idle_speed start!!!,startTime %lld ms", trip_data.idleStartTime);
    }
    else if (trip_data.idleSt == IDLE_START && trip_data.speed > 0)
    {
        trip_data.idleSt = IDLE_END;                  //怠速结束
        trip_data.idleSpeed = trip_data.speed;
        trip_data.idleEndTime = get_timestamp_ms();   //怠速结束时间
        if(trip_data.idleEndTime > trip_data.idleStartTime)
        {
            idle_times = trip_data.idleEndTime - trip_data.idleStartTime ;
            trip_data.idleCumulaTime += idle_times ;
            INFOR("idle_speed end!!!, speed = %d,idleCumulativeTime : %lld ms, idleTime:%d ms",trip_data.idleSpeed, trip_data.idleCumulaTime,idle_times);
        }
    }
    return 0;
}



static void  gl20_hand_trip_start(void)  
{
    /*trip start： 车辆状态：START    */

    int tmp = 0;
    
    if (trip_data.trip_sts == TRIP_START)
    {
         return ;  
    }
    
    if((trip_data.pwr_sts != POWER_ON) || (trip_data.pwr_sts!= POWER_START))
    {
         return ;  
    }

    gl20_postion_t gpsdata;
    get_postion_info(&gpsdata,0);

    trip_data.idleStartTime = 0;
    trip_data.idleCumulaTime = 0;
    trip_data.idleSt = IDLE_NO;
    
    trip_data.startTime = get_timestamp_ms();
    
    /*开始时定位信息*/
   // if(gpsdata)
    {
        memcpy((void*)&trip_data.startPosition, (void*)&gpsdata,sizeof(gl20_postion_t));
    }
    
    /*开始时里程 0.1km*/
    if (trip_inf->info[TRIP_VINF_ODO])
    {
        tmp =  dbc_getsig(trip_inf->info[TRIP_VINF_ODO])->curr_val;
        trip_data.startODO =  tmp * 10;
    }
    
    /*开始时油量 0.1L*/
    if (trip_inf->info[TRIP_VINF_FUEL])
    {
        tmp = dbc_getsig(trip_inf->info[TRIP_VINF_FUEL])->curr_val;
        trip_data.startFuel = tmp * 10;
    }
    else
    {
        trip_data.startFuel = 0;
    }
    
    /*开始时电量消耗 0.1kw.h*/
    if (trip_inf->info[TRIP_VINF_ELECSUMP])
    {
        tmp = dbc_getsig(trip_inf->info[TRIP_VINF_ELECSUMP])->curr_val;
        trip_data.startElectConsumption = tmp * 10;
    }
    else
    {
        trip_data.startElectConsumption = 0;
    }
    
    /*开始时再生电量 0.1kw.h*/
    if (trip_inf->info[TRIP_VINF_ELECREGEN])
    {
        tmp = dbc_getsig(trip_inf->info[TRIP_VINF_ELECREGEN])->curr_val;
        trip_data.startElectRegenertion = tmp * 10;
    }
    else
    {
        trip_data.startElectRegenertion = 0;
    }
    
    /*开始油量百分比*/
    if (trip_inf->info[TRIP_VINF_FUELPERCENT])
    {
        tmp = dbc_getsig(trip_inf->info[TRIP_VINF_FUELPERCENT])->curr_val;
        trip_data.startFuelPercent = tmp;
    }
    else
    {
        trip_data.startFuelPercent = 0;
    }    
    trip_data.trip_sts = TRIP_START;  //标识行程开始
    INFOR( "trip start!!!");
}


static void  gl20_hand_trip_endup(void)  
{
    /*trip end： 车辆状态： OFF , 车速为0：*/

    int tmp = 0;
    
    if(trip_data.trip_sts == TRIP_END)
    {
        return;
    }

    if ((trip_data.trip_sts != TRIP_START)
    || (trip_data.pwr_sts != POWER_OFF)
    || (trip_data.speed != 0))
    {
        return ;
    }
    
    gl20_postion_t gpsdata;
    get_postion_info(&gpsdata,0);
    trip_data.endTime = get_timestamp_ms();

    /*结束时定位信息*/
   // if(gpsdata)
    {
        memcpy((void*)&trip_data.endPosition, (void*)&gpsdata,sizeof(gl20_postion_t));
    }   
    
    /*结束时里程 0.1km*/
    if (trip_inf->info[TRIP_VINF_ODO])
    {
        tmp =  dbc_getsig(trip_inf->info[TRIP_VINF_ODO])->curr_val;
        trip_data.endODO =  tmp * 10;
    }

    /*结束时油量 0.1L*/
    if (trip_inf->info[TRIP_VINF_FUEL])
    {
        tmp = dbc_getsig(trip_inf->info[TRIP_VINF_FUEL])->curr_val;
        trip_data.endFuel = tmp * 10;
    }
    else
    {
        trip_data.endFuel = 0;
    }

    /*结束时电量消耗 0.1kw.h*/
    if (trip_inf->info[TRIP_VINF_ELECSUMP])
    {
        tmp = dbc_getsig(trip_inf->info[TRIP_VINF_ELECSUMP])->curr_val;
        trip_data.endElectConsumption = tmp * 10;
    }
    else
    {
        trip_data.endElectConsumption = 0;
    }

    /*结束时再生电量 0.1kw.h*/
    if (trip_inf->info[TRIP_VINF_ELECREGEN])
    {
        tmp = dbc_getsig(trip_inf->info[TRIP_VINF_ELECREGEN])->curr_val;
        trip_data.endElecRegeneration = tmp * 10;
    }
    else
    {
        trip_data.endElecRegeneration = 0;
    }
    
    /*行程怠速累计时长 单位：秒*/
    if (trip_inf->info[TRIP_VINF_SPEED])
    {
         uint32_t idle_times = 0;
         if (trip_data.idleSt == IDLE_START)
         {
              trip_data.idleSt = IDLE_END;                  //怠速结束
              trip_data.idleEndTime = get_timestamp_ms();   //怠速结束时间
              if(trip_data.idleEndTime > trip_data.idleStartTime)
              {
                  idle_times = trip_data.idleEndTime - trip_data.idleStartTime ;
                  trip_data.idleCumulaTime += idle_times ;
                  INFOR("trip idleCumulativeTime : %lld ms, idleTime:%d ms", trip_data.idleCumulaTime,idle_times);
              }
         }
    }
    else
    {
        trip_data.idleCumulaTime = 0;
    }  

    /*结束时油量百分比*/
    if (trip_inf->info[TRIP_VINF_FUELPERCENT])
    {
        tmp = dbc_getsig(trip_inf->info[TRIP_VINF_FUELPERCENT])->curr_val;
        trip_data.endFuelPercent = tmp;
    }
    else
    {
        trip_data.endFuelPercent = 0;
    }  

    /*单程燃气消耗量，单位kg*/
    if (trip_inf->info[TRIP_VINF_TOTALGAS])
    {
        tmp = dbc_getsig(trip_inf->info[TRIP_VINF_TOTALGAS])->curr_val;
        trip_data.totalFuelGas = tmp;
    }
    else
    {
        trip_data.totalFuelGas = 0;
    }  
    trip_data.idleSt = IDLE_END;
    trip_data.trip_sts = TRIP_END;
    trip_rpt = 1;
    INFOR( "trip end!!!");
}


//获取电源状态
unsigned gl20_get_power_N72(void)   
{
    unsigned tmp = POWER_OFF;
    gl20_info_t *info = get_gl20_info();
    if ((info) && info->vehicle.info[GL20_VINF_POWERMODE])
    {
        tmp = dbc_getsig(info->vehicle.info[GL20_VINF_POWERMODE])->curr_val;
    }

     return tmp;
}

unsigned gl20_data_get_power_st(void)   
{
    unsigned tmp = POWER_OFF;    
    if (trip_inf && trip_inf->info[TRIP_POWERMODE])
    {
       tmp =  dbc_getsig(trip_inf->info[TRIP_POWERMODE])->curr_val;
    }
     return tmp;
}

unsigned gl20_data_get_powermode(void)   
{
    unsigned func_en = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_DRI_BEHVIOR,&func_en,sizeof(func_en));
    if(func_en == DRI_BEHVIOR_G3)
    {
        if((trip_data.pwr_sts == POWER_START) || (trip_data.pwr_sts == POWER_ON))
        {
            return 1;
        }
    }
    if(func_en == DRI_BEHVIOR_LR0X)
    {
        unsigned tmp = gl20_data_get_power_st();    
        if((tmp == 4) || (tmp == 2)) /*4 = POWER_START  2 = POWER_ON*/
        {
            return 1;
        }
    }

    unsigned index = 0;
    get_config_veh_func_info(VEH_FUNC_INFO_INDEX,&index,sizeof(index));
    if((index == FUNC_VEHTYPE_LR24_METH_EXTEN) || (index == FUNC_VEHTYPE_LR23_METH_EXTEN) 
    || (index == FUNC_VEHTYPE_L2LE5C_LREV) || (index == FUNC_VEHTYPE_N72_EV_H)
    || (index == FUNC_VEHTYPE_N72_EV_HUILIAN))
    {
        unsigned power = gl20_get_power_N72();
        if((power == 4) || (power == 2)) /*4 = POWER_START  2 = POWER_ON*/
        {
            return 1;
        }
    }

    return 0;
}


static void gl20_hand_trip_proc(uint8_t power_sts)    
{
    static uint8_t valid_pwrst = 0;
    char const pwrst[][32] = {"POWER_OFF","POWER_ACC","POWER_ON","POWER_START","POWER_RESERVE","POWER_RESERVE1","POWER_ERROR","INVAILD"};
    if(power_sts < POWER_STMAX)
    {
        INFOR( "pwr_sts changed !!! :%s" ,pwrst[power_sts]);
    }
    valid_pwrst = (power_sts <= POWER_START) ? power_sts: valid_pwrst; /*维持上一次的有效值*/
    trip_data.pwr_sts = valid_pwrst;   /*取用有效值*/
    trip_data.speed = get_trip_speed();
    gl20_hand_trip_start();
    gl20_hand_trip_endup();
}


DECLARE_DBCFLAG(trip_flag);

/* ------------------DBC callback------------------- */
static int
dbccb_trip_dbcdata(int event, long arg1, long arg2)
{
    static trip_info_t  *trip_rld = NULL;
    int ret = 0;

    switch (event)
    {
        case DBC_EVENT_RELOAD:
            {
                 INFOR("TRIP module recv DBC_EVENT_RELOAD event");
                 trip_info_t *next;
                 trip_rld = trip_inf == NULL ? trip_infmem : trip_inf->next;
                 next = trip_rld->next;
                 memset(trip_rld, 0, sizeof(trip_info_t));
                 trip_rld->next = next;
                 break;
            }

        case DBC_EVENT_SURFIX:
            if(trip_rld)
            {
              //INFOR("TRIP module recv DBC_EVENT_SURFIX event"); 
                ret = gl20_trip_parse_surfix(trip_rld, (int)arg1, (const char *)arg2);
            }
            break;
            
        case DBC_EVENT_DEFINE:
            if (trip_rld)
            {
                //INFOR("TRIP module recv DBCEV_DEFINE event");
            }
            break;
     
        case DBC_EVENT_FINISHED:
            if (arg1 == 0)
            {
                if (trip_rld)
                {
                    trip_inf = trip_rld;
                    trip_rld = NULL;
                    dbc_setflag(trip_inf->info[TRIP_POWERMODE], DBC_FLAG(trip_flag));
                }
                INFOR("TRIP module recv DBC_EVENT_FINISHED event");
                trip_data_reset();
            }
            break;

        case DBC_EVENT_UPDATE:
            {
                const dbcsig_t *sig;
                if (trip_inf && dbc_tstflag((int)arg1, DBC_FLAG(trip_flag), 0))
                {
                    sig = dbc_getsig((int)arg1);
                    //INFOR("name: %s, last_val= %lf,curr_val= %lf",sig->name, sig->last_val,sig->curr_val);
                    if ((sig->curr_val != sig->last_val))
                    {
                        gl20_hand_trip_proc(sig->curr_val);
                    }
                }
                break;
            }

        case DBC_EVENT_CANTAG: //p1:uptime(uint64_t*)
            {
                static uint64_t s_time = 0;
                uint64_t current_time;
                current_time = *((uint64_t *)arg1);

                if (0 == s_time)
                {
                    s_time = current_time;
                    INFOR("s_time is 0,get uptime:%" PRIu64, s_time);
                }
                if (canact && trip_inf && ((current_time - s_time) >= 100)) //处理怠速累积时长
                {
                     s_time = current_time;  
                     gl20_hand_trip_idletime();
                     gl20_hand_trip_endup();
                }
            }
            break;
        
        default:
            break;
    }
    return ret;
}

DECLARE_DBCCB(trip_dbcdata);


int gl20_trip_release(VehicleParam *des)
{
    VehicleParam_Trip *vehtrip = des->trip;

    if(vehtrip)
    {
        free(vehtrip);
        vehtrip = NULL;
    }
    return 0;
}


static int pb_trip_position_set(VehicleParam_Position *des,  gl20_postion_t *position)
{
   VehicleParam_Position *pobj = des;

   if (pobj)
   {
       pobj->latitude = position->latitude;
       pobj->longitude = position->longitude;
	   pobj->altitude = position->altitude;
	   pobj->has_direction = 1;
       pobj->direction = position->direction;
	   pobj->has_posCanBeTrusted = 1;
	   pobj->posCanBeTrusted = 1;
	   pobj->coordinate = VehicleParam_Position_Coordinate_WGS84;
       pobj->has_locationSwitch = get_location_report_en();
       pobj->locationSwitch = 1;
   }   
   return 0;
}




static int pb_trip_data_set(VehicleParam_Trip **des,  trip_msg_t *trip_msg)
{
    VehicleParam_Trip *pobj = (VehicleParam_Trip*) calloc(1, sizeof(VehicleParam_Trip));
    
    if (pobj)
    {
        /*开始时的时间戳，精确到毫秒*/
        pobj->has_startTime = 1;
        pobj->startTime = trip_msg->startTime;

        /*开始位置*/
        if(pb_trip_position_set(&pobj->startPosition, &trip_msg->startPosition))
        {
            ERROR("gl20  trip start position set error");
            free(pobj);
            return -1;
        }
        pobj->has_startPosition = 1;   

        /*开始时的里程，精度0.1km*/
        pobj->has_startOdometer = 1;
        pobj->startOdometer = trip_msg->startODO;

        /*开始时的油量，精度0.1L*/
        pobj->has_startFuelLevel = 0;
        pobj->startFuelLevel = trip_msg->startFuel;

        /*开始时的电量消耗，精度0.1kW.h*/
        pobj->has_startElectricConsumption = 1;
        pobj->startElectricConsumption = trip_msg->startElectConsumption;

        /*开始时的再生电量，精度0.1kW.h*/
        pobj->has_startElectricRegeneration = 0;
        pobj->startElectricRegeneration = trip_msg->startElectRegenertion;

        /*开始油量百分比*/
        pobj->has_startFuelPercentage = 1;
        pobj->startFuelPercentage = trip_msg->startFuelPercent;

        /*结束时的时间戳，精确到毫秒*/
        pobj->has_endTime = 1;
        pobj->endTime = trip_msg->endTime;

        /*结束时位置*/
        if(pb_trip_position_set(&pobj->endPosition, &trip_msg->endPosition))
        {
            ERROR("gl20 trip end position set error");
            free(pobj);
            return -1;
        }
        pobj->has_endPosition = 1;

        /*结束时的里程，精度0.1km*/
        pobj->has_endOdometer = 1;
        pobj->endOdometer = trip_msg->endODO;

        /*结束时的油量，精度0.1L*/
        pobj->has_endFuelLevel = 0;
        pobj->endFuelLevel = trip_msg->endFuel;

        /*结束时的电量消耗，精度0.1kW.h*/
        pobj->has_endElectricConsumption = 0;  
        pobj->endElectricConsumption = trip_msg->endElectConsumption;
        
        /*行程怠速累计时长 单位：秒*/
        pobj->has_idlingSumTime = 1;  
        pobj->idlingSumTime = (trip_msg->idleCumulaTime/1000);
        
        /*结束时的再生电量，精度0.1kW.h*/
        pobj->has_endElectricRegeneration = 0;
        pobj->endElectricRegeneration = trip_msg->endElecRegeneration;

        /*结束油量百分比*/
        pobj->has_endFuelPercentage = 1;
        pobj->endFuelPercentage = trip_msg->endFuelPercent;

        /*单程累计燃气消耗量,单位kg*/
        pobj->has_emsTripFuelGas = 0;
        pobj->emsTripFuelGas = trip_msg->totalFuelGas;

        *des = pobj;
        return 0;
    }   
    
    return -1;
}



static int gl20_trip_CommandParam_set(VehicleParam_CommandParam *des, int type)
{  
    VehicleParam_CommandParam *pobj = des;   

    if (pobj)
    {
        if (gl20_VehicleParam_CommandParam_set(pobj,
            VehicleParam_ServiceId_TRIP,
            VehicleParam_CommandType_TRIGGER_UPSTEAM,
            0))
        {
            ERROR("gl20 trip CommandParam set error");
            return -1;
        }
    
    }   
    return 0;
}


static int pb_trip_transmit_data_set(uint8_t *buf, int type)
{
    int ret = 0;
    VehicleParam *trip_vehicleParam = &Trip_VehicleParam;
    memset((void*)trip_vehicleParam, 0, sizeof(VehicleParam));
   
	if (trip_vehicleParam)
    {
        /* commandParam */
        if(gl20_trip_CommandParam_set(&trip_vehicleParam->commandParam,type))
        {
            ERROR( "trip_CommandParam_set set error");
            return -1;
        }
        
        /* basicParam */
        trip_vehicleParam->basicParam.vehicleType = VehicleParam_VehicleType_COMMERCIAL_CAR;
        trip_vehicleParam->basicParam.IsEV = 1;
        trip_vehicleParam->has_basicParam = 1;

        /* basicParam */
        if(pb_trip_data_set(&trip_vehicleParam->trip, &trip_data))
        {
            ERROR("pb_trip_data_set set error");
            ret =  -1;
            goto exit;
        }
        
        trip_vehicleParam->trip_count = 1;

        ret = gl20_pb_encode_vehicleparam(buf, PACK_TRIP_DATA_LEN_MAX,trip_vehicleParam);

        return ret;
	}

exit:
    gl20_trip_release(trip_vehicleParam);
    return ret;
}


int gl20_trip_set_pack(gl20_t *gl20, int type)
{
    uint16_t len;
    char sequenceId[20] = {0};
    MainParam *trip_MainParam = &Trip_MainParam;

    memset(trip_MainParam, 0, sizeof(MainParam));
    gl20_data_get_sequenceId(sequenceId, sizeof(sequenceId));
   
    gl20_pb_set_mainparam_basic(VehicleParamT, sequenceId, trip_MainParam);
    gl20_pb_set_mainparam_oem(trip_MainParam);
    
    if(pb_trip_transmit_data_set(trip_buf, type))
    {
        ERROR("gl20 pb_trip_data_set set error");
        return -1;
    }
    
    /*Main打包*/
    len = sizeof(gl20->msg.buf_main);
    
    if(gl20_pb_encode(trip_buf, gl20->msg.buf_main, &len,trip_MainParam)){
        ERROR("main encode error");
        return -1;
    }
    return len;
}




int gl20_trip_report(gl20_t *gl20)
{
    char pubtopic[200] = {0};
    int res = 0,type = 0;
    unsigned time, msec;

    if(!trip_rpt)
    {
        return 0;
    }

    strcpy(pubtopic, "mqtt/server/topic/trip");
    res = gl20_trip_set_pack(gl20 ,type);
    if(res < 0)
    {
        ERROR("gl20 trip_set_pack error");
        return 1;
    }
    
    rtc_gettime(&time, &msec);
    INFOR("trip_set pack time : %04u-%02u-%02u  %02u:%02u:%02u", \
                                              RTC_YEAR(time) + 2000, \
                                              RTC_MON(time), \
                                              RTC_DAY(time), \
                                              RTC_HOUR(time), \
                                              RTC_MIN(time), \
                                              RTC_SEC(time));
//  if (datAckStat == DAT_ACK)
    {

        DDUMP( "GL20 trip report>>>>>>>>>>>>>up>>>>>>>>>>>>>>>",gl20->msg.buf_main,res);
        DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
        gl20->state.seq = gl20_get_packid();
        /*mqtt发布*/
        res = gl20_Mqtt_Publish( pubtopic,gl20->msg.buf_main, res, 1,gl20->state.seq);
        if (res == 0)
        {
            trip_rpt = 0;
            gl20->state.wait = VehicleParam_ServiceId_TRIP;
            gl20->state.waittime = time_ms64();
            DEBUG( "trip report socket send sucess");
        }
        else
        {
            ERROR( "trip socket send error, reset protocol");
            //return -1;
        }
    }
   
    return res;
}

/* set suspend shell CMD */
static int
shcmd_gl20_trip_test(unsigned argc, const char **argv)
{
     sh_print("set trip test\n");  
     trip_rpt = 1;
     sh_print("trip_rpt = %d\n",trip_rpt);
     sh_leave(0);
}

DECLARE_SHCMD(gl20_trip_test,
        "set trip",
        "Usage:trip test\n"
        "<gl20 trip\n");