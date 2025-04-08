#ifndef __GL20_CARLOCK_BEV_H__
#define __GL20_CARLOCK_BEV_H__

#include "can.h"

#define CARLK_WAIT_RESP_CYCLE_TIMES  3

// #define G3_CARLK_BEV_CAN_PORT          0
// #define G3_CARLK_BEV_CTRL_MSGID        0x5EF      //LockVehCtrl      Id
// #define G3_CARLK_BEV_LIMIT_MSGID       0x5EE      //VCULockResp      Id
// #define G3_CARLK_PMS_AUTH_MSGID        0x5E0      //PMS_Auth         Id 
// #define G3_CARLK_PMS_LOCKRESP_MSGID    0x5E1      //PMS_LockResp     Id
// #define G3_CARLK_PMS_ON_MSGID          0x313
// #define G3_CARLK_PMS_LOCKST_MSGID      0x3E2      //PMS_LockVehInfor Id
// #define G3_CARLK_CHARGE_ST_MSGID       0x364      //BMS_ChgInfo ID



#define CARLOCK_BEV_AUTH_CANTX_T        (500)
#define CARLOCK_BEV_AUTH_CANTX_TIMES    (3)
#define CARLOCK_BEV_ONSIG_TIMER_VALUE   (1000)
#define CARLOCK_BEV_AUTH_TIMEOUT_TIMER  (10000)
#define CARLOCK_BEV_REPEAT_AUTH_T       (2000)
#define CARLOCK_BEV_LIMIT_SPEED_CMD_T   (2000)
#define CARLOCK_BEV_REPEAT_AUTH_TIMES   (3)

void gl20_carlock_bev_repeat_auth(gl20_carlock_t *gl20_carlock);
int gl20_carlock_bev_rec_handle(gl20_carlock_t *gl20_carlock,unsigned char command,char *sequenceId,uint8_t size);
int gl20_carlock_bev_can_cb(canpdu_t *pdu,gl20_carlock_t *gl20_carlock);
int gl20_carlock_bev_qcom_msg_decode(uint32_t msgid,
                uint8_t* msg,uint8_t size,uint8_t seq,gl20_carlock_t *gl20_carlock);
int gl20_carlock_bev_cache_cmd_execute(gl20_carlock_t *gl20_carlock);
void gl20_carlock_bev_limit_cmd_timeout(gl20_carlock_t *gl20_carlock);
int gl20_carlock_bev_send_auth_req_seed(gl20_carlock_t *gl20_carlock);
int gl20_carlock_bev_send_limit_speed(gl20_carlock_t *gl20_carlock);
int gl20_carlock_bev_auth_ack(gl20_carlock_t *gl20_carlock,uint8_t* msg,uint8_t size);
void set_pms_can_carkss(unsigned char tmp);
#endif



