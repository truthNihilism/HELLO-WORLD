#ifndef __STATUS_H__
#define __STATUS_H__

typedef enum 
{
    MCU_STAT_INIT = 0,
    MCU_STAT_IGN,
    MCU_STAT_ACC,
    MCU_STAT_OVERVOL,
    MCU_STAT_LOWVOL,
    MCU_STAT_KL30_ST,
    MCU_STAT_5G_ANT_SLAVE,
    MCU_STAT_BATT_STAT,
    MCU_STAT_BTE_STAT,
    MCU_STAT_5G_MATRIANT1,
    MCU_STAT_5G_MATRIANT2 =10, //10
    MCU_STAT_CAN1_BUSOFF,
    MCU_STAT_CAN2_BUSOFF,
    MCU_STAT_CAN3_BUSOFF,
    MCU_STAT_CAN1_BUSOFF_SLOW,
    MCU_STAT_CAN2_BUSOFF_SLOW,
    MCU_STAT_CAN3_BUSOFF_SLOW,
    MCU_STAT_ECALL_TRIG,
    MCU_STAT_ECALL_BTN_FAULT,
    MCU_STAT_SPK_FAULT,
    MCU_STAT_MIC_FAULT = 20,   //20
    MCU_STAT_BLE_S1_FAULT,
    MCU_STAT_BLE_S2_FAULT,
    MCU_STAT_BLE_S3_FAULT,
    MCU_STAT_SE_FAULT,
    MCU_STAT_SRS_PHY_EVENT,
    MCU_STAT_WAKESRC,
    MCU_STAT_NM_STATE,
    MCU_STAT_WORK_VOL,
    MCU_STAT_BATT_VOL,
    MCU_STAT_BATT_TEMP = 30,
    MCU_STAT_CAN1_ST,
    MCU_STAT_CAN2_ST,
    MCU_STAT_CAN3_ST,    
    MCU_BLE_M_RSSI,
    MCU_BLE_S1_RSSI,
    MCU_BLE_S2_RSSI,   
    MCU_GPS_ANT_STS, 
    MCU_THEFT_ST,
    MCU_BLE_CONNECT,
    MCU_CARLOCK_RST, 
    MCU_STAT_MAX, 
}MCU_STAT_TYPE;

typedef enum
{
    SIGID_VEH_DHU_ECALL_EVENT = 1,
    SIGID_VEH_DHU_BCALL_EVENT ,
    SIGID_VEH_DHU_ICALL_EVENT,
    SIGID_VEH_ACU_CRASH_EVENT,
    SIGID_VEH_PCC_LICENCE_REQ,
    SIGID_VEH_XCALL_Dial_REQ,
    GL20_INFO_LOCATION_SERICES,
    GL20_INFO_PROXIMITY_UNLOCK,
    GL20_INFO_LEFT_LOCK,
    GL20_INFO_VEH_STATUS_PARAM_MAX,

}SIGID_INFO_VEH_STATUS_PARAM_ITEM;


typedef enum{
    HEALTH_UNKNOWN = 0,
    HEALTH_GOOD,         
    HEALTH_BAD,          
    HEALTH_BATT_NOEXIT,  
}MCU_BATT_STATE;


typedef enum 
{
  CAN_BUSY = 0,
  CAN_IDLE = 2,
  CAN_ERROR_FRAME = 3,
}MCU_CANST;

/*
bit0: 1   ON唤醒
bit1: 1  ACC唤醒
bit2: 1  USB唤醒
bit3: 1  慢充唤醒
bit4: 1  快充唤醒
0:   其他唤醒

*/

extern uint8_t get_simcard_st(void);
extern uint8_t get_gps_ant_st(void);
extern uint8_t get_acc_st(void);
extern uint8_t get_kl15_st(void);
extern uint8_t get_overvoltage_st(void);
extern uint8_t get_lowvoltage_st(void);
extern uint8_t get_can1busoff_st(void);
extern uint8_t get_can2busoff_st(void);
extern uint8_t get_can3busoff_st(void);
extern uint8_t get_kl30_st(void);
extern uint8_t get_batt_st(void);
extern uint8_t get_cannm_st(void);
extern uint8_t get_can1_st(void);
extern uint8_t get_can2_st(void);
extern uint8_t get_can3_st(void);
extern uint8_t get_wakesrc_st(void);
extern uint8_t get_gpsant_st(void);
extern uint8_t get_gps_modle_st(void);
extern uint8_t get_rmt_online_st(void);
extern uint8_t get_sim_st(void);
extern uint32_t get_batt_vol(void);
extern uint32_t get_workvol_vol(void);
extern int get_times_str(uint64_t tm, char *tm_str, uint8_t strlen);
extern uint8_t get_location_report_en(void);
extern uint8_t get_carlock_result_st(void);

#endif


