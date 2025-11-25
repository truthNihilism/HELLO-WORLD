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
	RDS_OK = 0,		                       //成功
	RDS_FAIL = 1	                       //失败
};

enum RDS_MODE_CMD {
	RDS_IDLE_MODE_ENTER_CMD = 0,           //车辆的状态为空闲模式
	RDS_OTA_MODE_ENTER_CMD = 1,            //车辆的状态为 OTA 模式
	RDS_DIAG_MODE_ENTER_CMD = 2,           //车辆的状态为远程诊断模式
	RDS_UNKNOWN_MODE_CMD = -1              //车辆的状态为未知模式
};

enum RDS_IGN_STATUS
{
	RDS_IGN_OFF = 0,                       //IGOFF
	RDS_IGN_ON = 1,                        //IGON
	RDS_IGN_UNKNOWN = -1                   //状态未知
};

enum RDS_VSTATUS_TYPE {
	RDS_VSTATUS_TYPE_VSPEED = 1,           //蓄电池电量
	RDS_VSTATUS_TYPE_GEAR = 2,             //车速
	RDS_VSTATUS_TYPE_ENGINE_STATUS = 3,    //引擎运转状态
	RDS_VSTATUS_TYPE_EPBLOCK = 4,          //驻车
	RDS_VSTATUS_TYPE_SOC = 5,              //EPB锁
	RDS_VSTATUS_TYPE_SOC_VOLTAGE = 6,      //电压
	RDS_VSTATUS_TYPE_CHARGE_STATE = 7      //充电状态
};

typedef struct {
	enum RDS_VSTATUS_TYPE type;            //参数类型
	union
	{
		int vspeed;						   //车速（km/h）
		char gear;                         //档位
		char engine_status;	               //引擎状态
		int epblock;			           //EPB工作状态 true-拉起，false-未拉起
		int soc;				       	   //电池电量（%）
		int soc_voltage;	           	   //电池电压（V）
		int charge_state;		           //充电状态  true-充电中，false-未充电
	} u;
} RDS_VSTATUS_T;

//远程诊断结果
enum RDS_DSTATUS_T {
	RDS_DSTATUS_TYPE_IDLE = 0,             //空闲状态
	RDS_DSTATUS_TYPE_DIAGNOSTING = 1,      //诊断中
	RDS_DSTATUS_TYPE_SUCCESS = 2,          //诊断成功
	RDS_DSTATUS_TYPE_FAIL = 3              //诊断失败
};

//远程诊断结果，每种枚举代表一种固定文字
enum RDS_INFO {
	RDS_INFO_0 = 0,                        //文言0：xxxxxxxxx
	RDS_INFO_1 = 1,                        //文言1：xxxxxxxxx
	RDS_INFO_2 = 2,                        //文言2：xxxxxxxxx
	RDS_INFO_3 = 3                         //文言3：xxxxxxxxx
};

//远程诊断授权结果
enum RDS_AUTH_RES {
	RDS_AUTH_REFUSE = 0,                   //用户点击拒绝
	RDS_AUTH_AGREE = 1                     //用户点击同意
};

typedef void(*SYNC_RECV_CALLBACK_HANDLER)(
	enum RDS_AUTH_RES type);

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

	//车机交互相关接口
	//远程诊断授权请求
	enum RDS_STATE_T(*esync_send_rds_auth_req)();
	//远程诊断结果
	enum RDS_STATE_T(*esync_send_rds_result)(enum RDS_DSTATUS_T dstatus);
	//信息展示（预留，暂不使用）
	enum RDS_STATE_T(*esync_send_rds_information)(enum RDS_INFO rdsinfo);
	//直接返回信号值，任何读取情况返回0
	int(*esync_recv_rds_auth_result)();
	
}RDS_FUNC_T;


/////////////////////////////////////////////////////////////////////////
// [Function Name]:rds_tbox_func_cb_register
// [Description]: TBOX功能回调函数注册接口
// [Param]: func [输入参数] 接口实现的函数指针结构体
// [RETURN]:RDS_STATE_T
// [DETAIL]:此接口阻塞执行，请单独开辟线程执行此接口
/////////////////////////////////////////////////////////////////////////
RDSAPI enum RDS_STATE_T RDSCALL rds_tbox_func_cb_register(RDS_FUNC_T* func);

/////////////////////////////////////////////////////////////////////////
// [Function Name]:get_rds_version
// [Description]: 获取远程诊断版本号
// [Param]: func [输入参数] 无
// [RETURN]:const char* 直接返回版本号字符串，版本号以Hr开头，其他情况均为异常
// [DETAIL]:
/////////////////////////////////////////////////////////////////////////
RDSAPI const char* RDSCALL get_rds_version();

#endif //RDS_TBOX_FUNC_REGISTER