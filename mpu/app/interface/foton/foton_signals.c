#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include "com_app_def.h"
#include "init.h"
#include "log_038.h"
#include "list.h"
#include "can_api.h"
#include "gps_api.h"
#include "foton.h"
#include "foton_api.h"
#include "cfg_api.h"
#include "shell_api.h"
#include "timer.h"
#include "../support/protocol_038.h"
#include "dev_rw.h"
#include "dir.h"
#include "diag.h"
#include "rds.h"
#include "dev_api.h"
#include "foton_data.h"
#include "foton_queue.h"
#include "sock_api.h"
#include "dev.h"

static int determined = 0;
static int failed = 0;
static unsigned int switchON = 0;
static unsigned long long elasped = 0;
static unsigned long long lastUpTime = 0;

static int motorCnt = 1;//新规最小1
static int runMode;
static int cellVoltAccuracy;

static int sig_received(ft_info_t *ftinf, int mcuIdx, int id)
{
    if (ftinf->motor[mcuIdx].info[id] == 0)
    {
        log_e(LOG_FOTON, " [sig_received] mcuIdx[%d].[%d] error",mcuIdx,id);
        return 0;
    }

    if(dbc_get_signal_from_id(ftinf->motor[mcuIdx].info[id]))
    {
        if(lastUpTime && dbc_get_signal_last_uptime(ftinf->motor[mcuIdx].info[id]) > lastUpTime)
        {
            return 1;
        }
    }
    
    return 0;
}

static double sig_value(ft_info_t *ftinf, int mcuIdx, int id)
{   
    if (ftinf->motor[mcuIdx].info[id] == 0)
    {
        log_e(LOG_FOTON, " [sig_value] mcuIdx[%d].[%d] error",mcuIdx,id);
        return 0;
    }

    if(dbc_get_signal_from_id(ftinf->motor[mcuIdx].info[id]))
    {
        return dbc_get_signal_curr_value(ftinf->motor[mcuIdx].info[id]);
    }
    else
    {
        return 0;
    }
}

/* vehicle enters or re-enters ON state*/
void foton_dynainfo_reset(void)
{
    if(switchON){
        log_o(LOG_FOTON, " [dyna] reset done");
    }
    motorCnt = 1;
    cellVoltAccuracy = 0;
    runMode = 0;
    
    determined = 0;
    lastUpTime = 0;
    elasped = 0;
    switchON = 0;
    failed = 0;
    log_i(LOG_FOTON, "switchON close by reset");
}

int foton_dynainfo_determined(void)
{
    if(!switchON)
    {
        return -1;
    }

    return determined;
}

void foton_dynainfo_switchON(void)
{
    if(failed == 2)
    {
        log_o(LOG_FOTON, " foton_dynainfo_reset (due to unsuccessful determine on accuracy)");
        foton_dynainfo_reset();
    }
    switchON = 1;
    log_i(LOG_FOTON, "switchON open");
}

void foton_dynainfo_switchOFF(void)
{
    if(failed == 1)
    {
        failed = 2;
    }
}

unsigned int foton_dynainfo_getSwitch(void)
{
    return switchON;
}

void foton_dynainfo_chk(ft_info_t *ftinf)
{
    if(switchON && !determined)
    // if(!determined)
    {
        if(!lastUpTime || lastUpTime > tm_get_time())
        {
            lastUpTime = tm_get_time();
        }

        if(tm_get_time() > lastUpTime)
        {
            elasped += tm_get_time() - lastUpTime;
        }

        if(elasped / 1000 >= 5)
        {            
            if(!determined)
                log_o(LOG_FOTON, " [dyna] chk done, determined");

            // get voltage factor (default to 1 which represents 0.01)
            // cellVoltAccuracy = 1;
            // if(ftinf->vehi.info[FT_VINF_CELLVOL_ACCURACY] && (dbc_get_signal_last_uptime(ftinf->vehi.info[FT_VINF_CELLVOL_ACCURACY]) > lastUpTime))
            // {
            //     if(dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_CELLVOL_ACCURACY]))
            //     {
            //         cellVoltAccuracy = 2;
            //     }
            // }
            // else
            // {
            //     failed = 1;
            // }

            // get motor count (default to 1)

            motorCnt = 1;
            if(sig_received(ftinf, 0, FT_MINF_MCUNUM))
            {
                motorCnt = sig_value(ftinf, 0, FT_MINF_MCUNUM) + 1;
            }

            determined = 1;
            foton_dynainfo_dumpall(ftinf);
        }
    }
}

int foton_dynainfo_getaccuracy(void)
{
    return cellVoltAccuracy;
}

double foton_dynainfo_getval(ft_info_t *ftinf, int mcuIdx, int id)
{
    switch(id)
    {
        case FT_MINF_MCUNUM:
        {
            return motorCnt;
        }
        break;

        case FT_MINF_MCUSEQ:
        {
            if(sig_received(ftinf, mcuIdx, id))
            {
                return sig_value(ftinf, mcuIdx, id) + 1;
            }

            // take default value
            if(!mcuIdx)
            {
                return 1;
            }
            else
            {
                return 2;
            }
        }
        break;
        
        case FT_MINF_STATE:
        {
            if (mcuIdx == 1)//驱动电机2判断专属信号
            {
                if(sig_received(ftinf, 1, id))
                {
                    return sig_value(ftinf, 1, id);
                }
                else
                {
                    return 0;
                }
            }
            else//驱动电机1判断信号
            {
                if(sig_received(ftinf, 0, id))
                {
                    return sig_value(ftinf, 0, id);
                }
                else if(sig_received(ftinf, 9, id))
                {
                    if ((ftinf->motor[9].info[id]) && dbc_get_signal_from_id(ftinf->motor[9].info[id])->invalid)
                    {
                        return 0xfffffffe;
                    }
                    return sig_value(ftinf, 9, id);
                }
                else
                {
                    return 0;
                }
            }

        }
        break;

        case FT_MINF_SPEED:
        case FT_MINF_TORQUE:
        {
            if(!mcuIdx)//0
            {
                if(sig_received(ftinf, 0, id))
                {
                    if ((ftinf->motor[0].info[id]) && dbc_get_signal_from_id(ftinf->motor[0].info[id])->invalid)
                    {
                        return 0xfffffffe;
                    }
                    return sig_value(ftinf, 0, id);
                }
                else if(sig_received(ftinf, 9, id))
                {
                    if ((ftinf->motor[9].info[id]) && dbc_get_signal_from_id(ftinf->motor[9].info[id])->invalid)
                    {
                        return 0xfffffffe;
                    }
                    return sig_value(ftinf, 9, id);
                }
                else
                {
                    return 0;
                }
            }
            else
            {
                if ((ftinf->motor[mcuIdx].info[id]) && dbc_get_signal_from_id(ftinf->motor[mcuIdx].info[id])->invalid)
                {
                    return 0xfffffffe;
                }
                return sig_value(ftinf, mcuIdx, id); 
            }
        }
        break;

        case FT_MINF_MCUTMP:
        case FT_MINF_MOTTMP:
        case FT_MINF_VOLTAGE:
        case FT_MINF_CURRENT:
        {
            if ((ftinf->motor[mcuIdx].info[id]) && dbc_get_signal_from_id(ftinf->motor[mcuIdx].info[id])->invalid)
            {
                return 0xfffffffe;
            }
            
            return sig_value(ftinf, mcuIdx, id);
        }
        break;
        
        default:
        return 0;
    }
}

void foton_dynainfo_dumpall(ft_info_t *ftinf)
{    
    printf(" ---------------------- MCU DYNA INFO ------------------------ \n");
    printf(" switchON:%u  determined:%u  accuracyRecv:%s\n", switchON, (unsigned int)determined,failed?"no":"yes");
    printf(" MCU Number: %s %u (GB Value)\n", sig_received(ftinf, 0, FT_MINF_MCUNUM)?"real":"default", (unsigned int)foton_dynainfo_getval(ftinf, 0, FT_MINF_MCUNUM));
    printf(" MCU SEQ   : %s %d %s %d (GB Value)\n", sig_received(ftinf, 0, FT_MINF_MCUSEQ)?"real":"default", (int)foton_dynainfo_getval(ftinf, 0, FT_MINF_MCUSEQ), \
                                          sig_received(ftinf, 1, FT_MINF_MCUSEQ)?"real":"default", (int)foton_dynainfo_getval(ftinf, 1, FT_MINF_MCUSEQ));
    printf(" MCU State : %s %d %d \n", sig_received(ftinf, 0, FT_MINF_STATE)?"0x220":(sig_received(ftinf, 9, FT_MINF_STATE)?"0x225":"default"), \
                                       (int)foton_dynainfo_getval(ftinf, 0, FT_MINF_STATE), (int)foton_dynainfo_getval(ftinf, 9, FT_MINF_STATE));
    printf(" MCU0 Speed: %s %f %f \n", sig_received(ftinf, 0, FT_MINF_SPEED)?"0x220":(sig_received(ftinf, 9, FT_MINF_SPEED)?"0x225":"default"), \
                                       sig_value(ftinf, 0, FT_MINF_SPEED), sig_value(ftinf, 9, FT_MINF_SPEED));
    printf(" MCU0Torque: %s %f %f \n", sig_received(ftinf, 0, FT_MINF_TORQUE)?"0x220":(sig_received(ftinf, 9, FT_MINF_TORQUE)?"0x225":"default"), \
                                       sig_value(ftinf, 0, FT_MINF_TORQUE), sig_value(ftinf, 9, FT_MINF_TORQUE));
    printf(" MCU Temp  : mcu0 %d, mcu1 %d \n", (int)sig_value(ftinf, 0, FT_MINF_MCUTMP), (int)sig_value(ftinf, 1, FT_MINF_MCUTMP));
    printf(" Voltage Accuracy: %s \n", (cellVoltAccuracy==2) ? "0.001":"0.01");
    // printf(" batt cell cnt: %d \n", ftinf->batt.cell_cnt);
    // printf(" batt temp cnt: %d \n", ftinf->batt.temp_cnt);
}

// foton total electricity offset standardization
int ft_total_elec_offset_std( ft_info_t *ftinf , unsigned int elec)
{
    static unsigned long long on_time = 0;
    static char on_last = 0;
    static char std_flag = 0;

    /*
        1 only support by L179400000092 
        2 speed check CANID 0xCFE6CEE , this canid is only available in M4
        3 no more calibration after calibration
    */
    if( (dev_get_part_no() != L179400000092 && dev_get_part_no() != L179400000038 && dev_get_part_no() != L579400000001 )|| \
        (ft_get_cartype() != FT_M4_EV_VEHICLE && ft_get_cartype() != FT_M4_FUEL_VEHICLE))
    {
        return -1;
    }

    /* sign need definition */
    if( ( !ftinf || !ftinf->vehi.info[FT_VINF_CHARGE] ) || \
        ( !ftinf->vehi.info[FT_VINF_ACCPEDALST] ) || \
        ( !ftinf->vehi.info[FT_VINF_CURRENT] ) || \
        ( !ftinf->vehi.info[FT_VINF_SPEED_REAL_TIME_DATA] ) )
    {
        return -1;
    }

    //log_i( LOG_FOTON ,"total_elec_std input 0x%x",elec);
    int on_current = dev_get_KL15_signal();

    if( on_last != on_current )
    {
        on_last = on_current;
        if( on_current )
        {
            log_o( LOG_FOTON ,"total_elec_std set ON time");
            on_time = tm_get_time();
        }
        else
        {
            log_o( LOG_FOTON ,"total_elec_std clean ON time");
            on_time = 0;
        }
    }

    if( on_current )// ig ON 
    {
        if( ( ( tm_get_time() - on_time ) >= 1000 ) && on_time != 0 && std_flag == 0)
        {
            if( ( dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_SPEED_REAL_TIME_DATA]) == 0 ) && \
                ( dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_ACCPEDALST]) == 0 ) && \
                ( dbc_get_signal_curr_value(ftinf->vehi.info[FT_VINF_CHARGE]) == 0 ) )
            {
                if( elec > 0x251C )// 0x550A
                {
                    log_o( LOG_FOTON , "total elec stand -3000");
                    #ifdef FUNC_CAR_38
                    double elec_offset = -3000;//,elec_max = 3000,elec_min=-3000;
                    dbc_set_offset_signal_from_id( ftinf->vehi.info[FT_VINF_CURRENT] , elec_offset );
                    #endif
                    //dbc_set_max_signal_from_id( ftinf->vehi.info[FT_VINF_CURRENT] , elec_max);
                    //dbc_set_min_signal_from_id( ftinf->vehi.info[FT_VINF_CURRENT] , elec_min);elec_offset
                    std_flag = 1;
                }
            }
        }
    }
    return 0;
}
// foton total electricity offset standardization

#define CEIL_DIV(a, b) (((a) + (b) - 1) / (b))  /* 向上取整 */

static uint32_t batt_msgid[] = {0x570,0x575,0x576,0x577,0x578,0x57A,0x57C,0x531};

int ft_batt_can_fitter(uint32_t id)
{
    int i;
    for ( i= 0;  i < (sizeof(batt_msgid) / sizeof(uint32_t));  i++)
    {
        // if ((id & 0x1FFFFFFF) == FOTA_msgid[i])
        if (id == batt_msgid[i])//不做位计算,直接比对原值
        {
            return 1;
        }
    }
    return 0;
}


ft_battsys_info batt_sys = {1, {{0}}};

static uint8_t last_packno_57A = 0, tempmsg_cnt = 0;//上一次包号 N值
static uint8_t last_packno_575 = 0, batt_cnt_575 = 0;
static uint8_t last_packno_576 = 0, batt_cnt_576 = 0;
static uint8_t last_packno_577 = 0, batt_cnt_577 = 0;
static uint8_t last_packno_578 = 0, batt_cnt_578 = 0;


//check 0x570,0x575,0x576,0x577,0x578,0x57A,0x57C,0x531
void ft_check_batt_signal(ft_info_t *ftinf, uint32_t msid)
{
    uint16_t cell_volt1, cell_volt2, cell_volt3;
    uint8_t pack_no = 0;

    // log_o( LOG_FOTON , "batt 0x%x",msid);
    if (msid == 0x531) { //0x531 电池管理系统数量、动力蓄电池包个数
        uint8_t batt_packnum = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_531_PACK_SUM]);
        if (batt_packnum > 15)
        {
            batt_packnum = 15;
        }
        ftinf->batt.batt_packnum = batt_packnum;
        batt_sys.batt_sys_cnt = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_531_BMS_SUM]);
        if (batt_sys.batt_sys_cnt == 0) {
            batt_sys.batt_sys_cnt = 1;
        }
    } else if (msid == 0x57C) { //0x57C 电池编码
        pack_no = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_57C_BattPackNo]);
        if (pack_no > (sizeof(ftinf->batt.batt_pack)/sizeof(batt_pack_t)) || pack_no == 0) {
            return; // 包号越界保护 [1,15]
        }

        uint8_t batt_sysno = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_57C_BMSNo]);
        if (batt_sysno > batt_sys.batt_sys_cnt || batt_sysno == 0) {// 电池系统号越界保护
            return;
        }
        
        uint8_t msgno = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_57C_MsgNo]);
        if (msgno == 0) {
            return;
        }
        batt_sys.batt_sys[batt_sysno -1].batt_packcnt = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_57C_BMSNoBattPackSUM]);
        batt_sys.batt_sys[batt_sysno -1].batt_pack[pack_no -1].batt_packid = pack_no;

        // 注意：矩阵描述"左数第（K-1）+1位"表明是大端序，高位字节在前
        uint8_t base_index = (msgno - 1) * 6;
        
        // 按照大端序存储：先接收到的字节存储在数组的前面（左数）
        batt_sys.batt_sys[batt_sysno -1].batt_pack[pack_no -1].batt_code[base_index + 0] = 
            (dbc_get_signal_busval(ftinf->batt.info[FT_BATT_BMS_57C_PackNo_K1_1]) > 0xFA) ? 0xFE : dbc_get_signal_busval(ftinf->batt.info[FT_BATT_BMS_57C_PackNo_K1_1]);
        batt_sys.batt_sys[batt_sysno -1].batt_pack[pack_no -1].batt_code[base_index + 1] = 
            (dbc_get_signal_busval(ftinf->batt.info[FT_BATT_BMS_57C_PackNo_K1_2]) > 0xFA) ? 0xFE : dbc_get_signal_busval(ftinf->batt.info[FT_BATT_BMS_57C_PackNo_K1_2]);
        batt_sys.batt_sys[batt_sysno -1].batt_pack[pack_no -1].batt_code[base_index + 2] = 
            (dbc_get_signal_busval(ftinf->batt.info[FT_BATT_BMS_57C_PackNo_K1_3]) > 0xFA) ? 0xFE : dbc_get_signal_busval(ftinf->batt.info[FT_BATT_BMS_57C_PackNo_K1_3]);
        batt_sys.batt_sys[batt_sysno -1].batt_pack[pack_no -1].batt_code[base_index + 3] = 
            (dbc_get_signal_busval(ftinf->batt.info[FT_BATT_BMS_57C_PackNo_K1_4]) > 0xFA) ? 0xFE : dbc_get_signal_busval(ftinf->batt.info[FT_BATT_BMS_57C_PackNo_K1_4]);
        batt_sys.batt_sys[batt_sysno -1].batt_pack[pack_no -1].batt_code[base_index + 4] = 
            (dbc_get_signal_busval(ftinf->batt.info[FT_BATT_BMS_57C_PackNo_K1_5]) > 0xFA) ? 0xFE : dbc_get_signal_busval(ftinf->batt.info[FT_BATT_BMS_57C_PackNo_K1_5]);
        batt_sys.batt_sys[batt_sysno -1].batt_pack[pack_no -1].batt_code[base_index + 5] = 
            (dbc_get_signal_busval(ftinf->batt.info[FT_BATT_BMS_57C_PackNo_K1_6]) > 0xFA) ? 0xFE : dbc_get_signal_busval(ftinf->batt.info[FT_BATT_BMS_57C_PackNo_K1_6]);

        batt_sys.batt_sys[batt_sysno -1].batt_pack[pack_no -1].batt_recvok |= (1 << (msgno - 1));
    } else if (msid == 0x57A) { //0x57A 探针温度值
        pack_no = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_57A_BattPackNo]);
        if (pack_no > (sizeof(ftinf->batt.batt_pack)/sizeof(batt_pack_t)) || pack_no == 0) {
            return; // 包号越界保护
        }
        tempmsg_cnt = dbc_get_signal_curr_value(ftinf->batt.temp_25[FT_BATT_BMS_57A_MsgNo]);//[1,50]
        if (tempmsg_cnt > CEIL_DIV(ftinf->batt.batt_pack[pack_no -1].temp_cnt, 6) || tempmsg_cnt == 0) {//包号变更或 N换算单体总数超过最大值
            tempmsg_cnt = 0;
            return; // 包号越界保护
        }
        last_packno_57A = pack_no;

        ftinf->batt.batt_pack[pack_no -1].point_temp[6 * (tempmsg_cnt -1) + 0] = (dbc_get_signal_from_id(ftinf->batt.temp_25[FT_BATT_57A_1_temppoint_temp])->invalid) 
            ? 0xFE: dbc_get_signal_busval(ftinf->batt.temp_25[FT_BATT_57A_1_temppoint_temp]);
        ftinf->batt.batt_pack[pack_no -1].point_temp[6 * (tempmsg_cnt -1) + 1] = (dbc_get_signal_from_id(ftinf->batt.temp_25[FT_BATT_57A_2_temppoint_temp])->invalid) 
            ? 0xFE: dbc_get_signal_busval(ftinf->batt.temp_25[FT_BATT_57A_2_temppoint_temp]);
        ftinf->batt.batt_pack[pack_no -1].point_temp[6 * (tempmsg_cnt -1) + 2] = (dbc_get_signal_from_id(ftinf->batt.temp_25[FT_BATT_57A_3_temppoint_temp])->invalid) 
            ? 0xFE: dbc_get_signal_busval(ftinf->batt.temp_25[FT_BATT_57A_3_temppoint_temp]);
        ftinf->batt.batt_pack[pack_no -1].point_temp[6 * (tempmsg_cnt -1) + 3] = (dbc_get_signal_from_id(ftinf->batt.temp_25[FT_BATT_57A_4_temppoint_temp])->invalid) 
            ? 0xFE: dbc_get_signal_busval(ftinf->batt.temp_25[FT_BATT_57A_4_temppoint_temp]);
        ftinf->batt.batt_pack[pack_no -1].point_temp[6 * (tempmsg_cnt -1) + 4] = (dbc_get_signal_from_id(ftinf->batt.temp_25[FT_BATT_57A_5_temppoint_temp])->invalid) 
            ? 0xFE: dbc_get_signal_busval(ftinf->batt.temp_25[FT_BATT_57A_5_temppoint_temp]);
        ftinf->batt.batt_pack[pack_no -1].point_temp[6 * (tempmsg_cnt -1) + 5] = (dbc_get_signal_from_id(ftinf->batt.temp_25[FT_BATT_57A_6_temppoint_temp])->invalid) 
            ? 0xFE: dbc_get_signal_busval(ftinf->batt.temp_25[FT_BATT_57A_6_temppoint_temp]);
    } else if (msid == 0x570) { //0x570 电池电压、电流，并联单元（单体）
        pack_no = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_570_BattPackNo]);
        if (pack_no > (sizeof(ftinf->batt.batt_pack)/sizeof(batt_pack_t)) || pack_no == 0) {
            return;
        }
        ftinf->batt.batt_pack[pack_no -1].batt_packno = pack_no;
        ftinf->batt.batt_pack[pack_no -1].voltage = ftinf->batt.info[FT_BATT_BMS_570_BattPackVolt] ?
            ((dbc_get_signal_from_id(ftinf->batt.info[FT_BATT_BMS_570_BattPackVolt])->invalid) ? \
            0xfffe : dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_570_BattPackVolt]) * 10 ): 0xffff;
        ftinf->batt.batt_pack[pack_no -1].current = ftinf->batt.info[FT_BATT_BMS_570_BattPackCur] ?
            ((dbc_get_signal_from_id(ftinf->batt.info[FT_BATT_BMS_570_BattPackCur])->invalid) ? \
            0xfffe : dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_570_BattPackCur]) * 10 + 30000): 0xffff;
        ftinf->batt.batt_pack[pack_no -1].cell_cnt = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_570_MiniParallelUnit_SUM]);
        ftinf->batt.batt_pack[pack_no -1].temp_cnt = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_570_TempSamplingPoint_SUM]);
    } else if (msid == 0x575) { //0x575 单体电压
        pack_no = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_575_BattPackNo]);
        if (pack_no > (sizeof(ftinf->batt.batt_pack)/sizeof(batt_pack_t)) || pack_no == 0) {
            return;
        }
        batt_cnt_575 = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_575_MsgNo]);//N值[1,50]
        if (batt_cnt_575 > CEIL_DIV(ftinf->batt.batt_pack[pack_no -1].cell_cnt, 12) || batt_cnt_575 == 0) {
            // log_o( LOG_FOTON , "batt info ==== %d %d",CEIL_DIV(ftinf->batt.batt_pack[pack_no -1].cell_cnt, 12),batt_cnt_575);
            batt_cnt_575 = 0;
            return;
        }
        last_packno_575 = pack_no;
        
        cell_volt1 = (dbc_get_signal_from_id(ftinf->batt.info[FT_BATT_12N1_1_cell_voltage])->invalid) ? 0xFFFE: dbc_get_signal_busval(ftinf->batt.info[FT_BATT_12N1_1_cell_voltage]);
        cell_volt2 = (dbc_get_signal_from_id(ftinf->batt.info[FT_BATT_12N1_2_cell_voltage])->invalid) ? 0xFFFE: dbc_get_signal_busval(ftinf->batt.info[FT_BATT_12N1_2_cell_voltage]);
        cell_volt3 = (dbc_get_signal_from_id(ftinf->batt.info[FT_BATT_12N1_3_cell_voltage])->invalid) ? 0xFFFE: dbc_get_signal_busval(ftinf->batt.info[FT_BATT_12N1_3_cell_voltage]);
        
        // 赋值到ftinf结构体中的cell_volt数组
        ftinf->batt.batt_pack[pack_no -1].cell_volt[12 * (batt_cnt_575 -1) + 0] = cell_volt1;
        ftinf->batt.batt_pack[pack_no -1].cell_volt[12 * (batt_cnt_575 -1) + 1] = cell_volt2;
        ftinf->batt.batt_pack[pack_no -1].cell_volt[12 * (batt_cnt_575 -1) + 2] = cell_volt3;
    } else if (msid == 0x576) { 
        pack_no = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_576_BattPackNo]);
        if (pack_no > (sizeof(ftinf->batt.batt_pack)/sizeof(batt_pack_t)) || pack_no == 0) {
            return;
        }
        
        batt_cnt_576 = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_576_MsgNo]);//N值[1,50]
        if (batt_cnt_576 > CEIL_DIV(ftinf->batt.batt_pack[pack_no -1].cell_cnt, 12) || batt_cnt_576 == 0) {
            batt_cnt_576 = 0;
            return;
        }
        last_packno_576 = pack_no;
        
        cell_volt1 = (dbc_get_signal_from_id(ftinf->batt.info[FT_BATT_12N1_4_cell_voltage])->invalid) ? 0xFFFE : dbc_get_signal_busval(ftinf->batt.info[FT_BATT_12N1_4_cell_voltage]);
        cell_volt2 = (dbc_get_signal_from_id(ftinf->batt.info[FT_BATT_12N1_5_cell_voltage])->invalid) ? 0xFFFE : dbc_get_signal_busval(ftinf->batt.info[FT_BATT_12N1_5_cell_voltage]);
        cell_volt3 = (dbc_get_signal_from_id(ftinf->batt.info[FT_BATT_12N1_6_cell_voltage])->invalid) ? 0xFFFE : dbc_get_signal_busval(ftinf->batt.info[FT_BATT_12N1_6_cell_voltage]);

        ftinf->batt.batt_pack[pack_no -1].cell_volt[12 * (batt_cnt_576 -1) + 3] = cell_volt1;
        ftinf->batt.batt_pack[pack_no -1].cell_volt[12 * (batt_cnt_576 -1) + 4] = cell_volt2;
        ftinf->batt.batt_pack[pack_no -1].cell_volt[12 * (batt_cnt_576 -1) + 5] = cell_volt3;
    } else if (msid == 0x577) { 
        pack_no = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_577_BattPackNo]);
        if (pack_no > (sizeof(ftinf->batt.batt_pack)/sizeof(batt_pack_t)) || pack_no == 0) {
            return;
        }
        batt_cnt_577 = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_577_MsgNo]);//N值[1,50]
        if (batt_cnt_577 > CEIL_DIV(ftinf->batt.batt_pack[pack_no -1].cell_cnt, 12) || batt_cnt_577 == 0) {
            batt_cnt_577 = 0;
            return;
        }
        last_packno_577 = pack_no;
        
        cell_volt1 = (dbc_get_signal_from_id(ftinf->batt.info[FT_BATT_12N1_7_cell_voltage])->invalid) ? 0xFFFE : dbc_get_signal_busval(ftinf->batt.info[FT_BATT_12N1_7_cell_voltage]);
        cell_volt2 = (dbc_get_signal_from_id(ftinf->batt.info[FT_BATT_12N1_8_cell_voltage])->invalid) ? 0xFFFE : dbc_get_signal_busval(ftinf->batt.info[FT_BATT_12N1_8_cell_voltage]);
        cell_volt3 = (dbc_get_signal_from_id(ftinf->batt.info[FT_BATT_12N1_9_cell_voltage])->invalid) ? 0xFFFE : dbc_get_signal_busval(ftinf->batt.info[FT_BATT_12N1_9_cell_voltage]);
              
        ftinf->batt.batt_pack[pack_no -1].cell_volt[12 * (batt_cnt_577 -1) + 6] = cell_volt1;
        ftinf->batt.batt_pack[pack_no -1].cell_volt[12 * (batt_cnt_577 -1) + 7] = cell_volt2;
        ftinf->batt.batt_pack[pack_no -1].cell_volt[12 * (batt_cnt_577 -1) + 8] = cell_volt3;
    } else if (msid == 0x578) { 
        pack_no = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_578_BattPackNo]);
        if (pack_no > (sizeof(ftinf->batt.batt_pack)/sizeof(batt_pack_t)) || pack_no == 0) {
            return;
        }
        
        batt_cnt_578 = dbc_get_signal_curr_value(ftinf->batt.info[FT_BATT_BMS_578_MsgNo]);//N值[1,50]
        if (batt_cnt_578 > CEIL_DIV(ftinf->batt.batt_pack[pack_no -1].cell_cnt, 12) || batt_cnt_578 == 0) {
            batt_cnt_578 = 0;
            return;
        }
        last_packno_578 = pack_no;
        
        cell_volt1 = (dbc_get_signal_from_id(ftinf->batt.info[FT_BATT_12N1_10_cell_voltage])->invalid) ? 0xFFFE : dbc_get_signal_busval(ftinf->batt.info[FT_BATT_12N1_10_cell_voltage]);
        cell_volt2 = (dbc_get_signal_from_id(ftinf->batt.info[FT_BATT_12N1_11_cell_voltage])->invalid) ? 0xFFFE : dbc_get_signal_busval(ftinf->batt.info[FT_BATT_12N1_11_cell_voltage]);
        cell_volt3 = (dbc_get_signal_from_id(ftinf->batt.info[FT_BATT_12N1_12_cell_voltage])->invalid) ? 0xFFFE : dbc_get_signal_busval(ftinf->batt.info[FT_BATT_12N1_12_cell_voltage]);
        
        ftinf->batt.batt_pack[pack_no -1].cell_volt[12 * (batt_cnt_578 -1) +  9] = cell_volt1;
        ftinf->batt.batt_pack[pack_no -1].cell_volt[12 * (batt_cnt_578 -1) + 10] = cell_volt2;
        ftinf->batt.batt_pack[pack_no -1].cell_volt[12 * (batt_cnt_578 -1) + 11] = cell_volt3;
    }
}

void ft_batt_info_clear(ft_info_t *ftinf)
{
    for (uint8_t i = 0; i < (sizeof(ftinf->batt.batt_pack)/sizeof(batt_pack_t)); i++) {
        for (uint32_t j = 0; j < (sizeof(ftinf->batt.batt_pack[0].cell_volt)/sizeof(uint16_t)); j++) {
            ftinf->batt.batt_pack[i].cell_volt[j] = 0xFFFF;
        }
        
        memset(ftinf->batt.batt_pack[i].point_temp, 0xFF, sizeof(ftinf->batt.batt_pack[i].point_temp));
        
        // 初始化其他字段
        ftinf->batt.batt_pack[i].batt_packno = i+1;
        ftinf->batt.batt_pack[i].voltage = 0;
        ftinf->batt.batt_pack[i].current = 0;
    }
}


void ft_init_batt_info(ft_info_t *ftinf)
{
    if (ftinf == NULL) {
        return;
    }
    
    for (uint8_t i = 0; i < (sizeof(ftinf->batt.batt_pack)/sizeof(batt_pack_t)); i++) {
        for (uint32_t j = 0; j < (sizeof(ftinf->batt.batt_pack[0].cell_volt)/sizeof(uint16_t)); j++) {
            ftinf->batt.batt_pack[i].cell_volt[j] = 0xFFFF;
        }
        
        memset(ftinf->batt.batt_pack[i].point_temp, 0xFF, sizeof(ftinf->batt.batt_pack[i].point_temp));
        
        // 初始化其他字段
        ftinf->batt.batt_pack[i].batt_packno = i+1;
        ftinf->batt.batt_pack[i].voltage = 0;
        ftinf->batt.batt_pack[i].current = 0;
        ftinf->batt.batt_pack[i].cell_cnt = 1;
        ftinf->batt.batt_pack[i].temp_cnt = 1;
    }
    
    ftinf->batt.batt_packnum = 1;
    last_packno_575 =0;
    last_packno_576=0;
    last_packno_577=0;
    last_packno_578=0;
    last_packno_57A=0;

    log_o( LOG_FOTON , "init batt info");
}


//获取电池管理系统数
uint8_t ft_get_batt_system_cnt(void)
{
	return batt_sys.batt_sys_cnt;
}


//获取电池管理系统对应动力蓄电池包个数
uint8_t ft_get_batt_pack_cnt(uint8_t sysno)
{
	return batt_sys.batt_sys[sysno -1].batt_packcnt;
}

/**
 * @brief 获取电池编码
 * @param sysno 电池管理系统号 [1-7]
 * @param pack_no 电池包号 [1-15]
 * @param batt_code 输出参数，用于存储电池编码的缓冲区（至少24字节）
 * @return 是否成功获取（0xff-成功，0-失败，中间值-未完整接收）
 */
uint8_t ft_get_batt_code(uint8_t sysno, uint8_t pack_no, uint8_t* batt_code)
{
    if (batt_code == NULL) {
        return 0;
    }
    
    if (sysno == 0 || sysno > batt_sys.batt_sys_cnt || 
        pack_no == 0 || pack_no > batt_sys.batt_sys[sysno - 1].batt_packcnt) {
        return 0;
    }
    
    batt_pack *pack = &batt_sys.batt_sys[sysno - 1].batt_pack[pack_no - 1];
    
    uint8_t expected_mask = 0x0F; 
    if ((pack->batt_recvok & expected_mask) != expected_mask) {
        return (pack->batt_recvok & 0x0F); // 编码未完整接收
    }

    memcpy(batt_code, pack->batt_code, sizeof(pack->batt_code));
    return 0xff; // 成功
}

/**
 * @brief 打印电池系统信息
 * @param ftinf 电池信息结构体指针
 */
void ft_print_batt_debug_info(ft_info_t *ftinf,uint8_t mode)
{
    if (ftinf == NULL) {
        printf("ftinf is NULL!\n");
        return;
    }
    
    printf("========== 电池系统调试信息 ==========\n\n");
    
    switch (mode)
    {
    case 0:{
        // 1. 打印电池管理系统信息
        printf("1. (batt_sys):\n");
        printf("   batt_sys_cnt: %u\n", batt_sys.batt_sys_cnt);
        
        for (uint8_t sysno = 0; sysno < batt_sys.batt_sys_cnt; sysno++) {
            printf("   sysno(%d): batt_packcnt=%u\n", sysno + 1, batt_sys.batt_sys[sysno].batt_packcnt);
            
            for (uint8_t packno = 0; packno < batt_sys.batt_sys[sysno].batt_packcnt; packno++) {
                batt_pack *pack = &batt_sys.batt_sys[sysno].batt_pack[packno];
                printf("     包%d: ID=%u, 接收状态=0x%02X\n", 
                    packno + 1, pack->batt_packid, pack->batt_recvok);
                
                // 打印电池编码
                printf("       电池编码: ");
                for (int i = 0; i < 24; i++) {
                    printf("%02X ", pack->batt_code[i]);
                    // if ((i + 1) % 6 == 0) printf(" "); // 每6字节空格分隔
                }
                printf("\n");
                
                // 检查编码完整性
                uint8_t expected_mask = 0x0F;
                if ((pack->batt_recvok & expected_mask) == expected_mask) {
                    printf("       编码状态: 完整接收\n");
                } else {
                    printf("       编码状态: 未完成 (缺少消息段:");
                    for (int i = 0; i < 4; i++) {
                        if (!(pack->batt_recvok & (1 << i))) {
                            printf(" %d", i + 1);
                        }
                    }
                    printf(")\n");
                }
            }
        }
        printf("\n");
    }
        break;
    case 1:{
        // 1. 打印电池包基本信息
        printf("1. 电池包基本信息 (ftinf->batt):\n");
        printf("   电池包总数: %u\n", ftinf->batt.batt_packnum);

        for (uint8_t i = 0; i < ftinf->batt.batt_packnum; i++) {
            batt_pack_t *pack = &ftinf->batt.batt_pack[i];
            printf("   包%d:\n", i + 1);
            printf("     包号: %u\n", pack->batt_packno);
            printf("     电压: %d mV\n", pack->voltage);
            printf("     电流: %d mA\n", pack->current);
            printf("     单体数量: %u\n", pack->cell_cnt);
            printf("     温度探针数量: %u\n", pack->temp_cnt);
            
            // 详细打印所有单体电压
            printf("     单体电压详细信息:\n");
            if (pack->cell_cnt > 0) {
                for (uint32_t j = 0; j < pack->cell_cnt; j++) {
                    if (j % 12 == 0) {
                        printf("       ");
                    }
                    
                    if (pack->cell_volt[j] == 0xFFFE) {
                        printf(" INVAL");
                    } else {
                        printf(" %5.2fV", pack->cell_volt[j] / 1000.0);
                    }
                    
                    if ((j + 1) % 12 == 0 || j == pack->cell_cnt - 1) {
                        printf("\n");
                    }
                }
            } else {
                printf("       无单体电压数据\n");
            }
            
            // 电压统计信息
            float min_volt = 1000.0f, max_volt = 0.0f, sum_volt = 0.0f;
            uint32_t valid_volt_count = 0;
            for (uint32_t j = 0; j < pack->cell_cnt; j++) {
                if (pack->cell_volt[j] != 0xEA61) {
                    float volt = pack->cell_volt[j] / 1000.0f;
                    if (volt < min_volt) min_volt = volt;
                    if (volt > max_volt) max_volt = volt;
                    sum_volt += volt;
                    valid_volt_count++;
                }
            }
            if (valid_volt_count > 0) {
                printf("       电压统计: 最小=%.2fV, 最大=%.2fV, 平均=%.2fV, 压差=%.2fV\n",
                    min_volt, max_volt, sum_volt / valid_volt_count, max_volt - min_volt);
            }
            
            printf("\n");
        }
    }
        break;
    case 2:{
        // 2. 打印电池包基本信息
        printf("2. 电池包基本信息 (ftinf->batt):\n");
        printf("   电池包总数: %u\n", ftinf->batt.batt_packnum);
            // 详细打印所有温度值
        for (uint8_t i = 0; i < ftinf->batt.batt_packnum; i++) {
            batt_pack_t *pack = &ftinf->batt.batt_pack[i];
            printf("   包%d:\n", i + 1);
            printf("     包号: %u\n", pack->batt_packno);
            printf("     温度探针数量: %u\n", pack->temp_cnt);

            printf("     温度探针详细信息:\n");
            if (pack->temp_cnt > 0) {
                for (uint32_t j = 0; j < pack->temp_cnt; j++) {
                    if (j % 10 == 0) {
                        printf("       ");
                    }
                    
                    if (pack->point_temp[j] == 0xFB) {
                        printf(" INVALID");
                    } else {
                        printf(" %3d°C", pack->point_temp[j] - 40); // 温度值偏移
                    }
                    
                    if ((j + 1) % 10 == 0 || j == pack->temp_cnt - 1) {
                        printf("\n");
                    }
                }
                
                // 计算温度统计信息
                int16_t min_temp = 200, max_temp = -100, sum_temp = 0;
                uint32_t valid_temp_count = 0;
                for (uint32_t j = 0; j < pack->temp_cnt; j++) {
                    if (pack->point_temp[j] != 0xFB) {
                        int16_t temp = pack->point_temp[j] - 40;
                        if (temp < min_temp) min_temp = temp;
                        if (temp > max_temp) max_temp = temp;
                        sum_temp += temp;
                        valid_temp_count++;
                    }
                }
                if (valid_temp_count > 0) {
                    printf("       温度统计: 最小=%d°C, 最大=%d°C, 平均=%.1f°C\n", 
                        min_temp, max_temp, (float)sum_temp / valid_temp_count);
                }
            } else {
                printf("       无温度数据\n");
            }
        }
    }
        break;
    case 3:{
        // 3. 打印计数器状态
        printf("3. 数据接收计数器状态:\n");
        printf("   57A计数器: packno=%u, count=%u\n", last_packno_57A, tempmsg_cnt);
        printf("   575计数器: packno=%u, count=%u\n", last_packno_575, batt_cnt_575);
        printf("   576计数器: packno=%u, count=%u\n", last_packno_576, batt_cnt_576);
        printf("   577计数器: packno=%u, count=%u\n", last_packno_577, batt_cnt_577);
        printf("   578计数器: packno=%u, count=%u\n", last_packno_578, batt_cnt_578);
        
        printf("========== 调试信息结束 ==========\n\n");
    }
        break;
    default:
        break;
    }


}

/**
 * @brief 简化的电池信息打印
 */
void ft_print_batt_basic_info(ft_info_t *ftinf)
{
    if (ftinf == NULL) return;
    
    printf("BATT: packs=%u", ftinf->batt.batt_packnum);
    for (uint8_t i = 0; i < ftinf->batt.batt_packnum; i++) {
        batt_pack_t *pack = &ftinf->batt.batt_pack[i];
        printf(" | P%d: %.1fV %dA %dcells", 
               pack->batt_packno,
               pack->voltage / 1000.0,
               pack->current,
               pack->cell_cnt);
    }
    printf("\n");
}
