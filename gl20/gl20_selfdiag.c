#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "error.h"
#include "log.h"
#include "list.h"
#include "dbc.h"
#include "can.h"
#include "shell.h"
#include "gl20_selfdiag.h"


static MainParam    Selfdiag_MainParam = MainParam_init_default;
static VehicleParam Selfdiag_VehicleParam = VehicleParam_init_zero;
static uint8_t selfdiag_buf[PACK_SELFDIAG_DATA_LEN_MAX] = {0};
static int canact = 0;
static selfdiag_msg_t   selfdiag_info;
static selfdiag_msg_t   local_selfdiag = {0};
static int selfdiag_rpt = 0;


int gl20_selfdiag_data_init(void)
{
    uint16_t selfmsg = 0;
    int ret = 0;
    memset((void*)&selfdiag_info, 0x0,sizeof(selfdiag_msg_t));
    if(param_get_by_id_u16(PARA_CFG_GL20_SELFDIAG_ST, &selfmsg))
    {
       ERROR("Fail to selfdiag msg");
       ret = -1;
    }

    local_selfdiag.ErrorMsg  = selfdiag_info.ErrorMsg;
    return ret;
}

uint16_t gl20_get_selfdiag_msg(void)
{
    return selfdiag_info.ErrorMsg;
}


static int gl20_set_selfdiag_msg(uint16_t setmsg)
{
    if(selfdiag_info.ErrorMsg != setmsg )
    {
        selfdiag_info.ErrorMsg = setmsg;
        INFOR("ErrorMsg : %x", setmsg);
        if(param_set_by_id_u64(PARA_CFG_GL20_SELFDIAG_ST,setmsg,0))
        {
             ERROR("Fail to set selfdiag");
             return -1;
        }
    }
    return 0;
}


/**
 * 获取错误信息
 * 返回值：成功：0 失败：-1
 */
static int gl20_get_error_info(void)
{
    /*车辆点火执行诊断*/
    if(!get_kl15_st())
    {
        return -1;
    }

    /* 供电电压电量过低 */
    if(get_lowvoltage_st())
    {
       selfdiag_info.lowVoltage = 1;
    }
    else 
    {
       selfdiag_info.lowVoltage = 0;
    }

    /* 供电电压电量过高 */
    if(get_overvoltage_st())
    {
       selfdiag_info.highVoltage = 1;
    }
    else 
    {
       selfdiag_info.highVoltage = 0;
    }

    /* can1 bus off*/
    if(get_can1busoff_st())
    {
       selfdiag_info.canNetErr = 1;
    }
    else 
    {
       selfdiag_info.canNetErr = 0;
    }

    /* 定位天线故障 */
    if(get_gpsant_st())
    {
       selfdiag_info.gpsantErr = 1;
    }
    else 
    {
       selfdiag_info.gpsantErr = 0;
    }
    
    /* 模块（定位模组）故障 */
    if(get_gps_modle_st())
    {
       selfdiag_info.posModuleErr = 1;
    }
    else 
    {
       selfdiag_info.posModuleErr = 0;
    }

    /* 远程通信故障 */
    if(!get_rmt_online_st())
    {
       selfdiag_info.remoteComErr = 1;
    }
    else 
    {
       selfdiag_info.remoteComErr = 0;
    }

    /* EMMC故障 */
    if(gl20_get_emmcst() != EMMC_ST_OK)
    {
        selfdiag_info.emmcErr = 1;
    }
    else
    {
        selfdiag_info.emmcErr = 0;
    }
    
    /* TBOX内置电池故障*/
    if(get_batt_st() == HEALTH_BAD)
    {
        selfdiag_info.innerBatErr = 1;
    }
    else
    {
        selfdiag_info.innerBatErr = 0;
    }

    /* SIM 卡故障 */
    if(get_sim_st())
    {
       selfdiag_info.simErr = 1;
    }
    else 
    {
       selfdiag_info.simErr = 0;
    }

    /* 主电脱离(与整车电池断开) */
    if(!get_kl30_st())  /* 1 ：有主电; 0: 无主电*/
    {
       selfdiag_info.lostMainBat = 1;
    }
    else 
    {
       selfdiag_info.lostMainBat = 0;
    }

    /* TBOX电量低(内置电池)报警 */
    if(get_batt_st() == HEALTH_GOOD || 
       get_batt_st() == HEALTH_BAD)  /*确保备用电池存在*/
    {
        if(get_batt_vol() <= BATT_VOL_LOWWAR_VALUE)
        {
            selfdiag_info.tboxLowErr = 1;
            DEBUG("batt_vol: %d",get_batt_vol());
        }
    }
    else 
    {
       selfdiag_info.tboxLowErr = 0;
    }

    /* SD/FLASH 故障    */
    {
       selfdiag_info.sdOrFlashErr = 0;
    }
    
    /* 车内通讯故障         */
    if(get_can1_st() == CAN_ERROR_FRAME)
    {
        selfdiag_info.canBusComErr = 1;
    }
    else
    {
        selfdiag_info.canBusComErr = 0;
    }

    if(local_selfdiag.ErrorMsg != selfdiag_info.ErrorMsg)
    {
       selfdiag_rpt = 1;
       gl20_set_selfdiag_msg(selfdiag_info.ErrorMsg);
       local_selfdiag.ErrorMsg = selfdiag_info.ErrorMsg;
       ERROR("selfdiag_errmsg: %x",selfdiag_info.ErrorMsg);
    }
    
    return 0;
}

/* ------------------CAN callback------------------- */
static void
cancb_self_candata(unsigned event, long arg1, long arg2)
{
    if (event == CANEV_DATA)
    {
      
    }
    else if (event == CANEV_ACTIVE)
    {
        canact = 1;
        INFOR("CAN is active");
    }
    else if (event == CANEV_DEACTIVE)
    {
        canact = 0;
        INFOR("CAN is deactive");
    }
    else
    {
        //do nothing
    }
    return;
}
DECLARE_CANCB(self_candata);

/* ------------------DBC callback------------------- */
static int
dbccb_selfdiag_dbcdata(int event, long arg1, long arg2)
{
    int ret = 0;

    switch (event)
    {
        case DBC_EVENT_RELOAD:
             break;
        case DBC_EVENT_SURFIX:
            break;
            
        case DBC_EVENT_DEFINE:
            break;
     
        case DBC_EVENT_FINISHED:
            break;

        case DBC_EVENT_UPDATE:
            break;

        case DBC_EVENT_CANTAG: //p1:uptime(uint64_t*)
            {
                static uint64_t s_time = 0;
                uint64_t current_time;
                current_time = *((uint64_t *)arg1);

                if (0 == s_time)
                {
                    s_time = current_time;
                    INFOR("s_time is 0,get uptime:%" PRIu64, s_time);  
                }
                
                if((current_time - s_time) >= 1000) //处理自检信息
                {
                    s_time = current_time;  
                    gl20_get_error_info();
                }
            }
            break;
        
        default:
            break;
    }
    return ret;
}

DECLARE_DBCCB(selfdiag_dbcdata);



static int pb_selfdiag_data_set(VehicleParam_TboxSelfDiagnostic *des,  selfdiag_msg_t *selfdiag_msg)
{
    VehicleParam_TboxSelfDiagnostic *pobj = NULL;
    
    if(des)
    {
        pobj = des;
        if(selfdiag_msg->lowVoltage)
        {
            ERROR("lowVoltage");
            pobj->lowVoltageQuantity = TRUE;
            pobj->has_lowVoltageQuantity = 1;
        }
        
        if(selfdiag_msg->highVoltage)
        {
            ERROR("highVoltage");
            pobj->highVoltageQuantity = TRUE;
            pobj->has_highVoltageQuantity = 1;
        }
        
        if(selfdiag_msg->canNetErr)
        {
            ERROR("canNetErr");
            pobj->canNetErr = TRUE;
            pobj->has_canNetErr = 1;
        }
        
        if(selfdiag_msg->gpsantErr)
        {
            ERROR("gps ant err");
            pobj->positionAntennaErr = TRUE;
            pobj->has_positionAntennaErr = 1;
        }
        
        if(selfdiag_msg->posModuleErr)
        {
            ERROR("posModuleErr");
            pobj->positionModuleErr = TRUE;
            pobj->has_positionModuleErr = 1;
        }
        
        if(selfdiag_msg->remoteComErr)
        {
            ERROR("remoteComErr");
            pobj->remoteComErr = TRUE;
            pobj->has_remoteComErr = 1;
        }
        
        if(selfdiag_msg->emmcErr)
        {
            ERROR("canNetErr");
            pobj->emmcErr = TRUE;
            pobj->has_emmcErr = 1;
        }

        if(selfdiag_msg->innerBatErr)
        {
            ERROR("innerBatErr");
            pobj->innerBatErr = TRUE;
            pobj->has_innerBatErr = 1;
        }
        
        if(selfdiag_msg->simErr)
        {
            ERROR("simErr");
            pobj->simErr = TRUE;
            pobj->has_simErr = 1;
        }
        
        if(selfdiag_msg->lostMainBat)
        {
            ERROR("lostMainBat");
            pobj->lostMainBat = TRUE;
            pobj->has_lostMainBat = 1;
        }
        
        if(selfdiag_msg->tboxLowErr)
        {
            ERROR("tboxLowErr");
            pobj->tboxLowQuantity = TRUE;
            pobj->has_tboxLowQuantity = 1;
        }
        
        if(selfdiag_msg->sdOrFlashErr)
        {
            ERROR("sdOrFlashErr");
            pobj->sdOrFlashErr = TRUE;
            pobj->has_sdOrFlashErr = 1;
        }
        
        if(selfdiag_msg->canBusComErr)
        {
            ERROR("canBusComErr");
            pobj->canBusComErr = TRUE;
            pobj->has_canBusComErr = 1;
        }
    }   
    
    return 0;
}




static int gl20_selfdiag_CommandParam_set(VehicleParam_CommandParam *des)
{  
    VehicleParam_CommandParam *pobj = des;   

    if (pobj)
    {
        if (gl20_VehicleParam_CommandParam_set(pobj,
            VehicleParam_ServiceId_TBOX_SELF_DIAGNOSTIC,
            VehicleParam_CommandType_TRIGGER_UPSTEAM,
            0))
        {
            ERROR("gl20 selfdiag CommandParam set error");
            return -1;
        }
    }   
    return 0;
}


static int pb_selfdiag_transmit_data_set(uint8_t *buf)
{
    int ret = 0;
    VehicleParam *selfdiag_vehicleParam = &Selfdiag_VehicleParam;
    memset((void*)selfdiag_vehicleParam, 0, sizeof(VehicleParam));
   
	if (selfdiag_vehicleParam)
    {
        /* commandParam */
        if(gl20_selfdiag_CommandParam_set(&selfdiag_vehicleParam->commandParam))
        {
            ERROR( "selfdiag_CommandParam_set set error");
            return -1;
        }
        
        /* basicParam */
        selfdiag_vehicleParam->basicParam.vehicleType = VehicleParam_VehicleType_COMMERCIAL_CAR;
        selfdiag_vehicleParam->basicParam.IsEV = 1;
        selfdiag_vehicleParam->has_basicParam = 1;

        /* selfdiag_data */
        if(pb_selfdiag_data_set(&selfdiag_vehicleParam->tboxSelfDiagnostic, &selfdiag_info))
        {
            ERROR("pb_selfdiag_data_set set error");
            return -1;
        }
        
        selfdiag_vehicleParam->has_tboxSelfDiagnostic = 1;
        ret = gl20_pb_encode_vehicleparam(buf, PACK_SELFDIAG_DATA_LEN_MAX,selfdiag_vehicleParam);
	}

    return ret;
}



int gl20_selfdiag_set_pack(gl20_t *gl20)
{
    uint16_t len;
    char sequenceId[20] = {0};
    MainParam *selfdiag_MainParam = &Selfdiag_MainParam;

    memset(selfdiag_MainParam, 0, sizeof(MainParam));
    gl20_data_get_sequenceId(sequenceId, sizeof(sequenceId));
   
    gl20_pb_set_mainparam_basic(VehicleParamT, sequenceId, selfdiag_MainParam);
    gl20_pb_set_mainparam_oem(selfdiag_MainParam);
    
    if(pb_selfdiag_transmit_data_set(selfdiag_buf))
    {
        ERROR("gl20 pb_selfdiag_data_set set error");
        return -1;
    }
    
    /*Main打包*/
    len = sizeof(gl20->msg.buf_main);
    
    if(gl20_pb_encode(selfdiag_buf, gl20->msg.buf_main, &len,selfdiag_MainParam)){
        ERROR("main encode error");
        return -1;
    }
    return len;
}


int gl20_selfdiag_report(gl20_t *gl20)
{
    char pubtopic[200];
    int res = 0;
	RTCTIME time;
    tm_get_abstime(&time);
	
    if(!selfdiag_rpt)
    {
        return 0;
    }

    strcpy(pubtopic, "mqtt/server/topic/tbox_self_diagnostic");
    res = gl20_selfdiag_set_pack(gl20);
    if(res < 0)
    {
        ERROR("gl20 tbox_self_diag_set_pack error");
        return 1;
    }
	
	INFOR("report time: %04u-%02u-%02u  %02u:%02u:%02u",\
										  time.year, \
										  time.mon, \
										  time.mday, \
										  time.hour, \
										  time.min, \
										  time.sec);
//  if (datAckStat == DAT_ACK)
    {
        DDUMP( "GL20 self_diag report>>>>>>>>>>>>>up>>>>>>>>>>>>>>>",gl20->msg.buf_main,res);
        DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
        gl20->state.seq = gl20_get_packid();
        /*mqtt发布*/
        res = gl20_Mqtt_Publish( pubtopic,gl20->msg.buf_main, res, 1,gl20->state.seq);
        if (res == 0)
        {
            selfdiag_rpt = 0;
            gl20->state.wait = VehicleParam_ServiceId_TBOX_SELF_DIAGNOSTIC;
            gl20->state.waittime = time_ms64();
            DEBUG( "self_diag report socket send sucess");
        }
        else
        {
            ERROR( "self_diag send error, reset protocol");
            //return -1;
        }
    }
   
    return res;
}


/* set suspend shell CMD */

static int
shcmd_gl20_selfdiag_test(unsigned argc, const char **argv)
{
     sh_print("selfdiag_test\n");  
     selfdiag_rpt = 1;
     selfdiag_info.ErrorMsg = 0xFFFF;
     sh_print("selfdiag_rpt = %d\n",selfdiag_rpt);
     sh_leave(0);
}
DECLARE_SHCMD(gl20_selfdiag_test,
        "set trip",
        "Usage:trip test\n"
        "<gl20 trip\n");
