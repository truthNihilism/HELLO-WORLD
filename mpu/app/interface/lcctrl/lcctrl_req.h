#ifndef __LCCTRL_REQ_H__
#define __LCCTRL_REQ_H__

#include "can_api.h"
//#include "../kmsota/kmsota.h"
#include "cfg_api.h"
#include "md5.h"
#include "aes.h"
#include "lcctrl.h"

#define LCCTRL_KEY_SIZE_MAX     16
#define LCCTRL_REQ_CANID         0x18EAFF4A
#define LCCTRL_REQ_ID            0xE9FF00
#define LCCTRL_REQ_KEY           0xEAFF00

#define LCCTRL_REQ_CANID_STD         0x140
#define LCCTRL_REQ_ID_STD            0x000146
#define LCCTRL_REQ_KEY_STD           0x000143
#define BCM_RES_ID_CANID_STD         0x146
#define BCM_RES_KEY_CANID_STD        0x143

#define LCCTRL_NULL_ID          "000000"
#define LCCTRL_NULL_KEY         "0000000000000000"
#define DCM_RES_ID_CANID         0x18FFE9EC
#define DCM_RES_KEY_CANID        0x18FFEAEC
#define BCM_RES_ID_CANID         0x18FFE921
#define BCM_RES_KEY_CANID        0x18FFEA21

#define PEPS_RES_ID_CANID         0x18FFE934 //响应PEPSid M4车型
#define PEPS_RES_KEY_CANID        0x18FFEA34 //响应PEPSkey M4车型

typedef enum
{
    LCCTRL_REQ_IDLE,        //no req
    LCCTRL_REQ_PRE,         //req prepare
    LCCTRL_ID_REQ_ING,      //req local ID
    LCCTRL_KEY_REQ_ING,     //req secret key
    LCCTRL_REQ_FINISH       //req finish
}lcctrl_vin_changed_req_stu;

typedef enum
{
    ECU_DCM,
    ECU_BCM,
    ECU_PEPS,
    ECU_MAX
}lcctrl_ecu_id;

typedef struct
{
    unsigned char ack_id;
    unsigned char local_id[6];
    unsigned char ack_key;
    unsigned char secret_key[16];
}lcctrl_save_inf_t;

typedef struct
{
    lcctrl_vin_changed_req_stu req_stat;
    unsigned long long reqtm;
    lcctrl_save_inf_t data[ECU_MAX]; //1:DCM, 2:BCM
}lcctrl_req_inf_t;

typedef struct
{
    unsigned char ack;
    unsigned int buflen;
    unsigned char buf[32];
}lcctrl_res_inf_t;

void lcctrl_vin_change_req_start(void);
void lcctrl_vin_change_req(void);
void lcctrl_vin_change_can_cb(CAN_MSG *msg);


#endif

