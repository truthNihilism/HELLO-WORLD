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

unsigned diag_data_get_remote_sig(void)
{
#if 1
    return 0; //TODO
#else
    if(!gl20_inf)return 0;
    return  gl20_inf->remote_sig.info[GL20_INFO_CGW_Diag_INFO] ?
                  dbc_getsig(gl20_inf->remote_sig.info[GL20_INFO_CGW_Diag_INFO])->curr_val: 0;
#endif
}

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

    CGW_DiagActivePort = diag_data_get_remote_sig();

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

unsigned diag_get_powermode(void)   
{
    //TODO
    return 0;
}


void rmtdiag_save_diag_param(void)
{   
    static uint64_t CGW_DiagActivePort = 0;
    param_get_by_id_u64( PARA_CFG_DiagActivePort,&CGW_DiagActivePort);
    if(CGW_DiagActivePort != get_diag_online_state())
    {
        CGW_DiagActivePort = get_diag_online_state();
        param_set_by_id_u64(PARA_CFG_DiagActivePort, CGW_DiagActivePort, 1);
    }
    
    static uint64_t Veh_PowerMode = 0;
    param_get_by_id_u64(PARA_CFG_Veh_PowerMode, &Veh_PowerMode);
    if (Veh_PowerMode != diag_get_powermode())
    {
        Veh_PowerMode = diag_get_powermode();
        param_set_by_id_u64(PARA_CFG_Veh_PowerMode, Veh_PowerMode, 1);
    }

}