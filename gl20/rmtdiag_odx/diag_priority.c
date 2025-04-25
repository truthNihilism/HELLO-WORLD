#include <stdint.h>
#include "can.h"
#include "log.h"
#include "diag_priority.h"
#include "gl20_data.h"
#include "global.h"

#define TIME_OFFLINE_DIAG 5*60*1000    //诊断仪离线时间
volatile static uint32_t s_times_no_diagnostic = 0;  //无本地诊断仪持续时间
volatile static uint8_t s_online_diagnostic = 1;  //诊断仪是否在线,初始化为在线
volatile static uint8_t ota_running_mode = 0;  //OTA运行模式，初始化为非OTA状态

void set_ota_running_mode(uint8_t mode)
{
    ota_running_mode = mode;
}

uint8_t get_ota_running_mode()
{
    return ota_running_mode;
}

/*!
 * 获取诊断仪在线状态
 * @return
 *      0:诊断仪不在线
 *      other:诊断仪在线
 */
uint8_t get_diag_online_state()
{
    unsigned CGW_DiagActivePort = 0;

    CGW_DiagActivePort = gl20_data_get_remote_sig();

    if(CGW_DiagActivePort == 1 || CGW_DiagActivePort == 2)
    {
        return 1;
    }
    else
    {
        return 0;
    }

    return 0;
}

/* 诊断条件判断；
    返回：
    0：允许诊断；
    1：不允许诊断；
*/
uint8_t get_diag_condition_judge()
{
    if(get_ota_running_mode() || get_diag_online_state())
    {
        return 1;
    }
    else
    {
        return 0;
    }
}