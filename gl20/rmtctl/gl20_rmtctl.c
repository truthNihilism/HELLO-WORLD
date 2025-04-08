#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <time.h>
#include "shell.h"
#include "param.h"
#include "systime.h"
#include "rtc.h"
#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include "gl20_pb_codec.h"
#include "gl20_prot.h"
#include "gl20_rmtctl.h"
#include "gl_fun_config.h"
#include "rmtctl_data.h"
#include "rmtctl_errcode.h"
#include "gl20_ConfigCode.h"
#include "schedule_data.h"
#include "schedule_charge.h"
#include "can.h"
#include "xpc.h"
#include "pkiinterface.h"
#include "gl20_pki.h"



static uint16_t rmtctl_flow_id = 0;
#define RMTCTL_ACK_TIMEOUT_MAX (20*1000 + 500)

#define UnixSec_2000_RMT  946656000

static rmtctl_command_ack rmtctl_ackdat[COMMANDID_MAX] = {0};


void renew_flow_id (void)
{
    rmtctl_flow_id++;
    if(!rmtctl_flow_id )
    {
        rmtctl_flow_id = 1;
    }
}


uint8_t get_flow_id (void)
{
    return rmtctl_flow_id; 
}



int rmtctl_commandparam_analysis(uint8_t parameters_count, VehicleParam_Parameter *parameter, rmtctl_cmd_param *rmtctlpar)
{
    VehicleParam_Parameter *item = NULL;
    uint8_t count = parameters_count;

    int i = 0;
    unsigned value = 0;
    int len = 0;

    if(!parameter)
    {
         INFOR("parameter is NULL ");
         return 0;
    }
	
    for(i = 0; i < count; i++)
    {
       item = &parameter[i];
       if(strcmp(item->key,"duration") == 0)        /*时间*/
       {
          value =  item->intVal;
          rmtctlpar->commonparam.duration = value;
          len += 2;
          INFOR("duration: %d ",value);
       }
       else if(strcmp(item->key,"temperature") == 0)/*温度*/
       {
          value =  item->intVal;
          rmtctlpar->commonparam.temper = value;
          len += 1;
          INFOR("temperature: %d ",value);
       }
       else if(strcmp(item->key,"level") == 0)      /*等级*/
       {
          value =  item->intVal;
          rmtctlpar->commonparam.level = value;
          INFOR("level: %d ",value);
          len += 1;
       }
       else if(strcmp(item->key,"target") == 0)
       {
          value =  item->intVal;
          rmtctlpar->commonparam.target = value;
          len += 1;
          INFOR("target: %d ",value);
       }
       else if(strcmp(item->key,"pm25") == 0)
       {
          value =  item->intVal;
          rmtctlpar->commonparam.pm25_val = value;
          len += 2;
          INFOR("pm25: %d ",value);
       }
       else if(strcmp(item->key,"moveType") == 0)
       {
          value =  item->intVal;
          rmtctlpar->commonparam.movetype = value;
          len += 1;
          INFOR("moveType: %d ",value);
       }
       else if(strcmp(item->key,"taskType") == 0)
       {
          value =  item->intVal;
          rmtctlpar->commonparam.taskType = value;
          len += 1;
          INFOR("taskType: %d ",value);
       }
       else if(strcmp(item->key,"latitude") == 0)
       {
          value =  item->intVal;
          rmtctlpar->commonparam.latitude = value;
          len += 4;
          INFOR("latitude: %d ",value);
       }
       else if(strcmp(item->key,"longitude") == 0)
       {
          value =  item->intVal;
          rmtctlpar->commonparam.longitude = value;
          len += 4;
          INFOR("longitude: %d ",value);
       }
       else if(strcmp(item->key,"startID") == 0)
       {
          value =  item->intVal;
          rmtctlpar->commonparam.startID = value;
          len += 1;
          INFOR("startID: %d ",value);
       }
       else if(strcmp(item->key,"endID") == 0)
       {
          value =  item->intVal;
          rmtctlpar->commonparam.endID = value;
          len += 1;
          INFOR("endID: %d ",value);
       }
       else if(strcmp(item->key,"heading") == 0)
       {
          value =  item->intVal;
          rmtctlpar->commonparam.heading = value;
          len += 2;
          INFOR("heading: %d ",value);
       }
    }
    rmtctlpar->paramLen = len;
    INFOR("paramLen: %d ",rmtctlpar->paramLen);
    return len;
}

/*通用参数*/
static int rmtctl_cmd_commandparam(VehicleParam_CommandParam *commandparam, rmtctl_cmd_param *param)
{
    int param_len = 0;

    if(!commandparam || (!commandparam->parameters_count))
    {
         ERROR("parameters_count is 0 ");
         return -1;
    }

    param_len = rmtctl_commandparam_analysis(commandparam->parameters_count,commandparam->parameters,param);

    if(param_len == 0)
    {    
         ERROR("parameters param_len is 0");
         return -1;
    }
    
    return 0;
}


int rmtctl_command_send_handle(rmtctl_command_Func_Id            command_id, rmtctl_cmd_param   command_param, rmtctl_command_ack   *command_ack)
{
   int retv = 0;
   unsigned code = 0;
   unsigned ackcnt = 0;
   st_rmt_cmd_type command_dat = {0};
   renew_flow_id(); //更新流水号

   code = MPU_CMD_RMT;
   command_dat.sender = 1;
   command_dat.flow_id = get_flow_id();
   command_dat.code = command_id;
   command_dat.subfunc_flag = 0;

   if(command_param.paramLen)
   {
       command_param.paramLen = sizeof(command_param.commonparam);
       memcpy(command_dat.buf,&command_param.commonparam,command_param.paramLen);
       command_dat.size = command_param.paramLen;
   }
   IDUMP("CMD SEND:",&command_dat,sizeof(command_dat));
   errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, (unsigned)sizeof(command_dat), (void*)&command_dat, sizeof(command_dat));

   if(errno || retv)
   {
      ERROR("xpc_call remote_cmd = %d : error :%d,retv = %d \n",command_id, errno, retv);
      rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_COMMUNICATION_ERROR, command_ack); //执行结果响应ACK
      return -1;
   }

   ackcnt = command_ack->ackcnt % ACKMSG_MAX;
   rmtctl_ack_msg_t *ack = &command_ack->ackmsg[ackcnt];
   ack->times = time_ms64() + RMTCTL_ACK_TIMEOUT_MAX *(ackcnt + 1);
   ack->flow_id = get_flow_id();
   ack->comd_id = command_id;
   ack->stat = RMTCTL_WAITACK;
   command_ack->ackcnt++;

   INFOR("xpc_call remote_cmd ok ackcnt = %d, cmd = %d, error :%d\n",command_ack->ackcnt, command_id, errno);

   return 0;

}

/*unlock_door handle*/
static int rmtctl_cmd_unlock_door(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{

   INFOR("rx tsp2.0 unlock_door sequence_id:(%s): ",commandack->sequenceId);

   rmtctl_cmd_param command_param = {0};

   if(get_funconfig_value(FUNC_DOORLOCK_SWITCH) != Enable)
   {
       ERROR("gl20 remote find_car switch not enable");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SUBFUNCTION_DISEABLE, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return -1;
   }

   if(rmtctl_command_send_handle(RMT_FUNC_ID_UNLOCK,command_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;
   return 0;
}

/*lock_door handle*/
static int rmtctl_cmd_lock_door(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{

   INFOR("rx tsp2.0 lock_door sequence_id:(%s): ",commandack->sequenceId);
   rmtctl_cmd_param command_param = {0};
  
   if(get_funconfig_value(FUNC_DOORLOCK_SWITCH) != Enable)
   {
       ERROR("gl20 remote find_car switch not enable");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SUBFUNCTION_DISEABLE, commandack); //执行结果响应ACK
       *stat = RMTCTL_TERMINATE_PROGRESS;
       return -1;
   }

   if(rmtctl_command_send_handle(RMT_FUNC_ID_LOCK,command_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   
   *stat = RMTCTL_SEND_CTRLCMD_TO_MCU;
   return 0;
}

/*find_car handle*/
static int rmtctl_cmd_find_car(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
    rmtctl_cmd_param command_param = {0};

    INFOR("rx tsp2.0 find_car sequence_id:(%s): ",commandack->sequenceId);
    
    if(get_funconfig_value(FUNC_RMTCTL_FINDCAR_SWITCH) != Enable)
    {
        ERROR("gl20 remote find_car switch is not enable");
        rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SUBFUNCTION_DISEABLE, commandack); //执行结果响应ACK
        *stat  = RMTCTL_TERMINATE_PROGRESS;
        return 0;
    }
    
    /*检查远控前置条件*/
    /* 1. PEPS处于远程控制模式PEPS_remoteControlSt =1时，
    或者（KL15=OFF且PEPS_PowerMode=0）时。*/

    if(rmtctl_command_send_handle(RMT_FUNC_ID_CAR_FIND,command_param,commandack))
    {
        *stat  = RMTCTL_TERMINATE_PROGRESS;
        return 0;
    }
    
    *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;
    return 0;
  
}

/*flashing_lights handle*/
static int rmtctl_cmd_flashing_lights(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
    rmtctl_cmd_param command_param = {0};

    INFOR("rx tsp2.0 rmtctl_cmd_flashing_lights sequence_id:(%s): ",commandack->sequenceId);

    if(get_funconfig_value(FUNC_RMTCTL_FINDCAR_SWITCH) != Enable)
    {
        ERROR("gl20 remote find_car switch is not enable");
        rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SUBFUNCTION_DISEABLE, commandack); //执行结果响应ACK
        *stat  = RMTCTL_TERMINATE_PROGRESS;
        return 0;
    }
    
    if(rmtctl_command_send_handle(RMT_FUNC_ID_CAR_FLASHLIGHT,command_param,commandack))
    {
        *stat  = RMTCTL_TERMINATE_PROGRESS;
        return 0;
    }
    
    *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;
    return 0;
}

/*start_power handle*/
static int rmtctl_cmd_start_power(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{

   INFOR("rx tsp2.0 start_power sequence_id:(%s): ",commandack->sequenceId);
   rmtctl_cmd_param command_param = {0};
   
   if(get_funconfig_value(FUNC_RMTCTL_POWER_SWITCH) != Enable)
   {
       ERROR("gl20 remote power_switch not enable");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SUBFUNCTION_DISEABLE, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return -1;
   }

   if(rmtctl_command_send_handle(RMT_FUNC_ID_POWERON,command_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;
   return 0;

}

/*lock_door handle*/
static int rmtctl_cmd_stop_power(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{

   INFOR("rx tsp2.0 stop_power sequence_id:(%s): ",commandack->sequenceId);
   
   rmtctl_cmd_param command_param = {0};
   
   if(get_funconfig_value(FUNC_RMTCTL_POWER_SWITCH) != Enable)
   {
       ERROR("gl20 remote power_switch switch not enable");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SUBFUNCTION_DISEABLE, commandack); //执行结果响应ACK
       *stat = RMTCTL_TERMINATE_PROGRESS;
       return -1;
   }

   if(rmtctl_command_send_handle(RMT_FUNC_ID_POWEROFF,command_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;
   return 0;
}





/*oepn air_condition handle*/
static int rmtctl_cmd_open_air_condition(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   rmtctl_cmd_param command_param = {0};

   INFOR("rx tsp2.0 open_air_condition sequence_id:(%s): ",commandack->sequenceId);
   
   if(get_funconfig_value(FUNC_RMTCTL_AC_SWITCH) != Enable)
   {
       ERROR("gl20 remote air_condition switch is not Enable");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SUBFUNCTION_DISEABLE, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }

   if(rmtctl_cmd_commandparam(commandparam, &command_param)) //获取空调控制参数
   {
       ERROR("gl20 remote air_condition commandparam error");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_Wrong_Param, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }

   if(rmtctl_command_send_handle(RMT_FUNC_ID_AIRON,command_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;
   return 0;
}

/*close air_condition handle*/
static int rmtctl_cmd_close_air_condition(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   rmtctl_cmd_param command_param = {0};

   INFOR("rx tsp2.0 close_air_condition sequence_id:(%s): ",commandack->sequenceId);

   if(get_funconfig_value(FUNC_RMTCTL_AC_SWITCH) != Enable)
   {
       ERROR("gl20 remote air_condition switch is not Enable");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SUBFUNCTION_DISEABLE, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }

   if(rmtctl_command_send_handle(RMT_FUNC_ID_AIROFF,command_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;
   return 0;
}


/*start airclean handle*/
static int rmtctl_cmd_start_airclean(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   rmtctl_cmd_param command_param = {0};

   INFOR("rx tsp2.0 start airclean sequence_id(%s): ",commandack->sequenceId);

   if(get_funconfig_value(FUNC_AIR_CLEAN_SWITCH) != Enable)
   {
       ERROR("gl20 remote air clean switch is not Enable");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SUBFUNCTION_DISEABLE, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }

   if(rmtctl_cmd_commandparam(commandparam, &command_param)) //获取空气净化
   {
       ERROR("gl20 remote airclean commandparam error");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_Wrong_Param, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }

   if(rmtctl_command_send_handle(RMT_FUNC_ID_AIRCLEANON,command_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;
   return 0;
}

/*stop airclean handle*/
static int rmtctl_cmd_stop_airclean(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   rmtctl_cmd_param command_param = {0};
   
   INFOR("rx tsp2.0 stop_airclean sequence_id(%s): ",commandack->sequenceId);
   if(get_funconfig_value(FUNC_AIR_CLEAN_SWITCH) != Enable)
   {
       ERROR("gl20 remote airclean switch is not Enable");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SUBFUNCTION_DISEABLE, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   
   if(rmtctl_command_send_handle(RMT_FUNC_ID_AIRCLEANOFF,command_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;
   return 0;
}

/*start_seat_vent handle*/
static int rmtctl_cmd_start_seat_vent(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   INFOR("rx tsp2.0 start_seat_vent sequence_id(%s): ",commandack->sequenceId);

   rmtctl_cmd_param command_param = {0}; 

   if(get_funconfig_value(FUNC_SEAT_VENT_SWITCH) < Enable)
   {
       ERROR("gl20 remote seat_vent switch is not Enable");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SUBFUNCTION_DISEABLE, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }

   if(rmtctl_cmd_commandparam(commandparam, &command_param)) //获取seat_vent参数
   {
       ERROR("gl20 remote seat_vent commandparam error");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_Wrong_Param, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }

   /*需判断控制参数非主驾 1000000->主驾*/
   if(command_param.commonparam.target != 1<< 6)
   {
       if(get_funconfig_value(FUNC_SEAT_VENT_SWITCH) == EnableMain)
       {
            ERROR("gl20 remote copilot seat_vent is not Enable");
            rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_RemoteCTRL_NOT_SETABLE, commandack); //执行结果响应ACK
            *stat  = RMTCTL_TERMINATE_PROGRESS;
            return 0;
       }
   }

   if(rmtctl_command_send_handle(RMT_FUNC_ID_SEATVENTON,command_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;
   return 0;
}

/*stop_seat_vent handle*/
static int rmtctl_cmd_stop_seat_vent(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   INFOR("rx tsp2.0 start_seat_vent sequence_id:(%s): ",commandack->sequenceId);
   
   rmtctl_cmd_param command_param = {0};

   if(get_funconfig_value(FUNC_SEAT_VENT_SWITCH) < Enable)
   {
       ERROR("gl20 remote seat_vent switch is not Enable");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SUBFUNCTION_DISEABLE, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }

   if(rmtctl_cmd_commandparam(commandparam, &command_param)) //获取seat_vent参数
   {
       ERROR("gl20 remote seat_vent commandparam error");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_Wrong_Param, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }

   /*需判断控制参数非主驾 1000000->主驾*/
   if(command_param.commonparam.target != 1<< 6)
   {
       if(get_funconfig_value(FUNC_SEAT_VENT_SWITCH) == EnableMain)
       {
            ERROR("gl20 remote copilot seat_vent is not Enable");
            rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_RemoteCTRL_NOT_SETABLE, commandack); //执行结果响应ACK
            *stat  = RMTCTL_TERMINATE_PROGRESS;
            return 0;
       }
   }

   if(rmtctl_command_send_handle(RMT_FUNC_ID_SEATVENTOFF,command_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;
   return 0;
}


/*start_seat_heat handle*/
static int rmtctl_cmd_start_seat_heat(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   INFOR("rx tsp2.0 start_seat_heat sequence_id:(%s): ",commandack->sequenceId);
   
   rmtctl_cmd_param command_param = {0};

   if(get_funconfig_value(FUNC_SEAT_HEAT_SWITCH) < Enable)
   {
       ERROR("gl20 remote seat_heat switch is not Enable");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SUBFUNCTION_DISEABLE, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }

   if(rmtctl_cmd_commandparam(commandparam, &command_param)) //获取seat_heat参数
   {
       ERROR("gl20 remote seat_heat commandparam error");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_Wrong_Param, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }

   /*需判断控制参数 1000000->主驾*/
   if(command_param.commonparam.target != 1<< 6)
   {
       if(get_funconfig_value(FUNC_SEAT_HEAT_SWITCH) == EnableMain)
       {
            ERROR("gl20 remote copilot seat_heat is not Enable");
            rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_RemoteCTRL_NOT_SETABLE, commandack); //执行结果响应ACK
            *stat  = RMTCTL_TERMINATE_PROGRESS;
            return 0;
       }
   }

   if(rmtctl_command_send_handle(RMT_FUNC_ID_SEATHEATON,command_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;
   return 0;
}

/*stop_seat_heat handle*/
static int rmtctl_cmd_stop_seat_heat(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   INFOR("rx tsp2.0 stop_seat_heat sequence_id:(%s): ",commandack->sequenceId);

   rmtctl_cmd_param command_param = {0};
   
   if(get_funconfig_value(FUNC_SEAT_HEAT_SWITCH) < Enable)
   {
       ERROR("gl20 remote seat_heat switch is not Enable");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SUBFUNCTION_DISEABLE, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }

   if(rmtctl_cmd_commandparam(commandparam, &command_param)) //获取seat_heat参数
   {
       ERROR("gl20 remote seat_heat commandparam error");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_Wrong_Param, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }

   /*需判断控制参数 1000000->主驾*/
   if(command_param.commonparam.target != 1<< 6)
   {
       if(get_funconfig_value(FUNC_SEAT_HEAT_SWITCH) == EnableMain)
       {
            ERROR("gl20 remote copilot seat_heat is not Enable");
            rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_RemoteCTRL_NOT_SETABLE, commandack); //执行结果响应ACK
            *stat  = RMTCTL_TERMINATE_PROGRESS;
            return 0;
       }
   }

   if(rmtctl_command_send_handle(RMT_FUNC_ID_SEATHEATOFF,command_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;
   return 0;
}


/*start_window_defrost handle*/
static int rmtctl_cmd_start_window_defrost(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   INFOR("rx tsp2.0 start_window_defrost sequence_id:(%s): ",commandack->sequenceId);

   rmtctl_cmd_param command_param = {0};

   if(rmtctl_cmd_commandparam(commandparam, &command_param)) //获取window_defrost参数
   {
       ERROR("gl20 remote window_defrost commandparam error");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_Wrong_Param, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }

   if(rmtctl_command_send_handle(RMT_FUNC_ID_DEFOSTON,command_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;
   return 0;
}

/*stop_window_defrost handle*/
static int rmtctl_cmd_stop_window_defrost(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   INFOR("rx tsp2.0 stop_window_defrost sequence_id:(%s): ",commandack->sequenceId);

   rmtctl_cmd_param command_param = {0};
   
   if(rmtctl_command_send_handle(RMT_FUNC_ID_DEFOSTOFF,command_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;  
   return 0;
}


/*start_schedule_car handle*/
static int rmtctl_cmd_start_schedule_car(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   INFOR("rx tsp2.0 start_schedule_car sequence_id:(%s): ",commandack->sequenceId);

   uint64_t scheduledtime = 0;

   scheduleCar_Info scheduleinfo = {0};
   rmtctl_cmd_param schedule_param = {0};   //预约命令参数
  
   memset((void*)&scheduleinfo, 0x0,sizeof(scheduleinfo));           //预约信息清空
   memset((void*)&schedule_param, 0x0,sizeof(schedule_param));       //预约参数清空

   VehicleParam_CommandTrigger *command_trigger = &commandparam->commandTrigger;
   scheduledtime  = command_trigger->scheduledTime;
   INFOR("scheduledTime:%lld",scheduledtime);

   if(!scheduledtime)
   {
        INFOR("scheduletime is 0,,imediate schedule ok");
        scheduleinfo.scheduletime = 0;
   }
   else if(scheduledtime <= get_timestamp_ms())  //预约时间错误，小于当前时间
   {
        ERROR("scheduledtime is not ok");
        rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE,RMTCTL_FAIL_Wrong_Param,commandack);   //解析参数错误
        *stat  = RMTCTL_TERMINATE_PROGRESS;       
        return -1;
   }
   else 
   {
        scheduleinfo.scheduletime =  scheduledtime;
        schedule_param.commonparam.schedutime = ((scheduledtime/1000)-UnixSec_2000_RMT); //配置预约时间
        schedule_param.paramLen = sizeof(scheduledtime);   //带预约时间参数长度
   }
 
   if(!commandparam->has_scheduleCarControl)
   {
       //指令参数错误
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE,RMTCTL_FAIL_Wrong_Param,commandack);   //解析参数错误
       *stat  = RMTCTL_TERMINATE_PROGRESS;         
       return -1;
   }
   else if(commandparam->has_scheduleCarControl)
   {
       if(rmtctl_cmd_ScheduleCar_commandparam(&commandparam->scheduleCarControl,&scheduleinfo))
       {   
           //指令参数错误
           rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE,RMTCTL_FAIL_Wrong_Param,commandack);   //解析参数错误
           *stat  = RMTCTL_TERMINATE_PROGRESS;   
           return -1;
       }
   }
   
   memset((void*)commandack->ackmsg, 0x0,(sizeof(rmtctl_ack_msg_t)*ACKMSG_MAX));
   commandack->scheduexecust = SCHEDUING;
   if(rmtctl_command_send_handle(RMT_FUNC_ID_CARPREON, schedule_param, commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   *stat  = RMTCTL_SEND_SCHEDCMD_TO_MCU;
    INFOR("schedule_car_command sendok");

   renew_scheduleinfo(&scheduleinfo);        //保存更新预约信息

   return 0;
}


/*stop_schedule_car handle*/
static int rmtctl_cmd_stop_schedule_car(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   INFOR("rx tsp2.0 stop_schedule_car sequence_id:(%s): ",commandack->sequenceId);

   rmtctl_cmd_param schedule_param = {0};   //预约命令参数

   if(rmtctl_command_send_handle(RMT_FUNC_ID_CARPREOFF, schedule_param, commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;

	if(get_schedule_executiontime())
	{ 
		set_schedule_stop(1);
	}
	else
	{
   rmtctl_scheduleCar_clear();                      //预约备车信息清除
	}

   return 0;
}


/*start_schedule_charge handle*/
static int rmtctl_cmd_start_schedule_charge(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   INFOR("rx tsp2.0 start_schedule_charge sequence_id:(%s): ",commandack->sequenceId);
   int64_t scheduleChrdtime = 0;
   uint8_t repeat = 0;

   rmtctl_cmd_param  scheduleChr_param;
   
   scheduleChr_Info  scheduleChr_msg;
   
   rmtctl_cmd_param *scheduleChr_info = &scheduleChr_msg.schedule_param;  //预约充电命令参数
   
   memset((void*)&scheduleChr_msg,0x0,sizeof(scheduleChr_Info));
   memset((void*)&scheduleChr_param,0x0,sizeof(rmtctl_cmd_param));

   if(rmtctl_cmd_scheduchrparam(commandparam, &scheduleChr_param)) //获取预约充电参数
   {
       ERROR("gl20 remote schedule_charge commandparam error");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_Wrong_Param, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }

   memcpy((void*)scheduleChr_info, (void*)&scheduleChr_param,sizeof(rmtctl_cmd_param));
   
   scheduleChrdtime = scheduleChr_param.commonparam.schedutime;
   scheduleChr_msg.scheduletime = scheduleChrdtime;

   INFOR("scheduledChrTime:%lld",scheduleChrdtime);

   if(!scheduleChrdtime || scheduleChrdtime < get_timestamp_ms()) //预约时间错误，小于当前时间
   {
        ERROR("scheduledChrtime is not ok");
        rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE,RMTCTL_FAIL_Wrong_Param,commandack);   //解析参数错误
        *stat  = RMTCTL_TERMINATE_PROGRESS;     
        return -1;
   }
   else 
   {
        scheduleChr_param.commonparam.schedutime = ((scheduleChrdtime/1000)-UnixSec_2000_RMT); //配置预约时间
        scheduleChr_param.paramLen = sizeof(scheduleChrdtime);   //带预约时间参数长度
        repeat = scheduleChr_param.commonparam.repeat ? CHRSCHEDULE_DOUBLE : CHRSCHEDULE_ONCE; 
        scheduleChr_msg.scheduleRepeat = repeat;
   }

   memset((void*)commandack->ackmsg, 0x0,(sizeof(rmtctl_ack_msg_t)*ACKMSG_MAX));
   if(rmtctl_command_send_handle(RMT_FUNC_ID_YYCHARGE, scheduleChr_param, commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   *stat  = RMTCTL_SEND_SCHEDCMD_TO_MCU;
   
   INFOR("scheduledChrtime is ok");
   renew_scheduleChrinfo(&scheduleChr_msg);         //保存更新预约信息

   return 0;
}


/*stop_schedule_charge handle*/
static int rmtctl_cmd_stop_schedule_charge(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   INFOR("rx tsp2.0 stop_schedule_charge sequence_id:(%s): ",commandack->sequenceId);

   rmtctl_cmd_param schedule_charge_param = {0};   //预约命令参数

   if(rmtctl_command_send_handle(RMT_FUNC_ID_QXCHARGE, schedule_charge_param, commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;

   rmtctl_scheduleChr_cancel();                      //预约充电信息取消

   return 0;
}

/*cargo_box_lift handle*/
static int rmtctl_cmd_cargo_box_lift(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
    INFOR("rx tsp2.0 cargo_box_lift sequence_id:(%s): ",commandack->sequenceId);

    rmtctl_cmd_param cargo_box_param = {0};   //预约命令参数

    if(rmtctl_command_send_handle(RMT_FUNC_ID_CARGO_UP, cargo_box_param, commandack))
    {
        *stat  = RMTCTL_TERMINATE_PROGRESS;
        return 0;
    }
    *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;

    return 0;
}

/*cargo_box_lower handle*/
static int rmtctl_cmd_cargo_box_lower(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
    INFOR("rx tsp2.0 cargo_box_lower sequence_id:(%s): ",commandack->sequenceId);

    rmtctl_cmd_param cargo_box_param = {0};   //预约命令参数

    if(rmtctl_command_send_handle(RMT_FUNC_ID_CARGO_DOWN, cargo_box_param, commandack))
    {
        *stat  = RMTCTL_TERMINATE_PROGRESS;
        return 0;
    }
    *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;

    return 0;
}

/*emergency_stop_command handle*/
static int rmtctl_cmd_emergency_stop_command(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
    INFOR("rx tsp2.0 emergency_stop sequence_id:(%s): ",commandack->sequenceId);

    rmtctl_cmd_param emergency_stop_param = {0};   //预约命令参数

    if(rmtctl_command_send_handle(RMT_FUNC_ID_EME_STOP_CMD, emergency_stop_param, commandack))
    {
        *stat  = RMTCTL_TERMINATE_PROGRESS;
        return 0;
    }
    *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;

    return 0;
}

/*single_door_open handle*/
static int rmtctl_cmd_single_door_open(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
    INFOR("rx tsp2.0 single_door_open sequence_id:(%s): ",commandack->sequenceId);

    rmtctl_cmd_param single_door_param = {0};   //预约命令参数

    if(rmtctl_command_send_handle(RMT_FUNC_ID_SING_DOOR_OPEN, single_door_param, commandack))
    {
        *stat  = RMTCTL_TERMINATE_PROGRESS;
        return 0;
    }
    *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;

    return 0;
}

/*single_door_close handle*/
static int rmtctl_cmd_single_door_close(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
    INFOR("rx tsp2.0 single_door_close sequence_id:(%s): ",commandack->sequenceId);

    rmtctl_cmd_param single_door_param = {0};   //预约命令参数

    if(rmtctl_command_send_handle(RMT_FUNC_ID_SING_DOOR_CLOSE, single_door_param, commandack))
    {
        *stat  = RMTCTL_TERMINATE_PROGRESS;
        return 0;
    }
    *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;

    return 0;
}

/*temp_stop handle*/
static int rmtctl_cmd_temp_stop(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
    INFOR("rx tsp2.0 temp_stop sequence_id:(%s): ",commandack->sequenceId);

    rmtctl_cmd_param temp_stop_param = {0};   //预约命令参数

    if(rmtctl_command_send_handle(RMT_FUNC_ID_TEMP_STOP, temp_stop_param, commandack))
    {
        *stat  = RMTCTL_TERMINATE_PROGRESS;
        return 0;
    }
    *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;

    return 0;
}

/*emergency_stop_car handle*/
static int rmtctl_cmd_emergency_stop_car(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
    INFOR("rx tsp2.0 emergency_stop_car sequence_id:(%s): ",commandack->sequenceId);

    rmtctl_cmd_param emergency_stop_param = {0};   //预约命令参数

    if(rmtctl_command_send_handle(RMT_FUNC_ID_EME_STOP_CAR, emergency_stop_param, commandack))
    {
        *stat  = RMTCTL_TERMINATE_PROGRESS;
        return 0;
    }
    *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;

    return 0;
}

/*resume_drive handle*/
static int rmtctl_cmd_resume_drive(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
    INFOR("rx tsp2.0 resume_drive sequence_id:(%s): ",commandack->sequenceId);

    rmtctl_cmd_param resume_drive_param = {0};   //预约命令参数

    if(rmtctl_command_send_handle(RMT_FUNC_ID_RESUME_DRV, resume_drive_param, commandack))
    {
        *stat  = RMTCTL_TERMINATE_PROGRESS;
        return 0;
    }
    *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;

    return 0;
}

/*request_move handle*/
static int rmtctl_cmd_request_move(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   INFOR("rx tsp2.0 request_move sequence_id:(%s): ",commandack->sequenceId);

   rmtctl_cmd_param request_move_param = {0};

   if(rmtctl_cmd_commandparam(commandparam, &request_move_param)) //获取window_defrost参数
   {
       ERROR("gl20 remote window_defrost commandparam error");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_Wrong_Param, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }

   if(rmtctl_command_send_handle(RMT_FUNC_ID_REQ_MOVE,request_move_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;

    return 0;
}

/*task_command handle*/
static int rmtctl_cmd_task_command(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   INFOR("rx tsp2.0 task_command sequence_id:(%s): ",commandack->sequenceId);

   rmtctl_cmd_param task_command_param = {0};

   if(rmtctl_cmd_commandparam(commandparam, &task_command_param)) //获取window_defrost参数
   {
       ERROR("gl20 remote window_defrost commandparam error");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_Wrong_Param, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }

   if(rmtctl_command_send_handle(RMT_FUNC_ID_TASK_CMD,task_command_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;

    return 0;
}

static int rmtctl_cmd_start_remote_ready(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   INFOR("rx tsp2.0 start_remote_ready sequence_id:(%s): ",commandack->sequenceId);
   rmtctl_cmd_param ready_command_param = {0};
   if(get_funconfig_value(FUNC_RMTCTL_POWER_SWITCH) != Enable)
   {
       ERROR("gl20 remote power_switch not enable");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SUBFUNCTION_DISEABLE, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return -1;
   }
   if(rmtctl_command_send_handle(RMT_FUNC_ID_POWERON,ready_command_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;
    return 0;
}
static int rmtctl_cmd_stop_remote_ready(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
   INFOR("rx tsp2.0 stop_remote_ready sequence_id:(%s): ",commandack->sequenceId);
   rmtctl_cmd_param ready_command_param = {0};
   if(get_funconfig_value(FUNC_RMTCTL_POWER_SWITCH) != Enable)
   {
       ERROR("gl20 remote power_switch switch not enable");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SUBFUNCTION_DISEABLE, commandack); //执行结果响应ACK
       *stat = RMTCTL_TERMINATE_PROGRESS;
       return -1;
   }
   if(rmtctl_command_send_handle(RMT_FUNC_ID_POWEROFF,ready_command_param,commandack))
   {
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
   }
   *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;
    return 0;
}

static int rmtctl_cmd_control_window(VehicleParam_CommandParam *commandparam, rmtctl_command_stat *stat,  rmtctl_command_ack *commandack)
{
    rmtctl_cmd_param command_param = {0};
    INFOR("rx tsp2.0 control window sequence_id:(%s): ",commandack->sequenceId);
    if(get_funconfig_value(FUNC_RMTCTL_WINSUP_SWITCH) != Enable)
    {
        ERROR("gl20 remote control window switch is not Enable");
        rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SUBFUNCTION_DISEABLE, commandack); //执行结果响应ACK
        *stat  = RMTCTL_TERMINATE_PROGRESS;
        return 0;
    }
    if(strcmp(commandparam->parameters->key,"rws") == 0) 
    {
        switch(commandparam->parameters->intVal)
        {
            case 1:
                INFOR("WINDOW CLOSE");
                if(rmtctl_command_send_handle(RMT_FUNC_ID_WINDOW_CLOSE,command_param,commandack))
                {
                    *stat  = RMTCTL_TERMINATE_PROGRESS;
                    return 0;
                }
                break;
            case 4:
                INFOR("WINDOW OPEN");
                if(rmtctl_command_send_handle(RMT_FUNC_ID_WINDOW_OPEN,command_param,commandack))
                {
                    *stat  = RMTCTL_TERMINATE_PROGRESS;
                    return 0;
                }
                break;
            default:
                ERROR("gl20 remote window commandparam error");
                rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_Wrong_Param, commandack); //执行结果响应ACK
                *stat  = RMTCTL_TERMINATE_PROGRESS;
                return 0;
                break;
        }
    }
    else
    {
       ERROR("gl20 remote window commandparam error");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_Wrong_Param, commandack); //执行结果响应ACK
       *stat  = RMTCTL_TERMINATE_PROGRESS;
       return 0;
    }
    *stat  = RMTCTL_SEND_CTRLCMD_TO_MCU;
    return 0;
}

static Rmtctl_Comm_Cmd rmtctl_cmds[] = 
{
    {
     .state = RMTCTL_IDLE,
     .command_name = "find_car(horn and flashlight)\0",
     .serviceid = VehicleParam_ServiceId_FIND_CAR, 
     .commandtype = VehicleParam_CommandType_EXECUTION_ACTION,
     .pubtopic = "mqtt/server/topic/find_car",
     .rmtctl_handle = rmtctl_cmd_find_car,
    },

    {
     .state = RMTCTL_IDLE,
     .command_name = "find_car(flashlight)\0",
     .serviceid = VehicleParam_ServiceId_FLASHING_LIGHTS, 
     .commandtype = VehicleParam_CommandType_EXECUTION_ACTION,
     .pubtopic = "mqtt/server/topic/flashing_lights",
     .rmtctl_handle = rmtctl_cmd_flashing_lights,
    },

    {
     .state = RMTCTL_IDLE,
     .command_name = "unlock door\0",
     .serviceid = VehicleParam_ServiceId_UNLOCK_DOOR, 
     .commandtype = VehicleParam_CommandType_EXECUTION_ACTION,
     .pubtopic = "mqtt/server/topic/unlock_door",
     .rmtctl_handle = rmtctl_cmd_unlock_door,
    },
     
    {
     .state = RMTCTL_IDLE,
     .command_name = "lock door\0",
     .serviceid = VehicleParam_ServiceId_LOCK_DOOR, 
     .commandtype = VehicleParam_CommandType_EXECUTION_ACTION,
     .pubtopic = "mqtt/server/topic/lock_door",
     .rmtctl_handle = rmtctl_cmd_lock_door,
    },
    
    {
     .state = RMTCTL_IDLE,
     .command_name = "start_power\0",
     .serviceid = VehicleParam_ServiceId_START_POWER, 
     .commandtype = VehicleParam_CommandType_EXECUTION_ACTION,
     .pubtopic = "mqtt/server/topic/start_power",
     .rmtctl_handle = rmtctl_cmd_start_power,
    },
     
    {
     .state = RMTCTL_IDLE,
     .command_name = "stop_power\0",
     .serviceid = VehicleParam_ServiceId_STOP_POWER, 
     .commandtype = VehicleParam_CommandType_EXECUTION_ACTION,
     .pubtopic = "mqtt/server/topic/stop_power",
     .rmtctl_handle = rmtctl_cmd_stop_power,
    },

    {
     .state = RMTCTL_IDLE,
     .command_name = "open air_condition\0",
     .serviceid = VehicleParam_ServiceId_AIR_CONDITION, 
     .commandtype = VehicleParam_CommandType_START_SERVICE,
     .pubtopic = "mqtt/server/topic/air_condition",
     .rmtctl_handle = rmtctl_cmd_open_air_condition,
    },

    {
     .state = RMTCTL_IDLE,
     .command_name = "close air_condition\0",
     .serviceid = VehicleParam_ServiceId_AIR_CONDITION, 
     .commandtype = VehicleParam_CommandType_TERMINATE_SERVICE,
     .pubtopic = "mqtt/server/topic/air_condition",
     .rmtctl_handle = rmtctl_cmd_close_air_condition,
    },
    
    {
     .state = RMTCTL_IDLE,
     .command_name = "start air_clen\0",
     .serviceid = VehicleParam_ServiceId_AIR_CLEAN, 
     .commandtype = VehicleParam_CommandType_START_SERVICE,
     .pubtopic = "mqtt/server/topic/air_clean",
     .rmtctl_handle = rmtctl_cmd_start_airclean,
    },
    
    {
     .state = RMTCTL_IDLE,
     .command_name = "stop air_clean\0",
     .serviceid = VehicleParam_ServiceId_AIR_CLEAN, 
     .commandtype = VehicleParam_CommandType_TERMINATE_SERVICE,
     .pubtopic = "mqtt/server/topic/air_clean",
     .rmtctl_handle = rmtctl_cmd_stop_airclean,
    },

    {
     .state = RMTCTL_IDLE,
     .command_name = "start seat_vent\0",
     .serviceid = VehicleParam_ServiceId_SEAT_VENT, 
     .commandtype = VehicleParam_CommandType_START_SERVICE,
     .pubtopic = "mqtt/server/topic/seat_vent",
     .rmtctl_handle = rmtctl_cmd_start_seat_vent,
    },
    
    {
     .state = RMTCTL_IDLE,
     .command_name = "stop seat_vent\0",
     .serviceid = VehicleParam_ServiceId_SEAT_VENT, 
     .commandtype = VehicleParam_CommandType_TERMINATE_SERVICE,
     .pubtopic = "mqtt/server/topic/seat_vent",
     .rmtctl_handle = rmtctl_cmd_stop_seat_vent,
    },
    {
     .state = RMTCTL_IDLE,
     .command_name = "start remote_ready\0",
     .serviceid = VehicleParam_ServiceId_REMOTE_READY, 
     .commandtype = VehicleParam_CommandType_START_SERVICE,
     .pubtopic = "mqtt/server/topic/remote_ready",
     .rmtctl_handle = rmtctl_cmd_start_remote_ready,
    },
    {
     .state = RMTCTL_IDLE,
     .command_name = "stop remote_ready\0",
     .serviceid = VehicleParam_ServiceId_REMOTE_READY, 
     .commandtype = VehicleParam_CommandType_TERMINATE_SERVICE,
     .pubtopic = "mqtt/server/topic/remote_ready",
     .rmtctl_handle = rmtctl_cmd_stop_remote_ready,
    },
    
    {
     .state = RMTCTL_IDLE,
     .command_name = "start seat_heat\0",
     .serviceid = VehicleParam_ServiceId_SEAT_HEAT, 
     .commandtype = VehicleParam_CommandType_START_SERVICE,
     .pubtopic = "mqtt/server/topic/seat_heat",
     .rmtctl_handle = rmtctl_cmd_start_seat_heat,
    },
    
    {
     .state = RMTCTL_IDLE,
     .command_name = "stop stop_heat\0",
     .serviceid = VehicleParam_ServiceId_SEAT_HEAT, 
     .commandtype = VehicleParam_CommandType_TERMINATE_SERVICE,
     .pubtopic = "mqtt/server/topic/seat_heat",
     .rmtctl_handle = rmtctl_cmd_stop_seat_heat,
    },

    {
     .state = RMTCTL_IDLE,
     .command_name = "start window_defrost\0",
     .serviceid = VehicleParam_ServiceId_WINDOW_DEFROST, 
     .commandtype = VehicleParam_CommandType_START_SERVICE,
     .pubtopic = "mqtt/server/topic/window_defrost",
     .rmtctl_handle = rmtctl_cmd_start_window_defrost,
    },
    
    {
     .state = RMTCTL_IDLE,
     .command_name = "stop window_defrost\0",
     .serviceid = VehicleParam_ServiceId_WINDOW_DEFROST, 
     .commandtype = VehicleParam_CommandType_TERMINATE_SERVICE,
     .pubtopic = "mqtt/server/topic/window_defrost",
     .rmtctl_handle = rmtctl_cmd_stop_window_defrost,
    },

    {
     .state = RMTCTL_IDLE,
     .command_name = "start schedule_car\0",
     .serviceid = VehicleParam_ServiceId_SCHEDULE_CAR, 
     .commandtype = VehicleParam_CommandType_START_SERVICE,
     .pubtopic = "mqtt/server/topic/schedule_car",
     .rmtctl_handle = rmtctl_cmd_start_schedule_car,
    },

    {
     .state = RMTCTL_IDLE,
     .command_name = "stop schedule_car\0",
     .serviceid = VehicleParam_ServiceId_SCHEDULE_CAR, 
     .commandtype = VehicleParam_CommandType_TERMINATE_SERVICE,
     .pubtopic = "mqtt/server/topic/schedule_car",
     .rmtctl_handle = rmtctl_cmd_stop_schedule_car,
    },

    {
     .state = RMTCTL_IDLE,
     .command_name = "schedule_charge start\0",
     .serviceid = VehicleParam_ServiceId_SCHEDULE_CHARGE, 
     .commandtype = VehicleParam_CommandType_START_SERVICE,
     .pubtopic = "mqtt/server/topic/schedule_charge",
     .rmtctl_handle = rmtctl_cmd_start_schedule_charge,
    }, 

    {
     .state = RMTCTL_IDLE,
     .command_name = "schedule_charge cancel\0",
     .serviceid = VehicleParam_ServiceId_SCHEDULE_CHARGE, 
     .commandtype = VehicleParam_CommandType_TERMINATE_SERVICE,
     .pubtopic = "mqtt/server/topic/schedule_charge",
     .rmtctl_handle = rmtctl_cmd_stop_schedule_charge,
    }, 

    {
     .state = RMTCTL_IDLE,
     .command_name = "cargo_box_lift\0",
     .serviceid = VehicleParam_ServiceId_CARGO_BOX_LIFT, 
     .commandtype = VehicleParam_CommandType_EXECUTION_ACTION,
     .pubtopic = "mqtt/server/topic/cargo_box_lift",
     .rmtctl_handle = rmtctl_cmd_cargo_box_lift,
    }, 

    {
     .state = RMTCTL_IDLE,
     .command_name = "cargo_box_lower\0",
     .serviceid = VehicleParam_ServiceId_CARGO_BOX_LOWER, 
     .commandtype = VehicleParam_CommandType_EXECUTION_ACTION,
     .pubtopic = "mqtt/server/topic/cargo_box_lower",
     .rmtctl_handle = rmtctl_cmd_cargo_box_lower,
    }, 

    {
     .state = RMTCTL_IDLE,
     .command_name = "emergency_stop_command\0",
     .serviceid = VehicleParam_ServiceId_EMERGENCY_STOP_COMMAND, 
     .commandtype = VehicleParam_CommandType_EXECUTION_ACTION,
     .pubtopic = "mqtt/server/topic/emergency_stop_command",
     .rmtctl_handle = rmtctl_cmd_emergency_stop_command,
    }, 

    {
     .state = RMTCTL_IDLE,
     .command_name = "single_door_open\0",
     .serviceid = VehicleParam_ServiceId_SINGLE_DOOR_OPEN, 
     .commandtype = VehicleParam_CommandType_EXECUTION_ACTION,
     .pubtopic = "mqtt/server/topic/single_door_open",
     .rmtctl_handle = rmtctl_cmd_single_door_open,
    }, 

    {
     .state = RMTCTL_IDLE,
     .command_name = "single_door_close\0",
     .serviceid = VehicleParam_ServiceId_SINGLE_DOOR_CLOSE, 
     .commandtype = VehicleParam_CommandType_EXECUTION_ACTION,
     .pubtopic = "mqtt/server/topic/single_door_close",
     .rmtctl_handle = rmtctl_cmd_single_door_close,
    }, 

    {
     .state = RMTCTL_IDLE,
     .command_name = "temp_stop\0",
     .serviceid = VehicleParam_ServiceId_TEMP_STOP, 
     .commandtype = VehicleParam_CommandType_EXECUTION_ACTION,
     .pubtopic = "mqtt/server/topic/temp_stop",
     .rmtctl_handle = rmtctl_cmd_temp_stop,
    }, 

    {
     .state = RMTCTL_IDLE,
     .command_name = "emergency_stop_car\0",
     .serviceid = VehicleParam_ServiceId_EMERGENCY_STOP_CAR, 
     .commandtype = VehicleParam_CommandType_EXECUTION_ACTION,
     .pubtopic = "mqtt/server/topic/emergency_stop_car",
     .rmtctl_handle = rmtctl_cmd_emergency_stop_car,
    }, 

    {
     .state = RMTCTL_IDLE,
     .command_name = "resume_drive\0",
     .serviceid = VehicleParam_ServiceId_RESUME_DRIVE, 
     .commandtype = VehicleParam_CommandType_EXECUTION_ACTION,
     .pubtopic = "mqtt/server/topic/resume_drive",
     .rmtctl_handle = rmtctl_cmd_resume_drive,
    }, 

    {
     .state = RMTCTL_IDLE,
     .command_name = "request_move\0",
     .serviceid = VehicleParam_ServiceId_REQUEST_MOVE, 
     .commandtype = VehicleParam_CommandType_EXECUTION_ACTION,
     .pubtopic = "mqtt/server/topic/request_move",
     .rmtctl_handle = rmtctl_cmd_request_move,
    }, 

    {
     .state = RMTCTL_IDLE,
     .command_name = "task_command\0",
     .serviceid = VehicleParam_ServiceId_TASK_COMMAND, 
     .commandtype = VehicleParam_CommandType_EXECUTION_ACTION,
     .pubtopic = "mqtt/server/topic/task_command",
     .rmtctl_handle = rmtctl_cmd_task_command,
    },
    {
     .state = RMTCTL_IDLE,
     .command_name = "control window\0",
     .serviceid = VehicleParam_ServiceId_CONTROL_WIN, 
     .commandtype = VehicleParam_CommandType_EXECUTION_ACTION,
     .pubtopic = "mqtt/server/topic/control_win",
     .rmtctl_handle = rmtctl_cmd_control_window,
    }
     
};
//要求:以上结构体每次添加远控类型的时候，必须从尾部添加，不要中间插入添加
static const int rmtctl_cmd_num = sizeof(rmtctl_cmds)/sizeof(Rmtctl_Comm_Cmd);


int rmtctl_command_param_init(void)
{
    int i = 0;

    memset(rmtctl_ackdat, 0x0,sizeof(rmtctl_ackdat));

    for(i = 0 ;(i < rmtctl_cmd_num) && (i < COMMANDID_MAX) ; i++ )
    { 
         rmtctl_cmds[i].rmtctl_ack = &rmtctl_ackdat[i];     //赋地址值
        if((VehicleParam_ServiceId_SCHEDULE_CAR == rmtctl_cmds[i].serviceid)
        &&(VehicleParam_CommandType_START_SERVICE == rmtctl_cmds[i].commandtype))
        {
            rmtctl_init_schedulecarinfo(&rmtctl_cmds[i]);    //预约备车数据
            continue;
        }

        if((VehicleParam_ServiceId_SCHEDULE_CHARGE == rmtctl_cmds[i].serviceid)
        &&(VehicleParam_CommandType_START_SERVICE == rmtctl_cmds[i].commandtype))
        {
            rmtctl_init_schedulechrinfo(&rmtctl_cmds[i]);    //预约充电数据
            continue;
        }    
    }
    return 0;
}


static int rmtctl_precondition_check(rmtctl_command_stat *stat, rmtctl_command_ack *commandack)
{
    if(*stat != RMTCTL_IDLE)
    {
       ERROR("gl20 remote command multiple received ");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_MULTIPLE_COMMAND_RECEIVED, commandack); //执行结果响应ACK
       return -1;
    }

    if(get_funconfig_value(FUNC_RMTCTL_SWITCH) == Disable)
    {
       ERROR("gl20 remote control switch is disable");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_RemoteCTRL_DISENABLE, commandack); //执行结果响应ACK
       *stat = RMTCTL_TERMINATE_PROGRESS;
       return -1;
    }
    else if(get_funconfig_value(FUNC_RMTCTL_SWITCH) == Not_used)
    {
       ERROR("gl20 remote control not set value ");
       rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_RemoteCTRL_NOT_SETABLE, commandack); //执行结果响应ACK
       *stat = RMTCTL_TERMINATE_PROGRESS;
       return -1;
    }
    
    INFOR("precondition_check is ok ");
    return 0;
}


static int rmtctl_command_check_schedule_progress(Rmtctl_Comm_Cmd *schedule_cmd)
{
    rmtctl_command_ack *schedule_ack = schedule_cmd->rmtctl_ack;
    static int64_t debugtimes = 0;
    uint64_t schedule_remaintimes = 0;
	uint64_t current_times_ms;

    if(RMTCTL_SCHEDULE_PROGRESS != schedule_cmd->state )
    {
        ERROR("rmtctl state is not RMTCTL_SCHEDULE_PROGRESS");
        schedule_cmd->state = RMTCTL_IDLE;
        return -1;
    }

    if(schedule_cmd->serviceid == VehicleParam_ServiceId_SCHEDULE_CAR)
    {
        if(get_scheduleSt() != SCHEDULEING)
        {
            INFOR("scheduleSt is not SCHEDULEING");
            memset((void*)schedule_ack, 0x0, sizeof(rmtctl_command_ack)); //清除预约ACK消息
            schedule_cmd->state = RMTCTL_IDLE;
            return -1;
        }
		current_times_ms = get_timestamp_ms();

        if(current_times_ms >= get_scheduletime())
        {
            INFOR("schedule time is up");
            scheduleCar_Info  *schedulecarinfo = get_scheduleinfo();
            if(rmtctl_command_scheduleCar_send(schedule_cmd, schedulecarinfo)) //取出缓存预约命令下发至MCU
            { 
                  rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_COMMUNICATION_ERROR, schedule_ack); //发送控制命令失败
                  schedule_cmd->state = RMTCTL_TERMINATE_PROGRESS;      //命令终止
            }
            else 
            {
                 rmtctl_pack_ackdat_save(VehicleParam_Result_START, RMTCTL_FAIL_No_fai_reason, schedule_ack);          //一键备车开始执行
                 if(get_scheduletime())
                 {
                     set_scheduleSt(SCHEDULE_EXECTING);                 //预约执行中
                     set_schedule_executiontime(current_times_ms + SCHEDULECAR_DURATION_TIMES_MS); 
				 	 schedule_ack->scheduexecust = EXECUTING;
                 }
                 else 
                 {
                     set_scheduleSt(IMMEDIATE_EXECTING);                //立即预约执行中
                 }
                 schedule_cmd->state = RMTCTL_SEND_CTRLCMD_TO_MCU;      //命令已发送至MCU
            }
        }
    }
    else if(schedule_cmd->serviceid == VehicleParam_ServiceId_SCHEDULE_CHARGE)
    {
    	current_times_ms = get_timestamp_ms();
        if(get_scheduleChrSt() != CHRSCHEDULEING)
        {
             INFOR("scheduleChrSt is not SCHEDULEING");
             memset((void*)schedule_ack, 0x0, sizeof(rmtctl_command_ack)); //清除预约ACK消息
             schedule_cmd->state = RMTCTL_IDLE;
             return -1;
        }
        if(current_times_ms >= get_scheduleChrtime())
        {
             INFOR("scheduleChr time is up");
             scheduleChr_Info  *schedulechrinfo = get_scheduleChrinfo();
             if(rmtctl_command_scheduleChr_send(schedule_cmd,schedulechrinfo))
             {
                 rmtctl_pack_ackdat_save(VehicleParam_Result_START, RMTCTL_FAIL_COMMUNICATION_ERROR, schedule_ack);          //
                 schedule_cmd->state = RMTCTL_TERMINATE_PROGRESS;          //命令终止
                 INFOR("scheduleChrSt start error");
             }
             else 
             {
                 set_scheduleChrSt(CHRSCHEDULE_EXECTING);                 //充电预约执行中
                 schedule_cmd->state = RMTCTL_SEND_CTRLCMD_TO_MCU;        //命令已发送至MCU
                 rmtctl_pack_ackdat_save(VehicleParam_Result_START, RMTCTL_FAIL_No_fai_reason, schedule_ack);               //预约充电开始执行
             }
        }
    }
    
    if(time_ms64() - debugtimes>= 10000)
    {
    	current_times_ms = get_timestamp_ms();
        debugtimes = time_ms64();
        if(schedule_cmd->serviceid == VehicleParam_ServiceId_SCHEDULE_CHARGE)
        {
            schedule_remaintimes = get_scheduleChrtime() - current_times_ms;
        }
        else if(schedule_cmd->serviceid == VehicleParam_ServiceId_SCHEDULE_CHARGE)
        {
            schedule_remaintimes = get_scheduletime() - current_times_ms;
        }
        DEBUG("schedule_remaintimes: %lld s",schedule_remaintimes/1000);
    }   
    return 0;

}

static int rmtctl_command_check_schedule_res(Rmtctl_Comm_Cmd *rmtctl_cmd)
{
    int i = 0;

    rmtctl_command_ack  *Rmtctl_Ack = rmtctl_cmd->rmtctl_ack;

    if(rmtctl_cmd->state != RMTCTL_SEND_SCHEDCMD_TO_MCU)
    {  
        ERROR("state is not RMTCTL_SEND_APPOINT_TO_MCU");
        return -1;
    }
    
    for(i = 0; i< Rmtctl_Ack->ackcnt; i++)
    {
        rmtctl_ack_msg_t *Ack_st = &Rmtctl_Ack->ackmsg[i];
   
        if(Ack_st->stat == RMTCTL_WAITACK)
        {   
            if(time_ms64() >= Ack_st->times)  //预约响应超时
            {
                ERROR("rmtctl ack[%d] timeout",i);
                Rmtctl_Ack->result = VehicleParam_Result_STORAGE_FAIL;
                rmtctl_pack_ackdat_save(Rmtctl_Ack->result, RMTCTL_FAIL_No_fai_reason, Rmtctl_Ack); 
                rmtctl_cmd->state = RMTCTL_TERMINATE_PROGRESS;
            }
        }
        else if(Ack_st->stat == RMTCTL_ACKRCV)
        {
            Ack_st->stat = RMTCTL_ACKINIT;
            Ack_st->times = 0;
            Rmtctl_Ack->rcvcnt++;
            INFOR("rmtctl ackrcv :%d, ackcnt:%d",Rmtctl_Ack->rcvcnt,Rmtctl_Ack->ackcnt);
            INFOR("rmtctl ack[%d],comd_id:%d",i,Ack_st->comd_id);
            INFOR("rmtctl ack[%d],ackres: %d, errcode :%d",i,Ack_st->ackres ,Ack_st->errcode);

            if(Ack_st->ackres)   //应答出错
            {
                rmtctl_pack_ackdat_save(VehicleParam_Result_STORAGE_FAIL, RMTCTL_FAIL_No_fai_reason, Rmtctl_Ack); 
                rmtctl_cmd->state = RMTCTL_TERMINATE_PROGRESS;    //正式终止
                return -1;
            }

            if(rmtctl_cmd->serviceid == VehicleParam_ServiceId_SCHEDULE_CAR)
            {
                set_scheduleSt(SCHEDULEING);                          //设置预约状态，存储
                set_scheduleAck(Rmtctl_Ack);                          //记录应答信息, 存储
                if(get_scheduletime())                                //有预约时间，则存入EMMC
                {
                    if(save_scheduleinfo_to_emmc())  
                    {
                        rmtctl_pack_ackdat_save(VehicleParam_Result_STORAGE_FAIL, RMTCTL_FAIL_No_fai_reason, Rmtctl_Ack); 
                        rmtctl_cmd->state = RMTCTL_TERMINATE_PROGRESS; //正式终止
                        return -1;
                    }
                }
            }
            else if(rmtctl_cmd->serviceid == VehicleParam_ServiceId_SCHEDULE_CHARGE)
            {
                set_scheduleChrSt(CHRSCHEDULEING);                    //设置充电预约状态，存储
                set_scheduleChrAck(Rmtctl_Ack);                       //记录应答信息, 存储
                if(get_scheduleChrtime())                             //有预约时间，则存入EMMC
                {
                    if(save_schedulechr_to_emmc())  
                    {
                        rmtctl_pack_ackdat_save(VehicleParam_Result_STORAGE_FAIL, RMTCTL_FAIL_No_fai_reason, Rmtctl_Ack); 
                        rmtctl_cmd->state = RMTCTL_TERMINATE_PROGRESS;//正式终止
                        return -1;
                    }
                }
             }
             rmtctl_cmd->state = RMTCTL_SCHEDULE_PROGRESS;            //进入预约
             rmtctl_pack_ackdat_save(VehicleParam_Result_STORAGE_SUCCESS, RMTCTL_FAIL_No_fai_reason, Rmtctl_Ack); 
             //rmtctl_pack_ackdat_save(VehicleParam_Result_SUCCESS, RMTCTL_FAIL_No_fai_reason, Rmtctl_Ack); 
             INFOR("rmtctl ack[%d] received result :%d,errorcode = %d", i, Rmtctl_Ack->result, Rmtctl_Ack->errorCode);  
        }
    }
    return 0;
}


static int rmtctl_command_check_ctrl_result(Rmtctl_Comm_Cmd *rmtctl_cmd)
{
    int i = 0;

    rmtctl_command_ack  *Rmtctl_Ack = rmtctl_cmd->rmtctl_ack;

    if(RMTCTL_SEND_CTRLCMD_TO_MCU != rmtctl_cmd->state )
    {
        ERROR("rmtctl state is not RMTCTL_SEND_CTRLCMD_TO_MCU");
        rmtctl_cmd->state = RMTCTL_IDLE;
        return -1;
    }

    for(i = 0; i< Rmtctl_Ack->ackcnt; i++)
    {      
         rmtctl_ack_msg_t *Ack_st = &Rmtctl_Ack->ackmsg[i];
         
         if(Ack_st->stat == RMTCTL_WAITACK)
         {   
             if(time_ms64() >= Ack_st->times)  //MCU回复超时
             {
                 ERROR("rmtctl ack[%d] timeout",i);
                 rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_CMD_PROG_TimeOut, Rmtctl_Ack); 
                 rmtctl_cmd->state = RMTCTL_TERMINATE_PROGRESS;
                 Ack_st->times = 0;
                 return 0;
             }
         }
         else if(Ack_st->stat == RMTCTL_ACKRCV)
         {
             Ack_st->stat = RMTCTL_ACKINIT;
             Rmtctl_Ack->rcvcnt++;
             INFOR("rmtctl ackrcv :%d, ackcnt:%d",Rmtctl_Ack->rcvcnt,Rmtctl_Ack->ackcnt);
             INFOR("rmtctl ack[%d],comd_id:%d",i,Ack_st->comd_id);
             INFOR("rmtctl ack[%d],ackres: %d, errcode :%d",i,Ack_st->ackres ,Ack_st->errcode);
             if(Rmtctl_Ack->rcvcnt == Rmtctl_Ack->ackcnt || Ack_st->ackres)
             {
                 Rmtctl_Ack->result = Ack_st->ackres ? VehicleParam_Result_FAILURE : VehicleParam_Result_SUCCESS;
                 if(Rmtctl_Ack->result == VehicleParam_Result_SUCCESS)
                 {
                      if ((Rmtctl_Ack->rcvcnt == Rmtctl_Ack->ackcnt) && (Ack_st->comd_id & 0x80)) 
                      {
                          // Rmtctl_Ack->result = VehicleParam_Result_END;
							rmtctl_cmd->state =  RMTCTL_CTRLCMD_EXECUTING;
					        rmtctl_scheduleCar_saveresult();
							return 0;
                      }
                 }  
                 Rmtctl_Ack->errorCode = Ack_st->errcode;
                 rmtctl_pack_ackdat_save(Rmtctl_Ack->result, Rmtctl_Ack->errorCode, Rmtctl_Ack);
                 rmtctl_cmd->state = RMTCTL_TERMINATE_PROGRESS;
                 INFOR("rmtctl ack[%d] received result :%d,errorcode = %d", i, Rmtctl_Ack->result, Rmtctl_Ack->errorCode);
             }
             return 0;
         }
    }
    return 0;
}

int rmtctl_command_executing_proess(Rmtctl_Comm_Cmd *rmtctl_cmd)
{
    rmtctl_command_ack  *Rmtctl_Ack = rmtctl_cmd->rmtctl_ack;
	uint64_t execution_times;
    if(RMTCTL_CTRLCMD_EXECUTING != rmtctl_cmd->state)
    {
        ERROR("rmtctl state is not RMTCTL_CTRLCMD_EXECUTING");
        rmtctl_cmd->state = RMTCTL_IDLE;
        return -1;
    }
	execution_times = get_schedule_executiontime();
	if(!execution_times)
	{
		rmtctl_cmd->state = RMTCTL_TERMINATE_PROGRESS;
		return -1;
	}
	if((get_timestamp_ms() >=  execution_times) || get_schedule_stop())
	{
        INFOR("command_executing is endup");
		set_schedule_stop(0);
		set_schedule_executiontime(0);
		Rmtctl_Ack->errorCode = 0;
	    Rmtctl_Ack->result = VehicleParam_Result_END;
		rmtctl_pack_ackdat_save(Rmtctl_Ack->result, Rmtctl_Ack->errorCode, Rmtctl_Ack);
		rmtctl_cmd->state = RMTCTL_TERMINATE_PROGRESS;
	}
    return 0;
}

int rmtctl_command_terminate_proess(Rmtctl_Comm_Cmd *rmtctl_cmd)
{
    rmtctl_command_ack  *Rmtctl_Ack = rmtctl_cmd->rmtctl_ack;
    int i = 0;

    if(RMTCTL_TERMINATE_PROGRESS != rmtctl_cmd->state )
    {
        ERROR("rmtctl state is not RMTCTL_TERMINATE_PROGRESS");
        rmtctl_cmd->state = RMTCTL_IDLE;
        return -1;
    }

    for(i = 0; i< Rmtctl_Ack->ackcnt; i++)
    {          
        rmtctl_ack_msg_t *Ack_st = &Rmtctl_Ack->ackmsg[i];
        if(Ack_st->comd_id & 0x80 && get_scheduleSt() != NO_SCHEDULE)
        { 
             rmtctl_scheduleCar_clear();
        }
        else if(Ack_st->comd_id & 0x80 && get_scheduleChrSt() != NO_CHRSCHEDULE)
        { 
             rmtctl_scheduleChr_clear();
        }
    }

    /*初始化控制状态*/ 
    rmtctl_cmd->state = RMTCTL_IDLE;
    memset(Rmtctl_Ack,0x0,sizeof(rmtctl_command_ack));
    
    return 0;
}



static int rmtctl_command_ack_unsupport(VehicleParam_CommandParam *commandparam, rmtctl_command_ack *rmtctl_ack)
{
    rmtctl_ack->param.commandtype = commandparam->commandType;
    rmtctl_ack->param.serviceid = commandparam->serviceId;
    ERROR("[RECEIVED COMMAND NOT SUPPPORT] serviceid = %d,commandtype = %d ", commandparam->serviceId,commandparam->commandType);
    rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_Wrong_Command, rmtctl_ack);
    return 0;
}



int gl20_rmtctl_rec_handle(gl20_t *gl20,  MainParam *msg_mainparam,  VehicleParam *msg_vehicle)
{
    int i = 0;
    VehicleParam_CommandParam *commandparam = NULL;
    rmtctl_command_ack tsp_command_ack = {0};
    rmtctl_command_ack *rmtctl_ack = NULL;
    const char topic[64] = {"mqtt/server/topic/"};
    char *tsptopic = NULL;
    char  tboxtopic[RMTCTL_TOPIC_LEN];

    if(!msg_mainparam->sequenceId ||  strlen(msg_mainparam->sequenceId) >= RMTCTL_SEQUENCEID_LEN)
    {
        ERROR("sequenceId is null or size is error ");
        return -1;
    }

    if(!gl20->msg.tsptopic || !gl20->msg.tsptopic[0])
    {
        ERROR("tsptopic is null ");
        return -1;
    }

    /*tsp topic*/
    tsptopic = strstr(gl20->msg.tsptopic,"/topic/")+ strlen("/topic/");
    memset(tboxtopic, 0x0,sizeof(tboxtopic));
    strncpy(tboxtopic,topic,RMTCTL_TOPIC_LEN);
    strcat(tboxtopic,tsptopic);
    INFOR("gl20 rmtctl:\r\n[tsptopic: %s]\r\n[tboxtopic :%s]",gl20->msg.tsptopic, tboxtopic);

    /*tsp commandparam*/
    commandparam = &msg_vehicle->commandParam;
    VehicleParam_ServiceId  ServiceId = commandparam->serviceId;
    VehicleParam_CommandType CommandType = commandparam->commandType;
    INFOR("gl20 rmtctl command :\r\n [serviceid: %02d]\r\n [commandType: %02d]\r\n [sequenceId: %s]",ServiceId, CommandType, msg_mainparam->sequenceId);

    /*tsp commonack*/
    memset(&tsp_command_ack, 0x0, sizeof(tsp_command_ack));
    strncpy(tsp_command_ack.sequenceId,msg_mainparam->sequenceId,RMTCTL_SEQUENCEID_LEN-1);
    strncpy(tsp_command_ack.param.pubtopic, tboxtopic, RMTCTL_TOPIC_LEN);
    tsp_command_ack.param.commandtype = CommandType;
    tsp_command_ack.param.serviceid = ServiceId;

    if(Sign_verification(msg_vehicle))
    {
            ERROR("Signature verification failed");
            rmtctl_pack_ackdat_save(VehicleParam_Result_FAILURE, RMTCTL_FAIL_SIGN_VERIFICCATION_ERROR, &tsp_command_ack);
            return -1;
    }
   
    if(commandparam->has_ackRequired && commandparam->ackRequired)
    {
        rmtctl_pack_ackdat_save(VehicleParam_Result_ACK,RMTCTL_FAIL_No_fai_reason,&tsp_command_ack);   //远控命令响应ACK
    }

    /*tsp command proc*/
    for(i = 0; i < rmtctl_cmd_num; i++)
    {
        if((commandparam->serviceId == rmtctl_cmds[i].serviceid)
        &&(commandparam->commandType == rmtctl_cmds[i].commandtype)
        && rmtctl_cmds[i].rmtctl_ack)
        {
            INFOR("gl20 RMTCTL COMMAND_NAME: %s",rmtctl_cmds[i].command_name);
            if(rmtctl_precondition_check(&rmtctl_cmds[i].state, &tsp_command_ack))
            {
                ERROR("precondition_check not ok ");
                return 0;
            }
            
            rmtctl_ack = rmtctl_cmds[i].rmtctl_ack;
            memset(rmtctl_ack, 0x0,sizeof(rmtctl_command_ack));
            memcpy(rmtctl_ack, &tsp_command_ack,sizeof(rmtctl_command_ack));
            rmtctl_cmds[i].rmtctl_handle(commandparam, &rmtctl_cmds[i].state, rmtctl_ack);
            break;
        }
    }

    if(i >= rmtctl_cmd_num)
    {
        rmtctl_command_ack_unsupport(commandparam, &tsp_command_ack);
    }
    
    return 0;
}


int  rmtctl_mainfunc_proc(void)
{
    uint8_t i = 0;
	Rmtctl_Comm_Cmd  *Rmtctl_Cmd = NULL;

    static uint64_t debug_times = 0;

    for(i = 0; i < rmtctl_cmd_num; i++)
    {
        if(rmtctl_cmds[i].state != RMTCTL_IDLE)    //处于非空闲状态
        {
            Rmtctl_Cmd = &rmtctl_cmds[i];

            if(time_ms64() - debug_times>= 2000)
            {
                debug_times = time_ms64();
                INFOR("command: %s, state:%d ",Rmtctl_Cmd->command_name,Rmtctl_Cmd->state);
            } 

            switch(Rmtctl_Cmd->state)
        	{

               case RMTCTL_IDLE:
                    break;

               case RMTCTL_SEND_SCHEDCMD_TO_MCU:
                    rmtctl_command_check_schedule_res(Rmtctl_Cmd);
                    break;

               case RMTCTL_SCHEDULE_PROGRESS:
                    rmtctl_command_check_schedule_progress(Rmtctl_Cmd);
        	        break;

               case RMTCTL_SEND_CTRLCMD_TO_MCU:
                    rmtctl_command_check_ctrl_result(Rmtctl_Cmd);
        	        break;
   
        	   case RMTCTL_CTRLCMD_EXECUTING:
			   	    rmtctl_command_executing_proess(Rmtctl_Cmd);
					break;
        	   case RMTCTL_TERMINATE_PROGRESS:
			   	    rmtctl_command_terminate_proess(Rmtctl_Cmd);
        	        break;
			  
			    default :
			        break;
		   }	
        }
    }

    return 0;
}


void *rmtctl_get_exect_res(void *arg)
{
    int i = 0,j = 0;
    int retv = 0;
    char data[64];
    int ret = 0;
    rmtctl_command_ack *rmtctl_command_ack = NULL;
    rmtctl_ack_msg_t  *ackmsg = NULL;
    memset(data,0,sizeof(data));
    
    ret = xpc_call("remote_get_result", &retv, "%*po%u",(unsigned)sizeof(data),(void *)data,(unsigned)sizeof(data));
    
    if(ret)
    {
        ERROR("remote get result error :%d\n", ret);
        return 0;
    }
    DEBUG("remote get result ret = :%d, retv = %d\n", ret, retv);
    IDUMP("remote_get_result data: ",data,64) ;

    st_rmt_cmd_reply *reply_data =  (st_rmt_cmd_reply*)data; 
    st_rmt_cmd_respone_msg_type *msg = &reply_data->reply;
        
    for(i = 0 ;i < rmtctl_cmd_num ; i++ )
    {
        rmtctl_command_ack = rmtctl_cmds[i].rmtctl_ack;
        for(j = 0; j < rmtctl_command_ack->ackcnt && j < ACKMSG_MAX; j++)
        {
            ackmsg = &rmtctl_command_ack->ackmsg[j];
            if(ackmsg->stat == RMTCTL_WAITACK && ackmsg->flow_id == reply_data->flow_id)
            {
               INFOR("flow_id = %d,result = %d, errcode = %d ",reply_data->flow_id, msg->result,msg->errcode);
               ackmsg->ackres = msg->result;
               ackmsg->errcode = msg->errcode;
               ackmsg->stat = RMTCTL_ACKRCV;
               break;
            }
        }
    }
    return 0;
}

/* ------------------CAN callback------------------- */
static void
cancb_gl20_rmtctl_can(unsigned event, long arg1, long arg2)
{
    static int val = 0;
    if (event == CANEV_DATA)
    {
    }
    else if (event == CANEV_ACTIVE)
    {
        //canact = 1;
        //INFOR("CAN is active");
    }
    else if (event == CANEV_DEACTIVE)
    {
        //canact = 0;
        //ERROR("CAN is deactive");
    }
    else if (event == CANEV_TAG)
    {
         if(!arg2)return;
         canpdu_t *pdu = CAN_ARGV_PDU(arg2);
         if(pdu->msid == 0xFFFFFFFF)
         {
             if(val != pdu->da08[11])
             {
                  val = pdu->da08[11];
                  if(pdu->da08[11]&0x02)
                  {
                     IDUMP("recv data: ",pdu->da08,pdu->size) ;
                     INFOR("recv data RESULT:%d ",pdu->da08[11]) ;
                     XPCCALL_Thread_Create(rmtctl_get_exect_res);
                  }
             }
         }
    }
    else
    {
        //do nothing
    }
    return;
}
DECLARE_CANCB(gl20_rmtctl_can);

/* set suspend shell CMD */


static int
shcmd_rmtctl_get_result(unsigned argc, const char **argv)
{
     sh_print("rmtctl_get_result\n");
     rmtctl_get_exect_res(NULL);
     sh_leave(0);
}
DECLARE_SHCMD(rmtctl_get_result,
        "get_result",
        "Usage:rmtctl_get_result\n"
        "<gl20 rmtctl_get_result\n");


int shell_scheduleCar_cancel(void)
{
   int retv = 0;
   unsigned code = 0;
   st_rmt_cmd_type command_dat = {0};

   renew_flow_id(); //更新流水号

   code = MPU_CMD_RMT;
   command_dat.sender = 1;
   command_dat.flow_id = get_flow_id();
   command_dat.code = RMT_FUNC_ID_CARPREOFF;
   command_dat.subfunc_flag = 0;


   IDUMP("CMD SEND:",&command_dat,sizeof(command_dat));
   errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, (unsigned)sizeof(command_dat), (void*)&command_dat, sizeof(command_dat));

   if(errno || retv)
   {
      ERROR("xpc_call remote_cmd = %d : error :%d\n",RMT_FUNC_ID_CARPREOFF, errno);
      return -1;
   }
   
   INFOR("xpc_call remote_cmd ok, cmd = %d, error :%d,retv :%d\n",RMT_FUNC_ID_CARPREOFF, errno,retv);

   return 0;

}


int shell_scheduleChr_cancel(void)
{
   int retv = 0;
   unsigned code = 0;
   st_rmt_cmd_type command_dat = {0};

   renew_flow_id(); //更新流水号

   code = MPU_CMD_RMT;
   command_dat.sender = 1;
   command_dat.flow_id = get_flow_id();
   command_dat.code = RMT_FUNC_ID_QXCHARGE;
   command_dat.subfunc_flag = 0;


   IDUMP("CMD SEND:",&command_dat,sizeof(command_dat));
   errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, (unsigned)sizeof(command_dat), (void*)&command_dat, sizeof(command_dat));

   if(errno || retv)
   {
      ERROR("xpc_call remote_cmd = %d : error :%d\n",RMT_FUNC_ID_QXCHARGE, errno);
      return -1;
   }
   
   INFOR("xpc_call remote_cmd ok, cmd = %d, error :%d,retv :%d\n",RMT_FUNC_ID_QXCHARGE, errno,retv);

   return 0;

}


int rmtctl_command_test(rmtctl_command_Func_Id id)
{
   int retv = 0;
   unsigned code = 0;
   st_rmt_cmd_type command_dat = {0};
   memset(&command_dat,0,sizeof(st_rmt_cmd_type));
   rmtctl_cmd_param command_param_tmp = {0};
   memset(&command_param_tmp,0,sizeof(rmtctl_cmd_param));

   renew_flow_id(); //更新流水号

   code = MPU_CMD_RMT;
   command_dat.sender = 1;
   command_dat.flow_id = get_flow_id();
   command_dat.code = id;
   command_dat.subfunc_flag = 0;

   if(id == RMT_FUNC_ID_REQ_MOVE)
   {
        command_param_tmp.commonparam.movetype = 1;
        command_param_tmp.paramLen = 1;
        memcpy(command_dat.buf,&command_param_tmp,sizeof(rmtctl_cmd_param));
   }

   if(id == RMT_FUNC_ID_TASK_CMD)
   {
        command_param_tmp.commonparam.taskType = 2;
        command_param_tmp.commonparam.latitude = 99;
        command_param_tmp.commonparam.longitude = 66;
        command_param_tmp.commonparam.startID = 3;
        command_param_tmp.commonparam.endID = 4;
        command_param_tmp.commonparam.heading = 10;
        command_param_tmp.paramLen = 13;
        memcpy(command_dat.buf,&command_param_tmp,sizeof(rmtctl_cmd_param));
   }


   IDUMP("CMD SEND:",&command_dat,sizeof(command_dat));
   errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, (unsigned)sizeof(command_dat), (void*)&command_dat, sizeof(command_dat));

   if(errno || retv)
   {
      ERROR("xpc_call remote_cmd = %d : error :%d\n",RMT_FUNC_ID_LOCK, errno);
      return -1;
   }
   
   INFOR("xpc_call remote_cmd ok, cmd = %d, error :%d,retv :%d\n",RMT_FUNC_ID_LOCK, errno,retv);

   return 0;

}


/* set suspend shell CMD */


static int
shcmd_rmtctl_test(unsigned argc, const char **argv)
{
     sh_print("rmtctl_test\n");
    int code = 0;
    if (sscanf(argv[0], "%d", &code) != 1)
    {
        sh_leave(-2, "Invalid argument '%s'\n", argv[0]);
    }
    sh_print("rmtctl code %d\n",code);
     rmtctl_command_test(code);
     sh_leave(0);
}
DECLARE_SHCMD(rmtctl_test,
        "get_result",
        "Usage:rmtctl_command_test\n"
        "<gl20 rmtctl_command_test\n");


