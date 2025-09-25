#ifndef __LCCTRL_SM_H__
#define __LCCTRL_SM_H__

#include <sys/times.h>
#include "init.h"
#include "init_038.h"
#include "lcctrl.h"
#include "stdint.h"
#include "lcctrl_can.h"
#include "time.h"

#define CTRL_AUTH_PASSWORD_LENGTH          5

/* Wake-up vehicle status definition, modified according to different customer needs */
typedef enum
{
    CTRL_WKUPVEHI_ST_NO = 0,
    CTRL_WKUPVEHI_ST_ING,
    CTRL_WKUPVEHI_ST_OK,
    //CTRL_WKUPVEHI_ST_FAIL,
} wakeup_vehi_st_t;

/* Definition of Security Authentication Status, Modified according to Different Customer Requirements */
typedef enum
{
    CTRL_SECAUTH_ST_NO = 0,
    CTRL_SECAUTH_ST_ING,
    CTRL_SECAUTH_ST_OK,
    CTRL_SECAUTH_ST_FAIL,
} security_auth_st_t;

typedef struct
{
    uint8_t ctrl_rst;                                //control result
    uint8_t head_code;                               //command code
    uint8_t pass_code[CTRL_AUTH_PASSWORD_LENGTH];    //password code
    uint8_t timeout;                                 //time out period
}FT_CTRL_ACCOUNT_ST;

typedef struct _ctrl_sm
{
    int typ;														//State Machine Type (defined in lcctrl_cmd_type_t)
    int sidtyp;
	int (*fun)(struct _ctrl_sm *, int*, lcctrl_msg_t *, int *);

	/* Clear when resetting the state machine */
    int state;														//State, 0 is idle, others are defined by specific control commands themselves
    unsigned long long receive_time;
    unsigned long long start_time;
    unsigned long long hold_time;

	int (*result_fun)(int* typ);
    unsigned long long wake_time;
    uint8_t timeoutcunt;
} ctrl_sm_t;

typedef struct
{
    wakeup_vehi_st_t wakeup_vehi_st;    //reserved:	Wake up the state of the vehicle
    security_auth_st_t security_auth_st;//reserved:	Security Authentication Status
    crtl_process_status ctrl_process;	//the current remote control process in progress
    uint64_t remote_wake_need;
    uint64_t on_need;
    ctrl_sm_t ctrl_sm[CTRL_MAX];        //State Machines Corresponding to Different Control Commands
} ctrl_state_t;

//extern FT_CTRL_ACCOUNT_ST ctrl_cmd_type[CTRL_MAX -2][9];
extern unsigned char ctrl_cmd_name[CTRL_NULL][50];
extern unsigned char ctrl_remote_error[][64];
extern unsigned char ctrl_remote_engine_error[][128];
extern ctrl_state_t ctrl_state;


//*********************************************************************
#define CTRL_WAKEUP_VEHI_TMO 		1000 			//reserve
#define CTRL_SECAUTH_TMO 			1000			//reserve


#define ON_RSQ_BYTE_POSTION          4
#define LOCAL_EVENT_TIMOUT          (500)
//#define NM_CHECK_TIMOUT           (350)
#define NM_CHECK_TIMOUT             (2200)//(5100)


//#define ON_REMOTE_CHECK_TIMOUT		(0xffffffff)	//TEST USE;
//#define WAIT_BCM_RANDOM_TIMOUT		(0xffffffff)	//TEST USE;
//#define WAIT_BCM_HANDSHAKE_TIMOUT	(0xffffffff)	//TEST USE;


/* Control Thread Events  */
typedef enum
{
    LCCTRL_SIG_TIMEOUT = 0,                     //Select timeout, temporarily set 100ms
    LCCTRL_SIG_CAN_DATA,                        //CAN data received, temporarily unused
    LCCTRL_SIG_CTRCMD,                          //control command
    LCCTRL_SIG_EMERGENCY,                       //Enter Emergency Mode Message
    LCCTRL_SIG_SLEEP,                           //Enter sleep mode messages
    LCCTRL_SIG_OFF,        						//Enter the off mode message
    LCCTRL_SIG_RUNNING,   						//Control thread wake-up message
    LCCTRL_VIN_CHANGE,							//TSP sends VIN change message
    LCCTRL_VIN_CHANGE_RSP,						//MCU->LCCTRL Result message of key interaction between BCM and VIN code
    LCCTRL_MCU_RSP_ERROR,
    LCCTRL_CTRL_PROCESS_TIMOUT,
    LCCTRL_SIG_RANDOM,							//MCU->LCCTRL Random Number Messages in Remote Control Processes

    LCCTRL_SIG_AIR_HOLD_TIMOUT,					//TIMEOUT to maintain remote air open and exe shutdown command,
    LCCTRL_SIG_SEAT_HEAT_HOLD_TIMEOUT,
    LCCTRL_SIG_SEAT_VENT_HOLD_TIMEOUT,
    LCCTRL_SIG_SECONDSEAT_HEAT_HOLD_TIMEOUT,
    LCCTRL_SIG_SECONDSEAT_VENT_HOLD_TIMEOUT,
    LCCTRL_SIG_ENGINE_HOLE_TIMOUT,

    LCCTRL_SIG_AIR_OFF_UNDER_ENGINE_OFF,		//Turn off engine. If the air conditioner is on at this time, turn off the air conditioner first and then turn off the engine.
    LCCTRL_SIG_ENGINE_OFF_UNDER_AIR_OFF,

    LCCTRL_SIG_MAIN_SEAT_OFF_UNDER_ENGINE_OFF,          //�����μ����յ��رշ�����ָ��
    LCCTRL_SIG_MAIN_SEAT_VENT_OFF_UNDER_ENGINE_OFF,     //������ͨ���յ��رշ�����ָ��
    LCCTRL_SIG_SECOND_SEAT_OFF_UNDER_ENGINE_OFF,        //�����μ����յ��رշ�����ָ��
    LCCTRL_SIG_SECOND_SEAT_VENT_OFF_UNDER_ENGINE_OFF,   //������ͨ���յ��رշ�����ָ��
    LCCTRL_SIG_ENGINE_OFF_UNDER_SEAT,

    LCCTRL_SIG_ENGINE_OFF_UNDER_MAIN_SEAT_HEAT,
    LCCTRL_SIG_ENGINE_OFF_UNDER_MAIN_SEAT_VENT,
    LCCTRL_SIG_ENGINE_OFF_UNDER_SEC_SEAT_HEAT,
    LCCTRL_SIG_ENGINE_OFF_UNDER_SEC_SEAT_VENT,

    LCCTRL_SIG_REMOTE_DIAGNOSIS_NEED,
    LCCTRL_SIG_HOLD_MACHINE_TIMOUT_OR_CHECKFAIL,
    
    LCCTRL_SIG_MAX,
} lcctrl_sig_t;


typedef enum
{
    LCCTRL_OK = 0,
    LCCTRL_ERROR_PAR_INVALID,   //Parameter error
    LCCTRL_ERROR_WAKEUP_TMO,    //Wake-up vehicle overtime
    LCCTRL_ERROR_SECUR_TMO,     //Security authentication timeout
    LCCTRL_ERROR_INSIDE,        //Internal errors, such as communication errors
    LCCTRL_ERROR_CONDITION,     //Not satisfied with the conditions
    LCCTRL_ERROR_EX_FAIL,       //Failure to execute
} lcctrl_error_t;
    
typedef enum
{
	LCCTRL_WAKE = 0,
	LCCTRL_CMD,
    LCCTRL_IG_ON_DISCERNCODE,
    LCCTRL_OPEN_ENGINE,
    LCCTRL_CLOSE_ENGINE,
}lcctrl_stat_t;

typedef enum
{
   STATUS_NULL        = 0,
   STATUS_SEND_REMOTE_NM,
   STATUS_WAIT_NM,
   STATUS_ON_CMD,
   STATUS_WAIT_ON,
   STATUS_ON_CONTINUE,          //5

   STATUS_CHECK_EVENT_BEFORE,
   STATUS_ID_WAKE,
   STATUS_ID_CMD,
   STATUS_WAIT_RANDOM_MSG,
   STATUS_ENCRPYT_HANDSHAKE,
   STATUS_ID_CMD_IGON,               //�����ʶ״̬��
   STATUS_ID_CMD_READY,
   STATUS_ID_CMD_IGOFF,

   STATUS_WAIT_STATUS_IGON,          //�ȴ�״̬��ɡ�
   STATUS_WAIT_STATUS_READY,
   STATUS_WAIT_STATUS_IGOFF,
   STATUS_WAIT_ENGINE_ON,       //10

   STATUS_BCM_RESPONSE_OK,
   STATUS_WAIT_STATUS_FINISH,
   STATUS_CMD_FINISH,
   STATUS_CMD_CONTINUE,
   STATUS_COLD_HOLD_TIMOUT,      //15

   STATUS_AIR_HOLD_TIMOUT_WAIT_CLMOFF,
   //STATUS_MAIN_SEAT_HEAT_HOLD_TIMEOUT,
   //STATUS_MAIN_SEAT_HEAT_HOLD_TIMEOUT_WAIT_OFF,
   //STATUS_MAIN_SEAT_VENT_HOLD_TIMEOUT,
   //STATUS_MAIN_SEAT_VENT_HOLD_TIMEOUT_WAIT_OFF,     //20

   //STATUS_SECOND_SEAT_HEAT_HOLD_TIMEOUT,
   //STATUS_SECOND_SEAT_HEAT_HOLD_TIMEOUT_WAIT_OFF,
   //STATUS_SECOND_SEAT_VENT_HOLD_TIMEOUT,
   //STATUS_SECOND_SEAT_VENT_HOLD_TIMEOUT_WAIT_OFF,
   STATUS_LOCAL_EVENT,          //25

   STATUS_LOCAL_EVNET_AFTER_ON,
   STATUS_BCM_RESPONSE_NG,
   STATUS_BCM_RESPONSE_IGOFF_NG,      //BCM��Ӧʧ��״̬--use
   STATUS_WAIT_TIMOUT,
   STATUS_WAIT_IGOFF_TIMOUT,          //�ȴ���ʱ״̬--use
   STATUS_EXE_CMD_FAIL,
   STATUS_ON_OFF_PERSON_EVENT_ACTION,
   STATUS_CONTIUNE_LOCAL_HAPPEN,    //30  //����ʱ�������¼�����

   STATUS_RECV_ENGINE_OFF,
   STATUS_ID_CODE_POWEER_OFF_COMMAND,
   STATUS_HANDSHAKE_POWEER_OFF_COMMAND,
   STATUS_WAIT_FINISH_POWEER_OFF_COMMAND,
   STATUS_FINISH_POWEER_OFF_COMMAND,

   STATUS_ON_OFF,
   STATUS_NM_OFF,
}lcctrl_status_t;
typedef struct
{
    unsigned char ctrl_type;        //Զ������
    unsigned char id;               //id--����id ����
    unsigned char cmd;              //cmd
    unsigned char air_mode;         //�յ�ģʽ
    unsigned char TempLevel;        //��ů��λ
    unsigned char DefrostReq;       //ǰ��˪ 0x0��No Req 0x1��Off 0x2��On
    unsigned char Cockpit_Cleaning; //������๦��0x0��No Req 0x1��Off 0x2��On
    unsigned char AcMaxSwt;         //�������俪�� 0x0��No Req 0x1��Off 0x2��On
    unsigned char HeatingMaxSwt;    //�������� 0x0��No Req 0x1��Off 0x2��On
    unsigned char DrSeatHeatSw;     //�������μ��ȵ�λ/�����̼��ȵ�λ 0x0��No Req,  0x1��OFF, 0x2��Level1, 0x3��Level2, 0x4��Level3
    unsigned char DCChargngByApntmntHourStart;      //	ԤԼֱ��������ÿ�ʼʱ��-ʱ
    unsigned char DCChargingByApntmntMinuteStart;   //ԤԼֱ��������ÿ�ʼʱ��-��
    unsigned char DCChargingByApntmnReplication_St; //ԤԼֱ����繦��Ƶ������
    unsigned char DCChargngByApntmntHourEnd;        //ԤԼֱ��������ý���ʱ��-ʱ
    unsigned char DCChargingByApntmntMinuteEnd;     //ԤԼֱ��������ý���ʱ��-��

   //0x18FFED4A 
    unsigned char SetTemp;        //�趨�¶�
    unsigned char set;      //set type �������ͣ����λ�����
    unsigned char time[2];  //time
    unsigned char id_key[23];
    unsigned char flowid[6];
}ctrl_rmt_cmd_type;


int lcctrl_sm_init(INIT_PHASE phase);
int lcctrl_sm_ex(int* sig, lcctrl_msg_t *msg, int* type);
int lcctrl_wakeup_vehi(int sig, int len, void *par);
int lcctrl_security_auth(int sig, int len, void *par);
int lcctrl_sm_reset(FT_CTRL_CMD_LIST typ);

uint64_t lcctrl_remote_get_wake();
void set_ctrl_state(unsigned int enable);
void lcctrl_remote_wake_set_by_type(FT_CTRL_CMD_LIST type);
void lcctrl_remote_wake_release_by_type(FT_CTRL_CMD_LIST type);
void lcctrl_on_set_by_type(FT_CTRL_CMD_LIST type);
void lcctrl_on_release_by_type(FT_CTRL_CMD_LIST type);
void lcctrl_remote_on_off(void);
void lcctrl_remote_nm_wake_off(void);

int ctrl_nm_mcu(int enable);
int ctrl_bcm_on_boradcast(int enable);
int ctrl_bcm_cold_machine(tsp_ctrl_msg* ctrl_ptr);
int ctrl_bcm_cold_remotectrl(uint8_t lcctrl_code_type);
int ctrl_bcm_timingheat_remotectrl(uint8_t ctrlid);
int ctrl_bcm_encrypt_send1(ctrl_can_typ type, unsigned char* buf, int codetype,int* stype);
int crtl_id_send( ctrl_can_typ type,int cantype, int* stype );
int ctrl_nm_check(void);
int ctrl_hardline_on_check(void);
int ctrl_cmd_resp_check(double* val, unsigned int timeout);
int ctrl_result_check(ctrl_sm_t *sm);
int ctrl_bcm_airconditional(tsp_ctrl_msg* ctrl_ptr);
int ctrl_air_result_check(ctrl_sm_t *sm, tsp_ctrl_msg* air_ctrl);
int ctrl_chair_heat_result_check(ctrl_sm_t *sm, unsigned int seat_ctrl);
extern int lcctrl_remote_op_before_event_action(ctrl_sm_t *sm, lcctrl_msg_t *msg, unsigned int* result, int* current_type);

extern const FT_CTRL_ACCOUNT_ST* lcctrl_get_cmd_type();
int lcctrl_cfg_param_cold_init(void);
int rmtctl_NM_status_send_handle(uint8_t id, uint8_t cmdid, uint8_t ctrl_type);
int rmtctl_idkey_auth_send_handle(uint8_t id, uint8_t cmdid, lcctrl_msg_t* msg);

#endif //__LCCTRL_SM_H__

