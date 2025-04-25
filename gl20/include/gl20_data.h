#ifndef __GL20_DATA_H__
#define __GL20_DATA_H__

#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include "VehInspection.pb.h"
#include "pb_encode.h"
#include "pb_decode.h"
#include "gl20_pb_codec.h"
#include "pb.h"
#include "commonapi/ModuleGNSSClientImpl.h"
#include "commonapi/ModuleUpgradeClientImpl.h"
#include "status.h"
#include "list.h"

#define PACK_DATA_LEN_MAX 4096
#define SEQUENCEID_LEN_MIN  20

enum{
    API_TSP_RMT_TSP_RESPONE = 1,
    API_BLE_MPU_DATA_SEND,
    API_BLE_MPU_ACTIVE_STS,
};


/* GEELY vehicle data  type */

#define GL20_ES_ON     1
#define GL20_ES_OFF    2

/* GEELY VELICLE data  type */
#define GL20_DATA_VEHICLE_INFO            0x00

/* GEELY additional data  type */
#define GL20_DATA_DRIVSAFE_INFO           0x01
#define GL20_DATA_MAINTEN_INFO            0x02
#define GL20_DATA_RUNNING_INFO            0x03
#define GL20_DATA_CLIMATE_INFO            0x04
#define GL20_DATA_DRVBEHAVIOUR_INFO       0x05
#define GL20_DATA_POLLUTION_INFO          0x06
//#define GL20_DATA_ECUWARNMESSAGE_INFO   0x07
#define GL20_DATA_ELECTRICVEHICLE_INFO    0x08
#define GL20_DATA_ELE_MCU_INFO          0x09
//#define GL20_DATA_CARCONFIG_INFO          0x09
//#define GL20_DATA_SINGNALS_INFO         0x0A
#define GL20_DATA_DMSDATA_INFO            0x0B
#define GL20_DATA_TPMSDATA_INFO           0x0C
#define GL20_DATA_LOCKSPEED_INFO          0x0D

/* GEELY VELICLE_INSPECTION data type */
#define GL20_DATA_INSPECTION_INFO           0x01
#define GL20_DATA_INSPECTION_DIAG_INFO      0x02

/* GEELY MINUTETRIP data  type */
#define GL20_TRAVEL_DATA_INFO    0x01
#define MIN_TRAVEL_DATA_SFX_MAX   		5
#define GL20_MAX_VEHICLE_INFO          10
#define GL20_MAX_DRIVESAFE_INFO        40
#define GL20_MAX_MAINTEN_INFO          45
#define GL20_MAX_RUNNING_INFO          32
#define GL20_MAX_CLIMATE_INFO          35

#define GL20_OEMMSD_DATA_INFO    0x02
#define MIN_OEMMSD_DATA_SFX_MAX   		2

#define GL20_MAX_ELEVEHICLE_INFO       64
#define GL20_MAX_DMSDATA_INFO          5
#define GL20_MAX_TPMSDATA_INFO         81
#define GL20_MAX_LOCKSPEED_INFO        5
#define GL20_MAX_MCU_INFO       16
#define GL20_MAX_SUSPENSION_INFO        4
#define GL20_MAX_TRIGGER_INFO    20
/* GEELY TRIGGER data type */
#define GL20_DATA_TRIGGER_INFO  0x01

/* vehicle information index */
#define GL20_VINF_SPEED                   0x00
#define GL20_VINF_SPEEDVLT                0x01
#define GL20_VINF_DISTCTOEM               0x02
#define GL20_VINF_ENGSTS                  0x03
#define GL20_VINF_ENGBLOCKSTS             0x04
#define GL20_VINF_CHARGESTS               0x05
#define GL20_VINF_KEYSTS                  0x06
#define GL20_VINF_POWERMODE               0x07

/* drive safety index */
#define GL20_DRIVSAFEINF_SRSSTS           0x01
#define GL20_DRIVSAFEINF_ALARM            0x02
#define GL20_DRIVSAFEINF_DDOOR            0x03
#define GL20_DRIVSAFEINF_PDOOR            0x04
#define GL20_DRIVSAFEINF_DRDOOR           0x05
#define GL20_DRIVSAFEINF_PRDOOR           0x06
#define GL20_DRIVSAFEINF_DLKDOOR          0x07
#define GL20_DRIVSAFEINF_PLKDOOR          0x08
#define GL20_DRIVSAFEINF_DRLKDOOR         0x09
#define GL20_DRIVSAFEINF_PRLKDOOR         0x0A
#define GL20_DRIVSAFEINF_TRUNKSTS         0x0B
#define GL20_DRIVSAFEINF_TRUNKLKSTS       0x0C
#define GL20_DRIVSAFEINF_ENGHOODSTS       0x0D
#define GL20_DRIVSAFEINF_CENTLKSTS        0x0E
#define GL20_DRIVSAFEINF_SEATBELTSTSD     0x0F
#define GL20_DRIVSAFEINF_SEATBELTSTSP     0x10
#define GL20_DRIVSAFEINF_SEATBELTSTSDR    0x11
#define GL20_DRIVSAFEINF_SEATBELTSTSPR    0x12
#define GL20_DRIVSAFEINF_HANDBRAKESTS     0x13
#define GL20_DRIVSAFEINF_ELEPBS           0x14
#define GL20_DRIVSAFEINF_ELEPBSVALID      0x15
#define GL20_DRIVSAFEINF_BULBSTS          0x16
#define GL20_DRIVSAFEINF_TFSTS            0x17
#define GL20_DRIVSAFEINF_RDSTS            0x18
#define GL20_DRIVSAFEINF_RPSTS            0x19
#define GL20_DRIVSAFEINF_RSLSTS           0x1A
#define GL20_DRIVSAFEINF_RSRSTS           0x1B
#define GL20_DRIVSAFEINF_RTLSTS           0x1C
#define GL20_DRIVSAFEINF_RTMSTS           0x1D
#define GL20_DRIVSAFEINF_RTRSTS           0x1E
#define GL20_DRIVSAFEINF_DEADWEIGHT       0x1F
#define GL20_DRIVSAFEINF_ALCOHOL          0x20
#define GL20_DRIVSAFEINF_SCHEDCARINFO     0x21  
#define GL20_DRIVSAFEINF_GOODSWEIGHT      0x22  
#define GL20_DRIVSAFEINF_PMSWEIGHT        0x23  



/* Maintenance index */
#define GL20_MAINTENANCE_TRTEMSTSD           0x02
#define GL20_MAINTENANCE_TRTEMSTSP           0x03
#define GL20_MAINTENANCE_TRTEMSTSDR          0x04
#define GL20_MAINTENANCE_TRTEMSTSPR          0x05
#define GL20_MAINTENANCE_TRPRESTSD           0x06
#define GL20_MAINTENANCE_TRPRESTSP           0x07
#define GL20_MAINTENANCE_TRPRESTSDR          0x08
#define GL20_MAINTENANCE_TRPRESTSPR          0x09
#define GL20_MAINTENANCE_TRPREWARND          0x0A
#define GL20_MAINTENANCE_TRPREWARNP          0x0B
#define GL20_MAINTENANCE_TRPREWARNDR         0x0C
#define GL20_MAINTENANCE_TRPREWARNPR         0x0D
#define GL20_MAINTENANCE_TRVALD              0x0E
#define GL20_MAINTENANCE_TRVALP              0x0F
#define GL20_MAINTENANCE_TRVALDR             0x10
#define GL20_MAINTENANCE_TRVALPR             0x11
#define GL20_MAINTENANCE_TIMETOMAINT         0x12
#define GL20_MAINTENANCE_DISTOSERV           0x13
#define GL20_MAINTENANCE_DAYTOSERVICE        0x14
#define GL20_MAINTENANCE_SERVWARNSTS         0x15
#define GL20_MAINTENANCE_SERVWARNTRI         0x16
#define GL20_MAINTENANCE_ODO                 0x17
#define GL20_MAINTENANCE_BRKFLSTS            0x18
#define GL20_MAINTENANCE_WSFLSTS             0x19

#define GL20_MAINTENANCE_MAINCHRLEV          0x1A
#define GL20_MAINTENANCE_MAINHEALTH          0x1B
#define GL20_MAINTENANCE_MAINVOLT            0x1C
#define GL20_MAINTENANCE_STATECHARGE         0x1D

#define GL20_MAINTENANCE_AIRDRCARLIFEREMAIN  0x1E
#define GL20_MAINTENANCE_BLRFALW             0x20
#define GL20_MAINTENANCE_BLRFRW              0x21
#define GL20_MAINTENANCE_BLRRA1LW            0x22
#define GL20_MAINTENANCE_BLRRA1RW            0x23
#define GL20_MAINTENANCE_BLRRA2LW            0x24
#define GL20_MAINTENANCE_BLRRA2RW            0x25
#define GL20_MAINTENANCE_BLRRA3LW            0x26
#define GL20_MAINTENANCE_BLRRA3RW            0x27

#define GL20_MAINTENANCE_EXTENDERREMAINTYME  0x29


/* runningStatus index */
#define GL20_RUNNING_ENGOILLEV           0x01
#define GL20_RUNNING_ENGOILTEMP          0x02
#define GL20_RUNNING_ENGOILPREWARN       0x03
#define GL20_RUNNING_ENGCOOLTEMPER       0x04
#define GL20_RUNNING_ENGCOOLTEMPVL       0x05
#define GL20_RUNNING_ENGCOOLLEVSTS       0x06
#define GL20_RUNNING_FUELLEV             0x07
#define GL20_RUNNING_FUELLEVSTS          0x08
#define GL20_RUNNING_AVEFUEL             0x09
#define GL20_RUNNING_AVEFUELDC           0x0A
#define GL20_RUNNING_AVGSPEED            0x0B
#define GL20_RUNNING_TRIPMETER1          0x0C
#define GL20_RUNNING_TRIPMETER2          0x0D
#define GL20_RUNNING_FUELPERCENT         0x0E
#define GL20_RUNNING_RESIDUALGAS         0x0F
#define GL20_RUNNING_RESIDUALGAS2        0x10   
#define GL20_RUNNING_TANKFILLCAPACITY    0x11     
#define GL20_RUNNING_ENGIN_OILPRESSURE   0x12
#define GL20_RUNNING_EMSTOTALFUELGAS     0x13  
#define GL20_RUNNING_FUELLEV2            0x14
#define GL20_RUNNING_FUELPERCENT2        0x15
#define GL20_RUNNING_SUSPENSION       	 0x16		/*suspensionInfo*/



/* climateStatus index */
#define GL20_CLIMATE_WINSTSDRIV            0x01
#define GL20_CLIMATE_WINSTSDVALI           0x02
#define GL20_CLIMATE_WINSTSPASS            0x03
#define GL20_CLIMATE_WINSTSPVALI           0x04
#define GL20_CLIMATE_WINSTSDRIVR           0x05
#define GL20_CLIMATE_WINSTSDRVALI          0x06
#define GL20_CLIMATE_WINSTSPASSR           0x07
#define GL20_CLIMATE_WINSTSPRVALI          0x08
#define GL20_CLIMATE_SUNROOFOPENSTS        0x09
#define GL20_CLIMATE_SUNROOFOPENVALI       0x0A
#define GL20_CLIMATE_VENTSTS               0x0B
#define GL20_CLIMATE_WINPOSD               0x0C
#define GL20_CLIMATE_WINPOSP               0x0D
#define GL20_CLIMATE_WINPOSDR              0x0E
#define GL20_CLIMATE_WINPOSPR              0x0F
#define GL20_CLIMATE_INTTEMP               0x10
#define GL20_CLIMATE_EXTTEMP               0x11
#define GL20_CLIMATE_EXTTEMPVALI           0x12
#define GL20_CLIMATE_PRECLIMATEACTIVE      0x13
#define GL20_CLIMATE_AIRCLEANSTS           0x14
#define GL20_CLIMATE_WINCLOSEREMINDER      0x15
#define GL20_CLIMATE_DRVHEATSTS            0x16
#define GL20_CLIMATE_PASSHEATINGSTS        0x17
#define GL20_CLIMATE_RLHEATINGSTS          0x18
#define GL20_CLIMATE_RRHEATINGSTS          0x19
#define GL20_CLIMATE_DRVVENTSTS            0x1A
#define GL20_CLIMATE_PASSVENTSTS           0x1B
#define GL20_CLIMATE_RRVENTSTS             0x1C
#define GL20_CLIMATE_RLVENTSTS             0x1D
#define GL20_CLIMATE_AIRQUALITYST          0x1E    
#define GL20_CLIMATE_CO2CONCENTST          0x1F  
#define GL20_CLIMATE_DEFROSTS              0x20   
#define GL20_CLIMATE_PROXIMITYUNLOCK       0x21   
#define GL20_CLIMATE_LEFTLOCK              0x22  


/* drivingBehaviourStatus index */
#define GL20_DRVBEHAVIOUR_IFBRAKEPED           0x01
#define GL20_DRVBEHAVIOUR_BRAKEPEDV            0x02
#define GL20_DRVBEHAVIOUR_ENGSPEED             0x03
#define GL20_DRVBEHAVIOUR_ENGSPEEDV            0x04
#define GL20_DRVBEHAVIOUR_CCSTS                0x05
#define GL20_DRVBEHAVIOUR_GEARPOS              0x06
#define GL20_DRVBEHAVIOUR_ACCST                0x07
#define GL20_DRVBEHAVIOUR_FUELUSED             0x08
#define GL20_DRVBEHAVIOUR_PEDALOPENING         0x09
#define GL20_DRVBEHAVIOUR_BREAKPEDAL           0x0A
#define GL20_DRVBEHAVIOUR_CLUTCHST             0x0B
#define GL20_DRVBEHAVIOUR_WHEELANGLE           0x0C
#define GL20_DRVBEHAVIOUR_CONSUMPTION          0x0D
#define GL20_DRVBEHAVIOUR_ENGPERTRQ            0x0E
#define GL20_DRVBEHAVIOUR_FRICTIONTRQ          0x0F
#define GL20_DRVBEHAVIOUR_ACCMODE              0x10
#define GL20_DRVBEHAVIOUR_METHANOLCON          0x11
#define GL20_DRVBEHAVIOUR_ENGINEFUELCON        0x12
#define GL20_DRVBEHAVIOUR_ENGINEFUELECON       0x13
#define GL20_DRVBEHAVIOUR_WIPERSTATUS          0x14
#define GL20_DRVBEHAVIOUR_LOWBEAMSTATUS        0x15
#define GL20_DRVBEHAVIOUR_HIGHBEAMSTATUS       0x16
#define GL20_DRVBEHAVIOUR_RANGEEXTENDERSTS     0x17
#define GL20_DRVBEHAVIOUR_INSTRUMENTSCREENSTS  0x18
#define GL20_DRVBEHAVIOUR_ENGINETOTALHOURS  0x19
#define GL20_DRVBEHAVIOUR_CRUISECONTROLSWITCHSTATUS     0x1A
#define GL20_MAX_DRVBEHAVIOUR_INFO     0x1B
#define GL20_DRVBEHAVIOUR_ALARMINFO      	   0x1C
#define GL20_DRVBEHAVIOUR_ECOENGSPEEDDURATION  0x1D
#define GL20_DRVBEHAVIOUR_AVGENGSPEED  		   0x1E
#define GL20_DRVBEHAVIOUR_MAXENGSPEED  		   0x1F
#define GL20_DRVBEHAVIOUR_MAXENGSPEED  		   0x1F
#define GL20_DRVBEHAVIOUR_BRAKEDURATION  	   0x20
#define GL20_DRVBEHAVIOUR_BRAKEDISTANCE  	   0x21
#define GL20_DRVBEHAVIOUR_BRAKETIMES 	   	   0x22
#define GL20_DRVBEHAVIOUR_MAXSPEEDMINUTE 	   0x23
#define GL20_DRVBEHAVIOUR_TRIPRESON 	   	   0x24

/* electricVehicleStatus index */
#define GL20_ELEVEHICLE_IFCHARGE               0x01
#define GL20_ELEVEHICLE_PLUGGEDIN              0x02
#define GL20_ELEVEHICLE_CHARGELIGHT            0x03
#define GL20_ELEVEHICLE_SOC1                   0x04
#define GL20_ELEVEHICLE_AVESOC                 0x05
#define GL20_ELEVEHICLE_SOH                    0x06
#define GL20_ELEVEHICLE_REALSOH                0x07
#define GL20_ELEVEHICLE_CHARGELEV              0x08
#define GL20_ELEVEHICLE_TIMTOFULLCHARGE        0x09
#define GL20_ELEVEHICLE_SOCCONNECT             0x0A
#define GL20_ELEVEHICLE_CHARGERGUNST           0x0B
#define GL20_ELEVEHICLE_DISTTOEMPTYBAT         0x0C
#define GL20_ELEVEHICLE_EMS48VSOC              0x0D
#define GL20_ELEVEHICLE_EMSHVRBSERR            0x0E
#define GL20_ELEVEHICLE_EMSRBSMODEL            0x0F
#define GL20_ELEVEHICLE_EMSOVPACTIVE           0x10
#define GL20_ELEVEHICLE_EMSPACKTEMP1           0x11
#define GL20_ELEVEHICLE_EMSPACKTEMP2           0x12
#define GL20_ELEVEHICLE_CHARGEHVSTS            0x15
#define GL20_ELEVEHICLE_PTREADY                0x16
#define GL20_ELEVEHICLE_AVERPOWERCONSUMPT      0x17
#define GL20_ELEVEHICLE_BOOKCHARGESTS          0x18
#define GL20_ELEVEHICLE_BOOKCHARGESTTIME       0x19
#define GL20_ELEVEHICLE_BOOKCHARGEENDTIME      0x1A
#define GL20_ELEVEHICLE_CHARGETYPE             0x1B
#define GL20_ELEVEHICLE_CHARGECURRENT          0x1C
#define GL20_ELEVEHICLE_CHARGEVOLTAGE          0x1D
#define GL20_ELEVEHICLE_CHARGETIMES            0x1E
#define GL20_ELEVEHICLE_DISCHARGEST            0x1F
#define GL20_ELEVEHICLE_ENABLEPOWERST          0x20
#define GL20_ELEVEHICLE_REMOTEPEADY            0x21
#define GL20_ELEVEHICLE_EMS48VSOC2             0x23
#define GL20_ELEVEHICLE_BMSOUTPUTC             0x24
#define GL20_ELEVEHICLE_BMSOUTPUTV             0x25
#define GL20_ELEVEHICLE_BMSOUTPUTCS            0x26
#define GL20_ELEVEHICLE_BMSOUTPUTVS            0x27
#define GL20_ELEVEHICLE_BATTTOTALDISENY            0x28
#define GL20_ELEVEHICLE_ACCUMULATEDCHGCAP          0x29
#define GL20_ELEVEHICLE_PLUGGEDIN_1          0x32
#define GL20_ELEVEHICLE_PLUGGEDIN_2          0x33

/* mcu index */
#define GL20_ELEVEHICLE_MCU1POWER               0x01
#define GL20_ELEVEHICLE_MCU1ACTTRQ              0x02
#define GL20_ELEVEHICLE_MCU1SPEED               0x03
#define GL20_ELEVEHICLE_MCU2POWER               0x11
#define GL20_ELEVEHICLE_MCU2ACTTRQ              0x12
#define GL20_ELEVEHICLE_MCU2SPEED               0x13
#define GL20_ELEVEHICLE_MCU3POWER               0x21
#define GL20_ELEVEHICLE_MCU3ACTTRQ              0x22
#define GL20_ELEVEHICLE_MCU3SPEED               0x23
#define GL20_ELEVEHICLE_MCU4POWER               0x31
#define GL20_ELEVEHICLE_MCU4ACTTRQ              0x32
#define GL20_ELEVEHICLE_MCU4SPEED               0x33
#define GL20_ELEVEHICLE_MCU_MAX               0x34
/* dmsdata index */
#define GL20_DMSDATA_TIREDDRIVESTS             0x03
#define GL20_DMSDATA_UNSAFEDRIVESTS            0x04

/* tpmsdata index */
#define GL20_TPMSDATA_tirepress              0x01
#define GL20_TPMSDATA_tiretemp               0x02
#define GL20_TPMSDATA_tirepressloss          0x03
#define GL20_TPMSDATA_tirepresswarn          0x04
#define GL20_TPMSDATA_sensorSts              0x05
#define GL20_TPMSDATA_BatterySts             0x06
#define GL20_TPMSDATA_SingallMissingSts      0x07
#define GL20_TPMSDATA_SystemFault            0x08

#define GL20_WHEEL_COUNT  8



/* lockspeed index */
#define GL20_DRIVSAFEINF_LOCKSPEED           0x01


#define GL20_INFO_MCUSTA_INFO                0x01
#define GL20_INFO_XCALL_INFO                 0x02 

#define GL20_INFO_MCUSTA_MAX_INFO    (MCU_STAT_MAX+1)

#define GL20_INFO_CGW_Diag_INFO                0x00
#define GL20_INFO_REMOTE_DIAG_MAX_INFO    (GL20_INFO_CGW_Diag_INFO+1)

// veh   inspection 
#define GL20_AIRBAGSTS                                  0x00

#define GL20_PEPSSYSTEMSTS		                        0x01

#define GL20_SAFETYSTS		                            0x02

#define GL20_WASHERFLUID		                        0x03

#define GL20_FRONTREARVIEWMIRROR_LEVEL                  0x04
#define GL20_FRONTREARVIEWMIRROR_HIGH                   0x05
#define GL20_FRONTREARVIEWMIRROR_LOW                    0x06
#define GL20_LEFTREARVIEWMIRROR_LEVEL                   0x07
#define GL20_LEFTREARVIEWMIRROR_HIGH                    0x08
#define GL20_LEFTREARVIEWMIRROR_LOW                     0x09
#define GL20_RIGHTREARVIEWMIRROR_LEVEL                  0x0A
#define GL20_RIGHTREARVIEWMIRROR_HIGH                   0x0B
#define GL20_RIGHTREARVIEWMIRROR_LOW                    0x0C



#define GL20_LOWPRESSUREOILPUMPWORKSTS                  0x0D
#define GL20_FAULTSTS                                   0x0E
#define GL20_EHPS_WARNINGLAMPSTS                        0x0F
#define GL20_EHPS_STOPLAMPSTS                           0x10

#define GL20_IAPU_WARNINGLAMPSTS                        0x11
#define GL20_IAPU_STOPLAMPSTS                           0x12

#define GL20_EPB_BRAKESYSERRSTS                         0x13
#define GL20_EPB_BRAKESHOEWEARWARN                      0x14
#define GL20_EPB_WARNINGLAMPSTS                         0x15
#define GL20_EPB_STOPLAMPSTS                            0x16
#define GL20_EPB_EBSREDLAMPSTS                          0x17
#define GL20_EPB_ABSAMBERLAMPSTS                        0x18

#define GL20_FIRSTBATTERYDEFECT                         0x19
#define GL20_SECONDBATTERYDEFECT                        0x1A

#define GL20_TCU_STOPREQ                                0x1B
#define GL20_TCU_WORKSHOPREQ                            0x1C
#define GL20_LOWAIRPRE                                  0x1D

#define GL20_DRIVERALARMSYSTEMSTS                       0x1E
#define GL20_DRIVINGPERFORMANCELIMITIONSYSTEMSTS        0x1F
#define GL20_EMS_WARNINGLAPMSTS                         0x20
#define GL20_EMS_STOPLAMPSTS                            0x21
#define GL20_OBDLAMPSTS                                 0x22
#define GL20_AIRFILTERRESTLAMPSTS                       0x23
#define GL20_ENGOILPRESSURELOWLAMPSTS                   0x24

#define GL20_ELECTRICDRIVECIRCUITWATERPUMPFAULTLEVERL   0x25
#define GL20_EXTENDEDRANGECIRCUITWATERPUMPFAULTLEVERL   0x26
#define GL20_BATTERYCIRCUITWATERPUMPFAULTLEVEL          0x27
#define GL20_COOLANTLEVELLOWLAMPSTS                     0x28

#define GL20_HIGHVOLTAGESYSTEMFAULTLAMSTS               0x29

#define GL20_HV_BMS_BATTISOLATIONSTS               0x2A
#define GL20_HV_BMS_BATTISOLATIONFAULT               0x2B
#define GL20_HV_PMS_INTELLOCKLOOPSTS               0x2C
#define GL20_MCU_MOTOR1FLTLEVEL               0x2D
#define GL20_MCU_MOTOR2FLTLEVEL               0x2E
#define GL20_MCU_MOTOR3FLTLEVEL               0x2F
#define GL20_MCU_MOTOR4FLTLEVEL               0x30
#define GL20_TCU_TRANSWARNINGiNDICATOR               0x31
#define GL20_TCU_TRANSLOWAIRWARNING              0x32
#define GL20_VEH_INSPECTION_MAX_NUM                     0x40


/* VehInspection diagnosticFaultList 车辆体检诊断告警功能项*/
#define GL20_CHZC_LRTURNLIGHTERR                         0x00
#define GL20_CHZC_RRTURNLIGHTERR                         0x01
#define GL20_CHZC_REARFOGLIGHTERR                        0x02
#define GL20_CHZC_BRAKLIGHTERR                           0x03
#define GL20_CHZC_TRAILERRTURNLIGHTERR                   0x04
#define GL20_CHZC_TRAILERBRAKLIGHTERR                    0x05
#define GL20_CZC_LTURNLIGHTERR                           0x06
#define GL20_CZC_RTURNLIGHTERR                           0x07
#define GL20_CZC_LOWBEAMLIGHTERR                         0x08
#define GL20_CZC_HIGHBEAMLIGHTERR                        0x09
#define GL20_CZC_FRONTFOGLIGHTERR                        0x0A
#define GL20_BMS_FAULTLEVEL                              0x0B
#define GL20_BMS_SUBFLTLEVELL                            0x0C
#define GL20_DCDC_24V_OUTOVERVOLT                        0x0D
#define GL20_DCDC_24V_OUTOVERCURR                        0x0E
#define GL20_BDCAC_OUTOVERCURR                           0x0F
#define GL20_BDCAC_EMOVERLOADFAULT                       0x10
#define GL20_BDCAC_EMOUTLACKPHSFLT                       0x11
#define GL20_BDCAC_EMLOCKROTFAULT                        0x12
#define GL20_SDCAC_OUTOVERCURR                           0x13
#define GL20_SDCAC_EMOVERLOADFAULT                       0x14
#define GL20_SDCAC_EMOUTLACKPHSFLT                       0x15
#define GL20_SDCAC_EMLOCKROTFAULT                        0x16
#define GL20_GCU_MOTORSYSOVERCURRTALARM                  0x17
#define GL20_GCU_MOTORSPDHIGHALARM                       0x18
#define GL20_GCU_ROTATEINVERTERFLT                       0x19
#define GL20_GCU_MOTORUCURRSENSORFLT                     0x1A
#define GL20_GCU_IGBTFLT                                 0x1B
#define GL20_EBS_REDWARNINGSIGNAL                        0x1C
#define GL20_ABS_AMBERWARNINGSTATE                       0x1D
#define GL20_EBS_ABS_FULLYOPERATIONAL                    0x1E
#define GL20_EHPS_G_REDSTOPLAMPSTS                       0x1F
#define GL20_EHPS_G_AMBERWARNINGLAMPSTS                  0x20
#define GL20_EHPS_P_LPWORKSTS                            0x21
#define GL20_PMS_SDCACSTOPFAULT                          0x22
#define GL20_EPB_REDSTOPLAMPSTATUS                       0x23
#define GL20_EPB_AMBERWARNLAMPSTATUS                     0x24
#define GL20_TCU_WORKSHOPREQ_DIAG                        0x25
#define GL20_TCU_TRANSWARNINGINDICATOR_DIAG              0x26
#define GL20_TCU_STOPREQ_DIAG                            0x27
// #define GL20_TCU_TRANSWARNINGINDICATOR_DIAG              0x28
#define GL20_DR_DM1_SPN_LOW_8                            0x28
#define GL20_DR_DM1_SPN_SECOND_BYTE                      0x29
#define GL20_DR_FMI                                      0x2A
#define GL20_DR_DM1_SPN_HIGH_3                           0x2B
#define GL20_VEH_INSPECTION_DIAG_MAX_NUM                 0x2D


#define GL20_VEHICLE_TIER_CNT                0x08

//TTS 语音MMI应答
#define GL20_MAX_TTS_DATA_INFO          5
#define GL20_TTS_MMI_SHOW_APP           0x01
#define GL20_TTS_MMI_RESP_STATUS        0x00    //MMIRespon

typedef enum
{
    GL20_NGEAR_SWITCHOFF = 0,
    GL20_NGEAR_SWITCHON,
} gl20_Ngear_switch_t;


/* drive safety status */
typedef struct
{
    int info[GL20_MAX_VEHICLE_INFO];
    uint8_t speedvlt_tbl[64];
    uint8_t engsts_tbl[64];
    uint8_t chargests_tbl[64];
    uint8_t engblocksts_tbl[64];
    uint8_t keysts_tbl[64];
    uint8_t powermode_tbl[64];    
} gl20_vehicle_t;
/* drive safety status */
typedef struct
{
    int info[GL20_MAX_DRIVESAFE_INFO];
    uint8_t srsstate_tbl[64];
    uint8_t alarm_tbl[64];
    uint8_t ddoor_tbl[64];
    uint8_t pdoor_tbl[64];
    uint8_t drdoor_tbl[64];
    uint8_t prdoor_tbl[64];
    uint8_t dlkdoor_tbl[64];
    uint8_t plkdoor_tbl[64];
    uint8_t drlkdoor_tbl[64];
    uint8_t prlkdoor_tbl[64];
    uint8_t trunkstate_tbl[64];
    uint8_t trunklkstate_tbl[64];
    uint8_t enghood_tbl[64];
    uint8_t centlksts_tbl[64];
    uint8_t dseatbelt_tbl[64];
    uint8_t handbrakests_tbl[64];
    uint8_t epb_tbl[64];
    uint8_t epbv_tbl[64];
    uint8_t bulbstate_tbl[64];
    uint8_t thirdL_ride_tbl[64];
    uint8_t thirdM_ride_tbl[64];
    uint8_t thirdR_ride_tbl[64];
    
} gl20_driv_Safe_t;

/* Maintenance status */
typedef struct
{
    int info[GL20_MAX_MAINTEN_INFO];
    uint8_t tyretempd_tbl[64];
    uint8_t tyretempp_tbl[64];
    uint8_t tyretempdr_tbl[64];
    uint8_t tyretemppr_tbl[64];
    uint8_t tyrepresd_tbl[64];
    uint8_t tyrepresp_tbl[64];
    uint8_t tyrepresdr_tbl[64];
    uint8_t tyreprespr_tbl[64];
    uint8_t tyreprewarnd_tbl[64];
    uint8_t tyreprewarnp_tbl[64];
    uint8_t tyreprewarndr_tbl[64];
    uint8_t tyreprewarnpr_tbl[64];
    uint8_t servwarn_tbl[64];   
} gl20_mainten_t;

/* runningStatus status */
typedef struct
{
    int info[GL20_MAX_RUNNING_INFO];
    uint8_t oilpreswarn_tbl[64];
} gl20_running_t;

/* climateStatus status */
typedef struct
{
    int info[GL20_MAX_CLIMATE_INFO];
    uint8_t winstdv_tbl[64];
    uint8_t winstpv_tbl[64];
    uint8_t winstdrv_tbl[64];
    uint8_t winstprv_tbl[64];
    uint8_t ventst_tbl[4];
    uint8_t exttempv_tbl[4];
    uint8_t preclimactive_tbl[4];
    uint8_t aircleansts_tbl[4];
    uint8_t drvheatsts_tbl[4];
    uint8_t drvventsts_tbl[4];
    uint8_t defroststs_tbl[4];
} gl20_climate_t;

/* drivingBehaviourStatus status */
typedef struct
{
    int info[GL20_MAX_DRIVESAFE_INFO];
    uint8_t ccsts_tbl[64];
    uint8_t gearpos_tbl[64];
    uint8_t gearpos_tbl_use_flag;
    uint8_t acc_tbl[64];
	uint8_t collision_tbl[64];
    uint8_t CWarnLlevel_tbl[64];
    uint8_t BrakeValidity_tbl[64];
} gl20_drvbehaviour_t;

/* electricVehicleStatus status */
typedef struct
{
    int info[GL20_MAX_ELEVEHICLE_INFO];
    int mcu_info[GL20_ELEVEHICLE_MCU_MAX];
    uint8_t ifcharg_tbl[64];
    uint8_t pluggedin_tbl[64];
    uint8_t chargelight_tbl[64];
    uint8_t socconect_tbl[64];
    uint8_t charest_tbl[64];
    uint8_t emshvrbserr_tbl[64];
    uint8_t rbsmode_tbl[64];
    uint8_t emsovpactive_tbl[64];
    uint8_t chargehvsts_tbl[64];
    uint8_t ptready_tbl[64];
    uint8_t bookchargests_tbl[64];
    uint8_t chargetype_tbl[64];
    uint8_t dischargest_tbl[64];
    uint8_t enpowerst_tbl[64];
    uint8_t remoteready_tbl[64];
} gl20_elevehicle_t;


/* dmsdata */
typedef struct
{
    int info[GL20_MAX_DMSDATA_INFO];
} gl20_dmsdata_t;

/* tpmsdata */
typedef enum
{
    GLPB_WHEEL_011 = 0,
    GLPB_WHEEL_111,
    GLPB_WHEEL_022,
    GLPB_WHEEL_021,
    GLPB_WHEEL_121,
    GLPB_WHEEL_122,
    GLPB_WHEEL_032,
    GLPB_WHEEL_031,
    GLPB_WHEEL_131,
    GLPB_WHEEL_132,
    GLPB_WHEEL_MAX,
} gl20_wheel_index_t;

typedef struct
{
    int info[GL20_MAX_TPMSDATA_INFO];
    uint8_t tyrenum;
    uint8_t cnt;
    uint8_t index[GLPB_WHEEL_MAX];
    int bufno[GL20_MAX_TPMSDATA_INFO];//车辆的轮胎不一样,按顺序存储info的index
} gl20_tpmsdata_t;


/* lockspeed */
typedef struct
{
    int info[GL20_MAX_LOCKSPEED_INFO];
} gl20_lockspeed_t;



/* mcustat status */
typedef struct
{
    int info[GL20_INFO_MCUSTA_MAX_INFO];
    char chg[GL20_INFO_MCUSTA_MAX_INFO];
    double value[GL20_INFO_MCUSTA_MAX_INFO];
} gl20_mcustat_t;

/* mcustat status */
typedef struct
{
    int info[GL20_INFO_VEH_STATUS_PARAM_MAX];
    char chg[GL20_INFO_VEH_STATUS_PARAM_MAX];
    double value[GL20_INFO_VEH_STATUS_PARAM_MAX];
} gl20_veh_stat_param_t;

/* remote diag status */
typedef struct
{
    int info[GL20_INFO_REMOTE_DIAG_MAX_INFO];
} gl20_remote_sig_t;

/* vehi inspection  */
typedef struct
{
    int info[GL20_VEH_INSPECTION_MAX_NUM];
} gl20_veh_inspection_t;

/* vehi inspection  */
typedef struct
{
    int info[GL20_VEH_INSPECTION_DIAG_MAX_NUM];
} gl20_veh_inspection_diag_t;


typedef struct _travel_info_t
{
    int info[MIN_TRAVEL_DATA_SFX_MAX];
} gl20_travel_info_t;

typedef struct _oemmsd_info_t
{
    int info[MIN_OEMMSD_DATA_SFX_MAX];
} gl20_oemmsd_info_t;


typedef struct _t2s_info_t
{
    int info[GL20_MAX_TTS_DATA_INFO];
} gl20_t2s_info_t;

typedef struct _gl20_trigger_t
{
	uint8_t triflag;
    int info[GL20_MAX_TRIGGER_INFO];
} gl20_trigger_info_t;




typedef struct _gl20_info_t
{
	uint8_t datatype;
    gl20_vehicle_t vehicle;
    gl20_driv_Safe_t  driveSafe;
    gl20_mainten_t  mainten;
    gl20_running_t  running;
    gl20_climate_t  climat;
    gl20_drvbehaviour_t  drvbehaviour;
	gl20_elevehicle_t elevehicle;
    gl20_dmsdata_t dmsdata;
    gl20_tpmsdata_t tpmsdata;
    gl20_lockspeed_t lockspeed;
    gl20_mcustat_t mcustat;
    gl20_veh_stat_param_t stat_param;
    gl20_remote_sig_t remote_sig;
    gl20_veh_inspection_t inspection;
    gl20_veh_inspection_diag_t inspection_diag;
    gl20_travel_info_t travel;
    gl20_oemmsd_info_t oemmsd;
    gl20_t2s_info_t t2s; //TTS 语音
	gl20_trigger_info_t trigger;
    struct _gl20_info_t* next;
} gl20_info_t;


typedef struct
{
    uint8_t  data[PACK_DATA_LEN_MAX];
    uint32_t len;
    uint32_t seq;
    uint32_t type;
    uint64_t timestamp;
    list_t *list;
    list_t  link;
} gl20_pack_t;

/* 位置信息 */
typedef struct
{
    int isValid;
    uint32_t longitude;
    uint32_t latitude;
    uint32_t isNorth;
    uint32_t isEast;
    uint32_t direction;
    uint32_t kms;
	uint32_t stateUsed;
    int altitude;
} gl20_postion_t;




#define   TBOX_SINGLE_PACK_LEN   59
#define   TBOX_MPURECV_PACK_LEN  1024


typedef struct
{
    uint8_t msg_type;       // 包信息类型
    uint8_t pack_num;       // 包数
    uint16_t pack_len;      // 包长度
    uint8_t pack_flow_id;   // 包流水号
    uint8_t data[TBOX_SINGLE_PACK_LEN];       // 单包数据
}ST_MPUSend_DataPack_Type;


typedef struct{
    uint8_t  type;           // 类型
    uint16_t pack_len;       // 包长度
    uint8_t  recv_len;       // 接收的长度
    uint8_t  data[TBOX_MPURECV_PACK_LEN]; 
}ST_MPURecv_Pack_Type;



typedef enum
{
    POWER_OFF = 0,   //OFF熄火
    POWER_ACC,       //ACC
    POWER_ON,        //ON
    POWER_START,     //START
    POWER_RESERVE,   //保留
    POWER_RESERVE1,  //保留1
    POWER_ERROR,     //错误
    POWER_INVALID,   //无效
    POWER_STMAX,     //
}GL20_VEH_POWER_ST;

typedef enum
{
    UNLOCK   = 0, //未锁
    LOCK,         //上锁
    ERROR,        //错误
    INVAILD1,     //无效
}GL20_DOORLOCK_ST;

typedef struct
{
    gl20_wheel_index_t  index;
    uint8_t tireNO;
    uint8_t wheelID;
}gl20_tyredata_t;


typedef enum
{
	DATA_SCHEDULE = 0,
    DATA_TRIGGER = 1,
}data_type_t;

typedef enum
{
    CSQ_NONE = 0,   //无信号
    CSQ_POOR,     
    CSQ_MODERATE,   
    CSQ_GOOD,     
    CSQ_GREAT,   
    CSQ_EXCELL,  
}CSQ_SIGNAL_LEVEL;

extern const gl20_tyredata_t TPMSdata_TAB[];

extern int gl20_data_init(void);
extern void gl20_emmc_status_set(uint8_t st);
extern void gl20_data_ack_pack(void);
extern void gl20_data_timeout_pack(void);
extern void gl20_set_confitem_flag(unsigned char flag);
extern int gl20_VehicleParam_AdditionalVehicleStatus_set( VehicleParam_AdditionalVehicleStatus *des);
extern int gl20_pb_release_VehicleParam_tpmsData(VehicleParam *vehiclepobj);
extern int gl20_VehicleParam_temStatus_set(VehicleParam_TEMStatus *des);
extern int gl20_VehicleParam_oemmsd_set(VehicleParam_OEMMSD *des);
extern int gl20_VehicleParam_DrivingSafetyStatus_set(gl20_info_t *gbinf, VehicleParam_DrivingSafetyStatus *des);
extern int gl20_VehicleParam_maintenanceStatus_set(gl20_info_t *gbinf, VehicleParam_MaintenanceStatus *des);
extern int gl20_VehicleParam_climateStatus_set(gl20_info_t *gbinf, VehicleParam_ClimateStatus *des);
extern int gl20_VehicleParam_runningStatus_set(gl20_info_t *gbinf, VehicleParam_RunningStatus *des);
extern int gl20_VehicleParam_DoorLockStatus_set(gl20_info_t *gbinf, VehicleParam_DrivingSafetyStatus *des);
extern int gl20_VehicleParam_electricVehicleStatus_set(gl20_info_t *gbinf, VehicleParam_ElectricVehicleStatus *des);
extern int gl20_VehicleParam_DrivingSafetyStatus_seatBeltStatus_set(gl20_info_t *gbinf, VehicleParam_DrivingSafetyStatus *des);
extern int gl20_VehicleParam_Position_set(VehicleParam_Position *des,unsigned char filter);
extern int gl20_notification_data_init(void);
extern void gl20_notification_save_realtm(VehicleParam_Notification_Reason            reason, uint64_t uptime);
extern uint32_t gl20_get_workvol_value(void);
extern void gl20_trigger_status_clear_report(void);
extern gl20_info_t*  get_gl20_info(void);
extern int gl20_get_gnss_info(void);
extern int get_postion_info(gl20_postion_t* postion_t,unsigned char filter);
extern int gl20_digital_key_rec_handle(gl20_t *gl20);
extern int gl20_digital_key_data_report(gl20_t *gl20);
extern int gl20_svt_data_report(gl20_t *gl20);
extern void gl20_set_datintv(uint16_t intv);
extern uint16_t gl20_get_datintv(void);
extern int Vehicle_scheduleCarInfo_data_set(VehicleParam_ScheduleCarInfo *des);
extern uint64_t  get_gl20_cantag(void);
extern int gl20_pb_release_schedulecarinfo_function(VehicleParam *vehiclepobj);
extern uint32_t gl20_get_mcustat(MCU_STAT_TYPE type);
extern unsigned gl20_data_get_charge_st(void);
extern unsigned gl20_data_get_charge_st_msgid(void);
extern unsigned gl20_data_get_vehicle_speed(void);
extern double   gl20_data_get_vehicle_odo(void);
extern unsigned gl20_data_get_ptready(void);
extern unsigned gl20_data_get_engspeed(void);
extern unsigned gl20_data_get_remote_sig(void);
extern unsigned gl20_data_get_proximityUnlock_st(void);
extern unsigned gl20_data_get_leftLock_st(void);
extern unsigned gl20_data_get_Door1Lock_st(void);
extern unsigned gl20_data_get_Door2Lock_st(void);
extern unsigned gl20_data_get_power_st(void);  
extern unsigned gl20_get_power_N72(void);
extern unsigned gl20_data_get_powermode(void);
extern int gl20_pb_release_AdditionalVehicleStatus_flexibleMaintenance(VehicleParam *vehiclepobj);
extern int gl20_vehi_inspection_rec_ack(MainParam *msg_MainParam, gl20_t *gl20);   
extern int gl20_veh_inspection_report(gl20_t *gl20);
extern void gl20_check_inspection(void); 
extern int gl20_veh_inspection_save(gl20_info_t *gbinf);
extern int gl20_DrivingBehaviourStatus_alarmInfo_set(gl20_info_t *gbinf, VehicleParam_DrivingBehaviourStatus *pobj);
extern int gl20_pb_release_DrivingBehaviourStatus_alarmInfo(VehicleParam *vehiclepobj);
extern int gl20_emmc_st_notify_func(uint8_t stat);
extern uint32_t gl20_get_canact_st(void);
extern int gl20_data_get_sequenceId(char *input, int in_len);
extern int gl20_cache_save_all(void);
extern void set_power_mode(void);
extern int gl20_powerst_data_init(void);
#endif
