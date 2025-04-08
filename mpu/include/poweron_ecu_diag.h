#ifndef __POWERON_DIAG_H_
#define __POWERON_DIAG_H_

#include "init.h"
#include "dev_api.h"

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

extern int poweron_diag_init(INIT_PHASE phase);
extern int poweron_diag_run(void);
extern void set_poweron_code(int code);
extern char poweron_get_diag_state();
#endif