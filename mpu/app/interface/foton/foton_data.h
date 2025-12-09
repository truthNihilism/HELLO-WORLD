#ifndef __FOTON_DATA_H__
#define __FOTON_DATA_H__

#define FT_MAX_PACK_CELL    800
#define FT_MAX_PACK_TEMP_2016    800
#define FT_MAX_PACK_TEMP    9
#define FT_MAX_FUEL_TEMP    200
#define FT_MAX_FUEL_INFO    50
#define FT_MAX_VEHI_INFO    FT_VINF_MAX
#define FT_MAX_WARN_INFO    32
#define FT_MAX_MOTOR_INFO   FT_MINF_MAX
#define FT_MAX_ENGIN_INFO   4
#define FT_MAX_EXTR_INFO    16
#define FT_MAX_MOTOR            8   // 0-8表示对应电机，大于8为组合判断信号
#define FT_MAX_MOTOR_SIG        0x10 		
#define FT_BIGDATA_MAX_WARN_INFO 512
#define FT_MAX_AEBS_DWARN_INFO   FT_AEINF_MAX
#define FT_CUSTOM_MAX_WARN_INFO 64
#define FT_MAX_CHAREPORT_INFO   FT_CTRL_MAX
#define FT_MAX_CYCLE_INFO    FT_CTRL_CYCLE_MAX
#define FT_POWERON_SELF_TIME          (12*1000)
#define FT_MAX_COLD_INFO    16
#define FT_MAX_EXTERN_INFO  FT_EXTERN_MAX

/* vehicle type */
#define FT_VEHITYPE_ELECT   0x01	
#define FT_VEHITYPE_HYBIRD  0x02	
#define FT_VEHITYPE_GASFUEL 0x03	
/* vehicle information index */
#define FT_VINF_STATE       0x00
#define FT_VINF_CHARGE      0x01
#define FT_VINF_SPEED       0x02
#define FT_VINF_ODO         0x03
#define FT_VINF_VOLTAGE     0x04			
#define FT_VINF_CURRENT     0x05		
#define FT_VINF_SOC         0x06
#define FT_VINF_DCDC        0x07
#define FT_VINF_SHIFT       0x08		
#define FT_VINF_INSULAT     0x09
#define FT_VINF_ACCPAD      0x0a			
#define FT_VINF_BRKPAD      0x0b		
#define FT_VINF_DRVIND      0x0c			
#define FT_VINF_BRKIND      0x0d			
#define FT_VINF_VEHIMODE    0x0e			
#define FT_VINF_BAT_REMAIN_ENERGY    0x0f	  //动力电池可用能量（SOE1）
#define FT_VINF_COOLST  	0x10			
#define FT_VINF_HEATST   	0x11			
#define FT_VINF_BAT_HEATST  0x12			
#define FT_VINF_READY  		0x13		
#define FT_VINF_SING_CELL_AVER_TMP 	 0x14	
#define FT_VINF_DCDCTMP 	0x15			
#define FT_VINF_DCDC_CUR 	0x16			
#define FT_VINF_DCDC_VOL  	0x17			
#define FT_VINF_GUN_TMP_1  	0x18		
#define FT_VINF_GUN_TMP_2   0x19		
#define FT_VINF_HIGHBEAM 	0x1A		
#define FT_VINF_LOWBEAM  	0x1B			
#define FT_VINF_SEATBELT 	0x1C			
#define FT_VINF_WIPER  		0x1D			
#define FT_VINF_L_GLASSLIFT 0x1E		
#define FT_VINF_R_GLASSLIFT 0x1F		
#define FT_VINF_DRVDOORST 	0x20		
#define FT_VINF_PASSDOORST  0x21			
#define FT_VINF_HORNST  	0x22		
#define FT_VINF_POWER_BAT_CHARING_REQ  		0x23		
#define FT_VINF_POWER_BAT_HEAT_REQ  		0x24			
#define FT_VINF_CHARGE_MODE     			0x25						
#define FT_VINF_POWER_DASH_SPEED			0x26		
#define FT_VINF_VCU_FAULT_LEVEL				0x27	 // VCU故障等级	
#define FT_VINF_ACCPEDALST       0x28
#define FT_VINF_DCAC_RUN_STATE   0x31
#define FT_VINF_FAN_GEAR         0x32
#define FT_VINF_TURN_DIRECTION   0x33
#define FT_VINF_AC_RUN_STATE     0x34
#define FT_VINF_CELLVOL_ACCURACY  0x35
#define FT_VINF_ODO_TWO          0x36
#define FT_VINF_ODO_THREE        0x37
#define FT_VINF_MSSPEED          0x38
#define FT_VINF_ODO_1            0x39
#define FT_VINF_ACCPAD1          0x3A
#define FT_VINF_SPEED_REAL_TIME_DATA        0x3B    //Use To M4 Vehicle Type Real Time Data Car Speed
#define FT_VINF_READY_2                     0x3C

/*    long range control add    */

#define FT_VINF_RIGHT_LIGHT_STATE           0x3D    //右转灯状态
#define FT_VINF_LEFT_LIGHT_STATE            0x3E    //左转灯状态
#define FT_VINF_CAUTION_LIGHT_STATE         0x3F    //警示灯状态
#define FT_VINF_DRIVER_DOOR_LOCK_STATE      0x40    //司机门锁状态
#define FT_VINF_RIGHT_REAR_DOOR_STATE       0x41    //右后面开闭状态
#define FT_VINF_LEFT_REAR_DOOR_STATE        0x42    //左后门开闭状态
#define FT_VINF_KEY_POSITION_STATE          0x43    //钥匙位置
#define FT_VINF_BCM_HAND_RESP_RESULT        0x44    //握手结果
/*    long range control end    */

#define FT_VINF_HANDBRAKE                   0x45    //手刹开关状态
#define FT_VINF_DOOROPENSW                  0x46    //门碰开关
#define FT_VINF_CAR_SPEED_BY_ABS            0x47

#define FT_VINF_RIGHT_FRONT_DOOR_STATE      0x49    //右前门开闭状态
#define FT_VINF_LEFT_FRONT_DOOR_STATE       0x50    //左前门开闭状态

#define FT_VINF_SPEED_ICM                   0x51    //speed from ICM usr EVB2
#define FT_VING_ODO_ICM                     0x52    //odo from ICM user EVB2

#define FT_VINF_ACCM_CMPSROPVOL              0x53    //空调压缩机工作电压
#define FT_VINF_ACCM_CMPSROPRNT              0x54    //空调压缩机工作电流
#define FT_VINF_ACCM_CMPSRSTS                0x55    //空调压缩机工作状态
#define FT_VINF_VCU_VEHWEIGHT                0x56    //VCU检测车重模式 0x212
#define FT_VINF_ECC_COMP_REQ                0x57    //制冷请求
#define FT_VINF_VECC_WPTC_REQ               0x58    //制热请求
#define FT_VINF_BMS_TOTAL_CHG_PWR           0x59    //电池累积充电电量
#define FT_VINF_BMS_TOTAL_DISCHG_PWR        0x5A    //电池累积放电电量
#define FT_VINF_VCU_INSTANT_CONSUMED_POWER  0x5B    //瞬时电耗
/* OTA 升级前置条件信号 */
#define FT_VINF_OTA_VehicleSpeed            0x5C //车速
#define FT_VINF_OTA_HVConnect               0x5D //高压连接状态
#define FT_VINF_OTA_ParkingBrakeSwitch      0x5E //手刹状态

/* 预警功能 */
#define FT_VINF_BATY_THERMAL_WARN_STM       0x5F //动力电池热失控预警           //调整到数变
#define FT_VINF_SLIPPERY_ROAD_WARN_STM      0x60 //车辆溜坡报警                //调整到数变
#define FT_VINF_LIBMS_CHA_REQ               0x61 //蓄电池补电请求
#define FT_VINF_LIBMS_FAU_STA               0x62 //蓄电池故障状态
#define FT_VINF_LIBMS_RECHARGE_STA          0x63 //蓄电池低压锂电池补电状态
#define FT_VINF_LIBMS_VOL                   0x64 //蓄电池电压
#define FT_VINF_LIBMS_CUR                   0x65 //蓄电池电流
#define FT_VINF_LIBMS_SOC                   0x66 //蓄电池SOC
#define FT_VINF_LIBMS_TEMP                  0x67 //蓄电池温度
#define FT_VINF_LIBMS_SOH                   0x68 //蓄电池SOH
#define FT_VINF_LIBMS_COUNTER               0x69 //蓄电池计数器
#define FT_VINF_LIBMS_RMTALM_REQ            0x6A //蓄电池远程报警请求
#define FT_VINF_LIBMS_T1                    0x6B //蓄电池电芯温度1
#define FT_VINF_LIBMS_T2                    0x6C //蓄电池电芯温度2
#define FT_VINF_LIBMS_T_MOS                 0x6D //MOS温度
#define FT_VINF_LIBMS_V_Out                 0x6E //输出外部电压
#define FT_VINF_LIBMS_AlarmLowVolt          0x6F //电压过低报警
#define FT_VINF_LIBMS_AlarmHighVolt         0x70 //电压过高报警
#define FT_VINF_LIBMS_AlarmChgOverCur       0x71 //充电过流故障预警
#define FT_VINF_LIBMS_AlarmDischgOverCur    0x72 //放电过流故障报警
#define FT_VINF_LIBMS_AlarmChgHighTemp      0x73 //充电高温报警
#define FT_VINF_LIBMS_AlarmDischgHighTemp   0x74 //放电高温报警
#define FT_VINF_LIBMS_State_ChgMOS          0x75 //充电MOS状态
#define FT_VINF_LIBMS_State_DischgMOS       0x76 //放电MOS状态
#define FT_VINF_LIBMS_State_HeatMOS         0x77 //加热MOS状态
#define FT_VINF_LIBMS_State_HeaterLoop      0x78 //加热回路状态
#define FT_VINF_LIBMS_AlarmLowVol_Total     0x79 //总电压低报警
#define FT_VINF_LIBMS_AlarmChgLowTemp       0x7A //充电温度低报警
#define FT_VINF_LIBMS_AlarmDisChgLowTemp    0x7B //放电温度低报警
#define FT_VINF_LIBMS_AlarmHighVol_Total    0x7C //总电压高报警
#define FT_VINF_LIBMS_AlarmMOSOverTemp      0x7D //MOS温度高报警
#define FT_VINF_LIBMS_AlarmHeat_OverCtrl    0x7E //加热回路控制失效
#define FT_VINF_LIBMS_FaultChgMOS           0x7F //充电MOS故障
#define FT_VINF_LIBMS_FarltDisChgMOS        0x80 //放电MOS故障
#define FT_VINF_LIBMS_Fault_HeatMOS         0x81 //加热MOS故障
#define FT_VINF_LIBMS_State_Work            0x82 //系统工作状态
#define FT_VINF_LIBMS_V1                    0x83 //1号单体电压
#define FT_VINF_LIBMS_V2                    0x84 //2号单体电压
#define FT_VINF_LIBMS_V3                    0x85 //3号单体电压
#define FT_VINF_LIBMS_V4                    0x86 //4号单体电压
#define FT_VINF_LIBMS_V5                    0x87 //5号单体电压
#define FT_VINF_LIBMS_V6                    0x88 //6号单体电压
#define FT_VINF_LIBMS_V7                    0x89 //7号单体电压
#define FT_VINF_LIBMS_V8                    0x8A //8号单体电压
#define FT_VINF_LIBMS_AlarmDarkCur_ERR      0x8B //静态电流异常提醒
#define FT_VINF_LIBMS_AlarmPWR_OFF          0x8C //断电保护提醒
#define FT_VINF_AlarmLowSOC                 0x8D //SOC低报警
/* 预警功能 end */
/* 远程诊断sdk start */
#define FT_VINF_VBUS_VCU4_St_Gears                 0x8E //档位状态
#define FT_VINF_VBUS_VCU5_N_SOC                    0x8F //动力电池剩余电量
#define FT_VINF_VBUS_VCU5_N_DCVoltage              0x90 //动力电池总电压
/* 远程诊断sdk end */
//add for V7.4
#define FT_VINF_VBUS_VCU4_N_AverageConsumedPower   0x91 //平均电耗
#define FT_VINF_Vehicle_Power_consumption          0x92 //整车耗电量 
#define FT_VINF_EngRecovery_Power_accumulation     0x93 //能量回收电量
#define FT_VINF_Driving_Power_consumption          0x94 //驱动系统耗电量     
#define FT_VINF_Appliance_Power_consumption        0x95 //电器用电量 
#define FT_VINF_TM_Power_consumption               0x96 //热管理系统用电量 
#define FT_VINF_V2X_Power_consumption              0x97 //对外放电用电量 
/* OTA-25.10.16 start */
#define FT_VINF_CabAntitheftSts                    0x98//车身防盗状态（周期发送）
#define FT_VINF_AmbAirT                            0x99//Temperature of air surrounding vehicle.
/* OTA-25.10.16 end */
#define FT_VINF_BAT_NEG_RESIST                     0x9A //动力电池负极对GND绝缘电阻
//add for battery charge
#define FT_VINF_LI_BAT_ST                          0x9B //锂电池低压蓄电池补电状态
#define FT_VINF_VDCU_BAT_ST                        0x9C //铅酸电池低压蓄电池补电状态
#define FT_VINF_IVI_RemoteDiagAuthnResult          0x9D //远程诊断授权结果
#define FT_VINF_MORTOR_TEMP                        0x9E //电机进口水温信号
#define FT_VINF_N_TEMPFL                           0x9F //前左轮温度
#define FT_VINF_N_TEMPFR                           0xA0 //前右轮温度
#define FT_VINF_N_TEMPRL                           0xA1 //后左轮温度
#define FT_VINF_N_TEMPRR                           0xA2 //后右轮温度
#define FT_VINF_N_PRESSUREFL                       0xA3 //前左轮压力
#define FT_VINF_N_PRESSUREFR                       0xA4 //前右轮压力
#define FT_VINF_N_PRESSURERL                       0xA5 //后左轮压力
#define FT_VINF_N_PRESSURERR                       0xA6 //后右轮压力
#define FT_VINF_MAX      FT_VINF_N_PRESSURERR + 1

/* motor information index */
#define FT_MINF_STATE       0x00
#define FT_MINF_MCUTMP      0x01		
#define FT_MINF_SPEED       0x02
#define FT_MINF_TORQUE      0x03
#define FT_MINF_MOTTMP      0x04			
#define FT_MINF_VOLTAGE     0x05	//gb no use	
#define FT_MINF_CURRENT     0x06	//gb no use		
#define FT_MINF_POWER     	0x07    //gb no use		
#define FT_MINF_MCUSEQ     	0x08
#define FT_MINF_MCUNUM     	0x09
#define FT_MINF_MAX         FT_MINF_MCUNUM + 1

/* fuel cell information index */
#define FT_FCINF_VOLTAGE    0x00
#define FT_FCINF_CURRENT    0x01
#define FT_FCINF_RATE       0x02
#define FT_FCINF_MAXTEMP    0x03
#define FT_FCINF_MAXTEMPID  0x04
#define FT_FCINF_MAXCCTT    0x05
#define FT_FCINF_MAXCCTTID  0x06
#define FT_FCINF_MAXPRES    0x07
#define FT_FCINF_MAXPRESID  0x08
#define FT_FCINF_HVDCDC     0x09
#define FT_FCINF_STACKTEMP  0x0a
#define FT_FCINF_AIRVOL     0x0b
#define FT_FCINF_AIRCUR     0x0c
#define FT_FCINF_HCPVOL     0x0d
#define FT_FCINF_HCPCUR     0x0e
#define FT_FCINF_TOTAL      0x0f

#define FT_FCINF_FCU_376_FuelCellStack_SUM              0x00
#define FT_FCINF_FCU_378_FCVolt                         0x01   
#define FT_FCINF_FCU_382_FCVolt                         0x02
#define FT_FCINF_FCU_378_FCCurr                         0x03
#define FT_FCINF_FCU_382_FCCurr                         0x04
#define FT_FCINF_FCU_55A_FCFCStack1_H2InletPre          0x05
#define FT_FCINF_FCU_55B_FCFCStack2_H2InletPre          0x06
#define FT_FCINF_FCU_55A_FCFCStack1_AirInletPre         0x07
#define FT_FCINF_FCU_55B_FCFCStack2_AirInletPre         0x08
#define FT_FCINF_FCU_55A_FCFCStack1_AirInletTemp        0x09
#define FT_FCINF_FCU_55B_FCFCStack2_AirInletTemp        0x0A
#define FT_FCINF_FCU_55A_FCFCStack1_TempProbeNum        0x0B
#define FT_FCINF_FCU_55B_FCFCStack2_TempProbeNum        0x0C
#define FT_FCINF_FCU_390_FCOutStack_WaterTemp           0x0D
#define FT_FCINF_FCU_397_FCStack2_OutWaterTemp1         0x0E
#define FT_FCINF_HMS_386_HydrSysHighestTemp             0x0F
#define FT_FCINF_HMS_386_HydrSysHighestTempNum          0x10
#define FT_FCINF_HMS_386_HydrSysHighestConc             0x11
#define FT_FCINF_HMS_386_HydrSysHighestConcNum          0x12
#define FT_FCINF_HMS_385_HydrMaxPr                      0x13
#define FT_FCINF_HMS_385_HydrMaxPrCode                  0x14
#define FT_FCINF_FCU_378_DCDCHVSt                       0x15
#define FT_FCINF_HMS_391_pct_SOC                        0x16
#define FT_FCINF_FCU_371_DCDCHVTemp                     0x17

#define FT_FCINF_MAX        FT_FCINF_FCU_371_DCDCHVTemp + 1
#define FT_FCINF_TEMPTAB    0x100

/* engine information index */
#define FT_EINF_STATE       0x00
#define FT_EINF_SPEED       0x01
#define FT_EINF_FUELRATE    0x02
#define FT_EINF_MAX         (FT_EINF_FUELRATE + 1)

/* extremum index */
#define FT_XINF_MAXVPID     0x00
#define FT_XINF_MAXVCID     0x01
#define FT_XINF_MAXV        0x02
#define FT_XINF_MINVPID     0x03
#define FT_XINF_MINVCID     0x04
#define FT_XINF_MINV        0x05
#define FT_XINF_MAXTPID     0x06
#define FT_XINF_MAXTCID     0x07
#define FT_XINF_MAXT        0x08
#define FT_XINF_MINTPID     0x09
#define FT_XINF_MINTCID     0x0a
#define FT_XINF_MINT        0x0b
#define FT_XINF_MAX         (FT_XINF_MINT + 1)

/* warn index */
#define FT_WINF_BATTTEMPDIFF   		0x00	
#define FT_WINF_BATTTEMPHIGH    	0x01	
#define FT_WINF_BATTOVERVLT   		0x02		
#define FT_WINF_BATTUNDERVLT    	0x03	
#define FT_WINF_SOCLOW    			0x04		
#define FT_WINF_BATTSIGOVERVLT  	0x05		
#define FT_WINF_BATTSIGUNDERVLT    	0x06		
#define FT_WINF_SOCHIGH    			0x07		
#define FT_WINF_SOCJUMP   			0x08		
#define FT_WINF_BATTMISMATCH 		0x09		
#define FT_WINF_BATTSIGDIFF    		0x0a			
#define FT_WINF_INSULATION    		0x0b		
#define FT_WINF_DCDCTEMP   			0x0c		
#define FT_WINF_BRAK_SYS  	 		0x0d		
#define FT_WINF_DCDCSTATUS  		0x0e	
#define FT_WINF_MOTORCTRLTEMP    	0x0f			
#define FT_WINF_HIGHVLTLOCK    		0x10		
#define FT_WINF_MOTORTMEP   		0x11		
#define FT_WINF_BATTOVERCHARGE    	0x12	

#define FT_XINF_WARN_MAX         (FT_WINF_BATTOVERCHARGE +1)


/* bigdata_warn */
#define FT_BWINF_BATTTEMPDIFF				0x00	
#define FT_BWINF_DISCURREXCSEC				0x01		
#define FT_BWINF_DISCURREXCTHREE			0x02		
#define FT_BWINF_BATTLOWTEMP				0x03		
#define FT_BWINF_UNEVENTEMP					0x04	
#define FT_BWINF_BMSLOWVOLABNOR				0x05		
#define FT_BWINF_BMSHIGHVOLABNOR			0x06	
#define FT_BWINF_HEATCIRCUITFAIL			0x07		
#define FT_BWINF_MSDOPENCIRCUIT				0x08		
#define FT_BWINF_TOTALNEGRELAYOF			0x09	
#define FT_BWINF_DCCURTEMPHIGH				0x0a		
#define FT_BWINF_PRECHARGERELAY				0x0b		
#define FT_BWINF_BDSIGVOLACQFAILTWO			0x0c		
#define FT_BWINF_BDTEMPACQFAILONE			0x0d		
#define FT_BWINF_HEATCIRCFAILTWO			0x0e		
#define FT_BWINF_SIGVOLHIGHTWO				0x0f	
#define FT_BWINF_TOTALVOLHIGHTWO			0x10		
#define FT_BWINF_TEMPHIGHONE				0x11		
#define FT_BWINF_INSULAFAULTONE				0x12			
#define FT_BWINF_POSPRECHARCONTADH			0x13		
#define FT_BWINF_TOTALNEGRELAYADH			0x14		
#define FT_BWINF_CURSENSORFAIL				0x15		
#define FT_BWINF_VCUMSGTIMEOUT				0x16		
#define FT_BWINF_SLVCTRLBDCOMFAIL			0x17	
#define FT_BWINF_TEMPACQFAILTWO				0x18		
#define FT_BWINF_CHARGESOCKNTCFAIL			0x19	
#define FT_BWINF_CC2FAIL					0x1a	
#define FT_BWINF_FCHARGECANCOMFAIL			0x1b		
#define FT_BWINF_HEATFILMCONTOPENCIRFAIL	0x1c 			
#define FT_BWINF_OBCMSGRECVTIMEOUT			0x1d 		
#define FT_BWINF_TOTALVOLLOWTHREE			0x1e 	
#define FT_BWINF_HEATCONTADHTHERR			0x1f 		
#define FT_BWINF_CHARGECUROVERLIMITTHREE	0x20 			
#define FT_BWINF_SIGOVERCHARGEPROT			0x21 		
#define FT_BWINF_SIGVOLLOWTHREE				0x22 	
#define FT_BWINF_BATTFIRE					0x23 	
#define FT_BWINF_LOWVOLBATTVOLHIGH			0x24		

#define FT_BWINF_MCUROLLCOUNTEREXCEPT		0x25	
#define FT_BWINF_BMSROLLCOUNTEREXCEPT		0x26		
#define FT_BWINF_DCDCROLLCOUNTEREXCEPT		0x27	
#define FT_BWINF_DCDCMSGRECVTIMEOUT			0x28	
#define FT_BWINF_BRAKMCUROLLCOUNTEREXCEPT	0x29		
#define FT_BWINF_TURNMCUROLLCOUNTEREXCEPT	0x2a			
#define FT_BWINF_TURNMCUMSGRECVTIMEOUT		0x2b		
#define FT_BWINF_ABSROLLCOUNTEREXCEPT		0x2c	
#define FT_BWINF_ABSMSGRECVTIMEOUT			0x2d	
#define FT_BWINF_ABSMSGLOST					0x2e		
#define FT_BWINF_HTCUROLLCOUNTERECEPT		0x2f	
#define FT_BWINF_HTCUMSGRECVTIMEOUT			0x30	
#define FT_BWINF_FCUROLLCOUNTERECEPT		0x31		
#define FT_BWINF_FCUMSGRECVTIMEOUT			0x32	
#define FT_BWINF_TCUROLLCOUNTERECEPT		0x33		
#define FT_BWINF_TCUMSGRECVTIMEOUT			0x34	
#define FT_BWINF_BMSWAKEUPSIGDRVCO			0x35		
#define FT_BWINF_BCUBMSWAKEUPSIGDRVCSTP		0x36	
#define FT_BWINF_BCUBMSWAKEUPSIGDRVCSTG		0x37	
#define FT_BWINF_HSPEEDFANRELAYDRVCSTG		0x38	
#define FT_BWINF_HSPEEDFANRELAYDRVCSTP		0x39		
#define FT_BWINF_HSPEEDFANRELAYDRVCO		0x3a	
#define FT_BWINF_COOLPUMPRELAYDRVCSTG		0x3b	
#define FT_BWINF_COOLWPUMPRELAYDRVCSTP		0x3c		
#define FT_BWINF_COOLWPUMPRELAYDRVCSTO		0x3d	
#define FT_BWINF_LSPEEDFANRELAYDRVCO		0x3e	
#define FT_BWINF_LSPEEDFANRELAYDRVCSTP		0x3f		
#define FT_BWINF_LSPEEDFANRELAYDRVCSTG		0x40	
#define FT_BWINF_ACRACTRLLINETPSFAIL		0x41			
#define FT_BWINF_ACRACTRLLINESCTGFAIL		0x42		
#define FT_BWINF_ACRACTRLLINEOCFAIL			0x43	
#define FT_BWINF_PTCCTRLRELAYDRVCO			0x44	
#define FT_BWINF_PTCCTRLRELAYDRVCPTS		0x45	
#define FT_BWINF_PTCCTRLRELAYDRVCPTG		0x46	
#define FT_BWINF_ACCPADSCTGONE				0x47	
#define FT_BWINF_ACCPADSCTPONE				0x48	
#define FT_BWINF_ACCPADSCTGTWO				0x49		
#define FT_BWINF_ACCPADSCTPTWO				0x4a	
#define FT_BWINF_ACTEMPCTPS					0x4b	
#define FT_BWINF_ACTEMPCTGS					0x4c	
#define FT_BWINF_ATMOPRESSSTPS				0x4d	
#define FT_BWINF_ATMOPRESSSTGS				0x4e	
#define FT_BWINF_VCUBCANBUSOFF				0x4f	
#define FT_BWINF_U702HOT					0x50			
#define FT_BWINF_U702FAULT					0x51		
#define FT_BWINF_SENSORPOWERUNDERVOLT		0x52	
#define FT_BWINF_SENSORPOWEROVERVOLT		0x53		
#define FT_BWINF_LOWVOLBATTVOLLOW			0x54		
#define FT_BWINF_GEARFAIL					0x55	
#define FT_BWINF_MCUMSGRECVTIMEOUT			0x56		
#define FT_BWINF_BMSMSGRECVTIMEOUT			0x57		
#define FT_BWINF_DCDCLOST					0x58	
#define FT_BWINF_BRAKMCUMSGRECVTIMEOUT		0x59	
#define FT_BWINF_BRAKMCULOST				0x5a			
#define FT_BWINF_TURNMCULOST				0x5b			
#define FT_BWINF_HTCULOST					0x5c		
#define FT_BWINF_FCULOST					0x5d			
#define FT_BWINF_TCULOST					0x5e			
#define FT_BWINF_DCDCACTCTRLLINESCOC		0x5f			
#define FT_BWINF_DCDCACTCTRLLINESTGOT		0x60		
#define FT_BWINF_PEURUNOC					0x61	
#define FT_BWINF_PENRUNPSC					0x62		
#define FT_BWINF_PENRUNSTG					0x63	
#define FT_BWINF_VACPUMPOC					0x64	
#define FT_BWINF_VACPUMSCOP					0x65	
#define FT_BWINF_VACPUMSCTG					0x66		
#define FT_BWINF_VACSENSORCOP				0x67		
#define FT_BWINF_VACSENSORCTG				0x68		
#define FT_BWINF_VACPUMPLEAK				0x69	
#define FT_BWINF_VACPUMPTIMEOUT				0x6a	
#define FT_BWINF_VACPUMPFAIL				0x6b		
#define FT_BWINF_AIRPUMPLEAK				0x6c	
#define FT_BWINF_AIRPUMPTIMEOUT				0x6d	
#define FT_BWINF_AIRPUMPFAIL				0x6e		
#define FT_BWINF_MCUSPOWERCHIPHEAT			0x6f	
#define FT_BWINF_TWAYTHROPOSTSIGSYNCFAIL	0x70		
#define FT_BWINF_BMSLOST					0x71	
#define FT_BWINF_MAINCHIPSPOWERUNDERVOL		0x72		
#define FT_BWINF_MAINCHIPSPOWEROVERVOL		0x73		
#define FT_BWINF_MCVCUSPCHIPWATCHDOGERR		0x74		
#define FT_BWINF_MCULOST					0x75	
#define FT_BWINF_INPUTOVERVOL				0x76	
#define FT_BWINF_INPUTUNDERVOL				0x77	
#define FT_BWINF_OUTPUTOVERVOL				0x78		
#define FT_BWINF_OUTPUTUNDERVOL				0x79		
#define FT_BWINF_INPUTOVERCUR				0x7a	
#define FT_BWINF_OUTPUTOVERCUR				0x7b	
#define FT_BWINF_SECONDARYOVERTEMPER		0x7c		
#define FT_BWINF_OUTPUTSCFAULT				0x7d	
//#define FT_BWINF_DCDCHARDFAULT				0x7e	
#define FT_BWINF_COMTIMEOUT					0x7f	
//#define FT_BWINF_INNERCOMTIMEOUT			0x80	
#define FT_BWINF_MCUBUSOVERVOLONE			0x81	
#define FT_BWINF_MCUBUSUNDERVOLONE			0x82	
#define FT_BWINF_RESERVEOVERSPEED			0x83		
#define FT_BWINF_MCUACTDISCHARGEFAIL		0x84			
#define FT_BWINF_THREEPHASECURUNBALANCE		0x85	
#define FT_BWINF_IGBTDRVOVERCURUTWO			0x86		
#define FT_BWINF_IGBTDRVOVERCURVTWO			0x87			
#define FT_BWINF_IGBTDRVOVERCURWTWO			0x88		
#define FT_BWINF_MCUBUSOVERVOLTWO			0x89		
#define FT_BWINF_MCUBUSUNDERVOLTWO			0x8a			
#define FT_BWINF_IGBTHEATTWO				0x8b		
#define FT_BWINF_MOTOROVERTEMPTWO			0x8c		
#define FT_BWINF_POSIOVERSPEEDTWO			0x8d		
#define FT_BWINF_MCUBUSOFFTWO				0x8e			
#define FT_BWINF_MCUPROTIMEOUT				0x8f		
#define FT_BWINF_VCULOST					0x90			
#define FT_BWINF_MCUEEPROMFAULT				0x91			
#define FT_BWINF_STALLFAULT					0x92	
#define FT_BWINF_INVERTEROVERLOAD			0x93	
#define FT_BWINF_MOTOROVERLOAD				0x94		
#define FT_BWINF_POSIOVERSPEEDONE			0x95			
#define FT_BWINF_UPHASECURSENSORZEROFAULT	0x96			
#define FT_BWINF_VPHASECURSWENSORZEROFAULT	0x97		
#define FT_BWINF_PHASECURSENSORZEROFAULT	0x98		
#define FT_BWINF_IGBTDRVOVERCURUTHREE		0x99	
#define FT_BWINF_IGBTDRVOVERCURVTHREE		0x9a		
#define FT_BWINF_IGBTDRVOVERCURWTHREE		0x9b		
#define FT_BWINF_BUSCURSEMSORZERO			0x9c	
#define FT_BWINF_MCUBUSOVERCUR				0x9d		
#define FT_BWINF_MCUFEEDHIGHVOLDISC			0x9e			
#define FT_BWINF_MCUBUSOVERVOL				0x9f	
#define FT_BWINF_MCUBUSOVERVOLTHREE			0Xa0		
#define FT_BWINF_IGBTOVERTEMPTHREE			0xa1		
#define FT_BWINF_TORQUEMISCTRL				0xa2		
#define FT_BWINF_MOTOROVERTEMPTHREE			0xa3	
#define FT_BWINF_POSIOVERSPEEDTHREE			0xa4		
#define FT_BWINF_IGBTHARDDECTFAULT			0xa5	
#define FT_BWINF_IGBTHARDLOWVOLDECTFAULT	0xa6			
#define FT_BWINF_MCUOUTPUT5VOL				0xa7		
#define FT_BWINF_MCULOWVOLPSFAIL			0xa8			
#define FT_BWINF_MCUBUSOFFTHREE				0xa9			
#define FT_BWINF_MCUBUSUNDERVOLTHREE		0xaa		
#define FT_BWINF_MCUCHIPSOFTINTERRUPTFAULT	0xab		
#define FT_BWINF_MCUPOWERONSELFTEST			0xac			
#define FT_BWINF_MOTORSELFLEARNFAULT		0xad		
#define FT_BWINF_DATAOVERFLOW				0xae		
#define FT_BWINF_PHASEHARDCURHARDTEST		0xaf	
#define FT_BWINF_IGBTTEMPSENSORSCOC			0xb0		
#define FT_BWINF_MOTORTEMPSENSORSCOC		0xb1			
#define FT_BWINF_CHARGECUROVERLIMTTWO		0xb2		
#define FT_BWINF_MCURESOVERBREADDOWNFAULT	0xb3		
#define FT_BWINF_MCUSPEED					0x101		
#define FT_BWINF_BREAK_SYS_FAIL             0x102

#define FT_XINF_BIGDATAWARN_MAX         FT_BWINF_BREAK_SYS_FAIL +1
#define FT_AEINF_AEBS_ST				0x00	        //AEBS状态
#define FT_AEINF_AEBS_ENABLE_ST			0x01	        //AEBS使能开关状态	
#define FT_AEINF_FRONT_CAR_SPEED		0x02	        //前车车速	
#define FT_AEINF_FRONT_CAR_DIST			0x03	        //前车距离	
#define FT_AEINF_YELLOW_ALARM			0x04	        //黄色警告	
#define FT_AEINF_TROU_CODE_1			0x05	        //Diagnostic Trouble Code	
#define FT_AEINF_LDW_ENABLE				0x06	        //LDWS使能信号	
#define FT_AEINF_R_SIDE_ALARM			0x07	        // 右偏报警	
#define FT_AEINF_L_SIDE_ALARM			0x08	        //左偏报警	
#define FT_AEINF_R_LANE			        0x09	        //右侧车道线	
#define FT_AEINF_L_LANE				    0x0a	        //左侧车道线	
#define FT_AEINF_LDW_EBABLE_ST			0x0b	        //LDWS使能状态	
#define FT_AEINF_LDW_SYS_ST				0x0c	        //LDWS系统状态	
#define FT_AEINF_YELLOW_F				0x0d	        //Amber warning lamp statusLDWS黄色故障	
#define FT_AEINF_TROU_CODE_2			0x0e	        //Diagnostic Trouble Code	
#define FT_AEINF_DEC_REQ_1				0x0f	        //减速度请求1
#define FT_AEINF_EBI_1				    0x10	        //EBI模式1	
#define FT_AEINF_XBR_PIOR_1				0x11	        //XBR优先级1	
#define FT_AEINF_XBR_CTRL_1				0x12	        //XBR控制模式1	
#define FT_AEINF_DEC_REQ_2				0x13	        //减速度请求2	
#define FT_AEINF_EBI_2				    0x14	        //EBI模式2	
#define FT_AEINF_XBR_PIOR_2				0x15	        //XBR优先级2	
#define FT_AEINF_XBR_CTRL_2				0x16	        //XBR控制模式2	
#define FT_AEINF_SEC		    		0x17	        //The seconds 	
#define FT_AEINF_MIN				    0x18	        //The minutes 	
#define FT_AEINF_HOUR				    0x19	        //The hour 	
#define FT_AEINF_MON				    0x1a	        //The month	
#define FT_AEINF_DAY				    0x1b	        //The day 	
#if 0
#define FT_AEINF_YEAR				    0x1c	        //The year 	
#else
#define FT_AEINF_Trail_ReverseSw2_ST    0x1c
#endif
#define FT_AEINF_MIN_OFFSET				0x1d	        //The minute component of the offset between the UTC time and date and a local time zone time and date.	
#define FT_AEINF_HOUR_OFFSET			0x1e	        //The hour component of the offset between the UTC (Universal Time Coordinate) time and date and a local time zone time	
#define FT_AEINF_AEBS_ACTIVE_ST			0x1f	        //ABS激活状态	
#define FT_AEINF_BRAKE_ST				0x20	        //制动踏板位置	
#define FT_AEINF_AEBS_FO				0x21	        //Signal which indicates whether an ABS system is fully operational or whether its functionality is reduced by a defect or by	
#define FT_AEINF_TROU_CODE_3			0x22	        //Diagnostic Trouble Code	
#define FT_AEINF_CURSE_OUT_1			0x23	        //巡航退出请求1	
#define FT_AEINF_CURSE_OUT_2			0x24	        //巡航退出请求2	
#define FT_AEINF_F_AXLE_SPEED 			0x25	        //前桥速度	
#define FT_AEINF_RSpeed_F_Axle_LW 		0x26	        //前桥左轮相对速度	
#define FT_AEINF_RSpeed_F_Axle_RW		0x27	        //前桥右轮相对速度	
#define FT_AEINF_RSpeed_R_Axle_LW_1		0x28	        //后桥左轮相对速度1	
#define FT_AEINF_RSpeed_R_Axle_RW_1		0x29	        //后桥右轮相对速度1	
#define FT_AEINF_RSpeed_R_Axle_LW_2		0x2a	        //后桥左轮相对速度2	
#define FT_AEINF_RSpeed_R_Axle_RW_2		0x2b	        //后桥右轮相对速度2	
#define FT_AEINF_PRESS_F_Axle_LW		0x2c	        //前桥左轮气压	
#define FT_AEINF_PRESS_F_Axle_RW		0x2d	        //前桥右轮气压	
#define FT_AEINF_PRESS_1_Axle_LW		0x2e	        //桥1左轮气压	
#define FT_AEINF_PRESS_1_Axle_RW		0x2f	        //桥1右轮气压	
#define FT_AEINF_PRESS_2_Axle_LW		0x30	        //桥2左轮气压	
#define FT_AEINF_PRESS_2_Axle_RW		0x31	        //.桥2右轮气压	
#define FT_AEINF_PRESS_3_Axle_LW		0x32	        //桥3左轮气压	
#define FT_AEINF_PRESS_3_Axle_RW		0x33	        //桥3右轮气压	
#define FT_AEINF_XBR_SYS_ST				0x34	        //XBR系统状态	
#define FT_AEINF_XBR_CTRL_3				0x35	        //XBR控制模式3	
#define FT_AEINF_XBR_ACCLE_LIMIT		0x36	        //XBR加速度限制	
#define FT_AEINF_PARK_BRAKE_LAMP		0x37	        //驻车制动指示灯	
#define FT_AEINF_WB_SPEED				0x38	        //Speed of the vehicle as calculated from wheel or tailshaft speed.车速	
#define FT_AEINF_BRAKE_SWITCH 			0x39	        //脚刹	
#define FT_AEINF_TG_Speed				0x3a	        //"Speed of the vehicle registered by the tachograph.车速	
#define FT_AEINF_ESP1				    0x3b	        //ESP状态1	
#define FT_AEINF_ESP2				    0x3c	        //ESP状态2	
#define FT_AEINF_SteerWheelAngle		0x3d	        //方向盘转角	
#define FT_AEINF_YawRate 				0x3e	        //横摆角速度	
#define FT_AEINF_LateralAccele 			0x3f	        //横向加速度	
#define FT_AEINF_LongAccele 	        0x40	        //纵向加速度	
#define FT_AEINF_EngTorqueMode 			0x41	        //.发动机扭矩模式	
#define FT_AEINF_DrvPercentTorque 		0x42	        //驾驶员请求扭矩百分比	
#define FT_AEINF_EngSpeed				0x43	        //发动机转速	
#define FT_AEINF_SRCOfEngCtrl 			0x44	        //发动机控制来源	
#define FT_AEINF_Accel_PedalPos1		0x45	        //油门踏板	
#define FT_AEINF_Vehicle_Weight 		0x46	        //整车重量	
#define FT_AEINF_TurnLightSW			0x47	        //转向灯开关	
#define FT_AEINF_HazardSw				0x48	        //危险报警灯开关	
#define FT_AEINF_CurrentGear 			0x49	        //当前档位	
#define FT_AEINF_ReverseSw				0x4a	        //变速箱倒档开关	
#define FT_AEINF_WiperSw_ST				0x4b	        //雨刮开关状态	
#define FT_AEINF_LOWBeamST				0x4c	        //近光灯输出状态	
#define FT_AEINF_HighbeamST				0x4d	        //远光灯输出状态	
#define FT_AEINF_SYS_CUR_ST				0x4e	        //系统当前状态	
#define FT_AEINF_LDW_ENABLE_ST			0x4f	        //LDWS功能开启状态	
#define FT_AEINF_LD_R_SIDE				0x50	        //车辆已向右偏离车道	
#define FT_AEINF_LD_L_SIDE				0x51	        //车辆已向左偏离车道	
#define FT_AEINF_MDIST_F				0x52	        //前方主要目标距离	
#define FT_AEINF_MREL_SPEED_F			0x53	        //前方主要目标相对速度	
#define FT_AEINF_LDW_LAMP				0x54	        //LDW故障灯	
#define FT_AEINF_FCW_LAMP				0x55	        //FCW故障灯	
#define FT_AEINF_Trail_ABS_FO		    0x60	        //挂车ABS工作状态	
#define FT_AEINF_Trail_ABS_CON_ST		0x61            //挂车ABS连接状态
#define FT_AEINF_Trail_CON_ST		    0x62           //挂车连接状态
#define FT_AEINF_Trail_FAN_SW		    0x63           //远近光开关
#define FT_AEINF_Trail_ReverseSw_ST		0x64           //倒档开关状态
#define FT_AEINF_Trail_AEBS_ENABLE_ST	0x65	        //AEBS使能开关状态	

/*用于充电信息采集   */
#define FT_DATA_BMS_SINGLE_CHE_PWD   	0x7e	    	//已充电能量(单次)
#define FT_DATA_VBUS_VCU_CRUISESPEED	0x7f	    	//巡航目标车速
#define FT_DATA_REMAIN_CHARGE_TIME		0x80			//剩余充电时间
#define FT_DATA_REMAIN_RUN_MILA			0x81			//剩余可行驶里程
#define FT_DATA_ENERGY_PER_100KM	    0x82			//百公里电耗

#define FT_DATA_HYDROGEN_SOC            0x83            /* 氢气SOC */
#define FT_DATA_FC_RUNNING_POWER        0x84            /* 燃料电池功率 */
#define FT_DATA_FC_SETTING_POWER        0x85            /* 燃料电池目标功率 */
#define FT_DATA_FC_WORKST_CODE          0x86            /* 燃料电池工作状态码 */
#define FT_DATA_FC_FAULT_RANK           0x87            /* 燃料电池故障等级 */
#define FT_DATA_FC_NP_INS_RESISTANCE    0x88            /* 动力电池负极对GND绝缘电阻, Negative Pole Insulation Resistance */

#define FT_DATA_PWR_BAT_HEALTH_STATE    0x89            /* 动力电池健康状态 SOH */
#define FT_DATA_ENERGY_REGEN_RANK       0x8a            /* 制动能量回收挡位 Energy Regeneration Rank */
#define FT_DATA_EBI_SWITCH_STATE        0x8b            /* EBI开关状态 EBI Switch */
#define FT_DATA_ENERGY_REGEN_STATE      0x8c            /* 能量回收标志位 Energy Regeneration State */
#define FT_DATA_PB_MAX_AVAIL_ENERGY     0x8d            /* 动力电池系统最大可用能量 Power Battery Max Available Energy */
#define FT_DATA_VBUS_VCU_ST_CRUISE      0x8e            /* 巡航状态 */
#define FT_DATA_VBUS_VCU_ST_CHARGERLINE 0x8f            /* 充电线连接状态 */

//FT_SPE_CARTYPE_IS_VALID
//cartype[6]:皮卡:P0038:GD0xx ft_inf->aebs_dwarn[]
#define FT_EC_BR7_St_HBBIntervention       0X90
#define FT_EC_TPMS1_F_SensorFL             0X91
#define FT_EC_TPMS1_F_SensorFR             0X92
#define FT_EC_TPMS1_F_SensorRL             0X93
#define FT_EC_TPMS1_F_SensorRR             0X94
#define FT_EC_LA1_F_PosLampF               0X95
#define FT_EC_LA1_F_PosLampR               0X96
#define FT_EC_LA1_F_RFogLamp               0X97
#define FT_EC_LA1_F_ReverseLamp            0X98
#define FT_EC_LA1_F_DirectionLampL         0X99
#define FT_EC_LA1_F_DirectionLampR         0X9A
#define FT_EC_LA1_F_BrakeLamp              0X9B
#define FT_EC_LA1_F_CHMSL                  0X9C
#define FT_EC_LA1_F_DayRunLamp             0X9D
#define FT_EC_LA1_F_WelcomeLamp            0X9E
#define FT_EC_LA1_F_LisencePlateLamp       0X9F
#define FT_EC_LA1_F_HCM_L_Fault            0XA0
#define FT_EC_LA1_F_HCM_R_Fault            0XA1
#define FT_EC_LA1_F_SSMLinError            0XA2
#define FT_EC_BD1_F_DDCM                   0XA3
#define FT_EC_BD1F_DDCMLINError            0XA4
#define FT_EC_BD1_F_SunroofLINError        0XA5
#define FT_EC_BCM_F_FPASLINError           0XA6
#define FT_EC_BCM_F_RPASLINError           0XA7
//#define FT_EC_EAS_ACCM_CmpsrSts_car6              //[G1034] 0x381 Motorola LsB 40 2 <<FOTON_P203EV_CAN_Matrix_TBOX_20241010——TBOX增加特定场景数据采集（新增部分）.xlsx>>
#define FT_EC_DCDC_351_FaultLevel          0XA8     //[G710E] 0x351 Motorola MSB 63 3 [0|2]  <<FOTON_CEV_ECAN_T-BOX_CAN_V2.9_20240105.xlsx>>
#define FT_EC_VCU5_F_OverTemperature       0XA9
//#define FT_EC_VCU5_F_OverTemperature     0XAA    //GC0DB
//#define FT_EC_AC1_St_CompresReq          0XAB
//#define FT_EC_AC4_Front_EVAP_Temp        0XAC
#define FT_EC_MCU_220_MOT_VCU_REQ_car6     0XAA
#define FT_EC_MCU_225_MOT_VCU_REQ_car6     0XAB
#define FT_EC_MCU2_226_MOT_VCU_REQ_car6    0XAC
#define FT_EC_BMS_230_BattFAULT_VCU_REQ_car6   0XAD //0x230 Motorola MSB 50 3 [0|5] <<FOTON_CEV_ECAN_T-BOX_CAN_V2.9_20240105.xlsx>>
#define FT_EC_BMS_230_BATTFAULT_Indicator_car6 0XAE //0x230 Motorola MSB 25 2 [0|3] <<FOTON_CEV_ECAN_T-BOX_CAN_V2.9_20240105.xlsx>>
#define FT_EC_OBC_320_FaultLevel_car6      0XAF
#define FT_EC_OBC_321_OBC_STA_car6         0XB0
//#define FT_EC_DCDC_351_FaultLevel        0xB5    //G710E
#define FT_EC_DCDC_352_FaultLevel          0xB1
#define FT_EC_DCDC_353_FaultLevel          0xB2
#define FT_EC_DCDC_354_FaultLevel          0xB3
#define FT_EC_DCDC_355_FaultLevel          0xB4
#define FT_EC_DCDC_356_FaultLevel          0xB5
//#define FT_EC_DCDC_351_STA               0xBB    //G1007
#define FT_EC_DCDC_352_STA                 0xB6
#define FT_EC_DCDC_353_STA                 0xB7
#define FT_EC_DCDC_354_STA                 0xB8
#define FT_EC_DCDC_355_STA                 0xB9
#define FT_EC_DCDC_356_STA                 0xBA
#define FT_EC_VCU_213_VCU_FAULT_LEVEL_car6 0xBB
#define FT_EC_BMS_230_HV_OFF_REQ_car6      0xDA     //0x230 Motorola MSB 61 1 [0|1] <<FOTON_M4-L_Matrix_J1939_Tbox_V1.7_混动_202401011.xlsx>>
//cartype[0]:轻卡:P038:GD0xx ft_inf->aebs_dwarn[]
#define FT_EC_EPB1_WarningLamp             0XBC     //0x18FFB150
#define FT_EC_ASREngCtrlActive             0XBD     //0x18F0010B
#define FT_EC_ASRBrakeCtrlActive           0XBE     //0x18F0010B
#define FT_EC_AntiLockBrakingActive        FT_AEINF_AEBS_ACTIVE_ST //0x1F
#define FT_EC_HillHolderMode               0XBF
#define FT_EC_VDCInformationSignal         FT_AEINF_ESP1   //0X3B
#define FT_EC_VDCFullyOperational          FT_AEINF_ESP2   //0X3C
#define FT_EC_EBSAmberWarningSignal        0XC0 
#define FT_EC_IMCUA_420_FAULT              0XC1
#define FT_EC_CRBS_St_Active               0XC2
#define FT_EC_CRBS_St_Available            0XC3
#define FT_EC_EHB_F_FailLevel              0XC4
#define FT_EC_EHP_FailureLevel             0XC5
#define FT_EC_EAS_ACCM_CmpsrSts_car0       0XC6     //0x18FFBD58
#define FT_EC_PTC_Fault                    0XC7
#define FT_EC_VCU_213_VCU_FAULT_LEVEL_car0 0XC8
#define FT_EC_BMS_230_BattFAULT_VCU_REQ_car0 0XC9
#define FT_EC_MCU_220_MOT_VCU_REQ_car0     0XCA
#define FT_EC_MCU_225_MOT_VCU_REQ_car0     0XCB
#define FT_EC_MCU2_226_MOT_VCU_REQ_car0    0XCC
#define FT_EC_BMS_230_BATTFAULT_Indicator_car0 0XCD
#define FT_EC_OBC_320_FaultLevel_car0      0XCE
#define FT_EC_OBC_321_OBC_STA_car0         0XCF
#define FT_EC_FCU_376_FCErrGrd             0XD0
#define FT_EC_BDM_F_RPASLINError           0XD1     //0x18FFCE21
#define FT_EC_BDM_F_RPASPowerError         0XD2     //0x18FFCE21
#define FT_EC_LEDleftfrontturnlightErrST   0XD3
#define FT_EC_LEDrightfrontturnlightErrST  0XD4
#define FT_EC_LEDleftrearturnlightErrST    0XD5
#define FT_EC_LEDrightrearturnlightErrST   0XD6
#define FT_EC_SecAlarm                     0XD7
#define FT_EC_EHPS_WarningLamp             0xD8  
#define FT_EC_HaltBrakeSwitch              0xD9  
#define FT_EC_BMS_230_HV_OFF_REQ_car0      0xDA     //FOTON_M4-L_Matrix_J1939_Tbox_V1.7_混动_202401011.xlsx
#define FT_EC_VBUS_VCU4_St_BrakeSta         0xDB    //FOTON_M4L_T-BOX_CAN_V3.4（电动车）_20241010.xlsx
#define FT_EC_EHB_N_BrakePedalPosition      0xDC    //FOTON_M4L_T-BOX_CAN_V3.4（电动车）_20241010.xlsx
#define FT_EC_EPB_BraSwitch                 0xDD    //FOTON_M4L_T-BOX_CAN_V3.4（电动车）_20241010.xlsx
#define FT_EC_ParkBtSwitch                  0xDE    //FOTON_M4L_T-BOX_CAN_V3.4（电动车）_20241010.xlsx
#define FT_EC_ABS_ESP_VehicleSpeedVSOSig    0xDF    //0x331 Motorola LSB 43 13 (0.05625,0)[0,260] <<V1?K1?EVC3制动相关信号20241021.xlsx>>
#define FT_EC_BUS_VCU11_St_BrakSwitchSts    0xE0    //0X127 Motorola LSB 12 2 (1,0)[0,3] <<V1?K1?EVC3制动相关信号20241021.xlsx>>
#define FT_EC_BrakePedalStatus              0xE1    //0X279 Motorola LSB 37 2 (1,0)[0,3] <<V1?K1?EVC3制动相关信号20241021.xlsx>>
#define FT_EC_ParkBrake                     0xE2    //0X431 Motorola LSB 0 1 (1,0)[0,1] <<V1?K1?EVC3制动相关信号20241021.xlsx>>
#define FT_EC_EPBSwitchState                0xE3    //0X320 Motorola LSB 4 2 (1,0)[0,3] <<V1?K1?EVC3制动相关信号20241021.xlsx>>
#define FT_EC_AEB_ACC_StatusDecelerationRequest 0xE4    //0X286 Motorola LSB 22 2 (1,0)[0,3] <<V1?K1?EVC3制动相关信号20241021.xlsx>>
#define FT_EC_BR1_N_VehicleSpeed            0xE5    //0X130 Motorola LSB 40 15 (0.01,0)[0|372.66] <<04_FOTON_P4_ALL_Matrix_CAN_V1.1_20241010_TBOX——已发送增加WCM&特定场景数据采集.xlsx>>
#define FT_EC_EMS5_St_Bpedal                0xE6    //0X125 Motorola LSB 24 1 (1,0)[0,1] <<04_FOTON_P4_ALL_Matrix_CAN_V1.1_20241010_TBOX——已发送增加WCM&特定场景数据采集.xlsx>>
#define FT_EC_EHB1_BrkPelPosAct             0xE7    //0X131 Motorola LSB 40 10 (1,0)[0,3] <<FOTON_P203EV_CAN_Matrix_TBOX_20241010——TBOX增加特定场景数据采集（新增部分）.xlsx>>
#define FT_EC_VBUS_VCU11_St_BrakSwitchSts   0xE8    //0X127 Motorola LSB 12 2 (1,0)[0,3] <<FOTON_P203EV_CAN_Matrix_TBOX_20241010——TBOX增加特定场景数据采集（新增部分）.xlsx>>
#define FT_EC_EPB1_St_PBrakeSwInfo          0xE9    //0X436 Motorola LSB 17 2 (1,0)[0,3] <<04_FOTON_P4_ALL_Matrix_CAN_V1.1_20241010_TBOX——已发送增加WCM&特定场景数据采集.xlsx>>
#define FT_EC_ICM1_N_Handbrake              0xEA    //0X470 Motorola LSB 58 1 (1,0)[0,1] <<04_FOTON_P4_ALL_Matrix_CAN_V1.1_20241010_TBOX——已发送增加WCM&特定场景数据采集.xlsx>>
#define FT_EC_FRS1_N_AEBTgtDeceleration     0xEB    //0X320 Motorola LSB 30 10 (0.05,-16)[-16|16] <<04_FOTON_P4_ALL_Matrix_CAN_V1.1_20241010_TBOX——已发送增加WCM&特定场景数据采集.xlsx>>
#define FT_EC_FRS3_N_ACCTgtAcceleration     0xEC    //0X320 Motorola LSB 16 8 (0.05,-7)[-7,5.75] <<04_FOTON_P4_ALL_Matrix_CAN_V1.1_20241010_TBOX——已发送增加WCM&特定场景数据采集.xlsx>>
#define FT_AEINF_MAX                        (FT_EC_FRS3_N_ACCTgtAcceleration + 1) //FT_DATA_PB_MAX_AVAIL_ENERGY

/* batt info */
#define FT_BATT_BMS_570_BattPackNo          0x00  /* 动力电池包号 (0x570) */
#define FT_BATT_BMS_570_BattPackVolt        0x01    /* 动力蓄电池包电压 */
#define FT_BATT_BMS_570_BattPackCur         0x02    /* 动力蓄电池包电流 */
#define FT_BATT_BMS_575_BattPackNo          0x03  /* 动力电池包号 (0x575) */
#define FT_BATT_12N1_1_cell_voltage         0x04  /* 12(N-1)+1号电池单体电压 */
#define FT_BATT_12N1_2_cell_voltage         0x05  /* 12(N-1)+2号电池单体电压 */
#define FT_BATT_12N1_3_cell_voltage         0x06  /* 12(N-1)+3号电池单体电压 */
#define FT_BATT_BMS_576_BattPackNo          0x07  /* 动力电池包号 (0x576) */
#define FT_BATT_12N1_4_cell_voltage         0x08  /* 12(N-1)+4号电池单体电压 */
#define FT_BATT_12N1_5_cell_voltage         0x09  /* 12(N-1)+5号电池单体电压 */
#define FT_BATT_12N1_6_cell_voltage         0x0A  /* 12(N-1)+6号电池单体电压 */
#define FT_BATT_BMS_577_BattPackNo          0x0B  /* 动力电池包号 (0x577) */
#define FT_BATT_12N1_7_cell_voltage         0x0C  /* 12(N-1)+7号电池单体电压 */
#define FT_BATT_12N1_8_cell_voltage         0x0D  /* 12(N-1)+8号电池单体电压 */
#define FT_BATT_12N1_9_cell_voltage         0x0E  /* 12(N-1)+9号电池单体电压 */
#define FT_BATT_BMS_578_BattPackNo          0x0F  /* 动力电池包号 (0x578) */
#define FT_BATT_12N1_10_cell_voltage        0x10  /* 12(N-1)+10号电池单体电压 */
#define FT_BATT_12N1_11_cell_voltage        0x11  /* 12(N-1)+11号电池单体电压 */
#define FT_BATT_12N1_12_cell_voltage        0x12  /* 12(N-1)+12号电池单体电压 */
#define FT_BATT_BMS_57C_BMSNo               0x13  /* 动力电池管理系统号 */
#define FT_BATT_BMS_57C_BMSNoBattPackSUM    0x14  /* 该动力电池管理系统对应的电池包个数 */
#define FT_BATT_BMS_57C_BattPackNo          0x15  /* 动力电池包号 (0x57C) */
#define FT_BATT_BMS_57C_MsgNo               0x16  /* 帧编号（K=1~4） */
#define FT_BATT_BMS_57C_PackNo_K1_1         0x17  /* 电池编码位1 */
#define FT_BATT_BMS_57C_PackNo_K1_2         0x18  /* 电池编码位2 */
#define FT_BATT_BMS_57C_PackNo_K1_3         0x19  /* 电池编码位3 */
#define FT_BATT_BMS_57C_PackNo_K1_4         0x1A  /* 电池编码位4 */
#define FT_BATT_BMS_57C_PackNo_K1_5         0x1B  /* 电池编码位5 */
#define FT_BATT_BMS_57C_PackNo_K1_6         0x1C  /* 电池编码位6 */
#define FT_BATT_BMS_57A_BattPackNo          0x1D  /* 动力电池包号 (0x57A) */
#define FT_BATT_BMS_531_BMS_SUM                     0x1E /*电池管理系统数量*/
#define FT_BATT_BMS_531_PACK_SUM                    0x1F /*动力电池箱体数量*/
#define FT_BATT_BMS_570_MiniParallelUnit_SUM        0x20 /*最小并联单元总数*/
#define FT_BATT_BMS_570_TempSamplingPoint_SUM       0x21 /*动力蓄电池包温度探针个数*/
#define FT_BATT_BMS_575_MsgNo               0x22  /* 帧编号（K=1~未知） */
#define FT_BATT_BMS_576_MsgNo               0x23  /* 帧编号（K=1~未知） */
#define FT_BATT_BMS_577_MsgNo               0x24  /* 帧编号（K=1~未知） */
#define FT_BATT_BMS_578_MsgNo               0x25  /* 帧编号（K=1~未知） */

#define FT_BATT_MAX                         (FT_BATT_BMS_578_MsgNo +1)

/* batt temp info */
#define FT_BATT_BMS_57A_MsgNo               0x00  /* 帧编号（K=1~未知） */
#define FT_BATT_57A_1_temppoint_temp        0x01
#define FT_BATT_57A_2_temppoint_temp        0x02
#define FT_BATT_57A_3_temppoint_temp        0x03
#define FT_BATT_57A_4_temppoint_temp        0x04
#define FT_BATT_57A_5_temppoint_temp        0x05
#define FT_BATT_57A_6_temppoint_temp        0x06

#define FT_MAX_BTTT_TEMP                    (FT_BATT_57A_6_temppoint_temp +1)


//远控变化上报信号
//#define FT_CTRL_CHAREPORT_BATTHEART_ACTIST 0x01   //预约加热功能启动状态
#define FT_CTRL_VBUS_CHARGING_KEEPWARM_SWITCH_STA 0x01  //充电保温功能开关状态 0x14250027
#define FT_CTRL_CHAREPORT_BATTHEART_ST     0x02   //动力电池加热状态 0x14250027
//#define FT_CTRL_CHAREPORT_CANACTIVE_STOPST 0x03   //请求CAN激活报文停止信号
#define FT_CTRL_VCU_DEFROST_STA            0x04   //除霜状态 0x18FFCF63 beg
#define FT_CTRL_VCU_OPERATE_STA            0x05   //冷机启动状态
#define FT_CTRL_VCU_STANDBY_STA            0x06   //备电状态
#define FT_CTRL_VCU_COLD_FAULT_STA         0x07   //冷机故障状态
#define FT_CTRL_VCU_MODE_STA               0x08   //模式状态 0x18FFCF63 end
#define FT_CTRL_PEPS_POWERMODE             0x09   //低压电源状态 VDCU_0x102500EF
#define FT_CTRL_VBUS_VCU21_ImmediatStartChargngFb   0x0a   //立即充电反馈状态 0x14250027 
//#define FT_CTRL_VBUS_CHARGE_KEEPWARM_STA   0x0b   //充电保温功能开关状态 tsp发起，vdcu反馈 0x14250027
#define FT_CTRL_IC_TIMEHEAT_SW             0x0c   //定时加热功能设置开关 IC发起
#define FT_CTRL_DoorSt_FL                  0x0d   //左前门状态
#define FT_CTRL_DoorSt_FR                  0x0e   //右前门状态
#define FT_CTRL_MechKey_St                 0x0f   //机械开闭锁信号状态
#define FT_CTRL_PostionLight_St            0x10   //小灯状态
#define FT_CTRL_VBUS_CHARGING_KEEPWARM_STA 0x11   //动力电池充电保温状态 0x14250027
#define FT_CTRL_VBUS_DCChgByApSwtFb         0x12   //预约直流充电功能开关状态反馈_W 0x14250027
#define FT_CTRL_VBUS_DCChgByApStartFb       0x13   //预约直流充电功能开启状态反馈_W 0x14250027
#define FT_CTRL_VBUS_StopDCChargingSwtFb    0x14   //直流充电停止开关反馈_W 0x14250027
#define FT_CTRL_VBUS_ExtLightInspectionCtrl 0x15   //外部灯光巡检控制状态_W 0x14250027
#define FT_CTRL_VBUS_SearchVehLiCtrlSts     0x16   //灯光寻车控制状态_W 0x14250027
#define FT_CTRL_VDCU_OpenStatusofDoor_Drvr   0x17   //司机门状态 0x18FDA564  2-2 
#define FT_CTRL_VDCU_OpenStatusofDoor_Pass   0x18   //副司机门状态 0x18FDA564  8-2 
#define FT_CTRL_VDCU_LockStatusofDoor_Drvr   0x19   //主驾门锁开闭状态 0x18FDA564  0-2 
#define FT_CTRL_VDCU_LockStatusofDoor_Pass   0x1a   //副驾门锁开闭状态 0x18FDA564  6-2 
#define FT_CTRL_VDCU_MIRROR_SWTICH_STS       0x1b   /* VDCU mirror switch state 0x14250027 BYTE55-440-2 */
#define FT_CTRL_VDCU_ACTempLevelDisp         0x20   //用户设定温度显示  0x14250019
#define FT_CTRL_VDCU_ACOnOffDisp             0x21   //OFF档位显示_W  0x14250019
#define FT_CTRL_VDCU_ACFrontDefrostDisp      0x22   //前除霜档位显示_W  0x14250019
#define FT_CTRL_VDCU_ACBlowerLevelDisp       0x23   //风量档位显示  0x14250019
#define FT_CTRL_VDCU_ACCycleMotorDisp        0x24   //内外循环档位显示  0x14250019
#define FT_CTRL_VDCU_ACMaxDisp               0x25   //ACMax档位显示急速制冷_W  0x14250019
#define FT_CTRL_VDCU_AC_HeatingMaxSts        0x26   //前排急速制热状态急速制热_W  0x14250019
#define FT_CTRL_VDCU_DrSeatHeatSts           0x27   //主驾座椅加热状态_W  0x18FFA836
#define FT_CTRL_VDCU_St_ChargerLine          0x28   //充电线连接状态_W  0x142500EF
#define FT_CTRL_VDCU_St_ChargerIndicator     0x29   //充电指示_W  0x142500EF
#define FT_CTRL_VDCU_RearviewHeatSts         0x2a   //后视镜加热状态_W  0x18FF6564
#define FT_CTRL_VDCU_SWH_St_Heat             0x2b   //方向盘加热PWM输出状态_W  0x18FF6564
#define FT_CTRL_VDCU_SPosnLigjtReq           0x2c   //位置灯控制请求_W  0x8250027
#define FT_CTRL_VDCU_SearchingCarElectricHorReq 0x2d   //寻车电喇叭请求_W  0x18FF6664
#define FT_CTRL_VBUS_VCU21_StopACDcDischargingSwtFb 0x2e //交直流放电停止开关反馈 0x14250027
#define FT_CTRL_EHB_St_FluidLevel            0x2f     //制动液位信号状态 0x18FFFEDE  
#define FT_CTRL_AdvancedemergencybrakingsystemstateAEBS1 0x30 //0xCF02FA0 AdvancedemergencybrakingsystemstateAEBS1碰撞等级
#define FT_CTRL_WTM_WarnningStatus           0x31    //0x18FFC30B  车轮松动报警状态
#define FT_CTRL_LCM_L_St_LeftTurnLight       0x32    //左侧转向灯工作状态 0-2 0x18FF5D64 
#define FT_CTRL_LCM_L_F_LeftTurnLight        0x33    //左侧转向灯故障模式 2-2 0x18FF5D64 
#define FT_CTRL_LCM_R_St_RightTurnLight      0x34    //右侧转向灯工作状态 4-2 0x18FF5D64 
#define FT_CTRL_LCM_R_F_LeftTurnLight        0x35    //右侧转向灯故障模式 6-2 0x18FF5D64    
#define FT_CTRL_LCM_L_St_RunningLight        0x36    //左侧昼行灯工作状态 16-2 0x18FF5D64 
#define FT_CTRL_LCM_L_F_RunningLight         0x37    //左侧昼行灯故障模式 18-2 0x18FF5D64 
#define FT_CTRL_LCM_R_St_RunningLight        0x38    //右侧昼行灯工作状态 20-2 0x18FF5D64 
#define FT_CTRL_LCM_R_F_RunningLight         0x39    //右侧昼行灯故障模式 22-2 0x18FF5D64 
#define FT_CTRL_LCM_L_St_TractorMarkerLight  0x3a    //左前位置灯工作状态 24-2 0x18FF5D64 
#define FT_CTRL_LCM_L_F_TractorMarkerLigh    0x3b    //左前位置灯故障模式 26-2 0x18FF5D64 
#define FT_CTRL_LCM_R_St_TractorMarkerLight  0x3c    //右前位置灯工作状态 28-2 0x18FF5D64 
#define FT_CTRL_LCM_R_F_TractorMarkerLight   0x3d    //右前位置灯故障模式 30-2 0x18FF5D64 
#define FT_CTRL_RearPositionLightSts_L       0x3e    //左后位置灯驱动状态 32-2 0x18FF5D64 
#define FT_CTRL_RearPositionLighFltMode_L    0x3f    //左后位置灯故障模式 34-2 0x18FF5D64 
#define FT_CTRL_RearPositionLightSts_R       0x40    //右后位置灯驱动状态 36-2 0x18FF5D64   
#define FT_CTRL_RearPositionLighFltMode_R    0x41    //右后位置灯故障模式 38-2 0x18FF5D64 
#define FT_CTRL_MainReverseLampSts           0x42    //主车倒车灯状态     40-2 0x18FF5D64 
#define FT_CTRL_MainReverseLampFltMode       0x43    //主车倒车灯故障模式 42-2 0x18FF5D64 
#define FT_CTRL_MainBrkLightSts              0x44    //主车制动灯状态     44-2 0x18FF5D64 
#define FT_CTRL_MainBrkLightFltMode          0x45    //主车制动灯故障模式 46-2 0x18FF5D64 
#define FT_CTRL_RearFogLightSts              0x46    //后雾灯驱动状态     48-2 0x18FF5D64 
#define FT_CTRL_RearFogLightFltMode          0x47    //后雾灯故障模式     50-2 0x18FF5D64 
#define FT_CTRL_LeftLowBeamSts               0x48    //左近光灯状态       52-2 0x18FF5D64 
#define FT_CTRL_LeftLowBeamFlt               0x49    //左近光灯故障模式   54-2 0x18FF5D64 
#define FT_CTRL_RightLowBeamSts              0x4a    //右近光灯状态       56-2 0x18FF5D64 
#define FT_CTRL_RightLowBeamFlt              0x4b    //右近光灯故障模式   58-2 0x18FF5D64 
#define FT_CTRL_HighBeamSts                  0x4c    //远光灯状态         60-2 0x18FF5D64 
#define FT_CTRL_HighBeamFlt                  0x4d    //远光灯故障模式     62-2 0x18FF5D64 
#define FT_CTRL_WiperMotorFlt                0x4e    //雨刮电机故障 0x18FF6664  18-1
#define FT_CTRL_WasherMotorFlt               0x4f    //喷淋电机故障 0x18FF6664  19-1
#define FT_CTRL_ParkingBrakeSwitch           0x50    //0x14250027  手刹开关状态 34-2
#define FT_CTRL_VBUS_VCU3_St_DRIVE_MODE      0x51    //0x142500EF  驾驶模式 184-4
#define FT_CTRL_DriverBeltlockStatus         0x52    //0x18FD1717  驾驶员安全带状态 0-2
#define FT_CTRL_FrontOperatorWiperSwt        0x53    //0x18FDCD21  雨刷状态 4-4
#define FT_CTRL_VBUS_VCU4_St_DISCHARGE_STA   0x54    //车辆放电状态 0x102500EF  78-2
//#define FT_CTRL_VBUS_VCU20_StopACDCChargingSwtFb    0x2f //交直流充电停止开关反馈 0x14250027 同0x14
#define FT_CTRL_BATY_THERMAL_WARN_STM       0x55        //动力电池热失控预警
#define FT_CTRL_SLIPPERY_ROAD_WARN_STM      0x56        //车辆溜坡报警
#define FT_CTRL_BATTERY_CHG_WRN             0x57       //q铅酸电池电量低报警
#define FT_CTRL_BD1_ST_DDLOCK               0x58       //司机门锁状态
#define FT_CTRL_BD1_ST_RLDAJARORBDAJAR      0x59       //后背门状态
#define FT_CTRL_BD1_ST_RRDAJARORSSDAJAR     0x5A       //侧滑门状态
#define FT_CTRL_BCM1_ST_HOODAJAR            0x5B       //引擎盖状态
#define FT_CTRL_LA1_ST_POSLAMP              0x5C       //位置灯状态
#define FT_CTRL_CLM2_ST_ACSYSTEM            0x5D       //控制器开关状态

#define FT_CTRL_CLM2_ST_FRONTDEFROST        0x5E       //前除霜
#define FT_CTRL_CLM2_ST_AUTO                0x5F       //自动模式
#define FT_CTRL_CLM2_ST_SETTEMPAUTOMATICAC_L 0x60       //温度设置_左侧

#define FT_CTRL_BW1_SM_ST_STATE             0x61       //遮阳帘运动状态
#define FT_CTRL_TPMS1_W_LEAKAGEFL           0x62       //前左胎压泄露
#define FT_CTRL_TPMS1_W_LEAKAGEFR           0x63       //前右胎压泄露
#define FT_CTRL_TPMS1_W_LEAKAGERL           0x64       //后左胎压泄露
#define FT_CTRL_TPMS1_W_LEAKAGERR           0x65       //后右胎压泄露
#define FT_CTRL_DSM1_ST_DRIVERHEATORVENT    0x66       //驾驶员侧座椅加热或通风执行状态
#define FT_CTRL_DSM1_F_DRIVERHEATORVENT     0x67       //驾驶员侧座椅加热或通风执行故障状态
#define FT_CTRL_DSM1_ST_PASSENGERHEATORVENT 0x68       //副驾侧座椅加热或通风执行状态
#define FT_CTRL_DSM1_F_PASSENGERHEATORVENT  0x69       //副驾侧座椅加热或通风执行故障状态
#define FT_CTRL_LA1_ST_HAZARDWARNING        0x6A       //寻车灯光设置

#define FT_CTRL_MAX         (FT_CTRL_LA1_ST_HAZARDWARNING + 1)

//远控周期+远控结果+远控事件
#define FT_CTRL_PEPS_HAND_RESP_RESULT         0x01   //握手状态反馈 VDCU_0x18254A27	Intel Standard	10	82-2
#define FT_CTRL_VCU_WinPsn_Drvr               0x02  //司机门窗位置 0x18FF6964  BYTE2-16-8
#define FT_CTRL_VCU_WinPsn_Pass               0x03  //副司机门窗位置 0x18FF6964 BYTE3-24-8
#define FT_CTRL_VDCU_RandomData               0x04  //VDCU认证随机数 0x4254A27 32|24
// #define FT_CTRL_VCU_DOOR_STA               0x03   //门碰开关-本地事件
// #define FT_CTRL_VCU_PARKINGBRAKE_SWITCH    0x04   //手刹开关-本地事件
// #define FT_CTRL_VCU_VBUS_ST_GEARS          0x05   //档位状态-本地事件
// #define FT_CTRL_VCU_ACCELPEDAL_POS         0x06   //油门开度-本地事件
// #define FT_CTRL_VCU_SEC_ALARM              0x07   //设防报警状态-本地事件
#define FT_CTRL_VCU_TEMP_VAL                   0x08   //设定温度值 0x18FFCF63
#define FT_CTRL_VCU_TEMP_INVAL                 0x09   //库内温度(THF)值 0x18FFCF63
#define FT_CTRL_VCU_DCChgByApReplicationSetFb  0x0a//  预约直流充电功能循环设置状态反馈 0x14250027
#define FT_CTRL_VCU_DCChgByApHourStartFb       0x0b//  预约直流充电设置开始时间-时
#define FT_CTRL_VCU_DCChgByApMinuteStartFb     0x0c//  预约直流充电设置开始时间-分
#define FT_CTRL_VCU_LDCChgByApHourEndFb        0x0d//  预约直流充电设置结束时间-时
#define FT_CTRL_VCU_DCChgByApMinuteEndFb       0x0e//  预约直流充电设置结束时间-分 0x14250027
#define FT_CTRL_VDCU_Local_event               0x0f   //VDCU本地事件 VDCU_0x102500EF
#define FT_CTRL_VBUS_VCU20_V2GSwtFb            0x10 // 直流V2G开关状态反馈 0x14250027  0x0：直流对外放电功能关闭 0x1：开启
#define FT_CTRL_VBUS_VCU20_V2GByApntmntMinuteStart   0x11 //预计用车时间（分）-设置反馈 0x14250027
#define FT_CTRL_VBUS_VCU20_V2GByApntmntHourStart     0x12 //预计用车时间（时）-设置反馈 0x14250027
#define FT_CTRL_VBUS_VCU20_V2GDischargeCut_offSOC    0x13//对外放电截止SOC设置反馈 0x14250027
#define FT_CTRL_VBUS_VCU20_V2GExpectedSOCForVehicleUse 0x14 //用车时期望SOC设置反馈 0x14250027
#define FT_CTRL_VBUS_VCU22_N_DischgPower 0x15//对外放电功率 0x102500EF
#define FT_CTRL_VBUS_VCU21_V2GAppointmentSwtFb  0x16//V2G预计用车设置开关反馈 0x14250027
#define FT_CTRL_BW1_WLM_LR_ST_POSITION      0X17//左后门窗位置
#define FT_CTRL_BW1_WLM_RR_ST_POSITION      0X18//右后门窗位置
#define FT_CTRL_BD1_RM_ST_POSITION          0X19//天窗位置
#define FT_CTRL_CYCLE_MAX         (FT_CTRL_BD1_RM_ST_POSITION + 1)

/* battery information index */
#define FT_BINF_BATTSIGUNBALANCE     0x3fe
#define FT_BINF_CURRENT     0x3ff
#define FT_TOTAL_CELLS      0x000   //GF000
#define FT_TOTAL_TEMPS      0x001   //GF001
#define FT_TOTAL_BATTSYS       0x002   //GF002
#define FT_TOTAL_BATTPACK      0x003   //GF003

/* FOTON data type */
#define FT_DATA_VEHIINFO    0x01  //G1
#define FT_DATA_MOTORINFO   0x02
#define FT_DATA_ENGINEINFO  0x04
#define FT_DATA_LOCATION    0x05
#define FT_DATA_EXTREMA     0x06  //GBT+32960.3-2025删除
// #define FT_DATA_WARNNING    0x07	//G7
// #define FT_DATA_BATTVOLT    0x08
// #define FT_DATA_BATTTEMP    0x09
#define FT_DATA_WARNNING    0x07	//G7
#define FT_DATA_BATTVOLT    0x08
#define FT_DATA_BATTTEMP    0x09
#define FT_DATA_FUELCELL    0x0A
#define FT_DATA_VIRTUAL     0x0B
#define FT_BIGDATA_DATA_WARNNING     0x0C		

#define FT_DATA_AEBS_DWARN  0x0D
#define FT_DATA_CUSTOM_WARN 0x0E
#define FT_DATA_ADAPTATION  0x0F

#define FT_DATA_GNSS_SIGN_STR   0xED

#define FT_CAN_WHITELIST_NUM 370

//拓展数据
#define FT_DATA_MCU_ENABLE_COMMAND_210         0x00    // MCU使能命令210
#define FT_DATA_Active_DISCHARGE_COMMAND_210   0x01    // 主动放电指令210
#define FT_DATA_TMSOLL_COMMAND_210             0x02    // 驱动电机目标转矩指令210
#define FT_DATA_MCU_ENABLE_COMMAND_211         0x03    // MCU使能命令211
#define FT_DATA_Active_DISCHARGE_COMMAND_211   0x04    // 主动放电指令211
#define FT_DATA_TMSOLL_COMMAND_211             0x05    // 驱动电机目标转矩指令211
#define FT_DATA_MOTOR_WORKMODE_COMMAND         0x06    // 驱动电机工作模式命令
#define FT_DATA_CRUISE_FLAG                    0x07    // 巡航标志位
#define FT_DATA_HILLSTART_ASSIST_ENABLE        0x08    // 坡起辅助功能使能指令
#define FT_DATA_DRIVE_MODE                     0x09    // 驾驶模式
#define FT_DATA_VCU_VEHWEIGHT                  0x0A    // VCU检测车重
#define FT_DATA_VCU_FAULT_LEVEL                0x0B    // VCU故障处理等级
#define FT_DATA_BATTERY_VOLTAGE2               0x0C    // 蓄电池电压2
#define FT_DATA_VCU_TERMINAL_FAULT_LEVEL       0x0D    // VCU上报终端故障等级
#define FT_DATA_MOTOR_INLET_TEMP               0x0E    // 电机进水口温度
#define FT_DATA_BATTHEAT_ACTIST                0x0F    // 预约加热功能当前状态
#define FT_DATA_VEHICLE_STATE                  0x10    // 整车State状态（状态机编码）
#define FT_DATA_MCU_LOWV_WAKEUP_CMD            0x11    // MCU低压唤醒指令
#define FT_DATA_BMS_LOWV_WAKEUP_CMD            0x12    // BMS低压唤醒指令
#define FT_DATA_OBC_LOWV_WAKEUP_CMD            0x13    // OBC低压唤醒指令
#define FT_DATA_REMOTE_WAKEUP_SIG              0x14    // 远程唤醒信号
#define FT_DATA_DCDC_LOWV_WAKEUP_CMD           0x15    // DCDC低压唤醒指令
#define FT_DATA_ON_WAKEUP_STATE                0x16    // ON挡唤醒信号状态
#define FT_DATA_FASTCHARGE_WAKEUP_STATE        0x17    // 快充唤醒信号状态
#define FT_DATA_AIRBAG_CRASH_FLAG              0x18    // 气囊碰撞标志位
#define FT_DATA_CANACTIVE_STOPST               0x19    // 请求CAN激活报文停止信号
#define FT_DATA_SLOWCHARGE_WAKEUP_STATE        0x1A    // 慢充唤醒信号状态
#define FT_DATA_VEHICLE_MODE                   0x1B    // 整车模式
#define FT_DATA_TRANSMISSION_MODE1             0x1C    // Transmission Mode 1
#define FT_DATA_TRANSMISSION_MODE2             0x1D    // Transmission Mode 2
#define FT_DATA_OBC_WORK_COMMAND               0x1E    // 车载充电机工作指令
#define FT_DATA_FUELCELL_START_SIG             0x1F    // 燃料电池启动信号
#define FT_DATA_PTC_POWER                      0x20    // PTC 功率值
#define FT_DATA_FAN_DCAC_ENABLE_CMD            0x21    // 风扇DCAC使能命令
#define FT_DATA_DCDC_ENABLE_CMD                0x22    // DC/DC使能指令
#define FT_DATA_VACUUMPUMP_ENABLE              0x23    // 真空泵使能
#define FT_DATA_BRAKE_DCAC_ENABLE_CMD          0x24    // 制动DCAC使能命令
#define FT_DATA_STEER_DCAC_ENABLE_CMD          0x25    // 转向DCAC使能命令
#define FT_DATA_RADIATOR_OUTLET_TEMP           0x26    // 散热器出口温度
#define FT_DATA_MOTOR_OUTLET_TEMP              0x27    // 电机出水温度
#define FT_DATA_MOTOR_INLET_TEMP2              0x28    // 电机进水温度
#define FT_DATA_BATTERY_INLET_TEMP             0x29    // 动力电池入水口温度值
#define FT_DATA_COOL_REQ_INPUT                 0x2A    // 制冷请求输入
#define FT_DATA_HEAT_REQ_INPUT                 0x2B    // 制热请求输入
#define FT_DATA_MOTOR_WORKMODE_220             0x2C    // 驱动电机当前工作模式220
#define FT_DATA_MCU_TERMINAL_FAULT_LEVEL_220   0x2D    // MCU上报终端故障等级220
#define FT_DATA_MOTOR_SYS_FAULT_LEVEL_220      0x2E    // 驱动电机系统故障等级220
#define FT_DATA_MCU_ENABLE_STATE_220           0x2F    // MCU使能状态（对VCU使能MCU的反馈）220
#define FT_DATA_MCU_ACTIVE_DISCHARGE_STATE_220 0x30    // MCU主动放电状态反馈220
#define FT_DATA_MCU_TERMINAL_FAULT_LEVEL_225   0x31    // MCU上报终端故障等级225
#define FT_DATA_MOTOR_SYS_FAULT_LEVEL_225      0x32    // 驱动电机系统故障等级225
#define FT_DATA_MOTOR2_STATE                   0x33    // 驱动电机2当前状态
#define FT_DATA_MCU2_TERMINAL_FAULT_LEVEL      0x34    // MCU2上报终端故障等级
#define FT_DATA_MOTOR2_SYS_FAULT_LEVEL         0x35    // 驱动电机2系统故障等级
#define FT_DATA_MOTOR_PHASE_CURRENT            0x36    // 驱动电机相电流（有效值）
#define FT_DATA_MOTOR2_OUTPUT_POWER            0x37    // 驱动电机2输出功率
#define FT_DATA_ID_AXIS_CURRENT                0x38    // id轴电流
#define FT_DATA_IQ_AXIS_CURRENT                0x39    // iq轴电流
#define FT_DATA_MOTOR_COUNT                    0x3A    // 驱动电机总数
#define FT_DATA_BAT_NEG_RELAY_STATE            0x3B    // 动力电池负端继电器当前状态
#define FT_DATA_BAT_FAULT_LAMP_STATE           0x3C    // 动力电池故障灯状态
#define FT_DATA_BMS_FAULT_LEVEL                0x3D    // BMS故障等级
#define FT_DATA_BMS_TERMINAL_FAULT_LEVEL       0x3E    // BMS上报终端故障等级
#define FT_DATA_BAT_HEAT_RELAY_STATE           0x3F    // 动力电池加热继电器当前状态
#define FT_DATA_HV_POWERDOWN_REQ               0x40    // 高压下电请求（快/慢充专用）
#define FT_DATA_CELL_MAX_TEMP                  0x41    // 单体电芯最高温度
#define FT_DATA_CELL_MIN_TEMP                  0x42    // 单体电芯最低温度
#define FT_DATA_CELL_MIN_TEMP_PROBE_ID         0x43    // 电池单体最低温度探针编号
#define FT_DATA_CELL_MAX_TEMP_PROBE_ID         0x44    // 电池单体最高温度探针编号
#define FT_DATA_MAX_DISCHARGE_POWER            0x45    // 当前状态允许最大放电功率（实时）
#define FT_DATA_MAX_REGEN_POWER_CONT           0x46    // 当前状态允许最大回馈功率（持续）
#define FT_DATA_MAX_REGEN_POWER_INST           0x47    // 当前状态允许最大回馈功率（瞬时）
#define FT_DATA_LIQUID_HEAT_MODE_REQ           0x48    // 液热系统工作模式请求
#define FT_DATA_BAT_CHARGE_HEAT_REQ            0x49    // 动力电池充电加热需求（原dbc已有，此信号未使用）
#define FT_DATA_BAT_MAX_CHARGE_CURRENT         0x4A    // 动力电池允许最大充电电流
#define FT_DATA_PROJECT_CODE                   0x4B    // 项目代号
#define FT_DATA_SW_DEV_SEQ                     0x4C    // 软件开发顺序号
#define FT_DATA_SW_VERSION                     0x4D    // 软件版本号
#define FT_DATA_CHARGER_DC_CURRENT             0x4E    // 充电机直流端电流
#define FT_DATA_CHARGER_DC_VOLTAGE             0x4F    // 充电机直流端电压
#define FT_DATA_OBC_FAULT_LEVEL                0x50    // OBC故障等级
#define FT_DATA_OBC_STATE                      0x51    // 车载充电机当前状态
#define FT_DATA_HW_VERSION                     0x52    // 硬件版本
#define FT_DATA_PROD_YEAR_MONTH                0x53    // 程序生成年月
#define FT_DATA_PROD_DAY                       0x54    // 程序生成日
#define FT_DATA_HVDCDC_OUTPUT_VOLTAGE          0x55    // 高压DCDC输出端电压
#define FT_DATA_HVDCDC_OUTPUT_CURRENT          0x56    // 高压DCDC输出到整车端电流
#define FT_DATA_LOADABLE_POWER                 0x57    // 可加载功率
#define FT_DATA_FUELCELL_INLET_TEMP            0x58    // 燃料电池入堆水温
#define FT_DATA_FUELCELL_OUTLET_TEMP           0x59    // 燃料电池出堆水温
#define FT_DATA_FUELCELL_AIRFLOW_TEMP          0x5A    // 燃料电池空气流量计检测温度
#define FT_DATA_FC_FAN1_DUTY_390               0x5B    // 燃料电池冷却风扇1目标占空比390
#define FT_DATA_FC_FAN2_DUTY_390               0x5C    // 燃料电池冷却风扇2目标占空比390
#define FT_DATA_FC_FAN3_DUTY_390               0x5D    // 燃料电池冷却风扇3目标占空比390
#define FT_DATA_FC_FAN1_DUTY_38B               0x5E    // 燃料电池冷却风扇1目标占空比38B
#define FT_DATA_FC_FAN2_DUTY_38B               0x5F    // 燃料电池冷却风扇2目标占空比38B
#define FT_DATA_FC_FAN3_DUTY_38B               0x60    // 燃料电池冷却风扇3目标占空比38B
#define FT_DATA_HYDROGEN_REMAIN                0x61    // 氢气剩余量
#define FT_DATA_BAT_CODE_17                    0x62    // 电池编码左数第17位
#define FT_DATA_BAT_CODE_18                    0x63    // 电池编码左数第18位
#define FT_DATA_BAT_CODE_19                    0x64    // 电池编码左数第19位
#define FT_DATA_BAT_CODE_20                    0x65    // 电池编码左数第20位
#define FT_DATA_BAT_CODE_21                    0x66    // 电池编码左数第21位
#define FT_DATA_BAT_CODE_22                    0x67    // 电池编码左数第22位
#define FT_DATA_BAT_CODE_23                    0x68    // 电池编码左数第23位
#define FT_DATA_BAT_CODE_24                    0x69    // 电池编码左数第24位
#define FT_DATA_CURRENT_GEAR                   0x6A    // 当前档位
#define FT_DATA_GEAR_STATE                     0x6B    // 档位状态
#define FT_DATA_TCU_FAULT_LEVEL                0x6C    // 变速箱故障等级
#define FT_DATA_SHIFT_REQUEST                  0x6D    // 换挡请求
#define FT_DATA_SELF_LEARN_STATE               0x6E    // 自学习状态
#define FT_DATA_OUTPUT_SHAFT_SPEED             0x6F    // 输出轴转速
#define FT_DATA_HILL_SENSOR_FAULT              0x70    // 坡道传感器故障
#define FT_DATA_TCU_MODE                       0x71    // TCU控制模式
#define FT_DATA_SLOPE_SIGNAL_INFO              0x72    // 坡度信号信息
#define FT_DATA_TCU_VEHWEIGHT                  0x73    // TCU检测车重
#define FT_DATA_PTO_STATE                      0x74    // 取力器状态
#define FT_DATA_READY_SIGNAL                   0x75    // ready信号
#define FT_DATA_FUELCELL_TARGET_POWER          0x76    // 燃料电池目标功率
#define FT_DATA_FUELCELL_WORKST_CODE           0x77    // 燃料电池工作状态码
#define FT_DATA_FUELCELL_FAULT_LEVEL           0x78    // 燃料电池故障等级
#define FT_DATA_BAT_HEALTH_STATE               0x79    // 动力电池健康状态（SOH）
#define FT_DATA_ENERGY_REGEN_RANK_2            0x7A    // 制动能量回收挡位
#define FT_DATA_DCDC_OUTPUT_CURRENT            0x7B    // DCDC输出端电流
#define FT_DATA_DCDC_OUTPUT_VOLTAGE            0x7C    // DCDC输出端电压
#define FT_DATA_AC_COMPRESSOR_CURRENT          0x7D    // 空调压缩机工作电流
#define FT_DATA_BRAKE_PEDAL_POS                0x7E    // 制动踏板
#define FT_DATA_VEHICLE_SPEED                  0x7F    // 车速信号
#define FT_DATA_MOTOR_SPEED_225                0x80    // 驱动电机当前转速225
#define FT_DATA_CELL_AVERAGE_TEMP              0x81    // 单体电芯平均温度
#define FT_DATA_BAT_CHARGE_REQ                 0x82    // 动力电池充电需求
#define FT_DATA_GPS_REMOTE_PRE_LOCK_EQUIP      0x83    // GPS远程预锁机
#define FT_DATA_VEHICLE_TYPE                   0x84    // 车辆名称
#define FT_DATA_EX_SOE2                        0x85    //动力电池可用能量SOE2 
#define FT_DATA_EX_CHRAGE_GUN_CONECTST         0x86    //充放电枪连接状态 
#define FT_DATA_EX_POWER_BAT_HEAT_DUR_DRI      0x87    //动力电池行车加热状态
#define FT_DATA_EX_FASt_CHG_CABLE_CONST        0x88    //快充充电线连接状态
#define FT_DATA_GPS_REMOTE_PRE_LOCK_EQUIP1     0x89    // GPS远程预锁机CAN1
#define FT_DATA_VEHICLE_TYPE1                  0x8A    // 车辆名称CAN1
#define FT_DATA_Pure_electric_remaining_driving_range      0x8B // 纯电剩余可行驶里程
#define FT_DATA_Fast_Charge_BMS_Charger_Handshake_Status   0x8C  //快充BMS与快充桩握手状态
#define FT_DATA_Timed_heating_mode             0x8D         //定时加热状态
#define FT_DATA_Liquid_Cooling_Heating_System_Mode_Request 0x8E //液冷/液热系统工作模式请求
#define FT_DATA_Max_Allow_Power_Batt_Charge_Terminal_Vol   0x8F //动力电池允许最高充电端电压                                                    
#define FT_DATA_Fast_Charge_BMS_Station_Param_Config_Stat  0x90 //快充BMS与快充桩参数配置状态
#define FT_DATA_Scheduled_heating_request      0x91 //定时加热请求                          
#define FT_DATA_Drive_Motor_Current_Stat_2225  0x92 //驱动电机当前状态2225
#define FT_DATA_Drive_Motor_Current_working_mode_225      0x93 //驱动电机当前工作模式225    
#define FT_DATA_MCU_control_response_mode_225  0x94           //MCU控制响应模式225       
#define FT_DATA_Drive_Motor_Current_Torque_225 0x95          //驱动电机当前转矩225                                      
#define FT_DATA_MCU_enable_status              0x96        //MCU使能状态（对VCU使能MCU的反馈225                       
#define FT_DATA_Phase_V_current_of_the_motor   0x97        //电机V相电流  
#define FT_DATA_Phase_W_current_of_the_motor   0x98        //电机W相电流
#define FT_DATA_Oil_pump_software_version      0x99        //油泵软件版本                              
#define FT_DATA_Oil_pump_motor_speed           0x9A        //油泵电机转速
#define FT_DATA_Electric_oil_pump_fault_code   0x9B        //电动油泵故障码
#define FT_DATA_DC_Busbar_Actual_Current_Value 0x9C        //直流母线电流实际测量值
#define FT_DATA_Drive_motor_controller_IGBT_temperature    0x9D     //驱动电机控制器IGBT温度
#define FT_DATA_Drive_motor_temperature        0x9E        //驱动电机温度
#define FT_DATA_Initial_rotation_angle         0x9F        //旋变初始角度
#define FT_DATA_Max_driv_torque_of_the_motor   0xA0    //驱动电机最大驱动转矩                           
#define FT_DATA_Max_break_torque_of_the_motor  0xA1    //驱动电机最大制动转矩                                  
#define FT_DATA_DC_bus_voltage                 0xA2    //直流母线电压
#define FT_DATA_DC_bus_current                 0xA3    //直流母线电流
#define FT_DATA_Huichuan_Fault_Code            0xA4    //汇川故障码                               
#define FT_DATA_Strategy_gear_signal           0xA5    //策略档位信号
#define FT_DATA_DC_DC_input_terminal_voltage   0xA6    //DC/DC输入端电压
#define FT_DATA_Project_Number                 0xA7    //项目号
#define FT_DATA_supplier_code                  0xA8    //供应商代码
#define FT_DATA_software_code_year             0xA9    //软件代码-年      
#define FT_DATA_software_code_month            0xAA    //软件代码-月
#define FT_DATA_software_code_day              0xAB    //软件代码-日
#define FT_EXTERN_MAX                          ( FT_DATA_software_code_day + 1 )


#define FT_DATA_CHAREPORT   0x01 //远控变化上报信号
#define FT_DATA_CYCLEEPORT   0x02 //周期上报
#define FT_DATA_EXTERN      0x03 //拓展数据


#define FT_CANDATA_REPORT_MSGID  0x8103  //CAN数据采集上报 --上行
#define  CTRL_CHANGE_BITMAP_INFO_COUNT 17
#define  CTRL_CYCLE_BITMAP_INFO_COUNT  3


#define FT_INFO_TYPE_WARNNING    0x06	//G7
#define FT_INFO_TYPE_BATTVOLT    0x07
#define FT_INFO_TYPE_BATTTEMP    0x08

typedef enum
{
    FT_ERR_CONFUSED = -3,
    FT_ERR_OVERFLOW = -2,
    FT_ERR_TIMEOUT  = -1,
    FT_INITIAL       = 0,
    FT_VALID         = 1,
    FT_CHANGED       = 2,
} FT_ADAPT_TYPE;

enum
{
    FT_ADAPT_CELLS = 0, //最小并联单元总数
    FT_ADAPT_TEMPS, //温度探针个数
    // FT_ADAPT_BATTSYS, //电池管理系统数量
    // FT_ADAPT_BATTPACK, //动力蓄电池包个数
    FT_ADAPT_MAX,
};

typedef struct
{
    uint8_t    batt_packno; //动力电池包号
    int        voltage;     //动力蓄电池包电压
    int        current;     //动力蓄电池包电流
    uint32_t   cell_cnt;    //最小并联单元总数
    uint32_t   temp_cnt;    //动力蓄电池包温度探针个数
    uint16_t   cell_volt[1200];//最小并联单元电压 初值0xEA61
    uint8_t    point_temp[251];//各温度探针检测到的温度值 初值0xFB
} batt_pack_t;//电池包信息

/* battery information structure */
typedef struct
{
    // int cell[FT_MAX_PACK_CELL];
    int temp_25[FT_MAX_PACK_TEMP];
    int info[FT_BATT_MAX];
    uint8_t    batt_packnum;//动力蓄电池包个数
    batt_pack_t  batt_pack[5];//动力蓄电池包信息

    //16版本信息
    int voltage;
    int current;
    int cell[FT_MAX_PACK_CELL];
    int temp[FT_MAX_PACK_TEMP_2016];
    uint32_t   cell_cnt;
    uint32_t   temp_cnt;
} ft_batt_t;

/* motor information structure */
typedef struct
{
    int info[FT_MAX_MOTOR_INFO];
    uint8_t state_tbl[256];
} ft_motor_t;


typedef struct
{
    int info[FT_MAX_VEHI_INFO];		
    uint8_t state_tbl[256];  
    uint8_t mode_tbl[256];
    char    shift_tbl[256];
    uint8_t charge_tbl[256];
    uint8_t dcdc_tbl[256];
    uint8_t vehi_type;
} ft_vehi_t;

/* fuel cell information structure */
typedef struct
{
    int info[FT_MAX_FUEL_INFO];
    int temp[FT_MAX_FUEL_TEMP];
    int temp_cnt;
    uint8_t hvdcdc[8];
} ft_fuelcell_t;

/* engine information structure */
typedef struct
{
    int info[FT_MAX_ENGIN_INFO];
    uint8_t state_tbl[256];
} ft_engin_t;

typedef struct
{
    FT_ADAPT_TYPE flg;
    int sig;
    uint32_t def_val;
    uint32_t cur_val;
    uint32_t cfg_val;
    uint32_t chg_cnt;
    unsigned long long tick;
    RTCTIME time;
} ft_adapt_t;


/* FOTON information structure */
typedef struct _ft_info_t
{
    ft_vehi_t  vehi;
    ft_motor_t motor[FT_MAX_MOTOR_SIG];
    uint32_t   motor_cnt;
    ft_fuelcell_t fuelcell;
    ft_engin_t engin;
    ft_batt_t  batt;
    int warn[5][FT_MAX_WARN_INFO];
    int extr[FT_MAX_EXTR_INFO];
    int warntrig;
    int warntest;
    ft_adapt_t adapter[FT_ADAPT_MAX];   // [0]:cell_cnt; [1]:temp_cnt
    int bigdata_warn[4][FT_BIGDATA_MAX_WARN_INFO];
    int aebs_dwarn[FT_MAX_AEBS_DWARN_INFO];
    int warn_custom[3 * 4][FT_CUSTOM_MAX_WARN_INFO];   /* custom warnings of rechargeable system OR electric motor OR power engine OR other subsystems */
    int trigger_info[FT_MAX_CHAREPORT_INFO]; //远控变化上报
    int extern_info[FT_MAX_EXTERN_INFO];     //拓展数据
    int cycle_info[FT_MAX_CYCLE_INFO];         //周期上报
   struct _ft_info_t *next;
} ft_info_t;


typedef struct 
{
	uint8_t  block_id;          //块的ID
	uint16_t bitmap_sig_bit;    //位图信号位
	uint8_t  bitmap_info;       //位图信息
	uint16_t candata_info_len;  //CANDATA信息长度
    uint8_t  battheat_actist;   //预约加热功能启动状态
    uint8_t  battheat_st;       //动力电池加热状态
    uint8_t  canactive_stopst;  //请求CAN激活报文停止信号
}__attribute__ ((packed))candata_block_info_t; //一个数据块的信息

typedef struct 
{
	uint8_t data_group_snum;    //数据组的序号
	uint8_t data_block_num;     //数据块的数量
	candata_block_info_t data_block_info; //数据块的信息
}__attribute__ ((packed))candata_group_info_t; //一个数据组的信息

typedef struct 
{
	uint16_t pkg_total_snum; //包总序号
	uint16_t pkg_num;        //包序号
	uint8_t data_group_total_num; //数据组的总数量
	candata_group_info_t data_group_info; //数据组的信息
}__attribute__ ((packed))candata_change_report_t; //一个CANDATA采集报告的信息

/* 电池编码 */
typedef struct
{
    uint8_t          batt_packid;//动力电池包号
    uint8_t          batt_recvok;//完整接收
    uint8_t          batt_code[24];//动力蓄电池包编码
} batt_pack;
typedef struct
{
    uint8_t    batt_packcnt;//0-31 电池管理系统对应的电池包个数
    batt_pack  batt_pack[5];//电池包信息
} batt_sys_info;
typedef struct
{
    uint8_t          batt_sys_cnt;//0-7 电池管理系统数
    batt_sys_info    batt_sys[3];//电池管理系统信息
} ft_battsys_info;
/* 电池编码 */

//int adfsdf = 3;

/* dynainfo module */
void foton_dynainfo_reset(void);

int foton_dynainfo_determined(void);

void foton_dynainfo_switchON(void);

void foton_dynainfo_switchOFF(void);

unsigned int foton_dynainfo_getSwitch(void);

void foton_dynainfo_chk(ft_info_t *ftinf);

int foton_dynainfo_getaccuracy(void);

double foton_dynainfo_getval(ft_info_t *ftinf, int mcuIdx, int id);

void foton_dynainfo_dumpall(ft_info_t *ftinf);

unsigned int fuelcell_carstype(void);

int ft_doorlock_st_det ();
unsigned char ft_get_doorlock_rep_st();

void ft_data_ctrl_onecycle_report(void);

void ft_data_ctrl_onechange_report(uint8_t timingheat_staus, uint8_t timingheat_value);
void ft_check_batt_signal(ft_info_t *ftinf, uint32_t msid);
int ft_batt_can_fitter(uint32_t id);
uint8_t ft_get_batt_system_cnt(void);
uint8_t ft_get_batt_pack_cnt(uint8_t sysno);
uint8_t ft_get_batt_code(uint8_t sysno, uint8_t pack_no, uint8_t* batt_code);
void ft_print_batt_debug_info(ft_info_t *ftinf,uint8_t mode);
void ft_print_batt_basic_info(ft_info_t *ftinf);
void ft_init_batt_info(ft_info_t *ftinf);
void ft_batt_info_clear(ft_info_t *ftinf);
int ft_check_parking_status(void);

uint64_t ft_get_tm_time();

extern uint8_t sign_type;


#define GB_VERSION_2025  2025
#define GB_VERSION_2016  2016
int get_gb_report_version(void);

char ft_platform_get_bluetooth_key();
char ft_platform_get_ac();
char ft_platform_get_window();
char ft_platform_get_remote_cool();
char ft_platform_get_seat_heat();
char ft_platform_get_steering();
char ft_platform_get_V2G();

extern int ft_data_removal_powerrBattery_check();
#endif

