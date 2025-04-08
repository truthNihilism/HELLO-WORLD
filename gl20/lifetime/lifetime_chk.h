#ifndef __LIFETIME_CHK__H__
#define __LIFETIME_CHK__H__

#include <inttypes.h>

typedef union 
{
    uint16_t evests_tl;
    struct{
        uint16_t drivemoto:1;   /* 驱动电机总成 */
        uint16_t ChaAirSusp:1;  /* 底盘气囊悬架系统 */
        uint16_t ElecAirComp:1; /* 电动空压机总成 */
        uint16_t DrvAirSusp:1;   /* 驾驶室气囊悬置系统 */
        uint16_t DrvCabFlp:1;   /* 驾驶室翻转系统 */
        uint16_t AirCond:1;     /* 空调系统 */
        uint16_t HighPress:1;   /* 高压风扇总成 */
        uint16_t MotoControl:1;  /* 电机控制器 */
        uint16_t HighPressAux:1; /* 高压辅驱控制器 */
    };
}lifetime_evensts_t;

void lifetime_event_report(void);

#endif  //!__LIFETIME_CHK__H__