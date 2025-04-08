#ifndef ModulePM_CLIENTIMPL_HPP_
#define ModulePM_CLIENTIMPL_HPP_

#ifdef __cplusplus
extern "C" {
#endif

#include <inttypes.h>
typedef void (*modulePM_Pm_state_subscribe_cb_f)(const uint8_t *data, uint32_t *data_len);

int32_t modulePM_register_client(char *client_name);
int32_t modulePM_get_pm_state_call(uint8_t *data, uint32_t *data_len);
int32_t modulePM_set_pm_state_call(uint8_t *data, uint32_t data_len);
int32_t modulePM_Pm_state_subscribe(modulePM_Pm_state_subscribe_cb_f cb);


/*0:Invalid 1:Wakeup 2:RequestSleep 3:SleepInd 4:RequestPowerOff 5:PowerOffInd 6：RequestReboot 7:REQRESET_MPU 8:REQRESTAR_APP 9:RequestFactory  10:WdgFeed*/
typedef enum
{
    PM_INVALID = 0,
    PM_MS_WKUP,
    PM_M_REQSLEEP,
    PM_M_SLEEPIND,
    PM_M_REQPOWEROFF,
    PM_M_POWEROFFIND,
    PM_M_REQREBOOT,
    PM_M_REQRESET_MPU,
    PM_M_REQRESTAR_APP,
    PM_M_REQFACTORY,
    PM_M_WDGFEED
}PmModeEnumTpye;

typedef struct 
{
    uint8_t    pname[20];       //process name
    uint8_t    sleep_mode;      //0:Invalid 1:Wakeup 2:RequestSleep 3:SleepInd 4:RequestPowerOff 5:PowerOffInd
}PM_STRUCT;

#ifdef __cplusplus
}
#endif

#endif // ModulePM_CLIENTIMPL_HPP_





