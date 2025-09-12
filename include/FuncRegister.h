/**************************************************************************************************************************
* File Name: FuncRegister
***************************************************************************************************************************
* Project/Product: DiagnosticRuntime
* Title: FuncRegister
* Author:  yukai.wang
***************************************************************************************************************************
* Description:
* 远程诊断项目——librds.so接口注册
***************************************************************************************************************************
* Limitations: 仅用于项目中
***************************************************************************************************************************
* Revision History:
*  Version      Date      Modifier              Description
* --------- ----------- ------------  ------------------------------------------------------------------------------------
* --------- ----------- ------------  ------------------------------------------------------------------------------------
* 1.0.0.0    2025/09/08  
***************************************************************************************************************************/

#ifndef RDS_TBOX_FUNC_REGISTER
#define RDS_TBOX_FUNC_REGISTER

#if defined(_MSC_VER) || defined(WIN64) || defined(WIN32)
#	define RDSAPI  __declspec(dllexport) 
#	define RDSCALL  __stdcall
#else
#	define RDSAPI  __attribute__((visibility("default")))
#	define RDSCALL  
#endif

enum RDS_STATE_T {
	RDS_OK = 0,		//成功
	RDS_FAIL = 1	//失败
};

enum RDS_MODE_CMD {
	RDS_IDLE_MODE_ENTER_CMD = 0,          //车辆的状态为空闲模式
	RDS_OTA_MODE_ENTER_CMD = 1,           //车辆的状态为 OTA 模式
	RDS_DIAG_MODE_ENTER_CMD = 2,          //车辆的状态为远程诊断模式
	RDS_UNKNOWN_MODE_CMD = -1             //车辆的状态为未知模式
};

enum RDS_IGN_STATUS
{
	RDS_IGN_OFF = 0,                      //IGOFF
	RDS_IGN_ON = 1,                       //IGON
	RDS_IGN_UNKNOWN = -1                 //状态未知
};

enum RDS_VSTATUS_TYPE {
	RDS_VSTATUS_TYPE_VSPEED = 1,           //蓄电池电量
	RDS_VSTATUS_TYPE_GEAR = 2,             //车速
	RDS_VSTATUS_TYPE_ENGINE_STATUS = 3,    //引擎运转状态
	RDS_VSTATUS_TYPE_EPBLOCK = 4,          //驻车
	RDS_VSTATUS_TYPE_SOC = 5,              //EPB锁
	RDS_VSTATUS_TYPE_SOC_VOLTAGE = 6,      //电压
	RDS_VSTATUS_TYPE_CHARGE_STATE = 7     //充电状态
};

typedef struct {
	enum RDS_VSTATUS_TYPE type;                //参数类型
	union
	{
		int vspeed;						  //车速（km/h），对应信号VBUS_VCU4_N_VehicleSpeed
		
		char gear;                        //档位，对应信号VBUS_VCU4_St_Gears  
										  //0x0：N
										  //0x1：D
										  //0x2：R
										  //其他：0xFF
																			  
		char engine_status;	              //引擎状态，对应信号VBUS_VCU12_HVConnect_Sta
										  //0x0:N
										  //0x1:Y
		
		int epblock;			          //EPB工作状态 true-拉起，false-未拉起
		                                  //对应信号ParkingBrakeSwitch
										  //0x0：false----0x1：true，其他信号值均为false
										  
		int soc;				       	  //电池电量（%）
		                                  //对应信号VBUS_VCU5_N_SOC
		
		int soc_voltage;	           	  //电池电压（V）
										  //对应信号VBUS_VCU5_N_DCVoltage
		
		int charge_state;		          //充电状态  true-充电中，false-未充电
										  //对应信号TBOX_OTA_condition_VehicleCharge
										  //0x0：false----0x1：true, 其他信号值均为false
	} u;
} RDS_VSTATUS_T;

typedef struct RDS_FUNC_T
{
	//注册接口定义
	//获取VIN,char*在接口外部分配空间,固定size为17
	enum RDS_STATE_T(*esync_get_vin)(char* vin);
	//获取TBOX模式，请求参数在外部分配空间
	enum RDS_STATE_T(*esync_get_tbox_mode)(enum RDS_MODE_CMD* cmd);
	//设置TBOX模式
	enum RDS_STATE_T(*esync_set_tbox_mode)(enum RDS_MODE_CMD cmd);
	//获取IGN状态，请求参数在外部分配空间
	enum RDS_STATE_T(*esync_get_ignstatus)(enum RDS_IGN_STATUS* ign);
	//获取车辆信号一次只获取一个值，请求参数在外部分配空间
	enum RDS_STATE_T(*esync_get_vehicle_status)(RDS_VSTATUS_T* vstatus);
}RDS_FUNC_T;


/////////////////////////////////////////////////////////////////////////
// [Function Name]:rds_tbox_func_cb_register
// [Description]: TBOX功能回调函数注册接口
// [Param]: func [输入参数] 接口实现的函数指针结构体
// [RETURN]:RDS_STATE_T
// [DETAIL]:此接口阻塞执行，请单独开辟线程执行此接口
/////////////////////////////////////////////////////////////////////////
RDSAPI enum RDS_STATE_T RDSCALL rds_tbox_func_cb_register(RDS_FUNC_T* func);

#endif //RDS_TBOX_FUNC_REGISTER