#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "error.h"
#include "log.h"
#include "rtc.h"
#include "gl20_pb_codec.h"
#include "gl20_search.h"
#include "gl20_configpar.h"
#include "gl20_data.h"
#include "ble_key.h"
#include "dbc.h"
#include "can.h"
#include "travel_data/vehicle_travel_data.h"
#include "rmtctl/schedule_charge.h"
#include "gl20_carlock.h"




static int gl20_search_DrivingSafetyStatus_set(gl20_info_t *gbinf, VehicleParam_DrivingSafetyStatus *des)
{
	 VehicleParam_DrivingSafetyStatus *pobj = des;
	 int32_t tmp;

	 if (pobj)
	 {
		 /* srsStatus */		
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SRSSTS])
		 {
			 pobj->has_srsStatus = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SRSSTS])->hold_val;
			 pobj->srsStatus = (tmp == 0xff) ? VehicleParam_SrsStatus_NO_SRS_INFO : VehicleParam_SrsStatus_SRS_DEPLOYED;
		 }
		 
		 /* vehicleAlarm */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_ALARM])
		 {
			 pobj->has_vehicleAlarm = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_ALARM])->hold_val;
			 pobj->vehicleAlarm = tmp;
		 }
		 
		 /* doorOpenStatusDriver */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DDOOR])
		 {
			 pobj->has_doorOpenStatusDriver = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DDOOR])->hold_val;
			 pobj->doorOpenStatusDriver = tmp;
		 }
		 
		 /* doorOpenStatusPassenger */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PDOOR])
		 {
			 pobj->has_doorOpenStatusPassenger = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PDOOR])->hold_val;
			 pobj->doorOpenStatusPassenger = tmp;
		 }
		 
		 /* doorOpenStatusDriverRear */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DRDOOR])
		 {
			 pobj->has_doorOpenStatusDriverRear = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DRDOOR])->hold_val;
			 pobj->doorOpenStatusDriverRear = tmp;
		 }
		 
		 /* doorOpenStatusPassengerRear */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PRDOOR])
		 {
			 pobj->has_doorOpenStatusPassengerRear = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PRDOOR])->hold_val;
			 pobj->doorOpenStatusPassengerRear = tmp;
		 }
		  
		 /* doorLockStatusDriver */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DLKDOOR])
		 {
			 pobj->has_doorLockStatusDriver = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DLKDOOR])->hold_val;
			 pobj->doorLockStatusDriver = tmp;
		 }
		 
		 /* doorLockStatusPassenger */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PLKDOOR])
		 {
			 pobj->has_doorLockStatusPassenger = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PLKDOOR])->hold_val;
			 pobj->doorLockStatusPassenger = tmp;
		 }
		 
		 /* doorLockStatusDriverRear */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DRLKDOOR])
		 {
			 pobj->has_doorLockStatusDriverRear = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DRLKDOOR])->hold_val;
			 pobj->doorLockStatusDriverRear = gbinf->driveSafe.drlkdoor_tbl[tmp] ? gbinf->driveSafe.drlkdoor_tbl[tmp] : 0;
		 }

		 /* doorLockStatusPassengerRear */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PRLKDOOR])
		 {
			 pobj->has_doorLockStatusPassengerRear = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PRLKDOOR])->hold_val;
			 pobj->doorLockStatusPassengerRear = gbinf->driveSafe.prlkdoor_tbl[tmp] ? gbinf->driveSafe.prlkdoor_tbl[tmp] : 0;
		 }

		 /* trunkOpenStatus */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_TRUNKSTS])
		 {
			 pobj->has_trunkOpenStatus = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_TRUNKSTS])->hold_val;
			 pobj->trunkOpenStatus = gbinf->driveSafe.trunkstate_tbl[tmp] ? gbinf->driveSafe.trunkstate_tbl[tmp] : 0;
		 }

		 /* engineHoodOpenStatus */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_ENGHOODSTS])
		 {
			 pobj->has_engineHoodOpenStatus = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_ENGHOODSTS])->hold_val;
			 pobj->engineHoodOpenStatus = gbinf->driveSafe.enghood_tbl[tmp] ? gbinf->driveSafe.enghood_tbl[tmp] : 0;
		 }
		 

		 /* centrallockingstatus */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_CENTLKSTS])
		 {
			 pobj->has_centralLockingStatus = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_CENTLKSTS])->hold_val;
			 pobj->centralLockingStatus = tmp;
		 }
		 
		 /* seatBeltStatusDriver */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSD])
		 {
			 pobj->has_seatBeltStatusDriver = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSD])->hold_val;
			 pobj->seatBeltStatusDriver = gbinf->driveSafe.dseatbelt_tbl[tmp] ? gbinf->driveSafe.dseatbelt_tbl[tmp] : 0;
		 }

		 /* seatBeltStatusPassenger */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSP])
		 {
			 pobj->has_seatBeltStatusPassenger = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSP])->hold_val;
			 pobj->seatBeltStatusPassenger = gbinf->driveSafe.dseatbelt_tbl[tmp] ? gbinf->driveSafe.dseatbelt_tbl[tmp] : 0;
		 }
		 
		 /* seatBeltStatusDriverRear */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSDR])
		 {
			 pobj->has_seatBeltStatusDriverRear = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSDR])->hold_val;
			 pobj->seatBeltStatusDriverRear = gbinf->driveSafe.dseatbelt_tbl[tmp] ? gbinf->driveSafe.dseatbelt_tbl[tmp] : 0;
		 }
		 
		 /* seatBeltStatusPassengerRear */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSPR])
		 {
			 pobj->has_seatBeltStatusPassengerRear = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSPR])->hold_val;
			 pobj->seatBeltStatusPassengerRear = gbinf->driveSafe.dseatbelt_tbl[tmp] ? gbinf->driveSafe.dseatbelt_tbl[tmp] : 0;
		 }
		 
		 /* handbrakestatus */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_HANDBRAKESTS])
		 {
			 pobj->has_handBrakeStatus = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_HANDBRAKESTS])->hold_val; 
			 pobj->handBrakeStatus = gbinf->driveSafe.handbrakests_tbl[tmp] ? gbinf->driveSafe.handbrakests_tbl[tmp] : 0;
		 }
		 
		 /* electricParkBrakeStatus */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_ELEPBS])
		 {
			 pobj->has_electricParkBrakeStatus = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_ELEPBS])->hold_val;
			 pobj->electricParkBrakeStatus = gbinf->driveSafe.epb_tbl[tmp] ? gbinf->driveSafe.epb_tbl[tmp] : 0;
		 }
		 
		 /* electricParkBrakeStatusValidity */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_ELEPBSVALID])
		 {
			 pobj->has_electricParkBrakeStatusValidity = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_ELEPBSVALID])->hold_val;
			 pobj->electricParkBrakeStatusValidity = gbinf->driveSafe.epbv_tbl[tmp] ? gbinf->driveSafe.epbv_tbl[tmp] : 0;
		 }
		 
		 /* bulbStatus */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_BULBSTS])
		 {
			 pobj->has_bulbStatus = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_BULBSTS])->hold_val;
			 //pobj->bulbStatus = gbinf->driveSafe.bulbstate_tbl[tmp] ? gbinf->driveSafe.bulbstate_tbl[tmp] : 0;
			 pobj->bulbStatus = tmp;
		 }
		 
		 /* tfstatus */

		 {
			 //TF卡状态
			 //0: TF卡正常;	   1: TF卡损坏; 2: TF卡已满; 3: TF卡未插卡;
			 //11: TF卡格式异常; 12: TF卡写入数据异常; 13: TF卡读取数据异常
			 int32_t stat[] = { 0x0,0x3,0xb,0x03,0x03,0x2,0x3};
			 pobj->has_tfStatus = 1;
			 //tmp = emmc_st();
			 tmp = gl20_get_emmcst();
			 pobj->tfStatus = (tmp < EMMC_ST_MAX) ?  stat[tmp] : 0xb;
		 }
		 
		 /* ridestatusdriver */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_RDSTS])
		 {
			 pobj->has_rideStatusDriver = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_RDSTS])->hold_val;
			 pobj->rideStatusDriver = tmp;
		 }
		 
		 /* ridestatuspassenger */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_RPSTS])
		 {
			 pobj->has_rideStatusPassenger = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_RPSTS])->hold_val;
			 pobj->rideStatusPassenger = tmp;
		 }
		 
		 /* ridestatuspassenger */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_RSLSTS])
		 {
			 pobj->has_rideStatusSecondLef = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_RSLSTS])->hold_val;
			 pobj->rideStatusSecondLef = tmp;
		 }
		 
		 /* ridestatussecondright */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_RSRSTS])
		 {
			 pobj->has_rideStatusSecondRight = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_RSRSTS])->hold_val;
			 pobj->rideStatusSecondRight = tmp;
		 }
		 
		 /* ridestatusthirdleft */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_RTLSTS])
		 {
			 pobj->has_rideStatusThirdLeft = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_RTLSTS])->hold_val;
			 pobj->rideStatusThirdLeft = tmp;
		 }
		 
		 /* ridestatusthirdmid */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_RTMSTS])
		 {
			 pobj->has_rideStatusThirdMid = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_RTMSTS])->hold_val;
			 pobj->rideStatusThirdMid = tmp;
		 }
		 
		 /* ridestatusthirdright */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_RTRSTS])
		 {
			 pobj->has_rideStatusThirdRight = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_RTRSTS])->hold_val;
			 pobj->rideStatusThirdRight = tmp;
		 }
		 
		 /* deadweight */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DEADWEIGHT])  /*换算单位 kg,精度 0.1*/
		 {
			 pobj->has_deadweight= 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DEADWEIGHT])->hold_val*10 ;
			 pobj->deadweight = tmp;
		 }
		 
		 /* alcoholconcentration mg/100ml,精度 0.1 */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_ALCOHOL])
		 {
			 pobj->has_alcoholConcentration = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_ALCOHOL])->hold_val * 10;
			 pobj->alcoholConcentration = tmp;
		 }
		 /* pmsWeight */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PMSWEIGHT])  /*换算单位 kg,精度 0.1*/
		 {
			 pobj->has_pmsWeight = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PMSWEIGHT])->hold_val*10 ;
			 pobj->pmsWeight = tmp;
		 }

		 /* scheduleCarInfo */
		 if(Vehicle_scheduleCarInfo_data_set(&pobj->scheduleCarInfo))
		 {
			 return -1;
		 }
		 pobj->has_scheduleCarInfo = 1;
	 }
	 return 0;
	 
}


int gl20_search_DrivingSafetyStatus_seatBeltStatus_set(gl20_info_t *gbinf, VehicleParam_DrivingSafetyStatus *des)
{
	 VehicleParam_DrivingSafetyStatus *pobj = des;
	 int32_t tmp;

	 if (pobj)
	 {
		 /* seatBeltStatusDriver */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSD])
		 {
			 pobj->has_seatBeltStatusDriver = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSD])->hold_val;
			 pobj->seatBeltStatusDriver = gbinf->driveSafe.dseatbelt_tbl[tmp] ? gbinf->driveSafe.dseatbelt_tbl[tmp] : 0;
		 }

		 /* seatBeltStatusPassenger */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSP])
		 {
			 pobj->has_seatBeltStatusPassenger = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSP])->hold_val;
			 pobj->seatBeltStatusPassenger = gbinf->driveSafe.dseatbelt_tbl[tmp] ? gbinf->driveSafe.dseatbelt_tbl[tmp] : 0;
		 }
		 
		 /* seatBeltStatusDriverRear */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSDR])
		 {
			 pobj->has_seatBeltStatusDriverRear = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSDR])->hold_val;
			 pobj->seatBeltStatusDriverRear = gbinf->driveSafe.dseatbelt_tbl[tmp] ? gbinf->driveSafe.dseatbelt_tbl[tmp] : 0;
		 }
		 
		 /* seatBeltStatusPassengerRear */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSPR])
		 {
			 pobj->has_seatBeltStatusPassengerRear = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_SEATBELTSTSPR])->hold_val;
			 pobj->seatBeltStatusPassengerRear = gbinf->driveSafe.dseatbelt_tbl[tmp] ? gbinf->driveSafe.dseatbelt_tbl[tmp] : 0;
		 }
	 }
	 return 0;
	 
}


int gl20_search_DoorLockStatus_set(gl20_info_t *gbinf, VehicleParam_DrivingSafetyStatus *des)
{
	 VehicleParam_DrivingSafetyStatus *pobj = des;
	 int32_t tmp;

	 if (pobj)
	 {
		 /* doorOpenStatusDriver */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DDOOR])
		 {
			 pobj->has_doorOpenStatusDriver = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DDOOR])->hold_val;
			 pobj->doorOpenStatusDriver = tmp;
		 }
		 
		 /* doorOpenStatusPassenger */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PDOOR])
		 {
			 pobj->has_doorOpenStatusPassenger = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PDOOR])->hold_val;
			 pobj->doorOpenStatusPassenger = tmp;
		 }
		 
		 /* doorOpenStatusDriverRear */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DRDOOR])
		 {
			 pobj->has_doorOpenStatusDriverRear = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DRDOOR])->hold_val;
			 pobj->doorOpenStatusDriverRear = tmp;
		 }
		 
		 /* doorOpenStatusPassengerRear */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PRDOOR])
		 {
			 pobj->has_doorOpenStatusPassengerRear = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PRDOOR])->hold_val;
			 pobj->doorOpenStatusPassengerRear = tmp;
		 }
		  
		 /* doorLockStatusDriver */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DLKDOOR])
		 {
			 pobj->has_doorLockStatusDriver = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DLKDOOR])->hold_val;
			 pobj->doorLockStatusDriver = tmp;
		 }
		 
		 /* doorLockStatusPassenger */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PLKDOOR])
		 {
			 pobj->has_doorLockStatusPassenger = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PLKDOOR])->hold_val;
			 pobj->doorLockStatusPassenger = tmp;
		 }
		 
		 /* doorLockStatusDriverRear */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_DRLKDOOR])
		 {
			 pobj->has_doorLockStatusDriverRear = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_DRLKDOOR])->hold_val;
			 pobj->doorLockStatusDriverRear = gbinf->driveSafe.drlkdoor_tbl[tmp] ? gbinf->driveSafe.drlkdoor_tbl[tmp] : 0;
		 }

		 /* doorLockStatusPassengerRear */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_PRLKDOOR])
		 {
			 pobj->has_doorLockStatusPassengerRear = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_PRLKDOOR])->hold_val;
			 pobj->doorLockStatusPassengerRear = gbinf->driveSafe.prlkdoor_tbl[tmp] ? gbinf->driveSafe.prlkdoor_tbl[tmp] : 0;
		 }

		 /* centrallockingstatus */
		 if (gbinf->driveSafe.info[GL20_DRIVSAFEINF_CENTLKSTS])
		 {
			 pobj->has_centralLockingStatus = 1;
			 tmp = dbc_getsig(gbinf->driveSafe.info[GL20_DRIVSAFEINF_CENTLKSTS])->hold_val;
			 pobj->centralLockingStatus = tmp;
		 }
		 
	 }
	 return 0;
	 
}


int gl20_search_mainBatteryStatus_set(gl20_info_t *gbinf, VehicleParam_BatteryStatus *des)
{
	 VehicleParam_BatteryStatus *pobj = des;
	 int32_t tmp;

	 if (pobj)
	 {
		 pobj->has_stateOfCharge = 1;
		 pobj->stateOfCharge = VehicleParam_StateOfCharge_NORMAL;

		 /* state0fCharge */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_STATECHARGE])
		 {	 
			 pobj->has_stateOfCharge = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_STATECHARGE])->hold_val;
			 pobj->stateOfCharge = tmp;
		 }

		 /* chargeLevel */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_MAINCHRLEV])
		 {	 
			 pobj->has_chargeLevel = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_MAINCHRLEV])->hold_val;
			 pobj->chargeLevel = tmp;
		 }
		 
		 /* stateOfHealth */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_MAINHEALTH])
		 {	 
			 pobj->has_stateOfHealth = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_MAINHEALTH])->hold_val;
			 pobj->stateOfHealth = tmp;
		 }
		 
		 /* voltage */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_MAINVOLT])
		 {	 
			 pobj->has_voltage = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_MAINVOLT])->hold_val *10;
			 pobj->voltage = tmp;
		 }
	 }
	 
	 return 0;
}

int gl20_search_flexibleMaintenance_set(gl20_info_t *gbinf, VehicleParam_FlexibleMaintenance *des)
{
	 VehicleParam_FlexibleMaintenance *pobj = des;
	 int32_t tmp;

	 if (pobj)
	 {
		 pobj->brakePadWear_count = GL20_WHEEL_COUNT;
		 pobj->brakePadWear = (VehicleParam_FlexibleMaintenance_BrakePadWear *)malloc(sizeof(VehicleParam_FlexibleMaintenance_BrakePadWear) * pobj->brakePadWear_count);
		 if (pobj->brakePadWear == NULL)
		 {
			 ERROR("malloc VehicleParam flexibleMaintenance brakePadWear is failed!");
			 return -1;
		 }
		 memset(pobj->brakePadWear,0, sizeof(VehicleParam_FlexibleMaintenance_BrakePadWear) * pobj->brakePadWear_count);
		 
		 for(int i = 0; i < pobj->brakePadWear_count; i++)
		 {
			 if(gbinf->mainten.info[(GL20_MAINTENANCE_BLRFALW + i)])
			 {
				 pobj->brakePadWear[i].has_location = 1;
				 pobj->brakePadWear[i].location = i+1;
				 pobj->brakePadWear[i].has_attritionValue = 1;
				 tmp = dbc_getsig(gbinf->mainten.info[(GL20_MAINTENANCE_BLRFALW + i)])->hold_val;
				 pobj->brakePadWear[i].attritionValue = tmp;
			 }
		 }

		 if(gbinf->mainten.info[(GL20_MAINTENANCE_AIRDRCARLIFEREMAIN)])
		 {
			 pobj->has_airDrCarLifeRemain = 1;
			 pobj->airDrCarLifeRemain = dbc_getsig(gbinf->mainten.info[(GL20_MAINTENANCE_AIRDRCARLIFEREMAIN)])->hold_val;
		 }
		 
	 }
	 
	 return 0;
}


int gl20_search_maintenanceStatus_set(gl20_info_t *gbinf, VehicleParam_MaintenanceStatus *des)
{
	 VehicleParam_MaintenanceStatus *pobj = des;
	 int32_t tmp;

	 if (pobj)
	 {
		 /* mainBatteryStatus */
		 if (gl20_search_mainBatteryStatus_set(gbinf, &pobj->mainBatteryStatus))
		 {
			 ERROR( "gl20 search mainBatteryStatus set error");
			 return -1;
		 }
		 pobj->has_mainBatteryStatus = 1;
		 
		 /* tyreTempStatusDriver */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_TRTEMSTSD])
		 {
			 pobj->has_tyreTempStatusDriver = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRTEMSTSD])->hold_val;
			 pobj->tyreTempStatusDriver = tmp;
		 }
		 
		 /* tyreTempStatusPassenger */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_TRTEMSTSP])
		 {
			 pobj->has_tyreTempStatusPassenger = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRTEMSTSP])->hold_val;
			 pobj->tyreTempStatusPassenger = tmp;
		 }
		 
		 /* tyreTempStatusDriverRear */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_TRTEMSTSDR])
		 {
			 pobj->has_tyreTempStatusDriverRear = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRTEMSTSDR])->hold_val;
			 pobj->tyreTempStatusDriverRear = tmp;
		 }
			 
		 /* tyreTempStatusPassengerRear */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_TRTEMSTSPR])
		 {
			 pobj->has_tyreTempStatusPassengerRear = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRTEMSTSPR])->hold_val;
			 pobj->tyreTempStatusPassengerRear = tmp;
		 }
		 
		 /* tyrePressureStatusDriver */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_TRPRESTSD])
		 {
			 pobj->has_tyrePressureStatusDriver = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRPRESTSD])->hold_val;
			 pobj->tyrePressureStatusDriver = tmp;
		 }
		 
		 /* tyrePressureStatusPassenger */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_TRPRESTSP])
		 {
			 pobj->has_tyrePressureStatusPassenger= 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRPRESTSP])->hold_val;
			 pobj->tyrePressureStatusPassenger = tmp;
		 }
		 
		 /* tyrePressureStatusDriverRear */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_TRPRESTSDR])
		 {
			 pobj->has_tyrePressureStatusDriverRear = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRPRESTSDR])->hold_val;
			 pobj->tyrePressureStatusDriverRear = tmp;
		 }	 
		 /* tyrePressureStatusPassengerRear */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_TRPRESTSPR])
		 {
			 pobj->has_tyrePressureStatusPassengerRear = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRPRESTSPR])->hold_val;
			 pobj->tyrePressureStatusPassengerRear = tmp;
		 }
		 
		 /* tyrePreWarningDriver */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_TRPREWARND])
		 {
			 pobj->has_tyrePreWarningDriver = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRPREWARND])->hold_val;
			 pobj->tyrePreWarningDriver = gbinf->mainten.tyreprewarnd_tbl[tmp] ? gbinf->mainten.tyreprewarnd_tbl[tmp] : 0;
		 }
		 
		 /* tyrePreWarningPassenger */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_TRPREWARNP])
		 {
			 pobj->has_tyrePreWarningPassenger = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRPREWARNP])->hold_val;
			 pobj->tyrePreWarningPassenger = gbinf->mainten.tyreprewarnp_tbl[tmp] ? gbinf->mainten.tyreprewarnp_tbl[tmp] : 0;
		 }
		 
		 /* tyrePreWarningDriverRear */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_TRPREWARNDR])
		 {
			 pobj->has_tyrePreWarningDriverRear = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRPREWARNDR])->hold_val;
			 pobj->tyrePreWarningDriverRear = gbinf->mainten.tyreprewarndr_tbl[tmp] ? gbinf->mainten.tyreprewarndr_tbl[tmp] : 0;
		 }
		 
		 /* tyrePreWarningPassengerRear */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_TRPREWARNPR])
		 {
			 pobj->has_tyrePreWarningPassengerRear = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRPREWARNPR])->hold_val;
			 pobj->tyrePreWarningPassengerRear = gbinf->mainten.tyreprewarnpr_tbl[tmp] ? gbinf->mainten.tyreprewarnpr_tbl[tmp] : 0;
		 }

		 /* tyreValueDriver */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_TRVALD])
		 {
			 pobj->has_tyreValueDriver = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRVALD])->hold_val*4/10;
			 pobj->tyreValueDriver = tmp;
		 }
		 
		 /* tyreValuePassenger */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_TRVALP])
		 {
			 pobj->has_tyreValuePassenger = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRVALP])->hold_val*4/10;
			 pobj->tyreValuePassenger = tmp;
		 }
		 
		 /* tyreValueDriverRear */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_TRVALDR])
		 {
			 pobj->has_tyreValueDriverRear = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRVALDR])->hold_val*4/10;
			 pobj->tyreValueDriverRear = tmp;
		 }
		 
		 /* tyreValuePassengerRear */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_TRVALPR])
		 {
			 pobj->has_tyreValuePassengerRear = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TRVALPR])->hold_val*4/10;
			 pobj->tyreValuePassengerRear = tmp;
		 }
		 
		 /* engineHrsToService */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_TIMETOMAINT])
		 {
			 pobj->has_engineHrsToService = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_TIMETOMAINT])->hold_val;
			 pobj->engineHrsToService = tmp;
		 }
		 
		 /* distanceToService */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_DISTOSERV])
		 {
			 pobj->has_distanceToService = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_DISTOSERV])->hold_val;
			 pobj->distanceToService =	tmp;  //单位1KM
		 }
		 
		 /* daystoservice */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_DAYTOSERVICE])
		 {
			 pobj->has_daysToService = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_DAYTOSERVICE])->hold_val;
			 pobj->daysToService = tmp;
		 }
		 
		 /* serviceWarningStatus */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_SERVWARNSTS])
		 {
			 pobj->has_serviceWarningStatus = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_SERVWARNSTS])->hold_val;
			 pobj->serviceWarningStatus = tmp;
		 }
		 
		 /* serviceWarningTrigger */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_SERVWARNTRI])
		 {
			 pobj->has_serviceWarningTrigger = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_SERVWARNTRI])->hold_val;
			 pobj->serviceWarningTrigger = tmp;
		 }
		 
		 /* odo  总里程数，精度0.1KM*/
		 if (gbinf->mainten.info[GL20_MAINTENANCE_ODO])
		 {
			 pobj->has_odometer = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_ODO])->hold_val *10;
			 pobj->odometer = tmp;
		 }

		 /* brakefluidlevelstatus */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_BRKFLSTS])
		 {
			 pobj->has_brakeFluidLevelStatus = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_BRKFLSTS])->hold_val;
			 pobj->brakeFluidLevelStatus = tmp;
		 }
		 
		 /* washerfluidlevelstatus */
		 if (gbinf->mainten.info[GL20_MAINTENANCE_WSFLSTS])
		 {
			 pobj->has_washerFluidLevelStatus = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_WSFLSTS])->hold_val;
			 pobj->washerFluidLevelStatus = tmp;
		 }

		 /*batteryVolt 单位 MV*/
		 if(gbinf->mcustat.info[MCU_STAT_WORK_VOL])
		 {
			 pobj->has_batteryVolt = 1;
			 tmp = dbc_getsig(gbinf->mcustat.info[MCU_STAT_WORK_VOL])->hold_val;
			 pobj->batteryVolt = tmp;
		 }

		 /* flexibleMaintenance */
		 if (gl20_search_flexibleMaintenance_set(gbinf, &pobj->flexibleMaintenance))
		 {
			 ERROR( "gl20 VehicleParam flexibleMaintenance set error");
			 return -1;
		 }
		 pobj->has_flexibleMaintenance = 1;

		 /*extenderRemainTime*/
		 if(gbinf->mainten.info[GL20_MAINTENANCE_EXTENDERREMAINTYME])
		 {
			 pobj->has_extenderRemainTime = 1;
			 tmp = dbc_getsig(gbinf->mainten.info[GL20_MAINTENANCE_EXTENDERREMAINTYME])->hold_val;
			 pobj->extenderRemainTime = tmp;
		 }
	 }

	 return 0;
	 
}

int gl20_search_runningStatus_set(gl20_info_t *gbinf, VehicleParam_RunningStatus *des)
{
	 VehicleParam_RunningStatus *pobj = des;
	 int32_t tmp;
	 #if TRAVEL_DATA_EN	
	 gl20_travel_data_st *gl20_minute_ptr = get_gl20_minute_trip_data_info();
	 #endif
	 if (pobj)
	 {
		 /* engineOilPressureWarning 0.1ml */
		 if (gbinf->running.info[GL20_RUNNING_ENGOILLEV])
		 {
			 pobj->has_engineOilLevelStatus = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_ENGOILLEV])->hold_val * 10;
			 pobj->engineOilLevelStatus = tmp;
		 }
		 /* engineOilTemperature 0.1度 */
		 if (gbinf->running.info[GL20_RUNNING_ENGOILTEMP])
		 {
			 pobj->has_engineOilTemperature = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_ENGOILTEMP])->hold_val * 10;
			 pobj->engineOilTemperature = tmp;
		 }
		 /* engineOilPressureWarning */
		 if (gbinf->running.info[GL20_RUNNING_ENGOILPREWARN])
		 {
			 pobj->has_engineOilPressureWarning = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_ENGOILPREWARN])->hold_val;
			 pobj->engineOilPressureWarning = tmp;
		 }
		 /* engineCoolantTemperature */
		 if (gbinf->running.info[GL20_RUNNING_ENGCOOLTEMPER])
		 {
			 pobj->has_engineCoolantTemperature = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_ENGCOOLTEMPER])->hold_val * 10;
			 pobj->engineCoolantTemperature = tmp;
		 }
		 /* enginecoolanttemperaturevalidity */
		 if (gbinf->running.info[GL20_RUNNING_ENGCOOLTEMPVL])
		 {
			 pobj->has_engineCoolantTemperatureValidity = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_ENGCOOLTEMPVL])->hold_val;
			 pobj->engineCoolantTemperatureValidity = tmp;
		 }
		 /* enginecoolantlevelstatus */
		 if (gbinf->running.info[GL20_RUNNING_ENGCOOLLEVSTS])
		 {
			 pobj->has_engineCoolantLevelStatus = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_ENGCOOLLEVSTS])->hold_val;
			 pobj->engineCoolantLevelStatus = tmp;
		 }

		 /* fuelLevel */
		 if (gbinf->running.info[GL20_RUNNING_FUELLEV])
		 {
			 pobj->has_fuelLevel = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_FUELLEV])->hold_val * 10;
			 pobj->fuelLevel = tmp;
		 }

		 /* fuellevelstatus */
		 if (gbinf->running.info[GL20_RUNNING_FUELLEVSTS])
		 {
			 pobj->has_fuelLevelStatus = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_FUELLEVSTS])->hold_val;
			 pobj->fuelLevelStatus = tmp;
		 }

		 /* aveFuelConsumption */
		 if (gbinf->running.info[GL20_RUNNING_AVEFUEL])
		 {
			 pobj->has_aveFuelConsumption = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_AVEFUEL])->hold_val * 10;
			 pobj->aveFuelConsumption = tmp;
		 }

		 /* avefuelconsumptioninlatestdrivingcycle */
		 if (gbinf->running.info[GL20_RUNNING_AVEFUELDC])
		 {
			 pobj->has_aveFuelConsumptionInLatestDrivingCycle = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_AVEFUELDC])->hold_val * 10;
			 pobj->aveFuelConsumptionInLatestDrivingCycle = tmp;
		 }
		 
		 /* avgSpeed */
		 if (gbinf->running.info[GL20_RUNNING_AVGSPEED])
		 {
			 pobj->has_avgSpeed = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_AVGSPEED])->hold_val * 100;
			 pobj->avgSpeed = tmp;
		 }
		 
		 /* tripMeter1 */
		 if (gbinf->running.info[GL20_RUNNING_TRIPMETER1])
		 {
			 pobj->has_tripMeter1 = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_TRIPMETER1])->hold_val * 10;
			 pobj->tripMeter1 = tmp;
		 }
		 
		 /* tripMeter2 */
		 if (gbinf->running.info[GL20_RUNNING_TRIPMETER2])
		 {
			 pobj->has_tripMeter2 = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_TRIPMETER2])->hold_val * 10;
			 pobj->tripMeter2 = tmp;
		 }
		 
		 /* fuelPercentage */
		 if (gbinf->running.info[GL20_RUNNING_FUELPERCENT])
		 {
			 pobj->has_fuelPercentage = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_FUELPERCENT])->hold_val;
			 pobj->fuelPercentage = tmp;
		 }

		 /* gasLevel */
		 if (gbinf->running.info[GL20_RUNNING_RESIDUALGAS])
		 {
			 pobj->has_gasLevel = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_RESIDUALGAS])->hold_val;
			 pobj->gasLevel = tmp;
		 }

		 /* gasLevel2 */
		 if (gbinf->running.info[GL20_RUNNING_RESIDUALGAS2])
		 {
			 pobj->has_gasLevel2 = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_RESIDUALGAS2])->hold_val;
			 pobj->gasLevel2 = tmp;
		 }

		 /* tankFillingCapacity */
		 if (gbinf->running.info[GL20_RUNNING_TANKFILLCAPACITY])
		 {
			 pobj->has_tankFillingCapacity = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_TANKFILLCAPACITY])->hold_val;
			 pobj->tankFillingCapacity = tmp;
		 }

		 /* engin_oilpressure */
		 if (gbinf->running.info[GL20_RUNNING_ENGIN_OILPRESSURE])
		 {
			 pobj->has_engineOilPressureValue = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_ENGIN_OILPRESSURE])->hold_val;
			 pobj->engineOilPressureValue = tmp;
		 }

		 /* emsTotalFuelGas */
		 if (gbinf->running.info[GL20_RUNNING_EMSTOTALFUELGAS])
		 {
			 pobj->has_emsTotalFuelGas = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_EMSTOTALFUELGAS])->hold_val;
			 pobj->emsTotalFuelGas = tmp;
		 }

		 /* fuelLevel2 */
		 if (gbinf->running.info[GL20_RUNNING_FUELLEV2])
		 {
			 pobj->has_fuelLevel2 = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_FUELLEV2])->hold_val*10;
			 pobj->fuelLevel2 = tmp;
		 }

		 /* fuelPercentage2 */
		 if (gbinf->running.info[GL20_RUNNING_FUELPERCENT2])
		 {
			 pobj->has_fuelPercentage2 = 1;
			 tmp = dbc_getsig(gbinf->running.info[GL20_RUNNING_FUELPERCENT2])->hold_val;
			 pobj->fuelPercentage2 = tmp;
		 }

		#if TRAVEL_DATA_EN 
		 /* idlingTime*/
		 if(gl20_minute_ptr)
		 {
			 pobj->has_idlingTime = 1;
			 tmp = gl20_minute_ptr->idlingTime_report *10;
			 DEBUG("idlingTime tmp = %d",tmp);
			 pobj->idlingTime = tmp;
		 }
		 #endif
	 }

	 return 0;
}

int gl20_search_climateStatus_set(gl20_info_t *gbinf, VehicleParam_ClimateStatus *des)
{
	 VehicleParam_ClimateStatus *pobj = des;
	 uint32_t tmp;
	 
	 if (pobj)
	 {
		 /* winstatusdriver */
		 if (gbinf->climat.info[GL20_CLIMATE_WINSTSDRIV])
		 {
			 pobj->has_winStatusDriver = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINSTSDRIV])->hold_val;
			 pobj->winStatusDriver = tmp;
		 }

		 /* winstatusdrivervalidity */
		 if (gbinf->climat.info[GL20_CLIMATE_WINSTSDVALI])
		 {
			 pobj->has_winStatusDriverValidity = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINSTSDVALI])->hold_val;
			 pobj->winStatusDriverValidity = tmp;
		 }
		 
		 /* winstatuspassenger */
		 if (gbinf->climat.info[GL20_CLIMATE_WINSTSPASS])
		 {
			 pobj->has_winStatusPassenger = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINSTSPASS])->hold_val;
			 pobj->winStatusPassenger = tmp;
		 }
		 
		 /* winstatuspassengervalidity */
		 if (gbinf->climat.info[GL20_CLIMATE_WINSTSPVALI])
		 {
			 pobj->has_winStatusPassengerValidity = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINSTSPVALI])->hold_val;
			 pobj->winStatusPassengerValidity = tmp;
		 }

		 /* winstatusdriverrear */
		 if (gbinf->climat.info[GL20_CLIMATE_WINSTSDRIVR])
		 {
			 pobj->has_winStatusDriverRear = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINSTSDRIVR])->hold_val;
			 pobj->winStatusDriverRear = tmp;
		 }

		 /* winstatusdriverrearvalidity */
		 if (gbinf->climat.info[GL20_CLIMATE_WINSTSDRVALI])
		 {
			 pobj->has_winStatusDriverRearValidity = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINSTSDRVALI])->hold_val;
			 pobj->winStatusDriverRearValidity = tmp;
		 }
		 
		 /* winstatusdriverrear */
		 if (gbinf->climat.info[GL20_CLIMATE_WINSTSPASSR])
		 {
			 pobj->has_winStatusPassengerRear = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINSTSPASSR])->hold_val;
			 pobj->winStatusPassengerRear = tmp;
		 }
		 
		 /* winstatuspassengerrearvalidity */
		 if (gbinf->climat.info[GL20_CLIMATE_WINSTSPRVALI])
		 {
			 pobj->has_winStatusPassengerRearValidity = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINSTSPRVALI])->hold_val;
			 pobj->winStatusPassengerRearValidity = tmp;
		 }
		 
		 /* sunroofopenstatus */
		 if (gbinf->climat.info[GL20_CLIMATE_SUNROOFOPENSTS])
		 {
			 pobj->has_sunroofOpenStatus = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_SUNROOFOPENSTS])->hold_val;
			 pobj->sunroofOpenStatus = tmp;
		 }
		 
		 /* sunroofopenstatusvalidity */
		 if (gbinf->climat.info[GL20_CLIMATE_SUNROOFOPENVALI])
		 {
			 pobj->has_sunroofOpenStatusValidity = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_SUNROOFOPENVALI])->hold_val;
			 pobj->sunroofOpenStatusValidity = tmp;
		 }
		 
		 /* ventilatestatus */
		 if (gbinf->climat.info[GL20_CLIMATE_VENTSTS])
		 {
			 pobj->has_ventilateStatus = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_VENTSTS])->hold_val;
			 pobj->ventilateStatus = tmp;
		 }
		 
		 /* winposdriver */
		 if (gbinf->climat.info[GL20_CLIMATE_WINPOSD])
		 {
			 pobj->has_winPosDriver = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINPOSD])->hold_val;
			 pobj->winPosDriver = tmp;
		 }
		 
		 /* winpospassenger */
		 if (gbinf->climat.info[GL20_CLIMATE_WINPOSP])
		 {
			 pobj->has_winPosPassenger = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINPOSP])->hold_val;
			 pobj->winPosPassenger = tmp;
		 }
		 
		 /* winposdriverrear */
		 if (gbinf->climat.info[GL20_CLIMATE_WINPOSDR])
		 {
			 pobj->has_winPosDriverRear = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINPOSDR])->hold_val;
			 pobj->winPosDriverRear = tmp;
		 }
		 
		 /* winpospassengerrear */
		 if (gbinf->climat.info[GL20_CLIMATE_WINPOSPR])
		 {
			 pobj->has_winPosPassengerRear = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINPOSPR])->hold_val;
			 pobj->winPosPassengerRear = tmp;
		 }
		 
		 /* interiortemp */
		 if (gbinf->climat.info[GL20_CLIMATE_INTTEMP])
		 {
			 pobj->has_interiorTemp = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_INTTEMP])->hold_val * 2 + 40 * 2;
			 pobj->interiorTemp = tmp;
		 }
		 
		 /* exteriortemp */
		 if (gbinf->climat.info[GL20_CLIMATE_EXTTEMP])
		 {
			 pobj->has_exteriorTemp = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_EXTTEMP])->hold_val * 2 + 40 * 2;
			 pobj->exteriorTemp = tmp;
		 }
		 
		 /* exteriortempvalidity */
		 if (gbinf->climat.info[GL20_CLIMATE_EXTTEMPVALI])
		 {
			 pobj->has_exteriorTempValidity = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_EXTTEMPVALI])->hold_val;
			 pobj->exteriorTempValidity = tmp;
		 }
		 
		 /* preclimateactive */
		 if (gbinf->climat.info[GL20_CLIMATE_PRECLIMATEACTIVE])
		 {
			 pobj->has_preClimateActive = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_PRECLIMATEACTIVE])->hold_val;
			 pobj->preClimateActive = tmp;
		 }

		 /* aircleansts */
		 if (gbinf->climat.info[GL20_CLIMATE_AIRCLEANSTS])	 /*TSP 协议 0：开启 1：关闭*/
		 {
			 pobj->has_airCleanSts = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_AIRCLEANSTS])->hold_val;
			 pobj->airCleanSts = gbinf->climat.aircleansts_tbl[tmp];
		 }

		 /* winclosereminder */
		 if (gbinf->climat.info[GL20_CLIMATE_WINCLOSEREMINDER])
		 {
			 pobj->has_winCloseReminder = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_WINCLOSEREMINDER])->hold_val;
			 pobj->winCloseReminder = tmp;
		 }

		 /* drvheatsts */
		 if (gbinf->climat.info[GL20_CLIMATE_DRVHEATSTS])
		 {
			 pobj->has_drvHeatSts = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_DRVHEATSTS])->hold_val;
			 pobj->drvHeatSts = tmp;
		 }

		 /* passheatingsts */
		 if (gbinf->climat.info[GL20_CLIMATE_PASSHEATINGSTS])
		 {
			 pobj->has_passHeatingSts = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_PASSHEATINGSTS])->hold_val;
			 pobj->passHeatingSts = tmp;
		 }

		 /* rlheatingsts */
		 if (gbinf->climat.info[GL20_CLIMATE_RLHEATINGSTS])
		 {
			 pobj->has_rlHeatingSts = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_RLHEATINGSTS])->hold_val;
			 pobj->rlHeatingSts = tmp;
		 }

		 /* rrheatingsts */
		 if (gbinf->climat.info[GL20_CLIMATE_RRHEATINGSTS])
		 {
			 pobj->has_rrHeatingSts = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_RRHEATINGSTS])->hold_val;
			 pobj->rrHeatingSts = tmp;
		 }

		 /* drvventsts */
		 if (gbinf->climat.info[GL20_CLIMATE_DRVVENTSTS])
		 {
			 pobj->has_drvVentSts = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_DRVVENTSTS])->hold_val;
			 pobj->drvVentSts =  gbinf->climat.drvventsts_tbl[tmp];
		 }

		 /* passventsts */
		 if (gbinf->climat.info[GL20_CLIMATE_PASSVENTSTS])
		 {
			 pobj->has_passVentSts = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_PASSVENTSTS])->hold_val;
			 pobj->passVentSts =  gbinf->climat.drvventsts_tbl[tmp];
		 }

		 /* rrventsts */
		 if (gbinf->climat.info[GL20_CLIMATE_RRVENTSTS])
		 {
			 pobj->has_rrVentSts = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_RRVENTSTS])->hold_val;
			 pobj->rrVentSts =	gbinf->climat.drvventsts_tbl[tmp];
		 }

		 /* rlventsts */
		 if (gbinf->climat.info[GL20_CLIMATE_RLVENTSTS])
		 {
			 pobj->has_rlVentSts = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_RLVENTSTS])->hold_val;
			 pobj->rlVentSts =	gbinf->climat.drvventsts_tbl[tmp];
		 }

		 /* airQualityMonSts */
		 if (gbinf->climat.info[GL20_CLIMATE_AIRQUALITYST])
		 {
			 pobj->has_airQualityMonSts = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_AIRQUALITYST])->hold_val;
			 pobj->airQualityMonSts = tmp;
		 }

		 /* co2ConcentrationSts */
		 if (gbinf->climat.info[GL20_CLIMATE_CO2CONCENTST])
		 {
			 pobj->has_co2ConcentrationSts = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_CO2CONCENTST])->hold_val;
			 pobj->co2ConcentrationSts = tmp;
		 }

		 /* defrostStatus */
		 if (gbinf->climat.info[GL20_CLIMATE_DEFROSTS])
		 {
			 pobj->has_defrostStatus = 1;
			 tmp = dbc_getsig(gbinf->climat.info[GL20_CLIMATE_DEFROSTS])->hold_val;
			 pobj->defrostStatus = gbinf->climat.defroststs_tbl[tmp];
		 }

		 /* proximityUnlock */
		 {
			 pobj->has_proximityUnlock = 1;
			 tmp = gl20_get_digitalkey_proxUnlock(); 
			 pobj->proximityUnlock = tmp;
		 }

		 /* leftLock */
		 {
			 pobj->has_leftLock = 1;
			 tmp = gl20_get_digitalkey_leftlock(); 
			 pobj->leftLock = tmp;
		 }

	 }

	 return 0;
}

int gl20_search_drivingBehaviourStatus_set(gl20_info_t *gbinf, VehicleParam_DrivingBehaviourStatus *des)
{
	 VehicleParam_DrivingBehaviourStatus *pobj = des;
	 int32_t tmp;

	 if (pobj)
	 {
		 /* brakePedalDepressed */
		 /* 0x0:Brake pedal is not being pressed 0x1:Brake pedal is being pressed
			0x2:Error  0x3:Not available */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_IFBRAKEPED])
		 {
			 pobj->has_brakePedalDepressed = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_IFBRAKEPED])->hold_val;
			 pobj->brakePedalDepressed = (tmp == 1) ? 1 : 0;
		 }
		 
		 /* brakePedalDepressedValidity */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_BRAKEPEDV])
		 {
			 pobj->has_brakePedalDepressedValidity = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_BRAKEPEDV])->hold_val;
			 pobj->brakePedalDepressedValidity = gbinf->drvbehaviour.BrakeValidity_tbl[tmp];;
			}
		 
		 /* engineSpeed */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGSPEED])
		 {
			 pobj->has_engineSpeed = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGSPEED])->hold_val * 4;//0.25
			 pobj->engineSpeed = tmp;
		 }

		 /* engineSpeedValidity */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGSPEEDV])
		 {
			 pobj->has_engineSpeedValidity = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGSPEEDV])->hold_val;
			 pobj->engineSpeedValidity = tmp;
		 }
		 
		 /* cruisecontrolstatus */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_CCSTS])
		 {
			 pobj->has_cruiseControlStatus = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_CCSTS])->hold_val;
			 pobj->cruiseControlStatus =  gbinf->drvbehaviour.ccsts_tbl[tmp];
		 }

		/* transmissionGearPosition */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_GEARPOS])
		 {
			 int32_t temp;
			 uint8_t gear = 1; //p挡
			 pobj->has_transmissionGearPosition = 1;
			 temp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_GEARPOS])->hold_val;

			 if(temp > 0)
			 {
				gear = 0x04;	//前进挡
			 }
			 else if(temp < 0) 
			 {
				 gear = 0x02;  //倒挡
			 }
			 else 
			 {
				 gear = 0x03;  //空挡
			 }
			 //DEBUG("gl20 GearPosition temp = %d, gear = %d",temp, gear);
			 pobj->transmissionGearPosition = gear;
		 }


		 /* accStatus */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ACCST])
		 {
			 pobj->has_accStatus = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ACCST])->hold_val;
			 pobj->accStatus = tmp;
		 }

		 /* engineTotalFuelUsed 单位 0.01L */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])
		 {
			 pobj->has_engineTotalFuelUsed = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])->hold_val *100 ;
			 pobj->engineTotalFuelUsed = tmp;
		 }

		 /* acceleratorPedalOpening */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_PEDALOPENING])
		 {
			 pobj->has_acceleratorPedalOpening = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_PEDALOPENING])->hold_val;
			 pobj->acceleratorPedalOpening = tmp;
		 }

		 /* brakePedalPosition */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_BREAKPEDAL])
		 {
			 pobj->has_brakePedalPosition = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_BREAKPEDAL])->hold_val;
			 pobj->brakePedalPosition = tmp;
		 }

		 /* clutchStatus */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_CLUTCHST])
		 {
			 pobj->has_clutchStatus = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_CLUTCHST])->hold_val;
			 pobj->clutchStatus = tmp;
		 }

		 /* steeringWheelAngle */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_WHEELANGLE])
		 {
			 pobj->has_steeringWheelAngle = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_WHEELANGLE])->hold_val;
			 pobj->steeringWheelAngle = tmp;
		 }

		 /* ureaConsumption */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_CONSUMPTION])
		 {
			 pobj->has_ureaConsumption = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_CONSUMPTION])->hold_val;
			 pobj->ureaConsumption = tmp;
		 }

		 /* actualEngPerTrq */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGPERTRQ])
		 {
			 pobj->has_actualEngPerTrq = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGPERTRQ])->hold_val + 125;
			 pobj->actualEngPerTrq = tmp;
		 }

		 /* nominalFrictionPercentTrq */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FRICTIONTRQ])
		 {
			 pobj->has_nominalFrictionPercentTrq = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FRICTIONTRQ])->hold_val + 125;
			 pobj->nominalFrictionPercentTrq = tmp;
		 }

		 /* ACCMode */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ACCMODE])
		 {
			 pobj->has_ACCMode = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ACCMODE])->hold_val;
			 pobj->ACCMode = tmp;
		 }

		 /* avgMethanolConsumption */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_METHANOLCON])
		 {
			 pobj->has_avgMethanolConsumption = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_METHANOLCON])->hold_val * 10;
			 pobj->avgMethanolConsumption = tmp;
		 }

		 /* engineFuelConsumptionRate */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGINEFUELCON])
		 {
			 pobj->has_engineFuelConsumptionRate = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGINEFUELCON])->hold_val * 20;
			 pobj->engineFuelConsumptionRate = tmp;
		 }

		 /* engineInstantaneousFuelEconomy */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGINEFUELECON])
		 {
			 pobj->has_engineInstantaneousFuelEconomy = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGINEFUELECON])->hold_val * 20;
			 pobj->engineInstantaneousFuelEconomy = tmp;
		 }

		 /* wiperStatus */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_WIPERSTATUS])
		 {
			 pobj->has_wiperStatus = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_WIPERSTATUS])->hold_val;
			 pobj->wiperStatus = tmp;
		 }

		 /* lowBeamStatus */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_LOWBEAMSTATUS])
		 {
			 pobj->has_lowBeamStatus = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_LOWBEAMSTATUS])->hold_val;
			 pobj->lowBeamStatus = tmp;
		 }

		 /* highBeamStatus */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_HIGHBEAMSTATUS])
		 {
			 pobj->has_highBeamStatus = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_HIGHBEAMSTATUS])->hold_val;
			 pobj->highBeamStatus = tmp;
		 }

		 /* rangeExtenderSts */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_RANGEEXTENDERSTS])
		 {
			 pobj->has_rangeExtenderSts = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_RANGEEXTENDERSTS])->hold_val;
			 pobj->rangeExtenderSts = tmp;
		 }

		 /* instrumentScreenSts */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_INSTRUMENTSCREENSTS])
		 {
			 pobj->has_instrumentScreenSts = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_INSTRUMENTSCREENSTS])->hold_val;
			 pobj->instrumentScreenSts = tmp;
		 }

		 /* instrumentScreenSts */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_INSTRUMENTSCREENSTS])
		 {
			 pobj->has_instrumentScreenSts = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_INSTRUMENTSCREENSTS])->hold_val;
			 pobj->instrumentScreenSts = tmp;
		 }
		 
		 /* engineTotalMethanolUsed */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])
		 {
			 pobj->has_engineTotalMethanolUsed = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_FUELUSED])->hold_val * 10;
			 pobj->engineTotalMethanolUsed = tmp;
		 }
		 
		 /* engineTotalHours */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGINETOTALHOURS])
		 {
			 pobj->has_engineTotalHours = 1;
			 int64_t int64_tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_ENGINETOTALHOURS])->hold_val * 36000;
			 pobj->engineTotalHours = int64_tmp;
		 }

		 /* cruiseControlSwitchStatus */
		 if (gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_CRUISECONTROLSWITCHSTATUS])
		 {
			 pobj->has_cruiseControlSwitchStatus = 1;
			 tmp = dbc_getsig(gbinf->drvbehaviour.info[GL20_DRVBEHAVIOUR_CRUISECONTROLSWITCHSTATUS])->hold_val;
			 pobj->cruiseControlSwitchStatus = tmp;
		 }
		 
		 /* alarmInfo */
		 // pobj->alarmInfo_count = 0;
		 // gl20_DrivingBehaviourStatus_alarmInfo_set(gbinf,pobj);
		 /* minute trip */
		 #if TRAVEL_DATA_EN
		 gl20_DrivingBehaviourStatus_minute_travelinfo_set(gbinf,pobj);
		 #endif 
	 }

	 return 0;
}


int gl20_search_electricVehicleStatus_set(gl20_info_t *gbinf, VehicleParam_ElectricVehicleStatus *des)
{
	VehicleParam_ElectricVehicleStatus *pobj = des;
	int32_t tmp;

	if (pobj)
	{
		/* isCharging */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_IFCHARGE])
		{
			pobj->has_isCharging = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_IFCHARGE])->hold_val;
			pobj->isCharging = gbinf->elevehicle.ifcharg_tbl[tmp] ? gbinf->elevehicle.ifcharg_tbl[tmp] : 0;
		}

		/* isPluggedIn */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN] || gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_1]\
        ||gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_2] )
        {
            pobj->has_isPluggedIn = 1;
            if(dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN])->curr_val == 1){
                tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN])->curr_val;
            }else if(dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_1])->curr_val == 1){
                tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_1])->curr_val;
            }else if(dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_2])->curr_val == 1){
                tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_2])->curr_val;
            }else if(dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_1])->curr_val == 2){
                tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PLUGGEDIN_1])->curr_val;
            }
            else{
                tmp = 0;
            }    
            pobj->isPluggedIn = tmp;
        }

		/* chargeLightStatus */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGELIGHT])
		{
			pobj->has_chargeLightStatus = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGELIGHT])->hold_val;
			pobj->chargeLightStatus = gbinf->elevehicle.chargelight_tbl[tmp] ? gbinf->elevehicle.chargelight_tbl[tmp] : 0;
		}

		/* realstateofcharge */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_SOC1])
		{
			pobj->has_realStateOfCharge = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_SOC1])->hold_val * 10;
			pobj->realStateOfCharge = tmp;
		}

		/* averageStateOfCharge */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_AVESOC])
		{
			pobj->has_averageStateOfCharge = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_AVESOC])->curr_val * 10;
			unsigned func_en = 0;
			get_config_veh_func_info(VEH_FUNC_INFO_SOCTIMEOUT,&func_en,sizeof(func_en));
			if (func_en &&
		  	(get_gl20_cantag() > dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_AVESOC])->message->time64 )
			&& ((get_gl20_cantag() - dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_AVESOC])->message->time64 ) > 10000))
			{//当SOC信号丢失超10s后，T-BOX上报平台值为0xFF
		   		pobj->averageStateOfCharge = 0xffffffff;
			}
			else
			{
		   		pobj->averageStateOfCharge = tmp;
			}
		}		 
		/* stateOfHealth */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_SOH])
		{
			pobj->has_stateOfHealth = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_SOH])->hold_val;
			pobj->stateOfHealth = tmp;
		}

		/* realstateofhealth */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_REALSOH])
		{
			pobj->has_realStateOfHealth = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_REALSOH])->hold_val;
			pobj->realStateOfHealth = tmp;
		}

		/* chargeLevel */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGELEV])
		{
			pobj->has_chargeLevel = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGELEV])->hold_val * 10;
			pobj->chargeLevel = tmp;
		}


		/* timeToFullyCharged 单位秒*/
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_TIMTOFULLCHARGE])
		{
			pobj->has_timeToFullyCharged = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_TIMTOFULLCHARGE])->hold_val;
			pobj->timeToFullyCharged = tmp * 60;
		}

		/* statusOfChargerConnection */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_SOCCONNECT])
		{
			pobj->has_statusOfChargerConnection = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_SOCCONNECT])->hold_val;
			pobj->statusOfChargerConnection = gbinf->elevehicle.socconect_tbl[tmp] ? gbinf->elevehicle.socconect_tbl[tmp] : 0;
		}

		/* chargergunState */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGERGUNST])
		{
			pobj->has_chargerState = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGERGUNST])->hold_val;
			pobj->chargerState = 3;
		}
		/* distanceToEmptyOnBatteryOnly */
        if (gbinf->elevehicle.info[GL20_ELEVEHICLE_DISTTOEMPTYBAT])
        {
            pobj->has_distanceToEmptyOnBatteryOnly = 1;
            tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_DISTTOEMPTYBAT])->curr_val;
            unsigned func_en = 0;
            get_config_veh_func_info(VEH_FUNC_INFO_SOCTIMEOUT,&func_en,sizeof(func_en));
            if ((gbinf->elevehicle.info[GL20_ELEVEHICLE_AVESOC]) && func_en && 
                (get_gl20_cantag() > dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_AVESOC])->message->time64 )
                && ((get_gl20_cantag() - dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_AVESOC])->message->time64 ) > 10000))
            {//2024-04-23  zhangqiang  当SOC信号丢失超10s后，T-BOX上报平台值为0xFF，同时将剩余续航里程信号PMS_EVDTEodometer上报为0xFFFF;
                pobj->distanceToEmptyOnBatteryOnly = 0xffffffff;
            }
            else
            {
                pobj->distanceToEmptyOnBatteryOnly = tmp;
            }
        }

		/* ems48vsoc */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_EMS48VSOC])
		{
			 pobj->has_ems48VSOC = 1;
			 tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_EMS48VSOC])->hold_val;
			 pobj->ems48VSOC = tmp;
		}
		/* emsHVRBSError */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSHVRBSERR])
		{
			 pobj->has_emsHVRBSError = 1;
			 tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSHVRBSERR])->hold_val;
			 pobj->emsHVRBSError = gbinf->elevehicle.emshvrbserr_tbl[tmp] ? gbinf->elevehicle.emshvrbserr_tbl[tmp] : 0;
		}

		/* emsRBSModeDisplay */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSRBSMODEL])
		{
			 pobj->has_emsRBSModeDisplay = 1;
			 tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSRBSMODEL])->hold_val;
			 pobj->emsRBSModeDisplay = gbinf->elevehicle.rbsmode_tbl[tmp] ? gbinf->elevehicle.rbsmode_tbl[tmp] : 0;
		}

		/* emsOVPActive */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSOVPACTIVE])
		{
			 pobj->has_emsOVPActive = 1;
			 tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSOVPACTIVE])->hold_val;
			 pobj->emsOVPActive = gbinf->elevehicle.emsovpactive_tbl[tmp] ? gbinf->elevehicle.emsovpactive_tbl[tmp] : 0;
		}

		/* ems48vPackTemp1 */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSPACKTEMP1])
		{
			 pobj->has_ems48vPackTemp1 = 1;
			 tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSPACKTEMP1])->hold_val;
			 pobj->ems48vPackTemp1 = tmp *10 ;
		}

		/* ems48vPackTemp2 */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSPACKTEMP2])
		{
			 pobj->has_ems48vPackTemp2 = 1;
			 tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_EMSPACKTEMP2])->hold_val;
			 pobj->ems48vPackTemp2 = tmp *10;
		}

		/* chargeHvSts */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGEHVSTS])
		{
			 pobj->has_chargeHvSts = 1;
			 tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGEHVSTS])->hold_val;
			 pobj->chargeHvSts = gbinf->elevehicle.chargehvsts_tbl[tmp] ? gbinf->elevehicle.chargehvsts_tbl[tmp] : 0xff;
		}

		/* ptReady */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_PTREADY])
		{
			pobj->has_ptReady = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_PTREADY])->hold_val;
			pobj->ptReady = gbinf->elevehicle.ptready_tbl[tmp] ? gbinf->elevehicle.ptready_tbl[tmp] : 0x0;
			//DEBUG("gl20 VehicleParam tmp = %d, ptReady = %d",tmp, pobj->ptReady);
		}

		/* averPowerConsumption */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_AVERPOWERCONSUMPT])
		{
			pobj->has_averPowerConsumption = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_AVERPOWERCONSUMPT])->hold_val * 10 + 999;
			pobj->averPowerConsumption = tmp;
		}

		/* bookChargeSts */
		//if (gbinf->elevehicle.info[GL20_ELEVEHICLE_BOOKCHARGESTS])
		{
			pobj->has_bookChargeSts = 1;
			//tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_BOOKCHARGESTS])->hold_val;
			pobj->bookChargeSts = get_scheduleChrSt();
		}

		/* bookChargeStartTime */
		if (get_scheduleChrtime())
		{
			pobj->has_bookChargeStartTime = 1;
			pobj->bookChargeStartTime = get_scheduleChrtime();
		}

		/* bookChargeEndTime */
		//if (get_scheduleChrtime())
		{
		//    pobj->has_bookChargeStartTime = 1;
		//    pobj->bookChargeStartTime = get_scheduleChrtime();
		}

		/* chargeType */
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGETYPE])
		{
			pobj->has_chargeType = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGETYPE])->hold_val;
			pobj->chargeType = gbinf->elevehicle.chargetype_tbl[tmp] ? gbinf->elevehicle.chargetype_tbl[tmp] : 0xff;
		}

		if (pobj->isCharging)
		{
			pobj->has_chargeCurrent = 1;
			tmp = gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGECURRENT] ?
			dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGECURRENT])->hold_val * 10 : 0;
			pobj->chargeCurrent = tmp;

			pobj->has_chargVoltage = 1;
			tmp = gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGEVOLTAGE] ?
			dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGEVOLTAGE])->hold_val * 10 : 0;
			pobj->chargVoltage = tmp;
		}

		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGETIMES])
		{
			pobj->has_cumulativeChargTimes = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_CHARGETIMES])->hold_val;
			pobj->cumulativeChargTimes = tmp;
		}

		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_DISCHARGEST])
		{
			pobj->has_externalDischargeState = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_DISCHARGEST])->hold_val;
			pobj->externalDischargeState = gbinf->elevehicle.dischargest_tbl[tmp] ? gbinf->elevehicle.dischargest_tbl[tmp] : 0xff;
		}

		#if 0
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_ENABLEPOWERST])
		{
			 pobj->has_enablePowerStatus = 1;
			 tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_ENABLEPOWERST])->hold_val;
			 pobj->enablePowerStatus = gbinf->elevehicle.enpowerst_tbl[tmp] ? gbinf->elevehicle.enpowerst_tbl[tmp] : 0xff;
		}
		#endif

		/*是否开启禁止上高压功能*/
		{
			static uint8_t sta[] = {0x02,0x00,0x01};
			pobj->has_enablePowerStatus = 1;
			tmp = get_funconfig_value(FUNC_RMTCTL_POWER_SWITCH);
			pobj->enablePowerStatus = sta[tmp];
		}

		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_REMOTEPEADY])
		{
			pobj->has_remoteReady = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_REMOTEPEADY])->hold_val;
			pobj->remoteReady = gbinf->elevehicle.remoteready_tbl[tmp] ? gbinf->elevehicle.remoteready_tbl[tmp] : 0xff;
		}

		/*是否重复预约充电*/
		if (get_scheduleChrRpeat())
		{
			pobj->has_recurrentOperationChg = 1;
			tmp = (get_scheduleChrRpeat() == CHRSCHEDULE_DOUBLE ) ? 1 : 0;
			pobj->recurrentOperationChg =	tmp;
			INFOR("gl20 scheduleChr repeat tmp = %d",tmp);
		}

		/* ems48vsoc 新增电池组2*/ 
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_EMS48VSOC2])
		{
			pobj->has_ems48VSOC2 = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_EMS48VSOC2])->hold_val;
			pobj->ems48VSOC2 = tmp;
		}

		/* BMSOutputCurrent */ 
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_BMSOUTPUTC])
		{
			pobj->has_BMSOutputCurrent = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_BMSOUTPUTC])->hold_val * 20 + 1600;
			pobj->BMSOutputCurrent = tmp;
		}

		/* BMSOutputVoltage*/ 
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_BMSOUTPUTV])
		{
			pobj->has_BMSOutputVoltage = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_BMSOUTPUTV])->hold_val * 20;
			pobj->BMSOutputVoltage = tmp;
		}

		/* BMSOutputCurrentS*/ 
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_BMSOUTPUTCS])
		{
			pobj->has_BMSOutputCurrentS = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_BMSOUTPUTCS])->hold_val;
			pobj->BMSOutputCurrentS = tmp;
		}

		/* BMSOutputVoltageS*/ 
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_BMSOUTPUTVS])
		{
			pobj->has_BMSOutputVoltageS = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_BMSOUTPUTVS])->hold_val * 2;
			pobj->BMSOutputVoltageS = tmp;
		}

		/* MCUPower*/ 
		if (gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1POWER])
		{
			pobj->has_MCUPower = 1;
			tmp = dbc_getsig(gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1POWER])->hold_val * 10 + 1000;
			pobj->MCUPower = tmp;
		}

		/* MCUActTrq*/ 
		if (gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1ACTTRQ])
		{
			pobj->has_MCUActTrq = 1;
			tmp = dbc_getsig(gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1ACTTRQ])->hold_val + 32000;
			pobj->MCUActTrq = tmp;
		}

		/* MCUSpeed*/ 
		if (gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1SPEED])
		{
			pobj->has_MCUSpeed = 1;
			tmp = dbc_getsig(gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1SPEED])->hold_val * 2 +16000;
			pobj->MCUSpeed = tmp;
		}

		/* powerMode*/ 
		if (gbinf->vehicle.info[GL20_VINF_POWERMODE])
		{
			pobj->has_powerMode = 1;
			tmp = dbc_getsig(gbinf->vehicle.info[GL20_VINF_POWERMODE])->hold_val;
			pobj->powerMode = gbinf->vehicle.powermode_tbl[tmp] ? gbinf->vehicle.powermode_tbl[tmp] : 0x0;
		}

		/* battTotalDischgEny*/ 
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_BATTTOTALDISENY])
		{
			pobj->has_battTotalDischgEny = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_BATTTOTALDISENY])->hold_val*1000;
			pobj->battTotalDischgEny = tmp;
		}

		/* accumulatedChargeCapacity*/ 
		if (gbinf->elevehicle.info[GL20_ELEVEHICLE_ACCUMULATEDCHGCAP])
		{
			pobj->has_accumulatedChargeCapacity = 1;
			tmp = dbc_getsig(gbinf->elevehicle.info[GL20_ELEVEHICLE_ACCUMULATEDCHGCAP])->hold_val*1000;
			pobj->accumulatedChargeCapacity = tmp;
		}

		pobj->mcuInfo_count = 0;
		for(int j = 0; j < ((GL20_ELEVEHICLE_MCU_MAX / 0x10) + 1); j++)
		{
			 if(gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1POWER + (0x10 * j)])
			 {
				 if ((pobj->mcuInfo = (VehicleParam_McuInfo*) realloc(pobj->mcuInfo, (pobj->mcuInfo_count + 1)*sizeof(VehicleParam_McuInfo))) == NULL)
				 {
					 ERROR( "gl20 calloc VehicleParam_McuInfo is failed");
					 return -1;
				 }
				 int i = pobj->mcuInfo_count;	
				 pobj->mcuInfo[i].has_locationId = 1;
				 pobj->mcuInfo[i].locationId = j+1;
				 /* MCUPower*/ 
				 if (gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1POWER + (0x10 * j)])
				 {
					 pobj->mcuInfo[i].has_MCUPower = 1;
					 tmp = dbc_getsig(gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1POWER + (0x10 * j)])->hold_val * 10;
					 pobj->mcuInfo[i].MCUPower = tmp;
				 }

				 /* MCUActTrq*/ 
				 if (gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1ACTTRQ + (0x10 * j)])
				 {
					 pobj->mcuInfo[i].has_MCUActTrq = 1;
					 tmp = dbc_getsig(gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1ACTTRQ + (0x10 * j)])->hold_val;
					 pobj->mcuInfo[i].MCUActTrq = tmp;
				 }

				 /* MCUSpeed*/ 
				 if (gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1SPEED + (0x10 * j)])
				 {
					 pobj->mcuInfo[i].has_MCUSpeed = 1;
					 tmp = dbc_getsig(gbinf->elevehicle.mcu_info[GL20_ELEVEHICLE_MCU1SPEED + (0x10 * j)])->hold_val * 2;
					 pobj->mcuInfo[i].MCUSpeed = tmp;
				 }

				 pobj->mcuInfo_count ++; 
			 }
		}
	}
	return 0;
}
int gl20_search_dmsdata_set(gl20_info_t *gbinf, VehicleParam_DMSData *des)
{
	 VehicleParam_DMSData *pobj = des;
	 uint32_t tmp;

	 if (pobj)
	 {
		 /* fatiguewarningstatus */
		 pobj->has_fatigueWarningStatus = 1;
		 tmp = gbinf->dmsdata.info[GL20_DMSDATA_TIREDDRIVESTS] ?
			   dbc_getsig(gbinf->dmsdata.info[GL20_DMSDATA_TIREDDRIVESTS])->hold_val : 0xff;
		 pobj->fatigueWarningStatus = tmp;
		 
		 /* unsafeactwarningstatus */
		 pobj->has_unsafeactWarningStatus = 1;
		 tmp = gbinf->dmsdata.info[GL20_DMSDATA_UNSAFEDRIVESTS] ?
			   dbc_getsig(gbinf->dmsdata.info[GL20_DMSDATA_UNSAFEDRIVESTS])->hold_val : 0xff;
		 pobj->unsafeactWarningStatus = tmp;
	 }

	 return 0;
}


static int gl20_search_tiredata_set(gl20_info_t *gbinf, VehicleParam_TPMSData *des, int index)
{
	 VehicleParam_TPMSData *tyrepobj = des;

	 int tyredata_index = 0;
	 if (tyrepobj)
	 {
		 // if (!gbinf->tpmsdata.bufno[8*index])
		 // {
		 // 	ERROR( "gl20 VehicleParam tpmsdata index error, need to correct dbc");
		 // 	return -1;
		 // }
		 if (!gbinf->tpmsdata.tyrenum)
		 {
			 ERROR( "gl20 VehicleParam tpmsdata tyrenum error, need to correct dbc");
			 return -1;
		 }


		 if(index >= GLPB_WHEEL_MAX)
		 {
			ERROR( "index is over ");
			return -1;
		 }
		  
		 memset(tyrepobj, 0x0,sizeof(VehicleParam_TPMSData));

		 tyrepobj->tireLocationNO = TPMSdata_TAB[index].tireNO;
		 
		 tyrepobj->has_tireWheelLocationID = 1;
		 tyrepobj->tireWheelLocationID = TPMSdata_TAB[index].wheelID;

		 tyredata_index = 8 * index;
		 if (gbinf->tpmsdata.info[GL20_TPMSDATA_tirepress + tyredata_index])
		 {
			 tyrepobj->has_tirePressure = 1;
			 tyrepobj->tirePressure = dbc_getsig(gbinf->tpmsdata.info[GL20_TPMSDATA_tirepress + tyredata_index])->hold_val;
		 }

		 if (gbinf->tpmsdata.info[GL20_TPMSDATA_tiretemp + tyredata_index])
		 {
			 tyrepobj->has_tireTemp = 1;
			 tyrepobj->tireTemp = dbc_getsig(gbinf->tpmsdata.info[GL20_TPMSDATA_tiretemp + tyredata_index])->hold_val;
		 }

		 if (gbinf->tpmsdata.info[GL20_TPMSDATA_tirepressloss + tyredata_index])
		 {
			 tyrepobj->has_tirePressLoss = 1;
			 tyrepobj->tirePressLoss = dbc_getsig(gbinf->tpmsdata.info[GL20_TPMSDATA_tirepressloss + tyredata_index])->hold_val;
		 }

		 if (gbinf->tpmsdata.info[GL20_TPMSDATA_tirepresswarn + tyredata_index])
		 {
			 tyrepobj->has_tirePreWarning = 1;
			 tyrepobj->tirePreWarning = dbc_getsig(gbinf->tpmsdata.info[GL20_TPMSDATA_tirepresswarn + tyredata_index])->hold_val;
		 }	

	 }

	 return 0;
}

int gl20_search_tpmsdata_set(gl20_info_t *gbinf, VehicleParam_TPMSData **des)
{
	 int tyrenum = 0; //轮胎数量
	 int i;
 
	 VehicleParam_TPMSData *pobj = NULL;
 
	 if ((pobj	= (VehicleParam_TPMSData*) calloc(GLPB_WHEEL_MAX , sizeof(VehicleParam_TPMSData))) == NULL)
	 {
		  ERROR( "gl20 calloc tpms is failed");
		  return -1;
	 }
	 memset(pobj, 0, sizeof(VehicleParam_TPMSData) * GLPB_WHEEL_MAX);
	 for (i = 0; i < tyrenum; i++)
	 {
		if (gbinf->tpmsdata.index[i])
        {
			memset(pobj + tyrenum, 0, sizeof(VehicleParam_TPMSData));
			if (gl20_search_tiredata_set(gbinf, pobj + tyrenum, i))
			{
				ERROR( "gl20_VehicleParam_tiredata_set error");
				return -1;
			}
			tyrenum ++;
		}
	 }
	 *des = pobj;
	 return tyrenum;
 
 }

int gl20_search_generallockspeedstatus_set(gl20_info_t *gbinf, VehicleParam_GeneralLockSpeedStatus *des)
{
	VehicleParam_GeneralLockSpeedStatus *pobj = des;
	gl20_carlock_t* carlock_ptr = gl20_carlk_get_carlock_ptr();
	unsigned tmp;

	if (pobj)
	{
		/*configure*/
		if (gbinf->lockspeed.info[GL20_DRIVSAFEINF_LOCKSPEED])
		{
			 tmp = dbc_getsig(gbinf->lockspeed.info[GL20_DRIVSAFEINF_LOCKSPEED])->hold_val ;
			 if(tmp==0) pobj->configure = 0x01;
			 else if(tmp == 1 ) pobj->configure = 0x02;
			 else if(tmp == 2 ) pobj->configure = 0x03;
			 else pobj->configure = 0x00;		 
		}
		else
		{
			 pobj->configure = 0x00; 
		}

		/*tamperFunctionStatus*/
		//carlkst = (pb_carlock_ptr->carlkstat >> pb_carlk_lkstrm_bit) & 0x03;
		if(carlock_ptr->st.engine_disconnect)
		{	//0x11:设备拆除
			 pobj->tamperFunctionStatus  = 0x11;
		}
		else if(carlock_ptr->st.lock_default_active)
		{	//0x10:防拆功能开启
			 pobj->tamperFunctionStatus  = 0x10;
		}
		else pobj->tamperFunctionStatus  = 0x00;  //0x00:防拆功能关闭


		/*lockFunctionStatus*/
		if(!carlock_ptr->st.active)
		{	//0x00:锁车功能关闭
			 pobj->lockFunctionStatus  = 0x00;
		}
		else if(carlock_ptr->st.locked)
		{	//0x11:车辆被锁定
			 pobj->lockFunctionStatus  = 0x11;
		}
		else pobj->lockFunctionStatus	= 0x10; //0x10:车辆未被锁定
	}
	return 0;
}


static int gl20_search_AdditionalVehicleStatus_set( VehicleParam_AdditionalVehicleStatus *des)
{
	VehicleParam_AdditionalVehicleStatus *pobj = des;
	int tpmsnum = 0;
	gl20_info_t *gbinf = get_gl20_info();

	if(gbinf == NULL)
	{
		ERROR( "gl20_search dbc_inf is NULL");
		return -1;
	}

	if (pobj)
	{
		/*驾驶安全信息*/
		if(gl20_search_DrivingSafetyStatus_set(gbinf, &pobj->drivingSafetyStatus))
		{
			ERROR( "gl20_search DrivingSafetyStatus set error");
			return -1;
		}
		pobj->has_drivingSafetyStatus = 1;

		/*保养信息*/
		if (gl20_search_maintenanceStatus_set(gbinf, &pobj->maintenanceStatus))
		{
			ERROR( "gl20_search maintenanceStatus set error");
			return -1;
		}
		pobj->has_maintenanceStatus = 1;

		/*行驶安全信息*/
		if (gl20_search_runningStatus_set(gbinf, &pobj->runningStatus))
		{
			ERROR( "gl20_search runningStatus set error");
			return -1;
		}
		pobj->has_runningStatus = 1;

		/*环境信息*/
		if (gl20_search_climateStatus_set(gbinf, &pobj->climateStatus))
		{
			ERROR( "gl20_search climateStatus set error");
			return -1;
		}
		pobj->has_climateStatus = 1;

		/*驾驶行为信息*/
		if (gl20_search_drivingBehaviourStatus_set(gbinf, &pobj->drivingBehaviourStatus))
		{
			ERROR( "gl20_search drivingBehaviourStatus set error");
			return -1;
		}
		pobj->has_drivingBehaviourStatus = 1;

		pobj->has_pollutionStatus = 0;

		/*电动汽车信息*/
		if (gl20_search_electricVehicleStatus_set(gbinf, &pobj->electricVehicleStatus))
		{
			ERROR( "gl20 VehicleParam electricVehicleStatus set error");
			return -1;
		}
		pobj->has_electricVehicleStatus = 1;

		/*DMS数据信息*/
		if(gl20_search_dmsdata_set(gbinf, &pobj->dmsData))
		{
			ERROR( "gl20 VehicleParam dmsdata set error");
			return -1;
		}
		pobj->has_dmsData = 1;

		/*商用轮胎信息*/
		if((tpmsnum = gl20_search_tpmsdata_set(gbinf, &pobj->tpmsData)) < 0)
		{
			ERROR( "gl20 VehicleParam tpmsdata set error");
			return -1;
		}
		pobj->tpmsData_count = tpmsnum;  

		/*限速信息*/
		if (gl20_search_generallockspeedstatus_set(gbinf, &pobj->generalLockSpeedStatus))
		{
			ERROR( "geelypb VehicleParam generallockspeedstatus set error");
			return -1;
		}
		pobj->has_generalLockSpeedStatus = 1;
		return 0;
	} 
	return -1;
}



int pb_search_transmit_data_set(VehicleParam *p_msg_VehicleParam,uint8_t *buf_veh, uint16_t buf_len)
{
    int ret = 0;
    VehicleParam *vehiclepobj = p_msg_VehicleParam;

	 if (vehiclepobj)
    {
         memset(vehiclepobj, 0, sizeof(VehicleParam));
        /* commandParam */
        if (gl20_VehicleParam_CommandParam_set(&vehiclepobj->commandParam,
            VehicleParam_ServiceId_VEHICLE_SEARCH,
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

        /* configuration */
        if (gl20_pb_get_config_pack(&vehiclepobj->configuration))
        {
            ERROR("gl20 transmitData configuration set error");
            ret =  -1;
            goto exit;
        }
        vehiclepobj->has_configuration = 1;
        
        /* additionalVehicleStatus */
        if (gl20_search_AdditionalVehicleStatus_set( &vehiclepobj->additionalVehicleStatus))
        {
           ERROR("gl20 transmitData additionalVehicleStatus set error");
           ret =  -1;
           goto exit;
        }
        vehiclepobj->has_additionalVehicleStatus = 1;
        ret = gl20_pb_encode_vehicleparam(buf_veh,buf_len,vehiclepobj);
	}
    
exit:
   gl20_pb_release_configuration(&vehiclepobj->configuration);
   gl20_pb_release_VehicleParam_tpmsData(vehiclepobj);
   gl20_pb_release_schedulecarinfo_function(vehiclepobj);
   gl20_pb_release_AdditionalVehicleStatus_flexibleMaintenance(vehiclepobj);

   return ret;
}


int gl20_search_set_pack(MainParam *p_msg_MainParam, gl20_t *gl20)
{

   uint16_t len;
   gl20_pb_set_mainparam_basic(VehicleParamT,gl20->msg.sequenceId, p_msg_MainParam);
   
   gl20_pb_set_mainparam_oem(p_msg_MainParam);

   if(pb_search_transmit_data_set(&gl20->msg.msg_VehicleParam,gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh)))
   {
       ERROR("gl20 pb_search_transmit_data_set set error");
       return -1;
   }
   
   /*Main打包*/
   len = sizeof(gl20->msg.buf_main);
   
   if(gl20_pb_encode( gl20->msg.buf_veh, gl20->msg.buf_main, &len,p_msg_MainParam)){
       ERROR("main encode error");
       return -1;
   }

   return len;
}





int gl20_search_report(MainParam *msg_MainParam, gl20_t *gl20)
{
    char pubtopic[200];
    int res = 0;
    unsigned time, msec;
    MainParam *p_msg_MainParam = &gl20->msg.msg_MainParam;

    memset(gl20->msg.sequenceId, 0, sizeof(gl20->msg.sequenceId));
    strcpy(gl20->msg.sequenceId, msg_MainParam->sequenceId);
    gl20->msg.timestamp = msg_MainParam->timestamp;

    strcpy(pubtopic, "mqtt/server/topic/vehicle_search");
    res = gl20_search_set_pack(p_msg_MainParam, gl20);
    if(res < 0)
    {
        ERROR("gl20 search_set_pack error");
        return 1;
    }
    
    rtc_gettime(&time, &msec);
    DEBUG("gl20 search_report time : %04u-%02u-%02u  %02u:%02u:%02u", \
                                              RTC_YEAR(time) + 2000, \
                                              RTC_MON(time), \
                                              RTC_DAY(time), \
                                              RTC_HOUR(time), \
                                              RTC_MIN(time), \
                                              RTC_SEC(time));

 //    if (datAckStat == DAT_ACK)
     {
         
         DDUMP( "GL20 search report>>>>>>>>>>>>>up>>>>>>>>>>>>>>>",gl20->msg.buf_main,res);
         DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
         gl20->state.seq = gl20_get_packid();
         /*mqtt发布*/
         res = gl20_Mqtt_Publish( pubtopic,gl20->msg.buf_main, res, 1,gl20->state.seq);
         if (res == 0)
         {
             //gl20->state.wait = VehicleParam_ServiceId_VEHICLE_SEARCH;
             //gl20->state.waittime = time_ms64();
             DEBUG( "search report socket send sucess");
         }
         else
         {
             ERROR( "socket send error, reset protocol");
             //return -1;
         }
     }
    
     return res;
}


static int gl20_search_ack_set_pack(MainParam *p_msg_MainParam, gl20_t *gl20)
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
            VehicleParam_ServiceId_VEHICLE_SEARCH,
            VehicleParam_CommandType_REQUEST_DATA,
            VehicleParam_Result_ACK))
        {
            ERROR("gl20 search_ack CommandParam set error");
            return -1;
        }

        ret = gl20_pb_encode_vehicleparam(gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh),vehiclepobj);
        if(ret)
        {
            ERROR("gl20 pb_search_ack_data_set error");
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

int gl20_search_ack(MainParam *msg_MainParam, gl20_t *gl20)
{
     char pubtopic[200];
     int res = 0;
     unsigned time, msec;
     MainParam *p_msg_MainParam = &gl20->msg.msg_MainParam;

     memset(gl20->msg.sequenceId, 0, sizeof(gl20->msg.sequenceId));
     strcpy(gl20->msg.sequenceId, msg_MainParam->sequenceId);
     gl20->msg.timestamp = msg_MainParam->timestamp;

     strcpy(pubtopic, "mqtt/server/topic/vehicle_search");
     res = gl20_search_ack_set_pack(p_msg_MainParam, gl20);
     if(res < 0)
     {
         ERROR("gl20 search_set_pack error");
         return 1;
     }
     
     rtc_gettime(&time, &msec);
     DEBUG("gl20 search_ack time : %04u-%02u-%02u  %02u:%02u:%02u", \
                                               RTC_YEAR(time) + 2000, \
                                               RTC_MON(time), \
                                               RTC_DAY(time), \
                                               RTC_HOUR(time), \
                                               RTC_MIN(time), \
                                               RTC_SEC(time));

 //    if (datAckStat == DAT_ACK)
     {   
         DDUMP( "GL20 search ack>>>>>>>>>>>>>up>>>>>>>>>>>>>>>",gl20->msg.buf_main,res);
         DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
         gl20->state.seq = gl20_get_packid();
         /*mqtt发布*/
         res = gl20_Mqtt_Publish( pubtopic,gl20->msg.buf_main, res, 1,gl20->state.seq);
         if (res == 0)
         {
             //gl20->state.wait = VehicleParam_ServiceId_VEHICLE_SEARCH;
             //gl20->state.waittime = time_ms64();
             DEBUG( "search ack socket send sucess");
         }
         else
         {
             ERROR( "socket send error, reset protocol");
             //return -1;
         }
     }
    
     return res;
}

