#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <malloc.h>
#include "dbc.h"
#include "shell.h"
#include "rtc.h"
#include "gl20_data.h"
#include "gl20_prot.h"
#include"gl20_pb_codec.h"
#include "VehicleParam.pb.h"
#include <pthread.h>
#include "gl20_data_notifi.h"

typedef enum
{
    GL20_KL15_ON_INSPECTION = 0,
    GL20_TSP_REMOTE_INSPECTION ,
    GL20_INSPECTION_DEFAULT, 

}GL20_ANSPECTION_TYPE;

typedef struct 
{
    /* data */
    char tsp_remote_seqid[30];
    unsigned int veh_inspection_type ;  //0:上电检测    1：平台下发；

}vehi_inspect_state;

vehi_inspect_state vehi_inspect ={.veh_inspection_type = GL20_INSPECTION_DEFAULT}; //初始化为2；

typedef struct {
    uint32_t data_len;
    char data[1024*4];

} gl20_veh_inspection_mem_t;

static gl20_veh_inspection_mem_t gl20_veh_inspection_mem;

static pthread_mutex_t gl20_vehi_inspect  = PTHREAD_MUTEX_INITIALIZER;
#define GL20_VEHI_LOCK()          pthread_mutex_lock(&gl20_vehi_inspect)
#define GL20_VEHI_UNLOCK()        pthread_mutex_unlock(&gl20_vehi_inspect)


void gl20_set_vehi_inspect_type(unsigned int type)
{
    vehi_inspect.veh_inspection_type = type;
}

unsigned gl20_get_vehi_inspect_type()
{
    return vehi_inspect.veh_inspection_type;
}


  int gl20_VehInspection_Timeout(gl20_info_t *gbinf, int sigid)
  {
	if(gbinf == NULL)
    {
        return 0;
    }


	if(sigid <  GL20_VEH_INSPECTION_MAX_NUM)
	{
		if(((gbinf->inspection.info[sigid]) && ((get_gl20_cantag() > dbc_getsig(gbinf->inspection.info[sigid])->message->time64)
		&& ((get_gl20_cantag() - dbc_getsig(gbinf->inspection.info[sigid])->message->time64 ) <= 2000))))
		{
			return 1;
		}
	}

	return 0;
  }

 int gl20_VehInspectionResponse_ACUSystem_set(gl20_info_t *gbinf, VehInspectionResponse_ACUSystem *des)
 {
	 VehInspectionResponse_ACUSystem *pobj = des;
	 int32_t tmp;
	 
	 if (pobj)
	 {
		 /* airbagSts */		
		 if(gl20_VehInspection_Timeout(gbinf, GL20_AIRBAGSTS))
		 {
			pobj->has_airbagSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_AIRBAGSTS])->curr_val;
			pobj->airbagSts = tmp;
		 }
	 }
	 return 0;	 
 }

 int gl20_VehInspectionResponse_PEPSSystem_set(gl20_info_t *gbinf, VehInspectionResponse_PEPSSystem *des)
 {
	 VehInspectionResponse_PEPSSystem *pobj = des;
	 int32_t tmp;
	 
	 if (pobj)
	 {
		 /* pepsSystemSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_PEPSSYSTEMSTS))
		 {
			pobj->has_pepsSystemSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_PEPSSYSTEMSTS])->curr_val;
			pobj->pepsSystemSts = tmp;
		 }
	 }
	 return 0;	 
 }

 int gl20_VehInspectionResponse_ESCLSystem_set(gl20_info_t *gbinf, VehInspectionResponse_ESCLSystem *des)
 {
	VehInspectionResponse_ESCLSystem *pobj = des;
	 int32_t tmp;
	 
	 if (pobj)
	 {
		 /* safetySts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_SAFETYSTS))
		 {
			pobj->has_safetySts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_SAFETYSTS])->curr_val;
			pobj->safetySts = tmp;
		 }
	 }
	 return 0; 
 }

 int gl20_VehInspectionResponse_VehicleBodySystem_set(gl20_info_t *gbinf, VehInspectionResponse_VehicleBodySystem *des)
 {
	VehInspectionResponse_VehicleBodySystem *pobj = des;
	 int32_t tmp;
	 
	 if (pobj)
	 {
		 /* washerFluid */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_WASHERFLUID))
		 {
			pobj->has_washerFluid = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_WASHERFLUID])->curr_val;
			pobj->washerFluid = tmp;
		 }
	 }
	 return 0;	 
 }

 int gl20_VehInspectionResponse_ElectronicRearviewMirrorSystem_set(gl20_info_t *gbinf, VehInspectionResponse_ElectronicRearviewMirrorSystem *des)
 {
	VehInspectionResponse_ElectronicRearviewMirrorSystem *pobj = des;
	 int32_t tmp;
	 
	 if (pobj)
	 {
		 /* frontRearviewMirror */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_FRONTREARVIEWMIRROR_LEVEL))
		 {
			pobj->has_frontRearviewMirror = 1;
			pobj->frontRearviewMirror.has_displayScreeErrLevel = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_FRONTREARVIEWMIRROR_LEVEL])->curr_val;
			pobj->frontRearviewMirror.displayScreeErrLevel = tmp;
			if(gl20_VehInspection_Timeout(gbinf, GL20_FRONTREARVIEWMIRROR_HIGH))
			{
				pobj->frontRearviewMirror.has_highTemp = 1;
				tmp = dbc_getsig(gbinf->inspection.info[GL20_FRONTREARVIEWMIRROR_HIGH])->curr_val;
				pobj->frontRearviewMirror.highTemp = tmp;
			}
			if(gl20_VehInspection_Timeout(gbinf, GL20_FRONTREARVIEWMIRROR_LOW))
			{
				pobj->frontRearviewMirror.has_lowTemp = 1;
				tmp = dbc_getsig(gbinf->inspection.info[GL20_FRONTREARVIEWMIRROR_LOW])->curr_val;
				pobj->frontRearviewMirror.lowTemp = tmp;
			}
		 }
         /* leftRearviewMirror */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_LEFTREARVIEWMIRROR_LEVEL))
		 {
				pobj->has_leftRearviewMirror = 1;
				pobj->leftRearviewMirror.has_displayScreeErrLevel = 1;
				tmp = dbc_getsig(gbinf->inspection.info[GL20_LEFTREARVIEWMIRROR_LEVEL])->curr_val;
				pobj->leftRearviewMirror.displayScreeErrLevel = tmp;
				if(gl20_VehInspection_Timeout(gbinf, GL20_LEFTREARVIEWMIRROR_HIGH))
				{
					pobj->leftRearviewMirror.has_highTemp = 1;
					tmp = dbc_getsig(gbinf->inspection.info[GL20_LEFTREARVIEWMIRROR_HIGH])->curr_val;
					pobj->leftRearviewMirror.highTemp = tmp;
				}
				if(gl20_VehInspection_Timeout(gbinf, GL20_LEFTREARVIEWMIRROR_LOW))
				{
					pobj->leftRearviewMirror.has_lowTemp = 1;
					tmp = dbc_getsig(gbinf->inspection.info[GL20_LEFTREARVIEWMIRROR_LOW])->curr_val;
					pobj->leftRearviewMirror.lowTemp = tmp;
				}
		 }
         /* rightRearviewMirror */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_RIGHTREARVIEWMIRROR_LEVEL))
		 {
			pobj->has_rightRearviewMirror = 1;
			pobj->rightRearviewMirror.has_displayScreeErrLevel = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_RIGHTREARVIEWMIRROR_LEVEL])->curr_val;
			pobj->rightRearviewMirror.displayScreeErrLevel = tmp;
			if(gl20_VehInspection_Timeout(gbinf, GL20_RIGHTREARVIEWMIRROR_HIGH))
			{
				pobj->rightRearviewMirror.has_highTemp = 1;
				tmp = dbc_getsig(gbinf->inspection.info[GL20_RIGHTREARVIEWMIRROR_HIGH])->curr_val;
				pobj->rightRearviewMirror.highTemp = tmp;
			}
			if(gl20_VehInspection_Timeout(gbinf, GL20_RIGHTREARVIEWMIRROR_LOW))
			{
				pobj->rightRearviewMirror.has_lowTemp = 1;
				tmp = dbc_getsig(gbinf->inspection.info[GL20_RIGHTREARVIEWMIRROR_LOW])->curr_val;
				pobj->rightRearviewMirror.lowTemp = tmp;
			}
		 }
	 }
	 return 0;	 
 }


static int gl20_VehInspectionResponse_tmpwarn_set(gl20_info_t *gbinf, VehInspectionResponse_TPMSData *des, int index)
{
    VehInspectionResponse_TPMSData *tyrepobj = des;

    int tyredata_index = 0;
	if (tyrepobj)
	{
        if (!gbinf->tpmsdata.bufno[GL20_VEHICLE_TIER_CNT*index])
        {
            ERROR( "gl20 VehicleParam tpmsdata index error, need to correct dbc");
            return -1;
        }

        if(index >= 10)
        {
           ERROR( "index is over ");
           return -1;
        }

        memset(tyrepobj, 0x0,sizeof(VehInspectionResponse_TPMSData));

        tyrepobj->has_locationId = 1;
        tyrepobj->locationId = TPMSdata_TAB[index].tireNO;
        
        // tyrepobj->has_tireWheelLocationID = 1;
        // tyrepobj->tireWheelLocationID = TPMSdata_TAB[index].wheelID;

        tyredata_index = GL20_VEHICLE_TIER_CNT * index;

        //胎压告警
        if (gbinf->tpmsdata.info[GL20_TPMSDATA_tirepresswarn + tyredata_index])
        {
            tyrepobj->has_tirePreSts = 1;
            tyrepobj->tirePreSts = dbc_getsig(gbinf->tpmsdata.info[GL20_TPMSDATA_tirepresswarn + tyredata_index])->curr_val;
        }

        //胎压传感器状态 
        tyrepobj-> has_tireSensorSts = 1;
        if (gbinf->tpmsdata.info[GL20_TPMSDATA_sensorSts + tyredata_index])
        {
            tyrepobj->tireSensorSts.has_sensorSts = 1;
            tyrepobj->tireSensorSts.sensorSts = dbc_getsig(gbinf->tpmsdata.info[GL20_TPMSDATA_sensorSts + tyredata_index])->curr_val;
        }


        if (gbinf->tpmsdata.info[GL20_TPMSDATA_BatterySts + tyredata_index])
        {
            tyrepobj->tireSensorSts. has_batterySts = 1;
            tyrepobj->tireSensorSts. batterySts= dbc_getsig(gbinf->tpmsdata.info[GL20_TPMSDATA_BatterySts + tyredata_index])->curr_val;
        }

        if (gbinf->tpmsdata.info[GL20_TPMSDATA_SingallMissingSts + tyredata_index])
        {
            tyrepobj->tireSensorSts. has_signalSts = 1;
            tyrepobj->tireSensorSts. signalSts = dbc_getsig(gbinf->tpmsdata.info[GL20_TPMSDATA_SingallMissingSts + tyredata_index])->curr_val;
        }

        if (gbinf->tpmsdata.info[GL20_TPMSDATA_SystemFault + tyredata_index])
        {
            tyrepobj->has_systemSts = 1;
            tyrepobj->systemSts = dbc_getsig(gbinf->tpmsdata.info[GL20_TPMSDATA_SystemFault + tyredata_index])->curr_val;
        }  

	}

	return 0;
}

int gl20_vehInspectionResponse_tpmswarn_set(gl20_info_t *gbinf, VehInspectionResponse_TPMSMonitorSystem *des)
{
    int tyrenum = 0; //轮胎数量
    int i;
    

    VehInspectionResponse_TPMSData *pobj = NULL;

    //DEBUG("tirenum:%d",gbinf->tpmsdata.cnt);
    tyrenum = gbinf->tpmsdata.tyrenum;
    if(!tyrenum  || tyrenum > 10)
    {
        return 0;
    }
    
    if ((pobj  = (VehInspectionResponse_TPMSData*) calloc(tyrenum , sizeof(VehInspectionResponse_TPMSData))) == NULL)
    {
         ERROR( "gl20 VehInspectionResponse calloc tpms is failed");
         return -1;
    }
    memset(pobj, 0, sizeof(VehInspectionResponse_TPMSData) * tyrenum);
    for (i = 0; i < tyrenum; i++)
    {
         memset(pobj + i, 0, sizeof(VehInspectionResponse_TPMSData));
         if (gl20_VehInspectionResponse_tmpwarn_set(gbinf, pobj + i, i))
         {
              ERROR( "gl20_ VehInspectionResponse VehicleParam_tiredata_set error");
              break;
         }
    }

    des->tireInfo_count = i;

    des->tireInfo = pobj;

    return i;

}

 int gl20_VehInspectionResponse_ElectronicHydraulicPowerSteeringSystem_set(gl20_info_t *gbinf, VehInspectionResponse_ElectronicHydraulicPowerSteeringSystem *des)
 {
	VehInspectionResponse_ElectronicHydraulicPowerSteeringSystem *pobj = des;
	 int32_t tmp;
	 
	 if (pobj)
	 {
		 /* lowPressureOilPumpWorkSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_LOWPRESSUREOILPUMPWORKSTS))
		 {
			pobj->has_lowPressureOilPumpWorkSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_LOWPRESSUREOILPUMPWORKSTS])->curr_val;
			pobj->lowPressureOilPumpWorkSts = tmp;
		 }
         /* faultSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_FAULTSTS))
		 {
			pobj->has_faultSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_FAULTSTS ])->curr_val;
			pobj->faultSts = tmp;
		 }
         /* warningLampSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_EHPS_WARNINGLAMPSTS))
		 {
			pobj->has_warningLampSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_EHPS_WARNINGLAMPSTS])->curr_val;
			pobj->warningLampSts = tmp;
		 }
        /* stopLampSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_EHPS_STOPLAMPSTS))
		 {
			pobj->has_stopLampSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_EHPS_STOPLAMPSTS])->curr_val;
			pobj->stopLampSts = tmp;
		 }
	 }
	 return 0;	 
 }

 int gl20_VehInspectionResponse_AirCompressorSystem_set(gl20_info_t *gbinf, VehInspectionResponse_AirCompressorSystem *des)
 {
	VehInspectionResponse_AirCompressorSystem *pobj = des;
	 int32_t tmp;
	 
	 if (pobj)
	 {
		 /* warningLampSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_IAPU_WARNINGLAMPSTS))
		 {
			pobj->has_warningLampSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_IAPU_WARNINGLAMPSTS])->curr_val;
			pobj->warningLampSts = tmp;
		 }
         /* stopLampSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_IAPU_STOPLAMPSTS))
		 {
			pobj->has_stopLampSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_IAPU_STOPLAMPSTS])->curr_val;
			pobj->stopLampSts = tmp;
		 }
	 }
	 return 0;	 
 }

 int gl20_VehInspectionResponse_EPBSystem_set(gl20_info_t *gbinf, VehInspectionResponse_EPBSystem *des)
 {
	VehInspectionResponse_EPBSystem *pobj = des;
	 int32_t tmp;
	 
	 if (pobj)
	 {
		 /* brakeSysErrSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_EPB_BRAKESYSERRSTS))
		 {
			pobj->has_brakeSysErrSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_EPB_BRAKESYSERRSTS])->curr_val;
			pobj->brakeSysErrSts = tmp;
		 }
         /* brakeShoeWearWarn */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_EPB_BRAKESHOEWEARWARN))
		 {
			pobj->has_brakeShoeWearWarn = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_EPB_BRAKESHOEWEARWARN])->curr_val;
			pobj->brakeShoeWearWarn = tmp;
		 }
         /* warningLampSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_EPB_WARNINGLAMPSTS))
		 {
			pobj->has_warningLampSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_EPB_WARNINGLAMPSTS])->curr_val;
			pobj->warningLampSts = tmp;
		 }
         /* stopLampSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_EPB_STOPLAMPSTS))
		 {
			pobj->has_stopLampSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_EPB_STOPLAMPSTS])->curr_val;
			pobj->stopLampSts = tmp;
		 }
         /* ebsRedLampSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_EPB_EBSREDLAMPSTS))
		 {
			pobj->has_ebsRedLampSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_EPB_EBSREDLAMPSTS])->curr_val;
			pobj->ebsRedLampSts = tmp;
		 }
         /* absAmberLampSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_EPB_ABSAMBERLAMPSTS))
		 {
			pobj->has_absAmberLampSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_EPB_ABSAMBERLAMPSTS])->curr_val;
			pobj->absAmberLampSts = tmp;
		 }
	 }
	 return 0;	 
 }

 int gl20_VehInspectionResponse_LowVoltageBatterySystem_set(gl20_info_t *gbinf, VehInspectionResponse_LowVoltageBatterySystem *des)
 {
	VehInspectionResponse_LowVoltageBatterySystem *pobj = des;
	 int32_t tmp;
	 
	 if (pobj)
	 {
		 /* firstBatteryDefect */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_FIRSTBATTERYDEFECT))
		 {
			pobj->has_firstBatteryDefect = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_FIRSTBATTERYDEFECT])->curr_val;
			pobj->firstBatteryDefect = tmp;
		 }
         /* secondBatteryDefect */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_SECONDBATTERYDEFECT))
		 {
			pobj->has_secondBatteryDefect = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_SECONDBATTERYDEFECT])->curr_val;
			pobj->secondBatteryDefect = tmp;
		 }
	 }
	 return 0;	 
 }

 int gl20_VehInspectionResponse_HighPressurePowerSystem_set(gl20_info_t *gbinf, VehInspectionResponse_HighPressurePowerSystem *des)
 {
	VehInspectionResponse_HighPressurePowerSystem *pobj = des;
	 int32_t tmp;
	 
	 if (pobj)
	 {
		 /* BMS_BattIsolationSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_HV_BMS_BATTISOLATIONSTS))
		 {
			pobj->has_vehicleInsulationSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_HV_BMS_BATTISOLATIONSTS])->curr_val;
			pobj->vehicleInsulationSts = tmp;
		 }
         /* BMS_BattIsolationFault */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_HV_BMS_BATTISOLATIONFAULT))
		 {
			pobj->has_insulationAlarm = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_HV_BMS_BATTISOLATIONFAULT])->curr_val;
			pobj->insulationAlarm = tmp;
		 }
		 /* PMS_IntelLockLoopSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_HV_PMS_INTELLOCKLOOPSTS))
		 {
			pobj->has_loopInterlockSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_HV_PMS_INTELLOCKLOOPSTS])->curr_val;
			pobj->loopInterlockSts = tmp;
		 }

		 /* MCU_Motor1FltLevel */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_MCU_MOTOR1FLTLEVEL))
		 {
			pobj->motorFaultInfo_count =1;
			if ((pobj->motorFaultInfo = (VehInspectionResponse_MotorFaultInfo*) calloc(1, sizeof(VehInspectionResponse_MotorFaultInfo))) == NULL)
			{
				ERROR( "gl20 calloc motorFaultInfo is failed");
				return -1;
			}
			pobj->motorFaultInfo[pobj->motorFaultInfo_count-1].motorId = pobj->motorFaultInfo_count;		
			pobj->motorFaultInfo[pobj->motorFaultInfo_count-1].has_faultLevel = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_MCU_MOTOR1FLTLEVEL])->curr_val;
			pobj->motorFaultInfo[pobj->motorFaultInfo_count-1].faultLevel = tmp;
		 }

		 /* MCU_Motor2FltLevel */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_MCU_MOTOR2FLTLEVEL))
		 {
			pobj->motorFaultInfo_count ++;
			if ((pobj->motorFaultInfo = (VehInspectionResponse_MotorFaultInfo*) realloc(pobj->motorFaultInfo,\
			pobj->motorFaultInfo_count*sizeof(VehInspectionResponse_MotorFaultInfo))) == NULL)
			{
				ERROR( "gl20 realloc MCU_Motor2FltLevel is failed");
				return -1;
			}

			if((&pobj->motorFaultInfo[pobj->motorFaultInfo_count-1]) && 
			(sizeof(pobj->motorFaultInfo[pobj->motorFaultInfo_count-1]) < sizeof(VehInspectionResponse_MotorFaultInfo)))
			{
				ERROR( "gl20 realloc MCU_Motor2FltLevel size is error.%u,%u",sizeof(pobj->motorFaultInfo[pobj->motorFaultInfo_count-1]) ,sizeof(VehInspectionResponse_MotorFaultInfo));
				return -1;
			}

			pobj->motorFaultInfo[pobj->motorFaultInfo_count-1].motorId = pobj->motorFaultInfo_count;		
			pobj->motorFaultInfo[pobj->motorFaultInfo_count-1].has_faultLevel = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_MCU_MOTOR2FLTLEVEL])->curr_val;
			pobj->motorFaultInfo[pobj->motorFaultInfo_count-1].faultLevel = tmp;
		 }

		 /* MCU_Motor3FltLevel */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_MCU_MOTOR3FLTLEVEL))
		 {
			pobj->motorFaultInfo_count ++;
			if ((pobj->motorFaultInfo = (VehInspectionResponse_MotorFaultInfo*) realloc(pobj->motorFaultInfo,\
			pobj->motorFaultInfo_count*sizeof(VehInspectionResponse_MotorFaultInfo))) == NULL)
			{
				ERROR( "gl20 realloc MCU_Motor3FltLevel is failed");
				return -1;
			}

			if((&pobj->motorFaultInfo[pobj->motorFaultInfo_count-1]) && 
			(sizeof(pobj->motorFaultInfo[pobj->motorFaultInfo_count-1]) < sizeof(VehInspectionResponse_MotorFaultInfo)))
			{
				ERROR( "gl20 realloc MCU_Motor3FltLevel size is error.%u,%u",sizeof(pobj->motorFaultInfo[pobj->motorFaultInfo_count-1]) ,sizeof(VehInspectionResponse_MotorFaultInfo));
				return -1;
			}
			pobj->motorFaultInfo[pobj->motorFaultInfo_count-1].motorId = pobj->motorFaultInfo_count;		
			pobj->motorFaultInfo[pobj->motorFaultInfo_count-1].has_faultLevel = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_MCU_MOTOR3FLTLEVEL])->curr_val;
			pobj->motorFaultInfo[pobj->motorFaultInfo_count-1].faultLevel = tmp;
		 }

		 /* MCU_Motor4FltLevel */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_MCU_MOTOR4FLTLEVEL))
		 {
			pobj->motorFaultInfo_count ++;
			if ((pobj->motorFaultInfo = (VehInspectionResponse_MotorFaultInfo*) realloc(pobj->motorFaultInfo,\
			pobj->motorFaultInfo_count*sizeof(VehInspectionResponse_MotorFaultInfo))) == NULL)
			{
				ERROR( "gl20 realloc MCU_Motor4FltLevel is failed");
				return -1;
			}

			if((&pobj->motorFaultInfo[pobj->motorFaultInfo_count-1]) && 
			(sizeof(pobj->motorFaultInfo[pobj->motorFaultInfo_count-1]) < sizeof(VehInspectionResponse_MotorFaultInfo)))
			{
				ERROR( "gl20 realloc MCU_Motor4FltLevel size is error.%u,%u",sizeof(pobj->motorFaultInfo[pobj->motorFaultInfo_count-1]) ,sizeof(VehInspectionResponse_MotorFaultInfo));
				return -1;
			}

			pobj->motorFaultInfo[pobj->motorFaultInfo_count-1].motorId = pobj->motorFaultInfo_count;		
			pobj->motorFaultInfo[pobj->motorFaultInfo_count-1].has_faultLevel = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_MCU_MOTOR4FLTLEVEL])->curr_val;
			pobj->motorFaultInfo[pobj->motorFaultInfo_count-1].faultLevel = tmp;
		 }

	 }
	 return 0;	 
 }

 int gl20_VehInspectionResponse_TCUSystem_set(gl20_info_t *gbinf, VehInspectionResponse_TCUSystem *des)
 {
	VehInspectionResponse_TCUSystem *pobj = des;
	 int32_t tmp;
	 
	 if (pobj)
	 {
		 /* transWarningIndicator */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_TCU_TRANSWARNINGiNDICATOR))
		 {
			pobj->has_transWarningIndicator = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_TCU_TRANSWARNINGiNDICATOR])->curr_val;
			pobj->transWarningIndicator = tmp;
		 }
		 /* workShopReq */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_TCU_WORKSHOPREQ))
		 {
			pobj->has_workShopReq = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_TCU_WORKSHOPREQ])->curr_val;
			pobj->workShopReq = tmp;
		 }
		 
         /* lowAirPre */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_LOWAIRPRE))
		 {
			pobj->has_lowAirPre = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_LOWAIRPRE])->curr_val;
			pobj->lowAirPre = tmp;
		 }

		 /* has_stopReq */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_TCU_STOPREQ))
		 {
			pobj->has_stopReq = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_TCU_STOPREQ])->curr_val;
			pobj->stopReq = tmp;
		 }
         /* has_transLowAirWarning */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_TCU_TRANSLOWAIRWARNING))
		 {
			pobj->has_transLowAirWarning = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_TCU_TRANSLOWAIRWARNING])->curr_val;
			pobj->transLowAirWarning = tmp;
		 }
	 }
	 return 0;	 
 }

 int gl20_VehInspectionResponse_EngineSystem_set(gl20_info_t *gbinf, VehInspectionResponse_EngineSystem *des)
 {
	VehInspectionResponse_EngineSystem *pobj = des;
	 int32_t tmp;
	 
	 if (pobj)
	 {
		 /* driverAlarmSystemSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_DRIVERALARMSYSTEMSTS))
		 {
			pobj->has_driverAlarmSystemSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_DRIVERALARMSYSTEMSTS])->curr_val;
			pobj->driverAlarmSystemSts = tmp;
		 }
         /* drivingPerformanceLimitationSystemSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_DRIVINGPERFORMANCELIMITIONSYSTEMSTS))
		 {
			pobj->has_drivingPerformanceLimitationSystemSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_DRIVINGPERFORMANCELIMITIONSYSTEMSTS])->curr_val;
			pobj->drivingPerformanceLimitationSystemSts = tmp;
		 }
         /* warningLampSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_EMS_WARNINGLAPMSTS))
		 {
			pobj->has_warningLampSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_EMS_WARNINGLAPMSTS])->curr_val;
			pobj->warningLampSts = tmp;
		 }
         /* stopLampSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_EMS_STOPLAMPSTS))
		 {
			pobj->has_stopLampSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_EMS_STOPLAMPSTS])->curr_val;
			pobj->stopLampSts = tmp;
		 }
         /* obdLampSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_OBDLAMPSTS))
		 {
			pobj->has_obdLampSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_OBDLAMPSTS])->curr_val;
			pobj->obdLampSts = tmp;
		 }
         /* airFilterRestLampSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_AIRFILTERRESTLAMPSTS))
		 {
			pobj->has_airFilterRestLampSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_AIRFILTERRESTLAMPSTS])->curr_val;
			pobj->airFilterRestLampSts = tmp;
		 }
         /* engOilPressureLowLampSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_ENGOILPRESSURELOWLAMPSTS))
		 {
			pobj->has_engOilPressureLowLampSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_ENGOILPRESSURELOWLAMPSTS])->curr_val;
			pobj->engOilPressureLowLampSts = tmp;
		 }
	 }
	 return 0;	 
 }

 int gl20_VehInspectionResponse_VehicleCoolingSystem_set(gl20_info_t *gbinf, VehInspectionResponse_VehicleCoolingSystem *des)
 {
	VehInspectionResponse_VehicleCoolingSystem *pobj = des;
	 int32_t tmp;
	 if (pobj)
	 {
		 /* electricDriveCircuitWaterPumpFaultLevel */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_ELECTRICDRIVECIRCUITWATERPUMPFAULTLEVERL))
		 {
			pobj->has_electricDriveCircuitWaterPumpFaultLevel = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_ELECTRICDRIVECIRCUITWATERPUMPFAULTLEVERL])->curr_val;
			pobj->electricDriveCircuitWaterPumpFaultLevel = tmp;
		 }
         /* extendedRangeCircuitWaterPumpFaultLevel */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_EXTENDEDRANGECIRCUITWATERPUMPFAULTLEVERL))
		 {
			pobj->has_extendedRangeCircuitWaterPumpFaultLevel = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_EXTENDEDRANGECIRCUITWATERPUMPFAULTLEVERL])->curr_val;
			pobj->extendedRangeCircuitWaterPumpFaultLevel = tmp;
		 }
         /* batteryCircuitWaterPumpFaultLevel */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_BATTERYCIRCUITWATERPUMPFAULTLEVEL))
		 {
			pobj->has_batteryCircuitWaterPumpFaultLevel = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_BATTERYCIRCUITWATERPUMPFAULTLEVEL])->curr_val;
			pobj->batteryCircuitWaterPumpFaultLevel = tmp;
		 }
         /* coolantLevelLowLampSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_COOLANTLEVELLOWLAMPSTS))
		 {
			pobj->has_coolantLevelLowLampSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_COOLANTLEVELLOWLAMPSTS])->curr_val;
			pobj->coolantLevelLowLampSts = tmp;
		 }
	 }
	 return 0;	 
 }

  int gl20_VehInspectionResponse_VehicleMalfunction_set(gl20_info_t *gbinf, VehInspectionResponse_VehicleMalfunction *des)
 {
	VehInspectionResponse_VehicleMalfunction *pobj = des;
	 int32_t tmp;
	 
	 if (pobj)
	 {
		 /* highVoltageSystemFaultLampSts */		
		 if (gl20_VehInspection_Timeout(gbinf, GL20_HIGHVOLTAGESYSTEMFAULTLAMSTS))
		 {
			pobj->has_highVoltageSystemFaultLampSts = 1;
			tmp = dbc_getsig(gbinf->inspection.info[GL20_HIGHVOLTAGESYSTEMFAULTLAMSTS])->curr_val;
			pobj->highVoltageSystemFaultLampSts = tmp;
		 }
	 }
	 return 0;	 
 }

  int gl20_VehInspection_Diag_Timeout(gl20_info_t *gbinf, int sigid, int value)
  {
	if(gbinf == NULL)
    {
        return 0;
    }

	if(sigid <  GL20_VEH_INSPECTION_DIAG_MAX_NUM)
	{
		if(((gbinf->inspection_diag.info[sigid]) && ((get_gl20_cantag() > dbc_getsig(gbinf->inspection_diag.info[sigid])->message->time64)
		&& ((get_gl20_cantag() - dbc_getsig(gbinf->inspection_diag.info[sigid])->message->time64 ) <= 2000)))
		&& (dbc_getsig(gbinf->inspection_diag.info[sigid])->curr_val == value))
		{
			return 1;
		}
	}

	return 0;
  }

  int gl20_VehInspection_Diag_Timeout_Not(gl20_info_t *gbinf, int sigid, int value)
  {
	if(gbinf == NULL)
    {
        return 0;
    }

	if(sigid <  GL20_VEH_INSPECTION_DIAG_MAX_NUM)
	{
		if(((gbinf->inspection_diag.info[sigid]) && ((get_gl20_cantag() > dbc_getsig(gbinf->inspection_diag.info[sigid])->message->time64)
		&& ((get_gl20_cantag() - dbc_getsig(gbinf->inspection_diag.info[sigid])->message->time64 ) <= 2000)))
		&& (dbc_getsig(gbinf->inspection_diag.info[sigid])->curr_val != value))
		{
			return 1;
		}
	}

	return 0;
  }
  int gl20_VehInspectionResponse_DiagnosticFaultList_set(gl20_info_t *gbinf, VehInspectionResponse *pobj)
 {
	//VehInspectionResponse_DiagnosticFaultReason *pobj = des;
	//int32_t tmp;
	 int32_t count = 0;
	 
	 if (pobj)
	 {
		 /* LR_TURN_LIGHT_OPEN_FAULT_ERR  左后转向灯开路故障 */		
		 if (gl20_VehInspection_Diag_Timeout(gbinf, GL20_CHZC_LRTURNLIGHTERR, 0x1))
		 {
			count = 1;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) calloc(1, sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc LR_TURN_LIGHT_OPEN_FAULT_ERR is failed");
				return -1;
			}
			ERROR("LR_TURN_LIGHT_OPEN_FAULT_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_LR_TURN_LIGHT_OPEN_FAULT_ERR;

		 }

		 /* LR_TURN_LIGHT_OPEN_SHORT_ERR  左后转向灯短路故障 */
		 if (gl20_VehInspection_Diag_Timeout(gbinf, GL20_CHZC_LRTURNLIGHTERR, 0x2))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc LR_TURN_LIGHT_OPEN_SHORT_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc LR_TURN_LIGHT_OPEN_SHORT_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("LR_TURN_LIGHT_OPEN_SHORT_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_LR_TURN_LIGHT_OPEN_SHORT_ERR;

		 }

		 /* RR_TURN_LIGHT_OPEN_FAULT_ERR   右后转向灯开路故障 */
		 if (gl20_VehInspection_Diag_Timeout(gbinf, GL20_CHZC_RRTURNLIGHTERR, 0x1))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc RR_TURN_LIGHT_OPEN_FAULT_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc RR_TURN_LIGHT_OPEN_FAULT_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("RR_TURN_LIGHT_OPEN_FAULT_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_RR_TURN_LIGHT_OPEN_FAULT_ERR;

		 }
		
		/* RR_TURN_LIGHT_OPEN_SHORT_ERR   右后转向灯短路故障 */
		 if (gl20_VehInspection_Diag_Timeout(gbinf, GL20_CHZC_RRTURNLIGHTERR, 0x2))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc RR_TURN_LIGHT_OPEN_SHORT_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc RR_TURN_LIGHT_OPEN_SHORT_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("RR_TURN_LIGHT_OPEN_SHORT_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_RR_TURN_LIGHT_OPEN_SHORT_ERR;

		 }

		/* REAR_FOG_LIGHT_SHORT_FAULT     主车后雾灯短路故障 */
		 if (gl20_VehInspection_Diag_Timeout(gbinf, GL20_CHZC_REARFOGLIGHTERR, 0x2))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc REAR_FOG_LIGHT_SHORT_FAULT is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc REAR_FOG_LIGHT_SHORT_FAULT size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("REAR_FOG_LIGHT_SHORT_FAULT");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_REAR_FOG_LIGHT_SHORT_FAULT;

		 }
		
		/* BRAKE_LIGHT_OPEN_FAULT_ERR     主车制动灯开路故障 */
		 if (gl20_VehInspection_Diag_Timeout(gbinf, GL20_CHZC_BRAKLIGHTERR, 0x1))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc BRAKE_LIGHT_OPEN_FAULT_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc BRAKE_LIGHT_OPEN_FAULT_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("BRAKE_LIGHT_OPEN_FAULT_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_BRAKE_LIGHT_OPEN_FAULT_ERR;

		 }

		/* BRAKE_LIGHT_SHORT_FAULT_ERR    主车制动灯短路故障 */
		 if (gl20_VehInspection_Diag_Timeout(gbinf, GL20_CHZC_BRAKLIGHTERR, 0x2))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc BRAKE_LIGHT_SHORT_FAULT_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc BRAKE_LIGHT_SHORT_FAULT_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("BRAKE_LIGHT_SHORT_FAULT_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_BRAKE_LIGHT_SHORT_FAULT_ERR;

		 }

		/* TRAILER_R_TURN_LIGHT_OPEN_FAULT_ERR   挂车右转向灯开路故障 */
		 if (gl20_VehInspection_Diag_Timeout(gbinf, GL20_CHZC_TRAILERRTURNLIGHTERR, 0x1))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc TRAILER_R_TURN_LIGHT_OPEN_FAULT_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc TRAILER_R_TURN_LIGHT_OPEN_FAULT_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("TRAILER_R_TURN_LIGHT_OPEN_FAULT_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_TRAILER_R_TURN_LIGHT_OPEN_FAULT_ERR;

		 }		

		/* TRAILER_R_TURN_LIGHT_SHORT_FAULT_ERR   挂车右转向灯短路故障 */
		 if (gl20_VehInspection_Diag_Timeout(gbinf, GL20_CHZC_TRAILERRTURNLIGHTERR, 0x2))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc TRAILER_R_TURN_LIGHT_SHORT_FAULT_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc TRAILER_R_TURN_LIGHT_SHORT_FAULT_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("TRAILER_R_TURN_LIGHT_SHORT_FAULT_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_TRAILER_R_TURN_LIGHT_SHORT_FAULT_ERR;

		 }

		/* TRAILER_BRAKE_LIGHT_OPEN_FAULT_ERR   挂车制动灯开路故障 */
		 if (gl20_VehInspection_Diag_Timeout(gbinf, GL20_CHZC_TRAILERBRAKLIGHTERR, 0x1))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc TRAILER_BRAKE_LIGHT_OPEN_FAULT_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc TRAILER_BRAKE_LIGHT_OPEN_FAULT_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("TRAILER_BRAKE_LIGHT_OPEN_FAULT_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_TRAILER_BRAKE_LIGHT_OPEN_FAULT_ERR;

		 }

		/* TRAILER_BRAKE_LIGHT_SHORT_FAULT_ERR   挂车制动灯短路故障 */
		 if (gl20_VehInspection_Diag_Timeout(gbinf, GL20_CHZC_TRAILERBRAKLIGHTERR, 0x2))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc TRAILER_BRAKE_LIGHT_SHORT_FAULT_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc TRAILER_BRAKE_LIGHT_SHORT_FAULT_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("TRAILER_BRAKE_LIGHT_SHORT_FAULT_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_TRAILER_BRAKE_LIGHT_SHORT_FAULT_ERR;

		 }

		/* L_MID_FRONT_TURN_LIGHT_ERR    左中、左前转向灯短路或开路 */
		 if (gl20_VehInspection_Diag_Timeout(gbinf, GL20_CZC_LTURNLIGHTERR, 0x1))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc L_MID_FRONT_TURN_LIGHT_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc L_MID_FRONT_TURN_LIGHT_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("L_MID_FRONT_TURN_LIGHT_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_L_MID_FRONT_TURN_LIGHT_ERR;

		 }

		/* R_MID_FRONT_TURN_LIGHT_ERR    右中、右前转向灯短路或开路 */
		 if (gl20_VehInspection_Diag_Timeout(gbinf, GL20_CZC_RTURNLIGHTERR, 0x1))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc R_MID_FRONT_TURN_LIGHT_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc R_MID_FRONT_TURN_LIGHT_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("R_MID_FRONT_TURN_LIGHT_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_R_MID_FRONT_TURN_LIGHT_ERR;

		 }

		/* LR_LOW_BEAM_LIGHT_ERR    左、右近光灯短路故障 */
		 if (gl20_VehInspection_Diag_Timeout(gbinf, GL20_CZC_LOWBEAMLIGHTERR, 0x1))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc LR_LOW_BEAM_LIGHT_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc LR_LOW_BEAM_LIGHT_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("LR_LOW_BEAM_LIGHT_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_LR_LOW_BEAM_LIGHT_ERR;

		 }

		/* LR_HIGH_BEAM_LIGHT_ERR    左、右远光灯短路故障 */
		 if (gl20_VehInspection_Diag_Timeout(gbinf, GL20_CZC_HIGHBEAMLIGHTERR, 0x1))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc LR_HIGH_BEAM_LIGHT_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc LR_HIGH_BEAM_LIGHT_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("LR_HIGH_BEAM_LIGHT_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_LR_HIGH_BEAM_LIGHT_ERR;

		 }

		/* LR_FRONT_FOG_LIGHT_ERR   左、右前雾灯短路故障 */
		 if (gl20_VehInspection_Diag_Timeout(gbinf, GL20_CZC_FRONTFOGLIGHTERR, 0x1))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc LR_FRONT_FOG_LIGHT_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc LR_FRONT_FOG_LIGHT_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("LR_FRONT_FOG_LIGHT_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_LR_FRONT_FOG_LIGHT_ERR;

		 }

		/* HIGH_VOLTAGE_BATTERY_SYSTEM   高压电池系统存在故障 */
		 if ((gl20_VehInspection_Diag_Timeout(gbinf, GL20_BMS_FAULTLEVEL, 0x3)) && (gl20_VehInspection_Diag_Timeout(gbinf, GL20_BMS_SUBFLTLEVELL, 0x3)))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc HIGH_VOLTAGE_BATTERY_SYSTEM is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc HIGH_VOLTAGE_BATTERY_SYSTEM size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("HIGH_VOLTAGE_BATTERY_SYSTEM");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_HIGH_VOLTAGE_BATTERY_SYSTEM;

		 }

		/* DCDC_ERR   直流逆变器DCDC系统故障 */
		 if ((gl20_VehInspection_Diag_Timeout(gbinf, GL20_DCDC_24V_OUTOVERVOLT, 0x1)) || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_DCDC_24V_OUTOVERCURR, 0x1)))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc DCDC_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc DCDC_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("DCDC_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_DCDC_ERR;

		 }

		/* BDCAC_ERR   制动辅驱BDCAC系统故障 */
		 if ((gl20_VehInspection_Diag_Timeout(gbinf, GL20_BDCAC_OUTOVERCURR, 0x1)) || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_BDCAC_EMOVERLOADFAULT, 0x1))
		  || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_BDCAC_EMOUTLACKPHSFLT, 0x1)) || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_BDCAC_EMLOCKROTFAULT, 0x1)))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc BDCAC_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc BDCAC_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("BDCAC_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_BDCAC_ERR;

		 }

		/* SDCAC_ERR   转向辅驱SDCAC系统故障 */
		if ((gl20_VehInspection_Diag_Timeout(gbinf, GL20_SDCAC_OUTOVERCURR, 0x1)) || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_SDCAC_EMOVERLOADFAULT, 0x1))
		  || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_SDCAC_EMOUTLACKPHSFLT, 0x1)) || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_SDCAC_EMLOCKROTFAULT, 0x1)))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc SDCAC_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc SDCAC_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("SDCAC_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_SDCAC_ERR;

		 }

		/* GCU_ERR   发电机控制单元GCU系统故障 */
		 if ((gl20_VehInspection_Diag_Timeout(gbinf, GL20_GCU_MOTORSYSOVERCURRTALARM, 0x1)) || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_GCU_MOTORSPDHIGHALARM, 0x1))
		  || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_GCU_ROTATEINVERTERFLT, 0x1)) || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_GCU_MOTORUCURRSENSORFLT, 0x1))
		  || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_GCU_IGBTFLT, 0x1)))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc GCU_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc GCU_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("GCU_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_GCU_ERR;

		 }

		/* EBS_ERR   EBS电子制动系统故障 */
		 if ((gl20_VehInspection_Diag_Timeout(gbinf, GL20_EBS_REDWARNINGSIGNAL, 0x1)) || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_ABS_AMBERWARNINGSTATE, 0x1))
		  || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_EBS_ABS_FULLYOPERATIONAL, 0x0)))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc EBS_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc EBS_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("EBS_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_EBS_ERR;

		 }

		/* EHPS_ERR   助力转向系统EHPS系统故障 */
		 if ((gl20_VehInspection_Diag_Timeout(gbinf, GL20_EHPS_G_REDSTOPLAMPSTS, 0x2)) || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_EHPS_G_AMBERWARNINGLAMPSTS, 0x3))
			 || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_EHPS_P_LPWORKSTS, 0x0)) || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_EHPS_P_LPWORKSTS, 0x1))
			 || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_EHPS_P_LPWORKSTS, 0x3)) || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_PMS_SDCACSTOPFAULT, 0x1))
			 || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_PMS_SDCACSTOPFAULT, 0x2)))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc EHPS_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc EHPS_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("EHPS_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_EHPS_ERR;

		 }

		/* EPB_ERR   电子驻车系统EPB系统故障 */
		 if ((gl20_VehInspection_Diag_Timeout(gbinf, GL20_EPB_REDSTOPLAMPSTATUS, 0x1)) || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_EPB_AMBERWARNLAMPSTATUS, 0x1)))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc EPB_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc EPB_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("EPB_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_EPB_ERR;

		 }

		/* TCU_ERR   换挡控制器TCU系统故障 */
		 if ((gl20_VehInspection_Diag_Timeout(gbinf, GL20_TCU_WORKSHOPREQ_DIAG, 0x1)) || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_TCU_STOPREQ_DIAG, 0x1))
		  || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_TCU_TRANSWARNINGINDICATOR_DIAG, 0x1)) || (gl20_VehInspection_Diag_Timeout(gbinf, GL20_TCU_TRANSWARNINGINDICATOR_DIAG, 0x2)))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc TCU_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc TCU_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("TCU_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_TCU_ERR;

		 }

		/* DR_ERR   缓速器控制DR系统故障 */
		 if ((gl20_VehInspection_Diag_Timeout_Not(gbinf, GL20_DR_DM1_SPN_LOW_8, 0x0)) || (gl20_VehInspection_Diag_Timeout_Not(gbinf, GL20_DR_DM1_SPN_SECOND_BYTE, 0x0))
		  || (gl20_VehInspection_Diag_Timeout_Not(gbinf, GL20_DR_FMI, 0x0)) || (gl20_VehInspection_Diag_Timeout_Not(gbinf, GL20_DR_DM1_SPN_HIGH_3, 0x0)))
		 {
			count++;
			if ((pobj->diagnosticFaultList = (VehInspectionResponse_DiagnosticFaultReason*) realloc(pobj->diagnosticFaultList,\
			count*sizeof(VehInspectionResponse_DiagnosticFaultReason))) == NULL)
			{
				ERROR( "gl20 calloc DR_ERR is failed");
				return -1;
			}

			if((&pobj->diagnosticFaultList[count-1]) && 
			(sizeof(pobj->diagnosticFaultList[count-1]) < sizeof(VehInspectionResponse_DiagnosticFaultReason)))
			{
				ERROR( "gl20 realloc DR_ERR size is error.%u,%u",sizeof(pobj->diagnosticFaultList[count-1]) ,sizeof(VehInspectionResponse_DiagnosticFaultReason));
				return -1;
			}
			ERROR("DR_ERR");
			pobj->diagnosticFaultList[count-1] = VehInspectionResponse_DiagnosticFaultReason_DR_ERR;

		 }

		pobj->diagnosticFaultList_count = count;
		INFOR("pobj->diagnosticFaultList_count : %d",pobj->diagnosticFaultList_count);
	 }
		#if 0
		 pobj->diagnosticFaultList_count = count;
		INFOR("pobj->diagnosticFaultList_count : %d",pobj->diagnosticFaultList_count);
		#endif
	 return 0;	 
 }



  int gl20_DrivingBehaviourStatus_get_alarmInfo(gl20_info_t *gbinf, int sigid, int value)
  {
	if(gbinf == NULL)
    {
        return 0;
    }

	if(sigid <  GL20_VEH_INSPECTION_DIAG_MAX_NUM)
	{
		if(((gbinf->inspection_diag.info[sigid]) ) && ((dbc_getsig(gbinf->inspection_diag.info[sigid])->message->time64 > 0))
		&& (dbc_getsig(gbinf->inspection_diag.info[sigid])->hold_val == value))
		{
			return 1;
		}
	}

	return 0;
  }

  int gl20_DrivingBehaviourStatus_get_alarmInfo_Not(gl20_info_t *gbinf, int sigid, int value)
  {
	if(gbinf == NULL)
    {
        return 0;
    }

	if(sigid <  GL20_VEH_INSPECTION_DIAG_MAX_NUM)
	{
		if((gbinf->inspection_diag.info[sigid]) && ((dbc_getsig(gbinf->inspection_diag.info[sigid])->message->time64 > 0))
		&& (dbc_getsig(gbinf->inspection_diag.info[sigid])->hold_val != value))
		{
			return 1;
		}
	}

	return 0;
  }
int gl20_pb_release_DrivingBehaviourStatus_alarmInfo(VehicleParam *vehiclepobj)
{
    if(vehiclepobj != NULL)
    {
		for(int i =0;i < vehiclepobj->additionalVehicleStatus.drivingBehaviourStatus.alarmInfo_count;i++)
		{
			if(vehiclepobj->additionalVehicleStatus.drivingBehaviourStatus.alarmInfo[i])
            free(vehiclepobj->additionalVehicleStatus.drivingBehaviourStatus.alarmInfo[i]);
		}

        if(vehiclepobj->additionalVehicleStatus.drivingBehaviourStatus.alarmInfo)
             free(vehiclepobj->additionalVehicleStatus.drivingBehaviourStatus.alarmInfo);
    }

    return 0;
} 

int gl20_Notification_get_alarmInfo(gl20_notifi_t *notifi_inf, int sigid, int value)
{
	if(notifi_inf == NULL)
    {
        return 0;
    }

	if(sigid <  GL20_MAX_NOTIFICATION_INFO)
	{
		if(((notifi_inf->info[sigid]) ) && ((dbc_getsig(notifi_inf->info[sigid])->message->time64 > 0))
		&& (dbc_getsig(notifi_inf->info[sigid])->hold_val == value))
		{
			return 1;
		}
	}

	if(sigid ==  GL20_NOTIFICATION_ALARM_PCW)
	{
		if(((notifi_inf->dribehchk_info[sigid]) ) && ((dbc_getsig(notifi_inf->dribehchk_info[sigid])->message->time64 > 0))
		&& (dbc_getsig(notifi_inf->dribehchk_info[sigid])->hold_val == value))
		{
			return 1;
		}
	}

	return 0;
}

int gl20_DrivingBehaviourStatus_alarmInfo_set(gl20_info_t *gbinf, VehicleParam_DrivingBehaviourStatus *pobj)
{
	gl20_notifi_t *gl20_dribehinf = get_gl20_notifi_info();
	
	 if(!gl20_data_get_powermode())
	 {
		return 0;
	 }

	 if (pobj)
	 {
		pobj->alarmInfo_count = 1;
		unsigned cnt = 1;
		uint64_t alarmInfo  = 0;

		pobj->alarmInfo = calloc(pobj->alarmInfo_count,sizeof(pb_bytes_array_t *));
		if(!pobj->alarmInfo)
        {
            ERROR( "gl20 calloc p_alarmInfo is failed");
		 	return -1;
        }

        pobj->alarmInfo[0] = ((pb_bytes_array_t *)calloc(1,PB_BYTES_ARRAY_T_ALLOCSIZE(sizeof(alarmInfo))));

		if(!pobj->alarmInfo[0])
        {
            ERROR( "gl20 calloc p_alarmInfo[0] is failed");
		 	return -1;
        }
        else
        {
            pobj->alarmInfo[0]->size = sizeof(alarmInfo);
            
			/* LR_TURN_LIGHT_OPEN_FAULT_ERR  左后转向灯开路故障 */		
			if (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_CHZC_LRTURNLIGHTERR, 0x1))
			{
				alarmInfo |= 1 << cnt;
			}

			cnt ++;
			/* LR_TURN_LIGHT_OPEN_SHORT_ERR  左后转向灯短路故障 */
			if (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_CHZC_LRTURNLIGHTERR, 0x2))
			{
				alarmInfo |= 1 << cnt;
			}
			cnt ++;
			/* RR_TURN_LIGHT_OPEN_FAULT_ERR   右后转向灯开路故障 */
			if (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_CHZC_RRTURNLIGHTERR, 0x1))
			{
				alarmInfo |= 1 << cnt;
			}
			cnt ++;
		/* RR_TURN_LIGHT_OPEN_SHORT_ERR   右后转向灯短路故障 */
			if (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_CHZC_RRTURNLIGHTERR, 0x2))
			{
				alarmInfo |= 1 << cnt;
			}

			cnt ++;
		/* REAR_FOG_LIGHT_SHORT_FAULT     主车后雾灯短路故障 */
			if (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_CHZC_REARFOGLIGHTERR, 0x2))
			{
				alarmInfo |= 1 << cnt;
			}
			cnt ++;
		/* BRAKE_LIGHT_OPEN_FAULT_ERR     主车制动灯开路故障 */
			if (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_CHZC_BRAKLIGHTERR, 0x1))
			{
				alarmInfo |= 1 << cnt;
			}
			cnt ++;
		/* BRAKE_LIGHT_SHORT_FAULT_ERR    主车制动灯短路故障 */
			if (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_CHZC_BRAKLIGHTERR, 0x2))
			{
				alarmInfo |= 1 << cnt;
			}
			cnt ++;
		/* TRAILER_R_TURN_LIGHT_OPEN_FAULT_ERR   挂车右转向灯开路故障 */
			if (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_CHZC_TRAILERRTURNLIGHTERR, 0x1))
			{
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;
		/* TRAILER_R_TURN_LIGHT_SHORT_FAULT_ERR   挂车右转向灯短路故障 */
			if (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_CHZC_TRAILERRTURNLIGHTERR, 0x2))
			{
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;

		/* TRAILER_BRAKE_LIGHT_OPEN_FAULT_ERR   挂车制动灯开路故障 */
			if (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_CHZC_TRAILERBRAKLIGHTERR, 0x1))
			{
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;

		/* TRAILER_BRAKE_LIGHT_SHORT_FAULT_ERR   挂车制动灯短路故障 */
			if (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_CHZC_TRAILERBRAKLIGHTERR, 0x2))
			{
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;

		/* L_MID_FRONT_TURN_LIGHT_ERR    左中、左前转向灯短路或开路 */
			if (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_CZC_LTURNLIGHTERR, 0x1))
			{
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;
		/* R_MID_FRONT_TURN_LIGHT_ERR    右中、右前转向灯短路或开路 */
			if (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_CZC_RTURNLIGHTERR, 0x1))
			{
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;
			/* LR_LOW_BEAM_LIGHT_ERR    左、右近光灯短路故障 */
			if (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_CZC_LOWBEAMLIGHTERR, 0x1))
			{

				alarmInfo |= 1 << cnt;
			}		
			cnt ++;


		/* LR_HIGH_BEAM_LIGHT_ERR    左、右远光灯短路故障 */
			if (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_CZC_HIGHBEAMLIGHTERR, 0x1))
			{
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;

		/* LR_FRONT_FOG_LIGHT_ERR   左、右前雾灯短路故障 */
			if (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_CZC_FRONTFOGLIGHTERR, 0x1))
			{
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;

		/* HIGH_VOLTAGE_BATTERY_SYSTEM   高压电池系统存在故障 */
			if ((gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_BMS_FAULTLEVEL, 0x3)) 
			&& (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_BMS_SUBFLTLEVELL, 0x3)))
			{
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;

		/* DCDC_ERR   直流逆变器DCDC系统故障 */
			if ((gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_DCDC_24V_OUTOVERVOLT, 0x1)) 
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_DCDC_24V_OUTOVERCURR, 0x1)))
			{
				
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;

		/* BDCAC_ERR   制动辅驱BDCAC系统故障 */
			if ((gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_BDCAC_OUTOVERCURR, 0x1)) 
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_BDCAC_EMOVERLOADFAULT, 0x1))
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_BDCAC_EMOUTLACKPHSFLT, 0x1)) 
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_BDCAC_EMLOCKROTFAULT, 0x1)))
			{
				
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;

		/* SDCAC_ERR   转向辅驱SDCAC系统故障 */
			if ((gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_SDCAC_OUTOVERCURR, 0x1)) 
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_SDCAC_EMOVERLOADFAULT, 0x1))
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_SDCAC_EMOUTLACKPHSFLT, 0x1)) 
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_SDCAC_EMLOCKROTFAULT, 0x1)))
			{
				
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;

		/* GCU_ERR   发电机控制单元GCU系统故障 */
			if ((gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_GCU_MOTORSYSOVERCURRTALARM, 0x1)) 
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_GCU_MOTORSPDHIGHALARM, 0x1))
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_GCU_ROTATEINVERTERFLT, 0x1))
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_GCU_MOTORUCURRSENSORFLT, 0x1))
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_GCU_IGBTFLT, 0x1)))
			{
				
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;

			/* EBS_ERR   EBS电子制动系统故障 */
			if ((gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_EBS_REDWARNINGSIGNAL, 0x1)) 
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_ABS_AMBERWARNINGSTATE, 0x1))
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_EBS_ABS_FULLYOPERATIONAL, 0x0)))
			{
				
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;

		/* EHPS_ERR   助力转向系统EHPS系统故障 */
			if ((gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_EHPS_G_REDSTOPLAMPSTS, 0x1)) 
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_EHPS_G_REDSTOPLAMPSTS, 0x2))
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_EHPS_G_REDSTOPLAMPSTS, 0x3)) 
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_EHPS_G_AMBERWARNINGLAMPSTS, 0x1))
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_EHPS_G_AMBERWARNINGLAMPSTS, 0x2)) 
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_EHPS_P_LPWORKSTS, 0x0))
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_EHPS_P_LPWORKSTS, 0x1)) 
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_EHPS_P_LPWORKSTS, 0x3))
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_PMS_SDCACSTOPFAULT, 0x1)) 
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_PMS_SDCACSTOPFAULT, 0x2)))
			{
				
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;

		/* EPB_ERR   电子驻车系统EPB系统故障 */
			if ((gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_EPB_REDSTOPLAMPSTATUS, 0x1)) 
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_EPB_AMBERWARNLAMPSTATUS, 0x1)))
			{
				
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;

		/* TCU_ERR   换挡控制器TCU系统故障 */
			if ((gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_TCU_WORKSHOPREQ_DIAG, 0x1)) 
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_TCU_STOPREQ_DIAG, 0x1))
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_TCU_TRANSWARNINGINDICATOR_DIAG, 0x1)) 
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo(gbinf, GL20_TCU_TRANSWARNINGINDICATOR_DIAG, 0x2)))
			{
				
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;

		/* DR_ERR   缓速器控制DR系统故障 */
			if ((gl20_DrivingBehaviourStatus_get_alarmInfo_Not(gbinf, GL20_DR_DM1_SPN_LOW_8, 0x0)) 
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo_Not(gbinf, GL20_DR_DM1_SPN_SECOND_BYTE, 0x0))
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo_Not(gbinf, GL20_DR_FMI, 0x0)) 
			|| (gl20_DrivingBehaviourStatus_get_alarmInfo_Not(gbinf, GL20_DR_DM1_SPN_HIGH_3, 0x0)))
			{
				alarmInfo |= 1 << cnt;
			}		
			cnt ++;

		/* 超速告警 */
			if (gl20_Notification_get_alarmInfo(gl20_dribehinf, GL20_NOTIFICATION_OVERSPEED, 0x1)) 
			{
				alarmInfo |= 1 << cnt;
			}
			cnt ++;

		/* 超速预警 */
			if (gl20_Notification_get_alarmInfo(gl20_dribehinf, GL20_NOTIFICATION_OVERSPEED_EARLY, 0x1)) 
			{
				alarmInfo |= 1 << cnt;
			}
			cnt ++;

		/* 疲劳驾驶告警 */
			if (gl20_Notification_get_alarmInfo(gl20_dribehinf, GL20_NOTIFICATION_LOWOIL_TIRED, 0x1)) 
			{
				alarmInfo |= 1 << cnt;
			}
			cnt ++;

		/* 疲劳驾驶预警 */
			if (gl20_Notification_get_alarmInfo(gl20_dribehinf, GL20_NOTIFICATION_LOWOIL_TIRED_EARLY, 0x1)) 
			{
				alarmInfo |= 1 << cnt;
			}
			cnt ++;

		/* 前向碰撞报警 */
			if ((gl20_Notification_get_alarmInfo(gl20_dribehinf, GL20_NOTIFICATION_LOWOIL_ALARM_FCW, 0x5))
			|| (gl20_Notification_get_alarmInfo(gl20_dribehinf, GL20_NOTIFICATION_LOWOIL_ALARM_FCW, 0x6))
			|| (gl20_Notification_get_alarmInfo(gl20_dribehinf, GL20_NOTIFICATION_LOWOIL_ALARM_FCW, 0x7))) 
			{
				alarmInfo |= 1 << cnt;
			}
			cnt ++;

		/* 行人碰撞报警 */
			if (((gl20_Notification_get_alarmInfo(gl20_dribehinf, GL20_NOTIFICATION_LOWOIL_ALARM_FCW, 0x5))
			|| (gl20_Notification_get_alarmInfo(gl20_dribehinf, GL20_NOTIFICATION_LOWOIL_ALARM_FCW, 0x6))
			|| (gl20_Notification_get_alarmInfo(gl20_dribehinf, GL20_NOTIFICATION_LOWOIL_ALARM_FCW, 0x7)))
			&& ((gl20_Notification_get_alarmInfo(gl20_dribehinf, GL20_NOTIFICATION_ALARM_PCW, 0x2)) 
			|| (gl20_Notification_get_alarmInfo(gl20_dribehinf, GL20_NOTIFICATION_ALARM_PCW, 0x4))))
			{
				alarmInfo |= 1 << cnt;
			}
			cnt ++;

		/* 道路标识超限报警 */
			if (gl20_Notification_get_alarmInfo(gl20_dribehinf, GL20_NOTIFICATION_LOWOIL_ROAD, 0x1)) 
			{
				alarmInfo |= 1 << cnt;
			}
			cnt ++;

		/* 左车道偏移告警 */
			if (gl20_Notification_get_alarmInfo(gl20_dribehinf, GL20_NOTIFICATION_LOWOIL_LEFT, 0x1)) 
			{
				alarmInfo |= 1 << cnt;
			}
			cnt ++;

		/* 行人碰撞报警 */
			if (gl20_Notification_get_alarmInfo(gl20_dribehinf, GL20_NOTIFICATION_LOWOIL_RIGHT, 0x1)) 
			{
				alarmInfo |= 1 << cnt;
			}
			cnt ++;
			
			memcpy(pobj->alarmInfo[0]->bytes,(char*)&alarmInfo,sizeof(alarmInfo));
		}
	 }
	 
	 return 0;	 
 }


int gl20_VehicleParam_vehInspectionResponse_pack( VehInspectionResponse *des,gl20_info_t *gbinf)
{

    VehInspectionResponse *pobj = des;
    unsigned tpms_num;

    //gl20_info_t *gbinf = get_gl20_info();
    
    if(gbinf == NULL)
    {
        return -1;
    }

    if (pobj)
    {
        
        pobj->reportType = gl20_get_vehi_inspect_type();
         /* 安全气囊系统 */
		 if(gl20_VehInspectionResponse_ACUSystem_set(gbinf, &pobj->acuSystem))
		 {
			 ERROR( "gl20 VehInspectionResponse_ACUSystem set error");
			 return -1;
		 }
		 pobj->has_acuSystem = 1;
		 /* 无钥匙进入启动系统 */
		 if(gl20_VehInspectionResponse_PEPSSystem_set(gbinf, &pobj->pepsSystem))
		 {
			 ERROR( "gl20 VehInspectionResponse_PEPSSystem set error");
			 return -1;
		 }
		 pobj->has_pepsSystem = 1;	
         /* 电子转向柱锁 */
		 if(gl20_VehInspectionResponse_ESCLSystem_set(gbinf, &pobj->esclSystem))
		 {
			 ERROR( "gl20 VehInspectionResponse_ESCLSystem set error");
			 return -1;
		 }
		 pobj->has_esclSystem = 1;	        
         /* 车身系统 */
         if(gl20_VehInspectionResponse_VehicleBodySystem_set(gbinf, &pobj->vehicleBody))
		 {
			 ERROR( "gl20 VehInspectionResponse_VehicleBodySystem set error");
			 return -1;
		 }
		 pobj->has_vehicleBody = 1;		 
         /* 电子后视镜 */
         if(gl20_VehInspectionResponse_ElectronicRearviewMirrorSystem_set(gbinf, &pobj->electronicRearviewMirror))
		 {
			 ERROR( "gl20 VehInspectionResponse_ElectronicRearviewMirrorSystem set error");
			 return -1;
		 }
		 pobj->has_electronicRearviewMirror = 1;
		//胎压告警信息；
        pobj->has_tpmsMonitor= 1;  
        if((tpms_num = gl20_vehInspectionResponse_tpmswarn_set(gbinf, &pobj->tpmsMonitor)) < 0)
        {
            ERROR( "gl20 VehicleParam tpmsdata set error");
            return -1;
        }

         /* 电子液压动力转向系统 */
         if(gl20_VehInspectionResponse_ElectronicHydraulicPowerSteeringSystem_set(gbinf, &pobj->steeringInfo))
		 {
			 ERROR( "gl20 VehInspectionResponse_ElectronicHydraulicPowerSteeringSystem set error");
			 return -1;
		 }
		 pobj->has_steeringInfo = 1;
         /* 空气压缩机系统 */
         if(gl20_VehInspectionResponse_AirCompressorSystem_set(gbinf, &pobj->airCompressor))
		 {
			 ERROR( "gl20 VehInspectionResponse_AirCompressorSystem set error");
			 return -1;
		 }
		 pobj->has_airCompressor = 1;
         /* 制动系统 */
         if(gl20_VehInspectionResponse_EPBSystem_set(gbinf, &pobj->brakeSystem))
		 {
			 ERROR( "gl20 VehInspectionResponse_EPBSystem set error");
			 return -1;
		 }
		 pobj->has_brakeSystem = 1;	
         /* 低压蓄电池系统 */
         if(gl20_VehInspectionResponse_LowVoltageBatterySystem_set(gbinf, &pobj->lowVoltageBattery))
		 {
			 ERROR( "gl20 VehInspectionResponse_LowVoltageBatterySystem set error");
			 return -1;
		 }
		 pobj->has_lowVoltageBattery = 1;	
         /* 高压动力系统 */
         if(gl20_VehInspectionResponse_HighPressurePowerSystem_set(gbinf, &pobj->highPressurePowerSystem))
		 {
			 ERROR( "gl20 VehInspectionResponse_HighPressurePowerSystem set error");
			 return -1;
		 }
		 pobj->has_highPressurePowerSystem = 1;	
         /* 变速箱系统 */
         if(gl20_VehInspectionResponse_TCUSystem_set(gbinf, &pobj->tcuSystem))
		 {
			 ERROR( "gl20 VehInspectionResponse_TCUSystem set error");
			 return -1;
		 }
		 pobj->has_tcuSystem = 1;
         /* 发动机系统 */
         if(gl20_VehInspectionResponse_EngineSystem_set(gbinf, &pobj->engineSystem))
		 {
			 ERROR( "gl20 VehInspectionResponse_EngineSystem set error");
			 return -1;
		 }
		 pobj->has_engineSystem = 1;
         /* 整车冷却系统 */
         if(gl20_VehInspectionResponse_VehicleCoolingSystem_set(gbinf, &pobj->vehicleCoolingSystem))
		 {
			 ERROR( "gl20 VehInspectionResponse_VehicleCoolingSystem set error");
			 return -1;
		 }
		 pobj->has_vehicleCoolingSystem = 1;
         /* 整车故障 */
         if(gl20_VehInspectionResponse_VehicleMalfunction_set(gbinf, &pobj->vehicleMalfunction))
		 {
			 ERROR( "gl20 VehInspectionResponse_VehicleMalfunction set error");
			 return -1;
		 }
		 pobj->has_vehicleMalfunction = 1;

		/* 诊断告警功能项 */
         if(gl20_VehInspectionResponse_DiagnosticFaultList_set(gbinf, pobj))
		 {
			 ERROR( "gl20 VehInspectionResponse_DiagnosticFaultList set error");
			 return -1;
		 }

         return 0;

    }
    return 0;
}

int gl20_pb_release_vehInspectionResponse_tpmsData(VehicleParam *vehiclepobj)
{
    
    if(vehiclepobj != NULL)
    {

        if(vehiclepobj->vehInspectionResponse.tpmsMonitor.tireInfo)
        {
            free(vehiclepobj->vehInspectionResponse.tpmsMonitor.tireInfo);
        }
    }
    
    return 0;
}

int gl20_pb_release_VehInspectionResponse_DiagnosticFaultList(VehicleParam *vehiclepobj)
{
    
    if(vehiclepobj != NULL)
    {

        if(vehiclepobj->vehInspectionResponse.diagnosticFaultList)
        {
            free(vehiclepobj->vehInspectionResponse.diagnosticFaultList);
        }
    }
    
    return 0;
}

 int pb_veh_inspection_transmit_data(VehicleParam *p_msg_VehicleParam,uint8_t *buf_veh, uint16_t buf_len,gl20_info_t *gbinf)
 {
     int ret = 0;
     VehicleParam *vehiclepobj = p_msg_VehicleParam;
 	 if (vehiclepobj)
     {
          memset(vehiclepobj, 0, sizeof(VehicleParam));
         /* commandParam */
         if (gl20_VehicleParam_CommandParam_set(&vehiclepobj->commandParam,
             VehicleParam_ServiceId_VEH_INSPECTION,
             VehicleParam_CommandType_REQUEST_DATA,
             VehicleParam_Result_SUCCESS))
         {
             ERROR("gl20 transmitData CommandParam set error");
             return -1;
         }
          /* basicParam */
         vehiclepobj->basicParam.vehicleType = VehicleParam_VehicleType_COMMERCIAL_CAR;
         vehiclepobj->basicParam.IsEV = 1;
         vehiclepobj->has_basicParam = 1;

         
         if (gl20_VehicleParam_vehInspectionResponse_pack( &vehiclepobj->vehInspectionResponse,gbinf))
         {
            ERROR("gl20 transmitData additionalVehicleStatus set error");
            ret =  -1;
            goto exit;
         }
         vehiclepobj->has_vehInspectionResponse = 1;

         ret = gl20_pb_encode_vehicleparam(buf_veh,buf_len,vehiclepobj);
 	}
     
exit:
	if(vehiclepobj->vehInspectionResponse.highPressurePowerSystem.motorFaultInfo)
	{
		free(vehiclepobj->vehInspectionResponse.highPressurePowerSystem.motorFaultInfo);
	}
	
	gl20_pb_release_vehInspectionResponse_tpmsData(vehiclepobj);
	gl20_pb_release_VehInspectionResponse_DiagnosticFaultList(vehiclepobj);
    return ret;
 }


int pb_veh_inspection_transmit_data_fail(VehicleParam *p_msg_VehicleParam,uint8_t *buf_veh, uint16_t buf_len)
 {
     int ret = 0;
     VehicleParam *vehiclepobj = p_msg_VehicleParam;
 	 if (vehiclepobj)
     {
          memset(vehiclepobj, 0, sizeof(VehicleParam));
         /* commandParam */
        if(gl20_VehicleParam_CommandParam_fail_set(&vehiclepobj->commandParam,VehicleParam_ServiceId_VEH_INSPECTION,
		VehicleParam_CommandType_REQUEST_DATA,
		VehicleParam_Result_FAILURE,2012,"The vehicle status is not satisfied\0"))
         {
             ERROR("gl20 transmitData CommandParam set error");
             return -1;
         }
	 }

	ret = gl20_pb_encode_vehicleparam(buf_veh,buf_len,vehiclepobj);
	if(p_msg_VehicleParam->commandParam.response.errorMsg)
	{
		free(p_msg_VehicleParam->commandParam.response.errorMsg);
	}
    return ret;
 }


int gl20_veh_inspection_main_pack( gl20_t *gl20 , gl20_info_t *gbinf)
{
    //int ret = 0;
    uint16_t len = 0;
    char sequenceId[30];

    VehicleParam *p_msg_VehicleParam = &gl20->msg.msg_VehicleParam;
    MainParam *p_msg_MainParam =  &gl20->msg.msg_MainParam;
  
    
    memset(p_msg_MainParam,0,sizeof(MainParam));
    memset(p_msg_VehicleParam,0,sizeof(VehicleParam));
    memset(sequenceId,0,sizeof(sequenceId));
    
    if (gl20_get_vehi_inspect_type() == GL20_KL15_ON_INSPECTION)
    {
        strcpy(sequenceId,vehi_inspect.tsp_remote_seqid);
    }
    else
    {
        gl20_data_get_sequenceId(sequenceId, sizeof(sequenceId));
    }
    
    gl20_pb_set_mainparam_basic(VehicleParamT,sequenceId, p_msg_MainParam);
    if(gl20_pb_set_mainparam_oem(p_msg_MainParam))
    {
        ERROR("gl20_pb_set_mainparam_oem error");
        return -1;
    }

	if(!gl20_data_get_powermode())
	{
		ERROR("Veh powermode no power on");
	    if(pb_veh_inspection_transmit_data_fail(p_msg_VehicleParam,gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh)))
		{
			ERROR("gl20 pb_search_transmit_data_fail_set set error");
			return -1;
		}
	}
	else
	{
		if(pb_veh_inspection_transmit_data(p_msg_VehicleParam,gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh),gbinf))
		{
			ERROR("gl20 pb_search_transmit_data_set set error");
			return -1;
		}
	}

    /*Main打包*/
    len = sizeof(gl20->msg.buf_main);
    
    if(gl20_pb_encode( gl20->msg.buf_veh, gl20->msg.buf_main, &len,p_msg_MainParam)){
        ERROR("main encode error");
        return -1;
    }

    return len;

}


void gl20_veh_inspection_setlen(void)
{
	GL20_VEHI_LOCK();
	gl20_veh_inspection_mem.data_len = 0;
	GL20_VEHI_UNLOCK();
}

int gl20_veh_inspection_save(gl20_info_t *gbinf)
 {
    if((gl20_get_vehi_inspect_type() != GL20_KL15_ON_INSPECTION) && 
       (gl20_get_vehi_inspect_type() != GL20_TSP_REMOTE_INSPECTION))
    {
        return 0;
    }

     int len = 0;
	 gl20_t * gl20 = gl20_get_gl20();
	 GL20_VEHI_LOCK();
     len = gl20_veh_inspection_main_pack(gl20, gbinf);
	 gl20_set_vehi_inspect_type(GL20_INSPECTION_DEFAULT);
     if(len < 0)
     {
         ERROR("gl20 search_set_pack error");
		 GL20_VEHI_UNLOCK();
         return 1;
     }
	 else
	 {
		memset(gl20_veh_inspection_mem.data,0,sizeof(gl20_veh_inspection_mem.data));
		memcpy(gl20_veh_inspection_mem.data,gl20->msg.buf_main,len);
		gl20_veh_inspection_mem.data_len = len;
		GL20_VEHI_UNLOCK();
	 }
     
     return 0;
 }


 int gl20_veh_inspection_report( gl20_t *gl20)
 {
     char pubtopic[200];
     int len , res= 0;
	 if(gl20->state.wait)
	 {
		return 0;
	 }

	 GL20_VEHI_LOCK();
	 if(!gl20_veh_inspection_mem.data_len)
	 {
		GL20_VEHI_UNLOCK();
		return 0;
	 }

     len = gl20_veh_inspection_mem.data_len;
     
    strcpy(pubtopic, "mqtt/server/topic/veh_inspection");

 //    if (datAckStat == DAT_ACK)
     {	
         DDUMP( "GL20 veh inspection report>>>>>>>>>>>>>up>>>>>>>>>>>>>>>",gl20_veh_inspection_mem.data,len);
		 DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
         gl20->state.seq = gl20_get_packid();
         /*mqtt发布*/
         res = gl20_Mqtt_Publish( pubtopic,gl20_veh_inspection_mem.data, len, 1,gl20->state.seq);
		 GL20_VEHI_UNLOCK();
         if (res == 0)
         {
             gl20->state.wait = VehicleParam_ServiceId_VEH_INSPECTION;
             gl20->state.waittime = time_ms64();
             DEBUG( "veh inspection report socket send sucess");
             gl20_set_vehi_inspect_type(GL20_INSPECTION_DEFAULT);
         }
         else
         {
             ERROR( "socket send error, reset protocol");
             //return -1;
         }
     }
     return res;
 }


void set_veh_inspection_remote_rep(char *sequenceId,char len)
{
    if(sizeof(vehi_inspect.tsp_remote_seqid) < len)
    {
        memset(vehi_inspect.tsp_remote_seqid, 0 ,sizeof(vehi_inspect.tsp_remote_seqid));
        memcpy(vehi_inspect.tsp_remote_seqid,sequenceId,sizeof(vehi_inspect.tsp_remote_seqid));
        ERROR("rec seq len%d large than 30", len);
    }
    else
    {
        memset(vehi_inspect.tsp_remote_seqid, 0 ,sizeof(vehi_inspect.tsp_remote_seqid));
        memcpy(vehi_inspect.tsp_remote_seqid,sequenceId, len );
    }

    gl20_set_vehi_inspect_type(GL20_TSP_REMOTE_INSPECTION);

}



//req   ack 
static int gl20_veh_inspection_set_ack_pack(MainParam *p_msg_MainParam, gl20_t *gl20)
{
    int ret = 0;
    uint16_t len;
    gl20_pb_set_mainparam_basic(VehicleParamT,gl20->msg.sequenceId, p_msg_MainParam);
    gl20_pb_set_mainparam_oem(p_msg_MainParam);
    VehicleParam *vehiclepobj = &gl20->msg.msg_VehicleParam;

    if (vehiclepobj)
    {
        memset(vehiclepobj, 0, sizeof(VehicleParam));
        /* commandParam */
        if (gl20_VehicleParam_CommandParam_set(&vehiclepobj->commandParam,
            VehicleParam_ServiceId_VEH_INSPECTION,
            VehicleParam_CommandType_REQUEST_DATA,
            VehicleParam_Result_ACK))
        {
            ERROR("gl20 veh inspection CommandParam set error");
            return -1;
        }

        ret = gl20_pb_encode_vehicleparam(gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh),vehiclepobj);
        if(ret)
        {
            ERROR("gl20 veh_inspection_ack_data_set error");
            return ret;
        }
    }
    
    /*Main打包*/
    len = sizeof(gl20->msg.buf_main);
    
    if(gl20_pb_encode( gl20->msg.buf_veh, gl20->msg.buf_main, &len,p_msg_MainParam)){
        ERROR("main encode error");
        return -1;
    }

    return len;
}

int gl20_vehi_inspection_rec_ack(MainParam *msg_MainParam,gl20_t * gl20)
{   
    char pubtopic[200];
     int res = 0;
     unsigned time, msec;
     MainParam *p_msg_MainParam = &gl20->msg.msg_MainParam;

     memset(gl20->msg.sequenceId, 0, sizeof(gl20->msg.sequenceId));
     strcpy(gl20->msg.sequenceId, msg_MainParam->sequenceId);
     gl20->msg.timestamp = msg_MainParam->timestamp;

     strcpy(pubtopic, "mqtt/server/topic/veh_inspection");
     res = gl20_veh_inspection_set_ack_pack(p_msg_MainParam, gl20);
     if(res < 0)
     {
         ERROR("gl20 vehi_inspection_set_pack error");
         return 1;
     }
     
     rtc_gettime(&time, &msec);
     DEBUG("gl20 vehi_inspection time : %04u-%02u-%02u  %02u:%02u:%02u", \
                                               RTC_YEAR(time) + 2000, \
                                               RTC_MON(time), \
                                               RTC_DAY(time), \
                                               RTC_HOUR(time), \
                                               RTC_MIN(time), \
                                               RTC_SEC(time));

 //    if (datAckStat == DAT_ACK)
     {
         DDUMP( "GL20 vehi_inspection ack>>>>>>>>>>>>>up>>>>>>>>>>>>>>>",gl20->msg.buf_main,res);
		 DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
         gl20->state.seq = gl20_get_packid();
         /*mqtt发布*/
         res = gl20_Mqtt_Publish( pubtopic,gl20->msg.buf_main, res, 1,gl20->state.seq);
         if (res == 0)
         {
             set_veh_inspection_remote_rep(msg_MainParam->sequenceId,strlen(msg_MainParam->sequenceId));    //set gl20_prot flag;
             INFOR( "search ack socket send sucess");
             return 0;
         }
         else
         {
             ERROR( "socket send error, reset protocol");
             return res;
         }
     }
    
}

void gl20_check_inspection(void)
{
    static unsigned char last_kl15_status = 0;
    static unsigned time = 0;
	unsigned char kl15_st = gl20_data_get_powermode();
	
    if(kl15_st != last_kl15_status)
    {
        last_kl15_status = kl15_st;
        if(!last_kl15_status)
        {   
		  time = 0;
        }
        else time = time_msec() + 60000; 
    }
	else if((time) && (kl15_st) && (!time_left(time)))
	{
		time = 0;
		gl20_set_vehi_inspect_type(GL20_KL15_ON_INSPECTION);
        INFOR("start vehicle inspection by PowerMOde ON");
	}

}




static int
shcmd_gl20_inspection_test(unsigned argc, const char **argv)
{
    unsigned  type;
    //unsigned time, msec;
    char sqid[30]={0};

    sh_print("set inspection type cmd\n");
    if (argc != 1) {
        sh_leave(-1, "Invaild param\n");
    }
   
     if (sscanf(argv[0], "%u", &type) != 1)
     {
         sh_leave(-2, "Invalid argument '%s'\n", argv[0]);
     }
     if(type == 0)
     {
        gl20_set_vehi_inspect_type(GL20_KL15_ON_INSPECTION);
     }
     else if(type == 1)
     {
        gl20_data_get_sequenceId(sqid, sizeof(sqid));
        set_veh_inspection_remote_rep(sqid,strlen(sqid)); 
     }
     else
     {
        sh_leave(-1, "please input 0 or 1");
     }
     sh_leave(0);
}
/* set suspend shell CMD */
DECLARE_SHCMD(
        gl20_inspection_test,
        "set gl20_inspection_test",
        "Usage:gl20_inspection_test type\n"
        "<type   0:KL15    1:TSP-remote\n");