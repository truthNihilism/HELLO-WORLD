#ifndef __FOTON_SPE_EVENT_H__
#define __FOTON_SPE_EVENT_H__

#include "can_api.h"
#include "zlib.h"

//#define FUNC_DEBUG_SPE    //j_test             

//图号及DBC类型
#define CARTYPE_NONE               0    //none
#define CARTYPE_P038               1    //P179400000038 <<通讯协议企业标准_新能源（终端和平台）>>
#define CARTYPE_P001               2    //P179400000001 <<4G_T-box（010D）通讯协议__P203_评审稿.xlsx>>
#define CARTYPE_L5                 3    //L579400000001
#define CARTYPE_P4                 4    //L579400000001
#define DBC_TYPE_UNKNOWN           0xFF              
#define DBC_TYPE_0                 0               //dbc[0] P038轻卡
#define DBC_TYPE_1                 1               //dbc[1] P038 V1
#define DBC_TYPE_3                 3               //dbc[3] P038轻卡
#define DBC_TYPE_4                 4               //dbc[4] P038 K1
#define DBC_TYPE_6                 6               //dbc[6] P038皮卡
#define DBC_TYPE_14                14              //dbc[14] P001皮卡
#define DBC_TYPE_27                27              //dbc[27] P001皮卡
#define DBC_TYPE_31                31              //dbc[31] P001皮卡

#define DBC_TYPE_50                50              //dbc[50] L5
#define DBC_TYPE_51                51              //dbc[51] P4混动
#define DBC_TYPE_AUTO              255             //P038

//图号(程序定义):
#define FT_SPE_CFG_CARTYPE          CARTYPE_L5   //config car type
#define FT_SPE_CARTYPE_IS_P038      (FT_SPE_CFG_CARTYPE == CARTYPE_P038)
#define FT_SPE_CARTYPE_IS_P001      (FT_SPE_CFG_CARTYPE == CARTYPE_P001)
#define FT_SPE_CARTYPE_IS_L5        (FT_SPE_CFG_CARTYPE == CARTYPE_L5)
#define FT_SPE_CARTYPE_IS_VALID     (FT_SPE_CARTYPE_IS_P038||FT_SPE_CARTYPE_IS_P001||FT_SPE_CARTYPE_IS_L5)

//功能定义:
#define FT_SPE_GZ_FORMAT            1       //gzFormat(gzwirte) or zipFormat 

//功能处理
#if defined(FT_SPE_GZ_FORMAT)
#define dynformat       ".zip"
#define dynfileformat   "%s_%d%02d%02d_%d_%u.asc.zip"
#define dynopen         gzopen
#define dynwrite        gzwrite
#define dynclose        gzclose
#else
#define dynformat       ".zip"
#define dynfileformat   "%s_%d%02d%02d_%d_%u.asc"   //asc to zip
#define dynopen         fopen
#define dynwrite        fwrite
#define dynclose        fclose
#endif

//参数长度
#define FT_SPE_DOWN_SWITCH_SIZE             12      //BYTE[12] (bit:0 close 1:open)

#if FT_SPE_CARTYPE_IS_VALID
//定义时间等
#define FT_SPE_EVENT_AFTER_IGNITE_SECOND    33          //unit:s
#define FT_SPE_DISP_FREQ                    300
//change stage
#define FT_SPE_TIME_CHANGE_BEFORE_HAPPEN    0
#define FT_SPE_TIME_CHANGE_AFTER_HAPPEN     1

#define FT_SPE_EVENT_30S_BUF                31          //buf size
#define FT_SPE_EVENT_DATA_SECOND            30          //前后X秒(unit:s)
#define FT_SPE_EVENT_DATA_TIMEMS            30000       //前后X秒(unit:ms)
#define FT_SPE_EVENT_UNHAPPEN_CONF_TIMEMS   1           //unit:ms[10000]    //20241202
#define FT_SPE_REGULAR_BEFORE_HAPPEN_TIMEMS 5000        //RegularDrivingData 前5秒
#define FT_SPE_REGULAR_AFTER_HAPPEN_TIMEMS  10000       //RegularDrivingData 后10秒
#define FT_SPE_REGULAR_BEFORE_HAPPEN_TIMES  5           //RegularDrivingData 前5秒
#define FT_SPE_REGULAR_AFTER_HAPPEN_TIMES   10          //RegularDrivingData 后10秒
#define FT_SPE_REGULAR_DELAY_WRITE_TIMES    24          //30-(5+1)
#define FT_SPE_EVENT_DATA_MAX_SECOND        600         //unit:s [10min]  
#define FT_SPE_EVENT_DATA_MAX_SIZE          209715200   //unit:byte [200M] (IF CAN NOT CONNECT TO TSP)
#define FT_SPE_EVENT_NAME_SIZE              64
#define FOTON_CFG_EVENT_MAX                 10
#define FOTON_CFG_EVENT_SIGNAL_MAX          4
#define FOTON_CFG_EVENT_SAMP_CANID_MAX      10
//RegularDrivingData


//本地事件ID
#if FT_SPE_CARTYPE_IS_P001
    //dbctype[31] = 15个
    #define FT_SPE_EVENT_ID_REGULARDRIVING      0              //常规行驶数据
    #define	FT_SPE_EVENT_ID_HBB			        1              //HBB（真空不足辅助）功能 	
    #define	FT_SPE_EVENT_ID_COLD_START	        2              //极寒启动失效
    #define	FT_SPE_EVENT_ID_EMS			        3              //EMS故障
    #define	FT_SPE_EVENT_ID_TPS			        4              //胎压系统故障
    #define	FT_SPE_EVENT_ID_LIGHTSYS	        5              //灯光系统故障
    #define	FT_SPE_EVENT_ID_COMBSWITCH	        6              //组合开关系统故障
    #define	FT_SPE_EVENT_ID_WINDSYS		        7              //车窗系统故障
    #define	FT_SPE_EVENT_ID_RADARSYS	        8              //雷达系统故障
    #define	FT_SPE_EVENT_ID_AEBS		        9               //自动紧急制动系统故障
    #define	FT_SPE_EVENT_ID_FCWS		        10               //前碰撞预警系统故障
    #define	FT_SPE_EVENT_ID_LDS			        11              //车道偏离系统故障
    #define	FT_SPE_EVENT_ID_ACS			        12              //自适应巡航系统故障
    #define	FT_SPE_EVENT_ID_LDW			        13              //车道偏离报警
    #define	FT_SPE_EVENT_ID_FCW			        14              //前碰撞预警
    #define	FT_SPE_EVENT_ID_AEB			        15              //自动紧急制动
    #define FT_SPE_EVENT_ID_CFG1                16              //dynamic cfg
    #define FT_SPE_EVENT_ID_MAX                 26              //固定1+15个,动态配置10个
#elif FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5
    //dbctype[6] = 14个
    #define FT_SPE_EVENT_ID_REGULARDRIVING       0            //常规行驶数据
    #define	FT_SPE_EVENT_ID_HBB 				 1            //HBB（真空不足辅助）功能
    #define	FT_SPE_EVENT_ID_TPS 				 2            //胎压系统故障
    #define	FT_SPE_EVENT_ID_LIGHTSYS 			 3            //灯光系统故障
    #define	FT_SPE_EVENT_ID_COMBSWITCH 			 4            //组合开关系统故障
    #define	FT_SPE_EVENT_ID_WINDSYS 			 5            //车窗系统故障
    #define	FT_SPE_EVENT_ID_RADARSYS 			 6            //雷达系统故障
    #define	FT_SPE_EVENT_ID_ACCOMPRE_CAR6 		 7            //空调压缩机故障
    #define	FT_SPE_EVENT_ID_BATCOOL 			 8            //电池制冷失效
    #define	FT_SPE_EVENT_ID_CREWCABINHEAT_CAR6 	 9            //乘员舱制热失效
    #define	FT_SPE_EVENT_ID_ELECTDRIVE_CAR6 	10            //电驱动系统故障
    #define	FT_SPE_EVENT_ID_BATSYS_CAR6 		11            //电池系统故障
    #define	FT_SPE_EVENT_ID_VEHICHARG_CAR6 		12            //车载充电系统故障
    #define	FT_SPE_EVENT_ID_DCCONVERSION 		13            //直流直流转换系统故障
    #define	FT_SPE_EVENT_ID_VEHICTR_CAR6 		14            //整车控制器故障
    
        //dbctype[0]/[3] = 22个
    #define	FT_SPE_EVENT_ID_STEERING 			15            //转向系统故障 
    #define	FT_SPE_EVENT_ID_EPBRUNST 			16            //EPB运行状态 [same AVH EVENT]
    #define	FT_SPE_EVENT_ID_ASRNONSLIP 			17            //ASR防滑激活
    #define	FT_SPE_EVENT_ID_ABSANTILOCK 		18            //ABS防抱死制动激活
    #define	FT_SPE_EVENT_ID_HSARAMPSTART 		19            //HSA坡道起步辅助功能激活
    #define	FT_SPE_EVENT_ID_ESCELECTSTAB 		20            //ESC电子稳定控制系统功能激活
    #define	FT_SPE_EVENT_ID_STOPFUNC 			21            //临停功能激活
    #define	FT_SPE_EVENT_ID_ABSEBS 				22            //ABS/EBS故障
    #define	FT_SPE_EVENT_ID_ELECAIRCOMPRE 	    23            //电动空压机故障
    #define	FT_SPE_EVENT_ID_AVHFUNC 			24            //AVH功能激活 [same EPB EVENT]
    #define	FT_SPE_EVENT_ID_ENERGYRECOVERY 		25            //能量回收功能关闭
    #define	FT_SPE_EVENT_ID_EHPSYS 				26            //EHP系统故障
    #define	FT_SPE_EVENT_ID_ACCOMPRE_CAR0 		27            //空调压缩机故障
    #define	FT_SPE_EVENT_ID_CREWCABINHEAT_CAR0 	28            //乘员舱制热失效
    #define	FT_SPE_EVENT_ID_VEHICTR_CAR0 		29            //整车控制器故障
    #define	FT_SPE_EVENT_ID_ELECTDRIVE_CAR0 	30            //电驱动系统故障
    #define	FT_SPE_EVENT_ID_BATSYS_CAR0 		31            //电池系统故障
    #define	FT_SPE_EVENT_ID_VEHICHARG_CAR0 		32            //车载充电系统故障
    #define	FT_SPE_EVENT_ID_FUELCELL 			33            //燃料电池系统故障
    #define	FT_SPE_EVENT_ID_ASTERNRADAR 		34            //倒车雷达系统异常
    #define	FT_SPE_EVENT_ID_TURNLIGHT 			35            //转向灯故障
    #define	FT_SPE_EVENT_ID_VIHIABNORMAL 		36            //设防状态下，车辆异常
    #define FT_SPE_EVENT_ID_CFG1                37            //dynamic cfg
    #define FT_SPE_EVENT_ID_MAX                 47            //固定1+14+22个,动态配置10个
#endif //FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5

//事件条件
#if FT_SPE_CARTYPE_IS_P001
    #define FT_EC_BR7_St_HBBIntervention                0x00           
    #define FT_EC_BCM6_S_ClutchPedalSwitch              0x01
    #define FT_EC_BCM6_S_BreakPedalSwitch               0x02
    #define FT_EC_PEPS1_S_StartStopButton               0x03
    #define FT_EC_EMS3_N_EngineSpeed                    (0X35)  //1XX  
    #define FT_EC_BCM6_S_StartStopButton                0x04             
    #define FT_EC_EMS8_St_DTCFlag                       0X05
    #define FT_EC_EMS4_St_EgasLamp                      0X06
    #define FT_EC_EMS4_St_EOBDMILLamp                   (0XA5)  //1XX
    #define FT_EC_EMS11_St_StopLamp                     0x07
    #define FT_EC_TPMS1_F_SensorFL                      (0x8D)  //1XX                      
    #define FT_EC_TPMS1_F_SensorFR                      (0X8E)  //1XX
    #define FT_EC_TPMS1_F_SensorRL                      (0X8F)  //1XX 
    #define FT_EC_TPMS1_F_SensorRR                      (0X90)  //1XX
    #define FT_EC_LA1_F_RCM_M_Fault                     0X08
    #define FT_EC_LA1_F_PosLampF                        (0X64)  //1XX                
    #define FT_EC_LA1_F_PosLampR                        (0X65)  //1XX
    #define FT_EC_LA1_F_RFogLamp                        (0X66)  //1XX
    #define FT_EC_LA1_F_ReverseLamp                     (0X67)  //1XX
    #define FT_EC_LA1_F_DirectionLampL                  (0X68)  //1XX
    #define FT_EC_LA1_F_DirectionLampR                  (0X69)  //1XX
    #define FT_EC_LA1_F_BrakeLamp                       (0X6A)  //1XX
    #define FT_EC_LA1_F_CHMSL                           (0X6B)  //1XX
    #define FT_EC_LA1_F_DayRunLamp                      (0X6C)  //1XX          
    #define FT_EC_BR1_N_VehicleSpeed                    (0X9A)  //1XX @2G1002FT19A    
    #define FT_EC_EMS5_St_Bpedal                        (0X2C)  //1XX @2FT12C     
    #define FT_EC_ICM1_N_Handbrake                      (0X00)  //1XX @2FT100
    #define FT_EC_LA1_F_LowBeamL                        0X09
    #define FT_EC_LA1_F_LowBeamR                        0X0A
    #define FT_EC_LA1_F_WelcomeLamp                     0X0B
    #define FT_EC_LA1_F_LisencePlateLamp                0X0C
    #define FT_EC_LA1_F_RCM_L_Fault                     0X0D
    #define FT_EC_LA1_F_RCM_R_Fault                     0X0E
    #define FT_EC_LA1_F_HCM_L_Fault                     0X0F
    #define FT_EC_LA1_F_HCM_R_Fault                     0X10
    #define FT_EC_LA1_F_SSMComError                     0X11
    #define FT_EC_LA1_F_SSMLinError                     FT_EC_LA1_F_SSMComError //0x360 59bit len:1
    #define FT_EC_LA1_F_SSMFault                        0X12
    #define FT_EC_BD1_RM_F_Error                        0X13
    #define FT_EC_BD1_RM_F_LINError                     0X14
    #define FT_EC_BD1_WLM_LF_F_Error                    0X15
    #define FT_EC_BD1_F_DDCM                            FT_EC_BD1_WLM_LF_F_Error    //0x361 48bit len:1
    #define FT_EC_BD1_WLM_LF_F_LINError                 0X16
    #define FT_EC_BD1F_DDCMLINError                     FT_EC_BD1_WLM_LF_F_LINError //0x361 49bit len:1
    #define FT_EC_BW1_WLM_RF_F_Error                    0X17
    #define FT_EC_BW1_WLM_RF_F_LINError                 0X18
    #define FT_EC_BW1_WLM_LR_F_Error                    0X19
    #define FT_EC_BW1_WLM_LR_F_LINError                 0X1A
    #define FT_EC_BW1_WLM_RR_F_Error                    0X1B
    #define FT_EC_BW1_WLM_RR_F_LINError                 0X1C
    #define FT_EC_BCM_F_FPASLINError                    0X1D
    #define FT_EC_BCM_F_RPASLINError                    0X1E
    #define FT_EC_FCS1_St_AEB                           0X1F
    #define FT_EC_FCS1_St_FCW                           0X20
    #define FT_EC_FCS1_St_LDWFunctionStatus             (0XBD) //1XX @2FT100
    #define FT_EC_FRS3_St_ACCMode                       0X21
    #define FT_EC_EHB1_BrkPelPosAct                     0x22  //@2FT2XX
    #define FT_EC_VBUS_VCU11_St_BrakSwitchSts           0x23  //@2FT2XX
    #define FT_EC_EPB1_St_PBrakeSwInfo                  0x24  //@2FT2XX
    #define FT_EC_FRS1_N_AEBTgtDeceleration             0X25  //@2FT2XX
    #define FT_EC_FRS3_N_ACCTgtAcceleration             0x26  //@2FT2XX
    #define FT_EC_MAX                                   0X27  //@2FT2XX
#endif

//事件数据(1.数据采集取决于平台配置开关 2.数据保存取决于事件产生)
#if FT_SPE_CARTYPE_IS_P001
    //dbc[31]---------------------------------------------------------
    //CANID对应的事件
    #define CASE_ID_REGULARDRIVING_CAR31 case 0x131: case 0x436: case 0x127: case 0x122:
    #define CASE_ID_HBB					case 0x530: case 0x321:
    #define CASE_ID_COLD_START          case 0x166: case 0x326: case 0x366: case 0xE0: case 0xE2: case 0x526: 
    #define CASE_ID_EMS                 case 0x220: case 0x320: case 0x525: case 0x420: case 0x421: case 0x322: case 0x365: case 0x5C2: case 0x5C5: case 0x5E1: case 0x5E2: case 0x5E3: case 0x323:      
    #define CASE_ID_TPS                 case 0x31E: case 0x41E:  
    #define CASE_ID_COMBSWITCH          case 0x482:     
    #define CASE_ID_WINDSYS             case 0x361:
    #define CASE_ID_RADARSYS            case 0x342:
    #define CASE_ID_LDW                 case 0x11B:
    //CANID对应的多事件掩码(采集)
    #define FT_EVENT_JUDG31_0(MASK,ID,FLAG)      if(MASK & (ft_spe_event_id_map[ID])) FLAG=1;
    #define FT_EVENT_JUDG31_2(MASK,FLAG)         if(MASK & (0xC000)) FLAG=1;//5/6
    #define FT_EVENT_JUDG31_3(MASK,FLAG)         if(MASK & (0x2080000000000800)) FLAG=1;//0/1/15
    #define FT_EVENT_JUDG31_4(MASK,FLAG)         if(MASK & (0x2080000000C00800)) FLAG=1;//0/1/13/14/15
    #define FT_EVENT_JUDG31_5(MASK,FLAG)         if(MASK & (0x80000000800004)) FLAG=1;//3/14/15
    #define FT_EVENT_JUDG31_6(MASK,FLAG)         if(MASK & (0x2080000000C00004)) FLAG=1;//0/3/13/14/15
    //CANID对应的多事件掩码(保存)
    #define FT_EVENT_JUDG31_7(MASK,FLAG)         if(MASK & (0x80000000801000)) FLAG=1;//2/14/15
    #define FT_EVENT_JUDG31_8(MASK,FLAG)         if(MASK & (0x1004)) FLAG=1;//2/3
    #define FT_EVENT_JUDG31_9(MASK,FLAG)         if(MASK & (0x80000000C00000)) FLAG=1;//13/14/15     
    #define FT_EVENT_JUDG31_10(MASK,FLAG)        if(MASK & (0x80000000DC0000)) FLAG=1;//9/10/11/13/14/15
    #define FT_EVENT_JUDG31_11(MASK,FLAG)        if(MASK & (0x80000000800000)) FLAG=1;//14/15
    #define FT_EVENT_JUDG31_12(MASK,FLAG)        if(MASK & (0x2000000000000004)) FLAG=1;//0/3
    #define FT_EVENT_JUDG31_13(MASK,FLAG)        if(MASK & (0x2000000000200000)) FLAG=1;//0/12
    #define FT_EVENT_JUDG31_14(MASK,FLAG)        if(MASK & (0x2080000000C00000)) FLAG=1;//0/13/14/15
    #define FT_EVENT_JUDG31_15(MASK,FLAG)        if(MASK & (0x2080000000800000)) FLAG=1;//0/14/15
#elif FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5
    //dbc[6]---------------------------------------------------------
    //CANID对应的事件
    #define CASE_ID_REGULARDRIVING_CAR6 case 0x125: case 0x131: case 0x436: case 0x470: case 0x21A: case 0x319: case 0x127: case 0x039: case 0x122:
    #define CASE_ID_HBB					case 0x530:  
    #define CASE_ID_TPS					case 0x31E: case 0x41E:
    #define CASE_ID_COMBSWITCH          case 0x482:
    #define CASE_ID_WINDSYS				case 0x361:
    #define CASE_ID_CREWCABINHEAT_CAR6	case 0x552:
    #define CASE_ID_RADARSYS			case 0x342:
    #define CASE_ID_ELECTDRIVE_CAR6		case 0X520: case 0x519: case 0x516: case 0x517: case 0x220: case 0x225: case 0x226: case 0x227: case 0x223: case 0x224: case 0x371: case 0x229: case 0x521: case 0x518: 
    #define CASE_ID_BATSYS_CAR6			case 0x512: case 0x240: case 0x243: case 0x234: case 0x237: case 0x241: case 0x533: case 0x450: case 0x451: case 0x452:
    #define CASE_ID_VEHICHARG_DCCON		case 0x320: case 0x323: case 0x32A: case 0x551: case 0x540: case 0x541: case 0x542: case 0x543: case 0x544: case 0x545: case 0x546: case 0x54A: case 0x54B:
    #define CASE_ID_VEHICTR_CAR6		case 0x213: case 0x50D: case 0x50E: case 0x50F: case 0x510: case 0x511: case 0x514: case 0x18FF25EF: case 0x0C010305: 
    //CANID对应的多事件掩码(采集条件开关:switchmask  事件发生开关:eventmask)
    #define FT_EVENT_JUDG6_0(MASK,ID,FLAG)      if(MASK & (ft_spe_event_id_map[ID])) FLAG=1;
    #define FT_EVENT_JUDG6_2(MASK,FLAG)         if(MASK & (0x600000000)) FLAG=1;    //12/13
    #define FT_EVENT_JUDG6_3(MASK,FLAG)         if(MASK & (0x83000000)) FLAG=1;      //7/8/14 20241219
    #define FT_EVENT_JUDG6_4(MASK,FLAG)         if(MASK & (0x7000000)) FLAG=1;      //7/8/9
    #define FT_EVENT_JUDG6_5(MASK,FLAG)         if(MASK & (0x604000000)) FLAG=1;    //9/12/13
    #define FT_EVENT_JUDG6_6(MASK,FLAG)         if(MASK & (0x2000008700000000)) FLAG=1; //0/10/11/12/13
    #define FT_EVENT_JUDG6_7(MASK,FLAG)         if(MASK & (0x8080000000)) FLAG=1;   //10/14
    #define FT_EVENT_JUDG6_8(MASK,FLAG)         if(MASK & (0x600000800)) FLAG=1;    //1/12/13
    #define FT_EVENT_JUDG6_9(MASK,FLAG)         if(MASK & (0xC000))     FLAG=1;     //3/4
    #define FT_EVENT_JUDG6_10(MASK,FLAG)        if(MASK & (0x8780000000)) FLAG=1;   //10/11/12/13/14
    #define FT_EVENT_JUDG6_11(MASK,FLAG)        if(MASK & (0x8100000000)) FLAG=1;   //10/11
    #define FT_EVENT_JUDG6_12(MASK,FLAG)        if(MASK & (0x8600000000)) FLAG=1;   //10/12/13
    #define FT_EVENT_JUDG6_13(MASK,FLAG)        if(MASK & (0x780000000)) FLAG=1;    //11/12/13/14
    #define FT_EVENT_JUDG6_14(MASK,FLAG)        if(MASK & (0x700000000)) FLAG=1;    //11/12/13
    #define FT_EVENT_JUDG6_15(MASK,FLAG)        if(MASK & (0x680000000)) FLAG=1;    //12/13/14
    #define FT_EVENT_JUDG6_16(MASK,FLAG)        if(MASK & (0x2000000000000800)) FLAG=1;//0/1
    #define FT_EVENT_JUDG6_17(MASK,FLAG)        if(MASK & (0x8100000000)) FLAG=1;//11/10
    #define FT_EVENT_JUDG6_18(MASK,FLAG)        if(MASK & (0x8200000000)) FLAG=1;//12/10
    #define FT_EVENT_JUDG6_19(MASK,FLAG)        if(MASK & (0x8080000000)) FLAG=1;//14/10
    //dbc[0]/[3]---------------------------------------------------------
    //CANID对应的事件
    #define CASE_ID_STEERING		    case 0x18FF3913:    //RegularDrivingData
    #define CASE_ID_EPBRUNST		    case 0x18FFFDDE: /*case 0x18FFB150:*/
    #define CASE_ID_ELECAIRCOMPRE	    case 0X340: case 0x420: case 0x421: case 0x560:  		
    //#define CASE_ID_AVHFUNC			case 0x18FFFDDE: /*case 0x18FFB150:*/
    #define CASE_ID_ENERGYRECOVERY	    case 0x18FEF100: /*case 0x18FF1EEF:*/   //RegularDrivingData
    #define CASE_ID_EHPSYS			    case 0x18FFDC2E: 		
    #define CASE_ID_VEHICTR_CAR0	    case 0x522:
    #define CASE_ID_ELECTDRIVE_CAR0	    case 0X520: case 0x519: case 0x516: case 0x517: case 0x220: case 0x225: case 0x226: case 0x227: case 0x223: case 0x224: case 0x371: case 0x229: case 0x521: case 0x518: 
    #define CASE_ID_BATSYS_CAR0		    case 0x512: case 0x240: case 0x243: case 0x234: case 0x237: case 0x241: case 0x533: case 0x450: case 0x451: case 0x452: 		
    #define CASE_ID_VEHICHARG_CAR0	    case 0x320: case 0x321: case 0x323: case 0x32A: case 0x550: case 0x551: case 0x540: case 0x541: case 0x542: case 0x543: case 0x544: case 0x545: case 0x546: case 0x54A: case 0x54B: 
    #define CASE_ID_FUELCELL		    case 0x390: case 0x38B: case 0x406: case 0x385: case 0x386: case 0x38E: case 0x378: case 0x55C: case 0x55D: case 0x376: case 0x391: case 0x18FF27EF:
    #define CASE_ID_ASTERNRADAR		    case 0x18FFCE21: 		
    #define CASE_ID_TURNLIGHT		    case 0x18FF0B21: case 0x18FED921: case 0xCFDCC21: 
    #define CASE_ID_ACCOMPRE_CAR0       case 0x18FFBD58:
    #define CASE_ID_CREWCABINHEAT_CAR0  case 0x18FFBE68:
    #define CASE_ID_REGULARDRIVING_CAR0 case 0xCF00400: case 0x18FEAE17:
    //CANID对应的多事件掩码(采集条件开关:switchmask  事件发生开关:eventmask)
    #define FT_EVENT_JUDG0_0(MASK,ID,FLAG)       if(MASK & (ft_spe_event_id_map[ID])) FLAG=1;
    #define FT_EVENT_JUDG0_1(MASK,FLAG)          if(MASK & (0x2000000020000000)) FLAG=1;    //0/1
    #define FT_EVENT_JUDG0_2(MASK,FLAG)          if(MASK & (0x2000402020000038)) FLAG=1;    //0/1/3/4/5/6/11 20241219
    #define FT_EVENT_JUDG0_3(MASK,FLAG)          if(MASK & (0x2000402000000079)) FLAG=1;	//0/3/4/5/6/7/8/11
    #define FT_EVENT_JUDG0_4(MASK,FLAG)          if(MASK & (0x400000000079)) FLAG=1;		//3/4/5/6/7/8
    #define FT_EVENT_JUDG0_5(MASK,FLAG)          if(MASK & (0x400000000009)) FLAG=1;		//3/6/8
    #define FT_EVENT_JUDG0_6(MASK,FLAG)          if(MASK & (0x2000000000000000)) FLAG=1;    //0 20241219(38:3/4/5)
    #define FT_EVENT_JUDG0_7(MASK,FLAG)          if(MASK & (0x000000000061)) FLAG=1;		//5/7/8
    #define FT_EVENT_JUDG0_8(MASK,FLAG)          if(MASK & (0x2000400000000001)) FLAG=1;	//0/6/8
    #define FT_EVENT_JUDG0_9(MASK,FLAG)          if(MASK & (0x2000002040000080)) FLAG=1;	//0/2/10/11
    #define FT_EVENT_JUDG0_10(MASK,FLAG)         if(MASK & (0x000085000000)) FLAG=1;		//13/14/15
    #define FT_EVENT_JUDG0_11(MASK,FLAG)         if(MASK & (0x000005000000)) FLAG=1;		//13/14
    #define FT_EVENT_JUDG0_12(MASK,FLAG)         if(MASK & (0x008080000000)) FLAG=1;		//15/16
    #define FT_EVENT_JUDG0_13(MASK,FLAG)         if(MASK & (0x000090000000)) FLAG=1;		//15/19
    #define FT_EVENT_JUDG0_14(MASK,FLAG)         if(MASK & (0x008380000000)) FLAG=1;		//15/16/17/18
    #define FT_EVENT_JUDG0_15(MASK,FLAG)         if(MASK & (0x000390000000)) FLAG=1;		//15/17/18/19
    #define FT_EVENT_JUDG0_16(MASK,FLAG)         if(MASK & (0x000280000000)) FLAG=1;		//15/18
    #define FT_EVENT_JUDG0_17(MASK,FLAG)         if(MASK & (0x008310000000)) FLAG=1;		//16/17/18/19
    #define FT_EVENT_JUDG0_18(MASK,FLAG)         if(MASK & (0x000300000000)) FLAG=1;		//17/18
    #define FT_EVENT_JUDG0_19(MASK,FLAG)         if(MASK & (0x008210000000)) FLAG=1;		//16/18/19
    #define FT_EVENT_JUDG0_20(MASK,FLAG)         if(MASK & (0x008200000000)) FLAG=1;		//16/18 20241219
    #define FT_EVENT_JUDG0_21(MASK,FLAG)         if(MASK & (0x008110000000)) FLAG=1;		//16/17/19
    #define FT_EVENT_JUDG0_22(MASK,FLAG)         if(MASK & (0x000000000300)) FLAG=1;		//21/22
    #define FT_EVENT_JUDG0_23(MASK,FLAG)         if(MASK & (0x2000000020000000)) FLAG=1;	//0/30
    #define FT_EVENT_JUDG0_24(MASK,FLAG)         if(MASK & (0x2000002000000000)) FLAG=1;	//0/38
    #define FT_EVENT_JUDG0_25(MASK,FLAG)         if(MASK & (0x2000000040000000)) FLAG=1;	//0/31
    #define FT_EVENT_JUDG0_26(MASK,FLAG)         if(MASK & (0x008100000000)) FLAG=1;		//16/17 20241219
    #define FT_EVENT_JUDG0_27(MASK,FLAG)         if(MASK & (0x008080000000)) FLAG=1;		//16/15 20241219
    //dbc[1]/[4]---------------------------------------------------------
    #define CASE_ID_REGULARDRIVING_CAR1	    case 0x311: case 0x279: case 0X572: case 0x127: case 0x122: case 0x317: case 0x320: case 0x125: case 0x213: case 0x286: case 0x431: case 0x436:
    #define FT_EVENT_JUDG1_0(MASK,ID,FLAG)  if(MASK & (ft_spe_event_id_map[ID])) FLAG=1;
#endif


//默认及动态事件
typedef enum FT_SPE_EVENT_TYPE
{
    FT_SPE_EVENT_TYPE_DEFAULT   = 0x00, //Default (all event)
    FT_SPE_EVENT_TYPE_CFG       = 0x01, //config (config by platform)
    FT_SPE_EVENT_TYPE_MAX, 
}FT_SPE_EVENT_TYPE_ENUM;
//发生值
typedef enum FT_SPE_EVENT_HAPPEN_tag
{
    FT_SPE_EVENT_UNHAPPEN   = 0x00, 
    FT_SPE_EVENT_HAPPEN     = 0x01,
}ft_spe_event_happen_enum;
//_1_ 事件条件及处理状态
typedef enum FT_SPE_EVENT_STATE
{
    FT_SPE_EVENT_ST_UNKNOWN     = 0,    //unknown (未知)
    FT_SPE_EVENT_ST_UNHAPPEN    = 1,    //not happen (没发生)
    FT_SPE_EVENT_ST_HAPPEN      = 2,    //just happen (刚发生)
    FT_SPE_EVENT_ST_WRITE_FILE  = 3,    //data write to file (写文件)
    FT_SPE_EVENT_ST_FINIISH     = 4,    //event deal finish (处理完成)
    FT_SPE_EVENT_ST_CLOSE       = 5,    //close check event (关闭事件)
}FT_SPE_EVENT_STATE_ENUM;
//事件获取的前提条件（开关/有CAN数据/点火）
typedef enum FT_SPE_EVENT_COND_ERR_MASK
{
    FT_SPE_EVENT_CONDERR_MASK_NONE      = 0X00,     //NORMAL
    FT_SPE_EVENT_CONDERR_MASK_SWITCH    = 0X01,     //TSP config switch (1:invalid 0:valid)
    FT_SPE_EVENT_CONDERR_MASK_CAN       = 0X02,     //RX CAN (1:OFF  0:ON)
    FT_SPE_EVENT_CONDERR_MASK_IGNITE    = 0X04,     //ACC ON (1:OFF  0:ON)
}FT_SPE_EVENT_COND_ERR_MASK_ENUME;
#define FT_DYN_EVENT_COND_ERR_MASK_VALID        0X06
#define FT_SPE_EVENT_COND_ERR_MASK_VALID        0X07  //all
  
typedef unsigned int(*pfn_spe_event)(unsigned int event_type, unsigned int event_id);
typedef uint64_t (*pfn_get_event_signal_value)(int id);
typedef double (*pfn_get_event_signal_double_value)(int id);
//事件条件及处理结构体
typedef struct {
    pfn_spe_event eventcheck;       //point to the function of event check
    uint64_t tsustain;              //the time of event sustain(unit:ms)
    unsigned int ustate;            //the state ref FT_SPE_EVENT_STATE
    uint64_t tstate;                //the time of state (unit:ms)
} FT_SPE_EVENT_INFO;

//前30秒获取CAN数据缓冲(循环队列写入位置)   FT_SPE_EVENT_30S_BUF
#if FT_SPE_CARTYPE_IS_P001
#define FT_SPE_MAX_MSG_COUNT    (93000)    //save can msg count(3000/s) 
#else //FT_SPE_CARTYPE_IS_P038 || FT_SPE_CARTYPE_IS_L5
#define FT_SPE_MAX_MSG_COUNT    (124000)    //save can msg count(4000/s) 
#endif
//CAN_MSG (uptime unit:100HZ=10ms ) (miscUptime 16bit_tick for 100HZ=>1S)  (uptime + miscUptime/50000)*10/1000=>S 
typedef struct
{
    uint32_t uptime;    //uptime[16]+miscUptime[16] (65535*10/1000=10min)
    union{
        uint32_t MsgID;
        struct{
            uint32_t msgid : 29;
            uint32_t port  : 2;
            uint32_t exten : 1;
        };
    };
    union
    {
        uint64_t data64;
        uint8_t  Data[8];       //can
        uint8_t  DataFD[64];    //canfd
    };
} __attribute__((packed)) CAN_sMSG;

typedef struct {
    CAN_sMSG  msg[FT_SPE_MAX_MSG_COUNT];    //CAN_MSG => CAN_sMSG    
    unsigned int msgin;
} FT_SPE_CFG_CANMSG;

#define FT_sMsg_FILL(sMsg,pMsg) sMsg.uptime=(pMsg->uptime<<16)|(pMsg->miscUptime&0xFFFF); \
                                sMsg.MsgID = pMsg->MsgID; sMsg.port = pMsg->port;  \
                                sMsg.Data[0] = pMsg->Data[0];                     \
                                sMsg.Data[1] = pMsg->Data[1];                     \
                                sMsg.Data[2] = pMsg->Data[2];                     \
                                sMsg.Data[3] = pMsg->Data[3];                     \
                                sMsg.Data[4] = pMsg->Data[4];                     \
                                sMsg.Data[5] = pMsg->Data[5];                     \
                                sMsg.Data[6] = pMsg->Data[6];                     \
                                sMsg.Data[7] = pMsg->Data[7];       

//_2_ 处理CAN数据状态
typedef enum FT_SPE_EVENT_DATASTATE
{
    FT_SPE_EVENT_DATASTATE_NONE       = 0,      //没事件
    FT_SPE_EVENT_DATASTATE_FAIL       = 1,      //出错
    FT_SPE_EVENT_DATASTATE_HAPPEN     = 2,      //刚发生
    FT_SPE_EVENT_DATASTATE_GETMSG     = 3,      //发生中
    FT_SPE_EVENT_DATASTATE_TIMEOVER   = 4,      //超过10分钟
    FT_SPE_EVENT_DATASTATE_TIMEFINISH = 5,      //30秒倒计时到0
    FT_SPE_EVENT_DATASTATE_OVER       = 6,      //结束保存(后30秒到)
}FT_SPE_EVENT_DATASTATE_ENUM;
typedef struct {
    unsigned int ustate;            //the state ref FT_SPE_EVENT_DATASTATE
    uint64_t tstate;                //the time of state (unit:s)
    CAN_MSG * pcanmsg;              //the event correspond to collected can message buffer
    unsigned int start_index;       //can message buffer start index (happen)
    unsigned int end_index;         //can message buffer start index (happen)
    unsigned int cur_index;         //can message buffer current get index(save)
} FT_SPE_EVENT_DATA;


//处理事件数据保存文件: 
#define FEV_FILE_PATH       "/media/sdcard/fev/"        //spe event path
#define FEV_DATAFILE_PATH   "/media/sdcard/fev/tmp/"    //.gz current file and upload.data
#define FEV_GZFILE_PATH     "/media/sdcard/fev/data/"   //.gz up to tsp 200M (EventRecord and data files)
typedef struct {
#if defined(FT_SPE_GZ_FORMAT)
    gzFile gzfp;                            //the file of gz
#else
    FILE * gzfp;                            //the file of asc
#endif
    uint64_t switchmask;                    //the plat mask of event switch //0xF00F
    uint64_t condmask;                      //the condition of event happen
    uint64_t eventmask;                     //the plat mask of event happen
    uint64_t maskdeal;                      //the local id mask of event happen for deal
    uint64_t eventidmask;                   //the local id mask of event happen
    char fpath[COM_APP_MAX_PATH_LEN];       //FEV_DATAFILE_PATH (current gz)
    char gzname[COM_APP_MAX_PATH_LEN];      //*.gz (current gz)
    char gzOkName[COM_APP_MAX_PATH_LEN];    //gz file name (finish)  
    float lastTime;                         //time ms
    unsigned int precantime;                //(unit:10ms)from mcu
    unsigned int newid;                     //the newest id
    unsigned int data_second;               //happen get (30s) count
    unsigned int data_maxsecond;            //max second (10min) count
    uint64_t     limitsize;                 //200M
    unsigned int msgcnt;                    //add CAN_MSG count for limit 200m
    unsigned int filetotal;                 //gz file total           
    unsigned int filemax;                   //gz file max
    unsigned int fileseq;                   //1-65535
    unsigned int filenumber;                //0 - N
} FT_SPE_EVENT_FILE;

//_3_ 用http协议上传zip到平台的状态
typedef enum FT_SPE_EVENT_UPSTATE
{
    FT_SPE_EVENT_UPSTATE_INIT   = 0,
    FT_SPE_EVENT_UPSTATE_FAIL   = 1,
    FT_SPE_EVENT_UPSTATE_READY  = 2,
    FT_SPE_EVENT_UPSTATE_SEND   = 3,
    FT_SPE_EVENT_UPSTATE_FINISH = 4,
}FT_SPE_EVENT_UPSTATE_ENUM;
#define SPE_DATA_32K          (32 * 1024)
#define SPE_MAX_RESP_SIZE     (2 * 1024)
typedef struct {
    int upload_fd;                          //file fd
    unsigned int tupstate;                  //tick of state
    unsigned int upstate;                   //file up state
    unsigned int totalSize;                 //
    unsigned int curIdx;                    //
    unsigned int sumSize;                   //
    unsigned int retryCnt;                  //
} FT_SPE_EVENT_UPLOAD;

typedef struct
{
  unsigned int pathlen;//当前正在传输的文件名字的长度
  char filepath[COM_APP_MAX_PATH_LEN];//当前正在传输的文件名字
  unsigned int curIdx;//已经传输的包数
}FT_SPE_HTTPUP_INFO;

//压缩zip文件记录
#define FT_ZIP_PATH_COUNT       10
typedef struct {
    unsigned int file_size[FT_ZIP_PATH_COUNT];
    char file_name[FT_ZIP_PATH_COUNT][COM_APP_MAX_PATH_LEN];
    unsigned int path_in;
    unsigned int path_out;
    unsigned int path_count;
    unsigned int fileupload;                //gz file upload already
    unsigned int result;                    //0:ok   1:error
    unsigned char uri[COM_APP_MAX_PATH_LEN];
}FT_SPE_ZIP_FILE;

#define FT_EVENT_STATISTICS_COUNT   2
#define FT_EVENT_STATISTICS_SIZE    512
typedef struct {
    char statbuf[FT_EVENT_STATISTICS_COUNT][FT_EVENT_STATISTICS_SIZE];
    unsigned int stat_in;
    unsigned int stat_out;
    unsigned int path_count;
}FT_SPE_STATISTICS;

#define FT_SPE_MAX_UPZIP_RES_SIZE   (1 * 1024)
typedef struct FT_SPE_UPZIP_RESPONSE_TAG {
    int  len;
    char resp[FT_SPE_MAX_UPZIP_RES_SIZE];
}FT_SPE_UPZIP_RESPONSE;

#define FT_SPE_MAX_STATIS_RES_SIZE   (1 * 1024)
typedef struct FT_SPE_STATIS_RESPONSE_TAG {
    int  len;
    char resp[FT_SPE_MAX_STATIS_RES_SIZE];
}FT_SPE_STATIS_RESPONSE;


int ft_specific_event_init(INIT_PHASE phase);
void ft_specific_event_deal_main(void);
void ft_spe_net_wakeup(void);
void ft_spe_net_sleep(void);
uint64_t ft_specific_event_get_switch(void);
int ft_specific_event_set_switch(const unsigned char * data, int len);
#else
#define ft_specific_event_init(PHASE)   0
#define ft_specific_event_deal_main()
#define ft_specific_event_get_switch()  0
#define ft_specific_event_set_switch(data,len)
#endif  //FT_SPE_CARTYPE_IS_VALID
void ft_specific_set_cartype(unsigned char type);

#endif  //__FOTON_SPE_EVENT_H__