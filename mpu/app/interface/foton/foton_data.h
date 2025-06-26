#ifndef __FOTON_DATA_H__
#define __FOTON_DATA_H__

#define FT_MAX_PACK_CELL    800
#define FT_MAX_PACK_TEMP    800
#define FT_MAX_FUEL_TEMP    200
#define FT_MAX_FUEL_INFO    16
#define FT_MAX_VEHI_INFO    FT_VINF_MAX
#define FT_MAX_WARN_INFO    32
#define FT_MAX_MOTOR_INFO   FT_MINF_MAX
#define FT_MAX_ENGIN_INFO   4
#define FT_MAX_EXTR_INFO    16
#define FT_MAX_MOTOR        4		
#define FT_BIGDATA_MAX_WARN_INFO 512
#define FT_MAX_AEBS_DWARN_INFO   FT_AEINF_MAX
#define FT_CUSTOM_MAX_WARN_INFO 64
#define FT_MAX_CHAREPORT_INFO   32
#define FT_MAX_COLD_INFO    16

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
#define FT_VINF_BAT_REMAIN_ENERGY    0x0f	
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
#define FT_VINF_VCU_FAULT_LEVEL				0x27		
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

#define FT_VINF_RIGHT_LIGHT_STATE           0x3D    //��ת��״̬
#define FT_VINF_LEFT_LIGHT_STATE            0x3E    //��ת��״̬
#define FT_VINF_CAUTION_LIGHT_STATE         0x3F    //��ʾ��״̬
#define FT_VINF_DRIVER_DOOR_LOCK_STATE      0x40    //˾������״̬
#define FT_VINF_RIGHT_REAR_DOOR_STATE       0x41    //�Һ��濪��״̬
#define FT_VINF_LEFT_REAR_DOOR_STATE        0x42    //����ſ���״̬
#define FT_VINF_KEY_POSITION_STATE          0x43    //Կ��λ��
#define FT_VINF_BCM_HAND_RESP_RESULT        0x44    //���ֽ��
/*    long range control end    */

#define FT_VINF_HANDBRAKE                   0x45
#define FT_VINF_DOOROPENSW                  0x46    //��������
#define FT_VINF_CAR_SPEED_BY_ABS            0x47

#define FT_VINF_RIGHT_FRONT_DOOR_STATE      0x49    //��ǰ�ſ���״̬
#define FT_VINF_LEFT_FRONT_DOOR_STATE       0x50    //��ǰ�ſ���״̬

#define FT_VINF_SPEED_ICM                   0x51    //speed from ICM usr EVB2
#define FT_VING_ODO_ICM                     0x52    //odo from ICM user EVB2

#define FT_VINF_ACCM_CMPSROPVOL              0x53    //�յ�ѹ����������ѹ
#define FT_VINF_ACCM_CMPSROPRNT              0x54    //�յ�ѹ������������
#define FT_VINF_ACCM_CMPSRSTS                0x55    //�յ�ѹ��������״̬
#define FT_VINF_VCU_VEHWEIGHT                0x56    //VCU��⳵��ģʽ 0x212
#define FT_VINF_ECC_COMP_REQ                0x57    //��������
#define FT_VINF_VECC_WPTC_REQ               0x58    //��������
#define FT_VINF_BMS_TOTAL_CHG_PWR           0x59    //����ۻ�������
#define FT_VINF_BMS_TOTAL_DISCHG_PWR        0x5A    //����ۻ��ŵ����
#define FT_VINF_VCU_INSTANT_CONSUMED_POWER  0x5B    //˲ʱ���
/* OTA 升级前置条件信号 */
#define FT_VINF_OTA_VehicleSpeed            0x5C //车速
#define FT_VINF_OTA_HVConnect               0x5D //高压连接状态
#define FT_VINF_OTA_ParkingBrakeSwitch      0x5E //手刹状态
#define FT_VINF_MAX      FT_VINF_OTA_ParkingBrakeSwitch + 1   //FT_VING_ODO_ICM + 1

/* motor information index */
#define FT_MINF_STATE       0x00
#define FT_MINF_MCUTMP      0x01		
#define FT_MINF_SPEED       0x02
#define FT_MINF_TORQUE      0x03
#define FT_MINF_MOTTMP      0x04			
#define FT_MINF_VOLTAGE     0x05		
#define FT_MINF_CURRENT     0x06			
#define FT_MINF_POWER     	0x07			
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

#define FT_FCINF_MAX        FT_FCINF_TOTAL + 1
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
#define FT_AEINF_AEBS_ST				0x00	        //AEBS״̬
#define FT_AEINF_AEBS_ENABLE_ST			0x01	        //AEBSʹ�ܿ���״̬	
#define FT_AEINF_FRONT_CAR_SPEED		0x02	        //ǰ������	
#define FT_AEINF_FRONT_CAR_DIST			0x03	        //ǰ������	
#define FT_AEINF_YELLOW_ALARM			0x04	        //��ɫ����	
#define FT_AEINF_TROU_CODE_1			0x05	        //Diagnostic Trouble Code	
#define FT_AEINF_LDW_ENABLE				0x06	        //LDWSʹ���ź�	
#define FT_AEINF_R_SIDE_ALARM			0x07	        // ��ƫ����	
#define FT_AEINF_L_SIDE_ALARM			0x08	        //��ƫ����	
#define FT_AEINF_R_LANE			        0x09	        //�Ҳ೵����	
#define FT_AEINF_L_LANE				    0x0a	        //��೵����	
#define FT_AEINF_LDW_EBABLE_ST			0x0b	        //LDWSʹ��״̬	
#define FT_AEINF_LDW_SYS_ST				0x0c	        //LDWSϵͳ״̬	
#define FT_AEINF_YELLOW_F				0x0d	        //Amber warning lamp statusLDWS��ɫ����	
#define FT_AEINF_TROU_CODE_2			0x0e	        //Diagnostic Trouble Code	
#define FT_AEINF_DEC_REQ_1				0x0f	        //���ٶ�����1
#define FT_AEINF_EBI_1				    0x10	        //EBIģʽ1	
#define FT_AEINF_XBR_PIOR_1				0x11	        //XBR���ȼ�1	
#define FT_AEINF_XBR_CTRL_1				0x12	        //XBR����ģʽ1	
#define FT_AEINF_DEC_REQ_2				0x13	        //���ٶ�����2	
#define FT_AEINF_EBI_2				    0x14	        //EBIģʽ2	
#define FT_AEINF_XBR_PIOR_2				0x15	        //XBR���ȼ�2	
#define FT_AEINF_XBR_CTRL_2				0x16	        //XBR����ģʽ2	
#define FT_AEINF_SEC		    		0x17	        //The seconds 	
#define FT_AEINF_MIN				    0x18	        //The minutes 	
#define FT_AEINF_HOUR				    0x19	        //The hour 	
#define FT_AEINF_MON				    0x1a	        //The month	
#define FT_AEINF_DAY				    0x1b	        //The day 	
#define FT_AEINF_YEAR				    0x1c	        //The year 	
#define FT_AEINF_MIN_OFFSET				0x1d	        //The minute component of the offset between the UTC time and date and a local time zone time and date.	
#define FT_AEINF_HOUR_OFFSET			0x1e	        //The hour component of the offset between the UTC (Universal Time Coordinate) time and date and a local time zone time	
#define FT_AEINF_AEBS_ACTIVE_ST			0x1f	        //ABS����״̬	
#define FT_AEINF_BRAKE_ST				0x20	        //�ƶ�̤��λ��	
#define FT_AEINF_AEBS_FO				0x21	        //Signal which indicates whether an ABS system is fully operational or whether its functionality is reduced by a defect or by	
#define FT_AEINF_TROU_CODE_3			0x22	        //Diagnostic Trouble Code	
#define FT_AEINF_CURSE_OUT_1			0x23	        //Ѳ���˳�����1	
#define FT_AEINF_CURSE_OUT_2			0x24	        //Ѳ���˳�����2	
#define FT_AEINF_F_AXLE_SPEED 			0x25	        //ǰ���ٶ�	
#define FT_AEINF_RSpeed_F_Axle_LW 		0x26	        //ǰ����������ٶ�	
#define FT_AEINF_RSpeed_F_Axle_RW		0x27	        //ǰ����������ٶ�	
#define FT_AEINF_RSpeed_R_Axle_LW_1		0x28	        //������������ٶ�1	
#define FT_AEINF_RSpeed_R_Axle_RW_1		0x29	        //������������ٶ�1	
#define FT_AEINF_RSpeed_R_Axle_LW_2		0x2a	        //������������ٶ�2	
#define FT_AEINF_RSpeed_R_Axle_RW_2		0x2b	        //������������ٶ�2	
#define FT_AEINF_PRESS_F_Axle_LW		0x2c	        //ǰ��������ѹ	
#define FT_AEINF_PRESS_F_Axle_RW		0x2d	        //ǰ��������ѹ	
#define FT_AEINF_PRESS_1_Axle_LW		0x2e	        //��1������ѹ	
#define FT_AEINF_PRESS_1_Axle_RW		0x2f	        //��1������ѹ	
#define FT_AEINF_PRESS_2_Axle_LW		0x30	        //��2������ѹ	
#define FT_AEINF_PRESS_2_Axle_RW		0x31	        //.��2������ѹ	
#define FT_AEINF_PRESS_3_Axle_LW		0x32	        //��3������ѹ	
#define FT_AEINF_PRESS_3_Axle_RW		0x33	        //��3������ѹ	
#define FT_AEINF_XBR_SYS_ST				0x34	        //XBRϵͳ״̬	
#define FT_AEINF_XBR_CTRL_3				0x35	        //XBR����ģʽ3	
#define FT_AEINF_XBR_ACCLE_LIMIT		0x36	        //XBR���ٶ�����	
#define FT_AEINF_PARK_BRAKE_LAMP		0x37	        //פ���ƶ�ָʾ��	
#define FT_AEINF_WB_SPEED				0x38	        //Speed of the vehicle as calculated from wheel or tailshaft speed.����	
#define FT_AEINF_BRAKE_SWITCH 			0x39	        //��ɲ	
#define FT_AEINF_TG_Speed				0x3a	        //"Speed of the vehicle registered by the tachograph.����	
#define FT_AEINF_ESP1				    0x3b	        //ESP״̬1	
#define FT_AEINF_ESP2				    0x3c	        //ESP״̬2	
#define FT_AEINF_SteerWheelAngle		0x3d	        //������ת��	
#define FT_AEINF_YawRate 				0x3e	        //��ڽ��ٶ�	
#define FT_AEINF_LateralAccele 			0x3f	        //������ٶ�	
#define FT_AEINF_LongAccele 	        0x40	        //������ٶ�	
#define FT_AEINF_EngTorqueMode 			0x41	        //.������Ť��ģʽ	
#define FT_AEINF_DrvPercentTorque 		0x42	        //��ʻԱ����Ť�ذٷֱ�	
#define FT_AEINF_EngSpeed				0x43	        //������ת��	
#define FT_AEINF_SRCOfEngCtrl 			0x44	        //������������Դ	
#define FT_AEINF_Accel_PedalPos1		0x45	        //����̤��	
#define FT_AEINF_Vehicle_Weight 		0x46	        //��������	
#define FT_AEINF_TurnLightSW			0x47	        //ת��ƿ���	
#define FT_AEINF_HazardSw				0x48	        //Σ�ձ����ƿ���	
#define FT_AEINF_CurrentGear 			0x49	        //��ǰ��λ	
#define FT_AEINF_ReverseSw				0x4a	        //�����䵹������	
#define FT_AEINF_WiperSw_ST				0x4b	        //��ο���״̬	
#define FT_AEINF_LOWBeamST				0x4c	        //��������״̬	
#define FT_AEINF_HighbeamST				0x4d	        //Զ������״̬	
#define FT_AEINF_SYS_CUR_ST				0x4e	        //ϵͳ��ǰ״̬	
#define FT_AEINF_LDW_ENABLE_ST			0x4f	        //LDWS���ܿ���״̬	
#define FT_AEINF_LD_R_SIDE				0x50	        //����������ƫ�복��	
#define FT_AEINF_LD_L_SIDE				0x51	        //����������ƫ�복��	
#define FT_AEINF_MDIST_F				0x52	        //ǰ����ҪĿ�����	
#define FT_AEINF_MREL_SPEED_F			0x53	        //ǰ����ҪĿ������ٶ�	
#define FT_AEINF_LDW_LAMP				0x54	        //LDW���ϵ�	
#define FT_AEINF_FCW_LAMP				0x55	        //FCW���ϵ�	
#define FT_AEINF_Trail_ABS_FO		    0x60	        //�ҳ�ABS����״̬	
#define FT_AEINF_Trail_ABS_CON_ST		0x61            //�ҳ�ABS����״̬
#define FT_AEINF_Trail_CON_ST		    0x62           //�ҳ�����״̬
#define FT_AEINF_Trail_FAN_SW		    0x63           //Զ���⿪��
#define FT_AEINF_Trail_ReverseSw_ST		0x64           //��������״̬
#define FT_AEINF_Trail_AEBS_ENABLE_ST	0x65	        //AEBSʹ�ܿ���״̬	

/*���ڳ����Ϣ�ɼ�   */
#define FT_DATA_BMS_SINGLE_CHE_PWD   	0x7e	    	//�ѳ������(����)
#define FT_DATA_VBUS_VCU_CRUISESPEED	0x7f	    	//Ѳ��Ŀ�공��
#define FT_DATA_REMAIN_CHARGE_TIME		0x80			//ʣ����ʱ��
#define FT_DATA_REMAIN_RUN_MILA			0x81			//ʣ�����ʻ���
#define FT_DATA_ENERGY_PER_100KM	    0x82			//�ٹ�����

#define FT_DATA_HYDROGEN_SOC            0x83            /* ����SOC */
#define FT_DATA_FC_RUNNING_POWER        0x84            /* ȼ�ϵ�ع��� */
#define FT_DATA_FC_SETTING_POWER        0x85            /* ȼ�ϵ��Ŀ�깦�� */
#define FT_DATA_FC_WORKST_CODE          0x86            /* ȼ�ϵ�ع���״̬�� */
#define FT_DATA_FC_FAULT_RANK           0x87            /* ȼ�ϵ�ع��ϵȼ� */
#define FT_DATA_FC_NP_INS_RESISTANCE    0x88            /* ������ظ�����GND��Ե����, Negative Pole Insulation Resistance */

#define FT_DATA_PWR_BAT_HEALTH_STATE    0x89            /* ������ؽ���״̬ SOH */
#define FT_DATA_ENERGY_REGEN_RANK       0x8a            /* �ƶ��������յ�λ Energy Regeneration Rank */
#define FT_DATA_EBI_SWITCH_STATE        0x8b            /* EBI����״̬ EBI Switch */
#define FT_DATA_ENERGY_REGEN_STATE      0x8c            /* �������ձ�־λ Energy Regeneration State */
#define FT_DATA_PB_MAX_AVAIL_ENERGY     0x8d            /* �������ϵͳ���������� Power Battery Max Available Energy */
#define FT_DATA_VBUS_VCU_ST_CRUISE      0x8e            /* Ѳ��״̬ */
#define FT_DATA_VBUS_VCU_ST_CHARGERLINE 0x8f            /* ���������״̬ */

//FT_SPE_CARTYPE_IS_VALID
//cartype[6]:Ƥ��:P0038:GD0xx ft_inf->aebs_dwarn[]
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
//#define FT_EC_EAS_ACCM_CmpsrSts_car6              //[G1034] 0x381 Motorola LsB 40 2 <<FOTON_P203EV_CAN_Matrix_TBOX_20241010����TBOX�����ض��������ݲɼ����������֣�.xlsx>>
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
#define FT_EC_BMS_230_HV_OFF_REQ_car6      0xDA     //0x230 Motorola MSB 61 1 [0|1] <<FOTON_M4-L_Matrix_J1939_Tbox_V1.7_�춯_202401011.xlsx>>
//cartype[0]:�Ῠ:P038:GD0xx ft_inf->aebs_dwarn[]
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
#define FT_EC_BMS_230_HV_OFF_REQ_car0      0xDA     //FOTON_M4-L_Matrix_J1939_Tbox_V1.7_�춯_202401011.xlsx
#define FT_EC_VBUS_VCU4_St_BrakeSta         0xDB    //FOTON_M4L_T-BOX_CAN_V3.4���綯����_20241010.xlsx
#define FT_EC_EHB_N_BrakePedalPosition      0xDC    //FOTON_M4L_T-BOX_CAN_V3.4���綯����_20241010.xlsx
#define FT_EC_EPB_BraSwitch                 0xDD    //FOTON_M4L_T-BOX_CAN_V3.4���綯����_20241010.xlsx
#define FT_EC_ParkBtSwitch                  0xDE    //FOTON_M4L_T-BOX_CAN_V3.4���綯����_20241010.xlsx
#define FT_EC_ABS_ESP_VehicleSpeedVSOSig    0xDF    //0x331 Motorola LSB 43 13 (0.05625,0)[0,260] <<V1?K1?EVC3�ƶ�����ź�20241021.xlsx>>
#define FT_EC_BUS_VCU11_St_BrakSwitchSts    0xE0    //0X127 Motorola LSB 12 2 (1,0)[0,3] <<V1?K1?EVC3�ƶ�����ź�20241021.xlsx>>
#define FT_EC_BrakePedalStatus              0xE1    //0X279 Motorola LSB 37 2 (1,0)[0,3] <<V1?K1?EVC3�ƶ�����ź�20241021.xlsx>>
#define FT_EC_ParkBrake                     0xE2    //0X431 Motorola LSB 0 1 (1,0)[0,1] <<V1?K1?EVC3�ƶ�����ź�20241021.xlsx>>
#define FT_EC_EPBSwitchState                0xE3    //0X320 Motorola LSB 4 2 (1,0)[0,3] <<V1?K1?EVC3�ƶ�����ź�20241021.xlsx>>
#define FT_EC_AEB_ACC_StatusDecelerationRequest 0xE4    //0X286 Motorola LSB 22 2 (1,0)[0,3] <<V1?K1?EVC3�ƶ�����ź�20241021.xlsx>>
#define FT_EC_BR1_N_VehicleSpeed            0xE5    //0X130 Motorola LSB 40 15 (0.01,0)[0|372.66] <<04_FOTON_P4_ALL_Matrix_CAN_V1.1_20241010_TBOX�����ѷ�������WCM&�ض��������ݲɼ�.xlsx>>
#define FT_EC_EMS5_St_Bpedal                0xE6    //0X125 Motorola LSB 24 1 (1,0)[0,1] <<04_FOTON_P4_ALL_Matrix_CAN_V1.1_20241010_TBOX�����ѷ�������WCM&�ض��������ݲɼ�.xlsx>>
#define FT_EC_EHB1_BrkPelPosAct             0xE7    //0X131 Motorola LSB 40 10 (1,0)[0,3] <<FOTON_P203EV_CAN_Matrix_TBOX_20241010����TBOX�����ض��������ݲɼ����������֣�.xlsx>>
#define FT_EC_VBUS_VCU11_St_BrakSwitchSts   0xE8    //0X127 Motorola LSB 12 2 (1,0)[0,3] <<FOTON_P203EV_CAN_Matrix_TBOX_20241010����TBOX�����ض��������ݲɼ����������֣�.xlsx>>
#define FT_EC_EPB1_St_PBrakeSwInfo          0xE9    //0X436 Motorola LSB 17 2 (1,0)[0,3] <<04_FOTON_P4_ALL_Matrix_CAN_V1.1_20241010_TBOX�����ѷ�������WCM&�ض��������ݲɼ�.xlsx>>
#define FT_EC_ICM1_N_Handbrake              0xEA    //0X470 Motorola LSB 58 1 (1,0)[0,1] <<04_FOTON_P4_ALL_Matrix_CAN_V1.1_20241010_TBOX�����ѷ�������WCM&�ض��������ݲɼ�.xlsx>>
#define FT_EC_FRS1_N_AEBTgtDeceleration     0xEB    //0X320 Motorola LSB 30 10 (0.05,-16)[-16|16] <<04_FOTON_P4_ALL_Matrix_CAN_V1.1_20241010_TBOX�����ѷ�������WCM&�ض��������ݲɼ�.xlsx>>
#define FT_EC_FRS3_N_ACCTgtAcceleration     0xEC    //0X320 Motorola LSB 16 8 (0.05,-7)[-7,5.75] <<04_FOTON_P4_ALL_Matrix_CAN_V1.1_20241010_TBOX�����ѷ�������WCM&�ض��������ݲɼ�.xlsx>>
#define FT_AEINF_MAX                        (FT_EC_FRS3_N_ACCTgtAcceleration + 1) //FT_DATA_PB_MAX_AVAIL_ENERGY

//Զ�ر仯�ϱ�
#define FT_CTRL_CHAREPORT_BATTHEART_ACTIST 0x01   //ԤԼ���ȹ�������״̬
#define FT_CTRL_CHAREPORT_BATTHEART_ST     0x02   //������ؼ���״̬
#define FT_CTRL_CHAREPORT_CANACTIVE_STOPST 0x03   //����CAN�����ֹͣ�ź�
#define FT_CTRL_VCU_DEFROST_STA            0x04   //��˪״̬
#define FT_CTRL_VCU_OPERATE_STA            0x05   //�������״̬
#define FT_CTRL_VCU_COOLANDHEAT_STA        0x06   //�����������״̬
#define FT_CTRL_VCU_STANDBY_STA            0x07   //����״̬
#define FT_CTRL_VCU_FLT_STA                0x08   //����״̬
#define FT_CTRL_PEPS_POWERMODE             0x09   //��Դ��λ�ź�
#define FT_CTRL_VCU_REMOTE_HV              0x0a   //Զ�̸�ѹ״̬
#define FT_CTRL_VBUS_CHARGE_KEEPWARM_STA   0x0b   //��籣�¹��ܿ���״̬ tsp����vbus����
#define FT_CTRL_IC_TIMEHEAT_SW             0x0c   //��ʱ���ȹ������ÿ��� IC����
#define FT_CTRL_DoorSt_FL                  0x0d   //��ǰ��״̬
#define FT_CTRL_DoorSt_FR                  0x0e   //��ǰ��״̬
#define FT_CTRL_MechKey_St                 0x0f   //��е�������ź�״̬
#define FT_CTRL_PostionLight_St            0x10   //С��״̬
#define FT_CTRL_VBUS_CHARGING_KEEPWARM_STA 0x11   //������س�籣��״̬
#define FT_CTRL_MAX         (FT_CTRL_VBUS_CHARGING_KEEPWARM_STA + 1)

//Զ�ش���
#define FT_CTRL_PEPS_HAND_RESP_RESULT      0x01   //����״̬����
#define FT_CTRL_VCU_DOOR_STA               0x03   //��������
#define FT_CTRL_VCU_PARKINGBRAKE_SWITCH    0x04   //��ɲ����
#define FT_CTRL_VCU_VBUS_ST_GEARS          0x05   //��λ״̬
#define FT_CTRL_VCU_ACCELPEDAL_POS         0x06   //���ſ���
#define FT_CTRL_VCU_SEC_ALARM              0x07   //�������״̬
#define FT_CTRL_VCU_TEMP_VAL               0x08   //�趨�¶�ֵ
#define FT_CTRL_VCU_TEMP_INVAL             0x09   //�����¶�(THF)ֵ

#define FT_CTRL_COLD_MAX         (FT_CTRL_VCU_TEMP_INVAL + 1)

/* battery information index */
#define FT_BINF_BATTSIGUNBALANCE     0x3fe
#define FT_BINF_CURRENT     0x3ff
#define FT_TOTAL_CELLS      0x000   //GF000
#define FT_TOTAL_TEMPS      0x001   //GF001

/* FOTON data type */
#define FT_DATA_VEHIINFO    0x01  //G1
#define FT_DATA_MOTORINFO   0x02
#define FT_DATA_ENGINEINFO  0x04
#define FT_DATA_LOCATION    0x05
#define FT_DATA_EXTREMA     0x06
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


#define FT_DATA_CHAREPORT   0x01 //Զ�ر仯�ϱ��ź�
#define FT_DATA_COLDEPORT   0x02 //�����ź�


#define FT_CANDATA_REPORT_MSGID  0x8103  //CAN���ݲɼ��ϱ� --����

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
    FT_ADAPT_CELLS = 0,
    FT_ADAPT_TEMPS,
    FT_ADAPT_MAX,
};


/* battery information structure */
typedef struct
{
    int voltage;
    int current;
    int cell[FT_MAX_PACK_CELL];
    int temp[FT_MAX_PACK_TEMP];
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
    ft_motor_t motor[FT_MAX_MOTOR];
    uint32_t   motor_cnt;
    ft_fuelcell_t fuelcell;
    ft_engin_t engin;
    ft_batt_t  batt;
    int warn[4][FT_MAX_WARN_INFO];
    int extr[FT_MAX_EXTR_INFO];
    int warntrig;
    int warntest;
    ft_adapt_t adapter[FT_ADAPT_MAX];   // [0]:cell_cnt; [1]:temp_cnt
    int bigdata_warn[4][FT_BIGDATA_MAX_WARN_INFO];
    int aebs_dwarn[FT_MAX_AEBS_DWARN_INFO];
    int warn_custom[3 * 4][FT_CUSTOM_MAX_WARN_INFO];   /* custom warnings of rechargeable system OR electric motor OR power engine OR other subsystems */
    int trigger_info[FT_MAX_CHAREPORT_INFO]; //Զ�ر仯�ϱ�
    int cold_info[FT_MAX_COLD_INFO];         //����
   struct _ft_info_t *next;
} ft_info_t;


typedef struct 
{
	uint8_t  block_id;          //���ID
	uint16_t bitmap_sig_bit;    //λͼ�ź�λ
	uint8_t  bitmap_info;       //λͼ��Ϣ
	uint16_t candata_info_len;  //CANDATA��Ϣ����
    uint8_t  battheat_actist;   //ԤԼ���ȹ�������״̬
    uint8_t  battheat_st;       //������ؼ���״̬
    uint8_t  canactive_stopst;  //����CAN�����ֹͣ�ź�
}__attribute__ ((packed))candata_block_info_t; //һ�����ݿ����Ϣ

typedef struct 
{
	uint8_t data_group_snum;    //����������
	uint8_t data_block_num;     //���ݿ������
	candata_block_info_t data_block_info; //���ݿ����Ϣ
}__attribute__ ((packed))candata_group_info_t; //һ�����������Ϣ

typedef struct 
{
	uint16_t pkg_total_snum; //�������
	uint16_t pkg_num;        //�����
	uint8_t data_group_total_num; //�������������
	candata_group_info_t data_group_info; //���������Ϣ
}__attribute__ ((packed))candata_change_report_t; //һ��CANDATA�ɼ��������Ϣ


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
#endif

