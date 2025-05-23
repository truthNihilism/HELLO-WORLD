#ifndef __POWERON_DIAG_H_
#define __POWERON_DIAG_H_

#include "init.h"
#include "dev_api.h"

enum
{
    PON_BT_DIAG_ST_DEFAULT = 0,
    PON_BT_DIAG_ST_FINISH,
};
typedef enum
{
    BT_KEY_HWDEVICESN   = 0x4001,  //À¶ÑÀÄ£¿éÐòÁÐºÅ
    BT_KEY_SEARCHNUMBER         ,  //À¶ÑÀÄ£¿é¼ìË÷ºÅ
    BT_KEY_BLEMACADDRESS        ,  //MACµØÖ·
    BT_KEY_DKSECUNITLD          ,  //SEID
    BT_KEY_SDK                  ,  //SDK
    BT_KEY_PUBKEY               ,  //À¶ÑÀ¹«Ô¿
    BT_KEY_DID_MAX              ,
}BT_KEY_DIAG_DID;
enum
{
    POWERON_DIAG_NONE = 0,
    POWERON_DIAG_MCU_ING,
    POWERON_DIAG_MCU_OVER,
    POWERON_DIAG_VCU_ING,
    POWERON_DIAG_BMS_ING,
    POWERON_DIAG_PACK,
    POWERON_DIAG_UPLOAD,
    POWERON_DIAG_OVER,
};
extern char poweron_logout;

#ifdef FUNC_CAR_38_POWERON
extern int poweron_diag_init(INIT_PHASE phase);
extern int poweron_diag_run(void);
extern void set_poweron_code(int code);
extern char poweron_get_diag_state();
extern int tsp_get_data_bluetooth(unsigned char*buff,unsigned int did);
extern unsigned char get_bt_diag_st();
extern void set_bt_diag_st(unsigned char set);
#else
// extern int poweron_diag_init(INIT_PHASE phase);
// extern int poweron_diag_run(void);
// extern void set_poweron_code(int code);
// extern char poweron_get_diag_state();
#define tsp_get_data_bluetooth(buff,did)        0
// extern unsigned char get_bt_diag_st();
// extern void set_bt_diag_st(unsigned char set);
#endif //end of FUNC_CAR_38_POWERON

#endif //end of file